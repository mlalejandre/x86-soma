/* SOMA_1304_RUEDA: el desplazamiento de todas las ventanas. Lo que entra (muescas de una rueda, los dedos en el trackpad) se convierte en un movimiento que avanza un poco en cada
 * cuadro. Parte pura, sin nada del sistema: la usan el escritorio (gui_rueda.c), el navegador y tests/test_rueda_1304.c.
 *
 *  - La rueda: un muelle que no rebota. Arranca suave, frena suave, y si llegan mas muescas antes de acabar la velocidad sigue donde iba: girando seguido, se mueve a velocidad
 *    constante en vez de a tirones.
 *  - Los dedos: lo que se mueven, casi al momento (20 ms, lo justo para que los 80 avisos por segundo del trackpad no se noten en una pantalla que va a 60).
 *  - Al levantar los dedos en marcha: sigue solo y se va parando (tres decimas de constante). Tocar otra vez lo para.
 *
 * Todo en 1/65536 de muesca (RU_M), positivo hacia arriba, como mouse.c. */
#ifndef SOMA_RUEDA_H
#define SOMA_RUEDA_H
#include <stdint.h>
#define RU_M 65536
enum { RU_QUIETA = 0, RU_MUELLE, RU_DEDO, RU_INERCIA };
#define RU_TAU_INERCIA 300
struct rueda {
    int64_t f, v;                       /* lo que falta, y la velocidad por ms, las dos en 1/1024 de RU_M */
    int32_t modo; uint64_t t;           /* t: hasta cuando se ha avanzado */
    int32_t resto;                      /* lo que no llega a una unidad entera, en 1/1024 */
    struct { uint32_t t; int32_t d; } u[16]; uint32_t nu;        /* las ultimas entregas de los dedos: con ellas se sabe a que velocidad iban al levantarlos */
};
static inline int64_t ru_abs(int64_t x) { return x < 0 ? -x : x; }
static inline void rueda_para(struct rueda *r) { r->f = r->v = 0; r->modo = RU_QUIETA; r->resto = 0; r->nu = 0; }
static inline int rueda_viva(const struct rueda *r) { return r->modo != RU_QUIETA; }
static inline void ru_arranca(struct rueda *r, uint64_t ms) { if (r->modo == RU_QUIETA) { r->t = ms; r->v = 0; r->f = 0; } }
/* d en RU_M: muescas de una rueda */
static inline void rueda_gira(struct rueda *r, int64_t d, uint64_t ms)
{
    if (!d) return;
    ru_arranca(r, ms);
    if ((r->f < 0) != (d < 0) || r->modo == RU_INERCIA) { r->f = 0; if ((r->v < 0) != (d < 0)) r->v = 0; }      /* al reves: lo que faltaba ya no se quiere */
    r->f += d * 1024; r->modo = RU_MUELLE;
    const int64_t tope = (int64_t)60 * RU_M * 1024; if (r->f > tope) r->f = tope; else if (r->f < -tope) r->f = -tope;
}
/* los dedos se han movido d */
static inline void rueda_dedo(struct rueda *r, int64_t d, uint64_t ms)
{
    if (!d) return;
    ru_arranca(r, ms);
    if (r->modo != RU_DEDO) { r->f = 0; r->nu = 0; }
    r->f += d * 1024; r->modo = RU_DEDO; r->u[r->nu & 15].t = (uint32_t)ms; r->u[r->nu++ & 15].d = (int32_t)(d > 0x3FFFFFFF ? 0x3FFFFFFF : d < -0x3FFFFFFF ? -0x3FFFFFFF : d);
}
/* los dedos se han levantado: si iban en marcha, sigue solo */
static inline void rueda_suelta(struct rueda *r, uint64_t ms)
{
    if (!r->nu) return;
    int64_t s = 0; uint32_t viejo = 0, k = r->nu < 16 ? r->nu : 16, n = 0; const uint32_t ult = (uint32_t)ms - r->u[(r->nu - 1) & 15].t;
    for (uint32_t i = 1; i <= k; i++) { const uint32_t e = (uint32_t)ms - r->u[(r->nu - i) & 15].t; if (e > 90) break; s += r->u[(r->nu - i) & 15].d; viejo = e; n++; }
    r->nu = 0; if (ult > 45 || n < 3 || viejo - ult < 15) return;             /* se habian parado antes de levantarse, o fue un roce */
    int64_t v = s * 1024 / (int64_t)(viejo - ult + (viejo - ult) / (n - 1));   /* por ms */
    const int64_t min = (int64_t)RU_M * 1024 / 400, max = (int64_t)RU_M * 1024 / 6; if (ru_abs(v) < min) return;      /* menos de dos muescas y media por segundo: se queda donde esta */
    if (v > max) v = max; else if (v < -max) v = -max;
    ru_arranca(r, ms); r->f += v * RU_TAU_INERCIA; r->v = v; r->modo = RU_INERCIA;
}
/* avanza hasta ms y da lo que hay que mover, en RU_M. 0 con rueda_viva: aun no llega a nada */
static inline int32_t rueda_avanza(struct rueda *r, uint64_t ms)
{
    if (r->modo == RU_QUIETA) return 0;
    uint64_t dt = ms > r->t ? ms - r->t : 0; if (dt > 60) dt = 60;      /* un cuadro que se ha retrasado mucho no da un salto entero */
    r->t = ms; const int64_t f0 = r->f;
    for (; dt; dt--) {
        if (r->modo == RU_MUELLE) { r->v += ((r->f * 943) >> 20) - ((r->v * 61) >> 10); r->f -= r->v; }      /* 0,03 por ms: una muesca, en unas 17 centesimas */
        else if (r->modo == RU_DEDO) { r->v += ((r->f * 10486) >> 20) - ((r->v * 205) >> 10); r->f -= r->v; }      /* el mismo muelle, mas duro: va 20 ms por detras de los dedos */
        else { r->v = r->f / RU_TAU_INERCIA; r->f -= r->v; }
    }
    int64_t d = f0 - r->f + r->resto; const int64_t poco = (int64_t)RU_M * 1024 / 200;
    if (ru_abs(r->f) < poco && ru_abs(r->v) < poco / 8) { d += r->f; r->modo = RU_QUIETA; r->f = r->v = 0; }      /* menos de media centesima de muesca: ya esta */
    const int64_t q = d / 1024; r->resto = r->modo == RU_QUIETA ? 0 : (int32_t)(d - q * 1024);
    return (int32_t)(r->modo == RU_QUIETA ? (d + (d < 0 ? -512 : 512)) / 1024 : q);
}
/* lo mismo para quien lleva la cuenta en puntos (las teclas en el navegador): falta y velocidad en 1/1024 de punto */
static inline int rueda_muelle(int64_t *f, int64_t *v, uint32_t dt)
{
    const int64_t f0 = *f; if (dt > 60) dt = 60;
    for (; dt; dt--) { *v += ((*f * 943) >> 20) - ((*v * 61) >> 10); *f -= *v; }
    if (ru_abs(*f) < 512 && ru_abs(*v) < 64) { *f = 0; *v = 0; }
    return *f != f0 || *f;
}

