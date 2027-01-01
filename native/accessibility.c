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
#include <dwrite.h>
#include <stddef.h>
#include <stdint.h>
#include <math.h>
#include <wchar.h>
#include <string.h>
#include "accessibility.h"
#include "text_style.h"
#define A11Y_MAX 128
#define ACTION_MAX 16
#define KUI_KIND_TAB_LIST 9
#define KUI_KIND_TAB_ITEM 10
#define RICH_GEOMETRY_MAX 4097u
#define RICH_VIEW_MAX 2u
#define KUI_KIND_LIST 11
#define KUI_KIND_LIST_ITEM 12
#define KUI_KIND_MENU 13
#define KUI_KIND_MENU_ITEM 14
#define KUI_KIND_SLIDER 15
#define MENU_INVOKE 1
#define MENU_EXPAND 2
#define MENU_COLLAPSE 3
#define MENU_FOCUS 4
static int menu_kind(int kind){return kind==KUI_KIND_MENU||kind==KUI_KIND_MENU_ITEM;}
static int selection_group_kind(int kind){return kind==KUI_KIND_TAB_LIST||kind==KUI_KIND_LIST;}
static int selection_item_kind(int kind){return kind==KUI_KIND_TAB_ITEM||kind==KUI_KIND_LIST_ITEM;}
static int container_kind(int kind){return selection_group_kind(kind)||kind==KUI_KIND_MENU;}
typedef struct TextView {float x,y,w,h,size,scroll_x,scroll_y,wrap_width;int valid;} TextView;
typedef struct PendingTextAction {uint32_t serial,id;uint64_t revision;int kind,left,right,dispatched;uint64_t geometry_key;} PendingTextAction;
typedef struct PendingMenuAction {uint32_t serial,id,parent,session;int request;} PendingMenuAction;
typedef struct PendingRangeAction {uint32_t serial,id,session;uint64_t revision,incarnation;int32_t lower,upper,step,before,target;int dispatched;} PendingRangeAction;
typedef struct RichGeometry {volatile LONG refs;uint64_t key;size_t caret_count,cell_count;KuiRichGeometryCaret *carets;KuiRichGeometryCell *cells;} RichGeometry;
typedef struct Node {
    uint32_t id,parent;
    int kind,enabled,checked,live_setting,multiple;
    uint32_t menu_session;int menu_submenu,menu_broken;
    uint32_t range_session;uint64_t range_revision,range_incarnation;int32_t range_lower,range_upper,range_step,range_value;int range_readonly;
    float x,y,w,h;
    WCHAR name[256];
    WCHAR *value;
    int has_value;
    uint8_t *boundary;
    uint8_t *style;
    int units, left, right, document;
    uint64_t revision;
    TextView view;
    RichGeometry *rich;int rich_intent,rich_actions;
} Node;
typedef struct Snapshot { unsigned count; uint32_t focused; Node nodes[A11Y_MAX]; } Snapshot;
struct AccessibleState {
    volatile LONG refs;
    SRWLOCK lock;
    HWND hwnd;
    DWORD thread;
    uint32_t window_id;
    uint64_t revision;
    Snapshot published, staging;
    uint32_t serial;
    PendingTextAction actions[ACTION_MAX];
    PendingMenuAction menu_actions[ACTION_MAX];
    PendingRangeAction range_actions[ACTION_MAX];
};
typedef struct Provider {
    IRawElementProviderSimple simple;
    IRawElementProviderFragment fragment;
    IRawElementProviderFragmentRoot root;
    IInvokeProvider invoke;
    IToggleProvider toggle;
    IValueProvider value;
    IRangeValueProvider range;
    ITextProvider text;
    ISelectionProvider selection;
    ISelectionItemProvider selection_item;
    IExpandCollapseProvider expand;
    volatile LONG refs;
    AccessibleState *state;
    uint32_t id,menu_session,range_session;
    uint64_t range_incarnation;
} Provider;
static IRawElementProviderSimpleVtbl simple_v;
static IRawElementProviderFragmentVtbl fragment_v;
static IRawElementProviderFragmentRootVtbl root_v;
static IInvokeProviderVtbl invoke_v;
static IToggleProviderVtbl toggle_v;
static IValueProviderVtbl value_v;
static IRangeValueProviderVtbl range_value_v;
static ITextProviderVtbl text_v;
static ISelectionProviderVtbl selection_v;
static ISelectionItemProviderVtbl selection_item_v;
static IExpandCollapseProviderVtbl expand_v;
static RichGeometry *rich_retain(RichGeometry *g){if(g)InterlockedIncrement(&g->refs);return g;}
static void rich_release(RichGeometry *g){if(g&&!InterlockedDecrement(&g->refs))HeapFree(GetProcessHeap(),0,g);}
static void state_ref(AccessibleState *s){InterlockedIncrement(&s->refs);}
static void state_unref(AccessibleState *s){if(!InterlockedDecrement(&s->refs))HeapFree(GetProcessHeap(),0,s);}
AccessibleState *access_new(HWND hwnd,uint32_t window_id){
    AccessibleState *s=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof *s);
    if(!s)return NULL;
    s->refs=1;InitializeSRWLock(&s->lock);s->hwnd=hwnd;s->thread=GetCurrentThreadId();s->window_id=window_id;return s;
}
static void clear_values(Snapshot *snap){
    for(unsigned i=0;i<snap->count;i++){WCHAR *v=snap->nodes[i].value;if(v){HeapFree(GetProcessHeap(),0,v);snap->nodes[i].value=NULL;}if(snap->nodes[i].boundary){HeapFree(GetProcessHeap(),0,snap->nodes[i].boundary);snap->nodes[i].boundary=NULL;}if(snap->nodes[i].style){HeapFree(GetProcessHeap(),0,snap->nodes[i].style);snap->nodes[i].style=NULL;}rich_release(snap->nodes[i].rich);snap->nodes[i].rich=NULL;}
    snap->count=0;
}
void access_destroy(AccessibleState *s){if(!s)return;AcquireSRWLockExclusive(&s->lock);s->hwnd=NULL;memset(s->actions,0,sizeof s->actions);memset(s->menu_actions,0,sizeof s->menu_actions);memset(s->range_actions,0,sizeof s->range_actions);clear_values(&s->published);clear_values(&s->staging);ReleaseSRWLockExclusive(&s->lock);state_unref(s);}
static Node *node(Snapshot *snap,uint32_t id){
    for(unsigned i=0;i<snap->count;i++)if(snap->nodes[i].id==id)return &snap->nodes[i];
    return NULL;
}
static uint32_t selected_child(Snapshot *snap,uint32_t parent){for(unsigned i=0;i<snap->count;i++){Node *n=&snap->nodes[i];if(selection_item_kind(n->kind)&&n->parent==parent&&n->checked)return n->id;}return 0;}
static unsigned selected_count(Snapshot *snap,uint32_t parent){unsigned count=0;for(unsigned i=0;i<snap->count;i++){Node *n=&snap->nodes[i];if(selection_item_kind(n->kind)&&n->parent==parent&&n->checked)count++;}return count;}
void access_begin(AccessibleState *s,uint32_t focused){if(s){clear_values(&s->staging);s->staging.focused=focused;}}
int access_add(AccessibleState *s,uint32_t id,int kind,const uint8_t *text,size_t len,float x,float y,float w,float h,int enabled,int checked){
    if(!s||!id||id>INT32_MAX||s->staging.count>=A11Y_MAX||node(&s->staging,id)||kind<2||kind>8||!isfinite(x)||!isfinite(y)||!isfinite(w)||!isfinite(h)||w<=0||h<=0||len>4096)return 0;
    Node n={.id=id,.kind=kind,.enabled=!!enabled,.checked=(kind==4&&checked==2)?2:!!checked,.x=x,.y=y,.w=w,.h=h};
    if(len){
        int chars=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)text,(int)len,n.name,255);
        if(!chars)return 0;
        n.name[chars]=0;
    }else if(kind==8)wcscpy(n.name,L"Text field");
    else return 0;
    s->staging.nodes[s->staging.count++]=n;return 1;
}
// Special registration avoids silently reinterpreting a legacy custom button as a tab.
int access_add_tab(AccessibleState *s,uint32_t id,uint32_t parent,const uint8_t *text,size_t len,float x,float y,float w,float h,int enabled,int selected){
    if(!s||!id||id>INT32_MAX||s->staging.count>=A11Y_MAX||node(&s->staging,id)||!text||!len||len>4096||memchr(text,0,len)||!isfinite(x)||!isfinite(y)||!isfinite(w)||!isfinite(h)||!isfinite(x+w)||!isfinite(y+h)||w<=0||h<=0)return 0;
    Node *group=parent?node(&s->staging,parent):NULL;
    if((parent&&(!group||group->kind!=KUI_KIND_TAB_LIST))||(!parent&&selected)||(parent&&selected&&selected_child(&s->staging,parent)))return 0;
    Node n={.id=id,.parent=parent,.kind=parent?KUI_KIND_TAB_ITEM:KUI_KIND_TAB_LIST,.enabled=!!enabled&&(!group||group->enabled),.checked=!!selected,.x=x,.y=y,.w=w,.h=h};
    int chars=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)text,(int)len,n.name,255);
    if(!chars)return 0;n.name[chars]=0;s->staging.nodes[s->staging.count++]=n;return 1;
}
// Non-tab selectable collection. ListItem belongs only to a declared List, supports an empty
// selection and optional multi-selection; ordinary UIA Invoke is never exposed.
int access_add_list(AccessibleState *s,uint32_t id,uint32_t parent,const uint8_t *text,size_t len,float x,float y,float w,float h,int enabled,int selected,int multiple){
    if(!s||!id||id>INT32_MAX||s->staging.count>=A11Y_MAX||node(&s->staging,id)||!text||!len||len>4096||memchr(text,0,len)||!isfinite(x)||!isfinite(y)||!isfinite(w)||!isfinite(h)||!isfinite(x+w)||!isfinite(y+h)||w<=0||h<=0)return 0;
    Node *group=parent?node(&s->staging,parent):NULL;
    if((parent&&(!group||group->kind!=KUI_KIND_LIST||multiple))||(!parent&&selected)||(parent&&selected&&!group->multiple&&selected_child(&s->staging,parent)))return 0;
    Node n={.id=id,.parent=parent,.kind=parent?KUI_KIND_LIST_ITEM:KUI_KIND_LIST,.enabled=!!enabled&&(!group||group->enabled),.checked=!!selected,.multiple=!!multiple,.x=x,.y=y,.w=w,.h=h};
    int chars=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)text,(int)len,n.name,255);
    if(!chars)return 0;n.name[chars]=0;s->staging.nodes[s->staging.count++]=n;return 1;
}
// Static text is exposed only by the explicit opt-in path. The UIA Name holds
// the current non-sensitive label/status; it is enabled, never actionable or focusable.
static int menu_child(Snapshot *snap,uint32_t id){for(unsigned i=0;i<snap->count;i++)if(snap->nodes[i].parent==id&&snap->nodes[i].kind==KUI_KIND_MENU)return 1;return 0;}
static int menu_leaf(Node *n){return n&&n->kind==KUI_KIND_MENU_ITEM&&!n->menu_submenu;}
static int menu_branch(Node *n){return n&&n->kind==KUI_KIND_MENU_ITEM&&n->menu_submenu&&!n->menu_broken;}
int access_add_menu(AccessibleState *s,uint32_t id,uint32_t parent,uint32_t session,int kind,const uint8_t *text,size_t len,float x,float y,float w,float h,int enabled,int submenu,int expanded){
    if(!s||!id||id>INT32_MAX||!session||!menu_kind(kind)||s->staging.count>=A11Y_MAX||node(&s->staging,id)||!text||!len||len>4096||memchr(text,0,len)||!isfinite(x)||!isfinite(y)||!isfinite(w)||!isfinite(h)||!isfinite(x+w)||!isfinite(y+h)||w<=0||h<=0||(submenu!=0&&submenu!=1)||(expanded!=0&&expanded!=1)||(!submenu&&expanded))return 0;
    Node *p=parent?node(&s->staging,parent):NULL;
    if(kind==KUI_KIND_MENU){if(submenu||expanded||(parent&&(!p||p->kind!=KUI_KIND_MENU_ITEM||!p->menu_submenu||!p->checked||p->menu_session!=session||menu_child(&s->staging,parent))))return 0;}
    else if(!parent||!p||p->kind!=KUI_KIND_MENU||p->menu_session!=session)return 0;
    Node n={.id=id,.parent=parent,.kind=kind,.enabled=!!enabled&&(!p||p->enabled),.checked=!!expanded,.menu_session=session,.menu_submenu=!!submenu,.x=x,.y=y,.w=w,.h=h};
    int chars=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)text,(int)len,n.name,255);if(!chars)return 0;n.name[chars]=0;s->staging.nodes[s->staging.count++]=n;return 1;
}
int access_add_text(AccessibleState *s,uint32_t id,const uint8_t *text,size_t len,float x,float y,float w,float h,int live_setting){
    if(!s||!id||id>INT32_MAX||s->staging.count>=A11Y_MAX||node(&s->staging,id)||!text||!len||len>4096||memchr(text,0,len)||live_setting<0||live_setting>2||!isfinite(x)||!isfinite(y)||!isfinite(w)||!isfinite(h)||!isfinite(x+w)||!isfinite(y+h)||w<=0||h<=0)return 0;
    Node n={.id=id,.kind=1,.enabled=1,.live_setting=live_setting,.x=x,.y=y,.w=w,.h=h};
    int chars=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)text,(int)len,n.name,255);
    if(!chars)return 0;n.name[chars]=0;
    s->staging.nodes[s->staging.count++]=n;return 1;
}
static int range_fields(int32_t lower,int32_t upper,int32_t step,int32_t value){
    int64_t width=(int64_t)upper-lower,offset=(int64_t)value-lower;
    return width>0&&width<=1000000&&step>0&&width%step==0&&offset>=0&&offset<=width&&offset%step==0;
}
int access_add_range(AccessibleState *s,uint32_t id,uint32_t session,uint64_t revision,const uint8_t *text,size_t len,float x,float y,float w,float h,int enabled,int readonly,int32_t lower,int32_t upper,int32_t step,int32_t value){
    if(!s||!id||id>INT32_MAX||!session||session>INT32_MAX||!revision||!range_fields(lower,upper,step,value)||s->staging.count>=A11Y_MAX||node(&s->staging,id)||!text||!len||len>4096||memchr(text,0,len)||!isfinite(x)||!isfinite(y)||!isfinite(w)||!isfinite(h)||!isfinite(x+w)||!isfinite(y+h)||w<=0||h<=0)return 0;
    Node n={.id=id,.kind=KUI_KIND_SLIDER,.enabled=!!enabled,.x=x,.y=y,.w=w,.h=h,.range_session=session,.range_revision=revision,.range_lower=lower,.range_upper=upper,.range_step=step,.range_value=value,.range_readonly=!!readonly};
    int chars=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)text,(int)len,n.name,255);
    if(!chars)return 0;n.name[chars]=0;s->staging.nodes[s->staging.count++]=n;return 1;
}
static PendingRangeAction *range_pending(AccessibleState *s,uint32_t serial){if(!serial)return NULL;for(unsigned j=0;j<ACTION_MAX;j++)if(s->range_actions[j].serial==serial)return &s->range_actions[j];return NULL;}
static int range_pending_live(AccessibleState *s,PendingRangeAction *a){
    Node *n=node(&s->published,a->id);
    return s->hwnd&&n&&n->kind==KUI_KIND_SLIDER&&n->enabled&&!n->range_readonly&&n->range_incarnation&&n->range_incarnation==a->incarnation&&n->range_session==a->session&&n->range_revision==a->revision&&n->range_lower==a->lower&&n->range_upper==a->upper&&n->range_step==a->step&&n->range_value==a->before;
}
uint32_t access_range_id(AccessibleState *s,uint32_t serial){
    if(!s)return 0;uint32_t id=0;AcquireSRWLockExclusive(&s->lock);PendingRangeAction *a=range_pending(s,serial);
    if(a&&!a->dispatched){if(range_pending_live(s,a)){a->dispatched=1;id=a->id;}else a->serial=0;}ReleaseSRWLockExclusive(&s->lock);return id;
}
KuiRangeAction access_take_range(AccessibleState *s,uint32_t serial,uint32_t id,uint32_t session,uint64_t revision,int32_t lower,int32_t upper,int32_t step,int32_t value){
    KuiRangeAction out={0};if(!s)return out;AcquireSRWLockExclusive(&s->lock);PendingRangeAction *a=range_pending(s,serial);
    if(a&&a->id==id&&a->dispatched){
        if(range_pending_live(s,a)&&a->session==session&&a->revision==revision&&a->lower==lower&&a->upper==upper&&a->step==step&&a->before==value)out=(KuiRangeAction){1,a->target};
        a->serial=0;
    }
    ReleaseSRWLockExclusive(&s->lock);return out;
}
int access_value(AccessibleState *s,uint32_t id,const uint8_t *text,size_t len){
    if(!s||len>4096||(len&&(!text||memchr(text,0,len))))return 0;
    Node *n=node(&s->staging,id);if(!n||n->kind!=8||n->value)return 0;
    int chars=len?MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)text,(int)len,NULL,0):0;
    if(len&&!chars)return 0;
    WCHAR *v=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,((size_t)chars+1)*sizeof(WCHAR));
    if(!v)return 0;
    if(chars&&MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)text,(int)len,v,chars)!=chars){HeapFree(GetProcessHeap(),0,v);return 0;}
    n->value=v;n->has_value=1;n->units=chars;return 1;
}
int access_document(AccessibleState *s,uint32_t id,const uint8_t *text,size_t len,const uint8_t *boundary,size_t left,size_t right){
    if(!boundary||left>right||right>len||len>4096||!boundary[0]||!boundary[len]||!boundary[left]||!boundary[right])return 0;
    if(!access_value(s,id,text,len))return 0;
    Node *n=node(&s->staging,id);
    uint8_t *map=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,(size_t)n->units+1);
    if(!map)return 0; // ValuePattern remains available on allocation failure.
    int u=0;size_t b=0;
    while(b<len){
        if(boundary[b])map[u]=boundary[b]&3;
        if(b==left)n->left=u;
        if(b==right)n->right=u;
        unsigned c=text[b];size_t step=c<0x80?1:c<0xe0?2:c<0xf0?3:4;
        b+=step;u+=step==4?2:1;
    }
    if(u!=n->units){HeapFree(GetProcessHeap(),0,map);return 0;}
    map[u]=boundary[len]&3;if(left==len)n->left=u;if(right==len)n->right=u;
    n->boundary=map;n->document=1;return 1;
}
int access_style(AccessibleState *s,uint32_t id,const uint8_t *text,size_t len,const uint8_t *style,size_t style_len){
    if(!s||len>4096||style_len!=len||(len&&(!text||!style)))return 0;
    Node *n=node(&s->staging,id);if(!n||!n->document||n->style)return 0;
    if(!len)return 1;
    WCHAR wide[4096];int units=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)text,(int)len,wide,4096);
    if(!units||units!=n->units||memcmp(wide,n->value,(size_t)units*sizeof(WCHAR)))return 0;
    uint8_t *map=HeapAlloc(GetProcessHeap(),0,(size_t)units);if(!map)return 0;
    if(!style_units(text,len,style,style_len,map,units)){HeapFree(GetProcessHeap(),0,map);return 0;}
    // The Kova grapheme map is the authoritative range boundary.
    for(int j=1;j<units;j++)if(map[j]!=map[j-1]&&!n->boundary[j]){HeapFree(GetProcessHeap(),0,map);return 0;}
    n->style=map;return 1;
}
int access_view(AccessibleState *s,uint32_t id,float x,float y,float w,float h,float size,float scroll_x,float scroll_y,float wrap_width){
    if(!s||!isfinite(x)||!isfinite(y)||!isfinite(w)||!isfinite(h)||!isfinite(x+w)||!isfinite(y+h)||w<=0||h<=0||!isfinite(size)||size<1||size>100||
       !isfinite(scroll_x)||!isfinite(scroll_y)||scroll_x<0||scroll_y<0||!isfinite(wrap_width)||wrap_width<0||wrap_width>w+0.01f)return 0;
    Node *n=node(&s->staging,id);if(!n||!n->document||n->rich_intent)return 0;
    if(x<n->x-0.01f||y<n->y-0.01f||x+w>n->x+n->w+0.01f||y+h>n->y+n->h+0.01f)return 0;
    n->view=(TextView){x,y,w,h,size,scroll_x,scroll_y,wrap_width,1};return 1;
}
// The renderer supplies exact UTF-8 positions from its immutable live layouts. Convert once into
// the provider's committed UTF-16 coordinate space, verify all boundaries/geometry and make an
// owned immutable snapshot. No Kova pointers or render COM objects escape the owner thread.
void access_rich_mark(AccessibleState *s,uint32_t id){if(s){Node *n=node(&s->staging,id);if(n&&n->document&&!n->rich){n->rich_intent=1;n->view.valid=0;}}}
static Node *rich_target(AccessibleState *s,uint32_t id,const uint8_t *text,size_t len,float x,float y,float w,float h,float sx,float sy){
    if(!s||len>4096||(len&&!text))return NULL;
    Node *n=node(&s->staging,id);if(!n||!n->document||n->rich)return NULL;n->rich_intent=1;n->view.valid=0;
    if(!isfinite(x)||!isfinite(y)||!isfinite(w)||!isfinite(h)||!isfinite(x+w)||!isfinite(y+h)||w<=0||h<=0||!isfinite(sx)||!isfinite(sy)||sx<0||sy<0||x<n->x-.01f||y<n->y-.01f||x+w>n->x+n->w+.01f||y+h>n->y+n->h+.01f)return NULL;
    unsigned views=0;for(unsigned i=0;i<s->staging.count;i++)if(s->staging.nodes[i].rich)views++;
    if(views>=RICH_VIEW_MAX)return NULL;
    WCHAR wide[4096];int units=len?MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)text,(int)len,wide,4096):0;
    if((len&&!units)||units!=n->units||memcmp(wide,n->value,(size_t)units*sizeof(WCHAR)))return NULL;
    return n;
}
static void rich_install(Node *n,RichGeometry *g,float x,float y,float w,float h,float sx,float sy,int actions){
    n->rich=g;n->rich_actions=!!actions;n->view=(TextView){x,y,w,h,0,sx,sy,0,1};
}
int access_rich_reuse(AccessibleState *s,uint32_t id,const uint8_t *text,size_t len,size_t nc,size_t nr,uint64_t key,float x,float y,float w,float h,float sx,float sy,int actions){
    Node *n=rich_target(s,id,text,len,x,y,w,h,sx,sy);if(!n||!key||(actions!=0&&actions!=1))return 0;
    RichGeometry *g=NULL;AcquireSRWLockShared(&s->lock);Node *old=node(&s->published,id);
    if(old&&old->rich&&old->units==n->units&&!memcmp(old->value,n->value,(size_t)n->units*sizeof(WCHAR))&&old->rich->key==key&&old->rich->caret_count==nc&&old->rich->cell_count==nr)g=rich_retain(old->rich);
    ReleaseSRWLockShared(&s->lock);if(!g)return 0;rich_install(n,g,x,y,w,h,sx,sy,actions);return 1;
}
int access_rich_geometry(AccessibleState *s,uint32_t id,const uint8_t *text,size_t len,const KuiRichGeometryCaret *carets,size_t nc,const KuiRichGeometryCell *cells,size_t nr,uint64_t key,float x,float y,float w,float h,float sx,float sy,int actions){
    Node *n=rich_target(s,id,text,len,x,y,w,h,sx,sy);
    if(!n||!key||!carets||!nc||nc>RICH_GEOMETRY_MAX||nr>RICH_GEOMETRY_MAX||(!cells&&nr)||(actions!=0&&actions!=1))return 0;
    uint16_t map[4097];memset(map,0xff,sizeof map);size_t b=0;int u=0;
    while(b<len){if(n->boundary[u])map[b]=(uint16_t)u;unsigned c=text[b];b+=c<0x80?1:c<0xe0?2:c<0xf0?3:4;u+=c>=0xf0?2:1;}
    if(b!=len||u!=n->units)return 0;map[len]=(uint16_t)u;
    size_t expected=0;for(size_t i=0;i<=len;i++)if(map[i]!=UINT16_MAX)expected++;
    if(nc!=expected)return 0;
    size_t sz=sizeof(RichGeometry)+nc*sizeof *carets+nr*sizeof *cells;
    RichGeometry *g=HeapAlloc(GetProcessHeap(),0,sz);if(!g)return 0;
    g->refs=1;g->key=key;g->caret_count=nc;g->cell_count=nr;g->carets=(KuiRichGeometryCaret*)(g+1);g->cells=(KuiRichGeometryCell*)(g->carets+nc);
    size_t previous=0;
    for(size_t i=0;i<nc;i++){
        KuiRichGeometryCaret c=carets[i];if(c.offset>len||map[c.offset]==UINT16_MAX||(i&&c.offset<=previous)||(!i&&c.offset)||!isfinite(c.x)||!isfinite(c.y)||!isfinite(c.h)||c.h<=0||!isfinite(c.y+c.h))goto fail;
        previous=c.offset;c.offset=map[c.offset];g->carets[i]=c;
    }
    if(previous!=len)goto fail;
    previous=0;
    for(size_t i=0;i<nr;i++){
        KuiRichGeometryCell c=cells[i];if(c.start>=c.end||c.end>len||c.left_hit>len||c.right_hit>len||map[c.start]==UINT16_MAX||map[c.end]==UINT16_MAX||map[c.left_hit]==UINT16_MAX||map[c.right_hit]==UINT16_MAX||(i&&c.start<previous)||!isfinite(c.x)||!isfinite(c.y)||!isfinite(c.w)||!isfinite(c.h)||!isfinite(c.x+c.w)||!isfinite(c.y+c.h)||c.w<=0||c.h<=0||!isfinite(c.pivot)||c.pivot<c.x||c.pivot>c.x+c.w)goto fail;
        previous=c.start;c.start=map[c.start];c.end=map[c.end];c.left_hit=map[c.left_hit];c.right_hit=map[c.right_hit];g->cells[i]=c;
    }
    rich_install(n,g,x,y,w,h,sx,sy,actions);return 1;
fail:rich_release(g);return 0;
}
// Actions contain no cross-thread pointers. A one-time serial references a
// bounded local queue and is checked again when the Kova owner consumes it.
static PendingTextAction *pending(AccessibleState *s,uint32_t serial){
    if(!serial)return NULL;
    for(unsigned i=0;i<ACTION_MAX;i++)if(s->actions[i].serial==serial)return &s->actions[i];
    return NULL;
}
static int action_live(AccessibleState *s,PendingTextAction *a){
    Node *n=node(&s->published,a->id);
    return s->hwnd&&n&&n->document&&n->enabled&&n->view.valid&&n->revision==a->revision&&(!n->rich||n->rich_actions)&&a->geometry_key==(n->rich?n->rich->key:0);
}
uint32_t access_action_id(AccessibleState *s,uint32_t serial){
    if(!s)return 0;uint32_t id=0;AcquireSRWLockExclusive(&s->lock);
    PendingTextAction *a=pending(s,serial);
    if(a&&!a->dispatched){if(action_live(s,a)){a->dispatched=1;id=a->id;}else a->serial=0;}
    ReleaseSRWLockExclusive(&s->lock);return id;
}
static KuiTextAction access_take_impl(AccessibleState *s,uint32_t serial,uint32_t id,const uint8_t *text,size_t len,uint64_t key){
    KuiTextAction out={0};
    if(!s||len>4096||(len&&(!text||memchr(text,0,len))))return out;
    WCHAR wide[4096];int units=len?MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)text,(int)len,wide,4096):0;
    if(len&&!units)return out;
    AcquireSRWLockExclusive(&s->lock);PendingTextAction *a=pending(s,serial);
    if(a&&a->id==id&&a->dispatched){
        if(action_live(s,a)&&a->geometry_key==key){Node *n=node(&s->published,id);
            // Exact current model comparison also guards against queued keyboard edits
            // that have changed Kova state before the next accessibility publication.
            if(units==n->units&&!memcmp(wide,n->value,(size_t)units*sizeof(WCHAR))){
                int left=a->left?WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,n->value,a->left,NULL,0,NULL,NULL):0;
                int right=a->right?WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,n->value,a->right,NULL,0,NULL,NULL):0;
                if((!a->left||left>0)&&(!a->right||right>0)&&left<=right&&(size_t)right<=len)out=(KuiTextAction){a->kind,(uint32_t)left,(uint32_t)right};
            }
        }
        a->serial=0;
    }
    ReleaseSRWLockExclusive(&s->lock);return out;
}
KuiTextAction access_take(AccessibleState *s,uint32_t serial,uint32_t id,const uint8_t *text,size_t len){return access_take_impl(s,serial,id,text,len,0);}
KuiTextAction access_take_rich(AccessibleState *s,uint32_t serial,uint32_t id,const uint8_t *text,size_t len,uint64_t key){if(!key)return (KuiTextAction){0};return access_take_impl(s,serial,id,text,len,key);}
static Provider *provider(AccessibleState *s,uint32_t id){
    Provider *p=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof *p);
    if(!p)return NULL;
    p->simple.lpVtbl=&simple_v;p->fragment.lpVtbl=&fragment_v;p->root.lpVtbl=&root_v;
    p->invoke.lpVtbl=&invoke_v;p->toggle.lpVtbl=&toggle_v;p->value.lpVtbl=&value_v;p->range.lpVtbl=&range_value_v;p->text.lpVtbl=&text_v;p->selection.lpVtbl=&selection_v;p->selection_item.lpVtbl=&selection_item_v;p->expand.lpVtbl=&expand_v;
    p->refs=1;p->state=s;p->id=id;state_ref(s);return p;
}
static ULONG retain(Provider *p){return InterlockedIncrement(&p->refs);}
static ULONG drop(Provider *p){LONG n=InterlockedDecrement(&p->refs);if(!n){state_unref(p->state);HeapFree(GetProcessHeap(),0,p);}return (ULONG)n;}
#define OBJ(i,m) ((Provider*)((char*)(i)-offsetof(Provider,m)))
static int provider_matches(Provider *p,Node *n){if(!n)return 0;if(n->kind==KUI_KIND_SLIDER)return !p->menu_session&&p->range_session&&p->range_session==n->range_session&&p->range_incarnation&&p->range_incarnation==n->range_incarnation;return !p->range_session&&((menu_kind(n->kind)&&p->menu_session==n->menu_session)||(!menu_kind(n->kind)&&!p->menu_session));}
// Called outside the snapshot lock. Capture menu session when a provider is acquired, so an old
// runtime object cannot become a different menu after dismissal/reopen, even with the same ID.
static Provider *provider_current(AccessibleState *s,uint32_t id){
    uint32_t session=0,range_session=0;uint64_t incarnation=0;int exists=0;AcquireSRWLockShared(&s->lock);Node *n=node(&s->published,id);if(s->hwnd&&(!id||n)){exists=1;if(n&&menu_kind(n->kind))session=n->menu_session;if(n&&n->kind==KUI_KIND_SLIDER){range_session=n->range_session;incarnation=n->range_incarnation;}}ReleaseSRWLockShared(&s->lock);
    if(!exists)return NULL;Provider *p=provider(s,id);if(p){p->menu_session=session;p->range_session=range_session;p->range_incarnation=incarnation;}return p;
}
static int copy_node(Provider *p,Node *out,HWND *hwnd){
    AccessibleState *s=p->state;int ok=0;
    AcquireSRWLockShared(&s->lock);
    if(s->hwnd){
        Node *n=node(&s->published,p->id);
        if(!p->id||provider_matches(p,n)){if(out&&n){*out=*n;out->value=NULL;out->boundary=NULL;out->style=NULL;out->rich=NULL;}if(hwnd)*hwnd=s->hwnd;ok=1;}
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
            if(n.kind==8&&n.document&&IsEqualIID(iid,&IID_ITextProvider))*out=&p->text;
            if(n.kind==8&&n.has_value&&IsEqualIID(iid,&IID_IValueProvider))*out=&p->value;if(n.kind==KUI_KIND_SLIDER&&IsEqualIID(iid,&IID_IRangeValueProvider))*out=&p->range;
            if((n.kind==2||menu_leaf(&n))&&IsEqualIID(iid,&IID_IInvokeProvider))*out=&p->invoke;
            if(menu_branch(&n)&&IsEqualIID(iid,&IID_IExpandCollapseProvider))*out=&p->expand;
            if(selection_group_kind(n.kind)&&IsEqualIID(iid,&IID_ISelectionProvider))*out=&p->selection;
            if(selection_item_kind(n.kind)&&IsEqualIID(iid,&IID_ISelectionItemProvider))*out=&p->selection_item;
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
LIFETIME(rv,IRangeValueProvider,range)
LIFETIME(tx,ITextProvider,text)
LIFETIME(sel,ISelectionProvider,selection)
LIFETIME(si,ISelectionItemProvider,selection_item)
LIFETIME(ex,IExpandCollapseProvider,expand)
static HRESULT STDMETHODCALLTYPE options(IRawElementProviderSimple *i,enum ProviderOptions *out){(void)i;*out=ProviderOptions_ServerSideProvider;return S_OK;}
static HRESULT STDMETHODCALLTYPE pattern(IRawElementProviderSimple *i,PATTERNID id,IUnknown **out){
    Provider *p=OBJ(i,simple);*out=NULL;Node n={0};
    if(!copy_node(p,&n,NULL))return UIA_E_ELEMENTNOTAVAILABLE;
    if(p->id&&n.kind==8&&n.document&&id==UIA_TextPatternId){*out=(IUnknown*)&p->text;retain(p);}
    if(p->id&&n.kind==8&&n.has_value&&id==UIA_ValuePatternId){*out=(IUnknown*)&p->value;retain(p);}if(p->id&&n.kind==KUI_KIND_SLIDER&&id==UIA_RangeValuePatternId){*out=(IUnknown*)&p->range;retain(p);}
    if(p->id&&(n.kind==2||menu_leaf(&n))&&id==UIA_InvokePatternId){*out=(IUnknown*)&p->invoke;retain(p);}
    if(p->id&&menu_branch(&n)&&id==UIA_ExpandCollapsePatternId){*out=(IUnknown*)&p->expand;retain(p);}
    if(p->id&&selection_group_kind(n.kind)&&id==UIA_SelectionPatternId){*out=(IUnknown*)&p->selection;retain(p);}
    if(p->id&&selection_item_kind(n.kind)&&id==UIA_SelectionItemPatternId){*out=(IUnknown*)&p->selection_item;retain(p);}
    if(p->id&&(n.kind==3||n.kind==4)&&id==UIA_TogglePatternId){*out=(IUnknown*)&p->toggle;retain(p);}
    return S_OK;
}
static HRESULT set_string(VARIANT *out,const WCHAR *s){out->vt=VT_BSTR;out->bstrVal=SysAllocString(s);return out->bstrVal?S_OK:E_OUTOFMEMORY;}
static void set_bool(VARIANT *v,int b){v->vt=VT_BOOL;v->boolVal=b?VARIANT_TRUE:VARIANT_FALSE;}
static void set_int(VARIANT *v,int n){v->vt=VT_I4;v->lVal=n;}
static void set_double(VARIANT *v,double n){v->vt=VT_R8;v->dblVal=n;}
static int32_t range_large(Node *n){int64_t v=(int64_t)n->range_step*10,w=(int64_t)n->range_upper-n->range_lower;return (int32_t)(v<w?v:w);}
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
    case UIA_IsRangeValuePatternAvailablePropertyId: if(p->id)set_bool(out,n.kind==KUI_KIND_SLIDER);break;
    case UIA_RangeValueValuePropertyId: if(p->id&&n.kind==KUI_KIND_SLIDER)set_double(out,n.range_value);break;
    case UIA_RangeValueIsReadOnlyPropertyId: if(p->id&&n.kind==KUI_KIND_SLIDER)set_bool(out,n.range_readonly||!n.enabled);break;
    case UIA_RangeValueMinimumPropertyId: if(p->id&&n.kind==KUI_KIND_SLIDER)set_double(out,n.range_lower);break;
    case UIA_RangeValueMaximumPropertyId: if(p->id&&n.kind==KUI_KIND_SLIDER)set_double(out,n.range_upper);break;
    case UIA_RangeValueSmallChangePropertyId: if(p->id&&n.kind==KUI_KIND_SLIDER)set_double(out,n.range_step);break;
    case UIA_RangeValueLargeChangePropertyId: if(p->id&&n.kind==KUI_KIND_SLIDER)set_double(out,range_large(&n));break;
    case UIA_NamePropertyId: if(p->id)return set_string(out,n.name);break;
    case UIA_AutomationIdPropertyId: if(p->id){WCHAR buf[32];swprintf(buf,32,L"kui-%u",p->id);return set_string(out,buf);}break;
    case UIA_FrameworkIdPropertyId: return set_string(out,L"KovaUI");
    case UIA_ControlTypePropertyId:
        if(p->id)set_int(out,n.kind==1?UIA_TextControlTypeId:n.kind==2?UIA_ButtonControlTypeId:(n.kind==3||n.kind==4)?UIA_CheckBoxControlTypeId:n.kind==KUI_KIND_TAB_LIST?UIA_TabControlTypeId:n.kind==KUI_KIND_TAB_ITEM?UIA_TabItemControlTypeId:n.kind==KUI_KIND_LIST?UIA_ListControlTypeId:n.kind==KUI_KIND_LIST_ITEM?UIA_ListItemControlTypeId:n.kind==KUI_KIND_MENU?UIA_MenuControlTypeId:n.kind==KUI_KIND_MENU_ITEM?UIA_MenuItemControlTypeId:n.kind==KUI_KIND_SLIDER?UIA_SliderControlTypeId:UIA_EditControlTypeId);
        break;
    case UIA_IsEnabledPropertyId: if(p->id)set_bool(out,n.enabled);break;
    case UIA_LiveSettingPropertyId: if(p->id&&n.kind==1)set_int(out,n.live_setting);break;
    case UIA_ToggleToggleStatePropertyId: if(p->id&&(n.kind==3||n.kind==4))set_int(out,n.checked);break;
    case UIA_IsKeyboardFocusablePropertyId: if(p->id)set_bool(out,n.kind!=1&&!container_kind(n.kind)&&n.enabled);break;
    case UIA_HasKeyboardFocusPropertyId: set_bool(out,(!p->id||(n.kind!=1&&!container_kind(n.kind)&&n.enabled))&&keyboard_focus(p,h));break;
    case UIA_IsInvokePatternAvailablePropertyId: if(p->id)set_bool(out,n.kind==2||menu_leaf(&n));break;
    case UIA_IsExpandCollapsePatternAvailablePropertyId: if(p->id)set_bool(out,menu_branch(&n));break;
    case UIA_ExpandCollapseExpandCollapseStatePropertyId: if(p->id&&menu_branch(&n))set_int(out,n.checked?ExpandCollapseState_Expanded:ExpandCollapseState_Collapsed);break;
    case UIA_IsSelectionPatternAvailablePropertyId: if(p->id)set_bool(out,selection_group_kind(n.kind));break;
    case UIA_IsSelectionItemPatternAvailablePropertyId: if(p->id)set_bool(out,selection_item_kind(n.kind));break;
    case UIA_SelectionCanSelectMultiplePropertyId: if(p->id&&selection_group_kind(n.kind))set_bool(out,n.multiple);break;
    case UIA_SelectionIsSelectionRequiredPropertyId: if(p->id&&selection_group_kind(n.kind)){AcquireSRWLockShared(&p->state->lock);set_bool(out,n.kind==KUI_KIND_TAB_LIST&&selected_child(&p->state->published,p->id)!=0);ReleaseSRWLockShared(&p->state->lock);}break;
    case UIA_SelectionItemIsSelectedPropertyId: if(p->id&&selection_item_kind(n.kind))set_bool(out,n.checked);break;
    case UIA_SelectionItemSelectionContainerPropertyId: if(p->id&&selection_item_kind(n.kind)){Provider *g=provider(p->state,n.parent);if(!g)return E_OUTOFMEMORY;out->vt=VT_UNKNOWN;out->punkVal=(IUnknown*)&g->simple;}break;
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
    Provider *p=provider_current(s,id);if(!p)return UIA_E_ELEMENTNOTAVAILABLE;*out=&p->fragment;return S_OK;
}
static HRESULT STDMETHODCALLTYPE navigate(IRawElementProviderFragment *i,enum NavigateDirection dir,IRawElementProviderFragment **out){
    Provider *p=OBJ(i,fragment);AccessibleState *s=p->state;*out=NULL;
    uint32_t dest=0;int found=0,exists=0;
    AcquireSRWLockShared(&s->lock);
    if(s->hwnd){
        Node *n=node(&s->published,p->id);exists=!p->id||provider_matches(p,n);if(!exists)n=NULL;
        if(exists&&(!p->id||(n&&(container_kind(n->kind)||menu_branch(n))))&&(dir==NavigateDirection_FirstChild||dir==NavigateDirection_LastChild)){
            for(unsigned j=0;j<s->published.count;j++){
                unsigned at=dir==NavigateDirection_FirstChild?j:s->published.count-1-j;Node *child=&s->published.nodes[at];if(child->parent==p->id){dest=child->id;found=1;break;}
            }
        }
        if(n){size_t at=(size_t)(n-s->published.nodes);
            if(dir==NavigateDirection_Parent){dest=n->parent;found=1;}
            else if(dir==NavigateDirection_NextSibling){for(size_t j=at+1;j<s->published.count;j++){Node *sibling=&s->published.nodes[j];if(sibling->parent==n->parent){dest=sibling->id;found=1;break;}}}
            else if(dir==NavigateDirection_PreviousSibling){for(size_t j=at;j>0;j--){Node *sibling=&s->published.nodes[j-1];if(sibling->parent==n->parent){dest=sibling->id;found=1;break;}}}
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
    LONG parts=p->range_session?6:p->menu_session?4:3;SAFEARRAY *a=SafeArrayCreateVector(VT_I4,0,parts);if(!a)return E_OUTOFMEMORY;
    LONG v[6]={UiaAppendRuntimeId,(LONG)p->state->window_id,(LONG)p->id,(LONG)(p->range_session?p->range_session:p->menu_session),(LONG)p->range_incarnation,(LONG)(p->range_incarnation>>32)};
    for(LONG j=0;j<parts;j++){HRESULT hr=SafeArrayPutElement(a,&j,&v[j]);if(FAILED(hr)){SafeArrayDestroy(a);return hr;}}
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
static int menu_request_change(Node *n,int request){
    if(!n||n->kind!=KUI_KIND_MENU_ITEM||!n->enabled||n->menu_broken)return 0;
    if(request==MENU_INVOKE)return menu_leaf(n);
    if(request==MENU_EXPAND)return menu_branch(n)&&!n->checked;
    if(request==MENU_COLLAPSE)return menu_branch(n)&&n->checked;
    return request==MENU_FOCUS;
}
static int menu_pending_live(AccessibleState *s,PendingMenuAction *a){
    Node *n=node(&s->published,a->id);return s->hwnd&&n&&n->menu_session==a->session&&n->parent==a->parent&&menu_request_change(n,a->request);
}
static HRESULT menu_request(Provider *p,int request){
    AccessibleState *s=p->state;HRESULT hr=UIA_E_ELEMENTNOTAVAILABLE;AcquireSRWLockExclusive(&s->lock);Node *n=node(&s->published,p->id);
    if(s->hwnd&&provider_matches(p,n)&&n->kind==KUI_KIND_MENU_ITEM){
        if(!n->enabled)hr=UIA_E_ELEMENTNOTENABLED;
        else if(n->menu_broken||(request==MENU_INVOKE&&!menu_leaf(n))||((request==MENU_EXPAND||request==MENU_COLLAPSE)&&!menu_branch(n)))hr=UIA_E_NOTSUPPORTED;
        else if(!menu_request_change(n,request))hr=S_OK; // already desired expand/collapse state
        else{hr=HRESULT_FROM_WIN32(ERROR_BUSY);for(unsigned j=0;j<ACTION_MAX;j++)if(!s->menu_actions[j].serial){
            if(s->serial==UINT32_MAX)break;uint32_t serial=++s->serial;s->menu_actions[j]=(PendingMenuAction){serial,n->id,n->parent,n->menu_session,request};
            if(PostMessageW(s->hwnd,KUI_ACCESS_MENU_REQUEST,(WPARAM)serial,(LPARAM)s->window_id))hr=S_OK;else{s->menu_actions[j].serial=0;hr=E_FAIL;}break;
        }}
    }
    ReleaseSRWLockExclusive(&s->lock);return hr;
}
MenuRequest access_menu_take(AccessibleState *s,uint32_t serial){
    MenuRequest out={0};if(!s||!serial)return out;AcquireSRWLockExclusive(&s->lock);
    for(unsigned j=0;j<ACTION_MAX;j++){PendingMenuAction *a=&s->menu_actions[j];if(a->serial==serial){if(menu_pending_live(s,a))out=(MenuRequest){a->id,a->session,a->request};a->serial=0;break;}}
    ReleaseSRWLockExclusive(&s->lock);return out;
}
static HRESULT STDMETHODCALLTYPE expand_action(IExpandCollapseProvider *i){return menu_request(OBJ(i,expand),MENU_EXPAND);}
static HRESULT STDMETHODCALLTYPE collapse_action(IExpandCollapseProvider *i){return menu_request(OBJ(i,expand),MENU_COLLAPSE);}
static HRESULT STDMETHODCALLTYPE expand_state(IExpandCollapseProvider *i,enum ExpandCollapseState *out){Node n={0};if(!out)return E_POINTER;if(!copy_node(OBJ(i,expand),&n,NULL)||!menu_branch(&n))return UIA_E_ELEMENTNOTAVAILABLE;*out=n.checked?ExpandCollapseState_Expanded:ExpandCollapseState_Collapsed;return S_OK;}
static HRESULT post_action(Provider *p,UINT msg){
    if(p->menu_session)return menu_request(p,msg==KUI_ACCESS_FOCUS?MENU_FOCUS:MENU_INVOKE);
    AccessibleState *s=p->state;HRESULT hr=UIA_E_ELEMENTNOTAVAILABLE;
    AcquireSRWLockShared(&s->lock);
    Node *n=node(&s->published,p->id);
    if(s->hwnd&&provider_matches(p,n)){
        if(n->kind==1||container_kind(n->kind)||(msg==KUI_ACCESS_INVOKE&&n->kind!=2&&n->kind!=3&&n->kind!=4))hr=UIA_E_NOTSUPPORTED;
        else if(!n->enabled)hr=UIA_E_ELEMENTNOTENABLED;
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
    AcquireSRWLockShared(&s->lock);uint32_t id=s->published.focused;HWND hwnd=s->hwnd;int ok=hwnd!=NULL;Node *focused=node(&s->published,id);int has=focused&&focused->kind!=1&&!container_kind(focused->kind)&&focused->enabled;ReleaseSRWLockShared(&s->lock);
    if(!ok)return UIA_E_ELEMENTNOTAVAILABLE;
    GUITHREADINFO g={.cbSize=sizeof g};
    return GetGUIThreadInfo(s->thread,&g)&&g.hwndFocus==hwnd?fragment_for(s,has?id:0,out):S_OK;
}
// Selection is owned by the application. UIA sends typed requests; the visible snapshot
// contains only registered items, and selected bits change only on the next committed publish.
static HRESULT STDMETHODCALLTYPE sel_get(ISelectionProvider *i,SAFEARRAY **out){
    if(!out)return E_POINTER;*out=NULL;Provider *p=OBJ(i,selection);AccessibleState *s=p->state;
    uint32_t chosen[A11Y_MAX];unsigned count=0;int valid=0;AcquireSRWLockShared(&s->lock);
    Node *group=node(&s->published,p->id);
    if(s->hwnd&&group&&selection_group_kind(group->kind)){valid=1;for(unsigned j=0;j<s->published.count;j++){Node *n=&s->published.nodes[j];if(selection_item_kind(n->kind)&&n->parent==p->id&&n->checked)chosen[count++]=n->id;}}
    ReleaseSRWLockShared(&s->lock);if(!valid)return UIA_E_ELEMENTNOTAVAILABLE;
    SAFEARRAY *a=SafeArrayCreateVector(VT_UNKNOWN,0,count);if(!a)return E_OUTOFMEMORY;
    for(LONG at=0;at<(LONG)count;at++){Provider *item=provider(s,chosen[at]);if(!item){SafeArrayDestroy(a);return E_OUTOFMEMORY;}HRESULT hr=SafeArrayPutElement(a,&at,(IUnknown*)&item->simple);drop(item);if(FAILED(hr)){SafeArrayDestroy(a);return hr;}}
    *out=a;return S_OK;
}
static HRESULT STDMETHODCALLTYPE sel_multiple(ISelectionProvider *i,BOOL *out){
    Node n={0};if(!out)return E_POINTER;if(!copy_node(OBJ(i,selection),&n,NULL)||!selection_group_kind(n.kind))return UIA_E_ELEMENTNOTAVAILABLE;*out=!!n.multiple;return S_OK;
}
static HRESULT STDMETHODCALLTYPE sel_required(ISelectionProvider *i,BOOL *out){
    if(!out)return E_POINTER;Provider *p=OBJ(i,selection);AccessibleState *s=p->state;HRESULT hr=UIA_E_ELEMENTNOTAVAILABLE;*out=FALSE;
    AcquireSRWLockShared(&s->lock);Node *group=node(&s->published,p->id);if(s->hwnd&&group&&selection_group_kind(group->kind)){*out=group->kind==KUI_KIND_TAB_LIST&&selected_child(&s->published,p->id)!=0;hr=S_OK;}ReleaseSRWLockShared(&s->lock);return hr;
}
// Returns whether the request would change this exact published selection. Both the native
// message receiver and Kova owner recheck policy before dispatch.
static int selection_change(Snapshot *snap,Node *n,int mode){
    Node *group=n?node(snap,n->parent):NULL;
    if(!n||!selection_item_kind(n->kind)||!group||!selection_group_kind(group->kind)||!n->enabled)return 0;
    unsigned count=selected_count(snap,n->parent);
    if(mode==2)return n->kind==KUI_KIND_LIST_ITEM&&n->checked;
    if(mode==1)return !n->checked&&(group->multiple||!count);
    return mode==0&&(!n->checked||count>1);
}
static HRESULT selection_request(Provider *p,int mode){
    AccessibleState *s=p->state;HRESULT hr=UIA_E_ELEMENTNOTAVAILABLE;AcquireSRWLockShared(&s->lock);
    Node *n=node(&s->published,p->id);Node *group=n?node(&s->published,n->parent):NULL;
    if(s->hwnd&&n&&selection_item_kind(n->kind)&&group&&selection_group_kind(group->kind)){
        if(!n->enabled)hr=UIA_E_ELEMENTNOTENABLED;
        else if(mode==2&&n->checked&&n->kind==KUI_KIND_TAB_ITEM)hr=UIA_E_INVALIDOPERATION;
        else if(mode==1&&!n->checked&&!group->multiple&&selected_child(&s->published,n->parent))hr=UIA_E_INVALIDOPERATION;
        else if(!selection_change(&s->published,n,mode))hr=S_OK;
        else hr=PostMessageW(s->hwnd,mode==1?KUI_ACCESS_SELECT_ADD:mode==2?KUI_ACCESS_SELECT_REMOVE:KUI_ACCESS_SELECT,(WPARAM)p->id,(LPARAM)s->window_id)?S_OK:E_FAIL;
    }
    ReleaseSRWLockShared(&s->lock);return hr;
}
static HRESULT STDMETHODCALLTYPE si_select(ISelectionItemProvider *i){return selection_request(OBJ(i,selection_item),0);}
static HRESULT STDMETHODCALLTYPE si_additem(ISelectionItemProvider *i){return selection_request(OBJ(i,selection_item),1);}
static HRESULT STDMETHODCALLTYPE si_remove(ISelectionItemProvider *i){return selection_request(OBJ(i,selection_item),2);}
static HRESULT STDMETHODCALLTYPE si_selected(ISelectionItemProvider *i,BOOL *out){
    Node n={0};if(!out)return E_POINTER;if(!copy_node(OBJ(i,selection_item),&n,NULL)||!selection_item_kind(n.kind))return UIA_E_ELEMENTNOTAVAILABLE;*out=!!n.checked;return S_OK;
}
static HRESULT STDMETHODCALLTYPE si_container(ISelectionItemProvider *i,IRawElementProviderSimple **out){
    if(!out)return E_POINTER;*out=NULL;Provider *p=OBJ(i,selection_item);Node n={0};if(!copy_node(p,&n,NULL)||!selection_item_kind(n.kind))return UIA_E_ELEMENTNOTAVAILABLE;
    Provider *g=provider(p->state,n.parent);if(!g)return E_OUTOFMEMORY;*out=&g->simple;return S_OK;
}
static HRESULT STDMETHODCALLTYPE invoke_action(IInvokeProvider *i){return post_action(OBJ(i,invoke),KUI_ACCESS_INVOKE);}
static HRESULT STDMETHODCALLTYPE toggle_action(IToggleProvider *i){return post_action(OBJ(i,toggle),KUI_ACCESS_INVOKE);}
static HRESULT STDMETHODCALLTYPE toggle_state(IToggleProvider *i,enum ToggleState *out){
    Node n={0};if(!copy_node(OBJ(i,toggle),&n,NULL))return UIA_E_ELEMENTNOTAVAILABLE;*out=(enum ToggleState)n.checked;return S_OK;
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
static HRESULT STDMETHODCALLTYPE range_set(IRangeValueProvider *i,double value){
    if(!isfinite(value))return E_INVALIDARG;Provider *p=OBJ(i,range);AccessibleState *s=p->state;HRESULT hr=UIA_E_ELEMENTNOTAVAILABLE;
    AcquireSRWLockExclusive(&s->lock);Node *n=node(&s->published,p->id);
    if(s->hwnd&&provider_matches(p,n)&&n->kind==KUI_KIND_SLIDER){
        if(!n->enabled)hr=UIA_E_ELEMENTNOTENABLED;
        else if(n->range_readonly)hr=UIA_E_NOTSUPPORTED;
        else if(value<n->range_lower||value>n->range_upper)hr=E_INVALIDARG;
        else{
            int64_t snapped=(int64_t)floor((value-(double)n->range_lower)/(double)n->range_step+0.5)*(int64_t)n->range_step+n->range_lower;
            if(snapped>n->range_upper)snapped=n->range_upper;
            if(snapped==n->range_value)hr=S_OK;
            else{hr=HRESULT_FROM_WIN32(ERROR_BUSY);for(unsigned j=0;j<ACTION_MAX;j++)if(!s->range_actions[j].serial){
                if(s->serial==UINT32_MAX)break;uint32_t serial=++s->serial;
                s->range_actions[j]=(PendingRangeAction){serial,n->id,n->range_session,n->range_revision,n->range_incarnation,n->range_lower,n->range_upper,n->range_step,n->range_value,(int32_t)snapped,0};
                if(PostMessageW(s->hwnd,KUI_ACCESS_RANGE,(WPARAM)serial,(LPARAM)s->window_id))hr=S_OK;else{s->range_actions[j].serial=0;hr=E_FAIL;}break;
            }}
        }
    }
    ReleaseSRWLockExclusive(&s->lock);return hr;
}
static HRESULT range_read(IRangeValueProvider *i,Node *n){return copy_node(OBJ(i,range),n,NULL)&&n->kind==KUI_KIND_SLIDER?S_OK:UIA_E_ELEMENTNOTAVAILABLE;}
static HRESULT STDMETHODCALLTYPE range_get(IRangeValueProvider *i,double *out){Node n={0};if(!out)return E_POINTER;HRESULT hr=range_read(i,&n);if(SUCCEEDED(hr))*out=n.range_value;return hr;}
static HRESULT STDMETHODCALLTYPE range_ro(IRangeValueProvider *i,BOOL *out){Node n={0};if(!out)return E_POINTER;HRESULT hr=range_read(i,&n);if(SUCCEEDED(hr))*out=n.range_readonly||!n.enabled;return hr;}
static HRESULT STDMETHODCALLTYPE range_max(IRangeValueProvider *i,double *out){Node n={0};if(!out)return E_POINTER;HRESULT hr=range_read(i,&n);if(SUCCEEDED(hr))*out=n.range_upper;return hr;}
static HRESULT STDMETHODCALLTYPE range_min(IRangeValueProvider *i,double *out){Node n={0};if(!out)return E_POINTER;HRESULT hr=range_read(i,&n);if(SUCCEEDED(hr))*out=n.range_lower;return hr;}
static HRESULT STDMETHODCALLTYPE range_large_get(IRangeValueProvider *i,double *out){Node n={0};if(!out)return E_POINTER;HRESULT hr=range_read(i,&n);if(SUCCEEDED(hr))*out=range_large(&n);return hr;}
static HRESULT STDMETHODCALLTYPE range_small_get(IRangeValueProvider *i,double *out){Node n={0};if(!out)return E_POINTER;HRESULT hr=range_read(i,&n);if(SUCCEEDED(hr))*out=n.range_step;return hr;}
// Read-only TextPattern preview. Ranges retain identity and endpoints, never a
// copy of the document. All reads validate the revision under the window lock.
typedef struct TextRange {
    ITextRangeProvider iface;
    volatile LONG refs, packed;
    AccessibleState *state;
    uint32_t id;
    uint64_t revision;
} TextRange;
static ITextRangeProviderVtbl range_v;
static TextRange *range_obj(ITextRangeProvider *i){return (TextRange*)i;}
static LONG pack_range(int a,int b){return (LONG)((unsigned)a|((unsigned)b<<16));}
static void endpoints(TextRange *r,int *a,int *b){unsigned p=(unsigned)InterlockedCompareExchange(&r->packed,0,0);*a=p&0xffff;*b=p>>16;}
static Node *range_node(TextRange *r){
    Node *n=node(&r->state->published,r->id);
    return r->state->hwnd&&n&&n->document&&n->revision==r->revision?n:NULL;
}
static Node *doc_node(Provider *p){Node *n=node(&p->state->published,p->id);return p->state->hwnd&&n&&n->document?n:NULL;}
static HRESULT range_make(AccessibleState *s,uint32_t id,uint64_t revision,int a,int b,ITextRangeProvider **out){
    *out=NULL;TextRange *r=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof *r);
    if(!r)return E_OUTOFMEMORY;
    r->iface.lpVtbl=&range_v;r->refs=1;r->packed=pack_range(a,b);r->state=s;r->id=id;r->revision=revision;state_ref(s);*out=&r->iface;return S_OK;
}
static HRESULT STDMETHODCALLTYPE range_qi(ITextRangeProvider *i,REFIID iid,void **out){
    if(!out)return E_POINTER;*out=NULL;
    if(!IsEqualIID(iid,&IID_IUnknown)&&!IsEqualIID(iid,&IID_ITextRangeProvider))return E_NOINTERFACE;
    *out=i;InterlockedIncrement(&range_obj(i)->refs);return S_OK;
}
static ULONG STDMETHODCALLTYPE range_add(ITextRangeProvider *i){return InterlockedIncrement(&range_obj(i)->refs);}
static ULONG STDMETHODCALLTYPE range_release(ITextRangeProvider *i){
    TextRange *r=range_obj(i);LONG n=InterlockedDecrement(&r->refs);
    if(!n){state_unref(r->state);HeapFree(GetProcessHeap(),0,r);}return (ULONG)n;
}
static int same_range(TextRange *r,ITextRangeProvider *other){
    if(!other||other->lpVtbl!=&range_v)return 0;
    TextRange *o=range_obj(other);return r->state==o->state&&r->id==o->id&&r->revision==o->revision;
}
static HRESULT STDMETHODCALLTYPE range_clone(ITextRangeProvider *i,ITextRangeProvider **out){
    TextRange *r=range_obj(i);*out=NULL;AcquireSRWLockShared(&r->state->lock);
    HRESULT hr=UIA_E_ELEMENTNOTAVAILABLE;
    if(range_node(r)){int a,b;endpoints(r,&a,&b);hr=range_make(r->state,r->id,r->revision,a,b,out);}
    ReleaseSRWLockShared(&r->state->lock);return hr;
}
static HRESULT STDMETHODCALLTYPE range_compare(ITextRangeProvider *i,ITextRangeProvider *other,WINBOOL *out){
    TextRange *r=range_obj(i);*out=FALSE;AcquireSRWLockShared(&r->state->lock);
    HRESULT hr=UIA_E_ELEMENTNOTAVAILABLE;
    if(range_node(r)){hr=S_OK;if(same_range(r,other)){int a,b,c,d;endpoints(r,&a,&b);endpoints(range_obj(other),&c,&d);*out=a==c&&b==d;}}
    ReleaseSRWLockShared(&r->state->lock);return hr;
}
static int endpoint_valid(enum TextPatternRangeEndpoint e){return e==TextPatternRangeEndpoint_Start||e==TextPatternRangeEndpoint_End;}
static int endpoint_at(TextRange *r,enum TextPatternRangeEndpoint e){int a,b;endpoints(r,&a,&b);return e==TextPatternRangeEndpoint_Start?a:b;}
static void set_endpoint(TextRange *r,enum TextPatternRangeEndpoint e,int pos){
    int a,b;endpoints(r,&a,&b);
    if(e==TextPatternRangeEndpoint_Start){a=pos;if(b<a)b=a;}else{b=pos;if(a>b)a=b;}
    InterlockedExchange(&r->packed,pack_range(a,b));
}
static HRESULT STDMETHODCALLTYPE range_compare_end(ITextRangeProvider *i,enum TextPatternRangeEndpoint endpoint,ITextRangeProvider *other,enum TextPatternRangeEndpoint target,int *out){
    TextRange *r=range_obj(i);*out=0;
    if(!endpoint_valid(endpoint)||!endpoint_valid(target)||!same_range(r,other))return E_INVALIDARG;
    AcquireSRWLockShared(&r->state->lock);HRESULT hr=UIA_E_ELEMENTNOTAVAILABLE;
    if(range_node(r)){*out=endpoint_at(r,endpoint)-endpoint_at(range_obj(other),target);hr=S_OK;}
    ReleaseSRWLockShared(&r->state->lock);return hr;
}
// Supported units: grapheme Character, hard Paragraph, Document. Unsupported
// smaller units use the next larger supported unit (no claimed visual Line).
static int unit_supported(enum TextUnit unit){return unit>=TextUnit_Character&&unit<=TextUnit_Document;}
static int unit_boundary(Node *n,int p,enum TextUnit unit){
    if(p==0||p==n->units)return 1;
    if(!n->boundary[p])return 0;
    if(unit==TextUnit_Character)return 1;
    if(unit==TextUnit_Format)return n->style&&n->style[p-1]!=n->style[p];
    if(unit==TextUnit_Word)return (n->boundary[p]&2)!=0;
    if(unit<=TextUnit_Paragraph)return n->value[p-1]==L'\n';
    return 0;
}
static int unit_floor(Node *n,int p,enum TextUnit unit){while(p>0&&!unit_boundary(n,p,unit))p--;return p;}
static int unit_step(Node *n,int p,enum TextUnit unit,int dir){
    if(dir>0){if(p==n->units)return p;do{p++;}while(!unit_boundary(n,p,unit));}
    else{if(p==0)return 0;do{p--;}while(!unit_boundary(n,p,unit));}
    return p;
}
static int shift_units(Node *n,int *pos,enum TextUnit unit,int count){
    int moved=0,dir=count<0?-1:1;
    while(moved!=count){int next=unit_step(n,*pos,unit,dir);if(next==*pos)break;*pos=next;moved+=dir;}
    return moved;
}
static HRESULT STDMETHODCALLTYPE range_expand(ITextRangeProvider *i,enum TextUnit unit){
    if(!unit_supported(unit))return E_INVALIDARG;
    TextRange *r=range_obj(i);AcquireSRWLockShared(&r->state->lock);Node *n=range_node(r);
    if(n){int a,b;endpoints(r,&a,&b);a=unit_floor(n,a,unit);if(a==n->units&&a>0)a=unit_step(n,a,unit,-1);b=unit_step(n,a,unit,1);InterlockedExchange(&r->packed,pack_range(a,b));}
    int valid=n!=NULL;ReleaseSRWLockShared(&r->state->lock);return valid?S_OK:UIA_E_ELEMENTNOTAVAILABLE;
}
static HRESULT STDMETHODCALLTYPE range_find_attribute(ITextRangeProvider *i,TEXTATTRIBUTEID attr,VARIANT val,WINBOOL backward,ITextRangeProvider **out){
    (void)attr;(void)val;(void)backward;*out=NULL;TextRange *r=range_obj(i);
    AcquireSRWLockShared(&r->state->lock);int ok=range_node(r)!=NULL;ReleaseSRWLockShared(&r->state->lock);return ok?S_OK:UIA_E_ELEMENTNOTAVAILABLE;
}
static HRESULT STDMETHODCALLTYPE range_find_text(ITextRangeProvider *i,BSTR text,WINBOOL backward,WINBOOL ignore_case,ITextRangeProvider **out){
    *out=NULL;UINT len=SysStringLen(text);if(!len||len>4096)return E_INVALIDARG;
    TextRange *r=range_obj(i);AcquireSRWLockShared(&r->state->lock);Node *n=range_node(r);HRESULT hr=UIA_E_ELEMENTNOTAVAILABLE;
    if(n){int a,b;endpoints(r,&a,&b);hr=S_OK;
        if((int)len<=b-a){int first=backward?b-(int)len:a,last=backward?a:b-(int)len,step=backward?-1:1;
            for(int p=first;;p+=step){
                if(n->boundary[p]&&n->boundary[p+len]&&CompareStringOrdinal(n->value+p,(int)len,text,(int)len,ignore_case)==CSTR_EQUAL){hr=range_make(r->state,r->id,r->revision,p,p+(int)len,out);break;}
                if(p==last)break;
            }
        }
    }
    ReleaseSRWLockShared(&r->state->lock);return hr;
}
static HRESULT STDMETHODCALLTYPE range_attribute(ITextRangeProvider *i,TEXTATTRIBUTEID attr,VARIANT *out){
    VariantInit(out);TextRange *r=range_obj(i);
    int bit=attr==UIA_FontWeightAttributeId?1:attr==UIA_IsItalicAttributeId?2:attr==UIA_UnderlineStyleAttributeId?4:0;
    AcquireSRWLockShared(&r->state->lock);Node *n=range_node(r);int valid=n!=NULL,mixed=0,flag=0,rich=n&&n->rich_intent;
    if(n&&bit&&n->style&&n->units){
        int a,b;endpoints(r,&a,&b);
        if(a==b){if(a==n->units)a--;b=a+1;}
        flag=(n->style[a]&bit)!=0;
        for(int j=a+1;j<b;j++)if(((n->style[j]&bit)!=0)!=flag){mixed=1;break;}
    }
    ReleaseSRWLockShared(&r->state->lock);if(!valid)return UIA_E_ELEMENTNOTAVAILABLE;
    if(bit&&!mixed&&!rich){
        if(bit==2)set_bool(out,flag);
        else set_int(out,bit==1?(flag?700:400):(flag?1:0));
        return S_OK;
    }
    IUnknown *unknown=NULL;HRESULT hr=mixed?UiaGetReservedMixedAttributeValue(&unknown):UiaGetReservedNotSupportedValue(&unknown);
    if(SUCCEEDED(hr)){out->vt=VT_UNKNOWN;out->punkVal=unknown;}return hr;
}
static HRESULT range_unimplemented(TextRange *r){
    AcquireSRWLockShared(&r->state->lock);int ok=range_node(r)!=NULL;ReleaseSRWLockShared(&r->state->lock);
    return ok?UIA_E_NOTSUPPORTED:UIA_E_ELEMENTNOTAVAILABLE;
}
// Layout queries use an immutable bounded copy of the exact rendered geometry.
// A separate shared DirectWrite factory/layout is used on the calling thread;
// neither the renderer's COM objects nor the window lock escape to DirectWrite.
typedef struct TextGeometry {
    AccessibleState *state;uint32_t id;uint64_t revision;HWND hwnd;
    TextView view;int units,visible,styled,window_visible;WCHAR value[4097];uint8_t boundary[4097],style[4096];RichGeometry *rich;
    POINT origin;RECT client;double scale,clip_l,clip_t,clip_r,clip_b;
} TextGeometry;
static void geometry_drop(TextGeometry *g){rich_release(g->rich);g->rich=NULL;}
static HRESULT geometry_load(AccessibleState *s,uint32_t id,uint64_t revision,TextGeometry *g){
    ZeroMemory(g,sizeof *g);HRESULT hr=UIA_E_ELEMENTNOTAVAILABLE;
    AcquireSRWLockShared(&s->lock);Node *n=node(&s->published,id);
    if(s->hwnd&&n&&n->document&&(!revision||n->revision==revision)){
        if(!n->view.valid)hr=UIA_E_NOTSUPPORTED;
        else{g->state=s;g->id=id;g->revision=n->revision;g->hwnd=s->hwnd;g->view=n->view;g->units=n->units;g->rich=rich_retain(n->rich);
            memcpy(g->value,n->value,((size_t)n->units+1)*sizeof(WCHAR));memcpy(g->boundary,n->boundary,(size_t)n->units+1);if(n->style){g->styled=1;memcpy(g->style,n->style,(size_t)n->units);}hr=S_OK;}
    }
    ReleaseSRWLockShared(&s->lock);if(FAILED(hr))return hr;
    if(!ClientToScreen(g->hwnd,&g->origin)||!GetClientRect(g->hwnd,&g->client)){geometry_drop(g);return UIA_E_ELEMENTNOTAVAILABLE;}
    g->scale=GetDpiForWindow(g->hwnd)/96.0;if(g->scale<=0){geometry_drop(g);return UIA_E_ELEMENTNOTAVAILABLE;}
    TextView v=g->view;
    g->clip_l=fmax(0,v.x);g->clip_t=fmax(0,v.y);
    g->clip_r=fmin(g->client.right/g->scale,v.x+v.w);g->clip_b=fmin(g->client.bottom/g->scale,v.y+v.h);
    g->window_visible=IsWindowVisible(g->hwnd)&&!IsIconic(g->hwnd);g->visible=g->window_visible&&g->clip_r>g->clip_l&&g->clip_b>g->clip_t;
    return S_OK;
}
static int geometry_current(TextGeometry *g){
    AccessibleState *s=g->state;int valid=0;AcquireSRWLockShared(&s->lock);Node *n=node(&s->published,g->id);
    if(s->hwnd==g->hwnd&&n&&n->document&&n->revision==g->revision&&!memcmp(&n->view,&g->view,sizeof(TextView))&&g->styled==(n->style!=NULL)&&(!n->style||!memcmp(n->style,g->style,(size_t)n->units))&&((!n->rich&&!g->rich)||(n->rich&&g->rich&&n->rich->key==g->rich->key&&n->rich->caret_count==g->rich->caret_count&&n->rich->cell_count==g->rich->cell_count)))valid=1;
    ReleaseSRWLockShared(&s->lock);
    if(!valid)return 0;
    POINT now={0};RECT client={0};
    return (IsWindowVisible(g->hwnd)&&!IsIconic(g->hwnd))==g->window_visible&&ClientToScreen(g->hwnd,&now)&&GetClientRect(g->hwnd,&client)&&now.x==g->origin.x&&now.y==g->origin.y&&EqualRect(&client,&g->client)&&GetDpiForWindow(g->hwnd)/96.0==g->scale;
}
static HRESULT geometry_layout(TextGeometry *g,IDWriteTextLayout **out){
    *out=NULL;IDWriteFactory *f=NULL;IDWriteTextFormat *format=NULL;
    HRESULT hr=DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,&IID_IDWriteFactory,(IUnknown**)&f);
    if(SUCCEEDED(hr))hr=IDWriteFactory_CreateTextFormat(f,L"Segoe UI",NULL,DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,g->view.size,L"en-US",&format);
    if(SUCCEEDED(hr))hr=IDWriteTextFormat_SetWordWrapping(format,g->view.wrap_width>0?DWRITE_WORD_WRAPPING_WRAP:DWRITE_WORD_WRAPPING_NO_WRAP);
    if(SUCCEEDED(hr))hr=IDWriteFactory_CreateTextLayout(f,g->value,(UINT32)g->units,format,g->view.wrap_width>0?fmaxf(1,g->view.wrap_width):100000.f,1000000.f,out);
    if(SUCCEEDED(hr)&&g->styled){hr=apply_text_styles(*out,g->style,g->units);if(FAILED(hr)){IDWriteTextLayout_Release(*out);*out=NULL;}}
    if(format)IDWriteTextFormat_Release(format);if(f)IDWriteFactory_Release(f);
    return hr;
}
static int visible_box(TextGeometry *g,const DWRITE_HIT_TEST_METRICS *m,double *out){
    if(!g->visible)return 0;
    TextView v=g->view;double x=v.x-v.scroll_x+m->left,y=v.y-v.scroll_y+m->top;
    double l=fmax(g->clip_l,x),t=fmax(g->clip_t,y),r=fmin(g->clip_r,x+fmax(2,m->width)),b=fmin(g->clip_b,y+m->height);
    if(r<=l||b<=t)return 0;
    if(out){out[0]=g->origin.x+l*g->scale;out[1]=g->origin.y+t*g->scale;out[2]=(r-l)*g->scale;out[3]=(b-t)*g->scale;}
    return 1;
}
static HRESULT hit_metrics(IDWriteTextLayout *layout,int a,int b,DWRITE_HIT_TEST_METRICS **out,UINT32 *count){
    *out=NULL;*count=0;if(b<=a)return S_OK;UINT32 needed=0;
    HRESULT hr=IDWriteTextLayout_HitTestTextRange(layout,(UINT32)a,(UINT32)(b-a),0,0,NULL,0,&needed);
    if(FAILED(hr)&&!needed)return hr;if(!needed)return S_OK;if(needed>4096)return E_FAIL;
    DWRITE_HIT_TEST_METRICS *m=HeapAlloc(GetProcessHeap(),0,(size_t)needed*sizeof *m);if(!m)return E_OUTOFMEMORY;
    hr=IDWriteTextLayout_HitTestTextRange(layout,(UINT32)a,(UINT32)(b-a),0,0,m,needed,count);
    if(FAILED(hr)||*count>needed){HeapFree(GetProcessHeap(),0,m);*count=0;return FAILED(hr)?hr:E_FAIL;}
    *out=m;return S_OK;
}
static HRESULT cluster_visible(TextGeometry *g,IDWriteTextLayout *layout,int a,int b,int *visible){
    *visible=0;DWRITE_HIT_TEST_METRICS small[8],*m=small;UINT32 count=0;
    HRESULT hr=IDWriteTextLayout_HitTestTextRange(layout,(UINT32)a,(UINT32)(b-a),0,0,small,8,&count);
    if(FAILED(hr)&&count>8){hr=hit_metrics(layout,a,b,&m,&count);}
    if(SUCCEEDED(hr)&&m==small&&count>8)hr=E_FAIL;
    if(SUCCEEDED(hr))for(UINT32 j=0;j<count;j++)if(visible_box(g,&m[j],NULL)){*visible=1;break;}
    if(m!=small&&m)HeapFree(GetProcessHeap(),0,m);return hr;
}
static int rich_visible_box(TextGeometry *g,const KuiRichGeometryCell *c,double *out){
    if(!g->visible)return 0;TextView v=g->view;double x=v.x-v.scroll_x+c->x,y=v.y-v.scroll_y+c->y;
    double l=fmax(g->clip_l,x),t=fmax(g->clip_t,y),r=fmin(g->clip_r,x+c->w),b=fmin(g->clip_b,y+c->h);
    if(r<=l||b<=t)return 0;if(out){out[0]=g->origin.x+l*g->scale;out[1]=g->origin.y+t*g->scale;out[2]=(r-l)*g->scale;out[3]=(b-t)*g->scale;}return 1;
}
static int rich_caret_visible(TextGeometry *g,const KuiRichGeometryCaret *c){
    double x=g->view.x-g->view.scroll_x+c->x,y=g->view.y-g->view.scroll_y+c->y;
    return g->visible&&x>=g->clip_l&&x<=g->clip_r&&y<g->clip_b&&y+c->h>g->clip_t;
}
static HRESULT rich_range_rectangles(TextGeometry *g,int a,int b,SAFEARRAY **out){
    RichGeometry *rich=g->rich;size_t used=0;double *rects=NULL;
    if(a!=b&&g->visible&&rich->cell_count){
        rects=HeapAlloc(GetProcessHeap(),0,rich->cell_count*4*sizeof *rects);if(!rects){geometry_drop(g);return E_OUTOFMEMORY;}
        for(size_t i=0;i<rich->cell_count;i++){
            const KuiRichGeometryCell *c=&rich->cells[i];double box[4];
            if(c->end<=(size_t)a||c->start>=(size_t)b||!rich_visible_box(g,c,box))continue;
            // Adjacent/overlapping grapheme rectangles on the same visual row describe one
            // continuous range. Preserve disjoint bidi runs as separate boxes.
            double *prev=used?rects+(used-1)*4:NULL;
            if(prev&&fabs(prev[1]-box[1])<.05&&fabs(prev[3]-box[3])<.05&&box[0]<=prev[0]+prev[2]+.05&&prev[0]<=box[0]+box[2]+.05){double l=fmin(prev[0],box[0]),r=fmax(prev[0]+prev[2],box[0]+box[2]);prev[0]=l;prev[2]=r-l;}
            else{memcpy(rects+used*4,box,sizeof box);used++;}
        }
    }
    if(!geometry_current(g)){if(rects)HeapFree(GetProcessHeap(),0,rects);geometry_drop(g);return UIA_E_ELEMENTNOTAVAILABLE;}
    SAFEARRAY *arr=SafeArrayCreateVector(VT_R8,0,(ULONG)(used*4));HRESULT hr=arr?S_OK:E_OUTOFMEMORY;
    if(arr&&used){double *values=NULL;hr=SafeArrayAccessData(arr,(void**)&values);if(SUCCEEDED(hr)){memcpy(values,rects,used*4*sizeof *rects);SafeArrayUnaccessData(arr);}}
    if(rects)HeapFree(GetProcessHeap(),0,rects);geometry_drop(g);if(FAILED(hr)){if(arr)SafeArrayDestroy(arr);return hr;}*out=arr;return S_OK;
}
static HRESULT STDMETHODCALLTYPE range_rectangles(ITextRangeProvider *i,SAFEARRAY **out){
    *out=NULL;TextRange *r=range_obj(i);TextGeometry g;HRESULT hr=geometry_load(r->state,r->id,r->revision,&g);if(FAILED(hr))return hr;
    int a,b;endpoints(r,&a,&b);if(a<0||b<a||b>g.units){geometry_drop(&g);return UIA_E_ELEMENTNOTAVAILABLE;}
    if(g.rich)return rich_range_rectangles(&g,a,b,out);
    IDWriteTextLayout *layout=NULL;DWRITE_HIT_TEST_METRICS *m=NULL;UINT32 count=0,visible=0;
    if(a!=b&&g.visible){hr=geometry_layout(&g,&layout);if(SUCCEEDED(hr))hr=hit_metrics(layout,a,b,&m,&count);
        if(layout)IDWriteTextLayout_Release(layout);
        if(FAILED(hr))return hr;
        for(UINT32 j=0;j<count;j++)if(visible_box(&g,&m[j],NULL))visible++;
    }
    if(!geometry_current(&g)){if(m)HeapFree(GetProcessHeap(),0,m);return UIA_E_ELEMENTNOTAVAILABLE;}
    SAFEARRAY *arr=SafeArrayCreateVector(VT_R8,0,visible*4);
    if(!arr){if(m)HeapFree(GetProcessHeap(),0,m);return E_OUTOFMEMORY;}
    if(visible){double *values=NULL;hr=SafeArrayAccessData(arr,(void**)&values);
        if(SUCCEEDED(hr)){UINT32 k=0;for(UINT32 j=0;j<count;j++)if(visible_box(&g,&m[j],values+k*4))k++;SafeArrayUnaccessData(arr);}
    }
    if(m)HeapFree(GetProcessHeap(),0,m);if(FAILED(hr)){SafeArrayDestroy(arr);return hr;}*out=arr;return S_OK;
}

static HRESULT STDMETHODCALLTYPE range_enclosing(ITextRangeProvider *i,IRawElementProviderSimple **out){
    *out=NULL;TextRange *r=range_obj(i);AcquireSRWLockShared(&r->state->lock);HRESULT hr=UIA_E_ELEMENTNOTAVAILABLE;
    if(range_node(r)){Provider *p=provider(r->state,r->id);if(p){*out=&p->simple;hr=S_OK;}else hr=E_OUTOFMEMORY;}
    ReleaseSRWLockShared(&r->state->lock);return hr;
}
static HRESULT STDMETHODCALLTYPE range_text(ITextRangeProvider *i,int max,BSTR *out){
    *out=NULL;if(max< -1)return E_INVALIDARG;
    TextRange *r=range_obj(i);AcquireSRWLockShared(&r->state->lock);Node *n=range_node(r);HRESULT hr=UIA_E_ELEMENTNOTAVAILABLE;
    if(n){int a,b;endpoints(r,&a,&b);
        // A length limit never splits an extended grapheme or surrogate pair.
        if(max>=0&&max<b-a){b=a+max;while(b>a&&!n->boundary[b])b--;}
        *out=SysAllocStringLen(n->value+a,(UINT)(b-a));hr=*out?S_OK:E_OUTOFMEMORY;
    }
    ReleaseSRWLockShared(&r->state->lock);return hr;
}
static HRESULT STDMETHODCALLTYPE range_move(ITextRangeProvider *i,enum TextUnit unit,int count,int *out){
    *out=0;if(!unit_supported(unit))return E_INVALIDARG;
    TextRange *r=range_obj(i);AcquireSRWLockShared(&r->state->lock);Node *n=range_node(r);
    if(n&&count){int a,b;endpoints(r,&a,&b);int degenerate=a==b;
        a=unit_floor(n,a,unit);
        *out=shift_units(n,&a,unit,count);
        if(!degenerate&&a==n->units&&a>0){a=unit_step(n,a,unit,-1);if(*out>0)(*out)--;}
        b=degenerate?a:unit_step(n,a,unit,1);
        InterlockedExchange(&r->packed,pack_range(a,b));
    }
    int valid=n!=NULL;ReleaseSRWLockShared(&r->state->lock);return valid?S_OK:UIA_E_ELEMENTNOTAVAILABLE;
}
static HRESULT STDMETHODCALLTYPE range_move_end(ITextRangeProvider *i,enum TextPatternRangeEndpoint endpoint,enum TextUnit unit,int count,int *out){
    *out=0;if(!endpoint_valid(endpoint)||!unit_supported(unit))return E_INVALIDARG;
    TextRange *r=range_obj(i);AcquireSRWLockShared(&r->state->lock);Node *n=range_node(r);
    if(n&&count){int pos=endpoint_at(r,endpoint);*out=shift_units(n,&pos,unit,count);set_endpoint(r,endpoint,pos);}
    int valid=n!=NULL;ReleaseSRWLockShared(&r->state->lock);return valid?S_OK:UIA_E_ELEMENTNOTAVAILABLE;
}
static HRESULT STDMETHODCALLTYPE range_move_to(ITextRangeProvider *i,enum TextPatternRangeEndpoint endpoint,ITextRangeProvider *other,enum TextPatternRangeEndpoint target){
    TextRange *r=range_obj(i);if(!endpoint_valid(endpoint)||!endpoint_valid(target)||!same_range(r,other))return E_INVALIDARG;
    AcquireSRWLockShared(&r->state->lock);Node *n=range_node(r);
    if(n)set_endpoint(r,endpoint,endpoint_at(range_obj(other),target));
    int valid=n!=NULL;ReleaseSRWLockShared(&r->state->lock);return valid?S_OK:UIA_E_ELEMENTNOTAVAILABLE;
}
static HRESULT queue_text_action(TextRange *r,int kind){
    AccessibleState *s=r->state;HRESULT hr=UIA_E_ELEMENTNOTAVAILABLE;AcquireSRWLockExclusive(&s->lock);
    Node *n=range_node(r);
    if(n){
        if(n->kind==1)hr=UIA_E_NOTSUPPORTED;
        else if(!n->enabled)hr=UIA_E_ELEMENTNOTENABLED;
        else if(!n->view.valid||(n->rich&&!n->rich_actions))hr=UIA_E_NOTSUPPORTED;
        else{
            hr=HRESULT_FROM_WIN32(ERROR_BUSY);
            for(unsigned j=0;j<ACTION_MAX;j++)if(!s->actions[j].serial){
                if(s->serial==UINT32_MAX)break;
                int a,b;endpoints(r,&a,&b);
                uint32_t serial=++s->serial;
                s->actions[j]=(PendingTextAction){serial,r->id,r->revision,kind,a,b,0,n->rich?n->rich->key:0};
                if(PostMessageW(s->hwnd,KUI_ACCESS_TEXT,(WPARAM)serial,(LPARAM)s->window_id))hr=S_OK;
                else{s->actions[j].serial=0;hr=E_FAIL;}
                break;
            }
        }
    }
    ReleaseSRWLockExclusive(&s->lock);return hr;
}
static HRESULT STDMETHODCALLTYPE range_select(ITextRangeProvider *i){return queue_text_action(range_obj(i),1);}
static HRESULT STDMETHODCALLTYPE range_add_remove(ITextRangeProvider *i){return range_unimplemented(range_obj(i));}
static HRESULT STDMETHODCALLTYPE range_scroll(ITextRangeProvider *i,WINBOOL top){return queue_text_action(range_obj(i),top?2:3);}
static HRESULT STDMETHODCALLTYPE range_children(ITextRangeProvider *i,SAFEARRAY **out){
    *out=NULL;TextRange *r=range_obj(i);AcquireSRWLockShared(&r->state->lock);int ok=range_node(r)!=NULL;ReleaseSRWLockShared(&r->state->lock);
    if(!ok)return UIA_E_ELEMENTNOTAVAILABLE;
    *out=SafeArrayCreateVector(VT_UNKNOWN,0,0);return *out?S_OK:E_OUTOFMEMORY;
}
static ITextRangeProviderVtbl range_v={range_qi,range_add,range_release,range_clone,range_compare,range_compare_end,range_expand,range_find_attribute,range_find_text,range_attribute,range_rectangles,range_enclosing,range_text,range_move,range_move_end,range_move_to,range_select,range_add_remove,range_add_remove,range_scroll,range_children};
static HRESULT STDMETHODCALLTYPE text_selection(ITextProvider *i,SAFEARRAY **out){
    *out=NULL;Provider *p=OBJ(i,text);AccessibleState *s=p->state;ITextRangeProvider *range=NULL;
    AcquireSRWLockShared(&s->lock);Node *n=doc_node(p);HRESULT hr=n?range_make(s,p->id,n->revision,n->left,n->right,&range):UIA_E_ELEMENTNOTAVAILABLE;
    ReleaseSRWLockShared(&s->lock);if(FAILED(hr))return hr;
    SAFEARRAY *a=SafeArrayCreateVector(VT_UNKNOWN,0,1);if(!a){ITextRangeProvider_Release(range);return E_OUTOFMEMORY;}
    LONG index=0;hr=SafeArrayPutElement(a,&index,range);ITextRangeProvider_Release(range);
    if(FAILED(hr)){SafeArrayDestroy(a);return hr;}*out=a;return S_OK;
}
static HRESULT text_unimplemented(Provider *p){
    AcquireSRWLockShared(&p->state->lock);int ok=doc_node(p)!=NULL;ReleaseSRWLockShared(&p->state->lock);
    return ok?UIA_E_NOTSUPPORTED:UIA_E_ELEMENTNOTAVAILABLE;
}
static HRESULT rich_text_visible(Provider *p,TextGeometry *g,SAFEARRAY **out){
    RichGeometry *rich=g->rich;int spans[4096][2];unsigned count=0;size_t ci=0,ri=0;
    if(g->visible)for(size_t a=0;a<(size_t)g->units;){size_t b=a+1;while(b<(size_t)g->units&&!g->boundary[b])b++;int visible=0;
        while(ri<rich->cell_count&&rich->cells[ri].end<=a)ri++;
        for(size_t j=ri;j<rich->cell_count&&rich->cells[j].start<b;j++)if(rich_visible_box(g,&rich->cells[j],NULL)){visible=1;break;}
        while(ci<rich->caret_count&&rich->carets[ci].offset<a)ci++;
        if(!visible&&ci<rich->caret_count&&rich->carets[ci].offset==a&&g->value[a]==L'\n')visible=rich_caret_visible(g,&rich->carets[ci]);
        if(visible){if(count&&spans[count-1][1]==(int)a)spans[count-1][1]=(int)b;else{spans[count][0]=(int)a;spans[count][1]=(int)b;count++;}}
        a=b;
    }
    if(!geometry_current(g)){geometry_drop(g);return UIA_E_ELEMENTNOTAVAILABLE;}
    uint64_t revision=g->revision;geometry_drop(g);SAFEARRAY *arr=SafeArrayCreateVector(VT_UNKNOWN,0,count);if(!arr)return E_OUTOFMEMORY;
    for(unsigned j=0;j<count;j++){ITextRangeProvider *range=NULL;HRESULT hr=range_make(p->state,p->id,revision,spans[j][0],spans[j][1],&range);if(SUCCEEDED(hr)){LONG index=(LONG)j;hr=SafeArrayPutElement(arr,&index,range);ITextRangeProvider_Release(range);}if(FAILED(hr)){SafeArrayDestroy(arr);return hr;}}
    *out=arr;return S_OK;
}
static double rich_axis_distance(double value,double start,double end){return value<start?start-value:value>end?value-end:0;}
static HRESULT rich_text_point(Provider *p,TextGeometry *g,struct UiaPoint point,ITextRangeProvider **out){
    if(!g->visible){geometry_drop(g);return UIA_E_NOTSUPPORTED;}
    double x=fmin(g->clip_r,fmax(g->clip_l,(point.x-g->origin.x)/g->scale))-g->view.x+g->view.scroll_x;
    double y=fmin(g->clip_b,fmax(g->clip_t,(point.y-g->origin.y)/g->scale))-g->view.y+g->view.scroll_y;
    double best_y=HUGE_VAL,best_x=HUGE_VAL;size_t offset=0;int found=0;RichGeometry *rich=g->rich;
    for(size_t i=0;i<rich->cell_count;i++){
        const KuiRichGeometryCell *c=&rich->cells[i];if(!rich_visible_box(g,c,NULL))continue;
        double dy=rich_axis_distance(y,c->y,c->y+c->h),dx=rich_axis_distance(x,c->x,c->x+c->w);
        if(!found||dy<best_y||(dy==best_y&&dx<best_x)){best_y=dy;best_x=dx;offset=x<c->pivot?c->left_hit:c->right_hit;found=1;}
    }
    // Blank rows and points outside a painted glyph use actual caret geometry; cell samples win
    // equal-distance ties, preserving the native captured leading/trailing threshold.
    for(size_t i=0;i<rich->caret_count;i++){
        const KuiRichGeometryCaret *c=&rich->carets[i];if(!rich_caret_visible(g,c))continue;
        double dy=rich_axis_distance(y,c->y,c->y+c->h),dx=fabs(x-c->x);
        if(!found||dy<best_y||(dy==best_y&&dx<best_x)){best_y=dy;best_x=dx;offset=c->offset;found=1;}
    }
    HRESULT hr=!found?UIA_E_NOTSUPPORTED:!geometry_current(g)?UIA_E_ELEMENTNOTAVAILABLE:range_make(p->state,p->id,g->revision,(int)offset,(int)offset,out);geometry_drop(g);return hr;
}
static HRESULT STDMETHODCALLTYPE text_visible(ITextProvider *i,SAFEARRAY **out){
    *out=NULL;Provider *p=OBJ(i,text);TextGeometry g;HRESULT hr=geometry_load(p->state,p->id,0,&g);if(FAILED(hr))return hr;
    if(g.rich)return rich_text_visible(p,&g,out);
    // Group adjacent visible graphemes; offscreen text is excluded, including
    // horizontal clipping in unwrapped editors. One bounded pass on demand.
    int spans[4096][2];unsigned count=0;IDWriteTextLayout *layout=NULL;
    if(g.visible&&g.units){
        hr=geometry_layout(&g,&layout);
        if(SUCCEEDED(hr)){
            int a=0;
            while(a<g.units){int b=a+1;while(b<g.units&&!g.boundary[b])b++;
                int visible=0;hr=cluster_visible(&g,layout,a,b,&visible);if(FAILED(hr))break;
                if(visible){if(count&&spans[count-1][1]==a)spans[count-1][1]=b;else{spans[count][0]=a;spans[count][1]=b;count++;}}
                a=b;
            }
        }
        if(layout)IDWriteTextLayout_Release(layout);if(FAILED(hr))return hr;
    }
    if(!geometry_current(&g))return UIA_E_ELEMENTNOTAVAILABLE;
    SAFEARRAY *arr=SafeArrayCreateVector(VT_UNKNOWN,0,count);if(!arr)return E_OUTOFMEMORY;
    for(unsigned j=0;j<count;j++){ITextRangeProvider *range=NULL;hr=range_make(p->state,p->id,g.revision,spans[j][0],spans[j][1],&range);
        if(SUCCEEDED(hr)){LONG index=(LONG)j;hr=SafeArrayPutElement(arr,&index,range);ITextRangeProvider_Release(range);}
        if(FAILED(hr)){SafeArrayDestroy(arr);return hr;}
    }
    *out=arr;return S_OK;
}
static HRESULT STDMETHODCALLTYPE text_child(ITextProvider *i,IRawElementProviderSimple *child,ITextRangeProvider **out){(void)child;*out=NULL;return text_unimplemented(OBJ(i,text));}
static HRESULT STDMETHODCALLTYPE text_point(ITextProvider *i,struct UiaPoint point,ITextRangeProvider **out){
    *out=NULL;if(!isfinite(point.x)||!isfinite(point.y))return E_INVALIDARG;
    Provider *p=OBJ(i,text);TextGeometry g;HRESULT hr=geometry_load(p->state,p->id,0,&g);if(FAILED(hr))return hr;
    if(g.rich)return rich_text_point(p,&g,point,out);
    if(!g.visible)return UIA_E_NOTSUPPORTED;
    IDWriteTextLayout *layout=NULL;hr=geometry_layout(&g,&layout);if(FAILED(hr))return hr;
    double x=fmin(g.clip_r,fmax(g.clip_l,(point.x-g.origin.x)/g.scale));
    double y=fmin(g.clip_b,fmax(g.clip_t,(point.y-g.origin.y)/g.scale));
    BOOL trailing=FALSE,inside=FALSE;DWRITE_HIT_TEST_METRICS m={0};
    hr=IDWriteTextLayout_HitTestPoint(layout,(float)(x-g.view.x+g.view.scroll_x),(float)(y-g.view.y+g.view.scroll_y),&trailing,&inside,&m);
    IDWriteTextLayout_Release(layout);if(FAILED(hr))return hr;
    UINT32 raw=m.textPosition+(trailing?m.length:0);int at=(int)(raw>(UINT32)g.units?(UINT32)g.units:raw);
    while(at>0&&!g.boundary[at])at--;
    if(!geometry_current(&g))return UIA_E_ELEMENTNOTAVAILABLE;
    return range_make(p->state,p->id,g.revision,at,at,out);
}
static HRESULT STDMETHODCALLTYPE text_document(ITextProvider *i,ITextRangeProvider **out){
    *out=NULL;Provider *p=OBJ(i,text);AcquireSRWLockShared(&p->state->lock);Node *n=doc_node(p);
    HRESULT hr=n?range_make(p->state,p->id,n->revision,0,n->units,out):UIA_E_ELEMENTNOTAVAILABLE;
    ReleaseSRWLockShared(&p->state->lock);return hr;
}
static HRESULT STDMETHODCALLTYPE text_supported(ITextProvider *i,enum SupportedTextSelection *out){
    Provider *p=OBJ(i,text);AcquireSRWLockShared(&p->state->lock);Node *n=doc_node(p);int ok=n!=NULL,actions=n&&n->view.valid&&n->enabled;ReleaseSRWLockShared(&p->state->lock);
    if(!ok)return UIA_E_ELEMENTNOTAVAILABLE;
    *out=actions?SupportedTextSelection_Single:SupportedTextSelection_None;return S_OK;
}
static ITextProviderVtbl text_v={tx_qi,tx_add,tx_release,text_selection,text_visible,text_child,text_point,text_document,text_supported};

static IValueProviderVtbl value_v={v_qi,v_add,v_release,value_set,value_get,value_readonly};
static IRangeValueProviderVtbl range_value_v={rv_qi,rv_add,rv_release,range_set,range_get,range_ro,range_max,range_min,range_large_get,range_small_get};
static IRawElementProviderSimpleVtbl simple_v={s_qi,s_add,s_release,options,pattern,property,host};
static IRawElementProviderFragmentVtbl fragment_v={f_qi,f_add,f_release,navigate,runtime_id,bounds,embedded,set_focus,get_root};
static IRawElementProviderFragmentRootVtbl root_v={r_qi,r_add,r_release,from_point,get_focus};
static IInvokeProviderVtbl invoke_v={i_qi,i_add,i_release,invoke_action};
static IToggleProviderVtbl toggle_v={t_qi,t_add,t_release,toggle_action,toggle_state};
static ISelectionProviderVtbl selection_v={sel_qi,sel_add,sel_release,sel_get,sel_multiple,sel_required};
static ISelectionItemProviderVtbl selection_item_v={si_qi,si_add,si_release,si_select,si_additem,si_remove,si_selected,si_container};
static IExpandCollapseProviderVtbl expand_v={ex_qi,ex_add,ex_release,expand_action,collapse_action,expand_state};
// Compare completed snapshots, not transient compose calls. Initial publication,
// removal, re-opt-in and identical names are silent. A live Text node emits the
// live-region event instead of a duplicate NamePropertyChanged announcement.
enum { LABEL_NO_CHANGE=0,LABEL_NAME_CHANGE=1,LABEL_LIVE_CHANGE=2 };
static int label_change_kind(const Node *old,const Node *now){
    if(!old||!now||old->kind!=1||now->kind!=1||old->id!=now->id||!wcscmp(old->name,now->name))return LABEL_NO_CHANGE;
    return now->live_setting?LABEL_LIVE_CHANGE:LABEL_NAME_CHANGE;
}
void access_commit(AccessibleState *s){
    if(!s)return;
    struct Change {uint32_t id;PROPERTYID property;int old_value,new_value;};
    struct Change changes[A11Y_MAX*8];unsigned count=0;
    struct TextChange {uint32_t id;int text,selection;} text_changes[A11Y_MAX];unsigned text_count=0;
    struct LabelChange {uint32_t id;int kind;BSTR before,after;};
    struct LabelChange label_changes[A11Y_MAX];unsigned label_count=0;
    state_ref(s);
    int listening=UiaClientsAreListening();
    AcquireSRWLockExclusive(&s->lock);
    uint32_t old=s->published.focused;Node *old_focus=node(&s->published,old);uint32_t old_session=old_focus?old_focus->menu_session:0;uint64_t old_range=old_focus?old_focus->range_incarnation:0;
    // An expanded branch is real only when its visible submenu was successfully registered.
    for(unsigned j=0;j<s->staging.count;j++){Node *n=&s->staging.nodes[j];if(n->kind==KUI_KIND_MENU_ITEM&&n->menu_submenu&&n->checked&&!menu_child(&s->staging,n->id))n->menu_broken=1;}
    for(unsigned j=0;j<s->staging.count;j++){Node *n=&s->staging.nodes[j],*prev=node(&s->published,n->id);if(n->kind==KUI_KIND_SLIDER){if(prev&&prev->kind==KUI_KIND_SLIDER&&prev->range_session==n->range_session&&prev->range_incarnation)n->range_incarnation=prev->range_incarnation;else if(s->revision!=UINT64_MAX)n->range_incarnation=++s->revision;else n->enabled=0;}}
    if(listening)for(unsigned j=0;j<s->staging.count;j++){
        Node *n=&s->staging.nodes[j],*prev=node(&s->published,n->id);
        if(prev&&prev->kind==n->kind&&prev->menu_session==n->menu_session&&prev->range_incarnation==n->range_incarnation){
            if(prev->enabled!=n->enabled)changes[count++]=(struct Change){n->id,UIA_IsEnabledPropertyId,prev->enabled,n->enabled};
            if(n->kind==KUI_KIND_SLIDER){
                if(prev->range_value!=n->range_value)changes[count++]=(struct Change){n->id,UIA_RangeValueValuePropertyId,prev->range_value,n->range_value};
                if((prev->range_readonly||!prev->enabled)!=(n->range_readonly||!n->enabled))changes[count++]=(struct Change){n->id,UIA_RangeValueIsReadOnlyPropertyId,prev->range_readonly||!prev->enabled,n->range_readonly||!n->enabled};
                if(prev->range_lower!=n->range_lower)changes[count++]=(struct Change){n->id,UIA_RangeValueMinimumPropertyId,prev->range_lower,n->range_lower};
                if(prev->range_upper!=n->range_upper)changes[count++]=(struct Change){n->id,UIA_RangeValueMaximumPropertyId,prev->range_upper,n->range_upper};
                if(prev->range_step!=n->range_step)changes[count++]=(struct Change){n->id,UIA_RangeValueSmallChangePropertyId,prev->range_step,n->range_step};
                if(range_large(prev)!=range_large(n))changes[count++]=(struct Change){n->id,UIA_RangeValueLargeChangePropertyId,range_large(prev),range_large(n)};
            }
            if(menu_branch(n)&&menu_branch(prev)&&prev->checked!=n->checked)changes[count++]=(struct Change){n->id,UIA_ExpandCollapseExpandCollapseStatePropertyId,prev->checked?ExpandCollapseState_Expanded:ExpandCollapseState_Collapsed,n->checked?ExpandCollapseState_Expanded:ExpandCollapseState_Collapsed};
            if((n->kind==3||n->kind==4)&&prev->checked!=n->checked)changes[count++]=(struct Change){n->id,UIA_ToggleToggleStatePropertyId,prev->checked,n->checked};
            if(selection_item_kind(n->kind)&&prev->parent==n->parent&&prev->checked!=n->checked)changes[count++]=(struct Change){n->id,UIA_SelectionItemIsSelectedPropertyId,prev->checked,n->checked};
            if(n->kind==KUI_KIND_TAB_LIST){int before=selected_child(&s->published,n->id)!=0,after=selected_child(&s->staging,n->id)!=0;if(before!=after)changes[count++]=(struct Change){n->id,UIA_SelectionIsSelectionRequiredPropertyId,before,after};}
            if(n->kind==KUI_KIND_LIST&&prev->multiple!=n->multiple)changes[count++]=(struct Change){n->id,UIA_SelectionCanSelectMultiplePropertyId,prev->multiple,n->multiple};
            if(n->kind==1&&prev->live_setting!=n->live_setting)changes[count++]=(struct Change){n->id,UIA_LiveSettingPropertyId,prev->live_setting,n->live_setting};
            int label_change=label_change_kind(prev,n);
            if(label_change==LABEL_LIVE_CHANGE)label_changes[label_count++]=(struct LabelChange){n->id,label_change,NULL,NULL};
            else if(label_change==LABEL_NAME_CHANGE){
                BSTR before=SysAllocString(prev->name),after=SysAllocString(n->name);
                if(before&&after)label_changes[label_count++]=(struct LabelChange){n->id,label_change,before,after};
                else{SysFreeString(before);SysFreeString(after);}
            }
        }
    }
    // Ranges survive caret-only redraws, but never document edits, removal or re-opt-in.
    for(unsigned j=0;j<s->staging.count;j++){
        Node *n=&s->staging.nodes[j],*p=node(&s->published,n->id);
        if(n->document){
            int same=p&&p->document&&p->units==n->units&&!memcmp(p->value,n->value,(size_t)n->units*sizeof(WCHAR));
            if(listening&&p&&p->document){int sel=p->left!=n->left||p->right!=n->right;int format=same&&((p->style!=NULL)!=(n->style!=NULL)||(p->style&&n->style&&memcmp(p->style,n->style,(size_t)n->units)));if(!same||format||sel)text_changes[text_count++]=(struct TextChange){n->id,!same||format,sel};}
            if(same)n->revision=p->revision;
            else if(s->revision!=UINT64_MAX)n->revision=++s->revision;
            else n->document=0;
        }
    }
    Node *staged_focus=node(&s->staging,s->staging.focused);
    if(!staged_focus||staged_focus->kind==1||container_kind(staged_focus->kind)||!staged_focus->enabled)s->staging.focused=0;
    clear_values(&s->published);
    s->published.count=s->staging.count;s->published.focused=s->staging.focused;
    memcpy(s->published.nodes,s->staging.nodes,s->staging.count*sizeof(Node));
    // Transfer ownership of staged values; the next begin must not free them.
    s->staging.count=0;
    for(unsigned i=0;i<ACTION_MAX;i++)if(s->actions[i].serial&&!action_live(s,&s->actions[i]))s->actions[i].serial=0;
    for(unsigned i=0;i<ACTION_MAX;i++)if(s->menu_actions[i].serial&&!menu_pending_live(s,&s->menu_actions[i]))s->menu_actions[i].serial=0;
    for(unsigned i=0;i<ACTION_MAX;i++)if(s->range_actions[i].serial&&!range_pending_live(s,&s->range_actions[i]))s->range_actions[i].serial=0;
    uint32_t now=s->published.focused;Node *now_focus=node(&s->published,now);int changed=old!=now||old_session!=(now_focus?now_focus->menu_session:0)||old_range!=(now_focus?now_focus->range_incarnation:0);
    ReleaseSRWLockExclusive(&s->lock);
    if(listening){
        if(changed){Provider *p=provider_current(s,now);if(p){if(keyboard_focus(p,s->hwnd))UiaRaiseAutomationEvent(&p->simple,UIA_AutomationFocusChangedEventId);drop(p);}}
        for(unsigned j=0;j<text_count;j++){
            struct TextChange *c=&text_changes[j];Provider *p=provider(s,c->id);if(!p)continue;
            Node n={0};if(copy_node(p,&n,NULL)&&n.document){if(c->text)UiaRaiseAutomationEvent(&p->simple,UIA_Text_TextChangedEventId);if(c->selection)UiaRaiseAutomationEvent(&p->simple,UIA_Text_TextSelectionChangedEventId);}drop(p);
        }
        for(unsigned j=0;j<label_count;j++){
            struct LabelChange *c=&label_changes[j];Provider *p=provider(s,c->id);
            if(p){
                Node n={0};
                if(copy_node(p,&n,NULL)&&n.kind==1){
                    if(c->kind==LABEL_LIVE_CHANGE&&n.live_setting)UiaRaiseAutomationEvent(&p->simple,UIA_LiveRegionChangedEventId);
                    else if(c->kind==LABEL_NAME_CHANGE&&!n.live_setting&&c->after&&!wcscmp(n.name,c->after)){
                        VARIANT a,b;VariantInit(&a);VariantInit(&b);a.vt=b.vt=VT_BSTR;a.bstrVal=c->before;b.bstrVal=c->after;
                        UiaRaiseAutomationPropertyChangedEvent(&p->simple,UIA_NamePropertyId,a,b);
                    }
                }
                drop(p);
            }
            SysFreeString(c->before);SysFreeString(c->after);
        }
        for(unsigned j=0;j<count;j++){
            struct Change *c=&changes[j];Provider *p=provider_current(s,c->id);if(!p)continue;
            VARIANT a,b;VariantInit(&a);VariantInit(&b);
            if(c->property==UIA_IsEnabledPropertyId||c->property==UIA_SelectionItemIsSelectedPropertyId||c->property==UIA_SelectionIsSelectionRequiredPropertyId||c->property==UIA_SelectionCanSelectMultiplePropertyId||c->property==UIA_RangeValueIsReadOnlyPropertyId){set_bool(&a,c->old_value);set_bool(&b,c->new_value);}
            else if(c->property==UIA_RangeValueValuePropertyId||c->property==UIA_RangeValueMinimumPropertyId||c->property==UIA_RangeValueMaximumPropertyId||c->property==UIA_RangeValueSmallChangePropertyId||c->property==UIA_RangeValueLargeChangePropertyId){set_double(&a,c->old_value);set_double(&b,c->new_value);}else{set_int(&a,c->old_value);set_int(&b,c->new_value);}
            UiaRaiseAutomationPropertyChangedEvent(&p->simple,c->property,a,b);
            if(c->property==UIA_SelectionItemIsSelectedPropertyId){Node n={0};if(copy_node(p,&n,NULL)){if(n.kind==KUI_KIND_TAB_ITEM&&c->new_value)UiaRaiseAutomationEvent(&p->simple,UIA_SelectionItem_ElementSelectedEventId);else if(n.kind==KUI_KIND_LIST_ITEM){unsigned selected=0;AcquireSRWLockShared(&s->lock);selected=selected_count(&s->published,n.parent);ReleaseSRWLockShared(&s->lock);UiaRaiseAutomationEvent(&p->simple,c->new_value?(selected>1?UIA_SelectionItem_ElementAddedToSelectionEventId:UIA_SelectionItem_ElementSelectedEventId):UIA_SelectionItem_ElementRemovedFromSelectionEventId);}}}
            drop(p);
        }
    }
    state_unref(s);
}
int access_enabled(AccessibleState *s,uint32_t id,int invoke){
    if(!s)return 0;AcquireSRWLockShared(&s->lock);
    Node *n=node(&s->published,id);int eligible=n&&n->kind!=1&&!container_kind(n->kind)&&!menu_kind(n->kind)&&n->enabled&&(!invoke||n->kind==2||n->kind==3||n->kind==4);
    ReleaseSRWLockShared(&s->lock);return eligible;
}
int access_select_enabled(AccessibleState *s,uint32_t id,int mode){if(!s)return 0;AcquireSRWLockShared(&s->lock);Node *n=node(&s->published,id);int eligible=selection_change(&s->published,n,mode);ReleaseSRWLockShared(&s->lock);return eligible;}
LRESULT access_getobject(AccessibleState *s,WPARAM wp,LPARAM lp){
    if(!s||lp!=UiaRootObjectId)return 0;
    Provider *p=provider(s,0);if(!p)return 0;
    LRESULT r=UiaReturnRawElementProvider(s->hwnd,wp,lp,&p->simple);drop(p);return r;
}
