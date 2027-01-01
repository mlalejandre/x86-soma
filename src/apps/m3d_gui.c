/* SOMA_813_MODELADO_3D: ver m3d_gui.h */
#include <stdint.h>
#include <stddef.h>
#include "m3d_gui.h"
#include "rueda.h"   /* SOMA_1304_RUEDA */
#include "m3d.h"
#include "m3d_vista.h"
#include "m3d_ia.h"
#include "fb.h"
#include "web_font.h"
#include "textfield.h"
#include "clipboard.h"
#include "mem.h"
#include "smp.h"
#include "fs.h"
#include "acceso.h"
#include "unidades.h"
#include "selector.h"                     /* SOMA_926_SELECTOR: abrir, guardar y exportar con el cuadro comun */

extern int keyboard_shift_held(void);
extern uint64_t timer_get_uptime_ms(void);

#define K_WIN   0x00131924u
#define K_BAR   0x00192030u
#define K_PANEL 0x00161C28u
#define K_LINE  0x00283142u
#define K_TXT   0x00E5EAF2u
#define K_DIM   0x008592A8u
#define K_SEL   0x00FFA033u
#define K_AZUL  0x0038BDF8u
#define K_OK    0x0034D399u
#define K_ERR   0x00F87171u
#define FILA1   46          /* titulo y archivo */
#define FILA2   42          /* las piezas */
#define PANEL   300         /* la columna de la derecha */
#define BARRA   58          /* la barra de la IA */

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cat(char *d, const char *s, uint32_t max) { uint32_t i = sl(d), j = 0; while (s && s[j] && i + 1 < max) d[i++] = s[j++]; if (max) d[i] = 0; }
static void cpy(char *d, const char *s, uint32_t max) { if (!max) return; d[0] = 0; cat(d, s, max); }
static void num(char *d, uint32_t max, int64_t v) { char t[24]; int n = 0; if (v < 0) { cat(d, "-", max); v = -v; } do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v); char r[24]; for (int i = 0; i < n; i++) r[i] = t[n - 1 - i]; r[n] = 0; cat(d, r, max); }
static int termina(const char *s, const char *e)
{
    uint32_t a = sl(s), b = sl(e); if (b > a) return 0;
    for (uint32_t i = 0; i < b; i++) { char c = s[a - b + i]; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if (c != e[i]) return 0; }
    return 1;
}

/* ================================================================ el estado */
static struct m3d_escena *g_E;
static struct m3d_vista g_V;
static struct m3d_cam g_C;
static int g_init, g_sel = -1, g_modo;
static uint32_t g_ver = 1, g_ever = 1;
static char g_ruta[M3D_RUTA]; static int g_cambiada;
enum { BM_IA = 0, BM_ABRIR, BM_GUARDAR, BM_OBJ, BM_STL };
static int g_barra;
static struct tfield g_tf; static char g_campo[1200];
static struct tfield g_tn; static char g_nom[M3D_NOMBRE];
static int g_foco;                                          /* 1: la barra de abajo; 2: el nombre */
static char g_msg[240]; static uint64_t g_msg_t; static int g_msg_err;
static struct { uint32_t ever; struct m3d_cam c; int sel, modo, w, h, ok; } g_k;
static struct { int activo, movido, modo, pick; int32_t x0, y0, xl, yl; } g_dr;
static int g_vx, g_vy, g_vw, g_vh, g_lx, g_ly, g_lw, g_lh;  /* la vista y la lista (lo ultimo pintado) */
static int g_mx = -1, g_my = -1, g_hover = -1, g_lista_scroll;
static int g_wx, g_wy, g_ww, g_wh;                          /* la ventana (para volver a su recorte) */
static void recorte_ventana(void) { fb_set_clip(g_wx, g_wy, g_ww, g_wh); }
static uint32_t g_ia_seg = 0xFFFFFFFFu;
#define DESH 24
static char *g_desh[DESH]; static int g_ndesh;

enum { A_NADA = 0, A_NUEVO, A_ABRIR, A_GUARDAR, A_OBJ, A_STL, A_ANADE, A_DUPLICA, A_BORRA, A_DESHACE, A_VISTA, A_ENCUADRA, A_ALAMBRE,
       A_LISTA, A_MENOS, A_MAS, A_COLOR, A_APOYA, A_NOMBRE, A_CAMPO, A_HACER, A_CANCELA, A_VISTA3D };
struct hit { int x, y, w, h, a; uint32_t id; };
#define MAXH 160
static struct hit g_hit[MAXH]; static int g_nh;
static void hit(int x, int y, int w, int h, int a, uint32_t id) { if (g_nh < MAXH) { struct hit *t = &g_hit[g_nh++]; t->x = x; t->y = y; t->w = w; t->h = h; t->a = a; t->id = id; } }

static void elige(int i);
static void avisa(const char *m, int err) { cpy(g_msg, m, sizeof g_msg); g_msg_t = timer_get_uptime_ms(); g_msg_err = err; g_ver++; }
static void cambia(void) { g_ever++; g_ver++; g_cambiada = 1; }
static char *lee_archivo(const char *ruta, uint32_t *n) { return vfs_read_alloc(ruta, n); }

/* ================================================================ deshacer (el texto de la escena) */
static char *texto(void)
{
    uint32_t cap = 4096u + (uint32_t)g_E->n * (M3D_RUTA + 200u);
    char *b = (char *)kmalloc(cap);
    if (b && m3d_escribe(g_E, b, cap) < 0) { kfree(b); b = 0; }
    return b;
}
static void apunta(void)
{
    char *t = texto(); if (!t) return;
    if (g_ndesh == DESH) { kfree(g_desh[0]); for (int i = 1; i < DESH; i++) g_desh[i - 1] = g_desh[i]; g_ndesh--; }
    g_desh[g_ndesh++] = t;
}
static void pon_texto(const char *t)
{
    m3d_vacia(g_E);
    struct m3d_lectura L; (void)m3d_lee(g_E, t, sl(t), &L);
    (void)m3d_carga_mallas(g_E, lee_archivo);
}
static void deshace(void)
{
    if (!g_ndesh) { avisa("No hay nada que deshacer.", 0); return; }
    char *t = g_desh[--g_ndesh];
    pon_texto(t); kfree(t);
    elige(g_sel < g_E->n ? g_sel : g_E->n - 1);
    cambia(); avisa("Deshecho.", 0);
}
static void olvida_deshacer(void) { while (g_ndesh) kfree(g_desh[--g_ndesh]); }

