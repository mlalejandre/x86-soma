#include "gui_font.h"
#include "fb.h"
#include "fonts/font_classic.h"
#include "fonts/font_modern.h"
#include "fonts/font_extra.h"
#include "fonts/font_extra2.h"
#include "fonts/font_extra3.h"
#include "fonts/font_extra4.h"
#include "fonts/vraster.h"
#include "fonts/vfont.h"
#include "fonts/vicon.h"
#include "fonts/vfont_data.h"
#include "fuentes_lista.h"          /* SOMA_517_FUENTES */
/* SOMA_VECTOR_FONTS_PATCH */

struct soma_font_entry {
    const char *name;
    const char *desc;
    const uint8_t (*glyphs)[8];
};

static const struct soma_font_entry SOMA_FONTS[FONT_COUNT] = {
    [FONT_CLASSIC] = { "classic", "Fuente Clasica IBM/BIOS 8x8 (Pixel Art)", font_glyph_classic },
    [FONT_MODERN] = { "modern", "Fuente Moderna Sans-Serif 8x8 (Clean)", font_glyph_modern },
    [FONT_BOLD] = { "bold", "Clasica Negrita 8x8", font_glyph_bold },
    [FONT_MODERN_BOLD] = { "modern-bold", "Moderna Negrita 8x8", font_glyph_modern_bold },
    [FONT_ITALIC] = { "italic", "Clasica Cursiva 8x8", font_glyph_italic },
    [FONT_MODERN_ITALIC] = { "modern-italic", "Moderna Cursiva 8x8", font_glyph_modern_italic },
    [FONT_CAPS] = { "caps", "Clasica Solo Mayusculas 8x8", font_glyph_caps },
    [FONT_MODERN_CAPS] = { "modern-caps", "Moderna Solo Mayusculas 8x8", font_glyph_modern_caps },
    [FONT_BOLD_ITALIC] = { "bold-italic", "Clasica Negrita Cursiva 8x8", font_glyph_bold_italic },
    [FONT_MODERN_BOLD_ITALIC] = { "modern-bold-italic", "Moderna Negrita Cursiva 8x8", font_glyph_modern_bold_italic },
    [FONT_CLASSIC_ZERO] = { "classic-zero", "Clasica con Cero Tachado 8x8", font_glyph_classic_zero },
    [FONT_MODERN_HEAVY] = { "modern-heavy", "Moderna Extra Gruesa 8x8", font_glyph_modern_heavy },
    [FONT_BACKSLANT] = { "backslant", "Clasica Inclinada a la Izquierda 8x8", font_glyph_backslant },
    [FONT_MODERN_BACKSLANT] = { "modern-backslant", "Moderna Inclinada a la Izquierda 8x8", font_glyph_modern_backslant },
    [FONT_LOWER] = { "lower", "Clasica Solo Minusculas 8x8", font_glyph_lower },
    [FONT_MODERN_LOWER] = { "modern-lower", "Moderna Solo Minusculas 8x8", font_glyph_modern_lower },
    [FONT_HYBRID] = { "hybrid", "Hibrida: letras Modernas + simbolos Clasicos 8x8", font_glyph_hybrid },
    [FONT_HYBRID_ALT] = { "hybrid-alt", "Hibrida: letras Clasicas + simbolos Modernos 8x8", font_glyph_hybrid_alt },
    [FONT_ROUNDED] = { "rounded", "Redondeada de Trazo Grueso 8x8", font_glyph_rounded },
    [FONT_ROUNDED_ITALIC] = { "rounded-italic", "Redondeada Cursiva 8x8", font_glyph_rounded_italic },
    [FONT_LCD] = { "lcd", "Display LCD 7 Segmentos 8x8", font_glyph_lcd },
    [FONT_LCD_ITALIC] = { "lcd-italic", "Display LCD Inclinado 8x8", font_glyph_lcd_italic },
    [FONT_LCD_BOLD] = { "lcd-bold", "Display LCD Grueso 8x8", font_glyph_lcd_bold },
    [FONT_SEGOE] = { "segoe", "Sans humanista limpio, inspirado en Segoe UI 8x8", font_glyph_segoe },
    [FONT_ARIAL] = { "arial", "Sans clásico legible, inspirado en Arial 8x8", font_glyph_arial },
    [FONT_VERDANA] = { "verdana", "Sans ancho y abierto, inspirado en Verdana 8x8", font_glyph_verdana },
    [FONT_TAHOMA] = { "tahoma", "Sans compacto, inspirado en Tahoma 8x8", font_glyph_tahoma },
    [FONT_CONSOLAS] = { "consolas", "Monoespaciada técnica, inspirada en Consolas 8x8", font_glyph_consolas },
    [FONT_GEORGIA] = { "georgia", "Serif bitmap, inspirado en Georgia 8x8", font_glyph_georgia },
    [FONT_TREBUCHET] = { "trebuchet", "Sans dinámica, inspirada en Trebuchet MS 8x8", font_glyph_trebuchet },
    [FONT_UBUNTU] = { "ubuntu", "Sans geométrico de trazo marcado, estilo Ubuntu 8x8", font_glyph_ubuntu },
    [FONT_COMIC] = { "comic", "Estilo informal redondeado tipo cómic 8x8", font_glyph_comic },
    [FONT_VECTOR] = { "vector", "Vectorial TrueType: DejaVu Sans Mono, suavizada y escalable", font_glyph_classic },
    [FONT_DEJAVU_SANS] = { "dejavu-sans", "Vectorial TrueType proporcional: DejaVu Sans (la de la interfaz y la web)", font_glyph_classic },
    [FONT_LIBERATION] = { "liberation-sans", "Vectorial TrueType: Liberation Sans, anchos de Arial (la de la web)", font_glyph_classic },
    [FONT_LIBERATION_BOLD] = { "liberation-sans-bold", "Vectorial TrueType: Liberation Sans Negrita", font_glyph_classic },
    [FONT_SOMA_ORBITAL] = { "soma-orbital", "Vectorial propia de SOMA: Orbital, geometrica de trazo uniforme", font_glyph_classic },   /* SOMA_225 */
    [FONT_SOMA_TECNICA] = { "soma-tecnica", "Vectorial propia de SOMA: Tecnica, curvas cuadradas y remates rectos", font_glyph_classic }
};

