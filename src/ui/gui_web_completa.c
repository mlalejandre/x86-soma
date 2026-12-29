/* SOMA_1037_COMPLETA: el navegador a pantalla completa. Se incluye en gui.c (junto a gui_md_completa.c).
 *
 * Lo pide la pagina (el boton de pantalla completa de un video, requestFullscreen), los mandos de SOMA en un video sin los suyos, o F11 (la pagina entera, sin
 * pestanas ni barras). Mientras dura, el escritorio no se dibuja: la pagina ocupa la pantalla y todo lo demas (raton, rueda, teclas) le llega como en la ventana.
 * Salir: Esc, F11, o que lo quite la pagina. El puntero se esconde si lleva 3 s quieto. */
static void wbc_aviso(uint32_t W)
{
    const char *t = "Esc: salir de la pantalla completa"; int32_t w = 320, h = 34, x = ((int32_t)W - w) / 2, y = 18;
    fb_fill_rrect_aa(x, y, w, h, 17, 0xC8000000u); si_text_c(x, y, w, h, t, 13, 0x00E5E7EBu, 0);
}
static void her_web_completa(uint32_t W, uint32_t H)
{
    mouse_erase_cursor();
    while (kgetc_ready()) (void)kgetc();
    fb_pantalla_sola(1); g_completa_dentro = 1; browser_completa_pon(1);
    kprint("[NAVEGADOR] pantalla completa\n");
    uint64_t t0 = timer_get_uptime_ms(), ult_mov = t0; int cursor = 0, aviso = 0, todo = 1;
    while (browser_completa_quiere(1)) {
        uint64_t now = timer_get_uptime_ms(); int32_t dx, dy; int clk, guard = 0, cambia = todo;
        while (guard++ < 64 && mouse_poll(&dx, &dy, &clk)) {
            mouse_x += dx; mouse_y -= dy;
            if (mouse_x < 0) mouse_x = 0;
            if (mouse_x >= (int32_t)W) mouse_x = (int32_t)W - 1;
            if (mouse_y < 0) mouse_y = 0;
            if (mouse_y >= (int32_t)H) mouse_y = (int32_t)H - 1;
            if (dx || dy || clk) { ult_mov = now; cambia = 1; }
            if (clk) (void)browser_handle_click(mouse_x, mouse_y, 0, 0, W, H);
        }
        (void)gui_rueda_toca(timer_get_uptime_ms(), 0);                       /* SOMA_1304_RUEDA */
        browser_mouse(mouse_x, mouse_y, 0, 0, W, H, gui_rueda_entrega(), mouse_left_held()); gui_rueda_fin();
        if (mouse_right_take_click()) { (void)browser_right_click(mouse_x, mouse_y, 0, 0, W, H); cambia = 1; }
        while (kgetc_ready()) { char c = kgetc(); if (c == 27) browser_completa_sal(); else browser_handle_key(c); cambia = 1; }
        (void)console_take_super(); (void)console_take_help();
        int cur = now - ult_mov < 3000u, av = now - t0 < 3000u;
        if (cambia || cur != cursor || av != aviso || browser_frame_dirty(W, H)) {
            mouse_erase_cursor(); browser_render_window(0, 0, W, H, 0); if (av) wbc_aviso(W);
            if (cur) mouse_draw_cursor(mouse_x, mouse_y);
            fb_present(); cursor = cur; aviso = av; todo = 0; thread_sleep(2);
        } else thread_sleep(4);
    }
    mouse_erase_cursor(); browser_completa_pon(0); g_completa_dentro = 0; fb_pantalla_sola(0);
    kprint("[NAVEGADOR] fin de la pantalla completa\n");
    fb_clear_fondo(0x00000000);
}
