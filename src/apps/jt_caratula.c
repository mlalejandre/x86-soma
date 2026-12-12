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
struct jtc_e { int8_t consola; uint8_t mia; int16_t cat; uint32_t h, nh; char norm[56]; char ruta[200]; };   /* SOMA_739: h, nh = hash de la ruta y del nombre */   /* SOMA_739: h = hash de la ruta */   /* SOMA_732: mia = elegida a mano (gana) */
static struct jtc_e *g_e; static int g_ne; static volatile uint32_t g_ver = 1;
static int16_t g_por_cat[JT_CATALOGO_MAX]; static int g_por_cat_ok;   /* SOMA_717: la primera caratula de cada juego del catalogo */
static void por_cat_vacia(void) { for (int i = 0; i < JT_CATALOGO_MAX; i++) g_por_cat[i] = -1; g_por_cat_ok = 1; }

static void cache_vacia(void);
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
    e.mia = (uint8_t)jtc_es_mia_ruta(ruta); e.h = h_ruta(ruta); e.nh = h_ruta(e.norm);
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
struct jtc_c { int16_t idx, w, h, iw, ih; uint8_t est; uint32_t uso, cuadro; uint32_t *px; };
static struct jtc_c g_c[JTC_CACHE];
static uint32_t g_uso, g_cuadro = 1; static volatile int g_nuevo;

void jtc_cuadro(void) { g_cuadro++; }
static void cache_vacia(void)                                          /* con el cerrojo puesto */
{
    for (int k = 0; k < JTC_CACHE; k++) { if (g_c[k].px && O && O->libera) O->libera(g_c[k].px); g_c[k].px = 0; g_c[k].est = JTC_NADA; }
}
static struct jtc_c *slot(int i, int w, int h)
{
    for (int k = 0; k < JTC_CACHE; k++) if (g_c[k].est != JTC_NADA && g_c[k].idx == i && g_c[k].w == w && g_c[k].h == h) return &g_c[k];
    return 0;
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
    if (!s) {                                                         /* pedirla: un hueco libre, o el menos usado que no se pinta ahora */
        struct jtc_c *v = 0;
        for (int k = 0; k < JTC_CACHE; k++) {
            struct jtc_c *c = &g_c[k];
            if (c->est == JTC_NADA) { v = c; break; }
            if (c->est == JTC_PIDE || c->est == JTC_HACIENDO || c->cuadro == g_cuadro) continue;
            if (!v || c->uso < v->uso) v = c;
        }
        if (!v) { ulk(); return 0; }
        if (v->px && O && O->libera) O->libera(v->px);
        v->px = 0; v->idx = (int16_t)i; v->w = (int16_t)w; v->h = (int16_t)h; v->est = JTC_PIDE; v->iw = v->ih = 0;
        s = v;
    }
    s->uso = ++g_uso; s->cuadro = g_cuadro;
    const uint32_t *p = s->est == JTC_LISTA ? s->px : 0;
    if (p) { *iw = s->iw; *ih = s->ih; }
    ulk();
    return p;
}
int jtc_nuevo(void) { int n = g_nuevo; g_nuevo = 0; return n; }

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
static uint32_t *prepara(const char *ruta, int w, int h, int *iw, int *ih)
{
    if (!O || !O->tam || !O->trozo || !O->decodifica || !O->reserva) return 0;
    int64_t t = O->tam(ruta);
    if (t <= 8 || t > (int64_t)JTC_ARCHIVO_MAX) return 0;
    uint32_t *res = 0, *px = 0; int sw = 0, sh = 0, de_mini = 0;
    int usa_mini = g_mini[0] && w <= JTC_MINI_W && h <= JTC_MINI_H;   /* SOMA_739: las tarjetas, de la miniatura */
    if (usa_mini && (px = mini_lee(ruta, t, &sw, &sh)) != 0) de_mini = 1;
    uint8_t *d = 0;
    if (!de_mini) {
        d = (uint8_t *)O->reserva((uint32_t)t);
        if (!d) return 0;
        if (O->trozo(ruta, 0, d, (uint32_t)t) || O->decodifica(d, (uint32_t)t, usa_mini ? JTC_MINI_W : w, usa_mini ? JTC_MINI_H : h, &px, &sw, &sh) || !px || sw <= 0 || sh <= 0) {
            if (px && O->libera_img) O->libera_img(px);
            px = 0;
        } else if (usa_mini) {                                         /* la miniatura, para la proxima vez (cabe entera en 200 x 280) */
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
        }
    }
    if (px) { if (de_mini) O->libera(px); else if (O->libera_img) O->libera_img(px); }
    if (d) O->libera(d);
    return res;
}

