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
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <imm.h>
// LLVM-MinGW C commdlg.h needs these COM forward declarations.
typedef struct IPrintDialogCallback IPrintDialogCallback;
typedef struct IPrintDialogServices IPrintDialogServices;
#include <commdlg.h>
#include <wchar.h>
#include <wincodec.h>
#include "../c.h"
#include "accessibility.h"
#include "text_style.h"
#include <uiautomation.h>

enum { DRAW=1, CLICK=2, KEY=3, SCROLL=4, RESIZE=5, TEXT_INPUT=6, IME_UPDATE=7, IME_COMMIT=8, POINTER_DOWN=9, POINTER_MOVE=10, POINTER_UP=11, POINTER_CANCEL=12, WINDOW_CLOSED=13, MENU=14, ACCESS_ACTION=15, ACCESS_FOCUS=16, ACCESS_TEXT=17, CLOSE_REQUEST=18, POINTER_HOVER=19, POINTER_LEAVE=20, POINTER_DOUBLE_CLICK=21, SCROLL_HORIZONTAL=22, KEY_UP=23, KEY_CANCEL=24, ACCESS_SELECT=25, ACCESS_SELECT_ADD=26, ACCESS_SELECT_REMOVE=27, ACCESS_MENU_INVOKE=28, ACCESS_MENU_EXPAND=29, ACCESS_MENU_COLLAPSE=30, ACCESS_MENU_FOCUS=31, ACCESS_RANGE=32 };
#define WINDOW_LIMIT 8
#define SPAN_BRUSH_LIMIT 8
#define KUI_FRAME_TIMER ((UINT_PTR)0x4B55)
typedef struct AccessibleState AccessibleState;
typedef struct WindowState {
    HWND hwnd;
    uint32_t id;
    ID2D1HwndRenderTarget *rt;
    ID2D1SolidColorBrush *pen;
    ID2D1SolidColorBrush *span_brush[SPAN_BRUSH_LIMIT];
    uint32_t span_rgb[SPAN_BRUSH_LIMIT];
    unsigned span_brush_next;
    ID2D1Bitmap *bitmaps[16];
    uint64_t bitmap_revision[16];
    int is_drawing, nframes, nclips, render_failed, ending, recreate_pending;
    size_t suppressed_clips;
    D2D1_MATRIX_3X2_F transforms[16];
    uint32_t transform_count;
    UINT32 pixel_width,pixel_height;
    ULONGLONG scheduled_due;
    int frame_tick_pending;
#ifdef KUI_TEST_FAULTS
    int inject_recreate;
#endif
    float scale;
    WCHAR surrogate;
    int ime_active;
    uint8_t composition[4096];
    size_t composition_len;
    int capture_button, opened, close_deferred;
    int hover_enabled, hover_active, hover_x, hover_y;
    int horizontal_wheel_enabled;
    int key_lifecycle_enabled;
    int32_t cursor_shape;
    int double_click_enabled, last_click_button, double_candidate, click_tracking, click_dragged;
    int click_x, click_y, drag_dx, drag_dy;
    uint32_t close_pending;
    HMENU menu;
    AccessibleState *accessible;
} WindowState;
static WindowState windows[WINDOW_LIMIT], *current;
static uint32_t next_window_id,next_close_serial;
static unsigned live_windows;
static KuiResourceStats resource_counts;
static DWORD owner;
static int stopping;
static int hosted;
static const WCHAR host_property[]=L"KovaUI.RenderOnly.01";
static int com_init;
static ID2D1Factory *factory;
static IDWriteFactory *writer;
typedef struct FontCache {float size; int bold; IDWriteTextFormat* format;} FontCache;
static FontCache fonts[16];
static unsigned font_next;
// CPU-side DirectWrite layouts are immutable and target-independent.
// 64 sets, 4 ways; exact UTF-8 bytes and logical geometry/format key.
#define TEXT_SETS 64
#define TEXT_WAYS 4
#define TEXT_KEY_LIMIT 256
typedef struct LabelLayout {
    uint64_t hash, stamp;
    float w,h,size;
    size_t len;
    int bold, mode;
    uint8_t bytes[TEXT_KEY_LIMIT];
    IDWriteTextLayout *layout;
} LabelLayout;
static LabelLayout label_layouts[TEXT_SETS*TEXT_WAYS];
static KuiTextCacheStats label_stats;
static uint64_t label_clock;
static int label_cache_enabled=1;
static void clear_label_layouts(void){
    for(unsigned i=0;i<TEXT_SETS*TEXT_WAYS;i++){
        if(label_layouts[i].layout)IDWriteTextLayout_Release(label_layouts[i].layout);
        memset(&label_layouts[i],0,sizeof label_layouts[i]);
    }
    label_stats=(KuiTextCacheStats){0};label_clock=0;
}
#define EVENT_LIMIT 256
static KuiEvent events[EVENT_LIMIT];
static unsigned event_head,event_count;
static int event_overflow;
#define win (current->hwnd)
#define target (current->rt)
#define brush (current->pen)
#define drawing (current->is_drawing)
#define frames (current->nframes)
#define clips (current->nclips)
#define suppressed (current->suppressed_clips)
#define failed (current->render_failed)
#define dpi (current->scale)
#define high_surrogate (current->surrogate)
#define ime_enabled (current->ime_active)
#define ime_buffer (current->composition)
#define ime_len (current->composition_len)
#define pointer_button (current->capture_button)
static WindowState *find_window(uint32_t id) {
    if(!id)return NULL;
    for(unsigned i=0;i<WINDOW_LIMIT;i++)if(windows[i].id==id&&windows[i].hwnd)return &windows[i];
    return NULL;
}
// Hover is transient input, never allowed to exhaust the bounded queue or reorder
// activation/drag events. The latest position in an adjacent hover burst wins.
static void remove_queued(unsigned offset){
    for(unsigned i=offset;i+1<event_count;i++)events[(event_head+i)%EVENT_LIMIT]=events[(event_head+i+1)%EVENT_LIMIT];
    event_count--;
}
static void discard_queued_hover(uint32_t id){
    unsigned kept=0;
    for(unsigned i=0;i<event_count;i++){
        KuiEvent e=events[(event_head+i)%EVENT_LIMIT];
        if(e.kind!=POINTER_HOVER||e.window!=id)events[(event_head+kept++)%EVENT_LIMIT]=e;
    }
    event_count=kept;
}
static void queue_event(KuiEvent e) {
    if(stopping)return;
    if(e.kind==DRAW)for(unsigned i=0;i<event_count;i++){
        unsigned j=(event_head+i)%EVENT_LIMIT;
        if(events[j].kind==DRAW&&events[j].window==e.window){events[j]=e;return;}
    }
    if(e.kind==POINTER_HOVER&&event_count){
        unsigned tail=(event_head+event_count-1)%EVENT_LIMIT;
        if(events[tail].kind==POINTER_HOVER&&events[tail].window==e.window){events[tail]=e;return;}
    }
    if(e.kind==POINTER_LEAVE){
        // stop_hover revoked any pending position for this window. An existing
        // queued leave is sufficient to clear the consumer's transient state.
        for(unsigned i=0;i<event_count;i++)if(events[(event_head+i)%EVENT_LIMIT].kind==POINTER_LEAVE&&events[(event_head+i)%EVENT_LIMIT].window==e.window)return;
    }
    if(event_count==EVENT_LIMIT){
        if(e.kind==POINTER_HOVER)return;
        // Prefer input/lifecycle events over unsent, optional hover samples.
        for(unsigned i=0;i<event_count;i++)if(events[(event_head+i)%EVENT_LIMIT].kind==POINTER_HOVER){remove_queued(i);break;}
        if(event_count==EVENT_LIMIT&&e.kind==POINTER_LEAVE)return;
        if(event_count==EVENT_LIMIT){
            for(unsigned i=0;i<event_count;i++)if(events[(event_head+i)%EVENT_LIMIT].kind==POINTER_LEAVE){remove_queued(i);break;}
            if(event_count==EVENT_LIMIT){event_overflow=1;return;}
        }
    }
    events[(event_head+event_count)%EVENT_LIMIT]=e;event_count++;
}
static void ime_read(HWND h,DWORD flag,int event);

static int host_identity(void);
static int valid(void){return current&&win&&owner==GetCurrentThreadId()&&(!hosted||drawing||host_identity());}
static int native_input(void){return !hosted&&valid();}
static int visible_drawing(void){return valid()&&drawing&&!suppressed;}
static void cancel_scheduled_for(WindowState *w){
    if(w->scheduled_due&&w->hwnd)KillTimer(w->hwnd,KUI_FRAME_TIMER);
    w->scheduled_due=0;
}
#define IMAGE_SLOTS 16
#define IMAGE_BUDGET (64u*1024u*1024u)
typedef struct ImageSlot {uint32_t id,width,height;size_t bytes;uint8_t *pixels;uint64_t revision;} ImageSlot;
static ImageSlot images[IMAGE_SLOTS];
static size_t image_bytes;
static uint32_t next_image_id;
static KuiImageUploadStats image_upload_stats;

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
    images[i]=(ImageSlot){++next_image_id,w,h,n,p,1};image_bytes+=n;return images[i].id;
}
static void release_image(ImageSlot *s){
    for(unsigned i=0;i<WINDOW_LIMIT;i++){ID2D1Bitmap **bm=&windows[i].bitmaps[s-images];if(*bm){ID2D1Bitmap_Release(*bm);*bm=NULL;}windows[i].bitmap_revision[s-images]=0;}
    if(s->pixels)HeapFree(GetProcessHeap(),0,s->pixels);
    image_bytes-=s->bytes;*s=(ImageSlot){0};
}
static void release_image_bitmaps_for(WindowState *w){for(int i=0;i<IMAGE_SLOTS;i++){if(w->bitmaps[i]){ID2D1Bitmap_Release(w->bitmaps[i]);w->bitmaps[i]=NULL;}w->bitmap_revision[i]=0;}}
static void release_images(void){for(int i=0;i<IMAGE_SLOTS;i++)if(images[i].id)release_image(&images[i]);}

