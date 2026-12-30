// Actual CF_UNICODETEXT round trip on a newly created private window station.
// Never open the clipboard unless both process station and thread desktop have
// been switched and the station name has been independently verified.
#include "../native/win32.c"
#include <stdio.h>
#include <wchar.h>
static int unavailable(const char *what){printf("Isolated clipboard unavailable: %s (Win32 %lu); no interactive clipboard accessed\n",what,(unsigned long)GetLastError());return 77;}
#define CHECK(x) do{if(!(x)){fprintf(stderr,"isolated clipboard QA failure line %d: %s (Win32 %lu)\n",__LINE__,#x,(unsigned long)GetLastError());return 1;}}while(0)
int main(void){
    WCHAR name[128],old[256],actual[256];DWORD need=0;
    HWINSTA original=GetProcessWindowStation();
    if(!original||!GetUserObjectInformationW(original,UOI_NAME,old,sizeof old,&need))return unavailable("original station identity");
    swprintf(name,128,L"KovaUI-QA-%lu-%llu",(unsigned long)GetCurrentProcessId(),(unsigned long long)GetTickCount64());
    HWINSTA station=CreateWindowStationW(name,CWF_CREATE_ONLY,WINSTA_ALL_ACCESS,NULL);
    if(!station)return unavailable("CreateWindowStation");
    if(!SetProcessWindowStation(station))return unavailable("SetProcessWindowStation");
    if(!GetUserObjectInformationW(GetProcessWindowStation(),UOI_NAME,actual,sizeof actual,&need)||wcscmp(actual,name)||!wcscmp(actual,old))return unavailable("private station verification");
    HDESK desk=CreateDesktopW(L"KovaUI_QA_Desktop",NULL,NULL,0,DESKTOP_CREATEWINDOW|DESKTOP_READOBJECTS|DESKTOP_WRITEOBJECTS|DESKTOP_SWITCHDESKTOP,NULL);
    if(!desk||!SetThreadDesktop(desk))return unavailable("private desktop");
    WCHAR desktop_name[128];
    if(!GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()),UOI_NAME,desktop_name,sizeof desktop_name,&need)||wcscmp(desktop_name,L"KovaUI_QA_Desktop"))return unavailable("private desktop verification");
    HWND hwnd=CreateWindowExW(0,L"STATIC",L"KovaUI isolated clipboard QA",WS_POPUP,0,0,32,32,NULL,NULL,GetModuleHandleW(NULL),NULL);
    if(!hwnd)return unavailable("hidden window");
    current=&windows[0];current->hwnd=hwnd;owner=GetCurrentThreadId();
    // Only synthetic text is put on the private station's clipboard.
    const uint8_t sample[]={65,10,101,0xcc,0x81,0xf0,0x9f,0x98,0x80};uint8_t out[4096];
    CHECK(kui_clipboard_write(sample,sizeof sample)==1);
    CHECK(kui_clipboard_read(out,sizeof out)==(int)sizeof sample&&!memcmp(out,sample,sizeof sample));
    CHECK(OpenClipboard(hwnd));
    HGLOBAL mem=GetClipboardData(CF_UNICODETEXT);CHECK(mem);
    const WCHAR *raw=GlobalLock(mem);CHECK(raw&&raw[1]==L'\r'&&raw[2]==L'\n');
    GlobalUnlock(mem);CloseClipboard();
    uint8_t many[4096];memset(many,10,sizeof many);
    CHECK(kui_clipboard_write(many,sizeof many)==1);
    CHECK(kui_clipboard_read(out,sizeof out)==4096&&!memcmp(out,many,4096));
    CHECK(kui_clipboard_read(out,4095)==-1);
    const uint8_t fragment[]="KUIDOC1\n2\n1\nA\n1\n1\n1\n1\nB\n1\n1\n2\n";
    const uint8_t text[]="A\nB";
    CHECK(kui_document_clipboard_write(fragment,sizeof fragment-1,text,sizeof text-1));
    KuiDocumentClipboardData rich=kui_document_clipboard_read();
    CHECK(rich.kind==1&&rich.len==sizeof fragment-1&&!memcmp(rich.data,fragment,rich.len));
    kui_document_clipboard_free(rich.data);
    CHECK(kui_clipboard_read(out,sizeof out)==3&&!memcmp(out,text,3));
    CHECK(kui_clipboard_write(sample,sizeof sample));
    KuiDocumentClipboardData fallback=kui_document_clipboard_read();
    CHECK(fallback.kind==2&&fallback.len==sizeof sample&&!memcmp(fallback.data,sample,fallback.len));
    kui_document_clipboard_free(fallback.data);
    puts("Isolated rich clipboard: custom format plus Unicode fallback passed");
    DestroyWindow(hwnd);current->hwnd=NULL;
    // The process exits on the private station; the original station is never
    // reopened or modified. Windows releases the private objects and clipboard.
    puts("Isolated Windows clipboard: verified distinct private station/desktop, Unicode CF_UNICODETEXT CRLF and 4096 LF roundtrip passed");
    return 0;
}
