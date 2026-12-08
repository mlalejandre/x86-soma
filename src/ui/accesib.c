/* SOMA_601_ACCESIBILIDAD: ver accesib.h */
#include "accesib.h"
#include "fb.h"
#include "fs.h"
#include "mem.h"
#include "console.h"
#include "soma_str.h"
#if defined(__x86_64__)
#include "voz_sys.h"
#endif

#define CONF "/etc/accesibilidad.conf"
void console_teclas_pegajosas(int on);       /* console.c */

static struct acc_conf g_c; static int g_cargada; static uint32_t g_ver = 1;

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static int empieza(const char *a, const char *b) { while (*b) if (*a++ != *b++) return 0; return 1; }
static int num(const char *s) { int v = 0; while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0'); return v; }

static void aplica(void)
{
    fb_acc_pon(g_c.filtro, g_c.lupa);
    console_teclas_pegajosas(g_c.pegajosas);
    g_ver++;
}
void acc_carga(void)
{
    g_cargada = 1;
    uint32_t n = 0; char *b = vfs_read_alloc(CONF, &n);
    if (b) {
        for (char *l = b; *l; ) {
            char *e = l; while (*e && *e != '\n') e++;
            if (empieza(l, "filtro=")) g_c.filtro = num(l + 7);
            else if (empieza(l, "lupa=")) g_c.lupa = num(l + 5);
            else if (empieza(l, "pegajosas=")) g_c.pegajosas = num(l + 10) ? 1 : 0;
            else if (empieza(l, "lector=")) g_c.lector = num(l + 7) ? 1 : 0;
            l = *e ? e + 1 : e;
        }
        kfree(b);
    }
    if (g_c.filtro < 0 || g_c.filtro > 3) g_c.filtro = 0;
    if (g_c.lupa != 0 && (g_c.lupa < 2 || g_c.lupa > 6)) g_c.lupa = 0;
    aplica();
}
void acc_conf_de(struct acc_conf *c) { if (!g_cargada) acc_carga(); *c = g_c; }
uint32_t acc_version(void) { return g_ver; }
int acc_pon(const struct acc_conf *c)
{
    g_c = *c; g_cargada = 1;
    if (g_c.filtro < 0 || g_c.filtro > 3) g_c.filtro = 0;
    if (g_c.lupa != 0 && (g_c.lupa < 2 || g_c.lupa > 6)) g_c.lupa = 0;
    aplica();
    char b[96]; uint32_t p = 0;
    soma_str_put(b, sizeof b, &p, "filtro="); soma_str_put_dec(b, sizeof b, &p, (uint32_t)g_c.filtro);
    soma_str_put(b, sizeof b, &p, "\nlupa="); soma_str_put_dec(b, sizeof b, &p, (uint32_t)g_c.lupa);
    soma_str_put(b, sizeof b, &p, "\npegajosas="); soma_str_put_dec(b, sizeof b, &p, (uint32_t)g_c.pegajosas);
    soma_str_put(b, sizeof b, &p, "\nlector="); soma_str_put_dec(b, sizeof b, &p, (uint32_t)g_c.lector);
    soma_str_put(b, sizeof b, &p, "\n");
    return vfs_write(CONF, b, p) < 0 ? -1 : 0;
}

/* ---------------------------------------------------------------- lector de pantalla */
#define CAP_N 2048
#define CAP_TXT (96u * 1024u)
struct trozo { int32_t x, y; uint32_t off, n; };
static struct trozo *g_tz; static char *g_txt; static uint32_t g_ntz, g_ntxt;
static int32_t g_cx0, g_cy0, g_cx1, g_cy1;
static volatile int g_pide;

static void recoge(int32_t x, int32_t y, const char *s, uint32_t n)
{
    if (x < g_cx0 || x >= g_cx1 || y < g_cy0 || y >= g_cy1 || !n) return;
    uint32_t m = 0; while (m < n && s[m]) m++;
    while (m && (s[m - 1] == ' ')) m--;
    uint32_t i = 0; while (i < m && s[i] == ' ') i++;
    if (i >= m || g_ntz >= CAP_N || g_ntxt + (m - i) + 1 > CAP_TXT) return;
    struct trozo *t = &g_tz[g_ntz++];
    t->x = x; t->y = y; t->off = g_ntxt; t->n = m - i;
    for (uint32_t k = i; k < m; k++) g_txt[g_ntxt++] = s[k];
    g_txt[g_ntxt++] = 0;
}
void acc_lee_pide(void) { g_pide = 1; }
int acc_lee_pendiente(void) { return g_pide; }
void acc_captura_empieza(int32_t x, int32_t y, int32_t w, int32_t h)
{
    if (!g_tz) g_tz = (struct trozo *)kmalloc(CAP_N * sizeof *g_tz);
    if (!g_txt) g_txt = (char *)kmalloc(CAP_TXT);
    if (!g_tz || !g_txt) return;
    g_ntz = g_ntxt = 0; g_cx0 = x; g_cy0 = y; g_cx1 = x + w; g_cy1 = y + h;
    acc_texto_hook = recoge;
}
/* en orden de lectura: de arriba abajo y, en la misma linea (la misma altura con margen), de izquierda a derecha */
static int antes(const struct trozo *a, const struct trozo *b)
{
    int32_t dy = a->y - b->y; if (dy < 0) dy = -dy;
    if (dy > 6) return a->y < b->y;
    return a->x < b->x;
}
static void habla(const char *t)
{
#if defined(__x86_64__)
    (void)voz_lee_pantalla(t);
#else
    (void)t;
#endif
}
void acc_captura_fin(void)
{
    acc_texto_hook = 0;
    if (!g_pide) return;
    g_pide = 0;
    if (!g_tz || !g_txt) return;
    /* columnas: si hay una calle vertical que ningun texto cruza (la barra lateral de Ajustes, un panel), primero se lee lo de la
     * izquierda entero y luego lo de la derecha (si no, saldrian mezcladas linea a linea). El ancho de cada trozo, estimado. */
    int32_t corte = -1;
    for (uint32_t i = 0; i < g_ntz && corte < 0; i++) {
        int32_t c = g_tz[i].x, izq = 0, der = 0, cruza = 0;
        for (uint32_t k = 0; k < g_ntz; k++) {
            int32_t x0 = g_tz[k].x, x1 = x0 + (int32_t)g_tz[k].n * 7;
            if (x0 < c) { izq++; if (x1 > c - 4) cruza = 1; } else der++;
        }
        if (!cruza && izq >= 3 && der >= 3) corte = c;
    }
    for (uint32_t i = 0; i < g_ntz; i++) if (corte >= 0 && g_tz[i].x >= corte) g_tz[i].y += 1 << 24;   /* la derecha, despues */
    for (uint32_t i = 1; i < g_ntz; i++) {                         /* insercion: pocas palabras y casi ordenadas */
        struct trozo v = g_tz[i]; uint32_t j = i;
        while (j > 0 && antes(&v, &g_tz[j - 1])) { g_tz[j] = g_tz[j - 1]; j--; }
        g_tz[j] = v;
    }
    char *o = (char *)kmalloc(CAP_TXT + CAP_N * 2 + 64);
    if (!o) return;
    uint32_t p = 0; int32_t ly = -100000;
    for (uint32_t i = 0; i < g_ntz; i++) {
        const struct trozo *t = &g_tz[i];
        int32_t dy = t->y - ly; if (dy < 0) dy = -dy;
        if (p) o[p++] = dy > 6 ? '\n' : ' ';
        for (uint32_t k = 0; k < t->n; k++) o[p++] = g_txt[t->off + k];
        ly = t->y;
    }
    o[p] = 0;
    (void)vfs_write("/tmp/lector.txt", o, p);
    kprint("[lector] "); kprint(p ? o : "(la ventana no tiene texto)"); kprint("\n");
    habla(p ? o : "La ventana no tiene texto.");
    kfree(o);
}
static char g_titulo[96];
void acc_titulo_activo(const char *t)
{
    if (!t) return;
    uint32_t i = 0; while (t[i] && t[i] == g_titulo[i]) i++;
    if (!t[i] && !g_titulo[i]) return;                              /* la misma */
    for (i = 0; t[i] && i + 1 < sizeof g_titulo; i++) g_titulo[i] = t[i];
    g_titulo[i] = 0;
    if (!g_cargada) acc_carga();
    if (g_c.lector) { kprint("[lector] ventana: "); kprint(g_titulo); kprint("\n"); habla(g_titulo); }
}

/* ---------------------------------------------------------------- orden "accesibilidad" */
static int pal(const char *a, const char *w) { while (*w && *a == *w) { a++; w++; } return !*w && (*a == 0 || *a == ' '); }
static int si_no(const char *a) { while (*a == ' ') a++; return !(pal(a, "off") || pal(a, "no") || pal(a, "0")); }
static const char *const FILTRO[4] = { "normal", "alto contraste", "colores invertidos", "escala de grises" };
int acc_cmd(const char *a, char *out, uint32_t max)
{
    uint32_t p = 0; if (max) out[0] = 0;
    struct acc_conf c; acc_conf_de(&c);
    while (a && *a == ' ') a++;
    int cambia = 1;
    if (!a || !*a || pal(a, "estado")) cambia = 0;
    else if (pal(a, "contraste")) c.filtro = si_no(a + 9) ? 1 : 0;
    else if (pal(a, "invertir")) c.filtro = si_no(a + 8) ? 2 : 0;
    else if (pal(a, "grises")) c.filtro = si_no(a + 6) ? 3 : 0;
    else if (pal(a, "normal")) c.filtro = 0;
    else if (pal(a, "lupa")) { const char *v = a + 4; while (*v == ' ') v++; int z = num(v); c.lupa = (*v >= '0' && *v <= '9') ? (z >= 2 && z <= 6 ? z : 0) : si_no(v) ? 2 : 0; }
    else if (pal(a, "pegajosas")) c.pegajosas = si_no(a + 9);
    else if (pal(a, "lector")) c.lector = si_no(a + 6);
    else if (pal(a, "leer")) { acc_lee_pide(); soma_str_put(out, max, &p, "Leyendo la ventana activa (Control+Alt+L)."); return 1; }
    else {
        soma_str_put(out, max, &p, "Uso: accesibilidad [estado] | contraste on|off | invertir on|off | grises on|off | normal |\n"
                                    "     lupa 2..6|off | pegajosas on|off | lector on|off | leer\n"
                                    "  (tambien en Ajustes > Accesibilidad; Control+Alt+L lee la ventana activa, Esc calla)");
        return 1;
    }
    if (cambia && acc_pon(&c) != 0) soma_str_put(out, max, &p, "(no se pudo guardar; vale hasta reiniciar)\n");
    soma_str_put(out, max, &p, "Accesibilidad:\n  colores: "); soma_str_put(out, max, &p, FILTRO[c.filtro]);
    soma_str_put(out, max, &p, "\n  lupa: "); if (c.lupa) { soma_str_put_dec(out, max, &p, (uint32_t)c.lupa); soma_str_put(out, max, &p, "x"); } else soma_str_put(out, max, &p, "no");
    soma_str_put(out, max, &p, "\n  teclas pegajosas (Ctrl y Mayus de una en una): "); soma_str_put(out, max, &p, c.pegajosas ? "si" : "no");
    soma_str_put(out, max, &p, "\n  lector de pantalla (dice la ventana al cambiar; Control+Alt+L la lee): "); soma_str_put(out, max, &p, c.lector ? "si" : "no");
    (void)sl;
    return 1;
}