static int current_font_id = FONT_VECTOR;

/* SOMA_184: soma.sysfont=off (y el modo seguro): el catalogo vuelve a las 33 fuentes de antes del parche (sin DejaVu Sans ni Liberation) */
#if defined(SOMA_FONT_HOST_TEST)
int g_sysfont_off;
int font_sysfont_off(void) { return g_sysfont_off; }
#elif defined(__x86_64__)
int font_sysfont_off(void)
{
    extern int bootinfo_disabled(const char *name);
    static int v = -1; if (v < 0) v = bootinfo_disabled("sysfont") ? 1 : 0;
    return v;
}
#else
int font_sysfont_off(void) { return 0; }
#endif
static int font_n(void) { return font_sysfont_off() ? FONT_DEJAVU_SANS : FONT_COUNT + FX_NFAM; }   /* SOMA_517_FUENTES: + las familias anadidas */
/* SOMA_517_FUENTES: nombre y descripcion de las entradas FONT_COUNT + i (la familia i de fuentes_lista.h) */
static const char *fx_desc(int i)
{
    static char d[FX_NFAM][96]; static uint8_t hecho[FX_NFAM];
    if (i < 0 || i >= FX_NFAM) return "";
    if (!hecho[i]) {
        const char *ps[4] = { "Vectorial TrueType: ", fx_nombre(i), ", ", fx_nota(i) }; int k = 0;
        for (int j = 0; j < 4; j++) for (const char *q = ps[j]; *q && k < 95; q++) d[i][k++] = *q;
        d[i][k] = 0; hecho[i] = 1;
    }
    return d[i];
}

int font_set(int font_id)
{
    if (font_id < 0 || font_id >= font_n()) return 0;
    current_font_id = font_id;
    return 1;
}

int font_set_by_name(const char *name)
{
    if (!name || !*name) return 0;
    for (int i = 0; i < font_n(); ++i) {
        const char *a = name, *b = font_get_name(i);
        int eq = 1;
        while (*a && *b) {
            char ca = (*a >= 'A' && *a <= 'Z') ? (char)(*a + 32) : *a;
            char cb = (*b >= 'A' && *b <= 'Z') ? (char)(*b + 32) : *b;
            if (ca != cb) { eq = 0; break; }
            a++; b++;
        }
        if (eq && *a == '\0' && *b == '\0') {
            current_font_id = i;
            return 1;
        }
    }
    return 0;
}

int font_get_current(void)
{
    return current_font_id;
}

