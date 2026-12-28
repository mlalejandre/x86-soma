/* SOMA_1245_PC_CIRRUS: la tarjeta grafica de SOMA PC, tambien como una Cirrus Logic: la GD5446 (PCI) en el 486 y los Pentium y la GD5428 (ISA) en el 386. Es de las que Windows 3.1 y
 * Windows 95 traen de casa. La VGA y los modos VESA siguen como estaban (pc_vga.c y pc_svga.c); aqui, lo que un controlador hace directamente con los registros propios:
 *  - SR7 pasa a la memoria seguida, de 8 a 32 bits por punto; GR9 a GRB, las ventanas de A0000h; CR1B y CR1D, los bits que faltan del principio y del ancho;
 *  - el motor de copias (GR20 a GR39): copiar, rellenar, dibujos de 8 x 8, letras de un bit por punto y las dieciseis operaciones, de pantalla a pantalla o desde el procesador;
 *  - el puntero por hardware, los mismos registros en B8000h o al final de la memoria, y el bus PCI.
 * A partir de los manuales de Cirrus Logic (tal como los recogen VGADOC y el controlador de Linux), y comparado con la de QEMU punto por punto (tools/pc_prueba_cirrus.py). */
#include "pc_maq.h"
#define K (&m->cir)
#define G(i) K->gr[i]
#define AX c->r[PC_AX].w
#define AL c->r[PC_AX].b[0]
#define AH c->r[PC_AX].b[1]
#define BX c->r[PC_BX].w
#define BL c->r[PC_BX].b[0]
#define CX c->r[PC_CX].w
#define EXT (K->sr[7] & 1)
#define MASC (m->vga_n - 1)
#define BUFN 8192u

int pcir_hay(const struct pc_maq *m) { return pcg_hay(m); }
static int pci(const struct pc_maq *m) { return m->perfil->nivel >= PCN_486; }
/* cuando no se puede dar la memoria tal cual: el motor espera datos, los registros estan encima o cada byte son ocho puntos */
static int aparte(const struct pc_maq *m) { return K->quedan || (G(0x0B) & 2) || (G(0x0B) & 0x14) == 0x14 || ((G(0x0B) & 4) && ((m->gc[5] & 7) == 4 || (m->gc[5] & 7) == 5)); }
static uint32_t vent(const struct pc_maq *m, uint32_t o)        /* de la ventana de 64 KB a la memoria; -1, fuera */
{
    uint32_t dos = G(0x0B) & 1, b = G(dos && o >= 0x8000 ? 0x0A : 9) << (G(0x0B) & 0x20 ? 14 : 12), a = b + (dos ? o & 0x7FFF : o); return a < m->vga_n ? a : 0xFFFFFFFFu;
}
uint8_t *pcir_pagina(struct pc_maq *m, uint32_t f)              /* f en A0000h a BFFFFh, con los registros propios en marcha */
{
    if (f >= 0xB0000u || aparte(m)) return 0;
    uint32_t a = vent(m, f - 0xA0000u); return a == 0xFFFFFFFFu ? 0 : m->vga + a;
}
uint8_t *pcir_lineal(struct pc_maq *m, uint32_t f)              /* la memoria entera, donde diga el bus */
{
    uint32_t o = f - pcir_lfb(m); if (o >= m->vga_n || (pci(m) && !(K->orden & 2))) return 0;
    return EXT && (aparte(m) || ((K->sr[0x17] & 0x44) == 0x44 && o >= m->vga_n - 4096)) ? 0 : m->vga + o;
}
uint32_t pcir_lfb(const struct pc_maq *m) { return pci(m) ? K->bar : PC_LFB; }

