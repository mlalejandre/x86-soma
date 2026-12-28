/* SOMA_1206_PC_VGA: la tarjeta VGA de SOMA PC: 256 KB en cuatro planos, los modos de texto, CGA, EGA y VGA (planares y encadenados), Mode X y los
 * trucos de registros que usan los juegos (principio de la pantalla, division, panoramica, paleta). La imagen sale de lo que dicen los registros,
 * no del numero del modo: asi valen los modos que se inventa cada juego.
 *
 * Los planos van entrelazados: el byte p del desplazamiento d esta en vga[d * 4 + p]. En el modo encadenado (13h) la direccion de la CPU es
 * directamente la de vga[], y se escribe como en la memoria normal. */
#include "pc_maq.h"
#include "pc_letra.h"
#include "pc_letra8.h"

#define PZ(p, v, n) __builtin_memset((p), (v), (n))
#define GC(i) m->gc[i]
#define SEQ4 m->seq[4]

/* ---------------------------------------------------------------- la memoria */
/* que ventana de A0000-BFFFF atiende la tarjeta: 0, A0000 128 KB; 1, A0000 64 KB; 2, B0000 32 KB; 3, B8000 32 KB */
static int ventana(const struct pc_maq *m) { return (m->gc[6] >> 2) & 3; }
static int texto_b8(const struct pc_maq *m) { return ventana(m) == 3; }           /* texto y CGA: aparte, en vram[] */
uint8_t *pcv_pagina(struct pc_maq *m, uint32_t f)
{
    if (m->cir.sr[7] & 1) return pcir_pagina(m, f);            /* SOMA_1245_PC_CIRRUS */
    if (m->sv.on && m->sv.bpp > 4) { uint32_t a = (m->sv.banco << 16) + (f - 0xA0000u); return f < 0xB0000u && a < m->vga_n ? m->vga + a : 0; }     /* SOMA_1214_PC_SVGA */
    if (texto_b8(m)) return f >= 0xB8000u ? m->vram + (f - 0xB8000u) : 0;
    if (f < 0xB0000u && (SEQ4 & 8) && ventana(m) < 2 && (m->seq[2] & 15) == 15) return m->vga + (f - 0xA0000u);   /* encadenado: memoria sin mas */
    return 0;
}
static int32_t dentro(const struct pc_maq *m, uint32_t f)      /* el desplazamiento, o -1 */
{
    int v = ventana(m);
    if (v == 0) return (int32_t)((f - 0xA0000u) & 0xFFFF);
    if (v == 1) return f < 0xB0000u ? (int32_t)((f - 0xA0000u) + (m->sv.on ? (m->sv.banco << 16) & (m->vga_n / 4 - 1) : 0)) : -1;
    if (v == 2) return f >= 0xB0000u && f < 0xB8000u ? (int32_t)(f - 0xB0000u) : -1;
    return -1;
}
static const uint32_t PL[16] = { 0, 0xFFu, 0xFF00u, 0xFFFFu, 0xFF0000u, 0xFF00FFu, 0xFFFF00u, 0xFFFFFFu, 0xFF000000u, 0xFF0000FFu, 0xFF00FF00u, 0xFF00FFFFu, 0xFFFF0000u, 0xFFFF00FFu, 0xFFFFFF00u, 0xFFFFFFFFu };      /* un byte por plano */
static inline void tarda(struct pc_maq *m) { m->c.quedan -= (int32_t)(m->ipms >> 14); }      /* cada byte, unos 60 ns: el procesador espera a la tarjeta, por muy rapido que sea */
uint8_t pcv_lee(struct pc_maq *m, uint32_t f)
{
    if (m->cir.sr[7] & 1) return pcir_lee(m, f);
    int32_t a = dentro(m, f); if (a < 0) return 0xFF;
    if (SEQ4 & 8) return m->vga[a];
    /* SOMA_1245_PC_CIRRUS: los cuatro planos de una vez, en una palabra de 32 bits: Windows sin controlador dibuja todo por aqui */
    uint32_t q; const uint8_t *p = m->vga + (uint32_t)a * 4; __builtin_memcpy(&q, p, 4); __builtin_memcpy(m->pestillo, &q, 4); tarda(m);
    if (GC(5) & 8) { q = (q ^ PL[GC(2) & 15]) & PL[GC(7) & 15]; q |= q >> 16; q |= q >> 8; return (uint8_t)~q; }      /* modo de lectura 1: que puntos son de ese color */
    return p[GC(4) & 3];
}
void pcv_esc(struct pc_maq *m, uint32_t f, uint8_t v)
{
    if (m->cir.sr[7] & 1) { pcir_esc(m, f, v); return; }
    int32_t a = dentro(m, f); if (a < 0) return;
    uint32_t planos = m->seq[2] & 15;
    if (SEQ4 & 8) { if (planos >> (a & 3) & 1) m->vga[a] = v; return; }
    uint8_t *p = m->vga + (uint32_t)a * 4, mb = GC(8); int modo = GC(5) & 3, op = (GC(3) >> 3) & 3, gi = GC(3) & 7; uint32_t l, x, z = PL[planos], k; tarda(m);
    __builtin_memcpy(&l, m->pestillo, 4); __builtin_memcpy(&k, p, 4);
    if (modo == 1) { k = (k & ~z) | (l & z); __builtin_memcpy(p, &k, 4); return; }
    uint8_t r = (uint8_t)(v >> gi | v << ((8 - gi) & 7));
    if (modo == 0) { uint32_t s = PL[GC(1) & 15]; x = (r * 0x01010101u & ~s) | (PL[GC(0) & 15] & s); }
    else if (modo == 2) x = PL[v & 15];
    else { mb &= r; x = PL[GC(0) & 15]; }
    if (op == 1) x &= l; else if (op == 2) x |= l; else if (op == 3) x ^= l;
    uint32_t b = mb * 0x01010101u; x = (x & b) | (l & ~b); k = (k & ~z) | (x & z); __builtin_memcpy(p, &k, 4);
}

