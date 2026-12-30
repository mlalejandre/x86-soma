/* gui_ventanas.c: barra de titulo, marcos, redimension y terminales; lo que el escritorio guarda en /etc/escritorio.conf.
 * SOMA_234_GUI_PARTIDO: NO se compila por separado. Lo incluye src/ui/gui.c en su sitio (una sola unidad de
 * compilacion: comparte el estado del escritorio con gui.c, y el nucleo compilado sale identico). */
/* SOMA_208_ESCRITORIO; SOMA_489_HZ_UNICO; SOMA_491_LIMPIEZA: /etc/escritorio.conf guarda donde va la barra («BARRA arriba|abajo»)
 * y, desde SOMA_501_FONDO, el fondo de pantalla («FONDO aurora», «FONDO /usuario/Imagenes/playa.jpg»).
 * Las lineas del escritorio clasico (posiciones de los iconos, TAMANO, GADGET, ORBE, HORIZONTE, PANEL) se ignoran al leer y
 * desaparecen al guardar. */
extern int hz_agrupar, hz_agrupar_previa;                 /* SOMA_913_CONF_GUARDA (gui_horizonte.c) */
static volatile int hz_conf_pedido;                        /* SOMA_913_CONF_GUARDA: una orden de la consola cambio algo que se guarda */
void gui_escritorio_guarda_pide(void) { hz_conf_pedido = 1; gui_despierta(); }
static void her_desk_save(void)
{
    char b[700]; uint32_t n = 0;                             /* SOMA_772_DOCK: + el dock */
    const char *t = hz_barra_arriba ? "BARRA arriba\n" : "BARRA abajo\n";
    while (*t) b[n++] = *t++;
    t = hz_tema_claro ? "TEMA claro\n" : "TEMA oscuro\n"; while (*t) b[n++] = *t++;   /* SOMA_502_TEMA */
    t = "FONDO "; while (*t) b[n++] = *t++;                   /* SOMA_501_FONDO */
    for (const char *s = hz_fondo_spec; *s && n + 2 < sizeof b; s++) b[n++] = *s;
    b[n++] = '\n';
    n = dock_escribe(b, n, sizeof b);                         /* SOMA_772_DOCK: «DOCK WEB FILES TERM» y «DOCKMODO 1» */
    if (!hz_agrupar && n + 16 < sizeof b) { t = "AGRUPAR off\n"; while (*t) b[n++] = *t++; }            /* SOMA_913_CONF_GUARDA */
    if (!hz_agrupar_previa && n + 20 < sizeof b) { t = "VISTAPREVIA off\n"; while (*t) b[n++] = *t++; }
    if (!hz_tac_desliza && n + 24 < sizeof b) { t = "TACTIL deslizar off\n"; while (*t) b[n++] = *t++; }   /* SOMA_910_TACTIL_DESLIZA */
    if (!hz_barra_auto && n + 16 < sizeof b) { t = "BARRAMODO fija\n"; while (*t) b[n++] = *t++; }   /* SOMA_938_BARRA_ESCONDIDA */
    (void)vfs_write("/etc/escritorio.conf", b, n);
}
static void her_desk_load(void)
{
    char b[1024]; int n = vfs_read("/etc/escritorio.conf", b, sizeof b - 1);
    if (n <= 0) return;
    b[n] = 0;
    for (char *l = b; *l; ) {
        char *e = l; while (*e && *e != '\n') ++e;
        if (l[0] == 'B' && l[1] == 'A' && l[2] == 'R' && l[3] == 'R' && l[4] == 'A' && l[5] == ' ') hz_barra_arriba = l[6] != 'a' || l[7] != 'b';   /* «BARRA arriba|abajo» */
        {   const char *k938 = "BARRAMODO "; int i938 = 0;            /* SOMA_938_BARRA_ESCONDIDA: «BARRAMODO fija|auto» */
            while (k938[i938] && l + i938 < e && l[i938] == k938[i938]) i938++;
            if (!k938[i938] && l + i938 < e) hz_barra_auto = l[i938] != 'f'; }
        if (l[0] == 'T' && l[1] == 'E' && l[2] == 'M' && l[3] == 'A' && l[4] == ' ') hz_tema_claro = l[5] == 'c';   /* SOMA_502_TEMA: «TEMA claro|oscuro» */
        if (l[0] == 'F' && l[1] == 'O' && l[2] == 'N' && l[3] == 'D' && l[4] == 'O' && l[5] == ' ') {   /* SOMA_501_FONDO: «FONDO aurora» o «FONDO /ruta.jpg» */
            uint32_t k = 0; for (char *s = l + 6; s < e && *s != '\r' && k + 1 < sizeof hz_fondo_spec; s++) hz_fondo_spec[k++] = *s;
            hz_fondo_spec[k] = 0;
        }
        dock_lee_linea(l, e);                                     /* SOMA_772_DOCK */
        {   static const char *const k913[2] = { "AGRUPAR o", "VISTAPREVIA o" };   /* SOMA_913_CONF_GUARDA: «AGRUPAR on|off», «VISTAPREVIA on|off» */
            for (int j = 0; j < 2; j++) {
                int i = 0; while (k913[j][i] && l + i < e && l[i] == k913[j][i]) i++;
                if (!k913[j][i] && l + i < e) *(j ? &hz_agrupar_previa : &hz_agrupar) = l[i] == 'n';
            } }
        {   const char *k910 = "TACTIL deslizar o"; int i910 = 0;   /* SOMA_910_TACTIL_DESLIZA: «TACTIL deslizar on|off» */
            while (k910[i910] && l + i910 < e && l[i910] == k910[i910]) i910++;
            if (!k910[i910] && l + i910 < e) hz_tac_desliza = l[i910] == 'n'; }
        if (!*e) break;
        l = e + 1;
    }
}
/* SOMA_489_HZ_UNICO: «Restablecer» del escritorio (Ajustes > Sistema): la barra, arriba. Lo hace el hilo del escritorio. */
void gui_desktop_layout_reset(void) { gui_barra_pon(1); }

/* SOMA_PARCHE_028_UI: icono vectorial de la aplicacion para la barra de titulo (-1 = ninguno) */
static int her_app_vicon(enum app_mode app)
{
    switch (app) {
    case APP_AGENT_CHAT:     return VICON_AGENT;
    case APP_TERMINAL_SHELL: return VICON_TERMINAL;
    case APP_WEB_BROWSER:    return VICON_BROWSER;
    case APP_FILE_MANAGER:   return VICON_FILES;
    case APP_IMAGE_VIEWER:   return VICON_IMAGE;
    case APP_NOTEPAD:        return VICON_NOTES;
    case APP_AGENT_MEMORY:   return VICON_MEMORY;
    case APP_LAYOUT:         return VICON_LAYOUT;
    case APP_AGENTS:         return VICON_AGENTS;
    case APP_PAINT:          return VICON_PAINT;
    default:                 return -1;
    }
}

static uint32_t her_win_border_color(int is_active) { return is_active ? 0xFF3B82B4u : 0xFF2A3446u; }
static int her_in_refresh = 0;                       /* her_refresh_all dibuja el marco de cada ventana por su cuenta */
static struct fb_cguard her_cguards[HER_MAX_WINDOWS];

/* Sombra o halo exterior: se dibuja antes de guardar el fondo de las esquinas */
static void her_draw_window_shadow(struct her_win_node *win, int is_active)
{
    if (!win) return;
    if (is_active) {
        fb_draw_shadow((int32_t)win->x, (int32_t)win->y, (int32_t)win->w, (int32_t)win->h, HER_WIN_R, 22, 8, 0xA0000000u);
        fb_draw_shadow((int32_t)win->x, (int32_t)win->y, (int32_t)win->w, (int32_t)win->h, HER_WIN_R, 14, 0, 0x2638BDF8u);
    } else {
        fb_draw_shadow((int32_t)win->x, (int32_t)win->y, (int32_t)win->w, (int32_t)win->h, HER_WIN_R, 14, 5, 0x80000000u);
    }
}

