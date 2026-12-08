/* SOMA_517_FUENTES: las 14 familias anadidas (fuentes_lista.h). Se compila como test_font_184 (gui_font.c con -DSOMA_FONT_HOST_TEST,
 * web_font.c y soma_fonts.c); los bytes de las fuentes los incrusta web_font.c (web_fuentes_extra.h).
 * Comprueba: cada cara se lee con el lector TrueType de SOMA y TODOS sus glifos del espanol (y del latin de Europa) cargan y se
 * rasterizan sin pasarse de los limites; la negrita es otra cara; el escritorio, el editor y la interfaz las usan; sin el catalogo
 * ampliado (soma.sysfont=off) no aparecen; la busqueda por nombre; y que el suavizado tiene mas niveles que antes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "gui_font.h"
#include "web_font.h"
#include "fuentes_lista.h"
/* SOMA_642_GCC15: declarada antes de vfont.h (gcc 14 y posteriores no admiten declaraciones implicitas); la imitacion va abajo */
void fb_draw_mask8(int32_t x, int32_t y, const uint8_t *mask, int32_t w, int32_t h, uint32_t rgb, uint32_t alpha);
#include "fonts/vfont.h"                 /* una copia propia del lector, para mirar cada cara por dentro */

int g_wf182_on = 1;
extern int g_sysfont_off;

static int m_w, m_h, m_calls; static uint32_t m_sum; static int m_niveles;
void fb_draw_mask8(int32_t x, int32_t y, const uint8_t *mask, int32_t w, int32_t h, uint32_t rgb, uint32_t alpha)
{
    (void)x; (void)y; (void)rgb; (void)alpha;
    m_calls++; m_w = w; m_h = h;
    uint32_t s = 2166136261u; uint8_t visto[256] = {0}; int nv = 0;
    for (int i = 0; i < w * h; i++) { s ^= mask[i]; s *= 16777619u; if (!visto[mask[i]]) { visto[mask[i]] = 1; nv++; } }
    m_sum = s; if (nv > m_niveles) m_niveles = nv;
}
void fb_draw_glyph8(int32_t x, int32_t y, const uint8_t *g, uint32_t fg, int sc) { (void)x; (void)y; (void)g; (void)fg; (void)sc; m_calls++; }
void fb_draw_glyph8_nodmg(int32_t x, int32_t y, const uint8_t *g, uint32_t fg, int sc) { (void)x; (void)y; (void)g; (void)fg; (void)sc; m_calls++; }
void fb_damage(int32_t x, int32_t y, int32_t w, int32_t h) { (void)x; (void)y; (void)w; (void)h; }
void fb_fill_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
void *kmalloc(size_t n) { return calloc(1, n ? n : 1); }
void kfree(void *p) { free(p); }

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* lo que tiene que tener cada cara: ASCII, Latin-1 (acentos, enes, cedillas, signos de apertura) y la puntuacion tipografica */
static const uint32_t IMPRESCINDIBLES[] = { 0xE1, 0xE9, 0xED, 0xF3, 0xFA, 0xC1, 0xC9, 0xCD, 0xD3, 0xDA, 0xF1, 0xD1, 0xFC, 0xDC, 0xBF, 0xA1, 0xE7, 0xC7,
                                            0xAA, 0xBA, 0xAB, 0xBB, 0xB7, 0x20AC, 0x2014, 0x2013, 0x201C, 0x201D, 0x2018, 0x2019, 0x2026, 0xE0, 0xE8, 0xF2,
                                            0x152, 0x153, 0x160, 0x17D };

static int glifo_ok(uint32_t cp, int px, int *sin_glifo)
{
    uint32_t g = cp < 256 ? vf_ascii[cp] : vf_lookup(cp);
    if (!g) { (*sin_glifo)++; return 1; }
    vf_np = 0; vf_nc = 0;
    if (!vf_load(g, 0)) return 0;                              /* demasiados puntos o contornos para el lector */
    struct vf_ce *ce = vf_get(g, px);
    if (cp > 32 && cp != 0xA0 && vf_np > 0 && (!ce || !ce->cov)) return 0;   /* no cabe en el rasterizador */
    return 1;
}

