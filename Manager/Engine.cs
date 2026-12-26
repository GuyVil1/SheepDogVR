using System;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Text;
using System.Net;
using System.Collections.Generic;
using System.Diagnostics;
using System.Reflection;
using System.Text.RegularExpressions;
using System.Security.Cryptography;
using System.Web.Script.Serialization;
using static System.IO.Path;

[assembly: AssemblyVersion("1.1.0.0")]
namespace SheepDogVR {
public sealed class Item {
    public string version, file, sha256, edition;
    public long bytes;
    public bool Valid(string path) {
        return File.Exists(path) && new FileInfo(path).Length == bytes &&
            String.Equals(Files.Sha256(path),sha256,StringComparison.OrdinalIgnoreCase);
    }
}
internal sealed partial class Engine {
    public const string Version = "1.1.0";
    static Engine() {
        // The standalone .NET Framework host otherwise offers only SSL 3.0 and TLS 1.0.
        ServicePointManager.SecurityProtocol = SecurityProtocolType.Tls12;
    }
    const string Repo = "GuyVil1/SheepDogVR";
    public readonly string root, core, home;
    public readonly LocalGame local;
    public Action<int,string> progress = (p,t)=>{};
    int previous=-1;
    string last="";
    void Progress(string label,long done,long total){
        int p=total<=0?-1:(int)Math.Min(100,done*100/total);
        if(p==previous&&label==last)return;
        previous=p;last=label;
        progress(p,label);
    }
    public Action<string> report = x=>{};
    public volatile string stop;
    public Dictionary<string,Item> catalog;
    string tag = "manager-v" + Version;
    readonly JavaScriptSerializer json = new JavaScriptSerializer {MaxJsonLength=8000000};
    public string L(string fr,string en) { return english ? en : fr; }
    public bool english;
    public string PathOf(string name) { return Combine(root,name); }
    string Read(string name) { return File.Exists(PathOf(name)) ? File.ReadAllText(PathOf(name)).Trim() : ""; }
    public string Source {get {return Read("source.txt");}}
    public string Pc {get {
        var dir = Read("pc.txt");
        if (dir=="") dir=home;
        if(!File.Exists(Combine(dir,@"runtime\SheepD3D.exe"))) return "";
        return dir;
    }}
    public string PcVersion {get {try{return Pc==""?"—":Releases.PackageAt(Pc).Version;}catch{return "?";}}}
    public Engine(string data,string profile,string app) {
        root=data; home=app;
        Directory.CreateDirectory(root);
        local=new LocalGame(profile);
        english=Read("language")=="en";
        core=ExtractCore();
        catalog=json.Deserialize<Dictionary<string,Item>>(File.ReadAllText(Combine(core,"baseline.json")));
    }
    public void FindLegacy(){
        if(Read("pc.txt")!="")return;
        var link=Combine(Environment.GetFolderPath(Environment.SpecialFolder.Programs),"SheepDogVR.lnk");
        if(!File.Exists(link))return;
        try{
            dynamic shell=Activator.CreateInstance(Type.GetTypeFromProgID("WScript.Shell"));
            string file=shell.CreateShortcut(link).TargetPath;
            if(GetFileName(file)!="SheepDogVR.exe"||!File.Exists(file))return;
            var versions=new Releases(GetDirectoryName(file));
            Adopt(versions.DirectoryFor(versions.State().Active));
        }catch(Exception err){Debug.WriteLine(err);}
    }
    public void Language(bool en) { english=en; Files.Write(PathOf("language"),en?"en":"fr"); }
    static string Unique(){return Guid.NewGuid().ToString("N");}
    string ExtractCore() {
        using(var stream=Assembly.GetExecutingAssembly().GetManifestResourceStream("core"))
        using(var sha=SHA256.Create()){
            string dest=PathOf("core-"+Files.Hex(sha.ComputeHash(stream)).Substring(0,12));
            stream.Position=0;
            using(var zip=new ZipArchive(stream,ZipArchiveMode.Read)){
                if(Directory.Exists(dest)){
                    bool same=true;
                    foreach(var e in zip.Entries){
                        if(e.Name=="")continue;
                        string p=Combine(dest,e.FullName);
                        using(var part=e.Open())
                            if(!File.Exists(p)||Files.Hex(sha.ComputeHash(part))!=Files.Sha256(p)){same=false;break;}
                    }
                    if(same)return dest;
                    Directory.Move(dest,dest+"-"+Unique());
                }
                var stage=dest+"-"+Unique();
                zip.ExtractToDirectory(stage);
                Directory.Move(stage,dest);
            }
            return dest;
        }
    }
    public static bool Newer(string a,string b){
        return Releases.VersionNumber("v"+a.TrimStart('v')) > Releases.VersionNumber("v"+b.TrimStart('v'));
    }
    public class Asset { public string name {get;set;} public string digest {get;set;} public long size {get;set;} }
    public class Entry { public string tag_name {get;set;} public bool draft {get;set;} public bool prerelease {get;set;} public Asset[] assets {get;set;} }
    public static string Url(string t,string f){
        if(!Regex.IsMatch(t,@"^manager-v[0-9]+\.[0-9]+\.[0-9]+$") ||
           !Regex.IsMatch(f,@"^[A-Za-z0-9][A-Za-z0-9_.-]+$"))throw new InvalidDataException("Release");
        return "https://github.com/"+Repo+"/releases/download/"+t+"/"+f;
    }
    byte[] Fetch(string url,int limit) {
        var request=(HttpWebRequest)WebRequest.Create(url);
        request.UserAgent="SheepDogVR-Manager/"+Version;
        request.Timeout=limit<10000000?8000:120000;
        request.ReadWriteTimeout=30000;
        using(var response=request.GetResponse())
        using(var input=response.GetResponseStream())
        using(var output=new MemoryStream()){
            var bytes=new byte[65536]; int n;
            while((n=input.Read(bytes,0,bytes.Length))>0){
                if(output.Length+n>limit)throw new InvalidDataException("Size");
                output.Write(bytes,0,n);
                if(limit>10000000)Progress(L("Téléchargement","Downloading"),output.Length,response.ContentLength);
            }
            return output.ToArray();
        }
    }
    public void Check(){
        var list=json.Deserialize<Entry[]>(Encoding.UTF8.GetString(Fetch("https://api.github.com/repos/"+Repo+"/releases?per_page=50",6000000)));
        var rel=list.Where(r=>!r.draft&&!r.prerelease&&Regex.IsMatch(r.tag_name,@"^manager-v\d+\.\d+\.\d+$"))
            .OrderByDescending(r=>new System.Version(r.tag_name.Substring(9))).FirstOrDefault();
        if(rel==null)return;
        var raw=Fetch(Url(rel.tag_name,"catalog.json"),64000);
        using(var sha=SHA256.Create())
            if(rel.assets.Single(x=>x.name=="catalog.json").digest!="sha256:"+Files.Hex(sha.ComputeHash(raw)))throw new InvalidDataException("catalog SHA-256");
        ApplyCatalog(rel,raw);
    }
    public void ApplyCatalog(Entry rel,byte[] raw){
        var next=json.Deserialize<Dictionary<string,Item>>(Encoding.UTF8.GetString(raw));
        foreach(string name in new[]{"Manager","PCVR","Quest"}){
            var i=next[name]; Url(rel.tag_name,i.file);
            var asset=rel.assets.Single(x=>x.name==i.file);
            if(!Regex.IsMatch(i.sha256,@"\A[0-9a-fA-F]{64}\z")||i.edition!=name||asset.digest!="sha256:"+i.sha256.ToLowerInvariant()||asset.size!=i.bytes||
                i.bytes<1||i.bytes>200000000||!i.file.EndsWith(name=="Manager"?".exe":name=="PCVR"?".zip":".apk"))
                throw new InvalidDataException(name+" SHA-256");
            if(catalog.ContainsKey(name)&&catalog[name].version==i.version&&!String.Equals(catalog[name].sha256,i.sha256,StringComparison.OrdinalIgnoreCase))
                throw new InvalidDataException(name+" SHA-256");
            if(catalog.ContainsKey(name)&&Newer(catalog[name].version,i.version))throw new InvalidDataException("Version");
        }
        if(rel.tag_name!="manager-v"+next["Manager"].version)throw new InvalidDataException("Version");
        catalog=next; tag=rel.tag_name;
    }
    public bool HasUpdate {get{return catalog.ContainsKey("Manager")&&Newer(catalog["Manager"].version,Version);}}
    public string Acquire(string name) {
        Item it=catalog[name];
        string cached=PathOf(it.sha256+"-"+it.file);
        if(it.Valid(cached))return cached;
        Writable(root,it.bytes+1048576);
        var temp=cached+"."+Unique();
        var side=Combine(home,it.file);
        if(it.Valid(side))File.Copy(side,temp);
        else {
            report(L("Téléchargement de ","Downloading ")+name);
            File.WriteAllBytes(temp,Fetch(Url(tag,it.file),200000000));
        }
        if(!it.Valid(temp))throw new InvalidDataException(name+" SHA-256");
        if(File.Exists(cached))File.Replace(temp,cached,null);else File.Move(temp,cached);
        return cached;
    }
    public void Upgrade(){
        if(!HasUpdate)return;
        var next=Acquire("Manager");
        string exe=Assembly.GetExecutingAssembly().Location;
        var temp=exe+"."+Unique()+".exe";
        File.Copy(next,temp);
        if(!catalog["Manager"].Valid(temp))throw new InvalidDataException("Manager SHA-256");
        var old=exe+"."+Unique()+".bak";
        File.Move(exe,old);
        try{File.Move(temp,exe);}catch{File.Move(old,exe);throw;}
    }
    public void Adopt(string folder) {
        Releases.VerifyFiles(folder,false);
        Releases.PackageAt(folder);
        Files.Write(PathOf("pc.txt"),folder);
    }
    public string Import(string folder) {
        folder=GetFullPath(folder);
        if(!Directory.Exists(Combine(folder,"Levels"))){
            var parent=Directory.GetParent(folder);
            if(parent!=null&&Directory.Exists(Combine(parent.FullName,"Levels")))folder=parent.FullName;
            else folder=Directory.GetDirectories(folder).SingleOrDefault(x=>Directory.Exists(Combine(x,"Levels")))??folder;
        }
        string key=LocalGame.SourceKey(folder);
        var plan=json.Deserialize<Dictionary<string,object>>(File.ReadAllText(Combine(core,@"runtime\upscale\hd-v01-recipe.json")));
        if(key!=(string)plan["source_key"])throw new InvalidDataException(L("Copie PC PAL incompatible avec le pack HD.","Incompatible PAL game data."));
        string data=Location("Original");
        var dest=Combine(data,"game-"+Unique());
        if(Files.IsInside(dest,folder))throw new IOException("Overlapping directories");
        Writable(data,new[]{"Levels","Voices","Bonus","References","Musics"}.Sum(d=>SizeOf(Combine(folder,d)))+1048576);
        int part=0;
        foreach(var rule in new[]{"References bsc bsm bsv","Levels bvs dav mlt snd war h soundindex textindex","Voices wav","Musics wav","Bonus sdw"}){
            var parts=rule.Split(' ');
            Progress("Import · "+parts[0],part++,5);
            CopyGame(Combine(folder,parts[0]),Combine(dest,parts[0]),parts.Skip(1).ToArray());
        }
        if(LocalGame.SourceKey(dest)!=key||!File.Exists(Combine(dest,@"References\GREET_txt.BSM"))||!File.Exists(Combine(dest,@"References\MusicVoice.BSV")))
            throw new InvalidDataException("References");
        Files.Write(PathOf("source.txt"),dest);
        return key;
    }
    static void CopyGame(string src,string dest,string[] extensions){
        if((File.GetAttributes(src)&FileAttributes.ReparsePoint)!=0)throw new IOException("Link");
        Directory.CreateDirectory(dest);
        foreach(var f in Directory.GetFiles(src)){
            if(!extensions.Contains(GetExtension(f).TrimStart('.'),StringComparer.OrdinalIgnoreCase))continue;
            if((File.GetAttributes(f)&FileAttributes.ReparsePoint)!=0)throw new IOException("Link");
            string to=Combine(dest,GetFileName(f)); File.Copy(f,to);
            if(Files.Sha256(f)!=Files.Sha256(to))throw new IOException(GetFileName(f));
        }
        foreach(var d in Directory.GetDirectories(src))CopyGame(d,Combine(dest,GetFileName(d)),extensions);
    }
    public string Pack(string key){return Combine(Location("HD"),GetFileName(local.PackFor(key,1,LocalGame.AnimePack)));}
    public bool ValidateHD(string pack,string key) {
        if(!LocalGame.PackReady(pack,1,LocalGame.AnimePack,key))return false;
        var plan=json.Deserialize<Dictionary<string,object>>(File.ReadAllText(Combine(core,@"runtime\upscale\hd-v01-recipe.json")));
        var expected=(Dictionary<string,object>)plan["atlases"]; var names=expected.Keys;
        if(names.Count!=289 || Directory.GetFiles(Combine(pack,"retexture"),"*",SearchOption.AllDirectories).Length!=289)return false;
        var sums=new StringBuilder();
        foreach(string p in names.OrderBy(x=>x,StringComparer.Ordinal)){
            string f=Combine(pack,p);
            if(!File.Exists(f))return false;
            using(var input=File.OpenRead(f)){
                byte[] h=new byte[8];
                if(input.Read(h,0,8)!=8||BitConverter.ToString(h)!="89-50-4E-47-0D-0A-1A-0A")return false;
            }
            var hash=Files.Sha256(f);
            if(hash!=(string)expected[p])return false;
            sums.AppendLine(hash+" "+p);
        }
        string file=PathOf(key+".sha256");
        if(File.Exists(file))return File.ReadAllText(file)==sums.ToString();
        Files.Write(file,sums.ToString()); return true;
    }
    public string Prepare(bool repair) {
        if(!Directory.Exists(Source))Import(local.Preferences.GameDirectory);
        string key=LocalGame.SourceKey(Source),pack=Pack(key);
        report(L("Vérification des textures HD","Checking HD textures"));
        if(ValidateHD(pack,key))return pack;
        // RC6 encoded the same pixels at compression level 3. Preserve that pack.
        if(Directory.Exists(pack)&&!repair&&!LocalGame.PackReady(pack,1,LocalGame.AnimePack,key))
            throw new IOException(L("Pack endommagé. Choisissez Réparer.","Damaged pack. Select Repair."));
        var log=local.NewLogDirectory();
        Writable(Location("HD"),1536L*1048576);
        var stage=pack+"-"+Unique();
        stop=Combine(log,"stop");
        try{
            var args=String.Join(" ",new[]{Combine(core,@"runtime\upscale\resume.py"),Source,stage,stop,key,pack}.Select(Files.Quote));
            var settings=LocalGame.ProcessStart(Combine(core,@"runtime\python\python.exe"),"-I -B -u "+args,log);
            int code=LocalGame.RunLogged(settings,Combine(log,"anime.log"),line=>{
                var match=Regex.Match(line,@"^GPU (\d+)/(\d+)");
                if(match.Success)Progress("Anime ×4 · GPU",int.Parse(match.Groups[1].Value),int.Parse(match.Groups[2].Value));
                else if(line.StartsWith("PROGRESS ")&&line.Contains("Assemblage")){
                    var parts=line.Split(' ');
                    Progress(L("Assemblage HD","HD assembly"),int.Parse(parts[1]),int.Parse(parts[2]));
                }
            });
            if(code==2)throw new OperationCanceledException(L("Pause. Relancez l’installation pour reprendre.","Paused. Run installation again to resume."));
            if(code!=0)throw new IOException(L("Échec HD. Vérifiez le pilote Vulkan. ","HD failed. Check Vulkan driver. ")+log);
            var hashes=PathOf(key+".sha256");
            if(File.Exists(hashes))File.Move(hashes,hashes+"-"+Unique());
            if(!ValidateHD(stage,key))throw new InvalidDataException("HD x4");
            string backup=pack+".old-"+Unique();
            if(Directory.Exists(pack))Directory.Move(pack,backup);
            try{Directory.Move(stage,pack);}catch{if(Directory.Exists(backup))Directory.Move(backup,pack);throw;}
            return pack;
        }finally{stop=null;}
    }
    public void WindowsInstall(bool repair){
        LocalGame.CheckGameIsClosed();
        if(PcVersion!="—"&&PcVersion!="?"&&Newer(PcVersion,catalog["PCVR"].version))throw new IOException("PCVR downgrade");
        Writable(Location("PCVR"),128L*1048576);
        var archive=Acquire("PCVR");
        Prepare(repair);
        var dest=Combine(Location("PCVR"),"pc-"+Unique());
        report(L("Installation et vérification PCVR","Installing and verifying PCVR"));
        ZipFile.ExtractToDirectory(archive,dest);
        Releases.VerifyFiles(dest,true);
        if(Releases.PackageAt(dest).Version!=catalog["PCVR"].version)throw new InvalidDataException("PCVR version");
        local.Preferences.GameDirectory=Source;
        local.Preferences.TexturePackMethod=LocalGame.AnimePack;
        local.SavePreferences();
        Files.Write(PathOf("pc.txt"),dest);
    }
    public void Play(){
        LocalGame.CheckGameIsClosed();
        string pc=Pc;
        if(pc=="")throw new IOException(L("Installez d’abord PCVR.","Install PCVR first."));
        if(Directory.Exists(Source))local.Preferences.GameDirectory=Source;
        var key=LocalGame.SourceKey(local.Preferences.GameDirectory);
        var pack=Pack(key);
        var log=local.NewLogDirectory();
        var start=local.GameStart(pc,LocalGame.PackReady(pack,1,LocalGame.AnimePack,key)?pack:null,null,log);
        if(LocalGame.RunLogged(start,Combine(log,"launcher.log"),null)!=0)throw new IOException(log);
    }
    public string Sdk {
        get{
            foreach(var dir in new[]{Environment.GetEnvironmentVariable("ANDROID_HOME"),Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),@"Android\Sdk"),Read("adb.txt")})
                if(!String.IsNullOrEmpty(dir)&&File.Exists(Combine(dir,@"platform-tools\adb.exe")))return dir;
            return null;
        }
    }
    public void GetAdb(){
        var b=Fetch("https://dl.google.com/android/repository/platform-tools-latest-windows.zip",40000000);
        using(var sha=SHA256.Create())
            if(Files.Hex(sha.ComputeHash(b))!="89d108360a3bf2924d3bea837239edaccc22fd6ff5befd3787c4348a9fe4f09d")throw new IOException("Google platform-tools SHA-256");
        var folder=PathOf("sdk-"+Unique());
        using(var z=new ZipArchive(new MemoryStream(b)))z.ExtractToDirectory(folder);
        Files.Write(PathOf("adb.txt"),folder);
    }
    public string Quest(string action){return Quest(action,null);}
    string Quest(string action,string save){
        if(Sdk==null)throw new IOException("Android platform-tools");
        string args=" -Action "+action+" -AndroidSdk "+Files.Quote(Sdk);
        if(save!=null)args+=" -SaveFile "+Files.Quote(save);
        if(action=="Install"||action=="Repair"){
            LocalGame.CheckGameIsClosed();
            var apk=Acquire("Quest");
            var pack=Prepare(action=="Repair");
            args+=" -Apk "+Files.Quote(apk)+" -Game "+Files.Quote(Source)+" -Pack "+Files.Quote(pack);
        }
        var cmd=LocalGame.ProcessStart(Combine(Environment.SystemDirectory,@"WindowsPowerShell\v1.0\powershell.exe"),
            "-NoProfile -NonInteractive -ExecutionPolicy Bypass -File "+Files.Quote(Combine(core,"Deploy.ps1"))+args,core);
        string log=Combine(local.NewLogDirectory(),"quest.log");
        string result="";
        int exit=LocalGame.RunLogged(cmd,log,line=>{
            if(line.StartsWith("versionName=")||line=="NOT_INSTALLED")result=line;
            if(line=="APK")Progress("Quest · APK",5,100);
            if(line=="ORIGINAL")Progress(L("Quest · Données originales","Quest · Game data"),15,100);
            if(line=="HD")Progress("Quest · Anime ×4",80,100);
            if(line=="VERIFIED")Progress(L("Quest · Vérifié","Quest · Verified"),100,100);
            if(line.StartsWith("TRANSFER ")){
                int pct;
                if(int.TryParse(line.Substring(9),out pct))Progress(L("Transfert USB","USB transfer"),pct,100);
            }
        });
        if(exit!=0)throw new IOException(L("Vérifiez le câble USB, le mode développeur et l’autorisation dans le casque. ","Check USB, developer mode and headset permission. ")+
            String.Join(" ",File.ReadLines(log).Take(4))+"\n"+log);
        return result.Replace("versionName=","");
    }
}
}
