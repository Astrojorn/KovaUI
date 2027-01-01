// Actual renderer owner-thread helper for hidden provider QA; no translated input or visible HWND.
#include "../native/win32.c"
static KuiRichGeometryPart pieces[2];
static const uint8_t raw[]="A e\xcc\x81 \xf0\x9f\x98\x80\nB";
int qa_rich_layout(HWND hwnd,AccessibleState *state,uint32_t base){
    if(!writer&&FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,&IID_IDWriteFactory,(IUnknown**)&writer)))return 0;
    owner=GetCurrentThreadId();current=&windows[0];current->hwnd=hwnd;current->id=77;current->accessible=state;current->scale=96;live_windows=1;
    release_span_layouts();
    uint8_t first_mask[]={1,1,1,0,0,1,1,0,0,0,1},second_mask[]={1,1};
    KuiTextSpan fg={0,1,SPAN_BOLD,0};KuiTextBackground bg={0,1,0x123456};
    if(!span_build_decorated(&span_layouts[0],raw,10,first_mask,sizeof first_mask,&fg,1,&bg,1,1,16,180))return 0;
    span_layouts[0].id=base;KuiSpanMetrics m=span_metrics(&span_layouts[0]);if(!m.valid)return 0;
    if(!span_build_decorated(&span_layouts[1],raw+11,1,second_mask,sizeof second_mask,NULL,0,NULL,0,2,14,158))return 0;
    span_layouts[1].id=base+1;if(!kui_span_layout_prepare_access(base)||!kui_span_layout_prepare_access(base+1))return 0;pieces[0]=(KuiRichGeometryPart){base,0,10,0,0};pieces[1]=(KuiRichGeometryPart){base+1,11,12,m.height,22};return 1;
}
int qa_rich_publish(const uint8_t *text,size_t len,float scroll_y,int actions){return kui_access_rich_view(1,text,len,pieces,2,10,10,180,160,0,scroll_y,actions);}
KuiTextAction qa_rich_take(uint32_t serial,const uint8_t *text,size_t len){return kui_access_take_rich(serial,1,text,len,pieces,2);}
KuiSpanCaret qa_rich_caret(size_t offset){if(offset<=10)return span_caret(&span_layouts[0],offset);KuiSpanCaret c=span_caret(&span_layouts[1],offset-11);c.x+=pieces[1].x;c.y+=pieces[1].y;return c;}
void qa_rich_cleanup(void){release_span_layouts();release_fonts();if(writer){IDWriteFactory_Release(writer);writer=NULL;}current->accessible=NULL;current->hwnd=NULL;current=NULL;owner=0;live_windows=0;}

void qa_rich_shift(float x){pieces[1].x=x;}
