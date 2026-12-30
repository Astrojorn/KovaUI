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
#include <string.h>
#include <imm.h>
#include <wincodec.h>
#include "../c.h"

enum { DRAW=1, CLICK=2, KEY=3, SCROLL=4, RESIZE=5, TEXT_INPUT=6, IME_UPDATE=7, IME_COMMIT=8, POINTER_DOWN=9, POINTER_MOVE=10, POINTER_UP=11, POINTER_CANCEL=12 };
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
static WCHAR high_surrogate;
static int ime_enabled;
static uint8_t ime_buffer[4096];
static size_t ime_len;
static void ime_read(HWND h,DWORD flag,int event);

static int valid(void){return win && owner==GetCurrentThreadId();}
#define IMAGE_SLOTS 16
#define IMAGE_BUDGET (64u*1024u*1024u)
typedef struct ImageSlot {uint32_t id,width,height;size_t bytes;uint8_t *pixels;ID2D1Bitmap *bitmap;} ImageSlot;
static ImageSlot images[IMAGE_SLOTS];
static size_t image_bytes;
static uint32_t next_image_id;
static int pointer_button;
static ImageSlot *image_find(uint32_t id){if(!id)return NULL;for(int i=0;i<IMAGE_SLOTS;i++)if(images[i].id==id)return &images[i];return NULL;}
static int image_slot(uint32_t w,uint32_t h,size_t *bytes){
    if(!valid()||!w||!h||w>4096||h>4096)return -1;
    size_t n=(size_t)w*h*4;
    if(n>IMAGE_BUDGET-image_bytes)return -1;
    for(int i=0;i<IMAGE_SLOTS;i++)if(!images[i].id){*bytes=n;return i;}
    return -1;
}
static uint32_t image_install(int i,uint32_t w,uint32_t h,uint8_t*p,size_t n){
    if(i<0||i>=IMAGE_SLOTS||next_image_id==UINT32_MAX)return 0;
    images[i]=(ImageSlot){++next_image_id,w,h,n,p,NULL};image_bytes+=n;return images[i].id;
}
static void release_image(ImageSlot *s){
    if(s->bitmap)ID2D1Bitmap_Release(s->bitmap);
    if(s->pixels)HeapFree(GetProcessHeap(),0,s->pixels);
    image_bytes-=s->bytes;*s=(ImageSlot){0};
}
static void release_image_bitmaps(void){for(int i=0;i<IMAGE_SLOTS;i++)if(images[i].bitmap){ID2D1Bitmap_Release(images[i].bitmap);images[i].bitmap=NULL;}}
static void release_images(void){for(int i=0;i<IMAGE_SLOTS;i++)if(images[i].id)release_image(&images[i]);}

