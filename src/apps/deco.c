/* SOMA_731_DECONSTRUCTOR: lo comun del Deconstructor (ver deco.h): los archivos en memoria mientras se hace la carpeta, el
 * ensamblador (dos pasadas, con las directivas que meten los PNG, las paletas y las ondas), las vistas (lo que se cambie en un
 * sprite o un fondo vuelve a sus tiles), volver a montar la ROM y comprobar que la carpeta da la misma ROM. Lo de cada consola
 * esta en deco_gb.c. */
#include "deco.h"
#include "deco_int.h"
#include "tlscrypto.h"

/* ================================================================ texto */
void tx_pon(struct tx *t, const char *s) { while (s && *s) tx_c(t, *s++); }
void tx_c(struct tx *t, char c)
{
    if (t->err) return;
    if (t->n + 2 > t->cap) {
        uint32_t nc = t->cap ? t->cap * 2 : 4096; char *d = (char *)deco_alloc(nc);
        if (!d) { t->err = 1; return; }
        for (uint32_t i = 0; i < t->n; i++) d[i] = t->d[i];
        if (t->d) deco_free(t->d);
        t->d = d; t->cap = nc;
    }
    t->d[t->n++] = c; t->d[t->n] = 0;
}
void tx_num(struct tx *t, int64_t v)
{
    char r[24]; int m = 0; uint64_t u = v < 0 ? (uint64_t)-v : (uint64_t)v;
    if (v < 0) tx_c(t, '-');
    do { r[m++] = (char)('0' + u % 10); u /= 10; } while (u);
    while (m) tx_c(t, r[--m]);
}
void tx_hex(struct tx *t, uint32_t v, int dig) { for (int i = dig - 1; i >= 0; i--) tx_c(t, "0123456789ABCDEF"[(v >> (i * 4)) & 15]); }
void tx_libera(struct tx *t) { if (t->d) deco_free(t->d); t->d = 0; t->n = t->cap = 0; }

uint32_t dl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
void dcp(char *d, const char *s, uint32_t cap) { uint32_t k = 0; if (!cap) return; while (s && s[k] && k + 1 < cap) { d[k] = s[k]; k++; } d[k] = 0; }
int dig(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
void dzero(void *p, uint32_t n) { uint8_t *b = (uint8_t *)p; while (n--) *b++ = 0; }
void dmov(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }
void derr(char *err, uint32_t cap, const char *a, const char *b, const char *c)
{
    if (!err || !cap) return;
    struct tx t; dzero(&t, sizeof t); tx_pon(&t, a); tx_pon(&t, b); tx_pon(&t, c);
    dcp(err, t.d ? t.d : "", cap); tx_libera(&t);
}

/* ================================================================ los archivos de la carpeta, en memoria */
int mfs_pon(struct mfs *m, const char *ruta, uint8_t *d, uint32_t n)
{
    for (uint32_t i = 0; i < m->n; i++) if (dig(m->a[i].ruta, ruta)) { if (m->a[i].d) deco_free(m->a[i].d); m->a[i].d = d; m->a[i].n = n; return 0; }
    if (m->n >= MFS_MAX) { deco_free(d); return -1; }
    dcp(m->a[m->n].ruta, ruta, sizeof m->a[0].ruta); m->a[m->n].d = d; m->a[m->n].n = n; m->n++;
    return 0;
}
int mfs_texto(struct mfs *m, const char *ruta, struct tx *t)
{
    if (t->err) { tx_libera(t); return -1; }
    uint8_t *d = (uint8_t *)t->d; uint32_t n = t->n; t->d = 0; t->n = t->cap = 0;
    if (!d) { d = (uint8_t *)deco_alloc(1); if (!d) return -1; }
    return mfs_pon(m, ruta, d, n);
}
int mfs_png(struct mfs *m, const char *ruta, const uint32_t *px, uint32_t w, uint32_t h)
{
    uint32_t n = 0; uint8_t *d = deco_png_hace(px, w, h, &n);
    if (!d) return -1;
    return mfs_pon(m, ruta, d, n);
}
void mfs_libera(struct mfs *m) { for (uint32_t i = 0; i < m->n; i++) if (m->a[i].d) deco_free(m->a[i].d); m->n = 0; }
static int mfs_lee(void *ctx, const char *ruta, uint8_t **d)
{
    struct mfs *m = (struct mfs *)ctx;
    for (uint32_t i = 0; i < m->n; i++) if (dig(m->a[i].ruta, ruta)) {
        uint8_t *c = (uint8_t *)deco_alloc(m->a[i].n + 1); if (!c) return DECO_E_MEMORIA;
        dmov(c, m->a[i].d, m->a[i].n); c[m->a[i].n] = 0; *d = c; return (int)m->a[i].n;
    }
    return DECO_E_LEE;
}
static int mfs_escribe(void *ctx, const char *ruta, const uint8_t *d, uint32_t n)
{
    uint8_t *c = (uint8_t *)deco_alloc(n ? n : 1); if (!c) return DECO_E_MEMORIA;
    dmov(c, d, n);
    return mfs_pon((struct mfs *)ctx, ruta, c, n);
}

/* ================================================================ sumas */
uint32_t deco_crc32(const uint8_t *d, uint32_t n)
{
    uint32_t c = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < n; i++) { c ^= d[i]; for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1))); }
    return ~c;
}
void deco_sha256(const uint8_t *d, uint32_t n, uint8_t o[32]) { sha256(d, n, o); }
void tx_sha(struct tx *t, const uint8_t *d, uint32_t n) { uint8_t h[32]; deco_sha256(d, n, h); for (int i = 0; i < 32; i++) tx_hex(t, h[i], 2); }

/* ================================================================ tiles */
static const uint8_t NEOFIX_COL[4] = { 0x10, 0x18, 0x00, 0x08 };     /* SOMA_787: la capa fija de la Neo Geo, por pares de columnas */
void teja_lee(int fmt, const uint8_t *b, uint8_t *idx)
{
    if (fmt == TEJA_NEOFIX) {                                             /* SOMA_787: cada byte, dos pixeles (el de la izquierda abajo) */
        for (int y = 0; y < 8; y++) for (int k = 0; k < 4; k++) { uint8_t d = b[NEOFIX_COL[k] + y]; idx[y * 8 + k * 2] = d & 15; idx[y * 8 + k * 2 + 1] = d >> 4; }
    } else if (fmt == TEJA_NEOSPR) {                                      /* SOMA_787: 4 bytes por fila de 8 (planos 0, 2, 1, 3; bit 0 a la izquierda) */
        for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) { const uint8_t *s = b + (x < 8 ? 0x40 : 0) + y * 4; int k = x & 7; idx[y * 16 + x] = (uint8_t)((s[0] >> k & 1) | (s[2] >> k & 1) << 1 | (s[1] >> k & 1) << 2 | (s[3] >> k & 1) << 3); }
    } else if (fmt == TEJA_PCESPR) {                                             /* SOMA_780: 16x16, cuatro planos de 16 palabras */
        for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) { int v = 0; for (int p = 0; p < 4; p++) { uint32_t k = (uint32_t)(p * 16 + y) * 2; uint16_t w = (uint16_t)(b[k] | b[k + 1] << 8); v |= (w >> (15 - x) & 1) << p; } idx[y * 16 + x] = (uint8_t)v; }
    } else if (fmt == TEJA_1BPP) {                                        /* SOMA_782: un byte por fila, el bit 7 a la izquierda */
        for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) idx[y * 8 + x] = (uint8_t)(b[y] >> (7 - x) & 1);
    } else if (fmt == TEJA_GBA) {                                         /* SOMA_781: 4 bits, el pixel de la izquierda abajo */
        for (int i = 0; i < 32; i++) { idx[i * 2] = (uint8_t)(b[i] & 15); idx[i * 2 + 1] = (uint8_t)(b[i] >> 4); }
    } else if (fmt == TEJA_NES) {                                                /* SOMA_777: el plano bajo (8 bytes) y luego el alto */
        for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) idx[y * 8 + x] = (uint8_t)((b[y] >> (7 - x) & 1) | (b[y + 8] >> (7 - x) & 1) << 1);
    } else if (fmt == TEJA_SMS) {                                         /* SOMA_778: cada fila, sus cuatro planos */
        for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) { int s = 7 - x; idx[y * 8 + x] = (uint8_t)((b[y * 4] >> s & 1) | (b[y * 4 + 1] >> s & 1) << 1 | (b[y * 4 + 2] >> s & 1) << 2 | (b[y * 4 + 3] >> s & 1) << 3); }
    } else if (fmt == TEJA_SNES) {                                        /* SOMA_779: planos 0/1 por filas y luego 2/3 */
        for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) { int s = 7 - x; idx[y * 8 + x] = (uint8_t)((b[y * 2] >> s & 1) | (b[y * 2 + 1] >> s & 1) << 1 | (b[16 + y * 2] >> s & 1) << 2 | (b[16 + y * 2 + 1] >> s & 1) << 3); }
    } else if (fmt == TEJA_NGP) {                                         /* SOMA_793: una palabra por fila; el pixel de la izquierda arriba */
        for (int y = 0; y < 8; y++) { uint16_t w = (uint16_t)(b[y * 2] | b[y * 2 + 1] << 8); for (int x = 0; x < 8; x++) idx[y * 8 + x] = (uint8_t)(w >> (2 * (7 - x)) & 3); }
    } else if (fmt == TEJA_2BPP) {
        for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) idx[y * 8 + x] = (uint8_t)((b[y * 2] >> (7 - x) & 1) | (b[y * 2 + 1] >> (7 - x) & 1) << 1);
    } else {
        for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) { uint8_t v = b[y * 4 + x / 2]; idx[y * 8 + x] = (uint8_t)(x & 1 ? v & 15 : v >> 4); }
    }
}
void teja_pon(int fmt, const uint8_t *idx, uint8_t *b)
{
    if (fmt == TEJA_NEOFIX) {
        for (int y = 0; y < 8; y++) for (int k = 0; k < 4; k++) b[NEOFIX_COL[k] + y] = (uint8_t)((idx[y * 8 + k * 2] & 15) | (idx[y * 8 + k * 2 + 1] & 15) << 4);
    } else if (fmt == TEJA_NEOSPR) {
        for (int i = 0; i < 128; i++) b[i] = 0;
        for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) { uint8_t *s = b + (x < 8 ? 0x40 : 0) + y * 4; int k = x & 7, v = idx[y * 16 + x];
            s[0] |= (uint8_t)((v & 1) << k); s[2] |= (uint8_t)((v >> 1 & 1) << k); s[1] |= (uint8_t)((v >> 2 & 1) << k); s[3] |= (uint8_t)((v >> 3 & 1) << k); }
    } else if (fmt == TEJA_PCESPR) {
        for (int p = 0; p < 4; p++) for (int y = 0; y < 16; y++) { uint16_t w = 0; for (int x = 0; x < 16; x++) w |= (uint16_t)((idx[y * 16 + x] >> p & 1) << (15 - x)); uint32_t k = (uint32_t)(p * 16 + y) * 2; b[k] = (uint8_t)w; b[k + 1] = (uint8_t)(w >> 8); }
    } else if (fmt == TEJA_1BPP) {
        for (int y = 0; y < 8; y++) { uint8_t v = 0; for (int x = 0; x < 8; x++) v |= (uint8_t)((idx[y * 8 + x] & 1) << (7 - x)); b[y] = v; }
    } else if (fmt == TEJA_GBA) {
        for (int i = 0; i < 32; i++) b[i] = (uint8_t)((idx[i * 2] & 15) | (idx[i * 2 + 1] & 15) << 4);
    } else if (fmt == TEJA_NES) {
        for (int y = 0; y < 8; y++) { uint8_t lo = 0, hi = 0; for (int x = 0; x < 8; x++) { lo |= (uint8_t)((idx[y * 8 + x] & 1) << (7 - x)); hi |= (uint8_t)((idx[y * 8 + x] >> 1 & 1) << (7 - x)); } b[y] = lo; b[y + 8] = hi; }
    } else if (fmt == TEJA_SMS) {
        for (int y = 0; y < 8; y++) for (int p = 0; p < 4; p++) { uint8_t v = 0; for (int x = 0; x < 8; x++) v |= (uint8_t)((idx[y * 8 + x] >> p & 1) << (7 - x)); b[y * 4 + p] = v; }
    } else if (fmt == TEJA_SNES) {
        for (int y = 0; y < 8; y++) for (int p = 0; p < 4; p++) { uint8_t v = 0; for (int x = 0; x < 8; x++) v |= (uint8_t)((idx[y * 8 + x] >> p & 1) << (7 - x)); b[(p >> 1) * 16 + y * 2 + (p & 1)] = v; }
    } else if (fmt == TEJA_NGP) {
        for (int y = 0; y < 8; y++) { uint16_t w = 0; for (int x = 0; x < 8; x++) w |= (uint16_t)((idx[y * 8 + x] & 3) << (2 * (7 - x))); b[y * 2] = (uint8_t)w; b[y * 2 + 1] = (uint8_t)(w >> 8); }
    } else if (fmt == TEJA_2BPP) {
        for (int y = 0; y < 8; y++) { uint8_t lo = 0, hi = 0; for (int x = 0; x < 8; x++) { lo |= (uint8_t)((idx[y * 8 + x] & 1) << (7 - x)); hi |= (uint8_t)((idx[y * 8 + x] >> 1 & 1) << (7 - x)); } b[y * 2] = lo; b[y * 2 + 1] = hi; }
    } else {
        for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x += 2) b[y * 4 + x / 2] = (uint8_t)((idx[y * 8 + x] & 15) << 4 | (idx[y * 8 + x + 1] & 15));
    }
}
uint32_t teja_bytes(int fmt) { return fmt == TEJA_1BPP ? 8 : fmt == TEJA_PCESPR || fmt == TEJA_NEOSPR ? 128 : fmt == TEJA_4BPP || fmt == TEJA_SMS || fmt == TEJA_SNES || fmt == TEJA_GBA || fmt == TEJA_NEOFIX ? 32 : 16; }
int teja_colores(int fmt) { return fmt == TEJA_1BPP ? 2 : fmt == TEJA_4BPP || fmt == TEJA_SMS || fmt == TEJA_SNES || fmt == TEJA_PCESPR || fmt == TEJA_GBA || fmt == TEJA_NEOFIX || fmt == TEJA_NEOSPR ? 16 : 4; }
int teja_lado(int fmt) { return fmt == TEJA_PCESPR || fmt == TEJA_NEOSPR ? 16 : 8; }          /* SOMA_780: los patrones de sprite de la PC Engine son de 16x16 */
/* el color de la lista mas parecido */
int color_cerca(uint32_t c, const uint32_t *col, int n)
{
    int m = 0; int32_t mejor = 0x7FFFFFFF;
    for (int i = 0; i < n; i++) {
        int32_t dr = (int32_t)(c >> 16 & 255) - (int32_t)(col[i] >> 16 & 255), dg = (int32_t)(c >> 8 & 255) - (int32_t)(col[i] >> 8 & 255), db = (int32_t)(c & 255) - (int32_t)(col[i] & 255);
        int32_t d = dr * dr + dg * dg + db * db;
        if (d < mejor) { mejor = d; m = i; }
    }
    return m;
}
uint32_t fnv(const uint8_t *p, uint32_t n) { uint32_t h = 2166136261u; for (uint32_t i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; } return h; }
/* una hoja de tiles (16 por fila) -> PNG en ARGB, con sus colores; los huecos del final, a cuadros */
uint32_t *hoja_hace(int fmt, const uint8_t *d, uint32_t ntejas, const uint32_t *col, uint32_t *w, uint32_t *h)
{
    uint32_t filas = (ntejas + 15) / 16, L = (uint32_t)teja_lado(fmt); if (!filas) filas = 1;
    *w = 16 * L; *h = filas * L;
    uint32_t *px = (uint32_t *)deco_alloc(*w * *h * 4); if (!px) return 0;
    for (uint32_t t = 0; t < filas * 16; t++) {
        uint32_t tx0 = (t % 16) * L, ty0 = (t / 16) * L; uint8_t idx[256];
        if (t < ntejas) teja_lee(fmt, d + t * teja_bytes(fmt), idx);
        for (uint32_t y = 0; y < L; y++) for (uint32_t x = 0; x < L; x++)
            px[(ty0 + y) * *w + tx0 + x] = t < ntejas ? col[idx[y * L + x]] : (((x >> 2) ^ (y >> 2)) & 1 ? 0xFF303040u : 0xFF202030u);
    }
    return px;
}

