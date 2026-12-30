/* SOMA_697_JUEGOTECA_VENTANA: la Juegoteca, la pantalla de inicio de Consolas (la incluye md_app.c y usa sus piezas: tx, txc, rect,
 * boton, hit, la biblioteca de ROM y la coleccion de juegoteca.c).
 *   - A la izquierda, las vistas: todo, favoritos, jugados hace poco y cada consola, con cuantos juegos tienes de los que hay.
 *   - Arriba, el buscador (titulo, estudio o genero), "solo los que tengo", el genero y el orden (titulo, anio, nota, ultima
 *     partida, tiempo jugado), y "Abrir archivo" para una ROM por su ruta.
 *   - En medio, las caratulas: la del juego (698) o una hecha aqui con el color de la consola, el titulo y el anio; atenuada si no
 *     la tienes; con tu nota y si es favorito. Con una consola elegida, su ficha arriba.
 *   - La ficha de un juego: caratula, datos, Jugar (si lo tienes), favorito, estado, tu nota del 1 al 10, tiempo jugado, ultima
 *     partida, sinopsis, curiosidad y tus notas.
 *   - La ficha de una consola: su historia, sus datos y cuantos juegos tienes. */

#include "jugador.h"                                                   /* SOMA_727: buscar con faltas */
#define JT_ITEMS_MAX (JT_CATALOGO_MAX + JT_MIO_MAX + LIB_MAX)          /* SOMA_714: el catalogo entero */
enum { JV_TODO = -1, JV_FAV = -2, JV_RECIENTES = -3, JV_MIOS = -4, JV_LIBRES = -5 };   /* SOMA_717_REVISION_USUARIO: y tus juegos, de todas las consolas; SOMA_727: los libres */
enum { JO_TITULO = 0, JO_ANIO, JO_NOTA, JO_ULTIMA, JO_TIEMPO, JO_N };
struct jt_item { int16_t cat, lib, cov, anio; int8_t consola; uint8_t nota; uint32_t minutos; int64_t ultima; char norm[56]; char clave[JT_CLAVE_MAX]; };   /* SOMA_698: su caratula (cov) y lo que hace falta para ordenar, ya calculado */
static struct jt_item g_it[JT_ITEMS_MAX]; static int g_nit, g_it_hecho;
static int32_t g_ord[JT_ITEMS_MAX], g_ord_t[JT_ITEMS_MAX];             /* SOMA_748: de 32 bits (caben mas de 32.767 fichas) */
#define CAT_LIB_MAX JT_CATALOGO_MAX
static int16_t g_cat_lib[CAT_LIB_MAX];
static int g_sep = -1, g_sep_pad, g_sep_h;                              /* SOMA_747_GUIA: el primero que no tienes, su casilla y el alto del titulo */
#define ZS_MARGEN 32                                                    /* SOMA_802_JUEGOTECA_PARCIAL */
static int g_rej_x, g_rej_y, g_rej_w, g_rej_h;                          /* SOMA_802: la rejilla tal como se pinto (0 de ancho: no hay) */
static int g_scroll_v, g_cols = 1, g_fila_h = 264, g_rejilla_h = 400, g_scroll_tope, g_cur, g_cur_vis, g_raton_x = -1, g_raton_y = -1;   /* SOMA_702 */
static int g_jv = JV_TODO, g_jt_tengo, g_jt_genero = -1, g_jt_orden, g_jt_abrir, g_sel = -1;
static int g_ficha_pend = -1;                                          /* SOMA_726_JUGADOR: abrir la ficha de este juego al rehacer la vista */
static int g_bus_difuso;                                                /* SOMA_727: lo buscado no estaba tal cual: se ensena lo parecido */
static int g_seguir_it = -1;                                           /* SOMA_727: la tarjeta del banner Seguir jugando */
static int est9_de(int k);                                             /* md_jugador.inc */
static struct tfield g_tfbus; static char g_bus[64];
static struct tfield g_tfnot; static char g_notas[JT_NOTAS_MAX]; static struct jt_mio *g_notas_de;
/* SOMA_835_FISICO: el filtro "En fisico", y en la ficha la fecha y el precio de compra (campos 6 y 7) */
static int g_jt_fisico, g_fis_n, g_fis_conprecio; static int64_t g_fis_suma;
static struct tfield g_tffecha, g_tfprecio; static char g_fecha_txt[16], g_precio_txt[24]; static struct jt_mio *g_fis_de;
static char g_generos[24][24]; static int g_ngen;

/* ---------------------------------------------------------------- utilidades */
static void limpia_nombre(const char *s, char *o, uint32_t cap)       /* "Sonic (USA) [!]" -> "Sonic" (para lo que no esta en el catalogo) */
{
    uint32_t k = 0; int dentro = 0;
    for (; *s && k + 1 < cap; s++) {
        if (*s == '(' || *s == '[') { dentro++; continue; }
        if (*s == ')' || *s == ']') { if (dentro) dentro--; continue; }
        if (dentro) continue;
        o[k++] = *s == '_' ? ' ' : *s;
    }
    while (k && o[k - 1] == ' ') k--;
    o[k] = 0;
}
static const char *it_titulo(const struct jt_item *t, char *tmp, uint32_t cap)
{
    if (t->cat >= 0) return jt_juego(t->cat)->titulo;
    if (t->lib >= 0) { limpia_nombre(g_lib[t->lib].nombre, tmp, cap); return tmp; }
    return "";
}
static int it_anio(const struct jt_item *t) { return t->cat >= 0 ? jt_juego(t->cat)->anio : 0; }
static uint32_t oscurece(uint32_t c, int k)                               /* k/256 del color; mas de 256 lo aclara (sin pasarse de 255) */
{
    int r = (int)(c >> 16 & 255) * k / 256, g = (int)(c >> 8 & 255) * k / 256, b = (int)(c & 255) * k / 256;
    r = r > 255 ? 255 : r; g = g > 255 ? 255 : g; b = b > 255 ? 255 : b;
    return (uint32_t)(r << 16 | g << 8 | b);
}
static void txm(int x, int y, int w, int h, const char *s, int px, uint32_t col, int fl)   /* centrado */
{ int a = tw(s, px, fl); txc(x + (a < w ? (w - a) / 2 : 0), y, w - (a < w ? (w - a) / 2 : 0), h, s, px, col, fl); }
/* una linea que no cabe acaba en puntos suspensivos */
static void tx_corto(int x, int y, int w, int h, const char *s, int px, uint32_t col, int fl)
{
    if (pp_fuera(x - 4, y - 2 * px - 8, w + 8, h + 4 * px + 16)) return;   /* SOMA_802 */
    /* SOMA_745: si no cabe, con "..." al final; se busca el corte por mitades y sin partir una letra UTF-8 (antes, de uno en uno y
     * podia dejar media letra) */
    char b[400]; cpy(b, s, sizeof b);
    uint32_t n = sl(b);
    if (tw(b, px, fl) > w) {
        int pt = tw("\342\200\246", px, fl);
        uint32_t lo = 0, hi = n;
        while (lo < hi) {
            uint32_t m = (lo + hi + 1) / 2; char c = b[m]; b[m] = 0;
            int ok = tw(b, px, fl) + pt <= w; b[m] = c;
            if (ok) lo = m; else hi = m - 1;
        }
        while (lo && ((uint8_t)b[lo] & 0xC0) == 0x80) lo--;             /* no partir una letra */
        b[lo] = 0;
        while (lo && b[lo - 1] == ' ') b[--lo] = 0;
        cat(b, "\342\200\246", sizeof b);
    }
    txc(x, y, w, h, b, px, col, fl);
}
/* "10/12/2026" a partir de los minutos UTC desde 1970 */
static void fecha_txt(int64_t min, char *o, uint32_t cap)
{
    int64_t d = min / 1440;                                            /* dias desde 1970 -> fecha civil */
    int64_t z = d + 719468, era = (z >= 0 ? z : z - 146096) / 146097;
    int64_t doe = z - era * 146097, yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t y = yoe + era * 400, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    int64_t dia = doy - (153 * mp + 2) / 5 + 1, mes = mp < 10 ? mp + 3 : mp - 9;
    if (mes <= 2) y++;
    o[0] = 0; num(o, (int)cap, dia); cat(o, "/", (int)cap); num(o, (int)cap, mes); cat(o, "/", (int)cap); num(o, (int)cap, y);
}
static void tiempo_txt(uint32_t min, char *o, uint32_t cap)
{
    o[0] = 0;
    if (min >= 60) { num(o, (int)cap, min / 60); cat(o, " h ", (int)cap); }
    num(o, (int)cap, min % 60); cat(o, " min", (int)cap);
}
/* texto con ajuste de linea: devuelve el alto usado */
static int parrafo_f(int x, int y, int w, const char *s, int px, uint32_t col, int lineas_max, int fl);
static int parrafo(int x, int y, int w, const char *s, int px, uint32_t col, int lineas_max) { return parrafo_f(x, y, w, s, px, col, lineas_max, 0); }
static int parrafo_f(int x, int y, int w, const char *s, int px, uint32_t col, int lineas_max, int fl)   /* SOMA_702: con negrita */
{
    int lh = px * 3 / 2 + 2, n = 0, yy = y;
    const char *p = s;
    while (p && *p && n < lineas_max) {
        const char *ini = p, *corte = 0;
        char lin[400]; uint32_t k = 0;
        while (*p && *p != '\n' && k + 1 < sizeof lin) {
            lin[k++] = *p; lin[k] = 0;
            if (*p == ' ') corte = p;
            if (tw(lin, px, fl) > w && corte && corte > ini) { k = (uint32_t)(corte - ini); lin[k] = 0; p = corte + 1; goto emite; }
            p++;
        }
        if (*p == '\n') p++;
    emite:
        if (n == lineas_max - 1 && *p) { while (k > 3 && tw(lin, px, fl) + tw("\342\200\246", px, fl) > w) lin[--k] = 0; cat(lin, "\342\200\246", sizeof lin); }
        tx(x, yy, lh, lin, px, col, fl);
        yy += lh; n++;
    }
    return yy - y;
}

/* SOMA_746_SIN_SOLAPES: lo que ocupara un parrafo, sin pintarlo (se mide con un recorte vacio) */
static int alto_parrafo(int w, const char *s, int px, int lineas_max) { struct recorte r = clip_mete(0, 0, 0, 0); int a = parrafo(0, 0, w, s, px, 0, lineas_max); clip_saca(r); return a; }

/* ---------------------------------------------------------------- la lista */
static int it_cmp(const struct jt_item *a, const struct jt_item *b)
{
    int r = 0;
    switch (g_jt_orden) {
    case JO_ANIO: r = a->anio - b->anio; break;
    case JO_NOTA: { int na = a->nota != JT_SIN_NOTA ? a->nota : -1, nb = b->nota != JT_SIN_NOTA ? b->nota : -1; r = nb - na; break; }
    case JO_ULTIMA: r = a->ultima > b->ultima ? -1 : a->ultima < b->ultima ? 1 : 0; break;
    case JO_TIEMPO: r = a->minutos > b->minutos ? -1 : a->minutos < b->minutos ? 1 : 0; break;
    default: break;
    }
    if (r) return r;
    const char *x = a->norm, *y = b->norm;
    while (*x && *x == *y) { x++; y++; }
    return (unsigned char)*x - (unsigned char)*y;
}
/* SOMA_745_JUEGOTECA_PULIDA: en "Todos los juegos" y en cada consola, primero los que tienes (con el orden elegido dentro de cada
 * grupo): antes, con miles de juegos del catalogo, los tuyos quedaban perdidos entre los demas */
static int g_tengo_primero;
static int it_cmp_tengo(const struct jt_item *a, const struct jt_item *b)
{
    if (g_tengo_primero) { int ta = a->lib >= 0, tb = b->lib >= 0; if (ta != tb) return tb - ta; }
    return it_cmp(a, b);
}
static void generos(void)
{
    if (g_ngen) return;
    for (int i = 0; i < jt_n() && g_ngen < 24; i++) {
        char g[24]; uint32_t k = 0; const char *s = jt_juego(i)->genero;
        while (s[k] && s[k] != ',' && k + 1 < sizeof g) { g[k] = s[k]; k++; }
        g[k] = 0;
        int ya = 0; for (int j = 0; j < g_ngen; j++) if (iguales(g_generos[j], g)) ya = 1;
        if (!ya && k) cpy(g_generos[g_ngen++], g, sizeof g_generos[0]);
    }
}
static int contiene_n(const char *texto, const char *bus)                /* los dos ya normalizados */
{
    if (!bus[0]) return 1;
    for (const char *p = texto; *p; p++) { const char *a = p, *b = bus; while (*b && *a == *b) { a++; b++; } if (!*b) return 1; }
    return 0;
}
/* SOMA_748_FLUIDEZ: de cada juego del catalogo, su titulo normalizado, su clave y lo demas por lo que se busca (estudio, editora,
 * genero y otros nombres, normalizados y separados por \001), calculados una sola vez. Antes cada tecla del buscador los volvia a
 * calcular todos (unos 100.000 jt_normaliza por tecla). Si no hay memoria, se calcula como antes */
struct cat_cache { char norm[56]; char clave[JT_CLAVE_MAX]; uint32_t extra; };
static struct cat_cache *g_cc; static char *g_cc_pool; static int g_cc_n = -1;
static void cc_asegura(void)
{
    int n = jt_n();
    if (g_cc_n == n) return;
    if (g_cc) { kfree(g_cc); g_cc = 0; } if (g_cc_pool) { kfree(g_cc_pool); g_cc_pool = 0; }
    g_cc_n = n;
    uint32_t tope = 1;
    for (int i = 0; i < n; i++) { const struct jt_juego *j = jt_juego(i); tope += (uint32_t)(sl(j->desarrolla) + sl(j->edita) + sl(j->genero) + (j->otros ? sl(j->otros) : 0) + 5); }
    g_cc = (struct cat_cache *)kmalloc((uint32_t)n * sizeof *g_cc + 1); g_cc_pool = (char *)kmalloc(tope);
    if (!g_cc || !g_cc_pool) { if (g_cc) kfree(g_cc); if (g_cc_pool) kfree(g_cc_pool); g_cc = 0; g_cc_pool = 0; return; }
    uint32_t k = 0;
    for (int i = 0; i < n; i++) {
        const struct jt_juego *j = jt_juego(i);
        jt_normaliza(j->titulo, g_cc[i].norm, sizeof g_cc[i].norm);
        jt_clave(j->consola, j->titulo, g_cc[i].clave, sizeof g_cc[i].clave);
        g_cc[i].extra = k;
        const char *const C[3] = { j->desarrolla, j->edita, j->genero };
        for (int c = 0; c < 3; c++) {
            if (!C[c][0]) continue;
            char o[160]; jt_normaliza(C[c], o, sizeof o);
            for (uint32_t q = 0; o[q] && k + 2 < tope; q++) g_cc_pool[k++] = o[q];
            if (k + 1 < tope) g_cc_pool[k++] = '\001';
        }
        for (const char *p = j->otros; p && *p; ) {                      /* los otros nombres, uno a uno (como antes) */
            char nm[100]; uint32_t q = 0; while (*p && *p != '|' && q + 1 < sizeof nm) nm[q++] = *p++;
            nm[q] = 0; if (*p == '|') p++;
            char o[160]; jt_normaliza(nm, o, sizeof o);
            for (q = 0; o[q] && k + 2 < tope; q++) g_cc_pool[k++] = o[q];
            if (k + 1 < tope) g_cc_pool[k++] = '\001';
        }
        g_cc_pool[k < tope ? k : tope - 1] = 0; if (k + 1 < tope) k++;
    }
}
/* SOMA_701: el texto buscado (ya normalizado) en el estudio, la editora, el genero o los otros nombres de una ficha */
static int cat_coincide(int i, const char *bus)
{
    if (g_cc && i < g_cc_n) return contiene_n(g_cc_pool + g_cc[i].extra, bus);   /* SOMA_748 */
    const struct jt_juego *j = jt_juego(i); char o[160];
    const char *const C[3] = { j->desarrolla, j->edita, j->genero };
    for (int k = 0; k < 3; k++) { jt_normaliza(C[k], o, sizeof o); if (contiene_n(o, bus)) return 1; }
    for (const char *p = j->otros; p && *p; ) {
        char n[100]; uint32_t k = 0; while (*p && *p != '|' && k + 1 < sizeof n) n[k++] = *p++;
        n[k] = 0; if (*p == '|') p++;
        jt_normaliza(n, o, sizeof o); if (contiene_n(o, bus)) return 1;
    }
    return 0;
}
static void cuentas_rehace(void);
static uint32_t g_it_gen;                                               /* SOMA_760: cambia cada vez que se rehace la lista */
static void items_rehace(void)
{
    g_it_gen++;
    jt_carga(); generos(); cuentas_rehace(); cc_asegura();
    g_nit = 0; g_fis_n = 0; g_fis_conprecio = 0; g_fis_suma = 0;      /* SOMA_835 */
    for (int i = 0; i < CAT_LIB_MAX; i++) g_cat_lib[i] = -1;               /* SOMA_698: de cada juego del catalogo, su ROM (una vez) */
    for (int k = g_nlib - 1; k >= 0; k--) if (g_lib[k].cat >= 0 && g_lib[k].cat < CAT_LIB_MAX) g_cat_lib[g_lib[k].cat] = (int16_t)k;
    uint32_t cv = jtc_version();
    char bus[64]; jt_normaliza(g_bus, bus, sizeof bus);
    char busj[96]; jug_normaliza(g_bus, busj, sizeof busj);              /* SOMA_727: para buscar con faltas */
    g_bus_difuso = 0;
  for (int difuso = 0; difuso < 2; difuso++) {                         /* SOMA_727: sin nada exacto, lo parecido ("sonik") */
    if (difuso && (g_nit || !bus[0] || sl(busj) < 3)) break;
    g_bus_difuso = difuso;
    for (int pasada = 0; pasada < 2; pasada++) {
        int n = pasada ? g_nlib : jt_n();
        for (int i = 0; i < n && g_nit < JT_ITEMS_MAX; i++) {
            struct jt_item t; t.cat = -1; t.lib = -1;
            if (!pasada) {
                const struct jt_juego *j = jt_juego(i); t.cat = (int16_t)i; t.consola = (int8_t)j->consola;
                if (i < CAT_LIB_MAX) t.lib = g_cat_lib[i];
            } else {
                if (g_lib[i].cat >= 0 || g_lib[i].jt < 0) continue;   /* las del catalogo ya estan */
                t.lib = (int16_t)i; t.consola = g_lib[i].jt;
            }
            if (g_jv >= 0 && t.consola != g_jv) continue;
            if ((g_jt_tengo || g_jv == JV_MIOS) && t.lib < 0) continue;
            char tmp[96]; const char *ti;
            if (t.cat >= 0 && g_cc && t.cat < g_cc_n) {                  /* SOMA_748: ya calculado */
                ti = jt_juego(t.cat)->titulo; cpy(t.norm, g_cc[t.cat].norm, sizeof t.norm); cpy(t.clave, g_cc[t.cat].clave, sizeof t.clave);
            } else {
                ti = it_titulo(&t, tmp, sizeof tmp);
                jt_normaliza(ti, t.norm, sizeof t.norm);
                jt_clave(t.consola, t.cat >= 0 ? ti : g_lib[t.lib].nombre, t.clave, sizeof t.clave);   /* la misma clave que jt_empieza */
            }
            if (bus[0] && !difuso && !contiene_n(t.norm, bus) && !(t.cat >= 0 && cat_coincide(t.cat, bus))) continue;   /* SOMA_748: lo que mas descarta, primero */
            const struct jt_mio *m = jt_mio(t.clave, 0);
            if (g_jt_fisico && !(m && m->fisico)) continue;                   /* SOMA_835_FISICO */
            if (m && m->fisico) { g_fis_n++; if (m->precio >= 0) { g_fis_suma += m->precio; g_fis_conprecio++; } }
            t.anio = (int16_t)it_anio(&t); t.nota = m ? m->nota : JT_SIN_NOTA; t.minutos = m ? m->minutos : 0; t.ultima = m ? m->ultima : 0;
            if (g_jv == JV_FAV && !(m && m->fav)) continue;
            if (g_jv == JV_RECIENTES && !(m && m->ultima)) continue;
            if (g_jv == JV_LIBRES && !(t.cat >= 0 && jt_juego(t.cat)->libre >= 0)) continue;   /* SOMA_727: los que se descargan con un clic */
            if (g_jt_genero >= 0 && g_jt_genero < g_ngen) {
                if (t.cat < 0) continue;
                const char *gj = jt_juego(t.cat)->genero, *gs = g_generos[g_jt_genero];
                uint32_t k = 0; while (gs[k] && gj[k] == gs[k]) k++;
                if (gs[k] || (gj[k] && gj[k] != ',')) continue;
            }
            if (difuso && jug_titulo(busj, ti) < JUG_VALE) continue;
            if (t.lib >= 0) {                                        /* SOMA_698: la caratula de la ROM se busca una vez por indice (SOMA_748: solo de las que quedan) */
                struct juego *gl = &g_lib[t.lib];
                if (gl->cov_ver != cv) { gl->cov = (int16_t)jtc_busca(t.consola, t.cat, gl->ruta); gl->cov_ver = cv; }
                t.cov = gl->cov;
            } else t.cov = (int16_t)jtc_busca(t.consola, t.cat, 0);
            g_it[g_nit++] = t;
        }
    }
  }
    int orden = g_jv == JV_RECIENTES && g_jt_orden == JO_TITULO ? JO_ULTIMA : g_jt_orden;   /* los recientes, por fecha */
    g_tengo_primero = g_jv == JV_TODO || g_jv >= 0;                      /* SOMA_745: en el catalogo, los que tienes delante */
    int guarda = g_jt_orden; g_jt_orden = orden;
    /* SOMA_698: se ordenan indices (mezcla, estable) y luego se colocan las fichas siguiendo los ciclos: sin copiar fichas de mas */
    for (int i = 0; i < g_nit; i++) g_ord[i] = i;
    for (int an = 1; an < g_nit; an *= 2) {
        for (int i = 0; i < g_nit; i += 2 * an) {
            int m = i + an < g_nit ? i + an : g_nit, f = i + 2 * an < g_nit ? i + 2 * an : g_nit, a = i, b = m, k = i;
            while (a < m && b < f) g_ord_t[k++] = it_cmp_tengo(&g_it[g_ord[b]], &g_it[g_ord[a]]) < 0 ? g_ord[b++] : g_ord[a++];
            while (a < m) g_ord_t[k++] = g_ord[a++];
            while (b < f) g_ord_t[k++] = g_ord[b++];
        }
        for (int i = 0; i < g_nit; i++) g_ord[i] = g_ord_t[i];
    }
    for (int i = 0; i < g_nit; i++) {
        if (g_ord[i] == i || g_ord[i] < 0) continue;
        struct jt_item tmp = g_it[i]; int j = i;
        for (;;) { int k = g_ord[j]; g_ord[j] = -1; if (k == i) { g_it[j] = tmp; break; } g_it[j] = g_it[k]; j = k; }
    }
    g_jt_orden = guarda;
    /* SOMA_747_GUIA: donde empiezan los que no tienes (la rejilla los pone en otra fila, con su titulo) */
    g_sep = -1;
    if (g_tengo_primero && !g_jt_tengo) { int k = 0; while (k < g_nit && g_it[k].lib >= 0) k++; if (k > 0 && k < g_nit) g_sep = k; }
    g_it_hecho = 1;
    if (g_ficha_pend >= 0) {                                             /* SOMA_726: el jugador pidio su ficha */
        for (int i = 0; i < g_nit; i++) if (g_it[i].cat == g_ficha_pend) { g_sel = g_cur = i; g_modo = MO_FICHA; g_foco = 0; break; }
        g_ficha_pend = -1;
    }
}
/* SOMA_703: el orden de la barra lateral: por fabricante y, dentro, por anio */
static int g_lado_scroll, g_lado_tope, g_lado_x1, g_lado_y0, g_lado_y1;
/* SOMA_724_BARRAS_NEOGEO: las barras de desplazamiento se arrastran y, pulsando fuera del tirador, avanzan una pagina.
 * 1 la rejilla de la Juegoteca, 2 la lista de consolas. Cada una guarda donde se pinto (para el raton). */
