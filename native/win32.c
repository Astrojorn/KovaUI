#define UNICODE
#define _UNICODE
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <windowsx.h>
#include <initguid.h>
#include <d2d1.h>
#include <dwrite.h>
#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include "../c.h"

enum { DRAW=1, CLICK=2, KEY=3, SCROLL=4, RESIZE=5 };
static HWND win;
static DWORD owner;
static ID2D1Factory *factory;
static ID2D1HwndRenderTarget *target;
static ID2D1SolidColorBrush *brush;
static IDWriteFactory *writer;
typedef struct FontCache {float size; int bold; IDWriteTextFormat* format;} FontCache;
static FontCache fonts[16];
static unsigned font_next;
static KuiEvent pending;
static int have_pending, drawing, frames, clips, failed;
static float dpi=96;

static int valid(void){return win && owner==GetCurrentThreadId();}
static void release_target(void){
    if(brush){ID2D1SolidColorBrush_Release(brush);brush=NULL;}
    if(target){ID2D1HwndRenderTarget_Release(target);target=NULL;}
}
static void release_all(void){
    release_target();
    for(unsigned i=0;i<16;i++) if(fonts[i].format){IDWriteTextFormat_Release(fonts[i].format);fonts[i].format=NULL;}
    if(writer){IDWriteFactory_Release(writer);writer=NULL;}
    if(factory){ID2D1Factory_Release(factory);factory=NULL;}
}
static D2D1_COLOR_F color(uint32_t rgb){
    return (D2D1_COLOR_F){((rgb>>16)&255)/255.f,((rgb>>8)&255)/255.f,(rgb&255)/255.f,1.f};
}
static void signal_event(int kind, float x,float y,int value){
    RECT rect={0};GetClientRect(win,&rect);
    pending=(KuiEvent){kind,x,y,(rect.right-rect.left)*96.f/dpi,(rect.bottom-rect.top)*96.f/dpi,value,(GetKeyState(VK_SHIFT)<0)?1u:0u};
    have_pending=1;
}
static LRESULT CALLBACK winproc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {PAINTSTRUCT ps;BeginPaint(h,&ps);EndPaint(h,&ps); if(IsWindowVisible(h)&&!IsIconic(h))signal_event(DRAW,0,0,0);return 0;}
    case WM_SIZE: if(wp!=SIZE_MINIMIZED){
        if(target&&!drawing){D2D1_SIZE_U s={(UINT32)LOWORD(lp),(UINT32)HIWORD(lp)};
            if(s.width && s.height && FAILED(ID2D1HwndRenderTarget_Resize(target,&s))) release_target();}
        InvalidateRect(h,NULL,FALSE);
    }return 0;
    case WM_DPICHANGED: dpi=(float)HIWORD(wp);if(dpi<=0)dpi=96;
        if(target) ID2D1HwndRenderTarget_SetDpi(target,dpi,dpi);
        {RECT *r=(RECT*)lp;SetWindowPos(h,NULL,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);}return 0;
    case WM_LBUTTONUP: signal_event(CLICK,GET_X_LPARAM(lp)*96.f/dpi,GET_Y_LPARAM(lp)*96.f/dpi,0);return 0;
    case WM_KEYDOWN: signal_event(KEY,0,0,(int)wp);return 0;
    case WM_MOUSEWHEEL: {POINT pt={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(h,&pt);
        signal_event(SCROLL,pt.x*96.f/dpi,pt.y*96.f/dpi,GET_WHEEL_DELTA_WPARAM(wp));return 0;}
    case WM_CLOSE: DestroyWindow(h);return 0;
    case WM_DESTROY: win=NULL;have_pending=0;PostQuitMessage(0);return 0;
    default:return DefWindowProcW(h,msg,wp,lp);
    }
}
static int ensure_target(void){
    if(target)return 1;
    RECT r; if(!GetClientRect(win,&r)||r.right<=0||r.bottom<=0)return 0;
    D2D1_RENDER_TARGET_PROPERTIES p={0};
    p.type=D2D1_RENDER_TARGET_TYPE_HARDWARE;p.pixelFormat.format=DXGI_FORMAT_UNKNOWN;
    p.pixelFormat.alphaMode=D2D1_ALPHA_MODE_UNKNOWN;p.dpiX=dpi;p.dpiY=dpi;
    D2D1_HWND_RENDER_TARGET_PROPERTIES hp={win,{(UINT32)r.right,(UINT32)r.bottom},D2D1_PRESENT_OPTIONS_NONE};
    HRESULT hr=ID2D1Factory_CreateHwndRenderTarget(factory,&p,&hp,&target);
    if(FAILED(hr))return 0;
    D2D1_COLOR_F white=color(0xffffff);
    if(FAILED(ID2D1HwndRenderTarget_CreateSolidColorBrush(target,&white,NULL,&brush))){release_target();return 0;}
    return 1;
}
int32_t kui_open(const char *title,int32_t w,int32_t h){
    if(win||owner||!title||w<160||h<120||w>8192||h>8192)return 0;
    owner=GetCurrentThreadId();frames=clips=drawing=failed=have_pending=0;font_next=0;
    MSG q; while(PeekMessageW(&q,NULL,WM_QUIT,WM_QUIT,PM_REMOVE)){}
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WCHAR name[256];if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,title,-1,name,256))goto fail;
    if(FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,&IID_ID2D1Factory,NULL,(void**)&factory)))goto fail;
    if(FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,&IID_IDWriteFactory,(IUnknown**)&writer)))goto fail;
    WNDCLASSW wc={0};wc.lpfnWndProc=winproc;wc.hInstance=GetModuleHandleW(NULL);wc.hCursor=LoadCursorW(NULL,IDC_ARROW);wc.lpszClassName=L"KovaUI.Window.01";
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)goto fail;
    win=CreateWindowExW(0,wc.lpszClassName,name,WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,w,h,NULL,NULL,wc.hInstance,NULL);
    if(!win)goto fail;
    dpi=(float)GetDpiForWindow(win);if(dpi<=0)dpi=96;
    if(!ensure_target())goto fail;
    ShowWindow(win,SW_SHOWNORMAL);InvalidateRect(win,NULL,FALSE);return 1;
