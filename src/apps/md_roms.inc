/* SOMA_732_ROMS_UNA y SOMA_732_ARRANQUE (incluido en md_app.c).
 *  - Una sola carpeta de ROM: /modelos/roms, en la particion MODELOS del pendrive (la aislada, que el ordenador ve y SOMA ya no
 *    tiene que duplicar). Desde este parche SOMA escribe en ella (solo en /roms: los modelos de IA siguen de solo lectura; ver
 *    unidades.c). Sin MODELOS (un disco sin esa particion), /usuario/roms. Lo que hubiera en /usuario/roms se lleva a /modelos/roms
 *    una vez (roms_unifica): copiado, comprobado y borrado; si ya estaba igual, solo se borra; si hay otro con el mismo nombre, se
 *    guarda como "nombre (2)". Las partidas recientes cambian su ruta.
 *  - La busqueda de ROM, en un hilo: la ventana se abre al momento con lo que ya sabe y la lista llega cuando acaba. */
#ifdef WEB_HOST_TEST
#include "unidades.h"
static int g_prueba_modelos;                                             /* las pruebas: hay MODELOS */
static int modelos_hay(void) { return g_prueba_modelos; }
#else
static int modelos_hay(void) { return unid_activa(UNID_MODELOS); }
#endif
static const char *roms_dir(void)
{
    const char *d = modelos_hay() ? "/modelos/roms" : "/usuario/roms";
    static const char *puesta;
    if (puesta != d) { puesta = d; jtc_pon_roms(d); }                  /* las caratulas que se descargan, alli tambien */
    return d;
}

