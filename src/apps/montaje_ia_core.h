/* SOMA_629_MONTAJE_IA: el montaje automatico ("SOMA, haz un montaje con los videos de ayer"). Puro (tests/test_montaje_629.c):
 *   mj_ia_entiende  lo que se pide, en castellano: cuando (hoy, ayer, esta semana, el 5 de diciembre...), cuanto (30 segundos, un
 *                   minuto...), el estilo (dinamico, tranquilo, de cine, antiguo, en blanco y negro, alegre), el formato (vertical
 *                   para TikTok o Shorts, cuadrado), la musica (con o sin, o "con la cancion X"), un titulo y si hay que exportarlo
 *   mj_ia_puntua    que tal es un fotograma: exposicion, contraste, nitidez y movimiento respecto al anterior (0..1000)
 *   mj_ia_ritmo     el pulso de una musica a partir de su envolvente (un pico cada 512 muestras a 48 kHz): ppm y fase
 *   mj_ia_elige     que trozos usar: los mejores de cada video (por la nota de sus fotogramas) y las fotos, en orden, hasta la duracion
 *                   pedida, con cortes que caen en el pulso de la musica
 *   mj_ia_monta     el proyecto: formato, clips, transiciones y filtro segun el estilo, titulo y musica */
#ifndef SOMA_MONTAJE_IA_CORE_H
#define SOMA_MONTAJE_IA_CORE_H
#include <stdint.h>
#include "montaje_core.h"

enum { MJ_IA_TODO = 0, MJ_IA_HOY, MJ_IA_AYER, MJ_IA_DIAS, MJ_IA_SEMANA, MJ_IA_MES, MJ_IA_FECHA };
enum { MJ_IA_AUTO = 0, MJ_IA_DINAMICO, MJ_IA_TRANQUILO, MJ_IA_CINE, MJ_IA_ANTIGUO, MJ_IA_BN, MJ_IA_VIVO, MJ_IA_N };
struct mj_ia_pide {
    int cuando;                        /* MJ_IA_TODO... */
    uint32_t dias;                     /* MJ_IA_DIAS: hace tantos dias (anteayer = 2) */
    uint16_t anio; uint8_t mes, dia;   /* MJ_IA_FECHA (anio 0 = el ultimo que haya pasado) */
    uint32_t dur_ms;                   /* 0 = la que salga (hasta un minuto) */
    int estilo;                        /* MJ_IA_* */
    int formato;                       /* 0 horizontal, 1 vertical, 2 cuadrado */
    int musica;                        /* -1 si la hay, 0 sin, 1 con */
    char cancion[64];                  /* "con la cancion X": un trozo del nombre del archivo */
    int solo;                          /* 0 videos y fotos, 1 solo videos, 2 solo fotos */
    int exporta;                       /* 1 = exportarlo al terminar */
    char titulo[MJ_TITULO];            /* "" = el que toque (Ayer, Hoy, 5 de diciembre...) */
};
int  mj_ia_entiende(const char *frase, struct mj_ia_pide *p);    /* 1 = es una peticion de montaje (siempre rellena p) */
const char *mj_ia_nombre_estilo(int e);

/* ---- analisis */
struct mj_ia_nota { uint32_t expo, contraste, nitidez, mov, total; };
/* px: XRGB w x h; prev: el fotograma anterior (0 = no hay) */
void mj_ia_puntua(const uint32_t *px, const uint32_t *prev, uint32_t w, uint32_t h, struct mj_ia_nota *n);
/* env: un pico (0..255) cada 512 muestras a 48 kHz. Devuelve los ppm * 10 (0 = no se nota el pulso) y la fase del primer golpe (ms) */
uint32_t mj_ia_ritmo(const uint8_t *env, uint32_t n, uint32_t *fase_ms);

/* ---- plan */
#define MJ_IA_NOTAS 240
struct mj_ia_medio {
    const char *ruta; int tipo;        /* MJ_VIDEO o MJ_FOTO */
    uint64_t fecha;                    /* para ordenar (cualquier numero creciente con el tiempo) */
    uint32_t dur_ms;                   /* videos */
    uint32_t paso_ms, nn;              /* la nota de un fotograma cada paso_ms (videos) */
    uint16_t nota[MJ_IA_NOTAS];
    uint16_t nota_foto;                /* fotos */
};
struct mj_ia_trozo { uint32_t medio, ent, sal; };   /* video: [ent, sal); foto: sal = cuanto dura */
/* elige hasta max trozos; beat_ms = periodo del pulso (0 = sin musica) */
uint32_t mj_ia_elige(const struct mj_ia_medio *m, uint32_t nm, const struct mj_ia_pide *p, uint32_t beat_ms, struct mj_ia_trozo *t, uint32_t max);
/* el proyecto (lo borra y lo rellena). musica: ruta o 0; musica_ms su duracion */
void mj_ia_monta(struct mj_proy *pr, const struct mj_ia_medio *m, const struct mj_ia_trozo *t, uint32_t nt, const struct mj_ia_pide *p,
                 const char *nombre, const char *musica, uint32_t musica_ms);
#endif
