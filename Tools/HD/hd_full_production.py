"""Build the authorized HD-v0.1 candidate from the deduplicated PC manifest."""

import sys

sys.dont_write_bytecode = True

import argparse
from collections import Counter, defaultdict
from contextlib import contextmanager
import csv
from itertools import batched
import os
from pathlib import Path
import shutil
import subprocess
from time import perf_counter
from types import SimpleNamespace

import PIL
from PIL import Image, ImageChops, ImageStat

from hd_atlases import LANCZOS, NEAREST, assemble_page, comparison_sheet, core, read_png, rect_box, restore_alpha
from hd_pipeline import (CANDIDATES, ESRGAN, ORIGINALS, PILOT, REWOOLED, ROOT, RUNS, Run, atomic_json, ensure_directory,
                         load_inputs, load_json, load_manifest, original_page, publish, run_lock, select, sha256,
                         verify_candidate, verify_inputs, workspace_path)

VERSION = "HD-v0.1"
ANIME_MODEL = "realesrgan-x4plus-anime"
INVENTORY = ROOT / "02_Inventory/HD-4.3.0/inventaire.csv"
BENCHMARK = ROOT / "05_Temp/hd430-benchmark"
PILOT_PLAN = RUNS / "hd42-pilot-reference-v2/plan.json"
SMOKE = RUNS / "hd42-anime-smoke-v2"
BATCH_SIZE = 96


def decision(row, approved):
    family, confidence = row["famille_proposee"], row["confiance"]
    if family in {"glyphes", "interface", "invisibles"}:
        return "original-nearest", "Préservation de la lisibilité ou d’un masque nul"
    if family == "effets":
        if confidence == "forte" and row["alpha"] == "graduee":
            return "lanczos-x4", "Effet identifié, interpolation classique de la couleur et alpha exact"
        return "original-nearest", "Préservation des effets et des usages additifs"
    if confidence in {"forte", "moyenne"} and family in {"surfaces", "personnages_accessoires"}:
        return "anime-x4", "Décor ou maillage identifié par ses usages"
    if approved and family in {"vegetation", "decoupes"}:
        return "anime-x4", "Couleur déjà utilisée dans le pilote validé, classification à revoir"
    return "original-nearest", "Usage artistique incertain, révision requise"


def file_key(path):
    return path.relative_to(ROOT).as_posix()


def classify_jobs(jobs, inputs):
    with workspace_path(INVENTORY).open(encoding="utf-8-sig", newline="") as stream:
        rows = list(csv.DictReader(stream, delimiter=";"))
    inventory = {row["ressource"]: row for row in rows}
    if len(rows) != len(jobs) or set(inventory) != set(jobs):
        raise ValueError("The artistic inventory does not match the manifest")
    pilot = load_json(PILOT_PLAN)
    smoke = load_json(SMOKE / "plan.json")
    raw_state = load_json(SMOKE / "state.json")
    bench_paths = [BENCHMARK / "benchmark.json", BENCHMARK / "benchmark-tail.json"]
    engine_hash = inputs[file_key(ESRGAN / "realesrgan-ncnn-vulkan.exe")]
    measured = {}
    for path in bench_paths:
        metadata = load_json(path)
        if metadata["engine_sha256"] != engine_hash:
            continue
        for group in metadata.get("groups", [metadata]):
            for item in group["runs"]:
                # Benchmarks check the GPU and decoded PNG but do not record output SHA-256.
                measured[item["source"]] = item["sha256"]
    for name, row in inventory.items():
        job = jobs[name]
        src_key = file_key(ORIGINALS / "images" / name)
        if (row["sha256_source"] != inputs[src_key] or int(row["largeur"]) != job["w"]
                or int(row["hauteur"]) != job["h"] or int(row["placements"]) != job["uses"]):
            raise ValueError(f"Stale art inventory row: {name}")
        approved = (name in pilot["images"] and pilot["inputs"].get(src_key) == inputs[src_key])
        profile, reason = decision(row, approved)
        job.update(profile=profile, reason=reason, family=row["famille_proposee"], confidence=row["confiance"],
                   priority=row["priorite_revue"], flags=row["cas_specifiques"], origin="computed",
                   art_review=row["confiance"] == "faible" or row["famille_proposee"] in {"a_identifier", "vegetation", "decoupes"})
        if profile != "anime-x4":
            continue
        checked = PILOT / name
        if approved and pilot.get("model") == ANIME_MODEL and sha256(checked) == pilot["inputs"].get(file_key(checked)):
            job.update(origin="pilot-checked", reuse=file_key(checked))
        elif (name in smoke["images"] and smoke["model"] == ANIME_MODEL and smoke["gpu"] == 0
              and smoke["inputs"].get(src_key) == inputs[src_key]
              and all(smoke["inputs"].get(key) == digest for key, digest in inputs.items() if key.startswith("00_Tools/RealESRGAN/"))):
            raw_key = f"raw/{name}"
            if sha256(SMOKE / raw_key) == raw_state[raw_key]["sha256"]:
                job.update(origin="smoke-raw", reuse=file_key(SMOKE / raw_key))
        elif measured.get(name) == inputs[src_key]:
            job["benchmark_without_output_digest"] = True
        if "reuse" in job:
            inputs[job["reuse"]] = sha256(ROOT / job["reuse"])


