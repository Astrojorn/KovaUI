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
    // Explicit edge, direction and sticky preferred x, including wrapped
    // rows and entry into the empty last line after a hard newline.
    const uint8_t lines[]="abcdef\nx\nabcdef",line_styles[]="000000010000000";
    size_t ln=sizeof(lines)-1;
    KuiVisualStep down=kui_edit_visual_step(lines,ln,line_styles,ln,4,15,600,-1,1,0);
    CHECK(down.kind==1&&down.offset==8&&down.preferred_x>0);
    KuiVisualStep next=kui_edit_visual_step(lines,ln,line_styles,ln,down.offset,15,600,down.preferred_x,1,0);
    CHECK(next.kind==1&&next.offset==13&&next.preferred_x==down.preferred_x);
    CHECK(kui_edit_visual_step(lines,ln,line_styles,ln,next.offset,15,600,next.preferred_x,1,0).kind==2);
    CHECK(kui_edit_visual_step(lines,ln,line_styles,ln,4,15,600,-1,-1,0).kind==2);
    KuiVisualStep enter=kui_edit_visual_step(lines,ln,line_styles,ln,0,15,600,down.preferred_x,-1,1);
    CHECK(enter.kind==1&&enter.offset==13);
    const uint8_t trailing[]="A\n";
    KuiVisualStep empty=kui_edit_visual_step(trailing,2,NULL,0,0,15,600,50,-1,1);
    CHECK(empty.kind==1&&empty.offset==2);
    CHECK(kui_edit_visual_step(trailing,2,NULL,0,2,15,600,50,1,0).kind==2);
    CHECK(kui_edit_visual_step(trailing,2,NULL,0,0,15,600,-1,1,0).kind==1);
    const uint8_t wrap[]="alpha beta gamma delta epsilon";
    KuiVisualStep wr=kui_edit_visual_step(wrap,sizeof(wrap)-1,NULL,0,0,15,70,-1,1,0);
    CHECK(wr.kind==1&&wr.offset>0&&wr.offset<sizeof(wrap)-1);
    CHECK(kui_edit_visual_step(wrap,sizeof(wrap)-1,NULL,0,wr.offset,15,70,wr.preferred_x,-1,0).kind==1);
    CHECK(kui_edit_visual_step(text,n,bold,n-1,0,15,100,-1,1,0).kind==0);
    CHECK(kui_edit_visual_step(text,n,bold,n,0,15,100,-1,0,0).kind==0);
    CHECK(kui_edit_visual_step(emoji,4,NULL,0,1,15,100,-1,1,0).kind==0);
    char long_title[301];memset(long_title,'x',300);long_title[300]=0;CHECK(kui_title(long_title));
    CHECK(kui_edit_visual_step((const uint8_t*)"",0,NULL,0,0,15,100,20,1,1).kind==1);
    printf("Visual step: wrapped rows, explicit document edge, sticky x, trailing empty line and invalid inputs passed\n");
    CHECK(kui_begin(0x101419));
    kui_edit_render_styled(text,n,mixed,n,0,n,n,20,20,300,100,0,0,15,0,0xffffff,0x335577,0xffffff,1);
    CHECK(kui_end()>=0);
    printf("Styled DirectWrite: plain %.2f DIP bold %.2f DIP, hit and malformed map rejection passed\n",plain.x,styled.x);
    kui_close();return 0;
}
