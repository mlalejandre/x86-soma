#ifndef SOMA_OBS_ACT_H
#define SOMA_OBS_ACT_H
/* SOMA_1072_OBS_MOVIMIENTO: por donde se mueve algo (una persona, una mascota, una puerta) con el equipo quieto, sin camara ni sensores: solo
 * con lo que tiembla la intensidad de cada emisor fijo. Un cuerpo que se mueve cerca de la linea entre un emisor y el equipo hace que esa
 * senal suba y baje mas que en reposo. Cada emisor fijo es un "enlace"; de cada uno se sabe cuanto tiembla en reposo y cuanto ahora.
 *
 * El modelo (el de la tomografia por radio con varianzas, Wilson y Patwari 2011, con un solo receptor):
 *  - Enlace i, ventanas de unos segundos: s2 = varianza de la intensidad (dB2), con v grados de libertad. En reposo v*s2/b2 sigue una
 *    ji-cuadrado (b2 = la varianza aprendida en reposo). Con movimiento la varianza se multiplica por K o mas (K = 4: tiembla el doble).
 *    La razon de verosimilitudes entre "hay movimiento en este enlace" y "no lo hay" es
 *        llr_i = v/2 * ( (s2/b2) * (1 - 1/K) - ln K )          (en nats; se acota a [-4, +8] porque el modelo es tosco)
 *  - Un cuerpo en el punto x altera el enlace i con probabilidad w_i(x) = exp(-exceso_i(x) / L), donde el exceso es lo que se alarga el
 *    camino emisor-x-equipo respecto al directo: vale 1 sobre la linea y cae al apartarse (una elipse con el emisor y el equipo de focos).
 *  - Para cada celda x de una rejilla, la evidencia de que lo que se mueve esta alli frente a que no se mueve nada:
 *        S(x) = suma_i ln( 1 + w_i(x) * (e^llr_i - 1) )
 *    Un enlace alterado que pasa por x suma; uno tranquilo que pasa por x resta: asi los tranquilos descartan sitios.
 *  - La probabilidad de que haya movimiento: con P previa OBS_ACT_PREVIA y todas las celdas igual de probables,
 *        P = 1 / (1 + exp(-(ln(media_x e^S(x)) + ln(previa/(1-previa)))))
 *
 *  - Un emisor fijo que tiembla pero no esta situado no dice donde, pero si que algo se mueve: su elipse cubre mas o menos una parte C
 *    del lugar (OBS_ACT_C), asi que multiplica la evidencia de "hay movimiento" por (1 + C * (e^llr - 1)), igual para todas las celdas.
 *
 * Lo que da y lo que no: todas las lineas salen del equipo, asi que se distingue bien la direccion (que lineas tiemblan y cuales no) y si
 * es junto al equipo (tiemblan todas); a lo largo de una linea solo se acota con otro emisor en la misma direccion, mas cerca o mas
 * lejos. Cuantos mas emisores situados, y mas repartidos, mas estrecha la zona. Todo con enteros y sin memoria propia. */
#include <stdint.h>
#ifndef OBS_ACT_CEDE
#define OBS_ACT_CEDE() ((void)0)                /* SOMA_1075_OBS_HILOS: una vez por fila del mapa, por si quien lo usa quiere ceder la CPU */
#endif

#define OBS_ACT_ENLACES 32
#define OBS_ACT_G       40                     /* celdas por lado de la rejilla */
#define OBS_ACT_VENT_MS 3000                   /* una ventana: al menos esto y al menos OBS_ACT_VENT_N medidas */
#define OBS_ACT_VENT_N  4
#define OBS_ACT_VENT_MAX_MS 12000              /* si en este tiempo no junta medidas, la ventana no vale */
#define OBS_ACT_VIEJO_MS 20000                 /* un enlace sin ventana nueva en este tiempo no opina */
#define OBS_ACT_APRENDE 5                      /* ventanas para aprender el reposo de un enlace */
#define OBS_ACT_K4      16                     /* K * 4: la varianza con movimiento, K veces la de reposo */
#define OBS_ACT_LLR_MIN (-4 * 256)
#define OBS_ACT_LLR_MAX (8 * 256)
#define OBS_ACT_L_MM    200                    /* L: lo que hay que alargar el camino para que el efecto caiga a 1/e */
#define OBS_ACT_C_Q16   5243                   /* C = 0,08: la parte del lugar que cubre la elipse de un enlace cualquiera */
#define OBS_ACT_PREVIA_Q8 (-563)               /* ln(0,1/0,9): de entrada, uno contra nueve a que no se mueve nada */