class ProductionRun(Run):
    def cached(self, key):
        path = workspace_path(self.path / key)
        record = self.state.get(key)
        return bool(record and path.is_file() and sha256(path) == record["sha256"])


def scaled_size(job, margin):
    return tuple((job[key] + 2 * margin) * 4 for key in ("w", "h"))


def anime_batches(run, jobs, margin):
    names = [name for name, job in jobs.items() if job["profile"] == "anime-x4" and job["origin"] == "computed"]
    pending = [name for name in names if not run.cached(f"raw/{name}")]
    for index, batch in enumerate(batched(pending, BATCH_SIZE), 1):
        stage = ensure_directory(run.path / f"inference-{run.attempt}" / f"{index:03}")
        input_dir, output_dir = ensure_directory(stage / "input"), ensure_directory(stage / "output")
        for name in batch:
            shutil.copyfile(workspace_path(ORIGINALS / "images" / name), workspace_path(input_dir / name))
        args = [str(ESRGAN / "realesrgan-ncnn-vulkan.exe"), "-i", str(input_dir), "-o", str(output_dir),
                "-m", str(ESRGAN / "models"), "-n", ANIME_MODEL, "-s", "4", "-g", "0", "-f", "png"]
        start = perf_counter()
        process = subprocess.run(args, cwd=stage, env={**os.environ, "TEMP": str(stage), "TMP": str(stage)},
                                 stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
        seconds = perf_counter() - start
        run.log("inference_batch", files=len(batch), seconds=round(seconds, 6), command=args, output=process.stdout,
                exit_code=process.returncode)
        if process.returncode or "RTX 5060" not in process.stdout:
            raise ValueError(f"Real-ESRGAN batch failed or selected an unexpected GPU: {stage}")
        for name in batch:
            raw = workspace_path(output_dir / name)
            read_png(raw, scaled_size(jobs[name], margin), ("RGB", "RGBA"))
            run.artifact(f"raw/{name}", lambda dest: raw.replace(dest))
            workspace_path(input_dir / name).unlink()
        input_dir.rmdir()
        output_dir.rmdir()
        # Vulkan/Windows may leave driver scratch files under the isolated TEMP directory.
        print(f"Anime GPU0 | {min(index * BATCH_SIZE, len(pending))}/{len(pending)} | batch {seconds:.2f} s", flush=True)


def restore(run, jobs, margin):
    restored = {}
    for name, job in jobs.items():
        size = scaled_size(job, margin)
        source = read_png(workspace_path(ORIGINALS / "images" / name), (size[0] // 4, size[1] // 4))
        alpha = source.getchannel("A").resize(size, NEAREST).tobytes()
        dependencies = ()
        if job["profile"] == "anime-x4" and job["origin"] != "pilot-checked":
            raw_key = f"raw/{name}"
            if job["origin"] == "smoke-raw":
                run.artifact(raw_key, lambda dest: shutil.copyfile(workspace_path(ROOT / job["reuse"]), dest))
            if not run.cached(raw_key):
                raise ValueError(f"Missing Anime output: {name}")
            dependencies = (raw_key,)

        def reapply(dest):
            if job["origin"] == "pilot-checked":
                shutil.copyfile(workspace_path(ROOT / job["reuse"]), dest)
                return
            if dependencies:
                enlarged = read_png(workspace_path(run.path / dependencies[0]), size, ("RGB", "RGBA"))
            else:
                enlarged = source.resize(size, NEAREST if job["profile"] == "original-nearest" else LANCZOS)
            restore_alpha(source, enlarged, 4).save(dest)

        checked = run.artifact(f"checked/{name}", reapply, dependencies)
        if read_png(checked, size).getchannel("A").tobytes() != alpha:
            raise ValueError(f"Incorrect resource alpha: {name}")
        restored[name] = checked
    return restored


def seam_checks(a, b, refs):
    """Flag discontinuities on contacting atlas rectangles; UV adjacency remains an in-game check."""
    starts = [defaultdict(list), defaultdict(list)]
    for ref in refs:
        starts[0][ref["x"]].append(ref)
        starts[1][ref["y"]].append(ref)
    small = b.resize(a.size, Image.Resampling.BOX)
    risks = []
    for left in refs:
        for axis, (position, span, cross, width) in enumerate((("x", "w", "y", "h"), ("y", "h", "x", "w"))):
            boundary = left[position] + left[span]
            for right in starts[axis][boundary]:
                begin = max(left[cross], right[cross])
                end = min(left[cross] + left[width], right[cross] + right[width])
                if end - begin < 8:
                    continue
                boxes = (((boundary - 1, begin, boundary, end), (boundary, begin, boundary + 1, end)) if axis == 0
                         else ((begin, boundary - 1, end, boundary), (begin, boundary, end, boundary + 1)))
                source_edges = [a.crop(box) for box in boxes]
                if any(edge.getchannel("A").getextrema()[0] != 255 for edge in source_edges):
                    continue
                before, after = (sum(ImageStat.Stat(ImageChops.difference(x.convert("RGB"), y.convert("RGB"))).mean) / 3
                                 for x, y in (source_edges, [small.crop(box) for box in boxes]))
                if before <= 20 and after - before >= 10:
                    risks.append({"first": left["file"], "second": right["file"], "first_rect": left["rect"],
                                  "second_rect": right["rect"], "axis": position, "coordinate": boundary,
                                  "length": end - begin, "original_mae": round(before, 2), "hd_mae": round(after, 2)})
    return risks


def assemble(run, manifest, pages, restored, davs):
    sys.path.insert(0, str(REWOOLED))
    import retexture

    packed, seam_risks = {}, []
    margin = manifest["margin"]
    for level, layout in manifest["levels"].items():
        dav, originals = retexture.decode_pages(davs[level])
        if layout["pages"] != [{key: p[key] for key in ("w", "h", "format")} for p in dav["pages"]]:
            raise ValueError(f"Incorrect DAV page layout: {level}")
        for index, original in enumerate(originals):
            relative = f"{level}/page_{index:02}.png"
            if read_png(workspace_path(original_page(relative)), original.size).tobytes() != original.tobytes():
                raise ValueError(f"Page source differs from DAV: {relative}")
            refs = pages[relative]
            names = sorted({ref["file"] for ref in refs})
            images = {name: read_png(restored[name]) for name in names}
            for ref in refs:
                x, w, y, h, page = dav["rects"][ref["rect"]]
                box = rect_box(ref, 1)
                if (page != index or ("glyph" not in ref and box != (x, y, x + w, y + h))
                        or not (x <= box[0] < box[2] <= x + w and y <= box[1] < box[3] <= y + h)):
                    raise ValueError(f"Incorrect DAV placement: {relative} / {ref}")

            def render(dest):
                assemble_page(original, refs, images, margin, 4, "nearest", 2, retexture.pad_edges).save(dest)

            path = run.artifact(f"atlases/{relative}", render, [f"checked/{name}" for name in names])
            size = tuple(d * 4 for d in original.size)
            atlas = read_png(path, size)
            if atlas.getchannel("A").tobytes() != original.getchannel("A").resize(size, NEAREST).tobytes():
                raise ValueError(f"Incorrect full page alpha: {relative}")
            for ref in refs:
                tile = core(images[ref["file"]], margin * 4)
                if atlas.crop(rect_box(ref, 4)).tobytes() != tile.tobytes():
                    raise ValueError(f"Placed region differs from checked resource: {relative} / {ref['file']}")
            seam_risks.extend({"atlas": relative, **risk} for risk in seam_checks(original, atlas, refs))
            packed[relative] = path
        print(f"Atlas | {level} | {len(originals)} pages vérifiées", flush=True)
    return packed, seam_risks


def compare(run, jobs, restored, packed, margin):
    for index, names in enumerate(batched(jobs, 18), 1):
        def render(dest):
            pairs = [(name, core(read_png(workspace_path(ORIGINALS / "images" / name)), margin),
                      core(read_png(restored[name]), margin * 4)) for name in names]
            comparison_sheet(pairs, VERSION).save(dest)
        run.artifact(f"comparisons/images_{index:03}.png", render, [f"checked/{name}" for name in names])
    for index, names in enumerate(batched(packed, 4), 1):
        def render(dest):
            pairs = [(name, read_png(workspace_path(original_page(name))), read_png(packed[name])) for name in names]
            comparison_sheet(pairs, VERSION, (640, 332), 2).save(dest)
        run.artifact(f"comparisons/atlases_{index:03}.png", render, [f"atlases/{name}" for name in names])


def write_table(path, columns, rows):
    with workspace_path(path).open("w", encoding="utf-8-sig", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=columns, delimiter=";", extrasaction="ignore")
        writer.writeheader()
        writer.writerows(rows)


@contextmanager
def timed(run, timings, name):
    start = perf_counter()
    yield
    timings[name] = round(perf_counter() - start, 3)
    run.log("production_step", stage=name, seconds=timings[name])


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--resume", action="store_true", help="Continue the identical recorded HD-v0.1 plan")
    parser.add_argument("--dry-run", action="store_true", help="Check the plan and display profile counts without writing")
    args = parser.parse_args(argv)
    if Path(__file__).absolute().parent.name != "00_Tools" or not (ROOT / "01_Originals" / "manifest.json").is_file():
        raise ValueError(f"Install the tool in the HD workspace, not {ROOT}")
    started = perf_counter()
    manifest = load_manifest()
    selection = SimpleNamespace(level=list(manifest["levels"]), image=None, category=None, min_width=1, min_height=1,
                                max_width=sys.maxsize, max_height=sys.maxsize, limit=None)
    jobs, pages = select(manifest, selection)
    if (len(jobs), len(pages), len(manifest["levels"]), sum(map(len, pages.values()))) != (2842, 289, 23, 12642):
        raise ValueError("Incomplete PC production coverage")
    inputs, davs = load_inputs(jobs, pages, SimpleNamespace(reuse_pilot=False, verify_pilot=False), ANIME_MODEL)
    classify_jobs(jobs, inputs)
    for path in (INVENTORY, PILOT_PLAN, SMOKE / "plan.json", SMOKE / "state.json", Path(__file__).absolute(),
                 BENCHMARK / "benchmark.json", BENCHMARK / "benchmark-tail.json"):
        inputs[file_key(path)] = sha256(path)
    profiles = Counter(job["profile"] for job in jobs.values())
    origins = Counter(job["origin"] for job in jobs.values())
    review = sum(job["art_review"] for job in jobs.values())
    print(f"Plan {VERSION} | {dict(profiles)} | {dict(origins)} | {review} révisions | {len(pages)} atlas", flush=True)
    if args.dry_run:
        return
    plan = {"candidate": VERSION, "images": jobs, "pages": list(pages), "inputs": inputs, "background_alpha": "nearest",
            "gutter": 2, "gpu": 0, "scale": 4, "anime_model": ANIME_MODEL, "batch_size": BATCH_SIZE,
            "python": sys.version.split()[0], "pillow": PIL.__version__}
    candidate, run_path = workspace_path(CANDIDATES / VERSION), workspace_path(RUNS / VERSION)
    with run_lock(run_path):
        plan_file = workspace_path(run_path / "plan.json")
        if plan_file.exists():
            if not args.resume or load_json(plan_file) != plan:
                raise ValueError("The existing HD-v0.1 plan differs or --resume is missing")
        else:
            if candidate.exists():
                raise ValueError("Existing candidate without a run plan")
            atomic_json(plan_file, plan)
        plan_hash = sha256(plan_file)
        if candidate.exists():
            verify_candidate(candidate, plan_hash, [f"retexture/{path}" for path in pages])
            print(f"Candidate already verified: {candidate}")
            return
        run = ProductionRun(run_path)
        timings = {}
        run.log("production_start", profiles=dict(profiles), origins=dict(origins), review=review, plan_sha256=plan_hash)
        try:
            with timed(run, timings, "inference"):
                anime_batches(run, jobs, manifest["margin"])
            with timed(run, timings, "resource_quality"):
                restored = restore(run, jobs, manifest["margin"])
            with timed(run, timings, "atlases_and_quality"):
                packed, seams = assemble(run, manifest, pages, restored, davs)
            with timed(run, timings, "comparisons"):
                compare(run, jobs, restored, packed, manifest["margin"])
            columns = ["resource", "profile", "origin", "family", "confidence", "reason", "priority", "flags", "uses", "levels"]
            rows = [{**job, "resource": name, "levels": " | ".join(job["levels"])} for name, job in jobs.items()]
            write_table(run_path / "resources.csv", columns, rows)
            write_table(run_path / "art-review.csv", columns, (row for row in rows if row["art_review"]))
            write_table(run_path / "seam-review.csv", ["atlas", "first", "second", "first_rect", "second_rect", "axis",
                                                       "coordinate", "length", "original_mae", "hd_mae"], seams)
            with timed(run, timings, "candidate"):
                verify_inputs(inputs)
                publish(run, candidate, packed, "retexture", plan_hash)
        except BaseException as exc:
            run.log("production_failed", error=str(exc), seconds=round(perf_counter() - started, 3))
            raise
        size = lambda folder: sum(p.stat().st_size for p in folder.rglob("*") if p.is_file())
        report = {"candidate": VERSION, "profiles": dict(profiles), "origins": dict(origins), "art_review": review,
                  "seam_review": len(seams), "levels": len(davs), "atlases": len(packed), "resources": len(jobs),
                  "placements": sum(map(len, pages.values())), "alpha_atlas_checks_passed": len(packed),
                  "steps_seconds": timings, "seconds": round(perf_counter() - started, 3),
                  "candidate_bytes": size(candidate), "work_bytes": size(run_path),
                  "comparison_sheets": len(list((run_path / "comparisons").glob("*.png")))}
        atomic_json(run_path / "production-report.json", report)
        run.log("production_complete", **report)
        print(f"{candidate} | {report}", flush=True)


if __name__ == "__main__":
    try:
        main()
    except (OSError, KeyError, ValueError) as error:
        sys.exit(f"Production stopped: {error}")
