/* gui_fotograma.c: dibujo de cada fotograma y cache del contenido de las ventanas.
 * SOMA_234_GUI_PARTIDO: NO se compila por separado. Lo incluye src/ui/gui.c en su sitio (una sola unidad de
 * compilacion: comparte el estado del escritorio con gui.c, y el nucleo compilado sale identico). */
/* ====================================================================================================================
 * SOMA_209_ECO: menos trabajo por fotograma sin cambiar la imagen.
 *   1. Borrado y volcado por zonas tambien con ventanas abiertas (antes, pantalla entera en cada fotograma).
 *   2. El contenido de una ventana que no ha cambiado se copia de su ultima pintura en vez de volver a dibujarse.
 * 1 da los mismos pixeles ('orbe eco off' vuelve al camino anterior). 2 da los mismos pixeles en cada instante en que se renueva;
 * entre medias (70 ms) el cursor de texto no avanza ('orbe ventanas off'). 'orbe verifica' lo comprueba.
 * SOMA_491_LIMPIEZA: sin el orbe de fondo ya no hay halo, cintas ni capa de fondo guardada (la del 207: no se reutilizaba nunca).
 * ==================================================================================================================== */
int her_eco_on = 1, her_eco_verify = 0;
uint32_t her_eco_stat[10];   /* 2 cuerpos copiados, 3 cuerpos pintados, 4 cuerpos distintos (verifica), 5 pixeles sueltos (verifica),
                              * 6 pixeles de pantalla != backbuffer (verifica), 7 fotogramas verificados (0 y 1 eran de las cintas) */
static uint32_t her_eco_period = 33u, her_eco_vn;

/* SOMA_208: con fotogramas lentos los paquetes del raton se acumulaban y se procesaban de uno en uno por vuelta del bucle (el
 * puntero iba a trompicones y los clics llegaban tarde). Los paquetes de solo movimiento se suman en un unico evento; el primero
 * que cambia el estado del boton se entrega aparte, asi que ninguna pulsacion ni suelta se pierde. */
static int her_mouse_poll_merged0(int32_t *dx, int32_t *dy, int *clk)
{
    if (hz_anim_clic) { hz_anim_clic = 0; *dx = 0; *dy = 0; *clk = 1; return 1; }   /* SOMA_510_ANIM_LIBRE: el clic de durante una animacion */
    if (!mouse_poll(dx, dy, clk)) return 0;
    int held0 = mouse_left_held();
    for (int g = 0; g < 48 && !*clk; ++g) {
        int32_t ax, ay; int ac;
        if (!mouse_poll(&ax, &ay, &ac)) break;
        *dx += ax; *dy += ay;
        if (ac || mouse_left_held() != held0) { *clk = ac; break; }
    }
    return 1;
}
/* SOMA_910_TACTIL_DESLIZA: solo el bucle de siempre desplaza con un dedo (en el bloqueo, los modales o el video a pantalla completa
 * nadie recogeria los pixeles y llegarian de golpe al volver) */
static int her_mouse_poll_merged(int32_t *dx, int32_t *dy, int *clk)
{
    hz_tac_bucle = 1;
    int r = her_mouse_poll_merged0(dx, dy, clk);
    hz_tac_bucle = 0;
    return r;
}

static void render_desktop(void)
{
    uint64_t r0 = tmp_tsc();
    uint32_t cur_w = fb_get_width();
    uint32_t cur_h = fb_get_height();

    /* SOMA_PARCHE_012_RENDER: en escritorio puro solo se borra lo dibujado el fotograma anterior
     * (en vez de 8,3 MB). Con ventanas abiertas, o cada 60 fotogramas, borrado completo. */
    static int prev_desktop_only = 0, prev_eco = 0;
    static uint32_t partial_frames = 0;
    int desktop_only = (her_num_windows == 0 && current_app == APP_DESKTOP);
    /* SOMA_209: con ventanas, cada una declara su rectangulo (her_refresh_all). Mientras se arrastra o redimensiona una ventana
     * (y dos fotogramas despues) se borra la pantalla entera como antes: ese camino repone fondo guardado sin declararlo. */
    static int eco_hold = 0;
    if (her_dragging || her_resizing) eco_hold = 3; else if (eco_hold) eco_hold--;
    int eco = her_eco_on && her_in_refresh && !eco_hold;
    int eco_ok = eco && prev_eco;
    prev_eco = eco;
    static uint64_t full_ms = 0;                                /* SOMA_209: borrado completo de seguridad al menos una vez por segundo */
    uint64_t rd_now = timer_get_uptime_ms();
    if (rd_now - full_ms >= 1000u) partial_frames = 60;
    if (partial_frames >= 60) full_ms = rd_now;
    if (((desktop_only && prev_desktop_only) || eco_ok) && partial_frames < 60) {
        fb_clear_changed_fondo(0x00000000);                 /* SOMA_501_FONDO: con imagen de fondo, la repone */
        partial_frames++;
    } else {
        fb_clear_fondo(0x00000000);
        partial_frames = 0;
    }
    prev_desktop_only = desktop_only;
    uint64_t r1 = tmp_tsc(); tmp_rd[0] += r1 - r0;

    uint64_t r5;
    hzp_fondo(cur_w, cur_h);                                /* SOMA_484_HZ_PANEL; SOMA_489_HZ_UNICO: fondo en calma (SOMA esta en el panel lateral) */
    esc_dibuja(cur_w, cur_h);                               /* SOMA_771_ESCRITORIO: los archivos del escritorio */
    r5 = tmp_tsc(); tmp_rd[1] += r5 - r1;
    her_hint_dibuja(cur_w, cur_h);                          /* SOMA_489_HZ_UNICO: los avisos del escritorio (rescate de una aplicacion...) */

    if (current_app != APP_DESKTOP)
        her_draw_window_chrome(cur_w, cur_h);
    if (!hz_barra_sobre()) hz_barra_dibuja(cur_w, cur_h);    /* SOMA_471_HZ_BARRA (SOMA_938: encima de las ventanas, despues de ellas, una vez) */
    tmp_rd[5] += tmp_tsc() - r5;

    if (fb_verify_enabled && desktop_only && partial_frames > 0 && !hz_fondo_activo())   /* SOMA_501_FONDO: con imagen, no es de un color */
        (void)fb_debug_verify(0x00000000);
}

/* SOMA_338_AGENTES: la aplicacion Agentes esta ahora en src/apps/agentes_gui.c (un panel vivo; antes tres tarjetas fijas aqui) */

static void her_render_app_body(enum app_mode app, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int is_focused)
{
    uint8_t own_prev = acct_set_owner((uint8_t)(ACCT_APP0 + app));   /* PARCHE 089 */
    uint64_t mide_t0 = tmp_tsc();                                   /* SOMA_800_ESCRITORIO_MEDIR */
    fb_clip_ventana((int32_t)wx, (int32_t)wy, (int32_t)ww, (int32_t)wh);   /* SOMA_947_VENTANA_RECORTADA: pinte lo que pinte, no sale de su ventana */
    fb_set_clip((int32_t)wx, (int32_t)wy, (int32_t)ww, (int32_t)wh);
#if defined(__x86_64__)
    if (gui_rescue_inject) {                                      /* SOMA_221_RESCATE: 'escritorio rescate memoria|cuelgue' */
        int k = gui_rescue_inject; gui_rescue_inject = 0;
        if (k == 1) { volatile uintptr_t nul = 8; *(volatile int *)nul = 1; }
        else if (k == 3) {                                        /* SOMA_391_RESCATE_SANO: desborda un bloque del monticulo y falla */
            volatile uint8_t *b = (volatile uint8_t *)kmalloc(32);
            if (b) for (int i = 0; i < 64; i++) b[i] = 0x41;
            volatile uintptr_t nul = 8; *(volatile int *)nul = 1;
        }
        else for (volatile uint32_t spin = 0; ; spin++) __asm__ volatile ("pause");
    }
#endif
    switch (app) {
    case APP_TERMINAL_SHELL:
        render_real_terminal(wx, wy, ww, wh, cur_cmd, cur_cmd_len, cur_cursor_pos, is_focused);
        break;
    case APP_AGENT_CHAT:    chat_render_window(wx, wy, ww, wh, is_focused); break;   /* SOMA_285_CHAT: el chat nuevo */
    case APP_WEB_BROWSER:   browser_render_window(wx, wy, ww, wh, is_focused); break;
    case APP_IMAGE_VIEWER:  imgview_render_window(wx, wy, ww, wh, is_focused); break;
    case APP_FILE_MANAGER:  fm_render_window(wx, wy, ww, wh, is_focused);      break;
    case APP_NOTEPAD:       notepad_render_window(wx, wy, ww, wh, is_focused); break;
    case APP_AGENT_MEMORY:  memview_render_window(wx, wy, ww, wh, is_focused); break;
    case APP_LAYOUT:        layout_render_window(wx, wy, ww, wh, is_focused);  break;
        case APP_PAINT:         paint_render_window(wx, wy, ww, wh, is_focused);   break;
    case APP_CODER_APP:      coder_app_render_window(wx, wy, ww, wh, is_focused); break;
    case APP_MEDIA:          media_render_window(wx, wy, ww, wh, is_focused);   break;
    case APP_YOUTUBE:        youtube_render_window(wx, wy, ww, wh, is_focused); break;   /* SOMA_250_YOUTUBE */
    case APP_AGENTS:        agentes_gui_render(wx, wy, ww, wh, is_focused);    break;   /* SOMA_338_AGENTES */
    case APP_SOMA_APP:      gui_soma_win_render_body(wx, wy, ww, wh);          break; /*PL12_RENDER_BODY*/
    case APP_SETTINGS:      settings_render_window(wx, wy, ww, wh, is_focused); break;
    case APP_PDF:           pdfview_render_window(wx, wy, ww, wh, is_focused); break;   /* PARCHE 088 */
    case APP_SYSMON:        sysmon_render_window(wx, wy, ww, wh, is_focused);  break;   /* PARCHE 089 */
    case APP_DISCOS:        discos_gui_render(wx, wy, ww, wh, is_focused);     break;   /* SOMA_331_DISCOS */
    case APP_NOTICIAS:      noticias_gui_render(wx, wy, ww, wh, is_focused);   break;   /* SOMA_337_NOTICIAS */
    case APP_AGENDA:        agenda_gui_render_window(wx, wy, ww, wh, is_focused); break;   /* SOMA_272_AGENDA */
    case APP_CONTACTOS:     contactos_gui_render(wx, wy, ww, wh, is_focused); break;       /* SOMA_357_CONTACTOS */
    case APP_HOJA:          hoja_gui_render(wx, wy, ww, wh, is_focused); break;            /* SOMA_359_HOJA_VENTANA */
    case APP_DOCUMENTO:     doc_gui_render(wx, wy, ww, wh, is_focused); break;             /* SOMA_368_DOCUMENTOS */
    case APP_SSH:           ssh_app_render(wx, wy, ww, wh, is_focused); break;             /* SOMA_370_SSH */
    case APP_VPN:           vpn_app_render(wx, wy, ww, wh, is_focused); break;             /* SOMA_371_VPN */
    case APP_MEGADRIVE:     md_app_render(wx, wy, ww, wh, is_focused); break;              /* SOMA_372_MEGADRIVE */
    case APP_CALCULADORA:   calc_app_render(wx, wy, ww, wh, is_focused); break;            /* SOMA_373_MATEMATICO */
    case APP_MINERO:        minero_gui_render(wx, wy, ww, wh, is_focused); break;          /* SOMA_415_MINERO */
    case APP_RED:           red_gui_render(wx, wy, ww, wh, is_focused); break;             /* SOMA_437_RED */
    case APP_WIKI:          wiki_gui_render(wx, wy, ww, wh, is_focused); break;            /* SOMA_438_WIKIPEDIA */
    case APP_PARTITURA:     partitura_gui_render(wx, wy, ww, wh, is_focused); break;       /* SOMA_451_PARTITURAS */
    case APP_COMPRESOR:     arc_gui_render(wx, wy, ww, wh, is_focused); break;             /* SOMA_460_COMPRESOR */
    case APP_MONTAJE:       montaje_gui_render(wx, wy, ww, wh, is_focused); break;         /* SOMA_624_MONTAJE_APP */
    case APP_PRESENTA:      pres_gui_render(wx, wy, ww, wh, is_focused); break;            /* SOMA_633_PRES_VENTANA */
    case APP_DESCARGAS:     gestor_app_render(wx, wy, ww, wh, is_focused); break;          /* SOMA_733_GESTOR_DESCARGAS */
    case APP_MODELADO:      m3d_gui_render(wx, wy, ww, wh, is_focused); break;             /* SOMA_813_MODELADO_3D */
    case APP_SOMAPC:        pc_app_render(wx, wy, ww, wh, is_focused); break;   /* SOMA_1203_PC_VENTANA: SOMA PC */
    case APP_SOMAMAC:       mac_app_render(wx, wy, ww, wh, is_focused); break;   /* SOMA_1224_MAC_VENTANA: SOMA MAC */
    case APP_NEOEST:        neo_est_render(wx, wy, ww, wh, is_focused); break;   /* SOMA_1411_NEOGEO_ESTUDIO: Crear juegos */
    case APP_OBSERVATORIO:  obs_gui_render(wx, wy, ww, wh, is_focused); break;   /* SOMA_1065_OBS_APP: el Observatorio */
    case APP_CORREO:        correo_render_window(wx, wy, ww, wh, is_focused); break;       /* SOMA_295_CORREO */
    case APP_RECORDER:      recorder_render_window(wx, wy, ww, wh, is_focused); break;  /* SOMA_177_T480S */
    case APP_CAMERA:        camapp_render_window(wx, wy, ww, wh, is_focused); break;     /* SOMA_178_T480S */
    case APP_CAPTURE:       capapp_render_window(wx, wy, ww, wh, is_focused); break;     /* SOMA_179_T480S */
    default: break;
    }
    fb_clip_ventana_quita();                                        /* SOMA_947 */
    if (g_escm.activa) escm_pinta(&g_escm, (int)app, escm_us(tmp_tsc() - mide_t0));   /* SOMA_800_ESCRITORIO_MEDIR */
    her_vl_pinta((int)app, tmp_tsc() - mide_t0);                    /* SOMA_806_VUELTA_LENTA */
    acct_set_owner(own_prev);
}