const char *font_get_name(int font_id)
{
    if (font_id < 0 || font_id >= font_n()) return "";
    if (font_id >= FONT_COUNT) return fx_clave(font_id - FONT_COUNT);
    return SOMA_FONTS[font_id].name;
}

const char *font_get_desc(int font_id)
{
    if (font_id < 0 || font_id >= font_n()) return "";
    if (font_id >= FONT_COUNT) return fx_desc(font_id - FONT_COUNT);
    return SOMA_FONTS[font_id].desc;
}

int font_get_count(void)
{
    return font_n();
}

/* Compara nombres ASCII sin distinguir mayúsculas/minúsculas. */
static int font_name_compare(const char *a, const char *b)
{
    while (*a && *b) {
        char ca = (*a >= 'A' && *a <= 'Z') ? (char)(*a + 32) : *a;
        char cb = (*b >= 'A' && *b <= 'Z') ? (char)(*b + 32) : *b;
        if (ca < cb) return -1;
        if (ca > cb) return 1;
        ++a;
        ++b;
    }
    if (*a) return 1;
    if (*b) return -1;
    return 0;
}

/* Devuelve el ID real que ocupa una posición del listado alfabético.
 * Así se ordena `font` sin renumerar IDs ni romper `font <id>`. */
int font_get_sorted_id(int order)
{
    int n = font_n();
    if (order < 0 || order >= n) return -1;
    for (int i = 0; i < n; ++i) {
        int rank = 0;
        for (int j = 0; j < n; ++j) {
            int cmp = font_name_compare(font_get_name(j), font_get_name(i));
            if (cmp < 0 || (cmp == 0 && j < i)) ++rank;
        }
        if (rank == order) return i;
    }
    return -1;
}

const uint8_t *font_get_glyph(char c)
{
    if (c < 32 || c > 126) c = '?';
    return SOMA_FONTS[current_font_id < FONT_COUNT ? current_font_id : FONT_CLASSIC].glyphs[(uint32_t)(c - 32)];
}

static void font_draw_char_bitmap(uint32_t x, uint32_t y, char c, uint32_t fg, int scale)
{
    const uint8_t *glyph = font_get_glyph(c);
    fb_draw_glyph8((int32_t)x, (int32_t)y, glyph, fg, scale);
}


struct soma_u8_dec {
    char base;
    uint8_t mark; /* 0=ninguno, 1=agudo, 2=virgulilla, 3=dieresis, 4=invertido */
    uint8_t bytes;
};

static inline struct soma_u8_dec soma_font_decode_utf8(const char *s)
{
    struct soma_u8_dec r = { '?', 0, 1 };
    uint8_t b1 = (uint8_t)s[0];
    if (b1 < 0x80) {
        r.base = (char)b1;
        r.mark = 0;
        r.bytes = 1;
        return r;
    }
    uint8_t b2 = (uint8_t)s[1];
    if (b1 == 0xC3 && b2) {
        r.bytes = 2;
        switch (b2) {
        case 0xA1: r.base = 'a'; r.mark = 1; return r; /* á */
        case 0xA9: r.base = 'e'; r.mark = 1; return r; /* é */
        case 0xAD: r.base = 'i'; r.mark = 1; return r; /* í */
        case 0xB3: r.base = 'o'; r.mark = 1; return r; /* ó */
        case 0xBA: r.base = 'u'; r.mark = 1; return r; /* ú */
        case 0x81: r.base = 'A'; r.mark = 1; return r; /* Á */
        case 0x89: r.base = 'E'; r.mark = 1; return r; /* É */
        case 0x8D: r.base = 'I'; r.mark = 1; return r; /* Í */
        case 0x93: r.base = 'O'; r.mark = 1; return r; /* Ó */
        case 0x9A: r.base = 'U'; r.mark = 1; return r; /* Ú */
        case 0xB1: r.base = 'n'; r.mark = 2; return r; /* ñ */
        case 0x91: r.base = 'N'; r.mark = 2; return r; /* Ñ */
        case 0xBC: r.base = 'u'; r.mark = 3; return r; /* ü */
        case 0x9C: r.base = 'U'; r.mark = 3; return r; /* Ü */
        default:   break;
        }
    } else if (b1 == 0xC2 && b2) {
        r.bytes = 2;
        switch (b2) {
        case 0xBF: r.base = '?'; r.mark = 4; return r; /* ¿ */
        case 0xA1: r.base = '!'; r.mark = 4; return r; /* ¡ */
        default:   break;
        }
    }
    if ((b1 & 0xE0) == 0xC0) r.bytes = 2;
    else if ((b1 & 0xF0) == 0xE0) r.bytes = 3;
    else if ((b1 & 0xF8) == 0xF0) r.bytes = 4;
    return r;
}

