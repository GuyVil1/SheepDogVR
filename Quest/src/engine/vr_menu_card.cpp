#ifdef SDW_ENABLE_VR
#include "vr_menu_card.h"
#include <string>
#include <unordered_map>
#include <cstring>
#ifdef __ANDROID__
#include <cstddef>
#include <jni.h>
#include <SDL3/SDL.h>
#endif
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace {
struct Line {
    int y;
    bool selected;
    char text[2048];
};
struct Card {
    int page, count;
    Line lines[20];
};
Card current = {-1}, previous = {-1};
}

namespace {
Card prompt;
bool capturingPrompt, selectedPrompt;
char speech[2048];
int speechHeight = VR_CARD_H;
int lastX;
}

// Each loaded bank randomizes font cells in place. Keep the unshuffled
// spelling for Windows typography without changing a single random draw.
static std::unordered_map<const char *,std::string> plain;
void VR_NewTextBank() { plain.clear(); }
void VR_RememberText(const char *text) { plain.emplace(text,text); }
const char *VR_PlainText(const char *text)
{
    auto found=plain.find(text);
    return found!=plain.end() && found->second.size()==std::strlen(text) ? found->second.c_str() : text;
}

void VR_PromptBegin()
{
    prompt = {};
    prompt.page = VR_CARD_PROMPT;
    capturingPrompt = true;
    selectedPrompt = false;
}
void VR_PromptEnd() { capturingPrompt = false; }
bool VR_InPrompt() { return capturingPrompt; }
void VR_PromptSelection(bool selected) { selectedPrompt = selected; }

void VR_QueueSpeech(const char *text)
{
    int n = 0;
    for (const unsigned char *p = (const unsigned char *)text; *p && n < (int)sizeof(speech)-1; ++p) {
        if (*p == 1) { p += 3; continue; } // expanded inline RGB token
        if (*p >= 32 || *p == '\n') speech[n++] = (char)*p;
    }
    speech[n] = 0;
}
bool VR_HasSpeech() { return prompt.count || speech[0] != 0; }
void VR_ClearSpeech() { prompt.count = 0; speech[0] = 0; }
int VR_SpeechHeight() { return speechHeight; }

void VR_CardGlyph(unsigned char ch, int x, int y, int pitch)
{
    Card &target = capturingPrompt ? prompt : current;
    if ((!capturingPrompt && target.page != VR_CARD_SIGN) || ch < 32) return;
    if (!target.count || target.lines[target.count-1].y != y) {
        if (target.count == 20) return;
        Line &line = target.lines[target.count++];
        line.y = y;
        line.selected = capturingPrompt && selectedPrompt;
        lastX = x;
    }
    char *s = target.lines[target.count-1].text;
    int n = (int)std::strlen(s);
    if (n >= 316) return;
    if (x > lastX + pitch/2) s[n++] = ' ';
    s[n] = (char)ch;
    lastX = x + pitch;
}

void VR_MenuBegin(int page)
{
    current = {};
    current.page = page;
    if (page == VR_CARD_DIALOGUE && prompt.count) current = prompt;
    else if (page == VR_CARD_DIALOGUE) VR_MenuLine(0, speech, false);
}

void VR_MenuLine(int y, const char *text, bool selected)
{
    if (current.page < 0 || current.count >= 20 || !text) return;
    Line &line = current.lines[current.count++];
    line.y = y;
    line.selected = selected;
    std::strncpy(line.text, text, current.page==VR_CARD_DIALOGUE ? sizeof(line.text)-1 : 319);
}

int VR_MenuPage() { return current.count ? current.page : -1; }
bool VR_MenuChanged() { return std::memcmp(&previous, &current, sizeof(Card)) != 0; }

