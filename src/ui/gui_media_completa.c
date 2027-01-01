/* SOMA_579_MEDIA_COMPLETA: el video a pantalla completa. Se incluye en gui.c (despues de gui_bloqueo.c).
 *
 * Lo pide el reproductor (F, doble clic en la imagen, su boton o la orden `media completa`). Mientras dura, el escritorio no se
 * dibuja: fondo negro, la imagen ajustada a la pantalla sin deformarla (bilineal) y, al mover el raton o pulsar una tecla, una
 * barra abajo con el titulo, el tiempo y el progreso que se esconde sola a los 2,5 s (en pausa se queda).
 * Teclas: Esc o F salen, Espacio pausa, flechas izquierda/derecha (o , y .) saltan 10 s, S detiene y sale.
 * Raton: un clic pausa o sigue, doble clic sale, un clic en la barra de progreso salta ahi.
 * Solo se repinta cuando hay un fotograma nuevo o cambia la barra; entre medias duerme 8 ms. */
#include "media.h"

#define MC_OCULTA_MS 2500u
#define MC_BARRA_H   92

static void mc_tiempo(char *o, uint64_t us)
{
    uint32_t s = (uint32_t)(us / 1000000u), h = s / 3600u, m = (s / 60u) % 60u, ss = s % 60u, k = 0;
    if (h) { if (h >= 10) o[k++] = (char)('0' + h / 10 % 10); o[k++] = (char)('0' + h % 10); o[k++] = ':'; }
    o[k++] = (char)('0' + m / 10); o[k++] = (char)('0' + m % 10); o[k++] = ':';
    o[k++] = (char)('0' + ss / 10); o[k++] = (char)('0' + ss % 10); o[k] = 0;
}

/* la imagen ajustada a la pantalla; devuelve el rectangulo que ocupa */
static void mc_imagen(uint32_t W, uint32_t H, int32_t *rx, int32_t *ry, int32_t *rw, int32_t *rh)
{
    const uint32_t *px; uint32_t fw, fh;
    *rx = *ry = *rw = *rh = 0;
    if (!media_frame(&px, &fw, &fh) || !fw || !fh) return;
    uint32_t dw = W, dh = (uint32_t)((uint64_t)W * fh / fw);
    if (dh > H) { dh = H; dw = (uint32_t)((uint64_t)H * fw / fh); }
    *rx = (int32_t)(W - dw) / 2; *ry = (int32_t)(H - dh) / 2; *rw = (int32_t)dw; *rh = (int32_t)dh;
    fb_blit_scale_suave(*rx, *ry, *rw, *rh, px, (int32_t)fw, (int32_t)fh, (int32_t)fw);
}

/* SOMA_1617_INTEL_PLANO: lo mismo, pero que la estire la grafica. 1 = hecho. */
static int mc_plano(uint32_t W, uint32_t H)
{
    const uint32_t *px; uint32_t fw, fh; const uint8_t *yuv;
    if (fb_plano_orden(-1) == 1 && fb_filtro_orden(-1) && media_frame_yuv(&yuv, &fw, &fh) && fw && fh) {   /* SOMA_1625_VIDEO_GRAFICA: y que le ponga los colores */
        uint32_t aw = W, ah = (uint32_t)((uint64_t)W * fh / fw);
        if (ah > H) { ah = H; aw = (uint32_t)((uint64_t)H * fw / fh); }
        if (fb_plano_video(yuv, (int32_t)fw, (int32_t)fh, (int32_t)(W - aw) / 2, (int32_t)(H - ah) / 2, (int32_t)aw, (int32_t)ah)) return 1;
    }
    if (fb_plano_orden(-1) != 1 || !media_frame(&px, &fw, &fh) || !fw || !fh) return 0;
    uint32_t dw = W, dh = (uint32_t)((uint64_t)W * fh / fw);
    if (dh > H) { dh = H; dw = (uint32_t)((uint64_t)H * fw / fh); }
    return fb_plano_imagen(px, (int32_t)fw, (int32_t)fh, (int32_t)fw, (int32_t)(W - dw) / 2, (int32_t)(H - dh) / 2, (int32_t)dw, (int32_t)dh);
}
static void mc_barra(uint32_t W, uint32_t H, const struct media_info *mi)
{
    int32_t y0 = (int32_t)H - MC_BARRA_H;
    fb_fill_rect_alpha(0, y0, (int32_t)W, MC_BARRA_H, 0xB4000000u);
    int32_t px = 40, pw = (int32_t)W - 80, py = y0 + 30;
    fb_fill_rrect_aa(px, py - 3, pw, 6, 3, 0x00494F5Cu);
    uint64_t pu = mi->pos_us, du = mi->dur_us; if (du && pu > du) pu = du;
    if (du) {
        int32_t fx = (int32_t)((uint64_t)pw * pu / du);
        if (fx > 0) fb_fill_rrect_aa(px, py - 3, fx < 6 ? 6 : fx, 6, 3, 0x00FB7185u);
        int32_t kx = px + fx; if (kx < px + 7) kx = px + 7; if (kx > px + pw - 7) kx = px + pw - 7;
        fb_fill_rrect_aa(kx - 7, py - 7, 14, 14, 7, 0x00FFFFFFu);
    }
    char a[16], b[16], t[64]; mc_tiempo(a, pu); mc_tiempo(b, du);
    uint32_t k = 0; for (const char *s = a; *s && k < 20; s++) t[k++] = *s;
    for (const char *s = " / "; *s; s++) t[k++] = *s;
    for (const char *s = du ? b : "--:--"; *s && k < 60; s++) t[k++] = *s;
    t[k] = 0;
    si_icon(mi->paused ? SI_PLAY : SI_PAUSE, px + 10, y0 + 62, 22, 0x00FFFFFFu);
    si_text(px + 34, y0 + 50, 24, t, 14, 0x00E5E7EBu, 1);
    const char *ti = media_titulo();
    si_text_c(px + 200, y0 + 50, pw - 400, 24, ti, 14, 0x00E5E7EBu, 0);
    si_text_r(px + pw, y0 + 50, 24, "Esc para salir", 12, 0x009CA3AFu, 0);
}

