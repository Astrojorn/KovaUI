// Only hidden, noninteractive owned HWNDs; call native message handler directly.
// No focus/keyboard-state changes, external window access, global input, or display.
#include "../native/win32.c"
#include <stdio.h>
#define CHECK(x,n) do{if(!(x)){fprintf(stderr,"key lifecycle QA %d: %s\n",n,#x);result=n;goto done;}}while(0)
static void key(WindowState*w,UINT message,WPARAM value,LPARAM flags){
    current=w;proc(w->hwnd,message,value,flags);
}
static int match(unsigned i,int kind,uint32_t id,int value,uint32_t repeat){
    KuiEvent e=events[(event_head+i)%EVENT_LIMIT];
    return e.kind==kind&&e.window==id&&e.value==value&&(e.mods&8u)==repeat;
}
int main(void){
    int result=0;MSG m;PeekMessageW(&m,NULL,WM_USER,WM_USER,PM_NOREMOVE);
    WindowState *a=&windows[0],*b=&windows[1];
    a->hwnd=CreateWindowExW(0,L"STATIC",L"KUI hidden key A",WS_POPUP,0,0,96,96,NULL,NULL,GetModuleHandleW(NULL),NULL);
    b->hwnd=CreateWindowExW(0,L"STATIC",L"KUI hidden key B",WS_POPUP,0,0,96,96,NULL,NULL,GetModuleHandleW(NULL),NULL);
    CHECK(a->hwnd&&b->hwnd,1);a->id=17;b->id=18;a->scale=b->scale=96.f;owner=GetCurrentThreadId();current=a;
    CHECK(!kui_window_key_lifecycle(0,1)&&!kui_window_key_lifecycle(a->id,2),2);
    key(a,WM_KEYDOWN,VK_SPACE,1L<<30);key(a,WM_KEYUP,VK_SPACE,0);key(a,WM_KILLFOCUS,0,0);
    CHECK(event_count==1&&match(0,KEY,17,VK_SPACE,0),3);
    CHECK(kui_window_key_lifecycle(a->id,1),4);
    key(a,WM_KEYDOWN,VK_SPACE,0);key(a,WM_KEYDOWN,VK_SPACE,1L<<30);key(a,WM_CHAR,32,0);key(a,WM_KEYUP,VK_SPACE,0);
    key(b,WM_KEYUP,VK_SPACE,0);key(b,WM_KILLFOCUS,0,0);
    CHECK(event_count==5&&match(1,KEY,17,VK_SPACE,0)&&match(2,KEY,17,VK_SPACE,8)&&match(3,TEXT_INPUT,17,32,0)&&match(4,KEY_UP,17,VK_SPACE,0),5);
    key(a,WM_KILLFOCUS,0,0);CHECK(event_count==6&&match(5,KEY_CANCEL,17,0,0),6);
    CHECK(kui_window_key_lifecycle(b->id,1),7);
    key(b,WM_KEYDOWN,VK_SPACE,1L<<30);key(b,WM_CANCELMODE,0,0);
    CHECK(event_count==8&&match(6,KEY,18,VK_SPACE,8)&&match(7,KEY_CANCEL,18,0,0),8);
    CHECK(kui_window_key_lifecycle(a->id,0),9);
    CHECK(event_count==6&&match(1,KEY,17,VK_SPACE,0)&&match(2,KEY,17,VK_SPACE,0)&&match(4,KEY,18,VK_SPACE,8)&&match(5,KEY_CANCEL,18,0,0),10);
    key(a,WM_KEYUP,VK_SPACE,0);CHECK(event_count==6,11);
    key(b,WM_SHOWWINDOW,0,0);CHECK(event_count==7&&match(6,KEY_CANCEL,18,0,0),12);
    a->is_drawing=1;CHECK(!kui_window_key_lifecycle(a->id,1),13);a->is_drawing=0;
    CHECK(kui_window_key_lifecycle(b->id,0)&&event_count==5&&match(4,KEY,18,VK_SPACE,0),14);
done:
    if(a->hwnd)DestroyWindow(a->hwnd);if(b->hwnd)DestroyWindow(b->hwnd);
    if(!result)puts("Key lifecycle opt-in: legacy down/text unchanged, repeat flag only opt-in, release/cancel per window, disable purge, hide/focus/cancel guards passed");
    return result;
}