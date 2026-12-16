/* SOMA_854_JUEGOTECA_EXPORTA: tu Juegoteca en un .zip (incluido en md_app.c, despues de md_roms.inc).
 * Exportar: en la pagina "Tu coleccion" se elige que va dentro y donde (Mi unidad o un pendrive exFAT):
 *   - datos escritos (siempre se puede elegir solo esto): coleccion.txt (favoritos, nota, estado, minutos, ultima partida y tus
 *     notas) y descripciones.txt (las descripciones/sinopsis que escribiste);
 *   - ROM disponibles: roms.txt, la lista de las ROM que tienes (consola, juego, tamano y donde estan), sin los archivos;
 *   - formatos fisicos: fisico.txt (lo que tienes en cartucho, CD o caja, con fecha y precio de compra);
 *   - caratulas: caratulas/<consola>/<imagen> de los juegos de tu coleccion;
 *   - archivos de ROM: roms/<consola>/<rom>, las ROM mismas (si las tienes).
 *   Dentro va siempre juegoteca.txt ("SOMA-JUEGOTECA-EXPORTA 1" y lo que contiene). El archivo se llama Juegoteca.zip (o
 *   "Juegoteca (2).zip"...). Las ROM y las caratulas no se copian a una carpeta antes: el compresor las lee de donde estan.
 * Importar: la pagina lista los Juegoteca*.zip de Mi unidad y de los pendrives (y la orden acepta cualquier ruta). Se junta con lo
 * que hay, sin borrar nada: favorito si lo es en alguna, la nota y el estado que llegan, los minutos y la ultima partida mayores,
 * las notas de las dos; las descripciones que no tengas; lo fisico; las ROM y caratulas que lleve van a tu carpeta de ROM (las que
 * ya estan con ese nombre no se pisan) y entran en la Juegoteca; de roms.txt, las que esten en este equipo en la misma ruta.
 * Lo lento (comprimir, abrir y sacar) va en un hilo; preparar y juntar, en la ventana. Ordenes: megadrive juegoteca exporta
 * [datos] [lista] [fisico] [caratulas] [roms] [todo] [en <carpeta>] y megadrive juegoteca importa <archivo.zip>. */
enum { EX_DATOS = 1, EX_LISTA = 2, EX_FISICO = 4, EX_CARAT = 8, EX_ROMS = 16, EX_TODO = 31 };
#define EX_TMP_MAN   "/etc/juegoteca_exporta.txt"
#define EX_TMP_LISTA "/etc/juegoteca_exporta_roms.txt"
#define EX_TMP_DIR   "/usuario/.juegoteca_importa"
#define EX_CABECERA  "SOMA-JUEGOTECA-EXPORTA 1"
#define EX_DESTINOS  6
#define EX_ARCHIVOS  12
static int g_ex_sel = EX_DATOS, g_ex_usada;
static volatile int g_ex_fase;                 /* 0 nada; 1 en el hilo; 3 acabo el hilo (falta el final, en la ventana) */
static int g_ex_tipo, g_ex_res;                /* 1 exportar, 2 importar; lo que devolvio el hilo (<0 mal) */
static struct arc_prog g_ex_prog;
static char g_ex_msg[360], g_ex_err[240];
static int g_ex_msg_mal;
static char g_ex_salida[ARC_RUTA];             /* el .zip que se crea o el que se importa */
static const char **g_ex_f, **g_ex_d; static char *g_ex_pool; static int g_ex_n;
static struct arc_abierto g_ex_arc; static int g_ex_arc_ok;
static char g_ex_romdest[200], g_ex_cardest[220];
static int g_ex_cuenta[6];                     /* juegos, descripciones, fisicos, ROM en la lista, caratulas, archivos de ROM */
static uint64_t g_ex_bytes;
static int g_ex_ya;                            /* al importar: ROM del .zip que ya tenias (mismo nombre y tamano): no se copian */
static char g_ex_dest[EX_DESTINOS][56], g_ex_dest_nom[EX_DESTINOS][48]; static int g_ex_ndest;
static char g_ex_arch[EX_ARCHIVOS][200]; static int g_ex_narch;

static const char *ex_base(const char *r) { const char *b = r; for (const char *s = r; *s; s++) if (*s == '/') b = s + 1; return b; }
static int ex_ocupada(void) { return g_ex_fase != 0; }
static void ex_libera(void)
{
    if (g_ex_f) kfree((void *)g_ex_f);
    if (g_ex_d) kfree((void *)g_ex_d);
    if (g_ex_pool) kfree(g_ex_pool);
    g_ex_f = g_ex_d = 0; g_ex_pool = 0; g_ex_n = 0;
}
/* un archivo entero (los de texto: hasta 4 MB) */
static char *ex_lee(const char *r, uint32_t *n)
{
    *n = 0; int64_t t = tam_archivo(r);
    if (t < 0 || t > (4 << 20)) return 0;
    char *b = (char *)kmalloc((uint32_t)t + 1); if (!b) return 0;
    if (t && lee_arch(r, 0, (uint8_t *)b, (uint32_t)t) != 0) { kfree(b); return 0; }
    b[t] = 0; *n = (uint32_t)t; return b;
}

