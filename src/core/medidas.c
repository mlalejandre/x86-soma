/* SOMA_396_RENDIMIENTO: ver medidas.h. */
#include "medidas.h"

void med_pon(struct med_hist *h, uint32_t ms)
{
    h->n++; h->suma += ms;
    if (ms > h->max) h->max = ms;
    h->c[ms < MED_CUBOS - 1u ? ms : MED_CUBOS - 1u]++;
}

uint32_t med_percentil(const struct med_hist *h, uint32_t pct)
{
    if (!h->n) return 0;
    uint64_t obj = ((uint64_t)h->n * pct + 99u) / 100u;             /* la muestra numero ceil(n*pct/100) */
    if (obj == 0) obj = 1;
    uint64_t acum = 0;
    for (uint32_t i = 0; i < MED_CUBOS; i++) {
        acum += h->c[i];
        if (acum >= obj) return i < MED_CUBOS - 1u ? i : h->max;
    }
    return h->max;
}

uint32_t med_mas_de(const struct med_hist *h, uint32_t ms)
{
    uint32_t r = 0;
    for (uint32_t i = ms + 1u; i < MED_CUBOS; i++) r += h->c[i];
    return r;
}

static void mp(char *o, uint32_t cap, uint32_t *p, const char *s) { while (*s && *p + 1u < cap) o[(*p)++] = *s++; o[*p] = 0; }
static void mn(char *o, uint32_t cap, uint32_t *p, uint64_t v)
{
    char t[24]; int n = 0; do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n && *p + 1u < cap) o[(*p)++] = t[--n];
    o[*p] = 0;
}

uint32_t med_formatea(const struct med_hist *f, const struct med_hist *e, uint64_t ventana_ms, char *o, uint32_t cap)
{
    uint32_t p = 0;
    if (!o || !cap) return 0;
    o[0] = 0;
    mp(o, cap, &p, "Escritorio, en los ultimos "); mn(o, cap, &p, ventana_ms / 1000u); mp(o, cap, &p, " s:\n");
    mp(o, cap, &p, "  fotogramas: "); mn(o, cap, &p, f->n);
    if (f->n) {
        uint64_t act = f->suma ? f->suma : 1u;
        mp(o, cap, &p, " ("); mn(o, cap, &p, (uint64_t)f->n * 1000u / act); mp(o, cap, &p, " por segundo mientras hay movimiento)");
        mp(o, cap, &p, " | entre fotogramas p50 "); mn(o, cap, &p, med_percentil(f, 50));
        mp(o, cap, &p, " ms, p95 "); mn(o, cap, &p, med_percentil(f, 95));
        mp(o, cap, &p, " ms, p99 "); mn(o, cap, &p, med_percentil(f, 99));
        mp(o, cap, &p, " ms, max "); mn(o, cap, &p, f->max);
        mp(o, cap, &p, " ms | lentos (mas de 50 ms): "); mn(o, cap, &p, med_mas_de(f, 50));
    }
    mp(o, cap, &p, "\n  tecla o raton -> pantalla: ");
    if (!e->n) mp(o, cap, &p, "sin muestras (mueve el raton o teclea)");
    else {
        mn(o, cap, &p, e->n); mp(o, cap, &p, " muestras | p50 "); mn(o, cap, &p, med_percentil(e, 50));
        mp(o, cap, &p, " ms, p95 "); mn(o, cap, &p, med_percentil(e, 95));
        mp(o, cap, &p, " ms, max "); mn(o, cap, &p, e->max); mp(o, cap, &p, " ms");
    }
    mp(o, cap, &p, "\n");
    return p;
}

#ifndef MED_HOST_TEST
#include "idt.h"
static struct med_hist g_fot, g_ent;
static uint64_t g_ult_presente, g_desde;
static volatile uint64_t g_entrada;                 /* 0 = no hay una entrada esperando a la pantalla */

void med_entrada(void) { if (!g_entrada) { uint64_t t = timer_get_uptime_ms(); g_entrada = t ? t : 1u; } }

void med_presente(void)
{
    uint64_t now = timer_get_uptime_ms();
    if (!g_desde) g_desde = now ? now : 1u;
    if (g_ult_presente && now - g_ult_presente <= 1000u) med_pon(&g_fot, (uint32_t)(now - g_ult_presente));
    g_ult_presente = now;
    uint64_t e = g_entrada;
    if (e) { g_entrada = 0; if (now >= e && now - e <= 5000u) med_pon(&g_ent, (uint32_t)(now - e)); }
}

void med_reinicia(void)
{
    for (uint32_t i = 0; i < sizeof g_fot / sizeof(uint32_t); i++) { ((uint32_t *)&g_fot)[i] = 0; ((uint32_t *)&g_ent)[i] = 0; }
    g_ult_presente = 0; g_entrada = 0; g_desde = timer_get_uptime_ms();
}

void med_informe(char *out, uint32_t cap)
{
    uint64_t now = timer_get_uptime_ms();
    med_formatea(&g_fot, &g_ent, g_desde && now > g_desde ? now - g_desde : 0, out, cap);
}
#endif
