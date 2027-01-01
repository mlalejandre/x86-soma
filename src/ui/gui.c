// SOMA_234_GUI_PARTIDO: marcas de parches anteriores cuyo codigo esta ahora en los archivos por temas. Los scripts de parche
// buscan su marca en este archivo para saber si ya estan aplicados; se conservan aqui para que la sigan encontrando:
//   /*PL12_CHROME_TITLE*/ | /*PL12_NOTIFY_CLOSE*/ | /*PL12_OFX_COL*/ | /*PL12_RENDER_BODY*/ | /*PL12_SOMA_WIN_IMPL*/
//   /*PL12_VORTEX_COL*/ | PARCHE 030 | PARCHE 086 | PARCHE 097 | PARCHE 120 | SOMA ASYNC MATERIALIZE PATCH v4
//   SOMA BLACK HOLE REALISM PATCH v1 | SOMA ORBITAL CALM PATCH v3 | SOMA TEXT ABSORPTION PATCH v5 | SOMA_153B_CINTAS
//   SOMA_153_ORBE_OCULTO | SOMA_154 | SOMA_157_T480S | SOMA_158_T480S | SOMA_162_T480S | SOMA_175C5 | SOMA_176A
//   SOMA_177B | SOMA_184 | SOMA_202_QEMU_LIGERO_V2 | SOMA_207_CAPA | SOMA_208_ESCRITORIO | SOMA_209 | SOMA_209_ECO
//   SOMA_213_PDF | SOMA_214 | SOMA_214_ARCHIVOS | SOMA_215_PAINT | SOMA_217_STUDIO | SOMA_218_CUADRICULA
//   SOMA_226_SISTEMA | SOMA_APP_SURF_H | SOMA_APP_SURF_W | SOMA_LAYER_CACHE | SOMA_ORB_FX_PATCH | SOMA_ORB_OCCLUSION
//   SOMA_ORB_RIB_HALF | SOMA_PARCHE_012_RENDER | SOMA_VECTOR_CELL_PATCH | SOMA_WEB_FLUIDO
/* SOMA_PARCHE_V2_GUI */
/* SOMA FIX CMD_VSOMA DUP v3 */
/* SOMA GLOBAL AGENT SHELL PATCH v2 */
#include "gui.h"
#include "fb.h"
#include "accesib.h"   /* SOMA_601_ACCESIBILIDAD */
#include "permisos.h"  /* SOMA_604_PERMISOS */
#include "net.h"
#include "netif.h" /* SOMA_201_GADGET_ESTADO */
#include "sysdisk.h"
#include "smp.h"
#ifdef __x86_64__
#include "acpi_sys.h"
#include "hda.h" /* SOMA_201_GADGET_ESTADO */
#endif
#include "gui_font.h"
#include "icons/icons.h"
#include "mouse.h"
#include "browser.h"
#include "imgview.h"
#include "fm.h"
#include "notepad.h"
#include "memview.h"
#include "chat.h"                 /* SOMA_285_CHAT */
#include "layout.h"
#include "paint.h"
#include "codeedit.h"                               /* SOMA_219_AVISO */
#include "media.h"
#include "youtube.h"                                /* SOMA_250_YOUTUBE */
#include "term_ui.h"
#include "clipboard.h"   /* SOMA_PARCHE_PORTAPAPELES */
#include "web_font.h"    /* SOMA_PARCHE_028_UI: texto proporcional suavizado en las barras de titulo */
#include "coder_app.h"
#include "console.h"
#include "idt.h"
#include "thread.h"
#include "mutex.h"                                  /* SOMA_221_RESCATE */
#include "arch.h"
#include "agent.h"
#include "shell.h"
#include "terminal_core.h"   /* SOMA_647_TERMINAL */
#include "rtc.h"
#include "fs.h"
#include "mem.h"
#include "pmm.h"          /* SOMA_157: RAM real en el banner del terminal */
#ifdef __x86_64__
#include "apic.h"         /* SOMA_158: reloj real en el banner */
#endif
#include "settings.h"
#include "pdfview.h"   /* PARCHE 088 */
#include "acct.h"      /* PARCHE 089 */
#include "sysmon.h"                                /* PARCHE 085 */
#include "discos_gui.h"                            /* SOMA_331_DISCOS */
#include "noticias_gui.h"                          /* SOMA_337_NOTICIAS */
#include "noticias_rss.h"
#include "agentes_gui.h"                           /* SOMA_338_AGENTES */
#include "agentes_reg.h"
#include "hora.h"                                  /* SOMA_332_HORA */
#include "agenda_gui.h"                            /* SOMA_272_AGENDA */
#include "contactos_gui.h"                         /* SOMA_357_CONTACTOS */
#include "hoja_gui.h"                              /* SOMA_359_HOJA_VENTANA */
#include "doc_gui.h"                               /* SOMA_368_DOCUMENTOS */
#include "ssh_app.h"                               /* SOMA_370_SSH */
#include "vpn_app.h"                               /* SOMA_371_VPN */
#include "calc_app.h"                              /* SOMA_373_MATEMATICO */
#include "gestor_app.h"                            /* SOMA_733_GESTOR_DESCARGAS */
#include "m3d_gui.h"                               /* SOMA_813_MODELADO_3D */
#include "pc_app.h"   /* SOMA_1203_PC_VENTANA: SOMA PC */
#include "mac_app.h"   /* SOMA_1224_MAC_VENTANA: SOMA MAC */
#include "obs_gui.h"   /* SOMA_1065_OBS_APP: el Observatorio */
#include "neo_est.h"   /* SOMA_1411_NEOGEO_ESTUDIO: Crear juegos */
static int g_neoest_delante;                                               /* SOMA_1411_NEOGEO_ESTUDIO: el estudio estaba delante en la vuelta anterior */
#include "minero_gui.h"                            /* SOMA_415_MINERO */
#include "md_app.h"                                /* SOMA_372_MEGADRIVE */
#include "doc.h"
#include "red_gui.h"                               /* SOMA_437_RED */
#include "wiki_gui.h"                              /* SOMA_438_WIKIPEDIA */
#include "partitura_gui.h"                         /* SOMA_451_PARTITURAS */
#include "arc_gui.h"                               /* SOMA_460_COMPRESOR */
#include "montaje_gui.h"                           /* SOMA_624_MONTAJE_APP */
#include "pres_gui.h"                              /* SOMA_633_PRES_VENTANA */
#include "pres_completa.h"                         /* SOMA_634_PRES_PRESENTAR */
#include "hoja.h"
#include "contactos.h"
#include "correo.h"                                /* SOMA_295_CORREO */
#include "recorder.h"                               /* SOMA_177_T480S */
#include "camapp.h"                                /* SOMA_178_T480S */
#include "capapp.h"                                /* SOMA_179_T480S */
#include "scrcap.h"
#include "emoji.h"            /* SOMA_620_EMOJI */
#include "camera.h"
#include "micrec.h"
#if defined(__x86_64__)
#include "voz_sys.h"      /* SOMA_244_VOZ */
#include "usermode.h"
#endif
#include "sysicon.h"                                /* SOMA_218_ENERGIA */
#include "soma_str.h"
/* SOMA_221_RESCATE: el escritorio sabe en todo momento a quien da paso (el mismo dueno que usa el Monitor para contar la CPU) y
 * cuanto tiempo de procesador lleva esa llamada; lo usan el rescate de aplicaciones colgadas o averiadas (mas abajo). */
static volatile uint8_t her_guard_owner = ACCT_DESKTOP;
static volatile uint32_t her_guard_ticks;
static inline uint8_t her_acct(uint8_t o) { her_guard_owner = o; her_guard_ticks = 0; return acct_set_owner(o); }
#define acct_set_owner(o) her_acct(o)
#if defined(__x86_64__)
extern volatile int gui_rescue_inject;
#endif

enum app_mode {
    APP_DESKTOP = 0,
    APP_AGENT_CHAT,
    APP_TERMINAL_SHELL,
    APP_WEB_BROWSER,
    APP_IMAGE_VIEWER,
    APP_FILE_MANAGER,
    APP_NOTEPAD,
    APP_AGENT_MEMORY,
    APP_LAYOUT,
        APP_AGENTS,
    APP_PAINT,
    APP_CODER_APP,
    APP_MEDIA,
    APP_SOMA_APP, /*PL12_APP_MODE*/
    APP_SETTINGS,  /* PARCHE 085: Ajustes */
    APP_PDF,       /* PARCHE 088: lector de PDF */
    APP_SYSMON,    /* PARCHE 089: monitor del sistema */
    APP_RECORDER,  /* SOMA_177_T480S: grabadora */
    APP_CAMERA,    /* SOMA_178_T480S: camara web */
    APP_CAPTURE,   /* SOMA_179_T480S: captura de pantalla y audio interno */
    APP_YOUTUBE,   /* SOMA_250_YOUTUBE: videos de YouTube (busqueda y reproduccion en directo) */
    APP_AGENDA,    /* SOMA_272_AGENDA: calendario */
    APP_CORREO,    /* SOMA_295_CORREO: correo electronico (IMAP/SMTP) con IA */
    APP_DISCOS,    /* SOMA_331_DISCOS: discos, particiones, formato e imagenes */
    APP_NOTICIAS,  /* SOMA_337_NOTICIAS: noticias por categorias, con resumen de la IA */
    APP_CONTACTOS, /* SOMA_357_CONTACTOS: libreta de contactos (fotos y voz) */
    APP_HOJA,      /* SOMA_359_HOJA_VENTANA: hoja de calculo */
    APP_DOCUMENTO, /* SOMA_368_DOCUMENTOS: procesador de textos */
    APP_SSH,       /* SOMA_370_SSH: terminal SSH con los equipos de la red */
    APP_VPN,       /* SOMA_371_VPN: VPN WireGuard */
    APP_MEGADRIVE, /* SOMA_372_MEGADRIVE: emulador de Mega Drive */
    APP_CALCULADORA, /* SOMA_373_MATEMATICO: la calculadora (el motor matematico del sistema) */
    APP_PRIMEROS     /* SOMA_406_ASISTENTE: no es una ventana: abre el asistente de primeros pasos (gui_primeros.c) */
    , APP_MINERO     /* SOMA_415_MINERO: El Minero (rescatar archivos de los discos del equipo) */
    , APP_RED        /* SOMA_437_RED: mapa de la red local */
    , APP_WIKI       /* SOMA_438_WIKIPEDIA: la Wikipedia sin conexion */
    , APP_PARTITURA  /* SOMA_451_PARTITURAS: editor de partituras con sintetizador */
    , APP_COMPRESOR  /* SOMA_460_COMPRESOR: comprimir y descomprimir (ZIP, TAR, GZ, TAR.GZ) */
    , APP_MONTAJE    /* SOMA_624_MONTAJE_APP: el editor de video */
    , APP_PRESENTA   /* SOMA_633_PRES_VENTANA: Presentaciones (como PowerPoint) */
    , APP_DESCARGAS  /* SOMA_733_GESTOR_DESCARGAS: el Gestor de descargas */
    , APP_MODELADO   /* SOMA_813_MODELADO_3D: modelado 3D (como Blender, sencillo) con IA */
    , APP_OBSERVATORIO   /* SOMA_1065_OBS_APP: el Observatorio */
    , APP_SOMAPC   /* SOMA_1203_PC_VENTANA: SOMA PC */
    , APP_SOMAMAC   /* SOMA_1224_MAC_VENTANA: SOMA MAC */
    , APP_NEOEST    /* SOMA_1411_NEOGEO_ESTUDIO: Crear juegos (de Neo Geo) */
};

static enum app_mode current_app = APP_DESKTOP;
/* SOMA_359_HOJA_VENTANA: aplicaciones que atienden Esc con su propia tecla (cerrar un dialogo, cancelar una edicion y, sin nada abierto,
 * cerrar la ventana). Antes Esc pasaba por el bloque general y sacaba del escritorio al modo texto. */
static int her_esc_propio(enum app_mode a)
{
    if (a == APP_MINERO) return 1;   /* SOMA_415_MINERO: Esc quita lo elegido y los avisos; sin nada, cierra */
    if (a == APP_PARTITURA) return 1;   /* SOMA_451_PARTITURAS: Esc cierra menus y barras, para la reproduccion o quita lo elegido */
    if (a == APP_COMPRESOR) return 1;   /* SOMA_460_COMPRESOR: Esc cierra el dialogo, cancela, quita lo elegido o sube; si no, cierra */
    if (a == APP_MONTAJE) return 1;     /* SOMA_624_MONTAJE_APP: Esc cierra el dialogo o quita lo elegido; si no, cierra */
    if (a == APP_PRESENTA) return 1;    /* SOMA_633_PRES_VENTANA: Esc deja de escribir, cierra el dialogo o quita lo elegido */
    if (a == APP_DESCARGAS) return 1;   /* SOMA_733_GESTOR_DESCARGAS: Esc deja el campo; si no, cierra */
    if (a == APP_MODELADO) return 1;    /* SOMA_813_MODELADO_3D: Esc deja de escribir o quita la pieza elegida; si no, cierra */
    if (a == APP_OBSERVATORIO) return 1;   /* SOMA_1065_OBS_APP: el Observatorio */
    if (a == APP_SOMAPC) return 1;   /* SOMA_1203_PC_VENTANA: SOMA PC */
    if (a == APP_SOMAMAC) return 1;   /* SOMA_1224_MAC_VENTANA: SOMA MAC */
    if (a == APP_NEOEST) return 1;   /* SOMA_1411_NEOGEO_ESTUDIO: Crear juegos */
    return a == APP_AGENTS || a == APP_CAPTURE || a == APP_CAMERA || a == APP_RECORDER || a == APP_AGENDA || a == APP_SYSMON ||
           a == APP_DISCOS || a == APP_CONTACTOS || a == APP_NOTICIAS || a == APP_HOJA || a == APP_DOCUMENTO || a == APP_SSH || a == APP_VPN || a == APP_MEGADRIVE || a == APP_CALCULADORA;   /* SOMA_368_DOCUMENTOS; SOMA_370_SSH; SOMA_371_VPN; SOMA_372_MEGADRIVE || a == APP_RED || a == APP_WIKI; SOMA_373_MATEMATICO */
}
static enum app_mode g_pending_app = APP_DESKTOP;   /* SOMA_PARCHE_023_MEDIA: app que debe abrirse al arrancar la GUI (orden de shell previa a ella) */

/* SOMA MULTI-WINDOW STACKING ARCHITECTURE */
#define HER_MAX_WINDOWS 24   /* SOMA_805_VENTANAS_DE_SOBRA: antes 10 (con pestanas en pila se llegaba pronto, y la 11 no se abria sin decir nada) */

struct her_win_node {
    enum app_mode app;
    uint32_t x, y, w, h;
    int dragging;
    int resizing;
    int resize_edge;
    int32_t drag_ox, drag_oy;
    int term_slot; /* SOMA_203_INSTANCIAS: 0 si no es terminal */
    uint32_t wid;  /* SOMA_470_HZ_IDENT: numero fijo de la ventana (se da al abrirla, viaja al apartarla y traerla, no se reutiliza) */
    uint8_t max;   /* SOMA_473_HZ_VENTANAS: 1 = maximizada (ocupa el area util); rx..rh, donde estaba antes */
    int32_t rx, ry, rw, rh;
    uint8_t col;   /* SOMA_476_HZ_COLUMNAS: 0 flotante; 1..3 columna (1 izquierda, la ultima derecha); rx..rh, donde estaba antes */
    uint8_t cajon; /* SOMA_507_CAJONES: 1 = cajon que sale de la barra (Ajustes desde la red, Calendario desde el reloj) */
};
static uint32_t her_wid_next;   /* SOMA_470_HZ_IDENT */
#include "horizonte_geom.h"     /* SOMA_471_HZ_BARRA */
#include "arranque.h"           /* SOMA_492_ARRANQUE: el modo a prueba de fallos se ve en la barra */
/* SOMA_489_HZ_UNICO: SOMA Horizonte es el escritorio (barra arriba o abajo, ventanas en el area util, SOMA en el panel lateral). El
 * escritorio clasico (orbe de agujero negro, iconos en orbita, orbe al frente) y el orbe minimo de fondo se han quitado; SOMA_491_LIMPIEZA:
 * y tambien lo que quedaba de su codigo. */
static int hzp_abierto;          /* SOMA_484_HZ_PANEL: el panel esta a la vista (gui_panel.c) */
static int32_t hzp_w;            /* ancho del panel abierto (SOMA_498_MOVIMIENTO: aqui, para que el destello del borde lo evite) */
static int32_t hzp_vis_x1;       /* SOMA_938_BARRA_ESCONDIDA: donde acaba ahora el panel (se mueve al entrar y salir): la barra no lo pisa */
static char hz_fondo_spec[200] = "ninguno";   /* SOMA_501_FONDO: el fondo elegido (gui_fondo.c; se guarda en /etc/escritorio.conf) */
static int hz_fondo_activo(void);              /* SOMA_501_FONDO: hay imagen de fondo puesta */
/* SOMA_502_TEMA: tema claro (de dia) u oscuro (de noche, el de siempre). Lo aplica fb.c a los colores de las primitivas; aqui se
 * decide cuando: el escritorio (barra, panel, marcos, menus y tarjetas) y las aplicaciones de interfaz. Las de contenido (documentos,
 * hoja, PDF, maquetador, imagenes, video, camara, consolas, partituras, navegador, programas SOMA) se quedan como son: su contenido
 * no debe cambiar de color. Los avisos flotantes (dictado, volumen, avisos) siempre oscuros. */
static int hz_tema_claro;                      /* /etc/escritorio.conf «TEMA claro|oscuro» */
static int hz_tac_desliza = 1;                     /* SOMA_910_TACTIL_DESLIZA: arrastrar un dedo desplaza (gui_tactil.c; «TACTIL deslizar off» en /etc/escritorio.conf) */
static int hz_tac_bucle;                           /* SOMA_910_TACTIL_DESLIZA: el bucle de siempre esta leyendo el raton (no un modal, el bloqueo...) */
static int hz_tema_tematizable(enum app_mode a)
{
    switch (a) {
    case APP_SOMAPC: return 0;                      /* SOMA_1218_PC_ASPECTO: es una maquina, con sus colores */
    case APP_SOMAMAC: return 0;                     /* SOMA_1224_MAC_VENTANA: SOMA MAC */
    case APP_SOMA_APP: return 0;                    /* SOMA_509_TEMA_APPS: las demas siguen el tema; lo que es contenido (la pagina, la
                                                       hoja, la partitura, la web, las fotos y el video) se pinta sin el (fb_tema_pon(0)) */
    default: return 1;
    }
}
static void hz_tema_shell(void) { fb_tema_pon(hz_tema_claro); }
static void hz_tema_app(int a) { fb_tema_pon(hz_tema_claro && hz_tema_tematizable((enum app_mode)a)); }
static void hz_fondo_elige(void);              /* SOMA_501_FONDO: la tarjeta para elegir el fondo */
static int hz_fondo_tick(uint32_t W, uint32_t H);
static void hzp_fondo(uint32_t W, uint32_t H);   /* SOMA_484_HZ_PANEL: gui_panel.c */
/* SOMA_771_ESCRITORIO: los archivos del escritorio (gui_escritorio.c) */
static void esc_dibuja(uint32_t W, uint32_t H);
static int  esc_clic(int32_t mx, int32_t my, uint32_t W, uint32_t H);
static int  esc_mueve(int32_t mx, int32_t my, int boton, uint32_t W, uint32_t H);
static int  esc_tecla(char c, uint32_t W, uint32_t H);
static void esc_menu(int32_t mx, int32_t my, uint32_t W, uint32_t H);
static int  esc_tick(uint32_t W, uint32_t H);
/* SOMA_772_DOCK: el dock de la esquina (gui_dock.c) */
static void dock_dibuja(uint32_t W, uint32_t H);
static int  dock_clic(int32_t mx, int32_t my, uint32_t W, uint32_t H);
static int  dock_suelta(int32_t mx, int32_t my, uint32_t W, uint32_t H);
static int  dock_mueve(int32_t mx, int32_t my, int boton, uint32_t W, uint32_t H);
static int  dock_clic_derecho(int32_t mx, int32_t my, uint32_t W, uint32_t H);
static int  dock_tick(void);
static void dock_lee_linea(const char *l, const char *e);
static uint32_t dock_escribe(char *b, uint32_t n, uint32_t max);
static int  dock_arr_mira(int tipo, const char *datos, uint32_t n, int32_t x, int32_t y, int *acepta, const char **accion);
static void dock_arr_suelta(int tipo, const char *datos, uint32_t n);
static int  dock_arr_quita(int tipo, const char *datos, uint32_t n);
static void dock_arrastra_app(int k, int del_dock);
static int  dock_arr_de;
static void her_hint_dibuja(uint32_t W, uint32_t H);   /* SOMA_489_HZ_UNICO: gui_panel.c */
static void hzp_pide_letra(char c);               /* SOMA_484_HZ_PANEL: gui_panel.c */
static void hz_barra_dibuja(uint32_t W, uint32_t H);   /* gui_horizonte.c */
struct her_win_node;
/* SOMA_938_BARRA_ESCONDIDA (gui_horizonte.c): las solapas de la barra que se esconden como el dock */
static int  hz_barra_sobre(void);                      /* las solapas van encima de las ventanas */
static void hz_barra_repinta(uint32_t W, uint32_t H);  /* repintar la barra sola */
static void hz_barra_late(uint32_t W, uint32_t H);     /* SOMA_949: la del latido */
static int  hz_raton_barra(int32_t x, int32_t y, int32_t m);
static int  hz_barra_mueve(int32_t mx, int32_t my, uint32_t W, uint32_t H);
static int  hz_barra_tick(void);
static int  hz_barra_pisa(const struct her_win_node *w);
static void hz_barra_modo(int autom, uint32_t W, uint32_t H);
struct her_win_node;
static void hz_botones_titulo(struct her_win_node *win, int activa);   /* SOMA_473_HZ_VENTANAS: gui_horizonte.c */
static int hz_arr_max; static int32_t hz_arr_x, hz_arr_y;              /* SOMA_473_HZ_VENTANAS: arrastre de una ventana maximizada */
static void hz_col_tras_resolucion(uint32_t W, uint32_t H);            /* SOMA_476_HZ_COLUMNAS: gui_horizonte.c */
static int hz_pestanas_dibuja(struct her_win_node *win, int activa);    /* SOMA_477_HZ_PILAS: gui_horizonte.c */
static int term_nueva(int dividir);                                      /* SOMA_673_PESTANAS: gui_horizonte.c */
static int term_pestana_otra(int paso);
static int hz_tapada_en_pila(int i);
static int hz_soma_tick(uint32_t W, uint32_t H);                         /* SOMA_478_HZ_SOMA: gui_horizonte.c */
static int hz_icono_app(enum app_mode app, int32_t cx, int32_t cy, int D, uint32_t brillo);   /* SOMA_480_HZ_PULIDO: gui_horizonte.c */
struct hz_mov { uint32_t wid; int32_t x, y, w, h; };                         /* SOMA_498_MOVIMIENTO: gui_horizonte.c */
static void hz_mov_antes(struct hz_mov *m, int vi);
static void hz_mov_despues(const struct hz_mov *m);
static void hz_genio_apartar(int idx);
static void hz_activa_fx(uint32_t wid);                                                /* SOMA_505_GENIO */
struct hz_gota { uint32_t *img; int32_t x, y, w, h; };
static void hz_cajon_marco(struct her_win_node *win, int activa);                         /* SOMA_507_CAJONES: gui_cajon.c */
static void hz_cajon_union(const struct her_win_node *win);
static int hz_cajon_fuera(int32_t mx, int32_t my);
static void hz_cajon_recoge(void);                                   /* SOMA_505_GENIO: gui_gelatina.c (cerrar en una gota) */
static void hz_gota_antes(struct hz_gota *g, int idx);
static void hz_gota_despues(struct hz_gota *g);                                                 /* SOMA_505_GENIO: gui_horizonte.c */
static uint32_t hz_pestana_en(const struct her_win_node *win, int32_t mx, int32_t my);

static struct her_win_node her_windows[HER_MAX_WINDOWS];
static int her_num_windows = 0;       /* Ventanas abiertas activas */
static int her_active_win_idx = -1;   /* Índice de la ventana enfocada en el tope */

/* SOMA_203_INSTANCIAS: visibles y minimizadas son entidades distintas.
 * Cada nodo tiene un identificador estable de sesion de terminal. */
#define HER_MINIMIZED_MAX 32   /* SOMA_805_VENTANAS_DE_SOBRA: antes 16 */
static struct her_win_node her_minimized[HER_MINIMIZED_MAX];
static int her_min_count;
/* SOMA_206: aviso breve del escritorio y puntero global */
static const char *her_hint_msg;
static uint64_t her_hint_until;
static int32_t g_mouse_x_s, g_mouse_y_s;
uint32_t gui_lat_max, gui_lat_lentas, gui_lat_vueltas; static uint64_t gui_lat_ult;   /* SOMA_515_FLUIDEZ */
/* SOMA_510_ANIM_LIBRE: mientras dura una animacion (apartar, traer, maximizar, cerrar, cajones) el raton sigue moviendose; un clic
 * la termina en el acto y se entrega despues al bucle de siempre, como si hubiera llegado entonces. Devuelve 2 si hubo clic. */
static volatile int hz_anim_clic;
static int hz_anim_raton(void)
{
    int32_t dx, dy; int clk, guard = 0, hubo = 0;
    uint32_t W = fb_get_width(), H = fb_get_height();
    while (guard++ < 64 && mouse_poll(&dx, &dy, &clk)) {
        g_mouse_x_s += dx; g_mouse_y_s -= dy;
        if (g_mouse_x_s < 0) g_mouse_x_s = 0;
        if (g_mouse_x_s >= (int32_t)W) g_mouse_x_s = (int32_t)W - 1;
        if (g_mouse_y_s < 0) g_mouse_y_s = 0;
        if (g_mouse_y_s >= (int32_t)H) g_mouse_y_s = (int32_t)H - 1;
        hubo = 1;
        if (clk) { hz_anim_clic = 1; return 2; }
    }
    return hubo;
}
static void her_term_focus(int slot);
/* SOMA_211_NOTAS: elige la instancia de la aplicacion de una ventana (terminal o Bloc de notas) */
static void her_win_focus(enum app_mode app, int slot);
static int her_multi_app(enum app_mode app) { return app == APP_TERMINAL_SHELL || app == APP_NOTEPAD || app == APP_IMAGE_VIEWER || app == APP_PDF || app == APP_FILE_MANAGER || app == APP_PAINT || app == APP_CODER_APP; }
/* SOMA_212_IMAGENES: instancias por aplicacion (la terminal tiene las suyas aparte) */
static int her_inst_new(enum app_mode app)
{
    switch (app) { case APP_NOTEPAD: return notepad_inst_new(); case APP_IMAGE_VIEWER: return imgview_inst_new(); case APP_PDF: return pdfview_inst_new(); case APP_FILE_MANAGER: return fm_inst_new(); case APP_PAINT: return paint_inst_new(); case APP_CODER_APP: return coder_app_inst_new(); default: return 0; }
}
static void her_inst_drop(enum app_mode app, int slot)
{
    switch (app) { case APP_NOTEPAD: notepad_inst_drop(slot); break; case APP_IMAGE_VIEWER: imgview_inst_drop(slot); break; case APP_PDF: pdfview_inst_drop(slot); break; case APP_FILE_MANAGER: fm_inst_drop(slot); break; case APP_PAINT: paint_inst_drop(slot); break; case APP_CODER_APP: coder_app_inst_drop(slot); break; default: break; }
}
static int her_inst_find(enum app_mode app, const char *path)
{
    switch (app) { case APP_NOTEPAD: return notepad_inst_find(path); case APP_IMAGE_VIEWER: return imgview_inst_find(path); case APP_PDF: return pdfview_inst_find(path); case APP_FILE_MANAGER: return fm_inst_find(path); case APP_PAINT: return paint_inst_find(path); case APP_CODER_APP: return coder_app_inst_find(path); default: return 0; }
}
static const char *her_inst_name(enum app_mode app, int slot)
{
    switch (app) { case APP_NOTEPAD: return notepad_inst_name(slot); case APP_IMAGE_VIEWER: return imgview_inst_name(slot); case APP_PDF: return pdfview_inst_name(slot); case APP_FILE_MANAGER: return fm_inst_name(slot); case APP_PAINT: return paint_inst_name(slot); case APP_CODER_APP: return coder_app_inst_name(slot); default: return ""; }
}
static const char *her_app_base_title(enum app_mode app)
{
    switch (app) { case APP_NOTEPAD: return "Notas"; case APP_IMAGE_VIEWER: return "Im\303\241genes"; case APP_PDF: return "Lector PDF"; case APP_FILE_MANAGER: return "Archivos"; case APP_PAINT: return "Paint"; case APP_CODER_APP: return "SOMA Studio"; default: return "SOMA"; }
}
static int her_open_noinit;
static void her_open_app_path(enum app_mode app, const char *path, uint32_t cw, uint32_t ch);                                  /* 1 = la ventana nueva va a cargar un archivo: no cargar el de muestra */
static int her_term_alloc(void);
static void her_term_kill(int slot);
static void her_restore_minimized(int idx);
static void her_minimize_window(int idx);
static int her_find_minimized(enum app_mode app);



static int her_find_window(enum app_mode app)
{
    for (int i = 0; i < her_num_windows; ++i) {
        if (her_windows[i].app == app) return i;
    }
    return -1;
}

static void her_bring_to_front(int idx)
{
    if (idx < 0 || idx >= her_num_windows || idx == her_num_windows - 1) return;
    struct her_win_node tmp = her_windows[idx];
    for (int i = idx; i < her_num_windows - 1; ++i) {
        her_windows[i] = her_windows[i + 1];
    }
    her_windows[her_num_windows - 1] = tmp;
    her_active_win_idx = her_num_windows - 1;
    current_app = tmp.app;
    her_win_focus(tmp.app, tmp.term_slot);
}

