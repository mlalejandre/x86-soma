#ifndef SOMA_FM_H
#define SOMA_FM_H

#include <stdint.h>

void fm_init(void);
uint32_t fm_version(void);   /* SOMA_551_ARCHIVOS_QUIETOS: cambia cuando puede cambiar lo que se ve */
void fm_render_window(uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h, int show_cursor);
int  fm_handle_click(int32_t mx, int32_t my, uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h, char *out_path, uint32_t max_out);
void fm_handle_key(char c);
void fm_open_folder(const char *folder);
int  fm_abre_ruta(const char *ruta, char *out, uint32_t max);   /* SOMA_771_ESCRITORIO: abrir como con doble clic (2: la imagen, en out) */
void fm_avisa_cambio(const char *carpeta);   /* SOMA_460_COMPRESOR: carpeta con archivos nuevos (0 o "" = cualquiera) */
/* SOMA_PARCHE_028_UI: raton completo (movimiento, rueda, barra, boton derecho); 1 = repintar. fm_escape: 1 = Esc usado */
int  fm_mouse(int32_t mx, int32_t my, uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h, int wheel, int left_held, int right_click);
int  fm_escape(void);
/* SOMA_214_ARCHIVOS: varias ventanas (como notepad_inst_*) */
int  fm_inst_new(void);
void fm_select(int slot);
void fm_inst_drop(int slot);
int  fm_inst_find(const char *path);
const char *fm_inst_name(int slot);
/* SOMA_764_ARRASTRAR: Archivos como destino de lo arrastrado (rutas, una por linea). fm_arr_destino: la carpeta donde caeria
 * (dest) si se soltara en (mx, my) de la ventana `slot`; 1 = se acepta. fm_arr_suelta: lo copia o lo mueve ahi (en segundo plano) */
int  fm_arr_destino(int slot, int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, const char *rutas, uint32_t n, int ctrl,
                    char *dest, uint32_t max);
void fm_arr_suelta(int slot, const char *dest, const char *rutas, uint32_t n, int copia);

int  fm_tactil_px(int32_t mx, int32_t my, uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h);   /* SOMA_910_TACTIL_DESLIZA */
#endif
