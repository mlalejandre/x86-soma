/* SOMA_452_BORDE_VIVO: mientras el programa de una ventana trabaja (el navegador carga una web, el terminal ejecuta una orden, el
 * chat espera a la IA, la red busca equipos, la Wikipedia carga o descarga, la calculadora calcula, el documento o la hoja esperan a la
 * IA, Partituras toca o graba), un destello luminoso recorre su borde. Lo pinta fb_present encima de lo volcado (fb_halo), sin
 * repintar la ventana: aqui solo se decide que ventanas estan ocupadas y donde va el destello (unas 30 veces por segundo).
 * NO se compila por separado: lo incluye src/ui/gui.c (comparte su estado). */
#include "doc_ia.h"
#include "hoja_ia.h"
#include "red.h"
#include "wiki.h"

int her_borde_on = 1;                                   /* escritorio borde on|off */
static int her_borde_ocupada(const struct her_win_node *w)
{
    switch (w->app) {
    case APP_WEB_BROWSER:    return browser_loading() && !(current_app == APP_MEGADRIVE && md_app_sincro());   /* SOMA_1029_JUEGO_FLUIDO: jugando, sin destello detras (30 volcados por segundo) */
    case APP_TERMINAL_SHELL: return tbg_state == 1 && w->term_slot == tbg_ui_slot();
    case APP_AGENT_CHAT:     return her_agent_busy;
    case APP_PARTITURA:      return partitura_gui_ocupada();
    case APP_COMPRESOR:      return arc_gui_ocupada();     /* SOMA_460_COMPRESOR */
    case APP_MONTAJE:        return montaje_gui_ocupada(); /* SOMA_624_MONTAJE_APP */
    case APP_MODELADO:       return m3d_gui_ocupada();     /* SOMA_813_MODELADO_3D: la IA disena */
    case APP_NEOEST:         return neo_est_ocupada();   /* SOMA_1411_NEOGEO_ESTUDIO: Crear juegos */
    case APP_CALCULADORA:    return calc_app_ocupada();
    case APP_DOCUMENTO:      return doc_ia_estado() == DIA_PENSANDO;
    case APP_HOJA:           return hoja_ia_estado() == HIA_PENSANDO;
    case APP_RED:            { static struct red_vista v; red_vista(&v); return v.activo; }
    case APP_WIKI:           { static struct wiki_estado e; wiki_estado(&e); return e.cargando || e.bajando || e.comprobando; }
    default:                 return 0;
    }
}
static int her_borde_n;
/* coloca los destellos de las ventanas ocupadas; 1 = hay alguno (o se acaba de apagar el ultimo) */
static int her_borde_pon(uint64_t ahora)
{
    int n = 0;
    if (her_borde_on)
        for (int i = 0; i < her_num_windows && n < 6; i++) {
            struct her_win_node *w = &her_windows[i];
            if (!her_borde_ocupada(w)) continue;
            int32_t ex[8][4]; int nex = 0;
            if (hzp_abierto) { ex[0][0] = 0; ex[0][1] = 0; ex[0][2] = hzp_w + 12; ex[0][3] = 1 << 20; nex = 1; }   /* SOMA_498_MOVIMIENTO: nunca encima del panel */
            for (int j = i + 1; j < her_num_windows && nex < 8; j++) { ex[nex][0] = (int32_t)her_windows[j].x; ex[nex][1] = (int32_t)her_windows[j].y; ex[nex][2] = (int32_t)her_windows[j].w; ex[nex][3] = (int32_t)her_windows[j].h; nex++; }
            uint32_t P = 2u * (w->w + w->h); if (P < 200u) P = 200u;
            uint32_t fase = (uint32_t)(((ahora * 760u / 1000u + (uint64_t)i * 977u) % P) * 65536u / P);   /* unos 760 px por segundo */
            int top = i == her_num_windows - 1;
            fb_halo(n, 1, (int32_t)w->x, (int32_t)w->y, (int32_t)w->w, (int32_t)w->h, HER_WIN_R, top ? 0x38BDF8u : 0xA78BFAu, fase, (const int32_t (*)[4])ex, nex);
            n++;
        }
    for (int k = n; k < her_borde_n; k++) fb_halo(k, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    int r = n > 0 || her_borde_n > 0;
    her_borde_n = n;
    return r;
}
/* SOMA_498_MOVIMIENTO: apaga todos los destellos (mientras las ventanas se mueven; el siguiente tick los vuelve a poner donde toca) */
static void her_borde_apaga(void)
{
    for (int k = 0; k < 6; k++) fb_halo(k, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    her_borde_n = 0;
}
/* en cada vuelta del bucle: 1 = hay que volcar (el destello se ha movido) */
static int her_borde_tick(void)
{
    static uint64_t ult;
    uint64_t ahora = timer_get_uptime_ms();
    if (ahora - ult < 33u) return 0;
    ult = ahora;
    return her_borde_pon(ahora);
}
