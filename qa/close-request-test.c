#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdio.h>
#include "../c.h"
enum {CLOSE_REQUEST=18,WINDOW_CLOSED=13};
#define CHECK(x,n) do{if(!(x)){fprintf(stderr,"close request QA %d: %s\n",n,#x);kui_close();return n;}}while(0)
static HWND own(const WCHAR *title){
    HWND h=FindWindowW(L"KovaUI.Window.01",title);DWORD pid=0;
    if(GetWindowThreadProcessId(h,&pid)!=GetCurrentThreadId()||pid!=GetCurrentProcessId())return NULL;
    return h;
}
static KuiEvent until(int kind,uint32_t window){
    // Tests synchronously enqueue close events before polling; other initial
    // paint/size events may be ahead, but no external input is synthesized.
    for(int i=0;i<32;i++){KuiEvent e=kui_next();
        if(e.kind==kind&&e.window==window)return e;
        if(e.kind==0||e.kind==CLOSE_REQUEST||e.kind==WINDOW_CLOSED)return e;
    }
    return (KuiEvent){0};
}
int main(void){
    uint32_t a=kui_window_open("KUI Close QA A",320,240),b=kui_window_open("KUI Close QA B",320,240);
    HWND ha=own(L"KUI Close QA A"),hb=own(L"KUI Close QA B");
    CHECK(a&&b&&ha&&hb,2);
    CHECK(kui_window_defer_close(a,1)&&kui_window_defer_close(b,1),3);
    CHECK(!kui_window_defer_close(0,1)&&!kui_window_defer_close(a,2)&&!kui_window_resolve_close(a,0,1),4);
    SendMessageW(ha,WM_CLOSE,0,0);SendMessageW(ha,WM_CLOSE,0,0);
    CHECK(IsWindow(ha)&&IsWindow(hb),5);
    KuiEvent first=until(CLOSE_REQUEST,a);CHECK(first.kind==CLOSE_REQUEST&&first.window==a&&first.value>0,6);
    uint32_t s=(uint32_t)first.value;
    CHECK(!kui_window_defer_close(a,0)&&!kui_window_resolve_close(b,s,1)&&!kui_window_resolve_close(a,s+1,1),7);
    SendMessageW(hb,WM_CLOSE,0,0);KuiEvent other=until(CLOSE_REQUEST,b);
    CHECK(other.kind==CLOSE_REQUEST&&other.window==b&&other.value>first.value,71);
    CHECK(!kui_window_resolve_close(b,s,1)&&!kui_window_resolve_close(a,(uint32_t)other.value,1),72);
    CHECK(kui_window_resolve_close(b,(uint32_t)other.value,0)&&IsWindow(hb),73);
    CHECK(kui_window_select(a),74);
    CHECK(kui_begin(0)&&!kui_window_resolve_close(a,s,1)&&kui_end()==1,8);
    CHECK(kui_window_resolve_close(a,s,0)&&IsWindow(ha)&&!kui_window_resolve_close(a,s,1),9);
    // Duplicate first close was coalesced. If it leaked, the serial check in
    // kui_next would drop it; a new request must use a distinct serial.
    SendMessageW(ha,WM_CLOSE,0,0);KuiEvent second=until(CLOSE_REQUEST,a);
    CHECK(second.kind==CLOSE_REQUEST&&second.window==a&&second.value>first.value,10);
    CHECK(!kui_window_resolve_close(a,s,1)&&IsWindow(ha),11);
    CHECK(kui_window_resolve_close(a,(uint32_t)second.value,1)&&!IsWindow(ha)&&IsWindow(hb),12);
    KuiEvent closed=until(WINDOW_CLOSED,a);CHECK(closed.kind==WINDOW_CLOSED&&closed.window==a,13);
    CHECK(!kui_window_resolve_close(a,(uint32_t)second.value,1),14);
    // Last-window cancellation leaves the native pump and render target alive.
    SendMessageW(hb,WM_CLOSE,0,0);KuiEvent last=until(CLOSE_REQUEST,b);
    CHECK(last.kind==CLOSE_REQUEST&&last.window==b&&kui_window_resolve_close(b,(uint32_t)last.value,0),15);
    CHECK(IsWindow(hb)&&kui_begin(0)&&kui_end()==1,16);
    // Programmatic close remains an intentional force-close and revokes the queued request.
    SendMessageW(hb,WM_CLOSE,0,0);CHECK(kui_window_close(b)&&!IsWindow(hb),17);
    CHECK(kui_next().kind==0,18);kui_close();
    // Default legacy behavior is unchanged.
    uint32_t legacy=kui_window_open("KUI Close QA Legacy",320,240);HWND hl=own(L"KUI Close QA Legacy");
    CHECK(legacy&&hl,19);SendMessageW(hl,WM_CLOSE,0,0);
    CHECK(!IsWindow(hl)&&kui_next().kind==0,20);kui_close();
    puts("Close request: coalescing, stale serial, wrong window, draw guard, cancel, accept, last window and legacy passed");
    return 0;
}