/* ---------------------------------------------------------------- exportar */
struct expool { const char **f, **d; char *p; uint32_t usado, cap; int n, max; uint32_t *tab, mask; };
static int ex_pon(struct expool *E, const char *fuente, const char *dentro)
{
    uint32_t a = sl(fuente) + 1, b = sl(dentro) + 1;
    if (E->n >= E->max || E->usado + a + b > E->cap) return -1;
    char *x = E->p + E->usado; cpy(x, fuente, a); E->usado += a;
    char *y = E->p + E->usado; cpy(y, dentro, b); E->usado += b;
    E->f[E->n] = x; E->d[E->n] = y; E->n++;
    return 0;
}
/* el nombre de dentro, sin repetir: "x.md", "x (2).md"... (por la huella; si dos chocan, la segunda cambia de nombre: no pasa nada) */
static int ex_nombre_libre(struct expool *E, char *nom, uint32_t cap)
{
    char base[240]; cpy(base, nom, sizeof base);
    for (int k = 2; k < 1000; k++) {
        uint32_t h = lib_hash(nom) | 1u, j = h & E->mask; int ya = 0;
        while (E->tab[j]) { if (E->tab[j] == h) { ya = 1; break; } j = (j + 1) & E->mask; }
        if (!ya) { E->tab[j] = h; return 0; }
        const char *pt = 0; for (const char *s = base; *s; s++) { if (*s == '/') pt = 0; else if (*s == '.') pt = s; }
        uint32_t lp = pt ? (uint32_t)(pt - base) : sl(base), i = 0;
        for (; i < lp && i + 1 < cap; i++) nom[i] = base[i];
        nom[i] = 0;
        cat(nom, " (", (int)cap); num(nom, (int)cap, k); cat(nom, ")", (int)cap); if (pt) cat(nom, pt, (int)cap);
    }
    return -1;
}
/* la consola y la ficha de una clave de la coleccion ("md:sonic the hedgehog"); -1 si no se sabe */
static int ex_clave_juego(const char *clave, int *ficha)
{
    *ficha = -1; const char *dp = clave; while (*dp && *dp != ':') dp++;
    if (!*dp) return -1;
    for (int c = 0; c < JT_N; c++) {
        const struct jt_ficha_consola *fc = jt_consola(c); if (!fc) continue;
        uint32_t n = sl(fc->clave);
        if (n == (uint32_t)(dp - clave) && empieza_por(clave, fc->clave)) { *ficha = jt_busca(c, dp + 1); return c; }
    }
    return -1;
}
static void ex_caratula(struct expool *E, uint8_t *visto, int k, int consola)
{
    if (k < 0 || k >= JTC_MAX || visto[k]) return;
    visto[k] = 1;
    const char *r = jtc_ruta(k);
    if (!r || tam_archivo(r) <= 0) return;
    const char *cd = jt_carpeta_rom(consola);
    char nom[240]; cpy(nom, "caratulas/", sizeof nom); cat(nom, cd ? cd : "otras", sizeof nom); cat(nom, "/", sizeof nom); cat(nom, ex_base(r), sizeof nom);
    if (ex_nombre_libre(E, nom, sizeof nom) || ex_pon(E, r, nom)) return;
    g_ex_cuenta[4]++;
}
/* prepara la lista de lo que va dentro (en la ventana: es solo recorrer listas) y escribe juegoteca.txt y roms.txt. 0 bien */
static int ex_prepara(int sel, const char *carpeta, char *err, uint32_t cap)
{
    err[0] = 0;
    if (!(sel & EX_TODO)) { cpy(err, "Elige al menos una cosa que exportar.", cap); return -1; }
    if (!carpeta || !arc_puede_escribir(carpeta)) { cpy(err, "Ah\303\255 no se puede escribir: elige Mi unidad o un pendrive con exFAT.", cap); return -1; }
    jt_carga(); lib_asegura(); jt_guarda(); desc_lee();
    for (int i = 0; i < 6; i++) g_ex_cuenta[i] = 0;
    g_ex_bytes = 0;
    ex_libera();
    int nmio = jt_mio_n(), max = 8 + ((sel & EX_ROMS) ? g_nlib : 0) + ((sel & EX_CARAT) ? g_nlib + nmio : 0);
    uint32_t pcap = (uint32_t)max * 480u + 1024u, mask = 64; while (mask < (uint32_t)max * 2u) mask <<= 1;
    g_ex_f = (const char **)kmalloc((uint32_t)max * sizeof(char *)); g_ex_d = (const char **)kmalloc((uint32_t)max * sizeof(char *));
    g_ex_pool = (char *)kmalloc(pcap);
    uint32_t *tab = (uint32_t *)kmalloc(mask * 4u);
    uint8_t *visto = (sel & EX_CARAT) ? (uint8_t *)kmalloc(JTC_MAX) : 0;
    if (!g_ex_f || !g_ex_d || !g_ex_pool || !tab || ((sel & EX_CARAT) && !visto)) {
        if (tab) kfree(tab);
        if (visto) kfree(visto);
        ex_libera(); cpy(err, "No hay memoria para preparar la lista.", cap); return -1;
    }
    for (uint32_t i = 0; i < mask; i++) tab[i] = 0;
    if (visto) for (int i = 0; i < JTC_MAX; i++) visto[i] = 0;
    struct expool E = { g_ex_f, g_ex_d, g_ex_pool, 0, pcap, 0, max, tab, mask - 1 };
    (void)ex_pon(&E, EX_TMP_MAN, "juegoteca.txt");
    if (sel & EX_DATOS) {
        if (tam_archivo(CONF_JT) > 0) { (void)ex_pon(&E, CONF_JT, "coleccion.txt"); g_ex_cuenta[0] = nmio; }
        if (g_ndesc && tam_archivo(DESC_CONF) > 0) { (void)ex_pon(&E, DESC_CONF, "descripciones.txt"); g_ex_cuenta[1] = g_ndesc; }
    }
    if (sel & EX_FISICO) {
        for (int i = 0; i < nmio; i++) if (jt_mio_i(i)->fisico) g_ex_cuenta[2]++;
        if (g_ex_cuenta[2] && tam_archivo(CONF_JT_FIS) > 0) (void)ex_pon(&E, CONF_JT_FIS, "fisico.txt");
    }
    int mal = 0;
    if ((sel & EX_LISTA) && g_nlib) {
        uint32_t lc = (uint32_t)g_nlib * 420u + 256u, k = 0; char *b = (char *)kmalloc(lc);
        if (!b) mal = 1;
        else {
            const char *cab = "# SOMA: las ROM de tu Juegoteca (consola, juego, tama\303\261o en bytes y d\303\263nde estaban)\n";
            cpy(b, cab, lc); k = sl(b);
            for (int i = 0; i < g_nlib && k + 420 < lc; i++) {
                const struct juego *g = &g_lib[i]; char l[420], t[96];
                const struct jt_ficha_consola *fc = g->jt >= 0 ? jt_consola(g->jt) : 0;
                if (g->cat >= 0) cpy(t, jt_juego(g->cat)->titulo, sizeof t); else limpia_nombre(g->nombre, t, sizeof t);
                for (char *z = t; *z; z++) if (*z == '\t' || *z == '\n') *z = ' ';
                l[0] = 0; cat(l, fc ? fc->clave : "x", sizeof l); cat(l, "\t", sizeof l); cat(l, t, sizeof l); cat(l, "\t", sizeof l);
                num(l, sizeof l, (int64_t)g->tam); cat(l, "\t", sizeof l); cat(l, g->ruta, sizeof l); cat(l, "\n", sizeof l);
                cpy(b + k, l, lc - k); k += sl(l); g_ex_cuenta[3]++;
            }
            if (vfs_write(EX_TMP_LISTA, b, k) < 0) mal = 1; else (void)ex_pon(&E, EX_TMP_LISTA, "roms.txt");
            kfree(b);
        }
    }
    if (sel & EX_CARAT) {
        for (int i = 0; i < g_nlib; i++) if (g_lib[i].jt >= 0) ex_caratula(&E, visto, jtc_busca(g_lib[i].jt, g_lib[i].cat, g_lib[i].ruta), g_lib[i].jt);
        for (int i = 0; i < nmio; i++) { int f, c = ex_clave_juego(jt_mio_i(i)->clave, &f); if (c >= 0 && f >= 0) ex_caratula(&E, visto, jtc_busca(c, f, 0), c); }
    }
    if (sel & EX_ROMS)
        for (int i = 0; i < g_nlib; i++) {
            int64_t t = tam_archivo(g_lib[i].ruta); if (t <= 0) continue;
            const char *cd = g_lib[i].jt >= 0 ? jt_carpeta_rom(g_lib[i].jt) : 0;
            char nom[240]; cpy(nom, "roms/", sizeof nom); cat(nom, cd ? cd : "otras", sizeof nom); cat(nom, "/", sizeof nom); cat(nom, ex_base(g_lib[i].ruta), sizeof nom);
            if (ex_nombre_libre(&E, nom, sizeof nom) || ex_pon(&E, g_lib[i].ruta, nom)) continue;
            g_ex_cuenta[5]++; g_ex_bytes += (uint64_t)t;
        }
    kfree(tab); if (visto) kfree(visto);
    /* juegoteca.txt: que lleva (al importar se mira la primera linea) */
    char m[600]; cpy(m, EX_CABECERA "\ncontiene\t", sizeof m);
    if (sel & EX_DATOS) cat(m, "datos ", sizeof m);
    if (sel & EX_LISTA) cat(m, "lista ", sizeof m);
    if (sel & EX_FISICO) cat(m, "fisico ", sizeof m);
    if (sel & EX_CARAT) cat(m, "caratulas ", sizeof m);
    if (sel & EX_ROMS) cat(m, "roms", sizeof m);
    static const char *const N[6] = { "juegos", "descripciones", "fisicos", "lista", "caratulas", "roms" };
    for (int i = 0; i < 6; i++) { cat(m, "\n", sizeof m); cat(m, N[i], sizeof m); cat(m, "\t", sizeof m); num(m, sizeof m, g_ex_cuenta[i]); }
    cat(m, "\n", sizeof m);
    if (mal || vfs_write(EX_TMP_MAN, m, sl(m)) < 0) { ex_libera(); vfs_delete(EX_TMP_LISTA); cpy(err, "No se pudo preparar la lista de lo que va dentro.", cap); return -1; }
    g_ex_n = E.n; g_ex_usada = sel;
    char r[ARC_RUTA]; cpy(r, carpeta, sizeof r);
    { uint32_t k = sl(r); while (k > 1 && r[k - 1] == '/') r[--k] = 0; }
    cat(r, "/Juegoteca.zip", sizeof r);
    arc_libre(r, g_ex_salida, sizeof g_ex_salida);
    return 0;
}
static void ex_fin_exporta(void)
{
    vfs_delete(EX_TMP_MAN); vfs_delete(EX_TMP_LISTA);
    ex_libera();
    g_ex_msg[0] = 0; g_ex_msg_mal = g_ex_res < 0;
    if (g_ex_res < 0) {
        cpy(g_ex_msg, g_ex_prog.cancelar ? "Exportaci\303\263n cancelada." : "No se pudo exportar: ", sizeof g_ex_msg);
        if (!g_ex_prog.cancelar) cat(g_ex_msg, g_ex_err[0] ? g_ex_err : "error del compresor", sizeof g_ex_msg);
        return;
    }
    cat(g_ex_msg, "Exportada en ", sizeof g_ex_msg); cat(g_ex_msg, g_ex_salida, sizeof g_ex_msg); cat(g_ex_msg, ":", sizeof g_ex_msg);
    static const char *const N[6] = { " juegos con datos", " descripciones", " en f\303\255sico", " ROM en la lista", " car\303\241tulas", " archivos de ROM" };
    int algo = 0;
    for (int i = 0; i < 6; i++) if (g_ex_cuenta[i]) { cat(g_ex_msg, algo ? ", " : " ", sizeof g_ex_msg); num(g_ex_msg, sizeof g_ex_msg, g_ex_cuenta[i]); cat(g_ex_msg, N[i], sizeof g_ex_msg); algo = 1; }
    if (g_ex_bytes) { char t[32]; arc_tam_txt(g_ex_bytes, t, sizeof t); cat(g_ex_msg, " (", sizeof g_ex_msg); cat(g_ex_msg, t, sizeof g_ex_msg); cat(g_ex_msg, ")", sizeof g_ex_msg); }
    if (!algo) cat(g_ex_msg, " a\303\272n no hab\303\255a nada de eso", sizeof g_ex_msg);
    cat(g_ex_msg, ".", sizeof g_ex_msg);
}

