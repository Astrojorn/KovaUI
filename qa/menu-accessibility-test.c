// Hidden own HWND, actual server-side fragment/pattern semantics. No SetFocus, physical input or visible GUI.
#include "../native/accessibility.c"
#include <stdio.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"menu UIA QA line %d: %s\n",__LINE__,#x);result=1;goto done;}}while(0)
static int add(AccessibleState*s,uint32_t id,uint32_t parent,uint32_t session,int kind,int enabled,int submenu,int expanded){return access_add_menu(s,id,parent,session,kind,(const uint8_t*)"item",4,0,0,120,80,enabled,submenu,expanded);}
static int stage(AccessibleState*s,uint32_t session,int expanded,int child){access_begin(s,2);if(!add(s,1,0,session,KUI_KIND_MENU,1,0,0)||!add(s,2,1,session,KUI_KIND_MENU_ITEM,1,0,0)||!add(s,3,1,session,KUI_KIND_MENU_ITEM,1,1,expanded)||!add(s,4,1,session,KUI_KIND_MENU_ITEM,0,0,0))return 0;if(child&&(!add(s,5,3,session,KUI_KIND_MENU,1,0,0)||!add(s,6,5,session,KUI_KIND_MENU_ITEM,1,0,0)))return 0;access_commit(s);return 1;}
static int role(Provider*p,CONTROLTYPEID kind){VARIANT v;VariantInit(&v);HRESULT hr=IRawElementProviderSimple_GetPropertyValue(&p->simple,UIA_ControlTypePropertyId,&v);int ok=SUCCEEDED(hr)&&v.vt==VT_I4&&v.lVal==kind;VariantClear(&v);return ok;}
static int pattern_available(Provider*p,PATTERNID pattern_id,int expected){IUnknown *q=NULL;HRESULT hr=IRawElementProviderSimple_GetPatternProvider(&p->simple,pattern_id,&q);int ok=SUCCEEDED(hr)&&(q!=NULL)==expected;if(q)IUnknown_Release(q);return ok;}
int main(void){int result=0;HWND h=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"STATIC",L"hidden menu UIA",WS_POPUP,0,0,200,160,NULL,NULL,GetModuleHandleW(NULL),NULL);AccessibleState*s=NULL;Provider *menu=NULL,*leaf=NULL,*branch=NULL,*disabled=NULL,*fresh=NULL;IRawElementProviderFragment *child=NULL;SAFEARRAY *runtime=NULL;
    CHECK(h&&!IsWindowVisible(h)&&GetFocus()!=h&&GetForegroundWindow()!=h);s=access_new(h,77);CHECK(s);CHECK(stage(s,41,0,0));
    menu=provider_current(s,1);leaf=provider_current(s,2);branch=provider_current(s,3);disabled=provider_current(s,4);CHECK(menu&&leaf&&branch&&disabled);
    CHECK(role(menu,UIA_MenuControlTypeId)&&role(leaf,UIA_MenuItemControlTypeId)&&role(branch,UIA_MenuItemControlTypeId));
    CHECK(pattern_available(menu,UIA_InvokePatternId,0)&&pattern_available(leaf,UIA_InvokePatternId,1)&&pattern_available(leaf,UIA_ExpandCollapsePatternId,0)&&pattern_available(branch,UIA_InvokePatternId,0)&&pattern_available(branch,UIA_ExpandCollapsePatternId,1));
    enum ExpandCollapseState state;CHECK(SUCCEEDED(IExpandCollapseProvider_get_ExpandCollapseState(&branch->expand,&state))&&state==ExpandCollapseState_Collapsed);
    CHECK(SUCCEEDED(IInvokeProvider_Invoke(&leaf->invoke)));uint32_t serial=s->serial;MenuRequest act=access_menu_take(s,serial);CHECK(act.id==2&&act.session==41&&act.kind==MENU_INVOKE&&!access_menu_take(s,serial).id);
    CHECK(FAILED(IInvokeProvider_Invoke(&disabled->invoke)));CHECK(SUCCEEDED(IRawElementProviderFragment_SetFocus(&branch->fragment)));act=access_menu_take(s,s->serial);CHECK(act.id==3&&act.session==41&&act.kind==MENU_FOCUS);CHECK(FAILED(IRawElementProviderFragment_SetFocus(&menu->fragment)));
    CHECK(!access_enabled(s,2,1)&&!access_enabled(s,3,0)); // typed only, legacy access message refused
    CHECK(SUCCEEDED(IExpandCollapseProvider_Expand(&branch->expand)));act=access_menu_take(s,s->serial);CHECK(act.id==3&&act.kind==MENU_EXPAND);CHECK(SUCCEEDED(IExpandCollapseProvider_get_ExpandCollapseState(&branch->expand,&state))&&state==ExpandCollapseState_Collapsed); // no fake state
    CHECK(stage(s,41,1,1));CHECK(SUCCEEDED(IExpandCollapseProvider_get_ExpandCollapseState(&branch->expand,&state))&&state==ExpandCollapseState_Expanded);
    CHECK(SUCCEEDED(IRawElementProviderFragment_Navigate(&branch->fragment,NavigateDirection_FirstChild,&child))&&child);CHECK(OBJ(child,fragment)->id==5&&OBJ(child,fragment)->menu_session==41);IRawElementProviderFragment_Release(child);child=NULL;
    CHECK(SUCCEEDED(IExpandCollapseProvider_Collapse(&branch->expand)));serial=s->serial;CHECK(stage(s,42,0,0));CHECK(!access_menu_take(s,serial).id);CHECK(FAILED(IInvokeProvider_Invoke(&leaf->invoke))&&FAILED(IExpandCollapseProvider_Collapse(&branch->expand)));CHECK(!copy_node(menu,NULL,NULL));
    fresh=provider_current(s,2);CHECK(fresh&&fresh->menu_session==42&&SUCCEEDED(IRawElementProviderFragment_GetRuntimeId(&fresh->fragment,&runtime)));LONG upper=0;CHECK(SUCCEEDED(SafeArrayGetUBound(runtime,1,&upper))&&upper==3);LONG idx=3,value=0;CHECK(SUCCEEDED(SafeArrayGetElement(runtime,&idx,&value))&&value==42);SafeArrayDestroy(runtime);runtime=NULL;
    // Malformed host declares expanded without actual submenu: no fake ExpandCollapse/Invoke.
    CHECK(stage(s,42,1,0));Provider *incomplete=provider_current(s,3);CHECK(incomplete&&pattern_available(incomplete,UIA_ExpandCollapsePatternId,0)&&pattern_available(incomplete,UIA_InvokePatternId,0));drop(incomplete);
    access_begin(s,2);access_commit(s);CHECK(s->published.focused==0&&!copy_node(fresh,NULL,NULL));CHECK(!IsWindowVisible(h)&&GetFocus()!=h&&GetForegroundWindow()!=h);
    puts("Menu UIA: real Menu/MenuItem role and hierarchy, leaf Invoke, actual submenu ExpandCollapse, typed focus/session revoke, incomplete branch refusal and dismissal passed");
done:if(runtime)SafeArrayDestroy(runtime);if(child)IRawElementProviderFragment_Release(child);if(fresh)drop(fresh);if(disabled)drop(disabled);if(branch)drop(branch);if(leaf)drop(leaf);if(menu)drop(menu);if(s)access_destroy(s);if(h)DestroyWindow(h);return result;
}
