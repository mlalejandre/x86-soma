/* SOMA_696_JUEGOTECA: ver juegoteca.h */
#include "juegoteca.h"
#include "juegoteca_datos.h"
_Static_assert(JT_N_JUEGOS <= JT_CATALOGO_MAX, "el catalogo no cabe en JT_CATALOGO_MAX");   /* SOMA_714 */

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t k = 0; if (!cap) return; while (s && s[k] && k + 1 < cap) { d[k] = s[k]; k++; } d[k] = 0; }
static int iguales(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

/* ================================================================ el catalogo */
const struct jt_ficha_consola *jt_consola(int c) { return c >= 0 && c < JT_N ? &JT_CONSOLAS[c] : 0; }
int jt_n(void) { return JT_N_JUEGOS; }
const struct jt_juego *jt_juego(int i) { return i >= 0 && i < JT_N_JUEGOS ? &JT_JUEGOS[i] : 0; }
const struct jt_libre *jt_libre(int i) { return i >= 0 && i < JT_N_LIBRES ? &JT_LIBRES[i] : 0; }   /* SOMA_721_DESCARGAS */
int jt_n_libres(void) { return JT_N_LIBRES; }
int jt_consola_por_nombre(const char *n)
{
    if (!n) return -1;
    for (int c = 0; c < JT_N; c++) if (iguales(n, JT_CONSOLAS[c].nombre)) return c;
    return -1;
}
const char *jt_estado_nombre(int e)
{
    static const char *const N[JE_N] = { "Sin empezar", "Pendiente", "Jugando", "Terminado", "Completado al 100 %", "Abandonado" };
    return e >= 0 && e < JE_N ? N[e] : N[0];
}

/* ================================================================ SOMA_730_SINOPSIS: el resumen del catalogo */
struct rs { char *o; uint32_t cap, n; };
static void rs_pon(struct rs *r, const char *s) { while (s && *s && r->n + 1 < r->cap) r->o[r->n++] = *s++; if (r->cap) r->o[r->n] = 0; }
static void rs_num(struct rs *r, int v) { char d[12]; int k = 0; if (v <= 0) { rs_pon(r, "0"); return; } while (v && k < 11) { d[k++] = (char)('0' + v % 10); v /= 10; }
                                          char t[12]; for (int i = 0; i < k; i++) t[i] = d[k - 1 - i]; t[k] = 0; rs_pon(r, t); }
/* "Plataformas" -> "un juego de plataformas"; el genero de la palabra (para "desarrollado/a") en *fem */
static void rs_genero(struct rs *r, const char *g, int *fem)
{
    static const char *const T[][3] = {
        { "Acci\303\263n", "un juego de acci\303\263n", "" }, { "Deportes", "un juego de deportes", "" }, { "Plataformas", "un juego de plataformas", "" },
        { "Rol", "un juego de rol", "" }, { "Estrategia", "un juego de estrategia", "" }, { "Carreras", "un juego de carreras", "" },
        { "Aventura", "una aventura", "f" }, { "Puzle", "un juego de puzles", "" }, { "Puzles", "un juego de puzles", "" },
        { "Matamarcianos", "un matamarcianos", "" }, { "Tablero", "un juego de tablero", "" }, { "Disparos", "un juego de disparos", "" },
        { "Simulaci\303\263n", "un simulador", "" }, { "Lucha", "un juego de lucha", "" }, { "Beat 'em up", "un beat 'em up", "" },
        { "Recopilatorio", "un recopilatorio", "" }, { "Casino", "un juego de casino", "" }, { "Educativo", "un juego educativo", "" },
        { "Varios", "un juego", "" }, { "Caza y pesca", "un juego de caza y pesca", "" }, { "Cartas", "un juego de cartas", "" },
        { "Pinball", "un pinball", "" }, { "Preguntas", "un juego de preguntas", "" }, { "M\303\272sica", "un juego musical", "" },
        { "Pistola", "un juego de pistola", "" }, { "Laberintos", "un juego de laberintos", "" }, { "Adultos", "un juego para adultos", "" },
    };
    *fem = 0;
    if (!g || !g[0]) { rs_pon(r, "un juego"); return; }
    for (uint32_t i = 0; i < sizeof T / sizeof T[0]; i++) if (iguales(g, T[i][0])) { rs_pon(r, T[i][1]); *fem = T[i][2][0] != 0; return; }
    rs_pon(r, "un juego de ");                                           /* "Acci\303\263n, plataformas" -> "acci\303\263n y plataformas" */
    for (const char *p = g; *p && r->n + 4 < r->cap; p++) {
        if (p[0] == ',' && p[1] == ' ') { rs_pon(r, " y"); continue; }
        char c = *p; if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        r->o[r->n++] = c; r->o[r->n] = 0;
    }
}
static int rs_contiene(const char *a, const char *b)                    /* b esta en a (sin mayusculas), para "Sega" y "SEGA" */
{
    for (; *a; a++) {
        uint32_t k = 0;
        while (b[k] && a[k] && ((a[k] | 32) == (b[k] | 32))) k++;
        if (!b[k]) return 1;
    }
    return 0;
}
uint32_t jt_resumen(const struct jt_juego *j, char *o, uint32_t cap)
{
    struct rs r = { o, cap, 0 }; int fem = 0;
    if (!cap) return 0;
    o[0] = 0;
    if (!j) return 0;
    const struct jt_ficha_consola *c = jt_consola(j->consola);
    const char *d = j->desarrolla ? j->desarrolla : "", *e = j->edita ? j->edita : "";
    rs_pon(&r, j->titulo); rs_pon(&r, " es "); rs_genero(&r, j->genero, &fem);
    if (c) { rs_pon(&r, " para "); rs_pon(&r, c->nombre); }
    if (d[0] && e[0] && (rs_contiene(d, e) || rs_contiene(e, d))) { rs_pon(&r, fem ? ", desarrollada y editada por " : ", desarrollado y editado por "); rs_pon(&r, sl(e) <= sl(d) ? e : d); }
    else {
        if (d[0]) { rs_pon(&r, fem ? ", desarrollada por " : ", desarrollado por "); rs_pon(&r, d); }
        if (e[0]) { rs_pon(&r, d[0] ? (fem ? " y editada por " : " y editado por ") : (fem ? ", editada por " : ", editado por ")); rs_pon(&r, e); }
    }
    if (j->anio) { rs_pon(&r, d[0] || e[0] ? " en " : ", de "); rs_num(&r, j->anio); }
    rs_pon(&r, ".");
    if (j->saga && j->saga[0]) { rs_pon(&r, " Forma parte de la franquicia "); rs_pon(&r, j->saga); rs_pon(&r, "."); }
    const char *jg = j->jugadores ? j->jugadores : "";
    if (iguales(jg, "1")) rs_pon(&r, " Es para un solo jugador.");
    else if (jg[0] == '1' && jg[1] == '-' && jg[2] >= '2' && jg[2] <= '9') {
        rs_pon(&r, jg[2] == '2' && !jg[3] ? " Se juega solo o entre dos." : " Admite hasta ");
        if (!(jg[2] == '2' && !jg[3])) { rs_pon(&r, jg + 2); rs_pon(&r, " jugadores."); }
    } else if (jg[0]) { rs_pon(&r, " Jugadores: "); rs_pon(&r, jg); rs_pon(&r, "."); }
    if (j->otros && j->otros[0]) {                                       /* el primero de sus otros nombres */
        char t[96]; uint32_t k = 0; while (j->otros[k] && j->otros[k] != '|' && k + 1 < sizeof t) { t[k] = j->otros[k]; k++; } t[k] = 0;
        if (t[0]) { rs_pon(&r, " Tambi\303\251n se conoce como "); rs_pon(&r, t); rs_pon(&r, "."); }
    }
    return r.n;
}

/* minusculas, sin acentos (las vocales y la enye de UTF-8), sin lo que va entre parentesis o corchetes, solo letras y cifras
 * separadas por un espacio, sin "the" al principio ni al final ("Legend of Zelda, The") y con los numeros romanos II-V en cifras */
void jt_normaliza(const char *s, char *o, uint32_t cap)
{
    char t[160]; uint32_t k = 0; int dentro = 0, esp = 1;
    for (const unsigned char *p = (const unsigned char *)(s ? s : ""); *p && k + 2 < sizeof t; p++) {
        unsigned char c = *p;
        if (c == '(' || c == '[') { dentro++; continue; }
        if (c == ')' || c == ']') { if (dentro) dentro--; continue; }
        if (dentro) continue;
        if (c == 0xC3 && p[1]) {                                     /* a e i o u n con tilde (y mayusculas) */
            unsigned char d = p[1] | 0x20; p++;
            c = d == 0xA1 || d == 0xA0 || d == 0xA4 || d == 0xA2 ? 'a' : d == 0xA9 || d == 0xA8 || d == 0xAB || d == 0xAA ? 'e'
              : d == 0xAD || d == 0xAC || d == 0xAF || d == 0xAE ? 'i' : d == 0xB3 || d == 0xB2 || d == 0xB6 || d == 0xB4 ? 'o'
              : d == 0xBA || d == 0xB9 || d == 0xBC || d == 0xBB ? 'u' : d == 0xB1 ? 'n' : ' ';
        }
        if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + 32);
        if (c == '&') { if (!esp) t[k++] = ' '; t[k++] = 'y'; esp = 0; continue; }
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) { t[k++] = (char)c; esp = 0; }
        else if (c == '\'') continue;                                /* "Beat 'em up" = "beat em up" */
        else if (!esp) { t[k++] = ' '; esp = 1; }
    }
    while (k && t[k - 1] == ' ') k--;
    t[k] = 0;
    /* por palabras: fuera "the" del principio y del final; II III IV V -> 2 3 4 5 */
    char *pal[32]; int np = 0;
    for (char *q = t; *q && np < 32; ) { pal[np++] = q; while (*q && *q != ' ') q++; if (*q) *q++ = 0; }
    int a = 0, b = np;
    if (b - a > 1 && iguales(pal[a], "the")) a++;
    if (b - a > 1 && iguales(pal[b - 1], "the")) b--;
    uint32_t m = 0; if (cap) o[0] = 0;
    for (int i = a; i < b; i++) {
        const char *w = pal[i];
        if (iguales(w, "ii")) w = "2"; else if (iguales(w, "iii")) w = "3"; else if (iguales(w, "iv")) w = "4"; else if (iguales(w, "v") && i > a) w = "5";
        if (m && m + 1 < cap) o[m++] = ' ';
        for (const char *q = w; *q && m + 1 < cap; q++) o[m++] = *q;
    }
    if (cap) o[m < cap ? m : cap - 1] = 0;
}
/* SOMA_698: los nombres del catalogo ya normalizados, una vez (jt_busca se llama por cada ROM y cada caratula encontradas) */
#define JT_NN_MAX (JT_N_JUEGOS + JT_N_OTROS + JT_N_LIBRES + 8)          /* SOMA_714: el titulo y los otros nombres de cada juego */
static char g_nn[JT_NN_MAX][64]; static int16_t g_nn_j[JT_NN_MAX]; static int g_nnn; static volatile int g_nn_hecho;
/* SOMA_739_RAPIDO: los nombres normalizados y los de las caratulas por su hash (antes, cada busqueda recorria los 13.000 juegos;
 * con miles de ROM y de caratulas, eran segundos con la ventana parada) */