/* ---------------------------------------------------------------- los registros */
/* 3DAh: el barrido, a 70 cuadros por segundo y 449 lineas (60 y 525 con 480 visibles) */
static void barrido(const struct pc_maq *m, uint32_t *cu, uint32_t *nl, uint32_t *vis) { int alto = (m->misc & 0xC0) == 0xC0; if (m->sv.on) { *cu = 16667; *vis = m->sv.h; *nl = *vis + *vis / 20 + 13; return; } *cu = alto ? 16683 : 14268; *nl = alto ? 525 : 449; *vis = alto ? 480 : (m->misc & 0xC0) == 0x80 ? 350 : 400; }
/* cuantos microsegundos faltan para el ultimo final de pantalla de los proximos us; us si no hay ninguno */
uint32_t pcv_retrazo(const struct pc_maq *m, uint32_t us)
{
    uint32_t cu, nl, vis; barrido(m, &cu, &nl, &vis);
    uint32_t en = (uint32_t)(pcm_ahora(m) * 1000000u / PC_HZ % cu), v = vis * cu / nl, d = v > en ? v - en : v + cu - en;     /* el primero */
    if (d >= us) return us;
    return d + (us - 1 - d) / cu * cu;
}
static uint8_t estado(struct pc_maq *m)
{
    uint32_t cu, nl, vis; barrido(m, &cu, &nl, &vis);
    uint32_t en = (uint32_t)(pcm_ahora(m) * 1000000u / PC_HZ % cu), li = en * nl / cu, h = (en * nl % cu) * 100u / cu;
    m->attr_ff = 0;
    return (uint8_t)((li >= vis || h >= 80 ? 1 : 0) | (li >= vis + 10 && li < vis + 12 ? 8 : 0));
}
uint8_t pcv_in(struct pc_maq *m, uint32_t p)
{
    uint8_t q; if (pcir_hay(m) && pcir_in(m, p, &q)) return q;
    switch (p) {
    case 0x3C0: return m->attr_i;
    case 0x3C1: return m->attr[m->attr_i & 31];
    case 0x3C2: return 0x10;
    case 0x3C4: return m->seq_i;
    case 0x3C5: return m->seq[m->seq_i & 7];
    case 0x3C6: return m->dac_m;
    case 0x3C7: return m->dac_lee ? 3 : 0;
    case 0x3C8: return m->dac_i;
    case 0x3C9: { uint8_t v = m->dac[(m->dac_l * 3u + m->dac_c) % 768u]; if (++m->dac_c == 3) { m->dac_c = 0; m->dac_l++; } return v; }
    case 0x3CC: return m->misc;
    case 0x3CE: return m->gc_i;
    case 0x3CF: return m->gc[m->gc_i & 15];
    case 0x3D4: return m->crtc_i;
    case 0x3D5: return m->crtc[m->crtc_i & 31];
    case 0x3D8: return m->cga_modo;
    case 0x3D9: return m->cga_color;
    case 0x3DA: return estado(m);
    default: return 0xFF;
    }
}
/* los registros de color de la CGA (3D8h y 3D9h): una VGA no los tiene, pero los juegos de los ochenta los escriben sin pasar por la BIOS */
void pcv_cga(struct pc_maq *m)
{
    if (m->modo < 4 || m->modo > 6) return;
    uint8_t v = m->cga_color, b = v & 0x10; int i;
    if (m->cga_modo & 0x10) { m->attr[0] = 0; for (i = 1; i < 16; i++) m->attr[i] = (uint8_t)((v & 7) | (v & 8) << 1); return; }
    m->attr[0] = (uint8_t)((v & 7) | (v & 8) << 1);
    if (m->cga_modo & 4) { m->attr[1] = b | 3; m->attr[2] = b | 4; m->attr[3] = b | 7; }                   /* sin color: cian, rojo y blanco */
    else for (i = 1; i < 4; i++) m->attr[i] = (uint8_t)(b | (i * 2 + (v >> 5 & 1)));
}
void pcv_out(struct pc_maq *m, uint32_t p, uint8_t v)
{
    if (pcir_hay(m) && pcir_out(m, p, v)) return;
    switch (p) {
    case 0x3C0: if (!m->attr_ff) m->attr_i = v; else m->attr[m->attr_i & 31] = v; m->attr_ff ^= 1; break;
    case 0x3C2: m->misc = v; break;
    case 0x3C4: m->seq_i = v; break;
    case 0x3C5: { uint32_t i = m->seq_i & 7; uint8_t a = m->seq[i]; m->seq[i] = v; if ((i == 4 && ((a ^ v) & 8)) || (i == 2 && (SEQ4 & 8) && ((a & 15) == 15) != ((v & 15) == 15))) pcc_tlb_vacia(&m->c); break; }
    case 0x3C6: m->dac_m = v; break;
    case 0x3C7: m->dac_l = v; m->dac_c = 0; m->dac_lee = 1; break;
    case 0x3C8: m->dac_i = v; m->dac_c = 0; m->dac_lee = 0; break;
    case 0x3C9: m->dac[(m->dac_i * 3u + m->dac_c) % 768u] = m->sv.dac8 ? v : v & 63; if (++m->dac_c == 3) { m->dac_c = 0; m->dac_i++; } break;
    case 0x3CE: m->gc_i = v; break;
    case 0x3CF: { uint32_t i = m->gc_i & 15; uint8_t a = m->gc[i]; m->gc[i] = v; if (i == 6 && a != v) pcc_tlb_vacia(&m->c); break; }
    case 0x3D4: m->crtc_i = v; break;
    case 0x3D5: { uint32_t i = m->crtc_i & 31; if (i < 7 && (m->crtc[0x11] & 0x80)) break; if (i == 7 && (m->crtc[0x11] & 0x80)) v = (uint8_t)((m->crtc[7] & ~0x10) | (v & 0x10)); m->crtc[i] = v; if (m->cir.sr[7] & 1) pcir_mira(m); break; }
    case 0x3D8: m->cga_modo = v; pcv_cga(m); break;
    case 0x3D9: m->cga_color = v; pcv_cga(m); break;
    default: break;
    }
}

