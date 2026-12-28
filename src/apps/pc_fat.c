/* SOMA_1204_PC_DISCO: los discos de SOMA PC por dentro (ver pc_fat.h) */
#include "pc_fat.h"
#include "pc_fat_arranque.h"

static uint32_t l16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t l32(const uint8_t *p) { return l16(p) | l16(p + 2) << 16; }
static void p16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void p32(uint8_t *p, uint32_t v) { p16(p, v); p16(p + 2, v >> 16); }
static void cp(void *d, const void *s, uint32_t n) { __builtin_memmove(d, s, n); }
static int may(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }

/* ---------------------------------------------------------------- sectores y FAT */
static int rd(struct pcf_vol *v, uint32_t lba, uint32_t n, void *b) { return lba < v->total && n <= v->total - lba && !v->io.lee(v->io.ctx, v->ini + lba, n, b) ? 0 : PCF_E_IO; }
static int wr(struct pcf_vol *v, uint32_t lba, uint32_t n, const void *b)
{
    if (!v->io.esc) return PCF_E_SOLO;
    return lba < v->total && n <= v->total - lba && !v->io.esc(v->io.ctx, v->ini + lba, n, b) ? 0 : PCF_E_IO;
}
static int fat_guarda(struct pcf_vol *v)
{
    if (!v->c_ok || !v->c_sucio) return 0;
    uint32_t r = v->c_lba, n = r + 1 < v->spf ? 2 : 1;
    for (uint32_t i = 0; i < v->nfat; i++) { int e = wr(v, v->fat + i * v->spf + r, n, v->c); if (e) return e; }
    v->c_sucio = 0;
    return 0;
}
static uint8_t *fat_en(struct pcf_vol *v, uint32_t c)
{
    uint32_t o = v->bits == 12 ? c + c / 2 : c * 2, s = o / 512;
    if (s >= v->spf) return 0;
    if (!v->c_ok || s != v->c_lba) {
        if (fat_guarda(v)) return 0;
        v->c_ok = 0;
        if (rd(v, v->fat + s, s + 1 < v->spf ? 2 : 1, v->c)) return 0;
        v->c_lba = s; v->c_ok = 1;
    }
    return v->c + o % 512;
}
/* el siguiente de la cadena; 0 libre, 0xFFFF fin, 1 error */
static uint32_t fat_l(struct pcf_vol *v, uint32_t c)
{
    if (c < 2 || c >= v->clus) return 1;
    uint8_t *p = fat_en(v, c); if (!p) return 1;
    uint32_t x = l16(p);
    if (v->bits == 12) { x = c & 1 ? x >> 4 : x & 0xFFF; if (x >= 0xFF7) x |= 0xF000; }
    return x >= 0xFFF8 ? 0xFFFF : x == 0 ? 0 : x < v->clus && x >= 2 ? x : 1;
}
static int fat_e(struct pcf_vol *v, uint32_t c, uint32_t x)
{
    if (c < 2 || c >= v->clus) return PCF_E_MAL;
    uint8_t *p = fat_en(v, c); if (!p) return PCF_E_IO;
    if (v->bits == 12) { uint32_t y = l16(p); x &= 0xFFF; p16(p, c & 1 ? (y & 0xF) | x << 4 : (y & 0xF000) | x); } else p16(p, x);
    v->c_sucio = 1;
    return 0;
}
static uint32_t lba_de(const struct pcf_vol *v, uint32_t c) { return v->datos + (c - 2) * v->spc; }
/* n clusters nuevos encadenados tras `tras` (0: ninguno); el primero en *pr */
static int suelta(struct pcf_vol *v, uint32_t c)
{
    for (uint32_t k = 0; c >= 2 && c < v->clus && k < v->clus; k++) { uint32_t s = fat_l(v, c); int e = s == 1 ? PCF_E_MAL : fat_e(v, c, 0); if (e) return e; if (c < v->pista) v->pista = c; c = s; }
    return 0;
}
static int coge(struct pcf_vol *v, uint32_t tras, uint32_t n, uint32_t *pr)
{
    uint32_t c = v->pista < 2 || v->pista >= v->clus ? 2 : v->pista, ult = tras, prim = 0; int e = 0;
    for (uint32_t k = 0; k < v->clus && n && !e; k++, c = c + 1 < v->clus ? c + 1 : 2) {
        uint8_t *p = fat_en(v, c); if (!p) { e = PCF_E_IO; break; }
        if (fat_l(v, c)) continue;
        e = fat_e(v, c, 0xFFFF);
        if (!e && ult) e = fat_e(v, ult, c);
        if (!prim) prim = c;
        ult = c; n--; v->pista = c + 1;
    }
    if (n || e) { if (tras) (void)fat_e(v, tras, 0xFFFF); if (prim) (void)suelta(v, prim); (void)fat_guarda(v); return e ? e : PCF_E_LLENO; }
    *pr = prim;
    return 0;
}