/* ---------------------------------------------------------------- importar */
static const char *ex_ent(int i) { return g_ex_arc.l.nombres + g_ex_arc.l.e[i].nombre; }
/* en el hilo: abre el .zip, mira que sea una Juegoteca y saca los textos (a una carpeta de paso), las ROM y las caratulas */
static int ex_extrae(void)
{
    if (g_ex_arc_ok) { arc_cierra(&g_ex_arc); g_ex_arc_ok = 0; }
    int r = arc_abre(g_ex_salida, &g_ex_arc, &g_ex_prog, g_ex_err, sizeof g_ex_err);
    if (r < 0) return r;
    g_ex_arc_ok = 1;
    uint32_t n = g_ex_arc.l.n; uint8_t *sel = (uint8_t *)kmalloc(n ? n : 1);
    if (!sel) { cpy(g_ex_err, "No hay memoria.", sizeof g_ex_err); return -1; }
    int hay = 0, roms = 0, cars = 0;
    for (uint32_t i = 0; i < n; i++) {
        const char *nm = ex_ent((int)i); int fich = g_ex_arc.l.e[i].tipo == ARC_T_ARCHIVO, raiz = 1;
        for (const char *s = nm; *s; s++) if (*s == '/') raiz = 0;
        sel[i] = (uint8_t)(fich && raiz);
        if (fich && iguales(nm, "juegoteca.txt")) hay = 1;
        if (fich && empieza_por(nm, "roms/")) roms++;
        if (fich && empieza_por(nm, "caratulas/")) cars++;
    }
    if (!hay) { kfree(sel); cpy(g_ex_err, "Ese archivo no es una Juegoteca exportada desde SOMA (le falta juegoteca.txt).", sizeof g_ex_err); return -1; }
    (void)vfs_unid_borrar_rec(EX_TMP_DIR);
    r = arc_extrae(&g_ex_arc, sel, 0, EX_TMP_DIR, 0, ARC_X_SOBRESCRIBE, &g_ex_prog, g_ex_err, sizeof g_ex_err);
    g_ex_ya = 0;
    if (r >= 0 && roms) {
        /* las que ya tienes (en cualquier carpeta, con el mismo nombre y tamano) no se copian otra vez: por la huella de nombre y tamano */
        uint32_t mask = 64; while (mask < (uint32_t)g_nlib * 2u) mask <<= 1;
        uint32_t *tab = (uint32_t *)kmalloc(mask * 4u);
        if (tab) {
            for (uint32_t i = 0; i < mask; i++) tab[i] = 0;
            for (int i = 0; i < g_nlib; i++) { uint32_t h = (lib_hash(ex_base(g_lib[i].ruta)) ^ (uint32_t)g_lib[i].tam * 2654435761u) | 1u, j = h & (mask - 1); while (tab[j] && tab[j] != h) j = (j + 1) & (mask - 1); tab[j] = h; }
        }
        for (uint32_t i = 0; i < n; i++) {
            sel[i] = (uint8_t)(g_ex_arc.l.e[i].tipo == ARC_T_ARCHIVO && empieza_por(ex_ent((int)i), "roms/"));
            if (!sel[i] || !tab) continue;
            uint32_t h = (lib_hash(ex_base(ex_ent((int)i))) ^ (uint32_t)g_ex_arc.l.e[i].tam * 2654435761u) | 1u, j = h & (mask - 1);
            while (tab[j] && tab[j] != h) j = (j + 1) & (mask - 1);
            if (tab[j] == h) { sel[i] = 0; g_ex_ya++; }
        }
        if (tab) kfree(tab);
        r = arc_extrae(&g_ex_arc, sel, "roms/", g_ex_romdest, 0, ARC_X_SALTA, &g_ex_prog, g_ex_err, sizeof g_ex_err);
    }
    if (r >= 0 && cars) {
        for (uint32_t i = 0; i < n; i++) sel[i] = (uint8_t)(g_ex_arc.l.e[i].tipo == ARC_T_ARCHIVO && empieza_por(ex_ent((int)i), "caratulas/"));
        r = arc_extrae(&g_ex_arc, sel, "caratulas/", g_ex_cardest, 0, ARC_X_SALTA, &g_ex_prog, g_ex_err, sizeof g_ex_err);
    }
    kfree(sel);
    return r < 0 ? r : 0;
}
static int ex_prepara_importa(const char *ruta, char *err, uint32_t cap)
{
    err[0] = 0;
    if (!ruta || !ruta[0] || tam_archivo(ruta) <= 0) { cpy(err, "No encuentro ese archivo.", cap); return -1; }
    if (!arc_puede_escribir("/usuario")) { cpy(err, "Mi unidad no est\303\241 lista para escribir.", cap); return -1; }
    jt_carga(); lib_asegura(); desc_lee();
    cpy(g_ex_salida, ruta, sizeof g_ex_salida);
    const char *rd = roms_dir();
    cpy(g_ex_romdest, arc_puede_escribir(rd) ? rd : "/usuario/roms", sizeof g_ex_romdest);
    cpy(g_ex_cardest, g_ex_romdest, sizeof g_ex_cardest); cat(g_ex_cardest, "/caratulas", sizeof g_ex_cardest);
    for (int i = 0; i < 6; i++) g_ex_cuenta[i] = 0;
    return 0;
}
/* en la ventana: junta lo sacado con lo que hay */
static void ex_fin_importa(void)
{
    g_ex_msg[0] = 0; g_ex_msg_mal = g_ex_res < 0;
    if (g_ex_res < 0) {
        cpy(g_ex_msg, g_ex_prog.cancelar ? "Importaci\303\263n cancelada." : "No se pudo importar: ", sizeof g_ex_msg);
        if (!g_ex_prog.cancelar) cat(g_ex_msg, g_ex_err[0] ? g_ex_err : "error del compresor", sizeof g_ex_msg);
    } else {
        int juegos = 0, descs = 0, fis = 0, en_lista = 0, lista = 0, roms = 0, cars = 0;
        char r[260]; uint32_t n; char *b;
        jt_carga();
        cpy(r, EX_TMP_DIR "/coleccion.txt", sizeof r);
        if ((b = ex_lee(r, &n))) { juegos = jt_col_mezcla(b, n); kfree(b); }
        cpy(r, EX_TMP_DIR "/fisico.txt", sizeof r);
        if ((b = ex_lee(r, &n))) { fis = jt_fis_lee(b, n); if (fis) jt_col_marca(); kfree(b); }
        if (juegos || fis) jt_guarda();
        cpy(r, EX_TMP_DIR "/descripciones.txt", sizeof r);
        if ((b = ex_lee(r, &n))) {                                       /* las que no tengas (las tuyas mandan) */
            for (uint32_t i = 0; i < n; ) {
                uint32_t j = i; while (j < n && b[j] != '\n') j++;
                uint32_t t = i; while (t < j && b[t] != '\t') t++;
                if (t < j && t > i && t - i < JT_CLAVE_MAX) {
                    char clave[JT_CLAVE_MAX]; uint32_t c = 0; for (uint32_t p = i; p < t; p++) clave[c++] = b[p];
                    clave[c] = 0;
                    if (!desc_de(clave)) {
                        char *x = (char *)kmalloc(j - t); uint32_t k = 0;
                        if (x) {
                            for (uint32_t p = t + 1; p < j && k + 1 < DESC_TXT; p++) {
                                if (b[p] == '\\' && p + 1 < j) { p++; x[k++] = b[p] == 'n' ? '\n' : b[p]; } else if (b[p] != '\r') x[k++] = b[p];
                            }
                            x[k] = 0;
                            if (k && desc_pon_g(clave, x, 0) == 0) descs++;
                            kfree(x);
                        }
                    }
                }
                i = j + 1;
            }
            kfree(b);
            if (descs) (void)desc_guarda();
        }
        int antes = g_nlib;
        if (g_ex_arc_ok)                                                 /* las ROM y caratulas que llevaba (antes que la lista: estan donde dice) */
            for (uint32_t i = 0; i < g_ex_arc.l.n; i++) {
                if (g_ex_arc.l.e[i].tipo != ARC_T_ARCHIVO) continue;
                const char *nm = ex_ent((int)i);
                if (empieza_por(nm, "roms/")) {
                    cpy(r, g_ex_romdest, sizeof r); cat(r, "/", sizeof r); cat(r, nm + 5, sizeof r);
                    int64_t tm = tam_archivo(r);
                    if (tm > 0) { int a0 = g_nlib; lib_anade(r, (uint64_t)tm, vfs_size(r) < 0); if (g_nlib > a0) roms++; }
                } else if (empieza_por(nm, "caratulas/")) {
                    cpy(r, g_ex_cardest, sizeof r); cat(r, "/", sizeof r); cat(r, nm + 10, sizeof r);
                    if (tam_archivo(r) > 0 && jtc_anade(r, 1)) cars++;
                }
            }
        cpy(r, EX_TMP_DIR "/roms.txt", sizeof r);
        if ((b = ex_lee(r, &n))) {                                       /* las de la lista que esten en este equipo, en su sitio */
            for (uint32_t i = 0; i < n; ) {
                uint32_t j = i; while (j < n && b[j] != '\n') j++;
                if (b[i] != '#' && j > i) {
                    int tabs = 0; uint32_t p = i; while (p < j && tabs < 3) { if (b[p] == '\t') tabs++; p++; }
                    if (tabs == 3 && j - p < sizeof r) {
                        uint32_t k = 0; while (p < j && b[p] != '\r') r[k++] = b[p++];
                        r[k] = 0; lista++;
                        int64_t tm = tam_archivo(r);
                        if (tm > 0) { int a0 = g_nlib; lib_anade(r, (uint64_t)tm, vfs_size(r) < 0); if (g_nlib > a0) en_lista++; }
                    }
                }
                i = j + 1;
            }
            kfree(b);
        }
        if (g_nlib != antes) lib_lista_guarda();
        g_it_hecho = 0; g_dup_hecho = 0; ++g_ver;
        cpy(g_ex_msg, "Importada:", sizeof g_ex_msg);
        const int v[6] = { juegos, descs, fis, en_lista, roms, cars };
        static const char *const N[6] = { " juegos con datos", " descripciones nuevas", " en f\303\255sico", " ROM de la lista que est\303\241n en este equipo", " ROM nuevas", " car\303\241tulas" };
        int algo = 0;
        for (int i = 0; i < 6; i++) if (v[i]) { cat(g_ex_msg, algo ? ", " : " ", sizeof g_ex_msg); num(g_ex_msg, sizeof g_ex_msg, v[i]); cat(g_ex_msg, N[i], sizeof g_ex_msg); algo = 1; }
        if (g_ex_ya) { cat(g_ex_msg, algo ? "; " : " ", sizeof g_ex_msg); num(g_ex_msg, sizeof g_ex_msg, g_ex_ya); cat(g_ex_msg, " ROM que ya ten\303\255as (no se copian)", sizeof g_ex_msg); algo = 1; }
        if (lista > en_lista) { cat(g_ex_msg, algo ? "; " : " ", sizeof g_ex_msg); num(g_ex_msg, sizeof g_ex_msg, lista - en_lista); cat(g_ex_msg, " de la lista no est\303\241n aqu\303\255 o ya estaban", sizeof g_ex_msg); algo = 1; }
        if (!algo) cat(g_ex_msg, " no hab\303\255a nada nuevo", sizeof g_ex_msg);
        cat(g_ex_msg, ".", sizeof g_ex_msg);
        g_ex_cuenta[0] = juegos; g_ex_cuenta[1] = descs; g_ex_cuenta[2] = fis; g_ex_cuenta[3] = en_lista; g_ex_cuenta[4] = cars; g_ex_cuenta[5] = roms;
    }
    if (g_ex_arc_ok) { arc_cierra(&g_ex_arc); g_ex_arc_ok = 0; }
    (void)vfs_unid_borrar_rec(EX_TMP_DIR);
}

