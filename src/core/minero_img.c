/* SOMA_416_MINERO: imagen de disco con mapa (ver minero_img.h). */
#include "minero_img.h"

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void set0(void *p, uint32_t n) { uint8_t *a = p; while (n--) *a++ = 0; }
static void mcpy(void *d, const void *s, uint32_t n) { uint8_t *a = d; const uint8_t *b = s; while (n--) *a++ = *b++; }
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

const char *mi_error(int e)
{
    switch (e) {
    case 0: return "bien";
    case MI_E_ARG: return "datos no validos";
    case MI_E_NOMEM: return "sin memoria";
    case MI_E_DESTINO: return "no se pudo escribir en el destino";
    case MI_E_SITIO: return "no cabe en el destino";
    case MI_E_MAPA: return "el mapa de la imagen no es de este disco (o esta roto)";
    case MI_E_CANCELA: return "cancelada (se puede seguir despues: el mapa guarda por donde iba)";
    case MI_E_DEMASIADOS: return "demasiados sectores malos";
    default: return "error";
    }
}

/* ---------------------------------------------------------------- texto */
struct out { char *o; uint32_t cap, n; };
static void put(struct out *w, const char *s) { while (*s && w->n + 1 < w->cap) w->o[w->n++] = *s++; w->o[w->n < w->cap ? w->n : w->cap - 1] = 0; }
static void put_u(struct out *w, uint64_t v) { char t[24]; int n = 0; do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v); char r[24]; for (int i = 0; i < n; i++) r[i] = t[n - 1 - i]; r[n] = 0; put(w, r); }
void mi_hex(const uint8_t *b, uint32_t n, char *o)
{
    static const char h[] = "0123456789abcdef";
    for (uint32_t i = 0; i < n; i++) { o[2 * i] = h[b[i] >> 4]; o[2 * i + 1] = h[b[i] & 15u]; }
    o[2 * n] = 0;
}
static int hexv(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static int de_hex(const char *s, uint8_t *b, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) { int a = hexv(s[2 * i]), c = a < 0 ? -1 : hexv(s[2 * i + 1]); if (c < 0) return -1; b[i] = (uint8_t)(a << 4 | c); }
    return 0;
}

/* el estado del SHA-256 como bytes (para el mapa): h[8], len, n, buf */
#define SHA_EST (32u + 8u + 4u + 64u)
static void sha_a_bytes(const struct sha256_ctx *c, uint8_t *b)
{
    for (int i = 0; i < 8; i++) for (int k = 0; k < 4; k++) b[i * 4 + k] = (uint8_t)(c->h[i] >> (24 - 8 * k));
    for (int k = 0; k < 8; k++) b[32 + k] = (uint8_t)(c->len >> (56 - 8 * k));
    for (int k = 0; k < 4; k++) b[40 + k] = (uint8_t)((uint32_t)c->n >> (24 - 8 * k));
    mcpy(b + 44, c->buf, 64);
}
static int sha_de_bytes(struct sha256_ctx *c, const uint8_t *b)
{
    for (int i = 0; i < 8; i++) { c->h[i] = 0; for (int k = 0; k < 4; k++) c->h[i] = c->h[i] << 8 | b[i * 4 + k]; }
    c->len = 0; for (int k = 0; k < 8; k++) c->len = c->len << 8 | b[32 + k];
    uint32_t n = 0; for (int k = 0; k < 4; k++) n = n << 8 | b[40 + k];
    if (n >= 64u) return -1;
    c->n = n; mcpy(c->buf, b + 44, 64);
    return 0;
}

