/* SOMA_438_WIKIPEDIA: ver zim.h. Formato: https://wiki.openzim.org/wiki/ZIM_file_format (cabecera de 80 bytes, lista de MIME,
 * punteros a entradas por URL y por titulo, punteros a clusters). Todo lo que se lee del archivo se comprueba. */
#include "zim.h"

static uint16_t r16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint64_t r64(const uint8_t *p) { return (uint64_t)r32(p) | ((uint64_t)r32(p + 4) << 32); }
static int lee(const struct zim *z, uint64_t off, void *b, uint32_t n)
{
    if (off > z->tam || n > z->tam - off) return ZIM_E_FORMATO;
    return z->lee(z->ctx, off, b, n) == (int)n ? ZIM_OK : ZIM_E_LEER;
}
static uint32_t slen(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static void scpy(char *d, const char *s, uint32_t cap) { uint32_t i = 0; if (!cap) return; while (s[i] && i + 1 < cap) { d[i] = s[i]; i++; } d[i] = 0; }

int zim_abre(struct zim *z, zim_lee_fn f, void *ctx, uint64_t tam)
{
    uint8_t h[80];
    z->lee = f; z->ctx = ctx; z->tam = tam; z->nmime = 0; z->sin_titulos = 0; z->tit = 0; z->ntit = 0; z->tit_disco = 0;
    if (tam < 80 || lee(z, 0, h, 80)) return ZIM_E_LEER;
    if (r32(h) != 72173914u) return ZIM_E_FORMATO;
    z->mayor = r16(h + 4); z->menor = r16(h + 6);
    z->entradas = r32(h + 24); z->clusters = r32(h + 28);
    z->pos_url = r64(h + 32); z->pos_titulo = r64(h + 40); z->pos_cluster = r64(h + 48); z->pos_mime = r64(h + 56);
    z->principal = r32(h + 64); z->pos_check = r64(h + 72);
    if (z->mayor != 5 && z->mayor != 6) return ZIM_E_FORMATO;
    if (z->pos_url > tam || (uint64_t)z->entradas * 8 > tam - z->pos_url) return ZIM_E_FORMATO;
    if (z->pos_titulo == 0xFFFFFFFFFFFFFFFFull) { z->sin_titulos = 1; z->pos_titulo = 0; }   /* SOMA_494: ZIM 6.3 sin la lista en la cabecera */
    else if (z->pos_titulo > tam || (uint64_t)z->entradas * 4 > tam - z->pos_titulo) return ZIM_E_FORMATO;
    if (z->pos_cluster > tam || (uint64_t)z->clusters * 8 > tam - z->pos_cluster) return ZIM_E_FORMATO;
    if (z->pos_check > tam) z->pos_check = tam;
    z->nuevo = z->mayor >= 6 && z->menor >= 1;
    /* lista de tipos MIME */
    uint8_t m[2048]; uint32_t n = tam - z->pos_mime < sizeof m ? (uint32_t)(tam - z->pos_mime) : sizeof m;
    if (z->pos_mime >= tam || lee(z, z->pos_mime, m, n)) return ZIM_E_FORMATO;
    uint32_t i = 0;
    while (i < n && m[i] && z->nmime < 32) {
        uint32_t k = 0; while (i < n && m[i] && k + 1 < sizeof z->mime[0]) z->mime[z->nmime][k++] = (char)m[i++];
        z->mime[z->nmime][k] = 0; while (i < n && m[i]) i++;
        i++; z->nmime++;
    }
    return ZIM_OK;
}
const char *zim_mime(const struct zim *z, uint16_t m) { return m < z->nmime ? z->mime[m] : ""; }

static int parse_ent(const uint8_t *d, uint32_t n, struct zim_ent *e)
{
    if (n < 12) return ZIM_E_FORMATO;
    e->mime = r16(d); e->ns = (char)d[3]; e->redir = e->mime == 0xFFFF;
    uint32_t i;
    if (e->redir) { e->destino = r32(d + 8); e->cluster = e->blob = 0; i = 12; }
    else { if (n < 16) return ZIM_E_FORMATO; e->cluster = r32(d + 8); e->blob = r32(d + 12); e->destino = 0; i = 16; }
    if (e->mime == 0xFFFE || e->mime == 0xFFFD) return ZIM_E_FORMATO;
    uint32_t k = 0;
    while (i < n && d[i]) { if (k + 1 < sizeof e->ruta) e->ruta[k++] = (char)d[i]; i++; }
    e->ruta[k] = 0; if (i >= n) return ZIM_E_FORMATO;
    i++; k = 0;
    while (i < n && d[i]) { if (k + 1 < sizeof e->titulo) e->titulo[k++] = (char)d[i]; i++; }
    e->titulo[k] = 0; if (i >= n) return ZIM_E_FORMATO;
    if (!e->titulo[0]) scpy(e->titulo, e->ruta, sizeof e->titulo);
    return ZIM_OK;
}
int zim_entrada(const struct zim *z, uint32_t idx, struct zim_ent *e)
{
    if (idx >= z->entradas) return ZIM_E_FORMATO;
    uint8_t p[8]; if (lee(z, z->pos_url + (uint64_t)idx * 8, p, 8)) return ZIM_E_LEER;
    uint64_t off = r64(p);
    if (off >= z->tam) return ZIM_E_FORMATO;
    uint8_t d[600]; uint32_t n = z->tam - off < sizeof d ? (uint32_t)(z->tam - off) : sizeof d;
    if (lee(z, off, d, n)) return ZIM_E_LEER;
    return parse_ent(d, n, e);
}
int zim_pon_titulos(struct zim *z, const uint8_t *d, uint32_t n)
{
    if (!d || !n || n % 4 || n / 4 > z->entradas) return ZIM_E_FORMATO;
    for (uint32_t k = 0; k < n / 4; k++) if (r32(d + 4 * k) >= z->entradas) return ZIM_E_FORMATO;
    z->tit = (const uint32_t *)(const void *)d; z->ntit = n / 4;
    return ZIM_OK;
}
int zim_pon_titulos_disco(struct zim *z, uint64_t off, uint32_t n)
{
    if (!n || n % 4 || n / 4 > z->entradas || off > z->tam || n > z->tam - off) return ZIM_E_FORMATO;
    z->tit = 0; z->tit_disco = off; z->ntit = n / 4;
    return ZIM_OK;
}
uint32_t zim_ntitulos(const struct zim *z) { return (z->tit || z->tit_disco) ? z->ntit : z->sin_titulos ? 0 : z->entradas; }
int zim_entrada_titulo(const struct zim *z, uint32_t pos, struct zim_ent *e, uint32_t *idx)
{
    if (pos >= zim_ntitulos(z)) return ZIM_E_FORMATO;
    uint32_t i;
    if (z->tit) i = r32((const uint8_t *)(z->tit + pos));            /* SOMA_494: la lista de X/listing/titleOrdered/v0 */
    else if (z->tit_disco) { uint8_t p[4]; if (lee(z, z->tit_disco + (uint64_t)pos * 4, p, 4)) return ZIM_E_LEER; i = r32(p); }   /* SOMA_513_WIKI */
    else { uint8_t p[4]; if (lee(z, z->pos_titulo + (uint64_t)pos * 4, p, 4)) return ZIM_E_LEER; i = r32(p); }
    if (idx) *idx = i;
    return zim_entrada(z, i, e);
}
static int cmp_clave(char ns1, const char *a, char ns2, const char *b)
{
    if (ns1 != ns2) return (unsigned char)ns1 < (unsigned char)ns2 ? -1 : 1;
    while (*a && *a == *b) { a++; b++; }
    return (unsigned char)*a < (unsigned char)*b ? -1 : (unsigned char)*a > (unsigned char)*b ? 1 : 0;
}
int zim_busca_ruta(const struct zim *z, char ns, const char *ruta, uint32_t *idx)
{
    uint32_t lo = 0, hi = z->entradas;
    struct zim_ent e;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (zim_entrada(z, mid, &e)) return ZIM_E_LEER;
        int c = cmp_clave(e.ns, e.ruta, ns, ruta);
        if (c == 0) { *idx = mid; return ZIM_OK; }
        if (c < 0) lo = mid + 1; else hi = mid;
    }
    return ZIM_E_NO;
}
int zim_resuelve(const struct zim *z, uint32_t idx, struct zim_ent *e, uint32_t *final)
{
    for (int k = 0; k < 8; k++) {
        if (zim_entrada(z, idx, e)) return ZIM_E_FORMATO;
        if (!e->redir) { if (final) *final = idx; return ZIM_OK; }
        idx = e->destino;
    }
    return ZIM_E_FORMATO;
}

