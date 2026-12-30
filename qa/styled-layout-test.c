#include "../c.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"styled QA failure line %d: %s\n",__LINE__,#x);kui_close();return 1;}}while(0)
int main(void){
    const uint8_t text[]="alpha";const uint8_t bold[]="11111",mixed[]="13740";size_t n=5;
    CHECK(kui_open("KovaUI styles QA",800,600));
    KuiEditMetrics plain=kui_edit_metrics_width(text,n,n,15,0);
    KuiEditMetrics styled=kui_edit_metrics_styled(text,n,bold,n,n,15,0);
    CHECK(plain.x>0&&styled.x>plain.x);
    size_t hit=kui_edit_hit_styled(text,n,bold,n,15,0,styled.x-0.1f,styled.height/2);
    CHECK(hit==n);
    KuiEditMetrics malformed=kui_edit_metrics_styled(text,n,bold,n-1,n,15,0);CHECK(malformed.height==0);
    const uint8_t emoji[]={0xf0,0x9f,0x98,0x80},bad[]="1000";
    CHECK(kui_edit_metrics_styled(emoji,4,bad,4,4,15,0).height==0);
    CHECK(kui_begin(0x101419));
    kui_edit_render_styled(text,n,mixed,n,0,n,n,20,20,300,100,0,0,15,0,0xffffff,0x335577,0xffffff,1);
    CHECK(kui_end()>=0);
    printf("Styled DirectWrite: plain %.2f DIP bold %.2f DIP, hit and malformed map rejection passed\n",plain.x,styled.x);
    kui_close();return 0;
}
