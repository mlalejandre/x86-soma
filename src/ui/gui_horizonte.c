/* gui_horizonte.c: SOMA Horizonte, la capa nueva del escritorio (serie de parches 468 en adelante).
 * NO se compila por separado: lo incluye src/ui/gui.c al final de los archivos del escritorio (usa su estado y sus funciones).
 * La logica pura esta en las cabeceras horizonte_*.h, con pruebas del anfitrion en tests/test_hz_*.c.
 *
 * SOMA_470_HZ_IDENT: cada ventana tiene un numero fijo (wid, en struct her_win_node) que se le da al nacer en her_open_app, viaja
 * con ella al apartarla y traerla, y no se reutiliza. Aqui estan las unicas formas de pasar de un wid a una ventana, el registro
 * de uso reciente y dos herramientas de diagnostico: 'escritorio ventanas' y 'escritorio prueba todas'. */
#include "horizonte_mru.h"
#include "avisos.h"                                          /* SOMA_609_AVISOS */
#include "bateria_aviso.h"                                   /* SOMA_615_BATERIA */

static struct hz_mru her_mru;

/* SOMA_480_HZ_PULIDO: el icono de cada aplicacion (el vectorial del escritorio, con su color) en pequeno, rasterizado al tamano
 * exacto (sin escalar: nitido) y guardado. Lo usan la barra, Inicio, la lista, Alt+Tab, las pestanas y el titulo con Horizonte. */
#define HZ_ICO_TAM 7
static const uint8_t hz_ico_tam[HZ_ICO_TAM] = { 14, 16, 18, 20, 28, 32, 36 };   /* SOMA_772_DOCK: + 32 y 36 (el dock) */
static uint32_t *hz_ico_cache[HER_DOCK_ITEM_COUNT][HZ_ICO_TAM];
static int hz_icono_dock(int i, int32_t cx, int32_t cy, int D, uint32_t brillo)
{
    if (i < 0 || i >= HER_DOCK_ITEM_COUNT) return 0;
    int t = 0; while (t < HZ_ICO_TAM - 1 && hz_ico_tam[t] < D) ++t;
    D = hz_ico_tam[t];
    if (!hz_ico_cache[i][t]) {
        uint32_t *b = (uint32_t *)kmalloc((size_t)D * (size_t)D * sizeof(uint32_t));
        if (!b) return 0;
        her_icon_render(her_dock_items[i].icon, her_dock_items[i].color, D, b);
        hz_ico_cache[i][t] = b;
    }
    volatile uint32_t *buf = fb_get_buffer();
    int32_t W = (int32_t)fb_get_width(), Hh = (int32_t)fb_get_height();
    if (!buf) return 0;
    const uint32_t *spr = hz_ico_cache[i][t];
    int32_t x0 = cx - D / 2, y0 = cy - D / 2;
    int32_t za = 0, zb = 0, zc = W, zd = Hh; (void)fb_zona_rect(&za, &zb, &zc, &zd);   /* SOMA_807: dentro de la zona (mezcla con lo de debajo) */
    for (int y = 0; y < D; ++y) {
        int32_t py = y0 + y; if (py < 0 || py >= Hh || py < zb || py >= zd) continue;
        volatile uint32_t *dst = buf + (uint32_t)py * (uint32_t)W;
        for (int x = 0; x < D; ++x) {
            int32_t px = x0 + x; if (px < 0 || px >= W || px < za || px >= zc) continue;
            uint32_t p = spr[y * D + x], al = ((p >> 24) * brillo) >> 8;
            if (al) dst[px] = icon_blend(dst[px], (al << 24) | (p & 0x00FFFFFFu)) & 0x00FFFFFFu;
        }
    }
    fb_damage(x0, y0, D, D);
    return 1;
}
static int hz_icono_app(enum app_mode app, int32_t cx, int32_t cy, int D, uint32_t brillo) { return hz_icono_dock(her_catalogo_indice(app), cx, cy, D, brillo); }
/* SOMA_480_HZ_PULIDO: pie de las superficies con las teclas dibujadas como teclas (y las flechas como flechas) en vez de texto */
struct hz_pie_it { const char *tecla, *que; };
static void hz_pie(int32_t cx, int32_t cy, const struct hz_pie_it *it, int n);   /* al final */
static int hz_soma_lista;                                /* SOMA_478_HZ_SOMA: SOMA termino con otra ventana delante y aun no se ha mirado */
static int hz_soma_parando;                              /* SOMA_478_HZ_SOMA: se ha pedido parar y aun no ha bajado */
static int hz_ncol;                                      /* SOMA_476_HZ_COLUMNAS: columnas del reparto (0 = sin calcular) */
static int32_t hz_cortes[HZ_COL_MAX];                    /* x de separacion entre columnas */
static int hz_col_previa;                                /* arrastrando: 1..3 la columna que se ofrece; 0 ninguna */
static int hz_sep_k;                                     /* arrastrando el separador k (1..2); 0 no */
static volatile int gui_res_req;                         /* definicion provisional: la de verdad esta en gui.c, mas abajo */
static uint64_t hz_cierre_ms;                            /* cuando se cerro la ultima superficie de Horizonte (SOMA_472_HZ_CAMPO) */
static int gui_desktop_live;                             /* definicion provisional: la de verdad esta en gui.c, mas abajo */

static int her_wid_visible(uint32_t wid)                 /* indice en her_windows o -1 */
{
    if (!wid) return -1;
    for (int i = 0; i < her_num_windows; ++i) if (her_windows[i].wid == wid) return i;
    return -1;
}
static int her_wid_apartada(uint32_t wid)                /* indice en her_minimized o -1 */
{
    if (!wid) return -1;
    for (int i = 0; i < her_min_count; ++i) if (her_minimized[i].wid == wid) return i;
    return -1;
}
static int her_wid_viva(uint32_t wid) { return her_wid_visible(wid) >= 0 || her_wid_apartada(wid) >= 0; }

/* en cada vuelta del bucle: la ventana de arriba es la ultima usada; las que ya no existen salen del registro */
static void her_mru_tick(void)
{
    if (her_num_windows > 0) hz_mru_usa(&her_mru, her_windows[her_num_windows - 1].wid);
    if (her_mru.n > her_num_windows + her_min_count) hz_mru_limpia(&her_mru, her_wid_viva);
    if (her_mru.n < her_num_windows + her_min_count) {      /* abiertas sin usar (desde una orden, el agente): al final, de arriba abajo */
        for (int i = her_num_windows - 1; i >= 0; --i) hz_mru_anade(&her_mru, her_windows[i].wid);
        for (int i = 0; i < her_min_count; ++i) hz_mru_anade(&her_mru, her_minimized[i].wid);
    }
}

/* nombre de una ventana para listas y fichas: el de la aplicacion y, si tiene, el de su documento o su numero de terminal */
static void her_win_nombre(const struct her_win_node *v, char *out, uint32_t max)
{
    uint32_t p = 0;
    const char *a = gui_app_title((int)v->app);
    if (v->app == APP_SOMA_APP) a = gui_soma_win_get_title();
    while (a && *a && p + 1 < max) out[p++] = *a++;
    if (her_multi_app(v->app) && v->app != APP_TERMINAL_SHELL) {
        const char *f = her_inst_name(v->app, v->term_slot);
        if (f && f[0]) { const char *s = " - "; while (*s && p + 1 < max) out[p++] = *s++; while (*f && p + 1 < max) out[p++] = *f++; }
    } else if (v->app == APP_TERMINAL_SHELL && v->term_slot > 1) {
        if (p + 4 < max) { out[p++] = ' '; if (v->term_slot >= 10) out[p++] = (char)('0' + v->term_slot / 10); out[p++] = (char)('0' + v->term_slot % 10); }
    }
    out[p] = 0;
}

/* ---- peticiones de otros hilos (la orden escritorio): las atiende el bucle del escritorio, que es el dueno de las ventanas ---- */
static volatile int hz_pet, hz_pet_hecha;
static char hz_pet_arg[64];                              /* SOMA_473_HZ_VENTANAS: «N accion» o «deshacer» */
static char *hz_pet_out; static uint32_t hz_pet_max;
static void hz_put(uint32_t *p, const char *t) { while (t && *t && *p + 1 < hz_pet_max) hz_pet_out[(*p)++] = *t++; hz_pet_out[*p] = 0; }
static void hz_num(uint32_t *p, uint32_t v) { char b[12]; int n = 0; do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v && n < 11); while (n) { char c[2] = { b[--n], 0 }; hz_put(p, c); } }

static int hz_soma_estado(void);                         /* SOMA_474_HZ_ABIERTO: al final */
static void hz_lista_barra(uint32_t *p);                 /* SOMA_909_BARRA_GRUPOS: al final */
static int hz_soma_estado_c(void) { return hz_soma_estado(); }
static void hz_lista_ventanas(void)
{
    uint32_t p = 0; char nm[96];
    hz_put(&p, "Ventanas: "); hz_num(&p, (uint32_t)her_num_windows); hz_put(&p, " a la vista, "); hz_num(&p, (uint32_t)her_min_count); hz_put(&p, " apartadas");
    hz_put(&p, " (caben "); hz_num(&p, HER_MAX_WINDOWS); hz_put(&p, " y "); hz_num(&p, HER_MINIMIZED_MAX); hz_put(&p, ")\n");   /* SOMA_805_VENTANAS_DE_SOBRA */
    {   size_t u, t; uint32_t ss; gui_bc_memoria(&u, &t, &ss);
        hz_put(&p, "  copias de las ventanas: "); hz_num(&p, (uint32_t)(u >> 20)); hz_put(&p, " MiB de "); hz_num(&p, (uint32_t)(t >> 20)); hz_put(&p, " MiB");
        if (ss) { hz_put(&p, "; sin sitio "); hz_num(&p, ss); hz_put(&p, " veces (esas se pintan enteras)"); }
        hz_put(&p, "\n"); }
    for (int i = her_num_windows - 1; i >= 0; --i) {
        const struct her_win_node *v = &her_windows[i];
        her_win_nombre(v, nm, sizeof nm);
        hz_put(&p, "  #"); hz_num(&p, v->wid); hz_put(&p, "  "); hz_put(&p, nm); hz_put(&p, "  ("); hz_num(&p, v->x); hz_put(&p, ","); hz_num(&p, v->y);
        hz_put(&p, " "); hz_num(&p, v->w); hz_put(&p, "x"); hz_num(&p, v->h); hz_put(&p, ")"); if (i == her_num_windows - 1) hz_put(&p, " activa");
        if (v->max) hz_put(&p, " maximizada");               /* SOMA_473_HZ_VENTANAS */
        if (v->col) { hz_put(&p, " columna "); hz_put(&p, v->col == 1 ? "izquierda" : v->col == 3 ? "derecha" : "centro"); }   /* SOMA_476_HZ_COLUMNAS */
        if (hz_tapada_en_pila(i)) hz_put(&p, " en-pila-debajo");   /* SOMA_477_HZ_PILAS */
        if (her_borde_ocupada(v)) hz_put(&p, " trabajando");  /* SOMA_474_HZ_ABIERTO */
        if (her_inst_dirty(v->app, v->term_slot)) hz_put(&p, " sin-guardar");
        hz_put(&p, "\n");
    }
    for (int i = 0; i < her_min_count; ++i) {
        her_win_nombre(&her_minimized[i], nm, sizeof nm);
        hz_put(&p, "  #"); hz_num(&p, her_minimized[i].wid); hz_put(&p, "  "); hz_put(&p, nm); hz_put(&p, "  (apartada)");
        if (her_minimized[i].app == APP_YOUTUBE) hz_put(&p, " video-en-pausa");          /* SOMA_474_HZ_ABIERTO */
        if (her_inst_dirty(her_minimized[i].app, her_minimized[i].term_slot)) hz_put(&p, " sin-guardar");
        hz_put(&p, "\n");
    }
    hz_lista_barra(&p);                                      /* SOMA_909_BARRA_GRUPOS: las fichas de la barra y la vista previa */
    {   int se = hz_soma_estado_c();                         /* SOMA_474_HZ_ABIERTO */
        hz_put(&p, "  SOMA: "); hz_put(&p, se == 2 ? "leyendo en voz alta\n" : se == 1 ? "trabajando\n" : "libre\n"); }
    hz_put(&p, "  uso reciente:"); for (int i = 0; i < her_mru.n; ++i) { hz_put(&p, " #"); hz_num(&p, her_mru.id[i]); } hz_put(&p, "\n");
    {                                                        /* SOMA_471_HZ_BARRA: ninguna ventana visible bajo la barra */
        struct hz_rect a = hz_area_util(fb_get_width(), fb_get_height()); int fuera = 0;
        for (int i = 0; i < her_num_windows; ++i) if ((int32_t)(her_windows[i].y + her_windows[i].h) > a.y + a.h || (int32_t)her_windows[i].y < a.y || (int32_t)(her_windows[i].x + her_windows[i].w) > a.x + a.w) fuera++;   /* SOMA_489_HZ_UNICO: y por arriba */
        hz_put(&p, "  Horizonte: barra "); hz_put(&p, hz_barra_arriba ? "arriba" : "abajo"); hz_put(&p, " de "); hz_num(&p, (uint32_t)hz_barra_alto(fb_get_height())); hz_put(&p, " px; ");
        if (fuera) { hz_num(&p, (uint32_t)fuera); hz_put(&p, " ventana(s) bajo la barra\n"); } else hz_put(&p, "todas las ventanas en el area util\n");
    }
}

/* 'escritorio prueba todas': cada aplicacion del escritorio (las del inventario, menos el asistente, que no es una ventana) se
 * abre, se pinta, se aparta, se trae, se vuelve a pintar y se cierra, dos veces; la segunda se mide la memoria. Comprueba tambien
 * que la ventana conserva su wid al apartarla y traerla. Es la prueba de regresion de la serie Horizonte. */
static void hz_prueba_todas(uint32_t cw, uint32_t ch)
{
    uint32_t p = 0; int malas = 0, total = 0;
    hz_put(&p, "Prueba de todas las aplicaciones: abrir, apartar, traer y cerrar\n");
    for (int d = 0; d < HER_DOCK_ITEM_COUNT; ++d) {
        enum app_mode app = her_dock_items[d].app;
        if (app == APP_PRIMEROS) continue;
        if (her_num_windows >= HER_MAX_WINDOWS - 1 || her_min_count >= HER_MINIMIZED_MAX - 1) { hz_put(&p, "  (no quedan ventanas libres: cierra alguna)\n"); break; }
        if (!her_multi_app(app) && (her_find_window(app) >= 0 || her_find_minimized(app) >= 0)) {   /* abierta por la persona: no se toca */
            hz_put(&p, "  "); hz_put(&p, gui_app_title((int)app)); hz_put(&p, ": se omite (ya estaba abierta)\n");
            continue;
        }
        total++;
        const char *fallo = 0; int64_t delta = 0, ajeno = 0;
        for (int vuelta = 0; vuelta < 2 && !fallo; ++vuelta) {
            size_t u0 = 0, f0 = 0, u1 = 0, f1 = 0; kheap_stats(&u0, &f0);
            her_duenos_antes();                             /* SOMA_542_PRUEBA_DUENOS: lo de otras aplicaciones no cuenta */
            int antes = her_num_windows;
            her_open_app(app, cw, ch);
            if (her_num_windows != antes + 1) { fallo = "NO SE ABRIO"; break; }
            int idx = her_num_windows - 1;
            uint32_t wid = her_windows[idx].wid;
            if (!wid || her_windows[idx].app != app) { fallo = "sin n\303\272mero de ventana"; break; }
            her_refresh_all();
            her_minimize_window(idx);
            int mi = her_wid_apartada(wid);
            if (mi < 0 || her_wid_visible(wid) >= 0) { fallo = "NO SE APARTO"; break; }
            her_restore_minimized(mi);
            idx = her_wid_visible(wid);
            if (idx < 0 || her_wid_apartada(wid) >= 0) { fallo = "NO SE TRAJO"; break; }
            her_refresh_all();
            her_minimize_window(idx);
            mi = her_wid_apartada(wid);
            if (mi < 0) { fallo = "NO SE APARTO (2)"; break; }
            her_kill_minimized(mi);
            if (her_wid_viva(wid)) { fallo = "NO SE CERRO"; break; }
            hz_mru_quita(&her_mru, wid);
            kheap_stats(&u1, &f1);
            ajeno = her_duenos_ajeno(app);
            delta = (int64_t)u1 - (int64_t)u0 - ajeno;
            thread_sleep(2);                                /* cede la CPU: los hilos de las aplicaciones y el vigilante */
        }
        int fuga = !fallo && delta > 65536;
        if (fallo || fuga) malas++;
        hz_put(&p, "  "); hz_put(&p, gui_app_title((int)app)); hz_put(&p, ": ");
        if (fallo) { hz_put(&p, fallo); hz_put(&p, "  <- REVISAR\n"); continue; }
        hz_put(&p, "ok | memoria al cerrar ");
        if (delta < 0) { hz_put(&p, "-"); hz_num(&p, (uint32_t)(-delta)); } else { hz_put(&p, "+"); hz_num(&p, (uint32_t)delta); }
        if (ajeno > 65536 || ajeno < -65536) {                  /* SOMA_542_PRUEBA_DUENOS: se dice, pero no cuenta */
            hz_put(&p, " B (otras aplicaciones "); if (ajeno < 0) { hz_put(&p, "-"); hz_num(&p, (uint32_t)(-ajeno / 1024)); } else { hz_put(&p, "+"); hz_num(&p, (uint32_t)(ajeno / 1024)); }
            hz_put(&p, fuga ? " KiB, no cuenta)  <- NO VUELVE\n" : " KiB, no cuenta)\n");
        } else
        hz_put(&p, fuga ? " B  <- NO VUELVE\n" : " B\n");
    }
    int hc = kheap_check();
    hz_put(&p, "  aplicaciones: "); hz_num(&p, (uint32_t)total); hz_put(&p, " | integridad del heap: "); hz_put(&p, hc == 0 ? "correcta\n" : "DANADA\n");
    hz_put(&p, (malas || hc) ? "RESULTADO: revisar las lineas marcadas\n" : "RESULTADO: correcto (todas se abren, se apartan, se traen y se cierran)\n");
}

static void hz_accion_ventana(uint32_t cw, uint32_t ch);   /* SOMA_473_HZ_VENTANAS, mas abajo */
static void hz_columna_consola(uint32_t cw, uint32_t ch);  /* SOMA_476_HZ_COLUMNAS, mas abajo */
static void hz_prueba_horizonte(uint32_t cw, uint32_t ch); /* SOMA_479_HZ_VALIDA, mas abajo */
static void hzp_prueba(uint32_t W, uint32_t H);           /* SOMA_484_HZ_PANEL: gui_panel.c */
static void hz_atiende_peticion(uint32_t cw, uint32_t ch)
{
    int t = hz_pet;
    if (!t) return;
    if (t == 1) hz_lista_ventanas();
    else if (t == 2) hz_prueba_todas(cw, ch);
    else if (t == 3) hz_accion_ventana(cw, ch);
    else if (t == 5) hz_columna_consola(cw, ch);             /* SOMA_476_HZ_COLUMNAS */
    else if (t == 6) hz_prueba_horizonte(cw, ch);            /* SOMA_479_HZ_VALIDA */
    else if (t == 7) hzp_prueba(cw, ch);                      /* SOMA_484_HZ_PANEL: escritorio lateral prueba */
    hz_pet = 0; hz_pet_hecha = 1;
}

/* desde otro hilo: pide al escritorio que haga `tipo` y espera (como mucho 120 s). 0 bien, -1 sin escritorio, -2 sin respuesta */
int gui_hz_peticion_arg(int tipo, const char *arg, char *out, uint32_t max)
{
    uint32_t i = 0; while (arg && arg[i] && i + 1 < sizeof hz_pet_arg) { hz_pet_arg[i] = arg[i]; i++; } hz_pet_arg[i] = 0;
    return gui_hz_peticion(tipo, out, max);
}
int gui_hz_peticion(int tipo, char *out, uint32_t max)
{
    if (!gui_desktop_live || !out || max < 64) return -1;
    out[0] = 0; hz_pet_out = out; hz_pet_max = max; hz_pet_hecha = 0; hz_pet = tipo;
    for (int t = 0; t < 1200 && !hz_pet_hecha; ++t) thread_sleep(100);
    if (!hz_pet_hecha) { hz_pet = 0; return -2; }
    return 0;
}

/* ===================================================================================================================
 * SOMA_471_HZ_BARRA: la barra de Horizonte. Unico elemento permanente: abajo, de lado a lado, siempre en el mismo orden
 *   [ ¿Que quieres hacer? ] [ fichas de lo abierto (+N) ]      [ orbe SOMA ] [ red ] [ hora ] [ ? ] [ apagar ]
 * Se enciende con 'escritorio horizonte on' (linea HORIZONTE 1 de /etc/escritorio.conf). Apagada, nada de esto se dibuja ni
 * recibe eventos, y el escritorio es exactamente el de antes. Encendida, las ventanas viven en el area util (encima de la barra):
 * asi ninguna aplicacion la pisa al repintarse sola. La geometria esta en horizonte_geom.h (una sola fuente para dibujo y clics).
 * =================================================================================================================== */
static volatile int hz_super_pedido;                     /* el campo de la barra pide lo mismo que la tecla Windows */
static volatile int hz_barra_pedida;                     /* SOMA_489_HZ_UNICO: 1 barra arriba, 2 abajo (lo pide Ajustes o la orden; lo hace el bucle) */
static volatile int hz_abierto_pedido;                   /* SOMA_474_HZ_ABIERTO: 'escritorio abierto' */
static volatile int hz_ayuda_pedida;                     /* SOMA_475_HZ_TECLAS: F1 o la «?» de la barra; 'escritorio ayuda' */
static int hz_columna_pon(int vi, int lado, uint32_t W, uint32_t H);   /* lado: 1 izquierda, 2 centro, 3 derecha */
static int hz_columna_suelta(int vi, uint32_t W, uint32_t H);
static void hz_col_flota(struct her_win_node *v, struct hz_rect a);   /* SOMA_477_HZ_PILAS */
static int hz_tapada_en_pila(int i);
static void hz_ayuda(void);
static void hz_cajon_abre(enum app_mode app, struct hz_rect ancla, uint32_t W, uint32_t H);   /* SOMA_507_CAJONES: gui_cajon.c */
static void hz_cajon_abre_ex(enum app_mode app, struct hz_rect ancla, uint32_t W, uint32_t H, int redes);   /* SOMA_604 */
static void hz_cajon_recoge(void);
static int hz_cajon_de(enum app_mode app, uint32_t W, uint32_t H);   /* SOMA_568_BARRA_CAJONES: gui_cajon.c */
static int hz_rescate(uint32_t W, uint32_t H);
static void hzp_letra_previa(char c);                    /* SOMA_951_USO_DIARIO (gui_panel.c) */
static void hz_alttab(uint32_t W, uint32_t H);
static int hz_alt_abajo(void);

#define HZ_GRUPO_MAX 8                                   /* SOMA_909_BARRA_GRUPOS: ventanas de un grupo que se recuerdan (en la vista previa) */
struct hz_ficha { uint32_t wid; int apartada, activa; enum app_mode app; char nombre[64];
                  int nm; uint32_t mw[HZ_GRUPO_MAX]; };   /* SOMA_909: ventanas de la misma aplicacion juntas (nm >= 2), por orden de apertura */
static void hz_deshacer_dibuja(uint32_t W, uint32_t H);  /* SOMA_473_HZ_VENTANAS, mas abajo */
static int hz_pv_abierta;                                /* SOMA_909_BARRA_GRUPOS: la vista previa esta a la vista (al final) */
static uint32_t hz_pv_cand; static int hz_pv_cand_app = -1, hz_pv_bloq;   /* la ficha bajo el raton (wid y aplicacion) y si se acaba de pulsar */
static void hz_previa_cierra(void);
static int hz_previa_clic(int32_t mx, int32_t my);
static void hz_previa_dibuja(uint32_t W, uint32_t H);
static int hz_previa_tick(uint32_t W, uint32_t H);
static void hz_mini_toma(int vi);
static int hz_deshacer_clic(int32_t mx, int32_t my, uint32_t W, uint32_t H);

/* fichas de lo abierto (visibles y apartadas) en orden de apertura: el orden no cambia al usarlas */
static int hz_fichas(struct hz_ficha *f, int max)
{
    int n = 0;
    for (int i = 0; i < her_num_windows && n < max; ++i) {
        f[n].wid = her_windows[i].wid; f[n].apartada = 0; f[n].activa = (i == her_num_windows - 1); f[n].app = her_windows[i].app;
        f[n].nm = 1; f[n].mw[0] = f[n].wid;
        her_win_nombre(&her_windows[i], f[n].nombre, sizeof f[n].nombre); n++;
    }
    for (int i = 0; i < her_min_count && n < max; ++i) {
        f[n].wid = her_minimized[i].wid; f[n].apartada = 1; f[n].activa = 0; f[n].app = her_minimized[i].app;
        f[n].nm = 1; f[n].mw[0] = f[n].wid;
        her_win_nombre(&her_minimized[i], f[n].nombre, sizeof f[n].nombre); n++;
    }
    for (int i = 1; i < n; ++i) { struct hz_ficha t = f[i]; int j = i - 1; while (j >= 0 && f[j].wid > t.wid) { f[j + 1] = f[j]; --j; } f[j + 1] = t; }
    return n;
}

static void hz_hora(char *out)                           /* HH:MM de la hora local */
{
    hst_leer();
    for (int i = 0; i < 5; ++i) out[i] = hst.hora[i];
    out[5] = 0;
}

static int hz_fichas(struct hz_ficha *f, int max);
static int hz_fichas_pila(struct hz_ficha *f, int n);
static int hz_fichas_agrupa(struct hz_ficha *f, int n);   /* SOMA_909_BARRA_GRUPOS */
static int32_t hz_soma_ancho(void);                     /* SOMA_478_HZ_SOMA, al final */   /* SOMA_477_HZ_PILAS: una ficha por pila (al final) */
static void hz_geom_base(uint32_t W, uint32_t H, struct hz_barra_g *g);
static void hz_barra_corre(uint32_t W, uint32_t H, struct hz_barra_g *g);   /* SOMA_938_BARRA_ESCONDIDA, mas abajo */
/* la barra de ahora: SOMA_938_BARRA_ESCONDIDA: con cada solapa donde se ve (escondida, fuera de la pantalla: no se puede pulsar) */
static void hz_geom_actual(uint32_t W, uint32_t H, struct hz_barra_g *g)
{
    hz_geom_base(W, H, g);
    hz_barra_corre(W, H, g);
}
static void hz_geom_base(uint32_t W, uint32_t H, struct hz_barra_g *g)
{
    char hora[6]; hz_hora(hora);
    int32_t th = si_text_w(hora, 13, 1);
    { uint32_t u = perm_en_uso(); hz_geom_priv_n = (int)((u & 1) + ((u >> 1) & 1) + ((u >> 2) & 1)); }   /* SOMA_604_PERMISOS */
    hz_geom_bat = hst.bateria >= 0;                          /* SOMA_615_BATERIA: hz_hora acaba de leer el estado */
    hz_barra_geom(W, H, hz_soma_ancho(), th, g);             /* SOMA_478_HZ_SOMA: sitio para «SOMA · respuesta lista» */
    if (g->soma_texto) {                                     /* si el dock no cabe, el texto de SOMA cede su sitio (queda el orbe) */
        struct hz_ficha f[HZ_FICHAS_MAX]; int n = hz_fichas_pila(f, hz_fichas_agrupa(f, hz_fichas(f, HZ_FICHAS_MAX)));   /* SOMA_477_HZ_PILAS, SOMA_909 */
        int32_t total = 2 * HZ_DOCK_PAD + n * (g->fichas.h + 8 + HZ_DOCK_GAP) + 2 * HZ_SOLAPA_F;   /* SOMA_921_BARRA_FLOTANTE: los iconos del dock */
        if (total > g->fichas.w) hz_barra_geom(W, H, -1, th, g);
    }
}

/* SOMA_909_BARRA_GRUPOS: las ventanas de la misma aplicacion (varias Terminales, varios Blocs...) van en una sola ficha, en el sitio
 * de la primera que se abrio: con el nombre de la aplicacion y cuantas son. Activa si lo es alguna; apartada si lo estan todas. La
 * ventana que la representa (wid) es la activa o, si no, la que estuvo delante mas recientemente (la mas alta de las que se ven) o,
 * si todas estan apartadas, la ultima que se aparto. 'escritorio agrupar off' lo deja como antes (una ficha por ventana). */
int hz_agrupar = 1, hz_agrupar_previa = 1;              /* 'escritorio agrupar on|off', 'escritorio vista previa on|off' */
static int hz_fichas_agrupa(struct hz_ficha *f, int n)
{
    if (!hz_agrupar) return n;
    int m = 0;
    for (int i = 0; i < n; ++i) {
        int j = 0; while (j < m && f[j].app != f[i].app) ++j;
        if (j == m) { f[m++] = f[i]; continue; }
        struct hz_ficha *g = &f[j];                          /* se junta con la primera de su aplicacion */
        if (g->nm < HZ_GRUPO_MAX) g->mw[g->nm] = f[i].wid;
        g->nm++;
        if (f[i].activa) { g->activa = 1; g->wid = f[i].wid; }
        else if (!g->activa) {
            int vi = her_wid_visible(f[i].wid), vg = her_wid_visible(g->wid);
            if (vi >= 0 && (vg < 0 || vi > vg)) g->wid = f[i].wid;           /* la que se ve mas arriba */
            else if (vi < 0 && vg < 0) g->wid = f[i].wid;                   /* todas apartadas: la ultima */
        }
        g->apartada = g->apartada && f[i].apartada;
    }
    for (int j = 0; j < m; ++j) if (f[j].nm >= 2) {               /* el nombre: el de la aplicacion (el numero va en un circulo) */
        const char *a = gui_app_title((int)f[j].app); uint32_t q = 0;
        while (a && *a && q + 1 < sizeof f[j].nombre) f[j].nombre[q++] = *a++;
        f[j].nombre[q] = 0;
    }
    return m;
}
static int hz_ficha_tiene(const struct hz_ficha *f, uint32_t wid) { for (int k = 0; k < f->nm && k < HZ_GRUPO_MAX; ++k) if (f->mw[k] == wid) return 1; return f->wid == wid; }
/* reparto de las fichas de ahora; devuelve cuantas hay (n) y cuantas se ven (*vis).
 * SOMA_921_BARRA_FLOTANTE: cada ficha es un icono del dock de lo abierto, centrado en la pantalla; hz_dock_r, la solapa del dock */
static struct hz_rect hz_dock_r;
static int hz_fichas_geom(const struct hz_barra_g *g, struct hz_ficha *f, struct hz_rect *r, struct hz_rect *mas, int *vis)
{
    int n = hz_fichas_pila(f, hz_fichas_agrupa(f, hz_fichas(f, HZ_FICHAS_MAX)));   /* SOMA_909_BARRA_GRUPOS: antes que las pilas (las pestanas de la Terminal tambien van juntas) */
    *vis = hz_dock_reparto(g->fichas, n, g->fichas.h, g->barra.x + g->barra.w / 2, r, mas, &hz_dock_r);
    hz_dock_r.y = g->fichas.y - (g->barra.h - g->fichas.h) / 2; hz_dock_r.h = g->barra.h;   /* la solapa ocupa el alto de la barra (SOMA_938: y se corre con las fichas) */
    return n;
}

/* ==== SOMA_938_BARRA_ESCONDIDA: las solapas de la barra se esconden como el dock de abajo ====
 * Con hz_barra_auto (lo de siempre), las ventanas tienen toda la pantalla. Cada solapa (SOMA, el dock de lo abierto, el estado) se
 * ve mientras ninguna ventana le tape el sitio (como el dock de abajo con «Ocultar si una ventana lo tapa»; los cajones de la barra
 * no cuentan: cuelgan de ella); si la tapan, se mete en el borde y queda una pestana pequena. El raton en el borde, a lo ancho de su
 * sitio, o sobre la pestana la saca por encima de la ventana (y se vuelve a meter 350 ms despues de que el raton se aleje); con el
 * dedo, tocar cerca del borde. Sale y se mete en 180 ms (sin animacion si «movimiento» esta apagado).
 * Con el panel de SOMA abierto, la solapa de SOMA se esconde siempre (tambien con la barra fija): el panel sale del borde y la tapa.
 * La barra se dibuja encima de las ventanas, sin el fondo entre las solapas y sin guardar copia (lo de debajo es una ventana); lo
 * que la repinta sola (la hora, el raton por encima) recompone su franja (hz_barra_repinta). */
#define HZB_ANIM_MS 180u
extern int hz_mov_on;                                    /* SOMA_498_MOVIMIENTO, mas abajo */
extern uint32_t mouse_tactil_marcos;                     /* SOMA_617_TACTIL (mouse.c): fotogramas del dedo */
static int32_t hz_cj_suave(uint64_t t, uint32_t dur);    /* los cajones, mas abajo */
static struct hz_rect hzb_base[HZB_N];                   /* el sitio de cada solapa sin esconder (de la ultima geometria) */
static int hzb_obj[HZB_N] = { 1, 1, 1 };                 /* se tiene que ver */
static uint64_t hzb_anim[HZB_N];                         /* cuando empezo a salir o a meterse (0 = quieta) */
static int hzb_desde[HZB_N]; static uint32_t hzb_dur[HZB_N];   /* SOMA_945_DOCKS_SUAVES: de donde salio y cuanto dura */
static uint64_t hzb_borde[HZB_N];                        /* SOMA_945: cuando llego el raton al borde (0 = no esta) */
int arr_activo(void);                                    /* gui_arrastre.c (SOMA_764) */
static int hzb_llamado[HZB_N];                           /* el raton (o el dedo) la ha sacado */
static uint64_t hzb_suelta[HZB_N];                       /* cuando se alejo el raton */
static uint32_t hzb_tac_marcos; static uint64_t hzb_tac_t;   /* fotogramas de la pantalla tactil ya vistos y cuando llego el ultimo */
/* el dedo esta (o acaba de estar) en la pantalla tactil: un clic de ahora es suyo */
static int hzb_dedo(void)
{
    uint32_t m = mouse_tactil_marcos; uint64_t t = timer_get_uptime_ms();
    if (m != hzb_tac_marcos) { hzb_tac_marcos = m; hzb_tac_t = t; }
    return hzb_tac_t && t - hzb_tac_t < 500u;
}
/* 0..1024: cuanto se ve la solapa p */
static int hzb_fraccion(int p)
{
    if (!hzb_anim[p]) return hzb_obj[p] ? 1024 : 0;
    uint64_t d = timer_get_uptime_ms() - hzb_anim[p];
    uint32_t dur = hzb_dur[p] ? hzb_dur[p] : HZB_ANIM_MS;
    if (d >= dur) { hzb_anim[p] = 0; return hzb_obj[p] ? 1024 : 0; }
    return hz_anim_frac(hzb_desde[p], hzb_obj[p] ? 1024 : 0, hz_cj_suave(d, dur));   /* SOMA_945: desde donde estaba */
}
/* las solapas van encima de las ventanas (y no hay franja de la barra debajo) */
static int hz_barra_sobre(void) { return hz_barra_auto && her_num_windows > 0 && !gui_bloqueo_activo && !gui_pp_activo; }
static void hz_barra_corre(uint32_t W, uint32_t H, struct hz_barra_g *g)
{
    hzb_base[HZB_SOMA] = g->soma; hzb_base[HZB_ESTADO] = g->estado;
    {   struct hz_ficha f[HZ_FICHAS_MAX]; struct hz_rect r[HZ_FICHAS_MAX], mas; int vis;
        int n = hz_fichas_geom(g, f, r, &mas, &vis);
        struct hz_rect z = { 0, 0, 0, 0 };
        hzb_base[HZB_DOCK] = n > 0 ? hz_dock_r : z; }
    (void)W; (void)H;
    int32_t bh = g->barra.h;
    int32_t off[HZB_N];
    for (int p = 0; p < HZB_N; ++p) off[p] = hz_barra_auto ? hz_pieza_corre(bh, hzb_fraccion(p)) : 0;
    if (hzp_abierto) off[HZB_SOMA] = hz_pieza_corre(bh, 0);   /* el panel sale del borde y tapa el boton de SOMA */
    int32_t s = hz_barra_arriba ? -1 : 1;
#define HZB_CORRE(r, o) ((r).y += s * (o))
    HZB_CORRE(g->soma, off[HZB_SOMA]);
    HZB_CORRE(g->fichas, off[HZB_DOCK]);
    HZB_CORRE(g->estado, off[HZB_ESTADO]); HZB_CORRE(g->avisos, off[HZB_ESTADO]); HZB_CORRE(g->captura, off[HZB_ESTADO]);
    HZB_CORRE(g->monitor, off[HZB_ESTADO]); HZB_CORRE(g->red, off[HZB_ESTADO]); HZB_CORRE(g->bateria, off[HZB_ESTADO]);
    HZB_CORRE(g->hora, off[HZB_ESTADO]); HZB_CORRE(g->ayuda, off[HZB_ESTADO]); HZB_CORRE(g->apagar, off[HZB_ESTADO]);
    HZB_CORRE(g->privacidad, off[HZB_ESTADO]);
#undef HZB_CORRE
}
/* cuanto se ve ahora la solapa p (0..alto), con lo que ya ha calculado hz_geom_actual */
static int32_t hzb_visible(int p, int32_t bh)
{
    if (p == HZB_SOMA && hzp_abierto) return 0;
    if (!hz_barra_auto) return bh;
    int32_t v = bh - hz_pieza_corre(bh, hzb_fraccion(p));
    return v < 0 ? 0 : v;
}
/* (x, y) cae en una solapa a la vista (o en la barra fija, de lado a lado) */
static int hz_en_barra(const struct hz_barra_g *g, int32_t x, int32_t y)
{
    if (!hz_barra_auto) return hz_dentro(g->barra, x, y);
    if (hz_dentro(g->soma, x, y) || hz_dentro(g->estado, x, y)) return 1;
    if (hzb_base[HZB_DOCK].w > 0) { struct hz_rect d = hz_dock_r; d.y = g->fichas.y - (g->barra.h - g->fichas.h) / 2; d.h = g->barra.h; return hz_dentro(d, x, y); }
    return 0;
}
/* para el resto del escritorio: el raton en (x, y) esta sobre la barra (m: margen hacia el escritorio, solo con la barra fija) */
static int hz_raton_barra(int32_t x, int32_t y, int32_t m)
{
    uint32_t W = fb_get_width(), H = fb_get_height();
    if (!hz_barra_auto) return hz_y_en_barra(y, H, m);
    struct hz_barra_g g; hz_geom_actual(W, H, &g);
    return hz_en_barra(&g, x, y);
}
/* una ventana (que no sea un cajon) tapa el sitio de la solapa p */
static int hzb_tapada(int p)
{
    struct hz_rect b = hzb_base[p];
    if (b.w <= 0) return 0;
    for (int i = 0; i < her_num_windows; ++i) {
        const struct her_win_node *w = &her_windows[i];
        if (w->cajon || hz_tapada_en_pila(i)) continue;
        struct hz_rect r = { (int32_t)w->x, (int32_t)w->y, (int32_t)w->w, (int32_t)w->h };
        if (hz_pieza_tapa(b, r)) return 1;
    }
    return 0;
}
/* mira si cada solapa tiene que cambiar; 1 = hay que repintar */
static int hz_cajon_vi(void);                            /* gui_cajon.c */
static int hzb_actualiza(void)
{
    int r = 0;
    for (int p = 0; p < HZB_N; ++p) {
        int v = !hz_barra_auto || hzb_llamado[p] || !hzb_tapada(p) || (p == HZB_ESTADO && hz_cajon_vi() >= 0);   /* con un cajon abierto, se ve de donde sale */
        if (v == hzb_obj[p]) { if (hzb_anim[p]) r = 1; continue; }
        int de = hzb_fraccion(p);                                    /* SOMA_945_DOCKS_SUAVES: sigue desde aqui */
        hzb_obj[p] = v; hzb_desde[p] = de; hzb_dur[p] = hz_anim_dur(HZB_ANIM_MS, de, v ? 1024 : 0);
        hzb_anim[p] = hz_mov_on ? timer_get_uptime_ms() : 0;
        r = 1;
    }
    return r;
}
/* el raton se ha movido: sacar o volver a meter las solapas. 1 = repintar */
static int hz_barra_mueve(int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    if (!hz_barra_auto || gui_bloqueo_activo || gui_pp_activo || W < 320u || H < 240u) return 0;
    struct hz_barra_g g; hz_geom_actual(W, H, &g);
    uint64_t t = timer_get_uptime_ms();
    int r = 0;
    for (int p = 0; p < HZB_N; ++p) {
        struct hz_rect b = hzb_base[p];
        int llama = hz_pieza_llama(b, H, mx, my) || (hzb_llamado[p] && hz_pieza_cerca(b, H, mx, my, 24));
        /* SOMA_945_DOCKS_SUAVES: para sacarla, quedarse un momento en el borde y sin nada agarrado (se arrastra algo de una ventana) */
        if (!hzb_llamado[p]) llama = hz_espera_borde(&hzb_borde[p], llama && !mouse_left_held(), t, HZB_ESPERA_MS);
        else hzb_borde[p] = 0;
        if (llama) { hzb_suelta[p] = 0; if (!hzb_llamado[p]) { hzb_llamado[p] = 1; r = 1; } }
        else if (hzb_llamado[p]) {                                   /* fuera: se mete al rato (no al primer pixel) */
            if (!hzb_suelta[p]) hzb_suelta[p] = t;
            else if (t - hzb_suelta[p] > 350u) { hzb_llamado[p] = 0; hzb_suelta[p] = 0; r = 1; }
        }
    }
    if (r) (void)hzb_actualiza();
    return r;
}
/* un clic (del dedo) cerca del borde sobre una solapa escondida: la saca y el clic no sigue. 1 = consumido */
static int hz_barra_toque(int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    if (!hz_barra_auto || !hzb_dedo() || W < 320u || H < 240u) return 0;   /* con el raton no: un clic arriba es de la ventana */
    struct hz_barra_g g; hz_geom_actual(W, H, &g);
    for (int p = 0; p < HZB_N; ++p) {
        if (hzb_fraccion(p) >= 1024 || !hz_pieza_toque(hzb_base[p], H, mx, my)) continue;
        hzb_llamado[p] = 1; hzb_suelta[p] = 0;
        (void)hzb_actualiza();
        return 1;
    }
    return 0;
}
/* cada vuelta del bucle: la animacion, y si una ventana tapa o destapa una solapa. 1 = repintar */
static int hz_barra_tick(void)
{
    if (!hz_barra_auto || gui_bloqueo_activo) return 0;
    static uint64_t ult;
    uint64_t t = timer_get_uptime_ms();
    (void)hzb_dedo();                                             /* cuando llego el ultimo fotograma del dedo */
    for (int p = 0; p < HZB_N; ++p) if (hzb_anim[p]) return 1;  /* animandose: cada vuelta */
    int espera = 0; for (int p = 0; p < HZB_N; ++p) if (hzb_borde[p]) espera = 1;   /* SOMA_945: en el borde: cada vuelta */
    if (t - ult < (espera ? 15u : 120u)) return 0;                /* lo demas, unas 8 veces por segundo como mucho */
    ult = t;
    for (int p = 0; p < HZB_N; ++p) if (hzb_llamado[p] && hzb_suelta[p] && t - hzb_suelta[p] > 350u) { hzb_llamado[p] = 0; hzb_suelta[p] = 0; }
    { struct hz_barra_g g; hz_geom_actual(fb_get_width(), fb_get_height(), &g); }   /* el sitio de las solapas (las fichas cambian) */
    /* SOMA_945_DOCKS_SUAVES: a prueba de fallos, se mira tambien donde esta el raton aunque no se mueva (una ventana que se abre o
     * se cierra debajo, el raton que llega al borde y se para): sin esto una solapa podia quedarse fuera o no salir hasta moverlo */
    int r = 0;
    if (!her_dragging && !her_resizing && !arr_activo()) r = hz_barra_mueve(g_mouse_x_s, g_mouse_y_s, fb_get_width(), fb_get_height());
    return hzb_actualiza() | r;
}
/* SOMA_801/802: lo que la barra dibuja encima de la ventana w: una solapa a la vista (con sus curvas; y debajo su rotulo, si lo hay)
 * o, escondida, su pestana. Con margen, como dock_pisa: equivocarse solo cuesta un latido completo */
static int hz_tip_on;                                    /* SOMA_480_HZ_PULIDO, mas abajo */
static int hz_barra_pisa(const struct her_win_node *w)
{
    if (!hz_barra_sobre()) return 0;
    uint32_t H = fb_get_height();
    struct hz_rect r = { (int32_t)w->x, (int32_t)w->y, (int32_t)w->w, (int32_t)w->h };
    int32_t bh = hz_barra_alto(H), F = HZ_SOLAPA_F + 2;
    for (int p = 0; p < HZB_N; ++p) {
        struct hz_rect b = hzb_base[p], z;
        if (b.w <= 0 || (p == HZB_SOMA && hzp_abierto)) continue;
        if (hzb_fraccion(p) <= 0 && !hzb_anim[p]) {             /* escondida: solo su pestana */
            struct hz_rect t = hz_pieza_pestana(b, H);
            z.x = t.x - 8; z.w = t.w + 16; z.h = t.h + 8; z.y = hz_barra_arriba ? 0 : (int32_t)H - z.h;
        } else {
            int32_t alto = bh + F + (hz_tip_on ? 72 : 0);
            z.x = b.x - F; z.w = b.w + 2 * F; z.h = alto; z.y = hz_barra_arriba ? 0 : (int32_t)H - alto;
        }
        if (hz_pieza_tapa(z, r)) return 1;
    }
    return 0;
}
/* la franja de la barra (con sus rotulos): lo que hay que recomponer para repintarla sola encima de las ventanas */
static int her_refresh_zona(int32_t x, int32_t y, int32_t w, int32_t h);   /* gui_fotograma.c */
extern int hz_late_tr_on; static int hz_tip_borra;          /* SOMA_1607_RITMO: mas abajo */
static int hz_dh_hay(void); static int hz_barra_en_marcha(void);
static int hz_late_comp; static struct hz_rect hz_late_ex;
static void hz_soma_orbe_pos(const struct hz_rect *s, int32_t *ox, int32_t *oy, int32_t *r);
/* recomponer una franja de la barra; con `escritorio zona comprueba`, comparada con recomponer entero (sin el hueco del orbe, que gira
 * solo; con una solapa en marcha no se compara: va por el reloj) */
static int hz_barra_franja(int32_t x, int32_t y, int32_t w, int32_t h)
{
    if (hzb_base[HZB_SOMA].w > 0 && !hz_barra_en_marcha()) {
        int32_t r, ox, oy; hz_soma_orbe_pos(&hzb_base[HZB_SOMA], &ox, &oy, &r);
        const int32_t m = (2 * r > r + 14 ? 2 * r : r + 14) + 4;
        hz_late_ex.x = ox - m; hz_late_ex.y = oy - m; hz_late_ex.w = 2 * m; hz_late_ex.h = 2 * m; hz_late_comp = 1;
    }
    const int hecho = her_refresh_zona(x, y, w, h);
    hz_late_comp = 0;
    return hecho;
}
static void hz_barra_dibuja(uint32_t W, uint32_t H);
/* repintar la barra sola (la hora, el raton por encima, lo que hace SOMA): con las solapas encima de las ventanas no basta con
 * pintarlas otra vez (las curvas y lo de fuera se mezclarian con lo que ya habia): se recompone lo que ocupan las que se ven (y su
 * rotulo). Escondidas todas, sus pestanas no cambian: nada que hacer. Con ventanas translucidas, la de arriba se mezcla al volcar
 * con lo que tiene encima: entonces se recompone entero (como un latido completo) */
static void hz_barra_repinta(uint32_t W, uint32_t H)
{
    if (!hz_barra_sobre()) { hz_barra_dibuja(W, H); return; }
    int32_t bh = hz_barra_alto(H), F = HZ_SOLAPA_F + 2, x0 = 1 << 30, x1 = -1;
    for (int p = 0; p < HZB_N; ++p) {
        struct hz_rect b = hzb_base[p];
        if (b.w <= 0 || hzb_visible(p, bh) <= 0) continue;
        if (b.x - F < x0) x0 = b.x - F;
        if (b.x + b.w + F > x1) x1 = b.x + b.w + F;
    }
    if (x1 < 0) return;                                          /* todas escondidas */
    /* SOMA_1607_RITMO: con transparencia tambien basta su franja (la zona se mezcla al volcar, 807 y 808). Entera, si hay una vista previa
     * o el aviso de Deshacer: salen de la franja */
    if (settings_opacity() < 100 && (!hz_late_tr_on || hz_pv_abierta || hz_dh_hay())) { her_refresh_all(); return; }
    /* SOMA_1607_RITMO: con el raton en la barra puede salir un rotulo en este mismo pintado: su sitio va incluido (antes, el primer
     * fotograma de cada rotulo se veia cortado por debajo de la franja) */
    const int tip = hz_tip_on || hz_raton_barra(g_mouse_x_s, g_mouse_y_s, 0);
    if (tip) { x0 = 0; x1 = (int32_t)W; }                    /* el rotulo puede salirse de la solapa a los lados */
    int32_t alto = bh + F + (tip ? 72 : 0);
    if (!hz_barra_franja(x0, hz_barra_arriba ? 0 : (int32_t)H - alto, x1 - x0, alto)) her_refresh_all();
}
/* SOMA_1607_RITMO: lo llama el bucle en cada vuelta. Mientras una solapa sale o se esconde, antes se recomponia el escritorio entero en
 * cada vuelta (tantas veces como diera tiempo). Ahora, solo la franja de la barra, de lado a lado (la solapa que acaba de esconderse
 * deja su pestana y lo de debajo), y a ritmo de fotograma. Tras el ultimo cuadro de la animacion se pinta siempre uno mas: quien
 * pregunta por la animacion la da por acabada sin pintar nada. Arrastrando, lo de siempre (con lo de detras guardado, 1606). */
uint32_t hz_anima_stat[2];                                   /* franjas pintadas, enteras */
static int hz_barra_en_marcha(void) { for (int p = 0; p < HZB_N; ++p) if (hzb_anim[p]) return 1; return 0; }
static int hz_barra_anima(uint32_t W, uint32_t H)
{
    static uint64_t ult; static int debe;
    if (hz_barra_tick()) debe = 1;
    if (!debe) return 0;
    const uint64_t t = timer_get_uptime_ms();
    if (t - ult < 15u) return 0;                                 /* ya se pintara en la vuelta que toque */
    ult = t; debe = hz_barra_en_marcha();
    if (her_dragging || her_resizing || !hz_barra_sobre() || hz_tip_on || hz_tip_borra || hz_pv_abierta || hz_dh_hay() || (settings_opacity() < 100 && !hz_late_tr_on)) { hz_anima_stat[1]++; her_refresh_all(); return 1; }
    const int32_t alto = hz_barra_alto(H) + HZ_SOLAPA_F + 2 + (hz_raton_barra(g_mouse_x_s, g_mouse_y_s, 0) ? 72 : 0);
    if (hz_barra_franja(0, hz_barra_arriba ? 0 : (int32_t)H - alto, (int32_t)W, alto)) hz_anima_stat[0]++; else { hz_anima_stat[1]++; her_refresh_all(); }
    return 1;
}


static void hz_col_previa_dibuja(uint32_t W, uint32_t H);   /* SOMA_476_HZ_COLUMNAS, al final */
/* SOMA_480_HZ_PULIDO: la barra ya dibujada se guarda y se reutiliza mientras no cambie nada de lo que muestra (las fichas, la hora,
 * la red, SOMA, el raton sobre ella). Con 10 ventanas se ahorra volver a dibujar una docena de textos en cada fotograma. */
static uint32_t *hz_bc; static int32_t hz_bc_w, hz_bc_h; static uint32_t hz_bc_firma;
static uint32_t hz_fnv(uint32_t h, uint32_t v) { for (int k = 0; k < 4; ++k) { h ^= (v >> (8 * k)) & 0xFFu; h *= 16777619u; } return h; }
static uint32_t hz_barra_firma(const struct hz_barra_g *g, uint32_t W, uint32_t H, int32_t mx, int32_t my);   /* al final */
static void hz_soma_orbe(const struct hz_barra_g *g);   /* SOMA_478/480, al final */
static int hz_tip_borra;                                 /* SOMA_480_HZ_PULIDO: hay que quitar la etiqueta (hz_tip_on, arriba: SOMA_938) */
static int32_t hz_tip_x, hz_tip_w;
static void hz_tip_dibuja(const struct hz_barra_g *g, int32_t mx, int32_t my, uint32_t W);   /* al final */
static void hz_soma_dibuja(const struct hz_barra_g *g, int32_t mx, int32_t my);   /* SOMA_478_HZ_SOMA, al final */
static void hz_barra_dibuja_(uint32_t W, uint32_t H);
static void hz_solapa(int32_t x, int32_t w, int32_t h, int32_t hv, uint32_t H, int ei, int ed);   /* SOMA_921_BARRA_FLOTANTE, mas abajo (SOMA_938: hv, lo que asoma) */
static void hz_pestana(struct hz_rect b, uint32_t H);   /* SOMA_938_BARRA_ESCONDIDA, mas abajo */
static void hz_solapa_picos(const struct hz_barra_g *g, uint32_t H);   /* SOMA_944_PICOS_BARRA, mas abajo */
static void hz_cajon_banda(uint32_t W, uint32_t H);     /* SOMA_938_BARRA_ESCONDIDA: gui_cajon.c */
/* SOMA_509_TEMA_APPS: la barra (y lo que va con ella) siempre con el tema del escritorio, aunque se pinte en medio del dibujo de una
 * aplicacion (al pasar el raton por encima se repintaba con el estado de la aplicacion activa: con una de contenido, oscura) */
static void hz_barra_dibuja(uint32_t W, uint32_t H)
{
    int tema = fb_tema_puesto();
    hz_tema_shell();
    hz_barra_dibuja_(W, H);
    fb_tema_pon(tema);
}
static void hz_barra_dibuja_(uint32_t W, uint32_t H)
{
    hz_col_previa_dibuja(W, H);
    if (gui_bloqueo_activo || gui_pp_activo || W < 320u || H < 240u) return;
    int32_t c0, c1, c2, c3; fb_get_clip(&c0, &c1, &c2, &c3);
    fb_reset_clip();
    struct hz_barra_g g; hz_geom_actual(W, H, &g);
    int32_t mx = g_mouse_x_s, my = g_mouse_y_s;
    int sobre = hz_barra_sobre();                            /* SOMA_938_BARRA_ESCONDIDA: encima de las ventanas: sin fondo ni copia */
    if (hzp_abierto && hzp_vis_x1 > 0) {                     /* SOMA_938: el panel sale del borde: la barra no lo pisa */
        int32_t x0 = hzp_vis_x1 + HZ_SOLAPA_F + 1, zx0, zy0, zx1, zy1;
        if (fb_zona_rect(&zx0, &zy0, &zx1, &zy1)) { if (x0 < zx0) x0 = zx0; fb_set_clip(x0, zy0, zx1 - x0, zy1 - zy0); }   /* SOMA_807 */
        else fb_set_clip(x0, 0, (int32_t)W - x0, (int32_t)H);
    }
    uint32_t firma = sobre ? 0 : hz_barra_firma(&g, W, H, mx, my);   /* SOMA_480_HZ_PULIDO: si nada ha cambiado, la barra guardada */
    if (firma && firma == hz_bc_firma && hz_bc && hz_bc_w == g.barra.w && hz_bc_h == g.barra.h) {
        fb_blit(g.barra.x, g.barra.y, hz_bc, g.barra.w, g.barra.h, g.barra.w);
        fb_damage(g.barra.x, g.barra.y, g.barra.w, g.barra.h);
        hz_solapa_picos(&g, H);                              /* SOMA_944_PICOS_BARRA: quedan fuera de la barra guardada */
        hz_soma_orbe(&g);
        hz_deshacer_dibuja(W, H);
        hz_tip_dibuja(&g, mx, my, W);                        /* SOMA_480_HZ_PULIDO: el nombre de lo que hay bajo el raton (encima de todo) */
        hz_previa_dibuja(W, H);                              /* SOMA_909_BARRA_GRUPOS */
        fb_set_clip(c0, c1, c2 - c0, c3 - c1);
        return;
    }
    /* SOMA_921_BARRA_FLOTANTE: el fondo del escritorio y encima tres solapas: SOMA, el dock de lo abierto y la de la derecha */
    if (!sobre) fb_fondo_rect(g.barra.x, g.barra.y, g.barra.w, g.barra.h, 0x00000000u);
    hz_cajon_banda(W, H);                                    /* SOMA_938_BARRA_ESCONDIDA: el cajon abierto cuelga del borde de la pantalla */
    int32_t bh = g.barra.h, vs = hzb_visible(HZB_SOMA, bh), ve = hzb_visible(HZB_ESTADO, bh), vd = hzb_visible(HZB_DOCK, bh);
    if (vs > 0) hz_solapa(g.soma.x, g.soma.w, bh, vs, H, 1, 0);
    else if (hz_barra_auto && !hzp_abierto) hz_pestana(hzb_base[HZB_SOMA], H);   /* SOMA_938: escondida, su pestana */
    if (ve > 0) hz_solapa(g.estado.x, g.estado.w, bh, ve, H, 0, 1);
    else if (hz_barra_auto) hz_pestana(hzb_base[HZB_ESTADO], H);
    if (hz_barra_auto && her_num_windows == 0) hz_solapa_picos(&g, H);   /* SOMA_944_PICOS_BARRA: sobre el fondo repuesto (si no, ya las pinto hz_solapa) */
    if (vd > 0) {   /* el dock de lo abierto: un icono por ficha (o grupo); apartadas, mas apagadas; la de delante, con una rayita */
        struct hz_ficha f[HZ_FICHAS_MAX]; struct hz_rect r[HZ_FICHAS_MAX], mas; int vis;
        int n = hz_fichas_geom(&g, f, r, &mas, &vis);
        if (n > 0) hz_solapa(hz_dock_r.x, hz_dock_r.w, bh, vd, H, 0, 0);
        int32_t dy0 = g.fichas.y - (bh - g.fichas.h) / 2;    /* SOMA_938: lo de arriba de la solapa del dock (se corre con ella) */
        int32_t ya = hz_barra_arriba ? dy0 + 2 : dy0 + bh - 6;   /* la marca, del lado del borde (como el dock) */
        for (int i = 0; i < vis; ++i) {
            int hov = hz_dentro(r[i], mx, my);
            int32_t cx = r[i].x + r[i].w / 2, cy = r[i].y + r[i].h / 2, lado = r[i].h;
            if (hov) fb_fill_rrect_aa(r[i].x, r[i].y, r[i].w, r[i].h, 8, 0xFF18213Au);
            int32_t d = lado - 4 + (hov ? 2 : 0);
            if (!hz_icono_app(f[i].app, cx, cy, d, f[i].apartada ? 110u : 256u)) {
                int vi = her_app_vicon(f[i].app);
                if (vi >= 0) vicon_draw(vi, cx - 10, cy - 10, 20, f[i].apartada ? 0x004A5F86u : 0x00CFE0FFu);
                else { char ini[2] = { f[i].nombre[0] ? f[i].nombre[0] : '?', 0 }; fb_fill_rrect_aa(cx - d / 2, cy - d / 2, d, d, 7, f[i].apartada ? 0xFF1A2236u : 0xFF2A3A5Cu);
                       si_text_c(cx - d / 2, cy - d / 2, d, d, ini, 13, 0x00E2E8F0u, 1); }
            }
            if (f[i].activa) fb_fill_rrect_aa(cx - 8, ya, 16, 4, 2, 0xFF7FB2FFu);              /* la de delante: una rayita */
            else if (!f[i].apartada) fb_fill_rrect_aa(cx - 2, ya, 4, 4, 2, 0xFF7C93B8u);      /* a la vista: un punto */
            if (f[i].nm >= 2) {                              /* SOMA_909_BARRA_GRUPOS: cuantas, en una bolita */
                char t[4]; int m = f[i].nm > 99 ? 99 : f[i].nm, k = 0; if (m >= 10) t[k++] = (char)('0' + m / 10); t[k++] = (char)('0' + m % 10); t[k] = 0;
                int32_t bw = m >= 10 ? 18 : 14, bx = r[i].x + r[i].w - bw + 2, by = hz_barra_arriba ? r[i].y + r[i].h - 14 : r[i].y;
                fb_fill_rrect_aa(bx, by, bw, 14, 7, f[i].activa ? 0xFF38BDF8u : 0xFF2A3A5Cu);
                si_text_c(bx, by, bw, 14, t, 10, f[i].activa ? 0x000B1122u : 0x00DCE6F5u, 1);
            }
        }
        if (mas.w) {
            char t[8]; int k = 0, m = n - vis; t[k++] = '+'; if (m >= 10) t[k++] = (char)('0' + m / 10); t[k++] = (char)('0' + m % 10); t[k] = 0;
            int hov = hz_dentro(mas, mx, my);
            fb_fill_rrect_aa(mas.x + 2, mas.y + 2, mas.w - 4, mas.h - 4, 9, hov ? 0xFF1B2644u : 0xFF141C33u);
            fb_stroke_rrect_aa(mas.x + 2, mas.y + 2, mas.w - 4, mas.h - 4, 9, 0xFF3B5A8Cu);
            si_text_c(mas.x, mas.y, mas.w, mas.h, t, 12, 0x00CFE0FFu, 1);
        }
    } else if (hz_barra_auto && hzb_base[HZB_DOCK].w > 0) hz_pestana(hzb_base[HZB_DOCK], H);   /* SOMA_938: escondido, su pestana */
    if (vs > 0) hz_soma_dibuja(&g, mx, my);                  /* SOMA_478_HZ_SOMA: el orbe pequeno y lo que hace SOMA */
    if (ve > 0) {   /* SOMA_938_BARRA_ESCONDIDA: lo de la solapa del estado, solo si se ve */
    {   /* red: tres barras (verde con IP, ambar con enlace sin IP, gris sin enlace) */
        uint32_t c = hst.red == 3 ? 0x0086EFACu : (hst.red == 2 || hst.red == 4) ? 0x00FBBF24u : 0x005A6782u;
        if (hz_dentro(g.red, mx, my)) fb_fill_rrect_aa(g.red.x, g.red.y, g.red.w, g.red.h, 7, 0xFF18213Au);
        int32_t bx = g.red.x + g.red.w / 2 - 8, by = g.red.y + g.red.h / 2 + 6;
        for (int k = 0; k < 3; ++k) fb_fill_rect((uint32_t)(bx + k * 6), (uint32_t)(by - 4 - k * 4), 4, (uint32_t)(4 + k * 4), hst.red == 3 || k == 0 ? c : 0x00303B52u);
    }
    if (g.bateria.w) {      /* SOMA_615_BATERIA: la pila con su nivel (verde; ambar al 20 %, roja al 10 %), un rayo si carga, y el % */
        int col = bat_nivel_color(hst.bateria, hst.carga);
        uint32_t c = col == 2 ? 0xFFEF4444u : col == 1 ? 0xFFF59E0Bu : hst.carga ? 0xFF86EFACu : 0xFFE2E8F0u;
        if (hz_dentro(g.bateria, mx, my)) fb_fill_rrect_aa(g.bateria.x, g.bateria.y, g.bateria.w, g.bateria.h, 7, 0xFF18213Au);
        int32_t bx = g.bateria.x + 6, by = g.bateria.y + g.bateria.h / 2 - 6;
        fb_stroke_rrect_aa(bx, by, 22, 12, 3, c);
        fb_fill_rect((uint32_t)(bx + 22), (uint32_t)(by + 4), 2, 4, c & 0x00FFFFFFu);
        int32_t lw = (18 * hst.bateria + 50) / 100; if (lw < 1 && hst.bateria > 0) lw = 1;
        if (lw > 0) fb_fill_rect((uint32_t)(bx + 2), (uint32_t)(by + 2), (uint32_t)lw, 8, c & 0x00FFFFFFu);
        if (hst.carga) {                                     /* rayo, recortado en oscuro para que se vea sobre el relleno */
            int32_t cx = bx + 11, cy = by + 6;
            fb_line_aa((cx + 2) * 16, (cy - 5) * 16, (cx - 2) * 16, (cy + 1) * 16, 40, 0xFF0B1020u);
            fb_line_aa((cx - 2) * 16, (cy + 1) * 16, (cx + 2) * 16, (cy - 1) * 16, 40, 0xFF0B1020u);
            fb_line_aa((cx + 2) * 16, (cy - 1) * 16, (cx - 2) * 16, (cy + 5) * 16, 40, 0xFF0B1020u);
            fb_line_aa((cx + 2) * 16, (cy - 5) * 16, (cx - 2) * 16, (cy + 1) * 16, 20, 0xFFFDE047u);
            fb_line_aa((cx - 2) * 16, (cy + 1) * 16, (cx + 2) * 16, (cy - 1) * 16, 20, 0xFFFDE047u);
            fb_line_aa((cx + 2) * 16, (cy - 1) * 16, (cx - 2) * 16, (cy + 5) * 16, 20, 0xFFFDE047u);
        }
        char pc[8]; uint32_t q = 0; pc[0] = 0; soma_str_put_dec(pc, sizeof pc, &q, (uint32_t)hst.bateria); soma_str_put(pc, sizeof pc, &q, "%");
        si_text(bx + 28, g.bateria.y, g.bateria.h, pc, 12, col == 2 ? 0x00FCA5A5u : col == 1 ? 0x00FCD34Du : 0x00E2E8F0u, 0);
    }
    if (g.privacidad.w) {   /* SOMA_604_PERMISOS: lo que esta en uso (camara verde, microfono naranja, pantalla roja) */
        uint32_t u = perm_en_uso();
        fb_fill_rrect_aa(g.privacidad.x, g.privacidad.y + 4, g.privacidad.w, g.privacidad.h - 8, (g.privacidad.h - 8) / 2, hz_dentro(g.privacidad, mx, my) ? 0xFF2A2333u : 0xFF1A1A2Au);
        int32_t cx = g.privacidad.x + 16, cy = g.privacidad.y + g.privacidad.h / 2;
        if (u & (1u << PR_CAMARA)) { fb_fill_rrect_aa(cx - 7, cy - 4, 10, 8, 2, 0xFF22C55Eu); fb_fill_rect((uint32_t)(cx + 3), (uint32_t)(cy - 2), 4, 4, 0x0022C55Eu); cx += 20; }
        if (u & (1u << PR_MICRO)) { fb_fill_rrect_aa(cx - 3, cy - 7, 6, 10, 3, 0xFFF97316u); fb_fill_rect((uint32_t)cx, (uint32_t)(cy + 3), 1, 4, 0x00F97316u); fb_fill_rect((uint32_t)(cx - 3), (uint32_t)(cy + 6), 7, 1, 0x00F97316u); cx += 20; }
        if (u & (1u << PR_PANTALLA)) { fb_stroke_rrect_aa(cx - 7, cy - 6, 14, 10, 2, 0xFFEF4444u); fb_fill_rrect_aa(cx - 2, cy - 3, 4, 4, 2, 0xFFEF4444u); fb_fill_rect((uint32_t)(cx - 3), (uint32_t)(cy + 6), 6, 1, 0x00EF4444u); }
    }
    {   /* SOMA_609_AVISOS: la campana; con avisos sin leer, un circulo con cuantos; con «no molestar», tachada */
        int nm = avisos_no_molestar(); uint32_t sin = avisos_sin_leer();
        if (hz_dentro(g.avisos, mx, my)) fb_fill_rrect_aa(g.avisos.x, g.avisos.y, g.avisos.w, g.avisos.h, 7, 0xFF18213Au);
        int32_t cx = g.avisos.x + g.avisos.w / 2, cy = g.avisos.y + g.avisos.h / 2;
        uint32_t col = nm ? 0xFF64748Bu : 0xFFE2E8F0u;
        fb_fill_rrect_aa(cx - 6, cy - 8, 12, 12, 6, col);           /* cupula */
        fb_fill_rect((uint32_t)(cx - 6), (uint32_t)(cy - 2), 12, 4, col & 0x00FFFFFFu);
        fb_fill_rrect_aa(cx - 8, cy + 2, 16, 3, 1, col);            /* borde */
        fb_fill_rrect_aa(cx - 2, cy + 5, 4, 3, 2, col);             /* badajo */
        if (nm) fb_line_aa((cx - 9) * 16, (cy + 8) * 16, (cx + 9) * 16, (cy - 9) * 16, 28, 0xFFFB7185u);
        if (sin && !nm) {
            char t[4]; if (sin > 9) { t[0] = '9'; t[1] = '+'; t[2] = 0; } else { t[0] = (char)('0' + sin); t[1] = 0; }
            int32_t bw = sin > 9 ? 18 : 14;
            fb_fill_rrect_aa(cx + 2, cy - 11, bw, 14, 7, 0xFFEF4444u);
            si_text_c(cx + 2, cy - 11, bw, 14, t, 10, 0x00FFFFFFu, 1);
        }
    }
    {   /* SOMA_614_CAPTURA_BARRA: la camara de las capturas; grabando, un punto rojo (y la barra lo dice al pasar por encima) */
        int st = scrcap_estado(0);
        int grab = st == SC_REC || st == SC_SAVING;
        if (grab) fb_fill_rrect_aa(g.captura.x, g.captura.y, g.captura.w, g.captura.h, 7, hz_dentro(g.captura, mx, my) ? 0xFF4A1D2Bu : 0xFF3A1A22u);
        else if (hz_dentro(g.captura, mx, my)) fb_fill_rrect_aa(g.captura.x, g.captura.y, g.captura.w, g.captura.h, 7, 0xFF18213Au);
        int32_t cx = g.captura.x + g.captura.w / 2, cy = g.captura.y + g.captura.h / 2;
        if (grab) { fb_fill_rrect_aa(cx - 7, cy - 7, 14, 14, 7, st == SC_SAVING ? 0xFFF59E0Bu : 0xFFEF4444u); fb_stroke_rrect_aa(cx - 9, cy - 9, 18, 18, 9, 0xFFFCA5A5u); }
        else si_icon(SI_CAMERA, cx, cy, 18, st == SC_WAIT ? 0x00F59E0Bu : 0x00E2E8F0u);
    }
    {   /* SOMA_568_BARRA_CAJONES: el monitor del sistema; con su cajon abierto, el icono se ve pulsado */
        int ab = 0; for (int i = 0; i < her_num_windows; ++i) if (her_windows[i].cajon && her_windows[i].app == APP_SYSMON) ab = 1;
        if (ab || hz_dentro(g.monitor, mx, my)) fb_fill_rrect_aa(g.monitor.x, g.monitor.y, g.monitor.w, g.monitor.h, 7, ab ? 0xFF1F2C4Du : 0xFF18213Au);
        si_icon(SI_GAUGE, g.monitor.x + g.monitor.w / 2, g.monitor.y + g.monitor.h / 2, 18, 0x0067E8F9u);
    }
    {   /* hora */
        char hora[6]; hz_hora(hora);
        if (hz_dentro(g.hora, mx, my)) fb_fill_rrect_aa(g.hora.x, g.hora.y, g.hora.w, g.hora.h, 7, 0xFF18213Au);
        si_text_c(g.hora.x, g.hora.y, g.hora.w, g.hora.h, hora, 13, 0x00E2E8F0u, 1);
    }
    {   /* ayuda */
        int hov = hz_dentro(g.ayuda, mx, my);
        int32_t cx = g.ayuda.x + g.ayuda.w / 2, cy = g.ayuda.y + g.ayuda.h / 2, r = g.ayuda.h / 2 - 3;
        fb_fill_rrect_aa(cx - r, cy - r, 2 * r, 2 * r, r, hov ? 0xFF1F2C4Du : 0xFF141C33u);
        fb_stroke_rrect_aa(cx - r, cy - r, 2 * r, 2 * r, r, 0xFF3B5A8Cu);
        si_text_c(g.ayuda.x, g.ayuda.y, g.ayuda.w, g.ayuda.h, "?", 13, 0x00CFE0FFu, 1);
    }
    {   /* apagar */
        if (hz_dentro(g.apagar, mx, my)) fb_fill_rrect_aa(g.apagar.x, g.apagar.y, g.apagar.w, g.apagar.h, 7, 0xFF2A1A26u);
        si_icon(SI_POWER, g.apagar.x + g.apagar.w / 2, g.apagar.y + g.apagar.h / 2, 18, 0x00FB7185u);
    }
    }   /* SOMA_938: el estado */
    fb_damage(g.barra.x, g.barra.y, g.barra.w, g.barra.h);
    { int32_t za, zb, zc, zd; if (fb_zona_rect(&za, &zb, &zc, &zd)) firma = 0; }   /* SOMA_807: en una zona no se ve entera: no se guarda */
    if (firma) {                                             /* SOMA_480_HZ_PULIDO: se guarda para el siguiente fotograma */
        if (hz_bc && (hz_bc_w != g.barra.w || hz_bc_h != g.barra.h)) { kfree(hz_bc); hz_bc = 0; }
        if (!hz_bc) { hz_bc = fb_rect_save(g.barra.x, g.barra.y, g.barra.w, g.barra.h); hz_bc_w = g.barra.w; hz_bc_h = g.barra.h; }
        else { uint32_t *nb = fb_rect_save(g.barra.x, g.barra.y, g.barra.w, g.barra.h); if (nb) { kfree(hz_bc); hz_bc = nb; } }
        hz_bc_firma = hz_bc ? firma : 0;
    }
    hz_soma_orbe(&g);                                        /* SOMA_480_HZ_PULIDO: el orbe, despues de guardar la barra */
    hz_deshacer_dibuja(W, H);                                /* SOMA_473_HZ_VENTANAS */
    hz_tip_dibuja(&g, mx, my, W);                            /* SOMA_480_HZ_PULIDO */
    hz_previa_dibuja(W, H);                                  /* SOMA_909_BARRA_GRUPOS */
    fb_set_clip(c0, c1, c2 - c0, c3 - c1);
}

/* ---- SOMA_503_CAJONES: menus que brotan de la barra (al estilo de Caelestia) ----
 * Los menus que salen de la barra (apagar, el clic derecho en una ficha o en SOMA, Todo lo abierto) ya no son cajas flotantes con
 * borde: son un «cajon» del mismo color que la barra, pegado a ella, con las esquinas de la union curvadas hacia dentro (como si la
 * barra se estirase) y las de fuera redondeadas. Al abrirse crece desde la barra y al cerrarse vuelve a ella (180 ms, frenando al
 * final; por tiempo). El panel de SOMA hace lo mismo por su lado (gui_panel.c). hz_cj_e (0..1024) es cuanto se ve. */
#define HZ_BARRA_FONDO 0x000B1122u
#define HZ_CJ_R 16                                           /* esquinas de fuera */
#define HZ_CJ_F 14                                           /* curvas de la union con la barra */
#define HZ_CJ_MS 180u
static int32_t hz_cj_e = 1024; static int hz_cj_anima;
extern int hz_mov_on;                                        /* SOMA_498_MOVIMIENTO: «escritorio movimiento off» tambien los quita */
static int32_t hz_cj_suave(uint64_t t, uint32_t dur)
{
    if (t >= dur) return 1024;
    int64_t q = 1024 - (int64_t)t * 1024 / dur;
    return (int32_t)(1024 - q * q / 1024 * q / 1024);
}
/* la curva hacia dentro entre la barra (borde yb) y un lado vertical en x; lado -1 = a la izquierda de x, +1 = a la derecha.
 * abajo = 1 si el cajon crece hacia abajo (barra arriba) */
static void hz_cj_curva(int32_t x, int32_t yb, int lado, int abajo, int32_t F, uint32_t rgb)
{
    if (F <= 0) return;
    for (int32_t j = 0; j < F; ++j) {
        int32_t dy16 = F * 16 - (j * 16 + 8);
        int32_t s16 = (int32_t)her_isqrt((uint32_t)(F * 16 * F * 16 - dy16 * dy16));   /* distancia del centro al borde de la curva */
        int32_t borde16 = F * 16 - s16;                      /* lo que se rellena, medido desde el lado (en 1/16 px) */
        int32_t lleno = borde16 / 16, frac = borde16 % 16;
        int32_t py = abajo ? yb + j : yb - 1 - j;
        if (lado < 0) {
            if (lleno > 0) fb_fill_rect((uint32_t)(x - lleno), (uint32_t)py, (uint32_t)lleno, 1, rgb);
            if (frac) fb_fill_rect_alpha(x - lleno - 1, py, 1, 1, ((uint32_t)(frac * 255 / 16) << 24) | rgb);
        } else {
            if (lleno > 0) fb_fill_rect((uint32_t)x, (uint32_t)py, (uint32_t)lleno, 1, rgb);
            if (frac) fb_fill_rect_alpha(x + lleno, py, 1, 1, ((uint32_t)(frac * 255 / 16) << 24) | rgb);
        }
    }
}
/* SOMA_921_BARRA_FLOTANTE: una solapa de la barra: un rectangulo del color de la barra pegado al borde de la pantalla (arriba o
 * abajo, segun la barra), de alto h, con las esquinas de fuera redondeadas y las uniones con el borde curvadas hacia fuera, como los
 * cajones y el dock. ei/ed: pegada tambien al borde izquierdo/derecho de la pantalla: ese lado no se redondea y la curva va contra
 * ese borde, por fuera de la solapa. */
static void hz_solapa(int32_t x, int32_t w, int32_t h, int32_t hv, uint32_t H, int ei, int ed)
{
    if (w <= 0 || h <= 0 || hv <= 0) return;
    if (hv > h) hv = h;
    int arriba = hz_barra_arriba;
    int32_t R = h < 2 * HZ_CJ_R ? h / 2 : HZ_CJ_R, F = hv < HZ_CJ_F ? hv : HZ_CJ_F;   /* SOMA_938: las curvas, como mucho lo que asoma */
    int32_t yb = arriba ? 0 : (int32_t)H, y = arriba ? hv - h : (int32_t)H - hv;   /* SOMA_938_BARRA_ESCONDIDA: sale de detras del borde */
    int32_t xr = ei ? x - R : x, wr = w + (ei ? R : 0) + (ed ? R : 0);   /* del lado del borde de la pantalla, sin redondear */
    uint32_t c = 0xFF000000u | HZ_BARRA_FONDO;
    if (arriba) fb_fill_rrect_aa(xr, y - R, wr, h + R, R, c);
    else fb_fill_rrect_aa(xr, y, wr, h + R, R, c);
    int32_t yo = arriba ? hv : (int32_t)H - hv;               /* el lado de fuera de la solapa */
    if (ei) hz_cj_curva(x, yo, 1, arriba, F, HZ_BARRA_FONDO); else hz_cj_curva(x, yb, -1, arriba, F, HZ_BARRA_FONDO);
    if (ed) hz_cj_curva(x + w, yo, -1, arriba, F, HZ_BARRA_FONDO); else hz_cj_curva(x + w, yb, 1, arriba, F, HZ_BARRA_FONDO);
    fb_damage(x - F - 1, arriba ? 0 : (int32_t)H - hv - F, w + 2 * F + 2, hv + F);
}
/* SOMA_944_PICOS_BARRA: los "piquitos" de fuera de las solapas pegadas a un lado de la pantalla (SOMA a la izquierda, la del reloj a
 * la derecha): la curva que une su lado de fuera con el borde de la pantalla queda DEBAJO de la franja de la barra, asi que la barra
 * guardada (480, que es solo la franja) no la lleva. Antes: tras pintar el fondo (al volver al escritorio, al recomponer una zona)
 * salia la barra guardada y los piquitos no; al cambiar la hora (barra entera) volvian. Ahora se pintan en los dos caminos. Sin
 * ventanas, lo de debajo es el fondo del escritorio: se repone antes, para que el borde suavizado no se oscurezca pintando encima. */
static void hz_solapa_picos(const struct hz_barra_g *g, uint32_t H)
{
    int32_t bh = g->barra.h;
    int arriba = hz_barra_arriba, fondo = hz_barra_auto && her_num_windows == 0;
    for (int k = 0; k < 2; ++k) {
        int32_t hv = hzb_visible(k ? HZB_ESTADO : HZB_SOMA, bh);
        if (hv <= 0) continue;
        if (hv > bh) hv = bh;
        int32_t F = hv < HZ_CJ_F ? hv : HZ_CJ_F;
        int32_t x = k ? g->estado.x + g->estado.w : g->soma.x, yo = arriba ? hv : (int32_t)H - hv;
        int32_t bx = k ? x - F : x, by = arriba ? yo : yo - F;
        if (fondo) fb_fondo_rect(bx, by, F, F, 0x00000000u);
        hz_cj_curva(x, yo, k ? -1 : 1, arriba, F, HZ_BARRA_FONDO);
        fb_damage(bx, by, F, F);
    }
}
/* SOMA_938_BARRA_ESCONDIDA: la pestana de una solapa escondida (b: su sitio), como la del dock de abajo: una solapa pequena con un asa */
static void hz_pestana(struct hz_rect b, uint32_t H)
{
    struct hz_rect t = hz_pieza_pestana(b, H);
    if (t.w <= 0) return;
    hz_solapa(t.x, t.w, t.h, t.h, H, 0, 0);
    fb_fill_rrect_aa(t.x + t.w / 2 - 11, hz_barra_arriba ? t.y + t.h - 5 : t.y + 3, 22, 2, 1, 0xFF3A4866u);   /* un asa */
}
/* el cajon de un menu cuyo rectangulo final es r (pegado a la barra). Pinta la parte que se ve segun hz_cj_e y deja el recorte en
 * ella (el que llama dibuja el contenido en su sitio y lo restaura con fb_reset_clip). Devuelve el rectangulo que se ve. */
static struct hz_rect hz_cajon(struct hz_rect r, uint32_t W, uint32_t H)
{
    struct hz_barra_g g; hz_geom_actual(W, H, &g);
    int abajo = hz_barra_arriba;
    int32_t yb = abajo ? g.barra.y + g.barra.h : g.barra.y;  /* el borde de la barra del lado del escritorio */
    int32_t total = abajo ? r.y + r.h - yb : yb - r.y;
    if (total < 1) total = 1;
    int32_t hv = total * hz_cj_e / 1024; if (hv < 0) hv = 0;
    struct hz_rect v = { r.x, abajo ? yb : yb - hv, r.w, hv };
    if (hv <= 0) { fb_set_clip(r.x, yb, 0, 0); return v; }
    int32_t R = hv < 2 * HZ_CJ_R ? hv / 2 : HZ_CJ_R, F = hv < HZ_CJ_F ? hv : HZ_CJ_F;
    fb_set_clip(v.x - F - 1, v.y, v.w + 2 * F + 2, v.h);
    if (abajo) fb_fill_rrect_aa(v.x, v.y - R, v.w, v.h + R, R, 0xFF000000u | HZ_BARRA_FONDO);
    else fb_fill_rrect_aa(v.x, v.y, v.w, v.h + R, R, 0xFF000000u | HZ_BARRA_FONDO);
    hz_cj_curva(v.x, yb, -1, abajo, F, HZ_BARRA_FONDO);
    hz_cj_curva(v.x + v.w, yb, 1, abajo, F, HZ_BARRA_FONDO);
    fb_damage(v.x - F - 1, v.y, v.w + 2 * F + 2, v.h);
    fb_set_clip(v.x, v.y, v.w, v.h);
    return v;
}

/* ---- superficies modales de Horizonte: congelan la pantalla y atienden raton y teclado hasta terminar (como el orbe al frente) ---- */
typedef void (*hz_m_dibuja)(void *ctx, uint32_t W, uint32_t H);
typedef int (*hz_m_clic)(void *ctx, int32_t mx, int32_t my, uint32_t W, uint32_t H);   /* 1 = terminar */
typedef int (*hz_m_tecla)(void *ctx, char c);                                           /* 1 = terminar */
static int hz_modal_abierta;
/* SOMA_504_APARIENCIA: si el dibujo de una superficie solo ocupa una zona (una tarjeta fija), la deja aqui y las vueltas siguientes
 * reponen y vuelcan solo esa zona (antes, la pantalla entera con el velo en cada movimiento del raton: se notaba lento) */
static struct hz_rect hz_modal_zona;
static void hz_modal(void *ctx, int velo, hz_m_dibuja dib, hz_m_clic cli, hz_m_tecla tec)
{
    uint32_t W = fb_get_width(), H = fb_get_height();
    hz_modal_abierta = 1;
    her_refresh_all();
    fb_tr_off(); fb_cguard_keep(0);
    uint32_t *snap = fb_rect_save(0, 0, (int32_t)W, (int32_t)H);
    mouse_set_cursor(CURSOR_ARROW);
    int cajon = hz_cj_anima && snap && hz_mov_on; hz_cj_anima = 0;   /* SOMA_503_CAJONES: el menu brota de la barra */
    if (cajon) {
        uint64_t t0 = timer_get_uptime_ms();
        for (;;) {
            hz_cj_e = hz_cj_suave(timer_get_uptime_ms() - t0, HZ_CJ_MS);
            fb_blit(0, 0, snap, (int32_t)W, (int32_t)H, (int32_t)W);
            if (velo) { struct hz_rect va = hz_area_util(W, H); fb_fill_rect_alpha(va.x, va.y, va.w, va.h, ((uint32_t)(0x90 * hz_cj_e / 1024) << 24) | 0x030714u); }
            fb_damage(0, 0, (int32_t)W, (int32_t)H);
            hz_tema_shell(); dib(ctx, W, H); fb_reset_clip();
            mouse_draw_cursor(mouse_x, mouse_y); fb_present();
            if (hz_cj_e >= 1024) break;
            thread_sleep(1);
        }
    }
    hz_cj_e = 1024;
    uint32_t *snapv = 0;                                     /* SOMA_504_APARIENCIA: la copia con el velo ya puesto (una vez) */
    if (snap && velo) {
        fb_blit(0, 0, snap, (int32_t)W, (int32_t)H, (int32_t)W);
        struct hz_rect va = hz_area_util(W, H); fb_fill_rect_alpha(va.x, va.y, va.w, va.h, 0x90030714u);
        snapv = fb_rect_save(0, 0, (int32_t)W, (int32_t)H);
    }
    const uint32_t *fondo = snapv ? snapv : snap;
    int entera = 1;                                          /* la primera vuelta, toda la pantalla */
    hz_modal_zona.w = 0;
    uint64_t ult = timer_get_uptime_ms(), pintado = 0;
    int fin = 0, sucio = 1;
    while (!fin) {
        uint64_t now = timer_get_uptime_ms();
        int32_t dx = 0, dy = 0; int clk = 0, guard = 0;
        while (guard++ < 64 && mouse_poll(&dx, &dy, &clk)) {
            mouse_x += dx; mouse_y -= dy;
            if (mouse_x < 0) mouse_x = 0;
            if (mouse_x >= (int32_t)W) mouse_x = (int32_t)W - 1;
            if (mouse_y < 0) mouse_y = 0;
            if (mouse_y >= (int32_t)H) mouse_y = (int32_t)H - 1;
            sucio = 1; ult = now;
            if (clk && cli(ctx, mouse_x, mouse_y, W, H)) { fin = 1; break; }
            dx = dy = 0; clk = 0;
        }
        (void)mouse_right_take_click();
        {   int wh = mouse_wheel_take();                       /* SOMA_474_HZ_ABIERTO: la rueda mueve la seleccion (arriba = negativo) */
            for (int k = 0; !fin && k < 8 && wh; ++k) { sucio = 1; ult = now; if (tec(ctx, wh < 0 ? 16 : 14)) fin = 1; wh += wh < 0 ? 1 : -1; }
        }
        while (!fin && kgetc_ready()) { char c = kgetc(); sucio = 1; ult = now; if (tec(ctx, c)) fin = 1; }
        if (console_take_super()) fin = 1;
        if (g_gui_req || fb_user_exclusive() || gui_bloqueo_req || now - ult > 120000u) fin = 1;
        if (hz_pet || gui_stress_n || gui_res_req || hz_barra_pedida || g_term_run_req[0]) fin = 1;   /* SOMA_472_HZ_CAMPO: lo que piden otros hilos, primero */
        { int vz = her_voz_tick(); if (vz) sucio = 1; }      /* SOMA_472_HZ_CAMPO: se puede dictar (Alt) en el campo */
        if (fin) break;
        if (sucio || now - pintado >= 500u) {
            struct hz_rect z = hz_modal_zona;
            int parcial = !entera && fondo && z.w > 0 && z.h > 0 && z.x >= 0 && z.y >= 0 && z.x + z.w <= (int32_t)W && z.y + z.h <= (int32_t)H;
            if (parcial) { fb_blit(z.x, z.y, fondo + (uint32_t)z.y * W + (uint32_t)z.x, z.w, z.h, (int32_t)W); fb_damage(z.x, z.y, z.w, z.h); }
            else {
                if (fondo) fb_blit(0, 0, fondo, (int32_t)W, (int32_t)H, (int32_t)W); else her_refresh_all();
                if (velo && !snapv) { struct hz_rect va = hz_area_util(W, H); fb_fill_rect_alpha(va.x, va.y, va.w, va.h, 0x90030714u); }
                fb_damage(0, 0, (int32_t)W, (int32_t)H);
            }
            entera = 0; hz_modal_zona.w = 0;
            hz_tema_shell();                                 /* SOMA_502_TEMA: menus y tarjetas del escritorio */
            dib(ctx, W, H);
            mouse_draw_cursor(mouse_x, mouse_y);
            fb_present();
            sucio = 0; pintado = now;
        }
        thread_sleep(8);
    }
    if (cajon && !g_gui_req && !fb_user_exclusive()) {      /* SOMA_503_CAJONES: y vuelve a la barra */
        uint64_t t0 = timer_get_uptime_ms();
        for (;;) {
            hz_cj_e = 1024 - hz_cj_suave(timer_get_uptime_ms() - t0, HZ_CJ_MS * 3 / 4);
            fb_blit(0, 0, snap, (int32_t)W, (int32_t)H, (int32_t)W);
            if (velo) { struct hz_rect va = hz_area_util(W, H); fb_fill_rect_alpha(va.x, va.y, va.w, va.h, ((uint32_t)(0x90 * hz_cj_e / 1024) << 24) | 0x030714u); }
            fb_damage(0, 0, (int32_t)W, (int32_t)H);
            if (hz_cj_e > 0) { hz_tema_shell(); dib(ctx, W, H); fb_reset_clip(); }
            mouse_draw_cursor(mouse_x, mouse_y); fb_present();
            if (hz_cj_e <= 0) break;
            thread_sleep(1);
        }
    }
    hz_cj_e = 1024;
    if (snapv) kfree(snapv);
    if (snap) kfree(snap);
    hz_modal_zona.w = 0;
    hz_modal_abierta = 0;
    hz_cierre_ms = timer_get_uptime_ms();
    hz_bc_firma = 0;                                         /* SOMA_609_AVISOS: lo que cambio con el menu abierto (un aviso) se ve al cerrarlo */
    gui_despierta();
}

/* traer al frente la ventana wid (visible) o traerla de vuelta (apartada) */
static void hz_activa(uint32_t wid)
{
    int vi = her_wid_visible(wid);
    if (vi >= 0) {
        if (vi != her_num_windows - 1) her_bring_to_front(vi);
        const struct her_win_node *t = &her_windows[her_num_windows - 1];
        her_win_x = t->x; her_win_y = t->y; her_win_w = t->w; her_win_h = t->h; her_active_win_idx = her_num_windows - 1;
        current_app = t->app;
        agent_global_focus = 0;
        return;
    }
    int mi = her_wid_apartada(wid);
    if (mi >= 0) her_restore_minimized(mi);
}

static void hz_todo_abierto(void);                      /* SOMA_474_HZ_ABIERTO: al final */

/* ---- menu de apagar: Apagar / Reiniciar / Bloquear, con confirmacion (segundo clic en 5 s, como las tarjetas de siempre) ---- */
struct hz_menu_ap { int n, accion[4], armada; uint64_t hasta; struct hz_rect r; int32_t fila; int ns, maq; int32_t cab; char sg[140]; };   /* SOMA_953_A_SALVO: ns, lo que hay sin guardar */
static const char *hz_ap_txt(int a, int armada, int ns)
{
    if (a == 4) return "Guardar todo y apagar";
    return a == 1 ? (armada ? (ns ? "Pulsa otra vez: apagar sin guardar" : "Pulsa otra vez: apagar") : "Apagar") :
           a == 2 ? (armada ? (ns ? "Pulsa otra vez: reiniciar sin guardar" : "Pulsa otra vez: reiniciar") : "Reiniciar") : "Bloquear la pantalla";
}
static void hz_ap_geom(struct hz_menu_ap *M, uint32_t W, uint32_t H)
{
    M->fila = 40; M->cab = (M->ns ? 56 : 0) + (M->maq ? 56 : 0); M->r.w = M->ns || M->maq ? 330 : 260; M->r.h = M->n * M->fila + 16 + M->cab;
    M->r.x = (int32_t)W - M->r.w - 18; M->r.y = hz_junto_barra_y(H, M->r.h, 0);   /* SOMA_503_CAJONES: pegado a la barra */
}
static void hz_ap_dib(void *ctx, uint32_t W, uint32_t H)
{
    struct hz_menu_ap *M = (struct hz_menu_ap *)ctx;
    hz_ap_geom(M, W, H);
    if (M->armada && timer_get_uptime_ms() > M->hasta) M->armada = 0;
    (void)hz_cajon(M->r, W, H);                              /* SOMA_503_CAJONES */
    if (M->ns) {                                             /* SOMA_953_A_SALVO: lo primero que se lee */
        si_icon(SI_SAVE, M->r.x + 26, M->r.y + 36, 18, 0x00FBBF24u);
        si_text(M->r.x + 46, M->r.y + 14, 22, M->ns == 1 ? "Hay algo sin guardar" : "Hay trabajo sin guardar", 14, 0x00FBBF24u, 1);
        si_text_fit(M->r.x + 46, M->r.y + 36, 20, M->sg, M->r.w - 62, 12, 0x00B8C4DAu, 0);
    }
    if (M->maq) {                                            /* SOMA_1283_MAS_A_MANO: un ordenador emulado en marcha: su Windows se corta de golpe */
        int32_t y = M->r.y + (M->ns ? 56 : 0);
        si_icon(SI_POWER, M->r.x + 26, y + 36, 18, 0x00FBBF24u);
        si_text(M->r.x + 46, y + 14, 22, M->maq == 1 ? "SOMA PC est\303\241 encendido" : M->maq == 2 ? "SOMA MAC est\303\241 encendido" : "SOMA PC y SOMA MAC, encendidos", 14, 0x00FBBF24u, 1);
        si_text_fit(M->r.x + 46, y + 36, 20, "Mejor ap\303\241galo antes desde dentro", M->r.w - 62, 12, 0x00B8C4DAu, 0);
    }
    for (int i = 0; i < M->n; ++i) {
        struct hz_rect f = { M->r.x + 8, M->r.y + 8 + M->cab + i * M->fila, M->r.w - 16, M->fila - 4 };
        int arm = M->armada == M->accion[i];
        if (hz_dentro(f, mouse_x, mouse_y) || arm) fb_fill_rrect_aa(f.x, f.y, f.w, f.h, 6, arm ? 0xFF4A1D2Bu : 0xFF1B2644u);
        si_icon(M->accion[i] == 1 ? SI_POWER : M->accion[i] == 2 ? SI_RESTART : M->accion[i] == 4 ? SI_SAVE : SI_STOP, f.x + 18, f.y + f.h / 2, 16, M->accion[i] == 1 ? 0x00FB7185u : M->accion[i] == 4 ? 0x0086EFACu : 0x0067E8F9u);
        si_text(f.x + 38, f.y, f.h, hz_ap_txt(M->accion[i], arm, M->ns), 14, 0x00E8EEF8u, arm || M->accion[i] == 4);
    }
    fb_reset_clip();
}
static int hz_ap_cli(void *ctx, int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    struct hz_menu_ap *M = (struct hz_menu_ap *)ctx;
    hz_ap_geom(M, W, H);
    if (!hz_dentro(M->r, mx, my)) return 1;
    if (my < M->r.y + 8 + M->cab) return 0;
    int i = (my - M->r.y - 8 - M->cab) / M->fila;
    if (i < 0 || i >= M->n) return 0;
    int a = M->accion[i];
    if (a == 4) {                                            /* SOMA_953_A_SALVO: si algo no se puede guardar, no se apaga */
        char mal[64], av[160]; uint32_t p = 0;
        if (salvo_todo(0, mal, sizeof mal) == 0) { shell_system_poweroff(); return 1; }
        av[0] = 0; soma_str_put(av, sizeof av, &p, "No se pudo guardar "); soma_str_put(av, sizeof av, &p, mal); soma_str_put(av, sizeof av, &p, ": no se apaga. Gu\303\241rdalo desde su ventana"); clip_toast_ms(av, 8000);
        M->ns = salvo_frase(M->sg, sizeof M->sg);
        return 1;
    }
    if (a == 3) { gui_bloqueo_req = GUI_BLQ_BLOQUEAR; return 1; }
    uint64_t now = timer_get_uptime_ms();
    if (M->armada == a && now <= M->hasta) { if (a == 1) shell_system_poweroff(); else shell_system_reboot(); return 1; }
    M->armada = a; M->hasta = now + 5000u;
    return 0;
}
static int hz_ap_tec(void *ctx, char c) { (void)ctx; return c == 27; }
static void hz_menu_apagar(void)
{
    static struct hz_menu_ap M;
    M.n = 0; M.armada = 0;
    M.ns = salvo_frase(M.sg, sizeof M.sg);                   /* SOMA_953_A_SALVO */
    M.maq = (pc_app_encendida() ? 1 : 0) | (mac_app_encendida() ? 2 : 0);
    if (M.ns) M.accion[M.n++] = 4;
    M.accion[M.n++] = 1; M.accion[M.n++] = 2;
    if (gui_bloqueo_hay_clave()) M.accion[M.n++] = 3;
    hz_cj_anima = 1;                                         /* SOMA_503_CAJONES */
    hz_modal(&M, 0, hz_ap_dib, hz_ap_cli, hz_ap_tec);
}

/* ---- SOMA_609_AVISOS: el cajon del centro de avisos: los ultimos, «No molestar» y «Borrar todo» ---- */
struct hz_menu_av { struct hz_rect r; int32_t fila, n; };
#define HZ_AV_VER 8
static void hz_av_geom(struct hz_menu_av *M, uint32_t W, uint32_t H)
{
    struct hz_barra_g g; hz_geom_actual(W, H, &g);
    M->n = (int32_t)avisos_n(); if (M->n > HZ_AV_VER) M->n = HZ_AV_VER;
    M->fila = 44; M->r.w = 420; M->r.h = 56 + (M->n ? M->n * M->fila : 40) + 48;
    M->r.x = g.avisos.x + g.avisos.w / 2 - M->r.w / 2;
    if (M->r.x + M->r.w > (int32_t)W - 12) M->r.x = (int32_t)W - 12 - M->r.w;
    if (M->r.x < 12) M->r.x = 12;
    M->r.y = hz_junto_barra_y(H, M->r.h, 0);
}
static void hz_av_dib(void *ctx, uint32_t W, uint32_t H)
{
    struct hz_menu_av *M = (struct hz_menu_av *)ctx;
    hz_av_geom(M, W, H);
    (void)hz_cajon(M->r, W, H);
    si_text(M->r.x + 18, M->r.y + 8, 30, "Avisos", 15, 0x00E8EEF8u, 1);
    struct hz_rect nm = { M->r.x + M->r.w - 170, M->r.y + 10, 152, 26 };
    int on = avisos_no_molestar();
    if (hz_dentro(nm, mouse_x, mouse_y)) fb_fill_rrect_aa(nm.x, nm.y, nm.w, nm.h, 6, 0xFF1B2644u);
    fb_fill_rrect_aa(nm.x + 6, nm.y + 5, 30, 16, 8, on ? 0xFF6366F1u : 0xFF334155u);
    fb_fill_rrect_aa(on ? nm.x + 22 : nm.x + 8, nm.y + 7, 12, 12, 6, 0xFFFFFFFFu);
    si_text(nm.x + 44, nm.y, nm.h, "No molestar", 12, 0x00CBD5E1u, 0);
    int32_t y = M->r.y + 48;
    if (!M->n) si_text(M->r.x + 18, y, 40, "No hay avisos.", 12, 0x008592A8u, 0);
    for (int32_t i = 0; i < M->n; ++i) {
        const struct aviso *a = avisos_i((uint32_t)i);
        struct hz_rect f = { M->r.x + 10, y + i * M->fila, M->r.w - 20, M->fila - 4 };
        fb_fill_rrect_aa(f.x, f.y, f.w, f.h, 8, a->urgente ? 0xFF3A1A22u : 0xFF141C33u);
        char hm[16]; uint32_t q = 0; hm[q++] = (char)('0' + a->hora / 10); hm[q++] = (char)('0' + a->hora % 10); hm[q++] = ':';
        hm[q++] = (char)('0' + a->min / 10); hm[q++] = (char)('0' + a->min % 10); hm[q] = 0;
        if (a->veces > 1 && a->veces < 100) { hm[q++] = ' '; hm[q++] = 'x'; if (a->veces >= 10) hm[q++] = (char)('0' + a->veces / 10); hm[q++] = (char)('0' + a->veces % 10); hm[q] = 0; }
        si_text(f.x + 12, f.y, f.h, hm, 11, 0x008592A8u, 0);
        fb_set_clip(f.x + 70, f.y, f.w - 80, f.h);
        si_text(f.x + 70, f.y, f.h, a->txt, 12, 0x00E8EEF8u, 0);
        fb_reset_clip();
    }
    struct hz_rect bo = { M->r.x + M->r.w - 140, M->r.y + M->r.h - 40, 122, 28 };
    if (avisos_n()) {
        fb_fill_rrect_aa(bo.x, bo.y, bo.w, bo.h, 7, hz_dentro(bo, mouse_x, mouse_y) ? 0xFF2A3654u : 0xFF1B2644u);
        si_text_c(bo.x, bo.y, bo.w, bo.h, "Borrar todo", 12, 0x00E8EEF8u, 0);
    }
    fb_reset_clip();
}
static int hz_av_cli(void *ctx, int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    struct hz_menu_av *M = (struct hz_menu_av *)ctx;
    hz_av_geom(M, W, H);
    if (!hz_dentro(M->r, mx, my)) return 1;
    struct hz_rect nm = { M->r.x + M->r.w - 170, M->r.y + 10, 152, 26 };
    if (hz_dentro(nm, mx, my)) { avisos_pon_no_molestar(!avisos_no_molestar()); return 0; }
    struct hz_rect bo = { M->r.x + M->r.w - 140, M->r.y + M->r.h - 40, 122, 28 };
    if (avisos_n() && hz_dentro(bo, mx, my)) { avisos_borra(); return 0; }
    return 0;
}
static int hz_av_tec(void *ctx, char c) { (void)ctx; return c == 27; }
static void hz_menu_avisos(void)
{
    static struct hz_menu_av M;
    avisos_leidos();
    hz_cj_anima = 1;
    hz_modal(&M, 0, hz_av_dib, hz_av_cli, hz_av_tec);
}

/* ---- SOMA_614_CAPTURA_BARRA: el cajon de las capturas. Foto ya o en 5 s, video (con sonido o sin el) o pararlo, y la aplicacion
 * Captura para lo demas. La foto y el video empiezan cuando el cajon ya se ha cerrado (no sale en la imagen). ---- */
void gui_open_capture(void);
enum { HZC_FOTO = 1, HZC_FOTO5, HZC_VIDEO_AV, HZC_VIDEO, HZC_PARAR, HZC_APP };
struct hz_menu_cap { struct hz_rect r; int32_t fila; int n, accion[6], elegida; };
static void hz_cap_geom(struct hz_menu_cap *M, uint32_t W, uint32_t H)
{
    struct hz_barra_g g; hz_geom_actual(W, H, &g);
    M->fila = 40; M->r.w = 300; M->r.h = 44 + M->n * M->fila + 34;
    M->r.x = g.captura.x + g.captura.w / 2 - M->r.w / 2;
    if (M->r.x + M->r.w > (int32_t)W - 12) M->r.x = (int32_t)W - 12 - M->r.w;
    if (M->r.x < 12) M->r.x = 12;
    M->r.y = hz_junto_barra_y(H, M->r.h, 0);
}
static const char *hz_cap_txt(int a)
{
    return a == HZC_FOTO ? "Foto de la pantalla" : a == HZC_FOTO5 ? "Foto dentro de 5 segundos" : a == HZC_VIDEO_AV ? "Grabar v\303\255" "deo con sonido"
         : a == HZC_VIDEO ? "Grabar v\303\255" "deo sin sonido" : a == HZC_PARAR ? "Parar y guardar el v\303\255" "deo" : "M\303\241s opciones (Captura)";
}
static void hz_cap_dib(void *ctx, uint32_t W, uint32_t H)
{
    struct hz_menu_cap *M = (struct hz_menu_cap *)ctx;
    hz_cap_geom(M, W, H);
    (void)hz_cajon(M->r, W, H);
    si_text(M->r.x + 18, M->r.y + 8, 30, "Captura de pantalla", 15, 0x00E8EEF8u, 1);
    for (int i = 0; i < M->n; ++i) {
        struct hz_rect f = { M->r.x + 8, M->r.y + 44 + i * M->fila, M->r.w - 16, M->fila - 4 };
        int a = M->accion[i];
        if (hz_dentro(f, mouse_x, mouse_y)) fb_fill_rrect_aa(f.x, f.y, f.w, f.h, 6, 0xFF1B2644u);
        int ic = a == HZC_FOTO ? SI_SHUTTER : a == HZC_FOTO5 ? SI_TIMER : a == HZC_VIDEO_AV ? SI_REC : a == HZC_VIDEO ? SI_VIDEO : a == HZC_PARAR ? SI_STOP : SI_SCREEN;
        si_icon(ic, f.x + 18, f.y + f.h / 2, 16, a == HZC_VIDEO_AV || a == HZC_PARAR ? 0x00EF4444u : 0x0067E8F9u);
        si_text(f.x + 38, f.y, f.h, hz_cap_txt(a), 13, 0x00E8EEF8u, 0);
    }
    struct scrcap_info in; scrcap_info_get(&in);
    char pie[120]; uint32_t q = 0; pie[0] = 0;
    if (in.last[0]) { soma_str_put(pie, sizeof pie, &q, "\303\232ltima: "); soma_str_put(pie, sizeof pie, &q, in.last); }
    else soma_str_put(pie, sizeof pie, &q, "ImprPant: foto \302\267 Control+ImprPant: v\303\255" "deo");
    fb_set_clip(M->r.x + 18, M->r.y + M->r.h - 32, M->r.w - 36, 26);
    si_text(M->r.x + 18, M->r.y + M->r.h - 32, 26, pie, 11, 0x008592A8u, 0);
    fb_reset_clip();
}
static int hz_cap_cli(void *ctx, int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    struct hz_menu_cap *M = (struct hz_menu_cap *)ctx;
    hz_cap_geom(M, W, H);
    if (!hz_dentro(M->r, mx, my)) return 1;
    int i = (my - M->r.y - 44) / M->fila;
    if (my < M->r.y + 44 || i < 0 || i >= M->n) return 0;
    M->elegida = M->accion[i];
    return 1;
}
static int hz_cap_tec(void *ctx, char c) { (void)ctx; return c == 27; }
static void hz_menu_captura(void)
{
    static struct hz_menu_cap M;
    int st = scrcap_estado(0);
    M.n = 0; M.elegida = 0;
    if (st == SC_REC) M.accion[M.n++] = HZC_PARAR;
    else if (st != SC_SAVING) { M.accion[M.n++] = HZC_FOTO; M.accion[M.n++] = HZC_FOTO5; M.accion[M.n++] = HZC_VIDEO_AV; M.accion[M.n++] = HZC_VIDEO; }
    M.accion[M.n++] = HZC_APP;
    hz_cj_anima = 1;
    hz_modal(&M, 0, hz_cap_dib, hz_cap_cli, hz_cap_tec);
    int r = 0;
    switch (M.elegida) {                                     /* el cajon ya esta cerrado: lo que se guarde es el escritorio */
    case HZC_FOTO:     r = scrcap_shot_async(0, 300); break;
    case HZC_FOTO5:    r = scrcap_shot_async(0, 5000); if (!r) clip_toast("Foto dentro de 5 segundos"); break;
    case HZC_VIDEO_AV: r = scrcap_start(SC_VIDEO | SC_AUDIO, 300); if (!r) clip_toast("Grabando la pantalla y el sonido: la c\303\241mara de la barra (o Control+ImprPant) para parar"); break;
    case HZC_VIDEO:    r = scrcap_start(SC_VIDEO, 300); if (!r) clip_toast("Grabando la pantalla: la c\303\241mara de la barra (o Control+ImprPant) para parar"); break;
    case HZC_PARAR:    r = scrcap_stop_async(); break;
    case HZC_APP:      gui_open_capture(); break;
    }
    if (r == PERM_DENEGADO) clip_toast("La captura de pantalla est\303\241 desactivada en Ajustes > Privacidad");
    else if (r == -16) clip_toast("Ya hay una captura en marcha");
    else if (r < 0) clip_toast("No se pudo empezar la captura");
}

/* ---- SOMA_615_BATERIA: el cajon de la bateria: carga, estado y tiempo, y el modo de energia (rendimiento, equilibrado, ahorro) ---- */
struct hz_menu_bat { struct hz_rect r; };
static void hz_bat_geom(struct hz_menu_bat *M, uint32_t W, uint32_t H)
{
    struct hz_barra_g g; hz_geom_actual(W, H, &g);
    M->r.w = 300; M->r.h = 168;
    M->r.x = g.bateria.x + g.bateria.w / 2 - M->r.w / 2;
    if (M->r.x + M->r.w > (int32_t)W - 12) M->r.x = (int32_t)W - 12 - M->r.w;
    if (M->r.x < 12) M->r.x = 12;
    M->r.y = hz_junto_barra_y(H, M->r.h, 0);
}
static struct hz_rect hz_bat_boton(const struct hz_menu_bat *M, int i) { struct hz_rect b = { M->r.x + 14 + i * 92, M->r.y + M->r.h - 46, 88, 32 }; return b; }
static void hz_bat_dib(void *ctx, uint32_t W, uint32_t H)
{
    struct hz_menu_bat *M = (struct hz_menu_bat *)ctx;
    hz_bat_geom(M, W, H);
    (void)hz_cajon(M->r, W, H);
    hst.valid = 0; hst_leer();
    char t[80]; uint32_t q = 0; t[0] = 0;
    if (hst.bateria < 0) soma_str_put(t, sizeof t, &q, "Sin bater\303\255" "a");
    else { soma_str_put_dec(t, sizeof t, &q, (uint32_t)hst.bateria); soma_str_put(t, sizeof t, &q, " %"); }
    int col = bat_nivel_color(hst.bateria, hst.carga);
    si_text(M->r.x + 18, M->r.y + 10, 34, t, 22, col == 2 ? 0x00FCA5A5u : col == 1 ? 0x00FCD34Du : 0x00E8EEF8u, 1);
    q = 0; t[0] = 0;
    soma_str_put(t, sizeof t, &q, hst.carga && hst.bateria >= 100 ? "Cargada" : hst.carga == 1 ? "Cargando" : hst.carga == 2 ? "Enchufado" : "Con bater\303\255" "a");
    if (hst.minutos != 0xFFFFFFFFu && hst.minutos && hst.carga != 2) {
        soma_str_put(t, sizeof t, &q, hst.carga ? " \302\267 llena en " : " \302\267 quedan ");
        if (hst.minutos >= 60u) { soma_str_put_dec(t, sizeof t, &q, hst.minutos / 60u); soma_str_put(t, sizeof t, &q, " h "); }
        soma_str_put_dec(t, sizeof t, &q, hst.minutos % 60u); soma_str_put(t, sizeof t, &q, " min");
    }
    si_text(M->r.x + 18, M->r.y + 46, 24, t, 13, 0x00CBD5E1u, 0);
    si_text(M->r.x + 18, M->r.y + 78, 24, "Modo de energ\303\255" "a", 12, 0x008592A8u, 0);
#if defined(__x86_64__)
    int perfil = cpupower_info() ? cpupower_info()->profile : -1;
#endif
    static const char *const nom[3] = { "Rendimiento", "Equilibrado", "Ahorro" };
    for (int i = 0; i < 3; ++i) {
        struct hz_rect b = hz_bat_boton(M, i);
#if defined(__x86_64__)
        int on = perfil == (i == 0 ? CP_RENDIMIENTO : i == 1 ? CP_EQUILIBRADO : CP_AHORRO);
#else
        int on = 0;
#endif
        fb_fill_rrect_aa(b.x, b.y, b.w, b.h, 7, on ? 0xFF4F46E5u : hz_dentro(b, mouse_x, mouse_y) ? 0xFF2A3654u : 0xFF1B2644u);
        si_text_c(b.x, b.y, b.w, b.h, nom[i], 12, 0x00E8EEF8u, on);
    }
    fb_reset_clip();
}
static int hz_bat_cli(void *ctx, int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    struct hz_menu_bat *M = (struct hz_menu_bat *)ctx;
    hz_bat_geom(M, W, H);
    if (!hz_dentro(M->r, mx, my)) return 1;
    for (int i = 0; i < 3; ++i) if (hz_dentro(hz_bat_boton(M, i), mx, my)) {
#if defined(__x86_64__)
        (void)cpupower_set_profile(i == 0 ? CP_RENDIMIENTO : i == 1 ? CP_EQUILIBRADO : CP_AHORRO, 1);
#endif
        return 0;
    }
    return 0;
}
static int hz_bat_tec(void *ctx, char c) { (void)ctx; return c == 27; }
static void hz_menu_bateria(void)
{
    static struct hz_menu_bat M;
    hz_cj_anima = 1;
    hz_modal(&M, 0, hz_bat_dib, hz_bat_cli, hz_bat_tec);
}

/* ---- SOMA_620_EMOJI: el selector de emoji (Control+.). Pestanas por categoria (y los recientes), una rejilla que se desplaza con
 * la rueda, y flechas + Intro. El emoji elegido se escribe donde estuviera escribiendo, como si se tecleara (console_inject_text,
 * igual que el dictado), cuando el selector ya se ha cerrado. ---- */
#define HZE_COL 10
#define HZE_FIL 6
#define HZE_CEL 44
#define HZE_REC 20
static uint32_t hze_rec[HZE_REC]; static int hze_nrec;
struct hz_sel_emoji { struct hz_rect r; int cat, fila0, sel; uint32_t elegido; int lista[400]; int n; };
static void hze_lista(struct hz_sel_emoji *M)
{
    M->n = 0;
    if (M->cat < 0) { for (int i = 0; i < hze_nrec; i++) for (int k = 0; k < emoji_n(); k++) if (emoji_cp(k) == hze_rec[i]) { M->lista[M->n++] = k; break; } return; }
    for (int k = 0; k < emoji_n() && M->n < 400; k++) if (emoji_cat(k) == M->cat) M->lista[M->n++] = k;
}
static void hze_geom(struct hz_sel_emoji *M, uint32_t W, uint32_t H)
{
    M->r.w = HZE_COL * HZE_CEL + 32; M->r.h = 56 + HZE_FIL * HZE_CEL + 40;
    M->r.x = ((int32_t)W - M->r.w) / 2; M->r.y = ((int32_t)H - M->r.h) / 2;
}
static struct hz_rect hze_pest(const struct hz_sel_emoji *M, int c)   /* c = -1 recientes, 0.. categorias */
{
    struct hz_rect t = { M->r.x + 16 + (c + 1) * 44, M->r.y + 10, 40, 36 }; return t;
}
static void hze_dib(void *ctx, uint32_t W, uint32_t H)
{
    struct hz_sel_emoji *M = (struct hz_sel_emoji *)ctx;
    hze_geom(M, W, H);
    fb_fill_rrect_aa(M->r.x, M->r.y, M->r.w, M->r.h, 14, 0xF5111827u);
    fb_stroke_rrect_aa(M->r.x, M->r.y, M->r.w, M->r.h, 14, 0xFF334155u);
    for (int c = -1; c < emoji_ncat(); c++) {
        struct hz_rect t = hze_pest(M, c);
        if (c == M->cat) fb_fill_rrect_aa(t.x, t.y, t.w, t.h, 8, 0xFF1F2C4Du);
        else if (hz_dentro(t, mouse_x, mouse_y)) fb_fill_rrect_aa(t.x, t.y, t.w, t.h, 8, 0xFF18213Au);
        if (c < 0) si_icon(SI_TIMER, t.x + t.w / 2, t.y + t.h / 2, 18, 0x00CBD5E1u);
        else { int k = 0; while (k < emoji_n() && emoji_cat(k) != c) k++; emoji_dibuja(t.x + 8, t.y + 6, 24, emoji_cp(k), 255); }
    }
    const char *nom = M->cat < 0 ? "Recientes" : emoji_nombre_cat(M->cat);
    si_text_r(M->r.x + M->r.w - 18, M->r.y + 10, 36, nom, 13, 0x0094A3B8u, 1);
    int32_t gx = M->r.x + 16, gy = M->r.y + 56;
    fb_set_clip(gx, gy, HZE_COL * HZE_CEL, HZE_FIL * HZE_CEL);
    for (int f = 0; f < HZE_FIL; f++) for (int c = 0; c < HZE_COL; c++) {
        int i = (M->fila0 + f) * HZE_COL + c; if (i >= M->n) break;
        struct hz_rect cl = { gx + c * HZE_CEL, gy + f * HZE_CEL, HZE_CEL, HZE_CEL };
        if (i == M->sel) fb_fill_rrect_aa(cl.x + 2, cl.y + 2, cl.w - 4, cl.h - 4, 8, 0xFF2A3654u);
        else if (hz_dentro(cl, mouse_x, mouse_y)) fb_fill_rrect_aa(cl.x + 2, cl.y + 2, cl.w - 4, cl.h - 4, 8, 0xFF1B2644u);
        emoji_dibuja(cl.x + 6, cl.y + 6, 32, emoji_cp(M->lista[i]), 255);
    }
    fb_reset_clip();
    if (!M->n) si_text_c(gx, gy, HZE_COL * HZE_CEL, HZE_FIL * HZE_CEL, "Todav\303\255a no has usado ninguno", 13, 0x008592A8u, 0);
    si_text(M->r.x + 18, M->r.y + M->r.h - 34, 28, "Clic o Intro: escribirlo \302\267 rueda o flechas: moverse \302\267 Tab: otra categor\303\255" "a \302\267 Esc: cerrar", 11, 0x008592A8u, 0);
    fb_damage(M->r.x, M->r.y, M->r.w, M->r.h);
}
static void hze_ve(struct hz_sel_emoji *M)                      /* que la seleccion quede a la vista */
{
    if (M->sel < 0) return;
    int f = M->sel / HZE_COL;
    if (f < M->fila0) M->fila0 = f;
    if (f >= M->fila0 + HZE_FIL) M->fila0 = f - HZE_FIL + 1;
}
static void hze_cat(struct hz_sel_emoji *M, int c) { M->cat = c; M->fila0 = 0; hze_lista(M); M->sel = M->n ? 0 : -1; }
static int hze_cli(void *ctx, int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    struct hz_sel_emoji *M = (struct hz_sel_emoji *)ctx;
    hze_geom(M, W, H);
    if (!hz_dentro(M->r, mx, my)) return 1;
    for (int c = -1; c < emoji_ncat(); c++) if (hz_dentro(hze_pest(M, c), mx, my)) { hze_cat(M, c); return 0; }
    int32_t gx = M->r.x + 16, gy = M->r.y + 56;
    if (mx >= gx && my >= gy && mx < gx + HZE_COL * HZE_CEL && my < gy + HZE_FIL * HZE_CEL) {
        int i = (M->fila0 + (my - gy) / HZE_CEL) * HZE_COL + (mx - gx) / HZE_CEL;
        if (i < M->n) { M->elegido = emoji_cp(M->lista[i]); return 1; }
    }
    return 0;
}
static int hze_tec(void *ctx, char c)
{
    struct hz_sel_emoji *M = (struct hz_sel_emoji *)ctx;
    if (c == 27) return 1;
    if (c == '\n' || c == '\r') { if (M->sel >= 0 && M->sel < M->n) { M->elegido = emoji_cp(M->lista[M->sel]); return 1; } return 0; }
    if (c == '\t') { hze_cat(M, M->cat + 1 >= emoji_ncat() ? -1 : M->cat + 1); return 0; }
    int d = c == 2 ? -1 : c == 6 ? 1 : c == 16 ? -HZE_COL : c == 14 ? HZE_COL : 0;   /* flechas: izquierda, derecha, arriba, abajo */
    if (d && M->n) { int s = M->sel + d; if (s < 0) s = 0; if (s >= M->n) s = M->n - 1; M->sel = s; hze_ve(M); }
    return 0;
}
static void hz_selector_emoji(void)
{
    static struct hz_sel_emoji M;
    M.elegido = 0;
    hze_cat(&M, hze_nrec ? -1 : 0);
    hz_cj_anima = 0;
    hz_modal(&M, 1, hze_dib, hze_cli, hze_tec);
    if (M.elegido) {
        int j = 0; while (j < hze_nrec && hze_rec[j] != M.elegido) j++;   /* a los recientes, delante */
        if (j == hze_nrec && hze_nrec < HZE_REC) hze_nrec++;
        if (j >= HZE_REC) j = HZE_REC - 1;
        for (; j > 0; j--) hze_rec[j] = hze_rec[j - 1];
        hze_rec[0] = M.elegido;
        char u[5]; emoji_utf8(M.elegido, u); (void)console_inject_text(u);
        kprint("[emoji] elegido "); kprint(u); kprint("\n");
    }
}

/* clic en la barra: 1 si era suyo (ya atendido) */
static int hz_barra_clic(int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    if (gui_bloqueo_activo || gui_pp_activo || W < 320u || H < 240u) return 0;
    if (hz_deshacer_clic(mx, my, W, H)) return 1;            /* SOMA_473_HZ_VENTANAS */
    if (hz_previa_clic(mx, my)) return 1;                    /* SOMA_909_BARRA_GRUPOS: una miniatura de la vista previa */
    struct hz_barra_g g; hz_geom_actual(W, H, &g);
    if (hz_barra_toque(mx, my, W, H)) return 1;              /* SOMA_938_BARRA_ESCONDIDA: el dedo cerca del borde saca la solapa */
    if (!hz_en_barra(&g, mx, my)) return 0;                  /* SOMA_938: con la barra escondida, solo las solapas a la vista */
    if (hz_dentro(g.fichas, mx, my)) {
        struct hz_ficha f[HZ_FICHAS_MAX]; struct hz_rect r[HZ_FICHAS_MAX], mas; int vis;
        hz_fichas_geom(&g, f, r, &mas, &vis);
        for (int i = 0; i < vis; ++i) if (hz_dentro(r[i], mx, my)) {
            hz_previa_cierra(); hz_pv_bloq = 1; hz_pv_cand_app = (int)f[i].app; hz_pv_cand = f[i].wid;   /* SOMA_909_BARRA_GRUPOS */
            if (f[i].nm >= 2 && f[i].activa) {               /* SOMA_909: un grupo ya delante: la siguiente de las suyas (por orden de apertura) */
                int m = f[i].nm > HZ_GRUPO_MAX ? HZ_GRUPO_MAX : f[i].nm, k = 0;
                while (k < m && f[i].mw[k] != f[i].wid) ++k;
                hz_activa_fx(f[i].mw[(k + 1) % m]);
                return 1;
            }
            if (!f[i].activa) hz_activa_fx(f[i].wid);
            return 1;
        }   /* SOMA_505_GENIO */
        if (mas.w && hz_dentro(mas, mx, my)) { hz_todo_abierto(); return 1; }
        if (hz_dentro(hz_dock_r, mx, my)) hz_todo_abierto();    /* SOMA_474_HZ_ABIERTO: el hueco libre del dock (SOMA_921: fuera, el fondo: nada) */
        return 1;
    }
    if (hz_dentro(g.soma, mx, my)) {
        { hz_super_pedido = 1; return 1; }   /* SOMA_489_HZ_UNICO: el panel (en la conversacion si hay algo que ver) */
        hz_soma_lista = 0;                                     /* SOMA_478_HZ_SOMA */
        if (her_num_windows == 0) agent_global_focus = 1;       /* sin ventanas, el orbe esta a la vista: se escribe en el */
        else her_open_app(APP_AGENT_CHAT, W, H);                 /* con ventanas: la conversacion con SOMA */
        return 1;
    }
    if (hz_dentro(g.monitor, mx, my)) { hz_cajon_abre(APP_SYSMON, g.monitor, W, H); return 1; }   /* SOMA_568_BARRA_CAJONES */
    if (hz_dentro(g.avisos, mx, my)) { hz_menu_avisos(); return 1; }   /* SOMA_609_AVISOS */
    if (hz_dentro(g.captura, mx, my)) { hz_menu_captura(); return 1; }   /* SOMA_614_CAPTURA_BARRA */
    if (g.bateria.w && hz_dentro(g.bateria, mx, my)) { hz_menu_bateria(); return 1; }   /* SOMA_615_BATERIA */
    if (g.privacidad.w && hz_dentro(g.privacidad, mx, my)) { void settings_goto_privacidad(void); hz_cajon_abre_ex(APP_SETTINGS, g.privacidad, W, H, 0); settings_goto_privacidad(); return 1; }   /* SOMA_604 */
    if (hz_dentro(g.red, mx, my)) { hz_cajon_abre(APP_SETTINGS, g.red, W, H); return 1; }   /* SOMA_507_CAJONES: Ajustes > Redes, como cajon */
    if (hz_dentro(g.hora, mx, my)) { hz_cajon_abre(APP_AGENDA, g.hora, W, H); return 1; }   /* SOMA_507_CAJONES: el calendario, como cajon */
    if (hz_dentro(g.ayuda, mx, my)) { hz_ayuda_pedida = 1; return 1; }   /* SOMA_475_HZ_TECLAS: la ayuda de Horizonte */
    if (hz_dentro(g.apagar, mx, my)) { hz_menu_apagar(); return 1; }
    return 1;
}

/* SOMA_489_HZ_UNICO: la barra arriba (por defecto) o abajo (Ajustes o 'escritorio barra'). Las ventanas se mueven con el area util:
 * conservan su sitio respecto al area (se desplazan el alto de la barra) y se encajan dentro. En el hilo del escritorio. */
static void hz_barra_cambia(int arriba, uint32_t W, uint32_t H)
{
    arriba = arriba ? 1 : 0;
    if (arriba == hz_barra_arriba) return;
    struct hz_rect a0 = hz_area_util(W, H);
    hz_barra_arriba = arriba;
    struct hz_rect a = hz_area_util(W, H);
    for (int k = 0; k < 2; ++k) {
        int n = k ? her_min_count : her_num_windows;
        for (int i = 0; i < n; ++i) {
            struct her_win_node *v = k ? &her_minimized[i] : &her_windows[i];
            int32_t x = (int32_t)v->x, y = (int32_t)v->y - a0.y + a.y, w = (int32_t)v->w, h = (int32_t)v->h;
            hz_encaja(a, (int32_t)her_app_min_w(v->app), HER_MIN_H, &x, &y, &w, &h);
            v->x = (uint32_t)x; v->y = (uint32_t)y; v->w = (uint32_t)w; v->h = (uint32_t)h;
            if (v->rh) { v->ry = v->ry - a0.y + a.y; if (v->ry < a.y) v->ry = a.y; }   /* el sitio de antes de maximizar, tambien */
        }
    }
    if (her_num_windows > 0) { const struct her_win_node *t = &her_windows[her_num_windows - 1]; her_win_x = t->x; her_win_y = t->y; her_win_w = t->w; her_win_h = t->h; }
    if (hz_bc) { kfree(hz_bc); hz_bc = 0; } hz_bc_firma = 0;
    her_desk_save();
}

int gui_barra_arriba(void) { return hz_barra_arriba; }                 /* SOMA_489_HZ_UNICO: Ajustes y 'escritorio barra' */
void gui_barra_pon(int arriba) { hz_barra_pedida = arriba ? 1 : 2; }
/* SOMA_938_BARRA_ESCONDIDA: la barra que se esconde (auto) o la fija. Las ventanas maximizadas o en columnas ocupan la nueva area
 * util entera; las demas se encajan en ella. En el hilo del escritorio ('escritorio barra auto|fija'; «BARRAMODO fija» en
 * /etc/escritorio.conf). */
static void hz_barra_modo(int autom, uint32_t W, uint32_t H)
{
    autom = autom ? 1 : 0;
    if (autom == hz_barra_auto) return;
    struct hz_rect a0 = hz_area_util(W, H);
    hz_barra_auto = autom;
    struct hz_rect a = hz_area_util(W, H);
    for (int i = 0; i < her_num_windows; ++i) {
        struct her_win_node *v = &her_windows[i];
        if (v->cajon) continue;
        int32_t x = (int32_t)v->x, y = (int32_t)v->y, w = (int32_t)v->w, h = (int32_t)v->h;
        if (v->max || v->col) {                                    /* lo que ocupaba el area entera (alto), la nueva entera */
            if (y == a0.y) y = a.y;
            if (y + h == a0.y + a0.h || h > a.h) h = a.y + a.h - y;
        }
        hz_encaja(a, (int32_t)her_app_min_w(v->app), HER_MIN_H, &x, &y, &w, &h);
        v->x = (uint32_t)x; v->y = (uint32_t)y; v->w = (uint32_t)w; v->h = (uint32_t)h;
    }
    for (int p = 0; p < HZB_N; ++p) { hzb_obj[p] = 1; hzb_anim[p] = 0; hzb_llamado[p] = 0; hzb_suelta[p] = 0; }
    if (her_num_windows > 0) { const struct her_win_node *t = &her_windows[her_num_windows - 1]; her_win_x = t->x; her_win_y = t->y; her_win_w = t->w; her_win_h = t->h; }
    if (hz_bc) { kfree(hz_bc); hz_bc = 0; } hz_bc_firma = 0;
    (void)hzb_actualiza();
    her_desk_save();
}
int gui_barra_auto(void) { return hz_barra_auto; }
void gui_barra_auto_pon(int autom) { hz_barra_pedida = autom ? 3 : 4; }
void gui_horizonte_abierto(void) { hz_abierto_pedido = 1; }   /* SOMA_474_HZ_ABIERTO */
void gui_horizonte_ayuda(void) { hz_ayuda_pedida = 1; }        /* SOMA_475_HZ_TECLAS */

/* ===================================================================================================================
 * SOMA_472_HZ_CAMPO: el campo «¿Que quieres hacer?» e Inicio.
 * Se abre con la tecla Windows (con Horizonte encendido), con el campo de la barra y, una vez al arrancar, si no hay ventanas.
 * Escribir busca en el catalogo (horizonte_catalogo.h: sin IA, siempre igual). Las coincidencias claras van primero; despues,
 * «Preguntarselo a SOMA» (lo de siempre: la mision del orbe); despues lo demas, abrir Mis archivos y buscar en Internet.
 * Con > delante, lo escrito va al Terminal. Sin texto, ocho categorias con palabras corrientes. La IA solo actua si se elige
 * su fila: un texto que no es una aplicacion va a SOMA con Intro, igual que cuando se escribe en el orbe.
 * =================================================================================================================== */
#include "horizonte_catalogo.h"

/* SOMA_476_HZ_COLUMNAS: icono vectorial de columnas: un marco con dos mitades (o tres) y la elegida rellena; 3 = sacar (marco con una ventana flotante) */
static void hz_ico_columnas(int32_t cx, int32_t cy, int cual, uint32_t col)
{
    int32_t w = 18, h = 14, x = cx - w / 2, y = cy - h / 2;
    fb_stroke_rrect_aa(x, y, w, h, 2, 0xFF000000u | col);
    if (cual == 3) { fb_fill_rect((uint32_t)(x + 5), (uint32_t)(y + 4), 8, 6, col); return; }
    if (cual == 4) { fb_fill_rect((uint32_t)(x + 2), (uint32_t)(y + 2), 5, 3, col); fb_fill_rect((uint32_t)(x + 8), (uint32_t)(y + 2), 5, 3, col); fb_fill_rect((uint32_t)(x + 2), (uint32_t)(y + 6), (uint32_t)(w - 4), (uint32_t)(h - 8), col); return; }   /* SOMA_477_HZ_PILAS: pestanas */
    if (cual == 2) { fb_fill_rect((uint32_t)(x + 7), (uint32_t)(y + 2), 4, (uint32_t)(h - 4), col); return; }
    fb_fill_rect((uint32_t)(x + w / 2), (uint32_t)(y + 1), 1, (uint32_t)(h - 2), col);
    fb_fill_rect((uint32_t)(cual == 0 ? x + 2 : x + w / 2 + 2), (uint32_t)(y + 2), (uint32_t)(w / 2 - 4), (uint32_t)(h - 4), col);
}

enum { HZF_APP = 1, HZF_SOMA, HZF_TERMINAL, HZF_INTERNET, HZF_ARCHIVOS, HZF_VOLVER, HZF_COLUMNA, HZF_RES };   /* HZF_RES: SOMA_612_BUSQUEDA (ent = indice en hz_res) */   /* SOMA_476_HZ_COLUMNAS: HZF_COLUMNA (ent: 0 izq, 1 der, 2 centro, 3 soltar) */
enum { HZA_NADA = 0, HZA_FILA, HZA_TODAS, HZA_RECORRIDO, HZA_ABIERTO, HZA_FONDO };   /* SOMA_474_HZ_ABIERTO: HZA_ABIERTO; SOMA_501_FONDO: HZA_FONDO */
/* SOMA_644_LANZADORES: HZ_INI_FILAS esta ahora en horizonte_catalogo.h (48: cabe el catalogo entero) */
struct hz_fila { int tipo, ent; };
struct hz_inicio {
    char q[SOMA_AGENT_CMD_MAX]; uint32_t qn; int dead, cat, sel;   /* SOMA_495_PANEL_TEXTO: lo que admite SOMA (antes 160: se cortaba) */
    int nf; struct hz_fila f[HZ_INI_FILAS];
    int accion; struct hz_fila elegida;
    struct hz_rect panel, campo, tiles[HZC_N], filas[HZ_INI_FILAS], l_orbita, l_recorrido, l_abierto;
};
static int hz_inicio_visto;                              /* ya se abrio solo en este arranque */
static const int hz_cat_icono[HZC_N] = { SI_EDIT, SI_SEARCH, SI_SEND, SI_FOLDER, SI_MUSIC, SI_SPARK, SI_LIST, SI_GAUGE };

static int hz_q_vacio(const struct hz_inicio *I) { for (uint32_t i = 0; i < I->qn; ++i) if (I->q[i] != ' ') return 0; return 1; }
static const char *hz_q_orden(const struct hz_inicio *I) { return hz_es_orden(I->q); }   /* lo que va tras '>' o 0 */

/* SOMA_476_HZ_COLUMNAS: con una ventana delante, escribir «izquierda», «derecha», «centro», «columna», «mitad» o «soltar» ofrece
 * colocarla. Solo si la palabra escrita es el principio (3 letras o mas) de una de esas. */
static int hz_pref_col(const char *q, const char *pal) { uint32_t n = 0; while (q[n] && q[n] != ' ') { if (q[n] != pal[n]) return 0; ++n; } return n >= 3; }
static void hz_inicio_filas_columna(struct hz_inicio *I)
{
    if (her_num_windows <= 0) return;
    char n[64]; hz_norm(I->q, n, sizeof n);
    const char *q = n; while (*q == ' ') ++q;
    int col = her_windows[her_num_windows - 1].col;
    int izq = hz_pref_col(q, "izquierda"), der = hz_pref_col(q, "derecha"), cen = hz_pref_col(q, "centro") && fb_get_width() >= 1920u;
    int gen = hz_pref_col(q, "columna") || hz_pref_col(q, "columnas") || hz_pref_col(q, "mitad") || hz_pref_col(q, "lado");
    int sol = hz_pref_col(q, "soltar") || hz_pref_col(q, "sacar");
    if (gen) { izq = der = 1; if (fb_get_width() >= 1920u) cen = 1; if (col) sol = 1; }
    if (izq) { I->f[I->nf].tipo = HZF_COLUMNA; I->f[I->nf++].ent = 0; }
    if (der) { I->f[I->nf].tipo = HZF_COLUMNA; I->f[I->nf++].ent = 1; }
    if (cen) { I->f[I->nf].tipo = HZF_COLUMNA; I->f[I->nf++].ent = 2; }
    if (sol && col) { I->f[I->nf].tipo = HZF_COLUMNA; I->f[I->nf++].ent = 3; }
    if (hz_pref_col(q, "apilar") || hz_pref_col(q, "pila") || hz_pref_col(q, "juntar"))   /* SOMA_477_HZ_PILAS: con cada columna ocupada por otra */
        for (int lado = 1; lado <= 3 && I->nf < HZ_INI_FILAS; ++lado) {
            if (lado == col) continue;
            for (int i = her_num_windows - 2; i >= 0; --i) if (her_windows[i].col == lado) { I->f[I->nf].tipo = HZF_COLUMNA; I->f[I->nf++].ent = 1000 + (int)her_windows[i].wid; break; }
        }
}
/* SOMA_612_BUSQUEDA: lo encontrado en Mi unidad y el correo para lo que se escribe (se busca solo cuando cambia el texto) */
#include "buscador.h"
static struct bus_res hz_res[3]; static int hz_res_n; static char hz_res_q[96];
static void hz_res_busca(const struct hz_inicio *I)
{
    uint32_t i = 0; while (i < I->qn && i + 1 < sizeof hz_res_q && hz_res_q[i] == I->q[i]) i++;
    if (i == I->qn && !hz_res_q[i]) return;
    for (i = 0; i < I->qn && i + 1 < sizeof hz_res_q; ++i) hz_res_q[i] = I->q[i];
    hz_res_q[i] = 0;
    hz_res_n = I->qn >= 3 ? bus_busca_rapido(hz_res_q, hz_res, 3) : 0;
}
static void hz_inicio_filas(struct hz_inicio *I)
{
    I->nf = 0;
    if (hz_q_vacio(I)) {
        if (I->cat >= 0) {
            I->f[I->nf].tipo = HZF_VOLVER; I->f[I->nf++].ent = -1;
            for (int i = 0; i < HZ_CATALOGO_N && I->nf < HZ_INI_FILAS; ++i)
                if (hz_catalogo[i].cat & (1 << I->cat)) { I->f[I->nf].tipo = HZF_APP; I->f[I->nf++].ent = i; }
        }
    } else if (hz_q_orden(I)) {
        I->f[0].tipo = HZF_TERMINAL; I->f[0].ent = -1; I->nf = 1;
    } else {
        hz_inicio_filas_columna(I);                           /* SOMA_476_HZ_COLUMNAS: «izquierda», «derecha», «columna», «soltar»... */
        int idx[8], pts[8];
        int k = hz_busca(I->q, idx, pts, 6);
        int frase = 0; for (uint32_t i = 0; i < I->qn; ++i) if (I->q[i] == ' ' && i + 1 < I->qn && I->q[i + 1] != ' ') frase = 1;
        int fuerte = frase ? 95 : 85;                     /* una frase solo abre una aplicacion si es su nombre o un alias exacto */
        for (int i = 0; i < k && I->nf < HZ_INI_FILAS; ++i) if (pts[i] >= fuerte) { I->f[I->nf].tipo = HZF_APP; I->f[I->nf++].ent = idx[i]; }
        hz_res_busca(I);                                      /* SOMA_612_BUSQUEDA */
        for (int i = 0; i < hz_res_n && I->nf < HZ_INI_FILAS - 4; ++i) { I->f[I->nf].tipo = HZF_RES; I->f[I->nf++].ent = i; }
        I->f[I->nf].tipo = HZF_SOMA; I->f[I->nf++].ent = -1;
        for (int i = 0; i < k && I->nf < HZ_INI_FILAS - 2; ++i) if (pts[i] < fuerte) { I->f[I->nf].tipo = HZF_APP; I->f[I->nf++].ent = idx[i]; }
        {   int dup = 0;                                      /* SOMA_485_HZ_FRASES: si «Mis archivos» ya esta en la lista, no se repite */
            for (int i = 0; i < I->nf; ++i) if (I->f[i].tipo == HZF_APP && I->f[i].ent >= 0 && I->f[i].ent < HER_DOCK_ITEM_COUNT && her_dock_items[I->f[i].ent].app == APP_FILE_MANAGER) dup = 1;
            if (!dup) { I->f[I->nf].tipo = HZF_ARCHIVOS; I->f[I->nf++].ent = -1; } }
        I->f[I->nf].tipo = HZF_INTERNET; I->f[I->nf++].ent = -1;
    }
    if (I->sel >= I->nf) I->sel = I->nf ? I->nf - 1 : 0;
    if (I->sel < 0) I->sel = 0;
}


static void hz_fila_texto(const struct hz_inicio *I, const struct hz_fila *f, char *out, uint32_t max)
{
    uint32_t p = 0;
#define HZP(t) do { const char *_t = (t); while (_t && *_t && p + 1 < max) out[p++] = *_t++; } while (0)
    const char *ord = hz_q_orden(I);
    switch (f->tipo) {
    case HZF_APP:      HZP(hz_catalogo[f->ent].nombre); break;
    case HZF_SOMA:     HZP("Pregunt\303\241rselo a SOMA: \302\253"); HZP(I->q); HZP("\302\273"); break;
    case HZF_TERMINAL: HZP("Ejecutar en el Terminal: "); HZP(ord && *ord ? ord : "(escribe la orden)"); break;
    case HZF_INTERNET: HZP("Buscar \302\253"); HZP(I->q); HZP("\302\273 en Internet"); break;
    case HZF_ARCHIVOS: HZP("Buscarlo en Mis archivos"); break;
    case HZF_RES:                                            /* SOMA_612_BUSQUEDA: «nombre · carpeta» o «asunto · Correo de ...» */
        if (f->ent >= 0 && f->ent < hz_res_n) {
            const struct bus_res *r = &hz_res[f->ent];
            HZP(r->titulo); HZP("  \302\267  ");
            const char *d = r->donde; if (d[0] == '/' && d[1] == 'u' && d[8] == 0) d = "Mi unidad"; else if (d[0] == '/' && d[1] == 'u' && d[8] == '/') d += 9;
            HZP(d);
        }
        break;   /* SOMA_485_HZ_FRASES: antes «Abrir Mis archivos (para buscarlo tu)» */
    case HZF_VOLVER:   HZP("Volver"); break;
    case HZF_COLUMNA: {                                      /* SOMA_476_HZ_COLUMNAS */
        char nm[64]; nm[0] = 0; if (her_num_windows > 0) her_win_nombre(&her_windows[her_num_windows - 1], nm, sizeof nm);
        if (f->ent >= 1000) {                                 /* SOMA_477_HZ_PILAS */
            char otro[64]; otro[0] = 0; int ov = her_wid_visible((uint32_t)(f->ent - 1000)); if (ov >= 0) her_win_nombre(&her_windows[ov], otro, sizeof otro);
            HZP("Apilar \302\253"); HZP(nm); HZP("\302\273 con \302\253"); HZP(otro); HZP("\302\273");
        } else
        if (f->ent == 3) { HZP("Sacar \302\253"); HZP(nm); HZP("\302\273 de la columna"); }
        else { HZP("Poner \302\253"); HZP(nm); HZP(f->ent == 0 ? "\302\273 a la izquierda" : f->ent == 1 ? "\302\273 a la derecha" : "\302\273 en el centro"); }
        break; }
    default: break;
    }
#undef HZP
    out[p] = 0;
}


static void hz_q_borra(struct hz_inicio *I)
{
    if (!I->qn) return;
    I->qn--;
    while (I->qn > 0 && ((uint8_t)I->q[I->qn] & 0xC0) == 0x80) I->qn--;
    I->q[I->qn] = 0;
}
static void hz_q_pon(struct hz_inicio *I, const char *s)
{
    while (*s && I->qn + 1 < sizeof I->q) I->q[I->qn++] = *s++;
    I->q[I->qn] = 0;
}


static int hz_inicio_tec(void *ctx, char c)
{
    struct hz_inicio *I = (struct hz_inicio *)ctx;
    hz_inicio_filas(I);
    if (c == 27) {
        if (I->qn) { I->qn = 0; I->q[0] = 0; I->sel = 0; return 0; }
        if (I->cat >= 0) { I->cat = -1; I->sel = 0; return 0; }
        return 1;
    }
    if (c == 16) { if (I->sel > 0) I->sel--; return 0; }
    if (c == 14 || c == '\t') { if (I->sel < I->nf - 1) I->sel++; return 0; }
    if (c == '\r' || c == '\n') {
        if (!I->nf) return 0;
        if (I->f[I->sel].tipo == HZF_VOLVER) { I->cat = -1; I->sel = 0; return 0; }
        I->accion = HZA_FILA; I->elegida = I->f[I->sel]; return 1;
    }
    if (c == '\b' || c == 127) { I->dead = 0; hz_q_borra(I); I->sel = 0; return 0; }
    /* tecla de acento como tecla muerta, igual que en el orbe */
    if (c == 0x27 || (uint8_t)c == 0xB4 || c == 0x60) { if (I->dead) { hz_q_pon(I, "'"); } I->dead = 1; return 0; }
    if (c == 0x22) { I->dead = 2; return 0; }
    if ((uint8_t)c >= 32 && (uint8_t)c != 127) {
        if (I->dead == 1) {
            const char *m = 0;
            switch (c) { case 'a': m = "\303\241"; break; case 'e': m = "\303\251"; break; case 'i': m = "\303\255"; break; case 'o': m = "\303\263"; break; case 'u': m = "\303\272"; break;
                         case 'A': m = "\303\201"; break; case 'E': m = "\303\211"; break; case 'I': m = "\303\215"; break; case 'O': m = "\303\223"; break; case 'U': m = "\303\232"; break; default: break; }
            I->dead = 0;
            if (m) { hz_q_pon(I, m); I->sel = 0; return 0; }
            hz_q_pon(I, "'");
        } else if (I->dead == 2) {
            I->dead = 0;
            if (c == 'u') { hz_q_pon(I, "\303\274"); return 0; }
            if (c == 'U') { hz_q_pon(I, "\303\234"); return 0; }
            hz_q_pon(I, "\"");
        }
        char one[2] = { c, 0 }; hz_q_pon(I, one);
        I->cat = -1; I->sel = 0;
    }
    return 0;
}

/* ---- el recorrido de 2 minutos: cinco tarjetas, se puede saltar ---- */
struct hz_rec { int paso; int fin; struct hz_rect r, sig, sal; };
static const char *const hz_rec_tit[5] = { "La barra", "Lo que tienes abierto", "Apartar una ventana", "SOMA", "Si te pierdes" };
static const char *const hz_rec_txt[5][3] = {
    { "La barra est\303\241 siempre arriba (o abajo, en Ajustes), en el mismo orden.", "A la izquierda, el orbe de SOMA: \303\241brelo para buscar, abrir", "lo que necesites o preguntarle. Lo que abras sale en la barra." },   /* SOMA_489_HZ_UNICO */
    { "Cada ventana abierta tiene su ficha en la barra.", "Un clic en la ficha pone la ventana delante.", "Clic derecho en la barra: todo lo abierto, con su estado." },
    { "En el t\303\255tulo de cada ventana: \342\200\223 la aparta (sigue abierta,", "con su ficha en la barra); el cuadrado la maximiza; \303\227 la cierra.", "Si te equivocas, \302\253Deshacer\302\273 aparece unos segundos." },
    { "El orbe de la barra es SOMA, tu ayudante.", "Escribe tu pregunta arriba y elige \302\253Pregunt\303\241rselo a SOMA\302\273,", "o mant\303\251n pulsada la tecla Alt y h\303\241blale." },
    { "La tecla Windows abre este inicio desde cualquier sitio.", "Alt+Tab cambia de ventana. La \302\253?\302\273 de la barra, o F1, ense\303\261a", "la ayuda. El bot\303\263n rojo de la barra apaga el equipo." },
};
static const char *const hz_rec_txt_panel[2][3] = {                  /* SOMA_484_HZ_PANEL: los pasos 4 y 5 con el panel de SOMA */
    { "SOMA, tu ayudante, vive en un panel a la izquierda.", "La tecla Windows lo abre y aparta un poco tus ventanas;", "al cerrarlo vuelven a su sitio. Preg\303\272ntale lo que quieras." },
    { "Tambi\303\251n puedes empezar a escribir con el escritorio vac\303\255o.", "Alt+Tab cambia de ventana. La \302\253?\302\273 de la barra, o F1, ense\303\261a", "la ayuda. El bot\303\263n rojo de la barra apaga el equipo." },
};
static void hz_rec_geom(struct hz_rec *R, uint32_t W, uint32_t H)
{
    struct hz_rect a = hz_area_util(W, H);
    R->r.w = (int32_t)W - 60; if (R->r.w > 620) R->r.w = 620; R->r.h = 230;
    R->r.x = ((int32_t)W - R->r.w) / 2; R->r.y = (a.h - R->r.h) / 2;
    R->sig.w = 130; R->sig.h = 36; R->sig.x = R->r.x + R->r.w - 24 - R->sig.w; R->sig.y = R->r.y + R->r.h - 52;
    R->sal.w = 110; R->sal.h = 36; R->sal.x = R->sig.x - 12 - R->sal.w; R->sal.y = R->sig.y;
}
static void hz_rec_dib(void *ctx, uint32_t W, uint32_t H)
{
    struct hz_rec *R = (struct hz_rec *)ctx;
    hz_rec_geom(R, W, H);
    fb_fill_rrect_aa(R->r.x, R->r.y, R->r.w, R->r.h, 14, 0xF00E1526u);
    fb_stroke_rrect_aa(R->r.x, R->r.y, R->r.w, R->r.h, 14, 0xFF6B93D6u);
    char cab[40]; uint32_t q = 0; const char *t = "Paso "; while (*t) cab[q++] = *t++; cab[q++] = (char)('1' + R->paso); t = " de 5"; while (*t) cab[q++] = *t++; cab[q] = 0;
    si_text(R->r.x + 24, R->r.y + 16, 22, cab, 12, 0x008FA3C6u, 0);
    si_text(R->r.x + 24, R->r.y + 40, 30, hz_rec_tit[R->paso], 20, 0x00FFFFFFu, 1);
    for (int i = 0; i < 3; ++i) si_text(R->r.x + 24, R->r.y + 82 + i * 26, 24, R->paso >= 3 ? hz_rec_txt_panel[R->paso - 3][i] : hz_rec_txt[R->paso][i], 15, 0x00D5DEEDu, 0);
    int h1 = hz_dentro(R->sig, mouse_x, mouse_y), h2 = hz_dentro(R->sal, mouse_x, mouse_y);
    fb_fill_rrect_aa(R->sig.x, R->sig.y, R->sig.w, R->sig.h, 8, h1 ? 0xFF3B82F6u : 0xFF2563EBu);
    si_text_c(R->sig.x, R->sig.y, R->sig.w, R->sig.h, R->paso == 4 ? "Entendido" : "Siguiente", 14, 0x00FFFFFFu, 1);
    if (R->paso < 4) { fb_stroke_rrect_aa(R->sal.x, R->sal.y, R->sal.w, R->sal.h, 8, h2 ? 0xFF6B93D6u : 0xFF2E4673u); si_text_c(R->sal.x, R->sal.y, R->sal.w, R->sal.h, "Saltar", 14, 0x00CFE0FFu, 0); }
}
static int hz_rec_cli(void *ctx, int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    struct hz_rec *R = (struct hz_rec *)ctx;
    hz_rec_geom(R, W, H);
    if (hz_dentro(R->sig, mx, my)) { if (R->paso == 4) return 1; R->paso++; return 0; }
    if (R->paso < 4 && hz_dentro(R->sal, mx, my)) return 1;
    return 0;
}
static int hz_rec_tec(void *ctx, char c)
{
    struct hz_rec *R = (struct hz_rec *)ctx;
    if (c == 27) return 1;
    if (c == '\r' || c == '\n' || c == ' ' || c == 6) { if (R->paso == 4) return 1; R->paso++; }
    if (c == 2 && R->paso > 0) R->paso--;
    return 0;
}
static void hz_recorrido(void) { static struct hz_rec R; R.paso = 0; R.fin = 0; hz_modal(&R, 1, hz_rec_dib, hz_rec_cli, hz_rec_tec); }

/* busqueda en Internet: la misma direccion que usa el navegador para el texto libre (DuckDuckGo en HTML) */
static void hz_url_busqueda(const char *q, char *out, uint32_t max)
{
    const char *pre = "https://html.duckduckgo.com/html/?q="; uint32_t p = 0;
    while (*pre && p + 1 < max) out[p++] = *pre++;
    for (const unsigned char *s = (const unsigned char *)q; *s && p + 4 < max; ++s) {
        if ((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || *s == '-' || *s == '.' || *s == '_') out[p++] = (char)*s;
        else if (*s == ' ') out[p++] = '+';
        else { out[p++] = '%'; out[p++] = "0123456789ABCDEF"[*s >> 4]; out[p++] = "0123456789ABCDEF"[*s & 15]; }
    }
    out[p] = 0;
}

/* abre Inicio y hace lo elegido. Devuelve 1 si ha cambiado algo (hay que repintar). */
static int hz_panel(uint32_t W, uint32_t H);                  /* SOMA_484_HZ_PANEL: gui_panel.c */
static int hz_inicio_hace(struct hz_inicio *Ip, uint32_t W, uint32_t H);
static int hz_inicio(uint32_t W, uint32_t H)
{
    return hz_panel(W, H);                                   /* SOMA_484_HZ_PANEL; SOMA_489_HZ_UNICO: el panel de SOMA (el Inicio centrado se ha quitado) */
}
/* SOMA_484_HZ_PANEL: lo elegido en Inicio (o en el panel), ya cerrado */
static int hz_inicio_hace(struct hz_inicio *Ip, uint32_t W, uint32_t H)
{
    struct hz_inicio I = *Ip;
    if (I.accion == HZA_NADA) return 1;
    if (I.accion == HZA_RECORRIDO) { hz_recorrido(); return 1; }
    if (I.accion == HZA_ABIERTO) { hz_todo_abierto(); return 1; }   /* SOMA_474_HZ_ABIERTO */
    if (I.accion == HZA_FONDO) { hz_fondo_elige(); return 1; }     /* SOMA_501_FONDO */
    struct hz_fila f = I.elegida;
    if (f.tipo == HZF_APP && f.ent >= 0 && f.ent < HER_DOCK_ITEM_COUNT) {
        enum app_mode app = her_dock_items[f.ent].app;
        if (app == APP_FILE_MANAGER) her_open_app_path(APP_FILE_MANAGER, "/usuario", W, H);
        else if (hz_cajon_de(app, W, H)) { }                 /* SOMA_568_BARRA_CAJONES: Ajustes, Calendario y Monitor, colgados de su icono */
        else her_open_app(app, W, H);
        if (agent_global_len && I.qn) { agent_global_len = 0; agent_global_cursor = 0; agent_global_cmd[0] = 0; }
    } else if (f.tipo == HZF_SOMA) {
        uint32_t n = I.qn < SOMA_AGENT_CMD_MAX - 1 ? I.qn : SOMA_AGENT_CMD_MAX - 1;
        for (uint32_t i = 0; i < n; ++i) agent_global_cmd[i] = I.q[i];
        agent_global_cmd[n] = 0; agent_global_len = n; agent_global_cursor = n;
        agent_global_focus = her_num_windows == 0;
        submit_global_agent_prompt(HER_CLI_X(her_win_x), HER_CLI_Y(her_win_y), HER_CLI_W(her_win_w), HER_CLI_H(her_win_h));
    } else if (f.tipo == HZF_TERMINAL) {
        const char *o = hz_q_orden(&I);
        if (o && *o) gui_terminal_run(o); else her_open_app(APP_TERMINAL_SHELL, W, H);
    } else if (f.tipo == HZF_INTERNET) {
        static char url[512]; hz_url_busqueda(I.q, url, sizeof url);
        her_open_app(APP_WEB_BROWSER, W, H);
        browser_load_url(url);
    } else if (f.tipo == HZF_ARCHIVOS) {
        her_open_app_path(APP_FILE_MANAGER, "/usuario", W, H);
    } else if (f.tipo == HZF_RES && f.ent >= 0 && f.ent < hz_res_n) {   /* SOMA_612_BUSQUEDA */
        (void)bus_abre(&hz_res[f.ent]);
    } else if (f.tipo == HZF_COLUMNA && her_num_windows > 0) {   /* SOMA_476_HZ_COLUMNAS */
        struct hz_mov mv; hz_mov_antes(&mv, her_num_windows - 1);   /* SOMA_498_MOVIMIENTO */
        if (f.ent >= 1000) { int ov = her_wid_visible((uint32_t)(f.ent - 1000)); if (ov >= 0 && her_windows[ov].col) hz_columna_pon(her_num_windows - 1, her_windows[ov].col, W, H); }   /* SOMA_477_HZ_PILAS */
        else if (f.ent == 3) hz_columna_suelta(her_num_windows - 1, W, H);
        else hz_columna_pon(her_num_windows - 1, f.ent == 0 ? 1 : f.ent == 1 ? 3 : 2, W, H);
        hz_mov_despues(&mv);
    }
    return 1;
}

/* ===================================================================================================================
 * SOMA_473_HZ_VENTANAS: Apartar, Maximizar y Cerrar con nombre; Deshacer; menu del clic derecho.
 * Con Horizonte, el titulo de cada ventana tiene tres botones:
 *   –  Apartar   (lo que hacia la X: la ventana sigue abierta y su ficha queda en la barra)
 *   □  Maximizar (ocupa el area util; otra vez, o arrastrar el titulo, la deja como estaba; tambien con doble clic en el titulo)
 *   ×  Cerrar    (la ruta de cierre de siempre; con cambios sin guardar, avisa y pide un segundo clic en 8 s)
 * Tras apartar o maximizar aparece unos segundos sobre la barra «Has apartado Correo · Deshacer». Cerrar no se deshace.
 * El clic derecho en una ficha de la barra abre un menu (traer, apartar, maximizar, cerrar): con
 * Horizonte, el clic derecho ya no cierra nada de golpe.
 * =================================================================================================================== */
enum { HZD_NADA = 0, HZD_APARTAR, HZD_MAXIMIZAR, HZD_RESTAURAR, HZD_COLUMNA };
static struct { int tipo; uint32_t wid; int32_t x, y, w, h; uint8_t max, col; int32_t rx, ry, rw, rh; uint64_t hasta; char txt[96]; } hz_dh;   /* SOMA_476_HZ_COLUMNAS: col */

static void hz_deshacer_apunta(int tipo, const struct her_win_node *v)
{
    if (!v) return;
    hz_dh.tipo = tipo; hz_dh.wid = v->wid;
    hz_dh.x = (int32_t)v->x; hz_dh.y = (int32_t)v->y; hz_dh.w = (int32_t)v->w; hz_dh.h = (int32_t)v->h;
    hz_dh.max = v->max; hz_dh.col = v->col; hz_dh.rx = v->rx; hz_dh.ry = v->ry; hz_dh.rw = v->rw; hz_dh.rh = v->rh;
    hz_dh.hasta = timer_get_uptime_ms() + 8000u;
    char nm[64]; her_win_nombre(v, nm, sizeof nm);
    const char *pre = tipo == HZD_APARTAR ? "Has apartado " : tipo == HZD_MAXIMIZAR ? "Has maximizado " : tipo == HZD_RESTAURAR ? "Has restaurado " : tipo == HZD_COLUMNA && !v->col ? "Has puesto en columna " : "Has sacado de la columna ";
    uint32_t p = 0;
    while (*pre && p + 1 < sizeof hz_dh.txt) hz_dh.txt[p++] = *pre++;
    for (const char *t = nm; *t && p + 1 < sizeof hz_dh.txt; ++t) hz_dh.txt[p++] = *t;
    hz_dh.txt[p] = 0;
}
static int hz_dh_hay(void) { return hz_dh.tipo != 0; }   /* SOMA_1607_RITMO */
static int hz_dh_vivo(void) { return hz_dh.tipo && timer_get_uptime_ms() < hz_dh.hasta && her_wid_viva(hz_dh.wid); }
static void hz_dh_geom(uint32_t W, uint32_t H, struct hz_rect *caja, struct hz_rect *boton)
{
    int32_t tw = si_text_w(hz_dh.txt, 13, 0);
    caja->w = tw + 32 + 114; if (caja->w > (int32_t)W - 24) caja->w = (int32_t)W - 24;   /* SOMA_480_HZ_PULIDO: el boton lleva icono */
    caja->h = 38; caja->x = (int32_t)W - caja->w - 12; caja->y = hz_junto_barra_y(H, caja->h, 10);
    boton->w = 104; boton->h = 28; boton->x = caja->x + caja->w - boton->w - 6; boton->y = caja->y + 5;
}
static void hz_deshacer_dibuja(uint32_t W, uint32_t H)
{
    if (!hz_dh_vivo()) { hz_dh.tipo = 0; return; }
    struct hz_rect c, b; hz_dh_geom(W, H, &c, &b);
    fb_fill_rrect_aa(c.x, c.y, c.w, c.h, 10, 0xF0141C33u);
    fb_stroke_rrect_aa(c.x, c.y, c.w, c.h, 10, 0xFF3B5A8Cu);
    si_text_fit(c.x + 14, c.y, c.h, hz_dh.txt, c.w - 14 - b.w - 16, 13, 0x00E8EEF8u, 0);
    int hov = hz_dentro(b, g_mouse_x_s, g_mouse_y_s);
    fb_fill_rrect_aa(b.x, b.y, b.w, b.h, 7, hov ? 0xFF3B82F6u : 0xFF2563EBu);
    si_icon(SI_UNDO, b.x + 18, b.y + b.h / 2, 14, 0x00FFFFFFu);   /* SOMA_480_HZ_PULIDO */
    si_text_c(b.x + 22, b.y, b.w - 26, b.h, "Deshacer", 13, 0x00FFFFFFu, 1);
    fb_damage(c.x, c.y, c.w + 1, c.h + 1);
}
static void hz_deshacer_hace(void)
{
    int tipo = hz_dh.tipo; hz_dh.tipo = 0;
    if (tipo == HZD_APARTAR) { int mi = her_wid_apartada(hz_dh.wid); if (mi >= 0) her_restore_minimized(mi); return; }
    int vi = her_wid_visible(hz_dh.wid);
    if (vi < 0) { int mi = her_wid_apartada(hz_dh.wid); if (mi < 0) return; her_restore_minimized(mi); vi = her_wid_visible(hz_dh.wid); if (vi < 0) return; }
    struct her_win_node *v = &her_windows[vi];
    v->x = (uint32_t)hz_dh.x; v->y = (uint32_t)hz_dh.y; v->w = (uint32_t)hz_dh.w; v->h = (uint32_t)hz_dh.h;
    v->max = hz_dh.max; v->col = hz_dh.col; v->rx = hz_dh.rx; v->ry = hz_dh.ry; v->rw = hz_dh.rw; v->rh = hz_dh.rh;
    hz_activa(v->wid);
}
static int hz_deshacer_clic(int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    if (!hz_dh_vivo()) return 0;
    struct hz_rect c, b; hz_dh_geom(W, H, &c, &b);
    if (!hz_dentro(c, mx, my)) return 0;
    if (hz_dentro(b, mx, my)) {
        struct hz_mov mv; hz_mov_antes(&mv, hz_dh.tipo != HZD_APARTAR ? her_wid_visible(hz_dh.wid) : -1);   /* SOMA_498_MOVIMIENTO */
        hz_deshacer_hace();
        hz_mov_despues(&mv);
    }
    return 1;
}

static void hz_sync_top(void)
{
    if (her_num_windows <= 0) return;
    const struct her_win_node *t = &her_windows[her_num_windows - 1];
    her_win_x = t->x; her_win_y = t->y; her_win_w = t->w; her_win_h = t->h; her_active_win_idx = her_num_windows - 1;
}

/* ---- SOMA_498_MOVIMIENTO: la ventana que cambia de sitio (maximizar, restaurar, columnas, soltarla en una columna, deshacer) se
 * desliza desde donde estaba hasta el nuevo sitio en ~160 ms; antes estaba en un sitio un fotograma y en otro el siguiente. Se pinta
 * de verdad dos veces (lo de debajo sin ella y el final) y los pasos intermedios son copias escaladas: no cuesta repintar ninguna
 * aplicacion por paso. Solo la de delante (la que se ve entera); 'escritorio movimiento off' lo quita. ---- */
int hz_mov_on = 1;                                         /* escritorio movimiento on|off (src/agent/shell_apps.c) */
static int hz_mov_ocultando;                               /* pintando lo de debajo sin la ventana: sin la indicacion del escritorio vacio */
static void hz_mov_antes(struct hz_mov *m, int vi)
{
    m->wid = 0;
    if (!hz_mov_on || !g_gui_loop_on || vi < 0 || vi >= her_num_windows) return;
    const struct her_win_node *v = &her_windows[vi];
    m->wid = v->wid; m->x = (int32_t)v->x; m->y = (int32_t)v->y; m->w = (int32_t)v->w; m->h = (int32_t)v->h;
}
static int32_t hz_mov_suave(uint64_t t, uint32_t dur)
{
    if (t >= dur) return 1024;
    int64_t q = 1024 - (int64_t)t * 1024 / dur;
    return (int32_t)(1024 - q * q / 1024 * q / 1024);
}
static void hz_mov_despues(const struct hz_mov *m)
{
    if (!m->wid) return;
    int vi = her_wid_visible(m->wid);
    if (vi < 0 || vi != her_num_windows - 1) return;
    const struct her_win_node *v = &her_windows[vi];
    int32_t x1 = (int32_t)v->x, y1 = (int32_t)v->y, w1 = (int32_t)v->w, h1 = (int32_t)v->h;
    if (x1 == m->x && y1 == m->y && w1 == m->w && h1 == m->h) return;
    struct hz_rect ar = hz_area_util(fb_get_width(), fb_get_height());   /* sin tocar la barra */
    int32_t ux0 = (m->x < x1 ? m->x : x1) - 24, uy0 = (m->y < y1 ? m->y : y1) - 24;
    int32_t ux1 = (m->x + m->w > x1 + w1 ? m->x + m->w : x1 + w1) + 24, uy1 = (m->y + m->h > y1 + h1 ? m->y + m->h : y1 + h1) + 24;
    if (ux0 < ar.x) ux0 = ar.x;
    if (uy0 < ar.y) uy0 = ar.y;
    if (ux1 > ar.x + ar.w) ux1 = ar.x + ar.w;
    if (uy1 > ar.y + ar.h) uy1 = ar.y + ar.h;
    int32_t uw = ux1 - ux0, uh = uy1 - uy0;
    if (uw <= 0 || uh <= 0 || w1 <= 0 || h1 <= 0) return;
    her_borde_apaga();
    hz_mov_ocultando = 1; her_num_windows--; her_refresh_all(); her_num_windows++; hz_mov_ocultando = 0;   /* lo de debajo, sin ella */
    uint32_t *bg = fb_rect_save(ux0, uy0, uw, uh);
    her_refresh_all();                                             /* el final, de verdad */
    uint32_t *img = fb_rect_save(x1, y1, w1, h1), *fin = fb_rect_save(ux0, uy0, uw, uh);
    if (bg && img && fin) {
        uint64_t t0 = timer_get_uptime_ms();
        for (;;) {
            int32_t e = hz_mov_suave(timer_get_uptime_ms() - t0, 160u);
            if (e >= 1024) break;
            int32_t x = m->x + (x1 - m->x) * e / 1024, y = m->y + (y1 - m->y) * e / 1024;
            int32_t w = m->w + (w1 - m->w) * e / 1024, h = m->h + (h1 - m->h) * e / 1024;
            fb_blit(ux0, uy0, bg, uw, uh, uw);
            for (int k = 0; k < 6; ++k) fb_fill_rect_alpha(x - 3 + k, y + 6 + k, w + 6 - 2 * k, h, 0x0E000000u);   /* algo de sombra */
            fb_blit_scale(x, y, w, h, img, w1, h1, w1);
            fb_damage(ux0, uy0, uw, uh);
            if (hz_anim_raton() == 2) break;                 /* SOMA_510_ANIM_LIBRE: el raton no se para; un clic la termina */
            mouse_draw_cursor(mouse_x, mouse_y);
            fb_present();
            thread_sleep(1);
        }
        fb_blit(ux0, uy0, fin, uw, uh, uw);
        fb_damage(ux0, uy0, uw, uh);
    }
    if (bg) kfree(bg);
    if (img) kfree(img);
    if (fin) kfree(fin);
}

/* ---- SOMA_505_GENIO: apartar y traer una ventana como un fluido que se pega a la barra y se despega de ella (efecto «genio», a la
 * manera de los cajones del 503). Al apartar: de la ficha sale un hilo que alcanza el borde de la ventana; ese borde se pega a la
 * barra, la ventana se estrecha hacia la ficha con una curva en S (la union con la barra se ensancha con un chaflan curvo, como los
 * cajones) y el resto se escurre dentro. Al traer, lo mismo al reves: la ventana brota de su ficha y al final el borde se despega
 * dejando un hilo que adelgaza hasta romperse. Se pinta la ventana de verdad una vez y los pasos son filas copiadas y escaladas de esa
 * imagen; va por tiempo (340/380 ms). 'escritorio movimiento off' (498) lo quita. ---- */
#define HZ_GN_AP_MS 340u
#define HZ_GN_TR_MS 380u
static int32_t hz_gn_suave(int32_t q)                    /* 0..1024 -> 0..1024, suave al empezar y al acabar */
{
    if (q <= 0) return 0;
    if (q >= 1024) return 1024;
    return (int32_t)((int64_t)q * q / 1024 * (3072 - 2 * q) / 1024);
}
static int32_t hz_gn_tramo(int32_t e, int32_t a, int32_t b) { return hz_gn_suave(b > a ? (e - a) * 1024 / (b - a) : (e >= b ? 1024 : 0)); }
static uint32_t hz_gn_raiz(uint32_t v) { uint32_t r = 0, b = 1u << 30; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return r; }
/* la ficha de la ventana wid en la barra (si no cabe, el boton «mas» o el centro de la zona de fichas) */
static struct hz_rect hz_gn_ficha(uint32_t wid, uint32_t W, uint32_t H, int *abajo, int32_t *yb)
{
    struct hz_barra_g g; hz_geom_actual(W, H, &g);
    struct hz_ficha f[HZ_FICHAS_MAX]; struct hz_rect r[HZ_FICHAS_MAX], mas; int vis = 0;
    int n = hz_fichas_geom(&g, f, r, &mas, &vis);
    *abajo = g.barra.y > (int32_t)H / 2;
    *yb = *abajo ? g.barra.y : g.barra.y + g.barra.h;
    for (int i = 0; i < vis && i < n; ++i) if (hz_ficha_tiene(&f[i], wid)) return r[i];   /* SOMA_909: tambien dentro de un grupo */
    if (mas.w > 0) return mas;
    struct hz_rect c = { g.fichas.x + g.fichas.w / 2 - 40, g.barra.y, 80, g.barra.h }; return c;
}
/* un paso: e = 0 (ventana en su sitio) .. 1024 (dentro de la ficha) */
static void hz_gn_paso(const uint32_t *img, int32_t x0, int32_t y0, int32_t w, int32_t h, struct hz_rect fi, int abajo, int32_t yb,
                       int32_t e, uint32_t hilo, int32_t cx0, int32_t cx1, int32_t cy0, int32_t cy1)
{
    int32_t d0 = abajo ? yb - (y0 + h) : y0 - yb, d1 = d0 + h;   /* distancias a la barra del borde cercano y del lejano */
    if (d0 < 0) d0 = 0;
    if (d1 < d0 + 1) d1 = d0 + 1;
    int32_t s1 = hz_gn_tramo(e, 0, 470), s2 = hz_gn_tramo(e, 180, 1024), a = hz_gn_tramo(e, 0, 560);
    int32_t dT = d0 - d0 * s1 / 1024, dB = d1 - d1 * s2 / 1024;
    if (dB < dT) dB = dT;
    int32_t fc2 = 2 * fi.x + fi.w, fw = fi.w - 8 < 24 ? 24 : fi.w - 8;   /* centro (x2) y ancho del cuello en la ficha */
    int32_t wc2 = 2 * x0 + w, D = d1 * 9 / 10 + 1, R = 14 * a / 1024;      /* hasta donde llega el embudo y el chaflan de la union */
    for (int32_t d = 0; d <= dB; ++d) {
        int32_t Y = abajo ? yb - 1 - d : yb + d;
        if (Y < cy0 || Y >= cy1) continue;
        if (d < dT) {                                        /* el hilo: delgado en medio, mas ancho en los extremos */
            if (s1 <= 0 || dT <= 0) continue;
            int32_t m = dT / 2 > 0 ? dT / 2 : 1, q = (d - m) * 1024 / m; if (q < 0) q = -q;
            int32_t hw = fw * s1 / 2048 * (300 + 724 * q / 1024 * q / 1024) / 1024;
            if (d < R) hw += R - (int32_t)hz_gn_raiz((uint32_t)(R * R - (R - d) * (R - d)));
            if (hw < 1) continue;
            int32_t xl = fc2 / 2 - hw, xr = fc2 / 2 + hw;
            if (xl < cx0) xl = cx0;
            if (xr > cx1) xr = cx1;
            if (xr > xl) fb_fill_rect((uint32_t)xl, (uint32_t)Y, (uint32_t)(xr - xl), 1, hilo);
            continue;
        }
        int32_t k = d * 1024 / D; if (k > 1024) k = 1024;
        int32_t f = hz_gn_suave(k);                          /* 0 junto a la barra, 1024 lejos: la curva en S del embudo */
        int32_t c2 = fc2 + (int32_t)((int64_t)(wc2 - fc2) * f / 1024), hw = fw / 2 + (int32_t)((int64_t)(w / 2 - fw / 2) * f / 1024);
        c2 = wc2 + (int32_t)((int64_t)(c2 - wc2) * a / 1024);
        hw = w / 2 + (int32_t)((int64_t)(hw - w / 2) * a / 1024);
        if (dT <= 0 && d < R) hw += R - (int32_t)hz_gn_raiz((uint32_t)(R * R - (R - d) * (R - d)));   /* pegada: se abre al tocar la barra */
        int32_t u = dB > dT ? (d - dT) * 1024 / (dB - dT) : 0;
        int32_t fila = u * h / 1024; if (fila >= h) fila = h - 1;
        if (abajo) fila = h - 1 - fila;
        int32_t xl = c2 / 2 - hw, xr = c2 / 2 + hw;
        if (xr - xl < 1) continue;
        int32_t sx = 0, sw = w;                              /* recorte sin deformar: la parte de la fila que queda dentro */
        int32_t ancho = xr - xl;
        if (xl < cx0) { int32_t c = cx0 - xl; sx = (int32_t)((int64_t)c * w / ancho); xl = cx0; }
        if (xr > cx1) { int32_t c = xr - cx1; sw = w - (int32_t)((int64_t)c * w / ancho); xr = cx1; }
        sw -= sx;
        if (xr <= xl || sw <= 0) continue;
        fb_blit_scale(xl, Y, xr - xl, 1, img + (uint32_t)fila * (uint32_t)w + (uint32_t)sx, sw, 1, w);
    }
}
/* anima la ventana (imagen img en x0,y0,w,h) entre su sitio y la ficha; fondo = la pantalla sin ella en la zona (ux0,uy0,uw,uh) */
static void hz_gn_anima(const uint32_t *img, int32_t x0, int32_t y0, int32_t w, int32_t h, struct hz_rect fi, int abajo, int32_t yb,
                        const uint32_t *bg, int32_t ux0, int32_t uy0, int32_t uw, int32_t uh, int traer)
{
    uint32_t hilo = img[(uint32_t)(abajo ? h - 2 : 1) * (uint32_t)w + (uint32_t)(w / 2)] & 0x00FFFFFFu;   /* el color del borde de la ventana */
    int tema = fb_tema_puesto(); fb_tema_pon(0);              /* son pixeles ya pintados: sin volver a pasar por el tema */
    uint32_t dur = traer ? HZ_GN_TR_MS : HZ_GN_AP_MS;
    uint64_t t0 = timer_get_uptime_ms();
    for (;;) {
        uint64_t t = timer_get_uptime_ms() - t0;
        if (t >= dur) break;
        int32_t e = (int32_t)(t * 1024 / dur);
        if (traer) e = 1024 - e;
        fb_blit(ux0, uy0, bg, uw, uh, uw);
        hz_gn_paso(img, x0, y0, w, h, fi, abajo, yb, e, hilo, ux0, ux0 + uw, uy0, uy0 + uh);
        fb_damage(ux0, uy0, uw, uh);
        if (hz_anim_raton() == 2) break;                     /* SOMA_510_ANIM_LIBRE */
        mouse_draw_cursor(mouse_x, mouse_y);
        fb_present();
        thread_sleep(1);
    }
    fb_tema_pon(tema);
}
/* la zona que toca la animacion: la ventana, la ficha y lo que hay entre ellas, sin pisar la barra */
static void hz_gn_zona(int32_t x0, int32_t y0, int32_t w, int32_t h, struct hz_rect fi, int abajo, int32_t yb, uint32_t W, uint32_t H,
                       int32_t *ux0, int32_t *uy0, int32_t *uw, int32_t *uh)
{
    int32_t a = (x0 < fi.x ? x0 : fi.x) - 20, b = (x0 + w > fi.x + fi.w ? x0 + w : fi.x + fi.w) + 20;
    int32_t c = abajo ? y0 : yb, d = abajo ? yb : y0 + h;
    if (a < 0) a = 0;
    if (b > (int32_t)W) b = (int32_t)W;
    if (c < 0) c = 0;
    if (d > (int32_t)H) d = (int32_t)H;
    *ux0 = a; *uy0 = c; *uw = b - a; *uh = d - c;
}
static int hz_gn_puede(void) { return hz_mov_on && g_gui_loop_on && !gui_stress_n && !fb_user_exclusive(); }
/* apartar la ventana idx con la animacion */
static void hz_genio_apartar(int idx)
{
    if (idx < 0 || idx >= her_num_windows) return;
    uint32_t W = fb_get_width(), H = fb_get_height();
    int anima = hz_gn_puede() && idx == her_num_windows - 1;
    uint32_t wid = her_windows[idx].wid, *img = 0;
    int32_t x0 = (int32_t)her_windows[idx].x, y0 = (int32_t)her_windows[idx].y, w = (int32_t)her_windows[idx].w, h = (int32_t)her_windows[idx].h;
    if (anima && w > 8 && h > 8 && x0 >= 0 && y0 >= 0 && x0 + w <= (int32_t)W && y0 + h <= (int32_t)H) {
        her_borde_apaga();
        her_refresh_all();                                    /* la ventana tal como esta ahora */
        img = fb_rect_save(x0, y0, w, h);
        hz_mini_toma(idx);                                    /* SOMA_909_BARRA_GRUPOS: su miniatura, tal como se aparta */
    }
    her_minimize_window(idx);
    if (!img) return;
    if (her_wid_apartada(wid) < 0) { kfree(img); return; }
    her_refresh_all();                                        /* lo de debajo, ya sin ella (y su ficha apartada en la barra) */
    int abajo; int32_t yb; struct hz_rect fi = hz_gn_ficha(wid, W, H, &abajo, &yb);
    int32_t ux0, uy0, uw, uh; hz_gn_zona(x0, y0, w, h, fi, abajo, yb, W, H, &ux0, &uy0, &uw, &uh);
    uint32_t *bg = uw > 0 && uh > 0 ? fb_rect_save(ux0, uy0, uw, uh) : 0;
    if (bg) {
        hz_gn_anima(img, x0, y0, w, h, fi, abajo, yb, bg, ux0, uy0, uw, uh, 0);
        fb_blit(ux0, uy0, bg, uw, uh, uw); fb_damage(ux0, uy0, uw, uh);
        mouse_draw_cursor(mouse_x, mouse_y); fb_present();
        kfree(bg);
    }
    kfree(img);
}
/* traer (o poner delante) la ventana wid; si estaba apartada, brota de su ficha */
static void hz_activa_fx(uint32_t wid)
{
    int mi = her_wid_apartada(wid);
    if (mi < 0 || !hz_gn_puede()) { hz_activa(wid); return; }
    uint32_t W = fb_get_width(), H = fb_get_height();
    int abajo; int32_t yb; struct hz_rect fi = hz_gn_ficha(wid, W, H, &abajo, &yb);   /* la ficha, aun apartada */
    hz_activa(wid);
    int vi = her_wid_visible(wid);
    if (vi < 0 || vi != her_num_windows - 1) return;
    hz_sync_top();
    int32_t x0 = (int32_t)her_windows[vi].x, y0 = (int32_t)her_windows[vi].y, w = (int32_t)her_windows[vi].w, h = (int32_t)her_windows[vi].h;
    if (w <= 8 || h <= 8 || x0 < 0 || y0 < 0 || x0 + w > (int32_t)W || y0 + h > (int32_t)H) return;
    int32_t ux0, uy0, uw, uh; hz_gn_zona(x0, y0, w, h, fi, abajo, yb, W, H, &ux0, &uy0, &uw, &uh);
    if (uw <= 0 || uh <= 0) return;
    her_borde_apaga();
    hz_mov_ocultando = 1; her_num_windows--; her_refresh_all(); her_num_windows++; hz_mov_ocultando = 0;   /* lo de debajo, sin ella */
    uint32_t *bg = fb_rect_save(ux0, uy0, uw, uh);
    her_refresh_all();                                        /* el final, de verdad */
    uint32_t *img = fb_rect_save(x0, y0, w, h), *fin = fb_rect_save(ux0, uy0, uw, uh);
    if (bg && img && fin) {
        hz_gn_anima(img, x0, y0, w, h, fi, abajo, yb, bg, ux0, uy0, uw, uh, 1);
        fb_blit(ux0, uy0, fin, uw, uh, uw); fb_damage(ux0, uy0, uw, uh);
        mouse_draw_cursor(mouse_x, mouse_y); fb_present();
    }
    if (bg) kfree(bg);
    if (img) kfree(img);
    if (fin) kfree(fin);
}

static void hz_maximiza(int idx, uint32_t W, uint32_t H)
{
    if (idx < 0 || idx >= her_num_windows) return;
    struct her_win_node *v = &her_windows[idx];
    hz_deshacer_apunta(v->max ? HZD_RESTAURAR : HZD_MAXIMIZAR, v);
    if (!v->max) {
        struct hz_rect a = hz_area_util(W, H);
        if (!v->col) { v->rx = (int32_t)v->x; v->ry = (int32_t)v->y; v->rw = (int32_t)v->w; v->rh = (int32_t)v->h; }   /* SOMA_476_HZ_COLUMNAS */
        v->col = 0;
        v->x = (uint32_t)a.x; v->y = (uint32_t)a.y; v->w = (uint32_t)a.w; v->h = (uint32_t)a.h; v->max = 1;
    } else {
        int32_t x = v->rx, y = v->ry, w = v->rw, h = v->rh;
        hz_encaja(hz_area_util(W, H), (int32_t)her_app_min_w(v->app), HER_MIN_H, &x, &y, &w, &h);
        v->x = (uint32_t)x; v->y = (uint32_t)y; v->w = (uint32_t)w; v->h = (uint32_t)h; v->max = 0;
    }
    uint32_t wid = v->wid;
    hz_activa(wid);
    hz_sync_top();
}

/* SOMA_729_PANTALLA_COMPLETA: maximizar la ventana de Consolas (el jugador: "quiero jugar al Sonic en pantalla completa") */
void gui_maximiza_megadrive(void)
{
    int tok = gui_turn_begin();
    for (int i = 0; i < her_num_windows; i++)
        if (her_windows[i].app == APP_MEGADRIVE) { if (!her_windows[i].max) hz_maximiza(i, fb_get_width(), fb_get_height()); break; }
    gui_turn_end(tok);
}
/* arrastrar el titulo de una maximizada: vuelve a su tamano bajo el raton */
static void hz_desmaximiza_arrastre(struct her_win_node *v, int32_t mx, int32_t my)
{
    if (!v || (!v->max && !v->col)) return;                 /* SOMA_476_HZ_COLUMNAS: tambien una encolumnada */
    int32_t w = v->rw > 0 ? v->rw : (int32_t)v->w * 2 / 3, h = v->rh > 0 ? v->rh : (int32_t)v->h * 2 / 3;
    int32_t ox = (int32_t)v->w > 0 ? (mx - (int32_t)v->x) * w / (int32_t)v->w : w / 2;
    int32_t x = mx - ox, y = (int32_t)v->y;
    (void)my;
    hz_encaja(hz_area_util(fb_get_width(), fb_get_height()), (int32_t)her_app_min_w(v->app), HER_MIN_H, &x, &y, &w, &h);
    v->x = (uint32_t)x; v->y = (uint32_t)y; v->w = (uint32_t)w; v->h = (uint32_t)h; v->max = 0; v->col = 0;
    hz_sync_top();
}

static int hz_doble_clic(uint32_t wid)
{
    static uint64_t t; static uint32_t w;
    uint64_t now = timer_get_uptime_ms();
    if (wid == w && now - t < 400u) { t = 0; return 1; }
    t = now; w = wid;
    return 0;
}

/* cerrar la ventana idx por la ruta de siempre; con cambios sin guardar, primero se avisa (segundo clic en 8 s) */
static void hz_cierra(int idx)
{
    static uint32_t armada; static uint64_t hasta;
    if (idx < 0 || idx >= her_num_windows) return;
    struct her_win_node *v = &her_windows[idx];
    uint64_t now = timer_get_uptime_ms();
    if (her_inst_dirty(v->app, v->term_slot) && !(armada == v->wid && now < hasta)) {
        static char aviso[128]; char nm[64]; her_win_nombre(v, nm, sizeof nm);
        uint32_t p = 0; for (const char *t = nm; *t && p + 1 < sizeof aviso; ++t) aviso[p++] = *t;
        for (const char *t = her_es_maquina(v->app) ? ": est\303\241 encendido. Si has acabado, pulsa \303\227 otra vez y se apaga" : ": cambios sin guardar. Repite (\303\227 o Alt+F4) para cerrar sin guardar"; *t && p + 1 < sizeof aviso; ++t) aviso[p++] = *t;
        aviso[p] = 0;
        armada = v->wid; hasta = now + 8000u;
        clip_toast_ms(aviso, 8000);
        return;
    }
    uint32_t wid = v->wid;
    if (armada == wid) clip_toast_quita();                  /* SOMA_951_USO_DIARIO: el aviso ya no dice nada */
    armada = 0;
    if (v->cajon) { hz_cajon_recoge(); return; }            /* SOMA_507_CAJONES: un cajon se recoge en la barra */
    if (hz_dh.wid == wid) hz_dh.tipo = 0;
    struct hz_gota gota; hz_gota_antes(&gota, idx);          /* SOMA_505_GENIO: se recoge en una gota que cae al estanque */
    her_close_window(idx);
    hz_mru_quita(&her_mru, wid);
    hz_gota_despues(&gota);
}

/* los tres botones del titulo (los dibuja her_draw_one_window_chrome con Horizonte) */
static void hz_botones_titulo(struct her_win_node *win, int activa)
{
    int32_t x = (int32_t)win->x, y = (int32_t)win->y, w = (int32_t)win->w;
    if (w <= 120 || win->cajon) return;                      /* SOMA_568_BARRA_CAJONES: un cajon de la barra no lleva botones, como el de apagar */
    int32_t cy = y + HER_TITLE_H / 2, mx = g_mouse_x_s, my = g_mouse_y_s;
    uint32_t ic = activa ? 0xFFE2E8F0u : 0xFF7C8AA0u;
    static const char *const nombre[3] = { "Apartar", "Maximizar", "Cerrar" };
    int hov = -1;
    for (int b = 0; b < 3; ++b) {
        int32_t bx = x + w - 92 + b * 30, bw = b == 2 ? 28 : 30;
        struct hz_rect r = { bx, y + 3, bw - 2, HER_TITLE_H - 6 };
        int h = hz_dentro(r, mx, my);
        if (h) { hov = b; fb_fill_rrect_aa(r.x, r.y, r.w, r.h, 6, b == 2 ? 0xFFE5484Du : 0xFF2A3A5Cu); }
        int32_t c = bx + (bw - 2) / 2;
        uint32_t col = (h && b == 2) ? 0xFFFFFFFFu : ic;
        if (b == 0) fb_line_aa((c - 5) * 16, cy * 16 + 8, (c + 5) * 16, cy * 16 + 8, 24, col);
        else if (b == 1) {
            if (win->max) { fb_stroke_rrect_aa(c - 3, cy - 6, 9, 9, 1, col); fb_fill_rect((uint32_t)(c - 6), (uint32_t)(cy - 3), 9, 9, activa ? 0x00222E44u : 0x00141B2Au); fb_stroke_rrect_aa(c - 6, cy - 3, 9, 9, 1, col); }
            else fb_stroke_rrect_aa(c - 5, cy - 5, 11, 11, 2, col);
        } else {
            int32_t c16 = c * 16 + 8, cy16 = cy * 16 + 8;
            fb_line_aa(c16 - 72, cy16 - 72, c16 + 72, cy16 + 72, 24, col);
            fb_line_aa(c16 - 72, cy16 + 72, c16 + 72, cy16 - 72, 24, col);
        }
    }
    if (hov >= 0) {                                          /* el nombre del boton, debajo */
        int32_t tw = si_text_w(nombre[hov], 12, 0) + 14;
        int32_t tx = x + w - 92 + hov * 30 + 14 - tw / 2; if (tx + tw > x + w - 4) tx = x + w - 4 - tw;
        fb_fill_rrect_aa(tx, y + HER_TITLE_H + 2, tw, 22, 6, 0xF0101828u);
        si_text_c(tx, y + HER_TITLE_H + 2, tw, 22, nombre[hov], 12, 0x00E8EEF8u, 0);
        fb_damage(tx, y + HER_TITLE_H + 2, tw + 1, 23);
    }
}

/* ---- menu del clic derecho (ficha de la barra) ---- */
enum { HZM_DELANTE = 1, HZM_TRAER, HZM_APARTAR, HZM_MAXIMIZAR, HZM_CERRAR, HZM_IZQ, HZM_DER, HZM_SOLTAR, HZM_PARAR, HZM_CHAT };   /* SOMA_478_HZ_SOMA: PARAR, CHAT */   /* SOMA_476_HZ_COLUMNAS: IZQ, DER, SOLTAR */
struct hz_menu { int n, op[8], elegida; uint32_t wid; int32_t px, py; struct hz_rect r; };
static const char *hz_menu_txt(int op, int max) { return op == HZM_DELANTE ? "Poner delante" : op == HZM_TRAER ? "Traer" : op == HZM_APARTAR ? "Apartar" : op == HZM_MAXIMIZAR ? (max ? "Restaurar" : "Maximizar") :
                                                        op == HZM_IZQ ? "Columna izquierda" : op == HZM_DER ? "Columna derecha" : op == HZM_SOLTAR ? "Sacar de la columna" :
                                                        op == HZM_PARAR ? "Parar a SOMA" : op == HZM_CHAT ? "Ver la conversaci\303\263n" : "Cerrar"; }
static void hz_ico_columnas(int32_t cx, int32_t cy, int cual, uint32_t col);
/* SOMA_480_HZ_PULIDO: el icono de cada opcion del menu: los mismos dibujos que los botones del titulo */
static void hz_menu_icono(int op, int max, int32_t cx, int32_t cy)
{
    uint32_t c = 0x0094C8FFu;
    switch (op) {
    case HZM_DELANTE: case HZM_TRAER: si_icon(SI_GOTO, cx, cy, 14, c); break;
    case HZM_APARTAR: fb_fill_rect((uint32_t)(cx - 6), (uint32_t)(cy + 3), 12, 2, c); break;
    case HZM_MAXIMIZAR:
        if (max) { fb_stroke_rrect_aa(cx - 3, cy - 6, 9, 9, 1, 0xFF000000u | c); fb_stroke_rrect_aa(cx - 6, cy - 3, 9, 9, 1, 0xFF000000u | c); }
        else fb_stroke_rrect_aa(cx - 6, cy - 6, 12, 12, 2, 0xFF000000u | c);
        break;
    case HZM_IZQ: hz_ico_columnas(cx, cy, 0, c); break;
    case HZM_DER: hz_ico_columnas(cx, cy, 1, c); break;
    case HZM_SOLTAR: hz_ico_columnas(cx, cy, 3, c); break;
    case HZM_PARAR: si_icon(SI_STOP, cx, cy, 12, 0x00FB7185u); break;
    case HZM_CHAT: si_icon(SI_COMMENT, cx, cy, 14, c); break;
    default: si_icon(SI_CLOSE, cx, cy, 12, 0x00FB7185u); break;
    }
}
static void hz_menu_geom(struct hz_menu *M, uint32_t W, uint32_t H)
{
    M->r.w = 224; M->r.h = M->n * 36 + 12;                   /* SOMA_480_HZ_PULIDO: 224 (con icono) */
    M->r.x = M->px - 24; if (M->r.x + M->r.w > (int32_t)W - 18) M->r.x = (int32_t)W - 18 - M->r.w;   /* SOMA_503_CAJONES: brota de la barra */
    if (M->r.x < 18) M->r.x = 18;
    M->r.y = hz_junto_barra_y(H, M->r.h, 0);
}
static void hz_menu_dib(void *ctx, uint32_t W, uint32_t H)
{
    struct hz_menu *M = (struct hz_menu *)ctx;
    hz_menu_geom(M, W, H);
    int vi = her_wid_visible(M->wid); int max = vi >= 0 && her_windows[vi].max;
    (void)hz_cajon(M->r, W, H);                              /* SOMA_503_CAJONES */
    for (int i = 0; i < M->n; ++i) {
        struct hz_rect f = { M->r.x + 6, M->r.y + 6 + i * 36, M->r.w - 12, 32 };
        if (hz_dentro(f, mouse_x, mouse_y)) fb_fill_rrect_aa(f.x, f.y, f.w, f.h, 6, M->op[i] == HZM_CERRAR ? 0xFF4A1D2Bu : 0xFF1B2644u);
        hz_menu_icono(M->op[i], max, f.x + 18, f.y + f.h / 2);   /* SOMA_480_HZ_PULIDO: cada opcion con su icono */
        si_text(f.x + 38, f.y, f.h, hz_menu_txt(M->op[i], max), 14, M->op[i] == HZM_CERRAR || M->op[i] == HZM_PARAR ? 0x00FCA5A5u : 0x00E8EEF8u, 0);
    }
    fb_reset_clip();
}
static int hz_menu_cli(void *ctx, int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    struct hz_menu *M = (struct hz_menu *)ctx;
    hz_menu_geom(M, W, H);
    if (!hz_dentro(M->r, mx, my)) return 1;
    int i = (my - M->r.y - 6) / 36;
    if (i >= 0 && i < M->n) { M->elegida = M->op[i]; return 1; }
    return 0;
}
static int hz_menu_tec(void *ctx, char c) { (void)ctx; return c == 27; }

static void hz_soma_menu(int32_t mx, int32_t my);       /* SOMA_478_HZ_SOMA, al final */
static int hz_clic_derecho(int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    if (gui_bloqueo_activo || gui_pp_activo) return 0;
    if (dock_clic_derecho(mx, my, W, H)) return 1;           /* SOMA_772_DOCK: su menu */
    uint32_t wid = 0;
    struct hz_barra_g g; hz_geom_actual(W, H, &g);
    if (hz_en_barra(&g, mx, my)) {                           /* SOMA_938_BARRA_ESCONDIDA */
        struct hz_ficha f[HZ_FICHAS_MAX]; struct hz_rect r[HZ_FICHAS_MAX], mas; int vis;
        hz_fichas_geom(&g, f, r, &mas, &vis);
        for (int i = 0; i < vis; ++i) if (hz_dentro(r[i], mx, my)) wid = f[i].wid;
        if (!wid && hz_dentro(g.soma, mx, my)) { hz_soma_menu(mx, my); return 1; }   /* SOMA_478_HZ_SOMA: clic derecho en SOMA */
        if (!wid) { hz_todo_abierto(); return 1; }            /* SOMA_474_HZ_ABIERTO: en la barra, fuera de una ficha: todo lo abierto */
    } else {                                                 /* SOMA_491_LIMPIEZA: fuera de la barra no hay nada (antes, los iconos en orbita, ya invisibles) */
        for (int i = 0; i < her_num_windows; ++i) {          /* SOMA_501_FONDO: en el escritorio vacio, el fondo de pantalla */
            const struct her_win_node *v = &her_windows[i];
            if (mx >= (int32_t)v->x && mx < (int32_t)(v->x + v->w) && my >= (int32_t)v->y && my < (int32_t)(v->y + v->h)) return 0;
        }
        esc_menu(mx, my, W, H);                              /* SOMA_771_ESCRITORIO: abrir, ordenar... y el fondo de pantalla */
        return 1;
    }
    static struct hz_menu M;
    M.n = 0; M.elegida = 0; M.wid = wid; M.px = mx; M.py = my;
    int vi = her_wid_visible(wid);
    if (vi >= 0) {
        if (vi != her_num_windows - 1) M.op[M.n++] = HZM_DELANTE;
        M.op[M.n++] = HZM_APARTAR; M.op[M.n++] = HZM_MAXIMIZAR;
        if (her_windows[vi].col) M.op[M.n++] = HZM_SOLTAR;     /* SOMA_476_HZ_COLUMNAS */
        else { M.op[M.n++] = HZM_IZQ; M.op[M.n++] = HZM_DER; }
    } else M.op[M.n++] = HZM_TRAER;
    M.op[M.n++] = HZM_CERRAR;
    hz_cj_anima = 1;                                         /* SOMA_503_CAJONES */
    hz_modal(&M, 0, hz_menu_dib, hz_menu_cli, hz_menu_tec);
    if (!M.elegida || !her_wid_viva(wid)) return 1;
    vi = her_wid_visible(wid);
    switch (M.elegida) {
    case HZM_DELANTE: case HZM_TRAER: hz_activa_fx(wid); break;   /* SOMA_505_GENIO */
    case HZM_APARTAR: if (vi >= 0) { hz_deshacer_apunta(HZD_APARTAR, &her_windows[vi]); her_minimize_window_fx(vi); } break;
    case HZM_MAXIMIZAR: if (vi >= 0) { struct hz_mov mv; hz_mov_antes(&mv, vi); hz_maximiza(vi, W, H); hz_mov_despues(&mv); } break;   /* SOMA_498_MOVIMIENTO */
    case HZM_IZQ: case HZM_DER: if (vi >= 0) { struct hz_mov mv; hz_mov_antes(&mv, vi); hz_activa(wid); vi = her_wid_visible(wid); hz_columna_pon(vi, M.elegida == HZM_IZQ ? 1 : 3, W, H); hz_mov_despues(&mv); } break;   /* SOMA_476_HZ_COLUMNAS */
    case HZM_SOLTAR: if (vi >= 0) { struct hz_mov mv; hz_mov_antes(&mv, vi); hz_columna_suelta(vi, W, H); hz_mov_despues(&mv); } break;
    case HZM_CERRAR:
        if (vi >= 0) hz_cierra(vi);
        else { int mi = her_wid_apartada(wid); if (mi >= 0) { her_close_minimized(mi); } }
        break;
    default: break;
    }
    hz_sync_top();
    return 1;
}

/* 'escritorio ventanas N apartar|traer|maximizar|cerrar' y 'escritorio ventanas deshacer': lo mismo que los botones, desde la consola */
static void hz_accion_ventana(uint32_t cw, uint32_t ch)
{
    uint32_t p = 0; const char *a = hz_pet_arg; uint32_t wid = 0;
    while (*a == ' ') ++a;
    if (a[0] == 'd') {
        if (hz_dh_vivo()) { hz_put(&p, "Deshecho: "); hz_put(&p, hz_dh.txt); hz_put(&p, "\n"); hz_deshacer_hace(); }
        else hz_put(&p, "No hay nada que deshacer\n");
        return;
    }
    while (*a >= '0' && *a <= '9') wid = wid * 10 + (uint32_t)(*a++ - '0');
    while (*a == ' ') ++a;
    int vi = her_wid_visible(wid), mi = her_wid_apartada(wid);
    if (vi < 0 && mi < 0) { hz_put(&p, "No hay ninguna ventana con ese numero (mira 'escritorio ventanas')\n"); return; }
    if (a[0] == 'a') {
        if (vi < 0) { hz_put(&p, "Ya estaba apartada\n"); return; }
        hz_deshacer_apunta(HZD_APARTAR, &her_windows[vi]);
        her_minimize_window(vi); hz_put(&p, her_wid_apartada(wid) >= 0 ? "Apartada\n" : "No se pudo apartar (hay demasiadas ventanas apartadas)\n");
    } else if (a[0] == 't') { hz_activa(wid); hz_sync_top(); hz_put(&p, "Delante\n"); }
    else if (a[0] == 'm') {
        if (vi < 0) { hz_activa(wid); vi = her_wid_visible(wid); }
        if (vi >= 0) { hz_maximiza(vi, cw, ch); hz_put(&p, her_windows[her_num_windows - 1].max ? "Maximizada\n" : "Restaurada\n"); }
    } else if (a[0] == 'c') {
        if (vi >= 0) hz_cierra(vi);
        else her_close_minimized(mi);   /* SOMA_474_HZ_ABIERTO: con la confirmacion de siempre */
        hz_put(&p, her_wid_viva(wid) ? "Tiene cambios sin guardar: repite la orden en 8 s para cerrar sin guardar\n" : "Cerrada\n");
    } else hz_put(&p, "uso: escritorio ventanas N apartar|traer|maximizar|cerrar | escritorio ventanas deshacer\n");
}

/* ===================================================================================================================
 * SOMA_474_HZ_ABIERTO
 * =================================================================================================================== */
/* ---- «Todo lo abierto» ---- */
/* SOMA_474_HZ_ABIERTO: lista completa de lo abierto (no solo lo que no cabe): escribir filtra, cada fila dice en que estado esta
 * (delante, a la vista, apartada, maximizada, sin guardar, trabajando, video en pausa) y tiene su × para cerrarla (con la misma
 * confirmacion si hay cambios sin guardar). Si SOMA trabaja o lee en voz alta, la primera fila es SOMA con «Parar».
 * Se abre con «+N», con el clic derecho en la barra (fuera de las fichas) y desde Inicio. */
static int hz_soma_estado(void)                          /* 0 libre, 1 trabajando en una mision, 2 leyendo en voz alta */
{
#if defined(__x86_64__)
    if (voz_speaking()) return 2;
#endif
    if (g_agent_thr_on && !g_agent_thr_done) return 1;
    return 0;
}
static const struct her_win_node *hz_nodo(uint32_t wid)
{
    int vi = her_wid_visible(wid); if (vi >= 0) return &her_windows[vi];
    int mi = her_wid_apartada(wid); if (mi >= 0) return &her_minimized[mi];
    return 0;
}
/* el estado de una ventana en palabras corrientes */
static void hz_estado(uint32_t wid, char *out, uint32_t max)
{
    uint32_t p = 0;
#define HZE(t) do { const char *_t = (t); while (*_t && p + 1 < max) out[p++] = *_t++; } while (0)
    int vi = her_wid_visible(wid);
    const struct her_win_node *v = hz_nodo(wid);
    if (!v) { out[0] = 0; return; }
    if (vi < 0) HZE(v->app == APP_YOUTUBE ? "apartada \302\267 v\303\255deo en pausa" : "apartada");
    else HZE(vi == her_num_windows - 1 ? "delante" : "a la vista");
    if (vi >= 0 && v->max) HZE(" \302\267 maximizada");
    if (vi >= 0 && her_borde_ocupada(v)) HZE(" \302\267 trabajando");
    if (her_inst_dirty(v->app, v->term_slot)) HZE(her_es_maquina(v->app) ? " \302\267 encendido" : " \302\267 sin guardar");
#undef HZE
    out[p] = 0;
}
/* cerrar una ventana ya confirmada (visible o apartada) */
static void hz_cierra_confirmada(uint32_t wid)
{
    int vi = her_wid_visible(wid);
    if (vi >= 0) { if (hz_dh.wid == wid) hz_dh.tipo = 0; her_close_window(vi); hz_mru_quita(&her_mru, wid); return; }
    int mi = her_wid_apartada(wid);
    if (mi < 0) return;
    her_kill_armed_app = (int)her_minimized[mi].app; her_kill_armed_slot = her_minimized[mi].term_slot;   /* ya confirmado aqui */
    her_kill_armed_until = timer_get_uptime_ms() + 1000u;
    her_close_minimized(mi);
    her_kill_armed_app = -1;
    hz_mru_quita(&her_mru, wid);
}

/* filas: >= 0 una ventana (indice en f), HZL_SOMA la fila de SOMA, HZL_INICIO «Abrir Inicio», HZL_CAB_* cabeceras de grupo */
enum { HZL_SOMA = -1, HZL_INICIO = -2, HZL_CAB_VISTA = -3, HZL_CAB_APARTADAS = -4, HZL_CAB_SOMA = -5 };
#define HZ_LISTA_FILAS (HZ_FICHAS_MAX + 8)
static void hz_flecha(int32_t cx, int32_t cy, int arriba, uint32_t col)   /* triangulo de 9x5 px */
{
    for (int k = 0; k < 5; ++k) { int32_t w = arriba ? 1 + 2 * k : 9 - 2 * k; fb_fill_rect((uint32_t)(cx - w / 2), (uint32_t)(cy + k), (uint32_t)w, 1, col); }
}
struct hz_lista {
    uint32_t orden[HZ_FICHAS_MAX]; int norden;               /* el orden se fija al abrir: la lista no se reordena mientras esta abierta */
    struct hz_ficha f[HZ_FICHAS_MAX]; int n;
    int fila[HZ_LISTA_FILAS], nfilas, sel, prim;
    char q[32]; uint32_t qn;
    uint32_t elegido, cerrar, armada, sel_wid; uint64_t armada_hasta; int parar, inicio;
    struct hz_rect panel, filtro; int32_t fila_y0, fila_h;
};
static int hz_lista_seleccionable(int c) { return c >= 0 || c == HZL_SOMA || c == HZL_INICIO; }
/* orden al abrir: a la vista por uso reciente, despues las apartadas */
static void hz_lista_orden(struct hz_lista *L)
{
    L->norden = 0;
    for (int i = 0; i < her_mru.n && L->norden < HZ_FICHAS_MAX; ++i) if (her_wid_visible(her_mru.id[i]) >= 0) L->orden[L->norden++] = her_mru.id[i];
    for (int i = her_num_windows - 1; i >= 0 && L->norden < HZ_FICHAS_MAX; --i) {   /* las que aun no esten en el registro de uso */
        uint32_t w = her_windows[i].wid; int ya = 0; for (int k = 0; k < L->norden; ++k) if (L->orden[k] == w) ya = 1;
        if (!ya) L->orden[L->norden++] = w;
    }
    for (int i = 0; i < her_min_count && L->norden < HZ_FICHAS_MAX; ++i) L->orden[L->norden++] = her_minimized[i].wid;
}
static void hz_lista_filtra(struct hz_lista *L)
{
    struct hz_ficha t[HZ_FICHAS_MAX]; int nt = hz_fichas(t, HZ_FICHAS_MAX);
    L->n = 0;
    for (int k = 0; k < L->norden; ++k) for (int j = 0; j < nt; ++j) if (t[j].wid == L->orden[k]) { L->f[L->n++] = t[j]; break; }
    for (int j = 0; j < nt && L->n < HZ_FICHAS_MAX; ++j) {   /* lo que se ha abierto con la lista abierta, al final */
        int ya = 0; for (int k = 0; k < L->norden; ++k) if (L->orden[k] == t[j].wid) ya = 1;
        if (!ya) L->f[L->n++] = t[j];
    }
    char nq[64], nn[160]; hz_norm(L->q, nq, sizeof nq);
    L->nfilas = 0;
    for (int grupo = 0; grupo < 2; ++grupo) {
        int cab = 0;
        for (int i = 0; i < L->n && L->nfilas < HZ_LISTA_FILAS - 4; ++i) {
            if (L->f[i].apartada != grupo) continue;
            if (L->qn) {
                hz_norm(L->f[i].nombre, nn, sizeof nn);
                int ok = 0;
                for (uint32_t a = 0; nn[a] && !ok; ++a) { uint32_t b = 0; while (nq[b] && nn[a + b] == nq[b]) ++b; if (!nq[b]) ok = 1; }
                if (!ok) continue;
            }
            if (!cab) { L->fila[L->nfilas++] = grupo ? HZL_CAB_APARTADAS : HZL_CAB_VISTA; cab = 1; }
            L->fila[L->nfilas++] = i;
        }
    }
    if (hz_soma_estado() && !L->qn) { L->fila[L->nfilas++] = HZL_CAB_SOMA; L->fila[L->nfilas++] = HZL_SOMA; }
    if (!L->n && !L->qn) L->fila[L->nfilas++] = HZL_INICIO;
    /* la seleccion sigue a su ventana; si ha desaparecido, pasa a la siguiente */
    int s = -1;
    if (L->sel_wid) for (int i = 0; i < L->nfilas; ++i) if (L->fila[i] >= 0 && L->f[L->fila[i]].wid == L->sel_wid) s = i;
    if (s < 0) { s = L->sel; if (s >= L->nfilas) s = L->nfilas - 1; if (s < 0) s = 0; }
    while (s < L->nfilas && !hz_lista_seleccionable(L->fila[s])) ++s;
    if (s >= L->nfilas) { s = L->nfilas - 1; while (s > 0 && !hz_lista_seleccionable(L->fila[s])) --s; }
    L->sel = s < 0 ? 0 : s;
    L->sel_wid = (L->nfilas && L->fila[L->sel] >= 0) ? L->f[L->fila[L->sel]].wid : 0;
}
static void hz_lista_mueve(struct hz_lista *L, int d)
{
    int s = L->sel;
    for (;;) { s += d; if (s < 0 || s >= L->nfilas) return; if (hz_lista_seleccionable(L->fila[s])) break; }
    L->sel = s; L->sel_wid = L->fila[s] >= 0 ? L->f[L->fila[s]].wid : 0;
}
static void hz_lista_geom(struct hz_lista *L, uint32_t W, uint32_t H)
{
    int32_t pw = (int32_t)W - 80; if (pw > 680) pw = 680;
    L->fila_h = 40;
    int nf = L->nfilas ? L->nfilas : 1;
    int32_t ph = 104 + nf * L->fila_h + 38;
    struct hz_rect la = hz_area_util(W, H);
    int32_t maxh = la.h - 40; if (ph > maxh) ph = maxh;
    L->panel.w = pw; L->panel.h = ph; L->panel.x = ((int32_t)W - pw) / 2; L->panel.y = hz_junto_barra_y(H, ph, 0);   /* SOMA_503_CAJONES: brota de la barra */
    L->filtro.x = L->panel.x + 16; L->filtro.y = L->panel.y + 50; L->filtro.w = pw - 32; L->filtro.h = 38;
    L->fila_y0 = L->panel.y + 100;
}
static int hz_lista_visibles(const struct hz_lista *L) { int f = (L->panel.h - 104 - 38) / L->fila_h; return f < 1 ? 1 : f; }
static void hz_lista_desplaza(struct hz_lista *L)          /* la primera fila a la vista sigue a la seleccion */
{
    int v = hz_lista_visibles(L);
    if (L->sel < L->prim) L->prim = L->sel;
    if (L->sel >= L->prim + v) L->prim = L->sel - v + 1;
    if (L->sel > 0 && L->prim == L->sel && L->fila[L->sel - 1] <= HZL_CAB_VISTA) L->prim = L->sel - 1;   /* con su cabecera */
    if (L->prim > L->nfilas - v) L->prim = L->nfilas - v;
    if (L->prim < 0) L->prim = 0;
}
static struct hz_rect hz_lista_fila_r(const struct hz_lista *L, int k) { struct hz_rect r = { L->panel.x + 10, L->fila_y0 + k * L->fila_h, L->panel.w - 20, L->fila_h - 4 }; return r; }
static struct hz_rect hz_lista_x_r(struct hz_rect fr) { struct hz_rect r = { fr.x + fr.w - 36, fr.y + (fr.h - 28) / 2, 28, 28 }; return r; }
static struct hz_rect hz_lista_parar_r(struct hz_rect fr) { struct hz_rect r = { fr.x + fr.w - 104, fr.y + (fr.h - 28) / 2, 96, 28 }; return r; }
static void hz_lista_dib(void *ctx, uint32_t W, uint32_t H)
{
    struct hz_lista *L = (struct hz_lista *)ctx;
    hz_lista_filtra(L);                                      /* en cada pintado: lo que cambia por detras se ve */
    hz_lista_geom(L, W, H); hz_lista_desplaza(L);
    if (L->armada && timer_get_uptime_ms() > L->armada_hasta) L->armada = 0;
    struct hz_rect p = L->panel;
    (void)hz_cajon(p, W, H);                                 /* SOMA_503_CAJONES */
    si_icon(SI_GRID, p.x + 30, p.y + 26, 16, 0x0094C8FFu);
    si_text(p.x + 48, p.y + 12, 30, "Todo lo abierto", 17, 0x00FFFFFFu, 1);
    {   char cnt[32]; uint32_t q = 0; uint32_t n = (uint32_t)L->n; char d[12]; int k = 0;
        do { d[k++] = (char)('0' + n % 10u); n /= 10u; } while (n && k < 11);
        while (k) cnt[q++] = d[--k];
        const char *t = L->n == 1 ? " ventana" : " ventanas"; while (*t) cnt[q++] = *t++; cnt[q] = 0;
        si_text_r(p.x + p.w - 20, p.y + 12, 30, cnt, 13, 0x008FA3C6u, 0); }
    {   struct hz_rect c = L->filtro;
        fb_fill_rrect_aa(c.x, c.y, c.w, c.h, 9, 0xFF0A101Eu);
        fb_stroke_rrect_aa(c.x, c.y, c.w, c.h, 9, L->qn ? 0xFF6B93D6u : 0xFF2E4673u);
        si_icon(SI_SEARCH, c.x + 20, c.y + c.h / 2, 15, 0x009FB3D9u);
        if (L->qn) si_text_fit(c.x + 40, c.y, c.h, L->q, c.w - 56, 15, 0x00FFFFFFu, 0);
        else si_text_fit(c.x + 40, c.y, c.h, "Escribe para filtrar", c.w - 56, 14, 0x006F7F9Fu, 0); }
    int vis = hz_lista_visibles(L);
    if (!L->nfilas) si_text_c(p.x, L->fila_y0, p.w, L->fila_h, "Nada coincide con lo escrito", 14, 0x008FA3C6u, 0);
    char est[96];
    for (int k = 0; k < vis && L->prim + k < L->nfilas; ++k) {
        int i = L->prim + k, fi = L->fila[i];
        struct hz_rect fr = hz_lista_fila_r(L, k);
        if (fi <= HZL_CAB_VISTA) {                           /* cabecera de grupo */
            si_text(fr.x + 12, fr.y + 8, fr.h - 8, fi == HZL_CAB_VISTA ? "A LA VISTA" : fi == HZL_CAB_APARTADAS ? "APARTADAS" : "SOMA", 11, 0x006F7F9Fu, 1);
            continue;
        }
        int hov = hz_dentro(fr, mouse_x, mouse_y);
        if (i == L->sel || hov) fb_fill_rrect_aa(fr.x, fr.y, fr.w, fr.h, 8, i == L->sel ? 0xFF1F2C4Du : 0xFF18213Au);
        if (fi == HZL_INICIO) {
            si_icon(SI_SEARCH, fr.x + 20, fr.y + fr.h / 2, 15, 0x0094C8FFu);
            si_text(fr.x + 42, fr.y, fr.h, "No hay nada abierto. Abrir Inicio", 15, 0x00E8EEF8u, i == L->sel);
            continue;
        }
        if (fi == HZL_SOMA) {
            int se = hz_soma_estado();
            hzo_mini(fr.x + 20, fr.y + fr.h / 2, 8);
            si_text(fr.x + 42, fr.y, fr.h, se == 2 ? "SOMA est\303\241 leyendo en voz alta" : se == 1 ? "SOMA est\303\241 trabajando" : "SOMA ha terminado", 15, 0x00D8CCFFu, i == L->sel);
            if (se) {
                struct hz_rect b = hz_lista_parar_r(fr); int hb = hz_dentro(b, mouse_x, mouse_y);
                fb_fill_rrect_aa(b.x, b.y, b.w, b.h, 7, hb ? 0xFF5B2333u : 0xFF3A1A26u);
                si_icon(SI_STOP, b.x + 18, b.y + b.h / 2, 12, 0x00FB7185u);
                si_text(b.x + 32, b.y, b.h, "Parar", 13, 0x00FFD5DCu, 1);
            }
            continue;
        }
        const struct hz_ficha *f = &L->f[fi];
        uint32_t ic = f->apartada ? 0x005A6F96u : 0x0038BDF8u;
        if (!hz_icono_app(f->app, fr.x + 20, fr.y + fr.h / 2, 20, f->apartada ? 140u : 256u)) si_icon(SI_GRID, fr.x + 20, fr.y + fr.h / 2, 16, ic);   /* SOMA_480_HZ_PULIDO */
        int armada = L->armada == f->wid;
        hz_estado(f->wid, est, sizeof est);
        int32_t xe = fr.x + fr.w - 48;
        const char *der = armada ? her_es_maquina(f->app) ? "encendido: pulsa \303\227 otra vez" : "sin guardar: pulsa \303\227 otra vez" : est;
        int32_t dw = si_text_w(der, 12, armada); if (dw > fr.w / 2) dw = fr.w / 2;
        si_text_fit(fr.x + 42, fr.y, fr.h, f->nombre, xe - dw - 16 - (fr.x + 42), 15, f->apartada ? 0x009AA8C2u : 0x00E8EEF8u, i == L->sel);
        si_text_r(xe, fr.y, fr.h, der, 12, armada ? 0x00FB7185u : 0x007F8DAAu, armada);
        struct hz_rect x = hz_lista_x_r(fr); int hx = hz_dentro(x, mouse_x, mouse_y);
        if (hx || armada) fb_fill_rrect_aa(x.x, x.y, x.w, x.h, 6, armada ? 0xFF5B2333u : 0xFF3A1A26u);
        si_icon(SI_CLOSE, x.x + x.w / 2, x.y + x.h / 2, 12, hx || armada ? 0x00FB7185u : 0x008FA3C6u);
    }
    if (L->prim > 0) hz_flecha(p.x + p.w - 22, L->fila_y0 - 8, 1, 0x008FA3C6u);                       /* hay mas arriba */
    if (L->prim + vis < L->nfilas) hz_flecha(p.x + p.w - 22, L->fila_y0 + vis * L->fila_h - 2, 0, 0x008FA3C6u);   /* hay mas abajo */
    {   static const struct hz_pie_it pie[] = { { "Intro", "ir" }, { "Supr", "cerrar" }, { "^v", "elegir" }, { "Esc", "volver" } };   /* SOMA_480_HZ_PULIDO */
        hz_pie(p.x + p.w / 2, p.y + p.h - 19, pie, 4); }
    fb_reset_clip();
}
static int hz_lista_cerrar(struct hz_lista *L, uint32_t wid)   /* 1 = salir para cerrar */
{
    const struct her_win_node *v = hz_nodo(wid);
    if (!v) return 0;
    uint64_t now = timer_get_uptime_ms();
    if (her_inst_dirty(v->app, v->term_slot) && !(L->armada == wid && now <= L->armada_hasta)) { L->armada = wid; L->armada_hasta = now + 8000u; return 0; }
    L->cerrar = wid; return 1;
}
static int hz_lista_elige(struct hz_lista *L, int i)
{
    if (i < 0 || i >= L->nfilas) return 0;
    int fi = L->fila[i];
    if (fi == HZL_SOMA) { if (!hz_soma_estado()) return 0; L->parar = 1; return 1; }
    if (fi == HZL_INICIO) { L->inicio = 1; return 1; }
    if (fi < 0) return 0;
    L->elegido = L->f[fi].wid; return 1;
}
static int hz_lista_cli(void *ctx, int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    struct hz_lista *L = (struct hz_lista *)ctx;
    hz_lista_filtra(L); hz_lista_geom(L, W, H); hz_lista_desplaza(L);
    if (!hz_dentro(L->panel, mx, my)) return 1;               /* clic fuera: volver */
    int vis = hz_lista_visibles(L);
    for (int k = 0; k < vis && L->prim + k < L->nfilas; ++k) {
        struct hz_rect fr = hz_lista_fila_r(L, k);
        if (!hz_dentro(fr, mx, my)) continue;
        int i = L->prim + k, fi = L->fila[i];
        if (fi == HZL_SOMA) { if (hz_dentro(hz_lista_parar_r(fr), mx, my)) return hz_lista_elige(L, i); return 0; }
        if (fi >= 0 && hz_dentro(hz_lista_x_r(fr), mx, my)) return hz_lista_cerrar(L, L->f[fi].wid);
        return hz_lista_elige(L, i);
    }
    return 0;
}
static int hz_lista_tec(void *ctx, char c)
{
    struct hz_lista *L = (struct hz_lista *)ctx;
    hz_lista_filtra(L);
    if (c == 27) { if (L->qn) { L->qn = 0; L->q[0] = 0; return 0; } return 1; }
    if (c == 16) { hz_lista_mueve(L, -1); return 0; }
    if (c == 14 || c == '\t') { hz_lista_mueve(L, 1); return 0; }
    if (c == 28) { for (int k = 0; k < 8; ++k) hz_lista_mueve(L, -1); return 0; }   /* RePag */
    if (c == 29) { for (int k = 0; k < 8; ++k) hz_lista_mueve(L, 1); return 0; }    /* AvPag */
    if (c == '\r' || c == '\n') return hz_lista_elige(L, L->sel);
    if (c == 4) {                                            /* Supr: cerrar la seleccionada */
        if (L->nfilas && L->fila[L->sel] >= 0) return hz_lista_cerrar(L, L->f[L->fila[L->sel]].wid);
        return 0;
    }
    if (c == '\b' || c == 127) { if (L->qn) { L->qn--; while (L->qn > 0 && ((uint8_t)L->q[L->qn] & 0xC0) == 0x80) L->qn--; L->q[L->qn] = 0; } return 0; }
    if ((uint8_t)c >= 32 && L->qn + 1 < sizeof L->q) { L->q[L->qn++] = c; L->q[L->qn] = 0; L->sel = 0; L->sel_wid = 0; }
    return 0;
}
static void hz_todo_abierto(void)
{
    static struct hz_lista L;
    if (gui_bloqueo_activo || gui_pp_activo) return;
    L.qn = 0; L.q[0] = 0; L.armada = 0; L.prim = 0; L.sel = 0;
    hz_lista_orden(&L);
    L.sel_wid = her_num_windows > 0 ? her_windows[her_num_windows - 1].wid : 0;   /* empieza en la de delante */
    for (int vueltas = 0; vueltas < 64; ++vueltas) {          /* tras cerrar una, la lista vuelve (con lo que queda) */
        L.elegido = 0; L.cerrar = 0; L.parar = 0; L.inicio = 0;
        hz_cj_anima = vueltas == 0;                          /* SOMA_503_CAJONES: brota de la barra la primera vez */
        hz_modal(&L, 1, hz_lista_dib, hz_lista_cli, hz_lista_tec);
        if (L.parar) { if (hz_soma_estado()) { hz_soma_parando = 1; (void)her_stop_escape(1); } return; }   /* SOMA_478_HZ_SOMA: parando */   /* si ya habia terminado, no hay nada que parar */
        if (L.inicio) { hz_super_pedido = 1; return; }
        if (L.cerrar && her_wid_viva(L.cerrar)) {
            hz_cierra_confirmada(L.cerrar); L.armada = 0;
            if (her_num_windows + her_min_count == 0 && !hz_soma_estado()) return;   /* era la ultima: la lista se va */
            her_refresh_all(); continue;
        }
        if (L.elegido && her_wid_viva(L.elegido)) { hz_activa_fx(L.elegido); hz_sync_top(); }   /* SOMA_505_GENIO */
        return;
    }
}

/* ===================================================================================================================
 * SOMA_475_HZ_TECLAS: la tecla SOMA con una aplicacion que se queda el teclado (tarjeta de rescate), Alt+Tab y la ayuda de
 * Horizonte (F1 y la «?» de la barra). Sin tocar console.c: Alt+Tab usa console_ptt_state (Alt abajo) y el '\t' de siempre.
 * =================================================================================================================== */
static int hz_alt_abajo(void) { int d = 0, o = 0; uint32_t q = 0; console_ptt_state(&d, &o, &q); return d; }

/* teclas de dibujo: una tecla del teclado como una tecla (vectorial, sin imagenes) */
static int32_t hz_tecla(int32_t x, int32_t cy, const char *t, int activa)
{
    int32_t w = si_text_w(t, 12, 1) + 16; if (w < 28) w = 28;
    fb_fill_rrect_aa(x, cy - 12, w, 24, 5, activa ? 0xFF2B3E66u : 0xFF1A2440u);
    fb_stroke_rrect_aa(x, cy - 12, w, 24, 5, 0xFF52699Au);
    fb_fill_rect((uint32_t)(x + 3), (uint32_t)(cy + 10), (uint32_t)(w - 6), 1, 0x0052699Au);   /* el canto de la tecla */
    si_text_c(x, cy - 12, w, 22, t, 12, 0x00E8EEF8u, 1);
    return w;
}

/* ---- Alt+Tab: recorre las ventanas a la vista por uso reciente; al soltar Alt, delante la elegida ---- */
struct hz_at { uint32_t wid[HER_MAX_WINDOWS]; char nom[HER_MAX_WINDOWS][48]; enum app_mode app[HER_MAX_WINDOWS]; int n, sel; };
static void hz_at_lista(struct hz_at *A)
{
    A->n = 0;
    for (int i = 0; i < her_mru.n && A->n < HER_MAX_WINDOWS; ++i) { int vi = her_wid_visible(her_mru.id[i]); if (vi >= 0) { A->wid[A->n] = her_mru.id[i]; A->app[A->n] = her_windows[vi].app; her_win_nombre(&her_windows[vi], A->nom[A->n], sizeof A->nom[0]); A->n++; } }
    for (int i = her_num_windows - 1; i >= 0 && A->n < HER_MAX_WINDOWS; --i) {
        int ya = 0; for (int k = 0; k < A->n; ++k) if (A->wid[k] == her_windows[i].wid) ya = 1;
        if (!ya) { A->wid[A->n] = her_windows[i].wid; A->app[A->n] = her_windows[i].app; her_win_nombre(&her_windows[i], A->nom[A->n], sizeof A->nom[0]); A->n++; }
    }
}
static void hz_at_dib(const struct hz_at *A, uint32_t W, uint32_t H)
{
    int32_t cw = 168, ch = 92, gap = 10;
    int32_t por_fila = ((int32_t)W - 80 + gap) / (cw + gap); if (por_fila < 1) por_fila = 1; if (por_fila > A->n) por_fila = A->n;
    int filas = (A->n + por_fila - 1) / por_fila;
    int32_t pw = por_fila * (cw + gap) - gap + 32, ph = filas * (ch + gap) - gap + 64;
    int32_t px = ((int32_t)W - pw) / 2, py = hz_area_util(W, H).y + (hz_area_util(W, H).h - ph) / 2;
    fb_fill_rrect_aa(px, py, pw, ph, 14, 0xF00E1526u);
    fb_stroke_rrect_aa(px, py, pw, ph, 14, 0xFF2E4673u);
    for (int i = 0; i < A->n; ++i) {
        int32_t x = px + 16 + (i % por_fila) * (cw + gap), y = py + 16 + (i / por_fila) * (ch + gap);
        int s = i == A->sel;
        fb_fill_rrect_aa(x, y, cw, ch, 10, s ? 0xFF1F2C4Du : 0xFF131C30u);
        fb_stroke_rrect_aa(x, y, cw, ch, 10, s ? 0xFF7FB2FFu : 0xFF2E4673u);
        if (!hz_icono_app(A->app[i], x + cw / 2, y + 30, 28, s ? 256u : 190u)) si_icon(SI_GRID, x + cw / 2, y + 28, 22, s ? 0x0067E8F9u : 0x0038BDF8u);   /* SOMA_480_HZ_PULIDO */
        si_text_fit(x + 8, y + 52, 28, A->nom[i], cw - 16, 13, s ? 0x00FFFFFFu : 0x00B8C4DAu, s);
    }
    int32_t ty = py + ph - 32; int32_t tx = px + pw / 2 - 130;
    tx += hz_tecla(tx, ty + 12, "Tab", 0) + 6; si_text(tx, ty, 24, "siguiente", 12, 0x007F8DAAu, 0); tx += 70;
    tx += hz_tecla(tx, ty + 12, "Alt", 0) + 6; si_text(tx, ty, 24, "suelta: ir", 12, 0x007F8DAAu, 0); tx += 76;
    tx += hz_tecla(tx, ty + 12, "Esc", 0) + 6; si_text(tx, ty, 24, "volver", 12, 0x007F8DAAu, 0);
}
static void hz_alttab(uint32_t W, uint32_t H)
{
    static struct hz_at A;
    hz_at_lista(&A);
    if (A.n < 2) return;
    A.sel = 1;
    uint64_t t0 = timer_get_uptime_ms();
    uint32_t *snap = 0; int sucio = 1, cancela = 0;
    hz_modal_abierta = 1;
    for (;;) {
        uint64_t now = timer_get_uptime_ms();
        while (kgetc_ready()) {
            char c = kgetc();
            if (c == '\t') { A.sel = (A.sel + 1) % A.n; sucio = 1; }
            else if (c == 27) { cancela = 1; break; }
        }
        if (cancela || !hz_alt_abajo()) break;
        if (console_take_super() || gui_bloqueo_req || fb_user_exclusive() || g_gui_req || now - t0 > 20000u) { cancela = 1; break; }
        (void)mouse_right_take_click();
        if (now - t0 > 120u && sucio) {                      /* un Alt+Tab rapido no dibuja nada: cambia y ya */
            if (!snap) { her_refresh_all(); fb_tr_off(); fb_cguard_keep(0); snap = fb_rect_save(0, 0, (int32_t)W, (int32_t)H); }
            if (snap) fb_blit(0, 0, snap, (int32_t)W, (int32_t)H, (int32_t)W);
            hz_at_dib(&A, W, H);
            fb_damage(0, 0, (int32_t)W, (int32_t)H);
            fb_present(); sucio = 0;
        }
        thread_sleep(6);
    }
    if (snap) kfree(snap);
    hz_modal_abierta = 0;
    hz_cierre_ms = timer_get_uptime_ms();
    if (!cancela && her_wid_viva(A.wid[A.sel])) { hz_activa_fx(A.wid[A.sel]); hz_sync_top(); }   /* SOMA_505_GENIO */
}

/* ---- la tecla SOMA con una aplicacion que se queda el teclado: «Estas en X» ---- */
static int hz_captura_teclado(void)
{
    if (her_num_windows <= 0 || agent_global_focus) return 0;
    enum app_mode a = her_windows[her_num_windows - 1].app;
    /* SOMA_951_USO_DIARIO: solo si de verdad se lo queda: jugando o con una sesion abierta (en la lista de equipos o en la biblioteca
     * de juegos, la tecla Windows abre el panel como en cualquier otra) */
    return (a == APP_MEGADRIVE && md_app_en_juego()) || (a == APP_SSH && ssh_app_en_sesion()) || a == APP_SOMA_APP || (a == APP_TERMINAL_SHELL && tbg_state == 1 && tbg_live);
}
enum { HZR_VOLVER = 1, HZR_INICIO, HZR_ABIERTO, HZR_AYUDA, HZR_APAGAR, HZR_N = 5 };
struct hz_resc { int sel, elegida; char nom[64]; struct hz_rect r, b[HZR_N]; };
static const char *const hz_resc_txt[HZR_N] = { "Volver", "Ir al inicio", "Todo lo abierto", "Ayuda", "Apagar" };
static const int hz_resc_ico[HZR_N] = { SI_PREV, SI_SEARCH, SI_GRID, SI_COMMENT, SI_POWER };
static void hz_resc_geom(struct hz_resc *R, uint32_t W, uint32_t H)
{
    R->r.w = 460; R->r.h = 120 + HZR_N * 44; R->r.x = ((int32_t)W - R->r.w) / 2; R->r.y = hz_area_util(W, H).y + (hz_area_util(W, H).h - R->r.h) / 2;
    for (int i = 0; i < HZR_N; ++i) { R->b[i].x = R->r.x + 20; R->b[i].y = R->r.y + 96 + i * 44; R->b[i].w = R->r.w - 40; R->b[i].h = 38; }
}
static void hz_resc_dib(void *ctx, uint32_t W, uint32_t H)
{
    struct hz_resc *R = (struct hz_resc *)ctx;
    hz_resc_geom(R, W, H);
    fb_fill_rrect_aa(R->r.x, R->r.y, R->r.w, R->r.h, 16, 0xF00E1526u);
    fb_stroke_rrect_aa(R->r.x, R->r.y, R->r.w, R->r.h, 16, 0xFF6B93D6u);
    hzo_mini(R->r.x + 42, R->r.y + 40, 9);
    char t[96]; uint32_t p = 0; const char *a = "Est\303\241s en "; while (*a) t[p++] = *a++; for (const char *b = R->nom; *b && p + 1 < sizeof t; ++b) t[p++] = *b; t[p] = 0;
    si_text_fit(R->r.x + 84, R->r.y + 18, 34, t, R->r.w - 104, 18, 0x00FFFFFFu, 1);
    si_text_fit(R->r.x + 84, R->r.y + 50, 24, "Esta aplicaci\303\263n usa el teclado. Sigue abierta.", R->r.w - 104, 13, 0x009AA8C2u, 0);
    for (int i = 0; i < HZR_N; ++i) {
        struct hz_rect b = R->b[i];
        int hov = hz_dentro(b, mouse_x, mouse_y), s = i == R->sel;
        if (s || hov) fb_fill_rrect_aa(b.x, b.y, b.w, b.h, 8, s ? 0xFF1F2C4Du : 0xFF18213Au);
        uint32_t col = i == HZR_APAGAR - 1 ? 0x00FB7185u : 0x0094C8FFu;
        si_icon(hz_resc_ico[i], b.x + 22, b.y + b.h / 2, 16, col);
        si_text(b.x + 46, b.y, b.h, hz_resc_txt[i], 15, 0x00E8EEF8u, s);
        if (i == 0) si_text_r(b.x + b.w - 12, b.y, b.h, "Esc", 12, 0x006F7F9Fu, 0);
    }
}
static int hz_resc_cli(void *ctx, int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    struct hz_resc *R = (struct hz_resc *)ctx;
    hz_resc_geom(R, W, H);
    if (!hz_dentro(R->r, mx, my)) { R->elegida = HZR_VOLVER; return 1; }
    for (int i = 0; i < HZR_N; ++i) if (hz_dentro(R->b[i], mx, my)) { R->elegida = i + 1; return 1; }
    return 0;
}
static int hz_resc_tec(void *ctx, char c)
{
    struct hz_resc *R = (struct hz_resc *)ctx;
    if (c == 27) { R->elegida = HZR_VOLVER; return 1; }
    if (c == 16 && R->sel > 0) R->sel--;
    if ((c == 14 || c == '\t') && R->sel < HZR_N - 1) R->sel++;
    if (c == '\r' || c == '\n') { R->elegida = R->sel + 1; return 1; }
    if ((uint8_t)c > 32 && (uint8_t)c != 127) { hzp_letra_previa(c); R->elegida = HZR_INICIO; return 1; }   /* SOMA_951_USO_DIARIO: ponerse a escribir es buscar: al panel, con lo escrito */
    return 0;
}
static void hz_ayuda(void);
/* 1 = la tarjeta se ha ocupado de la tecla SOMA; 0 = sigue lo de siempre (Inicio) */
static int hz_rescate(uint32_t W, uint32_t H)
{
    if (!hz_captura_teclado() || gui_bloqueo_activo || gui_pp_activo) return 0;
    static struct hz_resc R;
    R.sel = 0; R.elegida = 0;
    her_win_nombre(&her_windows[her_num_windows - 1], R.nom, sizeof R.nom);
    hz_modal(&R, 1, hz_resc_dib, hz_resc_cli, hz_resc_tec);
    switch (R.elegida) {
    case HZR_INICIO:  (void)hz_inicio(W, H); break;
    case HZR_ABIERTO: hz_todo_abierto(); break;
    case HZR_AYUDA:   hz_ayuda(); break;
    case HZR_APAGAR:  hz_menu_apagar(); break;
    default: break;                                          /* Volver: nada (la aplicacion sigue donde estaba) */
    }
    return 1;
}

/* ---- la ayuda de Horizonte (F1 y la «?» de la barra con Horizonte encendido) ---- */
struct hz_ay { int elegida; struct hz_rect r, b_siempre, b_recorrido, b_cerrar, b_clasico; };
enum { HZY_SIEMPRE = 1, HZY_RECORRIDO, HZY_CERRAR, HZY_CLASICO };   /* SOMA_482_HZ_ACTIVA: CLASICO */
#define HZ_AY_FILAS 9                                    /* SOMA_476_HZ_COLUMNAS: 9 (las columnas) */
static void hz_ay_geom(struct hz_ay *A, uint32_t W, uint32_t H)
{
    A->r.w = (int32_t)W - 60; if (A->r.w > 760) A->r.w = 760;
    A->r.h = 84 + HZ_AY_FILAS * 52 + 64;
    struct hz_rect aa = hz_area_util(W, H);
    int32_t maxh = aa.h - 20; if (A->r.h > maxh) A->r.h = maxh;
    {   /* SOMA_507_CAJONES: un cajon que sale de la «?» de la barra */
        struct hz_barra_g g; hz_geom_actual(W, H, &g);
        A->r.x = g.ayuda.x + g.ayuda.w / 2 - A->r.w / 2;
        if (A->r.x + A->r.w > aa.x + aa.w - 12) A->r.x = aa.x + aa.w - 12 - A->r.w;
        if (A->r.x < aa.x + 12) A->r.x = aa.x + 12;
        A->r.y = hz_junto_barra_y(H, A->r.h, 0);
    }
    int32_t by = A->r.y + A->r.h - 50;
    A->b_cerrar.w = 110; A->b_cerrar.h = 36; A->b_cerrar.x = A->r.x + A->r.w - 20 - 110; A->b_cerrar.y = by;
    A->b_recorrido.w = 180; A->b_recorrido.h = 36; A->b_recorrido.x = A->b_cerrar.x - 10 - 180; A->b_recorrido.y = by;
    A->b_siempre.w = 190; A->b_siempre.h = 36; A->b_siempre.x = A->b_recorrido.x - 10 - 190; A->b_siempre.y = by;
    A->b_clasico.x = A->r.x + 20; A->b_clasico.y = by; A->b_clasico.h = 36; A->b_clasico.w = A->b_siempre.x - 10 - A->b_clasico.x;   /* SOMA_482_HZ_ACTIVA */
    if (A->b_clasico.w > 200) A->b_clasico.w = 200;
}
static void hz_ay_boton(struct hz_rect b, const char *t, int fuerte)
{
    int hov = hz_dentro(b, mouse_x, mouse_y);
    if (fuerte) fb_fill_rrect_aa(b.x, b.y, b.w, b.h, 8, hov ? 0xFF3B82F6u : 0xFF2563EBu);
    else fb_stroke_rrect_aa(b.x, b.y, b.w, b.h, 8, hov ? 0xFF6B93D6u : 0xFF2E4673u);
    si_text_c(b.x, b.y, b.w, b.h, t, 13, fuerte ? 0x00FFFFFFu : 0x00CFE0FFu, fuerte);
}
static void hz_ay_dib(void *ctx, uint32_t W, uint32_t H)
{
    struct hz_ay *A = (struct hz_ay *)ctx;
    hz_ay_geom(A, W, H);
    struct hz_rect r = A->r;
    (void)hz_cajon(r, W, H);                                 /* SOMA_507_CAJONES: del color de la barra, pegado a ella */
    hzo_mini(r.x + 42, r.y + 40, 9);
    si_text(r.x + 84, r.y + 16, 34, "C\303\263mo se usa Horizonte", 19, 0x00FFFFFFu, 1);
    si_text(r.x + 84, r.y + 46, 22, "Lo esencial en una pantalla. Nada se cierra mientras la lees.", 13, 0x009AA8C2u, 0);
    int32_t y0 = r.y + 84, fh = 52, ix = r.x + 24, tx = r.x + 200;
    int nf = (A->b_cerrar.y - 8 - y0) / fh; if (nf > HZ_AY_FILAS) nf = HZ_AY_FILAS;
    for (int i = 0; i < nf; ++i) {
        int32_t y = y0 + i * fh, cy = y + fh / 2;
        if (i) fb_fill_rect((uint32_t)(r.x + 20), (uint32_t)y, (uint32_t)(r.w - 40), 1, 0x001A2440u);
        const char *t1 = "", *t2 = "";
        int32_t x = ix;
        switch (i) {
        case 0: hz_tecla(x, cy, "Windows", 0);
            t1 = "El panel de SOMA, desde cualquier sitio"; t2 = "Aparta un poco tus ventanas; al cerrarlo (Esc o Windows) vuelven a su sitio.";   /* SOMA_484_HZ_PANEL */
            break;
        case 1: si_icon(SI_SEARCH, x + 14, cy, 18, 0x0094C8FFu); hz_tecla(x + 34, cy, ">", 0);
                t1 = "Escribir en el panel"; t2 = "Una aplicaci\303\263n, una frase o una pregunta para SOMA. Con > delante, una orden."; break;   /* SOMA_489_HZ_UNICO */
        case 2: x += hz_tecla(x, cy, "Alt", 0) + 4; si_text(x, cy - 12, 24, "+", 13, 0x009AA8C2u, 1); hz_tecla(x + 14, cy, "Tab", 0);
                t1 = "Cambiar de ventana"; t2 = "Mant\303\251n Alt y pulsa Tab hasta la que quieras; al soltar Alt, delante."; break;
        case 3: { int32_t bx = x; for (int k = 0; k < 3; ++k) { fb_stroke_rrect_aa(bx, cy - 12, 26, 24, 5, 0xFF52699Au); bx += 30; }
                  fb_fill_rect((uint32_t)(x + 8), (uint32_t)cy, 10, 2, 0x00E8EEF8u);
                  fb_stroke_rrect_aa(x + 38, cy - 5, 10, 10, 1, 0xFFE8EEF8u);
                  si_icon(SI_CLOSE, x + 73, cy, 11, 0x00FB7185u); }
                t1 = "Apartar, maximizar, cerrar"; t2 = "En el t\303\255tulo de cada ventana. Doble clic en el t\303\255tulo: maximizar. Alt+F4: cerrar."; break;
        case 4: si_icon(SI_UNDO, x + 14, cy, 18, 0x0094C8FFu); t1 = "Deshacer"; t2 = "Aparece 8 segundos junto a la barra despu\303\251s de apartar o maximizar."; break;
        case 5: si_icon(SI_GRID, x + 14, cy, 18, 0x0094C8FFu); t1 = "Todo lo abierto"; t2 = "Clic en el hueco libre de la barra, o clic derecho en ella."; break;
        case 6: hz_tecla(x, cy, "Alt", 0); si_icon(SI_MIC, x + 52, cy, 16, 0x00A78BFAu); t1 = "Hablar con SOMA"; t2 = "Mant\303\251n Alt pulsada y habla (con micr\303\263fono). Un toque corto abre SOMA."; break;
        case 7: hz_ico_columnas(x + 14, cy, 0, 0x0094C8FFu); hz_ico_columnas(x + 40, cy, 1, 0x0094C8FFu);   /* SOMA_476_HZ_COLUMNAS */
                t1 = "Dos ventanas lado a lado"; t2 = "Arrastra el t\303\255tulo hasta el borde izquierdo o derecho y su\303\251ltala."; break;
        default: hz_tecla(x, cy, "Esc", 0); t1 = "Volver"; t2 = "Cierra Inicio, las listas y los men\303\272s sin tocar la ventana de debajo."; break;
        }
        si_text_fit(tx, y + 6, 22, t1, r.x + r.w - 24 - tx, 14, 0x00FFFFFFu, 1);
        si_text_fit(tx, y + 26, 20, t2, r.x + r.w - 24 - tx, 12, 0x009AA8C2u, 0);
    }
    hz_ay_boton(A->b_siempre, "M\303\241s: la ayuda de SOMA", 0);
    hz_ay_boton(A->b_recorrido, "Recorrido de 2 minutos", 0);
    hz_ay_boton(A->b_cerrar, "Entendido", 1);
    if (A->b_clasico.w >= 120) {                             /* SOMA_489_HZ_UNICO: la barra arriba o abajo (antes: volver al escritorio de siempre) */
        int h = hz_dentro(A->b_clasico, mouse_x, mouse_y);
        si_icon(hz_barra_arriba ? SI_NEXT : SI_PREV, A->b_clasico.x + 10, A->b_clasico.y + 18, 12, h ? 0x00CFE0FFu : 0x007F8DAAu);
        si_text_fit(A->b_clasico.x + 22, A->b_clasico.y, 36, hz_barra_arriba ? "Poner la barra abajo" : "Poner la barra arriba", A->b_clasico.w - 24, 12, h ? 0x00CFE0FFu : 0x007F8DAAu, h);
    }    fb_reset_clip();                                         /* SOMA_507_CAJONES: hz_cajon dejo el recorte */
}
static int hz_ay_cli(void *ctx, int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    struct hz_ay *A = (struct hz_ay *)ctx;
    hz_ay_geom(A, W, H);
    if (!hz_dentro(A->r, mx, my) || hz_dentro(A->b_cerrar, mx, my)) { A->elegida = HZY_CERRAR; return 1; }
    if (hz_dentro(A->b_siempre, mx, my)) { A->elegida = HZY_SIEMPRE; return 1; }
    if (hz_dentro(A->b_recorrido, mx, my)) { A->elegida = HZY_RECORRIDO; return 1; }
    if (A->b_clasico.w >= 120 && hz_dentro(A->b_clasico, mx, my)) { A->elegida = HZY_CLASICO; return 1; }   /* SOMA_482_HZ_ACTIVA */
    return 0;
}
static int hz_ay_tec(void *ctx, char c) { struct hz_ay *A = (struct hz_ay *)ctx; if (c == 27 || c == '\r' || c == '\n') { A->elegida = HZY_CERRAR; return 1; } return 0; }
static void hz_ayuda(void)
{
    static struct hz_ay A;
    A.elegida = 0;
    hz_cj_anima = 1;                                         /* SOMA_507_CAJONES: crece desde la barra, sin velo (como apagar) */
    hz_modal(&A, 0, hz_ay_dib, hz_ay_cli, hz_ay_tec);
    if (A.elegida == HZY_SIEMPRE) her_ayuda_f1();
    else if (A.elegida == HZY_RECORRIDO) hz_recorrido();
    else if (A.elegida == HZY_CLASICO) hz_barra_cambia(!hz_barra_arriba, fb_get_width(), fb_get_height());   /* SOMA_489_HZ_UNICO (tambien en Ajustes) */
}

/* ===================================================================================================================
 * SOMA_476_HZ_COLUMNAS: columnas (H08a). Nunca filas. Dos (izquierda y derecha) como norma; con 1920 px o mas de ancho util se
 * puede poner una tercera en el centro (y mientras haya alguna ventana en el centro, son tres).
 * v->col: 0 flotante, 1 izquierda, 2 centro, 3 derecha. rx..rh: su sitio flotante de antes.
 * Arrastrar el titulo hasta el borde izquierdo o derecho (o el de arriba para el centro) ofrece el hueco; soltar ahi la encolumna.
 * Sacarla arrastrando su titulo, o «Sacar de la columna», la devuelve a su sitio de antes. El separador entre dos columnas ocupadas
 * se arrastra si los minimos de las dos lo permiten. Sin raton: filas del campo, el menu del clic derecho y 'escritorio columna'.
 * =================================================================================================================== */
static const char *hz_col_lado(int lado) { return lado == 1 ? "izquierda" : lado == 3 ? "derecha" : "centro"; }
static int hz_col_hay(int lado)
{
    for (int i = 0; i < her_num_windows; ++i) if (her_windows[i].col == lado) return 1;
    for (int i = 0; i < her_min_count; ++i) if (her_minimized[i].col == lado) return 1;
    return 0;
}
static int hz_col_n_para(struct hz_rect a, int con_centro) { return con_centro && a.w >= 1920 ? 3 : 2; }
static int hz_col_idx(int lado, int n) { return lado == 1 ? 0 : lado == 3 ? n - 1 : 1; }
/* cuantas columnas hay ahora; si cambia, reparto igual */
static void hz_col_recalcula(uint32_t W, uint32_t H)
{
    struct hz_rect a = hz_area_util(W, H);
    int n = hz_col_n_para(a, hz_col_hay(2));
    if (n != hz_ncol) { hz_ncol = n; hz_col_cortes_iguales(a, n, hz_cortes); }
}
/* el ancho minimo de cada columna (por indice) segun las ventanas que la ocupan */
static void hz_col_minimos(int32_t *mn, int n)
{
    for (int c = 0; c < HZ_COL_MAX; ++c) mn[c] = 0;
    for (int pass = 0; pass < 2; ++pass) {
        const struct her_win_node *arr = pass ? her_minimized : her_windows; int k = pass ? her_min_count : her_num_windows;
        for (int i = 0; i < k; ++i) if (arr[i].col >= 1 && arr[i].col <= 3) {
            int c = hz_col_idx(arr[i].col, n); int32_t m = (int32_t)her_app_min_w(arr[i].app);
            if (m > mn[c]) mn[c] = m;
        }
    }
}
static void hz_col_pon_rect(struct her_win_node *v, struct hz_rect a)
{
    struct hz_rect r = hz_col_rect(a, hz_ncol, hz_cortes, hz_col_idx(v->col, hz_ncol));
    v->x = (uint32_t)r.x; v->y = (uint32_t)r.y; v->w = (uint32_t)r.w; v->h = (uint32_t)r.h;
}
/* cada ventana encolumnada (a la vista o apartada) al rectangulo de su columna */
static void hz_col_aplica(uint32_t W, uint32_t H)
{
    struct hz_rect a = hz_area_util(W, H);
    for (int i = 0; i < her_num_windows; ++i) if (her_windows[i].col) hz_col_pon_rect(&her_windows[i], a);
    for (int i = 0; i < her_min_count; ++i) if (her_minimized[i].col) hz_col_pon_rect(&her_minimized[i], a);
    hz_sync_top();
}
static void hz_col_flota(struct her_win_node *v, struct hz_rect a)   /* vuelve a su sitio de antes */
{
    int32_t x = v->rx, y = v->ry, w = v->rw, h = v->rh;
    if (w <= 0 || h <= 0) { w = (int32_t)v->w; h = (int32_t)v->h; x = (int32_t)v->x; y = (int32_t)v->y; }
    hz_encaja(a, (int32_t)her_app_min_w(v->app), HER_MIN_H, &x, &y, &w, &h);
    v->x = (uint32_t)x; v->y = (uint32_t)y; v->w = (uint32_t)w; v->h = (uint32_t)h; v->col = 0;
}
static void hz_col_aviso(const struct her_win_node *v, const char *que)
{
    static char aviso[160]; char nm[64]; her_win_nombre(v, nm, sizeof nm); uint32_t p = 0;
    for (const char *t = nm; *t && p + 1 < sizeof aviso; ++t) aviso[p++] = *t;
    for (const char *t = que; *t && p + 1 < sizeof aviso; ++t) aviso[p++] = *t;
    aviso[p] = 0; clip_toast_ms(aviso, 5000);
}
/* pone la ventana vi en una columna (lado 1 izquierda, 2 centro, 3 derecha). 1 = hecho; 0 = no cabe (la ventana no cambia) */
static int hz_columna_pon(int vi, int lado, uint32_t W, uint32_t H)
{
    if (vi < 0 || vi >= her_num_windows || lado < 1 || lado > 3) return 0;
    struct her_win_node *v = &her_windows[vi];
    struct hz_rect a = hz_area_util(W, H);
    if (lado == 2 && a.w < 1920) { hz_col_aviso(v, ": el centro solo existe con 1920 px de ancho o m\303\241s"); return 0; }
    if (v->col == lado) return 1;
    uint8_t antes = v->col; int n_antes = hz_ncol; int32_t c_antes[HZ_COL_MAX]; for (int k = 0; k < HZ_COL_MAX; ++k) c_antes[k] = hz_cortes[k];
    v->col = (uint8_t)lado;                                  /* de prueba: con ella, ¿caben todas? */
    hz_col_recalcula(W, H);
    int32_t mn[HZ_COL_MAX]; hz_col_minimos(mn, hz_ncol);
    if (!hz_col_caben(a, hz_ncol, hz_cortes, mn)) {           /* con el separador movido no cabe: se prueba el reparto igual */
        int32_t cc[HZ_COL_MAX]; hz_col_cortes_iguales(a, hz_ncol, cc);
        if (!hz_col_caben(a, hz_ncol, cc, mn)) {
            v->col = antes; hz_ncol = n_antes; for (int k = 0; k < HZ_COL_MAX; ++k) hz_cortes[k] = c_antes[k];
            hz_col_aviso(v, " necesita m\303\241s ancho: no cabe en una columna a esta resoluci\303\263n");
            return 0;
        }
        for (int k = 0; k < HZ_COL_MAX; ++k) hz_cortes[k] = cc[k];
    }
    v->col = antes;
    hz_deshacer_apunta(HZD_COLUMNA, v);
    if (!v->col && !v->max) { v->rx = (int32_t)v->x; v->ry = (int32_t)v->y; v->rw = (int32_t)v->w; v->rh = (int32_t)v->h; }
    v->max = 0; v->col = (uint8_t)lado;
    uint32_t wid = v->wid;
    hz_col_aplica(W, H);
    hz_activa(wid); hz_sync_top();
    return 1;
}
static int hz_columna_suelta(int vi, uint32_t W, uint32_t H)
{
    if (vi < 0 || vi >= her_num_windows || !her_windows[vi].col) return 0;
    struct her_win_node *v = &her_windows[vi];
    uint32_t wid = v->wid;
    hz_deshacer_apunta(HZD_COLUMNA, v);
    hz_col_flota(v, hz_area_util(W, H));
    int n = hz_ncol; hz_col_recalcula(W, H); if (n != hz_ncol) hz_col_aplica(W, H);   /* sin nada en el centro, vuelven a ser dos */
    hz_activa(wid); hz_sync_top();
    return 1;
}
/* tras cambiar la resolucion: se recalcula; si ya no cabe, todas vuelven a flotar con su sitio de antes */
static void hz_col_tras_resolucion(uint32_t W, uint32_t H)
{
    hz_ncol = 0;
    if (!hz_col_hay(1) && !hz_col_hay(2) && !hz_col_hay(3)) { hz_col_recalcula(W, H); return; }
    struct hz_rect a = hz_area_util(W, H);
    if (a.w < 1920)                                          /* sin sitio para el centro: esas vuelven a flotar */
        for (int pass = 0; pass < 2; ++pass) {
            struct her_win_node *arr = pass ? her_minimized : her_windows; int k = pass ? her_min_count : her_num_windows;
            for (int i = 0; i < k; ++i) if (arr[i].col == 2) hz_col_flota(&arr[i], a);
        }
    hz_col_recalcula(W, H);
    int32_t mn[HZ_COL_MAX]; hz_col_minimos(mn, hz_ncol);
    if (!hz_col_caben(a, hz_ncol, hz_cortes, mn)) {
        for (int i = 0; i < her_num_windows; ++i) if (her_windows[i].col) hz_col_flota(&her_windows[i], a);
        for (int i = 0; i < her_min_count; ++i) if (her_minimized[i].col) hz_col_flota(&her_minimized[i], a);
        clip_toast_ms("Las columnas no caben a esta resoluci\303\263n: las ventanas vuelven a su sitio", 5000);
        hz_col_recalcula(W, H);
        return;
    }
    hz_col_aplica(W, H);
}
/* durante un arrastre: el lado que se ofrece segun donde esta el raton (borde izquierdo, derecho o, con 1920 px, el de arriba) */
static int hz_col_zona(int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    struct hz_rect a = hz_area_util(W, H);
    if (my >= a.y + a.h) return 0;
    if (mx <= a.x + 8) return 1;
    if (mx >= a.x + a.w - 9) return 3;
    if (a.w >= 1920 && my <= a.y + 6) return 2;
    return 0;
}
static void hz_col_previa_dibuja(uint32_t W, uint32_t H)
{
    if (!hz_col_previa || !her_dragging) return;
    struct hz_rect a = hz_area_util(W, H);
    int n = hz_col_n_para(a, hz_col_previa == 2 || hz_col_hay(2));
    int32_t cc[HZ_COL_MAX]; if (n == hz_ncol) { for (int k = 0; k < HZ_COL_MAX; ++k) cc[k] = hz_cortes[k]; } else hz_col_cortes_iguales(a, n, cc);
    struct hz_rect r = hz_col_rect(a, n, cc, hz_col_idx(hz_col_previa, n));
    fb_fill_rect_alpha(r.x, r.y, r.w, r.h, 0x4038BDF8u);
    fb_stroke_rrect_aa(r.x, r.y, r.w, r.h, 10, 0xFF38BDF8u);
    char t[96]; uint32_t p = 0; const char *s = "Suelta aqu\303\255: columna "; 
    int ocup = -1; for (int i = 0; i < her_num_windows - 1; ++i) if (her_windows[i].col == hz_col_previa) ocup = i;   /* SOMA_477_HZ_PILAS */
    if (ocup >= 0) { char nm[48]; her_win_nombre(&her_windows[ocup], nm, sizeof nm); s = "Suelta aqu\303\255: apilar con "; while (*s) t[p++] = *s++; for (s = nm; *s && p + 1 < sizeof t; ) t[p++] = *s++; }
    else { while (*s) t[p++] = *s++; for (s = hz_col_lado(hz_col_previa); *s; ) t[p++] = *s++; }
    t[p] = 0;
    int32_t tw = si_text_w(t, 14, 1) + 52;
    struct hz_rect e = { r.x + (r.w - tw) / 2, r.y + r.h / 2 - 20, tw, 40 };
    fb_fill_rrect_aa(e.x, e.y, e.w, e.h, 10, 0xF0101828u);
    hz_ico_columnas(e.x + 22, e.y + 20, hz_col_previa == 1 ? 0 : hz_col_previa == 3 ? 1 : 2, 0x0067E8F9u);
    si_text(e.x + 40, e.y, e.h, t, 14, 0x00FFFFFFu, 1);
    fb_damage(r.x, r.y, r.w, r.h);
}
/* el separador entre dos columnas ocupadas a la vista: k (1..n-1) si el raton esta encima (y no dentro de una ventana) */
static int hz_sep_en(int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    if (!hz_ncol || her_dragging || her_resizing) return 0;
    struct hz_rect a = hz_area_util(W, H);
    if (my < a.y + HZ_COL_HUECO || my >= a.y + a.h - HZ_COL_HUECO) return 0;
    for (int k = 0; k < hz_ncol - 1; ++k) {
        if (mx < hz_cortes[k] - 4 || mx > hz_cortes[k] + 4) continue;
        int izq = 0, der = 0;
        for (int i = 0; i < her_num_windows; ++i) {
            const struct her_win_node *v = &her_windows[i];
            if (mx >= (int32_t)v->x && mx < (int32_t)(v->x + v->w) && my >= (int32_t)v->y && my < (int32_t)(v->y + v->h)) return 0;
            if (v->col && hz_col_idx(v->col, hz_ncol) == k) izq = 1;
            if (v->col && hz_col_idx(v->col, hz_ncol) == k + 1) der = 1;
        }
        if (izq && der) return k + 1;
    }
    return 0;
}
static int hz_sep_clic(int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    int k = hz_sep_en(mx, my, W, H);
    if (!k) return 0;
    hz_sep_k = k;
    { int rc = her_resize_cursor(2); if (rc >= 0) mouse_set_cursor(rc); }
    return 1;
}
static void hz_sep_mueve(int32_t mx, uint32_t W, uint32_t H)
{
    if (!hz_sep_k) return;
    struct hz_rect a = hz_area_util(W, H);
    int32_t mn[HZ_COL_MAX]; hz_col_minimos(mn, hz_ncol);
    hz_col_mueve_corte(a, hz_ncol, hz_cortes, hz_sep_k - 1, mx, mn);
    hz_col_aplica(W, H);
}
/* 'escritorio columna izquierda|derecha|centro|soltar [N]' */
static void hz_columna_consola(uint32_t cw, uint32_t ch)
{
    uint32_t p = 0; const char *a = hz_pet_arg; while (*a == ' ') ++a;
    char ac = a[0]; while (*a && *a != ' ') ++a; while (*a == ' ') ++a;
    uint32_t wid = 0; while (*a >= '0' && *a <= '9') wid = wid * 10 + (uint32_t)(*a++ - '0');
    if (!wid && her_num_windows > 0) wid = her_windows[her_num_windows - 1].wid;
    if (her_wid_visible(wid) < 0 && her_wid_apartada(wid) >= 0) hz_activa(wid);
    int vi = her_wid_visible(wid);
    if (vi < 0) { hz_put(&p, "No hay ninguna ventana a la vista con ese numero (mira 'escritorio ventanas')\n"); return; }
    int ok = 0;
    if (ac == 'i') ok = hz_columna_pon(vi, 1, cw, ch);
    else if (ac == 'd') ok = hz_columna_pon(vi, 3, cw, ch);
    else if (ac == 'c') ok = hz_columna_pon(vi, 2, cw, ch);
    else if (ac == 's') { ok = hz_columna_suelta(vi, cw, ch); if (!ok) { hz_put(&p, "No estaba en una columna\n"); return; } }
    else { hz_put(&p, "uso: escritorio columna izquierda|derecha|centro|soltar [N]\n"); return; }
    vi = her_wid_visible(wid);
    if (!ok || vi < 0) { hz_put(&p, "No cabe en esa columna a esta resolucion (la ventana no cambia)\n"); return; }
    const struct her_win_node *v = &her_windows[vi]; char nm[64]; her_win_nombre(v, nm, sizeof nm);
    hz_put(&p, nm); hz_put(&p, v->col ? ": columna " : ": flotante "); if (v->col) { hz_put(&p, hz_col_lado(v->col)); hz_put(&p, " "); }
    hz_put(&p, "("); hz_num(&p, v->x); hz_put(&p, ","); hz_num(&p, v->y); hz_put(&p, " "); hz_num(&p, v->w); hz_put(&p, "x"); hz_num(&p, v->h); hz_put(&p, ")\n");
}

/* ===================================================================================================================
 * SOMA_477_HZ_PILAS: pilas (H08b). Una pila son las ventanas a la vista de una misma columna: comparten rectangulo, el titulo de la de
 * encima muestra una pestana por cada una y un clic en una pestana la trae encima. Se forma soltando una ventana en una columna
 * ocupada (la vista previa dice «apilar con X»), con «apilar» en el campo o 'escritorio columna'. Sacar una ventana de la pila es
 * sacarla de la columna (arrastrar su titulo). Las de debajo no se dibujan (ni se apartan: YouTube sigue sonando, sus tick siguen).
 * La barra muestra una ficha por pila: «Wikipedia +2». Todo lo abierto las lista todas. Cuentan para el limite de 10 ventanas.
 * =================================================================================================================== */
static int hz_pila_n(uint8_t col) { int n = 0; if (!col) return 0; for (int i = 0; i < her_num_windows; ++i) if (her_windows[i].col == col) ++n; return n; }
/* 1 si la ventana i (a la vista) esta debajo de otra de su misma columna */
static int hz_tapada_en_pila(int i)
{
    if (i < 0 || i >= her_num_windows || !her_windows[i].col) return 0;
    for (int j = i + 1; j < her_num_windows; ++j) if (her_windows[j].col == her_windows[i].col) return 1;
    return 0;
}
/* las fichas de la barra: de cada pila solo la de encima, con «+N» */
static int hz_fichas_pila(struct hz_ficha *f, int n)
{
    int m = 0;
    for (int i = 0; i < n; ++i) {
        int vi = f[i].apartada ? -1 : her_wid_visible(f[i].wid);
        if (vi >= 0 && her_windows[vi].col && f[i].nm < 2) {   /* SOMA_909: un grupo no se esconde en su pila (ya dice cuantas son) */
            if (hz_tapada_en_pila(vi)) continue;
            int k = hz_pila_n(her_windows[vi].col);
            if (k >= 2) {
                uint32_t q = 0; while (f[i].nombre[q] && q + 5 < sizeof f[i].nombre) ++q;
                f[i].nombre[q++] = ' '; f[i].nombre[q++] = '+'; f[i].nombre[q++] = (char)('0' + (k - 1 > 9 ? 9 : k - 1)); f[i].nombre[q] = 0;
            }
        }
        f[m++] = f[i];
    }
    return m;
}
/* geometria de las pestanas del titulo: miembros por orden de wid (estable); devuelve cuantas */
static int hz_pestanas_geom(const struct her_win_node *win, uint32_t *wid, struct hz_rect *r, int max)
{
    int n = 0;
    for (int i = 0; i < her_num_windows && n < max; ++i) if (her_windows[i].col == win->col) wid[n++] = her_windows[i].wid;
    for (int a = 1; a < n; ++a) { uint32_t t = wid[a]; int b = a - 1; while (b >= 0 && wid[b] > t) { wid[b + 1] = wid[b]; --b; } wid[b + 1] = t; }
    int32_t x0 = (int32_t)win->x + 6, x1 = (int32_t)(win->x + win->w) - 100;
    int32_t tw = n ? (x1 - x0 - (n - 1) * 4) / n : 0; if (tw > 200) tw = 200;
    for (int k = 0; k < n; ++k) { r[k].x = x0 + k * (tw + 4); r[k].y = (int32_t)win->y + 4; r[k].w = tw; r[k].h = HER_TITLE_H - 6; }
    return n;
}
static int hz_pestanas_dibuja(struct her_win_node *win, int activa)
{
    if (!win->col || hz_pila_n(win->col) < 2 || win->w < 260) return 0;
    uint32_t wid[HER_MAX_WINDOWS]; struct hz_rect r[HER_MAX_WINDOWS];
    int n = hz_pestanas_geom(win, wid, r, HER_MAX_WINDOWS);
    if (r[0].w < 40) return 0;
    for (int k = 0; k < n; ++k) {
        int vi = her_wid_visible(wid[k]); if (vi < 0) continue;
        int esta = wid[k] == win->wid;
        int hov = hz_dentro(r[k], g_mouse_x_s, g_mouse_y_s);
        uint32_t fondo = esta ? (activa ? 0xFF2B3E66u : 0xFF1F2C4Du) : hov ? 0xFF1B2644u : 0xFF111827u;
        fb_fill_rrect_aa(r[k].x, r[k].y, r[k].w, r[k].h, 6, fondo);
        if (esta) fb_fill_rect((uint32_t)(r[k].x + 6), (uint32_t)(r[k].y + r[k].h - 2), (uint32_t)(r[k].w - 12), 2, activa ? 0x0038BDF8u : 0x005A6F96u);
        char nm[64]; her_win_nombre(&her_windows[vi], nm, sizeof nm);
        int32_t tx = r[k].x + 8;
        if (r[k].w > 70 && hz_icono_app(her_windows[vi].app, r[k].x + 14, r[k].y + r[k].h / 2, 14, esta ? 256u : 150u)) tx += 16;   /* SOMA_480_HZ_PULIDO */
        si_text_fit(tx, r[k].y, r[k].h, nm, r[k].x + r[k].w - 6 - tx, 12, esta ? 0x00F1F5F9u : 0x008391A7u, esta);
    }
    return 1;
}
static uint32_t hz_pestana_en(const struct her_win_node *win, int32_t mx, int32_t my)
{
    if (!win || !win->col || hz_pila_n(win->col) < 2 || win->w < 260) return 0;
    uint32_t wid[HER_MAX_WINDOWS]; struct hz_rect r[HER_MAX_WINDOWS];
    int n = hz_pestanas_geom(win, wid, r, HER_MAX_WINDOWS);
    if (n && r[0].w < 40) return 0;
    for (int k = 0; k < n; ++k) if (hz_dentro(r[k], mx, my)) return wid[k];
    return 0;
}

/* ===================================================================================================================
 * SOMA_478_HZ_SOMA: SOMA visible y discreta (H09). La barra dice que hace SOMA, con su icono de fase, sin abrir nada ni quitar el
 * foco. Fuentes: el hilo de la mision (gui_agente.c), her_state y la respuesta de SOMA (gui_estado.c), el dictado (gui_voz.c),
 * la lectura en voz alta y la barra de fases (gui_prompter.c). «Sin configurar» no se muestra: la configuracion por defecto es un
 * servidor valido y no hay una fuente fiable que distinga «sin configurar» de «servidor apagado» sin preguntar a la red.
 * =================================================================================================================== */
enum { HZS_LIBRE = 0, HZS_ESCUCHA, HZS_TRABAJA, HZS_RESPONDE, HZS_LEE, HZS_LISTA, HZS_PARANDO, HZS_APP };
/* SOMA_488_HZ_IA_APPS: la IA tambien trabaja dentro de las aplicaciones (Partituras, el Procesador de textos, la Hoja de calculo);
 * cada una publica su estado (el mismo que enciende el borde vivo de su ventana). Devuelve el texto para la barra o 0. */
int partitura_ia_estado(void);                             /* src/apps/partitura_ia.c (PT_IA_PENSANDO = 1) */
int m3d_ia_estado(void);                                   /* SOMA_813_MODELADO_3D: src/apps/m3d_ia.c (M3D_IA_PENSANDO = 1) */
static const char *hz_soma_app_ia(void)
{
    if (partitura_ia_estado() == 1) return "componiendo en Partituras";
    if (m3d_ia_estado() == 1) return "dise\303\261ando en Modelado 3D";   /* SOMA_813_MODELADO_3D */
    if (doc_ia_estado() == DIA_PENSANDO) return "escribiendo tu documento";
    if (hoja_ia_estado() == HIA_PENSANDO) return "pensando en tu hoja";
    return 0;
}
static int hz_soma_e(void)
{
    int busy = g_agent_thr_on && !g_agent_thr_done;
    if (busy && hz_soma_parando) return HZS_PARANDO;
#if defined(__x86_64__)
    if (voz_speaking()) return HZS_LEE;
#endif
    if (her_voz_shown_kind == 1 || (agent_global_len > 0 && agent_global_focus)) return HZS_ESCUCHA;
    if (her_ans_reveal < her_ans_len) return HZS_RESPONDE;
    if (busy) return HZS_TRABAJA;
    if (hz_soma_app_ia()) return HZS_APP;                     /* SOMA_488_HZ_IA_APPS */
    if (hz_soma_lista) return HZS_LISTA;
    return HZS_LIBRE;
}
/* la fase real de la barra de fases, si hay una reciente; -1 si no */
static int hz_soma_fase(void)
{
    int n = pr_nf;
    if (n <= 0 || n > PR_FMAX) return -1;
    int f = pr_f[n - 1];
    if (f < 0 || f >= FA_N || f == FA_HECHO || f == FA_VOZ) return -1;
    if ((uint32_t)timer_get_uptime_ms() - pr_f_t > 120000u) return -1;
    return f;
}
static const char *hz_soma_txt(int e, int f)
{
    switch (e) {
    case HZS_ESCUCHA: return "te escucha";
    case HZS_RESPONDE: return "respondiendo";
    case HZS_LEE: return "leyendo en voz alta";
    case HZS_LISTA: return "respuesta lista";
    case HZS_PARANDO: return "parando\342\200\246";
    case HZS_APP: { const char *t = hz_soma_app_ia(); return t ? t : "pensando"; }   /* SOMA_488_HZ_IA_APPS */
    case HZS_TRABAJA:
        switch (f) {
        case FA_BUSCAR: return "buscando"; case FA_PENSAR: return "pensando"; case FA_ESCRIBIR: return "escribiendo";
        case FA_ORDEN: return "con una orden"; case FA_DOCUMENTO: return "con un documento"; case FA_PROGRAMADOR: return "programando";
        case FA_LCM: return "calculando"; case FA_MAYORDOMO: return "organizando"; case FA_AGENTE: return "con un agente";
        default: return "trabajando";
        }
    default: return (arranque_modo() & ARRANQUE_FALLOS) ? "a prueba de fallos" : "libre";   /* SOMA_492_ARRANQUE: que se vea en que modo se ha arrancado */
    }
}
static uint32_t hz_soma_col(int e) { return e == HZS_LIBRE ? ((arranque_modo() & ARRANQUE_FALLOS) ? 0x00FBBF24u : 0x007F8DAAu) : (e == HZS_TRABAJA || e == HZS_APP) ? 0x00C4B5FDu : e == HZS_LISTA ? 0x0086EFACu : e == HZS_PARANDO ? 0x00FB7185u : 0x0067E8F9u; }
/* SOMA_512_PANEL: el boton mide lo que dice ahora (antes, siempre lo del texto mas largo, «componiendo en Partituras»: con «libre»
 * quedaba un hueco vacio feo hasta el final del boton). Las fichas se corren un poco cuando SOMA empieza o acaba un trabajo. */
/* SOMA_921_BARRA_FLOTANTE: el boton es como la cabecera del panel: «SOMA» y debajo lo que hace («lista para ayudarte» si nada).
 * Mide la linea mas larga; para que el dock no salte con cada fase, nunca menos que «lista para ayudarte» */
static const char *hz_soma_sub(int e, int f) { return e == HZS_LIBRE ? "lista para ayudarte" : hz_soma_txt(e, f); }
static int hz_soma_icono(int e, int f) { return f >= 0 || e == HZS_LISTA || e == HZS_LEE || e == HZS_RESPONDE || e == HZS_ESCUCHA || e == HZS_PARANDO || e == HZS_APP; }
static int32_t hz_soma_ancho(void)
{
    int e = hz_soma_e(), f = e == HZS_TRABAJA ? hz_soma_fase() : -1;
    int32_t a = si_text_w("SOMA", 15, 1), b = (hz_soma_icono(e, f) ? 16 : 0) + si_text_w(hz_soma_sub(e, f), 12, e == HZS_LISTA);
    int32_t m = si_text_w("lista para ayudarte", 12, 0);
    if (b < m) b = m;
    return a > b ? a : b;
}
static uint64_t hz_soma_pulso;                          /* hasta cuando dura el pulso del orbe al terminar */
/* SOMA_480_HZ_PULIDO: el orbe pequeno y su pulso, encima de la barra (guardada o recien dibujada): sus orbitas se mueven */
static void hz_soma_orbe_pos(const struct hz_rect *s, int32_t *ox, int32_t *oy, int32_t *r)   /* SOMA_921_BARRA_FLOTANTE */
{
    *r = (s->h - 8) / 4; if (*r < 5) *r = 5;                 /* las orbitas (2r) caben dentro de la solapa */
    *ox = s->x + 12 + 2 * *r; *oy = s->y + s->h / 2;
}
static void hz_soma_orbe(const struct hz_barra_g *g)
{
    struct hz_rect s = g->soma;
    if (hzb_visible(HZB_SOMA, g->barra.h) <= 0) return;       /* SOMA_938_BARRA_ESCONDIDA: escondida (o tapada por el panel) */
    int32_t r, ox, oy; hz_soma_orbe_pos(&s, &ox, &oy, &r);
    hzo_mini(ox, oy, r);
    uint64_t now = timer_get_uptime_ms();
    if (now < hz_soma_pulso) {                               /* un unico pulso: un aro que crece y se apaga */
        uint32_t d = (uint32_t)(hz_soma_pulso - now); if (d > 1200u) d = 1200u;
        int32_t R = r + 2 + (int32_t)((1200u - d) / 100u);
        uint32_t a = d * 200u / 1200u;
        fb_stroke_rrect_aa(ox - R, oy - R, 2 * R, 2 * R, R, (a << 24) | 0x0086EFACu);
    }
    fb_damage(s.x, s.y, s.w, s.h);
}
static void hz_soma_dibuja(const struct hz_barra_g *g, int32_t mx, int32_t my)
{
    /* SOMA_921_BARRA_FLOTANTE: un boton aparte, en su solapa de la esquina, como la cabecera del panel: el orbe, «SOMA» y debajo lo
     * que hace («lista para ayudarte»). Con el raton encima o el panel abierto, se ilumina */
    struct hz_rect s = g->soma;
    int32_t r, ox, oy; hz_soma_orbe_pos(&s, &ox, &oy, &r);
    int e = hz_soma_e(), f = e == HZS_TRABAJA ? hz_soma_fase() : -1;
    int hov = hz_dentro(s, mx, my) || hzp_abierto;
    if (hov) {
        struct hz_rect b = { s.x + 4, s.y + 4, s.w - 6, s.h - 8 };
        fb_fill_rrect_aa(b.x, b.y, b.w, b.h, 10, 0xFF18213Au);
        fb_stroke_rrect_aa(b.x, b.y, b.w, b.h, 10, 0xFF3B5A8Cu);
    }
    if (!g->soma_texto) {                                    /* sin sitio para el texto: un punto de color dice el estado */
        if (e != HZS_LIBRE) fb_fill_rrect_aa(ox + r - 3, oy - r - 1, 7, 7, 3, 0xFF000000u | hz_soma_col(e));
        fb_damage(s.x, s.y, s.w, s.h);
        return;
    }
    int32_t x = ox + 2 * r + 10, mitad = s.h / 2;
    si_text(x, s.y + 2, mitad - 1, "SOMA", 15, 0x00FFFFFFu, 1);
    uint32_t c = e == HZS_LIBRE ? 0x0094C8FFu : hz_soma_col(e);
    int32_t y2 = s.y + mitad - 1, h2 = mitad - 1, cy2 = y2 + h2 / 2;
    if (f >= 0) { pr_icono(f, x + 6, cy2, 11, c); x += 16; }   /* el icono de la fase (el mismo de la barra de fases del orbe) */
    else if (e == HZS_LISTA) { si_icon(SI_CHECK, x + 6, cy2, 11, c); x += 16; }
    else if (e == HZS_LEE || e == HZS_RESPONDE) { si_icon(SI_SPEAKER, x + 6, cy2, 11, c); x += 16; }
    else if (e == HZS_ESCUCHA) { si_icon(SI_MIC, x + 6, cy2, 11, c); x += 16; }
    else if (e == HZS_PARANDO) { si_icon(SI_STOP, x + 6, cy2, 11, c); x += 16; }
    else if (e == HZS_APP) { si_icon(SI_SPARK, x + 6, cy2, 11, c); x += 16; }   /* SOMA_488_HZ_IA_APPS */
    si_text_fit(x, y2, h2, hz_soma_sub(e, f), s.x + s.w - 6 - x, 12, c, e == HZS_LISTA);
    fb_damage(s.x, s.y, s.w, s.h);
}
/* cada vuelta del bucle (como mucho cada 100 ms): si cambia lo que hace SOMA, se repinta solo la barra. 1 = hay que volcar */
static int hz_soma_busy0;                               /* SOMA_484_HZ_PANEL: fuera de la funcion: el panel dice si ya se vio la respuesta */
static int hz_soma_tick(uint32_t W, uint32_t H)
{
    static uint64_t ult; static int e0 = -1, f0 = -2;
    uint64_t now = timer_get_uptime_ms();
    if (now - ult < 100u) return 0;
    ult = now;
    int busy = g_agent_thr_on && !g_agent_thr_done;
    if (hz_soma_busy0 && !busy && 1 && !agent_global_focus && !hz_soma_parando) {   /* parada a mano: no hay nada que mirar */ hz_soma_lista = 1; hz_soma_pulso = now + 1200u; }   /* termino con otra ventana delante */
    hz_soma_busy0 = busy;
    if (!busy) hz_soma_parando = 0;                          /* ya ha parado */
    if (hz_soma_lista && (agent_global_focus || current_app == APP_AGENT_CHAT || 0)) hz_soma_lista = 0;   /* ya se esta mirando */
    if (gui_bloqueo_activo || gui_pp_activo || hz_modal_abierta || her_dragging || her_resizing) return 0;
    if (hz_tip_on && !hz_raton_barra(g_mouse_x_s, g_mouse_y_s, 0)) { hz_tip_on = 0; hz_tip_borra = 1; }   /* SOMA_938 */   /* SOMA_480_HZ_PULIDO: el raton ha salido de la barra */
    if (hz_tip_borra) {                                      /* SOMA_1607_RITMO: el rotulo cabe en su franja: basta con recomponerla */
        hz_tip_borra = 0;
        const int32_t alto = hz_barra_alto(H) + HZ_SOLAPA_F + 2 + 72;
        if (!hz_barra_sobre() || hz_pv_abierta || hz_dh.tipo || (settings_opacity() < 100 && !hz_late_tr_on) || !hz_barra_franja(0, hz_barra_arriba ? 0 : (int32_t)H - alto, (int32_t)W, alto)) her_refresh_all();
        return 1;
    }
    if (hz_previa_tick(W, H)) return 1;                      /* SOMA_909_BARRA_GRUPOS */
    int e = hz_soma_e(), f = e == HZS_TRABAJA ? hz_soma_fase() : -1;
    if (e == e0 && f == f0 && now >= hz_soma_pulso + 100u) return 0;
    e0 = e; f0 = f;
    hz_barra_repinta(W, H);                                  /* SOMA_938_BARRA_ESCONDIDA: encima de las ventanas, recomponiendo su franja */
    return 1;
}
static void hz_soma_menu(int32_t mx, int32_t my)
{
    static struct hz_menu M;
    M.n = 0; M.elegida = 0; M.wid = 0; M.px = mx; M.py = my;
    if (hz_soma_estado()) M.op[M.n++] = HZM_PARAR;
    M.op[M.n++] = HZM_CHAT;
    hz_cj_anima = 1;                                         /* SOMA_503_CAJONES */
    hz_modal(&M, 0, hz_menu_dib, hz_menu_cli, hz_menu_tec);
    if (M.elegida == HZM_PARAR && hz_soma_estado()) { hz_soma_parando = 1; (void)her_stop_escape(1); }   /* la misma via que Esc; no se deshace lo ya hecho */
    else if (M.elegida == HZM_CHAT) { hz_soma_lista = 0; her_open_app(APP_AGENT_CHAT, fb_get_width(), fb_get_height()); hz_sync_top(); }
}

/* ===================================================================================================================
 * SOMA_479_HZ_VALIDA: 'escritorio prueba horizonte': la matriz de regresion de la serie en el propio escritorio. Para cada
 * aplicacion del inventario (menos el asistente de primeros pasos): abrir; maximizar (ocupa el area util) y restaurar (vuelve a su
 * sitio exacto); columna izquierda y sacarla (sitio exacto; o «no cabe» si su minimo no entra, sin cambiar nada); pila con una
 * ventana de ayuda en la derecha (pestanas, la de debajo no se dibuja) y sacarla; apartar, Deshacer (vuelve con el mismo numero y
 * el mismo sitio), apartar y traer; cerrar. Despues, la memoria y el monton. Solo con Horizonte encendido.
 * =================================================================================================================== */
static int hz_mismo(const struct her_win_node *v, int32_t x, int32_t y, int32_t w, int32_t h) { return (int32_t)v->x == x && (int32_t)v->y == y && (int32_t)v->w == w && (int32_t)v->h == h; }
static void hz_prueba_horizonte(uint32_t cw, uint32_t ch)
{
    uint32_t p = 0; int malas = 0, total = 0, nocabe = 0;
    hz_put(&p, "Matriz de Horizonte: abrir, maximizar, columna, pila, apartar, deshacer, traer y cerrar\n");
    struct hz_rect area = hz_area_util(cw, ch);
    /* la ventana de ayuda para las pilas: el Monitor en la columna derecha (si se puede) */
    uint32_t ayuda = 0;
    if (her_find_window(APP_SYSMON) < 0 && her_find_minimized(APP_SYSMON) < 0 && her_num_windows < HER_MAX_WINDOWS - 2) {
        her_open_app(APP_SYSMON, cw, ch);
        if (her_num_windows > 0 && her_windows[her_num_windows - 1].app == APP_SYSMON) {
            ayuda = her_windows[her_num_windows - 1].wid;
            if (!hz_columna_pon(her_num_windows - 1, 3, cw, ch)) { hz_cierra_confirmada(ayuda); ayuda = 0; }
        }
    }
    for (int d = 0; d < HER_DOCK_ITEM_COUNT; ++d) {
        enum app_mode app = her_dock_items[d].app;
        if (app == APP_PRIMEROS || app == APP_SYSMON) continue;
        if (her_num_windows >= HER_MAX_WINDOWS - 1 || her_min_count >= HER_MINIMIZED_MAX - 1) { hz_put(&p, "  (no quedan ventanas libres: cierra alguna)\n"); break; }
        if (!her_multi_app(app) && (her_find_window(app) >= 0 || her_find_minimized(app) >= 0)) {
            hz_put(&p, "  "); hz_put(&p, gui_app_title((int)app)); hz_put(&p, ": se omite (ya estaba abierta)\n");
            continue;
        }
        total++;
        const char *fallo = 0; int cabe = 1; int64_t delta = 0, dmin = INT64_MAX;
        for (int vuelta = 0; vuelta < 3 && !fallo; ++vuelta) {   /* tres vueltas: la memoria se mide en la ultima (las primeras llenan las caches de la aplicacion a cada tamano) */
        cabe = 1;
        size_t u0 = 0, f0 = 0, u1 = 0, f1 = 0; kheap_stats(&u0, &f0);
        her_duenos_antes();                                  /* SOMA_542_PRUEBA_DUENOS: lo de otras aplicaciones no cuenta */
        int antes = her_num_windows;
        her_open_app(app, cw, ch);
        if (her_num_windows != antes + 1) { fallo = "NO SE ABRIO"; goto fin; }
        {
            int vi = her_num_windows - 1; uint32_t wid = her_windows[vi].wid;
            struct her_win_node *v = &her_windows[vi];
            int32_t x0 = (int32_t)v->x, y0 = (int32_t)v->y, w0 = (int32_t)v->w, h0 = (int32_t)v->h;
            if (y0 + h0 > area.y + area.h) { fallo = "se abrio bajo la barra"; goto fin; }
            her_refresh_all();
            hz_maximiza(vi, cw, ch); vi = her_wid_visible(wid); v = &her_windows[vi];
            if (!v->max || !hz_mismo(v, area.x, area.y, area.w, area.h)) { fallo = "maximizar"; goto fin; }
            her_refresh_all();
            hz_maximiza(vi, cw, ch); vi = her_wid_visible(wid); v = &her_windows[vi];
            if (v->max || !hz_mismo(v, x0, y0, w0, h0)) { fallo = "restaurar (otro sitio)"; goto fin; }
            if (hz_columna_pon(vi, 1, cw, ch)) {
                vi = her_wid_visible(wid); v = &her_windows[vi];
                if (v->col != 1 || v->x > (uint32_t)(area.x + 8)) { fallo = "columna"; goto fin; }
                her_refresh_all();
                hz_columna_suelta(vi, cw, ch); vi = her_wid_visible(wid); v = &her_windows[vi];
                if (v->col || !hz_mismo(v, x0, y0, w0, h0)) { fallo = "sacar de la columna (otro sitio)"; goto fin; }
            } else {
                cabe = 0; if (vuelta == 0) nocabe++;
                vi = her_wid_visible(wid); v = &her_windows[vi];
                if (v->col || !hz_mismo(v, x0, y0, w0, h0)) { fallo = "no cabia y aun asi cambio"; goto fin; }
            }
            if (ayuda && her_wid_visible(ayuda) >= 0 && cabe) {          /* pila con el Monitor */
                if (hz_columna_pon(vi, 3, cw, ch)) {
                    vi = her_wid_visible(wid); v = &her_windows[vi];
                    int va = her_wid_visible(ayuda);
                    if (va < 0 || !hz_tapada_en_pila(va) || hz_pila_n(3) != 2 || hz_pestana_en(v, (int32_t)v->x + 20, (int32_t)v->y + 12) == 0) { fallo = "pila"; goto fin; }
                    her_refresh_all();
                    hz_columna_suelta(vi, cw, ch); vi = her_wid_visible(wid); v = &her_windows[vi];
                    if (v->col || !hz_mismo(v, x0, y0, w0, h0)) { fallo = "sacar de la pila (otro sitio)"; goto fin; }
                }
            }
            hz_deshacer_apunta(HZD_APARTAR, v);
            her_minimize_window(vi);
            if (her_wid_apartada(wid) < 0) { fallo = "NO SE APARTO"; goto fin; }
            hz_deshacer_hace();
            vi = her_wid_visible(wid);
            if (vi < 0 || !hz_mismo(&her_windows[vi], x0, y0, w0, h0)) { fallo = "Deshacer apartar"; goto fin; }
            her_minimize_window(vi);
            int mi = her_wid_apartada(wid);
            if (mi < 0) { fallo = "NO SE APARTO (2)"; goto fin; }
            hz_activa(wid);
            vi = her_wid_visible(wid);
            if (vi < 0) { fallo = "NO SE TRAJO"; goto fin; }
            her_refresh_all();
            hz_cierra_confirmada(wid);
            if (her_wid_viva(wid)) { fallo = "NO SE CERRO"; goto fin; }
        }
    fin:
        if (fallo) {                                         /* lo que quede abierto de esta aplicacion, fuera */
            for (int i = her_num_windows - 1; i >= 0; --i) if (her_windows[i].app == app && (!ayuda || her_windows[i].wid != ayuda)) { hz_cierra_confirmada(her_windows[i].wid); break; }
        }
        kheap_stats(&u1, &f1);
        delta = (int64_t)u1 - (int64_t)u0 - her_duenos_ajeno(app);   /* SOMA_542_PRUEBA_DUENOS */
        if (vuelta > 0 && delta < dmin) dmin = delta;            /* una fuga de verdad aparece en todas las vueltas (otros hilos tambien piden memoria) */
        thread_sleep(2);
        }
        if (dmin != INT64_MAX) delta = dmin;
        int fuga = !fallo && delta > 65536;
        if (fallo || fuga) malas++;
        hz_put(&p, "  "); hz_put(&p, gui_app_title((int)app)); hz_put(&p, ": ");
        if (fallo) { hz_put(&p, fallo); hz_put(&p, "  <- REVISAR\n"); }
        else {
            hz_put(&p, cabe ? "ok" : "ok (no cabe en una columna: se avisa)");
            hz_put(&p, " | memoria al cerrar "); if (delta < 0) { hz_put(&p, "-"); hz_num(&p, (uint32_t)(-delta)); } else { hz_put(&p, "+"); hz_num(&p, (uint32_t)delta); }
            hz_put(&p, fuga ? " B  <- NO VUELVE\n" : " B\n");
        }
    }
    if (ayuda && her_wid_viva(ayuda)) { hz_cierra_confirmada(ayuda); }
    hz_dh.tipo = 0;
    int hc = kheap_check();
    hz_put(&p, "  aplicaciones: "); hz_num(&p, (uint32_t)total); hz_put(&p, " | sin sitio en una columna: "); hz_num(&p, (uint32_t)nocabe);
    hz_put(&p, " | integridad del heap: "); hz_put(&p, hc == 0 ? "correcta\n" : "DANADA\n");
    hz_put(&p, (malas || hc) ? "RESULTADO: revisar las lineas marcadas\n" : "RESULTADO: correcto\n");
}

/* ===================================================================================================================
 * SOMA_480_HZ_PULIDO: pie de teclas. «^v» dibuja dos teclas con flecha.
 * =================================================================================================================== */
static int32_t hz_pie_tecla_w(const char *t) { if (t[0] == '^' && t[1] == 'v' && !t[2]) return 2 * 24 + 3; int32_t w = si_text_w(t, 11, 1) + 14; return w < 24 ? 24 : w; }
static void hz_pie_tecla(int32_t x, int32_t cy, const char *t)
{
    if (t[0] == '^' && t[1] == 'v' && !t[2]) {
        for (int k = 0; k < 2; ++k) {
            int32_t kx = x + k * 27;
            fb_fill_rrect_aa(kx, cy - 10, 24, 20, 4, 0xFF1A2440u); fb_stroke_rrect_aa(kx, cy - 10, 24, 20, 4, 0xFF52699Au);
            hz_flecha(kx + 12, cy - 3, k == 0, 0x00E8EEF8u);
        }
        return;
    }
    int32_t w = hz_pie_tecla_w(t);
    fb_fill_rrect_aa(x, cy - 10, w, 20, 4, 0xFF1A2440u);
    fb_stroke_rrect_aa(x, cy - 10, w, 20, 4, 0xFF52699Au);
    si_text_c(x, cy - 10, w, 19, t, 11, 0x00E8EEF8u, 1);
}
static void hz_pie(int32_t cx, int32_t cy, const struct hz_pie_it *it, int n)
{
    int32_t total = 0;
    for (int i = 0; i < n; ++i) total += hz_pie_tecla_w(it[i].tecla) + 6 + si_text_w(it[i].que, 12, 0) + (i + 1 < n ? 18 : 0);
    int32_t x = cx - total / 2;
    for (int i = 0; i < n; ++i) {
        hz_pie_tecla(x, cy, it[i].tecla); x += hz_pie_tecla_w(it[i].tecla) + 6;
        si_text(x, cy - 11, 22, it[i].que, 12, 0x008FA3C6u, 0); x += si_text_w(it[i].que, 12, 0) + 18;
    }
}

static uint32_t hz_barra_firma(const struct hz_barra_g *g, uint32_t W, uint32_t H, int32_t mx, int32_t my)
{
    uint32_t h = 2166136261u;
    h = hz_fnv(h, W); h = hz_fnv(h, H); h = hz_fnv(h, (uint32_t)g->fichas.w); h = hz_fnv(h, (uint32_t)g->soma_texto);
    if (hz_dentro(g->barra, mx, my)) { h = hz_fnv(h, (uint32_t)mx); h = hz_fnv(h, (uint32_t)my); } else h = hz_fnv(h, 0xFFFFFFFFu);
    struct hz_ficha f[HZ_FICHAS_MAX]; int n = hz_fichas_pila(f, hz_fichas(f, HZ_FICHAS_MAX));
    h = hz_fnv(h, (uint32_t)n);
    for (int i = 0; i < n; ++i) {
        h = hz_fnv(h, f[i].wid); h = hz_fnv(h, (uint32_t)(f[i].activa | (f[i].apartada << 1))); h = hz_fnv(h, (uint32_t)f[i].app);
        for (const char *t = f[i].nombre; *t; ++t) h = hz_fnv(h, (uint8_t)*t);
    }
    char hora[6]; hz_hora(hora); for (int i = 0; i < 5; ++i) h = hz_fnv(h, (uint8_t)hora[i]);
    h = hz_fnv(h, (uint32_t)hst.red);
    h = hz_fnv(h, (uint32_t)(hst.bateria * 4 + hst.carga));   /* SOMA_615_BATERIA */
    h = hz_fnv(h, perm_en_uso());                            /* SOMA_604_PERMISOS */
    h = hz_fnv(h, avisos_firma() * 131u + avisos_sin_leer()); /* SOMA_609_AVISOS */
    { uint32_t ms = 0; int st = scrcap_estado(&ms); h = hz_fnv(h, (uint32_t)st);   /* SOMA_614_CAPTURA_BARRA: con el raton encima, el rotulo dice el tiempo */
      if (st == SC_REC && hz_dentro(g->captura, mx, my)) h = hz_fnv(h, ms / 1000u); }
    h = hz_fnv(h, (uint32_t)hzp_abierto);                    /* SOMA_489_HZ_UNICO: el boton de SOMA se ve pulsado con el panel abierto */
    for (int p = 0; p < HZB_N; ++p) h = hz_fnv(h, (uint32_t)hzb_visible(p, g->barra.h));   /* SOMA_938_BARRA_ESCONDIDA */
    for (int i = 0; i < her_num_windows; ++i) if (her_windows[i].cajon) { h = hz_fnv(h, her_windows[i].x); h = hz_fnv(h, her_windows[i].w); h = hz_fnv(h, her_windows[i].y); }   /* SOMA_938: su banda */
    h = hz_fnv(h, (uint32_t)hz_tema_claro);                  /* SOMA_504_APARIENCIA: al cambiar de tema, la barra guardada ya no vale */
    for (const char *t = hz_fondo_spec; *t; ++t) h = hz_fnv(h, (uint8_t)*t);   /* SOMA_921_BARRA_FLOTANTE: entre las solapas se ve el fondo */
    int e = hz_soma_e(); h = hz_fnv(h, (uint32_t)e); h = hz_fnv(h, (uint32_t)(e == HZS_TRABAJA ? hz_soma_fase() : -1));
    return h ? h : 1u;
}

/* SOMA_949_MONTAJE_AGIL: la barra en un latido en el que nada mas ha cambiado. Encima de las ventanas, repintarla es recomponer su
 * franja de lado a lado (mas caro que pintar el video de Montaje) y se hacia 10 veces por segundo aunque dijera lo mismo: con la misma
 * firma solo se mueve el orbe, y basta con recomponer el boton de SOMA (o nada, si esta escondido) */
/* SOMA_1605_LATIDO_TRANSLUCIDO: tambien con las ventanas translucidas. Antes, con cualquier transparencia este latido recomponia el
 * escritorio ENTERO (hz_barra_repinta) treinta veces por segundo para mover el orbe: con cinco ventanas quietas, 27 ms por latido y el
 * 60 % de un nucleo en QEMU sin que nada cambiara. Recomponer por zona ya sabe de transparencia desde el 807 y el 808 (lo de la zona se
 * mezcla siempre al volcar), asi que aqui se usa igual que con las ventanas opacas. `escritorio zona orbe on|off` lo pone o lo quita
 * y `escritorio zona comprueba` compara ahora tambien la franja del boton (sin el orbe, que gira solo) con la de recomponer entero. */
static uint32_t hz_late_firma;
int hz_late_tr_on = 1;
uint32_t hz_late_stat[5];                                    /* latidos asi con transparencia, comprobados, distintos, puntos distintos, sin comparar */
static int hz_late_comp; static struct hz_rect hz_late_ex;   /* para her_refresh_zona: comparar tambien su zona, menos este hueco */
static void hz_barra_late(uint32_t W, uint32_t H)
{
    const int tr = settings_opacity() < 100;
    if (!hz_barra_sobre() || (tr && !hz_late_tr_on) || hz_tip_on || hz_tip_borra || hz_pv_abierta || hz_dh.tipo) { hz_late_firma = 0; hz_barra_repinta(W, H); return; }
    struct hz_barra_g g; hz_geom_actual(W, H, &g);
    uint32_t f = hz_barra_firma(&g, W, H, g_mouse_x_s, g_mouse_y_s);
    if (f != hz_late_firma) { hz_late_firma = f; hz_barra_repinta(W, H); return; }
    int32_t bh = hz_barra_alto(H), F = HZ_SOLAPA_F + 2, alto = bh + F;
    struct hz_rect b = hzb_base[HZB_SOMA];
    if (b.w <= 0 || hzb_visible(HZB_SOMA, bh) <= 0) return;
    if (tr) {                                                /* el hueco del orbe: sus orbitas (2r) y el aro del pulso, con margen */
        int32_t r, ox, oy; hz_soma_orbe_pos(&g.soma, &ox, &oy, &r);
        const int32_t m = (2 * r > r + 14 ? 2 * r : r + 14) + 4;
        hz_late_ex.x = ox - m; hz_late_ex.y = oy - m; hz_late_ex.w = 2 * m; hz_late_ex.h = 2 * m;
        hz_late_stat[0]++; hz_late_comp = 1;
    }
    const int hecho = her_refresh_zona(b.x - F, hz_barra_arriba ? 0 : (int32_t)H - alto, b.w + 2 * F, alto);
    hz_late_comp = 0;
    if (!hecho) hz_barra_repinta(W, H);
}

/* SOMA_480_HZ_PULIDO: con el raton sobre un elemento de la barra, una etiqueta encima dice que es y que hace */
static void hz_tip_dibuja(const struct hz_barra_g *g, int32_t mx, int32_t my, uint32_t W)
{
    const char *t = 0; struct hz_rect r = { 0, 0, 0, 0 }; char buf[96];
    int cajon = 0; for (int i = 0; i < her_num_windows; ++i) if (her_windows[i].cajon) cajon = 1;   /* SOMA_507_CAJONES: ni con un cajon abierto */
    if (!hz_en_barra(g, mx, my) || hz_modal_abierta || cajon) { if (hz_tip_on) { hz_tip_on = 0; hz_tip_borra = 1; } return; }   /* SOMA_503_CAJONES: con un menu abierto, sin rotulo */
    if (hz_dentro(g->soma, mx, my)) { t = "SOMA: abrir lo que necesites o preguntarle (tecla Windows) \302\267 clic derecho: parar"; r = g->soma; }   /* SOMA_489_HZ_UNICO */
    else if (hz_dentro(g->red, mx, my)) { t = hst.red == 3 ? "Red: conectada \302\267 clic: Ajustes" : (hst.red == 2 || hst.red == 4) ? "Red: enlace sin direcci\303\263n \302\267 clic: Ajustes" : "Red: sin conexi\303\263n \302\267 clic: Ajustes"; r = g->red; }
    else if (hz_dentro(g->hora, mx, my)) { t = "Calendario"; r = g->hora; }
    else if (hz_dentro(g->monitor, mx, my)) { t = "Monitor del sistema"; r = g->monitor; }   /* SOMA_568_BARRA_CAJONES */
    else if (g->bateria.w && hz_dentro(g->bateria, mx, my)) {                           /* SOMA_615_BATERIA */
        uint32_t q = 0; buf[0] = 0;
        soma_str_put(buf, sizeof buf, &q, "Bater\303\255" "a: "); soma_str_put_dec(buf, sizeof buf, &q, (uint32_t)hst.bateria); soma_str_put(buf, sizeof buf, &q, " %");
        soma_str_put(buf, sizeof buf, &q, hst.carga == 1 ? " \302\267 cargando" : hst.carga == 2 ? " \302\267 enchufado" : "");
        if (hst.minutos != 0xFFFFFFFFu && hst.minutos && hst.carga != 2) {
            soma_str_put(buf, sizeof buf, &q, hst.carga ? " \302\267 llena en " : " \302\267 quedan ");
            if (hst.minutos >= 60u) { soma_str_put_dec(buf, sizeof buf, &q, hst.minutos / 60u); soma_str_put(buf, sizeof buf, &q, " h "); }
            soma_str_put_dec(buf, sizeof buf, &q, hst.minutos % 60u); soma_str_put(buf, sizeof buf, &q, " min");
        }
        soma_str_put(buf, sizeof buf, &q, " \302\267 clic: energ\303\255" "a");
        t = buf; r = g->bateria; }
    else if (hz_dentro(g->captura, mx, my)) {                                            /* SOMA_614_CAPTURA_BARRA */
        uint32_t ms = 0, q = 0; int st = scrcap_estado(&ms); buf[0] = 0;
        if (st == SC_REC) { soma_str_put(buf, sizeof buf, &q, "Grabando la pantalla: "); soma_str_put_dec(buf, sizeof buf, &q, ms / 60000u); soma_str_put(buf, sizeof buf, &q, ":");
                            if ((ms / 1000u) % 60u < 10u) { soma_str_put(buf, sizeof buf, &q, "0"); }
                            soma_str_put_dec(buf, sizeof buf, &q, (ms / 1000u) % 60u); soma_str_put(buf, sizeof buf, &q, " \302\267 clic: parar"); }
        else if (st == SC_SAVING) soma_str_put(buf, sizeof buf, &q, "Guardando el v\303\255" "deo...");
        else soma_str_put(buf, sizeof buf, &q, "Captura: foto o v\303\255" "deo de la pantalla (ImprPant)");
        t = buf; r = g->captura; }
    else if (hz_dentro(g->avisos, mx, my)) {                                             /* SOMA_609_AVISOS */
        uint32_t n = avisos_sin_leer(), q = 0; buf[0] = 0;
        soma_str_put(buf, sizeof buf, &q, avisos_no_molestar() ? "Avisos (no molestar activado)" : "Avisos");
        if (n) { soma_str_put(buf, sizeof buf, &q, ": "); soma_str_put_dec(buf, sizeof buf, &q, n); soma_str_put(buf, sizeof buf, &q, n == 1 ? " sin leer" : " sin leer"); }
        t = buf; r = g->avisos; }
    else if (g->privacidad.w && hz_dentro(g->privacidad, mx, my)) {                     /* SOMA_604_PERMISOS */
        uint32_t u = perm_en_uso(); buf[0] = 0; uint32_t q = 0;
        soma_str_put(buf, sizeof buf, &q, "En uso: ");
        if (u & 1) soma_str_put(buf, sizeof buf, &q, "c\303\241mara ");
        if (u & 2) soma_str_put(buf, sizeof buf, &q, "micr\303\263" "fono ");
        if (u & 4) soma_str_put(buf, sizeof buf, &q, "grabaci\303\263n de pantalla ");
        soma_str_put(buf, sizeof buf, &q, "\302\267 clic: Privacidad"); t = buf; r = g->privacidad; }
    else if (hz_dentro(g->ayuda, mx, my)) { t = "Ayuda (F1)"; r = g->ayuda; }
    else if (hz_dentro(g->apagar, mx, my)) { t = "Apagar, reiniciar o bloquear"; r = g->apagar; }
    else if (hz_dentro(g->fichas, mx, my)) {
        struct hz_ficha f[HZ_FICHAS_MAX]; struct hz_rect rr[HZ_FICHAS_MAX], mas; int vis;
        int n = hz_fichas_geom(g, f, rr, &mas, &vis);
        if (hz_pv_abierta) { if (hz_tip_on) { hz_tip_on = 0; hz_tip_borra = 1; } return; }   /* SOMA_909: la vista previa ya lo dice */
        for (int i = 0; i < vis; ++i) if (hz_dentro(rr[i], mx, my) && f[i].nm >= 2) {   /* SOMA_909_BARRA_GRUPOS */
            uint32_t p = 0; buf[0] = 0; soma_str_put(buf, sizeof buf, &p, f[i].nombre); soma_str_put(buf, sizeof buf, &p, ": ");
            soma_str_put_dec(buf, sizeof buf, &p, (uint32_t)f[i].nm); soma_str_put(buf, sizeof buf, &p, f[i].activa ? " ventanas \302\267 clic: la siguiente" : " ventanas \302\267 clic: la \303\272ltima");
            t = buf; r = rr[i];
        }
        for (int i = 0; i < vis && !t; ++i) if (hz_dentro(rr[i], mx, my)) {
            uint32_t p = 0; for (const char *s = f[i].nombre; *s && p + 1 < sizeof buf; ++s) buf[p++] = *s;
            const char *k = f[i].activa ? " \302\267 delante" : f[i].apartada ? " \302\267 apartada: clic para traerla" : " \302\267 clic para ponerla delante";
            while (*k && p + 1 < sizeof buf) buf[p++] = *k++;
            buf[p] = 0; t = buf; r = rr[i];
        }
        if (!t && mas.w && hz_dentro(mas, mx, my)) { t = "Ver todo lo abierto"; r = mas; }
        if (!t && hz_dentro(hz_dock_r, mx, my)) { t = "Todo lo abierto (clic) \302\267 clic derecho en un icono: m\303\241s opciones"; r = hz_dock_r; r.x = mx - 10; r.w = 20; }   /* SOMA_921: fuera del dock, el fondo: nada */
        (void)n;
    }
    if (!t) { if (hz_tip_on) { hz_tip_on = 0; hz_tip_borra = 1; } return; }
    int32_t tw = si_text_w(t, 12, 0) + 20, th = 26;
    int32_t x = r.x + r.w / 2 - tw / 2; if (x < 4) x = 4; if (x + tw > (int32_t)W - 4) x = (int32_t)W - 4 - tw;
    int32_t y = hz_barra_arriba ? g->barra.y + g->barra.h + 6 : g->barra.y - th - 6;   /* SOMA_489_HZ_UNICO: del lado del escritorio */
    fb_fill_rrect_aa(x, y, tw, th, 7, 0xF0101828u);
    fb_stroke_rrect_aa(x, y, tw, th, 7, 0xFF3B5A8Cu);
    si_text(x + 10, y, th, t, 12, 0x00E8EEF8u, 0);
    fb_damage(x, y, tw + 1, th + 1);
    if (hz_tip_on && (hz_tip_x != x || hz_tip_w != tw)) hz_tip_borra = 1;   /* otra etiqueta en otro sitio: lo de debajo se repinta */
    hz_tip_on = 1; hz_tip_x = x; hz_tip_w = tw;
}


/* ===================================================================================================================
 * SOMA_673_PESTANAS: pestanas y paneles de la Terminal, con las pilas y las columnas de Horizonte (476/477).
 *   Ctrl+T          otra Terminal en pestana: en la columna de esta (si flota, las dos pasan a la columna izquierda)
 *   Ctrl+D          otra Terminal al lado: esta a un lado y la nueva al otro
 *   Ctrl+AvPag/RePag la pestana siguiente / anterior de la pila
 * La nueva empieza en la misma carpeta. «pestana», «nueva pestana», «divide» y «al lado» en la Terminal hacen lo mismo.
 * =================================================================================================================== */
static int term_nueva(int dividir)
{
    if (her_num_windows <= 0 || her_windows[her_num_windows - 1].app != APP_TERMINAL_SHELL) return 0;
    uint32_t W = fb_get_width(), H = fb_get_height();
    int vi = her_num_windows - 1;
    uint32_t wid = her_windows[vi].wid;
    int lado = her_windows[vi].col;
    if (!lado || (dividir && lado == 2)) {                                    /* flota: primero a la izquierda */
        if (!hz_columna_pon(vi, 1, W, H)) return -1;
        lado = 1;
    }
    int otro = dividir ? (lado == 1 ? 3 : 1) : lado;
    int antes = her_num_windows;
    her_open_app(APP_TERMINAL_SHELL, W, H);
    if (her_num_windows == antes) { clip_toast_ms("No caben m\303\241s ventanas: cierra alguna", 4000); hz_activa(wid); return -1; }
    if (!hz_columna_pon(her_num_windows - 1, otro, W, H)) return -1;
    hz_col_aplica(W, H);
    hz_dh.hasta = 0;                                                     /* sin «Has puesto en columna... Deshacer»: lo ha pedido */
    return 1;
}
/* la siguiente (o anterior) Terminal de la pila de la de delante */
static int term_pestana_otra(int paso)
{
    if (her_num_windows <= 0) return 0;
    struct her_win_node *v = &her_windows[her_num_windows - 1];
    if (!v->col || hz_pila_n(v->col) < 2) return 0;
    uint32_t wid[HER_MAX_WINDOWS]; struct hz_rect r[HER_MAX_WINDOWS];
    int n = hz_pestanas_geom(v, wid, r, HER_MAX_WINDOWS), k = 0;
    for (int i = 0; i < n; ++i) if (wid[i] == v->wid) k = i;
    hz_activa(wid[(k + paso + n) % n]); hz_sync_top();
    return 1;
}

/* ===================================================================================================================
 * SOMA_909_BARRA_GRUPOS: la vista previa de la barra. Con el raton quieto un momento (450 ms) sobre una ficha, encima de la barra
 * sale una tarjeta por cada ventana de esa ficha (todas las de un grupo; una sola si no lo es y tiene miniatura) con su miniatura y
 * su nombre; un clic en una la pone delante. Lo que cuesta:
 *   - las miniaturas son de 220x138 como mucho, en 16 huecos (2 MB si se llenan) que se reservan al usarlos;
 *   - se toma la de la ventana de delante, como mucho cada 1,5 s y solo si no hay nada encima (ni la etiqueta ni la propia vista
 *     previa): unas 120.000 lecturas de la pantalla, sin copiarla; y la de la que se aparta, justo antes de apartarla;
 *   - nada se dibuja mientras no se abre; al cerrarla, un repintado.
 * =================================================================================================================== */
#define HZ_MINI_W 220
#define HZ_MINI_H 138
#define HZ_MINI_N 16
#define HZ_PV_MS  450u
struct hz_mini { uint32_t wid; int32_t w, h; uint64_t t; uint32_t *px; };
static struct hz_mini hz_minis[HZ_MINI_N];
static struct hz_ficha hz_pv_f;                          /* la ficha de la que sale */
static struct hz_rect hz_pv_r;                           /* donde esta */
static int hz_pv_sobre = -1;                             /* la tarjeta bajo el raton */
static uint64_t hz_pv_t0;                                /* desde cuando esta el raton sobre la ficha */

static struct hz_mini *hz_mini_de(uint32_t wid)
{
    for (int i = 0; i < HZ_MINI_N; ++i) if (hz_minis[i].px && hz_minis[i].w && hz_minis[i].wid == wid) return &hz_minis[i];
    return 0;
}
static int hz_wid_existe(uint32_t wid) { return her_wid_visible(wid) >= 0 || her_wid_apartada(wid) >= 0; }
static void hz_mini_toma(int vi)
{
    if (vi < 0 || vi >= her_num_windows) return;
    const struct her_win_node *v = &her_windows[vi];
    if (v->cajon || v->w < 64 || v->h < 48) return;
    int32_t ow = HZ_MINI_W, oh = (int32_t)((int64_t)v->h * HZ_MINI_W / v->w);
    if (oh > HZ_MINI_H) { oh = HZ_MINI_H; ow = (int32_t)((int64_t)v->w * HZ_MINI_H / v->h); }
    if (ow < 16 || oh < 12) return;
    struct hz_mini *e = hz_mini_de(v->wid);
    if (!e) for (int i = 0; i < HZ_MINI_N && !e; ++i) if (!hz_minis[i].w || !hz_wid_existe(hz_minis[i].wid)) e = &hz_minis[i];   /* libre o de una cerrada */
    if (!e) { e = &hz_minis[0]; for (int i = 1; i < HZ_MINI_N; ++i) if (hz_minis[i].t < e->t) e = &hz_minis[i]; }               /* la mas vieja */
    if (!e->px) { e->px = (uint32_t *)kmalloc(HZ_MINI_W * HZ_MINI_H * 4); if (!e->px) return; }
    if (!fb_rect_mini((int32_t)v->x, (int32_t)v->y, (int32_t)v->w, (int32_t)v->h, e->px, ow, oh)) { if (e->wid == v->wid) e->w = 0; return; }
    e->wid = v->wid; e->w = ow; e->h = oh; e->t = timer_get_uptime_ms();
}
/* sin miniatura de la pantalla: de la copia que el escritorio guarda de su contenido (SOMA_216, gui_fotograma.c), si es de su tamano de
 * ahora; asi salen tambien las que estan tapadas o no han estado delante. Solo el contenido (sin el titulo) */
static void hz_mini_de_copia(const struct her_win_node *v)
{
    if (!v || hz_mini_de(v->wid)) return;
    struct her_bc *b = her_bc_find(v->app, v->term_slot, 0);
    if (!b || !b->px || b->w != v->w || b->h != v->h) return;
    int32_t sw = (int32_t)HER_CLI_W(v->w), sh = (int32_t)HER_CLI_H(v->h);
    if (sw < 64 || sh < 48 || (size_t)sw * (size_t)sh * 4u > b->cap) return;
    int32_t ow = HZ_MINI_W, oh = (int32_t)((int64_t)sh * HZ_MINI_W / sw);
    if (oh > HZ_MINI_H) { oh = HZ_MINI_H; ow = (int32_t)((int64_t)sw * HZ_MINI_H / sh); }
    struct hz_mini *e = 0;
    for (int i = 0; i < HZ_MINI_N && !e; ++i) if (!hz_minis[i].w || !hz_wid_existe(hz_minis[i].wid)) e = &hz_minis[i];
    if (!e) return;                                          /* llenas: no se quita ninguna de pantalla por una copia */
    if (!e->px) { e->px = (uint32_t *)kmalloc(HZ_MINI_W * HZ_MINI_H * 4); if (!e->px) return; }
    for (int32_t j = 0; j < oh; j++) {
        const uint32_t *f0 = b->px + (size_t)((int64_t)j * 2 * sh / (2 * oh)) * (size_t)sw, *f1 = b->px + (size_t)((int64_t)(j * 2 + 1) * sh / (2 * oh)) * (size_t)sw;
        for (int32_t i = 0; i < ow; i++) {
            int32_t x0 = (int32_t)((int64_t)i * 2 * sw / (2 * ow)), x1 = (int32_t)((int64_t)(i * 2 + 1) * sw / (2 * ow));
            uint32_t a = f0[x0], c = f0[x1], d = f1[x0], g = f1[x1];
            uint32_t rb = ((a & 0xFF00FFu) + (c & 0xFF00FFu) + (d & 0xFF00FFu) + (g & 0xFF00FFu) + 0x00020002u) >> 2 & 0xFF00FFu;
            uint32_t gg = ((a & 0x00FF00u) + (c & 0x00FF00u) + (d & 0x00FF00u) + (g & 0x00FF00u) + 0x00000200u) >> 2 & 0x00FF00u;
            e->px[j * ow + i] = rb | gg;
        }
    }
    e->wid = v->wid; e->w = ow; e->h = oh; e->t = 1;          /* vieja a proposito: la de pantalla la sustituye en cuanto se pueda */
}
static const struct her_win_node *hz_win_de(uint32_t wid)
{
    int vi = her_wid_visible(wid); if (vi >= 0) return &her_windows[vi];
    int mi = her_wid_apartada(wid); if (mi >= 0) return &her_minimized[mi];
    return 0;
}
static int hz_pv_n(void) { int n = hz_pv_f.nm > HZ_GRUPO_MAX ? HZ_GRUPO_MAX : hz_pv_f.nm; return n < 1 ? 1 : n; }
#define HZ_PV_CW (HZ_MINI_W + 16)
#define HZ_PV_CH (HZ_MINI_H + 16 + 24)
/* SOMA_924_INSTANCIAS: al final, una tarjeta estrecha «Nueva ventana» en las aplicaciones que pueden tener varias (Terminal, Bloc,
 * Imagenes, PDF, Archivos, Paint, Programar). Mas estrecha que una tarjeta: las cuentas de cuantas tarjetas caben no cambian */
#define HZ_PV_NW 104
static int hz_pv_nueva(void) { return her_multi_app(hz_pv_f.app) && her_num_windows < HER_MAX_WINDOWS; }
static struct hz_rect hz_pv_nueva_r(void)
{
    int n = (hz_pv_r.w - 8) / (HZ_PV_CW + 8);
    struct hz_rect c = { hz_pv_r.x + 8 + n * (HZ_PV_CW + 8), hz_pv_r.y + 8, HZ_PV_NW, HZ_PV_CH };
    if (!hz_pv_nueva()) c.w = 0;
    return c;
}
/* donde va (centrada en la ficha, del lado del escritorio) y cuantas tarjetas caben */
static int hz_pv_geom(const struct hz_rect *ficha, uint32_t W, uint32_t H, struct hz_rect *out)
{
    struct hz_barra_g g; hz_geom_actual(W, H, &g);
    int n = hz_pv_n(), cabe = ((int32_t)W - 24) / (HZ_PV_CW + 8); if (cabe < 1) cabe = 1; if (n > cabe) n = cabe;
    int32_t w = n * (HZ_PV_CW + 8) + 8 + (hz_pv_nueva() ? HZ_PV_NW + 8 : 0), h = HZ_PV_CH + 16;   /* SOMA_924 */
    if (w > (int32_t)W - 16 && n > 1) { --n; w -= HZ_PV_CW + 8; }
    int32_t x = ficha->x + ficha->w / 2 - w / 2; if (x < 8) x = 8; if (x + w > (int32_t)W - 8) x = (int32_t)W - 8 - w;
    int32_t y = hz_barra_arriba ? g.barra.y + g.barra.h + 6 : g.barra.y - h - 6;
    out->x = x; out->y = y; out->w = w; out->h = h;
    return n;
}
static struct hz_rect hz_pv_carta(int k) { struct hz_rect c = { hz_pv_r.x + 8 + k * (HZ_PV_CW + 8), hz_pv_r.y + 8, HZ_PV_CW, HZ_PV_CH }; return c; }
static void hz_previa_dibuja(uint32_t W, uint32_t H)
{
    (void)W; (void)H;
    if (!hz_pv_abierta) return;
    struct hz_rect R = hz_pv_r;
    fb_fill_rrect_aa(R.x, R.y, R.w, R.h, 12, 0xF00E1626u);
    fb_stroke_rrect_aa(R.x, R.y, R.w, R.h, 12, 0xFF2F4670u);
    int n = (R.w - 8) / (HZ_PV_CW + 8);
    for (int k = 0; k < n; ++k) {
        uint32_t wid = hz_pv_f.nm >= 2 ? hz_pv_f.mw[k] : hz_pv_f.wid;
        const struct her_win_node *v = hz_win_de(wid);
        struct hz_rect c = hz_pv_carta(k);
        int del = her_num_windows > 0 && her_windows[her_num_windows - 1].wid == wid;
        fb_fill_rrect_aa(c.x, c.y, c.w, c.h, 9, k == hz_pv_sobre ? 0xFF1F2C4Du : 0xFF141D31u);
        if (del) fb_stroke_rrect_aa(c.x, c.y, c.w, c.h, 9, 0xFF7FB2FFu);
        int32_t ix = c.x + 8, iy = c.y + 8;
        const struct hz_mini *m = hz_mini_de(wid);
        if (m) fb_blit(ix + (HZ_MINI_W - m->w) / 2, iy + (HZ_MINI_H - m->h) / 2, m->px, m->w, m->h, m->w);
        else {                                               /* sin miniatura (no ha estado delante desde que se abrio): su icono */
            fb_fill_rrect_aa(ix, iy, HZ_MINI_W, HZ_MINI_H, 6, 0xFF0B1122u);
            if (v && !hz_icono_app(v->app, ix + HZ_MINI_W / 2, iy + HZ_MINI_H / 2, 40, 256u)) si_text_c(ix, iy, HZ_MINI_W, HZ_MINI_H, "sin vista previa", 12, 0x007F8DAAu, 0);
        }
        char nombre[64]; nombre[0] = 0;
        if (v) her_win_nombre(v, nombre, sizeof nombre);
        int apartada = her_wid_apartada(wid) >= 0;
        si_text_fit(c.x + 10, iy + HZ_MINI_H + 4, 22, nombre, c.w - 20 - (apartada ? 70 : 0), 12, del ? 0x00FFFFFFu : 0x00C9D4E8u, del);
        if (apartada) si_text(c.x + c.w - 74, iy + HZ_MINI_H + 4, 22, "apartada", 11, 0x007F8DAAu, 0);
    }
    struct hz_rect nv = hz_pv_nueva_r();                     /* SOMA_924_INSTANCIAS: «Nueva ventana» */
    if (nv.w) {
        int s = hz_pv_sobre == n;
        fb_fill_rrect_aa(nv.x, nv.y, nv.w, nv.h, 9, s ? 0xFF1F2C4Du : 0xFF141D31u);
        fb_stroke_rrect_aa(nv.x, nv.y, nv.w, nv.h, 9, s ? 0xFF7FB2FFu : 0xFF2F4670u);
        int32_t cx = nv.x + nv.w / 2, cy = nv.y + 8 + HZ_MINI_H / 2;
        fb_stroke_rrect_aa(cx - 22, cy - 22, 44, 44, 22, s ? 0xFF9CC3FFu : 0xFF5A7BB0u);
        fb_fill_rect(cx - 10, cy - 1, 20, 3, s ? 0xFFFFFFFFu : 0xFFC9D4E8u);
        fb_fill_rect(cx - 1, cy - 10, 3, 20, s ? 0xFFFFFFFFu : 0xFFC9D4E8u);
        si_text_c(nv.x, nv.y + 8 + HZ_MINI_H + 4, nv.w, 22, "Nueva", 12, s ? 0x00FFFFFFu : 0x00C9D4E8u, s);
    }
    fb_damage(R.x, R.y, R.w + 1, R.h + 1);
}
static void hz_previa_cierra(void)
{
    if (!hz_pv_abierta) return;
    hz_pv_abierta = 0; hz_pv_sobre = -1;
    her_refresh_all();
}
static int hz_previa_clic(int32_t mx, int32_t my)
{
    if (!hz_pv_abierta || !hz_dentro(hz_pv_r, mx, my)) return 0;
    int n = (hz_pv_r.w - 8) / (HZ_PV_CW + 8);
    for (int k = 0; k < n; ++k) if (hz_dentro(hz_pv_carta(k), mx, my)) {
        uint32_t wid = hz_pv_f.nm >= 2 ? hz_pv_f.mw[k] : hz_pv_f.wid;
        hz_previa_cierra(); hz_pv_bloq = 1;
        if (hz_wid_existe(wid)) hz_activa_fx(wid);
        return 1;
    }
    struct hz_rect nv = hz_pv_nueva_r();                     /* SOMA_924_INSTANCIAS: otra ventana de la misma aplicacion */
    if (nv.w && hz_dentro(nv, mx, my)) {
        enum app_mode app = hz_pv_f.app;
        hz_previa_cierra(); hz_pv_bloq = 1;
        uint32_t W = fb_get_width(), H = fb_get_height();
        if (app == APP_FILE_MANAGER) her_open_app_path(APP_FILE_MANAGER, "/usuario", W, H); else her_open_app(app, W, H);
        her_refresh_all();
        return 1;
    }
    return 1;                                                /* en el marco: nada, pero no pasa a lo de debajo */
}
/* cada vuelta del bucle (100 ms): la miniatura de la de delante, y abrir, cambiar o cerrar la vista previa. 1 = hay que volcar */
static int hz_previa_tick(uint32_t W, uint32_t H)
{
    uint64_t now = timer_get_uptime_ms();
    int cajon = 0; for (int i = 0; i < her_num_windows; ++i) if (her_windows[i].cajon) cajon = 1;
    int quieto = !gui_bloqueo_activo && !gui_pp_activo && !hz_modal_abierta && !her_dragging && !her_resizing && !cajon && !hzp_abierto && W >= 320u && H >= 240u;
    if (!quieto) { if (hz_pv_abierta) { hz_previa_cierra(); return 1; } return 0; }
    {   static uint64_t ult_limpia;                          /* las de ventanas cerradas se sueltan (cada 2 s) */
        if (now - ult_limpia > 2000u) {
            ult_limpia = now;
            for (int i = 0; i < HZ_MINI_N; ++i) if (hz_minis[i].px && (!hz_minis[i].w || !hz_wid_existe(hz_minis[i].wid))) { kfree(hz_minis[i].px); hz_minis[i].px = 0; hz_minis[i].w = 0; }
        }
    }
    if (!hz_pv_abierta && !hz_tip_on && her_num_windows > 0) {   /* la de delante, sin nada encima */
        int vi = her_num_windows - 1; const struct hz_mini *m = hz_mini_de(her_windows[vi].wid);
        if (!m || now - m->t > 1500u) hz_mini_toma(vi);
    }
    if (!hz_agrupar_previa) { if (hz_pv_abierta) { hz_previa_cierra(); return 1; } return 0; }
    int32_t mx = g_mouse_x_s, my = g_mouse_y_s;
    if (hz_pv_abierta && hz_dentro(hz_pv_r, mx, my)) {        /* dentro: solo cambia la tarjeta senalada */
        int n = (hz_pv_r.w - 8) / (HZ_PV_CW + 8), s = -1;
        for (int k = 0; k < n; ++k) if (hz_dentro(hz_pv_carta(k), mx, my)) s = k;
        { struct hz_rect nv = hz_pv_nueva_r(); if (nv.w && hz_dentro(nv, mx, my)) s = n; }   /* SOMA_924: «Nueva ventana» */
        if (s != hz_pv_sobre) { hz_pv_sobre = s; hz_barra_repinta(W, H); return 1; }   /* SOMA_938 */
        return 0;
    }
    struct hz_barra_g g; hz_geom_actual(W, H, &g);
    struct hz_ficha f[HZ_FICHAS_MAX]; struct hz_rect r[HZ_FICHAS_MAX], mas; int vis = 0, sobre = -1;
    if (hz_dentro(g.fichas, mx, my)) { hz_fichas_geom(&g, f, r, &mas, &vis); for (int i = 0; i < vis; ++i) if (hz_dentro(r[i], mx, my)) sobre = i; }
    /* entre la ficha y la vista previa hay un hueco de 6 px: no se cierra al cruzarlo */
    if (sobre < 0 && hz_pv_abierta) {
        int32_t y0 = hz_pv_r.y < g.barra.y ? hz_pv_r.y : g.barra.y, y1 = hz_pv_r.y < g.barra.y ? g.barra.y + g.barra.h : hz_pv_r.y + hz_pv_r.h;
        if (mx >= hz_pv_r.x && mx < hz_pv_r.x + hz_pv_r.w && my >= y0 && my < y1) return 0;
    }
    if (sobre < 0) { hz_pv_cand = 0; hz_pv_cand_app = -1; hz_pv_bloq = 0; if (hz_pv_abierta) { hz_previa_cierra(); return 1; } return 0; }
    struct hz_ficha *fi = &f[sobre];
    if (fi->nm < 2) hz_mini_de_copia(hz_win_de(fi->wid));
    int ha_lugar = fi->nm >= 2 || hz_mini_de(fi->wid) != 0 || her_multi_app(fi->app);   /* un grupo, una sola con miniatura o (SOMA_924) una que puede abrir otra */
    if ((int)fi->app != hz_pv_cand_app || (fi->nm < 2 && fi->wid != hz_pv_cand)) { hz_pv_cand = fi->wid; hz_pv_cand_app = (int)fi->app; hz_pv_t0 = now; hz_pv_bloq = 0; }
    if (hz_pv_bloq) return 0;                                 /* recien pulsada: no vuelve a salir hasta que el raton se vaya */
    if (!ha_lugar) { if (hz_pv_abierta) { hz_previa_cierra(); return 1; } return 0; }
    if (hz_pv_abierta && hz_pv_f.wid == fi->wid && hz_pv_f.nm == fi->nm) return 0;   /* la misma */
    if (!hz_pv_abierta && now - hz_pv_t0 < HZ_PV_MS) return 0;
    int cambia = hz_pv_abierta;
    hz_pv_f = *fi; hz_pv_sobre = -1;
    for (int k = 0; k < hz_pv_n(); ++k) hz_mini_de_copia(hz_win_de(hz_pv_f.nm >= 2 ? hz_pv_f.mw[k] : hz_pv_f.wid));   /* las que faltan */
    (void)hz_pv_geom(&r[sobre], W, H, &hz_pv_r);
    hz_pv_abierta = 1;
    if (hz_tip_on) { hz_tip_on = 0; }
    (void)cambia; her_refresh_all();                         /* lo de debajo (la otra o la etiqueta), y la vista previa encima (va con la barra) */
    return 1;
}

/* SOMA_909_BARRA_GRUPOS: para 'escritorio ventanas' (y las pruebas): las fichas de la barra, con sus grupos y donde estan, y la vista previa */
static void hz_lista_barra(uint32_t *p)
{
    uint32_t W = fb_get_width(), H = fb_get_height();
    if (W < 320u || H < 240u) return;
    struct hz_barra_g g; hz_geom_actual(W, H, &g);
    struct hz_ficha f[HZ_FICHAS_MAX]; struct hz_rect r[HZ_FICHAS_MAX], mas; int vis = 0;
    int n = hz_fichas_geom(&g, f, r, &mas, &vis);
    hz_put(p, "Barra: "); hz_num(p, (uint32_t)n); hz_put(p, n == 1 ? " ficha" : " fichas"); hz_put(p, hz_agrupar ? " (agrupadas por aplicacion)\n" : "\n");
    for (int i = 0; i < vis; ++i) {
        hz_put(p, "  ficha "); hz_put(p, f[i].nombre);
        if (f[i].nm >= 2) { hz_put(p, " x"); hz_num(p, (uint32_t)f[i].nm); }
        hz_put(p, " ("); hz_num(p, (uint32_t)r[i].x); hz_put(p, ","); hz_num(p, (uint32_t)r[i].y); hz_put(p, " "); hz_num(p, (uint32_t)r[i].w); hz_put(p, "x"); hz_num(p, (uint32_t)r[i].h); hz_put(p, ")");
        if (f[i].activa) hz_put(p, " activa");
        if (f[i].apartada) hz_put(p, " apartada");
        hz_put(p, "\n");
    }
    int nm = 0; for (int i = 0; i < HZ_MINI_N; ++i) if (hz_minis[i].px && hz_minis[i].w) ++nm;
    hz_put(p, "  vista previa: ");
    if (hz_pv_abierta) {
        int k = (hz_pv_r.w - 8) / (HZ_PV_CW + 8), con = 0;
        for (int j = 0; j < k; ++j) if (hz_mini_de(hz_pv_f.nm >= 2 ? hz_pv_f.mw[j] : hz_pv_f.wid)) ++con;
        hz_put(p, "abierta sobre "); hz_put(p, hz_pv_f.nombre); hz_put(p, ", "); hz_num(p, (uint32_t)k); hz_put(p, " tarjetas ("); hz_num(p, (uint32_t)con); hz_put(p, " con miniatura)");
    } else hz_put(p, hz_agrupar_previa ? "cerrada" : "apagada");
    hz_put(p, "; miniaturas guardadas: "); hz_num(p, (uint32_t)nm); hz_put(p, "\n");
}