/* ---------------------------------------------------------------- el hilo */
static void ex_trabaja(void)
{
    g_ex_err[0] = 0;
    if (g_ex_tipo == 1) g_ex_res = arc_crea_con(g_ex_salida, g_ex_f, g_ex_d, g_ex_n, (g_ex_usada & EX_ROMS) ? 1 : 6, 0, &g_ex_prog, g_ex_err, sizeof g_ex_err);
    else g_ex_res = ex_extrae();
}
#ifndef WEB_HOST_TEST
static void ex_hilo(void *a) { (void)a; ex_trabaja(); __atomic_store_n(&g_ex_fase, 3, __ATOMIC_RELEASE); }
#endif
static void ex_mira(void);
static void ex_acaba(void)
{
    if (g_ex_tipo == 1) ex_fin_exporta(); else ex_fin_importa();
    g_ex_fase = 0; ex_mira();
}
static int ex_lanza(int tipo)
{
    g_ex_tipo = tipo;
    g_ex_prog.hecho = g_ex_prog.total = 0; g_ex_prog.cancelar = 0; g_ex_prog.ok = g_ex_prog.mal = g_ex_prog.saltados = 0; g_ex_prog.actual[0] = g_ex_prog.aviso[0] = 0;
    g_ex_fase = 1; g_ex_msg[0] = 0;
#ifdef WEB_HOST_TEST
    ex_trabaja(); ex_acaba();                                             /* en las pruebas, en el momento */
#else
    if (!thread_create("juegoteca-zip", ex_hilo, 0)) { g_ex_fase = 0; if (tipo == 1) { vfs_delete(EX_TMP_MAN); vfs_delete(EX_TMP_LISTA); ex_libera(); } cpy(g_ex_msg, "No se pudo empezar.", sizeof g_ex_msg); g_ex_msg_mal = 1; return 0; }
#endif
    return 1;
}
/* en cada tick: si el hilo acabo, el final */
static int ex_tick(void)
{
    if (__atomic_load_n(&g_ex_fase, __ATOMIC_ACQUIRE) == 3) { ex_acaba(); avisa_t(g_ex_msg, g_ex_msg_mal); return 1; }
    if (g_ex_fase == 1) { static uint32_t ant; uint32_t f = (uint32_t)(g_ult_tick / 250); if (f != ant) { ant = f; return 1; } }
    return 0;
}
/* lo que se puede elegir: donde exportar y los .zip para importar (Juegoteca*.zip en la raiz de Mi unidad y de los pendrives) */
static void ex_busca_en(const char *dir)
{
    int tot = 0; struct exfat_dirent *d = (struct exfat_dirent *)kmalloc(128 * sizeof *d);
    if (!d) return;
    int n = unid_listar(dir, d, 128, &tot);
    for (int i = 0; i < n && g_ex_narch < EX_ARCHIVOS; i++) {
        const char *nm = d[i].name; uint32_t l = sl(nm);
        if (d[i].is_dir || l < 13 || sl(dir) + l + 2 > sizeof g_ex_arch[0]) continue;
        static const char *const P = "juegoteca";
        int ok = 1; for (int k = 0; P[k]; k++) if (baja(nm[k]) != P[k]) ok = 0;
        if (!ok || baja(nm[l - 4]) != '.' || baja(nm[l - 3]) != 'z' || baja(nm[l - 2]) != 'i' || baja(nm[l - 1]) != 'p') continue;
        cpy(g_ex_arch[g_ex_narch], dir, sizeof g_ex_arch[0]); cat(g_ex_arch[g_ex_narch], "/", sizeof g_ex_arch[0]); cat(g_ex_arch[g_ex_narch], nm, sizeof g_ex_arch[0]);
        g_ex_narch++;
    }
    kfree(d);
}
static void ex_mira(void)
{
    g_ex_ndest = 0; g_ex_narch = 0;
    if (arc_puede_escribir("/usuario")) { cpy(g_ex_dest[0], "/usuario", sizeof g_ex_dest[0]); cpy(g_ex_dest_nom[0], "Mi unidad", sizeof g_ex_dest_nom[0]); g_ex_ndest = 1; }
    ex_busca_en("/usuario");
#ifndef WEB_HOST_TEST
    for (int i = 0; i < medios_n(); i++) {
        struct medio_info mi; if (medios_info(i, &mi) || mi.tipo == MEDIO_OTRO) continue;
        if (g_ex_ndest < EX_DESTINOS && !mi.solo_lectura && arc_puede_escribir(mi.ruta)) {
            cpy(g_ex_dest[g_ex_ndest], mi.ruta, sizeof g_ex_dest[0]); cpy(g_ex_dest_nom[g_ex_ndest], mi.etiqueta[0] ? mi.etiqueta : "el pendrive", sizeof g_ex_dest_nom[0]); g_ex_ndest++;
        }
        if (unid_ruta(mi.ruta, 0) >= 0) ex_busca_en(mi.ruta);
    }
#endif
}
static void ex_abre_pagina(void) { if (!g_ex_fase) g_ex_msg[0] = 0; ex_mira(); }   /* al abrir "Tu coleccion" */
static void ex_accion(int a)
{
    if (a >= A_EX_OP0 && a < A_EX_OP0 + 5) { if (!ex_ocupada()) g_ex_sel ^= 1 << (a - A_EX_OP0); return; }
    if (a == A_EX_CANCELA) { if (g_ex_fase == 1) g_ex_prog.cancelar = 1; return; }
    if (a == A_EX_MIRA) { if (!ex_ocupada()) ex_mira(); return; }
    if (ex_ocupada()) { avisa("Espera a que acabe lo que est\303\241 haciendo."); return; }
    if (a >= A_EX_EXP0 && a < A_EX_EXP0 + EX_DESTINOS && a - A_EX_EXP0 < g_ex_ndest) {
        if (ex_prepara(g_ex_sel, g_ex_dest[a - A_EX_EXP0], g_ex_err, sizeof g_ex_err)) { cpy(g_ex_msg, g_ex_err, sizeof g_ex_msg); g_ex_msg_mal = 1; return; }
        (void)ex_lanza(1); return;
    }
    if (a >= A_EX_IMP0 && a < A_EX_IMP0 + EX_ARCHIVOS && a - A_EX_IMP0 < g_ex_narch) {
        if (ex_prepara_importa(g_ex_arch[a - A_EX_IMP0], g_ex_err, sizeof g_ex_err)) { cpy(g_ex_msg, g_ex_err, sizeof g_ex_msg); g_ex_msg_mal = 1; return; }
        (void)ex_lanza(2); return;
    }
}
/* la seccion de la pagina "Tu coleccion": devuelve lo que ocupa */
static int pinta_exporta(int cx, int y0, int cw)
{
    int yy = y0;
    tx(cx, yy, 20, "EXPORTAR E IMPORTAR", 10, K_ACC2, WF_BOLD); yy += 24;
    yy += parrafo(cx, yy, cw, "Guarda tu Juegoteca en un .zip (para otro equipo o como copia) o junta una que exportaste. Elige qu\303\251 va dentro:", 13, K_DIM, 2) + 8;
    static const char *const OP[5] = { "Datos escritos", "ROM disponibles", "Formatos f\303\255sicos", "Car\303\241tulas", "Archivos de ROM" };
    static const char *const TIP[5] = { "Tus notas, descripciones y sinopsis, valoraci\303\263n, estado, favoritos y tiempo jugado",
        "La lista de las ROM que tienes (sin los archivos)", "Lo que tienes en cartucho, CD o caja (fecha y precio)",
        "Las im\303\241genes de las car\303\241tulas de tus juegos", "Las ROM mismas (puede ocupar mucho)" };
    int bx = cx;
    for (int i = 0; i < 5; i++) {
        int on = (g_ex_sel >> i) & 1, w = 18 + 8 + tw(OP[i], 13, 0) + 24;
        if (bx > cx && bx + w > cx + cw) { bx = cx; yy += 36; }
        bx += ibtn(bx, yy, w, on ? I_VISTO : I_MAS, OP[i], TIP[i], on, A_EX_OP0 + i, 0) + 8;
    }
    yy += 40;
    if (g_ex_fase) {
        int bw = cw - 130; uint64_t t = g_ex_prog.total, h = g_ex_prog.hecho;
        fb_fill_rrect_aa(cx, yy + 10, bw, 10, 5, 0xFF1E2A3Fu);
        if (t) { int pw = (int)((uint64_t)bw * (h > t ? t : h) / t); if (pw > 0) fb_fill_rrect_aa(cx, yy + 10, pw < 10 ? 10 : pw, 10, 5, 0xFF3B82F6u); }
        ibtn(cx + bw + 12, yy, 0, I_CERRAR, "Cancelar", "Parar", 0, A_EX_CANCELA, 0);
        yy += 34;
        tx_corto(cx, yy, cw, 20, g_ex_prog.actual[0] ? g_ex_prog.actual : (g_ex_tipo == 1 ? "Comprimiendo\342\200\246" : "Sacando\342\200\246"), 12, K_DIM, 0); yy += 24;
    } else {
        bx = cx;
        for (int i = 0; i < g_ex_ndest; i++) {
            char b[80]; cpy(b, "Exportar a ", sizeof b); cat(b, g_ex_dest_nom[i], sizeof b);
            int w = 18 + 8 + tw(b, 13, 0) + 24; if (bx > cx && bx + w > cx + cw) { bx = cx; yy += 36; }
            bx += ibtn(bx, yy, w, I_GUARDA, b, "Crear Juegoteca.zip ah\303\255", 0, A_EX_EXP0 + i, g_ex_sel ? 0 : K_DIM) + 8;
        }
        if (!g_ex_ndest) tx(cx, yy, 30, "No hay d\303\263nde escribir (Mi unidad o un pendrive exFAT).", 13, K_DIM, 0);
        yy += 40;
        tx(cx, yy, 24, "Importar:", 13, 0x00E5EAF2u, WF_BOLD);
        bx = cx + tw("Importar:", 13, WF_BOLD) + 12;
        if (!g_ex_narch) { tx(bx, yy, 24, "no hay ning\303\272n Juegoteca*.zip en Mi unidad ni en los pendrives.", 13, K_DIM, 0); yy += 28; }
        else {
            for (int i = 0; i < g_ex_narch; i++) {
                char b[120]; const char *r = g_ex_arch[i];
                cpy(b, ex_base(r), sizeof b); cat(b, empieza_por(r, "/usuario/") ? " (Mi unidad)" : " (pendrive)", sizeof b);
                int w = 18 + 8 + tw(b, 13, 0) + 24; if (w > cw) w = cw;
                if (bx > cx && bx + w > cx + cw) { bx = cx; yy += 36; }
                bx += ibtn(bx, yy - 3, w, I_CARGA, b, r, 0, A_EX_IMP0 + i, 0) + 8;
            }
            yy += 36;
        }
        ibtn(cx, yy, 0, I_BUSCA, "Volver a mirar", "Buscar otra vez los .zip (tras enchufar un pendrive)", 0, A_EX_MIRA, 0); yy += 38;
    }
    if (g_ex_msg[0]) yy += parrafo(cx, yy, cw, g_ex_msg, 13, g_ex_msg_mal ? 0x00FCA5A5u : 0x0086EFACu, 3) + 8;
    return yy - y0 + 10;
}
/* "megadrive juegoteca exporta [datos] [lista] [fisico] [caratulas] [roms] [todo] [en <carpeta>]" e "... importa <archivo.zip>":
 * en el momento (la orden espera) */
