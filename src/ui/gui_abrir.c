/* gui_abrir.c: abrir aplicaciones (desde el escritorio, la consola o el agente).
 * SOMA_234_GUI_PARTIDO: NO se compila por separado. Lo incluye src/ui/gui.c en su sitio (una sola unidad de
 * compilacion: comparte el estado del escritorio con gui.c, y el nucleo compilado sale identico). */
/* SOMA_PARCHE_V2_GUI: las herramientas abren ventanas reales del sistema multiventana */
static int gui_win_open(enum app_mode app)
{
    if (!fb_is_active()) return 0;
    her_open_app(app, fb_get_width(), fb_get_height());
    gui_live_paint();
    return 1;
}

static void gui_open_browser__impl(const char *url)
{
    if (!url || !*url) return;
    char local_url[160];
    /* SOMA_350: data: y about: son direcciones, no rutas (antes "navegador data:text/html,..." abria file:///data:...) */
    if (url[0] != '/' && memcmp(url, "file://", 7) != 0 && memcmp(url, "http://", 7) != 0 && memcmp(url, "https://", 8) != 0 &&
        memcmp(url, "data:", 5) != 0 && memcmp(url, "about:", 6) != 0) {
        local_url[0] = '/';
        uint32_t p = 0;
        while (url[p] && p < sizeof(local_url) - 2) {
            local_url[p + 1] = url[p]; p++;
        }
        local_url[p + 1] = '\0'; url = local_url;
    }
    int estaba = browser_arrancado();
    if (gui_win_open(APP_WEB_BROWSER)) {
        /* browser_init() lanza la demo en segundo plano: esperar antes de cargar la URL */
        for (int i = 0; i < 300 && !estaba && browser_is_loading(); ++i) gui_turno_respira(10);   /* SOMA_810: sin tener la pantalla. SOMA_1327: solo si acaba de arrancar; con una pagina atascada eran tres segundos de mas */
        browser_load_url(url);
        for (int i = 0; i < 30 && browser_is_loading(); ++i) gui_turno_respira(10);
        gui_live_paint();
        return;
    }
    ensure_window_geom();
    current_app = APP_WEB_BROWSER;
    agent_global_focus = 0;
    browser_init();
    browser_load_url(url);
    for (int i = 0; i < 30 && browser_is_loading(); ++i) gui_turno_respira(10);
    g_pending_app = APP_WEB_BROWSER;                    /* PARCHE 086: antes se abria el escritorio sin la ventana */
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_browser(const char *url)   /* PARCHE 091: el hilo del agente pide turno de pantalla */
{
    int tok = gui_enter();
    gui_open_browser__impl(url);
    gui_leave(tok);
}

static void gui_open_file_manager__impl(const char *folder)
{
    if (fb_is_active()) {                                    /* SOMA_214_ARCHIVOS: la ventana de esa carpeta, o una nueva */
        her_open_app_path(APP_FILE_MANAGER, folder, fb_get_width(), fb_get_height());
        gui_live_paint();
        return;
    }
    ensure_window_geom();
    current_app = APP_FILE_MANAGER;
    agent_global_focus = 0;
    if (folder && *folder) fm_open_folder(folder); else fm_init();
    g_pending_app = APP_FILE_MANAGER;                   /* PARCHE 086 */
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_file_manager(const char *folder)   /* PARCHE 091: el hilo del agente pide turno de pantalla */
{
    int tok = gui_enter();
    gui_open_file_manager__impl(folder);
    gui_leave(tok);
}

static void gui_open_memview__impl(void)
{
    if (gui_win_open(APP_AGENT_MEMORY)) return;
    ensure_window_geom();
    current_app = APP_AGENT_MEMORY;
    agent_global_focus = 0;
    memview_init();
    g_pending_app = APP_AGENT_MEMORY;                   /* PARCHE 120: sin esto la orden abria el escritorio sin la ventana */
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_memview(void)   /* PARCHE 091: el hilo del agente pide turno de pantalla */
{
    int tok = gui_enter();
    gui_open_memview__impl();
    gui_leave(tok);
}

/* PARCHE 085: Ajustes */
static void gui_open_settings__impl(void)
{
    if (gui_win_open(APP_SETTINGS)) return;
    ensure_window_geom();
    settings_load();
    g_pending_app = APP_SETTINGS;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_settings(void)   /* PARCHE 091: el hilo del agente pide turno de pantalla */
{
    int tok = gui_enter();
    gui_open_settings__impl();
    gui_leave(tok);
}

/* PARCHE 085: "navegador" desde la consola (con la GUI apagada abre el escritorio con el navegador) */
static void gui_open_web__impl(void)
{
    if (gui_win_open(APP_WEB_BROWSER)) return;
    ensure_window_geom();
    g_pending_app = APP_WEB_BROWSER;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_web(void)   /* PARCHE 091: el hilo del agente pide turno de pantalla */
{
    int tok = gui_enter();
    gui_open_web__impl();
    gui_leave(tok);
}

/* PARCHE 088: lector de PDF (con la GUI apagada abre el escritorio con la ventana) */
static void gui_open_pdf__impl(const char *path)
{
    if (fb_is_active()) { her_open_app_path(APP_PDF, path, fb_get_width(), fb_get_height()); gui_live_paint(); return; }   /* SOMA_213_PDF */
    ensure_window_geom();
    pdfview_init();
    if (path && *path) pdfview_open_file(path);
    g_pending_app = APP_PDF;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_pdf(const char *path)   /* PARCHE 091: el hilo del agente pide turno de pantalla */
{
    int tok = gui_enter();
    gui_open_pdf__impl(path);
    gui_leave(tok);
}

/* PARCHE 089: para el Monitor del sistema */
const int gui_app_sysmon = APP_SYSMON;
const int gui_app_agenda = APP_AGENDA;     /* SOMA_272_AGENDA */
const int gui_app_correo = APP_CORREO;     /* SOMA_295_CORREO */
const char *gui_app_title(int app)
{
    switch ((enum app_mode)app) {
    case APP_AGENT_CHAT: return "SOMA (agente)"; case APP_TERMINAL_SHELL: return "Terminal"; case APP_WEB_BROWSER: return "Navegador";
    case APP_FILE_MANAGER: return "Archivos"; case APP_IMAGE_VIEWER: return "Im\303\241genes"; case APP_NOTEPAD: return "Notas";   /* SOMA_951_USO_DIARIO: el mismo nombre en el panel, el titulo y los avisos */
    case APP_AGENT_MEMORY: return "Memoria de agentes"; case APP_LAYOUT: return "Maquetador"; case APP_AGENTS: return "Agentes";
    case APP_PAINT: return "Paint"; case APP_CODER_APP: return "Coder"; case APP_MEDIA: return "Media"; case APP_SETTINGS: return "Ajustes";
    case APP_PDF: return "Lector PDF"; case APP_SYSMON: return "Monitor del sistema"; case APP_DISCOS: return "Discos"; case APP_NOTICIAS: return "Noticias"; case APP_WIKI: return "Wikipedia"; case APP_PARTITURA: return "Partituras"; case APP_RED: return "Red local"; case APP_CONTACTOS: return "Contactos"; case APP_HOJA: return "Hoja de c\303\241lculo"; case APP_DOCUMENTO: return "Procesador de textos"; case APP_SSH: return "SSH"; case APP_VPN: return "VPN"; case APP_MEGADRIVE: return "Consolas"; case APP_CALCULADORA: return "Calculadora"; case APP_AGENDA: return "Calendario"; case APP_CORREO: return "Correo"; case APP_RECORDER: return "Grabadora"; case APP_CAMERA: return "C\303\241mara"; case APP_CAPTURE: return "Captura"; case APP_YOUTUBE: return "YouTube"; case APP_SOMA_APP: return "Programa SOMA"; case APP_DESKTOP: return "Escritorio";
    case APP_MINERO: return "El Minero";   /* SOMA_415_MINERO */
    case APP_COMPRESOR: return "Compresor";   /* SOMA_460_COMPRESOR */
    case APP_MONTAJE: return "Montaje";       /* SOMA_624_MONTAJE_APP */
    case APP_PRESENTA: return "Presentaciones";   /* SOMA_633_PRES_VENTANA */
    case APP_DESCARGAS: return "Descargas";       /* SOMA_733_GESTOR_DESCARGAS */
    case APP_MODELADO: return "Modelado 3D";      /* SOMA_813_MODELADO_3D */
    case APP_SOMAPC: return "SOMA PC";   /* SOMA_1203_PC_VENTANA: SOMA PC */
    case APP_SOMAMAC: return "SOMA MAC";   /* SOMA_1224_MAC_VENTANA: SOMA MAC */
    case APP_NEOEST: return "Crear juegos";   /* SOMA_1411_NEOGEO_ESTUDIO: Crear juegos */
    case APP_OBSERVATORIO: return "Observatorio";   /* SOMA_1065_OBS_APP: el Observatorio */
    default: return "Aplicaci\303\263n";
    }
}
int gui_app_list(int *apps, int max) { int n = 0; for (int i = 0; i < her_num_windows && n < max; i++) apps[n++] = (int)her_windows[i].app; return n; }
int gui_close_app(int app)
{
    for (int i = 0; i < her_num_windows; i++) if ((int)her_windows[i].app == app) { her_close_window(i); return 1; }   /* el bucle principal resincroniza y repinta */
    int mi = her_find_minimized((enum app_mode)app);
    if (mi >= 0) { her_kill_minimized(mi); return 1; }
    return 0;
}
static void gui_open_sysmon__impl(void)
{
    if (gui_win_open(APP_SYSMON)) return;
    ensure_window_geom();
    g_pending_app = APP_SYSMON;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
static void gui_open_agenda__impl(void)
{
    if (gui_win_open(APP_AGENDA)) return;
    ensure_window_geom();
    g_pending_app = APP_AGENDA;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_agenda(void)   /* SOMA_272_AGENDA */
{
    int tok = gui_enter();
    gui_open_agenda__impl();
    gui_leave(tok);
}
static void gui_open_correo__impl(void)
{
    if (gui_win_open(APP_CORREO)) return;
    ensure_window_geom();
    g_pending_app = APP_CORREO;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
static void gui_open_contactos__impl(void)   /* SOMA_357_CONTACTOS */
{
    if (gui_win_open(APP_CONTACTOS)) return;
    ensure_window_geom();
    g_pending_app = APP_CONTACTOS;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
const int gui_app_contactos = APP_CONTACTOS;
static void gui_open_hoja__impl(void)   /* SOMA_359_HOJA_VENTANA */
{
    if (gui_win_open(APP_HOJA)) return;
    ensure_window_geom();
    g_pending_app = APP_HOJA;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_hoja(const char *ruta)
{
    if (ruta && ruta[0]) {
        char m[200]; int k = hoja_abre(ruta, m, sizeof m);
        if (k < 0) { clip_toast(m); return; }
        hoja_pon_actual(k);
    }
    int tok = gui_enter();
    gui_open_hoja__impl();
    gui_leave(tok);
}
static void gui_open_documento__impl(void)   /* SOMA_368_DOCUMENTOS */
{
    if (gui_win_open(APP_DOCUMENTO)) return;
    ensure_window_geom();
    g_pending_app = APP_DOCUMENTO;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_documento(const char *ruta)
{
    if (ruta && ruta[0]) {
        char m[200]; int k = doc_abre(ruta, m, sizeof m);
        if (k < 0) { clip_toast(m); return; }
        doc_pon_actual(k);
    }
    int tok = gui_enter();
    gui_open_documento__impl();
    gui_leave(tok);
}
static void gui_open_megadrive__impl(void)   /* SOMA_372_MEGADRIVE */
{
    if (gui_win_open(APP_MEGADRIVE)) return;
    ensure_window_geom();
    g_pending_app = APP_MEGADRIVE;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_megadrive(const char *rom) { int tok = gui_enter(); md_app_init(); gui_open_megadrive__impl(); if (rom && rom[0]) md_app_abre(rom); gui_leave(tok); }
static void gui_open_descargas__impl(void)   /* SOMA_733_GESTOR_DESCARGAS */
{
    if (gui_win_open(APP_DESCARGAS)) return;
    ensure_window_geom();
    g_pending_app = APP_DESCARGAS;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_descargas(void) { int tok = gui_enter(); gestor_app_init(); gui_open_descargas__impl(); gui_leave(tok); }
static void gui_open_modelado__impl(void)   /* SOMA_813_MODELADO_3D */
{
    if (gui_win_open(APP_MODELADO)) return;
    ensure_window_geom();
    g_pending_app = APP_MODELADO;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_modelado(const char *ruta) { int tok = gui_enter(); m3d_gui_init(); gui_open_modelado__impl(); if (ruta && ruta[0]) m3d_gui_abre(ruta); gui_leave(tok); }
static void gui_open_neoest__impl(void)   /* SOMA_1411_NEOGEO_ESTUDIO: Crear juegos */
{
    if (gui_win_open(APP_NEOEST)) return;
    ensure_window_geom();
    g_pending_app = APP_NEOEST;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_neoest(const char *proyecto) { int tok = gui_enter(); neo_est_init(); gui_open_neoest__impl(); neo_est_abre(proyecto); gui_leave(tok); }
static void gui_open_somapc__impl(void)   /* SOMA_1203_PC_VENTANA: SOMA PC */
{
    if (gui_win_open(APP_SOMAPC)) return;
    ensure_window_geom();
    g_pending_app = APP_SOMAPC;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_somapc(void) { int tok = gui_enter(); pc_app_init(); gui_open_somapc__impl(); gui_leave(tok); }
static void gui_open_somamac__impl(void)   /* SOMA_1224_MAC_VENTANA: SOMA MAC */
{
    if (gui_win_open(APP_SOMAMAC)) return;
    ensure_window_geom();
    g_pending_app = APP_SOMAMAC;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_somamac(void) { int tok = gui_enter(); mac_app_init(); gui_open_somamac__impl(); gui_leave(tok); }
static void gui_open_observatorio__impl(void)   /* SOMA_1065_OBS_APP: el Observatorio */
{
    if (gui_win_open(APP_OBSERVATORIO)) return;
    ensure_window_geom();
    g_pending_app = APP_OBSERVATORIO;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_observatorio(void) { int tok = gui_enter(); obs_gui_init(); gui_open_observatorio__impl(); gui_leave(tok); }
static void gui_open_calculadora__impl(void)   /* SOMA_373_MATEMATICO */
{
    if (gui_win_open(APP_CALCULADORA)) return;
    ensure_window_geom();
    g_pending_app = APP_CALCULADORA;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_calculadora(const char *expr) { int tok = gui_enter(); calc_app_init(); gui_open_calculadora__impl(); if (expr && expr[0]) calc_app_pon(expr, 1); gui_leave(tok); }
void gui_open_problema(const char *enun) { int tok = gui_enter(); calc_app_init(); gui_open_calculadora__impl(); calc_app_problema(enun); gui_leave(tok); }   /* SOMA_464_PROBLEMAS */
static void gui_open_minero__impl(void)   /* SOMA_415_MINERO */
{
    if (gui_win_open(APP_MINERO)) return;
    ensure_window_geom();
    g_pending_app = APP_MINERO;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_minero(void) { int tok = gui_enter(); minero_gui_init(); gui_open_minero__impl(); gui_leave(tok); }
static void gui_open_vpn__impl(void)   /* SOMA_371_VPN */
{
    if (gui_win_open(APP_VPN)) return;
    ensure_window_geom();
    g_pending_app = APP_VPN;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_vpn(void) { int tok = gui_enter(); vpn_app_init(); gui_open_vpn__impl(); gui_leave(tok); }
void gui_open_vpn_importa(const char *ruta, const char *nombre) { int tok = gui_enter(); gui_open_vpn__impl(); vpn_app_importa(ruta, nombre); gui_leave(tok); }
static void gui_open_ssh__impl(void)   /* SOMA_370_SSH */
{
    if (gui_win_open(APP_SSH)) return;
    ensure_window_geom();
    g_pending_app = APP_SSH;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_ssh(const char *equipo)
{
    int tok = gui_enter();
    gui_open_ssh__impl();
    if (equipo && equipo[0]) ssh_app_conecta(equipo);
    gui_leave(tok);
}
static void gui_open_partitura__impl(void)   /* SOMA_451_PARTITURAS */
{
    if (gui_win_open(APP_PARTITURA)) return;
    ensure_window_geom();
    g_pending_app = APP_PARTITURA;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_partitura(const char *ruta) { int tok = gui_enter(); partitura_gui_init(); gui_open_partitura__impl(); if (ruta && ruta[0]) partitura_gui_abre(ruta); gui_leave(tok); }
static void gui_open_compresor__impl(void)   /* SOMA_460_COMPRESOR */
{
    if (gui_win_open(APP_COMPRESOR)) return;
    ensure_window_geom();
    g_pending_app = APP_COMPRESOR;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_compresor(const char *ruta) { int tok = gui_enter(); arc_gui_init(); gui_open_compresor__impl(); if (ruta && ruta[0]) arc_gui_abre(ruta); gui_leave(tok); }
void gui_compresor_extrae(const char *ruta, const char *dest) { int tok = gui_enter(); arc_gui_init(); gui_open_compresor__impl(); arc_gui_extrae(ruta, dest); gui_leave(tok); }
void gui_compresor_comprime(const char *const *fuentes, int n, const char *salida, int directo) { int tok = gui_enter(); arc_gui_init(); gui_open_compresor__impl(); arc_gui_comprime(fuentes, n, salida, directo); gui_leave(tok); }
/* SOMA_624_MONTAJE_APP: el editor de video */
static void gui_open_montaje__impl(void)
{
    if (gui_win_open(APP_MONTAJE)) return;
    ensure_window_geom();
    g_pending_app = APP_MONTAJE;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_montaje(void) { int tok = gui_enter(); montaje_gui_init(); gui_open_montaje__impl(); gui_leave(tok); }
/* SOMA_633_PRES_VENTANA: Presentaciones */
static void gui_open_presenta__impl(void)
{
    if (gui_win_open(APP_PRESENTA)) return;
    ensure_window_geom();
    g_pending_app = APP_PRESENTA;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_presenta(void) { int tok = gui_enter(); pres_gui_init(); gui_open_presenta__impl(); gui_leave(tok); }
static char g_wiki_tit[200];
static void gui_open_wiki__impl(void)   /* SOMA_438_WIKIPEDIA */
{
    if (!gui_win_open(APP_WIKI)) {
        ensure_window_geom();
        g_pending_app = APP_WIKI;
        cmd_vsoma("", 0, 0);
        g_pending_app = APP_DESKTOP;
    }
    if (g_wiki_tit[0]) { wiki_gui_muestra(g_wiki_tit); g_wiki_tit[0] = 0; }
}
void gui_open_wiki(const char *titulo)
{
    int tok = gui_enter();
    uint32_t k = 0; if (titulo) while (titulo[k] && k + 1 < sizeof g_wiki_tit) { g_wiki_tit[k] = titulo[k]; k++; }
    g_wiki_tit[k] = 0;
    gui_open_wiki__impl();
    gui_leave(tok);
}
void gui_open_contactos(void)
{
    int tok = gui_enter();
    gui_open_contactos__impl();
    gui_leave(tok);
}
void gui_open_correo(void)   /* SOMA_295_CORREO: desde el orbe y la orden `correo` */
{
    int tok = gui_enter();
    gui_open_correo__impl();
    gui_leave(tok);
}
static void gui_open_agentes__impl(void)    /* SOMA_338_AGENTES */
{
    if (gui_win_open(APP_AGENTS)) return;
    ensure_window_geom();
    g_pending_app = APP_AGENTS;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_agentes(void)
{
    int tok = gui_enter();
    gui_open_agentes__impl();
    gui_leave(tok);
}
static void gui_open_red__impl(void)   /* SOMA_437_RED */
{
    if (gui_win_open(APP_RED)) return;
    ensure_window_geom();
    g_pending_app = APP_RED;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_red(void)
{
    int tok = gui_enter();
    gui_open_red__impl();
    gui_leave(tok);
}
static void gui_open_noticias__impl(void)   /* SOMA_337_NOTICIAS */
{
    if (gui_win_open(APP_NOTICIAS)) return;
    ensure_window_geom();
    g_pending_app = APP_NOTICIAS;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_noticias(void)
{
    int tok = gui_enter();
    gui_open_noticias__impl();
    gui_leave(tok);
}
static void gui_open_discos__impl(void)     /* SOMA_331_DISCOS */
{
    if (gui_win_open(APP_DISCOS)) return;
    ensure_window_geom();
    g_pending_app = APP_DISCOS;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_discos(void)
{
    int tok = gui_enter();
    gui_open_discos__impl();
    gui_leave(tok);
}
void gui_open_sysmon(void)   /* PARCHE 091: el hilo del agente pide turno de pantalla */
{
    int tok = gui_enter();
    gui_open_sysmon__impl();
    gui_leave(tok);
}

static void gui_open_recorder__impl(void)
{
    if (gui_win_open(APP_RECORDER)) return;
    ensure_window_geom();
    g_pending_app = APP_RECORDER;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_recorder(void)   /* SOMA_177_T480S: orden "grabadora" */
{
    int tok = gui_enter();
    gui_open_recorder__impl();
    gui_leave(tok);
}
static void gui_open_camera__impl(void)
{
    if (gui_win_open(APP_CAMERA)) return;
    ensure_window_geom();
    g_pending_app = APP_CAMERA;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
static void gui_open_capture__impl(void)
{
    if (gui_win_open(APP_CAPTURE)) return;
    ensure_window_geom();
    g_pending_app = APP_CAPTURE;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_capture(void)   /* SOMA_179_T480S: orden "captura abrir" */
{
    int tok = gui_enter();
    gui_open_capture__impl();
    gui_leave(tok);
}
void gui_open_camera(void)   /* SOMA_178_T480S: orden "camara" */
{
    int tok = gui_enter();
    gui_open_camera__impl();
    gui_leave(tok);
}

/* SOMA_457_MAQUETA: el Maquetador vive dentro del Procesador de textos: abrirlo es abrir el Procesador en la vista de maquetacion */
static void gui_open_layout__impl(void)
{
    doc_gui_maquetado(0);
    if (gui_win_open(APP_DOCUMENTO)) { gui_live_paint(); return; }
    ensure_window_geom();
    g_pending_app = APP_DOCUMENTO;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_layout(void)   /* PARCHE 091: el hilo del agente pide turno de pantalla */
{
    int tok = gui_enter();
    gui_open_layout__impl();
    gui_leave(tok);
}

static void gui_open_layout_file__impl(const char *path)
{
    doc_gui_maquetado(path);
    if (gui_win_open(APP_DOCUMENTO)) { gui_live_paint(); return; }
    ensure_window_geom();
    g_pending_app = APP_DOCUMENTO;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_layout_file(const char *path)   /* PARCHE 091: el hilo del agente pide turno de pantalla (SOMA_248_DOC: cualquier hilo) */
{
    int tok = gui_turn_begin();
    gui_open_layout_file__impl(path);
    gui_turn_end(tok);
}

void gui_open_coder_app(void);
void coder_app_load_project(const char *path);
/* SOMA_217_STUDIO: la orden 'coder' trae la ventana de Studio mas reciente (o la restaura); si no hay ninguna, abre una */
static int her_raise_app(enum app_mode app)
{
    for (int i = her_num_windows - 1; i >= 0; --i)
        if (her_windows[i].app == app) {
            her_bring_to_front(i); agent_global_focus = 0;
            her_win_x = her_windows[her_num_windows - 1].x; her_win_y = her_windows[her_num_windows - 1].y;
            her_win_w = her_windows[her_num_windows - 1].w; her_win_h = her_windows[her_num_windows - 1].h;
            return 1;
        }
    for (int i = her_min_count - 1; i >= 0; --i) if (her_minimized[i].app == app) { her_restore_minimized(i); return 1; }
    return 0;
}
void gui_open_coder_file(const char *path)   /* SOMA_217_STUDIO: el agente abre un archivo: su ventana o una nueva */
{
    int tok = gui_enter();
    if (fb_is_active()) { her_open_app_path(APP_CODER_APP, path, fb_get_width(), fb_get_height()); gui_live_paint(); }
    else { coder_app_load_project(path); gui_open_coder_app(); }
    gui_leave(tok);
}
static void gui_open_coder_app__impl(void)
{
    if (fb_is_active()) { if (!her_raise_app(APP_CODER_APP)) her_open_app(APP_CODER_APP, fb_get_width(), fb_get_height()); gui_live_paint(); return; }
    ensure_window_geom();
    current_app = APP_CODER_APP;
    agent_global_focus = 0;
    coder_app_init();
    g_pending_app = APP_CODER_APP;                      /* PARCHE 093: abre de verdad la ventana al arrancar la GUI */
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_coder_app(void)   /* PARCHE 091: el hilo del agente pide turno de pantalla */
{
    int tok = gui_enter();
    gui_open_coder_app__impl();
    gui_leave(tok);
}

/* SOMA_211_NOTAS: abre un archivo en el Bloc de notas. Si ya esta abierto en una ventana (aunque este minimizada) se trae esa;
 * si no, ventana nueva. Sin archivo: ventana nueva con un documento vacio. */
static void her_open_app_path(enum app_mode app, const char *path, uint32_t cw, uint32_t ch)
{
    int slot = (path && *path) ? her_inst_find(app, path) : 0;
    if (slot) {
        for (int i = 0; i < her_num_windows; ++i)
            if (her_windows[i].app == app && her_windows[i].term_slot == slot) {
                her_bring_to_front(i); agent_global_focus = 0;
                her_win_x = her_windows[her_num_windows - 1].x; her_win_y = her_windows[her_num_windows - 1].y;
                her_win_w = her_windows[her_num_windows - 1].w; her_win_h = her_windows[her_num_windows - 1].h;
                return;
            }
        for (int i = 0; i < her_min_count; ++i)
            if (her_minimized[i].app == app && her_minimized[i].term_slot == slot) { her_restore_minimized(i); return; }
    }
    int before = her_num_windows;
    her_open_noinit = (path && *path) ? 1 : 0;
    her_open_app(app, cw, ch);
    her_open_noinit = 0;
    if (her_num_windows > before && path && *path) {
        if (app == APP_NOTEPAD) notepad_load_file(path);
        else if (app == APP_IMAGE_VIEWER) imgview_load_file(path);
        else if (app == APP_CODER_APP) coder_app_open_path(path);
        else if (app == APP_PAINT) paint_open_file(path);
        else if (app == APP_FILE_MANAGER) fm_open_folder(path);
        else if (app == APP_PDF) pdfview_open_file(path);
    }
}
static void her_open_notepad_path(const char *path, uint32_t cw, uint32_t ch) { her_open_app_path(APP_NOTEPAD, path, cw, ch); }
static void gui_open_notepad__impl(const char *path)
{
    if (fb_is_active()) {
        her_open_notepad_path(path, fb_get_width(), fb_get_height());
        gui_live_paint();
        return;
    }
    ensure_window_geom();
    current_app = APP_NOTEPAD;
    agent_global_focus = 0;
    notepad_init();
    if (path && *path) notepad_load_file(path);
    g_pending_app = APP_NOTEPAD;                        /* PARCHE 120 */
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_notepad(const char *path)   /* PARCHE 091: el hilo del agente pide turno de pantalla */
{
    int tok = gui_enter();
    gui_open_notepad__impl(path);
    gui_leave(tok);
}

/* SOMA_PARCHE_ARCHIVOS: abre el visor de imagenes con un archivo (lo usa el explorador de archivos) */
static void gui_open_imgview__impl(const char *path)
{
    if (fb_is_active()) {                                    /* SOMA_212_IMAGENES: la ventana de esa imagen, o una nueva */
        her_open_app_path(APP_IMAGE_VIEWER, path, fb_get_width(), fb_get_height());
        gui_live_paint();
        return;
    }
    ensure_window_geom();
    current_app = APP_IMAGE_VIEWER;
    agent_global_focus = 0;
    imgview_init();
    if (path && *path) imgview_load_file(path);
    g_pending_app = APP_IMAGE_VIEWER;                   /* PARCHE 088: abria el escritorio sin la ventana */
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_imgview(const char *path)   /* PARCHE 091: el hilo del agente pide turno de pantalla */
{
    int tok = gui_enter();
    gui_open_imgview__impl(path);
    gui_leave(tok);
}

static void gui_open_paint__impl(const char *path)
{
    if (fb_is_active()) {                                    /* SOMA_215_PAINT: la ventana de ese dibujo, o una nueva */
        her_open_app_path(APP_PAINT, path, fb_get_width(), fb_get_height());
        gui_live_paint();
        return;
    }
    ensure_window_geom();
    paint_init();
    if (path && *path) paint_open_file(path);
    g_pending_app = APP_PAINT;                          /* PARCHE 083: la orden 'paint' abre de verdad la ventana al arrancar la GUI */
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_paint(const char *path)   /* PARCHE 091: el hilo del agente pide turno de pantalla */
{
    int tok = gui_enter();
    gui_open_paint__impl(path);
    gui_leave(tok);
}

static void gui_open_terminal__impl(int debug)
{
    term_set_debug(debug);
    if (gui_win_open(APP_TERMINAL_SHELL)) return;
    ensure_window_geom();
    g_pending_app = APP_TERMINAL_SHELL;
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_terminal(int debug)   /* PARCHE 091: el hilo del agente pide turno de pantalla */
{
    int tok = gui_enter();
    gui_open_terminal__impl(debug);
    gui_leave(tok);
}

static void gui_open_media__impl(const char *path)
{
    if (gui_win_open(APP_MEDIA)) {
        if (path && *path) media_play(path);
        return;
    }
    ensure_window_geom();
    g_pending_app = APP_MEDIA;
    if (path && *path) media_play(path);
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_media(const char *path)   /* PARCHE 091: el hilo del agente pide turno de pantalla */
{
    int tok = gui_enter();
    gui_open_media__impl(path);
    gui_leave(tok);
}

/* SOMA_250_YOUTUBE: abre la ventana de YouTube y, si se da un texto, lo busca */
static void gui_open_youtube__impl(const char *query)
{
    if (gui_win_open(APP_YOUTUBE)) { if (query && *query) { youtube_search(query); gui_live_paint(); } return; }
    ensure_window_geom();
    g_pending_app = APP_YOUTUBE;
    if (query && *query) youtube_search(query);
    cmd_vsoma("", 0, 0);
    g_pending_app = APP_DESKTOP;
}
void gui_open_youtube(const char *query)
{
    int tok = gui_enter();
    gui_open_youtube__impl(query);
    gui_leave(tok);
}


/* El estado del raton es compartido con el hilo de fondo */
#define mouse_x g_mouse_x_s
#define mouse_y g_mouse_y_s
