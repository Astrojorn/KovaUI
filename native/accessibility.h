#ifndef KUI_ACCESSIBILITY_H
#define KUI_ACCESSIBILITY_H
#include <windows.h>
#include <stdint.h>
#include <stddef.h>
#define KUI_ACCESS_INVOKE (WM_APP+41)
#define KUI_ACCESS_FOCUS (WM_APP+42)
typedef struct AccessibleState AccessibleState;
AccessibleState *access_new(HWND hwnd,uint32_t window_id);
void access_destroy(AccessibleState *s);
void access_begin(AccessibleState *s,uint32_t focused);
int access_add(AccessibleState *s,uint32_t id,int kind,const uint8_t *text,size_t len,float x,float y,float w,float h,int enabled,int checked);
int access_value(AccessibleState *s,uint32_t id,const uint8_t *text,size_t len);
int access_document(AccessibleState *s,uint32_t id,const uint8_t *text,size_t len,const uint8_t *boundary,size_t left,size_t right);
void access_commit(AccessibleState *s);
int access_enabled(AccessibleState *s,uint32_t id,int invoke);
LRESULT access_getobject(AccessibleState *s,WPARAM wp,LPARAM lp);
#endif