const char *md_carpeta_roms(void) { return roms_dir(); }               /* para el Programador (coder_app.c) */
/* ---------------------------------------------------------------- /usuario/roms -> /modelos/roms */
struct rmig { uint32_t movidas, iguales, renombradas, mal; uint64_t bytes; uint8_t *buf; };
#define RMIG_TROZO (256u * 1024u)
static int rmig_copia(struct rmig *m, const char *de, const char *a, uint64_t tam)
{
    for (uint64_t off = 0; off < tam || off == 0; ) {
        uint32_t n = tam - off > RMIG_TROZO ? RMIG_TROZO : (uint32_t)(tam - off);
        if (n && unid_leer(de, off, m->buf, n) != (int)n) return -1;
        if ((off == 0 ? unid_escribir(a, m->buf, n, 0) : unid_anadir(a, m->buf, n, 0)) != 0) return -1;
        off += n;
        if (!n) break;
#ifndef WEB_HOST_TEST
        thread_yield();                                                  /* un archivo grande no para a nadie */
#endif
    }
    uint64_t t2 = 0; int d = 0;
    return unid_tam(a, &t2, &d) == 0 && !d && t2 == tam ? 0 : -1;
}
static int rmig_iguales(struct rmig *m, const char *x, const char *y, uint64_t tam)
{
    uint64_t t2 = 0; int d = 0;
    if (unid_tam(y, &t2, &d) || d || t2 != tam) return 0;
    uint32_t mitad = RMIG_TROZO / 2;
    for (uint64_t off = 0; off < tam; ) {                                /* todo el archivo: si se borra uno, que sea de verdad igual */
        uint32_t n = tam - off > mitad ? mitad : (uint32_t)(tam - off);
        if (unid_leer(x, off, m->buf, n) != (int)n || unid_leer(y, off, m->buf + mitad, n) != (int)n) return 0;
        for (uint32_t i = 0; i < n; i++) if (m->buf[i] != m->buf[mitad + i]) return 0;
        off += n;
    }
    return 1;
}
static void rmig_dir(struct rmig *m, const char *de, const char *a, int prof)
{
    if (prof > 6) return;
    (void)unid_mkdir(a, 0);
    int tot = 0, cap = 128;
    struct exfat_dirent *d = (struct exfat_dirent *)kmalloc((size_t)cap * sizeof *d);
    if (!d) { m->mal++; return; }
    for (int vuelta = 0; vuelta < 64; vuelta++) {                        /* se lista de nuevo tras mover: siempre quedan menos */
        int n = unid_listar(de, d, cap, &tot), hecho = 0;
        if (n <= 0) break;
        for (int i = 0; i < n; i++) {
            char x[300], y[300];
            cpy(x, de, sizeof x); cat(x, "/", sizeof x); cat(x, d[i].name, sizeof x);
            cpy(y, a, sizeof y); cat(y, "/", sizeof y); cat(y, d[i].name, sizeof y);
            if (d[i].is_dir) { uint32_t antes = m->mal; rmig_dir(m, x, y, prof + 1); if (m->mal == antes && unid_borrar(x, 0) == 0) hecho = 1; continue; }
            uint64_t t2 = 0; int dd = 0;
            if (unid_tam(y, &t2, &dd) == 0) {                            /* ya hay uno con ese nombre */
                if (rmig_iguales(m, x, y, d[i].size)) { if (unid_borrar(x, 0) == 0) { m->iguales++; hecho = 1; } else m->mal++; continue; }
                char b[300]; cpy(b, y, sizeof b);                        /* otro distinto: "nombre (2).ext" */
                uint32_t k = sl(b), pto = k; while (pto && b[pto - 1] != '.' && b[pto - 1] != '/') pto--;
                char ext[32] = ""; if (pto && b[pto - 1] == '.') { cpy(ext, b + pto - 1, sizeof ext); b[pto - 1] = 0; }
                int ok = 0;
                for (int v = 2; v < 100 && !ok; v++) {
                    cpy(y, b, sizeof y); cat(y, " (", sizeof y); num(y, sizeof y, v); cat(y, ")", sizeof y); cat(y, ext, sizeof y);
                    if (unid_tam(y, &t2, &dd) != 0) ok = 1;
                }
                if (!ok) { m->mal++; continue; }
                m->renombradas++;
            }
            if (rmig_copia(m, x, y, d[i].size) == 0 && unid_borrar(x, 0) == 0) { m->movidas++; m->bytes += d[i].size; hecho = 1; }
            else { (void)unid_borrar(y, 0); m->mal++; }
        }
        if (n < cap || !hecho) break;                                    /* visto todo (o ya no se puede mas) */
    }
    kfree(d);
}
static void rec_cambia_raiz(const char *de, const char *a);
/* 1 si habia algo que llevar (y lo cuenta en *m) */
static int roms_unifica(struct rmig *m)
{
    memset(m, 0, sizeof *m);
    uint64_t t = 0; int d = 0;
    if (!modelos_hay() || unid_tam("/usuario/roms", &t, &d) != 0 || !d) return 0;
    m->buf = (uint8_t *)kmalloc(RMIG_TROZO);
    if (!m->buf) { m->mal = 1; return 1; }
    (void)unid_mkdir("/modelos/roms", 0);
    rmig_dir(m, "/usuario/roms", "/modelos/roms", 0);
    kfree(m->buf); m->buf = 0;
    if (!m->mal) (void)unid_borrar("/usuario/roms", 0);                 /* ya vacia: una sola carpeta */
    return 1;
}
static void rmig_aviso(const struct rmig *m, char *o, uint32_t cap)
{
    o[0] = 0;
    cat(o, "Una sola carpeta de ROM: /modelos/roms. ", cap);
    if (m->movidas) { num(o, cap, (int)m->movidas); cat(o, m->movidas == 1 ? " archivo llevado" : " archivos llevados", cap); cat(o, " desde /usuario/roms", cap); }
    if (m->iguales) { cat(o, m->movidas ? ", " : "", cap); num(o, cap, (int)m->iguales); cat(o, m->iguales == 1 ? " repetido quitado" : " repetidos quitados", cap); }
    if (m->renombradas) { cat(o, ", ", cap); num(o, cap, (int)m->renombradas); cat(o, " con otro nombre (ya hab\303\255a uno distinto)", cap); }
    if (m->mal) { cat(o, ". ", cap); num(o, cap, (int)m->mal); cat(o, " no se pudieron llevar: siguen en /usuario/roms", cap); }
    cat(o, ".", cap);
}

