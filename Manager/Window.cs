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
    string device="—";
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
        b.Click+=(s,a)=>action();
        Place(b,x,y,w,40,name);return b;
    }
    void RefreshInfo(){
        game.Text=Directory.Exists(e.Source)?e.Source:e.local.Preferences.GameDirectory??T("Sélectionnez le dossier extrait du jeu PC PAL.","Select the extracted PAL game folder.");
        pc.Text="PCVR    "+e.PcVersion;
        quest.Text="Quest    "+device;
        upgrade.Enabled=e.HasUpdate&&!busy;
    }
    void Message(string text){state.Text=text;}
    async void Work(Func<string> action){
        if(busy)return;
        busy=true;
        foreach(Control c in Controls)if(c is Button)c.Enabled=c==pause;
        bar.Style=ProgressBarStyle.Marquee;
        Message(T("Vérification en cours…","Checking…"));
        try{Message(await Task.Run(action));}
        catch(Exception ex){
            Message(T("Opération interrompue. Consultez le détail ou ouvrez le journal.","Stopped. See details or open the log."));
            MessageBox.Show(this,ex.Message,Text,MessageBoxButtons.OK,MessageBoxIcon.Warning);
        }finally{
            busy=false;
            foreach(Control c in Controls)if(c is Button)c.Enabled=c!=pause;
            bar.Style=ProgressBarStyle.Blocks;
            RefreshInfo();
        }
    }
    string Pick(string title){
        using(var dialog=new FolderBrowserDialog{Description=title,ShowNewFolderButton=false}){
            return dialog.ShowDialog(this)==DialogResult.OK?dialog.SelectedPath:null;
        }
    }
    void Import(){
        var dir=Pick(T("Dossier contenant Levels et References","Folder containing Levels and References"));
        if(dir!=null)Work(()=>{e.Import(dir);return T("Import vérifié. Choisissez une édition.","Import verified. Select an edition.");});
    }
    bool Ready(){
        if(e.Sdk!=null)return true;
        return MessageBox.Show(this,T("Télécharger Android Platform-Tools depuis Google ? En continuant vous acceptez la licence Android SDK. ","Download Android Platform-Tools from Google? Continuing accepts the Android SDK licence. ")+"https://developer.android.com/studio/terms",Text,MessageBoxButtons.OKCancel)==DialogResult.OK;
    }
    void Run(string mode,bool headset){
        if(headset&&!Ready())return;
        if(mode!="Play"&&mode!="Detect"&&!Directory.Exists(e.Source)&&!Directory.Exists(e.local.Preferences.GameDirectory)){Import();return;}
        Work(()=>{
            if(headset){
                if(e.Sdk==null)e.GetAdb();
                if(mode=="Detect")device=e.Quest(mode);
                else {
                    if(mode!="Play")device=e.Quest("Detect");
                    e.Quest(mode);
                    if(mode!="Play")device=e.Quest("Detect");
                }
            }else if(mode=="Play")e.Play();else e.WindowsInstall(mode=="Repair");
            return T("Opération terminée.","Done.");
        });
    }
    void Check(){
        Work(()=>{
            try{
                e.Check();
                return T("Versions proposées   ","Available versions   ")+"PCVR "+e.catalog["PCVR"].version+"   •   Quest "+e.catalog["Quest"].version+
                    (e.HasUpdate?T("   •   Mise à jour du Manager disponible","   •   Manager update available"):"");
            }catch(Exception ex){return T("Mode hors ligne. Les installations locales restent disponibles. ","Offline. Local installations remain available. ")+ex.Message;}
        });
    }
    void Rebuild(){
        pause=new Button();upgrade=new Button();
        LayoutPage();
    }
    void LayoutPage(){
        SuspendLayout();
        Controls.Clear();
        Title(new Label(),"SheepDogVR Manager",26,18,445,18);
        Add(e.english?"Français":"English",578,17,116,()=>{e.Language(!e.english);Rebuild();});
        Title(new Label(),T("1    Votre copie du jeu","1    Your game files"),26,80,480,12);
        game.AutoEllipsis=true;
        Place(game,28,115,480,32,"");
        Add(T("Importer…","Import…"),516,93,178,Import);
        Title(new Label(),T("2    Installer ou jouer","2    Install or play"),26,156,520,12);
        Place(new Label(),28,190,666,46,T("Anime ×4 est préparé automatiquement la première fois. Vous pouvez interrompre la génération HD puis relancer l’installation.","Anime ×4 is prepared automatically on first install. Pause HD generation and run installation again to resume."));
        for(int i=0;i<2;i++){
            bool headset=i==1; int x=28+340*i;
            Title(headset?quest:pc,"",x,253,325,12);
            Add(T("Installer / Mettre à jour","Install / Update"),x,293,207,()=>Run("Install",headset),true);
            Add(T("Jouer","Play"),x+215,293,108,()=>Run("Play",headset));
            Add(T("Réparer","Repair"),x,342,112,()=>Run("Repair",headset));
            if(headset)Add(T("Détecter en USB","Detect USB"),x+120,342,203,()=>Run("Detect",true));
            else Add(T("Repérer un PCVR…","Locate PCVR…"),x+120,342,203,()=>{
                var path=Pick("SheepDogVR.exe");if(path!=null)Work(()=>{e.Adopt(path);return "PCVR OK";});
            });
        }
        Place(bar,28,411,664,6,"");
        Place(state,28,432,657,68,T("Prêt","Ready"));
        Add(T("Vérifier les versions","Check releases"),28,509,168,Check);
        Add(T("Actualiser Manager","Update Manager"),202,509,175,()=>Work(()=>{e.Upgrade();return T("Fermez puis rouvrez le Manager.","Close and reopen Manager.");}),false,upgrade);
        Add(T("Pause HD","Pause HD"),384,509,124,()=>{var f=e.stop;if(f!=null)File.WriteAllText(f,"pause");},false,pause).Enabled=false;
        Add(T("Journaux","Logs"),515,509,177,()=>Process.Start("explorer.exe",Files.Quote(e.local.Logs)));
        RefreshInfo();ResumeLayout();
    }
    public Window(Engine engine){
        e=engine;
        Text="SheepDogVR Manager "+Engine.Version;
        Font=new Font("Segoe UI",10);ForeColor=ink;BackColor=Color.White;
        ClientSize=new Size(720,580);FormBorderStyle=FormBorderStyle.FixedSingle;
        MaximizeBox=false;StartPosition=FormStartPosition.CenterScreen;
        Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
        e.report=t=>BeginInvoke((Action)(()=>Message(t)));
        e.FindLegacy();
        LayoutPage();
        Shown+=(s,a)=>Check();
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
