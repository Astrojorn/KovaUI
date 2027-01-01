/* Bounded raster codec + explicit PNG clipboard publication. No filename, URL, window or
 * clipboard is needed by the codec. Windows write requires an explicit authorization bit
 * and foreground HWND owned by the calling GUI thread. No global read/clear/restore API.
 */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0602
#define COBJMACROS
#include <windows.h>
#include <objidl.h>
#include <ole2.h>
#include <wincodec.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "../c.h"

#define RASTER_DIM 4096u
#define RASTER_PNG_MAX (16u*1024u*1024u)
#define RASTER_RAW_MAX (64u*1024u*1024u)

static KuiRasterPng raster_fail(int32_t status){
    KuiRasterPng r={0};r.status=status;return r;
}
static int raster_extent(uint32_t w,uint32_t h,size_t *bytes){
    if(!w||!h||w>RASTER_DIM||h>RASTER_DIM)return 0;
    size_t n=(size_t)w*h*4u;
    if(n>RASTER_RAW_MAX)return 0;
    if(bytes)*bytes=n;
    return 1;
}
static int raster_crop(uint32_t w,uint32_t h,uint32_t x,uint32_t y,uint32_t cw,uint32_t ch,WICRect *rect){
    if(!raster_extent(w,h,NULL))return 0;
    if(!x&&!y&&!cw&&!ch){cw=w;ch=h;}
    if(!cw||!ch||cw>w||ch>h||x>w-cw||y>h-ch||!raster_extent(cw,ch,NULL))return 0;
    rect->X=(INT)x;rect->Y=(INT)y;rect->Width=(INT)cw;rect->Height=(INT)ch;return 1;
}
static int com_start(HRESULT *co){
    *co=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
    return SUCCEEDED(*co)||*co==RPC_E_CHANGED_MODE;
}

/* First-frame dimensions only. WIC may parse/decompress format internals, but this function
 * allocates no explicit pixel buffer, renderer slot, encoder, HWND or clipboard object.
 * Success is NOT proof that full pixel decode will succeed. Caller still runs crop/codec.
 */
KuiRasterInfo kui_raster_image_info(const uint8_t *src,size_t len){
    KuiRasterInfo result={0};result.status=-2;
    if(!src||!len||len>RASTER_PNG_MAX)return result;
    HRESULT co;result.status=-1;if(!com_start(&co))return result;
    IWICImagingFactory *wic=NULL;IWICStream *stream=NULL;IWICBitmapDecoder *decoder=NULL;
    IWICBitmapFrameDecode *frame=NULL;
    uint8_t *copy=NULL;
    UINT w=0,h=0;
    copy=HeapAlloc(GetProcessHeap(),0,len);
    if(!copy)goto done;
    memcpy(copy,src,len);
    if(FAILED(CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,
        &IID_IWICImagingFactory,(void**)&wic)))goto done;
    if(FAILED(IWICImagingFactory_CreateStream(wic,&stream)))goto done;
    if(FAILED(IWICStream_InitializeFromMemory(stream,copy,(DWORD)len)))goto done;
    result.status=-2;
    if(FAILED(IWICImagingFactory_CreateDecoderFromStream(wic,(IStream*)stream,NULL,
        WICDecodeMetadataCacheOnDemand,&decoder)))goto done;
    if(FAILED(IWICBitmapDecoder_GetFrame(decoder,0,&frame)))goto done;
    if(FAILED(IWICBitmapFrameDecode_GetSize(frame,&w,&h))||!raster_extent(w,h,NULL))goto done;
    result.width=w;result.height=h;result.status=1;
done:
    if(frame)IWICBitmapFrameDecode_Release(frame);
    if(decoder)IWICBitmapDecoder_Release(decoder);
    if(stream)IWICStream_Release(stream);
    if(wic)IWICImagingFactory_Release(wic);
    if(copy)HeapFree(GetProcessHeap(),0,copy);
    if(SUCCEEDED(co))CoUninitialize();
    return result;
}

