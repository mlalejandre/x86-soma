/* SOMA_633_PRES_VENTANA: la ventana de Presentaciones (el editor, al estilo de Keynote y PowerPoint). */
#ifndef SOMA_PRES_GUI_H
#define SOMA_PRES_GUI_H
#include <stdint.h>
void pres_gui_init(void);
void pres_gui_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focused);
int  pres_gui_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int  pres_gui_key(char c);                        /* 0 = Esc sin nada que cerrar (cerrar la ventana) */
int  pres_gui_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held, int rclick);
int  pres_gui_tick(void);                         /* 1 = redibujar */
uint32_t pres_gui_version(void);
int  pres_gui_clip_op(int op);                    /* Ctrl+C/X/V */
void pres_gui_cierra(void);
#endif
