/* gui_minimizar.c: apartar (minimizar), traer y cerrar ventanas.
 * SOMA_234_GUI_PARTIDO: NO se compila por separado. Lo incluye src/ui/gui.c en su sitio (una sola unidad de
 * compilacion: comparte el estado del escritorio con gui.c, y el nucleo compilado sale identico). */
/* SOMA_203_INSTANCIAS: X = minimizar (sin perder el estado de usuario). */
static void her_minimize_window(int idx)
{
    if (idx < 0 || idx >= her_num_windows) return;
    if (her_min_count >= HER_MINIMIZED_MAX) {
        her_hint_msg = "Hay demasiadas ventanas apartadas: cierra alguna desde la barra (clic derecho en su ficha)";
        her_hint_until = timer_get_uptime_ms() + 3000u;
        return;
    }
    struct her_win_node v = her_windows[idx];
    if (v.app == APP_TERMINAL_SHELL) her_term_focus(-1);
    if (v.app == APP_YOUTUBE) youtube_close();                /* SOMA_250_YOUTUBE: sin ventana el video se para (se reanuda al volver) */
    her_minimized[her_min_count++] = v;
    for (int j = idx; j < her_num_windows - 1; ++j) her_windows[j] = her_windows[j + 1];
    --her_num_windows;
    if (her_num_windows > 0) {
        struct her_win_node *top = &her_windows[her_num_windows - 1];
        her_active_win_idx = her_num_windows - 1;
        current_app = top->app;
        her_win_x = top->x; her_win_y = top->y; her_win_w = top->w; her_win_h = top->h;
        agent_global_focus = 0;   /* SOMA_285_CHAT */
        her_win_focus(current_app, top->term_slot);
    } else {
        her_active_win_idx = -1; current_app = APP_DESKTOP; agent_global_focus = 1;
        her_term_focus(-1);
    }
}
static void her_restore_minimized(int idx)
{
    if (idx < 0 || idx >= her_min_count) return;
    if (her_num_windows >= HER_MAX_WINDOWS) {                    /* SOMA_805_VENTANAS_DE_SOBRA: antes no volvia, sin decir nada */
        her_hint_msg = "No caben m\303\241s ventanas a la vista: aparta o cierra alguna para traer esta";
        her_hint_until = timer_get_uptime_ms() + 4000u;
        return;
    }
    struct her_win_node v = her_minimized[idx];
    for (int j = idx; j < her_min_count - 1; ++j) her_minimized[j] = her_minimized[j + 1];
    --her_min_count;
    her_term_focus(-1);
    {                                                         /* SOMA_471_HZ_BARRA: vuelve dentro del area util */
        int32_t x = (int32_t)v.x, y = (int32_t)v.y, w = (int32_t)v.w, h = (int32_t)v.h;
        hz_encaja(hz_area_util(fb_get_width(), fb_get_height()), (int32_t)her_app_min_w(v.app), HER_MIN_H, &x, &y, &w, &h);
        v.x = (uint32_t)x; v.y = (uint32_t)y; v.w = (uint32_t)w; v.h = (uint32_t)h;
    }
    her_windows[her_num_windows++] = v;
    her_active_win_idx = her_num_windows - 1;
    current_app = v.app;
    her_win_x = v.x; her_win_y = v.y; her_win_w = v.w; her_win_h = v.h;
    agent_global_focus = 0;   /* SOMA_285_CHAT */
    her_win_focus(v.app, v.term_slot);
}
static void her_kill_minimized(int idx)
{
    if (idx < 0 || idx >= her_min_count) return;
    struct her_win_node dead = her_minimized[idx];
    if (dead.app == APP_TERMINAL_SHELL) her_term_kill(dead.term_slot);
    her_inst_drop(dead.app, dead.term_slot);                  /* SOMA_211_NOTAS / SOMA_212 */
    if (dead.app == APP_CAMERA) camapp_close();
    if (dead.app == APP_YOUTUBE) youtube_close();             /* SOMA_250_YOUTUBE */
    if (dead.app == APP_SOMAPC) pc_app_close();   /* SOMA_1203_PC_VENTANA: SOMA PC */
    if (dead.app == APP_SOMAMAC) mac_app_close();   /* SOMA_1224_MAC_VENTANA: SOMA MAC */
    if (dead.app == APP_NEOEST) neo_est_cierra();   /* SOMA_1411_NEOGEO_ESTUDIO: Crear juegos */
    if (dead.app == APP_OBSERVATORIO) obs_gui_close();   /* SOMA_1065_OBS_APP: el Observatorio */
    if (dead.app == APP_WEB_BROWSER) browser_close();         /* SOMA_527_MEMORIA */
    if (dead.app == APP_SOMA_APP) gui_soma_win_on_close();
    for (int j = idx; j < her_min_count - 1; ++j) her_minimized[j] = her_minimized[j + 1];
    --her_min_count;
}
static int her_find_minimized(enum app_mode app)
{
    for (int i = 0; i < her_min_count; ++i) if (her_minimized[i].app == app) return i;
    return -1;
}

/* SOMA_491_LIMPIEZA: cerrar. Antes la ventana se deshacia en particulas hacia el agujero negro del escritorio clasico; desde el 489
 * esas particulas ya no se dibujaban (solo se calculaban). Ahora se cierra sin mas: lo mismo que veia el usuario. */