/* ---------------------------------------------------------------- montar */
static int bpb(struct pcf_vol *v, const uint8_t *s, uint32_t hay)
{
    uint32_t spc = s[13], res = l16(s + 14), nf = s[16], rn = l16(s + 17), t = l16(s + 19), spf = l16(s + 22);
    if (!t) t = l32(s + 32);
    if (l16(s + 11) != 512 || !spc || (spc & (spc - 1)) || spc > 64 || !res || !nf || nf > 2 || !rn || rn > 4096 || !spf || t > hay || t < 32) return -1;
    v->spc = spc; v->fat = res; v->nfat = nf; v->spf = spf; v->raiz = res + nf * spf; v->raiz_n = rn; v->datos = v->raiz + (rn * 32 + 511) / 512; v->total = t;
    if (v->datos >= t) return -1;
    uint32_t c = (t - v->datos) / spc;
    v->bits = c < 4085 ? 12 : 16;
    if (!c || c >= 65525) return -1;
    if (((c + 2) * (uint32_t)v->bits + 7) / 8 > spf * 512) c = spf * 4096 / (uint32_t)v->bits - 2;
    v->clus = c + 2;
    return 0;
}
int pcf_monta(struct pcf_vol *v, const struct pcf_io *io)
{
    __builtin_memset(v, 0, sizeof *v);
    v->io = *io; v->total = io->total; v->pista = 2;
    if (rd(v, 0, 1, v->s)) return PCF_E_IO;
    if ((v->s[0] == 0xEB || v->s[0] == 0xE9) && !bpb(v, v->s, io->total)) goto bien;
    if (l16(v->s + 510) != 0xAA55) return PCF_E_MAL;
    uint8_t t[64]; cp(t, v->s + 446, 64);
    for (int i = 0; i < 4; i++) {
        const uint8_t *p = t + 16 * i; uint32_t a = l32(p + 8), n = l32(p + 12);
        if ((p[4] != 1 && p[4] != 4 && p[4] != 6 && p[4] != 0x0E) || !a || a >= io->total || n > io->total - a) continue;
        v->ini = a; v->total = n;
        if (rd(v, 0, 1, v->s) || bpb(v, v->s, n)) { v->ini = 0; v->total = io->total; continue; }
        goto bien;
    }
    return PCF_E_MAL;
bien:
    if (v->s[38] == 0x29) { int n = 11; for (int i = 0; i < 11; i++) v->etiqueta[i] = (char)(v->s[43 + i] >= 32 && v->s[43 + i] < 127 ? v->s[43 + i] : ' '); while (n && v->etiqueta[n - 1] == ' ') n--; v->etiqueta[n] = 0; }
    return 0;
}
uint32_t pcf_libres(struct pcf_vol *v) { uint32_t n = 0; for (uint32_t c = 2; c < v->clus; c++) { uint32_t x = fat_l(v, c); if (!x) n++; else if (x == 1 && !v->c_ok) return 0; } return n; }

/* ---------------------------------------------------------------- nombres: UTF-8 <-> UTF-16 (largos) y pagina 437 (cortos) */
static const uint16_t C437[128] = {
    0xC7, 0xFC, 0xE9, 0xE2, 0xE4, 0xE0, 0xE5, 0xE7, 0xEA, 0xEB, 0xE8, 0xEF, 0xEE, 0xEC, 0xC4, 0xC5, 0xC9, 0xE6, 0xC6, 0xF4, 0xF6, 0xF2, 0xFB, 0xF9, 0xFF, 0xD6, 0xDC, 0xA2, 0xA3, 0xA5, 0x20A7, 0x192,
    0xE1, 0xED, 0xF3, 0xFA, 0xF1, 0xD1, 0xAA, 0xBA, 0xBF, 0x2310, 0xAC, 0xBD, 0xBC, 0xA1, 0xAB, 0xBB, 0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556, 0x2555, 0x2563, 0x2551, 0x2557, 0x255D, 0x255C, 0x255B, 0x2510,
    0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x255E, 0x255F, 0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256C, 0x2567, 0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256B, 0x256A, 0x2518, 0x250C, 0x2588, 0x2584, 0x258C, 0x2590, 0x2580,
    0x3B1, 0xDF, 0x393, 0x3C0, 0x3A3, 0x3C3, 0xB5, 0x3C4, 0x3A6, 0x398, 0x3A9, 0x3B4, 0x221E, 0x3C6, 0x3B5, 0x2229, 0x2261, 0xB1, 0x2265, 0x2264, 0x2320, 0x2321, 0xF7, 0x2248, 0xB0, 0x2219, 0xB7, 0x221A, 0x207F, 0xB2, 0x25A0, 0xA0 };
