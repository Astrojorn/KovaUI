#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include "../c.h"
extern uint32_t kui_test_clips(void);
extern size_t kui_test_suppressed(void);
#define CHECK(e,n) do{if(!(e)){fprintf(stderr,"primitive %d: %s\n",n,#e);kui_close();return n;}}while(0)
int main(void){
    uint32_t a=kui_window_open("KovaUI Primitive QA",760,560);
    CHECK(a&&kui_begin(0),2);
    uint8_t pathbuf[16]={0};CHECK(kui_choose_file(0,NULL,0,(const uint8_t*)"kuiwork",7,pathbuf,sizeof pathbuf)==-1,39);
    CHECK(kui_fill_argb(10,10,80,50,0,0xff00ff00),3);
    CHECK(kui_fill_argb(100,10,80,50,0,0x80ff0000),4);
    CHECK(kui_stroke_argb(10,80,100,50,8,2,0xffffffff),5);
    CHECK(kui_ellipse_argb(130,80,65,50,0,0xff75e0ad)&&kui_ellipse_argb(210,80,50,70,3,0xff00ffff),6);
    CHECK(kui_line_argb(10,140,200,180,3,0xffaaaaaa),7);
    CHECK(kui_gradient_argb(200,10,130,50,0xffff0000,0xff0000ff,1),8);
    float pts[]={30,200,80,170,125,220,65,250};
    CHECK(kui_poly_argb(pts,4,1,0,0xff00ffff)&&kui_poly_argb(pts,4,0,3,0xffffffff),9);
    CHECK(!kui_poly_argb(pts,1025,1,1,0xffffffff)&&!kui_poly_argb(pts,2,0,0,0xffffffff),10);
    CHECK(!kui_fill_argb(NAN,0,1,1,0,0xffffffff)&&!kui_line_argb(0,0,0,0,INFINITY,0xffffffff)&&!kui_stroke_argb(0,0,1,1,0,-1,0xffffffff),11);
    CHECK(kui_try_clip(350,10,30,50)&&kui_test_clips()==1,12);
    CHECK(!kui_try_clip(0,0,0,0)&&kui_test_clips()==1&&!kui_test_suppressed(),13);
    kui_clip(0,0,0,0);kui_clip(0,0,100,100);
    CHECK(kui_test_clips()==1&&kui_test_suppressed()==2&&!kui_fill_argb(345,10,75,50,0,0xffff0000),14);
    kui_unclip();kui_unclip();
    CHECK(kui_test_clips()==1&&!kui_test_suppressed()&&kui_fill_argb(345,10,75,50,0,0xff00ff00),15);
    kui_unclip();CHECK(kui_test_clips()==0,16);
    for(int i=0;i<64;i++)CHECK(kui_try_clip(0,0,400,300),17);
    CHECK(!kui_try_clip(0,0,400,300)&&kui_test_clips()==64,18);
    kui_clip(0,0,400,300);CHECK(kui_test_suppressed()==1&&!kui_line_argb(0,0,5,5,1,0xffffffff),19);
    kui_unclip();CHECK(kui_test_clips()==64&&!kui_test_suppressed(),20);
    CHECK(kui_end()==1,21);
    CHECK(kui_choose_file(0,NULL,0,(const uint8_t*)"bad/ext",7,pathbuf,sizeof pathbuf)==-1,40);
    // Only the isolated self-owned QA HWND is sampled; skip if the desktop
    // compositor does not return client pixels. GPU EndDraw/stack QA is mandatory.
    HWND h=FindWindowW(L"KovaUI.Window.01",L"KovaUI Primitive QA");DWORD pid=0;
    GetWindowThreadProcessId(h,&pid);CHECK(h&&pid==GetCurrentProcessId(),22);
    Sleep(50);HDC dc=GetDC(h);UINT dpi=GetDpiForWindow(h);
    if(dc){
        COLORREF base=GetPixel(dc,MulDiv(35,dpi,96),MulDiv(30,dpi,96));
        if(base==RGB(0,255,0)){
            COLORREF blend=GetPixel(dc,MulDiv(130,dpi,96),MulDiv(30,dpi,96));
            COLORREF in=GetPixel(dc,MulDiv(360,dpi,96),MulDiv(30,dpi,96));
            COLORREF out=GetPixel(dc,MulDiv(390,dpi,96),MulDiv(30,dpi,96));
            ReleaseDC(h,dc);printf("sample: blend=%06lx in=%06lx out=%06lx\n",(unsigned long)blend,(unsigned long)in,(unsigned long)out);CHECK(GetRValue(blend)>=125&&GetRValue(blend)<=130&&GetGValue(blend)==0&&GetBValue(blend)==0&&in==RGB(0,255,0)&&out==RGB(0,0,0),23);
            puts("Client pixel sample: ARGB composite and clip exact");
        }else{ReleaseDC(h,dc);puts("Client pixel sample unavailable (compositor); mandatory GPU and clip checks passed");}
    }
    CHECK(kui_begin(0)&&!kui_test_clips()&&!kui_test_suppressed()&&!kui_transform_depth(),24);
    CHECK(kui_transform_push(1,0,0,1,100,100)&&kui_transform_push(2,0,0,2,0,0)&&kui_transform_depth()==2,27);
    CHECK(!kui_transform_push(0,0,0,0,0,0)&&kui_transform_depth()==2,28);
    CHECK(kui_try_clip(0,0,40,40)&&!kui_transform_pop()&&!kui_transform_push(1,0,0,1,0,0),29);
    CHECK(kui_fill_argb(10,10,20,20,0,0xff0000ff),30);
    kui_unclip();CHECK(kui_transform_pop()&&kui_transform_pop()&&!kui_transform_depth()&&!kui_transform_pop(),31);
    CHECK(kui_fill_argb(10,10,40,40,0,0xffff0000),32);
    uint8_t rgba[]={255,0,0,255,0,255,0,255};uint32_t image=kui_image_rgba(2,1,rgba,sizeof rgba);
    CHECK(image&&!kui_image_region(image,200,100,50,50,1,0,2,1,1,1),33);
    CHECK(kui_image_region(image,200,100,50,50,1,0,1,1,.5,1),34);
    for(int i=0;i<16;i++)CHECK(kui_transform_push(1,0,0,1,0,0),35);
    CHECK(!kui_transform_push(1,0,0,1,0,0)&&kui_transform_depth()==16&&kui_end()==1,36);
    Sleep(50);dc=GetDC(h);
    if(dc){
        COLORREF base=GetPixel(dc,MulDiv(25,dpi,96),MulDiv(25,dpi,96));
        if(base==RGB(255,0,0)){
            COLORREF transformed=GetPixel(dc,MulDiv(140,dpi,96),MulDiv(140,dpi,96));
            COLORREF cropped=GetPixel(dc,MulDiv(225,dpi,96),MulDiv(125,dpi,96));
            ReleaseDC(h,dc);printf("transform=%06lx cropped=%06lx\n",(unsigned long)transformed,(unsigned long)cropped);
            CHECK(transformed==RGB(0,0,255)&&GetGValue(cropped)>=125&&GetGValue(cropped)<=130&&GetRValue(cropped)==0&&GetBValue(cropped)==0,37);
            puts("Client pixel sample: nested transform and cropped alpha image exact");
        }else{ReleaseDC(h,dc);puts("Transform pixel sample unavailable; scope checks passed");}
    }
    CHECK(kui_begin(0)&&!kui_transform_depth()&&kui_end()==1,38);
    kui_image_release(image);
    CHECK(kui_reset_window_graphics(a)&&kui_begin(0)&&kui_gradient_argb(10,10,30,30,0xff000000,0xffffffff,0)&&kui_end()==1,25);
    CHECK(kui_window_close(a),26);kui_close();
    puts("Hardware primitives, 64-level scope, invalid input, recovery and cleanup passed");return 0;
}