#define NN_HASH 65536
static int32_t g_nnh[NN_HASH]; static int16_t g_cah[32768]; static volatile int g_cah_hecho;
static uint32_t h_txt(const char *s) { uint32_t h = 2166136261u; while (*s) { h ^= (uint8_t)*s++; h *= 16777619u; } return h; }
static void cah_prepara(void)
{
    if (g_cah_hecho) return;
    for (int i = 0; i < 32768; i++) g_cah[i] = -1;
    for (int i = 0; i < JT_N_JUEGOS && i < 32767; i++) {
        if (!JT_JUEGOS[i].caratula || !JT_JUEGOS[i].caratula[0]) continue;
        uint32_t q = h_txt(JT_JUEGOS[i].caratula) & 32767; while (g_cah[q] >= 0) q = (q + 1) & 32767; g_cah[q] = (int16_t)i;
    }
    g_cah_hecho = 1;
}
static void nn_prepara(void)
{
    if (g_nn_hecho) return;
    int n = 0;
    for (int i = 0; i < JT_N_JUEGOS && n < JT_NN_MAX; i++) {
        const struct jt_juego *j = &JT_JUEGOS[i];
        jt_normaliza(j->titulo, g_nn[n], sizeof g_nn[0]); g_nn_j[n++] = (int16_t)i;
        for (const char *p = j->otros; p && *p && n < JT_NN_MAX; ) {                  /* los otros nombres, separados por | */
            char o[100]; uint32_t k = 0; while (*p && *p != '|' && k + 1 < sizeof o) o[k++] = *p++;
            o[k] = 0; if (*p == '|') p++;
            jt_normaliza(o, g_nn[n], sizeof g_nn[0]); g_nn_j[n++] = (int16_t)i;
        }
        if (j->libre >= 0 && j->libre < JT_N_LIBRES && n < JT_NN_MAX) {             /* SOMA_721: y el nombre de su archivo (tobu.gb) */
            char o[100]; cpy(o, JT_LIBRES[j->libre].archivo, sizeof o);
            { uint32_t k = sl(o); while (k && o[k - 1] != '.') k--; if (k > 1) o[k - 1] = 0; }
            jt_normaliza(o, g_nn[n], sizeof g_nn[0]); g_nn_j[n++] = (int16_t)i;
        }
    }
    g_nnn = n;
    for (int i = 0; i < NN_HASH; i++) g_nnh[i] = -1;
    for (int i = 0; i < n; i++) { uint32_t q = h_txt(g_nn[i]) & (NN_HASH - 1); while (g_nnh[q] >= 0) q = (q + 1) & (NN_HASH - 1); g_nnh[q] = i; }
    g_nn_hecho = 1;
}
int jt_busca(int consola, const char *nombre)
{
    char n[160];
    /* la ruta: solo el nombre, sin la extension */
    const char *b = nombre ? nombre : ""; for (const char *q = b; *q; q++) if (*q == '/') b = q + 1;
    char base[160]; cpy(base, b, sizeof base);
    { uint32_t k = sl(base); while (k && base[k - 1] != '.') k--; if (k > 1 && sl(base) - k <= 4) base[k - 1] = 0; }
    jt_normaliza(base, n, sizeof n);
    if (!n[0]) return -1;
    nn_prepara();
    int mejor = -1;                                                      /* SOMA_739: el primero que se llame asi (por el hash) */
    for (uint32_t q = h_txt(n) & (NN_HASH - 1), k = 0; k < NN_HASH && g_nnh[q] >= 0; k++, q = (q + 1) & (NN_HASH - 1)) {
        int i = g_nnh[q];
        if ((mejor < 0 || i < mejor) && (consola < 0 || JT_JUEGOS[g_nn_j[i]].consola == consola) && iguales(g_nn[i], n)) mejor = i;
    }
    return mejor >= 0 ? g_nn_j[mejor] : -1;
}
/* SOMA_714: el juego de una caratula por su nombre exacto en libretro-thumbnails (los de MAME no se parecen al titulo) */
int jt_busca_caratula(int consola, const char *nombre)
{
    if (!nombre || !nombre[0]) return -1;
    cah_prepara();
    int mejor = -1;                                                      /* SOMA_739: por el hash */
    for (uint32_t q = h_txt(nombre) & 32767, k = 0; k < 32768 && g_cah[q] >= 0; k++, q = (q + 1) & 32767) {
        int i = g_cah[q];
        if ((mejor < 0 || i < mejor) && (consola < 0 || JT_JUEGOS[i].consola == consola) && iguales(JT_JUEGOS[i].caratula, nombre)) mejor = i;
    }
    return mejor;
}
/* SOMA_720_CARPETA_ROMS: la subcarpeta de cada consola dentro de roms (/usuario/roms/megadrive...). Son nombres que
 * jt_consola_por_carpeta ya reconoce, asi que lo que se deja ahi cuenta como de esa consola. */
