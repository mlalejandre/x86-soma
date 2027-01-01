/* SOMA_813_MODELADO_3D: Modelado 3D en el anfitrion, de verdad: el modelo (leer y escribir el texto, cambiar y borrar piezas,
 * nombres, colores, OBJ/STL de ida y vuelta, lo que no cuadra), la vista (que se ve cada pieza donde debe, elegir con el raton, el
 * contorno, el alambre, la camara dentro de una pieza), la IA con un modelo de mentira (una correccion, sin modelo, la ruta del orbe)
 * y la ventana pintada (botones, panel, barra, teclado, arrastres, deshacer, archivos).
 *   ./build/tests/test_m3d_813 [CARPETA]   (con carpeta: capturas PNG) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "png_enc.h"
#include "soma_test.h"
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
static uint64_t g_ms = 100000;
uint64_t timer_get_uptime_ms(void) { return g_ms; }
static int g_ctrl, g_shift;
int keyboard_ctrl_held(void) { return g_ctrl; }
int keyboard_shift_held(void) { return g_shift; }
static char g_clip[2000];
const char *clip_text(uint32_t *n) { *n = (uint32_t)strlen(g_clip); return g_clip; }
int clip_set_text(const char *s, uint32_t n) { if (n >= sizeof g_clip) n = sizeof g_clip - 1; memcpy(g_clip, s, n); g_clip[n] = 0; return 0; }
void clip_toast(const char *m) { (void)m; }
/* los archivos, en memoria */
struct arch { char ruta[300]; char *d; uint32_t n; };
static struct arch A[32]; static int nA;
static struct arch *busca(const char *r) { for (int i = 0; i < nA; i++) if (!strcmp(A[i].ruta, r)) return &A[i]; return 0; }
int vfs_write(const char *r, const char *d, uint32_t n)
{
    struct arch *a = busca(r); if (!a) { if (nA >= 32) return -1; a = &A[nA++]; snprintf(a->ruta, sizeof a->ruta, "%s", r); a->d = 0; }
    free(a->d); a->d = malloc(n + 1); memcpy(a->d, d, n); a->d[n] = 0; a->n = n; return (int)n;
}
char *vfs_read_alloc(const char *r, uint32_t *n) { struct arch *a = busca(r); if (!a) return 0; char *c = malloc(a->n + 1); memcpy(c, a->d, a->n + 1); *n = a->n; return c; }
int vfs_size(const char *r) { struct arch *a = busca(r); return a ? (int)a->n : -1; }
int acceso_carpeta(int t, char *o, uint32_t c) { (void)t; snprintf(o, c, "/usuario/Proyectos"); return 0; }
int unid_ruta(const char *r, const char **x) { (void)r; (void)x; return 0; }
int unid_tam(const char *r, uint64_t *t, int *d) { (void)t; if (!strcmp(r, "/usuario/Proyectos/Modelos 3D")) { *d = 1; return 0; } return -1; }
int unid_mkdir(const char *r, int p) { (void)r; (void)p; return 0; }
#include "thread.h"
struct tcb *thread_create(const char *n, thread_func_t f, void *a) { (void)n; f(a); return (struct tcb *)1; }   /* la IA, en el acto */
int g_wf182_on = 1;
void fb_set_clip(int32_t x, int32_t y, int32_t w, int32_t h);
void fb_fill_rect_alpha(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color);
void fb_fill_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb);
void fb_reset_clip(void) { fb_set_clip(0, 0, 1 << 30, 1 << 30); }
void fb_fill_rounded_rect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t c) { fb_fill_rrect_aa(x, y, w, h, r, 0xFF000000u | c); }
void fb_stroke_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb) { (void)r; fb_fill_rect_alpha(x, y, w, 1, argb); fb_fill_rect_alpha(x, y + h - 1, w, 1, argb); fb_fill_rect_alpha(x, y, 1, h, argb); fb_fill_rect_alpha(x + w - 1, y, 1, h, argb); }
void font_draw_string(uint32_t x, uint32_t y, const char *s, uint32_t c, int sc) { (void)x; (void)y; (void)s; (void)c; (void)sc; }
void smp_parallel(void (*f)(int, int, void *), void *a) { for (int i = 0; i < 3; i++) f(i, 3, a); }   /* SOMA_1626 */
static void parte7(void (*f)(int, int, void *), void *a) { for (int i = 6; i >= 0; i--) f(i, 7, a); }
#include "../src/apps/m3d_gui.c"
void selector_prueba_pon(struct selector *s, const char *ruta);   /* SOMA_926_SELECTOR: tests/stubs_selector.c (elegir en el cuadro) */

/* ---------------------------------------------------------------- el modelo de mentira */
static const char *g_resp[4]; static int g_nresp, g_llamadas; static char g_ultima[8000];
static int falso(const char *sis, const char *pet, char *r, uint32_t cap)
{
    (void)sis; snprintf(g_ultima, sizeof g_ultima, "%s", pet);
    if (g_llamadas >= g_nresp) { snprintf(r, cap, "sin respuesta"); g_llamadas++; return 0; }
    snprintf(r, cap, "%s", g_resp[g_llamadas++]); return 1;
}
static void respuestas(const char *a, const char *b) { g_resp[0] = a; g_resp[1] = b; g_nresp = (a != 0) + (b != 0); g_llamadas = 0; }

