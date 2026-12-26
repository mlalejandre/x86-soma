/* SOMA_976_EMOJI: emoji en color y letras de respaldo del navegador. Se incluye en web_font.c.
 *
 * Los emoji son dibujos vectoriales (tablas COLR y CPAL: capas de un solo color), asi que se ven bien a cualquier tamano. Un emoji puede ser una serie
 * de codigos (familias, tonos de piel, banderas, teclas): GSUB dice que dibujo le toca. Lo que va junto se mide y se dibuja junto (wf_grupo, wf_sig).
 * Los datos los da src/user/web_letras.c, que solo va en el proceso del navegador: en el nucleo sigue src/core/emoji.c. */
#include "web_wfont.h"
__attribute__((weak)) int web_letras(int i, const uint8_t **d, uint32_t *n);
__attribute__((weak)) int wff_to_sfnt(const uint8_t *in, uint32_t n, uint8_t **out, uint32_t *out_n);
#define WF_R0 (WF_WEB0 + WF_MAXWEB)                                    /* caras de respaldo: 0 emoji, 1 simbolos, 2 chino, japones y coreano */
static int8_t wf_r_state[WF_NRES];
static struct { uint32_t c12, colr, cpal, nb, nl, base, capas, gs; } em;  /* sitios de cada tabla en la fuente de emoji */
static uint32_t tabla(uint32_t tag) { uint32_t n = vf_u16(4); for (uint32_t i = 0; i < n; i++) if (vf_u32(12 + i * 16) == tag) return vf_u32(12 + i * 16 + 8); return 0; }
static void emoji_abre(void)
{
    memset(&em, 0, sizeof em); uint32_t c = tabla(0x636D6170u); if (!c) return;
    for (uint32_t i = 0, n = vf_u16(c + 2); i < n; i++) { uint32_t s = c + vf_u32(c + 4 + i * 8 + 4); if (vf_u16(s) == 12) em.c12 = s; }
    em.colr = tabla(0x434F4C52u); em.cpal = tabla(0x4350414Cu); if (!em.colr || !em.cpal || !em.c12) { em.colr = 0; return; }
    em.nb = vf_u16(em.colr + 2); em.base = em.colr + vf_u32(em.colr + 4); em.capas = em.colr + vf_u32(em.colr + 8); em.nl = vf_u16(em.colr + 12);
    uint32_t g = tabla(0x47535542u); if (!g) return;
    uint32_t ll = g + vf_u16(g + 8); for (uint32_t i = 0, n = vf_u16(ll); i < n; i++) { uint32_t l = ll + vf_u16(ll + 2 + i * 2); if (vf_u16(l) == 4 && vf_u16(l + 4)) { em.gs = l + vf_u16(l + 6); break; } }
}
static int wf_res(int i)                                                /* 1 si esa cara de respaldo esta lista; la abre la primera vez */
{
    if (wf_r_state[i] == 0) {
        wf_r_state[i] = -1; const uint8_t *d; uint32_t n, sn; uint8_t *sf;
        if (web_letras && wff_to_sfnt && wf_init() && web_letras(i, &d, &n) && wff_to_sfnt(d, n, &sf, &sn) == 0) { wf_face_load(WF_R0 + i, sf, sn); if (wf_faces[WF_R0 + i].ok) { wf_r_state[i] = 1; if (i == 0) { emoji_abre(); if (!em.colr) wf_r_state[i] = -1; } } wf_cur = -1; }
    }
    return wf_r_state[i] == 1;
}
static uint32_t em_glifo(uint32_t cp)
{
    uint32_t lo = 0, hi = vf_u32(em.c12 + 12); if (hi > 20000) return 0;
    while (lo < hi) { uint32_t m = (lo + hi) / 2, g = em.c12 + 16 + m * 12; if (cp < vf_u32(g)) hi = m; else if (cp > vf_u32(g + 4)) lo = m + 1; else return vf_u32(g + 8) + cp - vf_u32(g); }
    return 0;
}
/* la serie mas larga que tiene dibujo propio: *k = cuantos glifos gasta */
static uint32_t em_liga(const uint32_t *g, int n, int *k)
{
    *k = 1; if (!em.gs || n < 2 || vf_u16(em.gs) != 1) return g[0];
    uint32_t cov = em.gs + vf_u16(em.gs + 2), f = vf_u16(cov), nc = vf_u16(cov + 2), ix = 0xFFFFFFFFu, lo = 0, hi = nc;
    while (lo < hi) { uint32_t m = (lo + hi) / 2; if (f == 1) { uint32_t v = vf_u16(cov + 4 + m * 2); if (v == g[0]) { ix = m; break; } if (v < g[0]) lo = m + 1; else hi = m; } else { uint32_t r = cov + 4 + m * 6; if (g[0] < vf_u16(r)) hi = m; else if (g[0] > vf_u16(r + 2)) lo = m + 1; else { ix = vf_u16(r + 4) + g[0] - vf_u16(r); break; } } }
    if (ix == 0xFFFFFFFFu || ix >= vf_u16(em.gs + 4)) return g[0];
    uint32_t set = em.gs + vf_u16(em.gs + 6 + ix * 2), r = g[0];
    for (uint32_t i = 0, q = vf_u16(set); i < q; i++) { uint32_t l = set + vf_u16(set + 2 + i * 2); int c = (int)vf_u16(l + 2), j = 1; if (c <= *k || c > n) continue; while (j < c && vf_u16(l + 4 + (uint32_t)(j - 1) * 2) == g[j]) j++; if (j == c) { *k = c; r = vf_u16(l); } }
    return r;
}
/* los que se ven en color sin pedirlo (Emoji_Presentation); los demas de esta zona, solo con el selector FE0F */
static int em_color(uint32_t c)
{
    if (c >= 0x1F000) return !(c >= 0x1F000 && c < 0x1F170 && c != 0x1F004 && c != 0x1F0CF);
    static const uint16_t T[] = { 0x231A, 0x231B, 0x23E9, 0x23EC, 0x23F0, 0x23F0, 0x23F3, 0x23F3, 0x25FD, 0x25FE, 0x2614, 0x2615, 0x2648, 0x2653, 0x267F, 0x267F, 0x2693, 0x2693, 0x26A1, 0x26A1, 0x26AA, 0x26AB, 0x26BD, 0x26BE, 0x26C4, 0x26C5, 0x26CE, 0x26CE, 0x26D4, 0x26D4,
        0x26EA, 0x26EA, 0x26F2, 0x26F3, 0x26F5, 0x26F5, 0x26FA, 0x26FA, 0x26FD, 0x26FD, 0x2705, 0x2705, 0x270A, 0x270B, 0x2728, 0x2728, 0x274C, 0x274C, 0x274E, 0x274E, 0x2753, 0x2755, 0x2757, 0x2757, 0x2795, 0x2797, 0x27B0, 0x27B0, 0x27BF, 0x27BF, 0x2B1B, 0x2B1C, 0x2B50, 0x2B50, 0x2B55, 0x2B55 };
    if (c < 0x231A || c > 0x2B55) return 0;
    for (unsigned i = 0; i < sizeof T / sizeof *T; i += 2) if (c >= T[i] && c <= T[i + 1]) return 1;
    return 0;
}
static inline int em_pega(uint32_t c) { return (c >= 0xFE00 && c <= 0xFE0F) || (c >= 0x1F3FB && c <= 0x1F3FF) || c == 0x20E3 || (c >= 0xE0020 && c <= 0xE007F); }
static inline int em_letra(uint32_t c) { return c >= 0x1F1E6 && c <= 0x1F1FF; }   /* media bandera */
/* Un grupo: lo que se ve como un solo signo. Devuelve sus bytes; cps, hasta 16 codigos */
static uint32_t em_grupo(const char *s, uint32_t n, uint32_t *cps, int *nc)
{
    uint32_t a, i, c = wu_utf8_next(s, &a); int k = 0; i = a ? a : 1; cps[k++] = c; *nc = 1;
    if ((c < 0x203C && c != 0xA9 && c != 0xAE && c != '#' && c != '*' && !(c >= '0' && c <= '9')) || i >= n) return i;
    if (em_letra(c)) { uint32_t d = wu_utf8_next(s + i, &a); if (em_letra(d) && i + a <= n) { cps[k++] = d; i += a; } *nc = k; return i; }
    while (i < n && k < 16) {
        uint32_t d = wu_utf8_next(s + i, &a); if (!a || i + a > n) break;
        if (em_pega(d)) { cps[k++] = d; i += a; continue; }
        if (d == 0x200D && i + a < n && c >= 0x2190) { uint32_t b, e = wu_utf8_next(s + i + a, &b); if (e < 0x2190 || i + a + b > n) break; cps[k++] = d; if (k < 16) cps[k++] = e; i += a + b; continue; }
        break;
    }
    if (k > 1 && c < 0x100 && c != 0xA9 && c != 0xAE && cps[k - 1] != 0x20E3) { (void)wu_utf8_next(s, &a); *nc = 1; return a; }
    *nc = k; return i;
}
uint32_t wf_grupo(const char *s, uint32_t n) { uint32_t c[16]; int k; if (!n) return 0; if ((uint8_t)s[0] < 0x80 && (n < 2 || (uint8_t)s[1] < 0x80)) return 1; return em_grupo(s, n, c, &k); }
/* el dibujo de un grupo (0 = no es un emoji); *todo = 0 si solo cubre el primer codigo y sus adornos */
static uint32_t em_dibujo(const uint32_t *c, int n, int *gasta)
{
    int vs = n > 1 && c[1] == 0xFE0F, tx = n > 1 && c[1] == 0xFE0E; *gasta = n; if (tx || (!vs && !em_color(c[0]) && !(n > 1 && c[n - 1] == 0x20E3) && !(n > 1 && c[1] == 0x200D))) return 0;
    if (!wf_res(0)) return 0;
    wf_use(WF_R0); uint32_t g[16]; int ix[16], k = 0;
    for (int i = 0; i < n; i++) { if (c[i] == 0xFE0F || c[i] == 0xFE0E) continue; uint32_t q = em_glifo(c[i]); if (!q) { if (!i) return 0; break; } ix[k] = i; g[k++] = q; }
    if (!k) return 0;
    int u; uint32_t r = em_liga(g, k, &u);
    if (u == 1 && k > 1) {                                                /* puede que la fuente quiera el selector en la serie */
        k = 0; for (int i = 0; i < n; i++) { uint32_t q = em_glifo(c[i]); if (!q) break; ix[k] = i; g[k++] = q; } r = em_liga(g, k, &u);
    }
    *gasta = u < k ? ix[u] : n; if (*gasta < 1) *gasta = 1;
    while (*gasta < n && (em_pega(c[*gasta]) || c[*gasta] == 0x200D)) (*gasta)++;
    return r;
}
/* cache de dibujos ya compuestos */
#define EMC_N 160
static struct { uint32_t g; int t, l; uint32_t *px; uint32_t uso; } emc[EMC_N]; static uint32_t emc_reloj;
static void em_pinta(int32_t x, int32_t y, int t, uint32_t g, uint32_t rgb, uint32_t alfa)   /* y: la linea base */
{
    int k = -1, v = 0; for (int i = 0; i < EMC_N; i++) { if (emc[i].px && emc[i].g == g && emc[i].t == t) { k = i; break; } if (emc[v].px && (!emc[i].px || emc[i].uso < emc[v].uso)) v = i; }
    int l = t + t / 8 + 4, ba = t * 15 / 16 + 1;                           /* lado del cuadro y donde cae la linea base */
    if (k < 0) {
        if (emc[v].px && emc[v].l != l) { kfree(emc[v].px); emc[v].px = 0; }
        if (!emc[v].px) { emc[v].px = (uint32_t *)kmalloc((size_t)l * (size_t)l * 4u); if (!emc[v].px) return; }
        uint32_t *px = emc[v].px; memset(px, 0, (size_t)l * (size_t)l * 4u); emc[v].g = g; emc[v].t = t; emc[v].l = l; k = v; wf_use(WF_R0);
        uint32_t lo = 0, hi = em.nb, b = 0; while (lo < hi) { uint32_t m = (lo + hi) / 2, e = vf_u16(em.base + m * 6); if (e == g) { b = em.base + m * 6; break; } if (e < g) lo = m + 1; else hi = m; }
        uint32_t p0 = b ? vf_u16(b + 2) : 0, nc = b ? vf_u16(b + 4) : 1, pal = em.cpal + vf_u32(em.cpal + 8) + vf_u16(em.cpal + 12) * 4;
        for (uint32_t i = 0; i < nc && p0 + i <= em.nl; i++) {
            uint32_t gl = b ? vf_u16(em.capas + (p0 + i) * 4) : g, ci = b ? vf_u16(em.capas + (p0 + i) * 4 + 2) : 0xFFFF; uint32_t c = ci == 0xFFFF ? 0xFF000000u | rgb : (uint32_t)vf_u8(pal + ci * 4 + 3) << 24 | vf_u8(pal + ci * 4 + 2) << 16 | vf_u8(pal + ci * 4 + 1) << 8 | vf_u8(pal + ci * 4);
            struct vf_ce *e = vf_get(gl, t); if (!e || !e->cov) continue;
            for (int yy = 0; yy < e->h; yy++) for (int xx = 0; xx < e->w; xx++) {
                int X = xx + e->bx + 2, Y = yy + e->by + ba; uint32_t a = e->cov[yy * e->w + xx]; if (!a || X < 0 || Y < 0 || X >= l || Y >= l) continue;
                a = a * (c >> 24) / 255; uint32_t *q = &px[Y * l + X], d = *q, da = d >> 24, oa = a + da * (255 - a) / 255; if (!oa) continue;
                uint32_t o = oa << 24; for (int s = 0; s < 24; s += 8) o |= ((((c >> s) & 255) * a + ((d >> s) & 255) * (da * (255 - a) / 255)) / oa) << s;
                *q = o;
            }
        }
    }
    emc[k].uso = ++emc_reloj;
    if (alfa >= 255) { fb_blit_alpha(x - 2, y - ba, emc[k].px, l, l, l); return; }
    uint32_t *tmp = (uint32_t *)kmalloc((size_t)l * (size_t)l * 4u); if (!tmp) return;
    for (int i = 0; i < l * l; i++) { uint32_t p = emc[k].px[i]; tmp[i] = ((p >> 24) * alfa / 255) << 24 | (p & 0xFFFFFFu); }
    fb_blit_alpha(x - 2, y - ba, tmp, l, l, l); kfree(tmp);
}
static inline int em_quiza(const char *s, uint32_t n) { uint8_t a = (uint8_t)s[0]; return web_letras && (a >= 0xE2 || a == 0xC2 || (a < 0x80 && n > 1 && (uint8_t)s[1] >= 0xE2 && (a == '#' || a == '*' || (a >= '0' && a <= '9')))); }
static inline int em_avance(int px) { return ((px * 5 + 2) / 4) * 64; }
