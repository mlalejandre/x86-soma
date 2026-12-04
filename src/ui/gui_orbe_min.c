/* gui_orbe_min.c: SOMA_469_HZ_ORBE: el orbe de SOMA (disco negro, aro claro y tres orbitas finas con un satelite), en pequeno: el
 * boton de SOMA de la barra y la cabecera del panel. NO se compila por separado: lo incluye src/ui/gui.c. La geometria pura esta
 * en horizonte_orbe.h.
 *
 * Cada orbita es de un actor y solo se aviva cuando ese actor hace algo de verdad (sin estados nuevos):
 *   cian    = la persona: escribe o dicta (HER_ST_LISTEN)
 *   violeta = SOMA: piensa o responde (HER_ST_THINK, HER_ST_SPEAK); su orbita precesa deprisa y el satelite pasa a ella
 *   gris    = el equipo: alguna ventana trabaja (lo mismo que enciende el borde vivo, SOMA_452)
 * En reposo las orbitas casi no se mueven. Nada representa una cantidad: no hay progreso.
 * SOMA_491_LIMPIEZA: el orbe grande de fondo y la eleccion 'escritorio orbe clasico|minimo' ya no existen (489). */
#include "horizonte_orbe.h"

static int her_borde_ocupada(const struct her_win_node *w);   /* gui_borde.c, mas abajo */

#define HZO_CIAN    0x0052D6DEu
#define HZO_VIOLETA 0x008E7CF3u
#define HZO_GRIS    0x009AA4B8u
#define HZO_ARO     0x00E3EAF3u



static int hzo_alguna_ocupada(void)
{
    for (int i = 0; i < her_num_windows; ++i) if (her_borde_ocupada(&her_windows[i])) return 1;
    return 0;
}

/* intensidad 0..255 de cada orbita y si SOMA esta activa */
static void hzo_estado(uint32_t *ic, uint32_t *iv, uint32_t *ig, int *soma)
{
    int st = her_state();
    uint32_t c = 175u, v = 160u, g = 105u;
    if (st == HER_ST_LISTEN) { c = 235u + (uint32_t)her_pulse / 10u; }
    if (st == HER_ST_THINK || st == HER_ST_SPEAK) v = 245u;
    if (hzo_alguna_ocupada()) g = 215u;
    if (c > 255u) c = 255u;
    *ic = c; *iv = v; *ig = g;
    *soma = (st == HER_ST_THINK || st == HER_ST_SPEAK);
}





/* SOMA_471_HZ_BARRA: orbe pequeno (para la barra de Horizonte): disco y la orbita del actor que este activo. */
static void hzo_mini(int32_t cx, int32_t cy, int32_t r)
{
    uint32_t inten[HZ_ORB_N]; int soma;
    hzo_estado(&inten[0], &inten[1], &inten[2], &soma);
    int i = soma ? 1 : (inten[0] > 200u ? 0 : (inten[2] > 200u ? 2 : 0));
    static const uint32_t col[HZ_ORB_N] = { HZO_CIAN, HZO_VIOLETA, HZO_GRIS };
    uint32_t a = (soma || inten[0] > 200u || inten[2] > 200u) ? 255u : 150u;
    uint64_t ms = timer_get_uptime_ms();
    uint32_t incl = hz_orbe_incl(i, ms, soma);
    int32_t ea = r * 2, eb = r * 2 / 3;
    for (int pasada = 0; pasada < 2; ++pasada) {
        if (pasada == 1) {
            fb_fill_rrect_aa(cx - r, cy - r, 2 * r, 2 * r, r, 0xFF000000u);
            fb_stroke_rrect_aa(cx - r, cy - r, 2 * r, 2 * r, r, 0xE0000000u | HZO_ARO);
        }
        int32_t px = 0, py = 0; int pd = 0;
        for (int k = 0; k <= 24; ++k) {
            int32_t x, y; int d;
            hz_orbe_punto(ea, eb, incl, (uint32_t)(k * 1024 / 24), &x, &y, &d);
            if (k > 0 && ((d && pd) == pasada))
                fb_line_aa(cx * 16 + 8 + px, cy * 16 + 8 + py, cx * 16 + 8 + x, cy * 16 + 8 + y, 20, ((pasada ? a : a / 2u) << 24) | col[i]);
            px = x; py = y; pd = d;
        }
    }
}
