/* SOMA_634_PRES_PRESENTAR: presentar a pantalla completa. Lo llama el escritorio (gui.c) cuando pres_completa_pedida() lo pide.
 *
 * Lo pide Presentaciones (boton Presentar, Ctrl+Intro en la ventana o la orden `presenta presentar [n]`). Mientras dura, el escritorio no
 * se dibuja: la diapositiva ajustada a la pantalla, con su transicion de entrada (fundido, empuja, barrido, zoom) y sus
 * animaciones paso a paso. Las diapositivas ocultas se saltan.
 * Teclas: Espacio, Intro, flecha derecha o abajo, Av Pag, N = siguiente paso o diapositiva; Retroceso, flecha izquierda o arriba,
 * Re Pag, P = anterior; Inicio y Fin; un numero e Intro = a esa diapositiva; B pantalla en negro y W en blanco (otra vez vuelve);
 * O la vista del orador (la actual, la siguiente, las notas y el reloj); Esc sale. Raton: clic = siguiente.
 * Solo se dibuja cuando algo cambia o hay una transicion o animacion en marcha; entre medias duerme. */
#include <stdint.h>
#include <stddef.h>
#include "pres.h"
#include "pres_completa.h"
#include "pres_core.h"
#include "fb.h"
#include "sysicon.h"
#include "mem.h"
#include "thread.h"
#include "console.h"
#include "mouse.h"
#include "idt.h"
#include "../lang/soma_str.h"

#define PC_ANIM_MS 450u

