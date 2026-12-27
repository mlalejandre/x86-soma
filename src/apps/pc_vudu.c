/* SOMA_1221_PC_VOODOO: ver pc_vudu.h. Escrito a partir de la especificacion publica de la SST-1 de 3dfx; ninguna linea es de otro emulador. */
#include "pc_maq.h"
#include "pc_vudu.h"

#define V (&m->vudu)
#define INL static inline __attribute__((always_inline))
/* registros, por numero */
enum { R_ESTADO = 0, R_VAX = 2, R_INI = 8, R_DX = 16, R_DY = 24, R_TRI = 32, R_FVAX = 34, R_FINI = 40, R_FDX = 48, R_FDY = 56, R_FTRI = 64, R_FCP = 65, R_FOG = 66, R_ALFA = 67, R_FBZ = 68, R_LFB = 69,
       R_CLIPX = 70, R_CLIPY = 71, R_NOP = 72, R_LLENA = 73, R_CAMBIA = 74, R_FOGC = 75, R_ZA = 76, R_CROMA = 77, R_PUNTEO = 80, R_C0 = 81, R_C1 = 82, R_PIN = 83, R_PCROMA = 84, R_PZ = 85, R_PALFA = 86, R_POUT = 87,
       R_FOGT = 88, R_INIT4 = 128, R_VRET = 129, R_PORCHE = 130, R_VDIM = 131, R_INIT0 = 132, R_INIT1 = 133, R_INIT2 = 134, R_INIT3 = 135, R_HS = 136, R_VS = 137, R_CLUT = 138, R_DAC = 139,
       R_TMODO = 192, R_TLOD = 193, R_TDET = 194, R_TBASE = 195, R_TREX0 = 199, R_TREX1 = 200, R_NCC0 = 201, R_NCC1 = 213 };
#define CUADRO (PC_HZ / 60)

/* ---------------------------------------------------------------- tablas: el inverso y el logaritmo */
static uint32_t INV[513]; static uint16_t LOG[513]; static uint8_t D4R[16][256], D4G[16][256]; static int hechas;
static uint32_t log_de(uint32_t x)                              /* log2 de x / 2^31 (de 1 a 2), con 8 bits */
{
    uint32_t r = 0; for (int i = 0; i < 9; i++) { uint64_t c = (uint64_t)x * x >> 31; r <<= 1; if (c >> 32) { r |= 1; c >>= 1; } x = (uint32_t)c; } return (r + 1) >> 1;
}
static const uint8_t M4[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
static void tablas(void)
{
    if (hechas) return;
    for (uint32_t i = 0; i <= 512; i++) { uint64_t n = (512ull + i) << 22; INV[i] = (uint32_t)((1ull << 53) / n); LOG[i] = i == 512 ? 256 : (uint16_t)log_de((uint32_t)n); }
    for (uint32_t d = 0; d < 16; d++) for (uint32_t v = 0; v < 256; v++) { uint32_t a = ((v << 1) - (v >> 4) + (v >> 7) + M4[d]) >> 4, b = ((v << 2) - (v >> 4) + (v >> 6) + M4[d]) >> 4; D4R[d][v] = (uint8_t)(a > 31 ? 31 : a); D4G[d][v] = (uint8_t)(b > 63 ? 63 : b); }
    hechas = 1;
}
static uint32_t e5(uint32_t v) { return v << 3 | v >> 2; }
static uint32_t e6(uint32_t v) { return v << 2 | v >> 4; }
static uint32_t de565(uint32_t v) { return e5(v >> 11) << 16 | e6(v >> 5 & 63) << 8 | e5(v & 31); }
static int32_t entre(int32_t v, int32_t a, int32_t b) { return v < a ? a : v > b ? b : v; }
/* un float del programa, a entero con fr bits detras de la coma */
static int32_t de_float(uint32_t f, int fr)
{
    int e = (int)(f >> 23 & 255) - 150 + fr; int64_t v = (f & 0x7FFFFF) | 0x800000; if (!(f >> 23 & 255)) return 0;
    if (e > 30) v = 0x7FFFFFFF; else if (e >= 0) v <<= e; else v = e < -24 ? 0 : v >> -e;
    if (f >> 31) v = -v;
    return (int32_t)(uint32_t)v;
}

/* ---------------------------------------------------------------- texturas */
/* un texel, abierto en 64 bits con sitio entre los colores para multiplicarlos todos a la vez por un peso de 0 a 256 y sumarlos; junto lo vuelve ARGB */
INL uint64_t abre(uint32_t c) { return (c & 0xFF00FFu) | (uint64_t)(c & 0xFF00FF00u) << 24; }
static uint32_t ncc_de(const uint32_t *t, uint32_t i)            /* YIQ: 4 bits de Y, 2 de I y 2 de Q */
{
    int32_t y = (int32_t)(t[i >> 6] >> (8 * (i >> 4 & 3)) & 255), c[3]; const uint32_t p = t[4 + (i >> 2 & 3)], q = t[8 + (i & 3)];
    for (int k = 0; k < 3; k++) { int s = 18 - 9 * k; int32_t a = (int32_t)(p >> s & 511), b = (int32_t)(q >> s & 511); if (a & 256) a -= 512; if (b & 256) b -= 512; c[k] = entre(y + a + b, 0, 255); }
    return 0xFF000000u | (uint32_t)c[0] << 16 | (uint32_t)c[1] << 8 | (uint32_t)c[2];
}
static void tex_prepara(struct pc_vudu *v)
{
    uint32_t tm = v->r[R_TMODO], l = v->r[R_TLOD], f = tm >> 8 & 15, as = l >> 21 & 3, s = 255, t = 255, b = (v->r[R_TBASE] & 0x7FFFF) << 3; v->tex_mal = 0;
    if (l >> 20 & 1) t >>= as; else s >>= as;
    v->niveles = l >> 19 & 1 ? (l >> 18 & 1 ? 0x0AA : 0x155) : 0x1FF;
    for (uint32_t i = 0; i <= 8; i++) {
        v->nv[i].base = b & (PCZ_TEX - 1); v->nv[i].sm = (uint16_t)(s >> i); v->nv[i].tm = (uint16_t)(t >> i);
        if (v->niveles >> i & 1) { uint32_t n = ((s >> i) + 1) * ((t >> i) + 1); if (n < 4) n = 4; b += n << (f >> 3); }
    }
    uint32_t q = tm >> 5 & 1; if ((f & 7) == 1 && v->sucia[q]) { v->sucia[q] = 0; for (uint32_t i = 0; i < 256; i++) v->ncc[q][i] = abre(ncc_de(v->r + (q ? R_NCC1 : R_NCC0), i)); }
    v->tabla = f == 0 ? v->fijas[0] : f == 1 ? v->ncc[q] : f == 2 ? v->fijas[1] : f == 3 ? v->fijas[2] : f == 4 ? v->fijas[3] : f == 5 ? v->pal : f == 8 ? v->fijas[0] : f == 9 ? v->ncc[q] : f == 14 ? v->pal : v->fijas[2];
}
static void fijas(struct pc_vudu *v)
{
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t r = i >> 5, g = i >> 2 & 7, b = i & 3, a = (i >> 4) * 17, k = (i & 15) * 17; r = r << 5 | r << 2 | r >> 1; g = g << 5 | g << 2 | g >> 1; b *= 85;
        v->fijas[0][i] = abre(0xFF000000u | r << 16 | g << 8 | b); v->fijas[1][i] = abre(i * 0x01010101u); v->fijas[2][i] = abre(0xFF000000u | i * 0x010101u); v->fijas[3][i] = abre(a << 24 | k * 0x010101u);
    }
}
INL uint32_t en_tabla(uint64_t x) { return (uint32_t)(x & 0xFF00FFu) | (uint32_t)(x >> 24 & 0xFF00FF00u); }
INL uint64_t texel(const struct pc_vudu *v, uint32_t f, const struct pcz_nivel *n, uint32_t s, uint32_t t)
{
    uint32_t a = t * (n->sm + 1u) + s; if (f < 8) return v->tabla[v->tex[(n->base + a) & (PCZ_TEX - 1)]];
    const uint8_t *p = v->tex + ((n->base + a * 2) & (PCZ_TEX - 2)); uint64_t w = p[0] | (uint32_t)p[1] << 8;
    switch (f) {
    case 10: return w * 0x100010001ull & 0x0000F80007E0001Full;
    case 11: return (w * 0x100010001ull & 0x00007C0003E0001Full) | (w & 0x8000) << 40;
    case 12: return (w * 0x100010001ull & 0x00000F0000F0000Full) | (w & 0xF000) << 40;
    case 13: return abre((uint32_t)((w & 0xFF00) << 16 | (w & 255) * 0x010101u));
    default: return (v->tabla[w & 255] & 0xFFFFFFFFFFull) | (w & 0xFF00) << 40;         /* 8, 9 y 14: el color por la tabla y el alfa aparte */
    }
}
/* x: la suma de cuatro texels por pesos que suman 256 */
INL uint32_t junto(uint32_t f, uint64_t x)
{
    uint32_t r, g, b, a;
    switch (f) {
    case 10: b = (uint32_t)x & 0x1FFF; g = (uint32_t)(x >> 21) & 0x3FFF; r = (uint32_t)(x >> 43); return 0xFF000000u | ((r >> 5) + (r >> 10)) << 16 | ((g >> 6) + (g >> 12)) << 8 | ((b >> 5) + (b >> 10));
    case 11: b = (uint32_t)x & 0x1FFF; g = (uint32_t)(x >> 21) & 0x1FFF; r = (uint32_t)(x >> 42) & 0x1FFF; a = (uint32_t)(x >> 55); return (a - (a >> 8)) << 24 | ((r >> 5) + (r >> 10)) << 16 | ((g >> 5) + (g >> 10)) << 8 | ((b >> 5) + (b >> 10));
    case 12: b = (uint32_t)x & 0xFFF; g = (uint32_t)(x >> 20) & 0xFFF; r = (uint32_t)(x >> 40) & 0xFFF; a = (uint32_t)(x >> 52); return ((a >> 4) + (a >> 8)) << 24 | ((r >> 4) + (r >> 8)) << 16 | ((g >> 4) + (g >> 8)) << 8 | ((b >> 4) + (b >> 8));
    default: return en_tabla(x >> 8 & 0x00FF00FF00FF00FFull);
    }
}

