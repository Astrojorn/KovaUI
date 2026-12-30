#ifndef KOVAUI_NATIVE_H
#define KOVAUI_NATIVE_H
#include <stdint.h>
#include <stddef.h>
typedef struct KuiEvent { int32_t kind; float x,y,width,height; int32_t value; uint32_t mods; } KuiEvent;
int32_t kui_open(const char *title, int32_t width, int32_t height);
void kui_close(void);
KuiEvent kui_next(void);
void kui_invalidate(void);
int32_t kui_title(const char *title);
int32_t kui_begin(uint32_t rgb);
int32_t kui_end(void);
void kui_fill(float x,float y,float w,float h,float radius,uint32_t rgb);
void kui_label(const uint8_t *bytes, size_t len,float x,float y,float w,float h,float size,uint32_t rgb,int32_t bold);
void kui_clip(float x,float y,float w,float h);
void kui_unclip(void);
int32_t kui_frames(void);
#endif