/* SOMA_152_WEB_FLUIDO: compositor por demanda para el navegador.
 * Antes, con cualquier ventana abierta, el latido de 30 Hz borraba y recomponia la pantalla entera (fondo animado, sombras,
 * marcos y el cuerpo de cada ventana) y la volcaba completa: ~22 ms de cada 33 ms en QEMU (~70 % de la CPU), robados al
 * hilo del navegador (red, HTML, CSS, JS, maquetacion) y sumados como latencia a cada vuelta de rueda.
 * Ahora, si la ventana de arriba es el navegador:
 *   - la ventana se repinta SOLA y solo cuando su huella cambia (browser_frame_dirty), hasta 100 fotogramas/s;
 *   - el escritorio de fondo (estrellas, orbe) baja a SOMA_GUI_BG_MS (por defecto 15 fotogramas/s desde el 153B) y se congela del todo
 *     mientras el usuario usa el navegador o la pagina carga (browser_hot), como hace un compositor con las capas ocultas;
 *   - cualquier cambio de escena (mover/redimensionar, abrir/cerrar ventanas, foco, ajustes) recompone todo al instante.
 * Con -DSOMA_WEB_FLUIDO=0 vuelve exactamente el comportamiento anterior. */
#ifndef SOMA_WEB_FLUIDO
#define SOMA_WEB_FLUIDO 1
#endif
#ifndef SOMA_GUI_BG_MS
#define SOMA_GUI_BG_MS 66
#endif
#ifndef SOMA_WEB_FRAME_MS
#define SOMA_WEB_FRAME_MS 10
#endif
static uint64_t her152_scene_key(void)
{
    uint64_t k = 1469598103934665603ull;
    #define MIX(v) do { k ^= (uint64_t)(v); k *= 1099511628211ull; } while (0)
    MIX(her_num_windows); MIX(current_app); MIX(fb_get_width()); MIX(fb_get_height()); MIX(settings_opacity()); MIX(settings_active_opaque()); MIX(font_get_current()); MIX(wf_ui_gen());   /* SOMA_184: cambiar de fuente invalida la escena */
    MIX(agent_global_focus); MIX(agent_log_count); MIX(her_ans_len); MIX(her_thk_len); MIX(her_agent_busy);
    for (int i = 0; i < her_num_windows; ++i) { MIX(her_windows[i].app); MIX(her_windows[i].x); MIX(her_windows[i].y); MIX(her_windows[i].w); MIX(her_windows[i].h); }
    #undef MIX
    return k;
}
static int her152_eligible(void)
{
#if SOMA_WEB_FLUIDO
    if (her_num_windows <= 0 || current_app != APP_WEB_BROWSER) return 0;
    if (her_windows[her_num_windows - 1].app != APP_WEB_BROWSER) return 0;
    if (her_dragging || her_resizing) return 0;
    return 1;
#else
    return 0;
#endif
}

#ifndef SOMA_WEB_PERF_LOG
#define SOMA_WEB_PERF_LOG 0
#endif
#if SOMA_WEB_PERF_LOG
/* SOMA_152: con -DSOMA_WEB_PERF_LOG=1, cada 3 s por el puerto serie: fotogramas completos del escritorio y fotogramas
 * solo-navegador, con su coste. Sirve para comparar antes/despues en la maquina real. */
static uint32_t pf152_full_n, pf152_full_ms, pf152_web_n, pf152_web_ms, pf152_web_max; static uint64_t pf152_t0;
static void pf152_note(int web, uint32_t ms)
{
    if (web) { pf152_web_n++; pf152_web_ms += ms; if (ms > pf152_web_max) pf152_web_max = ms; }
    else { pf152_full_n++; pf152_full_ms += ms; }
    uint64_t now = timer_get_uptime_ms();
    if (!pf152_t0) pf152_t0 = now;
    if (now - pf152_t0 >= 3000) {
        kprint("[web152] 3s: escritorio="); kprint_dec(pf152_full_n); kprint(" fot/"); kprint_dec(pf152_full_ms);
        kprint("ms navegador="); kprint_dec(pf152_web_n); kprint(" fot/"); kprint_dec(pf152_web_ms); kprint("ms (max ");
        kprint_dec(pf152_web_max); kprint("ms)\n");
        pf152_full_n = pf152_full_ms = pf152_web_n = pf152_web_ms = pf152_web_max = 0; pf152_t0 = now;
    }
}
#define PF152(web, ms) pf152_note((web), (ms))
#else
#define PF152(web, ms) ((void)0)
#endif
#ifndef SOMA_WEB_PERF_LOG
#define SOMA_WEB_PERF_LOG 0
#endif
/* SOMA_209_ECO (3): contenido de ventana sin cambios = copia de su ultima pintura. Se reutiliza solo si: la aplicacion esta en la
 * lista, la ventana no ha cambiado de sitio, tamano ni foco, no ha habido teclado ni raton en 150 ms, la pintura tiene menos de
 * HER_BC_MS y nadie ha dibujado en esa zona de la pantalla desde el ultimo fotograma (suma de comprobacion del backbuffer).
 * Lo que una aplicacion anima por reloj (el parpadeo del cursor de texto) puede llegar hasta HER_BC_MS tarde: medido, 1 de cada
 * 8 copias. 'orbe ventanas off' lo desactiva. */
#ifndef HER_BC_MS
#define HER_BC_MS 70u
#endif
int her_bc_on = 1;
struct her_bc { int used; enum app_mode app; int slot; uint32_t x, y, w, h; int top; uint32_t *px; size_t cap; uint64_t t, sum; int sum_ok; uint32_t ver, gen; };
/* SOMA_216_RENDIMIENTO: aplicaciones que dicen cuando cambia su contenido. Con ellas la copia vale hasta que cambie la version,
 * sin limite de tiempo, haya o no actividad del raton, y sin sumas de comprobacion. */
/* SOMA_547_TERMINAL_QUIETA: la Terminal: su contenido (term_ui_version) y lo que hay escrito en cada sesion (gui.c) */
static uint32_t her_term_mezcla(uint32_t h, const char *s, uint32_t n, uint32_t len, uint32_t cur)
{
    for (uint32_t i = 0; i < n; ++i) h = (h ^ (uint8_t)s[i]) * 16777619u;
    return (h ^ len) * 16777619u ^ cur * 2246822519u;
}
/* SOMA_801_LATIDO_JUSTO: lo escrito en cada sesion, sea o no la activa (la activa lo tiene en cur_cmd; las demas, en su sesion). Antes
 * se mezclaban cual era la activa y cur_cmd tal cual: el latido activa la sesion de cada Terminal para pintarla, asi que la version con
 * la que se guardaba su copia nunca era la de despues, y una Terminal de detras se pintaba entera en cada recomposicion */
