#ifdef SDW_ENABLE_VR
#include "vr_menu_card.h"
#include <cstring>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace {
struct Line {
    int y;
    bool selected;
    char text[320];
};
struct Card {
    int page, count;
    Line lines[20];
};
Card current = {-1}, previous = {-1};
}

void VR_MenuBegin(int page)
{
    current = {};
    current.page = page;
}

void VR_MenuLine(int y, const char *text, bool selected)
{
    if (current.page < 0 || current.count >= 20 || !text) return;
    Line &line = current.lines[current.count++];
    line.y = y;
    line.selected = selected;
    std::strncpy(line.text, text, sizeof(line.text) - 1);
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
    for (int i = 0; i < current.count; ++i) {
        const Line &line = current.lines[i];
        const bool heading = !main && i == 0;
        const int center = main ? 144 + 160*i : options ? line.y*3+20 :
                           current.page == 3 ? line.y*3+12 :
                           current.page == 5 ? 165+210*i :
                           current.page == 4 ? 114+170*i : 98+144*i;
        const int half = main ? 68 : options ? 31 : current.page == 3 ? 36 : 58;
        if (line.selected) {
            rect(38,center-half,w-76,2*half,RGB(23,54,84));
            rect(38,center-half,10,2*half,gold);
        }
        if (heading) rect(w/2-106,center+half+2,212,3,cyan);
        wchar_t text[320];
        MultiByteToWideChar(1252,0,line.text,-1,text,320);
        const int size = main ? 98 : options ? (line.y >= 178 ? 44 : 60) :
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
#else
    return false;
#endif
}
#endif
