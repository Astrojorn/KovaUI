// External real UI Automation client. Launches and closes only its own synthetic Widgets demo.
// No global input, user files, workspace data or screen capture.
#define _WIN32_WINNT 0x0A00
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <uiautomation.h>
#include <oleauto.h>
#include <stdio.h>
#include <wchar.h>
#define CHECK(x,n) do{if(!(x)){fprintf(stderr,"external Text UIA QA %d: %s\n",n,#x);result=n;goto done;}}while(0)
typedef struct LiveHandler {IUIAutomationEventHandler iface;volatile LONG refs,count;} LiveHandler;
typedef struct NameHandler {IUIAutomationPropertyChangedEventHandler iface;volatile LONG refs,count;} NameHandler;
static ULONG STDMETHODCALLTYPE live_add(IUIAutomationEventHandler *i){return InterlockedIncrement(&((LiveHandler*)i)->refs);}
static ULONG STDMETHODCALLTYPE live_drop(IUIAutomationEventHandler *i){return InterlockedDecrement(&((LiveHandler*)i)->refs);}
static HRESULT STDMETHODCALLTYPE live_qi(IUIAutomationEventHandler *i,REFIID iid,void **out){if(!out)return E_POINTER;*out=NULL;if(!IsEqualIID(iid,&IID_IUnknown)&&!IsEqualIID(iid,&IID_IUIAutomationEventHandler))return E_NOINTERFACE;*out=i;live_add(i);return S_OK;}
static HRESULT STDMETHODCALLTYPE live_handle(IUIAutomationEventHandler *i,IUIAutomationElement *sender,EVENTID event){(void)sender;if(event==UIA_LiveRegionChangedEventId)InterlockedIncrement(&((LiveHandler*)i)->count);return S_OK;}
static IUIAutomationEventHandlerVtbl live_v={live_qi,live_add,live_drop,live_handle};
static ULONG STDMETHODCALLTYPE name_add(IUIAutomationPropertyChangedEventHandler *i){return InterlockedIncrement(&((NameHandler*)i)->refs);}
static ULONG STDMETHODCALLTYPE name_drop(IUIAutomationPropertyChangedEventHandler *i){return InterlockedDecrement(&((NameHandler*)i)->refs);}
static HRESULT STDMETHODCALLTYPE name_qi(IUIAutomationPropertyChangedEventHandler *i,REFIID iid,void **out){if(!out)return E_POINTER;*out=NULL;if(!IsEqualIID(iid,&IID_IUnknown)&&!IsEqualIID(iid,&IID_IUIAutomationPropertyChangedEventHandler))return E_NOINTERFACE;*out=i;name_add(i);return S_OK;}
static HRESULT STDMETHODCALLTYPE name_handle(IUIAutomationPropertyChangedEventHandler *i,IUIAutomationElement *sender,PROPERTYID property,VARIANT value){(void)sender;if(property==UIA_NamePropertyId&&value.vt==VT_BSTR)InterlockedIncrement(&((NameHandler*)i)->count);return S_OK;}
static IUIAutomationPropertyChangedEventHandlerVtbl name_v={name_qi,name_add,name_drop,name_handle};
static LONG current_count(volatile LONG *n){return InterlockedCompareExchange(n,0,0);}
static int wait_count(volatile LONG *n,LONG target){ULONGLONG until=GetTickCount64()+5000;do{if(current_count(n)>=target)return 1;Sleep(30);}while(GetTickCount64()<until);return 0;}
typedef struct WindowSearch {DWORD pid;HWND found;} WindowSearch;
static BOOL CALLBACK find_owned(HWND h,LPARAM arg){WindowSearch *s=(WindowSearch*)arg;DWORD pid=0;GetWindowThreadProcessId(h,&pid);if(pid!=s->pid||!IsWindowVisible(h))return TRUE;WCHAR name[100];if(GetClassNameW(h,name,100)&&!wcscmp(name,L"KovaUI.Window.01")){s->found=h;return FALSE;}return TRUE;}
static HWND wait_window(PROCESS_INFORMATION *pi){ULONGLONG until=GetTickCount64()+5000;do{WindowSearch w={pi->dwProcessId,NULL};EnumWindows(find_owned,(LPARAM)&w);if(w.found)return w.found;if(WaitForSingleObject(pi->hProcess,0)!=WAIT_TIMEOUT)return NULL;Sleep(40);}while(GetTickCount64()<until);return NULL;}
static IUIAutomationElement *find(IUIAutomation *uia,IUIAutomationElement *root,PROPERTYID property,const WCHAR *text){
    VARIANT v;VariantInit(&v);v.vt=VT_BSTR;v.bstrVal=SysAllocString(text);IUIAutomationCondition *c=NULL;IUIAutomationElement *e=NULL;
    if(v.bstrVal&&SUCCEEDED(IUIAutomation_CreatePropertyCondition(uia,property,v,&c))){IUIAutomationElement_FindFirst(root,TreeScope_Descendants,c,&e);IUIAutomationCondition_Release(c);}VariantClear(&v);return e;
}
static IUIAutomationElement *wait_id(IUIAutomation *uia,IUIAutomationElement *root,const WCHAR *id){ULONGLONG until=GetTickCount64()+5000;do{IUIAutomationElement *e=find(uia,root,UIA_AutomationIdPropertyId,id);if(e)return e;Sleep(30);}while(GetTickCount64()<until);return NULL;}
static int same_name(IUIAutomationElement *e,const WCHAR *expected){BSTR value=NULL;HRESULT hr=IUIAutomationElement_get_CurrentName(e,&value);int ok=SUCCEEDED(hr)&&value&&!wcscmp(value,expected);SysFreeString(value);return ok;}
static int wait_name(IUIAutomationElement *e,const WCHAR *expected){ULONGLONG until=GetTickCount64()+5000;do{if(same_name(e,expected))return 1;Sleep(30);}while(GetTickCount64()<until);return 0;}
static int text_contract(IUIAutomationElement *e,int live){
    CONTROLTYPEID role=0;BOOL enabled=0,focusable=1,focused=1,content=0,control=0;RECT rect={0};
    if(FAILED(IUIAutomationElement_get_CurrentControlType(e,&role))||role!=UIA_TextControlTypeId||FAILED(IUIAutomationElement_get_CurrentIsEnabled(e,&enabled))||!enabled||FAILED(IUIAutomationElement_get_CurrentIsKeyboardFocusable(e,&focusable))||focusable||FAILED(IUIAutomationElement_get_CurrentHasKeyboardFocus(e,&focused))||focused||FAILED(IUIAutomationElement_get_CurrentIsContentElement(e,&content))||!content||FAILED(IUIAutomationElement_get_CurrentIsControlElement(e,&control))||!control||FAILED(IUIAutomationElement_get_CurrentBoundingRectangle(e,&rect))||rect.right<=rect.left||rect.bottom<=rect.top)return 0;
    VARIANT value;VariantInit(&value);HRESULT hr=IUIAutomationElement_GetCurrentPropertyValue(e,UIA_LiveSettingPropertyId,&value);int ok=SUCCEEDED(hr)&&value.vt==VT_I4&&value.lVal==live;VariantClear(&value);if(!ok)return 0;
    const PATTERNID patterns[]={UIA_InvokePatternId,UIA_TogglePatternId,UIA_ValuePatternId,UIA_TextPatternId};for(unsigned i=0;i<sizeof patterns/sizeof patterns[0];i++){IUnknown *obj=NULL;IUIAutomationElement_GetCurrentPattern(e,patterns[i],&obj);if(obj){IUnknown_Release(obj);return 0;}}
    return 1;
}
static int same_runtime(SAFEARRAY *a,SAFEARRAY *b){if(!a||!b)return 0;LONG al,au,bl,bu;if(FAILED(SafeArrayGetLBound(a,1,&al))||FAILED(SafeArrayGetUBound(a,1,&au))||FAILED(SafeArrayGetLBound(b,1,&bl))||FAILED(SafeArrayGetUBound(b,1,&bu))||au-al!=bu-bl)return 0;for(LONG i=0;i<=au-al;i++){LONG ai=al+i,bi=bl+i,x=0,y=0;if(FAILED(SafeArrayGetElement(a,&ai,&x))||FAILED(SafeArrayGetElement(b,&bi,&y))||x!=y)return 0;}return 1;}
static int invoke(IUIAutomationElement *e){IUIAutomationInvokePattern *p=NULL;if(FAILED(IUIAutomationElement_GetCurrentPatternAs(e,UIA_InvokePatternId,&IID_IUIAutomationInvokePattern,(void**)&p))||!p)return 0;HRESULT hr=IUIAutomationInvokePattern_Invoke(p);IUIAutomationInvokePattern_Release(p);return SUCCEEDED(hr);}
int main(int argc,char **argv){
    if(argc!=2){fprintf(stderr,"usage: static-text-uia-client widgets.exe\n");return 1;}
    int result=1;PROCESS_INFORMATION pi={0};HWND h=NULL;IUIAutomation *uia=NULL;IUIAutomationElement *root=NULL,*label=NULL,*status=NULL,*value=NULL,*add=NULL,*reset=NULL,*ordinary=NULL;SAFEARRAY *runtime_before=NULL,*runtime_after=NULL;
    LiveHandler live={{&live_v},1,0};NameHandler name={{&name_v},1,0},live_name={{&name_v},1,0};
    if(FAILED(CoInitializeEx(NULL,COINIT_MULTITHREADED)))return 2;
    WCHAR exe[32768];CHECK(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,argv[1],-1,exe,32768)>0,3);
    STARTUPINFOW startup={.cb=sizeof startup};CHECK(CreateProcessW(exe,NULL,NULL,NULL,FALSE,0,NULL,NULL,&startup,&pi),4);
    h=wait_window(&pi);CHECK(h,5);
    // Demo uses initial physical dimensions; enlarge only this fixture to a known DIP
    // client layout so bottom status rows remain visible at the host's current DPI.
    UINT dpi=GetDpiForWindow(h);CHECK(dpi>0&&SetWindowPos(h,NULL,0,0,MulDiv(840,(int)dpi,96),MulDiv(620,(int)dpi,96),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE),51);
    Sleep(300);
    CHECK(SUCCEEDED(CoCreateInstance(&CLSID_CUIAutomation,NULL,CLSCTX_INPROC_SERVER,&IID_IUIAutomation,(void**)&uia))&&uia,6);
    CHECK(SUCCEEDED(IUIAutomation_ElementFromHandle(uia,h,&root))&&root,7);
    status=wait_id(uia,root,L"kui-102");label=wait_id(uia,root,L"kui-101");value=wait_id(uia,root,L"kui-103");add=wait_id(uia,root,L"kui-1");reset=wait_id(uia,root,L"kui-2");
    CHECK(status&&label&&value&&add&&reset,8);
    CHECK(text_contract(label,0)&&text_contract(status,1)&&text_contract(value,0),9);
    CHECK(same_name(label,L"Resize the window, or use Tab and Enter to interact.")&&same_name(status,L"Counter status: 0")&&same_name(value,L"Counter value: 0"),10);
    ordinary=find(uia,root,UIA_NamePropertyId,L"KovaUI 0.2 / Native component system");CHECK(!ordinary,11);
    CHECK(SUCCEEDED(IUIAutomationElement_GetRuntimeId(status,&runtime_before))&&runtime_before,12);
    CHECK(SUCCEEDED(IUIAutomation_AddAutomationEventHandler(uia,UIA_LiveRegionChangedEventId,status,TreeScope_Element,NULL,&live.iface)),13);
    PROPERTYID prop=UIA_NamePropertyId;
    CHECK(SUCCEEDED(IUIAutomation_AddPropertyChangedEventHandlerNativeArray(uia,value,TreeScope_Element,NULL,&name.iface,&prop,1)),14);
    CHECK(SUCCEEDED(IUIAutomation_AddPropertyChangedEventHandlerNativeArray(uia,status,TreeScope_Element,NULL,&live_name.iface,&prop,1)),15);
    Sleep(150);CHECK(!current_count(&live.count)&&!current_count(&name.count)&&!current_count(&live_name.count),16);
    // A static Text node cannot consume focus or prevent the actual button from acting.
    IUIAutomationElement_SetFocus(status);BOOL focused=1;CHECK(SUCCEEDED(IUIAutomationElement_get_CurrentHasKeyboardFocus(status,&focused))&&!focused,17);
    CHECK(invoke(add)&&wait_name(status,L"Counter status: 1")&&wait_name(value,L"Counter value: 1"),18);
    CHECK(wait_count(&live.count,1)&&wait_count(&name.count,1),19);
    CHECK(SUCCEEDED(IUIAutomationElement_GetRuntimeId(status,&runtime_after))&&same_runtime(runtime_before,runtime_after),20);
    // Several redraws with unchanged text must not generate additional announcements.
    for(unsigned i=0;i<3;i++){InvalidateRect(h,NULL,FALSE);Sleep(120);}
    CHECK(current_count(&live.count)==1&&current_count(&name.count)==1&&!current_count(&live_name.count),21);
    CHECK(invoke(reset)&&wait_name(status,L"Counter status: 0")&&wait_name(value,L"Counter value: 0"),22);
    CHECK(wait_count(&live.count,2)&&wait_count(&name.count,2),23);
    Sleep(200);CHECK(current_count(&live.count)==2&&current_count(&name.count)==2&&!current_count(&live_name.count),24);
    printf("External Win32 UIA: Text role, polite LiveSetting, Name/status, bounds, no patterns/focus, opt-in privacy, stable RuntimeId, %ld live events / %ld Name events / %ld duplicate live Name events passed\n",(long)current_count(&live.count),(long)current_count(&name.count),(long)current_count(&live_name.count));result=0;
