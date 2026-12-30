#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include "../c.h"

// This symbol exists only in the dedicated KUI_TEST_FAULTS build.
extern int32_t kui_test_recreate_on_end(void);
static int draw_with(uint32_t window,uint32_t image,int expected){
    if(!kui_window_select(window)||!kui_begin(0x101419))return 0;
    kui_label((const uint8_t*)"Recovery",8,10,10,120,25,14,0xffffff,0);
    if(!kui_image_draw(image,10,40,100,60))return 0;
    return kui_end()==expected;
}
static HWND own_window(const WCHAR *name){
    HWND h=FindWindowW(L"KovaUI.Window.01",name);DWORD pid=0;
    GetWindowThreadProcessId(h,&pid);return pid==GetCurrentProcessId()?h:NULL;
}
#define CHECK(expr,n) do{if(!(expr)){fprintf(stderr,"failure %d: %s\n",n,#expr);kui_close();return n;}}while(0)
int main(void){
    uint32_t a=kui_window_open("KovaUI Recovery QA A",420,300);
    uint32_t b=kui_window_open("KovaUI Recovery QA B",420,300);
    CHECK(a&&b&&a!=b,2);
    uint8_t pixels[16]={255,10,30,255,0,255,10,255,30,10,255,255,255,255,255,255};
    uint32_t image=kui_image_rgba(2,2,pixels,sizeof pixels);
    CHECK(image&&draw_with(a,image,1)&&draw_with(b,image,1),3);
    KuiResourceStats s=kui_resource_stats();
    CHECK(s.windows==2&&s.targets==2&&s.bitmaps==2&&s.images==1&&s.image_cpu_bytes==16&&s.image_gpu_bytes==32,4);
    CHECK(kui_begin(0)&&!kui_trim_resources()&&!kui_reset_window_graphics(a)&&kui_end()==1,5);
    CHECK(kui_trim_resources(),6);
    s=kui_resource_stats();CHECK(s.targets==2&&s.bitmaps==0&&s.images==1&&s.image_cpu_bytes==16&&s.image_gpu_bytes==0&&s.fonts==0&&s.layouts==0&&s.trim_calls==1,7);
    CHECK(draw_with(a,image,1)&&draw_with(b,image,1),8);
    HWND ha=own_window(L"KovaUI Recovery QA A"),hb=own_window(L"KovaUI Recovery QA B");
    CHECK(ha&&hb,9);
    RECT rect={0};CHECK(GetClientRect(ha,&rect),10);
    s=kui_resource_stats();uint64_t skipped=s.resize_skips,calls=s.resize_calls;
    SendMessageW(ha,WM_SIZE,SIZE_RESTORED,MAKELPARAM(rect.right,rect.bottom));
    s=kui_resource_stats();CHECK(s.resize_skips==skipped+1&&s.resize_calls==calls,11);
    CHECK(SetWindowPos(ha,NULL,0,0,480,340,SWP_NOZORDER|SWP_NOMOVE|SWP_NOACTIVATE),12);
    s=kui_resource_stats();CHECK(s.resize_calls>calls,13);
    CHECK(draw_with(a,image,1),14);
    // Queue a paint then minimize. The stale DRAW must never reach the client.
    InvalidateRect(hb,NULL,FALSE);UpdateWindow(hb);
    ShowWindow(hb,SW_MINIMIZE);
    CHECK(IsIconic(hb),15);
    s=kui_resource_stats();CHECK(s.targets==1&&s.bitmaps==1&&s.minimized_releases>=1&&s.image_cpu_bytes==16,16);
    PostMessageW(ha,WM_KEYDOWN,VK_F8,0);
    int received=0;
    for(int i=0;i<32;i++){
        KuiEvent e=kui_next();
        CHECK(e.kind!=0&&!(e.kind==1&&e.window==b),17);
        if(e.kind==3&&e.window==a&&e.value==VK_F8){received=1;break;}
    }
    CHECK(received,18);
    ShowWindow(hb,SW_RESTORE);CHECK(!IsIconic(hb)&&draw_with(b,image,1),19);
    s=kui_resource_stats();CHECK(s.targets==2&&s.bitmaps==2,20);
    CHECK(kui_reset_window_graphics(a),21);
    s=kui_resource_stats();CHECK(s.targets==1&&s.bitmaps==1&&s.explicit_resets==1&&s.image_cpu_bytes==16,22);
    CHECK(draw_with(a,image,1),23);
    CHECK(kui_window_select(a),24);
    int frame=kui_frames();
    CHECK(kui_test_recreate_on_end()&&draw_with(a,image,0),25);
    s=kui_resource_stats();CHECK(s.target_losses==1&&s.targets==1&&s.bitmaps==1&&s.image_cpu_bytes==16&&kui_frames()==frame,26);
    CHECK(draw_with(a,image,1)&&kui_frames()==frame+1,27);
    s=kui_resource_stats();CHECK(s.targets==2&&s.bitmaps==2&&s.target_creations>=5,28);
    CHECK(kui_window_close(b)&&!kui_reset_window_graphics(b),29);
    s=kui_resource_stats();CHECK(s.windows==1&&s.targets==1&&s.bitmaps==1&&s.images==1,30);
    CHECK(draw_with(a,image,1),31);
    printf("recovery: targets_created=%llu losses_injected=%llu resize_skips=%llu resize_calls=%llu minimized=%llu trims=%llu\n",(unsigned long long)s.target_creations,(unsigned long long)s.target_losses,(unsigned long long)s.resize_skips,(unsigned long long)s.resize_calls,(unsigned long long)s.minimized_releases,(unsigned long long)s.trim_calls);
    kui_close();s=kui_resource_stats();CHECK(!s.windows&&!s.targets&&!s.images&&!s.layouts&&!s.bitmaps,32);
    CHECK(kui_open("KovaUI Recovery QA reopened",320,240)&&!kui_image_width(image),33);
    kui_close();puts("Recovery QA passed");return 0;
}