static uint32_t her_term_version(void)
{
    uint32_t h = term_ui_version() * 2654435761u;
    int hay = 0;
    for (int s = 1; s < 16; ++s) {
        const struct her_terminal_session *q = &her_term_sessions[s];
        if (!q->used) continue;
        hay = 1;
        if (s == her_term_live) h = her_term_mezcla(h ^ (uint32_t)s, cur_cmd, cur_cmd_len < sizeof cur_cmd ? cur_cmd_len : (uint32_t)sizeof cur_cmd, cur_cmd_len, cur_cursor_pos);
        else h = her_term_mezcla(h ^ (uint32_t)s, q->cmd, q->len < sizeof q->cmd ? q->len : (uint32_t)sizeof q->cmd, q->len, q->cursor);
    }                                                        /* (sin activa, cur_cmd es una copia de la ultima: no cuenta) */
    if (!hay) h = her_term_mezcla(h, cur_cmd, cur_cmd_len < sizeof cur_cmd ? cur_cmd_len : (uint32_t)sizeof cur_cmd, cur_cmd_len, cur_cursor_pos);
    return h;
}
static int her_app_version(enum app_mode a, uint32_t *v)
{
    if (a == APP_TERMINAL_SHELL) { *v = her_term_version(); return 1; }   /* SOMA_547_TERMINAL_QUIETA */
    if (a == APP_MINERO) { *v = minero_gui_version(); return 1; }   /* SOMA_415_MINERO */
    if (a == APP_PARTITURA) { *v = partitura_gui_version(); return 1; }   /* SOMA_451_PARTITURAS */
    if (a == APP_COMPRESOR) { *v = arc_gui_version(); return 1; }   /* SOMA_460_COMPRESOR */
    if (a == APP_MONTAJE) { *v = montaje_gui_version(); return 1; }  /* SOMA_624_MONTAJE_APP */
    if (a == APP_PRESENTA) { *v = pres_gui_version(); return 1; }   /* SOMA_633_PRES_VENTANA */
    if (a == APP_DESCARGAS) { *v = gestor_app_version(); return 1; }   /* SOMA_733_GESTOR_DESCARGAS */
    if (a == APP_MODELADO) { *v = m3d_gui_version(); return 1; }       /* SOMA_813_MODELADO_3D */
    if (a == APP_SOMAPC) { *v = pc_app_version(); return 1; }   /* SOMA_1203_PC_VENTANA: SOMA PC */
    if (a == APP_SOMAMAC) { *v = mac_app_version(); return 1; }   /* SOMA_1224_MAC_VENTANA: SOMA MAC */
    if (a == APP_NEOEST) { *v = neo_est_version(); return 1; }   /* SOMA_1411_NEOGEO_ESTUDIO: Crear juegos */
    if (a == APP_OBSERVATORIO) { *v = obs_gui_version(); return 1; }   /* SOMA_1065_OBS_APP: el Observatorio */
    if (a == APP_PAINT) { *v = paint_version(); return 1; }   /* SOMA_546_APPS_QUIETAS */
    if (a == APP_IMAGE_VIEWER) { *v = imgview_version(); return 1; }   /* SOMA_548_IMAGENES_QUIETAS */
    if (a == APP_PDF) { *v = pdfview_version(); return 1; }   /* SOMA_549_PDF_QUIETO */
    if (a == APP_NOTEPAD) { *v = notepad_version(); return 1; }   /* SOMA_550_NOTAS_QUIETAS */
    if (a == APP_FILE_MANAGER) { *v = fm_version(); return 1; }   /* SOMA_551_ARCHIVOS_QUIETOS */
    if (a == APP_WEB_BROWSER) { *v = browser_version(); return 1; }   /* SOMA_552_NAVEGADOR_QUIETO (sin copia de la ventana) */
    if (a == APP_CAPTURE) { *v = capapp_version(); return 1; }   /* SOMA_555_MEDIOS_QUIETOS */
    if (a == APP_CAMERA) { *v = camapp_version(); return 1; }
    if (a == APP_RECORDER) { *v = recorder_version(); return 1; }
    if (a == APP_YOUTUBE) { *v = youtube_version(); return 1; }   /* SOMA_556_YOUTUBE_QUIETO */
    if (a == APP_MEDIA) { *v = media_version(); return 1; }   /* SOMA_557_MEDIA_QUIETA */
    if (a == APP_CODER_APP) { *v = coder_app_version(); return 1; }   /* SOMA_558_PROGRAMAR_QUIETO */
    if (a == APP_SETTINGS) { *v = settings_version(); return 1; }   /* SOMA_559_AJUSTES_QUIETOS */
    if (a == APP_LAYOUT) { *v = layout_version(); return 1; }   /* SOMA_553_MAQUETADOR_QUIETO (la version del 457, con la entrada de su ventana) */
    switch (a) { case APP_WIKI: *v = wiki_gui_version(); return 1; case APP_RED: *v = red_gui_version(); return 1; case APP_SYSMON: *v = sysmon_version(); return 1; case APP_DISCOS: *v = discos_gui_version(); return 1; case APP_NOTICIAS: *v = noticias_gui_version(); return 1; case APP_AGENTS: *v = agentes_gui_version(); return 1; case APP_AGENDA: *v = agenda_gui_version(); return 1; case APP_CONTACTOS: *v = contactos_gui_version(); return 1; case APP_HOJA: *v = hoja_gui_version(); return 1; case APP_DOCUMENTO: *v = doc_gui_version(); return 1; case APP_SSH: *v = ssh_app_version(); return 1; case APP_VPN: *v = vpn_app_version(); return 1; case APP_MEGADRIVE: *v = md_app_version(); return 1; case APP_CALCULADORA: *v = calc_app_version(); return 1; case APP_AGENT_MEMORY: *v = memview_version(); return 1; case APP_AGENT_CHAT: *v = chat_version(); return 1; case APP_CORREO: *v = correo_version(); return 1; default: return 0; }   /* SOMA_295_CORREO */   /* SOMA_283_MEMORIA_APP; SOMA_285_CHAT */
}
static uint32_t her_bc_gen(void) { return wf_ui_gen() ^ ((uint32_t)settings_opacity() << 20) ^ ((uint32_t)settings_active_opaque() << 28) ^ ((uint32_t)hz_tema_claro << 30); }   /* SOMA_502_TEMA: cambiar de tema invalida las copias */
static struct her_bc her_bcs[HER_MAX_WINDOWS];
static int her_bc_base_ok; static uint64_t her_bc_input_ms;
/* SOMA_558_PROGRAMAR_QUIETO: 1 mientras repinta el latido. Las copias de las aplicaciones con version solo se guardan entonces.
 * Si una entrada (una tecla, un clic) provoca un repintado a mitad, por ejemplo porque abre otra ventana, la aplicacion aun puede
 * cambiar despues sin subir la version (Programar: "Programa lanzado." tras abrir la pagina en el Navegador); lo pintado entonces
 * no se guarda, y el latido siguiente la vuelve a pintar con su estado final. */
static int her_bc_en_latido;
static int her_bc_app_ok(enum app_mode a)
{
    if (a == APP_MINERO || a == APP_PARTITURA || a == APP_COMPRESOR || a == APP_MONTAJE || a == APP_PRESENTA || a == APP_DESCARGAS || a == APP_MODELADO) return 1;   /* SOMA_813_MODELADO_3D; SOMA_415_MINERO; SOMA_451_PARTITURAS; SOMA_460_COMPRESOR; SOMA_624_MONTAJE_APP */
    if (a == APP_SOMAPC) return 1;   /* SOMA_1203_PC_VENTANA: SOMA PC */
    if (a == APP_SOMAMAC) return 1;   /* SOMA_1224_MAC_VENTANA: SOMA MAC */
    if (a == APP_NEOEST) return 1;   /* SOMA_1411_NEOGEO_ESTUDIO: Crear juegos */
    if (a == APP_OBSERVATORIO) return 1;   /* SOMA_1065_OBS_APP: el Observatorio */
    if (a == APP_PAINT) return 1;                                /* SOMA_546_APPS_QUIETAS: Dibujar tiene version */
    /* SOMA_554_TRES_QUIETAS: Wikipedia, Discos y Noticias (en la lista de abajo) ya tenian version; ahora recoge tambien lo que
     * pintan segun el reloj */
    return a == APP_TERMINAL_SHELL || a == APP_NOTEPAD || a == APP_FILE_MANAGER || a == APP_IMAGE_VIEWER || a == APP_AGENT_CHAT ||
           a == APP_AGENT_MEMORY || a == APP_AGENTS || a == APP_SETTINGS || a == APP_PDF || a == APP_LAYOUT || a == APP_SYSMON || a == APP_CODER_APP || a == APP_MEDIA || a == APP_YOUTUBE || a == APP_CAPTURE || a == APP_CAMERA || a == APP_RECORDER || a == APP_WIKI || a == APP_DISCOS || a == APP_NOTICIAS || a == APP_AGENDA || a == APP_CORREO || a == APP_CONTACTOS || a == APP_HOJA || a == APP_DOCUMENTO || a == APP_SSH || a == APP_VPN || a == APP_MEGADRIVE || a == APP_CALCULADORA;   /* SOMA_295_CORREO; SOMA_357_CONTACTOS; SOMA_359_HOJA_VENTANA; SOMA_368_DOCUMENTOS; SOMA_370_SSH */
}
static struct her_bc *her_bc_find(enum app_mode app, int slot, int create)
{
    for (int i = 0; i < HER_MAX_WINDOWS; ++i) if (her_bcs[i].used && her_bcs[i].app == app && her_bcs[i].slot == slot) return &her_bcs[i];
    if (create) for (int i = 0; i < HER_MAX_WINDOWS; ++i) if (!her_bcs[i].used) {
        her_bcs[i].used = 1; her_bcs[i].app = app; her_bcs[i].slot = slot; her_bcs[i].px = 0; her_bcs[i].cap = 0; her_bcs[i].sum_ok = 0; her_bcs[i].t = 0;
        return &her_bcs[i];
    }
    return 0;
}
/* SOMA_805_VENTANAS_DE_SOBRA: las copias de las ventanas (hasta ~8 MiB cada una a pantalla completa) tienen un presupuesto: un
 * octavo de lo que puede crecer el monticulo (x86_64: la mitad de la RAM, hasta 8 GiB; aarch64: 64 MiB fijos, y ahi un octavo son
 * 8 MiB). Sin sitio, esa ventana no se copia y se pinta en cada recomposicion, como sin copias: mas lento, igual en pantalla */
