/* SOMA_712_LYNX: Suzy, ver lynx.h. El motor de sprites pinta toda la lista de una vez cuando la CPU se duerme (la CPU no corre
 * mientras Suzy tiene el bus) y devuelve lo que habria tardado. */
#include "lynx.h"

#define R_TMP 0
#define R_TILTAC 1
#define R_HOFF 2
#define R_VOFF 3
#define R_VIDBAS 4
#define R_COLLBAS 5
#define R_SCBNEXT 8
#define R_SPRDLINE 9
#define R_HPOS 10
#define R_VPOS 11
#define R_HSIZ 12
#define R_VSIZ 13
#define R_STRETCH 14
#define R_TILT 15
#define R_SPRDOFF 16
#define R_COLLOFF 18
#define R_VSIZAC 19
#define R_HSIZOFF 20
#define R_VSIZOFF 21
#define R_SCBADR 22
#define FIN 0x80000000u

/* ---------------------------------------------------------------- la unidad de multiplicar y dividir */
static uint32_t m32(const struct lynx *l, int o) { return (uint32_t)l->mat[o] | (uint32_t)l->mat[o + 1] << 8 | (uint32_t)l->mat[o + 2] << 16 | (uint32_t)l->mat[o + 3] << 24; }
static void p32(struct lynx *l, int o, uint32_t v) { l->mat[o] = (uint8_t)v; l->mat[o + 1] = (uint8_t)(v >> 8); l->mat[o + 2] = (uint8_t)(v >> 16); l->mat[o + 3] = (uint8_t)(v >> 24); }
enum { M_ABCD = 0x02, M_NP = 0x06, M_EFGH = 0x10, M_JKLM = 0x1C };
static void multiplica(struct lynx *l)
{
    uint32_t abcd = m32(l, M_ABCD), ab = abcd >> 16, cd = abcd & 0xFFFF;
    int neg = 0;
    if (l->sprsys & 0x80) {
        if (ab & 0x8000) { ab = (0x10000 - ab) & 0xFFFF; neg ^= 1; }
        if (cd & 0x8000) { cd = (0x10000 - cd) & 0xFFFF; neg ^= 1; }
    }
    uint32_t r = ab * cd;
    if (neg) r = ~r + 1;
    p32(l, M_EFGH, r);
    if (l->sprsys & 0x40) {
        uint32_t j = m32(l, M_JKLM), s = j + r;
        l->aviso_mat = s < j; p32(l, M_JKLM, s);
    }
}
static void divide(struct lynx *l)
{
    uint32_t e = m32(l, M_EFGH), np = (uint32_t)(l->mat[M_NP] | l->mat[M_NP + 1] << 8);
    if (!np) { p32(l, M_ABCD, 0xFFFFFFFFu); p32(l, M_JKLM, 0); l->aviso_mat = 1; return; }
    p32(l, M_ABCD, e / np); p32(l, M_JKLM, e % np); l->aviso_mat = 0;
}