/* ---------------------------------------------------------------- que se ve */
void pcir_mira(struct pc_maq *m)
{
    struct pc_svga *s = &m->sv; if (!pcir_hay(m)) return;
    if (!EXT) { if (s->cir) { s->cir = s->on = 0; pcc_tlb_vacia(&m->c); } return; }
    static const uint8_t B[8] = { 8, 16, 24, 16, 32, 8, 8, 8 }; uint32_t b = B[K->sr[7] >> 1 & 7], w = (m->crtc[1] + 1u) * 8, h = (m->crtc[0x12] | (m->crtc[7] & 2u) << 7 | (m->crtc[7] & 0x40u) << 3) + 1u;
    if (b == 16 && (K->dac & 15) != 1) b = 15;
    if (K->cr[2] & 1) h *= 2;                                    /* CR1A: entrelazado */
    if (m->crtc[9] & 0x80) h /= 2;
    uint32_t paso = (m->crtc[0x13] | (K->cr[3] & 0x10u) << 4) * 8u, ini = ((uint32_t)m->crtc[12] << 8 | m->crtc[13] | (K->cr[3] & 1u) << 16 | (K->cr[3] & 0x0Cu) << 15 | (K->cr[5] & 0x80u) << 12) * 4u, antes = s->on;
    int bien = w >= 64 && w <= 1280 && h >= 64 && h <= 1024 && paso >= w * ((b + 7) / 8); s->cir = 1; s->on = (uint8_t)bien; s->dac8 = 0; s->banco = 0; if (!antes) pcc_tlb_vacia(&m->c);
    if (bien) { s->w = w; s->h = h; s->bpp = b; s->paso = paso; s->ini = ini & MASC; }
}
/* el puntero: 32 o 64 puntos de lado y dos bits por punto (nada, al reves, fondo y tinta), en los ultimos 16 KB */
static uint32_t punt(const struct pc_maq *m, uint32_t *l) { uint32_t g = K->sr[0x12] & 4; *l = g ? 64 : 32; return m->vga_n - 16384 + (K->sr[0x13] & (g ? 0x3Cu : 0x3Fu)) * 256; }
static uint32_t col6(const uint8_t *p) { uint32_t v = 0; for (int i = 0; i < 3; i++) v = v << 8 | (uint32_t)((p[i] & 63) << 2 | (p[i] & 63) >> 4); return v; }
void pcir_puntero(struct pc_maq *m, uint32_t *px, int W, int H)
{
    if (!m->sv.cir || !(K->sr[0x12] & 1)) return;
    uint32_t l, a = punt(m, &l), fo = col6(K->pal), ti = col6(K->pal + 45), paso = l / 8 * (l == 64 ? 2 : 1), otro = l == 64 ? 8 : 128;
    for (uint32_t y = 0; y < l; y++) for (uint32_t x = 0; x < l; x++) {
        int X = K->cx + (int)x, Y = K->cy + (int)y; if (X >= W || Y >= H) continue;
        uint32_t o = a + y * paso + x / 8, s = 7 - (x & 7); int p = m->vga[o & MASC] >> s & 1, q = m->vga[(o + otro) & MASC] >> s & 1; uint32_t *d = &px[Y * W + X];
        if (q) *d = p ? ti : fo; else if (p) *d ^= 0xFFFFFF;
    }
}
uint64_t pcir_firma(const struct pc_maq *m)                     /* lo del puntero, para saber si la imagen ha cambiado */
{
    uint64_t h = 1; uint32_t l, a; if (!m->sv.cir || !(K->sr[0x12] & 1)) return 0;
    a = punt(m, &l); for (uint32_t i = 0; i < l * l / 4; i++) h = (h ^ m->vga[(a + i) & MASC]) * 0x100000001B3ull;
    for (uint32_t i = 0; i < sizeof K->pal; i++) h = (h ^ K->pal[i]) * 0x100000001B3ull;
    return (h ^ (uint64_t)K->cx << 16 ^ K->cy ^ (uint64_t)K->sr[0x12] << 32) * 0x9E3779B97F4A7C15ull;
}

