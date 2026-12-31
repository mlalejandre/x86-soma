/* SOMA_1410_NEOGEO_MOTOR: ver neo_dat.h */
#include "neo_dat.h"
#include "neo_ens.h"
#include "neo_textos.h"

#define MAX_COSAS 64                      /* personajes o niveles */
#define MAX_OBJ 250
struct dat { const struct deco_es *es; struct ndat_res *r; const char *arch; uint32_t lin; int memoria; struct tx t; const void *ni, *ef; int nni, nef; /* SOMA_1427_NEOGEO_ZONAS: los niveles y los efectos, para las zonas */ };
static void mal(struct dat *d, const char *a, const char *b, const char *c)
{
    if (d->r->nerr++ >= NENS_ERR_MAX) return;
    struct tx *t = &d->r->err; tx_pon(t, d->arch); if (d->lin) { tx_pon(t, ", l\303\255nea "); tx_num(t, d->lin); } tx_pon(t, ": "); tx_pon(t, a); if (b) tx_pon(t, b); if (c) tx_pon(t, c); tx_c(t, '\n');
}
static int nada(uint32_t c) { return (c >> 24) < 128 || (c & 0xFFFFFF) == 0xFF00FF; }

/* ---------------------------------------------------------------- los colores */
static uint32_t rgb(uint16_t c) { uint32_t o = 0; for (int i = 0; i < 3; i++) { int v = (c >> (8 - 4 * i) & 15) << 1 | (c >> (14 - i) & 1); o = o << 8 | (uint32_t)(v * 255 / 31); } return o; }
static uint32_t lejos(uint32_t a, uint32_t b) { int r = (int)(a >> 16 & 255) - (int)(b >> 16 & 255), g = (int)(a >> 8 & 255) - (int)(b >> 8 & 255), z = (int)(a & 255) - (int)(b & 255); return (uint32_t)(3 * r * r + 6 * g * g + z * z); }
struct col { uint16_t c; uint32_t n; };
/* deja como mucho max colores: junta los dos mas parecidos, y se queda el que mas se usa */
static int reduce(struct col *c, int n, int max, uint16_t *de, uint16_t *a, int *ncam)
{
    while (n > max) {
        int x = 0, y = 1; uint32_t m = 0xFFFFFFFF;
        for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) { uint32_t l = lejos(rgb(c[i].c), rgb(c[j].c)); uint64_t p = (uint64_t)(l + 1) * (c[i].n < c[j].n ? c[i].n : c[j].n); if (p > 0xFFFFFFFE) p = 0xFFFFFFFE; if ((uint32_t)p < m) { m = (uint32_t)p; x = i; y = j; } }
        if (c[x].n < c[y].n) { int z = x; x = y; y = z; }
        if (de && *ncam < 4096) { for (int k = 0; k < *ncam; k++) if (a[k] == c[y].c) a[k] = c[x].c; de[*ncam] = c[y].c; a[(*ncam)++] = c[x].c; }
        c[x].n += c[y].n; c[y] = c[--n];
    }
    return n;
}
static int cerca(uint16_t c, const uint16_t *pal, int n) { int m = 1; uint32_t d = 0xFFFFFFFF; for (int i = 1; i < n; i++) { if (pal[i] == c) return i; uint32_t l = lejos(rgb(c), rgb(pal[i])); if (l < d) { d = l; m = i; } } return m; }

void ndat_suelta(struct ndat_casillas *c) { if (c->tejas) deco_free(c->tejas); if (c->mapa) deco_free(c->mapa); c->tejas = 0; c->mapa = 0; }
int ndat_casillas(const uint32_t *px, uint32_t w, uint32_t h, int junta, struct ndat_casillas *o)
{
    dzero(o, sizeof *o); uint32_t tw = (w + 15) / 16, th = (h + 15) / 16, nt = tw * th; if (!nt || nt > 65536) return DECO_E_FORMATO;
    uint16_t (*tc)[16] = (uint16_t (*)[16])deco_alloc(nt * 32), *pix = (uint16_t *)deco_alloc(256 * 2); uint8_t *ncol = (uint8_t *)deco_alloc(nt * 2), *su = ncol + nt; int n[NDAT_PALETAS]; o->tejas = (uint8_t *)deco_alloc((nt + 1) * 128); o->mapa = (uint16_t *)deco_alloc(nt * 2); uint32_t *hs = (uint32_t *)deco_alloc((nt + 1) * 4);
    int x = 0; if (!tc || !pix || !ncol || !o->tejas || !o->mapa || !hs) { x = DECO_E_MEMORIA; goto fin; }
    o->w = tw; o->h = th; for (int i = 0; i < NDAT_PALETAS; i++) { n[i] = 1; for (int j = 0; j < 16; j++) o->pal[i][j] = j ? 0 : 0x8000; }
    /* los colores de cada casilla (quince como mucho) */
    for (uint32_t t = 0; t < nt; t++) {
        struct col c[256]; int k = 0; uint32_t x0 = t % tw * 16, y0 = t / tw * 16;
        for (uint32_t y = y0; y < y0 + 16 && y < h; y++) for (uint32_t xx = x0; xx < x0 + 16 && xx < w; xx++) { uint32_t p = px[y * w + xx]; if (nada(p)) continue; uint16_t v = nens_color(p); int j = 0; while (j < k && c[j].c != v) j++; if (j == k) { c[k].c = v; c[k++].n = 0; } c[j].n++; }
        if (k > 15) { k = reduce(c, k, 15, 0, 0, 0); o->reducidos++; }
        for (int j = 0; j < k; j++) tc[t][j] = c[j].c;
        ncol[t] = (uint8_t)k; su[t] = 255;
    }
    /* de las que mas colores tienen a las que menos, cada una a la paleta en la que menos haya que anadir */
    for (int k = 15; k >= 0; k--) for (uint32_t t = 0; t < nt; t++) if (ncol[t] == k) {
        int mejor = -1, menos = 99; for (int p = 0; p < o->npal; p++) { int f = 0; for (int j = 0; j < k; j++) { int q = 1; while (q < n[p] && o->pal[p][q] != tc[t][j]) q++; f += q == n[p]; } if (n[p] + f <= 16 && f < menos) { menos = f; mejor = p; } }
        if (mejor < 0 && o->npal < NDAT_PALETAS) mejor = o->npal++;
        if (mejor < 0) { uint64_t e = ~0ull; o->reducidos++; for (int p = 0; p < o->npal; p++) { uint64_t s = 0; for (int j = 0; j < k; j++) s += lejos(rgb(tc[t][j]), rgb(o->pal[p][cerca(tc[t][j], o->pal[p], n[p])])); if (s < e) { e = s; mejor = p; } } }
        else for (int j = 0; j < k; j++) { int q = 1; while (q < n[mejor] && o->pal[mejor][q] != tc[t][j]) q++; if (q == n[mejor]) o->pal[mejor][n[mejor]++] = tc[t][j]; }
        su[t] = (uint8_t)mejor;
    }
    dzero(o->tejas, 128); hs[0] = 0; o->n = 1;
    for (uint32_t t = 0; t < nt; t++) {
        uint8_t ix[256]; int p = su[t], algo = 0; uint32_t x0 = t % tw * 16, y0 = t / tw * 16; uint16_t uc = 0; int ui = 0;
        for (uint32_t y = 0; y < 16; y++) for (uint32_t q = 0; q < 16; q++) { uint32_t c = y0 + y < h && x0 + q < w ? px[(y0 + y) * w + x0 + q] : 0; if (nada(c)) { ix[y * 16 + q] = 0; continue; } uint16_t v = nens_color(c); if (!ui || v != uc) { uc = v; ui = cerca(v, o->pal[p], n[p]); } ix[y * 16 + q] = (uint8_t)ui; algo = 1; }
        uint32_t k = 0; if (algo || !junta) {
            uint8_t *b = o->tejas + o->n * 128; teja_pon(TEJA_NEOSPR, ix, b); uint32_t f = fnv(b, 128); k = o->n;
            if (junta) { for (k = 1; k < o->n; k++) if (hs[k] == f) { uint32_t j = 0; while (j < 128 && o->tejas[k * 128 + j] == b[j]) j++; if (j == 128) break; } }
            if (k == o->n) { hs[k] = f; o->n++; }
        }
        o->mapa[t] = (uint16_t)((k & 0xFFF) | (uint32_t)p << 12);
    }
    if (!o->npal) o->npal = 1;
    if (junta && o->n > 4096) x = DECO_E_FORMATO;
fin:
    if (tc) deco_free(tc);
    if (pix) deco_free(pix);
    if (ncol) deco_free(ncol);
    if (hs) deco_free(hs);
    if (x) ndat_suelta(o);
    return x;
}