enum { BARRA_REJILLA = 1, BARRA_LADO, BARRA_CONSOLA, BARRA_FICHA, BARRA_COLECCION, BARRA_N };   /* SOMA_855: 5, la de tu coleccion */   /* 3: la ficha de una consola; 4 (SOMA_746): la de un juego */
static int g_cons_scroll, g_ficha_scroll;
static struct barra { int x, y, h, bh, tope, pag; } g_barra[BARRA_N];
static int g_barra_arr, g_barra_off;
static int g_col_scroll;                                                 /* SOMA_855_DUPLICADOS_FLUIDOS (la pagina de tu coleccion, abajo) */
static int *barra_pos(int id) { return id == BARRA_LADO ? &g_lado_scroll : id == BARRA_CONSOLA ? &g_cons_scroll : id == BARRA_FICHA ? &g_ficha_scroll : id == BARRA_COLECCION ? &g_col_scroll : &g_scroll; }
/* SOMA_746_SIN_SOLAPES: lo que ocupa un boton antes de pintarlo, y pasar a la fila siguiente si no cabe */
static int ib_ancho(const char *t) { return t && t[0] ? 18 + 8 + tw(t, 13, 0) + 24 : 34; }
static void fila_sitio(int *bx, int *ry, int x0, int ancho, int w) { if (*bx > x0 && *bx + w > x0 + ancho) { *bx = x0; *ry += 40; } }
static int barra_by(const struct barra *b, int pos) { return b->y + (b->tope ? (b->h - b->bh) * pos / b->tope : 0); }
static void barra_pon(int id, int v, int suave)
{
    const struct barra *b = &g_barra[id];
    if (v > b->tope) v = b->tope;
    if (v < 0) v = 0;
    *barra_pos(id) = v;
    if (id == BARRA_REJILLA) { if (!suave) g_scroll_v = v; g_cur_vis = 0; }   /* arrastrando, la rejilla sigue al raton sin deslizarse */
}
/* pinta la barra (pista y tirador; mas ancha y clara con el raton encima o arrastrandola) y deja su zona para el raton */
static void barra_v(int id, int x, int y, int h, int pos, int tope, int total, int pag)
{
    struct barra *b = &g_barra[id];
    int bh = total > 0 ? (int)((int64_t)h * h / total) : h; if (bh < 30) bh = 30; if (bh > h) bh = h;
    b->x = x; b->y = y; b->h = h; b->bh = bh; b->tope = tope; b->pag = pag;
    if (tope <= 0) return;
    zs_pon(x - 6, y, 16, h, x - 6, y, 16, h, 0);                         /* SOMA_802 */
    int sobre = g_barra_arr == id || (g_mx >= x - 6 && g_mx < x + 10 && g_my >= y && g_my < y + h);
    int by = barra_by(b, pos);
    if (sobre) fb_fill_rrect_aa(x - 1, y, 8, h, 4, 0x18FFFFFFu);
    fb_fill_rrect_aa(x - 1, by, 8, bh, 4, g_barra_arr == id ? 0xD0FFFFFFu : sobre ? 0xA0FFFFFFu : 0x70FFFFFFu);   /* SOMA_1252: igual de ancha siempre, y que se vea */
    hit(x - 6, y, 16, h, H_BARRA, id);
}
static void barra_pulsa(int id, int my)
{
    if (id <= 0 || id >= BARRA_N) return;
    const struct barra *b = &g_barra[id]; int pos = *barra_pos(id), by = barra_by(b, id == BARRA_REJILLA ? g_scroll_v : pos);
    if (my >= by && my < by + b->bh) { g_barra_arr = id; g_barra_off = my - by; return; }
    barra_pon(id, pos + (my < by ? -b->pag : b->pag), 1);              /* fuera del tirador: una pagina (deslizandose) */
}
static int barra_arrastra(int my)
{
    int id = g_barra_arr; if (id <= 0 || id >= BARRA_N) return 0;
    const struct barra *b = &g_barra[id];
    int rango = b->h - b->bh; if (rango <= 0) return 0;
    int v = (int)((int64_t)(my - g_barra_off - b->y) * b->tope / rango);
    int antes = *barra_pos(id); barra_pon(id, v, 0);
    return *barra_pos(id) != antes;
}
/* SOMA_1252_BARRAS: la barra que hay bajo el raton (0, ninguna), y las teclas: flechas (si paso), RePag, AvPag, Inicio y Fin */
static int barra_bajo(int mx, int my) { for (int i = g_nh - 1; i >= 0; i--) { const struct hit *t = &g_hit[i]; if (t->tipo == H_BARRA && mx >= t->x && mx < t->x + t->w && my >= t->y && my < t->y + t->h) return t->val; } return 0; }
static int barra_tecla(int id, int c, int paso)
{
    const struct barra *b = &g_barra[id]; int d = c == 28 ? -b->pag : c == 29 ? b->pag : c == 1 ? -b->tope : c == 5 ? b->tope : paso && c == 16 ? -paso : paso && c == 14 ? paso : 0;
    if (!d) return 0;
    barra_pon(id, *barra_pos(id) + d, 1); return 1;
}
static int fab_antes(int a, int b);
static void jt_accion(int a);
/* SOMA_727_MANDO_SOFA: L y R del mando: la vista anterior o siguiente de la barra lateral (tus juegos, todos, favoritos, recientes y
 * cada consola en el orden de la barra) */
static void lado_paso(int d)
{
    int v[JT_N + 5], n = 0;
    v[n++] = JV_MIOS; v[n++] = JV_TODO; v[n++] = JV_FAV; v[n++] = JV_RECIENTES; v[n++] = JV_LIBRES;
    int ord[JT_N]; for (int c = 0; c < JT_N; c++) ord[c] = c;
    for (int i = 1; i < JT_N; i++) { int x = ord[i], j = i - 1; while (j >= 0 && fab_antes(x, ord[j])) { ord[j + 1] = ord[j]; j--; } ord[j + 1] = x; }
    for (int k = 0; k < JT_N; k++) v[n++] = ord[k];
    int i = 0; while (i < n && v[i] != g_jv) i++;
    i = i >= n ? 0 : (i + d + n) % n;
    jt_accion(A_JT_VISTA0 + v[i]);
    g_cur_vis = 1;
}
static int fab_antes(int a, int b)
{
    const struct jt_ficha_consola *x = jt_consola(a), *y = jt_consola(b);
    const char *p = x->fabricante, *q = y->fabricante;
    while (*p && baja(*p) == baja(*q)) { p++; q++; }
    if (baja(*p) != baja(*q)) return baja(*p) < baja(*q);
    return x->anio < y->anio;
}
static int g_cuenta[JT_N + 1][2]; static int g_cuenta_ok;               /* SOMA_717: las cuentas de la barra, una vez por cambio */
/* SOMA_747_GUIA: consolas que no juegan sin la BIOS de la consola de verdad (SOMA no la trae: tiene derechos de autor). Se mira en
 * las mismas carpetas que al jugar (busca_pieza); el resultado se guarda y se vuelve a mirar a los 20 s */
static const struct emu_sis *sis_de(int consola) { for (int k = 0; EMU_SISTEMAS[k]; k++) if (jt_consola_por_nombre(EMU_SISTEMAS[k]->nombre) == consola) return EMU_SISTEMAS[k]; return 0; }
static int bios_obligada(const struct emu_sis *s)
{
    if (!s || !s->piezas || !s->piezas[0] || s == &EMU_GBA || s == &EMU_NG) return 0;    /* la Game Boy Advance: SOMA hace de BIOS; SOMA_1402: y la Neo Geo, con la suya */
    for (const char *p = s->piezas[0]; *p; ) {                           /* el MSX: trae C-BIOS, que es libre */
        if (*p == '*') p++;
        char nom[64]; uint32_t k = 0; while (*p && *p != '|' && k + 1 < sizeof nom) nom[k++] = *p++;
        nom[k] = 0; if (*p == '|') p++;
        uint32_t n = 0; if (emu_bios_libre(nom, &n)) return 0;
    }
    return 1;
}
static int8_t g_bios_falta[JT_N]; static uint64_t g_bios_t[JT_N];
static int bios_falta(int c)
{
    if (c < 0 || c >= JT_N) return 0;
    uint64_t ahora = timer_get_uptime_ms();
    if (g_bios_t[c] && ahora - g_bios_t[c] < 20000) return g_bios_falta[c];
    const struct emu_sis *s = sis_de(c); int f = 0;
    if (bios_obligada(s)) { char o[220]; int v = 0; f = busca_pieza(s->piezas[0], "", o, sizeof o, &v) <= 0; }
    g_bios_falta[c] = (int8_t)f; g_bios_t[c] = ahora ? ahora : 1;
    return f;
}
/* el aviso (si falta): lo que hay que poner y donde. Devuelve el alto que ocupa */
static int aviso_bios(int x, int y, int w, int c)
{
    if (!bios_falta(c)) return 0;
    const struct emu_sis *s = sis_de(c);
    char m[400]; m[0] = 0; cat(m, "Para jugar a la ", sizeof m); cat(m, jt_consola(c)->nombre, sizeof m); cat(m, " hace falta su BIOS (", sizeof m);
    for (int k = 0; s->piezas[k] && k < 3; k++) {
        if (k) cat(m, " + ", sizeof m);
        const char *p = s->piezas[k]; if (*p == '*') p++;
        char nom[64]; uint32_t q = 0; while (*p && *p != '|' && q + 1 < sizeof nom) nom[q++] = *p++;
        nom[q] = 0; cat(m, nom, sizeof m);
    }
    cat(m, "). Ponla junto a sus juegos o en /modelos/roms/bios. SOMA no la trae porque tiene derechos de autor.", sizeof m);
    int a = alto_parrafo(w - 56, m, 12, 4), h = a + 20 < 44 ? 44 : a + 20;
    fb_fill_rrect_aa(x, y, w, h, 10, 0xFF3A2A0Cu);
    fb_fill_circle(x + 22, y + 22, 10, 0x00F59E0Bu); txm(x + 12, y + 12, 20, 20, "!", 13, 0x00000000u, WF_BOLD);
    parrafo(x + 44, y + (h - a) / 2, w - 56, m, 12, 0x00FDE68Au, 4);
    return h;
}
static void cuenta_consola(int c, int *tengo, int *total)
{
    if (g_cuenta_ok && c >= -1 && c < JT_N) { *tengo = g_cuenta[c + 1][0]; *total = g_cuenta[c + 1][1]; return; }
    *tengo = *total = 0;
    for (int i = 0; i < jt_n(); i++) if (c < 0 || jt_juego(i)->consola == c) (*total)++;
    for (int i = 0; i < g_nlib; i++) if (g_lib[i].jt >= 0 && (c < 0 || g_lib[i].jt == c)) { (*tengo)++; if (g_lib[i].cat < 0) (*total)++; }
}
static void cuentas_rehace(void)                                         /* SOMA_748: de una pasada (antes, una por consola) */
{
    for (int c = 0; c <= JT_N; c++) g_cuenta[c][0] = g_cuenta[c][1] = 0;
    for (int i = 0; i < jt_n(); i++) { int c = jt_juego(i)->consola; if (c >= 0 && c < JT_N) g_cuenta[c + 1][1]++; g_cuenta[0][1]++; }
    for (int i = 0; i < g_nlib; i++) { int c = g_lib[i].jt; if (c < 0 || c >= JT_N) continue;
        g_cuenta[c + 1][0]++; g_cuenta[0][0]++; if (g_lib[i].cat < 0) { g_cuenta[c + 1][1]++; g_cuenta[0][1]++; } }
    g_cuenta_ok = 1;
}

/* ---------------------------------------------------------------- la caratula (la hecha aqui; las de verdad, en el 698) */
/* ---------------------------------------------------------------- SOMA_698_CARATULAS: lo que las caratulas piden al sistema */
static int jc_dec(const uint8_t *d, uint32_t n, int mw, int mh, uint32_t **px, int *w, int *h)
{
    struct wimg o;
    if (wi_decode_fit(d, n, &o, mw, mh) != 0 || !o.px || o.w <= 0 || o.h <= 0) { wi_free(&o); return -1; }   /* en imgdec, ring 3 */
    *px = o.px; *w = o.w; *h = o.h; o.px = 0; wi_free(&o);
    return 0;
}
static void jc_libimg(uint32_t *p) { kfree(p); }
static int jc_desc(const char *url, uint8_t **d, uint32_t *n)
{
    struct wn_req rq; __builtin_memset(&rq, 0, sizeof rq);
    struct wn_resp *rs = (struct wn_resp *)kmalloc(sizeof *rs);
    if (!rs) return -1;
    __builtin_memset(rs, 0, sizeof *rs);
    rq.url = url; rq.accept = "image/png,image/*"; rq.timeout_ms = 15000; rq.max_body = JTC_ARCHIVO_MAX; rq.want_binary = 1; rq.direct = 1;
    int e = wn_fetch_isolated(&rq, rs);                                   /* en netsvc, ring 3 */
    int ok = e == 0 && rs->status == 200 && rs->body && rs->len;
    int sin_red = e != 0 || rs->status <= 0 || rs->status >= 500 || rs->status == 403 || rs->status == 429;   /* SOMA_725: no contesta, falla o no nos deja: probar el otro */
    if (ok) { *d = (uint8_t *)rs->body; *n = rs->len; rs->body = 0; rs->len = 0; }
    wn_free_isolated(rs); kfree(rs);
    return ok ? 0 : sin_red ? -2 : -1;
}
/* SOMA_737_CARATULAS_GUARDAR: en una unidad, el motivo exacto si no se puede (para decirlo) */
static const char *g_jc_err = "";
static int jc_escribe(const char *r, const uint8_t *d, uint32_t n)
{
#ifndef WEB_HOST_TEST
    if (unid_ruta(r, 0) >= 0) { int e = unid_escribir(r, d, n, 0); if (e) g_jc_err = exfat_err_str(e); return e ? -1 : 0; }
#endif
    if (vfs_write(r, (const char *)d, n) < 0) { g_jc_err = "no se pudo escribir"; return -1; }
    return 0;
}
static int jc_carpeta(const char *r) { (void)vfs_unid_mkdir(r); return 0; }
static void *jc_reserva(uint32_t n) { return kmalloc(n ? n : 1); }
static void jc_libera(void *p) { if (p) kfree(p); }
static struct kmutex g_jc_lk; static int g_jc_lk_ok;
static void jc_cierra(void) { if (!g_jc_lk_ok) { kmutex_init(&g_jc_lk, "caratulas"); g_jc_lk_ok = 1; } kmutex_lock(&g_jc_lk); }
static void jc_abre(void) { kmutex_unlock(&g_jc_lk); }
/* SOMA_760_CARATULAS_YA: anadir al final (el album de caratulas). En Mi unidad, de verdad al final; fuera (en QEMU, la memoria), leyendo
 * y reescribiendo, que alli es pequeno */
static int jc_anade(const char *r, const uint8_t *d, uint32_t n)
{
#ifndef WEB_HOST_TEST
    if (unid_ruta(r, 0) >= 0) return unid_anadir(r, d, n, 0) ? -1 : 0;
#endif
    int t = vfs_size(r); if (t < 0) t = 0;
    uint8_t *b = (uint8_t *)kmalloc((uint32_t)t + n);
    if (!b) return -1;
    if (t && vfs_read_at(r, 0, b, (uint32_t)t) != t) { kfree(b); return -1; }
    __builtin_memcpy(b + t, d, n);
    int e = vfs_write(r, (const char *)b, (uint32_t)t + n) < 0 ? -1 : 0;
    kfree(b);
    return e;
}
#ifndef WEB_HOST_TEST
static void jc_espera(uint32_t ms) { thread_sleep(ms); }                 /* SOMA_834_CARATULAS_TODAS: pausa cuando falla la red */
#else
#define jc_espera 0
#endif
static const struct jtc_ops JC_OPS = { tam_archivo, lee_trozo, jc_dec, jc_libimg, jc_desc, jc_escribe, jc_carpeta, jc_reserva, jc_libera, jc_cierra, jc_abre, jc_anade, jc_espera };
/* SOMA_739_RAPIDO: dos hilos (mientras uno lee del disco o espera a imgdec, el otro prepara otra); cada vuelta cede la CPU si toca */
#define JC_HILOS 2
static volatile int g_jc_hilo[JC_HILOS]; static int g_jc_aviso;
static int ci_trabaja(void);                                             /* SOMA_739: las imagenes de las consolas */
static int ci_pendiente(void);
#ifndef WEB_HOST_TEST
static void jc_hilo(void *a)                                             /* lee, decodifica y descarga sin parar la ventana */
{
    volatile int *yo = (volatile int *)a;
    int ocioso = 0;
    for (;;) {
        thread_preempt_point();
        if (ci_trabaja() || jtc_trabaja()) { ocioso = 0; continue; }
        thread_sleep(40);
        if (++ocioso < 75) continue;                                     /* tres segundos sin nada: se va */
        __atomic_store_n(yo, 0, __ATOMIC_RELEASE);
        if ((!jtc_pendiente() && !ci_pendiente()) || __atomic_exchange_n(yo, 1, __ATOMIC_ACQ_REL)) return;
        ocioso = 0;
    }
}
#endif
static void jc_despierta(void)
{
    if (!jtc_pendiente() && !ci_pendiente()) return;
#ifdef WEB_HOST_TEST
    while (ci_trabaja() || jtc_trabaja()) {}                             /* en las pruebas, en el momento */
#else
    for (int k = 0; k < JC_HILOS; k++)
        if (!__atomic_exchange_n(&g_jc_hilo[k], 1, __ATOMIC_ACQ_REL) && !thread_create("consolas-caratulas", jc_hilo, (void *)&g_jc_hilo[k])) g_jc_hilo[k] = 0;
#endif
}
/* ---------------------------------------------------------------- SOMA_739_RAPIDO: la imagen de cada consola
 * (third_party/retroarch_assets, CC BY 4.0, incrustadas). Se decodifican en imgdec por los hilos de las caratulas, la primera vez
 * que se piden, y quedan en dos tamanos con su transparencia: CI_P (la lista de consolas) y CI_G (la ficha de la consola). */
