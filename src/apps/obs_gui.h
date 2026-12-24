#ifndef SOMA_OBS_GUI_H
#define SOMA_OBS_GUI_H
/* SOMA_1065_OBS_APP: la ventana del Observatorio: radar, lista, canales, diario, escenas y opciones. Ver obs_srv.h */
#include <stdint.h>
void obs_gui_init(void);
void obs_gui_close(void);
void obs_gui_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focused);
int  obs_gui_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int  obs_gui_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held);
int  obs_gui_key(char c);                       /* 0 = no la usa (Esc: que se cierre la ventana) */
int  obs_gui_tick(void);
int  obs_gui_clip_op(int op);
uint32_t obs_gui_version(void);
#endif
