#ifndef KOVAUI_NATIVE_H
#define KOVAUI_NATIVE_H
#include <stdint.h>
#include <stddef.h>
typedef struct KuiEvent { int32_t kind; float x,y,width,height; int32_t value; uint32_t mods; uint32_t window; } KuiEvent;
uint32_t kui_window_open(const char *title,int32_t width,int32_t height);
uint32_t kui_window_current(void);
typedef struct KuiResourceStats {
    uint64_t windows,targets,bitmaps,images,fonts,layouts,image_cpu_bytes,image_gpu_bytes;
    uint64_t target_creations,target_losses,explicit_resets,minimized_releases,resize_calls,resize_skips,resize_failures,trim_calls;
} KuiResourceStats;
KuiResourceStats kui_resource_stats(void);
int32_t kui_trim_resources(void);
int32_t kui_reset_window_graphics(uint32_t id);
int32_t kui_window_select(uint32_t id);
int32_t kui_window_close(uint32_t id);
int32_t kui_menu_add(const char *group,const char *name,uint32_t command);
void kui_access_begin(uint32_t focused);
int32_t kui_access_add(uint32_t id,int32_t kind,const uint8_t *text,size_t len,float x,float y,float w,float h,int32_t enabled,int32_t checked);
int32_t kui_access_value(uint32_t id,const uint8_t *text,size_t len);
int32_t kui_access_document(uint32_t id,const uint8_t *text,size_t len,const uint8_t *boundary,size_t left,size_t right);
int32_t kui_access_view(uint32_t id,float x,float y,float w,float h,float size,float scroll_x,float scroll_y,float wrap_width);
typedef struct KuiTextAction { int32_t kind; uint32_t left,right; } KuiTextAction;
KuiTextAction kui_access_take(uint32_t serial,uint32_t id,const uint8_t *text,size_t len);
void kui_access_commit(void);
int32_t kui_open(const char *title, int32_t width, int32_t height);
void kui_close(void);
KuiEvent kui_next(void);
void kui_invalidate(void);
int32_t kui_schedule_frame(uint32_t delay_ms);
int32_t kui_cancel_scheduled_frame(void);
int32_t kui_frame_scheduled(void);
int32_t kui_title(const char *title);
int32_t kui_begin(uint32_t rgb);
int32_t kui_end(void);
void kui_fill(float x,float y,float w,float h,float radius,uint32_t rgb);
typedef struct KuiTextCacheStats { uint64_t hits,misses,bypasses,evictions,entries; } KuiTextCacheStats;
KuiTextCacheStats kui_text_cache_stats(void);
int32_t kui_text_cache_enable(int32_t enabled);
int32_t kui_text_cache_clear(void);
void kui_label(const uint8_t *bytes, size_t len,float x,float y,float w,float h,float size,uint32_t rgb,int32_t bold);
void kui_clip(float x,float y,float w,float h);
void kui_unclip(void);
int32_t kui_frames(void);
int32_t kui_read_ime(uint8_t *out,size_t cap);
void kui_ime_focus(int32_t active);
void kui_ime_position(float x,float y,float h);
int32_t kui_clipboard_write(const uint8_t *text,size_t len);
int32_t kui_clipboard_read(uint8_t *out,size_t cap);
typedef struct KuiEditMetrics { float x,y,height,content_height; } KuiEditMetrics;
KuiEditMetrics kui_edit_metrics_width(const uint8_t *text,size_t len,size_t pos,float size,float width);
size_t kui_edit_hit_width(const uint8_t *text,size_t len,float size,float width,float x,float y);
size_t kui_edit_vertical(const uint8_t *text,size_t len,size_t pos,float size,float width,float preferred_x,int32_t down);
void kui_edit_render_width(const uint8_t *text,size_t len,size_t left,size_t right,size_t caret,float x,float y,float w,float h,float scroll,float scroll_y,float size,float wrap_width,uint32_t fg,uint32_t sel,uint32_t cursor,int32_t focused);
KuiEditMetrics kui_edit_metrics(const uint8_t *text,size_t len,size_t pos,float size);
size_t kui_edit_hit_at(const uint8_t *text,size_t len,float size,float x,float y);
void kui_edit_render_at(const uint8_t *text,size_t len,size_t left,size_t right,size_t caret,float x,float y,float w,float h,float scroll,float scroll_y,float size,uint32_t fg,uint32_t sel,uint32_t cursor,int32_t focused);
float kui_edit_caret(const uint8_t *text,size_t len,size_t pos,float size);
size_t kui_edit_hit(const uint8_t *text,size_t len,float size,float x);
void kui_edit_render(const uint8_t *text,size_t len,size_t left,size_t right,size_t caret,float x,float y,float w,float h,float scroll,float size,uint32_t fg,uint32_t sel,uint32_t cursor,int32_t focused);
uint32_t kui_image_rgba(uint32_t w,uint32_t h,const uint8_t *src,size_t len);
uint32_t kui_image_decode(const uint8_t *src,size_t len);
void kui_image_release(uint32_t id);
uint32_t kui_image_width(uint32_t id);
uint32_t kui_image_height(uint32_t id);
size_t kui_image_bytes(void);
int32_t kui_image_draw(uint32_t id,float x,float y,float w,float h);
#endif