/* ---------------------------------------------------------------- la busqueda */
static void lib_aviso(void)
{
    g_lib_aviso = 0;
    char m[60]; m[0] = 0; num(m, sizeof m, g_nlib); cat(m, g_nlib == 1 ? " juego encontrado." : " juegos encontrados.", sizeof m); avisa(m);
}
static void lib_publica_en(struct libscan *L);
static void vinc_aplica(void);                                          /* SOMA_738 */
static void lib_lista_guarda(void);                                    /* SOMA_737_LISTA_ROMS */
static void lib_recientes(struct libscan *L)
{
    rec_carga();                                                         /* SOMA_697: y las que abriste por su ruta, esten donde esten */
    for (int i = 0; i < g_nrec; i++) { int64_t tm = tam_archivo(g_rec[i]); if (tm > 0) lib_anade_en(L, g_rec[i], (uint64_t)tm, vfs_size(g_rec[i]) < 0); }
}
/* SOMA_742_BUSCA_POCO_A_POCO: la busqueda ya no lo incorpora todo de golpe al final. La ventana va metiendo en la biblioteca lo
 * que el hilo encuentra (cada segundo) y lo apunta en la lista (cada 10 s): si la busqueda se corta, lo encontrado se queda y la
 * siguiente no empieza de cero, porque las ROM que ya estaban (misma ruta y tamano) no se vuelven a leer. Al acabar, la lista entera
 * sustituye a la de antes (las que ya no estan, fuera). */
