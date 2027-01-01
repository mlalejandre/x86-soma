/* SOMA_813_MODELADO_3D: la vista 3D de Modelado 3D, dibujada por programa (sin GPU ni coma flotante) en un bufer propio que la
 * ventana copia a la pantalla. Logica pura: se prueba en el anfitrion (tests/test_m3d_813.c).
 *  - camara que orbita alrededor de un punto (giro y altura en grados, distancia en mm), en perspectiva;
 *  - triangulos recortados contra el plano cercano, z-buffer con 1/z, caras traseras fuera (las primitivas son cerradas; los planos
 *    y las mallas importadas se ven por las dos caras), sombreado plano con una luz fija y otra desde la camara;
 *  - la rejilla del suelo (cada metro y, de cerca, cada 10 cm) con los ejes X (rojo) e Y (verde), tapada por los objetos;
 *  - el objeto elegido con un contorno naranja (como Blender), el modo alambre y una cruz de ejes en la esquina;
 *  - un bufer de identificadores: que objeto hay en cada pixel (para elegir con el raton). */
#ifndef SOMA_M3D_VISTA_H
#define SOMA_M3D_VISTA_H
#include <stdint.h>
#include "m3d.h"

struct m3d_cam {
    int giro;                   /* grados alrededor de Z (0: mirando hacia +Y, la vista de frente) */
    int altura;                 /* grados sobre el horizonte (90: desde arriba) */
    int32_t dist;               /* mm del ojo al punto */
    int32_t centro[3];          /* mm: el punto que se mira */
};
struct m3d_vista {
    uint32_t *px;               /* 0x00RRGGBB */
    uint32_t *z;                /* 1/z (0 = nada) */
    uint16_t *id;               /* objeto + 1 (0 = nada) */
    int ancho, alto, cap;       /* cap: pixeles reservados */
    uint32_t tris;              /* triangulos dibujados la ultima vez */
};
#define M3D_V_SOLIDO   0
#define M3D_V_ALAMBRE  1

void m3d_cam_inicial(struct m3d_cam *C);
void m3d_cam_encuadra(struct m3d_cam *C, const struct m3d_escena *E);   /* que se vea todo */
void m3d_cam_orbita(struct m3d_cam *C, int dgiro, int daltura);
void m3d_cam_acerca(struct m3d_cam *C, int pasos);                      /* > 0 acerca, < 0 aleja (rueda) */
void m3d_cam_desplaza(struct m3d_cam *C, int dx, int dy, int alto_px);  /* arrastrar la vista dx, dy pixeles */
/* el vector de la pantalla (derecha, arriba) en el mundo, Q16: para mover objetos con el raton */
void m3d_cam_ejes(const struct m3d_cam *C, int32_t der[3], int32_t arriba[3], int32_t fondo[3]);

int  m3d_vista_tam(struct m3d_vista *V, int ancho, int alto);           /* 0 bien (reserva si hace falta) */
void m3d_vista_libera(struct m3d_vista *V);
/* SOMA_1626_MODELADO_RAPIDO: para pintar en varios nucleos. Llama a f(parte, de, arg) con parte de 0 a de - 1 y vuelve cuando han acabado todas. 0 (como
 * empieza): todo en este hilo */
extern void (*m3d_reparte)(void (*f)(int parte, int de, void *arg), void *arg);
/* dibuja la escena. sel: el objeto elegido (-1 ninguno) */
void m3d_vista_pinta(struct m3d_vista *V, const struct m3d_escena *E, const struct m3d_cam *C, int sel, int modo);
int  m3d_vista_objeto(const struct m3d_vista *V, int x, int y);         /* el objeto en ese pixel o -1 */
/* milimetros por pixel (Q16) a la profundidad de p: para que un objeto arrastrado siga al raton */
int64_t m3d_vista_mm_px(const struct m3d_vista *V, const struct m3d_cam *C, const int32_t p[3]);
/* un punto del mundo en la pantalla (pixeles de la vista). 0 si queda detras de la camara */
int  m3d_vista_proyecta(const struct m3d_vista *V, const struct m3d_cam *C, const int32_t p[3], int *sx, int *sy);
#endif
