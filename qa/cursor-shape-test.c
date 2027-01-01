// Hidden owned HWNDs. No global focus/cursor/input changes; inspect per-window state.
#include "../native/win32.c"
#include <stdio.h>
#define CHECK(x,n) do{if(!(x)){fprintf(stderr,"cursor QA %d: %s\n",n,#x);result=n;goto done;}}while(0)
int main(void){
    int result=0;MSG m;PeekMessageW(&m,NULL,WM_USER,WM_USER,PM_NOREMOVE);
    WindowState *a=&windows[0],*b=&windows[1];
    a->hwnd=CreateWindowExW(0,L"STATIC",L"KUI hidden cursor A",WS_POPUP,0,0,96,96,NULL,NULL,GetModuleHandleW(NULL),NULL);
    b->hwnd=CreateWindowExW(0,L"STATIC",L"KUI hidden cursor B",WS_POPUP,0,0,96,96,NULL,NULL,GetModuleHandleW(NULL),NULL);
    CHECK(a->hwnd&&b->hwnd,1);a->id=31;b->id=32;a->scale=b->scale=96.f;owner=GetCurrentThreadId();current=a;
    CHECK(a->cursor_shape==0&&b->cursor_shape==0,2);
    CHECK(!kui_window_cursor_shape(0,1)&&!kui_window_cursor_shape(31,-1)&&!kui_window_cursor_shape(31,99),3);
    for(int i=0;i<=9;i++)CHECK(kui_cursor_handle(i)!=NULL,4);
    CHECK(kui_window_cursor_shape(31,2)&&kui_window_cursor_shape(32,7),5);
    CHECK(a->cursor_shape==2&&b->cursor_shape==7,6);
    CHECK(kui_window_cursor_shape(31,0)&&a->cursor_shape==0&&b->cursor_shape==7,7);
    hosted=1;CHECK(!kui_window_cursor_shape(32,1)&&b->cursor_shape==7,8);hosted=0;
done:
    if(a->hwnd)DestroyWindow(a->hwnd);
    if(b->hwnd)DestroyWindow(b->hwnd);
    owner=0;current=NULL;return result;
}