/* Stream is memory-backed and bounded by the source pixel budget. Reject >16 MiB output
 * before packet allocation; never truncate. Use straight BGRA (PNG alpha is not premultiplied).
 */
static KuiRasterPng encode_source(IWICImagingFactory *wic,IWICBitmapSource *source,
        uint32_t x,uint32_t y,uint32_t cw,uint32_t ch){
    KuiRasterPng result=raster_fail(-1);
    IWICBitmapClipper *clip=NULL;
    IWICFormatConverter *convert=NULL;
    IWICBitmapEncoder *encoder=NULL;
    IWICBitmapFrameEncode *frame=NULL;
    IPropertyBag2 *bag=NULL;
    IStream *output=NULL;
    HGLOBAL block=NULL;
    const uint8_t *data=NULL;
    UINT w=0,h=0;
    WICRect region;
    WICPixelFormatGUID format=GUID_WICPixelFormat32bppBGRA;
    if(FAILED(IWICBitmapSource_GetSize(source,&w,&h)))goto done;
    if(!raster_crop(w,h,x,y,cw,ch,&region)){result.status=-2;goto done;}
    if(FAILED(IWICImagingFactory_CreateBitmapClipper(wic,&clip)))goto done;
    if(FAILED(IWICBitmapClipper_Initialize(clip,source,&region)))goto done;
    if(FAILED(IWICImagingFactory_CreateFormatConverter(wic,&convert)))goto done;
    if(FAILED(IWICFormatConverter_Initialize(convert,(IWICBitmapSource*)clip,
        &GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,NULL,0,WICBitmapPaletteTypeCustom)))goto done;
    if(FAILED(CreateStreamOnHGlobal(NULL,TRUE,&output)))goto done;
    if(FAILED(IWICImagingFactory_CreateEncoder(wic,&GUID_ContainerFormatPng,NULL,&encoder)))goto done;
    if(FAILED(IWICBitmapEncoder_Initialize(encoder,output,WICBitmapEncoderNoCache)))goto done;
    if(FAILED(IWICBitmapEncoder_CreateNewFrame(encoder,&frame,&bag)))goto done;
    if(FAILED(IWICBitmapFrameEncode_Initialize(frame,bag)))goto done;
    if(FAILED(IWICBitmapFrameEncode_SetSize(frame,(UINT)region.Width,(UINT)region.Height)))goto done;
    if(FAILED(IWICBitmapFrameEncode_SetPixelFormat(frame,&format))||
        !IsEqualGUID(&format,&GUID_WICPixelFormat32bppBGRA))goto done;
    if(FAILED(IWICBitmapFrameEncode_WriteSource(frame,(IWICBitmapSource*)convert,NULL)))goto done;
    if(FAILED(IWICBitmapFrameEncode_Commit(frame))||FAILED(IWICBitmapEncoder_Commit(encoder)))goto done;
    STATSTG info={0};
    if(FAILED(IStream_Stat(output,&info,STATFLAG_NONAME)))goto done;
    if(!info.cbSize.QuadPart||info.cbSize.QuadPart>RASTER_PNG_MAX){result.status=-3;goto done;}
    if(FAILED(GetHGlobalFromStream(output,&block))||!block||
        GlobalSize(block)<(SIZE_T)info.cbSize.QuadPart)goto done;
    data=(const uint8_t*)GlobalLock(block);
    if(!data)goto done;
    result.len=(size_t)info.cbSize.QuadPart;
    result.data=HeapAlloc(GetProcessHeap(),0,result.len);
    if(!result.data){result.len=0;goto done;}
    memcpy(result.data,data,result.len);
    result.width=(uint32_t)region.Width;
    result.height=(uint32_t)region.Height;
    result.status=1;
done:
    if(data)GlobalUnlock(block);
    if(frame)IWICBitmapFrameEncode_Release(frame);
    if(bag)IPropertyBag2_Release(bag);
    if(encoder)IWICBitmapEncoder_Release(encoder);
    if(output)IStream_Release(output);
    if(convert)IWICFormatConverter_Release(convert);
    if(clip)IWICBitmapClipper_Release(clip);
    return result;
}

