#ifndef KUI_ACCESSIBILITY_H
#define KUI_ACCESSIBILITY_H
#include <windows.h>
#include <stdint.h>
#include <stddef.h>
#define KUI_ACCESS_INVOKE (WM_APP+41)
#define KUI_ACCESS_FOCUS (WM_APP+42)
#define KUI_ACCESS_TEXT (WM_APP+43)
#define KUI_ACCESS_SELECT (WM_APP+44)
#define KUI_ACCESS_SELECT_ADD (WM_APP+45)
#include "../c.h"
typedef struct AccessibleState AccessibleState;
AccessibleState *access_new(HWND hwnd,uint32_t window_id);
void access_destroy(AccessibleState *s);
void access_begin(AccessibleState *s,uint32_t focused);
int access_add(AccessibleState *s,uint32_t id,int kind,const uint8_t *text,size_t len,float x,float y,float w,float h,int enabled,int checked);
int access_add_tab(AccessibleState *s,uint32_t id,uint32_t parent,const uint8_t *text,size_t len,float x,float y,float w,float h,int enabled,int selected);
int access_select_enabled(AccessibleState *s,uint32_t id,int additive);
int access_add_text(AccessibleState *s,uint32_t id,const uint8_t *text,size_t len,float x,float y,float w,float h,int live_setting);
int access_value(AccessibleState *s,uint32_t id,const uint8_t *text,size_t len);
int access_document(AccessibleState *s,uint32_t id,const uint8_t *text,size_t len,const uint8_t *boundary,size_t left,size_t right);
int access_style(AccessibleState *s,uint32_t id,const uint8_t *text,size_t len,const uint8_t *style,size_t style_len);
int access_view(AccessibleState *s,uint32_t id,float x,float y,float w,float h,float size,float scroll_x,float scroll_y,float wrap_width);
uint32_t access_action_id(AccessibleState *s,uint32_t serial);
KuiTextAction access_take(AccessibleState *s,uint32_t serial,uint32_t id,const uint8_t *text,size_t len);
void access_commit(AccessibleState *s);
int access_enabled(AccessibleState *s,uint32_t id,int invoke);
LRESULT access_getobject(AccessibleState *s,WPARAM wp,LPARAM lp);
#endif