#define GUI_MAX_LOG_LINES 4096   /* SOMA_598_LLM_SIN_CORTES: antes 256 (una respuesta larga perdia el principio en el panel) */
#define GUI_LINE_MAX_LEN  256

struct gui_chat_line { char text[GUI_LINE_MAX_LEN]; uint32_t color; };
static struct gui_chat_line *agent_log = 0;
static int agent_log_count = 0;

static void ensure_agent_log(void)
{
    if (!agent_log) {
        agent_log = (struct gui_chat_line *)kmalloc(sizeof(struct gui_chat_line) * GUI_MAX_LOG_LINES);
        if (agent_log) {
            memset((void *)agent_log, 0, sizeof(struct gui_chat_line) * GUI_MAX_LOG_LINES);
        }
    }
}

#define SOMA_SYSTEM_BAR_H       44u
#define SOMA_AGENT_CMD_MAX      256u

static char agent_global_cmd[SOMA_AGENT_CMD_MAX];
static uint32_t agent_global_len = 0;
static uint32_t agent_global_cursor = 0;
static int agent_global_focus = 1;
static uint32_t agent_global_scroll = 0;

/* --- el latido del escritorio (SOMA_491_LIMPIEZA: fuera el estado de los iconos en orbita y del vortice) --- */
static uint64_t her_last_anim       = 0;

/* --- geometría de ventana libre (drag + resize) --- */
static uint32_t her_win_x = 80,  her_win_y = 60;
static uint32_t her_win_w = 720, her_win_h = 480;
static int      her_dragging  = 0;
static int      her_resizing  = 0;
static int      her_resize_edge = 0;
static int32_t  her_drag_ox = 0, her_drag_oy = 0;
static int32_t  her_resize_start_mx = 0, her_resize_start_my = 0;
static int32_t  her_resize_start_x  = 0, her_resize_start_y  = 0;
static int32_t  her_resize_start_w  = 0, her_resize_start_h  = 0;

#define HER_TITLE_H   30
/* SOMA_PARCHE_028_UI: ventanas de esquinas redondeadas. El marco (1 px) pertenece al gestor de ventanas: las aplicaciones
 * reciben el rectangulo interior y ya no pueden pisarlo al repintarse. */
#define HER_WIN_R     10
/* SOMA_153B: el reloj de las animaciones del escritorio avanza como mucho esto por fotograma. Cubre 15 fps; tras una
 * pausa (fondo congelado mientras se usa el navegador) el movimiento continua donde estaba en vez de dar un salto. */
#ifndef HER_ANIM_DT_MAX
#define HER_ANIM_DT_MAX 70u
#endif
#define HER_CLI_X(wx)      ((wx) + 1u)
#define HER_CLI_Y(wy)      ((wy) + HER_TITLE_H)
#define HER_CLI_W(ww)      ((ww) > 2u ? (ww) - 2u : 1u)
#define HER_CLI_H(wh)      ((wh) > HER_TITLE_H + 1u ? (wh) - HER_TITLE_H - 1u : 1u)
#define HER_EDGE      10
#define HER_MIN_W   280
#define HER_MIN_H   180

/* SOMA_PARCHE_V2_GUI: anchos minimos utiles por aplicacion */
static uint32_t her_app_min_w(enum app_mode app)
{
    switch (app) {
    case APP_WEB_BROWSER:    return 520u;
    case APP_AGENT_MEMORY:   return 860u;   /* SOMA_283_MEMORIA_APP: consola de la memoria (3 columnas) */
    case APP_AGENT_CHAT:     return 560u;   /* SOMA_285_CHAT */
    case APP_FILE_MANAGER:   return 480u;
    case APP_IMAGE_VIEWER:   return 460u;
    case APP_NOTEPAD:        return 400u;
    case APP_LAYOUT:         return 900u;   /* PARCHE 084: hoja + barra (SOMA_248_DOC: + PDF, HTML y Revisar IA) */
    case APP_SETTINGS:       return 760u;   /* PARCHE 085 */
    case APP_PDF:            return 760u;   /* PARCHE 088 */
    case APP_SYSMON:         return 900u;   /* PARCHE 089 */
    case APP_DISCOS:         return 920u;   /* SOMA_331_DISCOS */
    case APP_NOTICIAS:       return 760u;   /* SOMA_337_NOTICIAS */
    case APP_AGENDA:         return 860u;   /* SOMA_272_AGENDA */
    case APP_CONTACTOS:      return 900u;   /* SOMA_357_CONTACTOS: lista + ficha */
    case APP_HOJA:           return 1000u;  /* SOMA_359_HOJA_VENTANA: barra de herramientas entera */
    case APP_DOCUMENTO:      return 1040u;  /* SOMA_368_DOCUMENTOS: barra de herramientas y la pagina */
    case APP_SSH:            return 820u;   /* SOMA_370_SSH */
    case APP_VPN:            return 760u;   /* SOMA_371_VPN */
    case APP_MEGADRIVE:      return 700u;   /* SOMA_372_MEGADRIVE */
    case APP_CALCULADORA:    return 520u;   /* SOMA_373_MATEMATICO */
    case APP_DESCARGAS:      return 640u;   /* SOMA_733_GESTOR_DESCARGAS */
    case APP_MODELADO:       return 1000u;  /* SOMA_813_MODELADO_3D: las piezas, la vista y el panel */
    case APP_OBSERVATORIO:   return 900u;   /* SOMA_1065_OBS_APP: el Observatorio */
    case APP_SOMAPC:         return 760u;   /* SOMA_1203_PC_VENTANA: SOMA PC */
    case APP_SOMAMAC:        return 1080u;  /* SOMA_1224_MAC_VENTANA: SOMA MAC: la pantalla, al doble */
    case APP_NEOEST:         return 1100u;  /* SOMA_1411_NEOGEO_ESTUDIO: el proyecto, el editor y el juego */
    case APP_MINERO:         return 880u;   /* SOMA_415_MINERO */
    case APP_RED:            return 980u;   /* SOMA_437_RED: mapa + ficha */
    case APP_WIKI:           return 900u;   /* SOMA_438_WIKIPEDIA: buscador + articulo */
    case APP_PARTITURA:      return 900u;   /* SOMA_451_PARTITURAS: menus, paleta y la partitura */
    case APP_COMPRESOR:      return 760u;   /* SOMA_460_COMPRESOR: barra de herramientas y columnas */
    case APP_MONTAJE:        return 1040u;  /* SOMA_624_MONTAJE_APP: biblioteca, visor y linea de tiempo */
    case APP_PRESENTA:       return 1080u;  /* SOMA_633_PRES_VENTANA */
    case APP_CORREO:         return 960u;   /* SOMA_295_CORREO: carpetas + lista + lectura */
    case APP_RECORDER:       return 800u;   /* SOMA_177_T480S; SOMA_210: con la lista de grabaciones a la vista */
    case APP_CAMERA:         return 760u;   /* SOMA_178_T480S; SOMA_210 */
    case APP_CAPTURE:        return 720u;   /* SOMA_179_T480S; SOMA_210 */
    case APP_PAINT:          return 860u;   /* PARCHE 083: lienzo + herramientas + panel de color */
    case APP_CODER_APP:      return 720u;   /* PARCHE 093 */
    case APP_MEDIA:          return 880u;   /* SOMA_240_ICONOS: biblioteca + escenario + controles con nombre */
    case APP_YOUTUBE:        return 760u;   /* SOMA_250_YOUTUBE: reproductor + lista lateral */
    case APP_SOMA_APP:       return 320u; /*PL12_APP_MIN_W*/
    case APP_TERMINAL_SHELL: return 360u;
    case APP_AGENTS:         return 640u;   /* SOMA_338_AGENTES: panel con especialistas y misiones */
    default:                 return 340u;
    }
}

/* SOMA_234_GUI_PARTIDO: el escritorio, por temas (se incluyen aqui, en este orden; ver la cabecera de cada archivo) */
static void arr_dibuja(void);          /* SOMA_764_ARRASTRAR: la tarjeta de lo que se arrastra (gui_arrastre.c), al final de cada fotograma */
#include "gui_estado.c"          /* SOMA_491_LIMPIEZA (antes gui_vortice.c): matematicas y estado de SOMA (la respuesta) */
#include "gui_prompter.c"        /* SOMA_259_ORBE: la respuesta como un teleprompter, con formato, y la barra de fases */
#include "gui_iconos.c"          /* catalogo de aplicaciones e iconos vectoriales */
#include "gui_ventanas.c"        /* arrastre de iconos y gadget */
#include "gui_agente.c"          /* el agente en su propio hilo y los turnos de pantalla */
int gui_emulador_delante(void);   /* SOMA_1276_TECLAS_F */
#include "gui_voz.c"             /* SOMA_245_PTT: dictado para todo el sistema (mantener Alt) */
#include "gui_medidas.c"         /* SOMA_489_HZ_UNICO: lo que queda de gui_orbe_fx.c y gui_cosmos.c (medidas del fotograma, apartar) */
/* SOMA_800_ESCRITORIO_MEDIR: escritorio medir (esc_medida.c, puro). g_escm lo escriben el hilo del escritorio y fb_present */
#include "esc_medida.c"
extern uint64_t tsc_ticks_per_ms;
static struct esc_med g_escm;
static volatile int g_escm_pide;                         /* 1 = empezar de cero (lo pide la orden; lo hace el escritorio) */
static uint32_t escm_us(uint64_t ciclos) { uint64_t t = tsc_ticks_per_ms ? ciclos * 1000u / tsc_ticks_per_ms : 0; return t > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t)t; }
static uint64_t escm_ahora_us(void) { return tsc_ticks_per_ms ? tmp_tsc() * 1000u / tsc_ticks_per_ms : timer_get_uptime_ms() * 1000u; }
/* SOMA_800_ESCRITORIO_MEDIR: el cuerpo de la ventana activa. Todo lo que pinta una ventana pasa por her_render_app_body (antes, 168
 * sitios de gui.c llamaban a la funcion de cada aplicacion por su cuenta, sin su recorte ni su cuenta de CPU): un solo sitio
 * donde medir, y el primer paso para que el bucle no tenga que conocer cada aplicacion por su nombre */
#define her_pinta_app(a) her_pinta_directa((a), win_x, win_y, win_w, win_h)
static void hz_lq_arriba_pintada(uint64_t now);          /* SOMA_801_LATIDO_JUSTO (gui_latido.c) */
static void her_render_app_body(enum app_mode app, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int is_focused);   /* gui_fotograma.c */
extern uint32_t hz_lq_stat[2], hz_lq_stat_dir; static uint32_t escm_lat0[3];   /* SOMA_801: los latidos al empezar a medir */
/* SOMA_801_LATIDO_JUSTO: si es la ventana de arriba, el latido ya no necesita volver a pintarla */
static int her_es_arriba(enum app_mode app, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh)
{
    if (her_num_windows <= 0) return 0;
    const struct her_win_node *t = &her_windows[her_num_windows - 1];
    return t->app == app && !t->cajon && HER_CLI_X(t->x) == wx && HER_CLI_Y(t->y) == wy && HER_CLI_W(t->w) == ww && HER_CLI_H(t->h) == wh;
}
static void her_ca_arma(const struct her_win_node *win, int en_recompone);   /* SOMA_804_CUERPO_AL_DIA (gui_fotograma.c) */
static void her_ca_sigue(const struct her_win_node *win);
static void her_pinta_directa(enum app_mode app, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh)
{
    her_render_app_body(app, wx, wy, ww, wh, 1);
    if (her_es_arriba(app, wx, wy, ww, wh)) { (void)fb_tr_fuerza((int32_t)wx, (int32_t)wy, (int32_t)ww, (int32_t)wh); hz_lq_arriba_pintada(timer_get_uptime_ms());   /* SOMA_808: toda pintada de nuevo */ her_ca_arma(&her_windows[her_num_windows - 1], 0); }   /* SOMA_804: al dia */
}
static uint64_t her_dormido, escm_px0;                   /* ciclos que el escritorio durmio en esta vuelta; puntos volcados al empezar */
extern uint64_t fb_vol_ciclos, fb_vol_max, fb_dirty_px; extern uint32_t fb_vol_n;
/* SOMA_806_VUELTA_LENTA: en que se fue cada vuelta del escritorio (en ciclos), para saber de la mas larga que la hizo larga: esperar
 * el turno del agente o de otro hilo que dibuja, dormir, recomponer el escritorio entero, pintar ventanas (y cual la que mas), volcar
 * a la pantalla; el resto es todo lo demas (teclado, raton, los tics de las aplicaciones). 'escritorio latencia' lo dice */
enum { VL_AGENTE, VL_TURNO, VL_DUERME, VL_RECOMPONE, VL_PINTA, VL_VUELCA, VL_CEDE, VL_RESTO, VL_N };   /* SOMA_812: VL_CEDE */
static uint64_t her_vl[VL_N], her_vl_app_c, her_vl_vol0, her_vl_t0; static int her_vl_app = -1, her_vl_dentro;
uint32_t gui_vl_ms[VL_N], gui_vl_total, gui_vl_app_ms; int gui_vl_app = -1; uint64_t gui_vl_cuando;
static void her_vl_pinta(int app, uint64_t c) { if (her_vl_dentro) return; her_vl[VL_PINTA] += c; if (c > her_vl_app_c) { her_vl_app_c = c; her_vl_app = app; } }
static void her_duerme(uint32_t ms) { uint64_t t = tmp_tsc(); thread_sleep(ms); t = tmp_tsc() - t; her_dormido += t; her_vl[VL_DUERME] += t; }
static void her_duerme_agente(uint32_t ms) { uint64_t t = tmp_tsc(); thread_sleep(ms); t = tmp_tsc() - t; her_dormido += t; her_vl[VL_AGENTE] += t; }   /* SOMA_806 */
static void her_duerme_aviso(uint32_t ms, volatile int *a) { uint64_t t = tmp_tsc(); thread_sleep_aviso(ms, a); t = tmp_tsc() - t; her_dormido += t; her_vl[VL_DUERME] += t; }
/* SOMA_811_RESTO_DONDE: "el resto" de la vuelta (lo que no es dormir, recomponer, pintar ni volcar) se reparte en tramos con
 * nombre. Cada marca mide lo que paso desde la anterior quitando lo que ya cuentan las otras partes; el tramo mas largo de la vuelta
 * mas lenta sale en 'escritorio latencia', con la aplicacion delante en ese momento */
static uint64_t her_vr_t, her_vr_cuenta, her_vr_max; static const char *her_vr_nom; static int her_vr_app = -1;
const char *gui_vr_nom; uint32_t gui_vr_ms; int gui_vr_app = -1;
/* SOMA_815_RESTO_DESDE: "la espera del final" recoge todo lo que salta al principio de la vuelta (casi todas las teclas y clics que
 * atiende una aplicacion acaban en continue). Para saber que fue, cada tramo apunta tambien de que marca venia y que aplicacion
 * estaba delante al empezarlo; y se apunta la ultima tecla y el ultimo clic (con su aplicacion) de la vuelta */
static const char *her_vr_prev = "el principio de la vuelta", *her_vr_desde; static int her_vr_prev_app = -1;
static int her_vr_tecla = -1, her_vr_tecla_app = -1, her_vr_clic = 0, her_vr_clic_app = -1;
static int her_vr_m_tecla = -1, her_vr_m_tecla_app = -1, her_vr_m_clic = 0, her_vr_m_clic_app = -1;
const char *gui_vr_desde; int gui_vr_tecla = -1, gui_vr_tecla_app = -1, gui_vr_clic, gui_vr_clic_app = -1;
static uint64_t her_vr_contado(void) { uint64_t c = fb_vol_ciclos - her_vl_vol0 + her_vl[VL_CEDE]; for (int k = 0; k < VL_VUELCA; ++k) c += her_vl[k]; return c; }   /* SOMA_812: y lo cedido */
static void her_vr_empieza(void)
{
    her_vr_t = tmp_tsc(); her_vr_cuenta = her_vr_contado(); her_vr_max = 0; her_vr_nom = 0; her_vr_app = -1;
    her_vr_prev = "el principio de la vuelta"; her_vr_prev_app = current_app; her_vr_desde = 0;     /* SOMA_815_RESTO_DESDE */
    her_vr_tecla = -1; her_vr_tecla_app = -1; her_vr_clic = 0; her_vr_clic_app = -1;
}
static void her_vr_marca(const char *nom)
{
    uint64_t t = tmp_tsc(), c = her_vr_contado(), d = t - her_vr_t, o = c - her_vr_cuenta;
    d = d > o ? d - o : 0;
    if (d > her_vr_max) {
        her_vr_max = d; her_vr_nom = nom; her_vr_desde = her_vr_prev;
        her_vr_app = her_vr_prev_app >= 0 ? her_vr_prev_app : (int)current_app;   /* SOMA_815: la de delante al empezar el tramo */
        her_vr_m_tecla = her_vr_tecla; her_vr_m_tecla_app = her_vr_tecla_app; her_vr_m_clic = her_vr_clic; her_vr_m_clic_app = her_vr_clic_app;
    }
    her_vr_prev = nom; her_vr_prev_app = current_app;
    her_vr_t = t; her_vr_cuenta = c;
}
#define VRM(n) her_vr_marca(n)
#define HER_MIDE(a, expr) ({ uint64_t mide_t0_ = tmp_tsc(); int mide_r_ = (expr); uint64_t mide_d_ = tmp_tsc() - mide_t0_; if (g_escm.activa) escm_pinta(&g_escm, (int)(a), escm_us(mide_d_)); her_vl_pinta((int)(a), mide_d_); mide_r_; })
/* SOMA_802_JUEGOTECA_PARCIAL: Consolas repinta solo lo que cambio (el raton, la rejilla que se desplaza) moviendo lo que ya esta
 * en pantalla: solo si es la ventana de arriba y nada se pinta encima de ella (el dock; la barra queda fuera de las ventanas) */
static int dock_pisa(const struct her_win_node *w);                     /* gui_dock.c */
/* SOMA_808_MEZCLA_JUSTA: lo que acaba de pintar Consolas (trozos o un cuadro), para mezclarlo bien si es translucida */
static void her_md_pinto(void)
{
    int32_t r[4 * 16]; int n = md_app_pintado(r, 16);
    if (n < 0) { fb_tr_no_cabe(); return; }                             /* no caben: el latido siguiente, entero */
    for (int i = 0; i < n; ++i) (void)fb_tr_fuerza(r[4 * i], r[4 * i + 1], r[4 * i + 2], r[4 * i + 3]);
}
static int her_md_parcial(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh)
{
    if (!her_es_arriba(APP_MEGADRIVE, wx, wy, ww, wh) || dock_pisa(&her_windows[her_num_windows - 1]) || hz_barra_pisa(&her_windows[her_num_windows - 1])) return 0;   /* SOMA_938: ni la barra */
    if (!HER_MIDE(APP_MEGADRIVE, md_app_render_parcial(wx, wy, ww, wh))) return 0;
    her_md_pinto();                                                     /* SOMA_808 */
    hz_lq_arriba_pintada(timer_get_uptime_ms());
    her_ca_sigue(&her_windows[her_num_windows - 1]);                   /* SOMA_804: los trozos no tocan las esquinas de abajo */
    return 1;
}
#include "gui_orbe_min.c"        /* SOMA_469_HZ_ORBE: el orbe minimo (disco, aro, halo y tres orbitas) */
/* SOMA_1606_CAPA_ARRASTRE (gui_capa.c): lo de detras de la ventana que se arrastra, guardado */
static int her_capa_construye;                              /* 1 mientras se pinta lo de detras: la ventana de arriba, como si no estuviera */
static int her_capa_empieza(uint64_t now); static void her_capa_lista(void); static void her_capa_compara(void);
static int her_capa_cuerpo_pon(const struct her_win_node *win, uint64_t now); static void her_capa_cuerpo_guarda(const struct her_win_node *win, uint64_t now);
static int gui_capa_suelta(void);
extern int her_capa_comprueba;
#include "gui_fotograma.c"       /* dibujo de cada fotograma */
#include "gui_borde.c"           /* SOMA_452_BORDE_VIVO: el destello que recorre el borde de las ventanas que trabajan */
int pres_cambiada(void); const char *pres_ruta(void); int pres_guarda(const char *ruta, char *usada, uint32_t ucap);   /* SOMA_953_A_SALVO (pres.h choca con los nombres del escritorio) */
#include "gui_minimizar.c"       /* minimizar */
#include "gui_salvo.c"           /* SOMA_953_A_SALVO: el trabajo sin guardar */
#include "gui_llave.c"           /* SOMA_954_LLAVE: el pendrive se ha soltado o ha vuelto */
#include "gui_lang.c"            /* pintado en vivo y ventana estandar de SOMA-LANG */
#include "gui_abrir.c"           /* abrir aplicaciones */
#include "gui_prueba.c"          /* SOMA_489_HZ_UNICO: la prueba de ventanas (antes en gui_orbe_frente.c) */
#include "gui_ayuda.c"           /* SOMA_294_AYUDA: la ayuda rapida (SOMA_490_HZ_SIN_CONSEJOS: sin consejos al iniciar) */
/* SOMA_1203_PC_VENTANA: 1 si las teclas son para SOMA PC (encendido, delante y sin nada encima) */
int gui_pc_delante(void);
int gui_pc_delante(void) { return current_app == APP_SOMAPC && her_num_windows > 0 && pc_app_encendida() && !gui_bloqueo_activo && !hzp_abierto && !hz_modal_abierta; }
int gui_mac_delante(void);           /* SOMA_1224_MAC_VENTANA: SOMA MAC */
int gui_mac_delante(void) { return current_app == APP_SOMAMAC && her_num_windows > 0 && mac_app_encendida() && !gui_bloqueo_activo && !hzp_abierto && !hz_modal_abierta; }
/* SOMA_1276_TECLAS_F: hay un ordenador en marcha (o una consola con teclado: MSX, C64...) en la ventana de delante: F1-F12, Alt, Alt+F4 y Control+. son suyas */
int gui_emulador_delante(void) { return gui_pc_delante() || gui_mac_delante() || (current_app == APP_MEGADRIVE && her_num_windows > 0 && md_app_sincro() && md_app_teclado() && !gui_bloqueo_activo && !hzp_abierto && !hz_modal_abierta); }
#include "gui_bloqueo.c"         /* SOMA_394_BLOQUEO: pantalla de bloqueo con contrasena */
#include "gui_media_completa.c"  /* SOMA_579_MEDIA_COMPLETA: el video a pantalla completa */
static int gui_rueda_toca(uint64_t now, int clic); static int gui_rueda_entrega(void); static void gui_rueda_fin(void);      /* SOMA_1304_RUEDA (gui_rueda.c) */
#include "gui_web_completa.c"    /* SOMA_1037_COMPLETA: el navegador a pantalla completa */
#include "gui_md_completa.c"     /* SOMA_931_CONSOLAS_COMPLETA: el juego a pantalla completa */
#include "gui_pc_completa.c"     /* SOMA_1210_PC_COMPLETA: y SOMA PC */
#include "gui_reposo.c"          /* SOMA_584_REPOSO: reposo con la pantalla apagada */
#include "gui_primeros.c"        /* SOMA_400_PRIMEROS_PASOS: asistente de primeros pasos */
#include "gui_horizonte.c"       /* SOMA_470_HZ_IDENT: SOMA Horizonte (wid de las ventanas, uso reciente, diagnostico) */
#include "gui_gelatina.c"        /* SOMA_505_GENIO: cerrar en una gota que cae al suelo (514: sin la gelatina del arrastre) */
#include "gui_cajon.c"           /* SOMA_507_CAJONES: Ajustes y Calendario salen de la barra como cajones */
#include "gui_panel.c"           /* SOMA_484_HZ_PANEL: el panel lateral de SOMA (tecla Windows) */
#include "gui_pantalla.c"        /* SOMA_497_PANTALLA: SOMA mira la pantalla cuando se le pide */
#include "gui_fondo.c"           /* SOMA_501_FONDO: fondo de pantalla (dibujados por SOMA o una imagen) */
#include "gui_arrastre.c"        /* SOMA_764_ARRASTRAR: arrastrar y soltar entre ventanas */
#include "gui_escritorio.c"      /* SOMA_771_ESCRITORIO: archivos en el escritorio y ordenarlos */
#include "gui_dock.c"            /* SOMA_772_DOCK: el dock de la esquina (Papelera y lanzadores) */
#include "gui_rueda.c"                                   /* SOMA_1304_RUEDA */
#include "gui_tactil.c"          /* SOMA_910_TACTIL_DESLIZA: desplazar con un dedo en la pantalla tactil */
#include "gui_latido.c"          /* SOMA_545_LATIDO_QUIETO: con todo quieto, el latido solo repinta la barra */
#include "gui_capa.c"            /* SOMA_1606_CAPA_ARRASTRE: arrastrar una ventana no repinta lo de detras */

static int gui_desktop_live;
/* SOMA_225_AJUSTES: cambio de resolucion de trabajo pedido por Ajustes; se aplica al principio de una vuelta del bucle del escritorio */
static volatile int gui_res_req; static volatile uint32_t gui_res_w, gui_res_h;
void gui_request_resolution(uint32_t w, uint32_t h) { gui_res_w = w; gui_res_h = h; gui_res_req = 1; }
int gui_bloqueo_escritorio_vivo(void) { return gui_desktop_live; }   /* SOMA_394_BLOQUEO */
/* SOMA_816_RATON_PRIMERO: el puntero no espera al escritorio. Cada vuelta apunta cuando empezo; si lleva mas de GUI_RESCATE_MS sin
 * dar la vuelta (leyendo una ROM del USB, atendiendo un clic largo, esperando un turno de pantalla) y llega movimiento del raton
 * (USB o Bluetooth, desde su hilo o mientras otro hilo espera al USB), el puntero se mueve ya en la pantalla (fb_cursor_rescate).
 * Cuando el escritorio vuelve, lee lo pendiente y llega al mismo sitio */
#define GUI_RESCATE_MS 30u
volatile uint64_t gui_vuelta_ms;
int gui_rescate_on = 1;
uint32_t gui_rescates;
void gui_raton_rescate(void)
{
    if (!gui_rescate_on || !gui_desktop_live || !gui_vuelta_ms) return;
    if (timer_get_uptime_ms() - gui_vuelta_ms < GUI_RESCATE_MS) return;   /* el escritorio esta vivo: lo pinta el */
    int32_t x, y; mouse_sombra(&x, &y);
    int32_t w = (int32_t)fb_get_width(), h = (int32_t)fb_get_height();
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x >= w) x = w - 1;
    if (y >= h) y = h - 1;
    if (fb_cursor_rescate(x, y)) gui_rescates++;
}
/* 'escritorio rescate prueba': como al leer una ROM del USB. El hilo del escritorio se queda ocupado 120 ms sin dar la vuelta y,
 * mientras, le llega el raton (como cuando espera al disco USB y atiende de paso los informes del raton): el puntero tiene que
 * moverse 64 px solo, sin que el escritorio lo pinte */
