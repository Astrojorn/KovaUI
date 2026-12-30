// Supplemental pixel equivalence test in a synthetic off-screen WIC bitmap.
// Deliberately software QA only: production always requests hardware rendering.
#define COBJMACROS
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <initguid.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#define WIDTH 192u
#define HEIGHT 96u
#define BYTES (WIDTH*HEIGHT*4u)

typedef struct TestCase {
    const WCHAR *text;
    float x,y,w,h,size;
    int bold;
} TestCase;
static const TestCase cases[]={
    {L"Static label", 8,10,150,30,18,0},
    {L"Static label", 45,48,64,19,18,0},
    {L"Wide text clipped on both axes", 10,10,36,8,20,0},
    {L"Unicode: \x00e9 \x03a9 \x4e2d\x6587", 12.25f,9.5f,150.75f,28.3f,14.5f,1},
    {L"Combining e\x0301 and surrogate \xd83d\xde00", 3.1875f,44.5f,177.4f,21.5f,13.75f,0},
    {L"Line one\nLine two", 12,4,100,25,15,0},
    {L"RTL \x05e9\x05dc\x05d5\x05dd", 4.25f,14.2f,82.6f,30.1f,16,0},
    {L"Trailing spaces   ", 56,12,95,35,19,1},
    {L"Fractional position", 24.123f,13.876f,89.321f,23.125f,13.5f,0},
    {L"Near edge", 165.75f,77.125f,98.5f,27.3f,16,1}
};

int main(void){
    IWICImagingFactory *wic=NULL;IWICBitmap *bitmap=NULL;
    ID2D1Factory *d2d=NULL;IDWriteFactory *dw=NULL;
    ID2D1RenderTarget *rt=NULL;ID2D1SolidColorBrush *brush=NULL;
    IDWriteTextFormat *fmt=NULL;IDWriteTextLayout *layout=NULL;
    int result=2;HRESULT hr;
    uint8_t a[BYTES],b[BYTES];
    hr=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);if(FAILED(hr))return 1;
    if(FAILED(CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,&IID_IWICImagingFactory,(void**)&wic)))goto done;
    if(FAILED(IWICImagingFactory_CreateBitmap(wic,WIDTH,HEIGHT,&GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,&bitmap)))goto done;
    if(FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,&IID_ID2D1Factory,NULL,(void**)&d2d)))goto done;
    if(FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,&IID_IDWriteFactory,(IUnknown**)&dw)))goto done;
    D2D1_RENDER_TARGET_PROPERTIES p={0};
    p.type=D2D1_RENDER_TARGET_TYPE_SOFTWARE;p.pixelFormat.format=DXGI_FORMAT_B8G8R8A8_UNORM;
    p.pixelFormat.alphaMode=D2D1_ALPHA_MODE_PREMULTIPLIED;p.dpiX=96;p.dpiY=96;
    if(FAILED(ID2D1Factory_CreateWicBitmapRenderTarget(d2d,bitmap,&p,&rt)))goto done;
    D2D1_COLOR_F fg={.r=.1f,.g=.4f,.b=.7f,.a=1},bg={.r=.9f,.g=.9f,.b=.9f,.a=1};
    if(FAILED(ID2D1RenderTarget_CreateSolidColorBrush(rt,&fg,NULL,&brush)))goto done;
    for(unsigned i=0;i<sizeof cases/sizeof cases[0];i++){
        const TestCase *t=&cases[i];
        UINT32 n=(UINT32)wcslen(t->text);
        if(FAILED(IDWriteFactory_CreateTextFormat(dw,L"Segoe UI",NULL,t->bold?DWRITE_FONT_WEIGHT_SEMI_BOLD:DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,t->size,L"en-US",&fmt)))goto done;
        if(FAILED(IDWriteTextFormat_SetWordWrapping(fmt,DWRITE_WORD_WRAPPING_NO_WRAP)))goto done;
        D2D1_RECT_F r={t->x,t->y,t->x+t->w,t->y+t->h};
        D2D1_POINT_2F pt={t->x,t->y};
        if(FAILED(IDWriteFactory_CreateTextLayout(dw,t->text,n,fmt,t->w,t->h,&layout)))goto done;
        ID2D1RenderTarget_BeginDraw(rt);ID2D1RenderTarget_Clear(rt,&bg);
        ID2D1RenderTarget_DrawText(rt,t->text,n,fmt,&r,(ID2D1Brush*)brush,D2D1_DRAW_TEXT_OPTIONS_CLIP,DWRITE_MEASURING_MODE_NATURAL);
        if(FAILED(ID2D1RenderTarget_EndDraw(rt,NULL,NULL)))goto done;
        if(FAILED(IWICBitmap_CopyPixels(bitmap,NULL,WIDTH*4,BYTES,a)))goto done;
        ID2D1RenderTarget_BeginDraw(rt);ID2D1RenderTarget_Clear(rt,&bg);
        ID2D1RenderTarget_DrawTextLayout(rt,pt,layout,(ID2D1Brush*)brush,D2D1_DRAW_TEXT_OPTIONS_CLIP);
        if(FAILED(ID2D1RenderTarget_EndDraw(rt,NULL,NULL)))goto done;
        if(FAILED(IWICBitmap_CopyPixels(bitmap,NULL,WIDTH*4,BYTES,b)))goto done;
        size_t difference=0;for(size_t k=0;k<BYTES;k++)if(a[k]!=b[k])difference++;
        printf("case %u: %zu differing bytes\n",i+1,difference);
        if(difference){result=3;goto done;}
        IDWriteTextLayout_Release(layout);layout=NULL;IDWriteTextFormat_Release(fmt);fmt=NULL;
    }
    result=0;
done:
    if(layout)IDWriteTextLayout_Release(layout);
    if(fmt)IDWriteTextFormat_Release(fmt);
    if(brush)ID2D1SolidColorBrush_Release(brush);
    if(rt)ID2D1RenderTarget_Release(rt);
    if(dw)IDWriteFactory_Release(dw);
    if(d2d)ID2D1Factory_Release(d2d);
    if(bitmap)IWICBitmap_Release(bitmap);
    if(wic)IWICImagingFactory_Release(wic);
    CoUninitialize();return result;
}
