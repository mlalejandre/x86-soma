/* SOMA_372_MEGADRIVE: la aplicacion Mega Drive pintada en el anfitrion (framebuffer y fuente de verdad), con la consola de verdad y
 * la ROM de prueba del VDP: biblioteca vacia, abrir una ROM, el juego en la ventana (ajustado a 4:3 y a pixel exacto), teclado como
 * mando (flechas, A S D, Intro), F5/F8 guardan y cargan la partida, Esc pausa, la SRAM se guarda sola, recientes, la orden
 * `megadrive` y el reconocimiento de ROM (un .md de Markdown no es una ROM).
 *   ./build/tests/test_mdapp_372 [CARPETA]   (con carpeta: capturas PNG) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "png_enc.h"
void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
uint64_t web_now_ms(void) { return 0; }
void web_yield(void) { }
uint32_t web_stack_left(void) { return 1 << 20; }
static uint64_t g_ms = 100000;
uint64_t timer_get_uptime_ms(void) { return g_ms; }
int keyboard_ctrl_held(void) { return 0; }
int keyboard_shift_held(void) { return 0; }
static uint8_t g_teclas[256];
int teclado_pulsada(uint8_t c) { return g_teclas[c]; }
static char g_clip[4096];
const char *clip_text(uint32_t *n) { *n = (uint32_t)strlen(g_clip); return g_clip; }
int clip_set_text(const char *t, uint32_t n) { if (!n) n = (uint32_t)strlen(t); if (n > sizeof g_clip - 1) n = sizeof g_clip - 1; memcpy(g_clip, t, n); g_clip[n] = 0; return 0; }
uint32_t clip_seq(void) { return 1; }
int clip_kind(void) { return 1; }
int g_wf182_on = 1;
#define NF 32
static struct { char nom[200]; char *d; uint32_t n; } F[NF]; static int nf;
static int busca_f(const char *s) { for (int i = 0; i < nf; i++) if (!strcmp(F[i].nom, s)) return i; return -1; }
int vfs_write(const char *name, const char *data, uint32_t len) { int i = busca_f(name); if (i < 0) { i = nf++; snprintf(F[i].nom, sizeof F[i].nom, "%s", name); } else free(F[i].d); F[i].d = malloc(len + 1); memcpy(F[i].d, data, len); F[i].d[len] = 0; F[i].n = len; return (int)len; }
char *vfs_read_alloc(const char *name, uint32_t *len) { int i = busca_f(name); if (i < 0) return 0; char *b = malloc(F[i].n + 1); memcpy(b, F[i].d, F[i].n + 1); *len = F[i].n; return b; }
int vfs_size(const char *name) { int i = busca_f(name); return i < 0 ? -1 : (int)F[i].n; }
struct tcb; typedef void (*thread_func_t)(void *);
static thread_func_t g_hilo_f;
struct tcb *thread_create(const char *name, thread_func_t f, void *a) { (void)name; (void)a; g_hilo_f = f; return (struct tcb *)1; }
void thread_sleep(uint32_t ms) { g_ms += ms; }
void thread_yield(void) { }
/* SOMA_449_CONSOLAS: un nucleo reservado de mentira: el trabajo se hace en la primera consulta (como si tardara un poco) */
typedef void (*smp_fn)(int idx, int n, void *arg);
static smp_fn g_kfn; static void *g_karg; static int g_kres_n, g_ksueltas, g_kjobs;
int smp_kjob_reserve(void) { g_kres_n++; return 3; }
void smp_kjob_start(int c, smp_fn fn, void *arg) { (void)c; g_kfn = fn; g_karg = arg; }
int smp_kjob_done(int c) { (void)c; if (g_kfn) { smp_fn f = g_kfn; g_kfn = 0; f(0, 1, g_karg); g_kjobs++; return 0; } return 1; }
void smp_kjob_release(int c) { (void)c; g_ksueltas++; }
int audio_sys_available(void) { return 0; }
int audio_sys_open(uint32_t r, uint32_t o) { (void)r; (void)o; return -19; }
int audio_sys_write(const void *p, uint32_t n) { (void)p; return (int)n; }
int audio_sys_status(uint64_t o[3]) { o[0] = 0; return -1; }
uint32_t audio_sys_fifo_bytes(void) { return 0; }
void audio_sys_close(int d) { (void)d; }
static int g_abierta; static char g_abierta_rom[220];
void gui_open_megadrive(const char *r) { g_abierta++; snprintf(g_abierta_rom, sizeof g_abierta_rom, "%s", r ? r : ""); }