static void lib_conocidas(struct libscan *L)
{
    if (!g_nlib) return;
    L->prev = (struct juego *)kmalloc((size_t)g_nlib * sizeof(struct juego));
    L->pidx = (int16_t *)kmalloc(LIB_PIDX * sizeof(int16_t));
    if (!L->prev || !L->pidx) { if (L->prev) kfree(L->prev); if (L->pidx) kfree(L->pidx); L->prev = 0; L->pidx = 0; return; }
    for (int k = 0; k < LIB_PIDX; k++) L->pidx[k] = -1;
    L->nprev = g_nlib;
    for (int i = 0; i < g_nlib; i++) {
        L->prev[i] = g_lib[i];
        uint32_t k = g_lib[i].h & (LIB_PIDX - 1); while (L->pidx[k] >= 0) k = (k + 1) & (LIB_PIDX - 1);
        L->pidx[k] = (int16_t)i;
    }
}
/* lo que la busqueda ha encontrado desde la ultima vez, a la biblioteca (sin repetir); cuantas ROM nuevas */
static int lib_incorpora(struct libscan *L)
{
    int n = __atomic_load_n(&L->n, __ATOMIC_ACQUIRE), ni = __atomic_load_n(&L->nimg, __ATOMIC_ACQUIRE), nuevas = 0;
    /* SOMA_895_LISTA_32000: antes, cada ROM nueva se comparaba con toda la biblioteca (en el escritorio: con 32.000, cientos de
     * millones de comparaciones). Ahora un indice de la biblioteca, hecho de nuevo en cada vuelta (por si algo la cambio entre medias) */
    int16_t *ix = L->pub < n ? (int16_t *)kmalloc(LIB_PIDX * sizeof(int16_t)) : 0;
    if (ix) { for (int k = 0; k < LIB_PIDX; k++) ix[k] = -1; for (int i = 0; i < g_nlib; i++) lib_jidx_pon(g_lib, ix, i); }
    for (; L->pub < n && g_nlib < LIB_MAX; L->pub++) {
        const struct juego *j = &L->j[L->pub]; int ya = 0;
        if (ix) ya = lib_jidx_busca(g_lib, ix, j->h, j->ruta) >= 0;
        else for (int i = 0; i < g_nlib && !ya; i++) if (g_lib[i].h == j->h && iguales(g_lib[i].ruta, j->ruta)) ya = 1;
        if (!ya) { g_lib[g_nlib] = *j; if (ix) lib_jidx_pon(g_lib, ix, g_nlib); g_nlib++; nuevas++; }
    }
    if (ix) kfree(ix);
    for (; L->ipub < ni; L->ipub++) (void)jtc_anade(L->img[L->ipub], 1);
    if (nuevas) { g_lib_hecha = 1; ++g_ver; }                           /* SOMA_894: las fichas se rehacen en lib_tick (no cada segundo) */
    return nuevas;
}
#ifndef WEB_HOST_TEST
static void lib_recorre(struct libscan *L)
{
    /* SOMA_385_ROMS_MODELOS: lo primero, la carpeta de ROM; /usuario/roms solo si aun queda (no se pudo llevar todo) */
    static const char *const D[] = { "/modelos/roms", "/usuario/roms", "/usuario/megadrive", "/usuario/juegos", "/usuario/consolas", "/usuario/Descargas", "/usuario", "/usb", "/tmp" };
    int e = 0; struct bigfs *fs = bigfs_sys(&e);
    for (unsigned i = 0; i < sizeof D / sizeof D[0]; i++) {
        int prof = i < 6 ? 0 : 1;
        if (unid_ruta(D[i], 0) >= 0 || vfs_es_usb(D[i])) lib_dir_unid(L, D[i], prof);
        else if (fs) lib_dir(L, fs, D[i], prof);
    }
}
static volatile int g_lb_estado;                                          /* 0 nada, 1 buscando, 2 lista para publicar */
static struct libscan *g_lb;
static uint64_t g_lb_guardada, g_lb_mirada;                              /* SOMA_742 */
static int lib_encontradas(void) { struct libscan *L = g_lb; return L ? __atomic_load_n(&L->n, __ATOMIC_ACQUIRE) : 0; }
static struct rmig g_lb_mig; static int g_lb_hubo_mig;
static void lib_hilo(void *x)
{
    (void)x;
    struct libscan *L = g_lb;
    g_lb_hubo_mig = roms_unifica(&g_lb_mig);                             /* SOMA_732_ROMS_UNA: antes de buscar */
    lib_recorre(L);
    __atomic_store_n(&g_lb_estado, 2, __ATOMIC_RELEASE);
}
static void lib_libera(struct libscan *L) { if (!L) return; if (L->j) kfree(L->j); if (L->img) kfree(L->img); if (L->prev) kfree(L->prev); if (L->pidx) kfree(L->pidx); if (L->jidx) kfree(L->jidx); kfree(L); }
/* empieza a buscar (si no se esta buscando ya); la ventana sigue con lo que tiene */
static void lib_busca_uno(void);
static void lib_busca(void)                                              /* SOMA_894: y empezar, tambien uno solo */
{
    static volatile int arrancando;
    if (__atomic_exchange_n(&arrancando, 1, __ATOMIC_ACQUIRE)) return;
    lib_busca_uno();
    __atomic_store_n(&arrancando, 0, __ATOMIC_RELEASE);
}
static void lib_busca_uno(void)
{
    if (g_lb_estado) return;
    roms_prepara();                                                      /* SOMA_720_CARPETA_ROMS */
    (void)jt_busca(-1, "x"); (void)jt_busca_caratula(-1, "x");           /* los indices de nombres, aqui (el hilo solo los lee) */
    struct libscan *L = (struct libscan *)kmalloc(sizeof *L);
    if (L) { memset(L, 0, sizeof *L); L->j = (struct juego *)kmalloc(LIB_MAX * sizeof(struct juego)); L->img = (char (*)[220])kmalloc((size_t)LIB_IMG_MAX * 220); }
    if (!L || !L->j || !L->img) { lib_libera(L); return; }
    L->jidx = (int16_t *)kmalloc(LIB_PIDX * sizeof(int16_t));            /* SOMA_895: sin el, se compara con todas (como antes) */
    if (L->jidx) for (int k = 0; k < LIB_PIDX; k++) L->jidx[k] = -1;
    g_lib_medios = medios_version();
    lib_conocidas(L);                                                    /* SOMA_742: las que ya tienes no se vuelven a leer */
    g_lb = L; g_lb_estado = 1; g_lb_guardada = timer_get_uptime_ms(); g_lb_mirada = 0;
    struct tcb *t = thread_create("roms", lib_hilo, 0);
    if (!t) { g_lb_estado = 0; g_lb = 0; lib_libera(L); return; }
    thread_set_prio(t, PRIO_FONDO);                                      /* SOMA_742: la ventana y el sonido, antes */
}
/* en el tick de la ventana (o al esperar): si acabo, la biblioteca nueva. 1 si cambio algo */
/* SOMA_894_BUSQUEDA_UNA: lib_tick lo llaman el hilo de la ventana de Consolas y la orden de la Terminal ("megadrive roms busca").
 * Si los dos llegaban a la vez al final de la busqueda, los dos publicaban la misma lista y uno la liberaba mientras el otro la
 * leia: la lista salia con un numero de juegos sin sentido y el sistema caia. Con la busqueda en segundos (893) pasaba. Ahora lo
 * hace uno solo; el otro vuelve sin hacer nada. */