/* ---------------------------------------------------------------- capturas */
extern uint32_t *g_fb; extern int g_fbw, g_fbh;
#define WW 1280
#define HH 800
static const char *g_cap; static int g_shots;
static void pinta(void) { memset(g_fb, 0, (size_t)g_fbw * g_fbh * 4); m3d_gui_render(0, 0, WW, HH, 1); }
static void foto(const char *nombre)
{
    pinta(); if (!g_cap) return;
    size_t cap = (size_t)g_fbw * g_fbh * 4 + 4096; uint8_t *out = malloc(cap); void *wk = malloc(png_work_size(g_fbw, g_fbh));
    size_t k = png_encode_rgb(g_fb, g_fbw, g_fbh, out, cap, wk);
    char r[300]; snprintf(r, sizeof r, "%s/%s.png", g_cap, nombre); FILE *f = fopen(r, "wb"); if (f) { fwrite(out, 1, k, f); fclose(f); g_shots++; }
    free(out); free(wk);
}
static int boton_de(int a, uint32_t id, int *x, int *y) { for (int i = g_nh - 1; i >= 0; i--) if (g_hit[i].a == a && g_hit[i].id == id) { *x = g_hit[i].x + 3; *y = g_hit[i].y + 3; return 1; } return 0; }
static int pulsa(int a, uint32_t id) { int x, y; pinta(); if (!boton_de(a, id, &x, &y)) return 0; m3d_gui_click(x, y, 0, 0, WW, HH); return 1; }
static void teclea(const char *s) { for (; *s; s++) m3d_gui_key(*s); }
static int cuenta_color(uint32_t rgb) { int n = 0; for (int i = 0; i < g_fbw * g_fbh; i++) if ((g_fb[i] & 0xFFFFFF) == rgb) n++; return n; }

