"""Copy and verify the autonomous HD-v0.1 test data without starting Rewooled."""

import sys

sys.dont_write_bytecode = True

import argparse
import shutil
from pathlib import Path

from hd_pipeline import (BENCH, CANDIDATES, ROOT, atomic_json, ensure_directory, load_json, load_manifest,
                         sha256, workspace_path)


def copy_checked(source, target, digest):
    source, target = workspace_path(source), workspace_path(target)
    if sha256(source) != digest:
        raise ValueError(f"Source SHA-256 mismatch: {source}")
    if not target.is_file():
        ensure_directory(target.parent)
        part = workspace_path(target.with_suffix(target.suffix + ".part"))
        shutil.copyfile(source, part)
        if sha256(part) != digest:
            raise ValueError(f"Failed to copy: {source}")
        part.rename(workspace_path(target))
    if sha256(target) != digest:
        raise ValueError(f"Bench SHA-256 mismatch: {target}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--base-only", action="store_true", help="Prepare PC data while the candidate is building")
    args = parser.parse_args()
    if Path(__file__).absolute().parent.name != "00_Tools" or not (ROOT / "01_Originals" / "manifest.json").is_file():
        raise ValueError(f"Install the tool in the HD workspace, not {ROOT}")
    integrity = load_json(BENCH / "Integrity.json")
    if sha256(BENCH / "Runtime/SheepD3D.exe") != integrity["engineSHA256"] or len(integrity["data"]) != 563:
        raise ValueError("Invalid classic bench reference")
    data = BENCH / "FullData"
    for relative, digest in integrity["data"].items():
        copy_checked(BENCH / "OriginalData" / relative, data / relative, digest)
    if args.base_only:
        print("563 base files verified for FullData")
        return
    name = "HD-v0.1"
    candidate = CANDIDATES / name
    metadata = load_json(candidate / "candidate.json")
    manifest = load_manifest()
    keys = {f"retexture/{level}/page_{index:02}.png" for level, layout in manifest["levels"].items()
            for index in range(len(layout["pages"]))}
    if len(keys) != 289 or len(manifest["levels"]) != 23 or set(metadata["files"]) != keys or metadata["run"] != name:
        raise ValueError("Unexpected HD-v0.1 atlas inventory")
    for relative, digest in metadata["files"].items():
        copy_checked(candidate / relative, data / relative, digest)
    actual = {file.relative_to(data).as_posix() for file in data.rglob("*") if workspace_path(file).is_file()}
    if actual != set(integrity["data"]) | keys:
        raise ValueError("Unexpected files in the new test data")
    record = {"candidate": name, "candidate_sha256": sha256(candidate / "candidate.json"), "files": metadata["files"]}
    path = workspace_path(BENCH / "FullIntegrity.json")
    if path.exists():
        if load_json(path) != record:
            raise ValueError("Existing FullIntegrity is for a different candidate")
    else:
        atomic_json(path, record)
    print(f"FullData verified: {len(integrity['data'])} base files and {len(keys)} atlases in 23 levels")


if __name__ == "__main__":
    try:
        main()
    except (OSError, KeyError, ValueError) as error:
        sys.exit(f"Bench preparation stopped: {error}")
