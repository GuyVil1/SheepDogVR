"""Build local 4x PC atlases, retaining the original opacity of every texel."""

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import time
from collections import defaultdict
from contextlib import contextmanager
from pathlib import Path
from uuid import uuid4

from PIL import Image

from hd_atlases import LANCZOS, NEAREST, assemble_page, restore_alpha
import retexture


SCALE = 4
MARGIN = 8
PC_SCENE = re.compile(r"(?:Wheel|Scene|Intro|Fend|Ending|Lvl-\d\d)\Z", re.I)
RECIPE = Path(__file__).with_name("hd-v01-recipe.json")
ANIME_RUNTIME = Path(__file__).resolve().parent.parent / "anime"


class Cancelled(Exception):
    pass


def cancelled(marker):
    if marker.is_file():
        raise Cancelled


@contextmanager
def workspace(parent, prefix):
    # Inherit the private pack folder's Windows ACL, including its AppContainer SID if present.
    path = parent / (prefix + uuid4().hex)
    path.mkdir()
    try:
        yield path
    finally:
        shutil.rmtree(path)


def source_key(game):
    signature = hashlib.sha256()
    scenes = ["Wheel", "Scene", "Intro", "Fend", "Ending", *(f"Lvl-{n:02}" for n in range(18))]
    for name in scenes:
        for suffix in (".DAV", ".WAR"):
            path = game / "Levels" / name / (name + suffix)
            with path.open("rb") as stream:
                checksum = hashlib.file_digest(stream, "sha256").hexdigest()
            signature.update(f"{name}\\{name}{suffix} {checksum}\r\n".encode("ascii"))
    return signature.hexdigest()