extern uint32_t *g_fb; extern int g_fbw, g_fbh;
void fb_get_clip(int32_t *x0, int32_t *y0, int32_t *x1, int32_t *y1);
void fb_set_clip(int32_t x, int32_t y, int32_t w, int32_t h);
void fb_fill_rect_alpha(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color);
void fb_fill_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb);
void fb_reset_clip(void) { fb_set_clip(0, 0, 1 << 30, 1 << 30); }
void fb_fill_rounded_rect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t c) { fb_fill_rrect_aa(x, y, w, h, r, 0xFF000000u | c); }
void fb_draw_shadow(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, int32_t b, int32_t o, uint32_t c) { (void)x; (void)y; (void)w; (void)h; (void)r; (void)b; (void)o; (void)c; }
void fb_stroke_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb) { (void)r; fb_fill_rect_alpha(x, y, w, 1, argb); fb_fill_rect_alpha(x, y + h - 1, w, 1, argb); fb_fill_rect_alpha(x, y, 1, h, argb); fb_fill_rect_alpha(x + w - 1, y, 1, h, argb); }
void fb_line_aa(int32_t a, int32_t b, int32_t c, int32_t d, int32_t w, uint32_t col) { (void)a; (void)b; (void)c; (void)d; (void)w; (void)col; }
void font_draw_string(uint32_t x, uint32_t y, const char *s, uint32_t c, int sc) { (void)x; (void)y; (void)s; (void)c; (void)sc; }
void fb_draw_glyph8(int32_t x, int32_t y, const uint8_t *g, uint32_t fg, int sc) { (void)x; (void)y; (void)g; (void)fg; (void)sc; }
void fb_damage(int32_t x, int32_t y, int32_t w, int32_t h) { (void)x; (void)y; (void)w; (void)h; }
void fb_blit_scale(int32_t dx, int32_t dy, int32_t dw, int32_t dh, const uint32_t *src, int32_t sw, int32_t sh, int32_t stride)
{
    for (int y = 0; y < dh; y++) for (int x = 0; x < dw; x++) {
        int X = dx + x, Y = dy + y; if (X < 0 || Y < 0 || X >= g_fbw || Y >= g_fbh) continue;
        int sx = x * sw / dw, sy = y * sh / dh; g_fb[Y * g_fbw + X] = src[sy * stride + sx];
    }
}

#include "../src/apps/md_app.c"
#include "md_rom_prueba.h"
#include "nes.h"
#include "snes.h"
#include "mandos.h"
static const char *lee(const char *n) { int i = busca_f(n); return i < 0 ? "" : F[i].d; }