static uint32_t *pc_buf_a, *pc_buf_b, *pc_buf_c; static int pc_bw, pc_bh;
static void pc_suelta(void) { if (pc_buf_a) kfree(pc_buf_a); if (pc_buf_b) kfree(pc_buf_b); if (pc_buf_c) kfree(pc_buf_c); pc_buf_a = pc_buf_b = pc_buf_c = 0; pc_bw = pc_bh = 0; }
static int pc_reserva(int w, int h)
{
    if (pc_buf_a && pc_bw == w && pc_bh == h) return 1;
    pc_suelta();
    size_t n = (size_t)w * h * 4u;
    pc_buf_a = (uint32_t *)kmalloc(n); pc_buf_b = (uint32_t *)kmalloc(n); pc_buf_c = (uint32_t *)kmalloc(n);
    if (!pc_buf_a || !pc_buf_b || !pc_buf_c) { pc_suelta(); return 0; }
    pc_bw = w; pc_bh = h; return 1;
}
/* la siguiente (o anterior) visible desde i; -1 si no hay */
static int pc_visible(const struct pr_pres *p, int i, int paso)
{
    for (; i >= 0 && i < (int)p->n; i += paso) if (!p->d[i].oculta) return i;
    return -1;
}
/* transicion: mezcla viejo (a) y nuevo (b) en c, t de 0 a 1000 */
static void pc_trans(int tipo, const uint32_t *a, const uint32_t *b, uint32_t *c, int w, int h, int t)
{
    int s = (int)(1000 - (int64_t)(1000 - t) * (1000 - t) / 1000);       /* frena al final */
    if (tipo == PR_T_EMPUJA) {
        int dx = w * s / 1000;
        for (int y = 0; y < h; y++) {
            const uint32_t *fa = a + (size_t)y * w, *fb = b + (size_t)y * w; uint32_t *fc = c + (size_t)y * w;
            for (int x = 0; x < w; x++) fc[x] = x + dx < w ? fa[x + dx] : fb[x + dx - w];
        }
        return;
    }
    if (tipo == PR_T_BARRIDO) {                                            /* lo nuevo entra de izquierda a derecha con un borde suave */
        int borde = w / 12, xe = (int)((int64_t)(w + borde) * s / 1000) - borde;
        for (int y = 0; y < h; y++) {
            const uint32_t *fa = a + (size_t)y * w, *fb = b + (size_t)y * w; uint32_t *fc = c + (size_t)y * w;
            for (int x = 0; x < w; x++) {
                int k = x < xe ? 256 : x >= xe + borde ? 0 : 256 - (x - xe) * 256 / borde;
                if (k >= 256) fc[x] = fb[x]; else if (k <= 0) fc[x] = fa[x];
                else { uint32_t p = fa[x], q = fb[x], r = 0; for (int sh = 0; sh <= 16; sh += 8) r |= ((((p >> sh) & 255) * (uint32_t)(256 - k) + ((q >> sh) & 255) * (uint32_t)k) >> 8) << sh; fc[x] = r; }
            }
        }
        return;
    }
    if (tipo == PR_T_ZOOM) {                                               /* lo nuevo crece desde el 85 % y aparece */
        int esc = 850 + 150 * s / 1000, k = s * 256 / 1000;
        for (int y = 0; y < h; y++) {
            int sy = h / 2 + (int)((int64_t)(y - h / 2) * 1000 / esc);
            const uint32_t *fa = a + (size_t)y * w; uint32_t *fc = c + (size_t)y * w;
            for (int x = 0; x < w; x++) {
                int sx = w / 2 + (int)((int64_t)(x - w / 2) * 1000 / esc);
                uint32_t q = sx >= 0 && sx < w && sy >= 0 && sy < h ? b[(size_t)sy * w + sx] : fa[x], p = fa[x], r = 0;
                for (int sh = 0; sh <= 16; sh += 8) r |= ((((p >> sh) & 255) * (uint32_t)(256 - k) + ((q >> sh) & 255) * (uint32_t)k) >> 8) << sh;
                fc[x] = r;
            }
        }
        return;
    }
    int k = s * 256 / 1000;                                                /* fundido */
    for (size_t i = 0; i < (size_t)w * h; i++) {
        uint32_t p = a[i], q = b[i];
        c[i] = (((p >> 16 & 255) * (uint32_t)(256 - k) + (q >> 16 & 255) * (uint32_t)k) >> 8) << 16 | (((p >> 8 & 255) * (uint32_t)(256 - k) + (q >> 8 & 255) * (uint32_t)k) >> 8) << 8 | (((p & 255) * (uint32_t)(256 - k) + (q & 255) * (uint32_t)k) >> 8);
    }
}
/* la vista del orador: la actual grande, la siguiente pequena, las notas y el reloj */
static void pc_orador(const struct pr_pres *p, int d, int paso, int fase, uint32_t W, uint32_t H, uint64_t t0)
{
    fb_fill_rect(0, 0, W, H, 0x000B0F17u);
    int m = 32, aw = (int)W * 62 / 100 - m, ah = aw * PR_ALTO / pr_ancho(p);
    if (ah > (int)H - 140) { ah = (int)H - 140; aw = ah * pr_ancho(p) / PR_ALTO; }
    uint32_t *b = (uint32_t *)kmalloc((size_t)aw * ah * 4u);
    if (b) { struct pr_anim an = { paso, fase }; pres_pinta(p, d, b, aw, ah, 0, &an); fb_blit(m, 80, b, aw, ah, aw); kfree(b); }
    fb_stroke_rrect_aa(m - 1, 79, aw + 2, ah + 2, 4, 0x00FB923Cu);
    char l[64]; uint32_t q = 0; l[0] = 0; soma_str_put(l, sizeof l, &q, "Diapositiva "); soma_str_put_dec(l, sizeof l, &q, (uint32_t)d + 1);
    soma_str_put(l, sizeof l, &q, " de "); soma_str_put_dec(l, sizeof l, &q, p->n);
    int pasos = pr_pasos(&p->d[d]); if (pasos) { soma_str_put(l, sizeof l, &q, "  \xc2\xb7  paso "); soma_str_put_dec(l, sizeof l, &q, (uint32_t)paso); soma_str_put(l, sizeof l, &q, "/"); soma_str_put_dec(l, sizeof l, &q, (uint32_t)pasos); }
    si_text(m, 24, 36, l, 18, 0x00E5EAF2u, 1);
    uint32_t s = (uint32_t)((timer_get_uptime_ms() - t0) / 1000u); char rl[16]; q = 0; rl[0] = 0;
    soma_str_put_dec(rl, sizeof rl, &q, s / 60u); soma_str_putc(rl, sizeof rl, &q, ':'); if (s % 60u < 10u) soma_str_putc(rl, sizeof rl, &q, '0'); soma_str_put_dec(rl, sizeof rl, &q, s % 60u);
    si_text_r((int)W - m, 20, 44, rl, 30, 0x00FB923Cu, 1);
    int rx = m + aw + m, rw = (int)W - rx - m;
    int sig = pc_visible(p, d + 1, 1);
    si_text(rx, 80, 22, sig >= 0 ? "Siguiente" : "Es la \xc3\xbaltima", 13, 0x008592A8u, 1);
    int sw = rw, sh = sw * PR_ALTO / pr_ancho(p);
    if (sig >= 0) { uint32_t *b2 = (uint32_t *)kmalloc((size_t)sw * sh * 4u); if (b2) { pres_pinta(p, sig, b2, sw, sh, 0, 0); fb_blit(rx, 106, b2, sw, sh, sw); kfree(b2); } }
    int ny = sig >= 0 ? 106 + sh + 30 : 120;
    si_text(rx, ny, 22, "Notas", 13, 0x008592A8u, 1); ny += 30;
    const char *t = p->d[d].notas; if (!t[0]) t = "(sin notas)";
    char ln[160]; uint32_t k = 0;                                          /* las notas en lineas que caben */
    for (const char *c = t; ; c++) {
        int corta = !*c || *c == '\n';
        if (!corta) { if (k + 1 < sizeof ln) ln[k++] = *c; ln[k] = 0; if (si_text_w(ln, 17, 0) > rw && k > 1) { uint32_t e = k; while (e > 1 && ln[e - 1] != ' ') e--; char rest[160]; uint32_t rn = 0; if (e > 1) { for (uint32_t i = e; i < k; i++) rest[rn++] = ln[i]; k = e - 1; } else { rest[rn++] = ln[--k]; } ln[k] = 0; si_text(rx, ny, 26, ln, 17, 0x00E5EAF2u, 0); ny += 28; for (uint32_t i = 0; i < rn; i++) ln[i] = rest[i]; k = rn; ln[k] = 0; } }
        if (corta) { ln[k] = 0; si_text(rx, ny, 26, ln, 17, 0x00E5EAF2u, 0); ny += 28; k = 0; if (!*c) break; }
        if (ny > (int)H - 40) break;
    }
    si_text(m, (int)H - 44, 24, "Espacio / flechas: avanzar y volver   \xc2\xb7   O: vista normal   \xc2\xb7   B/W: negro/blanco   \xc2\xb7   Esc: salir", 12, 0x00566379u, 0);
}
void pres_completa(uint32_t W, uint32_t H, int desde)
{
    struct pr_pres *p = pres_actual();
    if (!p) return;
    int d = pc_visible(p, desde >= 0 && desde < (int)p->n ? desde : 0, 1);
    if (d < 0) { kprint("[PRESENTA] no hay diapositivas visibles\n"); return; }
    int sw = (int)W, sh = (int)((uint64_t)W * PR_ALTO / (uint32_t)pr_ancho(p));
    if (sh > (int)H) { sh = (int)H; sw = (int)((uint64_t)H * (uint32_t)pr_ancho(p) / PR_ALTO); }
    if (!pc_reserva(sw, sh)) { kprint("[PRESENTA] sin memoria para presentar\n"); return; }
    int ox = ((int)W - sw) / 2, oy = ((int)H - sh) / 2;
    mouse_erase_cursor();
    while (kgetc_ready()) (void)kgetc();
    fb_pantalla_sola(1);
    { char l[64]; uint32_t q = 0; soma_str_put(l, sizeof l, &q, "[PRESENTA] presentando desde la "); soma_str_put_dec(l, sizeof l, &q, (uint32_t)d + 1); soma_str_put(l, sizeof l, &q, "\n"); kprint(l); }
    uint64_t t0 = timer_get_uptime_ms(), anim_t0 = 0, trans_t0 = 0;
    int paso = 0, anima = 0, trans = 0, tipo_t = 0, dur_t = 0, todo = 1, sale = 0, orador = 0, tapa = 0, num = 0;
    uint32_t *viejo = pc_buf_a, *nuevo = pc_buf_b, *mezcla = pc_buf_c;
    struct pr_anim an = { 0, 1000 };
    pres_pinta(p, d, nuevo, sw, sh, 0, &an);
    uint32_t ver_p = pres_version();
    while (!sale) {
        uint64_t now = timer_get_uptime_ms();
        int avanza = 0, vuelve = 0, va = -1;
        int32_t dx, dy; int clk, guard = 0;
        while (guard++ < 64 && mouse_poll(&dx, &dy, &clk)) { if (clk) avanza = 1; }
        while (kgetc_ready()) {
            char c = kgetc();
            if (c == 27) sale = 1;
            else if (c >= '0' && c <= '9') num = num * 10 + (c - '0') > 999 ? num : num * 10 + (c - '0');
            else if ((c == 13 || c == 10) && num) { va = num - 1; num = 0; }
            else if (c == ' ' || c == 13 || c == 10 || c == 6 || c == 14 || c == 'n' || c == 'N' || c == 29) avanza = 1;   /* 29: Av Pag */
            else if (c == 8 || c == 127 || c == 2 || c == 16 || c == 'p' || c == 'P' || c == 28) vuelve = 1;            /* 28: Re Pag */
            else if (c == 1) va = 0;
            else if (c == 5) va = (int)p->n - 1;
            else if (c == 'o' || c == 'O') { orador = !orador; todo = 1; }
            else if (c == 'b' || c == 'B') { tapa = tapa == 1 ? 0 : 1; todo = 1; }
            else if (c == 'w' || c == 'W') { tapa = tapa == 2 ? 0 : 2; todo = 1; }
        }
        (void)console_take_super(); (void)console_take_help();
        if (sale) break;
        if (pres_version() != ver_p) { ver_p = pres_version(); if (d >= (int)p->n) d = (int)p->n - 1; struct pr_anim a2 = { paso, 1000 }; pres_pinta(p, d, nuevo, sw, sh, 0, &a2); todo = 1; }
        if (tapa && (avanza || vuelve)) { tapa = 0; todo = 1; avanza = vuelve = 0; }
        /* a donde ir */
        int dest = -1;
        if (va >= 0) { dest = pc_visible(p, va < (int)p->n ? va : (int)p->n - 1, 1); if (dest < 0) dest = pc_visible(p, va, -1); }
        else if (avanza) {
            if (anima || trans) { anima = 0; trans = 0; todo = 1; }                    /* a medias: se acaba de golpe */
            else if (paso < pr_pasos(&p->d[d])) { paso++; anima = 1; anim_t0 = now; }
            else { dest = pc_visible(p, d + 1, 1); if (dest < 0) { sale = 1; break; } }   /* despues de la ultima se sale */
        } else if (vuelve) {
            if (paso > 0 && !trans) { paso--; struct pr_anim a2 = { paso, 1000 }; pres_pinta(p, d, nuevo, sw, sh, 0, &a2); anima = 0; todo = 1; }
            else { int ant = pc_visible(p, d - 1, -1); if (ant >= 0) { d = ant; paso = pr_pasos(&p->d[d]); struct pr_anim a2 = { paso, 1000 }; pres_pinta(p, d, nuevo, sw, sh, 0, &a2); trans = 0; anima = 0; todo = 1;
                char l[64]; uint32_t q = 0; soma_str_put(l, sizeof l, &q, "[PRESENTA] diapositiva "); soma_str_put_dec(l, sizeof l, &q, (uint32_t)d + 1); soma_str_put(l, sizeof l, &q, "\n"); kprint(l); } }
        }
        if (dest >= 0 && dest != d) {                                       /* cambiar de diapositiva con su transicion */
            uint32_t *t = viejo; viejo = nuevo; nuevo = t;
            d = dest; paso = 0; anima = 0;
            struct pr_anim a2 = { 0, 1000 }; pres_pinta(p, d, nuevo, sw, sh, 0, &a2);
            tipo_t = p->d[d].trans; dur_t = p->d[d].trans_ms ? p->d[d].trans_ms : 500;
            trans = tipo_t != PR_T_CORTE && !orador; trans_t0 = timer_get_uptime_ms(); todo = 1;
            char l[64]; uint32_t q = 0; soma_str_put(l, sizeof l, &q, "[PRESENTA] diapositiva "); soma_str_put_dec(l, sizeof l, &q, (uint32_t)d + 1); soma_str_put(l, sizeof l, &q, " ("); soma_str_put(l, sizeof l, &q, pr_nombre_trans(tipo_t)); soma_str_put(l, sizeof l, &q, ")\n"); kprint(l);
        }
        /* dibujar */
        now = timer_get_uptime_ms();
        int pinta = todo;
        if (anima) {
            int f = (int)((now - anim_t0) * 1000u / PC_ANIM_MS); if (f >= 1000) { f = 1000; anima = 0; }
            struct pr_anim a2 = { paso, f }; pres_pinta(p, d, nuevo, sw, sh, 0, &a2); pinta = 1;
            if (!anima) { char l[64]; uint32_t q = 0; soma_str_put(l, sizeof l, &q, "[PRESENTA] paso "); soma_str_put_dec(l, sizeof l, &q, (uint32_t)paso); soma_str_put(l, sizeof l, &q, " de la diapositiva "); soma_str_put_dec(l, sizeof l, &q, (uint32_t)d + 1); soma_str_put(l, sizeof l, &q, "\n"); kprint(l); }
        }
        if (orador) {
            static uint32_t ult_s = ~0u; uint32_t s = (uint32_t)((now - t0) / 1000u);
            if (pinta || s != ult_s) { pc_orador(p, d, paso, anima ? (int)((now - anim_t0) * 1000u / PC_ANIM_MS) : 1000, W, H, t0); fb_present(); ult_s = s; }
            todo = 0; thread_sleep(anima ? 5 : 30); continue;
        }
        if (tapa) { if (pinta) { fb_fill_rect(0, 0, W, H, tapa == 1 ? 0 : 0x00FFFFFFu); fb_present(); } todo = 0; thread_sleep(30); continue; }
        if (trans) {
            int t = (int)((now - trans_t0) * 1000u / (uint32_t)(dur_t ? dur_t : 1)); if (t >= 1000) { t = 1000; trans = 0; }
            if (trans) { pc_trans(tipo_t, viejo, nuevo, mezcla, sw, sh, t); if (todo) fb_fill_rect(0, 0, W, H, 0); fb_blit(ox, oy, mezcla, sw, sh, sw); fb_present(); todo = 0; thread_sleep(2); continue; }
            pinta = 1;
        }
        if (pinta) { if (todo) fb_fill_rect(0, 0, W, H, 0); fb_blit(ox, oy, nuevo, sw, sh, sw); fb_present(); todo = 0; }
        thread_sleep(anima ? 2 : 12);
    }
    pc_suelta();
    fb_pantalla_sola(0);
    kprint("[PRESENTA] fin de la presentacion\n");
    fb_clear_fondo(0x00000000);
}