static uint32_t u8_pon(char *o, uint32_t cap, uint32_t p, uint32_t c)
{
    uint32_t n = c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
    if (p + n >= cap) return p;
    if (n == 1) o[p] = (char)c;
    else { for (uint32_t i = n - 1; i; i--) { o[p + i] = (char)(0x80 | (c & 63)); c >>= 6; } o[p] = (char)(((0xF00u >> n) & 0xFFu) | c); }
    return p + n;
}
static const char *u8_saca(const char *s, uint32_t *c)
{
    uint8_t a = (uint8_t)*s++; uint32_t n = a < 0x80 ? 0 : a >= 0xF0 ? 3 : a >= 0xE0 ? 2 : a >= 0xC0 ? 1 : 9, x = n == 0 ? a : a & (0x3Fu >> n);
    if (n == 9) { *c = '_'; return s; }
    while (n--) { if (((uint8_t)*s & 0xC0) != 0x80) { *c = '_'; return s; } x = x << 6 | ((uint8_t)*s++ & 63); }
    *c = x; return s;
}
static uint32_t plegado(uint32_t c) { return c >= 'a' && c <= 'z' ? c - 32 : (c >= 0xE0 && c <= 0xFE && c != 0xF7) ? c - 32 : c; }
static int iguales(const char *a, const char *b)
{
    while (*a && *b) { uint32_t x, y; a = u8_saca(a, &x); b = u8_saca(b, &y); if (plegado(x) != plegado(y)) return 0; }
    return !*a && !*b;
}
static void corto_txt(const uint8_t *e, char *o)
{
    uint32_t p = 0; int n = 8; while (n && e[n - 1] == ' ') n--;
    int m = 11; while (m > 8 && e[m - 1] == ' ') m--;
    for (int i = 0; i < n; i++) o[p++] = (char)(i == 0 && e[0] == 5 ? 0xE5 : e[i]);
    if (m > 8) { o[p++] = '.'; for (int i = 8; i < m; i++) o[p++] = (char)e[i]; }
    o[p] = 0;
}
static uint8_t suma_corto(const uint8_t *e) { uint8_t s = 0; for (int i = 0; i < 11; i++) s = (uint8_t)((s >> 1) + (s << 7) + e[i]); return s; }
static int raro(uint32_t c) { return c < 32 || c == '"' || c == '*' || c == '/' || c == ':' || c == '<' || c == '>' || c == '?' || c == '\\' || c == '|' || c == 127; }
/* 1: el nombre cabe tal cual en 8.3 (en mayusculas); lo deja en e. 0: hace falta nombre largo; en e, el principio del corto */
static int a_corto2(const char *s, uint8_t *e, int *cabe)
{
    uint32_t n = 0, x = 0, c; int punto = 0, exacto = 1, k = 1;       /* k: solo cambian las mayusculas */ const char *ult = 0;
    for (const char *q = s; *q; q++) if (*q == '.' && q != s) ult = q;
    for (int i = 0; i < 11; i++) e[i] = ' ';
    for (const char *q = s; *q; ) {
        int es_ult = q == ult; q = u8_saca(q, &c);
        if (es_ult) { punto = 1; continue; }
        uint8_t b;
        if (c < 0x80) { b = (uint8_t)may((int)c); if (b != c) exacto = 0; if (c == ' ' || c == '.') { exacto = k = 0; continue; } if (c == '+' || c == ',' || c == ';' || c == '=' || c == '[' || c == ']') { exacto = k = 0; b = '_'; } }
        else {
            static const uint8_t M[][2] = { { 0xA0, 'A' }, { 0x82, 0x90 }, { 0xA1, 'I' }, { 0xA2, 'O' }, { 0xA3, 'U' }, { 0xA4, 0xA5 }, { 0x81, 0x9A }, { 0x87, 0x80 } };   /* las del castellano, en mayuscula */
            uint8_t m; b = '_';
            for (int i = 0; i < 128; i++) if (C437[i] == c) { b = (uint8_t)(i + 128); break; }
            m = b;
            for (int i = 0; i < 8; i++) if (M[i][0] == b) m = M[i][1];
            if (c == 0xC1) m = 'A'; else if (c == 0xCD) m = 'I'; else if (c == 0xD3) m = 'O'; else if (c == 0xDA) m = 'U';
            if (b == '_' || m != b) exacto = 0;
            if (b == '_' || (m != b && m < 128)) k = 0;
            b = m;
        }
        if (!punto) { if (n < 8) e[n++] = b; else exacto = k = 0; } else { if (x < 3) e[8 + x++] = b; else exacto = k = 0; }
    }
    if (!n) { e[0] = '_'; exacto = k = 0; }
    if (e[0] == 0xE5) e[0] = 5;
    if (cabe) *cabe = k;
    return exacto;
}
static int a_corto(const char *s, uint8_t *e) { return a_corto2(s, e, 0); }
int pcf_corto(const char *n, uint8_t *e) { int k; (void)a_corto2(n, e, &k); return k; }
void pcf_de_corto(const uint8_t *e, char *o)
{
    char t[13]; uint32_t q = 0; corto_txt(e, t);
    for (int j = 0; t[j]; j++) q = u8_pon(o, 40, q, (uint8_t)t[j] < 128 ? (raro((uint8_t)t[j]) ? '_' : (uint32_t)(uint8_t)t[j]) : C437[(uint8_t)t[j] - 128]);
    o[q] = 0;
}