/* ---------------------------------------------------------------- un triangulo, preparado */
struct tri {
    struct pc_vudu *v; uint32_t fcp, fog, alfa, fbz, tm; int32_t lodb, lmin, lmax, bias;
    uint8_t *col, *aux; int32_t x0, x1, y0, y1; uint32_t pin, pout, pz, pcr, pal; int tal, placa, da;
};
struct pto { int32_t r, g, b, a, z; int64_t s, t, w, wt; };      /* lo que se va sumando, en un punto */
enum { K_ALFA = 1, K_BLEND = 2, K_FOG = 4, K_RARO = 8, K_ZYA = 16, K_TODO = 15 };      /* RARO: lo menos corriente, mirado punto por punto; ZYA: la profundidad ya esta escrita */
INL int32_t sat8(int32_t v) { return v & ~255 ? (v < 0 ? 0 : 255) : v; }
INL int32_t col8(int32_t v, int recorta) { v >>= 12; if (recorta) return sat8(v); v &= 0xFFF; return v == 0xFFF ? 0 : v == 0x100 ? 255 : v & 255; }
INL uint32_t w_de(int64_t w)                                     /* W en coma flotante de 4 y 12 bits: 0, lo mas cerca; FFFFh, lo mas lejos */
{
    if (w >> 30) return w < 0 ? 0xFFFF : 0;
    uint32_t t = (uint32_t)w << 2; if (!(t >> 16)) return 0xFFFF;
    uint32_t e = (uint32_t)__builtin_clz(t), f = (e << 12 | ((~t >> (19 - e)) & 0xFFF)); return f < 0xFFFF ? f + 1 : f;
}
INL int compara(uint32_t f, uint32_t a, uint32_t b) { return (int)(f >> (a < b ? 0 : a == b ? 1 : 2) & 1); }
/* la mezcla de dos colores que usan igual la tarjeta de color y la de texturas. m: cero, el propio, el alfa del otro, el alfa propio, y dos que ponen ellas */
INL int32_t junta(int32_t otro, int32_t mio, int32_t mia, uint32_t cero, uint32_t resta, uint32_t inv, uint32_t suma, int32_t f)
{
    int32_t x = cero ? 0 : otro; if (resta) x -= mio;
    x = (x * ((inv ? f : f ^ 255) + 1)) >> 8; if (suma & 1) x += mio; else if (suma & 2) x += mia;
    return sat8(x);
}
/* S/W y T/W, con 8 bits detras de la coma, en puntos del nivel 0; y cuanto sube el nivel por estar lejos */
INL void divide(const struct tri *t, int64_t S, int64_t T, int64_t W, int32_t *s, int32_t *q, int32_t *lod)
{
    if (!(t->tm & 1)) { *s = (int32_t)(S >> 10); *q = (int32_t)(T >> 10); *lod = 0; return; }
    if (__builtin_expect(W <= 0 || W >> 32, 0)) { if (W <= 0 && (t->tm & 8)) { S = T = 0; } W = W <= 0 ? 1 : 0xFFFFFFFF; }
    uint32_t w = (uint32_t)W; int n = __builtin_clz(w); w <<= n; uint32_t i = w >> 22 & 511, r = INV[i] - (((INV[i] - INV[i + 1]) * (w >> 14 & 255)) >> 8);
    *s = (int32_t)(S * (int64_t)r >> (33 - n)); *q = (int32_t)(T * (int64_t)r >> (33 - n)); *lod = (n - 1) * 256 - LOG[i];
}
INL const struct pcz_nivel *nivel(const struct tri *t, int32_t *lod, uint32_t *l, int *filtra)
{
    int32_t d = *lod; int cerca = d <= t->lmin; if (cerca) d = t->lmin; else if (d > t->lmax) d = t->lmax;
    uint32_t k = (uint32_t)d >> 8; if (k > 8) k = 8;
    if (!(t->v->niveles >> k & 1)) k += k < 8 ? 1 : 0u - 1u;
    *lod = d; *l = k; *filtra = (int)(t->tm >> (cerca ? 2 : 1) & 1); return &t->v->nv[k];
}
INL uint32_t muestra(const struct tri *t, const uint32_t f, const struct pcz_nivel *n, uint32_t l, const int filtra, int32_t s, int32_t q)
{
    const struct pc_vudu *v = t->v; const uint32_t tm = t->tm; const int32_t sm = n->sm, sn = n->tm;
    if (!filtra) {
        s >>= 8 + l; q >>= 8 + l; if (tm & 64) s = entre(s, 0, sm); else s &= sm;
        if (tm & 128) q = entre(q, 0, sn); else q &= sn;
        return junto(f, texel(v, f, n, (uint32_t)s, (uint32_t)q) << 8);
    }
    s = (s >> l) - 128; q = (q >> l) - 128; const uint32_t fs = s & 255, ft = q & 255; int32_t s1, q1; s >>= 8; q >>= 8; s1 = s + 1; q1 = q + 1;
    if (tm & 64) { s = entre(s, 0, sm); s1 = entre(s1, 0, sm); } else { s &= sm; s1 &= sm; }
    if (tm & 128) { q = entre(q, 0, sn); q1 = entre(q1, 0, sn); } else { q &= sn; q1 &= sn; }
    const uint32_t w4 = fs * ft >> 8, w2 = fs - w4, w3 = ft - w4, w1 = 256 - fs - w3;
    return junto(f, texel(v, f, n, (uint32_t)s, (uint32_t)q) * w1 + texel(v, f, n, (uint32_t)s1, (uint32_t)q) * w2 + texel(v, f, n, (uint32_t)s, (uint32_t)q1) * w3 + texel(v, f, n, (uint32_t)s1, (uint32_t)q1) * w4);
}
/* lo que hace la unidad con el color: sin otra delante, el otro es cero. Lo corriente es dejarlo como esta (tri.tal) */
static uint32_t unidad(const struct tri *t, uint32_t c, int32_t lod)
{
    const struct pc_vudu *v = t->v; uint32_t k = t->tm >> 12 & 0x1FF, ka = t->tm >> 21 & 0x1FF;
    int32_t a = (int32_t)(c >> 24), rgb[3] = { (int32_t)(c >> 16 & 255), (int32_t)(c >> 8 & 255), (int32_t)(c & 255) }, det = 0, fr = lod & 255;
    if ((k >> 2 & 7) == 4 || (ka >> 2 & 7) == 4) { uint32_t d = v->r[R_TDET]; int32_t mx = (int32_t)(d & 255), bi = (int32_t)(d >> 8 & 63); if (bi & 32) bi -= 64; det = entre(((bi * 64 - lod) << (d >> 14 & 7)) >> 8, 0, mx); }
    uint32_t o = 0; for (int i = 0; i < 3; i++) { uint32_t q2 = k >> 2 & 7; int32_t m = q2 == 1 ? rgb[i] : q2 == 3 ? a : q2 == 4 ? det : q2 == 5 ? fr : 0, e = junta(0, rgb[i], a, k & 1, k >> 1 & 1, k >> 5 & 1, k >> 6 & 3, m); if (k >> 8 & 1) e ^= 255; o = o << 8 | (uint32_t)e; }
    { uint32_t q2 = ka >> 2 & 7; int32_t m = q2 == 1 || q2 == 3 ? a : q2 == 4 ? det : q2 == 5 ? fr : 0, e = junta(0, a, a, ka & 1, ka >> 1 & 1, ka >> 5 & 1, ka >> 6 & 3, m); if (ka >> 8 & 1) e ^= 255; o |= (uint32_t)e << 24; }
    return o;
}
INL uint32_t trex(const struct tri *t, int64_t S, int64_t T, int64_t W, uint32_t x, uint32_t y)
{
    int32_t s, q, lod; uint32_t l; int fi; if (t->placa) return 0x11;                   /* que placa es: revision 1, una unidad de texturas */
    divide(t, S, T, W, &s, &q, &lod); lod += t->lodb + t->bias; if (t->tm & 16) lod += M4[(y & 3) * 4 + (x & 3)] << 4;
    const struct pcz_nivel *n = nivel(t, &lod, &l, &fi); uint32_t c = muestra(t, t->tm >> 8 & 15, n, l, fi, s, q); return t->tal ? c : unidad(t, c, lod);
}
/* del color de la textura al punto en la pantalla. K: lo que hay que hacer; C: la cuenta del color, si es de las corrientes (0: mirarla) */
enum { C_RGB = 0x1FF93 };                                       /* los bits de fbzColorPath que dicen como sale el color */
INL void color(struct tri *t, const struct pto *p, uint32_t x, uint32_t y, uint8_t *dc, uint8_t *da, const uint32_t K, const uint32_t C, uint32_t tx, uint32_t cl, uint32_t z, uint32_t wf)
{
    struct pc_vudu *v = t->v; const uint32_t fbz = t->fbz, fcp = C == 0xFFFFFFFF ? t->fcp : (t->fcp & ~(uint32_t)C_RGB) | C, al = t->alfa; const int rec = (int)(fcp >> 28 & 1), niebla = (K & K_FOG) && (!(K & K_RARO) || (t->fog & 1)), funde = (K & K_BLEND) && (!(K & K_RARO) || (al >> 4 & 1)), alfa = (K & (K_ALFA | K_RARO)) != 0;
    int32_t ir = col8(p->r, rec), ig = col8(p->g, rec), ib = col8(p->b, rec), ia = col8(p->a, rec);
    uint32_t it = (uint32_t)ir << 16 | (uint32_t)ig << 8 | (uint32_t)ib, c0 = v->r[R_C0], c1 = v->r[R_C1], q = fcp & 3, co = q == 0 ? it : q == 1 ? tx : q == 2 ? c1 : cl;
    if ((K & K_RARO) && (fbz & 2) && ((co ^ v->r[R_CROMA]) & 0xFFFFFF) == 0) { t->pcr++; return; }
    q = fcp >> 2 & 3; int32_t ao = q == 0 ? ia : (int32_t)((q == 1 ? tx : q == 2 ? c1 : cl) >> 24);
    if ((K & K_RARO) && (fbz >> 13 & 1) && !(ao & 1)) { t->pal++; return; }
    q = fcp >> 5 & 3; int32_t an = q == 0 ? ia : q == 1 ? (int32_t)(c0 >> 24) : q == 2 ? (rec ? sat8(p->z >> 20) : p->z >> 20 & 255) : sat8((int32_t)(p->w >> 22));
    uint32_t cn = (fcp >> 7 & 1 ? tx >> 31 : fcp >> 4 & 1) ? c0 : it;
    /* el color y el alfa, cada uno con su cuenta */
    int32_t R, G, B, A;
    { uint32_t mr = fcp >> 10 & 7, cz = fcp >> 8 & 1, sb = fcp >> 9 & 1, iv = fcp >> 13 & 1, su = fcp >> 14 & 3; int32_t f = mr == 2 ? ao : mr == 3 ? an : mr == 4 ? (int32_t)(tx >> 24) : 0, lr = (int32_t)(cn >> 16 & 255), lg = (int32_t)(cn >> 8 & 255), lb = (int32_t)(cn & 255);
      R = junta((int32_t)(co >> 16 & 255), lr, an, cz, sb, iv, su, mr == 1 ? lr : mr == 5 ? (int32_t)(tx >> 16 & 255) : f); G = junta((int32_t)(co >> 8 & 255), lg, an, cz, sb, iv, su, mr == 1 ? lg : mr == 5 ? (int32_t)(tx >> 8 & 255) : f); B = junta((int32_t)(co & 255), lb, an, cz, sb, iv, su, mr == 1 ? lb : mr == 5 ? (int32_t)(tx & 255) : f);
      if (fcp >> 16 & 1) { R ^= 255; G ^= 255; B ^= 255; } }
    if (alfa) { uint32_t ma = fcp >> 19 & 7; A = junta(ao, an, an, fcp >> 17 & 1, fcp >> 18 & 1, fcp >> 22 & 1, fcp >> 23 & 3 ? 1 : 0, ma == 1 || ma == 3 ? an : ma == 2 ? ao : ma == 4 ? (int32_t)(tx >> 24) : 0); if (fcp >> 25 & 1) A ^= 255; } else A = 0;
    if (alfa && (al & 1) && !compara(al >> 1 & 7, (uint32_t)A, al >> 24)) { t->pal++; return; }
    int32_t sr = R, sg = G, sb = B;                              /* antes de la niebla, para el modo 15 de la mezcla */
    if (niebla) {
        uint32_t fm = t->fog; int32_t fr = (int32_t)(v->r[R_FOGC] >> 16 & 255), fg = (int32_t)(v->r[R_FOGC] >> 8 & 255), fb = (int32_t)(v->r[R_FOGC] & 255);
        if (fm & 32) { R = sat8(R + fr); G = sat8(G + fg); B = sat8(B + fb); }
        else {
            int32_t k; switch (fm >> 3 & 3) { case 0: { uint32_t i = wf >> 10; k = v->niebla[i] + (int32_t)((v->niebla_d[i] * (wf >> 2 & 255)) >> 10); break; } case 1: k = ia; break; case 2: k = rec ? sat8(p->z >> 20) : p->z >> 20 & 255; break; default: k = sat8((int32_t)(p->w >> 22)); break; }
            if (fm & 2) fr = fg = fb = 0;
            if (!(fm & 4)) { fr -= R; fg -= G; fb -= B; }
            k++; fr = (fr * k) >> 8; fg = (fg * k) >> 8; fb = (fb * k) >> 8;
            if (fm & 4) { R = fr; G = fg; B = fb; } else { R += fr; G += fg; B += fb; }
            R = sat8(R); G = sat8(G); B = sat8(B);
        }
    }
    if (funde) {
        uint32_t d = dc[0] | (uint32_t)dc[1] << 8; int32_t dr = (int32_t)e5(d >> 11), dg = (int32_t)e6(d >> 5 & 63), db = (int32_t)e5(d & 31), D = (fbz >> 18 & 1) && da ? da[0] : 255, a[2][3];
        int32_t s3[3] = { R, G, B }, d3[3] = { dr, dg, db }, n3[3] = { sr, sg, sb };
        for (int k = 0; k < 2; k++) for (int i = 0; i < 3; i++) switch (al >> (8 + 4 * k) & 15) {
            case 1: a[k][i] = A; break; case 2: a[k][i] = k ? s3[i] : d3[i]; break; case 3: a[k][i] = D; break; case 4: a[k][i] = 255; break; case 5: a[k][i] = 255 - A; break; case 6: a[k][i] = 255 - (k ? s3[i] : d3[i]); break;
            case 7: a[k][i] = 255 - D; break; case 15: a[k][i] = k ? n3[i] : A < 255 - D ? A : 255 - D; break; default: a[k][i] = -1; break; }
        R = sat8((R * (a[0][0] + 1) + dr * (a[1][0] + 1)) >> 8); G = sat8((G * (a[0][1] + 1) + dg * (a[1][1] + 1)) >> 8); B = sat8((B * (a[0][2] + 1) + db * (a[1][2] + 1)) >> 8);
        A = sat8((A * ((al >> 16 & 15) == 4 ? 256 : 0) + D * ((al >> 20 & 15) == 4 ? 256 : 0)) >> 8);
    }
    if (fbz >> 9 & 1) {
        uint32_t c; if (fbz >> 8 & 1) { uint32_t d = fbz >> 11 & 1 ? (y & 1) * 4 + (x & 1) : (y & 3) * 4 + (x & 3); c = (uint32_t)D4R[d][R] << 11 | (uint32_t)D4G[d][G] << 5 | D4R[d][B]; } else c = (uint32_t)(R >> 3) << 11 | (uint32_t)(G >> 2) << 5 | (uint32_t)(B >> 3);
        dc[0] = (uint8_t)c; dc[1] = (uint8_t)(c >> 8);
    }
    if ((fbz >> 10 & 1) && da && !(K & K_ZYA)) { uint32_t c = fbz >> 18 & 1 ? (uint32_t)A : z; da[0] = (uint8_t)c; da[1] = (uint8_t)(c >> 8); }
    t->pout++;
}
/* un punto entero. zl, cl: la profundidad y el color que manda el programa (lfb: 1, color; 2, profundidad) */
static __attribute__((noinline)) void punto(struct tri *t, const struct pto *p, uint32_t x, uint32_t y, uint8_t *dc, uint8_t *da, int lfb, uint32_t cl, uint32_t zl)
{
    struct pc_vudu *v = t->v; const uint32_t fbz = t->fbz, fcp = t->fcp; const int rec = (int)(fcp >> 28 & 1), niebla = (int)(t->fog & 1); uint32_t wf = 0, z = 0; t->pin++;
    if (fbz & 4) {                            /* punteado: un patron de 8 x 4, o 32 puntos seguidos que van girando */
        uint32_t st = v->r[R_PUNTEO]; if (fbz >> 12 & 1) { if (!(st >> ((y & 3) << 3 | (~x & 7)) & 1)) return; } else { v->r[R_PUNTEO] = st = st << 1 | st >> 31; if (!(st >> 31)) return; }
    }
    if ((fbz & 0x18) == 0x18 || niebla) wf = w_de(p->w);
    if ((fbz & 0x10) || (fbz & 0x400)) {
        z = lfb & 2 ? zl : fbz & 8 ? wf : rec ? (uint32_t)entre(p->z >> 12, 0, 0xFFFF) : (uint32_t)(((p->z >> 12) & 0xFFFFF) == 0xFFFFF ? 0 : ((p->z >> 12) & 0xFFFFF) == 0x10000 ? 0xFFFF : (p->z >> 12) & 0xFFFF);
        if (fbz >> 16 & 1) z = (uint32_t)entre((int32_t)z + (int16_t)v->r[R_ZA], 0, 0xFFFF);
        if (fbz & 0x10) { uint32_t s = fbz >> 20 & 1 ? v->r[R_ZA] & 0xFFFF : z, d = da ? da[0] | (uint32_t)da[1] << 8 : 0xFFFF; if (!compara(fbz >> 5 & 7, s, d)) { t->pz++; return; } }
    }
    uint32_t tx = 0; if (fcp >> 27 & 1) tx = trex(t, p->s, p->t, p->wt, x, y);
    color(t, p, x, y, dc, da, K_TODO, 0xFFFFFFFF, tx, cl, z, wf);
}
/* una linea, de x0 a x1 (sin el), en tres pasadas: que puntos se ven, el color de su textura y lo demas. Cada una, con un bucle para cada caso corriente */
#define ANCHO 1024
struct linea { uint8_t ve[ANCHO]; uint16_t z[ANCHO], w[ANCHO]; uint32_t tx[ANCHO]; };
static struct linea LIN;
#define AVANZA(p, d) do { (p).r = (int32_t)((uint32_t)(p).r + (uint32_t)(d)[0]); (p).g = (int32_t)((uint32_t)(p).g + (uint32_t)(d)[1]); (p).b = (int32_t)((uint32_t)(p).b + (uint32_t)(d)[2]); (p).a = (int32_t)((uint32_t)(p).a + (uint32_t)(d)[4]); } while (0)
/* la profundidad. Los puntos que pasan; con ya, la deja escrita */
static int32_t fondo(struct tri *t, int32_t z, int64_t w, int32_t n, uint8_t *da, int ya)
{
    const struct pc_vudu *v = t->v; const uint32_t fbz = t->fbz, f = fbz >> 5 & 7, fijo = fbz >> 20 & 1, zc = v->r[R_ZA] & 0xFFFF; const int32_t dz = v->dx[3], mas = fbz >> 16 & 1 ? (int16_t)v->r[R_ZA] : 0; const int rec = (int)(t->fcp >> 28 & 1), prueba = (fbz & 0x10) && da, pw = (fbz & 0x18) == 0x18 || (t->fog & 1) || (fbz & 8); const int64_t dw = v->dx[7]; int32_t si = 0;
    ya = ya && (fbz >> 10 & 1) && da;
    for (int32_t i = 0; i < n; i++, z = (int32_t)((uint32_t)z + (uint32_t)dz), w += dw) {
        uint32_t k, wf = 0; if (pw) { wf = w_de(w); LIN.w[i] = (uint16_t)wf; }
        if (fbz & 8) k = wf; else { int32_t q = z >> 12; k = rec ? (uint32_t)entre(q, 0, 0xFFFF) : (q &= 0xFFFFF) == 0xFFFFF ? 0 : q == 0x10000 ? 0xFFFF : (uint32_t)q & 0xFFFF; }
        if (mas) k = (uint32_t)entre((int32_t)k + mas, 0, 0xFFFF);
        LIN.z[i] = (uint16_t)k; uint32_t pasa = 1;
        if (prueba) { uint32_t s = fijo ? zc : k, d = da[i * 2] | (uint32_t)da[i * 2 + 1] << 8; pasa = f >> (s < d ? 0 : s == d ? 1 : 2) & 1; }
        else if (fbz & 0x10) pasa = (uint32_t)compara(f, fijo ? zc : k, 0xFFFF);
        LIN.ve[i] = (uint8_t)pasa; si += (int32_t)pasa; if (ya && pasa) { da[i * 2] = (uint8_t)k; da[i * 2 + 1] = (uint8_t)(k >> 8); }
    }
    return si;
}
/* el color de la textura de cada punto que se ve. La division, exacta cada ocho puntos y en linea recta entre medias, si W casi no cambia */
#define TEXTURA(nombre, F) static __attribute__((noinline)) void nombre(struct tri *t, int64_t S, int64_t T, int64_t W, int32_t x, int32_t y, int32_t n) \
{ \
    const struct pc_vudu *v = t->v; const uint32_t f = (F) < 15 ? (F) : t->tm >> 8 & 15; const int64_t dS = v->dx[5], dT = v->dx[6], dW = v->wtx; const int32_t suma = t->lodb + t->bias; \
    for (int32_t i = 0; i < n; i += 8, S += dS * 8, T += dT * 8, W += dW * 8) { \
        int32_t k = n - i < 8 ? n - i : 8, s, q, s1, q1, lod, l1; { int32_t j = 0; while (j < k && !LIN.ve[i + j]) j++; if (j == k) continue; } \
        int64_t W1 = W + dW * 8, c = W1 > W ? W1 - W : W - W1; divide(t, S, T, W, &s, &q, &lod); \
        if ((t->tm & 16) || v->exacto || ((t->tm & 1) && (W <= 0 || W1 <= 0 || W >> 30 || c > W >> 5))) { \
            for (int32_t j = 0; j < k; j++) { if (!LIN.ve[i + j]) continue; uint32_t l; int fi; divide(t, S + dS * j, T + dT * j, W + dW * j, &s, &q, &lod); lod += suma; if (t->tm & 16) lod += M4[(y & 3) * 4 + ((x + i + j) & 3)] << 4; const struct pcz_nivel *z = nivel(t, &lod, &l, &fi); uint32_t o = muestra(t, f, z, l, fi, s, q); LIN.tx[i + j] = t->tal ? o : unidad(t, o, lod); } \
            continue; \
        } \
        divide(t, S + dS * 8, T + dT * 8, W1, &s1, &q1, &l1); s1 -= s; q1 -= q; lod = ((lod + l1) >> 1) + suma; uint32_t l; int fi; const struct pcz_nivel *z = nivel(t, &lod, &l, &fi); \
        if (fi) { for (int32_t j = 0; j < k; j++) if (LIN.ve[i + j]) LIN.tx[i + j] = muestra(t, f, z, l, 1, s + (s1 * j >> 3), q + (q1 * j >> 3)); } \
        else for (int32_t j = 0; j < k; j++) if (LIN.ve[i + j]) LIN.tx[i + j] = muestra(t, f, z, l, 0, s + (s1 * j >> 3), q + (q1 * j >> 3)); \
        if (!t->tal) for (int32_t j = 0; j < k; j++) if (LIN.ve[i + j]) LIN.tx[i + j] = unidad(t, LIN.tx[i + j], lod); \
    } \
}
TEXTURA(tx_t, 0) TEXTURA(tx_5, 10) TEXTURA(tx_1, 11) TEXTURA(tx_4, 12) TEXTURA(tx_o, 15)
/* y lo demas */
#define FINAL(nombre, K, C) static __attribute__((noinline)) void nombre(struct tri *t, struct pto p, int32_t x, int32_t y, int32_t n, uint8_t *dc, uint8_t *da) \
{ const int32_t *d = t->v->dx; const int32_t dz = d[3]; const int64_t dw = d[7]; for (int32_t i = 0; i < n; i++, dc += 2, da += 2) { if (LIN.ve[i]) color(t, &p, (uint32_t)(x + i), (uint32_t)y, dc, t->da ? da : 0, K, C, LIN.tx[i], 0, LIN.z[i], LIN.w[i]); AVANZA(p, d); p.z = (int32_t)((uint32_t)p.z + (uint32_t)dz); p.w += dw; } }
/* el color: la textura tal cual, la textura por el del vertice, el del vertice (de dos maneras) y los demas */
#define C_TAL 0x1u
#define C_LUZ (0x1u | 1u << 10 | 1u << 13)
#define C_VER (1u << 8 | 1u << 14)
#define CASOS(n, K) FINAL(n##0, K, C_TAL) FINAL(n##1, K, C_LUZ) FINAL(n##2, K, C_VER) FINAL(n##3, K, 0xFFFFFFFF)
CASOS(fz, K_ZYA) CASOS(fa, K_ALFA) CASOS(fb, K_ALFA | K_BLEND) CASOS(fzn, K_ZYA | K_FOG) CASOS(fan, K_ALFA | K_FOG) CASOS(fbn, K_ALFA | K_BLEND | K_FOG) CASOS(ft, K_TODO)
typedef void (*final_t)(struct tri *, struct pto, int32_t, int32_t, int32_t, uint8_t *, uint8_t *); typedef void (*textura_t)(struct tri *, int64_t, int64_t, int64_t, int32_t, int32_t, int32_t);

