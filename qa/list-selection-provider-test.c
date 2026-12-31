// Direct native provider regression, synthetic hidden HWND only.
#include "../native/accessibility.c"
#include <stdio.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"list provider QA failure line %d: %s\n",__LINE__,#x);return 1;}}while(0)
static int list(AccessibleState *s,uint32_t id,uint32_t parent,int selected,int multiple,int enabled){
    return access_add_list(s,id,parent,(const uint8_t*)"Synthetic card",14,0,0,100,30,enabled,selected,multiple);
}
static int selected_ids(ISelectionProvider *p,const uint32_t *ids,unsigned expected){
    SAFEARRAY *a=NULL;if(FAILED(ISelectionProvider_GetSelection(p,&a))||!a)return 0;LONG first=0,last=-1;SafeArrayGetLBound(a,1,&first);SafeArrayGetUBound(a,1,&last);
    int ok=last-first+1==(LONG)expected;
    for(LONG x=0;ok&&x<(LONG)expected;x++){IUnknown *item=NULL;ok=SUCCEEDED(SafeArrayGetElement(a,&x,&item))&&item&&OBJ((IRawElementProviderSimple*)item,simple)->id==ids[x];if(item)IUnknown_Release(item);}
    SafeArrayDestroy(a);return ok;
}
static int message(HWND hwnd,UINT msg,uint32_t id){MSG m={0};return PeekMessageW(&m,hwnd,msg,msg,PM_REMOVE)&&m.wParam==id;}
int main(void){
    HWND hwnd=CreateWindowExW(0,L"STATIC",L"Hidden list selection fixture",WS_POPUP,0,0,300,200,NULL,NULL,GetModuleHandleW(NULL),NULL);
    CHECK(hwnd&&!IsWindowVisible(hwnd));AccessibleState *s=access_new(hwnd,42);CHECK(s);access_begin(s,11);
    CHECK(list(s,10,0,0,1,1));CHECK(list(s,11,10,1,0,1));CHECK(list(s,12,10,1,0,1));CHECK(list(s,13,10,0,0,1));
    CHECK(list(s,20,0,0,0,1));CHECK(list(s,21,20,1,0,1));CHECK(!list(s,22,20,1,0,1));CHECK(list(s,22,20,0,0,1));
    CHECK(!list(s,30,99,0,0,1));CHECK(!access_add_tab(s,31,10,(const uint8_t*)"Tab",3,0,0,30,30,1,0));access_commit(s);
    Provider *group=provider(s,10),*a=provider(s,11),*b=provider(s,12),*c=provider(s,13),*single=provider(s,22);CHECK(group&&a&&b&&c&&single);
    VARIANT v;VariantInit(&v);CHECK(SUCCEEDED(property(&group->simple,UIA_ControlTypePropertyId,&v))&&v.lVal==UIA_ListControlTypeId);VariantClear(&v);
    CHECK(SUCCEEDED(property(&a->simple,UIA_ControlTypePropertyId,&v))&&v.lVal==UIA_ListItemControlTypeId);VariantClear(&v);
    BOOL flag=FALSE;CHECK(SUCCEEDED(sel_multiple(&group->selection,&flag))&&flag);CHECK(SUCCEEDED(sel_required(&group->selection,&flag))&&!flag);
    uint32_t initial[]={11,12};CHECK(selected_ids(&group->selection,initial,2));IUnknown *pat=NULL;CHECK(SUCCEEDED(pattern(&a->simple,UIA_InvokePatternId,&pat))&&!pat);
    CHECK(SUCCEEDED(pattern(&a->simple,UIA_SelectionItemPatternId,&pat))&&pat);IUnknown_Release(pat);
    IRawElementProviderSimple *container=NULL;CHECK(SUCCEEDED(si_container(&b->selection_item,&container))&&container&&OBJ(container,simple)->id==10);IRawElementProviderSimple_Release(container);
    CHECK(SUCCEEDED(si_select(&a->selection_item))&&message(hwnd,KUI_ACCESS_SELECT,11));CHECK(access_select_enabled(s,11,0));
    CHECK(SUCCEEDED(si_additem(&c->selection_item))&&message(hwnd,KUI_ACCESS_SELECT_ADD,13));CHECK(access_select_enabled(s,13,1));
    CHECK(SUCCEEDED(si_remove(&b->selection_item))&&message(hwnd,KUI_ACCESS_SELECT_REMOVE,12));CHECK(access_select_enabled(s,12,2));
    CHECK(si_additem(&single->selection_item)==UIA_E_INVALIDOPERATION);CHECK(selected_ids(&group->selection,initial,2)); // native request is not commit
    access_begin(s,0);CHECK(list(s,10,0,0,1,1));CHECK(list(s,11,10,1,0,1));CHECK(list(s,12,10,0,0,1));CHECK(list(s,13,10,1,0,1));access_commit(s);
    uint32_t committed[]={11,13};CHECK(selected_ids(&group->selection,committed,2));CHECK(!access_select_enabled(s,13,1)&&!access_select_enabled(s,12,2));CHECK(!access_enabled(s,10,0)&&!access_enabled(s,11,1));
    access_begin(s,10);CHECK(list(s,10,0,0,1,1));CHECK(list(s,11,10,0,0,0));access_commit(s);
    CHECK(s->published.focused==0&&selected_ids(&group->selection,NULL,0));CHECK(si_select(&a->selection_item)==UIA_E_ELEMENTNOTENABLED);CHECK(FAILED(si_selected(&b->selection_item,&flag)));
    access_destroy(s);CHECK(FAILED(si_select(&a->selection_item)));drop(group);drop(a);drop(b);drop(c);drop(single);DestroyWindow(hwnd);
    puts("Hidden UIA List: multi selection, selection vs focus, replace/add/remove, stale/disabled and no Invoke passed");return 0;
}