const char *jt_carpeta_rom(int consola)
{
    static const char *const C[JT_N] = { "megadrive", "mastersystem", "gamegear", "nes", "snes", "atari2600", "neogeo", "sg1000",
        "colecovision", "msx", "pcengine", "gameboy", "gameboycolor", "atari7800", "wonderswan", "wonderswancolor", "gameboyadvance",
        "32x", "lynx", "neogeopocket", "neogeopocketcolor", "neogeocd", "megacd", "amstradcpc", "commodore64" };
    return consola >= 0 && consola < JT_N ? C[consola] : 0;
}
/* SOMA_698: la consola de una carpeta de caratulas o de ROM: su nombre corto, el largo o el de libretro, en cualquier punto de la
 * ruta (gana el mas cercano al archivo) */
int jt_consola_por_carpeta(const char *ruta)
{
    static const char *const A[JT_N] = {
        "md|megadrive|genesis|segagenesis|segamegadrive|segamegadrivegenesis",
        "sms|mastersystem|segamastersystem|segamastersystemmark3|mark3",
        "gg|gamegear|segagamegear",
        "nes|famicom|fc|nintendoentertainmentsystem|nintendonintendoentertainmentsystem",
        "snes|sfc|superfamicom|supernintendo|supernes|supernintendoentertainmentsystem|nintendosupernintendoentertainmentsystem",
        "a26|2600|atari|atari2600|vcs|atarivcs",
        "ng|neogeo|neo|aes|mvs|snkneogeo|neogeoaes|neogeomvs",
        "sg|sg1000|segasg1000|sg1000ii|sc3000|segasc3000",   /* SOMA_703 */
        "cv|coleco|colecovision|colecocolecovision",   /* SOMA_704 */
        "msx|msx1|microsoftmsx",   /* SOMA_705 */
        "pce|pcengine|turbografx|turbografx16|tg16|necpcengine|necturbografx16|hucard|coregrafx",   /* SOMA_706 */
        "gb|gameboy|dmg|nintendogameboy",   /* SOMA_707 */
        "gbc|gameboycolor|cgb|nintendogameboycolor",   /* SOMA_707 */
        "a78|7800|atari7800|prosystem|atari7800prosystem",   /* SOMA_708 */
        "ws|wonderswan|bandaiwonderswan",   /* SOMA_709 */
        "wsc|wonderswancolor|bandaiwonderswancolor|swancrystal",   /* SOMA_709 */
        "gba|gameboyadvance|advance|agb|nintendogameboyadvance",   /* SOMA_710 */
        "32x|s32x|sega32x|super32x|megadrive32x|genesis32x|mars",   /* SOMA_711 */
        "lynx|atarilynx|lnx|lynxii",   /* SOMA_712 */
        "ngp|neogeopocket|snkneogeopocket",   /* SOMA_713 */
        "ngpc|ngc|neogeopocketcolor|snkneogeopocketcolor",   /* SOMA_713 */
        "ngcd|neogeocd|neocd|cdz|snkneogeocd",   /* SOMA_715 */
        "mcd|megacd|segacd|segamegacd|segamegacdsegacd|scd",   /* SOMA_716 */
        "cpc|amstradcpc|amstrad|cpc464|cpc664|cpc6128|amstradcpc464|amstradcpc6128",   /* SOMA_736 */
        "c64|commodore64|commodore|cbm64|c64c|commodorec64" };   /* SOMA_744 */
    int r = -1;
    const char *p = ruta ? ruta : "";
    while (*p) {
        const char *ini = p; while (*p && *p != '/') p++;
        if (!*p) break;                                              /* lo ultimo es el archivo */
        char comp[96], nrm[96], pega[96]; uint32_t k = 0;
        while (ini < p && k + 1 < sizeof comp) comp[k++] = *ini++;
        comp[k] = 0; p++;
        jt_normaliza(comp, nrm, sizeof nrm);
        uint32_t m = 0; for (const char *q = nrm; *q && m + 1 < sizeof pega; q++) if (*q != ' ') pega[m++] = *q;
        pega[m] = 0;
        if (!m) continue;
        for (int c = 0; c < JT_N; c++)
            for (const char *a = A[c]; *a; ) {
                const char *x = a, *y = pega; while (*x && *x != '|' && *x == *y) { x++; y++; }
                if ((!*x || *x == '|') && !*y) r = c;
                while (*a && *a != '|') a++;
                if (*a == '|') a++;
            }
    }
    return r;
}
void jt_clave(int consola, const char *titulo, char *o, uint32_t cap)
{
    const struct jt_ficha_consola *c = jt_consola(consola);
    char n[JT_CLAVE_MAX];
    jt_normaliza(titulo, n, sizeof n);
    cpy(o, c ? c->clave : "x", cap);
    uint32_t k = sl(o);
    if (k + 1 < cap) { o[k++] = ':'; o[k] = 0; }
    for (uint32_t i = 0; n[i] && k + 1 < cap; i++) o[k++] = n[i];
    if (cap) o[k < cap ? k : cap - 1] = 0;
}