uint32_t her_bc_sin_sitio;
static size_t her_bc_total(void) { size_t t = 0; for (int i = 0; i < HER_MAX_WINDOWS; ++i) if (her_bcs[i].used && her_bcs[i].px) t += her_bcs[i].cap; return t; }
static size_t her_bc_tope(void) { return kheap_max_bytes() / 8u; }
static int her_bc_cabe(const struct her_bc *e, size_t need)
{
    if (need <= e->cap && e->px) return 1;
    size_t ya = her_bc_total() - (e->px ? e->cap : 0);
    if (ya + need <= her_bc_tope()) return 1;
    her_bc_sin_sitio++;
    return 0;
}
/* para 'escritorio ventanas' */
void gui_bc_memoria(size_t *usado, size_t *tope, uint32_t *sin_sitio) { *usado = her_bc_total(); *tope = her_bc_tope(); *sin_sitio = her_bc_sin_sitio; }
static int her_bc_rect(const struct her_win_node *win, int32_t *x, int32_t *y, int32_t *w, int32_t *h)
{
    *x = (int32_t)HER_CLI_X(win->x); *y = (int32_t)HER_CLI_Y(win->y); *w = (int32_t)HER_CLI_W(win->w); *h = (int32_t)HER_CLI_H(win->h);
    return *x >= 0 && *y >= 0 && *w > 8 && *h > 8 && *x + *w <= (int32_t)fb_get_width() && *y + *h <= (int32_t)fb_get_height();
}
static uint64_t her_bc_sum(int32_t x, int32_t y, int32_t w, int32_t h)
{
    volatile uint32_t *bb = fb_get_buffer(); uint32_t W = fb_get_width();
    uint64_t s = 0x9E3779B97F4A7C15ull;
    if (!bb) return 0;
    for (int32_t r = 0; r < h; ++r) {
        const uint32_t *p = (const uint32_t *)(bb + (size_t)(y + r) * W + (size_t)x);
        uint64_t a = (uint64_t)r;
        for (int32_t i = 0; i < w; ++i) a = ((a << 7) | (a >> 57)) + p[i];
        s = (s ^ a) * 0x100000001B3ull;
    }
    return s;
}
static void her_bc_baseline(void)                              /* tras volcar un fotograma completo */
{
    her_bc_base_ok = 0;
    if (!her_eco_on) return;
    for (int i = 0; i < HER_MAX_WINDOWS; ++i) {                  /* soltar la memoria de las ventanas que ya no estan abiertas */
        struct her_bc *e = &her_bcs[i]; int open = 0;
        if (!e->used) continue;
        for (int k = 0; k < her_num_windows; ++k) if (her_windows[k].app == e->app && her_windows[k].term_slot == e->slot && !hz_tapada_en_pila(k)) open = 1;
        if (!open) { if (e->px) kfree(e->px); e->px = 0; e->cap = 0; e->used = 0; }   /* SOMA_680_MEMORIA: ni las tapadas en una pila (pestanas de detras): ~3,7 MB cada una */
    }
    for (int k = 0; k < her_num_windows; ++k) {
        struct her_bc *e = her_bc_find(her_windows[k].app, her_windows[k].term_slot, 0);
        int32_t x, y, w, h;
        if (!e) continue;
        e->sum_ok = 0;
        { uint32_t v; if (her_app_version(her_windows[k].app, &v)) continue; }
        if (!e->px || !her_bc_rect(&her_windows[k], &x, &y, &w, &h)) continue;
        e->sum = her_bc_sum(x, y, w, h); e->sum_ok = 1;
    }
    her_bc_base_ok = 1;
}
static int her_bc_live(const struct her_win_node *win, int top, uint64_t now)   /* antes de borrar el fotograma anterior */
{
    int32_t x, y, w, h;
    if (!her_bc_app_ok(win->app) || !her_bc_rect(win, &x, &y, &w, &h)) return 0;
    struct her_bc *e = her_bc_find(win->app, win->term_slot, 0);
    if (!e || !e->px || e->top != top || e->x != win->x || e->y != win->y || e->w != win->w || e->h != win->h) return 0;
    { uint32_t v; if (her_app_version(win->app, &v)) return v == e->ver && e->gen == her_bc_gen(); }
    if (!e->sum_ok) return 0;
    if (now - e->t >= HER_BC_MS) return 0;
    return her_bc_sum(x, y, w, h) == e->sum;
}
static void her_bc_store(const struct her_win_node *win, int top, uint64_t now)
{
    int32_t x, y, w, h;
    uint32_t ver = 0; int versioned = her_app_version(win->app, &ver);
    if (!her_eco_on || !her_bc_on) return;
    if (!versioned && (her_eco_period >= HER_BC_MS || now - her_bc_input_ms < 150u)) return;   /* no se podria reutilizar: no copiar */
    if (versioned && !her_bc_en_latido) return;                 /* SOMA_558_PROGRAMAR_QUIETO */
    if (!her_bc_app_ok(win->app) || !her_bc_rect(win, &x, &y, &w, &h)) return;
    struct her_bc *e = her_bc_find(win->app, win->term_slot, 1);
    volatile uint32_t *bb = fb_get_buffer(); uint32_t W = fb_get_width();
    if (!e || !bb) return;
    size_t need = (size_t)w * (size_t)h * 4u;
    if (!her_bc_cabe(e, need)) return;                            /* SOMA_805: sin sitio en el presupuesto */
    if (need > e->cap) {
        if (e->px) kfree(e->px);
        e->px = (uint32_t *)kmalloc(need); e->cap = e->px ? need : 0;
        if (!e->px) return;
    }
    for (int32_t r = 0; r < h; ++r) memcpy(e->px + (size_t)r * (size_t)w, (const void *)(bb + (size_t)(y + r) * W + (size_t)x), (size_t)w * 4u);
    e->x = win->x; e->y = win->y; e->w = win->w; e->h = win->h; e->top = top; e->t = now; e->sum_ok = 0; e->ver = ver; e->gen = her_bc_gen();
}
static uint32_t her_bc_put(const struct her_win_node *win, int compare_only)
{
    int32_t x, y, w, h; uint32_t bad = 0;
    struct her_bc *e = her_bc_find(win->app, win->term_slot, 0);
    volatile uint32_t *bb = fb_get_buffer(); uint32_t W = fb_get_width();
    if (!e || !e->px || !bb || !her_bc_rect(win, &x, &y, &w, &h)) return 0;
    int32_t za = x, zb = y, zc = x + w, zd = y + h;                /* SOMA_807_RECOMPONER_ZONA: solo lo de la zona */
    if (fb_zona_rect(&za, &zb, &zc, &zd)) { if (za < x) za = x; if (zb < y) zb = y; if (zc > x + w) zc = x + w; if (zd > y + h) zd = y + h; if (zc <= za || zd <= zb) return 0; }
    for (int32_t r = zb - y; r < zd - y; ++r) {
        uint32_t *d = (uint32_t *)(bb + (size_t)(y + r) * W + (size_t)x); const uint32_t *sp = e->px + (size_t)r * (size_t)w;
        if (compare_only) { for (int32_t i = za - x; i < zc - x; ++i) if (d[i] != sp[i]) bad++; }
        else memcpy(d + (za - x), sp + (za - x), (size_t)(zc - za) * 4u);
    }
    if (!compare_only) fb_damage(za, zb, zc - za, zd - zb);
    return bad;
}

/* SOMA_804_CUERPO_AL_DIA: la ventana de arriba se pinta sola (con el raton, sus tics) y queda en pantalla tal cual. Cuando algo
 * obliga a recomponer el escritorio entero (otra ventana que cambia detras, un latido completo), antes se volvia a pintar entera
 * aunque no hubiera cambiado. Ahora, si desde que se pinto nada dibujo en su cuerpo (fb_vigila) y su version es la misma, lo que hay
 * en pantalla se guarda como su copia (her_bc) y la recomposicion la pone, sin pintarla. Las dos esquinas de abajo se guardan aparte
 * al pintarla: el volcado las redondea en el propio bufer (fb_cguard), y la copia tiene que llevarlas como las pinto la aplicacion */
#define HER_CA_E 12
static struct { int ok; uint32_t wid, slot, x, y, w, h, ver, gen, vig; enum app_mode app; uint32_t esq[2][HER_CA_E * HER_CA_E]; } her_ca;
int her_ca_on = 1, her_ca_comprueba;
uint32_t her_ca_stat[6];                                         /* reutilizada, pintada, comprobadas, distintas, puntos, armadas */
static int her_ca_geo(const struct her_win_node *win)
{
    return win->wid == her_ca.wid && win->app == her_ca.app && (uint32_t)win->term_slot == her_ca.slot && win->x == her_ca.x && win->y == her_ca.y && win->w == her_ca.w && win->h == her_ca.h;
}
static int her_bc_rect(const struct her_win_node *win, int32_t *x, int32_t *y, int32_t *w, int32_t *h);
static int her_bc_app_ok(enum app_mode a);
static uint32_t her_bc_gen(void);
/* recien pintada entera (en_recompone: dentro de la recomposicion, con el tema de la aplicacion ya puesto) */
static void her_ca_arma(const struct her_win_node *win, int en_recompone)
{
    uint32_t v; int32_t x, y, w, h;
    her_ca.ok = 0;
    if (!her_ca_on || win->cajon || settings_opacity() < 100 || !her_bc_app_ok(win->app) || !her_app_version(win->app, &v) || !her_bc_rect(win, &x, &y, &w, &h)) return;
    if (w < 2 * HER_CA_E || h < 2 * HER_CA_E) return;
    if (!en_recompone && fb_tema_puesto() != (hz_tema_claro && hz_tema_tematizable(win->app))) return;   /* con el tema de la recomposicion */
    if (!fb_read_rect(x, y + h - HER_CA_E, HER_CA_E, HER_CA_E, her_ca.esq[0]) || !fb_read_rect(x + w - HER_CA_E, y + h - HER_CA_E, HER_CA_E, HER_CA_E, her_ca.esq[1])) return;
    fb_vigila(x, y, w, h);
    her_ca.wid = win->wid; her_ca.app = win->app; her_ca.slot = (uint32_t)win->term_slot; her_ca.x = win->x; her_ca.y = win->y; her_ca.w = win->w; her_ca.h = win->h;
    her_ca.ver = v; her_ca.gen = her_bc_gen(); her_ca.vig = fb_vigila_cuenta(); her_ca.ok = 1; her_ca_stat[5]++;
}
/* se pinto un trozo sin tocar las esquinas de abajo (Consolas por trozos): sigue al dia con su version nueva */
static void her_ca_sigue(const struct her_win_node *win)
{
    uint32_t v;
    if (!her_ca.ok || !her_ca_geo(win) || !her_app_version(win->app, &v)) { her_ca.ok = 0; return; }
    her_ca.ver = v; her_ca.vig = fb_vigila_cuenta();
}
static int her_ca_vale(const struct her_win_node *win)
{
    uint32_t v;
    return her_ca_on && her_ca.ok && her_ca_geo(win) && !win->cajon && settings_opacity() >= 100 && her_app_version(win->app, &v) && v == her_ca.ver &&
           her_ca.gen == her_bc_gen() && fb_vigila_cuenta() == her_ca.vig;
}

