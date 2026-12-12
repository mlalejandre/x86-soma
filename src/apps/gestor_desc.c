/* SOMA_733_GESTOR_DESCARGAS: ver gestor_desc.h */
#include "gestor_desc.h"

static const struct gd_ops *O;
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t k = 0; if (!cap) return; while (s && s[k] && k + 1 < cap) { d[k] = s[k]; k++; } d[k] = 0; }
static void cat(char *d, const char *s, uint32_t cap) { uint32_t k = sl(d); while (s && *s && k + 1 < cap) d[k++] = *s++; if (k < cap) d[k] = 0; }
static int iguales(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static char baja(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static void numc(char *d, uint32_t cap, uint64_t v) { char t[24]; int n = 0; do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v); char r[24]; for (int i = 0; i < n; i++) r[i] = t[n - 1 - i]; r[n] = 0; cat(d, r, cap); }
static void lk(void) { if (O && O->cierra) O->cierra(); }
static void ulk(void) { if (O && O->abre) O->abre(); }
static uint64_t ms(void) { return O && O->ms ? O->ms() : 0; }
static int64_t ahora(void) { return O && O->segundos ? O->segundos() : 0; }

struct gd {
    uint32_t id; uint8_t estado, reanudable, intentos, ocupada, usada;
    volatile int parar;                   /* para la peticion en curso (pausa o cancelar) */
    char url[GD_URL_MAX], nombre[GD_NOMBRE_MAX], ruta[GD_RUTA_MAX];
    uint64_t total, hecho, vuelo;         /* vuelo: lo que esta llegando del trozo de ahora */
    uint32_t vel; uint64_t vel_t, vel_b;  /* la velocidad: media cada medio segundo */
    uint64_t sigue_ms;                    /* tras un error de red: no antes de */
    int64_t creada, acabada;
    char err[120];
};
static struct gd g_d[GD_MAX]; static uint32_t g_sig = 1, g_ver = 1; static int g_cargado;

void gd_pon_ops(const struct gd_ops *o) { O = o; }
uint32_t gd_version(void) { return g_ver; }

/* ---------------------------------------------------------------- piezas */
void gd_nombre_limpio(const char *s, char *o, uint32_t cap)
{
    if (!cap) return;
    uint32_t k = 0;
    while (s && (*s == ' ' || *s == '.')) s++;                           /* ni ".." ni ocultos */
    for (; s && *s && k + 1 < cap; s++) {
        unsigned char c = (unsigned char)*s;
        o[k++] = c < 32 || c == 127 || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' ? '_' : (char)c;
    }
    if (k + 1 >= cap && s && *s) while (k > 0 && ((unsigned char)o[k - 1] & 0xC0) == 0x80) k--;   /* sin media letra UTF-8 */
    if (k > 0 && ((unsigned char)o[k - 1] & 0xC0) == 0xC0) k--;
    while (k && (o[k - 1] == ' ' || o[k - 1] == '.')) k--;
    o[k] = 0;
    if (!k) cpy(o, "descarga", cap);
}
static int hexv(char c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }
void gd_nombre_de_url(const char *url, char *o, uint32_t cap)
{
    char t[GD_NOMBRE_MAX * 2]; uint32_t k = 0;
    const char *p = url; for (const char *q = url; *q && *q != '?' && *q != '#'; q++) if (*q == '/') p = q + 1;
    if (p == url) { const char *h = url; while (*h && !(h[0] == '/' && h[1] == '/')) h++; p = *h ? h + 2 : url; }   /* sin ruta: el nombre del sitio */
    for (; *p && *p != '?' && *p != '#' && *p != '/' && k + 1 < sizeof t; p++) {
        int a, b;
        if (*p == '%' && (a = hexv(p[1])) >= 0 && (b = hexv(p[2])) >= 0) { t[k++] = (char)(a * 16 + b); p += 2; }
        else t[k++] = *p == '+' ? ' ' : *p;
    }
    t[k] = 0;
    if (!t[0]) {                                                          /* sin nombre en la ruta: el del sitio */
        const char *h = url; while (*h && !(h[0] == '/' && h[1] == '/')) h++;
        if (*h) { h += 2; k = 0; while (*h && *h != '/' && *h != ':' && *h != '?' && k + 1 < sizeof t) t[k++] = *h++; t[k] = 0; }
    }
    gd_nombre_limpio(t, o, cap);
}
static int pre_ci(const char *s, const char *p) { while (*p) { if (baja(*s) != *p) return 0; s++; p++; } return 1; }
static uint64_t dec(const char **p) { uint64_t v = 0; while (**p >= '0' && **p <= '9') v = v * 10 + (uint64_t)(*(*p)++ - '0'); return v; }
int gd_cabeceras(const char *raw, uint32_t n, struct gd_resp *r)
{
    int fin = -1;
    for (uint32_t i = 0; i + 3 < n; i++) if (raw[i] == '\r' && raw[i + 1] == '\n' && raw[i + 2] == '\r' && raw[i + 3] == '\n') { fin = (int)i + 4; break; }
    uint32_t hasta = fin > 0 ? (uint32_t)fin : n;
    uint64_t largo = 0; int hay_largo = 0;
    for (uint32_t i = 0; i < hasta; ) {
        uint32_t j = i; while (j < hasta && raw[j] != '\n') j++;
        char l[600]; uint32_t k = 0; for (uint32_t q = i; q < j && k + 1 < sizeof l; q++) if (raw[q] != '\r') l[k++] = raw[q];
        l[k] = 0;
        if (pre_ci(l, "content-range:")) {
            const char *p = l + 14; while (*p == ' ') p++;
            if (pre_ci(p, "bytes")) { p += 5; while (*p == ' ') p++; }
            if (*p >= '0' && *p <= '9') { r->inicio = dec(&p); r->con_rango = 1; if (*p == '-') { p++; (void)dec(&p); } }
            if (*p == '/') { p++; if (*p >= '0' && *p <= '9') r->total = dec(&p); }
        } else if (pre_ci(l, "content-length:")) { const char *p = l + 15; while (*p == ' ') p++; largo = dec(&p); hay_largo = 1; }
        else if (pre_ci(l, "content-disposition:")) {
            /* filename*=UTF-8''nombre%20bonito.zip gana a filename="nombre.zip" */
            const char *p = l + 20; char nb[GD_NOMBRE_MAX]; nb[0] = 0; int estrella = 0;
            for (const char *q = p; *q; q++) {
                if (pre_ci(q, "filename*=")) {
                    const char *v = q + 10; const char *c = v; while (*c && !(c[0] == '\'' && c[1] == '\'')) { if (*c == ';') break; c++; }
                    if (c[0] == '\'' && c[1] == '\'') v = c + 2;
                    char t[GD_NOMBRE_MAX * 2]; uint32_t m = 0; int a, b;
                    for (; *v && *v != ';' && m + 1 < sizeof t; v++) { if (*v == '%' && (a = hexv(v[1])) >= 0 && (b = hexv(v[2])) >= 0) { t[m++] = (char)(a * 16 + b); v += 2; } else t[m++] = *v; }
                    t[m] = 0; while (m && (t[m - 1] == ' ' || t[m - 1] == '"')) t[--m] = 0;
                    gd_nombre_limpio(t, nb, sizeof nb); estrella = 1; break;
                }
            }
            if (!estrella) for (const char *q = p; *q; q++) if (pre_ci(q, "filename=")) {
                const char *v = q + 9; char t[GD_NOMBRE_MAX * 2]; uint32_t m = 0;
                if (*v == '"') { v++; while (*v && *v != '"' && m + 1 < sizeof t) t[m++] = *v++; }
                else while (*v && *v != ';' && *v != ' ' && m + 1 < sizeof t) t[m++] = *v++;
                t[m] = 0; gd_nombre_limpio(t, nb, sizeof nb); break;
            }
            if (nb[0] && !iguales(nb, "descarga")) cpy(r->nombre, nb, sizeof r->nombre);
        }
        i = j + 1;
    }
    if (!r->con_rango && hay_largo && !r->total) r->total = largo;
    return fin;
}
void gd_tam_txt(uint64_t b, char *o, uint32_t cap)
{
    o[0] = 0;
    static const char *const U[] = { " B", " KB", " MB", " GB" };
    int u = 0; uint64_t d = 1; while (u < 3 && b >= d * 1024) { d *= 1024; u++; }
    uint64_t ent = b / d, dec10 = (b % d) * 10 / d;
    numc(o, cap, ent);
    if (u && ent < 100) { cat(o, ",", cap); numc(o, cap, dec10); }
    cat(o, U[u], cap);
}
void gd_tiempo_txt(uint64_t s, char *o, uint32_t cap)
{
    o[0] = 0;
    if (s >= 3600) { numc(o, cap, s / 3600); cat(o, " h ", cap); numc(o, cap, s % 3600 / 60); cat(o, " min", cap); }
    else if (s >= 60) { numc(o, cap, s / 60); cat(o, " min ", cap); numc(o, cap, s % 60); cat(o, " s", cap); }
    else { numc(o, cap, s); cat(o, " s", cap); }
}

/* ---------------------------------------------------------------- el estado en texto */
static void guarda(void)                                                  /* con el cerrojo puesto */
{
    g_ver++;
    if (!O || !O->guarda) return;
    static char b[GD_MAX * (GD_URL_MAX + GD_NOMBRE_MAX + GD_RUTA_MAX + 120) + 8];
    uint32_t k = 0; b[0] = 0;
    cat(b, "gd1\n", sizeof b);
    for (int i = 0; i < GD_MAX; i++) {
        const struct gd *d = &g_d[i]; if (!d->usada) continue;
        int e = d->estado == GD_BAJANDO ? GD_ESPERA : d->estado;
        numc(b, sizeof b, d->id); cat(b, "\t", sizeof b); numc(b, sizeof b, (uint64_t)e); cat(b, "\t", sizeof b); numc(b, sizeof b, d->reanudable); cat(b, "\t", sizeof b);
        numc(b, sizeof b, d->total); cat(b, "\t", sizeof b); numc(b, sizeof b, d->hecho); cat(b, "\t", sizeof b);
        numc(b, sizeof b, (uint64_t)(d->creada > 0 ? d->creada : 0)); cat(b, "\t", sizeof b); numc(b, sizeof b, (uint64_t)(d->acabada > 0 ? d->acabada : 0)); cat(b, "\t", sizeof b);
        cat(b, d->nombre, sizeof b); cat(b, "\t", sizeof b); cat(b, d->ruta, sizeof b); cat(b, "\t", sizeof b); cat(b, d->url, sizeof b); cat(b, "\t", sizeof b);
        cat(b, d->err, sizeof b); cat(b, "\n", sizeof b);
    }
    k = sl(b);
    (void)O->guarda(b, k);
}
static void parte(const struct gd *d, char *o, uint32_t cap) { cpy(o, d->ruta, cap); cat(o, ".part", cap); }
int gd_carga(void)
{
    lk();
    if (g_cargado) { int n = 0; for (int i = 0; i < GD_MAX; i++) n += g_d[i].usada; ulk(); return n; }
    g_cargado = 1;
    uint32_t n = 0; char *t = O && O->lee ? O->lee(&n) : 0;
    int cuantas = 0;
    if (t && n >= 4 && t[0] == 'g' && t[1] == 'd' && t[2] == '1') {
        for (uint32_t i = 4; i < n && cuantas < GD_MAX; ) {
            uint32_t j = i; while (j < n && t[j] != '\n') j++;
            const char *c[11]; uint32_t cl[11]; int nc = 0; uint32_t a = i;
            for (uint32_t q = i; q <= j && nc < 11; q++) if (q == j || t[q] == '\t') { c[nc] = t + a; cl[nc] = q - a; nc++; a = q + 1; }
            if (nc >= 10) {
                struct gd *d = &g_d[cuantas]; for (uint32_t z = 0; z < sizeof *d; z++) ((uint8_t *)d)[z] = 0;
                char v[GD_URL_MAX]; const char *p;
#define CAMPO(k) (cpy(v, c[k], cl[k] + 1 < sizeof v ? cl[k] + 1 : sizeof v), v)
                p = CAMPO(0); d->id = (uint32_t)dec(&p);
                p = CAMPO(1); d->estado = (uint8_t)dec(&p); if (d->estado >= GD_N_ESTADOS || d->estado == GD_BAJANDO) d->estado = GD_ESPERA;
                p = CAMPO(2); d->reanudable = (uint8_t)dec(&p);
                p = CAMPO(3); d->total = dec(&p);
                p = CAMPO(4); d->hecho = dec(&p);
                p = CAMPO(5); d->creada = (int64_t)dec(&p);
                p = CAMPO(6); d->acabada = (int64_t)dec(&p);
                cpy(d->nombre, CAMPO(7), sizeof d->nombre); cpy(d->ruta, CAMPO(8), sizeof d->ruta); cpy(d->url, CAMPO(9), sizeof d->url);
                if (nc >= 11) cpy(d->err, CAMPO(10), sizeof d->err);
#undef CAMPO
                if (d->id && d->url[0] && d->ruta[0]) {
                    d->usada = 1;
                    if (d->estado != GD_HECHA && d->estado != GD_CANCELADA) {   /* lo guardado manda: el .part */
                        char pp[GD_RUTA_MAX + 8]; parte(d, pp, sizeof pp);
                        int64_t t2 = O->tam ? O->tam(pp) : -1;
                        d->hecho = t2 > 0 ? (uint64_t)t2 : 0;
                    }
                    if (d->id >= g_sig) g_sig = d->id + 1;
                    cuantas++;
                }
            }
            i = j + 1;
        }
    }
    if (t && O->libera) O->libera(t);
    g_ver++;
    ulk();
    return cuantas;
}

/* ---------------------------------------------------------------- la lista */
static struct gd *por_id(uint32_t id) { for (int i = 0; i < GD_MAX; i++) if (g_d[i].usada && g_d[i].id == id) return &g_d[i]; return 0; }
/* un nombre libre en la carpeta (ni el archivo ni su .part, ni el de otra descarga de la lista) */
static int ruta_ocupada(const char *r, const struct gd *yo)
{
    for (int i = 0; i < GD_MAX; i++) if (&g_d[i] != yo && g_d[i].usada && g_d[i].estado != GD_CANCELADA && iguales(g_d[i].ruta, r)) return 1;
    char p[GD_RUTA_MAX + 8]; cpy(p, r, sizeof p); cat(p, ".part", sizeof p);
    return O->tam(r) >= 0 || O->tam(p) >= 0;
}
static void ruta_libre(const char *nombre, char *o, uint32_t cap, const struct gd *yo)
{
    const char *dir = O->carpeta ? O->carpeta() : "/tmp";
    char base[GD_NOMBRE_MAX], ext[24] = ""; cpy(base, nombre, sizeof base);
    { uint32_t k = sl(base); while (k && base[k - 1] != '.') k--; if (k > 1 && sl(base) - k < sizeof ext - 1) { cpy(ext, base + k - 1, sizeof ext); base[k - 1] = 0; } }
    for (int v = 1; v < 1000; v++) {
        cpy(o, dir, cap); cat(o, "/", cap); cat(o, base, cap);
        if (v > 1) { cat(o, " (", cap); numc(o, cap, (uint64_t)v); cat(o, ")", cap); }
        cat(o, ext, cap);
        if (!ruta_ocupada(o, yo)) return;
    }
}
uint32_t gd_anade(const char *url)
{
    if (!url || !(pre_ci(url, "http://") || pre_ci(url, "https://")) || sl(url) >= GD_URL_MAX) return 0;
    gd_carga();
    lk();
    for (int i = 0; i < GD_MAX; i++) {                                    /* la misma, sin acabar: esa (y si estaba parada, sigue) */
        struct gd *d = &g_d[i];
        if (d->usada && iguales(d->url, url) && d->estado != GD_HECHA && d->estado != GD_CANCELADA) {
            if (d->estado == GD_PAUSA || d->estado == GD_ERROR) { d->estado = GD_ESPERA; d->intentos = 0; d->err[0] = 0; guarda(); }
            uint32_t id = d->id; ulk(); return id;
        }
    }
    int libre = -1; for (int i = 0; i < GD_MAX && libre < 0; i++) if (!g_d[i].usada) libre = i;
    if (libre < 0) {                                                      /* llena: fuera la acabada mas antigua */
        for (int i = 0; i < GD_MAX; i++) if (g_d[i].estado == GD_HECHA || g_d[i].estado == GD_CANCELADA) { if (libre < 0 || g_d[i].id < g_d[libre].id) libre = i; }
        if (libre < 0) { ulk(); return 0; }
    }
    struct gd *d = &g_d[libre]; for (uint32_t z = 0; z < sizeof *d; z++) ((uint8_t *)d)[z] = 0;
    d->usada = 1; d->id = g_sig++; d->estado = GD_ESPERA; d->reanudable = GD_REANUDA_NOSE;
    cpy(d->url, url, sizeof d->url); gd_nombre_de_url(url, d->nombre, sizeof d->nombre);
    ruta_libre(d->nombre, d->ruta, sizeof d->ruta, d);
    d->creada = ahora();
    uint32_t id = d->id; guarda(); ulk();
    return id;
}
int gd_pausa(uint32_t id)
{
    lk(); struct gd *d = por_id(id);
    int ok = d && (d->estado == GD_ESPERA || d->estado == GD_BAJANDO);
    if (ok) { d->parar = 1; d->estado = GD_PAUSA; d->vel = 0; guarda(); }
    ulk(); return ok ? 0 : -1;
}
int gd_reanuda(uint32_t id)
{
    lk(); struct gd *d = por_id(id);
    int ok = d && (d->estado == GD_PAUSA || d->estado == GD_ERROR);
    if (ok) { d->parar = 0; d->estado = GD_ESPERA; d->intentos = 0; d->err[0] = 0; d->sigue_ms = 0; guarda(); }
    ulk(); return ok ? 0 : -1;
}
int gd_cancela(uint32_t id)
{
    lk(); struct gd *d = por_id(id);
    int ok = d && d->estado != GD_HECHA && d->estado != GD_CANCELADA;
    if (ok) {
        d->parar = 1; d->estado = GD_CANCELADA; d->vel = 0; d->hecho = 0; d->vuelo = 0;
        if (!d->ocupada) { char p[GD_RUTA_MAX + 8]; parte(d, p, sizeof p); (void)O->borra(p); }   /* si se esta bajando, lo borra el trabajador */
        guarda();
    }
    ulk(); return ok ? 0 : -1;
}
int gd_quita(uint32_t id)
{
    lk(); struct gd *d = por_id(id);
    int ok = d && !d->ocupada;
    if (ok) {
        if (d->estado != GD_HECHA) { char p[GD_RUTA_MAX + 8]; parte(d, p, sizeof p); (void)O->borra(p); }
        d->usada = 0; guarda();
    }
    ulk(); return ok ? 0 : -1;
}
int gd_limpia(void)
{
    lk(); int n = 0;
    for (int i = 0; i < GD_MAX; i++) if (g_d[i].usada && !g_d[i].ocupada && (g_d[i].estado == GD_HECHA || g_d[i].estado == GD_CANCELADA)) { g_d[i].usada = 0; n++; }
    if (n) guarda();
    ulk(); return n;
}
int gd_pausa_todas(void) { int n = 0; for (int i = 0; i < GD_MAX; i++) if (g_d[i].usada && gd_pausa(g_d[i].id) == 0) n++; return n; }
int gd_reanuda_todas(void) { int n = 0; for (int i = 0; i < GD_MAX; i++) if (g_d[i].usada && g_d[i].estado == GD_PAUSA && gd_reanuda(g_d[i].id) == 0) n++; return n; }
static void foto(const struct gd *d, struct gd_info *o)
{
    o->id = d->id; o->estado = d->estado; o->reanudable = d->reanudable;
    cpy(o->url, d->url, sizeof o->url); cpy(o->nombre, d->nombre, sizeof o->nombre); cpy(o->ruta, d->ruta, sizeof o->ruta);
    o->total = d->total; o->hecho = d->hecho + (d->estado == GD_BAJANDO ? d->vuelo : 0);
    if (o->total && o->hecho > o->total) o->hecho = o->total;
    o->vel = d->estado == GD_BAJANDO ? d->vel : 0; o->creada = d->creada; o->acabada = d->acabada; cpy(o->err, d->err, sizeof o->err);
}
int gd_n(void) { int n = 0; for (int i = 0; i < GD_MAX; i++) n += g_d[i].usada; return n; }
int gd_info_i(int k, struct gd_info *o)
{
    lk();
    /* la mas nueva primero */
    int vistos = 0; uint32_t tope = 0xFFFFFFFFu;
    for (;;) {
        int mej = -1; for (int i = 0; i < GD_MAX; i++) if (g_d[i].usada && g_d[i].id < tope && (mej < 0 || g_d[i].id > g_d[mej].id)) mej = i;
        if (mej < 0) { ulk(); return -1; }
        if (vistos == k) { foto(&g_d[mej], o); ulk(); return 0; }
        vistos++; tope = g_d[mej].id;
    }
}
int gd_info_id(uint32_t id, struct gd_info *o) { lk(); struct gd *d = por_id(id); if (d) foto(d, o); ulk(); return d ? 0 : -1; }
uint32_t gd_por_url(const char *url) { lk(); uint32_t id = 0; for (int i = 0; i < GD_MAX; i++) if (g_d[i].usada && iguales(g_d[i].url, url) && g_d[i].id > id) id = g_d[i].id; ulk(); return id; }
int gd_activas(void) { int n = 0; for (int i = 0; i < GD_MAX; i++) if (g_d[i].usada && (g_d[i].estado == GD_ESPERA || g_d[i].estado == GD_BAJANDO)) n++; return n; }
uint64_t gd_vel_total(void) { uint64_t v = 0; for (int i = 0; i < GD_MAX; i++) if (g_d[i].usada && g_d[i].estado == GD_BAJANDO) v += g_d[i].vel; return v; }

/* ---------------------------------------------------------------- el trabajador */
static void vivo(void *a, uint64_t llegados, uint64_t total)
{
    struct gd *d = (struct gd *)a;
    lk();
    d->vuelo = llegados;
    if (total && !d->total) d->total = total;
    uint64_t t = ms(), b = d->hecho + llegados;
    if (!d->vel_t) { d->vel_t = t; d->vel_b = b; }
    else if (t - d->vel_t >= 500) {
        uint64_t v = (b - d->vel_b) * 1000 / (t - d->vel_t);
        d->vel = d->vel ? (uint32_t)((d->vel * 3 + v) / 4) : (uint32_t)v;
        d->vel_t = t; d->vel_b = b;
    }
    g_ver++;
    ulk();
}
static void acaba(struct gd *d)                                             /* con el cerrojo */
{
    char p[GD_RUTA_MAX + 8]; parte(d, p, sizeof p);
    if (O->tam(d->ruta) >= 0) { char r[GD_RUTA_MAX]; ruta_libre(d->nombre, r, sizeof r, d); cpy(d->ruta, r, sizeof d->ruta); }   /* alguien lo creo entretanto */
    if (O->renombra(p, d->ruta) != 0) { d->estado = GD_ERROR; cpy(d->err, "No se pudo poner el nombre final al archivo", sizeof d->err); return; }
    d->estado = GD_HECHA; d->acabada = ahora(); d->vel = 0; d->vuelo = 0; d->err[0] = 0;
    if (!d->total) d->total = d->hecho;
}
static void fallo(struct gd *d, const char *m, int reintenta)              /* con el cerrojo */
{
    d->vuelo = 0; d->vel = 0;
    if (reintenta && ++d->intentos < GD_INTENTOS) { d->estado = GD_ESPERA; d->sigue_ms = ms() + 1000u * (1u << d->intentos); cpy(d->err, m, sizeof d->err); return; }
    d->estado = GD_ERROR; cpy(d->err, m, sizeof d->err);
}
int gd_trabaja(void)
{
    if (!O) return 0;
    gd_carga();
    lk();
    struct gd *d = 0; uint64_t t = ms();
    for (int i = 0; i < GD_MAX; i++) {
        struct gd *x = &g_d[i];
        if (!x->usada || x->ocupada || (x->estado != GD_ESPERA && x->estado != GD_BAJANDO) || (x->sigue_ms && t < x->sigue_ms)) continue;
        if (!d || x->id < d->id) d = x;                                   /* la mas antigua primero */
    }
    if (!d) { ulk(); return 0; }
    d->ocupada = 1; d->parar = 0; d->estado = GD_BAJANDO; d->vuelo = 0; d->sigue_ms = 0;
    if (d->reanudable == GD_REANUDA_NO && d->hecho) d->hecho = 0;          /* sin trozos: empieza de nuevo */
    char url[GD_URL_MAX]; cpy(url, d->url, sizeof url);
    uint64_t desde = d->hecho; uint32_t cuanto = d->reanudable == GD_REANUDA_NO ? 0 : GD_TROZO;
    g_ver++;
    ulk();

    struct gd_resp r; for (uint32_t z = 0; z < sizeof r; z++) ((uint8_t *)&r)[z] = 0;
    int rc = O->pide(url, desde, cuanto, &d->parar, &r, vivo, d);

    lk();
    d->ocupada = 0; d->vuelo = 0;
    char p[GD_RUTA_MAX + 8]; parte(d, p, sizeof p);
    if (d->estado == GD_CANCELADA) { (void)O->borra(p); d->hecho = 0; guarda(); ulk(); if (O->suelta) O->suelta(&r); return 1; }
    if (d->estado == GD_PAUSA || d->parar) {                             /* pausa: lo que llego entero de un trozo, se guarda */
        if (d->estado != GD_PAUSA) d->estado = GD_PAUSA;
        if (rc == 0 && r.status == 206 && r.body && r.len && (!r.con_rango || r.inicio == desde) && O->escribe(p, desde, r.body, r.len) == 0) d->hecho = desde + r.len;
        guarda(); ulk(); if (O->suelta) O->suelta(&r); return 1;
    }
    if (rc != 0 || r.status == 0) {
        char m[120]; cpy(m, "Sin conexi\303\263n con el servidor", sizeof m); if (r.err[0]) { cat(m, " (", sizeof m); cat(m, r.err, sizeof m); cat(m, ")", sizeof m); }
        fallo(d, m, 1);
    } else if (r.status == 206) {
        if (r.con_rango && r.inicio != desde) fallo(d, "El servidor mand\303\263 otro trozo del archivo", 1);
        else {
            if (desde == 0 && r.nombre[0] && !iguales(r.nombre, d->nombre)) {   /* el nombre que dice el servidor (antes de escribir nada) */
                cpy(d->nombre, r.nombre, sizeof d->nombre); ruta_libre(d->nombre, d->ruta, sizeof d->ruta, d); parte(d, p, sizeof p);
            }
            if (r.len && O->escribe(p, desde, r.body, r.len) != 0) { fallo(d, "No se pudo escribir en la carpeta de descargas (\302\277est\303\241 llena?)", 0); }
            else {
                d->hecho = desde + r.len; d->reanudable = GD_REANUDA_SI; d->intentos = 0; d->err[0] = 0;
                if (r.total) d->total = r.total;
                if ((d->total && d->hecho >= d->total) || (!d->total && r.len < cuanto && !r.cortada)) acaba(d);
                else if (r.cortada) fallo(d, "La conexi\303\263n se cort\303\263: sigue donde iba", 1);
                else d->estado = GD_ESPERA;                                 /* el siguiente trozo */
            }
        }
    } else if (r.status == 200) {
        if (r.cortada) {
            d->reanudable = GD_REANUDA_NO;
            fallo(d, r.len >= GD_ENTERA_MAX - 1024 ? "Este servidor no deja bajar a trozos y el archivo es demasiado grande (m\303\241s de 128 MB)" : "La conexi\303\263n se cort\303\263 y este servidor no deja reanudar: se empieza de nuevo", r.len < GD_ENTERA_MAX - 1024);
            d->hecho = 0;
        } else {
            if (r.nombre[0] && !iguales(r.nombre, d->nombre)) { cpy(d->nombre, r.nombre, sizeof d->nombre); ruta_libre(d->nombre, d->ruta, sizeof d->ruta, d); parte(d, p, sizeof p); }
            if (O->escribe(p, 0, r.body ? r.body : (const uint8_t *)"", r.len) != 0) fallo(d, "No se pudo escribir en la carpeta de descargas (\302\277est\303\241 llena?)", 0);
            else {
                if (cuanto && d->reanudable != GD_REANUDA_SI) d->reanudable = GD_REANUDA_NO;   /* se pidio un trozo y llego todo */
                d->hecho = r.len; d->total = r.len; acaba(d);
            }
        }
    } else if (r.status == 416 && d->hecho && (!d->total || d->hecho >= d->total)) acaba(d);   /* ya estaba todo */
    else {
        char m[120]; cpy(m, "El servidor contest\303\263 ", sizeof m); numc(m, sizeof m, (uint64_t)r.status);
        cat(m, r.status == 404 ? " (no existe)" : r.status == 403 ? " (prohibido)" : r.status >= 500 ? " (fallo del servidor)" : "", sizeof m);
        fallo(d, m, r.status >= 500 || r.status == 429);
    }
    guarda();
    ulk();
    if (O->suelta) O->suelta(&r);
    return 1;
}
/* las pruebas: olvidar lo de memoria (como al apagar) */
void gd_prueba_olvida(void) { for (int i = 0; i < GD_MAX; i++) g_d[i].usada = 0; g_cargado = 0; g_sig = 1; g_ver++; }
