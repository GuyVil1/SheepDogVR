"""Select, restore and assemble a versioned Rewooled PC texture candidate."""

import sys

sys.dont_write_bytecode = True

import argparse
from collections import Counter, defaultdict
from contextlib import contextmanager
from datetime import datetime, timezone
import hashlib
from itertools import batched
import json
import msvcrt
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
from time import perf_counter
from uuid import uuid4

import PIL

from hd_atlases import LANCZOS, NEAREST, assemble_page, comparison_sheet, core, read_png, restore_alpha

ROOT = Path(__file__).absolute().parent.parent
TOOLS = ROOT / "00_Tools"
ORIGINALS = ROOT / "01_Originals"
PILOT = ROOT / "05_Temp/Lvl01_Validated"
PACK = ROOT / "06_Pack_HD"
RUNS = ROOT / "05_Temp/runs"
CANDIDATES = PACK / "candidates"
BENCH = ROOT / "09_Rewooled_Test"
REWOOLED = TOOLS / "Rewooled/tools"
ESRGAN = TOOLS / "RealESRGAN"
PROFILES = {"anime-x4": (4, "realesrgan-x4plus-anime"), "standard-x4": (4, "realesrgan-x4plus"),
            "lanczos-x4": (4, None), "original": (1, None)}
CATEGORIES = ("glyph", "mesh", "other")


def workspace_path(path):
    path = Path(path)
    if not path.is_absolute():
        raise ValueError(f"Absolute path required: {path}")
    path = Path(os.path.abspath(path))
    if path == ROOT or not path.is_relative_to(ROOT):
        raise ValueError(f"Path outside the workspace: {path}")
    for ancestor in (path, *path.parents):
        try:
            info = ancestor.lstat()
        except FileNotFoundError:
            continue
        if info.st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT:
            raise ValueError(f"Reparse point is not allowed: {ancestor}")
        if stat.S_ISREG(info.st_mode) and info.st_nlink > 1:
            raise ValueError(f"Hard-linked file is not allowed: {ancestor}")
    return path


def ensure_directory(path):
    workspace_path(path).mkdir(parents=True, exist_ok=True)
    return workspace_path(path)


def sha256(path):
    with workspace_path(path).open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def load_json(path):
    return json.loads(workspace_path(path).read_text(encoding="utf-8-sig"))


def atomic_json(path, data):
    path = workspace_path(path)
    ensure_directory(path.parent)
    temporary = workspace_path(path.with_suffix(".json.part"))
    temporary.unlink(missing_ok=True)
    with temporary.open("x", encoding="utf-8", newline="\n") as stream:
        json.dump(data, stream, sort_keys=True, indent=2, ensure_ascii=False)
        stream.write("\n")
    temporary.replace(workspace_path(path))


def safe_name(name, pattern):
    reserved = re.fullmatch(r"(?:CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])", name.split(".")[0], re.IGNORECASE)
    if not re.fullmatch(pattern, name, re.ASCII) or reserved:
        raise ValueError(f"Invalid Windows name: {name!r}")
    return name


def category(ref):
    if "glyph" in ref:
        return "glyph"
    return "mesh" if ref["models"] else "other"


def load_manifest():
    manifest = load_json(ORIGINALS / "manifest.json")
    if manifest["version"] != 1 or type(manifest["margin"]) is not int or manifest["margin"] < 0:
        raise ValueError("Unsupported manifest version or margin")
    files, levels = manifest["files"], manifest["levels"]
    for keys in (files, levels):
        if len({key.casefold() for key in keys}) != len(keys):
            raise ValueError("Manifest contains names that collide on Windows")
    for name, info in files.items():
        safe_name(name, r"[A-Za-z0-9][A-Za-z0-9_.-]*\.png")
        if min(info["w"], info["h"], info["uses"]) < 1:
            raise ValueError(f"Invalid image metadata: {name}")
    usage = Counter()
    for name, level in levels.items():
        safe_name(name, r"[A-Za-z0-9][A-Za-z0-9-]*")
        if level.get("psx") or not level["pages"] or any(min(p["w"], p["h"]) < 1 for p in level["pages"]):
            raise ValueError(f"Unsupported page layout: {name}")
        for ref in level["images"]:
            info = files[ref["file"]]
            page_id, x, y = ref["page"], ref["x"], ref["y"]
            if not 0 <= page_id < len(level["pages"]) or min(x, y, ref["models"]) < 0:
                raise ValueError(f"Invalid reference: {name}, {ref}")
            page = level["pages"][page_id]
            if ((ref["w"], ref["h"]) != (info["w"], info["h"])
                    or x + ref["w"] > page["w"] or y + ref["h"] > page["h"]):
                raise ValueError(f"Out-of-bounds or inconsistent reference: {name}, {ref}")
            usage[ref["file"]] += 1
    if usage != Counter({name: info["uses"] for name, info in files.items()}):
        raise ValueError("Manifest usage totals do not match its references")
    return manifest


