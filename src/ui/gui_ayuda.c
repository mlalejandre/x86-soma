/* gui_ayuda.c: SOMA_294_AYUDA: la ayuda rapida del escritorio (todas las teclas, en una tarjeta en el centro).
 * SOMA_234_GUI_PARTIDO: NO se compila por separado; lo incluye src/ui/gui.c (comparte el estado del escritorio).
 *
 * SOMA_490_HZ_SIN_CONSEJOS: ya no hay consejos al iniciar (la tarjeta de abajo que pasaba sola cada 6 s y tapaba las aplicaciones)
 * ni la bienvenida hablada: al arrancar sin ventanas se abre solo el panel de SOMA (SOMA_472_HZ_CAMPO, «Hola. Que quieres
 * hacer?») y el escritorio vacio dice «Pulsa la tecla Windows o empieza a escribir». La ayuda F1 es la de Horizonte; esta
 * tarjeta sale con «Mas: la ayuda de SOMA». No se queda con ninguna tecla ni con el raton: solo Esc y el clic cuando esta a la
 * vista. La logica (geometria de la tarjeta, zonas) esta en ayuda.h. */
#include "ayuda.h"

static struct ayuda her_ay;
static int her_ay_arrancada;          /* una vez por encendido (la GUI puede volver a entrar) */
static int her_ay_repinta;            /* cambio lo que se ve: el bucle repinta lo de debajo */
static int her_ay_wf = -1;            /* hay fuente con acentos */
static int her_ay_dibujada;           /* la ultima imagen tenia una tarjeta (para el clic) */
static int her_ay_modo_prev;          /* la tarjeta a la vista en el ultimo repintado (AY_NADA si ninguna) */

static int her_ay_voz_ok(void)
{
#if defined(__x86_64__)
    struct micrec_info mi; micrec_info(&mi);
    return usermode_avx2_ok() && mi.available;
#else
    return 0;
#endif
}

/* antes del bucle del escritorio: la ayuda empieza cerrada (SOMA_490_HZ_SIN_CONSEJOS: sin consejos al iniciar) */
static void her_ayuda_arranque(void)
{
    if (her_ay_arrancada) return;
    her_ay_arrancada = 1;
    ay_arranque(&her_ay, her_ay_voz_ok());
}

static void her_ay_ev(int ev)
{
    int r = ay_evento(&her_ay, ev);
    if (r & AY_REPINTA) { her_ay_repinta = 1; her_ay_dibujada = 0; }
}
static void her_ayuda_f1(void) { her_ay.voz_ok = her_ay_voz_ok(); her_ay_ev(AYEV_F1); }

/* cada vuelta del bucle: 0 nada, 1 basta volcar, 2 repintar todo (al aparecer o desaparecer la tarjeta) */
static int her_ayuda_tick(void)
{
    int r = 0;
    if (her_ay_repinta) { her_ay_repinta = 0; r = 1; }
    int vis = her_ay.modo == AY_TARJETA ? AY_TARJETA : AY_NADA;
    if (vis != her_ay_modo_prev) { r = 2; her_ay_dibujada = 0; }
    her_ay_modo_prev = vis;
    return r;
}

/* cada tecla del escritorio, antes que nadie salvo el portapapeles y el dictado. 1 = era para la ayuda (Esc con la tarjeta) */
static int her_ayuda_tecla(char c)
{
    if (c != 27 || her_ay.modo != AY_TARJETA) return 0;
    int r = ay_evento(&her_ay, AYEV_ESC);
    if (r & AY_REPINTA) { her_ay_repinta = 1; her_ay_dibujada = 0; }
    return (r & AY_CONSUME) ? 1 : 0;
}

/* clic izquierdo: 1 = era sobre la tarjeta (no sigue hacia lo de debajo) */
static int her_ayuda_clic(int32_t mx, int32_t my)
{
    if (!her_ay_dibujada) return 0;
    int z = ay_zona(&her_ay, fb_get_width(), fb_get_height(), SOMA_SYSTEM_BAR_H, mx, my);
    if (!z) return 0;
    int r = ay_evento(&her_ay, ay_zona_evento(z));
    if (r & AY_REPINTA) { her_ay_repinta = 1; her_ay_dibujada = 0; }
    return (r & AY_CONSUME) ? 1 : 0;
}