static KuiRasterPng decode_encoded(const uint8_t *src,size_t len,uint32_t x,uint32_t y,uint32_t w,uint32_t h, uint32_t max_w,uint32_t max_h){
    if(!src||!len||len>RASTER_PNG_MAX)return raster_fail(-2);
    HRESULT co; if(!com_start(&co))return raster_fail(-1);
    IWICImagingFactory *wic=NULL;IWICStream *stream=NULL;IWICBitmapDecoder *decoder=NULL;
    IWICBitmapFrameDecode *frame=NULL;
    IWICBitmapScaler *scaler=NULL;
    uint8_t *copy=NULL;
    KuiRasterPng result=raster_fail(-1);
    copy=HeapAlloc(GetProcessHeap(),0,len);
    if(!copy)goto done;
    memcpy(copy,src,len);
    if(FAILED(CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,
        &IID_IWICImagingFactory,(void**)&wic)))goto done;
    if(FAILED(IWICImagingFactory_CreateStream(wic,&stream)))goto done;
    if(FAILED(IWICStream_InitializeFromMemory(stream,copy,(DWORD)len)))goto done;
    if(FAILED(IWICImagingFactory_CreateDecoderFromStream(wic,(IStream*)stream,NULL,
        WICDecodeMetadataCacheOnDemand,&decoder))){result.status=-2;goto done;}
    if(FAILED(IWICBitmapDecoder_GetFrame(decoder,0,&frame))){result.status=-2;goto done;}
    if(max_w&&max_h){
        UINT sw=0,sh=0,nw=0,nh=0;
        if(FAILED(IWICBitmapFrameDecode_GetSize(frame,&sw,&sh))||!raster_extent(sw,sh,NULL)){
            result.status=-2;goto done;
        }
        nw=sw;nh=sh;
        if(sw>max_w||sh>max_h){
            if(sw*max_h>=sh*max_w){
                nw=max_w;nh=(sh*max_w+sw/2)/sw;
            }else{
                nh=max_h;nw=(sw*max_h+sh/2)/sh;
            }
            if(!nw)nw=1;
            if(!nh)nh=1;
            if(FAILED(IWICImagingFactory_CreateBitmapScaler(wic,&scaler)))goto done;
            if(FAILED(IWICBitmapScaler_Initialize(scaler,(IWICBitmapSource*)frame,nw,nh,WICBitmapInterpolationModeFant)))goto done;
        }
        result=encode_source(wic,scaler?(IWICBitmapSource*)scaler:(IWICBitmapSource*)frame,0,0,0,0);
    }else{
        result=encode_source(wic,(IWICBitmapSource*)frame,x,y,w,h);
    }
done:
    if(scaler)IWICBitmapScaler_Release(scaler);
    if(frame)IWICBitmapFrameDecode_Release(frame);
    if(decoder)IWICBitmapDecoder_Release(decoder);
    if(stream)IWICStream_Release(stream);
    if(wic)IWICImagingFactory_Release(wic);
    if(copy)HeapFree(GetProcessHeap(),0,copy);
    if(SUCCEEDED(co))CoUninitialize();
    return result;
}

KuiRasterPng kui_raster_png_crop(const uint8_t *src,size_t len,uint32_t x,uint32_t y,uint32_t w,uint32_t h){
    return decode_encoded(src,len,x,y,w,h,0,0);
}

/* Bounded real preview. Preserve whole-image aspect, no crop/upscale, max 256x256 output.
 * First frame only. Decoder/scaler internals remain format-dependent.
 */
KuiRasterPng kui_raster_png_thumbnail(const uint8_t *src,size_t len,uint32_t max_width,uint32_t max_height){
    if(!max_width||!max_height||max_width>256u||max_height>256u)return raster_fail(-2);
    return decode_encoded(src,len,0,0,0,0,max_width,max_height);
}

