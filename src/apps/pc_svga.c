/* SOMA_1214_PC_SVGA: la SVGA de SOMA PC (386, 486 y Pentium): de 1 a 4 MB de memoria de video, hasta 1280x1024 y 32 bits por punto. Dos partes:
 *  - la tarjeta: los registros van por los puertos 1CEh (cual) y 1CFh (valor), con la numeracion que usan los controladores «Bochs VBE»: ancho, alto, bits,
 *    encender, ventana de 64 KB en A0000h, ancho de la linea en memoria y por donde empieza la pantalla. La memoria entera, desde E0000000h.
 *  - la BIOS VESA (VBE 2.0): INT 10h, AH = 4Fh, que es lo que usan los programas de DOS, con su interfaz para modo protegido.
 * La memoria es la misma de la VGA (vga[]), que va entrelazada: seguida, para los modos de 8 bits o mas; de cuatro planos, para los de 16 colores. */
#include "pc_maq.h"

#define AX c->r[PC_AX].w
#define BX c->r[PC_BX].w
#define CX c->r[PC_CX].w
#define DX c->r[PC_DX].w
#define BL c->r[PC_BX].b[0]
#define BH c->r[PC_BX].b[1]
#define ES_DI (c->s[PC_ES].base + c->r[PC_DI].w)
enum { R_ID, R_ANCHO, R_ALTO, R_BPP, R_ON, R_BANCO, R_VANCHO, R_VALTO, R_X, R_Y, R_MEM };

/* ---------------------------------------------------------------- la tarjeta */
static uint32_t bytes(uint32_t bpp) { return (bpp + 7) / 8; }
int pcg_hay(const struct pc_maq *m) { return m->vga_n > 262144u; }
static uint32_t paso_de(uint32_t w, uint32_t bpp) { return bpp == 4 ? w / 8 : w * bytes(bpp); }
static uint32_t cabe(const struct pc_maq *m, uint32_t bpp) { return bpp == 4 ? m->vga_n / 4 : m->vga_n; }
static void enciende(struct pc_maq *m, uint32_t v)
{
    struct pc_svga *s = &m->sv; uint32_t w = s->r[R_ANCHO], h = s->r[R_ALTO], b = s->r[R_BPP];
    s->r[R_ON] = (uint16_t)v; s->dac8 = (v & 0x20) != 0; s->on = 0;
    if ((v & 1) && w >= 64 && w <= 1280 && h >= 64 && h <= 1024 && (b == 4 || b == 8 || b == 15 || b == 16 || b == 24 || b == 32) && paso_de(w, b) * h <= cabe(m, b)) {
        s->on = 1; s->w = w & ~7u; s->h = h; s->bpp = b; s->paso = paso_de(s->w, b); s->ini = 0; s->banco = 0;
        if (!(v & 0x80)) __builtin_memset(m->vga, 0, s->paso * h * (b == 4 ? 4 : 1));
    }
    pcc_tlb_vacia(&m->c);
}
static uint16_t reg_l(struct pc_maq *m, uint32_t i)
{
    struct pc_svga *s = &m->sv; uint32_t px = s->bpp == 4 ? 8 : 1, by = s->bpp == 4 ? 1 : bytes(s->bpp ? s->bpp : 8);
    if ((s->r[R_ON] & 2) && i >= 1 && i <= 3) return i == 1 ? 1280 : i == 2 ? 1024 : 32;      /* lo mas que da */
    switch (i) {
    case R_ID: return 0xB0C5;
    case R_BANCO: return (uint16_t)s->banco;
    case R_VANCHO: return (uint16_t)(s->on ? s->paso / by * px : s->r[R_ANCHO]);
    case R_VALTO: return (uint16_t)(s->on ? cabe(m, s->bpp) / s->paso > 0xFFFF ? 0xFFFF : cabe(m, s->bpp) / s->paso : s->r[R_ALTO]);
    case R_X: return (uint16_t)(s->on ? s->ini % s->paso / by * px : 0);
    case R_Y: return (uint16_t)(s->on ? s->ini / s->paso : 0);
    case R_MEM: return (uint16_t)(m->vga_n >> 16);
    default: return i < 4 || i == R_ON ? s->r[i] : 0;
    }
}
static void reg_e(struct pc_maq *m, uint32_t i, uint32_t v)
{
    struct pc_svga *s = &m->sv; uint32_t x = reg_l(m, R_X), y = reg_l(m, R_Y), t = cabe(m, s->bpp), ini = s->ini; v &= 0xFFFF;
    switch (i) {
    case R_ANCHO: case R_ALTO: case R_BPP: if (!s->on) s->r[i] = (uint16_t)v; break;
    case R_ON: enciende(m, v); return;
    case R_BANCO: if (v != s->banco) { s->banco = v & ((m->vga_n >> 16) - 1); pcc_tlb_vacia(&m->c); } break;
    case R_VANCHO: if (s->on && v >= s->w && paso_de(v, s->bpp) * s->h <= t) { s->paso = paso_de(v, s->bpp); ini = y * s->paso + paso_de(x, s->bpp); } break;
    case R_X: if (s->on) ini = y * s->paso + paso_de(v, s->bpp); break;
    case R_Y: if (s->on) ini = v * s->paso + paso_de(x, s->bpp); break;
    case 0x10: ini = (ini & ~0x3FFFFu) | v << 2; break;     /* propios: el principio, en grupos de cuatro bytes (lo da el interfaz de modo protegido) */
    case 0x11: ini = (ini & 0x3FFFF) | (v & 0xFF) << 18; break;
    default: break;
    }
    if (s->on && ini < t) s->ini = ini;
}
uint32_t pcg_in(struct pc_maq *m, uint32_t p) { return p == 0x1CE ? m->sv.i : reg_l(m, m->sv.i); }
void pcg_out(struct pc_maq *m, uint32_t p, uint32_t v) { if (p == 0x1CE) m->sv.i = (uint16_t)v; else reg_e(m, m->sv.i, v); }