/* ---------------------------------------------------------------- 1. el modelo */
static void prueba_modelo(void)
{
    struct m3d_escena *E = m3d_nueva(); struct m3d_lectura L;
    const char *t =
        "Claro, aqui la tienes:\n```\n# SOMA-3D 1\ntitulo Mesa de comedor\n"
        "- cubo tablero pos=0, 0, 0.74 tam=1.6,0.9,0.04 color=madera\n"
        "cilindro pata_1 pos=(0.7,0.35,0.36) tam=0.06,0.06,0.72 color=#5c3a1e\n"
        "esfera lampara pos=0,0,1.9 radio=0.15 color=amarilla flota=si\n"
        "caja cajon ancho=0.4 fondo=0.3 alto=0.1 color=roja\n"
        "cono punta rot=45 alto=2 color=#abc\n"
        "tablero color=negro\n"
        "zapato pos=1\n"
        "cubo raro pos=0,0,0.5 brillo=9\n"
        "```\nNOTA: una mesa\n";
    CHECK_EQ_INT(m3d_lee(E, t, (uint32_t)strlen(t), &L), 0);
    CHECK_EQ_INT(E->n, 6); CHECK_EQ_INT(L.objetos, 6); CHECK_EQ_INT(L.cambios, 1); CHECK_EQ_INT(L.malas, 2);
    CHECK(L.malas >= 2 && L.mala_linea[0] == 11 && strstr(L.mala_por[0], "zapato") && strstr(L.mala_por[1], "brillo"));
    CHECK_STR(E->titulo, "Mesa de comedor");
    CHECK_EQ_INT(E->o[0].pos[2], 740); CHECK_EQ_INT(E->o[0].tam[0], 1600); CHECK_EQ_INT(E->o[0].color, 0x262626);   /* cambiado a negro */
    CHECK_EQ_INT(E->o[1].pos[0], 700); CHECK_EQ_INT(E->o[1].color, 0x5C3A1E);
    CHECK_EQ_INT(E->o[2].tam[0], 300); CHECK_EQ_INT(E->o[2].tam[2], 300); CHECK_EQ_INT(E->o[2].flota, 1); CHECK_EQ_INT(E->o[2].color, 0xFDD835);
    CHECK_EQ_INT(E->o[3].tipo, M3D_CUBO); CHECK_EQ_INT(E->o[3].tam[1], 300); CHECK_EQ_INT(E->o[3].pos[2], 50);   /* sin pos: en el suelo */
    CHECK_EQ_INT(E->o[3].color, 0xE53935);
    CHECK_EQ_INT(E->o[4].rot[2], 45); CHECK_EQ_INT(E->o[4].pos[2], 1000); CHECK_EQ_INT(E->o[4].color, 0xAABBCC);
    /* ida y vuelta */
    char a[8000], b[8000]; CHECK(m3d_escribe(E, a, sizeof a) > 0);
    struct m3d_escena *F = m3d_nueva(); CHECK_EQ_INT(m3d_lee(F, a, (uint32_t)strlen(a), &L), 0); CHECK_EQ_INT(L.malas, 0);
    CHECK(m3d_escribe(F, b, sizeof b) > 0); CHECK_STR(a, b);
    CHECK(strstr(a, "esfera lampara pos=0,0,1.9 tam=0.3,0.3,0.3 color=amarillo flota=si"));
    /* borrar, nombres libres, duplicar */
    CHECK_EQ_INT(m3d_lee(F, "borra cajon\nborra nadie\n", 23, &L), 0); CHECK_EQ_INT(F->n, 5); CHECK_EQ_INT(L.borrados, 1); CHECK_EQ_INT(L.malas, 1);
    int d = m3d_duplica(F, 0); CHECK(d == 5 && !strcmp(F->o[5].nombre, "tablero.001") && F->o[5].pos[0] == 1600 + 200);
    int c = m3d_anade(F, M3D_CUBO, 0, 0); CHECK(c == 6 && !strcmp(F->o[6].nombre, "cubo"));
    c = m3d_anade(F, M3D_CUBO, 0, 0); CHECK(c == 7 && !strcmp(F->o[7].nombre, "cubo.001"));
    m3d_quita(F, 0); CHECK(F->n == 7 && !strcmp(F->o[0].nombre, "pata_1"));
    /* numeros */
    int32_t v; CHECK(m3d_num_mm("1.25", &v, 0) == 0 && v == 1250); CHECK(m3d_num_mm("-0.0005", &v, 0) == 0 && v == -1);
    CHECK(m3d_num_mm("80cm", &v, 0) == 0 && v == 800); CHECK(m3d_num_mm("12mm", &v, 0) == 0 && v == 12); CHECK(m3d_num_mm("x", &v, 0) != 0);
    char s[24]; m3d_mm_txt(-1250, s, sizeof s); CHECK_STR(s, "-1.25"); m3d_mm_txt(3000, s, sizeof s); CHECK_STR(s, "3");
    uint32_t rgb; CHECK(m3d_color_de("Marr\303\263n", &rgb) == 0 && rgb == 0x795548); CHECK(m3d_color_de("blancas", &rgb) == 0 && rgb == 0xF2F2F2);
    CHECK(m3d_color_de("fucsia-raro", &rgb) != 0);
    /* lleno */
    struct m3d_escena *G = m3d_nueva();
    for (int i = 0; i < M3D_MAX_OBJ; i++) CHECK_EQ_INT(m3d_anade(G, M3D_ESFERA, i * 10, 0), i);
    CHECK_EQ_INT(m3d_anade(G, M3D_ESFERA, 0, 0), -1);
    CHECK_EQ_INT(m3d_lee(G, "cubo uno_mas\n", 13, &L), -1); CHECK(L.malas == 1 && strstr(L.mala_por[0], "no caben"));
    m3d_libera(G);
    /* lo que no cuadra */
    struct m3d_escena *P = m3d_nueva();
    const char *p = "cubo mesa pos=0,0,0.4 tam=1,1,0.8\nesfera bola pos=0,0,0.9 radio=0.1\nesfera globo pos=3,0,2 radio=0.2\n"
                    "cubo hundido pos=-3,0,0 tam=1,1,1\nesfera lampara pos=0,0,2.5 radio=0.1 flota=si\nplano suelo tam=4,4,0\n";
    m3d_lee(P, p, (uint32_t)strlen(p), &L);
    char pr[2000]; int np = m3d_problemas(P, pr, sizeof pr);
    CHECK_EQ_INT(np, 2);
    CHECK(strstr(pr, "\"globo\" flota") && strstr(pr, "\"hundido\" atraviesa el suelo") && !strstr(pr, "bola") && !strstr(pr, "lampara") && !strstr(pr, "mesa"));
    CHECK(strstr(pr, "pos z seria 0.5"));
    /* exportar: OBJ (con Y hacia arriba) y vuelta; MTL; STL */
    uint32_t cap = m3d_cap_obj(P); char *o = malloc(cap);
    int n = m3d_a_obj(P, "x.mtl", o, cap); CHECK(n > 0 && strstr(o, "mtllib x.mtl") && strstr(o, "o mesa\nusemtl c_B8C0CC"));
    int32_t ce[3], me[3]; char por[80];
    struct m3d_malla *m = m3d_malla_de(o, (uint32_t)n, ce, me, por, sizeof por);
    int32_t mn[3], mx[3]; m3d_caja_escena(P, mn, mx);
    CHECK(m != 0);
    for (int e = 0; e < 3; e++) { CHECK(me[e] >= mx[e] - mn[e] - 2 && me[e] <= mx[e] - mn[e] + 2); CHECK(ce[e] >= (mn[e] + mx[e]) / 2 - 2 && ce[e] <= (mn[e] + mx[e]) / 2 + 2); }
    uint32_t tt = 0; for (int i = 0; i < P->n; i++) tt += m3d_triangulos(&P->o[i]);
    CHECK(m && m->ntri == tt);
    if (m) { m->usos = 1; m3d_malla_suelta(m); }
    n = m3d_a_mtl(P, o, cap); CHECK(n > 0 && strstr(o, "newmtl c_B8C0CC\nKd 0.7216 0.7529 0.8000"));
    n = m3d_a_stl(P, o, cap); CHECK(n > 0 && !strncmp(o, "solid SOMA", 10) && strstr(o, "facet normal 0.0000 0.0000 1.0000"));
    { int f = 0; for (const char *z = o; (z = strstr(z, "endfacet")); z++) f++; CHECK_EQ_INT(f, (int)tt); }
    m = m3d_malla_de(o, (uint32_t)n, ce, me, por, sizeof por); CHECK(m && m->ntri == tt); if (m) { m->usos = 1; m3d_malla_suelta(m); }
    free(o);
    /* OBJ a mano: cuadrados en abanico, indices negativos, normales y texturas */
    const char *obj = "# cubo\nv 0 0 0\nv 2 0 0\nv 2 1 0\nv 0 1 0\nvt 0 0\nvn 0 0 1\nf 1/1/1 2/1/1 3/1/1 4/1/1\nv 0 0 3\nf -1 1 2\n";
    m = m3d_malla_de(obj, (uint32_t)strlen(obj), ce, me, por, sizeof por);
    CHECK(m && m->ntri == 3 && me[0] == 2000 && me[1] == 3000 && me[2] == 1000);   /* (x, -z, y) */
    if (m) { m->usos = 1; m3d_malla_suelta(m); }
    /* STL binario (dos triangulos, en mm) */
    { uint8_t bin[84 + 100]; memset(bin, 0, sizeof bin); bin[80] = 2;
      float vv[2][9] = { { 0, 0, 0, 10, 0, 0, 0, 5, 0 }, { 0, 0, 0, 0, 5, 0, 0, 0, 2.5f } };
      for (int k = 0; k < 2; k++) memcpy(bin + 84 + k * 50 + 12, vv[k], 36);
      m = m3d_malla_de((const char *)bin, sizeof bin, ce, me, por, sizeof por);
      CHECK(m && m->ntri == 2 && me[0] == 10 && me[1] == 5 && me[2] == 3);
      if (m) { m->usos = 1; m3d_malla_suelta(m); } }
    CHECK(m3d_malla_de("hola\n", 5, ce, me, por, sizeof por) == 0 && strstr(por, "no tiene triangulos"));
    /* una malla en una escena: archivo= y se carga despues */
    {   struct m3d_escena *M = m3d_nueva();
        vfs_write("/usuario/pieza.obj", obj, (uint32_t)strlen(obj));
        m3d_lee(M, "malla pieza archivo=/usuario/pieza.obj pos=1,1,0.5\nmalla otra archivo=\"/usuario/no esta.obj\"\nmalla sin\n", 103, &L);
        CHECK(M->n == 2 && L.malas == 1 && M->o[0].malla && !M->o[0].malla->v);
        CHECK_EQ_INT(m3d_carga_mallas(M, vfs_read_alloc), 1);
        CHECK(M->o[0].malla && M->o[0].malla->ntri == 3 && M->o[0].tam[0] == 2000 && M->o[0].pos[0] == 1000);
        char w[600]; m3d_escribe(M, w, sizeof w); CHECK(strstr(w, "malla pieza archivo=/usuario/pieza.obj pos=1,1,0.5 tam=2,3,1") && strstr(w, "archivo=\"/usuario/no esta.obj\""));
        int dd = m3d_duplica(M, 0); CHECK(dd == 2 && M->o[2].malla == M->o[0].malla && M->o[0].malla->usos == 2);
        m3d_libera(M); }
    m3d_libera(P); m3d_libera(E); m3d_libera(F);
}

