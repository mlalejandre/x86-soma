/* SOMA_1227_FICHAS: la enciclopedia: que a ninguna ficha le falte nada, las dos ventanas con sus cuatro hojas a varios tamanos, la pregunta, la linea del tiempo, y las
 * fotos: la direccion que se pide, de Internet a Mi unidad, sin red, y de otro tamano si no estaba el primero. Con una carpeta como argumento, deja capturas. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fb.h"
#include "thread.h"
#include "maq_ficha.h"
#include "maq_foto.h"
#include "pc_dibujo_1218.h"
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
uint64_t timer_get_uptime_ms(void) { return 1000; }
int g_wf182_on = 1, hz_mov_on = 1;
void gui_despierta(void) { }
struct tcb *thread_create(const char *n, thread_func_t f, void *a) { (void)n; (void)f; (void)a; return (struct tcb *)1; }
void thread_sleep(uint32_t ms) { (void)ms; }
extern uint32_t *g_fb; extern int g_fbw, g_fbh;
void fb_reset_clip(void) { fb_set_clip(0, 0, 1 << 20, 1 << 20); }
/* Internet y Mi unidad, de mentira */
static char g_url[96][400], g_disco[96][200]; static int g_nu, g_nd, g_red, g_unidad = 1, g_soloorig;
int mft_hay(void) { return g_unidad; }
int mft_lee(const char *r, uint8_t **d, uint32_t *n) { for (int i = 0; i < g_nd; i++) if (!strcmp(g_disco[i], r)) { *d = malloc(200); memset(*d, 7, 200); *n = 200; return 0; } return -1; }
int mft_guarda(const char *r, const uint8_t *d, uint32_t n) { (void)d; if (!g_unidad || n != 200) return -1; snprintf(g_disco[g_nd++], 200, "%s", r); return 0; }
int mft_baja(const char *u, uint8_t **d, uint32_t *n) { snprintf(g_url[g_nu++ % 96], 400, "%s", u); if (!g_red) return -2; if (g_soloorig && strstr(u, "/thumb/")) return -1; *d = malloc(200); memset(*d, 7, 200); *n = 200; return 0; }
int mft_decodifica(const uint8_t *d, uint32_t n, uint32_t **px, int *w, int *h) { (void)n; if (d[0] != 7) return -1; *w = 1300; *h = 975; *px = malloc(1300u * 975u * 4u); for (int y = 0; y < 975; y++) for (int x = 0; x < 1300; x++) (*px)[y * 1300 + x] = (uint32_t)(120 + x / 12) << 16 | (uint32_t)(100 + y / 9) << 8 | 90u; return 0; }
static int fallos; static char T[8192];
#define OK(x) do { if (!(x)) { printf("test_fichas_1227: FALLO linea %d: %s\n%s\n", __LINE__, #x, T); fallos++; } } while (0)
static int W = 1100, H = 700; static const char *g_dir;
enum { VUELVE = 1, HOJA, FICHA, FOTO, GRANDE, CIERRA, RESP, USA, TODAS, OTRA };      /* los de maq_ficha.c */
static void pinta(struct mfi *m, const char *n)
{
    memset(g_fb, 0x33, (size_t)(1200 * 900 * 4)); g_fbw = W; g_fbh = H; fb_reset_clip(); mfi_pinta(m, 0, 0, W, H, m->mx, m->my); if (!g_dir || !n) return;
    uint8_t *rgb = malloc((size_t)(W * H * 3)); for (int i = 0; i < W * H; i++) { rgb[i * 3] = (uint8_t)(g_fb[i] >> 16); rgb[i * 3 + 1] = (uint8_t)(g_fb[i] >> 8); rgb[i * 3 + 2] = (uint8_t)g_fb[i]; }
    char r[300]; snprintf(r, sizeof r, "%s/%s.ppm", g_dir, n); FILE *f = fopen(r, "wb"); if (f) { fprintf(f, "P6 %d %d 255\n", W, H); fwrite(rgb, 3, (size_t)(W * H), f); fclose(f); } free(rgb);
}
static int pulsa(struct mfi *m, int a, int id) { int x, y; pinta(m, 0); if (mfi_donde(a, id, &x, &y)) return mfi_clic(m, x, y); printf("no esta la zona %d %d\n", a, id); fallos++; return -9; }
static int hay(struct mfi *m, int a, int id) { int x, y; pinta(m, 0); return mfi_donde(a, id, &x, &y); }
int main(int argc, char **av)
{
    g_dir = argc > 1 ? av[1] : 0; g_fb = calloc(1200 * 900, 4); static struct mfi m = { .cual = -1 }, z = { .cual = -1 };
    OK(mfi_n() == 30); OK(mfi_mal(T, sizeof T) == 0);
    /* cada ficha, sus cuatro hojas, en las dos ventanas y a varios tamanos (sin fotos): nada se sale ni falla, y todas dicen algo */
    static const int TAM[4][2] = { { 1100, 700 }, { 760, 500 }, { 430, 360 }, { 200, 150 } };
    for (int e = 0; e < 2; e++) for (int f = 0; f < 30; f++) for (int t = 0; t < 4; t++) { W = TAM[t][0]; H = TAM[t][1]; if (t && f % 5) continue; mfi_abre(&m, e, f); for (int h = 0; h < 6; h++) { (void)mfi_tecla(&m, (char)('1' + h)); pinta(&m, 0); OK(m.alto > 200); (void)mfi_rueda(&m, 1000); pinta(&m, 0); OK(m.des == (m.alto > m.visto ? m.alto - m.visto : 0)); } }
    W = 1100; H = 700; mft_trabaja(); OK(mfi_busca("386") == 2 && mfi_busca("38") == -1 && mfi_busca("lcii") > 5); { char c[24]; OK(!strcmp(mfi_clave(2, c, sizeof c), "386") && strstr(mfi_nombre(2, c, sizeof c), "80386")); }
    /* sin red: lo dice, y no insiste solo */
    mfi_abre(&m, MFI_PC, 2); pinta(&m, 0); mft_trabaja(); g_nu = 0; pinta(&m, "1_386_sin_red"); mft_trabaja(); OK(g_nu == 0 && hay(&m, OTRA, 0) && !hay(&m, GRANDE, 0));
    g_red = 1; OK(pulsa(&m, OTRA, 0) == MFI_SI); mft_trabaja(); OK(g_nu == 1 && !strcmp(g_url[0], "https://upload.wikimedia.org/wikipedia/commons/thumb/d/d3/Compaq_Deskpro_386_16Mhz.jpg/960px-Compaq_Deskpro_386_16Mhz.jpg")); OK(g_nd == 1 && !strcmp(g_disco[0], MFT_CARPETA "/Compaq_Deskpro_386_16Mhz.jpg"));
    pinta(&m, "2_386_foto"); OK(hay(&m, GRANDE, 0)); { struct mft_foto *f = mft_da("d/d3/Compaq_Deskpro_386_16Mhz.jpg", 960); OK(f->est == MFT_LISTA && f->w == 960 && f->h == 720); }
    OK(pulsa(&m, GRANDE, 0) == MFI_SI && m.grande == 1); pinta(&m, "3_grande"); OK(mfi_tecla(&m, 27) == MFI_SI && !m.grande && m.cual == 2);
    if (hay(&m, FOTO, 1)) { OK(pulsa(&m, FOTO, 1) == MFI_SI && m.foto == 1); } else OK(0);
    OK(pulsa(&m, HOJA, 1) == MFI_SI && m.hoja == 1); pinta(&m, 0); mft_trabaja(); pinta(&m, "4_386_dentro"); OK(pulsa(&m, HOJA, 2) == MFI_SI); pinta(&m, "5_386_programas"); OK(pulsa(&m, HOJA, 3) == MFI_SI); pinta(&m, "6_386_sabias");
    (void)mfi_rueda(&m, 100); pinta(&m, "7_386_pregunta"); m.des = 0; while (!(hay(&m, RESP, 0) && hay(&m, RESP, 1)) && mfi_rueda(&m, 2)) { } OK(pulsa(&m, RESP, 0) == MFI_SI && m.resp[0] == 0); pinta(&m, 0); (void)mfi_rueda(&m, 100); pinta(&m, "8_386_respuesta"); OK(!hay(&m, RESP, 1));
    /* la linea del tiempo lleva a otro, tambien de la otra familia, y se queda en la hoja */
    OK(pulsa(&m, FICHA, mfi_busca("lcii")) == MFI_SI && m.cual == mfi_busca("lcii") && m.hoja == 3 && m.resp[0] == -1); OK(mfi_tecla(&m, '+') == MFI_SI && m.cual == mfi_busca("iivx")); OK(mfi_tecla(&m, '-') == MFI_SI && m.cual == mfi_busca("lcii"));
    /* SOMA_1252_BARRAS: la barra de cada ficha, como la usa una persona, en las dos ventanas y a varios tamanos; y lejos del borde, que es para cambiar el tamano */
    { int vistas = 0; for (int e = 0; e < 2; e++) for (int f = 0; f < 30; f++) for (int t = 0; t < 3; t++) for (int h = 0; h < 6; h++) {
        W = TAM[t][0]; H = TAM[t][1]; if (t && f % 5) continue; mfi_abre(&z, e, f); (void)mfi_tecla(&z, (char)('1' + h)); pinta(&z, 0); struct mba *b = &z.b; if (z.alto <= z.visto) { OK(!b->tope && !mba_en(b, W - 12, 200)); continue; }
        vistas++; int x = W - 12, y = b->by + 9; OK(b->tope == z.alto - z.visto && z.des == 0 && b->x + b->w == W); OK(mfi_clic(&z, x, y) == MFI_SI && b->agarre && z.des == 0); OK(mfi_mueve(&z, x - 90, y + (b->h - b->bh) / 2, 1)); pinta(&z, 0); { int d = z.des * 2 - b->tope; OK((d < 0 ? -d : d) <= b->tope / 10 + 2 + 2 * b->tope / (b->h - b->bh)); }
        (void)mfi_mueve(&z, x, 5000, 1); pinta(&z, 0); OK(z.des == b->tope && b->by + b->bh == b->y + b->h); (void)mfi_mueve(&z, x, -5000, 1); pinta(&z, 0); OK(z.des == 0); (void)mfi_mueve(&z, x, 300, 0); OK(!b->agarre); (void)mfi_mueve(&z, x, 5000, 0); OK(z.des == 0);
        pinta(&z, 0); OK(mfi_clic(&z, x, b->y + b->h - 3) == MFI_SI && !b->agarre && z.des == (b->pag < b->tope ? b->pag : b->tope)); pinta(&z, 0); OK(mfi_clic(&z, W - 20, b->y + 2) == MFI_SI && (z.des == 0 || b->agarre)); (void)mfi_mueve(&z, x, 0, 0);
        OK(mfi_tecla(&z, 5) == MFI_SI && z.des == b->tope); OK(mfi_tecla(&z, 16) == MFI_SI && z.des < b->tope); OK(mfi_tecla(&z, 1) == MFI_SI && z.des == 0); OK(mfi_tecla(&z, 14) == MFI_SI && z.des > 0); OK(mfi_tecla(&z, 28) == MFI_SI && z.des == 0); OK(mfi_tecla(&z, 29) == MFI_SI && z.des > 0); int c = z.cual; OK(mfi_tecla(&z, 6) == MFI_SI && z.cual != c && mfi_tecla(&z, 2) == MFI_SI && z.cual == c); }
      OK(vistas > 60); W = 1100; H = 700; z.cual = -1; }
    OK(pulsa(&m, HOJA, 0) == MFI_SI); pinta(&m, "9_lcii_en_pc"); OK(!hay(&m, USA, m.cual));
    /* la del Mac, y las dos ventanas a la vez, cada una con lo suyo */
    mfi_abre(&z, MFI_MAC, mfi_busca("classic")); pinta(&z, 0); mft_trabaja(); pinta(&z, "10_classic"); mfi_abre(&m, MFI_PC, 0); pinta(&m, 0); { int x = 0, y = 0; OK(mfi_donde(HOJA, 2, &x, &y)); pinta(&z, 0); OK(mfi_clic(&m, x, y) == MFI_SI && m.hoja == 2 && z.hoja == 0); } OK(pulsa(&z, USA, z.cual) == MFI_USA);
    for (int h = 1; h < 4; h++) { char n[40]; snprintf(n, sizeof n, "1%d_classic", h); (void)pulsa(&z, HOJA, h); pinta(&z, 0); mft_trabaja(); pinta(&z, n); } (void)pulsa(&z, FICHA, mfi_busca("quadra650")); (void)pulsa(&z, HOJA, 0); pinta(&z, 0); mft_trabaja(); pinta(&z, "14_quadra"); OK(hay(&z, USA, z.cual)); OK(pulsa(&z, VUELVE, 0) == MFI_CIERRA && z.cual == -1);
    /* si el tamano no esta, el siguiente; el de 0 pide el original, y una en Mi unidad no se vuelve a bajar */
    g_soloorig = 1; g_nu = 0; (void)mft_da("9/9b/Macintosh_LC_III_front.jpg", 960); mft_trabaja(); OK(g_nu == 3 && strstr(g_url[1], "/500px-") && !strcmp(g_url[2], "https://upload.wikimedia.org/wikipedia/commons/9/9b/Macintosh_LC_III_front.jpg")); g_soloorig = 0;
    g_nu = 0; (void)mft_da("d/db/Macintosh_LC.jpg", 0); mft_trabaja(); OK(g_nu == 1 && !strstr(g_url[0], "thumb"));
    g_nd = 0; g_nu = 0; OK(mfi_todas() == 0); mft_trabaja(); { int a, b, c; OK(!mft_todas_va(&a, &b, &c) && a == b && b > 48 && b < 90 && c == 0 && g_nd == b && g_nu == b); } g_nu = 0; OK(mfi_todas() == 0); mft_trabaja(); OK(g_nu == 0); g_unidad = 0; OK(mfi_todas() == -1); g_unidad = 1;
    g_nd = 0; g_red = 0; OK(mfi_todas() == 0); mft_trabaja(); { int a, b, c; OK(!mft_todas_va(&a, &b, &c) && a == 0 && c == 3); }      /* sin red, a la tercera lo deja */
    { uint32_t s[8] = { 0, 0xFFFFFF, 0x100000, 0x300000, 0, 0xFFFFFF, 0x100000, 0x300000 }, d[2]; mft_reduce(s, 4, 2, d, 2, 1, 0); OK(d[0] == 0x7F7F7F && d[1] == 0x200000); }
    { char q[80]; OK(!strcmp(mfi_sistema("486", q, sizeof q), "MS-DOS 6.22 y Windows 3.11") && !strcmp(mfi_sistema("plus", q, sizeof q), "Sistema 6.0.8")); T[0] = 0; OK(mfi_orden("mmx", T, sizeof T) && strstr(T, "instalarle: Windows 95 OSR2")); }      /* SOMA_1237_QUE_INSTALAR */
    T[0] = 0; OK(mfi_orden("pentium", T, sizeof T) && strstr(T, "Intel Pentium") && strstr(T, "475 millones") == 0 && strstr(T, "1993")); OK(!mfi_orden("zx81", T, sizeof T));
    /* SOMA_1293_FICHAS_PC: el esquema: elegir una pieza, soltarla, el viaje paso a paso y volver; los juegos; las seis preguntas con su nota; y un Mac no tiene esas hojas */
    enum { PIEZA = 12, PASO, H_ESQ = 4, H_JUE = 5 }; g_unidad = g_red = 1; g_nd = 0; static const char *const PC[6] = { "8086", "286", "386", "486", "pentium", "mmx" };
    for (int p = 0; p < 6; p++) {
        char n[40]; W = 1100; H = 700; mfi_abre(&m, MFI_PC, mfi_busca(PC[p])); OK(pulsa(&m, HOJA, H_ESQ) == MFI_SI && m.hoja == H_ESQ); snprintf(n, sizeof n, "20_esquema_%s", PC[p]); pinta(&m, n);
        OK(pulsa(&m, PIEZA, 5) == MFI_SI && m.pieza == 5); snprintf(n, sizeof n, "21_pieza_%s", PC[p]); pinta(&m, n); OK(pulsa(&m, PIEZA, 5) == MFI_SI && !m.pieza);
        int k = 0; OK(pulsa(&m, PASO, 1) == MFI_SI && m.paso == 1); snprintf(n, sizeof n, "22_paso_%s", PC[p]); pinta(&m, n); while (hay(&m, PASO, m.paso + 1) && k++ < 12) (void)pulsa(&m, PASO, m.paso + 1); OK(k >= 4 && hay(&m, PASO, m.paso - 1) && hay(&m, PASO, 1)); OK(mfi_tecla(&m, 10) == MFI_SI && !m.paso);
        (void)mfi_rueda(&m, 1000); pinta(&m, 0); mft_trabaja(); snprintf(n, sizeof n, "23_abajo_%s", PC[p]); pinta(&m, n);
        OK(pulsa(&m, HOJA, H_JUE) == MFI_SI); snprintf(n, sizeof n, "24_juegos_%s", PC[p]); pinta(&m, n);
        OK(pulsa(&m, HOJA, 3) == MFI_SI); for (int q = 0; q < 6; q++) { m.des = 0; int v = 0; while (!(hay(&m, RESP, q * 4) && hay(&m, RESP, q * 4 + 2)) && v++ < 60) (void)mfi_rueda(&m, 3); OK(pulsa(&m, RESP, q * 4 + q % 3) == MFI_SI && m.resp[q] == q % 3); } pinta(&m, 0); (void)mfi_rueda(&m, 1000); snprintf(n, sizeof n, "25_nota_%s", PC[p]); pinta(&m, n);
        W = 430; H = 600; OK(pulsa(&m, HOJA, H_ESQ) == MFI_SI); snprintf(n, sizeof n, "26_estrecha_%s", PC[p]); pinta(&m, n); OK(pulsa(&m, PIEZA, 1) == MFI_SI);
        T[0] = 0; OK(mfi_orden(PC[p], T, sizeof T) && strstr(T, "Juegos: "));
    }
    W = 1100; H = 700; OK(pulsa(&m, HOJA, H_JUE) == MFI_SI && pulsa(&m, FICHA, mfi_busca("lcii")) == MFI_SI && m.hoja == 0 && !hay(&m, HOJA, H_ESQ) && !hay(&m, HOJA, H_JUE)); OK(mfi_tecla(&m, '5') == MFI_NADA);
    { char u[400]; mft_direccion("4/42/80486DX2_arch.svg", 960, u, sizeof u); OK(!strcmp(u, "https://upload.wikimedia.org/wikipedia/commons/thumb/4/42/80486DX2_arch.svg/960px-80486DX2_arch.svg.png")); }
    mfi_abre(&z, MFI_MAC, mfi_busca("486")); (void)pulsa(&z, HOJA, H_ESQ); (void)pulsa(&z, PASO, 1); pinta(&z, "27_esquema_mac");
    if (fallos) return 1;
    printf("test_fichas_1227: OK\n");
    return 0;
}