/* ---------------------------------------------------------------- busqueda por titulo */
void zim_pliega(const char *s, char *o, uint32_t cap)
{
    uint32_t k = 0;
    for (const unsigned char *p = (const unsigned char *)s; *p && k + 1 < cap; p++) {
        unsigned char c = *p;
        if (c >= 'A' && c <= 'Z') { o[k++] = (char)(c + 32); continue; }
        if (c == 0xC3 && p[1]) {
            unsigned char d = *++p; char r = 0;
            switch (d | 0x20) {
            case 0xA0: case 0xA1: case 0xA2: case 0xA3: case 0xA4: r = 'a'; break;
            case 0xA8: case 0xA9: case 0xAA: case 0xAB: r = 'e'; break;
            case 0xAC: case 0xAD: case 0xAE: case 0xAF: r = 'i'; break;
            case 0xB2: case 0xB3: case 0xB4: case 0xB5: case 0xB6: r = 'o'; break;
            case 0xB9: case 0xBA: case 0xBB: case 0xBC: r = 'u'; break;
            case 0xB1: r = 'n'; break;
            case 0xA7: r = 'c'; break;
            default: break;
            }
            if (r) { o[k++] = r; continue; }
            if (k + 2 < cap) { o[k++] = (char)0xC3; o[k++] = (char)d; }
            continue;
        }
        o[k++] = (char)c;
    }
    o[k] = 0;
}
static int empieza(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }
static int lower_bound(const struct zim *z, char ns, const char *t, uint32_t *pos)
{
    uint32_t lo = 0, hi = zim_ntitulos(z); struct zim_ent e;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (zim_entrada_titulo(z, mid, &e, 0)) return ZIM_E_LEER;
        if (cmp_clave(e.ns, e.titulo, ns, t) < 0) lo = mid + 1; else hi = mid;
    }
    *pos = lo; return ZIM_OK;
}
/* SOMA_513_WIKI: por la ruta (orden de URL, que tienen todas las ZIM): primera posicion >= (ns, t) */
static int lower_bound_ruta(const struct zim *z, char ns, const char *t, uint32_t *pos)
{
    uint32_t lo = 0, hi = z->entradas; struct zim_ent e;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (zim_entrada(z, mid, &e)) return ZIM_E_LEER;
        if (cmp_clave(e.ns, e.ruta, ns, t) < 0) lo = mid + 1; else hi = mid;
    }
    *pos = lo; return ZIM_OK;
}
int zim_busca_rutas(const struct zim *z, const char *q, uint32_t *idx, int max)
{
    char ns = z->nuevo ? 'C' : 'A';
    if (!q || !q[0] || max <= 0) return 0;
    char var[2][256]; uint32_t k = 0;
    while (q[k] == ' ') q++;
    for (; q[k] && k + 1 < sizeof var[0]; k++) var[0][k] = q[k] == ' ' ? '_' : q[k];
    var[0][k] = 0;
    while (k && var[0][k - 1] == '_') var[0][--k] = 0;
    if (!k) return 0;
    scpy(var[1], var[0], sizeof var[1]);
    unsigned char *c0 = (unsigned char *)var[1];
    if (c0[0] >= 'a' && c0[0] <= 'z') c0[0] = (unsigned char)(c0[0] - 32);
    else if (c0[0] == 0xC3 && c0[1] >= 0xA0 && c0[1] <= 0xBE) c0[1] = (unsigned char)(c0[1] - 0x20);
    int n = 0;
    for (int v = 0; v < 2 && n < max; v++) {
        if (v == 1 && !cmp_clave(ns, var[0], ns, var[1])) break;
        uint32_t pos; if (lower_bound_ruta(z, ns, var[v], &pos)) return n;
        struct zim_ent e;
        for (int g = 0; g < 200 && pos < z->entradas && n < max; g++, pos++) {
            if (zim_entrada(z, pos, &e) || e.ns != ns || !empieza(e.ruta, var[v])) break;
            if (!e.redir && !zim_es_articulo(z, &e)) continue;
            int ya = 0; for (int j = 0; j < n; j++) if (idx[j] == pos) ya = 1;
            if (!ya) idx[n++] = pos;
        }
    }
    return n;
}
int zim_busca_titulos(const struct zim *z, const char *q, uint32_t *idx, int max)
{
    char ns = z->nuevo ? 'C' : 'A';
    char pq[256]; zim_pliega(q, pq, sizeof pq);
    if (!pq[0] || max <= 0) return 0;
    char var[3][256]; int nv = 0;
    scpy(var[nv++], q, sizeof var[0]);
    scpy(var[nv], q, sizeof var[0]);                                       /* con la primera letra en mayuscula */
    unsigned char *c0 = (unsigned char *)var[nv];
    if (c0[0] >= 'a' && c0[0] <= 'z') c0[0] = (unsigned char)(c0[0] - 32);
    else if (c0[0] == 0xC3 && c0[1] >= 0xA0 && c0[1] <= 0xBE) c0[1] = (unsigned char)(c0[1] - 0x20);
    nv++;
    int n = 0;
    for (int v = 0; v < nv && n < max; v++) {
        uint32_t pos; if (lower_bound(z, ns, var[v], &pos)) return n;
        struct zim_ent e; char pt[256]; uint32_t ix;
        for (int k = 0; k < 400 && pos < zim_ntitulos(z) && n < max; k++, pos++) {
            if (zim_entrada_titulo(z, pos, &e, &ix)) break;
            if (e.ns != ns) break;
            zim_pliega(e.titulo, pt, sizeof pt);
            if (!empieza(pt, pq)) { if (k > 40) break; continue; }
            if (!e.redir && !zim_es_articulo(z, &e)) continue;
            int ya = 0; for (int j = 0; j < n; j++) if (idx[j] == ix) ya = 1;
            if (!ya) idx[n++] = ix;
        }
    }
    if (n < max) {                                                         /* SOMA_513_WIKI: y por la ruta (las redirecciones) */
        uint32_t r[32]; int m = zim_busca_rutas(z, q, r, max - n < 32 ? max - n : 32);
        for (int i = 0; i < m && n < max; i++) { int ya = 0; for (int j = 0; j < n; j++) if (idx[j] == r[i]) ya = 1; if (!ya) idx[n++] = r[i]; }
    }
    return n;
}

