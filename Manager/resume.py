"""Resume the RC6 Anime pass without publishing an incomplete pack."""
import json
import sys
from pathlib import Path
import upscale as rc

infer = rc.anime_tiles


def restored(cache, names, stamp):
    try:
        hashes = json.loads(stamp.read_text())
        return set(hashes) == set(names) and all(
            rc.sha256_file(cache / name) == hashes[name] for name in names)
    except (OSError, ValueError, TypeError):
        return False


def tiles(work, names, accelerator, model, stop):
    cache = work.parent / ("resume-" + rc.sha256_file(rc.RECIPE))
    cache.mkdir(exist_ok=True)
    for i in range(0, len(names), 96):
        rc.cancelled(stop)
        batch = names[i:i + 96]
        stamp = cache / f"{i}.json"
        print(f"GPU {i}/{len(names)}", flush=True)
        if restored(cache, batch, stamp):
            print(f"RESUMED {i}")
            continue
        result = infer(work, batch, accelerator, model, stop)
        for name in batch:
            (result / name).replace(cache / name)
        result.rmdir()
        temp = stamp.with_suffix(".tmp")
        temp.write_text(json.dumps({n: rc.sha256_file(cache / n) for n in batch}))
        temp.replace(stamp)
    return cache


def normalize(pack, recipe):
    from PIL import Image
    import io
    import hashlib
    for name, expected in recipe["atlases"].items():
        target = pack / name
        if rc.sha256_file(target) == expected:
            continue
        with Image.open(target) as image:
            encoded = io.BytesIO()
            image.save(encoded, format="PNG", compress_level=6)
        if hashlib.sha256(encoded.getvalue()).hexdigest() != expected:
            raise ValueError(f"HD-v0.1 SHA-256: {name}")
        temp = target.with_suffix(".tmp")
        temp.write_bytes(encoded.getvalue())
        temp.replace(target)


def anime(game, levels, work, root, recipe, stop):
    details = original(game, levels, work, root, recipe, stop)
    normalize(root, recipe)
    return details


original = rc.anime
rc.anime = anime

if __name__ == "__main__":
    game, pack, stop, key, previous = sys.argv[1:]
    previous = Path(previous)
    if (previous / 'pack.json').exists():
        # Re-encode only the named atlas files into a separate directory.
        import shutil
        try:
            plan = json.loads(rc.RECIPE.read_text())
            meta = json.loads((previous / 'pack.json').read_text())
            if meta['source_key'] == key == plan['source_key'] and meta['method'] == 'anime-hdv01-x4':
                with rc.workspace(Path(pack).parent, 'normalize-') as tmp:
                    for rel in plan['atlases']:
                        dst = tmp / rel
                        dst.parent.mkdir(exist_ok=True, parents=True)
                        shutil.copyfile(previous / rel, dst)
                    normalize(tmp, plan)
                    (tmp / 'pack.json').write_text(json.dumps(meta))
                    Path(pack).mkdir()
                    for obj in tmp.iterdir():
                        obj.rename(Path(pack) / obj.name)
                    sys.exit(0)
        except (OSError, KeyError, ValueError):
            print("Recovering from original files")
    rc.anime_tiles = tiles
    try:
        rc.generate(Path(game), Path(pack), Path(stop), key, True)
    except rc.Cancelled:
        sys.exit(2)
