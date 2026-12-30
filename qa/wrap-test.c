#include "../c.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#define CHECK(x) do {if(!(x)){fprintf(stderr,"wrap failure line %d: %s\n",__LINE__,#x);kui_close();return 1;}}while(0)
int main(void){
    const uint8_t *s=(const uint8_t*)"alpha beta gamma delta epsilon zeta eta theta iota kappa lambda";
    size_t n=strlen((const char*)s);CHECK(kui_open("KovaUI wrap QA",800,600));
    KuiEditMetrics a=kui_edit_metrics_width(s,n,n,15,0),b=kui_edit_metrics_width(s,n,n,15,80);
    CHECK(a.content_height>0&&b.content_height>a.content_height*2&&b.y>0);
    KuiEditMetrics first=kui_edit_metrics_width(s,n,0,15,80);
    size_t second=kui_edit_vertical(s,n,0,15,80,first.x,1);
    CHECK(second>0&&second<n);
    KuiEditMetrics next=kui_edit_metrics_width(s,n,second,15,80);
    CHECK(next.y>first.y);
    CHECK(kui_edit_hit_width(s,n,15,80,next.x,next.y+next.height/2)==second);
    CHECK(kui_edit_vertical(s,n,second,15,80,first.x,0)==0);
    CHECK(kui_begin(0x101419));
    kui_edit_render_width(s,n,0,second,n,20,20,80,200,0,0,15,80,0xffffff,0x557777,0xffffff,1);
    CHECK(kui_end()>=0);
    printf("wrap: unwrapped height %.2f DIP, wrapped %.2f DIP; next row offset %zu, hit and up/down passed\n",a.content_height,b.content_height,second);
    kui_close();return 0;
}