static uint32_t alto_en(const struct pc_vudu *v, uint32_t y, uint32_t abajo) { return abajo ? ((v->r[R_INIT3] >> 22) - y) & 1023 : y; }
/* el buffer 0 es el que se ve; el 1, donde se dibuja; el 2, el de profundidad o alfa. 0: no cabe */
static uint8_t *linea_de(const struct pc_vudu *v, uint32_t cual, uint32_t y) { uint32_t o = v->off[cual == 2 ? 2 : (v->delante ^ cual) & 1] + y * v->paso * 2; return o + v->paso * 2 <= PCZ_FB ? v->fb + o : 0; }
static void prepara(struct pc_vudu *v, struct tri *t)
{
    __builtin_memset(t, 0, sizeof *t); t->v = v; t->fcp = v->r[R_FCP]; t->fog = v->r[R_FOG]; t->alfa = v->r[R_ALFA]; t->fbz = v->r[R_FBZ]; t->tm = v->r[R_TMODO];
    t->x1 = 1024; t->y1 = 1024; if (t->fbz & 1) { t->x0 = (int32_t)(v->r[R_CLIPX] >> 16 & 1023); t->x1 = (int32_t)(v->r[R_CLIPX] & 1023); t->y0 = (int32_t)(v->r[R_CLIPY] >> 16 & 1023); t->y1 = (int32_t)(v->r[R_CLIPY] & 1023); }
    if (t->x1 > (int32_t)v->paso) t->x1 = (int32_t)v->paso;
    if (!(t->fcp >> 27 & 1)) return;
    { uint32_t k = t->tm >> 12 & 0x1FF, ka = t->tm >> 21 & 0x1FF; t->tal = (k & 0x1E3) == 0x41 && (ka & 0x1E3) == 0x41; t->placa = (int)(v->r[R_TREX1] >> 18 & 1); }
    if (v->tex_mal || ((t->tm >> 8 & 7) == 1 && v->sucia[t->tm >> 5 & 1])) tex_prepara(v);
    uint32_t l = v->r[R_TLOD]; t->lmin = (int32_t)(l & 63) << 6; t->lmax = (int32_t)(l >> 6 & 63) << 6; t->bias = (int32_t)(l >> 12 & 63); if (t->bias & 32) t->bias -= 64; t->bias *= 64;
    if (t->lmax > 0x800) t->lmax = 0x800;
    if (t->lmin > t->lmax) t->lmin = t->lmax;
    int64_t a = v->dx[5], b = v->dx[6], c = v->dy[5], d = v->dy[6]; uint64_t x = (uint64_t)(a * a) + (uint64_t)(b * b), y = (uint64_t)(c * c) + (uint64_t)(d * d); if (y > x) x = y;
    if (!x) { t->lodb = -0x10000; return; }
    int n = __builtin_clzll(x); uint32_t h = (uint32_t)(x << n >> 32); t->lodb = (((63 - n) * 256 + LOG[h >> 22 & 511]) >> 1) - 18 * 256;
}
static void cuenta(struct pc_vudu *v, const struct tri *t) { v->r[R_PIN] += t->pin; v->r[R_POUT] += t->pout; v->r[R_PZ] += t->pz; v->r[R_PCROMA] += t->pcr; v->r[R_PALFA] += t->pal; v->puntos += t->pin; v->veces++; }
static int32_t arriba(int64_t a, int64_t b) { return (int32_t)(a >= 0 ? (a + b - 1) / b : -(-a / b)); }      /* a / b hacia arriba, b > 0 */
static void triangulo(struct pc_maq *m)
{
#define CUATRO(n) { n##0, n##1, n##2, n##3 }
    static const final_t FIN[7][4] = { CUATRO(fz), CUATRO(fa), CUATRO(fb), CUATRO(fzn), CUATRO(fan), CUATRO(fbn), CUATRO(ft) }; static const textura_t TEX[5] = { tx_t, tx_5, tx_1, tx_4, tx_o };
    struct pc_vudu *v = V; struct tri t; prepara(v, &t); v->tri++;
    int32_t X[3] = { v->v[0], v->v[2], v->v[4] }, Y[3] = { v->v[1], v->v[3], v->v[5] }, ax = X[0], ay = Y[0];
    for (int i = 0; i < 2; i++) for (int j = 0; j < 2 - i; j++) if (Y[j] > Y[j + 1]) { int32_t q = Y[j]; Y[j] = Y[j + 1]; Y[j + 1] = q; q = X[j]; X[j] = X[j + 1]; X[j + 1] = q; }
    int64_t area = (int64_t)(X[1] - X[0]) * (Y[2] - Y[0]) - (int64_t)(X[2] - X[0]) * (Y[1] - Y[0]); if (!area) return;
    /* los puntos cuyo centro cae dentro */
    int32_t ya = arriba(Y[0] - 8, 16), yb = arriba(Y[2] - 8, 16); if (ya < t.y0) ya = t.y0;
    if (yb > t.y1) yb = t.y1;
    uint32_t f = t.tm >> 8 & 15, c4 = t.fcp & C_RGB, al = t.alfa >> 4 & 1, raro = t.fbz & 0x2002, quiere = al || (t.alfa & 1) || (t.fbz >> 18 & 1), con = t.fcp >> 27 & 1, seguido = t.fbz & 4;
    final_t l = FIN[raro ? 6 : (al ? 2 : quiere ? 1 : 0) + (t.fog & 1 ? 3 : 0)][c4 == C_TAL ? 0 : c4 == C_LUZ ? 1 : c4 == C_VER ? 2 : 3]; textura_t tx = TEX[f < 8 ? 0 : f >= 10 && f <= 12 ? f - 9 : 4]; int64_t bx = 0, by = 0; if (t.fcp >> 26 & 1) { bx = 8 - (ax & 15); by = 8 - (ay & 15); }     /* correccion de menos de un punto */
    for (int32_t y = ya; y < yb; y++) {
        int32_t c = y * 16 + 8, i = c < Y[1] ? 0 : 1; if (Y[i + 1] == Y[i]) continue;
        /* el borde largo y el corto, en 1/16; su punto es el primero cuyo centro no queda a la izquierda */
        int64_t d1 = Y[2] - Y[0], d2 = Y[i + 1] - Y[i]; int32_t e1 = arriba((int64_t)(X[2] - X[0]) * (c - Y[0]) + (int64_t)(X[0] - 8) * d1, d1 * 16), e2 = arriba((int64_t)(X[i + 1] - X[i]) * (c - Y[i]) + (int64_t)(X[i] - 8) * d2, d2 * 16);
        int32_t x0 = area > 0 ? e1 : e2, x1 = area > 0 ? e2 : e1; if (x0 < t.x0) x0 = t.x0;
        if (x1 > t.x1) x1 = t.x1;
        if (x0 >= x1) continue;
        uint32_t ly = alto_en(v, (uint32_t)y, t.fbz >> 17 & 1); uint8_t *dc = linea_de(v, (t.fbz >> 14 & 3) == 0 ? 0 : 1, ly), *da = linea_de(v, 2, ly); if (!dc) continue;
        int64_t gx = x0 - (ax >> 4), gy = y - (ay >> 4); struct pto p; int64_t q[8];
        for (int k = 0; k < 8; k++) q[k] = v->ini[k] + gx * v->dx[k] + gy * v->dy[k] + ((bx * v->dx[k] + by * v->dy[k]) >> 4);
        p.r = (int32_t)q[0]; p.g = (int32_t)q[1]; p.b = (int32_t)q[2]; p.z = (int32_t)q[3]; p.a = (int32_t)q[4]; p.s = q[5]; p.t = q[6]; p.w = q[7]; p.wt = v->wt + gx * v->wtx + gy * v->wty + ((bx * v->wtx + by * v->wty) >> 4);
        if (seguido) { const int32_t *d = v->dx; for (int32_t x = x0; x < x1; x++) { punto(&t, &p, (uint32_t)x, (uint32_t)y, dc + x * 2, da ? da + x * 2 : 0, 0, 0, 0); AVANZA(p, d); p.z = (int32_t)((uint32_t)p.z + (uint32_t)d[3]); p.s += d[5]; p.t += d[6]; p.w += d[7]; p.wt += v->wtx; } continue; }     /* con punteado, de uno en uno */
        int32_t n = x1 - x0, si; t.da = da != 0; t.pin += (uint32_t)n; if (!da) da = dc;
        si = fondo(&t, p.z, p.w, n, t.da ? da + x0 * 2 : 0, !raro && !quiere); t.pz += (uint32_t)(n - si); if (!si) continue;
        if (con) { if (t.placa) for (int32_t i = 0; i < n; i++) LIN.tx[i] = 0x11; else tx(&t, p.s, p.t, p.wt, x0, y, n); } else __builtin_memset(LIN.tx, 0, (uint32_t)n * 4);
        l(&t, p, x0, y, n, dc + x0 * 2, da + x0 * 2);
    }
    cuenta(v, &t); m->c.quedan -= (int32_t)(t.pin >> 6);         /* lo que tarda ella no lo gana gratis el procesador */
}
static void llena(struct pc_vudu *v)                            /* fastfill: el rectangulo de recorte, de color1 y zaColor */
{
    struct tri t; prepara(v, &t); uint32_t c = v->r[R_C1], z = v->r[R_ZA] & 0xFFFF, R = c >> 16 & 255, G = c >> 8 & 255, B = c & 255;
    t.x0 = (int32_t)(v->r[R_CLIPX] >> 16 & 1023); t.x1 = (int32_t)(v->r[R_CLIPX] & 1023); t.y0 = (int32_t)(v->r[R_CLIPY] >> 16 & 1023); t.y1 = (int32_t)(v->r[R_CLIPY] & 1023); if (t.x1 > (int32_t)v->paso) t.x1 = (int32_t)v->paso;
    for (int32_t y = t.y0; y < t.y1; y++) {
        uint32_t ly = alto_en(v, (uint32_t)y, t.fbz >> 17 & 1); uint8_t *dc = linea_de(v, (t.fbz >> 14 & 3) == 0 ? 0 : 1, ly), *da = linea_de(v, 2, ly); uint16_t f[4];
        for (uint32_t x = 0; x < 4; x++) { uint32_t d = t.fbz >> 11 & 1 ? ((uint32_t)y & 1) * 4 + (x & 1) : ((uint32_t)y & 3) * 4 + x; f[x] = (uint16_t)(t.fbz >> 8 & 1 ? (uint32_t)D4R[d][R] << 11 | (uint32_t)D4G[d][G] << 5 | D4R[d][B] : R >> 3 << 11 | G >> 2 << 5 | B >> 3); }
        if ((t.fbz >> 9 & 1) && dc) for (int32_t x = t.x0; x < t.x1; x++) __builtin_memcpy(dc + x * 2, &f[x & 3], 2);
        if ((t.fbz >> 10 & 1) && da) for (int32_t x = t.x0; x < t.x1; x++) { da[x * 2] = (uint8_t)z; da[x * 2 + 1] = (uint8_t)(z >> 8); }
        if (t.x1 > t.x0) t.pout += (uint32_t)(t.x1 - t.x0);
    }
    cuenta(v, &t);
}
static uint32_t pendientes(struct pc_maq *m) { struct pc_vudu *v = V; uint64_t t = pcm_ahora(m); while (v->hn && v->hecho[0] <= t) { for (uint32_t i = 1; i < v->hn; i++) v->hecho[i - 1] = v->hecho[i]; v->hn--; } return v->hn; }
static void cambia(struct pc_maq *m, uint32_t d)                 /* lo dibujado se ve ya; que el cambio "ha acabado" se dice en su barrido, que es a lo que esperan los juegos */
{
    struct pc_vudu *v = V; uint32_t n = pendientes(m); uint64_t t = pcm_ahora(m), a = n ? v->hecho[n - 1] : t; v->delante ^= 1; v->veces++;
    if (!(d & 1)) return;
    a = (a / CUADRO + 1 + ((d >> 1 & 255) > 1 ? (d >> 1 & 255) - 1 : 0)) * CUADRO; if (n == 8) n = 7;
    v->hecho[n] = a; v->hn = n + 1;
    if (v->hn > 6) m->c.quedan -= (int32_t)(m->ipms * 4);        /* la cola llena para al procesador */
}

