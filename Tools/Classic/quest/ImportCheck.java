package org.sheepdogvr.bootstrap;

import android.app.Instrumentation;
import android.os.Bundle;
import java.io.*;
import java.util.*;
import java.nio.file.Files;
import static org.sheepdogvr.bootstrap.ImportCore.*;

// Compiled only into a separate test package with its own UID. No engine and no launcher.
public final class ImportCheck extends Instrumentation {
    static final class Local implements Node {
        final File f;
        Local(File f){this.f=f;}
        public String name(){return f.getName();}
        public boolean directory(){return f.isDirectory();}
        public long size(){return f.length();}
        public FileInputStream open() throws IOException {return new FileInputStream(f);}
        public List<Node> children() throws IOException {
            List<Node> nodes=new ArrayList<>();
            File[] files=f.listFiles();
            check(files!=null,"Test directory");
            for(File c:files)nodes.add(new Local(c));
            return nodes;
        }
    }
    @Override public void onCreate(Bundle args){super.onCreate(args);start();}
    ImportCore importer(File dir) throws IOException {
        mkdir(dir);
        return new ImportCore(dir,getContext().getAssets(),(stage,i,n)->{});
    }
    @Override public void onStart(){
        Bundle out=new Bundle();
        try {
            check(getContext().getPackageName().equals("org.sheepdogvr.assistantcheck"),"Isolation");
            File root=getContext().getFilesDir();
            File src=new File(root,"input");
            File session=new File(root,"session-"+UUID.randomUUID());
            ImportCore a=importer(new File(session,"fresh"));
            check(!a.installed(),"Fresh profile");
            try{a.install(null);throw new AssertionError("Missing game");}catch(IOException expected){}
            File save=a.live("Infogrames/save-test");
            mkdir(save.getParentFile());
            Files.write(save.toPath(),new byte[]{42});
            a.run(new Local(src),false);
            check(a.installed() && a.warnings.isEmpty(),"ISO "+a.warnings);
            check(new File(a.live("Audio"),INTRO).isFile() && new File(a.live("hd-v0.1"),"pack.json").isFile(),"Packs");
            File orig=a.live("original");
            long stamp=orig.lastModified();
            ImportCore next=importer(a.base);
            next.run(new Local(src),next.installed());
            check(stamp==orig.lastModified() && !a.live("packs/previous").exists(),"Duplicate import");
            ImportCore b=importer(new File(session,"extracted"));
            File game=b.live("game");
            mkdir(game);
            File wrapper=new File(game,"PC PAL");
            move(orig,wrapper);
            b.run(new Local(b.base),false);
            check(b.installed() && !b.live("Audio").exists() && !b.live("hd-v0.1").exists(),"Extracted");
            move(wrapper,orig);
            File tree=new File(session,"empty");
            mkdir(tree);
            a.run(new Local(tree),true);
            check(!a.live("Audio").exists() && !a.live("hd-v0.1").exists(),"Fallback");
            move(orig,a.old("original"));
            mkdir(a.stage("original"));
            check(importer(a.base).installed() && !a.stage("original").exists(),"Interrupted import recovery");
            check(Files.readAllBytes(save.toPath())[0]==42,"Save");
            File bad=new File(tree,"game/bad.iso");
            mkdir(bad.getParentFile());
            Files.write(bad.toPath(),new byte[34000]);
            try{a.install(new Local(bad.getParentFile()));throw new AssertionError("Invalid ISO");}catch(IOException expected){}
            check(a.installed(),"Keep original");
            discard(session);
            out.putString("result","PASS ISO, folder, PAL hashes, packs, no reimport, fallback, missing, invalid ISO, recovery, save");
            finish(-1,out);
        }catch(Throwable e){
            out.putString("failure",android.util.Log.getStackTraceString(e));
            finish(1,out);
        }
    }
}
