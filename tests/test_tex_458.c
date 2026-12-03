/* SOMA_458_CONVIERTE: el LaTeX que escribe el procesador de textos (dc_escribe_latex) lo entiende entero el motor del maquetador
 * (tex.c): sin ordenes desconocidas, con el tachado (\sout), el color [HTML], los caracteres especiales, la tabla, la imagen y las
 * listas. Y \sout, \textcolor[HTML] y \textasciitilde sueltos. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doc_fmt.h"
#include "tex.h"

void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
uint64_t web_now_ms(void) { return 0; }
void web_yield(void) { }

static int fails, checks;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static int fw(const char *s, int n, int px, int st, void *u) { (void)u; int c = 0; for (int i = 0; i < n; i++) if (((unsigned char)s[i] & 0xC0) != 0x80) c++; return c * px * (st & 1 ? 62 : 55) / 100; }
static int fa(int px, void *u) { (void)u; return px * 9 / 10; }
static int fd(int px, void *u) { (void)u; return px / 4; }
static int fi(const char *p, int *w, int *h, void *u) { (void)u; if (strcmp(p, "doc-img1.png")) return -1; *w = 2; *h = 2; return 0; }
static const struct tex_metrics M = { fw, fa, fd, fi, 0 };
static struct tex_op ops[20000]; static char pool[400000];
static struct tex_out o;
static int run(const char *s, size_t n) { memset(&o, 0, sizeof o); o.ops = ops; o.cap = 20000; o.pool = pool; o.poolcap = sizeof pool; return tex_typeset(s, (uint32_t)n, 600, 15, &M, &o); }
static int texto(const char *t) { for (int i = 0; i < o.nops; i++) if (ops[i].type == TOP_TEXT && ops[i].n == strlen(t) && !memcmp(pool + ops[i].s, t, ops[i].n)) return i; return -1; }
static void par(struct dc_doc *d, int estilo, const char *s) { struct dc_pos x = dc_fin(d); if (d->p[x.p].n || d->np > 1) x = dc_parte(d, x); dc_inserta(d, x, s, (uint32_t)strlen(s), 0); d->p[x.p].estilo = (uint8_t)estilo; d->p[x.p].alin = DCA_IZQ; }
static void con(struct dc_doc *d, const char *s, int campo, uint32_t v) { struct dc_pos a = dc_fin(d); dc_inserta(d, a, s, (uint32_t)strlen(s), 0); struct dc_pos b = dc_fin(d); if (campo < 0) dc_formato(d, a, b, (uint8_t)v, 1); else dc_pon(d, a, b, campo, v); }
static const uint8_t PNG[] = { 0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x02,0x00,0x00,0x00,0x02,0x08,0x02,0x00,0x00,0x00,0xFD,0xD4,0x9A,
    0x73,0x00,0x00,0x00,0x13,0x49,0x44,0x41,0x54,0x78,0x9C,0x63,0xF8,0xCF,0xC0,0xC0,0xC0,0x00,0x21,0xFE,0xFF,0x67,0x00,0x00,0x1F,0xEF,0x04,0xFC,0x04,0x21,0x2B,0xA4,
    0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82 };
int main(void)
{
    struct dc_doc d; dc_nuevo(&d);
    par(&d, DCE_T1, "Informe"); d.p[0].alin = DCA_CENTRO;
    par(&d, DCE_NORMAL, "Con "); con(&d, "negrita", -1, DCF_B); con(&d, " ", -1, 0); con(&d, "tachado", -1, DCF_S); con(&d, " ", -1, 0); con(&d, "subrayado", -1, DCF_U); con(&d, " x", -1, 0); con(&d, "2", -1, DCF_SUP);
    con(&d, " ", -1, 0); con(&d, "rojo", DCC_COLOR, DC_RGB(0xC00000)); con(&d, " ", -1, 0); con(&d, "mono", DCC_FUENTE, DCL_MONO); con(&d, " ", -1, 0); con(&d, "enlace", DCC_ENL, dc_url_id("https://soma.example/#a", 23));
    con(&d, " # $ % & _ { } ~ ^ \\ < > |", -1, 0);
    par(&d, DCE_T2, "Listas"); par(&d, DCE_VINETA, "uno"); par(&d, DCE_NUMERADA, "dos"); par(&d, DCE_CITA, "cita"); d.p[d.np - 1].alin = DCA_DER;
    par(&d, DCE_NORMAL, "");
    int t = dc_tabla_nueva(&d, d.np - 1, 2, 2, 8000); const char *cel[] = { "a", "b", "c", "d" };
    for (int k = 0; k < 4; k++) { struct dc_pos x = { (uint32_t)t + (uint32_t)k, 0 }; dc_inserta(&d, x, cel[k], 1, 0); }
    dc_tabla_cab(&d, (uint32_t)t, 1);
    d.p[d.np - 1].pf.marcas |= DCM_SALTO;
    { int k = dc_img_nueva(&d, PNG, sizeof PNG, 1134, 1134); dc_inserta_img(&d, dc_fin(&d), k, 0); }
    uint32_t n = 0; uint8_t *b = dc_escribe_latex(&d, "Prueba", "doc", &n);
    CK(b && n > 100, "escribe el LaTeX");
    if (b) {
        int r = run((const char *)b, n);
        CK(r == 0, "tex.c lo maqueta");
        CK(o.errors == 0, "sin ordenes desconocidas (en rojo)");
        if (o.errors) for (int k = 0; k < o.nops; k++) if (ops[k].type == TOP_TEXT && ops[k].rgb == TEX_ERR) printf("  desconocido: %.*s\n", (int)ops[k].n, pool + ops[k].s);
        CK(texto("Informe") >= 0 && texto("negrita") >= 0 && (ops[texto("negrita")].style & TS_BOLD), "titulo y negrita");
        { int i = texto("tachado"); CK(i >= 0 && (ops[i].style & TS_STRIKE), "tachado"); int raya = 0; for (int k = 0; k < o.nops; k++) if (ops[k].type == TOP_RECT && i >= 0 && ops[k].x == ops[i].x && ops[k].y < ops[i].y) raya = 1; CK(raya, "con su raya por encima de la linea base"); }
        { int i = texto("rojo"); CK(i >= 0 && ops[i].rgb == 0xC00000, "color [HTML]"); }
        { int i = texto("mono"); CK(i >= 0 && (ops[i].style & TS_MONO), "mono"); }
        CK(texto("~") >= 0 && texto("^") >= 0 && texto("\\") >= 0 && texto("#") >= 0 && texto("%") >= 0, "los caracteres especiales");
        CK(texto("a") >= 0 && texto("d") >= 0, "la tabla");
        { int img = 0; for (int k = 0; k < o.nops; k++) if (ops[k].type == TOP_IMAGE) img = 1; CK(img, "la imagen"); }
        free(b);
    }
    { const char *s = "\\sout{x} \\textcolor[HTML]{00aa00}{verde} \\textcolor[HTML]{zz}{mal} \\textasciitilde{} \\textasciicircum{}";
      CK(run(s, strlen(s)) == 0 && o.errors == 0, "sueltos: sin errores");
      CK(texto("x") >= 0 && (ops[texto("x")].style & TS_STRIKE), "\\sout");
      CK(texto("verde") >= 0 && ops[texto("verde")].rgb == 0x00AA00, "[HTML] en minusculas");
      CK(texto("mal") >= 0, "[HTML] mal escrito: el color de siempre"); }
    dc_libera(&d);
    printf("test_tex_458: %d comprobaciones, %d fallos\n", checks, fails);
    return fails ? 1 : 0;
}
