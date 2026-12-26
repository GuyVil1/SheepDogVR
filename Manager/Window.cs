using System;
using System.IO;
using System.Drawing;
using System.Windows.Forms;
using System.Threading;
using System.Threading.Tasks;
using System.Diagnostics;
using static System.IO.Path;
namespace SheepDogVR {
internal sealed class Window : Form {
    readonly Engine e;
    readonly Label state = new Label(), game = new Label(), pc = new Label(), quest = new Label();
    Button pause = new Button(), upgrade = new Button();
    readonly ProgressBar bar = new ProgressBar();
    bool busy;
    string device="";
    bool connected, online;
    readonly Label[] details={new Label(),new Label()}, paths={new Label(),new Label(),new Label()};
    readonly Button[] install=new Button[2],play=new Button[2],repair=new Button[2],more=new Button[2];
    Button open,detect;
    readonly Label network=new Label(),hd=new Label();
    string T(string a,string b){return e.L(a,b);}
    readonly Color ink=Color.FromArgb(25,43,64), teal=Color.FromArgb(0,106,94);
    void Place(Control c,int x,int y,int w,int h,string text){
        c.SetBounds(x,y,w,h); c.Text=text; Controls.Add(c);
    }
    void Title(Label l,string t,int x,int y,int w,int size){
        l.Font=new Font("Segoe UI",size,FontStyle.Bold);l.ForeColor=ink;
        Place(l,x,y,w,34,t);
    }
    Button Add(string name,int x,int y,int w,Action action,bool primary=false,Button b=null){
        b=b??new Button();
        b.FlatStyle=FlatStyle.Flat; b.FlatAppearance.BorderSize=0;
        b.BackColor=primary?teal:Color.FromArgb(223,234,240);
        b.ForeColor=primary?Color.White:ink;
        b.Cursor=Cursors.Hand;
        b.Click+=(s,a)=>{try{action();}catch(Exception ex){Alert(ex);}};
        Place(b,x,y,w,40,name);return b;
    }
    void Alert(Exception ex){
        MessageBox.Show(this,ex.Message,Text,MessageBoxButtons.OK,MessageBoxIcon.Warning);
    }
    void RefreshInfo(){
        bool imported=e.Imported;
        game.Text=imported?T("Originaux importés","Originals imported"):T("Originaux à importer","Import required");
        hd.Text=e.HdReady?T("Anime ×4 prêt","Anime ×4 ready"):T("Anime ×4 à préparer","Anime ×4 pending");
        game.ForeColor=imported?teal:ink;hd.ForeColor=e.HdReady?teal:ink;
        network.Text=online?T("●  En ligne","●  Online"):T("○  Hors ligne","○  Offline");
        pc.Text="PCVR";
        quest.Text="Meta Quest    "+(connected?T("•  Connecté","•  Connected"):T("•  Casque déconnecté","•  Disconnected"));
        for(int i=0;i<2;i++){
            bool q=i==1,available=!q||connected;
            string current=q?device:e.PcVersion;
            string latest=e.catalog[q?"Quest":"PCVR"].version;
            bool present=available&&current!="—"&&current!=""&&current!="NOT_INSTALLED";
            bool newer=false;
            if(present&&current!="?")try{newer=Engine.Newer(latest,current);}catch{current="?";}
            string status=!available?T("État inconnu","Unknown"):!present?T("Non installé","Not installed"):
                current=="?"?T("À réparer","Repair required"):newer?T("Mise à jour disponible","Update available"):
                online?T("À jour","Up to date"):T("Installé","Installed");
            details[i].Text=status+(present?"   ·   "+current:"")+"\n"+(online?T("Disponible","Available"):T("Référence locale","Local baseline"))+"   "+latest;
            details[i].ForeColor=present&&!newer?teal:ink;
            play[i].Enabled=!busy&&present&&current!="?";
            repair[i].Enabled=!busy&&present;
            more[i].Enabled=!busy&&present;
            install[i].Text=present?T("Mettre à jour","Update"):T("Installer","Install");
            install[i].Enabled=!busy&&available&&(!present||newer);
        }
        paths[0].Text=e.Location("PCVR");
        paths[1].Text=e.Location("Original");
        paths[2].Text=e.Location("HD");
        open.Enabled=!busy&&e.Pc!="";
        foreach(Control c in Controls)if(c is Button){
            var b=(Button)c;
            if(Array.IndexOf(install,b)>=0||Array.IndexOf(play,b)>=0){
                b.BackColor=b.Enabled?teal:Color.FromArgb(230,235,239);
                b.ForeColor=b.Enabled?Color.White:ink;
            }
        }
        upgrade.Enabled=e.HasUpdate&&!busy;
        upgrade.Text=e.HasUpdate?T("Installer ","Install ")+e.catalog["Manager"].version:T("Manager à jour","Manager current");
        if(!online&&!e.HasUpdate)upgrade.Text="Manager "+Engine.Version;
    }
    void Message(string text){state.Text=text;}
    async void Work(Func<string> action){
        if(busy)return;
        busy=true;
        foreach(Control c in Controls)if(c is Button)c.Enabled=false;
        bar.Style=ProgressBarStyle.Marquee;
        Message(T("Vérification en cours…","Checking…"));
        bool success=false;
        try{Message(await Task.Run(action));success=true;}
        catch(OperationCanceledException ex){Message(ex.Message);}
        catch(Exception ex){Message(T("Échec • ","Failed • ")+ex.Message);Alert(ex);}
        finally{
            busy=false;
            foreach(Control c in Controls)if(c is Button)c.Enabled=c!=pause;
            bar.Style=ProgressBarStyle.Blocks;bar.Value=success?100:0;
            RefreshInfo();
        }
    }
    string Pick(string title,string initial=null){
        using(var dialog=new FolderBrowserDialog{Description=title,ShowNewFolderButton=initial!=null,SelectedPath=initial??""}){
            return dialog.ShowDialog(this)==DialogResult.OK?dialog.SelectedPath:null;
        }
    }
    void Choose(string kind){
        var dir=Pick(T("Choisir le dossier de destination","Select destination folder"),e.Location(kind));
        if(dir==null)return;
        if(!Confirm(T("Appliquer cet emplacement et y déplacer les fichiers gérés existants ?","Use this location and move any existing managed files?")+"\n"+dir))return;
        Work(()=>{e.SelectLocation(kind,dir);return T("Emplacement vérifié et enregistré · ","Location checked and saved · ")+kind;});
    }
    bool Confirm(string question){
        return MessageBox.Show(this,question,Text,MessageBoxButtons.YesNo,MessageBoxIcon.Question,MessageBoxDefaultButton.Button2)==DialogResult.Yes;
    }
    void Import(){
        var dir=Pick(T("Dossier contenant Levels et References","Folder containing Levels and References"));
        if(dir!=null)Work(()=>{e.Import(dir);return T("Import vérifié. Choisissez une édition.","Import verified. Select an edition.");});
    }
    bool Ready(){
        if(e.Sdk!=null)return true;
        return MessageBox.Show(this,T("Télécharger Android Platform-Tools depuis Google ? En continuant vous acceptez la licence Android SDK. ","Download Android Platform-Tools from Google? Continuing accepts the Android SDK licence. ")+"https://developer.android.com/studio/terms",Text,MessageBoxButtons.OKCancel)==DialogResult.OK;
    }
    void Probe(){
        connected=false;
        device=e.Quest("Detect");
        connected=true;
    }
    void Run(string mode,bool headset){
        if(headset&&!Ready())return;
        if((mode=="Install"||mode=="Repair")&&!e.Imported&&!Directory.Exists(e.local.Preferences.GameDirectory)){Import();return;}
        Work(()=>{
            if(headset){
                if(e.Sdk==null)e.GetAdb();
                Probe();
                if(mode=="Detect")return T("Casque Quest détecté en USB.","Quest detected over USB.");
                e.Quest(mode);
                if(mode!="Play")Probe();
            }else if(mode=="Play")e.Play();else e.WindowsInstall(mode=="Repair");
            var product=headset?"Meta Quest":"PCVR";
            if(mode=="Play")return headset?T("Jeu lancé sur le casque.","Game launched on headset."):T("Session PCVR fermée.","PCVR session closed.");
            return product+(mode=="Repair"?T(" réparé et vérifié."," repaired and verified."):T(" installé et vérifié."," installed and verified."));
        });
    }
    void Check(){
        Work(()=>{
            string note="";
            try{e.Check();online=e.catalog.ContainsKey("Manager");}
            catch(Exception ex){online=false;note=ex.Message;}
            if(e.Sdk!=null)try{Probe();}catch{connected=false;}
            if(!online)return T("Catalogue indisponible. Jeu local accessible. ","Catalog unavailable. Local play available. ")+note;
            if(e.HasUpdate)return T("Nouvelle version du Manager disponible. Utilisez Installer en haut.","New Manager available. Choose Install above.");
            return T("Versions GitHub vérifiées. ","GitHub versions verified. ")+(e.Imported?T("Choisissez une édition.","Select an edition."):T("Importez votre jeu PC PAL extrait.","Import your extracted PAL PC game."));
        });
    }
    void Maintenance(bool q,Button anchor){
        var menu=new ContextMenuStrip();
        menu.Items.Add(T("Sauvegarder les parties","Back up saves"),null,(s,a)=>Work(()=>T("Copie créée · ","Backup created · ")+e.Backup(q)));
        menu.Items.Add(T("Restaurer les parties…","Restore saves…"),null,(s,a)=>{
            using(var file=new OpenFileDialog{InitialDirectory=e.Backups,Filter="Progress|"+(q?"Quest-":"PCVR-")+"*.dat"}){
                if(file.ShowDialog()!=DialogResult.OK||!Confirm(T("Remplacer la progression des trois parties ?","Replace progress in all three slots?")))return;
                string path=file.FileName;
                Work(()=>{e.Restore(q,path);return T("Progression restaurée.","Progress restored.");});
            }
        });
        if(!q)menu.Items.Add(T("Créer un raccourci Bureau","Create desktop shortcut"),null,(s,a)=>{
            try{e.Shortcut();Message(T("Raccourci PCVR créé.","PCVR shortcut created."));}catch(Exception ex){Alert(ex);}
        });
        menu.Items.Add(new ToolStripSeparator());
        menu.Items.Add(T("Désinstaller…","Uninstall…"),null,(s,a)=>{
            var choice=MessageBox.Show(this,T("Conserver les parties et les données de cette édition ?\nLes ressources partagées sur le PC restent intactes.","Keep saves and data for this edition?\nShared PC resources are retained."),q?"Quest":"PCVR",MessageBoxButtons.YesNoCancel,MessageBoxIcon.Question,MessageBoxDefaultButton.Button1);
            if(choice==DialogResult.Cancel)return;
            bool keep=choice==DialogResult.Yes;
            if(!Confirm((q?"Quest":"PCVR")+"\n"+(keep?T("Désinstaller en conservant les données ?","Uninstall and keep data?"):T("Désinstaller et supprimer la progression active ?","Uninstall and delete active progress?"))))return;
            Work(()=>{e.Uninstall(q,keep);if(q)device="NOT_INSTALLED";return (q?"Quest":"PCVR")+T(" désinstallé."," uninstalled.");});
        });
        menu.Show(anchor,0,anchor.Height);
    }
    void Export(){
        using(var dlg=new SaveFileDialog{FileName="SheepDogVR-diagnostics.txt",Filter="Text|*.txt"}){
            if(dlg.ShowDialog()!=DialogResult.OK)return;
            var path=dlg.FileName;
            Work(()=>{e.Diagnostics(path,device);return T("Diagnostic exporté · ","Diagnostics exported · ")+path;});
        }
    }
    void Rebuild(){
        pause=new Button();upgrade=new Button();LayoutPage();
    }
    void LayoutPage(){
        SuspendLayout();Controls.Clear();
        var picture=new PictureBox{Image=Icon.ToBitmap(),SizeMode=PictureBoxSizeMode.Zoom};
        Place(picture,24,17,44,44,"");
        Title(new Label(),"SheepDogVR",80,12,260,18);
        Place(new Label(),82,45,245,21,"Manager   "+Engine.Version);
        Place(network,351,26,118,26,""); network.ForeColor=teal;
        Add("",468,18,168,()=>Work(()=>{e.Upgrade();return T("Mise à jour installée. Fermez puis rouvrez le Manager.","Update installed. Close and reopen Manager.");}),false,upgrade);
        Add(e.english?"Français":"English",646,18,122,()=>{e.Language(!e.english);Rebuild();});
        foreach(int y in new[]{76,284,578})Place(new Panel{BackColor=Color.FromArgb(208,222,230)},24,y,744,1,"");
        for(int i=0;i<2;i++){
            bool q=i==1; int x=24+378*i;
            Title(q?quest:pc,"",x,90,362,13);
            Place(details[i],x,128,352,48,"");
            install[i]=Add("",x,186,154,()=>Run("Install",q),true);
            play[i]=Add(T("Jouer","Play"),x+162,186,91,()=>Run("Play",q),true);
            repair[i]=Add(T("Réparer","Repair"),x+261,186,104,()=>Run("Repair",q));
            Button m=Add(T("Maintenance ▾","Maintenance ▾"),x,233,154,()=>Maintenance(q,more[q?1:0]));
            more[i]=m;
            if(q)detect=Add(T("Détecter en USB","Detect USB"),x+162,233,203,()=>Run("Detect",true));
            else open=Add(T("Ouvrir le dossier du jeu","Open game folder"),x+162,233,203,()=>Process.Start("explorer.exe",Files.Quote(e.Pc)));
        }
        Title(new Label(),T("Fichiers et stockage","Files and storage"),24,299,235,13);
        Place(game,258,303,190,26,"");Place(hd,456,303,160,26,"");
        Add(T("Importer…","Import…"),626,292,141,Import,true);
        string[] labels={"PCVR",T("Originaux","Originals"),T("Cache HD","HD cache")};
        for(int i=0;i<3;i++){
            int y=350+i*47;
            string kind=new[]{"PCVR","Original","HD"}[i];
            Place(new Label{ForeColor=ink},24,y+10,100,26,labels[i]);
            paths[i].AutoEllipsis=true;
            Place(paths[i],129,y+10,480,26,"");
            Add(T("Modifier…","Change…"),626,y,141,()=>Choose(kind));
        }
        Place(bar,24,508,743,7,"");
        state.AutoEllipsis=true;
        Place(state,24,527,586,53,T("Prêt","Ready"));
        Add(T("Pause HD","Pause HD"),626,523,141,()=>{var f=e.stop;if(f!=null)File.WriteAllText(f,"pause");},false,pause).Enabled=false;
        Add(T("Vérifier les versions","Check releases"),24,593,182,Check);
        Add(T("Repérer un PCVR…","Locate PCVR…"),214,593,184,()=>{
            var path=Pick("SheepDogVR.exe");if(path!=null)Work(()=>{e.Adopt(path);return T("Installation PCVR vérifiée.","PCVR installation verified.");});
        });
        Add(T("Exporter le diagnostic","Export diagnostics"),406,593,211,Export);
        Add(T("Journaux","Logs"),626,593,141,()=>Process.Start("explorer.exe",Files.Quote(e.local.Logs)));
        RefreshInfo();ResumeLayout();
    }
    public Window(Engine engine){
        e=engine;
        Text="SheepDogVR Manager "+Engine.Version;
        Font=new Font("Segoe UI",10);ForeColor=ink;BackColor=Color.FromArgb(249,251,253);AutoScroll=true;
        ClientSize=new Size(792,660);FormBorderStyle=FormBorderStyle.FixedSingle;
        MaximizeBox=false;StartPosition=FormStartPosition.CenterScreen;
        Icon=Icon.ExtractAssociatedIcon(System.Reflection.Assembly.GetExecutingAssembly().Location);
        e.report=t=>BeginInvoke((Action)(()=>{if(busy){bar.Style=ProgressBarStyle.Marquee;Message(t);}}));
        e.progress=(percent,label)=>BeginInvoke((Action)(()=>{
            if(!busy)return;
            bar.Style=percent<0?ProgressBarStyle.Marquee:ProgressBarStyle.Blocks;
            if(percent>=0)bar.Value=percent;
            Message(label+(percent<0?"":"    "+percent+" %"));
            pause.Enabled=e.stop!=null;
        }));
        e.FindLegacy();
        LayoutPage();
        Shown+=(s,a)=>{if(Environment.GetCommandLineArgs().Length==2&&Environment.GetCommandLineArgs()[1]=="--play-pcvr")Run("Play",false);else Check();};
        FormClosing+=(s,a)=>{if(busy){a.Cancel=true;Message(T("Patientez ou mettez la génération HD en pause.","Please wait or pause HD generation."));}};
    }
    [STAThread] static void Main(string[] args){
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        var baseDir=Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"SheepDogVR");
        try{
            using(var mutex=new Mutex(true,@"Local\SheepDogVR.Manager",out bool owner)){
                if(!owner)return;
                Application.Run(new Window(new Engine(Combine(baseDir,"Manager"),Combine(baseDir,"windows-test"),AppDomain.CurrentDomain.BaseDirectory)));
            }
        }catch(Exception ex){MessageBox.Show(ex.Message,"SheepDogVR Manager");}
    }
}
}
