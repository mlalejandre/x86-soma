/* SOMA_1408_NEOGEO_PROYECTO: una carpeta de proyecto de Neo Geo. Puro (memoria y archivos, de deco.h); en x86_64 corre en decosvc (ring 3).
 *   proyecto.txt         nombre, autor, anio, numero, genero y el archivo de codigo principal
 *   codigo/ sonido/ graficos/ ...   como quiera quien lo hace: lo dice el codigo (docs/NEOGEO_ENSAMBLADOR.md)
 *   salida/juego.neo     el cartucho, con el programa en el orden de bytes de los .neo (las palabras al reves, como los volcados de MAME)
 *   salida/informe.txt   cuanto ocupa de cada cosa y los avisos;  simbolos.txt y lineas.txt, para depurar
 *   salida/errores.txt   si no se pudo montar, todos los errores
 *   salida/chips/        al exportar: un archivo por chip, como los guarda MAME */
#ifndef SOMA_NEO_PROY_H
#define SOMA_NEO_PROY_H
#include "deco.h"
#define NEO_PROY_NEO "salida/juego.neo"
/* una plantilla (la primera, si es 0 o ""), en una carpeta que aun no tenga proyecto */
static inline const char *neo_proy_plantilla(int i) { static const char *const P[] = { "plataformas", "naves", "vacio", "ensamblador", "aventura", "lucha", "puzle", "calibra" }; return i >= 0 && i < 8 ? P[i] : 0; }   /* SOMA_1420_NEOGEO_AVENTURA. La ultima, SOMA_1421_NEOGEO_CALIBRA, no sale en la ventana */
int neo_proy_nuevo(const struct deco_es *es, const char *nombre, const char *plantilla, struct deco_res *r, char *err, uint32_t cap);
/* monta; con chips, tambien salida/chips. 0 bien o DECO_E_* (err: el primer error). En r: instrucciones, rom_tam (el .neo), bytes (de el, los
 * usados), rom_nombre (NEO_PROY_NEO) y cambios (cuantos avisos) */
int neo_proy_monta(const struct deco_es *es, int chips, struct deco_res *r, char *err, uint32_t cap);
#endif