done:
    if(uia)IUIAutomation_RemoveAllEventHandlers(uia);
    if(runtime_before)SafeArrayDestroy(runtime_before);if(runtime_after)SafeArrayDestroy(runtime_after);
    if(ordinary)IUIAutomationElement_Release(ordinary);if(reset)IUIAutomationElement_Release(reset);if(add)IUIAutomationElement_Release(add);if(value)IUIAutomationElement_Release(value);if(status)IUIAutomationElement_Release(status);if(label)IUIAutomationElement_Release(label);if(root)IUIAutomationElement_Release(root);if(uia)IUIAutomation_Release(uia);
    if(h){DWORD pid=0;GetWindowThreadProcessId(h,&pid);if(pid==pi.dwProcessId)PostMessageW(h,WM_CLOSE,0,0);}
    if(pi.hProcess){if(WaitForSingleObject(pi.hProcess,5000)==WAIT_TIMEOUT){TerminateProcess(pi.hProcess,1);WaitForSingleObject(pi.hProcess,2000);if(!result)result=25;}else{DWORD code=1;GetExitCodeProcess(pi.hProcess,&code);if(code&&!result)result=26;}CloseHandle(pi.hProcess);}
    if(pi.hThread)CloseHandle(pi.hThread);CoUninitialize();return result;
}