#define CI_P 24
#define CI_G 168
static struct { uint32_t *p, *g; volatile int est; } g_ci[JT_N];          /* est: 0 nada, 1 pedida, 2 haciendose, 3 lista, 4 mal */
static int ci_pendiente(void) { for (int c = 0; c < JT_N; c++) if (g_ci[c].est == 1) return 1; return 0; }
static void ci_reduce(const uint32_t *s, int sw, int sh, uint32_t *d, int dw, int dh)   /* media por areas, con el alfa (premultiplicado) */
{
    for (int y = 0; y < dh; y++) for (int x = 0; x < dw; x++) {
        int x0 = x * sw / dw, x1 = (x + 1) * sw / dw, y0 = y * sh / dh, y1 = (y + 1) * sh / dh;
        if (x1 <= x0) x1 = x0 + 1;
        if (y1 <= y0) y1 = y0 + 1;
        uint32_t r = 0, g = 0, b = 0, a = 0, n = 0;
        for (int v = y0; v < y1; v++) for (int u = x0; u < x1; u++) { uint32_t c = s[v * sw + u], al = c >> 24; a += al; r += ((c >> 16) & 255) * al; g += ((c >> 8) & 255) * al; b += (c & 255) * al; n++; }
        d[y * dw + x] = a ? (a / n) << 24 | (r / a) << 16 | (g / a) << 8 | (b / a) : 0;
    }
}
static int ci_trabaja(void)
{
    int c = 0;
    for (; c < JT_N; c++) if (g_ci[c].est == 1 && __atomic_compare_exchange_n(&g_ci[c].est, &(int){1}, 2, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) break;
    if (c >= JT_N) return 0;
    uint32_t n = 0; const uint8_t *png = jt_consola_png(jt_consola(c)->clave, &n);
    uint32_t *px = 0; int w = 0, h = 0, ok = 0;
    if (png && !jc_dec(png, n, CI_G, CI_G, &px, &w, &h) && px && w > 8 && h > 8) {
        uint32_t *p = (uint32_t *)kmalloc(CI_P * CI_P * 4), *g = (uint32_t *)kmalloc(CI_G * CI_G * 4);
        if (p && g) { ci_reduce(px, w, h, p, CI_P, CI_P); ci_reduce(px, w, h, g, CI_G, CI_G); g_ci[c].p = p; g_ci[c].g = g; ok = 1; }
        else { if (p) kfree(p); if (g) kfree(g); }
    }
    if (px) jc_libimg(px);
    __atomic_store_n(&g_ci[c].est, ok ? 3 : 4, __ATOMIC_RELEASE);
    if (ok) ++g_ver;
    return 1;
}
/* la imagen de la consola (CI_P o CI_G de lado, ARGB con alfa), o 0 si aun no esta (se pide) */
static const uint32_t *ci_imagen(int c, int grande)
{
    if (c < 0 || c >= JT_N) return 0;
    int e = __atomic_load_n(&g_ci[c].est, __ATOMIC_ACQUIRE);
    if (e == 3) return grande ? g_ci[c].g : g_ci[c].p;
    if (e == 0) { g_ci[c].est = 1; jc_despierta(); }
    return 0;
}
/* descargar las que faltan de la lista que se ve (o solo una) */
static int jc_pide(const struct jt_item *t)
{
    char tmp[96];
    return t->cov < 0 && jtc_descarga_pide(t->consola, t->cat, t->lib >= 0 ? g_lib[t->lib].ruta : "", it_titulo(t, tmp, sizeof tmp));
}
static void jc_descarga_vista(void)
{
    int n = 0;
    for (int pasada = 0; pasada < 2; pasada++)                           /* SOMA_714: primero las de los juegos que tienes */
        for (int i = 0; i < g_nit; i++) if ((g_it[i].lib >= 0) == !pasada) n += jc_pide(&g_it[i]);
    if (n) { g_jc_aviso = 1; avisa(n == 1 ? "Buscando 1 car\303\241tula en libretro-thumbnails\342\200\246" : "Buscando car\303\241tulas en libretro-thumbnails\342\200\246"); }
    else avisa("Todas las de esta lista ya tienen car\303\241tula.");
    jc_despierta();
}

/* en cada tick: algo nuevo que pintar, y el aviso al acabar una tanda de descargas */
static int jc_tick(void)
{
    int r = jtc_nuevo();
    int hechas, total, bien; jtc_descarga_estado(&hechas, &total, &bien);
    if (g_jc_aviso && total && hechas >= total) {
        g_jc_aviso = 0;
        char m[120]; m[0] = 0;
        if (bien) lib_lista_guarda();                                    /* SOMA_737_LISTA_ROMS: las bajadas, en la lista */
        if (bien && jtc_descarga_en_alterna()) { cat(m, "Car\303\241tulas: ", sizeof m); num(m, sizeof m, bien); cat(m, " encontradas. Guardadas en /usuario/caratulas: ", sizeof m); cat(m, roms_dir(), sizeof m); cat(m, " dice \302\253", sizeof m); cat(m, g_jc_err, sizeof m); cat(m, "\302\273.", sizeof m); avisa(m); }   /* SOMA_737_CARATULAS_GUARDAR */
        else if (bien) { cat(m, "Car\303\241tulas: ", sizeof m); num(m, sizeof m, bien); cat(m, " de ", sizeof m); num(m, sizeof m, total); cat(m, " encontradas (en ", sizeof m); cat(m, roms_dir(), sizeof m); cat(m, "/caratulas).", sizeof m); avisa(m); }
        else if (jtc_descarga_no_guardadas()) { cat(m, "Se baj\303\263 la car\303\241tula, pero no se pudo guardar en ", sizeof m); cat(m, roms_dir(), sizeof m); cat(m, "/caratulas ni en /usuario/caratulas (", sizeof m); cat(m, g_jc_err, sizeof m); cat(m, ").", sizeof m); avisa_t(m, 1); }   /* SOMA_735, SOMA_737 */
        else if (jtc_descarga_sin_red()) avisa_t("No hay conexi\303\263n con los servidores de car\303\241tulas (libretro y GitHub): mira la red en Ajustes.", 1);   /* SOMA_725 */
        else if (total == 1) avisa_t("Ese juego no tiene car\303\241tula en libretro-thumbnails (o tu ROM no tiene el nombre de No-Intro). Puedes poner una tuya con Elegir imagen.", 1);
        else avisa_t("Ninguno de esos juegos tiene car\303\241tula en libretro-thumbnails (o sus ROM no tienen el nombre de No-Intro).", 1);
        r = 1;
    }
    /* el progreso. SOMA_798_JUEGOTECA_FLUIDA: antes, mientras bajaban, repintaba la ventana entera en cada latido (cada 8 ms) durante
     * medio segundo de cada segundo; ahora cuando avanza y cada medio segundo */
    {   static int fase = -1, hechas_ant = -1;
        if (total && hechas < total) { int f = (int)(g_ult_tick / 500) % 2; if (f != fase || hechas != hechas_ant) { fase = f; hechas_ant = hechas; r = 1; } }
        else { fase = -1; hechas_ant = -1; } }
    return r;
}
/* ---------------------------------------------------------------- SOMA_728_CAJAS: la caratula hecha aqui, como una caja de la epoca
 * Arriba, el lomo negro con el nombre de la consola y una linea de su color; detras, un dibujo vectorial suave segun el genero
 * (plataformas, naves y estrellas, un balon, una carretera, piezas de puzle, montanas, dos golpes, un laberinto...) que cambia con
 * cada titulo; el titulo grande con su sombra; abajo, una franja oscura con el genero y el anio. */
static uint32_t caja_hash(const char *s) { uint32_t h = 2166136261u; while (s && *s) { h ^= (uint8_t)*s++; h *= 16777619u; } return h; }
static int caja_tiene(const char *g, const char *p) { for (; *g; g++) { const char *a = g, *b = p; while (*b && (*a | 32) == (*b | 32)) { a++; b++; } if (!*b) return 1; } return 0; }
enum { CM_NADA, CM_PLATAFORMAS, CM_NAVES, CM_DEPORTE, CM_CARRERAS, CM_PUZLE, CM_ROL, CM_LUCHA, CM_LABERINTO };
static int caja_motivo(const char *g)
{
    if (!g || !*g) return CM_NADA;
    if (caja_tiene(g, "plataforma")) return CM_PLATAFORMAS;
    if (caja_tiene(g, "disparo") || caja_tiene(g, "matamarciano") || caja_tiene(g, "shoot")) return CM_NAVES;
    if (caja_tiene(g, "deporte") || caja_tiene(g, "futbol") || caja_tiene(g, "golf") || caja_tiene(g, "tenis")) return CM_DEPORTE;
    if (caja_tiene(g, "carrera") || caja_tiene(g, "conducc")) return CM_CARRERAS;
    if (caja_tiene(g, "puzle") || caja_tiene(g, "puzzle") || caja_tiene(g, "tablero")) return CM_PUZLE;
    if (caja_tiene(g, "rol") || caja_tiene(g, "aventura") || caja_tiene(g, "estrategia")) return CM_ROL;
    if (caja_tiene(g, "lucha") || caja_tiene(g, "beat")) return CM_LUCHA;
    if (caja_tiene(g, "laberinto") || caja_tiene(g, "accion")) return CM_LABERINTO;
    return CM_NADA;
}
#define CX(u) (x + (int)((int64_t)(u) * w / 100))                         /* en centesimas de la caja */
#define CY(v) (y + (int)((int64_t)(v) * h / 100))
static void caja_linea(int x, int y, int w, int h, int u0, int v0, int u1, int v1, int grosor, uint32_t c) { fb_line_aa(CX(u0) * 16, CY(v0) * 16, CX(u1) * 16, CY(v1) * 16, grosor * 16, c); }
static void caja_circulo(int x, int y, int w, int h, int u, int v, int r, uint32_t c) { int rp = r * w / 100; fb_fill_rrect_aa(CX(u) - rp, CY(v) - rp, rp * 2, rp * 2, rp, c); }
static void caja_rect(int x, int y, int w, int h, int u, int v, int du, int dv, uint32_t c) { fb_fill_rrect_aa(CX(u), CY(v), du * w / 100, dv * h / 100, 3, c); }
static void caja_dibujo(int x, int y, int w, int h, int m, uint32_t hs, uint32_t claro)
{
    uint32_t a1 = 0x26000000u | (claro & 0xFFFFFF), a2 = 0x40000000u | (claro & 0xFFFFFF), bl = 0x30FFFFFFu;
    int d = (int)(hs % 17) - 8, e = (int)((hs >> 8) % 13) - 6;           /* cada titulo, un poco distinto */
    switch (m) {
    case CM_PLATAFORMAS:
        caja_circulo(x, y, w, h, 76 + d / 2, 24, 13, a1);                  /* el sol */
        caja_rect(x, y, w, h, 8, 46 + e, 34, 5, a2); caja_rect(x, y, w, h, 52, 36 - e, 36, 5, a2); caja_rect(x, y, w, h, 30, 60, 40, 5, a2);
        caja_circulo(x, y, w, h, 20, 40 + e, 4, bl); caja_circulo(x, y, w, h, 62, 30 - e, 4, bl);   /* monedas */
        break;
    case CM_NAVES:
        for (int i = 0; i < 22; i++) { uint32_t r = hs * (uint32_t)(i * 2654435761u + 1); caja_circulo(x, y, w, h, (int)(r % 96) + 2, (int)((r >> 8) % 70) + 14, 1, i % 4 ? a2 : bl); }
        caja_linea(x, y, w, h, 50 + d, 40, 38 + d, 64, 3, a2); caja_linea(x, y, w, h, 50 + d, 40, 62 + d, 64, 3, a2); caja_linea(x, y, w, h, 38 + d, 64, 62 + d, 64, 3, a2);
        caja_linea(x, y, w, h, 50 + d, 36, 50 + d, 18, 2, bl);
        break;
    case CM_DEPORTE:
        caja_circulo(x, y, w, h, 58 + d, 44, 26, a1);
        caja_linea(x, y, w, h, 34 + d, 44, 82 + d, 44, 2, a2); caja_linea(x, y, w, h, 58 + d, 22, 58 + d, 66, 2, a2);
        caja_linea(x, y, w, h, 0, 70, 100, 62, 2, a1);
        break;
    case CM_CARRERAS:
        caja_linea(x, y, w, h, 46, 22, 6, 82, 4, a2); caja_linea(x, y, w, h, 54, 22, 94, 82, 4, a2);
        for (int i = 0; i < 4; i++) caja_linea(x, y, w, h, 50, 26 + i * 15, 50, 32 + i * 15 + i * 3, 2 + i, bl);
        caja_circulo(x, y, w, h, 50, 22, 6, a1);
        break;
    case CM_PUZLE: {
        static const int8_t P[4][4][2] = { { {0,0},{1,0},{2,0},{1,1} }, { {0,0},{0,1},{0,2},{1,2} }, { {0,0},{1,0},{0,1},{1,1} }, { {0,0},{1,0},{1,1},{2,1} } };
        for (int k = 0; k < 4; k++) {
            int pz = (int)((hs >> (k * 3)) % 4), ox = 10 + k * 22 + (k % 2) * 4, oy = 26 + (k * 13 + e * 2 + 40) % 40;
            for (int q = 0; q < 4; q++) caja_rect(x, y, w, h, ox + P[pz][q][0] * 8, oy + P[pz][q][1] * 7, 7, 6, k % 2 ? a2 : a1);
        }
        break; }
    case CM_ROL:
        caja_linea(x, y, w, h, 0, 70, 30 + d, 34, 3, a2); caja_linea(x, y, w, h, 30 + d, 34, 52 + d, 60, 3, a2);
        caja_linea(x, y, w, h, 44 + d, 52, 70 + d, 26, 3, a2); caja_linea(x, y, w, h, 70 + d, 26, 100, 66, 3, a2);
        caja_circulo(x, y, w, h, 82, 20, 7, bl);                              /* la luna */
        break;
    case CM_LUCHA:
        caja_linea(x, y, w, h, 12, 22 + e, 88, 70 + e, 6, a2); caja_linea(x, y, w, h, 88, 26 - e, 14, 66 - e, 4, a1);
        caja_circulo(x, y, w, h, 50, 46, 9, bl);
        break;
    case CM_LABERINTO:
        for (int i = 0; i < 6; i++) { int v = 24 + i * 9; caja_linea(x, y, w, h, i % 2 ? 10 : 30, v, i % 2 ? 70 : 90, v, 2, a2); }
        caja_circulo(x, y, w, h, 20 + (int)(hs % 60), 28 + ((int)(hs >> 4) % 5) * 9, 3, bl);
        break;
    default:
        for (int i = 0; i < 4; i++) caja_circulo(x, y, w, h, 70 + d, 40 + e, 34 - i * 8, i % 2 ? a1 : a2);
        break;
    }
}
#undef CX
#undef CY
static void pinta_caja(int x, int y, int w, int h, const struct jt_item *t, uint32_t col, const struct jt_ficha_consola *c)
{
    char tmp[96]; const char *ti = it_titulo(t, tmp, sizeof tmp);
    const char *genero = t->cat >= 0 ? jt_juego(t->cat)->genero : "";
    uint32_t hs = caja_hash(ti);
    fb_gradient_v(x, y, w, h, oscurece(col, 300), oscurece(col, 70));
    struct recorte rc_ = clip_mete(x, y, w, h);
    caja_dibujo(x, y, w, h, caja_motivo(genero), hs, oscurece(col, 520));
    clip_saca(rc_);
    int sb = h / 9; if (sb < 16) sb = 16; if (sb > 26) sb = 26;            /* el lomo */
    rect(x, y, w, sb, 0x000B0B10u);
    rect(x, y + sb, w, 2, oscurece(col, 420));
    if (w >= 90) txc(x + 8, y, w - 16, sb, c ? c->nombre : "", sb >= 22 ? 12 : 10, 0x00FFFFFFu, WF_BOLD);
    int pie = w > 120 ? 48 : 26;                                          /* la franja de abajo */
    fb_fill_rect_alpha(x, y + h - pie - 16, w, 16, 0x30000000u);
    fb_fill_rect_alpha(x, y + h - pie, w, pie, 0x80000000u);
    {   struct recorte r2 = clip_mete(x + 6, y + sb + 6, w - 12, h - sb - pie - 10);
        int px = w > 200 ? 24 : w > 120 ? 17 : 11, lh = px * 3 / 2 + 2, nl = (h - sb - pie - 26) / lh;
        nl = nl < 1 ? 1 : nl > 5 ? 5 : nl;
        int ty = y + sb + 14;
        parrafo_f(x + 15, ty + 2, w - 26, ti, px, 0x00101010u, nl, WF_BOLD);   /* la sombra */
        parrafo_f(x + 13, ty, w - 26, ti, px, 0x00FFFFFFu, nl, WF_BOLD);
        clip_saca(r2); }
    int an = it_anio(t);
    if (w > 120) {
        if (genero[0]) { char g[32]; uint32_t k = 0; while (genero[k] && genero[k] != ',' && k + 1 < sizeof g) { g[k] = genero[k]; k++; } g[k] = 0;
                         txc(x + 10, y + h - pie + 4, w - 20, 20, g, 11, 0x00E2E8F0u, 0); }
        if (an) { char a[8]; a[0] = 0; num(a, sizeof a, an); txc(x + 10, y + h - pie + 22, w - 20, 22, a, 12, 0x00F8FAFCu, WF_BOLD); }
    } else if (an) { char a[8]; a[0] = 0; num(a, sizeof a, an); txc(x + 6, y + h - pie, w - 12, pie, a, 10, 0x00E5E7EBu, 0); }
}
/* SOMA_798_JUEGOTECA_FLUIDA: la caja de un juego sin caratula (pinta_caja) es un dibujo vectorial con decenas de lineas y circulos
 * suavizados, el titulo con sombra, el genero y el ano: en el perfil de la Juegoteca, mas de la mitad de lo que cuesta pintarla. Y
 * se pintaba entera cada vez que algo cambiaba (el raton pasa a otra tarjeta, cada paso del desplazamiento suave). Ahora se dibuja
 * una vez, en una imagen aparte (fb_target_begin), y despues solo se copia. La caja es opaca y su dibujo no depende de donde
 * este, asi que sale igual punto a punto. Se guardan las CJ_N ultimas usadas (cada una con su tamano y su tema). */
#define CJ_N 64
static struct { uint32_t *px; int w, h, tema; uint32_t clave, uso; } g_cj[CJ_N];
static uint32_t g_cj_uso, g_cj_hechas, g_cj_copiadas;                    /* para las pruebas: cuantas se dibujaron y cuantas se copiaron */
static int g_cj_on = 1;                                                  /* 0: sin guardar (la prueba compara las dos) */
static uint32_t cj_clave(const struct jt_item *t, const char *ti, uint32_t col, const struct jt_ficha_consola *c)
{
    uint32_t h = caja_hash(ti);
    h = (h ^ (uint32_t)t->consola) * 16777619u; h = (h ^ (uint32_t)(t->cat + 1)) * 16777619u; h = (h ^ (uint32_t)(t->lib + 1)) * 16777619u;
    h = (h ^ col) * 16777619u; h = (h ^ (uint32_t)it_anio(t)) * 16777619u;
    if (c) h = (h ^ caja_hash(c->nombre)) * 16777619u;
    if (t->cat >= 0) h = (h ^ caja_hash(jt_juego(t->cat)->genero)) * 16777619u;
    return h;
}
static void pinta_caja_guardada(int x, int y, int w, int h, const struct jt_item *t, uint32_t col, const struct jt_ficha_consola *c)
{
#ifdef WEB_HOST_TEST
    if (g_zona_on) { pinta_caja(x, y, w, h, t, col, c); return; }    /* la prueba de solapes mira lo que se dibuja */
#endif
    if (!g_cj_on || fb_target_on() || w <= 0 || h <= 0 || w > 1024 || h > 1024) { pinta_caja(x, y, w, h, t, col, c); return; }
    char tmp[96]; const char *ti = it_titulo(t, tmp, sizeof tmp);
    uint32_t k = cj_clave(t, ti, col, c); int tema = fb_tema_puesto();
    int libre = 0;
    for (int i = 0; i < CJ_N; i++) {
        if (g_cj[i].px && g_cj[i].clave == k && g_cj[i].w == w && g_cj[i].h == h && g_cj[i].tema == tema) {
            g_cj[i].uso = ++g_cj_uso; g_cj_copiadas++;
            fb_blit(x, y, g_cj[i].px, w, h, w);
            return;
        }
        if (g_cj[i].uso < g_cj[libre].uso) libre = i;                    /* la que hace mas que no se usa (o una vacia) */
    }
    if (g_cj[libre].px && (g_cj[libre].w != w || g_cj[libre].h != h)) { kfree(g_cj[libre].px); g_cj[libre].px = 0; }
    if (!g_cj[libre].px) g_cj[libre].px = (uint32_t *)kmalloc((size_t)w * (size_t)h * 4u);
    if (!g_cj[libre].px) { pinta_caja(x, y, w, h, t, col, c); return; } /* sin memoria: como antes */
    fb_target_begin(g_cj[libre].px, (uint32_t)w, (uint32_t)h);
    pinta_caja(0, 0, w, h, t, col, c);
    fb_target_end();
    g_cj[libre].w = w; g_cj[libre].h = h; g_cj[libre].tema = tema; g_cj[libre].clave = k; g_cj[libre].uso = ++g_cj_uso; g_cj_hechas++;
    fb_blit(x, y, g_cj[libre].px, w, h, w);
}
/* SOMA_760_CARATULAS_YA: que al desplazar ya esten. Las dos filas de debajo de lo que se ve y la de encima, con prioridad (la ventana
 * las pide como si fueran a verse); y, en reposo, poco a poco el resto de la lista desde donde se esta (solo si cabe en la cache: no
 * saca nada). El hilo de las caratulas siempre hace antes lo que se ve. */
static int rejilla_item(int sl_, int sep, int pad) { return sep < 0 ? sl_ : sl_ < pad ? (sl_ < sep ? sl_ : -1) : sep + (sl_ - pad); }
static void rejilla_precarga(int f0, int f_ult, int filas, int col, int slots, int sep, int pad, int cwd)
{
    int pedidas = 0;
    for (int f = f_ult + 1; f <= f_ult + 2 && f < filas; f++)
        for (int c = 0; c < col; c++) { int sl_ = f * col + c; if (sl_ >= slots) break; int i = rejilla_item(sl_, sep, pad);
                                         if (i >= 0 && g_it[i].cov >= 0) { jtc_precarga(g_it[i].cov, cwd, 200, 1); pedidas++; } }
    if (f0 > 0)
        for (int c = 0; c < col; c++) { int sl_ = (f0 - 1) * col + c; if (sl_ >= slots) break; int i = rejilla_item(sl_, sep, pad);
                                         if (i >= 0 && g_it[i].cov >= 0) { jtc_precarga(g_it[i].cov, cwd, 200, 1); pedidas++; } }
    /* en reposo: unas pocas cada vez que se pinta, recorriendo la lista desde la vista hacia abajo y despues desde el principio */
    static uint32_t gen; static int k;
    if (gen != g_it_gen) { gen = g_it_gen; k = 0; }
    int base = (f_ult + 3) * col;
    for (int q = 0; q < 16 && k < slots; k++) {
        int sl_ = (base + k) % (slots ? slots : 1), i = rejilla_item(sl_, sep, pad);
        if (i >= 0 && g_it[i].cov >= 0) { jtc_precarga(g_it[i].cov, cwd, 200, 0); q++; pedidas++; }
    }
    if (pedidas) jc_despierta();
}
static void pinta_caratula(int x, int y, int w, int h, const struct jt_item *t)
{
    const struct jt_ficha_consola *c = jt_consola(t->consola);
    uint32_t col = c ? c->color : 0x404040;
    zona(x, y, w, h, Z_IMAGEN, "caratula");                              /* SOMA_746_SIN_SOLAPES */
    if (pp_fuera(x, y, w, h)) return;                                    /* SOMA_802: dentro de su caja */
    if (t->cov >= 0) {                                                   /* SOMA_698: la de verdad, si ya esta */
        int iw = 0, ih = 0; const uint32_t *px = jtc_imagen(t->cov, w, h, &iw, &ih);
        if (px) {
            if (iw < w || ih < h) fb_gradient_v(x, y, w, h, oscurece(col, 120), oscurece(col, 40));
            fb_blit(x + (w - iw) / 2, y + (h - ih) / 2, px, iw, ih, iw);
            if (t->lib < 0) fb_fill_rect_alpha(x, y, w, h, 0x70000000u);
            return;
        }
        jc_despierta();
    }
    pinta_caja_guardada(x, y, w, h, t, col, c);                          /* SOMA_728_CAJAS: una caja de verdad, hecha aqui (SOMA_798: y guardada) */
    if (t->lib < 0) fb_fill_rect_alpha(x, y, w, h, 0x70000000u);         /* no la tienes: atenuada */
}

/* ---------------------------------------------------------------- la vista principal */
static void pinta_juegoteca(int x, int y, int w, int h)
{
#ifndef WEB_HOST_TEST
#endif
    /* SOMA_737_LISTA_ROMS: nada se busca solo (ni al abrir ni al meter un pendrive): la lista guardada, y lo que se abre, a ella */
    if (!g_lib_hecha) { lib_asegura(); g_it_hecho = 0; }
    static char rec0[220];                                               /* una partida nueva por su ruta: a la coleccion */
    if (g_rec_listo && g_nrec && !iguales(rec0, g_rec[0])) { cpy(rec0, g_rec[0], sizeof rec0); (void)lib_lista_pon(rec0); }
    { static int elegida; if (!elegida && g_lib_hecha) { elegida = 1; if (g_nlib && g_jv == JV_TODO) { g_jv = JV_MIOS; g_it_hecho = 0; } } }   /* SOMA_717: con ROM, se empieza por las tuyas */
    { static uint32_t vv; static uint64_t vt; if (vv != jtc_version() && g_ult_tick - vt > 500) { vv = jtc_version(); vt = g_ult_tick; g_it_hecho = 0; } }   /* SOMA_698 */
    if (!g_it_hecho) items_rehace();
    /* las vistas */
    int sw = 230;
    rect(x, y, sw, h, 0x000D1422u); rect(x + sw - 1, y, 1, h, K_LINE);
    int yy = y + 14;
    tx(x + 18, yy, 30, "Juegoteca", 20, K_TXT, WF_BOLD);
    if (lib_buscando()) {                                                /* SOMA_732_ARRANQUE: en un hilo, sin parar nada */
        char t[48]; cpy(t, "Buscando tus ROM\342\200\246 ", sizeof t); num(t, sizeof t, lib_encontradas());   /* SOMA_742: las que lleva */
        tx(x + 18, yy + 26, 16, t, 11, K_ACC2, 0);
    }
    yy += 40;
    static const char *const VN[5] = { "Todos los juegos", "Favoritos", "Jugados hace poco", "Mis juegos", "Juegos libres" };
    static const int VO[5] = { JV_MIOS, JV_TODO, JV_FAV, JV_RECIENTES, JV_LIBRES };   /* SOMA_717: los tuyos, arriba; SOMA_727: y los libres */
    for (int vi = 0; vi < 5; vi++) {
        int v = VO[vi];
        int sel = g_jv == v;
        if (sel) fb_fill_rrect_aa(x + 8, yy, sw - 16, 32, 8, 0xFF1A3558u);
        txc(x + 20, yy, sw - 40, 32, VN[-v - 1], 13, sel ? K_ACC2 : K_TXT, sel ? WF_BOLD : 0);
        if (v == JV_TODO || v == JV_MIOS) {
            int a, b; cuenta_consola(-1, &a, &b); char t[24]; t[0] = 0; num(t, sizeof t, a);
            if (v == JV_TODO) { cat(t, " / ", sizeof t); num(t, sizeof t, b); }
            int ct = tw(t, 11, 0); txc(x + sw - 14 - ct, yy, ct + 2, 32, t, 11, K_DIM, 0);
        }
        if (v == JV_LIBRES) { char t[16]; t[0] = 0; num(t, sizeof t, jt_n_libres()); int ct = tw(t, 11, 0);   /* SOMA_727 */
                              fb_fill_rrect_aa(x + sw - 22 - ct, yy + 8, ct + 12, 16, 8, 0xFF14532Du); txc(x + sw - 16 - ct, yy, ct + 2, 32, t, 11, 0x0086EFACu, WF_BOLD); }
        hit(x + 8, yy, sw - 16, 32, H_BOTON, A_JT_VISTA0 + v);
        yy += 34;
    }
    yy += 6;
    {   /* SOMA_703: las consolas por fabricante (y por anio dentro de cada uno); si no caben, la lista se desplaza con la rueda */
        static int ord[JT_N], ord_ok;                                    /* SOMA_748: el orden no cambia: se calcula una vez */
        if (!ord_ok) {
            for (int c = 0; c < JT_N; c++) ord[c] = c;
            for (int i = 1; i < JT_N; i++) {
                int v = ord[i], j = i - 1;
                while (j >= 0 && fab_antes(v, ord[j])) { ord[j + 1] = ord[j]; j--; }
                ord[j + 1] = v;
            }
            ord_ok = 1;
        }
        int top = yy, fondo = y + h - (g_alto_fijo >= 700 ? 146 : 54), alto = fondo - top, alto_total = 0;   /* SOMA_746: en ventana baja, los botones en una fila */
        { const char *fa = 0; for (int k = 0; k < JT_N; k++) { const char *fb = jt_consola(ord[k])->fabricante; if (!fa || !iguales(fa, fb)) alto_total += 22; alto_total += 30; fa = fb; } }
        g_lado_tope = alto_total > alto ? alto_total - alto : 0;
        {   /* SOMA_706: si cambia la consola elegida (con el teclado, o al abrir un juego), que se vea en la lista */
            static int jv_ant = -99;
            if (g_jv != jv_ant && g_jv >= 0) {
                int py = 0; const char *fa = 0;
                for (int k = 0; k < JT_N; k++) { const char *fb = jt_consola(ord[k])->fabricante; if (!fa || !iguales(fa, fb)) py += 22; fa = fb; if (ord[k] == g_jv) break; py += 30; }
                if (py - 22 < g_lado_scroll) g_lado_scroll = py - 22;
                if (py + 30 > g_lado_scroll + alto) g_lado_scroll = py + 30 - alto;
            }
            jv_ant = g_jv;
        }
        if (g_lado_scroll > g_lado_tope) g_lado_scroll = g_lado_tope;
        if (g_lado_scroll < 0) g_lado_scroll = 0;
        g_lado_x1 = x + sw; g_lado_y0 = top; g_lado_y1 = fondo;
        struct recorte rc_ = clip_mete(x, top, sw, alto);
        int cy = top - g_lado_scroll; const char *fa = 0;
        for (int k = 0; k < JT_N; k++) {
            int c = ord[k];
            const struct jt_ficha_consola *f = jt_consola(c);
            if (!fa || !iguales(fa, f->fabricante)) {
                char m[40]; uint32_t q = 0; for (const char *s = f->fabricante; *s && q + 1 < sizeof m; s++) m[q++] = (*s >= 'a' && *s <= 'z') ? (char)(*s - 32) : *s;
                m[q] = 0; tx(x + 20, cy + 4, 18, m, 10, K_DIM, WF_BOLD); cy += 22; fa = f->fabricante;
            }
            int sel = g_jv == c;
            if (sel) fb_fill_rrect_aa(x + 8, cy, sw - 16, 28, 8, 0xFF1A3558u);
            { const uint32_t *ci = ci_imagen(c, 0);                        /* SOMA_739: su imagen (o, mientras, su color) */
              zona(x + 12, cy + 2, CI_P, CI_P, Z_IMAGEN, "icono de consola");   /* SOMA_746 */
              if (ci) fb_blit_alpha(x + 12, cy + 2, ci, CI_P, CI_P, CI_P); else fb_fill_circle(x + 24, cy + 14, 5, f->color);
              if (bios_falta(c)) { fb_fill_circle(x + 34, cy + 6, 5, 0x00F59E0Bu); fb_fill_circle(x + 34, cy + 6, 2, 0x003A2A0Cu); } }   /* SOMA_747: falta su BIOS */
            int a, b; cuenta_consola(c, &a, &b); char t[24]; t[0] = 0; num(t, sizeof t, a); cat(t, " / ", sizeof t); num(t, sizeof t, b);
            int ct = tw(t, 11, 0);                                          /* SOMA_717: la cuenta a la derecha y el nombre, sin pisarla */
            if (tw(f->nombre, 12, sel ? WF_BOLD : 0) > sw - 42 - 14 - ct - 8) { t[0] = 0; num(t, sizeof t, a); ct = tw(t, 11, 0); }   /* SOMA_748: si no cabe el nombre, solo los tuyos */
            tx_corto(x + 42, cy, sw - 42 - 14 - ct - 8, 28, f->nombre, 12, sel ? K_ACC2 : K_TXT, sel ? WF_BOLD : 0);
            txc(x + sw - 14 - ct, cy, ct + 2, 28, t, 11, K_DIM, 0);
            if (cy >= top && cy + 28 <= fondo) { if (hit(x + 8, cy, sw - 16, 28, H_BOTON, A_JT_VISTA0 + c) && g_bios_falta[c]) g_tip[g_nh - 1] = "Falta la BIOS de esta consola: \303\241brela para ver cu\303\241l"; }
            cy += 30;
        }
        clip_saca(rc_);
        barra_v(BARRA_LADO, x + sw - 8, top, alto, g_lado_scroll, g_lado_tope, alto_total, alto - 30);   /* SOMA_724: la barra de la lista */
    }
    const char *CREA_TIP = g_jv == JT_NG ? "Crear un juego de Neo Geo: dibujos, niveles, m\303\272sica y todo lo dem\303\241s" : "Crear un juego de Mega Drive en Python, con la IA del Programador (de Neo Geo: elige Neo Geo antes)";   /* SOMA_1411_NEOGEO_ESTUDIO */
    int hechas, total, bien; jtc_descarga_estado(&hechas, &total, &bien);
    int bajando = total && hechas < total;
    if (g_alto_fijo >= 700) {
    txc(x + 18, y + h - 140, sw - 30, 18, "Flechas o mando \302\267 A abre \302\267 Start juega", 10, K_DIM, 0);   /* SOMA_702 (SOMA_723: mas arriba) */
    {   /* SOMA_698_CARATULAS: descargar las que faltan de la lista que se ve */
        if (bajando) {
            char m[60]; m[0] = 0; cat(m, "Car\303\241tulas ", sizeof m); num(m, sizeof m, hechas); cat(m, " / ", sizeof m); num(m, sizeof m, total);
            fb_fill_rrect_aa(x + 14, y + h - 72, sw - 28, 30, 8, 0xFF1A2333u);
            fb_fill_rrect_aa(x + 14, y + h - 72, (sw - 28) * hechas / total < 12 ? 12 : (sw - 28) * hechas / total, 30, 8, 0xFF1D4ED8u);
            txm(x + 14, y + h - 72, sw - 70, 30, m, 12, 0x00FFFFFFu, 0);
            ibtn(x + sw - 56, y + h - 72, 42, I_CERRAR, 0, "Parar la descarga de car\303\241tulas", 0, A_JT_DESC_PARA, 0);
        } else ibtn(x + 14, y + h - 72, sw - 28, I_FOTO, "Car\303\241tulas", "Descargar las car\303\241tulas que faltan (libretro-thumbnails)", 0, A_JT_DESCARGA, 0);
    }
    {   int bw2 = (sw - 34) / 2;                                         /* SOMA_853: crear y tu coleccion, a medias */
        ibtn(x + 14, y + h - 106, bw2, I_CREA, "Crear", CREA_TIP, 0, A_CREA, 0x0086EFACu);   /* SOMA_723 */
        ibtn(x + 20 + bw2, y + h - 106, bw2, I_COLECCION, "Colecci\303\263n", "Tu colecci\303\263n: ROM repetidas", 0, A_COL_ABRE, 0); }
    {   /* SOMA_720_CARPETA_ROMS: la carpeta roms (la de la consola que se ve) y buscar otra vez */
        int bw = (sw - 34) / 2;
        ibtn(x + 14, y + h - 38, bw, I_CARPETA, "ROM", g_jv >= 0 ? "Abrir la carpeta de ROM de esta consola en Archivos" : "Abrir la carpeta de ROM en Archivos", 0, A_ROMS, 0);
        ibtn(x + 20 + bw, y + h - 38, bw, I_REINICIA, "Buscar", "Buscar ROM nuevas en tus carpetas y pendrives (y guardar la lista)", 0, A_BUSCAR, 0);   /* SOMA_737 */
    }
    } else {   /* SOMA_746_SIN_SOLAPES: ventana baja: los cuatro, solo con su icono (y su nombre en el globo); la descarga, una raya */
        int bw = (sw - 28 - 4 * 6) / 5, bx = x + 14, by = y + h - 40;   /* SOMA_853: cinco */
        if (bajando) { fb_fill_rect_alpha(x + 14, by - 8, sw - 28, 3, 0xFF1A2333u); fb_fill_rect_alpha(x + 14, by - 8, (sw - 28) * hechas / total, 3, 0xFF3B82F6u); }
        ibtn(bx, by, bw, I_CREA, 0, CREA_TIP, 0, A_CREA, 0x0086EFACu); bx += bw + 6;
        if (bajando) ibtn(bx, by, bw, I_CERRAR, 0, "Parar la descarga de car\303\241tulas", 0, A_JT_DESC_PARA, 0);
        else ibtn(bx, by, bw, I_FOTO, 0, "Descargar las car\303\241tulas que faltan (libretro-thumbnails)", 0, A_JT_DESCARGA, 0);
        bx += bw + 6;
        ibtn(bx, by, bw, I_CARPETA, 0, g_jv >= 0 ? "Abrir la carpeta de ROM de esta consola en Archivos" : "Abrir la carpeta de ROM en Archivos", 0, A_ROMS, 0); bx += bw + 6;
        ibtn(bx, by, bw, I_REINICIA, 0, "Buscar ROM nuevas en tus carpetas y pendrives (y guardar la lista)", 0, A_BUSCAR, 0); bx += bw + 6;
        ibtn(bx, by, bw, I_COLECCION, 0, "Tu colecci\303\263n: ROM repetidas", 0, A_COL_ABRE, 0);   /* SOMA_853 */
    }
    /* arriba: buscador y filtros */
    int cx = x + sw + 18, cw = w - sw - 36;
    yy = y + 12;
    {   /* SOMA_746_SIN_SOLAPES: el buscador y los filtros, sin llegar al boton de abrir: si no caben, el buscador se estrecha y
         * luego los filtros se quedan en su icono (con su nombre en el globo) */
        char gt[40]; cpy(gt, g_jt_genero >= 0 && g_jt_genero < g_ngen ? g_generos[g_jt_genero] : "todos", sizeof gt);
        static const char *const ON[JO_N] = { "t\303\255tulo", "a\303\261o", "tu nota", "\303\272ltima partida", "tiempo jugado" };
        const char *ot = ON[g_jt_orden % JO_N];
        int sitio = cw - 34 - 12, fil = ib_ancho("Tengo") + ib_ancho("En f\303\255sico") + ib_ancho(gt) + ib_ancho(ot) + 4 * 6, bw = cw > 600 ? 300 : cw / 2, solo_icono = 0;   /* SOMA_835: y En fisico */
        if (bw + 10 + fil > sitio) bw = sitio - 10 - fil;
        if (bw < 180) { solo_icono = 1; bw = sitio - 10 - 4 * (34 + 6); if (bw > 300) bw = 300; }
        tfr(&g_tfbus, cx, yy, bw, 32, g_foco == 2, bw >= 290 ? "Buscar t\303\255tulo, estudio o g\303\251nero" : "Buscar\342\200\246", K_TXT);
        hit(cx, yy, bw, 32, H_CAMPO, 2);
        int bx = cx + bw + 10;
        bx += ibtn(bx, yy + 1, 0, I_FILTRO, solo_icono ? 0 : "Tengo", "Solo los juegos que tienes", g_jt_tengo, A_JT_TENGO, 0) + 6;
        bx += ibtn(bx, yy + 1, 0, I_CAJA_FIS, solo_icono ? 0 : "En f\303\255sico", "Solo los que tienes en f\303\255sico (cartucho, CD, caja)", g_jt_fisico, A_JT_FISICO, 0) + 6;   /* SOMA_835 */
        bx += ibtn(bx, yy + 1, 0, I_ETIQUETA, solo_icono ? 0 : gt, "G\303\251nero (pulsa para cambiarlo)", g_jt_genero >= 0, A_JT_GENERO, 0) + 6;
        bx += ibtn(bx, yy + 1, 0, I_ORDEN, solo_icono ? 0 : ot, "Orden (pulsa para cambiarlo)", 0, A_JT_ORDEN, 0) + 6;
    }
    ibtn(cx + cw - 34, yy + 1, 34, g_jt_abrir ? I_CERRAR : I_ABRIR, 0, g_jt_abrir ? "Cerrar" : "Abrir una ROM por su ruta", g_jt_abrir, A_JT_ABRIR, 0);
    yy += 44;
    if (g_jt_abrir) {                                                    /* una ROM por su ruta (lo de antes) */
        tfr(&g_tf, cx, yy, cw - 120, 30, g_foco == 1, "/modelos/roms/juego.sfc", K_TXT);
        hit(cx, yy, cw - 120, 30, H_CAMPO, 1);
        ibtn(cx + cw - 110, yy, 110, I_PLAY, "Jugar", 0, 1, A_ABRIR, 0);
        yy += 42;
    }
    /* con una consola elegida: su ficha resumida */
    if (g_jv >= 0) {
        const struct jt_ficha_consola *f = jt_consola(g_jv);
        fb_fill_rrect_aa(cx, yy, cw, 92, 12, 0xFF000000u | oscurece(f->color, 120));
        char t[80]; t[0] = 0; cat(t, f->nombre, sizeof t);
        /* SOMA_746_SIN_SOLAPES: la imagen de la consola entre el texto y el boton; el texto acaba antes de ella */
        const uint32_t *ci = ci_imagen(g_jv, 1); int con_img = ci && cw > 620, fin = cx + cw - 170 - 12 - (con_img ? 84 + 14 : 0);
        tx_corto(cx + 18, yy + 8, fin - cx - 18, 30, t, 18, 0x00FFFFFFu, WF_BOLD);
        int nx = cx + 18 + tw(f->nombre, 18, WF_BOLD) + 16;
        t[0] = 0; cat(t, f->fabricante, sizeof t); cat(t, "  \302\267  ", sizeof t); num(t, sizeof t, f->anio); cat(t, "  \302\267  ", sizeof t); cat(t, f->ventas, sizeof t);
        if (nx < fin - 40) tx_corto(nx, yy + 8, fin - nx, 30, t, 12, 0x00E5E7EBu, 0);
        { struct recorte rc_ = clip_mete(cx + 18, yy + 38, fin - cx - 18, 50); parrafo(cx + 18, yy + 40, fin - cx - 18, f->resumen, 12, 0x00E5E7EBu, 2);  clip_saca(rc_); }
        ibtn(cx + cw - 170, yy + 30, 156, I_CHIP, "Ficha", "Ficha de la consola", 0, A_JT_CONSOLA, 0);
        if (con_img) { static uint32_t m[84 * 84]; static int mc = -1; if (mc != g_jv) { ci_reduce(ci, CI_G, CI_G, m, 84, 84); mc = g_jv; }
                       zona(cx + cw - 170 - 12 - 84, yy + 4, 84, 84, Z_IMAGEN, "consola"); fb_blit_alpha(cx + cw - 170 - 12 - 84, yy + 4, m, 84, 84, 84); }
        { int ab = aviso_bios(cx, yy + 104, cw, g_jv); if (ab) yy += ab + 12; }   /* SOMA_747_GUIA */
        yy += 104;
    }
    if (g_jt_fisico) {                                                   /* SOMA_835_FISICO: cuantos y lo gastado */
        char l[160]; l[0] = 0; cat(l, "EN F\303\215SICO  \302\267  ", sizeof l); num(l, sizeof l, g_fis_n); cat(l, g_fis_n == 1 ? " juego" : " juegos", sizeof l);
        if (g_fis_conprecio) { char p[32]; jt_precio_txt((int32_t)(g_fis_suma > 2000000000 ? 2000000000 : g_fis_suma), p, sizeof p); cat(l, "  \302\267  ", sizeof l); cat(l, p, sizeof l); cat(l, " en total", sizeof l);
                               if (g_fis_conprecio < g_fis_n) { cat(l, " (de ", sizeof l); num(l, sizeof l, g_fis_conprecio); cat(l, " con precio)", sizeof l); } }
        fb_fill_rrect_aa(cx, yy, cw, 34, 10, 0xFF0F3B3Au);
        tx_corto(cx + 14, yy + 3, cw - 28, 28, l, 13, 0x00CCFBF1u, WF_BOLD);
        yy += 44;
    }
    /* SOMA_702_JUEGOTECA_PULIDA: sin ninguna ROM, como empezar */
    int bienv = !g_nlib && (g_jv == JV_TODO || g_jv == JV_MIOS) && !g_bus[0];
    if (bienv) {   /* SOMA_727_MANDO_SOFA: la bienvenida. SOMA_747_GUIA: tres pasos numerados, cada uno con su boton (el primero, jugar ya) */
        static const char *const PT[3] = { "Prueba un juego libre", "Pon tus ROM en su carpeta", "B\303\272scalas" };
        static const char *const PB[3] = { "Juegos libres", "Carpeta de ROM", "Buscar ROM nuevas" };
        static const int PI_[3] = { I_PLAY, I_CARPETA, I_REINICIA }, PA[3] = { A_JT_VISTA0 + JV_LIBRES, A_ROMS, A_BUSCAR };
        static const char *const PTIP[3] = { "Juegos libres y legales: se descargan y se juegan con un clic", "Abrir la carpeta de ROM: cada consola tiene la suya",
                                             "Buscar tus ROM en tus carpetas y pendrives (solo cuando lo pidas)" };
        char p3[120]; p3[0] = 0;
        if (lib_buscando()) { cat(p3, "Buscando\342\200\246 llevas ", sizeof p3); num(p3, sizeof p3, lib_encontradas()); cat(p3, ". Consolas sigue funcionando mientras.", sizeof p3); }
        else cat(p3, "SOMA las encuentra y les pone car\303\241tula. Solo busca cuando se lo pides.", sizeof p3);
        const char *PX[3] = { "Juegos hechos por aficionados, gratis y legales. Se descargan con un clic.",
                              "Cada consola tiene la suya dentro de /modelos/roms. Tambi\303\251n valen los pendrives.", p3 };
        /* ancha: tres tarjetas en fila (titulo, texto y boton debajo); estrecha: una por fila, con el boton a la derecha */
        int col3 = cw >= 760, pw = col3 ? (cw - 44 - 2 * 14) / 3 : cw - 44, th = 0, bmax = 0;
        for (int k = 0; k < 3; k++) { int b2 = ib_ancho(PB[k]); if (b2 > bmax) bmax = b2; }
        int tw_ = col3 ? pw - 64 : pw - 64 - bmax - 14;
        for (int k = 0; k < 3; k++) { int a2 = alto_parrafo(tw_, PX[k], 12, 3); if (a2 > th) th = a2; }
        int ph = col3 ? 34 + th + 12 + 30 + 14 : 38 + th + 10;
        int pie_ = 48, bh = 66 + (col3 ? ph : 3 * ph + 2 * 10) + 12 + pie_;
        if (bh > y + h - yy - 12) { th = 0; ph = col3 ? 34 + 12 + 30 + 14 : 48; bh = 66 + (col3 ? ph : 3 * ph + 2 * 10) + 12 + pie_; }   /* baja: sin los textos */
        if (bh > y + h - yy - 12) { pie_ = 0; bh -= 48; }
        fb_gradient_v(cx, yy, cw, bh, 0xFF1E3A8Au, 0xFF132033u);
        fb_stroke_rrect_aa(cx, yy, cw, bh, 12, 0x30FFFFFFu);
        tx(cx + 22, yy + 12, 30, "Bienvenido a Consolas", 22, K_TXT, WF_BOLD);
        tx(cx + 22, yy + 40, 20, g_lista_hay ? "A\303\272n no tienes juegos. Para empezar:" : "Tu lista de juegos est\303\241 vac\303\255a. Para empezar:", 12, 0x00DCE6F5u, 0);
        for (int k = 0; k < 3; k++) {
            int px_ = col3 ? cx + 22 + k * (pw + 14) : cx + 22, py = yy + 66 + (col3 ? 0 : k * (ph + 10));
            fb_fill_rrect_aa(px_, py, pw, ph, 10, 0x40000000u);
            fb_fill_circle(px_ + 26, py + 26, 14, k == 0 ? 0x0016A34Au : 0x002563EBu);
            char d[2] = { (char)('1' + k), 0 }; txm(px_ + 12, py + 12, 28, 28, d, 14, 0x00FFFFFFu, WF_BOLD);
            tx_corto(px_ + 52, py + (th || col3 ? 10 : 10), tw_, 28, PT[k], 15, K_TXT, WF_BOLD);
            if (th) parrafo(px_ + 52, py + 38, tw_, PX[k], 12, 0x00C7D2E0u, 3);
            if (col3) ibtn(px_ + 52, py + ph - 44, 0, PI_[k], PB[k], PTIP[k], k == 2, PA[k], k == 0 ? 0x0086EFACu : 0);
            else ibtn(px_ + pw - bmax - 12, py + (ph - 30) / 2, bmax, PI_[k], PB[k], PTIP[k], k == 2, PA[k], k == 0 ? 0x0086EFACu : 0);
        }
        int fy = yy + bh - 46, fx = cx + 22;
        if (pie_) {
        tx(fx, fy, 34, "\302\277Prefieres hacer el tuyo?", 12, 0x00DCE6F5u, 0); fx += tw("\302\277Prefieres hacer el tuyo?", 12, 0) + 12;
        fx += ibtn(fx, fy + 2, 0, I_CREA, "Crear un juego", "Crear un juego de Mega Drive con la IA del Programador", 0, A_CREA, 0) + 16;
        if (fx + 220 < cx + cw) txc(fx, fy, cx + cw - fx - 16, 34, "O dile a SOMA: \302\253quiero jugar al Tetris\302\273", 12, 0x0093C5FDu, 0);
        }
        yy += bh + 12;
    }
    if (g_bus[0] && g_bus_difuso && g_nit) {                           /* SOMA_727: con faltas */
        char t[160]; t[0] = 0; cat(t, "No hay nada que se llame \302\253", sizeof t); cat(t, g_bus, sizeof t); cat(t, "\302\273: esto es lo m\303\241s parecido.", sizeof t);
        fb_fill_rrect_aa(cx, yy, cw, 36, 10, 0xFF2A2410u); txc(cx + 16, yy, cw - 32, 36, t, 12, 0x00FDE68Au, 0);
        yy += 46;
    }
    if (g_jv == JV_LIBRES && !g_bus[0]) {                              /* SOMA_727: que son */
        fb_fill_rrect_aa(cx, yy, cw, 44, 10, 0xFF0F2A1Cu);
        txc(cx + 16, yy, cw - 32, 44, "Juegos hechos por aficionados con licencia libre (Homebrew Hub). Elige uno y pulsa \302\253Descargar gratis\302\273: queda en tus juegos.", 12, 0x00BBF7D0u, 0);
        yy += 56;
    }
    {   /* SOMA_720_CARPETA_ROMS: ROM que bajaste y siguen en Descargas: llevarlas a la carpeta de su consola */
        int sueltas = 0;
        for (int i = 0; i < g_nlib; i++) {
            const char *r = g_lib[i].ruta;
            if (g_lib[i].jt < 0 || disco_es_ext(r)) continue;
            if (empieza_por(r, "/usuario/Descargas/")) sueltas++;
        }
        if (sueltas && !g_bus[0]) {
            fb_fill_rrect_aa(cx, yy, cw, 44, 10, 0xFF132033u);
            char m[120]; m[0] = 0; num(m, sizeof m, sueltas);
            cat(m, sueltas == 1 ? " ROM en Descargas: ll\303\251vala a la carpeta de su consola." : " ROM en Descargas: ll\303\251valas a la carpeta de su consola.", sizeof m);
            txc(cx + 16, yy, cw - 200, 44, m, 12, K_TXT, 0);
            ibtn(cx + cw - 170, yy + 7, 156, I_ORDENA, "Ordenar", "Llevar cada ROM a la carpeta de su consola", 1, A_ROMS_ORDENA, 0);
            yy += 56;
        }
    }
    /* SOMA_702: seguir jugando a lo ultimo */
    if ((g_jv == JV_TODO || g_jv == JV_MIOS) && !g_bus[0] && !g_jt_tengo && g_jt_genero < 0) {
        int u = -1;
        for (int i = 0; i < g_nit; i++) if (g_it[i].lib >= 0 && g_it[i].ultima && (u < 0 || g_it[i].ultima > g_it[u].ultima)) u = i;
        if (u >= 0 && y + h - yy > 420) {
            const struct jt_item *t = &g_it[u];
            const struct jt_ficha_consola *f = jt_consola(t->consola);
            fb_gradient_v(cx, yy, cw, 118, oscurece(f->color, 150), oscurece(f->color, 60));
            fb_stroke_rrect_aa(cx, yy, cw, 118, 10, 0x30FFFFFFu);
            pinta_caratula(cx + 12, yy + 10, 76, 98, t);
            char tmp[96], l[140];
            tx(cx + 104, yy + 12, 18, "SEGUIR JUGANDO", 10, 0x00E5E7EBu, WF_BOLD);
            tx_corto(cx + 104, yy + 30, cw - 280, 34, it_titulo(t, tmp, sizeof tmp), 20, 0x00FFFFFFu, WF_BOLD);
            l[0] = 0; cat(l, f->nombre, sizeof l);
            { char z[24]; cat(l, "  \302\267  ", sizeof l); fecha_txt(t->ultima, z, sizeof z); cat(l, z, sizeof l); }
            if (t->minutos) { char z[24]; cat(l, "  \302\267  ", sizeof l); tiempo_txt(t->minutos, z, sizeof z); cat(l, z, sizeof l); }
            txc(cx + 104, yy + 70, cw - 280, 22, l, 12, 0x00E5E7EBu, 0);
            fb_fill_rrect_aa(cx + cw - 156, yy + 40, 136, 38, 10, 0xFF16A34Au);
            int s9 = est9_de(t->lib);                                     /* SOMA_727: hay donde lo dejaste: Continuar */
            const char *bt = s9 ? "Continuar" : "Jugar";
            { int iw = 18 + 8 + tw(bt, 14, WF_BOLD), ix = cx + cw - 156 + (136 - iw) / 2; icono(I_PLAY, ix, yy + 50, 18, 0x00FFFFFFu); tx(ix + 26, yy + 40, 38, bt, 14, 0x00FFFFFFu, WF_BOLD); }   /* SOMA_722 */
            if (s9) txc(cx + cw - 156, yy + 82, 136, 18, "donde lo dejaste", 10, 0x00BBF7D0u, 0);
            hit(cx + 12, yy + 10, cw - 190, 98, H_BOTON, A_JT_ITEM0 + u);
            g_seguir_it = u;
            hit(cx + cw - 156, yy + 40, 136, 38, H_BOTON, A_JT_SEGUIR);
            yy += 132;
        }
    }
    /* las caratulas: desplazamiento suave (g_scroll es a donde se va, g_scroll_v por donde se pinta, en pixeles) */
    int cwd = 156, chd = 248, gap = 16, col = (cw + gap) / (cwd + gap); if (col < 1) col = 1;
    gap = col > 1 ? (cw - col * cwd) / (col - 1) : 0; if (gap > 40) gap = 40;   /* el hueco que sobra, repartido */
    /* SOMA_747_GUIA: tus juegos y, desde una fila nueva y con su titulo, los del catalogo que no tienes */
    int sep = g_sep >= 0 && g_sep < g_nit ? g_sep : -1, pad = sep >= 0 ? (sep + col - 1) / col * col : 0, seph = sep >= 0 ? 46 : 0;
    int slots = sep >= 0 ? pad + (g_nit - sep) : g_nit, fsep = sep >= 0 ? pad / col : -1;
    int fila = chd + 16, filas = (slots + col - 1) / col, alto = y + h - yy;
    int tope = filas * fila + seph - alto + 8; if (tope < 0) tope = 0;
    g_sep_pad = pad; g_sep_h = seph;
    g_cols = col; g_fila_h = fila; g_rejilla_h = alto; g_scroll_tope = tope;
    if (g_scroll > tope) g_scroll = tope;
    if (g_scroll < 0) g_scroll = 0;
    if (g_scroll_v > tope) g_scroll_v = tope;
    if (!g_nit && bienv) return;                                       /* SOMA_747: la bienvenida ya dice que hacer */
    if (!g_nit) {
        txc(cx, yy + 20, cw, 24, g_bus[0] || g_jt_tengo || g_jt_genero >= 0 || g_jv < -1 ? "Nada con esos filtros." : "No hay juegos.", 14, K_DIM, 0);
        return;
    }
    if (g_cur >= g_nit) g_cur = g_nit - 1;
    int arriba = yy;
    { struct recorte rc_ = clip_mete(cx - 6, arriba, cw + 12, alto);
    { int32_t a, b, c, d; fb_get_clip_logico(&a, &b, &c, &d); g_rej_x = a; g_rej_y = b; g_rej_w = c - a; g_rej_h = d - b; }   /* SOMA_802 */
    int f0 = (g_scroll_v - seph) / fila; if (f0 < 0) f0 = 0;
    if (sep >= 0) {                                                      /* SOMA_747_GUIA: el titulo de los que no tienes */
        int hy = arriba + fsep * fila - g_scroll_v;
        if (hy + seph > arriba && hy < y + h) {
            fb_fill_rect_alpha(cx, hy + 22, cw, 1, 0x40FFFFFFu);
            int tt = tw("DEL CAT\303\201LOGO", 11, WF_BOLD) + 24;
            fb_fill_rect_alpha(cx, hy + 8, tt + 8, 28, 0xFF000000u | K_WIN);
            tx(cx, hy + 8, 28, "DEL CAT\303\201LOGO", 11, K_ACC2, WF_BOLD);
            int qx = cx + tt; char q[120]; q[0] = 0; num(q, sizeof q, g_nit - sep);
            cat(q, " que a\303\272n no tienes: abre uno para buscar su ROM, o desc\303\241rgalo si es libre", sizeof q);
            int qw = tw(q, 11, 0) + 16; if (qw > cw - tt) qw = cw - tt;
            if (qw > 60) { fb_fill_rect_alpha(qx, hy + 8, qw, 28, 0xFF000000u | K_WIN); tx_corto(qx, hy + 8, qw - 8, 28, q, 11, K_DIM, 0); }
        }
    }
    int f_ult = f0;                                                       /* SOMA_760: la ultima fila que se ve */
    for (int f = f0; f < filas; f++) {
        int fy = arriba + f * fila + (fsep >= 0 && f >= fsep ? seph : 0) - g_scroll_v;
        if (fy >= y + h) break;
        f_ult = f;
        for (int c = 0; c < col; c++) {
            int sl_ = f * col + c; if (sl_ >= slots) break;
            int i = sep < 0 ? sl_ : sl_ < pad ? (sl_ < sep ? sl_ : -1) : sep + (sl_ - pad);
            if (i < 0) continue;
            const struct jt_item *t = &g_it[i];
            int bx2 = cx + c * (cwd + gap), by = fy;
            int sobre = g_raton_x >= bx2 && g_raton_x < bx2 + cwd && g_raton_y >= fy && g_raton_y < fy + chd && g_raton_y >= arriba && g_raton_y < y + h;
            /* SOMA_802: la tarjeta levantada, con su sombra (hasta 26 puntos) y su borde. Donde mira, sin recortar: se recorta a la
             * rejilla al comparar (en otra posicion de la rejilla, lo que entra por abajo tambien cuenta) */
            zs_pon(bx2, fy, cwd, chd, bx2 - ZS_MARGEN, fy - 3 - ZS_MARGEN, cwd + 2 * ZS_MARGEN, chd + 3 + 2 * ZS_MARGEN, 1);
            int cursor = g_cur_vis && i == g_cur;
            if (sobre || cursor) by -= 3;                                 /* la tarjeta se levanta */
            fb_draw_shadow(bx2, by, cwd, 200, 8, sobre || cursor ? 18 : 10, sobre || cursor ? 8 : 4, sobre || cursor ? 0x90000000u : 0x60000000u);
            pinta_caratula(bx2, by, cwd, 200, t);
            if (cursor) fb_stroke_rrect_aa(bx2 - 3, by - 3, cwd + 6, 206, 6, 0xFF38BDF8u);
            else if (sobre) fb_stroke_rrect_aa(bx2 - 2, by - 2, cwd + 4, 204, 5, 0x90FFFFFFu);
            const struct jt_mio *m = jt_mio(t->clave, 0);
            if (m && m->fav) { fb_fill_circle(bx2 + cwd - 16, by + 16, 11, 0x00F59E0Bu); txm(bx2 + cwd - 27, by + 5, 22, 22, "\342\230\205", 13, 0x00FFFFFFu, 0); }
            if (m && m->fisico) { int ew = tw("F\303\215SICO", 10, WF_BOLD) + 14; fb_fill_rrect_aa(bx2 + 6, by + 6, ew, 20, 6, 0xE00D9488u); txm(bx2 + 6, by + 6, ew, 20, "F\303\215SICO", 10, 0x00FFFFFFu, WF_BOLD); }   /* SOMA_835 */
            char tmp[96]; tx_corto(bx2, fy + 204, cwd, 22, it_titulo(t, tmp, sizeof tmp), 12, K_TXT, WF_BOLD);
            char l2[48]; l2[0] = 0;
            if (m && m->nota != JT_SIN_NOTA) { cat(l2, "\342\230\205 ", sizeof l2); num(l2, sizeof l2, m->nota); cat(l2, "/10  ", sizeof l2); }
            if (m && m->estado) cat(l2, jt_estado_nombre(m->estado), sizeof l2);
            else if (it_anio(t)) { char a[8]; a[0] = 0; num(a, sizeof a, it_anio(t)); cat(l2, a, sizeof l2); }
            txc(bx2, fy + 224, cwd, 20, l2, 11, m && m->nota != JT_SIN_NOTA ? 0x00FBBF24u : K_DIM, 0);
            int hy = fy < arriba ? arriba : fy, hh = (fy + chd < y + h ? fy + chd : y + h) - hy;
            if (hh > 0) hit(bx2, hy, cwd, hh, H_BOTON, A_JT_ITEM0 + i);
            if (t->lib >= 0) {                                            /* jugar sin pasar por la ficha */
                fb_fill_rrect_aa(bx2 + 8, by + 172, 66, 22, 7, sobre ? 0xFF16A34Au : 0xFF15803Du);
                icono(I_PLAY, bx2 + 14, by + 177, 12, 0x00FFFFFFu); tx(bx2 + 30, by + 172, 22, "Jugar", 11, 0x00FFFFFFu, WF_BOLD);   /* SOMA_722 */
                if (by + 172 >= arriba && by + 194 <= y + h) hit(bx2 + 8, by + 172, 66, 22, H_BOTON, A_JT_PLAY0 + i);
            } else if (t->cat >= 0 && jt_juego(t->cat)->libre >= 0) {     /* SOMA_727: uno libre: descargar y jugar, con un clic */
                fb_fill_rrect_aa(bx2 + 8, by + 172, 84, 22, 7, sobre ? 0xFF0E7490u : 0xFF155E75u);
                icono(I_BAJA, bx2 + 14, by + 177, 12, 0x00FFFFFFu); tx(bx2 + 30, by + 172, 22, "Gratis", 11, 0x00FFFFFFu, WF_BOLD);
                if (by + 172 >= arriba && by + 194 <= y + h) hit(bx2 + 8, by + 172, 84, 22, H_BOTON, A_JT_PLAY0 + i);
            }
        }
    }
    rejilla_precarga(f0, f_ult, filas, col, slots, sep, pad, cwd);        /* SOMA_760_CARATULAS_YA */
     clip_saca(rc_); }
    barra_v(BARRA_REJILLA, cx + cw + 8, arriba, alto, g_scroll_v, tope, filas * fila + seph, alto - fila / 2);   /* SOMA_724: la barra, que se arrastra */
}

/* ---------------------------------------------------------------- la ficha de un juego */
/* SOMA_835_FISICO: la fecha y el precio escritos, a la coleccion (si no se entienden, se dice y se dejan como estaban) */
static void fis_carga(struct jt_mio *m)
{
    g_fis_de = m;
    jt_fecha_txt(m ? m->compra : 0, g_fecha_txt, sizeof g_fecha_txt); tf_set(&g_tffecha, g_fecha_txt);
    char p[24]; jt_precio_txt(m ? m->precio : -1, p, sizeof p); { int k = (int)sl(p); if (k > 4) p[k - 4] = 0; }   /* sin el simbolo: se escribe el numero */
    tf_set(&g_tfprecio, p);
}
static void fis_guarda(void)
{
    struct jt_mio *m = g_fis_de; if (!m || !m->fisico) return;
    uint32_t f; int32_t p; int cambia = 0;
    if (jt_fecha_lee(g_fecha_txt, &f)) { if (f != m->compra) { m->compra = f; cambia = 1; } }
    else avisa_t("Esa fecha no la entiendo: escr\303\255bela como 15/03/1993.", 1);
    if (jt_precio_lee(g_precio_txt, &p)) { if (p != m->precio) { m->precio = p; cambia = 1; } }
    else avisa_t("Ese precio no lo entiendo: escr\303\255belo como 49,95.", 1);
    if (cambia) { jt_col_marca(); jt_guarda(); g_it_hecho = 0; }
    fis_carga(m);
}
static void notas_guarda(void)
{
    if (!g_notas_de) return;
    if (!iguales(g_notas_de->notas, g_notas)) { cpy(g_notas_de->notas, g_notas, sizeof g_notas_de->notas); jt_col_marca(); jt_guarda(); }
}
/* ================================================================ SOMA_721_DESCARGAS: bajar una ROM desde la ficha
 * Dos maneras, las dos a /usuario/roms/<consola>/ (la carpeta del 720):
 *  - los juegos LIBRES del catalogo (jt_libre: homebrew con licencia que permite redistribuirlos, de Homebrew Hub): un clic. Se
 *    baja de su direccion fijada a un commit y solo se guarda si su tamano y su SHA-256 son los comprobados;
 *  - desde una direccion que pegas tu (tu copia de seguridad, un homebrew de itch.io...). SOMA no busca ni sugiere direcciones: solo
 *    baja la que le das y la guarda si es una ROM de una de sus consolas (por su cabecera, como al jugar).
 * La red va por netsvc (ring 3), en un hilo aparte (la ventana sigue); el archivo nunca pisa otro (" (2)"...). */
#define WN_URL_MAX_RD 1024
struct rd_pet { int consola, cat, libre; char url[WN_URL_MAX_RD], titulo[96]; };
static struct rd_pet g_rd;
static volatile int g_rd_fase;                                           /* 0 nada, 1 pedida, 2 bajando, 3 acabada */
static volatile int g_rd_bien; static char g_rd_msg[240], g_rd_ruta[220]; static uint32_t g_rd_tam;
static int g_rd_jugar;                                                  /* SOMA_726_JUGADOR: al llegar, a jugar */
static struct tfield g_tfurl; static char g_url_txt[WN_URL_MAX_RD]; static int g_bajar_url;
static const char *const RD_EXT[JT_N] = { ".md", ".sms", ".gg", ".nes", ".sfc", ".a26", ".neo", ".sg", ".col", ".rom", ".pce", ".gb", ".gbc",
                                           ".a78", ".ws", ".wsc", ".gba", ".32x", ".lnx", ".ngp", ".ngc", ".iso", ".iso", ".dsk", ".d64" };
#define RD_MAX (64u << 20)                                               /* lo mas grande que se baja (los cartuchos caben de sobra) */
static int hexval(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
/* el nombre del archivo, del final de la direccion: sin ?consulta ni #, con los %XX deshechos y solo caracteres seguros */
static void rd_nombre_url(const char *url, char *o, uint32_t cap)
{
    const char *ini = url, *fin = url;
    for (const char *p = url; *p && *p != '?' && *p != '#'; p++) { if (*p == '/') ini = p + 1; fin = p + 1; }
    if (fin < ini) fin = ini;
    uint32_t k = 0;
    for (const char *p = ini; p < fin && k + 1 < cap; p++) {
        char c = *p;
        if (c == '%' && p + 2 < fin && hexval(p[1]) >= 0 && hexval(p[2]) >= 0) { c = (char)(hexval(p[1]) * 16 + hexval(p[2])); p += 2; }
        if (c == '+') c = ' ';
        int ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '.' || c == '-' || c == '_' || c == '(' || c == ')' || c == '[' || c == ']' || c == '!' || c == ',' || c == '\'' || (uint8_t)c >= 0x80;
        if (!ok) c = '_';
        if (c == '.' && k == 0) c = '_';                                 /* nada de archivos ocultos ni ".." */
        o[k++] = c;
    }
    o[k] = 0;
}
static int rd_existe(const char *r) { return tam_archivo(r) >= 0; }
/* el trabajo (en el hilo): bajar, comprobar y guardar. Deja el resultado en g_rd_* */
static void rd_hace(void)
{
    struct rd_pet e = g_rd;
    g_rd_bien = 0; g_rd_ruta[0] = 0; g_rd_tam = 0;
    const struct jt_libre *lb = e.libre >= 0 ? jt_libre(e.libre) : 0;
    struct wn_req rq; __builtin_memset(&rq, 0, sizeof rq);
    struct wn_resp *rs = (struct wn_resp *)kmalloc(sizeof *rs);
    if (!rs) { cpy(g_rd_msg, "No hay memoria para la descarga.", sizeof g_rd_msg); return; }
    __builtin_memset(rs, 0, sizeof *rs);
    rq.url = e.url; rq.accept = "*/*"; rq.timeout_ms = 120000; rq.want_binary = 1; rq.direct = 1;
    rq.max_body = lb ? lb->tam + 1024 : RD_MAX;
    int r = wn_fetch_isolated(&rq, rs);
    const uint8_t *d = (const uint8_t *)rs->body; uint32_t n = rs->len;
    if (r != 0 || !d) cpy(g_rd_msg, "No se pudo descargar (\302\277hay conexi\303\263n? \302\277la direcci\303\263n es correcta?).", sizeof g_rd_msg);
    else if (rs->status != 200) { cpy(g_rd_msg, "El servidor contest\303\263 ", sizeof g_rd_msg); num(g_rd_msg, sizeof g_rd_msg, rs->status); cat(g_rd_msg, ": no est\303\241 ah\303\255.", sizeof g_rd_msg); }
    else if (lb && n != lb->tam) cpy(g_rd_msg, "Lo descargado no tiene el tama\303\261o esperado: no se guarda.", sizeof g_rd_msg);
    else {
        int ok = 1;
        if (lb) {                                                        /* su SHA-256, el comprobado al hacer el catalogo */
            uint8_t h[32]; sha256(d, n, h);
            static const char X[] = "0123456789abcdef";
            for (int i = 0; i < 32 && ok; i++) ok = lb->sha256[i * 2] == X[h[i] >> 4] && lb->sha256[i * 2 + 1] == X[h[i] & 15];
            if (!ok) cpy(g_rd_msg, "Lo descargado no es el juego comprobado (su SHA-256 no cuadra): no se guarda.", sizeof g_rd_msg);
        }
        char nom[160];
        if (lb) cpy(nom, lb->archivo, sizeof nom); else rd_nombre_url(e.url, nom, sizeof nom);
        if (!nom[0]) cpy(nom, e.titulo[0] ? e.titulo : "juego", sizeof nom);
        int es_zip = n >= 4 && d[0] == 'P' && d[1] == 'K' && d[2] == 3 && d[3] == 4;   /* SOMA_738_ZIP: un .zip con una ROM dentro */
        if (es_zip && !acaba(nom, ".zip")) { char *pt = 0; for (char *q = nom; *q; q++) if (*q == '.') pt = q; if (pt && emu_es_rom(nom)) *pt = 0; cat(nom, ".zip", sizeof nom); }
        if (!es_zip && !emu_es_rom(nom) && e.consola >= 0) cat(nom, RD_EXT[e.consola], sizeof nom);
        const struct emu_sis *sis = ok ? emu_detecta(nom, d, n < 0x200 ? n : 0x200, n) : 0;
        uint32_t tz = n;
        if (ok && !sis && es_zip) { char dn[200]; if (emu_zip_rom(d, n, n, dn, sizeof dn, &tz, &sis, 0)) sis = 0; }
        int c = sis ? jt_consola_por_nombre(sis->nombre) : -1;
        if (ok && (!sis || c < 0 || tz > sis->rom_max || (!sis->trozos && n > MD_ROM_MAX) || disco_es_ext(nom))) {
            ok = 0; cpy(g_rd_msg, es_zip ? "Ese .zip no lleva dentro ninguna ROM de una consola de SOMA: no se guarda." : "Lo descargado no es una ROM de ninguna consola de SOMA (\302\277es una p\303\241gina web?): no se guarda.", sizeof g_rd_msg);
        }
        if (ok) {
            char dir[120], ruta[220]; roms_prepara(); roms_carpeta(c, dir, sizeof dir);
            cpy(ruta, dir, sizeof ruta); cat(ruta, "/", sizeof ruta); cat(ruta, nom, sizeof ruta);
            for (int k = 2; rd_existe(ruta) && k < 100; k++) {          /* nunca pisa otro archivo */
                char b[160]; cpy(b, nom, sizeof b); char *pt = 0; for (char *q = b; *q; q++) if (*q == '.') pt = q;
                char ext[16]; ext[0] = 0; if (pt) { cpy(ext, pt, sizeof ext); *pt = 0; }
                cpy(ruta, dir, sizeof ruta); cat(ruta, "/", sizeof ruta); cat(ruta, b, sizeof ruta); cat(ruta, " (", sizeof ruta); num(ruta, sizeof ruta, k); cat(ruta, ")", sizeof ruta); cat(ruta, ext, sizeof ruta);
            }
            if (vfs_write(ruta, (const char *)d, n) < 0) cpy(g_rd_msg, "No se pudo guardar en la carpeta de ROM (\302\277queda sitio?).", sizeof g_rd_msg);
            else {
                g_rd_bien = 1; cpy(g_rd_ruta, ruta, sizeof g_rd_ruta); g_rd_tam = n;
                cpy(g_rd_msg, "Guardado en ", sizeof g_rd_msg); cat(g_rd_msg, ruta, sizeof g_rd_msg);
                if (e.consola >= 0 && c != e.consola) { cat(g_rd_msg, " (es de ", sizeof g_rd_msg); cat(g_rd_msg, jt_consola(c)->nombre, sizeof g_rd_msg); cat(g_rd_msg, ")", sizeof g_rd_msg); }
                cat(g_rd_msg, ".", sizeof g_rd_msg);
            }
        }
    }
    wn_free_isolated(rs); kfree(rs);
}
#ifndef WEB_HOST_TEST
static void rd_hilo(void *a) { (void)a; rd_hace(); __atomic_store_n(&g_rd_fase, 3, __ATOMIC_RELEASE); }
#endif
static int rd_pide(int consola, int cat_, int libre, const char *url, const char *titulo)
{
    if (g_rd_fase == 1 || g_rd_fase == 2) { avisa("Ya hay una descarga en marcha."); return 0; }
    if (!url || (!empieza_por(url, "https://") && !empieza_por(url, "http://")) || sl(url) + 1 >= sizeof g_rd.url) { avisa_t("Pon una direcci\303\263n que empiece por https://", 1); return 0; }
    g_rd.consola = consola; g_rd.cat = cat_; g_rd.libre = libre; cpy(g_rd.url, url, sizeof g_rd.url); cpy(g_rd.titulo, titulo ? titulo : "", sizeof g_rd.titulo);
    g_rd_fase = 2;
    avisa("Descargando la ROM\342\200\246");
#ifdef WEB_HOST_TEST
    rd_hace(); g_rd_fase = 3;                                            /* en las pruebas, en el momento */
#else
    if (!thread_create("consolas-rom", rd_hilo, 0)) { g_rd_fase = 0; avisa_t("No se pudo empezar la descarga.", 1); return 0; }
#endif
    return 1;
}
/* en cada tick: si acabo, a la biblioteca */
static int rd_tick(void)
{
    if (__atomic_load_n(&g_rd_fase, __ATOMIC_ACQUIRE) != 3) {           /* SOMA_798_JUEGOTECA_FLUIDA: cada medio segundo (antes, en cada latido de cada medio segundo) */
        static int fase = -1; int f = (int)(g_ult_tick / 500) % 2;
        if (g_rd_fase != 2) { fase = -1; return 0; }
        if (f == fase) return 0;
        fase = f; return 1;
    }
    g_rd_fase = 0;
    if (g_rd_bien) { char er[160]; if (lib_lista_vincula(g_rd_ruta, g_rd.libre >= 0 ? -1 : g_rd.cat, -1, er, sizeof er)) { lib_anade(g_rd_ruta, g_rd_tam, 0); lib_lista_guarda(); }   /* SOMA_738: la del juego de la ficha */
                     g_it_hecho = 0; g_bajar_url = 0; g_url_txt[0] = 0; tf_set(&g_tfurl, ""); avisa(g_rd_msg);
                     if (g_rd_jugar) md_app_abre(g_rd_ruta); }               /* SOMA_726: lo pidio el jugador: a jugar */
    else avisa_t(g_rd_msg, 1);
    g_rd_jugar = 0;
    return 1;
}

static void pinta_ficha(int x, int y, int w, int h)
{
    if (g_sel < 0 || g_sel >= g_nit) { g_modo = MO_BIBLIO; pinta_juegoteca(x, y, w, h); return; }
    const struct jt_item *t = &g_it[g_sel];
    const struct jt_juego *j = t->cat >= 0 ? jt_juego(t->cat) : 0;
    const struct jt_ficha_consola *f = jt_consola(t->consola);
    struct jt_mio *m = jt_mio(t->clave, 1);
    if (m && g_notas_de != m) { notas_guarda(); g_notas_de = m; tf_set(&g_tfnot, m->notas); }
    if (m && g_fis_de != m) { fis_guarda(); fis_carga(m); }              /* SOMA_835_FISICO */
    int cvw = w > 1500 ? 320 : w > 900 ? 280 : 200, cvh = cvw * 13 / 10;   /* SOMA_748: en pantalla grande, mayor */
    if (cvh > g_alto_fijo - 382) { cvh = g_alto_fijo - 382; if (cvh < 195) cvh = 195; cvw = cvh * 10 / 13; }   /* SOMA_746: ventana baja: caratula menor, sitio para tus notas */
    /* SOMA_702: el fondo es la propia caratula, muy ampliada y oscurecida (o el color de la consola si aun no esta) */
    int amb = 0;
    if (t->cov >= 0) {
        static uint32_t ab[12 * 16]; static int ab_cov = -1; static uint32_t ab_ver;
        int iw, ih; const uint32_t *px = jtc_imagen(t->cov, cvw, cvh, &iw, &ih);
        if (px && (ab_cov != t->cov || ab_ver != jtc_version())) { jtc_escala(px, iw, ih, ab, 12, 16); ab_cov = t->cov; ab_ver = jtc_version(); }
        if (px || ab_cov == t->cov) { fb_blit_scale_suave(x, y, w, h, ab, 12, 16, 12); fb_fill_rect_alpha(x, y, w, h, 0xB4090C12u); amb = 1; }
    }
    if (!amb) fb_gradient_v(x, y, w, h, oscurece(f->color, 70), 0x00090C12u);
    int cx = x + 30, yy = y + 18;
    { int libre = w - 60 - cvw - 34 - 900; if (libre > 0) cx += libre / 2; }   /* SOMA_748: en pantalla grande, la ficha centrada */
    int der = cx + cvw + 34 + 900 < x + w - 30 ? cx + cvw + 34 + 900 : x + w - 30;
    ibtn(cx, yy, 0, I_ATRAS, "Volver", "Volver a la Juegoteca (Esc)", 0, A_JT_VOLVER, 0);
    {   /* SOMA_702: anterior y siguiente de la lista (tambien con las flechas) */
        char p[32]; p[0] = 0; num(p, sizeof p, g_sel + 1); cat(p, " de ", sizeof p); num(p, sizeof p, g_nit);
        int bx = der - 36 * 2 - 8 - tw(p, 12, 0) - 14;
        txc(bx, yy, tw(p, 12, 0) + 4, 30, p, 12, K_DIM, 0);
        ibtn(der - 36 * 2 - 6, yy, 36, I_ATRAS, 0, "Juego anterior (\342\206\220)", 0, A_JT_ANT, g_sel > 0 ? 0 : K_DIM);
        ibtn(der - 36, yy, 36, I_ADELANTE, 0, "Juego siguiente (\342\206\222)", 0, A_JT_SIG, g_sel + 1 < g_nit ? 0 : K_DIM);
    }
    yy += 48;
    fb_draw_shadow(cx, yy, cvw, cvh, 10, 18, 6, 0x80000000u);
    pinta_caratula(cx, yy, cvw, cvh, t);
    int extra = 44;
    if (t->cov < 0) {                                                    /* SOMA_698; SOMA_732: o una tuya */
        int mw = (cvw - 8) / 2;
        if (mw >= ib_ancho("Elegir imagen")) {
            ibtn(cx, yy + cvh + 12, mw, I_BAJA, "Buscar", "Buscar su car\303\241tula en Internet (libretro-thumbnails)", 0, A_JT_DESC_UNA, 0);
            ibtn(cx + mw + 8, yy + cvh + 12, cvw - mw - 8, I_FOTO, "Elegir imagen", "Poner una imagen tuya como car\303\241tula", 0, A_PK_ABRE, 0);
        } else {                                                         /* SOMA_746_SIN_SOLAPES: estrecha: uno debajo del otro */
            ibtn(cx, yy + cvh + 12, cvw, I_BAJA, "Buscar car\303\241tula", "Buscar su car\303\241tula en Internet (libretro-thumbnails)", 0, A_JT_DESC_UNA, 0);
            ibtn(cx, yy + cvh + 50, cvw, I_FOTO, "Elegir imagen", "Poner una imagen tuya como car\303\241tula", 0, A_PK_ABRE, 0);
            extra = 82;
        }
    } else ibtn(cx, yy + cvh + 12, cvw, I_FOTO, "Cambiar car\303\241tula", "Poner una imagen tuya como car\303\241tula", 0, A_PK_ABRE, 0);
    int rx = cx + cvw + 34, rw = der - rx;
    if (rw > 900) rw = 900;                                              /* SOMA_748: lineas que se leen (no de 1.500 px) */
    char tmp[96]; const char *ti = it_titulo(t, tmp, sizeof tmp);
    /* SOMA_746_SIN_SOLAPES: la columna de la derecha se desplaza (rueda o su barra) si no cabe: nada se corta ni se pisa */
    static int ficha_total, ficha_sel = -1;
    if (ficha_sel != g_sel) { ficha_sel = g_sel; g_ficha_scroll = 0; }
    int ftop = yy, falto = y + h - 36 - ftop;
    { int tope = ficha_total - falto; if (tope < 0) tope = 0; if (g_ficha_scroll > tope) g_ficha_scroll = tope; if (g_ficha_scroll < 0) g_ficha_scroll = 0; }
    struct recorte frc = clip_mete(rx - 4, ftop, rw + 8, falto);
    int ry = yy - g_ficha_scroll;
    ry += parrafo(rx, ry, rw, ti, 26, K_TXT, 2) + 4;
    char l[200]; l[0] = 0; cat(l, f->nombre, sizeof l);
    if (j) {                                                             /* SOMA_714: los del catalogo pueden no tener algun dato */
        if (j->anio) { cat(l, "  \302\267  ", sizeof l); num(l, sizeof l, j->anio); }
        if (j->desarrolla[0] || j->edita[0]) { cat(l, "  \302\267  ", sizeof l); cat(l, j->desarrolla[0] ? j->desarrolla : j->edita, sizeof l);
            if (j->desarrolla[0] && j->edita[0] && !iguales(j->desarrolla, j->edita)) { cat(l, " / ", sizeof l); cat(l, j->edita, sizeof l); } }
    }
    txc(rx, ry, rw, 24, l, 14, K_ACC2, 0); ry += 30;
    if (j) {
        l[0] = 0; cat(l, j->genero, sizeof l);
        if (j->jugadores[0]) { if (l[0]) cat(l, "  \302\267  ", sizeof l); cat(l, j->jugadores, sizeof l); cat(l, iguales(j->jugadores, "1") ? " jugador" : " jugadores", sizeof l); }
        if (j->saga && j->saga[0]) { if (l[0]) cat(l, "  \302\267  ", sizeof l); cat(l, "Serie: ", sizeof l); cat(l, j->saga, sizeof l); }   /* SOMA_730_SINOPSIS */
        if (j->otros && j->otros[0]) { if (l[0]) cat(l, "  \302\267  ", sizeof l); cat(l, "Tambi\303\251n: ", sizeof l); for (const char *p = j->otros; *p; p++) { char c2[2] = { *p == '|' ? ',' : *p, 0 }; cat(l, c2, sizeof l); if (*p == '|') cat(l, " ", sizeof l); } }
        txc(rx, ry, rw, 22, l, 13, K_DIM, 0); ry += 34;
    } else { txc(rx, ry, rw, 22, "No est\303\241 en la enciclopedia: tus datos se guardan igual.", 13, K_DIM, 0); ry += 34; }
    /* SOMA_747_GUIA: si no lo tienes, que hacer; y si a su consola le falta la BIOS, cual */
    if (t->lib < 0 && g_rd_fase != 2) {
        const struct jt_libre *lb0 = j ? jt_libre(j->libre) : 0;
        txc(rx, ry - 6, rw, 22, lb0 ? "No lo tienes, pero es libre: desc\303\241rgalo gratis y juega." :
                                     "No tienes este juego. Si tienes su ROM, pulsa \302\253Buscar en el disco\302\273 y queda en tus juegos.", 12, 0x00FDE68Au, 0);
        ry += 22;
    }
    { int ab = aviso_bios(rx, ry, rw, t->consola); if (ab) ry += ab + 12; }
    /* botones */
    int bx = rx;
    const struct jt_libre *lb = j ? jt_libre(j->libre) : 0;              /* SOMA_721_DESCARGAS */
    if (t->lib >= 0) {                                                   /* SOMA_728: si lo tienes, Jugar (y Editar si es tuyo en Python); sin Descargar */
        bx += ibtn(bx, ry, 120, I_PLAY, "Jugar", "Jugar (Intro)", 1, A_JT_JUGAR, 0x0086EFACu) + 10;
        if (acaba(g_lib[t->lib].ruta, ".py")) fila_sitio(&bx, &ry, rx, rw, ib_ancho("Editar"));
        if (acaba(g_lib[t->lib].ruta, ".py")) bx += ibtn(bx, ry, 0, I_CREA, "Editar", "Editar el juego en el Programador (con su IA)", 0, A_EDITA, 0) + 10;   /* SOMA_723 */
        if (dc_vale(g_lib[t->lib].jt) && !acaba(g_lib[t->lib].ruta, ".zip")) fila_sitio(&bx, &ry, rx, rw, ib_ancho("Deconstruir"));
        if (dc_vale(g_lib[t->lib].jt) && !acaba(g_lib[t->lib].ruta, ".zip")) bx += ibtn(bx, ry, 0, I_DECO, "Deconstruir", "Sacar el c\303\263digo, los gr\303\241ficos y la m\303\272sica a una carpeta (y volver a montar la ROM)", 0, A_DECO, 0) + 10;   /* SOMA_731 */
    }
    else if (g_rd_fase == 2) { txc(bx, ry, 220, 30, "Descargando\342\200\246", 13, K_ACC2, WF_BOLD); bx += 230; }
    else if (lb) {
        int bw = tw("Descargar gratis", 13, WF_BOLD) + 30 + 26;
        fb_fill_rrect_aa(bx, ry, bw, 30, 7, 0xFF16A34Au); icono(I_BAJA, bx + 14, ry + 6, 18, 0x00FFFFFFu); tx(bx + 40, ry, 30, "Descargar gratis", 13, 0x00FFFFFFu, WF_BOLD);
        if (hit(bx, ry, bw, 30, H_BOTON, A_JT_BAJA)) g_tip[g_nh - 1] = "Descargar este juego libre (se comprueba con SHA-256)";
        bx += bw + 10;
    } else bx += ibtn(bx, ry, ib_ancho(g_bajar_url ? "Cerrar" : "Descargar\342\200\246"), g_bajar_url ? I_CERRAR : I_BAJA, g_bajar_url ? "Cerrar" : "Descargar\342\200\246", "Descargar la ROM desde una direcci\303\263n", g_bajar_url, A_JT_BAJA_URL, 0) + 10;
    if (t->lib < 0 && g_rd_fase != 2) fila_sitio(&bx, &ry, rx, rw, ib_ancho("Buscar en el disco"));
    if (t->lib < 0 && g_rd_fase != 2) bx += ibtn(bx, ry, 0, I_CARPETA, "Buscar en el disco", "Elegir la ROM (o el .zip) de este juego en tus carpetas o en un pendrive", !lb, A_PK_ROM, 0) + 10;   /* SOMA_738_ROM_DISCO */
    fila_sitio(&bx, &ry, rx, rw, 34);
    bx += ibtn(bx, ry, 34, I_ESTRELLA, 0, m && m->fav ? "Quitar de favoritos (F)" : "A\303\261adir a favoritos (F)", m && m->fav, A_JT_FAV, m && m->fav ? 0x00FBBF24u : 0) + 10;
    { char e[48]; e[0] = 0; cat(e, "Estado: ", sizeof e); cat(e, jt_estado_nombre(m ? m->estado : 0), sizeof e); fila_sitio(&bx, &ry, rx, rw, tw(e, 13, 0) + 22); bx += boton(bx, ry, 0, e, m && m->estado, A_JT_ESTADO, 0) + 10; }
    fila_sitio(&bx, &ry, rx, rw, ib_ancho("En f\303\255sico"));            /* SOMA_835_FISICO */
    bx += ibtn(bx, ry, 0, I_CAJA_FIS, "En f\303\255sico", m && m->fisico ? "Lo tienes en f\303\255sico (pulsa para quitarlo)" : "Marcar que lo tienes en f\303\255sico (cartucho, CD, caja)", m && m->fisico, A_JT_FIS_MARCA, m && m->fisico ? 0x002DD4BFu : 0) + 10;
    ry += 44;
    if (m && m->fisico) {                                                /* SOMA_835: fecha y precio de compra, si quieres */
        tx(rx, ry, 30, "Comprado el", 13, K_DIM, 0);
        int fx = rx + tw("Comprado el", 13, 0) + 10;
        tfr(&g_tffecha, fx, ry, 130, 30, g_foco == 6, "dd/mm/aaaa", K_TXT); hit(fx, ry, 130, 30, H_CAMPO, 6);
        int px = fx + 130 + 22; tx(px, ry, 30, "por", 13, K_DIM, 0); px += tw("por", 13, 0) + 10;
        tfr(&g_tfprecio, px, ry, 110, 30, g_foco == 7, "0,00 \342\202\254", K_TXT); hit(px, ry, 110, 30, H_CAMPO, 7);
        txc(px + 120, ry, rx + rw - px - 120, 30, "(opcional; Intro para guardar)", 11, K_DIM, 0);
        ry += 40;
    }
    if (lb && t->lib < 0) {                                              /* SOMA_721: de donde viene y su licencia */
        char z[200]; z[0] = 0; cat(z, "Juego libre  \302\267  licencia ", sizeof z); cat(z, lb->licencia, sizeof z); cat(z, "  \302\267  Homebrew Hub (gbdev)  \302\267  ", sizeof z);
        num(z, sizeof z, (int)((lb->tam + 1023) / 1024)); cat(z, " KB, comprobado con SHA-256", sizeof z);
        txc(rx, ry - 8, rw, 20, z, 11, K_DIM, 0); ry += 18;
    }
    if (!lb && t->lib < 0 && g_bajar_url) {                              /* SOMA_721: desde una direccion que pegas tu */
        tfr(&g_tfurl, rx, ry, rw - 130, 30, g_foco == 4, "https://\342\200\246 (la direcci\303\263n de la ROM)", K_TXT);
        hit(rx, ry, rw - 130, 30, H_CAMPO, 4);
        ibtn(rx + rw - 120, ry, 120, I_BAJA, "Descargar", 0, 1, A_JT_BAJA_IR, 0);
        ry += 36;
        { struct recorte rc_ = clip_mete(rx, ry, rw, 40);
          parrafo(rx, ry, rw, "Solo lo que tengas derecho a descargar: tu copia de seguridad, juegos libres o de dominio p\303\272blico. Los juegos comerciales tienen derechos de autor. Se guarda en tu carpeta de ROM si es una ROM de una consola de SOMA.", 11, K_DIM, 2);
          clip_saca(rc_); }
        ry += 40;
    }
    /* tu nota */
    tx(rx, ry, 28, "Tu nota", 13, K_DIM, 0);
    for (int n = 1; n <= 10; n++) {
        int on = m && m->nota != JT_SIN_NOTA && n <= m->nota, nx = rx + 80 + (n - 1) * 30;
        fb_fill_rrect_aa(nx, ry + 2, 26, 24, 6, on ? 0xFFB45309u : 0xFF1F2937u);
        char d[4]; d[0] = 0; num(d, sizeof d, n); txm(nx, ry + 2, 26, 24, d, 11, on ? 0x00FFFFFFu : K_DIM, 0);
        hit(nx, ry + 2, 26, 24, H_BOTON, A_JT_NOTA0 + n);
    }
    boton(rx + 80 + 10 * 30 + 6, ry, 0, "Sin nota", 0, A_JT_NOTA0, K_DIM);
    ry += 38;
    /* tiempo y ultima partida */
    l[0] = 0; cat(l, "Tiempo jugado: ", sizeof l); { char z[24]; tiempo_txt(m ? m->minutos : 0, z, sizeof z); cat(l, z, sizeof l); }
    if (m && m->ultima) { char z[24]; fecha_txt(m->ultima, z, sizeof z); cat(l, "  \302\267  \303\232ltima partida: ", sizeof l); cat(l, z, sizeof l); }
    txc(rx, ry, rw, 22, l, 13, K_TXT, 0); ry += 34;
    /* sinopsis y curiosidad (SOMA_732_DESCRIPCION: o la tuya, o el editor) */
    const char *tuya = desc_de(t->clave);
    if (g_desc_edita != g_sel) g_desc_edita = -1;                        /* otro juego: lo que se editaba se deja */
    if (g_desc_edita == g_sel) {
        int eh = y + h - 120 - (ry + g_ficha_scroll) - 48; if (eh > 260) eh = 260; if (eh < 90) eh = 90;
        tx(rx, ry, 20, "TU DESCRIPCI\303\223N", 10, K_ACC2, WF_BOLD); ry += 22;
        tfr(&g_tfdesc, rx, ry, rw, eh, g_foco == 5, "De qu\303\251 va el juego, con tus palabras\342\200\246", K_TXT); hit(rx, ry, rw, eh, H_CAMPO, 5);
        ry += eh + 10;
        int bx = rx;
        bx += ibtn(bx, ry, 0, I_GUARDA, "Guardar", "Guardar tu descripci\303\263n de este juego", 0, A_JT_DESC_GUARDA, 0x0086EFACu) + 10;
        bx += ibtn(bx, ry, 0, I_CERRAR, "Cancelar", "Dejarla como estaba (Esc)", 0, A_JT_DESC_CANCELA, 0) + 10;
        if (tuya) bx += ibtn(bx, ry, 0, I_REINICIA, "Restaurar la original", "Quitar la tuya y volver a la del cat\303\241logo", 0, A_JT_DESC_RESTAURA, 0) + 10;
        ry += 44;
    } else if (tuya) {
        int lim = 40;                                                    /* SOMA_746: entera (la columna se desplaza) */
        tx(rx, ry, 20, "TU DESCRIPCI\303\223N", 10, K_ACC2, WF_BOLD); ry += 22;
        ry += parrafo(rx, ry, rw, tuya, 14, 0x00E5EAF2u, lim) + 6;
        ibtn(rx, ry, 0, I_CREA, "Editar descripci\303\263n", "Cambiar la descripci\303\263n de este juego", 0, A_JT_DESC_EDITA, 0); ry += 44;
    }
    if (!j && !tuya && g_desc_edita != g_sel) { ibtn(rx, ry, 0, I_CREA, "Escribir descripci\303\263n", "Escribir tu propia descripci\303\263n de este juego", 0, A_JT_DESC_EDITA, 0); ry += 44; }
    if (j && g_desc_edita != g_sel && !tuya) {
        int lim = 40;                                                    /* SOMA_746: entera (la columna se desplaza) */
        if (j->sinopsis[0]) ry += parrafo(rx, ry, rw, j->sinopsis, 14, 0x00E5EAF2u, lim) + 10;
        else {                                                           /* SOMA_730_SINOPSIS: sin sinopsis escrita, el resumen del catalogo (y se dice) */
            char rs[600]; jt_resumen(j, rs, sizeof rs);
            tx(rx, ry, 20, "RESUMEN DEL CAT\303\201LOGO", 10, K_DIM, WF_BOLD); ry += 22;
            ry += parrafo(rx, ry, rw, rs, 14, 0x00B8C2D0u, lim) + 6;
            ry += parrafo(rx, ry, rw, "Todav\303\255a sin sinopsis escrita: se ha hecho con los datos de No-Intro y libretro.", 11, K_DIM, 1) + 10;
        }
        ibtn(rx, ry, 0, I_CREA, "Editar descripci\303\263n", "Escribir tu propia descripci\303\263n de este juego", 0, A_JT_DESC_EDITA, 0); ry += 44;   /* SOMA_732 */
        if (j->curiosidad && j->curiosidad[0]) {
            fb_fill_rrect_aa(rx, ry, rw, 4 + 0, 2, 0xFF1F2937u);
            ry += 10; tx(rx, ry, 20, "CURIOSIDAD", 10, K_ACC2, WF_BOLD); ry += 22;
            ry += parrafo(rx, ry, rw, j->curiosidad, 13, K_DIM, 8) + 8;
        }
    }
    /* SOMA_745_JUEGOTECA_PULIDA: como se juega en esta consola (los controles del teclado), si cabe: antes habia que empezar la
     * partida y abrir "Controles" para saberlo */
    {   const struct emu_sis *es = 0;
        for (int k = 0; EMU_SISTEMAS[k]; k++) if (jt_consola_por_nombre(EMU_SISTEMAS[k]->nombre) == t->consola) { es = EMU_SISTEMAS[k]; break; }
        if (es && es->controles && g_desc_edita != g_sel) {
            fb_fill_rrect_aa(rx, ry, rw, 4, 2, 0xFF1F2937u);
            ry += 10; tx(rx, ry, 20, "C\303\223MO SE JUEGA", 10, K_ACC2, WF_BOLD); ry += 24;
            int cwid = rw / 2 - 10, filas = 6, n = 0;
            for (int k = 0; es->controles[k][0] && n < filas * 2; k++) {
                const char *ac = es->controles[k][0];
                if (empieza_por(ac, "Pausa") || empieza_por(ac, "Reiniciar") || empieza_por(ac, "Guardar") || empieza_por(ac, "Cargar") || empieza_por(ac, "Ranura")) continue;
                int xx = rx + (n % 2) * (cwid + 20), yy2 = ry + (n / 2) * 22;
                tx_corto(xx, yy2, cwid * 2 / 5, 20, ac, 12, K_DIM, 0);
                tx_corto(xx + cwid * 2 / 5 + 8, yy2, cwid * 3 / 5 - 8, 20, es->controles[k][1], 12, K_TXT, 0);
                n++;
            }
            filas = (n + 1) / 2;
            ry += filas * 22 + 6;
        }
    }
    clip_saca(frc);
    ficha_total = ry + g_ficha_scroll - ftop;
    { int tope = ficha_total - falto; if (tope < 0) tope = 0; barra_v(BARRA_FICHA, rx + rw + 14 < x + w - 16 ? rx + rw + 14 : x + w - 16, ftop, falto, g_ficha_scroll, tope, ficha_total, falto - 40); }
    /* tus notas, debajo de la caratula */
    int ny = yy + cvh + 24 + extra;
    int nh = y + h - ny - 66; if (nh > 220) nh = 220;
    if (nh > 60) tx(cx, ny, 22, "Tus notas", 13, K_DIM, WF_BOLD);
    txc(cx, y + h - 26, w - 60, 20, "\342\206\220 \342\206\222 otro juego  \302\267  1\342\200\2460 tu nota  \302\267  F favorito  \302\267  Intro jugar  \302\267  Esc volver", 10, K_DIM, 0);   /* SOMA_702 */
    if (nh > 60) { tfr(&g_tfnot, cx, ny + 26, cvw, nh, g_foco == 3, "Trucos, d\303\263nde te quedaste, qu\303\251 te pareci\303\263\342\200\246", K_TXT); hit(cx, ny + 26, cvw, nh, H_CAMPO, 3); }
}

/* ---------------------------------------------------------------- la ficha de una consola */
static void pinta_consola(int x, int y, int w, int h)
{
    int c = g_jv >= 0 ? g_jv : 0;
    const struct jt_ficha_consola *f = jt_consola(c);
    fb_gradient_v(x, y, w, h, oscurece(f->color, 110), 0x00090C12u);
    int cx = x + 40, cw = w - 80, yy = y + 18;
    if (cw > 900) { cx = x + (w - 900) / 2; cw = 900; }
    ibtn(cx, yy, 0, I_ATRAS, "Volver", "Volver (Esc)", 0, A_JT_VOLVER, 0); yy += 56;
    /* SOMA_724_BARRAS_NEOGEO: si no cabe (ventana baja), se desplaza con la rueda o con su barra */
    static int total_ant; int top = yy, alto = y + h - 12 - top;
    { int tope = total_ant - alto; if (tope < 0) tope = 0; if (g_cons_scroll > tope) g_cons_scroll = tope; if (g_cons_scroll < 0) g_cons_scroll = 0; }
    struct recorte rc_ = clip_mete(x, top, w, alto);
    yy = top - g_cons_scroll;
    int cwt = cw, y_img = yy;
    {   const uint32_t *ci = ci_imagen(c, 1);                          /* SOMA_739_RAPIDO: la imagen de la consola, arriba a la derecha */
        if (ci && cw > 2 * CI_G) cwt = cw - CI_G - 24;
        if (ci && cw > 2 * CI_G) { fb_blit_alpha(cx + cw - CI_G, yy - 6, ci, CI_G, CI_G, CI_G);
                  zona(cx + cw - CI_G, yy - 6, CI_G, CI_G, Z_IMAGEN, "consola");   /* SOMA_746_SIN_SOLAPES: el credito, bajo la imagen y con su ancho */
                  txcen(cx + cw - CI_G, yy + CI_G, CI_G, 14, "Imagen: libretro (CC BY 4.0)", 9, K_DIM, 0); } }
    tx(cx, yy, 44, f->nombre, 34, 0x00FFFFFFu, WF_BOLD); yy += 50;
    char l[120]; l[0] = 0; cat(l, f->fabricante, sizeof l); cat(l, "  \302\267  ", sizeof l); num(l, sizeof l, f->anio);
    int a, b; cuenta_consola(c, &a, &b); cat(l, "  \302\267  Tienes ", sizeof l); num(l, sizeof l, a); cat(l, " de ", sizeof l); num(l, sizeof l, b); cat(l, " juegos de la Juegoteca", sizeof l);
    txc(cx, yy, cwt, 24, l, 15, K_ACC2, 0); yy += 40;
    { int ab = aviso_bios(cx, yy, cwt, c); if (ab) yy += ab + 14; }     /* SOMA_747_GUIA */
    yy += parrafo(cx, yy, cwt, f->resumen, 15, 0x00E5EAF2u, 8) + 16;
    if (cwt != cw && yy < y_img + CI_G + 26) yy = y_img + CI_G + 26;
    static const char *const ET[4] = { "Procesador", "Sonido", "Imagen", "Ventas" };
    const char *V[4] = { f->cpu, f->sonido, f->imagen, f->ventas };
    for (int i = 0; i < 4; i++) {                                       /* SOMA_746: si el dato no cabe en una linea, la fila crece */
        int ah = alto_parrafo(cw - 146, V[i], 13, 4), fh = ah + 18 < 40 ? 40 : ah + 18;
        fb_fill_rrect_aa(cx, yy, cw, fh, 8, 0x66000000u);
        tx(cx + 16, yy, 40, ET[i], 12, K_DIM, WF_BOLD);
        parrafo(cx + 130, yy + (fh - ah) / 2, cw - 146, V[i], 13, K_TXT, 4);
        yy += fh + 6;
    }
    yy += 10;
    tx(cx, yy, 20, "CURIOSIDAD", 10, K_ACC2, WF_BOLD); yy += 24;
    yy += parrafo(cx, yy, cw, f->curiosidad, 14, K_DIM, 4) + 16;
    clip_saca(rc_);
    total_ant = yy - (top - g_cons_scroll);
    { int tope = total_ant - alto; if (tope < 0) tope = 0;
      barra_v(BARRA_CONSOLA, cx + cw + 14 < x + w - 16 ? cx + cw + 14 : x + w - 16, top, alto, g_cons_scroll, tope, total_ant, alto - 40); }
}

/* ---------------------------------------------------------------- acciones */
static void jt_accion(int a)
{
    if (a >= A_JT_VISTA0 - 5 && a <= A_JT_VISTA0 + JT_N - 1) { g_ficha_pend = -1; g_jv = a - A_JT_VISTA0; g_scroll = g_scroll_v = 0; g_cur = 0; g_it_hecho = 0; g_modo = MO_BIBLIO; return; }
    if (a >= A_JT_ITEM0 && a < A_JT_ITEM0 + JT_ITEMS_MAX) { g_sel = g_cur = a - A_JT_ITEM0; g_modo = MO_FICHA; g_foco = 0; return; }
    if (a >= A_JT_PLAY0 && a < A_JT_PLAY0 + JT_ITEMS_MAX) {              /* SOMA_702: jugar desde la tarjeta */
        int i = a - A_JT_PLAY0;
        if (i < g_nit && g_it[i].lib >= 0) { g_cur = i; md_app_abre(g_lib[g_it[i].lib].ruta); }
        else if (i < g_nit && g_it[i].cat >= 0) {                         /* SOMA_727: uno libre: se descarga y, al llegar, a jugar */
            const struct jt_juego *jj = jt_juego(g_it[i].cat); const struct jt_libre *lb = jt_libre(jj->libre);
            if (lb && rd_pide(g_it[i].consola, g_it[i].cat, jj->libre, lb->url, jj->titulo)) { g_rd_jugar = 1; g_cur = i; if (g_it[i].cov < 0) { jc_pide(&g_it[i]); jc_despierta(); } }
        }
        return;
    }
    if (a >= A_JT_NOTA0 && a <= A_JT_NOTA0 + 10) {
        if (g_sel < 0 || g_sel >= g_nit) return;
        struct jt_mio *m = jt_mio(g_it[g_sel].clave, 1); if (!m) return;
        int n = a - A_JT_NOTA0; m->nota = n ? (uint8_t)n : JT_SIN_NOTA; jt_col_marca(); jt_guarda();
        return;
    }
    struct jt_mio *m = g_sel >= 0 && g_sel < g_nit ? jt_mio(g_it[g_sel].clave, 1) : 0;
    switch (a) {
    case A_JT_TENGO: g_jt_tengo = !g_jt_tengo; g_it_hecho = 0; g_scroll = g_scroll_v = 0; g_cur = 0; break;
    case A_JT_FISICO: g_jt_fisico = !g_jt_fisico; g_it_hecho = 0; g_scroll = g_scroll_v = 0; g_cur = 0; break;   /* SOMA_835_FISICO */
    case A_JT_FIS_MARCA: if (m) { m->fisico = !m->fisico; if (!m->fisico) { m->compra = 0; m->precio = -1; } fis_carga(m); jt_col_marca(); jt_guarda(); g_it_hecho = 0; } break;
    case A_JT_GENERO: generos(); g_jt_genero = g_jt_genero + 1 >= g_ngen ? -1 : g_jt_genero + 1; g_it_hecho = 0; g_scroll = g_scroll_v = 0; g_cur = 0; break;
    case A_JT_ORDEN: g_jt_orden = (g_jt_orden + 1) % JO_N; g_it_hecho = 0; break;
    case A_JT_ABRIR: g_jt_abrir = !g_jt_abrir; g_foco = g_jt_abrir ? 1 : 0; break;
    case A_JT_CONSOLA: g_modo = MO_CONSOLA; g_cons_scroll = 0; break;
    case A_JT_VOLVER: notas_guarda(); fis_guarda(); g_foco = 0; g_modo = MO_BIBLIO; g_it_hecho = 0; break;
    case A_JT_FAV: if (m) { m->fav = !m->fav; jt_col_marca(); jt_guarda(); g_it_hecho = 0; } break;
    case A_JT_ESTADO: if (m) { m->estado = (uint8_t)((m->estado + 1) % JE_N); jt_col_marca(); jt_guarda(); } break;
    case A_JT_ANT: if (g_sel > 0) { notas_guarda(); g_sel--; g_cur = g_sel; g_foco = 0; } break;   /* SOMA_702 */
    case A_JT_SIG: if (g_sel + 1 < g_nit) { notas_guarda(); g_sel++; g_cur = g_sel; g_foco = 0; } break;
    case A_JT_DESCARGA: jc_descarga_vista(); break;                       /* SOMA_698_CARATULAS */
    case A_JT_BAJA: if (g_sel >= 0 && g_sel < g_nit && g_it[g_sel].cat >= 0) {   /* SOMA_721_DESCARGAS */
            const struct jt_juego *jj = jt_juego(g_it[g_sel].cat); const struct jt_libre *lb = jt_libre(jj->libre);
            if (lb && rd_pide(g_it[g_sel].consola, g_it[g_sel].cat, jj->libre, lb->url, jj->titulo) && g_it[g_sel].cov < 0) { jc_pide(&g_it[g_sel]); jc_despierta(); }
        } break;
    case A_JT_BAJA_URL: g_bajar_url = !g_bajar_url; g_foco = g_bajar_url ? 4 : 0; break;
    case A_JT_BAJA_IR: if (g_sel >= 0 && g_sel < g_nit) { char tmp[96]; const char *u = g_url_txt; while (*u == ' ') u++;
            (void)rd_pide(g_it[g_sel].consola, g_it[g_sel].cat, -1, u, it_titulo(&g_it[g_sel], tmp, sizeof tmp)); } break;
    case A_JT_DESC_PARA: jtc_descarga_cancela(); avisa("Descarga de car\303\241tulas parada."); g_jc_aviso = 0; break;
    case A_JT_DESC_UNA:
        if (g_sel >= 0 && g_sel < g_nit) {
            if (jc_pide(&g_it[g_sel])) { g_jc_aviso = 1; avisa("Buscando la car\303\241tula en libretro-thumbnails\342\200\246"); jc_despierta(); }
            else avisa("Ya est\303\241 en la cola.");
        }
        break;
    case A_JT_SEGUIR: if (g_seguir_it >= 0 && g_seguir_it < g_nit && g_it[g_seguir_it].lib >= 0) {   /* SOMA_727: y donde lo dejaste */
            g_cur = g_seguir_it; g_seguir = est9_de(g_it[g_seguir_it].lib); md_app_abre(g_lib[g_it[g_seguir_it].lib].ruta); } break;
    case A_JT_JUGAR:
        if (g_sel >= 0 && g_sel < g_nit && g_it[g_sel].lib >= 0) { notas_guarda(); md_app_abre(g_lib[g_it[g_sel].lib].ruta); }
        break;
    default: break;
    }
}

/* ---------------------------------------------------------------- SOMA_701_JUEGOTECA_ORDENES: la Juegoteca desde la terminal */
/* "<juego>" o "<consola>: <juego>" -> su consola, su ficha (o -1), su ROM (o -1) y su clave de la coleccion. 0 si no esta */
static int jto_resuelve(const char *s, int *consola, int *cat_, int *lib, char *clave, char *titulo, uint32_t tcap)
{
    while (*s == ' ') s++;
    int c = -1; const char *dos = s; while (*dos && *dos != ':' && *dos != ' ') dos++;
    if (*dos == ':') {                                                   /* "gg: sonic" */
        char k[40]; uint32_t n = (uint32_t)(dos - s); if (n > 20) n = 20;
        k[0] = '/'; for (uint32_t i = 0; i < n; i++) k[i + 1] = s[i];
        k[n + 1] = 0; cat(k, "/x", sizeof k);
        c = jt_consola_por_carpeta(k);
        if (c >= 0) { s = dos + 1; while (*s == ' ') s++; }
    }
    if (!*s) return 0;
    lib_asegura();   /* SOMA_737: la lista, sin buscar */
    int i = jt_busca(c, s);
    *lib = -1;
    if (i >= 0) {
        *cat_ = i; *consola = jt_juego(i)->consola; cpy(titulo, jt_juego(i)->titulo, tcap);
        for (int k = 0; k < g_nlib; k++) if (g_lib[k].cat == i) { *lib = k; break; }
        jt_clave(*consola, titulo, clave, JT_CLAVE_MAX);
        return 1;
    }
    char n[96]; jt_normaliza(s, n, sizeof n);
    for (int k = 0; k < g_nlib; k++) {                                   /* una ROM de fuera de la enciclopedia */
        if (g_lib[k].jt < 0 || (c >= 0 && g_lib[k].jt != c)) continue;
        char b[96]; jt_normaliza(g_lib[k].nombre, b, sizeof b);
        if (!iguales(b, n)) continue;
        *cat_ = -1; *lib = k; *consola = g_lib[k].jt; limpia_nombre(g_lib[k].nombre, titulo, tcap);
        jt_clave(*consola, g_lib[k].nombre, clave, JT_CLAVE_MAX);
        return 1;
    }
    return 0;
}
static void jto_linea(char *o, uint32_t max, int consola, const char *titulo, int anio, int tengo, const struct jt_mio *m)
{
    cat(o, m && m->fav ? "  \342\230\205 " : "    ", (int)max);
    cat(o, titulo, (int)max); cat(o, " (", (int)max); cat(o, jt_consola(consola)->nombre, (int)max);
    if (anio) { cat(o, ", ", (int)max); num(o, (int)max, anio); }
    cat(o, ")", (int)max);
    if (tengo) cat(o, "  \302\267 la tienes", (int)max);
    if (m && m->nota != JT_SIN_NOTA) { cat(o, "  \302\267 ", (int)max); num(o, (int)max, m->nota); cat(o, "/10", (int)max); }
    if (m && m->estado) { cat(o, "  \302\267 ", (int)max); cat(o, jt_estado_nombre(m->estado), (int)max); }
    if (m && m->minutos) { char z[24]; tiempo_txt(m->minutos, z, sizeof z); cat(o, "  \302\267 ", (int)max); cat(o, z, (int)max); }
    if (m && m->fisico) { char z[32]; cat(o, "  \302\267 en f\303\255sico", (int)max); jt_precio_txt(m->precio, z, sizeof z); if (z[0]) { cat(o, " (", (int)max); cat(o, z, (int)max); cat(o, ")", (int)max); } }   /* SOMA_835 */
    cat(o, "\n", (int)max);
}
/* la lista: vista = consola (-1 todas), filtro 0 todo, 1 favoritos, 2 jugados, 3 los que tienes, 4 en fisico (SOMA_835); bus = texto (normalizado) */
static int jto_lista(char *o, uint32_t max, int vista, int filtro, const char *bus)
{
    jt_carga();
    lib_asegura();   /* SOMA_737: la lista, sin buscar */
    int n = 0, tot = 0;
    for (int pasada = 0; pasada < 2; pasada++) {
        int lim = pasada ? g_nlib : jt_n();
        for (int i = 0; i < lim; i++) {
            int c, anio = 0, tengo = 0; const char *ti; char tmp[96], clave[JT_CLAVE_MAX], n1[96];
            if (!pasada) {
                const struct jt_juego *j = jt_juego(i); c = j->consola; ti = j->titulo; anio = j->anio;
                for (int k = 0; k < g_nlib; k++) if (g_lib[k].cat == i) { tengo = 1; break; }
                jt_clave(c, ti, clave, sizeof clave);
            } else {
                if (g_lib[i].cat >= 0 || g_lib[i].jt < 0) continue;
                c = g_lib[i].jt; limpia_nombre(g_lib[i].nombre, tmp, sizeof tmp); ti = tmp; tengo = 1;
                jt_clave(c, g_lib[i].nombre, clave, sizeof clave);
            }
            if (vista >= 0 && c != vista) continue;
            const struct jt_mio *m = jt_mio(clave, 0);
            if ((filtro == 1 && !(m && m->fav)) || (filtro == 2 && !(m && m->ultima)) || (filtro == 3 && !tengo) || (filtro == 4 && !(m && m->fisico))) continue;
            if (bus && bus[0]) {
                jt_normaliza(ti, n1, sizeof n1);
                if (!contiene_n(n1, bus) && !(!pasada && cat_coincide(i, bus))) continue;
            }
            tot++;
            if (n < 80) { jto_linea(o, max, c, ti, anio, tengo, m); n++; }
        }
    }
    if (tot > n) { cat(o, "  \342\200\246 y ", (int)max); num(o, (int)max, tot - n); cat(o, " m\303\241s (en la ventana se ven todos).\n", (int)max); }
    return tot;
}
static int dup_orden(const char *r, char *o, uint32_t max);              /* SOMA_853 (abajo) */
static int ex_orden(const char *r, int importa, char *o, uint32_t max);  /* SOMA_854_JUEGOTECA_EXPORTA (md_exporta.inc) */
static void ex_accion(int a);
static void ex_abre_pagina(void);
static int pinta_exporta(int cx, int y0, int cw);
static void dup_calcula(void);
static int jt_ordenes(const char *args, char *o, uint32_t max)
{
    const char *r;
    if ((r = palabra(args, "juegoteca")) || (r = palabra(args, "coleccion")) || (r = palabra(args, "colecci\303\263n"))) {
        int vista = -1, filtro = 0;
        {   const char *d = palabra(r, "duplicados"); if (!d) d = palabra(r, "repetidas");   /* SOMA_853_DUPLICADOS */
            if (d) { jt_carga(); lib_asegura(); dup_calcula(); return dup_orden(d, o, max); } }
        {   const char *d;                                                   /* SOMA_854_JUEGOTECA_EXPORTA */
            if ((d = palabra(r, "exporta")) || (d = palabra(r, "exportar"))) return ex_orden(d, 0, o, max);
            if ((d = palabra(r, "importa")) || (d = palabra(r, "importar"))) return ex_orden(d, 1, o, max); }
        if (*r) {
            if (palabra(r, "favoritos")) filtro = 1;
            else if (palabra(r, "recientes") || palabra(r, "jugados")) filtro = 2;
            else if (palabra(r, "tengo") || palabra(r, "mios") || palabra(r, "m\303\255os")) filtro = 3;
            else if (palabra(r, "fisico") || palabra(r, "f\303\255sico")) filtro = 4;                   /* SOMA_835_FISICO */
            else { char k[60]; k[0] = 0; cat(k, "/", sizeof k); cat(k, r, sizeof k); cat(k, "/x", sizeof k); vista = jt_consola_por_carpeta(k);
                   if (vista < 0) { cat(o, "Uso: megadrive juegoteca [md|sms|gg|nes|snes|a26|ng|favoritos|recientes|tengo|fisico]\n", (int)max); return 1; } }
        }
        int t = jto_lista(o, max, vista, filtro, 0);
        if (!t) cat(o, filtro == 1 ? "A\303\272n no tienes favoritos.\n" : filtro == 2 ? "A\303\272n no has jugado a nada.\n" : "Nada.\n", (int)max);
        else { cat(o, "\n", (int)max); num(o, (int)max, t); cat(o, t == 1 ? " juego.\n" : " juegos.\n", (int)max); }
        return 1;
    }
    if ((r = palabra(args, "busca")) || (r = palabra(args, "buscar"))) {
        char b[64]; jt_normaliza(r, b, sizeof b);
        if (!b[0]) { cat(o, "Uso: megadrive busca <t\303\255tulo, estudio o g\303\251nero>\n", (int)max); return 1; }
        if (!jto_lista(o, max, -1, 0, b)) cat(o, "No hay nada con eso en la Juegoteca.\n", (int)max);
        return 1;
    }
    if ((r = palabra(args, "fisico")) || (r = palabra(args, "f\303\255sico"))) {   /* SOMA_835_FISICO: megadrive fisico <juego>[: no | fecha precio] */
        char juego[120], dato[80]; cpy(juego, r, sizeof juego); dato[0] = 0;
        { char *dp = juego; while (*dp && *dp != ':') dp++; if (*dp) { cpy(dato, salta(dp + 1), sizeof dato); *dp = 0; } }
        { int k = (int)sl(juego); while (k && juego[k - 1] == ' ') juego[--k] = 0; }
        if (!juego[0]) { cat(o, "Uso: megadrive fisico <juego>[: no | <fecha> <precio>]   (ej.: megadrive fisico sonic 2: 15/03/1993 49,95)\n", (int)max); return 1; }
        int c, ci, li; char clave[JT_CLAVE_MAX], ti[96];
        if (!jto_resuelve(juego, &c, &ci, &li, clave, ti, sizeof ti)) { cat(o, "No encuentro ese juego en la Juegoteca (prueba con megadrive busca).\n", (int)max); return 1; }
        jt_carga();
        struct jt_mio *m = jt_mio(clave, 1);
        if (!m) { cat(o, "Tu colecci\303\263n est\303\241 llena.\n", (int)max); return 1; }
        if (palabra(dato, "no") || palabra(dato, "quita")) { m->fisico = 0; m->compra = 0; m->precio = -1; }
        else {
            char f[40], p[40]; f[0] = p[0] = 0; const char *s = dato; uint32_t k = 0;
            while (*s && *s != ' ' && k + 1 < sizeof f) f[k++] = *s++;
            f[k] = 0; cpy(p, salta(s), sizeof p);
            uint32_t fv = m->compra; int32_t pv = m->precio;
            if (f[0] && !jt_fecha_lee(f, &fv)) { if (!p[0] && jt_precio_lee(f, &pv)) fv = m->compra; else { cat(o, "Esa fecha no la entiendo: escr\303\255bela como 15/03/1993.\n", (int)max); return 1; } }
            if (p[0] && !jt_precio_lee(p, &pv)) { cat(o, "Ese precio no lo entiendo: escr\303\255belo como 49,95.\n", (int)max); return 1; }
            m->fisico = 1; m->compra = fv; m->precio = pv;
        }
        if (g_fis_de == m) fis_carga(m);
        jt_col_marca(); jt_guarda(); g_it_hecho = 0; ++g_ver;
        jto_linea(o, max, c, ti, ci >= 0 ? jt_juego(ci)->anio : 0, li >= 0, m);
        if (m->fisico) { char fz[16], pz[32]; jt_fecha_txt(m->compra, fz, sizeof fz); jt_precio_txt(m->precio, pz, sizeof pz);
                         cat(o, "  En f\303\255sico", (int)max); if (fz[0]) { cat(o, ", comprado el ", (int)max); cat(o, fz, (int)max); } if (pz[0]) { cat(o, " por ", (int)max); cat(o, pz, (int)max); } cat(o, ".\n", (int)max); }
        else cat(o, "  Ya no est\303\241 en tu colecci\303\263n en f\303\255sico.\n", (int)max);
        return 1;
    }
    int q = (r = palabra(args, "nota")) ? 1 : (r = palabra(args, "favorito")) ? 2 : (r = palabra(args, "estado")) ? 3 : (r = palabra(args, "apunta")) ? 4 : 0;
    if (!q) return 0;
    /* el ultimo dato va al final ("nota sonic 2 9": el 9), o detras de los dos puntos en "apunta" */
    char juego[120], dato[JT_NOTAS_MAX]; cpy(juego, r, sizeof juego); dato[0] = 0;
    if (q == 4) { char *dp = juego; while (*dp && *dp != ':') dp++; if (*dp) { cpy(dato, salta(dp + 1), sizeof dato); *dp = 0; } }
    else if (q != 2) { int k = (int)sl(juego); while (k && juego[k - 1] == ' ') juego[--k] = 0; while (k && juego[k - 1] != ' ') k--; cpy(dato, juego + k, sizeof dato); if (k) juego[k - 1] = 0; else juego[0] = 0; }
    { int k = (int)sl(juego); while (k && juego[k - 1] == ' ') juego[--k] = 0; }
    static const char *const U[5] = { "", "Uso: megadrive nota <juego> <1-10|quita>\n", "Uso: megadrive favorito <juego>\n",
        "Uso: megadrive estado <juego> pendiente|jugando|terminado|completado|abandonado|nada\n", "Uso: megadrive apunta <juego>: <texto>\n" };
    if (!juego[0] || (q != 2 && !dato[0])) { cat(o, U[q], (int)max); return 1; }
    int c, ci, li; char clave[JT_CLAVE_MAX], ti[96];
    if (!jto_resuelve(juego, &c, &ci, &li, clave, ti, sizeof ti)) { cat(o, "No encuentro ese juego en la Juegoteca (prueba con megadrive busca).\n", (int)max); return 1; }
    jt_carga();
    struct jt_mio *m = jt_mio(clave, 1);
    if (!m) { cat(o, "Tu colecci\303\263n est\303\241 llena.\n", (int)max); return 1; }
    if (q == 1) {
        if (palabra(dato, "quita") || palabra(dato, "nada")) m->nota = JT_SIN_NOTA;
        else { int v = 0, d = 0; for (const char *p = dato; *p >= '0' && *p <= '9' && d < 3; p++, d++) v = v * 10 + (*p - '0');
               if (!d || v < 1 || v > 10) { cat(o, U[1], (int)max); return 1; }
               m->nota = (uint8_t)v; }
    } else if (q == 2) m->fav = !m->fav;
    else if (q == 3) {
        static const char *const E[JE_N] = { "nada", "pendiente", "jugando", "terminado", "completado", "abandonado" };
        int e = -1; for (int k = 0; k < JE_N; k++) if (palabra(dato, E[k])) e = k;
        if (e < 0) { cat(o, U[3], (int)max); return 1; }
        m->estado = (uint8_t)e;
    } else {
        uint32_t n = sl(m->notas);
        if (n && n + 1 < sizeof m->notas) cat(m->notas, "\n", sizeof m->notas);
        cat(m->notas, dato, sizeof m->notas);
        if (g_notas_de == m) tf_set(&g_tfnot, m->notas);
    }
    jt_col_marca(); jt_guarda(); g_it_hecho = 0; ++g_ver;
    jto_linea(o, max, c, ti, ci >= 0 ? jt_juego(ci)->anio : 0, li >= 0, m);
    if (q == 4) { cat(o, "  Notas: ", (int)max); cat(o, m->notas, (int)max); cat(o, "\n", (int)max); }
    return 1;
}

/* ---------------------------------------------------------------- SOMA_702_JUEGOTECA_PULIDA: teclado, raton y movimiento */
/* SOMA_747_GUIA: la casilla de cada juego en la rejilla (los que no tienes empiezan fila) y al reves */
static int slot_de(int i) { return g_sep >= 0 && i >= g_sep ? g_sep_pad + (i - g_sep) : i; }
static int item_de_slot(int s) { if (g_sep < 0 || s < g_sep) return s; if (s < g_sep_pad) return g_sep - 1; return g_sep + (s - g_sep_pad); }
static void cur_a_la_vista(void)
{
    int f = slot_de(g_cur) / (g_cols > 0 ? g_cols : 1), y0 = f * g_fila_h + (g_sep >= 0 && g_cur >= g_sep ? g_sep_h : 0), y1 = y0 + g_fila_h;
    if (y0 < g_scroll) g_scroll = y0;
    if (y1 > g_scroll + g_rejilla_h) g_scroll = y1 - g_rejilla_h + 8;
    if (g_scroll > g_scroll_tope) g_scroll = g_scroll_tope;
    if (g_scroll < 0) g_scroll = 0;
}
/* en la cuadricula: flechas, Intro (ficha), Espacio (jugar), y escribir busca */
static int jt_tecla(int c)
{
    if (!g_nit && c != '/' && !(c > ' ' && c < 127) && c < 0x80) return 0;
    int k = g_cur_vis ? g_cur : -1;
    if (barra_tecla(BARRA_REJILLA, c, 0)) return 1;                      /* SOMA_1252 */
    switch (c) {
    case 2: k = k < 0 ? 0 : k - 1; break;
    case 6: k = k < 0 ? 0 : k + 1; break;
    case 16: k = k < 0 ? 0 : slot_de(k) - g_cols < 0 ? 0 : item_de_slot(slot_de(k) - g_cols); break;   /* SOMA_747 */
    case 14: k = k < 0 ? 0 : item_de_slot(slot_de(k) + g_cols); break;
    case 13: if (k >= 0) jt_accion(A_JT_ITEM0 + k); return 1;
    case ' ': if (k >= 0 && (g_it[k].lib >= 0 || (g_it[k].cat >= 0 && jt_juego(g_it[k].cat)->libre >= 0))) jt_accion(A_JT_PLAY0 + k); return 1;   /* SOMA_727: y descargar un libre */
    case '/': g_foco = 2; return 1;
    default:
        if ((c > ' ' && c < 127) || c >= 0x80) {                         /* escribir es buscar */
            g_foco = 2; (void)tf_key(&g_tfbus, (char)c, 0, 0); g_it_hecho = 0; g_scroll = g_scroll_v = 0; g_cur = 0; g_cur_vis = 0;
            return 1;
        }
        return 0;
    }
    if (k < 0) k = 0;
    if (k >= g_nit) k = g_nit - 1;
    g_cur = k; g_cur_vis = 1; cur_a_la_vista();
    return 1;
}
/* en la ficha: flechas (anterior y siguiente), Intro (jugar), F (favorito), 1-9 y 0 (la nota) */
static int jt_tecla_ficha(int c)
{
    if (c == 2) { jt_accion(A_JT_ANT); return 1; }
    if (c == 6) { jt_accion(A_JT_SIG); return 1; }
    if (c == 13) { jt_accion(A_JT_JUGAR); return 1; }
    if (barra_tecla(BARRA_FICHA, c, 60)) return 1;                      /* SOMA_1252 */
    if (c == 'f' || c == 'F') { jt_accion(A_JT_FAV); return 1; }
    if (c >= '0' && c <= '9') { jt_accion(A_JT_NOTA0 + (c == '0' ? 10 : c - '0')); return 1; }
    return 0;
}
/* el raton sobre la cuadricula: 1 si cambia la tarjeta que hay debajo (para pintarla levantada) */
static int jt_raton(int mx, int my)
{
    static int ant = -2;
    int s = -1;
    for (int i = g_nh - 1; i >= 0; i--) {
        struct hit *h = &g_hit[i];
        if (h->tipo == H_BOTON && h->val >= A_JT_ITEM0 && h->val < A_JT_ITEM0 + JT_ITEMS_MAX && mx >= h->x && mx < h->x + h->w && my >= h->y && my < h->y + h->h) { s = h->val; break; }
    }
    g_raton_x = mx; g_raton_y = my;
    if (s == ant) return 0;
    ant = s;
    return 1;
}
/* cada tick: el desplazamiento se acerca a su destino (un tercio de lo que falta cada vez) */
static int jt_anima(void)
{
    if (g_modo != MO_BIBLIO || g_scroll_v == g_scroll) return 0;
    int d = g_scroll - g_scroll_v, p = d / 3;
    if (!p) p = d > 0 ? 1 : -1;
    if (d > 2 || d < -2) g_scroll_v += p; else g_scroll_v = g_scroll;
    return 1;
}

/* SOMA_732_DESCRIPCION: editar, guardar, cancelar y restaurar la descripcion del juego de la ficha */
static void desc_accion(int a)
{
    if (g_sel < 0 || g_sel >= g_nit) return;
    const struct jt_item *t = &g_it[g_sel];
    if (a == A_JT_DESC_EDITA) {
        const char *tuya = desc_de(t->clave);
        char rs[600]; const char *base = tuya;
        if (!base && t->cat >= 0) { const struct jt_juego *j = jt_juego(t->cat); if (j->sinopsis[0]) base = j->sinopsis; else { jt_resumen(j, rs, sizeof rs); base = rs; } }
        tf_set(&g_tfdesc, base ? base : "");
        g_desc_edita = g_sel; g_foco = 5;
        return;
    }
    if (a == A_JT_DESC_CANCELA) { g_desc_edita = -1; if (g_foco == 5) g_foco = 0; return; }
    if (a == A_JT_DESC_GUARDA || a == A_JT_DESC_RESTAURA) {
        const char *txt = a == A_JT_DESC_GUARDA ? g_desc_buf : 0;
        int vacia = 1; for (const char *c = txt; c && *c; c++) if (*c != ' ' && *c != '\n') vacia = 0;
        if (desc_pon(t->clave, vacia ? 0 : txt)) { avisa_t("No se pudo guardar la descripci\303\263n.", 1); return; }
        g_desc_edita = -1; if (g_foco == 5) g_foco = 0;
        avisa(a == A_JT_DESC_RESTAURA || vacia ? "Vuelve la descripci\303\263n del cat\303\241logo." : "Descripci\303\263n guardada.");
    }
}

/* ---------------------------------------------------------------- SOMA_853_DUPLICADOS: tu coleccion, sin ROM repetidas */
/* Dos ROM son del mismo juego si son de la misma consola y son la misma ficha del catalogo o, si no estan en el, tienen el mismo titulo
 * normalizado (sin las etiquetas de region, version...). Los discos, caras y partes ("(Disc 2)", "(Side B)") cuentan como distintos.
 * De cada juego se queda la mejor (jt_rom_puntos: volcado bueno, Espana o Europa, sin hacks; a igualdad, la mas grande y la de Mi
 * unidad) y la persona puede elegir otra. Quitar: las de Mi unidad van a la Papelera; las de un pendrive se borran (se avisa antes);
 * las de medios de solo lectura se quedan. Las partidas guardadas no se tocan. */
static int32_t g_dup_ord[LIB_MAX];                                       /* indices de g_lib, agrupados */
static int32_t g_dup_ini[LIB_MAX / 2 + 1], g_dup_queda[LIB_MAX / 2];     /* donde empieza cada grupo y la que se queda */
static uint32_t g_dup_h[LIB_MAX];
static int g_dup_ng, g_dup_sobran, g_dup_hecho, g_col_confirma, g_col_volver = MO_BIBLIO;
/* SOMA_855_DUPLICADOS_FLUIDOS: quitar va en un hilo (miles de ROM en un pendrive eran minutos con la ventana parada: el sistema la
 * cerraba a los 10 s). El hilo solo mueve o borra archivos de una lista copiada; la lista de juegos se rehace en la ventana al acabar */
struct col_q { int32_t lib; uint8_t fuera, pap; char ruta[220]; };
static struct col_q *g_col_q; static int g_col_qn;
static volatile int g_col_quita_fase, g_col_q_hecho, g_col_q_cancela;   /* fase: 0 nada, 1 en el hilo, 3 acabo (falta rehacer la lista) */
static int g_col_alto, g_col_barra_h, g_col_quita_y;                    /* g_col_quita_y: donde va el boton Quitar, en la pagina */                                    /* el alto de la lista visible y el del tirador (pruebas) */
static char g_col_msg[200];
static void dup_tag(const char *n, char *o, uint32_t cap)                /* "(disc 2)" y parecidos, en minusculas */
{
    static const char *const T[] = { "(disc", "(disk", "(side", "(cd ", "(tape", "(part", "(cara", "(disco", 0 };
    o[0] = 0;
    for (const char *s = n; *s; s++) {
        if (*s != '(') continue;
        for (int k = 0; T[k]; k++) {
            uint32_t i = 0; while (T[k][i] && baja(s[i]) == T[k][i]) i++;
            if (T[k][i]) continue;
            uint32_t j = 0; while (s[j] && s[j] != ')' && j + 2 < cap) { o[j] = (char)baja(s[j]); j++; } o[j] = 0; return;
        }
    }
}
static void dup_clave(int i, char *k, uint32_t cap)
{
    const struct juego *g = &g_lib[i]; char t[40];
    if (g->cat >= 0) { k[0] = '#'; k[1] = 0; num(k, (int)cap, g->jt); cat(k, ":", (int)cap); num(k, (int)cap, g->cat); }
    else jt_clave(g->jt, g->nombre, k, cap);
    const char *base = g->ruta; for (const char *s = g->ruta; *s; s++) if (*s == '/') base = s + 1;
    dup_tag(base, t, sizeof t); if (t[0]) { cat(k, "|", (int)cap); cat(k, t, (int)cap); }
}
static int dup_mejor(int a, int b)                                         /* 1 si a es mejor que b */
{
    const char *na = g_lib[a].ruta, *nb = g_lib[b].ruta;
    for (const char *s = g_lib[a].ruta; *s; s++) if (*s == '/') na = s + 1;
    for (const char *s = g_lib[b].ruta; *s; s++) if (*s == '/') nb = s + 1;
    int pa = jt_rom_puntos(na), pb = jt_rom_puntos(nb);
    if (pa != pb) return pa > pb;
    if (g_lib[a].tam != g_lib[b].tam) return g_lib[a].tam > g_lib[b].tam;
    int ua = empieza_por(g_lib[a].ruta, "/usuario/"), ub = empieza_por(g_lib[b].ruta, "/usuario/");
    if (ua != ub) return ua;
    return a < b;
}
static int dup_antes(int a, int b)                                       /* SOMA_855: >0 si el grupo a va despues que el b */
{
    const char *x = g_lib[g_dup_queda[a]].ruta, *y = g_lib[g_dup_queda[b]].ruta;
    for (const char *s = x; *s; s++) if (*s == '/') x = s + 1;
    for (const char *s = y; *s; s++) if (*s == '/') y = s + 1;
    while (*x && baja(*x) == baja(*y)) { x++; y++; }
    int d = (int)baja(*x) - (int)baja(*y);
    return d ? d : a - b;
}
static void dup_calcula(void)
{
    g_dup_ng = g_dup_sobran = 0; g_dup_hecho = 1;
    int n = 0; char k[JT_CLAVE_MAX + 48];
    for (int i = 0; i < g_nlib; i++) {
        if (g_lib[i].jt < 0) continue;
        dup_clave(i, k, sizeof k); g_dup_h[i] = lib_hash(k); g_dup_ord[n++] = i;
    }
    for (int gap = n / 2; gap > 0; gap /= 2)                               /* por la huella de su clave (Shell) */
        for (int i = gap; i < n; i++) { int32_t v = g_dup_ord[i]; int j = i; while (j >= gap && (g_dup_h[g_dup_ord[j - gap]] > g_dup_h[v] || (g_dup_h[g_dup_ord[j - gap]] == g_dup_h[v] && g_dup_ord[j - gap] > v))) { g_dup_ord[j] = g_dup_ord[j - gap]; j -= gap; } g_dup_ord[j] = v; }
    /* los de la misma huella pueden ser de claves distintas (choque): se agrupan comparando la clave; un grupo con una sola, fuera */
    static int32_t tmp[LIB_MAX]; int w = 0;
    for (int i = 0; i < n; ) {
        int j = i; while (j < n && g_dup_h[g_dup_ord[j]] == g_dup_h[g_dup_ord[i]]) j++;
        for (int a = i; a < j; a++) {
            if (g_dup_ord[a] < 0) continue;
            char ka[JT_CLAVE_MAX + 48]; dup_clave(g_dup_ord[a], ka, sizeof ka);
            int ini = w, mejor = g_dup_ord[a]; tmp[w++] = g_dup_ord[a];
            for (int b = a + 1; b < j; b++) {
                if (g_dup_ord[b] < 0) continue;
                dup_clave(g_dup_ord[b], k, sizeof k);
                if (!iguales(k, ka)) continue;
                tmp[w++] = g_dup_ord[b]; if (dup_mejor(g_dup_ord[b], mejor)) mejor = g_dup_ord[b]; g_dup_ord[b] = -1;
            }
            g_dup_ord[a] = -1;
            if (w - ini < 2) { w = ini; continue; }
            g_dup_ini[g_dup_ng] = ini; g_dup_queda[g_dup_ng] = mejor; g_dup_ng++; g_dup_sobran += w - ini - 1;
        }
        i = j;
    }
    for (int i = 0; i < w; i++) g_dup_ord[i] = tmp[i];
    g_dup_ini[g_dup_ng] = w;
    /* SOMA_855_DUPLICADOS_FLUIDOS: los grupos, por orden alfabetico (antes, por la huella: parecian desordenados) */
    if (g_dup_ng > 1) {
        static int32_t gi[LIB_MAX / 2], ini2[LIB_MAX / 2 + 1], queda2[LIB_MAX / 2];
        for (int g = 0; g < g_dup_ng; g++) gi[g] = g;
        for (int gap = g_dup_ng / 2; gap > 0; gap /= 2)
            for (int i = gap; i < g_dup_ng; i++) { int32_t v = gi[i]; int j = i; while (j >= gap && dup_antes(gi[j - gap], v) > 0) { gi[j] = gi[j - gap]; j -= gap; } gi[j] = v; }
        int k = 0;
        for (int n = 0; n < g_dup_ng; n++) { int g = gi[n]; ini2[n] = k; queda2[n] = g_dup_queda[g]; for (int i = g_dup_ini[g]; i < g_dup_ini[g + 1]; i++) tmp[k++] = g_dup_ord[i]; }
        for (int i = 0; i < k; i++) g_dup_ord[i] = tmp[i];
        for (int n = 0; n < g_dup_ng; n++) { g_dup_ini[n] = ini2[n]; g_dup_queda[n] = queda2[n]; }
        g_dup_ini[g_dup_ng] = k;
    }
}
static int dup_grupo_de(int lib)
{
    for (int g = 0; g < g_dup_ng; g++) for (int i = g_dup_ini[g]; i < g_dup_ini[g + 1]; i++) if (g_dup_ord[i] == lib) return g;
    return -1;
}
/* quita las que no se quedan. SOMA_855_DUPLICADOS_FLUIDOS: en tres pasos. col_q_prepara (en la ventana) copia la lista de las que
 * sobran; col_q_trabaja (en un hilo; en la orden y en las pruebas, en el momento) mueve a la Papelera las de Mi unidad y borra las
 * de los pendrives, una a una y pudiendo cancelar; col_q_acaba (en la ventana) saca de la lista las que ya no estan y la guarda */
static int col_q_prepara(void)
{
    if (g_col_q) { kfree(g_col_q); g_col_q = 0; }
    g_col_qn = 0; g_col_q_hecho = 0; g_col_q_cancela = 0;
    if (!g_dup_sobran) return 0;
    g_col_q = (struct col_q *)kmalloc((uint32_t)g_dup_sobran * (uint32_t)sizeof *g_col_q);
    if (!g_col_q) return -1;
    for (int g = 0; g < g_dup_ng; g++)
        for (int i = g_dup_ini[g]; i < g_dup_ini[g + 1] && g_col_qn < g_dup_sobran; i++) {
            int l = g_dup_ord[i]; if (l == g_dup_queda[g]) continue;
            struct col_q *q = &g_col_q[g_col_qn++]; q->lib = l; q->fuera = q->pap = 0; cpy(q->ruta, g_lib[l].ruta, sizeof q->ruta);
        }
    return g_col_qn;
}
static void col_q_trabaja(void)
{
    for (int i = 0; i < g_col_qn && !g_col_q_cancela; i++) {
        struct col_q *q = &g_col_q[i]; char m[160]; m[0] = 0;
        if (pap_admite(q->ruta) && pap_mueve(q->ruta, m, sizeof m) == 0) { q->fuera = 1; q->pap = 1; }
        else if (vfs_unid_borrar_rec(q->ruta) == 0 && tam_archivo(q->ruta) < 0) q->fuera = 1;
        __atomic_store_n(&g_col_q_hecho, i + 1, __ATOMIC_RELEASE);
#ifndef WEB_HOST_TEST
        if ((i & 7) == 7) thread_sleep(1);                               /* un respiro para el resto del sistema */
#endif
    }
}
static int col_q_acaba(int *pap, int *mal)
{
    *pap = *mal = 0; int quitadas = 0;
    static uint8_t fuera[LIB_MAX];
    for (int i = 0; i < g_nlib; i++) fuera[i] = 0;
    for (int i = 0; i < g_col_qn; i++) {
        const struct col_q *q = &g_col_q[i];
        if (i >= g_col_q_hecho) continue;                               /* cancelado antes de llegar: se queda */
        if (!q->fuera) { (*mal)++; continue; }
        quitadas++; if (q->pap) (*pap)++;
        if (q->lib >= 0 && q->lib < g_nlib && iguales(g_lib[q->lib].ruta, q->ruta)) fuera[q->lib] = 1;   /* la lista no cambio mientras */
        else for (int l = 0; l < g_nlib; l++) if (iguales(g_lib[l].ruta, q->ruta)) { fuera[l] = 1; break; }
    }
    int w = 0;
    for (int i = 0; i < g_nlib; i++) if (!fuera[i]) { if (w != i) g_lib[w] = g_lib[i]; w++; }
    g_nlib = w;
    if (quitadas) lib_lista_guarda();
    if (g_col_q) { kfree(g_col_q); g_col_q = 0; }
    g_col_qn = 0;
    g_it_hecho = 0; g_sel = g_cur = 0; dup_calcula(); ++g_ver;
    return quitadas;
}
static int dup_quita(int *pap, int *mal)                                 /* todo de una vez (la orden) */
{
    *pap = *mal = 0;
    if (col_q_prepara() <= 0) return 0;
    g_col_quita_fase = 1; col_q_trabaja(); g_col_quita_fase = 0;
    return col_q_acaba(pap, mal);
}
static void col_msg_quitadas(int n, int pap, int mal)
{
    g_col_msg[0] = 0; num(g_col_msg, sizeof g_col_msg, n); cat(g_col_msg, n == 1 ? " ROM quitada" : " ROM quitadas", sizeof g_col_msg);
    if (pap) { cat(g_col_msg, " (", sizeof g_col_msg); num(g_col_msg, sizeof g_col_msg, pap); cat(g_col_msg, " en la Papelera)", sizeof g_col_msg); }
    if (mal) { cat(g_col_msg, "; ", sizeof g_col_msg); num(g_col_msg, sizeof g_col_msg, mal); cat(g_col_msg, " no se pudieron quitar (medio de solo lectura)", sizeof g_col_msg); }
    if (g_col_q_cancela) cat(g_col_msg, "; cancelado: el resto se queda", sizeof g_col_msg);
    cat(g_col_msg, ".", sizeof g_col_msg);
}
#ifndef WEB_HOST_TEST
static void col_q_hilo(void *a) { (void)a; col_q_trabaja(); __atomic_store_n(&g_col_quita_fase, 3, __ATOMIC_RELEASE); }
#endif
/* en cada tick: si el hilo acabo, se rehace la lista; mientras, se repinta el progreso */
static int col_tick(void)
{
    int f = __atomic_load_n(&g_col_quita_fase, __ATOMIC_ACQUIRE);
    if (f == 3) { int pap, mal, n = col_q_acaba(&pap, &mal); g_col_quita_fase = 0; col_msg_quitadas(n, pap, mal); avisa(g_col_msg); g_col_q_cancela = 0; return 1; }
    if (f == 1) { static int ant = -1; if (g_col_q_hecho != ant) { ant = g_col_q_hecho; return 1; } }
    return 0;
}
static void col_quita_empieza(void)
{
    if (g_col_quita_fase || lib_buscando()) return;
    int n = col_q_prepara();
    if (n <= 0) { if (n < 0) avisa_t("No hay memoria para la lista.", 1); return; }
    g_col_quita_fase = 1; g_col_msg[0] = 0;
#ifdef WEB_HOST_TEST
    col_q_trabaja(); g_col_quita_fase = 3; (void)col_tick();             /* en las pruebas, en el momento */
#else
    if (!thread_create("juegoteca-quita", col_q_hilo, 0)) { g_col_quita_fase = 0; int pap = 0, mal = 0; col_q_trabaja(); col_msg_quitadas(col_q_acaba(&pap, &mal), pap, mal); }
#endif
}
/* las teclas de la pagina: flechas, RePag, AvPag, Inicio y Fin desplazan la lista */
static int col_tecla(int c)
{
    int pag = g_col_alto > 80 ? g_col_alto - 60 : 300;
    switch (c) {
    case 16: g_col_scroll -= 40; return 1;
    case 14: g_col_scroll += 40; return 1;
    case 28: g_col_scroll -= pag; return 1;
    case 29: case ' ': g_col_scroll += pag; return 1;
    case 1: g_col_scroll = 0; return 1;
    case 5: g_col_scroll = 1 << 29; return 1;                            /* (al pintar se deja en el final) */
    default: return 0;
    }
}
static void col_accion(int a)
{
    if (a >= A_COL_DUP0 && a < A_COL_DUP0 + LIB_MAX) {                    /* esta es la que se queda */
        if (g_col_quita_fase) return;                                    /* SOMA_855: quitando, no se cambia */
        int l = a - A_COL_DUP0, g = dup_grupo_de(l); if (g >= 0) g_dup_queda[g] = l; g_col_confirma = 0; return;
    }
    if (a >= A_EX_OP0 && a <= A_EX_MIRA) { ex_accion(a); return; }      /* SOMA_854_JUEGOTECA_EXPORTA */
    switch (a) {
    case A_COL_ABRE: g_col_volver = g_modo == MO_COLECCION ? MO_BIBLIO : g_modo; g_modo = MO_COLECCION; g_col_scroll = 0; g_col_confirma = 0; g_col_msg[0] = 0; dup_calcula(); ex_abre_pagina(); break;
    case A_COL_QUITA: if (g_dup_sobran && !lib_buscando() && !g_col_quita_fase) { g_col_confirma = 1; if (g_col_scroll > g_col_quita_y) g_col_scroll = g_col_quita_y; } break;   /* SOMA_855: y se ve la pregunta */
    case A_COL_NO: g_col_confirma = 0; break;
    case A_COL_SI: g_col_confirma = 0; col_quita_empieza(); break;       /* SOMA_855: en un hilo */
    case A_COL_CANCELA: if (g_col_quita_fase == 1) g_col_q_cancela = 1; break;
    case A_JT_VOLVER: if (g_col_quita_fase) { g_col_q_cancela = 1; }     /* SOMA_855: salir cancela (lo ya quitado, quitado) */
        g_modo = g_col_volver == MO_COLECCION ? MO_BIBLIO : g_col_volver; g_col_confirma = 0; g_it_hecho = 0; break;
    default: break;
    }
}
static void tam_txt(uint32_t b, char *o, int cap)
{
    o[0] = 0;
    if (b >= (1u << 20)) { num(o, cap, b >> 20); cat(o, ",", cap); num(o, cap, ((b & 0xFFFFFu) * 10u) >> 20); cat(o, " MB", cap); }
    else { num(o, cap, (b + 1023) >> 10); cat(o, " KB", cap); }
}
static void pinta_coleccion(int x, int y, int w, int h)
{
    if (!g_dup_hecho) dup_calcula();
    fb_gradient_v(x, y, w, h, 0x00141B2Bu, 0x00090C12u);
    int cx = x + 40, cw = w - 80, yy = y + 18;
    if (cw > 960) { cx = x + (w - 960) / 2; cw = 960; }
    ibtn(cx, yy, 0, I_ATRAS, "Volver", "Volver (Esc)", 0, A_JT_VOLVER, 0); yy += 46;
    /* SOMA_855_DUPLICADOS_FLUIDOS: se desplaza la pagina entera (antes solo la lista, en el hueco que dejaba lo de arriba: en una
     * ventana baja no quedaba sitio y no se podia bajar) */
    static int total_ant; int top = yy, alto = y + h - 8 - top;
    { int tp = total_ant - alto; if (tp < 0) tp = 0; if (g_col_scroll > tp) g_col_scroll = tp; if (g_col_scroll < 0) g_col_scroll = 0; }
    g_col_alto = alto;
    struct recorte rc_ = clip_mete(x, top, w, alto);
    yy = top + 6 - g_col_scroll;
    tx(cx, yy, 40, "Tu colecci\303\263n", 28, 0x00FFFFFFu, WF_BOLD); yy += 44;
    yy += pinta_exporta(cx, yy, cw);                                     /* SOMA_854_JUEGOTECA_EXPORTA */
    tx(cx, yy, 20, "ROM REPETIDAS", 10, K_ACC2, WF_BOLD); yy += 26;
    if (lib_buscando()) { yy += parrafo(cx, yy, cw, "Est\303\241 buscando ROM: espera a que acabe para ver las repetidas.", 14, K_DIM, 3) + 10; }
    else if (!g_dup_ng) {
        yy += parrafo(cx, yy, cw, g_nlib ? "No hay ROM repetidas: cada juego est\303\241 una sola vez." : "A\303\272n no tienes ROM en la Juegoteca (bot\303\263n Buscar).", 14, K_DIM, 3) + 10;
        if (g_col_msg[0]) yy += parrafo(cx, yy, cw, g_col_msg, 13, 0x0086EFACu, 3) + 10;
    } else {
        char l[200]; l[0] = 0; num(l, sizeof l, g_dup_ng); cat(l, g_dup_ng == 1 ? " juego tiene" : " juegos tienen", sizeof l); cat(l, " m\303\241s de una ROM. De cada uno se queda la marcada en verde (volcado bueno, Espa\303\261a o Europa, sin hacks); pulsa otra para quedarte con esa.", sizeof l);
        yy += parrafo(cx, yy, cw, l, 14, 0x00E5EAF2u, 4) + 12;
        g_col_quita_y = yy - (top + 6 - g_col_scroll);
        if (g_col_quita_fase) {                                          /* SOMA_855: quitando */
            int bh = 86, hh = g_col_q_hecho, nn = g_col_qn ? g_col_qn : 1; fb_fill_rrect_aa(cx, yy, cw, bh, 10, 0xFF1A2335u);
            char q[160]; q[0] = 0; cat(q, "Quitando ", sizeof q); num(q, sizeof q, hh); cat(q, " de ", sizeof q); num(q, sizeof q, g_col_qn); cat(q, " ROM\342\200\246", sizeof q);
            tx(cx + 16, yy + 8, 26, q, 15, 0x00FFFFFFu, WF_BOLD);
            int pw = cw - 32 - 140; fb_fill_rrect_aa(cx + 16, yy + 46, pw, 10, 5, 0xFF2A3446u);
            { int f = (int)((int64_t)pw * hh / nn); if (f > 10) fb_fill_rrect_aa(cx + 16, yy + 46, f, 10, 5, 0xFF22C55Eu); }
            ibtn(cx + cw - 16 - 124, yy + 36, 124, I_CERRAR, "Cancelar", "Parar (las ya quitadas, quitadas)", 0, A_COL_CANCELA, 0);
            yy += bh + 14;
        } else if (g_col_confirma) {
            int bh = 118; fb_fill_rrect_aa(cx, yy, cw, bh, 10, 0xFF3A1216u);
            char q[220]; q[0] = 0; cat(q, "\302\277Quitar ", sizeof q); num(q, sizeof q, g_dup_sobran); cat(q, g_dup_sobran == 1 ? " ROM?" : " ROM?", sizeof q);
            tx(cx + 16, yy + 10, 26, q, 16, 0x00FFFFFFu, WF_BOLD);
            parrafo(cx + 16, yy + 40, cw - 32, "Las de Mi unidad van a la Papelera (se pueden recuperar); las de un pendrive se borran para siempre. Tus partidas guardadas no se tocan.", 12, 0x00FCA5A5u, 3);
            ibtn(cx + 16, yy + bh - 40, 0, I_CERRAR, "S\303\255, quitar", "Quitar las ROM repetidas", 0, A_COL_SI, 0x00FCA5A5u);
            ibtn(cx + 180, yy + bh - 40, 0, I_ATRAS, "Cancelar", "No quitar nada", 0, A_COL_NO, 0);
            yy += bh + 14;
        } else {
            char b[60]; b[0] = 0; cat(b, "Quitar ", sizeof b); num(b, sizeof b, g_dup_sobran); cat(b, " ROM repetidas", sizeof b);
            ibtn(cx, yy, 0, I_CERRAR, b, "Quitar las que no se quedan (antes se pregunta)", 0, A_COL_QUITA, 0x00FCA5A5u); yy += 44;
        }
        if (g_col_msg[0]) yy += parrafo(cx, yy, cw, g_col_msg, 13, 0x0086EFACu, 3) + 10;
        for (int g = 0; g < g_dup_ng; g++) {
            int ng = g_dup_ini[g + 1] - g_dup_ini[g], gh = 30 + ng * 30 + 10;
            if (yy + gh >= top && yy < top + alto) {
                int l0 = g_dup_queda[g]; char t[120], tmp[96];
                if (g_lib[l0].cat >= 0) cpy(t, jt_juego(g_lib[l0].cat)->titulo, sizeof t); else { limpia_nombre(g_lib[l0].nombre, tmp, sizeof tmp); cpy(t, tmp, sizeof t); }
                const struct jt_ficha_consola *fc = jt_consola(g_lib[l0].jt); if (fc) { cat(t, "  \302\267  ", sizeof t); cat(t, fc->nombre, sizeof t); }
                fb_fill_rrect_aa(cx, yy, cw, gh - 6, 8, 0x66000000u);
                tx_corto(cx + 14, yy + 4, cw - 28, 24, t, 13, 0x00FFFFFFu, WF_BOLD);
                for (int i = 0; i < ng; i++) {
                    int l = g_dup_ord[g_dup_ini[g] + i], ry = yy + 30 + i * 30, sel = l == g_dup_queda[g];
                    if (sel) fb_fill_circle(cx + 24, ry + 14, 6, 0x0022C55Eu); else { fb_fill_circle(cx + 24, ry + 14, 6, 0x00445066u); fb_fill_circle(cx + 24, ry + 14, 4, 0x00141B2Bu); }
                    char sz[24]; tam_txt(g_lib[l].tam, sz, sizeof sz); int sw_ = tw(sz, 11, 0);
                    tx_corto(cx + 40, ry, cw - 70 - sw_, 28, g_lib[l].ruta, 12, sel ? 0x0086EFACu : K_TXT, sel ? WF_BOLD : 0);
                    txc(cx + cw - 16 - sw_, ry, sw_ + 2, 28, sz, 11, K_DIM, 0);
                    hit(cx + 8, ry, cw - 16, 28, H_BOTON, A_COL_DUP0 + l);
                    if (g_nh > 0) g_tip[g_nh - 1] = sel ? "Esta es la que se queda" : "Quedarse con esta";
                }
            }
            yy += gh;
        }
    }
    clip_saca(rc_);
    total_ant = yy + 12 - (top - g_col_scroll);
    if (g_dup_sobran && !g_col_confirma && !g_col_quita_fase && g_col_scroll > g_col_quita_y + 30) {   /* SOMA_855: Quitar, tambien arriba si no se ve */
        char b[60]; b[0] = 0; cat(b, "Quitar ", sizeof b); num(b, sizeof b, g_dup_sobran); cat(b, " ROM repetidas", sizeof b);
        ibtn(cx + 120, y + 18, 0, I_CERRAR, b, "Quitar las que no se quedan (antes se pregunta)", 0, A_COL_QUITA, 0x00FCA5A5u);
    }
    {   int tp = total_ant - alto; if (tp < 0) tp = 0;                       /* SOMA_855: la barra (se arrastra; fuera del tirador, una pagina) */
        if (g_col_scroll > tp) g_col_scroll = tp;
        barra_v(BARRA_COLECCION, cx + cw + 10 < x + w - 16 ? cx + cw + 10 : x + w - 16, top, alto, g_col_scroll, tp, total_ant, alto - 60);
        g_col_barra_h = tp > 0 ? g_barra[BARRA_COLECCION].bh : 0; }
}
/* "megadrive juegoteca duplicados" las lista; "... duplicados quita" quita las que no se quedan (sin preguntar: lo pide la orden) */
static int dup_orden(const char *r, char *o, uint32_t max)
{
    if (lib_buscando()) { cat(o, "Est\303\241 buscando ROM: espera a que acabe.\n", (int)max); return 1; }
    if (palabra(r, "quita") || palabra(r, "quitar") || palabra(r, "borra")) {
        int s = g_dup_sobran, pap, mal, n = s ? dup_quita(&pap, &mal) : (pap = mal = 0);
        if (!s) { cat(o, "No hay ROM repetidas.\n", (int)max); return 1; }
        num(o, (int)max, n); cat(o, n == 1 ? " ROM quitada" : " ROM quitadas", (int)max);
        if (pap) { cat(o, " (", (int)max); num(o, (int)max, pap); cat(o, " en la Papelera)", (int)max); }
        if (mal) { cat(o, "; ", (int)max); num(o, (int)max, mal); cat(o, " no se pudieron quitar", (int)max); }
        cat(o, ".\n", (int)max); return 1;
    }
    if (!g_dup_ng) { cat(o, "No hay ROM repetidas: cada juego est\303\241 una sola vez.\n", (int)max); return 1; }
    for (int g = 0; g < g_dup_ng && sl(o) + 300 < max; g++) {
        int l0 = g_dup_queda[g]; char tmp[96];
        cat(o, g_lib[l0].cat >= 0 ? jt_juego(g_lib[l0].cat)->titulo : (limpia_nombre(g_lib[l0].nombre, tmp, sizeof tmp), tmp), (int)max); cat(o, ":\n", (int)max);
        for (int i = g_dup_ini[g]; i < g_dup_ini[g + 1]; i++) { int l = g_dup_ord[i]; cat(o, l == l0 ? "  se queda  " : "  sobra     ", (int)max); cat(o, g_lib[l].ruta, (int)max); cat(o, "\n", (int)max); }
    }
    num(o, (int)max, g_dup_ng); cat(o, g_dup_ng == 1 ? " juego con ROM repetidas, " : " juegos con ROM repetidas, ", (int)max);
    num(o, (int)max, g_dup_sobran); cat(o, " de sobra. Para quitarlas: megadrive juegoteca duplicados quita (las de Mi unidad van a la Papelera).\n", (int)max);
    return 1;
}

