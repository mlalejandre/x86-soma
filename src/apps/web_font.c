#include "web_font.h"
#include "web_util.h"
#include "fb.h"
#include "gui_font.h"
#include "web_fontdata.h"
/* SOMA_976: titulares de hasta 200 px (antes se quedaban en 120) */
#define VF_MAX_EM     200
#define VR_MAX_DIM    255
#include "fonts/vraster.h"
/* SOMA_520_LETRA: con la colocacion por cuartos de pixel caben hasta 4 versiones de cada glifo: cache 4 veces mayor (1,5 MB) */
#define VF_CACHE_N    2048
#define VF_CACHE_BITS 11
#define VF_ARENA      (1536u * 1024u)
#ifdef SOMA_WEBSVC
#define VF_ARENA_MONTON                              /* SOMA_1133: el proceso del navegador tiene un tope de 12 MiB de programa: esto, del monton */
#endif
#include "fonts/vfont.h"  /* copia propia (static) del rasterizador TrueType: no toca la fuente del escritorio */
#include "web_fuentes_extra.h"   /* SOMA_517_FUENTES */

static int wf_state = 0; /* 0 sin iniciar, 1 lista, -1 sin fuente */
static int strcmp_fx(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }

/* SOMA_182: caras de la web. 0 = DejaVu Sans (la de siempre, tambien respaldo de glifos), 1 = Liberation Sans (anchos de Arial),
 * 2 = Liberation Sans negrita. Cada cara guarda su copia del estado del lector (vf, vf_ascii); wf_use() la activa. */
#define WF_NFIX 7                                    /* SOMA_225: + 3 SOMA Orbital, 4 SOMA Tecnica; SOMA_347: 5 y 6 Liberation Serif */
#define WF_X0 WF_NFIX                                /* SOMA_517_FUENTES: familias anadidas, regular y negrita (7..46) */
#define WF_WEB0 (WF_X0 + 2 * FX_NFAM)                /* SOMA_517_FUENTES: las de @font-face van detras */
#define WF_MAXWEB (253 - WF_WEB0)   /* SOMA_995: tambien una por cada grosor de las variables; el numero de cara cabe en 8 bits */
//                               /* SOMA_348_FUENTES_WEB: caras de @font-face (WF_WEB0..) */
#define WF_NRES 3                                    /* SOMA_976_EMOJI: caras de respaldo (web_emoji.inc) */
#define WF_NFACE (WF_WEB0 + WF_MAXWEB + WF_NRES)
static struct { struct vf_font f; uint16_t ascii[256]; int ok; } wf_faces[WF_NFACE];
static int wf_cur = -1;
static int wf_face_state = 0;   /* 0 sin iniciar, 1 listas las caras Liberation, -1 no hay */

static void wf_use(int face)
{
    if (wf_cur == face) return;
    vf = wf_faces[face].f;
    for (int i = 0; i < 256; i++) vf_ascii[i] = wf_faces[face].ascii[i];
    vf_face = (uint32_t)face; wf_cur = face;
}
static void wf_face_load(int face, const uint8_t *d, uint32_t n)
{
    wf_faces[face].ok = vfont_init(d, n) ? 1 : 0;
    wf_faces[face].f = vf;
    for (int i = 0; i < 256; i++) wf_faces[face].ascii[i] = vf_ascii[i];
    wf_cur = face; vf_face = (uint32_t)face;
}

/* SOMA_1119: el refuerzo de contraste del escritorio (70) oscurecia el texto de las webs un 20 % mas que Chrome, y todo parecia medio negrita. Lo llama el proceso del
 * navegador al arrancar: el escritorio se queda como estaba */
void wf_para_webs(void) { vf_contrast = 10; vr_set_contrast(10); vf_cache_flush(); }
int wf_init(void)
{
    if (wf_state == 0) { wf_face_load(0, WEB_TTF_PTR, WEB_TTF_LEN); wf_state = wf_faces[0].ok ? 1 : -1; }
    return wf_state == 1;
}
/* SOMA_182: 1 si las caras Liberation estan cargadas (se intentan una sola vez) */
static int wf_arial_ready(void)
{
    if (wf_face_state == 0) {
        if (!wf_init()) { wf_face_state = -1; return 0; }
        wf_face_load(1, WEB_TTF_SANS_PTR, WEB_TTF_SANS_LEN);
        wf_face_load(2, WEB_TTF_SANSB_PTR, WEB_TTF_SANSB_LEN);
        wf_face_state = (wf_faces[1].ok && wf_faces[2].ok) ? 1 : -1;
    }
    return wf_face_state == 1;
}
/* SOMA_225: caras propias (se cargan la primera vez que se piden) */
extern const unsigned char soma_ttf_orbital[], soma_ttf_tecnica[];
extern const unsigned int soma_ttf_orbital_len, soma_ttf_tecnica_len;
static int wf_own_state[2];                                     /* 0 sin intentar, 1 lista, -1 fallo */
static int wf_own_ready(int k)
{
    if (wf_own_state[k] == 0) {
        if (k == 0) wf_face_load(3, soma_ttf_orbital, soma_ttf_orbital_len);
        else        wf_face_load(4, soma_ttf_tecnica, soma_ttf_tecnica_len);
        wf_own_state[k] = wf_faces[3 + k].ok ? 1 : -1;
    }
    return wf_own_state[k] == 1;
}
/* SOMA_347_NAVEGADOR_SERIF: caras con serifa (se cargan la primera vez que una pagina las pide) */
static int wf_serif_state;                                      /* 0 sin intentar, 1 listas, -1 fallo */
static int wf_serif_ready(void)
{
    if (wf_serif_state == 0) {
        if (!wf_init()) { wf_serif_state = -1; return 0; }
        wf_face_load(5, WEB_TTF_SERIF_PTR, WEB_TTF_SERIF_LEN);
        wf_face_load(6, WEB_TTF_SERIFB_PTR, WEB_TTF_SERIFB_LEN);
        wf_serif_state = (wf_faces[5].ok && wf_faces[6].ok) ? 1 : -1;
    }
    return wf_serif_state == 1;
}
static inline int wf_web_serif(int fl) { return (fl & WF_SERIF) && (((fl & WF_WEB) && g_wf182_on) || (fl & WF_LIB)) && !(fl & WF_MONO) && wf_serif_ready(); }   /* SOMA_431_FORMATO: con WF_LIB (los documentos), tambien sin el ajuste web */
/* SOMA_348_FUENTES_WEB: caras de @font-face. Se guardan para toda la sesion del navegador (la misma URL en otra pagina no se vuelve a
 * descargar); como mucho WF_MAXWEB caras y WF_WEB_BYTES en total. Los datos (sfnt) son de la cara: no se liberan mientras exista. */
