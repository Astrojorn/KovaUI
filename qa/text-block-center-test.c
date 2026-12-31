// Native production DirectWrite/layout code, rendered into a synthetic WIC bitmap for
// non-destructive pixel QA. No screen reads, no user data, no software production fallback.
#include "../native/win32.c"
#include <stdio.h>
#define W 240u
#define H 160u
#define N (W*H*4u)
#define CHECK(x) do{if(!(x)){fprintf(stderr,"centered block QA line %d: %s\n",__LINE__,#x);goto done;}}while(0)
static uint8_t px[N];
static int ink(unsigned x,unsigned y){size_t i=(y*W+x)*4u;return px[i]>32||px[i+1]>32||px[i+2]>32;}
typedef struct InkBox {int min_x,min_y,max_x,max_y,count;} InkBox;
static InkBox box(void){return (InkBox){(int)W,(int)H,-1,-1,0};}
static void add_ink(InkBox *b,int x,int y){if(x<b->min_x)b->min_x=x;if(x>b->max_x)b->max_x=x;if(y<b->min_y)b->min_y=y;if(y>b->max_y)b->max_y=y;b->count++;}
static InkBox scan(void){InkBox b=box();for(unsigned y=0;y<H;y++)for(unsigned x=0;x<W;x++)if(ink(x,y))add_ink(&b,(int)x,(int)y);return b;}
static int draw(IWICBitmap *bmp,ID2D1RenderTarget *rt,ID2D1Brush *pen,IDWriteTextLayout *layout,float x,float y,float w,float h){
    D2D1_COLOR_F bg={0,0,0,1};ID2D1RenderTarget_BeginDraw(rt);ID2D1RenderTarget_Clear(rt,&bg);
    int ok=draw_centered_block(rt,pen,layout,x,y,w,h);
    if(FAILED(ID2D1RenderTarget_EndDraw(rt,NULL,NULL)))return 0;
    return ok&&SUCCEEDED(IWICBitmap_CopyPixels(bmp,NULL,W*4u,N,px));
}
static int inside(InkBox b,int x,int y,int w,int h){return b.count>0&&b.min_x>=x&&b.max_x<x+w&&b.min_y>=y&&b.max_y<y+h;}
int main(void){
    IWICImagingFactory *wic=NULL;IWICBitmap *bmp=NULL;ID2D1Factory *d2d=NULL;ID2D1RenderTarget *rt=NULL;ID2D1SolidColorBrush *pen=NULL;
    IDWriteTextLayout *temporary=NULL;int result=1;
    if(FAILED(CoInitializeEx(NULL,COINIT_APARTMENTTHREADED)))return 2;
    CHECK(SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,&IID_IWICImagingFactory,(void**)&wic)));
    CHECK(SUCCEEDED(IWICImagingFactory_CreateBitmap(wic,W,H,&GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,&bmp)));
    CHECK(SUCCEEDED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,&IID_ID2D1Factory,NULL,(void**)&d2d)));
    CHECK(SUCCEEDED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,&IID_IDWriteFactory,(IUnknown**)&writer)));
    D2D1_RENDER_TARGET_PROPERTIES props={0};props.type=D2D1_RENDER_TARGET_TYPE_SOFTWARE;props.pixelFormat.format=DXGI_FORMAT_B8G8R8A8_UNORM;props.pixelFormat.alphaMode=D2D1_ALPHA_MODE_PREMULTIPLIED;props.dpiX=96;props.dpiY=96;
    CHECK(SUCCEEDED(ID2D1Factory_CreateWicBitmapRenderTarget(d2d,bmp,&props,&rt)));
    ID2D1RenderTarget_SetTextAntialiasMode(rt,D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    D2D1_COLOR_F fg={1,1,1,1};CHECK(SUCCEEDED(ID2D1RenderTarget_CreateSolidColorBrush(rt,&fg,NULL,&pen)));
    const uint8_t two[]="MMMM\nMM";
    IDWriteTextLayout *plain=cached_label(two,sizeof(two)-1,160,110,22,0,LABEL_PLAIN);
    IDWriteTextLayout *center=cached_label(two,sizeof(two)-1,160,110,22,0,LABEL_BLOCK_CENTERED);
    CHECK(plain&&center&&plain!=center);
    CHECK(cached_label(two,sizeof(two)-1,160,110,22,0,LABEL_BLOCK_CENTERED)==center&&label_stats.hits==1&&label_stats.misses==2&&label_stats.entries==2);
    CHECK(IDWriteTextLayout_GetTextAlignment(plain)==DWRITE_TEXT_ALIGNMENT_LEADING&&IDWriteTextLayout_GetWordWrapping(plain)==DWRITE_WORD_WRAPPING_NO_WRAP);
    CHECK(IDWriteTextLayout_GetTextAlignment(center)==DWRITE_TEXT_ALIGNMENT_CENTER&&IDWriteTextLayout_GetWordWrapping(center)==DWRITE_WORD_WRAPPING_WRAP);
    DWRITE_TEXT_METRICS m;CHECK(SUCCEEDED(IDWriteTextLayout_GetMetrics(center,&m))&&m.lineCount==2&&m.height<110);
    // Different line widths must each have their own horizontal center. Two visible
    // rows separated by a gap in the synthetic pixels demonstrate real newline handling.
    CHECK(draw(bmp,rt,(ID2D1Brush*)pen,center,30,20,160,110));
    InkBox all=scan();CHECK(inside(all,30,20,160,110));CHECK(abs(all.min_y+all.max_y+1-(2*20+110))<=8);
    InkBox rows[2]={box(),box()};int row=-1,previous=0;
    for(unsigned y=0;y<H;y++){int occupied=0;for(unsigned x=0;x<W;x++)if(ink(x,y)){occupied=1;break;}
        if(occupied&&!previous)row++;
        if(occupied){CHECK(row<2);for(unsigned x=0;x<W;x++)if(ink(x,y))add_ink(&rows[row],(int)x,(int)y);}
        previous=occupied;
    }
    CHECK(row==1&&rows[0].count>0&&rows[1].count>0&&rows[0].max_x-rows[0].min_x>rows[1].max_x-rows[1].min_x);
    for(int i=0;i<2;i++)CHECK(abs(rows[i].min_x+rows[i].max_x+1-(2*30+160))<=4);
    printf("Centered two lines: x centers %.1f and %.1f, y center %.1f\n",(rows[0].min_x+rows[0].max_x+1)*.5,(rows[1].min_x+rows[1].max_x+1)*.5,(all.min_y+all.max_y+1)*.5);
    // Actual UTF-8 accents, combining marks, CJK and surrogate-pair emoji. No source
    // encoding assumptions. Spaces allow soft wrapping; long words also use DirectWrite.
    const uint8_t utf8[]="a\xc3\xa7\xc3\xa3o e\xcc\x81 \xe4\xb8\xad\xe6\x96\x87 \xf0\x9f\x98\x80 longwordlongwordlongword";
    IDWriteTextLayout *wrap=cached_label(utf8,sizeof(utf8)-1,74,130,16,1,LABEL_BLOCK_CENTERED);
    CHECK(wrap&&SUCCEEDED(IDWriteTextLayout_GetMetrics(wrap,&m))&&m.lineCount>=3);
    CHECK(draw(bmp,rt,(ID2D1Brush*)pen,wrap,42,10,74,130));CHECK(inside(scan(),42,10,74,130));
    unsigned wrapped=m.lineCount;
    IDWriteTextLayout *overflow=cached_label(utf8,sizeof(utf8)-1,74,16,16,1,LABEL_BLOCK_CENTERED);
    CHECK(overflow&&SUCCEEDED(IDWriteTextLayout_GetMetrics(overflow,&m))&&m.height>16);
    CHECK(draw(bmp,rt,(ID2D1Brush*)pen,overflow,42,10,74,16));all=scan();CHECK(inside(all,42,10,74,16)&&all.count>20&&all.min_y<20);
    printf("Unicode soft wrap: %u rows; clipped overflow %d pixels\n",wrapped,all.count);
    // Uncached long text remains bounded and valid; malformed UTF-8 is rejected.
    uint8_t long_text[301];memset(long_text,'x',sizeof long_text);CHECK(!cached_label(long_text,sizeof long_text,90,100,16,0,LABEL_BLOCK_CENTERED)&&label_stats.bypasses==1);
    temporary=create_label_layout(long_text,sizeof long_text,90,100,16,0,LABEL_BLOCK_CENTERED);CHECK(temporary&&SUCCEEDED(IDWriteTextLayout_GetMetrics(temporary,&m))&&m.lineCount>1);
    const uint8_t invalid[]={0xff,0xfe};CHECK(!create_label_layout(invalid,sizeof invalid,90,100,16,0,LABEL_BLOCK_CENTERED));
    puts("Literal Unicode, explicit newline, native soft wrap, both axes, clipping, cache isolation, and invalid UTF-8 passed");result=0;
done:
    if(temporary)IDWriteTextLayout_Release(temporary);clear_label_layouts();release_fonts();
    if(pen)ID2D1SolidColorBrush_Release(pen);if(rt)ID2D1RenderTarget_Release(rt);if(writer){IDWriteFactory_Release(writer);writer=NULL;}if(d2d)ID2D1Factory_Release(d2d);if(bmp)IWICBitmap_Release(bmp);if(wic)IWICImagingFactory_Release(wic);CoUninitialize();return result;
}
