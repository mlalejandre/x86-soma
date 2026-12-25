/* SOMA_1110_COLA_WIFI: ver wifi_cola.h */
#include "wifi_cola.h"
#include "mem.h"
#define NADA 0xFFFFu
static uint32_t g16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }
static uint32_t g32(const uint8_t *p) { return g16(p) << 16 | g16(p + 2); }
/* un acuse de TCP sin datos ni nada mas que decir (ni SYN, FIN, RST): donde empieza la cabecera TCP, o 0 */
static uint32_t acuse(const uint8_t *f, uint32_t n)
{
    if (n < 54 || f[12] != 8 || f[13] || f[14] >> 4 != 4 || f[23] != 6 || (g16(f + 20) & 0x3FFFu)) return 0;
    uint32_t ih = (f[14] & 15u) * 4u, t = 14 + ih, tot = g16(f + 16);
    if (ih < 20 || t + 20 > n || (f[t + 13] & 0x3Fu) != 0x10u) return 0;
    uint32_t th = (uint32_t)(f[t + 12] >> 4) * 4u;
    return th >= 20 && tot == ih + th && 14 + tot <= n ? t : 0;
}
void wifi_cola_pon(struct wifi_cola *c, uint8_t *mem)
{
    c->mem = mem; c->ini[0] = c->ini[1] = c->fin[0] = c->fin[1] = NADA; c->n[0] = c->n[1] = 0; c->seguidas = 0; c->libre = 0;
    for (uint32_t i = 0; i < WIFI_COLA_N; i++) c->sig[i] = (uint16_t)(i + 1 < WIFI_COLA_N ? i + 1 : NADA);
}
static uint16_t quita(struct wifi_cola *c, int q)                      /* la primera de q pasa a los huecos libres */
{
    uint16_t i = c->ini[q]; c->ini[q] = c->sig[i]; if (c->ini[q] == NADA) c->fin[q] = NADA;
    c->n[q]--; c->sig[i] = c->libre; c->libre = i; return i;
}
int wifi_cola_llena(const struct wifi_cola *c) { return c->libre == NADA && !c->n[1]; }
int wifi_cola_mete(struct wifi_cola *c, const uint8_t *f, uint32_t n, uint64_t ahora)
{
    if (!c->mem || !n || n > WIFI_COLA_HUECO) { c->tiradas++; return 0; }
    uint32_t a = acuse(f, n); int q = a != 0, op = a && f[a + 12] >> 4 != 5;      /* op: lleva opciones (SACK) */
    uint32_t iguales = 0; uint16_t pone = NADA;
    if (a) for (uint16_t i = c->ini[1]; i != NADA; i = c->sig[i]) {
        uint8_t *v = c->mem + i * WIFI_COLA_HUECO; uint32_t b = acuse(v, c->len[i]);
        if (!b || memcmp(v + 26, f + 26, 8) || memcmp(v + b, f + a, 4)) continue;                    /* otra conexion */
        int32_t d = (int32_t)(g32(f + a + 8) - g32(v + b + 8));
        if (d > 0) { pone = i; break; }                                                               /* confirma mas */
        if (d < 0) continue;
        if (!op && v[b + 12] >> 4 == 5 && memcmp(v + b + 14, f + a + 14, 2)) { pone = i; break; }    /* lo mismo con otra ventana */
        if (++iguales >= 3 && op) pone = i;                                                           /* el ultimo de los repetidos */
    }
    if (pone != NADA) { memcpy(c->mem + pone * WIFI_COLA_HUECO, f, n); c->len[pone] = (uint16_t)n; c->juntados++; return 1; }      /* en su sitio: no pierde el turno */
    if (c->libre == NADA) { c->tiradas++; if (!c->n[1]) return 0; (void)quita(c, 1); }              /* llena: sobra el acuse mas viejo */
    uint16_t i = c->libre; c->libre = c->sig[i]; memcpy(c->mem + i * WIFI_COLA_HUECO, f, n); c->len[i] = (uint16_t)n; c->t[i] = (uint32_t)ahora; c->sig[i] = NADA;
    if (c->fin[q] == NADA) c->ini[q] = i; else c->sig[c->fin[q]] = i;
    c->fin[q] = i; c->n[q]++; return 1;
}
const uint8_t *wifi_cola_saca(struct wifi_cola *c, uint32_t *n, uint64_t ahora)
{
    if (!c->mem || !wifi_cola_lleva(c)) return 0;
    int q = !c->n[0] || (c->n[1] && c->seguidas >= 4); c->seguidas = (uint8_t)(q ? 0 : c->seguidas + 1);
    uint16_t i = quita(c, q); uint32_t e = (uint32_t)ahora - c->t[i]; if (e > c->espera_max) c->espera_max = e;
    *n = c->len[i]; return c->mem + i * WIFI_COLA_HUECO;
}