struct obs_act_enlace {
    uint8_t  usado, situado, aprendidas, nv;   /* nv: cuantas ventanas guardadas (hasta 3) */
    uint16_t emisor;                           /* a quien corresponde, para quien lo usa */
    int32_t  x, y;                             /* donde esta el emisor (mm), si esta situado */
    uint64_t t_ini, t_ult, t_vent;             /* de la ventana abierta, de la ultima medida y de la ultima ventana cerrada */
    int32_t  n; int64_t suma, suma2;
    int32_t  base_q8;                          /* varianza en reposo (dB2) */
    int32_t  v_q8[3]; uint8_t gl[3];           /* las ultimas ventanas: varianza y grados de libertad */
    int32_t  ahora_q8, llr_q8;                 /* la varianza de ahora (las ventanas juntas) y la evidencia de movimiento */
    uint8_t  nivel;                            /* 0..100, para pintar */
};
struct obs_act_mapa {
    int32_t  x0, y0, celda_mm;                 /* la esquina de abajo a la izquierda y el lado de una celda */
    int16_t  S[OBS_ACT_G * OBS_ACT_G];         /* la evidencia de cada celda, en 1/64 de nat */
    int32_t  smax_q6, mx, my;                  /* la mayor y donde (mm) */
    int32_t  p_mil;                            /* probabilidad de que haya movimiento (0..1000) */
    uint32_t area68_dm2;                       /* superficie de la zona que reune el 68 % de la probabilidad */
    int32_t  nivel68_q6;                       /* evidencia por encima de la cual una celda esta en esa zona */
    uint8_t  sin_sitio;                        /* hay movimiento, pero lo que tiembla no esta situado: no se sabe donde */
    uint8_t  enlaces, alterados, junto;        /* cuantos opinan, cuantos tiemblan, y si es junto al equipo (tiemblan casi todos, o lo mas probable esta a un paso): tambien puede ser que el equipo se haya movido */
};
struct obs_act { struct obs_act_enlace e[OBS_ACT_ENLACES]; uint8_t listo; };

