// Noninteractive native DirectWrite pixel regression for short static status rows.
// Calls the same vertical-centering renderer shared by production kui_label_centered.
#include "../native/win32.c"
#include <stdio.h>
#define W 360u
#define H 140u
#define N (W*H*4u)
#define CHECK(x) do{if(!(x)){fprintf(stderr,"compact label QA line %d: %s\n",__LINE__,#x);goto done;}}while(0)
static uint8_t pixels[N];
typedef struct Ink {int count,min_x,min_y,max_x,max_y;} Ink;
static Ink scan(void){
    Ink b={0,(int)W,(int)H,-1,-1};
    for(unsigned y=0;y<H;y++)for(unsigned x=0;x<W;x++){
        size_t i=(y*W+x)*4u;
        if(pixels[i]<=32&&pixels[i+1]<=32&&pixels[i+2]<=32)continue;
        b.count++;
        if((int)x<b.min_x)b.min_x=(int)x;if((int)x>b.max_x)b.max_x=(int)x;
        if((int)y<b.min_y)b.min_y=(int)y;if((int)y>b.max_y)b.max_y=(int)y;
    }
    return b;
}
static Ink paint(IWICBitmap *bmp,ID2D1RenderTarget *rt,ID2D1Brush *pen,IDWriteTextLayout *layout,float x,float y,float w,float h,int centered){
    D2D1_COLOR_F bg={0,0,0,1};
    ID2D1RenderTarget_BeginDraw(rt);ID2D1RenderTarget_Clear(rt,&bg);
    int ok=1;
    if(centered)ok=draw_centered_block(rt,pen,layout,x,y,w,h);
    else{D2D1_POINT_2F origin={x,y};ID2D1RenderTarget_DrawTextLayout(rt,origin,layout,pen,D2D1_DRAW_TEXT_OPTIONS_CLIP);}
    if(!ok||FAILED(ID2D1RenderTarget_EndDraw(rt,NULL,NULL))||FAILED(IWICBitmap_CopyPixels(bmp,NULL,W*4u,N,pixels)))return (Ink){0,0,0,0,0};
    return scan();
}
int main(void){
    IWICImagingFactory *wic=NULL;IWICBitmap *bmp=NULL;ID2D1Factory *d2d=NULL;ID2D1RenderTarget *rt=NULL;ID2D1SolidColorBrush *pen=NULL;
    int result=1;
    if(FAILED(CoInitializeEx(NULL,COINIT_APARTMENTTHREADED)))return 2;
    CHECK(SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,&IID_IWICImagingFactory,(void**)&wic)));
    CHECK(SUCCEEDED(IWICImagingFactory_CreateBitmap(wic,W,H,&GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,&bmp)));
    CHECK(SUCCEEDED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,&IID_ID2D1Factory,NULL,(void**)&d2d)));
    CHECK(SUCCEEDED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,&IID_IDWriteFactory,(IUnknown**)&writer)));
    D2D1_RENDER_TARGET_PROPERTIES props={0};props.type=D2D1_RENDER_TARGET_TYPE_SOFTWARE;props.pixelFormat.format=DXGI_FORMAT_B8G8R8A8_UNORM;props.pixelFormat.alphaMode=D2D1_ALPHA_MODE_PREMULTIPLIED;props.dpiX=96;props.dpiY=96;
    CHECK(SUCCEEDED(ID2D1Factory_CreateWicBitmapRenderTarget(d2d,bmp,&props,&rt)));
    ID2D1RenderTarget_SetTextAntialiasMode(rt,D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    D2D1_COLOR_F fg={1,1,1,1};CHECK(SUCCEEDED(ID2D1RenderTarget_CreateSolidColorBrush(rt,&fg,NULL,&pen)));
    const uint8_t status[]="\xc3\x8dndice parcial: a\xc3\xa7\xc3\xa3o, gyjp";
    for(int test_dpi=96;test_dpi<=144;test_dpi+=48){
        float scale=(float)test_dpi/96.0f;ID2D1RenderTarget_SetDpi(rt,(float)test_dpi,(float)test_dpi);
        // Logical row x=10,y=20,w=200,h=18. Old inset gives 194x12; compact 194x18.
        IDWriteTextLayout *old=cached_label(status,sizeof(status)-1,194,12,14,0,LABEL_PLAIN);
        IDWriteTextLayout *compact=cached_label(status,sizeof(status)-1,194,18,14,0,LABEL_PLAIN);
        IDWriteTextLayout *reference=cached_label(status,sizeof(status)-1,194,40,14,0,LABEL_PLAIN);
        CHECK(old&&compact&&reference&&old!=compact);
        DWRITE_TEXT_METRICS metrics;CHECK(SUCCEEDED(IDWriteTextLayout_GetMetrics(compact,&metrics)));
        printf("line metrics %.2f DIP, rows %u\n",metrics.height,metrics.lineCount);CHECK(metrics.lineCount==1&&metrics.height>12);
        Ink a=paint(bmp,rt,(ID2D1Brush*)pen,old,13,23,194,12,0);
        Ink b=paint(bmp,rt,(ID2D1Brush*)pen,compact,13,20,194,18,1);
        Ink c=paint(bmp,rt,(ID2D1Brush*)pen,reference,13,20,194,40,0);
        CHECK(a.count>0&&b.count>a.count&&c.count>0);
        CHECK(b.count>=c.count*95/100&&b.max_y-b.min_y>=c.max_y-c.min_y-1);
        CHECK(b.min_y>=(int)floorf(20*scale)&&b.max_y<(int)ceilf(38*scale));
        CHECK(b.min_x>=(int)floorf(13*scale)&&b.max_x<(int)ceilf(207*scale));
        printf("%d DPI, 18-DIP row @14-DIP font: line %.2f DIP, old %d, compact %d, reference %d ink pixels\n",test_dpi,metrics.height,a.count,b.count,c.count);
        // A physical 14-point font is 18.667 DIP, so 18 DIP cannot promise the full line.
        IDWriteTextLayout *pt=cached_label(status,sizeof(status)-1,194,18,14.0f*96.0f/72.0f,0,LABEL_PLAIN);
        CHECK(pt&&SUCCEEDED(IDWriteTextLayout_GetMetrics(pt,&metrics))&&metrics.height>18);
        Ink overflow=paint(bmp,rt,(ID2D1Brush*)pen,pt,13,20,194,18,1);
        CHECK(overflow.count>0&&overflow.min_y>=(int)floorf(20*scale)&&overflow.max_y<(int)ceilf(38*scale));
        printf("%d DPI, 14-pt font: line %.2f DIP > 18, clipped to bounds by design\n",test_dpi,metrics.height);
    }
    puts("Compact static labels retain at least 95% of 14-DIP single-line ink and clip overflow at 96/144 DPI.");result=0;
done:
    clear_label_layouts();release_fonts();
    if(pen)ID2D1SolidColorBrush_Release(pen);if(rt)ID2D1RenderTarget_Release(rt);
    if(writer){IDWriteFactory_Release(writer);writer=NULL;}
    if(d2d)ID2D1Factory_Release(d2d);if(bmp)IWICBitmap_Release(bmp);if(wic)IWICImagingFactory_Release(wic);
    CoUninitialize();return result;
}
