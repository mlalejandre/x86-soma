/* SOMA_394_BLOQUEO: pantalla de bloqueo con contrasena. Se incluye en gui.c (despues de gui_ayuda.c: usa her_ay_txt y her_ay_w).
 *
 * - Al arrancar, si hay contrasena puesta (/etc/secreto/sesion.conf), el escritorio empieza bloqueado.
 * - Orden `bloqueo` (desde el terminal): bloquear ahora, poner o cambiar la contrasena, quitarla, minutos de inactividad.
 * - Tras N minutos sin tocar el teclado ni el raton (10 por defecto, /etc/bloqueo.conf), se bloquea solo. No durante una
 *   aplicacion a pantalla completa (video, juego).
 * La contrasena se escribe SIEMPRE en esta pantalla (puntos, sin eco, sin pasar por el terminal ni por su historial).
 * Tras 3 fallos seguidos hay que esperar 1, 2, 4... hasta 30 s entre intentos. */
#include "sesion.h"
#include "rng.h"
#include "llavero.h"   /* SOMA_395_LLAVERO */
#include "llm.h"
#include "huella.h"   /* SOMA_619_HUELLA */

volatile int gui_bloqueo_req;                    /* GUI_BLQ_*: lo pide la orden bloqueo (otro hilo); lo atiende el bucle */
volatile int gui_bloqueo_recarga;                /* 1 = volver a leer /etc/bloqueo.conf */
volatile int gui_bloqueo_activo;                 /* 1 mientras la pantalla esta bloqueada */
static int blq_hay = -1;                         /* -1 = sin mirar; 0/1 = hay contrasena */
static uint32_t blq_min = 10u, blq_kev, blq_fallos;
static int32_t blq_mx, blq_my;
static uint64_t blq_ult;
static int blq_con_huella, blq_dedo;              /* SOMA_619_HUELLA: se puede usar el dedo en esta peticion; se esta esperando uno */