static void release_span_layouts(void);
static size_t span_layout_count(void);
static void release_span_brushes_for(WindowState *w){
    for(unsigned i=0;i<SPAN_BRUSH_LIMIT;i++)if(w->span_brush[i]){ID2D1SolidColorBrush_Release(w->span_brush[i]);w->span_brush[i]=NULL;}
    w->span_brush_next=0;
}
static void release_target_for(WindowState *w){
    release_image_bitmaps_for(w);release_span_brushes_for(w);
    if(w->pen){ID2D1SolidColorBrush_Release(w->pen);w->pen=NULL;}
    if(w->rt){ID2D1HwndRenderTarget_Release(w->rt);w->rt=NULL;}
    w->pixel_width=w->pixel_height=0;w->recreate_pending=0;
}
static void release_target(void){release_target_for(current);}
static void release_fonts(void){
    for(unsigned i=0;i<16;i++)if(fonts[i].format){IDWriteTextFormat_Release(fonts[i].format);fonts[i].format=NULL;}
    font_next=0;
}
static void release_all(void){
    clear_label_layouts();release_span_layouts();release_images();release_fonts();
    if(writer){IDWriteFactory_Release(writer);writer=NULL;}
    if(factory){ID2D1Factory_Release(factory);factory=NULL;}
    if(com_init){CoUninitialize();com_init=0;}
}
static int no_active_draw(void){
    if(!owner||owner!=GetCurrentThreadId())return 0;
    for(unsigned i=0;i<WINDOW_LIMIT;i++)if(windows[i].is_drawing||windows[i].ending)return 0;
    return 1;
}
KuiResourceStats kui_resource_stats(void){
    if(!owner||owner!=GetCurrentThreadId())return (KuiResourceStats){0};
    KuiResourceStats r=resource_counts;
    r.windows=live_windows;r.layouts=label_stats.entries+span_layout_count();r.image_cpu_bytes=image_bytes;
    for(unsigned i=0;i<16;i++)if(fonts[i].format)r.fonts++;
    for(unsigned i=0;i<IMAGE_SLOTS;i++)if(images[i].id)r.images++;
    for(unsigned j=0;j<WINDOW_LIMIT;j++)if(windows[j].hwnd){
        if(windows[j].rt)r.targets++;
        for(unsigned i=0;i<IMAGE_SLOTS;i++)if(windows[j].bitmaps[i]){r.bitmaps++;r.image_gpu_bytes+=images[i].bytes;}
    }
    return r;
}
int32_t kui_trim_resources(void){
    if(!no_active_draw())return 0;
    for(unsigned i=0;i<WINDOW_LIMIT;i++){release_image_bitmaps_for(&windows[i]);release_span_brushes_for(&windows[i]);}
    clear_label_layouts();release_fonts();resource_counts.trim_calls++;
    return 1;
}
int32_t kui_reset_window_graphics(uint32_t id){
    if(!no_active_draw())return 0;
    WindowState *w=find_window(id);if(!w||w->render_failed)return 0;
    release_target_for(w);resource_counts.explicit_resets++;
    if(!hosted&&IsWindowVisible(w->hwnd)&&!IsIconic(w->hwnd))InvalidateRect(w->hwnd,NULL,FALSE);
    return 1;
}
static D2D1_COLOR_F color(uint32_t rgb){
    return (D2D1_COLOR_F){((rgb>>16)&255)/255.f,((rgb>>8)&255)/255.f,(rgb&255)/255.f,1.f};
}
// Sample the owning message thread at dispatch, not process-global asynchronous keys.
// Shift/Ctrl retain their public bits; Alt uses previously unused bit 2.
static uint32_t modifier_bits(void){
    return ((GetKeyState(VK_SHIFT)<0)?1u:0u)|
           ((GetKeyState(VK_CONTROL)<0)?2u:0u)|
           ((GetKeyState(VK_MENU)<0)?4u:0u);
}
static void signal_event_for(WindowState *w,int kind,float x,float y,int value){
    RECT r={0};GetClientRect(w->hwnd,&r);
    queue_event((KuiEvent){kind,x,y,(r.right-r.left)*96.f/w->scale,(r.bottom-r.top)*96.f/w->scale,value,modifier_bits(),w->id});
}
static void signal_event(int kind,float x,float y,int value){signal_event_for(current,kind,x,y,value);}
static void signal_key_down(WPARAM key,LPARAM flags){
    RECT r={0};GetClientRect(win,&r);
    uint32_t mods=modifier_bits();
    if(current->key_lifecycle_enabled&&(((uintptr_t)flags>>30)&1u))mods|=8u;
    queue_event((KuiEvent){KEY,0,0,(r.right-r.left)*96.f/dpi,(r.bottom-r.top)*96.f/dpi,(int)key,mods,current->id});
}
static void cancel_keys(void){if(current->key_lifecycle_enabled)signal_event(KEY_CANCEL,0,0,0);}
// Cancel OS tracking and revoke queued transient samples on hide, focus loss,
// opting out or starting capture. Leave carries the last accepted client point.
static void stop_hover(WindowState *w,int notify){
    if(!w->hover_active)return;
    w->hover_active=0;
    TRACKMOUSEEVENT track={sizeof track,TME_LEAVE|TME_CANCEL,w->hwnd,0};TrackMouseEvent(&track);
    discard_queued_hover(w->id);
    if(notify)signal_event_for(w,POINTER_LEAVE,w->hover_x*96.f/w->scale,w->hover_y*96.f/w->scale,0);
}
static void hover_at(WindowState *w,int x,int y){
    if(!w->hover_enabled)return;
    RECT r={0};
    if(!IsWindowVisible(w->hwnd)||IsIconic(w->hwnd)||!GetClientRect(w->hwnd,&r)||x<r.left||y<r.top||x>=r.right||y>=r.bottom){stop_hover(w,1);return;}
    if(w->hover_active){if(x==w->hover_x&&y==w->hover_y)return;}
    else{
        TRACKMOUSEEVENT track={sizeof track,TME_LEAVE,w->hwnd,0};
        if(!TrackMouseEvent(&track))return;
        w->hover_active=1;
    }
    w->hover_x=x;w->hover_y=y;signal_event_for(w,POINTER_HOVER,x*96.f/w->scale,y*96.f/w->scale,0);
}
// Windows class style recognizes timing and the OS double-click rectangle.
// Separately validate both completed press gestures so a drag/cancel is never
// promoted to a double-click, even if Win32 supplied a DBLCLK on the second down.
static void reset_click_tracking(WindowState *w){
    w->last_click_button=0;w->double_candidate=0;w->click_tracking=0;w->click_dragged=0;
}
static int client_point(WindowState *w,int x,int y){
    RECT r={0};return IsWindowVisible(w->hwnd)&&!IsIconic(w->hwnd)&&GetClientRect(w->hwnd,&r)&&x>=r.left&&y>=r.top&&x<r.right&&y<r.bottom;
}
static void begin_click_tracking(WindowState *w,int button,int native_double,int x,int y){
    int previous=w->last_click_button;reset_click_tracking(w);
    if(!w->double_click_enabled||!client_point(w,x,y))return;
    w->click_tracking=1;w->double_candidate=native_double&&previous==button;
    w->click_x=x;w->click_y=y;
    w->drag_dx=GetSystemMetricsForDpi(SM_CXDRAG,(UINT)w->scale);if(w->drag_dx<1)w->drag_dx=1;
    w->drag_dy=GetSystemMetricsForDpi(SM_CYDRAG,(UINT)w->scale);if(w->drag_dy<1)w->drag_dy=1;
}
static void move_click_tracking(WindowState *w,int x,int y){
    if(w->click_tracking&&!w->click_dragged&&(abs(x-w->click_x)>w->drag_dx||abs(y-w->click_y)>w->drag_dy||!client_point(w,x,y)))w->click_dragged=1;
}
static void cancel_pointer_capture(HWND h){
    reset_click_tracking(current);
    if(pointer_button){pointer_button=0;if(GetCapture()==h)ReleaseCapture();signal_event(POINTER_CANCEL,0,0,0);}
}

static HCURSOR kui_cursor_handle(int32_t shape){
    LPCWSTR name=IDC_ARROW;
    switch(shape){
    case 0:break;
    case 1:name=IDC_IBEAM;break;
    case 2:name=IDC_CROSS;break;
    case 3:name=IDC_HAND;break;
    case 4:name=IDC_SIZEALL;break;
    case 5:name=IDC_SIZEWE;break;
    case 6:name=IDC_SIZENS;break;
    case 7:name=IDC_SIZENWSE;break;
    case 8:name=IDC_SIZENESW;break;
    case 9:name=IDC_NO;break;
    default:return NULL;
    }
    return LoadCursorW(NULL,name);
}
static LRESULT proc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_ERASEBKGND: return 1;
    case WM_SETCURSOR:
        if(LOWORD(lp)==HTCLIENT&&current->cursor_shape!=0){
            HCURSOR cursor=kui_cursor_handle(current->cursor_shape);
            if(cursor){SetCursor(cursor);return TRUE;}
        }
        break;
    case WM_TIMER:
        if(wp==KUI_FRAME_TIMER){
            if(current->scheduled_due&&GetTickCount64()>=current->scheduled_due){
                cancel_scheduled_for(current);
                if(IsWindowVisible(h)&&!IsIconic(h)){current->frame_tick_pending=1;InvalidateRect(h,NULL,FALSE);}
            }
            return 0;
        }
        break;
    case WM_GETOBJECT: if(lp==UiaRootObjectId&&current->accessible)return access_getobject(current->accessible,wp,lp);break;
    case KUI_ACCESS_INVOKE: case KUI_ACCESS_FOCUS:
        if((uint32_t)lp==current->id&&access_enabled(current->accessible,(uint32_t)wp,msg==KUI_ACCESS_INVOKE)){
            if(msg==KUI_ACCESS_FOCUS)SetFocus(h);
            signal_event(msg==KUI_ACCESS_FOCUS?ACCESS_FOCUS:ACCESS_ACTION,0,0,(int)wp);
        }return 0;
    case KUI_ACCESS_SELECT: case KUI_ACCESS_SELECT_ADD: case KUI_ACCESS_SELECT_REMOVE: {
        int mode=msg==KUI_ACCESS_SELECT_ADD?1:msg==KUI_ACCESS_SELECT_REMOVE?2:0;
        if((uint32_t)lp==current->id&&access_select_enabled(current->accessible,(uint32_t)wp,mode))signal_event(mode==1?ACCESS_SELECT_ADD:mode==2?ACCESS_SELECT_REMOVE:ACCESS_SELECT,0,0,(int)wp);
        return 0;
    }
    case KUI_ACCESS_MENU_REQUEST: {
        if((uint32_t)lp==current->id){MenuRequest m=access_menu_take(current->accessible,(uint32_t)wp);if(m.id){
            if(m.kind==4)SetFocus(h);
            RECT r={0};GetClientRect(h,&r);int kind=m.kind==1?ACCESS_MENU_INVOKE:m.kind==2?ACCESS_MENU_EXPAND:m.kind==3?ACCESS_MENU_COLLAPSE:ACCESS_MENU_FOCUS;
            queue_event((KuiEvent){kind,0,0,r.right*96.f/dpi,r.bottom*96.f/dpi,(int32_t)m.id,m.session,current->id});
        }}return 0;
    }
    case KUI_ACCESS_RANGE: {
        uint32_t serial=(uint32_t)wp;
        if((uint32_t)lp==current->id){uint32_t id=access_range_id(current->accessible,serial);
            if(id){RECT r={0};GetClientRect(h,&r);queue_event((KuiEvent){ACCESS_RANGE,0,0,r.right*96.f/dpi,r.bottom*96.f/dpi,(int32_t)id,serial,current->id});}
        }return 0;
    }
    case KUI_ACCESS_TEXT: {
        uint32_t serial=(uint32_t)wp;
        if((uint32_t)lp==current->id){
            uint32_t id=access_action_id(current->accessible,serial);
            if(id){RECT r={0};GetClientRect(h,&r);queue_event((KuiEvent){ACCESS_TEXT,0,0,r.right*96.f/dpi,r.bottom*96.f/dpi,(int32_t)id,serial,current->id});}
        }return 0;
    }
    case WM_PAINT: {PAINTSTRUCT ps;BeginPaint(h,&ps);EndPaint(h,&ps); if(IsWindowVisible(h)&&!IsIconic(h))signal_event(DRAW,0,0,0);return 0;}
    case WM_SIZE:
        if(wp==SIZE_MINIMIZED){
            cancel_scheduled_for(current);current->frame_tick_pending=0;stop_hover(current,1);cancel_pointer_capture(h);
            if(target){if(drawing||current->ending)current->recreate_pending=1;
                else{release_target();resource_counts.minimized_releases++;}}
            return 0;
        }
        if(target){
            RECT r={0};GetClientRect(h,&r);
            D2D1_SIZE_U size={(UINT32)(r.right-r.left),(UINT32)(r.bottom-r.top)};
            if(size.width&&size.height){
                if(size.width==current->pixel_width&&size.height==current->pixel_height)resource_counts.resize_skips++;
                else if(drawing||current->ending)current->recreate_pending=1;
                else{
                    resource_counts.resize_calls++;
                    if(FAILED(ID2D1HwndRenderTarget_Resize(target,&size))){resource_counts.resize_failures++;release_target();}
                    else{current->pixel_width=size.width;current->pixel_height=size.height;}
                }
            }
        }
        InvalidateRect(h,NULL,FALSE);return 0;
    case WM_DPICHANGED: stop_hover(current,1);reset_click_tracking(current);dpi=(float)HIWORD(wp);if(dpi<=0)dpi=96;
        if(target){if(drawing||current->ending)current->recreate_pending=1;else ID2D1HwndRenderTarget_SetDpi(target,dpi,dpi);}
        {RECT *r=(RECT*)lp;SetWindowPos(h,NULL,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);}return 0;
    case WM_SHOWWINDOW: if(!wp){cancel_scheduled_for(current);current->frame_tick_pending=0;stop_hover(current,1);cancel_pointer_capture(h);cancel_keys();}break;
    case WM_KILLFOCUS: high_surrogate=0;stop_hover(current,1);cancel_pointer_capture(h);cancel_keys();return DefWindowProcW(h,msg,wp,lp);
    case WM_LBUTTONDOWN: case WM_MBUTTONDOWN: case WM_RBUTTONDOWN:
    case WM_LBUTTONDBLCLK: case WM_MBUTTONDBLCLK: case WM_RBUTTONDBLCLK: {
        if(pointer_button)return 0;
        stop_hover(current,1);
        pointer_button=(msg==WM_LBUTTONDOWN||msg==WM_LBUTTONDBLCLK)?1:(msg==WM_MBUTTONDOWN||msg==WM_MBUTTONDBLCLK)?2:3;
        if(current->double_click_enabled){
            int native_double=msg==WM_LBUTTONDBLCLK||msg==WM_MBUTTONDBLCLK||msg==WM_RBUTTONDBLCLK;
            begin_click_tracking(current,pointer_button,native_double,GET_X_LPARAM(lp),GET_Y_LPARAM(lp));
        }
        SetCapture(h);
        signal_event(POINTER_DOWN,GET_X_LPARAM(lp)*96.f/dpi,GET_Y_LPARAM(lp)*96.f/dpi,pointer_button);
        return 0;
    }
    case WM_MOUSEMOVE:
        if(pointer_button){
            if(current->double_click_enabled)move_click_tracking(current,GET_X_LPARAM(lp),GET_Y_LPARAM(lp));
            signal_event(POINTER_MOVE,GET_X_LPARAM(lp)*96.f/dpi,GET_Y_LPARAM(lp)*96.f/dpi,pointer_button);return 0;
        }
        if(current->hover_enabled){
            if(wp&(MK_LBUTTON|MK_MBUTTON|MK_RBUTTON|MK_XBUTTON1|MK_XBUTTON2))stop_hover(current,1);
            else hover_at(current,GET_X_LPARAM(lp),GET_Y_LPARAM(lp));
            return 0;
        }
        break;
    case WM_MOUSELEAVE:
        if(current->hover_enabled){stop_hover(current,1);return 0;}
        break;
    case WM_LBUTTONUP: case WM_MBUTTONUP: case WM_RBUTTONUP: {
        int button=msg==WM_LBUTTONUP?1:msg==WM_MBUTTONUP?2:3;
        if(pointer_button&&button!=pointer_button)return 0;
        int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp),eligible=0,was_double=0;
        if(current->double_click_enabled){
            move_click_tracking(current,x,y);
            eligible=pointer_button==button&&current->click_tracking&&!current->click_dragged&&client_point(current,x,y);
            was_double=eligible&&current->double_candidate;
            reset_click_tracking(current);
        }
        pointer_button=0;if(GetCapture()==h)ReleaseCapture();
        if(current->double_click_enabled&&eligible&&!was_double)current->last_click_button=button;
        if(was_double)signal_event(POINTER_DOUBLE_CLICK,x*96.f/dpi,y*96.f/dpi,button);
        else signal_event(button==1?CLICK:POINTER_UP,x*96.f/dpi,y*96.f/dpi,button==1?0:button);
        if(current->hover_enabled&&!(wp&(MK_LBUTTON|MK_MBUTTON|MK_RBUTTON|MK_XBUTTON1|MK_XBUTTON2)))hover_at(current,GET_X_LPARAM(lp),GET_Y_LPARAM(lp));
        return 0;
    }
    case WM_CAPTURECHANGED: case WM_CANCELMODE:
        if(msg==WM_CANCELMODE)cancel_keys();
        stop_hover(current,1);reset_click_tracking(current);
        if(pointer_button){cancel_pointer_capture(h);return 0;}
        break;
    case WM_KEYDOWN: signal_key_down(wp,lp);return 0;
    case WM_KEYUP:
        if(current->key_lifecycle_enabled){signal_event(KEY_UP,0,0,(int)wp);return 0;}
        break;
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
    case WM_MOUSEHWHEEL:
        if(current->horizontal_wheel_enabled){POINT pt={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
            if(ScreenToClient(h,&pt))signal_event(SCROLL_HORIZONTAL,pt.x*96.f/dpi,pt.y*96.f/dpi,GET_WHEEL_DELTA_WPARAM(wp));return 0;}
        break;
    case WM_CLOSE:
        if(current->close_deferred){
            if(!current->close_pending&&next_close_serial<INT32_MAX){
                current->close_pending=++next_close_serial;
                signal_event(CLOSE_REQUEST,0,0,(int32_t)current->close_pending);
            }
            return 0;
        }
        DestroyWindow(h);return 0;
    case WM_COMMAND:
        if(lp==0&&HIWORD(wp)==0&&LOWORD(wp)!=0&&current->menu){
            for(int j=0;j<GetMenuItemCount(current->menu);j++){HMENU sub=GetSubMenu(current->menu,j);if(sub&&GetMenuState(sub,LOWORD(wp),MF_BYCOMMAND)!=(UINT)-1){signal_event(MENU,0,0,LOWORD(wp));return 0;}}
        }
        break;
    case WM_DESTROY:
        current->close_pending=0;
        stop_hover(current,0);reset_click_tracking(current);
        cancel_scheduled_for(current);
        pointer_button=0;
        if(drawing&&!current->ending){while(clips>0){ID2D1HwndRenderTarget_PopAxisAlignedClip(target);clips--;}ID2D1HwndRenderTarget_EndDraw(target,NULL,NULL);drawing=0;}
        if(current->accessible){AccessibleState *a=current->accessible;current->accessible=NULL;access_destroy(a);UiaReturnRawElementProvider(h,0,0,NULL);}
        release_target();
        if(current->menu){SetMenu(h,NULL);DestroyMenu(current->menu);current->menu=NULL;}
        if(current->opened)signal_event(live_windows==1?0:WINDOW_CLOSED,0,0,0);
        win=NULL;
        if(live_windows)live_windows--;
        return 0;
    default:break;
    }
    return DefWindowProcW(h,msg,wp,lp);
}
static LRESULT CALLBACK winproc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    WindowState *w=(WindowState*)GetWindowLongPtrW(h,GWLP_USERDATA);
    if(msg==WM_NCCREATE){
        w=(WindowState*)((CREATESTRUCTW*)lp)->lpCreateParams;
        if(!w)return FALSE;
        w->hwnd=h;live_windows++;
        SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)w);
    }
    if(!w)return DefWindowProcW(h,msg,wp,lp);
    WindowState *previous=current;current=w;
    LRESULT r=proc(h,msg,wp,lp);
    if(msg==WM_NCDESTROY){if(w->hwnd){w->hwnd=NULL;if(live_windows)live_windows--;}SetWindowLongPtrW(h,GWLP_USERDATA,0);}
    current=previous;
    return r;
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
    current->pixel_width=(UINT32)r.right;current->pixel_height=(UINT32)r.bottom;
    resource_counts.target_creations++;
    return 1;
}
static int start_session(int borrowed){
    owner=GetCurrentThreadId();font_next=0;label_cache_enabled=1;resource_counts=(KuiResourceStats){0};image_upload_stats=(KuiImageUploadStats){0};event_head=event_count=0;event_overflow=0;stopping=0;
    HRESULT co=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);com_init=SUCCEEDED(co);
    if(!borrowed)SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if(FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,&IID_ID2D1Factory,NULL,(void**)&factory)))goto fail;
    if(FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,&IID_IDWriteFactory,(IUnknown**)&writer)))goto fail;
    if(borrowed)return 1;
    WNDCLASSW wc={0};wc.style=CS_DBLCLKS;wc.lpfnWndProc=winproc;wc.hInstance=GetModuleHandleW(NULL);wc.hCursor=LoadCursorW(NULL,IDC_ARROW);wc.lpszClassName=L"KovaUI.Window.01";
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)goto fail;
    return 1;
