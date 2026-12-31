#ifndef SOMA_MOUSE_H
#define SOMA_MOUSE_H

#include <stdint.h>

enum soma_cursor_id {
    CURSOR_ARROW     = 0,
    CURSOR_CROSSHAIR = 1,
    CURSOR_HAND      = 2,
    CURSOR_RESIZE_H  = 3,    /* PARCHE 085: punteros vectoriales para redimensionar, mover y texto */
    CURSOR_RESIZE_V  = 4,
    CURSOR_RESIZE_NWSE = 5,
    CURSOR_RESIZE_NESW = 6,
    CURSOR_MOVE      = 7,
    CURSOR_TEXT      = 8,
    CURSOR_COUNT     = 9
};

void mouse_init(void);
void mouse_shutdown(void);
int  mouse_poll(int32_t *out_dx, int32_t *out_dy, int *out_left_click);
void mouse_inject_puntos(int32_t dx, int32_t dy, uint8_t buttons, int wheel);   /* SOMA_1611_BANCO_PORTATIL: en puntos de pantalla, sin la velocidad del puntero */
int  mouse_get_speed(void);
int  mouse_set_speed(int pct);   /* SOMA_225_AJUSTES: velocidad del puntero en % (25..300); devuelve la aplicada */
int  mouse_left_held(void);
int  mouse_right_held(void);       /* SOMA_1206_PC_VGA */
void mouse_oculta(int si);         /* SOMA_1206_PC_VGA: sin puntero (lo pinta el programa que hay debajo); mouse_set_cursor lo devuelve */
int  mouse_lectura_frecuente(void);  /* SOMA_561_HILOS_AVISADOS: el trackpad tiene un toque por convertir en clic */
int  mouse_pendiente(void);         /* SOMA_405_ENTRADA_ATENTA: 1 si ha llegado movimiento o un clic sin leer todavia (no lo consume) */
/* SOMA_PARCHE_024_TERM: rueda y boton derecho */
void mouse_inject(int32_t dx, int32_t dy, uint8_t buttons, int wheel);
void mouse_sombra(int32_t *x, int32_t *y);   /* SOMA_816_RATON_PRIMERO: donde quedara el puntero con lo pendiente */
struct tactil_marco;
void mouse_tactil_marco(const struct tactil_marco *f);   /* SOMA_617_TACTIL: un fotograma de la pantalla tactil (seguro desde interrupciones) */
void mouse_tactil_estad(uint32_t *marcos, uint32_t *toques, uint32_t *arrastres, uint32_t *derechos, uint32_t *ruedas);
/* SOMA_910_TACTIL_DESLIZA: desplazar con un dedo. El escritorio dice donde (zona) y recoge los pixeles (positivo: el contenido
 * va a la derecha / hacia abajo, con el dedo) */
void mouse_tactil_zona_pon(int (*zona)(int32_t x, int32_t y));
int  mouse_desliza_take(int32_t *dx, int32_t *dy);   /* 1 si hay algo */
uint32_t mouse_tactil_deslizes(void);
int  mouse_pinza_take(int *fase, int32_t *x, int32_t *y, int32_t *zoom);   /* SOMA_1334_PINZA: 1 si hay un aviso: fase 1 empieza, 2 sigue, 3 acaba; (x, y) entre los dedos; zoom en 1/65536 */
uint32_t mouse_tactil_pinzas(void);
int  mouse_pinza_viva(void);
void mouse_tactil_prueba_pinza(int x, int y, int sep0, int sep1, int pasos, int dx, int dy);
void mouse_tactil_prueba_dedo(int x0, int y0, int x1, int y1, int pasos);
extern int mouse_tactil_on;   /* PARCHE 047: raton USB (x86_64) */
int  mouse_wheel_take(void);        /* muescas acumuladas desde la ultima llamada (positivo = hacia arriba) */
void mouse_rueda_prueba(int32_t fina, int dedos);   /* como si lo hubieran hecho los dedos (escritorio rueda dedos N) */
int  mouse_rueda_toma(int *muescas, int32_t *fina, int *dedos);   /* SOMA_1304_RUEDA: las muescas de una rueda; lo de los dedos, en 1/65536 de muesca; dedos: 1 han tocado, 2 se han levantado */
int  mouse_right_take_click(void);  /* 1 una vez por cada pulsacion del boton derecho */
void mouse_draw_cursor(int32_t mx, int32_t my);
void mouse_erase_cursor(void);
int  point_in_rect(int32_t px, int32_t py, uint32_t rx, uint32_t ry, uint32_t rw, uint32_t rh);

/* Control dinámico de puntero */
int         mouse_set_cursor(int cursor_id);
int         mouse_set_cursor_by_name(const char *name);
int         mouse_get_current_cursor(void);
const char *mouse_get_cursor_name(int cursor_id);
const char *mouse_get_cursor_desc(int cursor_id);
int         mouse_get_cursor_count(void);

#endif