uint32_t mi_mapa_texto(const struct mi_trabajo *t, char *o, uint32_t cap)
{
    struct out w = { o, cap, 0 };
    if (cap) o[0] = 0;
    put(&w, "# El Minero: mapa de una imagen de disco. Con el se sigue donde se quedo si se corta: no lo borres hasta que termine.\n");
    put(&w, "origen "); put(&w, t->ident); put(&w, "\n");
    put(&w, "sectores "); put_u(&w, t->sectores); put(&w, "\n");
    put(&w, "fase "); put_u(&w, (uint64_t)t->fase); put(&w, "\n");
    put(&w, "hecho "); put_u(&w, t->fase == MI_FASE_COPIA || t->fase == MI_FASE_COMPRUEBA ? t->hecho : t->sectores); put(&w, "\n");
    if (t->fase == MI_FASE_COMPRUEBA) {                                  /* la comprobacion tambien sigue donde iba */
        uint8_t b[SHA_EST]; char h[2 * SHA_EST + 1];
        sha_a_bytes(&t->sha3, b); mi_hex(b, SHA_EST, h);
        put(&w, "sha3 "); put(&w, h); put(&w, "\n");
    }
    int con_sha1 = t->fase == MI_FASE_COPIA || t->fase == MI_FASE_RESCATE || t->fase == MI_FASE_COMPRUEBA;
    if (con_sha1 && t->sha_igual == -2) put(&w, "sha1 no\n");
    else if (con_sha1) {
        uint8_t b[SHA_EST]; char h[2 * SHA_EST + 1];
        sha_a_bytes(&t->sha1, b); mi_hex(b, SHA_EST, h);
        put(&w, "sha1 "); put(&w, h); put(&w, "\n");
    } else if (t->fase == MI_FASE_HECHA) {
        char h[65]; mi_hex(t->sha, 32, h);
        put(&w, "sha256 "); put(&w, h); put(&w, t->sha_igual == 1 ? " igual" : t->sha_igual == 0 ? " distinto" : " sin_comparar"); put(&w, "\n");
    }
    for (uint32_t i = 0; i < t->nr; i++) {
        if (!t->r[i].n) continue;
        put(&w, "r "); put_u(&w, t->r[i].lba); put(&w, " "); put_u(&w, t->r[i].n); put(&w, t->r[i].estado == MI_ILEGIBLE ? " ilegible\n" : " pendiente\n");
    }
    put(&w, "fin\n");
    return w.n;
}

/* ---------------------------------------------------------------- rangos */
static int pon_rango(struct mi_trabajo *t, uint64_t lba, uint64_t n, int estado)
{
    if (!n) return 0;
    if (t->nr) {                                                         /* pegado al ultimo del mismo tipo: se juntan */
        struct mi_rango *u = &t->r[t->nr - 1];
        if (u->estado == estado && u->lba + u->n == lba) { u->n += n; return 0; }
        if (t->nr >= MI_RANGOS_MAX && u->estado == estado && lba > u->lba + u->n) {   /* demasiados: el ultimo se alarga (se releera de mas) */
            if (estado == MI_PENDIENTE) { t->pendientes += lba - (u->lba + u->n); u->n = lba + n - u->lba; return 0; }
        }
    }
    if (t->nr == t->cap) {
        uint32_t nc = t->cap ? t->cap * 2u : 64u;
        if (nc > MI_RANGOS_MAX + 64u) nc = MI_RANGOS_MAX + 64u;
        if (nc <= t->cap) return MI_E_DEMASIADOS;
        struct mi_rango *r = t->alloc(nc * (uint32_t)sizeof *r);
        if (!r) return MI_E_NOMEM;
        for (uint32_t i = 0; i < t->nr; i++) r[i] = t->r[i];
        if (t->r) t->free(t->r);
        t->r = r; t->cap = nc;
    }
    t->r[t->nr].lba = lba; t->r[t->nr].n = n; t->r[t->nr].estado = (uint8_t)estado; t->nr++;
    return 0;
}