/* ---------------------------------------------------------------- clusters y blobs */
int zim_cluster(const struct zim *z, uint32_t c, uint64_t *off, uint32_t *tam, int *comp, int *ext)
{
    if (c >= z->clusters) return ZIM_E_FORMATO;
    uint8_t p[16];
    uint32_t n = c + 1 < z->clusters ? 16 : 8;
    if (lee(z, z->pos_cluster + (uint64_t)c * 8, p, n)) return ZIM_E_LEER;
    uint64_t a = r64(p), b = c + 1 < z->clusters ? r64(p + 8) : z->pos_check;
    if (a >= z->tam || b > z->tam || b <= a + 1 || b - a > (64u << 20)) return ZIM_E_FORMATO;
    uint8_t info; if (lee(z, a, &info, 1)) return ZIM_E_LEER;
    *off = a + 1; *tam = (uint32_t)(b - a - 1); *comp = info & 15; *ext = (info & 0x10) != 0;
    return ZIM_OK;
}
int zim_blob(const uint8_t *d, uint32_t n, int ext, uint32_t blob, uint32_t *ini, uint32_t *largo)
{
    uint32_t w = ext ? 8 : 4;
    if (n < w) return ZIM_E_FORMATO;
    uint64_t primero = ext ? r64(d) : r32(d);
    if (primero % w || primero > n || primero < w) return ZIM_E_FORMATO;
    uint64_t nb = primero / w - 1;
    if (blob >= nb) return ZIM_E_FORMATO;
    uint64_t a = ext ? r64(d + (uint64_t)blob * w) : r32(d + (uint64_t)blob * w);
    uint64_t b = ext ? r64(d + (uint64_t)(blob + 1) * w) : r32(d + (uint64_t)(blob + 1) * w);
    if (a > b || b > n || a < primero) return ZIM_E_FORMATO;
    *ini = (uint32_t)a; *largo = (uint32_t)(b - a);
    return ZIM_OK;
}
int zim_es_articulo(const struct zim *z, const struct zim_ent *e)
{
    if (e->redir) return 0;
    if (e->ns != (z->nuevo ? 'C' : 'A')) return 0;
    const char *m = zim_mime(z, e->mime);
    return empieza(m, "text/html");
}