static inline uint32_t obs_act_raiz(uint64_t v) { uint64_t r = 0, b = 1ull << 62; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return (uint32_t)r; }
/* e^x con x en 1/256 (de -16 a +16), en 1/65536 */
static inline int64_t obs_act_exp_q16(int32_t x_q8)
{
    static const int64_t E[9] = { 65536, 178145, 484249, 1316326, 3578144, 9726405, 26439109, 71868952, 195360063 };   /* e^0 .. e^8 */
    if (x_q8 <= -16 * 256) return 0;
    if (x_q8 > 16 * 256) x_q8 = 16 * 256;
    int neg = x_q8 < 0; int32_t a = neg ? -x_q8 : x_q8; int k = a >> 8; int64_t f = (int64_t)(a & 255) << 8, t = 65536, s = 65536;   /* f en q16 */
    for (int i = 1; i <= 6; i++) { t = t * f / 65536 / i; s += t; }
    int64_t r = k <= 8 ? (E[k] * s) >> 16 : (((E[8] * E[k - 8]) >> 16) * s) >> 16;
    return neg ? (r ? ((int64_t)65536 * 65536) / r : 0) : r;
}
/* ln(y) con y en 1/65536 (> 0), en 1/256 */
static inline int32_t obs_act_ln_q8(int64_t y_q16)
{
    if (y_q16 <= 0) return -16 * 256;
    int k = 0; int64_t m = y_q16; while (m >= 131072) { m >>= 1; k++; } while (m < 65536) { m <<= 1; k--; }
    int64_t t = ((m - 65536) << 16) / (m + 65536), t2 = (t * t) >> 16, s = t + (t * t2 >> 16) / 3 + ((t * t2 >> 16) * t2 >> 16) / 5 + ((((t * t2 >> 16) * t2 >> 16) * t2) >> 16) / 7;   /* atanh */
    return (int32_t)((k * 45426 + 2 * s) / 256);                    /* ln 2 = 45426/65536 */
}
static inline void obs_act_inicia(struct obs_act *a) { uint8_t *p = (uint8_t *)a; for (uint32_t i = 0; i < sizeof *a; i++) p[i] = 0; }
/* el enlace de un emisor (se crea si hace falta y cabe); -1 si no cabe */
static inline int obs_act_enlace_de(struct obs_act *a, uint16_t emisor, int crea)
{
    int libre = -1;
    for (int i = 0; i < OBS_ACT_ENLACES; i++) { if (a->e[i].usado && a->e[i].emisor == emisor) return i; if (!a->e[i].usado && libre < 0) libre = i; }
    if (!crea || libre < 0) return -1;
    struct obs_act_enlace *l = &a->e[libre]; uint8_t *p = (uint8_t *)l; for (uint32_t i = 0; i < sizeof *l; i++) p[i] = 0;
    l->usado = 1; l->emisor = emisor; return libre;
}
static inline void obs_act_quita(struct obs_act *a, uint16_t emisor) { int i = obs_act_enlace_de(a, emisor, 0); if (i >= 0) a->e[i].usado = 0; }
/* la evidencia de un enlace con lo que tiene */
static inline void obs_act_opina(struct obs_act_enlace *l)
{
    int64_t sv = 0, sg = 0; for (int k = 0; k < l->nv; k++) { sv += (int64_t)l->v_q8[k] * l->gl[k]; sg += l->gl[k]; }
    if (!sg || l->aprendidas < OBS_ACT_APRENDE || l->base_q8 <= 0) { l->llr_q8 = 0; l->nivel = 0; l->ahora_q8 = sg ? (int32_t)(sv / sg) : 0; return; }
    l->ahora_q8 = (int32_t)(sv / sg);
    int64_t r_q8 = (int64_t)l->ahora_q8 * 256 / l->base_q8;         /* s2/b2 */
    int64_t llr = sg * (r_q8 * (OBS_ACT_K4 - 4) / OBS_ACT_K4 - obs_act_ln_q8((int64_t)OBS_ACT_K4 * 65536 / 4)) / 2;
    l->llr_q8 = (int32_t)(llr < OBS_ACT_LLR_MIN ? OBS_ACT_LLR_MIN : llr > OBS_ACT_LLR_MAX ? OBS_ACT_LLR_MAX : llr);
    l->nivel = (uint8_t)(l->llr_q8 <= 0 ? 0 : l->llr_q8 * 100 / OBS_ACT_LLR_MAX);
}
/* una medida de un emisor fijo. Devuelve 1 si con ella se cerro una ventana (hay opinion nueva) */
static inline int obs_act_mide(struct obs_act *a, uint16_t emisor, uint64_t t, int rssi)
{
    int i = obs_act_enlace_de(a, emisor, 1); if (i < 0) return 0;
    struct obs_act_enlace *l = &a->e[i]; int cerrada = 0;
    if (l->n && t - l->t_ult > 6000) { l->n = 0; l->suma = l->suma2 = 0; }                     /* un hueco: la ventana no vale */
    if (l->n && t - l->t_ini >= OBS_ACT_VENT_MAX_MS && l->n < OBS_ACT_VENT_N) { l->n = 0; l->suma = l->suma2 = 0; }
    if (!l->n) l->t_ini = t;
    if (l->n >= OBS_ACT_VENT_N && t - l->t_ini >= OBS_ACT_VENT_MS) {
        int64_t v = (l->suma2 * l->n - l->suma * l->suma) * 256 / ((int64_t)l->n * (l->n - 1)) + 21;   /* sin sesgo; + 1/12 dB2 por medir en dB enteros */
        if (v > 400 * 256) v = 400 * 256;
        if (l->aprendidas < OBS_ACT_APRENDE) { l->base_q8 += (int32_t)((v - l->base_q8) / (l->aprendidas + 1)); l->aprendidas++; }
        else {
            for (int k = 2; k > 0; k--) { l->v_q8[k] = l->v_q8[k - 1]; l->gl[k] = l->gl[k - 1]; }
            l->v_q8[0] = (int32_t)v; l->gl[0] = (uint8_t)(l->n - 1 > 40 ? 40 : l->n - 1); if (l->nv < 3) l->nv++;
            obs_act_opina(l);
            /* el reposo se sigue aprendiendo despacio y por igual hacia arriba que hacia abajo (una ventana sola baila mucho: seguir solo
             * las bajas lo dejaria corto y todo pareceria movimiento); y casi nada mientras el enlace tiembla */
            l->base_q8 += (int32_t)((v - l->base_q8) / (l->llr_q8 <= 256 ? 32 : 1024));
        }
        if (l->base_q8 < 64) l->base_q8 = 64;                                                    /* medio dB de temblor, como poco */
        l->t_vent = t; l->n = 0; l->suma = l->suma2 = 0; l->t_ini = t; cerrada = 1;
    }
    l->n++; l->suma += rssi; l->suma2 += (int64_t)rssi * rssi; l->t_ult = t;
    return cerrada;
}
/* donde esta el emisor de un enlace (o que no se sabe) */
static inline void obs_act_situa(struct obs_act *a, uint16_t emisor, int situado, int32_t x, int32_t y)
{
    int i = obs_act_enlace_de(a, emisor, 0); if (i < 0) return;
    a->e[i].situado = situado != 0; a->e[i].x = x; a->e[i].y = y;
}
/* volver a aprender el reposo (el equipo se ha movido de sitio) */
static inline void obs_act_olvida(struct obs_act *a)
{
    for (int i = 0; i < OBS_ACT_ENLACES; i++) { struct obs_act_enlace *l = &a->e[i]; l->aprendidas = 0; l->nv = 0; l->n = 0; l->suma = l->suma2 = 0; l->base_q8 = 0; l->llr_q8 = 0; l->nivel = 0; }
}
/* cuantos enlaces han aprendido ya su reposo (y cuantos hay) */
static inline int obs_act_listos(const struct obs_act *a, int *hay)
{
    int n = 0, h = 0; for (int i = 0; i < OBS_ACT_ENLACES; i++) if (a->e[i].usado) { h++; n += a->e[i].aprendidas >= OBS_ACT_APRENDE; }
    if (hay) *hay = h;
    return n;
}
/* el mapa: con el equipo en (qx, qy) y la rejilla cubriendo de (x0, y0) con celdas de celda_mm */
static inline void obs_act_mapa(struct obs_act *a, uint64_t now, int32_t qx, int32_t qy, int32_t x0, int32_t y0, int32_t celda_mm, struct obs_act_mapa *m)
{
    int32_t d[OBS_ACT_ENLACES]; int64_t em1[OBS_ACT_ENLACES]; int16_t ix[OBS_ACT_ENLACES]; int n = 0, opinan = 0, alt = 0; int32_t suelto = 0;
    for (int i = 0; i < OBS_ACT_ENLACES; i++) {
        struct obs_act_enlace *l = &a->e[i]; if (!l->usado || l->aprendidas < OBS_ACT_APRENDE || !l->nv) continue;
        if (now - l->t_vent > OBS_ACT_VIEJO_MS) { l->llr_q8 = 0; l->nivel = 0; l->nv = 0; continue; }
        opinan++; if (l->llr_q8 >= 2 * 256) alt++;
        if (!l->situado) { int64_t y = 65536 + OBS_ACT_C_Q16 * (obs_act_exp_q16(l->llr_q8) - 65536) / 65536; suelto += obs_act_ln_q8(y < 1 ? 1 : y); continue; }
        int64_t dx = (int64_t)l->x - qx, dy = (int64_t)l->y - qy; ix[n] = (int16_t)i; d[n] = (int32_t)obs_act_raiz((uint64_t)(dx * dx + dy * dy));
        em1[n] = obs_act_exp_q16(l->llr_q8) - 65536; n++;
    }
    m->x0 = x0; m->y0 = y0; m->celda_mm = celda_mm; m->enlaces = (uint8_t)opinan; m->alterados = (uint8_t)alt; m->junto = opinan >= 3 && alt * 10 >= opinan * 7;
    int32_t smax = -(1 << 30); int cmax = 0;
    for (int cy = 0; cy < OBS_ACT_G; cy++) for (int cx = 0; cx < OBS_ACT_G; cx++) {
        if (!cx) OBS_ACT_CEDE();
        int64_t px = x0 + (int64_t)cx * celda_mm + celda_mm / 2, py = y0 + (int64_t)cy * celda_mm + celda_mm / 2; int64_t S = 0;
        uint32_t d1 = obs_act_raiz((uint64_t)((px - qx) * (px - qx) + (py - qy) * (py - qy)));
        for (int k = 0; k < n; k++) {
            const struct obs_act_enlace *l = &a->e[ix[k]]; int64_t ex = (int64_t)d1 + obs_act_raiz((uint64_t)((px - l->x) * (px - l->x) + (py - l->y) * (py - l->y))) - d[k];
            if (ex < 0) ex = 0;
            if (ex > 8 * OBS_ACT_L_MM) continue;                    /* fuera de la elipse: este enlace no dice nada de la celda */
            int64_t w = obs_act_exp_q16((int32_t)(-ex * 256 / OBS_ACT_L_MM)), y = 65536 + w * em1[k] / 65536;
            S += obs_act_ln_q8(y < 1 ? 1 : y);
        }
        int32_t s6 = (int32_t)(S / 4); if (s6 > 32000) s6 = 32000; if (s6 < -32000) s6 = -32000;
        m->S[cy * OBS_ACT_G + cx] = (int16_t)s6;
        if (s6 > smax) { smax = s6; cmax = cy * OBS_ACT_G + cx; }
    }
    m->smax_q6 = smax; m->mx = x0 + (cmax % OBS_ACT_G) * celda_mm + celda_mm / 2; m->my = y0 + (cmax / OBS_ACT_G) * celda_mm + celda_mm / 2;
    /* la probabilidad de que haya movimiento: ln(media de e^S) + la previa */
    int64_t masa = 0; for (int c = 0; c < OBS_ACT_G * OBS_ACT_G; c++) masa += obs_act_exp_q16((m->S[c] - smax) * 4);      /* en q16, respecto a la mayor */
    int32_t lm = smax * 4 + obs_act_ln_q8(masa / (OBS_ACT_G * OBS_ACT_G) > 0 ? masa / (OBS_ACT_G * OBS_ACT_G) : 1) + OBS_ACT_PREVIA_Q8;   /* ln de la razon a posteriori, q8 */
    if (!n) lm = OBS_ACT_PREVIA_Q8;
    lm += suelto;
    {   /* 1/(1+e^-lm) */
        int64_t e = obs_act_exp_q16(lm > 0 ? -lm : lm), p = lm > 0 ? (int64_t)65536 * 1000 / (65536 + e) : e * 1000 / (65536 + e);
        m->p_mil = (int32_t)p;
    }
    m->sin_sitio = m->p_mil >= 500 && smax < 2 * 64;                 /* la evidencia no viene de ninguna celda */
    if (m->p_mil >= 800 && n && !m->sin_sitio) { int64_t dx = m->mx - qx, dy = m->my - qy; if (dx * dx + dy * dy < 1200ll * 1200) m->junto = 1; }   /* lo mas probable, a un paso del equipo */
    /* la zona del 68 %: el nivel de evidencia tal que las celdas por encima reunen el 68 % de la probabilidad */
    {   int32_t lo = smax - 16 * 64, hi = smax; int cuenta = OBS_ACT_G * OBS_ACT_G;
        for (int it = 0; it < 12; it++) {
            int32_t mid = (lo + hi) / 2; int64_t dentro = 0; int c2 = 0;
            for (int c = 0; c < OBS_ACT_G * OBS_ACT_G; c++) if (m->S[c] >= mid) { dentro += obs_act_exp_q16((m->S[c] - smax) * 4); c2++; }
            if (dentro * 100 >= masa * 68) { lo = mid; cuenta = c2; } else hi = mid;
        }
        m->nivel68_q6 = lo; m->area68_dm2 = (uint32_t)((int64_t)cuenta * celda_mm / 100 * celda_mm / 100);
    }
}
#endif