#define WF_WEB_BYTES (96u << 20)
static uint32_t wf_web_key[WF_NFACE]; static uint8_t wf_web_bold[WF_NFACE]; static int wf_nweb; static uint32_t wf_web_bytes;
#include "web_wfont.h"
struct wf_ej { int n; uint32_t tag[16]; int32_t mn[16], df[16], mx[16], v[16], c[16]; };      /* SOMA_995: ejes de cada cara; v: donde esta; c: lo mismo, de -1 a 1 en 2.14 */
static struct wf_ej wf_ejs[WF_NFACE]; static uint8_t wf_web_ital[WF_NFACE], wf_base[WF_NFACE], wf_sig_c[WF_NFACE];
int wf_web_find(uint32_t key) { for (int i = WF_WEB0; i < WF_WEB0 + wf_nweb; i++) if (wf_web_key[i] == key && wf_faces[i].ok) return i; return 0; }
/* SOMA_1333_DESGASTE: las letras de las webs se quedaban para siempre: a las 218 (unas treinta webs en una tarde, sin cerrar la ventana) no cabia ninguna mas y las webs siguientes
 * salian sin las suyas, con cuadros en vez de iconos. Ahora, cuando no caben, se sueltan las que ya no usa ninguna pagina abierta. wf_web_marca la pone quien lleva las paginas:
 * usada[cara] = 1 por cada una puesta en una hoja de estilos viva. Una cara suelta deja su sitio (y su numero) para otra: por eso se olvida todo lo guardado con el. */
