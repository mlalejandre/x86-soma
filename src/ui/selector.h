/* SOMA_926_SELECTOR: el cuadro de abrir y guardar de todas las aplicaciones. Un modal dentro de la ventana que lo abre (como
 * savedlg): a la izquierda los sitios (Mi unidad, sus carpetas y cada USB), arriba la ruta en migas (cada trozo se pulsa) y el
 * boton de subir, en medio la lista (carpetas primero; solo los archivos que la aplicacion sabe abrir, o todos si se pide) y abajo,
 * al guardar, el nombre; antes de pisar un archivo, pregunta. Todo con el raton, la rueda o el teclado (flechas, Intro, Retroceso
 * para subir, Esc, Tab entre la lista y el nombre, y escribir para buscar).
 *
 * Uso: la aplicacion guarda un struct selector (uno por ventana), lo abre con selector_abre() y, mientras selector_activo(), le pasa
 * el dibujo, los clics, las teclas y la rueda. Cuando clic o tecla devuelven SEL_LISTO, selector_ruta() es lo elegido (ruta
 * completa); con SEL_CANCELADO, nada. En los dos casos el cuadro ya esta cerrado. */
#ifndef SOMA_SELECTOR_H
#define SOMA_SELECTOR_H
#include <stdint.h>
#include "selector_logica.h"

enum { SEL_ABRIR = 0, SEL_GUARDAR = 1, SEL_CARPETA = 2 };   /* SEL_CARPETA: elegir una carpeta (solo se ven carpetas) */
enum { SEL_SIGUE = 0, SEL_LISTO = 1, SEL_CANCELADO = 2, SEL_NADA = 3 };   /* SEL_NADA: el evento no era del cuadro */

#define SEL_LUGARES 12
struct sel_lugar { char nombre[40]; char ruta[64]; int icono; };
struct sel_r { int32_t x, y, w, h; };

struct selector {
    int activo, modo, todos, foco_nombre, carpeta_nueva, confirma;
    char titulo[64];
    char carpeta[SEL_RUTA_MAX];
    char nombre[SEL_NOMBRE_MAX]; uint32_t nlen;          /* lo escrito abajo (al guardar o al crear una carpeta) */
    char nombre_guardado[SEL_NOMBRE_MAX];                 /* el nombre de guardar mientras se escribe el de una carpeta nueva */
    char ext[SEL_EXTS_MAX][12]; int next;
    struct sel_item *it; int n, cap, total;
    int sel, desde;
    char busca[32]; uint64_t busca_t;
    char aviso[112]; int aviso_malo;
    char ruta[SEL_RUTA_MAX];
    uint64_t ult_clic; int ult_i;
    struct sel_lugar lug[SEL_LUGARES]; int nlug;
    /* donde quedo cada cosa al dibujar (para los clics) */
    struct sel_r caja, cerrar, subir, nueva, lugares, lista, campo, todos_r, ok, cancelar, si, no;
    struct sel_r miga[10]; char miga_ruta[10][SEL_RUTA_MAX]; int nmigas;
    int32_t fila_h, caben;
    /* SOMA_930_GRABADORA: se mueve arrastrando la cabecera; off: lo desplazado desde el centro de la ventana */
    int32_t off_x, off_y, arr, arr_mx, arr_my, arr_ox, arr_oy;
    struct sel_r cabecera;
};

/* modo SEL_ABRIR o SEL_GUARDAR; carpeta de partida (0: /usuario/Documentos); nombre propuesto al guardar (0: vacio); exts: las que
 * sabe abrir o guardar la aplicacion, separadas por comas ("txt,md"); la primera es la que se anade al guardar si falta (0: todas) */
void selector_abre(struct selector *s, int modo, const char *titulo, const char *carpeta, const char *nombre, const char *exts);
int  selector_activo(const struct selector *s);
void selector_cierra(struct selector *s);
const char *selector_ruta(const struct selector *s);
/* el dibujo, centrado en el rectangulo de la ventana (x, y, w, h), con el resto oscurecido; (mx, my): el raton, para resaltar */
void selector_dibuja(struct selector *s, int32_t x, int32_t y, int32_t w, int32_t h, int32_t mx, int32_t my);
int  selector_clic(struct selector *s, int32_t mx, int32_t my);
int  selector_tecla(struct selector *s, char c);
int  selector_rueda(struct selector *s, int pasos);      /* pasos > 0: hacia abajo */
/* SOMA_930: el raton con el boton (held) y sin el: si se pulso en la cabecera, el cuadro la sigue; al soltar se queda ahi.
 * 1 = hay que repintar. Las aplicaciones lo llaman desde su funcion de raton (la que recibe los movimientos) */
int  selector_arrastra(struct selector *s, int32_t mx, int32_t my, int held);
/* SOMA_930: contador de cambios de los cuadros, para la version de las ventanas que se guardan en copia */
uint32_t selector_gen(void);
#endif