static void her_draw_one_window_chrome(struct her_win_node *win, int is_active)
{
    if (!win) return;
    int32_t x = (int32_t)win->x, y = (int32_t)win->y, w = (int32_t)win->w, h = (int32_t)win->h;
    uint32_t title_top  = is_active ? 0x00222E44 : 0x00141B2A;
    uint32_t title_bot  = is_active ? 0x001A2334 : 0x00111724;
    uint32_t title_txt  = is_active ? 0x00F1F5F9 : 0x008391A7;
    uint32_t body_bg    = 0x000B1220;

    /* cuerpo y barra de titulo (solo las esquinas superiores quedan a cargo de este dibujo; las inferiores, de la guarda) */
    if (win->cajon) hz_cajon_marco(win, is_active);         /* SOMA_507_CAJONES: el titulo del color de la barra, pegado a ella */
    else {
    fb_fill_rounded_rect(x, y, w, h, HER_WIN_R, body_bg);
    fb_fill_rounded_rect(x, y, w, HER_TITLE_H + HER_WIN_R, HER_WIN_R, title_top);
    fb_fill_rect((uint32_t)x, (uint32_t)(y + HER_TITLE_H), (uint32_t)w, HER_WIN_R, body_bg);
    fb_gradient_v(x + 1, y + HER_WIN_R, w - 2, HER_TITLE_H - HER_WIN_R, title_top, title_bot);
    fb_fill_rect((uint32_t)(x + 1), (uint32_t)(y + HER_TITLE_H - 1), (uint32_t)(w - 2), 1, is_active ? 0x000F1624 : 0x000C111C);
    fb_stroke_rrect_aa(x, y, w, h, HER_WIN_R, her_win_border_color(is_active));
    }

    const char *title = "SOMA";
    switch (win->app) {
        case APP_AGENT_CHAT:     title = "Agente SOMA"; break;
        case APP_TERMINAL_SHELL: title = "Terminal"; break;
        case APP_WEB_BROWSER:    title = "Navegador"; break;
        case APP_NOTEPAD: case APP_IMAGE_VIEWER: case APP_CODER_APP: case APP_PAINT: case APP_FILE_MANAGER: case APP_PDF: {                /* SOMA_211_NOTAS / SOMA_212: el archivo de esa ventana */
            static char nt[80]; const char *fn = her_inst_name(win->app, win->term_slot); uint32_t q = 0;
            const char *a = her_app_base_title(win->app); while (*a && q < sizeof nt - 1) nt[q++] = *a++;
            if (fn[0]) { a = "  -  "; while (*a && q < sizeof nt - 1) nt[q++] = *a++; a = fn; while (*a && q < sizeof nt - 1) nt[q++] = *a++; }
            nt[q] = 0; title = nt; break; }
        case APP_AGENT_MEMORY:   title = "Memoria"; break;
        case APP_LAYOUT:         title = "Maquetador"; break;
        case APP_AGENTS:         title = "Agentes"; break;
        case APP_MEDIA:          title = "SOMA Media"; break;
        case APP_YOUTUBE:        title = "YouTube"; break;                    /* SOMA_250_YOUTUBE */
        case APP_SETTINGS:       title = "Ajustes"; break;
        case APP_SYSMON:         title = "Monitor del sistema"; break;
        case APP_DISCOS:         title = "Discos"; break;          /* SOMA_331_DISCOS */
        case APP_NOTICIAS:       title = "Noticias"; break;        /* SOMA_337_NOTICIAS */
        case APP_CONTACTOS:      title = "Contactos"; break;       /* SOMA_357_CONTACTOS */
        case APP_HOJA:           title = "Hoja de c\303\241lculo"; break;   /* SOMA_359_HOJA_VENTANA */
        case APP_DOCUMENTO:      title = "Procesador de textos"; break;   /* SOMA_368_DOCUMENTOS */
        case APP_SSH:            title = "SSH"; break;                    /* SOMA_370_SSH */
        case APP_VPN:            title = "VPN"; break;                    /* SOMA_371_VPN */
        case APP_CALCULADORA:    title = "Calculadora"; break;            /* SOMA_373_MATEMATICO */
        case APP_MINERO:         title = "El Minero"; break;              /* SOMA_415_MINERO */
        case APP_MEGADRIVE:      title = "Consolas"; break;               /* SOMA_372_MEGADRIVE (SOMA_378: varias consolas) */
        case APP_RED:            title = "Red local"; break;        /* SOMA_437_RED */
        case APP_WIKI:           title = "Wikipedia"; break;        /* SOMA_438_WIKIPEDIA */
        case APP_PARTITURA:      title = "Partituras"; break;       /* SOMA_451_PARTITURAS */
        case APP_COMPRESOR:      title = "Compresor"; break;        /* SOMA_460_COMPRESOR */
        case APP_MONTAJE:        title = "Montaje"; break;          /* SOMA_624_MONTAJE_APP */
        case APP_PRESENTA:       title = "Presentaciones"; break;   /* SOMA_633_PRES_VENTANA */
        case APP_DESCARGAS:      title = "Descargas"; break;        /* SOMA_733_GESTOR_DESCARGAS */
        case APP_MODELADO:       title = "Modelado 3D"; break;      /* SOMA_813_MODELADO_3D */
        case APP_SOMAPC:         title = "SOMA PC"; break;   /* SOMA_1203_PC_VENTANA: SOMA PC */
        case APP_SOMAMAC:        title = "SOMA MAC"; break;   /* SOMA_1224_MAC_VENTANA: SOMA MAC */
        case APP_NEOEST:         title = "Crear juegos"; break;   /* SOMA_1411_NEOGEO_ESTUDIO: Crear juegos */
        case APP_OBSERVATORIO:   title = "Observatorio"; break;   /* SOMA_1065_OBS_APP: el Observatorio */
        case APP_AGENDA:         title = "Calendario"; break;                /* SOMA_272_AGENDA */
        case APP_CORREO:         title = "Correo"; break;                    /* SOMA_295_CORREO */
        case APP_RECORDER:       title = "Grabadora"; break;
        case APP_CAMERA:         title = "C\303\241mara"; break;                     /* SOMA_178_T480S */
        case APP_CAPTURE:        title = "Captura"; break;                    /* SOMA_179_T480S */
        case APP_SOMA_APP:       title = gui_soma_win_get_title(); break; /*PL12_CHROME_TITLE*/
        default: break;
    }
    if (is_active && her_num_windows > 0 && win == &her_windows[her_num_windows - 1]) acc_titulo_activo(title);   /* SOMA_601: el lector dice la ventana nueva */
    int32_t tx0 = x + 12;
    int vi = her_app_vicon(win->app);
    if (hz_icono_app(win->app, x + 18, y + HER_TITLE_H / 2, 16, is_active ? 256u : 150u)) tx0 = x + 33;   /* SOMA_480_HZ_PULIDO: el icono de la aplicacion */
    else if (vi >= 0) { vicon_draw(vi, x + 10, y + (HER_TITLE_H - 16) / 2, 16, is_active ? 0x0038BDF8 : 0x0055657C); tx0 = x + 33; }
    if (hz_pestanas_dibuja(win, is_active)) { hz_botones_titulo(win, is_active); return; }   /* SOMA_477_HZ_PILAS: una pila: pestanas */
    fb_set_clip(x + 4, y, (w > 110 ? w - 110 : 1), HER_TITLE_H);   /* SOMA_473_HZ_VENTANAS: sitio para tres botones */
    if (wf_init()) {
        uint32_t n = 0; while (title && title[n]) n++;
        wf_draw(tx0, y + (HER_TITLE_H - 13) / 2 + wf_ascent(13) - 1, title, n, 13, title_txt, 0, 255);
    } else {
        font_draw_string((uint32_t)tx0, (uint32_t)(y + 9), title, title_txt, 1);
    }
    fb_reset_clip();

    { hz_botones_titulo(win, is_active); return; }   /* SOMA_473_HZ_VENTANAS: apartar, maximizar y cerrar, con nombre */
    /* boton de cierre (misma zona activa de siempre: 24 px a la derecha) */
    {
        int32_t cx16 = (x + w - 16) * 16, cy16 = (y + HER_TITLE_H / 2) * 16;
        fb_fill_rrect_aa(x + w - 26, y + HER_TITLE_H / 2 - 10, 20, 20, 10, is_active ? 0xFFE5484Du : 0xFF2A3446u);
        uint32_t xc = is_active ? 0xFFFFFFFFu : 0xFF7C8AA0u;
        fb_line_aa(cx16 - 56, cy16 - 56, cx16 + 56, cy16 + 56, 24, xc);
        fb_line_aa(cx16 - 56, cy16 + 56, cx16 + 56, cy16 - 56, 24, xc);
    }
}

