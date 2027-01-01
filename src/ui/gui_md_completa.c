/* SOMA_931_CONSOLAS_COMPLETA: Consolas a pantalla completa de verdad. Se incluye en gui.c (junto a gui_media_completa.c).
 *
 * Lo pide la ventana de Consolas (F11, el boton de la barra, doble clic en la imagen, `megadrive completa` o el jugador "en
 * pantalla completa"). Mientras dura, el escritorio no se dibuja: fondo negro y el juego ajustado a la pantalla como en la ventana
 * (proporcion de la tele o pixeles exactos), con el menu de pausa y la guia de controles si tocan. El mando y el teclado del
 * juego siguen igual (se leen del estado de las teclas, no de esta cola).
 * Salir: Esc (sin pausa; en pausa, Esc es del menu), F11, doble clic en el juego (md_app_click devuelve 2), o que el juego deje de estar en marcha (el menu de pausa
 * lleva a la Juegoteca, la consola se para...). Al mover el raton se ve el puntero y un aviso arriba durante 2,5 s. */

#define MDC_AVISO_MS 2500u

static void mdc_aviso(uint32_t W)
{
    const char *t = "Esc o F11: salir de la pantalla completa";
    int32_t w = 360, h = 34, x = ((int32_t)W - w) / 2, y = 18;
    fb_fill_rrect_aa(x, y, w, h, 17, 0xB4000000u);
    si_text_c(x, y, w, h, t, 13, 0x00E5E7EBu, 0);
}

static void her_md_completa(uint32_t W, uint32_t H)
{
    mouse_erase_cursor();
    while (kgetc_ready()) (void)kgetc();
    fb_pantalla_sola(1);
    g_completa_dentro = 1;
    kprint("[CONSOLAS] pantalla completa\n");
    uint64_t ult_mov = timer_get_uptime_ms();
    uint32_t cuadro_pintado = ~0u; int mdc_en_plano = 0, aviso_pintado = -1, todo = 1, sale = 0, pausa_ant = -1;
    while (!sale) {
        uint64_t now = timer_get_uptime_ms();
        int cambia = md_app_tick();                                       /* el mando, F5/F8/Tab y el cuadro nuevo, como en la ventana */
        if (md_app_completa_pedida()) sale = 1;                           /* F11 otra vez */
        if (!md_app_en_juego()) break;
        int32_t dx, dy; int clk, guard = 0;
        while (guard++ < 64 && mouse_poll(&dx, &dy, &clk)) {
            mouse_x += dx; mouse_y -= dy;
            if (mouse_x < 0) mouse_x = 0;
            if (mouse_x >= (int32_t)W) mouse_x = (int32_t)W - 1;
            if (mouse_y < 0) mouse_y = 0;
            if (mouse_y >= (int32_t)H) mouse_y = (int32_t)H - 1;
            if (dx || dy) ult_mov = now;
            md_app_completa_raton(mouse_x, mouse_left_held());
            if (!clk) continue;
            ult_mov = now; cambia = 1;
            if (md_app_click(mouse_x, mouse_y, 0, 0, W, H) == 2) sale = 1;   /* pausa, una opcion del menu o (2) doble clic: sale */
        }
        while (kgetc_ready()) {
            char c = kgetc(); cambia = 1;
            if (c == 27 && !md_app_pausada()) { sale = 1; break; }
            if (md_app_pausada()) (void)md_app_key(c);                    /* el menu de pausa con las flechas, Intro y Esc */
        }
        (void)console_take_super(); (void)console_take_help();         /* ni el orbe ni la ayuda encima del juego */
        if (sale) break;
        int aviso = now - ult_mov < MDC_AVISO_MS;
        int pausa = md_app_pausada();
        uint32_t cu = md_app_cuadro();
        if (todo || cambia || cu != cuadro_pintado || aviso != aviso_pintado || pausa != pausa_ant) {
            if (todo || aviso_pintado == 1 || pausa != pausa_ant) fb_fill_rect(0, 0, W, H, 0);   /* sin restos del aviso o del menu */
            md_app_plano_puede(!aviso && !pausa && !todo);                /* SOMA_1617_INTEL_PLANO: sin nada que pintar encima */
            md_app_pinta_completa(W, H);
            if (md_app_en_plano()) { mdc_en_plano = 1; goto pintado; }
            if (aviso) { mdc_aviso(W); mouse_draw_cursor(mouse_x, mouse_y); }
            fb_present();
            if (mdc_en_plano) { fb_plano_quita(); mdc_en_plano = 0; }
            if (aviso) mouse_erase_cursor();
        pintado:
            cuadro_pintado = cu; aviso_pintado = aviso; pausa_ant = pausa; todo = 0;
            if (md_app_sincro()) { uint64_t r0 = arch_cycle_counter(); int hubo = fb_espera_retrazo(); md_app_retrazo(arch_cycle_counter() - r0);
                                   /* SOMA_1404_COMPLETA_TURNO: la espera vuelve en el acto si ya es el retrazado o si no se puede leer. Con una orden pendiente para el juego
                                    * hay algo que pintar en cada vuelta: sin ceder aqui, el hilo que la atiende no corria nunca y SOMA se quedaba parado */
                                   if (hubo) thread_yield(); else thread_sleep(1); }
            else thread_sleep(4);
        } else thread_sleep(2);
    }
    md_app_plano_puede(0); fb_plano_quita();                              /* SOMA_1617 */
    g_completa_dentro = 0;
    fb_pantalla_sola(0);
    kprint("[CONSOLAS] fin de la pantalla completa\n");
    fb_clear_fondo(0x00000000);                                           /* el fondo entero (el escritorio solo repone lo que cambia) */
}