/* ---------------------------------------------------------------- leer el mapa */
static const char *linea(const char *s, const char *fin, const char **sig)
{
    const char *e = s; while (e < fin && *e != '\n') e++;
    *sig = e < fin ? e + 1 : fin;
    return e;
}
static int pal(const char *s, const char *e, const char *w, const char **resto)
{
    uint32_t n = sl(w);
    if ((uint32_t)(e - s) < n) return 0;
    for (uint32_t i = 0; i < n; i++) if (s[i] != w[i]) return 0;
    if (s + n < e && s[n] != ' ') return 0;
    *resto = s + n < e ? s + n + 1 : e;
    return 1;
}
static int num(const char **p, const char *e, uint64_t *v)
{
    const char *s = *p; while (s < e && *s == ' ') s++;
    if (s >= e || *s < '0' || *s > '9') return -1;
    uint64_t x = 0;
    while (s < e && *s >= '0' && *s <= '9') { if (x > (UINT64_MAX - 9u) / 10u) return -1; x = x * 10u + (uint64_t)(*s - '0'); s++; }
    *v = x; *p = s; return 0;
}
int mi_mapa_lee(struct mi_trabajo *t, const char *s, uint32_t n)
{
    const char *fin = s + n, *sig;
    int vi_origen = 0, vi_sec = 0, vi_fase = 0, vi_fin = 0, vi_sha = 0, vi_sha3 = 0;
    uint64_t hecho = 0;
    t->nr = 0; t->pendientes = t->ilegibles = 0;
    for (const char *p = s; p < fin && !vi_fin; p = sig) {
        const char *e = linea(p, fin, &sig), *r;
        if (p == e || *p == '#') continue;
        if (pal(p, e, "origen", &r)) {
            char id[128]; uint32_t k = 0; while (r + k < e && k + 1 < sizeof id) { id[k] = r[k]; k++; } id[k] = 0;
            if (!igual(id, t->ident)) return MI_E_MAPA;
            vi_origen = 1;
        } else if (pal(p, e, "sectores", &r)) { uint64_t v; if (num(&r, e, &v) || v != t->sectores) return MI_E_MAPA; vi_sec = 1; }
        else if (pal(p, e, "fase", &r)) { uint64_t v; if (num(&r, e, &v) || v < MI_FASE_COPIA || v > MI_FASE_HECHA) return MI_E_MAPA; t->fase = (int)v; vi_fase = 1; }
        else if (pal(p, e, "hecho", &r)) { if (num(&r, e, &hecho) || hecho > t->sectores) return MI_E_MAPA; }
        else if (pal(p, e, "sha1", &r) && pal(r, e, "no", &r)) { t->sha_igual = -2; vi_sha = 1; }
        else if (pal(p, e, "sha3", &r)) {
            uint8_t b[SHA_EST];
            if ((uint32_t)(e - r) < 2 * SHA_EST || de_hex(r, b, SHA_EST) || sha_de_bytes(&t->sha3, b)) return MI_E_MAPA;
            vi_sha3 = 1;
        }
        else if (pal(p, e, "sha1", &r)) {
            uint8_t b[SHA_EST];
            if ((uint32_t)(e - r) < 2 * SHA_EST || de_hex(r, b, SHA_EST) || sha_de_bytes(&t->sha1, b)) return MI_E_MAPA;
            vi_sha = 1;
        } else if (pal(p, e, "sha256", &r)) {
            if ((uint32_t)(e - r) < 64 || de_hex(r, t->sha, 32)) return MI_E_MAPA;
            const char *q = r + 64; while (q < e && *q == ' ') q++;
            t->sha_igual = pal(q, e, "igual", &r) ? 1 : pal(q, e, "distinto", &r) ? 0 : -1;
        } else if (pal(p, e, "r", &r)) {
            uint64_t a, b;
            if (num(&r, e, &a) || num(&r, e, &b) || !b || a > t->sectores || b > t->sectores - a) return MI_E_MAPA;
            while (r < e && *r == ' ') r++;
            int est = pal(r, e, "ilegible", &r) ? MI_ILEGIBLE : MI_PENDIENTE;
            int x = pon_rango(t, a, b, est); if (x) return x;
            if (est == MI_ILEGIBLE) t->ilegibles += b; else t->pendientes += b;
        } else if (pal(p, e, "fin", &r)) vi_fin = 1;
        else return MI_E_MAPA;
    }
    if (!vi_origen || !vi_sec || !vi_fase || !vi_fin) return MI_E_MAPA;
    if (t->fase != MI_FASE_HECHA && !vi_sha) return MI_E_MAPA;
    t->hecho = t->fase == MI_FASE_COPIA ? hecho : 0;
    if (t->fase == MI_FASE_COMPRUEBA && vi_sha3) { t->hecho = hecho; t->fase_total = t->sectores; }
    else if (t->fase == MI_FASE_COMPRUEBA) { t->hecho = 0; t->fase_total = t->sectores; sha256_init(&t->sha3); }
    return 0;
}

int mi_guarda_mapa(struct mi_trabajo *t)
{
    uint32_t cap = 4096u + t->nr * 48u;
    char *m = t->alloc(cap);
    if (!m) return MI_E_NOMEM;
    uint32_t n = mi_mapa_texto(t, m, cap);
    int r = t->guarda_mapa(t->u, m, n);
    t->free(m);
    t->desde_mapa = 0;
    return r ? MI_E_DESTINO : 0;
}

