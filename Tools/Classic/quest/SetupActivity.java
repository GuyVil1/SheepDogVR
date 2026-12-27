package org.sheepdogvr.bootstrap;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.*;
import android.database.Cursor;
import android.graphics.*;
import android.net.Uri;
import android.os.*;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.util.Log;
import android.view.*;
import android.widget.*;
import java.io.*;
import java.util.*;
import java.util.concurrent.Executors;
import java.util.concurrent.ExecutorService;
import static org.sheepdogvr.bootstrap.ImportCore.*;

public final class SetupActivity extends Activity {
    private static final String TREE="primary:Download/SheepDogVR";
    private static final int PICK=91;
    private static final ExecutorService worker=Executors.newSingleThreadExecutor();
    private TextView title,body;
    private ProgressBar bar;
    private Button select,play;
    private boolean running,ready,pending,launched;
    private volatile boolean resumed;
    private boolean fr;
    private long last;
    private String tr(String french,String english){return fr?french:english;}
    private int dp(int n){return Math.round(n*getResources().getDisplayMetrics().density);}
    private SharedPreferences prefs(){return getSharedPreferences("classic-setup",MODE_PRIVATE);}

    // Resolve only children returned for the exact persisted user grant. Never query raw shared paths.
    final class DocumentNode implements Node {
        final Uri tree;
        final String id,label;
        final boolean dir;
        final long length;
        DocumentNode(Uri tree,String id,String name,boolean dir,long size){
            this.tree=tree;this.id=id;this.label=name;this.dir=dir;this.length=size;
        }
        public String name(){return label;}
        public long size(){return length;}
        public boolean directory(){return dir;}
        public List<Node> children() throws IOException {
            List<Node> nodes=new ArrayList<>();
            String[] fields={Document.COLUMN_DOCUMENT_ID,Document.COLUMN_DISPLAY_NAME,Document.COLUMN_MIME_TYPE,Document.COLUMN_SIZE};
            Uri children=DocumentsContract.buildChildDocumentsUriUsingTree(tree,id);
            try(Cursor c=getContentResolver().query(children,fields,null,null,null)){
                check(c!=null && !c.getExtras().getBoolean(DocumentsContract.EXTRA_LOADING),"Dossier inaccessible");
                while(c.moveToNext()){
                    String child=c.getString(0);
                    String name=c.getString(1);
                    check(name!=null && child!=null && child.equals(id+"/"+name) && nodes.size()<2048,"Entrée non locale ou invalide");
                    nodes.add(new DocumentNode(tree,child,name,Document.MIME_TYPE_DIR.equals(c.getString(2)),c.getLong(3)));
                }
            }
            return nodes;
        }
        public FileInputStream open() throws IOException {
            ParcelFileDescriptor fd=getContentResolver().openFileDescriptor(DocumentsContract.buildDocumentUriUsingTree(tree,id),"r");
            check(fd!=null,"Fichier inaccessible");
            return new ParcelFileDescriptor.AutoCloseInputStream(fd);
        }
    }

