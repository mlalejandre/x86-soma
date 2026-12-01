#ifndef SOMA_RED_GUI_H
#define SOMA_RED_GUI_H
/* SOMA_437_RED: ventana Red (mapa de la red local, ficha y lista de equipos). Ver red.h */
#include <stdint.h>
void red_gui_init(void);
void red_gui_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focused);
int  red_gui_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h);   /* 2 = se abrio otra ventana */
int  red_gui_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held);
int  red_gui_key(char c);
int  red_gui_tick(void);
int  red_gui_clip_op(int op);
uint32_t red_gui_version(void);
#endif
