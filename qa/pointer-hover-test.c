// Native owned-window fixture; all synthetic messages target its own HWNDs.
// No real cursor movement, external windows, workspaces, global input hooks or polling.
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdio.h>
#include <math.h>
#include "../c.h"
enum { DRAW=1, CLICK=2, KEY=3, DOWN=9, MOVE=10, UP=11, CANCEL=12, CLOSED=13, HOVER=19, LEAVE=20 };
#define CHECK(x,n) do{if(!(x)){fprintf(stderr,"pointer hover QA %d: %s\n",n,#x);result=n;goto done;}}while(0)
typedef struct Batch {KuiEvent e[32];unsigned n,draws;int ok;} Batch;
static HWND own(const WCHAR *title){
    HWND h=FindWindowW(L"KovaUI.Window.01",title);DWORD pid=0;
    if(!h||GetWindowThreadProcessId(h,&pid)!=GetCurrentThreadId()||pid!=GetCurrentProcessId())return NULL;
    return h;
}
static void mouse(HWND h,UINT msg,WPARAM buttons,int x,int y){SendMessageW(h,msg,buttons,MAKELPARAM(x,y));}
static void remove_os_leave(HWND h){MSG m;while(PeekMessageW(&m,h,WM_MOUSELEAVE,WM_MOUSELEAVE,PM_REMOVE)){} }
static Batch drain(HWND marker){
    Batch b={0};SendMessageW(marker,WM_KEYDOWN,VK_F24,0);
    for(unsigned i=0;i<512;i++){
        KuiEvent e=kui_next();
        if(e.kind==KEY&&e.value==VK_F24){b.ok=1;break;}
        if(!e.kind)return b;
        if(e.kind==DRAW){b.draws++;continue;}
        if(b.n>=32)return b;
        b.e[b.n++]=e;
    }
    return b;
}
static int pos(KuiEvent e,int kind,uint32_t id,int x,int y,float scale){return e.kind==kind&&e.window==id&&fabsf(e.x-x*96.f/scale)<.01f&&fabsf(e.y-y*96.f/scale)<.01f;}
static DWORD WINAPI wake(void *arg){Sleep(750);PostMessageW((HWND)arg,WM_KEYDOWN,VK_F23,0);return 0;}
static unsigned long long cpu_ticks(void){FILETIME c,e,k,u;GetProcessTimes(GetCurrentProcess(),&c,&e,&k,&u);ULARGE_INTEGER a={.LowPart=k.dwLowDateTime,.HighPart=k.dwHighDateTime},b={.LowPart=u.dwLowDateTime,.HighPart=u.dwHighDateTime};return a.QuadPart+b.QuadPart;}
int main(void){
    int result=1;HANDLE thread=NULL;uint32_t a=kui_window_open("KUI hover QA A",420,300),b=kui_window_open("KUI hover QA B",420,300);
    HWND ha=own(L"KUI hover QA A"),hb=own(L"KUI hover QA B");
    CHECK(a&&b&&ha&&hb,2);
    float da=(float)GetDpiForWindow(ha),db=(float)GetDpiForWindow(hb);CHECK(da>0&&db>0,3);
    UpdateWindow(ha);UpdateWindow(hb);Batch out=drain(ha);CHECK(out.ok&&out.n==0,4);
    CHECK(!kui_window_pointer_hover(0,1)&&!kui_window_pointer_hover(a,2),5);
    mouse(ha,WM_MOUSEMOVE,0,21,31);mouse(hb,WM_MOUSEMOVE,0,40,50);SendMessageW(ha,WM_MOUSELEAVE,0,0);
    out=drain(ha);CHECK(out.ok&&out.n==0,6);
    CHECK(kui_window_pointer_hover(a,1)&&kui_window_select(a)&&kui_begin(0)&&!kui_window_pointer_hover(a,0)&&kui_end()==1,7);
    ValidateRect(ha,NULL);ValidateRect(hb,NULL);
    mouse(ha,WM_MOUSEMOVE,0,21,31);mouse(hb,WM_MOUSEMOVE,0,40,50);
    // TrackMouseEvent either registers leave tracking (pointer over fixture), or
    // immediately posts a genuine WM_MOUSELEAVE (pointer elsewhere). Probe both
    // without moving the user's cursor. Remove that message after verification
    // so subsequent deterministic synchronous fixture messages do not race it.
    TRACKMOUSEEVENT q={sizeof q,TME_QUERY,ha,0};BOOL queried=TrackMouseEvent(&q);MSG m;
    int registered=queried&&(q.dwFlags&TME_LEAVE)&&q.hwndTrack==ha;
    int actual_leave=PeekMessageW(&m,ha,WM_MOUSELEAVE,WM_MOUSELEAVE,PM_REMOVE)!=0;
    CHECK(registered||actual_leave,8);
    CHECK(!GetUpdateRect(ha,NULL,FALSE),9);out=drain(ha);
    CHECK(out.ok&&out.n==1&&pos(out.e[0],HOVER,a,21,31,da)&&out.draws==0,10);
    for(int i=0;i<100;i++)mouse(ha,WM_MOUSEMOVE,0,21,31);
    out=drain(ha);CHECK(out.ok&&out.n==0&&out.draws==0,11);
    for(int i=0;i<4000;i++)mouse(ha,WM_MOUSEMOVE,0,30+i%100,60+i%50);
    out=drain(ha);CHECK(out.ok&&out.n==1&&pos(out.e[0],HOVER,a,129,109,da)&&out.draws==0,12);
    SendMessageW(ha,WM_MOUSELEAVE,0,0);SendMessageW(ha,WM_MOUSELEAVE,0,0);
    out=drain(ha);CHECK(out.ok&&out.n==1&&pos(out.e[0],LEAVE,a,129,109,da),13);
    mouse(ha,WM_MOUSEMOVE,0,21,31);remove_os_leave(ha);out=drain(ha);CHECK(out.ok&&out.n==1&&out.e[0].kind==HOVER,14);
    mouse(ha,WM_LBUTTONDOWN,MK_LBUTTON,21,31);mouse(ha,WM_MOUSEMOVE,MK_LBUTTON,35,46);
    out=drain(ha);CHECK(out.ok&&out.n==3&&out.e[0].kind==LEAVE&&pos(out.e[1],DOWN,a,21,31,da)&&out.e[1].value==1&&pos(out.e[2],MOVE,a,35,46,da)&&out.e[2].value==1,15);
    mouse(ha,WM_LBUTTONUP,0,35,46);remove_os_leave(ha);out=drain(ha);
    CHECK(out.ok&&out.n==2&&pos(out.e[0],CLICK,a,35,46,da)&&pos(out.e[1],HOVER,a,35,46,da),16);
    // Drag release outside preserves legacy CLICK, but cannot create passive hover.
    mouse(ha,WM_LBUTTONDOWN,MK_LBUTTON,35,46);mouse(ha,WM_MOUSEMOVE,MK_LBUTTON,-20,-30);mouse(ha,WM_LBUTTONUP,0,-20,-30);
    out=drain(ha);CHECK(out.ok&&out.n==4&&out.e[0].kind==LEAVE&&out.e[1].kind==DOWN&&pos(out.e[2],MOVE,a,-20,-30,da)&&pos(out.e[3],CLICK,a,-20,-30,da),161);
    mouse(ha,WM_MOUSEMOVE,0,36,47);remove_os_leave(ha);out=drain(ha);CHECK(out.ok&&out.n==1&&out.e[0].kind==HOVER,162);
    mouse(ha,WM_LBUTTONDOWN,MK_LBUTTON,36,47);SendMessageW(ha,WM_CANCELMODE,0,0);out=drain(ha);
    CHECK(out.ok&&out.n==3&&out.e[0].kind==LEAVE&&out.e[1].kind==DOWN&&out.e[2].kind==CANCEL,163);
    mouse(ha,WM_MOUSEMOVE,0,38,49);remove_os_leave(ha);out=drain(ha);CHECK(out.ok&&out.n==1&&out.e[0].kind==HOVER,164);
    SendMessageW(ha,WM_KILLFOCUS,0,0);out=drain(ha);CHECK(out.ok&&out.n==1&&out.e[0].kind==LEAVE,17);
    mouse(ha,WM_MOUSEMOVE,0,31,40);remove_os_leave(ha);out=drain(ha);CHECK(out.ok&&out.n==1&&out.e[0].kind==HOVER,18);
    ShowWindow(ha,SW_HIDE);out=drain(hb);CHECK(out.ok&&out.n==1&&out.e[0].kind==LEAVE&&out.e[0].window==a,19);
    mouse(ha,WM_MOUSEMOVE,0,40,50);out=drain(hb);CHECK(out.ok&&out.n==0,20);
    ShowWindow(ha,SW_SHOWNOACTIVATE);UpdateWindow(ha);out=drain(hb);CHECK(out.ok&&out.n==0,21);
    // Revocation removes a previously queued but unconsumed position, retaining leave.
    mouse(ha,WM_MOUSEMOVE,0,55,65);remove_os_leave(ha);CHECK(kui_window_select(b)&&kui_window_pointer_hover(a,0)&&kui_window_current()==b,22);
    out=drain(hb);CHECK(out.ok&&out.n==1&&pos(out.e[0],LEAVE,a,55,65,da),23);
    CHECK(kui_window_pointer_hover(b,1),24);
    mouse(ha,WM_MOUSEMOVE,0,60,70);mouse(hb,WM_MOUSEMOVE,MK_RBUTTON,62,72);out=drain(hb);CHECK(out.ok&&out.n==0,25);
    mouse(hb,WM_MOUSEMOVE,0,62,72);remove_os_leave(hb);out=drain(hb);CHECK(out.ok&&out.n==1&&pos(out.e[0],HOVER,b,62,72,db),26);
    SendMessageW(hb,WM_CANCELMODE,0,0);out=drain(hb);CHECK(out.ok&&out.n==1&&out.e[0].kind==LEAVE,27);
    mouse(hb,WM_MOUSEMOVE,0,63,73);remove_os_leave(hb);out=drain(hb);CHECK(out.ok&&out.n==1&&out.e[0].kind==HOVER,28);
    ShowWindow(hb,SW_MINIMIZE);out=drain(ha);CHECK(out.ok&&out.n==1&&out.e[0].kind==LEAVE&&out.e[0].window==b,29);
    ShowWindow(hb,SW_RESTORE);UpdateWindow(hb);out=drain(ha);CHECK(out.ok&&out.n==0,30);
    CHECK(kui_window_select(b)&&!kui_frame_scheduled(),31);
    // While opt-in is enabled but no movement happens, the message loop blocks.
    // Count process CPU, not elapsed time. This is illustrative, not a benchmark.
    thread=CreateThread(NULL,0,wake,hb,0,NULL);CHECK(thread,32);
    unsigned long long cpu0=cpu_ticks();ULONGLONG t0=GetTickCount64();int woke=0;
    for(int i=0;i<32;i++){KuiEvent e=kui_next();CHECK(e.kind!=0,33);if(e.kind==KEY&&e.value==VK_F23){woke=1;break;}}
    unsigned long long cpu=cpu_ticks()-cpu0;ULONGLONG elapsed=GetTickCount64()-t0;
    CHECK(woke&&elapsed>=600&&!kui_frame_scheduled(),34);
    CHECK(kui_window_pointer_hover(b,0)&&kui_window_close(b)&&!kui_window_pointer_hover(b,1),35);
    out=drain(ha);CHECK(out.ok&&out.n==1&&out.e[0].kind==CLOSED&&out.e[0].window==b,36);
    printf("TrackMouseEvent: registered=%d native leave posted=%d; idle %llu ms, CPU %.3f ms\n",registered,actual_leave,(unsigned long long)elapsed,cpu/10000.0);
    puts("Hover: defaults, window-local opt-in, DIP coords, no repaint, duplicate/coalesced bursts, leave, drag and click, focus/hide/minimize, disable/revoke and close passed");result=0;
done:
    if(thread){WaitForSingleObject(thread,1500);CloseHandle(thread);}kui_close();return result;
}