/* ---------------------------------------------------------------- el motor de copias */
static uint32_t op_de(uint32_t r) { static const uint8_t R[16] = { 0x00, 0x05, 0x06, 0x09, 0x0B, 0x0D, 0x0E, 0x50, 0x59, 0x6D, 0x90, 0x95, 0xAD, 0xD0, 0xD6, 0xDA }; for (uint32_t i = 0; i < 16; i++) if (R[i] == r) return i; return 2; }
static inline uint32_t op(uint32_t o, uint32_t d, uint32_t s)
{
    switch (o) { case 0: return 0; case 1: return s & d; case 2: return d; case 3: return s & ~d; case 4: return ~d; case 5: return s; case 6: return ~0u; case 7: return ~s & d; case 8: return s ^ d; case 9: return s | d;
    case 10: return ~s | ~d; case 11: return ~(s ^ d); case 12: return s | ~d; case 13: return ~s; case 14: return ~s | d; default: return ~s & ~d; }
}
static inline void punto(struct pc_maq *m, uint32_t a, uint32_t v, uint32_t n, uint32_t o) { for (uint32_t i = 0; i < n; i++, v >>= 8) { uint8_t *p = &m->vga[(a + i) & MASC]; *p = (uint8_t)op(o, *p, v & 255); } }
static uint32_t tinta(const struct pc_maq *m, int fondo) { return fondo ? m->gc[0] | (uint32_t)G(0x10) << 8 | (uint32_t)G(0x12) << 16 | (uint32_t)G(0x14) << 24 : m->gc[1] | (uint32_t)G(0x11) << 8 | (uint32_t)G(0x13) << 16 | (uint32_t)G(0x15) << 24; }
/* una linea del destino, d, desde la fuente: s, con su mascara (la memoria de video, o lo que ha mandado el procesador). Devuelve cuantos bytes de la fuente gasta */
static uint32_t linea(struct pc_maq *m, uint32_t d, const uint8_t *f, uint32_t s, uint32_t fm, uint32_t y)
{
    uint32_t md = K->md, n = (md >> 4 & 3) + 1, w = K->w, o = K->op, inv = K->mx & 2, tr = md & 8;
    if (md & 0x80) {                                             /* de un bit por punto, a color */
        uint32_t sk = n == 3 && tr ? G(0x2F) & 31u : (G(0x2F) & 7u) * n, b = sk / n, t = tinta(m, 0), z = tinta(m, 1), v; if (md & 0x40) { v = f[(s + ((K->src + y) & 7)) & fm]; for (uint32_t x = sk; x < w; x += n, b++) { uint32_t q = v >> (7 - (b & 7)) & 1; if (tr) { if (q != (inv != 0)) punto(m, d + x, inv ? z : t, n, o); } else punto(m, d + x, q ? t : z, n, o); } return 0; }
        uint32_t i = 0; for (uint32_t x = sk; x < w; x += n, b++) { i = b >> 3; uint32_t q = f[(s + i) & fm] >> (7 - (b & 7)) & 1; if (tr) { if (q != (inv != 0)) punto(m, d + x, inv ? z : t, n, o); } else punto(m, d + x, q ? t : z, n, o); }
        return i + 1;
    }
    if (md & 0x40) {                                             /* un dibujo de 8 x 8 */
        uint32_t pp = n == 1 ? 8 : n == 2 ? 16 : 32, sk = n == 3 ? G(0x2F) & 31u : (G(0x2F) & 7u) * n, b = sk / n; s += ((K->src + y) & 7) * pp;
        for (uint32_t x = sk; x < w; x += n, b++) { uint32_t v = 0, q = s + (b & 7) * n; for (uint32_t i = 0; i < n; i++) v |= (uint32_t)f[(q + i) & fm] << (8 * i); punto(m, d + x, v, n, o); }
        return 0;
    }
    if (tr) {                                                    /* lo que quede de un color, no se pinta */
        uint32_t k = n > 1 ? G(0x34) | (uint32_t)G(0x35) << 8 : G(0x34); if (n > 2) return w;
        for (uint32_t x = 0; x < w; x += n) { uint32_t v = 0, q = 0; for (uint32_t i = 0; i < n; i++) { v |= (uint32_t)f[(s + x + i) & fm] << (8 * i); q |= (uint32_t)m->vga[(d + x + i) & MASC] << (8 * i); } v = op(o, q, v) & (n > 1 ? 0xFFFF : 0xFF); if (v != k) punto(m, d + x, v, n, 5); }
        return w;
    }
    if (o == 5 && d + w <= m->vga_n && s + w <= fm + 1) { __builtin_memmove(m->vga + d, f + s, w); return w; }
    for (uint32_t x = 0; x < w; x++) { uint8_t *p = &m->vga[(d + x) & MASC]; *p = (uint8_t)op(o, *p, f[(s + x) & fm]); }
    return w;
}
static void acaba(struct pc_maq *m) { int q = K->quedan != 0; K->quedan = 0; K->n = 0; G(0x31) &= (uint8_t)~0x13; if (q) pcc_tlb_vacia(&m->c); }
static void empieza(struct pc_maq *m)
{
    uint32_t w = (G(0x20) | (uint32_t)G(0x21) << 8) + 1, h = (G(0x22) | (uint32_t)(G(0x23) & 7) << 8) + 1, pd = G(0x24) | (uint32_t)G(0x25) << 8, ps = G(0x26) | (uint32_t)G(0x27) << 8, d = (G(0x28) | (uint32_t)G(0x29) << 8 | (uint32_t)G(0x2A) << 16) & MASC, s = (G(0x2C) | (uint32_t)G(0x2D) << 8 | (uint32_t)G(0x2E) << 16) & MASC, md = G(0x30), n = (md >> 4 & 3) + 1;
    G(0x31) |= 1; K->md = (uint8_t)md; K->mx = G(0x33); K->op = (uint8_t)op_de(G(0x32)); K->w = w; K->h = h; K->pd = pd; K->d = d; K->src = s; K->y = 0;
    if (md & 2) { acaba(m); return; }                            /* de la pantalla al procesador: no lo usa nadie */
    if ((md & 4) && w <= BUFN) {                                 /* los datos los va a mandar el procesador */
        uint32_t t = w / n; K->ps = md & 0x40 ? md & 0x80 ? 8 : 64 * n : md & 0x80 ? K->mx & 1 ? (t + 31) / 32 * 4 : (t + 7) / 8 : (w + 3) & ~3u; if (!K->ps) K->ps = 1;
        K->n = 0; K->quedan = md & 0x40 ? 1 : h; pcc_tlb_vacia(&m->c); return;
    }
    if ((K->mx & 4) && (md & 0xC8) == 0xC0) {                    /* relleno liso */
        uint32_t t = tinta(m, 0); if (n == 1 && K->op == 5) { for (uint32_t y = 0; y < h; y++, d += pd) for (uint32_t x = 0; x < w; ) { uint32_t a = (d + x) & MASC, k = m->vga_n - a < w - x ? m->vga_n - a : w - x; __builtin_memset(m->vga + a, (int)(t & 255), k); x += k; } }
        else for (uint32_t y = 0; y < h; y++, d += pd) for (uint32_t x = 0; x < w; x += n) punto(m, d + x, t, n, K->op);
        acaba(m); return;
    }
    if (md & 0x40) { s &= ~((md & 0x80 ? 8u : n == 1 ? 64u : n == 2 ? 128u : 256u) - 1); for (uint32_t y = 0; y < h; y++, d += pd) (void)linea(m, d & MASC, m->vga, s, MASC, y); acaba(m); return; }
    if ((md & 0x81) == 1) {                                      /* hacia atras: las direcciones son las del ultimo byte */
        for (uint32_t y = 0; y < h; y++, d -= pd, s -= ps) {
            uint32_t a = (d - w + 1) & MASC, b = (s - w + 1) & MASC; if (K->op == 5 && !(md & 8)) { (void)linea(m, a, m->vga, b, MASC, y); continue; }
            if (md & 8) { uint32_t k = n > 1 ? G(0x34) | (uint32_t)G(0x35) << 8 : G(0x34); if (n > 2) break; for (uint32_t x = w; x >= n; x -= n) { uint32_t v = 0, q = 0; for (uint32_t i = 0; i < n; i++) { v |= (uint32_t)m->vga[(b + x - n + i) & MASC] << (8 * i); q |= (uint32_t)m->vga[(a + x - n + i) & MASC] << (8 * i); } v = op(K->op, q, v) & (n > 1 ? 0xFFFF : 0xFF); if (v != k) punto(m, a + x - n, v, n, 5); } continue; }
            for (uint32_t x = w; x--; ) { uint8_t *p = &m->vga[(a + x) & MASC]; *p = (uint8_t)op(K->op, *p, m->vga[(b + x) & MASC]); }
        }
        acaba(m); return;
    }
    int solapa = K->op == 5 && !(md & 0xC8) && d > s && d < s + w; if (solapa) { for (uint32_t y = 0; y < h; y++, d += pd, s += ps) for (uint32_t x = 0; x < w; x++) m->vga[(d + x) & MASC] = m->vga[(s + x) & MASC]; acaba(m); return; }      /* hacia delante y encima de si misma: byte a byte, como la de verdad */
    for (uint32_t y = 0; y < h; y++, d += pd) { uint32_t g = linea(m, d & MASC, m->vga, s & MASC, MASC, y); s += md & 0x80 ? g : ps; }
    acaba(m);
}
static void llega(struct pc_maq *m, uint8_t v)                  /* un byte del procesador para el motor */
{
    K->buf[K->n++] = v; if (K->n < K->ps) return;
    K->n = 0; if (K->md & 0x40) { for (uint32_t y = 0; y < K->h; y++) (void)linea(m, (K->d + y * K->pd) & MASC, K->buf, 0, BUFN - 1, y); K->quedan = 1; }
    else (void)linea(m, (K->d + K->y++ * K->pd) & MASC, K->buf, 0, BUFN - 1, 0);
    if (K->quedan == 1) { acaba(m); K->sobra = 1; } else K->quedan--;
}

