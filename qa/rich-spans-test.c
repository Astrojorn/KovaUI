// Offscreen DirectWrite/Direct2D fixture consumes the actual production span helpers.
// Software WIC is QA only; no HWND, user data, desktop capture or window is opened.
#include "../native/win32.c"
#include <stdio.h>
#define W 300u
#define H 200u
#define PX (W*H*4u)
#define CHECK(x) do{if(!(x)){fprintf(stderr,"rich spans QA line %d: %s\n",__LINE__,#x);goto done;}}while(0)
static uint8_t pixels[PX];
static void mask_scalars(const uint8_t *text,size_t len,uint8_t *mask){memset(mask,0,len+1);mask[0]=1;for(size_t i=0;i<len;){unsigned c=text[i];i+=c<0x80?1:c<0xe0?2:c<0xf0?3:4;mask[i]=1;}}
static int frame(IWICBitmap *bmp,ID2D1RenderTarget *rt,ID2D1Brush *base,SpanSlot *slot,WindowState *palette,float sx,float sy){
    D2D1_COLOR_F black={0,0,0,1};ID2D1RenderTarget_BeginDraw(rt);ID2D1RenderTarget_Clear(rt,&black);
    int ok=span_draw_to(slot,palette,rt,base,20,15,110,160,sx,sy);
    return ok&&SUCCEEDED(ID2D1RenderTarget_EndDraw(rt,NULL,NULL))&&SUCCEEDED(IWICBitmap_CopyPixels(bmp,NULL,W*4u,PX,pixels));
}
static int check_ink(int *red,int *green,int *blue,int *white){
    *red=*green=*blue=*white=0;
    for(unsigned y=0;y<H;y++)for(unsigned x=0;x<W;x++){
        size_t i=(y*W+x)*4u;int b=pixels[i],g=pixels[i+1],r=pixels[i+2];if(r<18&&g<18&&b<18)continue;
        if(x<20||x>=130||y<15||y>=175)return 0;
        if(r>60&&r>g*2&&r>b*2)(*red)++;
        else if(g>60&&g>r*2&&g>b*2)(*green)++;
        else if(b>60&&b>r*2&&b>g*2)(*blue)++;
        else if(r>80&&g>80&&b>80&&abs(r-g)<8&&abs(r-b)<8)(*white)++;
    }
    return 1;
}
static int no_effect(IDWriteTextLayout *layout,UINT32 unit){IUnknown *effect=NULL;HRESULT hr=IDWriteTextLayout_GetDrawingEffect(layout,unit,&effect,NULL);int good=SUCCEEDED(hr)&&!effect;if(effect)IUnknown_Release(effect);return good;}
int main(void){
    IWICImagingFactory *wic=NULL;IWICBitmap *bmp=NULL;ID2D1Factory *d2d=NULL;ID2D1RenderTarget *rt=NULL;ID2D1SolidColorBrush *base=NULL;
    SpanSlot slot={0},bad={0},many={0};WindowState palette={0};int result=1;
    if(FAILED(CoInitializeEx(NULL,COINIT_APARTMENTTHREADED)))return 2;
    CHECK(SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,&IID_IWICImagingFactory,(void**)&wic)));
    CHECK(SUCCEEDED(IWICImagingFactory_CreateBitmap(wic,W,H,&GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,&bmp)));
    CHECK(SUCCEEDED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,&IID_ID2D1Factory,NULL,(void**)&d2d)));
    CHECK(SUCCEEDED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,&IID_IDWriteFactory,(IUnknown**)&writer)));
    D2D1_RENDER_TARGET_PROPERTIES props={0};props.type=D2D1_RENDER_TARGET_TYPE_SOFTWARE;props.pixelFormat.format=DXGI_FORMAT_B8G8R8A8_UNORM;props.pixelFormat.alphaMode=D2D1_ALPHA_MODE_PREMULTIPLIED;props.dpiX=96;props.dpiY=96;
    CHECK(SUCCEEDED(ID2D1Factory_CreateWicBitmapRenderTarget(d2d,bmp,&props,&rt)));
    ID2D1RenderTarget_SetTextAntialiasMode(rt,D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    D2D1_COLOR_F fg={1,1,1,1};CHECK(SUCCEEDED(ID2D1RenderTarget_CreateSolidColorBrush(rt,&fg,NULL,&base)));
    const uint8_t text[]="A \xc3\xa9 e\xcc\x81 \xf0\x9f\x98\x80 code\nsecond line";
    size_t len=sizeof text-1;uint8_t mask[SPAN_TEXT_LIMIT+1];mask_scalars(text,len,mask);mask[6]=0; // e + combining mark
    const KuiTextSpan runs[]={
        {0,1,SPAN_BOLD|SPAN_FOREGROUND,0xff3030},
        {2,4,SPAN_ITALIC|SPAN_UNDERLINE|SPAN_FOREGROUND,0x30ff30},
        {5,8,SPAN_STRIKE,0},
        {9,13,SPAN_BOLD|SPAN_ITALIC,0},
        {14,18,SPAN_CODE|SPAN_FOREGROUND,0x3050ff}
    };
    IDWriteTextLayout *old=cached_label((const uint8_t*)"A",1,110,160,20,0,LABEL_PLAIN);CHECK(old&&label_stats.entries==1);
    CHECK(span_build(&slot,text,len,mask,len+1,runs,sizeof runs/sizeof runs[0],20,110));
    CHECK(slot.color_count==3&&slot.layout!=old&&label_stats.entries==1);
    CHECK(IDWriteTextLayout_GetWordWrapping(old)==DWRITE_WORD_WRAPPING_NO_WRAP&&IDWriteTextLayout_GetTextAlignment(old)==DWRITE_TEXT_ALIGNMENT_LEADING);
    DWRITE_FONT_WEIGHT weight;DWRITE_FONT_STYLE style;BOOL mark=FALSE;UINT32 family_len=0;WCHAR family[64];
    CHECK(SUCCEEDED(IDWriteTextLayout_GetFontWeight(slot.layout,slot.byte_units[0],&weight,NULL))&&weight==DWRITE_FONT_WEIGHT_BOLD);
    CHECK(SUCCEEDED(IDWriteTextLayout_GetFontStyle(slot.layout,slot.byte_units[2],&style,NULL))&&style==DWRITE_FONT_STYLE_ITALIC);
    CHECK(SUCCEEDED(IDWriteTextLayout_GetUnderline(slot.layout,slot.byte_units[2],&mark,NULL))&&mark);
    CHECK(SUCCEEDED(IDWriteTextLayout_GetStrikethrough(slot.layout,slot.byte_units[5],&mark,NULL))&&mark);
    CHECK(SUCCEEDED(IDWriteTextLayout_GetStrikethrough(slot.layout,slot.byte_units[6],&mark,NULL))&&mark);
    CHECK(SUCCEEDED(IDWriteTextLayout_GetFontFamilyNameLength(slot.layout,slot.byte_units[14],&family_len,NULL))&&family_len<64);
    CHECK(SUCCEEDED(IDWriteTextLayout_GetFontFamilyName(slot.layout,slot.byte_units[14],family,family_len+1,NULL))&&!wcscmp(family,L"Consolas"));
    KuiSpanMetrics measured=span_metrics(&slot);CHECK(measured.valid&&measured.lines>=3&&measured.height>30);
    CHECK(slot.byte_units[3]==UINT16_MAX&&slot.byte_units[10]==UINT16_MAX&&slot.unit_bytes[slot.byte_units[9]+1]==UINT16_MAX);
    CHECK(span_byte_from_unit(&slot,slot.byte_units[9]+1,0)==9&&span_byte_from_unit(&slot,slot.byte_units[9]+1,1)==13);
    CHECK(span_byte_from_unit(&slot,slot.byte_units[6],0)==5&&span_byte_from_unit(&slot,slot.byte_units[6],1)==8);
    KuiSpanCaret caret=span_caret(&slot,0);CHECK(caret.valid&&caret.height>0&&!span_caret(&slot,3).valid&&!span_caret(&slot,6).valid&&span_caret(&slot,len).valid);
    KuiSpanHit hit=span_hit(&slot,caret.x+0.1f,caret.y+caret.height/2);CHECK(hit.valid&&hit.offset==0);
    caret=span_caret(&slot,5);CHECK(caret.valid);hit=span_hit(&slot,caret.x+0.1f,caret.y+caret.height/2);CHECK(hit.valid&&hit.offset==5);
    KuiSpanSelection count=span_selection(&slot,2,len,NULL,0);CHECK(count.valid&&count.total>=2&&count.overflow&&count.written==0&&!slot.scratch);
    KuiSpanRect ranges[32];KuiSpanSelection one=span_selection(&slot,2,len,ranges,1);CHECK(one.valid&&one.overflow&&one.written==1&&one.total==count.total&&slot.scratch);
    DWRITE_HIT_TEST_METRICS *scratch=slot.scratch;KuiSpanSelection full=span_selection(&slot,2,len,ranges,32);
    CHECK(full.valid&&!full.overflow&&full.written==count.total&&slot.scratch==scratch);
    for(size_t i=0;i<full.written;i++)CHECK(ranges[i].start>=2&&ranges[i].end<=len&&ranges[i].h>0&&span_boundary(&slot,ranges[i].start)&&span_boundary(&slot,ranges[i].end));
    CHECK(span_selection(&slot,2,2,NULL,0).valid&&!span_selection(&slot,3,8,ranges,32).valid&&!span_selection(&slot,8,5,ranges,32).valid);
    int red,green,blue,white;IDWriteTextLayout *same=slot.layout;
    CHECK(frame(bmp,rt,(ID2D1Brush*)base,&slot,&palette,0,0));CHECK(check_ink(&red,&green,&blue,&white)&&red>5&&green>5&&blue>5&&white>5);
    printf("Styled pixels: red=%d green=%d blue=%d default=%d; lines=%u selection rects=%zu\n",red,green,blue,white,measured.lines,full.written);
    // Selected geometry and colored glyph pixels come from the same layout. Allow
    // two pixels for glyph ink overhang/antialiasing, not a different line position.
    KuiSpanRect red_rect[4];KuiSpanSelection red_selection=span_selection(&slot,0,1,red_rect,4);
    CHECK(red_selection.valid&&red_selection.written==1);
    for(unsigned y=0;y<H;y++)for(unsigned x=0;x<W;x++){
        size_t at=(y*W+x)*4u;int b=pixels[at],g=pixels[at+1],r=pixels[at+2];
        if(r>60&&r>g*2&&r>b*2)CHECK((float)x>=20+red_rect[0].x-2&&(float)x<20+red_rect[0].x+red_rect[0].w+2&&(float)y>=15+red_rect[0].y-2&&(float)y<15+red_rect[0].y+red_rect[0].h+2);
    }
    CHECK(no_effect(slot.layout,slot.byte_units[0])&&no_effect(slot.layout,slot.byte_units[2])&&no_effect(slot.layout,slot.byte_units[14]));
    ID2D1SolidColorBrush *first=palette.span_brush[0];CHECK(first&&palette.span_brush_next==3);
    CHECK(frame(bmp,rt,(ID2D1Brush*)base,&slot,&palette,0,5));CHECK(check_ink(&red,&green,&blue,&white)&&palette.span_brush[0]==first&&palette.span_brush_next==3&&slot.layout==same);
    release_span_brushes_for(&palette);CHECK(!palette.span_brush[0]&&frame(bmp,rt,(ID2D1Brush*)base,&slot,&palette,0,0)&&slot.layout==same);
    CHECK(label_stats.entries==1&&cached_label((const uint8_t*)"A",1,110,160,20,0,LABEL_PLAIN)==old);
    // More colors than the palette can hold: drawing effects retain temporary brush
    // references across eviction, but all effects are removed before returning.
    const uint8_t many_text[]="ABCDEFGHIJKL";uint8_t many_mask[13];mask_scalars(many_text,12,many_mask);KuiTextSpan many_runs[12];
    for(size_t i=0;i<12;i++)many_runs[i]=(KuiTextSpan){i,i+1,SPAN_FOREGROUND,(uint32_t)(0x101010+i*0x10101)};
    CHECK(span_build(&many,many_text,12,many_mask,13,many_runs,12,14,110));CHECK(frame(bmp,rt,(ID2D1Brush*)base,&many,&palette,0,0));
    for(UINT32 i=0;i<12;i++)CHECK(no_effect(many.layout,i));
    // Invalid byte spans, overlaps, invalid UTF-8, noncanonical boundary maps and flags.
    KuiTextSpan split={3,4,SPAN_BOLD,0},grapheme={6,8,SPAN_BOLD,0},overlap[2]={{0,4,SPAN_BOLD,0},{2,4,SPAN_ITALIC,0}},flags={0,1,64,0};
    CHECK(!span_build(&bad,text,len,mask,len+1,&split,1,20,110)&&!bad.layout&&!bad.byte_units);
    CHECK(!span_build(&bad,text,len,mask,len+1,&grapheme,1,20,110)&&!bad.layout);
    CHECK(!span_build(&bad,text,len,mask,len+1,overlap,2,20,110)&&!bad.layout);
    CHECK(!span_build(&bad,text,len,mask,len+1,&flags,1,20,110)&&!bad.layout);
    mask[3]=1;CHECK(!span_build(&bad,text,len,mask,len+1,runs,5,20,110)&&!bad.layout);mask[3]=0;
    const uint8_t invalid[]={0xff,0xfe},bad_mask[]={1,1,1};CHECK(!span_build(&bad,invalid,2,bad_mask,3,NULL,0,20,0)&&!bad.layout);
    // ZWJ sequence is a single grapheme even when DirectWrite exposes internal UTF-16 clusters.
    const uint8_t joined[]="\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x92\xbb\nX\n";
    uint8_t joined_mask[sizeof joined];mask_scalars(joined,sizeof joined-1,joined_mask);joined_mask[4]=joined_mask[7]=0;
    KuiTextSpan joined_run={0,11,SPAN_ITALIC|SPAN_UNDERLINE,0};
    CHECK(span_build(&bad,joined,sizeof joined-1,joined_mask,sizeof joined,&joined_run,1,16,90));
    CHECK(span_byte_from_unit(&bad,bad.byte_units[4],0)==0&&span_byte_from_unit(&bad,bad.byte_units[7],1)==11);
    CHECK(!span_caret(&bad,4).valid&&span_caret(&bad,11).valid&&span_caret(&bad,sizeof joined-1).valid);
    CHECK(span_selection(&bad,0,11,ranges,32).valid&&span_metrics(&bad).lines>=3);span_slot_clear(&bad);
    uint8_t empty_mask[]={1};CHECK(span_build(&bad,(const uint8_t*)"",0,empty_mask,1,NULL,0,16,100));CHECK(span_metrics(&bad).valid&&span_caret(&bad,0).valid);span_slot_clear(&bad);
    CHECK(span_build(&bad,text,len,mask,len+1,runs,5,20,0));
    CHECK(IDWriteTextLayout_GetWordWrapping(bad.layout)==DWRITE_WORD_WRAPPING_NO_WRAP&&span_metrics(&bad).lines==2);
    span_slot_clear(&bad);
    // Exercise the same slot cleanup invoked by native session teardown without an HWND.
    CHECK(span_build(&span_layouts[0],text,len,mask,len+1,runs,5,20,110));span_layouts[0].id=1;
    CHECK(span_layout_count()==1&&span_find(1)==&span_layouts[0]);release_span_layouts();
    CHECK(span_layout_count()==0&&!span_find(1));
    puts("Native rich spans: bold, italic, underline, strike, monospace, foreground, grapheme mapping, caret/hit/range geometry, wrapping, clip, palette reuse/eviction and legacy cache isolation passed");result=0;
done:
    span_slot_clear(&slot);span_slot_clear(&bad);span_slot_clear(&many);release_span_brushes_for(&palette);clear_label_layouts();release_fonts();
    if(base)ID2D1SolidColorBrush_Release(base);if(rt)ID2D1RenderTarget_Release(rt);if(writer){IDWriteFactory_Release(writer);writer=NULL;}if(d2d)ID2D1Factory_Release(d2d);if(bmp)IWICBitmap_Release(bmp);if(wic)IWICImagingFactory_Release(wic);CoUninitialize();return result;
}