static void soma_draw_glyph_composed(int32_t x, int32_t y, char base, uint8_t mark, uint32_t fg, int scale)
{
    const uint8_t *glyph = font_get_glyph(base);
    uint8_t tmp[8];
    for (int r = 0; r < 8; ++r) {
        tmp[r] = (mark == 4) ? glyph[7 - r] : glyph[r];
    }
    if (mark != 0 && mark != 4 && base == 'i') {
        tmp[0] = 0;
    }
    fb_draw_glyph8_nodmg(x, y, tmp, fg, scale);
    if (!mark || mark == 4) return;

    int32_t s = scale;
    int32_t oy = (base >= 'A' && base <= 'Z') ? y - 2 * s : y;
    switch (mark) {
    case 1:
        fb_fill_rect((uint32_t)(x + 4 * s), (uint32_t)oy, (uint32_t)s, (uint32_t)s, fg);
        fb_fill_rect((uint32_t)(x + 3 * s), (uint32_t)(oy + s), (uint32_t)s, (uint32_t)s, fg);
        break;
    case 2:
        fb_fill_rect((uint32_t)(x + 2 * s), (uint32_t)(oy + s), (uint32_t)s, (uint32_t)s, fg);
        fb_fill_rect((uint32_t)(x + 3 * s), (uint32_t)oy, (uint32_t)s, (uint32_t)s, fg);
        fb_fill_rect((uint32_t)(x + 4 * s), (uint32_t)oy, (uint32_t)s, (uint32_t)s, fg);
        fb_fill_rect((uint32_t)(x + 5 * s), (uint32_t)(oy + s), (uint32_t)s, (uint32_t)s, fg);
        break;
    case 3:
        fb_fill_rect((uint32_t)(x + 2 * s), (uint32_t)(oy + s), (uint32_t)s, (uint32_t)s, fg);
        fb_fill_rect((uint32_t)(x + 5 * s), (uint32_t)(oy + s), (uint32_t)s, (uint32_t)s, fg);
        break;
    default:
        break;
    }
}

static void font_draw_string_bitmap(uint32_t x, uint32_t y, const char *str, uint32_t fg, int scale)
{
    if (!str || scale <= 0) return;
    uint32_t cur_x = x;
    uint32_t cur_y = y;
    uint32_t max_x = x;

    const char *p = str;
    uint32_t line_count = 1;
    uint32_t scan_x = x;

    while (*p) {
        if (*p == '\n') {
            line_count++;
            if (scan_x > max_x) max_x = scan_x;
            scan_x = x;
            p++;
        } else {
            struct soma_u8_dec dec = soma_font_decode_utf8(p);
            scan_x += (uint32_t)(8 * scale);
            p += dec.bytes;
        }
    }
    if (scan_x > max_x) max_x = scan_x;

    fb_damage((int32_t)x, (int32_t)y, (int32_t)(max_x - x), (int32_t)(line_count * 10 * scale));

    p = str;
    while (*p) {
        if (*p == '\n') {
            cur_x = x;
            cur_y += (uint32_t)(10 * scale);
            p++;
            continue;
        }
        struct soma_u8_dec dec = soma_font_decode_utf8(p);
        soma_draw_glyph_composed((int32_t)cur_x, (int32_t)cur_y, dec.base, dec.mark, fg, scale);
        cur_x += (uint32_t)(8 * scale);
        p += dec.bytes;
    }
}



/* ======================================================================
 * SOMA_VECTOR_FONTS_PATCH: capa vectorial (FONT_VECTOR)
 * SOMA_184: varias caras TrueType. La mono (DejaVu Sans Mono) es la de siempre; las demas son las del navegador (DejaVu Sans y
 * Liberation Sans regular/negrita), cuyos bytes viven en web_font.o: una sola copia en el kernel. Cada cara guarda su estado del
 * lector (vf, vf_ascii) y ff_use() lo activa; la cache de glifos distingue las caras (vf_face).
 * ====================================================================== */