static void her_draw_window_chrome(uint32_t cur_w, uint32_t cur_h)
{
    (void)cur_w; (void)cur_h;
    if (her_in_refresh) return;
    for (int i = 0; i < her_num_windows; ++i) {
        her_draw_window_shadow(&her_windows[i], (i == her_num_windows - 1));
        her_draw_one_window_chrome(&her_windows[i], (i == her_num_windows - 1));
    }
}

/* PARCHE 085: puntero de redimension segun el borde (1 izq, 2 der, 4 arriba, 8 abajo) */
static int her_resize_cursor(int edge)
{
    if (!edge) return -1;
    int h = edge & 3, v = edge & 12;
    if (h && v) return ((edge & 1) && (edge & 4)) || ((edge & 2) && (edge & 8)) ? CURSOR_RESIZE_NWSE : CURSOR_RESIZE_NESW;
    return h ? CURSOR_RESIZE_H : CURSOR_RESIZE_V;
}
static int her_is_resize_cursor(int c) { return c == CURSOR_CROSSHAIR || c == CURSOR_RESIZE_H || c == CURSOR_RESIZE_V || c == CURSOR_RESIZE_NWSE || c == CURSOR_RESIZE_NESW; }

static int her_win_hit_target(struct her_win_node *win, int32_t mx, int32_t my, int *out_edge)
{
    *out_edge = 0;
    if (!win) return 0;
    const int32_t OUT = 8, IN = 5, CORNER = 14;
    int32_t x = (int32_t)win->x, y = (int32_t)win->y;
    int32_t w = (int32_t)win->w, h = (int32_t)win->h;

    if (mx < x - OUT || mx > x + w + OUT || my < y - OUT || my > y + h + OUT)
        return 0;
    if (win->max && (mx < x || mx >= x + w || my < y || my >= y + h)) return 0;   /* SOMA_1252_BARRAS */

    if (win->cajon && my >= y + 2 && my <= y + HER_TITLE_H - 2) { }   /* SOMA_568_BARRA_CAJONES: sin botones: el titulo solo se arrastra (y lo despega) */
    else if (my >= y + 2 && my <= y + HER_TITLE_H - 2 && w > 120) {   /* SOMA_473_HZ_VENTANAS: 3 apartar, 5 maximizar, 6 cerrar */
        if (mx >= x + w - 32 && mx <= x + w - 4) return 6;
        if (mx >= x + w - 62 && mx < x + w - 32) return 5;
        if (mx >= x + w - 92 && mx < x + w - 62) return 3;
    } else
    /* Boton cerrar */
    if (mx >= x + w - 28 && mx <= x + w - 4 && my >= y + 2 && my <= y + HER_TITLE_H - 2)
        return 3;

    /* SOMA_1252_BARRAS: una maximizada no tiene bordes de los que tirar. Antes, al llevar el raton hasta el borde de la pantalla para
     * coger una barra de desplazamiento, se cogia el marco: la ventana dejaba de estar maximizada y no se movia nada */
    if (win->max) return my < y + HER_TITLE_H ? 1 : 4;

    /* Tirador de esquina inferior derecha */
    if (mx >= x + w - 18 && my >= y + h - 18) { *out_edge = 2 | 8; return 2; }

    int edge = 0;
    if (mx <= x + IN)     edge |= 1;
    if (mx >= x + w - IN) edge |= 2;
    if (my <= y + IN)     edge |= 4;
    if (my >= y + h - IN) edge |= 8;
    /* Esquinas: zona ampliada para poder redimensionar en diagonal */
    if (edge & 3)  { if (my <= y + CORNER) edge |= 4; else if (my >= y + h - CORNER) edge |= 8; }
    if (edge & 12) { if (mx <= x + CORNER) edge |= 1; else if (mx >= x + w - CORNER) edge |= 2; }
    if (edge) { *out_edge = edge; return 2; }

    if (my >= y && my < y + HER_TITLE_H) return 1;
    return 4;
}

static void her_win_apply_motion(int32_t mx, int32_t my, uint32_t cur_w, uint32_t cur_h)
{
    struct her_win_node *win = (her_num_windows > 0) ? &her_windows[her_num_windows - 1] : 0;
    if (!win) return;
    int32_t max_w = (int32_t)cur_w - 20;
    int32_t max_h = (int32_t)cur_h - 20;
    int32_t min_w = (int32_t)her_app_min_w(win->app);
    int32_t min_h = (cur_h < 650u) ? HER_MIN_H : 260;
    if (min_w > max_w) min_w = max_w;
    if (min_h > max_h) min_h = max_h;

    if (her_dragging) {
        int32_t nx = mx - her_drag_ox;
        int32_t ny = my - her_drag_oy;
        if (nx < 0) nx = 0;
        if (ny < 0) ny = 0;
        if (nx + (int32_t)win->w > (int32_t)cur_w) nx = (int32_t)cur_w - (int32_t)win->w;
        if (ny + (int32_t)win->h > (int32_t)cur_h) ny = (int32_t)cur_h - (int32_t)win->h;
        {   struct hz_rect da = hz_area_util(cur_w, cur_h);       /* SOMA_471_HZ_BARRA; SOMA_489_HZ_UNICO: la barra, arriba o abajo */
            if (ny + (int32_t)win->h > da.y + da.h) ny = da.y + da.h - (int32_t)win->h;
            if (nx < 0) nx = 0;
            if (ny < da.y) ny = da.y; }
        win->x = (uint32_t)nx;
        win->y = (uint32_t)ny;
        her_win_x = win->x; her_win_y = win->y;
    } else if (her_resizing) {
        int32_t dx = mx - her_resize_start_mx;
        int32_t dy = my - her_resize_start_my;
        int32_t new_x = her_resize_start_x;
        int32_t new_y = her_resize_start_y;
        int32_t new_w = her_resize_start_w;
        int32_t new_h = her_resize_start_h;

        /* Borde derecho */
        if (her_resize_edge & 2) {
            new_w = her_resize_start_w + dx;
            if (new_w < min_w) new_w = min_w;
            if (new_x + new_w > (int32_t)cur_w) new_w = (int32_t)cur_w - new_x;
        }
        /* Borde izquierdo */
        if (her_resize_edge & 1) {
            new_w = her_resize_start_w - dx;
            new_x = her_resize_start_x + dx;
            if (new_w < min_w) {
                new_x = her_resize_start_x + (her_resize_start_w - min_w);
                new_w = min_w;
            }
            if (new_x < 0) {
                new_w += new_x;
                new_x = 0;
            }
        }
        /* Borde inferior */
        if (her_resize_edge & 8) {
            new_h = her_resize_start_h + dy;
            if (new_h < min_h) new_h = min_h;
            if (new_y + new_h > (int32_t)cur_h) new_h = (int32_t)cur_h - new_y;
            { struct hz_rect ra = hz_area_util(cur_w, cur_h); if (new_y + new_h > ra.y + ra.h) new_h = ra.y + ra.h - new_y; }   /* SOMA_471_HZ_BARRA; SOMA_489_HZ_UNICO */
        }
        /* Borde superior */
        if (her_resize_edge & 4) {
            new_h = her_resize_start_h - dy;
            new_y = her_resize_start_y + dy;
            if (new_h < min_h) {
                new_y = her_resize_start_y + (her_resize_start_h - min_h);
                new_h = min_h;
            }
            {   int32_t ry0 = hz_area_util(cur_w, cur_h).y;         /* SOMA_489_HZ_UNICO: no por encima de la barra de arriba */
                if (new_y < ry0) { new_h += new_y - ry0; new_y = ry0; } }
        }

        if (new_w < min_w) new_w = min_w;
        if (new_h < min_h) new_h = min_h;
        if (new_w > max_w) new_w = max_w;
        if (new_h > max_h) new_h = max_h;

        win->x = (uint32_t)new_x;
        win->y = (uint32_t)new_y;
        win->w = (uint32_t)new_w;
        win->h = (uint32_t)new_h;

        her_win_x = win->x; her_win_y = win->y;
        her_win_w = win->w; her_win_h = win->h;
    }
}