int main(void)
{
    g_sysfont_off = 0;
    CHECK(fx_n() == FX_NFAM && FX_NFAM == 14, "familias: %d", fx_n());

    /* ---------------- cada cara, por dentro ---------------- */
    int caras = 0; uint32_t bytes = 0;
    for (int i = 0; i < FX_NFAM; i++) {
        for (int neg = 0; neg < 2; neg++) {
            const uint8_t *d; uint32_t n;
            int hay = fx_datos(i, neg, &d, &n);
            if (neg && !fx_con_negrita(i)) { CHECK(!hay, "%s: dice que no tiene negrita pero da datos", fx_nombre(i)); continue; }
            CHECK(hay && n > 4096, "%s%s: sin datos", fx_nombre(i), neg ? " negrita" : "");
            if (!hay) continue;
            caras++; bytes += n;
            vf_face = (uint32_t)(100 + caras);
            CHECK(vfont_init(d, n), "%s%s: el lector TrueType no la abre", fx_nombre(i), neg ? " negrita" : "");
            int sin = 0, malos = 0;
            for (uint32_t cp = 0x20; cp < 0x7F; cp++) { int s0 = sin; if (!glifo_ok(cp, 18, &sin)) malos++; if (sin != s0) printf("  %s: falta U+%04X\n", fx_nombre(i), cp); }
            for (unsigned k = 0; k < sizeof IMPRESCINDIBLES / sizeof IMPRESCINDIBLES[0]; k++) { int s0 = sin; if (!glifo_ok(IMPRESCINDIBLES[k], 18, &sin)) malos++; if (sin != s0) printf("  %s: falta U+%04X\n", fx_nombre(i), IMPRESCINDIBLES[k]); }
            int raros = 0; for (uint32_t cp = 0xA0; cp < 0x180; cp++) if (!glifo_ok(cp, 64, &raros)) malos++;   /* grande: el limite de VR_MAX_DIM (los que no tenga, de DejaVu) */
            CHECK(malos == 0, "%s%s: %d glifos no cargan o no se rasterizan", fx_nombre(i), neg ? " negrita" : "", malos);
            CHECK(sin == 0 || fx_tipo(i) == FX_ROTULO, "%s%s: le faltan %d glifos basicos", fx_nombre(i), neg ? " negrita" : "", sin);
        }
    }
    printf("  %d caras, %u KB\n", caras, bytes / 1024);
    CHECK(caras == 26, "caras: %d", caras);

    /* ---------------- la interfaz y los documentos (web_font.c) ---------------- */
    const char *t = "El ping\xc3\xbcino \xc3\x91" "and\xc3\xba \xc2\xbf" "comi\xc3\xb3 m\xc3\xa1s? 0123 \xe2\x82\xac";
    uint32_t tn = (uint32_t)strlen(t);
    int w_dj = wf_width64(t, tn, 16, WF_RAW);
    int distintas = 0;
    for (int i = 0; i < FX_NFAM; i++) {
        int w = wf_width64(t, tn, 16, WF_RAW | WF_XFAM(i)), wb = wf_width64(t, tn, 16, WF_RAW | WF_XFAM(i) | WF_BOLD);
        CHECK(w > 0, "%s: no mide", fx_nombre(i));
        if (w != w_dj) distintas++;
        if (fx_con_negrita(i)) CHECK(wb != w + 32 * 30, "%s: la negrita deberia ser la cara negrita, no la simulada", fx_nombre(i));
        m_calls = 0; wf_draw(10, 40, t, tn, 16, 0xFFFFFF, WF_RAW | WF_XFAM(i), 255);
        CHECK(m_calls >= 25, "%s: dibuja %d glifos", fx_nombre(i), m_calls);
    }
    CHECK(distintas == FX_NFAM, "solo %d familias miden distinto que DejaVu Sans", distintas);
    /* monoespaciadas: todas las letras con el mismo avance */
    for (int i = 0; i < FX_NFAM; i++) if (fx_tipo(i) == FX_MONO) {
        int a = wf_cp_adv64('i', 16, WF_RAW | WF_XFAM(i)), b = wf_cp_adv64('W', 16, WF_RAW | WF_XFAM(i)), c = wf_cp_adv64(0xF1, 16, WF_RAW | WF_XFAM(i) | WF_MONO);
        CHECK(a == b && b == c, "%s: no es monoespaciada (%d %d %d)", fx_nombre(i), a, b, c);
    }
    /* familia de la interfaz */
    wf_ui_set_family(WF_FAM_X0 + 3, 100);
    CHECK(wf_ui_family() == WF_FAM_X0 + 3 && !wf_ui_mono(), "familia de la interfaz: %d", wf_ui_family());
    CHECK(wf_width64(t, tn, 16, 0) == wf_width64(t, tn, 16, WF_RAW | WF_XFAM(3)), "la interfaz no usa la familia elegida");
    CHECK(wf_width64(t, tn, 16, WF_RAW) == w_dj, "el contenido web (WF_RAW) no debe cambiar con la interfaz");
    CHECK(wf_width64(t, tn, 16, WF_XFAM(7)) == wf_width64(t, tn, 16, WF_RAW | WF_XFAM(7)), "una familia pedida a proposito gana a la de la interfaz");
    wf_ui_set_family(WF_FAM_X0 + FX_NFAM, 100); CHECK(wf_ui_family() == WF_FAM_SANS, "familia fuera de rango -> DejaVu Sans");
    wf_ui_set_family(10, 100); CHECK(wf_ui_family() == WF_FAM_SANS, "hueco entre las de siempre y las anadidas");
    wf_ui_set_family(WF_FAM_SANS, 100);

    /* ---------------- el escritorio (catalogo) y el editor (gui_font.c) ---------------- */
    CHECK(font_get_count() == FONT_COUNT + FX_NFAM, "catalogo: %d", font_get_count());
    CHECK(font_face_total() == FFACE_COUNT + FX_NFAM, "caras del editor: %d", font_face_total());
    CHECK(font_set_by_name("Roboto") && font_face_of(font_get_current()) == FFACE_COUNT, "font_set_by_name(Roboto)");
    CHECK(strstr(font_get_desc(font_get_current()), "Roboto") != 0, "descripcion: %s", font_get_desc(font_get_current()));
    m_calls = 0; font_draw_string(10, 10, "Hola", 0xFFFFFF, 1); struct { int w, h; uint32_t s; } r1 = { m_w, m_h, m_sum }; int c1 = m_calls;
    font_set(FONT_DEJAVU_SANS);
    m_calls = 0; font_draw_string(10, 10, "Hola", 0xFFFFFF, 1);
    CHECK(c1 == 4 && m_calls == 4 && (r1.s != m_sum || r1.w != m_w), "el escritorio con Roboto dibuja como DejaVu Sans");
    for (int i = 0; i < FX_NFAM; i++) {
        int id = font_face_catalog_id(FFACE_COUNT + i);
        CHECK(id == FONT_COUNT + i && font_face_of(id) == FFACE_COUNT + i, "cara %d: ida y vuelta con el catalogo", i);
        CHECK(!strcmp(font_face_name(FFACE_COUNT + i), fx_nombre(i)), "nombre de la cara %d", i);
        CHECK(font_set_by_name(fx_clave(i)) && font_get_current() == FONT_COUNT + i, "font_set_by_name(%s)", fx_clave(i));
        m_calls = 0; font_vec_draw_face(FFACE_COUNT + i, 10, 10, 'g', 0xFFFFFF, font_vec_em(FFACE_COUNT + i, 15), 9, 14);
        CHECK(m_calls == 1, "editor con %s: no dibuja", fx_nombre(i));
    }
    { int seen[FONT_COUNT + FX_NFAM] = {0}, ok = 1; for (int o = 0; o < font_get_count(); o++) { int i = font_get_sorted_id(o); if (i < 0 || i >= font_get_count() || seen[i]++) ok = 0; } CHECK(ok, "listado alfabetico"); }
    font_set(FONT_VECTOR);
    g_sysfont_off = 1;
    CHECK(font_get_count() == 33 && font_face_total() == FFACE_COUNT && !font_set_by_name("roboto"), "soma.sysfont=off: sin las anadidas");
    g_sysfont_off = 0;

    /* ---------------- busqueda por nombre (documentos que llegan de fuera) ---------------- */
    CHECK(fx_busca("Roboto") == 0 && fx_busca("'Gelasio', serif") == 12 && fx_busca("ARCHIVO BLACK") == 7 && fx_busca("crimson") == 11, "fx_busca");
    CHECK(fx_busca("Robotoo") < 0 && fx_busca("Arial") < 0 && fx_busca("Lora") < 0 && fx_busca("") < 0 && fx_busca(0) < 0, "fx_busca: lo que no es");
    for (int i = 0; i < FX_NFAM; i++) CHECK(fx_busca(fx_nombre(i)) == i, "fx_busca(%s)", fx_nombre(i));

    /* ---------------- suavizado: una O grande tiene muchos niveles de gris en el borde ---------------- */
    m_niveles = 0; wf_draw(10, 100, "O", 1, 96, 0xFFFFFF, WF_RAW | WF_XFAM(11), 255);
    CHECK(m_niveles >= 48, "suavizado pobre: %d niveles en una O de 96 px", m_niveles);
    printf("  niveles de gris en el borde de una O de 96 px: %d\n", m_niveles);

    if (fails) { printf("test_fuentes_517: %d fallos de %d comprobaciones\n", fails, checks); return 1; }
    printf("test_fuentes_517: %d comprobaciones, 0 fallos\n", checks);
    return 0;
}