static volatile int gui_rp_pide, gui_rp_hecho, gui_rp_ps2;
#if defined(__x86_64__)
#include "i8042.h"
int mouse_ps2_paquete(void);
#endif
static void gui_rescate_paron(void)                         /* en el bucle del escritorio */
{
    if (!gui_rp_pide) return;
    gui_rp_pide = 0;
    for (int i = 0; i < 12; i++) {
        uint64_t t = timer_get_uptime_ms();
        while (timer_get_uptime_ms() - t < 10u) __asm__ volatile ("" ::: "memory");   /* ocupado de verdad: sin ceder */
        if (i < 4) continue;
#if defined(__x86_64__)
        if (gui_rp_ps2) {                                   /* SOMA_837_TRACKPAD_RESCATE: un paquete PS/2 de 8 px a la derecha, por la cola */
            uint8_t p[4] = { (uint8_t)(0x08 | (mouse_left_held() ? 1 : 0)), 8, 0, 0 };
            i8042_aux_prueba(p, mouse_ps2_paquete());
            continue;
        }
#endif
        mouse_inject(8, 0, mouse_left_held() ? 1 : 0, 0);
    }
    gui_rp_hecho = 1;
}
int gui_rescate_prueba(char *o, uint32_t cap)
{
    int pide_ps2 = cap > 1 && o[0] == 'p';                    /* SOMA_837: o = "p" pide la prueba por la cola PS/2 */
    uint32_t p = 0; if (cap) o[0] = 0;
    #define RP(t) do { const char *s_ = (t); while (*s_ && p + 1 < cap) o[p++] = *s_++; if (cap) o[p] = 0; } while (0)
    if (!gui_desktop_live) { RP("rescate: hace falta el escritorio\n"); return -1; }
    int32_t x0, y0, x1, y1; fb_cursor_pintado(&x0, &y0);
    uint32_t r0 = gui_rescates;
#if defined(__x86_64__)
    gui_rp_ps2 = pide_ps2;
    if (gui_rp_ps2 && i8042_touchpad_abs()) { RP("rescate ps2: el trackpad esta en modo absoluto (gestos); esta prueba es para el modo relativo\n"); return -1; }
#else
    (void)pide_ps2; (void)gui_rp_ps2;
#endif
    gui_rp_hecho = 0; gui_rp_pide = 1; gui_despierta();
    for (int k = 0; k < 300 && !gui_rp_hecho; k++) thread_sleep(10);
    fb_cursor_pintado(&x1, &y1);                            /* antes de que el escritorio vuelva a pintarlo */
    uint32_t r = gui_rescates - r0;
    int bien = gui_rp_hecho && r >= 5 && (x1 - x0 >= 56 || x0 >= (int32_t)fb_get_width() - 90);   /* 8 movimientos de 8 px */
    RP(!gui_rp_hecho ? "rescate: FALLO, el escritorio no hizo la prueba\n" : bien ? "rescate: BIEN, con el escritorio ocupado el puntero se movio solo " : "rescate: FALLO, con el escritorio ocupado el puntero se movio ");
    if (gui_rp_hecho) {
        { char b[12]; int n = 0; int32_t v = x1 - x0; if (v < 0) { RP("-"); v = -v; } do { b[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < 11); char c[12]; int k = 0; while (n) c[k++] = b[--n]; c[k] = 0; RP(c); }
        RP(" px ("); { char b[12]; int n = 0; uint32_t v = r; do { b[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < 11); char c[12]; int k = 0; while (n) c[k++] = b[--n]; c[k] = 0; RP(c); } RP(" veces)\n");
    }
    #undef RP
    return bien ? 0 : -1;
}
/* SOMA_812_CEDER_QUIEN: tras un fotograma el escritorio cede la CPU (thread_yield) para que corran los demas hilos. En QEMU, con el
 * navegador abriendo una pagina, la vuelta volvia 29 ms despues: otro hilo de este nucleo se quedo la CPU y el raton esperaba. Se
 * cuenta aparte ("cediendo la CPU") y del rato mas largo se apunta que hilo uso mas CPU mientras (por sus ciclos antes y despues).
 * Con varios nucleos, un hilo que trabaja en otro tambien suma ciclos: por eso se dice "el que mas CPU uso", no "el que la tuvo". */
#define HER_CD_MAX 160
static struct thread_info her_cd_a[HER_CD_MAX], her_cd_b[HER_CD_MAX];
uint32_t gui_cede_max_ms, gui_cede_n, gui_cede_lentos, gui_cede_hilo_ms; char gui_cede_hilo[32];
static void her_cede(void)
{
    int na = thread_snapshot(her_cd_a, HER_CD_MAX);
    uint64_t t = tmp_tsc();
    thread_yield();
    t = tmp_tsc() - t;
    her_vl[VL_CEDE] += t;
    uint32_t ms = escm_us(t) / 1000u;
    gui_cede_n++;
    if (ms >= 20u) gui_cede_lentos++;
    if (ms < 2u || ms <= gui_cede_max_ms) return;
    int nb = thread_snapshot(her_cd_b, HER_CD_MAX);
    struct tcb *yo = thread_current();
    uint64_t mejor = 0; int mi = -1;
    for (int i = 0; i < nb; ++i) {
        if (yo && her_cd_b[i].tid == yo->tid) continue;
        if (her_cd_b[i].name[0] == 'i' && her_cd_b[i].name[1] == 'd' && her_cd_b[i].name[2] == 'l' && her_cd_b[i].name[3] == 'e') continue;
        for (int j = 0; j < na; ++j) {
            if (her_cd_a[j].tid != her_cd_b[i].tid) continue;
            uint64_t d = her_cd_b[i].cycles > her_cd_a[j].cycles ? her_cd_b[i].cycles - her_cd_a[j].cycles : 0;
            if (d > mejor) { mejor = d; mi = i; }
            break;
        }
    }
    gui_cede_max_ms = ms;
    gui_cede_hilo[0] = 0; gui_cede_hilo_ms = 0;
    if (mi >= 0) {
        uint32_t k = 0; while (her_cd_b[mi].name[k] && k + 1 < sizeof gui_cede_hilo) { gui_cede_hilo[k] = her_cd_b[mi].name[k]; k++; }
        gui_cede_hilo[k] = 0;
        gui_cede_hilo_ms = escm_us(mejor) / 1000u;
    }
}
/* SOMA_405_ENTRADA_ATENTA: dormir `ms` para dejar la CPU a otros hilos (la pagina que carga, el agente), pero en tramos de 2 ms y
 * despertando en cuanto llega una tecla o el raton se mueve: antes el escritorio dormia a ciegas hasta 150 ms y en ese rato ni el
 * puntero ni lo que se escribia aparecian. Sin nadie tocando nada, duerme lo mismo que antes. */
static void her_duerme_atento(uint32_t ms)
{
    uint32_t kev = console_kbd_events();
    uint64_t fin = timer_get_uptime_ms() + ms;
    while (timer_get_uptime_ms() < fin) {
        if (kgetc_ready() || mouse_pendiente() || console_kbd_events() != kev) return;
        uint64_t r = fin - timer_get_uptime_ms();
        her_duerme(r < 2u ? (uint32_t)r : 2u);             /* SOMA_811_RESTO_DONDE: dormir, no trabajo (salia como "el latido") */
    }
}
/* SOMA_560_ESCRITORIO_ESPERA: el bucle del escritorio dormia 1 ms por vuelta y en cada vuelta sondeaba teclado, raton y los tics:
 * ~1000 despertares por segundo con todo quieto. Ahora duerme hasta el siguiente latido, como mucho 8 ms, y se despierta en
 * cuanto llega una tecla, un movimiento del raton (PS/2 o USB), texto para la consola o una peticion de turno de pantalla de otro
 * hilo (gui_despierta). Solo cuando todo esta quieto (el ultimo latido fue solo de la barra, SOMA_545): si algo cambia en
 * pantalla, el bucle duerme 1 ms como antes, porque hay trabajo que avanza a cada vuelta (el PDF, las miniaturas). Lo que no
 * avisa (un tic de una aplicacion, una orden lenta que termina) se ve como mucho 8 ms despues.
 * 'escritorio espera on|off' lo enciende o lo apaga (off = 1 ms, como antes). */
static struct tcb *volatile gui_espera_tcb;
static volatile int gui_espera_aviso;
int gui_espera_on = 1;
void gui_despierta(void)
{
    gui_espera_aviso = 1;
    __asm__ volatile ("" ::: "memory");
    struct tcb *t = gui_espera_tcb;
    if (t && t->state == THREAD_STATE_SLEEPING) t->sleep_until_ms = 0;
}
static void her_after_resize(uint32_t cw, uint32_t ch)
{
    for (int i = 0; i < her_num_windows; i++) {                  /* las ventanas siguen dentro de la pantalla */
        struct her_win_node *v = &her_windows[i];
        if (v->w > cw - 40u) v->w = cw * 3u / 4u;
        if (v->h > ch - 60u) v->h = ch * 3u / 4u;
        if (v->x + v->w > cw) v->x = cw - v->w;
        if (v->y + v->h > ch) v->y = ch - v->h;
        {                                                        /* SOMA_471_HZ_BARRA: dentro del area util */
            int32_t x = (int32_t)v->x, y = (int32_t)v->y, w = (int32_t)v->w, h = (int32_t)v->h;
            hz_encaja(hz_area_util(cw, ch), (int32_t)her_app_min_w(v->app), HER_MIN_H, &x, &y, &w, &h);
            v->x = (uint32_t)x; v->y = (uint32_t)y; v->w = (uint32_t)w; v->h = (uint32_t)h;
        }
    }
    hz_col_tras_resolucion(cw, ch);                              /* SOMA_476_HZ_COLUMNAS */
    if (g_mouse_x_s >= (int32_t)cw) g_mouse_x_s = (int32_t)cw - 1;
    if (g_mouse_y_s >= (int32_t)ch) g_mouse_y_s = (int32_t)ch - 1;
}
/* SOMA_800_ESCRITORIO_MEDIR: escritorio medir. La primera vez empieza (lo hace el escritorio en su siguiente vuelta); la segunda, el
 * informe. Devuelve la longitud del informe (0 si acaba de empezar) */
static const char *escm_nombre(int app) { return gui_app_title(app); }
/* SOMA_806_VUELTA_LENTA: para 'escritorio latencia' */
void gui_vl_texto(char *o, uint32_t max)
{
    static const char *const N[VL_N] = { "esperando al agente", "esperando a otro hilo que dibuja", "durmiendo", "recomponiendo el escritorio",
                                         "pintando ventanas", "volcando a la pantalla", "cediendo la CPU a otros hilos", "el resto (teclado, rat\303\263n, tics de las aplicaciones)" };
    uint32_t p = 0;
    #define VLP(t) do { const char *s_ = (t); while (s_ && *s_ && p + 1 < max) o[p++] = *s_++; o[p] = 0; } while (0)
    #define VLN(v) do { char b_[12]; int n_ = 0; uint32_t v_ = (v); do { b_[n_++] = (char)('0' + v_ % 10u); v_ /= 10u; } while (v_ && n_ < 11); while (n_ && p + 1 < max) o[p++] = b_[--n_]; o[p] = 0; } while (0)
    if (!max) return;
    o[0] = 0;
    if (!gui_vl_total) return;
    VLP("  la m\303\241s larga ("); VLN(gui_vl_total); VLP(" ms, hace "); VLN((uint32_t)((timer_get_uptime_ms() - gui_vl_cuando) / 1000u)); VLP(" s):");
    int k0 = 1;
    for (int k = 0; k < VL_N; ++k) {
        if (!gui_vl_ms[k]) continue;
        VLP(k0 ? " " : ", "); k0 = 0; VLP(N[k]); VLP(" "); VLN(gui_vl_ms[k]); VLP(" ms");
        if (k == VL_PINTA && gui_vl_app >= 0) { VLP(" (sobre todo "); VLP(gui_app_title(gui_vl_app)); VLP(", "); VLN(gui_vl_app_ms); VLP(" ms)"); }
        if (k == VL_RESTO && gui_vr_nom && gui_vr_ms) {              /* SOMA_811_RESTO_DONDE */
            VLP(" (sobre todo "); VLP(gui_vr_nom); VLP(", "); VLN(gui_vr_ms); VLP(" ms");
            if (gui_vr_app >= 0 && gui_vr_app != APP_DESKTOP) { VLP(", con "); VLP(gui_app_title(gui_vr_app)); VLP(" delante"); }
            else if (gui_vr_app == APP_DESKTOP) VLP(", sin ventana delante");          /* SOMA_815_RESTO_DESDE */
            if (gui_vr_desde) { VLP("; ven\303\255a de "); VLP(gui_vr_desde); }
            if (gui_vr_tecla >= 0) {
                VLP("; la \303\272ltima tecla: ");
                int t = gui_vr_tecla;
                if (t == 10 || t == 13) VLP("Intro"); else if (t == 27) VLP("Esc"); else if (t == 9) VLP("Tab"); else if (t == 8) VLP("Retroceso");
                else if (t == ' ') VLP("Espacio"); else if (t > 32 && t < 127) { char k[2] = { (char)t, 0 }; VLP(k); } else { VLP("c\303\263digo "); VLN((uint32_t)t); }
                if (gui_vr_tecla_app >= 0) { VLP(" en "); VLP(gui_vr_tecla_app == APP_DESKTOP ? "el escritorio" : gui_app_title(gui_vr_tecla_app)); }
            }
            if (gui_vr_clic) { VLP("; hubo un clic"); if (gui_vr_clic_app >= 0) { VLP(" en "); VLP(gui_vr_clic_app == APP_DESKTOP ? "el escritorio" : gui_app_title(gui_vr_clic_app)); } }
            VLP(")");
        }
    }
    if (k0) VLP(" sin nada que destaque");
    VLP("\n");
    #undef VLP
    #undef VLN
    gui_vl_total = 0; gui_vr_nom = 0; gui_vr_ms = 0; gui_vr_app = -1; gui_vr_desde = 0; gui_vr_tecla = -1; gui_vr_clic = 0;
}
uint32_t gui_escritorio_medir(char *out, uint32_t max)
{
    if (!out || !max) return 0;
    if (!g_escm.activa) { g_escm_pide = 1; gui_despierta(); out[0] = 0; return 0; }
    static struct esc_med m;                             /* una copia: el escritorio sigue escribiendo */
    m = g_escm; g_escm.activa = 0;
    m.volcado.n = fb_vol_n; m.volcado.suma_us = escm_us(fb_vol_ciclos); m.volcado.max_us = escm_us(fb_vol_max);
    m.volcado_px = fb_dirty_px - escm_px0;
    m.lat_completos = hz_lq_stat[1] - escm_lat0[0]; m.lat_barra = hz_lq_stat[0] - escm_lat0[1]; m.lat_al_dia = hz_lq_stat_dir - escm_lat0[2];   /* SOMA_801 */
    return escm_informe(&m, escm_ahora_us(), escm_nombre, out, max);
}
/* SOMA_801_LATIDO_JUSTO: escritorio raton X Y [rueda N] (para las pruebas y make banco-escritorio): lleva el puntero a (X, Y) y gira la
 * rueda N muescas (+ = hacia arriba), entregandolo como un raton USB: pasa por el camino de siempre (resaltados, la rueda de la
 * ventana que esta debajo) */
/* SOMA_1304_RUEDA: escritorio rueda dedos N: dos dedos que recorren N muescas en medio segundo y se levantan (desde el hilo de la orden) */
void gui_dedos_ve(int32_t muescas)
{
    int32_t van = 0; mouse_rueda_prueba(0, 1);
    for (int k = 1; k <= 40; k++) { const int32_t h = (int32_t)((int64_t)muescas * 65536 * k / 40); mouse_rueda_prueba(h - van, 0); van = h; gui_despierta(); thread_sleep(12); }
    mouse_rueda_prueba(0, 2); gui_despierta();
}
void gui_raton_ve(int32_t x, int32_t y, int rueda)
{
    int32_t dx = x - g_mouse_x_s, dy = y - g_mouse_y_s;
    mouse_inject(dx, -dy, 0, rueda);
}
#include "gui_banco.c"           /* SOMA_1601_BANCO: lo que el banco del escritorio lee y mueve (escritorio banco) */
int gui_stress_request(int n, char *out, uint32_t max)
{
    if (!gui_desktop_live || !out || max < 64) return -1;
    if (n < 1) n = 1;
    if (n > 200) n = 200;
    gui_stress_out = out; gui_stress_max = max; out[0] = 0;
    gui_stress_done = 0; gui_stress_n = n;
    for (int t = 0; t < 1200 && !gui_stress_done; ++t) thread_sleep(100);
    if (!gui_stress_done) { gui_stress_n = 0; return -2; }
    return 0;
}


/* SOMA_PARCHE_PORTAPAPELES: atajos globales del portapapeles. Devuelve 1 si la tecla se ha consumido. */
static void soma_clip_agent(int op)
{
    if (op == CLIP_OP_PASTE) {
        uint32_t n = 0; const char *t = clip_text(&n);
        if (!t || n == 0) { clip_toast("El portapapeles est\303\241 vac\303\255o"); return; }
        char one[2] = { 0, 0 }; uint32_t put = 0;
        for (uint32_t i = 0; i < n && put < 1500; i++) {
            char ch = t[i];
            if (ch == '\n' || ch == '\r' || ch == '\t') ch = ' ';
            if ((uint8_t)ch < 32) continue;
            one[0] = ch; agent_global_insert_str(one); put++;      /* los bytes UTF-8 pasan tal cual */
        }
        clip_toast("Pegado en la barra del agente");
        return;
    }
    if (agent_global_len == 0) { clip_toast("La barra del agente est\303\241 vac\303\255a"); return; }
    clip_set_text(agent_global_cmd, agent_global_len);
    if (op == CLIP_OP_CUT) { agent_global_len = 0; agent_global_cursor = 0; agent_global_cmd[0] = '\0'; clip_toast("Texto cortado"); }
    else clip_toast("Texto copiado");
}

static int soma_clip_apply(int op)
{
    if (agent_global_focus) { soma_clip_agent(op); return 1; }
    switch (current_app) {
    case APP_NOTEPAD:      return notepad_clip_op(op);
    case APP_IMAGE_VIEWER: return imgview_clip_op(op);
    case APP_PDF:          return pdfview_clip_op(op);   /* PARCHE 088 */
    case APP_CODER_APP:    if (coder_app_clip_op(op)) { her_refresh_all(); fb_present(); return 1; } return 0;   /* PARCHE 093 */
    case APP_PAINT:        return paint_clip_op(op);
    case APP_FILE_MANAGER: return fm_clip_op(op);
    case APP_AGENT_MEMORY: if (memview_clip_op(op)) { her_refresh_all(); fb_present(); } return 1;   /* SOMA_283_MEMORIA_APP: los campos de la memoria */
    case APP_AGENT_CHAT:   if (chat_clip_op(op)) { her_refresh_all(); fb_present(); } return 1;   /* SOMA_285_CHAT */
    case APP_CORREO:       if (correo_clip_op(op)) { her_refresh_all(); fb_present(); return 1; } return 0;   /* SOMA_295_CORREO */
    case APP_HOJA:         if (hoja_gui_clip_op(op)) { her_refresh_all(); fb_present(); } return 1;   /* SOMA_359_HOJA_VENTANA */
    case APP_DOCUMENTO:    if (doc_gui_clip_op(op)) { her_refresh_all(); fb_present(); } return 1;   /* SOMA_368_DOCUMENTOS */
    case APP_SSH:          if (ssh_app_clip_op(op)) { her_refresh_all(); fb_present(); return 1; } return 0;   /* SOMA_370_SSH: sin seleccion, Ctrl+C va al equipo */
    case APP_VPN:          if (vpn_app_clip_op(op)) { her_refresh_all(); fb_present(); } return 1;   /* SOMA_371_VPN: los campos y el .conf pegado */
    case APP_MEGADRIVE:    if (md_app_clip_op(op)) { her_refresh_all(); fb_present(); } return 1;   /* SOMA_372_MEGADRIVE: la ruta de la ROM */
    case APP_DESCARGAS:    if (gestor_app_clip_op(op)) { her_refresh_all(); fb_present(); } return 1;   /* SOMA_733_GESTOR_DESCARGAS: pegar una direccion */
    case APP_MODELADO:     if (m3d_gui_clip_op(op)) { her_refresh_all(); fb_present(); } return 1;     /* SOMA_813_MODELADO_3D: pegar en la barra, copiar la pieza */
    case APP_OBSERVATORIO: if (obs_gui_clip_op(op)) { her_refresh_all(); fb_present(); } return 1;   /* SOMA_1065_OBS_APP: el Observatorio */
    case APP_SOMAPC: if (pc_app_clip_op(op)) { her_refresh_all(); fb_present(); } return 1;   /* SOMA_1203_PC_VENTANA: SOMA PC */
    case APP_SOMAMAC: (void)op; return 1;   /* SOMA_1224_MAC_VENTANA: SOMA MAC: el portapapeles es el del Mac */
    case APP_NEOEST: if (neo_est_clip_op(op)) { her_refresh_all(); fb_present(); } return 1;   /* SOMA_1411_NEOGEO_ESTUDIO: Crear juegos */
    case APP_CALCULADORA:  if (calc_app_clip_op(op)) { her_refresh_all(); fb_present(); } return 1;   /* SOMA_373_MATEMATICO: la entrada; sin seleccion, Ctrl+C copia el resultado */
    case APP_MINERO:       if (minero_gui_clip_op(op)) { her_refresh_all(); fb_present(); } return 1;   /* SOMA_415_MINERO: Ctrl+C copia lo elegido, Ctrl+V lo pega aqui */
    case APP_RED:          if (red_gui_clip_op(op)) { her_refresh_all(); fb_present(); } return 1;    /* SOMA_437_RED */
    case APP_WIKI:         if (wiki_gui_clip_op(op)) { her_refresh_all(); fb_present(); } return 1;   /* SOMA_438_WIKIPEDIA */
    case APP_PARTITURA:    if (partitura_gui_clip_op(op)) { her_refresh_all(); fb_present(); } return 1;   /* SOMA_451_PARTITURAS: las barras de texto */
    case APP_COMPRESOR:    if (arc_gui_clip_op(op)) { her_refresh_all(); fb_present(); } return 1;   /* SOMA_460_COMPRESOR: los campos de los dialogos */
    case APP_MONTAJE:      if (montaje_gui_clip_op(op)) { her_refresh_all(); fb_present(); } return 1;   /* SOMA_624_MONTAJE_APP */
    case APP_PRESENTA:     if (pres_gui_clip_op(op)) { her_refresh_all(); fb_present(); } return 1;     /* SOMA_633_PRES_VENTANA */
    case APP_YOUTUBE:      if (youtube_clip_op(op)) { her_refresh_all(); fb_present(); } return 1;   /* SOMA_250_YOUTUBE: la caja de busqueda */
    case APP_LAYOUT:       if (layout_clip_op(op)) { her_refresh_all(); fb_present(); } return 1;     /* SOMA_254: ruta y descripcion del Maquetador */
    case APP_WEB_BROWSER: {                              /* SOMA_818_SELECCION: copiar el texto seleccionado, cortar y pegar: los resuelve el navegador */
        int browser_clip_op(int op);
        browser_clip_op(op); her_refresh_all(); fb_present();
        return 1; }
    case APP_TERMINAL_SHELL:
        if (op == CLIP_OP_PASTE && clip_overlay_active() == 0 && clip_kind() != CLIP_NONE) {
            struct term_edit ted = { cur_cmd, &cur_cmd_len, &cur_cursor_pos, sizeof(cur_cmd) };
            term_key((char)22, &ted);
            return 1;
        }
        return op == CLIP_OP_CUT ? 1 : 0;                /* Ctrl+C / Ctrl+V los resuelve el propio terminal */
    case APP_DESKTOP:
        clip_toast("Abre una aplicaci\303\263n para usar el portapapeles");
        return 1;
    default:
        clip_toast("Esta aplicaci\303\263n no usa el portapapeles");
        return 1;
    }
}

static int soma_clip_gui_key(char c)
{
    if (clip_overlay_active()) {
        if (clip_overlay_key(c)) {
            if (current_app == APP_TERMINAL_SHELL && !agent_global_focus) {
                struct term_edit ted = { cur_cmd, &cur_cmd_len, &cur_cursor_pos, sizeof(cur_cmd) };
                term_key((char)22, &ted);
            } else soma_clip_apply(CLIP_OP_PASTE);
        }
        return 1;
    }
    if (c == 25) { clip_overlay_open(); return 1; }       /* Ctrl+Y: historial */
    if (c == 3) return soma_clip_apply(CLIP_OP_COPY);
    if (c == 24) return soma_clip_apply(CLIP_OP_CUT);
    if (c == 22) return soma_clip_apply(CLIP_OP_PASTE);
    return 0;
}

#if defined(__x86_64__)
/* SOMA_221_RESCATE: ya en el bucle del escritorio, con su pila normal: se cierra la ventana de la aplicacion rescatada. */
static void her_rc_khex(uint64_t v) { char b[19]; b[0] = '0'; b[1] = 'x'; for (int i = 0; i < 16; ++i) b[2 + i] = "0123456789abcdef"[(v >> (60 - 4 * i)) & 15]; b[18] = 0; kprint(b); }
static void her_after_rescue(void)
{
    fb_clip_sin_limite();                                   /* SOMA_519_TAPADAS: tambien quita el limite del recorte */
    fb_clip_ventana_quita();                                /* SOMA_947_VENTANA_RECORTADA */
    her_in_refresh = 0; her_dragging = 0; her_resizing = 0;
    acct_set_owner(ACCT_DESKTOP);
    her_rescues++;
    enum app_mode app = (enum app_mode)her_rescue_app;
    const char *name = gui_app_title((int)app);
    her_rescue_msg[0] = 0; her_rc_cat(name);
    if (her_rescue_kind == 2) her_rc_cat(" no respondia (10 s sin soltar el procesador) y se ha cerrado");
    else {
        her_rc_cat(" ha fallado (");
        her_rc_cat(her_rescue_vec == 14 ? "acceso a memoria no v\303\241lido" : her_rescue_vec == 13 ? "fallo de protecci\303\263n" : her_rescue_vec == 6 ? "instrucci\303\263n no v\303\241lida" : her_rescue_vec == 0 ? "divisi\303\263n por cero" : "pila desbordada");
        her_rc_cat(") y se ha cerrado");
    }
    kprint("\n[ESCRITORIO] "); kprint(her_rescue_msg); kprint(" | rip "); her_rc_khex(her_rescue_rip);
    if (her_rescue_vec == 14) { kprint(" direccion "); her_rc_khex(her_rescue_addr); }
    kprint(" | rescate "); kprint_dec(her_rescues); kprint(" de "); kprint_dec(HER_RESCUE_MAX); kprint("\n");
    /* SOMA_391_RESCATE_SANO: el rescate solo vale si lo que fallo no ha estropeado la memoria del nucleo. Si el monticulo esta danado,
     * seguir es peor que parar: el siguiente kmalloc o kfree escribiria encima de datos de otro (archivos, la red, otra ventana). Con el
     * rescate ya desarmado, ud2 lleva al informe de panico normal (pantalla y serie). */
    if (kheap_check() != 0) {
        kprint("[ESCRITORIO] tras el fallo, la memoria del nucleo esta danada: el sistema se detiene para no estropear tus datos\n");
        __builtin_trap();
    }
    int slot = 0, w = -1;
    for (int i = her_num_windows - 1; i >= 0; --i) if (her_windows[i].app == app) { w = i; break; }   /* la de arriba de esa aplicacion */
    if (w >= 0) {
        slot = her_windows[w].term_slot;
        her_minimize_window(w);                                    /* fuera de la pantalla sin llamar a la aplicacion */
        for (int i = her_min_count - 1; i >= 0; --i)
            if (her_minimized[i].app == app && her_minimized[i].term_slot == slot) {
                for (int j = i; j < her_min_count - 1; ++j) her_minimized[j] = her_minimized[j + 1];
                --her_min_count; break;
            }
    }
    (void)slot;
    her_hint_msg = her_rescue_msg; her_hint_until = timer_get_uptime_ms() + 7000u;
    her_rescuing = 0;
}
#endif

int cmd_vsoma(const char *args, char *out_buf, uint32_t max_out)
{
    (void)out_buf; (void)max_out;
    while (*args == ' ') args++;

    uint32_t target_w = FB_RES_FHD_W;
    uint32_t target_h = FB_RES_FHD_H;

    if (args[0] == '8' || (args[0] == 's' && args[1] == 'v')) {
        target_w = FB_RES_SVGA_W; target_h = FB_RES_SVGA_H;
    } else if (args[0] == '7' || (args[0] == '1' && args[1] == '2')) {
        target_w = FB_RES_HD_W; target_h = FB_RES_HD_H;
    }

    if (fb_set_mode(target_w, target_h) != 0) {
        kprint("[VSOMA ERROR] No se pudo activar modo grafico.\n");
        return 1;
    }

    uint32_t cur_w = fb_get_width();
    uint32_t cur_h = fb_get_height();

    /* uint32_t side_w = 0; */
    uint32_t win_x = HER_CLI_X(her_win_x);
    uint32_t win_y = HER_CLI_Y(her_win_y);
    uint32_t win_w = HER_CLI_W(her_win_w);
    uint32_t win_h = HER_CLI_H(her_win_h);

    uint32_t max_visible_terminal = (win_h - 60) / 15;

    g_live_win_x = win_x; g_live_win_y = win_y;
    g_live_win_w = win_w; g_live_win_h = win_h;
    g_live_ready = 1;
    vfs_live_hook = gui_live_file_hook;

    agent_log_count = 0;
    agent_global_scroll = 0;
    agent_global_focus = 1;
    log_add(agent_log, &agent_log_count, 0, "[SOMA AI AGENT]: Interfaz conversacional activa.", COLOR_CYAN, (win_w - 32)/8);

    thread_preempt_point();                                 /* SOMA_1640_USB_AVISA: preparar el escritorio es un turno largo: entre paso y paso, lo que no espera (el sonido) pasa delante */
    term_init_banner(max_visible_terminal);
    browser_init();
    fm_init();
    thread_preempt_point();
    imgview_init();
    notepad_init();
    memview_init();
    chat_init();                                                /* SOMA_285_CHAT */
    hz_barra_auto = 1;                                      /* SOMA_938_BARRA_ESCONDIDA: lo de siempre (escritorio.conf puede decir «BARRAMODO fija») */
    her_desk_load();
    thread_preempt_point();
    mouse_tactil_zona_pon(gui_tactil_zona);                 /* SOMA_910_TACTIL_DESLIZA */

    current_app = APP_DESKTOP;
    her_dragging = 0; her_resizing = 0;
    her_last_anim = timer_get_uptime_ms();
    {
        uint32_t _w = fb_get_width(), _h = fb_get_height();
        her_win_w = _w > 800 ? 720 : (_w > 400 ? _w - 80 : _w);
        her_win_h = _h > 600 ? 480 : (_h > 300 ? _h - 120 : _h);
        her_win_esquina(_w, _h, 0);
    }
    HER_SYNC_WIN();
    agent_global_focus = 1;
    render_desktop();
    thread_preempt_point();
    fb_present_full();
    thread_preempt_point();
    settings_load();                                        /* PARCHE 085: transparencia y fuente guardadas */
    acc_carga();                                            /* SOMA_601_ACCESIBILIDAD: contraste, lupa, teclas pegajosas, lector */
    if (g_pending_app != APP_DESKTOP) {
        enum app_mode pa = g_pending_app; g_pending_app = APP_DESKTOP;
        her_open_app(pa, cur_w, cur_h);
        HER_SYNC_WIN();
        agent_global_focus = 0;
        her_refresh_all();
        fb_present_full();
    }

    mouse_x = (int32_t)cur_w / 2;
    mouse_y = (int32_t)cur_h / 2;
    mouse_init();
    (void)console_take_super();                             /* SOMA_168B_ORBE: pulsaciones de antes de la GUI no cuentan */
    (void)console_take_help();                              /* SOMA_294_AYUDA: F1 de antes tampoco */
    thread_preempt_point();
    her_ayuda_arranque();                                   /* SOMA_294_AYUDA; SOMA_490_HZ_SIN_CONSEJOS: la ayuda empieza cerrada */
    mouse_erase_cursor();
    fb_present();
    thread_preempt_point();

    cur_cmd_len = 0;
    cur_cursor_pos = 0;
    for (uint32_t i = 0; i < sizeof(cur_cmd); ++i) cur_cmd[i] = '\0';

    int cursor_visible = 1;
    uint64_t last_cursor_time = timer_get_uptime_ms();
    uint64_t last_clock_time = timer_get_uptime_ms();

    while (1) {
        {   /* SOMA_800_ESCRITORIO_MEDIR: lo que trabajo la vuelta anterior (desde su principio, sin lo que durmio) */
            static uint64_t vt; uint64_t c = tmp_tsc();
            if (g_escm_pide) { g_escm_pide = 0; escm_reinicia(&g_escm, escm_ahora_us()); fb_vol_ciclos = 0; her_vl_vol0 = 0;   /* SOMA_811: sin esto, la vuelta salia con el volcado dado la vuelta */ fb_vol_max = 0; fb_vol_n = 0; escm_px0 = fb_dirty_px; escm_lat0[0] = hz_lq_stat[1]; escm_lat0[1] = hz_lq_stat[0]; escm_lat0[2] = hz_lq_stat_dir; g_escm.activa = 1; vt = 0; }
            if (g_escm.activa && vt && c > vt) { uint64_t tr = c - vt; escm_vuelta(&g_escm, escm_us(tr > her_dormido ? tr - her_dormido : 0)); }
            vt = c; her_dormido = 0;
        }
        gui_vuelta_ms = timer_get_uptime_ms();                 /* SOMA_816_RATON_PRIMERO: el escritorio esta vivo */
        gui_rescate_paron();                                   /* SOMA_816: 'escritorio rescate prueba' */
        /* SOMA_929_TRANSICION: el logo de arranque sigue a la vista (fb.c no vuelca) hasta que hay pintado lo que toca; la
         * bienvenida y la contrasena (en la primera vuelta) lo hacen desde sus bucles; si no, aqui, al escritorio. SOMA_930: despues de la
         * medida y del aviso de vida (816), que las pruebas 811/812/816 esperan al principio de la vuelta */
        fb_arranque_tick();
        {   /* SOMA_515_FLUIDEZ: cuanto tarda cada vuelta del escritorio (lo que no responde el raton): 'escritorio latencia' */
            uint64_t ahora = timer_get_uptime_ms();
            VRM("la espera del final");                                /* SOMA_811_RESTO_DONDE */
            if (gui_lat_ult) { uint32_t d = (uint32_t)(ahora - gui_lat_ult); if (d > gui_lat_max) gui_lat_max = d; if (d >= 100u) gui_lat_lentas++; gui_lat_vueltas++;
                uint32_t dv = her_vl_t0 ? escm_us(tmp_tsc() - her_vl_t0) / 1000u : d;   /* SOMA_806: con el mismo reloj que las partes */
                if (dv > gui_vl_total) {                               /* SOMA_806_VUELTA_LENTA: la mas larga, y en que se fue */
                    d = dv;
                    her_vl[VL_VUELCA] = fb_vol_ciclos - her_vl_vol0;
                    uint32_t suma = 0;
                    for (int k = 0; k < VL_RESTO; ++k) { gui_vl_ms[k] = escm_us(her_vl[k]) / 1000u; suma += gui_vl_ms[k]; }
                    gui_vl_ms[VL_RESTO] = d > suma ? d - suma : 0;
                    gui_vl_total = d; gui_vr_nom = her_vr_nom; gui_vr_ms = escm_us(her_vr_max) / 1000u; gui_vr_app = her_vr_app; gui_vr_desde = her_vr_desde; gui_vr_tecla = her_vr_m_tecla; gui_vr_tecla_app = her_vr_m_tecla_app; gui_vr_clic = her_vr_m_clic; gui_vr_clic_app = her_vr_m_clic_app; gui_vl_app = her_vl_app; gui_vl_app_ms = escm_us(her_vl_app_c) / 1000u; gui_vl_cuando = ahora;
                } }
            gui_lat_ult = ahora;
            for (int k = 0; k < VL_N; ++k) her_vl[k] = 0;              /* SOMA_806 */
            her_vl_app = -1; her_vl_app_c = 0; her_vl_vol0 = fb_vol_ciclos; her_vl_t0 = tmp_tsc(); her_vr_empieza();
        }
        acct_set_owner(ACCT_DESKTOP);   /* PARCHE 089: el bucle y la animacion son del escritorio; cada aplicacion se cuenta al dibujarse y al recibir eventos */
        hz_tema_app(current_app);       /* SOMA_502_TEMA: lo que dibuje directamente la aplicacion activa, con su tema */
        g_gui_loop_on = 1;
        gui_espera_aviso = 0;                                   /* SOMA_560_ESCRITORIO_ESPERA: lo que llegue desde aqui despierta la espera del final */
        gui_espera_tcb = thread_current();
        { struct tcb *gt = thread_current(); if (gt) g_gui_tid = gt->tid; }   /* PARCHE 098 */
        { struct tcb *gt = thread_current(); if (gt) g_turn_gui_tid = gt->tid; }   /* SOMA_248_DOC */
#if defined(__x86_64__)
        if (__builtin_setjmp(her_jb)) {                         /* SOMA_221_RESCATE: vuelta desde una aplicacion colgada o averiada */
            her_after_rescue();
            HER_SYNC_WIN(); her_refresh_all(); fb_present();
        }
        her_jb_armed = 1;
#endif
        { extern void shell_lock_drop(void); shell_lock_drop(); }             /* PARCHE 100 */
        VRM("el principio de la vuelta");
        gui_soma_service(mouse_x, mouse_y);
        VRM("el servicio de SOMA");
        if (g_gui_req) {                /* PARCHE 091: el agente pide la pantalla; se la cedemos en este punto seguro */
            g_gui_grant = 1;
            while (g_gui_req && g_agent_thr_on) her_duerme_agente(1);   /* SOMA_800: esperar el turno del agente no es trabajo (SOMA_806: y se cuenta aparte) */
            g_gui_grant = 0;
            HER_SYNC_WIN(); her_refresh_all(); fb_present();
        }
        if (g_turn_req) {               /* SOMA_248_DOC: otro hilo dibuja fuera de pantalla (documentos) */
            { uint64_t tt = tmp_tsc(); gui_turn_service(); her_vl[VL_TURNO] += tmp_tsc() - tt; }   /* SOMA_806 */
            HER_SYNC_WIN(); her_refresh_all(); fb_present();
        }
        VRM("el turno del agente o de otro hilo");
        if (current_app == APP_SETTINGS && !her_dragging && !her_resizing && settings_tick()) {   /* SOMA_175C: Ajustes > Redes al dia */
            HER_SYNC_WIN(); her_pinta_app(APP_SETTINGS); fb_present();   /* SOMA_175C2: solo su ventana (antes */
        }                                                                                         /* se recomponia todo el escritorio) */
        if (current_app == APP_DISCOS && !her_dragging && !her_resizing && discos_gui_tick()) {   /* SOMA_331_DISCOS: progreso de lo que se esta escribiendo */
            HER_SYNC_WIN(); her_pinta_app(APP_DISCOS); fb_present();
        }
        if (current_app == APP_AGENTS && !her_dragging && !her_resizing && agentes_gui_tick()) {   /* SOMA_338_AGENTES: la mision en curso, al momento */
            HER_SYNC_WIN(); her_pinta_app(APP_AGENTS); fb_present();
        }
        VRM("los tics de Ajustes, Discos y Agentes");
        if (current_app == APP_CONTACTOS && !her_dragging && !her_resizing && contactos_gui_tick()) {   /* SOMA_357_CONTACTOS: voz, fotos que llegan, miniaturas */
            HER_SYNC_WIN(); her_pinta_app(APP_CONTACTOS); fb_present();
        } else if (current_app != APP_CONTACTOS) (void)contactos_tick();
        VRM("el tic de Contactos");
        if (current_app == APP_WIKI && !her_dragging && !her_resizing && wiki_gui_tick()) {    /* SOMA_438_WIKIPEDIA: el articulo y sus imagenes, la descarga */
            HER_SYNC_WIN(); her_pinta_app(APP_WIKI); fb_present();
        }
        VRM("el tic de Wikipedia");
        if (current_app == APP_PARTITURA && !her_dragging && !her_resizing && partitura_gui_tick()) {   /* SOMA_451_PARTITURAS: lo que suena y la grabacion */
            HER_SYNC_WIN(); her_pinta_app(APP_PARTITURA); fb_present();
        } else if (current_app != APP_PARTITURA) {
            if (partitura_gui_ocupada() && her_find_window(APP_PARTITURA) < 0) {   /* cerrada (no minimizada) mientras tocaba: se para */
                int min = 0; for (int q = 0; q < her_min_count; q++) if (her_minimized[q].app == APP_PARTITURA) min = 1;
                if (!min) partitura_gui_cierra();
            }
            (void)partitura_gui_tick();
        }
        VRM("el tic de Partituras");
        if (current_app == APP_COMPRESOR && !her_dragging && !her_resizing && arc_gui_tick()) {   /* SOMA_460_COMPRESOR: el progreso y el final del trabajo */
            HER_SYNC_WIN(); her_pinta_app(APP_COMPRESOR); fb_present();
        } else if (current_app != APP_COMPRESOR) (void)arc_gui_tick();
        VRM("el tic del Compresor");
        if (current_app == APP_MONTAJE && !her_dragging && !her_resizing && montaje_gui_tick()) {   /* SOMA_624_MONTAJE_APP: vista previa, miniaturas, exportar */
            HER_SYNC_WIN(); montaje_gui_parcial(); her_pinta_app(APP_MONTAJE); fb_present();   /* SOMA_949_MONTAJE_AGIL */
        } else if (current_app != APP_MONTAJE) {
            static int mj_abierta;                               /* cerrada (no apartada): la vista previa suelta el decodificador */
            int hay = her_find_window(APP_MONTAJE) >= 0;
            if (!hay) for (int q = 0; q < her_min_count; q++) if (her_minimized[q].app == APP_MONTAJE) hay = 1;
            if (mj_abierta && !hay) montaje_gui_cierra();
            mj_abierta = hay;
        }
        VRM("el tic de Montaje");
        if (current_app == APP_PRESENTA && !her_dragging && !her_resizing && pres_gui_tick()) {   /* SOMA_633_PRES_VENTANA: cursor, cambios de la orden, autoguardado */
            HER_SYNC_WIN(); her_pinta_app(APP_PRESENTA); fb_present();
        } else if (current_app != APP_PRESENTA) {
            static int pr_abierta;                               /* cerrada: suelta las miniaturas y el lienzo */
            int hay = her_find_window(APP_PRESENTA) >= 0;
            if (!hay) for (int q = 0; q < her_min_count; q++) if (her_minimized[q].app == APP_PRESENTA) hay = 1;
            if (pr_abierta && !hay) pres_gui_cierra();
            pr_abierta = hay;
        }
        VRM("el tic de Presentaciones");
        if (current_app == APP_RED && !her_dragging && !her_resizing && red_gui_tick()) {     /* SOMA_437_RED: el radar y los equipos que aparecen */
            HER_SYNC_WIN(); her_pinta_app(APP_RED); fb_present();
        }
        if (current_app == APP_HOJA && !her_dragging && !her_resizing && hoja_gui_tick()) {   /* SOMA_359_HOJA_VENTANA: avisos y cambios hechos con la orden `hoja` */
            HER_SYNC_WIN(); her_pinta_app(APP_HOJA); fb_present();
        }
        VRM("los tics de Red y Hoja");
        if (current_app == APP_MEGADRIVE && !her_dragging && !her_resizing && md_app_tick()) {   /* SOMA_372_MEGADRIVE: el cuadro nuevo del juego */
            HER_SYNC_WIN(); if (!HER_MIDE(APP_MEGADRIVE, md_app_render_rapido(win_x, win_y, win_w, win_h))) { if (!her_md_parcial(win_x, win_y, win_w, win_h)) her_pinta_app(APP_MEGADRIVE); } else if (her_es_arriba(APP_MEGADRIVE, win_x, win_y, win_w, win_h)) { her_md_pinto(); hz_lq_arriba_pintada(timer_get_uptime_ms()); }   /* SOMA_808 */   /* SOMA_801: el cuadro del juego, tambien */   /* SOMA_743: solo la imagen, si es lo unico que cambio */
            if (md_app_sincro()) { uint64_t r0 = arch_cycle_counter(); (void)fb_espera_retrazo(); md_app_retrazo(arch_cycle_counter() - r0); }   /* SOMA_725_CONSOLAS_REVISION: el cuadro, sin cortes (SOMA_796_CAMINO: y lo que tarda, para medir) */
            fb_present();
        }
        VRM("el cuadro de la Juegoteca");
        if (current_app == APP_DESCARGAS && !her_dragging && !her_resizing && gestor_app_tick()) {   /* SOMA_733_GESTOR_DESCARGAS: el avance */
            HER_SYNC_WIN(); her_pinta_app(APP_DESCARGAS); fb_present();
        }
        VRM("el tic de Descargas");
        if (current_app == APP_MODELADO && !her_dragging && !her_resizing && m3d_gui_tick()) {   /* SOMA_813_MODELADO_3D: la IA trabaja o ha terminado */
            HER_SYNC_WIN(); her_pinta_app(APP_MODELADO); fb_present();
        }
        VRM("el tic de Modelado 3D");
        if (current_app == APP_SOMAPC && !her_dragging && !her_resizing && pc_app_tick()) {   /* SOMA_1203_PC_VENTANA: SOMA PC */
            HER_SYNC_WIN(); her_pinta_app(APP_SOMAPC); fb_present();
        }
        if (current_app == APP_SOMAMAC && !her_dragging && !her_resizing && mac_app_tick()) {   /* SOMA_1224_MAC_VENTANA: SOMA MAC */
            HER_SYNC_WIN(); her_pinta_app(APP_SOMAMAC); fb_present();
        }
        if (current_app == APP_NEOEST && !her_dragging && !her_resizing) {   /* SOMA_1411_NEOGEO_ESTUDIO: Crear juegos */
            g_neoest_delante = 1;
            int e = neo_est_tick();
            if (e) {
                int32_t q[4]; HER_SYNC_WIN();
                if (e == 2 && her_es_arriba(APP_NEOEST, win_x, win_y, win_w, win_h) && !dock_pisa(&her_windows[her_num_windows - 1]) && !hz_barra_pisa(&her_windows[her_num_windows - 1]) && HER_MIDE(APP_NEOEST, neo_est_render_rapido(win_x, win_y, win_w, win_h, q))) {   /* solo la imagen del juego */
                    (void)fb_tr_fuerza(q[0], q[1], q[2], q[3]); hz_lq_arriba_pintada(timer_get_uptime_ms()); her_ca_sigue(&her_windows[her_num_windows - 1]);
                } else her_pinta_app(APP_NEOEST);
                if (neo_est_jugando()) (void)fb_espera_retrazo();
                fb_present();
            }
        } else if (g_neoest_delante && current_app != APP_NEOEST) { g_neoest_delante = 0; neo_est_fuera(); }   /* otra ventana delante: guarda y para */
        if (current_app == APP_OBSERVATORIO && !her_dragging && !her_resizing && obs_gui_tick()) {   /* SOMA_1065_OBS_APP: el Observatorio */
            HER_SYNC_WIN(); her_pinta_app(APP_OBSERVATORIO); fb_present();
        }
        VRM("el tic del Observatorio");
        if (current_app == APP_CALCULADORA && !her_dragging && !her_resizing && calc_app_tick()) {   /* SOMA_373_MATEMATICO: el resultado del hilo de calculo */
            HER_SYNC_WIN(); her_pinta_app(APP_CALCULADORA); fb_present();
        }
        if (current_app == APP_MINERO && !her_dragging && !her_resizing && minero_gui_tick()) {   /* SOMA_415_MINERO: la carpeta leida y el progreso de la copia */
            HER_SYNC_WIN(); her_pinta_app(APP_MINERO); fb_present();
        }
        if (current_app == APP_VPN && !her_dragging && !her_resizing && vpn_app_tick()) {   /* SOMA_371_VPN: el estado del tunel y los contadores */
            HER_SYNC_WIN(); her_pinta_app(APP_VPN); fb_present();
        }
        if (!her_dragging && !her_resizing && ssh_app_tick() && current_app == APP_SSH) {   /* SOMA_370_SSH: la salida del equipo (la sesion sigue aunque la ventana no este delante) */
            HER_SYNC_WIN(); her_pinta_app(APP_SSH); fb_present();
        }
        VRM("los tics de Calculadora, Minero, VPN y SSH");
        if (current_app == APP_DOCUMENTO && !her_dragging && !her_resizing && doc_gui_tick()) {   /* SOMA_368_DOCUMENTOS: avisos, la IA y cambios hechos con la orden `documento` */
            HER_SYNC_WIN(); her_pinta_app(APP_DOCUMENTO); fb_present();
        }
        if (current_app == APP_DOCUMENTO) {                              /* SOMA_455_VINCULOS: un vinculo que se pidio abrir (Ctrl+clic, el menu) */
            const char *u = doc_gui_url_pendiente();
            if (u) {
                static char url_doc[2048]; uint32_t k = 0; while (u[k] && k + 1 < sizeof url_doc) { url_doc[k] = u[k]; k++; } url_doc[k] = 0;
                if ((url_doc[0] | 32) == 'm' && (url_doc[1] | 32) == 'a' && url_doc[6] == ':') gui_open_correo();   /* mailto: el correo */
                else gui_open_browser(url_doc);
            }
        }   /* la voz se guarda y las fotos de la nube llegan aunque la ventana no este delante */
        if (current_app == APP_NOTICIAS && !her_dragging && !her_resizing) {   /* SOMA_337_NOTICIAS: titulares y resumen al llegar */
            int ntk = noticias_gui_tick();
            if (ntk == 3) {                                     /* SOMA_432_NOTICIAS_ENLACE: ya se sabe la direccion de la noticia en el medio */
                char url[NT_URL]; const char *u = noticias_gui_url(); uint32_t k = 0; while (u[k] && k + 1 < sizeof url) { url[k] = u[k]; k++; } url[k] = 0;
                her_open_app(APP_WEB_BROWSER, cur_w, cur_h); HER_SYNC_WIN(); browser_load_url(url); her_refresh_all(); fb_present();
            } else if (ntk) { HER_SYNC_WIN(); her_pinta_app(APP_NOTICIAS); fb_present(); }
        }
        VRM("los tics de Documentos y Noticias");
        {   /* SOMA_333_SALIDA: lo que imprime el programa que lanzo el programador (se recoge aunque su ventana no este delante) */
            static uint64_t cr_t, cr_full; uint64_t t = timer_get_uptime_ms();
            if (t - cr_t >= 50 && !her_dragging && !her_resizing) {
                cr_t = t;
                int cr = coder_app_tick();
                if (cr && current_app == APP_CODER_APP) { HER_SYNC_WIN(); her_pinta_app(APP_CODER_APP); fb_present(); }
                else if (cr == 1 && t - cr_full >= 250) { cr_full = t; HER_SYNC_WIN(); her_refresh_all(); fb_present(); }
            }
        }
        VRM("el tic del Programador");
        if (tbg_state == 2) {           /* SOMA_175B3: termino una orden lenta del terminal */
            int old_slot = her_term_live;
            if (her_tbg_slot > 0 && her_tbg_slot < 16 && her_term_sessions[her_tbg_slot].used)
                (void)term_ui_select(her_tbg_slot);
            else (void)term_ui_select(0);
            if (tbg_live) {                 /* SOMA_237: el ultimo prompt de python (">>> ", "... ") ya no pide nada */
                while (tbg_n >= 4 && (tbg_cap[tbg_n - 4] == '>' || tbg_cap[tbg_n - 4] == '.') && tbg_cap[tbg_n - 2] == tbg_cap[tbg_n - 4] &&
                       tbg_cap[tbg_n - 3] == tbg_cap[tbg_n - 4] && tbg_cap[tbg_n - 1] == ' ') tbg_n -= 4;
                tbg_cap[tbg_n] = 0;
            }
            if (!tbg_show() && !tbg_live) term_print("(la orden no mostro nada)");
            {   /* SOMA_648_AYUDA: la orden que propone la ayuda queda escrita en la linea (si no se ha empezado a escribir otra) */
                extern const char *ayuda_toma_sugerencia(void);
                const char *sg = ayuda_toma_sugerencia();
                if (sg[0] && cur_cmd_len == 0 && (her_tbg_slot <= 0 || her_tbg_slot == her_term_live))
                    term_set_sugerencia(sg, tbg_cmd[6] == '-' && tbg_cmd[7] == '-');   /* atenuada en la linea: Tab la escribe (SOMA_655: tras explicar un error, Intro la ejecuta) */
            }
            if (tbg_live) { tbg_live = 0; tbg_prompt[0] = 0; term_set_prompt(tbg_ui_slot(), 0); }     /* SOMA_237_PYTHON */
            (void)term_ui_select(old_slot > 0 ? old_slot : 0);
            her_tbg_slot = 0;
            tbg_state = 0;
            HER_SYNC_WIN(); her_refresh_all(); fb_present();
        }
        if (g_term_run_req[0] && !tbg_state) {   /* SOMA_239: el programador lanza un programa Python en el Terminal */
            char rc[160]; uint32_t k = 0; while (g_term_run_req[k] && k < sizeof rc - 1) { rc[k] = g_term_run_req[k]; k++; } rc[k] = 0;
            g_term_run_req[0] = 0;
            her_open_app(APP_TERMINAL_SHELL, cur_w, cur_h);
            HER_SYNC_WIN();
            agent_global_focus = 0;
            {   char e[200]; uint32_t ep = 0; const char *pr = "\033[1;36msoma\033[1;32m>\033[0m ";
                while (*pr && ep < sizeof e - 1) e[ep++] = *pr++;
                for (uint32_t j = 0; rc[j] && ep < sizeof e - 1; j++) e[ep++] = rc[j];
                e[ep] = 0; term_print(e); }
            if (tbg_start(rc) == 0) {
                her_tbg_slot = her_term_live;
                if (tbg_live) term_set_prompt(tbg_ui_slot(), "");
                term_print(tbg_live ? "Python en marcha: lo que escribas aqu\303\255 es para \303\251l; Esc lo para." : "En marcha en segundo plano.");
            } else term_print("No se pudo lanzar: el terminal ya tiene una orden en marcha.");
            her_refresh_all(); fb_present();
        }
        if (tbg_state == 1 && tbg_live) {   /* SOMA_237_PYTHON: la salida de python, al momento (como mucho 20 veces por segundo) */
            static uint64_t py_last;
            uint64_t t = timer_get_uptime_ms();
            if (t - py_last >= 50) { py_last = t; if (tbg_stream()) { HER_SYNC_WIN(); her_refresh_all(); fb_present(); } }
        }
        VRM("las \303\263rdenes del Terminal");
        if (cola_tick(2500u)) { HER_SYNC_WIN(); her_refresh_all(); fb_present(); }   /* SOMA_496_COLA: pausas, Paint en segundo plano, la siguiente */
        term_ui_foco(current_app == APP_TERMINAL_SHELL);                 /* SOMA_681_QUIETA: sin foco, el cursor no parpadea */
        if (term_cola_tick()) { HER_SYNC_WIN(); her_refresh_all(); fb_present(); }      /* SOMA_679_PESTANAS_VIVAS: lo apuntado en las Terminales */
        VRM("la cola y las Terminales");
        if (hz_fondo_tick(fb_get_width(), fb_get_height())) { HER_SYNC_WIN(); her_refresh_all(); fb_present(); }   /* SOMA_501_FONDO */
        gui_tactil_tick();                                     /* SOMA_910_TACTIL_DESLIZA: «tactil deslizar on|off» */
        if (hz_conf_pedido) { hz_conf_pedido = 0; her_desk_save(); }   /* SOMA_913_CONF_GUARDA: escritorio agrupar, vista previa */
        if (esc_tick(fb_get_width(), fb_get_height())) { HER_SYNC_WIN(); her_refresh_all(); fb_present(); }      /* SOMA_771_ESCRITORIO */
        if (dock_tick()) { HER_SYNC_WIN(); her_refresh_all(); fb_present(); }                                     /* SOMA_772_DOCK */
        if (hz_barra_anima(fb_get_width(), fb_get_height())) { HER_SYNC_WIN(); fb_present(); }                                 /* SOMA_938_BARRA_ESCONDIDA */
        VRM("el fondo, el escritorio y el dock");
        {   /* SOMA_649_TERMINAL_VIVA: mientras SOMA (pedida desde la Terminal) o una orden lenta trabajan, la linea dice que pasa */
            static uint64_t tv_t, tv_ini; static int tv_on;
            int mis = g_term_mis_slot >= 0 && g_agent_thr_on && !g_agent_thr_done;
            int bg = tbg_state == 1 && !tbg_live;
            if (mis || bg) {
                uint64_t t = timer_get_uptime_ms();
                if (!tv_on) { tv_on = 1; tv_ini = t; tv_t = 0; }
                if (t - tv_t >= 1000u) {
                    tv_t = t;
                    static char tx[200];
                    tc_estado(mis ? g_tv_fase : 0, mis ? g_tv_orden : tbg_cmd, (uint32_t)((t - tv_ini) / 1000u), tx, sizeof tx);
                    {   uint64_t ph = 0, pt = 0;                                       /* SOMA_659_PROGRESO: la barra */
                        if (!mis && shell_progreso_lee(&ph, &pt) && (ph || pt)) {
                            uint32_t q = 0; while (tx[q]) q++;
                            while (q && tx[q - 1] != (char)0xB7) q--;                    /* quita " · N s": la barra ya dice el tiempo */
                            if (q >= 2) q -= 2;
                            tx[q] = 0; soma_str_put(tx, sizeof tx, &q, "  ");
                            tc_barra(ph, pt, (uint32_t)((t - tv_ini) / 1000u), tx + q, (uint32_t)(sizeof tx - q));
                            q = 0; while (tx[q]) q++;
                            soma_str_put(tx, sizeof tx, &q, "   (Ctrl+C para parar)");
                        }
                    }
                    {   int ds = mis ? g_term_mis_slot : tbg_ui_slot();        /* SOMA_679_PESTANAS_VIVAS: en la Terminal que lo pidio */
                        for (int z = 0; z < 16; z++) term_set_estado_en(z, z == ds ? tx : ""); }
                    if (current_app == APP_TERMINAL_SHELL || her_num_windows) { HER_SYNC_WIN(); her_refresh_all(); fb_present(); }
                }
            } else if (tv_on) { tv_on = 0; for (int z = 0; z < 16; z++) term_set_estado_en(z, ""); HER_SYNC_WIN(); her_refresh_all(); fb_present(); }
        }
        VRM("la l\303\255nea de estado de la Terminal");
        if (g_agent_thr_done) {         /* PARCHE 091: la mision termino */
            agent_turn_finish();
            HER_SYNC_WIN(); her_refresh_all(); fb_present();
        }
        /* PARCHE 089: el bucle de la GUI ya no gira sin parar. Si no hay tecla pendiente ni fotograma de la animacion a punto, cede
         * la CPU 1 ms (el hilo inactivo detiene el procesador): el uso de CPU que muestra el Monitor es real y QEMU deja de consumir
         * un nucleo entero del anfitrion. El raton se sigue leyendo cada milisegundo. */
        /* SOMA_152_WEB_FLUIDO: con el navegador delante el latido del fondo es mas lento (o se congela); la espera de 1 ms
         * debe seguir haciendose hasta ese plazo, si no el bucle giraria en vacio entre fotogramas. */
        int her152_fast = her152_eligible();
        uint32_t her152_period = 33u;
        if (her152_fast) her152_period = browser_hot() ? 0x7FFFFFFFu : (uint32_t)SOMA_GUI_BG_MS;
        /* SOMA_155D: con una aplicacion abierta (que no sea el navegador, que ya tiene su ruta propia) cada latido recompone la
         * pantalla entera. En el T480s eso a 30 fps fijos se llevaba toda la CPU y el raton iba a tirones. El latido se espacia
         * segun lo que cuesta (como mucho ~1/4 de la CPU, entre 30 y 4 fps) y se aplaza mientras se mueve el raton o se teclea. */
        static uint64_t h155_cost, h155_input;
        static uint32_t h155_kev;
        static int32_t h155_mx = -1, h155_my = -1;
        int h155_apps = (!her152_fast && her_num_windows > 0);
        {
            uint64_t t = timer_get_uptime_ms();
            uint32_t kev = console_kbd_events();
            if (kev != h155_kev || mouse_x != h155_mx || mouse_y != h155_my || mouse_left_held()) {
                h155_input = t; h155_kev = kev; h155_mx = mouse_x; h155_my = mouse_y; her_bc_input_ms = t;
            }
            if (h155_apps) {
                /* SOMA_164B_T480S: con varios nucleos el fondo se dibuja repartido y cuesta mucho menos: presupuesto de 1/3 de la
                 * CPU (antes 1/4) y, mientras se interactua, ~15 fps en vez de pararse (antes esperaba 150 ms). */
                int multi = smp_cpus() > 1;
                uint64_t p = h155_cost * (multi ? 2u : 4u);              /* SOMA_164C_T480S: 1/2 del nucleo 0 con varios nucleos (antes 1/3) */
                if (p < 33u) p = 33u;
                if (p > 250u) p = 250u;
                /* SOMA_216_RENDIMIENTO: antes, al mover el raton o escribir, el fondo bajaba a ~15 fps y el orbe se renovaba a 10 fps
                 * (parche 207): el orbe iba a tirones con ventanas abiertas. Ahora el ritmo solo depende de lo que cuesta un fotograma
                 * y el orbe se renueva en cada latido; la capa del 207 queda para los repintados entre latidos (teclas, clics). */
                (void)h155_input;
                /* SOMA_164D_T480S: arrastrando o cambiando de tamano una ventana, el fotograma ES la respuesta: tan rapido como
                 * cueste (16..33 ms, hasta 60 fps), no al ritmo del fondo. Antes iba a ~15 fps y el arrastre daba saltos. */
                if (her_dragging || her_resizing) { p = h155_cost + 2u; if (p < 16u) p = 16u; if (p > 33u) p = 33u; }
                /* SOMA_407_ARRASTRE: arrastrando, la ventana se recompone en cada movimiento sobre el fondo guardado (la capa del 207) y
                 * el orbe se anima a 10 fps: con un nucleo, recalcular el orbe a 50 fps (20-40 ms por fotograma en QEMU) dejaba el raton
                 * esperando y la ventana iba a saltos. */
                if (her_dragging || her_resizing) { p = h155_cost * 2u; if (p < 100u) p = 100u; if (p > 250u) p = 250u; }
                /* SOMA_1607_RITMO: el plazo es para que recomponer entero no se coma el procesador. Con todo quieto el latido solo mueve el
                 * orbe (545, 1605) y cuesta otra cosa: va a su ritmo. En cuanto uno recompone entero, vuelve el plazo de lo que cuesta */
                if (hz_lq_quieto && !her_dragging && !her_resizing) p = 33u;
                her152_period = (uint32_t)p;
            }
        }
        /* SOMA_484_HZ_PANEL: con el panel de SOMA el fondo no se anima: sin ventanas ni nada en marcha, 4 latidos por segundo bastan
         * (la hora y el estado de SOMA en la barra); el raton y las teclas se atienden igual de rapido */
        if (her_num_windows == 0 && !her_agent_busy && !her_dragging && !her_resizing) her152_period = 250u;
        /* SOMA_561_HILOS_AVISADOS: con todo quieto, la espera del final de la vuelta (SOMA_560) ya ha dormido hasta el latido */
        if (!(gui_espera_on && hz_lq_quieto) && !kgetc_ready() && timer_get_uptime_ms() - her_last_anim < her152_period - 3u && !her_dragging && !her_resizing && !mouse_left_held()) her_duerme(1);   /* SOMA_800 */
        uint64_t now = timer_get_uptime_ms();
        /* SOMA_353_VENTANA_FANTASMA: la ventana se puede abrir o mover desde otro hilo (la orden 'navegador', el agente: her_open_app
         * con el turno de la GUI) y eso cambia her_win_*, pero no estas copias del bucle hasta el siguiente HER_SYNC_WIN. Mientras,
         * el fotograma rapido del navegador (SOMA_152) lo pintaba con la geometria inicial: una "ventana fantasma" arriba a la
         * izquierda que tapaba el borde izquierdo de la de verdad, y el raton del navegador con las coordenadas de esa. */
        HER_SYNC_WIN();

        /* SOMA_PARCHE_021_FPU: un proceso de usuario tiene la pantalla; la GUI espera sin dibujar */
        if (fb_user_exclusive()) {
            thread_sleep(8);
            her_last_anim = now; last_clock_time = now;
            continue;
        }

        VRM("el final de la misi\303\263n y la primera espera");
        gui_desktop_live = 1;
        if (her_borde_tick()) fb_present();                     /* SOMA_452_BORDE_VIVO: el destello del borde avanza (sin repintar) */
        if (hz_soma_tick(cur_w, cur_h)) fb_present();           /* SOMA_478_HZ_SOMA: solo la barra (no se abre nada ni cambia el foco) */
        if (hz_barra_pedida) {                                  /* SOMA_489_HZ_UNICO: la barra arriba o abajo (Ajustes, 'escritorio barra') */
            if (hz_barra_pedida >= 3) hz_barra_modo(hz_barra_pedida == 3, cur_w, cur_h);   /* SOMA_938_BARRA_ESCONDIDA: auto o fija */
            else hz_barra_cambia(hz_barra_pedida == 1, cur_w, cur_h);
            hz_barra_pedida = 0;
            HER_SYNC_WIN(); her_refresh_all();
            mouse_draw_cursor(mouse_x, mouse_y);
            fb_present();
            continue;
        }
        if (gui_res_req) {                                      /* SOMA_225_AJUSTES */
            gui_res_req = 0;
            if (fb_set_logical(gui_res_w, gui_res_h) == 0) {
                cur_w = fb_get_width(); cur_h = fb_get_height();
                her_after_resize(cur_w, cur_h);
            }
            HER_SYNC_WIN(); her_refresh_all(); fb_present();
            continue;
        }
        VRM("el borde, la barra y los ajustes");
        her_mru_tick();                                         /* SOMA_470_HZ_IDENT */
        if (hz_pet) {                                           /* SOMA_470_HZ_IDENT: escritorio ventanas | escritorio prueba todas */
            hz_atiende_peticion(cur_w, cur_h);
            HER_SYNC_WIN(); her_refresh_all(); fb_present();
            continue;
        }
        if (gui_stress_n) {                                     /* SOMA_220_PRUEBA */
            her_stress_run(gui_stress_n, cur_w, cur_h);
            gui_stress_n = 0; gui_stress_done = 1;
            HER_SYNC_WIN(); her_refresh_all(); fb_present();
            continue;
        }
        {   /* SOMA_245_PTT: dictado para todo el sistema (mantener Alt); la pastilla la dibuja fb_present encima de todo */
            int vz = her_voz_tick();
            if (vz == 2) { HER_SYNC_WIN(); her_refresh_all(); fb_present(); }
            else if (vz == 1) fb_present();
        }
        {   /* SOMA_294_AYUDA: F1 y los consejos (la tarjeta la dibuja fb_present encima de todo; nunca se queda con la entrada) */
#ifdef __x86_64__
            acpi_teclas_f(gui_emulador_delante());
#endif
            if (gui_emulador_delante()) { (void)console_take_cierra(); (void)console_take_emoji(); }
            if (console_take_cierra() && !gui_bloqueo_activo && !gui_pp_activo && !hzp_abierto && !hz_modal_abierta && her_num_windows > 0 && !her_dragging && !her_resizing) {   /* SOMA_951_USO_DIARIO: como la X de la ventana (con su aviso si hay algo sin guardar) */
                hz_cierra(her_num_windows - 1); HER_SYNC_WIN(); her_refresh_all(); mouse_draw_cursor(mouse_x, mouse_y); fb_present();
            }
            if (console_take_help()) { if (gui_emulador_delante()) { } else if (!gui_bloqueo_activo && !gui_pp_activo) hz_ayuda_pedida = 1; else her_ayuda_f1(); }   /* SOMA_475_HZ_TECLAS */
            if (llave_tick()) { HER_SYNC_WIN(); her_refresh_all(); fb_present(); }   /* SOMA_954_LLAVE */
            int ay = her_ayuda_tick();
            if (ay == 2) { HER_SYNC_WIN(); her_refresh_all(); fb_present(); }
            else if (ay == 1) fb_present();
        }
        if (her_bloqueo_tick(cur_w, cur_h)) {                   /* SOMA_394_BLOQUEO: al arrancar, por la orden bloqueo o sin actividad */
            HER_SYNC_WIN(); her_refresh_all();
            mouse_draw_cursor(mouse_x, mouse_y);
            fb_present();
            continue;
        }
        if (reposo_pedido()) {                                  /* SOMA_584_REPOSO: tapa cerrada u orden reposo */
            her_reposo(cur_w, cur_h);
            HER_SYNC_WIN(); her_refresh_all();
            mouse_draw_cursor(mouse_x, mouse_y);
            fb_present();
            continue;
        }
        { int pd; if (!gui_bloqueo_activo && pres_completa_pedida(&pd)) {   /* SOMA_634_PRES_PRESENTAR */
            pres_completa(cur_w, cur_h, pd);
            HER_SYNC_WIN(); her_refresh_all();
            mouse_draw_cursor(mouse_x, mouse_y);
            fb_present();
            continue;
        } }
        if (!gui_bloqueo_activo && md_app_completa_pedida()) {   /* SOMA_931_CONSOLAS_COMPLETA */
            her_md_completa(cur_w, cur_h);
            HER_SYNC_WIN(); her_refresh_all();
            mouse_draw_cursor(mouse_x, mouse_y);
            fb_present();
            continue;
        }
        if (!gui_bloqueo_activo && ((current_app == APP_SOMAPC && pc_app_encendida() && pc_app_completa_pedida()) || (current_app == APP_SOMAMAC && mac_app_encendida() && mac_app_completa_pedida()))) {   /* SOMA_1210_PC_COMPLETA, SOMA_1224_MAC_VENTANA */
            her_pc_completa(cur_w, cur_h, current_app == APP_SOMAMAC ? &MCC : &PCC);
            HER_SYNC_WIN(); her_refresh_all();
            mouse_draw_cursor(mouse_x, mouse_y);
            fb_present();
            continue;
        }
        if (!gui_bloqueo_activo && browser_completa_quiere(current_app == APP_WEB_BROWSER && her_num_windows > 0)) {   /* SOMA_1037_COMPLETA */
            her_web_completa(cur_w, cur_h);
            HER_SYNC_WIN(); her_refresh_all();
            mouse_draw_cursor(mouse_x, mouse_y);
            fb_present();
            continue;
        }
        if (media_completa_pedida() && !gui_bloqueo_activo) {   /* SOMA_579_MEDIA_COMPLETA */
            her_media_completa(cur_w, cur_h);
            HER_SYNC_WIN(); her_refresh_all();
            mouse_draw_cursor(mouse_x, mouse_y);
            fb_present();
            continue;
        }
        if (her_pp_tick(cur_w, cur_h)) {                        /* SOMA_400_PRIMEROS_PASOS: primer arranque o la orden primeros_pasos */
            HER_SYNC_WIN(); her_refresh_all();
            mouse_draw_cursor(mouse_x, mouse_y);
            fb_present();
            continue;
        }
        VRM("bloqueo, reposo y pantallas completas");
        int her_super = (int)console_take_super();
        if (hz_super_pedido) { hz_super_pedido = 0; her_super = 1; }   /* SOMA_471_HZ_BARRA: el campo de la barra */
        if (hz_abierto_pedido) { hz_abierto_pedido = 0; if (!gui_bloqueo_activo) { hz_todo_abierto(); her_refresh_all(); } }   /* SOMA_474_HZ_ABIERTO */
        if (console_take_emoji() || emoji_selector_pedido) {    /* SOMA_620_EMOJI: Control+. o la orden emoji */
            emoji_selector_pedido = 0;
            if (!gui_bloqueo_activo && !gui_pp_activo) { hz_selector_emoji(); HER_SYNC_WIN(); her_refresh_all(); mouse_draw_cursor(mouse_x, mouse_y); fb_present(); continue; }
        }
        if (hz_ayuda_pedida) {                                  /* SOMA_475_HZ_TECLAS: F1, la «?» de la barra o 'escritorio ayuda' */
            hz_ayuda_pedida = 0;
            if (!gui_bloqueo_activo && !gui_pp_activo) { hz_ayuda(); HER_SYNC_WIN(); her_refresh_all(); mouse_draw_cursor(mouse_x, mouse_y); fb_present(); continue; }
        }
        if (!her_super && !hz_inicio_visto && !pp_automatico() && her_num_windows == 0 && her_min_count == 0 &&
            !gui_pp_activo && !gui_bloqueo_activo && !hz_pet && !gui_stress_n && timer_get_uptime_ms() > 1500u) {
            hz_inicio_visto = 1; her_super = 1;                 /* SOMA_472_HZ_CAMPO: al arrancar sin ventanas, Inicio (una vez) */
        }
        if (her_super) {                                        /* SOMA_472_HZ_CAMPO; SOMA_489_HZ_UNICO: la tecla Windows abre el panel de SOMA */
            hz_inicio_visto = 1;
            if (!hz_rescate(cur_w, cur_h))                      /* SOMA_475_HZ_TECLAS: con una aplicacion que se queda el teclado, la tarjeta */
                hz_inicio(cur_w, cur_h);
            HER_SYNC_WIN(); her_refresh_all();
            mouse_draw_cursor(mouse_x, mouse_y);
            fb_present();
            her_last_anim = timer_get_uptime_ms();
            continue;
        }

        VRM("la tecla Windows y los paneles");
        /* SOMA_152_WEB_FLUIDO: fotograma solo de la ventana del navegador (sin recomponer el escritorio) */
        int her152_full = 0;
        if (her152_fast) {
            static uint64_t her152_scene, her152_last_web;
            uint64_t sk = her152_scene_key();
            if (sk != her152_scene) { her152_scene = sk; her152_full = 1; }
            else if (now - her152_last_web >= (browser_loading() ? 100u : (uint32_t)SOMA_WEB_FRAME_MS) && now - her_last_anim >= SOMA_WEB_FRAME_MS &&
                     browser_frame_dirty(win_w, win_h)) {   /* SOMA_190: cargando sin que el usuario toque, 10 fps como mucho */
                her152_last_web = now;
                uint64_t wf0 = timer_get_uptime_ms(); (void)wf0;
                acct_set_owner((uint8_t)(ACCT_APP0 + APP_WEB_BROWSER));
                fb_set_clip((int32_t)win_x, (int32_t)win_y, (int32_t)win_w, (int32_t)win_h);
                her_pinta_app(APP_WEB_BROWSER);
                fb_reset_clip();
                acct_set_owner(ACCT_DESKTOP);
                mouse_draw_cursor(mouse_x, mouse_y);
                fb_present();
                PF152(1, (uint32_t)(timer_get_uptime_ms() - wf0));
                {   /* SOMA_190: reparto de CPU. Un fotograma caro (maquina lenta, pagina grande) no puede dejar sin CPU al hilo que carga la
                     * pagina: tras dibujar, el escritorio duerme tanto como tardo (el triple mientras la pagina carga sola). */
                    uint64_t fc = timer_get_uptime_ms() - wf0;
                    uint64_t d = fc * (browser_loading() ? 3u : 1u);
                    if (d > 150u) d = 150u;
                    if (d >= 2u) her_duerme_atento((uint32_t)d); else her_cede();   /* SOMA_405_ENTRADA_ATENTA; SOMA_812 */
                }
            }
        }
        VRM("el fotograma del navegador");
        /* --- el latido del escritorio: recompone la pantalla a su ritmo (her152_period) --- */
        if (her152_full || now - her_last_anim >= her152_period) {
            her_last_anim = now;
            her_reveal_step();                                  /* SOMA_489_HZ_UNICO: sin particulas del orbe */
            if (!her152_full && hz_lq_basta_barra(now)) {       /* SOMA_545_LATIDO_QUIETO: nada mas ha cambiado: solo la barra (gui_latido.c) */
                hz_barra_late(fb_get_width(), fb_get_height());      /* SOMA_938: encima de las ventanas, recomponiendo su franja; SOMA_949: si algo cambio */
                mouse_draw_cursor(mouse_x, mouse_y);
                fb_present();
                her_cede();                                     /* SOMA_812; el coste del latido (h155_cost) se queda el del ultimo completo: el ritmo no cambia */
                goto hz_lq_fin;
            }
            VRM("el latido: decidir");
            uint64_t pf0 = timer_get_uptime_ms(); (void)pf0;
            her_eco_period = her152_period;
            her_bc_en_latido = 1;                               /* SOMA_558_PROGRAMAR_QUIETO: solo aqui se guardan las copias */
            {   int32_t zx, zy, zw, zh;                         /* SOMA_807_RECOMPONER_ZONA: solo cambiaron algunas ventanas: lo suyo */
                if (!(hz_lq_zona(now, &zx, &zy, &zw, &zh) && her_refresh_zona(zx, zy, zw, zh))) her_refresh_all(); }
            VRM("el latido: recomponer");
            hz_lq_vguarda();                                    /* SOMA_807: las versiones de este latido */
            her_bc_en_latido = 0;
            mouse_draw_cursor(mouse_x, mouse_y);
            int ver_now = her_eco_verify && ((++her_eco_vn & 7u) == 0);
            if (ver_now) her_eco_stat[5] += fb_debug_verify(0x00000000);
            { uint64_t tp = tmp_tsc(); fb_present(); tmp_pf[4] += tmp_tsc() - tp; }
            if (ver_now) { her_eco_stat[6] += fb_debug_vram_diff(); her_eco_stat[7]++; }
            VRM("el latido: volcar");
            her_bc_baseline();
            VRM("el latido: copias de referencia");
            if (tmp_pfn >= 60) {                                         /* SOMA_164B: medias de 60 fotogramas para 'orbe' */
                for (int q = 0; q < 8; q++) { orb_perf_last[q] = tmp_pf[q] / tmp_pfn; orb_perf_last[8 + q] = tmp_rd[q] / tmp_pfn; tmp_pf[q] = 0; tmp_rd[q] = 0; }
                orb_perf_period = her152_period; orb_perf_windows = (uint32_t)her_num_windows; tmp_pfn = 0;
            }
            PF152(0, (uint32_t)(timer_get_uptime_ms() - pf0));
            if (h155_apps) {                                            /* SOMA_155D: coste del latido (media movil) */
                uint64_t c = timer_get_uptime_ms() - pf0;
                h155_cost = h155_cost ? (h155_cost * 3u + c) / 4u : c;
            }
            {   /* SOMA_190: el bucle siempre cede la CPU tras un fotograma completo (antes, con fotogramas mas caros que su plazo,
                 * encadenaba uno tras otro y el vigilante saltaba: 'Ningun hilo cedio la CPU') */
                uint64_t fc = timer_get_uptime_ms() - pf0;
                /* SOMA_404_GRAFICA_FLUIDA: dormir tanto como el fotograma solo hace falta si el fotograma no cabe en su periodo (si no, se
                 * encadenarian). Si cabe, el periodo ya limita la CPU del escritorio y dormir solo retrasaba el raton y las teclas: un
                 * fotograma de 30 ms dejaba la pantalla quieta 60 ms. */
                if (fc >= her152_period && fc >= 8u && !her_dragging && !her_resizing) { her_duerme_atento((uint32_t)(fc > 100u ? 100u : fc)); fc = 0; }   /* SOMA_405_HILOS_JUSTOS: dormir atento (y abajo solo cede) */
                if (fc >= her152_period && fc >= 8u && !her_dragging && !her_resizing) her_duerme((uint32_t)(fc > 100u ? 100u : fc)); else her_cede();   /* SOMA_811: dormir es dormir; SOMA_812: ceder, contado */
            }
        }
        hz_lq_fin:;                                             /* SOMA_545_LATIDO_QUIETO */
        VRM("el final del latido");                             /* SOMA_812: lo cedido ya se cuenta aparte (VL_CEDE) */

        if (now - last_clock_time >= 1000) {
            /* SOMA_399_RELOJ_FANTASMA: aqui se pintaban cada segundo la hora y la bateria de la antigua barra de abajo (x=140 y x=270),
             * que ya no existe: salian unos milisegundos abajo a la izquierda hasta que el siguiente fotograma las tapaba. La hora y
             * la bateria estan en el cuadro de estado del escritorio (hst_dibujar, gui_iconos.c). */
            last_clock_time = now;
        }
        if (!her_dragging && !her_resizing) {   /* SOMA_179_T480S: Captura, Camara y Grabadora se repintan solas (hora, nivel, imagen) aunque no se mueva el raton:
                                                 * sus tick() estaban dentro de mouse_poll y no corrian sin actividad del puntero */
            static const int live_apps[7] = { APP_CAPTURE, APP_CAMERA, APP_RECORDER, APP_YOUTUBE, APP_AGENT_MEMORY, APP_AGENT_CHAT, APP_CORREO };   /* SOMA_295_CORREO */   /* SOMA_285_CHAT: respuestas y animaciones */
            { int abierta = 0; for (int i = 0; i < her_num_windows; i++) if (her_windows[i].app == APP_AGENT_CHAT) abierta = 1; if (!abierta) (void)chat_tick(); }   /* SOMA_285_CHAT: cerrada o minimizada, la respuesta llega igual */
   /* SOMA_250_YOUTUBE: el video se pinta solo; SOMA_283_MEMORIA_APP: la memoria en vivo */
            for (int k = 0; k < 7; k++) {
                int app = live_apps[k], si = -1;
                for (int i = 0; i < her_num_windows; i++) if ((int)her_windows[i].app == app) si = i;
                if (si < 0) continue;
                uint8_t own = acct_set_owner((uint8_t)(ACCT_APP0 + app));
                int ch = app == APP_CAPTURE ? capapp_tick() : app == APP_CAMERA ? camapp_tick() : app == APP_YOUTUBE ? youtube_tick() : app == APP_AGENT_MEMORY ? memview_tick() : app == APP_AGENT_CHAT ? chat_tick() : app == APP_CORREO ? correo_tick() : recorder_tick();
                if (ch) {
                    struct her_win_node *sw = &her_windows[si];
                    int covered = 0;
                    for (int j = si + 1; j < her_num_windows; j++) {
                        struct her_win_node *o = &her_windows[j];
                        if (o->x < sw->x + sw->w && sw->x < o->x + o->w && o->y < sw->y + sw->h && sw->y < o->y + o->h) { covered = 1; break; }
                    }
                    int opaque = settings_opacity() >= 100;
                    if (!covered && opaque) her_render_app_body(app, HER_CLI_X(sw->x), HER_CLI_Y(sw->y), HER_CLI_W(sw->w), HER_CLI_H(sw->h), si == her_num_windows - 1);
                    else her_refresh_all();
                    mouse_draw_cursor(mouse_x, mouse_y);
                    fb_present();
                }
                acct_set_owner(own);
            }
        }
        if (!her_dragging && !her_resizing && paint_ia_slot() >= 0) {   /* SOMA_292_PAINT_IA: el dibujo de la IA se pinta solo, paso a paso */
            int ps = paint_ia_slot(), si = -1;
            for (int i = 0; i < her_num_windows; i++) if (her_windows[i].app == APP_PAINT && her_windows[i].term_slot == ps) si = i;
            if (si >= 0) {
                struct her_win_node *sw = &her_windows[si];
                if (sw->term_slot > 0) paint_select(sw->term_slot);   /* solo la instancia de Paint (sin tocar el foco del terminal) */
                if (paint_animando()) {
                    uint8_t own = acct_set_owner((uint8_t)(ACCT_APP0 + APP_PAINT));
                    int covered = 0;
                    for (int j = si + 1; j < her_num_windows; j++) {
                        struct her_win_node *o = &her_windows[j];
                        if (o->x < sw->x + sw->w && sw->x < o->x + o->w && o->y < sw->y + sw->h && sw->y < o->y + o->h) { covered = 1; break; }
                    }
                    if (!covered && settings_opacity() >= 100) her_render_app_body(APP_PAINT, HER_CLI_X(sw->x), HER_CLI_Y(sw->y), HER_CLI_W(sw->w), HER_CLI_H(sw->h), si == her_num_windows - 1);
                    else her_refresh_all();
                    mouse_draw_cursor(mouse_x, mouse_y);
                    fb_present();
                    acct_set_owner(own);
                }
                if (her_num_windows > 0) { struct her_win_node *tw = &her_windows[her_num_windows - 1]; if (tw->app == APP_PAINT && tw->term_slot > 0) paint_select(tw->term_slot); }   /* la de Paint activa, como estaba */
            }
        }
        if (!her_dragging && !her_resizing) {   /* PARCHE 089/090: el Monitor se actualiza cada segundo aunque no sea la ventana activa */
            int si = -1;
            for (int i = 0; i < her_num_windows; i++) if (her_windows[i].app == APP_SYSMON) si = i;
            if (si >= 0) {
                uint8_t own = acct_set_owner((uint8_t)(ACCT_APP0 + APP_SYSMON));
                if (sysmon_tick()) {
                    struct her_win_node *sw = &her_windows[si];
                    int covered = 0;   /* alguna ventana de encima lo tapa: hay que recomponer todo para no pintar sobre ella */
                    for (int j = si + 1; j < her_num_windows; j++) {
                        struct her_win_node *o = &her_windows[j];
                        if (o->x < sw->x + sw->w && sw->x < o->x + o->w && o->y < sw->y + sw->h && sw->y < o->y + o->h) { covered = 1; break; }
                    }
                    int opaque = settings_opacity() >= 100;
                    if (!covered && opaque) her_render_app_body(APP_SYSMON, HER_CLI_X(sw->x), HER_CLI_Y(sw->y), HER_CLI_W(sw->w), HER_CLI_H(sw->h), si == her_num_windows - 1);
                    else if (her_refresh_zona((int32_t)sw->x, (int32_t)sw->y, (int32_t)sw->w, (int32_t)sw->h)) hz_lq_ventana_al_dia(sw->wid);   /* SOMA_807: solo lo suyo */
                    else her_refresh_all();
                    mouse_draw_cursor(mouse_x, mouse_y);
                    fb_present();
                }
                acct_set_owner(own);
            }
        }

        VRM("Captura, C\303\241mara, Grabadora, Paint y Monitor");
        if (now - last_cursor_time >= 400) {
            cursor_visible = !cursor_visible;
            last_cursor_time = now;
        }

        int32_t m_dx = 0, m_dy = 0;
        int m_left_click = 0;

        const int m_hay = her_mouse_poll_merged(&m_dx, &m_dy, &m_left_click), m_ru = gui_rueda_toca(timer_get_uptime_ms(), m_left_click);      /* SOMA_1304_RUEDA: o queda desplazamiento por hacer */
        if (m_hay || m_ru) {
            if (m_left_click) { her_vr_clic = 1; her_vr_clic_app = current_app; }   /* SOMA_815_RESTO_DESDE */
            if (!mouse_left_held()) {
                if (her_dragging && hz_col_previa && her_num_windows > 0) {   /* SOMA_476_HZ_COLUMNAS: soltar en el hueco ofrecido */
                    int lado = hz_col_previa; hz_col_previa = 0; her_dragging = 0;
                    struct hz_mov mv; hz_mov_antes(&mv, her_num_windows - 1);   /* SOMA_498_MOVIMIENTO */
                    (void)hz_columna_pon(her_num_windows - 1, lado, cur_w, cur_h);
                    hz_mov_despues(&mv);
                    HER_SYNC_WIN(); her_refresh_all(); fb_present();
                }
                hz_col_previa = 0;
                if (hz_sep_k) { hz_sep_k = 0; mouse_set_cursor(CURSOR_ARROW); HER_SYNC_WIN(); her_refresh_all(); fb_present(); }
                if (her_dragging || her_resizing) {
                    her_dragging = 0;
                    her_resizing = 0;
                    mouse_set_cursor(CURSOR_ARROW);
                    if (gui_capa_suelta()) { HER_SYNC_WIN(); her_refresh_all(); fb_present(); }   /* SOMA_1606: su interior, pintado de verdad donde ha quedado */
                }
                hz_arr_max = 0;                                 /* SOMA_473_HZ_VENTANAS */
                if (current_app == APP_PAINT) {
                    paint_handle_mouse(mouse_x, mouse_y, 0, win_x, win_y, win_w, win_h);
                }
                if (current_app == APP_TERMINAL_SHELL) term_mouse_up(mouse_x, mouse_y);
                if (dock_suelta(mouse_x, mouse_y, cur_w, cur_h)) { HER_SYNC_WIN(); her_refresh_all(); fb_present(); }   /* SOMA_772_DOCK: el clic, al soltar */
            }

            if (arr_activo()) {                                   /* SOMA_764_ARRASTRAR: el escritorio lleva el raton mientras se arrastra */
                mouse_x += m_dx; mouse_y -= m_dy;
                if (mouse_x < 0) mouse_x = 0;
                if (mouse_x >= (int32_t)cur_w) mouse_x = (int32_t)cur_w - 1;
                if (mouse_y < 0) mouse_y = 0;
                if (mouse_y >= (int32_t)cur_h) mouse_y = (int32_t)cur_h - 1;
                if (!mouse_left_held()) {
                    arr_suelta(); HER_SYNC_WIN(); arr_pinta();
                    if (current_app == APP_TERMINAL_SHELL) {      /* SOMA_765_SOLTAR: la ruta pegada en la linea, ya */
                        her_pinta_app(APP_TERMINAL_SHELL); fb_present();
                    }
                } else arr_mueve();
                continue;
            }
            if (m_dx != 0 || m_dy != 0) {
                mouse_x += m_dx; mouse_y -= m_dy;
                if (mouse_x < 0) mouse_x = 0;
                if (mouse_x >= (int32_t)cur_w) mouse_x = (int32_t)cur_w - 1;
                if (mouse_y < 0) mouse_y = 0;
                if (mouse_y >= (int32_t)cur_h) mouse_y = (int32_t)cur_h - 1;
                if (!her_dragging && !her_resizing && !hz_sep_k) {   /* SOMA_772_DOCK: resaltar, sacarlo del borde, arrastrar un lanzador */
                    int d772 = dock_mueve(mouse_x, mouse_y, mouse_left_held(), cur_w, cur_h);
                    if (arr_activo()) continue;
                    if (hz_barra_mueve(mouse_x, mouse_y, cur_w, cur_h)) d772 = 1;   /* SOMA_938_BARRA_ESCONDIDA: sacar o meter las solapas */
                    if (d772) { her_refresh_all(); fb_present(); }
                }
                if (!her_dragging && !her_resizing && !hz_sep_k && esc_mueve(mouse_x, mouse_y, mouse_left_held(), cur_w, cur_h)) {   /* SOMA_771_ESCRITORIO */
                    if (arr_activo()) continue;                      /* se ha empezado a arrastrar un icono del escritorio */
                    her_refresh_all(); fb_present();
                }
                if (hz_sep_k) {                                      /* SOMA_476_HZ_COLUMNAS: arrastrando el separador entre dos columnas */
                    if (mouse_left_held()) {
                        hz_sep_mueve(mouse_x, cur_w, cur_h); HER_SYNC_WIN();
                        static uint64_t hz_sep_ult; uint64_t t476 = timer_get_uptime_ms();
                        if (t476 - hz_sep_ult >= 16u) { hz_sep_ult = t476; her_refresh_all(); }
                        mouse_draw_cursor(mouse_x, mouse_y);
                        fb_present();
                        continue;
                    }
                    hz_sep_k = 0;
                }
                if (her_dragging && hz_arr_max && her_num_windows > 0) {   /* SOMA_473_HZ_VENTANAS: arrastrar una maximizada la restaura bajo el raton */
                    int32_t ddx = mouse_x - hz_arr_x, ddy = mouse_y - hz_arr_y;
                    if (ddx * ddx + ddy * ddy > 64) {
                        struct her_win_node *tw = &her_windows[her_num_windows - 1];
                        hz_desmaximiza_arrastre(tw, hz_arr_x, hz_arr_y); hz_arr_max = 0;
                        her_drag_ox = hz_arr_x - (int32_t)tw->x; her_drag_oy = hz_arr_y - (int32_t)tw->y;
                    }
                }
                if (her_dragging && !hz_arr_max) hz_col_previa = hz_col_zona(mouse_x, mouse_y, cur_w, cur_h);   /* SOMA_476_HZ_COLUMNAS */
                if (her_dragging || her_resizing) {
                    her_win_apply_motion(mouse_x, mouse_y, cur_w, cur_h);
                    HER_SYNC_WIN();
                    {   /* SOMA_407_ARRASTRE: la ventana sigue a la mano (como mucho cada 16 ms) */
                        static uint64_t her407_ult;
                        uint64_t t407 = timer_get_uptime_ms();
                        if (t407 - her407_ult >= 16u) { her407_ult = t407; her_refresh_all(); }   /* SOMA_514_SIN_GELATINA: el arrastre rigido de siempre */
                    }
                    mouse_draw_cursor(mouse_x, mouse_y);
                    fb_liso(1); fb_present(); fb_liso(0);         /* SOMA_1610_ARRASTRE_LISO: sin que el barrido la parta */
                } else if (!mouse_left_held() && her_num_windows > 0) {
                    /* Hover de bordes: cambiar cursor a CROSSHAIR al posarse en un marco */
                    int over_edge = 0;
                    for (int wi = her_num_windows - 1; wi >= 0; --wi) {
                        int edge = 0;
                        int h = her_win_hit_target(&her_windows[wi], mouse_x, mouse_y, &edge);
                        if (h == 2) { over_edge = edge; break; }
                        else if (h > 0) { break; }
                    }
                    if (hz_sep_en(mouse_x, mouse_y, cur_w, cur_h)) over_edge = 2;   /* SOMA_476_HZ_COLUMNAS: el separador */
                    int rc = her_resize_cursor(over_edge);           /* PARCHE 085: flecha doble segun el borde */
                    if (rc >= 0) {
                        if (mouse_get_current_cursor() != rc) mouse_set_cursor(rc);
                    } else if (her_is_resize_cursor(mouse_get_current_cursor())) {
                        mouse_set_cursor(CURSOR_ARROW);
                    }
                }

                if (!her_dragging && !her_resizing && hz_raton_barra(mouse_x, mouse_y, 2))
                    hz_barra_repinta(cur_w, cur_h);                 /* SOMA_471_HZ_BARRA: resaltado al pasar el raton (SOMA_938: solo sobre una solapa a la vista) */
                if (current_app == APP_TERMINAL_SHELL && !her_dragging && !her_resizing)
                    term_mouse_move(mouse_x, mouse_y, mouse_left_held());

                if (current_app == APP_PAINT && !her_dragging && !her_resizing && mouse_left_held()) {
                    paint_handle_mouse(mouse_x, mouse_y, 1, win_x, win_y, win_w, win_h);
                    her_pinta_app(APP_PAINT);
                }

                mouse_draw_cursor(mouse_x, mouse_y);
            }

            if (agenda_gui_aviso() && current_app == APP_AGENDA) { her_pinta_app(APP_AGENDA); fb_present(); }   /* SOMA_272_AGENDA: avisos activos, con o sin ventana */
            acct_set_owner((uint8_t)(ACCT_APP0 + current_app));   /* PARCHE 089 */
            {   /* SOMA_PARCHE_024_TERM: rueda y boton derecho */
                int wheel = gui_rueda_entrega();
                gui_tactil_pinza(win_x, win_y, win_w, win_h);                              /* SOMA_1334_PINZA: dos dedos que se separan o se juntan */
                wheel += gui_tactil_rueda(mouse_x, mouse_y, win_x, win_y, win_w, win_h);   /* SOMA_910_TACTIL_DESLIZA: un dedo arrastrado */
                int rclick = mouse_right_take_click();
                if (rclick && hz_clic_derecho(mouse_x, mouse_y, cur_w, cur_h)) {   /* SOMA_473_HZ_VENTANAS: menu de la ficha o del icono */
                    rclick = 0; HER_SYNC_WIN(); her_refresh_all(); fb_present();
                }
                if (current_app == APP_WEB_BROWSER) browser_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held()); /* SOMA_PARCHE_NAVEGADOR */
                if (current_app == APP_FILE_MANAGER && !her_dragging && !her_resizing) {   /* SOMA_PARCHE_028_UI */
                    if (fm_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held(), rclick))
                        { her_pinta_app(APP_FILE_MANAGER); if (wheel) fb_present(); }
                }
                if (current_app == APP_AGENTS && !her_dragging && !her_resizing) {     /* SOMA_338_AGENTES: rueda y resaltado */
                    if (agentes_gui_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel)) { her_pinta_app(APP_AGENTS); fb_present(); }
                }
                if (current_app == APP_CONTACTOS && !her_dragging && !her_resizing) {   /* SOMA_357_CONTACTOS: rueda y arrastre en los campos */
                    if (contactos_gui_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held())) { her_pinta_app(APP_CONTACTOS); fb_present(); }
                }
                if (current_app == APP_MONTAJE && !her_dragging && !her_resizing) {   /* SOMA_624_MONTAJE_APP: rueda, arrastres en la linea de tiempo */
                    if (montaje_gui_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held(), rclick)) { montaje_gui_parcial(); her_pinta_app(APP_MONTAJE); fb_present(); }
                }
                if (current_app == APP_PRESENTA && !her_dragging && !her_resizing) {   /* SOMA_633_PRES_VENTANA: arrastrar elementos y diapositivas, rueda */
                    if (pres_gui_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held(), rclick)) { her_pinta_app(APP_PRESENTA); fb_present(); }
                }
                if (current_app == APP_COMPRESOR && !her_dragging && !her_resizing) {   /* SOMA_460_COMPRESOR: rueda en la lista, arrastre en los campos */
                    if (arc_gui_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held(), rclick)) { her_pinta_app(APP_COMPRESOR); fb_present(); }
                }
                if (current_app == APP_PARTITURA && !her_dragging && !her_resizing) {   /* SOMA_451_PARTITURAS: rueda, nota bajo el raton, clic derecho */
                    if (partitura_gui_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held(), rclick)) { her_pinta_app(APP_PARTITURA); fb_present(); }
                }
                if (current_app == APP_WIKI && !her_dragging && !her_resizing) {     /* SOMA_438_WIKIPEDIA: rueda, sugerencias y arrastres */
                    if (wiki_gui_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held())) { her_pinta_app(APP_WIKI); fb_present(); }
                }
                if (current_app == APP_RED && !her_dragging && !her_resizing) {    /* SOMA_437_RED: resaltado al pasar y rueda en la lista */
                    if (red_gui_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held())) { her_pinta_app(APP_RED); fb_present(); }
                }
                if (current_app == APP_HOJA && !her_dragging && !her_resizing) {   /* SOMA_359_HOJA_VENTANA: rueda, arrastres y menu del boton derecho */
                    if (hoja_gui_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held(), rclick)) { her_pinta_app(APP_HOJA); fb_present(); }
                }
                if (current_app == APP_MEGADRIVE && !her_dragging && !her_resizing) {   /* SOMA_372_MEGADRIVE: rueda en la biblioteca */
                    if (md_app_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held(), rclick)) { if (!her_md_parcial(win_x, win_y, win_w, win_h)) her_pinta_app(APP_MEGADRIVE); fb_present(); }   /* SOMA_802 */
                }
                if (current_app == APP_SOMAPC && !her_dragging && !her_resizing) {   /* SOMA_1203_PC_VENTANA: SOMA PC */
                    if (pc_app_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, (mouse_left_held() ? 1 : 0) | (mouse_right_held() ? 2 : 0) | (rclick ? 4 : 0))) { her_pinta_app(APP_SOMAPC); fb_present(); }
                }
                if (current_app == APP_SOMAMAC && !her_dragging && !her_resizing) {   /* SOMA_1224_MAC_VENTANA: SOMA MAC */
                    if (mac_app_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held() ? 1 : 0)) { her_pinta_app(APP_SOMAMAC); fb_present(); }
                }
                mouse_oculta(!her_dragging && !her_resizing && ((gui_pc_delante() && pc_app_tapa(mouse_x, mouse_y)) || (gui_mac_delante() && mac_app_tapa(mouse_x, mouse_y))));   /* SOMA_1206_PC_VGA: dos punteros, no */
                if (current_app == APP_NEOEST && !her_dragging && !her_resizing) {   /* SOMA_1411_NEOGEO_ESTUDIO: Crear juegos */
                    if (neo_est_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held(), rclick)) { her_pinta_app(APP_NEOEST); fb_present(); }
                }
                if (current_app == APP_OBSERVATORIO && !her_dragging && !her_resizing) {   /* SOMA_1065_OBS_APP: el Observatorio */
                    if (obs_gui_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held())) { her_pinta_app(APP_OBSERVATORIO); fb_present(); }
                }
                if (current_app == APP_MODELADO && !her_dragging && !her_resizing) {   /* SOMA_813_MODELADO_3D: girar, desplazar, mover piezas, rueda */
                    if (m3d_gui_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held(), rclick)) { her_pinta_app(APP_MODELADO); fb_present(); }
                }
                if (current_app == APP_DESCARGAS && !her_dragging && !her_resizing) {   /* SOMA_733_GESTOR_DESCARGAS: rueda y resaltado */
                    if (gestor_app_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held(), rclick)) { her_pinta_app(APP_DESCARGAS); fb_present(); }
                }
                if (current_app == APP_CALCULADORA && !her_dragging && !her_resizing) {   /* SOMA_373_MATEMATICO: rueda en el historial, seleccion, teclas bajo el raton */
                    if (calc_app_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held(), rclick)) { her_pinta_app(APP_CALCULADORA); fb_present(); }
                }
                if (current_app == APP_MINERO && !her_dragging && !her_resizing) {   /* SOMA_415_MINERO: rueda y resaltado en la lista */
                    if (minero_gui_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held(), rclick)) { her_pinta_app(APP_MINERO); fb_present(); }
                }
                if (current_app == APP_VPN && !her_dragging && !her_resizing) {   /* SOMA_371_VPN: seleccion arrastrando y rueda en el .conf */
                    if (vpn_app_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held(), rclick)) { her_pinta_app(APP_VPN); fb_present(); }
                }
                if (current_app == APP_SSH && !her_dragging && !her_resizing) {   /* SOMA_370_SSH: elegir arrastrando, rueda, boton derecho */
                    if (ssh_app_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held(), rclick)) { her_pinta_app(APP_SSH); fb_present(); }
                }
                if (current_app == APP_DOCUMENTO && !her_dragging && !her_resizing) {   /* SOMA_368_DOCUMENTOS: rueda, seleccion arrastrando y menu del boton derecho */
                    if (doc_gui_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held(), rclick)) { her_pinta_app(APP_DOCUMENTO); fb_present(); }
                }
                if (current_app == APP_NOTICIAS && !her_dragging && !her_resizing) {   /* SOMA_337_NOTICIAS: rueda y resaltado */
                    if (noticias_gui_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel)) { her_pinta_app(APP_NOTICIAS); fb_present(); }
                }
                if (current_app == APP_CODER_APP && !her_dragging && !her_resizing) {   /* PARCHE 093: arrastre de seleccion y rueda */
                    if (coder_app_mouse(mouse_x, mouse_y, wheel, mouse_left_held())) { her_pinta_app(APP_CODER_APP); fb_present(); }
                }
                if (current_app == APP_CORREO && !her_dragging && !her_resizing) {   /* SOMA_295_CORREO: rueda, resaltado y arrastre en los campos */
                    if (correo_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held())) { her_pinta_app(APP_CORREO); fb_present(); }
                }
                if (current_app == APP_AGENT_CHAT && !her_dragging && !her_resizing) {   /* SOMA_285_CHAT: rueda, resaltado de enlaces y botones, arrastre */
                    if (chat_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held())) { her_pinta_app(APP_AGENT_CHAT); fb_present(); }
                }
                if (current_app == APP_AGENT_MEMORY && !her_dragging && !her_resizing) {   /* SOMA_283_MEMORIA_APP: rueda, resaltado y arrastre en los campos */
                    if (memview_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held())) { her_pinta_app(APP_AGENT_MEMORY); fb_present(); }
                }
                if (current_app == APP_SYSMON && !her_dragging && !her_resizing) {   /* PARCHE 089: muestra por segundo y rueda */
                    int rd = sysmon_tick();
                    if (sysmon_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel)) rd = 1;
                    if (rd) { her_pinta_app(APP_SYSMON); fb_present(); }
                }
                if (current_app == APP_CAPTURE && !her_dragging && !her_resizing) {    /* SOMA_179_T480S: tiempo y nivel en vivo */
                    if (capapp_tick()) { her_pinta_app(APP_CAPTURE); fb_present(); }
                }
                if (current_app == APP_CAMERA && !her_dragging && !her_resizing) {     /* SOMA_178_T480S: imagen en vivo */
                    if (camapp_tick()) { her_pinta_app(APP_CAMERA); fb_present(); }
                }
                if (current_app == APP_RECORDER && !her_dragging && !her_resizing) {   /* SOMA_177_T480S: nivel y tiempo en vivo */
                    int rm = recorder_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held());   /* SOMA_930: el cuadro */
                    if (recorder_tick() || rm) { her_pinta_app(APP_RECORDER); fb_present(); }
                }
                if (current_app == APP_YOUTUBE && !her_dragging && !her_resizing) {    /* SOMA_250_YOUTUBE: rueda, resaltado y seleccion en la busqueda */
                    if (youtube_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held())) { her_pinta_app(APP_YOUTUBE); fb_present(); }
                }
                if (current_app == APP_PDF && !her_dragging && !her_resizing) {      /* PARCHE 088: rueda y arrastre del lector PDF */
                    if (pdfview_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held())) { her_pinta_app(APP_PDF); fb_present(); }
                }
                if (current_app == APP_IMAGE_VIEWER && !her_dragging && !her_resizing) {   /* PARCHE 088: rueda y arrastre del visor */
                    if (imgview_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held())) { her_pinta_app(APP_IMAGE_VIEWER); fb_present(); }
                }
                if (current_app == APP_SETTINGS && !her_dragging && !her_resizing) {  /* PARCHE 085: deslizador de opacidad */
                    if (settings_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, mouse_left_held())) { her_refresh_all(); fb_present(); }
                    if (wheel && settings_wheel(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel)) { her_refresh_all(); fb_present(); }   /* SOMA_227_IMAGEN */
                }
                if (current_app == APP_LAYOUT && !her_dragging && !her_resizing) {   /* PARCHE 084: rueda y barra del maquetador */
                    if (layout_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held()))
                        her_pinta_app(APP_LAYOUT);
                }
                if (current_app == APP_NOTEPAD && !her_dragging && !her_resizing) {   /* SOMA_PARCHE_028_UI: arrastre, rueda y menu contextual del Notepad con la posicion real del puntero */
                    if (notepad_mouse(mouse_x, mouse_y, win_x, win_y, win_w, win_h, wheel, mouse_left_held(), rclick))
                        her_pinta_app(APP_NOTEPAD);
                }
                if (current_app == APP_TERMINAL_SHELL && point_in_rect(mouse_x, mouse_y, win_x, win_y, win_w, win_h)) {
                    int redraw = 0;
                    if (wheel && term_wheel(wheel)) redraw = 1;
                    if (rclick && term_mouse_right(mouse_x, mouse_y, win_x, win_y, win_w, win_h)) redraw = 1;
                    if (redraw) { her_pinta_app(APP_TERMINAL_SHELL); if (wheel) fb_present(); }
                }
                if (current_app == APP_WEB_BROWSER && rclick && point_in_rect(mouse_x, mouse_y, win_x, win_y, win_w, win_h)) {   /* PARCHE 085 */
                    if (browser_right_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h)) her_refresh_all();
                }
                gui_rueda_fin();                                    /* SOMA_1304_RUEDA */
            }

            if (m_left_click && her_ayuda_clic(mouse_x, mouse_y)) m_left_click = 0;   /* SOMA_294_AYUDA: clic en una tarjeta de la ayuda */
            if (m_left_click && hz_cajon_fuera(mouse_x, mouse_y)) { HER_SYNC_WIN(); }   /* SOMA_507_CAJONES: un clic fuera recoge el cajon (y sigue) */
            if (m_left_click && hz_barra_clic(mouse_x, mouse_y, cur_w, cur_h)) {   /* SOMA_471_HZ_BARRA */
                HER_SYNC_WIN(); her_refresh_all();
                mouse_draw_cursor(mouse_x, mouse_y);
                fb_present();
                continue;
            }
            if (m_left_click && hz_sep_clic(mouse_x, mouse_y, cur_w, cur_h)) continue;   /* SOMA_476_HZ_COLUMNAS */
            if (m_left_click && dock_clic(mouse_x, mouse_y, cur_w, cur_h)) {      /* SOMA_772_DOCK: el dock va encima de las ventanas */
                if (!mouse_left_held() && dock_suelta(mouse_x, mouse_y, cur_w, cur_h)) { HER_SYNC_WIN(); her_refresh_all(); fb_present(); }
                continue;
            }
            if (m_left_click) {
                int win_clicked = -1;
                int win_hit_code = 0;
                int win_edge_code = 0;

                /* Buscar de arriba a abajo en orden Z */
                for (int wi = her_num_windows - 1; wi >= 0; --wi) {
                    int edge = 0;
                    int h = her_win_hit_target(&her_windows[wi], mouse_x, mouse_y, &edge);
                    if (h > 0) {
                        win_clicked = wi;
                        win_hit_code = h;
                        win_edge_code = edge;
                        break;
                    }
                }

                if (win_clicked >= 0) {
                    if (win_clicked != her_num_windows - 1) {
                        her_bring_to_front(win_clicked);
                        win_clicked = her_num_windows - 1;
                    }

                    struct her_win_node *top_win = &her_windows[win_clicked];
                    her_win_x = top_win->x; her_win_y = top_win->y;
                    her_win_w = top_win->w; her_win_h = top_win->h;
                    HER_SYNC_WIN();

                    if (win_hit_code == 3) {
                        hz_deshacer_apunta(HZD_APARTAR, &her_windows[win_clicked]);   /* SOMA_473_HZ_VENTANAS */
                        her_minimize_window_fx(win_clicked);              /* SOMA_223_MINIMIZAR */
                        her_refresh_all();
                        fb_present();
                        continue;
                    }
                    if (win_hit_code == 5 || win_hit_code == 6) {     /* SOMA_473_HZ_VENTANAS: maximizar / cerrar */
                        if (win_hit_code == 5) { struct hz_mov mv; hz_mov_antes(&mv, win_clicked); hz_maximiza(win_clicked, cur_w, cur_h); hz_mov_despues(&mv); }   /* SOMA_498_MOVIMIENTO */
                        else hz_cierra(win_clicked);
                        HER_SYNC_WIN(); her_refresh_all();
                        mouse_draw_cursor(mouse_x, mouse_y);
                        fb_present();
                        continue;
                    }
                    if (win_hit_code == 1) {                /* SOMA_477_HZ_PILAS: clic en la pestana de otra ventana de la pila */
                        uint32_t pw = hz_pestana_en(top_win, mouse_x, mouse_y);
                        if (pw && pw != top_win->wid) {
                            hz_activa(pw); hz_sync_top(); HER_SYNC_WIN(); her_refresh_all();
                            mouse_draw_cursor(mouse_x, mouse_y);
                            fb_present();
                            continue;
                        }
                    }
                    if (win_hit_code == 1 && hz_doble_clic(top_win->wid)) {   /* SOMA_473_HZ_VENTANAS: doble clic en el titulo */
                        struct hz_mov mv; hz_mov_antes(&mv, win_clicked);           /* SOMA_498_MOVIMIENTO */
                        hz_maximiza(win_clicked, cur_w, cur_h);
                        hz_mov_despues(&mv);
                        HER_SYNC_WIN(); her_refresh_all(); fb_present();
                        continue;
                    }
                    if (win_hit_code == 1 && (top_win->max || top_win->col)) { hz_arr_max = 1; hz_arr_x = mouse_x; hz_arr_y = mouse_y; }   /* SOMA_473_HZ_VENTANAS: se restaura si se arrastra de verdad */
                    if (win_hit_code == 2) { top_win->max = 0; top_win->col = 0; }   /* SOMA_476_HZ_COLUMNAS: col */
                    if (win_hit_code == 1) {
                        top_win->cajon = 0;                            /* SOMA_507_CAJONES: arrastrado, se despega de la barra */
                        her_dragging = 1; her_resizing = 0;
                        mouse_set_cursor(CURSOR_MOVE);                 /* PARCHE 085 */
                        her_drag_ox = mouse_x - (int32_t)top_win->x;
                        her_drag_oy = mouse_y - (int32_t)top_win->y;
                        her_refresh_all();
                        fb_present();
                        continue;
                    }
                    if (win_hit_code == 2) {
                        her_resizing = 1; her_dragging = 0;
                        her_resize_edge = win_edge_code;
                        { int rc = her_resize_cursor(win_edge_code); if (rc >= 0) mouse_set_cursor(rc); }
                        her_resize_start_mx = mouse_x; her_resize_start_my = mouse_y;
                        her_resize_start_x = (int32_t)top_win->x; her_resize_start_y = (int32_t)top_win->y;
                        her_resize_start_w = (int32_t)top_win->w; her_resize_start_h = (int32_t)top_win->h;
                        her_refresh_all();
                        fb_present();
                        continue;
                    }
                }

                int her_inside = (win_clicked >= 0);

                if (!her_inside) {
                    agent_global_focus = 1;
                    esc_clic(mouse_x, mouse_y, cur_w, cur_h);          /* SOMA_771_ESCRITORIO: seleccionar o abrir un icono */
                    her_refresh_all();
                    fb_present();
                    continue;
                }

                if (current_app != APP_DESKTOP) {
                    agent_global_focus = 0;   /* SOMA_285_CHAT: el chat tiene su propio cuadro de texto (el orbe no se queda las teclas) */
                    if (current_app == APP_YOUTUBE) {                /* SOMA_250_YOUTUBE */
                        youtube_handle_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_YOUTUBE);
                    } else
                    if (current_app == APP_RECORDER) {               /* SOMA_177_T480S */
                        recorder_handle_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_RECORDER);
                    } else
                    if (current_app == APP_CAPTURE) {                /* SOMA_179_T480S */
                        capapp_handle_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_CAPTURE);
                    } else
                    if (current_app == APP_CAMERA) {                 /* SOMA_178_T480S */
                        camapp_handle_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_CAMERA);
                    } else
                    if (current_app == APP_CORREO) {                 /* SOMA_295_CORREO */
                        correo_handle_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_CORREO);
                    } else
                    if (current_app == APP_AGENDA) {                 /* SOMA_272_AGENDA */
                        agenda_gui_handle_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_AGENDA);
                    } else
                    if (current_app == APP_SYSMON) {                 /* PARCHE 089 */
                        if (sysmon_handle_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h) == 2) { HER_SYNC_WIN(); her_refresh_all(); }
                        else her_pinta_app(APP_SYSMON);
                    } else
                    if (current_app == APP_DISCOS) {                 /* SOMA_331_DISCOS */
                        discos_gui_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_DISCOS);
                    } else
                    if (current_app == APP_AGENTS) {                 /* SOMA_338_AGENTES: Detener, Probar */
                        agentes_gui_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_AGENTS);
                    } else
                    if (current_app == APP_MONTAJE) {                /* SOMA_624_MONTAJE_APP */
                        (void)montaje_gui_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_MONTAJE);
                    } else
                    if (current_app == APP_PRESENTA) {               /* SOMA_633_PRES_VENTANA */
                        (void)pres_gui_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_PRESENTA);
                    } else
                    if (current_app == APP_COMPRESOR) {              /* SOMA_460_COMPRESOR */
                        (void)arc_gui_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_COMPRESOR);
                    } else
                    if (current_app == APP_PARTITURA) {              /* SOMA_451_PARTITURAS */
                        (void)partitura_gui_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_PARTITURA);
                    } else
                    if (current_app == APP_WIKI) {                   /* SOMA_438_WIKIPEDIA */
                        wiki_gui_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_WIKI);
                    } else
                    if (current_app == APP_RED) {                    /* SOMA_437_RED (2: se abrio el navegador con la web del equipo) */
                        if (red_gui_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h) == 2) { HER_SYNC_WIN(); her_refresh_all(); }
                        else her_pinta_app(APP_RED);
                    } else
                    if (current_app == APP_MEGADRIVE) {              /* SOMA_372_MEGADRIVE */
                        (void)md_app_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_MEGADRIVE);
                    } else
                    if (current_app == APP_MINERO) {                 /* SOMA_415_MINERO */
                        (void)minero_gui_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_MINERO);
                    } else
                    if (current_app == APP_DESCARGAS) {              /* SOMA_733_GESTOR_DESCARGAS */
                        (void)gestor_app_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_DESCARGAS);
                    } else
                    if (current_app == APP_SOMAPC) {   /* SOMA_1203_PC_VENTANA: SOMA PC */
                        (void)pc_app_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_SOMAPC);
                    } else
                    if (current_app == APP_SOMAMAC) {   /* SOMA_1224_MAC_VENTANA: SOMA MAC */
                        (void)mac_app_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_SOMAMAC);
                    } else
                    if (current_app == APP_NEOEST) {   /* SOMA_1411_NEOGEO_ESTUDIO: Crear juegos */
                        (void)neo_est_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_NEOEST);
                    } else
                    if (current_app == APP_OBSERVATORIO) {   /* SOMA_1065_OBS_APP: el Observatorio */
                        (void)obs_gui_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_OBSERVATORIO);
                    } else
                    if (current_app == APP_MODELADO) {               /* SOMA_813_MODELADO_3D */
                        (void)m3d_gui_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_MODELADO);
                    } else
                    if (current_app == APP_CALCULADORA) {            /* SOMA_373_MATEMATICO */
                        (void)calc_app_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_CALCULADORA);
                    } else
                    if (current_app == APP_VPN) {                    /* SOMA_371_VPN */
                        (void)vpn_app_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_VPN);
                    } else
                    if (current_app == APP_SSH) {                    /* SOMA_370_SSH */
                        (void)ssh_app_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_SSH);
                    } else
                    if (current_app == APP_DOCUMENTO) {              /* SOMA_368_DOCUMENTOS */
                        (void)doc_gui_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_DOCUMENTO);
                    } else
                    if (current_app == APP_HOJA) {                   /* SOMA_359_HOJA_VENTANA */
                        int rc = hoja_gui_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        if (rc == 5) { her_open_app(APP_CORREO, cur_w, cur_h); HER_SYNC_WIN(); her_refresh_all(); }   /* SOMA_360: la hoja adjunta en un correo */
                        else her_pinta_app(APP_HOJA);
                    } else
                    if (current_app == APP_CONTACTOS) {              /* SOMA_357_CONTACTOS: la Camara (foto del contacto) o el Correo */
                        int rc = contactos_gui_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        if (rc == 2) { her_open_app(APP_CAMERA, cur_w, cur_h); HER_SYNC_WIN(); her_refresh_all(); }
                        else if (rc == 3) { her_open_app(APP_CORREO, cur_w, cur_h); HER_SYNC_WIN(); correo_redactar_a(contactos_gui_email()); her_refresh_all(); }
                        else if (rc == 4) { her_open_app(APP_HOJA, cur_w, cur_h); HER_SYNC_WIN(); her_refresh_all(); }   /* SOMA_360: la libreta en una hoja */
                        else her_pinta_app(APP_CONTACTOS);
                    } else
                    if (current_app == APP_NOTICIAS) {               /* SOMA_337_NOTICIAS: un titular se abre en el Navegador */
                        if (noticias_gui_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h) == 3) {
                            char url[NT_URL]; const char *u = noticias_gui_url(); uint32_t k = 0; while (u[k] && k + 1 < sizeof url) { url[k] = u[k]; k++; } url[k] = 0;
                            her_open_app(APP_WEB_BROWSER, cur_w, cur_h); HER_SYNC_WIN(); browser_load_url(url); her_refresh_all();
                        } else her_pinta_app(APP_NOTICIAS);
                    } else
                    if (current_app == APP_PDF) {                    /* PARCHE 088 */
                        pdfview_handle_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_PDF);
                    } else
                    if (current_app == APP_SETTINGS) {               /* PARCHE 085 */
                        if (settings_handle_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h)) her_refresh_all();
                        else her_pinta_app(APP_SETTINGS);
                    } else if (current_app == APP_WEB_BROWSER) {
                        int act = browser_handle_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        if (act == 1) { her_aparta_activa(); continue; }
                        her_pinta_app(APP_WEB_BROWSER);
                    } else if (current_app == APP_IMAGE_VIEWER) {
                        int act = imgview_handle_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        if (act == 1) { her_aparta_activa(); continue; }
                        her_pinta_app(APP_IMAGE_VIEWER);
                    } else if (current_app == APP_CODER_APP) {
                        int act = coder_app_handle_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        if (act == 1) { her_aparta_activa(); continue; }
                        her_pinta_app(APP_CODER_APP);
                    } else if (current_app == APP_PAINT) {
                        int act = paint_handle_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        if (act == 1) { her_aparta_activa(); continue; }
                                            her_pinta_app(APP_PAINT);
                } else if (current_app == APP_MEDIA) {
                    media_handle_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                    her_pinta_app(APP_MEDIA);
                } else if (current_app == APP_SOMA_APP) {
                    gui_soma_win_record_click(); /*PL12_SOMA_CLICK*/
                } else if (current_app == APP_LAYOUT) {
                        int act = layout_handle_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        if (act == 1) { her_aparta_activa(); continue; }
                        else { her_pinta_app(APP_LAYOUT); }
                    } else if (current_app == APP_AGENT_MEMORY) {
                        int act = memview_handle_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        if (act == 1) { her_aparta_activa(); continue; }
                        else if (act == 4) {
                            const char *sel_file = memview_get_selected_path();
                            if (sel_file && *sel_file) {
                                her_open_notepad_path(sel_file, cur_w, cur_h);   /* SOMA_211_NOTAS */
                                HER_SYNC_WIN(); her_refresh_all();
                            }
                        } else {
                            her_pinta_app(APP_AGENT_MEMORY);
                        }
                    } else if (current_app == APP_NOTEPAD) {
                        notepad_handle_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        her_pinta_app(APP_NOTEPAD);
                    } else if (current_app == APP_FILE_MANAGER) {
                        char target_file[512]; target_file[0] = '\0';     /* SOMA_766_FECHAS: rutas largas (antes 160) */
                        int action = fm_handle_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h, target_file, sizeof(target_file));
                        if (action == 5) { /* SOMA_PARCHE_ARCHIVOS: el explorador ha abierto otra ventana */
                            HER_SYNC_WIN(); her_refresh_all();
                        } else if (action == 2) {
                            her_open_app_path(APP_IMAGE_VIEWER, target_file, cur_w, cur_h); HER_SYNC_WIN(); her_refresh_all();   /* SOMA_212_IMAGENES */
                        } else if (action == 3) {
                            current_app = APP_WEB_BROWSER; render_desktop(); browser_load_url(target_file); her_pinta_app(APP_WEB_BROWSER);
                        } else if (action == 4) {
                            her_open_notepad_path(target_file, cur_w, cur_h); HER_SYNC_WIN(); her_refresh_all();   /* SOMA_211_NOTAS */
                        } else {
                            her_pinta_app(APP_FILE_MANAGER);
                        }
                    } else if (current_app == APP_TERMINAL_SHELL) {
                        struct term_edit ted = { cur_cmd, &cur_cmd_len, &cur_cursor_pos, sizeof(cur_cmd) };
                        term_mouse_down(mouse_x, mouse_y, win_x, win_y, win_w, win_h, &ted);
                        her_pinta_app(APP_TERMINAL_SHELL);
                    } else if (current_app == APP_AGENT_CHAT) {                     /* SOMA_285_CHAT */
                        int act = chat_handle_click(mouse_x, mouse_y, win_x, win_y, win_w, win_h);
                        if (act == 3) {                                              /* un enlace: al Navegador */
                            char url[1024]; const char *u = chat_url(); uint32_t k = 0; while (u[k] && k + 1 < sizeof url) { url[k] = u[k]; k++; } url[k] = 0;
                            her_open_app(APP_WEB_BROWSER, cur_w, cur_h); HER_SYNC_WIN(); browser_load_url(url); her_refresh_all();
                        } else if (act == 4) { her_open_notepad_path(chat_path(), cur_w, cur_h); HER_SYNC_WIN(); her_refresh_all(); }
                        else if (act == 5) { her_open_app_path(APP_IMAGE_VIEWER, chat_path(), cur_w, cur_h); HER_SYNC_WIN(); her_refresh_all(); }
                        else her_pinta_app(APP_AGENT_CHAT);
                    }
                }
            }
            fb_present();
        }

        VRM("el rat\303\263n");
        if (kgetc_ready()) {
            char c = kgetc();
            her_vr_tecla = (uint8_t)c; her_vr_tecla_app = current_app;   /* SOMA_815_RESTO_DESDE */
            if (c == 27 && timer_get_uptime_ms() - hz_cierre_ms < 250u) continue;   /* SOMA_472_HZ_CAMPO: el Esc que cerro una superficie no llega a la ventana */
            if (c == '\t' && !gui_bloqueo_activo && !gui_pp_activo && hz_alt_abajo()) {   /* SOMA_475_HZ_TECLAS: Alt+Tab (con una sola ventana no hace nada: no es un tabulador) */
                hz_alttab(cur_w, cur_h);
                HER_SYNC_WIN(); her_refresh_all();
                mouse_draw_cursor(mouse_x, mouse_y);
                fb_present();
                continue;
            }
            if (c == 12 && hz_alt_abajo() && !gui_bloqueo_activo) {   /* SOMA_601_ACCESIBILIDAD: Control+Alt+L lee la ventana activa */
                acc_lee_pide();
                HER_SYNC_WIN(); her_refresh_all();
                if (acc_lee_pendiente()) { acc_captura_empieza(0, 0, (int32_t)cur_w, (int32_t)cur_h); acc_lee_pide(); render_desktop(); acc_captura_fin(); }   /* sin ventanas: el escritorio */
                mouse_draw_cursor(mouse_x, mouse_y);
                fb_present();
                continue;
            }
            if (soma_clip_gui_key(c)) continue;   /* SOMA_PARCHE_PORTAPAPELES */
            acct_set_owner((uint8_t)(ACCT_APP0 + current_app));   /* PARCHE 089 */
            if (current_app == APP_TERMINAL_SHELL) term_cursor_vivo();       /* SOMA_681_QUIETA */
            if (current_app == APP_TERMINAL_SHELL) {                          /* SOMA_673_PESTANAS: Ctrl+T, Ctrl+D, Ctrl+AvPag/RePag */
                extern int keyboard_last_mods(void);
                int ctl = keyboard_last_mods() & 1, r = 0;
                if (ctl && (c == 20 || (c == 4 && !(keyboard_last_mods() & 4)))) r = term_nueva(c == 4) ? 1 : 0;   /* 683: Ctrl+Supr no */
                else if (ctl && (c == 28 || c == 29)) r = term_pestana_otra(c == 29 ? 1 : -1);
                if (r) { HER_SYNC_WIN(); her_refresh_all(); fb_present(); continue; }
            }
            if (current_app == APP_TERMINAL_SHELL && !tbg_live) {             /* SOMA_670_BUSCAR: Ctrl+F (la flecha derecha tambien es 6: sin Ctrl) */
                extern int keyboard_last_mods(void);
                if (term_busca_pantalla(c, (keyboard_last_mods() & 5) == 1)) {   /* SOMA_683: Ctrl+flecha derecha no es Ctrl+F */ her_pinta_app(APP_TERMINAL_SHELL); fb_present(); continue; }
            }
            if (current_app == APP_TERMINAL_SHELL && term_menu_activo()) {   /* SOMA_658_MENU */
                int usa = 1;
                if (c == '\t' || c == 14) term_menu_mueve(1);
                else if (c == 16) term_menu_mueve(-1);
                else if (c == '\r' || c == '\n' || c == 6) {
                    static char nl[600]; cur_cmd[cur_cmd_len] = 0;
                    uint32_t n = tc_menu_aplica(cur_cmd, term_menu_elegido(), nl, sizeof nl);
                    if (n + 1 < sizeof(cur_cmd)) { for (uint32_t i = 0; i <= n; i++) cur_cmd[i] = nl[i]; cur_cmd_len = n; cur_cursor_pos = n; }
                    term_menu_cierra();
                } else if (c == 27) term_menu_cierra();
                else { term_menu_cierra(); usa = 0; }
                if (usa) { term_note_input(); her_pinta_app(APP_TERMINAL_SHELL); fb_present(); continue; }
            }
            if (current_app == APP_TERMINAL_SHELL && !tbg_live && term_busca_tecla(c)) {   /* SOMA_651_HISTORIAL: Ctrl+R */
                her_pinta_app(APP_TERMINAL_SHELL); fb_present(); continue;
            }
            if (current_app == APP_TERMINAL_SHELL && !tbg_live) {             /* SOMA_683_EDICION: editar la linea como en bash/zsh */
                extern int keyboard_last_mods(void);
                int md = keyboard_last_mods(), ctl = md & 1, ext = md & 4, op = 0;
                static char corte[256];
                if (c == 2) op = ctl ? TCE_PAL_IZQ : TCE_IZQ;
                else if (c == 6 && ext) op = ctl ? TCE_PAL_DER : (cur_cursor_pos < cur_cmd_len ? TCE_DER : 0);   /* al final: la sugerencia (651) */
                else if (c == 4 && ext) op = TCE_BORRA_DELANTE;              /* Supr */
                else if (c == '\b' || c == 127) op = TCE_BORRA_ATRAS;
                else if (c == 21) op = TCE_CORTA_INICIO;                     /* Ctrl+U */
                else if (c == 11) op = TCE_CORTA_FIN;                        /* Ctrl+K */
                else if (c == 23) op = TCE_CORTA_PALABRA;                    /* Ctrl+W (Ctrl+Y sigue siendo el historial del portapapeles) */
                if (op) {
                    uint32_t ln = cur_cmd_len, ps = cur_cursor_pos;
                    corte[0] = 0;
                    if (tc_edita(cur_cmd, sizeof(cur_cmd), &ln, &ps, op, corte, sizeof corte)) { cur_cmd_len = ln; cur_cursor_pos = ps; }
                    if (corte[0]) { extern void tc_clip_set(const char *s, int n); int k = 0; while (corte[k]) k++; tc_clip_set(corte, k); }   /* lo cortado, al portapapeles: Ctrl+V */
                    term_cursor_vivo(); term_set_sugerencia("", 0);
                    her_pinta_app(APP_TERMINAL_SHELL); fb_present(); continue;
                }
                if (c == 12 && !ext) {                                       /* Ctrl+L: limpia la pantalla (la linea se queda) */
                    term_clear(); her_pinta_app(APP_TERMINAL_SHELL); fb_present(); continue;
                }
            }
            if (c == 27 && her_voz_escape()) continue;                       /* SOMA_244_VOZ: Esc cancela el dictado */
            if (her_ayuda_tecla(c)) continue;                                /* SOMA_294_AYUDA: Esc con una tarjeta de ayuda a la vista */
            if (c == 27 && current_app != APP_NOTEPAD && her_stop_escape(agent_global_focus || current_app == APP_DESKTOP)) continue;   /* SOMA_256: Esc detiene la lectura o la mision */
            if (c == 27 && current_app == APP_CORREO) { if (correo_escape()) { her_pinta_app(APP_CORREO); fb_present(); } else her_aparta_activa(); continue; }   /* SOMA_295_CORREO */
            if (c == 27 && current_app == APP_AGENT_CHAT) { (void)chat_escape(); her_pinta_app(APP_AGENT_CHAT); fb_present(); continue; }   /* SOMA_285_CHAT: Esc no sale del escritorio */
            if (c == 27 && !her_esc_propio(current_app) && current_app != APP_WEB_BROWSER) {   /* SOMA_359_HOJA_VENTANA: las apps con Esc propio lo atienden mas abajo (antes Esc salia del escritorio); SOMA_486_HZ_WEB: con Horizonte, el navegador tambien (suelta la barra de direcciones, cierra la busqueda) */
                if (current_app == APP_TERMINAL_SHELL && term_popup_open()) {      /* SOMA_PARCHE_024_TERM: Esc cierra el menu */
                    term_popup_close();
                    her_pinta_app(APP_TERMINAL_SHELL);
                    fb_present(); continue;
                }
                if (current_app == APP_SOMA_APP) {                                  /* SOMA_239: Esc cierra la ventana de la aplicacion (SOMA-LANG */
                    her_aparta_activa();                                 /* o Python), como dice su referencia; antes salia del escritorio */
                    continue;
                }
                if (current_app == APP_TERMINAL_SHELL && term_pagina_activa()) {    /* SOMA_652_PAGINA: Esc deja de paginar */
                    term_pagina_cierra();
                    her_pinta_app(APP_TERMINAL_SHELL);
                    fb_present(); continue;
                }
                if (current_app == APP_TERMINAL_SHELL && tbg_live_stop()) {         /* SOMA_237_PYTHON: Esc para python */
                    her_pinta_app(APP_TERMINAL_SHELL);
                    fb_present(); continue;
                }
                if (current_app == APP_FILE_MANAGER && fm_escape()) {              /* SOMA_PARCHE_028_UI */
                    her_pinta_app(APP_FILE_MANAGER);
                    fb_present(); continue;
                }
                if (current_app == APP_CODER_APP) {                                 /* PARCHE 093: Esc cierra barras/seleccion del editor, no sale del escritorio */
                    if (coder_app_escape()) { her_pinta_app(APP_CODER_APP); fb_present(); }
                    continue;
                }
                if (current_app == APP_LAYOUT && layout_escape()) {                /* SOMA_254: Esc suelta el campo de texto antes de cerrar */
                    her_pinta_app(APP_LAYOUT);
                    fb_present(); continue;
                }
                if (current_app == APP_YOUTUBE && youtube_escape()) {              /* SOMA_250_YOUTUBE: Esc sale de la caja de busqueda o del video */
                    her_pinta_app(APP_YOUTUBE);
                    fb_present(); continue;
                }
                if (current_app == APP_NOTEPAD && notepad_escape()) {              /* SOMA_PARCHE_028_UI: Esc cierra el menu o el dialogo del Notepad */
                    her_pinta_app(APP_NOTEPAD);
                    fb_present(); continue;
                }
                if (current_app == APP_NOTEPAD && her_stop_escape(0)) continue;    /* SOMA_256: en el Bloc de notas, Esc para la lectura despues de cerrar menus */
                continue;                                                           /* SOMA_486_HZ_WEB; SOMA_489_HZ_UNICO: Esc nunca saca del escritorio al modo texto */
            }

            {                                                                /* SOMA_484_HZ_PANEL; SOMA_491_LIMPIEZA: en el escritorio vacio, las letras abren el panel */
                agent_global_focus = 0;
                if (current_app == APP_DESKTOP && esc_tecla(c, fb_get_width(), fb_get_height())) { her_refresh_all(); fb_present(); continue; }   /* SOMA_771_ESCRITORIO */
                if (current_app == APP_DESKTOP) { if ((uint8_t)c >= 32 && c != 127) hzp_pide_letra(c); continue; }
            }
            if (current_app == APP_SOMA_APP) { /*PL12_SOMA_KEY*/
                if (c == 27) {
                    her_aparta_activa();
                } else {
                    gui_soma_win_push_key((int)(unsigned char)c);
                }
                continue;
            }
            if (current_app == APP_CODER_APP) {
                coder_app_handle_key(c);
                her_pinta_app(APP_CODER_APP);
                fb_present();
                continue;
            }
            if (current_app == APP_AGENTS) {                     /* SOMA_338_AGENTES: Esc cierra la ventana */
                if (!agentes_gui_key(c) && c == 27) { her_aparta_activa(); continue; }
                her_pinta_app(APP_AGENTS);
                fb_present();
                continue;
            }

            if (current_app == APP_YOUTUBE) {                    /* SOMA_250_YOUTUBE */
                youtube_handle_key(c); her_pinta_app(APP_YOUTUBE); fb_present(); continue;
            }
            if (current_app == APP_CAPTURE) {                    /* SOMA_179_T480S */
                if (c == 27) { her_aparta_activa(); continue; }
                capapp_handle_key(c); her_pinta_app(APP_CAPTURE); fb_present(); continue;
            }
            if (current_app == APP_CAMERA) {                     /* SOMA_178_T480S */
                if (c == 27) { her_aparta_activa(); continue; }
                camapp_handle_key(c); her_pinta_app(APP_CAMERA); fb_present(); continue;
            }
            if (current_app == APP_RECORDER) {                   /* SOMA_177_T480S */
                if (c == 27 && !recorder_dialogo()) { micrec_stop(); her_aparta_activa(); continue; }   /* SOMA_930: con el cuadro abierto, Esc es suyo */
                recorder_handle_key(c); her_pinta_app(APP_RECORDER); fb_present(); continue;
            }
            if (current_app == APP_CORREO) {                     /* SOMA_295_CORREO: Esc ya se atendio arriba */
                correo_handle_key(c); her_pinta_app(APP_CORREO); fb_present(); continue;
            }
            if (current_app == APP_AGENDA) {                     /* SOMA_272_AGENDA */
                if (c == 27) { her_aparta_activa(); continue; }
                agenda_gui_handle_key(c); her_pinta_app(APP_AGENDA); fb_present(); continue;
            }
            if (current_app == APP_SYSMON) {                     /* PARCHE 089 */
                if (c == 27) { her_aparta_activa(); continue; }
                sysmon_handle_key(c); her_pinta_app(APP_SYSMON); fb_present(); continue;
            }
            if (current_app == APP_DISCOS) {                     /* SOMA_331_DISCOS: Esc cierra el dialogo; sin dialogo, la ventana */
                if (!discos_gui_key(c) && c == 27) { her_aparta_activa(); continue; }
                her_pinta_app(APP_DISCOS); fb_present(); continue;
            }
            if (current_app == APP_PRESENTA) {                   /* SOMA_633_PRES_VENTANA: Esc sin nada abierto cierra */
                if (!pres_gui_key(c) && c == 27) { her_aparta_activa(); continue; }
                her_pinta_app(APP_PRESENTA); fb_present(); continue;
            }
            if (current_app == APP_MONTAJE) {                    /* SOMA_624_MONTAJE_APP: Esc sin nada abierto cierra */
                if (!montaje_gui_key(c) && c == 27) { her_aparta_activa(); continue; }
                her_pinta_app(APP_MONTAJE); fb_present(); continue;
            }
            if (current_app == APP_COMPRESOR) {                  /* SOMA_460_COMPRESOR: Esc sin nada abierto cierra */
                if (!arc_gui_key(c) && c == 27) { her_aparta_activa(); continue; }
                her_pinta_app(APP_COMPRESOR); fb_present(); continue;
            }
            if (current_app == APP_PARTITURA) {                  /* SOMA_451_PARTITURAS: las letras escriben notas; Esc sin nada abierto cierra */
                if (!partitura_gui_key(c) && c == 27) { her_aparta_activa(); continue; }
                her_pinta_app(APP_PARTITURA); fb_present(); continue;
            }
            if (current_app == APP_WIKI) {                       /* SOMA_438_WIKIPEDIA: Esc cierra las sugerencias o la pregunta; si no, la ventana */
                if (!wiki_gui_key(c) && c == 27) { her_aparta_activa(); continue; }
                her_pinta_app(APP_WIKI); fb_present(); continue;
            }
            if (current_app == APP_RED) {                        /* SOMA_437_RED: Esc cierra el nombre o quita la seleccion; si no, la ventana */
                if (!red_gui_key(c) && c == 27) { her_aparta_activa(); continue; }
                her_pinta_app(APP_RED); fb_present(); continue;
            }
            if (current_app == APP_MINERO) {                     /* SOMA_415_MINERO: Esc quita lo elegido; sin nada, cierra */
                if (!minero_gui_key(c) && c == 27) { her_aparta_activa(); continue; }
                her_pinta_app(APP_MINERO); fb_present(); continue;
            }
            if (current_app == APP_DESCARGAS) {                  /* SOMA_733_GESTOR_DESCARGAS: Esc deja el campo; si no, cierra */
                if (!gestor_app_key(c) && c == 27) { her_aparta_activa(); continue; }
                her_pinta_app(APP_DESCARGAS); fb_present(); continue;
            }
            if (current_app == APP_SOMAPC) {   /* SOMA_1203_PC_VENTANA: SOMA PC */
                if (!pc_app_key(c) && c == 27) { her_aparta_activa(); continue; }
                her_pinta_app(APP_SOMAPC); fb_present(); continue;
            }
            if (current_app == APP_SOMAMAC) {   /* SOMA_1224_MAC_VENTANA: SOMA MAC */
                if (!mac_app_key(c) && c == 27) { her_aparta_activa(); continue; }
                her_pinta_app(APP_SOMAMAC); fb_present(); continue;
            }
            if (current_app == APP_NEOEST) {   /* SOMA_1411_NEOGEO_ESTUDIO: Crear juegos */
                if (!neo_est_key(c) && c == 27) { her_aparta_activa(); continue; }
                her_pinta_app(APP_NEOEST); fb_present(); continue;
            }
            if (current_app == APP_OBSERVATORIO) {   /* SOMA_1065_OBS_APP: el Observatorio */
                if (!obs_gui_key(c) && c == 27) { her_aparta_activa(); continue; }
                her_pinta_app(APP_OBSERVATORIO); fb_present(); continue;
            }
            if (current_app == APP_MODELADO) {                   /* SOMA_813_MODELADO_3D: Esc deja de escribir o quita lo elegido; si no, cierra */
                if (!m3d_gui_key(c) && c == 27) { her_aparta_activa(); continue; }
                her_pinta_app(APP_MODELADO); fb_present(); continue;
            }
            if (current_app == APP_CALCULADORA) {                /* SOMA_373_MATEMATICO: Esc borra la entrada; vacia, cierra */
                if (!calc_app_key(c) && c == 27) { her_aparta_activa(); continue; }
                her_pinta_app(APP_CALCULADORA); fb_present(); continue;
            }
            if (current_app == APP_MEGADRIVE) {                  /* SOMA_372_MEGADRIVE: jugando, el teclado es el mando (Esc = pausa) */
                if (!md_app_key(c) && c == 27) { her_aparta_activa(); continue; }
                her_pinta_app(APP_MEGADRIVE); fb_present(); continue;
            }
            if (current_app == APP_VPN) {                        /* SOMA_371_VPN: Esc vuelve a la lista; en la lista, cierra */
                if (!vpn_app_key(c) && c == 27) { her_aparta_activa(); continue; }
                her_pinta_app(APP_VPN); fb_present(); continue;
            }
            if (current_app == APP_SSH) {                        /* SOMA_370_SSH: en la terminal todas las teclas van al equipo (Esc tambien) */
                if (!ssh_app_key(c) && c == 27) { her_aparta_activa(); continue; }
                her_pinta_app(APP_SSH); fb_present(); continue;
            }
            if (current_app == APP_DOCUMENTO) {                  /* SOMA_368_DOCUMENTOS: Esc cierra menus, barras y la IA; sin nada, la ventana */
                if (!doc_gui_key(c) && c == 27) { her_aparta_activa(); continue; }
                her_pinta_app(APP_DOCUMENTO); fb_present(); continue;
            }
            if (current_app == APP_HOJA) {                       /* SOMA_359_HOJA_VENTANA: Esc cancela la edicion, cierra menus y barras; sin nada, la ventana */
                if (!hoja_gui_key(c) && c == 27) { her_aparta_activa(); continue; }
                her_pinta_app(APP_HOJA); fb_present(); continue;
            }
            if (current_app == APP_CONTACTOS) {                  /* SOMA_357_CONTACTOS: Esc cierra la edicion o la barra; sin nada abierto, la ventana */
                if (!contactos_gui_key(c) && c == 27) { her_aparta_activa(); continue; }
                her_pinta_app(APP_CONTACTOS); fb_present(); continue;
            }
            if (current_app == APP_NOTICIAS) {                   /* SOMA_337_NOTICIAS: Esc cierra los ajustes; sin ajustes, la ventana */
                if (!noticias_gui_key(c) && c == 27) { her_aparta_activa(); continue; }
                her_pinta_app(APP_NOTICIAS); fb_present(); continue;
            }
            if (current_app == APP_PDF) {                        /* PARCHE 088 */
                if (c == 27) { her_aparta_activa(); continue; }
                pdfview_handle_key(c); her_pinta_app(APP_PDF); fb_present(); continue;
            }
            if (current_app == APP_SETTINGS) {                   /* PARCHE 085 */
                if (c == 27) { her_aparta_activa(); continue; }
                if (settings_handle_key(c)) her_refresh_all(); else her_pinta_app(APP_SETTINGS);
                fb_present(); continue;
            }
            if (current_app == APP_WEB_BROWSER) {
                browser_handle_key(c); her_pinta_app(APP_WEB_BROWSER); fb_present(); continue;
            }
            if (current_app == APP_IMAGE_VIEWER) {
                imgview_handle_key(c); her_pinta_app(APP_IMAGE_VIEWER); fb_present(); continue;
            }
            if (current_app == APP_FILE_MANAGER) {
                fm_handle_key(c); her_pinta_app(APP_FILE_MANAGER); fb_present(); continue;
            }
            if (current_app == APP_NOTEPAD) {
                notepad_handle_key(c); her_pinta_app(APP_NOTEPAD); fb_present(); continue;
            }
            if (current_app == APP_AGENT_MEMORY) {
                memview_handle_key(c); her_pinta_app(APP_AGENT_MEMORY); fb_present(); continue;
            }
            if (current_app == APP_AGENT_CHAT) {                              /* SOMA_285_CHAT */
                chat_handle_key(c); her_pinta_app(APP_AGENT_CHAT); fb_present(); continue;
            }
            if (current_app == APP_MEDIA) {
                media_handle_key(c); her_pinta_app(APP_MEDIA); fb_present(); continue;
            }
            if (current_app == APP_PAINT) {
                if (c == 27) { her_aparta_activa(); continue; }
                paint_handle_key(c); her_pinta_app(APP_PAINT); fb_present(); continue;
            }
            if (current_app == APP_LAYOUT) {
                if (c == 27 && !layout_escape()) {
                    her_aparta_activa();
                    continue;
                }
                layout_handle_key(c); her_pinta_app(APP_LAYOUT); fb_present(); continue;
            }

            if (current_app == APP_TERMINAL_SHELL) {
                struct term_edit ted = { cur_cmd, &cur_cmd_len, &cur_cursor_pos, sizeof(cur_cmd) };
                if (term_key(c, &ted)) {
                    her_pinta_app(APP_TERMINAL_SHELL);
                    fb_present(); continue;
                }
            }
            if (c == 3 && current_app == APP_TERMINAL_SHELL) {              /* SOMA_649_TERMINAL_VIVA: Ctrl+C sin seleccion: parar */
                term_note_input();
                int aqui = her_term_live > 0 ? her_term_live : 0;               /* SOMA_679_PESTANAS_VIVAS: solo lo de esta Terminal */
                if (tbg_live_stop()) { }
                else if (g_term_mis_slot == aqui && g_agent_thr_on && !g_agent_thr_done) { term_print("^C"); gui_agent_cancel(); }
                else if (tbg_state == 1 && tbg_ui_slot() != aqui) { term_print("^C"); cur_cmd_len = 0; cur_cursor_pos = 0; cur_cmd[0] = 0; }
                else if (tbg_state == 1 && shell_progreso_cancela()) term_print("^C  \033[1;30m(parando...)\033[0m");   /* SOMA_659_PROGRESO */
                else if (tbg_state == 1) term_print("^C  \033[1;30m(esta orden no se puede cortar a medias; su resultado saldr\303\241 aqu\303\255)\033[0m");
                else {
                    static char e[320]; uint32_t q = 0; e[0] = 0;
                    soma_str_put(e, sizeof e, &q, g_term_ind[0] ? g_term_ind : term_indicador());
                    for (uint32_t i = 0; i < cur_cmd_len && q + 4 < sizeof e; i++) e[q++] = cur_cmd[i];
                    e[q] = 0; soma_str_put(e, sizeof e, &q, "^C");
                    term_print(e);
                    cur_cmd_len = 0; cur_cursor_pos = 0; cur_cmd[0] = 0; term_hist_idx = -1;
                }
                term_set_sugerencia("", 0);
                her_pinta_app(APP_TERMINAL_SHELL); fb_present(); continue;
            }

            if (c == 2) {
                if (cur_cursor_pos > 0) {
                    cur_cursor_pos--;
                    if (current_app == APP_TERMINAL_SHELL) her_pinta_app(APP_TERMINAL_SHELL);
                    else if (current_app == APP_AGENT_CHAT) render_input_bar_chat("soma> ", COLOR_CYAN, win_x, win_y + win_h - 46, win_w, 46, cur_cmd, cur_cmd_len, cur_cursor_pos, 1);
                    fb_present();
                }
                continue;
            }
            if (c == 6 && current_app == APP_TERMINAL_SHELL && cur_cursor_pos == cur_cmd_len) {   /* SOMA_651_HISTORIAL: la flecha escribe la sugerencia */
                const char *cl = term_cola(cur_cmd, cur_cmd_len, cur_cursor_pos);
                if (cl) {
                    while (*cl && cur_cmd_len + 1 < sizeof(cur_cmd)) cur_cmd[cur_cmd_len++] = *cl++;
                    cur_cmd[cur_cmd_len] = 0; cur_cursor_pos = cur_cmd_len; term_note_input();
                    her_pinta_app(APP_TERMINAL_SHELL); fb_present();
                }
                continue;
            }
            if (c == 6) {
                if (cur_cursor_pos < cur_cmd_len) {
                    cur_cursor_pos++;
                    if (current_app == APP_TERMINAL_SHELL) her_pinta_app(APP_TERMINAL_SHELL);
                    else if (current_app == APP_AGENT_CHAT) render_input_bar_chat("soma> ", COLOR_CYAN, win_x, win_y + win_h - 46, win_w, 46, cur_cmd, cur_cmd_len, cur_cursor_pos, 1);
                    fb_present();
                }
                continue;
            }
            if (c == 16 && current_app == APP_TERMINAL_SHELL) {
                term_note_input();
                if (term_hist_count > 0) {
                    if (term_hist_idx == -1) term_hist_idx = term_hist_count - 1;
                    else if (term_hist_idx > 0) term_hist_idx--;
                    cur_cmd_len = 0;
                    while (term_hist[term_hist_idx][cur_cmd_len] && cur_cmd_len < sizeof(cur_cmd)-1) {
                        cur_cmd[cur_cmd_len] = term_hist[term_hist_idx][cur_cmd_len];
                        cur_cmd_len++;
                    }
                    cur_cmd[cur_cmd_len] = '\0';
                    cur_cursor_pos = cur_cmd_len;
                    her_pinta_app(APP_TERMINAL_SHELL);
                    fb_present();
                }
                continue;
            }
            if (c == 14 && current_app == APP_TERMINAL_SHELL) {
                term_note_input();
                if (term_hist_idx != -1) {
                    if (term_hist_idx < term_hist_count - 1) {
                        term_hist_idx++;
                        cur_cmd_len = 0;
                        while (term_hist[term_hist_idx][cur_cmd_len] && cur_cmd_len < sizeof(cur_cmd)-1) {
                            cur_cmd[cur_cmd_len] = term_hist[term_hist_idx][cur_cmd_len];
                            cur_cmd_len++;
                        }
                        cur_cmd[cur_cmd_len] = '\0';
                        cur_cursor_pos = cur_cmd_len;
                    } else {
                        term_hist_idx = -1;
                        cur_cmd_len = 0; cur_cmd[0] = '\0'; cur_cursor_pos = 0;
                    }
                    her_pinta_app(APP_TERMINAL_SHELL);
                    fb_present();
                }
                continue;
            }
            if (c == '\t' && current_app == APP_TERMINAL_SHELL) {
                /* SOMA_647_TERMINAL: Tab completa ordenes y rutas (desde la carpeta actual, con ~) y, si hay varias, las ensena */
                term_note_input();
                {   int intro = 0; const char *sg = term_sugerencia(&intro);    /* SOMA_648_AYUDA: Tab escribe la sugerencia */
                    if (cur_cmd_len == 0 && sg[0]) {
                        uint32_t k = 0; while (sg[k] && k + 2 < sizeof(cur_cmd)) { cur_cmd[k] = sg[k]; k++; }
                        cur_cmd[k] = 0; cur_cmd_len = k; cur_cursor_pos = k; term_set_sugerencia("", 0);
                        her_pinta_app(APP_TERMINAL_SHELL); fb_present(); continue;
                    } }
                {   const char *cl = term_cola(cur_cmd, cur_cmd_len, cur_cursor_pos);   /* SOMA_651_HISTORIAL: Tab escribe lo que propone el historial */
                    if (cl) {
                        while (*cl && cur_cmd_len + 1 < sizeof(cur_cmd)) cur_cmd[cur_cmd_len++] = *cl++;
                        cur_cmd[cur_cmd_len] = 0; cur_cursor_pos = cur_cmd_len;
                        her_pinta_app(APP_TERMINAL_SHELL); fb_present(); continue;
                    } }
                if (cur_cursor_pos == cur_cmd_len) {
                    static const char *nombres[400]; static struct al_ent ents[160]; static char nueva[512], lista[1600];
                    int nn = shell_autocomplete("", 0, nombres, 400);
                    int r = 0;
                    {   /* SOMA_686_SUBORDENES: "papelera re<Tab>" -> "papelera recupera " (sacadas de la descripcion de la orden) */
                        static char subs[24][24]; char nom[32]; uint32_t k = 0; const char *z = cur_cmd; while (*z == ' ') z++;
                        while (z[k] && z[k] != ' ' && k + 1 < sizeof nom) { nom[k] = z[k]; k++; }
                        nom[k] = 0; const char *ds = 0; uint32_t fl = 0;
                        if (k && z[k] == ' ' && !(nom[0] == 'h' && nom[1] == 'e' && nom[2] == 'l' && nom[3] == 'p' && !nom[4]) && shell_command_info(nom, &fl, &ds) && ds) {
                            int ns = tc_subordenes(nom, ds, subs, 24);
                            r = tc_completa_sub(cur_cmd, subs, ns, nueva, sizeof nueva, lista, sizeof lista);
                        }
                    }
                    if (!r) r = tc_completa(cur_cmd, shell_cwd_get(), nombres, nn, arch_lee_carpeta, 0, ents, 160, nueva, sizeof nueva, lista, sizeof lista);
                    if (r && nueva[0]) {
                        uint32_t k = 0; while (nueva[k] && k + 2 < sizeof(cur_cmd)) { cur_cmd[k] = nueva[k]; k++; }
                        cur_cmd[k] = 0; cur_cmd_len = k; cur_cursor_pos = k;
                    }
                    if (lista[0]) {                                           /* SOMA_658_MENU: varias: un menu para elegir */
                        static char ops[60][64]; int no = tc_menu_opciones(lista, ops, 60);
                        if (no > 1) { term_menu_abre(ops, no, term_menu_desc); her_pinta_app(APP_TERMINAL_SHELL); fb_present(); continue; }
                    }
                    if (lista[0]) {
                        static char l2[1700]; uint32_t q = 0; const char *a = "\033[1;30m";
                        while (*a) l2[q++] = *a++;
                        for (uint32_t i = 0; lista[i] && q + 8 < sizeof l2; i++) l2[q++] = lista[i];
                        a = "\033[0m"; while (*a && q + 1 < sizeof l2) l2[q++] = *a++;
                        l2[q] = 0; term_add_line(l2, max_visible_terminal);
                    }
                    her_pinta_app(APP_TERMINAL_SHELL);
                    fb_present();
                }
                continue;
            }

            if (c == '\b' || c == 127) {
                if (cur_cursor_pos > 0) {
                    for (uint32_t i = cur_cursor_pos - 1; i < cur_cmd_len; ++i) cur_cmd[i] = cur_cmd[i + 1];
                    cur_cmd_len--; cur_cursor_pos--; cur_cmd[cur_cmd_len] = '\0';
                    if (current_app == APP_TERMINAL_SHELL) her_pinta_app(APP_TERMINAL_SHELL);
                    else render_input_bar_chat("soma> ", COLOR_CYAN, win_x, win_y + win_h - 46, win_w, 46, cur_cmd, cur_cmd_len, cur_cursor_pos, 1);
                    fb_present();
                }
                continue;
            }

            if (c == '\r' || c == '\n') {
                if (current_app == APP_TERMINAL_SHELL) {
                    term_note_input();
                    {   int intro = 0; const char *sg = term_sugerencia(&intro);    /* SOMA_648_AYUDA: Intro acepta la correccion de una errata */
                        if (cur_cmd_len == 0 && sg[0] && intro && !tbg_live) {
                            uint32_t k = 0; while (sg[k] && k + 2 < sizeof(cur_cmd)) { cur_cmd[k] = sg[k]; k++; }
                            cur_cmd[k] = 0; cur_cmd_len = k; cur_cursor_pos = k;
                        }
                        if (sg[0]) term_set_sugerencia("", 0);
                    }
                    if (tbg_live_enter(cur_cmd, cur_cmd_len)) {         /* SOMA_237_PYTHON: la linea es para python */
                        cur_cmd_len = 0; cur_cursor_pos = 0; cur_cmd[0] = '\0';
                        her_pinta_app(APP_TERMINAL_SHELL);
                        fb_present(); continue;
                    }
                    if (cur_cmd_len == 0) {
                        term_add_line("\033[1;36msoma\033[1;32m>\033[0m", max_visible_terminal);
                        her_pinta_app(APP_TERMINAL_SHELL);
                        fb_present(); continue;
                    }
                    char echo_line[220]; uint32_t ep = 0;
                    const char *prm = g_term_ind[0] ? g_term_ind : term_indicador();   /* SOMA_647_TERMINAL: con la carpeta */
                    { extern const char *shell_confirma_pendiente(const char **m); extern int lcm_hay_pendiente(void); if (shell_confirma_pendiente(0) || lcm_hay_pendiente()) prm = "\033[1;33m\302\277Lo hago? (s/n)\033[0m "; }   /* SOMA_674: la respuesta a SOMA (671) */
                    while (*prm) echo_line[ep++] = *prm++;
                    for (uint32_t i = 0; i < cur_cmd_len && ep < sizeof(echo_line) - 1; ++i) echo_line[ep++] = cur_cmd[i];
                    echo_line[ep] = '\0'; term_add_line(echo_line, max_visible_terminal);
                    term_pagina_marca();                                   /* SOMA_652_PAGINA */

                    {   /* SOMA_678_DIARIO: la respuesta a una pregunta del LCM ("Voy a reiniciar. ¿Lo hago?"): se la pasa a SOMA */
                        extern int lcm_hay_pendiente(void); extern void lcm_quita_pendiente(void);
                        if (lcm_hay_pendiente()) {
                            int r = tc_respuesta_si(cur_cmd);
                            term_set_prompt(her_term_live > 0 ? her_term_live : 0, 0);
                            if (r != 0) {
                                (void)term_mision(cur_cmd);
                                cur_cmd_len = 0; cur_cursor_pos = 0; cur_cmd[0] = '\0';
                                her_pinta_app(APP_TERMINAL_SHELL); fb_present(); continue;
                            }
                            lcm_quita_pendiente();
                            term_add_line("\033[1;30m(no hago lo que propuso SOMA)\033[0m", max_visible_terminal);
                        }
                    }
                    {   /* SOMA_671_CONFIRMA: la respuesta a "¿Lo hago?" de SOMA */
                        extern const char *shell_confirma_pendiente(const char **m); extern void shell_confirma_quita(void);
                        const char *pc = shell_confirma_pendiente(0);
                        if (pc) {
                            int r = tc_respuesta_si(cur_cmd);
                            term_set_prompt(her_term_live > 0 ? her_term_live : 0, 0);
                            if (r == 1) {
                                uint32_t k = 0; while (pc[k] && k + 1 < 256) { cur_cmd[k] = pc[k]; k++; } cur_cmd[k] = 0; cur_cmd_len = k;
                                static char ln[300]; uint32_t q = 0; soma_str_put(ln, sizeof ln, &q, "\033[1;30m> "); soma_str_put(ln, sizeof ln, &q, cur_cmd); soma_str_put(ln, sizeof ln, &q, "\033[0m");
                                term_add_line(ln, max_visible_terminal);
                            } else term_add_line(r == -1 || cur_cmd_len == 0 ? "Vale, no lo hago." : "\033[1;30m(no hago lo que propuso SOMA)\033[0m", max_visible_terminal);
                            shell_confirma_quita();
                            if (r != 1 && (r == -1 || cur_cmd_len == 0)) {
                                cur_cmd_len = 0; cur_cursor_pos = 0; cur_cmd[0] = '\0';
                                her_pinta_app(APP_TERMINAL_SHELL); fb_present(); continue;
                            }
                        }
                    }

                    {   /* SOMA_647_TERMINAL: 64 ordenes y sin repetir la ultima */
                        int igual = term_hist_count > 0;
                        for (uint32_t hp = 0; igual && hp <= cur_cmd_len; hp++) if (term_hist[term_hist_count - 1][hp] != cur_cmd[hp]) igual = 0;
                        if (!igual) {
                            if (term_hist_count >= TERM_HIST) { for (int h = 0; h < TERM_HIST - 1; ++h) memcpy(term_hist[h], term_hist[h + 1], 256); term_hist_count = TERM_HIST - 1; }
                            uint32_t hp = 0; while (cur_cmd[hp] && hp < 255) { term_hist[term_hist_count][hp] = cur_cmd[hp]; hp++; }
                            term_hist[term_hist_count][hp] = '\0';
                            term_hist_count++;
                            term_hist_anota(term_hist[term_hist_count - 1]);   /* SOMA_651_HISTORIAL: al disco, para la proxima vez */
                        }
                    }
                    term_hist_idx = -1;

                    char cmd_run[256]; for (uint32_t i = 0; i <= cur_cmd_len; ++i) cmd_run[i] = cur_cmd[i];
                    cur_cmd_len = 0; cur_cursor_pos = 0; cur_cmd[0] = '\0';

                    {   /* SOMA_683_EDICION: "!$" = el ultimo argumento de la orden anterior ("mkdir Viajes" y luego "cd !$") */
                        int h = term_hist_count - 1;
                        if (h >= 0) { int ig = 1; for (uint32_t k = 0; ig && k < 256; k++) { if (term_hist[h][k] != cmd_run[k]) ig = 0; if (!cmd_run[k]) break; } if (ig) h--; }
                        static char bg[300];
                        if (h >= 0 && tc_bang(cmd_run, term_hist[h], bg, sizeof bg)) {
                            uint32_t k = 0; while (bg[k] && k + 1 < sizeof cmd_run) { cmd_run[k] = bg[k]; k++; } cmd_run[k] = 0;
                            static char ln[320]; uint32_t q = 0; soma_str_put(ln, sizeof ln, &q, "\033[1;30m> "); soma_str_put(ln, sizeof ln, &q, cmd_run); soma_str_put(ln, sizeof ln, &q, "\033[0m");
                            term_add_line(ln, max_visible_terminal);
                        }
                    }
                    {   /* SOMA_668_SINONIMOS: dir, borrar, abre, atras, salir, cls, !!, sudo... a lo de SOMA (y se dice) */
                        static char sn[300], nota[160];
                        extern int shell_alias_expande(const char *linea, char *out, uint32_t cap);
                        static char alx[1024];
                        int sr = shell_alias_expande(cmd_run, alx, sizeof alx) ? 0 : tc_sinonimo(cmd_run, sn, sizeof sn, nota, sizeof nota);   /* SOMA_677: un alias tuyo gana */
                        if (sr == 2 && sn[0] == 's') {                       /* salir: se cierra esta Terminal */
                            her_close_window(her_num_windows - 1);
                            HER_SYNC_WIN(); her_refresh_all(); fb_present(); continue;
                        }
                        if (sr == 2 && (sn[0] == 'p' || sn[0] == 'd')) {     /* SOMA_673_PESTANAS: «nueva pestaña», «divide» */
                            (void)term_nueva(sn[0] == 'd');
                            HER_SYNC_WIN(); her_refresh_all(); fb_present(); continue;
                        }
                        if (sr == 2 && sn[0] == 'l') { term_clear(); her_pinta_app(APP_TERMINAL_SHELL); fb_present(); continue; }
                        if (sr == 2 && sn[0] == 'r') {                       /* !!: la anterior */
                            int h = term_hist_count - 2; while (h >= 0 && tc_sinonimo(term_hist[h], sn, sizeof sn, nota, sizeof nota) == 2 && sn[0] == 'r') h--;
                            if (h < 0) { term_add_line("No hay ninguna orden anterior.", max_visible_terminal); her_pinta_app(APP_TERMINAL_SHELL); fb_present(); continue; }
                            uint32_t k = 0; while (term_hist[h][k] && k + 1 < sizeof cmd_run) { cmd_run[k] = term_hist[h][k]; k++; } cmd_run[k] = 0;
                            static char ln[300]; uint32_t q = 0; soma_str_put(ln, sizeof ln, &q, "\033[1;30m> "); soma_str_put(ln, sizeof ln, &q, cmd_run); soma_str_put(ln, sizeof ln, &q, "\033[0m");
                            term_add_line(ln, max_visible_terminal);
                            sr = tc_sinonimo(cmd_run, sn, sizeof sn, nota, sizeof nota);
                        }
                        if (sr == 1) {
                            if (nota[0]) { static char ln[220]; uint32_t q = 0; soma_str_put(ln, sizeof ln, &q, "\033[1;30m("); soma_str_put(ln, sizeof ln, &q, nota); soma_str_put(ln, sizeof ln, &q, ")\033[0m"); term_add_line(ln, max_visible_terminal); }
                            uint32_t k = 0; while (sn[k] && k + 1 < sizeof cmd_run) { cmd_run[k] = sn[k]; k++; } cmd_run[k] = 0;
                            {   /* SOMA_678_DIARIO: dicho con palabras ("vacia la papelera") y sin vuelta atras: se pregunta (671) */
                                static char mot[200];
                                if (tc_peligrosa(cmd_run, mot, sizeof mot) == 1) {
                                    extern int shell_confirma_propone(const char *orden, const char *motivo);
                                    (void)shell_confirma_propone(cmd_run, mot);
                                    static char l2[400]; uint32_t q = 0;
                                    soma_str_put(l2, sizeof l2, &q, "\033[1;33mVas a hacer:\033[0m "); soma_str_put(l2, sizeof l2, &q, cmd_run);
                                    soma_str_put(l2, sizeof l2, &q, "  \033[1;30m("); soma_str_put(l2, sizeof l2, &q, mot); soma_str_put(l2, sizeof l2, &q, ")\033[0m");
                                    term_add_line(l2, max_visible_terminal);
                                    term_set_prompt(her_term_live > 0 ? her_term_live : 0, "\302\277Lo hago? (s/n) ");
                                    her_pinta_app(APP_TERMINAL_SHELL); fb_present(); continue;
                                }
                            }
                        }
                    }
                    if (cmd_run[0] == 'c' && cmd_run[1] == 'l' && cmd_run[2] == 'e') term_clear();
                    else if (term_explica_error(cmd_run)) { }                /* SOMA_655_ERRORES: "?" tras un error */
                    else if (term_pregunta_ayuda(cmd_run)) { }               /* SOMA_648_AYUDA: "? como comprimo...", "¿como copio...?" */
                    else if (cmd_run[0] == 's' && cmd_run[1] == 'o' && cmd_run[2] == 'm' && cmd_run[3] == 'a' && cmd_run[4] == ' ' && cmd_run[5]) {
                        /* PARCHE 091: "soma <mision>" tambien va al hilo del agente; la terminal no se bloquea.
                         * SOMA_646_ORQUESTA: y lo que hace y responde sale aqui, en la terminal */
                        (void)win_x; (void)win_y; (void)win_w; (void)win_h;
                        const char *ms = cmd_run + 5; while (*ms == ' ') ms++;
                        { int tm = term_mision(ms); if (tm == 1) term_add_line("\033[1;30mSOMA est\303\241 con otra cosa: lo apunto y lo hace en cuanto acabe (aqu\303\255 saldr\303\241).\033[0m", max_visible_terminal);   /* SOMA_679 */
                          else if (tm != 0) term_add_line("SOMA tiene ya demasiadas cosas apuntadas: espera a que termine alguna (Esc para la que est\303\241 en marcha).", max_visible_terminal);
                          else term_add_line("\033[1;30mSOMA trabaja en ello; lo que haga y su respuesta saldr\303\241n aqu\303\255. Puedes seguir usando el sistema.\033[0m", max_visible_terminal); }
                    }
                    else if (ar_frase_tras_orden(cmd_run)) {   /* SOMA_646_ORQUESTA: "copia la receta a Proyectos" es una frase, no la orden copia */
                        { int tm = term_mision(cmd_run); if (tm == 1) term_add_line("\033[1;30mSOMA est\303\241 con otra cosa: lo apunto y lo hace en cuanto acabe (aqu\303\255 saldr\303\241).\033[0m", max_visible_terminal);   /* SOMA_679 */
                          else if (tm != 0) term_add_line("SOMA tiene ya demasiadas cosas apuntadas: espera a que termine alguna (Esc para la que est\303\241 en marcha).", max_visible_terminal);
                          else term_add_line("\033[1;30mSe lo pido a SOMA; lo que haga y su respuesta saldr\303\241n aqu\303\255.\033[0m", max_visible_terminal); }
                    }
                    else if (tbg_state) {
                        term_add_line("Espera: la orden anterior sigue en marcha; su resultado saldr\303\241 aqu\303\255.", max_visible_terminal);
                    }
                    else if (tbg_is_slow(cmd_run) && tbg_start(cmd_run) == 0) {
                        her_tbg_slot = her_term_live;
                        if (tbg_live) term_set_prompt(tbg_ui_slot(), "");      /* SOMA_239: sin "soma>": lo que se escriba es para python */
                        extern int shell_tuberia_ia(const char *linea);
                        term_add_line(tbg_live ? "Python en marcha: lo que escribas aqu\303\255 es para \303\251l; Esc lo para." :
                                      shell_tuberia_ia(cmd_run) ? "\033[1;30mSe lo paso al modelo con lo que ha salido; el resultado saldr\303\241 aqu\303\255.\033[0m" :   /* SOMA_656_TUBERIA */
                                      "En marcha en segundo plano: puedes seguir usando el sistema; el resultado saldr\303\241 aqu\303\255.", max_visible_terminal);
                    }
                    else {
                        static char cmd_out[4096]; cmd_out[0] = '\0';
                        /* SOMA_156B_T480S: muchas ordenes (hw por secciones, dmesg, teclado, pantalla, apic...) imprimen con
                         * kprint y dejan out_buf vacio: en el terminal no se veia nada (en el portatil no hay puerto serie
                         * donde mirarlo). Se captura lo que imprime la orden; si deja texto en out_buf, manda ese (como antes). */
                        static char *cap_txt; enum { CAP_MAX = 64 * 1024 };
                        if (!cap_txt) cap_txt = (char *)kmalloc(CAP_MAX);
                        int capturing = cap_txt && !console_capture_active();
                        if (capturing) console_capture_begin(cap_txt, CAP_MAX, "");
                        uint64_t blk_t0 = timer_get_uptime_ms();                 /* SOMA_660_BLOQUES */
                        int ret = dispatch_command_usuario(cmd_run, cmd_out, sizeof(cmd_out));   /* SOMA_268_ACCESO */
                        uint32_t blk_ms = (uint32_t)(timer_get_uptime_ms() - blk_t0);
                        if (capturing) {
                            uint32_t cn = console_capture_end();
                            uint32_t lo = 0; while (cmd_out[lo]) lo++;
                            int cortado = lo + 2 >= sizeof(cmd_out) && cn > lo;   /* SOMA_652_PAGINA: el bufer se lleno: lo capturado esta entero */
                            if ((cmd_out[0] == '\0' || cortado) && cn) {     /* quita los colores ANSI (ESC [ ... letra) */
                                uint32_t w = 0;
                                for (uint32_t r = 0; r < cn; r++) {
                                    if (cap_txt[r] == 27 && r + 1 < cn && cap_txt[r + 1] == '[') {
                                        r += 2; while (r < cn && !((cap_txt[r] >= 'A' && cap_txt[r] <= 'Z') || (cap_txt[r] >= 'a' && cap_txt[r] <= 'z'))) r++;
                                        continue;
                                    }
                                    cap_txt[w++] = cap_txt[r];
                                }
                                cap_txt[w] = 0;
                            } else cap_txt[0] = 0;
                        }
                        const char *show = cmd_out[0] && !(capturing && cap_txt[0]) ? cmd_out : (capturing && cap_txt[0] ? cap_txt : cmd_out);
                        {   /* SOMA_647_TERMINAL: si la orden escribio una tabla en pantalla y deja en el bufer una linea para los agentes
                             * ("ls": "Archivos: a, b, c"), se ensena la tabla */
                            uint32_t nl_cap = 0, nl_out = 0;
                            if (capturing && cmd_out[0]) { for (const char *z = cap_txt; *z; z++) nl_cap += *z == '\n'; for (const char *z = cmd_out; *z; z++) nl_out += *z == '\n'; }
                            if (nl_cap >= 2 && nl_out == 0) show = cap_txt;
                        }
                        if (show[0] != '\0') {
                            const char *scan = show;
                            int es_err = ay_es_error(show), primera = 1;            /* SOMA_655_ERRORES: el error, en rojo y con que hacer */
                            int lista_ls = 0;                                         /* SOMA_685_COLORES: ls/listar con colores */
                            {   const char *z = cmd_run; while (*z == ' ') z++;
                                lista_ls = (z[0] == 'l' && z[1] == 's' && (!z[2] || z[2] == ' ')) || (z[0] == 'l' && z[1] == 'i' && z[2] == 's' && z[3] == 't' && z[4] == 'a' && z[5] == 'r')
                                           || (z[0] == 't' && z[1] == 'r' && z[2] == 'e' && z[3] == 'e' && (!z[4] || z[4] == ' '));   /* SOMA_687: y tree */
                                for (const char *y = z; lista_ls && *y; y++) if (*y == '|' || *y == '>') lista_ls = 0; }
                            while (*scan) {
                                char line_single[512]; uint32_t lp = 0;   /* SOMA_680_MEMORIA: lineas de hasta 512 (antes se partian en 214) */
                                if (es_err && primera) { const char *a = "\033[1;31m"; while (*a) line_single[lp++] = *a++; }
                                while (*scan && *scan != '\n' && lp < sizeof(line_single) - 6) { if (*scan != '\r') line_single[lp++] = *scan; scan++; }
                                if (es_err && primera) { const char *a = "\033[0m"; while (*a) line_single[lp++] = *a++; }
                                primera = 0;
                                line_single[lp] = '\0'; if (*scan == '\n') scan++;
                                if (lp > 0) { static char lc[640];
                                    if (lista_ls && !es_err && tc_colorea_ls(line_single, lc, sizeof lc)) term_add_line(lc, max_visible_terminal);
                                    else term_add_line(line_single, max_visible_terminal); }
                            }
                            term_bloque_fin(es_err, blk_ms);                     /* SOMA_660_BLOQUES */
                            if (!es_err) { static char sg[300]; if (tc_siguiente(cmd_run, show, sg, sizeof sg)) term_set_sugerencia(sg, 0); }   /* SOMA_663_SIGUIENTE */
                            if (es_err) {
                                ayuda_anota_error(cmd_run, show);
                                static char par[600]; static struct al_ent pe[160];      /* SOMA_684_PARECIDO: "¿querias decir...?" */
                                if (tc_ruta_parecida(cmd_run, shell_cwd_get(), arch_lee_carpeta, 0, pe, 160, par, sizeof par)) {
                                    static char ln[700]; uint32_t q = 0;
                                    soma_str_put(ln, sizeof ln, &q, "\033[1;30m  \302\277Quer\303\255as decir \033[1;33m"); soma_str_put(ln, sizeof ln, &q, par);
                                    soma_str_put(ln, sizeof ln, &q, "\033[1;30m? (Intro lo hace)\033[0m");
                                    term_add_line(ln, max_visible_terminal);
                                    term_set_sugerencia(par, 1);
                                } else
                                term_add_line("\033[1;30m  (escribe \033[1;33m?\033[1;30m y te explico qu\303\251 ha pasado)\033[0m", max_visible_terminal);
                            }
                        } else if (!ret && term_errata(cmd_run)) {             /* SOMA_647_TERMINAL: "agneda hoy" -> "agenda hoy", escrita */
                        } else if (!ret && ar_es_frase(cmd_run)) {             /* SOMA_646_ORQUESTA: una frase, no una orden: para SOMA */
                            { int tm = term_mision(cmd_run); if (tm == 1) term_add_line("\033[1;30mSOMA est\303\241 con otra cosa: lo apunto y lo hace en cuanto acabe (aqu\303\255 saldr\303\241).\033[0m", max_visible_terminal);   /* SOMA_679 */
                              else if (tm != 0) term_add_line("SOMA tiene ya demasiadas cosas apuntadas: espera a que termine alguna (Esc para la que est\303\241 en marcha).", max_visible_terminal);
                              else term_add_line("\033[1;30mSe lo pido a SOMA; lo que haga y su respuesta saldr\303\241n aqu\303\255.\033[0m", max_visible_terminal); }
                        } else if (!ret) {                                  /* SOMA_647_TERMINAL: ¿que orden se queria escribir? */
                            static const char *nombres[400]; const char *sg[3];
                            char w0[40]; uint32_t k = 0; while (cmd_run[k] && cmd_run[k] != ' ' && k + 1 < sizeof w0) { w0[k] = cmd_run[k]; k++; } w0[k] = 0;
                            int nn = shell_autocomplete("", 0, nombres, 400), ns = tc_sugiere(w0, nombres, nn, sg, 3);
                            static char m[300]; uint32_t q = 0;
                            soma_str_put(m, sizeof m, &q, "No existe la orden \033[1;37m"); soma_str_put(m, sizeof m, &q, w0); soma_str_put(m, sizeof m, &q, "\033[0m.");
                            if (ns) {
                                soma_str_put(m, sizeof m, &q, " \302\277Quer\303\255as decir ");
                                for (int i = 0; i < ns; i++) { if (i) soma_str_put(m, sizeof m, &q, i == ns - 1 ? " o " : ", "); soma_str_put(m, sizeof m, &q, "\033[1;33m"); soma_str_put(m, sizeof m, &q, sg[i]); soma_str_put(m, sizeof m, &q, "\033[0m"); }
                                soma_str_put(m, sizeof m, &q, "?");
                            }
                            term_add_line(m, max_visible_terminal);
                            term_add_line("\033[1;30m(help ve las \303\263rdenes; Tab completa; o p\303\255deselo a SOMA con una frase)\033[0m", max_visible_terminal);
                        }
                    }
                    if (!tbg_live) (void)term_indicador();                /* SOMA_647_TERMINAL: cd puede haberla cambiado */
                    her_pinta_app(APP_TERMINAL_SHELL); fb_present(); continue;

                }                                                               /* SOMA_285_CHAT: el chat atiende sus teclas en chat_handle_key */
            }

            if ((uint8_t)c >= 32 && (uint8_t)c != 127) {
                if (current_app == APP_TERMINAL_SHELL) { term_note_input(); if (term_sugerencia(0)[0]) term_set_sugerencia("", 0); }   /* SOMA_648_AYUDA */
                if (cur_cmd_len < sizeof(cur_cmd) - 2) {
                    for (uint32_t i = cur_cmd_len; i > cur_cursor_pos; --i) cur_cmd[i] = cur_cmd[i - 1];
                    cur_cmd[cur_cursor_pos++] = c; cur_cmd_len++; cur_cmd[cur_cmd_len] = '\0';
                    if (current_app == APP_TERMINAL_SHELL) her_pinta_app(APP_TERMINAL_SHELL);
                    else render_input_bar_chat("soma> ", COLOR_CYAN, win_x, win_y + win_h - 46, win_w, 46, cur_cmd, cur_cmd_len, cur_cursor_pos, 1);
                    fb_present();
                }
            }
        }
        VRM("el teclado");
        /* SOMA_PARCHE_007_IDLE: la animacion ya esta limitada por tiempo (33 ms) y el reloj
         * a 1 s; entre medias solo se sondean teclado y raton. Dormir 1 ms deja correr a idle. */
        {   /* SOMA_560_ESCRITORIO_ESPERA: hasta el siguiente latido (como mucho 8 ms) o hasta que llegue algo */
            uint32_t s = 1u;
            if (gui_espera_on && hz_lq_quieto && !gui_rueda_viva() && !her_dragging && !her_resizing && !mouse_left_held() && !kgetc_ready() && !mouse_pendiente() && !mouse_lectura_frecuente()) {
                uint64_t tn = timer_get_uptime_ms(), d = tn - her_last_anim;
                s = d < her152_period ? (uint32_t)(her152_period - d) : 1u;
                /* SOMA_569_REPOSO_VACIO: con el escritorio vacio y SOMA sin trabajo, hasta 50 ms (20 despertares por segundo en vez
                 * de 125): lo unico que no avisa (una orden que termina, SOMA que acaba) se ve como mucho 50 ms despues */
                uint32_t tope = (her_num_windows == 0 && !her_agent_busy && !(g_agent_thr_on && !g_agent_thr_done)) ? 50u : 8u;
                if (s > tope) s = tope;
                if (s < 1u) s = 1u;
            }
            her_duerme_aviso(s, &gui_espera_aviso);                /* SOMA_800_ESCRITORIO_MEDIR: lo que duerme no es trabajo */
        }
    }
    gui_espera_tcb = 0;                                         /* SOMA_560_ESCRITORIO_ESPERA */
    g_live_ready = 0; vfs_live_hook = 0;
    fb_cguard_keep(0);              /* SOMA_PARCHE_028_UI: al salir de la GUI ya no hay esquinas que reponer */
    mouse_erase_cursor(); mouse_shutdown(); fb_restore_text_mode(); keyboard_reset_state(); return 1;
}
