// Native own-window fixture for the actual Win32 button message sequence.
// CS_DBLCLKS is verified, then WM_*DOWN/UP/DBLCLK sent only to fixture HWNDs.
// No global cursor movement, SendInput, polling or user-workspace interaction.
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdio.h>
#include <math.h>
#include "../c.h"
enum {DRAW=1,CLICK=2,KEY=3,DOWN=9,MOVE=10,UP=11,CANCEL=12,CLOSED=13,POINTER_DOUBLE_CLICK=21};
#define CHECK(x,n) do{if(!(x)){fprintf(stderr,"double click QA %d: %s\n",n,#x);result=n;goto done;}}while(0)
typedef struct Batch {KuiEvent e[24];unsigned n,draws;int ok;} Batch;
static HWND own(const WCHAR *title){HWND h=FindWindowW(L"KovaUI.Window.01",title);DWORD pid=0;if(!h||GetWindowThreadProcessId(h,&pid)!=GetCurrentThreadId()||pid!=GetCurrentProcessId())return NULL;return h;}
static void mouse(HWND h,UINT msg,WPARAM buttons,int x,int y){SendMessageW(h,msg,buttons,MAKELPARAM(x,y));}
static Batch drain(HWND marker){Batch b={0};SendMessageW(marker,WM_KEYDOWN,VK_F24,0);for(unsigned i=0;i<256;i++){KuiEvent e=kui_next();if(e.kind==KEY&&e.value==VK_F24){b.ok=1;break;}if(!e.kind)return b;if(e.kind==DRAW){b.draws++;continue;}if(b.n>=24)return b;b.e[b.n++]=e;}return b;}
static void down(HWND h,UINT msg,WPARAM mask){mouse(h,msg,mask,25,35);}
static void up(HWND h,UINT msg){mouse(h,msg,0,25,35);}
static void pair(HWND h,UINT first,UINT second,UINT release,WPARAM mask){down(h,first,mask);up(h,release);down(h,second,mask);up(h,release);}
static int event(KuiEvent e,int kind,uint32_t id,int value,float dpi){return e.kind==kind&&e.window==id&&e.value==value&&fabsf(e.x-25*96.f/dpi)<.01f&&fabsf(e.y-35*96.f/dpi)<.01f;}
static int kinds(Batch b,int a,int c,int d,int e){return b.ok&&b.n==4&&b.e[0].kind==a&&b.e[1].kind==c&&b.e[2].kind==d&&b.e[3].kind==e;}
static void reset(HWND h){SendMessageW(h,WM_CANCELMODE,0,0);}
int main(void){
 int result=1;uint32_t a=kui_window_open("KUI double click QA A",420,300),b=kui_window_open("KUI double click QA B",420,300);
 HWND ha=own(L"KUI double click QA A"),hb=own(L"KUI double click QA B");CHECK(a&&b&&ha&&hb,2);
 CHECK((GetClassLongPtrW(ha,GCL_STYLE)&CS_DBLCLKS)&&(GetClassLongPtrW(hb,GCL_STYLE)&CS_DBLCLKS),3);
 float da=(float)GetDpiForWindow(ha),db=(float)GetDpiForWindow(hb);CHECK(da>0&&db>0,4);
 UpdateWindow(ha);UpdateWindow(hb);Batch out=drain(hb);CHECK(out.ok&&out.n==0,5);
 CHECK(!kui_window_double_click(0,1)&&!kui_window_double_click(a,2),6);
 // Default window still gets two historical downs and two clicks, even when
 // Win32 internally generated DBLCLK for the second down.
 pair(ha,WM_LBUTTONDOWN,WM_LBUTTONDBLCLK,WM_LBUTTONUP,MK_LBUTTON);out=drain(ha);
 CHECK(kinds(out,DOWN,CLICK,DOWN,CLICK)&&event(out.e[1],CLICK,a,0,da)&&event(out.e[3],CLICK,a,0,da),7);
 CHECK(kui_window_double_click(b,1)&&kui_window_select(b)&&kui_begin(0)&&!kui_window_double_click(b,0)&&kui_end()==1,8);
 ValidateRect(hb,NULL);
 down(hb,WM_LBUTTONDOWN,MK_LBUTTON);CHECK(kui_window_select(b)&&kui_pointer_captured(),9);up(hb,WM_LBUTTONUP);CHECK(!kui_pointer_captured(),10);
 out=drain(hb);CHECK(out.ok&&out.n==2&&event(out.e[0],DOWN,b,1,db)&&event(out.e[1],CLICK,b,0,db),11);
 down(hb,WM_LBUTTONDBLCLK,MK_LBUTTON);out=drain(hb);
 CHECK(out.ok&&out.n==1&&event(out.e[0],DOWN,b,1,db)&&kui_pointer_captured(),12);
 up(hb,WM_LBUTTONUP);out=drain(hb);
 CHECK(out.ok&&out.n==1&&event(out.e[0],POINTER_DOUBLE_CLICK,b,1,db)&&!kui_pointer_captured()&&!GetUpdateRect(hb,NULL,FALSE),13);
 // Without a prior eligible click, a DBLCLK message is only a normal press.
 down(hb,WM_LBUTTONDBLCLK,MK_LBUTTON);up(hb,WM_LBUTTONUP);out=drain(hb);
 CHECK(out.ok&&out.n==2&&out.e[0].kind==DOWN&&out.e[1].kind==CLICK,14);
 reset(hb);pair(hb,WM_MBUTTONDOWN,WM_MBUTTONDBLCLK,WM_MBUTTONUP,MK_MBUTTON);out=drain(hb);
 CHECK(kinds(out,DOWN,UP,DOWN,POINTER_DOUBLE_CLICK)&&event(out.e[1],UP,b,2,db)&&event(out.e[3],POINTER_DOUBLE_CLICK,b,2,db),15);
 reset(hb);pair(hb,WM_RBUTTONDOWN,WM_RBUTTONDBLCLK,WM_RBUTTONUP,MK_RBUTTON);out=drain(hb);
 CHECK(kinds(out,DOWN,UP,DOWN,POINTER_DOUBLE_CLICK)&&event(out.e[3],POINTER_DOUBLE_CLICK,b,3,db),16);
 // Same HWND, two ordinary downs (not a native double) never produce POINTER_DOUBLE_CLICK.
 pair(hb,WM_LBUTTONDOWN,WM_LBUTTONDOWN,WM_LBUTTONUP,MK_LBUTTON);out=drain(hb);CHECK(kinds(out,DOWN,CLICK,DOWN,CLICK),17);
 // First drag moves beyond the system drag threshold, then returns to its
 // origin. A following DBLCLK must not promote it to a double click.
 reset(hb);int dx=GetSystemMetricsForDpi(SM_CXDRAG,(UINT)db)+10;
 down(hb,WM_LBUTTONDOWN,MK_LBUTTON);mouse(hb,WM_MOUSEMOVE,MK_LBUTTON,25+dx,35);mouse(hb,WM_MOUSEMOVE,MK_LBUTTON,25,35);up(hb,WM_LBUTTONUP);
 down(hb,WM_LBUTTONDBLCLK,MK_LBUTTON);up(hb,WM_LBUTTONUP);out=drain(hb);
 CHECK(out.ok&&out.n==6&&out.e[0].kind==DOWN&&out.e[1].kind==MOVE&&out.e[2].kind==MOVE&&out.e[3].kind==CLICK&&out.e[4].kind==DOWN&&out.e[5].kind==CLICK,18);
 // Second press can become a drag; recognition waits for release, not DBLCLK down.
 reset(hb);down(hb,WM_LBUTTONDOWN,MK_LBUTTON);up(hb,WM_LBUTTONUP);down(hb,WM_LBUTTONDBLCLK,MK_LBUTTON);mouse(hb,WM_MOUSEMOVE,MK_LBUTTON,25+dx,35);mouse(hb,WM_MOUSEMOVE,MK_LBUTTON,25,35);up(hb,WM_LBUTTONUP);
 out=drain(hb);CHECK(out.ok&&out.n==6&&out.e[1].kind==CLICK&&out.e[2].kind==DOWN&&out.e[3].kind==MOVE&&out.e[4].kind==MOVE&&out.e[5].kind==CLICK&&!kui_pointer_captured(),19);
 // Release outside without a preceding move is not a double; nor is a drag
 // out of the client and back even if only a few physical pixels moved.
 reset(hb);down(hb,WM_LBUTTONDOWN,MK_LBUTTON);up(hb,WM_LBUTTONUP);down(hb,WM_LBUTTONDBLCLK,MK_LBUTTON);mouse(hb,WM_LBUTTONUP,0,-5,35);
 out=drain(hb);CHECK(kinds(out,DOWN,CLICK,DOWN,CLICK)&&!kui_pointer_captured(),20);
 reset(hb);mouse(hb,WM_LBUTTONDOWN,MK_LBUTTON,1,35);mouse(hb,WM_MOUSEMOVE,MK_LBUTTON,-1,35);mouse(hb,WM_MOUSEMOVE,MK_LBUTTON,1,35);mouse(hb,WM_LBUTTONUP,0,1,35);mouse(hb,WM_LBUTTONDBLCLK,MK_LBUTTON,1,35);mouse(hb,WM_LBUTTONUP,0,1,35);
 out=drain(hb);CHECK(out.ok&&out.n==6&&out.e[3].kind==CLICK&&out.e[5].kind==CLICK,21);
 // Cancel either press, or lose focus between clicks. Never emit POINTER_DOUBLE_CLICK.
 reset(hb);down(hb,WM_LBUTTONDOWN,MK_LBUTTON);reset(hb);down(hb,WM_LBUTTONDBLCLK,MK_LBUTTON);up(hb,WM_LBUTTONUP);
 out=drain(hb);CHECK(kinds(out,DOWN,CANCEL,DOWN,CLICK),22);
 reset(hb);down(hb,WM_LBUTTONDOWN,MK_LBUTTON);up(hb,WM_LBUTTONUP);down(hb,WM_LBUTTONDBLCLK,MK_LBUTTON);reset(hb);
 out=drain(hb);CHECK(kinds(out,DOWN,CLICK,DOWN,CANCEL)&&!kui_pointer_captured(),23);
 reset(hb);down(hb,WM_LBUTTONDOWN,MK_LBUTTON);up(hb,WM_LBUTTONUP);SendMessageW(hb,WM_KILLFOCUS,0,0);down(hb,WM_LBUTTONDBLCLK,MK_LBUTTON);up(hb,WM_LBUTTONUP);
 out=drain(hb);CHECK(kinds(out,DOWN,CLICK,DOWN,CLICK),24);
 reset(hb);down(hb,WM_LBUTTONDOWN,MK_LBUTTON);up(hb,WM_LBUTTONUP);ShowWindow(hb,SW_HIDE);ShowWindow(hb,SW_SHOWNOACTIVATE);UpdateWindow(hb);down(hb,WM_LBUTTONDBLCLK,MK_LBUTTON);up(hb,WM_LBUTTONUP);
 out=drain(ha);CHECK(kinds(out,DOWN,CLICK,DOWN,CLICK),25);
 // Multiwindow opt-ins and histories are independent.
 CHECK(kui_window_double_click(a,1),26);reset(ha);reset(hb);down(ha,WM_LBUTTONDOWN,MK_LBUTTON);up(ha,WM_LBUTTONUP);down(hb,WM_LBUTTONDBLCLK,MK_LBUTTON);up(hb,WM_LBUTTONUP);
 out=drain(hb);CHECK(kinds(out,DOWN,CLICK,DOWN,CLICK)&&out.e[1].window==a&&out.e[3].window==b,27);
 reset(ha);pair(ha,WM_LBUTTONDOWN,WM_LBUTTONDBLCLK,WM_LBUTTONUP,MK_LBUTTON);out=drain(ha);
 CHECK(kinds(out,DOWN,CLICK,DOWN,POINTER_DOUBLE_CLICK)&&event(out.e[3],POINTER_DOUBLE_CLICK,a,1,da),28);
 reset(hb);down(hb,WM_LBUTTONDOWN,MK_LBUTTON);up(hb,WM_LBUTTONUP);CHECK(kui_window_double_click(b,0),29);down(hb,WM_LBUTTONDBLCLK,MK_LBUTTON);up(hb,WM_LBUTTONUP);
 out=drain(hb);CHECK(kinds(out,DOWN,CLICK,DOWN,CLICK),30);
 // Mid-press enable/disable does not invent a valid first or second press.
 down(hb,WM_LBUTTONDOWN,MK_LBUTTON);CHECK(kui_window_double_click(b,1),31);up(hb,WM_LBUTTONUP);down(hb,WM_LBUTTONDBLCLK,MK_LBUTTON);up(hb,WM_LBUTTONUP);
 out=drain(hb);CHECK(kinds(out,DOWN,CLICK,DOWN,CLICK),32);
 reset(hb);down(hb,WM_LBUTTONDOWN,MK_LBUTTON);up(hb,WM_LBUTTONUP);down(hb,WM_LBUTTONDBLCLK,MK_LBUTTON);CHECK(kui_window_double_click(b,0),33);up(hb,WM_LBUTTONUP);
 out=drain(hb);CHECK(kinds(out,DOWN,CLICK,DOWN,CLICK),34);
 CHECK(kui_window_double_click(b,1),35);reset(hb);up(hb,WM_LBUTTONUP);down(hb,WM_LBUTTONDBLCLK,MK_LBUTTON);up(hb,WM_LBUTTONUP);
 out=drain(hb);CHECK(out.ok&&out.n==3&&out.e[0].kind==CLICK&&out.e[1].kind==DOWN&&out.e[2].kind==CLICK,36);
 // The original hover opt-in still resumes after an exclusive double release.
 CHECK(kui_window_pointer_hover(b,1),37);reset(hb);down(hb,WM_LBUTTONDOWN,MK_LBUTTON);up(hb,WM_LBUTTONUP);out=drain(hb);
 CHECK(out.ok&&out.n==3&&out.e[0].kind==DOWN&&out.e[1].kind==CLICK&&out.e[2].kind==19,38);
 down(hb,WM_LBUTTONDBLCLK,MK_LBUTTON);up(hb,WM_LBUTTONUP);out=drain(hb);
 CHECK(out.ok&&out.n==4&&out.e[0].kind==20&&out.e[1].kind==DOWN&&out.e[2].kind==POINTER_DOUBLE_CLICK&&out.e[3].kind==19,39);
 CHECK(kui_window_pointer_hover(b,0)&&kui_window_close(b)&&!kui_window_double_click(b,1),40);
 out=drain(ha);CHECK(out.ok&&out.n==1&&out.e[0].kind==CLOSED,41);
 printf("Double click: native CS_DBLCLKS, DIP %.0f/%.0f, system drag threshold %dpx; legacy, 3 buttons, exclusive release, drag, cancel, focus/hide, multiwindow, enable/disable and hover passed\n",da,db,dx-10);result=0;
done:kui_close();return result;
}