/* SOMA_804_CUERPO_AL_DIA: antes de borrar nada, la de arriba (al dia en pantalla) pasa a ser su copia, con sus esquinas de verdad */
static int her_ca_guarda(const struct her_win_node *win, uint64_t now)
{
    int32_t x, y, w, h;
    if (!her_eco_on || !her_bc_on || !her_ca_vale(win) || !her_bc_rect(win, &x, &y, &w, &h)) return 0;
    struct her_bc *e = her_bc_find(win->app, win->term_slot, 1);
    volatile uint32_t *bb = fb_get_buffer(); uint32_t W = fb_get_width();
    if (!e || !bb) return 0;
    size_t need = (size_t)w * (size_t)h * 4u;
    if (!her_bc_cabe(e, need)) return 0;                          /* SOMA_805: sin sitio en el presupuesto */
    if (need > e->cap) {
        if (e->px) kfree(e->px);
        e->px = (uint32_t *)kmalloc(need); e->cap = e->px ? need : 0;
        if (!e->px) return 0;
    }
    for (int32_t r = 0; r < h; ++r) memcpy(e->px + (size_t)r * (size_t)w, (const void *)(bb + (size_t)(y + r) * W + (size_t)x), (size_t)w * 4u);
    for (int32_t r = 0; r < HER_CA_E; ++r) {
        memcpy(e->px + (size_t)(h - HER_CA_E + r) * (size_t)w, her_ca.esq[0] + r * HER_CA_E, HER_CA_E * 4u);
        memcpy(e->px + (size_t)(h - HER_CA_E + r) * (size_t)w + (size_t)(w - HER_CA_E), her_ca.esq[1] + r * HER_CA_E, HER_CA_E * 4u);
    }
    e->x = win->x; e->y = win->y; e->w = win->w; e->h = win->h; e->top = 1; e->t = now; e->sum_ok = 0; e->ver = her_ca.ver; e->gen = her_ca.gen;
    return 1;
}
/* SOMA_518_DIAGNOSTICO: cuantas recomposiciones enteras del escritorio, cuanto tardan y quien las pide ('escritorio latencia') */
uint32_t gui_ra_n, gui_ra_max; uint64_t gui_ra_ms;
const char *gui_ra_arch[8]; int gui_ra_linea[8]; uint32_t gui_ra_cuantas[8], gui_ra_lenta[8];
static void her_refresh_all_real(void);
static void her_refresh_all_en(const char *f, int l)
{
    uint64_t t = timer_get_uptime_ms(), mide_t0 = tmp_tsc();
    her_vl_dentro++;                                              /* SOMA_806: lo pintado dentro es de la recomposicion */
    her_refresh_all_real();
    her_vl_dentro--; her_vl[VL_RECOMPONE] += tmp_tsc() - mide_t0;
    if (g_escm.activa) escm_recompone(&g_escm, escm_us(tmp_tsc() - mide_t0));   /* SOMA_800_ESCRITORIO_MEDIR */
    uint32_t d = (uint32_t)(timer_get_uptime_ms() - t);
    gui_ra_n++; gui_ra_ms += d; if (d > gui_ra_max) gui_ra_max = d;
    int k = 0; while (k < 8 && gui_ra_arch[k] && !(gui_ra_arch[k] == f && gui_ra_linea[k] == l)) k++;
    if (k == 8) { k = 0; for (int j = 1; j < 8; j++) if (gui_ra_cuantas[j] < gui_ra_cuantas[k]) k = j; gui_ra_cuantas[k] = 0; gui_ra_lenta[k] = 0; }
    gui_ra_arch[k] = f; gui_ra_linea[k] = l; gui_ra_cuantas[k]++; if (d > gui_ra_lenta[k]) gui_ra_lenta[k] = d;
}
/* SOMA_519_TAPADAS: lo que se ve de cada ventana. Una ventana tapada del todo por las de encima no se dibuja (como las tapadas en
 * una pila, sus tick siguen); de una tapada en parte, solo la caja de lo que se ve (el recorte; si la aplicacion lo quita, dibuja
 * entera y las de encima lo tapan igual). Las esquinas redondeadas de las de encima dejan ver lo de debajo: no cuentan como tapa.
 * Con transparencia o con un cajon abierto no se recorta nada. */
