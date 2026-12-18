/* SOMA_694_NEOGEO_ZIP: ver ng_zip.h */
#include "ng_zip.h"
#include "arc_inflate.h"

static uint32_t le16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
#ifndef NGZ_FICHA
static uint32_t le32(const uint8_t *p) { return le16(p) | le16(p + 2) << 16; }
#endif
static char baja(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }

#ifndef NGZ_FICHA                         /* el nucleo x86_64 solo mira el nombre del primer chip (ngz_parece_juego) */
/* ================================================================ CRC-32 */
static uint32_t g_crc[256]; static int g_crc_ok;
static uint32_t crc32(const uint8_t *d, uint32_t n)
{
    if (!g_crc_ok) {
        for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; g_crc[i] = c; }
        g_crc_ok = 1;
    }
    uint32_t c = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < n; i++) c = g_crc[(c ^ d[i]) & 255] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

/* ================================================================ el .zip */
#endif
int ngz_es_zip(const uint8_t *d, uint32_t n) { return n >= 22 && d[0] == 'P' && d[1] == 'K' && d[2] == 3 && d[3] == 4; }
#ifndef NGZ_FICHA
int ngz_lista(const uint8_t *z, uint32_t n, struct ngz_ent *e, int max)
{
    if (n < 22) return -1;
    uint32_t fin = 0; int hay = 0;                                 /* el final del directorio: en los ultimos 64 KB + 22 */
    for (uint32_t i = n - 22; ; i--) {
        if (le32(z + i) == 0x06054B50u) { fin = i; hay = 1; break; }
        if (!i || n - i > 65557u) break;
    }
    if (!hay) return -1;
    uint32_t cuantas = le16(z + fin + 10), cd_tam = le32(z + fin + 12), cd = le32(z + fin + 16);
    if (cd > fin || cd_tam > fin - cd) return -1;
    int k = 0; uint32_t p = cd;
    for (uint32_t i = 0; i < cuantas && k < max; i++) {
        if (p + 46 > fin || le32(z + p) != 0x02014B50u) return -1;
        uint32_t nl = le16(z + p + 28), xl = le16(z + p + 30), cl = le16(z + p + 32);
        if (p + 46 + nl + xl + cl > fin) return -1;
        struct ngz_ent *x = &e[k];
        x->metodo = le16(z + p + 10); x->crc = le32(z + p + 16); x->comp = le32(z + p + 20); x->tam = le32(z + p + 24); x->off = le32(z + p + 42);
        const char *nom = (const char *)z + p + 46; uint32_t ini = 0;
        for (uint32_t j = 0; j < nl; j++) if (nom[j] == '/' || nom[j] == '\\') ini = j + 1;   /* sin carpetas */
        uint32_t m = 0;
        for (uint32_t j = ini; j < nl && m + 1 < sizeof x->nombre; j++) { char c = nom[j]; x->nombre[m++] = (uint8_t)c < 32 ? '_' : baja(c); }
        x->nombre[m] = 0;
        p += 46 + nl + xl + cl;
        if (m && x->tam && (x->metodo == 0 || x->metodo == 8)) k++;  /* las carpetas y lo que no se sabe sacar, fuera */
    }
    return k;
}
const struct ngz_ent *ngz_busca(const struct ngz_ent *e, int ne, const char *nombre)
{
    for (int i = 0; i < ne; i++) {
        const char *a = e[i].nombre, *b = nombre;
        while (*a && baja(*b) == *a) { a++; b++; }
        if (!*a && !*b) return &e[i];
    }
    return 0;
}
int ngz_saca(const uint8_t *z, uint32_t n, const struct ngz_ent *e, uint8_t *out, uint32_t cap)
{
    if (cap < e->tam || e->off > n || n - e->off < 30 || le32(z + e->off) != 0x04034B50u) return -1;
    uint32_t d = e->off + 30 + le16(z + e->off + 26) + le16(z + e->off + 28);
    if (d > n || e->comp > n - d) return -1;
    const uint8_t *in = z + d;
    if (e->metodo == 0) {
        if (e->comp != e->tam) return -1;
        for (uint32_t i = 0; i < e->tam; i++) out[i] = in[i];
    } else {
        static struct ainf inf;
        ainf_ini(&inf);
        uint32_t ui = 0, uo = 0;
        for (int guarda = 0; guarda < 1 << 20; guarda++) {
            uint32_t us = 0, he = 0;
            int r = ainf_paso(&inf, in + ui, e->comp - ui, 1, out + uo, e->tam - uo, &us, &he);
            ui += us; uo += he;
            if (r == AINF_FIN || (r == AINF_SIGUE && uo == e->tam)) break;   /* lleno: el fin de bloque no hace falta (manda el CRC) */
            if (r < 0 || (!us && !he)) return -1;
        }
        if (uo != e->tam) return -1;
    }
    return crc32(out, e->tam) == e->crc ? 0 : -1;
}

