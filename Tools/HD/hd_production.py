"""Build the read-only resource review and production estimates for Rewooled PC."""

import sys

sys.dont_write_bytecode = True

import argparse
from collections import Counter, defaultdict
import csv
from functools import lru_cache
from html import escape
from itertools import batched
import math
import os
from pathlib import Path
import re
from statistics import mean, quantiles
from uuid import uuid4

from PIL import Image, ImageChops, ImageDraw, ImageFont

from hd_atlases import NEAREST, core, read_png, rect_box
from hd_pipeline import (BENCH, CANDIDATES, ORIGINALS, PACK, REWOOLED, ROOT, atomic_json, ensure_directory,
                         load_json, load_manifest, safe_name, sha256, workspace_path)

FAMILIES = {
    "glyphes": "Glyphes et invites",
    "interface": "Interface, cartes et pictogrammes",
    "effets": "Effets, ombres et animations 2D",
    "ciel": "Ciel et arrière-plans",
    "vegetation": "Végétation présumée",
    "decoupes": "Silhouettes et découpes présumées",
    "surfaces": "Surfaces de décor présumées",
    "personnages_accessoires": "Personnages et accessoires présumés",
    "invisibles": "Images transparentes dans l’export",
    "a_identifier": "Famille à identifier",
}
FX_NAMES = frozenset(("IGLSMOK_", "IGLTIDE_", "IGLBULL_", "IFLFUMEE", "IGLEAVE1", "IPASNE01", "ITICPTR_",
                      "IGLNEIG1", "IGLOMBR1", "IFLOCO01"))
UI_PATTERN = re.compile(r"ICON[A-Z]*$|^(?:IMN|ITITRE|ISTART|IMEMCMAP|MAP$|IGLCOYO|IGLCAD|IGLCOMB|IGLCRAI|"
                        r"IGLEXIT|IGLFLEC|IGLHELP|IGLTRIA|IGLUSED|IGLVOL|IGLCERC)")
SHEETS = 30
MIB = 1024**2


def input_context(manifest):
    sys.path.insert(0, str(REWOOLED))
    import war_meshes

    war_meshes.LEVELS = BENCH / "OriginalData/Levels"
    integrity = load_json(BENCH / "Integrity.json")["data"]
    hashes = {path.casefold(): digest.lower() for path, digest in integrity.items()}
    header = workspace_path(REWOOLED.parent / "src/include/scenaric_props.h").read_text(encoding="utf-8")
    symbols = {int(number, 0): name for name, number in
               re.findall(r"^\s*DAV_IDI_([A-Z0-9_]+)\s*=\s*(0x[0-9a-fA-F]+|\d+),", header, re.M)}
    refs = defaultdict(list)
    for level, data in manifest["levels"].items():
        war, dav_file = war_meshes.level_files(level)
        for path in (war, dav_file):
            key = path.relative_to(BENCH / "OriginalData").as_posix().casefold()
            if sha256(path) != hashes[key]:
                raise ValueError(f"Benchmark source changed: {path}")
        _, dav, meshes = war_meshes.meshes(level)
        kinds = defaultdict(set)
        fixed = set()
        for mesh in meshes:
            kind = war_meshes.MESH_TYPES[mesh["type"]]
            for entry in mesh["entries"]:
                for tex in set(entry["ids"]):
                    if tex < len(dav["entries"]):
                        rectangle = dav["entries"][tex]
                        kinds[rectangle].add(kind)
                        if 8 <= entry["kind"] <= 15:
                            fixed.add(rectangle)
        keys = defaultdict(set)
        for number, rectangles in war_meshes.read_dav_idlists(dav_file).items():
            for rectangle in rectangles:
                keys[rectangle].add(symbols.get(number, f"0x{number:03x}"))
        for ref in data["images"]:
            index = ref["rect"]
            refs[ref["file"]].append({**ref, "level": level, "format": data["pages"][ref["page"]]["format"],
                                      "war_types": sorted(kinds[index]), "fixed_square": index in fixed,
                                      "dav_symbols": sorted(keys[index])})
    return refs