static volatile int g_lb_tick;
static int lib_tick_uno(void);
static int lib_tick(void)
{
    if (__atomic_exchange_n(&g_lb_tick, 1, __ATOMIC_ACQUIRE)) return 0;
    int r = lib_tick_uno();
    __atomic_store_n(&g_lb_tick, 0, __ATOMIC_RELEASE);
    return r;
}
static int lib_tick_uno(void)
{
    int e = __atomic_load_n(&g_lb_estado, __ATOMIC_ACQUIRE);
    if (e == 1 && g_lb) {                                                /* SOMA_742: mientras busca, cada segundo, lo nuevo a la vista */
        uint64_t ahora = timer_get_uptime_ms();
        if (ahora - g_lb_mirada < 1000) return 0;
        g_lb_mirada = ahora;
        int nuevas = lib_incorpora(g_lb);
        /* SOMA_894_BUSQUEDA_UNA: rehacer las fichas de la Juegoteca (el catalogo y todas tus ROM, ordenadas) costaba en el escritorio
         * hasta 160 ms con 15.000 ROM; mientras se busca, como mucho cada 4 s (y al principio, para que se vea que llegan) */
        static uint64_t ult_fichas;
        if (nuevas && (g_nlib <= 300 || ahora - ult_fichas >= 4000)) { g_it_hecho = 0; ult_fichas = ahora; }
        if (nuevas && ahora - g_lb_guardada >= 10000) { g_lb_guardada = ahora; lib_lista_guarda(); }   /* y a la lista, cada 10 s */
        return nuevas > 0;
    }
    if (e != 2) return 0;
    struct libscan *L = g_lb; g_lb = 0;
    lib_publica_en(L);
    lib_libera(L);
    if (g_lb_hubo_mig) {
        char m[300]; rmig_aviso(&g_lb_mig, m, sizeof m);
        if (g_lb_mig.mal) avisa_t(m, 1); else avisa(m);
        rec_cambia_raiz("/usuario/roms/", "/modelos/roms/");
        g_lb_hubo_mig = 0;
    }
    g_lb_estado = 0;
    return 1;
}
/* para las ordenes de la Terminal (otro hilo): busca y espera */
static void lib_busca_ya(void)
{
    lib_busca();
    for (int i = 0; i < 6000 && g_lb_estado == 1; i++) thread_sleep(5);
    (void)lib_tick();
    for (int i = 0; i < 2000 && g_lb_estado == 2; i++) { thread_sleep(5); (void)lib_tick(); }   /* SOMA_894: si la publicaba la ventana, a que acabe */
}
#else
static void lib_imgs(struct libscan *L, const char *dir, int prof)     /* las pruebas: las caratulas de la carpeta de ROM */
{
    if (prof > 4) return;
    int n = 0; struct exfat_dirent *d = lib_lista_unid(dir, &n);       /* SOMA_740: la carpeta entera, como en el sistema */
    for (int i = 0; i < n; i++) {
        char r[220]; cpy(r, dir, sizeof r); cat(r, "/", sizeof r); cat(r, d[i].name, sizeof r);
        if (d[i].is_dir) lib_imgs(L, r, prof + 1); else if (jtc_es_imagen(r)) lib_anade_en(L, r, d[i].size, 0);
    }
    if (d) kfree(d);
}
static void lib_busca(void)                                              /* las pruebas: en el momento */
{
    roms_prepara();
    struct rmig m; if (roms_unifica(&m)) { char t[300]; rmig_aviso(&m, t, sizeof t); avisa(t); rec_cambia_raiz("/usuario/roms/", "/modelos/roms/"); }
    struct libscan L; memset(&L, 0, sizeof L);
    static struct juego J[LIB_MAX]; static char I[LIB_IMG_MAX][220]; L.j = J; L.img = I;
    lib_imgs(&L, roms_dir(), 0);
    lib_publica_en(&L);
}
static int lib_tick(void) { return 0; }
static int lib_encontradas(void) { return 0; }
static void lib_busca_ya(void) { lib_busca(); }
#endif
/* la lista nueva pasa a ser la biblioteca; las caratulas, de nuevo (lo de las carpetas y lo de al lado de cada ROM) */
static void lib_publica_en(struct libscan *L)
{
    jtc_vacia();
    int n = L->n < LIB_MAX ? L->n : LIB_MAX;
    for (int i = 0; i < n; i++) g_lib[i] = L->j[i];
    g_nlib = n;
    for (int i = 0; i < L->nimg; i++) (void)jtc_anade(L->img[i], 1);      /* SOMA_737: las de las carpetas y las de al lado de cada ROM */
    lib_recientes(0);
    vinc_aplica();                                                       /* SOMA_738: las elegidas a mano siguen */
    g_lib_hecha = 1; g_it_hecho = 0; ++g_ver;
    lib_lista_guarda();                                                  /* SOMA_737_LISTA_ROMS: la proxima vez se empieza por aqui */
    if (g_lib_aviso) lib_aviso();
    if (L->llena) {                                                      /* SOMA_895: antes, las que no cabian no salian y no se decia */
        char m[160]; m[0] = 0; cat(m, "Tu lista de juegos est\303\241 llena (", sizeof m); num(m, sizeof m, LIB_MAX); cat(m, "): ", sizeof m); num(m, sizeof m, L->llena);
        cat(m, L->llena == 1 ? " ROM no cabe." : " ROM no caben.", sizeof m); avisa_t(m, 1);
    }
}
static int lib_buscando(void)
{
#ifndef WEB_HOST_TEST
    return g_lb_estado != 0;
#else
    return 0;
#endif
}