/* ---------------------------------------------------------------- empezar */
static void a_fase2(struct mi_trabajo *t)
{
    t->fase = MI_FASE_RESCATE; t->ri = 0; t->rr = 0;
    t->fase_total = t->pendientes; t->hecho = 0;
}
static void a_fase3(struct mi_trabajo *t)
{
    t->fase = MI_FASE_COMPRUEBA; t->fase_total = t->sectores; t->hecho = 0;
    sha256_init(&t->sha3);
}
int mi_empieza(struct mi_trabajo *t)
{
    if (!t->lee || !t->tam || !t->anade || !t->escribe_en || !t->lee_img || !t->guarda_mapa || !t->lee_mapa || !t->alloc || !t->free || !t->sectores) return MI_E_ARG;
    t->buf = t->alloc(MI_TROZO * 512u);
    if (!t->buf) return MI_E_NOMEM;
    t->fase = MI_FASE_COPIA; t->hecho = 0; t->nr = 0; t->pendientes = t->ilegibles = 0; t->sha_igual = -1; t->seguida = 0; t->desde_mapa = 0;
    sha256_init(&t->sha1);
    uint32_t cap = 512u * 1024u;
    char *m = t->alloc(cap);
    if (!m) return MI_E_NOMEM;
    int n = t->lee_mapa(t->u, m, cap);
    int64_t tam = t->tam(t->u);
    if (n >= 0) {
        int r = mi_mapa_lee(t, m, (uint32_t)n);
        t->free(m);
        if (r) return r;
        t->seguida = 1;
        if (t->fase == MI_FASE_COPIA) {
            if (tam < 0) { t->hecho = 0; t->nr = 0; t->pendientes = 0; sha256_init(&t->sha1); }   /* sin imagen: de cero */
            else if ((uint64_t)tam != t->hecho * 512u) {
                /* la imagen no cuadra con el mapa (se corto entre escribir y apuntar): se sigue desde lo que hay escrito, pero el
                 * SHA-256 de lo leido ya no vale para comparar */
                if (((uint64_t)tam & 511u) || (uint64_t)tam > t->sectores * 512u) return MI_E_MAPA;
                t->hecho = (uint64_t)tam / 512u; t->sha_igual = -2;
                uint32_t k = 0;
                for (uint32_t i = 0; i < t->nr; i++) if (t->r[i].lba < t->hecho) {
                    if (t->r[i].lba + t->r[i].n > t->hecho) { t->pendientes -= t->r[i].lba + t->r[i].n - t->hecho; t->r[i].n = t->hecho - t->r[i].lba; }
                    t->r[k++] = t->r[i];
                } else t->pendientes -= t->r[i].n;
                t->nr = k;
            }
        } else {
            if (tam < 0 || (uint64_t)tam != t->sectores * 512u) return MI_E_MAPA;
            if (t->fase == MI_FASE_RESCATE) a_fase2(t);
            /* MI_FASE_COMPRUEBA: sigue donde iba (mi_mapa_lee ya ha puesto hecho y el SHA-256 a medias) */
        }
        return 0;
    }
    t->free(m);
    if (tam >= 0) return MI_E_DESTINO;                                   /* ya hay una imagen con ese nombre y sin mapa */
    return mi_guarda_mapa(t);
}
void mi_libera(struct mi_trabajo *t)
{
    if (t->buf) t->free(t->buf);
    if (t->r) t->free(t->r);
    t->buf = 0; t->r = 0; t->nr = t->cap = 0;
}

