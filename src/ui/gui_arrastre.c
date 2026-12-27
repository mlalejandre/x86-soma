/* SOMA_764_ARRASTRAR: arrastrar y soltar en el escritorio (incluido en gui.c; ver gui_arrastre.h).
 * Mientras dura, el escritorio se queda con el raton: la aplicacion de origen ya no recibe movimientos. La tarjeta se dibuja al
 * final de cada fotograma (her_refresh_all), encima de todo. Al soltar sobre una ventana que lo acepta, esa ventana pasa al frente
 * y recibe lo arrastrado. */
#include "gui_arrastre.h"
#include "fop_soma.h"
#include "escritorio.h"                 /* SOMA_771_ESCRITORIO: soltar en el escritorio */
#define ARR_DEST_ESCRITORIO (-2)
#define ARR_DEST_DOCK (-3)                  /* SOMA_772_DOCK */
#define ARR_DEST_QUITAR (-4)                /* un lanzador del dock, soltado fuera */
static void str_copy_arr(char *d, const char *s, uint32_t max) { uint32_t i = 0; while (s[i] && i + 1 < max) { d[i] = s[i]; i++; } d[i] = 0; }

static struct {
    int activo, tipo, cuantos, es_dir;
    char *datos; uint32_t n;
    char etiqueta[96];
    int32_t x, y;                       /* el puntero */
    int dest;                           /* la ventana de debajo (indice en her_windows) o -1 */
    int acepta, copia;
    const char *accion;                 /* SOMA_765_SOLTAR: lo que pasaria al soltar en otra aplicacion ("Abrir", "Adjuntar"...) */
    char carpeta[1024];                 /* donde caeria */
    uint64_t ult;
    int32_t px, py, pw, ph;             /* donde se dibujo la tarjeta la ultima vez (para borrarla con el modo eco) */
} g_arr;

int arr_activo(void) { return g_arr.activo; }

int arr_empieza(int tipo, const char *datos, uint32_t n, const char *etiqueta, int cuantos, int es_dir)
{
    if (g_arr.activo || !datos || !n) return -1;
    char *d = (char *)kmalloc(n + 1);
    if (!d) return -1;
    memcpy(d, datos, n); d[n] = 0;
    g_arr.datos = d; g_arr.n = n; g_arr.tipo = tipo; g_arr.cuantos = cuantos; g_arr.es_dir = es_dir;
    uint32_t k = 0;
    for (; etiqueta && etiqueta[k] && k + 1 < sizeof g_arr.etiqueta; ++k) g_arr.etiqueta[k] = etiqueta[k];
    g_arr.etiqueta[k] = 0;
    g_arr.x = mouse_x; g_arr.y = mouse_y; g_arr.dest = -1; g_arr.acepta = 0; g_arr.copia = 0; g_arr.carpeta[0] = 0; g_arr.ult = 0;
    g_arr.activo = 1;
    mouse_set_cursor(CURSOR_ARROW);
    return 0;
}

int arr_destino_es(int app, int slot)
{
    if (!g_arr.activo || g_arr.dest < 0 || g_arr.dest >= her_num_windows) return 0;
    enum app_mode a = app == ARR_APP_ARCHIVOS ? APP_FILE_MANAGER : APP_DESKTOP;
    return her_windows[g_arr.dest].app == a && her_windows[g_arr.dest].term_slot == slot;
}

static void arr_termina(void)
{
    if (her_eco_on && g_arr.pw) fb_damage(g_arr.px - 20, g_arr.py - 20, g_arr.pw + 40, g_arr.ph + 40);
    g_arr.pw = 0;
    if (g_arr.datos) kfree(g_arr.datos);
    g_arr.datos = 0; g_arr.n = 0; g_arr.activo = 0; g_arr.dest = -1;
}

/* la primera ruta de la lista (para saber de que disco viene) */
static void arr_primera(char *out, uint32_t max)
{
    uint32_t i = 0;
    while (i < g_arr.n && g_arr.datos[i] != '\n' && i + 1 < max) { out[i] = g_arr.datos[i]; i++; }
    out[i] = 0;
}