KuiRasterPng kui_raster_png_rgba(const uint8_t *src,size_t len,uint32_t width,uint32_t height,
        uint32_t x,uint32_t y,uint32_t w,uint32_t h){
    size_t extent=0; WICRect region;
    if(!src||!raster_extent(width,height,&extent)||len!=extent||
        !raster_crop(width,height,x,y,w,h,&region))return raster_fail(-2);
    HRESULT co;if(!com_start(&co))return raster_fail(-1);
    IWICImagingFactory *wic=NULL;IWICBitmap *source=NULL;
    KuiRasterPng result=raster_fail(-1);
    if(FAILED(CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,
        &IID_IWICImagingFactory,(void**)&wic)))goto done;
    /* CreateBitmapFromMemory copies caller pixels into its bitmap; this does not authorize
       modifying the source or exposing pointers outside the call. */
    if(FAILED(IWICImagingFactory_CreateBitmapFromMemory(wic,width,height,
        &GUID_WICPixelFormat32bppRGBA,width*4u,(UINT)len,(BYTE*)src,&source)))goto done;
    result=encode_source(wic,(IWICBitmapSource*)source,x,y,w,h);
done:
    if(source)IWICBitmap_Release(source);
    if(wic)IWICImagingFactory_Release(wic);
    if(SUCCEEDED(co))CoUninitialize();
    return result;
}

void kui_raster_png_free(uint8_t *data){if(data)HeapFree(GetProcessHeap(),0,data);}

static HWND own_foreground(void){
    HWND owner=GetForegroundWindow();DWORD pid=0;
    DWORD thread=owner?GetWindowThreadProcessId(owner,&pid):0;
    return thread==GetCurrentThreadId()&&pid==GetCurrentProcessId()?owner:NULL;
}

/* Explicit system export only. Registered PNG keeps alpha and exact image, without
 * copying arbitrary previous system formats (some consumers only support CF_DIB).
 * Returns 1 verified, 0 unavailable/denied, -2 invalid, -3 write uncertain.
 */
int32_t kui_raster_windows_png_write(const uint8_t *png,size_t len,int32_t authorized,uint32_t *seq){
    if(seq)*seq=0;
    if(!authorized||!seq)return 0;
    if(!png||len<8||len>RASTER_PNG_MAX||memcmp(png,"\x89PNG\r\n\x1a\n",8))return -2;
    HWND owner=own_foreground();if(!owner)return 0;
    /* Validate/decode the bytes completely and canonicalize before touching the clipboard.
       A direct ABI caller cannot smuggle unrelated data under a PNG format label. */
    KuiRasterPng canonical=kui_raster_png_crop(png,len,0,0,0,0);
    if(canonical.status!=1||!canonical.data){kui_raster_png_free(canonical.data);return -2;}
    HGLOBAL block=GlobalAlloc(GMEM_MOVEABLE,canonical.len);
    if(!block){kui_raster_png_free(canonical.data);return 0;}
    uint8_t *dst=GlobalLock(block);
    if(!dst){GlobalFree(block);kui_raster_png_free(canonical.data);return 0;}
    memcpy(dst,canonical.data,canonical.len);GlobalUnlock(block);kui_raster_png_free(canonical.data);
    if(own_foreground()!=owner){GlobalFree(block);return 0;}
    UINT fmt=RegisterClipboardFormatW(L"PNG");
    if(!fmt||!OpenClipboard(owner)){GlobalFree(block);return 0;}
    int32_t status=0;
    if(own_foreground()!=owner)goto done;
    if(!EmptyClipboard())goto done;
    if(!SetClipboardData(fmt,block)){status=-3;goto done;}
    block=NULL;
    DWORD observed=GetClipboardSequenceNumber();
    if(!observed){status=-3;goto done;}
    *seq=observed;status=1;
done:
    if(!CloseClipboard()&&status==1){status=-3;*seq=0;}
    if(status==1){
        DWORD final=GetClipboardSequenceNumber();
        if(!final||GetClipboardOwner()!=owner||own_foreground()!=owner){status=-3;*seq=0;}
        else *seq=final;
    }
    if(block)GlobalFree(block);
    return status;
}