/* ---------------------------------------------------------------- 2. la vista */
static void prueba_vista(void)
{
    struct m3d_escena *E = m3d_nueva(); struct m3d_lectura L;
    const char *t = "cubo rojo pos=0,0,0.5 color=rojo\nesfera verde pos=2,0,0.5 color=verde\ncilindro azul pos=-2,0,0.5 color=azul\nplano suelo tam=6,4,0 color=gris\n";
    m3d_lee(E, t, (uint32_t)strlen(t), &L);
    struct m3d_vista V; memset(&V, 0, sizeof V); CHECK(m3d_vista_tam(&V, 640, 400) == 0);
    struct m3d_cam C; m3d_cam_inicial(&C); m3d_cam_encuadra(&C, E);
    m3d_vista_pinta(&V, E, &C, -1, M3D_V_SOLIDO);
    CHECK(V.tris > 250);
    for (int i = 0; i < 3; i++) {                                  /* el centro de cada pieza, en la pantalla, es esa pieza */
        int sx, sy; CHECK(m3d_vista_proyecta(&V, &C, E->o[i].pos, &sx, &sy));
        CHECK(sx > 0 && sx < 640 && sy > 0 && sy < 400);
        CHECK_EQ_INT(m3d_vista_objeto(&V, sx, sy), i);
    }
    {   int32_t mn[3], mx[3]; m3d_caja_escena(E, mn, mx);           /* encuadrada: las esquinas de la caja, dentro */
        for (int k = 0; k < 8; k++) { int32_t p[3] = { (k & 1) ? mx[0] : mn[0], (k & 2) ? mx[1] : mn[1], (k & 4) ? mx[2] : mn[2] }; int sx, sy;
            CHECK(m3d_vista_proyecta(&V, &C, p, &sx, &sy) && sx >= 0 && sx < 640 && sy >= 0 && sy < 400); } }
    int sel0 = 0; for (int i = 0; i < 640 * 400; i++) if (V.px[i] == 0xFFA033u) sel0++;
    m3d_vista_pinta(&V, E, &C, 0, M3D_V_SOLIDO);
    int sel1 = 0; for (int i = 0; i < 640 * 400; i++) if (V.px[i] == 0xFFA033u) sel1++;
    CHECK(sel0 == 0 && sel1 > 100);                                 /* el contorno naranja */
    /* el cubo rojo: sus caras con luz distinta (sombreado) */
    { uint32_t c1 = 0, c2 = 0; for (int i = 0; i < 640 * 400; i++) if (V.id[i] == 1) { if (!c1) c1 = V.px[i]; else if (V.px[i] != c1 && V.px[i] != 0xFFA033u) c2 = V.px[i]; }
      CHECK(c1 && c2 && c1 != c2); }
    {   /* SOMA_1626_MODELADO_RAPIDO: en uno o en varios nucleos sale lo mismo, tambien con mas triangulos de los que caben en una tanda */
        struct m3d_escena *M = m3d_nueva(); struct m3d_vista A, B; memset(&A, 0, sizeof A); memset(&B, 0, sizeof B); CHECK(m3d_vista_tam(&A, 501, 333) == 0 && m3d_vista_tam(&B, 501, 333) == 0);
        for (int i = 0; i < 90; i++) m3d_anade(M, i % 7, (i % 9) * 900 - 3600, (i / 9) * 900 - 4000);
        struct m3d_cam K; m3d_cam_inicial(&K); int mal = 0; uint32_t mas = 0;
        for (int k = 0; k < 24; k++) {
            K.giro = k * 31; K.altura = k * 17 % 180 - 90; K.dist = 300 + k * 700; const int sel = k * 7 % 91 - 1, modo = k == 20 ? M3D_V_ALAMBRE : M3D_V_SOLIDO;
            m3d_reparte = 0; m3d_vista_pinta(&A, M, &K, sel, modo); m3d_reparte = k & 1 ? parte7 : smp_parallel; m3d_vista_pinta(&B, M, &K, sel, modo); if (A.tris > mas) mas = A.tris;
            mal += memcmp(A.px, B.px, 501 * 333 * 4) || memcmp(A.z, B.z, 501 * 333 * 4) || memcmp(A.id, B.id, 501 * 333 * 2);
        }
        CHECK_EQ_INT(mal, 0); CHECK(mas > 4000); m3d_reparte = 0; m3d_vista_libera(&A); m3d_vista_libera(&B); m3d_libera(M); }
    /* desde arriba, el plano tapa la rejilla; de lado no se ve (no tiene grosor) */
    m3d_cam_orbita(&C, 0, 90); m3d_vista_pinta(&V, E, &C, -1, M3D_V_SOLIDO); CHECK(V.id[200 * 640 + 320] != 0);
    m3d_vista_pinta(&V, E, &C, -1, M3D_V_ALAMBRE);
    { int z = 0; for (int i = 0; i < 640 * 400; i++) if (V.z[i]) z++; CHECK(z == 0); }   /* en alambre no se rellena */
    /* la camara dentro del cubo, pegada a una cara, y piezas enormes: sin desbordar (UBSan) */
    C.centro[0] = 0; C.centro[1] = 0; C.centro[2] = 500; C.dist = 150; m3d_vista_pinta(&V, E, &C, -1, M3D_V_SOLIDO);
    m3d_lee(E, "cubo enorme pos=0,0,-500 tam=900000,900000,1000\nesfera lejos pos=800000,800000,0 radio=1000\n", 92, &L);
    m3d_cam_inicial(&C); m3d_vista_pinta(&V, E, &C, -1, M3D_V_SOLIDO); CHECK(V.tris > 0);
    m3d_cam_encuadra(&C, E); m3d_vista_pinta(&V, E, &C, 4, M3D_V_SOLIDO);
    m3d_cam_desplaza(&C, 30, -20, 400); m3d_cam_acerca(&C, -40); CHECK(C.dist <= 900000); m3d_cam_acerca(&C, 80); CHECK(C.dist >= 150);
    m3d_vista_libera(&V); m3d_libera(E);
}

