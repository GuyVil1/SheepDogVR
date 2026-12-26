using System;
using System.IO;
using System.Linq;
using System.Diagnostics;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text.RegularExpressions;
using static System.IO.Path;

namespace SheepDogVR {
internal sealed partial class Engine {
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern bool GetDiskFreeSpaceEx(string path,out ulong available,out ulong total,out ulong free);
    public void Writable(string dir,long bytes) {
        if(string.IsNullOrWhiteSpace(dir)||!IsPathRooted(dir))throw new IOException(L("Dossier inaccessible.","Folder unavailable."));
        Directory.CreateDirectory(dir);
        ulong available,total,free;
        if(!GetDiskFreeSpaceEx(dir,out available,out total,out free)||available<(ulong)bytes)
            throw new IOException(L("Espace disponible insuffisant ou inconnu. Mio requis : ","Free space insufficient or unknown. Required MiB: ")+(bytes/1048576+1));
        using(var file=new FileStream(Combine(dir,Unique()+".tmp"),FileMode.CreateNew,FileAccess.Write,FileShare.None,4096,FileOptions.DeleteOnClose))file.WriteByte(1);
    }
    public string Location(string kind) {
        string selected=Read(kind+".location");
        if(selected!="")return selected;
        if(kind=="HD")return local.Packs;
        if(kind=="PCVR")return Pc==""?PathOf("PCVR"):GetDirectoryName(Pc.TrimEnd('\\'));
        if(kind=="Original")return Source==""?PathOf("Original"):GetDirectoryName(Source);
        throw new ArgumentException(kind);
    }
    public string Key {get{return (string)json.Deserialize<Dictionary<string,object>>(File.ReadAllText(Combine(core,@"runtime\upscale\hd-v01-recipe.json")))["source_key"];}}
    public bool Imported {get{return Source!=""&&File.Exists(Combine(Source,"References","GREET_txt.BSM"))&&Directory.Exists(Combine(Source,"Levels"));}}
    public bool HdReady {get{return LocalGame.PackReady(Pack(Key),1,LocalGame.AnimePack,Key);}}
    static void Plain(string p){
        if((File.GetAttributes(p)&FileAttributes.ReparsePoint)!=0)throw new IOException("Link: "+p);
    }
    static IEnumerable<string> Tree(string dir){
        Plain(dir);
        foreach(var f in Directory.GetFiles(dir)){Plain(f);yield return f;}
        foreach(var d in Directory.GetDirectories(dir))foreach(var f in Tree(d))yield return f;
    }
    static long SizeOf(string dir){return Tree(dir).Sum(f=>new FileInfo(f).Length);}
    void CopyVerified(string src,string dest){
        if(Files.IsInside(dest,src)||Files.IsInside(src,dest)||Directory.Exists(dest))throw new IOException(L("Choisissez un nouveau dossier séparé.","Choose a separate new folder."));
        Writable(GetDirectoryName(dest),SizeOf(src)+1048576);
        long total=0,done=0;
        var files=Tree(src).ToArray();
        total=files.Sum(f=>new FileInfo(f).Length);
        foreach(var f in files){
            var to=Combine(dest,f.Substring(src.Length+1));
            Directory.CreateDirectory(GetDirectoryName(to));
            File.Copy(f,to);
            if(Files.Sha256(f)!=Files.Sha256(to))throw new IOException(GetFileName(f));
            done+=new FileInfo(f).Length;
            Progress(L("Copie vérifiée","Verified copy"),done,total);
        }
    }
    // Only retire files that have a verified counterpart. Never delete a selected parent.
    static void Retire(string original,string copy){
        foreach(var f in Tree(original).ToArray()){
            var to=Combine(copy,f.Substring(original.Length+1));
            if(File.Exists(to)&&Files.Sha256(f)==Files.Sha256(to))File.Delete(f);
        }
        EmptyFolders(original);
    }
    static void EmptyFolders(string dir){
        Plain(dir);
        foreach(string sub in Directory.GetDirectories(dir))EmptyFolders(sub);
        if(!Directory.EnumerateFileSystemEntries(dir).Any())Directory.Delete(dir);
    }
    public void SelectLocation(string kind,string folder){
        LocalGame.CheckGameIsClosed();
        folder=GetFullPath(folder);
        if(folder.Length>GetPathRoot(folder).Length)folder=folder.TrimEnd('\\');
        if(string.Equals(Location(kind),folder,StringComparison.OrdinalIgnoreCase))return;
        Writable(folder,1048576);
        string previous=Location(kind);
        var moves=new List<KeyValuePair<string,string>>();
        if(kind=="PCVR"&&Pc!=""){
            string old=Pc.TrimEnd('\\');
            Releases.VerifyFiles(old,true);
            string dest=Combine(folder,"pc-"+Unique());
            CopyVerified(old,dest);
            Releases.VerifyFiles(dest,true);
            Files.Write(PathOf("pc.txt"),dest);
            if(Managed(old,"pc-"))moves.Add(new KeyValuePair<string,string>(old,dest));
        }else if(kind=="Original"&&Source!=""){
            string old=Source,dest=Combine(folder,"game-"+Unique());
            CopyVerified(old,dest);
            if(LocalGame.SourceKey(dest)!=Key)throw new IOException("Original SHA-256");
            if(local.Preferences.GameDirectory==old){local.Preferences.GameDirectory=dest;local.SavePreferences();}
            Files.Write(PathOf("source.txt"),dest);
            if(Managed(old,"game-"))moves.Add(new KeyValuePair<string,string>(old,dest));
        }else if(kind=="HD"&&Directory.Exists(previous)){
            var dirs=Directory.GetDirectories(previous).Where(d=>d==Pack(Key)||Regex.IsMatch(GetFileName(d),"^resume-[0-9a-f]{64}$"));
            foreach(string d in dirs.ToArray()){
                string dest=Combine(folder,GetFileName(d));
                CopyVerified(d,dest);
                if(d==Pack(Key)&&!ValidateHD(dest,Key))throw new InvalidDataException("HD SHA-256");
                moves.Add(new KeyValuePair<string,string>(d,dest));
            }
        }
        Files.Write(PathOf(kind+".location"),folder);
        foreach(var move in moves)Retire(move.Key,move.Value);
    }
    static bool Managed(string path,string prefix){
        return Regex.IsMatch(GetFileName(path),"^"+prefix+"[0-9a-f]{32}$");
    }
    public string ProgressFile {get{return Combine(local.Profile,"Progress.dat");}}
    public string Backups {get{return PathOf("Backups");}}
    public string Backup(bool headset) {
        LocalGame.CheckGameIsClosed();
        Writable(Backups,1048576);
        var file=Combine(Backups,(headset?"Quest":"PCVR")+"-"+DateTime.Now.ToString("yyyyMMdd-HHmmss")+"-"+Unique().Substring(0,6)+".dat");
        if(headset)Quest("Backup",file);else File.Copy(ProgressFile,file);
        CheckSave(file);
        Files.Write(file+".sha256",Files.Sha256(file));
        return file;
    }
    static void CheckSave(string path){
        if(new FileInfo(path).Length>1048576)throw new InvalidDataException("Progress.dat");
        using(var r=new BinaryReader(File.OpenRead(path))){
            if(r.ReadUInt32()!=0x4b574453||r.ReadUInt32()!=1)throw new InvalidDataException("SDWK");
            uint count=r.ReadUInt32();
            if(count==0||count>4096)throw new InvalidDataException("SDWK count");
            for(int i=0;i<count;i++){
                uint n=r.ReadUInt32();
                if(n>4096||r.ReadBytes((int)n).Length!=n)throw new InvalidDataException("SDWK name");
                r.ReadUInt32();
                n=r.ReadUInt32();
                if(n>1048576||r.ReadBytes((int)n).Length!=n)throw new InvalidDataException("SDWK size");
            }
            if(r.BaseStream.Position!=r.BaseStream.Length)throw new InvalidDataException("SDWK length");
        }
    }
    public void Restore(bool headset,string path){
        LocalGame.CheckGameIsClosed();
        CheckSave(path);
        if(!GetFileName(path).StartsWith(headset?"Quest-":"PCVR-")||File.ReadAllText(path+".sha256").Trim()!=Files.Sha256(path))
            throw new InvalidDataException("Progress.dat SHA-256");
        if(headset){Quest("Restore",path);return;}
        Directory.CreateDirectory(local.Profile);
        Directory.CreateDirectory(Backups);
        string temp=ProgressFile+"."+Unique();
        File.Copy(path,temp);
        if(File.Exists(ProgressFile)){
            string prior=Combine(Backups,"PCVR-before-restore-"+Unique()+".dat");
            File.Replace(temp,ProgressFile,prior);
            Files.Write(prior+".sha256",Files.Sha256(prior));
        }
        else File.Move(temp,ProgressFile);
    }
    public void Uninstall(bool headset,bool keep){
        if(headset){Quest(keep?"KeepData":"Remove");return;}
        LocalGame.CheckGameIsClosed();
        string pc=Pc.TrimEnd('\\');
        if(pc=="")throw new IOException("PCVR");
        if(!Managed(pc,"pc-"))throw new IOException(L("Installation externe. Conservez ce dossier ou retirez-le manuellement.","External installation. Keep or remove its folder manually."));
        Plain(pc);
        if(Files.IsInside(home,pc))throw new IOException(L("Placez le Manager hors du dossier PCVR.","Move Manager outside the PCVR folder."));
        var files=Tree(pc).ToArray();
        Releases.VerifyFiles(pc,true);
        if(!keep&&File.Exists(ProgressFile))Backup(false);
        foreach(var file in files)File.Delete(file);
        EmptyFolders(pc);
        if(!keep&&File.Exists(ProgressFile))File.Delete(ProgressFile);
        Files.Write(PathOf("pc.txt"),"");
    }
    public void Shortcut(){
        string path=Combine(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory),"SheepDogVR PCVR.lnk");
        dynamic shell=Activator.CreateInstance(Type.GetTypeFromProgID("WScript.Shell"));
        dynamic shortcut=shell.CreateShortcut(path);
        shortcut.TargetPath=System.Reflection.Assembly.GetExecutingAssembly().Location;
        shortcut.Arguments="--play-pcvr";
        shortcut.WorkingDirectory=home;
        shortcut.Save();
    }
    public void Diagnostics(string path,string device){
        Files.Write(path,"SheepDogVR Manager "+Version+Environment.NewLine+
            "OS "+Environment.OSVersion.Version+" / CLR "+Environment.Version+" / TLS "+System.Net.ServicePointManager.SecurityProtocol+
            Environment.NewLine+"PCVR "+PcVersion+" / "+catalog["PCVR"].version+Environment.NewLine+
            "Quest "+device+" / "+catalog["Quest"].version+Environment.NewLine+
            "ADB "+(Sdk!=null)+" / Original "+Imported+" / Anime x4 "+HdReady+Environment.NewLine+
            "HD verified "+(HdReady&&ValidateHD(Pack(Key),Key)));
    }
}
}