static void release_target(void){
    release_image_bitmaps();
    if(brush){ID2D1SolidColorBrush_Release(brush);brush=NULL;}
    if(target){ID2D1HwndRenderTarget_Release(target);target=NULL;}
}
static void release_all(void){
    release_target();
    release_images();
    for(unsigned i=0;i<16;i++) if(fonts[i].format){IDWriteTextFormat_Release(fonts[i].format);fonts[i].format=NULL;}
    if(writer){IDWriteFactory_Release(writer);writer=NULL;}
    if(factory){ID2D1Factory_Release(factory);factory=NULL;}
}
static D2D1_COLOR_F color(uint32_t rgb){
    return (D2D1_COLOR_F){((rgb>>16)&255)/255.f,((rgb>>8)&255)/255.f,(rgb&255)/255.f,1.f};
}
static void signal_event(int kind, float x,float y,int value){
    RECT rect={0};GetClientRect(win,&rect);
    pending=(KuiEvent){kind,x,y,(rect.right-rect.left)*96.f/dpi,(rect.bottom-rect.top)*96.f/dpi,value,((GetKeyState(VK_SHIFT)<0)?1u:0u)|((GetKeyState(VK_CONTROL)<0)?2u:0u)};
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
    case WM_KILLFOCUS: high_surrogate=0;return DefWindowProcW(h,msg,wp,lp);
    case WM_LBUTTONDOWN: case WM_MBUTTONDOWN: case WM_RBUTTONDOWN: {
        if(pointer_button)return 0;
        pointer_button=msg==WM_LBUTTONDOWN?1:msg==WM_MBUTTONDOWN?2:3;
        SetCapture(h);
        signal_event(POINTER_DOWN,GET_X_LPARAM(lp)*96.f/dpi,GET_Y_LPARAM(lp)*96.f/dpi,pointer_button);
        return 0;
    }
    case WM_MOUSEMOVE:
        if(pointer_button){signal_event(POINTER_MOVE,GET_X_LPARAM(lp)*96.f/dpi,GET_Y_LPARAM(lp)*96.f/dpi,pointer_button);return 0;}
        break;
    case WM_LBUTTONUP: case WM_MBUTTONUP: case WM_RBUTTONUP: {
        int button=msg==WM_LBUTTONUP?1:msg==WM_MBUTTONUP?2:3;
        if(pointer_button&&button!=pointer_button)return 0;
        pointer_button=0;if(GetCapture()==h)ReleaseCapture();
        signal_event(button==1?CLICK:POINTER_UP,GET_X_LPARAM(lp)*96.f/dpi,GET_Y_LPARAM(lp)*96.f/dpi,button==1?0:button);return 0;
    }
    case WM_CAPTURECHANGED: case WM_CANCELMODE:
        if(pointer_button){pointer_button=0;if(GetCapture()==h)ReleaseCapture();signal_event(POINTER_CANCEL,0,0,0);return 0;}
        break;
    case WM_KEYDOWN: signal_event(KEY,0,0,(int)wp);return 0;
    case WM_CHAR: {
        uint32_t cp=(uint32_t)wp;
        if(cp>=0xd800&&cp<=0xdbff){high_surrogate=(WCHAR)cp;return 0;}
        if(cp>=0xdc00&&cp<=0xdfff){
            if(!high_surrogate)return 0;
            cp=0x10000+(((uint32_t)high_surrogate-0xd800)<<10)+(cp-0xdc00);
        }
        high_surrogate=0;
        if(cp>=32&&cp!=127&&cp<=0x10ffff)signal_event(TEXT_INPUT,0,0,(int)cp);
        return 0;
    }
    case WM_UNICHAR:
        if(wp==UNICODE_NOCHAR)return TRUE;
        if(wp>=32&&wp!=127&&wp<=0x10ffff&&!(wp>=0xd800&&wp<=0xdfff))signal_event(TEXT_INPUT,0,0,(int)wp);
        return 0;
    case WM_IME_SETCONTEXT:
        if(ime_enabled)lp&=~ISC_SHOWUICOMPOSITIONWINDOW;
        return DefWindowProcW(h,msg,wp,lp);
    case WM_IME_STARTCOMPOSITION:
        if(ime_enabled){ime_len=0;signal_event(IME_UPDATE,0,0,0);return 0;}break;
    case WM_IME_COMPOSITION:
        if(ime_enabled){
            if(lp&GCS_RESULTSTR)ime_read(h,GCS_RESULTSTR,IME_COMMIT);
            else if(lp&GCS_COMPSTR)ime_read(h,GCS_COMPSTR,IME_UPDATE);
            return 0;
        }break;
    case WM_IME_ENDCOMPOSITION:
        if(ime_enabled){ime_len=0;signal_event(IME_UPDATE,0,0,0);return 0;}break;
    case WM_MOUSEWHEEL: {POINT pt={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(h,&pt);
        signal_event(SCROLL,pt.x*96.f/dpi,pt.y*96.f/dpi,GET_WHEEL_DELTA_WPARAM(wp));return 0;}
    case WM_CLOSE: DestroyWindow(h);return 0;
    case WM_DESTROY: pointer_button=0;win=NULL;have_pending=0;PostQuitMessage(0);return 0;
    default:break;
    }
    return DefWindowProcW(h,msg,wp,lp);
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
    owner=GetCurrentThreadId();frames=clips=drawing=failed=have_pending=0;font_next=0;high_surrogate=0;ime_enabled=0;ime_len=0;pointer_button=0;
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
    release_all();owner=0;have_pending=0;ime_enabled=0;ime_len=0;high_surrogate=0;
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

// Native Unicode/IME, DirectWrite text geometry and clipboard adapters.
// All use the window owner's thread. Clipboard operations are explicit calls only.
static size_t utf16_to_utf8(const WCHAR *s, size_t n, uint8_t *out, size_t cap) {
    if(n==0)return 0;
    if(n>4096||cap>4096||!out)return SIZE_MAX;
    int k=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s,(int)n,(char*)out,(int)cap,NULL,NULL);
    return k>0?(size_t)k:SIZE_MAX;
}
static int utf8_to_utf16(const uint8_t *s,size_t n,WCHAR *out){
    if(!n)return 0;
    if(!s||n>4096)return -1;
    int k=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)s,(int)n,out,4096);
    return k>0?k:-1;
}
static void ime_read(HWND h,DWORD flag,int event){
    HIMC ctx=ImmGetContext(h);
    ime_len=0;
    if(ctx){
        LONG bytes=ImmGetCompositionStringW(ctx,flag,NULL,0);
        if(bytes>0&&bytes<=8192&&bytes%sizeof(WCHAR)==0){
            WCHAR buf[4096];
            LONG got=ImmGetCompositionStringW(ctx,flag,buf,(DWORD)bytes);
            if(got==bytes){
                size_t n=utf16_to_utf8(buf,(size_t)got/sizeof(WCHAR),ime_buffer,sizeof ime_buffer);
                if(n!=SIZE_MAX)ime_len=n;
            }
        }
        ImmReleaseContext(h,ctx);
    }
    signal_event(event,0,0,0);
}
int32_t kui_read_ime(uint8_t *out,size_t cap){
    if(!valid()||!out||cap<ime_len)return -1;
    if(ime_len)memcpy(out,ime_buffer,ime_len);
    return (int32_t)ime_len;
}
void kui_ime_focus(int32_t active){
    if(!valid())return;
    active=active!=0;
    if(ime_enabled&&!active){
        ime_enabled=0;
        HIMC ctx=ImmGetContext(win);
        if(ctx){ImmNotifyIME(ctx,NI_COMPOSITIONSTR,CPS_CANCEL,0);ImmReleaseContext(win,ctx);}
        ime_len=0;
    }else ime_enabled=active;
}
void kui_ime_position(float x,float y,float h){
    if(!valid()||!ime_enabled||!isfinite(x)||!isfinite(y)||!isfinite(h)||fabsf(x)>32768||fabsf(y)>32768||h<0||h>4096)return;
    HIMC ctx=ImmGetContext(win);
    if(!ctx)return;
    POINT pt={(LONG)(x*dpi/96.f),(LONG)((y+h)*dpi/96.f)};
    COMPOSITIONFORM cf={0};cf.dwStyle=CFS_POINT;cf.ptCurrentPos=pt;
    ImmSetCompositionWindow(ctx,&cf);
    CANDIDATEFORM cand={0};cand.dwIndex=0;cand.dwStyle=CFS_CANDIDATEPOS;cand.ptCurrentPos=pt;
    ImmSetCandidateWindow(ctx,&cand);
    ImmReleaseContext(win,ctx);
}
int32_t kui_clipboard_write(const uint8_t *text,size_t len){
    if(!valid()||!text||!len||len>4096||memchr(text,0,len))return 0;
    WCHAR buffer[4097];int count=utf8_to_utf16(text,len,buffer);if(count<0)return 0;buffer[count]=0;
    HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE,((size_t)count+1)*sizeof(WCHAR));if(!mem)return 0;
    WCHAR* dst=GlobalLock(mem);if(!dst){GlobalFree(mem);return 0;}
    memcpy(dst,buffer,((size_t)count+1)*sizeof(WCHAR));GlobalUnlock(mem);
    if(!OpenClipboard(win)){GlobalFree(mem);return 0;}
    int ok=0;
    if(EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,mem)){ok=1;mem=NULL;}
    CloseClipboard();if(mem)GlobalFree(mem);return ok;
}
int32_t kui_clipboard_read(uint8_t *out,size_t cap){
    if(!valid()||!out||!cap||cap>4096||!OpenClipboard(win))return -1;
    int result=-1;
    HANDLE mem=GetClipboardData(CF_UNICODETEXT);
    if(mem){
        SIZE_T bytes=GlobalSize(mem);
        const WCHAR *s=GlobalLock(mem);
        if(s){
            size_t limit=bytes/sizeof(WCHAR);
            if(limit>4097)limit=4097;
            size_t n=0;while(n<limit&&s[n])n++;
            if(n<limit&&n<=4096){
                size_t k=utf16_to_utf8(s,n,out,cap);
                if(k!=SIZE_MAX)result=(int32_t)k;
            }
            GlobalUnlock(mem);
        }
    }
    CloseClipboard();return result;
}
typedef struct EditLayout {IDWriteTextLayout* layout; WCHAR wide[4096];int n;} EditLayout;
static int edit_layout(EditLayout *ed,const uint8_t *text,size_t len,float size){
    if(!valid()||!writer||!isfinite(size)||size<1||size>100||len>4096)return 0;
    ed->n=utf8_to_utf16(text,len,ed->wide);
    if(ed->n<0)return 0;
    IDWriteTextFormat *f=format(size,0);
    if(!f)return 0;
    return SUCCEEDED(IDWriteFactory_CreateTextLayout(writer,ed->wide,(UINT32)ed->n,f,100000.f,256.f,&ed->layout));
}
static UINT32 prefix_units(const uint8_t *text,size_t len,size_t pos){
    if(pos>len)pos=len;
    if(!pos)return 0;
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)text,(int)pos,NULL,0);
    return n>0?(UINT32)n:0;
}
static float caret_layout(EditLayout *ed,UINT32 pos,float *py,float *height){
    FLOAT x=0,y=0;DWRITE_HIT_TEST_METRICS hm={0};
    if(pos>(UINT32)ed->n)pos=(UINT32)ed->n;
    if(SUCCEEDED(IDWriteTextLayout_HitTestTextPosition(ed->layout,pos,FALSE,&x,&y,&hm))){
        if(py)*py=y;
        if(height)*height=hm.height;
        return x;
    }
    DWRITE_TEXT_METRICS tm={0};
    if(SUCCEEDED(IDWriteTextLayout_GetMetrics(ed->layout,&tm))){
        if(height)*height=tm.height;
        if(pos==(UINT32)ed->n)return tm.widthIncludingTrailingWhitespace;
    }
    return 0;
}
float kui_edit_caret(const uint8_t *text,size_t len,size_t pos,float size){
    EditLayout ed={0};if(!edit_layout(&ed,text,len,size))return 0;
    float x=caret_layout(&ed,prefix_units(text,len,pos),NULL,NULL);
    IDWriteTextLayout_Release(ed.layout);return x;
}
size_t kui_edit_hit(const uint8_t *text,size_t len,float size,float x){
    EditLayout ed={0};if(!isfinite(x)||!edit_layout(&ed,text,len,size))return 0;
    WINBOOL trailing=FALSE,inside=FALSE;DWRITE_HIT_TEST_METRICS hm={0};UINT32 p=0;
    if(SUCCEEDED(IDWriteTextLayout_HitTestPoint(ed.layout,x,size/2,&trailing,&inside,&hm)))p=hm.textPosition+(trailing?hm.length:0);
    if(p>(UINT32)ed.n)p=(UINT32)ed.n;
    int b=p>0?WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,ed.wide,(int)p,NULL,0,NULL,NULL):0;
    IDWriteTextLayout_Release(ed.layout);
    return b>0?(size_t)b:0;
}
void kui_edit_render(const uint8_t *text,size_t len,size_t left,size_t right,size_t caret,float x,float y,float w,float h,float scroll,float size,uint32_t fg,uint32_t sel,uint32_t cursor,int32_t focused){
    if(!valid()||!drawing||!geometry(x,y,w,h)||!isfinite(scroll)||scroll<0)return;
    EditLayout ed={0};if(!edit_layout(&ed,text,len,size))return;
    D2D1_RECT_F cliprect=rect(x,y,w,h);
    ID2D1HwndRenderTarget_PushAxisAlignedClip(target,&cliprect,D2D1_ANTIALIAS_MODE_ALIASED);
    D2D1_POINT_2F origin={x-scroll,y};
    UINT32 a=prefix_units(text,len,left),b=prefix_units(text,len,right);
    if(b>a){
        UINT32 needed=0;
        IDWriteTextLayout_HitTestTextRange(ed.layout,a,b-a,origin.x,origin.y,NULL,0,&needed);
        if(needed&&needed<=4096){
            DWRITE_HIT_TEST_METRICS *m=HeapAlloc(GetProcessHeap(),0,(size_t)needed*sizeof *m);
            if(m){
                UINT32 used=0;
                if(SUCCEEDED(IDWriteTextLayout_HitTestTextRange(ed.layout,a,b-a,origin.x,origin.y,m,needed,&used))){
                    tint(sel);
                    for(UINT32 i=0;i<used&&i<needed;i++){D2D1_RECT_F r=rect(m[i].left,m[i].top,m[i].width,m[i].height);ID2D1HwndRenderTarget_FillRectangle(target,&r,(ID2D1Brush*)brush);}
                }
                HeapFree(GetProcessHeap(),0,m);
            }
        }
    }
    tint(fg);
    ID2D1HwndRenderTarget_DrawTextLayout(target,origin,ed.layout,(ID2D1Brush*)brush,D2D1_DRAW_TEXT_OPTIONS_NONE);
    if(focused){
        float cy=0,ch=size*1.3f;
        float cx=caret_layout(&ed,prefix_units(text,len,caret),&cy,&ch);
        if(ch<=0)ch=size*1.3f;
        D2D1_RECT_F r=rect(origin.x+cx,origin.y+cy,1.5f,ch);
        tint(cursor);ID2D1HwndRenderTarget_FillRectangle(target,&r,(ID2D1Brush*)brush);
    }
    ID2D1HwndRenderTarget_PopAxisAlignedClip(target);
    IDWriteTextLayout_Release(ed.layout);
}

