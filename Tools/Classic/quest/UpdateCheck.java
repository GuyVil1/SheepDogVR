package org.sheepdogvr.bootstrap;

import android.app.Instrumentation;
import android.content.Context;
import android.os.Bundle;
import java.io.*;
import java.nio.file.*;
import org.json.*;
import static org.sheepdogvr.bootstrap.ImportCore.*;

// Only in the isolated QA application, never in the distributed APK.
public final class UpdateCheck extends Instrumentation {
    @Override public void onCreate(Bundle b){super.onCreate(b);start();}
    interface Work{void run() throws Exception;}
    static void reject(String reason,Work work) throws Exception {
        try{work.run();}catch(ClassicUpdate.Invalid expected){
            check(reason.equals(expected.getMessage()),"Expected "+reason+" got "+expected.getMessage());return;
        }
        throw new AssertionError("Accepted "+reason);
    }
    static void exercise(Context c,File root)throws Exception{
        File apk=new File(root,"release.apk");
        JSONObject asset=new JSONObject();
        String name="SheepDogVR-0.0.9-classic.7-code21-arm64.apk";
        asset.put("name",name).put("state","uploaded").put("size",apk.length())
            .put("browser_download_url","https://github.com/GuyVil1/SheepDogVR/releases/download/v1.1.6/"+name)
            .put("digest","sha256:"+hex(sha().digest(Files.readAllBytes(apk.toPath()))));
        JSONObject row=new JSONObject().put("tag_name","v1.1.6").put("draft",false).put("prerelease",false)
            .put("assets",new JSONArray().put(asset));
        JSONArray data=new JSONArray().put(row);
        ClassicUpdate.Item item=ClassicUpdate.latest(data.toString());
        check(item.newer(20)&&!item.newer(21)&&!item.newer(22),"Version");
        row.put("draft",true);
        reject("unavailable",()->ClassicUpdate.latest(data.toString()));
        row.put("draft",false).put("prerelease",true);
        reject("unavailable",()->ClassicUpdate.latest(data.toString()));
        row.put("prerelease",false);
        asset.put("browser_download_url","http://example.invalid/");
        reject("catalog",()->ClassicUpdate.latest(data.toString()));
        reject("space",()->ClassicUpdate.space(1024,item.size));
        ClassicUpdate u=new ClassicUpdate();
        OutputStream sink=new OutputStream(){public void write(int i){}public void write(byte[] b,int off,int n){}};
        try(InputStream in=new FileInputStream(apk)){u.copy(item,in,sink,p->{});}
        reject("integrity",()->u.copy(item,new ByteArrayInputStream(new byte[64]),sink,p->{}));
        byte[] bad=Files.readAllBytes(apk.toPath());
        bad[bad.length/2]^=1;
        reject("integrity",()->u.copy(item,new ByteArrayInputStream(bad),sink,p->{}));
        u.cancel();
        try{u.copy(item,new ByteArrayInputStream(new byte[0]),sink,p->{});throw new AssertionError("cancel");}
        catch(InterruptedIOException expected){}
        try{new ClassicUpdate().copy(item,new InputStream(){public int read()throws IOException{throw new java.net.UnknownHostException();}},sink,p->{});
            throw new AssertionError("offline");}catch(java.net.UnknownHostException expected){}
        ClassicUpdate.validate(c.getPackageManager(),c.getPackageName(),apk,item);
        reject("signature",()->ClassicUpdate.validate(c.getPackageManager(),c.getPackageName(),new File(root,"other.apk"),item));
    }
    @Override public void onStart(){
        Bundle out=new Bundle();
        try{
            Context c=getTargetContext();
            check(c.getPackageName().equals("org.sheepdogvr.updatecheck"),"Isolation");
            File root=c.getFilesDir();
            ImportCore core=new ImportCore(root,c.getAssets(),(stage,i,n)->{});
            String[] witnesses={"Infogrames/qa/Progress.dat","Infogrames/qa/VrOptions.dat","hd-v0.1/qa","Audio/qa"};
            if(BuildConfig.VERSION_CODE==20){
                exercise(c,root);
                if(!core.installed())core.run(new ImportCheck.Local(new File(root,"input")),false);
                for(String path:witnesses){
                    File file=new File(root,path);mkdir(file.getParentFile());Files.write(file.toPath(),new byte[]{87,42});
                }
                out.putString("result","PASS 20 available/current/offline/short/corrupt/cancel/storage/draft/preview/redirect/certificate rejected/ISO");
            }else{
                check(core.installed() && BuildConfig.VERSION_CODE==21,"After update");
                for(String path:witnesses)check(java.util.Arrays.equals(Files.readAllBytes(new File(root,path).toPath()),new byte[]{87,42}),path);
                out.putString("result","PASS 21 updated profile retained");
            }
            finish(-1,out);
        }catch(Throwable fault){out.putString("error",android.util.Log.getStackTraceString(fault));finish(1,out);}
    }
}