    private TextView text(LinearLayout view,int sp,int color){
        TextView t=new TextView(this);
        t.setTextSize(sp);t.setTextColor(color);t.setPadding(0,dp(6),0,dp(6));
        t.setLineSpacing(dp(2),1);
        view.addView(t);
        return t;
    }
    private Button button(LinearLayout view,String label,int color){
        Button b=new Button(this);
        b.setText(label);b.setAllCaps(false);b.setTextSize(17);b.setTextColor(0xff081827);
        b.setBackgroundTintList(android.content.res.ColorStateList.valueOf(color));
        LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,dp(60));
        lp.topMargin=dp(6);view.addView(b,lp);
        return b;
    }
    @Override public void onCreate(Bundle state){
        super.onCreate(state);
        fr=Locale.getDefault().getLanguage().equals("fr");
        ScrollView scroll=new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.setBackgroundColor(0xff081827);
        LinearLayout box=new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setGravity(Gravity.CENTER_VERTICAL);
        box.setPadding(dp(36),dp(18),dp(36),dp(18));
        scroll.addView(box,new ScrollView.LayoutParams(-1,-2));
        text(box,16,0xff64e0ff).setText("SHEEPDOGVR   /   QUEST     •     CLASSIC");
        title=text(box,26,Color.WHITE);
        title.setTypeface(Typeface.DEFAULT_BOLD);
        body=text(box,17,0xffd5ecfa);
        bar=new ProgressBar(this,null,android.R.attr.progressBarStyleHorizontal);
        box.addView(bar,new LinearLayout.LayoutParams(-1,dp(18)));
        select=button(box,tr("Choisir le dossier SheepDogVR","Select the SheepDogVR folder"),0xffffbf56);
        play=button(box,tr("Jouer avec la copie installée","Play installed copy"),0xff71e4ff);
        updates=button(box,tr("Mises à jour","Updates")+"  ·  "+BuildConfig.VERSION_NAME,0xffd5ecfa);
        updates.setOnClickListener(v->beginCheck());
        select.setOnClickListener(v->choose());
        play.setOnClickListener(v->launch());
        setContentView(scroll);
        start();
    }
    private Button updates;
    private ClassicUpdate operation;
    private ClassicUpdate.Item offer;
    private static final int SETTINGS=92;
    private final Runnable autoLaunch=()->{if(resumed && operation==null)launch();};
    private String installedVersion(){return tr("Installée • ","Installed • ")+BuildConfig.VERSION_NAME+" ("+BuildConfig.VERSION_CODE+")";}
    private void readyToPlay(){
        prompt("");
        body.setText(installedVersion()+"\n"+tr("Lancement automatique dans 5 secondes. Touchez Mises à jour pour rester ici.",
            "Starting in 5 seconds. Select Updates to stay here."));
        select.setVisibility(View.GONE);
        play.setText(tr("Jouer maintenant","Play now"));
        updates.postDelayed(autoLaunch,5000);
    }
    private void beginCheck(){
        updates.removeCallbacks(autoLaunch);
        if(operation!=null || running)return;
        ClassicUpdate request=new ClassicUpdate();
        operation=request;
        AlertDialog dialog=working(tr("Recherche sur GitHub…","Checking GitHub…"),request);
        worker.execute(()->{
            try{
                ClassicUpdate.Item item=request.search();
                runOnUiThread(()->{
                    if(!complete(request,dialog))return;
                    String info=installedVersion()+"\n"+tr("Disponible • ","Available • ")+item.version+" ("+item.code+")";
                    if(!item.newer(BuildConfig.VERSION_CODE)){
                        message(info+"\n\n"+tr("Votre version est à jour.","You are up to date."));
                        return;
                    }
                    new AlertDialog.Builder(this).setTitle(tr("Mise à jour Quest","Quest update"))
                        .setMessage(info+"\n\n"+tr("Android peut demander l’autorisation d’installer depuis SheepDogVR. Confirmez ensuite la mise à jour dans Android. Gardez le jeu installé.",
                            "Android may ask you to allow installs from SheepDogVR. Confirm the update in Android. Keep the game installed."))
                        .setPositiveButton(tr("Télécharger","Download"),(d,i)->authorize(item))
                        .setNegativeButton(android.R.string.cancel,null).show();
                });
            }catch(Exception e){failure(request,dialog,e);}
        });
    }
    private void authorize(ClassicUpdate.Item item){
        if(getPackageManager().canRequestPackageInstalls()){download(item);return;}
        offer=item;
        try{
            startActivityForResult(new Intent(android.provider.Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                Uri.parse("package:"+getPackageName())),SETTINGS);
        }catch(RuntimeException e){
            offer=null;
            message(tr("Autorisation indisponible sur ce casque. Utilisez l’installation manuelle par-dessus la version actuelle.",
                "Permission unavailable. Use a manual in-place update."));
        }
    }
    private AlertDialog working(String text,ClassicUpdate request){
        AlertDialog d=new AlertDialog.Builder(this).setTitle(installedVersion()).setMessage(text)
            .setNegativeButton(android.R.string.cancel,(dialog,i)->request.cancel()).setOnCancelListener(dialog->request.cancel()).show();
        d.setCanceledOnTouchOutside(false);
        return d;
    }
    private boolean complete(ClassicUpdate request,AlertDialog d){
        if(operation!=request)return false;
        operation=null;
        if(isDestroyed()||isFinishing())return false;
        d.dismiss();
        return !request.cancelled;
    }
    private void message(String text){
        new AlertDialog.Builder(this).setTitle(tr("Mises à jour","Updates")).setMessage(text)
            .setPositiveButton(android.R.string.ok,null).show();
    }
    private void failure(ClassicUpdate request,AlertDialog d,Exception error){
        runOnUiThread(()->{
            if(!complete(request,d))return;
            String reason=tr("Connexion indisponible ou téléchargement interrompu.","Offline or interrupted download.");
            if(error instanceof ClassicUpdate.Invalid){
                switch(error.getMessage()){
                    case "space": reason=tr("Espace de stockage insuffisant.","Not enough storage.");break;
                    case "signature": reason=tr("Signature différente. Ne désinstallez rien.","Different signing certificate. Do not uninstall.");break;
                    case "permission": reason=tr("Installation non autorisée.","Installation not authorized.");break;
                    case "unavailable": reason=tr("Dépôt privé ou aucune version compatible accessible.","Private repository or no compatible release available.");break;
                    default: reason=tr("Paquet invalide, incomplet ou incompatible.","Invalid, incomplete or incompatible package.");
                }
            }
            message(reason+"\n"+tr("Votre installation est conservée.","Your installation is preserved."));
        });
    }
    private void download(ClassicUpdate.Item item){
        ClassicUpdate request=new ClassicUpdate();
        operation=request;
        String label=tr("Téléchargement • ","Downloading • ");
        AlertDialog dialog=working(label+"0 %",request);
        worker.execute(()->{
            File apk=null;
            try{
                File area=new File(getCacheDir(),"classic-update");
                ImportCore.mkdir(area);
                File[] stale=area.listFiles();
                if(stale!=null)for(File file:stale)if(file.getName().matches("pending-[0-9]+\\.apk"))file.delete();
                apk=File.createTempFile("pending-",".apk",area);
                request.download(this,item,apk,pct->runOnUiThread(()->{
                    if(dialog.isShowing())dialog.setMessage(pct<100?label+pct+" %":tr("Vérification et préparation…","Verifying and preparing…"));
                }));
                if(!resumed)request.cancel();
                request.check();
                request.install(this,apk,item);
                runOnUiThread(()->complete(request,dialog));
            }catch(Exception e){failure(request,dialog,e);}
            finally{if(apk!=null)apk.delete();}
        });
    }
    @Override protected void onDestroy(){
        if(updates!=null)updates.removeCallbacks(autoLaunch);
        if(operation!=null)operation.cancel();
        super.onDestroy();
    }
    private String instructions(){
        return tr("Dans Download/SheepDogVR/game, placez votre ISO PC PAL ou les cinq dossiers extraits du jeu. ",
                  "In Download/SheepDogVR/game, place your PC PAL ISO or the five extracted game folders. ")+
          "Levels, References, Musics, Voices, Bonus.\n\n"+
          tr("Packs facultatifs dans SheepDogVR/packs/audio et packs/textures. Préparez la HD sur PC.\n\nOuvrez Download, sélectionnez SheepDogVR puis « Utiliser ce dossier ». Seule la lecture est demandée.",
             "Optional packs go in SheepDogVR/packs/audio and packs/textures. Prepare HD on PC.\n\nOpen Download, select SheepDogVR and choose “Use this folder”. Read access only.");
    }
    private void choose(){
        Intent intent=new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE)
            .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION)
            .putExtra(DocumentsContract.EXTRA_INITIAL_URI,
                DocumentsContract.buildDocumentUri("com.android.externalstorage.documents",TREE));
        try{startActivityForResult(intent,PICK);}
        catch(ActivityNotFoundException e){prompt(tr("Sélecteur Android indisponible.","Android folder picker unavailable."));}
    }
    private boolean correct(Uri uri){
        return uri!=null && "content".equals(uri.getScheme()) &&
          "com.android.externalstorage.documents".equals(uri.getAuthority()) &&
          DocumentsContract.isTreeUri(uri) && TREE.equals(DocumentsContract.getTreeDocumentId(uri));
    }
    @Override protected void onActivityResult(int request,int result,Intent data){
        super.onActivityResult(request,result,data);
        if(request==SETTINGS){
            ClassicUpdate.Item pendingItem=offer;
            offer=null;
            if(pendingItem!=null && getPackageManager().canRequestPackageInstalls())download(pendingItem);
            else message(tr("Autorisation non accordée. Jeu conservé.","Permission not granted. Game kept."));
            return;
        }
        if(request!=PICK || result!=RESULT_OK || data==null)return;
        Uri uri=data.getData();
        if(!correct(uri)){prompt(tr("Sélectionnez Download/SheepDogVR, ni game ni packs.","Select Download/SheepDogVR itself."));return;}
        try{
            getContentResolver().takePersistableUriPermission(uri,Intent.FLAG_GRANT_READ_URI_PERMISSION);
            prefs().edit().putString("tree",uri.toString()).apply();
            start();
        }catch(SecurityException e){prompt(tr("Autorisation de lecture refusée.","Read permission denied."));}
    }
    private void prompt(String message){
        running=false;
        getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        title.setText(ready?tr("Jeu installé","Game installed"):tr("Préparer le jeu","Set up your game"));
        body.setText((message.isEmpty()?"":message+"\n\n")+instructions());
        bar.setVisibility(View.GONE);
        updates.setVisibility(View.VISIBLE);
        select.setVisibility(View.VISIBLE);
        play.setVisibility(ready?View.VISIBLE:View.GONE);
    }
    private void progress(String s,int done,int total){
        long now=SystemClock.elapsedRealtime();
        if(done>0 && done<total && now-last<100)return;
        last=now;
        runOnUiThread(()->{
            if(isDestroyed() || isFinishing())return;
            title.setText(fr?s:(s.contains("ISO")?"Extracting ISO":s.contains("HD")?"HD textures":
                s.contains("audio")?"Audio tracks":s.contains("packs")?"Checking packs":"Preparing game"));
            bar.setIndeterminate(total==0);
            if(total>0){bar.setMax(total);bar.setProgress(done);}
            body.setText(total>0?done+" / "+total+"     •     "+(100*done/total)+" %":tr("Un instant…","Please wait…"));
        });
    }
    private void start(){
        if(running)return;
        updates.setVisibility(View.GONE);
        running=true;
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        select.setVisibility(View.GONE);
        play.setVisibility(View.GONE);
        bar.setVisibility(View.VISIBLE);
        progress("Vérification du jeu",0,0);
        worker.execute(()->{
            try{
                ImportCore core=new ImportCore(getFilesDir(),getAssets(),this::progress);
                ready=core.installed();
                Log.i(TAG,"Installed PAL: "+ready);
                Uri tree=Uri.parse(prefs().getString("tree",""));
                if(!correct(tree)){
                    runOnUiThread(()->prompt(ready?tr("Liez le dossier pour importer les packs, ou continuez avec vos ressources actuelles.","Link the folder to import packs, or play with your current content."):""));
                    return;
                }
                core.run(new DocumentNode(tree,TREE,"SheepDogVR",true,0),ready);
                ready=true;
                runOnUiThread(()->{
                    running=false;
                    if(core.warnings.isEmpty())readyToPlay();
                    else prompt(tr("Packs ignorés • ","Skipped packs • ")+String.join("\n",core.warnings));
                });
            }catch(Exception e){
                Log.w(TAG,"Setup incomplete",e);
                runOnUiThread(()->prompt(e instanceof SecurityException?tr("Renouvelez l’accès au dossier.","Grant folder access again."):
                    tr("Import interrompu • ","Import interrupted • ")+e.getMessage()));
            }
        });
    }
    @Override protected void onResume(){super.onResume();resumed=true;if(pending)launch();}
    @Override protected void onPause(){resumed=false;super.onPause();}
    private void launch(){
        if(!ready || running || operation!=null || launched || isFinishing() || isDestroyed())return;
        if(!resumed){pending=true;return;}
        launched=true;
        Intent game=new Intent(this,EngineActivity.class).setAction(Intent.ACTION_MAIN)
            .addCategory("com.oculus.intent.category.VR");
        Log.i(TAG,"Launching existing VR activity");
        startActivity(game);
        finish();
    }
}