/* ================================================================ archivos */
static void carpeta(char *o, uint32_t cap)
{
    char d[160]; d[0] = 0; (void)acceso_carpeta(ACC_PROYECTOS, d, sizeof d); if (!d[0]) cpy(d, "/usuario", sizeof d);
    char s[200]; cpy(s, d, sizeof s); cat(s, "/Modelos 3D", sizeof s);
    if (unid_ruta(s, 0) >= 0) { uint64_t t = 0; int es = 0; if (unid_tam(s, &t, &es) == 0 ? es : unid_mkdir(s, 0) == 0) { cpy(o, s, cap); return; } }
    cpy(o, d, cap);
}
static void ruta_def(char *r, uint32_t cap, const char *ext)
{
    if (g_ruta[0]) { cpy(r, g_ruta, cap); int k = (int)sl(r); while (k > 0 && r[k - 1] != '.' && r[k - 1] != '/') k--; if (k > 0 && r[k - 1] == '.') r[k - 1] = 0; }
    else {
        carpeta(r, cap); cat(r, "/", cap);
        char t[M3D_TITULO]; int j = 0;
        for (const char *z = g_E->titulo; *z && j < M3D_TITULO - 1; z++) { char c = *z; t[j++] = (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') ? ' ' : c; }
        t[j] = 0; cat(r, j ? t : "Modelo", cap);
    }
    cat(r, ext, cap);
}
static int guarda(const char *ruta)
{
    char *t = texto(); char m[300];
    int r = t ? vfs_write(ruta, t, sl(t)) : -1;
    if (t) kfree(t);
    if (r < 0) { cpy(m, "No se pudo guardar en ", sizeof m); cat(m, ruta, sizeof m); avisa(m, 1); return -1; }
    cpy(g_ruta, ruta, sizeof g_ruta); g_cambiada = 0; g_ver++;
    cpy(m, "Guardado en ", sizeof m); cat(m, ruta, sizeof m); avisa(m, 0);
    return 0;
}
static int exporta(const char *ruta, int stl)
{
    uint32_t cap = m3d_cap_obj(g_E); char *b = (char *)kmalloc(cap); char m[300];
    if (!b) { avisa("Sin memoria para exportar.", 1); return -1; }
    int r = -1;
    if (stl) { int n = m3d_a_stl(g_E, b, cap); r = n > 0 && vfs_write(ruta, b, (uint32_t)n) >= 0 ? 0 : -1; }
    else {
        char mtl[M3D_RUTA], base[80]; cpy(mtl, ruta, sizeof mtl); int k = (int)sl(mtl); while (k > 0 && mtl[k - 1] != '.' && mtl[k - 1] != '/') k--;
        if (k > 0 && mtl[k - 1] == '.') mtl[k - 1] = 0;
        cat(mtl, ".mtl", sizeof mtl);
        const char *f = mtl; for (const char *z = mtl; *z; z++) if (*z == '/') f = z + 1;
        cpy(base, f, sizeof base);
        int n = m3d_a_obj(g_E, base, b, cap);
        r = n > 0 && vfs_write(ruta, b, (uint32_t)n) >= 0 ? 0 : -1;
        if (!r) { n = m3d_a_mtl(g_E, b, cap); if (n <= 0 || vfs_write(mtl, b, (uint32_t)n) < 0) r = -1; }
    }
    kfree(b);
    if (r) { cpy(m, "No se pudo exportar a ", sizeof m); cat(m, ruta, sizeof m); avisa(m, 1); return -1; }
    cpy(m, stl ? "Exportado (STL, en mm) a " : "Exportado (OBJ y su MTL, para Blender) a ", sizeof m); cat(m, ruta, sizeof m); avisa(m, 0);
    return 0;
}
static int abre_archivo(const char *ruta)
{
    char m[300];
    if (termina(ruta, ".obj") || termina(ruta, ".stl")) {
        uint32_t n = 0; char *d = vfs_read_alloc(ruta, &n);
        if (!d) { cpy(m, "No encuentro ", sizeof m); cat(m, ruta, sizeof m); avisa(m, 1); return -1; }
        int32_t c[3], s[3]; char por[80];
        struct m3d_malla *ml = m3d_malla_de(d, n, c, s, por, sizeof por);
        kfree(d);
        if (!ml) { cpy(m, "No puedo importar ", sizeof m); cat(m, ruta, sizeof m); cat(m, ": ", sizeof m); cat(m, por, sizeof m); avisa(m, 1); return -1; }
        apunta();
        cpy(ml->archivo, ruta, sizeof ml->archivo); ml->usos = 1;
        if (g_E->n >= M3D_MAX_OBJ) { m3d_malla_suelta(ml); avisa("No caben m\303\241s piezas.", 1); return -1; }
        struct m3d_obj *o = &g_E->o[g_E->n];
        __builtin_memset(o, 0, sizeof *o);
        o->tipo = M3D_MALLA; o->malla = ml; o->color = 0xB8C0CC;
        for (int e = 0; e < 3; e++) o->tam[e] = s[e];
        o->pos[0] = g_C.centro[0]; o->pos[1] = g_C.centro[1]; o->pos[2] = s[2] / 2;
        char nb[M3D_NOMBRE]; const char *f = ruta; for (const char *z = ruta; *z; z++) if (*z == '/') f = z + 1;
        int j = 0; for (; f[j] && f[j] != '.' && j < M3D_NOMBRE - 1; j++) nb[j] = f[j] == ' ' ? '_' : f[j];
        nb[j] = 0;
        m3d_nombre_libre(g_E, j ? nb : "malla", o->nombre, sizeof o->nombre);
        g_E->n++; elige(g_E->n - 1);
        if (g_E->n == 1) m3d_cam_encuadra(&g_C, g_E);
        cambia();
        cpy(m, "Importado ", sizeof m); cat(m, ruta, sizeof m); cat(m, " (", sizeof m); num(m, sizeof m, ml->ntri); cat(m, " tri\303\241ngulos).", sizeof m); avisa(m, 0);
        return 0;
    }
    uint32_t n = 0; char *d = vfs_read_alloc(ruta, &n);
    if (!d) { cpy(m, "No encuentro ", sizeof m); cat(m, ruta, sizeof m); avisa(m, 1); return -1; }
    struct m3d_escena *N = m3d_nueva();
    if (!N) { kfree(d); avisa("Sin memoria.", 1); return -1; }
    struct m3d_lectura L; int r = m3d_lee(N, d, n, &L);
    kfree(d);
    if (r || !N->n) { m3d_libera(N); cpy(m, "No entiendo ", sizeof m); cat(m, ruta, sizeof m); cat(m, " (Modelado 3D abre .s3d, .obj y .stl).", sizeof m); avisa(m, 1); return -1; }
    int malas = m3d_carga_mallas(N, lee_archivo);
    olvida_deshacer();
    m3d_copia(g_E, N); m3d_libera(N);
    cpy(g_ruta, termina(ruta, ".s3d") ? ruta : "", sizeof g_ruta);
    elige(-1); m3d_cam_encuadra(&g_C, g_E);
    g_ever++; g_ver++; g_cambiada = 0;
    cpy(m, "Abierto ", sizeof m); cat(m, ruta, sizeof m);
    if (L.malas) { cat(m, " (", sizeof m); num(m, sizeof m, L.malas); cat(m, L.malas == 1 ? " l\303\255nea no se entiende)" : " l\303\255neas no se entienden)", sizeof m); }
    if (malas) { cat(m, " (", sizeof m); num(m, sizeof m, malas); cat(m, malas == 1 ? " malla no se pudo leer)" : " mallas no se pudieron leer)", sizeof m); }
    avisa(m, L.malas || malas);
    return 0;
}

/* ================================================================ lo que se hace */
void m3d_gui_init(void)
{
    m3d_reparte = smp_parallel;                                        /* SOMA_1626_MODELADO_RAPIDO: la vista, en varios nucleos */
    if (g_init) return;
    g_E = m3d_nueva();
    if (!g_E) return;
    g_init = 1;
    m3d_cam_inicial(&g_C);
    tf_init(&g_tf, g_campo, sizeof g_campo, 0);
    tf_init(&g_tn, g_nom, sizeof g_nom, 0);
    m3d_ia_lector = lee_archivo;
}
static void elige(int i)
{
    g_sel = i >= 0 && i < g_E->n ? i : -1;
    if (g_sel >= 0) tf_set(&g_tn, g_E->o[g_sel].nombre); else tf_set(&g_tn, "");
    if (g_foco == 2) g_foco = 0;
    g_ver++;
}
int m3d_gui_aplica(const char *lineas)
{
    m3d_gui_init(); if (!g_init) return -1;
    apunta();
    int n0 = g_E->n;
    struct m3d_lectura L; (void)m3d_lee(g_E, lineas, sl(lineas), &L);
    (void)m3d_carga_mallas(g_E, lee_archivo);
    char m[240]; m[0] = 0;
    if (L.objetos || L.cambios || L.borrados) {
        if (g_E->n > n0) elige(g_E->n - 1); else if (g_sel >= g_E->n) elige(g_E->n - 1);
        if (L.objetos) { num(m, sizeof m, L.objetos); cat(m, L.objetos == 1 ? " pieza nueva" : " piezas nuevas", sizeof m); }
        if (L.cambios) { if (m[0]) cat(m, ", ", sizeof m); num(m, sizeof m, L.cambios); cat(m, L.cambios == 1 ? " cambiada" : " cambiadas", sizeof m); }
        if (L.borrados) { if (m[0]) cat(m, ", ", sizeof m); num(m, sizeof m, L.borrados); cat(m, L.borrados == 1 ? " borrada" : " borradas", sizeof m); }
        cat(m, ".", sizeof m);
        if (n0 == 0) m3d_cam_encuadra(&g_C, g_E);
        cambia();
    } else if (g_ndesh) kfree(g_desh[--g_ndesh]);           /* nada cambio: no se apunta */
    if (L.malas) { if (m[0]) cat(m, " ", sizeof m); cat(m, L.mala_por[0], sizeof m); cat(m, ".", sizeof m); }
    avisa(m[0] ? m : "Nada que hacer.", L.malas != 0);
    return L.malas;
}
int m3d_gui_texto(char *out, uint32_t cap) { m3d_gui_init(); return g_init ? m3d_escribe(g_E, out, cap) : -1; }
static int es_linea_directa(const char *t)                     /* empieza por un tipo, una pieza que existe, borra o titulo */
{
    char w[40]; uint32_t k = 0; while (*t == ' ') t++;
    while (t[k] && t[k] != ' ' && t[k] != '\n' && k + 1 < sizeof w) { w[k] = t[k]; k++; }
    w[k] = 0;
    if (!k) return 0;
    for (uint32_t i = 0; i < k; i++) if (w[i] == '=') return 0;
    if (m3d_tipo_de(w) >= 0) return t[k] == ' ' || !t[k];
    if (m3d_busca(g_E, w) >= 0) { const char *r = t + k; while (*r == ' ') r++; for (; *r; r++) if (*r == '=') return 1; return 0; }
    static const char *const P[] = { "borra", "titulo", 0 };
    for (int i = 0; P[i]; i++) { const char *a = P[i], *b = w; while (*a && *a == *b) { a++; b++; } if (!*a && !*b) return 1; }
    return 0;
}
static void hacer(void)
{
    char t[1200]; cpy(t, g_campo, sizeof t);
    uint32_t a = 0; while (t[a] == ' ') a++;
    if (!t[a]) { avisa(g_barra == BM_IA ? "Escribe lo que quieres construir o cambiar." : "Escribe la ruta.", 0); return; }
    if (g_barra == BM_ABRIR) { if (abre_archivo(t + a) == 0) { tf_set(&g_tf, ""); g_barra = BM_IA; g_foco = 0; } return; }
    if (g_barra == BM_GUARDAR) { if (guarda(t + a) == 0) { tf_set(&g_tf, ""); g_barra = BM_IA; g_foco = 0; } return; }
    if (g_barra == BM_OBJ || g_barra == BM_STL) { if (exporta(t + a, g_barra == BM_STL) == 0) { tf_set(&g_tf, ""); g_barra = BM_IA; g_foco = 0; } return; }
    if (es_linea_directa(t + a)) { (void)m3d_gui_aplica(t + a); tf_set(&g_tf, ""); return; }
    if (m3d_ia_estado() == M3D_IA_PENSANDO) { avisa("La IA ya est\303\241 con otra petici\303\263n: espera a que termine.", 0); return; }
    char *act = g_E->n ? texto() : 0;
    int r = m3d_ia_pide(t + a, act);
    if (act) kfree(act);
    if (r) { avisa("No se pudo pedir a la IA (sin memoria).", 1); return; }
    tf_set(&g_tf, ""); g_foco = 0; g_ia_seg = 0xFFFFFFFFu;
    avisa("Se lo he pedido a la IA. Puedes seguir mirando la escena mientras.", 0);
}
/* SOMA_926_SELECTOR: Abrir, Guardar como y Exportar OBJ/STL van con el cuadro comun (antes, la barra de abajo con la ruta) */
static struct selector g_selec; static int g_sel_para;
static uint32_t sel_ver930(void) { return selector_activo(&g_selec) ? selector_gen() * 31u + 1u : 0u; }   /* SOMA_930 */
static void sel_abre_m3d(int m)
{
    char r[SEL_RUTA_MAX];
    g_sel_para = m;
    if (m == BM_ABRIR) { carpeta(r, sizeof r); selector_abre(&g_selec, SEL_ABRIR, "Abrir un modelo 3D", r, 0, "s3d,obj,stl"); g_ver++; return; }
    const char *ext = m == BM_OBJ ? ".obj" : m == BM_STL ? ".stl" : ".s3d";
    ruta_def(r, sizeof r, ext);
    char nb[SEL_NOMBRE_MAX]; const char *b = r; for (const char *q = r; *q; q++) if (*q == '/') b = q + 1;
    cpy(nb, b, sizeof nb); sel_sube(r);
    selector_abre(&g_selec, SEL_GUARDAR, m == BM_GUARDAR ? "Guardar el modelo como" : m == BM_OBJ ? "Exportar en OBJ" : "Exportar en STL", r, nb, ext + 1);
    g_ver++;
}
static int sel_fin_m3d(int res)
{
    if (res != SEL_LISTO) return 1;
    char v[SEL_RUTA_MAX]; cpy(v, selector_ruta(&g_selec), sizeof v);
    if (g_sel_para == BM_ABRIR) (void)abre_archivo(v);
    else if (g_sel_para == BM_GUARDAR) (void)guarda(v);
    else (void)exporta(v, g_sel_para == BM_STL);
    g_ver++;
    return 1;
}
static void barra_modo(int m)
{
    if (m == BM_ABRIR || m == BM_GUARDAR || m == BM_OBJ || m == BM_STL) { sel_abre_m3d(m); return; }   /* SOMA_926_SELECTOR */
    g_barra = m; g_foco = 1;
    char r[M3D_RUTA];
    if (m == BM_ABRIR) { carpeta(r, sizeof r); cat(r, "/", sizeof r); tf_set(&g_tf, r); }
    else if (m == BM_GUARDAR) { ruta_def(r, sizeof r, ".s3d"); tf_set(&g_tf, r); }
    else if (m == BM_OBJ) { ruta_def(r, sizeof r, ".obj"); tf_set(&g_tf, r); }
    else if (m == BM_STL) { ruta_def(r, sizeof r, ".stl"); tf_set(&g_tf, r); }
    else tf_set(&g_tf, "");
    g_ver++;
}
static void vista(int v)
{
    static const int G[4] = { 0, 90, 0, -35 }, A[4] = { 0, 0, 89, 25 };
    if (v < 0 || v > 3) return;
    g_C.giro = G[v]; g_C.altura = A[v]; g_ver++;
}
static void paso(int prop, int eje, int signo)
{
    if (g_sel < 0) return;
    struct m3d_obj *o = &g_E->o[g_sel];
    int fino = keyboard_shift_held();
    apunta();
    if (prop == 0) o->pos[eje] += signo * (fino ? 10 : 100);
    else if (prop == 1) { int g = o->rot[eje] + signo * (fino ? 1 : 15); g %= 360; if (g > 180) g -= 360; if (g < -180) g += 360; o->rot[eje] = (int16_t)g; }
    else {
        int32_t v = o->tam[eje] + signo * (fino ? 10 : 100);
        int32_t mn = (o->tipo == M3D_PLANO && eje == 2) ? 0 : 10;
        if (v < mn) v = mn;
        if (v > M3D_TAM_MAX) v = M3D_TAM_MAX;
        if (eje == 2 && o->tipo != M3D_MALLA && !o->flota && o->pos[2] == o->tam[2] / 2) o->pos[2] = v / 2;   /* si estaba en el suelo, sigue en el suelo */
        o->tam[eje] = v;
    }
    cambia();
}
static void accion(int a, uint32_t id)
{
    switch (a) {
    case A_NUEVO:
        if (g_E->n) apunta();
        m3d_vacia(g_E); g_ruta[0] = 0; elige(-1); m3d_cam_inicial(&g_C); g_ever++; g_ver++; g_cambiada = 0;
        avisa("Escena nueva. A\303\261ade piezas o p\303\255dele a la IA lo que quieras construir.", 0); break;
    case A_ABRIR: barra_modo(BM_ABRIR); break;
    case A_GUARDAR: if (g_ruta[0]) (void)guarda(g_ruta); else barra_modo(BM_GUARDAR); break;
    case A_OBJ: barra_modo(BM_OBJ); break;
    case A_STL: barra_modo(BM_STL); break;
    case A_ANADE: { apunta(); int i = m3d_anade(g_E, (int)id, g_C.centro[0], g_C.centro[1]); if (i < 0) { avisa("No caben m\303\241s piezas.", 1); if (g_ndesh) kfree(g_desh[--g_ndesh]); break; } elige(i); cambia(); break; }
    case A_DUPLICA: if (g_sel >= 0) { apunta(); int i = m3d_duplica(g_E, g_sel); if (i >= 0) { elige(i); cambia(); } } else avisa("Elige primero una pieza.", 0); break;
    case A_BORRA: if (g_sel >= 0) { apunta(); m3d_quita(g_E, g_sel); elige(g_sel < g_E->n ? g_sel : g_E->n - 1); cambia(); } else avisa("Elige primero una pieza.", 0); break;
    case A_DESHACE: deshace(); break;
    case A_VISTA: vista((int)id); break;
    case A_ENCUADRA: m3d_cam_encuadra(&g_C, g_E); g_ver++; break;
    case A_ALAMBRE: g_modo = !g_modo; g_ver++; break;
    case A_LISTA: elige((int)id); break;
    case A_MENOS: paso((int)id / 3, (int)id % 3, -1); break;
    case A_MAS: paso((int)id / 3, (int)id % 3, 1); break;
    case A_COLOR: if (g_sel >= 0) { apunta(); g_E->o[g_sel].color = id; cambia(); } break;
    case A_APOYA: if (g_sel >= 0) { int32_t mn[3], mx[3]; m3d_caja(&g_E->o[g_sel], mn, mx); if (mn[2]) { apunta(); g_E->o[g_sel].pos[2] -= mn[2]; g_E->o[g_sel].flota = 0; cambia(); } } break;
    case A_HACER: hacer(); break;
    case A_CANCELA: g_barra = BM_IA; tf_set(&g_tf, ""); g_foco = 0; g_ver++; break;
    }
    g_ver++;
}
static void renombra(void)
{
    if (g_sel < 0) return;
    char n[M3D_NOMBRE]; uint32_t k = 0;
    for (const char *z = g_nom; *z && k + 1 < sizeof n; z++) n[k++] = (*z == ' ' || *z == '=' || *z == '"') ? '_' : *z;
    n[k] = 0;
    if (!k || m3d_busca(g_E, n) == g_sel) { tf_set(&g_tn, g_E->o[g_sel].nombre); return; }
    if (m3d_busca(g_E, n) >= 0) { avisa("Ya hay una pieza con ese nombre.", 1); tf_set(&g_tn, g_E->o[g_sel].nombre); return; }
    apunta(); cpy(g_E->o[g_sel].nombre, n, sizeof g_E->o[g_sel].nombre); cambia();
}

/* ================================================================ dibujar */
static int tw(const char *s, int px, int fl) { return wf_width(s, sl(s), px, fl); }
static void tx(int x, int top, int h, const char *s, int px, uint32_t col, int fl)
{
    int n = (int)sl(s); if (!n) return;
    int p = wf_ui_px(px); wf_draw(x, top + (h + (p * 72) / 100) / 2, s, (uint32_t)n, px, col, fl, 255);
}
static void txc(int x, int top, int w, int h, const char *s, int px, uint32_t col, int fl)
{
    char b[300]; cpy(b, s, sizeof b);
    if (tw(b, px, fl) > w) {
        uint32_t k = sl(b);
        while (k > 0 && tw(b, px, fl) + tw("\342\200\246", px, fl) > w) { k--; while (k > 0 && ((uint8_t)b[k] & 0xC0) == 0x80) k--; b[k] = 0; }
        cat(b, "\342\200\246", sizeof b);
    }
    tx(x, top, h, b, px, col, fl);
}
static void cm_txt(int32_t mm, char *o, uint32_t cap)            /* en el panel, al centimetro (el archivo guarda el milimetro) */
{
    int32_t c = mm >= 0 ? (mm + 5) / 10 * 10 : -((-mm + 5) / 10 * 10);
    m3d_mm_txt(c, o, cap);
}
static int sobre(int x, int y, int w, int h) { return g_mx >= x && g_mx < x + w && g_my >= y && g_my < y + h; }
static int boton(int x, int y, int h, const char *t, int a, uint32_t id, int activo)
{
    int w = tw(t, 12, 0) + 22;
    uint32_t f = activo ? 0xFF2B4466u : sobre(x, y, w, h) ? 0xFF26304Au : 0xFF1C2435u;
    fb_fill_rrect_aa(x, y, w, h, 8, f);
    fb_stroke_rrect_aa(x, y, w, h, 8, activo ? 0xFF3E6AA0u : 0xFF2A3446u);
    tx(x + 11, y, h, t, 12, activo ? 0x00FFFFFFu : K_TXT, 0);
    hit(x, y, w, h, a, id);
    return w;
}
static void pastilla(int x, int y, int w, int h, const char *t, int a, uint32_t id, int activo)   /* sobre la vista */
{
    fb_fill_rrect_aa(x, y, w, h, h / 2, activo ? 0xE02B4466u : sobre(x, y, w, h) ? 0xE0333E55u : 0xB81A2130u);
    tx(x + (w - tw(t, 11, 0)) / 2, y, h, t, 11, K_TXT, 0);
    hit(x, y, w, h, a, id);
}
static void dibuja_vista(int x, int y, int w, int h)
{
    g_vx = x; g_vy = y; g_vw = w; g_vh = h;
    if (w < 16 || h < 16) return;
    if (m3d_vista_tam(&g_V, w, h)) { fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, 0x00161B25u); tx(x + 16, y + 16, 24, "Sin memoria para la vista 3D.", 13, K_ERR, 0); return; }
    int cam_igual = g_k.c.giro == g_C.giro && g_k.c.altura == g_C.altura && g_k.c.dist == g_C.dist &&
                    g_k.c.centro[0] == g_C.centro[0] && g_k.c.centro[1] == g_C.centro[1] && g_k.c.centro[2] == g_C.centro[2];
    if (!g_k.ok || g_k.ever != g_ever || !cam_igual || g_k.sel != g_sel || g_k.modo != g_modo || g_k.w != w || g_k.h != h) {
        m3d_vista_pinta(&g_V, g_E, &g_C, g_sel, g_modo);
        g_k.ok = 1; g_k.ever = g_ever; g_k.c = g_C; g_k.sel = g_sel; g_k.modo = g_modo; g_k.w = w; g_k.h = h;
    }
    fb_blit(x, y, g_V.px, w, h, w);
    fb_set_clip(x, y, w, h);
    /* las vistas, arriba a la izquierda */
    {   static const char *const L[4] = { "Frente", "Lado", "Arriba", "Perspectiva" };
        int bx = x + 10, by = y + 10;
        for (int i = 0; i < 4; i++) { int bw = tw(L[i], 11, 0) + 20; int act = (i == 0 && g_C.giro == 0 && g_C.altura == 0) || (i == 1 && g_C.giro == 90 && g_C.altura == 0) || (i == 2 && g_C.altura == 89);
            pastilla(bx, by, bw, 24, L[i], A_VISTA, (uint32_t)i, act); bx += bw + 6; }
        bx += 8;
        int bw = tw("Encuadrar", 11, 0) + 20; pastilla(bx, by, bw, 24, "Encuadrar", A_ENCUADRA, 0, 0); bx += bw + 6;
        const char *m = g_modo ? "S\303\263lido" : "Alambre"; bw = tw(m, 11, 0) + 20; pastilla(bx, by, bw, 24, m, A_ALAMBRE, 0, 0); }
    /* abajo: lo que hay, o como empezar */
    if (!g_E->n) {
        const char *a = "La escena est\303\241 vac\303\255a";
        const char *b = "A\303\261ade piezas con la barra de arriba o p\303\255dele a la IA, abajo, lo que quieras construir";
        tx(x + (w - tw(a, 18, WF_BOLD)) / 2, y + h / 2 - 34, 30, a, 18, K_TXT, WF_BOLD);
        int bw = tw(b, 13, 0); tx(x + (w - bw) / 2 > x + 8 ? x + (w - bw) / 2 : x + 8, y + h / 2, 24, b, 13, K_DIM, 0);
    }
    char i[200]; i[0] = 0;
    num(i, sizeof i, g_E->n); cat(i, g_E->n == 1 ? " pieza  \302\267  " : " piezas  \302\267  ", sizeof i); num(i, sizeof i, g_V.tris); cat(i, " tri\303\241ngulos", sizeof i);
    if (g_msg[0] && timer_get_uptime_ms() - g_msg_t < 7000) {
        fb_fill_rrect_aa(x + 8, y + h - 34, w - 16 < 900 ? w - 16 : 900, 26, 8, 0xC8111722u);
        txc(x + 18, y + h - 34, (w - 16 < 900 ? w - 16 : 900) - 20, 26, g_msg, 12, g_msg_err ? K_ERR : K_OK, 0);
    } else {
        tx(x + 12, y + h - 30, 22, i, 11, K_DIM, 0);
        const char *ay = "Arrastra: girar  \302\267  May\303\272s+arrastra: desplazar  \302\267  rueda: acercar  \302\267  arrastra la pieza elegida: moverla (con May\303\272s, subirla)";
        if (w > tw(ay, 11, 0) + tw(i, 11, 0) + 60) tx(x + w - tw(ay, 11, 0) - 12, y + h - 30, 22, ay, 11, 0x00667388u, 0);
    }
    recorte_ventana();
    hit(x, y, w, h, A_VISTA3D, 0);
}
static void celda(int x, int y, int w, const char *eje, const char *val, int prop, int e)
{
    fb_fill_rrect_aa(x, y, w, 26, 7, 0xFF1C2435u);
    tx(x + 6, y, 26, eje, 10, prop == 0 ? (e == 0 ? 0x00E0605Cu : e == 1 ? 0x007BC05Eu : 0x005B8FE0u) : K_DIM, WF_BOLD);
    int bw = 18;
    int mx_ = x + 16, px_ = x + w - bw - 2;
    fb_fill_rrect_aa(mx_, y + 4, bw, 18, 5, sobre(mx_, y + 4, bw, 18) ? 0xFF33405Au : 0xFF242E42u); tx(mx_ + 6, y + 4, 18, "-", 12, K_TXT, 0);
    fb_fill_rrect_aa(px_, y + 4, bw, 18, 5, sobre(px_, y + 4, bw, 18) ? 0xFF33405Au : 0xFF242E42u); tx(px_ + 5, y + 4, 18, "+", 12, K_TXT, 0);
    hit(mx_, y + 4, bw, 18, A_MENOS, (uint32_t)(prop * 3 + e)); hit(px_, y + 4, bw, 18, A_MAS, (uint32_t)(prop * 3 + e));
    int vw = px_ - (mx_ + bw); txc(mx_ + bw + (vw - tw(val, 11, 0)) / 2 > mx_ + bw ? mx_ + bw + (vw - tw(val, 11, 0)) / 2 : mx_ + bw, y, vw, 26, val, 11, K_TXT, 0);
}
static const uint32_t PALETA[16] = { 0xE53935, 0xFB8C00, 0xFDD835, 0x43A047, 0x26A69A, 0x81D4FA, 0x1E88E5, 0x8E24AA,
                                     0xEC407A, 0xF2F2F2, 0x9E9E9E, 0x262626, 0xA0703C, 0x795548, 0xD4AF37, 0x8C949C };
static void dibuja_panel(int x, int y, int w, int h)
{
    fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, K_PANEL);
    fb_fill_rect((uint32_t)x, (uint32_t)y, 1, (uint32_t)h, K_LINE);
    int cx = x + 14, cw = w - 28, yy = y + 10;
    char t[80]; t[0] = 0; cat(t, "Piezas", sizeof t);
    tx(cx, yy, 24, t, 14, K_TXT, WF_BOLD);
    { char n[16]; n[0] = 0; num(n, sizeof n, g_E->n); tx(cx + tw(t, 14, WF_BOLD) + 8, yy + 1, 24, n, 12, K_DIM, 0); }
    yy += 30;
    int prop_h = 330;
    int lh = h - (yy - y) - prop_h; if (lh < 60) lh = 60;
    int fila = 26, n = g_E->n;
    if (g_lista_scroll > n * fila - lh) g_lista_scroll = n * fila - lh;
    if (g_lista_scroll < 0) g_lista_scroll = 0;
    g_lx = cx; g_ly = yy; g_lw = cw; g_lh = lh;
    fb_fill_rrect_aa(cx, yy, cw, lh, 9, 0xFF111722u);
    fb_set_clip(cx, yy, cw, lh);
    if (!n) tx(cx + 12, yy + 6, 24, "Todav\303\255a ninguna", 12, K_DIM, 0);
    for (int i = 0; i < n; i++) {
        int ry = yy + 4 + i * fila - g_lista_scroll; if (ry + fila < yy || ry > yy + lh) continue;
        const struct m3d_obj *o = &g_E->o[i];
        if (i == g_sel) fb_fill_rrect_aa(cx + 4, ry, cw - 8, fila - 2, 6, 0xFF2B4466u);
        else if (sobre(cx + 4, ry, cw - 8, fila - 2)) fb_fill_rrect_aa(cx + 4, ry, cw - 8, fila - 2, 6, 0xFF1C2435u);
        fb_fill_rrect_aa(cx + 12, ry + 7, 10, 10, 3, 0xFF000000u | o->color);
        txc(cx + 30, ry, cw - 110, fila - 2, o->nombre, 12, i == g_sel ? 0x00FFFFFFu : K_TXT, 0);
        const char *tn = m3d_tipo_nombre(o->tipo); if (o->tipo == M3D_PIRAMIDE) tn = "pir\303\241mide";
        tx(cx + cw - 12 - tw(tn, 10, 0), ry, fila - 2, tn, 10, K_DIM, 0);
        hit(cx + 4, ry, cw - 8, fila - 2, A_LISTA, (uint32_t)i);
    }
    recorte_ventana();
    yy += lh + 12;
    /* la pieza elegida */
    if (g_sel < 0 || g_sel >= g_E->n) {
        tx(cx, yy, 24, "Propiedades", 14, K_TXT, WF_BOLD);
        txc(cx, yy + 30, cw, 22, "Elige una pieza en la vista o en la lista.", 12, K_DIM, 0);
        return;
    }
    struct m3d_obj *o = &g_E->o[g_sel];
    tf_render(&g_tn, cx, yy, cw, 30, g_foco == 2, "Nombre", K_TXT); hit(cx, yy, cw, 30, A_NOMBRE, 0);
    yy += 38;
    static const char *const P[3] = { "Posici\303\263n (m)", "Giro (grados)", "Medidas (m)" };
    static const char *const EJ[3] = { "X", "Y", "Z" };
    int ccw = (cw - 8) / 3;
    for (int pr = 0; pr < 3; pr++) {
        tx(cx, yy, 18, P[pr], 11, K_DIM, 0); yy += 20;
        for (int e = 0; e < 3; e++) {
            char v[24]; v[0] = 0;
            if (pr == 0) cm_txt(o->pos[e], v, sizeof v);
            else if (pr == 1) { num(v, sizeof v, o->rot[e]); cat(v, "\302\260", sizeof v); }
            else cm_txt(o->tam[e], v, sizeof v);
            celda(cx + e * (ccw + 4), yy, ccw, EJ[e], v, pr, e);
        }
        yy += 32;
    }
    tx(cx, yy, 18, "Color", 11, K_DIM, 0); yy += 20;
    {   int sw = (cw - 7 * 4) / 8; if (sw > 26) sw = 26;
        for (int k = 0; k < 16; k++) {
            int sx = cx + (k % 8) * (sw + 4), sy = yy + (k / 8) * (sw + 4);
            fb_fill_rrect_aa(sx, sy, sw, sw, 6, 0xFF000000u | PALETA[k]);
            if ((o->color & 0xFFFFFFu) == PALETA[k]) fb_stroke_rrect_aa(sx - 1, sy - 1, sw + 2, sw + 2, 7, 0xFFFFA033u);
            hit(sx, sy, sw, sw, A_COLOR, PALETA[k]);
        }
        yy += 2 * (sw + 4) + 6; }
    {   int bx = cx;
        bx += boton(bx, yy, 28, "Al suelo", A_APOYA, 0, 0) + 6;
        bx += boton(bx, yy, 28, "Duplicar", A_DUPLICA, 0, 0) + 6;
        (void)boton(bx, yy, 28, "Borrar", A_BORRA, 0, 0); }
}
static void dibuja_barra(int x, int y, int w, int h)
{
    fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, K_BAR);
    fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, 1, K_LINE);
    int cx = x + 14, by = y + (h - 34) / 2;
    static const char *const MODO[5] = { "IA", "Abrir", "Guardar como", "Exportar OBJ", "Exportar STL" };
    const char *mo = MODO[g_barra];
    int mw = tw(mo, 12, WF_BOLD) + 24;
    fb_fill_rrect_aa(cx, by, mw, 34, 9, g_barra == BM_IA ? 0xFF2B2050u : 0xFF243049u);
    tx(cx + 12, by, 34, mo, 12, g_barra == BM_IA ? 0x00C4B5FDu : K_TXT, WF_BOLD);
    if (g_barra != BM_IA) hit(cx, by, mw, 34, A_CANCELA, 0);
    int fx = cx + mw + 8;
    const char *bt = g_barra == BM_IA ? "Hacer" : g_barra == BM_ABRIR ? "Abrir" : g_barra == BM_GUARDAR ? "Guardar" : "Exportar";
    int bw = tw(bt, 13, WF_BOLD) + 32, fw = x + w - 14 - bw - 8 - fx;
    if (m3d_ia_estado() == M3D_IA_PENSANDO && g_barra == BM_IA) {
        fb_fill_rrect_aa(fx, by, fw, 34, 9, 0xFF141A28u);
        char m[160]; cpy(m, "SOMA est\303\241 ", sizeof m); cat(m, m3d_ia_fase(), sizeof m); cat(m, "\342\200\246  ", sizeof m);
        num(m, sizeof m, m3d_ia_segundos()); cat(m, " s", sizeof m);
        int pz = (int)(timer_get_uptime_ms() / 12 % (uint64_t)(fw + 120)) - 120;
        int a0 = pz < 0 ? 0 : pz, a1 = pz + 120 > fw ? fw : pz + 120;
        if (a1 > a0) fb_fill_rrect_aa(fx + a0, by + 30, a1 - a0, 3, 1, 0xFF8B5CF6u);
        tx(fx + 14, by, 34, m, 13, 0x00C4B5FDu, 0);
    } else {
        tf_render(&g_tf, fx, by, fw, 34, g_foco == 1,
                  g_barra == BM_IA ? "P\303\255deselo a la IA: \302\253una mesa con cuatro sillas\302\273, \302\253pon la l\303\241mpara m\303\241s alta\302\273\342\200\246 o escribe una pieza: cubo caja tam=1,1,0.5"
                                   : "Ruta del archivo", K_TXT);
        hit(fx, by, fw, 34, A_CAMPO, 0);
    }
    fb_fill_rrect_aa(fx + fw + 8, by, bw, 34, 9, 0xFF6D28D9u);
    tx(fx + fw + 8 + 16, by, 34, bt, 13, 0x00FFFFFFu, WF_BOLD);
    hit(fx + fw + 8, by, bw, 34, A_HACER, 0);
}
void m3d_gui_render(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int focused)
{
    (void)focused; m3d_gui_init(); g_nh = 0;
    int x = (int)wx, y = (int)wy, w = (int)ww, h = (int)wh;
    g_wx = x; g_wy = y; g_ww = w; g_wh = h;
    recorte_ventana();
    if (!g_init) { fb_fill_rect(wx, wy, ww, wh, K_WIN); tx(x + 20, y + 20, 30, "Sin memoria para Modelado 3D.", 14, K_ERR, 0); fb_reset_clip(); return; }
    /* fila 1: titulo y archivo */
    fb_fill_rect(wx, wy, ww, FILA1 + FILA2, K_BAR);
    {   int cx = x + 16;
        tx(cx, y + 8, 30, "Modelado 3D", 17, K_TXT, WF_BOLD);
        char f[M3D_RUTA + 8]; f[0] = 0;
        if (g_ruta[0]) { const char *b = g_ruta; for (const char *z = g_ruta; *z; z++) if (*z == '/') b = z + 1; cat(f, b, sizeof f); }
        else cat(f, g_E->titulo[0] ? g_E->titulo : "Sin guardar", sizeof f);
        if (g_cambiada) cat(f, "  \342\200\242", sizeof f);
        int tx0 = cx + tw("Modelado 3D", 17, WF_BOLD) + 14;
        int bx = x + w - 12;
        static const char *const L[5] = { "Exportar STL", "Exportar OBJ", "Guardar", "Abrir", "Nuevo" };
        static const int A[5] = { A_STL, A_OBJ, A_GUARDAR, A_ABRIR, A_NUEVO };
        for (int i = 0; i < 5; i++) { int bw = tw(L[i], 12, 0) + 22; if (bx - bw < tx0 + 120) break; bx -= bw; boton(bx, y + 8, 30, L[i], A[i], 0, 0); bx -= 6; }
        txc(tx0, y + 8, bx - tx0 - 10, 30, f, 13, K_DIM, 0);
    }
    /* fila 2: las piezas */
    {   int bx = x + 16, by = y + FILA1;
        tx(bx, by, 30, "A\303\261adir", 12, K_DIM, 0); bx += tw("A\303\261adir", 12, 0) + 10;
        static const char *const P[7] = { "Cubo", "Esfera", "Cilindro", "Cono", "Plano", "Toro", "Pir\303\241mide" };
        for (int i = 0; i < 7; i++) bx += boton(bx, by, 30, P[i], A_ANADE, (uint32_t)i, 0) + 5;
        bx += 12;
        fb_fill_rect((uint32_t)bx, (uint32_t)(by + 6), 1, 18, K_LINE); bx += 12;
        bx += boton(bx, by, 30, "Deshacer", A_DESHACE, 0, 0) + 5;
        fb_fill_rect(wx, (uint32_t)(y + FILA1 + FILA2 - 1), ww, 1, K_LINE);
    }
    int top = y + FILA1 + FILA2, alto = h - FILA1 - FILA2 - BARRA;
    int pw = w >= 760 ? PANEL : w / 3;
    dibuja_panel(x + w - pw, top, pw, alto);
    dibuja_barra(x, y + h - BARRA, w, BARRA);
    dibuja_vista(x, top, w - pw, alto);
    fb_reset_clip();
    if (selector_activo(&g_selec)) selector_dibuja(&g_selec, x, y, w, h, g_mx, g_my);   /* SOMA_926_SELECTOR */
}

