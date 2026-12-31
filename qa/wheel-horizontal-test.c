// Actual native message handler with two hidden, noninteractive owned HWNDs. No visible
// window, focus change, pointer capture, global input, or external HWND access.
#include "../native/win32.c"
#include <stdio.h>
#define CHECK(x,n) do{if(!(x)){fprintf(stderr,"wheel QA %d: %s\n",n,#x);result=n;goto done;}}while(0)
static void wheel(WindowState*w,UINT message,short ticks,int x,int y){
    POINT p={x,y};ClientToScreen(w->hwnd,&p);current=w;
    proc(w->hwnd,message,MAKEWPARAM(0,(WORD)ticks),MAKELPARAM(p.x,p.y));
}
static int matches(unsigned i,int kind,uint32_t id,int value,float x,float y,unsigned mods){
    KuiEvent e=events[(event_head+i)%EVENT_LIMIT];
    return e.kind==kind&&e.window==id&&e.value==value&&e.x==x&&e.y==y&&e.mods==mods;
}
int main(void){
    int result=0;MSG m;PeekMessageW(&m,NULL,WM_USER,WM_USER,PM_NOREMOVE);
    BYTE saved[256],state[256];if(!GetKeyboardState(saved))return 1;
    WindowState *a=&windows[0],*b=&windows[1];
    a->hwnd=CreateWindowExW(0,L"STATIC",L"KUI hidden wheel A",WS_POPUP,0,0,96,96,NULL,NULL,GetModuleHandleW(NULL),NULL);
    b->hwnd=CreateWindowExW(0,L"STATIC",L"KUI hidden wheel B",WS_POPUP,0,0,96,96,NULL,NULL,GetModuleHandleW(NULL),NULL);
    CHECK(a->hwnd&&b->hwnd,2);a->id=17;b->id=18;a->scale=96.f;b->scale=144.f;owner=GetCurrentThreadId();current=a;
    memcpy(state,saved,sizeof state);state[VK_SHIFT]=0x80;state[VK_CONTROL]=0x80;state[VK_MENU]=0;
    CHECK(SetKeyboardState(state)&&modifier_bits()==3,3);
    CHECK(!kui_window_horizontal_wheel(0,1)&&!kui_window_horizontal_wheel(a->id,2),4);
    wheel(a,WM_MOUSEHWHEEL,120,24,36);CHECK(event_count==0,5);
    wheel(a,WM_MOUSEWHEEL,60,24,36);CHECK(event_count==1&&matches(0,SCROLL,17,60,24,36,3),6);
    CHECK(kui_window_horizontal_wheel(a->id,1),7);
    wheel(a,WM_MOUSEHWHEEL,30,24,36);wheel(b,WM_MOUSEHWHEEL,-60,24,36);
    CHECK(event_count==2&&matches(1,SCROLL_HORIZONTAL,17,30,24,36,3),8);
    CHECK(kui_window_horizontal_wheel(b->id,1),9);
    wheel(b,WM_MOUSEHWHEEL,-60,24,36);wheel(b,WM_MOUSEWHEEL,-120,24,36);
    CHECK(event_count==4&&matches(2,SCROLL_HORIZONTAL,18,-60,16,24,3)&&matches(3,SCROLL,18,-120,16,24,3),10);
    CHECK(kui_window_horizontal_wheel(a->id,0),11);
    CHECK(event_count==3&&matches(0,SCROLL,17,60,24,36,3)&&matches(1,SCROLL_HORIZONTAL,18,-60,16,24,3)&&matches(2,SCROLL,18,-120,16,24,3),12);
    a->is_drawing=1;CHECK(!kui_window_horizontal_wheel(a->id,1),13);a->is_drawing=0;
    wheel(a,WM_MOUSEHWHEEL,120,24,36);CHECK(event_count==3,14);
    CHECK(kui_window_horizontal_wheel(b->id,0)&&event_count==2&&matches(1,SCROLL,18,-120,16,24,3),15);
done:
    if(a->hwnd)DestroyWindow(a->hwnd);if(b->hwnd)DestroyWindow(b->hwnd);
    if(!SetKeyboardState(saved))return 16;
    if(!result)puts("Horizontal wheel opt-in: signed fractional detents, DPI anchor, modifiers, per-window isolation, disable purge and unchanged vertical queue passed");
    return result;
}
