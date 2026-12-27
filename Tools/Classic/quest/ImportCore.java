package org.sheepdogvr.bootstrap;

import android.content.res.AssetManager;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.util.Log;
import org.json.*;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.security.*;
import java.util.*;

final class ImportCore {
    static final String TAG="ClassicSetup";
    static final String INTRO="Opening/Introduction_generique_trailer.wav";
    static final String JUNGLE="Jungle_v1_Remastered.wav";
    static final String SOURCE="7b245d58b494b56b4e6eb4b6dbc88fc36e6096e1607a25172656daeedbc06801";
    interface Node {
        String name();
        long size();
        boolean directory();
        List<Node> children() throws IOException;
        FileInputStream open() throws IOException;
    }
    interface Progress { void show(String status,int done,int total); }
    final File base;
    final Progress progress;
    final Map<String,Item> originals=new LinkedHashMap<>();
    final Map<String,int[]> atlas=new HashMap<>();
    final Set<String> audio=new HashSet<>();
    final byte[] buffer=new byte[128*1024];
    final List<String> warnings=new ArrayList<>();

    static final class Item {
        final long size;
        final String hash;
        Item(long n,String h){size=n;hash=h;}
    }

    ImportCore(File base,AssetManager assets, Progress progress) throws IOException {
        this.base=base;
        this.progress=progress;
        try(BufferedReader r=new BufferedReader(new InputStreamReader(assets.open("classic.tsv"),StandardCharsets.UTF_8))) {
            for(String s;(s=r.readLine())!=null;) {
                String[] a=s.split("\t");
                if(a[0].equals("audio")) audio.add("Remastered/"+a[1]);
                else if(a[0].equals("atlas")) atlas.put(a[1],new int[]{Integer.parseInt(a[2]),Integer.parseInt(a[3])});
                else originals.put(a[0],new Item(Long.parseLong(a[1]),a[2]));
            }
        }
        check(originals.size()==563 && atlas.size()==289 && audio.size()==13,"Index incomplet");
        for(String name:new String[]{"original","Audio","hd-v0.1"}) recover(name);
    }
    static void check(boolean ok,String message) throws IOException {
        if(!ok) throw new IOException(message);
    }
    static String key(String s){return s.toLowerCase(Locale.ROOT);}
    static void validName(String s) throws IOException {
        check(!s.isEmpty() && !s.equals(".") && !s.equals("..") && s.length()<=255 &&
              !s.matches("(?s).*[\\\\/\\p{Cntrl}].*"),"Nom de fichier invalide");
    }
    static Map<String,Node> list(Node node) throws IOException {
        Map<String,Node> result=new LinkedHashMap<>();
        if(node!=null) {
            check(node.directory(),"Dossier attendu • "+node.name());
            for(Node child:node.children()) {
                validName(child.name());
                check(result.size()<2048 && result.put(key(child.name()),child)==null,"Nom ambigu ou trop de fichiers");
            }
        }
        return result;
    }
    static void mkdir(File dir) throws IOException {check(dir.isDirectory()||dir.mkdirs(),"Dossier privé inaccessible");}
    static void move(File from,File to) throws IOException {
        check(!to.exists() && from.renameTo(to),"Déplacement impossible • "+from.getName());
    }
    // Only disposable private staging trees are deleted. Never follow links.
    static void discard(File file) throws IOException {
        if(!file.exists()) return;
        if(!Files.isSymbolicLink(file.toPath()) && file.isDirectory()) {
            File[] files=file.listFiles();
            check(files!=null,"Préparation inaccessible");
            for(File f:files) discard(f);
        }
        check(file.delete(),"Nettoyage incomplet");
    }
    File live(String name){return new File(base,name);}
    File stage(String name){return new File(base,".classic-new-"+name);}
    File old(String name){return new File(base,".classic-old-"+name);}
    void archive(String name) throws IOException {
        File dir=new File(base,"packs/previous");
        mkdir(dir);
        move(old(name),new File(dir,name+"-"+UUID.randomUUID()));
    }
    void recover(String name) throws IOException {
        if(old(name).exists()) {
            if(!live(name).exists()) move(old(name),live(name));
            else archive(name);
        }
        discard(stage(name));
    }
    void activate(String name) throws IOException {
        if(live(name).exists()) move(live(name),old(name));
        try {move(stage(name),live(name));}
        catch(IOException e){if(old(name).exists()) move(old(name),live(name));throw e;}
        if(old(name).exists()) archive(name);
    }
    static String hex(byte[] data){
        StringBuilder s=new StringBuilder();
        for(byte b:data) s.append("0123456789abcdef".charAt((b&255)>>4)).append("0123456789abcdef".charAt(b&15));
        return s.toString();
    }
    static MessageDigest sha(){
        try{return MessageDigest.getInstance("SHA-256");}
        catch(NoSuchAlgorithmException e){throw new AssertionError(e);}
    }
    void space(long requested) throws IOException {
        check(base.getUsableSpace()>requested+64L*1024*1024,
              "Espace libre requis • "+(requested/1048576+65)+" Mio");
    }
    void copy(InputStream src,File dest,Item item) throws IOException {
        try(InputStream in=src){
            mkdir(dest.getParentFile());
            check(dest.createNewFile(),"Collision de fichiers");
            MessageDigest digest=sha();
            try(OutputStream out=new FileOutputStream(dest)){
                long left=item.size;
                while(left>0) {
                    int n=in.read(buffer,0,(int)Math.min(left,buffer.length));
                    check(n>0,"Fichier incomplet • "+dest.getName());
                    digest.update(buffer,0,n);
                    out.write(buffer,0,n);
                    left-=n;
                }
                check(in.read()==-1 && hex(digest.digest()).equals(item.hash),"Contenu incompatible • "+dest.getName());
            }
        }
    }
    boolean installed() throws IOException {
        File dir=live("original");
        boolean trusted=new File(base,".classic-pal-v1").isFile();
        int i=0;
        for(Map.Entry<String,Item> e:originals.entrySet()){
            File f=new File(dir,e.getKey());
            if(!f.isFile() || f.length()!=e.getValue().size) return false;
            if(!trusted) {
                if(i++%10==0) progress.show("Vérification de la copie existante",i,originals.size());
                MessageDigest digest=sha();
                try(InputStream in=new FileInputStream(f)){
                    for(int n;(n=in.read(buffer))>0;) digest.update(buffer,0,n);
                }
                if(!hex(digest.digest()).equals(e.getValue().hash))return false;
            }
        }
        if(!trusted) new File(base,".classic-pal-v1").createNewFile();
        return true;
    }
    static void collect(Node folder,String prefix,Map<String,Node> out,int depth,boolean exact) throws IOException {
        check(depth<=6 && out.size()<1600,"Arborescence incompatible");
        for(Node f:list(folder).values()) {
            String name=prefix+f.name();
            if(f.directory()) collect(f,name+"/",out,depth+1,exact);
            else check(out.size()<1600 && out.put(exact?name:key(name),f)==null,"Trop de fichiers ou doublon");
        }
    }
    void install(Node game) throws IOException {
        Map<String,Node> top=list(game);
        List<Node> sources=new ArrayList<>();
        if(top.containsKey("references")) sources.add(game);
        for(Node n:top.values()){
            if(!n.directory() && key(n.name()).endsWith(".iso")) sources.add(n);
            if(n.directory() && !top.containsKey("references") && list(n).containsKey("references")) sources.add(n);
        }
        check(sources.size()==1,"Placez une seule ISO PC PAL ou un dossier extrait dans SheepDogVR/game.");
        Node source=sources.get(0);
        Map<String,Node> inputs=new HashMap<>();
        long size=0;
        for(Item item:originals.values()) size+=item.size;
        space(size);
        if(source.directory()){
            Map<String,Node> children=list(source);
            for(String name:new String[]{"levels","references","musics","voices","bonus"}){
                check(children.containsKey(name),"Dossier manquant • "+name);
                collect(children.get(name),name+"/",inputs,0,false);
            }
        }
        try(FileInputStream iso=source.directory()?null:source.open()){
            Joliet disc=iso==null?null:new Joliet(iso.getChannel(),source.size());
            int i=0;
            for(Map.Entry<String,Item> e:originals.entrySet()){
                String name=e.getKey();
                Item item=e.getValue();
                Node n=inputs.get(key(name));
                check(disc!=null || (n!=null && n.size()==item.size),"Copie PC PAL incompatible • "+name);
                copy(disc==null?n.open():disc.file(name,item.size),new File(stage("original"),name),item);
                progress.show(disc==null?"Copie du jeu":"Extraction de l’ISO",++i,originals.size());
            }
        }
        activate("original");
        new File(base,".classic-pal-v1").createNewFile();
        Log.i(TAG,"PAL verified and installed: 563");
    }
    static byte[] read(Node n) throws IOException {
        check(n!=null && !n.directory() && n.size()>0 && n.size()<=524288,"Manifeste absent ou trop volumineux");
        byte[] bytes=new byte[(int)n.size()];
        try(DataInputStream in=new DataInputStream(n.open())){
            in.readFully(bytes);
            check(in.read()==-1,"Manifeste instable");
        }
        return bytes;
    }
    static JSONObject json(byte[] data) throws JSONException {
        return new JSONObject(new String(data,StandardCharsets.UTF_8));
    }
    static int le(RandomAccessFile r) throws IOException {return Integer.reverseBytes(r.readInt());}
    static void wave(File file,boolean intro) throws IOException {
        try(RandomAccessFile r=new RandomAccessFile(file,"r")){
            check(r.readInt()==0x52494646 && le(r)==file.length()-8 && r.readInt()==0x57415645,"WAV RIFF attendu");
            int rate=0;
            for(int i=0;i<128;i++){
                int tag=r.readInt(),n=le(r);
                long end=r.getFilePointer()+n;
                check(n>=0 && end<=file.length(),"WAV tronqué");
                if(tag==0x666d7420){
                    check(n>=16 && le(r)==0x20001,"WAV PCM stéréo attendu");
                    rate=le(r);
                    check((rate==44100||rate==48000)&&le(r)==rate*4&&le(r)==0x100004,"WAV 16 bits attendu");
                }else if(tag==0x64617461){
                    check(rate>0 && n%4==0 && n>=4*rate*(intro?12:1),"WAV incomplet");
                    return;
                }
                r.seek(end+(n&1));
            }
            throw new IOException("WAV sans données");
        }
    }
    void png(File f,String name) throws IOException {
        try(DataInputStream in=new DataInputStream(new FileInputStream(f))){
            int[] d=atlas.get(name);
            check(in.readLong()==0x89504e470d0a1a0aL && in.readInt()==13 && in.readInt()==0x49484452 &&
                in.readInt()==d[0] && in.readInt()==d[1] && in.readUnsignedShort()==0x0806,"Atlas RGBA ×4 attendu");
        }
        Bitmap b=BitmapFactory.decodeFile(f.getPath());
        check(b!=null,"PNG illisible");
        b.recycle();
    }