/* ---------------------------------------------------------------- los textos */
static int letra(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_'; }
static int cifra(char c) { return c >= '0' && c <= '9'; }
static const char *sal(const char *p) { while (*p == ' ' || *p == '\t') p++; return p; }
static int pal(const char **ps, char *o, uint32_t cap) { const char *p = sal(*ps); uint32_t k = 0; while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r' && *p != ',') { if (k + 1 < cap) o[k++] = *p; p++; } o[k] = 0; p = sal(p); if (*p == ',') p++; *ps = p; return k > 0; }
static int num(const char **ps, int *v) { const char *p = sal(*ps); int s = 1, n = 0, k = 0; if (*p == '-') { s = -1; p++; } while (cifra(*p)) { if (n < 1000000) n = n * 10 + (*p - '0'); p++; k++; } if (!k) return 0; p = sal(p); if (*p == ',') p++; *v = n * s; *ps = p; return 1; }
static int fijo(const char **ps, int *v)                                  /* con decimales; de 16 bits de fraccion */
{
    const char *p = sal(*ps); int s = 1, k = 0; int64_t n = 0, f = 0, d = 1; if (*p == '-') { s = -1; p++; }
    while (cifra(*p)) { if (n < 100000) n = n * 10 + (*p - '0'); p++; k++; }
    if (*p == '.' || *p == ',') { p++; while (cifra(*p)) { if (d < 100000) { f = f * 10 + (*p - '0'); d *= 10; } p++; k++; } }
    if (!k || n > 32000) return 0;
    *v = (int)(s * ((n << 16) + (f << 16) / d)); *ps = p; return 1;
}
static int si_no(const char *p) { p = sal(p); return *p == 's' || *p == 'S' || *p == '1'; }
static void nombre_c(const char *n, struct tx *t) { for (; *n; n++) tx_c(t, *n >= 'a' && *n <= 'z' ? (char)(*n - 32) : letra(*n) || cifra(*n) ? *n : '_'); }
struct cosa { char n[32]; };
static int lista(struct dat *d, const uint8_t *pt, uint32_t pn, const char *clave, struct cosa *c)   /* los nombres de proyecto.txt */
{
    char *v = (char *)deco_alloc(4096); int n = 0; if (!v) { d->memoria = 1; return 0; }
    if (texto_valor(pt, pn, clave, v, 4096)) { const char *p = v; char q[40]; while (pal(&p, q, sizeof q)) { int bien = letra(q[0]) && dl(q) < 31; for (const char *z = q; *z; z++) if (!letra(*z) && !cifra(*z)) bien = 0; if (!bien) { mal(d, clave, ": ese nombre no vale (letras sin tilde, cifras y _): ", q); continue; } int ya = 0; for (int i = 0; i < n; i++) if (dig(c[i].n, q)) ya = 1; if (ya) continue; if (n >= MAX_COSAS) { mal(d, clave, ": como mucho, 64", 0); break; } dcp(c[n++].n, q, 32); } }
    deco_free(v); return n;
}
static int busca(const struct cosa *c, int n, const char *q) { for (int i = 0; i < n; i++) if (dig(c[i].n, q)) return i; return -1; }
static char *trae(struct dat *d, const char *dir, const char *n, char *ruta, uint32_t cap)
{
    dcp(ruta, dir, cap); uint32_t k = dl(ruta); dcp(ruta + k, n, cap - k); k = dl(ruta); dcp(ruta + k, ".txt", cap - k); uint8_t *b = 0; int r = d->es->lee(d->es->ctx, ruta, &b); d->arch = ruta; d->lin = 0;
    if (r < 0) { mal(d, "no encuentro este archivo, y proyecto.txt lo nombra", 0, 0); return 0; }
    char *t = (char *)deco_alloc((uint32_t)r + 1); if (!t) { d->memoria = 1; deco_free(b); return 0; } dmov(t, b, (uint32_t)r); t[r] = 0; deco_free(b); return t;
}
static uint32_t *imagen(struct dat *d, const char *ruta, uint32_t *w, uint32_t *h)
{
    uint8_t *b = 0; int n = d->es->lee(d->es->ctx, ruta, &b); if (n < 0) { mal(d, "no encuentro la imagen ", ruta, 0); return 0; }
    const char *e = 0; uint32_t *p = deco_png_lee(b, (uint32_t)n, w, h, &e); deco_free(b); if (!p) mal(d, ruta, ": ", e ? e : "no es un PNG que sepa leer"); return p;
}
static int guarda(struct dat *d, const char *a, const char *n, const uint8_t *b, uint32_t t) { char r[96]; dcp(r, a, sizeof r); uint32_t k = dl(r); dcp(r + k, n, (uint32_t)sizeof r - k); k = dl(r); dcp(r + k, ".bin", (uint32_t)sizeof r - k); if (d->es->escribe(d->es->ctx, r, b, t)) { mal(d, "no se pudo escribir ", r, 0); return -1; } return 0; }
static void lista_w(struct tx *t, const uint16_t *v, uint32_t n) { tx_c(t, '['); for (uint32_t i = 0; i < n; i++) { if (i) tx_pon(t, i % 32 ? "," : ",\n    "); tx_num(t, v[i]); } tx_c(t, ']'); }

/* clave: valor. 1 si la linea es de esa clave */
static int es(const char *l, const char *c, const char **v) { uint32_t i = 0; while (c[i] && l[i] == c[i]) i++; if (c[i]) return 0; const char *p = sal(l + i); if (*p != ':') return 0; *v = sal(p + 1); return 1; }

/* ---------------------------------------------------------------- un personaje */
/* SOMA_1425_NEOGEO_CAJAS: "cuerpo N:" o "golpe N:", la caja de un dibujo */
static int caja_de(const char *l, int *n, const char **v)
{
    const char *c = l[0] == 'c' ? "cuerpo" : "golpe"; uint32_t i = 0; while (c[i] && l[i] == c[i]) i++; if (c[i] || l[i] != ' ') return 0;
    const char *p = sal(l + i); int x = 0, hay = 0; while (*p >= '0' && *p <= '9' && x < 1000) { x = x * 10 + (*p++ - '0'); hay = 1; } p = sal(p); if (!hay || *p != ':' || x > 255) return 0;
    *n = x; *v = sal(p + 1); return 1;
}
static const char *const MODOS[] = { "jugador", "nave", "patrulla", "saltador", "volador", "persigue", "torreta", "bala", "premio", "vida", "cura", "meta", "caja", "jefe", "decorado", "caida", "propio", "control", "muelle", "plataforma", "arma", "llave", "puerta", "luchador", 0 };
static const char *const ATAQUES[] = { "suyo", "apunta", "recto", "abanico", "lluvia", "circulo", "embiste", 0 };
static const char *const ANIMS[] = { "quieto", "anda", "salta", "cae", "ataca", "herido", "muere", "otra", 0 };
static int cual(const char *const *L, const char *q) { for (int i = 0; L[i]; i++) if (dig(L[i], q)) return i; return -1; }
static void opciones(struct dat *d, const char *a, const char *q, const char *const *L) { struct tx t; dzero(&t, sizeof t); tx_pon(&t, q); tx_pon(&t, " (hay: "); for (int i = 0; L[i]; i++) { if (i) tx_pon(&t, ", "); tx_pon(&t, L[i]); } tx_c(&t, ')'); mal(d, a, t.d ? t.d : q, 0); tx_libera(&t); }
struct pers { char img[96], bala[32], son[4][32], suelta[32], dice[32]; int ataque, recorrido, vertical; int fw, fh, modo, propio, c[4], g[4], hayc, hayg, vel, salto, vida, dano, cad, puntos, pisa, vuela, hay_vuela; uint8_t cu[256], ad[8], an[8], au[8]; int nc; uint8_t cs[128]; char csn[16][32]; int ncs; /* SOMA_1442_NEOGEO_PISADAS: que efecto suena en cada cuadro: uno mas que su sitio en csn */ uint8_t cj[256][8], hcj[256]; /* SOMA_1425_NEOGEO_CAJAS: las cajas de cada dibujo; hcj: 1 tiene cuerpo propio, 2 golpe propio */
    int atras, hay_atras, nmo; char nombre[24]; struct mov { char n[24], v[420]; int lin; } mo[16];   /* SOMA_1437_NEOGEO_GOLPES */
    int tam, crece, encoge, late, late_n; };                              /* SOMA_1436_NEOGEO_ENCOGE: tam y late, en tantos por ciento; crece y late_n, en cuadros */
/* una caja, a a/16 de ancho y v/256 de alto; lo que habia no se queda en nada */
static void caja_encoge(int *c, int a, int v)
{
    int x0 = c[0] * a / 16, y0 = c[1] * v / 256, x1 = (c[0] + c[2]) * a / 16, y1 = ((c[1] + c[3]) * v + 128) / 256;
    c[2] = c[2] > 0 && x1 <= x0 ? 1 : x1 - x0; c[3] = c[3] > 0 && y1 <= y0 ? 1 : y1 - y0; c[0] = x0; c[1] = y0;
}
static void son(struct dat *d, struct tx *t, const char *n, const struct cosa *ef, int nef) { if (!n[0] || dig(n, "no")) { tx_pon(t, "0"); return; } int i = busca(ef, nef, n); if (i < 0) { mal(d, "no hay ning\303\272n efecto que se llame ", n, " (los hay en sonido/efectos.txt)"); tx_c(t, '0'); return; } tx_pon(t, "S_"); nombre_c(n, t); }
/* SOMA_1437_NEOGEO_GOLPES: "movimiento NOMBRE: boton=A donde=suelo dibujos=8*4,9*4,8*8 dano=6 ...". Un valor de los suyos (hasta un espacio). 0: no esta */
static int mov_val(const char *v, const char *k, char *o, uint32_t cap)
{
    uint32_t L = dl(k); for (const char *p = sal(v); *p; p = sal(p)) { uint32_t i = 0; while (i < L && p[i] == k[i]) i++; if (i == L && p[i] == '=') { p += L + 1; i = 0; while (*p && *p != ' ' && *p != '\t' && i + 1 < cap) o[i++] = *p++; o[i] = 0; return 1; } while (*p && *p != ' ' && *p != '\t') p++; }
    o[0] = 0; return 0;
}
static const char *const MOV_K[] = { "boton", "antes", "donde", "dibujos", "dano", "empuja", "aturde", "tumba", "para", "veces", "avanza", "sube", "lanza", "sale", "cuesta", "da", "sigue", "suena", 0 };
/* un numero de un golpe, entre dos topes */
static int mov_num(struct dat *d, const struct mov *m, const char *k, int def, int min, int max)
{
    char q[32]; int x; if (!mov_val(m->v, k, q, sizeof q)) return def;
    if (max == 1) { if (dig(q, "si")) return 1; if (dig(q, "no")) return 0; }
    const char *z = q; if (!num(&z, &x) || *z || x < min || x > max) { struct tx t; dzero(&t, sizeof t); tx_pon(&t, m->n); tx_pon(&t, ": "); tx_pon(&t, k); tx_pon(&t, " va de "); tx_num(&t, min); tx_pon(&t, " a "); tx_num(&t, max); tx_pon(&t, ", y pone "); tx_pon(&t, q); mal(d, t.d ? t.d : "", 0, 0); tx_libera(&t); return def; }
    return x;
}
static int mov_de(const char *const *L, const char *q, uint32_t n) { for (int i = 0; L[i]; i++) if (dl(L[i]) == n) { uint32_t k = 0; while (k < n && L[i][k] == q[k]) k++; if (k == n) return i; } return -1; }
/* los golpes de un luchador, a la tabla _go_NOMBRE. Las cajas ya van encogidas */
static void golpes(struct dat *d, struct tx *t, const char *n, struct pers *p, uint32_t nf, int fw, int ew, const struct cosa *pe, int npe, const struct cosa *ef, int nef)
{
    static const char *const DONDE[] = { "suelo", "agachado", "aire", 0 }, *const PARA[] = { "igual", "agachado", "de_pie", "nada", 0 }, *const DIR[] = { "adelante", "atras", "abajo", "arriba", 0 };
    struct tx g; dzero(&g, sizeof g); (void)fw;
    for (int i = 0; i < p->nmo; i++) {
        struct mov *m = &p->mo[i]; char q[200]; d->lin = m->lin; int donde = 0, para = 0, bot = 0, nd = 0, di[4] = { 0, 0, 0, 0 }, np = 0, alc = 0, pega = 0; int64_t av[2] = { 0, 0 };
        for (const char *z = sal(m->v); *z; z = sal(z)) { uint32_t k = 0; while (z[k] && z[k] != '=' && z[k] != ' ' && z[k] != '\t') k++; if (z[k] != '=' || mov_de(MOV_K, z, k) < 0) { uint32_t j = 0; while (j + 1 < sizeof q && z[j] && z[j] != ' ') { q[j] = z[j]; j++; } q[j] = 0; opciones(d, "en un movimiento no conozco ", q, MOV_K); break; } while (*z && *z != ' ' && *z != '\t') z++; }
        if (mov_val(m->v, "donde", q, sizeof q) && (donde = cual(DONDE, q)) < 0) { opciones(d, "donde se hace el golpe: ", q, DONDE); donde = 0; }
        if (mov_val(m->v, "para", q, sizeof q) && (para = cual(PARA, q)) < 0) { opciones(d, "para, c\303\263mo hay que cubrirse: ", q, PARA); para = 0; }
        if (mov_val(m->v, "boton", q, sizeof q)) for (const char *z = q; *z; z++) { int c = *z | 32; if (c >= 'a' && c <= 'd') bot |= 16 << (c - 'a'); else if (*z != '+') { mal(d, "boton es A, B, C o D, o varios a la vez, como A+B: ", q, 0); bot = 16; break; } }
        for (int j = 0; j < i; j++) {                                         /* dos que se hacen igual: solo sale el primero, a no ser que se llegue encadenando */
            static const char *const IG[] = { "boton", "antes", "donde" }; static const char *const ID[] = { "A", "nada", "suelo" }; int ig = 1, sig = 0; char u[64], w[64]; for (int k = 0; k < 3 && ig; k++) { if (!mov_val(m->v, IG[k], u, sizeof u)) dcp(u, ID[k], sizeof u); if (!mov_val(p->mo[j].v, IG[k], w, sizeof w)) dcp(w, ID[k], sizeof w); ig = dig(u, w); }
            for (int k = 0; k < p->nmo && ig && !sig; k++) if (mov_val(p->mo[k].v, "sigue", q, sizeof q)) for (const char *z = q; *z && !sig; ) { uint32_t e = 0, L = 0; while (z[L] && z[L] != ',') L++; while (e < L && m->n[e] == z[e]) e++; sig = e == L && !m->n[L]; z += L; if (*z) z++; }
            if (ig && !sig) { struct tx *a = &d->r->inf; tx_pon(a, "  - "); tx_pon(a, d->arch); tx_pon(a, ": "); tx_pon(a, m->n); tx_pon(a, " no sale nunca: se hace igual que "); tx_pon(a, p->mo[j].n); tx_pon(a, ", que est\303\241 antes. C\303\241mbiale el bot\303\263n, o ponlo en el sigue de otro.\n"); d->r->avisos++; break; } }
        if (!bot) { mal(d, m->n, ": falta su bot\303\263n (boton=A)", 0); bot = 16; }
        if (mov_val(m->v, "antes", q, sizeof q) && !dig(q, "nada")) for (const char *z = q; *z; ) { uint32_t k = 0; while (z[k] && z[k] != ',') k++; int x = mov_de(DIR, z, k); if (x < 0 || nd >= 4) { opciones(d, "antes son hasta cuatro direcciones separadas por comas, y pone ", q, DIR); break; } di[nd++] = 1 << x; z += k; if (*z == ',') z++; }
        tx_pon(t, "_gd_"); tx_pon(t, n); tx_c(t, '_'); tx_num(t, i); tx_pon(t, ": const u8[] = [");
        (void)mov_val(m->v, "dibujos", q, sizeof q);
        for (const char *z = q; *z; ) {
            int a, u = 6; if (!num(&z, &a) || (*z == '*' && (z++, !num(&z, &u))) || (*z && !cifra(*z))) {   /* num ya se come la coma */ mal(d, m->n, ": dibujos es una lista de dibujo*tiempo separada por comas, sin espacios (por ejemplo, 8*4,9*4,8*8): ", q); break; }
            if (a < 0 || (uint32_t)a >= nf || a > 255 || u < 1 || u > 255) { mal(d, m->n, ": ese dibujo no est\303\241 en su imagen, o ese tiempo no vale: ", q); break; } if (np >= 24) { mal(d, m->n, ": un golpe lleva 24 dibujos como mucho", 0); break; }
            if (np) tx_c(t, ',');
            tx_num(t, a); tx_c(t, ','); tx_num(t, u); np++;
            if (p->hcj[a] & 2 && p->cj[a][6]) { int x = p->cj[a][4] + p->cj[a][6] - ew / 2; pega = 1; if (x > alc) alc = x; }
        }
        if (!np) { mal(d, m->n, ": faltan sus dibujos (dibujos=8*4,9*4,8*8)", 0); tx_pon(t, "0,1"); np = 1; }
        tx_pon(t, "]\n");
        for (int k = 0; k < 2; k++) if (mov_val(m->v, k ? "sube" : "avanza", q, sizeof q)) { const char *z = q; int x; if (!fijo(&z, &x) || *z || x < (k ? 0 : -8 * 65536) || x > 12 * 65536) mal(d, m->n, k ? ": sube es un n\303\272mero de 0 a 12: " : ": avanza es un n\303\272mero de -8 a 12: ", q); else av[k] = x; }
        int lz = 0; if (mov_val(m->v, "lanza", q, sizeof q) && !dig(q, "nada")) { if (busca(pe, npe, q) < 0) mal(d, m->n, ": lanza: no hay ning\303\272n personaje que se llame ", q); else lz = 1; } char la[32]; dcp(la, lz ? q : "", sizeof la);
        uint32_t sg = 0; if (mov_val(m->v, "sigue", q, sizeof q) && !dig(q, "nada")) for (const char *z = q; *z; ) { uint32_t k = 0; while (z[k] && z[k] != ',') k++; int j = 0; for (; j < p->nmo; j++) if (dl(p->mo[j].n) == k) { uint32_t e = 0; while (e < k && p->mo[j].n[e] == z[e]) e++; if (e == k) break; } if (j == p->nmo) { mal(d, m->n, ": sigue lleva los nombres de otros golpes suyos, separados por comas: ", q); break; } sg |= 1u << j; z += k; if (*z == ',') z++; }
        const int NV[] = { np, donde, bot, nd, mov_num(d, m, "dano", 5, 0, 120), mov_num(d, m, "empuja", 3, 0, 20), mov_num(d, m, "aturde", 14, 1, 120), mov_num(d, m, "tumba", 0, 0, 1), para, mov_num(d, m, "veces", 1, 0, 9), mov_num(d, m, "sale", 1, 0, 23), mov_num(d, m, "cuesta", 0, 0, 48), mov_num(d, m, "da", 8, 0, 48), (int)sg, alc };
        static const char *const NN[] = { ", np=", ", donde=", ", botones=", ", ndirs=", ", dano=", ", empuja=", ", aturde=", ", tumba=", ", para=", ", veces=", ", sale=", ", cuesta=", ", da=", ", sigue=", ", alcance=" };
        if (!pega && !lz) { struct tx *a = &d->r->inf; tx_pon(a, "  - "); tx_pon(a, d->arch); tx_pon(a, ": "); tx_pon(a, m->n); tx_pon(a, " no pega: ninguno de sus dibujos tiene caja de golpe (la roja, en Animaciones, con Solo este dibujo), ni lanza nada.\n"); d->r->avisos++; }
        if (lz && NV[10] >= np) mal(d, m->n, ": sale dice en qu\303\251 dibujo suyo lanza, contando desde 0, y no tiene tantos", 0);
        tx_pon(&g, "    Golpe(pasos=_gd_"); tx_pon(&g, n); tx_c(&g, '_'); tx_num(&g, i); for (int k = 0; k < 15; k++) { tx_pon(&g, NN[k]); tx_num(&g, NV[k]); } tx_pon(&g, ", dirs=["); for (int k = 0; k < 4; k++) { if (k) tx_c(&g, ','); tx_num(&g, di[k]); }
        tx_pon(&g, "], lanza="); if (lz) { tx_pon(&g, "P_"); nombre_c(la, &g); } else tx_pon(&g, "255");
        tx_pon(&g, ", suena="); if (mov_val(m->v, "suena", q, sizeof q)) { son(d, &g, dig(q, "nada") ? "" : q, ef, nef); } else tx_c(&g, '0');
        tx_pon(&g, ", avanza=de_bits("); tx_num(&g, av[0]); tx_pon(&g, "), sube=de_bits("); tx_num(&g, av[1]); tx_pon(&g, ")),\n");
    }
    d->lin = 0; if (p->nmo) { tx_pon(t, "_go_"); tx_pon(t, n); tx_pon(t, ": const Golpe[] = [\n"); if (g.d) tx_pon(t, g.d); tx_pon(t, "]\n"); } if (g.err) d->memoria = 1;
    tx_libera(&g);
}
static void lee_pers(struct dat *d, const char *t, struct pers *p)
{
    dzero(p, sizeof *p); p->fw = p->fh = 32; p->modo = -1; p->vel = 1 << 16; p->vida = 0; p->dano = 1; p->cad = 20; p->pisa = -1; p->recorrido = 64; p->tam = p->late = 100; p->late_n = 40; d->lin = 0;
    for (const char *l = t; *l; ) {
        char b[2100]; uint32_t k = 0; while (*l && *l != '\n') { if (*l != '\r' && k + 1 < sizeof b) b[k++] = *l; l++; } if (*l) l++; b[k] = 0; d->lin++;
        const char *s = sal(b), *v, *z; char q[96]; int x; if (!*s || *s == '#') continue;
        if (es(s, "imagen", &v)) dcp(p->img, v, sizeof p->img);
        else if (es(s, "cuadro", &v)) { z = v; int w, h; if (!num(&z, &w) || *z != 'x' || (z++, !num(&z, &h)) || w < 16 || h < 16 || w > 256 || h > 256 || (w & 15) || (h & 15)) mal(d, "cuadro es ancho x alto, de 16 en 16 (por ejemplo, 32x32): ", v, 0); else { p->fw = w; p->fh = h; } }
        else if (es(s, "comportamiento", &v)) { z = v; pal(&z, q, sizeof q); p->modo = cual(MODOS, q); if (p->modo < 0) opciones(d, "no conozco el comportamiento ", q, MODOS); if (p->modo == 16 && num(&z, &x)) p->propio = x & 7; }
        else if (caja_de(s, &x, &v)) {                                    /* SOMA_1425_NEOGEO_CAJAS: "cuerpo 3: x y w h", "golpe 3: x y w h" o "golpe 3: no" */
            int g = s[0] == 'g', c[4] = { 0, 0, 0, 0 }, n = 0; z = v; if (g && v[0] == 'n' && v[1] == 'o' && !*sal(v + 2)) n = 4; else while (n < 4 && num(&z, &c[n])) n++;
            if (n < 4 || c[0] < 0 || c[1] < 0 || c[2] < 0 || c[3] < 0 || c[0] > 255 || c[1] > 255 || c[2] > 255 || c[3] > 255) mal(d, g ? "van cuatro n\303\272meros: x, y, ancho y alto (hasta 255), o \302\253no\302\273: " : "van cuatro n\303\272meros: x, y, ancho y alto (hasta 255): ", v, 0);
            else { for (int k = 0; k < 4; k++) p->cj[x][g * 4 + k] = (uint8_t)c[k]; p->hcj[x] |= (uint8_t)(1 << g); } }
        else if (es(s, "cuerpo", &v) || es(s, "golpe", &v)) { int *c = s[0] == 'c' ? p->c : p->g; z = v; int n = 0; while (n < 4 && num(&z, &c[n])) n++; if (n < 4 || c[0] < -128 || c[1] < -128 || c[0] > 127 || c[1] > 127 || c[2] < 0 || c[2] > 127 || c[3] < 0 || c[3] > 127) mal(d, "van cuatro n\303\272meros: x, y, ancho y alto (hasta 127): ", v, 0); else if (s[0] == 'c') p->hayc = 1; else p->hayg = 1; }
        else if (es(s, "velocidad", &v)) { z = v; if (!fijo(&z, &p->vel)) mal(d, "velocidad es un n\303\272mero, con decimales si quieres: ", v, 0); }
        else if (es(s, "salto", &v)) { z = v; if (!fijo(&z, &p->salto)) mal(d, "salto es un n\303\272mero, con decimales si quieres: ", v, 0); }
        else if (es(s, "vida", &v)) { z = v; if (!num(&z, &p->vida) || p->vida < 1 || p->vida > 120) mal(d, "vida va de 1 a 120: ", v, 0); }
        else if (es(s, "dano", &v) || es(s, "da\303\261o", &v)) { z = v; if (!num(&z, &p->dano) || p->dano < 0 || p->dano > 120) mal(d, "da\303\261o va de 0 a 120: ", v, 0); }
        else if (es(s, "cadencia", &v)) { z = v; if (!num(&z, &p->cad) || p->cad < 1 || p->cad > 255) mal(d, "cadencia va de 1 a 255 cuadros: ", v, 0); }
        else if (es(s, "puntos", &v)) { z = v; if (!num(&z, &p->puntos) || p->puntos < 0 || p->puntos > 65535) mal(d, "puntos va de 0 a 65535: ", v, 0); }
        else if (es(s, "dispara", &v)) { z = v; pal(&z, p->bala, sizeof p->bala); if (dig(p->bala, "no")) p->bala[0] = 0; }
        else if (es(s, "suelta", &v)) { z = v; pal(&z, p->suelta, sizeof p->suelta); if (dig(p->suelta, "no")) p->suelta[0] = 0; }
        else if (es(s, "dice", &v)) { z = v; pal(&z, p->dice, sizeof p->dice); if (dig(p->dice, "no")) p->dice[0] = 0; }
        else if (es(s, "ataque", &v)) { z = v; pal(&z, q, sizeof q); p->ataque = cual(ATAQUES, q); if (p->ataque < 0) { opciones(d, "no conozco el ataque ", q, ATAQUES); p->ataque = 0; } }
        else if (es(s, "recorrido", &v)) { z = v; if (!num(&z, &p->recorrido) || p->recorrido < 1 || p->recorrido > 4000) mal(d, "recorrido va de 1 a 4000 puntos: ", v, 0); }
        else if (es(s, "vertical", &v)) p->vertical = si_no(v);
        /* SOMA_1437_NEOGEO_GOLPES */
        else if (es(s, "nombre", &v)) dcp(p->nombre, v, sizeof p->nombre);
        else if (es(s, "atras", &v)) { z = v; p->hay_atras = 1; if (!fijo(&z, &p->atras)) mal(d, "atras es a qu\303\251 velocidad anda hacia atr\303\241s: ", v, 0); }
        else if (s[0] == 'm' && s[1] == 'o' && s[2] == 'v' && s[3] == 'i' && s[4] == 'm' && s[5] == 'i' && s[6] == 'e' && s[7] == 'n' && s[8] == 't' && s[9] == 'o' && s[10] == ' ') {
            z = sal(s + 11); uint32_t j = 0; while (letra(*z) || cifra(*z)) { if (j + 1 < sizeof q) q[j++] = *z; z++; } q[j] = 0; z = sal(z); if (!j || j > 23 || *z != ':') { mal(d, "va movimiento, su nombre (hasta 23 letras, cifras y _) y dos puntos: ", s, 0); continue; } z++; if (p->nmo >= 16) { mal(d, "un luchador lleva 16 golpes como mucho", 0, 0); continue; }
            for (int i = 0; i < p->nmo; i++) if (dig(p->mo[i].n, q)) mal(d, "ya tiene un golpe que se llama ", q, 0);
            if (dl(z) >= sizeof p->mo[0].v) { mal(d, "esa l\303\255nea es demasiado larga", 0, 0); continue; } dcp(p->mo[p->nmo].n, q, sizeof p->mo[0].n); dcp(p->mo[p->nmo].v, z, sizeof p->mo[0].v); p->mo[p->nmo++].lin = d->lin; }
        /* SOMA_1436_NEOGEO_ENCOGE */
        else if (es(s, "tamano", &v) || es(s, "tama\303\261o", &v)) { z = v; if (!num(&z, &p->tam) || p->tam < 5 || p->tam > 100) { mal(d, "tama\303\261o va de 5 a 100, por ciento (la consola encoge, pero no agranda: dib\303\272jalo al tama\303\261o m\303\241s grande): ", v, 0); p->tam = 100; } }
        else if (es(s, "crece", &v)) { z = v; if (dig(v, "no")) p->crece = 0; else if (!num(&z, &p->crece) || p->crece < 0 || p->crece > 250) { mal(d, "crece es en cu\303\241ntos cuadros llega a su tama\303\261o al salir, de 1 a 250: ", v, 0); p->crece = 0; } }
        else if (es(s, "encoge", &v)) p->encoge = si_no(v);
        else if (es(s, "late", &v)) { z = v; if (dig(v, "no")) p->late = 100; else if (!num(&z, &p->late) || p->late < 5 || p->late > 100) { mal(d, "late es hasta d\303\263nde encoge y vuelve, sin parar, de 5 a 100 por ciento: ", v, 0); p->late = 100; } }
        else if (es(s, "late_cada", &v)) { z = v; if (!num(&z, &p->late_n) || p->late_n < 4 || p->late_n > 250) { mal(d, "late_cada es en cu\303\241ntos cuadros, de 4 a 250: ", v, 0); p->late_n = 40; } }
        else if (es(s, "pisa", &v)) p->pisa = si_no(v);
        else if (es(s, "vuela", &v)) { p->vuela = si_no(v); p->hay_vuela = 1; }
        else if (es(s, "suena salta", &v)) dcp(p->son[0], v, 32); else if (es(s, "suena ataca", &v)) dcp(p->son[1], v, 32); else if (es(s, "suena herido", &v)) dcp(p->son[2], v, 32); else if (es(s, "suena muere", &v)) dcp(p->son[3], v, 32);
        else if (s[0] == 'a' && s[1] == 'n' && s[2] == 'i' && s[3] == 'm' && s[4] == ' ') {
            z = s + 5; uint32_t j = 0; z = sal(z); while (letra(*z) && j + 1 < sizeof q) q[j++] = *z++; q[j] = 0; z = sal(z); int a = cual(ANIMS, q); if (a < 0 || *z != ':') { if (a < 0) opciones(d, "no conozco la animaci\303\263n ", q, ANIMS); else mal(d, "detr\303\241s del nombre van dos puntos", 0, 0); continue; } z++;
            p->ad[a] = (uint8_t)p->nc; p->an[a] = 0; p->au[a] = a == 6;
            for (;;) { int c, u = 8; if (!num(&z, &c)) break; if (*z == '*') { z++; if (!num(&z, &u)) u = 0; }
                int so = 0; if (*z == '+') { char sn[32]; uint32_t e = 0; for (z++; letra(*z) || cifra(*z) || *z == '_'; z++) if (e + 1 < sizeof sn) sn[e++] = *z; sn[e] = 0; if (!e) { mal(d, "detr\303\241s del + va el nombre de un efecto (4*6+paso): ", s, 0); break; } while (so < p->ncs && !dig(p->csn[so], sn)) so++; if (so == p->ncs) { if (p->ncs >= 16) { mal(d, "un personaje puede llevar 16 efectos distintos en sus animaciones", 0, 0); break; } dcp(p->csn[p->ncs++], sn, 32); } so++; }
                if (c < 0 || c > 255 || u < 1 || u > 255) { mal(d, "una animaci\303\263n es una lista de dibujo*tiempo, los dos hasta 255 (por ejemplo, 0*8 1*8): ", s, 0); break; } if (p->nc >= 127) { mal(d, "demasiados cuadros de animaci\303\263n: caben 127 entre todas", 0, 0); break; } p->cu[p->nc * 2] = (uint8_t)c; p->cu[p->nc * 2 + 1] = (uint8_t)u; p->cs[p->nc] = (uint8_t)so; p->nc++; p->an[a]++; }
            z = sal(z); if (z[0] == 'u' && z[1] == 'n' && z[2] == 'a') p->au[a] = 1; else if (*z) mal(d, "esto sobra en la animaci\303\263n: ", z, 0);
            if (!p->an[a]) mal(d, "esa animaci\303\263n no tiene ning\303\272n dibujo", 0, 0);
        } else mal(d, "no entiendo esta l\303\255nea: ", s, 0);
    }
    d->lin = 0; if (p->modo < 0) p->modo = 14;
    if (!p->img[0]) mal(d, "falta su imagen (imagen: graficos/...)", 0, 0);
    if (!p->hayc) { p->c[0] = p->fw / 8; p->c[1] = p->fh / 8; p->c[2] = p->fw - p->fw / 4; p->c[3] = p->fh - p->fh / 8; for (int i = 0; i < 4; i++) if (p->c[i] > 127) p->c[i] = 127; }
    if (!p->hayg) { p->g[0] = p->fw - 16 > 127 ? 127 : p->fw - 16; p->g[1] = p->fh / 3; }
    if (!p->an[0]) { p->ad[0] = (uint8_t)p->nc; p->cu[p->nc * 2] = 0; p->cu[p->nc * 2 + 1] = 60; p->nc++; p->an[0] = 1; }
    if (p->pisa < 0) p->pisa = p->modo == 0;
    if (!p->hay_vuela) p->vuela = p->modo == 1 || p->modo == 4 || p->modo == 6 || p->modo == 7 || p->modo == 19;
    if (!p->vida) p->vida = p->modo == 23 ? 96 : 1;
    if (p->modo == 23 && !p->salto) p->salto = 85 * 65536 / 10;          /* SOMA_1437_NEOGEO_GOLPES */
}

#include "neo_tex.inc"
/* SOMA_1443_NEOGEO_MARCADOR: "marcador vidas: 9 1 rojo icono 3": donde (en letras), de que color y como sale cada cosa del marcador. Lo que no se diga, como siempre */
static const char *const MARCAS[] = { "puntos", "vidas", "energia", "llaves", "jefe", "uno", "dos", "segundo", 0 }, *const MCOLOR[] = { "blanco", "rojo", "amarillo", "gris", "verde", "azul", 0 }, *const MFORMA[] = { "dibujos", "barra", "numero", 0 };
static void marcador(struct dat *d, const uint8_t *pt, uint32_t pn)
{
    int M[7][6] = { { 1, 1, 0, 0, 0, 7 }, { 9, 1, 1, 0, 0, 1 }, { 1, 2, 1, 0, 3, 8 }, { 19, 1, 2, 0, 12, 1 }, { 8, 26, 1, 1, 3, 24 }, { 255, 1, 0, 0, 0, 3 }, { 255, 2, 0, 0, 0, 3 } }, otro = 28, lin = 0; char l[300], q[40]; struct tx *t = &d->t; d->arch = "proyecto.txt";
    for (uint32_t i = 0; i < pn; i++) {
        uint32_t k = 0; while (i < pn && pt[i] != '\n') { if (pt[i] != '\r' && k + 1 < sizeof l) l[k++] = (char)pt[i]; i++; } l[k] = 0; lin++;
        const char *p = sal(l); uint32_t e = 0; static const char PF[] = "marcador "; while (e < 9 && p[e] == PF[e]) e++; if (e < 9) continue;
        d->lin = (uint32_t)lin; p = sal(p + 9); e = 0; while (letra(*p) && e + 1 < sizeof q) q[e++] = *p++; q[e] = 0; p = sal(p); if (*p != ':') continue;
        int c = cual(MARCAS, q), x; p++; if (c < 0) { opciones(d, "no conozco eso del marcador: ", q, MARCAS); continue; }
        if (c == 7) { if (!num(&p, &otro) || otro < 0 || otro > 38) { mal(d, "marcador segundo: cu\303\241ntas letras m\303\241s a la derecha va lo del segundo jugador (28)", 0, 0); otro = 28; } continue; }
        const char *z = p; if (pal(&z, q, sizeof q) && dig(q, "no")) { M[c][0] = 255; continue; }
        if (!num(&p, &M[c][0]) || !num(&p, &M[c][1]) || M[c][0] < 0 || M[c][0] > 39 || M[c][1] < 0 || M[c][1] > 27) { mal(d, "en el marcador van primero la columna (0 a 39) y la fila (0 a 27), o no: ", l, 0); M[c][0] = M[c][1] = 1; continue; }
        while (pal(&p, q, sizeof q)) {
            if ((x = cual(MCOLOR, q)) >= 0) M[c][2] = x;
            else if ((x = cual(MFORMA, q)) >= 0) { if (c != 2 && c != 4) mal(d, "solo la energ\303\255a y el jefe pueden ser ", q, 0); M[c][3] = x; }
            else if (dig(q, "icono")) { if (!num(&p, &x) || x < 0 || x > 255) mal(d, "icono es el n\303\272mero de una letra de motor/letras.png, de 0 a 255 (0: ninguno)", 0, 0); else M[c][4] = x; }
            else if (dig(q, "largo")) { int mx = c == 4 ? 38 : c == 2 ? 20 : 8; if (!num(&p, &x) || x < 1 || x > mx) mal(d, "ese largo no vale: ", l, 0); else M[c][5] = x; }
            else { mal(d, "no entiendo esto del marcador: ", q, 0); break; }
        }
        x = M[c][0] + ((c == 2 || c == 4) && M[c][3] == 2 ? 3 : M[c][5]) + (c != 2 && c != 4 && M[c][4] ? 1 : 0); if (x > 40) mal(d, "eso del marcador se sale por la derecha: ", l, 0);
    }
    d->lin = 0; tx_pon(t, "MARCAS: const Marca[] = [\n"); static const char *const K[] = { "    Marca(col=", ", fila=", ", color=", ", forma=", ", icono=", ", largo=" };
    for (int c = 0; c < 7; c++) { for (int k = 0; k < 6; k++) { tx_pon(t, K[k]); tx_num(t, M[c][k]); } tx_pon(t, "),\n"); }
    int sc = M[0][0] == 255 ? 26 : M[0][0] + otro - 3, sf = M[0][0] == 255 ? 1 : M[0][1]; if (sc > 26) sc = 26; if (sc < 0) sc = 0;
    tx_pon(t, "]\nconst MARCA_2 = "); tx_num(t, otro); tx_pon(t, "\nconst MARCA_START = "); tx_num(t, sc); tx_pon(t, "\nconst MARCA_START_F = "); tx_num(t, sf); tx_c(t, '\n');   /* "Pulsa Start", donde van los puntos del segundo */
}
/* ---------------------------------------------------------------- un nivel */
/* SOMA_1427_NEOGEO_ZONAS: "zona X Y ANCHO ALTO [siempre]: accion; accion...". Cada accion sale como una Zona; devuelve cuantas van */
static int zona(struct dat *d, const char *s, struct tx *o, int nz, const struct cosa *pe, int npe, const struct cosa *mu, int nmu, const struct cosa *ec, int nec)
{
    static const char *const QUE[] = { "escena", "musica", "sonido", "aparece", "camara", "nivel", "lleva", "dano", "guarda", "avisa", "mata", 0 };
    static const char *const ZQ[] = { "Z_ESCENA", "Z_MUSICA", "Z_SONIDO", "Z_APARECE", "Z_CAMARA", "Z_NIVEL", "Z_LLEVA", "Z_DANO", "Z_GUARDA", "Z_AVISA", "Z_DANO" };
    const struct cosa *ni = (const struct cosa *)d->ni, *ef = (const struct cosa *)d->ef; const char *z = s; int r[4], modo = 0; char q[96];
    for (int i = 0; i < 4; i++) if (!num(&z, &r[i])) { mal(d, "zona lleva x, y, ancho y alto, en puntos, y despu\303\251s de los dos puntos lo que pasa (por ejemplo, zona 320 96 32 64: escena aviso): ", s, 0); return nz; }
    if (r[0] < -512 || r[0] > 16383 || r[1] < -512 || r[1] > 4095 || r[2] < 1 || r[2] > 16383 || r[3] < 1 || r[3] > 4095) { mal(d, "esa zona no cabe en un nivel: ", s, 0); return nz; }
    z = sal(z); for (int v = 0; v < 2 && *z != ':'; v++) { uint32_t k = 0; while (*z && *z != ':' && *z != ' ' && k + 1 < sizeof q) q[k++] = *z++; q[k] = 0; z = sal(z); if (!v && dig(q, "siempre")) modo = 1; else if (!(!v && dig(q, "una")) && !(v && dig(q, "vez"))) { mal(d, "detr\303\241s del tama\303\261o de la zona va siempre (cada vez que se entra) o nada (una sola vez), y los dos puntos: ", s, 0); return nz; } if (modo) break; }
    if (*z != ':') { mal(d, "a la zona le faltan los dos puntos y lo que pasa: ", s, 0); return nz; }
    z++; int hay = 0;
    while (*sal(z)) {
        z = sal(z); if (*z == ';') { z++; continue; }
        char ac[120]; uint32_t k = 0; while (*z && *z != ';' && k + 1 < sizeof ac) ac[k++] = *z++; ac[k] = 0; const char *p = ac; pal(&p, q, sizeof q); int que = cual(QUE, q), a = 0, px = 0, py = 0, x; char an[64]; an[0] = 0; char w[96]; w[0] = 0;
        if (que < 0) { opciones(d, "en una zona no puede pasar ", q, QUE); return nz; }
        if (que != 6 && que != 8 && que != 10) pal(&p, w, sizeof w);
        switch (que) {
        case 0: if (busca(ec, nec, w) < 0) { mal(d, "zona: no hay ninguna escena que se llame ", w, " (las dice escenas:, en proyecto.txt)"); return nz; } dcp(an, "E_", sizeof an); break;
        case 1: if (dig(w, "no") || dig(w, "nada")) break; if (busca(mu, nmu, w) < 0) { mal(d, "zona: no hay ninguna canci\303\263n que se llame ", w, 0); return nz; } dcp(an, "M_", sizeof an); break;
        case 2: if (busca(ef, d->nef, w) < 0) { mal(d, "zona: no hay ning\303\272n efecto que se llame ", w, " (est\303\241n en sonido/efectos.txt)"); return nz; } dcp(an, "S_", sizeof an); break;
        case 3: if (busca(pe, npe, w) < 0) { mal(d, "zona: no hay ning\303\272n personaje que se llame ", w, 0); return nz; } dcp(an, "P_", sizeof an); if (!num(&p, &px) || !num(&p, &py) || px < -512 || px > 16383 || py < -512 || py > 4095) { mal(d, "zona: aparece lleva el personaje y d\303\263nde sale, x e y en puntos: ", ac, 0); return nz; } break;
        case 4: if (dig(w, "quieta")) a = 1; else if (!dig(w, "libre")) { mal(d, "zona: camara quieta (deja de seguir al jugador) o camara libre: ", ac, 0); return nz; } break;
        case 5: a = busca(ni, d->nni, w); if (a < 0) { mal(d, "zona: no hay ning\303\272n nivel que se llame ", w, 0); return nz; } break;
        case 6: if (!num(&p, &px) || !num(&p, &py) || px < -512 || px > 16383 || py < -512 || py > 4095) { mal(d, "zona: lleva va con el sitio, x e y en puntos: ", ac, 0); return nz; } break;
        case 7: { const char *e = w; if (!num(&e, &a) || a < 1 || a > 99) { mal(d, "zona: dano lleva cu\303\241nta vida quita, de 1 a 99: ", ac, 0); return nz; } break; }
        case 9: { const char *e = w; if (!num(&e, &a) || a < 0 || a > 255) { mal(d, "zona: avisa lleva un n\303\272mero de 0 a 255, el que recibe tu funci\303\263n: ", ac, 0); return nz; } break; }
        case 10: a = 99; break;
        default: break;
        }
        if (*sal(p)) { mal(d, "zona: aqu\303\255 sobra algo (las acciones se separan con punto y coma): ", ac, 0); return nz; }
        if (nz >= 64) { mal(d, "caben 64 cosas que pasan en las zonas de un nivel", 0, 0); return nz; }
        tx_pon(o, nz ? ", Zona(x=" : "Zona(x="); tx_num(o, r[0]); tx_pon(o, ",y="); tx_num(o, r[1]); tx_pon(o, ",w="); tx_num(o, r[2]); tx_pon(o, ",h="); tx_num(o, r[3]); tx_pon(o, ",que="); tx_pon(o, ZQ[que]); tx_pon(o, ",modo="); tx_num(o, modo); tx_pon(o, ",a=");
        if (an[0]) { tx_pon(o, an); nombre_c(w, o); } else tx_num(o, a);
        tx_pon(o, ",px="); tx_num(o, px); tx_pon(o, ",py="); tx_num(o, py); tx_c(o, ')'); nz++; hay = 1; (void)x;
    }
    if (!hay) { struct tx *i = &d->r->inf; tx_pon(i, "  - "); tx_pon(i, d->arch); tx_pon(i, ": hay una zona en la que no pasa nada (zona "); tx_pon(i, s); tx_pon(i, ").\n"); d->r->avisos++; }   /* el editor las deja asi mientras se elige que pasa */
    return nz;
}
static void nivel(struct dat *d, const char *n, const char *t, const struct cosa *pe, int npe, const struct cosa *mu, int nmu, const struct cosa *ec, int nec, struct textos *T, struct tx *def)
{
    struct tx zt; dzero(&zt, sizeof zt); int nz = 0, dmin = 999, dmax = -1, ramp = 0; uint16_t *md = 0;           /* SOMA_1438_NEOGEO_CAPAS: md, las casillas de delante; de que fila a que fila hay algo */
    char esc_[32] = ""; char tcl[40]; dcp(tcl, "N_", sizeof tcl); dcp(tcl + 2, n, sizeof tcl - 2); int ti = tex_nuevo(T, tcl);
    char cas[96], fon[96], sue[96], mus[32]; cas[0] = fon[0] = sue[0] = mus[0] = 0; /* SOMA_1432_NEOGEO_SUELO: sue, sul y sv: el dibujo, la linea y las dos velocidades */ int ci[6] = { 0, 0, 0, 0, 0, 0 }, hay_ci = 0, ond[2] = { 0, 0 }, sul = 160, sv[2] = { 0x9999, 0x16666 }, color[3] = { 6, 10, 18 }, vel = 0x8000, cam = 0, w = 0, h = 0, y = 0, no = 0, hay = 0; uint16_t *m = 0; uint8_t *tip = (uint8_t *)deco_alloc(4096); struct { int x, y, t; } *ob = deco_alloc(MAX_OBJ * 12); struct ndat_casillas c, f, su; dzero(&c, sizeof c); dzero(&f, sizeof f); dzero(&su, sizeof su); uint32_t *px = 0;
    if (!tip || !ob) { d->memoria = 1; goto fin; } dzero(tip, 4096); d->lin = 0;
    for (const char *l = t; *l; ) {
        const char *ini = l; char b[256]; uint32_t k = 0; while (*l && *l != '\n') { if (*l != '\r' && k + 1 < sizeof b) b[k++] = *l; l++; } if (*l) l++; b[k] = 0; d->lin++;
        const char *s = sal(b), *v, *z; char q[96]; int x; if (!*s || *s == '#') continue;
        if (es(s, "titulo", &v)) tex_pon(T, ti, 0, v);
        else if (s[0] == 't' && s[1] == 'i' && s[2] == 't' && s[3] == 'u' && s[4] == 'l' && s[5] == 'o' && s[6] == ' ') { x = linea_idi(T, s + 7, &v); if (x >= 0) tex_pon(T, ti, x, v); else if (x == -1) mal(d, "titulo en otro idioma es, por ejemplo, titulo en: The field: ", s, 0); }
        else if (es(s, "escena", &v)) { dcp(esc_, v, sizeof esc_); if (dig(esc_, "no")) esc_[0] = 0; }
        else if (es(s, "casillas", &v)) dcp(cas, v, sizeof cas); else if (es(s, "fondo", &v)) { dcp(fon, v, sizeof fon); if (dig(fon, "no")) fon[0] = 0; } else if (es(s, "musica", &v)) dcp(mus, v, sizeof mus);
        else if (es(s, "fondo_velocidad", &v)) { z = v; if (!fijo(&z, &vel) || vel < 0 || vel > 4 << 16) mal(d, "fondo_velocidad va de 0 a 4 (0.5: a la mitad que lo de delante): ", v, 0); }
        else if (es(s, "color", &v)) { z = v; for (int i = 0; i < 3; i++) if (!num(&z, &color[i]) || color[i] < 0 || color[i] > 31) { mal(d, "color lleva rojo, verde y azul, de 0 a 31: ", v, 0); break; } }
        /* SOMA_1432_NEOGEO_SUELO */
        else if (es(s, "suelo", &v)) { dcp(sue, v, sizeof sue); if (dig(sue, "no")) sue[0] = 0; }
        else if (es(s, "suelo_linea", &v)) { z = v; if (!num(&z, &sul) || sul < 64 || sul > 216) { mal(d, "suelo_linea es en qu\303\251 l\303\255nea de la pantalla empieza el suelo, de 64 a 216: ", v, 0); sul = 160; } sul &= ~3; }
        else if (es(s, "suelo_velocidad", &v)) { z = v; if (!fijo(&z, &sv[0]) || !fijo(&z, &sv[1]) || sv[0] < 0 || sv[1] < 0 || sv[0] > 4 << 16 || sv[1] > 4 << 16) mal(d, "suelo_velocidad lleva la de arriba y la de abajo, de 0 a 4 (por ejemplo, 0.6 1.4): ", v, 0); }
        /* SOMA_1422_NEOGEO_LINEAS */
        else if (es(s, "cielo", &v)) { if (dig(v, "no")) hay_ci = 0; else { z = v; hay_ci = 1; for (int i = 0; i < 6; i++) if (!num(&z, &ci[i]) || ci[i] < 0 || ci[i] > 31) { mal(d, "cielo lleva dos colores, el de arriba y el de abajo, con rojo, verde y azul de 0 a 31 (por ejemplo, 4 6 16  28 18 12): ", v, 0); break; } } }
        else if (es(s, "ondas", &v)) { z = v; ond[1] = 0; if (dig(v, "no")) ond[0] = 0; else if (!num(&z, &ond[0]) || ond[0] < 0 || ond[0] > 8 || (num(&z, &ond[1]) && (ond[1] < 0 || ond[1] > 220))) { mal(d, "ondas: cu\303\241ntos puntos se mueve el fondo (de 0 a 8) y desde qu\303\251 l\303\255nea de la pantalla (de 0 a 220): ", v, 0); ond[0] = 0; } }
        else if (es(s, "camara", &v)) { z = v; pal(&z, q, sizeof q); cam = 0; if (dig(q, "avanza")) { if (!num(&z, &cam) || cam < 1 || cam > 255) { mal(d, "camara: avanza, y a cu\303\241ntos puntos por segundo (de 1 a 255): ", v, 0); cam = 30; } } else if (!dig(q, "sigue")) mal(d, "camara: sigue, o avanza 30: ", v, 0); }
        else if (es(s, "tipos", &v)) { z = v; while (*sal(z)) { int a, e; if (!num(&z, &a)) { mal(d, "tipos es una lista como 1=solido 2=tablon 5-8=pincho: ", z, 0); break; } e = a; if (*z == '-') { z++; if (!num(&z, &e)) e = a; } if (*z != '=') { mal(d, "aqu\303\255 falta el =: ", z, 0); break; } z++; pal(&z, q, sizeof q); static const char *const T[] = { "aire", "solido", "tablon", "pincho", "sube", "baja", "sube1", "sube2", "baja1", "baja2", 0 }; int k2 = cual(T, q); if (k2 < 0) { opciones(d, "no conozco el tipo de casilla ", q, T); break; } for (; a >= 0 && a <= e && a < 4096; a++) tip[a] = (uint8_t)k2; } }
        else if (es(s, "mapa", &v) || es(s, "delante", &v)) {
            int del = s[0] == 'd', w0 = w, h0 = h; if (del && !m) { mal(d, "delante va detr\303\241s del mapa", 0, 0); goto fin; }
            z = v; if (!num(&z, &w) || *z != 'x' || (z++, !num(&z, &h)) || w < 20 || h < 14 || w > 1024 || h > 256 || w * h > 65536) { mal(d, "mapa es ancho x alto en casillas, de 20x14 en adelante (por ejemplo, 64x14): ", v, 0); w = h = 0; goto fin; }
            if (del && (w != w0 || h != h0)) { mal(d, "delante mide lo mismo que el mapa", 0, 0); goto fin; }
            uint16_t **M = del ? &md : &m; if (*M) deco_free(*M);
            *M = (uint16_t *)deco_alloc((uint32_t)(w * h) * 2); if (!*M) { d->memoria = 1; goto fin; } dzero(*M, (uint32_t)(w * h) * 2); hay = 1;
            for (y = 0; y < h && *l; y++) {                                  /* las filas: numeros, o . si no hay nada */
                d->lin++; int cx = 0; while (*l && *l != '\n') { if (*l == '.') { cx++; l++; } else if (cifra(*l)) { int g = 0; while (cifra(*l)) { if (g < 10000) g = g * 10 + (*l - '0'); l++; } if (g > 4095) mal(d, "las casillas van del 1 al 4095", 0, 0); if (cx < w) (*M)[y * w + cx] = (uint16_t)(g & 4095); cx++; } else if (*l == ' ' || *l == '\r' || *l == '\t') l++; else { mal(d, "el mapa tiene menos filas de las que dice, o algo que no es un n\303\272mero", 0, 0); goto fin; } }
                if (cx != w) { struct tx q2; dzero(&q2, sizeof q2); tx_pon(&q2, "esta fila del mapa tiene "); tx_num(&q2, cx); tx_pon(&q2, " casillas y tendr\303\255an que ser "); tx_num(&q2, w); mal(d, q2.d ? q2.d : "", 0, 0); tx_libera(&q2); goto fin; }
                if (*l) l++;
            }
            if (y < h) mal(d, "al mapa le faltan filas", 0, 0);
        } else if (s[0] == 'o' && s[1] == 'b' && s[2] == 'j' && s[3] == 'e' && s[4] == 't' && s[5] == 'o' && s[6] == ' ') { z = s + 7; int a, e; pal(&z, q, sizeof q); x = busca(pe, npe, q); if (x < 0) { mal(d, "no hay ning\303\272n personaje que se llame ", q, 0); continue; } if (!num(&z, &a) || !num(&z, &e) || a < -512 || a > 16383 || e < -512 || e > 4095) { mal(d, "objeto lleva el personaje y d\303\263nde est\303\241, x e y en puntos: ", s, 0); continue; } if (no >= MAX_OBJ) { mal(d, "demasiados objetos: caben 250 por nivel", 0, 0); goto fin; } ob[no].x = a; ob[no].y = e; ob[no++].t = x; }
        else if (s[0] == 'z' && s[1] == 'o' && s[2] == 'n' && s[3] == 'a' && s[4] == ' ') nz = zona(d, s + 5, &zt, nz, pe, npe, mu, nmu, ec, nec);   /* SOMA_1427_NEOGEO_ZONAS */
        else { (void)ini; mal(d, "no entiendo esta l\303\255nea: ", s, 0); }
    }
    d->lin = 0; if (!hay) { mal(d, "falta el mapa", 0, 0); goto fin; } if (!cas[0]) { mal(d, "falta casillas: el PNG con los dibujos del suelo", 0, 0); goto fin; }
    uint32_t pw, ph; px = imagen(d, cas, &pw, &ph); if (!px) goto fin;
    if (pw & 15 || ph & 15) { mal(d, cas, ": el ancho y el alto tienen que ser m\303\272ltiplos de 16", 0); goto fin; }
    int e = ndat_casillas(px, pw, ph, 0, &c); deco_free(px); px = 0; if (e) { if (e == DECO_E_MEMORIA) d->memoria = 1; else mal(d, cas, ": tiene demasiadas casillas", 0); goto fin; }
    if (c.reducidos) { struct tx *i = &d->r->inf; tx_pon(i, "  - "); tx_pon(i, cas); tx_pon(i, ": "); tx_num(i, c.reducidos); tx_pon(i, " casillas tienen m\303\241s de 15 colores, o entre todas piden m\303\241s de 16 paletas: se han juntado los m\303\241s parecidos.\n"); d->r->avisos++; }
    if (c.n > 4096) { mal(d, cas, ": caben 4095 casillas", 0); goto fin; }
    for (int k = 0; k < (md ? 2 : 1); k++) for (int i = 0; i < w * h; i++) { uint16_t *M = k ? md : m; uint32_t q = M[i]; if (q >= c.n) { d->lin = 0; struct tx t2; dzero(&t2, sizeof t2); tx_pon(&t2, "el mapa usa la casilla "); tx_num(&t2, q); tx_pon(&t2, " y el dibujo tiene "); tx_num(&t2, c.n - 1); mal(d, t2.d ? t2.d : "", 0, 0); tx_libera(&t2); goto fin; } if (!q) continue; M[i] = (uint16_t)(c.mapa[q - 1]); if (k) { if (i / w < dmin) dmin = i / w; dmax = i / w; } else if (tip[q] > 3) ramp = 1; }
    {   /* la casilla q de la hoja es la q de la ROM: el tipo se busca con el mismo numero */
        struct tx *o = &d->t; char a[40]; dcp(a, "salida/datos/n_", sizeof a); if (guarda(d, a, n, c.tejas, c.n * 128)) goto fin;
        tx_pon(o, "_nc_"); tx_pon(o, n); tx_pon(o, " = imagen(\"salida/datos/n_"); tx_pon(o, n); tx_pon(o, ".bin\")\n_nm_"); tx_pon(o, n); tx_pon(o, ": const u16[] = "); lista_w(o, m, (uint32_t)(w * h)); tx_pon(o, "\n_np_"); tx_pon(o, n); tx_pon(o, ": const u16[] = "); lista_w(o, c.pal[0], (uint32_t)c.npal * 16);
        if (dmax >= 0) { tx_pon(o, "\n_nd_"); tx_pon(o, n); tx_pon(o, ": const u16[] = "); lista_w(o, md + dmin * w, (uint32_t)(w * (dmax - dmin + 1))); }
        tx_pon(o, "\n_nt_"); tx_pon(o, n); tx_pon(o, ": const u8[] = ["); for (uint32_t i = 0; i < c.n; i++) { if (i) tx_c(o, ','); tx_num(o, tip[i]); } tx_pon(o, "]\n");
        if (fon[0]) {
            px = imagen(d, fon, &pw, &ph); if (!px) goto fin; e = ndat_casillas(px, pw, ph, 1, &f); deco_free(px); px = 0; if (e) { if (e == DECO_E_MEMORIA) d->memoria = 1; else mal(d, fon, ": tiene demasiadas casillas distintas (caben 4095)", 0); goto fin; }
            if (f.h < 14 && !(sue[0] && (int)f.h * 16 >= sul)) { mal(d, fon, sue[0] ? ": el fondo tiene que llegar por lo menos hasta donde empieza el suelo" : ": un fondo mide por lo menos 224 puntos de alto", 0); goto fin; }
            if (f.w < 21) { mal(d, fon, ": un fondo mide por lo menos 336 puntos de ancho", 0); goto fin; }
            if (f.reducidos) { struct tx *i = &d->r->inf; tx_pon(i, "  - "); tx_pon(i, fon); tx_pon(i, ": se han juntado colores parecidos en "); tx_num(i, f.reducidos); tx_pon(i, " casillas (caben 15 por casilla y 16 paletas).\n"); d->r->avisos++; }
            dcp(a, "salida/datos/f_", sizeof a); if (guarda(d, a, n, f.tejas, f.n * 128)) goto fin;
            tx_pon(o, "_fc_"); tx_pon(o, n); tx_pon(o, " = imagen(\"salida/datos/f_"); tx_pon(o, n); tx_pon(o, ".bin\")\n_fm_"); tx_pon(o, n); tx_pon(o, ": const u16[] = "); lista_w(o, f.mapa, f.w * f.h); tx_pon(o, "\n_fp_"); tx_pon(o, n); tx_pon(o, ": const u16[] = "); lista_w(o, f.pal[0], (uint32_t)f.npal * 16); tx_c(o, '\n');
        }
        if (sue[0]) {                                                     /* SOMA_1432_NEOGEO_SUELO */
            if (h > 14) { mal(d, "un nivel con suelo en perspectiva mide 14 casillas de alto: la c\303\241mara no puede subir ni bajar", 0, 0); goto fin; }
            px = imagen(d, sue, &pw, &ph); if (!px) goto fin;
            if ((pw != 16 && pw != 32 && pw != 64 && pw != 128) || ph & 15 || ph < 16 || ph > 160) { mal(d, sue, ": el dibujo de un suelo mide 16, 32, 64 o 128 puntos de ancho (se repite) y de 16 a 160 de alto, de 16 en 16", 0); goto fin; }
            e = ndat_casillas(px, pw, ph, 1, &su); deco_free(px); px = 0; if (e) { d->memoria |= e == DECO_E_MEMORIA; if (e != DECO_E_MEMORIA) mal(d, sue, ": tiene demasiadas casillas", 0); goto fin; }
            if ((fon[0] ? f.npal : 0) + su.npal > 16) { mal(d, sue, ": entre el fondo y el suelo piden m\303\241s de 16 paletas; usa menos colores en uno de los dos", 0); goto fin; }
            dcp(a, "salida/datos/s_", sizeof a); if (guarda(d, a, n, su.tejas, su.n * 128)) goto fin;
            tx_pon(o, "_sc_"); tx_pon(o, n); tx_pon(o, " = imagen(\"salida/datos/s_"); tx_pon(o, n); tx_pon(o, ".bin\")\n_sm_"); tx_pon(o, n); tx_pon(o, ": const u16[] = "); lista_w(o, su.mapa, su.w * su.h); tx_pon(o, "\n_sp_"); tx_pon(o, n); tx_pon(o, ": const u16[] = "); lista_w(o, su.pal[0], (uint32_t)su.npal * 16); tx_c(o, '\n');
        }
        if (nz && zt.d) { tx_pon(o, "_nz_"); tx_pon(o, n); tx_pon(o, ": const Zona[] = ["); tx_pon(o, zt.d); tx_pon(o, "]\n"); }
        if (no) { tx_pon(o, "_no_"); tx_pon(o, n); tx_pon(o, ": const Objeto[] = ["); for (int i = 0; i < no; i++) { if (i) tx_pon(o, ", "); tx_c(o, '['); tx_num(o, ob[i].x); tx_c(o, ','); tx_num(o, ob[i].y); tx_c(o, ','); tx_num(o, ob[i].t); tx_pon(o, ",0]"); } tx_pon(o, "]\n"); }
        if (hay_ci) { tx_pon(o, "_cl_"); tx_pon(o, n); tx_pon(o, ": const u16[] = ["); for (int i = 0; i < 56; i++) { if (i) tx_c(o, ','); tx_pon(o, "color("); for (int j = 0; j < 3; j++) { if (j) tx_c(o, ','); tx_num(o, (ci[j] * (55 - i) + ci[j + 3] * i + 27) / 55); } tx_c(o, ')'); } tx_pon(o, "]\n"); }
        if (ond[0] && !fon[0]) { d->lin = 0; mal(d, "ondas mueve el fondo, y este nivel no tiene (fondo: graficos/...)", 0, 0); }
        o = def; if (ti >= 0 && !T->v[ti][0]) tex_pon(T, ti, 0, n);
        tx_pon(o, "    Nivel(titulo="); tx_num(o, ti < 0 ? 0 : ti); tx_pon(o, ", escena="); if (esc_[0] && busca(ec, nec, esc_) < 0) mal(d, "no hay ninguna escena que se llame ", esc_, " (las dice escenas:, en proyecto.txt)"); if (esc_[0]) { tx_pon(o, "E_"); nombre_c(esc_, o); } else tx_pon(o, "255"); tx_pon(o, ", mapa=_nm_"); tx_pon(o, n); tx_pon(o, ", ancho="); tx_num(o, w); tx_pon(o, ", alto="); tx_num(o, h); tx_pon(o, ", casillas=_nc_"); tx_pon(o, n); tx_pon(o, ", paletas=_np_"); tx_pon(o, n); tx_pon(o, ", npaletas="); tx_num(o, c.npal);
        tx_pon(o, ", musica="); if (mus[0] && !dig(mus, "no")) { if (busca(mu, nmu, mus) < 0) { mal(d, "no hay ninguna canci\303\263n que se llame ", mus, " (las dice canciones:, en proyecto.txt)"); tx_c(o, '0'); } else { tx_pon(o, "M_"); nombre_c(mus, o); } } else tx_c(o, '0');
        tx_pon(o, ", tipos=_nt_"); tx_pon(o, n);
        if (ramp) tx_pon(o, ", rampas=1");
        if (dmax >= 0) { tx_pon(o, ", delante=_nd_"); tx_pon(o, n); tx_pon(o, ", dfila="); tx_num(o, dmin); tx_pon(o, ", dfilas="); tx_num(o, dmax - dmin + 1); }
        if (fon[0]) { tx_pon(o, ", fondo=_fm_"); tx_pon(o, n); tx_pon(o, ", fancho="); tx_num(o, f.w); tx_pon(o, ", falto="); tx_num(o, f.h); tx_pon(o, ", fcasillas=_fc_"); tx_pon(o, n); tx_pon(o, ", fpaletas=_fp_"); tx_pon(o, n); tx_pon(o, ", fnpaletas="); tx_num(o, f.npal); tx_pon(o, ", fvelocidad="); tx_num(o, vel >> 8); }
        if (hay_ci) { tx_pon(o, ", cielo=_cl_"); tx_pon(o, n); }
        if (sue[0]) { tx_pon(o, ", suelo=_sm_"); tx_pon(o, n); tx_pon(o, ", scasillas=_sc_"); tx_pon(o, n); tx_pon(o, ", spaletas=_sp_"); tx_pon(o, n); tx_pon(o, ", sancho="); tx_num(o, su.w); tx_pon(o, ", salto="); tx_num(o, su.h); tx_pon(o, ", sy="); tx_num(o, sul); tx_pon(o, ", spal="); tx_num(o, fon[0] ? f.npal : 0); tx_pon(o, ", snpal="); tx_num(o, su.npal); static const char *const SV[] = { ", sarriba=", ", sabajo=" }; for (int i = 0; i < 2; i++) { tx_pon(o, SV[i]); tx_num(o, sv[i] >> 16); tx_c(o, '.'); int q2 = (int)(((int64_t)(sv[i] & 0xFFFF) * 1000 + 32768) >> 16); if (q2 > 999) q2 = 999; tx_c(o, (char)('0' + q2 / 100)); tx_c(o, (char)('0' + q2 / 10 % 10)); tx_c(o, (char)('0' + q2 % 10)); } }
        if (ond[0]) { tx_pon(o, ", ondas="); tx_num(o, ond[0]); tx_pon(o, ", ondas_y="); tx_num(o, ond[1]); }
        tx_pon(o, ", camara="); tx_num(o, cam); tx_pon(o, ", color=color("); for (int i = 0; i < 3; i++) { if (i) tx_c(o, ','); tx_num(o, color[i]); } tx_c(o, ')'); if (no) { tx_pon(o, ", objetos=_no_"); tx_pon(o, n); } if (nz && zt.d) { tx_pon(o, ", zonas=_nz_"); tx_pon(o, n); tx_pon(o, ", nzonas="); tx_num(o, nz); } tx_pon(o, ", nobjetos="); tx_num(o, no); tx_pon(o, "),\n");
        struct tx *i = &d->r->inf; (void)i;
    }
fin:
    if (px) deco_free(px);
    if (m) deco_free(m);
    if (md) deco_free(md);
    if (tip) deco_free(tip);
    if (ob) deco_free(ob);
    tx_libera(&zt);
    ndat_suelta(&c); ndat_suelta(&f); ndat_suelta(&su);
}

/* el segundo jugador, si es el mismo personaje: con los colores vivos cambiados y los de la piel y la madera como estan */
static uint16_t segundo(uint16_t c)
{
    int v[3]; for (int i = 0; i < 3; i++) v[i] = (c >> (8 - 4 * i) & 15) << 1 | (c >> (14 - i) & 1);
    int a = v[0] < v[1] ? v[0] : v[1], b = v[0] > v[1] ? v[0] : v[1]; if (v[2] < a) a = v[2]; if (v[2] > b) b = v[2];
    if (c & 0x8000 || b - a < 6 || (v[0] >= v[1] && v[1] >= v[2] && v[0] - v[2] < 24)) return c;
    return nens_color(0xFF000000u | (uint32_t)(v[1] * 255 / 31) << 16 | (uint32_t)(v[2] * 255 / 31) << 8 | (uint32_t)(v[0] * 255 / 31));
}

/* SOMA_1417_NEOGEO_PRUEBAS: las partidas grabadas (pruebas/NOMBRE.txt) que van en el cartucho: las de "demos:" y la que se quiera ver en el estudio */
static void guiones(struct dat *d, const uint8_t *pt, uint32_t pn, const struct cosa *ni, int nni, const char *ver)
{
    struct cosa *c = (struct cosa *)deco_alloc((MAX_COSAS + 1) * (uint32_t)sizeof *c); struct tx *t = &d->t, g; dzero(&g, sizeof g); if (!c) { d->memoria = 1; return; } int n = lista(d, pt, pn, "demos", c), nd = n, k = 255; char r[96];
    if (ver[0]) { k = busca(c, n, ver); if (k < 0) { k = n; dcp(c[n++].n, ver, 32); } }
    tx_c(t, '\n');
    for (int i = 0; i < n; i++) {
        char *q = trae(d, "pruebas/", c[i].n, r, sizeof r); int niv = -1; if (!q) continue;
        tx_pon(t, "_gu_"); tx_pon(t, c[i].n); tx_pon(t, ": const u8[] = ["); int tot = 0;
        for (const char *l = q; *l; ) { char b[64]; const char *v; const char *s = sal(l); d->lin++; if (es(s, "nivel", &v)) { pal(&v, b, sizeof b); niv = busca(ni, nni, b); if (niv < 0) mal(d, "no hay ning\303\272n nivel que se llame ", b, 0); } else if (es(s, "mando", &v)) { int a, m; while (num(&v, &a) && *v == '*' && (v++, num(&v, &m)) && tot < 20000) for (; a > 0; a -= 255) { tx_num(t, a > 255 ? 255 : a); tx_c(t, ','); tx_num(t, m & 255); tx_c(t, ','); tot++; } } while (*l && *l != '\n') l++; if (*l) l++; }
        tx_pon(t, "0,0]\n"); deco_free(q); tx_pon(&g, "    Guion(nivel="); tx_num(&g, niv < 0 ? 0 : niv); tx_pon(&g, ", datos=_gu_"); tx_pon(&g, c[i].n); tx_pon(&g, "),\n");
    }
    tx_pon(t, "const DEMOS = "); tx_num(t, nd); tx_pon(t, "\nconst PRUEBA_GUION = "); tx_num(t, k); tx_pon(t, "\nGUIONES: const Guion[] = [\n"); tx_pon(t, n && g.d ? g.d : "    Guion(nivel=0),\n"); tx_pon(t, "]\n"); if (g.err) d->memoria = 1; tx_libera(&g); deco_free(c); d->arch = "proyecto.txt"; d->lin = 0;
}

/* ---------------------------------------------------------------- todo */
void ndat_libera(struct ndat_res *r) { tx_libera(&r->err); tx_libera(&r->inf); }
int ndat_hace(const struct deco_es *es_, const uint8_t *pt, uint32_t pn, const struct nson_res *so, int prueba, struct ndat_res *r)
{
    dzero(r, sizeof *r); struct dat *d = (struct dat *)deco_alloc(sizeof *d); struct cosa *L = (struct cosa *)deco_alloc(5 * MAX_COSAS * (uint32_t)sizeof *L); struct pers *p = (struct pers *)deco_alloc(sizeof *p); struct textos *T = (struct textos *)deco_alloc(sizeof *T); struct cuadros *C = (struct cuadros *)deco_alloc(sizeof *C); struct tx def, nv, pp, p2, ed, nmb; dzero(&nmb, sizeof nmb); dzero(&p2, sizeof p2); dzero(&ed, sizeof ed); dzero(&def, sizeof def); dzero(&nv, sizeof nv); dzero(&pp, sizeof pp); int x = 0; if (T) dzero(T, sizeof *T); if (C) C->n = 0;
    if (!d || !L || !p || !T || !C) { x = DECO_E_MEMORIA; goto fin; } dzero(d, sizeof *d); d->es = es_; d->r = r; d->arch = "proyecto.txt";
    struct cosa *pe = L, *ni = L + MAX_COSAS, *ec = L + 4 * MAX_COSAS; const struct cosa *ef = (const struct cosa *)(const void *)so->ef, *mu = (const struct cosa *)(const void *)so->mu;   /* las dos, 32 letras */
    int npe = lista(d, pt, pn, "personajes", pe), nni = lista(d, pt, pn, "niveles", ni), nec = lista(d, pt, pn, "escenas", ec), nef = so->nef, nmu = so->nmu, juego = npe || nni;
    d->ni = ni; d->nni = nni; d->ef = ef; d->nef = nef;                    /* SOMA_1427_NEOGEO_ZONAS */   /* sin personajes ni niveles, el juego es solo codigo: no usa juego.ns */
    int tpal = 0;                                                         /* SOMA_1425: las paletas de personaje que van dadas */
    struct tx *t = &d->t; char ruta[96], v[96]; tx_pon(t, "# Lo hace SOMA con lo que hay en personajes/ y en niveles/. No lo cambies: se vuelve a hacer cada vez.\n");
    if (!texto_valor(pt, pn, "nombre", v, sizeof v)) dcp(v, "Mi juego", sizeof v);
    tx_pon(t, "const NOMBRE = "); cadena(t, v, 0); if (!texto_valor(pt, pn, "autor", v, sizeof v)) v[0] = 0;
    tx_pon(t, "\nconst AUTOR = "); cadena(t, v, 0); tx_c(t, '\n');
    if (nef) { tx_pon(t, "enum:\n"); for (int i = 0; i < nef; i++) { tx_pon(t, "    S_"); nombre_c(ef[i].n, t); if (!i) tx_pon(t, " = 0x20"); tx_c(t, '\n'); } }
    if (nmu) { tx_pon(t, "enum:\n"); for (int i = 0; i < nmu; i++) { tx_pon(t, "    M_"); nombre_c(mu[i].n, t); if (!i) tx_pon(t, " = 0x80"); tx_c(t, '\n'); } }
    if (busca(ef, nef, "menu") < 0) tx_pon(t, "const S_MENU = 0\n");
    if (busca(ef, nef, "vida_extra") < 0) tx_pon(t, "const S_VIDA_EXTRA = 0\n");
    { static const char *const SL[] = { "cubre", "fuerte", "golpe", "lanza", "salta", "cae", "campana", "gana", "elige", 0 }; for (int i = 0; SL[i]; i++) if (busca(ef, nef, SL[i]) < 0) { tx_pon(t, "const S_"); nombre_c(SL[i], t); tx_pon(t, " = 0\n"); } una_de(d, pt, pn, "chispa", "CHISPA", "P_", pe, npe, "255"); }   /* SOMA_1437_NEOGEO_GOLPES: los que pide motor/lucha.ns */
    /* SOMA_1415_NEOGEO_PARTIDA */
    idiomas(d, T, pt, pn); lee_textos(d, T); una_de(d, pt, pn, "musica_titulo", "MUSICA_TITULO", "M_", mu, nmu, "0"); una_de(d, pt, pn, "musica_creditos", "MUSICA_CREDITOS", "M_", mu, nmu, "0"); tx_pon(t, "const CANCIONES = "); tx_num(t, nmu); tx_c(t, '\n');
    num_de(d, pt, pn, "jugadores", "JUGADORES", 1, 1, 2); num_de(d, pt, pn, "vidas", "VIDAS", 3, 1, 9); num_de(d, pt, pn, "continuar", "CONTINUA", 0, 0, 99); num_de(d, pt, pn, "vida_extra", "VIDA_EXTRA", 20000, 0, 9999999); num_de(d, pt, pn, "menu", "MENU", 0, 0, 1);
    { v[0] = 0; int ahi = texto_valor(pt, pn, "al_morir", v, sizeof v) && dig(v, "sitio"); if (v[0] && !ahi && !dig(v, "nivel")) mal(d, "al_morir: nivel (se vuelve a empezar) o sitio (sigue donde estaba): ", v, 0); tx_pon(t, "const MUERE_AHI = "); tx_num(t, ahi); tx_c(t, '\n'); }
    una_de(d, pt, pn, "segundo", "SEGUNDO", "P_", pe, npe, "255");
    una_de(d, pt, pn, "escena_inicio", "ESCENA_INICIO", "E_", ec, nec, "255"); una_de(d, pt, pn, "escena_final", "ESCENA_FINAL", "E_", ec, nec, "255");
    tx_pon(t, "const CUADRO_TITULO = "); tx_num(t, texto_valor(pt, pn, "imagen_titulo", v, sizeof v) && v[0] && !dig(v, "no") ? cuadro_de(d, C, v) : 255); tx_c(t, '\n');
    if (juego) creditos(d);
    if (juego) marcador(d, pt, pn);
    d->arch = "proyecto.txt";
    if (nec) { tx_pon(t, "enum:\n"); for (int i = 0; i < nec; i++) { tx_pon(t, "    E_"); nombre_c(ec[i].n, t); tx_c(t, '\n'); } }
    {   /* SOMA_1411_NEOGEO_ESTUDIO: probar un nivel, desde un sitio */
        uint8_t *b = 0; int k = prueba ? es_->lee(es_->ctx, "salida/prueba.txt", &b) : -1, vivo = 0, ni_ = 255, px_ = -1, py_ = 0, sala = 0, esc_ = 255, luc_ = 255, robot = 0; char gui_[40] = "";
        if (k >= 0) { char z[128]; uint32_t j = 0, m = (uint32_t)k < sizeof z - 1 ? (uint32_t)k : (uint32_t)sizeof z - 1; dmov(z, b, m); z[m] = 0; deco_free(b);
            /* SOMA_1414_NEOGEO_MUSICA: "sonido" es la sala de sonido; lo que siga a "cancion" lo lee neo_son.c */
            for (const char *s = z; *s; ) { char q[40]; pal(&s, q, sizeof q); if (dig(q, "vivo")) vivo = 1; else if (dig(q, "sonido")) sala = 1; else if (dig(q, "escena")) { pal(&s, q, sizeof q); esc_ = busca(ec, nec, q); if (esc_ < 0) esc_ = 255; } else if (dig(q, "cancion")) break; else if (dig(q, "robot")) robot = 1; else if (dig(q, "entrena")) { pal(&s, q, sizeof q); luc_ = busca(pe, npe, q); if (luc_ < 0) luc_ = 255; }   /* SOMA_1437 */ else if (dig(q, "guion")) pal(&s, gui_, sizeof gui_); else if (dig(q, "nivel")) { pal(&s, q, sizeof q); ni_ = busca(ni, nni, q); if (ni_ < 0) ni_ = 255; } else if (dig(q, "sitio") && (!num(&s, &px_) || !num(&s, &py_))) px_ = -1; while (*s == '\n' || *s == '\r') s++; if (++j > 20) break; } }
        tx_pon(t, "const VIVO = "); tx_num(t, vivo); tx_pon(t, "\nconst PRUEBA_SONIDO = "); tx_num(t, sala); tx_pon(t, "\nconst PRUEBA_NIVEL = "); tx_num(t, vivo ? ni_ : 255); tx_pon(t, "\nconst PRUEBA_ROBOT = "); tx_num(t, vivo && robot); if (juego) guiones(d, pt, pn, ni, nni, vivo ? gui_ : ""); else tx_c(t, '\n'); tx_pon(t, "const PRUEBA_LUCHA = "); tx_num(t, vivo ? luc_ : 255); tx_c(t, '\n'); tx_pon(t, "const PRUEBA_ESCENA = "); tx_num(t, vivo ? esc_ : 255); tx_pon(t, "\nconst PRUEBA_X = "); tx_num(t, px_ > 16000 ? 16000 : px_); tx_pon(t, "\nconst PRUEBA_Y = "); tx_num(t, py_ < -200 || py_ > 4096 ? 0 : py_); tx_c(t, '\n');
    }
    if (npe) { tx_pon(t, "enum:\n"); for (int i = 0; i < npe; i++) { tx_pon(t, "    P_"); nombre_c(pe[i].n, t); tx_c(t, '\n'); } }
    for (int i = 0; i < npe && !d->memoria; i++) {
        char *q = trae(d, "personajes/", pe[i].n, ruta, sizeof ruta); if (!q) continue; int e0 = r->nerr; lee_pers(d, q, p); deco_free(q); if (r->nerr != e0) continue;
        uint32_t w, h, *px = imagen(d, p->img, &w, &h); if (!px) continue;
        uint32_t fw = (uint32_t)p->fw, fh = (uint32_t)p->fh, nx = w / fw, ny = h / fh, nf = nx * ny, mx = 0; if (!nf || w % fw || h % fh) { mal(d, p->img, " no se puede partir en dibujos del tama\303\261o que dice cuadro", 0); deco_free(px); continue; }
        for (int k = 0; k < p->nc; k++) if (p->cu[k * 2] > mx) mx = p->cu[k * 2];
        if (mx >= nf) { struct tx q2; dzero(&q2, sizeof q2); tx_pon(&q2, "una animaci\303\263n usa el dibujo "); tx_num(&q2, mx); tx_pon(&q2, " y en la imagen hay "); tx_num(&q2, nf); tx_pon(&q2, " (van del 0 al "); tx_num(&q2, nf - 1); tx_c(&q2, ')'); mal(d, q2.d ? q2.d : "", 0, 0); tx_libera(&q2); deco_free(px); continue; }
        /* una paleta para todo el personaje; SOMA_1425_NEOGEO_CAJAS: y si tiene mas de 15 colores, varias: cada casilla de 16x16 lleva la suya */
        struct ndat_casillas cs; dzero(&cs, sizeof cs); int npal = 1;
        struct col *c = (struct col *)deco_alloc(4096 * sizeof *c); uint16_t *cam = (uint16_t *)deco_alloc(8192 * 2 + 32), *pal_ = cam ? cam + 8192 : 0; int nc = 0, ncam = 0; uint32_t cw = fw / 16, ch = fh / 16; uint8_t *b = (uint8_t *)deco_alloc(nf * cw * ch * 128);
        if (!c || !cam || !b) { d->memoria = 1; } else {
            for (uint32_t k = 0; k < w * h; k++) if (!nada(px[k])) { uint16_t z = nens_color(px[k]); int j = 0; while (j < nc && c[j].c != z) j++; if (j == nc) { if (nc >= 4096) continue; c[nc].c = z; c[nc++].n = 0; } c[j].n++; }
            if (nc > 1024) nc = 1024;
            int antes = nc;
            if (nc > 15 && cw * ch * nf <= 60000) {
                int e = ndat_casillas(px, w, h, 0, &cs); if (e == DECO_E_MEMORIA) d->memoria = 1;
                if (!e && cs.npal > 1 && cs.npal <= 8 && tpal + cs.npal <= 176) { npal = cs.npal; struct tx *q2 = &r->inf; tx_pon(q2, "  - "); tx_pon(q2, p->img); tx_pon(q2, " tiene "); tx_num(q2, antes); tx_pon(q2, " colores: usa "); tx_num(q2, npal); tx_pon(q2, " paletas, una por casilla de 16x16."); if (cs.reducidos) { tx_c(q2, ' '); tx_num(q2, cs.reducidos); tx_pon(q2, cs.reducidos == 1 ? " casilla ten\303\255a m\303\241s de 15 y se le han juntado los m\303\241s parecidos." : " casillas ten\303\255an m\303\241s de 15 y se les han juntado los m\303\241s parecidos."); r->avisos++; } tx_c(q2, '\n'); }
            }
            if (npal > 1) {
                for (uint32_t f = 0; f < nf; f++) for (uint32_t k = 0; k < cw * ch; k++) { uint32_t tt = (f / nx * fh / 16 + k % ch) * cs.w + f % nx * fw / 16 + k / ch; dmov(b + (f * cw * ch + k) * 128, cs.tejas + (tt + 1) * 128, 128); }
            } else if (nc > 15) { nc = reduce(c, nc, 15, cam, cam + 4096, &ncam); struct tx *q2 = &r->inf; tx_pon(q2, "  - "); tx_pon(q2, p->img); tx_pon(q2, " tiene "); tx_num(q2, antes); tx_pon(q2, " colores y un personaje usa 15: se han juntado los m\303\241s parecidos.\n"); r->avisos++; }
            pal_[0] = 0x8000; for (int j = 1; j < 16; j++) pal_[j] = j <= nc ? c[j - 1].c : 0;
            if (npal == 1) for (uint32_t f = 0; f < nf; f++) for (uint32_t k = 0; k < cw * ch; k++) { uint8_t ix[256]; uint32_t x0 = f % nx * fw + k / ch * 16, y0 = f / nx * fh + k % ch * 16; for (uint32_t y = 0; y < 16; y++) for (uint32_t z = 0; z < 16; z++) { uint32_t a = px[(y0 + y) * w + x0 + z]; ix[y * 16 + z] = nada(a) ? 0 : (uint8_t)cerca(nens_color(a), pal_, nc + 1); } teja_pon(TEJA_NEOSPR, ix, b + (f * cw * ch + k) * 128); }
            /* SOMA_1436_NEOGEO_ENCOGE: a cuantos 16 avos de ancho y a cuantos 256 avos de alto; las cajas, encogidas ya de aqui */
            int ea = (p->tam * 16 + 50) / 100, ev = (p->tam * 256 + 50) / 100; if (ea < 1) ea = 1;
            if (ch == 16) ev = ((ev - 1) | 15) + 1;
            const int ew = (int)cw * ea, eh = ((int)ch * ev + 15) / 16;
            if (ea < 16 || ev < 256) { caja_encoge(p->c, ea, ev); caja_encoge(p->g, ea, ev); for (int k = 0; k < 256; k++) for (int j = 0; j < 2; j++) if (p->hcj[k] & 1 << j) { int q2[4]; for (int u = 0; u < 4; u++) q2[u] = p->cj[k][j * 4 + u]; caja_encoge(q2, ea, ev); for (int u = 0; u < 4; u++) p->cj[k][j * 4 + u] = (uint8_t)q2[u]; } }
            if (!guarda(d, "salida/datos/p_", pe[i].n, b, nf * cw * ch * 128)) {
                tx_pon(t, "_pi_"); tx_pon(t, pe[i].n); tx_pon(t, " = imagen(\"salida/datos/p_"); tx_pon(t, pe[i].n); tx_pon(t, ".bin\")\n_pc_"); tx_pon(t, pe[i].n); tx_pon(t, ": const u8[] = ["); for (int k = 0; k < p->nc * 2; k++) { if (k) tx_c(t, ','); tx_num(t, p->cu[k]); } tx_pon(t, "]\n");
                if (p->ncs) { if (p->modo == 23) mal(d, "en un luchador, los sonidos van en sus golpes", 0, 0); tx_pon(t, "_ps_"); tx_pon(t, pe[i].n); tx_pon(t, ": const u8[] = ["); for (int k = 0; k < p->nc; k++) { if (k) tx_c(t, ','); if (p->cs[k]) son(d, t, p->csn[p->cs[k] - 1], ef, nef); else tx_c(t, '0'); } tx_pon(t, "]\n"); }
                for (int u = 0; u < npal; u++) { const uint16_t *pl = npal > 1 ? cs.pal[u] : pal_; tx_pon(&pp, "    "); lista_w(&pp, pl, 16); tx_pon(&pp, ",\n"); { uint16_t q2[16]; for (int k = 0; k < 16; k++) q2[k] = segundo(pl[k]); tx_pon(&p2, "    "); lista_w(&p2, q2, 16); tx_pon(&p2, ",\n"); } }
                if (npal > 1) { tx_pon(t, "_pt_"); tx_pon(t, pe[i].n); tx_pon(t, ": const u8[] = ["); for (uint32_t f = 0; f < nf; f++) for (uint32_t k = 0; k < cw * ch; k++) { uint32_t tt = (f / nx * fh / 16 + k % ch) * cs.w + f % nx * fw / 16 + k / ch; if (f || k) tx_c(t, ','); tx_num(t, cs.mapa[tt] >> 12); } tx_pon(t, "]\n"); }
                /* las cajas de cada dibujo: la suya, o la del personaje */
                { uint32_t nd = nf < 256 ? nf : 256; tx_pon(t, "_pj_"); tx_pon(t, pe[i].n); tx_pon(t, ": const Caja[] = ["); for (uint32_t f = 0; f < nd; f++) { int q2[8]; for (int k = 0; k < 4; k++) { q2[k] = p->hcj[f] & 1 ? p->cj[f][k] : p->c[k] < 0 ? 0 : p->c[k]; q2[4 + k] = p->hcj[f] & 2 ? p->cj[f][4 + k] : p->g[2] > 0 && p->modo != 23 ? (p->g[k] < 0 ? 0 : p->g[k]) : 0; } if (q2[0] + q2[2] > (int)fw || q2[1] + q2[3] > (int)fh || q2[4] + q2[6] > (int)fw + 128 || q2[5] + q2[7] > (int)fh + 128) { /* no se corta: una caja puede salirse del dibujo */ } if (f) tx_c(t, ','); tx_pon(t, "Caja("); for (int k = 0; k < 8; k++) { if (k) tx_c(t, ','); tx_num(t, q2[k]); } tx_c(t, ')'); } tx_pon(t, "]\n"); }
                if (p->modo == 23) golpes(d, t, pe[i].n, p, nf, (int)fw, ew, pe, npe, ef, nef);   /* SOMA_1437_NEOGEO_GOLPES */
                else if (p->nmo) mal(d, "los movimientos son de un personaje de comportamiento: luchador", 0, 0);
                { char q2[24]; if (p->nombre[0]) dcp(q2, p->nombre, sizeof q2); else { dcp(q2, pe[i].n, sizeof q2); for (char *z = q2; *z; z++) if (*z >= 'a' && *z <= 'z') *z = (char)(*z - 32); else if (*z == '_') *z = ' '; } tx_pon(&nmb, i ? ", " : ""); cadena(&nmb, q2, 0); }
                struct tx *o = &def; tx_pon(o, "    Personaje(imagen=_pi_"); tx_pon(o, pe[i].n); tx_pon(o, ", cuadros=_pc_"); tx_pon(o, pe[i].n); if (p->ncs) { tx_pon(o, ", sones=_ps_"); tx_pon(o, pe[i].n); } tx_pon(o, ", cols="); tx_num(o, cw); tx_pon(o, ", filas="); tx_num(o, ch); tx_pon(o, ", cf="); tx_num(o, cw * ch); tx_pon(o, ", cajas=_pj_"); tx_pon(o, pe[i].n); tx_pon(o, ", npal="); tx_num(o, npal); if (npal > 1) { tx_pon(o, ", ptiles=_pt_"); tx_pon(o, pe[i].n); } tx_pon(o, ", paleta=PAL_PERSONAJES+"); tx_num(o, tpal); tpal += npal; tx_pon(o, ", modo=C_"); nombre_c(MODOS[p->modo], o);
                static const char *const CJ[] = { ", cx=", ", cy=", ", cw=", ", ch=" }, *const GJ[] = { ", gx=", ", gy=", ", gw=", ", gh=" }; for (int k = 0; k < 4; k++) { tx_pon(o, CJ[k]); tx_num(o, p->c[k]); } for (int k = 0; k < 4; k++) { tx_pon(o, GJ[k]); tx_num(o, p->g[k]); }
                tx_pon(o, ",\n        velocidad=de_bits("); tx_num(o, p->vel); tx_pon(o, "), salto=de_bits("); tx_num(o, p->salto); tx_pon(o, "), vida="); tx_num(o, p->vida); tx_pon(o, ", dano="); tx_num(o, p->dano); tx_pon(o, ", dispara="); if (p->bala[0]) { if (busca(pe, npe, p->bala) < 0) { mal(d, "dispara: no hay ning\303\272n personaje que se llame ", p->bala, 0); tx_pon(o, "255"); } else { tx_pon(o, "P_"); nombre_c(p->bala, o); } } else tx_pon(o, "255");
                tx_pon(o, ", cadencia="); tx_num(o, p->cad); tx_pon(o, ", puntos="); tx_num(o, p->puntos); tx_pon(o, ", pisa="); tx_num(o, p->pisa); tx_pon(o, ", vuela="); tx_num(o, p->vuela); static const char *const SJ[] = { ", s_salta=", ", s_ataca=", ", s_herido=", ", s_muere=" }; for (int k = 0; k < 4; k++) { tx_pon(o, SJ[k]); son(d, o, p->son[k], ef, nef); }
                tx_pon(o, ", propio="); tx_num(o, p->propio); tx_pon(o, ", ataque="); tx_num(o, p->ataque); tx_pon(o, ", recorrido="); tx_num(o, p->recorrido); tx_pon(o, ", vertical="); tx_num(o, p->vertical);
                if (p->modo == 23) { tx_pon(o, ", atras=de_bits("); tx_num(o, p->hay_atras ? p->atras : p->vel * 3 / 4); tx_c(o, ')'); if (p->nmo) { tx_pon(o, ", golpes=_go_"); tx_pon(o, pe[i].n); tx_pon(o, ", ngolpes="); tx_num(o, p->nmo); } }
                {   /* SOMA_1436_NEOGEO_ENCOGE */
                    int lt = p->late < 100, lv = lt ? (256 + p->late_n / 2) / p->late_n : 0, cr = p->crece ? (255 + p->crece - 1) / p->crece : 0, m = p->modo, ce = p->vuela || m == 1 || (m >= 8 && m <= 10) || m == 20 || m == 21;
                    const int Q[] = { ew, eh, (ea - 1) << 8 | (ev - 1), ((int)fw - ew) / 2, (int)fh - eh, p->crece ? 1 : lt ? 2 : 0, cr, p->late * 255 / 100, lv > 64 ? 64 : lv, p->encoge, ce }; static const char *const QN[] = { ", w=", ", h=", ", tam=", ", ex=", ", ey=", ", efecto=", ", crece=", ", late=", ", late_v=", ", encoge=", ", centro=" };
                    for (int k = 0; k < 11; k++) { tx_pon(o, QN[k]); tx_num(o, Q[k]); }
                }
                tx_pon(o, ", suelta="); if (p->suelta[0] && busca(pe, npe, p->suelta) < 0) mal(d, "suelta: no hay ning\303\272n personaje que se llame ", p->suelta, 0); if (p->suelta[0]) { tx_pon(o, "P_"); nombre_c(p->suelta, o); } else tx_pon(o, "255");
                tx_pon(o, ", dice="); if (p->dice[0] && busca(ec, nec, p->dice) < 0) mal(d, "dice: no hay ninguna escena que se llame ", p->dice, " (las dice escenas:, en proyecto.txt)"); if (p->dice[0]) { tx_pon(o, "E_"); nombre_c(p->dice, o); } else tx_pon(o, "255");
                tx_pon(o, ",\n        anims=["); for (int k = 0; k < 8; k++) { if (k) tx_pon(o, ", "); tx_c(o, '['); tx_num(o, p->ad[k]); tx_c(o, ','); tx_num(o, p->an[k]); tx_c(o, ','); tx_num(o, p->au[k]); tx_c(o, ']'); } tx_pon(o, "]),\n");
            }
        }
        ndat_suelta(&cs);
        if (c) deco_free(c);
        if (cam) deco_free(cam);
        if (b) deco_free(b);
        deco_free(px); if (es_->fase) es_->fase(es_->ctx, DECO_F_MONTA, 1);
    }
    for (int i = 0; i < nni && !d->memoria; i++) { char *q = trae(d, "niveles/", ni[i].n, ruta, sizeof ruta); if (!q) continue; nivel(d, ni[i].n, q, pe, npe, mu, nmu, ec, nec, T, &nv); deco_free(q); }
    for (int i = 0; i < nec && !d->memoria; i++) { char *q = trae(d, "escenas/", ec[i].n, ruta, sizeof ruta); if (!q) continue; escena(d, T, C, ec[i].n, q, pe, npe, mu, nmu, &ed); deco_free(q); }
    if (!d->memoria && juego) hace_cuadros(d, C);
    if (!d->memoria && juego) hace_textos(d, T);
    if (juego) { tx_pon(t, "ESCENAS: const Escena[] = [\n"); tx_pon(t, ed.d ? ed.d : "    Escena(n=0),\n"); tx_pon(t, "]\n"); }
    if (npe) { tx_pon(t, "NOMBRE_DE: const ptr[u8][] = ["); tx_pon(t, nmb.d ? nmb.d : "\"\""); tx_pon(t, "]\n"); }
    tx_pon(t, "const PAL_SEGUNDO = 48 + "); tx_num(t, tpal); tx_c(t, '\n');
    if (npe) { tx_pon(t, "PALETA_DE: const u16["); tx_num(t, tpal ? tpal : 1); tx_pon(t, "][16] = [\n"); if (pp.d) tx_pon(t, pp.d); tx_pon(t, "]\nPALETA2_DE: const u16["); tx_num(t, tpal ? tpal : 1); tx_pon(t, "][16] = [\n"); if (p2.d) tx_pon(t, p2.d); tx_pon(t, "]\nPERSONAJES: const Personaje[] = [\n"); if (def.d) tx_pon(t, def.d); tx_pon(t, "]\n"); }
    else if (nni) tx_pon(t, "PALETA_DE: const u16[1][16] = [[0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0]]\nPALETA2_DE: const u16[1][16] = [[0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0]]\nPERSONAJES: const Personaje[] = [Personaje(modo=0)]\n");   /* SOMA_1423_NEOGEO_GENEROS: niveles sin personajes, para el codigo de uno */
    if (nni) { tx_pon(t, "NIVELES: const Nivel[] = [\n"); if (nv.d) tx_pon(t, nv.d); tx_pon(t, "]\n"); }
    if (d->memoria || t->err || def.err || nv.err || pp.err || p2.err || ed.err || T->b.err || r->err.err) x = DECO_E_MEMORIA; else if (r->nerr) x = DECO_E_ENSAMBLA; else if (es_->escribe(es_->ctx, "salida/datos.ns", (const uint8_t *)t->d, t->n)) x = DECO_E_ESCRIBE;
fin:
    tx_libera(&def); tx_libera(&nv); tx_libera(&pp); tx_libera(&p2); tx_libera(&ed); tx_libera(&nmb); if (T) { tx_libera(&T->b); deco_free(T); } if (C) deco_free(C); if (d) { tx_libera(&d->t); deco_free(d); } if (L) deco_free(L); if (p) deco_free(p); return x;
}