def sha256_file(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def anime_tiles(scene_work, files, accelerator, model, stop):
    output = scene_work / "anime-output"
    output.mkdir()
    for index in range(0, len(files), 96):
        cancelled(stop)
        batch = files[index:index + 96]
        print(f"PROGRESS {index} {len(files)} Anime x4: {index + 1} a {index + len(batch)} sur {len(files)}")
        with workspace(scene_work, "batch-") as temporary:
            for name in batch:
                shutil.copyfile(scene_work / "images" / name, Path(temporary) / name)
            args = [str(accelerator), "-i", temporary, "-o", str(output), "-m", str(accelerator.parent / "models"),
                    "-n", model, "-s", str(SCALE), "-f", "png"]
            system = Path(os.environ["SystemRoot"]) / "System32"
            environment = {**os.environ, "PATH": os.pathsep.join((str(accelerator.parent), str(system)))}
            with subprocess.Popen(args, cwd=accelerator.parent, env=environment,
                                  creationflags=subprocess.CREATE_NO_WINDOW) as child:
                try:
                    while child.poll() is None:
                        cancelled(stop)
                        time.sleep(0.2)
                except Cancelled:
                    child.terminate()
                    child.wait()
                    raise
                if child.returncode:
                    code = child.returncode & 0xFFFFFFFF
                    raise ValueError(f"Real-ESRGAN a echoue (0x{code:08X}). Verifiez le pilote Vulkan et le journal Anime.")
    return output


def preview_page(original, refs, artwork):
    size = tuple(d * SCALE for d in original.size)
    page = original.resize(size, Image.Resampling.NEAREST)
    for ref in refs:
        x, y, width, height = (ref[k] for k in ("x", "y", "w", "h"))
        if "glyph" in ref or not ref["models"]:
            continue
        tile = original.crop((x, y, x + width, y + height))
        if tile.getchannel("A").getextrema() != (255, 255):
            continue
        key = ref["file"]
        piece = artwork.get(key)
        if piece is None:
            padded = retexture.pad_edges(tile, MARGIN)
            enlarged = padded.resize(tuple(d * SCALE for d in padded.size), LANCZOS)
            border = MARGIN * SCALE
            piece = enlarged.crop((border, border, enlarged.width - border, enlarged.height - border))
            artwork[key] = piece
        page.paste(piece, (x * SCALE, y * SCALE))
    page.putalpha(original.getchannel("A").resize(size, Image.Resampling.NEAREST))
    return page


def preview(game, levels, temp, root, stop):
    count = 0
    for index, (name, (dav, _)) in enumerate(levels.items(), 1):
        cancelled(stop)
        print(f"PROGRESS {index - 1} {len(levels)} Apercu CPU - {name}")
        with workspace(temp, "scene-") as scene_work:
            retexture.export(game, scene_work, [name], MARGIN, None)
            manifest = json.loads((scene_work / retexture.MANIFEST).read_text())
        _, originals = retexture.decode_pages(dav)
        refs = defaultdict(list)
        for entry in manifest["levels"][name]["images"]:
            refs[entry["page"]].append(entry)
        scene_root = root / "retexture" / name
        scene_root.mkdir(parents=True)
        artwork = {}
        for page, original in enumerate(originals):
            cancelled(stop)
            preview_page(original, refs[page], artwork).save(scene_root / f"page_{page:02}.png", compress_level=3)
            count += 1
    return {"method": "local-cpu-x4", "atlas_count": count}


def anime(game, levels, work, root, recipe, stop):
    accelerator = ANIME_RUNTIME / "realesrgan-ncnn-vulkan.exe"
    weights = accelerator.parent / "models"
    if not accelerator.is_file() or not (ANIME_RUNTIME / "vcomp140.dll").is_file():
        raise ValueError("Module Anime integre incomplet. Reextrayez le paquet Windows complet.")
    if not (Path(os.environ["SystemRoot"]) / "System32" / "vulkan-1.dll").is_file():
        raise ValueError("Chargeur Vulkan x64 introuvable. Verifiez le pilote de la carte graphique.")
    for filename, digest in recipe["model_files"].items():
        model = weights / filename
        if not model.is_file() or sha256_file(model) != digest:
            raise ValueError(f"Modele Anime absent ou different de la reference: {filename}")
    engine = sha256_file(accelerator)
    if engine != recipe["engine_sha256"]:
        raise ValueError("Empreinte invalide du moteur Anime integre. Reextrayez le paquet Windows complet.")
    print(f"Moteur Anime integre {accelerator} SHA-256={engine}; modele={recipe['model']}; reference={recipe['reference']}")

    # Export all scenes together to reuse the original global rectangle names and deduplication.
    cancelled(stop)
    print(f"PROGRESS 0 {len(levels)} Export des zones DAV")
    retexture.export(game, work, levels, MARGIN, None)
    layout = json.loads((work / retexture.MANIFEST).read_text())
    expected_names = {name for names in recipe["profiles"].values() for name in names}
    if set(layout["files"]) != expected_names:
        raise ValueError("La liste des rectangles ne correspond pas a la recette HD-v0.1")
    profiles = recipe["profiles"]
    inferred = anime_tiles(work, profiles["anime-x4"], accelerator, recipe["model"], stop)

    checked = work / "checked"
    checked.mkdir()
    for profile, names in profiles.items():
        print(f"Preparation {profile}: {len(names)} rectangles")
        for filename in names:
            cancelled(stop)
            with Image.open(work / "images" / filename) as source:
                if profile == "anime-x4":
                    with Image.open(inferred / filename) as gpu:
                        image = restore_alpha(source, gpu, SCALE)
                else:
                    size = tuple(d * SCALE for d in source.size)
                    image = restore_alpha(source, source.resize(size, NEAREST if profile == "original-nearest" else LANCZOS), SCALE)
            image.save(checked / filename, compress_level=3)

    published = set()
    for index, (name, (dav, _)) in enumerate(levels.items(), 1):
        cancelled(stop)
        print(f"PROGRESS {index - 1} {len(levels)} Assemblage HD-v0.1 - {name}")
        _, originals = retexture.decode_pages(dav)
        refs = defaultdict(list)
        for ref in layout["levels"][name]["images"]:
            refs[ref["page"]].append(ref)
        destination = root / "retexture" / name
        destination.mkdir(parents=True)
        for page, original in enumerate(originals):
            cancelled(stop)
            image = assemble_page(original, refs[page], checked, MARGIN, SCALE, retexture.pad_edges)
            path = destination / f"page_{page:02}.png"
            image.save(path, compress_level=3)
            published.add(path.relative_to(root).as_posix())
    if published != set(recipe["atlases"]):
        raise ValueError("Les pages produites ne correspondent pas aux 289 atlas attendus")
    return {"method": "anime-hdv01-x4", "atlas_count": len(published), "reference": recipe["reference"],
            "plan_sha256": recipe["plan_sha256"], "engine_sha256": engine,
            "model": recipe["model"], "model_files": recipe["model_files"],
            "profile_counts": {name: len(resources) for name, resources in profiles.items()}}


def import_reference(source, root, recipe, stop):
    source = source.resolve(strict=True)
    assets = recipe["atlases"]
    for index, (relative, digest) in enumerate(assets.items(), 1):
        cancelled(stop)
        target = root / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source / relative, target)
        if sha256_file(target) != digest:
            raise ValueError(f"La page {relative} ne correspond pas au pack HD-v0.1 valide")
        if index % 20 == 0:
            print(f"PROGRESS {index} {len(assets)} Verification du pack HD-v0.1")
    return {"method": "reference-hdv01", "atlas_count": len(assets), "reference": recipe["reference"],
            "plan_sha256": recipe["plan_sha256"]}