/* ---------------------------------------------------------------- registros */
uint8_t suzy_lee(struct lynx *l, uint16_t a)
{
    uint8_t o = (uint8_t)a;
    if (o < 0x30) { uint16_t r = l->sreg[o >> 1]; return (o & 1) ? (uint8_t)(r >> 8) : (uint8_t)r; }
    if (o >= 0x50 && o < 0x70) return l->mat[o - 0x50];
    switch (o) {
    case 0x80: return l->sprctl0;
    case 0x81: return l->sprctl1;
    case 0x82: return l->sprcoll;
    case 0x88: return 0x01;
    case 0x92: return (uint8_t)((l->sprsys & 0x1A) | (l->llevada ? 0x20 : 0) | (l->aviso_mat ? 0x40 : 0));
    case 0xB0: {
        uint8_t b = (uint8_t)l->botones;
        if (l->sprsys & 0x08) {                         /* para zurdos: la cruceta al reves */
            uint8_t s = b & 0x0F;
            if (b & LX_ARRIBA) s |= LX_ABAJO;
            if (b & LX_ABAJO) s |= LX_ARRIBA;
            if (b & LX_IZQ) s |= LX_DCHA;
            if (b & LX_DCHA) s |= LX_IZQ;
            b = s;
        }
        return b; }
    case 0xB1: return (uint8_t)((l->botones & LX_PAUSA) ? 1 : 0);
    case 0xB2: return lynx_cart(l, 0);
    case 0xB3: return lynx_cart(l, 1);
    default: return 0xFF;
    }
}
void suzy_esc(struct lynx *l, uint16_t a, uint8_t v)
{
    uint8_t o = (uint8_t)a;
    if (o < 0x30) { uint16_t *r = &l->sreg[o >> 1]; if (o & 1) *r = (uint16_t)((*r & 0xFF) | v << 8); else *r = v; return; }
    if (o >= 0x50 && o < 0x70) {
        int k = o - 0x50;
        l->mat[k] = v;
        switch (o) {
        case 0x52: l->mat[k + 1] = 0; break;                              /* D borra C */
        case 0x54: l->mat[k + 1] = 0; break;                              /* B borra A */
        case 0x55: multiplica(l); break;                                  /* A: multiplica */
        case 0x56: l->mat[k + 1] = 0; break;                              /* P borra N */
        case 0x60: l->mat[k + 1] = 0; break;                              /* H borra G */
        case 0x62: l->mat[k + 1] = 0; break;                              /* F borra E */
        case 0x63: divide(l); break;                                      /* E: divide */
        case 0x6C: l->mat[k + 1] = 0; l->aviso_mat = 0; break;            /* M borra L */
        case 0x6E: l->mat[k + 1] = 0; break;                              /* K borra J */
        default: break;
        }
        return;
    }
    switch (o) {
    case 0x80: l->sprctl0 = v; return;
    case 0x81: l->sprctl1 = v; return;
    case 0x82: l->sprcoll = v; return;
    case 0x83: l->sprinit = v; return;
    case 0x90: l->busen = v; return;
    case 0x91: l->sprgo = v; return;
    case 0x92: l->sprsys = v; return;
    default: return;
    }
}

/* ---------------------------------------------------------------- el motor de sprites */
struct linea_spr { uint16_t dir; uint32_t sr; int nsr; int quedan; int tipo; int rep; uint32_t px; int bpp; };
enum { L_ABS, L_LIT, L_EMP };
static int g_leidos;                                                     /* SOMA_719_CONSOLAS_RITMO: bytes de datos que ha leido Suzy */
static uint32_t bits(struct lynx *l, struct linea_spr *d, int n)
{
    if (d->quedan <= n) return 0;
    if (d->nsr < n) { d->sr = (d->sr << 8) | l->ram[d->dir]; d->dir++; d->nsr += 8; g_leidos++; }
    uint32_t r = (d->sr >> (d->nsr - n)) & ((1u << n) - 1);
    d->nsr -= n; d->quedan -= n;
    return r;
}
static uint32_t empieza(struct lynx *l, struct linea_spr *d, uint16_t dir, int literal, int bpp)
{
    d->dir = dir; d->sr = 0; d->nsr = 0; d->rep = 0; d->px = 0; d->bpp = bpp; d->quedan = 0xFFFF;
    uint32_t off = bits(l, d, 8);
    d->quedan = (int)(off - 1) * 8;
    d->tipo = L_EMP;
    if (literal) { d->tipo = L_ABS; d->rep = (int)((off - 1) * 8) / bpp; }
    return off;
}
static uint32_t punto(struct lynx *l, struct linea_spr *d)
{
    if (!d->rep) {
        if (d->tipo != L_ABS) d->tipo = bits(l, d, 1) ? L_LIT : L_EMP;
        switch (d->tipo) {
        case L_ABS: d->px = FIN; return FIN;
        case L_LIT: d->rep = (int)bits(l, d, 4) + 1; break;
        default:
            d->rep = (int)bits(l, d, 4);
            if (!d->rep) d->px = FIN; else d->px = l->pen[bits(l, d, d->bpp)];
            d->rep++;
            break;
        }
    }
    if (d->px != FIN) {
        d->rep--;
        if (d->tipo == L_ABS) { uint32_t p = bits(l, d, d->bpp); d->px = (!d->rep && !p) ? FIN : l->pen[p]; }
        else if (d->tipo == L_LIT) d->px = l->pen[bits(l, d, d->bpp)];
    }
    return d->px;
}