/* ---------------------------------------------------------------- los modos de la BIOS */
/* columnas, letras de alto, registros: misc, seq1, seq4, gc5, gc6, crtc: 1 fin horizontal, 9 linea maxima, 12 fin vertical, 13 ancho, 14, 17 */
struct modo { uint8_t modo, col, alto, misc, s1, s4, g5, g6, c1, c9, c12, c13, c14, c17; };
static const struct modo MODOS[] = {
    { 0x00, 40, 16, 0x67, 8, 2, 0x10, 0x0E, 39, 0x4F, 0x8F, 0x14, 0x1F, 0xA3 }, { 0x01, 40, 16, 0x67, 8, 2, 0x10, 0x0E, 39, 0x4F, 0x8F, 0x14, 0x1F, 0xA3 },
    { 0x02, 80, 16, 0x67, 0, 2, 0x10, 0x0E, 79, 0x4F, 0x8F, 0x28, 0x1F, 0xA3 }, { 0x03, 80, 16, 0x67, 0, 2, 0x10, 0x0E, 79, 0x4F, 0x8F, 0x28, 0x1F, 0xA3 },
    { 0x04, 40, 8, 0x63, 9, 2, 0x30, 0x0F, 39, 0xC1, 0x8F, 0x14, 0, 0xA2 }, { 0x05, 40, 8, 0x63, 9, 2, 0x30, 0x0F, 39, 0xC1, 0x8F, 0x14, 0, 0xA2 },
    { 0x06, 80, 8, 0x63, 1, 6, 0, 0x0D, 79, 0xC1, 0x8F, 0x28, 0, 0xC2 }, { 0x07, 80, 16, 0x67, 0, 2, 0x10, 0x0E, 79, 0x4F, 0x8F, 0x28, 0x1F, 0xA3 },
    { 0x0D, 40, 8, 0x63, 9, 6, 0, 5, 39, 0xC0, 0x8F, 0x14, 0, 0xE3 }, { 0x0E, 80, 8, 0x63, 1, 6, 0, 5, 79, 0xC0, 0x8F, 0x28, 0, 0xE3 },
    { 0x0F, 80, 14, 0xA3, 1, 6, 0, 5, 79, 0x40, 0x5D, 0x28, 0, 0xE3 }, { 0x10, 80, 14, 0xA3, 1, 6, 0, 5, 79, 0x40, 0x5D, 0x28, 0, 0xE3 },
    { 0x11, 80, 16, 0xE3, 1, 6, 0, 5, 79, 0x40, 0xDF, 0x28, 0, 0xE3 }, { 0x12, 80, 16, 0xE3, 1, 6, 0, 5, 79, 0x40, 0xDF, 0x28, 0, 0xE3 },
    { 0x13, 40, 8, 0x63, 1, 0x0E, 0x40, 5, 79, 0x41, 0x8F, 0x28, 0x40, 0xA3 },
};
static int de200(int modo) { return modo >= 4 && modo <= 0x0E && modo != 7; }        /* los de la CGA y la EGA de 200 lineas: 16 colores, el bit 4 es el brillo */
static void paleta(struct pc_maq *m, int modo)
{
    for (int i = 0; i < 256; i++) {
        uint8_t *d = &m->dac[i * 3];
        if (de200(modo)) { int b = i >> 4 & 1, k = i & 7; d[0] = (uint8_t)((k >> 2 & 1) * 42 + b * 21); d[1] = (uint8_t)(k == 6 && !b ? 21 : (k >> 1 & 1) * 42 + b * 21); d[2] = (uint8_t)((k & 1) * 42 + b * 21); if (i > 63) d[0] = d[1] = d[2] = 0; continue; }
        if (modo != 0x13) { d[0] = (uint8_t)((i >> 2 & 1) * 42 + (i >> 5 & 1) * 21); d[1] = (uint8_t)((i >> 1 & 1) * 42 + (i >> 4 & 1) * 21); d[2] = (uint8_t)((i & 1) * 42 + (i >> 3 & 1) * 21); if (i > 63) d[0] = d[1] = d[2] = 0; continue; }
        if (i < 16) { int k = i == 6 ? 0x14 : i < 8 ? i : i + 0x30; d[0] = (uint8_t)((k >> 2 & 1) * 42 + (k >> 5 & 1) * 21); d[1] = (uint8_t)((k >> 1 & 1) * 42 + (k >> 4 & 1) * 21); d[2] = (uint8_t)((k & 1) * 42 + (k >> 3 & 1) * 21); }
        else if (i < 32) { static const uint8_t G[16] = { 0, 5, 8, 11, 14, 17, 20, 24, 28, 32, 36, 40, 45, 50, 56, 63 }; d[0] = d[1] = d[2] = G[i - 16]; }
        else if (i < 248) {                                   /* 24 tonos por 3 intensidades y 3 saturaciones */
            static const uint8_t V[9][5] = { { 0, 16, 31, 47, 63 }, { 31, 39, 47, 55, 63 }, { 45, 49, 54, 58, 63 }, { 0, 7, 14, 21, 28 }, { 14, 17, 21, 24, 28 }, { 20, 22, 24, 26, 28 }, { 0, 4, 8, 12, 16 }, { 8, 10, 12, 14, 16 }, { 11, 12, 13, 15, 16 } };
            const uint8_t *v = V[(i - 32) / 24]; int h = (i - 32) % 24, s = h / 4, q = h % 4; uint8_t a = v[0], b = v[4], x = v[q], y = v[4 - q];
            uint8_t rgb[6][3] = { { x, a, b }, { b, a, y }, { b, x, a }, { y, b, a }, { a, b, x }, { a, y, b } };
            for (int k = 0; k < 3; k++) d[k] = rgb[s][k];
        } else d[0] = d[1] = d[2] = 0;
    }
}
/* 1 si es un modo que existe. limpia: tambien la memoria */
int pcv_modo(struct pc_maq *m, int modo, int limpia)
{
    const struct modo *q = 0;
    for (uint32_t i = 0; i < sizeof MODOS / sizeof MODOS[0]; i++) if (MODOS[i].modo == modo) q = &MODOS[i];
    if (!q) return 0;
    m->sv.on = m->sv.dac8 = 0; m->sv.banco = 0; pcir_normal(m);
    m->modo = (uint8_t)modo; m->col = q->col; m->alto = q->alto;
    PZ(m->crtc, 0, sizeof m->crtc); PZ(m->attr, 0, sizeof m->attr); PZ(m->gc, 0, sizeof m->gc);
    m->misc = q->misc; m->seq[0] = 3; m->seq[1] = q->s1; m->seq[2] = 15; m->seq[3] = 0; m->seq[4] = q->s4;
    m->gc[5] = q->g5; m->gc[6] = q->g6; m->gc[7] = 15; m->gc[8] = 0xFF;
    m->crtc[1] = q->c1; m->crtc[7] = (uint8_t)(modo == 0x11 || modo == 0x12 ? 0x3E : 0x1F); m->crtc[9] = q->c9; m->crtc[10] = 13; m->crtc[11] = 14; m->crtc[0x11] = 0x8E; m->crtc[0x12] = q->c12; m->crtc[0x13] = q->c13; m->crtc[0x14] = q->c14; m->crtc[0x17] = q->c17; m->crtc[0x18] = 0xFF;
    if (q->g6 & 1) m->crtc[10] = 0x20;
    for (int i = 0; i < 16; i++) m->attr[i] = (uint8_t)(modo == 0x13 ? i : de200(modo) ? (i & 7) | (i & 8) << 1 : i == 6 ? 0x14 : i < 8 ? i : i + 0x30);
    if (modo == 4 || modo == 5) { static const uint8_t K[4] = { 0, 0x13, 0x15, 0x17 }; for (int i = 0; i < 16; i++) m->attr[i] = K[i & 3]; }
    if (modo == 6 || modo == 0x11) for (int i = 1; i < 16; i++) m->attr[i] = modo == 6 ? 0x17 : 0x3F;
    m->attr[16] = (uint8_t)(modo == 0x13 ? 0x41 : q->g6 & 1 ? 1 : 0x0C); m->attr[18] = 15; m->attr_i = 0x20; m->dac_m = 0xFF;
    m->cga_modo = (uint8_t)(modo == 4 || modo == 5 ? 0x0A : modo == 6 ? 0x1A : 0x29); m->cga_color = modo == 6 ? 0x3F : 0x30;
    paleta(m, modo);
    if (limpia && !m->vig_on) { PZ(m->vga, 0, 262144u); if (q->g6 & 1) PZ(m->vram, 0, sizeof m->vram); else for (uint32_t i = 0; i < sizeof m->vram; i += 2) { m->vram[i] = ' '; m->vram[i + 1] = 7; } }
    if (!(q->g6 & 1) && !m->vig_on) pcv_carga(m, q->alto, 0);
    pcc_tlb_vacia(&m->c);
    return 1;
}
/* SOMA_1291_COLORES_WINDOWS: por los registros y no por el numero del modo: Windows los pone sin que la BIOS se entere */
int pcv_talla(const struct pc_maq *m, int *w, int *h)
{
    *w = 640; *h = 400; if (m->sv.on) { *w = (int)m->sv.w; *h = (int)m->sv.h; return 1; }
    if (!(m->gc[6] & 1)) return 0;
    int hc = m->crtc[1] + 1, v = (int)((m->crtc[0x12] | (m->crtc[7] & 2u) << 7 | (m->crtc[7] & 0x40u) << 3) + 1u); if ((m->gc[6] & 12) == 12) return 1;      /* la CGA */
    if (hc > 100) hc = 80;
    *w = hc * (m->seq[1] & 8 ? 16 : 8); if (*w > 800) *w = 800;
    if (*w < 64) *w = 640;
    if (v >= 64) *h = v > 600 ? 600 : v;
    return 1;
}
void pcv_800(struct pc_maq *m)
{
    static const uint8_t R[25] = { 0x7F, 0x63, 0x64, 0x82, 0x6B, 0x1B, 0x72, 0xF0, 0, 0x60, 0x20, 0, 0, 0, 0, 0, 0x59, 0x8D, 0x57, 0x32, 0, 0x58, 0x72, 0xE3, 0xFF };
    (void)pcv_modo(m, 0x12, 0); m->modo = 0x6A; m->col = 100; m->misc = 0xEF; __builtin_memcpy(m->crtc, R, sizeof R); pcc_tlb_vacia(&m->c);
}
/* la letra de los modos de texto vive en el plano 2, a 32 bytes por letra, ocho juegos: un programa puede cambiarla (la pagina 850 de
 * MODE CON CP, los marcos de Norton), con la BIOS o escribiendo alli */