/* ---------------------------------------------------------------- los registros */
static void gr_e(struct pc_maq *m, uint32_t i, uint8_t v)
{
    if (i < 9) { if (i != 5) { m->gc[i] = v; return; } uint8_t x = m->gc[5] ^ v; m->gc[5] = v; if ((x & 7) && EXT && (G(0x0B) & 4)) pcc_tlb_vacia(&m->c); return; }
    if (i > 0x39) return;
    uint8_t a = G(i); if (i == 0x31) { G(0x31) = v; if ((a & 4) && !(v & 4)) acaba(m); else if (!(a & 2) && (v & 2)) empieza(m); return; }
    if (i == 0x21 || i == 0x23 || i == 0x25 || i == 0x27) v &= 0x1F; else if (i == 0x2A || i == 0x2E) v &= 0x3F;
    G(i) = v; if (i <= 0x0B && a != v) pcc_tlb_vacia(&m->c);
    if (i == 0x2A && (G(0x31) & 0x80)) empieza(m);
}
static uint8_t gr_l(const struct pc_maq *m, uint32_t i) { return i < 9 ? m->gc[i] : i < 0x3A ? G(i) : 0xFF; }
/* los mismos, en memoria: que registro es cada byte (FFh, ninguno) */
static uint32_t en_mem(uint32_t o)
{
    static const uint8_t R[0x22] = { 0x00, 0x10, 0x12, 0x14, 0x01, 0x11, 0x13, 0x15, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0xFF, 0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0xFF, 0x32, 0x33, 0x34, 0x35, 0xFF, 0xFF, 0x38, 0x39 };
    return o < sizeof R ? R[o] : o == 0x40 ? 0x31 : 0xFF;
}
static uint8_t mem_reg_l(const struct pc_maq *m, uint32_t o) { uint32_t r = en_mem(o); return r == 0xFF ? 0xFF : gr_l(m, r); }
static void mem_reg_e(struct pc_maq *m, uint32_t o, uint8_t v) { uint32_t r = en_mem(o); if (r != 0xFF) gr_e(m, r, v); }
static uint32_t estira(const struct pc_maq *m, uint32_t a) { return ((G(0x0B) & 0x14) == 0x14 ? a << 4 : G(0x0B) & 2 ? a << 3 : a) & MASC; }
static void vid_e(struct pc_maq *m, uint32_t f, uint32_t a, uint8_t v)      /* f: donde lo ha escrito; a: en la memoria de video */
{
    if (K->quedan) { K->ult = f; llega(m, v); return; }
    if (K->sobra) { if ((f & 3) && f == K->ult + 1) { K->ult = f; return; } K->sobra = 0; }      /* lo que sobra de los cuatro bytes en los que iba el ultimo */
    uint32_t md = m->gc[5] & 7, n = (G(0x0B) & 0x14) == 0x14 ? 2 : 1; a = estira(m, a); if ((md != 4 && md != 5) || !(G(0x0B) & 4)) { m->vga[a] = v; return; }
    for (uint32_t x = 0; x < 8; x++, v = (uint8_t)(v << 1)) if ((v & 0x80) || md == 5) punto(m, a + x * n, tinta(m, !(v & 0x80)), n, 5);      /* ocho puntos de una vez */
}
uint8_t pcir_lee(struct pc_maq *m, uint32_t f)
{
    if (f >= 0xB8000u && f < 0xB8100u && (K->sr[0x17] & 0x44) == 4) return mem_reg_l(m, f & 255);
    if (f >= 0xB0000u) return 0xFF;
    uint32_t a = vent(m, f - 0xA0000u); return a == 0xFFFFFFFFu ? 0xFF : m->vga[estira(m, a)];
}
void pcir_esc(struct pc_maq *m, uint32_t f, uint8_t v)
{
    if (f >= 0xB8000u && f < 0xB8100u && (K->sr[0x17] & 0x44) == 4) { mem_reg_e(m, f & 255, v); return; }
    if (f >= 0xB0000u) return;
    uint32_t a = vent(m, f - 0xA0000u); if (a != 0xFFFFFFFFu || K->quedan) vid_e(m, f, a, v);
}
/* por el bus: la memoria seguida (32 MB, con la entrada del motor a los 16) y los registros en su propia pagina */
int pcir_bus_l(struct pc_maq *m, uint32_t f, uint8_t *v)
{
    if (!pcir_hay(m) || !pci(m) || !(K->orden & 2)) return 0;
    if (f - K->bar1 < 4096) { uint32_t o = f - K->bar1; *v = o >= 0x100 && o < 0x200 ? mem_reg_l(m, o - 0x100) : o < 0x100 ? pcv_in(m, 0x3C0 + (o & 0x1F)) : 0xFF; return 1; }
    uint32_t o = f - K->bar; if (o >= 0x2000000u) return 0;
    if (o >= m->vga_n) { *v = 0xFF; return 1; }
    *v = (K->sr[0x17] & 0x44) == 0x44 && o >= m->vga_n - 256 ? mem_reg_l(m, o & 255) : m->vga[estira(m, o)]; return 1;
}
int pcir_bus_e(struct pc_maq *m, uint32_t f, uint8_t v)
{
    if (!pcir_hay(m) || !pci(m) || !(K->orden & 2)) return 0;
    if (f - K->bar1 < 4096) { uint32_t o = f - K->bar1; if (o >= 0x100 && o < 0x200) mem_reg_e(m, o - 0x100, v); else if (o < 0x100) pcv_out(m, 0x3C0 + (o & 0x1F), v); return 1; }
    uint32_t o = f - K->bar; if (o >= 0x2000000u) return 0;
    if (o >= 0x1000000u && o < 0x1400000u) { if (K->quedan) { K->ult = f; llega(m, v); } return 1; }
    if ((K->sr[0x17] & 0x44) == 0x44 && o < m->vga_n && o >= m->vga_n - 256) mem_reg_e(m, o & 255, v); else if (o < m->vga_n || K->quedan) vid_e(m, f, o & MASC, v);
    return 1;
}
/* los puertos de la VGA que tienen algo mas. 1: es suyo */
int pcir_in(struct pc_maq *m, uint32_t p, uint8_t *v)
{
    uint32_t i;
    switch (p) {
    case 0x3C5: i = m->seq_i; if ((i & 31) == 0x10 || (i & 31) == 0x11) i &= 31; if (i < 6 || i > 31) return 0;
        *v = K->sr[i];
        if (i == 8) *v = (uint8_t)((*v & 0x7B) | (*v & 1) << 2 | (*v & 2) << 6);      /* SOMA_1292_QUE_ESPERA: los dos hilos del monitor (DDC), sin monitor que conteste: se lee lo que se pone */
        return 1;
    case 0x3C6: if (++K->dac_n < 5) return 0;                    /* a la quinta lectura seguida sale el registro escondido */
        K->dac_n = 0; *v = K->dac; return 1;
    case 0x3C9: if (!(K->sr[0x12] & 2)) return 0;
        *v = K->pal[(m->dac_l & 15) * 3 + m->dac_c]; if (++m->dac_c == 3) { m->dac_c = 0; m->dac_l++; } return 1;
    case 0x3CF: i = m->gc_i; if (i < 9) return 0;
        *v = gr_l(m, i); return 1;
    case 0x3D5: i = m->crtc_i; if (i < 0x19 || i > 0x27) return 0;
        *v = i == 0x24 ? (uint8_t)(m->attr_ff << 7) : i == 0x26 ? m->attr_i & 63 : K->cr[i - 0x18]; return 1;
    case 0x3C8: K->dac_n = 0; return 0;
    default: return 0;
    }
}
int pcir_out(struct pc_maq *m, uint32_t p, uint8_t v)
{
    uint32_t i, ab = K->sr[6] == 0x12;                          /* SR6: la llave de los registros propios */
    switch (p) {
    case 0x3C5: i = m->seq_i; if ((i & 31) == 0x10 || (i & 31) == 0x11) { if (!ab) return 1; uint32_t a = (uint32_t)v << 3 | i >> 5; if (i & 1) K->cy = (uint16_t)a; else K->cx = (uint16_t)a; K->sr[i & 31] = v; return 1; }
        if (i < 6) return 0;
        if (i == 6) { K->sr[6] = (v & 0x17) == 0x12 ? 0x12 : 0x0F; return 1; }
        if (i > 31 || !ab) return 1;
        if (i == 0x17) v = (uint8_t)((K->sr[i] & 0x38) | (v & 0xC7));
        { uint8_t a = K->sr[i]; K->sr[i] = v; if (a != v && (i == 7 || i == 0x17)) pcc_tlb_vacia(&m->c); if (i == 7) pcir_mira(m); }
        return 1;
    case 0x3C6: if (K->dac_n == 4) { K->dac_n = 0; K->dac = v; pcir_mira(m); return 1; }
        K->dac_n = 0; return 0;
    case 0x3C9: if (!(K->sr[0x12] & 2)) return 0;
        K->pal[(m->dac_i & 15) * 3 + m->dac_c] = v & 63; if (++m->dac_c == 3) { m->dac_c = 0; m->dac_i++; } return 1;
    case 0x3CF: i = m->gc_i; if (i < 9 && i != 5) return 0;
        if (i == 5 || ab) gr_e(m, i, v);
        return 1;
    case 0x3D5: i = m->crtc_i; if (i < 0x19) return 0;
        if (ab && i < 0x1E) { K->cr[i - 0x18] = v; pcir_mira(m); }
        return 1;
    default: return 0;
    }
}
void pcir_normal(struct pc_maq *m)                              /* un modo de los de siempre: lo propio, fuera */
{
    if (!pcir_hay(m)) return;
    K->sr[7] &= 0xF0; K->sr[0x12] = 0; G(9) = G(0x0A) = G(0x0B) = 0; K->cr[2] = K->cr[3] = K->cr[5] = 0; K->dac = 0; K->quedan = 0; K->sobra = 0; G(0x31) = 0; m->sv.cir = 0;
}
void pcir_enciende(struct pc_maq *m)
{
    __builtin_memset(K, 0, sizeof *K); if (!pcir_hay(m)) return;
    uint32_t mb = m->vga_n >> 20; K->sr[6] = 0x0F; K->sr[0x0F] = mb == 1 ? 0x10 : mb == 2 ? 0x18 : 0x98; K->sr[0x15] = (uint8_t)(mb == 1 ? 2 : mb == 2 ? 3 : 4); K->sr[0x17] = pci(m) ? 0x20 : 0x38; K->sr[0x1F] = pci(m) ? 0x2D : 0x22; if (pci(m)) G(0x18) = 0x0F;
    K->cr[0x27 - 0x18] = pci(m) ? 0xB8 : 0x98; K->bar = PC_LFB; K->bar1 = PC_LFB + 0x2000000u; K->orden = 3; m->c.lin_ini = K->bar; m->c.lin_n = pci(m) ? 0x2000000u : 0;
}
/* ---------------------------------------------------------------- el bus PCI */
uint32_t pcir_conf(const struct pc_maq *m, uint32_t r) { switch (r) { case 0: return 0x00B81013; case 4: return 0x02000000u | K->orden; case 8: return 0x03000000; case 16: return K->bar | 8; case 20: return K->bar1; default: return 0; } }
void pcir_conf_e(struct pc_maq *m, uint32_t r, uint32_t d) { if (r == 4) K->orden = d & 0x27; else if (r == 16) K->bar = d & 0xFE000000u; else if (r == 20) K->bar1 = d & 0xFFFFF000u; else return; m->c.lin_ini = K->bar; pcc_tlb_vacia(&m->c); }