extern const uint8_t web_ttf_blob[], web_ttf_blob_end[], web_ttf_sans[], web_ttf_sans_end[], web_ttf_sansb[], web_ttf_sansb_end[];
#define FF_TOTAL (FFACE_COUNT + FX_NFAM)                                    /* SOMA_517_FUENTES: + las familias anadidas (cara FFACE_COUNT + i) */
static struct { struct vf_font f; uint16_t ascii[256]; int8_t state; } ff_tab[FF_TOTAL];   /* state: 0 sin intentar, 1 lista, -1 fallo */
static int ff_cur = -1;
static const int8_t FF_EMK[FFACE_COUNT] = { 12, 11, 12, 12, 11, 12 };       /* em por unidad de escala: las proporcionales (mas anchas que la mono en m, w) apenas desbordan la celda de 8 px */
static const char *const FF_NAME[FFACE_COUNT] = { "DejaVu Sans Mono", "DejaVu Sans", "Liberation Sans", "Liberation Sans Negrita", "SOMA Orbital", "SOMA Tecnica" };
static const int FF_CAT[FFACE_COUNT] = { FONT_VECTOR, FONT_DEJAVU_SANS, FONT_LIBERATION, FONT_LIBERATION_BOLD, FONT_SOMA_ORBITAL, FONT_SOMA_TECNICA };
extern const unsigned char soma_ttf_orbital[], soma_ttf_tecnica[];      /* SOMA_225: soma_fonts.c */
extern const unsigned int soma_ttf_orbital_len, soma_ttf_tecnica_len;

int font_face_of(int font_id)
{
    switch (font_id) {
    case FONT_VECTOR:          return FFACE_MONO;
    case FONT_DEJAVU_SANS:     return FFACE_DEJAVU;
    case FONT_LIBERATION:      return FFACE_LIBERATION;
    case FONT_LIBERATION_BOLD: return FFACE_LIBERATION_BOLD;
    case FONT_SOMA_ORBITAL:    return FFACE_ORBITAL;
    case FONT_SOMA_TECNICA:    return FFACE_TECNICA;
    default:                   return font_id >= FONT_COUNT && font_id < FONT_COUNT + FX_NFAM ? FFACE_COUNT + (font_id - FONT_COUNT) : -1;
    }
}
int font_face_total(void) { return font_sysfont_off() ? FFACE_COUNT : FF_TOTAL; }
int font_face_catalog_id(int face) { return (face >= 0 && face < FFACE_COUNT) ? FF_CAT[face] : (face >= FFACE_COUNT && face < FF_TOTAL) ? FONT_COUNT + (face - FFACE_COUNT) : FONT_VECTOR; }
const char *font_face_name(int face) { return (face >= 0 && face < FFACE_COUNT) ? FF_NAME[face] : (face >= FFACE_COUNT && face < FF_TOTAL) ? fx_nombre(face - FFACE_COUNT) : ""; }
static int ff_emk(int face) { return face >= 0 && face < FFACE_COUNT ? FF_EMK[face] : 12; }
int font_vec_em(int face, int em) { if (face < 0 || face >= FF_TOTAL) face = 0; return (em * ff_emk(face) + 6) / 12; }

