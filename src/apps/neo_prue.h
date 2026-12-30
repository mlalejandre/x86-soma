/* SOMA_1417_NEOGEO_PRUEBAS: probar un juego del estudio sin nadie delante. El explorador monta el juego con el robot de motor/juego.ns y lo juega a
 * toda velocidad en el emulador: guarda por donde va, prueba botones y vuelve a los sitios que mas prometen. Dice que niveles se pueden pasar,
 * cuanto se tarda, donde se muere y donde va lento, y deja la partida que lo consigue en pruebas/NIVEL.txt. Tambien repite las que ya
 * hubiera, para ver si siguen valiendo. Puro, como neo_ens.c */
#ifndef SOMA_NEO_PRUE_H
#define SOMA_NEO_PRUE_H
#include "deco_int.h"
/* que: lo que hay que probar, de salida/prueba_que.txt: "nivel NOMBRE" (los que haga falta; si no hay ninguno, todos) y "segundos N" (de juego que
 * se gastan como mucho en cada uno). Escribe salida/pruebas.txt. 0 bien */
/* un trabajo de los del estudio: 4 montar, 5 y exportar los chips, 6 probarlo */
int neo_proy_hace(int op, const struct deco_es *es, struct deco_res *r, char *err, uint32_t cap);
int neo_prueba(const struct deco_es *es, struct deco_res *r, char *err, uint32_t cap);
#endif