#endif
/* ================================================================ un juego de MAME */
/* "201-c1.c1" -> tipo 'c', numero 1; "sp2" -> 'p' 2; "v21" -> 'w' (ADPCM-B) 1; "p1.bin" -> 'p' 1. 0 si no es un chip conocido */
static int chip(const char *nom, int *num)
{
    char clave[16]; int k = 0;
    const char *pto = 0, *gui = 0;
    for (const char *p = nom; *p; p++) { if (*p == '.') pto = p; if (*p == '-' || *p == '_') gui = p; }   /* SOMA_884_NEOGEO_ZIP: "kof98_p1.rom" como "kof98-p1.rom" */
    const char *ext = pto ? pto + 1 : "";
    int ok_ext = ext[0] >= 'a' && ext[0] <= 'z';
    { const char *q = ext; while (*q >= 'a' && *q <= 'z') q++; if (!(*q >= '0' && *q <= '9')) ok_ext = 0; while (*q >= '0' && *q <= '9') q++; if (*q) ok_ext = 0; }
    const char *src = ok_ext ? ext : gui ? gui + 1 : nom;
    while (src[k] && src[k] != '.' && k < (int)sizeof clave - 1) { clave[k] = src[k]; k++; }
    clave[k] = 0;
    int i = 0; while (clave[i] >= 'a' && clave[i] <= 'z') i++;
    if (!i || !(clave[i] >= '0' && clave[i] <= '9')) return 0;
    int v = 0; for (int j = i; clave[j]; j++) { if (clave[j] < '0' || clave[j] > '9') return 0; v = v * 10 + clave[j] - '0'; }
    if (i == 1 && clave[0] == 'p') { *num = v; return 'p'; }
    if (i == 2 && (clave[0] == 'p' || clave[0] == 'e' || clave[0] == 's') && clave[1] == 'p' && clave[0] != 'p') { *num = v; return 'p'; }   /* ep1, sp2 */
    if (i == 2 && clave[0] == 'p' && clave[1] == 'g') { *num = v; return 'p'; }
    if (i == 1 && clave[0] == 's') { *num = v; return 's'; }
    if (i == 1 && clave[0] == 'm') { *num = v; return 'm'; }
    if (i == 1 && clave[0] == 'v') { if (v >= 21 && v <= 29) { *num = v - 20; return 'w'; } *num = v; return 'v'; }
    if (i == 1 && clave[0] == 'c') { *num = v; return 'c'; }
    return 0;
}
/* SOMA_884_NEOGEO_ZIP: el tipo de chip de un nombre de archivo cualquiera (sin carpeta; mayusculas o minusculas) */
int ngz_chip_de(const char *nombre, int *num)
{
    char nom[48]; uint32_t k = 0;
    for (; nombre[k] && k + 1 < sizeof nom; k++) nom[k] = baja(nombre[k]);
    nom[k] = 0;
    int v = 0; int t = k ? chip(nom, &v) : 0;
    if (num) *num = v;
    return t;
}
int ngz_parece_juego(const uint8_t *z, uint32_t n)
{
    if (!ngz_es_zip(z, n) || n < 30) return 0;
    uint32_t nl = le16(z + 26); char nom[48]; uint32_t k = 0, ini = 0;
    if (30 + nl > n) return 0;
    for (uint32_t j = 0; j < nl; j++) if (z[30 + j] == '/') ini = j + 1;
    for (uint32_t j = ini; j < nl && k + 1 < sizeof nom; j++) nom[k++] = baja((char)z[30 + j]);
    nom[k] = 0;
    int num = 0; return k > 0 && chip(nom, &num) != 0;
}
#ifndef NGZ_FICHA
struct trozos { int idx[16]; };
static void reparte(const struct ngz_ent *e, int ne, int tipo, struct trozos *t)
{
    for (int i = 0; i < 16; i++) t->idx[i] = -1;
    for (int i = 0; i < ne; i++) { int num = 0; if (chip(e[i].nombre, &num) == tipo && num >= 1 && num <= 16 && t->idx[num - 1] < 0) t->idx[num - 1] = i; }
}
static uint32_t suma(const struct ngz_ent *e, const struct trozos *t)
{
    uint64_t s = 0;
    for (int i = 0; i < 16; i++) if (t->idx[i] >= 0) s += e[t->idx[i]].tam;
    return s > 0x7FFFFFFFu ? 0x7FFFFFFFu : (uint32_t)s;
}
static uint32_t tam_p(const struct ngz_ent *e, const struct trozos *p)
{
    if (p->idx[0] < 0) return 0;
    uint32_t t1 = e[p->idx[0]].tam, t = t1;
    if (p->idx[1] >= 0) t = ((t1 + 0xFFFFFu) & ~0xFFFFFu) + e[p->idx[1]].tam;   /* p2 empieza en el siguiente mega */
    return t;
}
static int pares_c(const struct ngz_ent *e, const struct trozos *c)
{
    for (int i = 0; i < 16; i += 2) {
        if ((c->idx[i] < 0) != (c->idx[i + 1] < 0)) return 0;      /* cada chip impar con su par */
        if (c->idx[i] >= 0 && e[c->idx[i]].tam != e[c->idx[i + 1]].tam) return 0;
    }
    return 1;
}
uint32_t ngz_tam_neo(const struct ngz_ent *e, int ne)
{
    struct trozos p, s, m, v, w, c;
    reparte(e, ne, 'p', &p); reparte(e, ne, 's', &s); reparte(e, ne, 'm', &m); reparte(e, ne, 'v', &v); reparte(e, ne, 'w', &w); reparte(e, ne, 'c', &c);
    uint32_t tp = tam_p(e, &p);
    if (!tp || c.idx[0] < 0 || !pares_c(e, &c)) return 0;
    uint64_t t = 4096ull + tp + suma(e, &s) + suma(e, &m) + suma(e, &v) + suma(e, &w) + suma(e, &c);
    return t > 0x7FFFFFFFull ? 0 : (uint32_t)t;
}
static void pon32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static int saca_seguidos(const uint8_t *z, uint32_t n, const struct ngz_ent *e, const struct trozos *t, uint8_t *out, uint32_t cap)
{
    uint32_t o = 0;
    for (int i = 0; i < 16; i++) {
        if (t->idx[i] < 0) continue;
        const struct ngz_ent *x = &e[t->idx[i]];
        if (x->tam > cap - o || ngz_saca(z, n, x, out + o, cap - o)) return -1;
        o += x->tam;
    }
    return 0;
}
uint32_t ngz_tam_aux(const struct ngz_ent *e, int ne)
{
    struct trozos c; reparte(e, ne, 'c', &c);
    uint32_t m = 0;
    for (int i = 0; i < 16; i++) if (c.idx[i] >= 0 && e[c.idx[i]].tam > m) m = e[c.idx[i]].tam;
    return m;
}
int ngz_arma_neo(const uint8_t *z, uint32_t n, const struct ngz_ent *e, int ne, uint8_t *out, uint32_t cap, uint8_t *aux, uint32_t aux_cap, const char *nombre)
{
    struct trozos p, s, m, v, w, c;
    reparte(e, ne, 'p', &p); reparte(e, ne, 's', &s); reparte(e, ne, 'm', &m); reparte(e, ne, 'v', &v); reparte(e, ne, 'w', &w); reparte(e, ne, 'c', &c);
    uint32_t total = ngz_tam_neo(e, ne);
    if (!total || cap < total) return -1;
    uint32_t tp = tam_p(e, &p), ts = suma(e, &s), tm = suma(e, &m), tv = suma(e, &v), tw = suma(e, &w), tc = suma(e, &c);
    for (uint32_t i = 0; i < 4096; i++) out[i] = 0;
    out[0] = 'N'; out[1] = 'E'; out[2] = 'O'; out[3] = 1;
    pon32(out + 4, tp); pon32(out + 8, ts); pon32(out + 12, tm); pon32(out + 16, tv); pon32(out + 20, tw); pon32(out + 24, tc);
    for (int i = 0; nombre && nombre[i] && i < 32; i++) out[44 + i] = (uint8_t)nombre[i];
    uint8_t *d = out + 4096;
    /* P: p1 al principio; p2 en el mega siguiente (lo de en medio, a $FF) */
    for (uint32_t i = 0; i < tp; i++) d[i] = 0xFF;
    if (ngz_saca(z, n, &e[p.idx[0]], d, tp)) return -1;
    if (p.idx[1] >= 0) { uint32_t o = (e[p.idx[0]].tam + 0xFFFFFu) & ~0xFFFFFu; if (ngz_saca(z, n, &e[p.idx[1]], d + o, tp - o)) return -1; }
    d += tp;
    if (saca_seguidos(z, n, e, &s, d, ts)) return -1;
    d += ts;
    if (saca_seguidos(z, n, e, &m, d, tm)) return -1;
    d += tm;
    if (saca_seguidos(z, n, e, &v, d, tv)) return -1;
    d += tv;
    if (saca_seguidos(z, n, e, &w, d, tw)) return -1;
    d += tw;
    /* C: cada par (c1 y c2, c3 y c4...) entrelazado byte a byte (el impar en los pares). El impar se saca en la mitad alta de su
     * sitio y el par en el auxiliar; al entrelazar hacia delante se escribe en 2k y 2k+1 y se lee en t+k, que nunca esta antes */
    for (int i = 0; i < 16; i += 2) {
        if (c.idx[i] < 0) continue;
        uint32_t t = e[c.idx[i]].tam;
        if (t > aux_cap || 2u * t > (uint32_t)(out + cap - d)) return -1;
        if (ngz_saca(z, n, &e[c.idx[i]], d + t, t) || ngz_saca(z, n, &e[c.idx[i + 1]], aux, t)) return -1;
        for (uint32_t k = 0; k < t; k++) { uint8_t x = d[t + k]; d[2 * k] = x; d[2 * k + 1] = aux[k]; }
        d += 2 * t;
    }
    return 0;
}
#endif