/* ================================================================ la coleccion */
static struct jt_mio g_mio[JT_MIO_MAX];
static int g_nmio, g_sucia;
/* SOMA_739_RAPIDO: las claves por su hash (la Juegoteca pregunta por cada uno de sus 13.000 juegos cada vez que rehace la lista) */
#define MIO_HASH (JT_MIO_MAX * 2)
static int16_t g_mio_h[MIO_HASH]; static int g_mio_h_ok;
static uint32_t mio_hash(const char *s) { uint32_t h = 2166136261u; while (*s) { h ^= (uint8_t)*s++; h *= 16777619u; } return h; }
static void mio_h_vacia(void) { for (int i = 0; i < MIO_HASH; i++) g_mio_h[i] = -1; g_mio_h_ok = 1; }
void jt_col_vacia(void) { g_nmio = 0; g_sucia = 0; mio_h_vacia(); }
int jt_mio_n(void) { return g_nmio; }
struct jt_mio *jt_mio_i(int i) { return i >= 0 && i < g_nmio ? &g_mio[i] : 0; }
int jt_col_sucia(void) { return g_sucia; }
void jt_col_marca(void) { g_sucia = 1; }
void jt_col_limpia(void) { g_sucia = 0; }
struct jt_mio *jt_mio(const char *clave, int crea)
{
    if (!clave || !clave[0]) return 0;
    if (!g_mio_h_ok) { mio_h_vacia(); for (int i = 0; i < g_nmio; i++) { uint32_t q = mio_hash(g_mio[i].clave) & (MIO_HASH - 1); while (g_mio_h[q] >= 0) q = (q + 1) & (MIO_HASH - 1); g_mio_h[q] = (int16_t)i; } }
    uint32_t q = mio_hash(clave) & (MIO_HASH - 1);
    for (int k = 0; k < MIO_HASH && g_mio_h[q] >= 0; k++, q = (q + 1) & (MIO_HASH - 1)) if (iguales(g_mio[g_mio_h[q]].clave, clave)) return &g_mio[g_mio_h[q]];
    if (!crea || g_nmio >= JT_MIO_MAX || sl(clave) >= JT_CLAVE_MAX) return 0;
    g_mio_h[q] = (int16_t)g_nmio;
    struct jt_mio *m = &g_mio[g_nmio++];
    uint8_t *z = (uint8_t *)m; for (uint32_t i = 0; i < sizeof *m; i++) z[i] = 0;
    cpy(m->clave, clave, sizeof m->clave);
    m->nota = JT_SIN_NOTA; m->precio = -1;                             /* SOMA_835 */
    g_sucia = 1;
    return m;
}
/* el archivo: "SOMA-JUEGOTECA 1" y una linea por juego: clave TAB fav TAB nota TAB estado TAB minutos TAB ultima TAB notas
 * (en las notas, \n, \t y \\ escapados) */
