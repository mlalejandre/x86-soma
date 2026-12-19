/* SOMA_795_RITMO: el ritmo de una partida con sonido, sin que el sonido lo marque a saltos.
 *
 * Hasta el 794, con sonido, el bucle de la partida (emu_hilo en md_app.c) emulaba un cuadro cuando la cola de la partida bajaba de
 * 60 ms y, si la veia por debajo de 20 ms, dejaba el siguiente sin dibujar. Pero el hilo audiod pasa esa cola a la tarjeta cada
 * 4 ms (hasta 200 ms por delante), asi que la cola casi siempre esta vacia o casi: los cuadros salian a 16, 18 o 20 ms segun el
 * ultimo bombeo, con decenas de esperas de 2 ms por segundo y saltos de dibujo que no tocaban. En el T480s, Mega Drive: 248
 * tirones por minuto con todo el cuadro en 6 ms de los 16,7, y el sonido hasta 244 ms por delante de la imagen.
 *
 * Ahora, como sin sonido, el reloj marca cada cuadro, y este archivo da las dos piezas que faltaban:
 *  - la duracion de un cuadro de ESA consola: las muestras de sonido que da por cuadro (media de los ultimos ER_HIST) dicen
 *    cuanto tiempo emulado es un cuadro (NES 60,1 Hz, WonderSwan 75,5, una PAL 50) sin tener que apuntarlo en cada consola;
 *  - el ajuste fino del sonido: el reloj de la tarjeta y el del procesador nunca van exactos, asi que lo que se escribe se
 *    remuestrea unas decimas por mil (como mucho ER_MAX_PPM: no se oye) para que lo que hay por delante de lo que suena se quede
 *    cerca de ER_OBJETIVO_MS (lo que hacen RetroArch y bsnes). El sonido ya nunca hace esperar a la partida.
 * Solo enteros (el nucleo de AArch64 no tiene coma flotante). Puro: se prueba en tests/test_emu_ritmo_795.c. */
#ifndef SOMA_EMU_RITMO_H
#define SOMA_EMU_RITMO_H
#include <stdint.h>

#define ER_HIST        64        /* cuadros con los que se calcula la duracion */
#define ER_OBJETIVO_MS 80        /* sonido por delante de lo que suena, antes de escribir el cuadro */
#define ER_GANANCIA    150       /* ppm por ms de diferencia con el objetivo */
#define ER_MAX_PPM     5000      /* 0,5 % como mucho */
#define ER_HUECO_MS    10        /* por debajo, la tarjeta esta a punto de quedarse sin nada: se rellena con silencio */
#define ER_SOBRA_MS    (ER_OBJETIVO_MS + 160)   /* por encima, el sonido de este cuadro se tira (no deberia pasar) */

struct er_ritmo {
    uint16_t n[ER_HIST]; uint32_t suma; int k, cuantos;   /* muestras de sonido de los ultimos cuadros */
    int32_t delante_q4;                                     /* lo que hay por delante, suavizado (ms * 16); -1 = aun nada */
    int32_t ppm;                                            /* el ajuste de ahora (+ = mas muestras) */
    uint32_t pos;                                           /* el remuestreo: donde va, en 16.16 sobre [ultima, entrada...] */
    int16_t ult[2]; int hay_ult;
};

static inline void er_reinicia(struct er_ritmo *r)
{
    uint8_t *b = (uint8_t *)r;
    for (uint32_t i = 0; i < sizeof *r; i++) b[i] = 0;
    r->delante_q4 = -1;
}
/* el sonido empieza (o vuelve): el ajuste y el remuestreo de cero; la duracion del cuadro se queda */
static inline void er_sonido_empieza(struct er_ritmo *r) { r->delante_q4 = -1; r->ppm = 0; r->pos = 0; r->hay_ult = 0; }

