/* SOMA_1210_PC_COMPLETA: SOMA PC a pantalla completa. Se incluye en gui.c (junto a gui_md_completa.c).
 *
 * Lo piden el boton de la ventana, Alt+Intro y `abrir somapc completa`. Mientras dura, el escritorio no se dibuja: fondo negro y la pantalla del PC a 4:3, lo mas
 * grande que quepa. Todas las teclas son de DOS menos Alt+Intro, que sale; Esc tambien es de DOS. El raton sigue siendo el de DOS. Si la maquina se apaga, se
 * vuelve a la ventana. Al entrar, un aviso de como se sale. */
#define PCC_AVISO_MS 3500u
static void her_pc_completa(uint32_t W, uint32_t H)
{
    mouse_erase_cursor();
    while (kgetc_ready()) (void)kgetc();
    fb_pantalla_sola(1); mouse_oculta(0);
    kprint("[SOMAPC] pantalla completa\n");
    uint64_t t0 = timer_get_uptime_ms(); uint32_t ver = 0; int aviso_ant = -1, todo = 1, visible = 0;
    while (pc_app_encendida()) {
        uint64_t now = timer_get_uptime_ms(); (void)pc_app_tick();
        if (pc_app_completa_pedida()) break;
        int32_t dx, dy; int clk, guard = 0, mueve = 0;
        while (guard++ < 64 && mouse_poll(&dx, &dy, &clk)) {
            mouse_x += dx; mouse_y -= dy; mueve |= dx || dy;
            if (mouse_x < 0) mouse_x = 0;
            if (mouse_x >= (int32_t)W) mouse_x = (int32_t)W - 1;
            if (mouse_y < 0) mouse_y = 0;
            if (mouse_y >= (int32_t)H) mouse_y = (int32_t)H - 1;
            if (clk) (void)pc_app_click(mouse_x, mouse_y, 0, 0, W, H);
        }
        (void)mouse_wheel_take();
        (void)pc_app_mouse(mouse_x, mouse_y, 0, 0, W, H, 0, (mouse_left_held() ? 1 : 0) | (mouse_right_held() ? 2 : 0) | (mouse_right_take_click() ? 4 : 0));
        while (kgetc_ready()) (void)pc_app_key(kgetc());                  /* las teclas las lee la maquina de su estado; esto, por si un toque ha sido muy corto */
        (void)console_take_super(); (void)console_take_help();
        int aviso = now - t0 < PCC_AVISO_MS, puntero = !pc_app_tapa(mouse_x, mouse_y) && aviso; uint32_t v = pc_app_version();
        if (todo || v != ver || aviso != aviso_ant || (puntero && mueve) || puntero != visible) {
            if (todo || aviso_ant == 1) fb_fill_rect(0, 0, W, H, 0);       /* sin restos del aviso */
            pc_app_pinta_completa(W, H);
            if (aviso) {
                int32_t w = 380, h = 34, x = ((int32_t)W - w) / 2, y = 18;
                fb_fill_rrect_aa(x, y, w, h, 17, 0xB4000000u); si_text_c(x, y, w, h, "Alt+Intro: salir de la pantalla completa", 13, 0x00E5E7EBu, 0);
            }
            if (puntero) mouse_draw_cursor(mouse_x, mouse_y);
            fb_present();
            if (puntero) mouse_erase_cursor();
            ver = v; aviso_ant = aviso; visible = puntero; todo = 0;
        } else thread_sleep(2);
    }
    fb_pantalla_sola(0);
    kprint("[SOMAPC] fin de la pantalla completa\n");
    fb_clear_fondo(0x00000000);                                           /* el fondo entero (el escritorio solo repone lo que cambia) */
}