/* ---------------------------------------------------------------- la imagen */
static uint32_t e5(uint32_t v) { return v << 3 | v >> 2; }
void pcg_imagen(struct pc_maq *m, uint32_t *px, const uint32_t *pal, const uint32_t *pal16)
{
    const struct pc_svga *s = &m->sv; uint32_t W = s->w, H = s->h, T = m->vga_n - 1;
    for (uint32_t y = 0; y < H; y++) {
        uint32_t o = s->ini + y * s->paso, *q = px + y * W; const uint8_t *g = m->vga + (o & T);
        if (s->bpp == 4) {
            for (uint32_t k = 0; k < W / 8; k++) { const uint8_t *b = m->vga + ((o + k) * 4 & T); for (int j = 7; j >= 0; j--) *q++ = pal16[(b[0] >> j & 1) | (b[1] >> j & 1) << 1 | (b[2] >> j & 1) << 2 | (b[3] >> j & 1) << 3]; }
            continue;
        }
        if ((o & T) + s->paso > m->vga_n) { __builtin_memset(q, 0, W * 4); continue; }
        switch (s->bpp) {
        case 8: for (uint32_t x = 0; x < W; x++) q[x] = pal[g[x]]; break;
        case 15: for (uint32_t x = 0; x < W; x++) { uint32_t v = g[x * 2] | (uint32_t)g[x * 2 + 1] << 8; q[x] = e5(v >> 10 & 31) << 16 | e5(v >> 5 & 31) << 8 | e5(v & 31); } break;
        case 16: for (uint32_t x = 0; x < W; x++) { uint32_t v = g[x * 2] | (uint32_t)g[x * 2 + 1] << 8, n = v >> 5 & 63; q[x] = e5(v >> 11) << 16 | (n << 2 | n >> 4) << 8 | e5(v & 31); } break;
        case 24: for (uint32_t x = 0; x < W; x++) q[x] = g[x * 3] | (uint32_t)g[x * 3 + 1] << 8 | (uint32_t)g[x * 3 + 2] << 16; break;
        default: for (uint32_t x = 0; x < W; x++) q[x] = g[x * 4] | (uint32_t)g[x * 4 + 1] << 8 | (uint32_t)g[x * 4 + 2] << 16; break;
        }
    }
}
/* el color i de los dieciseis de siempre, para escribir letras: el dato que va en la memoria */
uint32_t pcg_tinta(const struct pc_maq *m, uint32_t i)
{
    uint32_t b = i & 8 ? 21 : 0, R = (i & 4 ? 42 : 0) + b, G = (i & 2 ? 42 : 0) + b, B = (i & 1 ? 42 : 0) + b; if ((i & 15) == 6) G = 21;
    return m->sv.bpp == 8 ? i & 255 : m->sv.bpp == 15 ? (R >> 1) << 10 | (G >> 1) << 5 | B >> 1 : m->sv.bpp == 16 ? (R >> 1) << 11 | G << 5 | B >> 1 : (R << 2 | R >> 4) << 16 | (G << 2 | G >> 4) << 8 | (B << 2 | B >> 4);
}