static int ex_orden(const char *r, int importa, char *o, uint32_t max)
{
    if (ex_ocupada()) { cat(o, "Ya hay una exportaci\303\263n o importaci\303\263n en marcha.\n", (int)max); return 1; }
    char e[240];
    if (importa) {
        r = salta(r);
        if (!*r) { cat(o, "Uso: megadrive juegoteca importa <archivo.zip>\n", (int)max); return 1; }
        char ruta[200]; cpy(ruta, r, sizeof ruta); { uint32_t k = sl(ruta); while (k && (ruta[k - 1] == ' ' || ruta[k - 1] == '\n')) ruta[--k] = 0; }
        if (ex_prepara_importa(ruta, e, sizeof e)) { cat(o, e, (int)max); cat(o, "\n", (int)max); return 1; }
        g_ex_tipo = 2;
    } else {
        int sel = 0; char dir[200]; cpy(dir, "/usuario", sizeof dir);
        while (*(r = salta(r))) {
            const char *q;
            if ((q = palabra(r, "datos")) || (q = palabra(r, "descripciones"))) sel |= EX_DATOS;
            else if ((q = palabra(r, "lista"))) sel |= EX_LISTA;
            else if ((q = palabra(r, "fisico")) || (q = palabra(r, "f\303\255sico")) || (q = palabra(r, "fisicos")) || (q = palabra(r, "f\303\255sicos"))) sel |= EX_FISICO;
            else if ((q = palabra(r, "caratulas")) || (q = palabra(r, "car\303\241tulas"))) sel |= EX_CARAT;
            else if ((q = palabra(r, "roms")) || (q = palabra(r, "rom"))) sel |= EX_ROMS;
            else if ((q = palabra(r, "todo"))) sel |= EX_TODO;
            else if ((q = palabra(r, "en"))) { q = salta(q); uint32_t k = 0; while (q[k] && q[k] != ' ' && k + 1 < sizeof dir) { dir[k] = q[k]; k++; } dir[k] = 0; q += k; }
            else { cat(o, "No entiendo \"", (int)max); cat(o, r, (int)max); cat(o, "\". Uso: megadrive juegoteca exporta [datos] [lista] [fisico] [caratulas] [roms] [todo] [en <carpeta>]\n", (int)max); return 1; }
            r = q;
        }
        if (!sel) sel = EX_DATOS;
        if (ex_prepara(sel, dir, e, sizeof e)) { cat(o, e, (int)max); cat(o, "\n", (int)max); return 1; }
        g_ex_tipo = 1;
    }
    g_ex_prog.hecho = g_ex_prog.total = 0; g_ex_prog.cancelar = 0; g_ex_prog.actual[0] = g_ex_prog.aviso[0] = 0;
    g_ex_fase = 1;
    ex_trabaja(); ex_acaba();
    if (!importa) ex_mira();
    cat(o, g_ex_msg, (int)max); cat(o, "\n", (int)max);
    return 1;
}