static int ff_ready(int face)
{
    if (face < 0 || face >= FF_TOTAL) return 0;
    if (ff_tab[face].state == 0) {
        const uint8_t *d; uint32_t n;
        if (face >= FFACE_COUNT) {                    /* SOMA_517_FUENTES */
            if (!fx_datos(face - FFACE_COUNT, 0, &d, &n)) { ff_tab[face].state = -1; return 0; }
        } else
        switch (face) {
        case FFACE_MONO:   d = vfont_ttf_data;  n = vfont_ttf_len; break;
        case FFACE_DEJAVU: d = web_ttf_blob;    n = (uint32_t)(web_ttf_blob_end - web_ttf_blob); break;
        case FFACE_LIBERATION: d = web_ttf_sans; n = (uint32_t)(web_ttf_sans_end - web_ttf_sans); break;
        case FFACE_ORBITAL: d = soma_ttf_orbital; n = soma_ttf_orbital_len; break;      /* SOMA_225 */
        case FFACE_TECNICA: d = soma_ttf_tecnica; n = soma_ttf_tecnica_len; break;
        default:           d = web_ttf_sansb;   n = (uint32_t)(web_ttf_sansb_end - web_ttf_sansb); break;
        }
        vf_face = (uint32_t)face;
        int ok = vfont_init(d, n);                    /* deja el estado del lector en vf / vf_ascii */
        ff_tab[face].f = vf;
        for (int i = 0; i < 256; i++) ff_tab[face].ascii[i] = vf_ascii[i];
        ff_tab[face].state = ok ? 1 : -1;
        ff_cur = face;
    }
    return ff_tab[face].state == 1;
}
/* activa la cara (y su tamano em por escala); 1 si esta disponible */
static int ff_use(int face)
{
    if (!ff_ready(face)) return 0;
    if (ff_cur != face) {
        vf = ff_tab[face].f;
        for (int i = 0; i < 256; i++) vf_ascii[i] = ff_tab[face].ascii[i];
        vf_face = (uint32_t)face; ff_cur = face;
    }
    vf_emk = ff_emk(face);
    return 1;
}
static int ff_has(uint32_t cp)
{
    uint32_t g = (cp < 256) ? vf_ascii[cp] : vf_lookup(cp);
    return g != 0;
}
/* cara que dibuja un codepoint: la pedida y, si no lo tiene, DejaVu Sans y luego la mono (flechas, simbolos...). -1 = ninguna */
static int ff_pick(int face, uint32_t cp)
{
    int cand[3] = { face, FFACE_DEJAVU, FFACE_MONO };
    for (int i = 0; i < 3; i++) {
        if (i && cand[i] == face) continue;
        if (ff_use(cand[i]) && ff_has(cp)) return cand[i];
    }
    return ff_use(face) ? face : (ff_use(FFACE_MONO) ? FFACE_MONO : -1);
}
/* SOMA_620_EMOJI: los emoji en color (debiles: las pruebas que enlazan gui_font.c sin emoji.c) */
__attribute__((weak)) int emoji_tiene(uint32_t cp);
__attribute__((weak)) void emoji_dibuja(int32_t x, int32_t y, int t, uint32_t cp, uint32_t alfa);
static int ff_emoji(uint32_t cp) { return emoji_tiene && emoji_dibuja && cp >= 0xA9 && emoji_tiene(cp); }
static int ff_em(int face, int scale) { int em = (ff_emk(face) * scale * vf_pct + 50) / 100; return em < 4 ? 4 : em > VF_MAX_EM ? VF_MAX_EM : em; }
static void ff_draw_cp(int face, int32_t x, int32_t y, uint32_t cp, uint32_t fg, int scale)
{
    if (cp >= 0xFE00 && cp <= 0xFE0F) return;
    if (ff_emoji(cp)) { int t = ff_em(face, scale) * 9 / 8; uint32_t a = fg >> 24; emoji_dibuja(x + (8 * scale - t) / 2, y + 8 * scale - (t * 85) / 100, t, cp, a ? a : 255); return; }
    int u = ff_pick(face, cp);
    if (u < 0) return;
    ff_use(u);
    vfont_draw_cp(x, y, cp, fg, scale);
}
/* cara del escritorio si la fuente activa es vectorial (con respaldo a la mono); -1 = mapa de bits */
static int vf_face_now(void)
{
    int face = font_face_of(current_font_id);
    if (face < 0) return -1;
    if (ff_ready(face)) return face;
    return ff_ready(FFACE_MONO) ? FFACE_MONO : -1;
}
static int vf_active(void) { return vf_face_now() >= 0; }
/* SOMA_226_SISTEMA: avance natural de un codepoint en una cara proporcional (px), con el mismo tamano que vfont_draw_cp */
static int ff_adv(int face, uint32_t cp, int scale)
{
    if (cp >= 0xFE00 && cp <= 0xFE0F) return 0;                    /* SOMA_620_EMOJI */
    if (ff_emoji(cp)) return ff_em(face, scale) * 5 / 4;
    int u = ff_pick(face, cp);
    if (u < 0) return 8 * scale;
    ff_use(u);
    uint32_t g = (cp < 256) ? vf_ascii[cp] : vf_lookup(cp);
    if (!g) g = vf_ascii[(uint8_t)'?'];
    if (!g || !vf.upem) return 8 * scale;
    int em = (vf_emk * scale * vf_pct + 50) / 100;
    if (em < 4) em = 4;
    if (em > VF_MAX_EM) em = VF_MAX_EM;
    int a = (int)((vf_adv(g) * (uint32_t)em + vf.upem / 2) / vf.upem);
    return a > 0 ? a : 1;
}
/* dibuja cp con su avance natural a partir de cx (vfont_draw_cp lo centra en una celda de 8*scale) y devuelve el avance */
static int ff_draw_prop(int face, int32_t cx, int32_t cy, uint32_t cp, uint32_t fg, int scale)
{
    int adv = ff_adv(face, cp, scale);
    if (cp > 32) ff_draw_cp(face, cx - (8 * scale - adv) / 2, cy, cp, fg, scale);
    return adv;
}

