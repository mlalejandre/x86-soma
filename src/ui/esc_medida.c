/* SOMA_800_ESCRITORIO_MEDIR: ver esc_medida.h */
#include "esc_medida.h"

void escm_reinicia(struct esc_med *m, uint64_t ahora_us)
{
    uint8_t *b = (uint8_t *)m;
    int activa = m->activa;
    for (uint32_t i = 0; i < sizeof *m; i++) b[i] = 0;
    m->activa = activa; m->t0_us = ahora_us;
}
static void pon(struct esc_coste *c, uint32_t us) { c->n++; c->suma_us += us; if (us > c->max_us) c->max_us = us; }
void escm_vuelta(struct esc_med *m, uint32_t us) { pon(&m->vuelta, us); med_pon(&m->trabajo, (us + 500u) / 1000u); }
void escm_pinta(struct esc_med *m, int app, uint32_t us) { if (app >= 0 && app < ESC_APPS) pon(&m->app[app], us); }
void escm_recompone(struct esc_med *m, uint32_t us) { pon(&m->recomp, us); }
void escm_volcado(struct esc_med *m, uint32_t us, uint64_t px) { pon(&m->volcado, us); m->volcado_px += px; }

/* ---------------------------------------------------------------- el informe */
static void ps(char *o, uint32_t cap, uint32_t *p, const char *s) { while (*s && *p + 1u < cap) o[(*p)++] = *s++; if (cap) o[*p < cap ? *p : cap - 1u] = 0; }
static void pn(char *o, uint32_t cap, uint32_t *p, uint64_t v)
{
    char t[24]; int n = 0; do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n && *p + 1u < cap) o[(*p)++] = t[--n];
    if (cap) o[*p < cap ? *p : cap - 1u] = 0;
}
static void pms(char *o, uint32_t cap, uint32_t *p, uint64_t us)   /* 1234 us -> "1,23 ms" */
{
    uint64_t c = (us + 5u) / 10u;
    pn(o, cap, p, c / 100u); ps(o, cap, p, ",");
    if (c % 100u < 10u) ps(o, cap, p, "0");
    pn(o, cap, p, c % 100u); ps(o, cap, p, " ms");
}
static void coste(char *o, uint32_t cap, uint32_t *p, const struct esc_coste *c)
{
    pn(o, cap, p, c->n); ps(o, cap, p, c->n == 1 ? " vez, media " : " veces, media "); pms(o, cap, p, c->n ? c->suma_us / c->n : 0);
    ps(o, cap, p, ", peor "); pms(o, cap, p, c->max_us); ps(o, cap, p, ", en total "); pms(o, cap, p, c->suma_us);
}
static void hueco(char *o, uint32_t cap, uint32_t *p, uint32_t ancho, uint32_t desde)   /* rellena con espacios hasta la columna */
{
    uint32_t col = 0;
    for (uint32_t k = desde; k < *p; k++) if (((uint8_t)o[k] & 0xC0u) != 0x80u) col++;   /* letras, no bytes (UTF-8) */
    while (col < ancho) { ps(o, cap, p, " "); col++; }
}

uint32_t escm_informe(const struct esc_med *m, uint64_t ahora_us, const char *(*nombre)(int), char *o, uint32_t cap)
{
    uint32_t p = 0;
    if (!cap) return 0;
    o[0] = 0;
    uint64_t dur_us = ahora_us > m->t0_us ? ahora_us - m->t0_us : 0, s = dur_us / 1000000u;
    ps(o, cap, &p, "Medida del escritorio: "); pn(o, cap, &p, s); ps(o, cap, &p, " s\n");
    if (!m->vuelta.n) { ps(o, cap, &p, "  el escritorio no ha dado ninguna vuelta mientras se med\303\255a\n"); return p; }
    ps(o, cap, &p, "  vueltas del escritorio: "); pn(o, cap, &p, m->vuelta.n);
    if (s) { ps(o, cap, &p, " ("); pn(o, cap, &p, m->vuelta.n / s); ps(o, cap, &p, " por segundo)"); }
    ps(o, cap, &p, "; trabajando: media "); pms(o, cap, &p, m->vuelta.suma_us / m->vuelta.n);
    ps(o, cap, &p, ", p95 "); pn(o, cap, &p, med_percentil(&m->trabajo, 95)); ps(o, cap, &p, " ms, peor "); pms(o, cap, &p, m->vuelta.max_us); ps(o, cap, &p, "\n");
    ps(o, cap, &p, "  vueltas de m\303\241s de 16 ms (un cuadro de pantalla): "); pn(o, cap, &p, med_mas_de(&m->trabajo, 16));
    ps(o, cap, &p, "; de m\303\241s de 50 ms (se nota al mover el rat\303\263n): "); pn(o, cap, &p, med_mas_de(&m->trabajo, 50)); ps(o, cap, &p, "\n");
    if (dur_us) { uint64_t pct = m->vuelta.suma_us * 1000u / dur_us; ps(o, cap, &p, "  el n\303\272cleo 0 ocupado por el escritorio: "); pn(o, cap, &p, pct / 10u); ps(o, cap, &p, ","); pn(o, cap, &p, pct % 10u); ps(o, cap, &p, " % del tiempo\n"); }
    ps(o, cap, &p, "  recomponer el escritorio entero: "); coste(o, cap, &p, &m->recomp); ps(o, cap, &p, "\n");
    if (m->lat_completos || m->lat_barra || m->lat_al_dia) {               /* SOMA_801_LATIDO_JUSTO */
        ps(o, cap, &p, "  latidos: "); pn(o, cap, &p, m->lat_completos); ps(o, cap, &p, " completos y "); pn(o, cap, &p, m->lat_barra);
        ps(o, cap, &p, " solo de la barra; la ventana de arriba ya estaba al d\303\255a "); pn(o, cap, &p, m->lat_al_dia); ps(o, cap, &p, " veces\n");
    }
    ps(o, cap, &p, "  volcar a la pantalla: "); coste(o, cap, &p, &m->volcado);
    if (s) { ps(o, cap, &p, "; "); pn(o, cap, &p, m->volcado_px / s / 1000u); ps(o, cap, &p, " mil puntos por segundo"); }
    ps(o, cap, &p, "\n");
    /* las ventanas, de la que mas tiempo se llevo a la que menos */
    uint8_t usado[ESC_APPS]; for (int i = 0; i < ESC_APPS; i++) usado[i] = 0;
    int hay = 0;
    for (;;) {
        int mejor = -1;
        for (int i = 0; i < ESC_APPS; i++) if (!usado[i] && m->app[i].n && (mejor < 0 || m->app[i].suma_us > m->app[mejor].suma_us)) mejor = i;
        if (mejor < 0) break;
        usado[mejor] = 1;
        if (!hay) { ps(o, cap, &p, "  pintar cada ventana (de la que m\303\241s tiempo se llev\303\263 a la que menos):\n"); hay = 1; }
        uint32_t ini = p;
        ps(o, cap, &p, "    "); const char *nm = nombre ? nombre(mejor) : 0; ps(o, cap, &p, nm && nm[0] ? nm : "?");
        hueco(o, cap, &p, 26, ini); coste(o, cap, &p, &m->app[mejor]); ps(o, cap, &p, "\n");
    }
    if (!hay) ps(o, cap, &p, "  no se ha pintado ninguna ventana\n");
    return p;
}
