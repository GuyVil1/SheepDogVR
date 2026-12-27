"""Data-only Classic pack catalogue. The validator never imports from a pack."""
import argparse
import hashlib
import json
import re
import stat
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
TYPES = ("audio", "textures", "enhanced")
TARGETS = ("pcvr", "quest")
INTRO = "Opening/Introduction_generique_trailer.wav"
JUNGLE = "Jungle_v1_Remastered.wav"
IDENTIFIER = re.compile(r"[a-z0-9][a-z0-9-]{0,47}")
VERSION = re.compile(r"\d{1,5}\.\d{1,5}\.\d{1,5}", re.ASCII)


def require(ok, message):
    if not ok:
        raise ValueError(str(message))


def plain(path):
    info = path.lstat()
    require(not (getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT)
            and (stat.S_ISDIR(info.st_mode) or stat.S_ISREG(info.st_mode)), "Link or special file: " + path.name)
    return path


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def unique(items):
    result = {}
    for key, value in items:
        require(key not in result, "Duplicate JSON field")
        result[key] = value
    return result


def read(path):
    require(plain(path).stat().st_size <= 512 * 1024, "Manifest too large")
    obj = json.loads(path.read_text(encoding="utf-8-sig"), object_pairs_hook=unique)
    require(isinstance(obj, dict), "Expected JSON object")
    return obj


def write_new(path, data):
    with path.open("x", encoding="ascii") as out:
        json.dump(data, out, ensure_ascii=True, indent=2)


def inventory(root):
    paths = {}
    seen = set()

    def visit(folder, depth):
        require(depth <= 2, "Unexpected subdirectory")
        for path in plain(folder).iterdir():
            plain(path)
            name = path.relative_to(root).as_posix()
            require(name.casefold() not in seen and len(seen) < 700, "Duplicate or excessive entries")
            seen.add(name.casefold())
            if path.is_dir():
                visit(path, depth + 1)
            elif name != "pack.json":
                paths[name] = path

    visit(root, 0)
    return paths


def check_wave(path, intro):
    size = path.stat().st_size
    require(44 <= size <= 256 * 1024**2, path.name)
    with path.open("rb") as stream:
        require(stream.read(12) == struct.pack("<4sI4s", b"RIFF", size-8, b"WAVE"), path.name)
        rate = 0
        for _ in range(128):
            kind, n = struct.unpack("<4sI", stream.read(8))
            end = stream.tell() + n
            require(end <= size, path.name)
            if kind == b"fmt ":
                require(n >= 16, path.name)
                fmt, ch, rate, byte_rate, block, bits = struct.unpack("<HHIIHH", stream.read(16))
                require((fmt, ch, block, bits) == (1, 2, 4, 16) and rate in (44100, 48000)
                        and byte_rate == 4 * rate, path.name)
            elif kind == b"data":
                require(rate and n % 4 == 0 and n >= 4 * rate * (12 if intro else 1), path.name)
                return
            stream.seek(end + n % 2)
    raise ValueError(path.name)


def audio_names(files):
    tracks = read(HERE / "tracks.json")
    expected = {"Remastered/" + name for name in tracks.values()}
    if "Opening/" + JUNGLE in files:
        expected.remove("Remastered/" + JUNGLE)
        expected.add("Opening/" + JUNGLE)
    # A separate, local title pair does not make the 13-track selector available.
    if set(files) == {INTRO, "Opening/" + JUNGLE}:
        return set(files)
    if INTRO in files:
        expected.add(INTRO)
    return expected


def atlas_sizes(game, recipe):
    from war_meshes import read_dav
    dims = {}
    for scene in sorted({path.split("/")[1] for path in recipe["atlases"]}):
        pages = read_dav(game / "Levels" / scene / (scene+".DAV"))["pages"]
        for i, page in enumerate(pages):
            dims[f"retexture/{scene}/page_{i:02}.png"] = (page["w"]*4, page["h"]*4)
    require(set(dims) == set(recipe["atlases"]) and len(dims) == 289, "Wrong game layout")
    return dims


def check_png(path, size):
    from PIL import Image
    require(path.stat().st_size <= 32*1024**2, "Oversize PNG")
    with Image.open(path, formats=["PNG"]) as image:
        require(image.size == size and image.mode == "RGBA" and not image.is_animated, path.name)
        image.verify()
    with Image.open(path, formats=["PNG"]) as image:
        image.load()


def check_files(folder, kind, game, key, declared=None):
    files = inventory(folder)
    if kind == "audio":
        expected = audio_names(files)
    else:
        require(kind == "textures", "Enhanced reserved")
        recipe = read(HERE / "hd-v01-recipe.json")
        require(recipe["source_key"] == key, "Incompatible PC PAL edition")
        expected = set(recipe["atlases"])
    require(set(files) == expected, "Missing, extra or incorrectly named file")
    if declared is not None:
        require(isinstance(declared, dict) and set(declared) == expected, "Unexpected manifest entries")
    records = {}
    dims = atlas_sizes(game, recipe) if kind == "textures" else {}
    for name, f in sorted(files.items()):
        if kind == "audio":
            check_wave(f, name == INTRO)
        else:
            check_png(f, dims[name])
        records[name] = {"bytes": f.stat().st_size, "sha256": digest(f)}
        if declared is not None:
            require(declared[name] == records[name], "Integrity: " + name)
    return records