def select(manifest, args):
    levels, files = manifest["levels"], manifest["files"]
    canonical = {level.casefold(): level for level in levels}
    selected_levels = sorted({canonical[level.casefold()] for level in args.level})
    requested_images = set(args.image or ())
    categories = args.category or CATEGORIES
    impact = defaultdict(set)
    matches = set()
    for level, data in levels.items():
        for ref in data["images"]:
            name, width, height = (ref[key] for key in ("file", "w", "h"))
            impact[name].add(level)
            if (level in selected_levels and category(ref) in categories
                    and args.min_width <= width <= args.max_width
                    and args.min_height <= height <= args.max_height
                    and (not requested_images or name in requested_images)):
                matches.add(name)
    if requested_images - matches:
        raise ValueError(f"Requested images outside the selection: {sorted(requested_images - matches)}")
    names = sorted(matches)[:args.limit]
    if not names:
        raise ValueError("Selection is empty")
    jobs = {name: {**files[name], "levels": sorted(impact[name])} for name in names}
    pages = {}
    for level in selected_levels:
        refs = levels[level]["images"]
        for index in sorted({ref["page"] for ref in refs if ref["file"] in jobs}):
            pages[f"{level}/page_{index:02}.png"] = [ref for ref in refs if ref["page"] == index]
    return jobs, pages


@contextmanager
def run_lock(directory):
    ensure_directory(directory)
    with workspace_path(directory / ".lock").open("a+b") as stream:
        if not stream.tell():
            stream.write(b"\0")
            stream.flush()
        stream.seek(0)
        try:
            msvcrt.locking(stream.fileno(), msvcrt.LK_NBLCK, 1)
        except OSError as exc:
            raise ValueError(f"Another execution is using {directory.name}") from exc
        try:
            yield
        finally:
            stream.seek(0)
            msvcrt.locking(stream.fileno(), msvcrt.LK_UNLCK, 1)


class Run:
    def __init__(self, path):
        self.path = path
        self.state_file = path / "state.json"
        self.state = load_json(self.state_file) if workspace_path(self.state_file).exists() else {}
        self.counts = Counter()
        self.seconds = defaultdict(float)
        self.attempt = uuid4().hex

    def log(self, event, **fields):
        line = {"utc": datetime.now(timezone.utc).isoformat(), "attempt": self.attempt, "event": event, **fields}
        with workspace_path(self.path / "events.jsonl").open("a", encoding="utf-8") as journal:
            journal.write(json.dumps(line, ensure_ascii=False) + "\n")

    def artifact(self, relative, producer, dependencies=()):
        path = workspace_path(self.path / relative)
        stage = relative.split("/")[0]
        start = perf_counter()
        inputs = {key: self.state[key]["sha256"] for key in dependencies}
        record = self.state.get(relative)
        cached = record and record["inputs"] == inputs and path.is_file() and sha256(path) == record["sha256"]
        if not cached:
            ensure_directory(path.parent)
            # An external process left over from an interrupted run may still hold its own temporary file.
            temporary = workspace_path(path.with_name(f"{path.stem}.{self.attempt}.part{path.suffix}"))
            producer(temporary)
            record = {"sha256": sha256(temporary), "inputs": inputs}
            temporary.replace(workspace_path(path))
            self.state[relative] = record
            atomic_json(self.state_file, self.state)
        seconds = perf_counter() - start
        status = "cached" if cached else "built"
        self.seconds[stage] += seconds
        self.counts[f"{stage}_{status}"] += 1
        self.log("artifact", path=relative, status=status, seconds=round(seconds, 6), sha256=record["sha256"])
        return path


def original_page(relative):
    return ORIGINALS / "pages" / relative