bool VR_MenuRaster(unsigned int *pixels)
{
#ifdef _WIN32
    // Rasterize only on a label/selection change. No bundled font or new dependency.
    const int w = VR_CARD_W, h = VR_CARD_H;
    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = w;
    info.bmiHeader.biHeight = -h;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void *bits = nullptr;
    HDC dc = CreateCompatibleDC(nullptr);
    if (!dc) return false;
    HBITMAP bmp = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bmp) { DeleteDC(dc); return false; }
    auto oldBitmap = SelectObject(dc, bmp);
    auto rect = [dc](int x, int y, int width, int height, COLORREF color) {
        RECT bounds = {x, y, x + width, y + height};
        SetDCBrushColor(dc, color);
        FillRect(dc, &bounds, (HBRUSH)GetStockObject(DC_BRUSH));
    };
    const COLORREF cyan = RGB(79,222,247), gold = RGB(255,195,61);
    rect(0,0,w,h,cyan);
    rect(5,5,w-10,h-10,RGB(7,20,45));
    SetBkMode(dc, TRANSPARENT);
    const bool main = current.page == 0;
    const bool options = current.page >= 100;
    bool ok = true;
    const bool interactive = current.page == VR_CARD_PROMPT;
    const bool reading = current.page == VR_CARD_SIGN;
    const int pitch = current.count > 9 ? (h-64)/current.count : 76;
    if (interactive) {
        speechHeight = 64 + current.count*pitch;
        rect(0,speechHeight-5,w,5,cyan);
    }
    if (current.page == VR_CARD_DIALOGUE) {
        wchar_t text[2048] = {};
        MultiByteToWideChar(1252,0,current.lines[0].text,-1,text,2048);
        const UINT flags = DT_WORDBREAK | DT_CENTER | DT_NOPREFIX;
        for (int size=66; size>=22; size-=2) {
            HFONT font = CreateFontW(-size,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                                     OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe UI");
            auto old = SelectObject(dc,font);
            RECT area = {60,0,w-60,h};
            DrawTextW(dc,text,-1,&area,flags|DT_CALCRECT);
            const int height = area.bottom;
            if (height <= h-72 && area.right <= w-60) {
                speechHeight = height+72;
                rect(5,5,w-10,h-10,RGB(7,20,45));
                rect(0,speechHeight-5,w,5,cyan);
                area = {60,36,w-60,speechHeight-36};
                SetTextColor(dc,RGB(250,253,255));
                ok = font && DrawTextW(dc,text,-1,&area,flags);
                SelectObject(dc,old);
                DeleteObject(font);
                break;
            }
            SelectObject(dc,old);
            DeleteObject(font);
            ok = false;
        }
    } else if (current.page != VR_CARD_FRAME) for (int i = 0; i < current.count; ++i) {
        const Line &line = current.lines[i];
        const bool heading = !main && i == 0 && !reading && !interactive;
        const int center = interactive ? 32 + pitch/2 + i*pitch :
                           reading ? h/2 + (2*i+1-current.count)*pitch/2 : main ? 144 + 160*i : options ? line.y*3+20 :
                           current.page == 3 ? line.y*3+12 :
                           current.page == 5 ? 165+210*i :
                           current.page == 4 ? 114+170*i : 98+144*i;
        const int half = interactive || reading ? pitch/2-2 : main ? 68 : options ? 31 : current.page == 3 ? 36 : 58;
        if (line.selected) {
            rect(38,center-half,w-76,2*half,RGB(23,54,84));
            rect(38,center-half,10,2*half,gold);
        }
        if (heading) rect(w/2-106,center+half+2,212,3,cyan);
        wchar_t text[320];
        MultiByteToWideChar(1252,0,line.text,-1,text,320);
        const int size = interactive || reading ? pitch*3/4 : main ? 98 : options ? (line.y >= 178 ? 44 : 60) :
                         current.page == 3 ? 64 : 82;
        auto font = [](int height) {
            return CreateFontW(-height,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                               OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,
                               DEFAULT_PITCH,L"Segoe UI");
        };
        HFONT face = font(size);
        auto oldFont = SelectObject(dc, face);
        SIZE extent = {};
        GetTextExtentPoint32W(dc,text,lstrlenW(text),&extent);
        if (extent.cx > w-148) {
            SelectObject(dc,oldFont);
            DeleteObject(face);
            face = font(size*(w-148)/extent.cx);
            SelectObject(dc,face);
        }
        SetTextColor(dc,line.selected ? gold : RGB(250,253,255));
        RECT row = {52,center-half,w-52,center+half};
        if (!face || !DrawTextW(dc,text,-1,&row,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|DT_NOCLIP))
            ok = false;
        SelectObject(dc,oldFont);
        DeleteObject(face);
    }
    GdiFlush();
    // GDI BGR to RGBA with the engine's inverted opacity.
    for (int i = 0; i < w*h; ++i) {
        unsigned int c = ((unsigned int *)bits)[i] & 0xffffffu;
        pixels[i] = ((c & 255) << 16) | (c & 0xff00) | (c >> 16) |
                    (c == 0x07142d ? 0x26000000u : 0u);
    }
    SelectObject(dc,oldBitmap);
    DeleteObject(bmp);
    DeleteDC(dc);
    if (ok) previous = current;
    return ok;
#elif defined(__ANDROID__)
    // Native-order lines borrowed for this call only. The JNI local frame
    // releases the activity and direct buffer wrappers on the SDL thread.
    static_assert(offsetof(Line,selected)==4 && offsetof(Line,text)==5);
    auto *env=static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    if (!env || env->PushLocalFrame(8)<0) return false;
    jobject activity=static_cast<jobject>(SDL_GetAndroidActivity());
    jclass cls=activity?env->GetObjectClass(activity):nullptr;
    jmethodID render=cls?env->GetMethodID(cls,"renderVrCard",
        "(Ljava/nio/ByteBuffer;Ljava/nio/ByteBuffer;IIIII)I"):nullptr;
    const int size=VR_CARD_W*VR_CARD_H;
    jobject output=render?env->NewDirectByteBuffer(pixels,size*4):nullptr;
    jobject lines=output?env->NewDirectByteBuffer(current.lines,sizeof(current.lines)):nullptr;
    int height=lines?env->CallIntMethod(activity,render,output,lines,current.page,current.count,
                                       (int)sizeof(Line),VR_CARD_W,VR_CARD_H):0;
    if (env->ExceptionCheck()) {
        env->ExceptionDescribe();
        env->ExceptionClear();
        height=0;
    }
    env->PopLocalFrame(nullptr);
    if (height<=0 || height>VR_CARD_H) return false;
    // Bitmap ARGB_8888 is RGBA in native byte order. The panel shader
    // uses inverse opacity, exactly as for the PCVR texture upload.
    for (int i=0;i<size;i++) {
        unsigned int rgb=pixels[i]&0xffffffu;
        pixels[i]=rgb|(rgb==0x2d1407u?0x26000000u:0u);
    }
    speechHeight=height;
    previous=current;
    return true;
#else
    return false;
#endif
}
#endif