def edge_score(image):
    """Mean RGB difference across the closest pair of opposed, mostly visible edges."""
    width, height = image.size
    if min(width, height) < 8:
        return None
    scores = []
    for pairs in ([(image.getpixel((0, y)), image.getpixel((width - 1, y))) for y in range(height)],
                  [(image.getpixel((x, 0)), image.getpixel((x, height - 1))) for x in range(width)]):
        visible = [(a, b) for a, b in pairs if min(a[3], b[3]) >= 128]
        if len(visible) * 2 >= len(pairs):
            scores.append(mean(sum(abs(a[i] - b[i]) for i in range(3)) / 3 for a, b in visible))
    return round(min(scores), 2) if scores else None


def classify(image, placements):
    alpha = image.getchannel("A").histogram()
    mode = ("nulle" if alpha[0] == image.width * image.height else
            "opaque" if alpha[255] == image.width * image.height else
            "graduee" if sum(alpha[1:255]) else "binaire")
    pixels = [(r, g, b) for r, g, b, a in image.get_flattened_data() if a >= 96]
    green = sum(g >= r + 7 and g >= b + 8 for r, g, b in pixels) / max(1, len(pixels))
    symbols = {symbol for ref in placements for symbol in ref["dav_symbols"]}
    war_types = {kind for ref in placements for kind in ref["war_types"]}
    draw_kinds = {ref["format"] & 0x1C for ref in placements}
    fixed_square = any(ref["fixed_square"] for ref in placements)
    score = edge_score(image)
    interface = any(UI_PATTERN.search(symbol) for symbol in symbols)
    effects = symbols & FX_NAMES
    glyph = any("glyph" in ref for ref in placements)
    levels = {ref["level"] for ref in placements}
    if glyph:
        family, confidence, evidence = "glyphes", "forte", "Cellule de police dans le manifeste Rewooled"
    elif mode == "nulle":
        family, confidence, evidence = "invisibles", "forte", "Alpha nul sur tout le rectangle source"
    elif interface and effects:
        family, confidence, evidence = "a_identifier", "faible", "Usages interface et effet dans des listes DAV"
    elif effects:
        family, confidence, evidence = "effets", "forte", "Liste DAV liée à un effet dans le code Rewooled"
    elif interface:
        family, confidence, evidence = "interface", "forte", "Identifiant DAV compatible avec une interface"
    elif war_types == {"sky"}:
        family, confidence, evidence = "ciel", "forte", "Références WAR exclusives de type sky"
    elif draw_kinds == {0x10}:
        family, confidence, evidence = "effets", "moyenne", "Pages additives uniquement, usage artistique à confirmer"
    elif mode in ("binaire", "graduee") and green >= 0.30:
        family, confidence, evidence = "vegetation", "faible", "Dominante verte visible et contour alpha"
    elif war_types == {"model"}:
        family, confidence, evidence = "personnages_accessoires", "moyenne", "Références WAR de type model uniquement"
    elif mode in ("binaire", "graduee"):
        family, confidence, evidence = "decoupes", "faible", "Silhouette ou transparence détectée par les pixels"
    elif war_types & {"mesh", "mesh_b"} and "model" not in war_types:
        family, confidence, evidence = "surfaces", "moyenne", "Maillage de décor possible, sans référence de type model"
    else:
        family, confidence, evidence = "a_identifier", "faible", "Métadonnées sans indice artistique distinctif"

    special = []
    if glyph or interface:
        special.append("lisibilite_2d")
    if mode != "opaque":
        special.append(f"alpha_{mode}")
    if min(image.size) <= 8:
        special.append("micro_texture")
    if max(image.size) > 64:
        special.append("grand_format")
    if fixed_square or (score is not None and score <= 12 and family == "surfaces"):
        special.append("raccord_a_verifier")
    if effects or 0x10 in draw_kinds:
        special.append("effet_additif_ou_anime")
    if family in ("ciel", "a_identifier", "vegetation"):
        special.append("contexte_en_jeu")
    if len(levels) > 1:
        special.append("usages_inter_niveaux")
    priority = ("P1" if mode != "opaque" or family in ("glyphes", "interface", "effets", "ciel", "a_identifier")
                or "grand_format" in special else "P2" if special else "P3")
    profile = ("original" if family in ("glyphes", "interface", "invisibles") else
               "original | lanczos-x4" if family in ("effets", "ciel", "a_identifier") else
               "anime-x4 | lanczos-x4" if family in ("vegetation", "decoupes") else "anime-x4 | standard-x4")
    return {"famille_proposee": family, "confiance": confidence, "indices": evidence, "alpha": mode,
            "vert_visible_ratio": round(green, 3), "ecart_bords_rgb": score, "cas_specifiques": special,
            "priorite_revue": priority, "profils_a_comparer": profile, "niveaux": sorted(levels),
            "types_war": sorted(war_types)}