struct hz_rc { int32_t x0, y0, x1, y1; };
#define HZ_RC_MAX 48
static int hz_rc_resta(struct hz_rc *v, int n, struct hz_rc t)
{
    struct hz_rc o[HZ_RC_MAX]; int m = 0;
    for (int i = 0; i < n; i++) {
        struct hz_rc r = v[i];
        if (t.x1 <= r.x0 || t.x0 >= r.x1 || t.y1 <= r.y0 || t.y0 >= r.y1) { if (m < HZ_RC_MAX) o[m++] = r; else return -1; continue; }
        struct hz_rc p[4]; int k = 0;
        if (t.y0 > r.y0) { p[k].x0 = r.x0; p[k].x1 = r.x1; p[k].y0 = r.y0; p[k].y1 = t.y0; k++; }
        if (t.y1 < r.y1) { p[k].x0 = r.x0; p[k].x1 = r.x1; p[k].y0 = t.y1; p[k].y1 = r.y1; k++; }
        int32_t my0 = t.y0 > r.y0 ? t.y0 : r.y0, my1 = t.y1 < r.y1 ? t.y1 : r.y1;
        if (t.x0 > r.x0) { p[k].x0 = r.x0; p[k].x1 = t.x0; p[k].y0 = my0; p[k].y1 = my1; k++; }
        if (t.x1 < r.x1) { p[k].x0 = t.x1; p[k].x1 = r.x1; p[k].y0 = my0; p[k].y1 = my1; k++; }
        for (int j = 0; j < k; j++) { if (m >= HZ_RC_MAX) return -1; o[m++] = p[j]; }
    }
    for (int i = 0; i < m; i++) v[i] = o[i];
    return m;
}
int hz_tapadas_on = 1;                                           /* 'escritorio tapadas off' lo desactiva */
uint32_t hz_tapadas_stat[3];                                     /* enteras, recortadas, dibujadas enteras */
/* 0: no se ve nada; 1: se ve en parte (caja en *c); 2: se ve entera */
static int hz_visible(int i, struct hz_rc *c)
{
    const struct her_win_node *w = &her_windows[i];
    struct hz_rc v[HZ_RC_MAX]; int n = 1;
    v[0].x0 = (int32_t)w->x; v[0].y0 = (int32_t)w->y; v[0].x1 = (int32_t)(w->x + w->w); v[0].y1 = (int32_t)(w->y + w->h);
    if (!hz_tapadas_on || w->cajon || settings_opacity() < 100) return 2;
    int tocada = 0;
    for (int j = i + 1; j < her_num_windows - her_capa_construye && n > 0; j++) {   /* SOMA_1606: en la capa, la de arriba no tapa */
        const struct her_win_node *a = &her_windows[j];
        if (a->cajon) return 2;
        if (hz_tapada_en_pila(j)) continue;
        int32_t R = HER_WIN_R;
        struct hz_rc t1 = { (int32_t)a->x, (int32_t)a->y + R, (int32_t)(a->x + a->w), (int32_t)(a->y + a->h) - R };
        struct hz_rc t2 = { (int32_t)a->x + R, (int32_t)a->y, (int32_t)(a->x + a->w) - R, (int32_t)(a->y + a->h) };
        int n0 = n;
        n = hz_rc_resta(v, n, t1); if (n < 0) return 2;
        n = hz_rc_resta(v, n, t2); if (n < 0) return 2;
        if (n != n0 || (n == 1 && (v[0].x0 != (int32_t)w->x || v[0].y0 != (int32_t)w->y || v[0].x1 != (int32_t)(w->x + w->w) || v[0].y1 != (int32_t)(w->y + w->h)))) tocada = 1;
    }
    if (n == 0) return 0;
    if (!tocada) return 2;
    c->x0 = v[0].x0; c->y0 = v[0].y0; c->x1 = v[0].x1; c->y1 = v[0].y1;
    for (int k = 1; k < n; k++) { if (v[k].x0 < c->x0) c->x0 = v[k].x0; if (v[k].y0 < c->y0) c->y0 = v[k].y0; if (v[k].x1 > c->x1) c->x1 = v[k].x1; if (v[k].y1 > c->y1) c->y1 = v[k].y1; }
    if (c->x0 == (int32_t)w->x && c->y0 == (int32_t)w->y && c->x1 == (int32_t)(w->x + w->w) && c->y1 == (int32_t)(w->y + w->h)) return 2;
    return 1;
}
/* SOMA_807_RECOMPONER_ZONA: recomponer solo una parte de la pantalla (her_refresh_zona, abajo) */
static int her_zona_on;
static int32_t her_zona_x0, her_zona_y0, her_zona_x1, her_zona_y1;
static int her_zona_toca(const struct her_win_node *w)            /* la ventana o su sombra (hasta 30 puntos) caen en la zona */
{
    int32_t m = 40;
    return (int32_t)w->x - m < her_zona_x1 && (int32_t)(w->x + w->w) + m > her_zona_x0 && (int32_t)w->y - m < her_zona_y1 && (int32_t)(w->y + w->h) + m > her_zona_y0;
}
static void her_refresh_all_real(void)
{
    uint64_t t0 = tmp_tsc();
    int bc_live[HER_MAX_WINDOWS];
    uint64_t bc_now = timer_get_uptime_ms();
    int ca_usada = 0;                                            /* SOMA_804: la de arriba, de la pantalla */
    if (her_num_windows > 0 && !acc_lee_pendiente() && !her_zona_on) {   /* SOMA_807: en una zona, la copia saldria a medias */
        const struct her_win_node *t = &her_windows[her_num_windows - 1];
        if (!(her_eco_on && her_bc_on && her_bc_live(t, 1, bc_now))) ca_usada = her_ca_guarda(t, bc_now);
    }
    {
        int base = her_bc_base_ok; her_bc_base_ok = 0;
        for (int i = 0; i < HER_MAX_WINDOWS; ++i) bc_live[i] = 0;
        if (her_eco_on && her_bc_on)
            for (int i = 0; i < her_num_windows; ++i) {
                uint32_t v;
                if (her_app_version(her_windows[i].app, &v) || (base && bc_now - her_bc_input_ms >= 150u))
                    bc_live[i] = her_bc_live(&her_windows[i], i == her_num_windows - 1, bc_now);
            }
    }
    her_in_refresh = 1;
    hz_tema_shell();                                             /* SOMA_502_TEMA: el escritorio */
    const int capa = her_capa_empieza(bc_now);                   /* SOMA_1606_CAPA_ARRASTRE: 2 = lo de detras ya esta puesto */
    her_capa_construye = capa == 1;
    if (capa != 2) render_desktop();
    tmp_pf[0] += tmp_tsc() - t0; tmp_pfn++;
    her_in_refresh = 0;
    if (!her_zona_on) fb_cguard_keep(0);                         /* SOMA_807: en una zona, la de arriba guarda sus esquinas de fuera */
    if (settings_opacity() >= 100) fb_tr_release();             /* PARCHE 086: sin transparencia no se guardan las dos capas de pantalla */
    if (her_num_windows == 0) { dock_dibuja(fb_get_width(), fb_get_height()); arr_dibuja(); fb_tr_off(); return; }   /* SOMA_772_DOCK (y SOMA_771: lo que se arrastra sin ventanas) */

    for (int i = 0; i < her_num_windows; ++i) {
        struct her_win_node *win = &her_windows[i];
        int top = (i == her_num_windows - 1);
        struct fb_cguard *cg = &her_cguards[i];
        if (capa == 2 && !top) continue;                          /* SOMA_1606: esta en la capa */
        if (capa == 1 && top) { her_capa_construye = 0; her_capa_lista(); }
        if (hz_tapada_en_pila(i)) continue;   /* SOMA_477_HZ_PILAS: tapada entera por otra de su pila: no se dibuja (sus tick siguen) */
        if (her_zona_on && !her_zona_toca(win)) continue;          /* SOMA_807: ni ella ni su sombra caen en la zona */
        int lee = top && acc_lee_pendiente();                    /* SOMA_601_ACCESIBILIDAD: se pinta entera y se recoge su texto */
        if (lee) { bc_live[i] = 0; acc_captura_empieza((int32_t)win->x, (int32_t)win->y, (int32_t)win->w, (int32_t)win->h); }
        struct hz_rc vc; int vis = top ? 2 : hz_visible(i, &vc);   /* SOMA_519_TAPADAS */
        if (vis == 0) { her_draw_window_shadow(win, top); hz_tapadas_stat[0]++; continue; }
        hz_tapadas_stat[vis == 1 ? 1 : 2]++;

        /* SOMA_PARCHE_028_UI: sombra -> se guarda el fondo de las esquinas inferiores -> marco -> cuerpo -> se recompone el arco */
        uint64_t t1 = tmp_tsc();
        her_draw_window_shadow(win, top);
        uint64_t tS = tmp_tsc(); tmp_rd[6] += tS - t1;             /* SOMA_518_SOMBRAS: 'orbe' separa sombras y marcos */
        /* PARCHE 085: transparencia. La activa se mezcla en cada volcado (fb_tr_*); las de detras, una vez aqui. */
        uint32_t alpha = (uint32_t)settings_opacity() * 255u / 100u;
        uint32_t *under = 0;
        if (alpha < 255 && !(top && settings_active_opaque())) {
            if (top) fb_tr_begin((int32_t)win->x, (int32_t)win->y, (int32_t)win->w, (int32_t)win->h, alpha);
            else under = fb_rect_save((int32_t)win->x, (int32_t)win->y, (int32_t)win->w, (int32_t)win->h);
        } else if (top) fb_tr_off();
        fb_cguard_capture(cg, (int32_t)win->x, (int32_t)win->y, (int32_t)win->w, (int32_t)win->h, HER_WIN_R);
        uint64_t tC = tmp_tsc();
        if (vis == 1) fb_clip_limite(vc.x0, vc.y0, vc.x1 - vc.x0, vc.y1 - vc.y0);   /* SOMA_519_TAPADAS: solo lo que se ve */
        her_draw_one_window_chrome(win, top);
        uint64_t t2 = tmp_tsc(); tmp_pf[1] += t2 - t1; tmp_rd[7] += t2 - tC;
        int lim = vis == 1;
        int copia = 0;                                            /* SOMA_1606: su interior, de la copia del arrastre */
        if (bc_live[i] && !her_eco_verify) { her_bc_put(win, 0); her_eco_stat[2]++; }
        else if (capa && top && her_capa_cuerpo_pon(win, bc_now)) copia = 1;
        else {
            /* SOMA_519_TAPADAS: una aplicacion con version guarda su copia y la reutiliza hasta que cambie: se pinta entera para
             * poder guardarla (si no, al no haber copia, se repintaria en cada fotograma mientras siga tapada a medias) */
            { uint32_t vv; if (lim && her_bc_app_ok(win->app) && her_app_version(win->app, &vv)) { fb_clip_sin_limite(); lim = 0; } }
            her_win_focus(win->app, win->term_slot);
            hz_tema_app(win->app);                               /* SOMA_502_TEMA: el interior, segun la aplicacion */
            her_render_app_body(win->app, HER_CLI_X(win->x), HER_CLI_Y(win->y), HER_CLI_W(win->w), HER_CLI_H(win->h), top);
            hz_tema_shell();
            if (bc_live[i]) { if (her_bc_put(win, 1)) her_eco_stat[4]++; her_eco_stat[2]++; } else her_eco_stat[3]++;
            if (!lim && !her_zona_on) her_bc_store(win, top, bc_now);   /* SOMA_519_TAPADAS: recortada, la copia saldria a medias (SOMA_807: y en una zona) */
            if (top) her_ca_stat[1]++;                               /* SOMA_804: la de arriba se pinto */
        }
        if (capa && top && !copia) her_capa_cuerpo_guarda(win, bc_now);
        if (copia) her_ca.ok = 0;                                 /* SOMA_1606: puesta, no pintada: que no pase por la pintada */
        else if (top && !lim && !her_zona_on) her_ca_arma(win, 1);                    /* SOMA_804: al dia, con sus esquinas antes de redondearlas */
        if (lim) fb_clip_sin_limite();
        if (lee) acc_captura_fin();                              /* SOMA_601 */
        uint64_t t3 = tmp_tsc(); tmp_pf[2] += t3 - t2;
        if (under) fb_rect_blend_saved(under, (int32_t)win->x, (int32_t)win->y, (int32_t)win->w, (int32_t)win->h, alpha);
        tmp_pf[3] += tmp_tsc() - t3;
        fb_cguard_apply(cg, win->cajon ? 0xFF0B1220u : her_win_border_color(top));   /* SOMA_507_CAJONES: el cajon, sin borde */
        if (win->cajon) hz_cajon_union(win);                      /* SOMA_507_CAJONES: las curvas de la union con la barra */
        if (top) fb_cguard_keep(cg);          /* la ventana activa se repinta sola entre fotogramas: fb_present repone sus esquinas */
        if (her_eco_on && !her_zona_on) fb_damage((int32_t)win->x, (int32_t)win->y, (int32_t)win->w, (int32_t)win->h);   /* SOMA_209: para el borrado por zonas */
    }
    { struct her_win_node *last = &her_windows[her_num_windows - 1];
      her_win_focus(last->app, last->term_slot); }
    hz_barra_dibuja(fb_get_width(), fb_get_height());        /* SOMA_471_HZ_BARRA: encima de las sombras de las ventanas */
    hz_tema_shell(); dock_dibuja(fb_get_width(), fb_get_height());   /* SOMA_772_DOCK: encima de las ventanas */
    arr_dibuja();                                            /* SOMA_764_ARRASTRAR: lo que se arrastra, encima de todo */
    hz_tema_app(current_app);                                /* SOMA_502_TEMA: lo siguiente lo dibuja la aplicacion activa */
    if (ca_usada) her_ca_stat[0]++;
    if (capa == 2 && her_capa_comprueba) her_capa_compara();     /* SOMA_1606 */
    if (ca_usada && her_ca_comprueba) {                          /* SOMA_804: 'escritorio cuerpo comprueba': lo mismo que pintandola? */
        const struct her_win_node *t = &her_windows[her_num_windows - 1];
        int32_t x = (int32_t)t->x, y = (int32_t)t->y, w = (int32_t)t->w, h = (int32_t)t->h;
        uint32_t *a = fb_rect_save(x, y, w, h);
        struct her_bc *e = her_bc_find(t->app, t->term_slot, 0); if (e) e->ver ^= 0x80000000u;   /* que no valga: se pinta */
        int on = her_ca_on; her_ca_on = 0; her_refresh_all_real(); her_ca_on = on;
        uint32_t *b = fb_rect_save(x, y, w, h);
        if (a && b) { uint32_t d = 0; for (int64_t k = 0; k < (int64_t)w * h; k++) if (a[k] != b[k]) d++; her_ca_stat[2]++; if (d) { her_ca_stat[3]++; her_ca_stat[4] += d; } }
        if (a) kfree(a);
        if (b) kfree(b);
    }
}

/* SOMA_807_RECOMPONER_ZONA: recompone solo el rectangulo dado: el mismo dibujo que la recomposicion entera (fondo, sombras, cada
 * ventana que cae ahi, la barra, el dock), con todo recortado a la zona (fb_zona). Lo de fuera no cambia: es lo de la ultima vez.
 * Si algo no se puede hacer solo en la zona (la transparencia de la activa cambio de sitio, sus esquinas), recompone entera.
 * 'escritorio zona [on|off|comprueba|reinicia]' */
