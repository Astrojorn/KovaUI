// White-box test of bounded action transport and stale-model rejection.
// Production binary is not compiled with this test.
#include "../native/accessibility.c"
#include <stdio.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"action QA failure line %d: %s\n",__LINE__,#x);return 1;}}while(0)
static int publish(AccessibleState *s,int enabled,int view,const uint8_t *text,size_t len,const uint8_t *mask){
    access_begin(s,1);
    if(!access_add(s,1,8,(const uint8_t*)"doc",3,0,0,300,200,enabled,0))return 0;
    if(!access_document(s,1,text,len,mask,0,0))return 0;
    if(view&&!access_view(s,1,10,10,280,180,15,0,0,280))return 0;
    access_commit(s);return 1;
}
int main(void){
    HWND hwnd=CreateWindowExW(0,L"STATIC",L"KovaUI action QA",WS_POPUP,0,0,300,200,NULL,NULL,GetModuleHandleW(NULL),NULL);
    CHECK(hwnd);AccessibleState *s=access_new(hwnd,71);CHECK(s);
    // A + combining e + emoji: bytes 8, UTF-16 units 5, three graphemes.
    const uint8_t text[]={65,101,0xcc,0x81,0xf0,0x9f,0x98,0x80};
    const uint8_t mask[]={1,1,0,0,1,0,0,0,1};
    CHECK(publish(s,1,1,text,sizeof text,mask));Node *n=node(&s->published,1);CHECK(n&&n->units==5);
    ITextRangeProvider *range=NULL;CHECK(SUCCEEDED(range_make(s,1,n->revision,1,5,&range)));
    CHECK(SUCCEEDED(ITextRangeProvider_Select(range)));uint32_t token=s->serial;
    CHECK(access_action_id(s,token)==1);CHECK(access_action_id(s,token)==0);
    KuiTextAction a=access_take(s,token,1,text,sizeof text);CHECK(a.kind==1&&a.left==1&&a.right==8);
    CHECK(access_take(s,token,1,text,sizeof text).kind==0);
    CHECK(SUCCEEDED(ITextRangeProvider_Select(range)));token=s->serial;CHECK(access_action_id(s,token)==1);
    const uint8_t wrong[]={66,101,0xcc,0x81,0xf0,0x9f,0x98,0x80};
    CHECK(access_take(s,token,1,wrong,sizeof wrong).kind==0);
    CHECK(SUCCEEDED(ITextRangeProvider_ScrollIntoView(range,TRUE)));token=s->serial;CHECK(access_action_id(s,token)==1);
    a=access_take(s,token,1,text,sizeof text);CHECK(a.kind==2&&a.left==1&&a.right==8);
    for(unsigned i=0;i<ACTION_MAX;i++)CHECK(SUCCEEDED(ITextRangeProvider_Select(range)));
    CHECK(FAILED(ITextRangeProvider_Select(range)));
    CHECK(publish(s,1,1,wrong,sizeof wrong,mask));CHECK(FAILED(ITextRangeProvider_Select(range)));
    CHECK(access_action_id(s,s->serial)==0);
    ITextRangeProvider_Release(range);n=node(&s->published,1);CHECK(n);
    CHECK(SUCCEEDED(range_make(s,1,n->revision,0,1,&range)));
    CHECK(publish(s,0,1,wrong,sizeof wrong,mask));CHECK(FAILED(ITextRangeProvider_Select(range)));
    CHECK(publish(s,1,0,wrong,sizeof wrong,mask));CHECK(FAILED(ITextRangeProvider_Select(range)));
    access_destroy(s);CHECK(FAILED(ITextRangeProvider_Select(range)));ITextRangeProvider_Release(range);DestroyWindow(hwnd);
    puts("UIA action queue: exact UTF-8 endpoints, single-use token, mismatch, saturation, edit/revoke/disable/close passed");return 0;
}