/* ---------------------------------------------------------------- la BIOS VESA */
/* los modos: los que tienen numero de VESA y, desde el 140h, los demas (ancho, alto y 8, 15, 16 y 32 bits), que los programas buscan en la lista */
static const uint16_t TAM[][2] = { { 320, 200 }, { 320, 240 }, { 320, 400 }, { 320, 480 }, { 400, 300 }, { 512, 384 }, { 640, 400 }, { 640, 480 }, { 800, 600 }, { 1024, 768 }, { 1280, 1024 } };
static const struct { uint16_t n; uint8_t t, bpp; } NORMA[] = {
    { 0x100, 6, 8 }, { 0x101, 7, 8 }, { 0x102, 8, 4 }, { 0x103, 8, 8 }, { 0x104, 9, 4 }, { 0x105, 9, 8 }, { 0x106, 10, 4 }, { 0x107, 10, 8 }, { 0x10D, 0, 15 }, { 0x10E, 0, 16 }, { 0x10F, 0, 24 },
    { 0x110, 7, 15 }, { 0x111, 7, 16 }, { 0x112, 7, 24 }, { 0x113, 8, 15 }, { 0x114, 8, 16 }, { 0x115, 8, 24 }, { 0x116, 9, 15 }, { 0x117, 9, 16 }, { 0x118, 9, 24 }, { 0x119, 10, 15 }, { 0x11A, 10, 16 }, { 0x11B, 10, 24 } };