void (*wf_web_marca)(uint8_t *usada);
uint32_t wf_falta[512]; int wf_nfalta; static uint32_t wf_trozos;         /* wf_trozos: cambia al unir (lo guardado con fuentes de respaldo ya no vale) */
static int wf_web_vivas(void) { int n = 0; for (int i = WF_WEB0; i < WF_WEB0 + wf_nweb; i++) n += wf_faces[i].ok != 0; return n; }
int wf_web_poda(void)
{
    static uint8_t u[256]; int n = 0; if (!wf_web_marca || !wf_nweb) return 0;
    memset(u, 0, sizeof u); wf_web_marca(u);
    for (int cambia = 1, g = 0; cambia && g < 8; g++) {                    /* con una van las hechas a partir de ella (un grosor de una variable), su original y sus otros trozos */
        cambia = 0;
        for (int i = WF_WEB0; i < WF_WEB0 + wf_nweb; i++) if (wf_faces[i].ok) {
            const int b = wf_base[i]; if (u[i] != u[b]) { u[i] = u[b] = 1; cambia = 1; }
            if (u[i]) for (int j = wf_sig_c[i], k = 0; j && j != i && k < 256; j = wf_sig_c[j], k++) if (!u[j]) { u[j] = 1; cambia = 1; }
        }
    }
    for (int i = WF_WEB0; i < WF_WEB0 + wf_nweb; i++) if (wf_faces[i].ok && !u[i]) {
        const uint32_t l = wf_faces[i].f.len; if (wf_faces[i].f.d) kfree((void *)(uintptr_t)wf_faces[i].f.d);
        memset(&wf_faces[i], 0, sizeof wf_faces[i]); wf_web_key[i] = 0; wf_web_bold[i] = wf_web_ital[i] = 0; wf_base[i] = (uint8_t)i; wf_sig_c[i] = 0; wf_ejs[i].n = 0;
        wf_web_bytes = wf_web_bytes > l ? wf_web_bytes - l : 0; n++;
    }
    while (wf_nweb > 0 && !wf_faces[WF_WEB0 + wf_nweb - 1].ok) wf_nweb--;
    if (n) { wf_cur = -1; wf_nfalta = 0; wf_trozos++; vf_cache_flush(); }
    return n;
}
uint32_t wf_web_ocupa(void) { return wf_web_bytes; }
/* donde poner otra de n octetos; 0 = no cabe ni soltando */
static int wf_web_hueco(uint32_t n)
{
    for (int vez = 0; vez < 2; vez++) {
        if (wf_web_bytes + n <= WF_WEB_BYTES) { for (int i = WF_WEB0; i < WF_WEB0 + wf_nweb; i++) if (!wf_faces[i].ok) return i; if (wf_nweb < WF_MAXWEB) return WF_WEB0 + wf_nweb; }
        if (vez || !wf_web_poda()) break;
    }
    return 0;
}
int wf_web_add(uint8_t *sfnt, uint32_t n, uint32_t key, int bold)
{
    int f = wf_web_find(key); if (f) return f;
    if (!sfnt || !wf_init() || !(f = wf_web_hueco(n))) return 0;
    wf_face_load(f, sfnt, n);
    if (!wf_faces[f].ok) { wf_cur = -1; return 0; }
    wf_cur = -1;                                   /* la cara activa la vuelve a elegir quien dibuje */
    wf_web_key[f] = key; wf_web_bold[f] = (uint8_t)(bold & 1); wf_web_ital[f] = (uint8_t)(bold >> 1 & 1); wf_base[f] = (uint8_t)f; wf_sig_c[f] = 0; if (f == WF_WEB0 + wf_nweb) wf_nweb++; wf_web_bytes += n;
    for (uint32_t i = 0, k = n > 12 ? (uint32_t)sfnt[4] << 8 | sfnt[5] : 0; i < k && 28 + i * 16 <= n; i++) {      /* SOMA_1122: la que ya es negrita (OS/2, usWeightClass) no se engorda, diga lo que diga la hoja: el titulo de mercadona.es */
        const uint8_t *t = sfnt + 12 + i * 16; uint32_t o = (uint32_t)t[8] << 24 | (uint32_t)t[9] << 16 | (uint32_t)t[10] << 8 | t[11]; if (!memcmp(t, "OS/2", 4) && o < n && n - o >= 6 && ((uint32_t)sfnt[o + 4] << 8 | sfnt[o + 5]) >= 600) wf_web_bold[f] = 1; }
    struct wf_ej *e = &wf_ejs[f]; e->n = wff_ejes(sfnt, n, e->tag, e->mn, e->df, e->mx, 16); memcpy(e->v, e->df, sizeof e->v);
    for (int i = 0; i < e->n; i++) if (e->tag[i] == 0x77676874u) wf_web_bold[f] = e->df[i] >= 600 << 16;
    return f;
}
int wf_web_eje(int f, uint32_t tag, int *mn, int *mx)
{
    if (f < WF_WEB0 || f >= WF_WEB0 + wf_nweb) return 0;
    const struct wf_ej *e = &wf_ejs[f]; for (int i = 0; i < e->n; i++) if (e->tag[i] == tag) { *mn = e->mn[i] >> 16; *mx = e->mx[i] >> 16; return 1; }
    return 0;
}
int wf_web_inst(int f, const uint32_t *tag, const int32_t *val, int n)
{
    if (f < WF_WEB0 || f >= WF_WEB0 + wf_nweb || !wf_ejs[f].n) return f;
    const struct wf_ej *e = &wf_ejs[f]; int32_t v[16]; int igual = 1, peso = -1, llena = wf_nweb > WF_MAXWEB * 3 / 4 && wf_web_vivas() > WF_MAXWEB * 3 / 4;
    for (int i = 0; i < e->n; i++) {
        v[i] = e->df[i]; for (int k = 0; k < n; k++) if (tag[k] == e->tag[i]) v[i] = val[k];
        if (llena && e->mx[i] - e->mn[i] > 400 << 16) v[i] = (v[i] / (50 << 16)) * (50 << 16);      /* quedan pocas: de 50 en 50 */
        if (v[i] < e->mn[i]) v[i] = e->mn[i];
        if (v[i] > e->mx[i]) v[i] = e->mx[i];
        if (v[i] != e->df[i]) igual = 0;
        if (e->tag[i] == 0x77676874u) peso = i;
    }
    if (igual) return f;
    uint32_t key = wf_web_key[f] ^ 0x5A17E995u; for (int i = 0; i < e->n; i++) key = (key ^ (uint32_t)v[i]) * 16777619u ^ key >> 15;
    int c = 0; int64_t lejos = 0;
    for (int i = WF_WEB0; i < WF_WEB0 + wf_nweb; i++) if (wf_base[i] == f && wf_faces[i].ok) {
        if (i != f && !memcmp(wf_ejs[i].v, v, sizeof *v * (size_t)e->n)) return i;
        int64_t q = 0; for (int k = 0; k < e->n; k++) { int64_t x = (int64_t)wf_ejs[i].v[k] - v[k]; q += x < 0 ? -x : x; }
        if (!c || q < lejos) { c = i; lejos = q; }
    }
    uint8_t *o; uint32_t on; int g;
    if (wff_instancia(wf_faces[f].f.d, wf_faces[f].f.len, e->tag, v, e->n, &o, &on) != 0) return c ? c : f;
    if (!(g = wf_web_add(o, on, key, (peso >= 0 ? v[peso] >= 600 << 16 : wf_web_bold[f]) | wf_web_ital[f] << 1))) { kfree(o); return c ? c : f; }
    wf_base[g] = (uint8_t)f; memcpy(wf_ejs[g].v, v, sizeof v); wff_norma(wf_faces[f].f.d, wf_faces[f].f.len, v, wf_ejs[g].c); return g;
}
/* los trozos de una letra hacen un anillo entre las caras de partida */
/* (wf_falta, wf_nfalta y wf_trozos: mas arriba, SOMA_1333) */         /* wf_trozos: cambia al unir (lo guardado con fuentes de respaldo ya no vale) */
void wf_web_une(int a, int b)
{
    if (a < WF_WEB0 || b < WF_WEB0 || a == b || a >= WF_WEB0 + wf_nweb || b >= WF_WEB0 + wf_nweb) return;
    for (int i = wf_sig_c[a], k = 0; i && i != a && k < 256; i = wf_sig_c[i], k++) if (i == b) return;
    uint8_t x = wf_sig_c[a] ? wf_sig_c[a] : (uint8_t)a, y = wf_sig_c[b] ? wf_sig_c[b] : (uint8_t)b; wf_sig_c[a] = y; wf_sig_c[b] = x; wf_trozos++;
}
static inline int wf_webface(int fl) { int f = (fl >> 16) & 0xFF; return (f >= WF_WEB0 && f < WF_WEB0 + wf_nweb && wf_faces[f].ok) ? f : 0; }
/* SOMA_995: la cara web que tiene el signo (la pedida u otro trozo suyo) y su glifo; 0 = ninguna. La deja activa */
static int wf_web_glifo(int fl, uint32_t cp, uint32_t *g)
{
    int f = wf_webface(fl); if (!f) return 0;
    wf_use(f); if ((*g = cp < 256 ? vf_ascii[cp] : vf_lookup(cp))) return f;
    if (cp < 0x80 && cp != ' ') return 0;
    int b = wf_base[f];
    for (int i = wf_sig_c[b], k = 0; i && i != b && k < 256; i = wf_sig_c[i], k++) {
        wf_use(i); if (!(cp < 256 ? vf_ascii[cp] : vf_lookup(cp))) continue;
        int h = wf_web_inst(i, wf_ejs[b].tag, wf_ejs[f].v, wf_ejs[b].n); wf_use(h); if ((*g = cp < 256 ? vf_ascii[cp] : vf_lookup(cp))) return h;
    }
    uint32_t q = (uint32_t)b << 24 | (cp & 0xFFFFFF); for (int i = 0; i < wf_nfalta; i++) if (wf_falta[i] == q) return 0;
    if (wf_nfalta < 512) wf_falta[wf_nfalta++] = q;
    return 0;
}
static inline int wf_real_bold(int face) { return face == 2 || face == 6 || (face >= WF_X0 && face < WF_WEB0 && ((face - WF_X0) & 1)) || (face >= WF_WEB0 && wf_web_bold[face]); }

