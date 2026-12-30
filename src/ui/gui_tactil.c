/* gui_tactil.c: SOMA_910_TACTIL_DESLIZA. Desplazar con un dedo en la pantalla tactil, como en un iPad.
 * NO se compila por separado: lo incluye src/ui/gui.c (comparte el estado del escritorio).
 *
 * El reconocimiento de los gestos es de src/core/tactil.c (puro, con prueba). Aqui el escritorio:
 *  - dice DONDE arrastrar un dedo desplaza (gui_tactil_zona): dentro de la ventana de delante, en el contenido de las aplicaciones
 *    que se leen deslizando (Archivos, el navegador, Consolas fuera del juego, Wikipedia, Correo, las listas...), y no en la barra
 *    de titulo, los bordes, la franja de la barra de desplazamiento, la barra de SOMA, los paneles ni las aplicaciones donde
 *    arrastrar es dibujar o mover cosas (Paint, Modelado 3D, Montaje, Presentaciones, el visor de imagenes, el PDF...);
 *  - convierte los pixeles que se movio el dedo en lo que entiende cada aplicacion (gui_tactil_rueda): el navegador se mueve
 *    pixel a pixel; las demas reciben muescas de rueda con los pixeles que mueve una muesca en cada una, guardando lo que sobra,
 *    para que el contenido vaya pegado al dedo; en horizontal, la Hoja (columnas) y el navegador.
 * El raton y el trackpad no pasan por aqui: siguen igual. «tactil deslizar off» vuelve al arrastre de antes (se guarda en
 * /etc/escritorio.conf con la linea «TACTIL deslizar off»). */

#include "tactil.h"                                     /* tactil_muescas */

static volatile int hz_tac_pedido = -1;                     /* «tactil deslizar on|off» desde la consola (otro hilo) */
void gui_tactil_desliza_pide(int on) { hz_tac_pedido = on ? 1 : 0; gui_despierta(); }
int gui_tactil_desliza_on(void) { return hz_tac_pedido >= 0 ? hz_tac_pedido : hz_tac_desliza; }
static void gui_tactil_tick(void)
{
    if (hz_tac_pedido < 0) return;
    int on = hz_tac_pedido; hz_tac_pedido = -1;
    if (on != hz_tac_desliza) { hz_tac_desliza = on; her_desk_save(); }
}

/* px por muesca de rueda de cada aplicacion en (mx, my); 0 = arrastrar un dedo no desplaza aqui */
static int gui_tactil_px(enum app_mode app, int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh)
{
    switch (app) {
    case APP_FILE_MANAGER:   return fm_tactil_px(mx, my, wx, wy, ww, wh);
    case APP_WEB_BROWSER:    return browser_tactil_zona(mx, my, wx, wy, ww, wh) ? 80 : 0;   /* SOMA_WEB_WHEEL_PX, por si va por rueda */
    case APP_MEGADRIVE:      return md_app_tactil_px(mx, my);
    case APP_HOJA:           return 66;                    /* 3 filas */
    case APP_WIKI: case APP_CORREO: case APP_NOTICIAS: case APP_AGENT_CHAT: case APP_AGENTS: case APP_RED:
    case APP_DESCARGAS: case APP_MINERO: case APP_CONTACTOS: case APP_AGENT_MEMORY: case APP_SYSMON: case APP_YOUTUBE:
    case APP_DOCUMENTO: case APP_CALCULADORA: case APP_COMPRESOR: case APP_TERMINAL_SHELL: case APP_CODER_APP: case APP_NOTEPAD:
        return 40;
    default:                 return 0;
    }
}