/* ---------------------------------------------------------------- la memoria de imagen, a mano */
static uint32_t orden_color(uint32_t c, uint32_t o)             /* a ARGB */
{
    switch (o) { case 1: return (c & 0xFF00FF00u) | (c & 255) << 16 | (c >> 16 & 255); case 2: return c >> 8 | c << 24; case 3: return __builtin_bswap32(c); default: return c; }
}
static void lfb_e(struct pc_maq *m, uint32_t o, uint32_t d, int n)
{
    struct pc_vudu *v = V; uint32_t lm = v->r[R_LFB], f = lm & 15, x, y, c[2] = { 0, 0 }, z[2], hay = 0, k = 2; if (n == 1) return;
    if (lm >> 12 & 1) d = __builtin_bswap32(d);
    if (lm >> 11 & 1) d = d << 16 | d >> 16;
    z[0] = z[1] = v->r[R_ZA] & 0xFFFF; uint32_t q = lm >> 9 & 3, invert = q & 1;
    if (f <= 2 || f == 15) {                                    /* dos puntos de 16 bits */
        for (uint32_t i = 0; i < 2; i++) {
            uint32_t p = i ? d >> 16 : d & 0xFFFF; if (n == 2 && i != (o >> 1 & 1)) continue;
            if (n == 2) p = d & 0xFFFF;
            if (f == 15) { z[i] = p; hay |= 4u << i; continue; }
            uint32_t r, g, b, a = 255; if (f == 0) { r = e5(p >> 11); g = e6(p >> 5 & 63); b = e5(p & 31); } else { if (q >= 2) { a = p & 1; p >>= 1; } else a = p >> 15; r = e5(p >> 10 & 31); g = e5(p >> 5 & 31); b = e5(p & 31); a = f == 2 ? a * 255 : 255; }
            if (invert) { uint32_t s = r; r = b; b = s; }
            c[i] = a << 24 | r << 16 | g << 8 | b; hay |= 1u << i;
        }
        x = o >> 1 & 1022; y = o >> 11 & 1023;
    } else {                                                    /* uno de 32, o uno de 16 con su profundidad */
        if (n == 2) return;
        x = o >> 2 & 1023; y = o >> 12 & 1023; k = 1; hay = 1;
        if (f == 4) c[0] = 0xFF000000u | (orden_color(d, q) & 0xFFFFFF); else if (f == 5) c[0] = orden_color(d, q);
        else if (f >= 12) { uint32_t p = d & 0xFFFF, a = 255, r, g, b; if (f == 12) { r = e5(p >> 11); g = e6(p >> 5 & 63); b = e5(p & 31); } else { if (f == 14) a = p >> 15 ? 255 : 0; r = e5(p >> 10 & 31); g = e5(p >> 5 & 31); b = e5(p & 31); } if (invert) { uint32_t s = r; r = b; b = s; } c[0] = a << 24 | r << 16 | g << 8 | b; z[0] = d >> 16; hay |= 4; }
        else return;
    }
    uint32_t ly = alto_en(v, y, lm >> 13 & 1); uint8_t *dc = linea_de(v, (lm >> 4 & 3) == 0 ? 0 : 1, ly), *da = linea_de(v, 2, ly); struct tri t; if (!dc) return;
    prepara(v, &t);
    for (uint32_t i = 0; i < k; i++) {
        uint32_t px = x + i; if (!(hay >> i & 5) || px >= v->paso) continue;
        if (lm >> 8 & 1) {                                      /* por el mismo camino que un triangulo */
            if ((int32_t)px < t.x0 || (int32_t)px >= t.x1 || (int32_t)y < t.y0 || (int32_t)y >= t.y1) continue;
            struct pto p = { v->ini[0], v->ini[1], v->ini[2], v->ini[4], (int32_t)(z[i] << 12), v->ini[5], v->ini[6], lm >> 14 & 1 ? (int64_t)(v->r[R_ZA] & 0xFFFF) << 14 : v->ini[7], v->wt };
            punto(&t, &p, px, y, dc + px * 2, da ? da + px * 2 : 0, 3, c[i], z[i]); continue;
        }
        if ((hay >> i & 1) && (t.fbz >> 9 & 1)) { uint32_t R = c[i] >> 16 & 255, G = c[i] >> 8 & 255, B = c[i] & 255, e = t.fbz >> 11 & 1 ? (y & 1) * 4 + (px & 1) : (y & 3) * 4 + (px & 3), w = t.fbz >> 8 & 1 && f > 3 && f < 6 ? (uint32_t)D4R[e][R] << 11 | (uint32_t)D4G[e][G] << 5 | D4R[e][B] : R >> 3 << 11 | G >> 2 << 5 | B >> 3; dc[px * 2] = (uint8_t)w; dc[px * 2 + 1] = (uint8_t)(w >> 8); }
        if ((hay >> i & 4) && (t.fbz >> 10 & 1) && da) { da[px * 2] = (uint8_t)z[i]; da[px * 2 + 1] = (uint8_t)(z[i] >> 8); }
    }
    cuenta(v, &t);
}
static uint32_t lfb_l(struct pc_maq *m, uint32_t o, int n)
{
    struct pc_vudu *v = V; uint32_t lm = v->r[R_LFB], x = o >> 1 & 1023, y = alto_en(v, o >> 11 & 1023, lm >> 13 & 1), q = lm >> 6 & 3, d = 0; const uint8_t *p = linea_de(v, q > 2 ? 0 : q, y); if (!p) return 0xFFFFFFFF;
    for (uint32_t i = 0; i < 2; i++) { uint32_t k = (n == 4 ? (x & ~1u) + i : x); if (k < v->paso) d |= (uint32_t)(p[k * 2] | p[k * 2 + 1] << 8) << (16 * i); }
    if (lm >> 15 & 1) d = d << 16 | d >> 16;
    if (lm >> 16 & 1) d = __builtin_bswap32(d);
    return n == 4 ? d : d & (0xFFFFFFFFu >> (32 - 8 * n));
}
static void tex_e(struct pc_maq *m, uint32_t o, uint32_t d)
{
    struct pc_vudu *v = V; if (o >> 21 & 3) return;             /* solo hay una unidad */
    if (v->tex_mal) tex_prepara(v);
    uint32_t l = o >> 17 & 15, t = o >> 9 & 255, td = v->r[R_TLOD], f = v->r[R_TMODO] >> 8 & 15; if (l > 8) return;
    if (td >> 25 & 1) d = __builtin_bswap32(d);
    if (td >> 26 & 1) d = d << 16 | d >> 16;
    const struct pcz_nivel *n = &v->nv[l]; uint32_t a; if (f < 8) a = t * (n->sm + 1u) + (v->r[R_TMODO] >> 31 ? o & 0xFC : o >> 1 & 0xFC); else a = 2 * (t * (n->sm + 1u) + (o >> 1 & 0xFE));
    a = (n->base + a) & (PCZ_TEX - 4); __builtin_memcpy(v->tex + a, &d, 4);
}