/* ---------------------------------------------------------------- carpetas */
/* donde esta la entrada i de la carpeta que empieza en dir (0: la raiz): su sector; *pos, su sitio. 0 se acabo; ~0 error. cc, ck: el cluster por el que va */
struct paso { uint32_t cc, ck; };
static uint32_t ent_lba(struct pcf_vol *v, uint32_t dir, uint32_t i, uint32_t *pos, struct paso *w)
{
    *pos = (i % 16) * 32;
    if (!dir) return i < v->raiz_n ? v->raiz + i / 16 : 0;
    uint32_t k = i / 16 / v->spc;
    if (k >= v->clus || i >= 65536) return 0;
    if (!w->cc || w->ck > k) { w->cc = dir; w->ck = 0; }
    while (w->ck < k) { uint32_t s = fat_l(v, w->cc); if (s == 0xFFFF) return 0; if (s < 2) return ~0u; w->cc = s; w->ck++; }
    if (w->cc < 2 || w->cc >= v->clus) return ~0u;
    return lba_de(v, w->cc) + i / 16 % v->spc;
}
static int sigue(struct pcf_vol *v, uint32_t dir, uint32_t *i, struct pcf_ent *e, struct paso *w)
{
    static const uint8_t POS[13] = { 1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30 };
    uint16_t u[260]; uint32_t un = 0, espera = 0, sum = 0, largas = 0, lba0 = 0;
    for (;; (*i)++) {
        uint32_t pos, lba = ent_lba(v, dir, *i, &pos, w);
        if (!lba) return 0;
        if (lba == ~0u) return PCF_E_MAL;
        if (lba != lba0) { if (rd(v, lba, 1, v->s)) return PCF_E_IO; lba0 = lba; }
        const uint8_t *p = v->s + pos;
        if (!p[0]) return 0;
        if (p[0] == 0xE5) { espera = largas = 0; continue; }
        if ((p[11] & 0x3F) == 0x0F) {                                      /* un trozo del nombre largo: van del ultimo al primero */
            uint32_t k = p[0] & 0x1F;
            if (p[0] & 0x40) { if (!k || k > 20) { espera = 0; continue; } un = k * 13; for (uint32_t j = 0; j < un; j++) u[j] = 0; sum = p[13]; espera = k; largas = 0; }
            if (!espera || k != espera || p[13] != sum) { espera = largas = 0; continue; }
            for (uint32_t j = 0; j < 13; j++) u[(k - 1) * 13 + j] = (uint16_t)l16(p + POS[j]);
            largas++; espera = k - 1; if (!espera) espera = 0x100;
            continue;
        }
        if (p[11] & 8) { espera = largas = 0; continue; }                  /* la etiqueta */
        char t[13]; corto_txt(p, t);
        uint32_t q = 0; for (int j = 0; t[j]; j++) q = u8_pon(e->corto, sizeof e->corto, q, (uint8_t)t[j] < 128 ? (uint32_t)(uint8_t)t[j] : '_');
        e->corto[q] = 0; q = 0;
        if (espera == 0x100 && largas && suma_corto(p) == sum) {
            for (uint32_t j = 0; j < un && u[j] && u[j] != 0xFFFF; j++) { uint32_t c = u[j]; if (c >= 0xD800 && c < 0xDC00 && j + 1 < un && u[j + 1] >= 0xDC00 && u[j + 1] < 0xE000) c = 0x10000 + ((c & 0x3FF) << 10) + (u[++j] & 0x3FF); else if (c >= 0xD800 && c < 0xE000) c = '_'; q = u8_pon(e->nombre, sizeof e->nombre, q, raro(c) ? '_' : c); }
            e->largas = largas;
        } else {
            for (int j = 0; t[j]; j++) q = u8_pon(e->nombre, sizeof e->nombre, q, (uint8_t)t[j] < 128 ? (raro((uint8_t)t[j]) ? '_' : (uint32_t)(uint8_t)t[j]) : C437[(uint8_t)t[j] - 128]);
            e->largas = 0;
        }
        e->nombre[q] = 0;
        e->attr = p[11]; e->carpeta = (p[11] & 0x10) != 0; e->hora = (uint16_t)l16(p + 22); e->fecha = (uint16_t)l16(p + 24); e->clus = l16(p + 26); e->tam = e->carpeta ? 0 : l32(p + 28);
        e->e_lba = lba; e->e_pos = pos; e->dir = dir; e->indice = (*i)++;
        return 1;
    }
}
int pcf_sigue(struct pcf_vol *v, const struct pcf_ent *dir, uint32_t *i, struct pcf_ent *e)
{
    struct paso w = { 0, 0 };
    for (;;) { int r = sigue(v, dir->clus, i, e, &w); if (r != 1 || e->nombre[0] != '.' || (e->nombre[1] && (e->nombre[1] != '.' || e->nombre[2]))) return r; }   /* sin «.» ni «..» */
}
static int en_carpeta(struct pcf_vol *v, uint32_t dir, const char *n, struct pcf_ent *e)
{
    uint32_t i = 0; struct paso w = { 0, 0 }; int r;
    while ((r = sigue(v, dir, &i, e, &w)) == 1) if (iguales(e->nombre, n) || iguales(e->corto, n)) return 0;
    return r < 0 ? r : PCF_E_NOENT;
}
/* el trozo que sigue de una ruta; 0 si no quedan */
static int trozo(const char **r, char *o)
{
    const char *s = *r; uint32_t n = 0; while (*s == '/') s++;
    if (!*s) { *r = s; return 0; }
    for (; *s && *s != '/'; s++) { if (n + 1 >= PCF_NOM) return PCF_E_NOMBRE; o[n++] = *s; }
    o[n] = 0; *r = s;
    if (o[0] == '.' && (!o[1] || (o[1] == '.' && !o[2]))) return PCF_E_NOMBRE;
    return 1;
}
static void es_raiz(struct pcf_ent *e) { __builtin_memset(e, 0, sizeof *e); e->nombre[0] = '/'; e->carpeta = 1; e->attr = 0x10; }
/* la carpeta donde va el ultimo trozo de la ruta, y ese trozo en n */
static int padre(struct pcf_vol *v, const char *ruta, struct pcf_ent *d, char *n)
{
    es_raiz(d); int r = trozo(&ruta, n);
    if (r <= 0) return r ? r : PCF_E_NOMBRE;
    for (;;) {
        const char *q = ruta; while (*q == '/') q++;
        if (!*q) return 0;
        int e = en_carpeta(v, d->clus, n, d); if (e) return e;
        if (!d->carpeta) return PCF_E_NOENT;
        if ((r = trozo(&ruta, n)) < 0) return r;
    }
}
int pcf_busca(struct pcf_vol *v, const char *ruta, struct pcf_ent *e)
{
    const char *q = ruta; while (*q == '/') q++;
    if (!*q) { es_raiz(e); return 0; }
    char n[PCF_NOM]; struct pcf_ent d; int r = padre(v, ruta, &d, n);
    return r ? r : en_carpeta(v, d.clus, n, e);
}
int pcf_lee(struct pcf_vol *v, const struct pcf_ent *e, uint32_t off, void *b, uint32_t n)
{
    if (e->carpeta) return PCF_E_CARPETA;
    if (off >= e->tam) return 0;
    if (n > e->tam - off) n = e->tam - off;
    uint32_t cb = v->spc * 512, c = e->clus, k = off / cb, h = 0;
    for (uint32_t i = 0; i < k; i++) { c = fat_l(v, c); if (c < 2 || c == 0xFFFF) return PCF_E_MAL; }
    while (h < n) {
        if (c < 2 || c >= v->clus) return h ? (int)h : PCF_E_MAL;
        uint32_t o = (off + h) % cb, q = cb - o; if (q > n - h) q = n - h;
        uint32_t lba = lba_de(v, c) + o / 512, s = o % 512;
        if (s || q < 512) { if (q > 512 - s) q = 512 - s; if (rd(v, lba, 1, v->s)) return PCF_E_IO; cp((uint8_t *)b + h, v->s + s, q); }
        else { q &= ~511u; if (rd(v, lba, q / 512, (uint8_t *)b + h)) return PCF_E_IO; }
        h += q;
        if ((off + h) % cb == 0 && h < n) { c = fat_l(v, c); if (c == 0xFFFF) c = 0; }
    }
    return (int)h;
}

