/* SOMA_624_MONTAJE_APP: la ventana del editor de video (Montaje), al estilo de iMovie: biblioteca, visor y linea de tiempo. */
#ifndef SOMA_MONTAJE_GUI_H
#define SOMA_MONTAJE_GUI_H
#include <stdint.h>
void montaje_gui_init(void);
void montaje_gui_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focused);
int  montaje_gui_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int  montaje_gui_key(char c);                         /* 0 = Esc sin nada que cerrar (cerrar la ventana) */
int  montaje_gui_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held, int rclick);
int  montaje_gui_tick(void);                          /* 1 = redibujar */
void montaje_gui_parcial(void);                       /* SOMA_949: la proxima vez, si se puede, solo la imagen y el cabezal */
int  montaje_gui_arrastrando(void);
int  montaje_gui_salva(void);                         /* SOMA_953_A_SALVO */
/* SOMA_950_MONTAJE_ARRASTRA: rutas (una por linea) arrastradas desde otra ventana: lo que pasaria al soltarlas en (mx, my) o 0; ya no
 * estan encima; se sueltan */
const char *montaje_gui_encima(const char *d, uint32_t n, int32_t mx, int32_t my);
void montaje_gui_fuera(void);
void montaje_gui_suelta(const char *d, uint32_t n, int32_t mx, int32_t my);
uint32_t montaje_gui_version(void);
int  montaje_gui_ocupada(void);                       /* exportando: no se cierra sin preguntar */
int  montaje_gui_clip_op(int op);
void montaje_gui_cierra(void);                        /* la ventana se ha cerrado: suelta la vista previa */
#endif
