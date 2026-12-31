/* SOMA_1410_NEOGEO_MOTOR: ver neo_son.h */
#include "neo_son.h"
#include "neo_ens.h"

struct inst { char n[32]; uint8_t clase; };                              /* 0 FM, 1 sencillo, 2 voz */
struct son { char pnom[32]; int pde; uint32_t pcalla;  const struct deco_es *es; struct nson_res *r; const char *arch; uint32_t lin; int memoria; struct inst in[NSON_MAX * 3]; int nin, nfm, nssg, nvoz; struct tx fm, ssg, voz, rom, efe, dat, can; struct tx gra; struct { char r[96]; int hz; } g[NSON_MAX]; int ng, ngt; uint8_t mg[NSON_MAX]; };   /* gra: la tabla de las grabaciones; g, las ya convertidas; mg, la de cada cancion, mas uno */
static void mal(struct son *d, const char *a, const char *b, const char *c)
{
    if (d->r->nerr++ >= NENS_ERR_MAX) return;
    struct tx *t = &d->r->err; tx_pon(t, d->arch); if (d->lin) { tx_pon(t, ", l\303\255nea "); tx_num(t, d->lin); } tx_pon(t, ": "); tx_pon(t, a); if (b) tx_pon(t, b); if (c) tx_pon(t, c); tx_c(t, '\n');
}
static int letra(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_'; }
static int cifra(char c) { return c >= '0' && c <= '9'; }
static const char *sal(const char *p) { while (*p == ' ' || *p == '\t') p++; return p; }
static int pal(const char **ps, char *o, uint32_t cap) { const char *p = sal(*ps); uint32_t k = 0; while (*p && *p != ' ' && *p != '\t') { if (k + 1 < cap) o[k++] = *p; p++; } o[k] = 0; *ps = sal(p); return k > 0; }
static int num(const char **ps, int *v) { const char *p = sal(*ps); int s = 1, n = 0, k = 0; if (*p == '-') { s = -1; p++; } while (cifra(*p)) { if (n < 1000000) n = n * 10 + (*p - '0'); p++; k++; } if (!k) return 0; *v = n * s; *ps = p; return 1; }
static int nombre_ok(const char *q) { if (!letra(q[0]) || dl(q) > 30) return 0; for (; *q; q++) if (!letra(*q) && !cifra(*q)) return 0; return 1; }
static int linea(const char **pl, char *b, uint32_t cap) { const char *l = *pl; if (!*l) return 0; uint32_t k = 0; while (*l && *l != '\n') { if (*l != '\r' && k + 1 < cap) b[k++] = *l; l++; } if (*l) l++; b[k] = 0; *pl = l; return 1; }
static char *trae(struct son *d, const char *ruta) { uint8_t *b = 0; int n = d->es->lee(d->es->ctx, ruta, &b); if (n < 0) return 0; char *t = (char *)deco_alloc((uint32_t)n + 1); if (!t) { d->memoria = 1; deco_free(b); return 0; } dmov(t, b, (uint32_t)n); t[n] = 0; deco_free(b); d->arch = ruta; d->lin = 0; return t; }

/* ---------------------------------------------------------------- las voces: ADPCM-A, 4 bits por muestra a 18518 Hz */
static const int16_t PASO[49] = { 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552 };
static const int8_t SIG[8] = { -1, -1, -1, -1, 2, 5, 7, 9 };
static uint32_t le(const uint8_t *p, int n) { uint32_t v = 0; for (int i = 0; i < n; i++) v |= (uint32_t)p[i] << (8 * i); return v; }
int nson_wav(const uint8_t *w, uint32_t n, uint8_t **o, const char **err)
{
    *o = 0; *err = "no es un WAV"; if (n < 44 || w[0] != 'R' || w[1] != 'I' || w[8] != 'W' || w[9] != 'A') return -1;
    uint32_t hz = 0, ca = 0, bi = 0, a = 0, t = 0;
    for (uint32_t i = 12; i + 8 <= n; ) { uint32_t l = le(w + i + 4, 4); if (l > n - i - 8) l = n - i - 8; if (w[i] == 'f' && w[i + 1] == 'm' && l >= 16) { uint32_t f = le(w + i + 8, 2); if (f != 1 && f != 0xFFFE) { *err = "solo entiendo los WAV sin comprimir (PCM)"; return -1; } ca = le(w + i + 10, 2); hz = le(w + i + 12, 4); bi = le(w + i + 22, 2); } else if (w[i] == 'd' && w[i + 1] == 'a') { a = i + 8; t = l; } i += 8 + l + (l & 1); if (l & 0x80000000u) break; }
    if (!a || !hz || hz > 200000 || !ca || ca > 8 || (bi != 8 && bi != 16)) { *err = "el WAV tiene que ser de 8 o 16 bits, sin comprimir"; return -1; }
    uint32_t cuadro = ca * bi / 8, ns = t / cuadro; if (!ns) { *err = "el WAV est\303\241 vac\303\255o"; return -1; }
    uint64_t sal_ = (uint64_t)ns * 18518 / hz; if (sal_ > 2u * 1024 * 1024 * 4) { *err = "ese sonido es demasiado largo (caben unos siete minutos)"; return -1; } if (!sal_) sal_ = 1;
    uint32_t pag = (uint32_t)((sal_ + 511) / 512); uint8_t *b = (uint8_t *)deco_alloc(pag * 256); if (!b) { *err = "no hay memoria"; return -2; }
    int ac = 0, st = 0;
    for (uint32_t i = 0; i < pag * 512; i++) {
        int v = 0; if (i < sal_) { uint64_t p = (uint64_t)i * hz * 256 / 18518; uint32_t k = (uint32_t)(p >> 8), f = (uint32_t)(p & 255); int s[2]; for (int j = 0; j < 2; j++) { uint32_t q = k + (uint32_t)j < ns ? k + (uint32_t)j : ns - 1; int64_t m = 0; for (uint32_t c = 0; c < ca; c++) { const uint8_t *z = w + a + q * cuadro + c * bi / 8; m += bi == 8 ? (z[0] - 128) * 256 : (int16_t)le(z, 2); } s[j] = (int)(m / (int)ca); } v = (s[0] * (int)(256 - f) + s[1] * (int)f) / 256 / 16; }
        int mejor = 0, me = 1 << 30, ma = 0; for (int q = 0; q < 16; q++) { int d = (2 * (q & 7) + 1) * PASO[st] / 8, x = ac + (q & 8 ? -d : d); if (x > 2047 || x < -2048) continue; int e = x > v ? x - v : v - x; if (e < me) { me = e; mejor = q; ma = x; } }   /* sin pasarse de 12 bits: la consola da la vuelta */
        ac = ma; st += SIG[mejor & 7]; if (st < 0) st = 0; if (st > 48) st = 48;
        if (i & 1) b[i / 2] = (uint8_t)(b[i / 2] | mejor); else b[i / 2] = (uint8_t)(mejor << 4);
    }
    *o = b; return (int)pag;
}

/* ---------------------------------------------------------------- SOMA_1441_NEOGEO_GRABA: las grabaciones largas: ADPCM-B, 4 bits por muestra, a la velocidad que se quiera */
struct wavr { const struct deco_es *es; const char *ruta; uint8_t *todo, *buf; uint32_t n, de, hay, ini, ns, hz, ca, bi; };
#define WAVR_T 65536u
static const uint8_t *wavr_en(struct wavr *w, uint32_t off, uint32_t k)     /* k bytes desde off; 0 si no estan */
{
    if (off + k > w->n || off + k < off) return 0;
    if (w->todo) return w->todo + off;
    if (off >= w->de && off + k <= w->de + w->hay) return w->buf + (off - w->de);
    uint32_t tot; int q = w->es->trozo(w->es->ctx, w->ruta, off, w->buf, w->n - off < WAVR_T ? w->n - off : WAVR_T, &tot); if (q < (int)k) return 0; w->de = off; w->hay = (uint32_t)q; return w->buf;
}
static void wavr_cierra(struct wavr *w) { if (w->todo) deco_free(w->todo); if (w->buf) deco_free(w->buf); w->todo = w->buf = 0; }
static int wavr_abre(struct wavr *w, const struct deco_es *es, const char *ruta, const char **err)
{
    dzero(w, sizeof *w); w->es = es; w->ruta = ruta; uint8_t c[4]; uint32_t t = 0; *err = "no lo encuentro";
    if (es->trozo && es->trozo(es->ctx, ruta, 0, c, 4, &t) >= 0) { w->n = t; w->buf = (uint8_t *)deco_alloc(WAVR_T); if (!w->buf) { *err = "no hay memoria"; return -2; } } else { int n = es->lee(es->ctx, ruta, &w->todo); if (n < 0) return -1; w->n = (uint32_t)n; }
    const uint8_t *p = wavr_en(w, 0, 12); if (!p || p[0] != 'R' || p[1] != 'I' || p[8] != 'W' || p[9] != 'A') { *err = "no es un WAV"; return -1; }
    for (uint32_t i = 12; i + 8 <= w->n && !w->ini; ) { p = wavr_en(w, i, 8); if (!p) break; uint32_t l = le(p + 4, 4); int fm = p[0] == 'f' && p[1] == 'm', da = p[0] == 'd' && p[1] == 'a'; if (l > w->n - i - 8) l = w->n - i - 8; if (fm && l >= 16 && (p = wavr_en(w, i + 8, 16)) != 0) { uint32_t f = le(p, 2); if (f != 1 && f != 0xFFFE) { *err = "solo entiendo los WAV sin comprimir (PCM)"; return -1; } w->ca = le(p + 2, 2); w->hz = le(p + 4, 4); w->bi = le(p + 14, 2); } if (da) { w->ini = i + 8; w->ns = l; } if (l > 0xFFFFFFF0u - i - 9) break; i += 8 + l + (l & 1); }
    if (!w->ini || !w->hz || w->hz > 200000 || !w->ca || w->ca > 8 || (w->bi != 8 && w->bi != 16)) { *err = "el WAV tiene que ser de 8 o 16 bits, sin comprimir"; return -1; }
    w->ns /= w->ca * w->bi / 8; if (!w->ns) { *err = "el WAV est\303\241 vac\303\255o"; return -1; } return 0;
}
static int wavr_m(struct wavr *w, uint32_t i)                              /* una muestra, con sus canales juntos */
{
    uint32_t b = w->ca * w->bi / 8; const uint8_t *p = wavr_en(w, w->ini + i * b, b); if (!p) return 0; int v = 0; for (uint32_t c = 0; c < w->ca; c++) v += w->bi == 8 ? ((int)p[c] - 128) * 256 : (int16_t)(p[c * 2] | p[c * 2 + 1] << 8); return v / (int)w->ca;
}
int nson_graba(const struct deco_es *es, const char *ruta, int hz, uint8_t **o, const char **err)
{
    struct wavr w; *o = 0; int x = wavr_abre(&w, es, ruta, err); if (x) { wavr_cierra(&w); return x; }
    uint64_t tot = (uint64_t)w.ns * (uint32_t)hz / w.hz; if (!tot) tot = 1; if (tot > (32u << 20)) { *err = "esa grabaci\303\263n no cabe en un cartucho (16 MB): b\303\241jale la calidad o c\303\263rtala"; wavr_cierra(&w); return -1; }
    uint32_t pag = (uint32_t)((tot + 511) / 512); if (pag > 100) { pag = (uint32_t)((tot + 256) / 512); tot = (uint64_t)pag * 512; }   /* si es larga, se ajusta a paginas justas: al repetirse no se nota el empalme */
    uint8_t *b = (uint8_t *)deco_alloc(pag * 256); if (!b) { *err = "no hay memoria"; wavr_cierra(&w); return -2; } static const int16_t MUL[8] = { 57, 57, 57, 57, 77, 102, 128, 153 };
    int ac = 0, st = 127; uint32_t paso = (uint32_t)(((uint64_t)w.ns << 12) / tot); if (!paso) paso = 1;                    /* de cada muestra que sale, cuantas entran (20.12) */
    for (uint32_t i = 0; i < pag * 512; i++) {
        int v = 0; if (i < tot) {
            uint64_t p = (uint64_t)i * w.ns * 4096 / tot; uint32_t k = (uint32_t)(p >> 12), f = (uint32_t)(p & 4095);
            if (paso <= 4096) { int s0 = wavr_m(&w, k < w.ns ? k : w.ns - 1), s1 = wavr_m(&w, k + 1 < w.ns ? k + 1 : w.ns - 1); v = s0 + (s1 - s0) * (int)f / 4096; }
            else { int64_t m = 0; uint32_t q = paso, z = 4096 - f; while (q) { if (z > q) z = q; m += (int64_t)wavr_m(&w, k < w.ns ? k : w.ns - 1) * z; q -= z; z = 4096; k++; } v = (int)(m / (int64_t)paso); }   /* al bajar, la media de las que caen dentro: si no, los agudos chirrian */
        }
        int d = v - ac, a = d < 0 ? -d : d, q = (a * 8 / st - 1 + 1) / 2; if (q > 7) q = 7; if (q > 0 && (2 * q + 1) * st / 8 - a > a - (2 * q - 1) * st / 8) q--;
        int e = (2 * q + 1) * st / 8; if (d < 0) { ac -= e; q |= 8; } else ac += e;
        if (ac > 32767) ac = 32767;
        if (ac < -32768) ac = -32768;
        st = st * MUL[q & 7] / 64; if (st < 127) st = 127; if (st > 24576) st = 24576;
        if (i & 1) b[i / 2] = (uint8_t)(b[i / 2] | q); else b[i / 2] = (uint8_t)(q << 4);
    }
    wavr_cierra(&w); *o = b; return (int)pag;
}
static uint32_t mezcla(uint32_t h, const uint8_t *p, uint32_t n) { for (uint32_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u; return h; }
/* el nombre, la calidad y unos cuantos trozos del WAV: si no cambia, vale lo convertido la vez anterior (son megas, y se monta a cada cambio) */
static uint32_t huella(struct son *d, const char *ruta, int hz)
{
    uint8_t *b = 0; uint32_t h = 2166136261u + (uint32_t)hz * 31u + 1441u, t = 0; if (!d->es->trozo || !(b = (uint8_t *)deco_alloc(1024))) return 0;
    if (d->es->trozo(d->es->ctx, ruta, 0, b, 1024, &t) < 0) { deco_free(b); return 0; }
    for (uint32_t i = 0; i < 32; i++) { uint32_t o = (uint32_t)((uint64_t)t * i / 32), tt; int k = d->es->trozo(d->es->ctx, ruta, o, b, 1024, &tt); if (k > 0) h = mezcla(h, b, (uint32_t)k); } deco_free(b); return (h ^ t) | 1u;
}
/* la pone en la tabla. Su numero, o -1 */
static int grabacion(struct son *d, const char *ruta, int hz, int vol, int lados, int repite)
{
    int i = 0; while (i < d->ng && !(d->g[i].hz == hz && dig(d->g[i].r, ruta))) i++;
    char bin[96], txt[96]; struct tx t; dzero(&t, sizeof t); tx_pon(&t, "salida/datos/g_"); { const char *z = ruta; for (const char *p = ruta; *p; p++) if (*p == '/') z = p + 1; int k = 0; for (; *z && *z != '.' && k < 40; z++, k++) tx_c(&t, letra(*z) || cifra(*z) ? *z : '_'); } tx_c(&t, '_'); tx_num(&t, hz); dcp(txt, t.d ? t.d : "", sizeof txt - 5); dcp(bin, txt, sizeof bin); { uint32_t k = dl(bin); dcp(bin + k, ".bin", (uint32_t)sizeof bin - k); dcp(txt + k, ".txt", (uint32_t)sizeof txt - k); } tx_libera(&t);
    if (i == d->ng) {
        if (d->ng >= NSON_MAX || d->ngt >= 250) { mal(d, "demasiadas grabaciones", 0, 0); return -1; }
        uint32_t h = huella(d, ruta, hz); int pag = -1; uint8_t *b = 0; if (h) { int n = d->es->lee(d->es->ctx, txt, &b); if (n >= 12 && le(b, 4) == h && le(b + 8, 4) == 1441u) { uint32_t tt = 0; uint8_t c[4]; pag = (int)le(b + 4, 4); if (d->es->trozo(d->es->ctx, bin, 0, c, 4, &tt) < 0 || tt != (uint32_t)pag * 256) pag = -1; } if (n >= 0) deco_free(b); }
        if (pag < 0) {
            const char *e = ""; uint8_t *a = 0; pag = nson_graba(d->es, ruta, hz, &a, &e); if (pag == -2) d->memoria = 1; if (pag < 0) { mal(d, ruta, ": ", e); return -1; }
            int x = d->es->escribe(d->es->ctx, bin, a, (uint32_t)pag * 256); deco_free(a); uint8_t c[12]; uint32_t V[3] = { h, (uint32_t)pag, 1441u }; for (int k = 0; k < 12; k++) c[k] = (uint8_t)(V[k / 4] >> (8 * (k & 3))); if (x || d->es->escribe(d->es->ctx, txt, c, 12)) { mal(d, "no se pudo escribir ", bin, 0); return -1; } }
        dcp(d->g[i].r, ruta, sizeof d->g[i].r); d->g[i].hz = hz; d->ng++; struct tx *x = &d->rom; tx_pon(x, "z_gra_"); tx_num(x, i); tx_pon(x, ": incbin \""); tx_pon(x, bin); tx_pon(x, "\"\nz_grf_"); tx_num(x, i); tx_pon(x, " = z_gra_"); tx_num(x, i); tx_c(x, '+'); tx_num(x, pag - 1); tx_c(x, '\n');
    }
    struct tx *x = &d->gra; tx_pon(x, "        dw      z_gra_"); tx_num(x, i); tx_pon(x, ",z_grf_"); tx_num(x, i); tx_c(x, ','); tx_num(x, (int)(((int64_t)hz * 65536 + 27777) / 55555)); tx_pon(x, "\n        db      "); tx_num(x, vol * 17); tx_c(x, ','); tx_num(x, lados << 6 | (repite ? 16 : 0)); tx_c(x, '\n'); return d->ngt++;
}
static int hz_ok(struct son *d, int v) { if (v < 4000 || v > 44100) { mal(d, "hz va de 4000 a 44100 (22050 suena bien y ocupa la mitad)", 0, 0); return 22050; } return v; }

/* ---------------------------------------------------------------- los instrumentos */
static struct inst *busca(struct son *d, const char *n, int clase, int *ix) { int k = 0; for (int i = 0; i < d->nin; i++) if (d->in[i].clase == clase) { if (dig(d->in[i].n, n)) { *ix = k; return &d->in[i]; } k++; } return 0; }
static void listado(struct son *d, const char *a, const char *q, int clase) { struct tx t; dzero(&t, sizeof t); tx_pon(&t, q); tx_pon(&t, " (hay: "); int k = 0; for (int i = 0; i < d->nin && t.n < 300; i++) if (d->in[i].clase == clase) { if (k++) tx_pon(&t, ", "); tx_pon(&t, d->in[i].n); } tx_c(&t, ')'); mal(d, a, t.d ? t.d : q, 0); tx_libera(&t); }
static void db(struct tx *t, const int *v, int n) { tx_pon(t, "        db      "); for (int i = 0; i < n; i++) { if (i) tx_c(t, ','); tx_num(t, v[i]); } tx_c(t, '\n'); }
static void instrumentos(struct son *d, const char *t)
{
    char b[400], q[96], nom[40]; const char *z; int fm = 0, op[4][9], cab[2] = { 0, 0 };
    while (linea(&t, b, sizeof b)) {
        d->lin++; const char *s = sal(b); if (!*s || *s == '#') continue;
        if (fm) {                                                        /* las cuatro lineas de un instrumento FM */
            z = s; int *v = op[4 - fm], k = 0; static const int MAXI[9] = { 15, 7, 127, 31, 31, 31, 15, 15, 3 }; while (k < 9 && num(&z, &v[k])) { if (v[k] < 0 || v[k] > MAXI[k]) { mal(d, "ese n\303\272mero se sale: mul 0-15, dt 0-7, tl 0-127, ar dr sr 0-31, sl rr 0-15, ks 0-3: ", s, 0); v[k] = 0; } k++; }
            if (k < 9) { mal(d, "un operador lleva nueve n\303\272meros: mul dt tl ar dr sr sl rr ks: ", s, 0); for (; k < 9; k++) v[k] = 0; }
            if (!--fm) { static const uint8_t O[4] = { 0, 2, 1, 3 }, OYE[8] = { 8, 8, 8, 8, 0xC, 0xE, 0xE, 0xF }; int o[32], n = 0; for (int r = 0; r < 7; r++) for (int i = 0; i < 4; i++) { const int *p = op[O[i]]; o[n++] = r == 0 ? p[1] << 4 | p[0] : r == 1 ? p[2] : r == 2 ? p[8] << 6 | p[3] : r == 3 ? p[4] : r == 4 ? p[5] : r == 5 ? p[6] << 4 | p[7] : 0; } o[28] = cab[1] << 3 | cab[0]; o[29] = OYE[cab[0]]; if (cab[0] == 4) o[29] = 0xC; o[30] = o[31] = 0; db(&d->fm, o, 16); db(&d->fm, o + 16, 16); }
            continue;
        }
        z = s; pal(&z, q, sizeof q); int cl = dig(q, "fm") ? 0 : dig(q, "ssg") ? 1 : dig(q, "voz") ? 2 : -1; if (cl < 0) { mal(d, "aqu\303\255 va fm, ssg o voz: ", s, 0); continue; }
        uint32_t k = 0; while (*z && *z != ':' && *z != ' ' && k + 1 < sizeof nom) nom[k++] = *z++; nom[k] = 0; z = sal(z); if (*z == ':') z = sal(z + 1);
        int ya; if (!nombre_ok(nom)) { mal(d, "ese nombre no vale (letras sin tilde, cifras y _): ", nom, 0); continue; } if (busca(d, nom, cl, &ya)) { mal(d, "ya hay otro que se llama ", nom, 0); continue; }
        if (d->nin >= NSON_MAX * 3 || (cl == 0 && d->nfm >= NSON_MAX)) { mal(d, "demasiados instrumentos", 0, 0); return; }
        dcp(d->in[d->nin].n, nom, 32); d->in[d->nin++].clase = (uint8_t)cl;
        if (!cl) { d->nfm++; cab[0] = cab[1] = 0; while (pal(&z, q, sizeof q)) { int v; if (!num(&z, &v)) break; if (dig(q, "alg") && v >= 0 && v < 8) cab[0] = v; else if (dig(q, "fb") && v >= 0 && v < 8) cab[1] = v; else mal(d, "alg y fb van de 0 a 7: ", s, 0); } dzero(op, sizeof op); fm = 4; tx_pon(&d->fm, "; "); tx_pon(&d->fm, nom); tx_c(&d->fm, '\n'); }
        else if (cl == 1) {                                              /* ssg pulso: 15 13 11 * | ruido 12 | mezcla 12 */
            int o[128], n = 2, v, rep = -1; o[0] = 0; o[1] = 0; d->nssg++; const char *z2 = z; if (letra(*z)) { pal(&z2, q, sizeof q); if (dig(q, "ruido") || dig(q, "mezcla")) { o[0] = q[0] == 'r' ? 1 : 2; if (!num(&z2, &v) || v < 0 || v > 31) mal(d, "ruido y mezcla llevan de 0 (agudo) a 31 (grave): ", s, 0); else o[1] = v; z = sal(z2); if (*z == ':') z = sal(z + 1); } else { mal(d, "no conozco ", q, " (ruido o mezcla)"); continue; } }
            while (*z && n < 120) { if (*z == '*') { o[n++] = 17; z = sal(z + 1); rep = -2; break; } if (*z == '(') { rep = n; z = sal(z + 1); continue; } if (*z == ')') { if (rep < 2 || n == rep) { mal(d, "los par\303\251ntesis rodean lo que se repite: ", s, 0); break; } o[n] = 16; o[n + 1] = n + 1 - rep; n += 2; z = sal(z + 1); rep = -2; break; } if (!num(&z, &v) || v < 0 || v > 15) { mal(d, "los vol\303\272menes van de 0 a 15: ", s, 0); break; } o[n++] = v; z = sal(z); }
            if (rep != -2) { o[n++] = 0; o[n++] = 17; }                    /* si no dice nada, se apaga */
            if (*z) mal(d, "esto sobra: ", z, 0);
            tx_pon(&d->ssg, "z_ssg_"); tx_pon(&d->ssg, nom); tx_pon(&d->ssg, ":\n"); db(&d->ssg, o, n);
        } else {
            d->nvoz++; uint8_t *w = 0, *a = 0; const char *e = 0; int n = d->es->lee(d->es->ctx, z, &w), p = 0; if (n < 0) mal(d, "no encuentro ", z, 0); else { p = nson_wav(w, (uint32_t)n, &a, &e); deco_free(w); if (p == -2) d->memoria = 1; else if (p < 0) mal(d, z, ": ", e); }
            if (a) { char r[96]; dcp(r, "salida/datos/v_", sizeof r); k = dl(r); dcp(r + k, nom, (uint32_t)sizeof r - k); k = dl(r); dcp(r + k, ".bin", (uint32_t)sizeof r - k); if (d->es->escribe(d->es->ctx, r, a, (uint32_t)p * 256)) mal(d, "no se pudo escribir ", r, 0); deco_free(a); struct tx *x = &d->rom; tx_pon(x, "z_voz_"); tx_pon(x, nom); tx_pon(x, ": incbin \""); tx_pon(x, r); tx_pon(x, "\"\n"); x = &d->voz; tx_pon(x, "        dw      z_voz_"); tx_pon(x, nom); tx_pon(x, ",z_voz_"); tx_pon(x, nom); tx_c(x, '+'); tx_num(x, p - 1); tx_c(x, '\n'); }
        }
    }
    if (fm) mal(d, "a este instrumento FM le faltan operadores: son cuatro l\303\255neas", 0, 0);
}

/* ---------------------------------------------------------------- las notas */
static int nota(const char **ps)                                          /* c4, c#4, d-4, re4... 0-95, o -1. do central: c4 = 48 */
{
    const char *p = *ps; static const int8_t S[7] = { 9, 11, 0, 2, 4, 5, 7 }; int c = *p | 32; if (c < 'a' || c > 'g') return -1; int n = S[c - 'a']; p++;
    if (*p == '#' || *p == '+') { n++; p++; } else if (*p == '-') p++;
    if (!cifra(*p) || *p > '7') return -1;
    n += (*p++ - '0') * 12; if (n > 95) return -1; *ps = p; return n;
}
struct flujo { uint8_t *d; uint32_t n, cap; int dura, vol, inst, lados; };
static void mete(struct son *d, struct flujo *f, int v) { if (f->n >= f->cap) { uint32_t c = f->cap ? f->cap * 2 : 256; uint8_t *q = (uint8_t *)deco_alloc(c); if (!q) { d->memoria = 1; return; } if (f->d) { dmov(q, f->d, f->n); deco_free(f->d); } f->d = q; f->cap = c; } f->d[f->n++] = (uint8_t)v; }
static void dura(struct son *d, struct flujo *f, int que, int n)           /* que, y que dure n pasos (los de mas de 255, seguidos) */
{
    while (n > 0) { int k = n > 255 ? 255 : n; if (f->dura != k) { mete(d, f, 97); mete(d, f, k); f->dura = k; } mete(d, f, que); que = 104; n -= k; }
}
static void saca(struct tx *t, const struct flujo *f, const char *eti, uint32_t vuelve)   /* los bytes; el salto del final, a eti + vuelve */
{
    for (uint32_t i = 0; i < f->n; i++) { if (!(i & 15)) tx_pon(t, i ? "\n        db      " : "        db      "); else tx_c(t, ','); tx_num(t, f->d[i]); }
    tx_c(t, '\n'); if (vuelve != 0xFFFFFFFF) { tx_pon(t, "        db      101\n        dw      $8000+(("); tx_pon(t, eti); tx_c(t, '+'); tx_num(t, vuelve); tx_pon(t, ")&$3FFF)\n"); }
}
static void efectos(struct son *d, const char *t)
{
    char b[400], q[96], nom[40];
    while (linea(&t, b, sizeof b)) {
        d->lin++; const char *s = sal(b), *z = s; if (!*s || *s == '#') continue;
        uint32_t k = 0; while (*z && *z != ':' && *z != ' ' && k + 1 < sizeof nom) nom[k++] = *z++; nom[k] = 0; z = sal(z); if (*z != ':' || !nombre_ok(nom)) { mal(d, "un efecto es nombre: ssg pulso c4*2 e4*4 (o fm, o voz): ", s, 0); continue; } z = sal(z + 1);
        for (int i = 0; i < d->r->nef; i++) if (dig(d->r->ef[i].n, nom)) mal(d, "ya hay otro efecto que se llama ", nom, 0);
        if (d->r->nef >= NSON_MAX) { mal(d, "caben 96 efectos", 0, 0); return; }
        { const char *zz = z; pal(&zz, q, sizeof q); if (dig(q, "grabacion")) {       /* SOMA_1441_NEOGEO_GRABA: nombre: grabacion sonido/x.wav hz 16000 vol 15 */
            char ru[96]; int hz = 22050, vol = 15, v, g; z = zz; pal(&z, ru, sizeof ru); while (pal(&z, q, sizeof q)) { if (dig(q, "hz")) { if (num(&z, &v)) hz = hz_ok(d, v); } else if (dig(q, "vol")) { if (!num(&z, &v) || v < 0 || v > 15) mal(d, "vol va de 0 a 15", 0, 0); else vol = v; } else { mal(d, "no entiendo esto: ", q, 0); break; } }
            dcp(d->r->ef[d->r->nef++].n, nom, 32); g = grabacion(d, ru, hz, vol, 3, 0); struct tx *x = &d->efe; tx_pon(x, "        db      0,13\n        dw      "); tx_num(x, g < 0 ? 0 : g); tx_c(x, '\n'); continue; } }
        pal(&z, q, sizeof q); int cl = dig(q, "fm") ? 0 : dig(q, "ssg") ? 1 : dig(q, "voz") ? 2 : -1, ix = 0; if (cl < 0) { mal(d, "aqu\303\255 va fm, ssg, voz o grabacion: ", q, 0); continue; }
        pal(&z, q, sizeof q); if (!busca(d, q, cl, &ix)) { listado(d, cl == 2 ? "no hay ninguna voz que se llame " : "no hay ning\303\272n instrumento de esa clase que se llame ", q, cl); continue; }
        dcp(d->r->ef[d->r->nef++].n, nom, 32); int canal = cl == 0 ? 3 : cl == 1 ? 6 : 12, algo = 0; struct flujo f; dzero(&f, sizeof f); if (cl < 2) { mete(d, &f, 98); mete(d, &f, ix); }
        while (*z) {
            int v, n; if (letra(*z) && (n = nota(&z)) >= 0) { v = 8; if (*z == '*') { z++; if (!num(&z, &v) || v < 1 || v > 2000) { mal(d, "detr\303\241s del * va cu\303\241nto dura: ", z, 0); break; } } dura(d, &f, n, v); algo = 1; z = sal(z); continue; }
            const char *z0 = z; pal(&z, q, sizeof q);
            if (dig(q, "vol")) { if (!num(&z, &v) || v < 0 || v > 15) mal(d, "vol va de 0 a 15", 0, 0); else { mete(d, &f, 99); mete(d, &f, v); } }
            else if (dig(q, "canal")) { static const int8_t DE[3] = { 0, 4, 7 }, N_[3] = { 4, 3, 6 }; if (!num(&z, &v) || v < 1 || v > N_[cl]) mal(d, "ese canal no existe: fm 1-4, ssg 1-3, voz 1-6", 0, 0); else canal = DE[cl] + v - 1; }
            else if (dig(q, "desliza")) { if (!num(&z, &v) || v < -127 || v > 127) mal(d, "desliza va de -127 a 127", 0, 0); else { mete(d, &f, 103); mete(d, &f, v); } }
            else if (q[0] == 'r' && q[1] == '*') { z = z0 + 2; if (!num(&z, &v) || v < 1) mal(d, "r*8 es un silencio de 8", 0, 0); else dura(d, &f, 96, v); }
            else { mal(d, "no entiendo esto: ", z0, 0); break; }
            z = sal(z);
        }
        if (!algo) { if (cl == 2) dura(d, &f, ix, 120); else mal(d, "ese efecto no tiene ninguna nota", 0, 0); }
        mete(d, &f, 102); struct tx *x = &d->efe; tx_pon(x, "        db      0,"); tx_num(x, canal); tx_pon(x, "\n        dw      z_ef_"); tx_pon(x, nom); tx_c(x, '\n'); tx_pon(&d->dat, "z_ef_"); tx_pon(&d->dat, nom); tx_pon(&d->dat, ":\n"); saca(&d->dat, &f, 0, 0xFFFFFFFF); if (f.d) deco_free(f.d);
    }
}

/* ---------------------------------------------------------------- una cancion: canales, patrones y su orden */
#define FILAS_MAX 256
struct celda { uint8_t que, vol, inst; };                                 /* que: 0 nada, 1-96 la nota mas uno, 97 callar; vol: mas uno; inst: mas uno */
struct patron { char n[8]; int filas; struct celda *c; };
static int cancion(struct son *d, const char *t, const char *nom, uint32_t *usado, int cual)
{
    char gr[96]; int ghz = 22050, gvol = 15; gr[0] = 0;                    /* SOMA_1441_NEOGEO_GRABA: la grabacion que lleva; puede ser lo unico */
    int tempo = 600, nc = 0, np = 0, no = 0, vuelve = 0, sin_vuelta = 0; struct { uint8_t fis, clase, inst, vol, lados; } C[13]; uint8_t orden[256]; char ord[1024]; ord[0] = 0; dzero(C, sizeof C); int usa[3] = { 0, 0, 0 }, e0 = d->r->nerr;
    struct patron *P = (struct patron *)deco_alloc(64 * (uint32_t)sizeof *P), *p = 0; struct flujo *F = (struct flujo *)deco_alloc(13 * (uint32_t)sizeof *F); if (!P || !F) { d->memoria = 1; if (P) deco_free(P); if (F) deco_free(F); return -1; } dzero(P, 64 * (uint32_t)sizeof *P); dzero(F, 13 * (uint32_t)sizeof *F);
    char b[600], q[64]; int fila = 0;
    while (linea(&t, b, sizeof b) && !d->memoria) {
        d->lin++; const char *s = sal(b), *z = s, *v; int x; if (!*s || *s == '#') continue;
        #define CL(k) (z = s, pal(&z, q, sizeof q), dig(q, k) && (v = z, 1))
        if (p && fila < p->filas) {
            for (int c = 0; c < nc; c++) {
                pal(&z, q, sizeof q); const char *y = q; struct celda *e = &p->c[fila * nc + c]; if (!q[0]) { mal(d, "a esta fila le faltan columnas: una por canal", 0, 0); break; }
                if (q[0] == '.' || q[0] == '-') continue;
                if (q[0] == '=') { e->que = 97; continue; }
                if (C[c].clase == 2) { char w[40]; uint32_t k = 0; while (*y && *y != '/' && k + 1 < sizeof w) w[k++] = *y++; w[k] = 0; int ix; if (!busca(d, w, 2, &ix)) { listado(d, "no hay ninguna voz que se llame ", w, 2); continue; } e->que = (uint8_t)(ix + 1); }
                else { int n = nota(&y); if (n < 0) { mal(d, "no entiendo esta nota: ", q, " (c4, c#4, === para callar, ... para nada)"); continue; } e->que = (uint8_t)(n + 1); }
                while (*y) { if (*y == '/') { y++; if (!num(&y, &x) || x < 0 || x > 15) { mal(d, "detr\303\241s de / va el volumen, de 0 a 15: ", q, 0); break; } e->vol = (uint8_t)(x + 1); } else if (*y == '@') { int ix; if (!busca(d, y + 1, C[c].clase, &ix)) { listado(d, "no hay ning\303\272n instrumento de esa clase que se llame ", y + 1, C[c].clase); break; } e->inst = (uint8_t)(ix + 1); break; } else { mal(d, "no entiendo esta casilla: ", q, 0); break; } }
            }
            if (*z) mal(d, "esta fila tiene m\303\241s columnas que canales", 0, 0);
            fila++; continue;
        }
        if (CL("tempo:") || CL("tempo")) { int te = 0, de = 0; if (num(&v, &te) && te >= 0 && te <= 60 && *v == '.') { const char *w = v + 1; if (cifra(*w)) de = (*w++ - '0') * 10; if (cifra(*w)) de += *w - '0'; } tempo = te * 100 + de;   /* SOMA_1431_NEOGEO_MIDI: con decimales (7.5): va en centesimas */
            if (tempo < 100 || tempo > 6000) { mal(d, "tempo es cu\303\241ntos pasos dura una fila, de 1 a 60 (hay 60 por segundo; puede llevar decimales: 7.5)", 0, 0); tempo = 600; } }
        else if (CL("orden:")) dcp(ord, v, sizeof ord);
        else if (CL("grabacion:")) { pal(&v, gr, sizeof gr); if (dig(gr, "no")) gr[0] = 0; }
        else if (CL("hz:")) { if (num(&v, &x)) ghz = hz_ok(d, x); else mal(d, "hz: 22050, por ejemplo", 0, 0); }
        else if (CL("volumen:")) { if (!num(&v, &x) || x < 0 || x > 15) mal(d, "volumen va de 0 a 15", 0, 0); else gvol = x; }
        else if (CL("vuelve:")) { if (v[0] == 'n') sin_vuelta = 1; else if (v[0] == 's') { } else if (!num(&v, &vuelve) || vuelve < 1) mal(d, "vuelve: a qu\303\251 sitio del orden vuelve al acabar (1 es el primero), o no", 0, 0); else vuelve--; }
        else if (CL("titulo:")) { }
        else if (CL("canal")) {
            if (np) { mal(d, "los canales van antes que los patrones", 0, 0); continue; } if (nc >= 13) { mal(d, "caben 13 canales", 0, 0); continue; }
            pal(&v, q, sizeof q); int cl = dig(q, "fm") ? 0 : dig(q, "ssg") ? 1 : dig(q, "voz") || dig(q, "bateria") ? 2 : -1; static const int8_t DE[3] = { 0, 4, 7 }, N_[3] = { 4, 3, 6 }; if (cl < 0) { mal(d, "un canal es fm, ssg o voz: ", q, 0); continue; } if (usa[cl] >= N_[cl]) { mal(d, "la consola tiene 4 canales fm, 3 ssg y 6 de voces", 0, 0); continue; }
            int ix = 0; if (cl < 2) { pal(&v, q, sizeof q); if (!busca(d, q, cl, &ix)) { listado(d, "no hay ning\303\272n instrumento de esa clase que se llame ", q, cl); } }
            C[nc].clase = (uint8_t)cl; C[nc].fis = (uint8_t)(DE[cl] + usa[cl]++); C[nc].inst = (uint8_t)ix; C[nc].vol = 12; C[nc].lados = 3; while (pal(&v, q, sizeof q)) { if (dig(q, "vol")) { if (!num(&v, &x) || x < 0 || x > 15) mal(d, "vol va de 0 a 15", 0, 0); else C[nc].vol = (uint8_t)x; } else if (dig(q, "izquierda")) C[nc].lados = 2; else if (dig(q, "derecha")) C[nc].lados = 1; else mal(d, "no entiendo esto: ", q, 0); v = sal(v); } nc++;
        } else if (CL("patron")) {
            if (!nc) { mal(d, "antes de los patrones van los canales", 0, 0); break; } if (np >= 64) { mal(d, "caben 64 patrones", 0, 0); break; }
            pal(&v, q, sizeof q); p = &P[np]; if (!q[0] || dl(q) > 7) mal(d, "el nombre de un patr\303\263n tiene de una a siete letras", 0, 0); dcp(p->n, q, 8); p->filas = 32; if (num(&v, &x)) { if (x < 1 || x > FILAS_MAX) mal(d, "un patr\303\263n tiene de 1 a 256 filas", 0, 0); else p->filas = x; }
            p->c = (struct celda *)deco_alloc((uint32_t)(p->filas * nc) * (uint32_t)sizeof *p->c); if (!p->c) { d->memoria = 1; break; } dzero(p->c, (uint32_t)(p->filas * nc) * (uint32_t)sizeof *p->c); np++; fila = 0;
        } else mal(d, "no entiendo esta l\303\255nea: ", s, 0);
    }
    if (p && fila < p->filas) mal(d, "al patr\303\263n ", p->n, " le faltan filas");
    d->lin = 0; { const char *z = ord; while (pal(&z, q, sizeof q) && no < 256) { int k = 0; while (k < np && !dig(P[k].n, q)) k++; if (k == np) { mal(d, "orden: no hay ning\303\272n patr\303\263n ", q, 0); continue; } orden[no++] = (uint8_t)k; } if (!no) { for (int i = 0; i < np; i++) orden[no++] = (uint8_t)i; } }
    if (!no && !(gr[0] && !nc)) mal(d, "esta canci\303\263n no tiene ning\303\272n patr\303\263n", 0, 0);
    if (gr[0]) { int g = grabacion(d, gr, ghz, gvol, 3, !sin_vuelta); if (g >= 0) d->mg[cual] = (uint8_t)(g + 1); }
    if (vuelve >= no) vuelve = 0;
    if (d->pnom[0] && dig(d->pnom, nom) && d->pde > 0 && d->pde < no) {      /* SOMA_1414_NEOGEO_MUSICA: el estudio la quiere oir desde ahi: hasta el final, y luego como siempre */
        uint8_t o2[256]; int k = 0, z = no - d->pde; for (int i = d->pde; i < no && k < 256; i++) o2[k++] = orden[i]; for (int i = vuelve; i < no && k < 256; i++) o2[k++] = orden[i]; for (int i = 0; i < k; i++) orden[i] = o2[i]; no = k; vuelve = z < no ? z : 0;
    }
    int mal_ = d->r->nerr != e0 || d->memoria; uint32_t vu[13], tot = 26;
    for (int c = 0; c < nc && !mal_; c++) {
        struct flujo *f = &F[c]; f->dura = -1; int cola = 96, lleva = 0, vol = -1, inst = -1; uint32_t van = 0; vu[c] = 0; if (C[c].clase != 1) { mete(d, f, 100); mete(d, f, C[c].lados); }
        for (int o = 0; o < no; o++) {
            if (o == vuelve) { if (lleva) dura(d, f, cola, lleva); lleva = 0; cola = 104; vu[c] = f->n; f->dura = -1; vol = inst = -1; if (!o) cola = 96; }   /* al volver, todo dicho otra vez */
            struct patron *w = &P[orden[o]];
            for (int r = 0; r < w->filas; r++, lleva += (int)((van + (uint32_t)tempo) / 100 - van / 100), van += (uint32_t)tempo) {
                struct celda *e = &w->c[r * nc + c]; if (!e->que || (d->pnom[0] && (d->pcalla >> c & 1) && dig(d->pnom, nom))) continue;
                if (lleva) dura(d, f, cola, lleva);
                lleva = 0; int nv = e->vol ? e->vol - 1 : C[c].vol, ni = e->inst ? e->inst - 1 : C[c].inst;
                if (e->que == 97) { cola = 96; continue; }
                if (nv != vol) { mete(d, f, 99); mete(d, f, nv); vol = nv; if (C[c].clase == 0 && inst >= 0) inst = -1; }   /* en los FM, el volumen va con el instrumento */
                if (ni != inst && C[c].clase < 2) { mete(d, f, 98); mete(d, f, ni); inst = ni; }
                cola = e->que - 1;
            }
        }
        if (lleva) dura(d, f, cola, lleva);
        if (sin_vuelta) mete(d, f, 102);
        tot += f->n + 3;
    }
    if (!mal_ && tot > 16384) { mal(d, "esta canci\303\263n ocupa demasiado (caben 16 KB): rep\303\241rtela en dos", 0, 0); mal_ = 1; }
    if (!mal_) {
        struct tx *x = &d->can; if (*usado + tot > 16384) { tx_pon(x, "        align   16384\n"); *usado = 0; } *usado += tot;
        tx_pon(x, "z_can_"); tx_pon(x, nom); tx_pon(x, ":\n"); for (int fi = 0; fi < 13; fi++) { int c = 0; while (c < nc && C[c].fis != fi) c++; tx_pon(x, "        dw      "); if (c < nc) { tx_pon(x, "$8000+(z_c_"); tx_pon(x, nom); tx_c(x, '_'); tx_num(x, c); tx_pon(x, "&$3FFF)\n"); } else tx_pon(x, "0\n"); }
        for (int c = 0; c < nc; c++) { char e[64]; struct tx y; dzero(&y, sizeof y); tx_pon(&y, "z_c_"); tx_pon(&y, nom); tx_c(&y, '_'); tx_num(&y, c); dcp(e, y.d ? y.d : "", sizeof e); tx_libera(&y); tx_pon(x, e); tx_pon(x, ":\n"); saca(x, &F[c], e, sin_vuelta ? 0xFFFFFFFF : vu[c]); }
    }
    for (int i = 0; i < 13; i++) if (F[i].d) deco_free(F[i].d);
    for (int i = 0; i < np; i++) if (P[i].c) deco_free(P[i].c);
    deco_free(P); deco_free(F); return mal_ ? -1 : 0;
}

void nson_libera(struct nson_res *r) { tx_libera(&r->err); }
int nson_hace(const struct deco_es *es, const uint8_t *pt, uint32_t pn, int prueba, struct nson_res *r)
{
    dzero(r, sizeof *r); struct son *d = (struct son *)deco_alloc(sizeof *d); char *v = (char *)deco_alloc(4096); if (!d || !v) { if (d) deco_free(d); if (v) deco_free(v); return DECO_E_MEMORIA; } dzero(d, sizeof *d); d->es = es; d->r = r; int x = 0; uint32_t us = 0;
    if (prueba) { uint8_t *b = 0; int k = es->lee(es->ctx, "salida/prueba.txt", &b); if (k >= 0) { char z[200]; uint32_t m = (uint32_t)k < sizeof z - 1 ? (uint32_t)k : (uint32_t)sizeof z - 1; dmov(z, b, m); z[m] = 0; deco_free(b); for (const char *q = z; *q; ) { char w[32]; int n = 0, c = 0; if (q[0] == 'c' && q[1] == 'a' && q[2] == 'n') { pal(&q, w, sizeof w); pal(&q, d->pnom, sizeof d->pnom); (void)num(&q, &n); (void)num(&q, &c); d->pde = n; d->pcalla = (uint32_t)c; } while (*q && *q != '\n') q++; if (*q) q++; } } }   /* SOMA_1414: "cancion NOMBRE desde canales-callados" */
    char *t = trae(d, "sonido/instrumentos.txt"); if (t) { instrumentos(d, t); deco_free(t); }
    t = trae(d, "sonido/efectos.txt"); if (t) { efectos(d, t); deco_free(t); }
    d->arch = "proyecto.txt"; d->lin = 0; if (texto_valor(pt, pn, "canciones", v, 4096)) {
        const char *z = v; char q[64], ru[96]; while (*z) { while (*z == ',' || *z == ' ') z++; uint32_t k = 0; while (*z && *z != ' ' && *z != ',') { if (k + 1 < sizeof q) q[k++] = *z; z++; } q[k] = 0; if (!k) break; d->arch = "proyecto.txt"; d->lin = 0; if (!nombre_ok(q)) { mal(d, "canciones: ese nombre no vale: ", q, 0); continue; } if (r->nmu >= NSON_MAX) { mal(d, "caben 96 canciones", 0, 0); break; }
            dcp(ru, "sonido/", sizeof ru); dcp(ru + 7, q, sizeof ru - 7); k = dl(ru); dcp(ru + k, ".txt", (uint32_t)sizeof ru - k); t = trae(d, ru); if (!t) { mal(d, "no encuentro la canci\303\263n ", ru, 0); continue; } dcp(r->mu[r->nmu++].n, q, 32); (void)cancion(d, t, q, &us, r->nmu - 1); deco_free(t); }
    }
    struct tx s; dzero(&s, sizeof s); struct tx *o = &s; tx_pon(o, "; Lo hace SOMA con lo que hay en sonido/. No lo cambies: se vuelve a hacer cada vez.\nZ_EFECTOS = "); tx_num(o, r->nef); tx_pon(o, "\nZ_CANCIONES = "); tx_num(o, r->nmu);
    tx_pon(o, "\nz_inst_fm:\n"); if (d->fm.d) tx_pon(o, d->fm.d); else tx_pon(o, "        ds.b    32,0\n");
    tx_pon(o, "z_inst_ssg:\n"); for (int i = 0; i < d->nin; i++) if (d->in[i].clase == 1) { tx_pon(o, "        dw      z_ssg_"); tx_pon(o, d->in[i].n); tx_c(o, '\n'); } if (d->ssg.d) tx_pon(o, d->ssg.d);
    tx_pon(o, "z_muestras:\n"); if (d->voz.d) tx_pon(o, d->voz.d); tx_pon(o, "z_grabas:\n"); if (d->gra.d) tx_pon(o, d->gra.d); tx_pon(o, "z_efectos:\n"); if (d->efe.d) tx_pon(o, d->efe.d); if (d->dat.d) tx_pon(o, d->dat.d);
    tx_pon(o, "z_canciones:\n"); for (int i = 0; i < r->nmu; i++) { tx_pon(o, "        db      z_can_"); tx_pon(o, r->mu[i].n); tx_pon(o, ">>14,"); tx_num(o, d->mg[i]); tx_pon(o, "\n        dw      $8000+(z_can_"); tx_pon(o, r->mu[i].n); tx_pon(o, "&$3FFF)\n"); }
    tx_pon(o, "        assert  * <= $8000, \"demasiados efectos e instrumentos: caben 30 KB\"\n"); if (d->can.d) { tx_pon(o, "        align   16384\n"); tx_pon(o, d->can.d); } if (d->rom.d) { tx_pon(o, "        seccion v1\n"); tx_pon(o, d->rom.d); }
    if (d->memoria || s.err || r->err.err || d->can.err || d->rom.err || d->efe.err || d->gra.err || d->dat.err || d->fm.err) x = DECO_E_MEMORIA; else if (r->nerr) x = DECO_E_ENSAMBLA; else if (es->escribe(es->ctx, "salida/sonido.asm", (const uint8_t *)s.d, s.n)) x = DECO_E_ESCRIBE;
    tx_libera(&s); tx_libera(&d->fm); tx_libera(&d->ssg); tx_libera(&d->voz); tx_libera(&d->rom); tx_libera(&d->efe); tx_libera(&d->dat); tx_libera(&d->can); tx_libera(&d->gra); deco_free(d); deco_free(v); return x;
}