static int64_t numero(const char **p, const char *fin, int *ok)
{
    int64_t v = 0; int neg = 0, hay = 0;
    if (*p < fin && **p == '-') { neg = 1; (*p)++; }
    while (*p < fin && **p >= '0' && **p <= '9' && v < 100000000000000ll) { v = v * 10 + (**p - '0'); (*p)++; hay = 1; }
    if (!hay) *ok = 0;
    if (*p < fin && **p == '\t') (*p)++; else *ok = 0;
    return neg ? -v : v;
}
/* SOMA_854_JUEGOTECA_EXPORTA: mezcla = 1 no vacia la coleccion y junta lo que llega con lo que hay: favorito si lo es en alguna,
 * la nota y el estado que llegan si los hay, los minutos y la ultima partida, los mayores; las notas, las de aqui y debajo las que
 * llegan (si no estaban ya) */
static int col_lee(const char *t, uint32_t n, int mezcla)
{
    if (!mezcla) jt_col_vacia();
    const char *p = t, *fin = t + n;
    const char *cab = "SOMA-JUEGOTECA 1";
    for (uint32_t i = 0; cab[i]; i++) if (p + i >= fin || p[i] != cab[i]) return 0;
    while (p < fin && *p != '\n') p++;
    int leidas = 0;
    while (p < fin) {
        if (*p == '\n') { p++; continue; }
        const char *l = p; while (p < fin && *p != '\n') p++;
        const char *lf = p, *q = l;
        char clave[JT_CLAVE_MAX]; uint32_t k = 0;
        while (q < lf && *q != '\t' && k + 1 < sizeof clave) clave[k++] = *q++;
        clave[k] = 0;
        if (q >= lf || *q != '\t' || !k) continue;
        q++;
        int ok = 1;
        int64_t fav = numero(&q, lf, &ok), nota = numero(&q, lf, &ok), est = numero(&q, lf, &ok), min = numero(&q, lf, &ok), ult = numero(&q, lf, &ok);
        if (!ok) continue;
        struct jt_mio *m = jt_mio(clave, 1);
        if (!m) break;
        char nt[JT_NOTAS_MAX]; uint32_t j = 0;
        while (q < lf && j + 1 < sizeof nt) {
            char c = *q++;
            if (c == '\\' && q < lf) { char e = *q++; c = e == 'n' ? '\n' : e == 't' ? '\t' : e; }
            if ((uint8_t)c < 32 && c != '\n' && c != '\t') continue;
            nt[j++] = c;
        }
        nt[j] = 0;
        uint8_t nn = nota >= 0 && nota <= 10 ? (uint8_t)nota : JT_SIN_NOTA, ne = est >= 0 && est < JE_N ? (uint8_t)est : JE_NADA;
        uint32_t nm = min >= 0 && min < 100000000 ? (uint32_t)min : 0; int64_t nu = ult >= 0 ? ult : 0;
        if (!mezcla) { m->fav = fav != 0; m->nota = nn; m->estado = ne; m->minutos = nm; m->ultima = nu; cpy(m->notas, nt, sizeof m->notas); }
        else {
            if (fav) m->fav = 1;
            if (nn != JT_SIN_NOTA) m->nota = nn;
            if (ne != JE_NADA) m->estado = ne;
            if (nm > m->minutos) m->minutos = nm;
            if (nu > m->ultima) m->ultima = nu;
            if (nt[0] && !m->notas[0]) cpy(m->notas, nt, sizeof m->notas);
            else if (nt[0]) {
                int esta = 0; uint32_t a = sl(m->notas), b = sl(nt);
                for (uint32_t i = 0; i + b <= a && !esta; i++) { uint32_t k = 0; while (k < b && m->notas[i + k] == nt[k]) k++; if (k == b) esta = 1; }
                if (!esta && a + 1 + b + 1 <= sizeof m->notas) { m->notas[a] = '\n'; cpy(m->notas + a + 1, nt, (uint32_t)sizeof m->notas - a - 1); }
            }
            g_sucia = 1;
        }
        leidas++;
    }
    if (!mezcla) g_sucia = 0;
    return leidas;
}
int jt_col_lee(const char *t, uint32_t n) { return col_lee(t, n, 0); }
int jt_col_mezcla(const char *t, uint32_t n) { return col_lee(t, n, 1); }
uint32_t jt_col_escribe(char *o, uint32_t cap)
{
    uint32_t k = 0;
#define PON(s) do { const char *s_ = (s); while (*s_) { if (k + 1 >= cap) return 0; o[k++] = *s_++; } } while (0)
    PON("SOMA-JUEGOTECA 1\n");
    for (int i = 0; i < g_nmio; i++) {
        const struct jt_mio *m = &g_mio[i];
        if (!m->fav && m->nota == JT_SIN_NOTA && !m->estado && !m->minutos && !m->ultima && !m->notas[0]) continue;   /* vacio: no se guarda (SOMA_835: lo de en fisico, en su archivo) */
        char num[24];
        PON(m->clave); PON("\t");
        int64_t v[5] = { m->fav, m->nota == JT_SIN_NOTA ? -1 : m->nota, m->estado, m->minutos, m->ultima };
        for (int x = 0; x < 5; x++) {
            int64_t a = v[x]; int neg = a < 0; uint64_t u = neg ? (uint64_t)(-a) : (uint64_t)a; int d = 0; char r[24];
            do { r[d++] = (char)('0' + u % 10); u /= 10; } while (u && d < 22);
            int z = 0; if (neg) num[z++] = '-';
            while (d) num[z++] = r[--d];
            num[z++] = '\t'; num[z] = 0;
            PON(num);
        }
        for (const char *s = m->notas; *s; s++) {
            char e[3] = { 0, 0, 0 };
            if (*s == '\n') { e[0] = '\\'; e[1] = 'n'; } else if (*s == '\t') { e[0] = '\\'; e[1] = 't'; } else if (*s == '\\') { e[0] = '\\'; e[1] = '\\'; } else e[0] = *s;
            PON(e);
        }
        PON("\n");
    }
    if (k < cap) o[k] = 0;
#undef PON
    return k;
}

