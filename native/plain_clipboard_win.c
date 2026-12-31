/* Opt-in plain text clipboard transport. CF_UNICODETEXT only, explicit user action and a foreground
 * window owned by this process. No files, HTML, DIB, drops or serialized application data.
 * Tests use the Kova local transport and do not call global Win32 clipboard functions.
 */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0602
#include <windows.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <wchar.h>

#define KUI_PLAIN_CLIP_MAX 1048576u

static HWND own_foreground(void){
    HWND h=GetForegroundWindow();DWORD pid=0;
    if(!h||!GetWindowThreadProcessId(h,&pid)||pid!=GetCurrentProcessId())return NULL;
    return h;
}

/* Return 1 for verified publication, 0 unavailable/denied, -2 invalid input,
 * -3 uncertain after EmptyClipboard. Do not attempt to restore arbitrary previous formats
 * using lossy copies. Allocate and validate all new data before touching the clipboard.
 * Explicit system copy replaces previous clipboard contents as normal Windows semantics.
 */
int32_t kui_plain_clipboard_write(const uint8_t *text,size_t len,int32_t authorized,uint32_t *sequence){
    if(sequence)*sequence=0;
    if(!authorized||!sequence)return 0;
    if(!text||!len||len>KUI_PLAIN_CLIP_MAX||memchr(text,0,len))return -2;
    HWND owner=own_foreground();if(!owner)return 0;
    int units=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)text,(int)len,NULL,0);
    if(units<=0||units>(int)KUI_PLAIN_CLIP_MAX)return -2;
    size_t bytes=((size_t)units+1)*sizeof(wchar_t);
    HGLOBAL block=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,bytes);
    if(!block)return 0;
    wchar_t *wide=(wchar_t*)GlobalLock(block);
    if(!wide){GlobalFree(block);return 0;}
    int valid=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)text,(int)len,wide,units)==units;
    if(valid)wide[units]=0;
    GlobalUnlock(block);
    if(!valid){GlobalFree(block);return -2;}
    if(!OpenClipboard(owner)){GlobalFree(block);return 0;}
    int32_t status=0;
    if(own_foreground()!=owner)goto done;
    if(!EmptyClipboard())goto done;
    if(!SetClipboardData(CF_UNICODETEXT,block)){status=-3;goto done;}
    block=NULL;
    DWORD seq=GetClipboardSequenceNumber();
    if(!seq){status=-3;goto done;}
    *sequence=seq;status=1;
done:
    if(!CloseClipboard()&&status==1){*sequence=0;status=-3;}
    if(status==1){
        DWORD final=GetClipboardSequenceNumber();
        if(!final||GetClipboardOwner()!=owner){*sequence=0;status=-3;}
        else *sequence=final;
    }
    if(block)GlobalFree(block);
    return status;
}

/* Returns byte count (>0), 0 empty/no Unicode text, -1 unavailable/denied,
 * -2 malformed/overlimit. No access to any other clipboard format or file.
 * The sequence is sampled while clipboard is open, after text retrieval. */
int32_t kui_plain_clipboard_read(uint8_t *dst,size_t cap,int32_t authorized,uint32_t *sequence){
    if(sequence)*sequence=0;
    if(!authorized||!sequence||!dst||!cap||cap>KUI_PLAIN_CLIP_MAX)return -1;
    HWND owner=own_foreground();if(!owner||!OpenClipboard(owner))return -1;
    int32_t status=-1;
    if(own_foreground()!=owner)goto done;
    if(!IsClipboardFormatAvailable(CF_UNICODETEXT)){status=0;goto sample;}
    HANDLE data=GetClipboardData(CF_UNICODETEXT);
    if(!data)goto done;
    SIZE_T bytes=GlobalSize(data);
    if(bytes<sizeof(wchar_t)||bytes%sizeof(wchar_t)||bytes>((SIZE_T)KUI_PLAIN_CLIP_MAX+1)*sizeof(wchar_t)+64u){status=-2;goto done;}
    const wchar_t *wide=(const wchar_t*)GlobalLock(data);
    if(!wide)goto done;
    size_t max_units=bytes/sizeof(wchar_t),units=0;
    if(max_units>KUI_PLAIN_CLIP_MAX+1u)max_units=KUI_PLAIN_CLIP_MAX+1u;
    while(units<max_units&&wide[units])units++;
    if(units==max_units){status=-2;GlobalUnlock(data);goto done;}
    if(!units){status=0;GlobalUnlock(data);goto sample;}
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide,(int)units,NULL,0,NULL,NULL);
    if(n<=0||(size_t)n>cap){status=-2;GlobalUnlock(data);goto done;}
    status=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide,(int)units,(char*)dst,n,NULL,NULL)==n?n:-2;
    GlobalUnlock(data);
    if(status<0)goto done;
sample:
    {
        if(own_foreground()!=owner){status=-1;goto done;}
        DWORD seq=GetClipboardSequenceNumber();
        if(!seq){status=-1;goto done;}
        *sequence=seq;
    }
done:
    if(!CloseClipboard()&&status>=0){*sequence=0;status=-1;}
    return status;
}
