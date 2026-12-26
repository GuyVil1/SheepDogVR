"""Stage the Python and Pillow runtime used by the local PNG worker."""

import argparse
import shutil
import sys
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

import PIL


def stage(destination):
    root = Path(sys.base_prefix)
    abi = f"python{sys.version_info.major}{sys.version_info.minor}"
    destination.mkdir()
    for name in ("python.exe", f"{abi}.dll", "vcruntime140.dll", "vcruntime140_1.dll"):
        shutil.copyfile(root / name, destination / name)
    shutil.copyfile(root / "LICENSE.txt", destination / "LICENSE-Python.txt")
    library = root / "Lib"
    excluded = {"test", "tests", "__pycache__", "ensurepip", "site-packages", "venv", "turtledemo", "tkinter", "idlelib"}
    with ZipFile(destination / f"{abi}.zip", "w", ZIP_DEFLATED) as archive:
        for path in sorted(library.rglob("*.py")):
            relative = path.relative_to(library)
            if not excluded.intersection(relative.parts):
                archive.write(path, relative.as_posix())
    (destination / f"{abi}._pth").write_text(f"{abi}.zip\n.\n../upscale\n", encoding="ascii")
    pillow = Path(PIL.__file__).parent
    installed = destination / "PIL"
    installed.mkdir()
    for path in sorted(pillow.glob("*.py")) + sorted(pillow.glob("_imaging.*.pyd")):
        shutil.copyfile(path, installed / path.name)
    notices = next(pillow.parent.glob("pillow-*.dist-info/licenses/LICENSE"))
    shutil.copyfile(notices, destination / "LICENSE-Pillow.txt")


def pack_zip(directory, output):
    with ZipFile(output, "x", ZIP_DEFLATED, compresslevel=5) as archive:
        for file in sorted(directory.rglob("*")):
            if file.is_file():
                archive.write(file, file.relative_to(directory).as_posix())


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("stage").add_argument("destination", type=Path)
    zipper = commands.add_parser("zip")
    zipper.add_argument("directory", type=Path)
    zipper.add_argument("output", type=Path)
    args = parser.parse_args()
    if args.command == "stage":
        stage(args.destination)
    else:
        pack_zip(args.directory, args.output)