/* ---------------------------------------------------------------- 3. la IA */
static void prueba_ia(void)
{
    m3d_ia_modelo = falso;
    struct m3d_escena *E = m3d_nueva(); char t[600];
    respuestas("titulo Silla\ncubo asiento pos=0,0,0.235 tam=0.45,0.45,0.47 color=madera\ncubo respaldo pos=0,0.2,0.7 tam=0.45,0.04,0.5 color=madera\nNOTA: Una silla.", 0);
    CHECK_EQ_INT(m3d_ia_disena("una silla", 0, E, t, sizeof t), 0);
    CHECK(E->n == 2 && g_llamadas == 1 && strstr(t, "\302\253Silla\302\273: 2 piezas. Una silla."));
    /* el asiento flota: se le dice exactamente que y lo corrige */
    respuestas("titulo Silla\ncubo asiento pos=0,0,0.45 tam=0.45,0.45,0.04\nNOTA: x",
               "titulo Silla\ncubo asiento pos=0,0,0.45 tam=0.45,0.45,0.04\ncilindro pata pos=0,0,0.215 tam=0.05,0.05,0.43\nNOTA: Ya no flota.");
    CHECK_EQ_INT(m3d_ia_disena("una silla", 0, E, t, sizeof t), 0);
    CHECK(g_llamadas == 2 && strstr(g_ultima, "\"asiento\" flota") && strstr(g_ultima, "pos z=0.02"));
    CHECK(E->n == 2 && strstr(t, "Ya no flota") && !strstr(t, "Ojo"));
    /* basura y luego bien; con la escena de ahora en la peticion */
    respuestas("No se hacer eso.", "cubo caja pos=0,0,0.5\n");
    CHECK_EQ_INT(m3d_ia_disena("hazla roja", "cubo caja pos=0,0,0.5 tam=1,1,1 color=azul\n", E, t, sizeof t), 0);
    CHECK(strstr(g_ultima, "no tiene ninguna pieza") && E->n == 1);
    respuestas("nada", "tampoco");
    CHECK_EQ_INT(m3d_ia_disena("algo", 0, E, t, sizeof t), -1); CHECK(strstr(t, "no ha escrito una escena"));
    respuestas(0, 0);
    CHECK_EQ_INT(m3d_ia_disena("algo", 0, E, t, sizeof t), -1); CHECK(strstr(t, "no ha contestado"));
    /* la correccion no mejora: se queda la primera, con el aviso */
    respuestas("cubo a pos=0,0,3\n", "cubo a pos=0,0,3\ncubo b pos=5,5,5\n");
    CHECK_EQ_INT(m3d_ia_disena("x", 0, E, t, sizeof t), 0); CHECK(E->n == 1 && strstr(t, "Ojo: 1 cosa no cuadra"));
    /* en un hilo (aqui, en el acto) */
    respuestas("cubo c pos=0,0,0.5\n", 0);
    CHECK_EQ_INT(m3d_ia_pide("un cubo", 0), 0); CHECK_EQ_INT(m3d_ia_estado(), M3D_IA_LISTA);
    CHECK_EQ_INT(m3d_ia_toma(E, t, sizeof t), 0); CHECK(E->n == 1 && !strcmp(E->o[0].nombre, "c") && m3d_ia_estado() == M3D_IA_LIBRE);
    /* la ruta del orbe */
    CHECK(m3d_ia_quiere("dise\303\261a una silla en 3D"));
    CHECK(m3d_ia_quiere("hazme un modelo 3d de una casa"));
    CHECK(m3d_ia_quiere("modela una mesa de comedor"));
    CHECK(m3d_ia_quiere("abre el Modelado 3D"));
    CHECK(m3d_ia_quiere("una taza en 3D"));
    CHECK(!m3d_ia_quiere("\302\277qu\303\251 impresora 3D me compro?"));
    CHECK(!m3d_ia_quiere("copia modelo.s3d a Documentos"));
    CHECK(!m3d_ia_quiere("hazme una presentacion sobre el sistema solar"));
    CHECK(!m3d_ia_quiere("dibuja un gato"));
    m3d_libera(E);
}