// Image resources are window-owner-thread confined. CPU pixels are retained so
// Direct2D bitmaps can be rebuilt after a device/target loss.
uint32_t kui_image_rgba(uint32_t w,uint32_t h,const uint8_t *src,size_t len){
    size_t bytes=0;int slot=image_slot(w,h,&bytes);
    if(slot<0||!src||len!=bytes||next_image_id==UINT32_MAX)return 0;
    uint8_t *pixels=HeapAlloc(GetProcessHeap(),0,bytes);
    if(!pixels)return 0;
    for(size_t i=0;i<bytes;i+=4){
        unsigned a=src[i+3];
        pixels[i]=(uint8_t)(((unsigned)src[i+2]*a+127)/255);
        pixels[i+1]=(uint8_t)(((unsigned)src[i+1]*a+127)/255);
        pixels[i+2]=(uint8_t)(((unsigned)src[i]*a+127)/255);
        pixels[i+3]=(uint8_t)a;
    }
    return image_install(slot,w,h,pixels,bytes);
}
uint32_t kui_image_decode(const uint8_t *src,size_t len){
    if(!valid()||!src||len==0||len>16u*1024u*1024u||next_image_id==UINT32_MAX)return 0;
    HRESULT co=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
    if(FAILED(co)&&co!=RPC_E_CHANGED_MODE)return 0;
    IWICImagingFactory *wic=NULL;IWICStream *stream=NULL;IWICBitmapDecoder *dec=NULL;
    IWICBitmapFrameDecode *frame=NULL;IWICFormatConverter *cv=NULL;
    uint8_t *encoded=NULL,*pixels=NULL;
    UINT w=0,h=0;size_t bytes=0;int slot=-1;uint32_t result=0;
    encoded=HeapAlloc(GetProcessHeap(),0,len);
    if(!encoded)goto done;
    memcpy(encoded,src,len);
    if(FAILED(CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,&IID_IWICImagingFactory,(void**)&wic)))goto done;
    if(FAILED(IWICImagingFactory_CreateStream(wic,&stream)))goto done;
    if(FAILED(IWICStream_InitializeFromMemory(stream,encoded,(DWORD)len)))goto done;
    if(FAILED(IWICImagingFactory_CreateDecoderFromStream(wic,(IStream*)stream,NULL,WICDecodeMetadataCacheOnDemand,&dec)))goto done;
    if(FAILED(IWICBitmapDecoder_GetFrame(dec,0,&frame)))goto done;
    if(FAILED(IWICBitmapFrameDecode_GetSize(frame,&w,&h)))goto done;
    slot=image_slot(w,h,&bytes);
    if(slot<0)goto done;
    if(FAILED(IWICImagingFactory_CreateFormatConverter(wic,&cv)))goto done;
    if(FAILED(IWICFormatConverter_Initialize(cv,(IWICBitmapSource*)frame,&GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,NULL,0,WICBitmapPaletteTypeCustom)))goto done;
    pixels=HeapAlloc(GetProcessHeap(),0,bytes);
    if(!pixels)goto done;
    if(FAILED(IWICFormatConverter_CopyPixels(cv,NULL,w*4,(UINT)bytes,pixels)))goto done;
    result=image_install(slot,w,h,pixels,bytes);if(result)pixels=NULL;
