#ifndef SOMA_RECORDER_H
#define SOMA_RECORDER_H

#include <stdint.h>

/* SOMA_177_T480S: aplicacion Grabadora (ventana de la GUI). Graba por el microfono (micrec.h), muestra el nivel y la
 * onda en vivo, reproduce, guarda como WAV en /grabaciones del almacen BIGFS y lista/carga/borra las que hay. */
void recorder_init(void);
void recorder_render_window(uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h, int show_cursor);
int  recorder_handle_click(int32_t mx, int32_t my, uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h);
void recorder_handle_key(char c);
uint32_t recorder_version(void);             /* SOMA_555_MEDIOS_QUIETOS: cambia cuando cambia algo que se ve */
int  recorder_tick(void);                    /* 1 = hay que repintar (nivel, tiempo, cambio de estado) */
int  recorder_dialogo(void);                 /* SOMA_930_GRABADORA: 1 = el cuadro de guardar/abrir esta abierto (Esc es suyo) */
int  recorder_mouse(int32_t mx, int32_t my, uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h, int wheel, int held);   /* 1 = repintar */

#endif