static void her_media_completa(uint32_t W, uint32_t H)
{
    mouse_erase_cursor();
    while (kgetc_ready()) (void)kgetc();
    fb_pantalla_sola(1);
    kprint("[MEDIA] pantalla completa\n");
    uint64_t ult_mov = timer_get_uptime_ms(), ult_clic = 0;
    uint32_t seq_pintado = ~0u; int barra_pintada = -1, todo = 1, sale = 0;
    int32_t ix = 0, iy = 0, iw = 0, ih = 0; int mc_en_plano = 0;         /* SOMA_1617_INTEL_PLANO */
    while (!sale) {
        uint64_t now = timer_get_uptime_ms();
        media_keepalive();
        struct media_info mi; media_get_info(&mi);
        if (mi.state == 0 || mi.state == 5) break;                       /* nada que ensenar (parado o error) */
        int32_t dx, dy; int clk, guard = 0;
        while (guard++ < 64 && mouse_poll(&dx, &dy, &clk)) {
            mouse_x += dx; mouse_y -= dy;
            if (mouse_x < 0) mouse_x = 0;
            if (mouse_x >= (int32_t)W) mouse_x = (int32_t)W - 1;
            if (mouse_y < 0) mouse_y = 0;
            if (mouse_y >= (int32_t)H) mouse_y = (int32_t)H - 1;
            if (dx || dy) ult_mov = now;
            if (!clk) continue;
            ult_mov = now;
            int en_barra = mouse_y >= (int32_t)H - MC_BARRA_H + 14 && mouse_y < (int32_t)H - MC_BARRA_H + 46 && mouse_x >= 40 && mouse_x < (int32_t)W - 40;
            if (en_barra && mi.dur_us) {
                uint64_t t = mi.dur_us * (uint64_t)(mouse_x - 40) / (uint64_t)(W - 80);
                media_seek_abs((uint32_t)(t / 1000000u));
            } else if (now - ult_clic < 450) { media_pause_toggle(); sale = 1; }   /* doble clic: deshace la pausa del primero y sale */
            else media_pause_toggle();
            ult_clic = en_barra ? 0 : now;
        }
        while (kgetc_ready()) {
            char c = kgetc(); ult_mov = now;
            if (c == 27 || c == 'f' || c == 'F') sale = 1;
            else if (c == ' ') media_pause_toggle();
            else if (c == 2 || c == ',') media_seek_rel(-10);
            else if (c == 6 || c == '.') media_seek_rel(10);
            else if (c == 's' || c == 'S') { media_stop(); sale = 1; }
        }
        (void)console_take_super(); (void)console_take_help();         /* ni el orbe ni la ayuda encima del video */
        if (sale) break;
        int barra = mi.paused || now - ult_mov < MC_OCULTA_MS;
        uint32_t seq = media_frame_seq();
        static uint64_t ult_barra_ms;
        int refresca_barra = barra && now - ult_barra_ms >= 500;          /* el tiempo de la barra corre aunque no haya fotogramas */
        if (todo || seq != seq_pintado || barra != barra_pintada || refresca_barra) {
            /* SOMA_1617_INTEL_PLANO: sin barra ni puntero encima, la imagen la estira la grafica y aqui no se pinta ni se vuelca nada. Debajo
             * se queda el ultimo fotograma que pinto SOMA, tapado */
            if (!barra && !todo && barra_pintada != 1 && mc_plano(W, H)) { mc_en_plano = 1; seq_pintado = seq; barra_pintada = barra; continue; }
            if (todo || barra_pintada == 1 || mc_en_plano) fb_fill_rect(0, 0, W, H, 0);
            else if (iw) {                                                /* el fondo solo donde no llega la imagen */
                if (iy > 0) { fb_fill_rect(0, 0, W, (uint32_t)iy, 0); fb_fill_rect(0, (uint32_t)(iy + ih), W, H - (uint32_t)(iy + ih), 0); }
                if (ix > 0) { fb_fill_rect(0, 0, (uint32_t)ix, H, 0); fb_fill_rect((uint32_t)(ix + iw), 0, W - (uint32_t)(ix + iw), H, 0); }
            }
            mc_imagen(W, H, &ix, &iy, &iw, &ih);
            if (barra) { mc_barra(W, H, &mi); ult_barra_ms = now; mouse_draw_cursor(mouse_x, mouse_y); }
            fb_present();
            if (mc_en_plano) { fb_plano_quita(); mc_en_plano = 0; }          /* ya esta pintado debajo */
            if (barra) mouse_erase_cursor();
            seq_pintado = seq; barra_pintada = barra; todo = 0;
        }
        thread_sleep(8);
    }
    fb_plano_quita();                                                     /* SOMA_1617 */
    fb_pantalla_sola(0);
    kprint("[MEDIA] fin de la pantalla completa\n");
    fb_clear_fondo(0x00000000);                                           /* SOMA_584: el fondo entero (el escritorio solo repone lo que cambia) */
}
