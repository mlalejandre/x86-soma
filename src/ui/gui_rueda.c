/* gui_rueda.c: SOMA_1304_RUEDA. El desplazamiento de las ventanas: un solo motor (rueda.h) entre el raton y las aplicaciones.
 * NO se compila por separado: lo incluye src/ui/gui.c (comparte el estado del escritorio).
 *
 * Antes, cada muesca de la rueda movia la ventana de golpe (40 a 90 puntos, o tres renglones), y el trackpad se partia en muescas: dos dedos despacio iban a dientes. Ahora el
 * bucle del escritorio pregunta en cada vuelta (gui_rueda_toca) y, mientras quede movimiento, entrega a la ventana de delante un poco cada 11 ms por el mismo camino de siempre
 * (su funcion de raton, con wheel = 1 o -1); cuanto es ese poco se lo dicen rueda_px, rueda_filas y rueda_pasos. Con Control (acercar) va de muesca en muesca, como estaba.
 * «escritorio rueda off» vuelve a las muescas en todas partes. */
#define RUEDA_ESCRITORIO 1
#include "rueda.h"
int browser_rueda_cruda(void);
static struct rueda g_ru; static int g_ru_app = -1, g_ru_wid; static uint64_t g_ru_ult; static int32_t g_ru_mx, g_ru_my;
static int32_t g_ru_fino;                                                  /* lo que han movido los dedos y no llega a una muesca (rueda_pasos) */
int gui_rueda_on = 1; uint32_t gui_rueda_cuadros, gui_rueda_peor, gui_rueda_suma;      /* para «escritorio rueda» */
static struct { int on, directo, pasos; int32_t u, px; } g_re;              /* la entrega en curso */
static int64_t g_re_resto; static int g_re_k;
static int re_parte(int k)
{
    if (k != g_re_k) { g_re_k = k; g_re_resto = 0; }
    const int64_t t = (int64_t)g_re.u * k + g_re_resto, q = t / RU_M; g_re_resto = t - q * RU_M; return (int)q;
}
int rueda_px(int wheel, int k) { return !g_re.on ? wheel * k : g_re.directo ? g_re.px : re_parte(k); }
int rueda_filas(int wheel, int k) { return g_re.on ? re_parte(k) : wheel * k; }
int rueda_pasos(int wheel) { return g_re.on ? g_re.pasos : wheel; }
static int g_re_cruda; int gui_rueda_repartida(void) { return g_re.on && !g_re_cruda; }
static void gui_rueda_para(void) { rueda_para(&g_ru); g_ru_fino = 0; g_re_resto = 0; }
static int gui_rueda_viva(void) { return rueda_viva(&g_ru); }
/* la ventana de delante quiere las muescas enteras */
static int ru_a_muescas(void) { return !gui_rueda_on || keyboard_ctrl_held() || current_app == APP_DESKTOP || (current_app == APP_WEB_BROWSER && browser_rueda_cruda()); }
/* en cada vuelta del bucle, despues de leer el raton. 1 = hay algo que entregar */
static int gui_rueda_toca(uint64_t now, int clic)
{
    const int wid = her_num_windows > 0 ? (int)her_windows[her_num_windows - 1].wid : 0;
    if (g_ru_app != (int)current_app || g_ru_wid != wid || clic || her_dragging || her_resizing) { gui_rueda_para(); g_ru_app = (int)current_app; g_ru_wid = wid; }
    const int cruda = ru_a_muescas(); g_re.pasos = 0; g_re.u = 0;
    if (cruda) {
        if (current_app != APP_WEB_BROWSER || !gui_rueda_on || keyboard_ctrl_held()) { gui_rueda_para(); return 0; }      /* las recoge mouse_wheel_take, como siempre */
    }
    int m, d; int32_t f;
    if (mouse_rueda_toma(&m, &f, &d)) {
        if (d == 1 && g_ru.modo == RU_INERCIA) gui_rueda_para();
        if (!g_ru.modo) { g_ru_mx = mouse_x; g_ru_my = mouse_y; }
        g_ru_fino += f; g_re.pasos = m + g_ru_fino / RU_M; g_ru_fino %= RU_M;
        if (m && cruda) { g_re.u = m * RU_M; g_ru_ult = now; return 1; }      /* la pagina escucha la rueda: cada muesca, un aviso, como en otros navegadores */
        rueda_gira(&g_ru, (int64_t)m * RU_M, now); rueda_dedo(&g_ru, f, now);
        if (d == 2) rueda_suelta(&g_ru, now);
        if (g_re.pasos) return 1;                                         /* lo que va de una en una no espera al siguiente cuadro */
    }
    /* la inercia es de donde se dejo: si el puntero se va a otro sitio, se acaba */
    if (g_ru.modo == RU_INERCIA && (mouse_x - g_ru_mx > 24 || g_ru_mx - mouse_x > 24 || mouse_y - g_ru_my > 24 || g_ru_my - mouse_y > 24)) gui_rueda_para();
    if (!rueda_viva(&g_ru) || now - g_ru_ult < 11u) return 0;
    if (now - g_ru_ult < 200u) { const uint32_t e = (uint32_t)(now - g_ru_ult); gui_rueda_cuadros++; gui_rueda_suma += e; if (e > gui_rueda_peor) gui_rueda_peor = e; }
    g_ru_ult = now; g_re.u = rueda_avanza(&g_ru, now); return g_re.u != 0;
}
/* lo que recibe la ventana: 0, o el sentido (las muescas enteras si va a muescas) */
static int gui_rueda_entrega(void)
{
    g_re_cruda = ru_a_muescas(); if (g_re_cruda && !g_re.u) return mouse_wheel_take();
    if (!g_re.u && !g_re.pasos) return 0;
    g_re.on = 1; g_re.directo = 0; return g_re.u ? (g_re.u > 0 ? 1 : -1) : g_re.pasos > 0 ? 1 : -1;
}
/* un dedo en la pantalla tactil: los puntos justos, para que el contenido vaya pegado a el */
static int gui_rueda_directa(int32_t dy)
{
    if (!dy || !gui_rueda_on) return 0;
    gui_rueda_para(); g_re_cruda = 0; g_re.on = g_re.directo = 1; g_re.px = dy; g_re.u = dy * (RU_M / 40); g_re.pasos = 0; return dy > 0 ? 1 : -1;
}
static void gui_rueda_fin(void) { g_re.on = g_re.directo = 0; g_re.u = 0; g_re.pasos = 0; }