static char     cur_cmd[256];
static uint32_t cur_cmd_len = 0;
static uint32_t cur_cursor_pos = 0;
static volatile int her_anim_alive = 0;

static void render_desktop(void);
/* SOMA_518_DIAGNOSTICO: her_refresh_all() es una macro (abajo) */
static void her_refresh_all_en(const char *f, int l);           /* SOMA_518_DIAGNOSTICO: cada llamada dice de donde viene */
#define her_refresh_all() her_refresh_all_en(__FILE__, __LINE__)
static void her_anim_start(void);
static void her_anim_stop(void);

#define HER_SYNC_WIN() do {                                              \
        win_x = HER_CLI_X(her_win_x);                                    \
        win_y = HER_CLI_Y(her_win_y);                                    \
        win_w = HER_CLI_W(her_win_w);                                    \
        win_h = HER_CLI_H(her_win_h);                                    \
        g_live_win_x = win_x; g_live_win_y = win_y;                      \
        g_live_win_w = win_w; g_live_win_h = win_h;                      \
    } while (0)

static void log_add_raw(struct gui_chat_line *lines, int *count, const char *msg, uint32_t color) {
    ensure_agent_log();
    if (!lines) lines = agent_log;
    if (!lines) return;
    if (*count >= GUI_MAX_LOG_LINES) {      /* SOMA_598: lleno: fuera la cuarta parte mas vieja de una vez (no una linea cada vez) */
        const int q = GUI_MAX_LOG_LINES / 4;
        for (int i = 0; i < GUI_MAX_LOG_LINES - q; ++i) lines[i] = lines[i + q];
        *count = GUI_MAX_LOG_LINES - q;
    }
    uint32_t p = 0; while (*msg && p < GUI_LINE_MAX_LEN-1) lines[*count].text[p++] = *msg++;
    lines[*count].text[p] = '\0'; lines[*count].color = color; (*count)++;
}

static void log_add(struct gui_chat_line *lines, int *count, const char *prefix, const char *msg, uint32_t color, uint32_t max_chars) {
    if (max_chars == 0 || max_chars > GUI_LINE_MAX_LEN - 4) max_chars = GUI_LINE_MAX_LEN - 4;
    char line_buf[GUI_LINE_MAX_LEN]; uint32_t lp = 0;
    if (prefix) while (*prefix && lp < max_chars-1) line_buf[lp++] = *prefix++;
    while (*msg) {
        if (*msg == '\n' || *msg == '\r') { line_buf[lp] = '\0'; log_add_raw(lines, count, line_buf, color); lp = 0; line_buf[lp++]=' '; line_buf[lp++]=' '; msg++; continue; }
        line_buf[lp++] = *msg++;
        if (lp >= max_chars - 2) { line_buf[lp] = '\0'; log_add_raw(lines, count, line_buf, color); lp = 0; line_buf[lp++]=' '; line_buf[lp++]=' '; }
    }
    if (lp > 2 || (prefix && lp > 0)) { line_buf[lp] = '\0'; log_add_raw(lines, count, line_buf, color); }
}

/* SOMA_PARCHE_024_TERM: el emulador de terminal vive en src/apps/term_ui.c (historial de 1000 lineas, barra de
 * desplazamiento, seleccion, portapapeles, menu y zoom). Aqui solo queda el historial de ordenes y el pegamento. */
#define TERM_HIST 64                                       /* SOMA_647_TERMINAL: antes 16 ordenes */
static char term_hist[TERM_HIST][256];
static int  term_hist_count = 0, term_hist_idx = -1;

/* SOMA_203_INSTANCIAS: edicion e historial por terminal, nunca compartidos. */
struct her_terminal_session {
    int used;
    char cmd[256];
    uint32_t len, cursor;
    char history[TERM_HIST][256];
    int hist_count, hist_idx;
    char cwd[256];                                         /* SOMA_647_TERMINAL: la carpeta actual de esta terminal */
};
static struct her_terminal_session her_term_sessions[16];
static int her_term_live = -1;
static int her_tbg_slot;

/* SOMA_647_TERMINAL: el indicador lleva la carpeta actual: "soma ~/Documentos> " (se pone al abrir la terminal y tras cada orden) */
static char g_term_ind[200];
static const char *term_indicador(void)
{
    char c[160]; tc_ruta_corta(shell_cwd_get(), c, sizeof c);
    uint32_t p = 0; g_term_ind[0] = 0;
    soma_str_put(g_term_ind, sizeof g_term_ind, &p, "\033[1;36msoma");
    if (c[0]) { soma_str_put(g_term_ind, sizeof g_term_ind, &p, " \033[1;34m"); soma_str_put(g_term_ind, sizeof g_term_ind, &p, c); }
    soma_str_put(g_term_ind, sizeof g_term_ind, &p, "\033[1;32m>\033[0m ");
    term_set_prompt(her_term_live > 0 ? her_term_live : 0, g_term_ind);
    term_set_carpeta(c);                                          /* SOMA_648_AYUDA: y en el titulo */
    return g_term_ind;
}

#include "agent_ruta.h"                                    /* SOMA_647_TERMINAL: ar_frase_tras_orden */
#include "ayuda_core.h"                                    /* SOMA_648_AYUDA */
/* SOMA_647_TERMINAL: la primera palabra es claramente una orden mal escrita: se dice y la linea corregida queda escrita para
 * aceptarla con Intro (o cambiarla). 1 = era eso. */
static int term_errata(const char *linea)
{
    static const char *nombres[400]; const char *mejor = 0;
    char w0[40]; uint32_t k = 0; while (linea[k] && linea[k] != ' ' && k + 1 < sizeof w0) { w0[k] = linea[k]; k++; } w0[k] = 0;
    {   /* solo en lineas con pinta de orden: dos palabras como mucho y la segunda no es un articulo ("lista los archivos..." es una frase) */
        int pal = 0, en = 0; for (const char *z = linea; *z; z++) { int l = *z != ' '; if (l && !en) pal++; en = l; }
        if (pal > 2 || (pal == 2 && ar_frase_tras_orden(linea))) return 0;
        const char *r = linea + k; while (*r == ' ') r++;
        static const char *const det[] = { "el", "la", "los", "las", "un", "una", "mi", "mis", "a", "de", "que", 0 };
        for (int i = 0; det[i] && *r; i++) { uint32_t j = 0; while (det[i][j] && r[j] == det[i][j]) j++; if (!det[i][j] && (!r[j] || r[j] == ' ')) return 0; }
    }
    int nn = shell_autocomplete("", 0, nombres, 400);
    if (!tc_errata_clara(w0, nombres, nn, &mejor)) return 0;
    static char m[300]; uint32_t q = 0;
    soma_str_put(m, sizeof m, &q, "No existe la orden \033[1;37m"); soma_str_put(m, sizeof m, &q, w0);
    soma_str_put(m, sizeof m, &q, "\033[0m: \302\277quer\303\255as decir \033[1;33m"); soma_str_put(m, sizeof m, &q, mejor);
    soma_str_put(m, sizeof m, &q, "\033[0m?");
    term_print(m);
    char sg[256]; uint32_t o = 0; sg[0] = 0;                         /* SOMA_648_AYUDA: como sugerencia (Intro o Tab), no escrita */
    soma_str_put(sg, sizeof sg, &o, mejor); soma_str_put(sg, sizeof sg, &o, linea + k);
    term_set_sugerencia(sg, 1);
    return 1;
}