def load_inputs(jobs, pages, args, model):
    paths = [ORIGINALS / "manifest.json", TOOLS / "hd_pipeline.py", TOOLS / "hd_atlases.py",
             REWOOLED / "retexture.py", REWOOLED / "war_meshes.py", BENCH / "Integrity.json"]
    paths.extend(ORIGINALS / "images" / name for name in jobs)
    paths.extend(original_page(relative) for relative in pages)
    if args.reuse_pilot:
        paths.extend(PILOT / name for name in jobs)
    elif model:
        paths.extend(ESRGAN / name for name in ("realesrgan-ncnn-vulkan.exe", "vcomp140.dll", "vcomp140d.dll",
                                               f"models/{model}.param", f"models/{model}.bin"))
    if args.verify_pilot:
        paths.extend(PACK / "retexture" / relative for relative in pages)
    integrity = {name.casefold(): digest.lower() for name, digest in load_json(BENCH / "Integrity.json")["data"].items()}
    davs = {}
    for level in sorted({relative.split("/")[0] for relative in pages}):
        relative = f"Levels/{level}/{level}.DAV"
        dav = BENCH / "OriginalData" / relative
        digest = sha256(dav)
        if digest != integrity.get(relative.casefold()):
            raise ValueError(f"DAV SHA-256 differs from the verified bench: {dav}")
        davs[level] = dav
        paths.append(dav)
    return {path.relative_to(ROOT).as_posix(): sha256(path) for path in paths}, davs


def verify_inputs(expected):
    for relative, digest in expected.items():
        if sha256(ROOT / relative) != digest:
            raise ValueError(f"Input changed during execution: {relative}")