struct pinta { uint16_t base, colbase; int colision, tipo, num, choca; int ciclos; };
static uint8_t lee_nib(struct lynx *l, uint16_t base, int h) { uint8_t b = l->ram[(uint16_t)(base + h / 2)]; return (h & 1) ? (b & 15) : (b >> 4); }
static void pon_nib(struct lynx *l, uint16_t base, int h, uint32_t v)
{
    uint8_t *b = &l->ram[(uint16_t)(base + h / 2)];
    *b = (h & 1) ? (uint8_t)((*b & 0xF0) | v) : (uint8_t)((*b & 0x0F) | v << 4);
}
static void choca(struct lynx *l, struct pinta *p, int h)
{
    if (!p->choca) return;
    int c = lee_nib(l, p->colbase, h);
    if (c > p->colision) p->colision = c;
    pon_nib(l, p->colbase, h, (uint32_t)p->num);
    p->ciclos += 9;
}
static void procesa(struct lynx *l, struct pinta *p, int h, uint32_t px)
{
    p->ciclos += 6;
    switch (p->tipo) {
    case 0: pon_nib(l, p->base, h, px); if (p->choca && px != 0x0E) pon_nib(l, p->colbase, h, (uint32_t)p->num); break;   /* fondo con sombra */
    case 1: pon_nib(l, p->base, h, px); break;                                                                         /* fondo sin choque */
    case 5: if (px) pon_nib(l, p->base, h, px); break;                                                                 /* sin choque */
    case 3: if (px && px != 0x0F) pon_nib(l, p->base, h, px); if (px) choca(l, p, h); break;                          /* borde */
    case 4: if (px) { pon_nib(l, p->base, h, px); choca(l, p, h); } break;                                             /* normal */
    case 2: if (px && px != 0x0E && px != 0x0F) pon_nib(l, p->base, h, px); if (px && px != 0x0E) choca(l, p, h); break;   /* borde con sombra */
    case 7: if (px) pon_nib(l, p->base, h, px); if (px && px != 0x0E) choca(l, p, h); break;                          /* sombra */
    default: if (px) pon_nib(l, p->base, h, lee_nib(l, p->base, h) ^ px); if (px && px != 0x0E) choca(l, p, h); break;   /* xor */
    }
}
static uint16_t w16(const struct lynx *l, uint16_t a) { return (uint16_t)(l->ram[a] | l->ram[(uint16_t)(a + 1)] << 8); }