#define N_NORMA (sizeof NORMA / sizeof NORMA[0])
static int modo_de(const struct pc_maq *m, uint32_t n, uint32_t *w, uint32_t *h, uint32_t *bpp)
{
    static const uint8_t B[4] = { 8, 15, 16, 32 }; uint32_t t = 99, b = 0;
    if (n >= 0x140 && n < 0x140 + 4 * sizeof TAM / sizeof TAM[0]) { t = (n - 0x140) / 4; b = B[n & 3]; for (uint32_t i = 0; i < N_NORMA; i++) if (NORMA[i].t == t && NORMA[i].bpp == b) return 0; }
    else for (uint32_t i = 0; i < N_NORMA; i++) if (NORMA[i].n == n) { t = NORMA[i].t; b = NORMA[i].bpp; }
    if (t == 99 || !pcg_hay(m)) return 0;
    *w = TAM[t][0]; *h = TAM[t][1]; *bpp = b; return paso_de(*w, b) * *h <= cabe(m, b);
}
#define ROM_L   0x8000u                       /* la lista de modos; los textos; la ventana (llamada lejana) y el interfaz de modo protegido */
#define ROM_T   0x8100u
#define ROM_V   0x8140u
#define ROM_P   0x8150u
#define S_VENT  0x84
static const uint8_t PM[] = {               /* tests/asm/pc_vbe_pm_1214.asm */
    0x08, 0x00, 0x22, 0x00, 0x57, 0x00, 0x00, 0x00, 0x84, 0xFF, 0x75, 0x11, 0x52, 0x52, 0x66, 0xB8, 0x05, 0x00, 0x66, 0xBA, 0xCE, 0x01, 0x66, 0xEF, 0x42,
    0x58, 0x66, 0xEF, 0x5A, 0x66, 0xB8, 0x4F, 0x00, 0xC3, 0x52, 0x52, 0x66, 0xB8, 0x10, 0x00, 0x66, 0xBA, 0xCE, 0x01, 0x66, 0xEF, 0x42, 0x89, 0xC8, 0x66,
    0xEF, 0x4A, 0x66, 0xB8, 0x11, 0x00, 0x66, 0xEF, 0x42, 0x58, 0x66, 0xEF, 0xF6, 0xC3, 0x80, 0x74, 0x0E, 0x66, 0xBA, 0xDA, 0x03, 0xEC, 0xA8, 0x08, 0x75,
    0xFB, 0xEC, 0xA8, 0x08, 0x74, 0xFB, 0x5A, 0x66, 0xB8, 0x4F, 0x00, 0xC3, 0x51, 0x52, 0x57, 0x0F, 0xB7, 0xC9, 0xE3, 0x1C, 0x88, 0xD0, 0x66, 0xBA, 0xC8,
    0x03, 0xEE, 0x42, 0x26, 0x8A, 0x47, 0x02, 0xEE, 0x26, 0x8A, 0x47, 0x01, 0xEE, 0x26, 0x8A, 0x07, 0xEE, 0x83, 0xC7, 0x04, 0x49, 0x75, 0xEC, 0x5F, 0x5A,
    0x59, 0x66, 0xB8, 0x4F, 0x00, 0xC3 };