static uint32_t her_zona_versiones(void)                        /* las versiones de todas las ventanas, mezcladas */
{
    uint32_t h = 2166136261u, v;
    for (int i = 0; i < her_num_windows; ++i) { h = (h ^ (her_app_version(her_windows[i].app, &v) ? v : 0xFFFFFFFFu)) * 16777619u; h = (h ^ her_windows[i].wid) * 16777619u; }
    return h;
}
int her_zona_activo = 1, her_zona_comprueba; int32_t her_zona_dmal[8];   /* donde cayo la primera diferencia, y su zona */
uint32_t her_zona_stat[8];                                       /* ... y [7]: sin comparar (algo cambio entre las dos) */                                       /* zonas, enteras por fallo, comprobadas, distintas, puntos, area (Kpx), area entera (Kpx) */
uint32_t hz_late_stat[5]; static int hz_late_comp; static struct hz_rect hz_late_ex;   /* SOMA_1605_LATIDO_TRANSLUCIDO: los pone hz_barra_late (gui_horizonte.c) */
static int her_refresh_zona(int32_t x, int32_t y, int32_t w, int32_t h)
{
    int32_t W = (int32_t)fb_get_width(), H = (int32_t)fb_get_height();
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > W) w = W - x;
    if (y + h > H) h = H - y;
    if (!her_zona_activo || w <= 0 || h <= 0 || acc_lee_pendiente() || her_eco_verify || her_num_windows == 0) return 0;
    uint64_t t0 = tmp_tsc();
    uint32_t vh0 = her_zona_versiones();                         /* para la comprobacion: que nada cambie entre las dos */
    her_zona_x0 = x; her_zona_y0 = y; her_zona_x1 = x + w; her_zona_y1 = y + h;
    fb_zona(x, y, w, h); her_zona_on = 1;
    her_vl_dentro++;
    her_refresh_all_real();
    her_vl_dentro--;
    her_zona_on = 0; fb_zona_quita();
    if (!fb_zona_fallo() && !hz_barra_sobre()) hz_barra_dibuja((uint32_t)W, (uint32_t)H);   /* la barra, como en un latido de solo la barra (la hora, las fichas). SOMA_938: encima de las ventanas ya se pinto en la zona */
    her_vl[VL_RECOMPONE] += tmp_tsc() - t0;
    if (g_escm.activa) escm_recompone(&g_escm, escm_us(tmp_tsc() - t0));
    if (fb_zona_fallo()) { her_zona_stat[1]++; her_refresh_all(); return 1; }
    her_zona_stat[0]++; her_zona_stat[5] += (uint32_t)(((int64_t)w * h) >> 10); her_zona_stat[6] += (uint32_t)(((int64_t)W * H) >> 10);
    if (her_zona_comprueba) {                                    /* lo mismo que recomponiendo entero? (tras volcar: la transparencia) */
        struct hz_rect u = hz_area_barra((uint32_t)W, (uint32_t)H);   /* sin la barra: el orbe y el reloj cambian solos (SOMA_938: aunque se esconda) */
        fb_present();
        uint32_t *a = fb_rect_save(u.x, u.y, u.w, u.h);
        uint32_t *za = hz_late_comp ? fb_rect_save(x, y, w, h) : 0;   /* SOMA_1605: el latido del orbe con transparencia: tambien su franja */
        her_refresh_all_real(); fb_present();
        uint32_t *b = fb_rect_save(u.x, u.y, u.w, u.h);
        uint32_t *zb = hz_late_comp ? fb_rect_save(x, y, w, h) : 0;
        if (hz_late_comp) {
            if (!za || !zb || her_zona_versiones() != vh0) hz_late_stat[4]++;
            else {
                uint32_t d = 0;
                for (int32_t j = 0; j < h; j++) for (int32_t i = 0; i < w; i++) {
                    const int32_t px = x + i, py = y + j;
                    if (px >= hz_late_ex.x && px < hz_late_ex.x + hz_late_ex.w && py >= hz_late_ex.y && py < hz_late_ex.y + hz_late_ex.h) continue;   /* el orbe gira solo */
                    d += za[j * w + i] != zb[j * w + i];
                }
                hz_late_stat[1]++; if (d) { hz_late_stat[2]++; hz_late_stat[3] += d; }
            }
        }
        if (za) kfree(za);
        if (zb) kfree(zb);
        if (her_zona_versiones() != vh0) { her_zona_stat[7]++; if (a) kfree(a); if (b) kfree(b); return 1; }   /* algo cambio entretanto: no se compara */
        if (a && b) {
            uint32_t d = 0; int32_t qx0 = 1 << 30, qy0 = 1 << 30, qx1 = -1, qy1 = -1;
            for (int64_t k = 0; k < (int64_t)u.w * u.h; k++) {
                if (a[k] == b[k]) continue;
                d++; int32_t px = u.x + (int32_t)(k % u.w), py = u.y + (int32_t)(k / u.w);
                if (px < qx0) qx0 = px;
                if (px > qx1) qx1 = px;
                if (py < qy0) qy0 = py;
                if (py > qy1) qy1 = py;
            }
            her_zona_stat[2]++;
            if (d) { her_zona_stat[3]++; her_zona_stat[4] += d; if (!her_zona_dmal[2]) { her_zona_dmal[0] = qx0; her_zona_dmal[1] = qy0; her_zona_dmal[2] = qx1 - qx0 + 1; her_zona_dmal[3] = qy1 - qy0 + 1;
                                                                                         her_zona_dmal[4] = x; her_zona_dmal[5] = y; her_zona_dmal[6] = w; her_zona_dmal[7] = h; } }
        }
        if (a) kfree(a);
        if (b) kfree(b);
    }
    return 1;
}

