package org.sheepdogvr.bootstrap;

import android.app.*;
import android.content.*;
import android.content.pm.*;
import android.os.Build;
import org.json.*;
import java.io.*;
import java.net.*;
import java.nio.charset.StandardCharsets;
import java.security.*;
import java.util.regex.*;
import java.util.zip.ZipFile;
import javax.net.ssl.HttpsURLConnection;

// GitHub's HTTPS release metadata is the live catalog. No account or token on device.
final class ClassicUpdate {
    static final String REPO="GuyVil1/SheepDogVR";
    static final String PACKAGE="org.sheepdogvr.original";
    static final String INDEX="https://api.github.com/repos/"+REPO+"/releases?per_page=30";
    static final Pattern NAME=Pattern.compile("SheepDogVR-([0-9]+\\.[0-9]+\\.[0-9]+-classic\\.[0-9]+)-code([1-9][0-9]{0,8})-arm64\\.apk");
    static final long LIMIT=256L*1024*1024;
    interface Progress { void report(int percent); }
    static class Item {
        final long code,size;
        final String version,url,digest;
        Item(Matcher match,String url,long size,String digest){
            version=match.group(1); code=Long.parseLong(match.group(2));
            this.url=url; this.size=size; this.digest=digest;
        }
        boolean newer(long installed){return code>installed;}
    }
    static class Invalid extends IOException { Invalid(String reason){super(reason);} }
    volatile boolean cancelled;
    volatile HttpsURLConnection active;
    void cancel(){
        cancelled=true;
        HttpsURLConnection request=active;
        if(request!=null)new Thread(request::disconnect,"CancelDownload").start();
    }
    void check() throws InterruptedIOException {
        if(cancelled)throw new InterruptedIOException("cancelled");
    }
    static Item latest(String body) throws JSONException,IOException {
        JSONArray releases=new JSONArray(body);
        Item best=null;
        for(int i=0;i<releases.length();i++){
            JSONObject r=releases.getJSONObject(i);
            String tag=r.optString("tag_name");
            if(r.optBoolean("draft",true)||r.optBoolean("prerelease",true)||
               !tag.matches("v1\\.(0|[1-9][0-9]*)\\.(0|[1-9][0-9]*)"))continue;
            JSONArray files=r.getJSONArray("assets");
            for(int j=0;j<files.length();j++){
                JSONObject a=files.getJSONObject(j);
                Matcher m=NAME.matcher(a.getString("name"));
                if(!m.matches())continue;
                String url="https://github.com/"+REPO+"/releases/download/"+tag+"/"+m.group();
                String digest=a.optString("digest");
                long bytes=a.getLong("size");
                if(!url.equals(a.optString("browser_download_url"))||!"uploaded".equals(a.optString("state"))||
                    !digest.matches("sha256:[0-9a-f]{64}")||bytes<=0||bytes>LIMIT)throw new Invalid("catalog");
                Item next=new Item(m,url,bytes,digest.substring(7));
                if(best!=null && best.code==next.code && !best.digest.equals(next.digest))throw new Invalid("catalog");
                if(best==null||next.code>best.code)best=next;
            }
        }
        if(best==null)throw new Invalid("unavailable");
        return best;
    }
    InputStream open(String url,boolean index) throws IOException {
        for(int redirects=0;redirects<4;redirects++){
            check();
            URL target=new URL(url);
            if(!"https".equals(target.getProtocol()) || target.getUserInfo()!=null || target.getPort()!=-1 ||
                !(redirects==0 ? target.getHost().equals(index?"api.github.com":"github.com") :
                  !index && (target.getHost().equals("release-assets.githubusercontent.com")||
                             target.getHost().equals("objects.githubusercontent.com"))))throw new Invalid("redirect");
            HttpsURLConnection conn=(HttpsURLConnection)target.openConnection();
            active=conn;
            conn.setInstanceFollowRedirects(false);
            conn.setUseCaches(false);
            conn.setConnectTimeout(12000);
            conn.setReadTimeout(20000);
            conn.setRequestProperty("User-Agent","SheepDogVR-Quest/"+BuildConfig.VERSION_NAME);
            conn.setRequestProperty("Accept",index?"application/vnd.github+json":"application/octet-stream");
            conn.setRequestProperty("Accept-Encoding","identity");
            int status=conn.getResponseCode();
            if(status==200)return conn.getInputStream();
            String next=conn.getHeaderField("Location");
            conn.disconnect();
            if(status==404||status==403||status==429)throw new Invalid("unavailable");
            if(index||status<300||status>=400||next==null)throw new IOException("HTTP "+status);
            url=next;
        }
        throw new Invalid("redirect");
    }
    void close(){if(active!=null)active.disconnect();active=null;}
    Item search() throws IOException,JSONException {
        try(InputStream in=open(INDEX,true); ByteArrayOutputStream data=new ByteArrayOutputStream()){
            byte[] buf=new byte[16384];
            for(int n;(n=in.read(buf))!=-1;){
                check();
                if(data.size()+n>1800000)throw new Invalid("catalog");
                data.write(buf,0,n);
            }
            return latest(data.toString(StandardCharsets.UTF_8.name()));
        }finally{close();}
    }
    static void space(long free,long size) throws Invalid {
        if(free<2*size+96L*1024*1024)throw new Invalid("space");
    }
    void copy(Item item,InputStream in,OutputStream out,Progress progress) throws IOException {
        byte[] buf=new byte[65536];
        MessageDigest sha=ImportCore.sha();
        long bytes=0;
        int previous=-1;
        for(int n;(n=in.read(buf))!=-1;){
            check();
            bytes+=n;
            if(bytes>item.size)throw new Invalid("integrity");
            sha.update(buf,0,n);
            out.write(buf,0,n);
            int pct=(int)(bytes*100/item.size);
            if(pct!=previous){progress.report(pct);previous=pct;}
        }
        check();
        if(bytes!=item.size || !ImportCore.hex(sha.digest()).equals(item.digest))throw new Invalid("integrity");
    }
    static void validate(PackageManager pm,String installedPackage,File apk,Item item) throws IOException,PackageManager.NameNotFoundException {
        PackageInfo old=pm.getPackageInfo(installedPackage,PackageManager.GET_SIGNING_CERTIFICATES);
        PackageInfo next=pm.getPackageArchiveInfo(apk.getAbsolutePath(),PackageManager.GET_SIGNING_CERTIFICATES);
        if(next==null||!PACKAGE.equals(next.packageName)||next.getLongVersionCode()!=item.code||
           !item.version.equals(next.versionName)||next.applicationInfo==null||
           next.applicationInfo.minSdkVersion>Build.VERSION.SDK_INT)throw new Invalid("incompatible");
        if(old.signingInfo==null||next.signingInfo==null)throw new Invalid("signature");
        android.content.pm.Signature[] a=old.signingInfo.getApkContentsSigners(),b=next.signingInfo.getApkContentsSigners();
        if(a==null||b==null||a.length!=1||b.length!=1||!a[0].equals(b[0]))throw new Invalid("signature");
        if(!item.newer(old.getLongVersionCode()))throw new Invalid("incompatible");
        try(ZipFile zip=new ZipFile(apk)){
            for(String path:new String[]{"lib/arm64-v8a/libmain.so","lib/arm64-v8a/libSDL3.so",
                "lib/arm64-v8a/libopenxr_loader.so","lib/arm64-v8a/libc++_shared.so",
                "assets/Audio/Opening/Introduction_generique_trailer.wav","assets/Audio/Opening/Jungle_v1_Remastered.wav"})
                if(zip.getEntry(path)==null || zip.getEntry(path).getSize()<=0)throw new Invalid("incompatible");
        }
    }
    void download(Context context,Item item,File apk,Progress progress) throws Exception {
        space(apk.getParentFile().getUsableSpace(),item.size);
        try(InputStream input=open(item.url,false);FileOutputStream out=new FileOutputStream(apk)){
            copy(item,input,out,progress);
            out.getFD().sync();
        }finally{close();}
        validate(context.getPackageManager(),context.getPackageName(),apk,item);
    }
    void install(Activity activity,File apk,Item item) throws Exception {
        if(!PACKAGE.equals(activity.getPackageName())||!activity.getPackageManager().canRequestPackageInstalls())
            throw new Invalid("permission");
        PackageInstaller pi=activity.getPackageManager().getPackageInstaller();
        PackageInstaller.SessionParams p=new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
        p.setAppPackageName(PACKAGE);
        p.setSize(item.size);
        if(Build.VERSION.SDK_INT>=31)p.setRequireUserAction(PackageInstaller.SessionParams.USER_ACTION_REQUIRED);
        int id=pi.createSession(p);
        boolean committed=false;
        try(PackageInstaller.Session s=pi.openSession(id)){
            try(InputStream input=new FileInputStream(apk);OutputStream out=s.openWrite("base.apk",0,item.size)){
                copy(item,input,out,v->{});
                s.fsync(out);
            }
            check();
            Intent result=new Intent(activity,UpdateResult.class).setPackage(PACKAGE);
            int flags=PendingIntent.FLAG_UPDATE_CURRENT;
            if(Build.VERSION.SDK_INT>=31)flags|=PendingIntent.FLAG_MUTABLE;
            s.commit(PendingIntent.getActivity(activity,id,result,flags).getIntentSender());
            committed=true;
        }finally{if(!committed)pi.abandonSession(id);}
    }
}