def table_file(path, rows):
    with workspace_path(path).open("x", newline="", encoding="utf-8-sig") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]), delimiter=";")
        writer.writeheader()
        writer.writerows(rows)


def checker(size, square=8, dark=False):
    color, alternate = ("#292d34", "#484e5a") if dark else ("#d7d9de", "#abafb7")
    image = Image.new("RGB", size, color)
    draw = ImageDraw.Draw(image)
    for y in range(0, size[1], square):
        for x in range(0, size[0], square):
            if (x // square + y // square) % 2:
                draw.rectangle((x, y, x + square - 1, y + square - 1), fill=alternate)
    return image


@lru_cache(maxsize=None)
def review_font(size):
    windows = Path(os.environ.get("WINDIR", r"C:\Windows"))
    return ImageFont.truetype(windows / "Fonts/segoeui.ttf", size)


def sheet_for_family(family, group, index, total, images):
    width, height = 184, 145
    sheet = Image.new("RGB", (6 * width, 54 + math.ceil(len(group) / 6) * height), "#151a22")
    draw = ImageDraw.Draw(sheet)
    title, label = review_font(22), review_font(12)
    draw.text((10, 10), FAMILIES[family], fill="white", font=title)
    draw.text((10, 36), f"Proposition à valider · planche {index}/{total}", fill="#b7c8de", font=label)
    for i, row in enumerate(group):
        x, y = (i % 6) * width + 6, 54 + (i // 6) * height
        tex = images[row["ressource"]]
        scale = min(3, (width - 16) / tex.width, 99 / tex.height)
        rendered = tex.resize((max(1, round(tex.width * scale)), max(1, round(tex.height * scale))), NEAREST)
        backdrop = checker((width - 13, 101))
        backdrop.paste(rendered, ((backdrop.width - rendered.width) // 2, (backdrop.height - rendered.height) // 2),
                       rendered.getchannel("A"))
        sheet.paste(backdrop, (x, y))
        draw.text((x, y + 104), row["ressource"], fill="white", font=label)
        draw.text((x, y + 121), f'{row["largeur"]}×{row["hauteur"]} · {row["confiance"]} · {row["priorite_revue"]}',
                  fill="#b7c8de", font=label)
    return sheet


def binary_mask(diff):
    bands = diff.split()
    mask = bands[0]
    for channel in bands[1:]:
        mask = ImageChops.lighter(mask, channel)
    return mask.point([0] + [255] * 255)


def hotspot(mask):
    boxes = ((x, y, x + 64, y + 64) for y in range(0, mask.height - 63, 32)
             for x in range(0, mask.width - 63, 32))
    return max(boxes, key=lambda box: mask.crop(box).histogram()[255])


def hotspot_sheet(page, kind, box, images, alpha, rgb):
    sheet = Image.new("RGB", (1100, 615), "#151a22")
    draw = ImageDraw.Draw(sheet)
    title, label = review_font(23), review_font(15)
    draw.text((12, 8), f"Lvl-01 · {page} · {kind} · zone ×4 {box}", fill="white", font=title)
    headers = ("A   Original ×4 au plus proche", "B   HD validé", "C   Candidat Bordures", "B → C   différences")
    crops = [image.crop(box).resize((256, 256), NEAREST) for image in images]
    for col, header in enumerate(headers):
        draw.text((12 + 272 * col, 46), header, fill="white", font=label)
    for col, texture in enumerate(crops):
        for i, dark in enumerate((True, False)):
            matte = checker(texture.size, square=16, dark=dark)
            matte.paste(texture, mask=texture.getchannel("A"))
            sheet.paste(matte, (12 + 272 * col, 70 + 268 * i))
    for i, (name, mask, color) in enumerate((("Alpha modifié", alpha, "#ff66b6"), ("RGB modifié", rgb, "#67edff"))):
        difference = Image.new("RGB", (256, 256), "#252b34")
        difference.paste(color, (0, 0, 256, 256), mask.crop(box).resize(difference.size, NEAREST))
        sheet.paste(difference, (828, 70 + 268 * i))
        draw.text((836, 76 + 268 * i), name, fill="white", font=label, stroke_width=2, stroke_fill="#151a22")
    return sheet


def build_hotspots(directory, manifest):
    rows = []
    edge_root = CANDIDATES / "hd42-pilot-edges-v2"
    edge = load_json(edge_root / "candidate.json")["files"]
    approved = load_json(BENCH / "Integrity.json")["hd"]
    for i in range(11):
        name = f"page_{i:02}.png"
        key = f"retexture/Lvl-01/{name}"
        if sha256(PACK / key) != approved[key].lower() or sha256(edge_root / key) != edge[key].lower():
            raise ValueError(f"Incorrect comparison input: {key}")
        b, c = read_png(PACK / key, (1024, 1024)), read_png(edge_root / key, (1024, 1024))
        a = read_png(workspace_path(ORIGINALS / "pages/Lvl-01" / name), (256, 256)).resize(b.size, NEAREST)
        alpha = binary_mask(ImageChops.difference(b.getchannel("A"), c.getchannel("A")))
        rgb = binary_mask(ImageChops.difference(b.convert("RGB"), c.convert("RGB")))
        targets = [(kind, hotspot(mask)) for kind, mask in (("alpha", alpha), ("rgb", rgb)) if mask.getbbox()]
        if i == 4:
            targets.append(("raccord_tuiles", (608, 224, 672, 288)))  # r0170 and r0171 touch on this edge.
        if i == 7:
            ref = next(r for r in manifest["levels"]["Lvl-01"]["images"] if r["file"] == "Lvl-01_p07_r0214.png")
            bounds = rect_box(ref, 4)
            tile_alpha = a.getchannel("A").crop(bounds)
            outline = ImageChops.lighter(ImageChops.difference(tile_alpha, ImageChops.offset(tile_alpha, 4, 0)),
                                         ImageChops.difference(tile_alpha, ImageChops.offset(tile_alpha, 0, 4)))
            left, top, right, bottom = hotspot(binary_mask(outline))
            targets.append(("silhouette_vegetale", (bounds[0] + left, bounds[1] + top, bounds[0] + right, bounds[1] + bottom)))
        for kind, box in targets:
            contacts = set()
            for ref in manifest["levels"]["Lvl-01"]["images"]:
                if ref["page"] == i:
                    x0, y0, x1, y1 = rect_box(ref, 4)
                    if x0 < box[2] and x1 > box[0] and y0 < box[3] and y1 > box[1]:
                        contacts.add(ref["file"])
            sheet = f"comparaison/{name[:-4]}_{kind}.png"
            hotspot_sheet(name, kind, box, (a, b, c), alpha, rgb).save(workspace_path(directory / sheet))
            rows.append({"planche": sheet, "page": name, "type": kind, "x_hd": box[0], "y_hd": box[1],
                         "largeur_hd": 64, "hauteur_hd": 64, "alpha_changes_zone": alpha.crop(box).histogram()[255],
                         "rgb_changes_zone": rgb.crop(box).histogram()[255],
                         "ressources_voisines": " | ".join(sorted(contacts))})
    return rows


def estimates(manifest):
    count = len(manifest["files"])
    margin = manifest["margin"]
    units = {name: (p["w"] + 2 * margin) * (p["h"] + 2 * margin) for name, p in manifest["files"].items()}
    pilot_names = {r["file"] for r in manifest["levels"]["Lvl-01"]["images"]}
    area_ratio = sum(units.values()) / sum(units[name] for name in pilot_names)
    benchmark = load_json(ROOT / "05_Temp/hd430-benchmark/benchmark.json")
    large_benchmark = load_json(ROOT / "05_Temp/hd430-benchmark/benchmark-tail.json")
    large = {name for name, metadata in manifest["files"].items() if max(metadata["w"], metadata["h"]) > 64}
    if large_benchmark["resources"] != len(large) or benchmark["engine_sha256"] != large_benchmark["engine_sha256"]:
        raise ValueError("Benchmark populations or executables do not match")
    ordered = sorted(units, key=lambda name: (units[name], name))
    weighted_seconds = len(large) * large_benchmark["mean_seconds"]
    for index, group in enumerate(benchmark["groups"]):
        names = ordered[count * index // 3:count * (index + 1) // 3]
        if group["resources"] != len(names):
            raise ValueError("Benchmark group no longer matches the manifest")
        small_seconds = mean(sample["seconds"] for sample in group["runs"] if sample["source"] not in large)
        weighted_seconds += sum(name not in large for name in names) * small_seconds
    samples = [sample["seconds"] for group in benchmark["groups"] for sample in group["runs"]]
    samples.extend(sample["seconds"] for sample in large_benchmark["runs"])
    sizes = Counter((p["w"], p["h"]) for level in manifest["levels"].values() for p in level["pages"])
    if set(sizes) != {(256, 256)}:
        raise ValueError("The memory scenario assumes 256×256 source pages")
    pages = sum(sizes.values())
    pilot_pages = [workspace_path(PACK / f"retexture/Lvl-01/page_{i:02}.png").stat().st_size for i in range(11)]
    p10, *_, p90 = quantiles(pilot_pages, n=10, method="inclusive")
    raw, checked = (sum(workspace_path(ROOT / "05_Temp" / folder / name).stat().st_size for name in pilot_names)
                    * area_ratio / MIB for folder in ("Lvl01_Output", "Lvl01_Validated"))
    comparisons = workspace_path(ROOT / "05_Temp/runs/hd42-pilot-reference-v2/comparisons")
    comparison_mib = sum(mean(p.stat().st_size for p in comparisons.glob(f"{kind}_*.png")) * n / MIB
                         for kind, n in (("images", math.ceil(count / 18)), ("atlases", math.ceil(pages / 4))))
    other_mib = raw + checked + comparison_mib
    page_counts = [len(level["pages"]) for level in manifest["levels"].values()]
    return {"inference": {"sample_count": len(samples), "weighted_hours": weighted_seconds / 3600,
                           "sample_seconds_min": min(samples), "sample_seconds_max": max(samples),
                           "large_texture_count": len(large), "large_texture_mean_seconds": large_benchmark["mean_seconds"]},
            "disk_mib": {"atlas_png_pack": mean(pilot_pages) * pages / MIB,
                         "atlas_png_low": p10 * pages / MIB, "atlas_png_high": p90 * pages / MIB,
                         "raw_png": raw, "checked_png": checked, "comparisons": comparison_mib,
                         "pipeline_plus_candidate": other_mib + 2 * mean(pilot_pages) * pages / MIB,
                         "pipeline_plus_candidate_high": other_mib + 2 * p90 * pages / MIB},
            "gpu_mib": {"one_rgba8_page": 4, "all_pages_payload": pages * 4,
                        "level_pages_range": [min(page_counts), max(page_counts)],
                        "bilinear_or_nearest_textures": [min(page_counts) * 4, max(page_counts) * 4],
                        "sharp_bilinear_textures": [min(page_counts) * 20, max(page_counts) * 20],
                        "1080p_color_depth_targets": {msaa: 1920 * 1080 * bytes_per_pixel / MIB
                                                       for msaa, bytes_per_pixel in ((0, 10), (2, 28), (4, 48), (8, 88))}},
            "padded_pixel_ratio_vs_pilot": area_ratio}


def index_page(directory, families, zones):
    groups = []
    for family, rows in families.items():
        paths = sorted({row["planche"] for row in rows})
        links = " · ".join(f'<a href="{escape(path)}">Planche {i}</a>' for i, path in enumerate(paths, 1))
        groups.append(f'<section><h2>{escape(FAMILIES[family])} · {len(rows)}</h2><p>{links}</p></section>')
    targeted = " · ".join(f'<a href="{row["planche"]}">{row["page"]} {row["type"]}</a>' for row in zones)
    html = """<!doctype html><html lang="fr"><meta charset="utf-8"><meta name="viewport" content="width=device-width">
<title>SheepDogVR HD · Inventaire de production</title>
<style>body{max-width:62rem;margin:2.5rem auto;padding:0 1rem;background:#151a22;color:#e3e9f2;font:1rem/1.5 system-ui}
a{color:#9bcaff}h2{font-size:1.15rem}section{border-top:1px solid #495361}p{overflow-wrap:anywhere}</style>
<h1>Inventaire de production</h1><p>Familles proposées à valider. Chaque planche reprend les pixels d’origine.</p>
<p><a href="inventaire.csv">Inventaire éditable</a> · <a href="references.csv">Références par emplacement</a> ·
<a href="traitements-specifiques.csv">Cas de traitement spécifique</a> · <a href="zones.csv">Coordonnées des zones ciblées</a> ·
<a href="synthese.json">Synthèse et estimations</a></p>
<h2>Comparaison ciblée Original / HD / Bordures</h2><p>""" + targeted + "</p>" + "\n".join(groups) + "</html>\n"
    with workspace_path(directory / "index.html").open("x", encoding="utf-8") as stream:
        stream.write(html)


def generate(directory):
    manifest = load_manifest()
    references = input_context(manifest)
    inventory, detailed, images = [], [], {}
    grouped = {family: [] for family in FAMILIES}
    raw_counts = Counter()
    for name, info in sorted(manifest["files"].items()):
        path = workspace_path(ORIGINALS / "images" / name)
        margin = manifest["margin"]
        read_size = (info["w"] + 2 * margin, info["h"] + 2 * margin)
        image = core(read_png(path, read_size), margin)
        images[name] = image
        placements = references[name]
        if len(placements) != info["uses"]:
            raise ValueError(f"Incorrect placement count: {name}")
        classification = classify(image, placements)
        family = classification["famille_proposee"]
        raw_counts.update(classification["cas_specifiques"])
        slot = len(grouped[family])
        row = {"ressource": name, "largeur": info["w"], "hauteur": info["h"], "sha256_source": sha256(path),
               **{k: " | ".join(v) if isinstance(v, list) else v for k, v in classification.items()},
               "nombre_niveaux": len(classification["niveaux"]), "placements": len(placements),
               "planche": f"planches/{family}_{slot // SHEETS + 1:02}.png", "case_planche": slot % SHEETS + 1,
               "statut_validation": "a_valider", "famille_validee": "", "profil_valide": "", "commentaire": ""}
        inventory.append(row)
        grouped[family].append(row)
        for ref in placements:
            detailed.append({"ressource": name, "niveau": ref["level"], "page": ref["page"], "rectangle": ref["rect"],
                             **{k: ref[k] for k in ("x", "y", "w", "h", "models", "format", "fixed_square")},
                             "glyphe": ref.get("glyph", ""), "types_war": " | ".join(ref["war_types"]),
                             "symboles_dav": " | ".join(ref["dav_symbols"])})
    ensure_directory(directory / "planches")
    for family, rows in grouped.items():
        total = math.ceil(len(rows) / SHEETS)
        for index, page in enumerate(batched(rows, SHEETS), 1):
            path = directory / page[0]["planche"]
            sheet_for_family(family, page, index, total, images).save(workspace_path(path))
    ensure_directory(directory / "comparaison")
    zones = build_hotspots(directory, manifest)
    special_rows = [row for row in inventory if any(flag != "usages_inter_niveaux" for flag in row["cas_specifiques"].split(" | ") if flag)]
    for name, data in (("inventaire.csv", inventory), ("references.csv", detailed),
                       ("traitements-specifiques.csv", special_rows), ("zones.csv", zones)):
        table_file(directory / name, data)
    index_page(directory, {name: rows for name, rows in grouped.items() if rows}, zones)
    summary = {"ressources": len(inventory), "placements": len(detailed),
               "partagees": sum(row["nombre_niveaux"] > 1 for row in inventory), "cas_specifiques": len(special_rows),
               "confiance": Counter(row["confiance"] for row in inventory),
               "priorites": Counter(row["priorite_revue"] for row in inventory),
               "familles": {family: len(rows) for family, rows in grouped.items()}, "marqueurs": raw_counts,
               "planches": len({row["planche"] for row in inventory}), "zones": len(zones), "estimations": estimates(manifest)}
    atomic_json(directory / "synthese.json", summary)
    return summary


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--edition", default="HD-4.3.0", help="New edition under 02_Inventory; existing editions are preserved")
    args = parser.parse_args()
    if Path(__file__).absolute().parent.name != "00_Tools" or not (ROOT / "01_Originals" / "manifest.json").is_file():
        raise ValueError(f"Install the tool in the HD workspace, not {ROOT}")
    edition = safe_name(args.edition, r"[A-Za-z0-9][A-Za-z0-9_.-]{0,62}[A-Za-z0-9]")
    output = workspace_path(ROOT / "02_Inventory" / edition)
    if output.exists():
        raise ValueError(f"Edition already exists: {output}")
    staging = ensure_directory(output.with_name(f".{edition}-{uuid4().hex}.staging"))
    summary = generate(staging)
    staging.rename(workspace_path(output))
    print(f"{output}: {summary['ressources']} resources, {summary['planches']} contact sheets, {summary['zones']} comparison zones")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError) as error:
        sys.exit(f"Production preparation stopped: {error}")