/* ================================================================ el ensamblador */
#define SIM_MAX_INI 4096
static uint32_t shash(const char *s) { uint32_t h = 2166136261u; while (*s) { h ^= (uint8_t)*s++; h *= 16777619u; } return h; }
static int sim_busca(struct ens *e, const char *n, int32_t *v)
{
    if (!e->sim_cap) return -1;
    uint32_t i = shash(n) & (e->sim_cap - 1);
    while (e->sim[i].nombre[0]) { if (dig(e->sim[i].nombre, n)) { *v = e->sim[i].v; return 0; } i = (i + 1) & (e->sim_cap - 1); }
    return -1;
}
static int sim_fn(void *ctx, const char *n, int32_t *v)
{
    struct ens *e = (struct ens *)ctx;
    int r = sim_busca(e, n, v);
    if (r && e->pasada == 2 && !e->falta) { e->falta = 1; dcp(e->falta_n, n, sizeof e->falta_n); }
    return r;
}
static int sim_pon(struct ens *e, const char *n, int32_t v)
{
    if (dl(n) >= sizeof e->sim[0].nombre) return -2;
    if ((e->sim_n + 1) * 2 > e->sim_cap) {
        uint32_t nc = e->sim_cap ? e->sim_cap * 2 : SIM_MAX_INI;
        struct simbolo *s = (struct simbolo *)deco_alloc(nc * (uint32_t)sizeof *s);
        if (!s) return -3;
        dzero(s, nc * (uint32_t)sizeof *s);
        for (uint32_t i = 0; i < e->sim_cap; i++) if (e->sim[i].nombre[0]) {
            uint32_t j = shash(e->sim[i].nombre) & (nc - 1);
            while (s[j].nombre[0]) j = (j + 1) & (nc - 1);
            s[j] = e->sim[i];
        }
        if (e->sim) deco_free(e->sim);
        e->sim = s; e->sim_cap = nc;
    }
    uint32_t i = shash(n) & (e->sim_cap - 1);
    while (e->sim[i].nombre[0]) { if (dig(e->sim[i].nombre, n)) return e->sim[i].v == v ? 0 : -1; i = (i + 1) & (e->sim_cap - 1); }
    dcp(e->sim[i].nombre, n, sizeof e->sim[0].nombre); e->sim[i].v = v; e->sim_n++;
    return 0;
}
static int es_ident(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.'; }
static int mi(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int palabra(const char *l, const char *w, const char **resto)
{
    uint32_t i = 0; while (w[i] && mi(l[i]) == w[i]) i++;
    if (w[i] || es_ident(l[i])) return 0;
    *resto = l + i; return 1;
}
const struct deco_mira *deco_mira;                                        /* SOMA_1434_NEOGEO_DESMONTADO: ver deco_int.h */
static void ens_error(struct ens *e, const char *que)
{
    if (e->err_ya) return;
    e->err_ya = 1;
    struct tx t; dzero(&t, sizeof t);
    tx_pon(&t, e->archivo); tx_pon(&t, ", l\303\255nea "); tx_num(&t, e->linea); tx_pon(&t, ": "); tx_pon(&t, que);
    dcp(e->err, t.d ? t.d : que, sizeof e->err); tx_libera(&t);
}
static void emite(struct ens *e, uint8_t b)
{
    if (e->pasada == 2) {
        if (e->rpos >= e->rom_tam) { ens_error(e, "se sale de la ROM"); return; }
        if (e->escrito[e->rpos >> 3] & (1u << (e->rpos & 7))) { ens_error(e, "este byte de la ROM ya lo escribio otro trozo"); return; }
        e->escrito[e->rpos >> 3] |= (uint8_t)(1u << (e->rpos & 7));
        e->rom[e->rpos] = b;
    }
    e->rpos++; e->pc++;
}
/* la cadena entre comillas -> ruta. 0 bien */
static int cadena(const char **ps, char *o, uint32_t cap)
{
    const char *s = *ps; while (*s == ' ' || *s == '\t') s++;
    if (*s != '"') return -1;
    s++; uint32_t k = 0;
    while (*s && *s != '"') { if (k + 1 < cap) o[k++] = *s; s++; }
    if (*s != '"') return -1;
    o[k] = 0; *ps = s + 1;
    for (uint32_t i = 0; o[i]; i++) if (o[i] == '.' && o[i + 1] == '.') return -1;   /* nada fuera de la carpeta */
    if (o[0] == '/') return -1;
    return 0;
}
static const char *salta(const char *s) { while (*s == ' ' || *s == '\t') s++; return s; }
/* SOMA_1434: los n bytes que tocan ahora, si quien mira ya los tiene. 1: puestos */
static int ya_esta(struct ens *e, const char *ruta, uint32_t n)
{
    if (!deco_mira || !deco_mira->ya || e->pasada != 2 || !n || e->rpos > e->rom_tam || n > e->rom_tam - e->rpos) return 0;
    for (uint32_t i = 0; i < n; i++) if (e->escrito[(e->rpos + i) >> 3] & (1u << ((e->rpos + i) & 7))) return 0;
    if (!deco_mira->ya(deco_mira->ctx, ruta, e->rpos, e->rom + e->rpos, n)) return 0;
    for (uint32_t i = 0; i < n; i++) e->escrito[(e->rpos + i) >> 3] |= (uint8_t)(1u << ((e->rpos + i) & 7));
    e->rpos += n; e->pc += n; return 1;
}
/* un archivo con tiles (PNG con sus colores en vistas o los grises de siempre) -> bytes */
static int incluye_png(struct ens *e, const char *ruta, int fmt, int32_t ntejas, const char *resto)
{
    uint32_t tb = teja_bytes(fmt);
    if (ntejas <= 0 || ntejas > 65536) { ens_error(e, "incpng: falta el numero de tiles"); return -1; }
    if (e->pasada == 1) { e->rpos += (uint32_t)ntejas * tb; e->pc += (uint32_t)ntejas * tb; return 0; }
    if (ya_esta(e, ruta, (uint32_t)ntejas * tb)) return 0;               /* SOMA_1434 */
    /* los colores: los que vengan detras ("#FFFFFF #AAAAAA ..."), o los grises */
    uint32_t col[16]; int nc = teja_colores(fmt);
    for (int i = 0; i < nc; i++) { uint32_t g = (uint32_t)(255 - i * 255 / (nc - 1)); col[i] = 0xFF000000u | g << 16 | g << 8 | g; }
    { const char *s = resto; int i = 0;
      while (*s && i < nc) { s = salta(s); if (*s == ',') { s++; continue; } if (*s != '#') break; s++; uint32_t v = 0; for (int k = 0; k < 6; k++) { int c = mi(s[k]); v = v * 16 + (uint32_t)(c >= 'a' ? c - 'a' + 10 : c - '0'); } col[i++] = 0xFF000000u | v; s += 6; } }
    uint8_t *d = 0; int n = e->es->lee(e->es->ctx, ruta, &d);
    if (n < 0) { ens_error(e, "incpng: no encuentro el archivo"); return -1; }
    uint32_t w, h; const char *pe = 0;
    uint32_t *px = deco_png_lee(d, (uint32_t)n, &w, &h, &pe);
    deco_free(d);
    if (!px) { ens_error(e, pe ? pe : "incpng: PNG que no se entiende"); return -1; }
    uint32_t L = (uint32_t)teja_lado(fmt);
    if (w % L || h % L || (w / L) * (h / L) < (uint32_t)ntejas) { deco_free(px); ens_error(e, "incpng: el PNG ha cambiado de tamano"); return -1; }
    uint32_t por_fila = w / L;
    for (int32_t t = 0; t < ntejas; t++) {
        uint8_t idx[256], b[128];
        uint32_t x0 = ((uint32_t)t % por_fila) * L, y0 = ((uint32_t)t / por_fila) * L;
        for (uint32_t y = 0; y < L; y++) for (uint32_t x = 0; x < L; x++) idx[y * L + x] = (uint8_t)color_cerca(px[(y0 + y) * w + x0 + x], col, nc);
        teja_pon(fmt, idx, b);
        for (uint32_t k = 0; k < tb; k++) emite(e, b[k]);
    }
    deco_free(px);
    return 0;
}
/* SOMA_786_DECO_A78: los graficos del 7800 van en paginas de 256 bytes (MARIA lee cada linea de una zona en la pagina siguiente). Una
 * hoja PNG es un trozo de varias paginas: una fila por pagina (arriba, la mas alta: la primera linea en pantalla) y los bytes de
 * izquierda a derecha, de 4 pixeles de 2 bits (a78) o de 8 de 1 bit (a78h), en grises (blanco el 0). "incpng ruta, a78, fila, n"
 * mete los n bytes de esa fila. */
static uint32_t a78_gris(int fmt, int v) { int nc = fmt == TEJA_A78H ? 2 : 4; uint32_t g = (uint32_t)(255 - v * 255 / (nc - 1)); return 0xFF000000u | g << 16 | g << 8 | g; }
void a78_fila_px(int fmt, const uint8_t *b, uint32_t n, uint32_t *px)
{
    for (uint32_t i = 0; i < n; i++) {
        if (fmt == TEJA_A78H) for (int k = 0; k < 8; k++) px[i * 8 + (uint32_t)k] = a78_gris(fmt, b[i] >> (7 - k) & 1);
        else for (int k = 0; k < 4; k++) px[i * 4 + (uint32_t)k] = a78_gris(fmt, b[i] >> (6 - 2 * k) & 3);
    }
}
int a78_fila_bytes(int fmt, const uint32_t *px, uint32_t n, uint8_t *b)
{
    uint32_t col[4]; int nc = fmt == TEJA_A78H ? 2 : 4, ppb = fmt == TEJA_A78H ? 8 : 4;
    for (int i = 0; i < nc; i++) col[i] = a78_gris(fmt, i);
    for (uint32_t i = 0; i < n; i++) {
        uint8_t v = 0;
        for (int k = 0; k < ppb; k++) { int c = color_cerca(px[i * (uint32_t)ppb + (uint32_t)k], col, nc); v = (uint8_t)(fmt == TEJA_A78H ? v | c << (7 - k) : v | c << (6 - 2 * k)); }
        b[i] = v;
    }
    return 0;
}
static int incluye_a78(struct ens *e, const char *ruta, int fmt, int32_t fila, int32_t n)
{
    if (n <= 0 || n > 256 || fila < 0 || fila > 255) { ens_error(e, "incpng a78: la fila o el numero de bytes no valen"); return -1; }
    if (e->pasada == 1) { e->rpos += (uint32_t)n; e->pc += (uint32_t)n; return 0; }
    uint8_t *d = 0; int dn = e->es->lee(e->es->ctx, ruta, &d);
    if (dn < 0) { ens_error(e, "incpng: no encuentro el archivo"); return -1; }
    uint32_t w, h; const char *pe = 0;
    uint32_t *px = deco_png_lee(d, (uint32_t)dn, &w, &h, &pe);
    deco_free(d);
    if (!px) { ens_error(e, pe ? pe : "incpng: PNG que no se entiende"); return -1; }
    uint32_t ppb = fmt == TEJA_A78H ? 8 : 4;
    if (w != (uint32_t)n * ppb || (uint32_t)fila >= h) { deco_free(px); ens_error(e, "incpng: el PNG ha cambiado de tamano"); return -1; }
    uint8_t b[256]; a78_fila_bytes(fmt, px + (uint32_t)fila * w, (uint32_t)n, b);
    for (int32_t i = 0; i < n; i++) emite(e, b[i]);
    deco_free(px);
    return 0;
}
/* SOMA_789_DECO_LYNX: un sprite del Lynx: "incpng ruta, lynx, bits, literal, bytes, lineas del cuadrante 1[, 2, 3, 4]". Si al lado
 * hay un .bin con los bytes de verdad y el dibujo no ha cambiado, salen esos; si no, se empaqueta de nuevo (deco_lynx.c), sin
 * pasarse de los bytes que tenia (lo que sobra, a cero: Suzy no lo lee). */
static int incluye_lynx(struct ens *e, const char *ruta, int bpp, int lit, int32_t n, int nq, const uint32_t *lq)
{
    if (bpp < 1 || bpp > 4 || lit < 0 || lit > 1 || n < 3 || n > 65536 || nq < 1 || nq > 4) { ens_error(e, "incpng lynx: los bits (1-4), literal (0 o 1), los bytes o las lineas no valen"); return -1; }
    if (e->pasada == 1) { e->rpos += (uint32_t)n; e->pc += (uint32_t)n; return 0; }
    uint8_t *d = 0; int dn = e->es->lee(e->es->ctx, ruta, &d);
    if (dn < 0) { ens_error(e, "incpng: no encuentro el archivo"); return -1; }
    uint32_t w, h; const char *pe = 0;
    uint32_t *px = deco_png_lee(d, (uint32_t)dn, &w, &h, &pe);
    deco_free(d);
    if (!px) { ens_error(e, pe ? pe : "incpng: PNG que no se entiende"); return -1; }
    uint32_t tl = 0; for (int q = 0; q < nq; q++) tl += lq[q];
    if (h != tl || !w || w > 512) { deco_free(px); ens_error(e, "incpng lynx: el PNG ha cambiado de tamaÃ±o (las lÃ­neas)"); return -1; }
    uint32_t col[17]; int nc = 1 << bpp;
    for (int i = 0; i < nc; i++) col[i] = lnx_gris(bpp, i);
    col[nc] = lnx_gris(bpp, 0xFF);
    uint8_t *ix = (uint8_t *)deco_alloc(w * h), *o = (uint8_t *)deco_alloc((uint32_t)n + 1024);
    if (!ix || !o) { if (ix) deco_free(ix); if (o) deco_free(o); deco_free(px); ens_error(e, "sin memoria"); return -1; }
    for (uint32_t i = 0; i < w * h; i++) { int k = color_cerca(px[i], col, nc + 1); ix[i] = (uint8_t)(k == nc ? 0xFF : k); }
    deco_free(px);
    int hecho = 0;
    char rb[128]; dcp(rb, ruta, sizeof rb); { uint32_t k = dl(rb); if (k > 4) { rb[k - 3] = 'b'; rb[k - 2] = 'i'; rb[k - 1] = 'n'; } }
    uint8_t *sb = 0; int sn = e->es->lee(e->es->ctx, rb, &sb);
    if (sn == n) {                                                       /* los bytes de verdad, si el dibujo es el mismo */
        uint8_t *t = (uint8_t *)deco_alloc(512 * 512); uint32_t tw, th, tq[4], tb; int tn;
        if (t && !lnx_spr_lee(sb, (uint32_t)sn, bpp, lit, t, 512, 512, &tw, &th, &tn, tq, &tb) && tw == w && th == h && tb == (uint32_t)n) {
            int ig = 1; for (uint32_t y = 0; y < h && ig; y++) for (uint32_t x = 0; x < w; x++) if (t[y * 512 + x] != ix[y * w + x]) { ig = 0; break; }
            if (ig) { for (int32_t i = 0; i < n; i++) emite(e, sb[i]); hecho = 1; }
        }
        if (t) deco_free(t);
    }
    if (sb) deco_free(sb);
    if (!hecho) {
        int k = lnx_spr_hace(ix, w, h, bpp, lit, nq, lq, o, (uint32_t)n + 1024);
        if (k < 0) { deco_free(ix); deco_free(o); ens_error(e, "incpng lynx: no se puede empaquetar el sprite (una lÃ­nea demasiado larga)"); return -1; }
        if (k > n) {
            struct tx t; dzero(&t, sizeof t); tx_pon(&t, "incpng lynx: el sprite nuevo ocupa "); tx_num(&t, (uint32_t)k); tx_pon(&t, " bytes y solo caben "); tx_num(&t, (uint32_t)n);
            ens_error(e, t.d ? t.d : "incpng lynx: no cabe"); tx_libera(&t); deco_free(ix); deco_free(o); return -1;
        }
        for (int i = 0; i < k; i++) emite(e, o[i]);
        for (int32_t i = k; i < n; i++) emite(e, 0);
    }
    deco_free(ix); deco_free(o);
    return 0;
}
/* SOMA_899_DECO_SLZ: graficos en SLZ: "incpng ruta, slz, bytes, tiles, desde, sal". Lo descomprimido de los bytes de verdad
 * (comprimidos.bin) lleva los tiles del PNG desde el byte sal (delante puede ir un mapa de tiles, que no cambia). Si el dibujo es el
 * mismo, van esos bytes; si no, se cambian los tiles y se comprime de nuevo, sin pasarse de los bytes que tenia (lo que sobra, a cero). */
static int incluye_slz(struct ens *e, const char *ruta, int32_t n, int32_t tejas, int32_t desde, int32_t sal)
{
    if (n < 3 || n > 0x100000 || tejas < 1 || tejas > 0x7FFF || desde < 0 || sal < 0) { ens_error(e, "incpng slz: los bytes, los tiles, desde o sal no valen"); return -1; }
    if (e->pasada == 1) { e->rpos += (uint32_t)n; e->pc += (uint32_t)n; return 0; }
    uint32_t tb = (uint32_t)tejas * 32;
    uint8_t *d = 0; int dn = e->es->lee(e->es->ctx, ruta, &d);
    if (dn < 0) { ens_error(e, "incpng: no encuentro el archivo"); return -1; }
    uint32_t w, h; const char *pe = 0;
    uint32_t *px = deco_png_lee(d, (uint32_t)dn, &w, &h, &pe);
    deco_free(d);
    if (!px) { ens_error(e, pe ? pe : "incpng: PNG que no se entiende"); return -1; }
    if (w % 8 || h % 8 || (w / 8) * (h / 8) < (uint32_t)tejas) { deco_free(px); ens_error(e, "incpng: el PNG ha cambiado de tamano"); return -1; }
    uint32_t col[16]; for (int i = 0; i < 16; i++) { uint32_t g = (uint32_t)(255 - i * 255 / 15); col[i] = 0xFF000000u | g << 16 | g << 8 | g; }
    uint8_t *t = (uint8_t *)deco_alloc(tb), *full = (uint8_t *)deco_alloc(0x10000), *o = (uint8_t *)deco_alloc(0x18000);
    if (!t || !full || !o) { if (t) deco_free(t); if (full) deco_free(full); if (o) deco_free(o); deco_free(px); ens_error(e, "sin memoria"); return -1; }
    uint32_t por_fila = w / 8;
    for (uint32_t k = 0; k < (uint32_t)tejas; k++) {
        uint8_t idx[64]; uint32_t x0 = (k % por_fila) * 8, y0 = (k / por_fila) * 8;
        for (uint32_t y = 0; y < 8; y++) for (uint32_t x = 0; x < 8; x++) idx[y * 8 + x] = (uint8_t)color_cerca(px[(y0 + y) * w + x0 + x], col, 16);
        teja_pon(TEJA_4BPP, idx, t + k * 32);
    }
    deco_free(px);
    char rb[128]; dcp(rb, ruta, sizeof rb); { uint32_t k = dl(rb); while (k && rb[k - 1] != '/') k--; const char *cb = "comprimidos.bin"; for (uint32_t i = 0; cb[i] && k + 1 < sizeof rb; i++) rb[k++] = cb[i]; rb[k] = 0; }
    uint8_t *sb = 0; int sn = e->es->lee(e->es->ctx, rb, &sb);
    int fs = sn >= 0 && (uint32_t)desde + (uint32_t)n <= (uint32_t)sn ? md_slz_lee(sb + desde, (uint32_t)n, full, 0x10000, 0) : -1;
    if (fs < 0 || (uint32_t)sal + tb > (uint32_t)fs) { if (sb) deco_free(sb); deco_free(t); deco_free(full); deco_free(o); ens_error(e, "incpng slz: falta comprimidos.bin (o no es el de esta carpeta)"); return -1; }
    int igual = 1; for (uint32_t i = 0; i < tb && igual; i++) if (full[(uint32_t)sal + i] != t[i]) igual = 0;
    if (igual) for (int32_t i = 0; i < n; i++) emite(e, sb[desde + i]);
    else {
        dmov(full + sal, t, tb);
        int k = md_slz_hace(full, (uint32_t)fs, o, 0x18000);
        if (k < 0 || k > n) {
            struct tx m; dzero(&m, sizeof m); tx_pon(&m, "incpng: el dibujo nuevo comprimido (SLZ) ocupa "); tx_num(&m, k < 0 ? 0 : (uint32_t)k); tx_pon(&m, " bytes y solo caben "); tx_num(&m, (uint32_t)n);
            tx_pon(&m, " (dibuja algo m\303\241s sencillo: lo que se repite comprime mejor)");
            ens_error(e, m.d ? m.d : "incpng: no cabe"); tx_libera(&m); deco_free(sb); deco_free(t); deco_free(full); deco_free(o); return -1;
        }
        for (int i = 0; i < k; i++) emite(e, o[i]);
        for (int32_t i = k; i < n; i++) emite(e, 0);
    }
    deco_free(sb); deco_free(t); deco_free(full); deco_free(o);
    return 0;
}
/* SOMA_898_DECO_TABLAS: graficos con la compresion propia de un juego (la leyo su propia rutina): "incpng ruta, juego, bytes, tiles,
 * desde, firma". Si el dibujo del PNG sigue siendo el que salio (la firma), van los bytes de verdad de comprimidos.bin; esa
 * compresion no se sabe rehacer, asi que un dibujo cambiado no se puede montar (se dice). */
static int incluye_juego(struct ens *e, const char *ruta, int32_t n, int32_t tejas, int32_t desde, uint32_t firma)
{
    if (n < 1 || n > 0x100000 || tejas < 1 || tejas > 0x7FFF || desde < 0) { ens_error(e, "incpng juego: los bytes, los tiles o desde no valen"); return -1; }
    if (e->pasada == 1) { e->rpos += (uint32_t)n; e->pc += (uint32_t)n; return 0; }
    uint32_t tb = (uint32_t)tejas * 32;
    uint8_t *d = 0; int dn = e->es->lee(e->es->ctx, ruta, &d);
    if (dn < 0) { ens_error(e, "incpng: no encuentro el archivo"); return -1; }
    uint32_t w, h; const char *pe = 0;
    uint32_t *px = deco_png_lee(d, (uint32_t)dn, &w, &h, &pe);
    deco_free(d);
    if (!px) { ens_error(e, pe ? pe : "incpng: PNG que no se entiende"); return -1; }
    if (w % 8 || h % 8 || (w / 8) * (h / 8) < (uint32_t)tejas) { deco_free(px); ens_error(e, "incpng: el PNG ha cambiado de tamano"); return -1; }
    uint32_t col[16]; for (int i = 0; i < 16; i++) { uint32_t g = (uint32_t)(255 - i * 255 / 15); col[i] = 0xFF000000u | g << 16 | g << 8 | g; }
    uint8_t *t = (uint8_t *)deco_alloc(tb);
    if (!t) { deco_free(px); ens_error(e, "sin memoria"); return -1; }
    uint32_t por_fila = w / 8;
    for (uint32_t k = 0; k < (uint32_t)tejas; k++) {
        uint8_t idx[64]; uint32_t x0 = (k % por_fila) * 8, y0 = (k / por_fila) * 8;
        for (uint32_t y = 0; y < 8; y++) for (uint32_t x = 0; x < 8; x++) idx[y * 8 + x] = (uint8_t)color_cerca(px[(y0 + y) * w + x0 + x], col, 16);
        teja_pon(TEJA_4BPP, idx, t + k * 32);
    }
    deco_free(px);
    uint32_t f = fnv(t, tb); deco_free(t);
    if (f != firma) { ens_error(e, "incpng juego: este gr\303\241fico usa la compresi\303\263n propia del juego y a\303\272n no se sabe volver a comprimir: deja el PNG como estaba"); return -1; }
    char rb[128]; dcp(rb, ruta, sizeof rb); { uint32_t k = dl(rb); while (k && rb[k - 1] != '/') k--; const char *cb = "comprimidos.bin"; for (uint32_t i = 0; cb[i] && k + 1 < sizeof rb; i++) rb[k++] = cb[i]; rb[k] = 0; }
    uint8_t *sb = 0; int sn = e->es->lee(e->es->ctx, rb, &sb);
    if (sn < 0 || (uint32_t)desde + (uint32_t)n > (uint32_t)sn) { if (sb) deco_free(sb); ens_error(e, "incpng juego: falta comprimidos.bin (o no es el de esta carpeta)"); return -1; }
    for (int32_t i = 0; i < n; i++) emite(e, sb[desde + i]);
    deco_free(sb);
    return 0;
}
/* SOMA_889_DECO_MD_COMPRIMIDOS: graficos de la Mega Drive comprimidos: "incpng ruta, nemesis|kosinski, bytes, tiles, desde". El PNG
 * es lo descomprimido (16 grises, como 4bpp); los bytes de verdad estan en comprimidos.bin (en la misma carpeta que el PNG), desde
 * "desde". Si al descomprimirlos sale el mismo dibujo, van esos; si no, se comprime de nuevo, sin pasarse de los bytes que tenia
 * (lo que sobra, a cero: el juego no lo lee). */
static int incluye_comp(struct ens *e, const char *ruta, int kos, int32_t n, int32_t tejas, int32_t desde)
{
    if (n < 4 || n > 0x100000 || tejas < 1 || tejas > 0x7FFF || desde < 0) { ens_error(e, "incpng nemesis/kosinski: los bytes, los tiles o desde no valen"); return -1; }
    if (e->pasada == 1) { e->rpos += (uint32_t)n; e->pc += (uint32_t)n; return 0; }
    uint32_t tb = (uint32_t)tejas * 32;
    uint8_t *d = 0; int dn = e->es->lee(e->es->ctx, ruta, &d);
    if (dn < 0) { ens_error(e, "incpng: no encuentro el archivo"); return -1; }
    uint32_t w, h; const char *pe = 0;
    uint32_t *px = deco_png_lee(d, (uint32_t)dn, &w, &h, &pe);
    deco_free(d);
    if (!px) { ens_error(e, pe ? pe : "incpng: PNG que no se entiende"); return -1; }
    if (w % 8 || h % 8 || (w / 8) * (h / 8) < (uint32_t)tejas) { deco_free(px); ens_error(e, "incpng: el PNG ha cambiado de tamano"); return -1; }
    uint32_t col[16]; for (int i = 0; i < 16; i++) { uint32_t g = (uint32_t)(255 - i * 255 / 15); col[i] = 0xFF000000u | g << 16 | g << 8 | g; }
    uint8_t *t = (uint8_t *)deco_alloc(tb), *o = (uint8_t *)deco_alloc(tb + (uint32_t)n + 4096);
    if (!t || !o) { if (t) deco_free(t); if (o) deco_free(o); deco_free(px); ens_error(e, "sin memoria"); return -1; }
    uint32_t por_fila = w / 8;
    for (uint32_t k = 0; k < (uint32_t)tejas; k++) {
        uint8_t idx[64]; uint32_t x0 = (k % por_fila) * 8, y0 = (k / por_fila) * 8;
        for (uint32_t y = 0; y < 8; y++) for (uint32_t x = 0; x < 8; x++) idx[y * 8 + x] = (uint8_t)color_cerca(px[(y0 + y) * w + x0 + x], col, 16);
        teja_pon(TEJA_4BPP, idx, t + k * 32);
    }
    deco_free(px);
    int hecho = 0;
    char rb[128]; dcp(rb, ruta, sizeof rb); { uint32_t k = dl(rb); while (k && rb[k - 1] != '/') k--; const char *cb = "comprimidos.bin"; for (uint32_t i = 0; cb[i] && k + 1 < sizeof rb; i++) rb[k++] = cb[i]; rb[k] = 0; }
    uint8_t *sb = 0; int sn = e->es->lee(e->es->ctx, rb, &sb);
    if (sn >= 0 && (uint32_t)desde + (uint32_t)n <= (uint32_t)sn) {    /* los bytes de verdad, si el dibujo es el mismo */
        int x = kos ? md_kos_lee(sb + desde, (uint32_t)n, o, tb + 4096, 0) : md_nem_lee(sb + desde, (uint32_t)n, o, tb + 4096, 0, 0);
        int ig = x == (int)tb; for (uint32_t i = 0; ig && i < tb; i++) if (o[i] != t[i]) ig = 0;
        if (ig) { for (int32_t i = 0; i < n; i++) emite(e, sb[desde + i]); hecho = 1; }
    }
    if (sb) deco_free(sb);
    if (!hecho) {
        int k = kos ? md_kos_hace(t, tb, o, tb + (uint32_t)n + 4096) : md_nem_hace(t, (uint32_t)tejas, o, tb + (uint32_t)n + 4096);
        if (k < 0 || k > n) {
            struct tx m; dzero(&m, sizeof m); tx_pon(&m, "incpng: el dibujo nuevo comprimido ocupa "); tx_num(&m, k < 0 ? 0 : (uint32_t)k); tx_pon(&m, " bytes y solo caben "); tx_num(&m, (uint32_t)n);
            tx_pon(&m, " (dibuja algo m\303\241s sencillo: con menos colores distintos seguidos comprime mejor)");
            ens_error(e, m.d ? m.d : "incpng: no cabe"); tx_libera(&m); deco_free(t); deco_free(o); return -1;
        }
        for (int i = 0; i < k; i++) emite(e, o[i]);
        for (int32_t i = k; i < n; i++) emite(e, 0);
    }
    deco_free(t); deco_free(o);
    return 0;
}
/* SOMA_791_DECO_C64: sprites del C64: "incpng ruta, c64spr, n, mc, el byte 64 de cada uno menos del ultimo". El PNG lleva los n
 * sprites uno al lado de otro (24x21; los de 4 colores, con cada punto doble); cada uno da sus 63 bytes */
static int incluye_c64spr(struct ens *e, const char *ruta, int32_t n, int mc, const int32_t *relleno)
{
    if (n < 1 || n > 32 || mc < 0 || mc > 1) { ens_error(e, "incpng c64spr: el numero de sprites (1-32) o el 0/1 de los de 4 colores no valen"); return -1; }
    if (e->pasada == 1) { uint32_t b = (uint32_t)(n - 1) * 64 + 63; e->rpos += b; e->pc += b; return 0; }
    uint8_t *d = 0; int dn = e->es->lee(e->es->ctx, ruta, &d);
    if (dn < 0) { ens_error(e, "incpng: no encuentro el archivo"); return -1; }
    uint32_t w, h; const char *pe = 0;
    uint32_t *px = deco_png_lee(d, (uint32_t)dn, &w, &h, &pe);
    deco_free(d);
    if (!px) { ens_error(e, pe ? pe : "incpng: PNG que no se entiende"); return -1; }
    if (w != (uint32_t)n * 24 || h != 21) { deco_free(px); ens_error(e, "incpng c64spr: el PNG ha cambiado de tamaÃ±o"); return -1; }
    for (int32_t k = 0; k < n; k++) {
        uint8_t b[63]; c64_spr_bytes(px, w, (uint32_t)k * 24, mc, b);
        for (int i = 0; i < 63; i++) emite(e, b[i]);
        if (k + 1 < n) emite(e, (uint8_t)relleno[k]);
    }
    deco_free(px);
    return 0;
}
/* un archivo de texto con valores en hexadecimal ($7FFF o 7FFF), uno por linea o separados; cada uno de "ancho" bytes */
static int incluye_hex(struct ens *e, const char *ruta, int ancho, int32_t cuantos, int nibbles)
{
    if (cuantos <= 0) { ens_error(e, "falta cuantos valores"); return -1; }
    uint32_t bytes = nibbles ? (uint32_t)cuantos / 2 : (uint32_t)cuantos * (uint32_t)ancho;
    if (e->pasada == 1) { e->rpos += bytes; e->pc += bytes; return 0; }
    uint8_t *d = 0; int n = e->es->lee(e->es->ctx, ruta, &d);
    if (n < 0) { ens_error(e, "no encuentro el archivo"); return -1; }
    int32_t hechos = 0; uint8_t medio = 0; int lleva = 0;
    for (int i = 0; i < n && hechos < cuantos; ) {
        char c = (char)d[i];
        if (c == ';' || c == '#') { while (i < n && d[i] != '\n') i++; continue; }
        int h = mi(c); int esh = (h >= '0' && h <= '9') || (h >= 'a' && h <= 'f');
        if (c == '$') { i++; continue; }
        if (!esh) { i++; continue; }
        if (nibbles) {                                                  /* las ondas: 32 cifras de 4 bits */
            uint8_t v = (uint8_t)(h >= 'a' ? h - 'a' + 10 : h - '0');
            if (!lleva) { medio = (uint8_t)(v << 4); lleva = 1; } else { emite(e, (uint8_t)(medio | v)); lleva = 0; }
            hechos++; i++; continue;
        }
        uint32_t v = 0; int k = 0;
        while (i < n) { int x = mi((char)d[i]); if (!((x >= '0' && x <= '9') || (x >= 'a' && x <= 'f'))) break; v = v * 16 + (uint32_t)(x >= 'a' ? x - 'a' + 10 : x - '0'); i++; k++; }
        if (k > ancho * 2) { deco_free(d); ens_error(e, "un valor tiene demasiadas cifras"); return -1; }
        if (e->big) for (int b = ancho - 1; b >= 0; b--) emite(e, (uint8_t)(v >> (b * 8)));
        else for (int b = 0; b < ancho; b++) emite(e, (uint8_t)(v >> (b * 8)));
        hechos++;
    }
    deco_free(d);
    if (hechos < cuantos) { ens_error(e, "faltan valores en el archivo"); return -1; }
    return 0;
}
static int incluye_bin(struct ens *e, const char *ruta, int32_t cuantos)
{
    if (cuantos <= 0) { ens_error(e, "incbin: falta el tamano"); return -1; }
    if (e->pasada == 1) { e->rpos += (uint32_t)cuantos; e->pc += (uint32_t)cuantos; return 0; }
    if (ya_esta(e, ruta, (uint32_t)cuantos)) return 0;                   /* SOMA_1434 */
    uint8_t *d = 0; int n = e->es->lee(e->es->ctx, ruta, &d);
    if (n < cuantos) { if (d) deco_free(d); ens_error(e, "incbin: el archivo no esta o es mas corto"); return -1; }
    for (int32_t i = 0; i < cuantos; i++) emite(e, d[i]);
    deco_free(d);
    return 0;
}
static void linea(struct ens *e, char *l)
{
    /* fuera el comentario (lo que va tras ; fuera de comillas) */
    { int dentro = 0; for (char *p = l; *p; p++) { if (*p == '"') dentro = !dentro; else if (*p == ';' && !dentro) { *p = 0; break; } } }
    const char *s = salta(l);
    /* SOMA_1434_NEOGEO_DESMONTADO: "vidas equ $100234": un nombre para un numero o una direccion */
    { const char *p = s, *z = 0; while (es_ident(*p)) p++;
      if (p > s && (*p == ' ' || *p == '\t') && palabra(salta(p), "equ", &z)) {
          char n[64]; uint32_t k = (uint32_t)(p - s); if (k >= sizeof n) { ens_error(e, "nombre demasiado largo"); return; }
          for (uint32_t i = 0; i < k; i++) n[i] = s[i];
          n[k] = 0; int32_t v = 0; int sr = 0; if (deco_expr(&z, sim_fn, e, &v, &sr) || *salta(z)) { ens_error(e, "equ: falta el valor"); return; }
          if (sr) { ens_error(e, "equ: usa un nombre que todav\303\255a no ha salido"); return; }
          if (e->pasada == 1) { int r = sim_pon(e, n, v); if (r == -1) { ens_error(e, "ese nombre ya existe con otro valor"); return; } if (r < 0) { ens_error(e, "no caben mas etiquetas"); return; } }
          else if (e->cpu == ENS_68K && deco_mira && deco_mira->nombre) deco_mira->nombre(deco_mira->ctx, n, (uint32_t)v);
          return;
      } }
    /* etiqueta: nombre: */
    { const char *p = s; while (es_ident(*p)) p++;
      int seg_ = e->cpu == ENS_V30 && p - s == 2 && (s[1] == 's' || s[1] == 'S') && (s[0] == 'e' || s[0] == 'c' || s[0] == 's' || s[0] == 'd' || s[0] == 'E' || s[0] == 'C' || s[0] == 'S' || s[0] == 'D');   /* SOMA_788: es: cs: ss: ds: son prefijos del V30MZ */
      if (p > s && *p == ':' && !seg_) {
          char n[64]; uint32_t k = (uint32_t)(p - s); if (k >= sizeof n) { ens_error(e, "etiqueta demasiado larga"); return; }
          for (uint32_t i = 0; i < k; i++) n[i] = s[i];
          n[k] = 0;
          if (e->pasada == 1) { int r = sim_pon(e, n, (int32_t)e->pc); if (r == -1) { ens_error(e, "esta etiqueta ya existe en otro sitio"); return; } if (r < 0) { ens_error(e, "no caben mas etiquetas"); return; } }
          else { int32_t v; if (!sim_busca(e, n, &v) && v != (int32_t)e->pc) { ens_error(e, "la etiqueta se ha movido entre pasadas"); return; } if (e->cpu == ENS_68K && deco_mira && deco_mira->nombre) deco_mira->nombre(deco_mira->ctx, n, e->pc); }
          s = salta(p + 1);
      } }
    if (!*s) return;
    const char *r;
    if (palabra(s, "rom", &r)) { int32_t v; if (deco_expr(&r, 0, 0, &v, 0) || v < 0) { ens_error(e, "rom: falta el desplazamiento"); return; } e->rpos = (uint32_t)v; return; }
    if (palabra(s, "org", &r)) { int32_t v; if (deco_expr(&r, 0, 0, &v, 0) || v < 0) { ens_error(e, "org: falta la direccion"); return; } e->pc = (uint32_t)v; return; }
    if (palabra(s, "banco", &r)) return;                                /* informativo */
    if (palabra(s, "thumb", &r) && !*salta(r)) { e->modo = 1; return; } /* SOMA_781: el ARM7TDMI, en Thumb o en ARM */
    if (palabra(s, "arm", &r) && !*salta(r)) { e->modo = 0; return; }
    if (palabra(s, "cpu", &r)) {                                           /* SOMA_787: otro procesador desde aqui (la Neo Geo lleva 68000 y Z80) */
        const char *q = salta(r);
        if (palabra(q, "z80", &q)) { e->cpu = ENS_Z80; e->big = 0; return; }
        if (palabra(q, "68000", &q)) { e->cpu = ENS_68K; e->big = 1; return; }
        if (palabra(q, "sh2", &q)) { e->cpu = ENS_SH2; e->big = 1; return; }   /* SOMA_790: los SH-2 del 32X */
        ens_error(e, "cpu: z80, 68000 o sh2"); return;
    }
    if (palabra(s, "db", &r) || palabra(s, "dw", &r) || palabra(s, "dl", &r) || palabra(s, "dd", &r) || palabra(s, "dc.b", &r) || palabra(s, "dc.w", &r) || palabra(s, "dc.l", &r)) {   /* SOMA_781: dd, 4 bytes */   /* SOMA_734: dc.b/dc.w/dc.l (68000) */
        char t_ = mi(s[1]) == 'c' ? (char)mi(s[3]) : (char)mi(s[1]);
        int ancho = t_ == 'b' ? 1 : t_ == 'w' ? 2 : 4;
        if (e->cpu == ENS_65816 && t_ == 'l') ancho = 3;                     /* SOMA_779: dl, una direccion larga del 65C816 */
        for (;;) {
            r = salta(r); if (!*r) break;
            int parte = 0; if (*r == '<') { parte = 1; r++; } else if (*r == '>') { parte = 2; r++; }   /* SOMA_777: <x el byte bajo, >x el alto */
            int32_t v; int sr = 0; if (deco_expr(&r, sim_fn, e, &v, &sr)) { ens_error(e, "valor que no se entiende"); return; }
            if (parte == 1) v &= 0xFF; else if (parte == 2) v = (v >> 8) & 0xFF;
            if (sr && e->pasada == 2) { ens_error(e, "etiqueta que no existe"); return; }
            if (ancho == 1 && e->pasada == 2 && (v < -128 || v > 255)) { ens_error(e, "db: el valor no cabe en un byte"); return; }
            if (e->big) for (int b = ancho - 1; b >= 0; b--) emite(e, (uint8_t)(v >> (b * 8)));
            else for (int b = 0; b < ancho; b++) emite(e, (uint8_t)(v >> (b * 8)));
            r = salta(r); if (*r == ',') { r++; continue; }
            if (*r) { ens_error(e, "sobra algo detras de los valores"); return; }
            break;
        }
        return;
    }
    if (palabra(s, "ds", &r)) {
        int32_t n, v = 0; if (deco_expr(&r, 0, 0, &n, 0) || n < 0) { ens_error(e, "ds: falta cuantos"); return; }
        r = salta(r); if (*r == ',') { r++; if (deco_expr(&r, 0, 0, &v, 0)) { ens_error(e, "ds: el valor"); return; } }
        for (int32_t i = 0; i < n; i++) emite(e, (uint8_t)v);
        return;
    }
    if (palabra(s, "incpng", &r) || palabra(s, "incpal", &r) || palabra(s, "incwave", &r) || palabra(s, "incbin", &r)) {
        int tipo = mi(s[3]) == 'p' && mi(s[4]) == 'n' ? 0 : mi(s[3]) == 'p' ? 1 : mi(s[3]) == 'w' ? 2 : 3;
        char ruta[128]; if (cadena(&r, ruta, sizeof ruta)) { ens_error(e, "falta la ruta entre comillas (dentro de la carpeta)"); return; }
        r = salta(r); if (*r == ',') r = salta(r + 1);
        if (tipo == 0) {
            int fmt = -1;
            if (palabra(r, "2bpp", &r)) fmt = TEJA_2BPP; else if (palabra(r, "4bpp", &r)) fmt = TEJA_4BPP; else if (palabra(r, "nes", &r)) fmt = TEJA_NES; else if (palabra(r, "sms", &r)) fmt = TEJA_SMS;
            else if (palabra(r, "snes", &r)) fmt = TEJA_SNES;                  /* SOMA_779 */
            else if (palabra(r, "pcespr", &r)) fmt = TEJA_PCESPR;              /* SOMA_780: los sprites de 16x16 de la PC Engine */
            else if (palabra(r, "gba", &r)) fmt = TEJA_GBA;                    /* SOMA_781 */
            else if (palabra(r, "1bpp", &r)) fmt = TEJA_1BPP;                  /* SOMA_782: la Atari 2600 */
            else if (palabra(r, "neofix", &r)) fmt = TEJA_NEOFIX;              /* SOMA_787: la Neo Geo */
            else if (palabra(r, "neospr", &r)) fmt = TEJA_NEOSPR;
            else if (palabra(r, "ngp", &r)) fmt = TEJA_NGP;                    /* SOMA_793: la Neo Geo Pocket */
            else if (palabra(r, "a78h", &r)) fmt = TEJA_A78H;                  /* SOMA_786: el Atari 7800 (paginas de MARIA) */
            else if (palabra(r, "c64spr", &r)) {                                 /* SOMA_791: sprites del C64 */
                int32_t v[40]; int k = 0;
                while (k < 40) { r = salta(r); if (*r != ',') break; r++; if (deco_expr(&r, 0, 0, &v[k], 0)) { ens_error(e, "incpng c64spr: un n\303\272mero"); return; } k++; }
                if (k < 2 || k != v[0] + 1) { ens_error(e, "incpng c64spr: cu\303\241ntos, 0 o 1 y el byte de relleno de cada uno menos el \303\272ltimo"); return; }
                incluye_c64spr(e, ruta, v[0], (int)v[1], v + 2);
                return;
            }
            else if (palabra(r, "lynx", &r)) {                                   /* SOMA_789: un sprite del Lynx */
                int32_t v[8]; int k = 0;
                while (k < 8) { r = salta(r); if (*r != ',') break; r++; if (deco_expr(&r, 0, 0, &v[k], 0)) { ens_error(e, "incpng lynx: un nÃºmero"); return; } k++; }
                if (k < 4) { ens_error(e, "incpng lynx: faltan los bits, literal, los bytes y las lÃ­neas"); return; }
                uint32_t lq[4] = { 0, 0, 0, 0 }; for (int q = 3; q < k; q++) lq[q - 3] = (uint32_t)v[q];
                incluye_lynx(e, ruta, (int)v[0], (int)v[1], v[2], k - 3, lq);
                return;
            }
            else if (palabra(r, "slz", &r)) {                                    /* SOMA_899_DECO_SLZ */
                int32_t v[4]; for (int k = 0; k < 4; k++) { r = salta(r); if (*r == ',') r++; if (deco_expr(&r, 0, 0, &v[k], 0)) { ens_error(e, "incpng slz: faltan los bytes, los tiles, desde y sal"); return; } }
                incluye_slz(e, ruta, v[0], v[1], v[2], v[3]);
                return;
            }
            else if (palabra(r, "juego", &r)) {                                  /* SOMA_898_DECO_TABLAS: la compresion del juego */
                int32_t v[4]; for (int k = 0; k < 4; k++) { r = salta(r); if (*r == ',') r++; if (deco_expr(&r, 0, 0, &v[k], 0)) { ens_error(e, "incpng juego: faltan los bytes, los tiles, desde y la firma"); return; } }
                incluye_juego(e, ruta, v[0], v[1], v[2], (uint32_t)v[3]);
                return;
            }
            else if (palabra(r, "nemesis", &r) || palabra(r, "kosinski", &r)) {   /* SOMA_889: la Mega Drive, comprimidos */
                int kos = mi(r[-1]) == 'i';
                int32_t v[3]; for (int k = 0; k < 3; k++) { r = salta(r); if (*r == ',') r++; if (deco_expr(&r, 0, 0, &v[k], 0)) { ens_error(e, "incpng nemesis/kosinski: faltan los bytes, los tiles y desde"); return; } }
                incluye_comp(e, ruta, kos, v[0], v[1], v[2]);
                return;
            }
            else if (palabra(r, "a78", &r)) fmt = TEJA_A78;
            if (fmt == TEJA_A78 || fmt == TEJA_A78H) {
                int32_t fila, nb; r = salta(r); if (*r == ',') r++;
                if (deco_expr(&r, 0, 0, &fila, 0)) { ens_error(e, "incpng a78: falta la fila"); return; }
                r = salta(r); if (*r == ',') r++;
                if (deco_expr(&r, 0, 0, &nb, 0)) { ens_error(e, "incpng a78: falta el numero de bytes"); return; }
                incluye_a78(e, ruta, fmt, fila, nb);
                return;
            }
            if (fmt < 0) { ens_error(e, "incpng: 1bpp, 2bpp, 4bpp, nes, sms, snes, pcespr, gba, a78, a78h, neofix, neospr, ngp, lynx o c64spr"); return; }
            r = salta(r); if (*r == ',') r++;
            int32_t n; if (deco_expr(&r, 0, 0, &n, 0)) { ens_error(e, "incpng: falta el numero de tiles"); return; }
            incluye_png(e, ruta, fmt, n, r);
            return;
        }
        int32_t n; if (deco_expr(&r, 0, 0, &n, 0)) { ens_error(e, "falta cuantos"); return; }
        if (tipo == 1) incluye_hex(e, ruta, 2, n, 0);
        else if (tipo == 2) incluye_hex(e, ruta, 1, n, 1);
        else incluye_bin(e, ruta, n);
        return;
    }
    /* una instruccion */
    uint8_t o[24]; const char *ee = 0;
    e->falta = 0;
    int n = e->cpu == ENS_LR ? lr_ensambla(s, (uint16_t)e->pc, sim_fn, e, o, &ee) : e->cpu == ENS_6502 ? m65_ensambla(s, (uint16_t)e->pc, sim_fn, e, o, &ee)
          : e->cpu == ENS_Z80 ? z80_ensambla(s, (uint16_t)e->pc, sim_fn, e, o, &ee)
          : e->cpu == ENS_65816 ? m816_ensambla(s, e->pc, sim_fn, e, o, &ee)       /* SOMA_779 */
          : e->cpu == ENS_HUC ? huc_ensambla(s, (uint16_t)e->pc, sim_fn, e, o, &ee)  /* SOMA_780 */
          : e->cpu == ENS_ARM ? arm_ensambla(s, e->pc, e->modo, sim_fn, e, o, &ee)  /* SOMA_781 */
          : e->cpu == ENS_V30 ? v30_ensambla(s, (uint16_t)e->pc, sim_fn, e, o, &ee)  /* SOMA_788 */
          : e->cpu == ENS_C02 ? c02_ensambla(s, (uint16_t)e->pc, sim_fn, e, o, &ee)  /* SOMA_789: el 65SC02 del Lynx */
          : e->cpu == ENS_SH2 ? sh2_ensambla(s, e->pc, sim_fn, e, o, &ee)          /* SOMA_790: el SH-2 del 32X */
          : e->cpu == ENS_T900 ? t900_ensambla(s, e->pc, sim_fn, e, o, &ee)        /* SOMA_793: el TLCS-900/H de la Neo Geo Pocket */
          : m68_ensambla(s, e->pc, sim_fn, e, o, &ee);   /* SOMA_734: el 68000; SOMA_777: el 6502 */
    if (n <= 0) { ens_error(e, "no es una instrucci\303\263n ni una directiva que conozca"); return; }
    if (e->pasada == 2) {
        if (e->falta) { struct tx t; dzero(&t, sizeof t); tx_pon(&t, "la etiqueta "); tx_pon(&t, e->falta_n); tx_pon(&t, " no existe"); ens_error(e, t.d ? t.d : "etiqueta"); tx_libera(&t); return; }
        if (ee) { ens_error(e, ee); return; }
        if (e->cpu == ENS_68K && deco_mira && deco_mira->instr) deco_mira->instr(deco_mira->ctx, e->archivo, e->linea, e->pc, s, o, n);   /* SOMA_1434 */
    }
    for (int i = 0; i < n; i++) emite(e, o[i]);
}
/* una pasada sobre un archivo */
static void pasada(struct ens *e, const uint8_t *t, uint32_t n)
{
    e->linea = 0; e->modo = 0;                                           /* SOMA_781: cada archivo empieza en ARM */
    char l[512];
    for (uint32_t i = 0; i < n && !e->err_ya; ) {
        uint32_t k = 0;
        while (i < n && t[i] != '\n') { if (k + 1 < sizeof l && t[i] != '\r') l[k++] = (char)t[i]; i++; }
        i++; l[k] = 0; e->linea++;
        linea(e, l);
    }
}
/* ensambla los archivos (en orden) en la ROM de e. 0 bien */
int ens_monta(struct ens *e, const char *const *archivos, uint32_t narch)
{
    uint8_t **txt = (uint8_t **)deco_alloc(narch * (uint32_t)sizeof(uint8_t *)); int *tn = (int *)deco_alloc(narch * (uint32_t)sizeof(int));
    if (!txt || !tn) { if (txt) deco_free(txt); if (tn) deco_free(tn); dcp(e->err, "sin memoria", sizeof e->err); return DECO_E_MEMORIA; }
    for (uint32_t i = 0; i < narch; i++) txt[i] = 0;
    int r = 0;
    for (uint32_t i = 0; i < narch; i++) {
        tn[i] = e->es->lee(e->es->ctx, archivos[i], &txt[i]);
        if (tn[i] < 0) { derr(e->err, sizeof e->err, "Falta el archivo ", archivos[i], ""); r = DECO_E_LEE; goto fin; }
    }
    int cpu0 = e->cpu, big0 = e->big;                                   /* SOMA_787: cada archivo empieza con el procesador de la consola */
    for (e->pasada = 1; e->pasada <= 2; e->pasada++) {
        for (uint32_t i = 0; i < narch; i++) {
            e->archivo = archivos[i]; e->rpos = 0; e->pc = 0; e->cpu = cpu0; e->big = big0;
            pasada(e, txt[i], (uint32_t)tn[i]);
            if (e->err_ya) { r = DECO_E_ENSAMBLA; goto fin; }
        }
    }
fin:
    for (uint32_t i = 0; i < narch; i++) if (txt[i]) deco_free(txt[i]);
    deco_free(txt); deco_free(tn);
    return r;
}
void ens_libera(struct ens *e) { if (e->sim) deco_free(e->sim); e->sim = 0; e->sim_cap = e->sim_n = 0; if (e->escrito) deco_free(e->escrito); e->escrito = 0; }

/* ================================================================ las vistas (sprites y fondos) */
/* vistas.txt:
 *   vista <ruta.png> <2bpp|4bpp>
 *   c <x> <y> <desplazamiento en la ROM, hex> <flags: 1 espejo horizontal, 2 vertical> <hash de como se vio, hex> <colores...>
 * Un trozo cuyo dibujo ya no es el que se vio se vuelve a codificar (deshaciendo los espejos) y va a su tile de la ROM. */
struct cambio { uint32_t off, tb; uint8_t b[128]; char vista[48]; };   /* SOMA_779: tb, los bytes de su tile (cada vista con su formato) */
static uint32_t hexn(const char **ps)
{
    const char *s = salta(*ps); uint32_t v = 0;
    while (1) { int c = mi(*s); int h = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; if (h < 0) break; v = v * 16 + (uint32_t)h; s++; }
    *ps = s; return v;
}
static uint32_t decn(const char **ps) { const char *s = salta(*ps); uint32_t v = 0; while (*s >= '0' && *s <= '9') v = v * 10 + (uint32_t)(*s++ - '0'); *ps = s; return v; }
int vistas_aplica(const struct deco_es *es, uint8_t *rom, uint32_t rom_tam, uint32_t *cambios, char *err, uint32_t cap)
{
    *cambios = 0;
    uint8_t *t = 0; int n = es->lee(es->ctx, "vistas.txt", &t);
    if (n < 0) return 0;                                               /* sin vistas: nada que hacer */
    uint32_t ncam = 0, capc = 256; struct cambio *cam = (struct cambio *)deco_alloc(capc * (uint32_t)sizeof *cam);
    if (!cam) { deco_free(t); return DECO_E_MEMORIA; }
    char vista[128]; vista[0] = 0; int fmt = TEJA_2BPP; uint32_t *px = 0, w = 0, h = 0; int r = 0;
    for (int i = 0; i < n && !r; ) {
        char l[512]; uint32_t k = 0;
        while (i < n && t[i] != '\n') { if (k + 1 < sizeof l) l[k++] = (char)t[i]; i++; }
        i++; l[k] = 0;
        const char *s = salta(l), *q;
        if (palabra(s, "vista", &q)) {
            if (px) { deco_free(px); px = 0; }
            if (cadena(&q, vista, sizeof vista)) { q = salta(q); uint32_t j = 0; while (*q && *q != ' ' && j + 1 < sizeof vista) vista[j++] = *q++; vista[j] = 0; }
            q = salta(q); fmt = palabra(q, "4bpp", &q) ? TEJA_4BPP : palabra(q, "nes", &q) ? TEJA_NES : palabra(q, "snes", &q) ? TEJA_SNES : palabra(q, "sms", &q) ? TEJA_SMS : palabra(q, "pcespr", &q) ? TEJA_PCESPR : palabra(q, "gba", &q) ? TEJA_GBA : palabra(q, "1bpp", &q) ? TEJA_1BPP : palabra(q, "neofix", &q) ? TEJA_NEOFIX : palabra(q, "neospr", &q) ? TEJA_NEOSPR : palabra(q, "ngp", &q) ? TEJA_NGP : TEJA_2BPP;
            uint8_t *d = 0; int dn = es->lee(es->ctx, vista, &d);
            if (dn < 0) continue;                                       /* la borraron: no se cambia nada */
            const char *pe = 0; px = deco_png_lee(d, (uint32_t)dn, &w, &h, &pe); deco_free(d);
            if (!px) { derr(err, cap, vista, ": ", pe ? pe : "no se puede leer"); r = DECO_E_FORMATO; }
            continue;
        }
        if (s[0] != 'c' || s[1] != ' ' || !px) continue;
        q = s + 1;
        uint32_t x = decn(&q), y = decn(&q), off = hexn(&q), fl = hexn(&q), hv = hexn(&q);
        uint32_t col[16]; int nc = 0; while (nc < 16) { q = salta(q); if (!*q) break; col[nc++] = 0xFF000000u | hexn(&q); }
        uint32_t L = (uint32_t)teja_lado(fmt);                           /* SOMA_780: 8 o 16 */
        if (nc < 2 || x + L > w || y + L > h || off + teja_bytes(fmt) > rom_tam) continue;
        uint8_t idx[256], o[256];
        for (uint32_t yy = 0; yy < L; yy++) for (uint32_t xx = 0; xx < L; xx++) idx[yy * L + xx] = (uint8_t)color_cerca(px[(y + yy) * w + x + xx], col, nc);
        if (fnv(idx, L * L) == hv) continue;                            /* como se vio: sin cambios */
        for (uint32_t yy = 0; yy < L; yy++) for (uint32_t xx = 0; xx < L; xx++) o[(fl & 2 ? L - 1 - yy : yy) * L + (fl & 1 ? L - 1 - xx : xx)] = idx[yy * L + xx];
        uint8_t b[128]; teja_pon(fmt, o, b);
        uint32_t tb = teja_bytes(fmt);
        int ya = 0;
        for (uint32_t c = 0; c < ncam; c++) if (cam[c].off == off) {
            ya = 1;
            for (uint32_t z = 0; z < tb; z++) if (cam[c].b[z] != b[z]) {
                struct tx e_; dzero(&e_, sizeof e_);
                tx_pon(&e_, "El tile $"); tx_hex(&e_, off, 6); tx_pon(&e_, " se ha dibujado distinto en "); tx_pon(&e_, cam[c].vista); tx_pon(&e_, " y en "); tx_pon(&e_, vista);
                tx_pon(&e_, ": deja uno de los dos como estaba.");
                dcp(err, e_.d ? e_.d : "", cap); tx_libera(&e_); r = DECO_E_FORMATO; break;
            }
            break;
        }
        if (ya || r) continue;
        if (ncam >= capc) {
            struct cambio *nc2 = (struct cambio *)deco_alloc(capc * 2 * (uint32_t)sizeof *cam);
            if (!nc2) { r = DECO_E_MEMORIA; break; }
            dmov(nc2, cam, ncam * (uint32_t)sizeof *cam); deco_free(cam); cam = nc2; capc *= 2;
        }
        cam[ncam].off = off; cam[ncam].tb = tb; dmov(cam[ncam].b, b, tb); dcp(cam[ncam].vista, vista, sizeof cam[0].vista); ncam++;
    }
    if (!r) for (uint32_t c = 0; c < ncam; c++) dmov(rom + cam[c].off, cam[c].b, cam[c].tb);
    *cambios = ncam;
    if (px) deco_free(px);
    deco_free(cam); deco_free(t);
    return r;
}

/* ================================================================ montar la ROM de una carpeta */
const uint8_t *(*deco_pide_bios)(const char *nombre, uint32_t *n);   /* SOMA_784 */
const char *deco_ext(int sis) { return sis == DECO_NGP ? "ngp" : sis == DECO_CPC ? "sna" : sis == DECO_C64 ? "prg" : sis == DECO_32X ? "32x" : sis == DECO_LYNX ? "lnx" : sis == DECO_WS ? "ws" : sis == DECO_NG ? "neo" : sis == DECO_A78 ? "a78" : sis == DECO_CV ? "col" : sis == DECO_MSX ? "rom" : sis == DECO_SG ? "sg" : sis == DECO_A26 ? "a26" : sis == DECO_GBA ? "gba" : sis == DECO_PCE ? "pce" : sis == DECO_SNES ? "sfc" : sis == DECO_SMS ? "sms" : sis == DECO_GG ? "gg" : sis == DECO_NES ? "nes" : sis == DECO_MD ? "md" : sis == DECO_GBC ? "gbc" : "gb"; }
/* el valor de "clave: valor" en un texto; 0 si no esta */
int texto_valor(const uint8_t *t, uint32_t n, const char *clave, char *o, uint32_t cap)
{
    uint32_t kl = dl(clave);
    for (uint32_t i = 0; i < n; ) {
        uint32_t j = i; while (j < n && t[j] != '\n') j++;
        if (j - i > kl && t[i + kl] == ':') {
            uint32_t m = 0; while (m < kl && t[i + m] == (uint8_t)clave[m]) m++;
            if (m == kl) {
                uint32_t a = i + kl + 1; while (a < j && (t[a] == ' ' || t[a] == '\t')) a++;
                uint32_t k = 0; while (a < j && k + 1 < cap) { if (t[a] != '\r') o[k++] = (char)t[a]; a++; }
                o[k] = 0; return 1;
            }
        }
        i = j + 1;
    }
    return 0;
}
int deco_rehace(const struct deco_es *es, struct deco_res *r, char *err, uint32_t cap)
{
    dzero(r, sizeof *r);
    if (err && cap) err[0] = 0;
    if (es->fase) es->fase(es->ctx, DECO_F_MONTA, 0);
    uint8_t *mapa = 0; int mn = es->lee(es->ctx, "mapa.txt", &mapa);
    if (mn < 0) { derr(err, cap, "Esta carpeta no es del Deconstructor (falta mapa.txt).", "", ""); return DECO_E_FORMATO; }
    char v[96]; int sis = 0; uint32_t tam = 0; int cpu = ENS_LR;
    if (texto_valor(mapa, (uint32_t)mn, "consola", v, sizeof v)) sis = dig(v, "gb") ? DECO_GB : dig(v, "gbc") ? DECO_GBC : dig(v, "md") ? DECO_MD : dig(v, "nes") ? DECO_NES : dig(v, "sms") ? DECO_SMS : dig(v, "gg") ? DECO_GG : dig(v, "snes") ? DECO_SNES : dig(v, "pce") ? DECO_PCE : dig(v, "gba") ? DECO_GBA : dig(v, "a26") ? DECO_A26 : dig(v, "sg") ? DECO_SG : dig(v, "msx") ? DECO_MSX : dig(v, "cv") ? DECO_CV : dig(v, "a78") ? DECO_A78 : dig(v, "ng") ? DECO_NG : dig(v, "ws") ? DECO_WS : dig(v, "lynx") ? DECO_LYNX : dig(v, "32x") ? DECO_32X : dig(v, "c64") ? DECO_C64 : dig(v, "cpc") ? DECO_CPC : dig(v, "ngp") ? DECO_NGP : 0;
    if (texto_valor(mapa, (uint32_t)mn, "rom", v, sizeof v)) { const char *p = v; tam = decn(&p); }
    int sumas = !(texto_valor(mapa, (uint32_t)mn, "sumas", v, sizeof v) && v[0] == 'n' && v[1] == 'o' && (v[2] == 0 || v[2] == ' '));   /* "sumas: no": la ROM no las traia bien; se dejan como esten */
    int reves = texto_valor(mapa, (uint32_t)mn, "bits", v, sizeof v) && v[0] == 'a' && v[1] == 'l' && v[2] == ' ' && v[3] == 'r';   /* SOMA_780: los volcados de la TurboGrafx */
    if (!sis || tam < (sis == DECO_NES ? 0x4010u : sis == DECO_SMS || sis == DECO_GG || sis == DECO_PCE ? 0x2000u : sis == DECO_GBA ? 0xC0u : sis == DECO_A26 ? 0x800u : sis == DECO_SG ? 0x1000u : sis == DECO_MSX ? 0x2000u : sis == DECO_CV ? 0x400u : sis == DECO_A78 ? 0x800u : sis == DECO_NG ? 0x1000u : sis == DECO_WS ? 0x10000u : sis == DECO_LYNX ? 0x140u : sis == DECO_32X ? 0x400u : sis == DECO_C64 ? 3u : sis == DECO_CPC ? 0x100u : sis == DECO_NGP ? 0x40u : 0x8000u) || tam > (sis == DECO_NG ? (96u << 20) : (32u << 20))) { deco_free(mapa); derr(err, cap, "mapa.txt: la consola o el tama\303\261o no se entienden.", "", ""); return DECO_E_FORMATO; }
    if (sis == DECO_MD || sis == DECO_NG || sis == DECO_32X) cpu = ENS_68K;   /* SOMA_790: el 32X (los SH-2, con "cpu sh2") */                   /* SOMA_787: la Neo Geo (el Z80, con "cpu z80") */
    if (sis == DECO_NES) cpu = ENS_6502;                                  /* SOMA_777 */
    if (sis == DECO_SMS || sis == DECO_GG) cpu = ENS_Z80;                 /* SOMA_778 */
    if (sis == DECO_SNES) cpu = ENS_65816;                                /* SOMA_779 */
    if (sis == DECO_PCE) cpu = ENS_HUC;                                   /* SOMA_780 */
    if (sis == DECO_GBA) cpu = ENS_ARM;                                   /* SOMA_781 */
    if (sis == DECO_A26 || sis == DECO_A78) cpu = ENS_6502;               /* SOMA_782: el 6507; SOMA_786: el 7800 */
    if (sis == DECO_SG || sis == DECO_MSX || sis == DECO_CV) cpu = ENS_Z80;   /* SOMA_783, SOMA_784, SOMA_785 */
    if (sis == DECO_WS) cpu = ENS_V30;                                     /* SOMA_788 */
    if (sis == DECO_LYNX) cpu = ENS_C02;                                   /* SOMA_789 */
    if (sis == DECO_C64) cpu = ENS_6502;                                   /* SOMA_791: el 6510 */
    if (sis == DECO_CPC) cpu = ENS_Z80;                                    /* SOMA_792 */
    if (sis == DECO_NGP) cpu = ENS_T900;                                   /* SOMA_793 */
    /* los archivos de codigo, en orden: las lineas "archivo <ruta>" */
    const char *arch[512]; char *rutas = (char *)deco_alloc(512 * 64); uint32_t na = 0;
    if (!rutas) { deco_free(mapa); return DECO_E_MEMORIA; }
    for (int i = 0; i < mn && na < 512; ) {
        int j = i; while (j < mn && mapa[j] != '\n') j++;
        if (j - i > 8 && mapa[i] == 'a' && mapa[i + 1] == 'r' && mapa[i + 2] == 'c' && mapa[i + 7] == ' ') {
            char *d = rutas + na * 64; int k = 0; for (int x = i + 8; x < j && k < 63; x++) if (mapa[x] != '\r') d[k++] = (char)mapa[x];
            d[k] = 0; arch[na++] = d;
        }
        i = j + 1;
    }
    deco_free(mapa);
    if (!na) { deco_free(rutas); derr(err, cap, "mapa.txt no dice qu\303\251 archivos de c\303\263digo hay.", "", ""); return DECO_E_FORMATO; }
    struct ens e; dzero(&e, sizeof e);
    e.es = es; e.cpu = cpu; e.big = cpu == ENS_68K; e.rom_tam = tam;
    e.rom = (uint8_t *)deco_alloc(tam); e.escrito = (uint8_t *)deco_alloc(tam / 8 + 1);
    if (!e.rom || !e.escrito) { if (e.rom) deco_free(e.rom); ens_libera(&e); deco_free(rutas); return DECO_E_MEMORIA; }
    for (uint32_t i = 0; i < tam; i++) e.rom[i] = 0xFF;
    dzero(e.escrito, tam / 8 + 1);
    int rr = ens_monta(&e, arch, na);
    deco_free(rutas);
    if (rr) { derr(err, cap, e.err, "", ""); deco_free(e.rom); ens_libera(&e); return rr; }
    if (es->fase) es->fase(es->ctx, DECO_F_MONTA, 60);
    uint32_t cambios = 0;
    rr = vistas_aplica(es, e.rom, tam, &cambios, err, cap);
    if (rr) { deco_free(e.rom); ens_libera(&e); return rr; }
    r->cambios = cambios;
    if ((sis == DECO_GB || sis == DECO_GBC) && sumas) deco_gb_sumas(e.rom, tam);
    if ((sis == DECO_MD || sis == DECO_32X) && sumas) deco_md_sumas(e.rom, tam);   /* SOMA_734; SOMA_790: el 32X, igual */
    if ((sis == DECO_SMS || sis == DECO_GG) && sumas) deco_sms_sumas(e.rom, tam);   /* SOMA_778 */
    if (sis == DECO_SNES && sumas) deco_snes_sumas(e.rom, tam);          /* SOMA_779 */
    if (sis == DECO_PCE && reves) deco_pce_al_reves(e.rom, tam);         /* SOMA_780: la carpeta va derecha; la ROM, como estaba */
    if (sis == DECO_NG && reves) deco_ng_al_reves(e.rom, tam);           /* SOMA_1421_NEOGEO_CALIBRA: como en MAME */
    if (sis == DECO_GBA && sumas) deco_gba_sumas(e.rom, tam);            /* SOMA_781 */
    if (sis == DECO_WS && sumas) deco_ws_sumas(e.rom, tam);              /* SOMA_788 */
    /* es la original? */
    uint8_t *jt = 0; int jn = es->lee(es->ctx, "juego.txt", &jt);
    if (jn > 0) {
        char sh[80]; struct tx t; dzero(&t, sizeof t); tx_sha(&t, e.rom, tam);
        if (texto_valor(jt, (uint32_t)jn, "sha256", sh, sizeof sh) && t.d) r->identica = dig(sh, t.d);
        tx_libera(&t); deco_free(jt);
    }
    struct tx nom; dzero(&nom, sizeof nom); tx_pon(&nom, "reconstruida."); tx_pon(&nom, deco_ext(sis));
    if (sis == DECO_WS && tam >= 16 && (e.rom[tam - 9] & 1)) tx_c(&nom, 'c');   /* SOMA_788: la de la Color, .wsc */
    if (sis == DECO_NGP) { tx_libera(&nom); dzero(&nom, sizeof nom); tx_pon(&nom, "reconstruida."); tx_pon(&nom, deco_ngp_ext(e.rom, tam)); }   /* SOMA_793: .ngp o .ngc */
    if (sis == DECO_CPC) { tx_libera(&nom); dzero(&nom, sizeof nom); tx_pon(&nom, "reconstruida."); tx_pon(&nom, deco_cpc_ext(e.rom, tam)); }   /* SOMA_792: .sna o .dsk */
    if (sis == DECO_C64) { tx_libera(&nom); dzero(&nom, sizeof nom); tx_pon(&nom, "reconstruida."); tx_pon(&nom, deco_c64_ext(e.rom, tam)); }   /* SOMA_791: .crt, .prg, .t64 o .d64 */
    if (sis == DECO_LYNX && !(tam >= 4 && e.rom[0] == 'L' && e.rom[1] == 'Y' && e.rom[2] == 'N' && e.rom[3] == 'X')) { tx_libera(&nom); dzero(&nom, sizeof nom); tx_pon(&nom, "reconstruida.lyx"); }   /* SOMA_789: sin cabecera */
    dcp(r->rom_nombre, nom.d ? nom.d : "reconstruida", sizeof r->rom_nombre); tx_libera(&nom);
    if (es->escribe && es->escribe(es->ctx, r->rom_nombre, e.rom, tam)) { deco_free(e.rom); ens_libera(&e); derr(err, cap, "No se pudo escribir ", r->rom_nombre, ""); return DECO_E_ESCRIBE; }
    r->rom_tam = tam;
    if (!r->identica && es->escribe) {                                 /* SOMA_901_DECO_IPS: el mod, como parche IPS frente a la original */
        uint8_t *orig = 0; int on = es->lee(es->ctx, "original.bin", &orig);
        if (on > 0) {
            uint32_t cap_ = tam + tam / 4 + 4096; uint8_t *ips = (uint8_t *)deco_alloc(cap_);
            int k = ips ? deco_ips_hace(orig, (uint32_t)on, e.rom, tam, ips, cap_) : -1;
            if (k > 0 && !es->escribe(es->ctx, "mod.ips", ips, (uint32_t)k)) r->ips_tam = (uint32_t)k;
            if (ips) deco_free(ips);
        }
        if (orig) deco_free(orig);
    }
    if (es->fase) es->fase(es->ctx, DECO_F_MONTA, 100);
    r->rom_hecha = e.rom;                                              /* para quien la quiera; deco_res_libera la suelta */
    ens_libera(&e);
    return 0;
}
/* SOMA_901_DECO_IPS: el parche IPS que lleva de a a b: "PATCH", trozos (3 bytes de direccion, 2 de largo y los bytes; o un trozo
 * repetido: largo 0, 2 de cuantos y el byte) y "EOF"; si b es mas corta, 3 bytes con su tamano. Ningun trozo empieza en $454F46
 * (se leeria como "EOF"): se empieza uno antes. Hasta 16 MB. Devuelve los bytes, o -1 si no cabe en cap. */
int deco_ips_hace(const uint8_t *a, uint32_t na, const uint8_t *b, uint32_t nb, uint8_t *o, uint32_t cap)
{
    if (nb > 0xFFFFFF) return -1;
    uint32_t w = 0;
    #define IPS_PON(v) do { if (w >= cap) return -1; o[w++] = (uint8_t)(v); } while (0)
    IPS_PON('P'); IPS_PON('A'); IPS_PON('T'); IPS_PON('C'); IPS_PON('H');
    for (uint32_t i = 0; i < nb; ) {
        if (i < na && a[i] == b[i]) { i++; continue; }
        uint32_t ini = i == 0x454F46 ? i - 1 : i, fin = i;           /* hasta que haya 8 iguales seguidos (o 65535) */
        while (fin < nb && fin - ini < 65535) {
            uint32_t q = 0; while (q < 8 && fin + q < nb && fin + q < na && a[fin + q] == b[fin + q]) q++;
            if (q == 8 || (fin + q >= nb && q)) break;
            fin += q ? q : 1;
        }
        if (fin > nb) fin = nb;
        uint32_t L = fin - ini, rep = 1; while (rep < L && b[ini + rep] == b[ini]) rep++;
        IPS_PON(ini >> 16); IPS_PON(ini >> 8); IPS_PON(ini);
        if (rep == L && L > 8) { IPS_PON(0); IPS_PON(0); IPS_PON(L >> 8); IPS_PON(L); IPS_PON(b[ini]); }
        else { IPS_PON(L >> 8); IPS_PON(L); for (uint32_t k = 0; k < L; k++) IPS_PON(b[ini + k]); }
        i = fin;
    }
    IPS_PON('E'); IPS_PON('O'); IPS_PON('F');
    if (nb < na) { IPS_PON(nb >> 16); IPS_PON(nb >> 8); IPS_PON(nb); }
    #undef IPS_PON
    return (int)w;
}
/* y lo aplica: b (de cap bytes) sale de a. Devuelve el tamano de b o -1 si el parche no vale */
int deco_ips_aplica(const uint8_t *a, uint32_t na, const uint8_t *p, uint32_t np, uint8_t *b, uint32_t cap)
{
    if (np < 8 || p[0] != 'P' || p[1] != 'A' || p[2] != 'T' || p[3] != 'C' || p[4] != 'H') return -1;
    uint32_t nb = na < cap ? na : cap, i = 5; int corta = na > cap;      /* si a no cabe, el parche tiene que acortarla */
    dmov(b, a, nb);
    for (;;) {
        if (i + 3 > np) return -1;
        uint32_t off = (uint32_t)p[i] << 16 | (uint32_t)p[i + 1] << 8 | p[i + 2]; i += 3;
        if (off == 0x454F46) { if (i + 3 <= np) { nb = (uint32_t)p[i] << 16 | (uint32_t)p[i + 1] << 8 | p[i + 2]; corta = 0; } return nb <= cap && !corta ? (int)nb : -1; }
        if (i + 2 > np) return -1;
        uint32_t L = (uint32_t)p[i] << 8 | p[i + 1]; i += 2;
        if (L) { if (i + L > np || off + L > cap) return -1; for (uint32_t k = 0; k < L; k++) b[off + k] = p[i + k]; i += L; }
        else { if (i + 3 > np) return -1; uint32_t R = (uint32_t)p[i] << 8 | p[i + 1]; if (off + R > cap) return -1; for (uint32_t k = 0; k < R; k++) b[off + k] = p[i + 2]; i += 3; L = R; }
        while (nb < off) b[nb++] = 0;
        if (off + L > nb) nb = off + L;
    }
}
void deco_res_libera(struct deco_res *r)
{
    if (r->previa) deco_free(r->previa);
    if (r->rom_hecha) deco_free(r->rom_hecha);
    r->previa = 0; r->rom_hecha = 0;
}

/* ================================================================ deshacer: la carpeta, comprobada */
static void suelta(int sis, void *captura) { if (sis == DECO_MD) deco_md_suelta(captura); else if (sis == DECO_NES) deco_nes_suelta(captura); else if (sis == DECO_SMS || sis == DECO_GG) deco_sms_suelta(captura); else if (sis == DECO_SNES) deco_snes_suelta(captura); else if (sis == DECO_PCE) deco_pce_suelta(captura); else if (sis == DECO_GBA) deco_gba_suelta(captura); else if (sis == DECO_A26) deco_a26_suelta(captura); else if (sis == DECO_SG) deco_sg_suelta(captura); else if (sis == DECO_MSX) deco_msx_suelta(captura); else if (sis == DECO_CV) deco_cv_suelta(captura); else if (sis == DECO_A78) deco_a78_suelta(captura); else if (sis == DECO_NG) deco_ng_suelta(captura); else if (sis == DECO_WS) deco_ws_suelta(captura); else if (sis == DECO_LYNX) deco_lynx_suelta(captura); else if (sis == DECO_32X) deco_32x_suelta(captura); else if (sis == DECO_C64) deco_c64_suelta(captura); else if (sis == DECO_CPC) deco_cpc_suelta(captura); else if (sis == DECO_NGP) deco_ngp_suelta(captura); else deco_gb_suelta(captura); }   /* SOMA_734, SOMA_777 */
int deco_deshace(int sis, const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                 struct deco_res *r, char *err, uint32_t cap)
{
    dzero(r, sizeof *r);
    if (err && cap) err[0] = 0;
    struct mfs *m = (struct mfs *)deco_alloc((uint32_t)sizeof *m);
    if (!m) return DECO_E_MEMORIA;
    dzero(m, sizeof *m);
    int x; void *captura = 0;                                              /* la partida jugada: una vez, para todos los intentos */
    if (sis == DECO_GB || sis == DECO_GBC) x = deco_gb_deshace(sis, rom, n, nombre, ficha, es, m, r, err, cap, 0, &captura);
    else if (sis == DECO_MD) x = deco_md_deshace(rom, n, nombre, ficha, es, m, r, err, cap, 0, &captura);   /* SOMA_734 */
    else if (sis == DECO_NES) x = deco_nes_deshace(rom, n, nombre, ficha, es, m, r, err, cap, 0, &captura);   /* SOMA_777 */
    else if (sis == DECO_SMS || sis == DECO_GG) x = deco_sms_deshace(sis, rom, n, nombre, ficha, es, m, r, err, cap, 0, &captura);   /* SOMA_778 */
    else if (sis == DECO_SNES) x = deco_snes_deshace(rom, n, nombre, ficha, es, m, r, err, cap, 0, &captura);   /* SOMA_779 */
    else if (sis == DECO_PCE) x = deco_pce_deshace(rom, n, nombre, ficha, es, m, r, err, cap, 0, &captura);   /* SOMA_780 */
    else if (sis == DECO_GBA) x = deco_gba_deshace(rom, n, nombre, ficha, es, m, r, err, cap, 0, &captura);   /* SOMA_781 */
    else if (sis == DECO_A26) x = deco_a26_deshace(rom, n, nombre, ficha, es, m, r, err, cap, 0, &captura);   /* SOMA_782 */
    else if (sis == DECO_SG) x = deco_sg_deshace(rom, n, nombre, ficha, es, m, r, err, cap, 0, &captura);   /* SOMA_783 */
    else if (sis == DECO_MSX) x = deco_msx_deshace(rom, n, nombre, ficha, es, m, r, err, cap, 0, &captura);   /* SOMA_784 */
    else if (sis == DECO_CV) x = deco_cv_deshace(rom, n, nombre, ficha, es, m, r, err, cap, 0, &captura);   /* SOMA_785 */
    else if (sis == DECO_A78) x = deco_a78_deshace(rom, n, nombre, ficha, es, m, r, err, cap, 0, &captura);   /* SOMA_786 */
    else if (sis == DECO_NG) x = deco_ng_deshace(rom, n, nombre, ficha, es, m, r, err, cap, 0, &captura);   /* SOMA_787 */
    else if (sis == DECO_WS) x = deco_ws_deshace(rom, n, nombre, ficha, es, m, r, err, cap, 0, &captura);   /* SOMA_788 */
    else if (sis == DECO_LYNX) x = deco_lynx_deshace(rom, n, nombre, ficha, es, m, r, err, cap, 0, &captura);   /* SOMA_789 */
    else if (sis == DECO_32X) x = deco_32x_deshace(rom, n, nombre, ficha, es, m, r, err, cap, 0, &captura);   /* SOMA_790 */
    else if (sis == DECO_C64) x = deco_c64_deshace(rom, n, nombre, ficha, es, m, r, err, cap, 0, &captura);   /* SOMA_791 */
    else if (sis == DECO_CPC) x = deco_cpc_deshace(rom, n, nombre, ficha, es, m, r, err, cap, 0, &captura);   /* SOMA_792 */
    else if (sis == DECO_NGP) x = deco_ngp_deshace(rom, n, nombre, ficha, es, m, r, err, cap, 0, &captura);   /* SOMA_793 */
    else { derr(err, cap, "Esta consola todav\303\255a no se puede deconstruir.", "", ""); x = DECO_E_ROM; }
    if (x) { suelta(sis, captura); mfs_libera(m); deco_free(m); deco_res_libera(r); return x; }
    /* la prueba: con la carpeta se vuelve a montar la misma ROM; si no, con menos etiquetas, y si no, todo como datos */
    for (int intento = 0; ; intento++) {
        if (es->fase) es->fase(es->ctx, DECO_F_COMPRUEBA, intento * 30);
        struct deco_es me; dzero(&me, sizeof me); me.ctx = m; me.lee = mfs_lee; me.escribe = mfs_escribe;
        struct deco_res rr; char e2[200]; e2[0] = 0;
        int k = deco_rehace(&me, &rr, e2, sizeof e2);
        int igual_ = !k && rr.rom_tam == n && rr.rom_hecha;
        if (igual_) for (uint32_t i = 0; i < n; i++) if (rr.rom_hecha[i] != rom[i]) { igual_ = 0; break; }
        deco_res_libera(&rr);
        { for (uint32_t i = 0; i < m->n; i++) if (dig(m->a[i].ruta, "reconstruida.gb") || dig(m->a[i].ruta, "reconstruida.gbc") || dig(m->a[i].ruta, "reconstruida.md") || dig(m->a[i].ruta, "reconstruida.nes") || dig(m->a[i].ruta, "reconstruida.sms") || dig(m->a[i].ruta, "reconstruida.gg") || dig(m->a[i].ruta, "reconstruida.sfc") || dig(m->a[i].ruta, "reconstruida.pce") || dig(m->a[i].ruta, "reconstruida.gba") || dig(m->a[i].ruta, "reconstruida.a26") || dig(m->a[i].ruta, "reconstruida.sg") || dig(m->a[i].ruta, "reconstruida.rom") || dig(m->a[i].ruta, "reconstruida.col") || dig(m->a[i].ruta, "reconstruida.a78") || dig(m->a[i].ruta, "reconstruida.neo") || dig(m->a[i].ruta, "reconstruida.ws") || dig(m->a[i].ruta, "reconstruida.wsc") || dig(m->a[i].ruta, "reconstruida.lnx") || dig(m->a[i].ruta, "reconstruida.lyx") || dig(m->a[i].ruta, "reconstruida.32x") || dig(m->a[i].ruta, "reconstruida.prg") || dig(m->a[i].ruta, "reconstruida.crt") || dig(m->a[i].ruta, "reconstruida.t64") || dig(m->a[i].ruta, "reconstruida.d64") || dig(m->a[i].ruta, "reconstruida.sna") || dig(m->a[i].ruta, "reconstruida.dsk") || dig(m->a[i].ruta, "reconstruida.ngp") || dig(m->a[i].ruta, "reconstruida.ngc")) {
              deco_free(m->a[i].d); m->a[i] = m->a[--m->n]; break; } }
        if (igual_) { r->identica = 1; break; }
        if (intento >= 2) { suelta(sis, captura); mfs_libera(m); deco_free(m); deco_res_libera(r); derr(err, cap, "La carpeta no vuelve a dar la misma ROM: ", e2[0] ? e2 : "no s\303\251 por qu\303\251", ""); return DECO_E_VUELTA; }
        mfs_libera(m); dzero(m, sizeof *m);
        { uint32_t *pv = r->previa, pw = r->prev_w, ph = r->prev_h; dzero(r, sizeof *r); r->previa = pv; r->prev_w = pw; r->prev_h = ph; }
        x = sis == DECO_MD ? deco_md_deshace(rom, n, nombre, ficha, es, m, r, err, cap, intento + 1, &captura)
          : sis == DECO_NES ? deco_nes_deshace(rom, n, nombre, ficha, es, m, r, err, cap, intento + 1, &captura)
          : sis == DECO_SMS || sis == DECO_GG ? deco_sms_deshace(sis, rom, n, nombre, ficha, es, m, r, err, cap, intento + 1, &captura)
          : sis == DECO_SNES ? deco_snes_deshace(rom, n, nombre, ficha, es, m, r, err, cap, intento + 1, &captura)
          : sis == DECO_PCE ? deco_pce_deshace(rom, n, nombre, ficha, es, m, r, err, cap, intento + 1, &captura)
          : sis == DECO_GBA ? deco_gba_deshace(rom, n, nombre, ficha, es, m, r, err, cap, intento + 1, &captura)
          : sis == DECO_A26 ? deco_a26_deshace(rom, n, nombre, ficha, es, m, r, err, cap, intento + 1, &captura)
          : sis == DECO_SG ? deco_sg_deshace(rom, n, nombre, ficha, es, m, r, err, cap, intento + 1, &captura)
          : sis == DECO_MSX ? deco_msx_deshace(rom, n, nombre, ficha, es, m, r, err, cap, intento + 1, &captura)
          : sis == DECO_CV ? deco_cv_deshace(rom, n, nombre, ficha, es, m, r, err, cap, intento + 1, &captura)
          : sis == DECO_A78 ? deco_a78_deshace(rom, n, nombre, ficha, es, m, r, err, cap, intento + 1, &captura)
          : sis == DECO_NG ? deco_ng_deshace(rom, n, nombre, ficha, es, m, r, err, cap, intento + 1, &captura)
          : sis == DECO_WS ? deco_ws_deshace(rom, n, nombre, ficha, es, m, r, err, cap, intento + 1, &captura)
          : sis == DECO_LYNX ? deco_lynx_deshace(rom, n, nombre, ficha, es, m, r, err, cap, intento + 1, &captura)
          : sis == DECO_32X ? deco_32x_deshace(rom, n, nombre, ficha, es, m, r, err, cap, intento + 1, &captura)
          : sis == DECO_C64 ? deco_c64_deshace(rom, n, nombre, ficha, es, m, r, err, cap, intento + 1, &captura)
          : sis == DECO_CPC ? deco_cpc_deshace(rom, n, nombre, ficha, es, m, r, err, cap, intento + 1, &captura)
          : sis == DECO_NGP ? deco_ngp_deshace(rom, n, nombre, ficha, es, m, r, err, cap, intento + 1, &captura)
          : deco_gb_deshace(sis, rom, n, nombre, ficha, es, m, r, err, cap, intento + 1, &captura);
        if (x) { suelta(sis, captura); mfs_libera(m); deco_free(m); deco_res_libera(r); return x; }
    }
    suelta(sis, captura);
    {   /* SOMA_901_DECO_IPS: una copia de la ROM original, para que «Reconstruir» pueda hacer el parche del mod (mod.ips) */
        uint8_t *o = (uint8_t *)deco_alloc(n ? n : 1);
        if (!o || mfs_pon(m, "original.bin", (dmov(o, rom, n), o), n)) { mfs_libera(m); deco_free(m); deco_res_libera(r); return DECO_E_MEMORIA; }
    }
    /* a la carpeta de verdad */
    if (es->fase) es->fase(es->ctx, DECO_F_GUARDA, 0);
    for (uint32_t i = 0; i < m->n; i++) {
        if (es->cancela && es->cancela(es->ctx)) { mfs_libera(m); deco_free(m); deco_res_libera(r); return DECO_E_CANCELA; }
        if (es->escribe(es->ctx, m->a[i].ruta, m->a[i].d, m->a[i].n)) { derr(err, cap, "No se pudo escribir ", m->a[i].ruta, ""); mfs_libera(m); deco_free(m); deco_res_libera(r); return DECO_E_ESCRIBE; }
        r->archivos++; r->bytes += m->a[i].n;
        if (es->fase) es->fase(es->ctx, DECO_F_GUARDA, (int)((i + 1) * 100 / m->n));
    }
    mfs_libera(m); deco_free(m);
    return 0;
}

/* ================================================================ el resumen de una carpeta ya hecha (la linea "resumen" de mapa.txt) */
int deco_resumen_de(const char *mapa, uint32_t n, struct deco_res *r)
{
    char v[200];
    dzero(r, sizeof *r);
    if (!texto_valor((const uint8_t *)mapa, n, "resumen", v, sizeof v)) return 0;
    const char *p = v;
    uint32_t *campo[] = { &r->codigo_archivos, &r->instrucciones, &r->datos, &r->graficos, &r->tiles_rom, &r->tiles_vistos, &r->tiles_fuera,
                          &r->sprites, &r->fondos, &r->paletas, &r->musicas, &r->ondas, &r->ejecutado, &r->rom_tam };
    for (uint32_t i = 0; i < sizeof campo / sizeof campo[0]; i++) { p = salta(p); *campo[i] = decn(&p); }
    r->identica = 1;
    return 1;
}