def generate(game, destination, stop, key, use_anime=False, reference=None):
    game = game.resolve(strict=True)
    destination = destination.resolve()
    if destination.exists() or destination.is_relative_to(game) or game.is_relative_to(destination):
        raise ValueError("Destination de pack deja occupee ou situee dans les donnees du jeu")
    if not destination.parent.is_dir():
        raise ValueError("Dossier des packs indisponible")
    levels = {name: pair for name, pair in retexture.levels(game).items() if PC_SCENE.fullmatch(name)}
    if not levels:
        raise ValueError("Aucune scene PC reconnue")
    for name, (dav, _) in levels.items():
        with dav.open("rb") as stream:
            if stream.read(4) != b"VDX7":
                raise ValueError(f"{name}: archive DAV non reconnue (VDX7 PC attendu)")
    if source_key(game) != key:
        raise ValueError("La signature des archives ne correspond plus a la source verifiee")
    if use_anime or reference:
        recipe = json.loads(RECIPE.read_text(encoding="ascii"))
        if recipe["source_key"] != key:
            raise ValueError("Cette edition PC ne correspond pas a la source HD-v0.1. Originales et apercu CPU restent disponibles.")
    estimate = 512 * 1024**2
    if shutil.disk_usage(destination.parent).free < estimate:
        raise ValueError("512 Mio d'espace libre sont necessaires pour la generation")

    with workspace(destination.parent, "construction-") as temp:
        output = temp / "pack"
        if reference:
            details = import_reference(reference, output, recipe, stop)
        elif use_anime:
            details = anime(game, levels, temp, output, recipe, stop)
        else:
            details = preview(game, levels, temp, output, stop)
        cancelled(stop)
        if not details["atlas_count"]:
            raise ValueError("Aucun atlas n'a ete produit")
        if source_key(game) != key:
            raise ValueError("Les archives ont change pendant la generation")
        details.update(schema=1, source_key=key, scenes=sorted(levels))
        (output / "pack.json").write_text(json.dumps(details, indent=2), encoding="ascii")
        output.rename(destination)
    print(f"Generation terminee: {details['method']}, {details['atlas_count']} atlas locaux dans {destination}.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("game", type=Path)
    parser.add_argument("destination", type=Path)
    parser.add_argument("stop", type=Path)
    parser.add_argument("source_key")
    methods = parser.add_mutually_exclusive_group()
    methods.add_argument("--anime", action="store_true")
    methods.add_argument("--reference", type=Path)
    args = parser.parse_args()
    try:
        generate(args.game, args.destination, args.stop, args.source_key, args.anime, args.reference)
    except Cancelled:
        print("Generation annulee. Aucun pack partiel n'a ete installe.")
        raise SystemExit(2)
    except (OSError, ValueError, KeyError) as error:
        raise SystemExit(f"Generation impossible. {error}") from error
