#ifndef SOMA_TERM_UI_H
#define SOMA_TERM_UI_H

#include <stdint.h>

/* SOMA_PARCHE_024_TERM: interfaz del emulador de terminal de la GUI: desplazamiento con barra, seleccion con el raton,
 * portapapeles, menu contextual, barra de herramientas, zoom del texto y paleta de simbolos. El estado de la edicion de la
 * linea de ordenes sigue en la GUI (buf/len/cur); aqui solo se lee y se modifica a traves de struct term_edit. */
struct term_edit { char *buf; uint32_t *len; uint32_t *cur; uint32_t cap; };

/* SOMA_203_INSTANCIAS: contexto de salida de cada terminal. */
int term_ui_select(int slot); /* 0 por defecto; 1..15 sesiones independientes */
void term_ui_drop(int slot);

void term_ui_init(void);                          /* vacia el historial visible y activa los valores por defecto */
void term_print(const char *raw_line);
void term_set_sugerencia(const char *s, int intro);        /* SOMA_648_AYUDA: sugerencia atenuada en la linea vacia ("" la quita) */
const char *term_sugerencia(int *intro);
void term_set_carpeta(const char *c);
void term_set_estado(const char *e);
void term_set_estado_en(int slot, const char *e);   /* SOMA_679_PESTANAS_VIVAS: el de una sesion ("" lo quita) */
void term_ui_foco(int f);         /* SOMA_681_QUIETA: 0 = la Terminal no esta delante: el cursor no parpadea (no se repinta) */
void term_cursor_vivo(void);      /* SOMA_681_QUIETA: se ha pulsado una tecla en la Terminal: vuelve a parpadear */
void term_menu_abre(char (*ops)[64], int n, const char *(*desc)(const char *op));   /* SOMA_658_MENU */
int  term_menu_activo(void);
void term_menu_cierra(void);
void term_menu_mueve(int d);
const char *term_menu_elegido(void);
int  term_busca(const char *q, int siguiente, int *total, int *cual);   /* SOMA_670_BUSCAR */
void term_busca_fin(void);
void term_busca_barra(const char *t);   /* el texto de la barra de abajo mientras se busca */
void term_set_abrir_fn(int (*fn)(const char *palabra));   /* SOMA_661_CLIC: doble clic en la salida; 1 = lo ha abierto */
void term_pagina_marca(void);
void term_bloque_fin(int error, uint32_t ms);   /* SOMA_660_BLOQUES: la orden de term_pagina_marca ha terminado */       /* SOMA_652_PAGINA: tras el eco de una orden: si su salida no cabe, se pagina */
int  term_pagina_activa(void);
void term_pagina_cierra(void);
void term_set_cola_fn(const char *(*fn)(const char *linea));   /* SOMA_651_HISTORIAL: la orden del historial que empieza igual */
void term_set_cola_fija(const char *t);
void term_set_color_fn(uint32_t (*fn)(const char *cmd, uint32_t len, char *out, uint32_t cap));   /* SOMA_654_COLOR */
void term_set_pista_fn(const char *(*fn)(const char *linea));                                     /* SOMA_654_COLOR */                         /* SOMA_651_HISTORIAL: texto atenuado tras la linea (Ctrl+R) */
const char *term_cola(const char *cmd, uint32_t len, uint32_t cursor);   /* lo que falta (0 si nada) */                       /* SOMA_649_TERMINAL_VIVA: "SOMA: pensando · 12 s" en la linea vacia */                      /* SOMA_648_AYUDA: la carpeta actual, en el titulo */            /* anade una linea (admite codigos ANSI de color); las largas se parten */
uint32_t term_ui_version(void);                    /* SOMA_547_TERMINAL_QUIETA: cambia cuando puede cambiar lo que se ve */
void term_clear(void);
void term_set_prompt(int slot, const char *p);   /* SOMA_237_PYTHON: prompt propio de la sesion slot (NULL = el de siempre) */
void term_note_input(void);                       /* el usuario ha escrito algo: vuelve al final y quita la seleccion */

void term_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const char *cmd, uint32_t cmd_len, uint32_t cursor_pos, int focused);

/* Eventos de raton (coordenadas de pantalla). Devuelven 1 si hay que redibujar. */
int  term_mouse_down(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, struct term_edit *ed);
int  term_mouse_move(int32_t mx, int32_t my, int left_held);
int  term_mouse_up(int32_t mx, int32_t my);
int  term_mouse_right(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int  term_wheel(int notches);                     /* positivo = hacia arriba */
int  term_key(char c, struct term_edit *ed);      /* teclas propias del terminal; 1 = tratada */
int  term_popup_open(void);                       /* hay un menu o la paleta abierta (Esc lo cierra) */
void term_popup_close(void);

void term_set_debug(int on);                      /* imprime por serie la geometria y las acciones de copiar/pegar (pruebas) */

#endif
