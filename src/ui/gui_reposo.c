/* SOMA_584_REPOSO: el escritorio en reposo (ver src/core/reposo.c). Se incluye en gui.c, despues de gui_media_completa.c.
 * Pantalla en negro una vez y luz apagada; el bucle duerme hasta 1 s o hasta que llegue una tecla o el raton (gui_espera_aviso,
 * el mismo aviso que usa la espera del escritorio) o se abra la tapa. Nada mas se dibuja ni se mueve mientras tanto. */
#include "reposo.h"
#if defined(__x86_64__)
#include "backlight.h"
#include "cpupower.h"
#endif

static volatile int gui_espera_aviso;    /* definida mas abajo en gui.c (SOMA_560) */
static void her_reposo(uint32_t W, uint32_t H)
{
    uint64_t t0 = timer_get_uptime_ms();
    kprint(reposo_activo() == REPOSO_TAPA ? "[REPOSO] tapa cerrada: reposo\n" : "[REPOSO] reposo\n");
    mouse_erase_cursor();
    {   /* un video se pausa (la musica sigue sonando) */
        struct media_info mi; media_get_info(&mi);
        if (mi.state == 2 && mi.width && !mi.paused) media_pause_toggle();
    }
#if defined(__x86_64__)
    int perfil = cpupower_info() ? cpupower_info()->profile : -1;
    if (perfil >= 0 && perfil != CP_AHORRO) (void)cpupower_set_profile(CP_AHORRO, 0);
    (void)backlight_blank(1);
#endif
    fb_pantalla_sola(1);
    fb_fill_rect(0, 0, W, H, 0); fb_present();
    uint32_t kev = console_kbd_events();
    while (reposo_activo()) {
        gui_espera_aviso = 0;
        int32_t dx, dy; int clk, hubo = 0, guard = 0;
        while (guard++ < 64 && mouse_poll(&dx, &dy, &clk)) hubo = 1;
        while (kgetc_ready()) { (void)kgetc(); hubo = 1; }
        if (console_kbd_events() != kev) hubo = 1;
        (void)console_take_super(); (void)console_take_help();
        if (hubo && reposo_activo() != REPOSO_TAPA) { reposo_sale(); break; }   /* con la tapa cerrada, una tecla no cuenta */
        thread_sleep_aviso(1000, &gui_espera_aviso);
    }
    fb_pantalla_sola(0);
    fb_clear_fondo(0x00000000);                                           /* el fondo entero: el escritorio solo repone lo que cambia */
#if defined(__x86_64__)
    (void)backlight_blank(0);
    if (perfil >= 0 && perfil != CP_AHORRO) (void)cpupower_set_profile(perfil, 0);
#endif
    uint64_t ms = timer_get_uptime_ms() - t0;
    reposo_cuenta(ms);
    kprint("[REPOSO] fin\n");
    if (gui_bloqueo_hay_clave()) gui_bloqueo_req = GUI_BLQ_BLOQUEAR;      /* al volver, la contrasena */
    (void)H;
}