/* ================================================================ raton y teclado */
int m3d_gui_click(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh)
{
    (void)wx; (void)wy; (void)ww; (void)wh;
    if (selector_activo(&g_selec)) { g_mx = mx; g_my = my; g_ver++; return sel_fin_m3d(selector_clic(&g_selec, mx, my)); }   /* SOMA_926_SELECTOR */
    g_mx = mx; g_my = my;
    for (int k = g_nh - 1; k >= 0; k--) {
        const struct hit *t = &g_hit[k];
        if (mx < t->x || mx >= t->x + t->w || my < t->y || my >= t->y + t->h) continue;
        if (t->a == A_CAMPO) { if (g_foco == 2) renombra(); g_foco = 1; tf_press(&g_tf, mx, my, keyboard_shift_held()); g_ver++; return 1; }
        if (t->a == A_NOMBRE) { g_foco = 2; tf_press(&g_tn, mx, my, keyboard_shift_held()); g_ver++; return 1; }
        if (g_foco == 2) renombra();
        g_foco = 0;
        if (t->a == A_VISTA3D) {
            int lx = mx - g_vx, ly = my - g_vy;
            int p = m3d_vista_objeto(&g_V, lx, ly);
            g_dr.activo = 1; g_dr.movido = 0; g_dr.pick = p; g_dr.x0 = g_dr.xl = mx; g_dr.y0 = g_dr.yl = my;
            g_dr.modo = (p >= 0 && p == g_sel) ? (keyboard_shift_held() ? 3 : 2) : (keyboard_shift_held() ? 1 : 0);
            g_ver++;
            return 1;
        }
        accion(t->a, t->id); return 1;
    }
    if (g_foco == 2) renombra();
    g_foco = 0; g_ver++;
    return 0;
}
int m3d_gui_mouse(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int wheel, int held, int rclick)
{
    (void)wx; (void)wy; (void)ww; (void)wh; (void)rclick;
    int r = 0;
    if (selector_activo(&g_selec)) {                                /* SOMA_926_SELECTOR: la rueda mueve su lista; el raton resalta */
        if (selector_arrastra(&g_selec, mx, my, held)) r = 1;          /* SOMA_930: se mueve arrastrando la cabecera */
        if (wheel) { selector_rueda(&g_selec, -wheel); r = 1; }
        if (mx != g_mx || my != g_my) { g_mx = mx; g_my = my; r = 1; }
        if (r) g_ver++;
        return r;
    }
    if (g_dr.activo) {
        if (held) {
            int dx = mx - g_dr.xl, dy = my - g_dr.yl;
            if (!g_dr.movido && (mx - g_dr.x0) * (mx - g_dr.x0) + (my - g_dr.y0) * (my - g_dr.y0) > 9) {
                g_dr.movido = 1;
                if (g_dr.modo >= 2) apunta();
            }
            if (g_dr.movido && (dx || dy)) {
                if (g_dr.modo == 0) {                       /* medio grado por pixel: arrastrar a la derecha gira la escena con el raton */
                    static int rx, ry; rx += dx; ry += dy;
                    int gx = rx / 2, gy = ry / 2; rx -= gx * 2; ry -= gy * 2;
                    m3d_cam_orbita(&g_C, gx, gy);
                }
                else if (g_dr.modo == 1) m3d_cam_desplaza(&g_C, dx, dy, g_vh);
                else if (g_sel >= 0 && g_sel < g_E->n) {
                    struct m3d_obj *o = &g_E->o[g_sel];
                    int64_t mm = m3d_vista_mm_px(&g_V, &g_C, o->pos);
                    if (g_dr.modo == 3) { o->pos[2] -= (int32_t)(((int64_t)dy * mm) >> 16); if (o->pos[2] < -1000000) o->pos[2] = -1000000; }
                    else {
                        int32_t R[3], U[3], F[3]; m3d_cam_ejes(&g_C, R, U, F);
                        int32_t gx = m3d_sen(g_C.giro), gy = m3d_cos(g_C.giro);          /* hacia el fondo, en el suelo */
                        int32_t sa = m3d_sen(g_C.altura < 0 ? -g_C.altura : g_C.altura); if (sa < 19661) sa = 19661;   /* 0.3 */
                        int64_t fwd = ((int64_t)-dy * mm) / sa;                           /* mm, Q0 (el /sa deshace el Q16 de mm) */
                        o->pos[0] += (int32_t)((((int64_t)dx * mm) >> 16) * R[0] >> 16) + (int32_t)((fwd * gx) >> 16);
                        o->pos[1] += (int32_t)((((int64_t)dx * mm) >> 16) * R[1] >> 16) + (int32_t)((fwd * gy) >> 16);
                    }
                    cambia();
                }
                g_dr.xl = mx; g_dr.yl = my; r = 1;
            }
        } else {
            if (!g_dr.movido) elige(g_dr.pick);
            g_dr.activo = 0; r = 1;
        }
    }
    if (g_foco == 1 && held && g_tf.dragging && tf_drag(&g_tf, mx, my, held)) r = 1;
    if (wheel) {
        if (mx >= g_lx && mx < g_lx + g_lw && my >= g_ly && my < g_ly + g_lh) g_lista_scroll -= rueda_px(wheel, 52);
        else if (mx >= g_vx && mx < g_vx + g_vw && my >= g_vy && my < g_vy + g_vh) m3d_cam_acerca(&g_C, rueda_pasos(wheel));
        r = 1;
    }
    if (mx != g_mx || my != g_my) {
        g_mx = mx; g_my = my;
        int h = -1; for (int k = g_nh - 1; k >= 0; k--) { const struct hit *t = &g_hit[k]; if (t->a == A_VISTA3D) continue; if (mx >= t->x && mx < t->x + t->w && my >= t->y && my < t->y + t->h) { h = k; break; } }
        if (h != g_hover) { g_hover = h; r = 1; }
    }
    if (r) g_ver++;
    return r;
}
int m3d_gui_key(char ch)
{
    int c = (uint8_t)ch; m3d_gui_init(); g_ver++;
    if (selector_activo(&g_selec)) return sel_fin_m3d(selector_tecla(&g_selec, ch));   /* SOMA_926_SELECTOR */
    int ctrl = keyboard_ctrl_held(), shift = keyboard_shift_held();
    if (g_foco == 1) {
        if (c == 27) { if (g_barra != BM_IA) accion(A_CANCELA, 0); else g_foco = 0; return 1; }
        if (tf_key(&g_tf, ch, ctrl, shift) == TF_ENTER) hacer();
        return 1;
    }
    if (g_foco == 2) {
        if (c == 27) { g_foco = 0; if (g_sel >= 0) tf_set(&g_tn, g_E->o[g_sel].nombre); return 1; }
        int r = tf_key(&g_tn, ch, ctrl, shift);
        if (r == TF_ENTER || r == TF_TAB) { renombra(); g_foco = 0; }
        return 1;
    }
    if (c == 27) { if (g_sel >= 0) { elige(-1); return 1; } return 0; }
    if (ctrl) {
        switch (c) {
        case 26: deshace(); return 1;                      /* Ctrl+Z */
        case 19: accion(A_GUARDAR, 0); return 1;           /* Ctrl+S */
        case 15: accion(A_ABRIR, 0); return 1;             /* Ctrl+O */
        case 4: accion(A_DUPLICA, 0); return 1;            /* Ctrl+D */
        case 14: accion(A_NUEVO, 0); return 1;             /* Ctrl+N */
        default: return 1;
        }
    }
    int32_t p = shift ? 10 : 100;
    struct m3d_obj *o = g_sel >= 0 && g_sel < g_E->n ? &g_E->o[g_sel] : 0;
    switch (c) {
    case 'i': case 'I': case '/': g_foco = 1; g_barra = BM_IA; return 1;
    case 4: case 127: accion(A_BORRA, 0); return 1;
    case '1': vista(0); return 1;
    case '3': vista(1); return 1;
    case '7': vista(2); return 1;
    case '0': case '5': vista(3); return 1;
    case 'f': case 'F': case '.': accion(A_ENCUADRA, 0); return 1;
    case 'z': case 'Z': accion(A_ALAMBRE, 0); return 1;
    case 'g': case 'G': accion(A_APOYA, 0); return 1;
    case 9: if (g_E->n) elige(g_sel < 0 ? 0 : (g_sel + (shift ? g_E->n - 1 : 1)) % g_E->n); return 1;
    }
    if (!o) {
        switch (c) {                                        /* sin pieza elegida: las flechas giran la vista */
        case 2: m3d_cam_orbita(&g_C, 10, 0); return 1;
        case 6: m3d_cam_orbita(&g_C, -10, 0); return 1;
        case 16: m3d_cam_orbita(&g_C, 0, 5); return 1;
        case 14: m3d_cam_orbita(&g_C, 0, -5); return 1;
        case '+': m3d_cam_acerca(&g_C, 1); return 1;
        case '-': m3d_cam_acerca(&g_C, -1); return 1;
        }
        return 1;
    }
    int32_t d[3] = { 0, 0, 0 };
    switch (c) {
    case 2: d[0] = -p; break;
    case 6: d[0] = p; break;
    case 16: d[1] = p; break;
    case 14: d[1] = -p; break;
    case '+': d[2] = p; break;
    case '-': d[2] = -p; break;
    case 'r': case 'R': apunta(); { int g = o->rot[2] + (c == 'R' ? -15 : 15); if (g > 180) g -= 360; if (g < -180) g += 360; o->rot[2] = (int16_t)g; } cambia(); return 1;
    default: return 1;
    }
    apunta();
    for (int e = 0; e < 3; e++) o->pos[e] += d[e];
    cambia();
    return 1;
}
int m3d_gui_tick(void)
{
    if (!g_init) return 0;
    int e = m3d_ia_estado();
    if (e == M3D_IA_PENSANDO) {
        uint32_t s = m3d_ia_segundos();
        if (s != g_ia_seg) { g_ia_seg = s; g_ver++; return 1; }
        return 0;
    }
    if (e == M3D_IA_LISTA || e == M3D_IA_FALLO) {
        int vacia = g_E->n == 0;
        if (e == M3D_IA_LISTA) apunta();
        char t[600];
        int r = m3d_ia_toma(g_E, t, sizeof t);
        if (r == 0) {
            elige(-1);
            if (vacia) m3d_cam_encuadra(&g_C, g_E);
            cambia();
            avisa(t, 0);
        } else { if (e == M3D_IA_LISTA && g_ndesh) kfree(g_desh[--g_ndesh]); avisa(t, 1); }
        g_ia_seg = 0xFFFFFFFFu;
        return 1;
    }
    if (g_msg[0] && g_msg_t && timer_get_uptime_ms() - g_msg_t >= 7000) { g_msg_t = 0; g_ver++; return 1; }   /* el aviso se va */
    return 0;
}
static uint32_t sel_ver930(void);   /* SOMA_930_GRABADORA: el cuadro de abrir/guardar cuenta en la version */
uint32_t m3d_gui_version(void) { return sel_ver930() + g_ver; }
int m3d_gui_clip_op(int op)
{
    if (g_foco == 1) return tf_clip(&g_tf, op);
    if (g_foco == 2) return tf_clip(&g_tn, op);
    if (op == CLIP_OP_PASTE) { g_foco = 1; return tf_clip(&g_tf, op); }
    if (op == CLIP_OP_COPY && g_sel >= 0 && g_init) {           /* copiar la pieza elegida: su linea de texto */
        char l[M3D_RUTA + 200];
        if (m3d_escribe_obj(&g_E->o[g_sel], l, sizeof l) > 0) { (void)clip_set_text(l, sl(l)); return 1; }
    }
    return 0;
}
int m3d_gui_ocupada(void) { return m3d_ia_estado() == M3D_IA_PENSANDO; }
void m3d_gui_abre(const char *ruta) { m3d_gui_init(); if (g_init && ruta && ruta[0]) (void)abre_archivo(ruta); }
/* SOMA_953_A_SALVO */
int m3d_gui_cambiada(void) { return g_E && g_cambiada; }
const char *m3d_gui_ruta(void) { return g_ruta; }
int m3d_gui_salva(const char *ruta) { return guarda(ruta); }