static void her_close_window(int win_idx)
{
    if (win_idx < 0 || win_idx >= her_num_windows) return;
    struct her_win_node closing_win = her_windows[win_idx];
    if (closing_win.app == APP_TERMINAL_SHELL) her_term_kill(closing_win.term_slot);
    her_inst_drop(closing_win.app, closing_win.term_slot);   /* SOMA_211_NOTAS / SOMA_212 */
    enum app_mode closing_app = closing_win.app;
    if (closing_app == APP_SOMA_APP) gui_soma_win_on_close(); /*PL12_NOTIFY_CLOSE*/
    if (closing_app == APP_CAMERA) camapp_close();     /* SOMA_178_T480S: apaga la camara */
    if (closing_app == APP_YOUTUBE) youtube_close();   /* SOMA_250_YOUTUBE: corta el video y la descarga al momento */
    if (closing_app == APP_SOMAPC) pc_app_close();   /* SOMA_1203_PC_VENTANA: SOMA PC */
    if (closing_app == APP_SOMAMAC) mac_app_close();   /* SOMA_1224_MAC_VENTANA: SOMA MAC */
    if (closing_app == APP_NEOEST) neo_est_cierra();   /* SOMA_1411_NEOGEO_ESTUDIO: Crear juegos */
    if (closing_app == APP_OBSERVATORIO) obs_gui_close();   /* SOMA_1065_OBS_APP: el Observatorio */
    if (closing_app == APP_WEB_BROWSER) browser_close();   /* SOMA_527_MEMORIA: suelta el motor y la pagina */

    for (int i = win_idx; i < her_num_windows - 1; ++i) her_windows[i] = her_windows[i + 1];
    her_num_windows--;

    if (her_num_windows > 0) {
        her_active_win_idx = her_num_windows - 1;
        current_app = her_windows[her_active_win_idx].app;
        her_win_x = her_windows[her_active_win_idx].x;
        her_win_y = her_windows[her_active_win_idx].y;
        her_win_w = her_windows[her_active_win_idx].w;
        her_win_h = her_windows[her_active_win_idx].h;
        agent_global_focus = 0;   /* SOMA_285_CHAT */
        her_win_focus(current_app, her_windows[her_active_win_idx].term_slot);
    } else {
        her_term_focus(-1);
        her_active_win_idx = -1;
        current_app = APP_DESKTOP;
        agent_global_focus = 1;
    }
    her_dragging = 0;
    her_resizing = 0;
}

/* SOMA_219_AVISO: una ventana apartada con cambios sin guardar (Notas, Paint, Studio) no se cierra al primer intento: se avisa y,
 * si se vuelve a cerrar en los 8 s siguientes, se cierra sin guardar. */
static int her_inst_dirty(enum app_mode app, int slot)
{
    switch (app) { case APP_NOTEPAD: return notepad_inst_dirty(slot); case APP_PAINT: return paint_inst_dirty(slot); case APP_CODER_APP: return ce_inst_dirty(slot);
    /* SOMA_953_A_SALVO: y las que guardan lo suyo en memoria (cualquiera de sus documentos abiertos) */
    case APP_DOCUMENTO: for (int k = 0; k < DOC_ABIERTOS; ++k) if (doc_doc(k) && doc_cambiado(k)) return 1; return 0;
    case APP_HOJA: for (int k = 0; k < HOJA_LIBROS; ++k) if (hoja_libro(k) && hoja_cambiado(k)) return 1; return 0;
    case APP_PRESENTA: return pres_cambiada(); case APP_PARTITURA: return partitura_gui_cambiada(); case APP_MODELADO: return m3d_gui_cambiada();
    case APP_SOMAPC: return pc_app_encendida(); case APP_SOMAMAC: return mac_app_encendida();      /* SOMA_1280_COMO_USUARIO: cerrar la ventana lo apaga de golpe, con lo que hubiera dentro */
    default: return 0; }
}
static int her_es_maquina(enum app_mode app) { return app == APP_SOMAPC || app == APP_SOMAMAC; }
static int her_kill_armed_app = -1, her_kill_armed_slot;
static uint64_t her_kill_armed_until;
static char her_kill_hint[112];
static int her_kill_confirmed(int idx)
{
    enum app_mode app = her_minimized[idx].app; int slot = her_minimized[idx].term_slot;
    if (!her_inst_dirty(app, slot)) return 1;
    uint64_t now = timer_get_uptime_ms();
    if (her_kill_armed_app == (int)app && her_kill_armed_slot == slot && now < her_kill_armed_until) { her_kill_armed_app = -1; return 1; }
    her_kill_armed_app = (int)app; her_kill_armed_slot = slot; her_kill_armed_until = now + 8000u;
    const char *nm = her_inst_name(app, slot);
    int n = 0;
    for (const char *t = (nm && *nm) ? nm : her_app_base_title(app); *t && n < 40; ++t) her_kill_hint[n++] = *t;
    for (const char *t = her_es_maquina(app) ? ": est\303\241 encendido. Vuelve a cerrarla antes de 8 s para apagarlo" : ": cambios sin guardar. Vuelve a cerrarla antes de 8 s para cerrar sin guardar"; *t && n < (int)sizeof her_kill_hint - 1; ++t) her_kill_hint[n++] = *t;
    her_kill_hint[n] = 0;
    her_hint_msg = her_kill_hint; her_hint_until = now + 8000u;
    return 0;
}
/* cerrar una ventana apartada (con el aviso de cambios sin guardar) */
static void her_close_minimized(int idx)
{
    if (idx < 0 || idx >= her_min_count) return;
    if (!her_kill_confirmed(idx)) return;                     /* SOMA_219_AVISO */
    her_kill_minimized(idx);
}

/* Esc en una aplicacion que no lo usa: aparta su ventana (sigue en la barra) */
static void her_aparta_activa(void)
{
    if (her_num_windows <= 0) return;
    if (her_windows[her_num_windows - 1].cajon) { hz_cajon_recoge(); return; }   /* SOMA_507_CAJONES: Esc recoge el cajon */
    her_minimize_window_fx(her_num_windows - 1);
}