/* SOMA_517_FUENTES: las familias anadidas. Cara WF_X0 + 2*i (regular) y + 1 (negrita); se cargan la primera vez que se piden. */
int fx_datos(int i, int negrita, const uint8_t **d, uint32_t *n)
{
    *d = 0; *n = 0;
    if (i < 0 || i >= FX_NFAM) return 0;
    if (!strcmp_fx(fx_clave(i), "libserif")) { *d = negrita ? WEB_TTF_SERIFB_PTR : WEB_TTF_SERIF_PTR; *n = negrita ? WEB_TTF_SERIFB_LEN : WEB_TTF_SERIF_LEN; return 1; }
#if FX_HAY_DATOS
    if (negrita && !FX_BLOB[i].b) return 0;
    *d = negrita ? FX_BLOB[i].b : FX_BLOB[i].r; *n = (uint32_t)(negrita ? FX_BLOB[i].bf - FX_BLOB[i].b : FX_BLOB[i].rf - FX_BLOB[i].r);
    return *d != 0;
#else
    return 0;
#endif
}
static int8_t wf_x_state[2 * FX_NFAM];                          /* 0 sin intentar, 1 lista, -1 no hay */
static int wf_x_ready(int i, int negrita)
{
    int k = 2 * i + (negrita ? 1 : 0);
    if (wf_x_state[k] == 0) {
        const uint8_t *d; uint32_t n;
        if (!fx_datos(i, negrita, &d, &n)) wf_x_state[k] = -1;
        else { wf_face_load(WF_X0 + k, d, n); wf_x_state[k] = wf_faces[WF_X0 + k].ok ? 1 : -1; }
    }
    return wf_x_state[k] == 1;
}
static inline int wf_xfam(int fl) { int i = ((fl & WF_XMASK) >> 24) - 1; return i >= 0 && i < FX_NFAM ? i : -1; }   /* caras que ya son negrita (no se engordan) */
static inline int wf_web_arial(int fl) { return (((fl & WF_WEB) && g_wf182_on) || (fl & WF_LIB)) && !(fl & WF_MONO) && wf_arial_ready(); }   /* SOMA_184: WF_LIB = familia Liberation de la interfaz */

/* PARCHE 085: ajustes de fuente de la interfaz */
static int g_ui_mono, g_ui_fam, g_ui_scale = 100; static uint32_t g_ui_gen = 1;
/* SOMA_184: la familia de la interfaz es una de tres (0 DejaVu Sans, 1 DejaVu Sans Mono, 2 Liberation Sans); wf_ui_set conserva la firma antigua */
void wf_ui_set_family(int fam, int scale)
{
    if (scale < 80) scale = 80;
    if (scale > 130) scale = 130;
    if (fam < 0 || (fam > WF_FAM_TECNICA && (fam < WF_FAM_X0 || fam >= WF_FAM_X0 + FX_NFAM))) fam = 0;   /* SOMA_517_FUENTES: + las anadidas */
    if (fam != g_ui_fam || scale != g_ui_scale) { g_ui_fam = fam; g_ui_mono = fam == WF_FAM_MONO; g_ui_scale = scale; g_ui_gen++; }
}
void wf_ui_set(int mono, int scale) { wf_ui_set_family(mono ? WF_FAM_MONO : (g_ui_fam == WF_FAM_MONO ? WF_FAM_SANS : g_ui_fam), scale); }
int wf_ui_family(void) { return g_ui_fam; }
int wf_ui_mono(void) { return g_ui_mono; }
int wf_ui_scale(void) { return g_ui_scale; }
uint32_t wf_ui_gen(void) { return g_ui_gen; }
int wf_ui_px(int px) { return g_ui_scale == 100 ? px : (px * g_ui_scale + 50) / 100; }
static void ui_adj(int *px, int *fl) { if (*fl & WF_RAW) { *fl &= ~WF_RAW; return; } if (g_ui_scale != 100) *px = (*px * g_ui_scale + 50) / 100; if (g_ui_mono) *fl |= WF_MONO; else if (g_ui_fam == WF_FAM_LIBERATION) *fl |= WF_LIB; else if (g_ui_fam == WF_FAM_ORBITAL) *fl |= WF_ORB; else if (g_ui_fam == WF_FAM_TECNICA) *fl |= WF_TEC; else if (g_ui_fam >= WF_FAM_X0 && !(*fl & WF_XMASK)) *fl |= WF_XFAM(g_ui_fam - WF_FAM_X0); }