/* ---------------------------------------------------------------- los registros */
static void video(struct pc_vudu *v)
{
    v->paso = (v->r[R_INIT1] >> 4 & 15) * 64; if (!v->paso) v->paso = 640;
    uint32_t o = (v->r[R_INIT2] >> 11 & 511) * 4096; v->off[0] = 0; v->off[1] = o; v->off[2] = o * 2; v->veces++;
}
static void param(struct pc_vudu *v, uint32_t chip, int32_t *d, int32_t *wt, uint32_t k, int32_t x) { if (k == 7) { if (chip & 1) d[7] = x; if (chip & 2) *wt = x; } else if (k == 5 || k == 6 ? chip & 2 : chip & 1) d[k] = x; (void)v; }
static void reg_e(struct pc_maq *m, uint32_t o, uint32_t d)
{
    static const int8_t FR[8] = { 12, 12, 12, 12, 12, 18, 18, 30 }; static const uint8_t K[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };
    struct pc_vudu *v = V; uint32_t chip = o >> 10 & 15, n = o >> 2 & 255; if (!chip) chip = 15;
    if ((v->r[R_INIT0] >> 3 & 1) && (o >> 20 & 1)) d = __builtin_bswap32(d);
    if ((v->r[R_INIT3] & 1) && (o >> 21 & 1) && ((n >= 8 && n < 32) || (n >= 40 && n < 64))) { uint32_t b = n < 32 ? 8 : 40, i = n - b; n = b + i / 3 + 8 * (i % 3); }      /* el otro orden: cada valor con sus dos cambios */
    if (n >= R_VAX && n < 8) { if (chip & 1) v->v[n - R_VAX] = (int16_t)d; return; }
    if (n >= R_FVAX && n < 40) { if (chip & 1) v->v[n - R_FVAX] = (int16_t)de_float(d, 4); return; }
    if ((n >= 8 && n < 32) || (n >= 40 && n < 64)) {
        int fl = n >= 40; uint32_t i = n - (fl ? 40 : 8), k = K[i & 7]; int32_t x = fl ? de_float(d, FR[k]) : k < 3 || k == 4 ? (int32_t)(d << 8) >> 8 : (int32_t)d;
        if (i < 8) param(v, chip, v->ini, &v->wt, k, x); else if (i < 16) param(v, chip, v->dx, &v->wtx, k, x); else param(v, chip, v->dy, &v->wty, k, x);
        return;
    }
    if (n >= 192) {
        if (!(chip & 2)) return;
        if (n >= R_NCC0 && n < R_NCC1 + 12) {
            uint32_t q = n >= R_NCC1, i = n - (q ? R_NCC1 : R_NCC0); if (!q && i >= 4 && d >> 31) { v->pal[(d >> 24 & 127) << 1 | (i & 1)] = abre(0xFF000000u | (d & 0xFFFFFF)); return; }
            v->r[n] = d; v->sucia[q] = 1; return;
        }
        v->r[n] = d; if (n <= R_TBASE) v->tex_mal = 1;
        return;
    }
    if (!(chip & 1)) return;
    if (n >= R_FOGT && n < R_FOGT + 32) { uint32_t i = (n - R_FOGT) * 2; v->niebla_d[i] = (uint8_t)d; v->niebla[i] = (uint8_t)(d >> 8); v->niebla_d[i + 1] = (uint8_t)(d >> 16); v->niebla[i + 1] = (uint8_t)(d >> 24); v->r[n] = d; return; }
    switch (n) {
    case R_ESTADO: return;
    case R_TRI: case R_FTRI: triangulo(m); return;
    case R_NOP: if (d & 1) v->r[R_PIN] = v->r[R_PCROMA] = v->r[R_PZ] = v->r[R_PALFA] = v->r[R_POUT] = 0; return;
    case R_LLENA: llena(v); return;
    case R_CAMBIA: cambia(m, d); return;
    case R_INIT0: case R_INIT1: case R_INIT2: case R_INIT3: case R_INIT4: if (!(v->activa & 1)) return; v->r[n] = d; video(v); return;
    case R_VDIM: v->r[n] = d; video(v); return;
    case R_CLUT: { uint32_t i = d >> 24 & 63; if (i < 33) { v->clut[i] = d & 0xFFFFFF; v->gam_mal = 1; v->veces++; } return; }
    case R_DAC: { uint32_t i = d >> 8 & 7; if (d & 0x800) { v->dac_lee = v->dac[i]; if (i == 5) { uint32_t a = v->dac[7]; v->dac_lee = a == 1 ? 0x55 : a == 7 ? 0x71 : a == 11 ? 0x79 : v->pll[v->dac_i++ & 31]; } } else { v->dac[i] = (uint8_t)d; if (i == 4 || i == 7) v->dac_i = (uint8_t)(d * 2); if (i == 5) v->pll[v->dac_i++ & 31] = (uint8_t)d; } return; }
    default: v->r[n] = d; return;
    }
}
static uint32_t reg_l(struct pc_maq *m, uint32_t o)
{
    struct pc_vudu *v = V; uint32_t n = o >> 2 & 255; uint64_t t = pcm_ahora(m) % CUADRO;
    switch (n) {
    case R_ESTADO: { uint32_t p = pendientes(m), llena_ = p > 3; return (llena_ ? 0 : 0x3Fu | 0xFFFFu << 12) | (t >= CUADRO / 20 ? 0x40u : 0) | (p ? 0x380u : 0) | (uint32_t)v->delante << 10 | (p > 7 ? 7 : p) << 28; }
    case R_VRET: return (uint32_t)(t * 525 / CUADRO);
    case R_INIT2: return v->activa & 4 ? v->dac_lee : v->r[n];
    case R_INIT3: return v->activa & 4 ? 0 : v->r[n];
    case R_PIN: case R_PCROMA: case R_PZ: case R_PALFA: case R_POUT: return v->r[n] & 0xFFFFFF;
    default: return v->r[n];
    }
}
uint32_t pcz_lee(void *x, uint32_t f, int n)
{
    struct pc_maq *m = (struct pc_maq *)x; uint32_t o = (f - V->base) & 0xFFFFFF; m->c.quedan -= (int32_t)(m->ipms / 2500); if (o >= 0x800000) return 0xFFFFFFFF;      /* leer por el bus PCI tarda 0,4 microsegundos */
    if (o >= 0x400000) return lfb_l(m, o & 0x3FFFFF, n);
    uint32_t v = reg_l(m, o & ~3u) >> (8 * (o & 3)); return n == 4 ? v : v & (0xFFFFFFFFu >> (32 - 8 * n));
}
void pcz_esc(void *x, uint32_t f, uint32_t v, int n)
{
    struct pc_maq *m = (struct pc_maq *)x; uint32_t o = (f - V->base) & 0xFFFFFF;
    if (o >= 0x800000) { if (n == 4) tex_e(m, o & 0x7FFFFF, v); else if (n == 2 && !(o & 2)) V->tab16 = v & 0xFFFF; else if (n == 2) tex_e(m, o & 0x7FFFFC, V->tab16 | v << 16); return; }
    if (o >= 0x400000) { lfb_e(m, o & 0x3FFFFF, v, n); return; }
    if (n == 4) reg_e(m, o, v);
}

