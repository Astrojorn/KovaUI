// Pure codec and UTF-16/UTF-8 adapter QA; does not access the system clipboard.
#include "../native/win32.c"
#include <stdio.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"input QA failure line %d: %s\n",__LINE__,#x);return 1;}}while(0)
int main(void){
    uint8_t out[4096];WCHAR wide[8193];
    const uint8_t input[]={65,10,101,0xcc,0x81,0xf0,0x9f,0x98,0x80};
    int n=clipboard_encode(input,sizeof input,wide,8193);
    CHECK(n==7&&wide[1]==L'\r'&&wide[2]==L'\n'&&wide[n]==0);
    CHECK(clipboard_decode(wide,(size_t)n+1,out,4096)==(int)sizeof input&&!memcmp(out,input,sizeof input));
    const WCHAR mixed[]={L'A',L'\r',L'\n',L'B',L'\r',L'C',L'\n',0};
    CHECK(clipboard_decode(mixed,8,out,4096)==6&&!memcmp(out,"A\nB\nC\n",6));
    uint8_t many[4096];memset(many,10,sizeof many);
    CHECK(clipboard_encode(many,sizeof many,wide,8193)==8192);
    CHECK(clipboard_decode(wide,8193,out,4096)==4096&&!memcmp(many,out,4096));
    CHECK(clipboard_decode(wide,8192,out,4096)==-1);
    CHECK(clipboard_decode(wide,8193,out,4095)==-1);
    const WCHAR broken[]={0xd800,0};CHECK(clipboard_decode(broken,2,out,4096)==-1);
    const WCHAR pair[]={0xd83d,0xde00};CHECK(utf16_to_utf8(pair,2,out,4096)==4&&!memcmp(out,"\xf0\x9f\x98\x80",4));
    CHECK(utf16_to_utf8(broken,1,out,4096)==SIZE_MAX);CHECK(utf16_to_utf8(pair,2,out,3)==SIZE_MAX);
    const uint8_t bad[]={0xc0,0x80};CHECK(clipboard_encode(bad,sizeof bad,wide,8193)==-1);
    // Document clipboard codecs are independently exercised without opening
    // the clipboard. HGLOBAL is just bounded local heap memory here.
    const size_t big=65536;
    uint8_t *large=HeapAlloc(GetProcessHeap(),0,big);CHECK(large);memset(large,10,big);
    HGLOBAL hplain=document_plain_encode(large,big);CHECK(hplain);
    const WCHAR *rplain=GlobalLock(hplain);CHECK(rplain&&rplain[0]==L'\r'&&rplain[1]==L'\n'&&rplain[big*2]==0);
    KuiDocumentClipboardData decoded=document_plain_decode(rplain,GlobalSize(hplain)/sizeof(WCHAR));CHECK(decoded.kind==2&&decoded.len==big&&!memcmp(decoded.data,large,big));
    kui_document_clipboard_free(decoded.data);
    CHECK(document_plain_decode(rplain,big*2).kind==-1);
    GlobalUnlock(hplain);GlobalFree(hplain);HeapFree(GetProcessHeap(),0,large);
    const uint8_t rich[]="KUIDOC1\n2\n1\nA\n1\n1\n1\n0\n\n0\n";
    HGLOBAL hrich=document_rich_encode(rich,sizeof rich-1);CHECK(hrich);
    const uint8_t *rrich=GlobalLock(hrich);CHECK(rrich);
    KuiDocumentClipboardData fragment=document_rich_decode(rrich,GlobalSize(hrich));CHECK(fragment.kind==1&&fragment.len==sizeof rich-1&&!memcmp(fragment.data,rich,fragment.len));
    kui_document_clipboard_free(fragment.data);
    CHECK(document_rich_decode(rrich,4).kind==-1);
    GlobalUnlock(hrich);GlobalFree(hrich);
    const uint8_t too_big[]={0xff,0xff,0xff,0xff,1};CHECK(document_rich_decode(too_big,sizeof too_big).kind==-1);
    CHECK(document_plain_decode(broken,2).kind==-1);
    CHECK(document_plain_encode(bad,sizeof bad)==NULL);
    KuiDocumentClipboardData unicode=document_plain_decode(mixed,8);CHECK(unicode.kind==2&&unicode.len==6&&!memcmp(unicode.data,"A\nB\nC\n",6));kui_document_clipboard_free(unicode.data);
    const size_t maximum=KUI_DOC_PLAIN_LIMIT;
    uint8_t *max_text=HeapAlloc(GetProcessHeap(),0,maximum);CHECK(max_text);memset(max_text,10,maximum);
    HGLOBAL max_mem=document_plain_encode(max_text,maximum);CHECK(max_mem);
    const WCHAR *max_raw=GlobalLock(max_mem);CHECK(max_raw&&max_raw[maximum*2]==0);
    KuiDocumentClipboardData max_decoded=document_plain_decode(max_raw,GlobalSize(max_mem)/sizeof(WCHAR));
    CHECK(max_decoded.kind==2&&max_decoded.len==maximum&&!memcmp(max_decoded.data,max_text,maximum));
    kui_document_clipboard_free(max_decoded.data);
    GlobalUnlock(max_mem);GlobalFree(max_mem);HeapFree(GetProcessHeap(),0,max_text);
    CHECK(document_plain_encode(input,KUI_DOC_PLAIN_LIMIT+1)==NULL);
    CHECK(document_rich_encode(input,KUI_DOC_RICH_LIMIT+1)==NULL);
    puts("Document clipboard maximum normalized text: 1049599 bytes roundtrip and oversize rejection passed");
    puts("Document clipboard codecs: 65536 LF, rich framing, strict malformed data and normalized plain fallback passed (no clipboard access)");
    puts("Input codec: CRLF/CR normalization, Unicode pair, 4096 LF roundtrip, invalid/oversize rejection passed; system clipboard unchanged");
    return 0;
}