/* ---------------------------------------------------------------- un paso */
static int paso_copia(struct mi_trabajo *t)
{
    if (t->hecho >= t->sectores) {
        a_fase2(t);
        if (!t->pendientes) a_fase3(t);
        return mi_guarda_mapa(t);
    }
    uint32_t n = t->sectores - t->hecho < MI_TROZO ? (uint32_t)(t->sectores - t->hecho) : MI_TROZO;
    if (t->libre) { uint64_t l = t->libre(t->u); if (l && l < (uint64_t)n * 512u + 65536u) { (void)mi_guarda_mapa(t); return MI_E_SITIO; } }
    int nuevo = 0;
    if (t->lee(t->ctx, t->hecho, n, t->buf) != 0) {
        for (uint32_t s = 0; s < n; s += MI_SUB) {
            uint32_t k = n - s < MI_SUB ? n - s : MI_SUB;
            if (t->lee(t->ctx, t->hecho + s, k, t->buf + (uint64_t)s * 512u) == 0) continue;
            set0(t->buf + (uint64_t)s * 512u, k * 512u);
            int r = pon_rango(t, t->hecho + s, k, MI_PENDIENTE); if (r) return r;
            t->pendientes += k; nuevo = 1;
        }
    }
    if (t->anade(t->u, t->buf, n * 512u)) { (void)mi_guarda_mapa(t); return MI_E_DESTINO; }
    sha256_update(&t->sha1, t->buf, (size_t)n * 512u);
    t->hecho += n; t->desde_mapa += n;
    if (nuevo || t->desde_mapa >= 131072u) return mi_guarda_mapa(t);   /* cada 64 MiB y con cada fallo nuevo */
    return 0;
}
static int vuelca(struct mi_trabajo *t, uint64_t lba, uint32_t n)       /* los buenos del rescate: a su sitio en la imagen */
{
    if (!n) return 0;
    return t->escribe_en(t->u, lba * 512u, t->buf, n * 512u) ? MI_E_DESTINO : 0;
}
static int paso_rescate(struct mi_trabajo *t)
{
    while (t->ri < t->nr && (t->r[t->ri].estado != MI_PENDIENTE || !t->r[t->ri].n)) t->ri++;
    if (t->ri >= t->nr) {
        uint32_t k = 0;                                                  /* quedan solo los ilegibles */
        for (uint32_t i = 0; i < t->nr; i++) if (t->r[i].n && t->r[i].estado == MI_ILEGIBLE) t->r[k++] = t->r[i];
        t->nr = k; t->pendientes = 0;
        a_fase3(t);
        return mi_guarda_mapa(t);
    }
    uint32_t i = t->ri;
    uint64_t lba = t->r[i].lba; uint32_t hechos = 0, buenos = 0; uint64_t ini = lba;
    int r = 0;
    while (hechos < 256u && t->r[i].n) {
        uint64_t s = t->r[i].lba;
        int ok = t->lee(t->ctx, s, 1, t->buf + (uint64_t)buenos * 512u) == 0 || t->lee(t->ctx, s, 1, t->buf + (uint64_t)buenos * 512u) == 0;
        if (ok) { if (!buenos) ini = s; buenos++; }
        else {
            r = vuelca(t, ini, buenos); buenos = 0; if (r) break;
            /* el ilegible se apunta al final de la lista (se juntan los seguidos) */
            if (t->nr && t->r[t->nr - 1].estado == MI_ILEGIBLE && t->r[t->nr - 1].lba + t->r[t->nr - 1].n == s) t->r[t->nr - 1].n++;
            else { r = pon_rango(t, s, 1, MI_ILEGIBLE); if (r) break; }
            t->ilegibles++;
        }
        t->r[i].lba++; t->r[i].n--; t->pendientes--; t->hecho++; hechos++;
        if (buenos == MI_TROZO) { r = vuelca(t, ini, buenos); buenos = 0; if (r) break; }
    }
    if (!r) r = vuelca(t, ini, buenos);
    if (r) { (void)mi_guarda_mapa(t); return r; }
    t->desde_mapa += hechos;
    if (t->desde_mapa >= 4096u) return mi_guarda_mapa(t);
    return 0;
}
static int paso_comprueba(struct mi_trabajo *t)
{
    if (t->hecho >= t->sectores) {
        sha256_final(&t->sha3, t->sha);
        if (t->sha_igual == -2 || t->ilegibles || t->nr) t->sha_igual = -1;   /* no se puede comparar */
        else { uint8_t s1[32]; struct sha256_ctx c = t->sha1; sha256_final(&c, s1); int eq = 1; for (int k = 0; k < 32; k++) if (s1[k] != t->sha[k]) eq = 0; t->sha_igual = eq; }
        t->fase = MI_FASE_HECHA;
        int r = mi_guarda_mapa(t);
        return r ? r : 1;
    }
    uint32_t n = t->sectores - t->hecho < MI_TROZO ? (uint32_t)(t->sectores - t->hecho) : MI_TROZO;
    int64_t k = t->lee_img(t->u, t->hecho * 512u, t->buf, n * 512u);
    if (k != (int64_t)n * 512) return MI_E_DESTINO;
    sha256_update(&t->sha3, t->buf, (size_t)n * 512u);
    t->hecho += n; t->desde_mapa += n;
    if (t->desde_mapa >= 131072u) return mi_guarda_mapa(t);
    return 0;
}
int mi_paso(struct mi_trabajo *t)
{
    if (t->cancelar) { (void)mi_guarda_mapa(t); return MI_E_CANCELA; }
    switch (t->fase) {
    case MI_FASE_COPIA: return paso_copia(t);
    case MI_FASE_RESCATE: return paso_rescate(t);
    case MI_FASE_COMPRUEBA: return paso_comprueba(t);
    case MI_FASE_HECHA: return 1;
    default: return MI_E_ARG;
    }
}