fail: release_all();owner=0;return 0;
}
// Render-only integration into a host-owned HWND. No WndProc replacement,
// process DPI policy, event loop, timers, focus, menus, or destruction of HWND.
static int host_identity(void){
    return hosted&&current&&win&&GetPropW(win,host_property)==(HANDLE)(uintptr_t)current->id;
}
static int host_sync(void){
    if(!host_identity())return 0;
    RECT r={0};
    if(IsIconic(win)||!GetClientRect(win,&r)||r.right<=0||r.bottom<=0){
        release_target();return 0;
    }
    float scale=(float)GetDpiForWindow(win);if(scale<=0)scale=96;
    if(target&&dpi!=scale)release_target();
    dpi=scale;
    if(target&&((UINT32)r.right!=current->pixel_width||(UINT32)r.bottom!=current->pixel_height)){
        D2D1_SIZE_U size={(UINT32)r.right,(UINT32)r.bottom};
        resource_counts.resize_calls++;
        if(FAILED(ID2D1HwndRenderTarget_Resize(target,&size))){
            resource_counts.resize_failures++;release_target();
        }else{current->pixel_width=size.width;current->pixel_height=size.height;}
    }
    return ensure_target();
}
int32_t kui_host_attach(size_t handle){
    if(owner||!handle||next_window_id==UINT32_MAX)return 0;
    HWND h=(HWND)(uintptr_t)handle;DWORD pid=0;
    if(GetWindowThreadProcessId(h,&pid)!=GetCurrentThreadId()||pid!=GetCurrentProcessId()||
       (GetWindowLongPtrW(h,GWL_EXSTYLE)&WS_EX_LAYERED)||GetPropW(h,host_property))return 0;
    RECT r={0};if(!GetClientRect(h,&r)||r.right<=0||r.bottom<=0)return 0;
    if(!start_session(1))return 0;
    hosted=1;current=&windows[0];*current=(WindowState){0};
    current->id=++next_window_id;current->hwnd=h;current->scale=96;live_windows=1;
    if(!SetPropW(h,host_property,(HANDLE)(uintptr_t)current->id)||!host_sync()){
        kui_host_detach();return 0;
    }
    return 1;
}
int32_t kui_host_detach(void){
    if(!hosted||owner!=GetCurrentThreadId()||!current||drawing||current->ending)return 0;
    if(host_identity())RemovePropW(win,host_property);
    release_target();*current=(WindowState){0};current=NULL;live_windows=0;
    release_all();hosted=0;owner=0;event_head=event_count=0;
    return 1;
}

uint32_t kui_window_open(const char *title,int32_t w,int32_t h){
    if(hosted||(owner&&(owner!=GetCurrentThreadId()||!live_windows))||(current&&drawing)||!title||w<160||h<120||w>8192||h>8192||next_window_id==UINT32_MAX)return 0;
    WCHAR name[256];if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,title,-1,name,256))return 0;
    int first=!owner;if(first&&!start_session(0))return 0;
    WindowState *slot=NULL;
    for(unsigned i=0;i<WINDOW_LIMIT;i++)if(!windows[i].hwnd){slot=&windows[i];break;}
    if(!slot)return 0;
    WindowState *previous=current;
    *slot=(WindowState){0};slot->id=++next_window_id;slot->scale=96;
    current=slot;
    HWND hwin=CreateWindowExW(0,L"KovaUI.Window.01",name,WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,w,h,NULL,NULL,GetModuleHandleW(NULL),slot);
    if(!hwin)goto fail;
    dpi=(float)GetDpiForWindow(hwin);if(dpi<=0)dpi=96;
    if(!ensure_target())goto fail;
    slot->opened=1;ShowWindow(hwin,SW_SHOWNORMAL);InvalidateRect(hwin,NULL,FALSE);return slot->id;
fail:
    if(slot->hwnd)DestroyWindow(slot->hwnd);
    current=previous;
    if(first){release_all();owner=0;current=NULL;event_count=0;}
    return 0;
}
int32_t kui_open(const char *title,int32_t w,int32_t h){return !owner&&kui_window_open(title,w,h)!=0;}
uint32_t kui_window_current(void){return valid()?current->id:0;}
int32_t kui_window_select(uint32_t id){
    if(hosted||owner!=GetCurrentThreadId()||(current&&drawing))return 0;
    WindowState *w=find_window(id);if(!w)return 0;current=w;return 1;
}
int32_t kui_window_close(uint32_t id){
    if(hosted||owner!=GetCurrentThreadId()||(current&&drawing))return 0;
    WindowState *w=find_window(id);if(!w)return 0;return DestroyWindow(w->hwnd)!=0;
}
// WM_*DBLCLK still maps to the historical down/up path unless explicitly enabled.
int32_t kui_window_double_click(uint32_t id,int32_t enabled){
    if(hosted||!no_active_draw()||(enabled!=0&&enabled!=1))return 0;
    WindowState *w=find_window(id);if(!w)return 0;
    if(w->double_click_enabled!=enabled){reset_click_tracking(w);w->double_click_enabled=enabled;}
    return 1;
}
// Opt in to passive pointer movement; the producer owns invalidation decisions.
int32_t kui_window_pointer_hover(uint32_t id,int32_t enabled){
    if(hosted||!no_active_draw()||(enabled!=0&&enabled!=1))return 0;
    WindowState *w=find_window(id);if(!w)return 0;
    if(!enabled)stop_hover(w,1);
    w->hover_enabled=enabled;return 1;
}
// Per-window opt-in; preserve vertical SCROLL payload and revoke pending horizontal events on disable.
int32_t kui_window_horizontal_wheel(uint32_t id,int32_t enabled){
    if(hosted||!no_active_draw()||(enabled!=0&&enabled!=1))return 0;
    WindowState *w=find_window(id);if(!w)return 0;
    if(!enabled){unsigned kept=0;
        for(unsigned i=0;i<event_count;i++){
            KuiEvent e=events[(event_head+i)%EVENT_LIMIT];
            if(e.kind!=SCROLL_HORIZONTAL||e.window!=id)events[(event_head+kept++)%EVENT_LIMIT]=e;
        }
        event_count=kept;
    }
    w->horizontal_wheel_enabled=enabled;return 1;
}
// Optional key release and state cancellation, no async keyboard state or hook.
// Disable revokes pending extra events and strips the repeat-only flag from legacy KEY.
int32_t kui_window_key_lifecycle(uint32_t id,int32_t enabled){
    if(hosted||!no_active_draw()||(enabled!=0&&enabled!=1))return 0;
    WindowState *w=find_window(id);if(!w)return 0;
    if(!enabled){unsigned kept=0;
        for(unsigned i=0;i<event_count;i++){
            KuiEvent e=events[(event_head+i)%EVENT_LIMIT];
            if(e.window==id){
                if(e.kind==KEY_UP||e.kind==KEY_CANCEL)continue;
                if(e.kind==KEY)e.mods&=~8u;
            }
            events[(event_head+kept++)%EVENT_LIMIT]=e;
        }
        event_count=kept;
    }
    w->key_lifecycle_enabled=enabled;return 1;
}