/* un cuadro emulado dio n pares de muestras */
static inline void er_apunta(struct er_ritmo *r, int n)
{
    if (n <= 0 || n > 0xFFFF) return;                       /* sin sonido (o algo raro): no cuenta */
    if (r->cuantos == ER_HIST) r->suma -= r->n[r->k]; else r->cuantos++;
    r->n[r->k] = (uint16_t)n; r->suma += (uint32_t)n;
    r->k = (r->k + 1) % ER_HIST;
}
/* lo que dura un cuadro de la consola (us): por las muestras que da a frec por segundo; sin datos, def_us */
static inline uint32_t er_periodo_us(const struct er_ritmo *r, uint32_t frec, uint32_t def_us)
{
    if (!r->cuantos || !r->suma || !frec) return def_us;
    uint64_t us = ((uint64_t)r->suma * 1000000u + (uint64_t)r->cuantos * frec / 2u) / ((uint64_t)r->cuantos * frec);
    if (us < 8000u || us > 40000u) return def_us;           /* de 25 a 125 cuadros por segundo; otra cosa no es una consola */
    return (uint32_t)us;
}
/* lo que hay por delante (ms) antes de escribir este cuadro: el ajuste para el (ppm) */
static inline int32_t er_ajusta(struct er_ritmo *r, uint32_t delante_ms)
{
    int32_t d = delante_ms > 2000u ? 2000 * 16 : (int32_t)delante_ms * 16;
    if (r->delante_q4 < 0) r->delante_q4 = d;
    else r->delante_q4 += (d - r->delante_q4) / 16;         /* media de unos 16 cuadros: el bombeo de audiod va a saltos de 4 ms */
    int32_t p = (ER_OBJETIVO_MS * 16 - r->delante_q4) * ER_GANANCIA / 16;
    if (p > ER_MAX_PPM) p = ER_MAX_PPM;
    if (p < -ER_MAX_PPM) p = -ER_MAX_PPM;
    r->ppm = p;
    return p;
}
/* los pares que saldrian de n con el ajuste de ahora (para saber cuanto sitio hace falta: como mucho n + n/128 + 2) */
static inline uint32_t er_cabe(uint32_t n) { return n + n / 128u + 2u; }
/* remuestrea n pares estereo de in a out (cap pares) con r->ppm; devuelve los pares escritos. Interpolacion lineal, con la ultima
 * muestra de la vez anterior para que no haya escalon entre cuadros (retrasa todo un par: no se nota). Con ppm 0 sale lo mismo. */
static inline uint32_t er_remuestrea(struct er_ritmo *r, const int16_t *in, uint32_t n, int16_t *out, uint32_t cap)
{
    if (!n) return 0;
    if (!r->hay_ult) { r->ult[0] = in[0]; r->ult[1] = in[1]; r->hay_ult = 1; r->pos = 0; }
    uint64_t den = (uint64_t)(1000000 + r->ppm);
    uint32_t paso = (uint32_t)(((uint64_t)65536u * 1000000u + den / 2u) / den);
    uint32_t m = 0, pos = r->pos;
    while ((pos >> 16) < n && m < cap) {
        uint32_t i = pos >> 16; int64_t f = pos & 0xFFFFu;
        for (int c = 0; c < 2; c++) {
            int32_t a = i ? in[2 * (i - 1) + c] : r->ult[c], b = in[2 * i + c];
            out[2 * m + c] = (int16_t)(a + (((int64_t)(b - a) * f) >> 16));
        }
        m++; pos += paso;
    }
    r->pos = (pos >> 16) >= n ? pos - (n << 16) : 0;        /* sin sitio (no deberia pasar): se pierde el resto, no se acumula */
    r->ult[0] = in[2 * (n - 1)]; r->ult[1] = in[2 * (n - 1) + 1];
    return m;
}
/* SOMA_905_ATAR_RETRAZADO: se puede emular un cuadro por retrazado del panel si la consola va a menos de ER_ATAR_PPM de el (Mega Drive
 * 59,92 Hz o NES 60,10 en un panel de 60: un 0,2 %). La diferencia la absorbe el ajuste fino del sonido (er_ajusta, hasta ER_MAX_PPM).
 * Una PAL (50 Hz) o la WonderSwan (75,5) no: siguen el reloj. */
#define ER_ATAR_PPM 4000                                    /* 0,4 %: con margen dentro de ER_MAX_PPM */
static inline int er_atable(uint32_t consola_us, uint32_t panel_us)
{
    if (!consola_us || !panel_us) return 0;
    uint64_t d = consola_us > panel_us ? consola_us - panel_us : panel_us - consola_us;
    return d * 1000000u <= (uint64_t)panel_us * ER_ATAR_PPM;
}
#endif
