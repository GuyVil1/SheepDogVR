"""Assemble isolated Classic inputs from pinned independent packages. No Manager or game data."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import zipfile

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
PC = "SheepDogVR-Windows-x64.zip"
APK = "SheepDogVR-0.0.9-polish.3-arm64.apk"
LIB = {"lib/arm64-v8a/"+x for x in ("libmain.so","libSDL3.so","libc++_shared.so","libopenxr_loader.so")}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def require(ok, message):
    if not ok:
        raise ValueError(message)


def stage(dest, edition):
    base = REPO / "out/launch/download"
    win = base / PC
    apk = base / APK
    require(sha(win.read_bytes()) == "3c9a5cb4e52ef45f587ec1b30c091548ebc9ceaa31cc19e8f4400a8fd226533c", PC)
    require(sha(apk.read_bytes()) == "f8dfc69c9273725a5f54b5b281efedc9e61f4c1f482ee18adfbf0582a5f87c45", APK)
    package = dest / edition
    package.mkdir()
    with zipfile.ZipFile(win) as z:
        for name in z.namelist():
            if name.startswith(("licenses/", "runtime/anime/", "runtime/python/", "runtime/upscale/")) or (
                    edition == "PCVR" and name in ("runtime/SheepD3D.exe","runtime/SheepLauncher.exe","runtime/vr-defaults.txt")):
                z.extract(name, package)
    for name in ("catalog.py","tracks.json"):
        shutil.copyfile(HERE / name, package / "runtime/upscale" / name)
    for name in ("audio", "textures", "enhanced"):
        (package/"packs"/name).mkdir(parents=True)
    for f in ("packs.md","classic-install.md"):
        shutil.copyfile(REPO/"docs"/f, package/f)
    shutil.copyfile(HERE/"New-Pack.ps1",package/"New-Pack.ps1")
    shutil.copytree(HERE/"templates",package/"templates")
    if edition == "PCVR":
        shutil.copyfile(REPO/"docs/classic-toon.md",package/"classic-toon.md")
        shutil.copyfile(HERE/"Install-PCVR.ps1",package/"Install-PCVR.ps1")
        shutil.copyfile(REPO/"out/Classic/classic-120/PCVR/Release/SheepD3D.exe",package/"runtime/SheepD3D.exe")
        return
    for name in ("quest-000/QuestDevice.ps1", "quest-003/Transfer-OriginalData.ps1",
                 "quest-008/Transfer-HD.ps1", "quest-009/Transfer-Audio.ps1"):
        target = package/"tools"/name
        target.parent.mkdir(parents=True,exist_ok=True)
        shutil.copyfile(REPO/"Quest/tools"/name,target)
    shutil.copyfile(HERE/"Install-Quest.ps1",package/"Install-Quest.ps1")
    # Keep the Android manifest, Java sources and four native libraries unchanged.
    app = dest/"app"
    tools = REPO/"Quest/tools"
    shutil.copytree(tools/"quest-002/app", app, ignore=shutil.ignore_patterns("build",".gradle","local.properties"))
    shutil.copyfile(tools/"quest-006/AndroidManifest.xml",app/"src/main/AndroidManifest.xml")
    shutil.copyfile(tools/"quest-004/FlatActivity.java",app/"src/main/java/org/sheepdogvr/bootstrap/FlatActivity.java")
    java = Path("SDL/android-project/app/src/main/java")
    shutil.copytree(REPO/"Quest/build-quest-008/native"/java, dest/"native"/java)
    with zipfile.ZipFile(apk) as z:
        for name in z.namelist():
            if name in LIB:
                output = dest/"native/verified"/name[4:]
                output.parent.mkdir(exist_ok=True,parents=True)
                output.write_bytes(z.read(name))
            if name.startswith("assets/licenses/"):
                z.extract(name,app/"src/main")
    gradle = app/"build.gradle"
    text = gradle.read_text(encoding="utf-8")
    require("gameplay ? 17 :" in text and "'0.0.9-polish.3'" in text,"Gradle reference")
    gradle.write_text(text.replace("gameplay ? 17 :", "gameplay ? 18 :").replace(
        "'0.0.9-polish.3'", "'0.0.9-classic.4'"), encoding="utf-8")


def finish(dest,edition):
    package=dest/edition
    if edition == "Quest":
        with zipfile.ZipFile(package/"SheepDogVR-0.0.9-classic.4-arm64.apk") as new, zipfile.ZipFile(
                REPO/"out/launch/download"/APK) as before:
            require({n for n in new.namelist() if n.startswith("lib/")}==LIB, "ARM64 libraries")
            for name in LIB:
                require(new.read(name)==before.read(name),name)
            require(new.read("classes.dex")==before.read("classes.dex"),"DEX changed")
            require({n for n in new.namelist() if n.startswith("assets/")} ==
                    {n for n in before.namelist() if n.startswith("assets/licenses/")}, "APK content")
    else:
        with zipfile.ZipFile(REPO/"out/launch/download"/PC) as original:
            engine=(REPO/"out/Classic/classic-120/PCVR/Release/SheepD3D.exe").read_bytes()
            require((package/"runtime/SheepD3D.exe").read_bytes()==engine!=original.read("runtime/SheepD3D.exe"),"Release PCVR")
            for name in ("runtime/SheepLauncher.exe","runtime/vr-defaults.txt"):
                require((package/name).read_bytes()==original.read(name),name)
    if edition=="PCVR":
        import json
        opening=json.loads((REPO/"Tools/opening.json").read_text())
        expected={"runtime/Audio/Opening/"+k:v.lower() for k,v in opening.items()}
        require({f.relative_to(package).as_posix():sha(f.read_bytes()) for f in package.rglob("*")
                 if f.is_file() and f.suffix.lower()==".wav"}==expected,"Opening WAVs")
    rows=[]
    for f in sorted(package.rglob("*")):
        if not f.is_file() or f==package/"package.sha256":
            continue
        name=f.relative_to(package).as_posix()
        require((edition=="PCVR" or f.suffix.lower()!=".wav") and f.suffix.lower() not in {".bsv",".bsm",".iso",".dav",".war",".ogg",".dat",".pfx",
                ".keystore",".jks",".sav",".png",".jpg",".log",".pem",".key",".mp3",".webp"} and
                "manager" not in name.lower() and not name.startswith("packs/"),name)
        rows.append(sha(f.read_bytes())+" *"+name+"\n")
    (package/"package.sha256").write_text("".join(rows),encoding="ascii")
    archive=dest/("SheepDogVR-Windows-x64.zip" if edition=="PCVR" else "SheepDogVR-Classic-Quest-windows-x64.zip")
    with zipfile.ZipFile(archive,"x",compression=zipfile.ZIP_DEFLATED) as z:
        for f in sorted(package.rglob("*")):
            # The historical PCVR update reader accepts file entries only.
            if f.is_file() or edition == "Quest":
                z.write(f,f.relative_to(package).as_posix())
    with zipfile.ZipFile(archive) as z:
        require(z.testzip() is None, "ZIP verification")
    (dest/"SHA256SUMS.txt").write_text(sha(archive.read_bytes())+" *"+archive.name+"\n",encoding="ascii")
    print(archive,archive.stat().st_size,sha(archive.read_bytes()))


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("step", choices=["stage","finish"])
    parser.add_argument("root",type=Path)
    parser.add_argument("edition",choices=["PCVR","Quest"])
    args=parser.parse_args()
    require(args.root.resolve().is_relative_to((REPO/"out/Classic").resolve()),"Use an isolated Classic directory")
    (stage if args.step=="stage" else finish)(args.root,args.edition)
