// Headless provider regression: hidden synthetic HWND, no desktop or real data.
#include "../native/accessibility.c"
#include <stdio.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"tab provider QA failure line %d: %s\n",__LINE__,#x);return 1;}}while(0)
static int tab(AccessibleState *s,uint32_t id,uint32_t parent,int selected,int enabled){
    return access_add_tab(s,id,parent,(const uint8_t*)"Fixture",7,0,0,100,25,enabled,selected);
}
static int child_id(IRawElementProviderFragment *fragment,uint32_t id){
    if(!fragment)return 0;Provider *p=OBJ(fragment,fragment);int matches=p->id==id;IRawElementProviderFragment_Release(fragment);return matches;
}
static int selected_id(ISelectionProvider *p,uint32_t expected){
    SAFEARRAY *a=NULL;if(FAILED(ISelectionProvider_GetSelection(p,&a))||!a)return 0;
    LONG lower=0,upper=-1;SafeArrayGetLBound(a,1,&lower);SafeArrayGetUBound(a,1,&upper);
    int ok=upper-lower+1==(expected?1:0);
    if(ok&&expected){IUnknown *item=NULL;ok=SUCCEEDED(SafeArrayGetElement(a,&lower,&item))&&item&&OBJ((IRawElementProviderSimple*)item,simple)->id==expected;if(item)IUnknown_Release(item);}
    SafeArrayDestroy(a);return ok;
}
int main(void){
    HWND hwnd=CreateWindowExW(0,L"STATIC",L"Hidden synthetic tab provider",WS_POPUP,0,0,300,200,NULL,NULL,GetModuleHandleW(NULL),NULL);
    CHECK(hwnd);CHECK(!IsWindowVisible(hwnd));AccessibleState *s=access_new(hwnd,71);CHECK(s);
    access_begin(s,11);
    CHECK(access_add(s,1,2,(const uint8_t*)"Button",6,0,0,50,20,1,0));
    CHECK(!tab(s,5,99,1,1));CHECK(tab(s,10,0,0,1));CHECK(!tab(s,10,0,0,1));
    CHECK(tab(s,11,10,1,1));CHECK(!tab(s,12,10,1,1));CHECK(tab(s,12,10,0,1));
    CHECK(tab(s,20,0,0,0));CHECK(tab(s,21,20,1,1));
    CHECK(!access_add(s,9,9,(const uint8_t*)"Wrong",5,0,0,50,20,1,0));access_commit(s);
    CHECK(s->published.focused==11);CHECK(!node(&s->published,21)->enabled);
    Provider *root=provider(s,0),*g=provider(s,10),*a=provider(s,11),*b=provider(s,12),*disabled=provider(s,21);CHECK(root&&g&&a&&b&&disabled);
    VARIANT v;VariantInit(&v);CHECK(SUCCEEDED(property(&g->simple,UIA_ControlTypePropertyId,&v))&&v.lVal==UIA_TabControlTypeId);VariantClear(&v);
    CHECK(SUCCEEDED(property(&a->simple,UIA_ControlTypePropertyId,&v))&&v.lVal==UIA_TabItemControlTypeId);VariantClear(&v);
    CHECK(SUCCEEDED(property(&g->simple,UIA_IsKeyboardFocusablePropertyId,&v))&&v.boolVal==VARIANT_FALSE);VariantClear(&v);
    IUnknown *pat=NULL;CHECK(SUCCEEDED(pattern(&a->simple,UIA_InvokePatternId,&pat))&&!pat);
    CHECK(SUCCEEDED(pattern(&a->simple,UIA_SelectionItemPatternId,&pat))&&pat);IUnknown_Release(pat);
    CHECK(SUCCEEDED(pattern(&g->simple,UIA_SelectionPatternId,&pat))&&pat);IUnknown_Release(pat);
    IRawElementProviderFragment *frag=NULL;
    CHECK(SUCCEEDED(navigate(&root->fragment,NavigateDirection_FirstChild,&frag))&&child_id(frag,1));
    CHECK(SUCCEEDED(navigate(&g->fragment,NavigateDirection_FirstChild,&frag))&&child_id(frag,11));
    CHECK(SUCCEEDED(navigate(&g->fragment,NavigateDirection_LastChild,&frag))&&child_id(frag,12));
    CHECK(SUCCEEDED(navigate(&a->fragment,NavigateDirection_Parent,&frag))&&child_id(frag,10));
    CHECK(SUCCEEDED(navigate(&a->fragment,NavigateDirection_NextSibling,&frag))&&child_id(frag,12));
    CHECK(SUCCEEDED(navigate(&b->fragment,NavigateDirection_NextSibling,&frag))&&!frag);
    CHECK(SUCCEEDED(navigate(&g->fragment,NavigateDirection_NextSibling,&frag))&&child_id(frag,20));
    CHECK(selected_id(&g->selection,11));BOOL flag=FALSE;
    CHECK(SUCCEEDED(ISelectionProvider_get_CanSelectMultiple(&g->selection,&flag))&&!flag);
    CHECK(SUCCEEDED(ISelectionProvider_get_IsSelectionRequired(&g->selection,&flag))&&flag);
    CHECK(SUCCEEDED(ISelectionItemProvider_get_IsSelected(&a->selection_item,&flag))&&flag);
    CHECK(SUCCEEDED(ISelectionItemProvider_get_IsSelected(&b->selection_item,&flag))&&!flag);
    IRawElementProviderSimple *container=NULL;CHECK(SUCCEEDED(ISelectionItemProvider_get_SelectionContainer(&b->selection_item,&container))&&container&&OBJ(container,simple)->id==10);IRawElementProviderSimple_Release(container);
    CHECK(ISelectionItemProvider_AddToSelection(&b->selection_item)==UIA_E_INVALIDOPERATION);
    CHECK(ISelectionItemProvider_RemoveFromSelection(&a->selection_item)==UIA_E_INVALIDOPERATION);
    CHECK(SUCCEEDED(ISelectionItemProvider_RemoveFromSelection(&b->selection_item)));
    CHECK(ISelectionItemProvider_Select(&disabled->selection_item)==UIA_E_ELEMENTNOTENABLED);
    CHECK(!access_enabled(s,10,0)&&!access_enabled(s,12,1)&&access_select_enabled(s,12,0));
    CHECK(SUCCEEDED(ISelectionItemProvider_Select(&b->selection_item)));MSG m={0};CHECK(PeekMessageW(&m,hwnd,KUI_ACCESS_SELECT,KUI_ACCESS_SELECT,PM_REMOVE)&&m.wParam==12&&m.lParam==71);
    CHECK(selected_id(&g->selection,11));CHECK(!access_select_enabled(s,12,1)); // request does not mutate model
    access_begin(s,0);CHECK(tab(s,10,0,0,1));CHECK(tab(s,11,10,0,1));CHECK(tab(s,12,10,1,1));access_commit(s);
    CHECK(s->published.focused==0&&selected_id(&g->selection,12)&&!access_select_enabled(s,12,0));
    CHECK(SUCCEEDED(ISelectionItemProvider_Select(&b->selection_item)));CHECK(!PeekMessageW(&m,hwnd,KUI_ACCESS_SELECT,KUI_ACCESS_SELECT,PM_REMOVE));
    access_begin(s,10);CHECK(tab(s,10,0,0,1));CHECK(tab(s,11,10,0,1));CHECK(tab(s,12,10,0,1));access_commit(s);
    CHECK(s->published.focused==0&&selected_id(&g->selection,0));
    CHECK(SUCCEEDED(ISelectionProvider_get_IsSelectionRequired(&g->selection,&flag))&&!flag);
    CHECK(SUCCEEDED(ISelectionItemProvider_AddToSelection(&b->selection_item)));CHECK(PeekMessageW(&m,hwnd,KUI_ACCESS_SELECT_ADD,KUI_ACCESS_SELECT_ADD,PM_REMOVE)&&m.wParam==12);CHECK(access_select_enabled(s,12,1));
    access_begin(s,12);CHECK(access_add(s,12,2,(const uint8_t*)"Button",6,0,0,50,20,1,0));access_commit(s);
    CHECK(!access_select_enabled(s,12,0)&&FAILED(ISelectionItemProvider_Select(&b->selection_item)));
    CHECK(FAILED(ISelectionItemProvider_get_IsSelected(&b->selection_item,&flag)));
    CHECK(FAILED(ISelectionProvider_get_IsSelectionRequired(&g->selection,&flag)));
    access_destroy(s);CHECK(FAILED(ISelectionItemProvider_Select(&b->selection_item)));
    drop(root);drop(g);drop(a);drop(b);drop(disabled);DestroyWindow(hwnd);
    puts("Hidden UIA tab provider: roles, parent/siblings, single-selection, immutable request, clear focus, disabled/stale rejection passed");return 0;
}
