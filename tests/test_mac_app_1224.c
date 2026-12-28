/* SOMA_1224_MAC_VENTANA: la ventana de SOMA MAC en el anfitrion, con la maquina de verdad debajo y la ROM de prueba propia (tests/mac_rom_1222.dat): sin ROM, con ella,
 * eligiendo ordenador, discos de varias clases, encendida, expulsar, la carpeta compartida, crear un disco duro y soltar archivos. Con una carpeta como argumento,
 * deja capturas. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fb.h"
#include "thread.h"
#include "mac_app.h"
#include "mac_comparte.h"
#include "mac_hfs.h"
#include "unidades.h"
#include "selector.h"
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
int gui_mac_delante(void) { return mac_app_encendida(); }
void gui_despierta(void) { }
struct tcb *thread_create(const char *n, thread_func_t f, void *a) { if (!strcmp(n, "somamac-disco")) f(a); return (struct tcb *)1; }
void thread_sleep(uint32_t ms) { g_ms += ms; (void)mac_app_paso(ms * 1000u); }
/* unos cuantos archivos en memoria */
static struct arch { char r[300]; uint8_t *b; uint64_t n; int dir; } A[60]; static int nA;
static struct arch *busca(const char *r) { for (int i = 0; i < nA; i++) if (A[i].r[0] && !strcmp(A[i].r, r)) return &A[i]; return 0; }
static struct arch *haz(const char *r, const void *b, uint64_t n, int dir) { struct arch *a = busca(r); if (!a) { a = &A[nA++]; memset(a, 0, sizeof *a); snprintf(a->r, sizeof a->r, "%s", r); } free(a->b); a->b = malloc(n + 1); if (n) memcpy(a->b, b, n); a->b[n] = 0; a->n = n; a->dir = dir; return a; }
int unid_mkdir(const char *r, int p) { (void)p; if (busca(r)) return -1; haz(r, 0, 0, 1); return 0; }
int unid_tam(const char *r, uint64_t *t, int *d) { struct arch *a = busca(r); if (!a) return -1; if (t) *t = a->n; if (d) *d = a->dir; return 0; }
int unid_leer(const char *r, uint64_t o, void *b, uint32_t n) { struct arch *a = busca(r); if (!a || o > a->n) return -1; if (n > a->n - o) n = (uint32_t)(a->n - o); memcpy(b, a->b + o, n); return (int)n; }
static void (*g_antes)(void); static int g_escr; static char g_donde[200];      /* SOMA_1229: lo que pasa en otros hilos mientras se espera al disco */
int unid_pwrite(const char *r, uint64_t o, const void *b, uint32_t n, int p) { (void)p; g_escr++; if (g_antes) { void (*f)(void) = g_antes; g_antes = 0; f(); } snprintf(g_donde, sizeof g_donde, "%s", r); struct arch *a = busca(r); if (!a || o + n > a->n) return -1; memcpy(a->b + o, b, n); return (int)n; }
int unid_escribir(const char *r, const void *b, uint64_t n, int p) { (void)p; haz(r, b, n, 0); return 0; }
int unid_anadir(const char *r, const void *b, uint32_t n, int p) { (void)p; struct arch *a = busca(r); if (!a) return -1; a->b = realloc(a->b, a->n + n + 1); memcpy(a->b + a->n, b, n); a->n += n; return 0; }
int unid_borrar(const char *r, int p) { (void)p; struct arch *a = busca(r); if (!a) return -1; a->r[0] = 0; return 0; }
int unid_renombrar(const char *a, const char *b, int p) { (void)p; struct arch *x = busca(a); if (!x || busca(b)) return -1; snprintf(x->r, sizeof x->r, "%s", b); return 0; }
int unid_listar(const char *r, struct exfat_dirent *o, int max, int *tot) { size_t l = strlen(r); int n = 0; for (int i = 0; i < nA && n < max; i++) if (!strncmp(A[i].r, r, l) && A[i].r[l] == '/' && !strchr(A[i].r + l + 1, '/')) { memset(&o[n], 0, sizeof o[n]); strcpy(o[n].name, A[i].r + l + 1); o[n].size = A[i].n; o[n].is_dir = (uint8_t)A[i].dir; n++; } *tot = n; return busca(r) ? n : -1; }
int vfs_size(const char *r) { struct arch *a = busca(r); return a ? (int)a->n : -1; }
int vfs_read_at(const char *r, uint64_t o, void *b, uint32_t n) { return unid_leer(r, o, b, n); }
char *vfs_read_alloc(const char *r, uint32_t *n) { struct arch *a = busca(r); if (!a) return 0; char *b = malloc(a->n + 1); memcpy(b, a->b, a->n); b[a->n] = 0; *n = (uint32_t)a->n; return b; }
int vfs_write(const char *r, const char *d, uint32_t n) { haz(r, d, n, 0); return (int)n; }
static char g_solt[300]; int pcx_recibe_en(const char *r, uint32_t n, const char *madre, const char *c, const char *u, const char *v, void (*f)(const char *, int)) { (void)madre; (void)u; (void)v; snprintf(g_solt, sizeof g_solt, "%s<%.*s", c, (int)n, r); f("copiado", 0); return 0; }
void selector_prueba_pon(struct selector *s, const char *ruta);
extern uint32_t *g_fb; extern int g_fbw, g_fbh;
void fb_reset_clip(void) { fb_set_clip(0, 0, 1 << 20, 1 << 20); }
static void esc(int32_t dx, int32_t dy, int32_t dw, int32_t dh, const uint32_t *s, int32_t sw, int32_t sh, int32_t st) { for (int y = 0; y < dh; y++) for (int x = 0; x < dw; x++) if (dx + x >= 0 && dx + x < g_fbw && dy + y >= 0 && dy + y < g_fbh) g_fb[(dy + y) * g_fbw + dx + x] = s[(y * sh / dh) * st + x * sw / dw]; }
void fb_blit_scale_suave(int32_t dx, int32_t dy, int32_t dw, int32_t dh, const uint32_t *s, int32_t sw, int32_t sh, int32_t st) { esc(dx, dy, dw, dh, s, sw, sh, st); }
void fb_blit_scale_nitida(int32_t dx, int32_t dy, int32_t dw, int32_t dh, const uint32_t *s, int32_t sw, int32_t sh, int32_t st) { esc(dx, dy, dw, dh, s, sw, sh, st); }
void fb_blit_scale(int32_t dx, int32_t dy, int32_t dw, int32_t dh, const uint32_t *s, int32_t sw, int32_t sh, int32_t st) { esc(dx, dy, dw, dh, s, sw, sh, st); }
static int fallos; static char T[8192];
#define OK(x) do { if (!(x)) { printf("test_mac_app_1224: FALLO linea %d: %s\n%s\n", __LINE__, #x, T); fallos++; } } while (0)
#define W 1080
#define H 860
enum { ON = 1, RESET, COMPLETA, MOD, DISCO, SACA, CREA, TAM, DLG_NO, ABRE_ROM, MIRA, COMP, DE_ROM, ABRE_COMP, PANT, FICHA, GAL };      /* los de mac_app.c */
static void foto(const char *dir, const char *n)
{
    mac_app_render(0, 0, W, H, 1); if (!dir) return;
    uint8_t *rgb = malloc(W * H * 3); for (int i = 0; i < W * H; i++) { rgb[i * 3] = (uint8_t)(g_fb[i] >> 16); rgb[i * 3 + 1] = (uint8_t)(g_fb[i] >> 8); rgb[i * 3 + 2] = (uint8_t)g_fb[i]; }
    char r[300]; snprintf(r, sizeof r, "%s/%s.ppm", dir, n); FILE *f = fopen(r, "wb"); if (f) { fprintf(f, "P6 %d %d 255\n", W, H); fwrite(rgb, 3, W * H, f); fclose(f); } free(rgb);
}
static void cambia_disco(void) { char t[200]; (void)mac_cmd("duro 2 /usuario/d/nuevo.hda", t, sizeof t); }
static void ve(int a, int id) { int x, y; if (a != MOD) return; foto(0, ""); for (int i = 0; i < 9 && !mac_app_donde(a, id, &x, &y); i++) { mac_app_mouse(500, 300, 0, 0, W, H, i ? -1 : 9, 0); if (!i) for (int k = 0; k < 9; k++) mac_app_mouse(500, 300, 0, 0, W, H, 9, 0); foto(0, ""); } }      /* los que no caben se buscan con la rueda */
static int hay(int a, int id) { int x, y; ve(a, id); foto(0, ""); return mac_app_donde(a, id, &x, &y); }
static void pulsa(int a, int id) { int x, y; ve(a, id); foto(0, ""); if (mac_app_donde(a, id, &x, &y)) mac_app_click(x, y, 0, 0, W, H); else { printf("no esta la zona %d %d\n", a, id); fallos++; } }
static void corre(int ms) { for (int i = 0; i < ms; i += 16) { g_ms += 16; (void)mac_app_paso(16000); } }
static const char *orden(const char *a) { (void)mac_cmd(a, T, sizeof T); return T; }
static void p32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
#include <sys/wait.h>
#include <unistd.h>
int main(int argc, char **av)
{
    const char *dir = argc > 1 ? av[1] : 0; g_fbw = W; g_fbh = H; g_fb = calloc(W * H, 4); fb_reset_clip();
    if (!fork()) {      /* SOMA_1236_DISCO_DE_CADA_UNO: con la configuracion de antes, todos empiezan con los discos que habia, y cambiar uno no toca los demas */
        static uint8_t z[819200]; static const char V[] = "3 /usuario/uno.hda\n4 /usuario/dos.hda\nMAC 1\nVEL 0\nPANT 0\n"; haz("/usuario", 0, 0, 1); haz("/usuario/uno.hda", z, sizeof z, 0); haz("/usuario/dos.hda", z, sizeof z, 0); haz("/etc/somamac.conf", V, sizeof V - 1, 0);
        mac_app_init(); OK(strstr(orden("estado"), "uno.hda") && strstr(T, "dos.hda") && strstr(T, "Macintosh SE")); orden("duro 1 fuera"); OK(!strstr(orden("estado"), "uno.hda")); orden("modelo iicx"); OK(strstr(orden("estado"), "uno.hda") && strstr(T, "dos.hda")); fflush(stdout); _exit(fallos != 0);
    }
    { int r = 1; (void)wait(&r); if (r) { puts("test_mac_app_1224: FALLO con la configuracion de antes"); return 1; } }
    haz("/usuario", 0, 0, 1); mac_app_init(); mac_app_vigila(); foto(dir, "1_sin_rom"); OK(!mac_app_key(27)); OK(busca(MCO_ROM) && busca(MCO_CARPETA));
    OK(strstr(orden("enciende"), "Falta la ROM") && !mac_app_encendida()); OK(strstr(orden("roms"), "Macintosh Plus: falta"));
    /* las ROM: una del Plus (la de prueba), otra de un modelo que aun no esta y un archivo cualquiera */
    static uint8_t rom[1 << 20]; FILE *f = fopen("tests/mac_rom_1222.dat", "rb"); OK(f && fread(rom, 1, sizeof rom, f) > 1000); if (f) fclose(f);
    haz(MCO_ROM "/1986 lo que sea.ROM", rom, 131072, 0); { static uint8_t z[16384]; z[16380] = 0x62; z[16381] = 0xFA; haz(MCO_ROM "/iie.rom", z, sizeof z, 0); haz(MCO_ROM "/leeme.txt", "hola", 4, 0); }
    mac_app_vigila(); OK(strstr(orden("roms"), "Macintosh Plus: est") && strstr(T, "adelante: Apple IIe") && strstr(T, "Macintosh SE: falta")); foto(dir, "2_con_rom");
    OK(hay(MOD, 2)); pulsa(MOD, 2); OK(strstr(orden("estado"), "Macintosh Classic")); foto(dir, "3_classic"); pulsa(MOD, 0); OK(strstr(orden("estado"), "Macintosh Plus"));
    /* los discos: tal cual, de DiskCopy, un disco entero con particiones, y los que no valen */
    static uint8_t d[1474560 + 84]; for (uint32_t i = 0; i < sizeof d; i++) d[i] = (uint8_t)(i * 7 + (i >> 9) * 13); haz("/usuario/d/sistema.img", d, 819200, 0); haz("/usuario/d/corto.img", d, 1000, 0); haz("/usuario/d/raro.img", d, 819201, 0);
    { static uint8_t c[84 + 819200 + 19200]; memset(c, 0, sizeof c); c[0] = 3; memcpy(c + 1, "abc", 3); p32(c + 0x40, 819200); p32(c + 0x44, 19200); c[0x52] = 1; memcpy(c + 84, d, 819200); haz("/usuario/d/copia.image", c, sizeof c, 0); }
    { static uint8_t m[4 << 20]; memset(m, 0, sizeof m); m[0] = 'E'; m[1] = 'R'; for (int i = 1; i <= 2; i++) { uint8_t *p = m + i * 512; p[0] = 'P'; p[1] = 'M'; p32(p + 4, 2); p32(p + 8, i == 1 ? 1 : 64); p32(p + 12, i == 1 ? 63 : 4096); strcpy((char *)p + 48, i == 1 ? "Apple_partition_map" : "Apple_HFS"); } haz("/usuario/d/entero.hda", m, sizeof m, 0); }
    OK(strstr(orden("disquete 1 /usuario/d/no.img"), "No se encuentra")); OK(strstr(orden("disquete 1 /usuario/d/corto.img"), "peque")); OK(strstr(orden("disquete 1 /usuario/d/raro.img"), "no es de un disco")); OK(strstr(orden("disquete 1 /usuario/d/entero.hda"), "demasiado grande"));
    OK(strstr(orden("disquete 1 /usuario/d/sistema.img"), "Disco puesto")); OK(strstr(orden("disquete 2 /usuario/d/sistema.img"), "ya est")); OK(strstr(orden("disquete 2 /usuario/d/copia.image"), "Disco puesto")); OK(strstr(orden("duro 1 /usuario/d/entero.hda"), "Disco puesto"));
    foto(dir, "4_discos"); { struct arch *a = busca("/etc/somamac.conf"); OK(a && !strncmp((char *)a->b, "1 /usuario/d/sistema.img\n2 /usuario/d/copia.image\nH01 /usuario/d/entero.hda\nH02 \nH11 \n", 76)); }
    /* encendida: la ROM de prueba lee, escribe y expulsa el disquete 1, y acaba con un dibujo de franjas y un tono */
    pulsa(ON, 0); OK(mac_app_encendida()); foto(dir, "5_encendiendo"); OK(strstr(orden("modelo se"), "antes")); corre(3000); OK(strstr(orden("estado"), "Disquete 1: vac")); OK(!strstr((char *)busca("/etc/somamac.conf")->b, "sistema.img"));
    corre(12000); foto(dir, "6_encendida"); OK(mac_app_tick() == 0);
    { int b = 0, n = 0; for (int i = 0; i < W * H; i++) { b += g_fb[i] == 0xFFFFFF; n += !(g_fb[i] & 0xFFFFFF); } OK(b > 1024 * 684 / 3 && n > 1024 * 684 / 3); }
    { uint32_t n = 0; const int16_t *s; corre(16); s = mac_app_son(&n); int alto = 0; for (uint32_t i = 0; i < n; i++) { alto |= s[i * 2] > 5000; OK(s[i * 2] == s[i * 2 + 1]); } OK(n > 300 && n < 400 && alto); }
    OK(mac_app_tapa(W / 2, H / 2) && !mac_app_tapa(5, 5)); OK(strstr(orden("informe"), "Macintosh Plus") && strstr(T, "PC 40"));
    OK(strstr(orden("velocidad 4"), "Uso:")); corre(100); OK(strstr(orden("estado"), "Procesador: 68000 a 7,83 MHz"));      /* SOMA_1277: un Mac va a lo que va */
    OK(!mac_app_completa_pedida()); g_tecla[0x38] = g_tecla[0x1C] = 1; corre(50); OK(mac_app_completa_pedida() && !mac_app_completa_pedida()); g_tecla[0x38] = g_tecla[0x1C] = 0; corre(50); memset(g_fb, 0, W * H * 4); mac_app_pinta_completa(W, H); OK(g_fb[(H / 2) * W + 20] == 0 && g_fb[(H / 2) * W + W / 2] != 0x123456);
    /* la carpeta compartida: se pone, y al sacarla (dos veces: avisa) se va */
    haz(MCO_CARPETA "/carta.txt", "hola", 4, 0); foto(0, ""); pulsa(COMP, 4); corre(50); OK(strstr(orden("estado"), "Compartida: puesta")); foto(dir, "7_compartida"); { uint8_t b[512]; OK(!mco_lee(2, 1, b) && b[0] == 'B' && b[1] == 'D' && b[36] == 10); }
    pulsa(SACA, 4); corre(20); OK(strstr(orden("estado"), "puesta en el Mac")); pulsa(SACA, 4); corre(20); OK(strstr(orden("estado"), "Compartida: sin poner"));
    orden("reinicia"); corre(2000); OK(mac_app_key(27)); orden("apaga"); OK(!mac_app_encendida() && busca("/etc/somamac.pram")->n == 256); foto(dir, "8_apagada");
    /* un disco duro nuevo: queda puesto, y es un volumen HFS vacio */
    pulsa(CREA, 3); foto(dir, "9_crear"); OK(mac_app_key(27)); OK(!hay(TAM, 0)); pulsa(CREA, 3); pulsa(TAM, 0); { struct arch *a = busca(MCO_RAIZ "/Disco Plus.img"); OK(a && a->n == 20u << 20 && a->b[1024] == 'B' && a->b[1025] == 'D' && a->b[a->n - 1024] == 'B' && !memcmp(a->b + 1024 + 37, "Disco duro", 10)); } OK(strstr(orden("estado"), "Disco duro 2: /usuario/SOMA MAC/Disco Plus.img"));
    /* SOMA_1236_DISCO_DE_CADA_UNO: cada Mac, los suyos */
    OK(strstr(orden("modelo se"), "Disco duro: ninguno")); OK(!strstr(orden("estado"), "Disco Plus.img")); pulsa(CREA, 2); foto(0, ""); pulsa(TAM, 0); OK(strstr(orden("estado"), "Disco duro 1: /usuario/SOMA MAC/Disco SE.img")); foto(dir, "9b_cada_uno");
    orden("modelo plus"); OK(strstr(orden("estado"), "Disco Plus.img") && !strstr(T, "Disco SE.img")); { struct arch *a = busca("/etc/somamac.conf"); OK(a && strstr((char *)a->b, "H02 /usuario/SOMA MAC/Disco Plus.img\nH11 /usuario/SOMA MAC/Disco SE.img\nH12 \n")); }
    /* soltar archivos */
    { int x = 0, y = 0; foto(0, ""); OK(mac_app_donde(DISCO, 0, &x, &y)); static const char U[] = "/usuario/d/sistema.img", R[] = MCO_ROM "/iie.rom", V[] = "/usuario/a.txt\n/usuario/b"; OK(!strcmp(mac_app_encima(U, sizeof U - 1, x, y), "Poner como disquete")); OK(!strcmp(mac_app_encima(R, sizeof R - 1, W / 2, H / 2), "Copiar en ROM")); OK(!strcmp(mac_app_encima(V, sizeof V - 1, W / 2, H / 2), "Copiar en Compartida")); OK(!mac_app_encima(V, sizeof V - 1, x, y));
      mac_app_suelta(V, sizeof V - 1, W / 2, H / 2); OK(!strcmp(g_solt, MCO_CARPETA "</usuario/a.txt\n/usuario/b")); mac_app_suelta(R, sizeof R - 1, W / 2, H / 2); OK(strstr(g_solt, "/ROM<")); mac_app_suelta(U, sizeof U - 1, x, y); OK(strstr(orden("estado"), "Disquete 1: /usuario/d/sistema.img")); }
    /* SOMA_1226_MAC_IICX: el de color: su ROM, su monitor, y se apaga solo */
    { static uint8_t r2[262144]; f = fopen("tests/mac_rom_1226.dat", "rb"); OK(f && fread(r2, 1, sizeof r2, f) > 1000); if (f) fclose(f); haz(MCO_ROM "/iicx.rom", r2, sizeof r2, 0); } OK(strstr(orden("roms"), "Macintosh IIcx: est")); pulsa(MOD, 3); OK(hay(PANT, 0)); pulsa(PANT, 0); OK(strstr(orden("monitor"), "832 x 624")); foto(dir, "10_iicx"); OK(strstr(orden("estado"), "68030 a 15,7 MHz"));
    pulsa(ON, 0); OK(mac_app_encendida()); corre(6000); foto(dir, "11_color"); { int azul = 0; for (int i = 0; i < W * H; i++) azul += g_fb[i] == 0x0080FF; OK(azul > 50000); } OK(strstr(orden("informe"), "ROM 97221136")); pulsa(18, 0); foto(dir, "11b_pausa"); { uint32_t *q = malloc((size_t)W * H * 4); memcpy(q, g_fb, (size_t)W * H * 4); corre(1000); foto(0, ""); OK(!memcmp(q, g_fb, (size_t)W * H * 4)); free(q); } OK(mac_app_encendida() && mac_app_key(13)); foto(0, ""); OK(hay(18, 0)); orden("apaga"); OK(busca("/etc/somamac2.pram") && !mac_app_encendida());
    /* SOMA_1229_MAQ_HILOS: mientras se escribe un sector (cede la CPU) se cambia el disco: el sector va al viejo, y el nuevo no se toca hasta que el Mac sabe que esta */
    { struct arch *a = busca("/usuario/d/entero.hda"); haz("/usuario/d/nuevo.hda", a->b, a->n, 0); orden("modelo plus"); orden("disquete 1 /usuario/d/sistema.img"); orden("disquete 2 fuera"); orden("duro 1 fuera"); orden("duro 2 fuera"); OK(strstr(orden("duro 2 /usuario/d/entero.hda"), "Disco puesto")); orden("enciende"); OK(mac_app_encendida());
      g_escr = 0; g_antes = cambia_disco; for (int i = 0; i < 400 && !g_escr; i++) corre(16); OK(g_escr == 1 && !g_antes); OK(!strcmp(g_donde, "/usuario/d/entero.hda")); OK(strstr(orden("estado"), "nuevo.hda")); orden("apaga"); orden("duro 2 fuera"); }
    /* un disco que no vale no quita el que hay, y si no se llega a encender no se guarda nada encima de lo que recordaba */
    { orden("disquete 1 /usuario/d/sistema.img"); OK(strstr(orden("disquete 1 /usuario/d/corto.img"), "peque")); OK(strstr(orden("estado"), "sistema.img")); orden("disquete 1 fuera"); struct arch *p = busca("/etc/somamac.pram"); memset(p->b, 0x5A, 256); haz(MCO_ROM "/1986 lo que sea.ROM", rom, 100, 0); (void)orden("enciende"); OK(!mac_app_encendida() && busca("/etc/somamac.pram")->b[7] == 0x5A); haz(MCO_ROM "/1986 lo que sea.ROM", rom, 131072, 0); }
    /* SOMA_1227_FICHAS: la del SE desde su ventana, la de uno que aun no se enciende, y elegir el Classic desde la suya */
    foto(0, ""); pulsa(16, 1); foto(dir, "12_ficha"); OK(!hay(MOD, 0)); OK(mac_app_key('3')); foto(0, ""); OK(mac_app_key(27) && hay(MOD, 0) && !mac_app_key(27)); OK(strstr(orden("ficha quadra650"), "Quadra 650")); foto(dir, "13_quadra");
    OK(strstr(orden("ficha classic"), "999")); foto(0, ""); { int x = 0, y = 0; OK(mfi_donde(8, mfi_busca("classic"), &x, &y)); mac_app_click(x, y, 0, 0, W, H); } OK(strstr(orden("estado"), "Macintosh Classic") && hay(MOD, 0));
    /* SOMA_1241_MAC_MAS: una ROM para cuatro; el 512K, solo con disquetes de 400 KB; el SE/30, sin monitor que elegir; y las filas que no caben */
    OK(strstr(orden("roms"), "Macintosh SE/30: est") && strstr(T, "Macintosh II: est") && strstr(T, "Macintosh IIx: est") && strstr(T, "Macintosh 512K: falta") && strstr(orden("modelo se3"), "Modelos")); OK(strstr(orden("modelo se"), "Macintosh SE\n") && strstr(orden("modelo se30"), "Macintosh SE/30\n") && !hay(PANT, 0)); OK(strstr(orden("modelo iici"), "Macintosh IIci\n") && strstr(orden("estado"), "25 MHz") && hay(PANT, 0)); pulsa(MOD, 6); OK(strstr(orden("estado"), "Macintosh II\n") && hay(PANT, 0)); foto(dir, "14_ii");
    { static uint8_t r3[65536]; memcpy(r3, rom, 65536); p32(r3, 0x28BA4E50); r3[8] = 1; haz(MCO_ROM "/512.rom", r3, sizeof r3, 0); static uint8_t z[409600]; haz("/usuario/d/chico.img", z, sizeof z, 0); } g_ms += 2000; mac_app_vigila(); orden("modelo 512k"); OK(strstr(orden("roms"), "Macintosh 128K: est") && strstr(T, "512K: est")); OK(!hay(CREA, 2) && !hay(DISCO, 2) && hay(DISCO, 0));
    OK(strstr(orden("duro 1 /usuario/d/entero.hda"), "discos duros") && strstr(orden("crea 20"), "discos duros") && strstr(orden("compartida pon"), "apagado") && !strstr(orden("estado"), "entero")); OK(strstr(orden("disquete 1 /usuario/d/sistema.img"), "400 KB")); OK(strstr(orden("disquete 1 /usuario/d/chico.img"), "Disco puesto"));
    foto(dir, "15_512k"); orden("enciende"); OK(mac_app_encendida()); corre(12000); foto(dir, "16_512k"); OK(strstr(orden("compartida pon"), "no entienden") && strstr(orden("informe"), "Macintosh 512K")); { int b = 0; for (int i = 0; i < W * H; i++) b += g_fb[i] == 0xFFFFFF; OK(b > 1024 * 684 / 3); } orden("apaga"); OK(busca("/etc/somamac4.pram"));
    /* SOMA_1243_APPLE_1_Y_II: el Apple 1 y el Apple II: sus ROM, sus disquetes aparte de los de los Mac, las letras y la tecla RESET */
    { static uint8_t z[2560], a2[12288], dsk[143360], b4[4096]; f = fopen("tests/ap_rom_1243.dat", "rb"); OK(f && fread(z, 1, sizeof z, f) == sizeof z); if (f) fclose(f); memcpy(a2 + 10240, z + 256, 2048); b4[0] = 0x4C; b4[1] = 0xB0; b4[2] = 0xE2; memcpy(dsk, z + 2304, 256);
      OK(strstr(orden("roms"), "Apple 1: no le hace falta") && strstr(T, "Apple II: falta")); orden("modelo apple1"); orden("enciende"); OK(mac_app_encendida()); corre(1500); for (const char *s = "300:a9 12\n300\n"; *s; s++) { OK(mac_app_key(*s)); corre(100); } corre(700); foto(dir, "18_sin_rom");      /* SOMA_1250_AP1_MONITOR */
      { int b = 0; for (int i = 0; i < W * H; i++) b += g_fb[i] == 0xFFFFFF; OK(b > 600); } orden("apaga");
      haz(MCO_ROM "/monitor.bin", z, 256, 0); haz(MCO_ROM "/basic.bin", b4, 4096, 0); haz(MCO_ROM "/a2.rom", a2, 12288, 0); haz("/usuario/d/juego.dsk", dsk, sizeof dsk, 0); haz("/usuario/d/juego2.po", dsk, sizeof dsk, 0); g_ms += 2000; mac_app_vigila(); }
    OK(strstr(orden("roms"), "Apple 1: lista") && strstr(T, "Apple II: lista")); orden("modelo apple1"); OK(!hay(DISCO, 0) && !hay(DISCO, 2) && strstr(orden("disquete 1 /usuario/d/juego.dsk"), "no lleva discos")); OK(!strstr(orden("estado"), "chico.img")); orden("enciende"); OK(mac_app_encendida()); corre(1500); OK(mac_app_key('h') && mac_app_key('\n')); corre(500); foto(dir, "18_apple1"); OK(strstr(orden("informe"), "Apple 1\nPC")); { int b = 0; for (int i = 0; i < W * H; i++) b += g_fb[i] == 0xFFFFFF; OK(b > 100); } orden("apaga");
    OK(strstr(orden("modelo apple2"), "Apple II") && strstr(orden("disquete 1 /usuario/d/sistema.img"), "140 KB") && strstr(orden("disquete 1 /usuario/d/juego2.po"), "Disco puesto") && strstr(orden("duro 1 /usuario/d/entero.hda"), "solo con disquetes") && strstr(orden("monitor 2"), "verde") && strstr(orden("monitor 1"), "color")); foto(dir, "19_apple2");
    orden("enciende"); corre(3000); foto(dir, "20_apple2"); OK(strstr(orden("informe"), "Apple II\nPC 08") && strstr(T, "ROM propia") && strstr(T, "modos 08")); orden("disquete 1 fuera"); orden("reinicia"); corre(500); OK(mac_app_key('z')); corre(200); foto(dir, "21_apple2"); orden("teclea hola~"); corre(1000); g_tecla[0x58] = 1; corre(100); g_tecla[0x58] = 0; corre(100); OK(strstr(orden("informe"), "Apple II")); orden("apaga"); orden("disquete 2 /usuario/d/juego.dsk");
    /* SOMA_1253_DISQUETES: un programa escribe un sector (a ceros) y, antes de que la maquina lo pase a la imagen, se apaga, se saca, se cambia o se reinicia: tiene que estar. Lo hace
     * el sector de arranque: espera a la cabecera de un sector, escribe FF, D5 AA AD, 343 veces 96 y DE AA EB, y se queda en 086D */
    { static const uint8_t W6[] = { 0x01, 0xBD, 0x8C, 0xC0, 0x10, 0xFB, 0xC9, 0xD5, 0xD0, 0xF7, 0xBD, 0x8C, 0xC0, 0x10, 0xFB, 0xC9, 0xAA, 0xD0, 0xEE, 0xBD, 0x8C, 0xC0, 0x10, 0xFB, 0xC9, 0x96, 0xD0, 0xE5, 0xA0, 0x0B, 0xBD, 0x8C, 0xC0, 0x10, 0xFB, 0x88, 0xD0, 0xF8, 0xBD, 0x8D, 0xC0, 0xBD, 0x8E, 0xC0, 0xA9, 0xFF, 0x9D, 0x8F, 0xC0, 0xDD, 0x8C, 0xC0, 0x20, 0x70, 0x08, 0x20, 0x70, 0x08, 0xA9, 0xD5, 0x20, 0x70, 0x08, 0xA9, 0xAA, 0x20, 0x70, 0x08, 0xA9, 0xAD, 0x20, 0x70, 0x08, 0xA9, 0x96, 0xA0, 0x00, 0x20, 0x70, 0x08, 0x88, 0xD0, 0xFA, 0xA0, 0x57, 0x20, 0x70, 0x08, 0x88, 0xD0, 0xFA, 0xA9, 0xDE, 0x20, 0x70, 0x08, 0xA9, 0xAA, 0x20, 0x70, 0x08, 0xA9, 0xEB, 0x20, 0x70, 0x08, 0xBD, 0x8E, 0xC0, 0x4C, 0x6D, 0x08, 0x9D, 0x8D, 0xC0, 0xDD, 0x8C, 0xC0, 0x60 }; static uint8_t d6[143360]; static const char *const COMO[4] = { "apaga", "disquete 1 fuera", "disquete 1 /usuario/d/juego2.po", "reinicia" };
      for (int q = 0; q < 4; q++) {
        memset(d6, 0xFF, sizeof d6); memcpy(d6, W6, sizeof W6); haz("/usuario/d/escribe.dsk", d6, sizeof d6, 0); OK(strstr(orden("disquete 1 /usuario/d/escribe.dsk"), "Disco puesto")); orden("enciende"); int v = 0; while (v < 400 && !strstr(orden("informe"), "PC 086D")) { corre(16); v++; }
        OK(v < 400); struct arch *p = busca("/usuario/d/escribe.dsk"); OK(p && !memcmp(p->b, d6, sizeof d6)); orden(COMO[q]); if (q) corre(32);
        int ceros = 0; p = busca("/usuario/d/escribe.dsk"); for (int s = 0; s < 16; s++) { int c = 0; for (int i = 0; i < 256; i++) c += p->b[s * 256 + i] == 0; ceros += c == 256; } OK(ceros == 1); if (ceros != 1) printf("perdido con: %s\n", COMO[q]); orden("apaga"); }
      orden("disquete 1 fuera"); }
    orden("modelo 512k"); OK(strstr(orden("estado"), "chico.img") && !strstr(T, "juego")); orden("modelo apple2"); OK(strstr(orden("estado"), "juego.dsk") && !strstr(T, "chico")); OK(strstr((char *)busca("/etc/somamac.conf")->b, "1 /usuario/d/chico.img\nA2 /usuario/d/juego.dsk\n"));
    { int x, y; orden("modelo lisa"); mac_app_render(0, 0, 760, 600, 1); OK(mac_app_donde(MOD, 23, &x, &y) && !mac_app_donde(MOD, 2, &x, &y) && !mac_app_donde(GAL, 0, &x, &y) && mac_app_donde(GAL, 1, &x, &y)); mac_app_click(x, y, 0, 0, 760, 600); mac_app_render(0, 0, 760, 600, 1); OK(mac_app_donde(GAL, 0, &x, &y) && !mac_app_donde(MOD, 23, &x, &y)); for (int i = 0; i < 20; i++) { mac_app_mouse(300, 200, 0, 0, 760, 600, -9, 0); mac_app_render(0, 0, 760, 600, 1); } mac_app_render(0, 0, 760, 600, 1); OK(mac_app_donde(MOD, 21, &x, &y)); mac_app_mouse(300, 200, 0, 0, 760, 600, 9, 0); OK(!mac_app_key(27));
      if (dir) { memset(g_fb, 0, W * H * 4); mac_app_render(0, 0, 760, 600, 1); uint8_t *g = malloc(760 * 600 * 3); for (int i = 0; i < 760 * 600; i++) { uint32_t v = g_fb[i / 760 * W + i % 760]; g[i * 3] = (uint8_t)(v >> 16); g[i * 3 + 1] = (uint8_t)(v >> 8); g[i * 3 + 2] = (uint8_t)v; } char r[300]; snprintf(r, sizeof r, "%s/17_filas.ppm", dir); FILE *q = fopen(r, "wb"); if (q) { fprintf(q, "P6 760 600 255\n"); fwrite(g, 3, 760 * 600, q); fclose(q); } free(g); }
      orden("modelo classic"); mac_app_render(0, 0, 760, 600, 1); OK(mac_app_donde(MOD, 2, &x, &y)); static const int M_[4][2] = { { 200, 150 }, { 300, 400 }, { 500, 300 }, { 1080, 400 } }; for (int i = 0; i < 4; i++) mac_app_render(0, 0, (uint32_t)M_[i][0], (uint32_t)M_[i][1], 1); }
    /* SOMA_1244_MAC_LC: el LC III, con su ROM de un mega: enciende, se ve en color y guarda sus ajustes aparte; y que monitor admite cada uno */
    { static uint8_t r4[1048576]; f = fopen("tests/mac_rom_1244.dat", "rb"); OK(f && fread(r4, 1, sizeof r4, f) > 1000); if (f) fclose(f); p32(r4, 0xECBBC41C); haz(MCO_ROM "/lc3.rom", r4, sizeof r4, 0); g_ms += 2000; mac_app_vigila(); }
    OK(strstr(orden("roms"), "Macintosh LC III: est") && strstr(T, "Macintosh LC II: falta") && strstr(T, "Classic II: falta")); OK(strstr(orden("modelo colorclassic"), "Color Classic") && strstr(orden("monitor"), "el de dentro") && !hay(PANT, 0)); OK(strstr(orden("modelo classicii"), "Classic II") && !hay(PANT, 0)); OK(strstr(orden("modelo lcii"), "LC II") && strstr(orden("monitor 3"), "640 x 480") && strstr(orden("monitor 2"), "512 x 384")); OK(strstr(orden("modelo lc475"), "LC 475") && strstr(orden("monitor 3"), "1024 x 768") && strstr(orden("modelo performa630"), "Performa 630") && strstr(orden("monitor"), "512 x 384") && strstr(orden("monitor 1"), "640 x 480")); OK(strstr(orden("modelo iivx"), "IIvx") && strstr(orden("estado"), "32 MHz"));
    OK(strstr(orden("modelo lciii"), "LC III") && strstr(orden("monitor 1"), "640 x 480") && strstr(orden("estado"), "25 MHz") && hay(PANT, 0)); foto(dir, "22_lciii"); orden("disquete 1 /usuario/d/sistema.img"); orden("enciende"); OK(mac_app_encendida()); corre(3000); g_tecla[0x26] = 1; corre(100); g_tecla[0x26] = 0; corre(6000); foto(dir, "23_lciii"); { int azul = 0; for (int i = 0; i < W * H; i++) azul += g_fb[i] == 0x0080FF; OK(azul > 30000); } OK(strstr(orden("informe"), "Macintosh LC III") && strstr(T, "Egret")); orden("apaga"); OK(busca("/etc/somamac5.pram"));
    /* SOMA_1251_LISA: con la ROM en dos mitades, un disquete con etiquetas y un ProFile recien creado; el teclado, el raton, los ajustes y que se apague solo */
    { static uint8_t r5[16384], m5[2][8192], d5[419284]; f = fopen("tests/lisa_rom_1251.dat", "rb"); OK(f && fread(r5, 1, sizeof r5, f) > 1000); if (f) fclose(f); for (int i = 0; i < 16384; i++) m5[i & 1][i / 2] = r5[i]; haz(MCO_ROM "/341-0175-h", m5[0], 8192, 0); g_ms += 2000; mac_app_vigila(); OK(strstr(orden("roms"), "Apple Lisa: falta"));
      haz(MCO_ROM "/341-0176-h", m5[1], 8192, 0); d5[0] = 4; d5[0x52] = 1; p32(d5 + 0x40, 409600); p32(d5 + 0x44, 9600); for (int i = 84; i < 419284; i++) d5[i] = (uint8_t)(i * 7 + i / 512); haz("/usuario/d/los.dc42", d5, sizeof d5, 0); g_ms += 2000; mac_app_vigila(); }
    orden("apaga"); OK(strstr(orden("roms"), "Apple Lisa: lista") && strstr(orden("modelo lisa"), "Apple Lisa") && !hay(PANT, 0) && hay(DISCO, 0) && !hay(DISCO, 1) && hay(DISCO, 2) && !hay(DISCO, 3)); foto(dir, "24_lisa"); OK(strstr(orden("estado"), "5 MHz") && !strstr(T, "sistema.img") && strstr(orden("disquete 2 /usuario/d/los.dc42"), "una disquetera") && strstr(orden("disquete 1 /usuario/d/sistema.img"), "400 KB") && strstr(orden("disquete 1 /usuario/d/los.dc42"), "Disco puesto"));
    OK(strstr(orden("crea 20"), "5 o de 10")); orden("crea 5"); for (int i = 0; i < 50 && !strstr(orden("estado"), "ProFile Lisa.img"); i++) usleep(20000); { struct arch *p = busca(MCO_RAIZ "/ProFile Lisa.img"); OK(p && p->n == 5175296); }
    orden("enciende"); OK(mac_app_encendida()); corre(9000); g_tecla[0x1E] = 1; corre(200); g_tecla[0x1E] = 0; corre(400); foto(dir, "25_lisa"); { static char inf[6000]; snprintf(inf, sizeof inf, "%s", orden("informe")); OK(strstr(inf, "Apple Lisa") && strstr(inf, "ProFile 002600") && strstr(inf, "bloques 00000006")); }
    { struct arch *p = busca("/usuario/d/los.dc42"); OK(p && p->n == 419284 && p->b[84 + (17 * 0 + 0)] == (uint8_t)(84 * 7)); p = busca(MCO_RAIZ "/ProFile Lisa.img"); OK(p && p->b[77 * 532 + 10] == (uint8_t)(10 * 5 + 1)); OK(!strstr(orden("estado"), "los.dc42")); }      /* escribe en los dos, y ha expulsado el disquete */
    OK(strstr(orden("compartida pon"), "no entiende")); orden("apaga"); OK(busca("/etc/somamac7.pram")); OK(strstr(orden("modelo plus"), "Plus") && strstr(orden("estado"), "sistema.img"));
    /* SOMA_1252_BARRAS: la galeria se arrastra, las flechas eligen el ordenador, y el aviso se quita pulsandolo y no tapa los botones de la carpeta de las ROM */
    { const struct mba *mac_app_barra(void), *b = mac_app_barra(); foto(0, ""); OK(mac_app_key(1)); foto(dir, "26_arriba"); OK(b->tope > 0 && mac_app_barra()->by == b->y); int x = b->x + 9, y = b->by + 8, qx, qy; mac_app_click(x, y, 0, 0, W, H); foto(0, ""); OK(b->agarre); OK(mac_app_mouse(x + 40, y + 900, 0, 0, W, H, 0, 1)); foto(dir, "27_abajo"); OK(mac_app_donde(MOD, 23, &qx, &qy) || b->by + b->bh == b->y + b->h);
      (void)mac_app_mouse(x, y, 0, 0, W, H, 0, 0); OK(!b->agarre); foto(0, ""); mac_app_click(x, b->y + 2, 0, 0, W, H); foto(0, ""); OK(b->by + b->bh < b->y + b->h); OK(strstr(orden("modelo se"), "Macintosh SE\n")); foto(0, ""); OK(mac_app_key(2)); OK(strstr(orden("estado"), "Macintosh Plus")); OK(mac_app_key(6)); OK(strstr(orden("estado"), "Macintosh SE")); OK(mac_app_key(14)); foto(0, ""); OK(!strstr(orden("estado"), "Macintosh SE\n"));
      OK(strstr(orden("modelo apple1"), "Apple 1")); foto(dir, "28_aviso"); OK(hay(ABRE_ROM, 0) && mac_app_donde(ABRE_ROM, 0, &qx, &qy)); int negro = 0; for (int i = -14; i < 14; i++) negro += (g_fb[(qy - 13) * W + qx + i] & 0xFFFFFF) == 0; OK(negro < 28); g_ms += 9000; mac_app_tick(); }
    if (fallos) return 1;
    printf("test_mac_app_1224: OK\n");
    return 0;
}
