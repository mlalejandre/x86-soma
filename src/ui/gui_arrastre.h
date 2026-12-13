#ifndef SOMA_GUI_ARRASTRE_H
#define SOMA_GUI_ARRASTRE_H
/* SOMA_764_ARRASTRAR: arrastrar y soltar en todo el escritorio. Una aplicacion empieza el arrastre (al mover el raton con el boton
 * pulsado sobre algo suyo); desde ahi lo lleva el escritorio (gui_arrastre.c): dibuja la tarjeta junto al puntero, pregunta a la
 * ventana que hay debajo si lo acepta (y si copiaria o moveria) y, al soltar, se lo entrega. Soltar donde no se acepta, cancela. */
#include <stdint.h>

#define ARR_RUTAS 1                     /* datos: rutas completas, una por linea (las de BIGFS con el prefijo /big) */
#define ARR_APP   2                     /* SOMA_772_DOCK: un lanzador; datos: el indice en el catalogo de aplicaciones */

/* 0 = empezado. etiqueta: lo que se ve en la tarjeta (un nombre o "3 elementos"); cuantos y es_dir, para el icono */
int  arr_empieza(int tipo, const char *datos, uint32_t n, const char *etiqueta, int cuantos, int es_dir);
int  arr_activo(void);
/* la ventana de la aplicacion `app` (ARR_APP_*) y su instancia `slot` es ahora el destino (para resaltar donde caeria) */
#define ARR_APP_ARCHIVOS 1
int  arr_destino_es(int app, int slot);

/* que hacer al soltar: copiar o mover. Mover dentro del mismo disco; copiar entre discos o desde uno que no se puede cambiar
 * (un USB FAT, los modelos). Ctrl obliga a copiar y Mayus a mover. Puro: se prueba en tests/test_arrastre_764.c */
static inline int arr_copia(int mismo_disco, int origen_escribible, int ctrl, int shift)
{
    if (!origen_escribible) return 1;
    if (ctrl) return 1;
    if (shift) return 0;
    return !mismo_disco;
}

#endif
