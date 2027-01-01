/* Headless WIC pixel verification; no HWND and no authorized clipboard calls. */
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <objidl.h>
#include <ole2.h>
#include <initguid.h>
#include <wincodec.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../c.h"

static int verify(const KuiRasterPng *png,UINT w,UINT h,const uint8_t *expected){
    IWICImagingFactory *factory=NULL;
    IWICStream *stream=NULL;
    IWICBitmapDecoder *decoder=NULL;
    IWICBitmapFrameDecode *frame=NULL;
    IWICFormatConverter *converter=NULL;
    uint8_t pixels[64]={0};
    UINT width=0,height=0;
    int ok=0;
    if(!png->data||png->status!=1||png->width!=w||png->height!=h||w*h*4>sizeof(pixels))return 0;
    if(FAILED(CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,
        &IID_IWICImagingFactory,(void**)&factory)))goto done;
    if(FAILED(IWICImagingFactory_CreateStream(factory,&stream)))goto done;
    if(FAILED(IWICStream_InitializeFromMemory(stream,png->data,(DWORD)png->len)))goto done;
    if(FAILED(IWICImagingFactory_CreateDecoderFromStream(factory,(IStream*)stream,NULL,WICDecodeMetadataCacheOnDemand,&decoder)))goto done;
    if(FAILED(IWICBitmapDecoder_GetFrame(decoder,0,&frame)))goto done;
    if(FAILED(IWICBitmapFrameDecode_GetSize(frame,&width,&height))||width!=w||height!=h)goto done;
    if(FAILED(IWICImagingFactory_CreateFormatConverter(factory,&converter)))goto done;
    if(FAILED(IWICFormatConverter_Initialize(converter,(IWICBitmapSource*)frame,&GUID_WICPixelFormat32bppRGBA,
        WICBitmapDitherTypeNone,NULL,0,WICBitmapPaletteTypeCustom)))goto done;
    if(FAILED(IWICFormatConverter_CopyPixels(converter,NULL,w*4,w*h*4,pixels)))goto done;
    ok=memcmp(pixels,expected,w*h*4)==0;
done:
    if(converter)IWICFormatConverter_Release(converter);
    if(frame)IWICBitmapFrameDecode_Release(frame);
    if(decoder)IWICBitmapDecoder_Release(decoder);
    if(stream)IWICStream_Release(stream);
    if(factory)IWICImagingFactory_Release(factory);
    return ok;
}
static void le32(uint8_t *dst,uint32_t value){
    dst[0]=(uint8_t)value;dst[1]=(uint8_t)(value>>8);dst[2]=(uint8_t)(value>>16);dst[3]=(uint8_t)(value>>24);
}
static KuiRasterInfo bmp_info(uint32_t width,uint32_t height){
    size_t row=((size_t)width*3u+3u)&~(size_t)3u;
    size_t len=54u+row*height;
    uint8_t *bmp=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,len);
    KuiRasterInfo result={0};
    if(!bmp)return result;
    bmp[0]='B';bmp[1]='M';le32(bmp+2,(uint32_t)len);le32(bmp+10,54);le32(bmp+14,40);
    le32(bmp+18,width);le32(bmp+22,height);bmp[26]=1;bmp[28]=24;le32(bmp+34,(uint32_t)(row*height));
    result=kui_raster_image_info(bmp,len);
    HeapFree(GetProcessHeap(),0,bmp);
    return result;
}
int main(void){
    HRESULT co=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
    if(FAILED(co))return 1;
    const uint8_t rgba[]={255,0,0,255,5,220,30,128,0,0,255,255,20,40,80,64};
    const uint8_t crop[]={5,220,30,128,20,40,80,64};
    KuiRasterPng full=kui_raster_png_rgba(rgba,sizeof(rgba),2,2,0,0,0,0);
    KuiRasterPng clipped=kui_raster_png_crop(full.data,full.len,1,0,1,2);
    KuiRasterPng direct=kui_raster_png_rgba(rgba,sizeof(rgba),2,2,1,0,1,2);
    KuiRasterPng bad=kui_raster_png_crop(full.data,full.len,UINT32_MAX,0,1,1);
    uint32_t seq=123;
    int32_t denied=kui_raster_windows_png_write(full.data,full.len,0,&seq);
    KuiRasterInfo info=kui_raster_image_info(full.data,full.len);
    KuiRasterInfo sub=kui_raster_image_info(clipped.data,clipped.len);
    KuiRasterInfo bmp=bmp_info(3,2);
    KuiRasterInfo oversized=bmp_info(4097,1);
    KuiRasterInfo malformed=kui_raster_image_info((const uint8_t*)"bad",3);
    KuiRasterInfo too_big=kui_raster_image_info((const uint8_t*)"bad",16u*1024u*1024u+1u);
    int metadata=info.status==1&&info.width==2&&info.height==2&&sub.status==1&&sub.width==1&&sub.height==2&&
        bmp.status==1&&bmp.width==3&&bmp.height==2&&oversized.status==-2&&!oversized.width&&!oversized.height&&
        malformed.status==-2&&!malformed.width&&!malformed.height&&too_big.status==-2;
    uint8_t solid[32];
    for(size_t i=0;i<sizeof(solid);i+=4){solid[i]=120;solid[i+1]=40;solid[i+2]=80;solid[i+3]=255;}
    const uint8_t expected_thumb[]={120,40,80,255,120,40,80,255};
    KuiRasterPng wide=kui_raster_png_rgba(solid,sizeof(solid),4,2,0,0,0,0);
    KuiRasterPng thumb=kui_raster_png_thumbnail(wide.data,wide.len,2,2);
    KuiRasterPng no_upscale=kui_raster_png_thumbnail(full.data,full.len,128,64);
    KuiRasterPng invalid_thumb=kui_raster_png_thumbnail(full.data,full.len,257,1);
    int preview=verify(&thumb,2,1,expected_thumb)&&verify(&no_upscale,2,2,rgba)&&invalid_thumb.status==-2&&!invalid_thumb.data;
    kui_raster_png_free(wide.data);kui_raster_png_free(thumb.data);kui_raster_png_free(no_upscale.data);kui_raster_png_free(invalid_thumb.data);
    int ok=preview&&metadata&&verify(&full,2,2,rgba)&&verify(&clipped,1,2,crop)&&verify(&direct,1,2,crop)&&bad.status==-2&&!bad.data&&denied==0&&seq==0;
    kui_raster_png_free(full.data);
    kui_raster_png_free(clipped.data);
    kui_raster_png_free(direct.data);
    kui_raster_png_free(bad.data);
    CoUninitialize();
    printf("Thumbnail aspect-fit/no-upscale; metadata PNG/BMP; RGBA/PNG exact straight-alpha crop and denied ABI: %s\n",ok?"PASS":"FAIL");
    return ok?0:2;
}