/* SOMA_648_AYUDA: una pregunta de como se hace algo va a la ayuda (orden ayuda), en segundo plano porque puede preguntar al modelo.
 * Al terminar, la orden propuesta queda escrita en la linea (gui.c, tbg_state == 2). 1 = era eso. */
static int tbg_start(const char *cmd);
/* SOMA_655_ERRORES: "?" (o "por que", "que ha pasado") tras un error: SOMA lo explica y propone la orden corregida */
extern int ayuda_hay_error(void);
extern void ayuda_anota_error(const char *orden, const char *salida);
static int term_explica_error(const char *linea)
{
    if (!ay_pide_explicacion(linea) || !ayuda_hay_error()) return 0;
    if (tbg_start("ayuda --error") != 0) { term_print("Espera: la orden anterior sigue en marcha."); return 1; }
    her_tbg_slot = her_term_live;
    term_print("\033[1;30mMiro qu\303\251 ha pasado...\033[0m");
    return 1;
}
static int term_pregunta_ayuda(const char *linea)
{
    static char pq[512], orden[600];
    {   /* SOMA_662_EXPLICA: "explica <orden ...>" tambien (si lo que sigue es una orden) */
        const char *a = linea; while (*a == ' ') a++;
        static const char *const P[] = { "explica ", "explicame ", "que hace ", 0 };
        for (int i = 0; P[i]; i++) {
            int k = 0; while (P[i][k] && a[k] == P[i][k]) k++;
            if (P[i][k]) continue;
            const char *r = a + k; while (*r == ' ') r++;
            char w[32]; int j = 0; while (r[j] && r[j] != ' ' && j < 31) { w[j] = r[j]; j++; } w[j] = 0;
            if (r[j] == ' ' && shell_command_info(w, 0, 0)) {
                uint32_t p = 0; orden[0] = 0;
                soma_str_put(orden, sizeof orden, &p, "ayuda "); soma_str_put(orden, sizeof orden, &p, r);
                if (tbg_start(orden) != 0) { term_print("Espera: la orden anterior sigue en marcha."); return 1; }
                her_tbg_slot = her_term_live;
                term_print("\033[1;30mMiro qu\303\251 har\303\255a (sin hacerlo)...\033[0m");
                return 1;
            }
        }
    }
    if (!ay_es_pregunta(linea, pq, sizeof pq) || ar_pantalla(linea)) return 0;
    uint32_t p = 0; orden[0] = 0;
    soma_str_put(orden, sizeof orden, &p, "ayuda "); soma_str_put(orden, sizeof orden, &p, pq);
    if (tbg_start(orden) != 0) { term_print("Espera: la orden anterior sigue en marcha."); return 1; }
    her_tbg_slot = her_term_live;
    {   char w[32]; int j = 0; while (pq[j] && pq[j] != ' ' && j < 31) { w[j] = pq[j]; j++; } w[j] = 0;   /* SOMA_662_EXPLICA */
        term_print(pq[j] == ' ' && shell_command_info(w, 0, 0) ? "\033[1;30mMiro qu\303\251 har\303\255a (sin hacerlo)...\033[0m" : "\033[1;30mBusco la orden para eso...\033[0m"); }
    return 1;
}

/* SOMA_651_HISTORIAL: el historial de la Terminal se guarda en /etc/terminal_historial.txt (sin las ordenes con claves) y se
 * comparte entre terminales y reinicios; mientras se escribe, la orden mas reciente que empieza igual aparece atenuada (Tab o la
 * flecha derecha la escriben); Ctrl+R busca hacia atras. */
#define TERM_HIST_ARCH "/etc/terminal_historial.txt"
static char th_tmp[TERM_HIST][256]; static char th_txt[TERM_HIST * 257 + 8];
static int term_hist_carga_en(char (*h)[256])
{
    int r = vfs_read(TERM_HIST_ARCH, th_txt, sizeof th_txt - 1);
    if (r <= 0) return 0;
    th_txt[r] = 0;
    return tc_hist_carga(th_txt, h, TERM_HIST);
}
static void term_hist_anota(const char *orden)
{
    if (!orden || !orden[0] || tc_hist_secreta(orden)) return;
    int n = term_hist_carga_en(th_tmp);
    int igual = n > 0; for (uint32_t k = 0; igual && k < 256; k++) { if (th_tmp[n - 1][k] != orden[k]) igual = 0; if (!orden[k]) break; }
    if (igual) return;
    if (n >= TERM_HIST) { memmove(th_tmp[0], th_tmp[1], (size_t)(TERM_HIST - 1) * 256); n = TERM_HIST - 1; }
    uint32_t k = 0; while (orden[k] && k < 255) { th_tmp[n][k] = orden[k]; k++; } th_tmp[n][k] = 0; n++;
    uint32_t L = tc_hist_texto((const char (*)[256])th_tmp, n, th_txt, sizeof th_txt);
    (void)vfs_write(TERM_HIST_ARCH, th_txt, L);
}
static const char *term_hist_cola(const char *linea) { return tc_hist_cola((const char (*)[256])term_hist, term_hist_count, linea); }
/* SOMA_654_COLOR: la linea en color y el uso de la orden mientras se escribe */
extern int shell_command_info(const char *name, uint32_t *flags_out, const char **help_out);
extern const char *shell_command_uso(const char *name);
extern int shell_es_alias(const char *nombre);
static int term_tipo_palabra(const char *w)
{
    if (shell_command_info(w, 0, 0) || shell_es_alias(w)) return 1;     /* SOMA_657_ALIAS: los alias tambien en verde */
    static const char *m[4]; uint32_t n = 0; while (w[n]) n++;
    return shell_autocomplete(w, n, m, 4) > 0 ? 2 : 0;
}
static uint32_t term_colorea(const char *cmd, uint32_t len, char *out, uint32_t cap) { return tc_colorea(cmd, len, term_tipo_palabra, out, cap); }
static const char *term_pista(const char *linea)
{
    const char *a = linea; while (*a == ' ') a++;
    char w[48]; uint32_t k = 0; while (a[k] && a[k] != ' ' && k + 1 < sizeof w) { w[k] = a[k]; k++; } w[k] = 0;
    const char *r = a + k;
    if (*r != ' ' || r[1]) return 0;                                  /* solo justo tras "orden " */
    const char *ayuda = 0;
    if (!shell_command_info(w, 0, &ayuda)) return 0;
    static char t[160]; const char *u = tc_pista_uso(w, shell_command_uso(w), ayuda);
    if (!u) return 0;
    uint32_t i = 0;
    while (u[i] && i < 70 && !(u[i] == ' ' && u[i + 1] == ' ') && !(u[i] == ' ' && u[i + 1] == '(')) { t[i] = u[i]; i++; }   /* sin los ejemplos */
    t[i] = 0;
    if (u[i] && i >= 70) { t[i - 3] = '.'; t[i - 2] = '.'; t[i - 1] = '.'; }
    return t;
}
/* SOMA_658_MENU: la descripcion corta de una opcion del menu (las ordenes; los archivos no llevan) */
static const char *term_menu_desc(const char *op)
{
    const char *h = 0; uint32_t fl = 0;
    if (!shell_command_info(op, &fl, &h) || !h) return 0;
    static char t[64]; uint32_t k = 0;
    while (h[k] && h[k] != ':' && h[k] != '(' && k < 56) { t[k] = h[k]; k++; }
    while (k && t[k - 1] == ' ') k--;
    if (h[k] && h[k] != ':' && h[k] != '(') { t[k++] = '.'; t[k++] = '.'; t[k++] = '.'; }
    t[k] = 0;
    return t;
}
/* SOMA_661_CLIC: doble clic en la salida de la Terminal sobre un archivo, una carpeta o un enlace: se abre.
 * Carpeta: entra (cd) y la lista, como si se hubiera escrito. Archivo: con su aplicacion. Enlace: en el Navegador. */
