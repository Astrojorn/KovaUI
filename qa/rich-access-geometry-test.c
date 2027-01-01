// Actual native renderer and provider snapshots on a private hidden HWND. Effective visibility is
// explicitly simulated only for pure clipping/hit helpers, never exposed as a real visible window.
#include "../native/accessibility.c"
#include <stdio.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"rich access QA line %d: %s\n",__LINE__,#x);result=1;goto done;}}while(0)
int qa_rich_layout(HWND hwnd,AccessibleState *state,uint32_t base);
int qa_rich_publish(const uint8_t *text,size_t len,float scroll_y,int actions);
KuiTextAction qa_rich_take(uint32_t serial,const uint8_t *text,size_t len);
KuiSpanCaret qa_rich_caret(size_t offset);
void qa_rich_cleanup(void);
void qa_rich_shift(float x);
static const uint8_t raw[]="A e\xcc\x81 \xf0\x9f\x98\x80\nB",mask[]={3,1,3,0,0,1,3,0,0,0,1,3,3};
static int stage(AccessibleState *s,const uint8_t *text,size_t len,int actions,float scroll){access_begin(s,1);if(!access_add(s,1,8,(const uint8_t*)"rich",4,10,10,180,160,1,0)||!access_document(s,1,text,len,mask,0,0))return 0;int ok=qa_rich_publish(text,len,scroll,actions);access_commit(s);return ok;}
int main(void){
    HWND h=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"STATIC",L"KovaUI hidden rich access",WS_POPUP,0,0,200,180,NULL,NULL,GetModuleHandleW(NULL),NULL);
    AccessibleState *s=NULL;ITextRangeProvider *range=NULL,*point_range=NULL;Provider *p=NULL;TextGeometry g={0},old={0};SAFEARRAY *arr=NULL;int result=0,ready=0;
    CHECK(h&&!IsWindowVisible(h)&&GetFocus()!=h&&GetForegroundWindow()!=h);s=access_new(h,77);CHECK(s);CHECK(qa_rich_layout(h,s,701));ready=1;
    CHECK(stage(s,raw,sizeof raw-1,0,0));Node *n=node(&s->published,1);CHECK(n&&n->rich&&n->rich_intent&&!n->rich_actions&&n->units==9&&n->rich->caret_count==8&&n->rich->cell_count>=6);
    CHECK(SUCCEEDED(geometry_load(s,1,0,&g))&&!g.visible&&g.rich);KuiSpanCaret c=qa_rich_caret(11);CHECK(c.valid&&c.x>100&&c.y>0);
    KuiRichGeometryCaret last=g.rich->carets[g.rich->caret_count-2];CHECK(last.offset==8&&fabsf(last.x-c.x)<.02f&&fabsf(last.y-c.y)<.02f);
    p=provider(s,1);CHECK(p);CHECK(SUCCEEDED(range_make(s,1,n->revision,0,n->units,&range)));CHECK(FAILED(ITextRangeProvider_Select(range)));
    CHECK(SUCCEEDED(ITextRangeProvider_GetBoundingRectangles(range,&arr))&&arr);LONG upper=-1;CHECK(SUCCEEDED(SafeArrayGetUBound(arr,1,&upper))&&upper==-1);SafeArrayDestroy(arr);arr=NULL;
    struct UiaPoint point={.x=g.origin.x+10+(c.x+.1)*g.scale,.y=g.origin.y+10+(c.y+c.height/2)*g.scale};CHECK(text_point(&p->text,point,&point_range)==(HRESULT)UIA_E_NOTSUPPORTED&&!point_range);
    // Simulation of an onscreen viewport only for pure real-snapshot geometry helpers. Window
    // stays hidden, external provider behavior above correctly exposes no visible ranges.
    g.visible=1;g.clip_r=190;g.clip_b=170;
    CHECK(SUCCEEDED(rich_text_point(p,&g,point,&point_range))&&point_range);int a,b;endpoints(range_obj(point_range),&a,&b);CHECK(a==8&&b==8);ITextRangeProvider_Release(point_range);point_range=NULL;
    CHECK(SUCCEEDED(geometry_load(s,1,0,&g)));g.visible=1;g.clip_r=190;g.clip_b=170;
    CHECK(SUCCEEDED(rich_range_rectangles(&g,8,9,&arr))&&arr);CHECK(SUCCEEDED(SafeArrayGetUBound(arr,1,&upper))&&upper==3);double *v=NULL;CHECK(SUCCEEDED(SafeArrayAccessData(arr,(void**)&v)));int rect_ok=fabs(v[0]-(point.x-.1*g.scale))<2&&v[2]>0&&v[3]>0;SafeArrayUnaccessData(arr);CHECK(rect_ok);SafeArrayDestroy(arr);arr=NULL;
    CHECK(SUCCEEDED(geometry_load(s,1,0,&g)));g.visible=1;g.clip_r=190;g.clip_b=170;CHECK(SUCCEEDED(rich_text_visible(p,&g,&arr)));CHECK(SUCCEEDED(SafeArrayGetUBound(arr,1,&upper))&&upper>=0);SafeArrayDestroy(arr);arr=NULL;
    // Same exact layouts and source: reuse immutable geometry across scroll republish.
    CHECK(SUCCEEDED(geometry_load(s,1,0,&old)));RichGeometry *same=old.rich;uint64_t prior_key=same->key;CHECK(stage(s,raw,sizeof raw-1,1,5));n=node(&s->published,1);CHECK(n&&n->rich==same&&!geometry_current(&old));geometry_drop(&old);
    CHECK(SUCCEEDED(ITextRangeProvider_Select(range)));uint32_t token=s->serial;CHECK(access_action_id(s,token)==1);CHECK(access_take(s,token,1,raw,sizeof raw-1).kind==0); // legacy action cannot consume rich
    CHECK(SUCCEEDED(ITextRangeProvider_Select(range)));token=s->serial;CHECK(access_action_id(s,token)==1);KuiTextAction act=qa_rich_take(token,raw,sizeof raw-1);CHECK(act.kind==1&&act.left==0&&act.right==12);
    CHECK(SUCCEEDED(ITextRangeProvider_Select(range)));token=s->serial;CHECK(access_action_id(s,token)==1);qa_rich_shift(28);CHECK(qa_rich_take(token,raw,sizeof raw-1).kind==0);qa_rich_shift(22);CHECK(SUCCEEDED(ITextRangeProvider_Select(range)));token=s->serial;CHECK(access_action_id(s,token)==1);CHECK(qa_rich_layout(h,s,703));CHECK(qa_rich_take(token,raw,sizeof raw-1).kind==0); // actual new layout invalidates old key
    CHECK(stage(s,raw,sizeof raw-1,1,0));n=node(&s->published,1);CHECK(n&&n->rich&&n->rich->key!=prior_key);
    uint8_t wrong[sizeof raw];memcpy(wrong,raw,sizeof raw);wrong[0]='Z';CHECK(!stage(s,wrong,sizeof raw-1,1,0));n=node(&s->published,1);CHECK(n&&n->document&&n->rich_intent&&!n->view.valid&&!n->rich);
    CHECK(!IsWindowVisible(h)&&GetFocus()!=h&&GetForegroundWindow()!=h);puts("Rich UIA snapshot: real decorated mixed layout, UTF8/UTF16, hidden/simulated clip-hit-visible, reuse, action identity and text-only fallback passed");
done:
    if(arr)SafeArrayDestroy(arr);if(point_range)ITextRangeProvider_Release(point_range);if(range)ITextRangeProvider_Release(range);if(p)drop(p);geometry_drop(&g);geometry_drop(&old);if(ready)qa_rich_cleanup();if(s)access_destroy(s);if(h)DestroyWindow(h);return result;
}
