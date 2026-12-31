#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include "../c.h"
#ifdef KUI_TEST_FAULTS
extern int32_t kui_test_recreate_on_end(void);
#endif
static HWND h;
static unsigned messages;
static LRESULT CALLBACK proc(HWND w,UINT m,WPARAM a,LPARAM b){
    if(m==WM_APP+1){messages++;return 42;}
    return DefWindowProcW(w,m,a,b);
}
static DWORD WINAPI foreign_thread(void *arg){
    return kui_host_attach((size_t)(uintptr_t)arg)?99:0;
}
#define CHECK(x,n) do{if(!(x)){fprintf(stderr,"host QA %d: %s\n",n,#x);kui_close();if(IsWindow(h))DestroyWindow(h);return n;}}while(0)
typedef struct Ink {int count,min_y,max_y,valid;} Ink;
static Ink ink(HDC dc,int x,int y,int w,int ht,int light,float scale){
    Ink i={0,100000,-1,0};
    int x0=(int)(x*scale),y0=(int)(y*scale),x1=(int)((x+w)*scale),y1=(int)((y+ht)*scale);
    for(int yy=y0;yy<y1;yy++)for(int xx=x0;xx<x1;xx++){
        COLORREF c=GetPixel(dc,xx,yy);if(c==CLR_INVALID)continue;
        i.valid++;
        int r=GetRValue(c),g=GetGValue(c),b=GetBValue(c);
        if((!light&&(r>120||g>120||b>120))||(light&&(r<135||g<135||b<135))){
            i.count++;if(yy<i.min_y)i.min_y=yy;if(yy>i.max_y)i.max_y=yy;
        }
    }
    return i;
}
static int pixels(int light){
    const uint8_t label[]={'a',0xc3,0xa7,0xc3,0xa3,'o',' ','g','y','p'};
    uint32_t bg=light?0xffffff:0,fg=light?0:0xffffff;
    if(!kui_begin(bg))return -1;
    kui_label(label,sizeof label,10,12,120,46,15,fg,1);
    kui_label(label,sizeof label,150,12,120,12,15,fg,1);
    if(!kui_label_centered(label,sizeof label,290,12,120,32,15,fg,1))return -1;
    // Fiducials below each sample detect externally occluded/invalid surface reads.
    kui_fill(10,63,10,10,0,0xff00ff);kui_fill(150,63,10,10,0,0xff00ff);kui_fill(290,63,10,10,0,0xff00ff);
    if(kui_end()!=1)return -1;
    Sleep(70);
    HDC dc=GetDC(h);if(!dc)return -1;
    float f=GetDpiForWindow(h)/96.f;int width=(int)(410*f+2),height=(int)(74*f+2);
    HDC snap=CreateCompatibleDC(dc);HBITMAP bm=snap?CreateCompatibleBitmap(dc,width,height):NULL;
    if(!snap||!bm){if(bm)DeleteObject(bm);if(snap)DeleteDC(snap);ReleaseDC(h,dc);return -1;}
    HGDIOBJ old_bm=SelectObject(snap,bm);
    BOOL copied=BitBlt(snap,0,0,width,height,dc,0,0,SRCCOPY);
    ReleaseDC(h,dc);
    COLORREF magenta=RGB(255,0,255);
    int valid=copied&&GetPixel(snap,(int)(15*f),(int)(68*f))==magenta&&GetPixel(snap,(int)(155*f),(int)(68*f))==magenta&&GetPixel(snap,(int)(295*f),(int)(68*f))==magenta;
    Ink reference={0},old={0},fixed={0};
    if(valid){reference=ink(snap,10,12,120,46,light,f);old=ink(snap,150,12,120,46,light,f);fixed=ink(snap,290,12,120,46,light,f);}
    SelectObject(snap,old_bm);DeleteObject(bm);DeleteDC(snap);
    if(!valid)return 0;
    if(!reference.count||!fixed.count||!reference.valid)return -1;
    int ra=reference.max_y-reference.min_y+1,oa=old.count?old.max_y-old.min_y+1:0,fa=fixed.max_y-fixed.min_y+1;
    printf("%s label glyph spans: reference %d, old %d, centered %d; pixels %d/%d/%d\n",light?"light":"dark",ra,oa,fa,reference.count,old.count,fixed.count);
    if(ra<oa||fa<ra-1||fixed.count<reference.count*85/100)return -1;
    return 1;
}
int main(void){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WNDCLASSW cls={0};cls.lpfnWndProc=proc;cls.hInstance=GetModuleHandleW(NULL);cls.lpszClassName=L"KovaUI.Host.QA";
    CHECK(RegisterClassW(&cls),2);
    h=CreateWindowExW(0,cls.lpszClassName,L"Owner window",WS_OVERLAPPEDWINDOW,40,40,850,400,NULL,NULL,cls.hInstance,NULL);
    CHECK(h,3);
    LONG_PTR wp=GetWindowLongPtrW(h,GWLP_WNDPROC);
    CHECK(!kui_host_attach(0)&&!kui_host_attach(1),4);
    HANDLE t=CreateThread(NULL,0,foreign_thread,h,0,NULL);CHECK(t,5);
    WaitForSingleObject(t,INFINITE);DWORD tr=1;GetExitCodeThread(t,&tr);CloseHandle(t);CHECK(tr==0,6);
    HWND layered=CreateWindowExW(WS_EX_LAYERED,cls.lpszClassName,L"Layered",WS_OVERLAPPEDWINDOW,0,0,200,180,NULL,NULL,cls.hInstance,NULL);
    CHECK(layered&&!kui_host_attach((size_t)(uintptr_t)layered),7);DestroyWindow(layered);
    ShowWindow(h,SW_SHOWNOACTIVATE);UpdateWindow(h);
    CHECK(kui_host_attach((size_t)(uintptr_t)h),8);
    CHECK(!kui_host_attach((size_t)(uintptr_t)h)&&!kui_open("Unexpected",320,240),9);
    uint32_t id=kui_window_current();CHECK(id&&kui_resource_stats().windows==1&&kui_resource_stats().targets==1,10);
    CHECK(!kui_window_close(id)&&!kui_window_select(id)&&!kui_schedule_frame(50)&&!kui_title("Modified")&&!kui_menu_add("A","B",1),11);
    uint8_t buf[8];CHECK(kui_choose_file(0,NULL,0,(const uint8_t*)"txt",3,buf,sizeof buf)==-1,12);
    CHECK(!kui_clipboard_write((const uint8_t*)"x",1)&&kui_clipboard_read(buf,sizeof buf)==-1,13);
    CHECK(kui_next().kind==0&&SendMessageW(h,WM_APP+1,0,0)==42&&messages==1,14);
    CHECK(kui_begin(0)&&!kui_host_detach(),15);
    kui_close();CHECK(kui_window_current()==id&&kui_end()==1,16);
    int dark=pixels(0),light=pixels(1);CHECK(dark>=0&&light>=0,17);
    if(!dark||!light)puts("Pixel capture unavailable in one theme; geometry and actual EndDraw tested");
    SetWindowPos(h,NULL,0,0,970,490,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    CHECK(kui_begin(0)&&kui_end()==1&&kui_resource_stats().resize_calls>=1,18);
    CHECK(kui_test_recreate_on_end()&&kui_begin(0)&&kui_end()==0,19);
    CHECK(kui_resource_stats().targets==0&&kui_begin(0)&&kui_end()==1,20);
    CHECK(kui_host_detach()&&IsWindow(h)&&GetWindowLongPtrW(h,GWLP_WNDPROC)==wp,21);
    WCHAR name[64];GetWindowTextW(h,name,64);CHECK(!lstrcmpW(name,L"Owner window")&&SendMessageW(h,WM_APP+1,0,0)==42,22);
    CHECK(kui_resource_stats().windows==0&&kui_resource_stats().targets==0,23);
    for(int i=0;i<5;i++){
        CHECK(kui_host_attach((size_t)(uintptr_t)h)&&kui_begin(0)&&kui_end()==1&&kui_host_detach()&&IsWindow(h),24);
    }
    CHECK(kui_host_attach((size_t)(uintptr_t)h),25);
    DestroyWindow(h);CHECK(!kui_begin(0)&&!kui_window_current()&&kui_host_detach(),26);h=NULL;
    CHECK(kui_open("Owned after host",320,240)&&kui_begin(0)&&kui_end()==1,27);kui_close();
    CHECK(!kui_resource_stats().windows&&!kui_resource_stats().targets,28);
    puts("Host ownership, resize, target recovery, repeated detach, dead HWND and native mode passed");
    return 0;
}