static void term_orden_visible(const char *cmd)
{
    static char eco[300], cap[16384], sal[2048]; uint32_t p = 0;
    soma_str_put(eco, sizeof eco, &p, g_term_ind[0] ? g_term_ind : term_indicador()); soma_str_put(eco, sizeof eco, &p, cmd);
    term_print(eco); term_pagina_marca();
    console_capture_begin(cap, sizeof cap, "");
    sal[0] = 0; (void)dispatch_command_usuario(cmd, sal, sizeof sal);
    uint32_t n = console_capture_end(); cap[n < sizeof cap ? n : sizeof cap - 1] = 0;
    const char *show = n ? cap : sal;
    for (const char *z = show; *z; ) {
        char l[220]; uint32_t k = 0;
        while (*z && *z != '\n' && k + 1 < sizeof l) { if (*z != '\r') l[k++] = *z; z++; }
        l[k] = 0; if (*z == '\n') z++;
        if (k) term_print(l);
    }
    term_bloque_fin(0, 0);
    (void)term_indicador();
}
#include "unidades.h"
void gui_open_compresor(const char *ruta);
void gui_open_coder_file(const char *path);
static int ext_es(const char *x, const char *s) { while (*x && *x == *s) { x++; s++; } return !*x && !*s; }
/* SOMA_668_SINONIMOS: abre un archivo con su aplicacion (o un enlace en el Navegador); lo usan el doble clic (661) y la orden abrir */
int gui_abre_archivo(const char *ruta);
int gui_abre_archivo(const char *ruta)
{
    if ((ruta[0] == 'h' && ruta[1] == 't' && ruta[2] == 't' && ruta[3] == 'p') || (ruta[0] == 'w' && ruta[1] == 'w' && ruta[2] == 'w' && ruta[3] == '.')) { gui_open_browser(ruta); return 1; }
    const char *e = ruta; for (const char *z = ruta; *z; z++) if (*z == '.') e = z + 1;
    char x[8]; uint32_t j = 0; while (e[j] && j + 1 < sizeof x) { x[j] = (char)((e[j] >= 'A' && e[j] <= 'Z') ? e[j] + 32 : e[j]); j++; } x[j] = 0;
#define EXT(s) (x[0] && ext_es(x, s))
    if (EXT("png") || EXT("jpg") || EXT("jpeg") || EXT("gif") || EXT("bmp") || EXT("webp")) gui_open_imgview(ruta);
    else if (EXT("pdf")) gui_open_pdf(ruta);
    else if (EXT("xlsx") || EXT("ods") || EXT("csv")) gui_open_hoja(ruta);
    else if (EXT("docx") || EXT("odt") || EXT("md")) gui_open_documento(ruta);
    else if (EXT("zip") || EXT("rar") || EXT("7z") || EXT("tar") || EXT("gz") || EXT("tgz") || EXT("xz") || EXT("bz2")) gui_open_compresor(ruta);
    else if (EXT("wav") || EXT("avi") || EXT("mp4") || EXT("mp3")) gui_open_media(ruta);
    else if (EXT("py") || EXT("c") || EXT("js") || EXT("soma") || EXT("html") || EXT("css") || EXT("h")) gui_open_coder_file(ruta);
    else if (EXT("s3d") || EXT("obj") || EXT("stl")) gui_open_modelado(ruta);   /* SOMA_813_MODELADO_3D */
    else gui_open_notepad(ruta);
#undef EXT
    return 1;
}
static int term_abre_palabra(const char *pal)
{
    char w[300]; uint32_t k = 0;
    while (*pal == '"' || *pal == '\'' || *pal == '(' || *pal == '<') pal++;
    while (pal[k] && pal[k] != '\n' && k + 1 < sizeof w) { w[k] = pal[k]; k++; }
    while (k && (w[k - 1] == ',' || w[k - 1] == ';' || w[k - 1] == ')' || w[k - 1] == '"' || w[k - 1] == '\'' || w[k - 1] == '>' || w[k - 1] == ':' || (w[k - 1] == '.' && k > 1 && w[k - 2] != '.'))) k--;
    w[k] = 0;
    if (k < 2) return 0;
    if ((w[0] == 'h' && w[1] == 't' && w[2] == 't' && w[3] == 'p' && (w[4] == ':' || (w[4] == 's' && w[5] == ':'))) || (w[0] == 'w' && w[1] == 'w' && w[2] == 'w' && w[3] == '.')) {
        gui_open_browser(w); return 1;
    }
    int carpeta = w[k - 1] == '/'; if (carpeta && k > 1) w[--k] = 0;
    char ruta[600]; uint64_t t = 0; int dir = 0;
    tc_ruta(shell_cwd_get(), w, ruta, sizeof ruta);
    if (unid_tam(ruta, &t, &dir) != 0 && vfs_size(ruta) < 0) {           /* no esta aqui: en Mi unidad, por su nombre */
        struct al_trabajo tr; char otros[200]; int ok = -1;
        if (w[0] != '/' && arch_trabajo_pide(&tr) == 0) { ok = al_busca(arch_lee_carpeta, 0, &tr, "/usuario", w, carpeta ? 2 : 0, ruta, sizeof ruta, otros, sizeof otros); arch_trabajo_suelta(&tr); }
        if (ok != 0) return 0;
        if (unid_tam(ruta, &t, &dir) != 0) dir = 0;
    }
    if (dir) {
        char c[700], corta[600]; uint32_t q = 0; int esp = 0; tc_ruta_corta(ruta, corta, sizeof corta);
        for (const char *z = corta; *z; z++) if (*z == ' ') esp = 1;
        soma_str_put(c, sizeof c, &q, "cd "); if (esp) soma_str_put(c, sizeof c, &q, "\""); soma_str_put(c, sizeof c, &q, corta); if (esp) soma_str_put(c, sizeof c, &q, "\"");
        term_orden_visible(c); term_orden_visible("ls");
        return 1;
    }
    return gui_abre_archivo(ruta);
}
static void term_hist_arranca(void)
{
    static int hecho;
    if (hecho) return;
    hecho = 1;
    term_set_cola_fn(term_hist_cola);
    term_set_color_fn(term_colorea);
    term_set_pista_fn(term_pista);
    term_set_abrir_fn(term_abre_palabra);                          /* SOMA_661_CLIC */
    if (!term_hist_count) { term_hist_count = term_hist_carga_en(term_hist); term_hist_idx = -1; }
}
/* Ctrl+R: buscar en el historial. 1 = ha usado la tecla (gui.c repinta). */
static int rb_on, rb_idx; static char rb_guarda[256];
static void rb_pinta(void)
{
    static char t[300]; uint32_t q = 0; t[0] = 0;
    if (rb_idx >= 0 && rb_idx < term_hist_count) { soma_str_put(t, sizeof t, &q, "  \302\273 "); soma_str_put(t, sizeof t, &q, term_hist[rb_idx]); }
    else if (cur_cmd_len) soma_str_put(t, sizeof t, &q, "  (nada en el historial)");
    else soma_str_put(t, sizeof t, &q, "  (escribe parte de la orden; Ctrl+R otra mas antigua, Intro la deja escrita, Esc vuelve)");
    term_set_cola_fija(t);
}
static void rb_sale(int usa)
{
    const char *src = usa && rb_idx >= 0 && rb_idx < term_hist_count ? term_hist[rb_idx] : rb_guarda;
    uint32_t k = 0; while (src[k] && k + 1 < sizeof cur_cmd) { cur_cmd[k] = src[k]; k++; }
    cur_cmd[k] = 0; cur_cmd_len = k; cur_cursor_pos = k;
    rb_on = 0; term_set_cola_fija("");
    term_set_prompt(her_term_live > 0 ? her_term_live : 0, g_term_ind[0] ? g_term_ind : term_indicador());
}
/* SOMA_670_BUSCAR: Ctrl+F busca en lo que hay en la Terminal: se escribe, se resalta la ultima vez que sale; Ctrl+F o Intro: la
 * anterior; Esc: se acaba (vuelve abajo y la linea queda como estaba). */