static int clamp_px(int px) { return px < 5 ? 5 : (px > VF_MAX_EM ? VF_MAX_EM : px); }

__attribute__((weak)) int wff_ejes(const uint8_t *d, uint32_t n, uint32_t *t, int32_t *a, int32_t *b, int32_t *c, int m) { (void)d; (void)n; (void)t; (void)a; (void)b; (void)c; (void)m; return 0; }   /* SOMA_995: lo que no lleva web_wfont.c (el nucleo y varias pruebas) se queda sin variables */
__attribute__((weak)) void wff_norma(const uint8_t *d, uint32_t n, const int32_t *v, int32_t *c) { (void)d; (void)n; (void)v; (void)c; }
__attribute__((weak)) int wff_instancia(const uint8_t *d, uint32_t n, const uint32_t *t, const int32_t *v, int k, uint8_t **o, uint32_t *on) { (void)d; (void)n; (void)t; (void)v; (void)k; (void)o; (void)on; return -1; }
#if defined(WEB_HOST_TEST) && defined(__GNUC__)
/* las pruebas que enlazan esta letra sin el escritorio ni la pantalla: ninguna pinta emoji */
void *malloc(size_t n); void free(void *p);
__attribute__((weak)) void *kmalloc(size_t n) { return malloc(n); }
__attribute__((weak)) void kfree(void *p) { free(p); }
__attribute__((weak)) int font_vec_tiene(uint32_t cp) { (void)cp; return 1; }
__attribute__((weak)) void fb_blit_alpha(int32_t dx, int32_t dy, const uint32_t *src, int32_t sw, int32_t sh, int32_t stride) { (void)dx; (void)dy; (void)src; (void)sw; (void)sh; (void)stride; }
#endif
#include "web_emoji.inc"   /* SOMA_976_EMOJI */
static uint32_t glyph_of(uint32_t cp)
{
    uint32_t g = (cp < 256) ? vf_ascii[cp] : vf_lookup(cp);
    if (g == 0 && cp != '?') g = vf_ascii[(uint8_t)'?'];
    return g;
}
/* SOMA_976, SOMA_1133_CHINO: lo que no tienen las letras del navegador: simbolos, o chino, japones y coreano (14 000 caracteres, que se descomprimen la primera vez
 * que una pagina los usa). Deja puesta la cara y da el glifo; 0 = ninguna lo tiene */
static uint32_t wf_resp(uint32_t cp, int *face)
{
    int c = (cp >= 0x2E80 && cp < 0xFB00) || (cp >= 0xFE30 && cp < 0xFE50) || (cp >= 0xFF00 && cp < 0xFFF0) || (cp >= 0x1100 && cp < 0x1200);
    for (int k = 0; k < 2; k++) { int i = c ? 2 - k : 1 + k; if (i == 2 && !c) break; if (!wf_res(i)) continue; wf_use(WF_R0 + i); uint32_t g = vf_lookup(cp); if (g) { *face = WF_R0 + i; return g; } }
    return 0;
}
/* SOMA_182: elige la cara y el glifo de un codepoint. Con las caras Liberation, los glifos que no tienen (simbolos raros, escrituras
 * que Liberation no cubre) salen de DejaVu. Deja activa la cara elegida y devuelve el glifo (0 = ninguno). */
static uint32_t wf_pick(uint32_t cp, int fl, int *face)
{
    { uint32_t g; int wf = wf_web_glifo(fl, cp, &g); if (wf) { *face = wf; return g; } }   /* SOMA_348_FUENTES_WEB: la fuente de @font-face primero */
    { int xi = wf_xfam(fl);                                      /* SOMA_517_FUENTES: familia anadida (con WF_MONO, solo si es monoespaciada) */
      if (xi >= 0 && (!(fl & WF_MONO) || fx_tipo(xi) == FX_MONO)) {
          int neg = (fl & WF_BOLD) && wf_x_ready(xi, 1);
          if (neg || wf_x_ready(xi, 0)) {
              int want = WF_X0 + 2 * xi + (neg ? 1 : 0);
              wf_use(want);
              uint32_t g = (cp < 256) ? vf_ascii[cp] : vf_lookup(cp);
              if (g) { *face = want; return g; }
          }
      } }
    if ((fl & (WF_ORB | WF_TEC)) && !(fl & WF_MONO)) {          /* SOMA_225: fuente propia; lo que no tenga sale de DejaVu */
        int k = (fl & WF_ORB) ? 0 : 1;
        if (wf_own_ready(k)) {
            wf_use(3 + k);
            uint32_t g = (cp < 256) ? vf_ascii[cp] : vf_lookup(cp);
            if (g) { *face = 3 + k; return g; }
        }
    }
    if (wf_web_serif(fl)) {
        int want = (fl & WF_BOLD) ? 6 : 5;
        wf_use(want);
        uint32_t g = (cp < 256) ? vf_ascii[cp] : vf_lookup(cp);
        if (g) { *face = want; return g; }
    }
    if (wf_web_arial(fl)) {
        int want = (fl & WF_BOLD) ? 2 : 1;
        wf_use(want);
        uint32_t g = (cp < 256) ? vf_ascii[cp] : vf_lookup(cp);
        if (g) { *face = want; return g; }
    }
    if (!wf_init()) { *face = 0; return 0; }                   /* SOMA_225: sin DejaVu no hay respaldo */
    wf_use(0); *face = 0;
    if (cp > 0x2FF && !vf_lookup(cp)) { uint32_t g = wf_resp(cp, face); if (g) return g; *face = 0; wf_use(0); }   /* SOMA_976 */
    return glyph_of(cp);
}

