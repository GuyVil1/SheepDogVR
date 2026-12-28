from pathlib import Path
import hashlib,json,struct
def index(root):
    paths=sorted((f for f in root.rglob("*") if f.is_file() and f.relative_to(root).parts[0] in
                 ("Levels","References","Voices","Musics","Bonus")),key=lambda f:f.relative_to(root).as_posix())
    data="".join("%s\t%d\t%s\n"%(f.relative_to(root).as_posix(),f.stat().st_size,
              hashlib.sha256(f.read_bytes()).hexdigest()) for f in paths).encode("ascii")
    return data

import sys,shutil,zipfile
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
import stage
def modify(p,a,b):
    s=p.read_text(encoding="utf-8")
    stage.require(s.count(a)==1,a)
    p.write_text(s.replace(a,b),encoding="utf-8")

def prepare(dest,root,test):
    app=dest/"app"
    main=app/"src/main"
    java=main/"java/org/sheepdogvr/bootstrap"
    win=stage.REPO/"out/launch/download"/stage.PC
    stage.require(stage.sha(win.read_bytes())=="3c9a5cb4e52ef45f587ec1b30c091548ebc9ceaa31cc19e8f4400a8fd226533c","RC8")
    if test:
        java.mkdir(parents=True)
        for f in ("settings.gradle","build.gradle"):
            shutil.copyfile(stage.REPO/"Quest/tools/quest-002/app"/f,app/f)
        modify(app/"build.gradle","'org.sheepdogvr.original'","'org.sheepdogvr.assistantcheck'")
        (main/"AndroidManifest.xml").write_text("""<manifest xmlns:android="http://schemas.android.com/apk/res/android">
        <application android:allowBackup="false" android:label="Classic isolated check"/>
        <instrumentation android:name="org.sheepdogvr.bootstrap.ImportCheck" android:targetPackage="org.sheepdogvr.assistantcheck"/>
        </manifest>""",encoding="utf-8")
    else:
        stage.stage(dest,"Quest")
        shutil.copyfile(stage.REPO/"out/Classic/classic-120/Quest/release-main.so",
                        dest/"native/verified/arm64-v8a/libmain.so")
        modify(app/"build.gradle","gameplay ? 18 :","gameplay ? 23 :")
        # Use the same Android identity in the non-debuggable release variant.
        modify(app/"build.gradle","    buildFeatures", "    buildTypes { release { signingConfig = signingConfigs.debug } }\n    buildFeatures")
        modify(app/"build.gradle","'0.0.9-classic.4'","'1.2.0-classic.9'")
        for name in ("ClassicUpdate.java","UpdateResult.java"):
            shutil.copyfile(HERE/name,java/name)
        manifest=main/"AndroidManifest.xml"
        modify(manifest,'    <application ','''    <uses-permission android:name="android.permission.INTERNET"/>
    <uses-permission android:name="android.permission.REQUEST_INSTALL_PACKAGES"/>
    <application android:usesCleartextTraffic="false" ''')
        modify(manifest,'    </application>','''        <activity android:name=".UpdateResult" android:exported="false"/>
    </application>''')
        modify(manifest,'<category android:name="android.intent.category.LAUNCHER"/>','')
        modify(manifest,'<activity android:name=".EngineActivity"',"""<activity android:name=".SetupActivity" android:exported="true" android:launchMode="singleTask"
            android:configChanges="orientation|screenLayout|screenSize|smallestScreenSize|keyboard|keyboardHidden|navigation|density|uiMode">
            <intent-filter>
                <action android:name="android.intent.action.MAIN"/>
                <category android:name="android.intent.category.LAUNCHER"/>
                <category android:name="com.oculus.intent.category.2D"/>
            </intent-filter>
        </activity>
        <activity android:name=".EngineActivity\"""")
    for f in ("ImportCore.java","Joliet.java","ImportCheck.java" if test else "SetupActivity.java"):
        shutil.copyfile(HERE/f,java/f)
    data=index(root)
    stage.require(stage.sha(data)=="bed8a2d2dc35785fcceb7e18bebb77981de48d5aa6cb0b02389ec9c15e8c8bb2","Expected verified PAL game folder")
    with zipfile.ZipFile(win) as z:
        z.extract("runtime/upscale/war_meshes.py",dest)
        recipe=json.loads(z.read("runtime/upscale/hd-v01-recipe.json"))
    sys.path.insert(0,str(dest/"runtime/upscale"))
    from war_meshes import read_dav
    for scene in sorted({p.split("/")[1] for p in recipe["atlases"]}):
        pages=read_dav(root/"Levels"/scene/(scene+".DAV"))["pages"]
        for i,page in enumerate(pages):
            name="retexture/%s/page_%02d.png"%(scene,i)
            stage.require(name in recipe["atlases"],name)
            data+=("atlas\t%s\t%d\t%d\n"%(name,4*page["w"],4*page["h"])).encode("ascii")
    for name in json.loads((HERE.parent/"tracks.json").read_text()).values():
        data+=("audio\t"+name+"\n").encode("ascii")
    (main/"assets").mkdir(exist_ok=True)
    (main/"assets/classic.tsv").write_bytes(data)

def audit(dest,apk,test):
    with zipfile.ZipFile(apk) as z, zipfile.ZipFile(stage.REPO/"out/launch/download"/stage.APK) as before:
        required=set() if test else stage.LIB
        stage.require({n for n in z.namelist() if n.startswith("lib/")}==required,"ARM64 libraries")
        for n in required:
            if n.endswith("/libmain.so"):
                native=(stage.REPO/"out/Classic/classic-120/Quest/release-main.so").read_bytes()
                stage.require(z.read(n)==native!=before.read(n),n)
            else:
                stage.require(z.read(n)==before.read(n),n)
        assets=set() if test else {n for n in before.namelist() if n.startswith("assets/licenses/")}
        # No additional WAVs, alternate casing, duplicate entries or audio in the isolated importer.
        opening=set() if test else {"assets/Audio/Opening/Introduction_generique_trailer.wav",
                                    "assets/Audio/Opening/Jungle_v1_Remastered.wav"}
        stage.require(len(set(z.namelist()))==len(z.namelist()),"Duplicate APK entries")
        stage.require({n for n in z.namelist() if n.lower().endswith(".wav")}==opening,"Title audio")
        allowed=assets|{"assets/classic.tsv"}|opening
        stage.require({n for n in z.namelist() if n.startswith("assets/")}==allowed,"APK assets")
        for n in allowed:
            stage.require(z.read(n)==(dest/"app/src/main"/n).read_bytes(),n)
        stage.require(not z.testzip() and not any(n.lower().endswith((".iso",".dav",".war",".sav",".keystore",".png",".jpg",".exe",".bin",".param")) for n in z.namelist()),"Unexpected content")
        print("Checked APK:",len(z.namelist()),"entries,",len(required),"checked native libraries")

if __name__=="__main__":
    cmd,d,path,mode=sys.argv[1:]
    dest=Path(d).resolve()
    stage.require(dest.is_relative_to((stage.REPO/"out/Classic").resolve()),"Use an isolated Classic directory")
    (prepare if cmd=="prepare" else audit)(dest,Path(path),mode=="test")