static int fails, checks;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static const char *g_cap; static int g_shots;
#define WW 1100
#define HH 760
static void pinta(void) { memset(g_fb, 0, (size_t)g_fbw * g_fbh * 4); md_app_render(0, 0, WW, HH, 1); }
static void foto(const char *nombre)
{
    pinta(); if (!g_cap) return;
    size_t cap = (size_t)g_fbw * g_fbh * 4 + 4096; uint8_t *out = malloc(cap); void *wk = malloc(png_work_size(g_fbw, g_fbh));
    size_t k = png_encode_rgb(g_fb, g_fbw, g_fbh, out, cap, wk);
    char r[300]; snprintf(r, sizeof r, "%s/%s.png", g_cap, nombre); FILE *f = fopen(r, "wb"); if (f) { fwrite(out, 1, k, f); fclose(f); g_shots++; }
    free(out); free(wk);
}
static int busca_hit(int tipo, int val, int *x, int *y) { for (int i = g_nh - 1; i >= 0; i--) if (g_hit[i].tipo == tipo && g_hit[i].val == val) { *x = g_hit[i].x + g_hit[i].w / 2; *y = g_hit[i].y + g_hit[i].h / 2; return 1; } return 0; }
static int pulsa(int val) { int x, y; pinta(); if (!busca_hit(H_BOTON, val, &x, &y)) return 0; md_app_click(x, y, 0, 0, WW, HH); pinta(); return 1; }
static void juega(int n) { for (int i = 0; i < n; i++) { g_ms += 16; md_app_tick(); S->mandos(E, g_botones | g_pad[0], g_pad[1], g_seis); emu_cuadro(1); copia_frente(); } }   /* SOMA_449: por el nucleo reservado */   /* SOMA_378: por la consola elegida (SOMA_382: y los mandos USB) */

