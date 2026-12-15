/* SOMA_698_CARATULAS: ver jt_caratula.h */
#include "jt_caratula.h"
#include "juegoteca.h"

static const struct jtc_ops *O;
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t k = 0; if (!cap) return; while (s && s[k] && k + 1 < cap) { d[k] = s[k]; k++; } d[k] = 0; }
static void cat_(char *d, const char *s, uint32_t cap) { uint32_t k = sl(d); while (s && *s && k + 1 < cap) d[k++] = *s++; if (k < cap) d[k] = 0; }
static int iguales(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static char minus(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static void lk(void) { if (O && O->cierra) O->cierra(); }
static void ulk(void) { if (O && O->abre) O->abre(); }

void jtc_pon_ops(const struct jtc_ops *o) { O = o; }

/* ================================================================ el indice */
struct jtc_e { int8_t consola; uint8_t mia, sin_alb; int16_t cat; uint32_t h, nh; char norm[56]; char ruta[200]; };   /* SOMA_739: h, nh = hash de la ruta y del nombre */   /* SOMA_739: h = hash de la ruta */   /* SOMA_732: mia = elegida a mano (gana) */
static struct jtc_e *g_e; static int g_ne; static volatile uint32_t g_ver = 1;
static int16_t g_por_cat[JT_CATALOGO_MAX]; static int g_por_cat_ok;   /* SOMA_717: la primera caratula de cada juego del catalogo */
static void por_cat_vacia(void) { for (int i = 0; i < JT_CATALOGO_MAX; i++) g_por_cat[i] = -1; g_por_cat_ok = 1; }

static void cache_vacia(void);
static volatile int g_anul_n;                                           /* SOMA_760: anulaciones del album por escribir */
/* SOMA_732_ARRANQUE: las ROM que ya se miraron y no tienen imagen al lado. Antes se preguntaba al disco (4 veces por ROM) cada vez
 * que cambiaba el indice, y con muchas ROM en el pendrive eso paraba la ventana y el sistema. Se vacia al buscar de nuevo */
#define SIN_LADO 2048
static uint32_t g_sin_lado[SIN_LADO]; static int g_sin_lado_n;
static uint32_t h_ruta(const char *r) { uint32_t h = 2166136261u; while (*r) { h ^= (uint8_t)*r++; h *= 16777619u; } return h ? h : 1; }
static int sin_lado(uint32_t h) { uint32_t j = h & (SIN_LADO - 1); for (int k = 0; k < SIN_LADO && g_sin_lado[j]; k++, j = (j + 1) & (SIN_LADO - 1)) if (g_sin_lado[j] == h) return 1; return 0; }
static void pon_sin_lado(uint32_t h)
{
    if (g_sin_lado_n >= SIN_LADO * 3 / 4) return;
    uint32_t j = h & (SIN_LADO - 1); while (g_sin_lado[j] && g_sin_lado[j] != h) j = (j + 1) & (SIN_LADO - 1);
    if (!g_sin_lado[j]) { g_sin_lado[j] = h; g_sin_lado_n++; }
}
/* SOMA_739_RAPIDO: las rutas del indice por su hash (antes, cada caratula nueva se comparaba con todas: con miles, segundos) */
#define JTC_HASH (JTC_MAX * 2)
static int16_t g_hidx[JTC_HASH], g_nidx[JTC_HASH]; static int g_hidx_ok;   /* por la ruta y por el nombre normalizado */
static void hidx_vacia(void) { for (int i = 0; i < JTC_HASH; i++) g_hidx[i] = g_nidx[i] = -1; g_hidx_ok = 1; }
void jtc_vacia(void) { lk(); g_ne = 0; g_ver++; cache_vacia(); por_cat_vacia(); hidx_vacia(); for (int i = 0; i < SIN_LADO; i++) g_sin_lado[i] = 0; g_sin_lado_n = 0; ulk(); }   /* los indices cambian: la cache tambien */
int jtc_n(void) { return g_ne; }
const char *jtc_ruta(int i) { return g_e && i >= 0 && i < g_ne ? g_e[i].ruta : ""; }
uint32_t jtc_version(void) { return g_ver; }

static const char *extension(const char *r)
{
    const char *e = 0; for (const char *p = r; *p; p++) { if (*p == '.') e = p + 1; else if (*p == '/') e = 0; }
    return e ? e : "";
}
int jtc_es_imagen(const char *ruta)
{
    char e[8]; uint32_t k = 0; const char *x = extension(ruta ? ruta : "");
    while (x[k] && k + 1 < sizeof e) { e[k] = minus(x[k]); k++; }
    e[k] = 0;
    if (x[k]) return 0;
    return iguales(e, "png") || iguales(e, "jpg") || iguales(e, "jpeg") || iguales(e, "webp") || iguales(e, "gif") || iguales(e, "bmp");   /* SOMA_721: las capturas de los juegos libres */
}
/* alguna carpeta de la ruta es de caratulas */
static int en_carpeta(const char *ruta)
{
    static const char *const N[] = { "caratulas", "caratula", "covers", "cover", "boxart", "boxarts", "named boxarts", "portadas", "box", "thumbnails", "libretro thumbnails" };
    const char *p = ruta;
    while (*p) {
        const char *ini = p; while (*p && *p != '/') p++;
        if (!*p) break;
        char c[64], n[64]; uint32_t k = 0; while (ini < p && k + 1 < sizeof c) c[k++] = *ini++;
        c[k] = 0; p++;
        jt_normaliza(c, n, sizeof n);
        for (unsigned i = 0; i < sizeof N / sizeof N[0]; i++) if (iguales(n, N[i])) return 1;
    }
    return 0;
}
int jtc_en_carpeta(const char *ruta) { return ruta && en_carpeta(ruta); }
static void base_sin_ext(const char *ruta, char *o, uint32_t cap)
{
    const char *b = ruta; for (const char *q = ruta; *q; q++) if (*q == '/') b = q + 1;
    cpy(o, b, cap);
    uint32_t k = sl(o); while (k && o[k - 1] != '.') k--;
    if (k > 1) o[k - 1] = 0;
}
/* SOMA_732_ROMS_UNA: la carpeta de ROM (las descargas van a <roms>/caratulas/<consola>) */
static char g_roms[64] = "/usuario/roms";
void jtc_pon_roms(const char *dir) { if (dir && sl(dir) < sizeof g_roms) cpy(g_roms, dir, sizeof g_roms); }
/* SOMA_732_CARATULA_MANUAL: las elegidas a mano van en <roms>/caratulas/mias/<consola>/ (una carpeta "mias" en la ruta) */
int jtc_es_mia_ruta(const char *ruta)
{
    const char *p = ruta;
    while (p && *p) {
        const char *ini = p; while (*p && *p != '/') p++;
        if (!*p) break;
        if (p - ini == 4 && minus(ini[0]) == 'm' && minus(ini[1]) == 'i' && minus(ini[2]) == 'a' && minus(ini[3]) == 's') return 1;
        p++;
    }
    return 0;
}
int jtc_es_mia(int i) { return g_e && i >= 0 && i < g_ne && g_e[i].mia; }
const char *jtc_carpeta_roms(void) { return g_roms; }
int jtc_anade(const char *ruta, int forzar)
{
    if (!ruta || !jtc_es_imagen(ruta) || sl(ruta) >= sizeof g_e[0].ruta) return 0;
    if (!forzar && !en_carpeta(ruta)) return 0;
    if (!g_e) { if (!O || !O->reserva) return 0; g_e = (struct jtc_e *)O->reserva((uint32_t)(JTC_MAX * sizeof *g_e)); if (!g_e) return 0; }
    int c = jt_consola_por_carpeta(ruta);
    char b[160]; base_sin_ext(ruta, b, sizeof b);
    struct jtc_e e; e.consola = (int8_t)c; e.cat = (int16_t)jt_busca_caratula(c, b);
    if (e.cat < 0) e.cat = (int16_t)jt_busca(c, b);                    /* SOMA_714: primero por su nombre exacto */
    jt_normaliza(b, e.norm, sizeof e.norm); cpy(e.ruta, ruta, sizeof e.ruta);
    e.mia = (uint8_t)jtc_es_mia_ruta(ruta); e.sin_alb = 0; e.h = h_ruta(ruta); e.nh = h_ruta(e.norm);
    if (!e.norm[0]) return 0;
    lk();
    if (!g_hidx_ok) hidx_vacia();
    uint32_t j = e.h & (JTC_HASH - 1);
    for (int k = 0; k < JTC_HASH && g_hidx[j] >= 0; k++, j = (j + 1) & (JTC_HASH - 1))
        if (g_e[g_hidx[j]].h == e.h && iguales(g_e[g_hidx[j]].ruta, ruta)) { ulk(); return 0; }
    int ok = g_ne < JTC_MAX;
    if (ok) {
        g_hidx[j] = (int16_t)g_ne;
        { uint32_t q = e.nh & (JTC_HASH - 1); while (g_nidx[q] >= 0) q = (q + 1) & (JTC_HASH - 1); g_nidx[q] = (int16_t)g_ne; }
        if (!g_por_cat_ok) por_cat_vacia();
        if (e.cat >= 0 && e.cat < JT_CATALOGO_MAX && (g_por_cat[e.cat] < 0 || e.mia)) g_por_cat[e.cat] = (int16_t)g_ne;
        g_e[g_ne++] = e; g_ver++;
    }
    ulk();
    return ok;
}
static int busca_ruta(const char *r)
{
    if (!g_hidx_ok || !g_e) return -1;
    uint32_t h = h_ruta(r), j = h & (JTC_HASH - 1);
    for (int k = 0; k < JTC_HASH && g_hidx[j] >= 0; k++, j = (j + 1) & (JTC_HASH - 1)) if (g_e[g_hidx[j]].h == h && iguales(g_e[g_hidx[j]].ruta, r)) return g_hidx[j];
    return -1;
}
/* SOMA_737_LISTA_ROMS: la imagen al lado de una ROM ("juego.png" junto a "juego.md"), mirando el disco; 1 y su ruta si esta.
 * Lo hace la busqueda de ROM (en su hilo) y al apuntar una ROM nueva; al pintar ya no se pregunta al disco (jtc_lado_en_disco(0)):
 * con cientos de ROM en un pendrive eran miles de consultas al USB al abrir Consolas */
static int g_lado_disco = 1;
void jtc_lado_en_disco(int on) { g_lado_disco = on; }
int jtc_lado_de(const char *rom, char *o, uint32_t cap)
{
    static const char *const X[] = { ".png", ".jpg", ".jpeg", ".webp", ".gif" };
    if (!rom || !rom[0] || !O || !O->tam) return 0;
    char r[220]; cpy(r, rom, sizeof r);
    uint32_t k = sl(r); while (k && r[k - 1] != '.' && r[k - 1] != '/') k--;
    if (!k || r[k - 1] != '.') return 0;
    r[k - 1] = 0; uint32_t m = sl(r);
    for (unsigned i = 0; i < sizeof X / sizeof X[0]; i++) { r[m] = 0; cat_(r, X[i], sizeof r); if (O->tam(r) > 0) { cpy(o, r, cap); return sl(r) < cap; } }
    return 0;
}
int jtc_busca(int consola, int cat, const char *rom)
{
    /* al lado de la ROM, con su nombre: lo que el jugador ha puesto a proposito gana */
    if (rom && rom[0] && O && O->tam) {
        static const char *const X[] = { ".png", ".jpg", ".jpeg", ".webp", ".gif" };
        char r[220]; cpy(r, rom, sizeof r);
        uint32_t k = sl(r); while (k && r[k - 1] != '.' && r[k - 1] != '/') k--;
        if (k && r[k - 1] == '.') {
            r[k - 1] = 0;
            uint32_t m = sl(r);
            for (unsigned i = 0; i < sizeof X / sizeof X[0]; i++) {    /* las del indice (las puestas a mano entran directamente) */
                r[m] = 0; cat_(r, X[i], sizeof r);
                { int j = busca_ruta(r); if (j >= 0) return j; }               /* SOMA_739: por su hash */
            }
            uint32_t h = h_ruta(rom);
            if (g_lado_disco && !sin_lado(h)) {                         /* SOMA_732: al disco, una vez por ROM (SOMA_737: si se deja) */
                for (unsigned i = 0; i < sizeof X / sizeof X[0]; i++) {
                    r[m] = 0; cat_(r, X[i], sizeof r);
                    if (O->tam(r) > 0 && jtc_anade(r, 1)) for (int j = g_ne - 1; j >= 0; j--) if (iguales(g_e[j].ruta, r)) return j;
                }
                pon_sin_lado(h);
            }
        }
    }
    if (!g_e) return -1;
    if (cat >= 0 && cat < JT_CATALOGO_MAX && g_por_cat_ok) {          /* SOMA_717: por el indice (antes, toda la lista por cada juego) */
        int i = g_por_cat[cat];
        if (i >= 0 && i < g_ne && (g_e[i].consola < 0 || g_e[i].consola == consola)) return i;
        if (i < 0) goto por_nombre;
    }
    if (cat >= 0) for (int i = 0; i < g_ne; i++) if (g_e[i].cat == cat && (g_e[i].consola < 0 || g_e[i].consola == consola)) return i;
por_nombre:
    if (rom && rom[0]) {
        char b[160], n[56]; base_sin_ext(rom, b, sizeof b); jt_normaliza(b, n, sizeof n);
        if (n[0] && g_hidx_ok) {                                       /* SOMA_739: por el hash del nombre (antes, todo el indice por ROM) */
            uint32_t h = h_ruta(n), q = h & (JTC_HASH - 1); int mejor = -1;
            for (int k = 0; k < JTC_HASH && g_nidx[q] >= 0; k++, q = (q + 1) & (JTC_HASH - 1)) {
                int i = g_nidx[q];
                if (i >= g_ne || g_e[i].nh != h || !(g_e[i].consola < 0 || g_e[i].consola == consola) || !iguales(g_e[i].norm, n)) continue;
                if (g_e[i].mia) return i;                              /* SOMA_732: primero las elegidas a mano */
                if (mejor < 0 || i < mejor) mejor = i;
            }
            if (mejor >= 0) return mejor;
        }
    }
    return -1;
}

/* ================================================================ reducir */
void jtc_encaja(int sw, int sh, int w, int h, int *dw, int *dh)
{
    if (sw <= 0 || sh <= 0 || w <= 0 || h <= 0) { *dw = *dh = 0; return; }
    /* cabe entera (contain); si casi llena, la llena (las cajas de 0,70 en una tarjeta de 0,78 no dejan bandas feas) */
    int64_t a = (int64_t)w * sh, b = (int64_t)h * sw;                 /* a > b: sobra ancho */
    if (a > b) { *dh = h; *dw = (int)((int64_t)sw * h / sh); if (*dw * 100 >= w * 90) *dw = w; }
    else { *dw = w; *dh = (int)((int64_t)sh * w / sw); if (*dh * 100 >= h * 90) *dh = h; }
    if (*dw < 1) *dw = 1;
    if (*dh < 1) *dh = 1;
}
/* media por areas (al reducir) y vecino mas cercano (al ampliar); el alfa se compone sobre el fondo oscuro de las tarjetas */
void jtc_escala(const uint32_t *src, int sw, int sh, uint32_t *dst, int dw, int dh)
{
    const uint32_t F = 0x0B0F17;
    for (int y = 0; y < dh; y++) {
        int y0 = (int)((int64_t)y * sh / dh), y1 = (int)((int64_t)(y + 1) * sh / dh); if (y1 <= y0) y1 = y0 + 1;
        if (y1 > sh) y1 = sh;
        for (int x = 0; x < dw; x++) {
            int x0 = (int)((int64_t)x * sw / dw), x1 = (int)((int64_t)(x + 1) * sw / dw); if (x1 <= x0) x1 = x0 + 1;
            if (x1 > sw) x1 = sw;
            uint32_t r = 0, g = 0, b = 0, n = 0;
            for (int yy = y0; yy < y1; yy++) {
                const uint32_t *f = src + (int64_t)yy * sw;
                for (int xx = x0; xx < x1; xx++) {
                    uint32_t p = f[xx], al = p >> 24;
                    if (al != 255) {                                  /* sobre el fondo */
                        uint32_t ia = 255 - al;
                        p = ((((p >> 16 & 255) * al + (F >> 16 & 255) * ia) / 255) << 16) | ((((p >> 8 & 255) * al + (F >> 8 & 255) * ia) / 255) << 8)
                          | (((p & 255) * al + (F & 255) * ia) / 255);
                    }
                    r += p >> 16 & 255; g += p >> 8 & 255; b += p & 255; n++;
                }
            }
            dst[(int64_t)y * dw + x] = 0xFF000000u | (r / n) << 16 | (g / n) << 8 | (b / n);
        }
    }
}

/* ================================================================ la cache */
/* SOMA_760_CARATULAS_YA: hasta JTC_CACHE_MAX huecos (los que quepan en la memoria que se le da), buscados por una tabla (antes se
 * recorrian todos en cada consulta), y cada uno con su prioridad: 2 se esta viendo, 1 cerca de lo que se ve, 0 en reposo */
struct jtc_c { int16_t idx, w, h, iw, ih, sig; uint8_t est, prio; uint32_t uso, cuadro; uint32_t *px; };
#define JTC_CUBOS 4096
static struct jtc_c g_c[JTC_CACHE_MAX];
static int16_t g_cubo[JTC_CUBOS]; static int g_cubos_ok;
static int g_ncache = JTC_CACHE, g_libres = JTC_CACHE;
static uint32_t g_uso, g_cuadro = 1; static volatile int g_nuevo;

void jtc_cuadro(void) { g_cuadro++; }
int jtc_cache_cabe(void) { return g_ncache; }
static uint32_t cubo_de(int i, int w, int h) { uint32_t k = (uint32_t)i * 2654435761u ^ (uint32_t)w * 40503u ^ (uint32_t)h * 9973u; return (k ^ k >> 13) & (JTC_CUBOS - 1); }
static void cubos_init(void)
{
    for (int k = 0; k < JTC_CUBOS; k++) g_cubo[k] = -1;
    for (int k = 0; k < JTC_CACHE_MAX; k++) g_c[k].sig = -1;
    g_cubos_ok = 1;
}
static void cubo_pon(struct jtc_c *c) { uint32_t b = cubo_de(c->idx, c->w, c->h); c->sig = g_cubo[b]; g_cubo[b] = (int16_t)(c - g_c); }
static void cubo_quita(struct jtc_c *c)
{
    uint32_t b = cubo_de(c->idx, c->w, c->h); int16_t me = (int16_t)(c - g_c);
    for (int16_t *q = &g_cubo[b]; *q >= 0; q = &g_c[*q].sig) if (*q == me) { *q = c->sig; break; }
    c->sig = -1;
}
static void hueco_suelta(struct jtc_c *c)                              /* con el cerrojo */
{
    if (c->est == JTC_NADA) return;
    cubo_quita(c);
    if (c->px && O && O->libera) O->libera(c->px);
    c->px = 0; c->est = JTC_NADA; g_libres++;
}
static void cache_vacia(void)                                          /* con el cerrojo puesto */
{
    if (!g_cubos_ok) cubos_init();
    for (int k = 0; k < JTC_CACHE_MAX; k++) { if (g_c[k].est != JTC_NADA) hueco_suelta(&g_c[k]); else if (g_c[k].px && O && O->libera) { O->libera(g_c[k].px); g_c[k].px = 0; } }
    g_libres = g_ncache;
}
void jtc_pon_memoria(uint64_t bytes)
{
    uint64_t n = bytes / (156u * 200u * 4u);                              /* las tarjetas de la cuadricula */
    if (n > JTC_CACHE_MAX) n = JTC_CACHE_MAX;
    lk();
    if ((int)n > g_ncache) { g_libres += (int)n - g_ncache; g_ncache = (int)n; }   /* solo crece (encoger obligaria a sacar) */
    ulk();
}
static struct jtc_c *slot(int i, int w, int h)
{
    if (!g_cubos_ok) cubos_init();
    for (int16_t k = g_cubo[cubo_de(i, w, h)]; k >= 0; k = g_c[k].sig)
        if (g_c[k].est != JTC_NADA && g_c[k].idx == i && g_c[k].w == w && g_c[k].h == h) return &g_c[k];
    return 0;
}
/* un hueco para una caratula nueva con esa prioridad, o 0. Nunca se saca lo que se pinta en este cuadro ni lo que se esta haciendo;
 * lo que se ve puede sacar cualquier otra cosa (la menos usada); lo de cerca, lo que lleva unos cuadros sin pintarse; lo de
 * reposo, solo huecos libres */
static struct jtc_c *hueco(int prio)
{
    struct jtc_c *v = 0;
    for (int k = 0; k < g_ncache; k++) {
        struct jtc_c *c = &g_c[k];
        if (c->est == JTC_NADA) { v = c; break; }
        if (prio == 0 || c->est == JTC_HACIENDO || c->cuadro == g_cuadro) continue;
        if (c->est == JTC_PIDE && c->prio >= prio) continue;
        if (prio == 1 && c->cuadro + 2 > g_cuadro) continue;
        if (!v || c->uso < v->uso) v = c;
    }
    if (!v) return 0;
    if (v->est != JTC_NADA) hueco_suelta(v);
    g_libres--;
    return v;
}
static struct jtc_c *pide(int i, int w, int h, int prio)              /* con el cerrojo */
{
    struct jtc_c *v = hueco(prio);
    if (!v) return 0;
    v->px = 0; v->idx = (int16_t)i; v->w = (int16_t)w; v->h = (int16_t)h; v->est = JTC_PIDE; v->prio = (uint8_t)prio; v->iw = v->ih = 0; v->cuadro = 0;
    cubo_pon(v);
    return v;
}
int jtc_estado(int i, int w, int h)
{
    lk(); struct jtc_c *s = slot(i, w, h); int e = s ? s->est : JTC_NADA; ulk();
    return e;
}
const uint32_t *jtc_imagen(int i, int w, int h, int *iw, int *ih)
{
    if (i < 0 || i >= g_ne || w <= 0 || h <= 0) return 0;
    lk();
    struct jtc_c *s = slot(i, w, h);
    if (!s && !(s = pide(i, w, h, 2))) { ulk(); return 0; }
    if (s->est == JTC_PIDE && s->prio < 2) s->prio = 2;                   /* SOMA_760: pedida por adelantado y ya se ve: la primera */
    s->uso = ++g_uso; s->cuadro = g_cuadro;
    const uint32_t *p = s->est == JTC_LISTA ? s->px : 0;
    if (p) { *iw = s->iw; *ih = s->ih; }
    ulk();
    return p;
}
void jtc_precarga(int i, int w, int h, int prio)
{
    if (i < 0 || i >= g_ne || w <= 0 || h <= 0) return;
    if (prio < 0) prio = 0;
    if (prio > 1) prio = 1;
    lk();
    if (!prio && g_e[i].sin_alb) { ulk(); return; }                      /* en reposo solo del album: esa no esta (aun) */
    struct jtc_c *s = slot(i, w, h);
    if (s) {
        if (s->est == JTC_PIDE && s->prio < prio) s->prio = (uint8_t)prio;
        if (prio) s->uso = ++g_uso;                                       /* lo de cerca no se saca enseguida */
    } else if (prio || g_libres > 0) {
        s = pide(i, w, h, prio);
        if (s) s->uso = prio ? ++g_uso : 0;                               /* lo de reposo, lo primero que se saca */
    }
    ulk();
}
int jtc_nuevo(void) { int n = g_nuevo; g_nuevo = 0; return n; }
int jtc_hay_nuevo(void) { return g_nuevo; }                            /* SOMA_802: sin gastarlo */

/* leer y decodificar una (fuera del cerrojo): pixeles ya encajados, o 0 */
/* SOMA_739_RAPIDO: las miniaturas. <dir>/<hash de la ruta>.smi: "SMI1", ancho y alto (16 bits), el tamano de la caratula de la
 * que sale (32 bits: si cambia, se hace de nuevo) y los puntos en RGB565. Se leen sin decodificar nada */
static char g_mini[96]; static volatile uint32_t g_mini_hechas, g_mini_leidas;
void jtc_pon_miniaturas(const char *dir) { cpy(g_mini, dir ? dir : "", sizeof g_mini); if (g_mini[0] && O && O->carpeta) O->carpeta(g_mini); }
uint32_t jtc_miniaturas_hechas(void) { return g_mini_hechas; }
uint32_t jtc_miniaturas_leidas(void) { return g_mini_leidas; }
static void mini_ruta(const char *ruta, char *o, uint32_t cap)
{
    static const char H[] = "0123456789abcdef";
    uint32_t a = h_ruta(ruta), b = 5381; for (const char *p = ruta; *p; p++) b = b * 33 + (uint8_t)*p;
    char n[20]; for (int i = 0; i < 8; i++) { n[i] = H[(a >> (28 - 4 * i)) & 15]; n[8 + i] = H[(b >> (28 - 4 * i)) & 15]; }
    n[16] = 0;
    cpy(o, g_mini, cap); cat_(o, "/", cap); cat_(o, n, cap); cat_(o, ".smi", cap);
}
static uint32_t *mini_lee(const char *ruta, int64_t t, int *sw, int *sh)
{
    char m[160]; mini_ruta(ruta, m, sizeof m);
    int64_t mt = O->tam(m);
    if (mt < 12 || mt > 12 + JTC_MINI_W * JTC_MINI_H * 2) return 0;
    uint8_t *d = (uint8_t *)O->reserva((uint32_t)mt);
    if (!d) return 0;
    uint32_t *px = 0;
    if (O->trozo(m, 0, d, (uint32_t)mt) == 0 && d[0] == 'S' && d[1] == 'M' && d[2] == 'I' && d[3] == '1') {
        int w = d[4] | d[5] << 8, h = d[6] | d[7] << 8; uint32_t src = (uint32_t)(d[8] | d[9] << 8 | d[10] << 16 | (uint32_t)d[11] << 24);
        if (w > 0 && h > 0 && w <= JTC_MINI_W && h <= JTC_MINI_H && src == (uint32_t)t && mt == 12 + (int64_t)w * h * 2 && (px = (uint32_t *)O->reserva((uint32_t)(w * h * 4))) != 0) {
            for (int i = 0; i < w * h; i++) {
                uint32_t v = (uint32_t)(d[12 + 2 * i] | d[13 + 2 * i] << 8), r = (v >> 11) & 31, g = (v >> 5) & 63, b = v & 31;
                px[i] = 0xFF000000u | ((r << 3 | r >> 2) << 16) | ((g << 2 | g >> 4) << 8) | (b << 3 | b >> 2);
            }
            *sw = w; *sh = h; g_mini_leidas++;
        }
    }
    O->libera(d);
    return px;
}
static void mini_escribe(const char *ruta, int64_t t, const uint32_t *px, int w, int h)
{
    if (!O->escribe || w <= 0 || h <= 0 || w > JTC_MINI_W || h > JTC_MINI_H) return;
    uint8_t *d = (uint8_t *)O->reserva((uint32_t)(12 + w * h * 2));
    if (!d) return;
    d[0] = 'S'; d[1] = 'M'; d[2] = 'I'; d[3] = '1'; d[4] = (uint8_t)w; d[5] = (uint8_t)(w >> 8); d[6] = (uint8_t)h; d[7] = (uint8_t)(h >> 8);
    d[8] = (uint8_t)t; d[9] = (uint8_t)(t >> 8); d[10] = (uint8_t)(t >> 16); d[11] = (uint8_t)(t >> 24);
    for (int i = 0; i < w * h; i++) {
        uint32_t c = px[i], a = c >> 24, r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255;
        if (a < 255) { r = r * a / 255 + 0x15 * (255 - a) / 255; g = g * a / 255 + 0x1E * (255 - a) / 255; b = b * a / 255 + 0x2E * (255 - a) / 255; }   /* sobre el fondo de las tarjetas */
        uint32_t v = (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3);
        d[12 + 2 * i] = (uint8_t)v; d[13 + 2 * i] = (uint8_t)(v >> 8);
    }
    char m[160]; mini_ruta(ruta, m, sizeof m);
    if (O->escribe(m, d, (uint32_t)(12 + w * h * 2)) == 0) g_mini_hechas++;
    O->libera(d);
}
/* ---------------------------------------------------------------- SOMA_760_CARATULAS_YA: el album
 * <prefijo>.alb: "SALB", version (1) y 8 bytes a 0; detras, las tarjetas seguidas (RGB565, w x h, con trama para que no se vean
 * escalones en los degradados). <prefijo>.idx: "SIDX", version (1) y un registro de 28 bytes por tarjeta: hash de la ruta (dos de 32
 * bits, como las miniaturas), tamano del archivo de la caratula (0 = anulada), donde empieza en el album, el tamano de la tarjeta
 * que se pidio y el de la imagen que cabe en ella (16 bits cada uno) y una suma de control. Los dos solo crecen (se anade al final): si se corta la luz a medias, el registro que no cuadra se ignora y esa tarjeta se
 * hace otra vez. Un registro posterior con la misma ruta y tamano de tarjeta gana (la caratula cambio). */
struct alb_e { uint32_t a, b, src, off; uint16_t w, h, iw, ih; };     /* w x h: la tarjeta; iw x ih: la imagen (cabe en ella) */
#define ALB_REG 28
#define ALB_TAB 65536
static char g_alb[96];
static struct alb_e *g_ae; static int g_an;
static int32_t *g_atab;                                                  /* entrada + 1, 0 = libre */
static volatile int g_alb_est;                                           /* 0 sin cargar, 2 cargandose, 1 listo, -1 sin album */
static uint64_t g_alb_tam; static volatile int g_alb_ocupado;           /* solo el que escribe toca g_alb_tam */
void jtc_pon_album(const char *prefijo)
{
    cpy(g_alb, prefijo ? prefijo : "", sizeof g_alb);
    __atomic_store_n(&g_alb_est, 0, __ATOMIC_RELEASE);
}
int jtc_album_n(void) { return g_alb_est == 1 ? g_an : 0; }
static void alb_nombre(const char *ext, char *o, uint32_t cap) { cpy(o, g_alb, cap); cat_(o, ext, cap); }
static uint32_t le32_(const uint8_t *d) { return (uint32_t)d[0] | (uint32_t)d[1] << 8 | (uint32_t)d[2] << 16 | (uint32_t)d[3] << 24; }
static void pon32(uint8_t *d, uint32_t v) { d[0] = (uint8_t)v; d[1] = (uint8_t)(v >> 8); d[2] = (uint8_t)(v >> 16); d[3] = (uint8_t)(v >> 24); }
static void hashes(const char *ruta, uint32_t *a, uint32_t *b) { *a = h_ruta(ruta); uint32_t x = 5381; for (const char *p = ruta; *p; p++) x = x * 33 + (uint8_t)*p; *b = x; }
static uint32_t alb_chk(const struct alb_e *e) { return (e->a ^ e->b * 3u ^ e->src * 5u ^ e->off * 7u ^ ((uint32_t)e->w << 16 | e->h) * 11u ^ ((uint32_t)e->iw << 16 | e->ih) * 13u) + 0x5A17u; }
static void alb_reg(const struct alb_e *e, uint8_t *r)
{
    pon32(r, e->a); pon32(r + 4, e->b); pon32(r + 8, e->src); pon32(r + 12, e->off);
    r[16] = (uint8_t)e->w; r[17] = (uint8_t)(e->w >> 8); r[18] = (uint8_t)e->h; r[19] = (uint8_t)(e->h >> 8);
    r[20] = (uint8_t)e->iw; r[21] = (uint8_t)(e->iw >> 8); r[22] = (uint8_t)e->ih; r[23] = (uint8_t)(e->ih >> 8); pon32(r + 24, alb_chk(e));
}
static uint32_t alb_pos(uint32_t a, uint32_t b, int w, int h) { uint32_t k = a ^ b * 0x9E3779B1u ^ (uint32_t)w * 40503u ^ (uint32_t)h * 9973u; return (k ^ k >> 15) & (ALB_TAB - 1); }
static void alb_mete(const struct alb_e *e)                             /* con el cerrojo (o antes de publicar el album) */
{
    uint32_t j = alb_pos(e->a, e->b, e->w, e->h);
    for (int k = 0; k < ALB_TAB; k++, j = (j + 1) & (ALB_TAB - 1)) {
        int32_t v = g_atab[j];
        if (!v) { if (g_an >= JTC_ALB_MAX) return; g_ae[g_an] = *e; g_atab[j] = ++g_an; return; }
        struct alb_e *x = &g_ae[v - 1];
        if (x->a == e->a && x->b == e->b && x->w == e->w && x->h == e->h) { *x = *e; return; }   /* la nueva gana */
    }
}
static const struct alb_e *alb_busca(uint32_t a, uint32_t b, int w, int h)   /* con el cerrojo */
{
    if (g_alb_est != 1) return 0;
    uint32_t j = alb_pos(a, b, w, h);
    for (int k = 0; k < ALB_TAB; k++, j = (j + 1) & (ALB_TAB - 1)) {
        int32_t v = g_atab[j];
        if (!v) return 0;
        const struct alb_e *x = &g_ae[v - 1];
        if (x->a == a && x->b == b && x->w == w && x->h == h) return x->src ? x : 0;   /* src 0: anulada */
    }
    return 0;
}
/* 1 listo, 0 lo esta cargando otro hilo (que espere), -1 no hay album */
static int alb_asegura(void)
{
    int e = __atomic_load_n(&g_alb_est, __ATOMIC_ACQUIRE);
    if (e != 0) return e == 2 ? 0 : e;
    if (!__atomic_compare_exchange_n(&g_alb_est, &(int){0}, 2, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return 0;
    int r = -1;
    if (g_alb[0] && O && O->anade && O->escribe && O->tam && O->trozo && O->reserva) {
        char fa[110], fi[110]; alb_nombre(".alb", fa, sizeof fa); alb_nombre(".idx", fi, sizeof fi);
        if (!g_ae) g_ae = (struct alb_e *)O->reserva((uint32_t)(JTC_ALB_MAX * sizeof *g_ae));
        if (!g_atab) g_atab = (int32_t *)O->reserva((uint32_t)(ALB_TAB * sizeof *g_atab));
        if (g_ae && g_atab) {
            for (int k = 0; k < ALB_TAB; k++) g_atab[k] = 0;
            g_an = 0;
            int64_t ta = O->tam(fa), ti = O->tam(fi);
            uint8_t cab[16];
            int ok = ta >= 16 && ti >= 8 && O->trozo(fa, 0, cab, 16) == 0 && cab[0] == 'S' && cab[1] == 'A' && cab[2] == 'L' && cab[3] == 'B' && le32_(cab + 4) == 1;
            uint8_t *d = 0;
            if (ok) {
                if (ti > 8 + (int64_t)JTC_ALB_MAX * ALB_REG) ti = 8 + (int64_t)JTC_ALB_MAX * ALB_REG;
                d = (uint8_t *)O->reserva((uint32_t)ti);
                ok = d && O->trozo(fi, 0, d, (uint32_t)ti) == 0 && d[0] == 'S' && d[1] == 'I' && d[2] == 'D' && d[3] == 'X' && le32_(d + 4) == 1;
            }
            if (ok) {
                for (int64_t q = 8; q + ALB_REG <= ti; q += ALB_REG) {
                    struct alb_e x; x.a = le32_(d + q); x.b = le32_(d + q + 4); x.src = le32_(d + q + 8); x.off = le32_(d + q + 12);
                    x.w = (uint16_t)(d[q + 16] | d[q + 17] << 8); x.h = (uint16_t)(d[q + 18] | d[q + 19] << 8);
                    x.iw = (uint16_t)(d[q + 20] | d[q + 21] << 8); x.ih = (uint16_t)(d[q + 22] | d[q + 23] << 8);
                    if (le32_(d + q + 24) != alb_chk(&x) || !x.w || !x.h || x.w > JTC_MINI_W || x.h > JTC_MINI_H || x.off < 16
                        || (x.src && (!x.iw || !x.ih || x.iw > x.w || x.ih > x.h || (uint64_t)x.off + (uint64_t)x.iw * x.ih * 2u > (uint64_t)ta))) continue;   /* a medias o roto: se hara otra vez */
                    alb_mete(&x);
                }
                g_alb_tam = (uint64_t)ta;
                r = 1;
                int64_t sobra = (ti - 8) % ALB_REG;                      /* un registro cortado al final: se rellena para que los */
                if (sobra) {                                             /* siguientes queden alineados (el relleno no cuadra: se ignora) */
                    uint8_t rr[ALB_REG]; for (int k = 0; k < ALB_REG; k++) rr[k] = 0xFF;
                    if (O->anade(fi, rr, (uint32_t)(ALB_REG - sobra)) != 0) r = -1;
                }
            } else {                                                     /* no hay (o no se entiende): uno nuevo */
                uint8_t ca[16] = { 'S', 'A', 'L', 'B', 1, 0, 0, 0 }, ci[8] = { 'S', 'I', 'D', 'X', 1, 0, 0, 0 };
                for (int k = 8; k < 16; k++) ca[k] = 0;
                if (O->escribe(fa, ca, 16) == 0 && O->escribe(fi, ci, 8) == 0) { g_alb_tam = 16; r = 1; }
            }
            if (d) O->libera(d);
        }
    }
    __atomic_store_n(&g_alb_est, r, __ATOMIC_RELEASE);
    return r;
}
/* de RGB565 (con la trama deshecha por la media) a lo que se pinta */
static uint32_t *alb_lee(const struct alb_e *e)
{
    char fa[110]; alb_nombre(".alb", fa, sizeof fa);
    uint32_t n = (uint32_t)e->iw * e->ih;
    uint8_t *d = (uint8_t *)O->reserva(n * 2u);
    uint32_t *px = d ? (uint32_t *)O->reserva(n * 4u) : 0;
    if (!px || O->trozo(fa, e->off, d, n * 2u) != 0) { if (px) O->libera(px); px = 0; }
    else for (uint32_t i = 0; i < n; i++) {
        uint32_t v = (uint32_t)(d[2 * i] | d[2 * i + 1] << 8), r = (v >> 11) & 31, g = (v >> 5) & 63, b = v & 31;
        px[i] = 0xFF000000u | ((r << 3 | r >> 2) << 16) | ((g << 2 | g >> 4) << 8) | (b << 3 | b >> 2);
    }
    if (d) O->libera(d);
    if (px) g_mini_leidas++;
    return px;
}
/* guardar una tarjeta hecha. Si otro hilo esta escribiendo, se deja (se guardara la proxima vez que se haga) */
static void anula_escribe_todas(void);
static void alb_guarda(uint32_t a, uint32_t b, uint32_t src, int tw, int th, const uint32_t *px, int w, int h)
{
    if (alb_asegura() != 1 || w <= 0 || h <= 0 || w > tw || h > th || tw > JTC_MINI_W || th > JTC_MINI_H || !src) return;
    if (__atomic_exchange_n(&g_alb_ocupado, 1, __ATOMIC_ACQ_REL)) return;
    static const uint8_t BAYER[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
    uint32_t n = (uint32_t)w * (uint32_t)h;
    uint8_t *d = (uint8_t *)O->reserva(n * 2u);
    if (d && g_alb_tam + n * 2u < 0xFFFFFFF0ull) {
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            uint32_t c = px[y * w + x], t = BAYER[(y & 3) * 4 + (x & 3)];
            uint32_t r = (c >> 16 & 255) + (t >> 1), g = (c >> 8 & 255) + (t >> 2), bb = (c & 255) + (t >> 1);   /* trama de media unidad */
            if (r > 255) r = 255;
            if (g > 255) g = 255;
            if (bb > 255) bb = 255;
            uint32_t v = (r >> 3) << 11 | (g >> 2) << 5 | (bb >> 3), i = (uint32_t)(y * w + x);
            d[2 * i] = (uint8_t)v; d[2 * i + 1] = (uint8_t)(v >> 8);
        }
        char fa[110], fi[110]; alb_nombre(".alb", fa, sizeof fa); alb_nombre(".idx", fi, sizeof fi);
        struct alb_e e; e.a = a; e.b = b; e.src = src; e.off = (uint32_t)g_alb_tam; e.w = (uint16_t)tw; e.h = (uint16_t)th; e.iw = (uint16_t)w; e.ih = (uint16_t)h;
        anula_escribe_todas();                                           /* lo olvidado, antes que lo nuevo (si no, ganaria la anulacion) */
        if (O->anade(fa, d, n * 2u) == 0) {
            g_alb_tam += n * 2u;
            uint8_t r[ALB_REG]; alb_reg(&e, r);
            if (O->anade(fi, r, ALB_REG) == 0) { lk(); alb_mete(&e); ulk(); g_mini_hechas++; }
        } else {                                                         /* a medias: donde acaba de verdad */
            int64_t t = O->tam(fa); if (t >= 16) g_alb_tam = (uint64_t)t;
        }
    }
    if (d) O->libera(d);
    __atomic_store_n(&g_alb_ocupado, 0, __ATOMIC_RELEASE);
}
/* una caratula que SOMA reescribe en el mismo sitio (la que eliges tu, o una descarga encima de otra): fuera del album y de la cache.
 * En memoria en el momento; en el disco, un registro con tamano de origen 0 en el indice, que lo escribe el hilo de las caratulas */
#define ANUL_Q 64
static struct { uint32_t a, b; uint16_t w, h; } g_anul[ANUL_Q];
void jtc_olvida(const char *ruta)
{
    if (!ruta || !ruta[0]) return;
    uint32_t a, b; hashes(ruta, &a, &b);
    lk();
    if (g_alb_est == 1)
        for (int k = 0; k < g_an; k++) if (g_ae[k].a == a && g_ae[k].b == b && g_ae[k].src) {
            g_ae[k].src = 0;
            if (g_anul_n < ANUL_Q) { g_anul[g_anul_n].a = a; g_anul[g_anul_n].b = b; g_anul[g_anul_n].w = g_ae[k].w; g_anul[g_anul_n].h = g_ae[k].h; g_anul_n++; }
        }
    int i = busca_ruta(ruta);
    if (i >= 0) for (int k = 0; k < g_ncache; k++) if (g_c[k].est != JTC_NADA && g_c[k].est != JTC_HACIENDO && g_c[k].idx == i) hueco_suelta(&g_c[k]);
    g_nuevo = 1;
    ulk();
}
/* empezar el album de cero (las caratulas se cambiaron desde fuera de SOMA con el mismo nombre): lo hace el hilo de las caratulas */
static volatile int g_alb_vaciar;
void jtc_album_vacia(void)
{
    lk(); cache_vacia(); g_alb_vaciar = 1; g_nuevo = 1; ulk();
}
static void anula_escribe_todas(void)                                   /* con g_alb_ocupado: siempre antes que un registro nuevo */
{
    char fi[110]; alb_nombre(".idx", fi, sizeof fi);
    for (;;) {
        lk(); int n = g_anul_n; struct alb_e e;
        if (n) { e.a = g_anul[n - 1].a; e.b = g_anul[n - 1].b; e.w = g_anul[n - 1].w; e.h = g_anul[n - 1].h; g_anul_n = n - 1; }
        ulk();
        if (!n) return;
        e.src = 0; e.off = 16; e.iw = e.ih = 0;
        uint8_t r[ALB_REG]; alb_reg(&e, r);
        (void)O->anade(fi, r, ALB_REG);
    }
}
static int alb_anula_escribe(void)                                      /* el hilo de las caratulas: 1 si hizo algo */
{
    if (g_alb_vaciar) {
        if (__atomic_exchange_n(&g_alb_ocupado, 1, __ATOMIC_ACQ_REL)) return 0;
        char fa[110], fi[110]; alb_nombre(".alb", fa, sizeof fa); alb_nombre(".idx", fi, sizeof fi);
        uint8_t ca[16] = { 'S', 'A', 'L', 'B', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, ci[8] = { 'S', 'I', 'D', 'X', 1, 0, 0, 0 };
        if (O && O->escribe && g_alb[0]) { (void)O->escribe(fa, ca, 16); (void)O->escribe(fi, ci, 8); }
        lk(); g_alb_vaciar = 0; g_anul_n = 0; if (g_alb_est == 1) { for (int k = 0; k < ALB_TAB; k++) g_atab[k] = 0; g_an = 0; g_alb_tam = 16; } ulk();
        __atomic_store_n(&g_alb_ocupado, 0, __ATOMIC_RELEASE);
        return 1;
    }
    if (!g_anul_n || g_alb_est != 1) return 0;
    if (__atomic_exchange_n(&g_alb_ocupado, 1, __ATOMIC_ACQ_REL)) return 0;
    anula_escribe_todas();
    __atomic_store_n(&g_alb_ocupado, 0, __ATOMIC_RELEASE);
    return 1;
}

static uint32_t *prepara(const char *ruta, int w, int h, int *iw, int *ih, int *aplaza, int solo_album)
{
    if (!O || !O->tam || !O->trozo || !O->decodifica || !O->reserva) return 0;
    int peque = w <= JTC_MINI_W && h <= JTC_MINI_H;
    uint32_t ha, hb; hashes(ruta, &ha, &hb);
    int alb = peque ? alb_asegura() : -1;                                /* SOMA_760: del album, sin buscar en carpetas */
    if (alb == 0) { *aplaza = 1; return 0; }
    if (alb == 1) {
        lk(); const struct alb_e *e = alb_busca(ha, hb, w, h); struct alb_e c; if (e) c = *e;
        const struct alb_e *r = e ? 0 : (w < 156 || h < 200) ? alb_busca(ha, hb, 156, 200) : 0; struct alb_e cr; if (r) cr = *r;
        ulk();
        if (e) {
            uint32_t *px = alb_lee(&c);
            if (px) { *iw = c.iw; *ih = c.ih; return px; }
        } else if (r) {                                                  /* la de la cuadricula, mas pequena (la lista) */
            uint32_t *g = alb_lee(&cr);
            if (g) {
                int dw, dh; jtc_encaja(cr.iw, cr.ih, w, h, &dw, &dh);
                uint32_t *px = (uint32_t *)O->reserva((uint32_t)(dw * dh * 4));
                if (px) jtc_escala(g, cr.iw, cr.ih, px, dw, dh);
                O->libera(g);
                if (px) { *iw = dw; *ih = dh; alb_guarda(ha, hb, cr.src, w, h, px, dw, dh); return px; }
            }
        }
    }
    if (solo_album) { *aplaza = 2; return 0; }                           /* SOMA_760: en reposo no se toca el original (carpetas enormes) */
    int64_t t = O->tam(ruta);
    if (t <= 8 || t > (int64_t)JTC_ARCHIVO_MAX) return 0;
    uint32_t *res = 0, *px = 0; int sw = 0, sh = 0, de_mini = 0;
    int usa_mini = g_mini[0] && peque;                                   /* SOMA_739: las tarjetas, de la miniatura */
    if (usa_mini && (px = mini_lee(ruta, t, &sw, &sh)) != 0) de_mini = 1;
    uint8_t *d = 0;
    if (!de_mini) {
        d = (uint8_t *)O->reserva((uint32_t)t);
        if (!d) return 0;
        if (O->trozo(ruta, 0, d, (uint32_t)t) || O->decodifica(d, (uint32_t)t, usa_mini ? JTC_MINI_W : w, usa_mini ? JTC_MINI_H : h, &px, &sw, &sh) || !px || sw <= 0 || sh <= 0) {
            if (px && O->libera_img) O->libera_img(px);
            px = 0;
        } else if (usa_mini && alb != 1) {                               /* la miniatura, para la proxima vez (sin album, como en el 739) */
            int mw, mh; jtc_encaja(sw, sh, JTC_MINI_W, JTC_MINI_H, &mw, &mh);
            if (mw > sw || mh > sh) { mw = sw; mh = sh; }
            if (mw > JTC_MINI_W) mw = JTC_MINI_W;
            if (mh > JTC_MINI_H) mh = JTC_MINI_H;
            uint32_t *mp = (uint32_t *)O->reserva((uint32_t)(mw * mh * 4));
            if (mp) { jtc_escala(px, sw, sh, mp, mw, mh); mini_escribe(ruta, t, mp, mw, mh); O->libera(mp); }
        }
    }
    if (px) {
        int dw, dh; jtc_encaja(sw, sh, w, h, &dw, &dh);
        if (dw > 0 && dh > 0 && (res = (uint32_t *)O->reserva((uint32_t)(dw * dh * 4))) != 0) {
            /* si llena la tarjeta sin ser de su forma, se recorta por el centro en vez de deformar */
            int64_t a = (int64_t)dw * sh, b = (int64_t)dh * sw;
            int cx = 0, cy = 0, cw = sw, ch = sh;
            if (a > b) { ch = (int)((int64_t)sw * dh / dw); cy = (sh - ch) / 2; }
            else if (a < b) { cw = (int)((int64_t)sh * dw / dh); cx = (sw - cw) / 2; }
            if (cx || cy) {                                          /* el recorte, a un bufer aparte (src con su paso) */
                uint32_t *rc = (uint32_t *)O->reserva((uint32_t)(cw * ch * 4));
                if (rc) {
                    for (int y = 0; y < ch; y++) for (int x = 0; x < cw; x++) rc[y * cw + x] = px[(int64_t)(y + cy) * sw + x + cx];
                    jtc_escala(rc, cw, ch, res, dw, dh); O->libera(rc);
                } else jtc_escala(px, sw, sh, res, dw, dh);
            } else jtc_escala(px, sw, sh, res, dw, dh);
            *iw = dw; *ih = dh;
            if (alb == 1) alb_guarda(ha, hb, (uint32_t)t, w, h, res, dw, dh);   /* SOMA_760 */
        }
    }
    if (px) { if (de_mini) O->libera(px); else if (O->libera_img) O->libera_img(px); }
    if (d) O->libera(d);
    return res;
}

/* ================================================================ descargas */
struct jtc_d { int8_t consola; uint8_t reint; int16_t cat; char rom[220]; char titulo[96]; };   /* SOMA_834: reint = intentos fallidos por la red */
static struct jtc_d *g_d; static volatile int g_dn, g_dhechas, g_dbien, g_dlee;
/* SOMA_834_CARATULAS_TODAS: la cola crece (antes, 2048: de una consola con 3000 juegos se pedian 2048 y el resto, nada); lo que falla
 * por la red se vuelve a poner al final (g_dreint cuenta esas repeticiones, que no son juegos nuevos); y la tanda solo se da por
 * perdida tras una caida larga de verdad (g_sin_red), no al primer corte. */
static int g_dcap; static volatile int g_dreint, g_sin_red, g_dcancela, g_red_seguidas;
#define JTC_REINT 3                                                  /* intentos de un juego cuando falla la red */
#define JTC_RED_SEGUIDAS 8                                           /* juegos seguidos sin red (con esperas crecientes): se para */

void jtc_nombre_libretro(const char *s, char *o, uint32_t cap)
{
    uint32_t k = 0;
    for (; s && *s && k + 1 < cap; s++) {
        char c = *s;
        if (c == '&' || c == '*' || c == '/' || c == ':' || c == '`' || c == '<' || c == '>' || c == '?' || c == '\\' || c == '|' || c == '"') c = '_';
        o[k++] = c;
    }
    if (cap) o[k] = 0;
}
int jtc_url_en(int consola, const char *nombre, int fuente, char *o, uint32_t cap)
{
    const struct jt_ficha_consola *f = jt_consola(consola);
    if (!f || !f->libretro || !f->libretro[0] || !nombre || !nombre[0]) return 0;
    static const char H[] = "0123456789ABCDEF";
    char n[200]; jtc_nombre_libretro(nombre, n, sizeof n);
    /* SOMA_725_CONSOLAS_REVISION: el mismo archivo esta en GitHub, en un repositorio por consola ("Sega_-_Mega_Drive_-_Genesis") */
    cpy(o, fuente ? "https://raw.githubusercontent.com/libretro-thumbnails/" : "https://thumbnails.libretro.com/", cap);
    for (int parte = 0; parte < 2; parte++) {
        const char *s = parte ? n : f->libretro;
        uint32_t k = sl(o);
        for (const unsigned char *p = (const unsigned char *)s; *p && k + 4 < cap; p++) {
            unsigned char c = *p;
            if (fuente && !parte && c == ' ') c = '_';
            if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' || c == '~') o[k++] = (char)c;
            else { o[k++] = '%'; o[k++] = H[c >> 4]; o[k++] = H[c & 15]; }
        }
        o[k] = 0;
        cat_(o, parte ? ".png" : fuente ? "/master/Named_Boxarts/" : "/Named_Boxarts/", cap);
    }
    return sl(o) + 1 < cap;
}
int jtc_url(int consola, const char *nombre, char *o, uint32_t cap) { return jtc_url_en(consola, nombre, 0, o, cap); }
/* SOMA_725: la fuente que va respondiendo (se empieza por ella) y las que no responden en esta tanda */
static int g_fuente, g_caida[2];
static volatile int g_dno_guarda;                                 /* SOMA_735: bajadas que no se pudieron guardar */
int jtc_descarga_no_guardadas(void) { return g_dno_guarda; }
static volatile int g_dalterna;                                   /* SOMA_737: las guardadas en /usuario/caratulas */
int jtc_descarga_en_alterna(void) { return g_dalterna; }
int jtc_descarga_sin_red(void) { return g_sin_red; }
int jtc_descarga_pide(int consola, int cat, const char *rom, const char *titulo)
{
    if (consola < 0 || consola >= JT_N || !O || !O->reserva) return 0;
    lk();
    if (!g_d) { g_d = (struct jtc_d *)O->reserva((uint32_t)(JTC_DMAX * sizeof *g_d)); g_dcap = g_d ? JTC_DMAX : 0; }
    if (g_dlee == g_dn) { g_dn = g_dlee = g_dhechas = g_dbien = 0; g_caida[0] = g_caida[1] = 0; g_dno_guarda = 0; g_dalterna = 0; g_dreint = 0; g_sin_red = 0; g_dcancela = 0; g_red_seguidas = 0; }   /* tanda nueva (SOMA_725: y se prueban otra vez los servidores) */
    if (g_d && g_dn >= g_dcap && g_dcap < JTC_DMAX_TOPE && O->libera) {   /* SOMA_834: la cola crece */
        int nc = g_dcap * 2 > JTC_DMAX_TOPE ? JTC_DMAX_TOPE : g_dcap * 2;
        struct jtc_d *n = (struct jtc_d *)O->reserva((uint32_t)nc * sizeof *n);
        if (n) { for (int i = 0; i < g_dn; i++) n[i] = g_d[i]; O->libera(g_d); g_d = n; g_dcap = nc; }
    }
    int ok = g_d && g_dn < g_dcap;
    if (ok) for (int i = g_dlee; i < g_dn; i++) if (g_d[i].consola == consola && g_d[i].cat == cat && iguales(g_d[i].rom, rom ? rom : "") && (cat >= 0 || iguales(g_d[i].titulo, titulo ? titulo : ""))) ok = 0;
    if (ok) { struct jtc_d *e = &g_d[g_dn]; e->consola = (int8_t)consola; e->reint = 0; e->cat = (int16_t)cat; cpy(e->rom, rom ? rom : "", sizeof e->rom); cpy(e->titulo, titulo ? titulo : "", sizeof e->titulo); g_dn++; }
    ulk();
    return ok;
}
void jtc_descarga_estado(int *hechas, int *total, int *bien) { *hechas = g_dhechas - g_dreint; *total = g_dn - g_dreint; *bien = g_dbien; }
void jtc_descarga_cancela(void) { lk(); g_dcancela = 1; if (g_dlee < g_dn) { g_dhechas += g_dn - g_dlee; g_dlee = g_dn; } ulk(); }

static int es_png(const uint8_t *d, uint32_t n) { return n > 8 && d[0] == 0x89 && d[1] == 'P' && d[2] == 'N' && d[3] == 'G' && d[4] == 13 && d[5] == 10 && d[6] == 26 && d[7] == 10; }
/* "Sonic the Hedgehog" -> "Sonic The Hedgehog" (No-Intro escribe en mayuscula cada palabra) */
static void capitaliza(const char *s, char *o, uint32_t cap)
{
    uint32_t k = 0; int ini = 1;
    for (; *s && k + 1 < cap; s++) { char c = *s; if (ini && c >= 'a' && c <= 'z') c = (char)(c - 32); o[k++] = c; ini = c == ' ' || c == '-'; }
    o[k] = 0;
}
/* SOMA_735_CARATULAS: guarda la imagen bajada (ya comprobada); 1 si se guardo */
static int guarda(const struct jtc_d *e, const char *nombre, const uint8_t *d, uint32_t n)
{
    const struct jt_ficha_consola *f = jt_consola(e->consola);
    char dir[160], ruta[300], nb[200];
    cpy(dir, g_roms, sizeof dir); O->carpeta(dir);
    cat_(dir, "/caratulas", sizeof dir); O->carpeta(dir);
    cat_(dir, "/", sizeof dir); cat_(dir, f->clave, sizeof dir); O->carpeta(dir);
    jtc_nombre_libretro(nombre, nb, sizeof nb);
    cpy(ruta, dir, sizeof ruta); cat_(ruta, "/", sizeof ruta); cat_(ruta, nb, sizeof ruta); cat_(ruta, ".png", sizeof ruta);
    if (sl(ruta) < sizeof g_e[0].ruta && O->escribe(ruta, d, n) == 0) { jtc_olvida(ruta); jtc_anade(ruta, 1); return 1; }
    /* SOMA_737_CARATULAS_GUARDAR: si la carpeta de ROM no deja (llena, de solo lectura...), en /usuario/caratulas/<consola> */
    cpy(dir, "/usuario", sizeof dir); O->carpeta(dir); cat_(dir, "/caratulas", sizeof dir); O->carpeta(dir);
    cat_(dir, "/", sizeof dir); cat_(dir, f->clave, sizeof dir); O->carpeta(dir);
    cpy(ruta, dir, sizeof ruta); cat_(ruta, "/", sizeof ruta); cat_(ruta, nb, sizeof ruta); cat_(ruta, ".png", sizeof ruta);
    if (sl(ruta) < sizeof g_e[0].ruta && O->escribe(ruta, d, n) == 0) { jtc_olvida(ruta); jtc_anade(ruta, 1); g_dalterna++; return 1; }
    g_dno_guarda++;
    return 0;
}
/* SOMA_735_CARATULAS: se prueban los dos servidores, no solo cuando uno no contesta. Antes, si thumbnails.libretro.com
 * contestaba sin la imagen (un 404 de un archivo que si esta en GitHub, o una pagina de "comprobando el navegador" con 200),
 * no se miraba GitHub y salia "ese juego no tiene caratula". Un servidor que da algo que no es una imagen pasa al final de la
 * cola en esta tanda. */
static int intenta(const struct jtc_d *e, const char *nombre)
{
    char url[600];
    if (!nombre[0]) return 0;
    if (g_caida[0] && g_caida[1]) return -1;                         /* SOMA_834: en este juego ya no contesto ninguno */
    int primero = g_fuente;
    for (int k = 0; k < 2; k++) {
        int f = (primero + k) & 1;
        if (g_caida[f] || !jtc_url_en(e->consola, nombre, f, url, sizeof url)) continue;
        uint8_t *d = 0; uint32_t n = 0;
        int r = O->descarga(url, &d, &n);
        if (r == -2) { g_caida[f] = 1; if (d) O->libera(d); continue; }
        g_red_seguidas = 0;                                           /* SOMA_834: contesta (con o sin imagen): hay red */
        int ok = 0, imagen = 0;
        if (r == 0 && d && es_png(d, n) && n <= JTC_ARCHIVO_MAX) {
            uint32_t *px = 0; int w = 0, h = 0;
            imagen = O->decodifica(d, n, 64, 64, &px, &w, &h) == 0 && px && w > 8 && h > 8;   /* lo decodifica imgdec: es una imagen */
            if (px && O->libera_img) O->libera_img(px);
            if (imagen) ok = guarda(e, nombre, d, n);
        } else if (r == 0 && d) g_fuente = f ^ 1;                     /* contesta, pero no con una imagen: el otro, primero */
        if (d) O->libera(d);
        if (imagen) { g_fuente = f; return ok; }
    }
    return g_caida[0] && g_caida[1] ? -1 : 0;
}
/* SOMA_721_DESCARGAS: la imagen de un juego libre, de su direccion (PNG, JPEG, GIF o BMP: la decodifica imgdec) */
static int intenta_libre(const struct jtc_d *e, const struct jt_juego *j)
{
    const struct jt_libre *lb = jt_libre(j->libre);
    if (!lb || !lb->imagen[0]) return 0;
    uint8_t *d = 0; uint32_t n = 0;
    if (O->descarga(lb->imagen, &d, &n) != 0 || !d) return 0;
    int ok = 0; uint32_t *px = 0; int w = 0, h = 0;
    const char *ext = d[0] == 0x89 ? ".png" : d[0] == 0xFF ? ".jpg" : d[0] == 'G' ? ".gif" : d[0] == 'B' ? ".bmp" : 0;
    if (ext && n <= JTC_ARCHIVO_MAX && O->decodifica(d, n, 64, 64, &px, &w, &h) == 0 && px && w > 8 && h > 8) {
        const struct jt_ficha_consola *f = jt_consola(e->consola);
        char dir[160], ruta[300], nb[200];
        cpy(dir, g_roms, sizeof dir); O->carpeta(dir);
        cat_(dir, "/caratulas", sizeof dir); O->carpeta(dir);
        cat_(dir, "/", sizeof dir); cat_(dir, f->clave, sizeof dir); O->carpeta(dir);
        jtc_nombre_libretro(j->titulo, nb, sizeof nb);
        cpy(ruta, dir, sizeof ruta); cat_(ruta, "/", sizeof ruta); cat_(ruta, nb, sizeof ruta); cat_(ruta, ext, sizeof ruta);
        if (sl(ruta) < sizeof g_e[0].ruta && O->escribe(ruta, d, n) == 0) { jtc_olvida(ruta); jtc_anade(ruta, 1); ok = 1; }
    }
    if (px && O->libera_img) O->libera_img(px);
    O->libera(d);
    return ok;
}
/* 1 encontrada, 0 no esta, -1 la red no dejo saberlo (SOMA_834) */
static int descarga_una(const struct jtc_d *e)
{
    const struct jt_juego *j = jt_juego(e->cat);
    char b[200], t[160]; int r;
    if (j && j->libre >= 0) { if (intenta_libre(e, j)) { g_dbien++; return 1; } return 0; }   /* SOMA_721: no estan en libretro-thumbnails */
    g_caida[0] = g_caida[1] = 0;                                      /* SOMA_834: cada juego prueba otra vez los dos servidores */
    if (j && j->caratula && j->caratula[0] && (r = intenta(e, j->caratula)) != 0) { if (r > 0) g_dbien++; return r; }
    if (e->rom[0]) { base_sin_ext(e->rom, b, sizeof b); if ((r = intenta(e, b)) != 0) { if (r > 0) g_dbien++; return r; } }
    const char *ti = j ? j->titulo : e->titulo;
    if (!ti || !ti[0]) return 0;
    static const char *const R[] = { " (USA)", " (USA, Europe)", " (World)", " (Europe)", " (Japan)", "" };
    for (int v = 0; v < 2; v++) {                                    /* el titulo tal cual y con mayusculas de No-Intro */
        if (v) { capitaliza(ti, t, sizeof t); if (iguales(t, ti)) break; } else cpy(t, ti, sizeof t);
        for (unsigned i = 0; i < sizeof R / sizeof R[0]; i++) {
            cpy(b, t, sizeof b); cat_(b, R[i], sizeof b);
            if ((r = intenta(e, b)) != 0) { if (r > 0) g_dbien++; return r; }
        }
    }
    return 0;
}
/* SOMA_834: esperar sin dejar de atender a "parar" */
static void espera_red(uint32_t ms)
{
    if (!O->espera) return;
    for (uint32_t t = 0; t < ms && !g_dcancela; t += 200) O->espera(200);
}

/* ================================================================ el trabajo */
int jtc_pendiente(void)
{
    for (int k = 0; k < g_ncache; k++) if (g_c[k].est == JTC_PIDE) return 1;
    return g_dlee < g_dn || g_anul_n > 0 || g_alb_vaciar;
}
int jtc_trabaja(void)
{
    if (!O) return 0;
    /* primero lo que se ve, despues lo de cerca, despues lo de reposo; dentro de cada una, la pedida mas recientemente */
    lk();
    struct jtc_c *s = 0;
    for (int k = 0; k < g_ncache; k++) {
        struct jtc_c *c = &g_c[k];
        if (c->est == JTC_PIDE && (!s || c->prio > s->prio || (c->prio == s->prio && c->uso > s->uso))) s = c;
    }
    if (s) {
        int i = s->idx, w = s->w, h = s->h; char ruta[200]; cpy(ruta, jtc_ruta(i), sizeof ruta);
        s->est = JTC_HACIENDO;                                         /* SOMA_739: que no la coja otro hilo */
        ulk();
        int solo = s->prio == 0 && w <= JTC_MINI_W && h <= JTC_MINI_H;
        int iw = 0, ih = 0, aplaza = 0; uint32_t *px = prepara(ruta, w, h, &iw, &ih, &aplaza, solo);
        lk();
        struct jtc_c *t = slot(i, w, h);
        if (aplaza == 2) {                                                /* SOMA_760: en reposo y no esta en el album: se deja */
            if (t && t->est == JTC_HACIENDO) { if (t->prio == 0) { hueco_suelta(t); if (i < g_ne) g_e[i].sin_alb = 1; } else t->est = JTC_PIDE; }
            ulk(); return 1;
        }
        if (aplaza) { if (t && t->est == JTC_HACIENDO) t->est = JTC_PIDE; ulk(); return 0; }   /* SOMA_760: el album se esta cargando */
        if (px && i < g_ne) g_e[i].sin_alb = 0;
        if (t && t->est == JTC_HACIENDO) { t->px = px; t->iw = (int16_t)iw; t->ih = (int16_t)ih; t->est = px ? JTC_LISTA : JTC_MAL; px = 0; if (t->prio >= 2) g_nuevo = 1; }
        ulk();
        if (px) O->libera(px);                                       /* la tarjeta ya no estaba */
        return 1;
    }
    if (g_dlee < g_dn && g_d) {
        struct jtc_d e = g_d[g_dlee++];
        ulk();
        int r = 0;
        if (g_sin_red) r = 0;                                         /* SOMA_834: caida larga: el resto de la tanda no se prueba */
        else if (O->descarga && O->escribe && O->carpeta) r = descarga_una(&e);
        lk();
        if (r < 0 && !g_dcancela) {                                   /* SOMA_834: la red fallo: otra vez al final, tras una pausa */
            g_red_seguidas++;
            if (e.reint + 1 >= JTC_REINT || g_red_seguidas >= JTC_RED_SEGUIDAS) g_sin_red = 1;
            else if (g_dn < g_dcap) { e.reint++; g_d[g_dn++] = e; g_dreint++; }
        }
        g_dhechas++; g_nuevo = 1;
        int seg = g_red_seguidas;
        ulk();
        if (r < 0 && !g_sin_red) { uint32_t ms = 2000u << (seg > 5 ? 5 : seg - 1); espera_red(ms > 60000u ? 60000u : ms); }
        return 1;
    }
    ulk();
    return alb_anula_escribe();                                          /* SOMA_760: lo que hay que apuntar en el album */
}