/* ---------------------------------------------------------------- lo que sale por el monitor */
int pcz_sale(const struct pc_maq *m) { const struct pc_vudu *v = &m->vudu; uint32_t d = v->r[R_VDIM]; return v->fb && (v->r[R_INIT0] & 1) && (d & 1023) >= 63 && (d >> 16 & 1023) >= 64; }
void pcz_mide(const struct pc_maq *m, int *w, int *h) { uint32_t d = m->vudu.r[R_VDIM]; *w = (int)(((d & 1023) + 1) & ~1u); *h = (int)(d >> 16 & 1023); if (*w > PC_IMG_W) *w = PC_IMG_W; }
void pcz_imagen(struct pc_maq *m, uint32_t *px)
{
    struct pc_vudu *v = V; int w, h; pcz_mide(m, &w, &h);
    if (v->gam_mal) { v->gam_mal = 0; for (int k = 0; k < 3; k++) for (uint32_t i = 0; i < 256; i++) { uint32_t a = v->clut[i >> 3] >> (16 - 8 * k) & 255, b = v->clut[(i >> 3) + 1] >> (16 - 8 * k) & 255; v->gam[k][i] = (uint8_t)((a * (8 - (i & 7)) + b * (i & 7)) >> 3); } }
    for (int y = 0; y < h; y++, px += w) { const uint8_t *p = linea_de(v, 0, (uint32_t)y); for (int x = 0; x < w; x++) { if (!p || x >= (int)v->paso) { px[x] = 0; continue; } uint32_t c = de565(p[x * 2] | (uint32_t)p[x * 2 + 1] << 8); px[x] = (uint32_t)v->gam[0][c >> 16] << 16 | (uint32_t)v->gam[1][c >> 8 & 255] << 8 | v->gam[2][c & 255]; } }
}