int wf_chino(const char *s, uint32_t n, int fl)
{
    uint32_t i = 0; while (i < n && (uint8_t)s[i] < 0xE1) i++;           /* antes de U+1000 no hay nada de eso */
    for (uint32_t a; i < n && s[i]; i += a) { uint32_t cp = wu_utf8_next(s + i, &a); int f; if (!a) a = 1; if (cp >= 0x1100 && cp < 0xFFF0 && wf_pick(cp, fl, &f) && f == WF_R0 + 2) return 1; }
    return 0;
}
/* SOMA_620_EMOJI: los emoji en color (src/core/emoji.c; en el nucleo. Debiles: el proceso del navegador y las pruebas no los llevan) */
__attribute__((weak)) int emoji_tiene(uint32_t cp);
__attribute__((weak)) void emoji_dibuja(int32_t x, int32_t y, int t, uint32_t cp, uint32_t alfa);
static int wf_emoji(uint32_t cp) { return emoji_tiene && emoji_dibuja && cp >= 0xA9 && emoji_tiene(cp); }
int wf_cp_adv64(uint32_t cp, int px, int fl)
{
    px = clamp_px(px);
    if (cp >= 0xFE00 && cp <= 0xFE0F) return 0;                    /* SOMA_620_EMOJI: selectores de variante */
    if (wf_emoji(cp)) return ((px * 5 + 2) / 4) * 64;
    if (web_letras && cp >= 0x231A && (em_pega(cp) || (em_color(cp) && wf_res(0)))) return em_pega(cp) ? 0 : em_letra(cp) ? em_avance(px) / 2 : em_avance(px);   /* SOMA_976 (suelto; en un texto, wf_sig) */
    /* SOMA_345_NAVEGADOR_REAL: zona de uso privado de Unicode. Ahi ponen sus dibujos las fuentes de iconos (Font Awesome, Material
     * Icons...), que SOMA no carga: salia un "?" en cada pestana, boton y enlace externo (PyPI). Sin la fuente, no ocupa ni se dibuja. */
    if (cp == 0xAD || (cp >= 0x200B && cp <= 0x200F) || (cp >= 0x202A && cp <= 0x202E) || cp == 0x2060 || cp == 0xFEFF) return 0;
    uint32_t wg = 0; if (!wf_web_glifo(fl, cp, &wg)) wg = 0;  /* SOMA_348_FUENTES_WEB: con fuente web, sus glifos (iconos incluidos) */
    /* negrita simulada en una cara web: se engorda el trazo pero no el avance, como Chrome (Skia); con fuentes variables el ancho
     * de verdad de un 599/700 es solo un 1-2 % mayor que el del 400 (Source Serif: 1058 frente a 1046 px en un titular) */
    if (wg) return (int)(((uint64_t)vf_adv((uint32_t)wg) * (uint64_t)px * 64u + vf.upem / 2) / vf.upem);
    if ((cp >= 0xE000 && cp <= 0xF8FF) || cp >= 0xF0000) return 0;
    if (cp >= 0x1100 && (fl & WF_MONO)) { int f; uint32_t g = wf_resp(cp, &f); if (g && f == WF_R0 + 2) return (int)(((uint64_t)vf_adv(g) * (uint64_t)px * 64u + vf.upem / 2) / vf.upem); }      /* SOMA_1133: con letra de maquina, lo suyo: dos huecos no, un cuadrado */
    if ((fl & WF_MONO) && !(wf_xfam(fl) >= 0 && fx_tipo(wf_xfam(fl)) == FX_MONO)) return fl & WF_WEB ? (px * 1233 * 64 + 1024) / 2048 : ((px * 1233 + 1024) / 2048) * 64;   /* SOMA_989: en las webs, sin redondear */
    if (cp == 0xA0) cp = ' ';
    if (!wf_init() && !(fl & (WF_ORB | WF_TEC | WF_XMASK))) return px * 32;
    int face; uint32_t g = wf_pick(cp, fl, &face);
    if (!g) return px * 32;
    int w = (int)(((uint64_t)vf_adv(g) * (uint64_t)px * 64u + vf.upem / 2) / vf.upem);
    if ((fl & WF_BOLD) && !wf_real_bold(face) && face != WF_R0 + 2) w += (px >= 20) ? 64 : 32;
    return w;
}

#include "web_forma.inc"   /* SOMA_996_PARES */
/* SOMA_976_EMOJI: lo que ocupa el siguiente signo (un emoji compuesto es uno) y sus bytes */
int wf_sig(const char *s, uint32_t n, int px, int fl, uint32_t *bytes)
{
    uint32_t adv, cp;
    if (em_quiza(s, n)) {
        uint32_t c[16]; int k, u; uint32_t b = em_grupo(s, n, c, &k), g = em_dibujo(c, k, &u);
        if (g) { if (u < k) { b = 0; for (int i = 0; i < u; i++) { wu_utf8_next(s + b, &adv); b += adv; } } *bytes = b; return em_avance(clamp_px(px)); }
    }
    { const struct wf_run *r = wf_forma(s, n, fl); if (r) { int k = 1; while (k < r->ng && !r->q[k].b) k++; int w = 0; for (int i = 0; i < k; i++) w += fo_av(&r->q[i], clamp_px(px)); *bytes = r->q[0].b ? r->q[0].b : 1; return w; } }   /* SOMA_996 */
    cp = wu_utf8_next(s, &adv); *bytes = adv ? adv : 1; return wf_cp_adv64(cp, px, fl);
}
int wf_width64(const char *s, uint32_t n, int px, int fl)
{
    ui_adj(&px, &fl);
    int w = 0; uint32_t i = 0;
    while (i < n && s[i]) {
        const struct wf_run *r = em_quiza(s + i, n - i) ? 0 : wf_forma(s + i, n - i, fl); if (r) { wf_use(r->face); for (int k = 0; k < r->ng; k++) w += fo_av(&r->q[k], clamp_px(px)); i += r->nb; continue; }   /* SOMA_996 */
        uint32_t adv; w += wf_sig(s + i, n - i, px, fl, &adv); i += adv;
    }
    return w;
}