/* ---- para las ventanas. `wheel` es lo que reciben en su funcion de raton (distinto de cero si hay que moverse, positivo hacia arriba). Cuanto, lo dicen estas:
 *   scroll -= rueda_px(wheel, 60)       60 puntos por muesca, de punto en punto
 *   fila   -= rueda_filas(wheel, 3)     tres filas por muesca, de fila en fila
 * Las de verdad estan en gui_rueda.c. Estas valen donde no esta el escritorio (las pruebas): wheel * k, como siempre. */
#ifdef RUEDA_ESCRITORIO
int rueda_px(int wheel, int k); int rueda_filas(int wheel, int k); int rueda_pasos(int wheel); int gui_rueda_repartida(void);
#else
__attribute__((weak)) int rueda_px(int wheel, int k) { return wheel * k; }
__attribute__((weak)) int rueda_filas(int wheel, int k) { return wheel * k; }
/* rueda_pasos: lo que va de una en una (acercar, pasar de pagina): las muescas que acaban de llegar, sin repartir; con la inercia, ninguna */
__attribute__((weak)) int rueda_pasos(int wheel) { return wheel; }
__attribute__((weak)) int gui_rueda_repartida(void) { return 0; }      /* 1 = esta entrega es un trozo de un movimiento repartido en cuadros */
#endif
#endif
