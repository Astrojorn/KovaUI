// Native server-side Windows UI Automation fragment provider. No Kova pointers
// escape the owner thread. Provider objects retain a bounded, locked snapshot.
#define _WIN32_WINNT 0x0A00
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <uiautomation.h>
#include <oleauto.h>
#include <stddef.h>
#include <stdint.h>
#include <math.h>
#include <wchar.h>
#include <string.h>
#include "accessibility.h"
#define A11Y_MAX 128
typedef struct Node {
    uint32_t id;
    int kind,enabled,checked;
    float x,y,w,h;
    WCHAR name[256];
    WCHAR *value;
    int has_value;
} Node;
typedef struct Snapshot { unsigned count; uint32_t focused; Node nodes[A11Y_MAX]; } Snapshot;
struct AccessibleState {
    volatile LONG refs;
    SRWLOCK lock;
    HWND hwnd;
    DWORD thread;
    uint32_t window_id;
    Snapshot published, staging;
};
typedef struct Provider {
    IRawElementProviderSimple simple;
    IRawElementProviderFragment fragment;
    IRawElementProviderFragmentRoot root;
    IInvokeProvider invoke;
    IToggleProvider toggle;
    IValueProvider value;
    volatile LONG refs;
    AccessibleState *state;
    uint32_t id;
} Provider;
static IRawElementProviderSimpleVtbl simple_v;
static IRawElementProviderFragmentVtbl fragment_v;
static IRawElementProviderFragmentRootVtbl root_v;
static IInvokeProviderVtbl invoke_v;
static IToggleProviderVtbl toggle_v;
static IValueProviderVtbl value_v;
static void state_ref(AccessibleState *s){InterlockedIncrement(&s->refs);}
static void state_unref(AccessibleState *s){if(!InterlockedDecrement(&s->refs))HeapFree(GetProcessHeap(),0,s);}
AccessibleState *access_new(HWND hwnd,uint32_t window_id){
    AccessibleState *s=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof *s);
    if(!s)return NULL;
    s->refs=1;InitializeSRWLock(&s->lock);s->hwnd=hwnd;s->thread=GetCurrentThreadId();s->window_id=window_id;return s;
}
static void clear_values(Snapshot *snap){
    for(unsigned i=0;i<snap->count;i++){WCHAR *v=snap->nodes[i].value;if(v){HeapFree(GetProcessHeap(),0,v);snap->nodes[i].value=NULL;}}
    snap->count=0;
}
void access_destroy(AccessibleState *s){if(!s)return;AcquireSRWLockExclusive(&s->lock);s->hwnd=NULL;clear_values(&s->published);clear_values(&s->staging);ReleaseSRWLockExclusive(&s->lock);state_unref(s);}
static Node *node(Snapshot *snap,uint32_t id){
    for(unsigned i=0;i<snap->count;i++)if(snap->nodes[i].id==id)return &snap->nodes[i];
    return NULL;
}
void access_begin(AccessibleState *s,uint32_t focused){if(s){clear_values(&s->staging);s->staging.focused=focused;}}
int access_add(AccessibleState *s,uint32_t id,int kind,const uint8_t *text,size_t len,float x,float y,float w,float h,int enabled,int checked){
    if(!s||!id||id>INT32_MAX||s->staging.count>=A11Y_MAX||node(&s->staging,id)||kind<2||kind>8||!isfinite(x)||!isfinite(y)||!isfinite(w)||!isfinite(h)||w<=0||h<=0||len>4096)return 0;
    Node n={.id=id,.kind=kind,.enabled=!!enabled,.checked=!!checked,.x=x,.y=y,.w=w,.h=h};
    if(len){
        int chars=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)text,(int)len,n.name,255);
        if(!chars)return 0;
        n.name[chars]=0;
    }else if(kind==8)wcscpy(n.name,L"Text field");
    else return 0;
    s->staging.nodes[s->staging.count++]=n;return 1;
}
int access_value(AccessibleState *s,uint32_t id,const uint8_t *text,size_t len){
    if(!s||len>4096||(len&&(!text||memchr(text,0,len))))return 0;
    Node *n=node(&s->staging,id);if(!n||n->kind!=8||n->value)return 0;
    int chars=len?MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)text,(int)len,NULL,0):0;
    if(len&&!chars)return 0;
    WCHAR *v=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,((size_t)chars+1)*sizeof(WCHAR));
    if(!v)return 0;
    if(chars&&MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)text,(int)len,v,chars)!=chars){HeapFree(GetProcessHeap(),0,v);return 0;}
    n->value=v;n->has_value=1;return 1;
}
static Provider *provider(AccessibleState *s,uint32_t id){
    Provider *p=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof *p);
    if(!p)return NULL;
    p->simple.lpVtbl=&simple_v;p->fragment.lpVtbl=&fragment_v;p->root.lpVtbl=&root_v;
    p->invoke.lpVtbl=&invoke_v;p->toggle.lpVtbl=&toggle_v;p->value.lpVtbl=&value_v;
    p->refs=1;p->state=s;p->id=id;state_ref(s);return p;
}
static ULONG retain(Provider *p){return InterlockedIncrement(&p->refs);}
static ULONG drop(Provider *p){LONG n=InterlockedDecrement(&p->refs);if(!n){state_unref(p->state);HeapFree(GetProcessHeap(),0,p);}return (ULONG)n;}
#define OBJ(i,m) ((Provider*)((char*)(i)-offsetof(Provider,m)))
static int copy_node(Provider *p,Node *out,HWND *hwnd){
    AccessibleState *s=p->state;int ok=0;
    AcquireSRWLockShared(&s->lock);
    if(s->hwnd){
        Node *n=node(&s->published,p->id);
        if(!p->id||n){if(out&&n){*out=*n;out->value=NULL;}if(hwnd)*hwnd=s->hwnd;ok=1;}
    }
    ReleaseSRWLockShared(&s->lock);return ok;
}
static HRESULT qi(Provider *p,REFIID iid,void **out){
    if(!out)return E_POINTER;*out=NULL;
    if(IsEqualIID(iid,&IID_IUnknown)||IsEqualIID(iid,&IID_IRawElementProviderSimple))*out=&p->simple;
    else if(IsEqualIID(iid,&IID_IRawElementProviderFragment))*out=&p->fragment;
    else if(!p->id&&IsEqualIID(iid,&IID_IRawElementProviderFragmentRoot))*out=&p->root;
    else if(p->id){
        Node n={0};
        if(copy_node(p,&n,NULL)){
            if(n.kind==8&&n.has_value&&IsEqualIID(iid,&IID_IValueProvider))*out=&p->value;
            if(n.kind==2&&IsEqualIID(iid,&IID_IInvokeProvider))*out=&p->invoke;
            if((n.kind==3||n.kind==4)&&IsEqualIID(iid,&IID_IToggleProvider))*out=&p->toggle;
        }
    }
    if(!*out)return E_NOINTERFACE;
    retain(p);return S_OK;
}
#define LIFETIME(prefix,type,member) \
static HRESULT STDMETHODCALLTYPE prefix##_qi(type *i,REFIID iid,void **out){return qi(OBJ(i,member),iid,out);} \
static ULONG STDMETHODCALLTYPE prefix##_add(type *i){return retain(OBJ(i,member));} \
static ULONG STDMETHODCALLTYPE prefix##_release(type *i){return drop(OBJ(i,member));}
LIFETIME(s,IRawElementProviderSimple,simple)
LIFETIME(f,IRawElementProviderFragment,fragment)
LIFETIME(r,IRawElementProviderFragmentRoot,root)
LIFETIME(i,IInvokeProvider,invoke)
LIFETIME(t,IToggleProvider,toggle)
LIFETIME(v,IValueProvider,value)
static HRESULT STDMETHODCALLTYPE options(IRawElementProviderSimple *i,enum ProviderOptions *out){(void)i;*out=ProviderOptions_ServerSideProvider;return S_OK;}
static HRESULT STDMETHODCALLTYPE pattern(IRawElementProviderSimple *i,PATTERNID id,IUnknown **out){
    Provider *p=OBJ(i,simple);*out=NULL;Node n={0};
    if(!copy_node(p,&n,NULL))return UIA_E_ELEMENTNOTAVAILABLE;
    if(p->id&&n.kind==8&&n.has_value&&id==UIA_ValuePatternId){*out=(IUnknown*)&p->value;retain(p);}
    if(p->id&&n.kind==2&&id==UIA_InvokePatternId){*out=(IUnknown*)&p->invoke;retain(p);}
    if(p->id&&(n.kind==3||n.kind==4)&&id==UIA_TogglePatternId){*out=(IUnknown*)&p->toggle;retain(p);}
    return S_OK;
}
static HRESULT set_string(VARIANT *out,const WCHAR *s){out->vt=VT_BSTR;out->bstrVal=SysAllocString(s);return out->bstrVal?S_OK:E_OUTOFMEMORY;}
static void set_bool(VARIANT *v,int b){v->vt=VT_BOOL;v->boolVal=b?VARIANT_TRUE:VARIANT_FALSE;}
static void set_int(VARIANT *v,int n){v->vt=VT_I4;v->lVal=n;}
static int keyboard_focus(Provider *p,HWND h){
    GUITHREADINFO g={.cbSize=sizeof g};int focused=0;
    AcquireSRWLockShared(&p->state->lock);
    focused=p->state->published.focused==p->id;
    ReleaseSRWLockShared(&p->state->lock);
    return focused&&GetGUIThreadInfo(p->state->thread,&g)&&g.hwndFocus==h;
}
static HRESULT read_value(Provider *p,BSTR *out){
    *out=NULL;AccessibleState *s=p->state;HRESULT hr=UIA_E_ELEMENTNOTAVAILABLE;
    AcquireSRWLockShared(&s->lock);
    Node *n=node(&s->published,p->id);
    if(s->hwnd&&n&&n->kind==8&&n->value){*out=SysAllocString(n->value);hr=*out?S_OK:E_OUTOFMEMORY;}
    ReleaseSRWLockShared(&s->lock);return hr;
}
static HRESULT STDMETHODCALLTYPE property(IRawElementProviderSimple *i,PROPERTYID id,VARIANT *out){
    Provider *p=OBJ(i,simple);Node n={0};HWND h=NULL;VariantInit(out);
    if(!copy_node(p,&n,&h))return UIA_E_ELEMENTNOTAVAILABLE;
    switch(id){
    case UIA_ValueValuePropertyId: if(p->id&&n.kind==8&&n.has_value){BSTR value=NULL;HRESULT hr=read_value(p,&value);if(SUCCEEDED(hr)){out->vt=VT_BSTR;out->bstrVal=value;}return hr;}break;
    case UIA_ValueIsReadOnlyPropertyId: if(p->id&&n.kind==8&&n.has_value)set_bool(out,1);break;
    case UIA_NamePropertyId: if(p->id)return set_string(out,n.name);break;
    case UIA_AutomationIdPropertyId: if(p->id){WCHAR buf[32];swprintf(buf,32,L"kui-%u",p->id);return set_string(out,buf);}break;
    case UIA_FrameworkIdPropertyId: return set_string(out,L"KovaUI");
    case UIA_ControlTypePropertyId:
        if(p->id)set_int(out,n.kind==2?UIA_ButtonControlTypeId:(n.kind==3||n.kind==4)?UIA_CheckBoxControlTypeId:UIA_EditControlTypeId);
        break;
    case UIA_IsEnabledPropertyId: if(p->id)set_bool(out,n.enabled);break;
    case UIA_IsKeyboardFocusablePropertyId: if(p->id)set_bool(out,n.enabled);break;
    case UIA_HasKeyboardFocusPropertyId: if(p->id)set_bool(out,keyboard_focus(p,h));break;
    case UIA_IsControlElementPropertyId: case UIA_IsContentElementPropertyId: set_bool(out,1);break;
    case UIA_IsOffscreenPropertyId: if(p->id){RECT a={0};GetClientRect(h,&a);double scale=GetDpiForWindow(h)/96.0;set_bool(out,IsIconic(h)||!IsWindowVisible(h)||n.x+n.w<=0||n.y+n.h<=0||n.x*scale>=a.right||n.y*scale>=a.bottom);}break;
    default:break;
    }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE host(IRawElementProviderSimple *i,IRawElementProviderSimple **out){
    Provider *p=OBJ(i,simple);HWND h=NULL;*out=NULL;
    if(!copy_node(p,NULL,&h))return UIA_E_ELEMENTNOTAVAILABLE;
    return p->id?S_OK:UiaHostProviderFromHwnd(h,out);
}
static HRESULT fragment_for(AccessibleState *s,uint32_t id,IRawElementProviderFragment **out){
    Provider *p=provider(s,id);if(!p)return E_OUTOFMEMORY;*out=&p->fragment;return S_OK;
}
static HRESULT STDMETHODCALLTYPE navigate(IRawElementProviderFragment *i,enum NavigateDirection dir,IRawElementProviderFragment **out){
    Provider *p=OBJ(i,fragment);AccessibleState *s=p->state;*out=NULL;
    uint32_t dest=0;int found=0,exists=0;
    AcquireSRWLockShared(&s->lock);
    if(s->hwnd){
        Node *n=node(&s->published,p->id);exists=!p->id||n!=NULL;
        if(exists&&!p->id&&s->published.count&&(dir==NavigateDirection_FirstChild||dir==NavigateDirection_LastChild)){
            dest=s->published.nodes[dir==NavigateDirection_FirstChild?0:s->published.count-1].id;found=1;
        }
        if(n){size_t at=(size_t)(n-s->published.nodes);
            if(dir==NavigateDirection_Parent){found=1;}
            else if(dir==NavigateDirection_NextSibling&&at+1<s->published.count){dest=s->published.nodes[at+1].id;found=1;}
            else if(dir==NavigateDirection_PreviousSibling&&at>0){dest=s->published.nodes[at-1].id;found=1;}
        }
    }
    ReleaseSRWLockShared(&s->lock);
    if(!exists)return UIA_E_ELEMENTNOTAVAILABLE;
    return found?fragment_for(s,dest,out):S_OK;
}
static HRESULT STDMETHODCALLTYPE runtime_id(IRawElementProviderFragment *i,SAFEARRAY **out){
    Provider *p=OBJ(i,fragment);*out=NULL;
    if(!copy_node(p,NULL,NULL))return UIA_E_ELEMENTNOTAVAILABLE;
    if(!p->id)return S_OK;
    SAFEARRAY *a=SafeArrayCreateVector(VT_I4,0,3);if(!a)return E_OUTOFMEMORY;
    LONG v[3]={UiaAppendRuntimeId,(LONG)p->state->window_id,(LONG)p->id};
    for(LONG j=0;j<3;j++){HRESULT hr=SafeArrayPutElement(a,&j,&v[j]);if(FAILED(hr)){SafeArrayDestroy(a);return hr;}}
    *out=a;return S_OK;
}
static HRESULT STDMETHODCALLTYPE bounds(IRawElementProviderFragment *i,struct UiaRect *out){
    Provider *p=OBJ(i,fragment);Node n={0};HWND h=NULL;*out=(struct UiaRect){0};
    if(!copy_node(p,&n,&h))return UIA_E_ELEMENTNOTAVAILABLE;
    if(!p->id){RECT r;if(GetWindowRect(h,&r))*out=(struct UiaRect){r.left,r.top,r.right-r.left,r.bottom-r.top};return S_OK;}
    POINT pt={0};RECT r={0};
    if(!ClientToScreen(h,&pt)||!GetClientRect(h,&r))return UIA_E_ELEMENTNOTAVAILABLE;
    double scale=GetDpiForWindow(h)/96.0;
    double l=fmax(0,n.x*scale),t=fmax(0,n.y*scale),right=fmin(r.right,(n.x+n.w)*scale),bottom=fmin(r.bottom,(n.y+n.h)*scale);
    if(right>l&&bottom>t)*out=(struct UiaRect){pt.x+l,pt.y+t,right-l,bottom-t};
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE embedded(IRawElementProviderFragment *i,SAFEARRAY **out){(void)i;*out=NULL;return S_OK;}
static HRESULT post_action(Provider *p,UINT msg){
    AccessibleState *s=p->state;HRESULT hr=UIA_E_ELEMENTNOTAVAILABLE;
    AcquireSRWLockShared(&s->lock);
    Node *n=node(&s->published,p->id);
    if(s->hwnd&&n){
        if(!n->enabled)hr=UIA_E_ELEMENTNOTENABLED;
        else hr=PostMessageW(s->hwnd,msg,(WPARAM)p->id,(LPARAM)s->window_id)?S_OK:E_FAIL;
    }
    ReleaseSRWLockShared(&s->lock);return hr;
}
static HRESULT STDMETHODCALLTYPE set_focus(IRawElementProviderFragment *i){return post_action(OBJ(i,fragment),KUI_ACCESS_FOCUS);}
static HRESULT STDMETHODCALLTYPE get_root(IRawElementProviderFragment *i,IRawElementProviderFragmentRoot **out){
    Provider *p=OBJ(i,fragment);*out=NULL;if(!copy_node(p,NULL,NULL))return UIA_E_ELEMENTNOTAVAILABLE;
    Provider *root=provider(p->state,0);if(!root)return E_OUTOFMEMORY;*out=&root->root;return S_OK;
}
static HRESULT STDMETHODCALLTYPE from_point(IRawElementProviderFragmentRoot *i,double x,double y,IRawElementProviderFragment **out){
    Provider *p=OBJ(i,root);AccessibleState *s=p->state;*out=NULL;
    uint32_t id=0;int exists=0;AcquireSRWLockShared(&s->lock);
    if(s->hwnd){
        POINT pt={0};if(ClientToScreen(s->hwnd,&pt)){
            exists=1;double scale=GetDpiForWindow(s->hwnd)/96.0;
            if(scale>0){x=(x-pt.x)/scale;y=(y-pt.y)/scale;
                for(unsigned j=s->published.count;j>0;j--){Node *n=&s->published.nodes[j-1];if(x>=n->x&&y>=n->y&&x<n->x+n->w&&y<n->y+n->h){id=n->id;break;}}
            }
        }
    }
    ReleaseSRWLockShared(&s->lock);return exists?fragment_for(s,id,out):UIA_E_ELEMENTNOTAVAILABLE;
}
static HRESULT STDMETHODCALLTYPE get_focus(IRawElementProviderFragmentRoot *i,IRawElementProviderFragment **out){
    Provider *p=OBJ(i,root);AccessibleState *s=p->state;*out=NULL;
    AcquireSRWLockShared(&s->lock);uint32_t id=s->published.focused;HWND hwnd=s->hwnd;int ok=hwnd!=NULL;int has=node(&s->published,id)!=NULL;ReleaseSRWLockShared(&s->lock);
    if(!ok)return UIA_E_ELEMENTNOTAVAILABLE;
    GUITHREADINFO g={.cbSize=sizeof g};
    return has&&GetGUIThreadInfo(s->thread,&g)&&g.hwndFocus==hwnd?fragment_for(s,id,out):S_OK;
}
static HRESULT STDMETHODCALLTYPE invoke_action(IInvokeProvider *i){return post_action(OBJ(i,invoke),KUI_ACCESS_INVOKE);}
static HRESULT STDMETHODCALLTYPE toggle_action(IToggleProvider *i){return post_action(OBJ(i,toggle),KUI_ACCESS_INVOKE);}
static HRESULT STDMETHODCALLTYPE toggle_state(IToggleProvider *i,enum ToggleState *out){
    Node n={0};if(!copy_node(OBJ(i,toggle),&n,NULL))return UIA_E_ELEMENTNOTAVAILABLE;*out=n.checked?ToggleState_On:ToggleState_Off;return S_OK;
}
static HRESULT STDMETHODCALLTYPE value_set(IValueProvider *i,LPCWSTR value){
    (void)value;Node n={0};if(!copy_node(OBJ(i,value),&n,NULL)||n.kind!=8||!n.has_value)return UIA_E_ELEMENTNOTAVAILABLE;
    return n.enabled?UIA_E_NOTSUPPORTED:UIA_E_ELEMENTNOTENABLED;
}
static HRESULT STDMETHODCALLTYPE value_get(IValueProvider *i,BSTR *out){return read_value(OBJ(i,value),out);}
static HRESULT STDMETHODCALLTYPE value_readonly(IValueProvider *i,BOOL *out){
    Node n={0};if(!copy_node(OBJ(i,value),&n,NULL)||n.kind!=8||!n.has_value)return UIA_E_ELEMENTNOTAVAILABLE;
    *out=TRUE;return S_OK;
}
static IValueProviderVtbl value_v={v_qi,v_add,v_release,value_set,value_get,value_readonly};
static IRawElementProviderSimpleVtbl simple_v={s_qi,s_add,s_release,options,pattern,property,host};
static IRawElementProviderFragmentVtbl fragment_v={f_qi,f_add,f_release,navigate,runtime_id,bounds,embedded,set_focus,get_root};
static IRawElementProviderFragmentRootVtbl root_v={r_qi,r_add,r_release,from_point,get_focus};
static IInvokeProviderVtbl invoke_v={i_qi,i_add,i_release,invoke_action};
static IToggleProviderVtbl toggle_v={t_qi,t_add,t_release,toggle_action,toggle_state};
void access_commit(AccessibleState *s){
    if(!s)return;
    struct Change {uint32_t id;PROPERTYID property;int old_value,new_value;};
    struct Change changes[A11Y_MAX*2];unsigned count=0;
    state_ref(s);
    int listening=UiaClientsAreListening();
    AcquireSRWLockExclusive(&s->lock);
    uint32_t old=s->published.focused;
    if(listening)for(unsigned j=0;j<s->staging.count;j++){
        Node *n=&s->staging.nodes[j],*prev=node(&s->published,n->id);
        if(prev&&prev->kind==n->kind){
            if(prev->enabled!=n->enabled)changes[count++]=(struct Change){n->id,UIA_IsEnabledPropertyId,prev->enabled,n->enabled};
            if((n->kind==3||n->kind==4)&&prev->checked!=n->checked)changes[count++]=(struct Change){n->id,UIA_ToggleToggleStatePropertyId,prev->checked,n->checked};
        }
    }
    clear_values(&s->published);
    s->published.count=s->staging.count;s->published.focused=s->staging.focused;
    memcpy(s->published.nodes,s->staging.nodes,s->staging.count*sizeof(Node));
    // Transfer ownership of staged values; the next begin must not free them.
    s->staging.count=0;
    uint32_t now=s->published.focused;int changed=old!=now&&node(&s->published,now)!=NULL;
    ReleaseSRWLockExclusive(&s->lock);
    if(listening){
        if(changed){Provider *p=provider(s,now);if(p){if(keyboard_focus(p,s->hwnd))UiaRaiseAutomationEvent(&p->simple,UIA_AutomationFocusChangedEventId);drop(p);}}
        for(unsigned j=0;j<count;j++){
            struct Change *c=&changes[j];Provider *p=provider(s,c->id);if(!p)continue;
            VARIANT a,b;VariantInit(&a);VariantInit(&b);
            if(c->property==UIA_IsEnabledPropertyId){set_bool(&a,c->old_value);set_bool(&b,c->new_value);}
            else{set_int(&a,c->old_value?ToggleState_On:ToggleState_Off);set_int(&b,c->new_value?ToggleState_On:ToggleState_Off);}
            UiaRaiseAutomationPropertyChangedEvent(&p->simple,c->property,a,b);drop(p);
        }
    }
    state_unref(s);
}
int access_enabled(AccessibleState *s,uint32_t id,int invoke){
    if(!s)return 0;AcquireSRWLockShared(&s->lock);
    Node *n=node(&s->published,id);int eligible=n&&n->enabled&&(!invoke||n->kind==2||n->kind==3||n->kind==4);
    ReleaseSRWLockShared(&s->lock);return eligible;
}
LRESULT access_getobject(AccessibleState *s,WPARAM wp,LPARAM lp){
    if(!s||lp!=UiaRootObjectId)return 0;
    Provider *p=provider(s,0);if(!p)return 0;
    LRESULT r=UiaReturnRawElementProvider(s->hwnd,wp,lp,&p->simple);drop(p);return r;
}
