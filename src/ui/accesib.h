#ifndef SOMA_ACCESIB_H
#define SOMA_ACCESIB_H
/* SOMA_601_ACCESIBILIDAD: lector de pantalla, alto contraste (y colores invertidos o grises), lupa y teclas especiales (pegajosas).
 * El tamano del texto de todo el sistema ya estaba (Ajustes > Pantalla) y aqui tambien se puede cambiar.
 *
 * Lector de pantalla: todo el texto que dibuja una ventana pasa por wf_draw o font_draw_string; mientras se lee, esas dos funciones
 * entregan cada palabra con su posicion (acc_texto_hook) y el lector las ordena en lineas. Asi lee cualquier aplicacion, sin que
 * tenga que hacer nada. Control+Alt+L lee la ventana activa; al cambiar de ventana dice su nombre. Esc calla.
 * Ajustes en /etc/accesibilidad.conf. Orden: accesibilidad. */
#include <stdint.h>

struct acc_conf { int filtro; int lupa; int pegajosas; int lector; };   /* filtro: 0 normal 1 contraste 2 invertido 3 grises */
void acc_carga(void);                          /* al arrancar el escritorio */
void acc_conf_de(struct acc_conf *c);
int  acc_pon(const struct acc_conf *c);        /* aplica y guarda */
uint32_t acc_version(void);

/* lector */
void acc_lee_pide(void);                       /* Control+Alt+L: en el proximo fotograma */
int  acc_lee_pendiente(void);
void acc_captura_empieza(int32_t x, int32_t y, int32_t w, int32_t h);
void acc_captura_fin(void);                    /* ordena, lee en voz alta y deja el texto en /tmp/lector.txt */
void acc_titulo_activo(const char *titulo);    /* la ventana activa ha cambiado: dice su nombre */
extern void (*acc_texto_hook)(int32_t x, int32_t y, const char *s, uint32_t n);   /* gui_font.c; 0 = nadie escucha */

int  acc_cmd(const char *args, char *out, uint32_t max);

#endif
