/* SOMA_1407_NEOGEO_ENSAMBLADOR: ver neo_ens.h */
#include "neo_ens.h"

enum { S_P = 0, S_M, S_S, S_C, S_V1, S_V2, S_RAM, S_RAMZ, S_N };
static const char *const S_NOM[S_N] = { "p", "m", "s", "c", "v1", "v2", "ram", "ramz" };
#define MB 0x100000u
#define P_FIN ((1u + NENS_BANCOS) * MB)
#define PASADAS_MAX 40
#define NOM_MAX 80
#define LIN_MAX 1024
#define APARTE __attribute__((noinline))    /* lo que gasta pila y no llama a mas texto, fuera del marco de texto(), que se anida */
#define PROF_MAX 16                       /* inclusiones, macros y repeticiones, una dentro de otra */

struct ssim { char *nom; int64_t v; int16_t pas; uint8_t sec, es_dir, cambia; int8_t banco; };   /* pas: en que pasada se definio por ultima vez */
struct marc { char *ruta; uint8_t *d; int n; };                          /* un fuente, en memoria hasta el final */
struct mmed { char *ruta; int n; uint32_t w, h; };                       /* lo que mide un archivo (no cambia entre pasadas) */
struct mac { char *nom; char *par; const char *t; uint32_t n, linea; const char *archivo; int pas; };   /* par: los parametros, separados por comas */
struct fte { const char *archivo; uint32_t linea; const char *macro; const struct fte *padre; int fija; };   /* SOMA_1426_NEOGEO_PASOS: fija, tras la directiva linea: todo lo que siga es de esa linea */
struct mlla { const struct mac *m; const char *arg; uint32_t id; };      /* una llamada: los argumentos, separados por \1 */

struct nens {
    const struct deco_es *es; struct nens_res *r;
    int pasada, ultima, cambio, memoria, cancelado;
    struct ssim *sim; uint32_t sim_cap, sim_n;
    struct marc *arc; uint32_t arc_n; struct mmed *med; uint32_t med_n, med_cap; struct mac *mac; uint32_t mac_n, mac_cap;
    struct sitio { uint32_t pc; uint8_t largo; } *largo; uint32_t largo_cap, sitio;   /* por instruccion con tamano a elegir: si toca el largo (solo crece) y donde estaba */
    uint32_t cur[S_N]; uint32_t curb[NENS_BANCOS]; int banco;   /* donde va cada seccion (P: el mega fijo; los bancos, aparte) */
    int sec; uint8_t *base[S_N];
    char global[NOM_MAX]; uint32_t rs, macro_id; int prof;
    const struct fte *f;
    int hondo, sin, adelante; char falta[NOM_MAX];                               /* la expresion: un simbolo que no existe, o que aun no ha salido en esta pasada */
    int nerr_pas; char *alias[256]; int alias_n;                                 /* SOMA_1409_NEOSCRIPT: los archivos que nombra la directiva linea */
};