int suzy_pinta(struct lynx *l)
{
    uint16_t *R = l->sreg;
    int ciclos = 0, n = 0;
    g_leidos = 0;
    while ((R[R_SCBNEXT] & 0xFF00) && n++ < 4096) {
        uint16_t t = R[R_SCBNEXT];
        R[R_SCBADR] = t;
        uint8_t c0 = l->ram[t], c1 = l->ram[(uint16_t)(t + 1)], cl = l->ram[(uint16_t)(t + 2)];
        l->sprctl0 = c0; l->sprctl1 = c1; l->sprcoll = cl;
        R[R_SCBNEXT] = w16(l, (uint16_t)(t + 3));
        t = (uint16_t)(t + 5);
        ciclos += 15;
        struct pinta p; p.colision = 0; p.tipo = c0 & 7; p.num = cl & 15; p.ciclos = 0;
        p.choca = !(cl & 0x20) && !(l->sprsys & 0x20);
        int vflip = (c0 & 0x10) != 0, hflip = (c0 & 0x20) != 0, bpp = ((c0 >> 6) & 3) + 1;
        int todo_fuera = 1;
        if (c1 & 0x04) continue;                                          /* saltar este */
        R[R_SPRDLINE] = w16(l, t); R[R_HPOS] = w16(l, (uint16_t)(t + 2)); R[R_VPOS] = w16(l, (uint16_t)(t + 4)); t = (uint16_t)(t + 6);
        if (l->deco_spr) l->deco_spr(l->deco_ctx, R[R_SPRDLINE], c0, c1);   /* SOMA_789_DECO_LYNX */
        int prof = (c1 >> 4) & 3, estira = prof >= 2, inclina = prof >= 3;
        if (prof >= 1) { R[R_HSIZ] = w16(l, t); R[R_VSIZ] = w16(l, (uint16_t)(t + 2)); t = (uint16_t)(t + 4); }
        if (prof >= 2) { R[R_STRETCH] = w16(l, t); t = (uint16_t)(t + 2); }
        if (prof >= 3) { R[R_TILT] = w16(l, t); t = (uint16_t)(t + 2); }
        if (!(c1 & 0x08)) { for (int i = 0; i < 8; i++) { uint8_t b = l->ram[(uint16_t)(t + i)]; l->pen[i * 2] = b >> 4; l->pen[i * 2 + 1] = b & 15; } t = (uint16_t)(t + 8); }
        ciclos += 18;
        int hini = (int16_t)R[R_HOFF], hfin = hini + LYNX_ANCHO, vini = (int16_t)R[R_VOFF], vfin = vini + LYNX_ALTO;
        int hmed = hini + LYNX_ANCHO / 2, vmed = vini + LYNX_ALTO / 2;
        int cuad = (c1 & 1) ? ((c1 & 2) ? 2 : 3) : ((c1 & 2) ? 1 : 0);
        int sh = (int16_t)R[R_HPOS], sv = (int16_t)R[R_VPOS];
        int super = sh < hini || sh >= hfin || sv < vini || sv >= vfin;
        int vqoff = 0, hqoff = 0;
        struct linea_spr d;
        for (int q = 0; q < 4; q++) {
            int hs = (cuad == 0 || cuad == 1) ? 1 : -1, vs = (cuad == 0 || cuad == 3) ? 1 : -1;
            if (vflip) vs = -vs;
            if (hflip) hs = -hs;
            int pinta = 1;
            if (super) {
                static const int VQ[4] = { 1, 0, 3, 2 }, HQ[4] = { 3, 2, 1, 0 };
                int mq = cuad; if (vflip) mq = VQ[mq]; if (hflip) mq = HQ[mq];
                int x = (int16_t)R[R_HPOS], y = (int16_t)R[R_VPOS];
                switch (mq) {
                case 3: pinta = (x >= hini || x <= hmed) && (y < vfin || y >= vmed); break;
                case 2: pinta = (x >= hini || x <= hmed) && (y >= vini || y <= vmed); break;
                case 1: pinta = (x < hfin || x >= hmed) && (y >= vini || y <= vmed); break;
                default: pinta = (x < hfin || x >= hmed) && (y < vfin || y >= vmed); break;
                }
            }
            int acaba = 0;
            if (pinta) {
                int voff = (int16_t)R[R_VPOS] - vini;
                R[R_TILTAC] = 0;
                R[R_VSIZAC] = vs == 1 ? R[R_VSIZOFF] : 0;
                if (q == 0) vqoff = vs;
                if (vs != vqoff) voff += vs;
                for (;;) {
                    R[R_VSIZAC] = (uint16_t)(R[R_VSIZAC] + R[R_VSIZ]);
                    int alto = R[R_VSIZAC] >> 8; R[R_VSIZAC] &= 0xFF;
                    uint32_t off = empieza(l, &d, R[R_SPRDLINE], (c1 & 0x80) != 0, bpp);
                    R[R_SPRDOFF] = (uint16_t)off;
                    if (off == 1) { R[R_SPRDLINE] = (uint16_t)(R[R_SPRDLINE] + 1); break; }
                    if (off == 0) { acaba = 1; break; }
                    for (int vl = 0; vl < alto; vl++) {
                        if (vs == 1 && voff >= LYNX_ALTO) break;
                        if (vs == -1 && voff < 0) break;
                        if (voff >= 0 && voff < LYNX_ALTO) {
                            R[R_HPOS] = (uint16_t)(R[R_HPOS] + ((int16_t)R[R_TILTAC] >> 8));
                            R[R_TILTAC] &= 0xFF;
                            int hoff = (int16_t)R[R_HPOS] - hini;
                            uint16_t hac = R[R_HSIZOFF];
                            if (q == 0) hqoff = hs;
                            if (hs != hqoff) hoff += hs;
                            empieza(l, &d, R[R_SPRDLINE], (c1 & 0x80) != 0, bpp);
                            p.base = (uint16_t)(R[R_VIDBAS] + voff * (LYNX_ANCHO / 2));
                            p.colbase = (uint16_t)(R[R_COLLBAS] + voff * (LYNX_ANCHO / 2));
                            int dentro = 0;
                            uint32_t px;
                            int guarda = 4096;
                            while ((px = punto(l, &d)) != FIN && guarda--) {
                                hac = (uint16_t)(hac + R[R_HSIZ]);
                                int ancho = hac >> 8; hac &= 0xFF;
                                for (int hl = 0; hl < ancho; hl++) {
                                    if (hoff >= 0 && hoff < LYNX_ANCHO) { procesa(l, &p, hoff, px); dentro = 1; todo_fuera = 0; }
                                    else if (dentro) break;
                                    hoff += hs;
                                }
                            }
                        }
                        voff += vs;
                        if (estira) R[R_HSIZ] = (uint16_t)(R[R_HSIZ] + R[R_STRETCH]);
                        if (inclina) R[R_TILTAC] = (uint16_t)(R[R_TILTAC] + R[R_TILT]);
                    }
                    if (l->sprsys & 0x10) R[R_VSIZ] = (uint16_t)(R[R_VSIZ] + R[R_STRETCH] * alto);
                    R[R_SPRDLINE] = (uint16_t)(R[R_SPRDLINE] + off);
                }
            } else {
                for (int g = 0; g < 4096; g++) {
                    uint32_t off = empieza(l, &d, R[R_SPRDLINE], (c1 & 0x80) != 0, bpp);
                    R[R_SPRDLINE] = (uint16_t)(R[R_SPRDLINE] + off);
                    if (off == 1) break;
                    if (off == 0) { acaba = 1; break; }
                }
            }
            if (acaba) break;
            cuad = (cuad + 1) & 3;
        }
        ciclos += p.ciclos;
        uint16_t dep = (uint16_t)(R[R_SCBADR] + R[R_COLLOFF]);
        if (p.choca && p.tipo != 0 && p.tipo != 1 && p.tipo != 5) l->ram[dep] = (uint8_t)p.colision;
        if (l->sprgo & 4) l->ram[dep] = (uint8_t)(todo_fuera ? (l->ram[dep] | 0x80) : (l->ram[dep] & 0x7F));
    }
    l->sprgo &= (uint8_t)~1;
    /* SOMA_719_CONSOLAS_RITMO: lo que la CPU se queda dormida, en relojes de 16 MHz. Las cuentas de arriba ya van en relojes (3 por
     * acceso a la RAM: 15 la cabecera, 6 cada punto escrito, 9 cada choque), pero antes se multiplicaban otra vez por 3 y cada punto
     * leido sumaba 10 mas: Suzy dormia a la CPU unas tres veces de la cuenta y los juegos con muchos sprites se ralentizaban. Los datos
     * del sprite cuestan lo que se lee de ellos: 3 relojes por byte. */
    return ciclos + g_leidos * 3 + 1;
}
