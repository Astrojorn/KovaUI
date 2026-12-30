#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "../c.h"

static int sample(const char *stage) {
    PROCESS_MEMORY_COUNTERS_EX m={0};m.cb=sizeof m;
    if(!GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&m,sizeof m))return 0;
    SIZE_T private_commit=0,mapped_commit=0,image_commit=0;
    SYSTEM_INFO si;GetSystemInfo(&si);uintptr_t p=(uintptr_t)si.lpMinimumApplicationAddress;
    uintptr_t last=(uintptr_t)si.lpMaximumApplicationAddress;
    while(p<last){
        MEMORY_BASIC_INFORMATION b;
        if(!VirtualQuery((void*)p,&b,sizeof b)||!b.RegionSize)break;
        if(b.State==MEM_COMMIT){
            if(b.Type==MEM_PRIVATE)private_commit+=b.RegionSize;
            else if(b.Type==MEM_MAPPED)mapped_commit+=b.RegionSize;
            else if(b.Type==MEM_IMAGE)image_commit+=b.RegionSize;
        }
        uintptr_t next=(uintptr_t)b.BaseAddress+b.RegionSize;if(next<=p)break;p=next;
    }
    DWORD handles=0;GetProcessHandleCount(GetCurrentProcess(),&handles);
    KuiTextCacheStats c=kui_text_cache_stats();
    printf("%s,%llu,%llu,%llu,%llu,%llu,%lu,%lu,%llu",stage,(unsigned long long)m.PrivateUsage,(unsigned long long)m.WorkingSetSize,(unsigned long long)private_commit,(unsigned long long)mapped_commit,(unsigned long long)image_commit,(unsigned long)handles,(unsigned long)GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS),(unsigned long long)c.entries);
#ifdef KUI_PROBE_RESOURCES
    KuiResourceStats r=kui_resource_stats();
    printf(",%llu,%llu,%llu,%llu,%llu",(unsigned long long)r.image_cpu_bytes,(unsigned long long)r.image_gpu_bytes,(unsigned long long)r.targets,(unsigned long long)r.bitmaps,(unsigned long long)r.resize_skips);
#endif
    putchar('\n');fflush(stdout);return 1;
}
static int draw(int step){
    if(!kui_begin(0x101419))return 0;
    for(int i=0;i<24;i++){
        char label[32];int len=snprintf(label,sizeof label,"Card %d",i);
        float x=20.f+(i%6)*120.f+(step%2),y=60.f+(i/6)*90.f;
        kui_fill(x,y,110,80,6,0x263946);kui_label((const uint8_t*)label,(size_t)len,x+8,y+8,94,25,14,0xffffff,1);
    }
    return kui_end()==1;
}
int main(int argc,char **argv){
    int enabled=argc>1&&strcmp(argv[1],"on")==0;
    if(argc!=2||(!enabled&&strcmp(argv[1],"off")!=0))return 2;
    printf("stage,private_commit_bytes,working_set_bytes,virtual_private_committed_bytes,mapped_committed_bytes,image_committed_bytes,handles,gdi_objects,label_entries");
#ifdef KUI_PROBE_RESOURCES
    printf(",image_cpu_bytes,image_gpu_bytes,targets,bitmaps,resize_skips");
#endif
    putchar('\n');
    if(!sample("before_open")||!kui_open("KovaUI / memory probe",1280,800))return 3;
    if(!kui_text_cache_enable(enabled)||!sample("opened")||!draw(0)||!sample("first_draw")){kui_close();return 4;}
    Sleep(2000);if(!sample("idle_2s")){kui_close();return 5;}
    for(int i=0;i<30;i++)if(!draw(i)){kui_close();return 6;}
    if(!sample("redraw_30")){kui_close();return 7;}
    if(!kui_text_cache_clear()||!sample("cache_clear")){kui_close();return 8;}
#ifdef KUI_PROBE_RESOURCES
    // Same baseline phases above; additional v0.8-only resource lifecycle.
    uint8_t *rgba=calloc(1024u*1024u,4u);
    if(!rgba){kui_close();return 10;}
    uint32_t image=kui_image_rgba(1024,1024,rgba,1024u*1024u*4u);free(rgba);
    if(!image||!kui_begin(0)||!kui_image_draw(image,10,10,256,256)||kui_end()!=1||!sample("image_drawn")){kui_close();return 11;}
    KuiResourceStats r=kui_resource_stats();
    if(!kui_trim_resources()||!sample("trimmed")){kui_close();return 12;}
    r=kui_resource_stats();
    if(r.image_cpu_bytes!=4194304||r.image_gpu_bytes||r.targets!=1||r.bitmaps){kui_close();return 13;}
    if(!kui_begin(0)||!kui_image_draw(image,10,10,256,256)||kui_end()!=1){kui_close();return 14;}
    HWND hwnd=FindWindowW(L"KovaUI.Window.01",L"KovaUI / memory probe");DWORD pid=0;GetWindowThreadProcessId(hwnd,&pid);
    if(!hwnd||pid!=GetCurrentProcessId()){kui_close();return 15;}
    ShowWindow(hwnd,SW_MINIMIZE);Sleep(300);if(!sample("minimized")){kui_close();return 16;}
    r=kui_resource_stats();
    if(r.image_cpu_bytes!=4194304||r.image_gpu_bytes||r.targets||r.bitmaps){kui_close();return 17;}
    ShowWindow(hwnd,SW_RESTORE);
    if(!kui_begin(0)||!kui_image_draw(image,10,10,256,256)||kui_end()!=1||!sample("restored")){kui_close();return 18;}
    r=kui_resource_stats();
    kui_image_release(image);
#endif
    kui_close();Sleep(500);
    if(!sample("closed"))return 9;
    return 0;
}