void pcg_rom(struct pc_maq *m)
{
    static const char T[] = "SOMA PC SVGA"; uint8_t *r = m->rom + ROM_L; uint32_t w, h, b; if (!pcg_hay(m)) return;
    for (uint32_t n = 0x100; n < 0x180; n++) if (modo_de(m, n, &w, &h, &b)) { *r++ = (uint8_t)n; *r++ = (uint8_t)(n >> 8); }
    r[0] = r[1] = 0xFF;
    __builtin_memcpy(m->rom + ROM_T, T, sizeof T); __builtin_memcpy(m->rom + ROM_P, PM, sizeof PM);
    r = m->rom + ROM_V; r[0] = 0x0F; r[1] = 0x3F; r[2] = S_VENT; r[3] = 0xCB;
}
static void p16(struct pcc *c, uint32_t a, uint32_t v) { pcc_e16(c, a, (uint16_t)v); }
static void p32(struct pcc *c, uint32_t a, uint32_t v) { pcc_e16(c, a, (uint16_t)v); pcc_e16(c, a + 2, (uint16_t)(v >> 16)); }
static int info(struct pc_maq *m)
{
    struct pcc *c = &m->c; uint32_t d = ES_DI; int v2 = pcc_l16(c, d) == 0x4256 && pcc_l16(c, d + 2) == 0x3245;      /* VBE2: quiere los 512 bytes */
    for (uint32_t i = 0; i < (v2 ? 512u : 256u); i += 2) p16(c, d + i, 0);
    p32(c, d, 0x41534556); p16(c, d + 4, 0x200); p32(c, d + 6, 0xF0000000u | ROM_T); p32(c, d + 10, 1); p32(c, d + 14, 0xF0000000u | ROM_L); p16(c, d + 18, m->vga_n >> 16);
    if (v2) { p16(c, d + 20, 0x100); p32(c, d + 22, 0xF0000000u | ROM_T); p32(c, d + 26, 0xF0000000u | ROM_T); p32(c, d + 30, 0xF0000000u | ROM_T); }
    return 1;
}
static int info_modo(struct pc_maq *m, uint32_t n)
{
    struct pcc *c = &m->c; uint32_t d = ES_DI, w, h, b, paso, im; if (!modo_de(m, n & 0x3FFF, &w, &h, &b)) return 0;
    for (uint32_t i = 0; i < 256; i += 2) p16(c, d + i, 0);
    paso = paso_de(w, b); im = cabe(m, b) / (paso * h); if (im > 128) im = 128;
    p16(c, d, b == 4 ? 0x1F : 0x9F); pcc_e8(c, d + 2, 7); p16(c, d + 4, 64); p16(c, d + 6, 64); p16(c, d + 8, 0xA000); p32(c, d + 12, 0xF0000000u | ROM_V);
    p16(c, d + 16, paso); p16(c, d + 18, w); p16(c, d + 20, h); pcc_e8(c, d + 22, 8); pcc_e8(c, d + 23, h >= 400 ? 16 : 8); pcc_e8(c, d + 24, b == 4 ? 4 : 1); pcc_e8(c, d + 25, (uint8_t)b);
    pcc_e8(c, d + 26, 1); pcc_e8(c, d + 27, b == 4 ? 3 : b == 8 ? 4 : 6); pcc_e8(c, d + 29, (uint8_t)(im - 1)); pcc_e8(c, d + 30, 1);
    if (b > 8) {                              /* rojo, verde, azul y lo que sobra: cuantos bits y desde cual */
        static const uint8_t K[4][8] = { { 5, 10, 5, 5, 5, 0, 1, 15 }, { 5, 11, 6, 5, 5, 0, 0, 0 }, { 8, 16, 8, 8, 8, 0, 0, 0 }, { 8, 16, 8, 8, 8, 0, 8, 24 } }; const uint8_t *k = K[b == 15 ? 0 : b == 16 ? 1 : b == 24 ? 2 : 3];
        for (uint32_t i = 0; i < 8; i++) pcc_e8(c, d + 31 + i, k[i]);
        if (b == 32 || b == 15) pcc_e8(c, d + 39, 2);
    }
    if (b != 4) p32(c, d + 40, pcir_lfb(m));
    return 1;
}
static int modo_pon(struct pc_maq *m, uint32_t v)
{
    struct pcc *c = &m->c; uint32_t n = v & 0x3FFF, w, h, b;
    if (n < 0x100) { m->sv.on = 0; if (n > 0x13) return 0; pcb_modo(m, n | (v & 0x8000 ? 0x80 : 0)); m->sv.modo = 0; return 1; }
    if (!modo_de(m, n, &w, &h, &b)) return 0;
    m->sv.on = 0; (void)pcv_modo(m, b == 4 ? 0x12 : 0x13, 0);
    static const uint16_t R[] = { R_ANCHO, R_ALTO, R_BPP }; uint32_t x[] = { w, h, b };
    for (int i = 0; i < 3; i++) reg_e(m, R[i], x[i]);
    reg_e(m, R_ON, v & 0x8000 ? 0xC1 : 0x41); m->sv.modo = (uint16_t)(v & 0xFFFF & ~0x8000u);
    uint32_t al = h >= 400 ? 16 : 8;
    pcc_e8(c, 0x449, b == 4 ? 0x12 : 0x13); pcc_e16(c, 0x44A, (uint16_t)(w / 8)); pcc_e16(c, 0x44C, 0); pcc_e16(c, 0x44E, 0); pcc_e16(c, 0x450, 0); pcc_e8(c, 0x462, 0); pcc_e8(c, 0x484, (uint8_t)(h / al - 1)); pcc_e16(c, 0x485, (uint16_t)al);
    pcb_letra(m, al);
    return 1;
}
static int linea(struct pc_maq *m)
{
    struct pcc *c = &m->c; struct pc_svga *s = &m->sv; if (!s->on) return 0;
    uint32_t by = s->bpp == 4 ? 1 : bytes(s->bpp), px = s->bpp == 4 ? 8 : 1, t = cabe(m, s->bpp), mx = t / s->h; if (mx > 0x7FF8) mx = 0x7FF8;
    if (BL == 0 || BL == 2) { uint32_t q = BL ? (uint32_t)CX : ((uint32_t)CX + px - 1) / px * by; q = s->bpp > 8 || s->bpp == 4 ? (q + 3) / 4 * 4 : (q + 7) / 8 * 8; if (s->bpp == 24) q = (q + 2) / 3 * 3; if (q < paso_de(s->w, s->bpp)) q = paso_de(s->w, s->bpp); if (q > mx) return 0; s->paso = q; s->ini = 0; }
    else if (BL == 3) { BX = (uint16_t)mx; CX = (uint16_t)(mx / by * px); DX = (uint16_t)s->h; return 1; }
    else if (BL != 1) return 0;
    BX = (uint16_t)s->paso; CX = (uint16_t)(s->paso / by * px); t /= s->paso; DX = (uint16_t)(t > 0xFFFF ? 0xFFFF : t); return 1;
}
/* guardar y recuperar (4F04h): los registros de la tarjeta, tal cual, y los datos de la BIOS */
static int guarda(struct pc_maq *m)
{
    struct pcc *c = &m->c; struct { uint8_t *p; uint32_t n; } P[] = { { m->crtc, sizeof m->crtc }, { m->attr, sizeof m->attr }, { m->seq, sizeof m->seq }, { m->gc, sizeof m->gc }, { m->dac, sizeof m->dac }, { &m->misc, 1 }, { &m->dac_m, 1 },
        { &m->modo, 1 }, { &m->col, 1 }, { &m->alto, 1 }, { (uint8_t *)&m->sv, sizeof m->sv } };
    uint32_t t = 0x40, o = c->s[PC_ES].base + BX, dl = DX & 255; for (uint32_t i = 0; i < sizeof P / sizeof P[0]; i++) t += P[i].n;
    if (!dl) { BX = (uint16_t)((t + 63) / 64); return 1; }
    if (dl > 2) return 0;
    if (dl == 2) { uint32_t a = o + 0x40 + 32 + 32 + 8 + 16 + 768 + 5; struct pc_svga s; for (uint32_t k = 0; k < sizeof s; k++) ((uint8_t *)&s)[k] = pcc_l8(c, a + k);     /* lo que vuelve puede estar roto */
        if (s.on && (s.w > 1280 || s.h > 1024 || s.w < 64 || s.h < 64 || (s.w & 7) || (s.bpp != 4 && s.bpp != 8 && s.bpp != 15 && s.bpp != 16 && s.bpp != 24 && s.bpp != 32) || s.paso < paso_de(s.w, s.bpp) || s.paso > 0x8000 || s.paso * s.h > cabe(m, s.bpp) || s.ini >= cabe(m, s.bpp) || s.banco >= m->vga_n >> 16)) return 0; }
    for (uint32_t i = 0; i < 0x40; i++) { uint32_t q = i < 0x20 ? 0x449 + i : 0x480 + i - 0x20; if (q > 0x466 && q < 0x484) continue; if (dl == 1) pcc_e8(c, o + i, pcc_l8(c, q)); else if (q < 0x48B) pcc_e8(c, q, pcc_l8(c, o + i)); }
    o += 0x40;
    for (uint32_t i = 0; i < sizeof P / sizeof P[0]; i++) for (uint32_t k = 0; k < P[i].n; k++, o++) { if (dl == 1) pcc_e8(c, o, P[i].p[k]); else P[i].p[k] = pcc_l8(c, o); }
    if (dl == 2) pcc_tlb_vacia(c);
    return 1;
}
static int inicio(struct pc_maq *m)
{
    struct pcc *c = &m->c; struct pc_svga *s = &m->sv; if (!s->on) return 0;
    uint32_t by = s->bpp == 4 ? 1 : bytes(s->bpp), px = s->bpp == 4 ? 8 : 1;
    if (BL == 1) { BX = 0; CX = (uint16_t)(s->ini % s->paso / by * px); DX = (uint16_t)(s->ini / s->paso); return 1; }
    if (BL & 0x7F) return 0;
    uint32_t q = (uint32_t)DX * s->paso + (uint32_t)CX / px * by; if (q + (s->h - 1) * s->paso + s->w / px * by > cabe(m, s->bpp)) return 0;
    if (BL & 0x80) {                          /* cambiar en el retrazo: se espera a que llegue */
        if (!s->espera) { s->espera = 1; m->alarma = pcm_ahora(m) + (uint64_t)pcv_retrazo(m, 40000) * PC_HZ / 1000000u + 1; return 2; }
        if (m->alarma) return 2;
        s->espera = 0;
    }
    s->ini = q; return 1;
}
static int paleta(struct pc_maq *m)
{
    struct pcc *c = &m->c; uint32_t d = ES_DI, i = DX & 255, n = CX, t = m->sv.dac8 ? 255 : 63; if (n > 256 || (BL & 0x7F) > 1) return 0;
    for (; n && i < 256; n--, i++, d += 4) for (uint32_t k = 0; k < 3; k++) { if (BL & 1) pcc_e8(c, d + 2 - k, m->dac[i * 3 + k]); else m->dac[i * 3 + k] = (uint8_t)(pcc_l8(c, d + 2 - k) & t); }
    return 1;
}
/* INT 10h, AH = 4Fh. 1: aun no (se repite) */
int pcg_vbe(struct pc_maq *m)
{
    struct pcc *c = &m->c; int r = 0; if (!pcg_hay(m)) { AX = 0x0100; return 0; }
    switch (AX & 255) {
    case 0x00: r = info(m); break;
    case 0x01: r = info_modo(m, CX); break;
    case 0x02: r = modo_pon(m, BX); break;
    case 0x03: BX = m->sv.on ? m->sv.modo : m->modo; r = 1; break;
    case 0x04: r = guarda(m); break;
    case 0x05: if (BL || BH > 1 || !m->sv.on) break;
        if (BH) DX = (uint16_t)m->sv.banco; else { if (DX >= m->vga_n >> 16) break; reg_e(m, R_BANCO, DX); }
        r = 1; break;
    case 0x06: r = linea(m); break;
    case 0x07: r = inicio(m); if (r == 2) return 1; break;
    case 0x08: if (BL > 1 || (m->sv.on && m->sv.bpp > 8)) break;
        if (!BL) m->sv.dac8 = BH >= 8;
        BH = m->sv.dac8 ? 8 : 6; r = 1; break;
    case 0x09: r = paleta(m); break;
    case 0x0A: if (BL) break;
        c->s[PC_ES].sel = 0xF000; c->s[PC_ES].base = 0xF0000; c->r[PC_DI].w = ROM_P; CX = sizeof PM; r = 1; break;
    default: break;
    }
    AX = r ? 0x004F : 0x014F; return 0;
}
/* la ventana, por la llamada lejana que da 4F01h: como 4F05h, pero sin devolver nada en AX */
void pcg_ventana(struct pc_maq *m)
{
    struct pcc *c = &m->c; if (BL || !m->sv.on) return;
    if (m->sv.cir) { if (BH) DX = m->cir.gr[9] >> 4; else { m->cir.gr[9] = (uint8_t)(DX << 4); pcc_tlb_vacia(c); } return; }      /* SOMA_1291_COLORES_WINDOWS: puesto con los registros de la Cirrus */
    if (BH) DX = (uint16_t)m->sv.banco; else reg_e(m, R_BANCO, DX); }