/* ---------------------------------------------------------------- 4. la ventana */
static void prueba_ventana(void)
{
    m3d_ia_modelo = falso;
    g_fbw = WW; g_fbh = HH; g_fb = calloc((size_t)WW * HH, 4); fb_reset_clip();
    m3d_gui_init();
    pinta();
    CHECK(g_init && g_E && g_vw > 500 && g_vh > 400);
    { int x, y; CHECK(boton_de(A_ANADE, 0, &x, &y) && boton_de(A_HACER, 0, &x, &y) && boton_de(A_CAMPO, 0, &x, &y) && boton_de(A_GUARDAR, 0, &x, &y)); }
    foto("813_vacia");
    /* anadir piezas: elegida la nueva, en el suelo */
    CHECK(pulsa(A_ANADE, M3D_CUBO)); CHECK(g_E->n == 1 && g_sel == 0 && g_E->o[0].pos[2] == 500);
    CHECK(pulsa(A_ANADE, M3D_ESFERA)); CHECK(g_E->n == 2 && g_sel == 1);
    /* el panel: +X, Mayus = fino, giro, medidas (sigue en el suelo), color, apoyar */
    CHECK(pulsa(A_MAS, 0)); CHECK_EQ_INT(g_E->o[1].pos[0], 100);
    g_shift = 1; CHECK(pulsa(A_MENOS, 0)); g_shift = 0; CHECK_EQ_INT(g_E->o[1].pos[0], 90);
    CHECK(pulsa(A_MAS, 5)); CHECK_EQ_INT(g_E->o[1].rot[2], 15);
    CHECK(pulsa(A_MAS, 8)); CHECK(g_E->o[1].tam[2] == 1100 && g_E->o[1].pos[2] == 550);
    CHECK(pulsa(A_COLOR, 0xE53935)); CHECK_EQ_INT(g_E->o[1].color, 0xE53935);
    CHECK(pulsa(A_MAS, 2)); CHECK(pulsa(A_MAS, 2)); CHECK_EQ_INT(g_E->o[1].pos[2], 750);
    CHECK(pulsa(A_APOYA, 0)); CHECK_EQ_INT(g_E->o[1].pos[2], 550);
    /* deshacer (Ctrl+Z) */
    g_ctrl = 1; m3d_gui_key(26); g_ctrl = 0; CHECK_EQ_INT(g_E->o[1].pos[2], 750);
    CHECK(pulsa(A_DESHACE, 0)); CHECK_EQ_INT(g_E->o[1].pos[2], 650);
    /* elegir en la lista y con el raton sobre la pieza */
    CHECK(pulsa(A_LISTA, 0)); CHECK_EQ_INT(g_sel, 0);
    g_E->o[1].pos[0] = 2500; cambia();                          /* la esfera, al lado del cubo (nacieron en el mismo sitio) */
    pinta();
    {   int sx, sy; CHECK(m3d_vista_proyecta(&g_V, &g_C, g_E->o[1].pos, &sx, &sy));
        CHECK_EQ_INT(m3d_vista_objeto(&g_V, sx, sy), 1);
        m3d_gui_click(g_vx + sx, g_vy + sy, 0, 0, WW, HH); m3d_gui_mouse(g_vx + sx, g_vy + sy, 0, 0, WW, HH, 0, 0, 0);
        CHECK_EQ_INT(g_sel, 1);
        /* arrastrar la pieza elegida: se mueve por el suelo; con Mayus, arriba */
        int32_t x0 = g_E->o[1].pos[0], z0 = g_E->o[1].pos[2]; pinta();
        m3d_gui_click(g_vx + sx, g_vy + sy, 0, 0, WW, HH);
        for (int k = 1; k <= 10; k++) m3d_gui_mouse(g_vx + sx + k * 6, g_vy + sy, 0, 0, WW, HH, 0, 1, 0);
        m3d_gui_mouse(g_vx + sx + 60, g_vy + sy, 0, 0, WW, HH, 0, 0, 0);
        CHECK(g_E->o[1].pos[0] != x0 && g_E->o[1].pos[2] == z0 && g_sel == 1);
        pinta(); CHECK(m3d_vista_proyecta(&g_V, &g_C, g_E->o[1].pos, &sx, &sy));
        g_shift = 1; m3d_gui_click(g_vx + sx, g_vy + sy, 0, 0, WW, HH); g_shift = 0;
        for (int k = 1; k <= 5; k++) m3d_gui_mouse(g_vx + sx, g_vy + sy - k * 8, 0, 0, WW, HH, 0, 1, 0);
        m3d_gui_mouse(g_vx + sx, g_vy + sy - 40, 0, 0, WW, HH, 0, 0, 0);
        CHECK(g_E->o[1].pos[2] > z0 + 100);
        CHECK(pulsa(A_DESHACE, 0)); CHECK_EQ_INT(g_E->o[1].pos[2], z0); }
    /* arrastrar en vacio: gira la vista; la rueda acerca; clic en vacio quita la eleccion */
    {   int g0 = g_C.giro, a0 = g_C.altura; int32_t d0 = g_C.dist;
        int x = g_vx + 20, y = g_vy + g_vh - 60;
        m3d_gui_click(x, y, 0, 0, WW, HH);
        for (int k = 1; k <= 10; k++) m3d_gui_mouse(x + k * 8, y + k * 2, 0, 0, WW, HH, 0, 1, 0);
        m3d_gui_mouse(x + 80, y + 20, 0, 0, WW, HH, 0, 0, 0);
        CHECK(g_C.giro == g0 + 40 && g_C.altura == a0 + 10 && g_sel == 1);
        m3d_gui_mouse(x + 80, y + 20, 0, 0, WW, HH, 2, 0, 0); CHECK(g_C.dist < d0);
        m3d_gui_click(x, y, 0, 0, WW, HH); m3d_gui_mouse(x, y, 0, 0, WW, HH, 0, 0, 0); CHECK_EQ_INT(g_sel, -1); }
    /* la barra: una pieza escrita a mano (sin IA) */
    {   int x, y; pinta(); boton_de(A_CAMPO, 0, &x, &y); m3d_gui_click(x, y, 0, 0, WW, HH);
        teclea("cilindro poste pos=1,1,0.5 tam=0.1,0.1,1 color=azul"); m3d_gui_key('\n');
        CHECK(g_E->n == 3 && !strcmp(g_E->o[2].nombre, "poste") && g_sel == 2 && strstr(g_msg, "1 pieza nueva") && g_ia_seg == 0xFFFFFFFFu);
        teclea("poste color=amarillo"); m3d_gui_key('\n'); CHECK(g_E->o[2].color == 0xFDD835 && strstr(g_msg, "1 cambiada"));
        teclea("cubo mal brillo=3"); m3d_gui_key('\n'); CHECK(g_msg_err && strstr(g_msg, "brillo")); }
    /* la IA desde la barra (con lo que hay en la escena) */
    {   respuestas("titulo Mesa\ncubo tablero pos=0,0,0.74 tam=1.6,0.9,0.04 color=madera\n"
                   "cilindro pata_1 pos=0.72,0.37,0.36 tam=0.06,0.06,0.72 color=marron\ncilindro pata_2 pos=-0.72,0.37,0.36 tam=0.06,0.06,0.72 color=marron\n"
                   "cilindro pata_3 pos=0.72,-0.37,0.36 tam=0.06,0.06,0.72 color=marron\ncilindro pata_4 pos=-0.72,-0.37,0.36 tam=0.06,0.06,0.72 color=marron\n"
                   "esfera frutero pos=0.2,0,0.84 tam=0.3,0.3,0.16 color=naranja\nNOTA: Una mesa con un frutero.", 0);
        teclea("cambialo todo por una mesa con un frutero"); m3d_gui_key('\n');
        CHECK(strstr(g_ultima, "La escena que hay ahora:") && strstr(g_ultima, "cilindro poste"));
        CHECK(m3d_gui_tick() == 1 && g_E->n == 6 && !strcmp(g_E->titulo, "Mesa") && strstr(g_msg, "6 piezas") && !g_msg_err);
        m3d_gui_key(27); CHECK(g_foco == 0);
        CHECK(pulsa(A_DESHACE, 0)); CHECK(g_E->n == 4);   /* con "mal": la linea tenia un error, pero la pieza se hizo */ CHECK(pulsa(A_DESHACE, 0) == 1);
        int k = 0; while (g_ndesh && k++ < 40) deshace();
        respuestas(0, 0);                                           /* sin modelo: el aviso, en rojo */
        int x, y; pinta(); boton_de(A_CAMPO, 0, &x, &y); m3d_gui_click(x, y, 0, 0, WW, HH);
        teclea("una casa"); m3d_gui_key('\n'); CHECK(m3d_gui_tick() == 1 && g_msg_err && strstr(g_msg, "no ha contestado")); m3d_gui_key(27);
        respuestas("titulo Mesa\ncubo tablero pos=0,0,0.74 tam=1.6,0.9,0.04 color=madera\ncilindro pata_1 pos=0.72,0.37,0.36 tam=0.06,0.06,0.72 color=marron\n"
                   "cilindro pata_2 pos=-0.72,0.37,0.36 tam=0.06,0.06,0.72 color=marron\ncilindro pata_3 pos=0.72,-0.37,0.36 tam=0.06,0.06,0.72 color=marron\n"
                   "cilindro pata_4 pos=-0.72,-0.37,0.36 tam=0.06,0.06,0.72 color=marron\nesfera frutero pos=0.2,0,0.84 tam=0.3,0.3,0.16 color=naranja\n"
                   "cubo silla_1 pos=0,-0.75,0.225 tam=0.45,0.45,0.45 color=madera\ncubo respaldo_1 pos=0,-0.95,0.7 tam=0.45,0.05,0.5 color=madera\n"
                   "toro aro pos=1.6,0.6,0.05 tam=0.6,0.6,0.1 color=dorado\npiramide adorno pos=-0.4,0.1,0.84 tam=0.15,0.15,0.16 color=turquesa\nNOTA: x", 0);
        boton_de(A_CAMPO, 0, &x, &y); m3d_gui_click(x, y, 0, 0, WW, HH);
        teclea("una mesa con una silla"); m3d_gui_key('\n'); m3d_gui_tick();
        CHECK(g_E->n == 10); }
    elige(0); foto("813_mesa");
    m3d_gui_key('z'); CHECK(g_modo == 1); foto("813_alambre"); m3d_gui_key('z');
    /* teclado: flechas mueven la elegida; Supr borra; Ctrl+D duplica; Tab pasa a la siguiente; Esc quita la eleccion y luego cierra */
    elige(9); { int32_t x0 = g_E->o[9].pos[0]; m3d_gui_key(6); CHECK_EQ_INT(g_E->o[9].pos[0], x0 + 100); g_shift = 1; m3d_gui_key(2); g_shift = 0; CHECK_EQ_INT(g_E->o[9].pos[0], x0 + 90); }
    m3d_gui_key('r'); CHECK_EQ_INT(g_E->o[9].rot[2], 15);
    g_ctrl = 1; m3d_gui_key(4); g_ctrl = 0; CHECK(g_E->n == 11 && g_sel == 10 && !strcmp(g_E->o[10].nombre, "adorno.001"));
    m3d_gui_key(127); CHECK(g_E->n == 10);
    m3d_gui_key(9); CHECK(g_sel >= 0);
    m3d_gui_key('7'); CHECK(g_C.altura == 89); m3d_gui_key('0'); CHECK(g_C.altura == 25);
    /* renombrar */
    {   elige(0); int x, y; pinta(); CHECK(boton_de(A_NOMBRE, 0, &x, &y)); m3d_gui_click(x, y, 0, 0, WW, HH);
        g_ctrl = 1; m3d_gui_key(1); g_ctrl = 0; teclea("encimera"); m3d_gui_key('\n'); CHECK_STR(g_E->o[0].nombre, "encimera");
        m3d_gui_click(x, y, 0, 0, WW, HH); g_ctrl = 1; m3d_gui_key(1); g_ctrl = 0; teclea("pata_1"); m3d_gui_key('\n');
        CHECK(!strcmp(g_E->o[0].nombre, "encimera") && strstr(g_msg, "Ya hay")); }
    /* copiar la pieza elegida y pegarla en la barra */
    CHECK(m3d_gui_clip_op(CLIP_OP_COPY) == 1 && !strncmp(g_clip, "cubo encimera pos=", 18));
    /* guardar (sin ruta: en Proyectos/Modelos 3D con el titulo), exportar, abrir */
    CHECK(pulsa(A_GUARDAR, 0)); CHECK(selector_activo(&g_selec) && g_selec.modo == SEL_GUARDAR && !strcmp(g_selec.carpeta, "/usuario/Proyectos/Modelos 3D") && !strcmp(g_selec.nombre, "Mesa.s3d"));   /* SOMA_926: el cuadro comun */
    m3d_gui_key('\n'); CHECK(busca("/usuario/Proyectos/Modelos 3D/Mesa.s3d") && !g_cambiada && !strcmp(g_ruta, "/usuario/Proyectos/Modelos 3D/Mesa.s3d"));
    CHECK(pulsa(A_OBJ, 0)); CHECK(selector_activo(&g_selec) && !strcmp(g_selec.nombre, "Mesa.obj")); m3d_gui_key('\n');
    CHECK(busca("/usuario/Proyectos/Modelos 3D/Mesa.obj") && busca("/usuario/Proyectos/Modelos 3D/Mesa.mtl"));
    CHECK(strstr(busca("/usuario/Proyectos/Modelos 3D/Mesa.obj")->d, "mtllib Mesa.mtl"));
    CHECK(pulsa(A_STL, 0)); m3d_gui_key('\n'); CHECK(busca("/usuario/Proyectos/Modelos 3D/Mesa.stl"));
    CHECK(pulsa(A_NUEVO, 0)); CHECK(g_E->n == 0 && !g_ruta[0]);
    CHECK(pulsa(A_ABRIR, 0)); CHECK(selector_activo(&g_selec) && g_selec.modo == SEL_ABRIR);
    selector_prueba_pon(&g_selec, "/usuario/Proyectos/Modelos 3D/Mesa.s3d"); m3d_gui_key('\n');
    CHECK(g_E->n == 10 && !strcmp(g_E->o[0].nombre, "encimera") && strstr(g_msg, "Abierto") && g_barra == BM_IA);
    m3d_gui_abre("/usuario/Proyectos/Modelos 3D/Mesa.obj"); CHECK(g_E->n == 11 && g_E->o[10].tipo == M3D_MALLA && g_sel == 10 && strstr(g_msg, "Importado"));
    m3d_gui_abre("/usuario/no-existe.s3d"); CHECK(g_msg_err && strstr(g_msg, "No encuentro") && g_E->n == 11);
    vfs_write("/usuario/basura.s3d", "esto no es nada\n", 16); m3d_gui_abre("/usuario/basura.s3d"); CHECK(g_msg_err && strstr(g_msg, "No entiendo") && g_E->n == 11);
    foto("813_importada");
    /* Esc: primero quita la eleccion, luego cierra */
    CHECK(m3d_gui_key(27) == 1 && g_sel == -1); CHECK(m3d_gui_key(27) == 0);
    /* lo pintado tiene el contorno de la elegida */
    elige(0); pinta(); CHECK(cuenta_color(0xFFA033) > 50);
    free(g_fb);
}

int main(int argc, char **argv)
{
    g_cap = argc > 1 ? argv[1] : 0;
    prueba_modelo();
    prueba_vista();
    prueba_ia();
    prueba_ventana();
    printf("   %d capturas\n", g_shots);
    TEST_MAIN_END("m3d_813");
}
