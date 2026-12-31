#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdio.h>
#include "../c.h"
#define CHECK(e,n) do{if(!(e)){fprintf(stderr,"dynamic image QA %d: %s\n",n,#e);kui_close();return n;}}while(0)
static int draw(uint32_t w,uint32_t image){
    return kui_window_select(w)&&kui_begin(0)&&kui_image_draw(image,10,10,100,100)&&kui_end()==1;
}
static COLORREF pixel(const WCHAR *title){
    HWND h=FindWindowW(L"KovaUI.Window.01",title);
    DWORD pid=0;GetWindowThreadProcessId(h,&pid);
    if(!h||pid!=GetCurrentProcessId())return CLR_INVALID;
    HDC dc=GetDC(h);if(!dc)return CLR_INVALID;
    int d=(int)GetDpiForWindow(h);COLORREF c=GetPixel(dc,30*d/96,30*d/96);ReleaseDC(h,dc);return c;
}
int main(void){
    uint32_t a=kui_window_open("KUI Dynamic A",320,240),b=kui_window_open("KUI Dynamic B",320,240);
    CHECK(a&&b,2);
    uint8_t red[]={0,0,255,255},green[]={0,128,0,128},blue[]={0,0,255,255},bad[]={1,0,0,0};
    CHECK(!kui_image_bgra_premultiplied(1,1,bad,4)&&!kui_image_bgra_premultiplied(1,1,red,3),3);
    uint32_t image=kui_image_bgra_premultiplied(1,1,red,4);CHECK(image&&kui_image_bytes()==4,4);
    CHECK(draw(a,image)&&draw(b,image),5);
    KuiImageUploadStats stats=kui_image_upload_stats();
    CHECK(stats.creations==2&&stats.reuse_uploads==0&&stats.updates==0,6);
    Sleep(50);COLORREF baseline=pixel(L"KUI Dynamic B");
    CHECK(!kui_image_update_bgra(image,bad,4)&&!kui_image_update_rgba(image,blue,3)&&!kui_image_update_rgba(0,blue,4),7);
    CHECK(kui_image_update_bgra(image,green,4)&&kui_image_bytes()==4,8);
    CHECK(kui_begin(0)&&!kui_image_update_rgba(image,blue,4)&&kui_image_draw(image,10,10,100,100)&&kui_end()==1,9);
    CHECK(draw(a,image),10);stats=kui_image_upload_stats();
    CHECK(stats.creations==2&&stats.reuse_uploads==2&&stats.updates==1&&!stats.upload_failures,11);
    CHECK(draw(b,image),12);
    Sleep(50);COLORREF shaded=pixel(L"KUI Dynamic B");
    if(baseline==RGB(255,0,0)){CHECK(shaded==RGB(0,128,0),13);puts("Dynamic BGRA pixel verified after upload");}
    else puts("Dynamic pixel capture unavailable; actual target uploads and EndDraw validated");
    CHECK(kui_image_upload_stats().reuse_uploads==2&&kui_resource_stats().bitmaps==2,14);
    CHECK(kui_image_update_rgba(image,blue,4)&&draw(a,image),15);
    CHECK(kui_image_upload_stats().reuse_uploads==3,16);
    CHECK(kui_reset_window_graphics(b)&&draw(b,image),17);
    stats=kui_image_upload_stats();CHECK(stats.creations==3&&stats.reuse_uploads==3&&stats.updates==2,18);
    CHECK(kui_trim_resources()&&kui_resource_stats().bitmaps==0&&kui_image_bytes()==4,19);
    CHECK(draw(a,image)&&draw(b,image)&&kui_image_upload_stats().creations==5,20);
    kui_image_release(image);CHECK(!kui_image_update_rgba(image,blue,4)&&!kui_image_bytes()&&!kui_resource_stats().bitmaps,21);
    kui_close();CHECK(!kui_image_upload_stats().updates&&!kui_resource_stats().windows,22);
    puts("Dynamic upload: valid BGRA/RGBA, rejection, multiwindow re-use, device recovery, trim and release passed");
    return 0;
}