/* ---------------------------------------------------------------- SOMA_835_FISICO: tu coleccion en fisico */
static int dig(char c) { return c >= '0' && c <= '9'; }
static int dias_mes(int a, int m) { static const uint8_t D[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 }; return m == 2 && ((a % 4 == 0 && a % 100) || a % 400 == 0) ? 29 : D[m - 1]; }
int jt_fecha_lee(const char *s, uint32_t *o)
{
    *o = 0;
    while (*s == ' ') s++;
    if (!*s) return 1;
    int v[3] = { 0, 0, 0 }, nd[3] = { 0, 0, 0 }, k = 0;
    for (; *s && k < 3; s++) {
        if (dig(*s)) { if (nd[k] >= 4) return 0; v[k] = v[k] * 10 + (*s - '0'); nd[k]++; }
        else if ((*s == '/' || *s == '-' || *s == '.') && nd[k]) k++;
        else if (*s == ' ') break;
        else return 0;
    }
    while (*s == ' ') s++;
    if (*s || k != 2 || !nd[2]) return 0;
    int a, m, d;
    if (nd[0] == 4) { a = v[0]; m = v[1]; d = v[2]; } else { d = v[0]; m = v[1]; a = v[2]; if (nd[2] == 2) a += a >= 70 ? 1900 : 2000; else if (nd[2] != 4) return 0; }
    if (a < 1970 || a > 2100 || m < 1 || m > 12 || d < 1 || d > dias_mes(a, m)) return 0;
    *o = (uint32_t)(a * 10000 + m * 100 + d);
    return 1;
}
int jt_precio_lee(const char *s, int32_t *o)
{
    *o = -1;
    while (*s == ' ') s++;
    if (!*s) return 1;
    int64_t e = 0; int c = 0, nc = -1, dd = 0;
    for (; *s; s++) {
        if (dig(*s)) { if (nc >= 0) { if (++nc > 2) return 0; c = c * 10 + (*s - '0'); } else { e = e * 10 + (*s - '0'); if (++dd > 7) return 0; } }
        else if ((*s == ',' || *s == '.') && nc < 0 && dd) nc = 0;
        else if (*s == ' ' || (uint8_t)*s >= 0x80 || *s == 'E' || *s == 'e' || *s == 'U' || *s == 'R' || *s == 'u' || *s == 'r') continue;   /* " EUR", el simbolo del euro */
        else return 0;
    }
    if (!dd) return 0;
    if (nc == 1) c *= 10;
    *o = (int32_t)(e * 100 + c);
    return 1;
}
void jt_fecha_txt(uint32_t f, char *o, uint32_t cap)
{
    if (!cap) return;
    o[0] = 0;
    if (!f || cap < 11) return;
    uint32_t a = f / 10000, m = f / 100 % 100, d = f % 100;
    o[0] = (char)('0' + d / 10); o[1] = (char)('0' + d % 10); o[2] = '/'; o[3] = (char)('0' + m / 10); o[4] = (char)('0' + m % 10); o[5] = '/';
    o[6] = (char)('0' + a / 1000 % 10); o[7] = (char)('0' + a / 100 % 10); o[8] = (char)('0' + a / 10 % 10); o[9] = (char)('0' + a % 10); o[10] = 0;
}
void jt_precio_txt(int32_t p, char *o, uint32_t cap)
{
    if (!cap) return;
    o[0] = 0;
    if (p < 0 || cap < 24) return;
    char r[24]; int k = 0; uint32_t e = (uint32_t)p / 100, c = (uint32_t)p % 100;
    r[k++] = (char)('0' + c % 10); r[k++] = (char)('0' + c / 10); r[k++] = ',';
    int g = 0; do { if (g == 3) { r[k++] = '.'; g = 0; } r[k++] = (char)('0' + e % 10); e /= 10; g++; } while (e && k < 20);
    uint32_t j = 0; while (k) o[j++] = r[--k];
    o[j++] = ' '; o[j++] = (char)0xE2; o[j++] = (char)0x82; o[j++] = (char)0xAC; o[j] = 0;
}
int jt_fis_lee(const char *t, uint32_t n)
{
    const char *p = t, *fin = t + n;
    const char *cab = "SOMA-JUEGOTECA-FISICO 1";
    for (uint32_t i = 0; cab[i]; i++) if (p + i >= fin || p[i] != cab[i]) return 0;
    while (p < fin && *p != '\n') p++;
    int leidas = 0, sucia = g_sucia;
    while (p < fin) {
        if (*p == '\n') { p++; continue; }
        const char *l = p; while (p < fin && *p != '\n') p++;
        const char *lf = p, *q = l;
        char clave[JT_CLAVE_MAX]; uint32_t k = 0;
        while (q < lf && *q != '\t' && k + 1 < sizeof clave) clave[k++] = *q++;
        clave[k] = 0;
        if (q >= lf || *q != '\t' || !k) continue;
        q++;
        int ok = 1; int64_t f = numero(&q, lf, &ok), pr = numero(&q, lf, &ok);
        if (!ok) continue;
        char ft[12]; uint32_t fv = 0;
        if (f > 0) { jt_fecha_txt((uint32_t)(f > 99999999 ? 0 : f), ft, sizeof ft); if (!jt_fecha_lee(ft, &fv)) fv = 0; }
        struct jt_mio *m = jt_mio(clave, 1);
        if (!m) break;
        m->fisico = 1;                                                  /* SOMA_854: al importar se junta: lo que no llega no borra lo que hay */
        if (fv) m->compra = fv;
        if (pr >= 0 && pr <= 999999999) m->precio = (int32_t)pr;
        leidas++;
    }
    g_sucia = sucia;                                                    /* leer no ensucia */
    return leidas;
}
uint32_t jt_fis_escribe(char *o, uint32_t cap)
{
    uint32_t k = 0;
#define PON(s) do { const char *s_ = (s); while (*s_) { if (k + 1 >= cap) return 0; o[k++] = *s_++; } } while (0)
    PON("SOMA-JUEGOTECA-FISICO 1\n");
    for (int i = 0; i < g_nmio; i++) {
        const struct jt_mio *m = &g_mio[i];
        if (!m->fisico) continue;
        PON(m->clave); PON("\t");
        int64_t v[2] = { m->compra, m->precio < 0 ? -1 : m->precio };
        for (int x = 0; x < 2; x++) {
            char num[24], r[24]; int64_t a = v[x]; int neg = a < 0; uint64_t u = neg ? (uint64_t)(-a) : (uint64_t)a; int d = 0;
            do { r[d++] = (char)('0' + u % 10); u /= 10; } while (u && d < 22);
            int z = 0; if (neg) num[z++] = '-';
            while (d) num[z++] = r[--d];
            num[z++] = '\t'; num[z] = 0;                              /* numero() quiere un tabulador detras de cada uno */
            PON(num);
        }
        PON("\n");
    }
    o[k] = 0;
    return k;
#undef PON
}