// Update only an owned window's client cursor. Never move the pointer, set keyboard focus,
// capture input or impose a cursor on another window. The borrowed renderer stays unsupported.
int32_t kui_window_cursor_shape(uint32_t id,int32_t shape){
    if(hosted||!no_active_draw())return 0;
    WindowState *w=find_window(id);HCURSOR cursor=kui_cursor_handle(shape);
    if(!w||!cursor)return 0;
    if(w->cursor_shape==shape)return 1;
    w->cursor_shape=shape;
    POINT pt;POINT local;
    if(IsWindowVisible(w->hwnd)&&!IsIconic(w->hwnd)&&GetCursorPos(&pt)&&WindowFromPoint(pt)==w->hwnd){
        local=pt;
        if(ScreenToClient(w->hwnd,&local)&&client_point(w,local.x,local.y))SetCursor(cursor);
    }
    return 1;
}
// Opt-in close request: leave the owned HWND alive until the application decides.
// A process-monotonic serial prevents stale or cross-window confirmation.
int32_t kui_window_defer_close(uint32_t id,int32_t enabled){
    if(hosted||!no_active_draw()||(enabled!=0&&enabled!=1))return 0;
    WindowState *w=find_window(id);
    if(!w||w->close_pending)return 0;
    w->close_deferred=enabled;return 1;
}
int32_t kui_window_resolve_close(uint32_t id,uint32_t serial,int32_t accept){
    if(hosted||!no_active_draw()||!serial||(accept!=0&&accept!=1))return 0;
    WindowState *w=find_window(id);
    if(!w||w->close_pending!=serial)return 0;
    if(!accept){w->close_pending=0;return 1;}
    // WM_DESTROY clears the pending state. If destruction fails, leave
    // the request pending for an explicit retry or cancel.
    return DestroyWindow(w->hwnd)!=0;
}
void kui_close(void){
    if(owner!=GetCurrentThreadId())return;
    if(hosted){kui_host_detach();return;}
    stopping=1;
    for(unsigned i=0;i<WINDOW_LIMIT;i++)if(windows[i].hwnd)DestroyWindow(windows[i].hwnd);
    release_all();owner=0;current=NULL;event_head=event_count=0;
}
KuiEvent kui_next(void){
    if(hosted||owner!=GetCurrentThreadId()||event_overflow||(current&&(drawing||failed)))return (KuiEvent){0};
    MSG m;
    for(;;){
        while(event_count){
            KuiEvent e=events[event_head];event_head=(event_head+1)%EVENT_LIMIT;event_count--;
            if(e.kind==WINDOW_CLOSED||e.kind==0)return e;
            WindowState *w=find_window(e.window);if(!w||(e.kind==DRAW&&(IsIconic(w->hwnd)||!IsWindowVisible(w->hwnd))))continue;
            if(e.kind==CLOSE_REQUEST&&w->close_pending!=(uint32_t)e.value)continue;
            current=w;if(failed)return (KuiEvent){0};return e;
        }
        if(!live_windows)return (KuiEvent){0};
        int r=GetMessageW(&m,NULL,0,0);
        if(r<=0)return (KuiEvent){0};
        TranslateMessage(&m);DispatchMessageW(&m);
        if(event_overflow)return (KuiEvent){0};
    }
}
void kui_invalidate(void){if(native_input()){cancel_scheduled_for(current);current->frame_tick_pending=0;InvalidateRect(win,NULL,FALSE);}}
int32_t kui_schedule_frame(uint32_t delay_ms){
    if(!native_input()||drawing||current->ending||failed||delay_ms>60000||IsIconic(win)||!IsWindowVisible(win))return 0;
    cancel_scheduled_for(current);current->frame_tick_pending=0;
    if(!delay_ms){return InvalidateRect(win,NULL,FALSE)!=0;}
    // Win32 clamps SetTimer below USER_TIMER_MINIMUM; no global time-resolution change.
    if(delay_ms<USER_TIMER_MINIMUM)delay_ms=USER_TIMER_MINIMUM;
    ULONGLONG due=GetTickCount64()+delay_ms;
    if(!SetTimer(win,KUI_FRAME_TIMER,delay_ms,NULL))return 0;
    current->scheduled_due=due;return 1;
}
int32_t kui_cancel_scheduled_frame(void){
    if(!native_input()||drawing||current->ending)return 0;
    cancel_scheduled_for(current);current->frame_tick_pending=0;return 1;
}
int32_t kui_frame_scheduled(void){return native_input()&&current->scheduled_due!=0;}
int32_t kui_take_frame_tick(void){if(!native_input()||drawing)return 0;int fired=current->frame_tick_pending;current->frame_tick_pending=0;return fired;}
int32_t kui_pointer_captured(void){return native_input()&&pointer_button==1&&GetCapture()==win&&IsWindowVisible(win)&&!IsIconic(win);}
int32_t kui_cancel_pointer_capture(void){if(!native_input()||drawing)return 0;cancel_pointer_capture(win);return 1;}

int32_t kui_choose_file(int32_t save,const uint8_t *initial,size_t initial_len,const uint8_t *extension,size_t ext_len,uint8_t *out,size_t cap){
    if(!native_input()||drawing||current->ending||(save!=0&&save!=1)||!out||cap==0||cap>32768||!extension||!ext_len||ext_len>16||initial_len>32768)return -1;
    WCHAR ext[17]={0},filter[100]={0},pattern[20]=L"*.";
    for(size_t i=0;i<ext_len;i++){
        unsigned char ch=extension[i];if(!((ch>='a'&&ch<='z')||(ch>='A'&&ch<='Z')||(ch>='0'&&ch<='9')))return -1;
        ext[i]=(WCHAR)ch;
    }
    wcscat(pattern,ext);
    wcscpy(filter,L"Files (");wcscat(filter,pattern);wcscat(filter,L")");
    WCHAR *second=filter+wcslen(filter)+1;wcscpy(second,pattern);
    WCHAR *third=second+wcslen(second)+1;wcscpy(third,L"All files (*.*)");
    WCHAR *fourth=third+wcslen(third)+1;wcscpy(fourth,L"*.*");
    WCHAR *path=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,32768*sizeof(WCHAR));
    WCHAR *dir=NULL;int32_t result=-1;
    if(!path)return -1;
    if(initial_len){
        if(!initial||memchr(initial,0,initial_len))goto done;
        dir=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,(initial_len+1)*sizeof(WCHAR));if(!dir)goto done;
        int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)initial,(int)initial_len,dir,(int)initial_len);
        if(n<=0)goto done;
    }
    OPENFILENAMEW of={0};of.lStructSize=sizeof of;of.hwndOwner=win;of.lpstrFilter=filter;of.nFilterIndex=1;
    of.lpstrFile=path;of.nMaxFile=32768;of.lpstrInitialDir=dir;of.lpstrDefExt=ext;
    of.lpstrTitle=save?L"KovaUI - Save file":L"KovaUI - Open file";
    of.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_HIDEREADONLY|OFN_DONTADDTORECENT|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    BOOL ok=save?GetSaveFileNameW(&of):GetOpenFileNameW(&of);
    if(!ok){result=CommDlgExtendedError()? -1:0;goto done;}
    size_t len=wcslen(path);if(!len||len>=32768)goto done;
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,path,(int)len,NULL,0,NULL,NULL);
    if(n<=0||(size_t)n>cap)goto done;
    if(WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,path,(int)len,(char*)out,n,NULL,NULL)==n)result=n;
done:
    if(dir)HeapFree(GetProcessHeap(),0,dir);
    HeapFree(GetProcessHeap(),0,path);return result;
}

int32_t kui_title(const char* title){WCHAR text[512];if(!native_input()||!title||!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,title,-1,text,512))return 0;return SetWindowTextW(win,text)!=0;}
int32_t kui_menu_add(const char *group,const char *name,uint32_t command){
    if(!native_input()||drawing||!group||!name||!command||command>65535)return 0;
    WCHAR g[128],n[128];
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,group,-1,g,128)||!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name,-1,n,128)||!g[0]||!n[0])return 0;
    HMENU bar=current->menu;int fresh=!bar;
    if(fresh){bar=CreateMenu();if(!bar)return 0;}
    for(int j=0;j<GetMenuItemCount(bar);j++){HMENU sub=GetSubMenu(bar,j);if(sub&&GetMenuState(sub,command,MF_BYCOMMAND)!=(UINT)-1){if(fresh)DestroyMenu(bar);return 0;}}
    HMENU popup=NULL;
    for(int i=0;i<GetMenuItemCount(bar);i++){WCHAR label[128];GetMenuStringW(bar,i,label,128,MF_BYPOSITION);if(!wcscmp(g,label)){popup=GetSubMenu(bar,i);break;}}
    if(!popup){
        popup=CreatePopupMenu();
        if(!popup||!AppendMenuW(bar,MF_POPUP,(UINT_PTR)popup,g)){if(popup)DestroyMenu(popup);if(fresh)DestroyMenu(bar);return 0;}
    }
    if(!AppendMenuW(popup,MF_STRING,command,n)){if(fresh)DestroyMenu(bar);return 0;}
    if(fresh){if(!SetMenu(win,bar)){DestroyMenu(bar);return 0;}current->menu=bar;}
    DrawMenuBar(win);InvalidateRect(win,NULL,FALSE);return 1;
}
void kui_access_begin(uint32_t focused){
    if(!native_input())return;
    if(!current->accessible)current->accessible=access_new(win,current->id);
    access_begin(current->accessible,focused);
}
int32_t kui_access_add(uint32_t id,int32_t kind,const uint8_t *text,size_t len,float x,float y,float w,float h,int32_t enabled,int32_t checked){
    return native_input()?access_add(current->accessible,id,kind,text,len,x,y,w,h,enabled,checked):0;
}
int32_t kui_access_add_list(uint32_t id,uint32_t parent,const uint8_t *text,size_t len,float x,float y,float w,float h,int32_t enabled,int32_t selected,int32_t multiple){return native_input()?access_add_list(current->accessible,id,parent,text,len,x,y,w,h,enabled,selected,multiple):0;}
int32_t kui_access_add_menu(uint32_t id,uint32_t parent,uint32_t session,int32_t kind,const uint8_t *text,size_t len,float x,float y,float w,float h,int32_t enabled,int32_t submenu,int32_t expanded){return native_input()?access_add_menu(current->accessible,id,parent,session,kind,text,len,x,y,w,h,enabled,submenu,expanded):0;}
int32_t kui_access_add_tab(uint32_t id,uint32_t parent,const uint8_t *text,size_t len,float x,float y,float w,float h,int32_t enabled,int32_t selected){return native_input()?access_add_tab(current->accessible,id,parent,text,len,x,y,w,h,enabled,selected):0;}
int32_t kui_access_add_text(uint32_t id,const uint8_t *text,size_t len,float x,float y,float w,float h,int32_t live_setting){return native_input()?access_add_text(current->accessible,id,text,len,x,y,w,h,live_setting):0;}
int32_t kui_access_value(uint32_t id,const uint8_t *text,size_t len){return native_input()?access_value(current->accessible,id,text,len):0;}
int32_t kui_access_document(uint32_t id,const uint8_t *text,size_t len,const uint8_t *boundary,size_t left,size_t right){return native_input()?access_document(current->accessible,id,text,len,boundary,left,right):0;}
int32_t kui_access_style(uint32_t id,const uint8_t *text,size_t len,const uint8_t *style,size_t style_len){return native_input()?access_style(current->accessible,id,text,len,style,style_len):0;}
int32_t kui_access_view(uint32_t id,float x,float y,float w,float h,float size,float scroll_x,float scroll_y,float wrap_width){return native_input()?access_view(current->accessible,id,x,y,w,h,size,scroll_x,scroll_y,wrap_width):0;}
KuiTextAction kui_access_take(uint32_t serial,uint32_t id,const uint8_t *text,size_t len){return native_input()?access_take(current->accessible,serial,id,text,len):(KuiTextAction){0};}
int32_t kui_access_add_range(uint32_t id,uint32_t session,uint64_t revision,const uint8_t *text,size_t len,float x,float y,float w,float h,int32_t enabled,int32_t readonly,int32_t lower,int32_t upper,int32_t step,int32_t value){return native_input()?access_add_range(current->accessible,id,session,revision,text,len,x,y,w,h,enabled,readonly,lower,upper,step,value):0;}
KuiRangeAction kui_access_take_range(uint32_t serial,uint32_t id,uint32_t session,uint64_t revision,int32_t lower,int32_t upper,int32_t step,int32_t value){return native_input()?access_take_range(current->accessible,serial,id,session,revision,lower,upper,step,value):(KuiRangeAction){0};}
void kui_access_commit(void){if(native_input())access_commit(current->accessible);}
static D2D1_MATRIX_3X2_F matrix_identity(void){D2D1_MATRIX_3X2_F m={.m11=1,.m22=1};return m;}
static int matrix_ok(D2D1_MATRIX_3X2_F m){
    const float v[]={m.m11,m.m12,m.m21,m.m22,m.dx,m.dy};
    for(unsigned i=0;i<6;i++)if(!isfinite(v[i])||fabsf(v[i])>1000000.f)return 0;
    float det=m.m11*m.m22-m.m12*m.m21;return isfinite(det)&&fabsf(det)>1e-8f;
}
static D2D1_MATRIX_3X2_F matrix_then(D2D1_MATRIX_3X2_F a,D2D1_MATRIX_3X2_F b){
    D2D1_MATRIX_3X2_F m={.m11=a.m11*b.m11+a.m12*b.m21,.m12=a.m11*b.m12+a.m12*b.m22,
        .m21=a.m21*b.m11+a.m22*b.m21,.m22=a.m21*b.m12+a.m22*b.m22,
        .dx=a.dx*b.m11+a.dy*b.m21+b.dx,.dy=a.dx*b.m12+a.dy*b.m22+b.dy};return m;
}
int32_t kui_transform_push(float a,float b,float c,float d,float tx,float ty){
    if(!visible_drawing()||clips||current->transform_count>=16)return 0;
    D2D1_MATRIX_3X2_F m={.m11=a,.m12=b,.m21=c,.m22=d,.dx=tx,.dy=ty},parent;
    if(!matrix_ok(m))return 0;
    ID2D1HwndRenderTarget_GetTransform(target,&parent);
    D2D1_MATRIX_3X2_F composed=matrix_then(m,parent);if(!matrix_ok(composed))return 0;
    current->transforms[current->transform_count++]=parent;
    ID2D1HwndRenderTarget_SetTransform(target,&composed);return 1;
}
int32_t kui_transform_pop(void){
    if(!visible_drawing()||clips||!current->transform_count)return 0;
    ID2D1HwndRenderTarget_SetTransform(target,&current->transforms[--current->transform_count]);return 1;
}
uint32_t kui_transform_depth(void){return valid()&&drawing?current->transform_count:0;}

