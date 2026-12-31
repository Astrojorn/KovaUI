// Offscreen actual DWrite/D2D renderer; no HWND, user data or visible UI.
#include "../native/win32.c"
#include <stdio.h>
#define W 200u
#define H 180u
#define PX (W*H*4u)
#define CHECK(x) do{if(!(x)){fprintf(stderr,"span decoration QA line %d: %s\n",__LINE__,#x);goto done;}}while(0)
static uint8_t pixels[PX];
static int rgb(unsigned x,unsigned y,uint32_t color){size_t i=(y*W+x)*4u;return x<W&&y<H&&pixels[i+2]==(color>>16)&&pixels[i+1]==((color>>8)&255)&&pixels[i]==(color&255);}
static int copy_pixels(IWICBitmap *bmp){return SUCCEEDED(IWICBitmap_CopyPixels(bmp,NULL,W*4u,PX,pixels));}
int main(void){
    IWICImagingFactory *wic=NULL;IWICBitmap *bmp=NULL;ID2D1Factory *d2d=NULL;ID2D1RenderTarget *rt=NULL;ID2D1SolidColorBrush *base=NULL;
    SpanSlot left={0},center={0},right={0},bad={0};WindowState palette={0};int result=1;
    if(FAILED(CoInitializeEx(NULL,COINIT_APARTMENTTHREADED)))return 2;
    CHECK(SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,&IID_IWICImagingFactory,(void**)&wic)));
    CHECK(SUCCEEDED(IWICImagingFactory_CreateBitmap(wic,W,H,&GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,&bmp)));
    CHECK(SUCCEEDED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,&IID_ID2D1Factory,NULL,(void**)&d2d)));
    CHECK(SUCCEEDED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,&IID_IDWriteFactory,(IUnknown**)&writer)));
    D2D1_RENDER_TARGET_PROPERTIES props={0};props.type=D2D1_RENDER_TARGET_TYPE_SOFTWARE;props.pixelFormat.format=DXGI_FORMAT_B8G8R8A8_UNORM;props.pixelFormat.alphaMode=D2D1_ALPHA_MODE_PREMULTIPLIED;props.dpiX=props.dpiY=96;
    CHECK(SUCCEEDED(ID2D1Factory_CreateWicBitmapRenderTarget(d2d,bmp,&props,&rt)));
    ID2D1RenderTarget_SetTextAntialiasMode(rt,D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    D2D1_COLOR_F white={1,1,1,1},black={0,0,0,1};CHECK(SUCCEEDED(ID2D1RenderTarget_CreateSolidColorBrush(rt,&white,NULL,&base)));
    const uint8_t text[]="AB CD EF GH\nI";size_t len=sizeof text-1;uint8_t mask[sizeof text];memset(mask,1,sizeof mask);
    KuiTextSpan text_runs[]={{0,2,SPAN_BOLD|SPAN_FOREGROUND,0xffffff}};
    KuiTextBackground bg[]={{0,2,0x992211},{3,11,0x113388}};
    CHECK(span_build(&left,text,len,mask,len+1,text_runs,1,16,55));
    CHECK(span_build_decorated(&center,text,len,mask,len+1,text_runs,1,bg,2,1,16,55));
    CHECK(span_build_decorated(&right,text,len,mask,len+1,text_runs,1,bg,2,2,16,55));
    CHECK(IDWriteTextLayout_GetTextAlignment(center.layout)==DWRITE_TEXT_ALIGNMENT_CENTER&&IDWriteTextLayout_GetTextAlignment(right.layout)==DWRITE_TEXT_ALIGNMENT_TRAILING);
    KuiSpanMetrics lm=span_metrics(&left),cm=span_metrics(&center),rm=span_metrics(&right);CHECK(lm.valid&&cm.valid&&rm.valid&&lm.lines>=3&&cm.lines==lm.lines&&rm.lines==lm.lines);
    KuiSpanCaret a=span_caret(&left,0),b=span_caret(&center,0),c=span_caret(&right,0);CHECK(a.valid&&b.valid&&c.valid&&b.x>a.x&&c.x>b.x&&fabsf(c.x-a.x-2*(b.x-a.x))<0.02f);
    KuiSpanHit hit=span_hit(&center,b.x+0.1f,b.y+b.height/2);CHECK(hit.valid&&hit.offset==0);
    KuiSpanRect first[4];KuiSpanSelection selected=span_selection(&center,0,2,first,4);CHECK(selected.valid&&selected.written==1&&center.background_count>=3);
    SpanBackgroundRect box=center.backgrounds[0];CHECK(fabsf(first[0].x-box.rect.left)<0.02f&&fabsf(first[0].y-box.rect.top)<0.02f&&fabsf(first[0].w-(box.rect.right-box.rect.left))<0.02f&&box.rgb==bg[0].rgb);
    unsigned px=(unsigned)(20+(box.rect.left+box.rect.right)/2),py=(unsigned)(15+(box.rect.top+box.rect.bottom)/2);
    ID2D1RenderTarget_BeginDraw(rt);ID2D1RenderTarget_Clear(rt,&black);
    CHECK(span_draw_background_to(&center,&palette,rt,20,15,55,105,0,0));CHECK(SUCCEEDED(ID2D1RenderTarget_EndDraw(rt,NULL,NULL))&&copy_pixels(bmp)&&rgb(px,py,bg[0].rgb));
    unsigned red=0,blue=0;for(unsigned y=0;y<H;y++)for(unsigned x=0;x<W;x++){
        if(rgb(x,y,bg[0].rgb))red++;if(rgb(x,y,bg[1].rgb))blue++;
        if(x<20||x>=75||y<15||y>=120)CHECK(rgb(x,y,0));
    }CHECK(red>20&&blue>20);
    // Background / selection / glyph ordering: selection covers red background first, then actual
    // glyph ink is drawn with the same alignment; native background pass cannot cover the selection.
    ID2D1RenderTarget_BeginDraw(rt);ID2D1RenderTarget_Clear(rt,&black);CHECK(span_draw_background_to(&center,&palette,rt,20,15,55,105,0,0));
    D2D1_COLOR_F green={0,1,0,1};ID2D1SolidColorBrush_SetColor(base,&green);D2D1_RECT_F sel={20+first[0].x,15+first[0].y,20+first[0].x+first[0].w,15+first[0].y+first[0].h};ID2D1RenderTarget_FillRectangle(rt,&sel,(ID2D1Brush*)base);ID2D1SolidColorBrush_SetColor(base,&white);
    CHECK(span_draw_to(&center,&palette,rt,(ID2D1Brush*)base,20,15,55,105,0,0)&&SUCCEEDED(ID2D1RenderTarget_EndDraw(rt,NULL,NULL))&&copy_pixels(bmp));
    unsigned green_count=0,white_count=0;for(unsigned y=0;y<H;y++)for(unsigned x=0;x<W;x++){if(rgb(x,y,0x00ff00))green_count++;if(rgb(x,y,0xffffff))white_count++;}CHECK(green_count>10&&white_count>10);
    // Scroll and clip; CPU background geometry survives target-palette release and reuses native layout.
    SpanBackgroundRect *same=center.backgrounds;IDWriteTextLayout *layout=center.layout;release_span_brushes_for(&palette);
    ID2D1RenderTarget_BeginDraw(rt);ID2D1RenderTarget_Clear(rt,&black);CHECK(span_draw_background_to(&center,&palette,rt,20,15,30,28,3,8));CHECK(SUCCEEDED(ID2D1RenderTarget_EndDraw(rt,NULL,NULL))&&copy_pixels(bmp));
    unsigned clipped=0;for(unsigned y=0;y<H;y++)for(unsigned x=0;x<W;x++){if(x<20||x>=50||y<15||y>=43)CHECK(rgb(x,y,0));else if(!rgb(x,y,0))clipped++;}CHECK(clipped>5&&center.backgrounds==same&&center.layout==layout);
    KuiTextBackground overlap[]={{0,2,0},{1,3,0}},invalid={0,1,0x1000000};
    CHECK(!span_build_decorated(&bad,text,len,mask,len+1,NULL,0,overlap,2,0,16,55)&&!bad.layout&&!bad.backgrounds);
    CHECK(!span_build_decorated(&bad,text,len,mask,len+1,NULL,0,&invalid,1,0,16,55)&&!bad.layout&&!bad.backgrounds);
    CHECK(!span_build_decorated(&bad,text,len,mask,len+1,NULL,0,NULL,0,1,16,0)&&!bad.layout);
    const uint8_t utf8[]={0xc3,0xa9,0};uint8_t unicode_mask[]={1,0,1};KuiTextBackground split={0,1,0};
    CHECK(!span_build_decorated(&bad,utf8,2,unicode_mask,3,NULL,0,&split,1,0,16,55)&&!bad.layout);
    CHECK(span_build_decorated(&bad,(const uint8_t*)"",0,(const uint8_t*)"\x01",1,NULL,0,NULL,0,1,16,55)&&span_caret(&bad,0).valid);span_slot_clear(&bad);
    printf("Span decoration: backgrounds red=%u blue=%u, selection=%u glyphs=%u, clipped=%u, lines=%u; x %.2f/%.2f/%.2f\n",red,blue,green_count,white_count,clipped,cm.lines,a.x,b.x,c.x);result=0;
done:
    span_slot_clear(&left);span_slot_clear(&center);span_slot_clear(&right);span_slot_clear(&bad);release_span_brushes_for(&palette);release_fonts();
    if(base)ID2D1SolidColorBrush_Release(base);if(rt)ID2D1RenderTarget_Release(rt);if(writer){IDWriteFactory_Release(writer);writer=NULL;}if(d2d)ID2D1Factory_Release(d2d);if(bmp)IWICBitmap_Release(bmp);if(wic)IWICImagingFactory_Release(wic);CoUninitialize();return result;
}
