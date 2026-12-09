/* SOMA_599_PROGRAMADOR_GRANDE: el editor de codigo (codeedit.c) sin el tope de 256 KB y 65 536 lineas.
 * Abre un programa de 6 MB y 200 000 lineas, edita al final, reemplaza todo, deshace, pega y comprueba que nada se corta. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "codeedit.h"
#include "clipboard.h"
#include "textfield.h"

static int n, fallos;
#define CK(c, ...) do { ++n; if (!(c)) { ++fallos; printf("FALLO: " __VA_ARGS__); printf("\n"); } } while (0)

/* --- lo que el editor usa de fuera --- */
static char *g_disco; static uint32_t g_disco_n; static char *g_escrito; static uint32_t g_escrito_n;
int acceso_carpeta(int t, char *o, uint32_t c) { (void)t; (void)o; (void)c; return -1; }
int acceso_usuario(void) { return 0; }
static char *g_clip; static uint32_t g_clip_n;
int clip_set_text(const char *s, uint32_t k) { free(g_clip); g_clip = malloc(k + 1); memcpy(g_clip, s, k); g_clip[k] = 0; g_clip_n = k; return 0; }
const char *clip_text(uint32_t *k) { if (k) *k = g_clip_n; return g_clip; }
void fb_fill_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
void fb_fill_rounded_rect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t c) { (void)x; (void)y; (void)w; (void)h; (void)r; (void)c; }
void fb_reset_clip(void) {}
void fb_set_clip(int32_t x, int32_t y, int32_t w, int32_t h) { (void)x; (void)y; (void)w; (void)h; }
void font_draw_string(uint32_t x, uint32_t y, const char *s, uint32_t fg, int sc) { (void)x; (void)y; (void)s; (void)fg; (void)sc; }
int keyboard_shift_held(void) { return 0; }
int tf_clip(struct tfield *t, int op) { (void)t; (void)op; return 0; }
int tf_drag(struct tfield *t, int mx, int my, int h) { (void)t; (void)mx; (void)my; (void)h; return 0; }
int tf_hit(const struct tfield *t, int mx, int my) { (void)t; (void)mx; (void)my; return 0; }
void tf_init(struct tfield *t, char *b, uint32_t c, int m) { (void)t; (void)b; (void)c; (void)m; }
int tf_key(struct tfield *t, char c, int ct, int sh) { (void)t; (void)c; (void)ct; (void)sh; return 0; }
void tf_press(struct tfield *t, int mx, int my, int sh) { (void)t; (void)mx; (void)my; (void)sh; }
void tf_render(struct tfield *t, int x, int y, int w, int h, int f, const char *p, uint32_t c) { (void)t; (void)x; (void)y; (void)w; (void)h; (void)f; (void)p; (void)c; }
void tf_select_all(struct tfield *t) { (void)t; }
void tf_set(struct tfield *t, const char *x) { (void)t; (void)x; }
int vfs_size(const char *p) { (void)p; return g_disco ? (int)g_disco_n : -1; }
char *vfs_read_alloc(const char *p, uint32_t *len) { (void)p; if (!g_disco) return 0; char *d = malloc(g_disco_n + 1); memcpy(d, g_disco, g_disco_n); d[g_disco_n] = 0; *len = g_disco_n; return d; }
int vfs_write(const char *p, const char *d, uint32_t len) { (void)p; free(g_escrito); g_escrito = malloc(len + 1); memcpy(g_escrito, d, len); g_escrito_n = len; return (int)len; }
int wf_init(void) { return 0; }
int wf_ascent(int px) { return px; }
int wf_descent(int px) { (void)px; return 2; }
int wf_width(const char *s, uint32_t k, int px, int fl) { (void)s; (void)fl; return (int)k * px / 2; }
int wf_width64(const char *s, uint32_t k, int px, int fl) { (void)s; (void)fl; return (int)k * px * 32; }
void wf_draw(int32_t x, int32_t b, const char *s, uint32_t k, int px, uint32_t c, int fl, int a) { (void)x; (void)b; (void)s; (void)k; (void)px; (void)c; (void)fl; (void)a; }

int main(void)
{
    const int L = 200000;                                   /* antes: 65 536 lineas y 256 KB como mucho */
    g_disco = malloc((size_t)L * 40); g_disco_n = 0;
    for (int i = 0; i < L; i++) g_disco_n += (uint32_t)snprintf(g_disco + g_disco_n, (size_t)L * 40 - g_disco_n, "\tlet variable_%06d = %d;\n", i, i);
    uint32_t esperado = g_disco_n + 3u * (uint32_t)L;      /* cada tabulador pasa a 4 espacios */
    CK(g_disco_n > (4u << 20), "el programa de prueba pasa de 4 MB (%u)", g_disco_n);
    CK(ce_inst_new() == 1, "editor");
    CK(ce_load("/workspace/grande.soma") == 1, "abre un programa de %u bytes", g_disco_n);
    uint32_t len = 0; const char *t = ce_text(&len);
    int lin = 0, col = 0, lines = 0, sel = 0; ce_status(&lin, &col, &lines, &sel);
    CK(len == esperado && lines == L + 1, "entero: %u bytes (esperado %u), %d lineas", len, esperado, lines);
    CK(!memcmp(t + len - 30, &"  let variable_199999 = 199999;\n"[2], 30), "con el final");
    /* escribir en la ultima linea */
    ce_goto_line(L); ce_key('X', 0, 0); ce_key('Y', 0, 0);
    t = ce_text(&len);
    CK(len == esperado + 2 && strstr(t + len - 40, "XYlet variable_199999"), "se escribe al final de 200 000 lineas");
    /* reemplazar todo: "variable" -> "una_variable_mas_larga" (crece ~2,8 MB) */
    ce_prompt(CE_PR_REPLACE);
    extern void ce_test_reemplaza(const char *a, const char *b);
    ce_test_reemplaza("variable", "una_variable_mas_larga");
    t = ce_text(&len);
    CK(len == esperado + 2 + 14u * (uint32_t)L && strstr(t, "una_variable_mas_larga_000000") && strstr(t + len - 60, "una_variable_mas_larga_199999"),
       "reemplazar todo hace crecer el texto: %u", len);
    CK(ce_undo(), "deshacer el reemplazo");
    t = ce_text(&len);
    CK(len == esperado + 2 && !strstr(t, "una_variable"), "vuelve a como estaba (%u)", len);
    /* pegar 1 MB */
    char *p = malloc(1u << 20); for (uint32_t i = 0; i < (1u << 20); i++) p[i] = (i % 64 == 63) ? '\n' : 'a' + (char)(i % 26); clip_set_text(p, 1u << 20);
    ce_escape(); ce_goto_line(1); ce_clip_op(CLIP_OP_PASTE);
    t = ce_text(&len); ce_status(&lin, &col, &lines, &sel);
    CK(len == esperado + 2 + (1u << 20) && lines == L + 1 + (1 << 20) / 64, "pegar 1 MB: %u bytes, %d lineas", len, lines);
    CK(ce_save() == 1 && g_escrito_n == len && !memcmp(g_escrito, t, len), "guarda todo");
    /* otra ventana, archivo pequeno: no comparte nada */
    int k = ce_inst_new(); free(g_disco); g_disco = strdup("hola\n"); g_disco_n = 5;
    CK(k == 2 && ce_load("/workspace/p.soma") == 1 && ce_text(&len) && len == 5, "segunda ventana independiente");
    ce_inst_drop(2); ce_select(1); ce_text(&len);
    CK(len == esperado + 2 + (1u << 20), "la primera sigue igual");
    ce_inst_drop(1);
    printf("test_codeedit_599: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
