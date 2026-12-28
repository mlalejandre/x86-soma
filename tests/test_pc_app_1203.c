/* SOMA_1203_PC_VENTANA: la ventana de SOMA PC en el anfitrion, con la maquina de verdad debajo: apagada, con un disquete, encendida,
 * tecleando, a otra velocidad, un disco que no vale y apagar. Con una carpeta como argumento, deja capturas PNG. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "png_enc.h"
#include "fb.h"
#include "thread.h"
#include "pc_app.h"
#include "pc_prog_1202.h"
#include "pc_juegos.h"
#include "maq_ficha.h"
#include "pc_dibujo_1218.h"
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
static uint64_t g_ms = 1000; uint64_t timer_get_uptime_ms(void) { return g_ms; }
int g_wf182_on = 1, hz_mov_on = 1;
int keyboard_ctrl_held(void) { return 0; }
int keyboard_shift_held(void) { return 0; }
int keyboard_last_mods(void) { return 0; }
const char *clip_text(uint32_t *n) { *n = 0; return ""; }
int clip_set_text(const char *s, uint32_t n) { (void)s; (void)n; return 0; }
void clip_toast(const char *m) { (void)m; }
static uint8_t g_tecla[256]; int teclado_pulsada(uint8_t c) { return g_tecla[c]; }
void teclas_f_emula(uint8_t *k) { (void)k; }
static int g_delante = 1; int gui_pc_delante(void) { return g_delante && pc_app_encendida(); }
void gui_despierta(void) { }
struct tcb *thread_create(const char *n, thread_func_t f, void *a) { if (!strcmp(n, "somapc-disco")) f(a); return (struct tcb *)1; }
void thread_sleep(uint32_t ms) { g_ms += ms; (void)pc_app_paso(ms * 1000u); }
static uint32_t g_creado; static uint8_t g_img[1474560]; static char g_conf[2048]; static int g_leidos;
/* SOMA_1211_PC_JUEGOS: un C: con DOS y tres juegos */
static int g_c; static char g_auto[1024] = "PROMPT $P$G\r\n", g_config[256], g_bat[1024], g_jconf[256];
static int g_fd; static char g_fdauto[2048] = "@ECHO OFF\r\n:END\r\n", g_fdconf[256] = "!LASTDRIVE=Z\r\n";
static char *de_c(const char *r) { return !g_c ? 0 : g_fd && !strcmp(r, "/usb/SOMA_PC/FDAUTO.BAT") ? g_fdauto : g_fd && !strcmp(r, "/usb/SOMA_PC/FDCONFIG.SYS") ? g_fdconf : !strcmp(r, "/usb/SOMA_PC/AUTOEXEC.BAT") ? g_auto : !strcmp(r, "/usb/SOMA_PC/CONFIG.SYS") ? g_config : !strcmp(r, "/usb/SOMA_PC/SOMA/JUEGO.BAT") ? g_bat : !strcmp(r, "/etc/somapc_juegos.conf") ? g_jconf : 0; }
static int g_mas;                                 /* SOMA_1252: y otros tantos, para que no quepan */
int pcu_juegos(struct pcj *o, int max) { static const char *const N[] = { "DOOM2", "MONKEY", "Prince of Persia" }; if (!g_c || max < 3) return -1; memset(o, 0, 3 * sizeof *o); for (int i = 0; i < 3; i++) { strcpy(o[i].nombre, N[i]); strcpy(o[i].corto, i == 2 ? "PRINCE~1" : N[i]); strcpy(o[i].prog[0], i == 2 ? "PRINCE.EXE" : i ? "MONKEY.EXE" : "DOOM2.EXE"); o[i].n = 1; } strcpy(o[0].prog[1], "SETUP.EXE"); o[0].n = 2; for (int i = 3; i < 3 + g_mas && i < max; i++) { o[i] = o[0]; snprintf(o[i].nombre, sizeof o[i].nombre, "JUEGO%02d", i); snprintf(o[i].corto, sizeof o[i].corto, "JUEGO%02d", i); } return 3 + g_mas < max ? 3 + g_mas : max; }
int vfs_size(const char *r) { if (g_c && !strcmp(r, "/usb/SOMA_PC/COMMAND.COM")) return 54645; { char *q = de_c(r); if (q) return q == g_bat && !*q ? -1 : (int)strlen(q); } return !strcmp(r, "/usuario/DOS/prueba.img") ? (int)sizeof g_img : !strcmp(r, "/usuario/malo.img") ? 1000 : g_creado && (!strcmp(r, "/usuario/SOMA PC/Disco 8086.img") || (g_creado == 508 && !strcmp(r, "/usuario/SOMA PC/Disco 486.img"))) ? (int)(g_creado * 1008 * 512) : -1; }
int vfs_read_at(const char *r, uint64_t o, void *b, uint32_t n) { if (vfs_size(r) < 0 || o + n > sizeof g_img) return -1; memcpy(b, g_img + o, n); g_leidos++; return (int)n; }
char *vfs_read_alloc(const char *r, uint32_t *n) { { char *q = de_c(r); if (q && *q) { *n = (uint32_t)strlen(q); return strdup(q); } } if (strcmp(r, "/etc/somapc.conf") || !g_conf[0]) return 0; char *c = strdup(g_conf); *n = (uint32_t)strlen(c); return c; }
int vfs_write(const char *r, const char *d, uint32_t n) { { char *q = de_c(r); if (q) { memcpy(q, d, n); q[n] = 0; return (int)n; } } if (strcmp(r, "/etc/somapc.conf") || n >= sizeof g_conf) return -1; memcpy(g_conf, d, n); g_conf[n] = 0; return (int)n; }
/* SOMA_1204_PC_DISCO: el disco C: como carpeta de SOMA (el de verdad, en test_pc_unidad_1204.c) */
static char g_pcu[300]; static int g_pcu_enc; static uint32_t g_creado;
void pcu_quiere(const char *r, int enc) { snprintf(g_pcu, sizeof g_pcu, "%s", r ? r : ""); g_pcu_enc = enc; }
void pcu_mira(void) { }
int pcu_montada(void) { return g_c; }
struct pcr_op; void pcs_atiende(struct pcr_op *o, uint8_t *d) { (void)o; (void)d; }
int pcu_crea(const char *r, uint32_t cil, int (*av)(int)) { snprintf(g_pcu, sizeof g_pcu, "%s", r); g_creado = cil; return av(50) || av(100) ? -1 : 0; }
extern uint32_t *g_fb; extern int g_fbw, g_fbh;
void fb_reset_clip(void) { fb_set_clip(0, 0, 1 << 20, 1 << 20); }
/* la de verdad es bilineal; aqui, el punto mas cercano */
void fb_blit_scale_nitida(int32_t dx, int32_t dy, int32_t dw, int32_t dh, const uint32_t *s, int32_t sw, int32_t sh, int32_t st)
{
    for (int y = 0; y < dh; y++) for (int x = 0; x < dw; x++) if (dx + x >= 0 && dx + x < g_fbw && dy + y >= 0 && dy + y < g_fbh) g_fb[(dy + y) * g_fbw + dx + x] = s[(y * sh / dh) * st + x * sw / dw];
}
static int fallos; static char T[8192];
#define OK(x) do { if (!(x)) { printf("test_pc_app_1203: FALLO linea %d: %s\n%s\n", __LINE__, #x, T); fallos++; } } while (0)
#define W 1000
#define H 760
static const char *g_hay = ""; static int hay(const char *r) { return !strcmp(r, g_hay); }
static char g_borra[40]; static void (*g_bfin)(const char *, int); int pcx_borra(const char *c, void (*f)(const char *, int)) { snprintf(g_borra, sizeof g_borra, "%s", c); g_bfin = f; return 0; }
static char g_jue[300]; static void (*g_jfin)(const char *, int); int pcx_juego(const char *r, uint32_t n, void (*f)(const char *, int)) { snprintf(g_jue, sizeof g_jue, "%.*s", (int)n, r); g_jfin = f; return 0; }
static char g_solt[300]; int pcx_recibe(const char *r, uint32_t n, void (*f)(const char *, int)) { snprintf(g_solt, sizeof g_solt, "%.*s", (int)n, r); f("2 archivos copiados.", 0); return 0; }
/* pulsar en una zona (los numeros de enum Z_* de pc_app.c) */
enum { ON = 1, CREA = 4, TAM = 5, PER = 7, SACA = 10, VISTA = 11, TURBO = 17 };
static void pulsa(int a, int id) { int x, y; if (pc_app_donde(a, id, &x, &y)) pc_app_click(x, y, 0, 0, 1000, 760); else { printf("no esta la zona %d %d\n", a, id); } }
static void foto(const char *dir, const char *n)
{
    pc_app_render(0, 0, W, H, 1);
    if (!dir) return;
    uint8_t *rgb = malloc(W * H * 3); for (int i = 0; i < W * H; i++) { rgb[i * 3] = (uint8_t)(g_fb[i] >> 16); rgb[i * 3 + 1] = (uint8_t)(g_fb[i] >> 8); rgb[i * 3 + 2] = (uint8_t)g_fb[i]; }
    char r[300]; snprintf(r, sizeof r, "%s/%s.ppm", dir, n); FILE *f = fopen(r, "wb"); if (f) { fprintf(f, "P6 %d %d 255\n", W, H); fwrite(rgb, 3, W * H, f); fclose(f); } free(rgb);
}
static void corre(int ms) { for (int i = 0; i < ms; i += 16) { g_ms += 16; (void)pc_app_paso(16000); } }
static const char *orden(const char *a) { (void)pc_cmd(a, T, sizeof T); return T; }
#include <sys/wait.h>
#include <unistd.h>
int main(int argc, char **av)
{
    const char *dir = argc > 1 ? av[1] : 0;
    memcpy(g_img, PC_PROG, sizeof PC_PROG); g_fbw = W; g_fbh = H; g_fb = calloc(W * H, 4); fb_reset_clip();
    if (!fork()) {      /* SOMA_1236_DISCO_DE_CADA_UNO: con la configuracion de antes, todos empiezan con el disco que habia */
        g_creado = 203; strcpy(g_conf, "C /usuario/SOMA PC/Disco 8086.img\nS 2\nVEL 0 4 6 8 2 9\nPC 2\n"); pc_app_init(); OK(strstr(orden("estado"), "Disco 8086.img") && strstr(T, "486")); OK(strstr(orden("modelo mmx"), "Disco 8086.img"));
        orden("disco c fuera"); OK(strstr(g_conf, "C4 /usuario/SOMA PC/Disco 8086.img\nC5 \nSC 222220\n")); orden("disco c /usuario/SOMA PC/Disco 8086.img"); OK(strstr(g_conf, "SC 222222\n")); fflush(stdout); _exit(fallos != 0);
    }
    { int r = 1; (void)wait(&r); if (r) { puts("test_pc_app_1203: FALLO con la configuracion de antes"); return 1; } }
    pc_app_init(); foto(dir, "1_apagada");
    OK(!pc_app_key(27));                             /* apagada, Esc es de la ventana */
    OK(strstr(orden("disco a /usuario/no.img"), "No se encuentra"));
    OK(strstr(orden("disco a /usuario/malo.img"), "no es de un disco"));
    OK(strstr(orden("disco a /usuario/DOS/prueba.img"), "Disco puesto")); OK(strstr(g_conf, "A /usuario/DOS/prueba.img"));
    foto(dir, "2_con_disquete");
    pulsa(ON, 0); OK(pc_app_encendida());               /* el boton Encender */
    corre(2000); OK(pc_app_tick());
    OK(strstr(orden("texto"), "HOLA 0280 0061 4F12 0102 0001"));
    g_tecla[0x1E] = 1; corre(64); g_tecla[0x1E] = 0; corre(64);
    g_tecla[0xC8] = 1; corre(64); g_tecla[0xC8] = 0; corre(64);            /* flecha arriba, con E0 */
    g_delante = 0; g_tecla[0x30] = 1; corre(64); g_tecla[0x30] = 0; g_delante = 1; corre(64);   /* otra ventana delante: no llega */
    OK(strstr(orden("teclea C"), "Tecleado")); corre(300);
    OK(strstr(orden("texto"), "TECLAS 1E61 4800 2E43"));
    (void)pc_app_key('z'); corre(200); OK(strstr(orden("texto"), "2E43 2C7A")); g_tecla[0x2D] = 1; (void)pc_app_key('x'); corre(64); g_tecla[0x2D] = 0; corre(200); { const char *p = strstr(orden("texto"), "2C7A 2D78"); OK(p && !strstr(p + 9, "2D78")); }   /* un toque que no se vio, y otro que si (una sola vez) */
    g_tecla[0x31] = 1; corre(1100); g_tecla[0x31] = 0; corre(64); orden("texto");      /* mantenida, se repite */
    { int n = 0; for (const char *p = T; (p = strstr(p, "316E")); p += 4) n++; OK(n >= 6 && n <= 12); }
    foto(dir, "3_encendida");
    { int claros = 0; for (int i = 0; i < W * H; i++) claros += (g_fb[i] & 0xFF) > 0x90 && (g_fb[i] >> 16 & 0xFF) > 0x90; OK(claros > 1500); }
    { uint32_t v = pc_app_version(); int c = 0; for (int i = 0; i < 60; i++) { corre(16); if (pc_app_version() != v) { c++; v = pc_app_version(); } } OK(c >= 2 && c <= 8); }   /* en reposo solo late el cursor */
    OK(strstr(orden("velocidad 8"), "ap\303\241galo antes"));      /* SOMA_1277: encendido, solo el Turbo */
    orden("disco a fuera"); corre(32); OK(strstr(orden("estado"), "A: vac"));
    { int alto = 0, hay = 0; orden("reinicia"); for (int i = 0; i < 90; i++) { corre(16); uint32_t n; const int16_t *s = pc_app_son(&n); hay += n > 700 && n < 900; for (uint32_t k = 0; k < n; k++) if (s[k * 2] > alto) alto = s[k * 2]; } OK(hay > 80); OK(alto > 2000); }   /* SOMA_1207_PC_SONIDO: el pitido de encender llega a la ventana */
    orden("reinicia"); corre(1500); OK(strstr(orden("texto"), "No hay ning\303\272n disco de arranque"));
    OK(pc_app_key(27)); corre(200);                  /* encendida, Esc es de DOS */
    orden("apaga"); OK(!pc_app_encendida()); foto(dir, "4_apagada");
    OK(strstr(orden("turbo no"), "no tiene")); OK(strstr(orden("velocidad 66"), "ordenador: 4 8 MHz")); OK(strstr(orden("velocidad 8"), "XT a 8")); OK(strstr(g_conf, "VEL 1 4 6 8 2 9")); OK(strstr(orden("turbo no"), "no")); orden("turbo si"); foto(0, ""); pulsa(3, -1); OK(strstr(g_conf, "VEL 0 4")); foto(0, ""); OK(!pc_app_donde(17, 0, &(int){0}, &(int){0}));      /* SOMA_1277: sin eleccion no hay boton */
    /* SOMA_1280_COMO_USUARIO: con el PC encendido, el disco duro ni se crea ni se cambia ni se expulsa, y no hay Reset apagado; y al apagar vuelve el Turbo */
    { int q, r; foto(0, ""); OK(pc_app_donde(CREA, 0, &q, &r) && !pc_app_donde(2, 0, &q, &r)); orden("velocidad 8"); orden("turbo no"); orden("enciende"); corre(100); foto(0, ""); OK(!pc_app_donde(CREA, 0, &q, &r) && !pc_app_donde(SACA, 2, &q, &r) && pc_app_donde(2, 0, &q, &r));
      OK(strstr(orden("turbo no"), "no")); orden("apaga"); foto(0, ""); OK(pc_app_donde(TURBO, 0, &q, &r)); orden("velocidad 4"); }
    /* crear el disco duro: el boton de C:, el tamano, y queda puesto y a la vista de SOMA */
    foto(0, ""); pulsa(CREA, 0); foto(dir, "5_crear"); OK(!g_creado); OK(pc_app_key(27)); foto(0, ""); OK(!g_creado);
    pulsa(CREA, 0); foto(0, ""); pulsa(TAM, 0); OK(g_creado == 203); OK(!strcmp(g_pcu, "/usuario/SOMA PC/Disco 8086.img") && !g_pcu_enc); OK(strstr(g_conf, "C0 /usuario/SOMA PC/Disco 8086.img\nC1 \n")); foto(dir, "6_creado");
    orden("enciende"); OK(g_pcu_enc); corre(1000); OK(strstr(orden("texto"), "Disco duro 1: 99 MB")); orden("apaga"); OK(!g_pcu_enc);
    /* SOMA_1236_DISCO_DE_CADA_UNO: cada ordenador, su disco; se puede poner el mismo en dos; y cambiar de uno a otro no toca los demas */
    OK(strstr(orden("modelo 486"), "C: sin disco")); OK(!strcmp(g_pcu, "")); foto(dir, "6b_sin_disco"); pulsa(CREA, 0); foto(0, ""); pulsa(TAM, 1); OK(g_creado == 508 && !strcmp(g_pcu, "/usuario/SOMA PC/Disco 486.img"));
    OK(strstr(orden("modelo classic"), "Disco 8086.img")); OK(!strcmp(g_pcu, "/usuario/SOMA PC/Disco 8086.img")); orden("modelo 386"); orden("disco c /usuario/SOMA PC/Disco 486.img"); OK(!strcmp(g_pcu, "/usuario/SOMA PC/Disco 486.img")); foto(dir, "6c_cada_uno");
    orden("disco c fuera"); OK(strstr(orden("modelo 486"), "Disco 486.img")); OK(strstr(g_conf, "C0 /usuario/SOMA PC/Disco 8086.img\nC1 \nC2 /usuario/SOMA PC/Disco 486.img\nC3 \n") && strstr(g_conf, "SC 000000\n")); orden("disco c fuera"); orden("modelo classic");
    /* SOMA_1206_PC_VGA: el raton, con la escena 14 de tests/pc_vga_1206.dat (modo 13h; su flecha blanca va donde el puntero) */
    { FILE *f = fopen("tests/pc_vga_1206.dat", "rb"); memset(g_img, 0, sizeof g_img); OK(f && fread(g_img, 1, 4096, f) == 4096); if (f) fclose(f); g_img[3] = 14; }
    orden("disco c fuera"); orden("disco a /usuario/DOS/prueba.img"); OK(strstr(orden("modelo 386"), "4 MB")); foto(dir, "8_modelo"); orden("enciende"); OK(strstr(orden("modelo classic"), "antes")); corre(1500); foto(0, "");
    { int cx = W / 2, cy = 380, n = 0; (void)pc_app_mouse(cx, cy, 0, 0, W, H, 0, 0); corre(100); OK(pc_app_tapa(cx, cy)); OK(!pc_app_tapa(5, 5)); foto(dir, "7_raton");
      for (int y = cy - 2; y < cy + 40; y++) for (int x = cx - 2; x < cx + 40; x++) n += (g_fb[y * W + x] & 0xFFFFFF) == 0xFFFFFF; OK(n > 100); }
    /* SOMA_1257_PAUSA: se queda como esta, se ve que lo esta, y sigue pulsando la pantalla, Intro o el boton */
    { extern uint32_t pc_app_mips(void); foto(0, ""); pulsa(21, 0); uint32_t m0 = pc_app_mips(); corre(500); OK(pc_app_mips() == m0); foto(dir, "7b_pausa"); OK(!pc_app_tapa(W / 2, 380)); pc_app_click(W / 2, 380, 0, 0, W, H); corre(500); OK(pc_app_mips() > m0); OK(strstr(orden("pausa"), "en pausa")); m0 = pc_app_mips(); corre(200); OK(pc_app_mips() == m0); OK(pc_app_key(13)); corre(200); OK(pc_app_mips() > m0); }
    /* SOMA_1210_PC_COMPLETA: Alt+Intro la pide una vez; en ella, el raton sigue yendo a su sitio */
    OK(!pc_app_completa_pedida()); g_tecla[0x38] = g_tecla[0x1C] = 1; corre(200); OK(pc_app_completa_pedida()); OK(!pc_app_completa_pedida()); g_tecla[0x38] = g_tecla[0x1C] = 0; corre(64); OK(!pc_app_completa_pedida());
    memset(g_fb, 0, (size_t)W * H * 4); pc_app_pinta_completa(W, H); (void)pc_app_mouse(W / 2, H / 2, 0, 0, W, H, 0, 0); corre(100); pc_app_pinta_completa(W, H);
    { int n = 0; for (int y = H / 2 - 2; y < H / 2 + 50; y++) for (int x = W / 2 - 2; x < W / 2 + 50; x++) n += (g_fb[y * W + x] & 0xFFFFFF) == 0xFFFFFF; OK(n > 100); }
    orden("apaga"); OK(!pc_app_tapa(W / 2, 380));
    /* SOMA_1211_PC_JUEGOS: la lista; se cambia el programa y la velocidad del primero y se juega: su maquina, su .BAT y las lineas de AUTOEXEC */
    g_c = 1; orden("modelo classic"); orden("disco a fuera"); orden("disco c /usuario/SOMA PC/Disco 8086.img"); foto(0, ""); pulsa(VISTA, 0); foto(dir, "9_juegos");
    OK(strstr(orden("juegos"), "MONKEY  (MONKEY.EXE, 386, 4 MB, 386 a 33 MHz)")); foto(0, "");
    OK(strstr(orden("juega NOESTA"), "No est")); OK(strstr(orden("juega DOOM2"), "Jugando a DOOM2")); OK(pc_app_encendida() && strstr(orden("estado"), "Juego: DOOM2") && strstr(T, "386, 4 MB"));
    OK(strstr(g_auto, "C:\\SOMA\\S\r\n") && strstr(g_auto, "SONIDO.BAT CALL") && strstr(g_auto, "IF EXIST C:\\SOMA\\JUEGO.BAT CALL")); OK(strstr(g_config, "LASTDRIVE=Z")); OK(strstr(g_bat, "SET BLASTER=A220 I5 D1")); OK(strstr(g_bat, "CD \\JUEGOS\\DOOM2\r\nDOOM2.EXE"));
    OK(strstr(orden("velocidad 66"), "antes")); OK(strstr(orden("turbo no"), "no")); orden("turbo si"); OK(strstr(g_conf, "PC 0")); foto(dir, "10_jugando"); orden("apaga"); OK(!pc_app_encendida());
    orden("enciende"); OK(!strcmp(g_bat, "@REM\r\n")); OK(!strstr(orden("estado"), "Juego:") && strstr(T, "8086")); orden("apaga");
    { char a[1024]; strcpy(a, g_auto); OK(strstr(orden("juega Prince of Persia"), "Jugando")); OK(!strcmp(a, g_auto)); OK(strstr(g_bat, "PRINCE~1")); orden("apaga"); OK(strstr(orden("juegos"), "DOOM2  (DOOM2.EXE, 386, 4 MB, 386 a 33 MHz)")); }
    /* SOMA_1281_INSTALAR: en un disco con FreeDOS, las lineas van a los suyos */
    { char a[1024], c[256]; strcpy(a, g_auto); strcpy(c, g_config); g_fd = 1; OK(strstr(orden("juega DOOM2"), "Jugando")); OK(strstr(g_fdauto, ":END\r\n") && strstr(g_fdauto, "IF EXIST C:\\SOMA\\JUEGO.BAT CALL")); OK(!strcmp(a, g_auto) && !strcmp(c, g_config) && !strcmp(g_fdconf, "!LASTDRIVE=Z\r\n")); orden("apaga"); g_fd = 0; }
    /* SOMA_1281_INSTALAR: soltar un juego en la lista lo anade a C:; mientras tanto no se enciende */
    { static const char Z[] = "/usuario/Descargas/keen.zip"; (void)orden("juegos"); foto(dir, "10a_anadir"); OK(!strcmp(pc_app_encima(Z, sizeof Z - 1, W / 2, H / 2), "A\303\261adir a los juegos")); pc_app_suelta(Z, sizeof Z - 1, W / 2, H / 2); OK(!strcmp(g_jue, Z)); foto(0, ""); OK(!pc_app_donde(23, 0, &(int){0}, &(int){0}));
      orden("enciende"); OK(!pc_app_encendida()); g_jfin("Juego a\303\261adido.", 0); foto(0, ""); OK(pc_app_donde(23, 0, &(int){0}, &(int){0})); }
    /* y el disquete que sigue: con su numero, con ceros, y sin confundirse con el total */
    { char o[128]; g_hay = "/d/Disk 2.img"; OK(mba_siguiente(o, 128, "/d/Disk 1.img", hay) && !strcmp(o, g_hay)); g_hay = "/d/DSK10.img"; OK(mba_siguiente(o, 128, "/d/DSK09.img", hay)); g_hay = "/d/Disco 2 de 4.img"; OK(mba_siguiente(o, 128, "/d/Disco 1 de 4.img", hay) && !strcmp(o, g_hay)); g_hay = "/d/Win 3.1 Disk 10.img"; OK(mba_siguiente(o, 128, "/d/Win 3.1 Disk 9.img", hay)); OK(!mba_siguiente(o, 128, "/d5/BOOT.img", hay) && !o[0]); }
    /* SOMA_1294_QUITAR_JUEGOS: la papelera de una fila pregunta; quitarlo lo guarda y lo saca; se vuelven a ver; y borrarlo pide borrar su carpeta */
    { enum { J_QUITA = 24, J_BORRA, J_ESCONDE, J_TODOS, NO = 6 }; int x, y; (void)orden("juegos"); foto(dir, "10c_papelera"); pulsa(J_QUITA, 1); foto(dir, "10d_quitar"); OK(!pc_app_donde(12, 0, &x, &y)); pulsa(NO, 0); foto(0, ""); OK(pc_app_donde(12, 2, &x, &y));
      pulsa(J_QUITA, 1); foto(0, ""); pulsa(J_ESCONDE, 0); foto(dir, "10e_quitado"); OK(!pc_app_donde(12, 2, &x, &y) && pc_app_donde(J_TODOS, 0, &x, &y) && strstr(g_jconf, "MONKEY") && strstr(g_jconf, " -\n")); OK(!strstr(orden("juegos"), "MONKEY  (") && strstr(orden("juegos"), "1 m\303\241s"));
      foto(0, ""); pulsa(J_TODOS, 0); foto(0, ""); OK(pc_app_donde(12, 2, &x, &y) && !pc_app_donde(J_TODOS, 0, &x, &y)); OK(strstr(orden("quita MONKEY"), "Quitado")); foto(0, ""); OK(!pc_app_donde(12, 2, &x, &y)); OK(strstr(orden("muestra"), "a la vista") && strstr(orden("juegos"), "MONKEY  ("));
      foto(0, ""); g_borra[0] = 0; pulsa(J_QUITA, 2); foto(0, ""); pulsa(J_BORRA, 0); foto(0, ""); OK(!strcmp(g_borra, "PRINCE~1") && !pc_app_donde(J_TODOS, 0, &x, &y)); g_bfin("Juego borrado de C:.", 0); foto(0, ""); OK(pc_app_donde(J_QUITA, 0, &x, &y)); }
    /* SOMA_1252_BARRAS: con cuarenta juegos, la barra se arrastra y se pulsa, y las teclas la mueven; el aviso se quita pulsandolo; con las flechas se elige el ordenador */
    { const struct mba *pc_app_barra(void), *b = pc_app_barra(); int x, y; g_mas = 37; if (strstr(orden("juegos"), "JUEGO39") == 0) { puts("faltan juegos"); fallos++; } foto(dir, "10b_muchos"); OK(b->tope > 10 && b->x + 16 <= W - 5); OK(pc_app_donde(12, 0, &x, &y) && !pc_app_donde(12, 39, &x, &y));
      x = b->x + 8; y = b->by + 10; pc_app_click(x, y, 0, 0, W, H); foto(dir, "10c_agarrada"); OK(b->agarre && !pc_app_encendida()); OK(pc_app_mouse(x - 200, y + 2000, 0, 0, W, H, 0, 1)); foto(dir, "10d_abajo"); OK(pc_app_donde(12, 39, &x, &y) && !pc_app_donde(12, 0, &x, &y)); (void)pc_app_mouse(500, 400, 0, 0, W, H, 0, 0); OK(!b->agarre);
      foto(0, ""); pc_app_click(b->x + 8, b->y + 2, 0, 0, W, H); foto(0, ""); OK(!pc_app_donde(12, 39, &x, &y)); OK(pc_app_key(1)); foto(0, ""); OK(pc_app_donde(12, 0, &x, &y)); OK(pc_app_key(5)); foto(0, ""); OK(pc_app_donde(12, 39, &x, &y)); OK(pc_app_key(28)); foto(0, ""); OK(!pc_app_donde(12, 39, &x, &y)); g_mas = 0; (void)orden("juegos"); foto(0, ""); OK(!b->tope); }
    /* SOMA_1218_PC_ASPECTO: elegir en la galeria, el turbo, y soltar archivos */
    g_c = 0; orden("disco c fuera"); foto(0, ""); if (strstr(orden("juegos"), "No hay")) { foto(0, ""); pulsa(VISTA, 0); } foto(0, ""); pulsa(PER, 5); OK(strstr(orden("estado"), "Pentium MMX")); foto(dir, "11_galeria"); pulsa(PER, 2); foto(0, "");
    pulsa(TURBO, 0); OK(strstr(orden("turbo no"), "no")); foto(dir, "12_sin_turbo"); orden("enciende"); corre(300); foto(0, ""); pulsa(TURBO, 0); corre(300); foto(dir, "13_turbo"); orden("apaga"); foto(0, "");
    { int x = 0, y = 0; static const char U[] = "/usuario/DOS/prueba.img", V[] = "/usuario/a.txt\n/usuario/b"; OK(pc_app_donde(9, 0, &x, &y)); OK(!strcmp(pc_app_encima(U, sizeof U - 1, x, y), "Poner en A:")); OK(!strcmp(pc_app_encima(V, sizeof V - 1, x, y), "Copiar en S:"));
      OK(!strcmp(pc_app_encima(U, sizeof U - 1, W / 2, H / 2), "Copiar en S:")); pc_app_suelta(V, sizeof V - 1, W / 2, H / 2); OK(!strcmp(g_solt, V)); orden("disco a fuera"); pc_app_suelta(U, sizeof U - 1, x, y); OK(strstr(orden("estado"), "A: /usuario/DOS/prueba.img")); }
    { orden("apaga"); g_c = 0; pulsa(PER, 5); foto(0, ""); OK(pc_app_key(2)); OK(!strstr(orden("estado"), "Pentium MMX")); OK(pc_app_key(6)); OK(strstr(orden("estado"), "Pentium MMX")); OK(pc_app_key(16) && pc_app_key(16)); foto(0, ""); OK(!strstr(orden("estado"), "Pentium MMX")); pulsa(PER, 2); }
    /* SOMA_1283_MAS_A_MANO: dos clics en un ordenador lo encienden, uno no; y los Pentium, con discos mas grandes */
    { orden("apaga"); g_ms += 1000; foto(0, ""); pulsa(PER, 3); g_ms += 1000; foto(0, ""); pulsa(PER, 3); OK(!pc_app_encendida()); g_ms += 200; pulsa(PER, 3); OK(pc_app_encendida()); orden("apaga"); g_ms += 1000; foto(0, ""); pulsa(CREA, 0); foto(dir, "14a_grandes"); OK(!pc_app_donde(TAM, 0, &(int){0}, &(int){0})); pulsa(TAM, 4); OK(g_creado == 4096); orden("disco c fuera"); g_ms += 1000; foto(0, ""); pulsa(PER, 2); g_ms += 1000; }
    /* SOMA_1227_FICHAS: la del 486, desde su tarjeta; se pasa a la de un Mac, se vuelve y se elige otro ordenador desde su ficha */
    orden("apaga"); foto(0, ""); { int x = 0, y = 0; OK(pc_app_donde(20, 2, &x, &y)); pc_app_click(x, y, 0, 0, W, H); } foto(dir, "14_ficha"); OK(!pc_app_donde(PER, 0, &(int){ 0 }, &(int){ 0 })); OK(pc_app_mouse(W / 2, H / 2, 0, 0, W, H, -3, 0) >= 0); OK(pc_app_key('2') && pc_app_key(27)); foto(0, ""); OK(pc_app_donde(PER, 0, &(int){ 0 }, &(int){ 0 }) && !pc_app_key(27));
    OK(strstr(orden("ficha 286"), "80286")); foto(0, ""); { int x = 0, y = 0, n = mfi_busca("286"); OK(mfi_donde(8, n, &x, &y)); pc_app_click(x, y, 0, 0, W, H); } OK(strstr(orden("estado"), "286")); OK(strstr(orden("ficha zx81"), "Fichas:")); OK(strstr(orden("fotos"), "Mi unidad"));
    orden("ficha classic"); orden("enciende"); foto(0, ""); OK(pc_app_encendida() && !pc_app_donde(7, 0, &(int){ 0 }, &(int){ 0 })); orden("apaga"); if (fallos) return 1;
    /* SOMA_1245_PC_CIRRUS: el freno: con un trabajo que pide T veces lo que hay, baja a lo justo, no cae de golpe por un mal momento y vuelve en un segundo */
    { uint32_t pc_app_ajusta(uint32_t, uint32_t, uint32_t); uint32_t n = 100; for (int i = 0; i < 8; i++) n = pc_app_ajusta(n, 130 * n * 250 / 10000, 250); int bien = n >= 60 && n <= 73; n = pc_app_ajusta(100, 2500, 250); bien &= n == 50; for (int i = 0; i < 4; i++) n = pc_app_ajusta(n, 50 * n * 250 / 10000, 250); bien &= n == 100;
      n = 12; for (int i = 0; i < 8; i++) n = pc_app_ajusta(n, 0, 250); bien &= n == 100; if (!bien) { puts("test_pc_app_1203: FALLO en el freno de la velocidad"); return 1; } }
    /* SOMA_1279_FRECUENCIA: un apuro de un cuarto de segundo se perdona si no ha dejado deuda; dos seguidos, o con deuda, no. Y con el equipo justo se queda en el 92 % */
    { uint32_t pc_app_mide(uint32_t, uint32_t, uint32_t); int bien = pc_app_mide(300000, 250000, 10) == 100 && pc_app_mide(100000, 250000, 0) == 100 && pc_app_mide(300000, 250000, 10) == 100; bien &= pc_app_mide(300000, 250000, 10) < 100; for (int i = 0; i < 6; i++) pc_app_mide(50000, 250000, 0);
      bien &= pc_app_mide(50000, 250000, 0) == 100 && pc_app_mide(300000, 250000, 200) < 100; uint32_t n = 100; for (int i = 0; i < 12; i++) n = pc_app_mide(1250 * n * 2, 250000, 100); bien &= n >= 88 && n <= 97; if (!bien) { puts("test_pc_app_1203: FALLO en el perdon de la velocidad"); return 1; } }
    printf("test_pc_app_1203: OK (%d lecturas del disquete)\n", g_leidos);
    return 0;
}
