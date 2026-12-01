#ifndef SOMA_WIKI_GUI_H
#define SOMA_WIKI_GUI_H
/* SOMA_438_WIKIPEDIA: la ventana Wikipedia (ver wiki.h) */
#include <stdint.h>
void wiki_gui_init(void);
void wiki_gui_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focused);
int  wiki_gui_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int  wiki_gui_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held);
int  wiki_gui_key(char c);
int  wiki_gui_tick(void);
int  wiki_gui_clip_op(int op);
uint32_t wiki_gui_version(void);
void wiki_gui_muestra(const char *titulo);        /* abre ese articulo en la ventana */
#endif