/* ---------------------------------------------------------------- SOMA_737_LISTA_ROMS: la lista de tus ROM
 * Al abrir Consolas no se recorre nada: se lee esta lista (vacia la primera vez). Solo "Buscar ROM nuevas" (o "megadrive roms busca")
 * recorre las carpetas y los pendrives, y al acabar la lista se guarda de nuevo. Las ROM que abres, las que bajas y las que ordenas se
 * apuntan en ella sin buscar. Formato: "R<tab>bytes<tab>consola<tab>ruta" por ROM e "I<tab>ruta" por caratula del indice. */
#define LISTA_ROMS "/etc/juegoteca_roms.txt"
/* SOMA_738_ROM_DISCO: las ROM que elegiste a mano para un juego del catalogo ("V<tab>ficha<tab>ruta"): ganan a la que sale por el
 * nombre y siguen al volver a buscar */
#define VINC_MAX 256
static struct { char ruta[220]; int16_t cat; } g_vinc[VINC_MAX]; static int g_nvinc;
static void vinc_aplica(void)
{
    for (int v = 0; v < g_nvinc; v++) for (int i = 0; i < g_nlib; i++) if (iguales(g_lib[i].ruta, g_vinc[v].ruta)) g_lib[i].cat = g_vinc[v].cat;
}
/* g_lista_hay (md_app.c): hay lista guardada o ya se busco alguna vez */
struct lb_buf { char *d; uint32_t n, cap; };
static void lb_pon(struct lb_buf *b, const char *s) { while (*s && b->n + 1 < b->cap) b->d[b->n++] = *s++; }
static void lb_num(struct lb_buf *b, int64_t v)
{
    char t[24]; int k = 0; int neg = v < 0; uint64_t u = neg ? (uint64_t)(-v) : (uint64_t)v;
    do { t[k++] = (char)('0' + u % 10); u /= 10; } while (u && k < 22);
    if (neg) t[k++] = '-';
    while (k && b->n + 1 < b->cap) b->d[b->n++] = t[--k];
}
#ifndef WEB_HOST_TEST
/* SOMA_895_LISTA_32000: la lista (con 20.000 ROM, unos 5 MB) se escribe en un hilo aparte: antes la escribia el escritorio al acabar
 * la busqueda y cada 10 s mientras. Si llega otra antes de que acabe, se escribe solo la ultima. */