/* ---------------------------------------------------------------- escribir */
static int nombre_ok(const char *n)
{
    uint32_t c, u = 0; const char *s = n;
    if (!*s) return 0;
    while (*s) { s = u8_saca(s, &c); if (raro(c)) return 0; u += c >= 0x10000 ? 2 : 1; }
    return u <= 255 && s[-1] != ' ' && s[-1] != '.';
}
/* un corto que no este ya en la carpeta: NOMBRE~1.EXT */
static int corto_libre(struct pcf_vol *v, uint32_t dir, uint8_t *e)
{
    uint8_t b[11]; cp(b, e, 11); uint32_t l = 8; while (l && b[l - 1] == ' ') l--;
    for (uint32_t k = 1; k < 100000; k++) {
        char d[8]; uint32_t n = 0, x = k; do d[n++] = (char)('0' + x % 10); while (x /= 10);
        uint32_t p = l > 7 - n ? 7 - n : l; cp(e, b, 11); for (uint32_t i = p; i < 8; i++) e[i] = ' ';
        e[p] = '~'; for (uint32_t i = 0; i < n; i++) e[p + 1 + i] = (uint8_t)d[n - 1 - i];
        uint32_t i = 0, pos, lba, lba0 = 0; struct paso w = { 0, 0 }; int hay = 0;
        while (!hay && (lba = ent_lba(v, dir, i++, &pos, &w)) != 0) {
            if (lba == ~0u) return PCF_E_MAL;
            if (lba != lba0) { if (rd(v, lba, 1, v->s)) return PCF_E_IO; lba0 = lba; }
            if (!v->s[pos]) break;
            hay = v->s[pos] != 0xE5 && (v->s[pos + 11] & 0x3F) != 0x0F && !__builtin_memcmp(v->s + pos, e, 11);
        }
        if (!hay) return 0;
    }
    return PCF_E_LLENA;
}
static int limpia(struct pcf_vol *v, uint32_t c) { __builtin_memset(v->s, 0, 512); for (uint32_t i = 0; i < v->spc; i++) { int e = wr(v, lba_de(v, c) + i, 1, v->s); if (e) return e; } return 0; }
/* escribe la entrada (y su nombre largo si hace falta) en la carpeta: attr, clus, tam, fecha y hora salen de m */
static int mete(struct pcf_vol *v, uint32_t dir, const char *n, const struct pcf_ent *m, struct pcf_ent *puesta)
{
    uint8_t s83[11]; uint16_t u[260]; uint32_t un = 0, k = 0; int e;
    if (!nombre_ok(n)) return PCF_E_NOMBRE;
    if (!a_corto(n, s83)) {
        if ((e = corto_libre(v, dir, s83))) return e;
        for (const char *q = n; *q; ) { uint32_t c; q = u8_saca(q, &c); if (c >= 0x10000) { c -= 0x10000; u[un++] = (uint16_t)(0xD800 | c >> 10); c = 0xDC00 | (c & 0x3FF); } u[un++] = (uint16_t)c; }
        k = (un + 12) / 13;
    }
    /* k + 1 sitios seguidos; al final de una carpeta que no es la raiz se le anade un cluster */
    uint32_t i = 0, ini = 0, seg = 0, pos, lba, lba0 = 0, fin = 0; struct paso w = { 0, 0 };
    while (seg < k + 1) {
        lba = ent_lba(v, dir, i, &pos, &w);
        if (lba == ~0u) return PCF_E_MAL;
        if (!lba) {
            if (!dir || i >= 65000) return PCF_E_LLENA;
            uint32_t c; if ((e = coge(v, w.cc, 1, &c)) || (e = limpia(v, c)) || (e = fat_guarda(v))) return e;
            lba0 = 0; w.cc = 0; continue;
        }
        if (!fin) { if (lba != lba0) { if (rd(v, lba, 1, v->s)) return PCF_E_IO; lba0 = lba; } if (!v->s[pos]) fin = 1; }
        if (fin || v->s[pos] == 0xE5) { if (!seg) ini = i; seg++; } else seg = 0;
        i++;
    }
    static const uint8_t POS[13] = { 1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30 };
    for (uint32_t j = 0; j <= k; j++) {
        lba = ent_lba(v, dir, ini + j, &pos, &w); if (!lba || lba == ~0u) return PCF_E_MAL;
        if (rd(v, lba, 1, v->s)) return PCF_E_IO;
        uint8_t *p = v->s + pos; for (int x = 0; x < 32; x++) p[x] = 0;
        if (j < k) {
            uint32_t q = k - j; p[0] = (uint8_t)(q | (j ? 0 : 0x40)); p[11] = 0x0F; p[13] = suma_corto(s83);
            for (uint32_t x = 0; x < 13; x++) { uint32_t y = (q - 1) * 13 + x; p16(p + POS[x], y < un ? u[y] : y == un ? 0 : 0xFFFF); }
        } else {
            cp(p, s83, 11); p[11] = m->attr; p16(p + 22, m->hora); p16(p + 24, m->fecha); p16(p + 26, m->clus); p32(p + 28, m->tam);
            if (puesta) { *puesta = *m; puesta->e_lba = lba; puesta->e_pos = pos; puesta->dir = dir; puesta->indice = ini + j; puesta->largas = k; }
        }
        if ((e = wr(v, lba, 1, v->s))) return e;
    }
    return 0;
}
/* cambia los datos de una entrada que ya esta */
static int cambia(struct pcf_vol *v, const struct pcf_ent *e)
{
    if (rd(v, e->e_lba, 1, v->s)) return PCF_E_IO;
    uint8_t *p = v->s + e->e_pos; p[11] = e->attr; p16(p + 22, e->hora); p16(p + 24, e->fecha); p16(p + 26, e->clus); p32(p + 28, e->carpeta ? 0 : e->tam);
    return wr(v, e->e_lba, 1, v->s);
}
static int quita(struct pcf_vol *v, const struct pcf_ent *e)          /* la entrada corta y las largas de delante */
{
    struct paso w = { 0, 0 }; int r;
    for (uint32_t j = 0; j <= e->largas && j <= e->indice; j++) {
        uint32_t pos, lba = ent_lba(v, e->dir, e->indice - j, &pos, &w); if (!lba || lba == ~0u) return PCF_E_MAL;
        if (rd(v, lba, 1, v->s)) return PCF_E_IO;
        v->s[pos] = 0xE5; if ((r = wr(v, lba, 1, v->s))) return r;
    }
    return 0;
}
/* b entero en la cadena c, desde off */
static int vuelca(struct pcf_vol *v, uint32_t c, uint32_t off, const uint8_t *b, uint32_t n)
{
    uint32_t cb = v->spc * 512, h = 0; int e;
    for (uint32_t i = off / cb; i; i--) { c = fat_l(v, c); if (c < 2 || c == 0xFFFF) return PCF_E_MAL; }
    while (h < n) {
        if (c < 2 || c >= v->clus) return PCF_E_MAL;
        uint32_t o = (off + h) % cb, q = cb - o, s = o % 512, lba = lba_de(v, c) + o / 512; if (q > n - h) q = n - h;
        if (s || q < 512) { if (q > 512 - s) q = 512 - s; if (rd(v, lba, 1, v->s)) return PCF_E_IO; cp(v->s + s, b + h, q); e = wr(v, lba, 1, v->s); }
        else { q &= ~511u; e = wr(v, lba, q / 512, b + h); }
        if (e) return e;
        h += q;
        if ((off + h) % cb == 0 && h < n) c = fat_l(v, c);
    }
    return 0;
}
int pcf_escribe(struct pcf_vol *v, const char *ruta, const void *b, uint32_t n, uint16_t fecha, uint16_t hora)
{
    if (!v->io.esc) return PCF_E_SOLO;
    char nom[PCF_NOM]; struct pcf_ent d, x; uint32_t cb = v->spc * 512, c = 0; int e = padre(v, ruta, &d, nom);
    if (e) return e;
    e = en_carpeta(v, d.clus, nom, &x);
    if (e && e != PCF_E_NOENT) return e;
    int habia = !e;
    if (habia && x.carpeta) return PCF_E_CARPETA;
    if (!habia && !nombre_ok(nom)) return PCF_E_NOMBRE;
    /* el nuevo contenido va en clusters libres; el viejo se suelta cuando la entrada ya apunta al nuevo */
    if (n) {
        if ((e = coge(v, 0, n / cb + (n % cb != 0), &c))) return e;
        if ((e = vuelca(v, c, 0, (const uint8_t *)b, n))) { (void)suelta(v, c); (void)fat_guarda(v); return e; }
    }
    if ((e = fat_guarda(v))) return e;
    if (habia) {
        uint32_t viejo = x.clus; x.clus = c; x.tam = n; x.fecha = fecha; x.hora = hora; x.attr |= 0x20;
        if ((e = cambia(v, &x))) return e;
        if (viejo) (void)suelta(v, viejo);
    } else {
        __builtin_memset(&x, 0, sizeof x); x.attr = 0x20; x.clus = c; x.tam = n; x.fecha = fecha; x.hora = hora;
        if ((e = mete(v, d.clus, nom, &x, 0))) { if (c) (void)suelta(v, c); (void)fat_guarda(v); return e; }
    }
    return fat_guarda(v);
}
int pcf_pon(struct pcf_vol *v, const char *ruta, uint32_t off, const void *b, uint32_t n)
{
    struct pcf_ent x; int e = pcf_busca(v, ruta, &x);
    if (e) return e;
    if (x.carpeta) return PCF_E_CARPETA;
    if (off > x.tam || n > 0xFFFFFFFFu - off) return PCF_E_MAL;
    if (!v->io.esc) return PCF_E_SOLO;
    uint32_t cb = v->spc * 512, hay = x.tam / cb + (x.tam % cb != 0), fin = off + n, quiere = fin / cb + (fin % cb != 0);
    if (quiere > hay) {
        uint32_t u = x.clus, c; if (u) for (uint32_t k = 0; k < v->clus; k++) { uint32_t s = fat_l(v, u); if (s == 0xFFFF) break; if (s < 2) return PCF_E_MAL; u = s; }
        if ((e = coge(v, u, quiere - hay, &c))) return e;
        if (!x.clus) x.clus = c;
    }
    if (n && (e = vuelca(v, x.clus, off, (const uint8_t *)b, n))) return e;
    if ((e = fat_guarda(v))) return e;
    if (fin > x.tam) { x.tam = fin; return cambia(v, &x); }
    return 0;
}
int pcf_carpeta(struct pcf_vol *v, const char *ruta, uint16_t fecha, uint16_t hora)
{
    if (!v->io.esc) return PCF_E_SOLO;
    char nom[PCF_NOM]; struct pcf_ent d, x; uint32_t c; int e = padre(v, ruta, &d, nom);
    if (e) return e;
    e = en_carpeta(v, d.clus, nom, &x);
    if (!e) return PCF_E_EXISTE;
    if (e != PCF_E_NOENT) return e;
    if (!nombre_ok(nom)) return PCF_E_NOMBRE;
    if ((e = coge(v, 0, 1, &c)) || (e = limpia(v, c))) return e;
    __builtin_memset(v->s, 0, 512);
    for (int i = 0; i < 2; i++) { uint8_t *p = v->s + 32 * i; for (int j = 0; j < 11; j++) p[j] = ' '; p[0] = '.'; if (i) p[1] = '.'; p[11] = 0x10; p16(p + 22, hora); p16(p + 24, fecha); p16(p + 26, i ? d.clus : c); }
    if ((e = wr(v, lba_de(v, c), 1, v->s)) || (e = fat_guarda(v))) return e;
    __builtin_memset(&x, 0, sizeof x); x.attr = 0x10; x.carpeta = 1; x.clus = c; x.fecha = fecha; x.hora = hora;
    if ((e = mete(v, d.clus, nom, &x, 0))) { (void)suelta(v, c); (void)fat_guarda(v); return e; }
    return fat_guarda(v);
}
int pcf_borra(struct pcf_vol *v, const char *ruta)
{
    struct pcf_ent x, y; int e = pcf_busca(v, ruta, &x);
    if (e) return e;
    if (!v->io.esc) return PCF_E_SOLO;
    if (x.nombre[0] == '/') return PCF_E_MAL;
    if (x.carpeta) { uint32_t i = 0; e = pcf_sigue(v, &x, &i, &y); if (e) return e < 0 ? e : PCF_E_EXISTE; }
    if ((e = quita(v, &x))) return e;
    if (x.clus) (void)suelta(v, x.clus);
    return fat_guarda(v);
}
int pcf_renombra(struct pcf_vol *v, const char *de, const char *a)
{
    if (!v->io.esc) return PCF_E_SOLO;
    char nom[PCF_NOM]; struct pcf_ent x, d, y; int e = pcf_busca(v, de, &x);
    if (e) return e;
    if (x.nombre[0] == '/') return PCF_E_MAL;
    if ((e = padre(v, a, &d, nom))) return e;
    if (!nombre_ok(nom)) return PCF_E_NOMBRE;
    e = en_carpeta(v, d.clus, nom, &y);
    if (e && e != PCF_E_NOENT) return e;
    if (!e && (y.e_lba != x.e_lba || y.e_pos != x.e_pos)) return PCF_E_EXISTE;
    if (x.carpeta) {                                                       /* una carpeta no puede ir dentro de si misma */
        uint32_t c = d.clus;
        for (uint32_t k = 0; c && k < 64; k++) { if (c == x.clus) return PCF_E_MAL; if (c >= v->clus || rd(v, lba_de(v, c), 1, v->s)) return PCF_E_IO; if (v->s[32] != '.' || v->s[33] != '.') break; c = l16(v->s + 32 + 26); }
    }
    int misma = !e;                                                         /* solo cambian mayusculas: primero fuera la vieja */
    if (misma && (e = quita(v, &x))) return e;
    if ((e = mete(v, d.clus, nom, &x, 0))) return e;
    if (!misma && (e = quita(v, &x))) return e;
    if (x.carpeta && d.clus != x.dir) { if (rd(v, lba_de(v, x.clus), 1, v->s)) return PCF_E_IO; if (v->s[32] == '.' && v->s[33] == '.') { p16(v->s + 32 + 26, d.clus); if ((e = wr(v, lba_de(v, x.clus), 1, v->s))) return e; } }
    return fat_guarda(v);
}
int pcf_fecha(struct pcf_vol *v, const char *ruta, uint16_t fecha, uint16_t hora)
{
    struct pcf_ent x; int e = pcf_busca(v, ruta, &x);
    if (e) return e;
    if (x.nombre[0] == '/') return 0;
    x.fecha = fecha; x.hora = hora;
    return cambia(v, &x);
}