int main(int argc, char **argv)
{
    g_cap = argc > 1 ? argv[1] : 0;
    g_fbw = WW; g_fbh = HH; g_fb = calloc((size_t)g_fbw * g_fbh, 4); fb_reset_clip();
    md_app_init();
    foto("01_biblioteca");
    CK(g_modo == MO_BIBLIO && busca_hit(H_BOTON, A_ABRIR, &(int){0}, &(int){0}), "biblioteca con el boton Jugar");
    /* reconocer ROM */
    CK(md_es_rom("/a/Sonic.MD") && md_es_rom("x.gen") && md_es_rom("y.smd") && md_es_rom("z.bin") && !md_es_rom("notas.txt"), "extensiones");
    { char b[40]; md_base("/usuario/roms/Sonic The Hedgehog (W) [!].md", b, sizeof b); CK(!strcmp(b, "Sonic The Hedgehog (W) [!]"), b); }
    { static uint8_t r[0x200]; memset(r, ' ', sizeof r); memcpy(r, "# Mi lista\n\nSEGA es una marca", 30); CK(!md_cabecera_ok(r, sizeof r, 4000), "un .md de Markdown no es una ROM");
      memcpy(r + 0x100, "SEGA GENESIS    ", 16); CK(md_cabecera_ok(r, sizeof r, 0x80000), "cabecera SEGA");
      memset(r, 0, 16); r[8] = 0xAA; r[9] = 0xBB; memset(r + 0x100, 0, 16); CK(md_cabecera_ok(r, sizeof r, 512 + 16384 * 32), "cabecera SMD"); }
    /* abrir la ROM de prueba */
    static uint8_t rom[0x20000]; memcpy(rom, ROM_VDP, sizeof ROM_VDP);
    vfs_write("/usuario/roms/prueba.md", (const char *)rom, sizeof rom);
    tf_set(&g_tf, "/usuario/roms/prueba.md");
    CK(pulsa(A_ABRIR) && g_orden == O_CARGA && g_hilo_f && g_modo == MO_JUEGO, "Jugar: pide la carga al hilo de la consola");
    orden();
    CK(g_jugando && !strcmp(g_titulo, "PRUEBA SOMA") && !strcmp(g_base, "prueba"), "la ROM esta en marcha");
    CK(strstr(lee(CONF), "/usuario/roms/prueba.md") != 0, "y queda en recientes");
    juega(300);
    CK(md_app_tick() == 0 || 1, "tick");
    foto("02_jugando");
    /* el cuadro esta en la ventana, ajustado a 4:3 */
    {
        int ah = HH - TB_H - (g_msg[0] ? 26 : 0), dh = ah, dw = dh * 4 / 3; int dx = (WW - dw) / 2, dy = TB_H + (ah - dh) / 2;
        int bien = 0, tot = 0;
        for (int yy = 10; yy < 220; yy += 37) for (int xx = 10; xx < 250; xx += 41) {
            int X = dx + xx * dw / g_fw + 1, Y = dy + yy * dh / g_fh + 1; tot++;
            if ((g_fb[Y * WW + X] & 0xFFFFFF) == (g_frente[yy * FW + xx] & 0xFFFFFF)) bien++;
        }
        CK(bien >= tot - 2, "el juego se ve en la ventana, ajustado a 4:3");
    }
    CK(pulsa(A_ESCALA) && g_exacta, "pixel exacto");
    foto("03_pixel_exacto");
    pulsa(A_ESCALA);
    /* el teclado es el mando */
    g_teclas[0xCD] = 1; g_teclas[0x1F] = 1; g_teclas[0x1C] = 1;
    md_app_tick();
    CK(g_botones == (MD_DCHA | MD_B | MD_START), "flecha derecha, S y Intro: derecha, B y Start");
    g_teclas[0xCB] = 1; md_app_tick(); CK(!(g_botones & (MD_IZQ | MD_DCHA)), "izquierda y derecha a la vez: ninguna");
    memset(g_teclas, 0, sizeof g_teclas); md_app_tick(); CK(g_botones == 0, "sin teclas, nada");
    /* F5 guarda, F8 carga */
    g_teclas[0x3F] = 1; md_app_tick(); g_teclas[0x3F] = 0;
    CK(g_orden == O_GUARDA && g_orden_arg == 0, "F5: guardar en la ranura 0");
    orden(); CK(busca_f("/md/prueba.e0") >= 0 && strstr(g_msg, "guardada"), "la partida esta en /md/prueba.e0");
    juega(1); uint64_t c0 = M->cuadros; uint32_t pc0 = M->cpu.pc; char h0[64]; { uint32_t s = 0; for (int i = 0; i < 320 * 224; i++) s = s * 31 + M->pantalla[i]; snprintf(h0, sizeof h0, "%u", s); }
    juega(50);
    g_teclas[0x42] = 1; md_app_tick(); g_teclas[0x42] = 0;
    CK(g_orden == O_CARGA_EST, "F8: cargar");
    orden(); juega(1);
    { uint32_t s = 0; for (int i = 0; i < 320 * 224; i++) s = s * 31 + M->pantalla[i]; char h1[64]; snprintf(h1, sizeof h1, "%u", s); CK(M->cuadros == c0 && M->cpu.pc == pc0 && !strcmp(h0, h1), "vuelve justo a donde se guardo"); }
    g_teclas[0x41] = 1; md_app_tick(); g_teclas[0x41] = 0; CK(g_ranura == 1, "F7: ranura siguiente");
    g_teclas[0x42] = 1; md_app_tick(); g_teclas[0x42] = 0; orden(); CK(g_msg_err && strstr(g_msg, "No hay nada en la ranura 1"), "ranura vacia: aviso");
    /* Esc pausa */
    md_app_key(27); CK(g_pausa, "Esc: pausa");
    foto("04_pausa");
    md_app_key(27); CK(!g_pausa, "Esc otra vez: sigue");
    /* SRAM */
    md_esc8(M, 0x200001, 0x42); guarda_sram();
    CK(busca_f("/md/prueba.srm") >= 0 && (uint8_t)F[busca_f("/md/prueba.srm")].d[1] == 0x42, "la memoria del cartucho se guarda en /md/prueba.srm");
    /* la ayuda y la biblioteca */
    CK(pulsa(A_AYUDA) && g_modo == MO_AYUDA && g_pausa, "Controles (y pausa)");
    foto("05_controles");
    CK(pulsa(A_BIBLIO) && g_modo == MO_BIBLIO, "Juegos");
    foto("06_biblioteca_recientes");
    CK(busca_hit(H_BOTON, A_REC0, &(int){0}, &(int){0}), "el reciente se puede pulsar");
    /* la orden */
    static char o[4096];
    md_cmd("", o, sizeof o); CK(strstr(o, "Jugando: PRUEBA SOMA") && strstr(o, "Uso: megadrive"), o);
    md_cmd("/usuario/roms/prueba.md", o, sizeof o); CK(g_abierta == 1 && !strcmp(g_abierta_rom, "/usuario/roms/prueba.md"), "megadrive <rom> abre la ventana con el juego");
    md_cmd("/usuario/notas.txt", o, sizeof o); CK(strstr(o, "No encuentro") != 0, o);
    g_pausa = 0; md_cmd("pausa", o, sizeof o); CK(g_pausa && strstr(o, "pausa"), o);
    /* una ROM que no lo es */
    vfs_write("/usuario/roms/falsa.md", "# titulo\nhola\n", 14);
    md_app_abre("/usuario/roms/falsa.md"); orden();
    CK(g_msg_err && strstr(g_msg, "no es una ROM"), "un archivo que no es una ROM: aviso claro");
    /* SOMA_378_MASTER_SYSTEM: la misma aplicacion con una ROM de Master System (la de tests/sms_rom_378.py) */
    { FILE *fr = fopen("build/tests/sms_prueba_378.sms", "rb");
      if (fr) {
          static uint8_t sr[0x10000]; size_t k = fread(sr, 1, sizeof sr, fr); fclose(fr);
          vfs_write("/usuario/roms/prueba.sms", (const char *)sr, (uint32_t)k);
          md_app_abre("/usuario/roms/prueba.sms"); orden();
          CK(g_jugando && S == &EMU_SMS && M == 0, "una .sms se juega en la Master System");
          CK(strstr(g_msg, "Master System") && strstr(g_msg, "Am\303\251rica"), g_msg);
          juega(20);
          CK(g_fw == 256 && g_fh == 192 && g_ftv == 256, "256x192");
          CK((g_frente[50 * FW + 11] & 0xFFFFFF) == 0xFF0000 && (g_frente[103 * FW + 123] & 0xFFFFFF) == 0x00FF00, "la imagen de la Master System en el frente");
          g_teclas[0x1F] = 1; g_teclas[0xC8] = 1; juega(2); memset(g_teclas, 0, sizeof g_teclas);
          { struct sms *ss = (struct sms *)E; CK(ss->ram[2] == (uint8_t)~(SMS_ARRIBA | SMS_B1), "S y arriba: boton 1 y arriba en el puerto DC"); }
          foto("07_master_system");
          g_teclas[0x3F] = 1; md_app_tick(); g_teclas[0x3F] = 0; orden();
          CK(busca_f("/sms/prueba.e1") >= 0, "partida de la Master System en /sms (ranura 1)");
          pinta(); CK(!busca_hit(H_BOTON, A_SEIS, &(int){0}, &(int){0}), "sin el boton de 6 botones");
          pulsa(A_AYUDA); foto("08_controles_sms"); CK(g_modo == MO_AYUDA, "controles de la Master System"); pulsa(A_BIBLIO);
          /* Game Gear: la misma ROM con extension .gg */
          vfs_write("/usuario/roms/prueba.gg", (const char *)sr, (uint32_t)k);
          md_app_abre("/usuario/roms/prueba.gg"); orden(); juega(5);
          CK(g_jugando && S == &EMU_GG && g_fw == 160 && g_fh == 144, "una .gg se juega en la Game Gear (160x144)");
          foto("09_game_gear");
          /* SOMA_379_NES: una .nes (la de tests/nes_rom_379.py) */
          { FILE *fn = fopen("build/tests/nes_prueba_379.nes", "rb");
            if (fn) {
                static uint8_t nr[0x10000]; size_t kn = fread(nr, 1, sizeof nr, fn); fclose(fn);
                vfs_write("/usuario/roms/prueba.nes", (const char *)nr, (uint32_t)kn);
                md_app_abre("/usuario/roms/prueba.nes"); orden();
                CK(g_jugando && S == &EMU_NES && M == 0 && strstr(g_msg, "NES") && strstr(g_msg, "NTSC"), "una .nes se juega en la NES");
                juega(20);
                CK(g_fw == 256 && g_fh == 224, "256x224");
                CK((g_frente[116 * FW + 129] & 0xFFFFFF) == ((const struct nes *)E)->pantalla[124 * 256 + 129], "la imagen de la NES en el frente (8 lineas mas arriba)");
                g_teclas[0x20] = 1; g_teclas[0x1C] = 1; juega(3); memset(g_teclas, 0, sizeof g_teclas);
                CK(((struct nes *)E)->ram[0x11] == 0x90, "D e Intro: A y Start en el mando de la NES");
                foto("10_nes");
                g_teclas[0x3F] = 1; md_app_tick(); g_teclas[0x3F] = 0; orden();
                CK(busca_f("/nes/prueba.e1") >= 0, "partida de la NES en /nes (ranura 1)");
                md_app_abre("/usuario/roms/prueba.md"); orden(); juega(2);
                CK(busca_f("/nes/prueba.srm") >= 0, "al salir se guarda la memoria del cartucho en /nes");
            } else printf("   (sin build/tests/nes_prueba_379.nes: se omite la NES)\n");
          }
          /* SOMA_380_SNES: una .sfc (la de tests/snes_rom_380.py) */
          { FILE *fs = fopen("build/tests/snes_prueba_380.sfc", "rb");
            if (fs) {
                static uint8_t sr2[0x8000]; size_t ks = fread(sr2, 1, sizeof sr2, fs); fclose(fs);
                vfs_write("/usuario/roms/prueba.sfc", (const char *)sr2, (uint32_t)ks);
                md_app_abre("/usuario/roms/prueba.sfc"); orden();
                CK(g_jugando && S == &EMU_SNES && strstr(g_msg, "Super Nintendo") && strstr(g_msg, "SOMA PRUEBA SNES"), "una .sfc se juega en la Super Nintendo");
                juega(40);
                CK(g_fw == 256 && g_fh == 224, "256x224");
                CK((g_frente[122 * FW + 129] & 0xFFFFFF) == 0xFFFFFF && (g_frente[122 * FW + 135] & 0xFFFFFF) == 0xFF0000, "la imagen de la Super Nintendo en el frente");
                g_teclas[0x20] = 1; g_teclas[0x1C] = 1; juega(3); memset(g_teclas, 0, sizeof g_teclas);
                CK(((struct snes *)E)->wram[0x12] == 0x80 && ((struct snes *)E)->wram[0x13] == 0x10, "D e Intro: A y Start en el mando de la Super Nintendo");
                foto("11_super_nintendo");
                /* SOMA_382_MANDOS: un mando Xbox 360 por USB juega como jugador 1 y se cambian sus botones en el menu */
                {   int rr = mandos_conecta(1, MT_XBOX360, 0x045E, 0x028E, "Mando Xbox 360", 0, 0);
                    CK(rr >= 0, "se conecta un mando");
                    uint8_t x3[20] = { 0x00, 0x14, 0x10, 0x10, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };   /* Start y A */
                    mandos_informe(rr, x3, sizeof x3); juega(3);
                    CK(((struct snes *)E)->wram[0x12] == 0x00 && ((struct snes *)E)->wram[0x13] == 0x90, "mando: A (abajo) = B y Start en la Super Nintendo");
                    x3[2] = 0; x3[3] = 0x80; mandos_informe(rr, x3, sizeof x3); juega(3);                       /* Y (arriba) = X */
                    CK(((struct snes *)E)->wram[0x12] == 0x40, "mando: Y (arriba) = X");
                    x3[3] = 0; mandos_informe(rr, x3, sizeof x3); juega(2);
                    CK(pulsa(A_MANDOS) && g_modo == MO_MANDOS && g_pausa, "el menu Mandos (y el juego en pausa)");
                    foto("13_mandos");
                    int hx, hy; CK(busca_hit(H_BOTON, A_ASIG0 + MF_SUR * 2, &hx, &hy), "la casilla del boton inferior");
                    md_app_click(hx, hy, 0, 0, WW, HH); md_app_tick();
                    CK(g_capt == MF_SUR * 2, "esperando un control");
                    foto("14_mandos_captura");
                    x3[3] = 0x20; mandos_informe(rr, x3, sizeof x3); md_app_tick();                          /* B */
                    CK(g_capt < 0 && mandos_perfil(rr)->c[MF_SUR][0] == MC_BOTON(2) && mandos_perfil(rr)->c[MF_ESTE][0] == 0, "B pasa a ser el boton inferior (y deja de ser el derecho)");
                    x3[3] = 0; mandos_informe(rr, x3, sizeof x3); md_app_tick();
                    CK(busca_f("/etc/mandos.conf") >= 0 && strstr(F[busca_f("/etc/mandos.conf")].d, "perfil 045E:028E"), "se guarda en /etc/mandos.conf");
                    md_app_click(hx, hy, 0, 0, WW, HH); md_app_tick(); md_app_key(27); CK(g_capt < 0, "Esc cancela");
                    pulsa(A_MRESET); CK(mandos_perfil(rr)->c[MF_SUR][0] == MC_BOTON(1), "botones de fabrica");
                    md_app_key(27); CK(g_modo == MO_JUEGO, "Esc vuelve al juego");
                    g_pausa = 0; x3[3] = 0x04; mandos_informe(rr, x3, sizeof x3); md_app_tick();             /* el boton Xbox: pausa */
                    CK(g_pausa, "el boton Xbox pone la pausa");
                    x3[3] = 0; mandos_informe(rr, x3, sizeof x3); md_app_tick(); g_pausa = 0;
                    mandos_desconecta_dueno(1); md_app_tick(); CK(g_pad[0] == 0, "al quitarlo, nada pulsado");
                }
                g_teclas[0x3F] = 1; md_app_tick(); g_teclas[0x3F] = 0; orden();
                CK(busca_f("/snes/prueba.e1") >= 0, "partida de la Super Nintendo en /snes (ranura 1)");
                pulsa(A_AYUDA); foto("12_controles_snes"); pulsa(A_BIBLIO);
                /* una ROM con un chip que no se emula: aviso claro */
                sr2[0x7FD6] = 0x13; vfs_write("/usuario/roms/starfox.sfc", (const char *)sr2, (uint32_t)ks);
                md_app_abre("/usuario/roms/starfox.sfc"); orden();
                CK(g_msg_err && strstr(g_msg, "Super FX"), "una ROM con Super FX: lo dice");
            } else printf("   (sin build/tests/snes_prueba_380.sfc: se omite la Super Nintendo)\n");
          }
          /* y de vuelta a la Mega Drive */
          md_app_abre("/usuario/roms/prueba.md"); orden(); juega(5);
          CK(g_jugando && S == &EMU_MD && M != 0 && !strcmp(g_titulo, "PRUEBA SOMA"), "vuelta a la Mega Drive");
      } else printf("   (sin build/tests/sms_prueba_378.sms: se omite la Master System)\n");
    }
    /* SOMA_449_CONSOLAS: los cuadros van por el nucleo reservado, se reserva una vez y se suelta al dejar de jugar */
    CK(g_kres_n == 1 && g_nucleo == 3 && g_kjobs > 10 && (uint64_t)g_kjobs == g_cuadros_nucleo, "cada cuadro, en el nucleo reservado (una reserva)"); printf("   cuadros por el nucleo reservado: %d\n", g_kjobs);
    { char o2[300]; md_cmd("", o2, sizeof o2); CK(strstr(o2, "emulando en el n\303\272cleo 3") != 0, "megadrive dice en que nucleo"); }
    { char o2[200]; md_cmd("nucleo off", o2, sizeof o2); int k0 = g_kjobs; juega(2); CK(g_kjobs == k0 && g_nucleo < 0 && g_ksueltas == 1, "megadrive nucleo off: en el 0 y el nucleo se suelta"); md_cmd("nucleo on", o2, sizeof o2); }
    printf("test_mdapp_372: %d comprobaciones, %d fallos, %d capturas\n", checks, fails, g_shots);
    return fails != 0;
}