/* ---------------------------------------------------------------- dibujo (lo llama fb_present, encima de todo) */
static int her_ay_hay_wf(void) { if (her_ay_wf < 0) her_ay_wf = wf_init() ? 1 : 0; return her_ay_wf; }
static int her_ay_w(const char *s, int px, int bold)
{
    if (her_ay_hay_wf()) return si_text_w(s, px, bold);
    char b[200]; return ay_ascii(s, b, sizeof b) * 8;
}
/* texto centrado en vertical en [top, top+h); si no cabe en maxw se recorta con "..." (sin partir una letra con acento) */
static void her_ay_txt(int32_t x, int32_t top, int32_t h, const char *s, int maxw, int px, uint32_t col, int bold)
{
    char b[200]; int n = 0;
    if (her_ay_hay_wf()) { while (s[n] && n < 190) { b[n] = s[n]; n++; } b[n] = 0; }
    else n = ay_ascii(s, b, 190);
    if (maxw > 0 && her_ay_w(b, px, bold) > maxw) {
        int dots = her_ay_w("...", px, bold);
        while (n > 0) {
            n--; while (n > 0 && ((unsigned char)b[n] & 0xC0) == 0x80) n--;
            b[n] = 0;
            if (her_ay_w(b, px, bold) + dots <= maxw) break;
        }
        b[n++] = '.'; b[n++] = '.'; b[n++] = '.'; b[n] = 0;
    }
    if (her_ay_hay_wf()) si_text(x, top, h, b, px, col, bold);
    else font_draw_string((uint32_t)x, (uint32_t)(top + (h - 10) / 2), b, col, 1);
}
static void her_ay_orbe(int32_t x, int32_t y)
{
    fb_fill_rrect_aa(x, y, 16, 16, 8, 0xFF38BDF8u);
    fb_fill_rrect_aa(x + 4, y + 4, 8, 8, 4, 0xFF0B1220u);
}
static void her_ay_cerrar(struct ay_rect c)
{
    struct ay_rect x = ay_rect_x(c);
    fb_fill_rrect_aa(x.x, x.y, x.w, x.h, 8, 0xFF1E293Bu);
    her_ay_txt(x.x + (x.w - her_ay_w("X", 13, 1)) / 2, x.y, x.h, "X", 0, 13, 0x00CBD5E1u, 1);
}
static int32_t her_ay_tecla(int32_t x, int32_t y, const char *t, int px)    /* la tecla en su "chapa"; devuelve el ancho */
{
    int32_t w = her_ay_w(t, px, 1) + 18;
    fb_fill_rrect_aa(x, y, w, 24, 7, 0xFF1E3A5Fu);
    fb_stroke_rrect_aa(x, y, w, 24, 7, 0xFF60A5FAu);
    her_ay_txt(x + 9, y, 24, t, 0, px, 0x00F8FAFCu, 1);
    return w;
}

static void her_ay_dibuja_tarjeta(uint32_t sw, uint32_t sh)
{
    struct ay_rect c = ay_rect_tarjeta(sw, sh, SOMA_SYSTEM_BAR_H);
    if (c.w < 300) return;
    fb_fill_rrect_aa(c.x, c.y, c.w, c.h, 18, 0xFF0B1220u);
    fb_stroke_rrect_aa(c.x, c.y, c.w, c.h, 18, 0xFF60A5FAu);
    her_ay_orbe(c.x + 20, c.y + 22);
    her_ay_txt(c.x + 46, c.y + 14, 32, "Ayuda r\303\241pida de SOMA", 0, 18, 0x00F8FAFCu, 1);
    struct ay_rect x = ay_rect_x(c);
    int32_t tit = her_ay_w("Ayuda r\303\241pida de SOMA", 18, 1);
    const char *sub = "Nada se bloquea: sigue usando SOMA";
    int32_t subw = her_ay_w(sub, 12, 0);
    if (c.x + 46 + tit + 24 + subw < x.x - 14) her_ay_txt(x.x - 14 - subw, c.y + 14, 32, sub, 0, 12, 0x0094A3B8u, 0);
    her_ay_cerrar(c);
    fb_fill_rect(c.x + 16, c.y + AY_TAR_CAB - 8, c.w - 32, 1, 0x001E293Bu);
    int32_t col = 0;                                                   /* la columna de las teclas: la mas ancha */
    for (int i = 0; i < AY_NFILAS; i++) { int32_t w = her_ay_w(ay_filas[i].tecla, 13, 1) + 18; if (w > col) col = w; }
    if (col > c.w / 2) col = c.w / 2;
    for (int i = 0; i < AY_NFILAS; i++) {
        int32_t ry = c.y + AY_TAR_CAB + i * AY_FILA_H;
        if (i & 1) fb_fill_rect(c.x + 10, ry, c.w - 20, AY_FILA_H, 0x00101A2Eu);
        (void)her_ay_tecla(c.x + 22, ry + 3, ay_filas[i].tecla, 13);
        her_ay_txt(c.x + 22 + col + 16, ry, AY_FILA_H, ay_fila_texto(&her_ay, i), c.w - (22 + col + 16) - 20, c.w >= 700 ? 14 : 13, 0x00E2E8F0u, 0);
    }
    fb_fill_rect(c.x + 16, c.y + c.h - AY_TAR_PIE + 2, c.w - 32, 1, 0x001E293Bu);
    struct ay_rect in = ay_rect_pie(c);                                /* SOMA_490_HZ_SIN_CONSEJOS: sin la casilla de los consejos */
    const char *pie = "F1 o Esc para cerrar";
    int32_t pw = her_ay_w(pie, 12, 0);
    her_ay_txt(c.x + c.w - 20 - pw, in.y, in.h, pie, 0, 12, 0x0064748Bu, 0);
    fb_damage(c.x, c.y, c.w + 1, c.h + 1);
    her_ay_dibujada = 1;
}

static int hz_modal_abierta;                                           /* SOMA_474_HZ_ABIERTO: gui_horizonte.c */
static void her_ayuda_draw(void)
{
    her_ay_dibujada = 0;
    if (hz_modal_abierta) return;                                      /* SOMA_474_HZ_ABIERTO: nada encima de Inicio, la lista o un menu */
    if (gui_bloqueo_activo) return;                                    /* SOMA_394_BLOQUEO: nada encima de la pantalla de bloqueo */
    if (gui_pp_activo) return;                                         /* SOMA_406_ASISTENTE: ni del asistente */
    if (her_ay.modo != AY_TARJETA) return;
    uint32_t sw = fb_get_width(), sh = fb_get_height();
    if (sw < 320u || sh < 240u) return;
    int32_t c0, c1, c2, c3; fb_get_clip(&c0, &c1, &c2, &c3);
    fb_reset_clip();
    her_ay_dibuja_tarjeta(sw, sh);
    fb_set_clip(c0, c1, c2 - c0, c3 - c1);
}
