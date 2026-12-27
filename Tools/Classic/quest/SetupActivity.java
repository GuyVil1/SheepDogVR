package org.sheepdogvr.bootstrap;

import android.app.Activity;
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
    private boolean running,ready,resumed,pending,launched;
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
        select.setOnClickListener(v->choose());
        play.setOnClickListener(v->launch());
        setContentView(scroll);
        start();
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
                    if(core.warnings.isEmpty())launch();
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
        if(!ready || running || launched || isFinishing() || isDestroyed())return;
        if(!resumed){pending=true;return;}
        launched=true;
        Intent game=new Intent(this,EngineActivity.class).setAction(Intent.ACTION_MAIN)
            .addCategory("com.oculus.intent.category.VR");
        Log.i(TAG,"Launching existing VR activity");
        startActivity(game);
        finish();
    }
}
