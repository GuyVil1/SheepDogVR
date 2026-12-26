package org.sheepdogvr.bootstrap;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.text.Layout;
import android.text.StaticLayout;
import android.text.TextPaint;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.Charset;

// SDL render thread only. No UI thread or Android view is involved.
// The native card cache calls this only when text or selection changes.
final class MenuCanvas {
    private static final Charset WESTERN = Charset.forName("windows-1252");
    private static final int CYAN=0xff4fdef7, GOLD=0xffffc33d, WHITE=0xfffafdff;
    private static final int DIALOGUE=300, SIGN=301, FRAME=302, PROMPT=303;
    private final TextPaint paint=new TextPaint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG);
    private final byte[] scratch=new byte[2048];
    private Bitmap bitmap;
    private Canvas canvas;

    MenuCanvas() {
        paint.setTypeface(Typeface.create("sans-serif-medium", Typeface.NORMAL));
    }

    private void rect(int x, int y, int w, int h, int color) {
        paint.setColor(color);
        canvas.drawRect(x,y,x+w,y+h,paint);
    }

    int draw(ByteBuffer out, ByteBuffer lines, int page, int count, int stride, int w, int h) {
        if (bitmap==null || bitmap.getWidth()!=w || bitmap.getHeight()!=h) {
            bitmap=Bitmap.createBitmap(w,h,Bitmap.Config.ARGB_8888);
            canvas=new Canvas(bitmap);
        }
        lines.order(ByteOrder.nativeOrder());
        bitmap.eraseColor(CYAN);
        rect(5,5,w-10,h-10,0xff07142d);
        boolean main=page==0, options=page>=100, prompt=page==PROMPT, sign=page==SIGN;
        int pitch=count>9?(h-64)/count:76;
        int height=prompt?64+count*pitch:h;
        if (page!=FRAME) for(int i=0;i<count;i++) {
            lines.position(i*stride);
            int y=lines.getInt();
            boolean selected=lines.get()!=0;
            lines.get(scratch);
            int n=0;
            while(n<scratch.length && scratch[n]!=0) ++n;
            String label=new String(scratch,0,n,WESTERN);
            if(page==DIALOGUE) {
                paint.setTextAlign(Paint.Align.LEFT);
                paint.setColor(WHITE);
                for(int size=66;size>=20;size-=2) {
                    paint.setTextSize(size);
                    StaticLayout layout=StaticLayout.Builder.obtain(label,0,n,paint,w-120)
                        .setAlignment(Layout.Alignment.ALIGN_CENTER).setIncludePad(false).build();
                    if(layout.getHeight()>h-72 && size>20) continue;
                    height=Math.min(h,layout.getHeight()+72);
                    canvas.save();
                    canvas.translate(60,36);
                    canvas.scale(1,Math.min(1f,(h-72f)/Math.max(1,layout.getHeight())));
                    layout.draw(canvas);
                    canvas.restore();
                    break;
                }
                break;
            }
            int center=prompt?32+pitch/2+i*pitch:sign?h/2+(2*i+1-count)*pitch/2:
                main?144+160*i:options?y*3+20:page==3?y*3+12:page==5?165+210*i:page==4?114+170*i:98+144*i;
            int half=prompt||sign?pitch/2-2:main?68:options?31:page==3?36:58;
            if(selected) {
                rect(38,center-half,w-76,2*half,0xff173654);
                rect(38,center-half,10,2*half,GOLD);
            }
            if(!main && i==0 && !sign && !prompt) rect(w/2-106,center+half+2,212,3,CYAN);
            paint.setTextAlign(Paint.Align.CENTER);
            paint.setColor(selected?GOLD:WHITE);
            float size=prompt||sign?pitch*.75f:main?98:options?(y>=178?44:60):page==3?64:82;
            paint.setTextSize(size);
            float width=paint.measureText(label);
            if(width>w-148) paint.setTextSize(size*(w-148)/width);
            canvas.drawText(label,w/2f,center-(paint.ascent()+paint.descent())*.5f,paint);
        }
        if(height<h) rect(0,height-5,w,5,CYAN);
        bitmap.copyPixelsToBuffer(out);
        return height;
    }
}