static int fb_on; static char fb_guarda[256];
static void fb_pinta(int total, int cual)
{
    static char t[200]; uint32_t q = 0; t[0] = 0;
    if (!cur_cmd_len) soma_str_put(t, sizeof t, &q, "  (escribe lo que buscas; Intro o Ctrl+F: la anterior; Esc: salir)");
    else if (!total) soma_str_put(t, sizeof t, &q, "  (no sale en la Terminal)");
    else { soma_str_put(t, sizeof t, &q, "  "); soma_str_put_dec(t, sizeof t, &q, (uint32_t)cual); soma_str_put(t, sizeof t, &q, " de "); soma_str_put_dec(t, sizeof t, &q, (uint32_t)total); soma_str_put(t, sizeof t, &q, "   (Intro: la anterior, Esc: salir)"); }
    term_set_cola_fija(t);
    {   static char b[240]; uint32_t q = 0; b[0] = 0;
        soma_str_put(b, sizeof b, &q, " Buscar: "); for (uint32_t i = 0; i < cur_cmd_len && q + 2 < sizeof b; i++) b[q++] = cur_cmd[i];
        b[q] = 0; soma_str_put(b, sizeof b, &q, t); term_busca_barra(b); }
}
static int term_busca_pantalla(char c, int ctrl)
{
    if (!fb_on) {
        if (!(c == 6 && ctrl)) return 0;
        uint32_t k = 0; while (k < cur_cmd_len && k + 1 < sizeof fb_guarda) { fb_guarda[k] = cur_cmd[k]; k++; } fb_guarda[k] = 0;
        fb_on = 1; cur_cmd_len = 0; cur_cursor_pos = 0; cur_cmd[0] = 0;
        term_set_prompt(her_term_live > 0 ? her_term_live : 0, "\033[1;35m(buscar en pantalla)\033[0m ");
        fb_pinta(0, 0); return 1;
    }
    int total = 0, cual = 0;
    if (c == 27 || c == 3) {
        uint32_t k = 0; while (fb_guarda[k] && k + 1 < sizeof cur_cmd) { cur_cmd[k] = fb_guarda[k]; k++; } cur_cmd[k] = 0; cur_cmd_len = k; cur_cursor_pos = k;
        fb_on = 0; term_set_cola_fija(""); term_busca_fin();
        term_set_prompt(her_term_live > 0 ? her_term_live : 0, g_term_ind[0] ? g_term_ind : term_indicador());
        return 1;
    }
    if (c == '\r' || c == '\n' || (c == 6 && ctrl)) { if (cur_cmd_len) { term_busca(cur_cmd, 1, &total, &cual); fb_pinta(total, cual); } return 1; }
    if (c == '\b' || c == 127) { if (cur_cmd_len) { cur_cmd_len--; while (cur_cmd_len && ((uint8_t)cur_cmd[cur_cmd_len] & 0xC0) == 0x80) cur_cmd_len--; } }
    else if ((uint8_t)c >= 32 && cur_cmd_len + 1 < sizeof cur_cmd) cur_cmd[cur_cmd_len++] = c;
    else return 1;
    cur_cmd[cur_cmd_len] = 0; cur_cursor_pos = cur_cmd_len;
    if (cur_cmd_len) term_busca(cur_cmd, 0, &total, &cual); else term_busca_fin();
    fb_pinta(total, cual);
    return 1;
}
static int term_busca_tecla(char c)
{
    term_hist_arranca();
    if (!rb_on) {
        if (c != 18) return 0;
        uint32_t k = 0; while (k < cur_cmd_len && k + 1 < sizeof rb_guarda) { rb_guarda[k] = cur_cmd[k]; k++; } rb_guarda[k] = 0;
        rb_on = 1; rb_idx = tc_hist_busca((const char (*)[256])term_hist, term_hist_count, cur_cmd, term_hist_count);
        term_set_prompt(her_term_live > 0 ? her_term_live : 0, "\033[1;35m(historial)\033[0m busca: ");
        term_note_input(); rb_pinta(); return 1;
    }
    term_note_input();
    if (c == 18) { if (rb_idx > 0) { int o = tc_hist_busca((const char (*)[256])term_hist, term_hist_count, cur_cmd, rb_idx); if (o >= 0) rb_idx = o; } rb_pinta(); return 1; }
    if (c == 27 || c == 3 || c == 7) { rb_sale(0); return 1; }
    if (c == '\r' || c == '\n' || c == '\t' || c == 2 || c == 6 || c == 16 || c == 14 || c == 1 || c == 5) { rb_sale(1); return 1; }
    if (c == '\b' || c == 127) {
        if (cur_cmd_len) { cur_cmd_len--; while (cur_cmd_len && ((uint8_t)cur_cmd[cur_cmd_len] & 0xC0) == 0x80) cur_cmd_len--; }
    } else if ((uint8_t)c >= 32 && cur_cmd_len + 1 < sizeof cur_cmd) cur_cmd[cur_cmd_len++] = c;
    else return 1;
    cur_cmd[cur_cmd_len] = 0; cur_cursor_pos = cur_cmd_len;
    rb_idx = tc_hist_busca((const char (*)[256])term_hist, term_hist_count, cur_cmd, term_hist_count);
    rb_pinta();
    return 1;
}

static int her_term_alloc(void)
{
    for (int slot = 1; slot < 16; ++slot) {
        if (!her_term_sessions[slot].used) {
            memset(&her_term_sessions[slot], 0, sizeof her_term_sessions[slot]);
            her_term_sessions[slot].used = 1;
            her_term_sessions[slot].hist_idx = -1;
            her_term_sessions[slot].hist_count = term_hist_carga_en(her_term_sessions[slot].history);   /* SOMA_651_HISTORIAL */
            return slot;
        }
    }
    return 0;
}
static void her_term_focus(int slot)
{
    if (slot == her_term_live) return;
    if (her_term_live > 0 && her_term_live < 16 && her_term_sessions[her_term_live].used) {
        struct her_terminal_session *old = &her_term_sessions[her_term_live];
        memcpy(old->cmd, cur_cmd, sizeof cur_cmd);
        old->len = cur_cmd_len; old->cursor = cur_cursor_pos;
        memcpy(old->history, term_hist, sizeof term_hist);
        old->hist_count = term_hist_count; old->hist_idx = term_hist_idx;
        { const char *c = shell_cwd_get(); uint32_t i = 0; while (c[i] && i + 1 < sizeof old->cwd) { old->cwd[i] = c[i]; i++; } old->cwd[i] = 0; }   /* SOMA_647_TERMINAL */
    }
    if (slot > 0 && slot < 16 && her_term_sessions[slot].used) {
        if (!term_ui_select(slot)) return;  /* OOM: nunca mostrar el estado de otra instancia. */
        struct her_terminal_session *next = &her_term_sessions[slot];
        memcpy(cur_cmd, next->cmd, sizeof cur_cmd);
        cur_cmd_len = next->len; cur_cursor_pos = next->cursor;
        memcpy(term_hist, next->history, sizeof term_hist);
        term_hist_count = next->hist_count; term_hist_idx = next->hist_idx;
        if (next->cwd[0]) shell_cwd_pon(next->cwd);                /* SOMA_647_TERMINAL */
        her_term_live = slot;
    } else {
        (void)term_ui_select(0);
        her_term_live = -1;
    }
}
static void her_win_focus(enum app_mode app, int slot)
{
    her_term_focus(app == APP_TERMINAL_SHELL ? slot : -1);
    if (app == APP_NOTEPAD && slot > 0) notepad_select(slot);
    if (app == APP_IMAGE_VIEWER && slot > 0) imgview_select(slot);
    if (app == APP_CODER_APP && slot > 0) coder_app_select(slot);
    if (app == APP_PAINT && slot > 0) paint_select(slot);
    if (app == APP_FILE_MANAGER && slot > 0) fm_select(slot);
    if (app == APP_PDF && slot > 0) pdfview_select(slot);
}
static void her_term_kill(int slot)
{
    if (slot <= 0 || slot >= 16 || !her_term_sessions[slot].used) return;
    if (her_tbg_slot == slot) her_tbg_slot = 0; /* No entregar el resultado a una sesion reutilizada. */
    if (her_term_live == slot) her_term_focus(-1);
    term_ui_drop(slot);
    memset(&her_term_sessions[slot], 0, sizeof her_term_sessions[slot]);
}


#define term_add_line(line, mv) term_print(line)