/* ================================================================ descargas */
struct jtc_d { int8_t consola; int16_t cat; char rom[220]; char titulo[96]; };
static struct jtc_d *g_d; static volatile int g_dn, g_dhechas, g_dbien, g_dlee;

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
int jtc_descarga_sin_red(void) { return g_caida[0] && g_caida[1]; }
int jtc_descarga_pide(int consola, int cat, const char *rom, const char *titulo)
{
    if (consola < 0 || consola >= JT_N || !O || !O->reserva) return 0;
    lk();
    if (!g_d) g_d = (struct jtc_d *)O->reserva((uint32_t)(JTC_DMAX * sizeof *g_d));
    if (g_dlee == g_dn) { g_dn = g_dlee = g_dhechas = g_dbien = 0; g_caida[0] = g_caida[1] = 0; g_dno_guarda = 0; g_dalterna = 0; }   /* tanda nueva (SOMA_725: y se prueban otra vez los servidores) */
    int ok = g_d && g_dn < JTC_DMAX;
    if (ok) for (int i = g_dlee; i < g_dn; i++) if (g_d[i].consola == consola && g_d[i].cat == cat && iguales(g_d[i].rom, rom ? rom : "") && (cat >= 0 || iguales(g_d[i].titulo, titulo ? titulo : ""))) ok = 0;
    if (ok) { struct jtc_d *e = &g_d[g_dn]; e->consola = (int8_t)consola; e->cat = (int16_t)cat; cpy(e->rom, rom ? rom : "", sizeof e->rom); cpy(e->titulo, titulo ? titulo : "", sizeof e->titulo); g_dn++; }
    ulk();
    return ok;
}
void jtc_descarga_estado(int *hechas, int *total, int *bien) { *hechas = g_dhechas; *total = g_dn; *bien = g_dbien; }
void jtc_descarga_cancela(void) { lk(); if (g_dlee < g_dn) { g_dhechas += g_dn - g_dlee; g_dlee = g_dn; } ulk(); }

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
    if (sl(ruta) < sizeof g_e[0].ruta && O->escribe(ruta, d, n) == 0) { jtc_anade(ruta, 1); return 1; }
    /* SOMA_737_CARATULAS_GUARDAR: si la carpeta de ROM no deja (llena, de solo lectura...), en /usuario/caratulas/<consola> */
    cpy(dir, "/usuario", sizeof dir); O->carpeta(dir); cat_(dir, "/caratulas", sizeof dir); O->carpeta(dir);
    cat_(dir, "/", sizeof dir); cat_(dir, f->clave, sizeof dir); O->carpeta(dir);
    cpy(ruta, dir, sizeof ruta); cat_(ruta, "/", sizeof ruta); cat_(ruta, nb, sizeof ruta); cat_(ruta, ".png", sizeof ruta);
    if (sl(ruta) < sizeof g_e[0].ruta && O->escribe(ruta, d, n) == 0) { jtc_anade(ruta, 1); g_dalterna++; return 1; }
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
    int primero = g_fuente;
    for (int k = 0; k < 2; k++) {
        int f = (primero + k) & 1;
        if (g_caida[f] || !jtc_url_en(e->consola, nombre, f, url, sizeof url)) continue;
        uint8_t *d = 0; uint32_t n = 0;
        int r = O->descarga(url, &d, &n);
        if (r == -2) { g_caida[f] = 1; if (d) O->libera(d); continue; }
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
    return 0;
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
        if (sl(ruta) < sizeof g_e[0].ruta && O->escribe(ruta, d, n) == 0) { jtc_anade(ruta, 1); ok = 1; }
    }
    if (px && O->libera_img) O->libera_img(px);
    O->libera(d);
    return ok;
}
static void descarga_una(const struct jtc_d *e)
{
    const struct jt_juego *j = jt_juego(e->cat);
    char b[200], t[160];
    if (j && j->libre >= 0) { if (intenta_libre(e, j)) g_dbien++; return; }   /* SOMA_721: no estan en libretro-thumbnails */
    if (jtc_descarga_sin_red()) return;                               /* SOMA_725: sin conexion, no se prueban los otros nombres */
    if (j && j->caratula && j->caratula[0] && intenta(e, j->caratula)) { g_dbien++; return; }
    if (e->rom[0]) { base_sin_ext(e->rom, b, sizeof b); if (intenta(e, b)) { g_dbien++; return; } }
    const char *ti = j ? j->titulo : e->titulo;
    if (!ti || !ti[0]) return;
    static const char *const R[] = { " (USA)", " (USA, Europe)", " (World)", " (Europe)", " (Japan)", "" };
    for (int v = 0; v < 2; v++) {                                    /* el titulo tal cual y con mayusculas de No-Intro */
        if (v) { capitaliza(ti, t, sizeof t); if (iguales(t, ti)) break; } else cpy(t, ti, sizeof t);
        for (unsigned i = 0; i < sizeof R / sizeof R[0]; i++) {
            cpy(b, t, sizeof b); cat_(b, R[i], sizeof b);
            if (intenta(e, b)) { g_dbien++; return; }
            if (jtc_descarga_sin_red()) return;
        }
    }
}

/* ================================================================ el trabajo */
int jtc_pendiente(void)
{
    for (int k = 0; k < JTC_CACHE; k++) if (g_c[k].est == JTC_PIDE) return 1;
    return g_dlee < g_dn;
}
int jtc_trabaja(void)
{
    if (!O) return 0;
    /* primero las imagenes que se estan pintando (la pedida mas recientemente) */
    lk();
    struct jtc_c *s = 0;
    for (int k = 0; k < JTC_CACHE; k++) if (g_c[k].est == JTC_PIDE && (!s || g_c[k].uso > s->uso)) s = &g_c[k];
    if (s) {
        int i = s->idx, w = s->w, h = s->h; char ruta[200]; cpy(ruta, jtc_ruta(i), sizeof ruta);
        s->est = JTC_HACIENDO;                                         /* SOMA_739: que no la coja otro hilo */
        ulk();
        int iw = 0, ih = 0; uint32_t *px = prepara(ruta, w, h, &iw, &ih);
        lk();
        struct jtc_c *t = slot(i, w, h);
        if (t && t->est == JTC_HACIENDO) { t->px = px; t->iw = (int16_t)iw; t->ih = (int16_t)ih; t->est = px ? JTC_LISTA : JTC_MAL; px = 0; g_nuevo = 1; }
        ulk();
        if (px) O->libera(px);                                       /* la tarjeta ya no estaba */
        return 1;
    }
    if (g_dlee < g_dn && g_d) {
        struct jtc_d e = g_d[g_dlee++];
        ulk();
        if (O->descarga && O->escribe && O->carpeta) descarga_una(&e);
        lk(); g_dhechas++; g_nuevo = 1; ulk();
        return 1;
    }
    ulk();
    return 0;
}