/* SOMA_765_SOLTAR: la extension de una ruta esta en la lista ("png jpg ...", en minusculas) */
static int arr_ext_en(const char *r, uint32_t n, const char *lista)
{
    uint32_t p = n;
    while (p > 0 && r[p - 1] != '.' && r[p - 1] != '/') p--;
    if (p == 0 || r[p - 1] != '.') return 0;
    char e[12]; uint32_t k = 0;
    for (uint32_t i = p; i < n && k + 1 < sizeof e; ++i) { char c = r[i]; e[k++] = (char)(c >= 'A' && c <= 'Z' ? c + 32 : c); }
    e[k] = 0;
    if (!k || p + k != n) return 0;
    for (const char *l = lista; *l; ) {
        uint32_t j = 0;
        while (l[j] && l[j] != ' ') j++;
        if (j == k) { uint32_t q = 0; while (q < k && l[q] == e[q]) q++; if (q == k) return 1; }
        l += j; while (*l == ' ') l++;
    }
    return 0;
}
static const char *const ARR_IMG = "png jpg jpeg gif bmp webp svg ico";
static const char *const ARR_TXT = "txt md csv tsv json log conf ini xml html htm css js ts py c h cpp hpp rs go java sh sl lua toml yaml yml tex srt";
/* todas las rutas son archivos (no carpetas) con una de esas extensiones (lista 0: cualquiera); cuantas en *n */
static int arr_todas(const char *lista, int *n)
{
    int k = 0;
    for (uint32_t i = 0; i < g_arr.n; ) {
        uint32_t j = i;
        while (j < g_arr.n && g_arr.datos[j] != '\n') j++;
        if (j > i) {
            char r[1024]; uint32_t l = j - i < sizeof r - 1 ? j - i : sizeof r - 1;
            memcpy(r, g_arr.datos + i, l); r[l] = 0;
            uint64_t t = 0; int d = 0;
            if (fop_soma_es_big(r)) return 0;                        /* las apps abren rutas del VFS */
            if (vfs_size(r) < 0) { if (unid_tam(r, &t, &d) || d) return 0; }
            if (lista && !arr_ext_en(r, l, lista)) return 0;
            k++;
        }
        i = j + 1;
    }
    if (n) *n = k;
    return k > 0;
}
/* lo que haria la aplicacion `app` con lo arrastrado (0 = no lo acepta) */
static const char *arr_app_accion(enum app_mode app)
{
    int n = 0;
    switch (app) {
    case APP_TERMINAL_SHELL: return "Pegar la ruta";
    case APP_AGENT_CHAT:     return arr_todas(0, &n) && n <= 6 ? "Adjuntar" : 0;
    case APP_CORREO:         return arr_todas(0, &n) && n == 1 ? "Adjuntar" : 0;
    case APP_NOTEPAD:        return arr_todas(ARR_TXT, &n) && n <= 8 ? "Abrir" : 0;
    case APP_CODER_APP:      return arr_todas(ARR_TXT, &n) && n <= 8 ? "Abrir" : 0;
    case APP_IMAGE_VIEWER:   return arr_todas(ARR_IMG, &n) && n <= 8 ? "Abrir" : 0;
    case APP_PAINT:          return arr_todas("png jpg jpeg bmp gif", &n) && n == 1 ? "Abrir" : 0;
    case APP_PDF:            return arr_todas("pdf", &n) && n <= 8 ? "Abrir" : 0;
    case APP_MODELADO:       return arr_todas("s3d obj stl", &n) && n <= 8 ? "Abrir" : 0;   /* SOMA_813_MODELADO_3D: una escena o mallas que importar */
    default:                 return 0;
    }
}

