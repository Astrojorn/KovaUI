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
#define KUI_ACCESS_SELECT_REMOVE (WM_APP+46)
#define KUI_ACCESS_MENU_REQUEST (WM_APP+47)
#define KUI_ACCESS_RANGE (WM_APP+48)
typedef struct MenuRequest {uint32_t id,session;int kind;} MenuRequest;
#include "../c.h"
typedef struct AccessibleState AccessibleState;
AccessibleState *access_new(HWND hwnd,uint32_t window_id);
void access_destroy(AccessibleState *s);
void access_begin(AccessibleState *s,uint32_t focused);
int access_add(AccessibleState *s,uint32_t id,int kind,const uint8_t *text,size_t len,float x,float y,float w,float h,int enabled,int checked);
int access_add_list(AccessibleState *s,uint32_t id,uint32_t parent,const uint8_t *text,size_t len,float x,float y,float w,float h,int enabled,int selected,int multiple);
int access_add_menu(AccessibleState *s,uint32_t id,uint32_t parent,uint32_t session,int kind,const uint8_t *text,size_t len,float x,float y,float w,float h,int enabled,int submenu,int expanded);
MenuRequest access_menu_take(AccessibleState *s,uint32_t serial);
int access_add_tab(AccessibleState *s,uint32_t id,uint32_t parent,const uint8_t *text,size_t len,float x,float y,float w,float h,int enabled,int selected);
int access_select_enabled(AccessibleState *s,uint32_t id,int mode);
int access_add_text(AccessibleState *s,uint32_t id,const uint8_t *text,size_t len,float x,float y,float w,float h,int live_setting);
int access_value(AccessibleState *s,uint32_t id,const uint8_t *text,size_t len);
int access_document(AccessibleState *s,uint32_t id,const uint8_t *text,size_t len,const uint8_t *boundary,size_t left,size_t right);
int access_style(AccessibleState *s,uint32_t id,const uint8_t *text,size_t len,const uint8_t *style,size_t style_len);
int access_view(AccessibleState *s,uint32_t id,float x,float y,float w,float h,float size,float scroll_x,float scroll_y,float wrap_width);
void access_rich_mark(AccessibleState *s,uint32_t id);
int access_rich_reuse(AccessibleState *s,uint32_t id,const uint8_t *text,size_t len,size_t caret_count,size_t cell_count,uint64_t key,float x,float y,float w,float h,float scroll_x,float scroll_y,int actions);
int access_rich_geometry(AccessibleState *s,uint32_t id,const uint8_t *text,size_t len,const KuiRichGeometryCaret *carets,size_t caret_count,const KuiRichGeometryCell *cells,size_t cell_count,uint64_t key,float x,float y,float w,float h,float scroll_x,float scroll_y,int actions);
uint32_t access_action_id(AccessibleState *s,uint32_t serial);
KuiTextAction access_take(AccessibleState *s,uint32_t serial,uint32_t id,const uint8_t *text,size_t len);
KuiTextAction access_take_rich(AccessibleState *s,uint32_t serial,uint32_t id,const uint8_t *text,size_t len,uint64_t geometry_key);
int access_add_range(AccessibleState *s,uint32_t id,uint32_t session,uint64_t revision,const uint8_t *text,size_t len,float x,float y,float w,float h,int enabled,int readonly,int32_t lower,int32_t upper,int32_t step,int32_t value);
uint32_t access_range_id(AccessibleState *s,uint32_t serial);
KuiRangeAction access_take_range(AccessibleState *s,uint32_t serial,uint32_t id,uint32_t session,uint64_t revision,int32_t lower,int32_t upper,int32_t step,int32_t value);
void access_commit(AccessibleState *s);
int access_enabled(AccessibleState *s,uint32_t id,int invoke);
LRESULT access_getobject(AccessibleState *s,WPARAM wp,LPARAM lp);
#endif
