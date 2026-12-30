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
    puts("Input codec: CRLF/CR normalization, Unicode pair, 4096 LF roundtrip, invalid/oversize rejection passed; system clipboard unchanged");
    return 0;
}