struct lg_trozo { char *d; uint32_t n; };
static struct lg_trozo *volatile g_lg_pend; static volatile int g_lg_hilo;
static void lg_hilo(void *x)
{
    (void)x;
    for (;;) {
        struct lg_trozo *t = (struct lg_trozo *)__atomic_exchange_n(&g_lg_pend, (struct lg_trozo *)0, __ATOMIC_ACQ_REL);
        if (!t) {
            __atomic_store_n(&g_lg_hilo, 0, __ATOMIC_RELEASE);
            if (!__atomic_load_n(&g_lg_pend, __ATOMIC_ACQUIRE) || __atomic_exchange_n(&g_lg_hilo, 1, __ATOMIC_ACQ_REL)) return;
            continue;
        }
        (void)vfs_write(LISTA_ROMS, t->d, t->n);
        kfree(t->d); kfree(t);
    }
}
static void lista_escribe_fondo(char *d, uint32_t n)
{
    struct lg_trozo *t = (struct lg_trozo *)kmalloc(sizeof *t);
    if (!t) { (void)vfs_write(LISTA_ROMS, d, n); kfree(d); return; }
    t->d = d; t->n = n;
    struct lg_trozo *viejo = (struct lg_trozo *)__atomic_exchange_n(&g_lg_pend, t, __ATOMIC_ACQ_REL);
    if (viejo) { kfree(viejo->d); kfree(viejo); }                        /* esa ya no hace falta: va la nueva */
    if (!__atomic_exchange_n(&g_lg_hilo, 1, __ATOMIC_ACQ_REL)) {
        struct tcb *h = thread_create("roms-lista", lg_hilo, 0);
        if (h) thread_set_prio(h, PRIO_FONDO);
        else {                                                           /* sin hilo: aqui mismo */
            struct lg_trozo *e = (struct lg_trozo *)__atomic_exchange_n(&g_lg_pend, (struct lg_trozo *)0, __ATOMIC_ACQ_REL);
            if (e) { (void)vfs_write(LISTA_ROMS, e->d, e->n); kfree(e->d); kfree(e); }
            __atomic_store_n(&g_lg_hilo, 0, __ATOMIC_RELEASE);
        }
    }
}
#endif
static void lib_lista_guarda(void)
{
    struct lb_buf b; b.n = 0; b.cap = 200u + (uint32_t)g_nlib * 250u + (uint32_t)jtc_n() * 230u;
    b.d = (char *)kmalloc(b.cap);
    if (!b.d) return;
    lb_pon(&b, "# SOMA_737: tus ROM (las que encontro \"Buscar ROM nuevas\" y las que abriste o bajaste) y las caratulas del indice\n");
    for (int i = 0; i < g_nlib; i++) { lb_pon(&b, "R\t"); lb_num(&b, g_lib[i].tam); lb_pon(&b, "\t"); lb_num(&b, g_lib[i].jt); lb_pon(&b, "\t"); lb_pon(&b, g_lib[i].ruta); lb_pon(&b, "\n"); }
    for (int i = 0; i < jtc_n(); i++) { lb_pon(&b, "I\t"); lb_pon(&b, jtc_ruta(i)); lb_pon(&b, "\n"); }
    for (int i = 0; i < g_nvinc; i++) { lb_pon(&b, "V\t"); lb_num(&b, g_vinc[i].cat); lb_pon(&b, "\t"); lb_pon(&b, g_vinc[i].ruta); lb_pon(&b, "\n"); }   /* SOMA_738 */
#ifndef WEB_HOST_TEST
    lista_escribe_fondo(b.d, b.n);                                       /* SOMA_895 */
#else
    (void)vfs_write(LISTA_ROMS, b.d, b.n);
    kfree(b.d);
#endif
    g_lista_hay = 1;
}
static int64_t lb_lee_num(char **p)
{
    char *s = *p; int neg = 0; int64_t v = 0;
    if (*s == '-') { neg = 1; s++; }
    while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0');
    if (*s == '\t') s++;
    *p = s; return neg ? -v : v;
}
/* la lista guardada pasa a ser la biblioteca (sin leer ninguna ROM) */
static void lib_lista_carga(void)
{
    g_nlib = 0; g_nvinc = 0; jtc_vacia();
    uint32_t n = 0; char *b = vfs_read_alloc(LISTA_ROMS, &n);
    g_lista_hay = b != 0;
    if (b) {
        for (char *l = b; *l; ) {
            char *f = l; while (*f && *f != '\n') f++;
            char c = *f; *f = 0;
            if (l[0] == 'R' && l[1] == '\t' && g_nlib < LIB_MAX) {
                char *q = l + 2; int64_t tam = lb_lee_num(&q); int64_t jt = lb_lee_num(&q);
                if (*q == '/' && sl(q) < sizeof g_lib[0].ruta && tam > 0 && tam <= 0xFFFFFFFFll && jt >= -1 && jt < JT_N) {
                    uint32_t hq = lib_hash(q);                           /* SOMA_739: con miles, por el hash */
                    int dup = 0; for (int i = 0; i < g_nlib && !dup; i++) dup = g_lib[i].h == hq && iguales(g_lib[i].ruta, q);
                    if (!dup) {
                        struct juego *j = &g_lib[g_nlib++]; j->h = hq;
                        cpy(j->ruta, q, sizeof j->ruta); md_base(q, j->nombre, sizeof j->nombre); j->tam = (uint32_t)tam;
                        j->jt = (int8_t)jt; j->cat = (int16_t)(jt >= 0 ? jt_busca((int)jt, q) : -1); j->cov = -1; j->cov_ver = 0;
                    }
                }
            } else if (l[0] == 'I' && l[1] == '\t' && l[2] == '/') (void)jtc_anade(l + 2, 1);
            else if (l[0] == 'V' && l[1] == '\t' && g_nvinc < VINC_MAX) {   /* SOMA_738 */
                char *q = l + 2; int64_t c = lb_lee_num(&q);
                if (*q == '/' && c >= 0 && c < JT_CATALOGO_MAX && sl(q) < sizeof g_vinc[0].ruta) { cpy(g_vinc[g_nvinc].ruta, q, sizeof g_vinc[0].ruta); g_vinc[g_nvinc++].cat = (int16_t)c; }
            }
            *f = c; l = *f ? f + 1 : f;
        }
        kfree(b);
    }
    vinc_aplica();
#ifndef WEB_HOST_TEST
    g_lib_medios = medios_version();
#endif
    g_lib_hecha = 1; g_it_hecho = 0; ++g_ver;
}
/* la biblioteca, si aun no esta: la de la lista (nunca se busca sola) */
static void lib_asegura(void) { if (!g_lib_hecha) lib_lista_carga(); }
/* una ROM que se abrio, se bajo o se movio: a la lista, sin buscar. 1 si entro */
static int lib_lista_pon(const char *r)
{
    lib_asegura();
    for (int i = 0; i < g_nlib; i++) if (iguales(g_lib[i].ruta, r)) return 0;
    int64_t tm = tam_archivo(r);
    if (tm <= 0) return 0;
    int antes = g_nlib;
    lib_anade(r, (uint64_t)tm, vfs_size(r) < 0);
    if (g_nlib == antes) return 0;
    g_it_hecho = 0; ++g_ver;
    lib_lista_guarda();
    return 1;
}
/* el indice de caratulas sin las que ya no estan (al quitar una elegida a mano) */
static void lib_reindexa_caratulas(void)
{
    int n = jtc_n();
    char (*t)[220] = n ? (char (*)[220])kmalloc((size_t)n * 220) : 0;
    if (n && !t) return;
    int k = 0;
    for (int i = 0; i < n; i++) { const char *r = jtc_ruta(i); if (!jtc_es_mia_ruta(r) || tam_archivo(r) > 0) cpy(t[k++], r, 220); }
    jtc_vacia();
    for (int i = 0; i < k; i++) (void)jtc_anade(t[i], 1);
    if (t) kfree(t);
    g_it_hecho = 0; ++g_ver;
}