/* Decodificador UTF-8 -> codepoint */
static uint32_t vf_utf8(const char *s, int *n)
{
    uint8_t b = (uint8_t)s[0];
    if (b < 0x80) { *n = 1; return b; }
    if ((b & 0xE0) == 0xC0 && ((uint8_t)s[1] & 0xC0) == 0x80) {
        *n = 2;
        return ((uint32_t)(b & 0x1F) << 6) | ((uint8_t)s[1] & 0x3Fu);
    }
    if ((b & 0xF0) == 0xE0 && ((uint8_t)s[1] & 0xC0) == 0x80 && ((uint8_t)s[2] & 0xC0) == 0x80) {
        *n = 3;
        return ((uint32_t)(b & 0x0F) << 12) | (((uint32_t)(uint8_t)s[1] & 0x3Fu) << 6)
             | ((uint8_t)s[2] & 0x3Fu);
    }
    if ((b & 0xF8) == 0xF0 && ((uint8_t)s[1] & 0xC0) == 0x80 && ((uint8_t)s[2] & 0xC0) == 0x80
        && ((uint8_t)s[3] & 0xC0) == 0x80) {
        *n = 4;
        return ((uint32_t)(b & 0x07) << 18) | (((uint32_t)(uint8_t)s[1] & 0x3Fu) << 12)
             | (((uint32_t)(uint8_t)s[2] & 0x3Fu) << 6) | ((uint8_t)s[3] & 0x3Fu);
    }
    *n = 1;
    return '?';
}

static void vf_draw_string(uint32_t x, uint32_t y, const char *str, uint32_t fg, int scale)
{
    int face = vf_face_now(); if (face < 0) return;
    uint32_t cx = x, cy = y;
    const char *p = str;
    while (*p) {
        if (*p == '\n') { cx = x; cy += (uint32_t)(10 * scale); p++; continue; }
        int n = 1;
        uint32_t cp = vf_utf8(p, &n);
        if (face != FFACE_MONO) cx += (uint32_t)ff_draw_prop(face, (int32_t)cx, (int32_t)cy, cp, fg, scale);   /* SOMA_226: espaciado natural */
        else { ff_draw_cp(face, (int32_t)cx, (int32_t)cy, cp, fg, scale); cx += (uint32_t)(8 * scale); }
        p += n;
    }
}


void font_draw_char(uint32_t x, uint32_t y, char c, uint32_t fg, int scale)
{
    int face = vf_face_now();
    if (face >= 0) {
        uint32_t cp = ((uint8_t)c >= 32 && (uint8_t)c < 127) ? (uint8_t)c : (uint32_t)'?';
        ff_draw_cp(face, (int32_t)x, (int32_t)y, cp, fg, scale);
        return;
    }
    font_draw_char_bitmap(x, y, c, fg, scale);
}

/* SOMA_226_SISTEMA: ancho en px de un texto con la fuente del escritorio (proporcional si la cara lo es) */
int font_text_width(const char *str, int scale)
{
    if (!str || scale <= 0) return 0;
    int face = vf_face_now(), w = 0;
    if (face < 0 || face == FFACE_MONO) { int n = 0; const char *p = str; while (*p) { int k = 1; if (face >= 0) (void)vf_utf8(p, &k); p += k; n++; } return n * 8 * scale; }
    for (const char *p = str; *p; ) { int k = 1; uint32_t cp = vf_utf8(p, &k); w += ff_adv(face, cp, scale); p += k; }
    return w;
}

void (*acc_texto_hook)(int32_t x, int32_t y, const char *s, uint32_t n);   /* SOMA_601_ACCESIBILIDAD: el lector de pantalla */
void font_draw_string(uint32_t x, uint32_t y, const char *str, uint32_t fg, int scale)
{
    if (!str || scale <= 0) return;
    if (acc_texto_hook) { uint32_t n = 0; while (str[n]) n++; acc_texto_hook((int32_t)x, (int32_t)y + 8 * scale, str, n); }
    if (vf_active()) { vf_draw_string(x, y, str, fg, scale); return; }
    font_draw_string_bitmap(x, y, str, fg, scale);
}

/* SOMA_PARCHE_024_TERM: texto de terminal en rejilla fija */
int font_vec_available(void)
{
    return ff_ready(FFACE_MONO);
}