/* ---------------------------------------------------------------- enlaces */
int zim_enlace(const struct zim *z, char ns_art, const char *ruta_art, const char *href, char *ns, char *ruta, uint32_t cap)
{
    char h[300]; uint32_t k = 0;
    if (!href || !href[0] || href[0] == '#') return ZIM_E_NO;
    if (empieza(href, "http:") || empieza(href, "https:") || empieza(href, "//") || empieza(href, "mailto:") || empieza(href, "data:") || empieza(href, "javascript:")) return ZIM_E_NO;
    for (const char *s = href; *s && *s != '#' && *s != '?' && k + 1 < sizeof h; s++) {          /* sin fragmento ni consulta, %XX resuelto */
        if (*s == '%' && s[1] && s[2]) {
            int a = s[1], b = s[2], va = a >= '0' && a <= '9' ? a - '0' : (a | 32) >= 'a' && (a | 32) <= 'f' ? (a | 32) - 'a' + 10 : -1;
            int vb = b >= '0' && b <= '9' ? b - '0' : (b | 32) >= 'a' && (b | 32) <= 'f' ? (b | 32) - 'a' + 10 : -1;
            if (va >= 0 && vb >= 0) { h[k++] = (char)(va * 16 + vb); s += 2; continue; }
        }
        h[k++] = *s;
    }
    h[k] = 0;
    if (!h[0]) return ZIM_E_NO;
    /* base: la carpeta del articulo ("A/Madrid" -> "A/"; con el esquema nuevo, la ruta dentro de C) */
    char base[300]; base[0] = 0;
    if (!z->nuevo) { base[0] = ns_art; base[1] = '/'; base[2] = 0; }
    { uint32_t bl = slen(base); scpy(base + bl, ruta_art, sizeof base - bl); }
    char *seg[64]; int ns_ = 0; char tmp[600];
    uint32_t t = 0;
    if (h[0] != '/') { for (uint32_t i = 0; base[i] && t + 1 < sizeof tmp; i++) tmp[t++] = base[i]; while (t && tmp[t - 1] != '/') t--; }
    for (uint32_t i = (h[0] == '/') ? 1 : 0; h[i] && t + 1 < sizeof tmp; i++) tmp[t++] = h[i];
    tmp[t] = 0;
    /* partir por '/' y quitar "." y ".." */
    char *p = tmp;
    while (*p) {
        char *s = p; while (*p && *p != '/') p++;
        int fin = !*p; *p = 0;
        if (s[0] == '.' && s[1] == 0) { }
        else if (s[0] == '.' && s[1] == '.' && s[2] == 0) { if (ns_) ns_--; }
        else if (s[0] && ns_ < 64) seg[ns_++] = s;
        if (!fin) p++;
    }
    if (!ns_) return ZIM_E_NO;
    int ini = 0;
    if (z->nuevo) *ns = 'C';
    else { if (slen(seg[0]) != 1) return ZIM_E_NO; *ns = seg[0][0]; ini = 1; }
    uint32_t o = 0;
    for (int i = ini; i < ns_; i++) {
        if (o && o + 1 < cap) ruta[o++] = '/';
        for (const char *c = seg[i]; *c && o + 1 < cap; c++) ruta[o++] = *c;
    }
    if (cap) ruta[o < cap ? o : cap - 1] = 0;
    return o ? ZIM_OK : ZIM_E_NO;
}
