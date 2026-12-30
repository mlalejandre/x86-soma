#ifndef SOMA_BROWSER_H
#define SOMA_BROWSER_H

#include <stdint.h>

void browser_init(void);
uint32_t browser_version(void);   /* SOMA_552_NAVEGADOR_QUIETO: cambia cuando puede cambiar lo que se ve */
int  browser_completa_quiere(int delante); void browser_completa_pon(int si); void browser_completa_sal(void);   /* SOMA_1037 (src/ui/gui_web_completa.c) */
void browser_close(void);   /* SOMA_527_MEMORIA */
void browser_zoom(int dir);  /* SOMA_532_ZOOM: +1 acercar, -1 alejar, 0 al 100 % */
int  browser_zoom_actual(void);
void browser_load_url(const char *url);
void browser_render_window(uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h, int show_cursor);
int  browser_right_click(int32_t mx, int32_t my, uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h);   /* PARCHE 085 */
int  browser_handle_click(int32_t mx, int32_t my, uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h);
void browser_handle_key(char c);
int  browser_is_loading(void);
int  browser_arrancado(void);


/* SOMA_PARCHE_NAVEGADOR: hover, rueda y arrastre de la barra de desplazamiento (opcional; lo llama gui.c) */
int  browser_frame_dirty(uint32_t win_w, uint32_t win_h);   /* SOMA_152_WEB_FLUIDO */
int  browser_hot(void);
int  browser_loading(void);   /* SOMA_190 */
void browser_mouse(int32_t mx, int32_t my, uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h, int wheel, int held);
int  browser_tactil_zona(int32_t mx, int32_t my, uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h);   /* SOMA_910_TACTIL_DESLIZA */
int  browser_pinza(int fase, int32_t mx, int32_t my, int32_t zoom, uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h);   /* SOMA_1334_PINZA: 1 = hecho */
int  browser_pinza_actual(void);   /* por ciento */
int  browser_tactil_desliza(int32_t mx, int32_t my, uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h, int32_t dx, int32_t dy);

#endif