static uint32_t blq_len(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static int blq_lee_clave(char *l, uint32_t cap)
{
    int n = vfs_read(SESION_ARCHIVO, l, cap - 1u);
    if (n <= 0) { l[0] = 0; return 0; }
    l[n] = 0;
    return sesion_linea_valida(l);
}
int gui_bloqueo_hay_clave(void) { char l[SESION_LINEA_MAX + 8]; blq_hay = blq_lee_clave(l, sizeof l); return blq_hay; }
uint32_t gui_bloqueo_minutos(void) { return blq_min; }

static void blq_carga_ajustes(void)
{
    char c[96]; int n = vfs_read(SESION_AJUSTES, c, sizeof c - 1u);
    c[n > 0 ? n : 0] = 0;
    blq_min = sesion_minutos(n > 0 ? c : 0, 10u);
}

/* ---------------------------------------------------------------- dibujo */
static void blq_draw(uint32_t w, uint32_t h, const char *titulo, const char *sub, uint32_t npuntos, const char *msg, int msg_err)
{
    fb_reset_clip();
    for (uint32_t y = 0; y < h; y += 4u) {                               /* degradado oscuro de arriba abajo */
        uint32_t t = y * 24u / (h ? h : 1u);
        fb_fill_rect(0, y, w, y + 4u <= h ? 4u : h - y, (0x0Bu + t / 3u) << 16 | (0x12u + t / 2u) << 8 | (0x20u + t));
    }
    struct rtc_time t; hora_local(&t);
    char reloj[8] = { (char)('0' + t.hour / 10u), (char)('0' + t.hour % 10u), ':', (char)('0' + t.min / 10u), (char)('0' + t.min % 10u), 0 };
    int32_t cx = (int32_t)w / 2, cy = (int32_t)h / 2;
    her_ay_txt(cx - her_ay_w(reloj, 64, 1) / 2, cy - 230, 80, reloj, 0, 64, 0x00F8FAFCu, 1);
    int32_t bw = 420, bh = 190, bx = cx - bw / 2, by = cy - 80;
    fb_fill_rrect_aa(bx, by, bw, bh, 16, 0xE0111827u);
    fb_stroke_rrect_aa(bx, by, bw, bh, 16, 0xFF334155u);
    her_ay_txt(bx + (bw - her_ay_w(titulo, 20, 1)) / 2, by + 18, 30, titulo, bw - 40, 20, 0x00F8FAFCu, 1);
    her_ay_txt(bx + (bw - her_ay_w(sub, 14, 0)) / 2, by + 52, 22, sub, bw - 40, 14, 0x0094A3B8u, 0);
    int32_t fx = bx + 40, fy = by + 88, fw = bw - 80, fh = 40;
    fb_fill_rrect_aa(fx, fy, fw, fh, 10, 0xFF0B1220u);
    fb_stroke_rrect_aa(fx, fy, fw, fh, 10, msg_err ? 0xFFF87171u : 0xFF38BDF8u);
    uint32_t np = npuntos > 24u ? 24u : npuntos;
    for (uint32_t i = 0; i < np; i++) fb_fill_rrect_aa(fx + 16 + (int32_t)i * 14, fy + 15, 10, 10, 5, 0xFFE2E8F0u);
    if (npuntos == 0) fb_fill_rect((uint32_t)(fx + 16), (uint32_t)(fy + 10), 2, 20, 0x0038BDF8u);   /* cursor */
    if (blq_dedo) {                                                      /* SOMA_619_HUELLA: una huella dibujada (arcos) junto al campo */
        int32_t hx = fx + fw - 22, hy = fy + fh / 2;
        for (int r = 4; r <= 14; r += 4) fb_stroke_rrect_aa(hx - r, hy - r - 2, 2 * r, 2 * r + 4, r, 0xFF38BDF8u);
        fb_fill_rect((uint32_t)(hx - 1), (uint32_t)(hy - 3), 2, 7, 0x0038BDF8u);
    }
    if (msg && msg[0])
        her_ay_txt(bx + (bw - her_ay_w(msg, 14, 0)) / 2, by + 140, 26, msg, bw - 30, 14, msg_err ? 0x00FCA5A5u : 0x0086EFACu, 0);
    fb_damage(0, 0, w, h);
    fb_present();
}

/* Lee una contrasena en la pantalla. 1 = Intro, 0 = Esc (solo si se_puede_salir). `out` termina en 0. */
static int blq_pide(uint32_t w, uint32_t h, const char *titulo, const char *sub, char *out, uint32_t cap, int se_puede_salir,
                    const char *msg0, int err0)
{
    uint32_t n = 0; out[0] = 0;
    const char *msg = msg0; int err = err0;
    uint64_t pinta = 0;
    while (kgetc_ready()) (void)kgetc();                                  /* lo tecleado antes de bloquear no cuenta */
    int dedo = 0; blq_dedo = 0;                                           /* SOMA_619_HUELLA */
    for (;;) {
        int32_t dx, dy; int clk, guard = 0;
        if (blq_con_huella) {                                             /* SOMA_619_HUELLA: con un lector listo, tambien el dedo */
            if (!dedo && huella_bloqueo_disponible(0) && huella_bloqueo_empieza() == 0) { dedo = 1; blq_dedo = 1; sub = "Pon el dedo en el lector o escribe tu contrase\303\261a"; pinta = 0; }
            if (dedo) {
                int r = huella_bloqueo_mira();
                if (r == HU_COINCIDE) { blq_dedo = 0; out[0] = 0; return 2; }
                if (r != HU_ESPERA) { dedo = 0; blq_dedo = 0; if (r == HU_NO_COINCIDE) { msg = "La huella no coincide"; err = 1; } pinta = 0; }
            }
        }
        fb_arranque_tick();                                              /* SOMA_929_TRANSICION: del logo a la contrasena */
        while (guard++ < 64 && mouse_poll(&dx, &dy, &clk)) {}           /* el raton no hace nada aqui */
        int cambio = 0;
        while (kgetc_ready()) {
            char c = kgetc(); cambio = 1;
            if (c == '\n' || c == '\r') { if (dedo) huella_bloqueo_para(); blq_dedo = 0; out[n] = 0; return 1; }
            if (c == 27) { if (se_puede_salir) { if (dedo) huella_bloqueo_para(); blq_dedo = 0; out[0] = 0; return 0; } n = 0; out[0] = 0; continue; }
            if (c == 8 || c == 127) {                                     /* borra un caracter entero (UTF-8) */
                while (n > 0 && ((unsigned char)out[n - 1] & 0xC0) == 0x80) n--;
                if (n > 0) n--;
                out[n] = 0; continue;
            }
            if ((unsigned char)c < 32) continue;
            if (n + 1u < cap) { out[n++] = c; out[n] = 0; msg = 0; err = 0; }
        }
        (void)console_take_super(); (void)console_take_help(); (void)console_take_cierra();           /* ni el orbe ni la ayuda mientras esta bloqueado */
        uint64_t now = timer_get_uptime_ms();
        if (cambio || now - pinta >= 1000u) {                             /* el reloj se mueve una vez por segundo */
            uint32_t vis = 0; for (uint32_t i = 0; i < n; i++) if (((unsigned char)out[i] & 0xC0) != 0x80) vis++;
            blq_draw(w, h, titulo, sub, vis, msg, err);
            pinta = now;
        }
        thread_sleep(16);
    }
}

static void blq_espera(uint32_t w, uint32_t h, uint32_t ms)
{
    uint64_t fin = timer_get_uptime_ms() + ms;
    for (;;) {
        uint64_t now = timer_get_uptime_ms();
        if (now >= fin) break;
        char m[64]; uint32_t s = (uint32_t)((fin - now + 999u) / 1000u);
        const char *a = "Demasiados intentos: espera "; uint32_t p = 0;
        while (a[p]) { m[p] = a[p]; p++; }
        if (s >= 10u) m[p++] = (char)('0' + s / 10u);
        m[p++] = (char)('0' + s % 10u); m[p++] = ' '; m[p++] = 's'; m[p] = 0;
        blq_draw(w, h, "SOMA est\303\241 bloqueado", "Escribe tu contrase\303\261a y pulsa Intro", 0, m, 1);
        while (kgetc_ready()) (void)kgetc();
        thread_sleep(200);
    }
}

/* SOMA_395_LLAVERO: con la contrasena correcta, abre el llavero (o lo crea la primera vez; y rehace un archivo v1 del 394) */
static void blq_abre_llavero(const char *p, int ver, uint8_t k[32])
{
    if (ver == 1) {                                        /* v1: el archivo guardaba un valor del que se sacaria la clave */
        char l[SESION_LINEA_MAX + 8]; uint8_t sal[16]; rng_bytes(sal, sizeof sal);
        uint32_t n = 0;
        if (sesion_crea_k(l, sizeof l, p, sal, SESION_ITER, k) != 0) return;
        while (l[n]) n++;
        if (vfs_write(SESION_ARCHIVO, l, n) < 0) return;
        for (uint32_t i = 0; i < sizeof l; i++) l[i] = 0;
        kprint("[BLOQUEO] archivo de la contrasena actualizado (v2)\n");
    }
    if (llavero_abierto()) return;
    if (llavero_existe() ? llavero_abre(k) : llavero_crea(k)) llm_conf_recarga();
    if (llavero_abierto()) (void)llm_semilla_usb();   /* SOMA_410_IA_EQUIPO: IA.TXT del pendrive, que esperaba al llavero */
}

/* Pide la contrasena actual hasta que sea correcta (o Esc, si se puede salir). 1 = correcta (y el llavero queda abierto). */
static int blq_comprueba(uint32_t w, uint32_t h, const char *titulo, const char *sub, int se_puede_salir)
{
    char l[SESION_LINEA_MAX + 8], p[SESION_MAX_LEN + 8];
    const char *msg = 0; int err = 0;
    for (;;) {
        if (!blq_lee_clave(l, sizeof l)) return 1;                         /* ya no hay contrasena (se quito o se estropeo) */
        blq_con_huella = !se_puede_salir;                                 /* SOMA_619_HUELLA: solo para desbloquear, nunca para cambiar la contrasena */
        int pr = blq_pide(w, h, titulo, sub, p, sizeof p, se_puede_salir, msg, err);
        blq_con_huella = 0;
        if (pr == 2) { blq_fallos = 0; return 1; }                         /* el dedo (el llavero ya estaba abierto: la politica lo exige) */
        if (!pr) return 0;
        blq_draw(w, h, titulo, "Comprobando...", 0, 0, 0);
        uint8_t k[32];
        int ver = sesion_desbloquea(l, p, k);
        if (ver) blq_abre_llavero(p, ver, k);
        for (uint32_t i = 0; i < sizeof p; i++) p[i] = 0;
        for (int i = 0; i < 32; i++) k[i] = 0;
        if (ver) { blq_fallos = 0; huella_bloqueo_clave_ok(); return 1; }   /* SOMA_619_HUELLA: desde aqui, el dedo vale (48 h) */
        blq_fallos++;
        kprint("[BLOQUEO] contrasena incorrecta\n");
        uint32_t e = sesion_espera_ms(blq_fallos);
        if (e) blq_espera(w, h, e);
        msg = "Contrase\303\261a incorrecta"; err = 1;
    }
}

static int blq_guarda_nueva(uint32_t w, uint32_t h)
{
    char a[SESION_MAX_LEN + 8], b[SESION_MAX_LEN + 8], l[SESION_LINEA_MAX + 8];
    const char *msg = 0; int err = 0, r = 0;
    for (;;) {
        if (!blq_pide(w, h, "Nueva contrase\303\261a", "De 4 a 64 caracteres. Esc para cancelar", a, sizeof a, 1, msg, err)) break;
        if (!sesion_clave_valida(a)) { msg = "Tiene que tener de 4 a 64 caracteres"; err = 1; continue; }
        if (!blq_pide(w, h, "Rep\303\255tela", "Escribe la misma otra vez. Esc para cancelar", b, sizeof b, 1, 0, 0)) break;
        int igual = 1; for (uint32_t i = 0; i < sizeof a; i++) { if (a[i] != b[i]) igual = 0; if (!a[i] && !b[i]) break; }
        if (!igual) { msg = "No coinciden: vuelve a empezar"; err = 1; continue; }
        blq_draw(w, h, "Nueva contrase\303\261a", "Guardando...", 0, 0, 0);
        uint8_t sal[16], k[32]; rng_bytes(sal, sizeof sal);
        if (sesion_crea_k(l, sizeof l, a, sal, SESION_ITER, k) == 0) {
            /* SOMA_395_LLAVERO: primero la clave del llavero (si falla, la contrasena vieja sigue abriendo todo) */
            int llv = llavero_abierto() ? llavero_cambia(k) : (!llavero_existe() && llavero_crea(k));
            if (llv && vfs_write(SESION_ARCHIVO, l, blq_len(l)) >= 0) r = 1;
            if (llv) llm_conf_recarga();
        }
        for (int i = 0; i < 32; i++) k[i] = 0;
        kprint(r ? "[BLOQUEO] contrasena guardada\n" : "[BLOQUEO] no se pudo guardar la contrasena\n");
        break;
    }
    for (uint32_t i = 0; i < sizeof a; i++) { a[i] = 0; b[i] = 0; }
    for (uint32_t i = 0; i < sizeof l; i++) l[i] = 0;
    return r;
}

static void her_bloqueo_run(uint32_t w, uint32_t h, int modo)
{
    mouse_erase_cursor();
    gui_bloqueo_activo = 1; clip_tapa(1); fb_tr_off(); fb_cguard_keep(0);   /* SOMA_954_LLAVE: nada de lo de detras asoma */
    if (modo == GUI_BLQ_BLOQUEAR) {
        if (gui_bloqueo_hay_clave()) {
            kprint("[BLOQUEO] pantalla bloqueada\n");
            blq_comprueba(w, h, "SOMA est\303\241 bloqueado", "Escribe tu contrase\303\261a y pulsa Intro", 0);
            kprint("[BLOQUEO] desbloqueada\n");
        }
    } else if (modo == GUI_BLQ_PONER) {
        if (!gui_bloqueo_hay_clave() || blq_comprueba(w, h, "Cambiar la contrase\303\261a", "Primero, la contrase\303\261a actual. Esc para cancelar", 1))
            blq_guarda_nueva(w, h);
    } else if (modo == GUI_BLQ_QUITAR) {
        if (gui_bloqueo_hay_clave() && blq_comprueba(w, h, "Quitar la contrase\303\261a", "Escribe la contrase\303\261a actual. Esc para cancelar", 1)) {
            if (llavero_quita()) {                         /* SOMA_395_LLAVERO: primero se descifra todo */
                vfs_delete(SESION_ARCHIVO);
                kprint("[BLOQUEO] contrasena quitada: el escritorio ya no se bloquea\n");
            } else kprint("[BLOQUEO] no se pudo descifrar el llavero: la contrasena se mantiene\n");
        }
    }
    gui_bloqueo_hay_clave();
    gui_bloqueo_activo = 0; clip_tapa(0);
    blq_ult = timer_get_uptime_ms();
}

/* Cada vuelta del bucle del escritorio. 1 = se ha mostrado la pantalla de bloqueo (hay que repintar todo). */
static int her_bloqueo_tick(uint32_t w, uint32_t h)
{
    uint64_t now = timer_get_uptime_ms();
    if (blq_hay < 0) {                                                    /* la primera vuelta: al arrancar */
        blq_carga_ajustes();
        blq_ult = now; blq_kev = console_kbd_events(); blq_mx = mouse_x; blq_my = mouse_y;
        if (gui_bloqueo_hay_clave() && !gui_bloqueo_req) gui_bloqueo_req = GUI_BLQ_BLOQUEAR;
    }
    if (gui_bloqueo_recarga) { gui_bloqueo_recarga = 0; blq_carga_ajustes(); blq_ult = now; }
    uint32_t kev = console_kbd_events();
    if (kev != blq_kev || mouse_x != blq_mx || mouse_y != blq_my || fb_user_exclusive()) {
        blq_kev = kev; blq_mx = mouse_x; blq_my = mouse_y; blq_ult = now;
    }
    int modo = gui_bloqueo_req;
    if (!modo && blq_hay == 1 && blq_min && now - blq_ult >= (uint64_t)blq_min * 60000u) {
        modo = GUI_BLQ_BLOQUEAR;
        kprint("[BLOQUEO] sin actividad: se bloquea\n");
    }
    if (!modo) return 0;
    gui_bloqueo_req = 0;
    her_bloqueo_run(w, h, modo);
    blq_kev = console_kbd_events(); blq_mx = mouse_x; blq_my = mouse_y;
    return 1;
}
