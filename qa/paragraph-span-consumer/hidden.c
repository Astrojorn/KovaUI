#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stddef.h>
#include <stdint.h>
size_t qa_hidden_create(void){
    HWND h=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"STATIC",L"KovaUI hidden geometry fixture",WS_POPUP,0,0,160,120,NULL,NULL,GetModuleHandleW(NULL),NULL);
    if(!h)return 0;
    if(IsWindowVisible(h)||GetFocus()==h||GetForegroundWindow()==h){DestroyWindow(h);return 0;}
    return (size_t)h;
}
int32_t qa_hidden_own(size_t handle){HWND h=(HWND)handle;DWORD pid=0;return IsWindow(h)&&!IsWindowVisible(h)&&GetFocus()!=h&&GetForegroundWindow()!=h&&GetWindowThreadProcessId(h,&pid)==GetCurrentThreadId()&&pid==GetCurrentProcessId();}
int32_t qa_hidden_destroy(size_t handle){if(!qa_hidden_own(handle))return 0;return DestroyWindow((HWND)handle)!=0;}
