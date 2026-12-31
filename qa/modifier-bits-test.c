// Native event modifier sampler QA, thread-local keyboard state only. No visible window,
// SendInput, real key press, global hooks, or external HWND access.
#include "../native/win32.c"
#include <stdio.h>
int main(void){
    MSG m;PeekMessageW(&m,NULL,WM_USER,WM_USER,PM_NOREMOVE);
    BYTE saved[256],state[256];
    if(!GetKeyboardState(saved)){fprintf(stderr,"GetKeyboardState failed\n");return 1;}
    int result=0;
    HWND hidden=CreateWindowExW(0,L"STATIC",L"KUI offscreen sampler QA",WS_POPUP,
        0,0,32,32,NULL,NULL,GetModuleHandleW(NULL),NULL);
    if(!hidden){fprintf(stderr,"hidden HWND failed\n");return 4;}
    WindowState sample={0};sample.hwnd=hidden;sample.scale=96.f;sample.id=17;
    event_head=event_count=0;
    for(unsigned mask=0;mask<8;mask++){
        memcpy(state,saved,sizeof state);
        state[VK_SHIFT]=(BYTE)((mask&1)?0x80:0);
        state[VK_CONTROL]=(BYTE)((mask&2)?0x80:0);
        state[VK_MENU]=(BYTE)((mask&4)?0x80:0);
        if(!SetKeyboardState(state)||modifier_bits()!=mask){
            fprintf(stderr,"thread modifier mismatch mask=%u actual=%u\n",mask,(unsigned)modifier_bits());result=2;break;
        }
        int kind=mask==0?POINTER_DOWN:mask==7?CLICK:POINTER_MOVE;
        signal_event_for(&sample,kind,(float)mask,3.f,1);
    }
    if(!result){
        if(event_count!=8){fprintf(stderr,"unexpected event count\n");result=5;}
        else for(unsigned i=0;i<8;i++){
            KuiEvent e=events[(event_head+i)%EVENT_LIMIT];
            int kind=i==0?POINTER_DOWN:i==7?CLICK:POINTER_MOVE;
            if(e.mods!=i||e.kind!=kind||e.window!=17||e.x!=(float)i||e.y!=3.f){
                fprintf(stderr,"event modifier mismatch %u\n",i);result=6;break;
            }
        }
    }
    DestroyWindow(hidden);
    if(!SetKeyboardState(saved)){fprintf(stderr,"RestoreKeyboardState failed\n");return 3;}
    if(!result)puts("Eight additive Shift/Ctrl/Alt masks verified in message-thread state and event queue");
    return result;
}