/* ---------------------------------------------------------------- la BIOS: sus modos (INT 10h, AH = 0) y sus preguntas (AH = 12h, BL desde 80h) */
static const struct { uint8_t n, bpp; uint16_t w, h; } MOD[] = { { 0x5C, 8, 800, 600 }, { 0x5E, 8, 640, 400 }, { 0x5F, 8, 640, 480 }, { 0x60, 8, 1024, 768 }, { 0x64, 16, 640, 480 }, { 0x65, 16, 800, 600 }, { 0x66, 15, 640, 480 }, { 0x67, 15, 800, 600 }, { 0x68, 15, 1024, 768 },
    { 0x69, 15, 1280, 1024 }, { 0x6D, 8, 1280, 1024 }, { 0x71, 24, 640, 480 }, { 0x74, 16, 1024, 768 }, { 0x75, 16, 1280, 1024 }, { 0x78, 24, 800, 600 }, { 0x79, 24, 1024, 768 } };
static int cual(const struct pc_maq *m, uint32_t n) { for (uint32_t i = 0; i < sizeof MOD / sizeof *MOD; i++) if (MOD[i].n == n) return (uint32_t)MOD[i].w * ((MOD[i].bpp + 7u) / 8) * MOD[i].h <= m->vga_n ? (int)i : -1; return -1; }
int pcir_cabe(const struct pc_maq *m, uint32_t modo) { return pcir_hay(m) && cual(m, modo & 127) >= 0; }
int pcir_modo(struct pc_maq *m, uint32_t modo)                  /* 1: era suyo */
{
    int k = pcir_hay(m) ? cual(m, modo & 127) : -1; if (k < 0) return 0;
    uint32_t w = MOD[k].w, h = MOD[k].h, b = MOD[k].bpp, paso = w * ((b + 7) / 8), ht = w / 8 + w / 32, vt = h + h / 20 + 13, vs = h + 3; uint8_t *r = m->crtc;
    (void)pcv_modo(m, 0x13, 0); m->modo = (uint8_t)(modo & 127); m->misc = 0xEF; K->sr[6] = 0x12;
    r[0] = (uint8_t)(ht - 5); r[1] = (uint8_t)(w / 8 - 1); r[2] = (uint8_t)(w / 8); r[3] = (uint8_t)(0x80 | ((ht - 1) & 31)); r[4] = (uint8_t)(w / 8 + 4); r[5] = (uint8_t)(((ht - 1) & 32) << 2 | ((w / 8 + 12) & 31)); r[6] = (uint8_t)(vt - 2);
    r[7] = (uint8_t)(((vt - 2) >> 8 & 1) | ((h - 1) >> 8 & 1) << 1 | (vs >> 8 & 1) << 2 | (h >> 8 & 1) << 3 | 0x10 | ((vt - 2) >> 9 & 1) << 5 | ((h - 1) >> 9 & 1) << 6 | (vs >> 9 & 1) << 7); r[9] = (uint8_t)(0x40 | (h >> 9 & 1) << 5); r[0x10] = (uint8_t)vs; r[0x11] = (uint8_t)(0x20 | ((vs + 6) & 15)); r[0x12] = (uint8_t)(h - 1);
    r[0x13] = (uint8_t)(paso / 8); r[0x14] = 0; r[0x15] = (uint8_t)h; r[0x16] = (uint8_t)(vt - 1); r[0x17] = 0xC3; r[0x18] = 0xFF; m->seq[4] = 0x0E; m->gc[5] = 0x40; m->gc[6] = 5;
    K->cr[3] = (uint8_t)(0x22 | (paso / 8 >> 4 & 0x10)); G(0x0B) = 0; K->dac = b == 8 ? 0 : b == 15 ? 0xF0 : b == 16 ? 0xE1 : 0xE5; K->sr[7] = (uint8_t)((K->sr[7] & 0xF0) | 1 | (b == 8 ? 0 : b == 24 ? 4 : 6)); pcir_mira(m); pcc_tlb_vacia(&m->c);
    if (!(modo & 0x80) && !m->vig_on) __builtin_memset(m->vga, 0, m->vga_n);
    struct pcc *c = &m->c; pcc_e8(c, 0x449, (uint8_t)(modo & 127)); pcc_e16(c, 0x44A, (uint16_t)(w / 8)); pcc_e16(c, 0x44C, 0); pcc_e16(c, 0x44E, 0); pcc_e16(c, 0x450, 0); pcc_e8(c, 0x462, 0); pcc_e8(c, 0x484, (uint8_t)(h / 16 - 1)); pcc_e16(c, 0x485, 16); pcb_letra(m, 16);
    return 1;
}
int pcir_pregunta(struct pc_maq *m)                             /* 1: contestada */
{
    struct pcc *c = &m->c; if (!pcir_hay(m)) return 0;
    switch (BL) {
    case 0x80: AX = pci(m) ? 0x0039 : 0x0018; BX = 0; return 1;                                      /* que chip es */
    case 0x81: AX = 0x0100; return 1;                                                               /* la version de esta BIOS */
    case 0x82: AL = 0; AH = 0xAF; return 1;                                                         /* la revision del chip */
    case 0x85: AL = (uint8_t)(m->vga_n >> 16); return 1;                                            /* memoria, de 64 en 64 KB */
    case 0x9A: AX = 0x4060; CX = 0x1132; return 1;
    case 0xA0: { int k = cual(m, AL & 127); AH = (uint8_t)(k >= 0 || (AL & 127) <= 0x13); BX = 0; return 1; }      /* si tiene ese modo */
    case 0xA1: BX = 0x0E00; return 1;                                                               /* que monitor: uno de color */
    case 0xA2: AL = 7; return 1;                                                                    /* de 31,5 a 64 kHz */
    case 0xAE: AL = 1; return 1;
    default: return 0;
    }
}