int32_t kui_begin(uint32_t rgb){
    if(!valid()||drawing||failed)return 0;
    if(hosted){if(!host_sync())return 0;}
    else {if(IsIconic(win))return 0;if(!ensure_target()){failed=1;return 0;}}
    D2D1_COLOR_F bg=color(rgb);ID2D1HwndRenderTarget_BeginDraw(target);
    D2D1_MATRIX_3X2_F identity=matrix_identity();ID2D1HwndRenderTarget_SetTransform(target,&identity);current->transform_count=0;
    ID2D1HwndRenderTarget_Clear(target,&bg);drawing=1;clips=0;suppressed=0;return 1;
}
#ifdef KUI_TEST_FAULTS
int32_t kui_test_recreate_on_end(void){
    if(!valid()||drawing)return 0;
    current->inject_recreate=1;return 1;
}
#endif
int32_t kui_end(void){
    if(!valid()||!drawing||current->ending)return -1;
    WindowState *w=current;
    while(clips>0){ID2D1HwndRenderTarget_PopAxisAlignedClip(target);clips--;}
    suppressed=0;
    D2D1_MATRIX_3X2_F identity=matrix_identity();ID2D1HwndRenderTarget_SetTransform(target,&identity);current->transform_count=0;
    // EndDraw may call COM/window machinery. Pin the target against reentrant
    // destruction and do not end the same drawing transaction twice.
    ID2D1HwndRenderTarget *pinned=w->rt;
    ID2D1HwndRenderTarget_AddRef(pinned);
    w->ending=1;HRESULT hr=ID2D1HwndRenderTarget_EndDraw(pinned,NULL,NULL);
    w->ending=0;w->is_drawing=0;ID2D1HwndRenderTarget_Release(pinned);
    if(!w->hwnd)return 0;
    if(hosted&&!host_identity()){release_target_for(w);return 0;}
#ifdef KUI_TEST_FAULTS
    if(w->inject_recreate){w->inject_recreate=0;if(SUCCEEDED(hr))hr=D2DERR_RECREATE_TARGET;}
#endif
    if(hr==D2DERR_RECREATE_TARGET){
        resource_counts.target_losses++;release_target_for(w);
        if(!hosted&&IsWindowVisible(w->hwnd)&&!IsIconic(w->hwnd))InvalidateRect(w->hwnd,NULL,FALSE);
        return 0;
    }
    if(FAILED(hr)){w->render_failed=1;release_target_for(w);return -1;}
    if(w->recreate_pending){
        if(IsIconic(w->hwnd))resource_counts.minimized_releases++;
        release_target_for(w);
        if(!hosted&&IsWindowVisible(w->hwnd)&&!IsIconic(w->hwnd))InvalidateRect(w->hwnd,NULL,FALSE);
        return 0;
    }
    if(w->nframes<INT32_MAX)w->nframes++;return 1;
}
static int geometry(float x,float y,float w,float h){return isfinite(x)&&isfinite(y)&&isfinite(w)&&isfinite(h)&&w>0&&h>0&&isfinite(x+w)&&isfinite(y+h);}
static D2D1_RECT_F rect(float x,float y,float w,float h){return (D2D1_RECT_F){x,y,x+w,y+h};}
static void tint(uint32_t rgb){D2D1_COLOR_F c=color(rgb);ID2D1SolidColorBrush_SetColor(brush,&c);}
void kui_fill(float x,float y,float w,float h,float radius,uint32_t rgb){
    if(!visible_drawing()||!geometry(x,y,w,h))return;
    tint(rgb);D2D1_RECT_F r=rect(x,y,w,h);
    if(isfinite(radius)&&radius>0){D2D1_ROUNDED_RECT rr={r,radius,radius};ID2D1HwndRenderTarget_FillRoundedRectangle(target,&rr,(ID2D1Brush*)brush);}
    else ID2D1HwndRenderTarget_FillRectangle(target,&r,(ID2D1Brush*)brush);
}

// All new colors are AARRGGBB; old RGB entry points remain fully opaque.
static void tint_argb(uint32_t argb){D2D1_COLOR_F c=color(argb);c.a=((argb>>24)&255)/255.f;ID2D1SolidColorBrush_SetColor(brush,&c);}
static int shape_geometry(float x,float y,float w,float h){
    return geometry(x,y,w,h)&&fabsf(x)<=1000000.f&&fabsf(y)<=1000000.f&&w<=1000000.f&&h<=1000000.f;
}
static int stroke_width(float width){return isfinite(width)&&width>0.f&&width<=4096.f;}
static float corner(float radius,float w,float h){return fminf(radius,fminf(w,h)*.5f);}
int32_t kui_fill_argb(float x,float y,float w,float h,float radius,uint32_t argb){
    if(!visible_drawing()||!shape_geometry(x,y,w,h)||!isfinite(radius)||radius<0)return 0;
    if(!(argb>>24))return 1;
    tint_argb(argb);D2D1_RECT_F r=rect(x,y,w,h);
    if(radius>0){float a=corner(radius,w,h);D2D1_ROUNDED_RECT rr={r,a,a};ID2D1HwndRenderTarget_FillRoundedRectangle(target,&rr,(ID2D1Brush*)brush);}
    else ID2D1HwndRenderTarget_FillRectangle(target,&r,(ID2D1Brush*)brush);
    return 1;
}
int32_t kui_stroke_argb(float x,float y,float w,float h,float radius,float width,uint32_t argb){
    if(!visible_drawing()||!shape_geometry(x,y,w,h)||!isfinite(radius)||radius<0||!stroke_width(width))return 0;
    if(!(argb>>24))return 1;
    tint_argb(argb);D2D1_RECT_F r=rect(x,y,w,h);
    if(radius>0){float a=corner(radius,w,h);D2D1_ROUNDED_RECT rr={r,a,a};ID2D1HwndRenderTarget_DrawRoundedRectangle(target,&rr,(ID2D1Brush*)brush,width,NULL);}
    else ID2D1HwndRenderTarget_DrawRectangle(target,&r,(ID2D1Brush*)brush,width,NULL);
    return 1;
}
int32_t kui_ellipse_argb(float x,float y,float w,float h,float width,uint32_t argb){
    if(!visible_drawing()||!shape_geometry(x,y,w,h)||!(width==0||stroke_width(width)))return 0;
    if(!(argb>>24))return 1;
    D2D1_ELLIPSE e={{x+w*.5f,y+h*.5f},w*.5f,h*.5f};tint_argb(argb);
    if(width==0)ID2D1HwndRenderTarget_FillEllipse(target,&e,(ID2D1Brush*)brush);
    else ID2D1HwndRenderTarget_DrawEllipse(target,&e,(ID2D1Brush*)brush,width,NULL);
    return 1;
}
int32_t kui_line_argb(float x1,float y1,float x2,float y2,float width,uint32_t argb){
    if(!visible_drawing()||!isfinite(x1)||!isfinite(y1)||!isfinite(x2)||!isfinite(y2)||
       fabsf(x1)>1000000.f||fabsf(y1)>1000000.f||fabsf(x2)>1000000.f||fabsf(y2)>1000000.f||
       !stroke_width(width))return 0;
    if(!(argb>>24))return 1;
    tint_argb(argb);D2D1_POINT_2F a={x1,y1},b={x2,y2};
    ID2D1HwndRenderTarget_DrawLine(target,a,b,(ID2D1Brush*)brush,width,NULL);return 1;
}
int32_t kui_gradient_argb(float x,float y,float w,float h,uint32_t from,uint32_t to,int32_t horizontal){
    if(!visible_drawing()||!shape_geometry(x,y,w,h)||(horizontal!=0&&horizontal!=1))return 0;
    D2D1_GRADIENT_STOP stops[2]={{0,color(from)},{1,color(to)}};
    stops[0].color.a=((from>>24)&255)/255.f;stops[1].color.a=((to>>24)&255)/255.f;
    ID2D1GradientStopCollection *collection=NULL;ID2D1LinearGradientBrush *linear=NULL;
    HRESULT hr=target->lpVtbl->Base.CreateGradientStopCollection((ID2D1RenderTarget*)target,stops,2,D2D1_GAMMA_2_2,D2D1_EXTEND_MODE_CLAMP,&collection);
    if(FAILED(hr))return 0;
    D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES p={{x,y},{horizontal?x+w:x,horizontal?y:y+h}};
    hr=ID2D1HwndRenderTarget_CreateLinearGradientBrush(target,&p,NULL,collection,&linear);
    if(SUCCEEDED(hr)){D2D1_RECT_F r=rect(x,y,w,h);ID2D1HwndRenderTarget_FillRectangle(target,&r,(ID2D1Brush*)linear);ID2D1LinearGradientBrush_Release(linear);}
    ID2D1GradientStopCollection_Release(collection);return SUCCEEDED(hr);
}
int32_t kui_poly_argb(const float *xy,size_t count,int32_t closed,float width,uint32_t argb){
    if(!visible_drawing()||!xy||count<2||count>1024||(closed!=0&&closed!=1)||
       !(stroke_width(width)||(width==0&&closed&&count>=3)))return 0;
    for(size_t i=0;i<count*2;i++)if(!isfinite(xy[i])||fabsf(xy[i])>1000000.f)return 0;
    if(!(argb>>24))return 1;
    ID2D1PathGeometry *path=NULL;ID2D1GeometrySink *sink=NULL;
    if(FAILED(ID2D1Factory_CreatePathGeometry(factory,&path)))return 0;
    HRESULT hr=ID2D1PathGeometry_Open(path,&sink);
    if(SUCCEEDED(hr)){
        ID2D1GeometrySink_SetFillMode(sink,D2D1_FILL_MODE_WINDING);
        D2D1_POINT_2F a={xy[0],xy[1]};
        ID2D1GeometrySink_BeginFigure(sink,a,width==0?D2D1_FIGURE_BEGIN_FILLED:D2D1_FIGURE_BEGIN_HOLLOW);
        for(size_t i=1;i<count;i++){D2D1_POINT_2F b={xy[i*2],xy[i*2+1]};ID2D1GeometrySink_AddLine(sink,b);}
        ID2D1GeometrySink_EndFigure(sink,closed?D2D1_FIGURE_END_CLOSED:D2D1_FIGURE_END_OPEN);
        hr=ID2D1GeometrySink_Close(sink);ID2D1GeometrySink_Release(sink);
        if(SUCCEEDED(hr)){tint_argb(argb);if(width==0)ID2D1HwndRenderTarget_FillGeometry(target,(ID2D1Geometry*)path,(ID2D1Brush*)brush,NULL);else ID2D1HwndRenderTarget_DrawGeometry(target,(ID2D1Geometry*)path,(ID2D1Brush*)brush,width,NULL);}
    }
    ID2D1PathGeometry_Release(path);return SUCCEEDED(hr);
}

