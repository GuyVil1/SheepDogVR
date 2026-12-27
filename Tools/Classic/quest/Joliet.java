package org.sheepdogvr.bootstrap;

import java.io.*;
import java.nio.*;
import java.nio.channels.FileChannel;
import java.nio.charset.StandardCharsets;
import java.util.*;

import static org.sheepdogvr.bootstrap.ImportCore.*;

// ISO 9660 with Joliet names. Never mount, execute, or use disc names as output paths.
final class Joliet {
    final FileChannel in;
    final long length;
    final Map<String,long[]> extents = new HashMap<>();
    final Set<Long> visited = new HashSet<>();
    int entries;

    Joliet(FileChannel channel, long length) throws IOException {
        in = channel;
        this.length = length;
        for (int i=16; i<64; i++) {
            byte[] d = at(i*2048L, 2048);
            check(new String(d,1,5,StandardCharsets.US_ASCII).equals("CD001"), "ISO 9660 requise");
            if ((d[0]&255)==255) break;
            if (d[0]==2 && d[88]=='%' && d[89]=='/' && "@CE".indexOf(d[90])>=0) {
                check(d[128]==0 && d[129]==8, "Secteurs ISO incompatibles");
                directory(u32(d,158)*2048, u32(d,166), "", 0);
                return;
            }
        }
        throw new IOException("Image PC PAL Joliet requise");
    }

    static long u32(byte[] b, int i) {
        return ByteBuffer.wrap(b,i,4).order(ByteOrder.LITTLE_ENDIAN).getInt() & 0xffffffffL;
    }
    byte[] at(long p, int n) throws IOException {
        check(p>=0 && p<=length-n, "ISO tronquée");
        ByteBuffer b=ByteBuffer.allocate(n);
        while(b.hasRemaining()) check(in.read(b,p+b.position())>0,"Lecture ISO impossible");
        return b.array();
    }
    void directory(long pos,long size,String prefix,int depth) throws IOException {
        check(depth<=8 && visited.size()<512 && visited.add(pos) && size>0 && size<=1048576,
              "Répertoire ISO invalide");
        byte[] b=at(pos,(int)size);
        for(int p=0;p<b.length;) {
            int n=b[p]&255;
            if(n==0){p=(p/2048+1)*2048;continue;}
            check(n>=34 && p+n<=b.length && ++entries<16000,"Entrée ISO invalide");
            int len=b[p+32]&255;
            if(len!=1) {
                check(len>0 && len%2==0 && 33+len<=n && (b[p+25]&128)==0,"Nom ISO invalide");
                String name=new String(b,p+33,len,StandardCharsets.UTF_16BE).replaceFirst(";[0-9]+$","");
                validName(name);
                long start=u32(b,p+2)*2048, bytes=u32(b,p+10);
                check(start<=length-bytes,"ISO incomplète");
                if((b[p+25]&2)!=0) directory(start,bytes,prefix+name+"/",depth+1);
                else check(extents.put(key(prefix+name),new long[]{start,bytes})==null,"Doublon ISO");
            }
            p+=n;
        }
    }
    InputStream file(String name,long size) throws IOException {
        long[] range=extents.get(key(name));
        check(range!=null && range[1]==size,"ISO incompatible • "+name);
        return new InputStream() {
            long offset=0;
            public int read(byte[] b,int off,int len) throws IOException {
                if(offset==size) return -1;
                int count=in.read(ByteBuffer.wrap(b,off,(int)Math.min(len,size-offset)),range[0]+offset);
                check(count>0,"ISO tronquée");
                offset+=count;
                return count;
            }
            public int read() throws IOException {
                byte[] b=new byte[1];
                return read(b,0,1)<0 ? -1 : b[0]&255;
            }
        };
    }
}