/* que ventana hay bajo (x, y) y si acepta lo arrastrado */
static void arr_mira(int32_t x, int32_t y)
{
    g_arr.dest = -1; g_arr.acepta = 0; g_arr.carpeta[0] = 0; g_arr.accion = 0;
    montaje_gui_fuera();                                             /* SOMA_950_MONTAJE_ARRASTRA */
    if (hz_raton_barra(x, y, 2)) return;                             /* la barra no es un destino (SOMA_938: sus solapas a la vista) */
    {   int ac = 0; const char *a = 0;                                  /* SOMA_772_DOCK: el dock va encima de todo */
        if (dock_arr_mira(g_arr.tipo, g_arr.datos, g_arr.n, x, y, &ac, &a)) { g_arr.dest = ARR_DEST_DOCK; g_arr.acepta = ac; g_arr.accion = a; g_arr.copia = 0; return; }
    }
    if (g_arr.tipo == ARR_APP) {                                    /* un lanzador fuera del dock: si salio de el, se quita */
        if (dock_arr_de) { g_arr.dest = ARR_DEST_QUITAR; g_arr.acepta = 1; g_arr.accion = "Quitar del dock"; g_arr.copia = 1; }
        return;
    }
    for (int i = her_num_windows - 1; i >= 0; --i) {
        struct her_win_node *w = &her_windows[i];
        if (x < (int32_t)w->x || x >= (int32_t)(w->x + w->w) || y < (int32_t)w->y || y >= (int32_t)(w->y + w->h)) continue;
        g_arr.dest = i;
        if (y < (int32_t)w->y + HER_TITLE_H) return;                  /* el titulo no es un destino */
        if (w->app == APP_FILE_MANAGER && g_arr.tipo == ARR_RUTAS) {
            g_arr.acepta = fm_arr_destino(w->term_slot, x, y, HER_CLI_X(w->x), HER_CLI_Y(w->y), HER_CLI_W(w->w), HER_CLI_H(w->h),
                                          g_arr.datos, g_arr.n, keyboard_ctrl_held(), g_arr.carpeta, sizeof g_arr.carpeta);
            if (g_arr.acepta) {
                char p[1024]; arr_primera(p, sizeof p);
                g_arr.copia = arr_copia(fop_soma_mismo_disco(p, g_arr.carpeta), fop_soma_escribible(p), keyboard_ctrl_held(), keyboard_shift_held());
                g_arr.accion = g_arr.copia ? "Copiar aqu\303\255" : "Mover aqu\303\255";
            }
        } else if (g_arr.tipo == ARR_RUTAS) {                             /* SOMA_765_SOLTAR: las demas aplicaciones */
            g_arr.accion = w->app == APP_MONTAJE ? montaje_gui_encima(g_arr.datos, g_arr.n, x, y) : w->app == APP_SOMAPC ? pc_app_encima(g_arr.datos, g_arr.n, x, y) : w->app == APP_SOMAMAC ? mac_app_encima(g_arr.datos, g_arr.n, x, y) : arr_app_accion(w->app);   /* SOMA_950, SOMA_1218 */
            g_arr.acepta = g_arr.accion != 0;
        }
        return;
    }
    if (g_arr.tipo == ARR_RUTAS && esc_acepta_rutas(g_arr.datos, g_arr.n)) {   /* SOMA_771_ESCRITORIO: en el escritorio vacio */
        char p[1024]; arr_primera(p, sizeof p);
        g_arr.dest = ARR_DEST_ESCRITORIO; g_arr.acepta = 1;
        str_copy_arr(g_arr.carpeta, ESC_DIR, sizeof g_arr.carpeta);
        g_arr.copia = arr_copia(fop_soma_mismo_disco(p, ESC_DIR), fop_soma_escribible(p), keyboard_ctrl_held(), keyboard_shift_held());
        g_arr.accion = g_arr.copia ? "Copiar al escritorio" : "Llevar al escritorio";
    }
}