/* SOMA_738_ROM_DISCO: la ROM r es la del juego cat (de la consola consola) del catalogo. 0 bien; si no, el porque en err */
static int lib_lista_vincula(const char *r, int ficha, int consola, char *err, uint32_t cap)
{
    lib_asegura();
    int k = -1, nueva = 0;
    for (int i = 0; i < g_nlib; i++) if (iguales(g_lib[i].ruta, r)) k = i;
    if (k < 0) {
        int64_t tm = tam_archivo(r);
        if (tm <= 0) { cpy(err, "No se puede leer ese archivo.", cap); return -1; }
        int antes = g_nlib;
        lib_anade(r, (uint64_t)tm, vfs_size(r) < 0);
        if (g_nlib == antes) { cpy(err, g_nlib >= LIB_MAX ? "Tu lista de juegos est\303\241 llena." : "Ese archivo no es una ROM que SOMA sepa jugar (ni un .zip con una dentro).", cap); return -1; }
        k = g_nlib - 1; nueva = 1;
    }
    if (consola >= 0 && g_lib[k].jt >= 0 && g_lib[k].jt != consola) {
        err[0] = 0; cat(err, "Esa ROM es de ", (int)cap); cat(err, jt_consola(g_lib[k].jt)->nombre, (int)cap); cat(err, ", no de ", (int)cap); cat(err, jt_consola(consola)->nombre, (int)cap); cat(err, ".", (int)cap);
        if (nueva) g_nlib--;
        return -1;
    }
    if (ficha >= 0) {
        int v = 0; while (v < g_nvinc && !iguales(g_vinc[v].ruta, r)) v++;
        if (v == g_nvinc && g_nvinc < VINC_MAX) g_nvinc++;
        if (v < VINC_MAX) { cpy(g_vinc[v].ruta, r, sizeof g_vinc[v].ruta); g_vinc[v].cat = (int16_t)ficha; }
        g_lib[k].cat = (int16_t)ficha;
    }
    g_it_hecho = 0; ++g_ver;
    lib_lista_guarda();
    return 0;
}