/* la zona: 1 si en (x, y) arrastrar un dedo desplaza. Lo llama mouse.c (hilo del escritorio) al poner el dedo */
static int gui_tactil_zona(int32_t x, int32_t y)
{
    if (!hz_tac_desliza || !hz_tac_bucle || hz_modal_abierta || hzp_abierto || her_num_windows <= 0) return 0;
    uint32_t W = fb_get_width(), H = fb_get_height();
    if (hz_raton_barra(x, y, 0)) return 0;                     /* SOMA_938_BARRA_ESCONDIDA: una solapa a la vista */
    (void)H;
    if (dock_fraccion() >= 1024) { struct dock_g g; dock_g_actual(&g); if (dock_hit(&g, dock_n, x, y) != DOCK_FUERA) return 0; }   /* el dock, a la vista */
    int top = her_num_windows - 1, hit = -1, edge = 0;
    for (int wi = top; wi >= 0; --wi) { int h = her_win_hit_target(&her_windows[wi], x, y, &edge); if (h > 0) { hit = wi; if (h != 4) return 0; break; } }
    if (hit != top) return 0;                                 /* solo la ventana de delante (en otra, el toque la trae) */
    struct her_win_node *w = &her_windows[top];
    if ((int)w->app != (int)current_app) return 0;
    uint32_t cx = HER_CLI_X(w->x), cy = HER_CLI_Y(w->y), cw = HER_CLI_W(w->w), ch = HER_CLI_H(w->h);
    if (x < (int32_t)cx || y < (int32_t)cy || x >= (int32_t)(cx + cw) || y >= (int32_t)(cy + ch)) return 0;
    if (x >= (int32_t)(cx + cw) - 16) return 0;               /* la franja de la barra de desplazamiento: se sigue arrastrando */
    (void)W;
    return gui_tactil_px(w->app, x, y, cx, cy, cw, ch) > 0;
}

/* SOMA_1334_PINZA: dos dedos que se separan o se juntan amplian o reducen lo que hay entre ellos. De momento lo entiende el navegador;
 * en las demas ventanas no hace nada (los avisos se recogen igual, para que no se queden guardados) */
static void gui_tactil_pinza(uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h)
{
    static int en_nav;                                        /* el navegador ha cogido esta pinza: el final le llega pase lo que pase */
    int fase; int32_t x, y, zoom, hubo = 0;
    while (mouse_pinza_take(&fase, &x, &y, &zoom)) {
        if (fase == 1) en_nav = current_app == APP_WEB_BROWSER && !her_dragging && !her_resizing && browser_pinza(1, x, y, zoom, win_x, win_y, win_w, win_h);
        else if (en_nav) { if (current_app != APP_WEB_BROWSER) fase = 3; hubo |= browser_pinza(fase, x, y, zoom, win_x, win_y, win_w, win_h); if (fase == 3) en_nav = 0; }
    }
    if (hubo && current_app == APP_WEB_BROWSER) { her_pinta_app(APP_WEB_BROWSER); fb_present(); }
}
/* lo que sobra de cada eje (pixeles que aun no llegan a una muesca) y de que aplicacion era */
static int32_t hz_tac_resto_x, hz_tac_resto_y; static int hz_tac_resto_app = -1;
/* los pixeles que movio el dedo -> muescas verticales para la rueda de siempre (positivo = hacia arriba, como el dedo bajando);
 * el navegador y lo horizontal se atienden aqui mismo */
static int gui_tactil_rueda(int32_t mx, int32_t my, uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h)
{   /* (los nombres win_*: los usa her_pinta_app) */
    int32_t dx, dy;
    if (!mouse_desliza_take(&dx, &dy)) return 0;
    if (her_dragging || her_resizing) return 0;
    if (hz_tac_resto_app != (int)current_app) { hz_tac_resto_app = (int)current_app; hz_tac_resto_x = hz_tac_resto_y = 0; }
    if (current_app == APP_WEB_BROWSER && browser_tactil_desliza(mx, my, win_x, win_y, win_w, win_h, dx, dy)) return 0;
    if (current_app == APP_HOJA && dx) {                      /* columnas: 2 por muesca */
        int h = tactil_muescas(&hz_tac_resto_x, dx, 160);
        if (h) { hoja_gui_rueda_horizontal(1); if (hoja_gui_mouse(mx, my, win_x, win_y, win_w, win_h, h, 0, 0)) { her_pinta_app(APP_HOJA); fb_present(); } hoja_gui_rueda_horizontal(0); }
    }
    if (gui_rueda_on) return gui_tactil_px(current_app, mx, my, win_x, win_y, win_w, win_h) > 0 ? gui_rueda_directa(dy) : 0;      /* SOMA_1304_RUEDA */
    return tactil_muescas(&hz_tac_resto_y, dy, gui_tactil_px(current_app, mx, my, win_x, win_y, win_w, win_h));
}
