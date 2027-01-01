// Hidden own HWND and real server-side IRangeValueProvider. No physical input or visible window.
#include "../native/accessibility.c"
#include <stdio.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"range UIA QA line %d: %s\n",__LINE__,#x);result=1;goto done;}}while(0)
static int stage(AccessibleState*s,uint32_t session,uint64_t revision,int enabled,int readonly,int value){
    access_begin(s,7);if(!access_add_range(s,7,session,revision,(const uint8_t*)"Volume",6,0,0,100,40,enabled,readonly,-15,105,5,value))return 0;access_commit(s);return 1;
}
static int pattern_is(Provider*p,PATTERNID id,int expected){IUnknown*q=NULL;HRESULT hr=IRawElementProviderSimple_GetPatternProvider(&p->simple,id,&q);int ok=SUCCEEDED(hr)&&((q!=NULL)==expected);if(q)IUnknown_Release(q);return ok;}
static int double_prop(Provider*p,PROPERTYID id,double expect){VARIANT v;VariantInit(&v);HRESULT hr=IRawElementProviderSimple_GetPropertyValue(&p->simple,id,&v);int ok=SUCCEEDED(hr)&&v.vt==VT_R8&&v.dblVal==expect;VariantClear(&v);return ok;}
int main(void){
    int result=0;HWND h=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"STATIC",L"hidden range UIA",WS_POPUP,0,0,200,160,NULL,NULL,GetModuleHandleW(NULL),NULL);
    AccessibleState*s=NULL;Provider *p=NULL,*fresh=NULL,*readonly=NULL,*disabled=NULL;IUnknown *pattern_obj=NULL;SAFEARRAY *runtime=NULL;
    CHECK(h&&!IsWindowVisible(h)&&GetFocus()!=h&&GetForegroundWindow()!=h);s=access_new(h,77);CHECK(s);
    access_begin(s,7);CHECK(!access_add_range(s,7,0,1,(const uint8_t*)"Bad",3,0,0,100,40,1,0,0,10,5,5));
    CHECK(!access_add_range(s,7,1,1,(const uint8_t*)"Bad",3,0,0,100,40,1,0,0,12,5,5));
    CHECK(!access_add_range(s,7,1,1,(const uint8_t*)"Bad",3,0,0,100,40,1,0,0,10,5,3));
    CHECK(stage(s,41,10,1,0,10));p=provider_current(s,7);CHECK(p);
    VARIANT role;VariantInit(&role);CHECK(SUCCEEDED(IRawElementProviderSimple_GetPropertyValue(&p->simple,UIA_ControlTypePropertyId,&role))&&role.vt==VT_I4&&role.lVal==UIA_SliderControlTypeId);VariantClear(&role);
    CHECK(pattern_is(p,UIA_RangeValuePatternId,1)&&pattern_is(p,UIA_ValuePatternId,0)&&pattern_is(p,UIA_InvokePatternId,0)&&pattern_is(p,UIA_TogglePatternId,0));
    CHECK(SUCCEEDED(IRawElementProviderSimple_GetPatternProvider(&p->simple,UIA_RangeValuePatternId,&pattern_obj))&&pattern_obj);
    CHECK(SUCCEEDED(IRawElementProviderFragment_GetRuntimeId(&p->fragment,&runtime))&&runtime&&runtime->rgsabound[0].cElements==6);
    IRangeValueProvider *rv=(IRangeValueProvider*)pattern_obj;double v=0;BOOL ro=TRUE;
    CHECK(SUCCEEDED(IRangeValueProvider_get_Value(rv,&v))&&v==10);
    CHECK(SUCCEEDED(IRangeValueProvider_get_Minimum(rv,&v))&&v==-15);
    CHECK(SUCCEEDED(IRangeValueProvider_get_Maximum(rv,&v))&&v==105);
    CHECK(SUCCEEDED(IRangeValueProvider_get_SmallChange(rv,&v))&&v==5);
    CHECK(SUCCEEDED(IRangeValueProvider_get_LargeChange(rv,&v))&&v==50);
    CHECK(SUCCEEDED(IRangeValueProvider_get_IsReadOnly(rv,&ro))&&!ro);
    CHECK(double_prop(p,UIA_RangeValueValuePropertyId,10)&&double_prop(p,UIA_RangeValueSmallChangePropertyId,5));
    CHECK(!access_enabled(s,7,1)); // never legacy Invoke
    uint32_t serial=s->serial;CHECK(FAILED(IRangeValueProvider_SetValue(rv,NAN))&&FAILED(IRangeValueProvider_SetValue(rv,106))&&FAILED(IRangeValueProvider_SetValue(rv,-16))&&s->serial==serial);
    CHECK(SUCCEEDED(IRangeValueProvider_SetValue(rv,11))&&s->serial==serial); // quantized no-op
    CHECK(SUCCEEDED(IRangeValueProvider_SetValue(rv,12.6)));serial=s->serial;
    CHECK(access_range_id(s,serial)==7&&!access_range_id(s,serial));
    KuiRangeAction a=access_take_range(s,serial,7,41,10,-15,105,5,10);
    CHECK(a.valid&&a.value==15&&!access_take_range(s,serial,7,41,10,-15,105,5,10).valid);
    CHECK(SUCCEEDED(IRangeValueProvider_get_Value(rv,&v))&&v==10); // request did not fake state
    CHECK(stage(s,41,11,1,0,15)&&SUCCEEDED(IRangeValueProvider_get_Value(rv,&v))&&v==15);
    CHECK(SUCCEEDED(IRangeValueProvider_SetValue(rv,24.9)));serial=s->serial;CHECK(stage(s,41,11,1,0,15));
    CHECK(access_range_id(s,serial)==7);a=access_take_range(s,serial,7,41,11,-15,105,5,15);CHECK(a.valid&&a.value==25);
    CHECK(SUCCEEDED(IRangeValueProvider_SetValue(rv,40)));serial=s->serial;CHECK(access_range_id(s,serial)==7);
    CHECK(!access_take_range(s,serial,7,41,12,-15,105,5,20).valid); // live model changed before publication
    CHECK(SUCCEEDED(IRangeValueProvider_SetValue(rv,45)));serial=s->serial;CHECK(stage(s,41,12,1,0,20));CHECK(!access_range_id(s,serial)); // new publication
    CHECK(SUCCEEDED(IRangeValueProvider_SetValue(rv,55)));serial=s->serial;access_begin(s,0);access_commit(s);CHECK(!access_range_id(s,serial));
    CHECK(stage(s,41,1,1,0,10)); // even reused session after removal cannot revive old provider
    CHECK(FAILED(IRangeValueProvider_get_Value(rv,&v))&&FAILED(IRangeValueProvider_SetValue(rv,40)));
    fresh=provider_current(s,7);CHECK(fresh&&fresh->range_incarnation!=p->range_incarnation);
    CHECK(stage(s,42,1,1,1,10));readonly=provider_current(s,7);CHECK(readonly);
    CHECK(SUCCEEDED(IRangeValueProvider_get_IsReadOnly(&readonly->range,&ro))&&ro&&FAILED(IRangeValueProvider_SetValue(&readonly->range,20)));
    CHECK(stage(s,43,1,0,0,10));disabled=provider_current(s,7);CHECK(disabled);
    CHECK(IRangeValueProvider_SetValue(&disabled->range,20)==(HRESULT)UIA_E_ELEMENTNOTENABLED);
    CHECK(!IsWindowVisible(h)&&GetFocus()!=h&&GetForegroundWindow()!=h);
    puts("PASS: native Slider control type, real RangeValue, quantized request, current snapshot/session/incarnation guard, disabled and readonly; hidden HWND.");
done:
    if(runtime)SafeArrayDestroy(runtime);if(pattern_obj)IUnknown_Release(pattern_obj);
    if(disabled)drop(disabled);if(readonly)drop(readonly);if(fresh)drop(fresh);if(p)drop(p);
    if(s)access_destroy(s);if(h)DestroyWindow(h);return result;
}