/* ------------------------------------------------------------------ SOMA_853_DUPLICADOS */
/* cuanto conviene quedarse con una ROM, por las etiquetas de su nombre (No-Intro y GoodTools): volcado bueno [!] arriba; malos [b],
 * pirata, hack, trainer, sobrevolcado, arreglado o alternativo abajo; beta, prototipo y demo abajo; la region, de Espana a Japon
 * (se cuenta la mejor que tenga); una revision un poco arriba. Solo compara ROM del mismo juego: el numero no significa nada suelto. */
static int jt_tiene(const char *s, const char *t)          /* sin mayusculas */
{
    for (; *s; s++) {
        uint32_t k = 0;
        while (t[k]) { char a = s[k], b = t[k]; if (a >= 'A' && a <= 'Z') a = (char)(a + 32); if (!a || a != b) break; k++; }
        if (!t[k]) return 1;
    }
    return 0;
}
int jt_rom_puntos(const char *nombre)
{
    if (!nombre) return 0;
    int p = 0;
    if (jt_tiene(nombre, "[!]")) p += 100;
    if (jt_tiene(nombre, "[b")) p -= 300;
    if (jt_tiene(nombre, "[h") || jt_tiene(nombre, "(hack") || jt_tiene(nombre, "[p") || jt_tiene(nombre, "(pirate")) p -= 150;
    if (jt_tiene(nombre, "[t")) p -= 120;
    if (jt_tiene(nombre, "[o")) p -= 100;
    if (jt_tiene(nombre, "[f")) p -= 60;
    if (jt_tiene(nombre, "[a")) p -= 40;
    if (jt_tiene(nombre, "(beta") || jt_tiene(nombre, "(proto") || jt_tiene(nombre, "(demo") || jt_tiene(nombre, "(sample") || jt_tiene(nombre, "(kiosk")) p -= 80;
    if (jt_tiene(nombre, "(unl")) p -= 20;
    int r = 0;
    if (jt_tiene(nombre, "spain") || jt_tiene(nombre, "(es)") || jt_tiene(nombre, "(s)")) r = 70;
    else if (jt_tiene(nombre, "europe") || jt_tiene(nombre, "(e)") || jt_tiene(nombre, "(eu")) r = 50;
    else if (jt_tiene(nombre, "world") || jt_tiene(nombre, "(w)")) r = 45;
    else if (jt_tiene(nombre, "usa") || jt_tiene(nombre, "(u)") || jt_tiene(nombre, "(ue)")) r = 30;
    else if (jt_tiene(nombre, "japan") || jt_tiene(nombre, "(j)")) r = 10;
    p += r;
    if (jt_tiene(nombre, "(rev") || jt_tiene(nombre, "(v1.1") || jt_tiene(nombre, "(v1.2")) p += 5;
    return p;
}