/* ---------------------------------------------------------------- el bus PCI: el puente del anfitrion, el de ISA y ella */
static void mapa(struct pc_maq *m) { struct pc_vudu *v = V; int si = v->fb && (v->orden_pci & 2); m->c.ancho_ini = v->base; m->c.ancho_n = si ? 1u << 24 : 0; pcc_tlb_vacia(&m->c); }
void pcz_enciende(struct pc_maq *m, uint8_t *mem)
{
    struct pc_vudu *v = V; __builtin_memset(v, 0, sizeof *v); m->c.lee_n = pcz_lee; m->c.esc_n = pcz_esc; if (!mem) { mapa(m); return; }
    tablas(); fijas(v); v->fb = mem; v->tex = mem + PCZ_FB; v->base = 0xD0000000u; v->orden_pci = 2; v->r[R_INIT0] = 0x410; v->r[R_INIT1] = 0x00201102; v->r[R_INIT2] = 0x80000040; v->r[R_INIT4] = 1; v->tex_mal = 1; v->sucia[0] = v->sucia[1] = 1;
    for (uint32_t i = 0; i < 33; i++) v->clut[i] = (i < 32 ? i * 8 : 255) * 0x010101u;
    v->gam_mal = 1; __builtin_memset(mem, 0, PCZ_MEM); video(v); mapa(m);
}
static uint32_t conf(struct pc_maq *m, uint32_t dev, uint32_t r)
{
    static const uint32_t ANF[4] = { 0x70308086, 0x02000006, 0x06000002, 0 }, ISA[4] = { 0x70008086, 0x02000007, 0x06010000, 0x00800000 }; const struct pc_vudu *v = V;
    if (dev == 0 || dev == 7) return r < 16 ? (dev ? ISA : ANF)[r >> 2] : 0;
    if (dev == 2 && pcir_hay(m)) return pcir_conf(m, r);         /* SOMA_1245_PC_CIRRUS */
    if (dev != 8 || !v->fb) return 0xFFFFFFFF;
    switch (r) { case 0: return 0x0001121A; case 4: return v->orden_pci; case 8: return 0x04000002; case 16: return v->base | 8; case 64: return v->activa; default: return 0; }
}
static void conf_e(struct pc_maq *m, uint32_t dev, uint32_t r, uint32_t d)
{
    struct pc_vudu *v = V; if (dev == 2 && pcir_hay(m)) { pcir_conf_e(m, r, d); return; }
    if (dev != 8 || !v->fb) return;
    if (r == 4) { v->orden_pci = d & 0x147; mapa(m); } else if (r == 16) { v->base = d & 0xFF000000u; mapa(m); } else if (r == 64) v->activa = d;
}
static int hay_pci(const struct pc_maq *m) { return m->perfil->nivel >= PCN_486; }      /* SOMA_1245_PC_CIRRUS: el 486 tambien, por la grafica */
int pcz_pci_in(struct pc_maq *m, uint32_t p, int n, uint32_t *q)
{
    struct pc_vudu *v = V; if (!hay_pci(m) || p < 0xCF8 || p > 0xCFF) return 0;
    if (p < 0xCFC) { if (n != 4) return 0; *q = v->pci_dir; return 1; }
    uint32_t a = v->pci_dir, d = 0xFFFFFFFF; if ((a >> 31) && !(a >> 16 & 255) && !(a >> 8 & 7)) d = conf(m, a >> 11 & 31, a & 0xFC);
    d >>= 8 * (p & 3); *q = n == 4 ? d : d & (0xFFFFFFFFu >> (32 - 8 * n)); return 1;
}
int pcz_pci_out(struct pc_maq *m, uint32_t p, uint32_t d, int n)
{
    struct pc_vudu *v = V; if (!hay_pci(m) || p < 0xCF8 || p > 0xCFF) return 0;
    if (p < 0xCFC) { if (n != 4) return 0; v->pci_dir = d & 0x80FFFFFC; return 1; }
    uint32_t a = v->pci_dir, s = 8 * (p & 3), k = (n == 4 ? 0xFFFFFFFFu : (1u << (8 * n)) - 1) << s, dev = a >> 11 & 31; if (!(a >> 31) || (a >> 16 & 255) || (a >> 8 & 7)) return 1;
    conf_e(m, dev, a & 0xFC, (conf(m, dev, a & 0xFC) & ~k) | (d << s & k)); return 1;
}
#define REG(i) c->r[i]
int pcz_bios(struct pc_maq *m)                                  /* INT 1Ah, AH = B1h: 0 o el error, en AH */
{
    struct pcc *c = &m->c; uint32_t f = REG(PC_AX).b[0] & 0x7F, bh = REG(PC_BX).b[1], dev = REG(PC_BX).b[0] >> 3, fun = REG(PC_BX).b[0] & 7, r = REG(PC_DI).w, si = REG(PC_SI).w; if (!hay_pci(m)) return 0x81;
    switch (f) {
    case 1: REG(PC_DX).d = 0x20494350; REG(PC_AX).b[0] = 1; REG(PC_BX).w = 0x0210; REG(PC_CX).b[0] = 0; return 0;
    case 2: case 3: for (uint32_t d = 0; d < 32; d++) { uint32_t a = conf(m, d, 0); if (a == 0xFFFFFFFF || (f == 2 ? a != ((uint32_t)REG(PC_CX).w << 16 | REG(PC_DX).w) : conf(m, d, 8) >> 8 != (REG(PC_CX).d & 0xFFFFFF))) continue; if (si--) continue; REG(PC_BX).w = (uint16_t)(d << 3); return 0; } return 0x86;
    case 8: case 9: case 10: { if (r > 255 || (r & ((1u << (f - 8)) - 1))) return 0x87; uint32_t v = bh || fun ? 0xFFFFFFFF : conf(m, dev, r & 0xFC) >> (8 * (r & 3)); if (f == 8) REG(PC_CX).b[0] = (uint8_t)v; else if (f == 9) REG(PC_CX).w = (uint16_t)v; else REG(PC_CX).d = v; return 0; }
    case 11: case 12: case 13: { uint32_t n = 1u << (f - 11), k = (n == 4 ? 0xFFFFFFFFu : (1u << (8 * n)) - 1) << (8 * (r & 3)); if (r > 255 || (r & (n - 1))) return 0x87; if (!bh && !fun) conf_e(m, dev, r & 0xFC, (conf(m, dev, r & 0xFC) & ~k) | (REG(PC_CX).d << (8 * (r & 3)) & k)); return 0; }
    default: return 0x81;
    }
}