/* ================================================================ utiles */
static int min_(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int letra(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_'; }
static int cifra(char c) { return c >= '0' && c <= '9'; }
static int ident(char c) { return letra(c) || cifra(c); }
static const char *sal(const char *s) { while (*s == ' ' || *s == '\t') s++; return s; }
static int igual_i(const char *a, uint32_t n, const char *b) { uint32_t i = 0; for (; i < n; i++) if (!b[i] || min_(a[i]) != b[i]) return 0; return !b[i]; }
/* s empieza por la palabra w (en minusculas)? deja en *r lo que sigue */
static int pal(const char *s, const char *w, const char **r) { uint32_t i = 0; while (w[i] && min_(s[i]) == w[i]) i++; if (w[i] || ident(s[i])) return 0; *r = s + i; return 1; }
static char *copia(const char *s, uint32_t n) { char *d = (char *)deco_alloc(n + 1); if (d) { dmov(d, s, n); d[n] = 0; } return d; }
static void *crece(void *v, uint32_t *cap, uint32_t n, uint32_t tam)     /* sitio para n+1 */
{
    if (n < *cap) return v;
    uint32_t c = *cap ? *cap * 2 : 64; uint8_t *d = (uint8_t *)deco_alloc(c * tam); if (!d) return 0;
    dzero(d, c * tam); if (v) { dmov(d, v, n * tam); deco_free(v); }
    *cap = c; return d;
}
static void donde(struct tx *t, const struct fte *f)
{
    tx_pon(t, f->archivo); tx_pon(t, ", l\303\255nea "); tx_num(t, f->linea);
}
static void error2(struct nens *e, const char *a, const char *b, const char *c)
{
    e->nerr_pas++;
    if (e->r->nerr >= NENS_ERR_MAX) return;
    e->r->nerr++;
    struct tx *t = &e->r->err;
    if (e->f) {
        donde(t, e->f); tx_pon(t, ": ");
    }
    tx_pon(t, a); if (b) tx_pon(t, b); if (c) tx_pon(t, c);
    for (const struct fte *f = e->f; f && f->padre; f = f->padre) if (f->macro) { tx_pon(t, " (macro "); tx_pon(t, f->macro); tx_pon(t, ", llamada en "); donde(t, f->padre); tx_c(t, ')'); break; }
    tx_c(t, '\n');
}
static void error1(struct nens *e, const char *a) { error2(e, a, 0, 0); }

/* ================================================================ simbolos */
static uint32_t hsim(const char *s) { uint32_t h = 2166136261u; while (*s) { h ^= (uint8_t)*s++; h *= 16777619u; } return h; }
static struct ssim *busca(struct nens *e, const char *n)
{
    if (!e->sim_cap) return 0;
    for (uint32_t i = hsim(n) & (e->sim_cap - 1); e->sim[i].nom; i = (i + 1) & (e->sim_cap - 1)) if (dig(e->sim[i].nom, n)) return &e->sim[i];
    return 0;
}
static struct ssim *anade(struct nens *e, const char *n)
{
    if ((e->sim_n + 1) * 2 > e->sim_cap) {
        uint32_t c = e->sim_cap ? e->sim_cap * 2 : 2048; struct ssim *s = (struct ssim *)deco_alloc(c * (uint32_t)sizeof *s);
        if (!s) { e->memoria = 1; return 0; }
        dzero(s, c * (uint32_t)sizeof *s);
        for (uint32_t i = 0; i < e->sim_cap; i++) if (e->sim[i].nom) { uint32_t j = hsim(e->sim[i].nom) & (c - 1); while (s[j].nom) j = (j + 1) & (c - 1); s[j] = e->sim[i]; }
        if (e->sim) deco_free(e->sim);
        e->sim = s; e->sim_cap = c;
    }
    uint32_t i = hsim(n) & (e->sim_cap - 1); while (e->sim[i].nom) i = (i + 1) & (e->sim_cap - 1);
    e->sim[i].nom = copia(n, dl(n)); if (!e->sim[i].nom) { e->memoria = 1; return 0; }
    e->sim_n++; return &e->sim[i];
}
static const char *const FUNCIONES[] = { "banco", "alto", "bajo", "definido", "color", "ancho", "altura", "casillas", "tamano", "existe", 0 };
static const char *const REGISTROS[] = { "d0", "d1", "d2", "d3", "d4", "d5", "d6", "d7", "a0", "a1", "a2", "a3", "a4", "a5", "a6", "a7", "sp", "pc", "sr", "ccr", "usp", 0 };
static const char *const REG_Z[] = { "a", "b", "c", "d", "e", "h", "l", "i", "r", "af", "bc", "de", "hl", "ix", "iy", "sp", "ixh", "ixl", "iyh", "iyl", "nz", "z", "nc", "po", "pe", "p", "m", 0 };
static int en_lista(const char *const *L, const char *s, uint32_t n) { for (int i = 0; L[i]; i++) if (igual_i(s, n, L[i])) return i + 1; return 0; }
/* pone un simbolo: es_dir, si es una direccion (de la seccion actual); cambia: 1 con "set" */
static void define(struct nens *e, const char *n, int64_t v, int es_dir, int cambia)
{
    uint32_t l = dl(n);
    if (en_lista(REGISTROS, n, l)) { error2(e, n, " es un registro: no puede ser el nombre de una etiqueta", 0); return; }
    if (en_lista(FUNCIONES, n, l)) { error2(e, n, " es una funci\303\263n del ensamblador: usa otro nombre", 0); return; }
    if ((e->sec == S_M || e->sec == S_RAMZ) && en_lista(REG_Z, n, l)) { error2(e, n, " es un registro o una condici\303\263n del Z80: usa otro nombre", 0); return; }
    struct ssim *s = busca(e, n);
    int nuevo = !s;
    if (!s && !(s = anade(e, n))) return;
    if (s->pas == e->pasada && !(cambia && s->cambia)) { error2(e, "la etiqueta ", n, " ya existe en otro sitio"); return; }
    if ((nuevo || s->v != v) && !cambia) e->cambio = 1;
    s->v = v; s->pas = (int16_t)e->pasada; s->cambia = (uint8_t)cambia; s->es_dir = (uint8_t)es_dir; s->sec = (uint8_t)e->sec;
    s->banco = (int8_t)(e->sec == S_P ? e->banco : -1);
}
/* el nombre completo de un simbolo que empieza en s (".x" es local de la ultima etiqueta). Avanza; 0 bien */
static int nombre(struct nens *e, const char **ps, char *o)
{
    const char *s = *ps; uint32_t k = 0;
    if (*s == '.') { if (!letra(s[1])) return -1; while (e->global[k]) { o[k] = e->global[k]; k++; } o[k++] = '.'; s++; }
    if (!letra(*s)) return -1;
    while (ident(*s)) { if (k + 1 >= NOM_MAX) return -1; o[k++] = *s++; }
    o[k] = 0; *ps = s; return 0;
}

/* ================================================================ archivos */
static int cadena_(const char **ps, char *o, uint32_t cap)               /* "texto" con \n \" \\ */
{
    const char *s = sal(*ps); if (*s != '"') return -1;
    uint32_t k = 0; s++;
    while (*s && *s != '"') { char c = *s++; if (c == '\\' && *s) { c = *s++; if (c == 'n') c = '\n'; else if (c == '0') c = 0; } if (k + 1 >= cap) return -1; o[k++] = c; }
    if (*s != '"') return -1;
    o[k] = 0; *ps = s + 1; return (int)k;
}
static int ruta_(struct nens *e, const char **ps, char *o, uint32_t cap)
{
    int k = cadena_(ps, o, cap);
    if (k < 1) { error1(e, "falta el archivo entre comillas (\"graficos/heroe.png\")"); return -1; }
    int mala = o[0] == '/'; for (int i = 0; i < k; i++) if ((o[i] == '.' && o[i + 1] == '.') || o[i] == '\\' || !o[i]) mala = 1;
    if (mala) { error1(e, "la ruta tiene que ser de dentro de la carpeta del proyecto, con / y sin .."); return -1; }
    return 0;
}
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
/* lo que mide un archivo (y, si es un PNG, su imagen). Se lee una vez: en las demas pasadas, de memoria */
static const struct mmed *mide(struct nens *e, const char *ruta)
{
    for (uint32_t i = 0; i < e->med_n; i++) if (dig(e->med[i].ruta, ruta)) return &e->med[i];
    uint8_t *d = 0, cab[24]; int n, k; uint32_t tot = 0;
    if (e->es->trozo) { k = e->es->trozo(e->es->ctx, ruta, 0, cab, sizeof cab, &tot); n = k < 0 || tot > 0x7FFFFFFFu ? -1 : (int)tot; }   /* SOMA_1408 */
    else { n = e->es->lee(e->es->ctx, ruta, &d); k = n < 24 ? n : 24; if (n >= 0) { dmov(cab, d, (uint32_t)k); deco_free(d); } }
    if (n < 0) { error2(e, "no encuentro el archivo ", ruta, 0); return 0; }
    struct mmed *v = (struct mmed *)crece(e->med, &e->med_cap, e->med_n, sizeof *v); if (!v) { e->memoria = 1; return 0; }
    e->med = v; v += e->med_n; v->n = n; v->w = v->h = 0;
    if (k == 24 && cab[0] == 0x89 && cab[1] == 'P' && cab[2] == 'N' && cab[3] == 'G') { v->w = be32(cab + 16); v->h = be32(cab + 20); }
    v->ruta = copia(ruta, dl(ruta)); if (!v->ruta) { e->memoria = 1; return 0; }
    e->med_n++; return v;
}
static const struct mmed *mide_png(struct nens *e, const char *ruta)
{
    const struct mmed *m = mide(e, ruta);
    if (m && (!m->w || !m->h || m->w > 16384 || m->h > 16384)) { error2(e, ruta, " no es un PNG (o mide demasiado)", 0); return 0; }
    return m;
}

/* ================================================================ donde se escribe */
static uint32_t *cursor(struct nens *e) { return e->sec == S_P && e->banco >= 0 ? &e->curb[e->banco] : &e->cur[e->sec]; }
static uint32_t tope(const struct nens *e)
{
    switch (e->sec) { case S_P: return MB; case S_M: return 4u * MB; case S_S: return 512u << 10; case S_C: return 128u * MB; case S_V1: case S_V2: return 16u * MB; case S_RAM: return 0xF300u; default: return 0x800u; }
}
static uint32_t unidad(int sec) { return sec == S_C ? 128 : sec == S_S ? 32 : sec == S_V1 || sec == S_V2 ? 256 : 1; }
static uint32_t origen(const struct nens *e) { return e->sec == S_P ? (e->banco >= 0 ? 0x200000u : 0) : e->sec == S_RAM ? 0x100000u : e->sec == S_RAMZ ? 0xF800u : 0; }
/* lo que vale una etiqueta puesta aqui: la direccion o, en las ROM de graficos y voces, el numero de casilla o de pagina de 256 bytes */
static int64_t aqui(struct nens *e) { return (int64_t)origen(e) + *cursor(e) / unidad(e->sec); }
static void lleno(struct nens *e)
{
    static const char *const Q[S_N] = { "el mega fijo del programa est\303\241 lleno (1 MB): pasa datos o c\303\263digo a un banco, con \"seccion banco 0\"",
        "la ROM del Z80 est\303\241 llena (4 MB)", "la ROM de la capa fija est\303\241 llena (512 KB)", "la ROM de gr\303\241ficos est\303\241 llena (128 MB, el m\303\241ximo de la consola)",
        "la ROM de voces V1 est\303\241 llena (16 MB)", "la ROM de voces V2 est\303\241 llena (16 MB)",
        "la memoria de trabajo est\303\241 llena: el juego tiene 62208 bytes, de $100000 a $10F2FF (el resto es de la BIOS)", "la memoria del Z80 est\303\241 llena (2 KB)" };
    if (e->sec == S_P && e->banco >= 0) { char n[2] = { (char)('0' + e->banco), 0 }; error2(e, "el banco ", n, " est\303\241 lleno (1 MB)"); }
    else error1(e, Q[e->sec]);
}
/* reserva n bytes en la seccion; donde se escriben, o 0 (pasadas de medir, RAM o error) */
static uint8_t *hueco(struct nens *e, uint32_t n)
{
    uint32_t *c = cursor(e), o = *c;
    if (n > tope(e) || o > tope(e) - n) { lleno(e); *c = tope(e); return 0; }
    *c = o + n;
    if (!e->ultima || !e->base[e->sec]) return 0;
    return e->base[e->sec] + (e->sec == S_P && e->banco >= 0 ? (1u + (uint32_t)e->banco) * MB : 0) + o;
}
static int de_rom(struct nens *e)
{
    if (e->sec == S_RAM || e->sec == S_RAMZ) { error1(e, "en la memoria (seccion ram) solo se puede reservar sitio, con ds.b, ds.w o ds.l"); return 0; }
    return 1;
}
static void valor(struct nens *e, int64_t v, int ancho)                    /* un dato de 1, 2 o 4 bytes, en el orden del procesador */
{
    if (e->ultima && !e->sin) {
        static const char *const Q[3] = { "el valor no cabe en un byte", "el valor no cabe en una palabra de 16 bits", "el valor no cabe en 32 bits" };
        int64_t t = (int64_t)1 << (ancho * 8);
        if (v < -(t / 2) || v >= t) { struct tx x; dzero(&x, sizeof x); tx_num(&x, v); error2(e, Q[ancho == 1 ? 0 : ancho == 2 ? 1 : 2], ": ", x.d); tx_libera(&x); }
    }
    uint8_t *d = hueco(e, (uint32_t)ancho); if (!d) return;
    int big = e->sec != S_M;
    for (int i = 0; i < ancho; i++) d[i] = (uint8_t)(v >> (8 * (big ? ancho - 1 - i : i)));
}

/* ================================================================ expresiones */
static int64_t e_nivel(struct nens *e, const char **ps, int n, int *mal);
static int64_t e_uno_(struct nens *e, const char **ps, int *mal);
static int64_t e_uno(struct nens *e, const char **ps, int *mal)            /* con tope: en el proceso aislado la pila es corta */
{
    if (e->hondo >= 14) { *mal = 1; return 0; }
    e->hondo++; int64_t v = e_uno_(e, ps, mal); e->hondo--;
    return v;
}
static int64_t e_uno_(struct nens *e, const char **ps, int *mal)
{
    const char *s = sal(*ps); int64_t v = 0;
    if (*s == '-') { s++; v = -e_uno(e, &s, mal); *ps = s; return v; }
    if (*s == '+') { s++; v = e_uno(e, &s, mal); *ps = s; return v; }
    if (*s == '~') { s++; v = ~e_uno(e, &s, mal); *ps = s; return v; }
    if (*s == '!') { s++; v = !e_uno(e, &s, mal); *ps = s; return v; }
    if (*s == '(') { s++; v = e_nivel(e, &s, 0, mal); s = sal(s); if (*s != ')') { *mal = 1; return 0; } *ps = s + 1; return v; }
    if (*s == '*') { *ps = s + 1; return aqui(e); }
    if (*s == '\'') {                                                       /* 'A' o 'ABCD' */
        int k = 0; s++;
        while (*s && *s != '\'' && k < 4) { v = v << 8 | (uint8_t)*s++; k++; }
        if (*s != '\'' || !k) { *mal = 1; return 0; }
        *ps = s + 1; return v;
    }
    int hex_ = 0;
    if (*s == '$') { hex_ = 1; s++; } else if (*s == '0' && min_(s[1]) == 'x') { hex_ = 1; s += 2; }
    if (hex_) {
        int k = 0; for (;; s++) { int c = min_(*s); if (c == '_' && k) continue; int h = cifra((char)c) ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; if (h < 0) break; v = v << 4 | h; k++; }
        if (!k || k > 8 || ident(*s)) { *mal = 1; return 0; }
        *ps = s; return v;
    }
    if (*s == '%' || (*s == '0' && min_(s[1]) == 'b')) {
        int k = 0; for (s += *s == '%' ? 1 : 2; *s == '0' || *s == '1' || (*s == '_' && k); s++) { if (*s == '_') continue; v = v << 1 | (*s - '0'); k++; }
        if (!k || k > 32 || ident(*s)) { *mal = 1; return 0; }
        *ps = s; return v;
    }
    if (cifra(*s)) {
        int k = 0; for (; cifra(*s) || *s == '_'; s++) { if (*s == '_') continue; v = v * 10 + (*s - '0'); if (++k > 12) { *mal = 1; return 0; } }
        if (ident(*s)) { *mal = 1; return 0; }
        *ps = s; return v;
    }
    char n[NOM_MAX];
    const char *q = s;
    if (nombre(e, &s, n)) { *mal = 1; return 0; }
    int fn = *q != '.' && *s == '(' ? en_lista(FUNCIONES, n, dl(n)) : 0;
    if (fn) {
        s++;
        if (fn >= 6) {                                                     /* ancho, altura, casillas, tamano, existe("archivo") */
            char ru[128]; if (ruta_(e, &s, ru, sizeof ru)) { *mal = 2; return 0; }
            s = sal(s); if (*s != ')') { *mal = 1; return 0; }
            *ps = s + 1;
            if (fn == 10) { uint8_t *d = 0; int k = e->es->lee(e->es->ctx, ru, &d); if (k >= 0) deco_free(d); return k >= 0; }
            const struct mmed *m = fn == 9 ? mide(e, ru) : mide_png(e, ru); if (!m) { *mal = 2; return 0; }
            return fn == 6 ? m->w : fn == 7 ? m->h : fn == 8 ? (int64_t)((m->w + 15) / 16) * ((m->h + 15) / 16) : m->n;
        }
        if (fn == 1 || fn == 4) {                                          /* banco(etiqueta), definido(simbolo) */
            char x[NOM_MAX]; s = sal(s); if (nombre(e, &s, x)) { *mal = 1; return 0; }
            s = sal(s); if (*s != ')') { *mal = 1; return 0; }
            *ps = s + 1; struct ssim *y = busca(e, x);
            if (fn == 4) return y && y->pas == e->pasada;
            if (!y) { if (!e->sin) dcp(e->falta, x, sizeof e->falta); e->sin++; e->adelante = 1; return 0; }
            if (y->pas != e->pasada) e->adelante = 1;
            if (e->ultima && y->banco < 0) { error2(e, "banco(): ", x, " no est\303\241 en ning\303\272n banco"); *mal = 2; return 0; }
            return y->banco < 0 ? 0 : y->banco;
        }
        v = e_nivel(e, &s, 0, mal);
        if (fn == 5) {                                                      /* color(r,g,b), de 0 a 31 */
            int64_t c[3] = { v, 0, 0 };
            for (int i = 1; i < 3; i++) { s = sal(s); if (*s != ',') { *mal = 1; return 0; } s++; c[i] = e_nivel(e, &s, 0, mal); }
            for (int i = 0; i < 3; i++) if (!*mal && (c[i] < 0 || c[i] > 31)) { error1(e, "color(rojo, verde, azul): cada uno va de 0 a 31"); *mal = 2; return 0; }
            v = (c[0] & 1) << 14 | (c[1] & 1) << 13 | (c[2] & 1) << 12 | (c[0] >> 1) << 8 | (c[1] >> 1) << 4 | c[2] >> 1;
        } else v = fn == 2 ? (v >> 16) & 0xFFFF : v & 0xFFFF;
        s = sal(s); if (*s != ')') { *mal = 1; return 0; }
        *ps = s + 1; return v;
    }
    *ps = s;
    struct ssim *y = busca(e, n);
    if (!y || (e->ultima && y->pas != e->pasada && y->pas != e->pasada - 1)) { if (!e->sin) dcp(e->falta, n, sizeof e->falta); e->sin++; e->adelante = 1; return 0; }
    if (y->pas != e->pasada) e->adelante = 1;
    return y->v;
}
static int64_t e_nivel(struct nens *e, const char **ps, int n, int *mal)
{
    static const struct { const char *o; int n; } OP[] = { { "||", 0 }, { "&&", 1 }, { "==", 5 }, { "!=", 5 }, { "<<", 7 }, { ">>", 7 }, { "<=", 6 }, { ">=", 6 }, { "|", 2 }, { "^", 3 }, { "&", 4 },
        { "=", 5 }, { "<", 6 }, { ">", 6 }, { "+", 8 }, { "-", 8 }, { "*", 9 }, { "/", 9 }, { "%", 9 } };
    if (n > 9) return e_uno(e, ps, mal);
    int64_t a = e_nivel(e, ps, n + 1, mal);
    while (!*mal) {
        const char *s = sal(*ps); int k = -1;
        for (int i = 0; i < (int)(sizeof OP / sizeof OP[0]); i++) if (s[0] == OP[i].o[0] && (!OP[i].o[1] || s[1] == OP[i].o[1])) { k = i; break; }
        if (k < 0 || OP[k].n != n) break;
        s += dl(OP[k].o);
        int64_t b = e_nivel(e, &s, n + 1, mal); *ps = s;
        if (*mal) return 0;
        switch (k) {
        case 0: a = a || b; break; case 1: a = a && b; break; case 2: case 11: a = a == b; break; case 3: a = a != b; break;
        case 4: a = b < 0 || b > 62 ? 0 : (int64_t)((uint64_t)a << b); break; case 5: a = b < 0 || b > 62 ? 0 : a >> b; break;
        case 6: a = a <= b; break; case 7: a = a >= b; break; case 8: a |= b; break; case 9: a ^= b; break; case 10: a &= b; break; case 12: a = a < b; break; case 13: a = a > b; break;
        case 14: a = (int64_t)((uint64_t)a + (uint64_t)b); break; case 15: a = (int64_t)((uint64_t)a - (uint64_t)b); break; case 16: a = (int64_t)((uint64_t)a * (uint64_t)b); break;
        default:
            if (!b) { if (e->sin) { a = 0; break; } error1(e, "divisi\303\263n entre cero"); *mal = 2; return 0; }
            a = b == -1 ? (k == 17 ? (int64_t)(0 - (uint64_t)a) : 0) : k == 17 ? a / b : a % b; break;
        }
    }
    return a;
}
/* una expresion. 0 bien; -1: no se entiende (el error, dicho). Lo que falte por saber queda en e->sin y e->adelante */
static int expr_(struct nens *e, const char **ps, int64_t *v)
{
    int mal = 0; e->sin = 0; e->adelante = 0; e->hondo = 0;
    const char *ini = sal(*ps);
    *v = e_nivel(e, ps, 0, &mal);
    if (mal == 1) { error2(e, "no entiendo este valor: ", *ini ? ini : "(no hay nada)", 0); return -1; }
    if (mal) return -1;
    if (e->ultima && e->sin) { error2(e, "no existe ", e->falta, ": \302\277est\303\241 bien escrito?"); return -1; }
    return 0;
}
/* un valor que decide el tamano de algo: tiene que saberse ya */
static int fijo(struct nens *e, const char **ps, int64_t *v)
{
    if (expr_(e, ps, v)) return -1;
    if (e->sin || e->adelante) { if (e->sin) error2(e, "aqu\303\255 hace falta un valor ya conocido, y ", e->falta, " no lo es: def\303\255nelo antes"); else error1(e, "aqu\303\255 hace falta un valor ya conocido: define antes lo que usa"); return -1; }
    return 0;
}
static int fin(struct nens *e, const char *s) { s = sal(s); if (!*s) return 0; error2(e, "sobra esto al final de la l\303\255nea: ", s, 0); return -1; }

/* ================================================================ graficos */
uint16_t nens_color(uint32_t c)
{
    uint32_t r = ((c >> 16 & 255) * 31 + 127) / 255, g = ((c >> 8 & 255) * 31 + 127) / 255, b = ((c & 255) * 31 + 127) / 255;
    return (uint16_t)((r & 1) << 14 | (g & 1) << 13 | (b & 1) << 12 | (r >> 1) << 8 | (g >> 1) << 4 | b >> 1);
}
static int transparente(uint32_t c) { return (c >> 24) < 128 || (c & 0xFFFFFF) == 0xFF00FF; }
/* los colores de un PNG, por orden de aparicion (el 0, el transparente). Cuantos hay con el 0, o -1 */
static int paleta(struct nens *e, const char *ruta, uint32_t *col, uint32_t **px, uint32_t *w, uint32_t *h)
{
    uint8_t *d = 0; int n = e->es->lee(e->es->ctx, ruta, &d);
    if (n < 0) { error2(e, "no encuentro el archivo ", ruta, 0); return -1; }
    const char *pe = 0; uint32_t *p = deco_png_lee(d, (uint32_t)n, w, h, &pe); deco_free(d);
    if (!p) { error2(e, ruta, ": ", pe ? pe : "no es un PNG que sepa leer"); return -1; }
    int k = 1, mas = 0; uint32_t ant = 0; int hay = 0;
    for (uint32_t i = 0; i < *w * *h; i++) {
        uint32_t c = p[i]; if (transparente(c)) continue;
        c |= 0xFF000000u; if (hay && c == ant) continue;
        int j = 1; while (j < k && col[j] != c) j++;
        ant = c; hay = 1;
        if (j < k) continue;
        if (k < 256) col[k++] = c; else mas = 1;
    }
    if (k > 16 || mas) {
        struct tx t; dzero(&t, sizeof t); tx_pon(&t, " tiene "); if (mas) tx_pon(&t, "m\303\241s de "); tx_num(&t, k - 1); tx_pon(&t, " colores y en una paleta caben 15 y el transparente: qu\303\255tale colores o p\303\241rtelo");
        error2(e, ruta, t.d, 0); tx_libera(&t); deco_free(p); return -1;
    }
    col[0] = 0; for (int j = k; j < 16; j++) col[j] = 0;
    if (px) *px = p; else deco_free(p);
    return k;
}
static APARTE void incpal(struct nens *e, const char *r)
{
    char ru[128]; if (ruta_(e, &r, ru, sizeof ru) || fin(e, r) || !de_rom(e)) return;
    if (*cursor(e) & 1) { error1(e, "la paleta tiene que empezar en una direcci\303\263n par: pon \"even\" delante"); return; }
    if (!mide_png(e, ru)) return;
    uint32_t col[256], w, h; int k = e->ultima ? paleta(e, ru, col, 0, &w, &h) : 0;
    e->sin = 0;
    for (int i = 0; i < 16; i++) valor(e, !e->ultima || k < 0 ? 0 : i == 0 ? 0x8000 : i < k ? nens_color(col[i]) : 0, 2);
}
static APARTE void incpng(struct nens *e, const char *r)
{
    char ru[128], rp[128]; rp[0] = 0; if (ruta_(e, &r, ru, sizeof ru)) return;
    int fmt = e->sec == S_S ? TEJA_NEOFIX : e->sec == S_C ? TEJA_NEOSPR : -1, columnas = 0; const char *q;
    for (;;) {
        r = sal(r); if (!*r) break;
        if (*r != ',') { fin(e, r); return; }
        r = sal(r + 1);
        if (pal(r, "neospr", &q)) fmt = TEJA_NEOSPR; else if (pal(r, "neofix", &q)) fmt = TEJA_NEOFIX; else if (pal(r, "columnas", &q)) columnas = 1; else if (pal(r, "filas", &q)) columnas = 0;
        else if (pal(r, "paleta", &q)) { if (ruta_(e, &q, rp, sizeof rp)) return; }
        else { error2(e, "incpng: no conozco ", r, " (valen filas, columnas y paleta \"otro.png\")"); return; }
        r = q;
    }
    if (fmt < 0) { error1(e, "incpng va en la secci\303\263n c (sprites) o en la s (capa fija); en otra, di neospr o neofix"); return; }
    if (!de_rom(e)) return;
    uint32_t L = (uint32_t)teja_lado(fmt), tb = teja_bytes(fmt), w, h;
    const struct mmed *m = mide_png(e, ru); if (!m) return;
    w = m->w; h = m->h;
    if (w % L || h % L) { error2(e, ru, L == 16 ? ": el ancho y el alto tienen que ser m\303\272ltiplos de 16" : ": el ancho y el alto tienen que ser m\303\272ltiplos de 8", 0); return; }
    uint32_t tw = w / L, th = h / L;
    uint8_t *o = hueco(e, tw * th * tb); if (!o) return;
    uint32_t col[256], c2[256], *px = 0, w2, h2; int k = paleta(e, ru, c2, &px, &w, &h);
    if (k < 0) return;
    if (rp[0]) { k = paleta(e, rp, col, 0, &w2, &h2); if (k < 0) { deco_free(px); return; } } else dmov(col, c2, sizeof col);
    for (uint32_t t = 0; t < tw * th; t++) {
        uint32_t x0 = (columnas ? t / th : t % tw) * L, y0 = (columnas ? t % th : t / tw) * L; uint8_t idx[256];
        for (uint32_t y = 0; y < L; y++) for (uint32_t x = 0; x < L; x++) {
            uint32_t c = px[(y0 + y) * w + x0 + x]; int j = 0;
            if (!transparente(c)) { c |= 0xFF000000u; j = 1; while (j < k && col[j] != c) j++; if (j == k) { error2(e, ru, " tiene un color que no est\303\241 en la paleta de ", rp); deco_free(px); return; } }
            idx[y * L + x] = (uint8_t)j;
        }
        teja_pon(fmt, idx, o + t * tb);
    }
    deco_free(px);
}
static APARTE void incbin(struct nens *e, const char *r)
{
    char ru[128]; if (ruta_(e, &r, ru, sizeof ru) || !de_rom(e)) return;
    int64_t des = 0, n = -1;
    r = sal(r); if (*r == ',') { r++; if (fijo(e, &r, &des)) return; r = sal(r); if (*r == ',') { r++; if (fijo(e, &r, &n)) return; } }
    if (fin(e, r)) return;
    const struct mmed *m = mide(e, ru); if (!m) return;
    if (n < 0) n = m->n - des;
    if (des < 0 || n < 0 || des + n > m->n) { error2(e, "incbin: ", ru, " es m\303\241s corto que eso"); return; }
    uint8_t *o = hueco(e, (uint32_t)n); if (!o || !n) return;
    if (e->es->trozo) {                                                    /* SOMA_1408: directo a su sitio, sin otra copia en memoria */
        for (uint32_t h = 0; h < (uint32_t)n; ) {
            uint32_t tot = 0; int k = e->es->trozo(e->es->ctx, ru, (uint32_t)des + h, o + h, (uint32_t)n - h, &tot);
            if (k <= 0 || tot != (uint32_t)m->n) { error2(e, ru, " ha cambiado mientras se montaba", 0); return; }
            h += (uint32_t)k;
        }
        return;
    }
    uint8_t *d = 0; int k = e->es->lee(e->es->ctx, ru, &d);
    if (k != m->n) { if (k >= 0) deco_free(d); error2(e, ru, " ha cambiado mientras se montaba", 0); return; }
    dmov(o, d + des, (uint32_t)n); deco_free(d);
}

/* ================================================================ el 68000 */
/* el registro que hay en s (dN, aN, sp): 1 + 0..15, o 0; en *n, lo que ocupa */
static int reg68(const char *s, int *n)
{
    if (min_(s[0]) == 's' && min_(s[1]) == 'p' && !ident(s[2])) { *n = 2; return 16; }
    int c = min_(s[0]); if ((c != 'd' && c != 'a') || s[1] < '0' || s[1] > '7' || ident(s[2])) return 0;
    *n = 2; return 1 + (c == 'a' ? 8 : 0) + s[1] - '0';
}
static int lista68(const char *s)                                          /* d0-d3/a2: 1 si es una lista de registros */
{
    int k, varios = 0;
    for (;;) { if (!reg68(s, &k)) return 0; s += k; if (*s == '-') { varios = 1; s++; if (!reg68(s, &k)) return 0; s += k; } if (!*s) return varios; if (*s != '/') return 0; varios = 1; s++; }
}
enum { K_D = 1, K_A, K_IND, K_POS, K_PRE, K_MEM, K_IMM, K_SR, K_CCR, K_USP, K_LISTA, K_DIR };   /* K_DIR: una direccion sola */
struct op68 { int k; char t[64]; int64_t v; int fuerza, adelante; };                 /* t: como lo quiere m68_ensambla. K_DIR: v, y fuerza 1 .w, 2 .l */
static void pon_t(char *o, const char *a, const int64_t *v, const char *b)
{
    struct tx t; dzero(&t, sizeof t); tx_pon(&t, a); if (v) tx_num(&t, (int32_t)*v); tx_pon(&t, b); dcp(o, t.d ? t.d : "", 64); tx_libera(&t);
}
/* lo de dentro de los parentesis: "a0", "a0,d1.w", "pc", "pc,d0"... -> ")" al final y con .w si el indice no dice. 0 bien */
static int indice68(const char *s, char *o, int *k)
{
    int n, r = reg68(s, &n); uint32_t j = 0; const char *q;
    if (r > 8) { dcp(o, "(a0", 32); o[2] = (char)('0' + (r - 1) % 8); j = 3; s += n; } else if (pal(s, "pc", &q)) { dcp(o, "(pc", 32); j = 3; s = q; } else return -1;
    s = sal(s);
    *k = K_IND;
    if (*s == ',') {
        s = sal(s + 1); r = reg68(s, &n); if (!r) return -1;
        o[j++] = ','; o[j++] = r > 8 ? 'a' : 'd'; o[j++] = (char)('0' + (r - 1) % 8); s += n;
        o[j++] = '.'; if (*s == '.') { char c = (char)min_(s[1]); if (c != 'w' && c != 'l') return -1; o[j++] = c; s += 2; } else o[j++] = 'w';
        *k = K_MEM; s = sal(s);
    }
    if (*s) return -1;
    o[j++] = ')'; o[j] = 0; return 0;
}
/* un operando. 0 bien; -1 con el error dicho */
static int oper68(struct nens *e, char *s, struct op68 *o)
{
    int n; const char *q; dzero(o, sizeof *o);
    { char *f = s + dl(s); while (f > s && (f[-1] == ' ' || f[-1] == '\t')) *--f = 0; }
    int r = reg68(s, &n);
    if (r && !s[n]) { o->k = r > 8 ? K_A : K_D; o->t[0] = r > 8 ? 'a' : 'd'; o->t[1] = (char)('0' + (r - 1) % 8); o->t[2] = 0; return 0; }
    if (pal(s, "sr", &q) && !*q) { o->k = K_SR; dcp(o->t, "sr", 8); return 0; }
    if (pal(s, "ccr", &q) && !*q) { o->k = K_CCR; dcp(o->t, "ccr", 8); return 0; }
    if (pal(s, "usp", &q) && !*q) { o->k = K_USP; dcp(o->t, "usp", 8); return 0; }
    if (lista68(s)) { o->k = K_LISTA; char t[64]; uint32_t j = 0; for (const char *p = s; *p && j < 60; ) { int z = reg68(p, &n); if (z) { t[j++] = z > 8 ? 'a' : 'd'; t[j++] = (char)('0' + (z - 1) % 8); p += n; } else t[j++] = *p++; } t[j] = 0; dcp(o->t, t, 64); return 0; }
    if (*s == '#') { q = s + 1; if (expr_(e, &q, &o->v) || fin(e, q)) return -1; o->k = K_IMM; pon_t(o->t, "#", &o->v, ""); return 0; }
    if (*s == '-' && *sal(s + 1) == '(') {
        const char *p = sal(sal(s + 1) + 1); r = reg68(p, &n);
        if (r > 8 && *sal(p + n) == ')' && !*sal(sal(p + n) + 1)) { o->k = K_PRE; dcp(o->t, "-(a0)", 8); o->t[3] = (char)('0' + (r - 1) % 8); return 0; }
    }
    if (*s == '(') {                                                       /* (a0), (a0)+, (8,a0), (tabla,pc,d0.w)... o el principio de una expresion */
        int prof = 0; char *c = s; for (; *c; c++) { if (*c == '(') prof++; else if (*c == ')' && !--prof) break; }
        if (!*c) { error1(e, "falta cerrar un par\303\251ntesis"); return -1; }
        const char *tras = sal(c + 1);
        if (!*tras || (*tras == '+' && !*sal(tras + 1))) {
            *c = 0; char *in = s + 1; char ix[32]; int k;
            if (!indice68(sal(in), ix, &k)) {
                int pc = ix[1] == 'p';
                if (k == K_MEM || pc) { if (*tras || pc) { error1(e, "con (pc) hay que decir la etiqueta: tabla(pc)"); return -1; } o->k = K_MEM; int64_t z = 0; pon_t(o->t, "", &z, ix); return 0; }
                o->k = *tras ? K_POS : K_IND; pon_t(o->t, ix, 0, *tras ? "+" : ""); return 0;
            }
            prof = 0; char *co = in; for (; *co; co++) { if (*co == '(') prof++; else if (*co == ')') prof--; else if (*co == ',' && !prof) break; }
            if (*co == ',' && !*tras && !indice68(sal(co + 1), ix, &k)) {
                *co = 0; q = in; if (expr_(e, &q, &o->v) || fin(e, q)) return -1;
                o->k = K_MEM; pon_t(o->t, "", &o->v, ix); return 0;
            }
            *c = ')';
        }
    }
    q = s; if (expr_(e, &q, &o->v)) return -1;
    q = sal(q);
    if (!*q) { o->k = K_DIR; o->adelante = e->adelante; return 0; }
    if (*q == '.' && !ident(q[2]) && (min_(q[1]) == 'w' || min_(q[1]) == 'l') && !*sal(q + 2)) { o->k = K_DIR; o->fuerza = min_(q[1]) == 'w' ? 1 : 2; return 0; }
    if (*q == '(') {
        char in[64]; uint32_t j = 0; q = sal(q + 1); while (*q && *q != ')' && j < 60) in[j++] = *q++;
        in[j] = 0; char ix[32]; int k;
        if (*q == ')' && !*sal(q + 1) && !indice68(in, ix, &k)) { o->k = K_MEM; pon_t(o->t, "", &o->v, ix); return 0; }
    }
    error2(e, "no entiendo este operando: ", s, 0); return -1;
}
/* una instruccion con dos tamanos posibles. Un salto corto llega de -128 a 127: lejos, si no llega. La distancia a una etiqueta que aun no ha
 * salido en esta pasada se mide con las direcciones de la pasada anterior, las dos de la misma */
static struct sitio *este_sitio(struct nens *e)
{
    uint32_t i = e->sitio++;
    if (i >= e->largo_cap) { struct sitio *v = (struct sitio *)crece(e->largo, &e->largo_cap, e->largo_cap, sizeof *v); if (!v) { e->memoria = 1; static struct sitio nada; return &nada; } e->largo = v; }
    return &e->largo[i];
}
static int elige(struct nens *e, struct sitio *z, int hace_falta)
{
    if (hace_falta && !z->largo) { if (e->ultima) return 1; z->largo = 1; e->cambio = 1; }
    return z->largo;
}
static const char *const CC_[] = { "t", "f", "hi", "ls", "cc", "cs", "ne", "eq", "vc", "vs", "pl", "mi", "ge", "lt", "gt", "le", "hs", "lo", "ra", 0 };
static const char *const MNEM[] = { "abcd", "add", "adda", "addi", "addq", "addx", "and", "andi", "asl", "asr", "bchg", "bclr", "bset", "bsr", "btst", "chk", "clr", "cmp", "cmpa", "cmpi", "cmpm", "divs", "divu", "eor",
    "eori", "exg", "ext", "illegal", "jmp", "jsr", "lea", "link", "lsl", "lsr", "move", "movea", "movem", "movep", "moveq", "muls", "mulu", "nbcd", "neg", "negx", "nop", "not", "or", "ori", "pea", "reset", "rol", "ror",
    "roxl", "roxr", "rte", "rtr", "rts", "sbcd", "stop", "sub", "suba", "subi", "subq", "subx", "swap", "tas", "trap", "trapv", "tst", "unlk", 0 };
static int no_sim(void *c, const char *n, int32_t *v) { (void)c; (void)n; (void)v; return -1; }
static int cc_de(const char *m, uint32_t n, char *o)                       /* la condicion, con el nombre que usa m68_ensambla */
{
    int k = en_lista(CC_, m, n); if (!k) return 0;
    dcp(o, k == 17 ? "cc" : k == 18 ? "cs" : k == 19 ? "ra" : CC_[k - 1], 4); return 1;
}
static void anota_linea(struct nens *e, uint32_t dir, const char *txt)
{
    if (!e->ultima) return;
    e->r->instrucciones++;
    if (txt && e->sec == S_P) {                                           /* SOMA_1426_NEOGEO_PASOS: el listado, para ver la instruccion al ir paso a paso */
        struct tx *q = &e->r->lis; tx_hex(q, dir, 6); tx_c(q, ' '); int esp = 0, n = 0; for (const char *p = txt; *p && *p != ';' && *p != '\n' && n < 72; p++) { if (*p == ' ' || *p == '\t') { esp = n > 0; continue; } if (esp) { tx_c(q, ' '); esp = 0; n++; } tx_c(q, *p); n++; } tx_c(q, '\n');
    }
    struct tx *t = &e->r->lin; const struct fte *f = e->f; while (f->macro && f->padre) f = f->padre;   /* la linea de quien llamo a la macro */
    tx_pon(t, S_NOM[e->sec]); if (e->sec == S_P && e->banco >= 0) tx_num(t, e->banco); tx_c(t, ' '); tx_hex(t, dir, 6); tx_c(t, ' '); tx_pon(t, f->archivo); tx_c(t, ':'); tx_num(t, f->linea); tx_c(t, '\n');
}
/* parte los operandos por las comas de fuera de los parentesis y de las comillas. Cuantos (hasta max), o -1 */
static int parte(const char *p, char (*t)[256], int max)
{
    int n = 0; p = sal(p);
    while (*p) {
        if (n >= max) return -1;
        uint32_t k = 0; int par = 0, com = 0;
        while (*p && (par || com || *p != ',')) { char c = *p++; if (c == '"' && com != 2) com ^= 1; else if (c == '\'' && com != 1) com ^= 2; else if (!com && c == '(') par++; else if (!com && c == ')') par--; if (k + 1 >= 256) return -1; t[n][k++] = c; }
        t[n][k] = 0; n++;
        if (*p == ',') { p = sal(p + 1); if (!*p) return -1; }
    }
    return n;
}
static APARTE void inst68(struct nens *e, const char *s)
{
    char m[12]; uint32_t k = 0; const char *p = s; while (ident(*p) && k + 1 < sizeof m) m[k++] = (char)min_(*p++);
    m[k] = 0;
    char tam = 0; if (*p == '.') { tam = (char)min_(p[1]); p += 2; if (ident(*p) || (tam != 'b' && tam != 'w' && tam != 'l' && tam != 's')) { error1(e, "el tama\303\261o es .b, .w, .l o, en los saltos, .s"); return; } }
    char cc[4]; int salto = 0;                                             /* 1 bcc, 2 dbcc, 3 scc */
    if (ident(*p)) k = 0;
    if (k && !en_lista(MNEM, m, k)) {
        if (m[0] == 'b' && cc_de(m + 1, k - 1, cc) && !dig(cc, "t") && !dig(cc, "f")) salto = 1;
        else if (m[0] == 'd' && m[1] == 'b' && cc_de(m + 2, k - 2, cc)) salto = 2;
        else if (m[0] == 's' && cc_de(m + 1, k - 1, cc) && !dig(cc, "ra")) salto = 3;
        else k = 0;
    }
    if (!k) { char x[40]; uint32_t j = 0; while (ident(s[j]) && j < 39) { x[j] = s[j]; j++; } x[j] = 0; error2(e, "no conozco \"", x[0] ? x : s, "\": no es una instrucci\303\263n, ni una directiva, ni una macro (si es una etiqueta, lleva : detr\303\241s)"); return; }
    if (dig(m, "bsr")) { salto = 1; dcp(cc, "sr", 4); }
    if (*p && *p != ' ' && *p != '\t') { error2(e, "no entiendo: ", s, 0); return; }
    if (!de_rom(e)) return;
    if (*cursor(e) & 1) { error1(e, "la instrucci\303\263n cae en una direcci\303\263n impar: pon \"even\" detr\303\241s de los datos de antes"); return; }
    char t[3][256]; int no = parte(p, t, 3); if (no < 0) { error1(e, "sobran operandos, o falta uno tras la coma"); return; }
    struct op68 o[3]; int sin = 0; dzero(o, sizeof o);
    for (int i = 0; i < no; i++) { e->sin = 0; if (oper68(e, t[i], &o[i])) { (void)hueco(e, 2); return; } sin |= e->sin; }
    uint32_t pc = (uint32_t)aqui(e);
    struct tx l; dzero(&l, sizeof l);
    if (salto == 1 || salto == 2) {
        int d = salto == 1 ? 0 : 1;
        if (no != d + 1 || o[d].k != K_DIR || (salto == 2 && o[0].k != K_D)) { error1(e, salto == 1 ? "el salto lleva una etiqueta: bra bucle" : "dbra lleva un registro de datos y una etiqueta: dbra d7,bucle"); return; }
        int64_t dis = o[d].v - (int64_t)(pc + 2);
        if (salto == 1) {
            if (tam == 'l') { error1(e, "el 68000 no tiene saltos .l: usa jmp o jsr"); return; }
            struct sitio *z = este_sitio(e); int64_t dz = o[d].adelante && z->pc ? o[d].v - (int64_t)z->pc - 2 : dis;
            z->pc = pc;
            int largo = tam == 'w' ? 1 : tam ? 0 : elige(e, z, !sin && (dz < -128 || dz > 127 || dz == 0));
            if (e->ultima && largo && (dis < -32768 || dis > 32767)) { error1(e, "la etiqueta est\303\241 a m\303\241s de 32 KB: salta con jmp (o jsr)"); tx_libera(&l); return; }
            if (e->ultima && !largo && (dis < -128 || dis > 127 || dis == 0)) { error1(e, "la etiqueta est\303\241 demasiado lejos (o es la l\303\255nea siguiente) para un salto .s: qu\303\255tale el .s"); return; }
            if (!e->ultima) { (void)hueco(e, largo ? 4 : 2); return; }
            tx_c(&l, 'b'); tx_pon(&l, cc); tx_pon(&l, largo ? ".w " : ".s ");
        } else { if (!e->ultima) { (void)hueco(e, 4); return; } tx_pon(&l, "db"); tx_pon(&l, cc); tx_c(&l, ' '); tx_pon(&l, o[0].t); tx_c(&l, ','); }
        tx_num(&l, o[d].v);
    } else {
        int d = no - 1, kd = no ? o[d].k : 0, k0 = no ? o[0].k : 0;
        /* las direcciones sueltas: .w si caben (los primeros o los ultimos 32 KB), y si no, .l */
        for (int i = 0; i < no; i++) if (o[i].k == K_DIR) {
            int64_t v = o[i].v & 0xFFFFFFFF; int corta = v < 0x8000 || (v & 0xFFFFFF) >= 0xFF8000;
            int largo = o[i].fuerza ? o[i].fuerza == 2 : elige(e, este_sitio(e), !sin && !corta);
            if (e->ultima && !largo && !corta) { error1(e, "esa direcci\303\263n no cabe en .w: quita el .w"); return; }
            if (!largo) v = (int16_t)v;
            pon_t(o[i].t, "(", &v, largo ? ").l" : ").w"); o[i].k = K_MEM;
        }
        kd = no ? o[d].k : 0; k0 = no ? o[0].k : 0;
        int aritm = dig(m, "add") || dig(m, "sub") || dig(m, "cmp"), logica = dig(m, "and") || dig(m, "or") || dig(m, "eor");
        if (no == 2) {
            if (dig(m, "move") && kd == K_A && k0 != K_USP && k0 != K_SR) dcp(m, "movea", sizeof m);
            else if (aritm && kd == K_A) { m[3] = 'a'; m[4] = 0; }
            else if (dig(m, "cmp") && k0 == K_POS && kd == K_POS) dcp(m, "cmpm", sizeof m);
            else if ((aritm || logica) && k0 == K_IMM && (kd != K_D || dig(m, "eor"))) { uint32_t j = dl(m); m[j] = 'i'; m[j + 1] = 0; }
            if (dig(m, "movep")) for (int i = 0; i < 2; i++) if (o[i].k == K_IND) { char z[64]; pon_t(z, "0", 0, o[i].t); dcp(o[i].t, z, 64); }
        }
        if (no == 1 && k0 == K_D && (dig(m, "asl") || dig(m, "asr") || dig(m, "lsl") || dig(m, "lsr") || dig(m, "rol") || dig(m, "ror") || dig(m, "roxl") || dig(m, "roxr"))) { o[1] = o[0]; dcp(o[0].t, "#1", 8); o[0].k = K_IMM; no = 2; }
        /* el tamano: el que toca siempre, o .w si no se dice */
        static const char *const SIN[] = { "lea", "pea", "jmp", "jsr", "tas", "nbcd", "abcd", "sbcd", "exg", "swap", "moveq", "unlk", "link", "trap", "stop", "nop", "rts", "rte", "rtr", "reset", "illegal", "trapv", 0 };
        static const char *const BITS[] = { "btst", "bchg", "bclr", "bset", 0 };
        char ts = tam;
        if (salto == 3 || en_lista(SIN, m, dl(m))) {
            char bien = dig(m, "exg") || dig(m, "lea") || dig(m, "pea") || dig(m, "moveq") ? 'l' : dig(m, "swap") || dig(m, "link") ? 'w' : salto == 3 || dig(m, "tas") || dig(m, "nbcd") || dig(m, "abcd") || dig(m, "sbcd") ? 'b' : 0;
            if (tam && tam != bien) { error2(e, m, " no lleva ese tama\303\261o", 0); return; }
            ts = 0;
        } else if (en_lista(BITS, m, dl(m))) {
            ts = kd == K_D ? 'l' : 'b'; if (tam && tam != ts) { error2(e, m, " es .l con un registro y .b en memoria", 0); return; }
        } else if (!tam) ts = no == 2 && (k0 == K_USP || kd == K_USP) ? 'l' : no == 2 && kd == K_CCR && !dig(m, "move") ? 'b' : 'w';
        else if (tam == 's') { error1(e, "el .s es solo para los saltos"); return; }
        if (e->ultima && no && k0 == K_IMM && ts && ts != 'l' && !dig(m, "moveq")) {
            int64_t v = o[0].v; if (ts == 'b' ? v < -128 || v > 255 : v < -32768 || v > 65535) { error2(e, "el valor no cabe en ", ts == 'b' ? "un byte (.b)" : "una palabra (.w): usa .l", 0); return; }
        }
        if (salto == 3) { tx_c(&l, 's'); tx_pon(&l, cc); } else tx_pon(&l, m);
        if (ts) { tx_c(&l, '.'); tx_c(&l, ts); }
        for (int i = 0; i < no; i++) { tx_c(&l, i ? ',' : ' '); tx_pon(&l, o[i].t); }
    }
    uint8_t b[24]; const char *ee = 0;
    int n = l.d ? m68_ensambla(l.d, pc, no_sim, 0, b, &ee) : 0; tx_libera(&l);
    char dis[96];
    if (n <= 0 || (!ee && m68_dis(b, (uint32_t)n, pc, dis, sizeof dis, 0, 0, 0) != n)) {   /* lo que codifica tiene que ser una instruccion de verdad */
        if (e->ultima || !sin || n <= 0) {
            if (dig(m, "addq") || dig(m, "subq")) error2(e, m, " solo suma o resta de 1 a 8", 0);
            else error2(e, m, " no admite esos operandos (o ese tama\303\261o)", 0);
        }
        (void)hueco(e, 2); return;
    }
    if (ee && e->ultima) { error1(e, ee); return; }
    anota_linea(e, pc, s);
    uint8_t *d = hueco(e, (uint32_t)n); if (d) dmov(d, b, (uint32_t)n);
}

/* ================================================================ el Z80 */
static APARTE void instz(struct nens *e, const char *s)
{
    if (!de_rom(e)) return;
    struct tx l; dzero(&l, sizeof l);
    const char *p = s; while (ident(*p)) tx_c(&l, (char)min_(*p++));
    if (p == s || (*p && *p != ' ' && *p != '\t')) { error2(e, "no entiendo: ", s, 0); tx_libera(&l); return; }
    char t[3][256]; int no = parte(p, t, 3), sin = 0; if (no < 0) { error1(e, "sobran operandos, o falta uno tras la coma"); tx_libera(&l); return; }
    for (int i = 0; i < no; i++) {
        tx_c(&l, i ? ',' : ' '); e->sin = 0;
        char *q = t[i]; uint32_t n = dl(q); while (n && (q[n - 1] == ' ' || q[n - 1] == '\t')) q[--n] = 0;
        int par = 0;
        if (*q == '(') {                                                   /* (hl), (ix+3), (variable): si el parentesis que abre es el que cierra al final */
            int pr = 0; char *c = q; for (; *c; c++) { if (*c == '(') pr++; else if (*c == ')' && !--pr) break; }
            if (*c && !c[1]) { *c = 0; q++; while (*q == ' ') q++; n = dl(q); while (n && q[n - 1] == ' ') q[--n] = 0; par = 1; }
        }
        if (par) tx_c(&l, '(');
        const char *r;
        if (en_lista(REG_Z, q, n) || (n == 3 && igual_i(q, 2, "af") && q[2] == '\'')) { for (uint32_t j = 0; j < n; j++) tx_c(&l, (char)min_(q[j])); }
        else {
            if (par && (pal(q, "ix", &r) || pal(q, "iy", &r))) {
                r = sal(r); if (*r != '+' && *r != '-') { error2(e, "no entiendo este operando: ", q, 0); tx_libera(&l); return; }
                tx_c(&l, 'i'); tx_c(&l, (char)min_(q[1])); q = (char *)(uintptr_t)r;
                int64_t v; r = q; if (expr_(e, &r, &v) || fin(e, r)) { tx_libera(&l); return; }
                sin |= e->sin; if (e->ultima && (v < -128 || v > 127)) { error1(e, "el desplazamiento de ix o iy va de -128 a 127"); tx_libera(&l); return; }
                if (v >= 0) tx_c(&l, '+');
                tx_num(&l, v);
            } else { int64_t v; r = q; if (expr_(e, &r, &v) || fin(e, r)) { tx_libera(&l); return; } sin |= e->sin; if (l.d && dig(l.d, "rst ")) { tx_c(&l, '$'); tx_hex(&l, (uint32_t)v, 2); } else tx_num(&l, v); }   /* rst $38: z80_ensambla lo quiere asi */
        }
        if (par) tx_c(&l, ')');
    }
    uint8_t b[24]; const char *ee = 0; uint32_t pc = (uint32_t)aqui(e);
    int n = l.d ? z80_ensambla(l.d, (uint16_t)pc, no_sim, 0, b, &ee) : 0; tx_libera(&l);
    if (n <= 0) { error2(e, "el Z80 no tiene esta instrucci\303\263n (o esos operandos): ", s, 0); return; }
    if (ee && e->ultima && !sin) { error1(e, ee); return; }
    anota_linea(e, pc, 0);
    uint8_t *d = hueco(e, (uint32_t)n); if (d) dmov(d, b, (uint32_t)n);
}

/* ================================================================ las lineas */
static void texto(struct nens *e, const char *t, uint32_t n, struct fte *f, const struct mlla *m);
static APARTE void seccion(struct nens *e, const char *r)
{
    const char *q; r = sal(r);
    if (pal(r, "banco", &q)) {
        int64_t v; if (fijo(e, &q, &v) || fin(e, q)) return;
        if (v < 0 || v >= NENS_BANCOS) { error1(e, "los bancos van del 0 al 7 (8 MB, el m\303\241ximo del cartucho)"); return; }
        e->sec = S_P; e->banco = (int)v; return;
    }
    for (int i = 0; i < S_N; i++) if (pal(r, S_NOM[i], &q)) { if (fin(e, q)) return; e->sec = i; e->banco = -1; return; }
    error1(e, "las secciones son p, banco N, m, s, c, v1, v2, ram y ramz");
}
static APARTE void incluye(struct nens *e, const char *r)
{
    char ru[128]; if (ruta_(e, &r, ru, sizeof ru) || fin(e, r)) return;
    if (e->prof >= PROF_MAX) { error1(e, "demasiadas inclusiones, una dentro de otra (\302\277un archivo que se incluye a s\303\255 mismo?)"); return; }
    struct marc *a = 0; for (uint32_t i = 0; i < e->arc_n; i++) if (dig(e->arc[i].ruta, ru)) a = &e->arc[i];
    if (!a) {
        if (e->arc_n >= 256) { error1(e, "demasiados archivos de c\303\263digo (256 como mucho)"); return; }
        uint8_t *d = 0; int k = e->es->lee(e->es->ctx, ru, &d);
        if (k < 0) { error2(e, "no encuentro el archivo ", ru, 0); return; }
        a = &e->arc[e->arc_n]; a->d = d; a->n = k; a->ruta = copia(ru, dl(ru)); if (!a->ruta) { deco_free(d); e->memoria = 1; return; }
        e->arc_n++;
    }
    struct fte f = { a->ruta, 0, 0, e->f, 0 };
    e->prof++; texto(e, (const char *)a->d, (uint32_t)a->n, &f, 0); e->prof--;
}
static APARTE void datos(struct nens *e, const char *r, int ancho)
{
    if (!de_rom(e)) return;
    if (ancho > 1 && e->sec == S_P && (*cursor(e) & 1)) { error1(e, "los datos .w y .l tienen que empezar en una direcci\303\263n par: pon \"even\" delante"); return; }
    r = sal(r); if (!*r) { error1(e, "faltan los valores"); return; }
    for (;;) {
        r = sal(r);
        if (*r == '"') {
            char tx[512]; int k = cadena_(&r, tx, sizeof tx); if (k < 0) { error1(e, "la cadena no se cierra con comillas (o es demasiado larga)"); return; }
            if (ancho != 1) { error1(e, "los textos van en dc.b"); return; }
            uint8_t *d = hueco(e, (uint32_t)k); if (d) dmov(d, tx, (uint32_t)k);
        } else { int64_t v; if (expr_(e, &r, &v)) { (void)hueco(e, (uint32_t)ancho); return; } valor(e, v, ancho); }
        r = sal(r); if (!*r) return;
        if (*r != ',') { fin(e, r); return; }
        r++;
    }
}
static APARTE void reserva(struct nens *e, const char *r, uint32_t ancho)
{
    int64_t n, v = 0; if (fijo(e, &r, &n)) return;
    r = sal(r); int con = *r == ','; if (con) { r++; if (fijo(e, &r, &v)) return; }
    if (fin(e, r)) return;
    if (n < 0 || n > 256 * (int64_t)MB) { error1(e, "ds: ese n\303\272mero no vale"); return; }
    if (con && (e->sec == S_RAM || e->sec == S_RAMZ)) { error1(e, "la memoria empieza a cero: en ella ds no lleva valor"); return; }
    if (ancho > 1 && (*cursor(e) & 1) && (e->sec == S_P || e->sec == S_RAM)) { error1(e, "ds.w y ds.l tienen que empezar en una direcci\303\263n par: pon \"even\" delante"); return; }
    if (e->sec == S_RAM || e->sec == S_RAMZ || !con) { uint32_t b = (uint32_t)n * ancho; uint8_t *d = hueco(e, b); if (d) dzero(d, b); return; }
    e->sin = 0; for (int64_t i = 0; i < n; i++) valor(e, v, (int)ancho);
}
static void alinea(struct nens *e, int64_t a, int64_t v)
{
    if (a < 1 || a > (int64_t)MB || (a & (a - 1))) { error1(e, "align: tiene que ser una potencia de 2 (2, 4, 16, 256...)"); return; }
    uint32_t o = *cursor(e), f = (uint32_t)((-(int64_t)o) & (a - 1)); if (!f) return;
    uint8_t *d = hueco(e, f); if (d) for (uint32_t i = 0; i < f; i++) d[i] = (uint8_t)v;
}
static APARTE void org(struct nens *e, const char *r)
{
    int64_t v; if (fijo(e, &r, &v) || fin(e, r)) return;
    int64_t o = (v - (int64_t)origen(e)) * unidad(e->sec); uint32_t *c = cursor(e);
    if (o < 0 || o > tope(e)) { error1(e, "org: esa direcci\303\263n no es de esta secci\303\263n"); return; }
    if (o < *c) { struct tx t; dzero(&t, sizeof t); tx_c(&t, '$'); tx_hex(&t, (uint32_t)aqui(e), 6); error2(e, "org: ya se ha escrito hasta ", t.d, " y no se puede volver atr\303\241s"); tx_libera(&t); return; }
    *c = (uint32_t)o;
}
static const struct mac *es_macro(struct nens *e, const char *s, uint32_t n)
{
    for (uint32_t i = e->mac_n; i--; ) if (e->mac[i].pas == e->pasada && dl(e->mac[i].nom) == n) { uint32_t k = 0; while (k < n && e->mac[i].nom[k] == s[k]) k++; if (k == n) return &e->mac[i]; }
    return 0;
}
static APARTE void llama(struct nens *e, const struct mac *m0, const char *r)
{
    const struct mac copia_ = *m0, *const m = &copia_;                     /* la tabla puede crecer si dentro se define otra */
    if (e->prof >= PROF_MAX) { error2(e, "la macro ", m->nom, " se llama a s\303\255 misma sin parar"); return; }
    char (*t)[256] = (char (*)[256])deco_alloc(16 * 256); if (!t) { e->memoria = 1; return; }
    int n = parte(r, t, 16); if (n < 0) { deco_free(t); error2(e, "la macro ", m->nom, ": argumentos de m\303\241s, o falta uno tras la coma"); return; }
    int np = m->par[0] ? 1 : 0; for (const char *p = m->par; *p; p++) if (*p == ',') np++;
    if (np && n > np) { deco_free(t);                                      /* sin parametros con nombre, se usan \1, \2... */ error2(e, "la macro ", m->nom, " lleva menos argumentos"); return; }
    struct tx a; dzero(&a, sizeof a);
    for (int i = 0; i < 16; i++) { if (i < n) { uint32_t k = dl(t[i]); while (k && (t[i][k - 1] == ' ' || t[i][k - 1] == '\t')) t[i][--k] = 0; tx_pon(&a, t[i]); } tx_c(&a, 1); }
    deco_free(t);
    struct mlla ll = { m, a.d ? a.d : "", ++e->macro_id };
    struct fte f = { m->archivo, m->linea, m->nom, e->f, 0 };
    e->prof++; texto(e, m->t, m->n, &f, &ll); e->prof--;
    tx_libera(&a);
}
static APARTE void queja(struct nens *e, const char *r, int as)            /* error "texto" | assert condicion, "texto" */
{
    char tx[256]; int64_t v;
    if (as) { if (expr_(e, &r, &v)) return; r = sal(r); if (*r == ',') r++; if (!e->ultima || v) return; }
    if (cadena_(&r, tx, sizeof tx) < 0) dcp(tx, as ? "no se cumple un assert" : "error", sizeof tx);
    error1(e, tx);
}
/* una linea ya sin comentario ni parametros */
static APARTE void linea(struct nens *e, const char *l)
{
    const char *s = sal(l), *r; int64_t v; char n[NOM_MAX];
    if (!*s) return;
    /* etiqueta: | nombre = valor | nombre equ valor | nombre set valor | nombre rs.w n */
    if (letra(*s) || *s == '.') {
        const char *p = s; int local = *s == '.';
        if (nombre(e, &p, n)) { error2(e, "ese nombre no vale (o es demasiado largo): ", s, 0); return; }
        if (*p == ':' ) {
            if (!local) dcp(e->global, n, sizeof e->global);
            if (*cursor(e) % unidad(e->sec)) {                              /* en C, S y V las etiquetas son numeros de casilla o de pagina */
                alinea(e, unidad(e->sec), 0);
            }
            define(e, n, aqui(e), 1, 0);
            s = sal(p + 1); if (!*s) return;
            if (!letra(*s)) { error2(e, "no entiendo: ", s, 0); return; }
        } else {
            const char *q = sal(p);
            int op = q[0] == '=' && q[1] != '=' ? 1 : pal(q, "equ", &r) ? 2 : pal(q, "set", &r) ? 3 : pal(q, "rs", &r) && (*r == '.' || *r == ' ') ? 4 : 0;
            if (op) {
                if (op == 1) r = q + 1;
                int ancho = 1;
                if (op == 4) { if (*r == '.') { char c = (char)min_(r[1]); ancho = c == 'b' ? 1 : c == 'w' ? 2 : c == 'l' ? 4 : 0; r += 2; if (!ancho) { error1(e, "rs.b, rs.w o rs.l"); return; } } if (fijo(e, &r, &v)) return; if (fin(e, r)) return;
                               if (ancho > 1 && (e->rs & 1)) e->rs++;
                               int64_t x = e->rs; e->rs += (uint32_t)(v * ancho); define(e, n, x, 0, 0); return; }
                if (op == 3) { if (fijo(e, &r, &v)) return; } else if (expr_(e, &r, &v)) return;
                if (fin(e, r)) return;
                if (!e->sin || op == 3) define(e, n, v, 0, op == 3);
                return;
            }
        }
    }
    if (!letra(*s)) { error2(e, "no entiendo: ", s, 0); return; }
    if ((pal(s, "seccion", &r)) || (igual_i(s, 5, "secci") && (uint8_t)s[5] == 0xC3 && (uint8_t)s[6] == 0xB3 && s[7] == 'n' && !ident(s[8]) && (r = s + 8))) { seccion(e, r); return; }
    if (pal(s, "org", &r)) { org(e, r); return; }
    if (pal(s, "include", &r) || pal(s, "incluye", &r)) { incluye(e, r); return; }
    if (pal(s, "incbin", &r)) { incbin(e, r); return; }
    if (pal(s, "incpng", &r)) { incpng(e, r); return; }
    if (pal(s, "incpal", &r)) { incpal(e, r); return; }
    if (pal(s, "even", &r)) { if (!fin(e, r)) alinea(e, 2, 0); return; }
    if (pal(s, "align", &r)) { int64_t x = 0; if (fijo(e, &r, &v)) return; r = sal(r); if (*r == ',') { r++; if (fijo(e, &r, &x)) return; } if (!fin(e, r)) alinea(e, v, x); return; }
    if (pal(s, "rsreset", &r)) { e->rs = 0; fin(e, r); return; }
    if (pal(s, "rsset", &r)) { if (!fijo(e, &r, &v) && !fin(e, r)) e->rs = (uint32_t)v; return; }
    if (pal(s, "db", &r)) { datos(e, r, 1); return; }
    if (pal(s, "dw", &r)) { datos(e, r, 2); return; }
    if (pal(s, "dl", &r) || pal(s, "dd", &r)) { datos(e, r, 4); return; }
    if (pal(s, "dc", &r) || pal(s, "ds", &r)) {
        int es_ds = min_(s[1]) == 's', a = es_ds ? 1 : 2;
        if (*r == '.') { char c = (char)min_(r[1]); a = c == 'b' ? 1 : c == 'w' ? 2 : c == 'l' ? 4 : 0; r += 2; }
        if (!a || ident(*r)) { error1(e, es_ds ? "ds.b, ds.w o ds.l" : "dc.b, dc.w o dc.l"); return; }
        if (es_ds) reserva(e, r, (uint32_t)a); else datos(e, r, a);
        return;
    }
    if (pal(s, "error", &r)) { queja(e, r, 0); return; }
    if (pal(s, "assert", &r)) { queja(e, r, 1); return; }
    if (pal(s, "endif", &r) || pal(s, "else", &r) || pal(s, "elseif", &r) || pal(s, "endm", &r) || pal(s, "endr", &r)) { error1(e, "esto cierra algo que no est\303\241 abierto (if, macro o rept)"); return; }
    { const char *p = s; while (ident(*p)) p++; const struct mac *m = es_macro(e, s, (uint32_t)(p - s)); if (m && (!*p || *p == ' ' || *p == '\t')) { llama(e, m, p); return; } }
    if (e->sec == S_M || e->sec == S_RAMZ) instz(e, s);
    else if (e->sec == S_P || e->sec == S_RAM) inst68(e, s);
    else error2(e, "en esta secci\303\263n solo van datos (incpng, incbin, dc.b...): ", s, 0);
}
/* copia una linea en o: sin comentario y, en una macro, con los parametros puestos (\nombre, \1, \@) */
static int prepara(struct nens *e, const char *a, const char *b, char *o, const struct mlla *m)
{
    uint32_t k = 0; int com = 0; const char *p = a;
    while (p < b && (*p == ' ' || *p == '\t')) p++;
    if (p < b && *p == '*') { o[0] = 0; return 0; }                       /* un * al principio: comentario */
    for (p = a; p < b; p++) {
        char c = *p; if (c == '\r') continue;
        if (c == '"' && com != 2) com ^= 1; else if (c == '\'' && com != 1) { if (com || (p + 2 < b && (p[2] == '\'' || (p + 5 < b && (p[3] == '\'' || p[4] == '\'' || p[5] == '\''))))) com ^= 2; }
        else if (c == ';' && !com) break;
        else if (c == '\\' && m && p + 1 < b) {
            const char *q = p + 1; char nu[12]; const char *v = 0; uint32_t vn = 0; int hay = 0;
            if (*q == '@') { uint32_t x = m->id; int j = 11; nu[j] = 0; do { nu[--j] = (char)('0' + x % 10); x /= 10; } while (x); v = nu + j; vn = dl(v); hay = 1; q++; }
            else {
                int cual = -1; const char *z = q; while (z < b && ident(*z)) z++;
                if (cifra(*q)) { cual = *q - '1'; z = q + 1; }
                else { int i = 0; const char *w = m->m->par; while (*w) { uint32_t j = 0; while (w[j] && w[j] != ',') j++; if (j == (uint32_t)(z - q)) { uint32_t y = 0; while (y < j && w[y] == q[y]) y++; if (y == j) { cual = i; break; } } w += j; if (*w) w++; i++; } }
                if (cual >= 0 && cual < 16) { v = m->arg; for (int i = 0; i < cual; i++) { while (*v != 1) v++; v++; } while (v[vn] != 1) vn++; hay = 1; q = z; }
            }
            if (hay) { if (k + vn >= LIN_MAX) { error1(e, "la l\303\255nea es demasiado larga"); return -1; } for (uint32_t i = 0; i < vn; i++) o[k++] = v[i]; p = q - 1; continue; }
        }
        if (k + 1 >= LIN_MAX) { error1(e, "la l\303\255nea es demasiado larga"); return -1; }
        o[k++] = c;
    }
    while (k && (o[k - 1] == ' ' || o[k - 1] == '\t')) k--;
    o[k] = 0; return 0;
}
/* de t[i...]: hasta la linea que cierra (abre anida). Deja en *fin_ donde empieza esa linea y en *sig la de despues; cuantas lineas, o -1 */
static APARTE int cierra(const char *t, uint32_t i, uint32_t n, const char *abre, const char *cierra_, uint32_t *fin_, uint32_t *sig)
{
    int hondo = 0, nl = 0;
    while (i < n) {
        uint32_t a = i; while (i < n && t[i] != '\n') i++;
        uint32_t b = i; if (i < n) i++;
        nl++;
        char w[2][16]; uint32_t p = a;
        for (int q = 0; q < 2; q++) { while (p < b && (t[p] == ' ' || t[p] == '\t')) p++; uint32_t k = 0; while (p < b && ident(t[p])) { if (k < 15) w[q][k++] = (char)min_(t[p]); p++; } w[q][k] = 0; }
        if (dig(w[0], abre) || (dig(abre, "macro") && dig(w[1], abre))) hondo++;
        else if (dig(w[0], cierra_)) { if (!hondo) { *fin_ = a; *sig = i; return nl; } hondo--; }
    }
    return -1;
}
static APARTE void pon_macro(struct nens *e, const char *nom, uint32_t nn, const char *par, const char *t, uint32_t n, uint32_t lin)
{
    struct mac *v = 0;
    if (es_macro(e, nom, nn)) { error1(e, "esta macro ya existe"); return; }
    for (uint32_t i = 0; i < e->mac_n; i++) if (e->mac[i].t == t && e->mac[i].pas != e->pasada) v = &e->mac[i];   /* la de la otra pasada */
    if (!v) { struct mac *a = (struct mac *)crece(e->mac, &e->mac_cap, e->mac_n, sizeof *a); if (!a) { e->memoria = 1; return; } e->mac = a; v = a + e->mac_n; dzero(v, sizeof *v); v->nom = copia(nom, nn); v->par = 0; if (!v->nom) { e->memoria = 1; return; } e->mac_n++; }
    else { uint32_t j = 0; while (j < nn && v->nom[j] == nom[j]) j++; if (j < nn || v->nom[nn]) { deco_free(v->nom); v->nom = copia(nom, nn); } }
    if (v->par) deco_free(v->par);
    char p[256]; uint32_t k = 0; for (; *par && k < 255; par++) if (*par != ' ' && *par != '\t' && *par != '\\') p[k++] = *par;
    v->par = copia(p, k); v->t = t; v->n = n; v->linea = lin; v->archivo = e->f->archivo; v->pas = e->pasada;
    if (!v->nom || !v->par) e->memoria = 1;
}
static void texto(struct nens *e, const char *t, uint32_t n, struct fte *f, const struct mlla *m)
{
    const struct fte *antes = e->f; e->f = f;
    uint8_t st[32]; int niv = 0;                                          /* cada if: 0 se monta, 1 todavia no toca ninguna rama, 2 ya toco */
    char *l = (char *)deco_alloc(LIN_MAX + 8); if (!l) { e->memoria = 1; e->f = antes; return; }
    for (uint32_t i = 0; i < n && !e->memoria; ) {
        uint32_t a = i; while (i < n && t[i] != '\n') i++;
        uint32_t b = i; if (i < n) i++;
        if (!f->fija) f->linea++;
        if (e->ultima) e->r->lineas++;
        if (!(f->linea & 1023) && e->es->cancela && e->es->cancela(e->es->ctx)) { e->cancelado = 1; break; }
        if (e->nerr_pas >= NENS_ERR_MAX) break;
        if (prepara(e, t + a, t + b, l, m)) continue;
        const char *s = sal(l), *r; int64_t v; int salta_ = niv && st[niv - 1];
        if (pal(s, "if", &r) || pal(s, "ifdef", &r) || pal(s, "ifndef", &r)) {
            if (niv >= 32) { error1(e, "demasiados if, uno dentro de otro"); break; }
            if (salta_) { st[niv++] = 2; continue; }
            int df = min_(s[2]) == 'd' ? 1 : min_(s[2]) == 'n' ? 2 : 0;
            if (df) { char x[NOM_MAX]; r = sal(r); if (nombre(e, &r, x)) { error1(e, "ifdef: falta el nombre"); v = 0; } else { struct ssim *y = busca(e, x); v = y && y->pas == e->pasada; if (df == 2) v = !v; fin(e, r); } }
            else if (fijo(e, &r, &v) || fin(e, r)) v = 0;
            st[niv++] = v ? 0 : 1; continue;
        }
        if (niv && (pal(s, "else", &r) || pal(s, "elseif", &r))) {
            int ei = ident(s[4]); uint8_t *q = &st[niv - 1];
            if (*q == 0) *q = 2; else if (*q == 1) { v = 1; if (ei && (fijo(e, &r, &v) || fin(e, r))) v = 0; if (v) *q = 0; }
            continue;
        }
        if (niv && pal(s, "endif", &r)) { niv--; continue; }
        if (salta_) continue;
        /* SOMA_1426_NEOGEO_PASOS: con "linea", todas las instrucciones que siguen son de esa linea (una linea de NeoScript da varias); con "lineas", cada
         * renglon es de la siguiente (un bloque de ensamblador copiado tal cual). Antes las dos contaban renglones, y un punto de parada caia una instruccion antes */
        int varias = pal(s, "lineas", &r) && *sal(r) == '"';
        if (varias || (pal(s, "linea", &r) && *sal(r) == '"')) {          /* SOMA_1409: linea "codigo/x.ns",12: lo que sigue viene de ahi (lo pone el compilador) */
            char x[128]; if (cadena_((r = sal(r), &r), x, sizeof x) < 0 || *(r = sal(r)) != ',') { error1(e, "linea \"archivo\", numero"); continue; }
            r++; if (fijo(e, &r, &v)) continue;
            int k = 0; while (k < e->alias_n && !dig(e->alias[k], x)) k++;
            if (k == e->alias_n) { if (k >= 256) continue; if (!(e->alias[k] = copia(x, dl(x)))) { e->memoria = 1; break; } e->alias_n++; }
            f->archivo = e->alias[k]; f->fija = !varias; f->linea = (uint32_t)v - (varias ? 1u : 0u); continue;
        }
        /* macro nombre a, b ... endm (o "nombre macro a, b") */
        const char *nm = 0; uint32_t nn = 0; const char *par = 0;
        if (pal(s, "macro", &r)) { nm = sal(r); while (ident(nm[nn])) nn++; par = nm + nn; }
        else if (letra(*s)) { const char *p = s; while (ident(*p)) p++; const char *q = sal(p); if (q != p && pal(q, "macro", &r)) { nm = s; nn = (uint32_t)(p - s); par = r; } }
        if (nm) {
            uint32_t fi, sg; int nl = cierra(t, i, n, "macro", "endm", &fi, &sg);
            if (nl < 0) { error1(e, "a esta macro le falta el endm"); break; }
            if (!nn || !letra(*nm)) error1(e, "macro: falta el nombre"); else pon_macro(e, nm, nn, par, t + i, fi - i, f->linea);
            if (!f->fija) f->linea += (uint32_t)nl;
            i = sg; continue;
        }
        if (pal(s, "rept", &r)) {
            uint32_t fi, sg; int nl = cierra(t, i, n, "rept", "endr", &fi, &sg);
            if (nl < 0) { error1(e, "a este rept le falta el endr"); break; }
            if (!fijo(e, &r, &v) && !fin(e, r)) {
                if (e->prof >= PROF_MAX) error1(e, "demasiados rept, uno dentro de otro");
                else if (v < 0 || v > 65536) error1(e, "rept: ese n\303\272mero no vale (0 a 65536)");
                else for (int64_t z = 0; z < v && !e->memoria && e->nerr_pas < NENS_ERR_MAX; z++) { struct fte g = *f; e->prof++; texto(e, t + i, fi - i, &g, m); e->prof--; e->f = f; }
            }
            if (!f->fija) f->linea += (uint32_t)nl;
            i = sg; continue;
        }
        linea(e, l);
    }
    if (niv && !e->cancelado) error1(e, "falta un endif");
    deco_free(l); e->f = antes;
}

/* ================================================================ montar */
static uint32_t pot2(uint32_t n, uint32_t min) { uint32_t p = min; while (p < n) p <<= 1; return p; }
static uint32_t chips(uint32_t n, uint32_t min, uint32_t chip) { return !n ? 0 : n <= chip ? pot2(n, min) : (n + chip - 1) / chip * chip; }
static void mide_todo(struct nens *e)                                      /* lo que ocupa cada ROM, redondeado a chips que existen */
{
    struct nens_res *r = e->r; r->bancos = 0; r->u_p = e->cur[S_P];
    for (int i = 0; i < NENS_BANCOS; i++) { r->u_banco[i] = e->curb[i]; if (e->curb[i]) r->bancos = i + 1; }
    int b = r->bancos; if (b == 3) b = 4; else if (b > 4) b = 8;
    r->p = b ? (1u + (uint32_t)b) * MB : pot2(r->u_p, MB / 2);
    r->u_s = e->cur[S_S]; r->u_m = e->cur[S_M]; r->u_v1 = e->cur[S_V1]; r->u_v2 = e->cur[S_V2]; r->u_c = e->cur[S_C]; r->u_ram = e->cur[S_RAM]; r->u_ramz = e->cur[S_RAMZ];
    r->s = r->u_s <= 0x20000 ? 0x20000 : 0x80000; r->m = pot2(r->u_m, 0x20000);
    r->v1 = chips(r->u_v1, MB / 2, 4 * MB); r->v2 = chips(r->u_v2, MB / 2, 4 * MB); r->c = chips(r->u_c ? r->u_c : 1, MB, 16 * MB);
}
/* SOMA_1414_NEOGEO_MUSICA: a igual sitio, por el nombre: que el listado no dependa de cuantos nombres haya (el estudio lo compara) */
static int nom_mayor(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (uint8_t)*a > (uint8_t)*b; }
static void escribe_simbolos(struct nens *e)
{
    /* por seccion y valor, para leerlo de corrido (o que lo lea un depurador) */
    uint32_t n = 0; uint32_t *ix = (uint32_t *)deco_alloc((e->sim_n + 1) * 4); if (!ix) { e->memoria = 1; return; }
    for (uint32_t i = 0; i < e->sim_cap; i++) if (e->sim[i].nom) ix[n++] = i;
#define CLAVE(a) ((uint64_t)(e->sim[a].es_dir ? e->sim[a].sec : 15) << 40 | (uint64_t)(uint8_t)(e->sim[a].banco + 1) << 32 | (uint32_t)e->sim[a].v)
    for (uint32_t h = n / 2; h; h = h == 2 ? 1 : h * 5 / 11) for (uint32_t i = h; i < n; i++) {   /* Shell */
        uint32_t x = ix[i], j = i; while (j >= h && (CLAVE(ix[j - h]) > CLAVE(x) || (CLAVE(ix[j - h]) == CLAVE(x) && nom_mayor(e->sim[ix[j - h]].nom, e->sim[x].nom)))) { ix[j] = ix[j - h]; j -= h; }
        ix[j] = x;
    }
    struct tx *t = &e->r->sim;
    for (uint32_t i = 0; i < n; i++) {
        const struct ssim *s = &e->sim[ix[i]];
        tx_hex(t, (uint32_t)s->v, 8); tx_c(t, ' '); if (!s->es_dir) tx_pon(t, "= "); else if (s->banco >= 0) { tx_c(t, 'b'); tx_num(t, s->banco); } else { tx_pon(t, S_NOM[s->sec]); if (!S_NOM[s->sec][1]) tx_c(t, ' '); }
        tx_c(t, ' '); tx_pon(t, s->nom); tx_c(t, '\n');
    }
    e->r->simbolos = n; deco_free(ix);
}
void nens_libera(struct nens_res *r) { if (r->neo) deco_free(r->neo); r->neo = 0; tx_libera(&r->sim); tx_libera(&r->lin); tx_libera(&r->lis); tx_libera(&r->err); }
int nens_monta(const struct deco_es *es, const char *principal, const struct nens_def *def, int ndef, struct nens_res *r)
{
    dzero(r, sizeof *r);
    struct nens *e = (struct nens *)deco_alloc(sizeof *e); if (!e) return DECO_E_MEMORIA;
    dzero(e, sizeof *e); e->es = es; e->r = r;
    e->arc = (struct marc *)deco_alloc(256 * (uint32_t)sizeof *e->arc); if (!e->arc) { deco_free(e); return DECO_E_MEMORIA; }
    char inc[160]; { struct tx t; dzero(&t, sizeof t); tx_c(&t, '"'); tx_pon(&t, principal); tx_c(&t, '"'); dcp(inc, t.d ? t.d : "", sizeof inc); tx_libera(&t); }
    struct fte raiz = { "proyecto.txt", 1, 0, 0, 0 };
    int x = 0;
    for (int p = 1; ; p++) {
        e->pasada = p; e->cambio = 0; e->nerr_pas = 0; e->sitio = 0; e->sec = S_P; e->banco = -1; e->global[0] = 0; e->rs = 0; e->macro_id = 0; e->prof = 0;
        dzero(e->cur, sizeof e->cur); dzero(e->curb, sizeof e->curb); e->f = &raiz; r->lineas = 0; r->instrucciones = 0;
        for (int i = 0; i < ndef; i++) { define(e, def[i].nombre, def[i].v, 0, 0); }
        define(e, "P_TAM", p == 1 ? 0 : (int64_t)r->p, 0, 0); define(e, "C_TAM", p == 1 ? 0 : (int64_t)r->c, 0, 0);
        incluye(e, inc);
        r->pasadas = p;
        if (e->memoria) { x = DECO_E_MEMORIA; break; }
        if (e->cancelado) { x = DECO_E_CANCELA; break; }
        if (e->nerr_pas) { x = DECO_E_ENSAMBLA; break; }
        if (e->ultima) {
            if (e->cambio) { error1(e, "una etiqueta se ha movido en la \303\272ltima pasada (fallo del ensamblador: av\303\255sanos)"); x = DECO_E_ENSAMBLA; break; }
            escribe_simbolos(e); if (e->memoria) x = DECO_E_MEMORIA;
            break;
        }
        uint32_t pa = r->p, ca = r->c; mide_todo(e); if (pa != r->p || ca != r->c) e->cambio = 1;
        if (es->fase) es->fase(es->ctx, DECO_F_MONTA, p * 10 > 50 ? 50 : p * 10);
        if (e->cambio) {
            if (p >= PASADAS_MAX) { error1(e, "las direcciones no se quedan quietas: alguna expresi\303\263n depende de s\303\255 misma (un if o un align que usa una etiqueta posterior)"); x = DECO_E_ENSAMBLA; break; }
            continue;
        }
        /* todo quieto: la ultima pasada, la que escribe */
        uint64_t total = 4096ull + r->p + r->s + r->m + r->v1 + r->v2 + r->c;
        if (total > 0x7FFFFFFFu) { x = DECO_E_MEMORIA; break; }
        r->tam = (uint32_t)total; r->neo = (uint8_t *)deco_alloc(r->tam); if (!r->neo) { x = DECO_E_MEMORIA; break; }
        dzero(r->neo, r->tam);
        uint8_t *d = r->neo + 4096; e->base[S_P] = d; for (uint32_t i = 0; i < r->p; i++) d[i] = 0xFF;
        d += r->p; e->base[S_S] = d; d += r->s; e->base[S_M] = d; for (uint32_t i = 0; i < r->m; i++) d[i] = 0xFF;
        d += r->m; e->base[S_V1] = d; d += r->v1; e->base[S_V2] = d; d += r->v2; e->base[S_C] = d;
        e->ultima = 1;
    }
    if (x && r->neo) { deco_free(r->neo); r->neo = 0; }
    for (uint32_t i = 0; i < e->sim_cap; i++) if (e->sim[i].nom) deco_free(e->sim[i].nom);
    if (e->sim) deco_free(e->sim);
    for (uint32_t i = 0; i < e->arc_n; i++) { deco_free(e->arc[i].ruta); if (e->arc[i].d) deco_free(e->arc[i].d); }
    deco_free(e->arc); for (int i = 0; i < e->alias_n; i++) deco_free(e->alias[i]);
    for (uint32_t i = 0; i < e->med_n; i++) deco_free(e->med[i].ruta);
    if (e->med) deco_free(e->med);
    for (uint32_t i = 0; i < e->mac_n; i++) { deco_free(e->mac[i].nom); if (e->mac[i].par) deco_free(e->mac[i].par); }
    if (e->mac) deco_free(e->mac);
    if (e->largo) deco_free(e->largo);
    deco_free(e);
    return x;
}