done:
    if(pixels)HeapFree(GetProcessHeap(),0,pixels);
    if(cv)IWICFormatConverter_Release(cv);
    if(frame)IWICBitmapFrameDecode_Release(frame);
    if(dec)IWICBitmapDecoder_Release(dec);
    if(stream)IWICStream_Release(stream);
    if(wic)IWICImagingFactory_Release(wic);
    if(encoded)HeapFree(GetProcessHeap(),0,encoded);
    if(SUCCEEDED(co))CoUninitialize();
    return result;
}
void kui_image_release(uint32_t id){
    if(!valid())return;
    ImageSlot *s=image_find(id);
    if(!s)return;
    release_image(s);
}
uint32_t kui_image_width(uint32_t id){ImageSlot *s=valid()?image_find(id):NULL;return s?s->width:0;}
uint32_t kui_image_height(uint32_t id){ImageSlot *s=valid()?image_find(id):NULL;return s?s->height:0;}
size_t kui_image_bytes(void){return valid()?image_bytes:0;}
int32_t kui_image_draw(uint32_t id,float x,float y,float w,float h){
    if(!valid()||!drawing||!geometry(x,y,w,h))return 0;
    ImageSlot *s=image_find(id);if(!s)return 0;
    if(!s->bitmap){
        D2D1_SIZE_U size={s->width,s->height};
        D2D1_BITMAP_PROPERTIES p={{DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED},96.f,96.f};
        if(FAILED(ID2D1HwndRenderTarget_CreateBitmap(target,size,s->pixels,s->width*4,&p,&s->bitmap)))return 0;
    }
    D2D1_RECT_F dest=rect(x,y,w,h);
    ID2D1HwndRenderTarget_DrawBitmap(target,s->bitmap,&dest,1.f,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,NULL);
    return 1;
}