int wf_width(const char *s, uint32_t n, int px, int fl) { return (wf_width64(s, n, px, fl) + 63) >> 6; }
int wf_ascent(int px) { return (px * 93 + 50) / 100; }
int wf_descent(int px) { return (px * 24 + 50) / 100; }
/* SOMA_967_MAQUETA: lo que sube, lo que baja y el hueco entre lineas, de la tabla hhea de la cara que se va a usar (cada fuente tiene los suyos),
 * redondeados por separado como hace Chrome */
void wf_medidas(int px, int fl, int *a, int *d, int *hueco)
{
    int f = wf_webface(fl), xi = wf_xfam(fl);
    if (!f) { if (xi >= 0 && (!(fl & WF_MONO) || fx_tipo(xi) == FX_MONO) && wf_x_ready(xi, 0)) f = WF_X0 + 2 * xi; else if (!(fl & WF_MONO) && wf_web_serif(fl)) f = 5; else if (!(fl & WF_MONO) && wf_web_arial(fl)) f = 1; }
    if (!f) (void)wf_init();
    const struct vf_font *v = &wf_faces[f].f; int h[3] = { 0, 0, 0 };
    if (wf_faces[f].ok && v->hhea && v->hhea + 10 <= v->len && v->upem) for (int i = 0; i < 3; i++) h[i] = (int16_t)(v->d[v->hhea + 4 + i * 2] << 8 | v->d[v->hhea + 5 + i * 2]);
    if (h[0] <= 0) { *a = wf_web_ascent(px); *d = wf_web_descent(px); *hueco = 0; return; }
    int u = (int)v->upem; *a = (h[0] * px * 2 + u) / (2 * u); *d = (-h[1] * px * 2 + u) / (2 * u); *hueco = h[2] > 0 ? (h[2] * px * 2 + u) / (2 * u) : 0; if (*d < 0) *d = 0;
}
/* SOMA_182: ascenso/descenso del contenido web (Liberation: 0,905 + media holgura; DejaVu: 0,93 / 0,24) */
int wf_web_ascent(int px) { return g_wf182_on && wf_arial_ready() ? (px * 92 + 50) / 100 : wf_ascent(px); }
int wf_web_descent(int px) { return g_wf182_on && wf_arial_ready() ? (px * 23 + 50) / 100 : wf_descent(px); }

static void draw_glyph(int32_t x, int32_t by, struct vf_ce *ce, uint32_t rgb, int alpha, int fl, int px)
{
    if (!ce || !ce->cov) return;
    int32_t gx = x + ce->bx, gy = by + ce->by;
    if (!(fl & WF_ITALIC)) { fb_draw_mask8(gx, gy, ce->cov, ce->w, ce->h, rgb, (uint32_t)alpha); return; }
    int bands = ce->h >= 12 ? 4 : (ce->h >= 6 ? 2 : 1);
    int bh = (ce->h + bands - 1) / bands;
    (void)px;
    for (int r = 0; r < ce->h; r += bh) {
        int hh = (r + bh > ce->h) ? ce->h - r : bh;
        int cy = ce->by + r + hh / 2;                 /* y relativa a la linea base (negativa = arriba) */
        int dx = (-cy * 3) / 16;
        fb_draw_mask8(gx + dx, gy + r, ce->cov + r * ce->w, ce->w, hh, rgb, (uint32_t)alpha);
    }
}

/* SOMA_601_ACCESIBILIDAD: el lector de pantalla (definido en gui_font.c; aqui, debil, para lo que enlaza web_font sin gui_font:
 * el proceso del navegador y las pruebas de anfitrion. SOMA_602 lo arregla: la 601 rompia esas pruebas) */