#include "llm.h"                                           /* SOMA_647_TERMINAL: el modelo en el banner */
#include "llm_proto.h"
static void term_init_banner(uint32_t max_visible) {
    (void)max_visible;
    term_ui_init();
    term_add_line("\033[1;36m  ____  ____  __  __    _      \033[1;33mOS:     \033[1;37mSOMA 0.3 pre-beta \033[0;36m(Multi-Agente)\033[0m", 0);   /* SOMA_521_HEAP: la version de verdad */
#ifdef __x86_64__
    term_add_line("\033[1;36m / ___|/ __ \\|  \\/  |  / \\     \033[1;33mKernel: \033[1;37mx86_64 Bare-Metal \033[1;32m(HAL v1)\033[0m", 0);
#else
    term_add_line("\033[1;36m / ___|/ __ \\|  \\/  |  / \\     \033[1;33mKernel: \033[1;37mAArch64 Bare-Metal \033[1;32m(HAL v1)\033[0m", 0);
#endif
#ifdef __x86_64__
    if (apic_system_active() && apic_system_info()->timer_lapic)   /* SOMA_158_T480S: el reloj que se usa de verdad */
        term_add_line("\033[1;36m \\___ \\ |  | | |\\/| | / _ \\    \033[1;33mUptime: \033[1;37mLAPIC 1 kHz \033[0;32m(1 ms tick, APIC)\033[0m", 0);
    else
#endif
    term_add_line("\033[1;36m \\___ \\ |  | | |\\/| | / _ \\    \033[1;33mUptime: \033[1;37mPIT 1 kHz \033[0;32m(1 ms tick)\033[0m", 0);
    term_add_line("\033[1;36m  ___)| |__| | |  | |/ ___ \\   \033[1;33mCPU:    \033[1;37mRing 0 \033[1;35m(CR0:WP, NXE)\033[0m", 0);
    {   /* SOMA_157_T480S: la RAM real que gestiona el PMM (antes un texto fijo de 512 MiB) */
        size_t fr = 0, us = 0, tot = 0; pmm_get_stats(&fr, &us, &tot);
        uint64_t mib = (uint64_t)tot * 4096u >> 20;
        char ln[160], num[24]; uint32_t k = 0, nn = 0;
        const char *a = "\033[1;36m |____/\\____/|_|  |_/_/   \\_\\  \033[1;33mRAM:    \033[1;37m";
        while (*a && k < sizeof ln - 1) ln[k++] = *a++;
        if (mib >= 1024) { uint64_t g10 = mib * 10 / 1024; do { num[nn++] = (char)('0' + g10 % 10); g10 /= 10; } while (g10); }
        else { uint64_t m = mib; do { num[nn++] = (char)('0' + m % 10); m /= 10; } while (m); }
        while (nn) { if (mib >= 1024 && nn == 1 && k < sizeof ln - 1) ln[k++] = ','; if (k < sizeof ln - 1) ln[k++] = num[--nn]; }
        const char *b = mib >= 1024 ? " GiB \033[1;32m(PMM Allocator)\033[0m" : " MiB \033[1;32m(PMM Allocator)\033[0m";
        while (*b && k < sizeof ln - 1) ln[k++] = *b++;
        ln[k] = 0;
        term_add_line(ln, 0);
    }
    {   /* SOMA_162_T480S: disco y red reales (antes, textos fijos de QEMU) */
        char ln[200]; uint32_t k = 0; const char *parts[2][2] = { { "                               \033[1;33mDisco:  \033[1;37m", sysdisk_describe() },
                                                                   { "                               \033[1;33mRed:    \033[1;37m", net_describe() } };
        for (int r = 0; r < 2; r++) {
            k = 0;
            for (int q = 0; q < 2; q++) for (const char *a = parts[r][q]; *a && k < sizeof ln - 8; a++) ln[k++] = *a;
            const char *z = "\033[0m"; while (*z) ln[k++] = *z++;
            ln[k] = 0; term_add_line(ln, 0);
        }
    }
    {   /* SOMA_647_TERMINAL: el modelo que hay elegido de verdad (antes ponia siempre Seppia) */
        const struct llm_conf *lc = llm_conf_get();
        char ln[200]; uint32_t p = 0;
        soma_str_put(ln, sizeof ln, &p, "                               \033[1;33mAgente: \033[1;37m");
        soma_str_put(ln, sizeof ln, &p, lc && lc->model[lc->prov][0] ? lc->model[lc->prov] : "(sin modelo: Ajustes > IA)");
        soma_str_put(ln, sizeof ln, &p, "\033[0m");
        term_add_line(ln, 0);
    }
    term_add_line("", 0);
    term_add_line("\033[1;36m----------------------------------------------------------------------\033[0m", 0);
    term_add_line(" \033[1;37mEscribe una orden o p\303\255delo con una frase: \033[1;32mmuestrame los archivos de Documentos\033[0m", 0);
    term_add_line(" \033[1;33m?\033[1;37m pregunta c\303\263mo se hace algo  \033[1;33mTab\033[1;37m completa  \033[1;33mflechas\033[1;37m historial  \033[1;33mcd\033[1;37m cambia de carpeta  \033[1;33mhelp\033[1;37m las \303\263rdenes\033[0m", 0);
    term_add_line("\033[1;36m----------------------------------------------------------------------\033[0m", 0);
    {   /* SOMA_667_SESION: se sigue en la carpeta donde se estaba (tambien tras reiniciar) */
        char c[300]; int r = vfs_read("/etc/terminal_cwd.txt", c, sizeof c - 1);
        if (r > 0) {
            c[r] = 0; while (r && (c[r - 1] == '\n' || c[r - 1] == ' ')) c[--r] = 0;
            uint64_t t = 0; int dir = 0;
            if (c[0] == '/' && unid_tam(c, &t, &dir) == 0 && dir && !(c[1] == 'u' && c[8] == 0)) {
                shell_cwd_pon(c);
                char corta[300], ln[400]; uint32_t q = 0; tc_ruta_corta(c, corta, sizeof corta);
                soma_str_put(ln, sizeof ln, &q, "\033[1;30mSigues en "); soma_str_put(ln, sizeof ln, &q, corta);
                soma_str_put(ln, sizeof ln, &q, " (cd vuelve a Mi unidad)\033[0m");
                term_add_line(ln, 0);
            }
        }
    }
    (void)term_indicador();
}

static void render_real_terminal(uint32_t lx, uint32_t ly, uint32_t lw, uint32_t lh, const char *cmd, uint32_t cmd_len, uint32_t cursor_pos, int show_cursor) {
    term_render(lx, ly, lw, lh, cmd, cmd_len, cursor_pos, show_cursor);
}

static void render_input_bar_chat(const char *prompt, uint32_t prompt_color, uint32_t bx, uint32_t by, uint32_t bw, uint32_t bh, const char *text, uint32_t len, uint32_t cursor_pos, int show_cursor) {
    fb_fill_rect(bx, by, bw, bh, 0x00020617); fb_draw_rect(bx, by, bw, bh, prompt_color);
    font_draw_string(bx + 14, by + 14, prompt, prompt_color, 2);
    uint32_t p_len = 0; while (prompt[p_len]) p_len++;
    uint32_t text_x = bx + 14 + (p_len * 8 * 2);
    fb_set_clip((int32_t)text_x, (int32_t)(by + 2), (int32_t)(bw - 28 - (p_len * 16)), (int32_t)(bh - 4));
    int offset = 0;
    if (cursor_pos * 16 > bw - 60 - (p_len * 16)) offset = cursor_pos * 16 - (bw - 60 - (p_len * 16));
    font_draw_string(text_x - offset, by + 14, text, 0x00F8FAFC, 2);
    if (show_cursor) {
        uint32_t cx = text_x - offset + (cursor_pos * 16);
        fb_fill_rect(cx, by + 12, 16, 20, prompt_color);
        if (cursor_pos < len && text[cursor_pos] >= 32 && text[cursor_pos] <= 126) {
            char ch[2] = { text[cursor_pos], '\0' };
            font_draw_string(cx, by + 14, ch, 0x00000000, 2);
        }
    }
    fb_reset_clip();
}