static uint32_t juego(uint32_t b) { b &= 7; return (b & 3) * 0x4000u + (b >> 2) * 0x2000u; }
void pcv_carga(struct pc_maq *m, int alto, uint32_t b)
{
    if (m->vig_on) return;      /* SOMA_1290_VENTANA_DOS: las letras de la pantalla de verdad son de otro */
    for (uint32_t c = 0; c < 256; c++) { const uint8_t *g = pcv_letra(alto, (uint8_t)c); for (uint32_t y = 0; y < 32; y++) m->vga[(juego(b) + c * 32 + y) * 4 + 2] = y < (uint32_t)alto ? g[y] : 0; }
}
void pcv_carga_una(struct pc_maq *m, uint32_t b, uint32_t c, uint32_t y, uint8_t v) { if (!m->vig_on) m->vga[((juego(b) + (c & 255) * 32 + (y & 31)) * 4 + 2) & 0x3FFFF] = v; }
const uint8_t *pcv_letra(int alto, uint8_t ch)
{
    static uint8_t t[14];
    if (alto == 8) return PC_LETRA8[ch];
    if (alto == 14) { for (int i = 0; i < 14; i++) t[i] = PC_LETRA[ch][i + 1]; return t; }
    return PC_LETRA[ch];
}

/* ---------------------------------------------------------------- la imagen */
static uint32_t rgb(const struct pc_maq *m, uint32_t i) { const uint8_t *d = &m->dac[(i & m->dac_m) * 3]; if (m->sv.dac8) return (uint32_t)d[0] << 16 | (uint32_t)d[1] << 8 | d[2]; return (uint32_t)(d[0] << 2 | d[0] >> 4) << 16 | (uint32_t)(d[1] << 2 | d[1] >> 4) << 8 | (uint32_t)(d[2] << 2 | d[2] >> 4); }
static uint32_t color16(const struct pc_maq *m, uint32_t i)
{
    uint32_t a = m->attr[i & m->attr[18] & 15] & 63;
    return m->attr[16] & 0x80 ? (a & 15) | (m->attr[20] & 15u) << 4 : a | (m->attr[20] & 12u) << 4;
}
static uint32_t alto_v(const struct pc_maq *m) { return (m->crtc[0x12] | (m->crtc[7] & 2u) << 7 | (m->crtc[7] & 0x40u) << 3) + 1u; }
static void texto(struct pc_maq *m, uint32_t *px, int *pw, int *ph, uint32_t fase)
{
    int col = m->crtc[1] + 1; if (col > 80) col = 80;
    if (col < 2) col = 40;
    int doble = col <= 40, W = 720, al = (m->crtc[9] & 31) + 1, nf = (int)alto_v(m); if (nf > 480) nf = 480;
    nf /= al; if (nf > 100) nf = 100;
    uint32_t ja = juego((m->seq[3] >> 2 & 3) | (m->seq[3] >> 3 & 4)), jb = juego((m->seq[3] & 3) | (m->seq[3] >> 2 & 4));      /* el bit 3 del color elige juego: 512 letras */
    uint32_t pal[16]; for (uint32_t i = 0; i < 16; i++) pal[i] = rgb(m, color16(m, i));
    uint32_t ini = (uint32_t)m->crtc[12] << 8 | m->crtc[13], cur = (uint32_t)m->crtc[14] << 8 | m->crtc[15], paso = m->crtc[0x13] ? m->crtc[0x13] * 2u : (uint32_t)col;
    int c0 = m->crtc[10] & 31, c1 = m->crtc[11] & 31, hay = !(m->crtc[10] & 0x20) && c0 <= c1 && (fase & 15) < 8, parp = m->attr[16] & 8;
    int rf = -1, rk = -1; if (m->raton.ver > 0) { rk = m->raton.x / (doble ? 16 : 8); rf = m->raton.y / 8; }
    for (int f = 0; f < nf; f++) for (int k = 0; k < col; k++) {
        uint32_t pos = ini + (uint32_t)f * paso + (uint32_t)k, o = pos * 2 & 0x7FFF;
        uint8_t ch = m->vram[o], at = m->vram[o + 1]; if (f == rf && k == rk) at ^= 0x77;
        uint32_t tinta = pal[at & 15], papel = pal[parp ? (at >> 4) & 7 : at >> 4]; const uint8_t *g = m->vga + ((at & 8 ? ja : jb) + ch * 32u) * 4 + 2;
        if (parp && (at & 0x80) && (fase & 31) >= 16) tinta = papel;
        for (int y = 0; y < al; y++) {
            uint32_t b = g[y * 4], n = b << 1 | (ch >= 0xC0 && ch <= 0xDF ? b & 1 : 0);   /* 9 puntos de ancho: los marcos llegan al noveno */
            if (hay && pos == cur && y >= c0 && y <= c1) n = 0x1FF;
            uint32_t *q = px + (f * al + y) * W + k * (doble ? 18 : 9);
            for (int x = 0; x < 9; x++) { uint32_t v = n >> (8 - x) & 1 ? tinta : papel; if (doble) { q[x * 2] = v; q[x * 2 + 1] = v; } else q[x] = v; }
        }
    }
    *pw = W; *ph = nf * al;
}
/* la flecha del raton (INT 33h), encima de la imagen: en la memoria del programa no se toca nada */
static void flecha(struct pc_maq *m, uint32_t *px, int W, int H)
{
    if (m->raton.ver <= 0) return;
    int ex = W / 320 < 1 ? 1 : W / 320, ey = H / 200 < 1 ? 1 : H / 200; if (ey > ex) ey = ex;
    int x0 = m->raton.x * W / 640 - m->raton.px * ex, y0 = m->raton.y * H / (m->raton.alto ? m->raton.alto : 200) - m->raton.py * ey;
    for (int y = 0; y < 16 * ey; y++) for (int x = 0; x < 16 * ex; x++) {
        int X = x0 + x, Y = y0 + y, b = 15 - x / ex; if (X < 0 || Y < 0 || X >= W || Y >= H) continue;
        int a = m->raton.mas[y / ey] >> b & 1, o = m->raton.mas[16 + y / ey] >> b & 1; uint32_t *q = &px[Y * W + X];
        if (!a) *q = o ? 0xFFFFFF : 0; else if (o) *q ^= 0xFFFFFF;
    }
}
void pcv_imagen(struct pc_maq *m, uint32_t *px, int *pw, int *ph, uint32_t fase)
{
    if (pcz_sale(m)) { pcz_mide(m, pw, ph); pcz_imagen(m, px); return; }     /* SOMA_1221_PC_VOODOO */
    if (m->sv.on) {                                            /* SOMA_1214_PC_SVGA */
        static uint32_t P[256]; uint32_t q[16]; for (uint32_t i = 0; i < 256; i++) P[i] = rgb(m, i);
        for (uint32_t i = 0; i < 16; i++) q[i] = rgb(m, color16(m, i));
        pcg_imagen(m, px, P, q); *pw = (int)m->sv.w; *ph = (int)m->sv.h; pcir_puntero(m, px, *pw, *ph); return;
    }
    if (!(m->gc[6] & 1)) { texto(m, px, pw, ph, fase); return; }
    uint32_t rep = (m->crtc[9] & 31u) + 1, H = alto_v(m), hc = m->crtc[1] + 1u; if (hc > 100) hc = 80;
    if (m->crtc[9] & 0x80) rep *= 2;
    if (H > 600) H = 600;
    uint32_t ini = (uint32_t)m->crtc[12] << 8 | m->crtc[13], div = m->crtc[0x18] | (m->crtc[7] & 0x10u) << 4 | (m->crtc[9] & 0x40u) << 3, W, pan = m->attr[19] & 7;
    int c256 = (m->gc[5] & 0x40) != 0;
    /* SOMA_1259_WINDOWS_95: con 256 colores manda la memoria de los graficos, vaya donde vaya la ventana del procesador: las nubes de Windows 95 se ven mientras DOS sigue
     * escribiendo su texto en B8000h, por detras. Antes se pintaba ese texto como si fueran los puntos de una CGA */
    if (texto_b8(m) && !c256) {                                /* CGA: dos bits o uno por punto, lineas pares e impares separadas */
        uint32_t c4[4]; int dos = (m->cga_modo & 0x10) != 0; W = 640; H = 400;
        for (uint32_t i = 0; i < 4; i++) c4[i] = rgb(m, color16(m, i));
        for (uint32_t y = 0; y < 400; y++) {
            uint32_t l = y / 2, o = (l & 1) * 0x2000u + (l / 2) * 80u + ini * 2; uint32_t *q = px + y * 640;
            for (uint32_t x = 0; x < 80; x++) { uint8_t b = m->vram[(o + x) & 0x7FFF]; for (int k = 0; k < 8; k++) *q++ = dos ? (b >> (7 - k) & 1 ? c4[1] : c4[0]) : c4[b >> (6 - (k & ~1)) & 3]; }
        }
    } else {
        uint32_t paso = m->crtc[0x13] * 2u, pal[16]; W = c256 ? hc * 8 : hc * (m->seq[1] & 8 ? 16u : 8u); if (W > 800) W = 800;
        if (!paso) paso = 80;
        for (uint32_t i = 0; i < 16; i++) pal[i] = rgb(m, color16(m, i));
        uint32_t base = ini, linea = 0, r = 0;
        static uint32_t p256[256]; if (c256) for (uint32_t i = 0; i < 256; i++) p256[i] = rgb(m, i);
        for (uint32_t y = 0; y < H; y++) {
            uint32_t *q = px + y * W, o = base + linea * paso;
            if (y && r) __builtin_memcpy(q, q - W, W * 4);     /* la linea repetida */
            else if (c256) {
                uint32_t a = o * 4 + (y <= div ? pan / 2 : 0);
                for (uint32_t x = 0; x < W / 2; x++) { uint32_t v = p256[m->vga[(a + x) & 0x3FFFF]]; q[x * 2] = v; q[x * 2 + 1] = v; }
            } else {
                int d = m->seq[1] & 8 ? 2 : 1; uint32_t n = W / 8 / (uint32_t)d, x = 0, sp = y <= div ? pan : 0;
                for (uint32_t k = 0; k <= n && x < W; k++) {
                    const uint8_t *b = m->vga + ((o + k) * 4 & 0x3FFFF);
                    for (uint32_t j = k ? 0 : sp; j < 8 && x < W; j++) { uint32_t s = 7 - j, v = pal[(b[0] >> s & 1) | (b[1] >> s & 1) << 1 | (b[2] >> s & 1) << 2 | (b[3] >> s & 1) << 3]; q[x++] = v; if (d == 2 && x < W) q[x++] = v; }
                }
            }
            if (++r >= rep) { r = 0; linea++; }
            if (y == div) { base = 0; linea = 0; r = 0; }      /* pantalla partida: desde aqui, el principio de la memoria */
        }
    }
    *pw = (int)W; *ph = (int)H;
    flecha(m, px, (int)W, (int)H);
}