def synthesize(run, original_path, image, target, size, model, args):
    if model:
        command = [str(ESRGAN / "realesrgan-ncnn-vulkan.exe"), "-i", str(original_path), "-o", str(target),
                   "-m", str(ESRGAN / "models"), "-n", model, "-s", "4", "-g", str(args.gpu), "-f", "png"]
        start = perf_counter()
        scratch = str(ensure_directory(run.path / "runtime"))
        result = subprocess.run(command, cwd=scratch, env={**os.environ, "TEMP": scratch, "TMP": scratch},
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
        run.log("inference", command=command, exit_code=result.returncode, seconds=round(perf_counter() - start, 6),
                output=result.stdout)
        if result.returncode:
            raise ValueError(f"Real-ESRGAN failed for {original_path.name} (code {result.returncode})")
    else:
        image.resize(size, LANCZOS).save(target)
    read_png(target, size, ("RGB", "RGBA"))


def restore(run, jobs, args, scale, model, margin):
    restored = {}
    for name, job in jobs.items():
        original_path = workspace_path(ORIGINALS / "images" / name)
        size = (job["w"] + 2 * margin, job["h"] + 2 * margin)
        original = read_png(original_path, size)
        enlarged = tuple(dimension * scale for dimension in size)
        if not args.reuse_pilot:
            raw_path = run.artifact(f"raw/{name}", lambda dest: synthesize(run, original_path, original, dest, enlarged, model, args))

        def reapply(dest):
            if args.reuse_pilot:
                shutil.copyfile(workspace_path(PILOT / name), dest)
            else:
                raw = read_png(raw_path, enlarged, ("RGB", "RGBA"))
                restore_alpha(original, raw, scale).save(dest)
            validate_checked(dest)

        def validate_checked(path):
            image = read_png(path, enlarged)
            alpha = original.getchannel("A").resize(enlarged, NEAREST)
            if image.getchannel("A").tobytes() != alpha.tobytes():
                raise ValueError(f"Reinjected alpha differs from the original: {name}")

        path = run.artifact(f"checked/{name}", reapply, () if args.reuse_pilot else (f"raw/{name}",))
        validate_checked(path)
        restored[name] = path
    return restored


def assemble(run, manifest, pages, restored, davs, args, scale, upstream):
    packed = {}
    previous_level = None
    for relative, refs in pages.items():
        level, filename = relative.split("/")
        if level != previous_level:
            dav, source_pages = upstream.decode_pages(davs[level])
            metadata = [{key: p[key] for key in ("w", "h", "format")} for p in dav["pages"]]
            if metadata != manifest["levels"][level]["pages"]:
                raise ValueError(f"DAV page metadata differs from the manifest: {level}")
            previous_level = level
        original = source_pages[int(filename[5:-4])]
        exported = read_png(workspace_path(original_page(relative)), original.size)
        if exported.tobytes() != original.tobytes():
            raise ValueError(f"Exported page differs from the DAV: {relative}")

        names = sorted({ref["file"] for ref in refs} & restored.keys())

        def render(dest):
            images = {name: read_png(restored[name]) for name in names}
            image = assemble_page(original, refs, images, manifest["margin"], scale, args.background_alpha,
                                  args.gutter, upstream.pad_edges)
            image.save(dest)

        packed[relative] = run.artifact(f"atlases/{relative}", render, [f"checked/{name}" for name in names])
    return packed


def comparisons(run, jobs, restored, packed, profile, margin, scale):
    def resources(names):
        return [(name, core(read_png(workspace_path(ORIGINALS / "images" / name)), margin),
                 core(read_png(restored[name]), margin * scale)) for name in names]

    def pages(names):
        return [(name, read_png(workspace_path(original_page(name))), read_png(packed[name])) for name in names]

    for index, names in enumerate(batched(jobs, 18), 1):
        run.artifact(f"comparisons/images_{index:03}.png", lambda dest: comparison_sheet(resources(names), profile).save(dest),
                     [f"checked/{name}" for name in names])
    for index, names in enumerate(batched(packed, 4), 1):
        run.artifact(f"comparisons/atlases_{index:03}.png",
                     lambda dest: comparison_sheet(pages(names), profile, (640, 332), 2).save(dest),
                     [f"atlases/{name}" for name in names])


def verify_pilot(run, packed):
    checks = {}
    for relative, path in packed.items():
        reference = workspace_path(PACK / "retexture" / relative)
        image = read_png(reference)
        generated = read_png(path, image.size)
        checks[relative] = {"pixels_equal": image.tobytes() == generated.tobytes(),
                            "reference_sha256": sha256(reference), "output_sha256": sha256(path)}
    atomic_json(run.path / "pilot-verification.json", checks)
    if len(checks) != 11 or not all(check["pixels_equal"] for check in checks.values()):
        raise ValueError("Rebuilt pages differ from the approved pilot")
    run.log("pilot_verified", pages=len(checks), byte_identical=sum(
        check["reference_sha256"] == check["output_sha256"] for check in checks.values()))


def verify_candidate(candidate, plan_hash, paths):
    meta = load_json(candidate / "candidate.json")
    if meta["plan_sha256"] != plan_hash or set(meta["files"]) != set(paths):
        raise ValueError(f"Published candidate belongs to a different plan: {candidate}")
    entries = {path.relative_to(candidate).as_posix() for path in candidate.rglob("*") if workspace_path(path).is_file()}
    if entries != set(paths) | {"candidate.json"}:
        raise ValueError(f"Missing or extra files in candidate: {candidate}")
    for relative, digest in meta["files"].items():
        if sha256(candidate / relative) != digest:
            raise ValueError(f"Published candidate damaged: {relative}")


def publish(run, candidate, packed, prefix, plan_hash):
    staging = ensure_directory(CANDIDATES / f".{candidate.name}.staging")
    files = {}
    for relative, path in packed.items():
        key = f"{prefix}/{relative}"
        files[key] = sha256(path)
        target = workspace_path(staging / key)
        ensure_directory(target.parent)
        temporary = workspace_path(target.with_suffix(".copy.part"))
        temporary.unlink(missing_ok=True)
        if not target.is_file() or sha256(target) != files[key]:
            shutil.copyfile(path, temporary)
            temporary.replace(workspace_path(target))
    atomic_json(staging / "candidate.json", {"plan_sha256": plan_hash, "files": files, "run": run.path.name})
    verify_candidate(staging, plan_hash, files)
    staging.rename(workspace_path(candidate))


def options(argv):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--level", action="append", required=True, help="Level folder; repeat to select multiple levels")
    parser.add_argument("--category", action="append", choices=CATEGORIES)
    parser.add_argument("--image", action="append", help="Exact manifest name; repeat for targeted selections")
    for axis in ("width", "height"):
        parser.add_argument(f"--min-{axis}", type=int, default=1)
        parser.add_argument(f"--max-{axis}", type=int, default=sys.maxsize)
    parser.add_argument("--limit", type=int, help="Keep the first N unique names in sorted order")
    parser.add_argument("--profile", choices=PROFILES, default="anime-x4")
    parser.add_argument("--gpu", type=int, default=0)
    parser.add_argument("--background-alpha", choices=("lanczos", "nearest"), default="lanczos")
    parser.add_argument("--gutter", type=int, choices=range(5), default=0, help="RGB edge padding in HD pixels")
    parser.add_argument("--candidate", help="New version name in the local candidate folder")
    parser.add_argument("--resume", action="store_true", help="Resume the identical plan for this candidate")
    parser.add_argument("--dry-run", action="store_true", help="Print the selection without writing or starting a tool")
    parser.add_argument("--reuse-pilot", action="store_true", help="Reuse the approved Lvl-01 checked images, without inference")
    parser.add_argument("--verify-pilot", action="store_true", help="Require the full rebuilt pilot to match its 11 approved atlases")
    args = parser.parse_args(argv)
    if (args.gpu < 0 or (args.limit is not None and args.limit < 1)
            or not 1 <= args.min_width <= args.max_width or not 1 <= args.min_height <= args.max_height):
        parser.error("Invalid GPU index, limit or dimension range")
    if not args.dry_run and not args.candidate:
        parser.error("--candidate is required for execution")
    return args


def execute(args, manifest, jobs, pages, plan):
    scale, model = PROFILES[args.profile]
    candidate = workspace_path(CANDIDATES / args.candidate)
    run_path = workspace_path(RUNS / args.candidate)
    plan_path = workspace_path(run_path / "plan.json")
    if (plan_path.exists() or candidate.exists()) and not args.resume:
        raise ValueError(f"Version already exists: {args.candidate}; use --resume with the identical plan")
    plan["inputs"], davs = load_inputs(jobs, pages, args, model)
    plan["versions"] = {"python": sys.version.split()[0], "pillow": PIL.__version__}
    prefix = "reference" if scale == 1 else "retexture"
    with run_lock(run_path):
        if plan_path.exists():
            if not args.resume or load_json(plan_path) != plan:
                raise ValueError("The recorded plan differs, or --resume is missing; choose a new version")
        else:
            if candidate.exists():
                raise ValueError("The published candidate has no matching run plan")
            atomic_json(plan_path, plan)
        plan_hash = sha256(plan_path)
        if candidate.exists():
            verify_candidate(candidate, plan_hash, [f"{prefix}/{path}" for path in pages])
            Run(run_path).log("published_candidate_verified", plan_sha256=plan_hash)
            print(f"Candidate already verified: {candidate}")
            return
        run = Run(run_path)
        start = perf_counter()
        run.log("start", candidate=args.candidate, resume=args.resume, profile=args.profile, plan_sha256=plan_hash)
        try:
            sys.path.insert(0, str(REWOOLED))
            import retexture as upstream

            restored = restore(run, jobs, args, scale, model, manifest["margin"])
            packed = assemble(run, manifest, pages, restored, davs, args, scale, upstream)
            comparisons(run, jobs, restored, packed, args.profile, manifest["margin"], scale)
            if args.verify_pilot:
                verify_pilot(run, packed)
            verify_inputs(plan["inputs"])
            publish(run, candidate, packed, prefix, plan_hash)
        except BaseException as exc:
            run.log("failed", error=str(exc), seconds=round(perf_counter() - start, 6))
            raise
        timing = {stage: round(seconds, 3) for stage, seconds in run.seconds.items()}
        run.log("complete", seconds=round(perf_counter() - start, 3), stages=timing, counts=dict(run.counts))
        print(f"Candidate {candidate} | {len(jobs)} images | {len(packed)} pages | {perf_counter() - start:.2f} s")


def main(argv=None):
    args = options(argv)
    if Path(__file__).absolute().parent.name != "00_Tools" or not (ROOT / "01_Originals" / "manifest.json").is_file():
        raise ValueError(f"Install the pipeline in the HD workspace, not {ROOT}")
    if args.candidate:
        safe_name(args.candidate, r"[A-Za-z0-9][A-Za-z0-9_-]{0,63}")
    manifest = load_manifest()
    jobs, pages = select(manifest, args)
    scale, model = PROFILES[args.profile]
    selected_levels = {level.casefold() for level in args.level}
    if args.reuse_pilot and (selected_levels != {"lvl-01"} or args.profile != "anime-x4"):
        raise ValueError("--reuse-pilot requires Lvl-01 and anime-x4")
    if args.verify_pilot and (not args.reuse_pilot or len(jobs) != 529 or len(pages) != 11
                              or args.background_alpha != "lanczos" or args.gutter):
        raise ValueError("--verify-pilot requires the complete unmodified pilot layout and --reuse-pilot")
    if scale == 1 and (args.background_alpha != "lanczos" or args.gutter):
        raise ValueError("The original profile does not apply background or gutter processing")
    plan = {"candidate": args.candidate, "profile": args.profile, "scale": scale, "model": model,
            "gpu": args.gpu if model and not args.reuse_pilot else None, "margin": manifest["margin"],
            "background_alpha": args.background_alpha, "gutter": args.gutter, "reuse_pilot": args.reuse_pilot,
            "verify_pilot": args.verify_pilot, "images": jobs, "pages": list(pages),
            "counts": {"unique_images": len(jobs), "pages": len(pages),
                       "selected_placements": sum(ref["file"] in jobs for refs in pages.values() for ref in refs),
                       "total_placements": sum(map(len, pages.values()))}}
    if args.dry_run:
        print(json.dumps(plan, ensure_ascii=False, indent=2))
    else:
        if len(jobs) == len(manifest["files"]):
            raise ValueError("Full restoration is pending user approval; use --dry-run or a smaller selection")
        execute(args, manifest, jobs, pages, plan)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError) as error:
        sys.exit(f"Pipeline stopped: {error}")