__attribute__((weak)) void (*acc_texto_hook)(int32_t x, int32_t y, const char *s, uint32_t n) = 0;
int wf_ls;
void wf_draw(int32_t x, int32_t baseline_y, const char *s, uint32_t n, int px, uint32_t rgb, int fl, int alpha)
{
    if (!s || alpha <= 0) return;
    if (acc_texto_hook && alpha > 60) acc_texto_hook(x, baseline_y, s, n);
    ui_adj(&px, &fl);
    px = clamp_px(px);
    int64_t pen = (int64_t)x * 64, pen0 = pen; uint32_t i = 0; int64_t ls = 0;
    int mono_ok = (fl & WF_MONO) && font_vec_available() && !(wf_xfam(fl) >= 0 && fx_tipo(wf_xfam(fl)) == FX_MONO);   /* SOMA_517: mono anadida, con su cara */
    while (i < n && s[i]) {
        uint32_t adv; if (ls) pen = pen0 + (ls >> 4); int64_t p1 = pen;
        if (em_quiza(s + i, n - i)) {                                    /* SOMA_976_EMOJI */
            uint32_t c[16]; int k, u; uint32_t b = em_grupo(s + i, n - i, c, &k), g = em_dibujo(c, k, &u);
            if (g) {
                if (u < k) { b = 0; for (int q = 0; q < u; q++) { wu_utf8_next(s + i + b, &adv); b += adv; } }
                int t = (px * 9 + 4) / 8, a = em_avance(px); if (t > VF_MAX_EM) t = VF_MAX_EM;
                em_pinta((int32_t)((pen + 32) >> 6) + ((a >> 6) - t) / 2, baseline_y + t / 16, t, g, rgb, (uint32_t)(alpha > 255 ? 255 : alpha)); pen += a; i += b; pen0 += pen - p1; ls += wf_ls; continue;
            }
        }
        { const struct wf_run *r = wf_forma(s + i, n - i, fl);              /* SOMA_996: la palabra entera, con su forma */
          if (r && fb_firma) {                                             /* SOMA_1132_FIRMA: que letras, como y donde; con sitio de sobra alrededor */
              int64_t w = 0; uint32_t bo = 0; const struct vf_font *v = &wf_faces[r->face].f; int64_t q0[5] = { pen, (int64_t)px << 32 | (uint32_t)fl, (int64_t)rgb << 32 | (uint32_t)alpha, (int64_t)wf_ls << 32 | (uint32_t)ls, (int64_t)(uintptr_t)v->d + (int64_t)v->len };
              for (int k = 0; k < r->ng; k++) { const struct fo_g *q = &r->q[k]; if (ls && q->b) pen = pen0 + w + (ls >> 4); int a = fo_av(q, px); pen += a; w += a; if (q->b) { if (wf_ls && !wf_nulo(s + i + bo)) ls += wf_ls; bo += q->b; } }
              int gx = (int)(q0[0] >> 6); fb_firma_op(gx - px, baseline_y - px - px / 2, (int)(pen >> 6) - gx + 2 * px, px * 5 / 2, fb_firma_de(fb_firma_de(18, r->q, (size_t)r->ng * sizeof r->q[0]), q0, sizeof q0));
              pen0 += w; i += r->nb; continue;
          }
          if (r) {
              int neg = (fl & WF_BOLD) && !wf_real_bold(r->face), cur = (fl & WF_ITALIC) && !(r->face >= WF_WEB0 && wf_web_ital[r->face]) ? 4 : 0; int64_t w = 0; uint32_t bo = 0;
              for (int k = 0; k < r->ng; k++) {
                  const struct fo_g *q = &r->q[k]; wf_use(r->face); if (ls && q->b) pen = pen0 + w + (ls >> 4);
                  int a = fo_av(q, px), dx = 0, dy = 0; if (q->dx || q->dy) { struct fo_g t = *q; t.ax = q->dx; dx = fo_av(&t, px); t.ax = q->dy; dy = fo_av(&t, px); }
                  int64_t z = (pen + dx + 8) >> 4; int32_t gx = (int32_t)(z >> 2); struct vf_ce *ce = vf_get_fase(q->g, px, (int)(z & 3) | cur);
                  draw_glyph(gx, baseline_y - (dy >> 6), ce, rgb, alpha, fl & ~WF_ITALIC, px); if (neg) draw_glyph(gx + (px >= 20 ? 2 : 1), baseline_y - (dy >> 6), ce, rgb, alpha, fl & ~WF_ITALIC, px);
                  pen += a; w += a; if (q->b) { if (wf_ls && !wf_nulo(s + i + bo)) ls += wf_ls; bo += q->b; }
              }
              pen0 += w; i += r->nb; continue;
          } }
        int nulo = wf_ls && wf_nulo(s + i); uint32_t cp = wu_utf8_next(s + i, &adv); i += adv;
        int a64 = wf_cp_adv64(cp, px, fl);
        int32_t gx = (int32_t)((pen + 32) >> 6);
        int fase = 0;                                        /* SOMA_520_LETRA: la letra donde cae, al cuarto de pixel */
        if (!(fl & WF_MONO)) { int64_t q = (pen + 8) >> 4; gx = (int32_t)(q >> 2); fase = (int)(q & 3); }
        if (a64 && wf_emoji(cp)) {                                   /* SOMA_620_EMOJI: en color, del tamano de la letra */
            int t = (px * 9 + 4) / 8;
            emoji_dibuja((int32_t)((pen + 32) >> 6) + ((a64 >> 6) - t) / 2, baseline_y - (t * 85) / 100, t, cp, (uint32_t)(alpha > 255 ? 255 : alpha));
            pen += a64; pen0 += a64; ls += wf_ls; continue;
        }
        if (cp > 32 && cp != 0xA0 && a64) {
            uint32_t wgl = 0; int wfc = wf_web_glifo(fl, cp, &wgl), webg = wfc != 0;   /* SOMA_348 */
            int cur = 0; if ((fl & WF_ITALIC) && (fl & WF_WEB) && !(wfc && wf_web_ital[wfc])) { cur = 4; }   /* SOMA_976: la cursiva se inclina de verdad, no a bandas */
            if (mono_ok && !webg && !(cp > 0x2FF && web_letras && !font_vec_tiene(cp) && wf_resp(cp, &(int){ 0 }))) {   /* SOMA_976: lo que no tiene la letra de maquina, del respaldo */
                int cel = (px * 1233 + 1024) / 2048; font_vec_draw(gx, baseline_y, cp, rgb | (uint32_t)(alpha & 255) << 24, px, cel, 0);
                if ((fl & WF_BOLD) && (fl & WF_WEB)) font_vec_draw(gx + (px >= 20 ? 2 : 1), baseline_y, cp, rgb | (uint32_t)(alpha & 255) << 24, px, cel, 0);   /* SOMA_989: negrita */
            } else if (wf_init() || (fl & (WF_ORB | WF_TEC | WF_XMASK))) {
                int face; uint32_t g = wf_pick(cp, fl, &face);
                if (g) {
                    struct vf_ce *ce = vf_get_fase(g, px, fase | cur); int fl0 = cur || webg ? fl & ~WF_ITALIC : fl;
                    if ((fl & WF_MONO) && face < WF_NFIX) { int nat = (int)(((uint64_t)vf_adv(g) * (uint64_t)px + vf.upem / 2) / vf.upem); int off = ((a64 >> 6) - nat) / 2; gx += off; }
                    draw_glyph(gx, baseline_y, ce, rgb, alpha, fl0, px);
                    if ((fl & WF_BOLD) && !wf_real_bold(face)) draw_glyph(gx + (px >= 20 ? 2 : 1), baseline_y, ce, rgb, alpha, fl0, px);
                }
            }
        }
        pen += a64; pen0 += a64; if (!nulo) ls += wf_ls;
    }
}