/* la tarjeta junto al puntero */
static void arr_dibuja(void)
{
    if (!g_arr.activo) return;
    int32_t x = g_arr.x + 16, y = g_arr.y + 14;
    const char *ac = g_arr.acepta ? g_arr.accion : (g_arr.dest >= 0 ? "Aqu\303\255 no" : 0);
    int32_t tw = si_text_w(g_arr.etiqueta, 13, 1), aw = ac ? si_text_w(ac, 11, 1) + 16 : 0;
    int32_t w = 46 + (tw > aw ? tw : aw) + 16, h = ac ? 56 : 40;
    if (w > 340) w = 340;
    int32_t W = (int32_t)fb_get_width(), H = (int32_t)fb_get_height();
    if (x + w > W - 4) x = g_arr.x - w - 8;
    if (y + h > H - 4) y = g_arr.y - h - 8;
    if (her_eco_on) {                                                  /* SOMA_209: solo se presenta lo marcado: la de antes y la de ahora */
        if (g_arr.pw) fb_damage(g_arr.px - 20, g_arr.py - 20, g_arr.pw + 40, g_arr.ph + 40);
        fb_damage(x - 20, y - 20, w + 40, h + 40);
    }
    g_arr.px = x; g_arr.py = y; g_arr.pw = w; g_arr.ph = h;
    fb_draw_shadow(x, y, w, h, 10, 16, 6, 0x90000000u);
    fb_fill_rrect_aa(x, y, w, h, 10, 0xF01A2232u);
    fb_stroke_rrect_aa(x, y, w, h, 10, 0xFF3A4760u);
    /* icono: una carpeta o una hoja; con varios, otra detras */
    int32_t ix = x + 12, iy = y + 10;
    if (g_arr.tipo == ARR_APP) {                                       /* SOMA_772_DOCK: el icono de la aplicacion */
        int k = 0; for (uint32_t i = 0; i < g_arr.n && g_arr.datos[i] >= '0' && g_arr.datos[i] <= '9'; ++i) k = k * 10 + (g_arr.datos[i] - '0');
        hz_icono_dock(k, ix + 11, iy + 11, 28, 256);
    } else
    for (int k = g_arr.cuantos > 1 ? 1 : 0; k >= 0; --k) {
        int32_t ox = ix + k * 4, oy = iy - k * 4;
        if (g_arr.es_dir) { fb_fill_rrect_aa(ox, oy + 2, 22, 16, 3, k ? 0xFFB8903Au : 0xFFE9B949u); fb_fill_rrect_aa(ox, oy, 10, 5, 2, k ? 0xFFB8903Au : 0xFFE9B949u); }
        else { fb_fill_rrect_aa(ox + 2, oy, 17, 21, 3, k ? 0xFF8B98ADu : 0xFFE2E8F0u); fb_fill_rect((uint32_t)(ox + 6), (uint32_t)(oy + 15), 9, 2, 0x006366F1); }
    }
    si_text_fit(x + 44, y + 6, 24, g_arr.etiqueta, w - 54, 13, 0x00F8FAFC, 1);
    if (g_arr.cuantos > 1) {                                           /* el numero, en una bolita */
        char nb[8]; int q = g_arr.cuantos > 999 ? 999 : g_arr.cuantos, k = 0; char t[8]; int m = 0;
        do { t[m++] = (char)('0' + q % 10); q /= 10; } while (q);
        while (m) nb[k++] = t[--m];
        nb[k] = 0;
        int32_t bw = si_text_w(nb, 10, 1) + 10;
        fb_fill_rrect_aa(ix + 14, iy + 12, bw, 16, 8, 0xFF0EA5E9u);
        si_text_c(ix + 14, iy + 12, bw, 16, nb, 10, 0x00FFFFFF, 1);
    }
    if (ac) {
        uint32_t col = !g_arr.acepta ? 0xFF7F1D1Du : (g_arr.carpeta[0] && !g_arr.copia) ? 0xFF1D4ED8u : 0xFF15803Du;
        fb_fill_rrect_aa(x + 44, y + 32, aw, 18, 9, col);
        si_text_c(x + 44, y + 32, aw, 18, ac, 11, 0x00FFFFFF, 1);
    }
}

static void arr_pinta(void)
{
    her_refresh_all();                                               /* la tarjeta va al final del fotograma */
    mouse_draw_cursor(mouse_x, mouse_y);
    fb_present();
}

/* el raton se ha movido con el boton pulsado */
static void arr_mueve(void)
{
    g_arr.x = mouse_x; g_arr.y = mouse_y;
    uint64_t t = timer_get_uptime_ms();
    if (t - g_arr.ult < 16u) return;                                 /* como mucho un fotograma cada 16 ms */
    g_arr.ult = t;
    arr_mira(mouse_x, mouse_y);
    arr_pinta();
}