/* SOMA_184: dibuja con una cara concreta (el editor de texto elige la suya); sin ella, con la mono. Si la cara no tiene el glifo
 * sale de DejaVu Sans o de la mono. */
void font_vec_draw_face(int face, int32_t x, int32_t y, uint32_t cp, uint32_t fg, int em, int cell_w, int baseline)
{
    if (!font_vec_available()) return;
    if (cp >= 0xFE00 && cp <= 0xFE0F) return;                      /* SOMA_620_EMOJI */
    if (ff_emoji(cp)) { int t = em * 9 / 8; uint32_t a = fg >> 24; emoji_dibuja(x + (cell_w - t) / 2, y + baseline - (t * 85) / 100, t, cp, a ? a : 255); return; }
    if (face < 0 || face >= FF_TOTAL) face = FFACE_MONO;
    int u = ff_pick(face, cp);
    if (u < 0) return;
    ff_use(u);
    vfont_draw_em(x, y, cp, fg, em, cell_w, baseline);
}

int font_vec_tiene(uint32_t cp) { int u = ff_pick(FFACE_MONO, cp); return u >= 0 && ff_use(u) && ff_has(cp); }   /* SOMA_976 */
/* el terminal usa siempre la mono, sea cual sea la fuente del escritorio */
void font_vec_draw(int32_t x, int32_t y, uint32_t cp, uint32_t fg, int em, int cell_w, int baseline)
{
    font_vec_draw_face(FFACE_MONO, x, y, cp, fg, em, cell_w, baseline);
}

/* Dibuja una celda bitmap con acentos (seq = 1 byte ASCII o 2 bytes UTF-8) a escala entera. */
void font_bitmap_cell(int32_t x, int32_t y, const char *seq, uint32_t fg, int scale)
{
    struct soma_u8_dec dec = soma_font_decode_utf8(seq);
    soma_draw_glyph_composed(x, y, dec.base, dec.mark, fg, scale < 1 ? 1 : scale);
}

int font_vector_set_size(int percent)
{
    if (percent < 40) percent = 40;
    if (percent > 300) percent = 300;
    vf_pct = percent;
    return vf_pct;
}

int font_vector_get_size(void) { return vf_pct; }

int font_vector_set_contrast(int percent)
{
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    vf_contrast = percent;
    vr_set_contrast(percent);
    vf_cache_flush();
    return vf_contrast;
}

int font_vector_get_contrast(void) { return vf_contrast; }

void vicon_draw(int id, int32_t x, int32_t y, int32_t size, uint32_t color)
{
    if (id < 0 || id >= VICON_COUNT) return;
    if (size < 8) size = 8;
    if (size > VR_MAX_DIM) size = VR_MAX_DIM;
    const uint8_t *m = vi_mask(id, size);
    if (!m) return;
    uint32_t a = color >> 24;
    if (a == 0) a = 255;
    fb_draw_mask8(x, y, m, size, size, color & 0x00FFFFFFu, a);
}


/* ==== SOMA_VECTOR_CELL_PATCH: celdas del escritorio HER en vectorial ==== */
int font_draw_cell_vector(int32_t x, int32_t y, uint8_t base, uint32_t mark,
                          uint32_t col, int sc)
{
    int face = vf_face_now();
    if (sc <= 0 || face < 0) return 0;
    uint32_t cp = base;
    if (mark == 1u) {
        switch (base) {
        case 'a': cp = 0xE1u; break;
        case 'e': cp = 0xE9u; break;
        case 'i': cp = 0xEDu; break;
        case 'o': cp = 0xF3u; break;
        case 'u': cp = 0xFAu; break;
        case 'A': cp = 0xC1u; break;
        case 'E': cp = 0xC9u; break;
        case 'I': cp = 0xCDu; break;
        case 'O': cp = 0xD3u; break;
        case 'U': cp = 0xDAu; break;
        default: break;
        }
    } else if (mark == 2u) {
        if (base == 'n') cp = 0xF1u;
        else if (base == 'N') cp = 0xD1u;
    } else if (mark == 3u) {
        if (base == 'u') cp = 0xFCu;
        else if (base == 'U') cp = 0xDCu;
    } else if (mark == 4u) {
        if (base == '?') cp = 0xBFu;
        else if (base == '!') cp = 0xA1u;
    }
    if (cp < 32u) return 1;
    ff_draw_cp(face, x, y, cp, col, sc);
    return 1;
}
