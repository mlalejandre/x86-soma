/* SOMA_1411_NEOGEO_ESTUDIO: lo que el estudio de juegos de Neo Geo (neo_est.c) le pide a la aplicacion Consolas (md_app.c, md_estudio.inc): montar
 * un proyecto en el proceso aislado, jugarlo dentro de otra ventana, pararlo, volver atras, repetir lo jugado y cambiar el cartucho sin
 * perder la partida. Las pruebas del anfitrion ponen el suyo. */
#ifndef SOMA_NEO_JUEGO_H
#define SOMA_NEO_JUEGO_H
#include <stdint.h>
#include "ng_medida.h"

struct nj_estado {
    int puesto;                           /* lo que hay en marcha es del estudio */
    int jugando, pausa, cargando, fps, sonido;
    int repite;                           /* esta repitiendo lo que se jugo */
    uint32_t seq;                         /* cambia con cada imagen nueva */
    uint32_t cuadro, primero, ultimo;     /* por donde va, y entre que cuadros se puede mover (60 por segundo) */
    int medida; struct ng_medida med;     /* lo que gasta de la consola */
    int hay_cpu; uint32_t pc, sr, d[8], a[8];
    char aviso[200]; int aviso_mal;       /* lo ultimo que dijo la consola */
};
void nj_estado(struct nj_estado *e);
/* en cada vuelta del escritorio con el estudio delante. mando: 1 si las teclas y el mando son del juego. Devuelve los botones del
 * mando (bits 1 << MF_*) cuando no son del juego */
uint32_t nj_tick(int mando);
/* la imagen, lo mas grande que quepa en ese rectangulo; 1 si la hay. r: donde ha quedado */
int  nj_pinta(int x, int y, int w, int h, int r[4]);

enum { NJ_PAUSA = 1, NJ_SIGUE, NJ_PASO, NJ_REINICIA, NJ_PARA, NJ_IR, NJ_REPITE, NJ_SONIDO, NJ_MIDE };
void nj_orden(int o, uint32_t v);         /* NJ_IR: a ese cuadro, y en pausa; NJ_SONIDO y NJ_MIDE: 0 o 1 */
void nj_abre(const char *neo, int vivo);  /* vivo: el mismo programa con otros datos; sigue por donde iba. Con 2, tambien es otro el sonido (SOMA_1414_NEOGEO_MUSICA) */
/* la memoria del 68000 ($100000-$10FFFF) como estaba la ultima vez que se miro (nj_mira: que se mire). 0 si aun no hay */
void nj_mira(int si);
int  nj_ram(uint8_t *o);
void nj_ram_pon(uint32_t dir, uint32_t v, int bytes);   /* dir desde $100000 */

/* los trabajos, uno cada vez. op 3: proyecto nuevo (nombre, plantilla); 4: montar; 5: y exportar los chips; 6: probarlo solo (neo_prue.h). 1 si empieza */
int  nj_trabaja(int op, const char *carpeta, const char *nombre, const char *plantilla);
struct nj_res { int op, r; char err[300]; uint32_t instrucciones, avisos, tam, ms; };
void nj_cancela(void);
int  nj_trabajo(int *pct, struct nj_res *r);   /* 0 nada; 1 en marcha; 2 acaba de acabar (una sola vez) */
const char *nj_base(void);                /* donde van los proyectos: /usuario/neogeo, o /tmp/neogeo sin la unidad del usuario */
#endif
