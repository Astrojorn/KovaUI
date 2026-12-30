#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include "../c.h"
static HANDLE stop;
static HWND marker;
static DWORD WINAPI watchdog(void *unused){
    (void)unused;
    if(WaitForSingleObject(stop,2000)==WAIT_TIMEOUT)PostMessageW(marker,WM_KEYDOWN,VK_F9,0);
    return 0;
}
#define CHECK(x,n) do{if(!(x)){fprintf(stderr,"frame scheduler failure %d: %s\n",n,#x);result=n;goto done;}}while(0)
int main(void){
    int result=1;HANDLE thread=NULL;
    uint32_t a=kui_window_open("KUI frame timer A",320,240),b=kui_window_open("KUI frame timer B",320,240);
    CHECK(a&&b,2);
    marker=FindWindowW(L"KovaUI.Window.01",L"KUI frame timer A");DWORD pid=0;GetWindowThreadProcessId(marker,&pid);
    CHECK(marker&&pid==GetCurrentProcessId(),3);
    HWND hb=FindWindowW(L"KovaUI.Window.01",L"KUI frame timer B");pid=0;GetWindowThreadProcessId(hb,&pid);CHECK(hb&&pid==GetCurrentProcessId(),4);
    // Synchronously validate pending startup paints, then consume queued DRAW
    // events before the posted sentinel.
    UpdateWindow(marker);UpdateWindow(hb);PostMessageW(marker,WM_KEYDOWN,VK_F8,0);
    int cleared=0;
    for(int i=0;i<32;i++){KuiEvent e=kui_next();if(e.kind==3&&e.value==VK_F8){cleared=1;break;}}
    CHECK(cleared,5);
    CHECK(kui_window_select(a)&&!kui_frame_scheduled()&&!kui_schedule_frame(60001),6);
    CHECK(kui_schedule_frame(35)&&kui_frame_scheduled(),7);
    ULONGLONG start=GetTickCount64();
    CHECK(kui_schedule_frame(120)&&kui_frame_scheduled(),8);
    CHECK(kui_window_select(b)&&!kui_frame_scheduled()&&kui_schedule_frame(45),9);
    stop=CreateEventW(NULL,TRUE,FALSE,NULL);CHECK(stop,10);
    thread=CreateThread(NULL,0,watchdog,NULL,0,NULL);CHECK(thread,11);
    ULONGLONG ta=0,tb=0;
    for(int i=0;i<32&&(!ta||!tb);i++){
        KuiEvent e=kui_next();CHECK(e.kind!=0&&!(e.kind==3&&e.value==VK_F9),12);
        if(e.kind==1&&e.window==a){ta=GetTickCount64()-start;CHECK(!kui_frame_scheduled()&&kui_take_frame_tick()&&!kui_take_frame_tick(),13);}
        if(e.kind==1&&e.window==b){tb=GetTickCount64()-start;CHECK(!kui_frame_scheduled()&&kui_take_frame_tick()&&!kui_take_frame_tick(),14);}
    }
    CHECK(ta>=100&&tb>=25&&ta<2000&&tb<2000,15);
    CHECK(kui_window_select(a)&&kui_schedule_frame(500)&&kui_cancel_scheduled_frame()&&!kui_frame_scheduled()&&!kui_take_frame_tick(),16);
    CHECK(kui_begin(0)&&!kui_schedule_frame(20)&&!kui_cancel_scheduled_frame()&&kui_end()==1,17);
    CHECK(kui_window_select(b)&&kui_schedule_frame(500),18);
    ShowWindow(hb,SW_MINIMIZE);CHECK(IsIconic(hb)&&!kui_frame_scheduled()&&!kui_schedule_frame(30),19);
    ShowWindow(hb,SW_RESTORE);CHECK(!IsIconic(hb)&&kui_schedule_frame(0)&&!kui_frame_scheduled()&&!kui_take_frame_tick(),20);
    CHECK(kui_schedule_frame(300)&&kui_window_close(b)&&kui_window_select(a)&&!kui_frame_scheduled(),21);
    printf("frame scheduler: A=%llu ms B=%llu ms; replacement, cancellation, minimize, close passed\n",(unsigned long long)ta,(unsigned long long)tb);
    result=0;
done:
    if(stop)SetEvent(stop);
    if(thread){WaitForSingleObject(thread,2500);CloseHandle(thread);}
    if(stop)CloseHandle(stop);
    kui_close();return result;
}