static IDWriteTextFormat *format(float size,int bold){
    for(unsigned i=0;i<16;i++) if(fonts[i].format&&fonts[i].size==size&&fonts[i].bold==bold)return fonts[i].format;
    unsigned i=font_next++%16;if(fonts[i].format){IDWriteTextFormat_Release(fonts[i].format);fonts[i].format=NULL;}
    if(FAILED(IDWriteFactory_CreateTextFormat(writer,L"Segoe UI",NULL,bold?DWRITE_FONT_WEIGHT_SEMI_BOLD:DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,size,L"en-US",&fonts[i].format)))return NULL;
    fonts[i].size=size;fonts[i].bold=bold;IDWriteTextFormat_SetWordWrapping(fonts[i].format,DWRITE_WORD_WRAPPING_NO_WRAP);return fonts[i].format;
}
static uint64_t hash_key(const uint8_t *bytes,size_t len,float w,float h,float size,int bold,int mode){
    uint64_t hash=UINT64_C(14695981039346656037);
    for(size_t i=0;i<len;i++){hash^=bytes[i];hash*=UINT64_C(1099511628211);}
    uint32_t key[4];memcpy(&key[0],&w,sizeof w);memcpy(&key[1],&h,sizeof h);
    memcpy(&key[2],&size,sizeof size);key[3]=(uint32_t)(bold|(mode<<1));
    for(unsigned i=0;i<4;i++){hash^=key[i];hash*=UINT64_C(1099511628211);}
    return hash;
}
// Cache mode keeps the plain, historical left-anchored labels independent of
// consumer-centered blocks. Only new layouts are configured; never mutate a shared layout.
enum { LABEL_PLAIN=0, LABEL_BLOCK_CENTERED=1 };
static IDWriteTextLayout *create_wide_label_layout(const WCHAR *wide,UINT32 n,float w,float h,float size,int bold,int mode){
    IDWriteTextFormat *f=format(size,bold);if(!f)return NULL;
    IDWriteTextLayout *layout=NULL;
    if(FAILED(IDWriteFactory_CreateTextLayout(writer,wide,(UINT32)n,f,w,h,&layout)))return NULL;
    if(mode==LABEL_BLOCK_CENTERED){
        HRESULT hr=IDWriteTextLayout_SetWordWrapping(layout,DWRITE_WORD_WRAPPING_WRAP);
        if(SUCCEEDED(hr))hr=IDWriteTextLayout_SetTextAlignment(layout,DWRITE_TEXT_ALIGNMENT_CENTER);
        if(FAILED(hr)){IDWriteTextLayout_Release(layout);return NULL;}
    }
    return layout;
}
static IDWriteTextLayout *create_label_layout(const uint8_t *bytes,size_t len,float w,float h,float size,int bold,int mode){
    WCHAR wide[4096];int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)bytes,(int)len,wide,4096);
    if(!n)return NULL;
    return create_wide_label_layout(wide,(UINT32)n,w,h,size,bold,mode);
}
static IDWriteTextLayout *cached_label(const uint8_t *bytes,size_t len,float w,float h,float size,int bold,int mode){
    if(!label_cache_enabled||len>TEXT_KEY_LIMIT||w>32768||h>32768){label_stats.bypasses++;return NULL;}
    uint64_t hash=hash_key(bytes,len,w,h,size,bold,mode);
    unsigned first=(unsigned)(hash%TEXT_SETS)*TEXT_WAYS;
    LabelLayout *victim=&label_layouts[first];
    for(unsigned i=0;i<TEXT_WAYS;i++){
        LabelLayout *s=&label_layouts[first+i];
        if(s->layout&&s->hash==hash&&s->len==len&&s->w==w&&s->h==h&&s->size==size&&s->bold==bold&&s->mode==mode&&memcmp(s->bytes,bytes,len)==0){
            s->stamp=++label_clock;label_stats.hits++;return s->layout;
        }
        if(!s->layout||(victim->layout&&s->stamp<victim->stamp))victim=s;
    }
    label_stats.misses++;
    WCHAR wide[TEXT_KEY_LIMIT];
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)bytes,(int)len,wide,TEXT_KEY_LIMIT);
    if(!n)return NULL;
    IDWriteTextLayout *layout=create_wide_label_layout(wide,(UINT32)n,w,h,size,bold,mode);if(!layout)return NULL;
    if(victim->layout){IDWriteTextLayout_Release(victim->layout);label_stats.evictions++;}
    else label_stats.entries++;
    *victim=(LabelLayout){.hash=hash,.stamp=++label_clock,.w=w,.h=h,.size=size,.len=len,.bold=bold,.mode=mode,.layout=layout};
    memcpy(victim->bytes,bytes,len);
    return layout;
}
KuiTextCacheStats kui_text_cache_stats(void){return valid()?label_stats:(KuiTextCacheStats){0};}
int32_t kui_text_cache_enable(int32_t enabled){
    if(!valid()||drawing)return 0;
    enabled=enabled!=0;
    if(enabled!=label_cache_enabled){clear_label_layouts();label_cache_enabled=enabled;}
    return 1;
}
int32_t kui_text_cache_clear(void){
    if(!valid()||drawing)return 0;
    clear_label_layouts();return 1;
}
void kui_label(const uint8_t* bytes,size_t len,float x,float y,float w,float h,float size,uint32_t rgb,int32_t bold){
    if(!visible_drawing()||!geometry(x,y,w,h)||!isfinite(size)||size<1||size>256||!bytes||!len||len>4096)return;
    IDWriteTextLayout *layout=cached_label(bytes,len,w,h,size,bold!=0,LABEL_PLAIN);
    if(layout){
        D2D1_POINT_2F origin={x,y};tint(rgb);
        ID2D1HwndRenderTarget_DrawTextLayout(target,origin,layout,(ID2D1Brush*)brush,D2D1_DRAW_TEXT_OPTIONS_CLIP);
        return;
    }
    // The original path handles oversized/dynamic labels and allocation errors.
    WCHAR buffer[4096];int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)bytes,(int)len,buffer,4096);
    if(!n)return;IDWriteTextFormat *f=format(size,bold!=0);if(!f)return;
    D2D1_RECT_F r=rect(x,y,w,h);tint(rgb);
    ID2D1HwndRenderTarget_DrawText(target,buffer,(UINT32)n,f,&r,(ID2D1Brush*)brush,D2D1_DRAW_TEXT_OPTIONS_CLIP,DWRITE_MEASURING_MODE_NATURAL);
}
static int draw_centered_block(ID2D1RenderTarget *rt,ID2D1Brush *pen,IDWriteTextLayout *layout,float x,float y,float w,float h);
// Single-line controls need their actual DirectWrite line height, not font-size
// as a substitute. Preserve the immutable cached layout and clip to content area.
int32_t kui_label_centered(const uint8_t* bytes,size_t len,float x,float y,float w,float h,float size,uint32_t rgb,int32_t bold){
    if(!visible_drawing()||!geometry(x,y,w,h)||!isfinite(size)||size<1||size>256||!bytes||!len||len>4096||w>32768||h>32768)return 0;
    IDWriteTextLayout *layout=cached_label(bytes,len,w,h,size,bold!=0,LABEL_PLAIN);
    int temporary=0;
    if(!layout){
        WCHAR wide[4096];int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)bytes,(int)len,wide,4096);
        if(!n)return 0;
        IDWriteTextFormat *f=format(size,bold!=0);if(!f)return 0;
        if(FAILED(IDWriteFactory_CreateTextLayout(writer,wide,(UINT32)n,f,w,h,&layout)))return 0;
        temporary=1;
    }
    tint(rgb);
    int result=draw_centered_block((ID2D1RenderTarget*)target,(ID2D1Brush*)brush,layout,x,y,w,h);
    if(temporary)IDWriteTextLayout_Release(layout);
    return result;
}
// Center each wrapped line horizontally. Center the full paragraph vertically
// when it fits; for overflow keep the first line visible and clip excess below.
static int draw_centered_block(ID2D1RenderTarget *rt,ID2D1Brush *pen,IDWriteTextLayout *layout,float x,float y,float w,float h){
    DWRITE_TEXT_METRICS m;HRESULT hr=IDWriteTextLayout_GetMetrics(layout,&m);
    if(FAILED(hr)||!isfinite(m.height)||m.height<0)return 0;
    float offset=fmaxf(0,(h-m.height)*.5f);
    D2D1_RECT_F clip=rect(x,y,w,h);
    ID2D1RenderTarget_PushAxisAlignedClip(rt,&clip,D2D1_ANTIALIAS_MODE_ALIASED);
    D2D1_POINT_2F origin={x,y+offset};
    ID2D1RenderTarget_DrawTextLayout(rt,origin,layout,pen,D2D1_DRAW_TEXT_OPTIONS_CLIP);
    ID2D1RenderTarget_PopAxisAlignedClip(rt);
    return 1;
}
int32_t kui_text_block_centered(const uint8_t* bytes,size_t len,float x,float y,float w,float h,float size,uint32_t rgb,int32_t bold){
    if(!visible_drawing()||!geometry(x,y,w,h)||!isfinite(size)||size<1||size>256||!bytes||!len||len>4096||w>32768||h>32768)return 0;
    IDWriteTextLayout *layout=cached_label(bytes,len,w,h,size,bold!=0,LABEL_BLOCK_CENTERED);
    int temporary=0;
    if(!layout){
        layout=create_label_layout(bytes,len,w,h,size,bold!=0,LABEL_BLOCK_CENTERED);
        if(!layout)return 0;
        temporary=1;
    }
    tint(rgb);
    int result=draw_centered_block((ID2D1RenderTarget*)target,(ID2D1Brush*)brush,layout,x,y,w,h);
    if(temporary)IDWriteTextLayout_Release(layout);
    return result;
}
int32_t kui_try_clip(float x,float y,float w,float h){
    if(!visible_drawing()||clips>=64||!geometry(x,y,w,h))return 0;
    D2D1_RECT_F r=rect(x,y,w,h);
    ID2D1HwndRenderTarget_PushAxisAlignedClip(target,&r,D2D1_ANTIALIAS_MODE_ALIASED);clips++;return 1;
}
void kui_clip(float x,float y,float w,float h){
    if(!valid()||!drawing)return;
    // Legacy void API remains balanced even for empty/invalid/overdeep clips.
    // All draws inside a suppressed scope are skipped, not leaked outside.
    if(!kui_try_clip(x,y,w,h)&&suppressed<SIZE_MAX)suppressed++;
}
void kui_unclip(void){
    if(!valid()||!drawing)return;
    if(suppressed){suppressed--;return;}
    if(clips>0){ID2D1HwndRenderTarget_PopAxisAlignedClip(target);clips--;}
}
#ifdef KUI_TEST_FAULTS
uint32_t kui_test_clips(void){return valid()&&drawing?(uint32_t)clips:0;}
size_t kui_test_suppressed(void){return valid()&&drawing?suppressed:0;}
#endif
int32_t kui_frames(void){return valid()?frames:0;}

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
#include "rich_spans.h"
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
    if(!native_input()||!out||cap<ime_len)return -1;
    if(ime_len)memcpy(out,ime_buffer,ime_len);
    return (int32_t)ime_len;
}
void kui_ime_focus(int32_t active){
    if(!native_input())return;
    active=active!=0;
    if(ime_enabled&&!active){
        ime_enabled=0;
        HIMC ctx=ImmGetContext(win);
        if(ctx){ImmNotifyIME(ctx,NI_COMPOSITIONSTR,CPS_CANCEL,0);ImmReleaseContext(win,ctx);}
        ime_len=0;
    }else ime_enabled=active;
}
void kui_ime_position(float x,float y,float h){
    if(!native_input()||!ime_enabled||!isfinite(x)||!isfinite(y)||!isfinite(h)||fabsf(x)>32768||fabsf(y)>32768||h<0||h>4096)return;
    HIMC ctx=ImmGetContext(win);
    if(!ctx)return;
    POINT pt={(LONG)(x*dpi/96.f),(LONG)((y+h)*dpi/96.f)};
    COMPOSITIONFORM cf={0};cf.dwStyle=CFS_POINT;cf.ptCurrentPos=pt;
    ImmSetCompositionWindow(ctx,&cf);
    CANDIDATEFORM cand={0};cand.dwIndex=0;cand.dwStyle=CFS_CANDIDATEPOS;cand.ptCurrentPos=pt;
    ImmSetCandidateWindow(ctx,&cand);
    ImmReleaseContext(win,ctx);
}
// CF_UNICODETEXT uses CRLF. Convert in bounded buffers without calling the
// actual clipboard; decoding canonicalizes CRLF and lone CR to LF.
static int clipboard_encode(const uint8_t *text,size_t len,WCHAR *out,size_t cap){
    if(!text||!len||len>4096||memchr(text,0,len)||!out||cap<1)return -1;
    WCHAR raw[4096];int n=utf8_to_utf16(text,len,raw);if(n<0)return -1;
    size_t used=0;
    for(int i=0;i<n;i++){
        WCHAR c=raw[i];
        if(c==L'\r'||c==L'\n'){
            if(c==L'\r'&&i+1<n&&raw[i+1]==L'\n')i++;
            if(cap-used<3)return -1;out[used++]=L'\r';out[used++]=L'\n';
        }else{if(cap-used<2)return -1;out[used++]=c;}
    }
    out[used]=0;return (int)used;
}
static int clipboard_decode(const WCHAR *s,size_t limit,uint8_t *out,size_t cap){
    if(!s||!out||!cap||cap>4096||!limit)return -1;
    if(limit>8193)limit=8193;
    WCHAR normalized[4096];size_t n=0,i=0;
    while(i<limit&&s[i]){
        WCHAR c=s[i++];
        if(c==L'\r'){if(i<limit&&s[i]==L'\n')i++;c=L'\n';}
        if(n==4096)return -1;normalized[n++]=c;
    }
    if(i>=limit)return -1;
    size_t result=utf16_to_utf8(normalized,n,out,cap);
    return result==SIZE_MAX?-1:(int)result;
}
int32_t kui_clipboard_write(const uint8_t *text,size_t len){
    if(!native_input())return 0;
    WCHAR buffer[8193];int count=clipboard_encode(text,len,buffer,8193);if(count<0)return 0;
    HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE,((size_t)count+1)*sizeof(WCHAR));if(!mem)return 0;
    WCHAR* dst=GlobalLock(mem);if(!dst){GlobalFree(mem);return 0;}
    memcpy(dst,buffer,((size_t)count+1)*sizeof(WCHAR));GlobalUnlock(mem);
    if(!OpenClipboard(win)){GlobalFree(mem);return 0;}
    int ok=0;
    if(EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,mem)){ok=1;mem=NULL;}
    CloseClipboard();if(mem)GlobalFree(mem);return ok;
}
int32_t kui_clipboard_read(uint8_t *out,size_t cap){
    if(!native_input()||!out||!cap||cap>4096||!OpenClipboard(win))return -1;
    int result=-1;
    HANDLE mem=GetClipboardData(CF_UNICODETEXT);
    if(mem){
        SIZE_T bytes=GlobalSize(mem);
        const WCHAR *s=GlobalLock(mem);
        if(s){
            result=clipboard_decode(s,bytes/sizeof(WCHAR),out,cap);
            GlobalUnlock(mem);
        }
    }
    CloseClipboard();return result;
}
// Document clipboard is distinct from the legacy 4096-byte TextEdit codec.
// Explicit user operations only. The registered format contains a canonical
// KUIDOC1 fragment, framed by a 32-bit little-endian length in HGLOBAL.
#define KUI_DOC_PLAIN_LIMIT (1048576u+1024u-1u)
#define KUI_DOC_RICH_LIMIT 6291456u
static UINT document_clipboard_format(void){
    return RegisterClipboardFormatW(L"KovaUI.DocumentFragment.v1");
}
static HGLOBAL document_plain_encode(const uint8_t *text,size_t len){
    if(!text||!len||len>KUI_DOC_PLAIN_LIMIT||memchr(text,0,len))return NULL;
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)text,(int)len,NULL,0);
    if(n<=0)return NULL;
    WCHAR *raw=HeapAlloc(GetProcessHeap(),0,(size_t)n*sizeof(WCHAR));if(!raw)return NULL;
    if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)text,(int)len,raw,n)!=n){HeapFree(GetProcessHeap(),0,raw);return NULL;}
    size_t units=0;
    for(int i=0;i<n;i++){
        if(raw[i]==L'\r'||raw[i]==L'\n'){
            if(raw[i]==L'\r'&&i+1<n&&raw[i+1]==L'\n')i++;
            units+=2;
        }else units++;
    }
    HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE,(units+1)*sizeof(WCHAR));if(!mem){HeapFree(GetProcessHeap(),0,raw);return NULL;}
    WCHAR *dst=GlobalLock(mem);if(!dst){GlobalFree(mem);HeapFree(GetProcessHeap(),0,raw);return NULL;}
    size_t j=0;
    for(int i=0;i<n;i++){
        if(raw[i]==L'\r'||raw[i]==L'\n'){
            if(raw[i]==L'\r'&&i+1<n&&raw[i+1]==L'\n')i++;
            dst[j++]=L'\r';dst[j++]=L'\n';
        }else dst[j++]=raw[i];
    }
    dst[j]=0;GlobalUnlock(mem);HeapFree(GetProcessHeap(),0,raw);return mem;
}
static KuiDocumentClipboardData document_plain_decode(const WCHAR *raw,size_t limit){
    KuiDocumentClipboardData fail={NULL,0,-1};
    if(!raw||!limit)return fail;
    size_t max=(size_t)KUI_DOC_PLAIN_LIMIT*2+1;
    if(limit>max)limit=max;
    size_t count=0;
    while(count<limit&&raw[count])count++;
    if(!count||count==limit)return fail;
    WCHAR *clean=HeapAlloc(GetProcessHeap(),0,count*sizeof(WCHAR));if(!clean)return fail;
    size_t n=0;
    for(size_t i=0;i<count;i++){
        WCHAR c=raw[i];
        if(c==L'\r'){if(i+1<count&&raw[i+1]==L'\n')i++;c=L'\n';}
        if(n>=KUI_DOC_PLAIN_LIMIT){HeapFree(GetProcessHeap(),0,clean);return fail;}
        clean[n++]=c;
    }
    int bytes=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,clean,(int)n,NULL,0,NULL,NULL);
    if(bytes<=0||(size_t)bytes>KUI_DOC_PLAIN_LIMIT){HeapFree(GetProcessHeap(),0,clean);return fail;}
    uint8_t *out=HeapAlloc(GetProcessHeap(),0,(size_t)bytes);if(!out){HeapFree(GetProcessHeap(),0,clean);return fail;}
    int got=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,clean,(int)n,(char*)out,bytes,NULL,NULL);
    HeapFree(GetProcessHeap(),0,clean);
    if(got!=bytes){HeapFree(GetProcessHeap(),0,out);return fail;}
    return (KuiDocumentClipboardData){out,(size_t)bytes,2};
}
static HGLOBAL document_rich_encode(const uint8_t *data,size_t len){
    if(!data||!len||len>KUI_DOC_RICH_LIMIT||memchr(data,0,len))return NULL;
    HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE,len+4);if(!mem)return NULL;
    uint8_t *dst=GlobalLock(mem);if(!dst){GlobalFree(mem);return NULL;}
    dst[0]=(uint8_t)len;dst[1]=(uint8_t)(len>>8);dst[2]=(uint8_t)(len>>16);dst[3]=(uint8_t)(len>>24);
    memcpy(dst+4,data,len);GlobalUnlock(mem);return mem;
}
static KuiDocumentClipboardData document_rich_decode(const uint8_t *data,size_t available){
    KuiDocumentClipboardData fail={NULL,0,-1};
    if(!data||available<4)return fail;
    size_t len=(size_t)data[0]|((size_t)data[1]<<8)|((size_t)data[2]<<16)|((size_t)data[3]<<24);
    if(!len||len>KUI_DOC_RICH_LIMIT||len>available-4||memchr(data+4,0,len))return fail;
    uint8_t *out=HeapAlloc(GetProcessHeap(),0,len);if(!out)return fail;
    memcpy(out,data+4,len);return (KuiDocumentClipboardData){out,len,1};
}
int32_t kui_document_clipboard_write(const uint8_t *rich,size_t rich_len,const uint8_t *plain,size_t plain_len){
    if(!native_input())return 0;
    UINT fmt=document_clipboard_format();if(!fmt)return 0;
    HGLOBAL r=document_rich_encode(rich,rich_len);if(!r)return 0;
    HGLOBAL p=document_plain_encode(plain,plain_len);if(!p){GlobalFree(r);return 0;}
    if(!OpenClipboard(win)){GlobalFree(r);GlobalFree(p);return 0;}
    int ok=0;
    if(EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,p)){
        p=NULL;
        if(SetClipboardData(fmt,r)){r=NULL;ok=1;}
    }
    CloseClipboard();if(p)GlobalFree(p);if(r)GlobalFree(r);
    return ok;
}
KuiDocumentClipboardData kui_document_clipboard_read(void){
    KuiDocumentClipboardData result={NULL,0,0};
    if(!native_input()||!OpenClipboard(win))return result;
    UINT fmt=document_clipboard_format();
    if(fmt&&IsClipboardFormatAvailable(fmt)){
        result.kind=-1;
        HGLOBAL mem=GetClipboardData(fmt);
        if(mem){size_t size=GlobalSize(mem);const uint8_t *raw=GlobalLock(mem);if(raw){result=document_rich_decode(raw,size);GlobalUnlock(mem);}}
    }else if(IsClipboardFormatAvailable(CF_UNICODETEXT)){
        result.kind=-1;
        HGLOBAL mem=GetClipboardData(CF_UNICODETEXT);
        if(mem){size_t size=GlobalSize(mem);const WCHAR *raw=GlobalLock(mem);if(raw){result=document_plain_decode(raw,size/sizeof(WCHAR));GlobalUnlock(mem);}}
    }
    CloseClipboard();return result;
}
void kui_document_clipboard_free(uint8_t *data){if(data)HeapFree(GetProcessHeap(),0,data);}
typedef struct EditLayout {IDWriteTextLayout* layout; WCHAR wide[4096];int n;} EditLayout;
static int edit_layout_styled(EditLayout *ed,const uint8_t *text,size_t len,const uint8_t *style,size_t style_len,float size,float width){
    if(!isfinite(width)||width<0)return 0;
    if(!valid()||!writer||!isfinite(size)||size<1||size>100||len>4096)return 0;
    ed->n=utf8_to_utf16(text,len,ed->wide);
    if(ed->n<0)return 0;
    IDWriteTextFormat *f=format(size,0);
    if(!f)return 0;
    if(FAILED(IDWriteFactory_CreateTextLayout(writer,ed->wide,(UINT32)ed->n,f,width>0?fmaxf(1,width):100000.f,1000000.f,&ed->layout)))return 0;
    if(width>0&&FAILED(IDWriteTextLayout_SetWordWrapping(ed->layout,DWRITE_WORD_WRAPPING_WRAP))){IDWriteTextLayout_Release(ed->layout);return 0;}
    if(style_len){uint8_t map[4096];if(!style_units(text,len,style,style_len,map,ed->n)||FAILED(apply_text_styles(ed->layout,map,ed->n))){IDWriteTextLayout_Release(ed->layout);return 0;}}
    return 1;
}
static int edit_layout(EditLayout *ed,const uint8_t *text,size_t len,float size){
    return edit_layout_styled(ed,text,len,NULL,0,size,0);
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
KuiEditMetrics kui_edit_metrics_styled(const uint8_t *text,size_t len,const uint8_t *style,size_t style_len,size_t pos,float size,float width){
    KuiEditMetrics m={0};EditLayout ed={0};
    if(!edit_layout_styled(&ed,text,len,style,style_len,size,width))return m;
    m.height=size*1.3f;
    m.x=caret_layout(&ed,prefix_units(text,len,pos),&m.y,&m.height);
    DWRITE_TEXT_METRICS tm={0};
    if(SUCCEEDED(IDWriteTextLayout_GetMetrics(ed.layout,&tm)))m.content_height=tm.height;
    if(m.height<=0)m.height=size*1.3f;
    if(m.content_height<m.y+m.height)m.content_height=m.y+m.height;
    IDWriteTextLayout_Release(ed.layout);return m;
}
KuiEditMetrics kui_edit_metrics_width(const uint8_t *text,size_t len,size_t pos,float size,float width){return kui_edit_metrics_styled(text,len,NULL,0,pos,size,width);}
KuiEditMetrics kui_edit_metrics(const uint8_t *text,size_t len,size_t pos,float size){return kui_edit_metrics_width(text,len,pos,size,0);}
static size_t hit_edit_layout(EditLayout *ed,float x,float y){
    if(!isfinite(x)||!isfinite(y))return 0;
    WINBOOL trailing=FALSE,inside=FALSE;DWRITE_HIT_TEST_METRICS hm={0};UINT32 p=0;
    if(SUCCEEDED(IDWriteTextLayout_HitTestPoint(ed->layout,x,y,&trailing,&inside,&hm)))p=hm.textPosition+(trailing?hm.length:0);
    if(p>(UINT32)ed->n)p=(UINT32)ed->n;
    int b=p>0?WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,ed->wide,(int)p,NULL,0,NULL,NULL):0;
    return b>0?(size_t)b:0;
}
size_t kui_edit_hit_styled(const uint8_t *text,size_t len,const uint8_t *style,size_t style_len,float size,float width,float x,float y){
    EditLayout ed={0};if(!edit_layout_styled(&ed,text,len,style,style_len,size,width))return 0;
    size_t p=hit_edit_layout(&ed,x,y);IDWriteTextLayout_Release(ed.layout);return p;
}
size_t kui_edit_hit_width(const uint8_t *text,size_t len,float size,float width,float x,float y){return kui_edit_hit_styled(text,len,NULL,0,size,width,x,y);}
size_t kui_edit_hit_at(const uint8_t *text,size_t len,float size,float x,float y){return kui_edit_hit_width(text,len,size,0,x,y);}
size_t kui_edit_vertical_styled(const uint8_t *text,size_t len,const uint8_t *style,size_t style_len,size_t pos,float size,float width,float preferred_x,int32_t down){
    EditLayout ed={0};if(!isfinite(preferred_x)||!edit_layout_styled(&ed,text,len,style,style_len,size,width))return pos;
    float y=0,h=size*1.3f;caret_layout(&ed,prefix_units(text,len,pos),&y,&h);if(h<=0)h=size*1.3f;
    DWRITE_TEXT_METRICS tm={0};size_t result=pos;
    if(SUCCEEDED(IDWriteTextLayout_GetMetrics(ed.layout,&tm))){
        float target_y=down?y+h+0.5f:y-0.5f;
        if(target_y>=0&&target_y<tm.height){
            result=hit_edit_layout(&ed,preferred_x,target_y);
            // At a soft boundary, insertion affinity is toward the next row.
            // Avoid skipping the target row when the preferred x is beyond its end.
            while(result>0){
                float hit_y=0;caret_layout(&ed,prefix_units(text,len,result),&hit_y,NULL);
                if(hit_y<=target_y)break;
                size_t prev=result-1;while(prev>0&&(text[prev]&0xc0)==0x80)prev--;result=prev;
            }
        }
    }
    IDWriteTextLayout_Release(ed.layout);return result;
}
// Return an explicit edge status instead of conflating "same byte" with
// "no adjacent visual row". Edge entry uses the same layout/hit affinity.
KuiVisualStep kui_edit_visual_step(const uint8_t *text,size_t len,const uint8_t *style,size_t style_len,size_t pos,float size,float width,float preferred_x,int32_t direction,int32_t enter){
    KuiVisualStep out={pos,preferred_x,0};EditLayout ed={0};
    if((direction!=1&&direction!=-1)||(enter!=0&&enter!=1)||!isfinite(preferred_x)||pos>len||(len&&!text)||(pos<len&&(text[pos]&0xc0)==0x80)||!edit_layout_styled(&ed,text,len,style,style_len,size,width))return out;
    float y=0,h=size*1.3f;
    size_t initial=enter?(direction>0?0:len):pos;
    float x=caret_layout(&ed,prefix_units(text,len,initial),&y,&h);
    if(h<=0)h=size*1.3f;
    if(preferred_x<0)preferred_x=x;
    out.preferred_x=preferred_x;
    float target_y=enter?y+h*0.5f:(direction>0?y+h+0.5f:y-0.5f);
    DWRITE_TEXT_METRICS tm={0};
    if(SUCCEEDED(IDWriteTextLayout_GetMetrics(ed.layout,&tm))){
        float end_y=0,end_h=size*1.3f;
        caret_layout(&ed,(UINT32)ed.n,&end_y,&end_h);
        if(end_h<=0)end_h=size*1.3f;
        float content=fmaxf(tm.height,end_y+end_h);
        if(!enter&&(target_y<0||target_y>=content)){out.kind=2;}
        else{
            size_t result=hit_edit_layout(&ed,preferred_x,target_y);
            // A soft boundary belongs to the next row; retreat by UTF-8
            // scalar boundaries so a wide preferred x cannot skip a row.
            while(result>0){
                float hit_y=0;caret_layout(&ed,prefix_units(text,len,result),&hit_y,NULL);
                if(hit_y<=target_y)break;
                size_t prev=result-1;while(prev>0&&(text[prev]&0xc0)==0x80)prev--;result=prev;
            }
            out.offset=result;out.kind=1;
        }
    }
    IDWriteTextLayout_Release(ed.layout);return out;
}
size_t kui_edit_vertical(const uint8_t *text,size_t len,size_t pos,float size,float width,float preferred_x,int32_t down){return kui_edit_vertical_styled(text,len,NULL,0,pos,size,width,preferred_x,down);}
size_t kui_edit_hit(const uint8_t *text,size_t len,float size,float x){
    return kui_edit_hit_at(text,len,size,x,size/2);
}
void kui_edit_render_styled(const uint8_t *text,size_t len,const uint8_t *style,size_t style_len,size_t left,size_t right,size_t caret,float x,float y,float w,float h,float scroll,float scroll_y,float size,float wrap_width,uint32_t fg,uint32_t sel,uint32_t cursor,int32_t focused){
    if(!visible_drawing()||!geometry(x,y,w,h)||!isfinite(scroll)||scroll<0||!isfinite(scroll_y)||scroll_y<0)return;
    EditLayout ed={0};if(!edit_layout_styled(&ed,text,len,style,style_len,size,wrap_width))return;
    D2D1_RECT_F cliprect=rect(x,y,w,h);
    ID2D1HwndRenderTarget_PushAxisAlignedClip(target,&cliprect,D2D1_ANTIALIAS_MODE_ALIASED);
    D2D1_POINT_2F origin={x-scroll,y-scroll_y};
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
                    for(UINT32 i=0;i<used&&i<needed;i++){D2D1_RECT_F r=rect(m[i].left,m[i].top,fmaxf(2.f,m[i].width),m[i].height);ID2D1HwndRenderTarget_FillRectangle(target,&r,(ID2D1Brush*)brush);}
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

void kui_edit_render_width(const uint8_t *text,size_t len,size_t left,size_t right,size_t caret,float x,float y,float w,float h,float scroll,float scroll_y,float size,float wrap_width,uint32_t fg,uint32_t sel,uint32_t cursor,int32_t focused){kui_edit_render_styled(text,len,NULL,0,left,right,caret,x,y,w,h,scroll,scroll_y,size,wrap_width,fg,sel,cursor,focused);}
void kui_edit_render_at(const uint8_t *text,size_t len,size_t left,size_t right,size_t caret,float x,float y,float w,float h,float scroll,float scroll_y,float size,uint32_t fg,uint32_t sel,uint32_t cursor,int32_t focused){
    kui_edit_render_width(text,len,left,right,caret,x,y,w,h,scroll,scroll_y,size,0,fg,sel,cursor,focused);
}
void kui_edit_render(const uint8_t *text,size_t len,size_t left,size_t right,size_t caret,float x,float y,float w,float h,float scroll,float size,uint32_t fg,uint32_t sel,uint32_t cursor,int32_t focused){
    kui_edit_render_at(text,len,left,right,caret,x,y,w,h,scroll,0,size,fg,sel,cursor,focused);
}
// Image resources are window-owner-thread confined. CPU pixels are retained so
// Direct2D bitmaps can be rebuilt after a device/target loss.
static void rgba_to_bgra(uint8_t *dst,const uint8_t *src,size_t len){
    for(size_t i=0;i<len;i+=4){
        unsigned a=src[i+3];
        dst[i]=(uint8_t)(((unsigned)src[i+2]*a+127)/255);
        dst[i+1]=(uint8_t)(((unsigned)src[i+1]*a+127)/255);
        dst[i+2]=(uint8_t)(((unsigned)src[i]*a+127)/255);
        dst[i+3]=(uint8_t)a;
    }
}
static int premultiplied_ok(const uint8_t *src,size_t len){
    for(size_t i=0;i<len;i+=4)if(src[i]>src[i+3]||src[i+1]>src[i+3]||src[i+2]>src[i+3])return 0;
    return 1;
}
static uint32_t image_create(uint32_t w,uint32_t h,const uint8_t *src,size_t len,int premultiplied){
    size_t bytes=0;int slot=image_slot(w,h,&bytes);
    if(slot<0||!src||len!=bytes||next_image_id==UINT32_MAX)return 0;
    if(premultiplied&&!premultiplied_ok(src,len))return 0;
    uint8_t *pixels=HeapAlloc(GetProcessHeap(),0,bytes);
    if(!pixels)return 0;
    if(premultiplied)memcpy(pixels,src,bytes);else rgba_to_bgra(pixels,src,bytes);
    return image_install(slot,w,h,pixels,bytes);
}
uint32_t kui_image_rgba(uint32_t w,uint32_t h,const uint8_t *src,size_t len){
    return image_create(w,h,src,len,0);
}
uint32_t kui_image_bgra_premultiplied(uint32_t w,uint32_t h,const uint8_t *src,size_t len){
    return image_create(w,h,src,len,1);
}
// Update CPU backing once between frames. Each target uploads the new revision
// lazily on first use; a failed copy discards its stale bitmap before retry.
static int image_update(uint32_t id,const uint8_t *src,size_t len,int premultiplied){
    if(!valid()||!no_active_draw()||!src)return 0;
    ImageSlot *s=image_find(id);
    if(!s||len!=s->bytes||s->revision==UINT64_MAX)return 0;
    if(premultiplied&&!premultiplied_ok(src,len))return 0;
    if(premultiplied)memcpy(s->pixels,src,len);else rgba_to_bgra(s->pixels,src,len);
    s->revision++;image_upload_stats.updates++;return 1;
}
int32_t kui_image_update_rgba(uint32_t id,const uint8_t *src,size_t len){return image_update(id,src,len,0);}
int32_t kui_image_update_bgra(uint32_t id,const uint8_t *src,size_t len){return image_update(id,src,len,1);}
KuiImageUploadStats kui_image_upload_stats(void){return valid()?image_upload_stats:(KuiImageUploadStats){0};}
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
int32_t kui_image_region(uint32_t id,float x,float y,float w,float h,float sx,float sy,float sw,float sh,float opacity,int32_t nearest){
    if(!valid()||!drawing||!geometry(x,y,w,h)||!geometry(sx,sy,sw,sh)||sx<0||sy<0||!isfinite(opacity)||opacity<0||opacity>1||(nearest!=0&&nearest!=1))return 0;
    ImageSlot *s=image_find(id);if(!s||sx+sw>s->width||sy+sh>s->height)return 0;
    if(suppressed||opacity==0)return 1;
    size_t index=(size_t)(s-images);
    ID2D1Bitmap **bm=&current->bitmaps[index];
    if(*bm&&current->bitmap_revision[index]!=s->revision){
        if(SUCCEEDED(ID2D1Bitmap_CopyFromMemory(*bm,NULL,s->pixels,s->width*4))){
            current->bitmap_revision[index]=s->revision;image_upload_stats.reuse_uploads++;
        }else{ID2D1Bitmap_Release(*bm);*bm=NULL;current->bitmap_revision[index]=0;image_upload_stats.upload_failures++;}
    }
    if(!*bm){
        D2D1_SIZE_U size={s->width,s->height};
        D2D1_BITMAP_PROPERTIES p={{DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED},96.f,96.f};
        if(FAILED(ID2D1HwndRenderTarget_CreateBitmap(target,size,s->pixels,s->width*4,&p,bm))){image_upload_stats.upload_failures++;return 0;}
        current->bitmap_revision[index]=s->revision;image_upload_stats.creations++;
    }
    D2D1_RECT_F dest=rect(x,y,w,h),source=rect(sx,sy,sw,sh);
    ID2D1HwndRenderTarget_DrawBitmap(target,*bm,&dest,opacity,nearest?D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR:D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,&source);
    return 1;
}
int32_t kui_image_draw(uint32_t id,float x,float y,float w,float h){
    ImageSlot *s=valid()?image_find(id):NULL;
    return s?kui_image_region(id,x,y,w,h,0,0,(float)s->width,(float)s->height,1,0):0;
}
