/* SOMA_945_DOCKS_SUAVES: la animacion de las solapas de la barra y del dock (src/ui/horizonte_geom.h: hz_anim_frac, hz_anim_dur).
 * Lo que se comprueba es lo que se ve: que al darse la vuelta a medio camino (el raton llega al borde, se va y vuelve) la solapa
 * sigue desde donde estaba, sin saltos, y que tarda lo que le queda del recorrido. El suavizado es el de los cajones
 * (hz_cj_suave, gui_horizonte.c), copiado aqui tal cual. */
#include <stdio.h>
#include <stdlib.h>
#include "../src/ui/horizonte_geom.h"

static int fallos, n;
#define CK(c, ...) do { n++; if (!(c)) { fallos++; if (fallos < 30) { printf("  FALLO: "); printf(__VA_ARGS__); printf("\n"); } } } while (0)

static int32_t suave(uint64_t t, uint32_t dur)                 /* = hz_cj_suave */
{
    if (t >= dur) return 1024;
    int64_t q = 1024 - (int64_t)t * 1024 / dur;
    return (int32_t)(1024 - q * q / 1024 * q / 1024);
}
/* una solapa como en gui_horizonte.c / gui_dock.c: obj, desde, dur, inicio */
struct pieza { int obj, desde; uint32_t dur; uint64_t t0; };
static int fraccion(struct pieza *p, uint64_t t)
{
    if (!p->t0) return p->obj ? 1024 : 0;
    uint64_t d = t - p->t0;
    if (d >= p->dur) { p->t0 = 0; return p->obj ? 1024 : 0; }
    return hz_anim_frac(p->desde, p->obj ? 1024 : 0, suave(d, p->dur));
}
static void cambia(struct pieza *p, int v, uint64_t t)
{
    if (v == p->obj) return;
    int de = fraccion(p, t);
    p->obj = v; p->desde = de; p->dur = hz_anim_dur(180u, de, v ? 1024 : 0); p->t0 = t;
}

int main(void)
{
    /* los extremos y el sentido */
    for (int de = 0; de <= 1024; de += 64)
        for (int a = 0; a <= 1024; a += 1024) {
            CK(hz_anim_frac(de, a, 0) == de, "empieza donde estaba (%d)", de);
            CK(hz_anim_frac(de, a, 1024) == a, "acaba en el destino");
            int prev = de;
            for (int e = 0; e <= 1024; e += 16) {
                int f = hz_anim_frac(de, a, e);
                CK(f >= 0 && f <= 1024, "dentro de 0..1024");
                CK(a >= de ? f >= prev : f <= prev, "siempre hacia el destino");
                prev = f;
            }
        }
    CK(hz_anim_dur(180, 0, 1024) == 180 && hz_anim_dur(180, 1024, 0) == 180, "el recorrido entero dura lo de siempre");
    CK(hz_anim_dur(180, 512, 1024) == 90, "medio recorrido, media duracion");
    CK(hz_anim_dur(180, 1000, 1024) == 40, "como minimo 40 ms");
    /* darse la vuelta a medio camino, en cualquier momento: el siguiente fotograma esta al lado del anterior (sin saltos) */
    for (uint64_t giro = 1; giro < 180; giro += 7)
        for (int sentido = 0; sentido < 2; ++sentido) {
            struct pieza p = { sentido, sentido ? 1024 : 0, 0, 0 };
            uint64_t t = 1000;
            cambia(&p, !sentido, t);                               /* empieza a salir (o a meterse) */
            int ant = fraccion(&p, t), maxsalto = 0;
            for (uint64_t k = 1; k <= 400; ++k) {                  /* fotogramas de 1 ms */
                if (k == giro) cambia(&p, sentido, t + k);         /* y a medio camino se da la vuelta */
                int f = fraccion(&p, t + k);
                int s = f > ant ? f - ant : ant - f;
                if (s > maxsalto) maxsalto = s;
                ant = f;
            }
            CK(maxsalto <= 64, "sin saltos al darse la vuelta (giro %llu ms, salto %d/1024)", (unsigned long long)giro, maxsalto);
            CK(ant == (sentido ? 1024 : 0), "acaba donde tiene que estar");
        }
    /* la logica de antes (vuelta a empezar desde 0 o 1024) si saltaba: la prueba lo veria */
    {
        int de = 1024 - suave(20, 180);                            /* empezando a meterse */
        int antes = suave(0, 180);                                 /* y al darse la vuelta, de golpe escondida */
        CK(de - antes > 500, "antes, a medio camino, el salto era de %d/1024", de - antes);
    }
    /* quedarse un momento en el borde para sacarla: pasar deprisa por la esquina no la saca */
    {
        uint64_t desde = 0;
        CK(!hz_espera_borde(&desde, 1, 1000, HZB_ESPERA_MS) && desde == 1000, "llegar al borde no basta");
        CK(!hz_espera_borde(&desde, 1, 1060, HZB_ESPERA_MS), "60 ms no bastan");
        CK(!hz_espera_borde(&desde, 0, 1070, HZB_ESPERA_MS) && desde == 0, "al salir se olvida");
        CK(!hz_espera_borde(&desde, 1, 1100, HZB_ESPERA_MS), "volver empieza a contar otra vez");
        CK(!hz_espera_borde(&desde, 1, 1239, HZB_ESPERA_MS), "un ms antes, no");
        CK(hz_espera_borde(&desde, 1, 1240, HZB_ESPERA_MS), "a los 140 ms, si");
        desde = 0;
        CK(!hz_espera_borde(&desde, 1, 0, HZB_ESPERA_MS) && desde != 0, "tambien con el reloj a cero");
    }
    printf("test_docks_suaves_945: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos != 0;
}
