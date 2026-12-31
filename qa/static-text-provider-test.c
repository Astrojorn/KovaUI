// Headless white-box provider test. Stub the three UIA notification calls only
// in this translation unit; production snapshot/property/event logic is real.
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
static int listening=1,live_events,name_events,setting_events,unexpected;
static WCHAR before_name[256],after_name[256],announced[256];
static BOOL WINAPI fixture_listening(void){return listening;}
static HRESULT WINAPI fixture_event(IRawElementProviderSimple *p,EVENTID id){
    if(id!=UIA_LiveRegionChangedEventId){unexpected++;return S_OK;}
    VARIANT current;VariantInit(&current);
    if(FAILED(IRawElementProviderSimple_GetPropertyValue(p,UIA_NamePropertyId,&current))||current.vt!=VT_BSTR)unexpected++;
    else{live_events++;wcsncpy(announced,current.bstrVal,255);announced[255]=0;}
    VariantClear(&current);return S_OK;
}
static HRESULT WINAPI fixture_property(IRawElementProviderSimple *p,PROPERTYID id,VARIANT before,VARIANT after){
    if(id==UIA_NamePropertyId){
        VARIANT current;VariantInit(&current);
        if(before.vt!=VT_BSTR||after.vt!=VT_BSTR||FAILED(IRawElementProviderSimple_GetPropertyValue(p,id,&current))||current.vt!=VT_BSTR||wcscmp(current.bstrVal,after.bstrVal))unexpected++;
        else{name_events++;wcsncpy(before_name,before.bstrVal,255);before_name[255]=0;wcsncpy(after_name,after.bstrVal,255);after_name[255]=0;}
        VariantClear(&current);
    }else if(id==UIA_LiveSettingPropertyId&&before.vt==VT_I4&&after.vt==VT_I4)setting_events++;
    else unexpected++;
    return S_OK;
}
#define UiaClientsAreListening fixture_listening
#define UiaRaiseAutomationEvent fixture_event
#define UiaRaiseAutomationPropertyChangedEvent fixture_property
#include "../native/accessibility.c"
#define CHECK(x) do{if(!(x)){fprintf(stderr,"static text provider QA %d: %s\n",__LINE__,#x);goto done;}}while(0)
static int text(AccessibleState *s,uint32_t id,const char *value,int live){return access_add_text(s,id,(const uint8_t*)value,strlen(value),10,20,200,30,live);}
static int int_prop(Provider *p,PROPERTYID id,int expected){VARIANT v;VariantInit(&v);HRESULT hr=property(&p->simple,id,&v);int ok=SUCCEEDED(hr)&&v.vt==VT_I4&&v.lVal==expected;VariantClear(&v);return ok;}
static int bool_prop(Provider *p,PROPERTYID id,int expected){VARIANT v;VariantInit(&v);HRESULT hr=property(&p->simple,id,&v);int ok=SUCCEEDED(hr)&&v.vt==VT_BOOL&&!!v.boolVal==!!expected;VariantClear(&v);return ok;}
static int string_prop(Provider *p,PROPERTYID id,const WCHAR *expected){VARIANT v;VariantInit(&v);HRESULT hr=property(&p->simple,id,&v);int ok=SUCCEEDED(hr)&&v.vt==VT_BSTR&&!wcscmp(v.bstrVal,expected);VariantClear(&v);return ok;}
static int no_pattern(Provider *p,PATTERNID id){IUnknown *out=NULL;HRESULT hr=pattern(&p->simple,id,&out);if(out)IUnknown_Release(out);return SUCCEEDED(hr)&&!out;}
static int runtime_matches(Provider *p){SAFEARRAY *a=NULL;if(FAILED(runtime_id(&p->fragment,&a))||!a)return 0;LONG expected[3]={UiaAppendRuntimeId,42,(LONG)p->id};int good=1;for(LONG i=0;i<3;i++){LONG got=0;if(FAILED(SafeArrayGetElement(a,&i,&got))||got!=expected[i])good=0;}SafeArrayDestroy(a);return good;}
int main(void){
    AccessibleState *s=access_new((HWND)(uintptr_t)1,42);Provider *label=NULL,*status=NULL;int result=1;CHECK(s);
    access_begin(s,11); // deliberately attempt to focus a static text ID
    CHECK(!access_add(s,99,1,(const uint8_t*)"implicit",8,0,0,20,20,1,0));
    CHECK(text(s,11,"Label A",0)&&text(s,12,"Index partial",1));
    CHECK(!text(s,11,"duplicate",2)&&!text(s,0,"zero",1)&&!text(s,13,"bad live",3)&&!text(s,13,"",0));
    const uint8_t nul[]={ 'a',0,'b' },bad[]={0xff,0xfe};CHECK(!access_add_text(s,13,nul,sizeof nul,0,0,20,20,0)&&!access_add_text(s,13,bad,sizeof bad,0,0,20,20,0));
    char long_name[256];memset(long_name,'x',sizeof long_name);CHECK(!access_add_text(s,13,(const uint8_t*)long_name,sizeof long_name,0,0,20,20,0));
    CHECK(!access_add_text(s,13,(const uint8_t*)"x",1,0,0,0,20,0));
    access_commit(s);CHECK(s->published.count==2&&s->published.focused==0&&live_events==0&&name_events==0&&setting_events==0);
    label=provider(s,11);status=provider(s,12);CHECK(label&&status);
    CHECK(int_prop(label,UIA_ControlTypePropertyId,UIA_TextControlTypeId)&&int_prop(status,UIA_ControlTypePropertyId,UIA_TextControlTypeId));
    CHECK(string_prop(label,UIA_NamePropertyId,L"Label A")&&string_prop(status,UIA_NamePropertyId,L"Index partial")&&string_prop(status,UIA_AutomationIdPropertyId,L"kui-12"));
    CHECK(int_prop(label,UIA_LiveSettingPropertyId,0)&&int_prop(status,UIA_LiveSettingPropertyId,1));
    CHECK(bool_prop(status,UIA_IsEnabledPropertyId,1)&&bool_prop(status,UIA_IsControlElementPropertyId,1)&&bool_prop(status,UIA_IsContentElementPropertyId,1));
    CHECK(bool_prop(status,UIA_IsKeyboardFocusablePropertyId,0)&&bool_prop(status,UIA_HasKeyboardFocusPropertyId,0));
    CHECK(no_pattern(status,UIA_InvokePatternId)&&no_pattern(status,UIA_TogglePatternId)&&no_pattern(status,UIA_ValuePatternId)&&no_pattern(status,UIA_TextPatternId));
    void *inv=NULL;CHECK(qi(status,&IID_IInvokeProvider,&inv)==E_NOINTERFACE&&!inv);CHECK(set_focus(&status->fragment)==(HRESULT)UIA_E_NOTSUPPORTED&&!access_enabled(s,12,0)&&!access_enabled(s,12,1));
    CHECK(runtime_matches(label)&&runtime_matches(status));
    // Two staging passes, one publication; only final name should be notified.
    access_begin(s,0);CHECK(text(s,11,"discarded",0)&&text(s,12,"discarded",1));
    access_begin(s,0);CHECK(text(s,11,"Label B",0)&&text(s,12,"Index complete",1));
    access_commit(s);
    CHECK(name_events==1&&live_events==1&&setting_events==0&&!unexpected&&!wcscmp(before_name,L"Label A")&&!wcscmp(after_name,L"Label B")&&!wcscmp(announced,L"Index complete"));
    CHECK(string_prop(status,UIA_NamePropertyId,L"Index complete")&&runtime_matches(status));
    // Repaint with same text and changed live policy: policy property only.
    access_begin(s,0);CHECK(text(s,11,"Label B",0)&&text(s,12,"Index complete",2));access_commit(s);
    CHECK(name_events==1&&live_events==1&&setting_events==1&&int_prop(status,UIA_LiveSettingPropertyId,2));
    access_begin(s,0);CHECK(text(s,11,"Label B",0)&&text(s,12,"Index complete",2));access_commit(s);CHECK(live_events==1&&name_events==1&&setting_events==1);
    access_begin(s,0);CHECK(text(s,11,"Label B",0)&&text(s,12,"Index error",2));access_commit(s);CHECK(live_events==2&&name_events==1&&setting_events==1&&!wcscmp(announced,L"Index error"));
    // No installed UIA client => no event allocation; later same snapshot is silent.
    listening=0;access_begin(s,0);CHECK(text(s,11,"Label C",0)&&text(s,12,"Private opt-in text",2));access_commit(s);
    listening=1;access_begin(s,0);CHECK(text(s,11,"Label C",0)&&text(s,12,"Private opt-in text",2));access_commit(s);CHECK(name_events==1&&live_events==2);
    // Revocation and re-opt-in are silent and old provider becomes unavailable while removed.
    access_begin(s,0);CHECK(text(s,11,"Label C",0));access_commit(s);VARIANT removed;VariantInit(&removed);CHECK(property(&status->simple,UIA_NamePropertyId,&removed)==(HRESULT)UIA_E_ELEMENTNOTAVAILABLE);VariantClear(&removed);
    access_begin(s,0);CHECK(text(s,11,"Label C",0)&&text(s,12,"Initial again",1));access_commit(s);
    CHECK(name_events==1&&live_events==2&&setting_events==1&&!unexpected&&string_prop(status,UIA_NamePropertyId,L"Initial again")&&runtime_matches(status));
    // Full bounded snapshot: every changed label gets exactly one notification
    // and no over-capacity nodes are published. Initial visibility stays silent.
    access_begin(s,0);
    for(unsigned j=0;j<A11Y_MAX;j++)CHECK(text(s,1000+j,"First",0));
    CHECK(!text(s,1000+A11Y_MAX,"Overflow",0));access_commit(s);
    CHECK(s->published.count==A11Y_MAX&&name_events==1&&live_events==2&&setting_events==1);
    access_begin(s,0);for(unsigned j=0;j<A11Y_MAX;j++)CHECK(text(s,1000+j,"Second",1));access_commit(s);
    CHECK(name_events==1&&live_events==2+A11Y_MAX&&setting_events==1+A11Y_MAX&&!unexpected);
    access_begin(s,0);for(unsigned j=0;j<A11Y_MAX;j++)CHECK(text(s,1000+j,"Third",0));access_commit(s);
    CHECK(name_events==1+A11Y_MAX&&live_events==2+A11Y_MAX&&setting_events==1+2*A11Y_MAX&&!unexpected);
    printf("Static UIA provider: Name/role/live/focus/pattern privacy, stable runtime IDs, %d Name event, %d live events, %d setting event; duplicate/init/revoke silent; bounded 128-node stress passed\n",name_events,live_events,setting_events);result=0;
done:
    if(label)drop(label);if(status)drop(status);if(s)access_destroy(s);return result;
}