/* ---------------------------------------------------------------- un disco duro nuevo */
static void medidas(uint32_t cil, uint32_t *n, uint32_t *spc, uint32_t *spf)
{
    *n = cil * PCF_CIL_SECT - 63;
    for (*spc = 4; *n / *spc >= 65500; *spc *= 2) { }
    if (*n / *spc < 4200) *spc = 1;                                        /* que sea FAT16 tambien en los pequenos */
    uint32_t c = (*n - 1 - 32) / *spc + 2;
    *spf = (c * 2 + 511) / 512;
}
/* SOMA_1283_MAS_A_MANO: con mas de 1024 cilindros de 16 cabezas, lo que hacian las BIOS desde 1994: el doble de cabezas y la mitad de cilindros, hasta que quepa. La nuestra lo toma de aqui */
static uint32_t cabezas(uint32_t cil) { uint32_t h = 16; while (cil * 16 / h > 1024 && h < 128) h *= 2; return h; }
uint32_t pcf_nuevo_ocupa(uint32_t cil) { uint32_t n, c, f; medidas(cil, &n, &c, &f); return 63 + 1 + 2 * f + 32; }
int pcf_nuevo(uint32_t cil, uint32_t serie, uint32_t lba, uint8_t *b)
{
    uint32_t n, spc, spf; medidas(cil, &n, &spc, &spf);
    __builtin_memset(b, 0, 512);
    if (!lba) {
        cp(b, PCF_MBR, 446); p32(b + 440, serie);
        uint8_t *p = b + 446; uint32_t h = cabezas(cil), u = cil * 16 / h - 1; if (u > 1023) u = 1023;
        p[0] = 0x80; p[1] = 1; p[2] = 1; p[3] = 0; p[4] = n < 65536 ? 4 : 6; p[5] = (uint8_t)(h - 1); p[6] = (uint8_t)(63 | (u >> 2 & 0xC0)); p[7] = (uint8_t)u; p32(p + 8, 63); p32(p + 12, n);
        b[510] = 0x55; b[511] = 0xAA; return 1;
    }
    if (lba == 63) {
        cp(b, PCF_VBR, 512); cp(b + 3, "SOMAPC10", 8);
        p16(b + 11, 512); b[13] = (uint8_t)spc; p16(b + 14, 1); b[16] = 2; p16(b + 17, 512); p16(b + 19, n < 65536 ? n : 0); b[21] = 0xF8; p16(b + 22, spf); p16(b + 24, 63); p16(b + 26, cabezas(cil)); p32(b + 28, 63);
        p32(b + 32, n < 65536 ? 0 : n); b[36] = 0x80; b[38] = 0x29; p32(b + 39, serie); cp(b + 43, "SOMA PC    ", 11); cp(b + 54, "FAT16   ", 8);
        return 1;
    }
    if (lba == 64 || lba == 64 + spf) { p32(b, 0xFFFFFFF8u); return 1; }
    if (lba == 64 + 2 * spf) { cp(b, "SOMA PC    ", 11); b[11] = 8; p16(b + 24, 0x21); return 1; }      /* la etiqueta */
    return 0;
}
