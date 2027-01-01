#ifndef KUI_RICH_SPANS_H
#define KUI_RICH_SPANS_H
// Included by win32.c after the owner, font cache, geometry, and UTF-8 helpers.
// Explicit CPU layout handles are independent of the immutable legacy label cache.
#define SPAN_LAYOUT_LIMIT 64u
#define SPAN_RUN_LIMIT 256u
#define SPAN_TEXT_LIMIT 4096u
#define SPAN_RECT_LIMIT 4097u
#define SPAN_BOLD 1u
#define SPAN_ITALIC 2u
#define SPAN_UNDERLINE 4u
#define SPAN_STRIKE 8u
#define SPAN_CODE 16u
#define SPAN_FOREGROUND 32u
#define SPAN_FLAGS 63u

typedef struct SpanColor {DWRITE_TEXT_RANGE range;uint32_t rgb;} SpanColor;
typedef struct SpanBackgroundRect {D2D1_RECT_F rect;uint32_t rgb;} SpanBackgroundRect;
typedef struct SpanSlot {
    uint32_t id;
    IDWriteTextLayout *layout;
    size_t len;UINT32 units;float size;
    uint16_t *byte_units,*unit_bytes;uint8_t *boundary,*raw;
    KuiRichGeometryCaret *access_carets;size_t access_caret_count;
    KuiRichGeometryCell *access_cells;size_t access_cell_count;int access_ready;
    SpanColor *colors;size_t color_count;
    SpanBackgroundRect *backgrounds;size_t background_count;
    DWRITE_HIT_TEST_METRICS *scratch;UINT32 scratch_capacity;
} SpanSlot;
static SpanSlot span_layouts[SPAN_LAYOUT_LIMIT];
static uint32_t next_span_id;
static void span_slot_clear(SpanSlot *s){
    if(s->layout)IDWriteTextLayout_Release(s->layout);
    if(s->byte_units)HeapFree(GetProcessHeap(),0,s->byte_units);
    if(s->colors)HeapFree(GetProcessHeap(),0,s->colors);
    if(s->backgrounds)HeapFree(GetProcessHeap(),0,s->backgrounds);
    if(s->access_carets)HeapFree(GetProcessHeap(),0,s->access_carets);
    if(s->access_cells)HeapFree(GetProcessHeap(),0,s->access_cells);
    if(s->scratch)HeapFree(GetProcessHeap(),0,s->scratch);
    *s=(SpanSlot){0};
}
static void release_span_layouts(void){for(unsigned i=0;i<SPAN_LAYOUT_LIMIT;i++)if(span_layouts[i].layout)span_slot_clear(&span_layouts[i]);}
static size_t span_layout_count(void){size_t n=0;for(unsigned i=0;i<SPAN_LAYOUT_LIMIT;i++)if(span_layouts[i].layout)n++;return n;}
static SpanSlot *span_find(uint32_t id){if(!id)return NULL;for(unsigned i=0;i<SPAN_LAYOUT_LIMIT;i++)if(span_layouts[i].id==id&&span_layouts[i].layout)return &span_layouts[i];return NULL;}
static int span_boundary(const SpanSlot *s,size_t pos){return s->boundary&&pos<=s->len&&s->boundary[pos]&&s->byte_units[pos]!=UINT16_MAX;}
// Build byte/UTF-16 maps once. Kova supplies the extended-grapheme boundary mask;
// C also rejects malformed UTF-8, noncanonical masks, or scalar-splitting boundaries.
static int span_build(SpanSlot *s,const uint8_t *text,size_t len,const uint8_t *boundary,size_t boundary_len,const KuiTextSpan *spans,size_t count,float size,float width){
    if(!writer||(!text&&len)||len>SPAN_TEXT_LIMIT||!boundary||boundary_len!=len+1||boundary[0]!=1||boundary[len]!=1||count>SPAN_RUN_LIMIT||(!spans&&count)||!isfinite(size)||size<1||size>100||!isfinite(width)||width<0||width>32768)return 0;
    WCHAR wide[SPAN_TEXT_LIMIT];int units=utf8_to_utf16(text,len,wide);if(units<0)return 0;
    size_t maps=(len+1+(size_t)units+1)*sizeof(uint16_t);
    s->byte_units=HeapAlloc(GetProcessHeap(),0,maps+len+1+len);if(!s->byte_units)return 0;
    memset(s->byte_units,0xff,maps);s->unit_bytes=s->byte_units+len+1;s->boundary=(uint8_t*)(s->unit_bytes+units+1);
    memcpy(s->boundary,boundary,len+1);s->raw=s->boundary+len+1;if(len)memcpy(s->raw,text,len);s->len=len;s->units=(UINT32)units;s->size=size;
    size_t byte=0;UINT32 unit=0;
    while(byte<len){
        unsigned c=text[byte];size_t step=c<0x80?1:c<0xe0?2:c<0xf0?3:4;UINT32 advance=step==4?2:1;
        if(step>len-byte||unit+advance>(UINT32)units)goto fail;
        s->byte_units[byte]=(uint16_t)unit;s->unit_bytes[unit]=(uint16_t)byte;byte+=step;unit+=advance;
    }
    if(unit!=(UINT32)units)goto fail;
    s->byte_units[len]=(uint16_t)units;s->unit_bytes[units]=(uint16_t)len;
    for(size_t i=0;i<=len;i++)if(boundary[i]>1||(boundary[i]&&s->byte_units[i]==UINT16_MAX))goto fail;
    size_t previous=0,colors=0;
    for(size_t i=0;i<count;i++){
        const KuiTextSpan *r=&spans[i];
        if(r->start<previous||r->start>=r->end||r->end>len||!span_boundary(s,r->start)||!span_boundary(s,r->end)||(r->flags&~SPAN_FLAGS)||((r->flags&SPAN_FOREGROUND)&&r->foreground>0xffffff))goto fail;
        if(r->flags&SPAN_FOREGROUND)colors++;
        previous=r->end;
    }
    if(colors){s->colors=HeapAlloc(GetProcessHeap(),0,colors*sizeof(SpanColor));if(!s->colors)goto fail;}
    IDWriteTextFormat *f=format(size,0);if(!f)goto fail;
    if(FAILED(IDWriteFactory_CreateTextLayout(writer,wide,(UINT32)units,f,width>0?fmaxf(1,width):1000000.f,1000000.f,&s->layout)))goto fail;
    if(width>0&&FAILED(IDWriteTextLayout_SetWordWrapping(s->layout,DWRITE_WORD_WRAPPING_WRAP)))goto fail;
    for(size_t i=0;i<count;i++){
        const KuiTextSpan *r=&spans[i];UINT32 a=s->byte_units[r->start],b=s->byte_units[r->end];
        DWRITE_TEXT_RANGE range={a,b-a};HRESULT hr=S_OK;
        if(r->flags&SPAN_CODE)hr=IDWriteTextLayout_SetFontFamilyName(s->layout,L"Consolas",range);
        if(SUCCEEDED(hr)&&(r->flags&SPAN_BOLD))hr=IDWriteTextLayout_SetFontWeight(s->layout,DWRITE_FONT_WEIGHT_BOLD,range);
        if(SUCCEEDED(hr)&&(r->flags&SPAN_ITALIC))hr=IDWriteTextLayout_SetFontStyle(s->layout,DWRITE_FONT_STYLE_ITALIC,range);
        if(SUCCEEDED(hr)&&(r->flags&SPAN_UNDERLINE))hr=IDWriteTextLayout_SetUnderline(s->layout,TRUE,range);
        if(SUCCEEDED(hr)&&(r->flags&SPAN_STRIKE))hr=IDWriteTextLayout_SetStrikethrough(s->layout,TRUE,range);
        if(FAILED(hr))goto fail;
        if(r->flags&SPAN_FOREGROUND)s->colors[s->color_count++]=(SpanColor){range,r->foreground};
    }
    return 1;
fail:span_slot_clear(s);return 0;
}
// Separate opt-in background ranges keep the existing KuiTextSpan ABI and glyph draw unchanged.
// Build immutable layout-local rectangles after alignment/reflow. No background range or geometry
// work is repeated in a drawing frame. Every allocation and native count is bounded.
static int span_decorate(SpanSlot *s,const KuiTextBackground *runs,size_t count,int32_t alignment,float width){
    if(!s||!s->layout||count>SPAN_RUN_LIMIT||(!runs&&count)||alignment<0||alignment>2||(alignment!=0&&width<=0))return 0;
    DWRITE_TEXT_ALIGNMENT align=alignment==1?DWRITE_TEXT_ALIGNMENT_CENTER:alignment==2?DWRITE_TEXT_ALIGNMENT_TRAILING:DWRITE_TEXT_ALIGNMENT_LEADING;
    if(FAILED(IDWriteTextLayout_SetTextAlignment(s->layout,align)))return 0;
    size_t previous=0,total=0;UINT32 needed[SPAN_RUN_LIMIT]={0},largest=0;
    for(size_t i=0;i<count;i++){
        const KuiTextBackground *r=&runs[i];if(r->start<previous||r->start>=r->end||r->end>s->len||!span_boundary(s,r->start)||!span_boundary(s,r->end)||r->rgb>0xffffff)return 0;
        UINT32 a=s->byte_units[r->start],b=s->byte_units[r->end];HRESULT hr=IDWriteTextLayout_HitTestTextRange(s->layout,a,b-a,0,0,NULL,0,&needed[i]);
        if((!needed[i]&&FAILED(hr))||needed[i]>SPAN_RECT_LIMIT-total)return 0;
        total+=needed[i];if(needed[i]>largest)largest=needed[i];previous=r->end;
    }
    if(!total)return 1;
    s->backgrounds=HeapAlloc(GetProcessHeap(),0,total*sizeof *s->backgrounds);if(!s->backgrounds)return 0;
    DWRITE_HIT_TEST_METRICS *scratch=HeapAlloc(GetProcessHeap(),0,(size_t)largest*sizeof *scratch);if(!scratch)return 0;
    int ok=1;
    for(size_t i=0;i<count&&ok;i++){
        if(!needed[i])continue;
        const KuiTextBackground *r=&runs[i];UINT32 a=s->byte_units[r->start],b=s->byte_units[r->end],used=0;
        if(FAILED(IDWriteTextLayout_HitTestTextRange(s->layout,a,b-a,0,0,scratch,largest,&used))||used!=needed[i]){ok=0;break;}
        for(UINT32 j=0;j<used;j++){
            DWRITE_HIT_TEST_METRICS m=scratch[j];if(m.width==0||m.height==0)continue;
            if(!geometry(m.left,m.top,m.width,m.height)||s->background_count>=total){ok=0;break;}
            s->backgrounds[s->background_count++]=(SpanBackgroundRect){rect(m.left,m.top,m.width,m.height),r->rgb};
        }
    }
    HeapFree(GetProcessHeap(),0,scratch);return ok;
}
static int span_build_decorated(SpanSlot *s,const uint8_t *text,size_t len,const uint8_t *boundary,size_t boundary_len,const KuiTextSpan *spans,size_t count,const KuiTextBackground *backgrounds,size_t background_count,int32_t alignment,float size,float width){
    if(!span_build(s,text,len,boundary,boundary_len,spans,count,size,width))return 0;
    if(!span_decorate(s,backgrounds,background_count,alignment,width)){span_slot_clear(s);return 0;}
    return 1;
}
static size_t span_byte_from_unit(const SpanSlot *s,UINT32 unit,int forward){
    if(unit>s->units)unit=s->units;
    // If a native position lands inside a surrogate pair, choose the requested edge.
    while(s->unit_bytes[unit]==UINT16_MAX){if(forward)unit++;else unit--;}
    size_t byte=s->unit_bytes[unit];
    // DirectWrite clusters and extended Unicode graphemes are not always identical.
    while(!s->boundary[byte]){if(forward)byte++;else byte--;}
    return byte;
}
static KuiSpanMetrics span_metrics(const SpanSlot *s){
    KuiSpanMetrics out={0};DWRITE_TEXT_METRICS m={0};
    if(s&&s->layout&&SUCCEEDED(IDWriteTextLayout_GetMetrics(s->layout,&m))){out.width=m.widthIncludingTrailingWhitespace;out.height=m.height;out.lines=m.lineCount;out.valid=1;}
    return out;
}
static KuiSpanCaret span_caret(const SpanSlot *s,size_t offset){
    KuiSpanCaret out={0};
    if(!s||!s->layout||!span_boundary(s,offset))return out;
    DWRITE_HIT_TEST_METRICS hm={0};FLOAT x=0,y=0;
    if(SUCCEEDED(IDWriteTextLayout_HitTestTextPosition(s->layout,s->byte_units[offset],FALSE,&x,&y,&hm))){
        out=(KuiSpanCaret){x,y,hm.height>0?hm.height:s->size*1.3f,1};
    }else if(s->len==0){
        KuiSpanMetrics m=span_metrics(s);if(m.valid)out=(KuiSpanCaret){0,0,m.height>0?m.height:s->size*1.3f,1};
    }
    return out;
}
static KuiSpanHit span_hit(const SpanSlot *s,float x,float y){
    KuiSpanHit out={0};if(!s||!s->layout||!isfinite(x)||!isfinite(y))return out;
    WINBOOL trailing=FALSE,inside=FALSE;DWRITE_HIT_TEST_METRICS hm={0};
    if(SUCCEEDED(IDWriteTextLayout_HitTestPoint(s->layout,x,y,&trailing,&inside,&hm))){
        UINT32 unit=hm.textPosition+(trailing?hm.length:0);
        out=(KuiSpanHit){span_byte_from_unit(s,unit,trailing!=FALSE),1,inside!=FALSE,trailing!=FALSE};
    }
    return out;
}
// DirectWrite hit rectangles are queried once for required length, then copied into the
// caller's bounded buffer using reusable per-layout native scratch (only grows as needed).
static KuiSpanSelection span_selection(SpanSlot *s,size_t left,size_t right,KuiSpanRect *out,size_t capacity){
    KuiSpanSelection result={0};
    if(!s||!s->layout||left>right||!span_boundary(s,left)||!span_boundary(s,right)||capacity>SPAN_RECT_LIMIT||(!out&&capacity))return result;
    if(left==right){result.valid=1;return result;}
    UINT32 start=s->byte_units[left],end=s->byte_units[right],needed=0,used=0;
    HRESULT hr=IDWriteTextLayout_HitTestTextRange(s->layout,start,end-start,0,0,NULL,0,&needed);
    if(needed>SPAN_RECT_LIMIT||(!needed&&FAILED(hr)))return result;
    result.valid=1;result.total=needed;result.overflow=needed>capacity;
    if(!needed||!capacity)return result;
    if(s->scratch_capacity<needed){
        DWRITE_HIT_TEST_METRICS *scratch=HeapAlloc(GetProcessHeap(),0,(size_t)needed*sizeof *scratch);if(!scratch)return (KuiSpanSelection){0};
        if(s->scratch)HeapFree(GetProcessHeap(),0,s->scratch);s->scratch=scratch;s->scratch_capacity=needed;
    }
    if(FAILED(IDWriteTextLayout_HitTestTextRange(s->layout,start,end-start,0,0,s->scratch,s->scratch_capacity,&used))||used>s->scratch_capacity)return (KuiSpanSelection){0};
    result.total=used;result.written=used<capacity?used:capacity;result.overflow=used>capacity;
    for(size_t i=0;i<result.written;i++){
        DWRITE_HIT_TEST_METRICS m=s->scratch[i];size_t a=span_byte_from_unit(s,m.textPosition,0),b=span_byte_from_unit(s,m.textPosition+m.length,1);
        if(a<left)a=left;if(b>right)b=right;if(b<a)b=a;
        out[i]=(KuiSpanRect){m.left,m.top,m.width,m.height,a,b};
    }
    return result;
}
// Build owner-thread geometry once per immutable layout. Actual hit samples are grapheme-mapped
// by the same span_hit used by pointer navigation. Never hand an IDWriteTextLayout to UIA threads.
static int span_access_build(SpanSlot *s){
    if(s->access_ready)return s->access_ready==1;
    size_t n=0;for(size_t i=0;i<=s->len;i++)if(span_boundary(s,i))n++;
    if(!n||n>SPAN_RECT_LIMIT)goto fail;
    s->access_carets=HeapAlloc(GetProcessHeap(),0,n*sizeof *s->access_carets);
    size_t capacity=n;s->access_cells=HeapAlloc(GetProcessHeap(),0,capacity*sizeof *s->access_cells);
    if(!s->access_carets||!s->access_cells)goto fail;
    size_t previous=0;
    for(size_t i=0;i<=s->len;i++)if(span_boundary(s,i)){
        KuiSpanCaret c=span_caret(s,i);if(!c.valid||!isfinite(c.x)||!isfinite(c.y)||!isfinite(c.height)||c.height<=0)goto fail;
        s->access_carets[s->access_caret_count++]=(KuiRichGeometryCaret){i,c.x,c.y,c.height};
        if(i==0)continue;
        DWRITE_HIT_TEST_METRICS m[16];UINT32 count=0,a=s->byte_units[previous],b=s->byte_units[i];
        if(FAILED(IDWriteTextLayout_HitTestTextRange(s->layout,a,b-a,0,0,m,16,&count))||count>16)goto fail;
        for(UINT32 j=0;j<count;j++){
            if(m[j].width<=0||m[j].height<=0)continue; // newline/zero-width cells have caret only
            if(!geometry(m[j].left,m[j].top,m[j].width,m[j].height)||s->access_cell_count>=SPAN_RECT_LIMIT)goto fail;
            if(s->access_cell_count>=capacity){size_t grown=capacity*2;if(grown>SPAN_RECT_LIMIT)grown=SPAN_RECT_LIMIT;void *next=HeapReAlloc(GetProcessHeap(),0,s->access_cells,grown*sizeof *s->access_cells);if(!next)goto fail;s->access_cells=next;capacity=grown;}
            float lo=m[j].left+fminf(.01f,m[j].width*.2f),hi=m[j].left+m[j].width-fminf(.01f,m[j].width*.2f),y=m[j].top+m[j].height/2;
            KuiSpanHit l=span_hit(s,lo,y),r=span_hit(s,hi,y);if(!l.valid||!r.valid)goto fail;
            float pivot=(lo+hi)*.5f;
            // Captured native transition; not a guessed plain-text midpoint. If an exotic cell
            // has >2 caret outcomes, reject geometry instead of publishing an inaccurate map.
            for(unsigned k=0;k<9&&l.offset!=r.offset&&hi-lo>.05f;k++){
                pivot=(lo+hi)*.5f;KuiSpanHit h=span_hit(s,pivot,y);if(!h.valid)goto fail;
                if(h.offset==l.offset)lo=pivot;else if(h.offset==r.offset)hi=pivot;else goto fail;
            }
            pivot=(lo+hi)*.5f;
            if(s->access_cell_count){KuiRichGeometryCell p=s->access_cells[s->access_cell_count-1];float overlap=fminf(p.x+p.w,m[j].left+m[j].width)-fmaxf(p.x,m[j].left);if(overlap>.05f&&fabsf(p.y-m[j].top)<.05f&&(p.left_hit!=l.offset||p.right_hit!=r.offset))goto fail;}
            s->access_cells[s->access_cell_count++]=(KuiRichGeometryCell){previous,i,l.offset,r.offset,m[j].left,m[j].top,m[j].width,m[j].height,pivot};
        }
        previous=i;
    }
    s->access_ready=1;return 1;
fail:
    if(s->access_carets){HeapFree(GetProcessHeap(),0,s->access_carets);s->access_carets=NULL;}
    if(s->access_cells){HeapFree(GetProcessHeap(),0,s->access_cells);s->access_cells=NULL;}
    s->access_caret_count=s->access_cell_count=0;s->access_ready=-1;return 0;
}
int32_t kui_span_layout_prepare_access(uint32_t id){if(!valid()||!no_active_draw())return 0;SpanSlot *s=span_find(id);return s?span_access_build(s):0;}
// Validate exact source/row identity against the live immutable handles; composite rows must be
// contiguous except one LF between them. Monotonic layout IDs plus source offsets and y identify
// the snapshot; provider additionally compares geometry counts, view and document revision.
int32_t kui_access_rich_view(uint32_t id,const uint8_t *text,size_t len,const KuiRichGeometryPart *parts,size_t count,float x,float y,float w,float h,float sx,float sy,int32_t actions){
    if(!native_input())return 0;access_rich_mark(current->accessible,id);
    if(!parts||!count||count>48||len>SPAN_TEXT_LIMIT||(!text&&len)||(actions!=0&&actions!=1))return 0;
    size_t nc=0,nr=0,last=0;float expected_y=0;uint64_t key=1469598103934665603ull;
    for(size_t i=0;i<count;i++){
        const KuiRichGeometryPart *p=&parts[i];SpanSlot *s=span_find(p->layout);
        if(!s||p->start!=last||p->end<p->start||p->end>len||p->end-p->start!=s->len||!isfinite(p->y)||!isfinite(p->x)||p->x<0||p->x>32768||fabsf(p->y-expected_y)>.02f||(s->len&&memcmp(s->raw,text+p->start,s->len))||s->access_ready!=1)return 0;
        nc+=s->access_caret_count;nr+=s->access_cell_count;if(nc>SPAN_RECT_LIMIT||nr>SPAN_RECT_LIMIT)return 0;
        key^=p->layout;key*=1099511628211ull;key^=p->start;key*=1099511628211ull;key^=p->end;key*=1099511628211ull;uint32_t xb;memcpy(&xb,&p->x,sizeof xb);key^=xb;key*=1099511628211ull;
        KuiSpanMetrics m=span_metrics(s);if(!m.valid||!isfinite(m.height)||m.height<=0)return 0;
        expected_y+=m.height;last=p->end;
        if(i+1<count){if(last>=len||text[last]!=10)return 0;last++;}
    }
    if(last!=len||!key)return 0;
    if(access_rich_reuse(current->accessible,id,text,len,nc,nr,key,x,y,w,h,sx,sy,actions))return 1;
    size_t max=nc*sizeof(KuiRichGeometryCaret)+nr*sizeof(KuiRichGeometryCell);
    uint8_t *block=HeapAlloc(GetProcessHeap(),0,max);if(!block)return 0;
    KuiRichGeometryCaret *carets=(KuiRichGeometryCaret*)block;KuiRichGeometryCell *cells=(KuiRichGeometryCell*)(block+nc*sizeof *carets);
    size_t ci=0,ri=0;
    for(size_t i=0;i<count;i++){
        const KuiRichGeometryPart *p=&parts[i];SpanSlot *s=span_find(p->layout);
        for(size_t j=0;j<s->access_caret_count;j++){
            KuiRichGeometryCaret c=s->access_carets[j];c.offset+=p->start;c.x+=p->x;c.y+=p->y;carets[ci++]=c;
        }
        for(size_t j=0;j<s->access_cell_count;j++){
            KuiRichGeometryCell c=s->access_cells[j];c.start+=p->start;c.end+=p->start;c.left_hit+=p->start;c.right_hit+=p->start;c.x+=p->x;c.pivot+=p->x;c.y+=p->y;cells[ri++]=c;
        }
    }
    int ok=access_rich_geometry(current->accessible,id,text,len,carets,nc,cells,nr,key,x,y,w,h,sx,sy,actions);HeapFree(GetProcessHeap(),0,block);return ok;
}
KuiTextAction kui_access_take_rich(uint32_t serial,uint32_t id,const uint8_t *text,size_t len,const KuiRichGeometryPart *parts,size_t count){
    if(!native_input()||!parts||!count||count>48||len>SPAN_TEXT_LIMIT||(!text&&len))return (KuiTextAction){0};
    size_t last=0;float expected_y=0;uint64_t key=1469598103934665603ull;
    for(size_t i=0;i<count;i++){
        const KuiRichGeometryPart *p=&parts[i];SpanSlot *s=span_find(p->layout);
        if(!s||p->start!=last||p->end<p->start||p->end>len||p->end-p->start!=s->len||!isfinite(p->y)||!isfinite(p->x)||p->x<0||p->x>32768||fabsf(p->y-expected_y)>.02f||(s->len&&memcmp(s->raw,text+p->start,s->len)))return (KuiTextAction){0};
        key^=p->layout;key*=1099511628211ull;key^=p->start;key*=1099511628211ull;key^=p->end;key*=1099511628211ull;uint32_t xb;memcpy(&xb,&p->x,sizeof xb);key^=xb;key*=1099511628211ull;
        KuiSpanMetrics m=span_metrics(s);if(!m.valid||!isfinite(m.height)||m.height<=0)return (KuiTextAction){0};expected_y+=m.height;last=p->end;if(i+1<count){if(last>=len||text[last]!=10)return (KuiTextAction){0};last++;}
    }
    if(last!=len||!key)return (KuiTextAction){0};return access_take_rich(current->accessible,serial,id,text,len,key);
}
// Palette brushes belong to one render target. Layouts never retain effects after drawing,
// so same CPU layout can render in multiple windows and survive target loss/trim.
static ID2D1SolidColorBrush *span_palette_brush(WindowState *w,ID2D1RenderTarget *rt,uint32_t rgb){
    for(unsigned i=0;i<SPAN_BRUSH_LIMIT;i++)if(w->span_brush[i]&&w->span_rgb[i]==rgb)return w->span_brush[i];
    ID2D1SolidColorBrush *made=NULL;D2D1_COLOR_F c=color(rgb);
    if(FAILED(ID2D1RenderTarget_CreateSolidColorBrush(rt,&c,NULL,&made)))return NULL;
    unsigned i=w->span_brush_next++%SPAN_BRUSH_LIMIT;if(w->span_brush[i])ID2D1SolidColorBrush_Release(w->span_brush[i]);
    w->span_brush[i]=made;w->span_rgb[i]=rgb;return made;
}
// Draw backgrounds as a separate pass, before the application's selection. Clip and translate
// with exactly the same origin as glyph draw/caret/selection; no target-bound effects are retained.
static int span_draw_background_to(SpanSlot *s,WindowState *w,ID2D1RenderTarget *rt,float x,float y,float width,float height,float scroll_x,float scroll_y){
    if(!s||!s->layout||!w||!rt||!geometry(x,y,width,height)||!isfinite(scroll_x)||!isfinite(scroll_y)||scroll_x<0||scroll_y<0||!isfinite(x-scroll_x)||!isfinite(y-scroll_y))return 0;
    D2D1_RECT_F clip=rect(x,y,width,height);float ox=x-scroll_x,oy=y-scroll_y;int ok=1;
    ID2D1RenderTarget_PushAxisAlignedClip(rt,&clip,D2D1_ANTIALIAS_MODE_ALIASED);
    for(size_t i=0;i<s->background_count;i++){
        SpanBackgroundRect b=s->backgrounds[i];D2D1_RECT_F r={b.rect.left+ox,b.rect.top+oy,b.rect.right+ox,b.rect.bottom+oy};
        if(r.right<=clip.left||r.left>=clip.right||r.bottom<=clip.top||r.top>=clip.bottom)continue;
        if(!isfinite(r.left)||!isfinite(r.top)||!isfinite(r.right)||!isfinite(r.bottom)){ok=0;break;}
        ID2D1SolidColorBrush *fill=span_palette_brush(w,rt,b.rgb);if(!fill){ok=0;break;}
        ID2D1RenderTarget_FillRectangle(rt,&r,(ID2D1Brush*)fill);
    }
    ID2D1RenderTarget_PopAxisAlignedClip(rt);return ok;
}
static int span_draw_to(SpanSlot *s,WindowState *w,ID2D1RenderTarget *rt,ID2D1Brush *base,float x,float y,float width,float height,float scroll_x,float scroll_y){
    if(!s||!s->layout||!w||!rt||!base||!geometry(x,y,width,height)||!isfinite(scroll_x)||!isfinite(scroll_y)||scroll_x<0||scroll_y<0||!isfinite(x-scroll_x)||!isfinite(y-scroll_y))return 0;
    int ok=1;
    for(size_t i=0;i<s->color_count;i++){
        ID2D1SolidColorBrush *ink=span_palette_brush(w,rt,s->colors[i].rgb);
        if(!ink||FAILED(IDWriteTextLayout_SetDrawingEffect(s->layout,(IUnknown*)ink,s->colors[i].range))){ok=0;break;}
    }
    if(ok){
        D2D1_RECT_F clip=rect(x,y,width,height);D2D1_POINT_2F origin={x-scroll_x,y-scroll_y};
        ID2D1RenderTarget_PushAxisAlignedClip(rt,&clip,D2D1_ANTIALIAS_MODE_ALIASED);
        ID2D1RenderTarget_DrawTextLayout(rt,origin,s->layout,base,D2D1_DRAW_TEXT_OPTIONS_NONE);
        ID2D1RenderTarget_PopAxisAlignedClip(rt);
    }
    int cleanup=1;for(size_t i=0;i<s->color_count;i++)if(FAILED(IDWriteTextLayout_SetDrawingEffect(s->layout,NULL,s->colors[i].range)))cleanup=0;
    // Do not retain any target-bound effects if native cleanup itself fails.
    if(!cleanup){span_slot_clear(s);return 0;}
    return ok;
}
uint32_t kui_span_layout_create(const uint8_t *text,size_t len,const uint8_t *boundary,size_t boundary_len,const KuiTextSpan *spans,size_t count,float size,float width){
    if(!valid()||!no_active_draw()||next_span_id==UINT32_MAX)return 0;
    for(unsigned i=0;i<SPAN_LAYOUT_LIMIT;i++)if(!span_layouts[i].layout){
        SpanSlot *s=&span_layouts[i];if(!span_build(s,text,len,boundary,boundary_len,spans,count,size,width))return 0;
        s->id=++next_span_id;return s->id;
    }
    return 0;
}
uint32_t kui_span_layout_create_decorated(const uint8_t *text,size_t len,const uint8_t *boundary,size_t boundary_len,const KuiTextSpan *spans,size_t count,const KuiTextBackground *backgrounds,size_t background_count,int32_t alignment,float size,float width){
    if(!valid()||!no_active_draw()||next_span_id==UINT32_MAX)return 0;
    for(unsigned i=0;i<SPAN_LAYOUT_LIMIT;i++)if(!span_layouts[i].layout){
        SpanSlot *s=&span_layouts[i];if(!span_build_decorated(s,text,len,boundary,boundary_len,spans,count,backgrounds,background_count,alignment,size,width))return 0;
        s->id=++next_span_id;return s->id;
    }
    return 0;
}
int32_t kui_span_layout_release(uint32_t id){if(!valid()||!no_active_draw())return 0;SpanSlot *s=span_find(id);if(!s)return 0;span_slot_clear(s);return 1;}
KuiSpanMetrics kui_span_layout_metrics(uint32_t id){return span_metrics(valid()?span_find(id):NULL);}
KuiSpanCaret kui_span_layout_caret(uint32_t id,size_t offset){return span_caret(valid()?span_find(id):NULL,offset);}
KuiSpanHit kui_span_layout_hit(uint32_t id,float x,float y){return span_hit(valid()?span_find(id):NULL,x,y);}
KuiSpanSelection kui_span_layout_selection(uint32_t id,size_t left,size_t right,KuiSpanRect *out,size_t capacity){return span_selection(valid()?span_find(id):NULL,left,right,out,capacity);}
int32_t kui_span_layout_draw(uint32_t id,float x,float y,float w,float h,float scroll_x,float scroll_y,uint32_t fg){
    if(!visible_drawing()||fg>0xffffff)return 0;
    SpanSlot *s=span_find(id);if(!s)return 0;
    tint(fg);return span_draw_to(s,current,(ID2D1RenderTarget*)target,(ID2D1Brush*)brush,x,y,w,h,scroll_x,scroll_y);
}
int32_t kui_span_layout_draw_background(uint32_t id,float x,float y,float w,float h,float scroll_x,float scroll_y){
    if(!visible_drawing())return 0;SpanSlot *s=span_find(id);if(!s)return 0;
    return span_draw_background_to(s,current,(ID2D1RenderTarget*)target,x,y,w,h,scroll_x,scroll_y);
}
#endif