fail:
    if(win)DestroyWindow(win);
    release_all();owner=0;return 0;
}
void kui_close(void){
    if(owner!=GetCurrentThreadId())return;
    if(drawing){while(clips>0){ID2D1HwndRenderTarget_PopAxisAlignedClip(target);clips--;}ID2D1HwndRenderTarget_EndDraw(target,NULL,NULL);drawing=0;}
    if(win)DestroyWindow(win);
    release_all();owner=0;have_pending=0;
}
KuiEvent kui_next(void){
    if(!valid()||failed)return (KuiEvent){0};
    MSG m;
    while(!have_pending){
        int r=GetMessageW(&m,NULL,0,0);
        if(r<=0||!valid())return (KuiEvent){0};
        TranslateMessage(&m);DispatchMessageW(&m);
        if(!valid())return (KuiEvent){0};
    }
    have_pending=0;return pending;
}
void kui_invalidate(void){if(valid())InvalidateRect(win,NULL,FALSE);}
int32_t kui_title(const char* title){WCHAR text[256];if(!valid()||!title||!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,title,-1,text,256))return 0;return SetWindowTextW(win,text)!=0;}
int32_t kui_begin(uint32_t rgb){
    if(!valid()||drawing||failed||IsIconic(win))return 0;
    if(!ensure_target()){failed=1;return 0;}
    D2D1_COLOR_F bg=color(rgb);ID2D1HwndRenderTarget_BeginDraw(target);
    ID2D1HwndRenderTarget_Clear(target,&bg);drawing=1;clips=0;return 1;
}
int32_t kui_end(void){
    if(!valid()||!drawing)return -1;
    while(clips>0){ID2D1HwndRenderTarget_PopAxisAlignedClip(target);clips--;}
    drawing=0;HRESULT hr=ID2D1HwndRenderTarget_EndDraw(target,NULL,NULL);
    if(hr==D2DERR_RECREATE_TARGET){release_target();kui_invalidate();return 0;}
    if(FAILED(hr)){failed=1;return -1;}
    if(frames<INT32_MAX)frames++;return 1;
}
static int geometry(float x,float y,float w,float h){return isfinite(x)&&isfinite(y)&&isfinite(w)&&isfinite(h)&&w>0&&h>0&&isfinite(x+w)&&isfinite(y+h);}
static D2D1_RECT_F rect(float x,float y,float w,float h){return (D2D1_RECT_F){x,y,x+w,y+h};}
static void tint(uint32_t rgb){D2D1_COLOR_F c=color(rgb);ID2D1SolidColorBrush_SetColor(brush,&c);}
void kui_fill(float x,float y,float w,float h,float radius,uint32_t rgb){
    if(!valid()||!drawing||!geometry(x,y,w,h))return;
    tint(rgb);D2D1_RECT_F r=rect(x,y,w,h);
    if(isfinite(radius)&&radius>0){D2D1_ROUNDED_RECT rr={r,radius,radius};ID2D1HwndRenderTarget_FillRoundedRectangle(target,&rr,(ID2D1Brush*)brush);}
    else ID2D1HwndRenderTarget_FillRectangle(target,&r,(ID2D1Brush*)brush);
}
static IDWriteTextFormat *format(float size,int bold){
    for(unsigned i=0;i<16;i++) if(fonts[i].format&&fonts[i].size==size&&fonts[i].bold==bold)return fonts[i].format;
    unsigned i=font_next++%16;if(fonts[i].format){IDWriteTextFormat_Release(fonts[i].format);fonts[i].format=NULL;}
    if(FAILED(IDWriteFactory_CreateTextFormat(writer,L"Segoe UI",NULL,bold?DWRITE_FONT_WEIGHT_SEMI_BOLD:DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,size,L"en-US",&fonts[i].format)))return NULL;
    fonts[i].size=size;fonts[i].bold=bold;IDWriteTextFormat_SetWordWrapping(fonts[i].format,DWRITE_WORD_WRAPPING_NO_WRAP);return fonts[i].format;
}
void kui_label(const uint8_t* bytes,size_t len,float x,float y,float w,float h,float size,uint32_t rgb,int32_t bold){
    if(!valid()||!drawing||!geometry(x,y,w,h)||!isfinite(size)||size<1||size>256||!bytes||!len||len>4096)return;
    WCHAR buffer[4096];int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)bytes,(int)len,buffer,4096);
    if(!n)return;IDWriteTextFormat *f=format(size,bold!=0);if(!f)return;
    D2D1_RECT_F r=rect(x,y,w,h);tint(rgb);
    ID2D1HwndRenderTarget_DrawText(target,buffer,(UINT32)n,f,&r,(ID2D1Brush*)brush,D2D1_DRAW_TEXT_OPTIONS_CLIP,DWRITE_MEASURING_MODE_NATURAL);
}
void kui_clip(float x,float y,float w,float h){
    if(!valid()||!drawing||clips>=64||!geometry(x,y,w,h))return;
    D2D1_RECT_F r=rect(x,y,w,h);
    ID2D1HwndRenderTarget_PushAxisAlignedClip(target,&r,D2D1_ANTIALIAS_MODE_ALIASED);clips++;
}
void kui_unclip(void){if(valid()&&drawing&&clips>0){ID2D1HwndRenderTarget_PopAxisAlignedClip(target);clips--;}}
int32_t kui_frames(void){return frames;}