/* SOMA_765_SOLTAR: lo soltado en otra aplicacion, ruta a ruta */
static void arr_entrega(enum app_mode app)
{
    char msg[160]; msg[0] = 0; int bien = 0, mal = 0;
    for (uint32_t i = 0; i < g_arr.n; ) {
        uint32_t j = i;
        while (j < g_arr.n && g_arr.datos[j] != '\n') j++;
        if (j > i) {
            char r[1024]; uint32_t l = j - i < sizeof r - 1 ? j - i : sizeof r - 1;
            memcpy(r, g_arr.datos + i, l); r[l] = 0;
            switch (app) {
            case APP_TERMINAL_SHELL: {                                   /* la ruta en la linea de ordenes, con comillas si hace falta */
                int com = 0; for (uint32_t k = 0; k < l; ++k) if (r[k] == ' ' || r[k] == '\'' || r[k] == '"') com = 1;
                char t[1100]; uint32_t q = 0;
                if (cur_cmd_len && cur_cmd[cur_cursor_pos ? cur_cursor_pos - 1 : 0] != ' ' && cur_cursor_pos) t[q++] = ' ';
                if (com) t[q++] = '"';
                for (uint32_t k = 0; k < l && q + 3 < sizeof t; ++k) { if (com && (r[k] == '"' || r[k] == '\\')) t[q++] = '\\'; t[q++] = r[k]; }
                if (com) t[q++] = '"';
                t[q++] = ' ';
                if (cur_cmd_len + q + 1 >= sizeof cur_cmd) { mal++; break; }
                for (uint32_t k = cur_cmd_len; k > cur_cursor_pos; --k) cur_cmd[k - 1 + q] = cur_cmd[k - 1];
                for (uint32_t k = 0; k < q; ++k) cur_cmd[cur_cursor_pos + k] = t[k];
                cur_cmd_len += q; cur_cursor_pos += q; cur_cmd[cur_cmd_len] = 0;
                bien++;
                break;
            }
            case APP_AGENT_CHAT: if (chat_arr_adjunta(r) == 0) bien++; else mal++; break;
            case APP_CORREO:     if (correo_arr_adjunta(r, msg, sizeof msg) == 0) bien++; else mal++; break;
            case APP_MODELADO:   gui_open_modelado(r); bien++; break;   /* SOMA_813_MODELADO_3D */
            default:             her_open_app_path(app, r, fb_get_width(), fb_get_height()); bien++; break;   /* abrir: Bloc, codigo, imagen, PDF */
            }
        }
        i = j + 1;
    }
    if (msg[0]) clip_toast(msg);
    else if (mal && !bien) clip_toast("No se pudo");
}

/* se ha soltado el boton */
static void arr_suelta(void)
{
    g_arr.x = mouse_x; g_arr.y = mouse_y;
    arr_mira(mouse_x, mouse_y);
    int dest = g_arr.dest, acepta = g_arr.acepta;
    if (acepta && dest >= 0 && dest < her_num_windows) {
        her_bring_to_front(dest);
        struct her_win_node *w = &her_windows[her_num_windows - 1];
        her_win_x = w->x; her_win_y = w->y; her_win_w = w->w; her_win_h = w->h;   /* el bucle hace HER_SYNC_WIN */
        if (w->app == APP_FILE_MANAGER) fm_arr_suelta(w->term_slot, g_arr.carpeta, g_arr.datos, g_arr.n, g_arr.copia);
        else if (w->app == APP_MONTAJE) montaje_gui_suelta(g_arr.datos, g_arr.n, mouse_x, mouse_y);   /* SOMA_950 */
        else if (w->app == APP_SOMAPC) pc_app_suelta(g_arr.datos, g_arr.n, mouse_x, mouse_y);        /* SOMA_1218_PC_ASPECTO */
        else if (w->app == APP_SOMAMAC) mac_app_suelta(g_arr.datos, g_arr.n, mouse_x, mouse_y);        /* SOMA_1224_MAC_VENTANA: SOMA MAC */
        else arr_entrega(w->app);                                       /* SOMA_765_SOLTAR */
    } else if (acepta && dest == ARR_DEST_DOCK) {                     /* SOMA_772_DOCK */
        dock_arr_suelta(g_arr.tipo, g_arr.datos, g_arr.n);
    } else if (acepta && dest == ARR_DEST_QUITAR) {
        dock_arr_quita(g_arr.tipo, g_arr.datos, g_arr.n);
    } else if (acepta && dest == ARR_DEST_ESCRITORIO) {                 /* SOMA_771_ESCRITORIO: al acabar, pregunta si se ordena */
        if (esc_recibe(g_arr.datos, g_arr.n, g_arr.copia)) clip_toast("Espera a que termine lo que est\303\241 haciendo el escritorio");
    }
    dock_arr_de = 0;                                                    /* SOMA_772_DOCK */
    arr_termina();
}