    final class Pack {
        final byte[] bytes;
        final Map<String,Node> inputs=new HashMap<>();
        final Map<String,Item> items=new LinkedHashMap<>();
        long size;
        Pack(Node folder,String type,String id) throws IOException,JSONException {
            boolean music=type.equals("audio");
            collect(folder,"",inputs,0,true);
            bytes=read(inputs.remove("pack.json"));
            JSONObject meta=json(bytes);
            JSONArray requirements=meta.getJSONArray("requires");
            check(meta.getInt("schema")==2 && type.equals(meta.getString("type")) && id.equals(meta.getString("id")) &&
                  folder.name().equals(meta.getString("version")) && requirements.length()==1 &&
                  requirements.getString(0).equals("classic-"+type+"-1"),"Version du pack incompatible");
            for(String field:new String[]{"author","origin","license","name"}){
                Object value=meta.get(field);
                check(value instanceof String && !((String)value).trim().isEmpty() && ((String)value).length()<=256,"Provenance incomplète");
            }
            JSONArray platforms=meta.getJSONArray("platforms");
            boolean quest=false;
            for(int i=0;i<platforms.length();i++){
                String p=platforms.getString(i);
                check(p.equals("quest") || p.equals("pcvr"),"Plateforme inconnue");
                quest|=p.equals("quest");
            }
            check(quest && (music || SOURCE.equals(meta.getString("source_key"))),"Pack incompatible avec Quest");
            Set<String> names=new TreeSet<>(music?audio:atlas.keySet());
            if(music){
                if(inputs.containsKey("Opening/"+JUNGLE)){
                    names.remove("Remastered/"+JUNGLE);
                    names.add("Opening/"+JUNGLE);
                    if(inputs.size()==2 && inputs.containsKey(INTRO)) names.retainAll(Collections.singleton("Opening/"+JUNGLE));
                }
                if(inputs.containsKey(INTRO)) names.add(INTRO);
            }
            JSONObject files=meta.getJSONObject("files");
            check(names.equals(inputs.keySet()) && files.length()==names.size(),"Liste du pack incomplète");
            for(String name:names){
                JSONObject entry=files.getJSONObject(name);
                long n=entry.getLong("bytes");
                String hash=entry.getString("sha256");
                check(hash.matches("[0-9a-f]{64}") && n>0 && n<=(music?256L:32L)*1048576 && inputs.get(name).size()==n,
                    "Taille du pack incorrecte");
                items.put(name,new Item(n,hash));
                size+=n;
            }
        }
        boolean same(File dir) throws IOException {
            File metadata=new File(dir,"pack.json");
            if(!metadata.isFile() || metadata.length()!=bytes.length || !Arrays.equals(bytes,Files.readAllBytes(metadata.toPath()))) return false;
            for(String path:items.keySet()){
                File f=new File(dir,path);
                if(!f.isFile() || f.length()!=items.get(path).size)return false;
            }
            return true;
        }
    }
    void fallback(String name) throws IOException {
        // Keep pre-assistant content until a replacement is explicitly imported.
        if(new File(live(name),".classic-managed").isFile()){
            move(live(name),old(name));
            archive(name);
        }
    }
    void sync(Node folder,String type,String choice) throws IOException {
        boolean music=type.equals("audio");
        String name=music?"Audio":"hd-v0.1";
        if(choice.equals("legacy"))return;
        if(choice.equals("original")){
            if(live(name).exists()){move(live(name),old(name));archive(name);}
            return;
        }
        List<Pack> found=new ArrayList<>();
        boolean invalid=false;
        for(Node id:list(folder).values()){
            if(!id.directory() || !id.name().matches("[a-z0-9][a-z0-9-]{0,47}"))continue;
            for(Node v:list(id).values()){
                if(!choice.isEmpty() && !choice.equals(id.name()+"/"+v.name()))continue;
                if(!v.directory() || !v.name().matches("[0-9]{1,5}(\\.[0-9]{1,5}){2}"))continue;
                try {found.add(new Pack(v,type,id.name()));}
                catch(IOException|JSONException e){invalid=true; Log.w(TAG,"Invalid "+type,e);}
                check(found.size()<=1,"Plusieurs packs • précisez selection.json");
            }
        }
        if(found.isEmpty()){
            check(!invalid && choice.isEmpty(),"Pack absent ou incompatible");
            fallback(name);
            return;
        }
        Pack pack=found.get(0);
        if(pack.same(live(name)) && new File(live(name),".classic-managed").isFile()){
            Log.i(TAG,type+" unchanged");
            return;
        }
        space(pack.size);
        int i=0;
        for(String path:pack.items.keySet()){
            File f=new File(stage(name),path);
            copy(pack.inputs.get(path).open(),f,pack.items.get(path));
            if(music) wave(f,path.equals(INTRO)); else png(f,path);
            progress.show(music?"Pistes audio":"Textures HD",++i,pack.items.size());
        }
        Files.write(new File(stage(name),"pack.json").toPath(),pack.bytes);
        check(new File(stage(name),".classic-managed").createNewFile(),"Marquage du pack impossible");
        activate(name);
        Log.i(TAG,type+" activated: "+i);
    }
    void run(Node root,boolean ready) throws IOException {
        Map<String,Node> top=list(root);
        if(!ready) install(top.get("game"));
        if(root==null)return;
        progress.show("Recherche des packs",0,0);
        Map<String,Node> packs=list(top.get("packs"));
        JSONObject selection=new JSONObject();
        if(packs.containsKey("selection.json")){
            try{selection=json(read(packs.get("selection.json")));}
            catch(JSONException|IOException e){warnings.add("selection.json invalide");return;}
        }
        for(String type:new String[]{"audio","textures"}){
            String name=type.equals("audio")?"Audio":"hd-v0.1";
            try {sync(packs.get(type),type,selection.optString(type,""));}
            catch(IOException|RuntimeException e){
                Log.w(TAG,"Optional pack unavailable: "+type,e);
                recover(name);
                fallback(name);
                warnings.add(type+" • "+e.getMessage());
            }
        }
    }
}