static void her_open_app(enum app_mode app, uint32_t cur_w, uint32_t cur_h)
{
    if (app == APP_PRIMEROS) { gui_pp_req = 1; return; }               /* SOMA_406_ASISTENTE: el icono del escritorio */
    int existing = her_multi_app(app) ? -1 : her_find_window(app);
    if (existing >= 0) {
        her_bring_to_front(existing);
        /* SOMA_433_VENTANAS: la geometria activa pasa a ser la de la ventana que se trae delante. Antes se quedaba la de la ventana
         * desde la que se abria: con el Navegador ya abierto, un clic en otra noticia pintaba el Navegador dentro del marco de
         * Noticias (y lo mismo Contactos -> Correo, Camara u Hoja). */
        { const struct her_win_node *t = &her_windows[her_num_windows - 1];
          her_win_x = t->x; her_win_y = t->y; her_win_w = t->w; her_win_h = t->h; her_active_win_idx = her_num_windows - 1; }
        agent_global_focus = 0;   /* SOMA_285_CHAT: el chat tiene su propio cuadro de texto (el orbe no se queda las teclas) */
        return;
    }
    if (!her_multi_app(app)) {
        int mi = her_find_minimized(app);
        if (mi >= 0) { her_restore_minimized(mi); return; }
    }

    if (her_num_windows >= HER_MAX_WINDOWS) {                /* No destruir silenciosamente otra ventana. SOMA_805: y decirlo */
        her_hint_msg = "No caben m\303\241s ventanas a la vista: aparta o cierra alguna";
        her_hint_until = timer_get_uptime_ms() + 4000u;
        return;
    }
    int terminal_slot = 0;
    if (app == APP_TERMINAL_SHELL) {
        terminal_slot = her_term_alloc();
        if (!terminal_slot) {                                   /* SOMA_805_VENTANAS_DE_SOBRA: antes, sin decir nada */
            her_hint_msg = "No caben m\303\241s Terminales (15): cierra alguna";
            her_hint_until = timer_get_uptime_ms() + 4000u;
            return;
        }
        if (!term_ui_select(terminal_slot)) { her_term_kill(terminal_slot); return; }
    }
    if (her_multi_app(app) && app != APP_TERMINAL_SHELL) {    /* SOMA_211_NOTAS / SOMA_212: cada ventana, su documento */
        terminal_slot = her_inst_new(app);
        if (!terminal_slot) {
            her_hint_msg = "No caben m\303\241s ventanas de esta aplicaci\303\263n: cierra alguna";
            her_hint_until = timer_get_uptime_ms() + 3000u;
            return;
        }
    }

    int idx = her_num_windows++;
    her_windows[idx].app = app;
    her_windows[idx].wid = ++her_wid_next;                   /* SOMA_470_HZ_IDENT */
    her_windows[idx].term_slot = terminal_slot;
    her_windows[idx].dragging = 0;
    her_windows[idx].resizing = 0;
    /* SOMA_814_VENTANA_LIMPIA: el hueco puede traer lo de una ventana ya cerrada (la lista se compacta, no se borra). Si fue un cajon
     * (Ajustes desde la red, el Calendario desde el reloj), la nueva nacia como cajon y un clic fuera la cerraba sin avisar */
    her_windows[idx].cajon = 0;
    her_windows[idx].max = 0;
    her_windows[idx].col = 0;

    her_win_tam_inicial(cur_w, cur_h);
    her_windows[idx].w = her_win_w;
    her_windows[idx].h = her_win_h;
    {   /* SOMA_PARCHE_V2_GUI: tamano minimo por aplicacion al abrir */
        uint32_t mw = her_app_min_w(app), mh = (app == APP_PAINT || app == APP_LAYOUT || app == APP_SETTINGS || app == APP_PDF || app == APP_SYSMON || app == APP_AGENDA || app == APP_CONTACTOS || app == APP_HOJA || app == APP_WIKI || app == APP_RED || app == APP_DOCUMENTO || app == APP_SSH || app == APP_MEGADRIVE || app == APP_CALCULADORA || app == APP_CODER_APP || app == APP_RECORDER || app == APP_CAMERA || app == APP_CAPTURE || app == APP_MEDIA || app == APP_YOUTUBE || app == APP_PARTITURA) ? 600u : HER_MIN_H + 60u;   /* SOMA_451_PARTITURAS */
        if (app == APP_MINERO) mh = 600u;   /* SOMA_415_MINERO */
        if (app == APP_COMPRESOR) mh = 520u;   /* SOMA_460_COMPRESOR */
        if (app == APP_MONTAJE) mh = 680u;     /* SOMA_624_MONTAJE_APP */
        if (app == APP_PRESENTA) mh = 660u;    /* SOMA_633_PRES_VENTANA */
        if (app == APP_MODELADO) mh = 660u;    /* SOMA_813_MODELADO_3D */
        if (app == APP_SOMAPC) mh = 600u;   /* SOMA_1203_PC_VENTANA: SOMA PC */
        if (app == APP_SOMAMAC) mh = 840u;   /* SOMA_1224_MAC_VENTANA: SOMA MAC: que quepa la pantalla al doble */
        if (app == APP_NEOEST) mh = 720u;   /* SOMA_1411_NEOGEO_ESTUDIO: Crear juegos */
        if (app == APP_OBSERVATORIO) mh = 660u;   /* SOMA_1065_OBS_APP: el Observatorio */
        if (cur_w > 64u && mw > cur_w - 32u) mw = cur_w - 32u;
        if ((app == APP_PAINT || app == APP_LAYOUT || app == APP_SETTINGS || app == APP_PDF || app == APP_SYSMON || app == APP_AGENDA || app == APP_CONTACTOS || app == APP_HOJA || app == APP_WIKI || app == APP_RED || app == APP_DOCUMENTO || app == APP_SSH || app == APP_MEGADRIVE || app == APP_CALCULADORA || app == APP_CODER_APP || app == APP_RECORDER || app == APP_CAMERA || app == APP_CAPTURE || app == APP_MEDIA || app == APP_YOUTUBE || app == APP_PARTITURA) && cur_h > 96u && mh > cur_h - 60u) mh = cur_h - 60u;
        if (app == APP_MINERO && cur_h > 96u && mh > cur_h - 60u) mh = cur_h - 60u;   /* SOMA_415_MINERO */
        if (app == APP_COMPRESOR && cur_h > 96u && mh > cur_h - 60u) mh = cur_h - 60u;   /* SOMA_460_COMPRESOR */
        if (her_windows[idx].w < mw) her_windows[idx].w = mw;
        if (cur_h > 96u && mh <= cur_h - 48u && her_windows[idx].h < mh) her_windows[idx].h = mh;
        if ((app == APP_WEB_BROWSER || app == APP_PDF || app == APP_IMAGE_VIEWER || app == APP_SYSMON || app == APP_CODER_APP || app == APP_YOUTUBE || app == APP_AGENT_CHAT || app == APP_CORREO || app == APP_HOJA || app == APP_DOCUMENTO || app == APP_SSH || app == APP_MEGADRIVE || app == APP_PARTITURA || app == APP_SOMAPC || app == APP_SOMAMAC || app == APP_OBSERVATORIO || app == APP_WIKI || app == APP_MODELADO || app == APP_NEOEST) && cur_w > 400u && cur_h > 300u) {   /* SOMA_813_MODELADO_3D: grande, como el Navegador */   /* SOMA_513_WIKI: la Wikipedia tambien abre grande */   /* SOMA_451_PARTITURAS: grande */   /* SOMA_285_CHAT: el chat tambien abre grande */   /* PARCHE 088: tambien PDF e imagenes */   /* PARCHE 086: el navegador abre grande (2/3 de ancho, 85 % de alto) */
            uint32_t bw = cur_w * 2u / 3u, bh = cur_h * 85u / 100u;
            if (bw > 1400u) bw = 1400u;
            if (bw < mw) bw = mw;
            if (bw > cur_w - 32u) bw = cur_w - 32u;
            if (bh > cur_h - 56u) bh = cur_h - 56u;
            if (her_windows[idx].w < bw) her_windows[idx].w = bw;
            if (her_windows[idx].h < bh) her_windows[idx].h = bh;
        }
        if ((app == APP_MONTAJE || app == APP_PRESENTA) && cur_w > 400u && cur_h > 300u) {   /* SOMA_633: Presentaciones tambien */   /* SOMA_624_MONTAJE_APP: abre muy grande (85 % x 88 %): visor y linea de tiempo */
            uint32_t bw = cur_w * 85u / 100u, bh = cur_h * 88u / 100u;
            if (bw > 1640u) bw = 1640u;
            if (bw < mw) bw = mw;
            if (bw > cur_w - 32u) bw = cur_w - 32u;
            if (bh > cur_h - 56u) bh = cur_h - 56u;
            if (her_windows[idx].w < bw) her_windows[idx].w = bw;
            if (her_windows[idx].h < bh) her_windows[idx].h = bh;
        }
        if (app == APP_MINERO && cur_w > 400u && cur_h > 300u) {   /* SOMA_415_MINERO: abre grande, como el navegador (2/3 de ancho, 85 % de alto) */
            uint32_t bw = cur_w * 2u / 3u, bh = cur_h * 85u / 100u;
            if (bw > 1400u) bw = 1400u;
            if (bw < mw) bw = mw;
            if (bw > cur_w - 32u) bw = cur_w - 32u;
            if (bh > cur_h - 56u) bh = cur_h - 56u;
            if (her_windows[idx].w < bw) her_windows[idx].w = bw;
            if (her_windows[idx].h < bh) her_windows[idx].h = bh;
        }
    }

    uint32_t cascade_off = (uint32_t)(idx * 28);
    int corner = (int)app;
    uint32_t base_x = ((corner & 1) == 0 || cur_w <= her_windows[idx].w + 32u) ? 20u : (cur_w - her_windows[idx].w - 20u);
    uint32_t base_y = ((corner & 2) == 0 || cur_h <= her_windows[idx].h + 48u) ? 36u : (cur_h - her_windows[idx].h - 20u);

    if ((corner & 1) == 0) base_x += cascade_off; else base_x = (base_x > cascade_off) ? base_x - cascade_off : 10u;
    if ((corner & 2) == 0) base_y += cascade_off; else base_y = (base_y > cascade_off) ? base_y - cascade_off : 30u;

    if (base_x + her_windows[idx].w > cur_w) base_x = cur_w - her_windows[idx].w - 10u;
    if (base_y + her_windows[idx].h > cur_h) base_y = cur_h - her_windows[idx].h - 10u;

    her_windows[idx].x = base_x;
    her_windows[idx].y = base_y;
    {                                                         /* SOMA_471_HZ_BARRA: la ventana nace en el area util */
        int32_t x = (int32_t)her_windows[idx].x, y = (int32_t)her_windows[idx].y, w = (int32_t)her_windows[idx].w, h = (int32_t)her_windows[idx].h;
        hz_encaja(hz_area_util(cur_w, cur_h), (int32_t)her_app_min_w(app), HER_MIN_H, &x, &y, &w, &h);
        her_windows[idx].x = (uint32_t)x; her_windows[idx].y = (uint32_t)y; her_windows[idx].w = (uint32_t)w; her_windows[idx].h = (uint32_t)h;
    }

    her_win_x = her_windows[idx].x;
    her_win_y = her_windows[idx].y;
    her_win_w = her_windows[idx].w;
    her_win_h = her_windows[idx].h;

    her_active_win_idx = idx;
    current_app = app;
    agent_global_focus = 0;   /* SOMA_285_CHAT: el chat tiene su propio cuadro de texto (el orbe no se queda las teclas) */
    her_win_focus(app, terminal_slot);
    if (terminal_slot && app == APP_TERMINAL_SHELL) term_init_banner(0); /* Historia nueva solo en una instancia nueva. */

    switch (app) {
    case APP_WEB_BROWSER:  browser_init();  break;
    case APP_FILE_MANAGER: if (!her_open_noinit) fm_init(); break;   /* SOMA_214: no escanear /workspace si viene una carpeta */
    case APP_IMAGE_VIEWER: if (!her_open_noinit) imgview_init(); break;   /* SOMA_212: no cargar la de muestra si viene un archivo */
    case APP_NOTEPAD:      notepad_init();  break;
    case APP_AGENT_MEMORY: memview_init();  break;
    case APP_AGENT_CHAT:   chat_init();     break;          /* SOMA_285_CHAT */
    case APP_LAYOUT:       layout_init();   break;          /* PARCHE 084: conserva el documento abierto */
    case APP_PDF:          pdfview_init();  break;          /* PARCHE 088 */
    case APP_SYSMON:       sysmon_init();   break;          /* PARCHE 089 */
    case APP_DISCOS:       discos_gui_init(); break;        /* SOMA_331_DISCOS */
    case APP_NOTICIAS:     noticias_gui_init(); break;      /* SOMA_337_NOTICIAS */
    case APP_AGENTS:       agentes_gui_init(); break;       /* SOMA_338_AGENTES */
    case APP_AGENDA:       agenda_gui_init(); break;        /* SOMA_272_AGENDA */
    case APP_CONTACTOS:    contactos_gui_init(); break;     /* SOMA_357_CONTACTOS */
    case APP_HOJA:         hoja_gui_init(); break;          /* SOMA_359_HOJA_VENTANA */
    case APP_DOCUMENTO:    doc_gui_init(); break;           /* SOMA_368_DOCUMENTOS */
    case APP_SSH:          ssh_app_init(); break;           /* SOMA_370_SSH */
    case APP_VPN:          vpn_app_init(); break;           /* SOMA_371_VPN */
    case APP_MEGADRIVE:    md_app_init(); break;            /* SOMA_372_MEGADRIVE */
    case APP_CALCULADORA:  calc_app_init(); break;          /* SOMA_373_MATEMATICO */
    case APP_MINERO:       minero_gui_init(); break;        /* SOMA_415_MINERO */
    case APP_RED:          red_gui_init(); break;           /* SOMA_437_RED */
    case APP_WIKI:         wiki_gui_init(); break;          /* SOMA_438_WIKIPEDIA */
    case APP_PARTITURA:    partitura_gui_init(); break;     /* SOMA_451_PARTITURAS */
    case APP_COMPRESOR:    arc_gui_init(); break;           /* SOMA_460_COMPRESOR */
    case APP_MONTAJE:      montaje_gui_init(); break;       /* SOMA_624_MONTAJE_APP */
    case APP_PRESENTA:     pres_gui_init(); break;          /* SOMA_633_PRES_VENTANA */
    case APP_DESCARGAS:    gestor_app_init(); break;        /* SOMA_733_GESTOR_DESCARGAS */
    case APP_MODELADO:     m3d_gui_init(); break;           /* SOMA_813_MODELADO_3D */
    case APP_SOMAPC: pc_app_init(); break;   /* SOMA_1203_PC_VENTANA: SOMA PC */
    case APP_SOMAMAC: mac_app_init(); break;   /* SOMA_1224_MAC_VENTANA: SOMA MAC */
    case APP_NEOEST: neo_est_init(); break;   /* SOMA_1411_NEOGEO_ESTUDIO: Crear juegos */
    case APP_OBSERVATORIO: obs_gui_init(); break;   /* SOMA_1065_OBS_APP: el Observatorio */
    case APP_CORREO:       correo_init(); break;            /* SOMA_295_CORREO */
    case APP_RECORDER:     recorder_init(); break;          /* SOMA_177_T480S */
    case APP_CAMERA:       camapp_init(); break;            /* SOMA_178_T480S */
    case APP_CAPTURE:      capapp_init(); break;            /* SOMA_179_T480S */
    case APP_PAINT:        paint_ensure();  break;          /* PARCHE 083: conserva el dibujo al reabrir */
    case APP_CODER_APP:   coder_app_init(); break;
    case APP_MEDIA:       media_init();     break;
    case APP_YOUTUBE:     youtube_init();   break;          /* SOMA_250_YOUTUBE */
    default: break;
    }
}
