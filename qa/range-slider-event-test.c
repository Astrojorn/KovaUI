// Hidden own windows; inspect typed native owner-thread delivery and ABI take, no actual input.
#include "../native/win32.c"
#undef target
#include "../native/accessibility.c"
#include <stdio.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"range event QA line %d: %s\n",__LINE__,#x);result=1;goto done;}}while(0)
int main(void){
    int result=0;MSG message;PeekMessageW(&message,NULL,WM_USER,WM_USER,PM_NOREMOVE);
    WindowState *a=&windows[0],*b=&windows[1];Provider*p=NULL;
    a->hwnd=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"STATIC",L"KUI hidden range A",WS_POPUP,0,0,96,96,NULL,NULL,GetModuleHandleW(NULL),NULL);
    b->hwnd=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"STATIC",L"KUI hidden range B",WS_POPUP,0,0,96,96,NULL,NULL,GetModuleHandleW(NULL),NULL);
    CHECK(a->hwnd&&b->hwnd&&!IsWindowVisible(a->hwnd)&&!IsWindowVisible(b->hwnd));a->id=17;b->id=18;a->scale=b->scale=96.f;owner=GetCurrentThreadId();current=a;
    a->accessible=access_new(a->hwnd,a->id);b->accessible=access_new(b->hwnd,b->id);CHECK(a->accessible&&b->accessible);
    kui_access_begin(7);CHECK(kui_access_add_range(7,41,10,(const uint8_t*)"Range",5,0,0,80,20,1,0,0,100,5,20));kui_access_commit();
    p=provider_current(a->accessible,7);CHECK(p&&SUCCEEDED(IRangeValueProvider_SetValue(&p->range,73.4)));uint32_t serial=a->accessible->serial;
    current=b;proc(b->hwnd,KUI_ACCESS_RANGE,(WPARAM)serial,(LPARAM)a->id);CHECK(event_count==0);
    current=a;proc(a->hwnd,KUI_ACCESS_RANGE,(WPARAM)serial,(LPARAM)a->id);CHECK(event_count==1);
    KuiEvent ev=events[event_head];CHECK(ev.kind==ACCESS_RANGE&&ev.value==7&&ev.mods==serial&&ev.window==a->id);
    proc(a->hwnd,KUI_ACCESS_RANGE,(WPARAM)serial,(LPARAM)a->id);CHECK(event_count==1);
    current=b;CHECK(!kui_access_take_range(serial,7,41,10,0,100,5,20).valid);
    current=a;KuiRangeAction action=kui_access_take_range(serial,7,41,10,0,100,5,20);CHECK(action.valid&&action.value==75&&!kui_access_take_range(serial,7,41,10,0,100,5,20).valid);
    CHECK(SUCCEEDED(IRangeValueProvider_SetValue(&p->range,40)));serial=a->accessible->serial;proc(a->hwnd,KUI_ACCESS_RANGE,(WPARAM)serial,(LPARAM)a->id);CHECK(event_count==2);
    CHECK(!kui_access_take_range(serial,7,41,11,0,100,5,25).valid); // model changed before redraw
    CHECK(!IsWindowVisible(a->hwnd)&&!IsWindowVisible(b->hwnd)&&GetFocus()!=a->hwnd&&GetFocus()!=b->hwnd);
done:
    if(p)drop(p);
    if(a->accessible)access_destroy(a->accessible);if(b->accessible)access_destroy(b->accessible);
    if(a->hwnd)DestroyWindow(a->hwnd);if(b->hwnd)DestroyWindow(b->hwnd);
    current=NULL;owner=0;
    if(!result)puts("PASS: typed native range event, per-window dispatch, one-shot ABI take, live model guard; hidden HWNDs.");
    return result;
}