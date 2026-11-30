#ifndef SOMA_MINERO_GUI_H
#define SOMA_MINERO_GUI_H
/* SOMA_415_MINERO: la ventana de El Minero. A la izquierda los discos del equipo y adonde se puede guardar; a la derecha
 * la carpeta abierta. Se elige, se copia (Ctrl+C), se abre el pendrive o un USB y se pega (Ctrl+V): la copia va en su hilo
 * (minero.c) y aqui se ve como va. Las carpetas se leen en otro hilo para que la ventana no se pare con un disco lento. */
#include <stdint.h>

void minero_gui_init(void);
void minero_gui_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focused);
int  minero_gui_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int  minero_gui_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held, int rclick);
int  minero_gui_key(char c);                  /* 1 = la ha usado (Esc sin nada abierto: 0, cierra la ventana) */
int  minero_gui_clip_op(int op);              /* Ctrl+C copia lo elegido, Ctrl+V lo pega aqui */
int  minero_gui_tick(void);                   /* 1 = hay que repintar (carpeta leida, progreso de la copia) */
uint32_t minero_gui_version(void);
#endif