def check_header(meta, folder, kind, target, key):
    require(meta.get("schema") == 2 and meta.get("type") == kind, "Schema/type")
    require(IDENTIFIER.fullmatch(folder.parent.name) and VERSION.fullmatch(folder.name)
            and meta.get("id") == folder.parent.name and meta.get("version") == folder.name, "Identity")
    platforms = meta.get("platforms")
    require(isinstance(platforms, list) and target in platforms and set(platforms) <= set(TARGETS)
            and meta.get("requires") == ["classic-" + kind + "-1"], "Unsupported platform or capability")
    for field in ("name", "origin", "author", "license"):
        require(isinstance(meta.get(field), str) and 0 < len(meta[field].strip()) <= 256, field)
    if kind == "textures":
        require(meta.get("source_key") == key, "Wrong source_key")


def choose(folder, kind, target, game, key, choice):
    candidates = []
    errors = []
    for group in plain(folder).iterdir():
        try:
            require(plain(group).is_dir() and IDENTIFIER.fullmatch(group.name), "Unexpected pack directory")
            for version in group.iterdir():
                if choice and choice != group.name + "/" + version.name:
                    continue
                try:
                    meta = read(plain(version) / "pack.json")
                    check_header(meta, version, kind, target, key)
                    require(isinstance(meta.get("files"), dict), "Missing files")
                    check_files(version, kind, game, key, meta["files"])
                    candidates.append(version)
                except (OSError, ValueError, TypeError, RecursionError, struct.error, SyntaxError) as err:
                    errors.append(str(err))
        except (OSError, ValueError) as err:
            errors.append(str(err))
    if len(candidates) == 1:
        return {"state": "ready", "path": str(candidates[0])}
    if len(candidates) > 1:
        return {"state": "conflict", "error": "Select id/version in selection.json"}
    if choice or errors:
        return {"state": "invalid", "error": errors[0] if errors else "Pack not installed"}
    return {"state": "absent"}


def resolve(root, target, game, key):
    root.mkdir(parents=True, exist_ok=True)
    plain(root)
    config = root / "selection.json"
    try:
        selected = read(config) if config.exists() else {}
    except (OSError, ValueError, RecursionError):
        selected = {"audio": "original", "textures": "original"}
    result = {"source_key": key, "enhanced": {"state": "reserved"}}
    for kind in TYPES:
        try:
            folder = root / kind
            folder.mkdir(exist_ok=True)
            plain(folder)
            if kind == "enhanced":
                continue
            choice = selected.get(kind)
            if choice == "original":
                result[kind] = {"state": "original"}
            elif choice == "legacy":
                result[kind] = {"state": "absent"}
            else:
                result[kind] = choose(folder, kind, target, game, key, choice)
        except (OSError, ValueError, TypeError) as err:
            result[kind] = {"state": "invalid", "error": str(err)}
    return result


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("verb", choices=["resolve", "create", "generate"])
    parser.add_argument("--root", type=Path, required=True)
    parser.add_argument("--game", type=Path)
    parser.add_argument("--target", choices=TARGETS, default="pcvr")
    parser.add_argument("--out", type=Path)
    parser.add_argument("--origin")
    parser.add_argument("--author")
    parser.add_argument("--license")
    args = parser.parse_args()
    require(sys.flags.isolated, "Use python -I -B")
    sys.path.insert(0, str(HERE))
    from upscale import source_key, generate
    game = args.game.absolute() if args.game else None
    key = source_key(game) if game else None
    root = args.root.absolute()
    if args.verb == "create":
        kind = root.parent.parent.name
        require(kind in ("textures", "audio"), "Expected audio or textures/id/version")
        plain(root.parent.parent)
        plain(root.parent)
        plain(root)
        meta = dict(schema=2, id=root.parent.name, name=root.parent.name, version=root.name, type=kind,
                    platforms=list(TARGETS), requires=["classic-"+kind+"-1"], origin=args.origin,
                    author=args.author, license=args.license)
        if kind == "textures":
            require(game, "--game is required")
            meta["source_key"] = key
        check_header(meta, root, kind, args.target, key)
        meta["files"] = check_files(root, kind, game, key)
        write_new(root / "pack.json", meta)
        print("Created pack.json:", len(meta["files"]))
        return
    require(game and args.out, "--game and --out are required")
    if args.verb == "generate":
        destination = root / "textures" / "local-anime" / "1.0.0"
        if not destination.exists():
            destination.parent.mkdir(exist_ok=True, parents=True)
            plain(root)
            plain(root / "textures")
            plain(destination.parent)
            from uuid import uuid4
            build = root / ("prepare-"+uuid4().hex)
            generate(game, build, build.with_suffix(".stop"), key, True, None)
            files = check_files(build, "textures", game, key)
            # Retain generation provenance; the original schema-1 cache stays intact.
            meta = read(build / "pack.json")
            meta.update(schema=2, type="textures", id="local-anime", version="1.0.0",
                        platforms=list(TARGETS), requires=["classic-textures-1"], author="local",
                        origin="local PC PAL", license="private", name="Anime x4", files=files)
            (build / "pack.json").write_text(json.dumps(meta, indent=2), encoding="ascii")
            build.rename(destination)
    write_new(args.out, resolve(root, args.target, game, key))


if __name__ == "__main__":
    main()
