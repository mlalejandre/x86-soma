/* SOMA_1207_PC_SONIDO: altavoz, AdLib, Sound Blaster 2.0 y DMA (ver pc_son.h) */
#include "pc_maq.h"

#define S (&m->son)
#define SB (&m->son.sb)
#define SB_IRQ 5
#define SB_DMA 1

/* ---------------------------------------------------------------- 8237: DMA */
static const uint8_t PAG[8] = { 0x87, 0x83, 0x81, 0x82, 0x8F, 0x8B, 0x89, 0x8A };
/* el siguiente byte de la memoria para el canal k (0 a 3); -1 si esta tapado */
static int dma_lee(struct pc_maq *m, int k)
{
    struct pc_dma *d = &S->dma[k];
    if (d->masc) return -1;
    uint8_t v = pcc_l8(&m->c, (uint32_t)d->pag << 16 | d->dir);
    d->dir = (uint16_t)(d->modo & 0x20 ? d->dir - 1 : d->dir + 1);
    if (!d->n--) { d->tc = 1; if (d->modo & 0x10) { d->dir = d->base; d->n = d->cuenta; } else d->masc = 1; }
    return v;
}
static int dma_in(struct pc_maq *m, uint32_t p)
{
    if (p >= 0x80) { for (int k = 0; k < 8; k++) if (PAG[k] == p) return S->dma[k].pag; return 0; }
    int c = p >= 0xC0, r = c ? (int)(p - 0xC0) >> 1 : (int)p; struct pc_dma *d = &S->dma[c * 4];
    if (r < 8) { uint16_t v = r & 1 ? d[r >> 1].n : d[r >> 1].dir; S->ff[c] ^= 1; return S->ff[c] ? v & 255 : v >> 8; }
    if (r == 8) { int v = 0; for (int i = 0; i < 4; i++) { v |= d[i].tc << i; d[i].tc = 0; } return v; }
    return 0;
}
static void dma_out(struct pc_maq *m, uint32_t p, uint8_t v)
{
    if (p >= 0x80 && p < 0x90) { for (int k = 0; k < 8; k++) if (PAG[k] == p) S->dma[k].pag = v; return; }
    int c = p >= 0xC0, r = c ? (int)(p - 0xC0) >> 1 : (int)p; struct pc_dma *d = &S->dma[c * 4];
    if (r < 8) {
        uint16_t *q = r & 1 ? &d[r >> 1].cuenta : &d[r >> 1].base; S->ff[c] ^= 1;
        *q = (uint16_t)(S->ff[c] ? (*q & 0xFF00) | v : (*q & 0xFF) | v << 8);
        if (r & 1) d[r >> 1].n = *q; else d[r >> 1].dir = *q;
        return;
    }
    switch (r) {
    case 10: d[v & 3].masc = v >> 2 & 1; break;
    case 11: d[v & 3].modo = v; break;
    case 12: S->ff[c] = 0; break;
    case 13: S->ff[c] = 0; for (int i = 0; i < 4; i++) { d[i].masc = 1; d[i].tc = 0; } break;
    case 14: for (int i = 0; i < 4; i++) d[i].masc = 0; break;
    case 15: for (int i = 0; i < 4; i++) d[i].masc = v >> i & 1; break;
    default: break;
    }
}

/* ---------------------------------------------------------------- la Sound Blaster */
static void sb_da(struct pc_sb *b, uint8_t v) { if (b->sal_n < sizeof b->sal) b->sal[(b->sal_i + b->sal_n++) % sizeof b->sal] = v; }
static void sb_reinicia(struct pc_sb *b) { uint8_t p = b->prueba; __builtin_memset(b, 0, sizeof *b); b->prueba = p; b->hz = 11111; }
static void sb_empieza(struct pc_sb *b, int modo, uint32_t n, int seguido, int con_ref)
{
    b->modo = (uint8_t)modo; b->quedan = n; b->seguido = (uint8_t)seguido; b->parar = 0; b->pausa = 0; b->ac = 0; b->bits = (uint8_t)(con_ref ? 255 : 0); b->paso = 0;
    if (con_ref) b->ref = 128;
}
static uint32_t dos(const struct pc_sb *b) { return ((uint32_t)b->args[0] | (uint32_t)b->args[1] << 8) + 1; }
static int sb_nargs(uint8_t c)
{
    switch (c) { case 0x10: case 0x40: case 0xE0: case 0xE2: case 0xE4: case 0x38: return 1; case 0x14: case 0x16: case 0x17: case 0x24: case 0x48: case 0x74: case 0x75: case 0x76: case 0x77: case 0x80: return 2; default: return 0; }
}
static void sb_orden(struct pc_maq *m)
{
    struct pc_sb *b = SB;
    switch (b->cmd) {
    case 0x10: b->dac = (int16_t)((b->args[0] - 128) * 128); break;
    case 0x14: sb_empieza(b, 1, dos(b), 0, 0); break;
    case 0x16: case 0x17: sb_empieza(b, 4, dos(b), 0, b->cmd & 1); break;
    case 0x74: case 0x75: sb_empieza(b, 2, dos(b), 0, b->cmd & 1); break;
    case 0x76: case 0x77: sb_empieza(b, 3, dos(b), 0, b->cmd & 1); break;
    case 0x1C: case 0x90: sb_empieza(b, 1, b->bloque + 1u, 1, 0); break;
    case 0x91: sb_empieza(b, 1, b->bloque + 1u, 0, 0); break;
    case 0x1F: sb_empieza(b, 4, b->bloque + 1u, 1, 1); break;
    case 0x7D: sb_empieza(b, 2, b->bloque + 1u, 1, 1); break;
    case 0x7F: sb_empieza(b, 3, b->bloque + 1u, 1, 1); break;
    case 0x20: sb_da(b, 128); break;                          /* grabar: silencio */
    case 0x40: b->hz = 1000000u / (256u - b->args[0]); break;
    case 0x48: b->bloque = (uint16_t)(b->args[0] | b->args[1] << 8); break;
    case 0x80: sb_empieza(b, 5, dos(b), 0, 0); break;
    case 0xD0: b->pausa = 1; break;
    case 0xD4: b->pausa = 0; break;
    case 0xD1: b->altavoz = 1; break;
    case 0xD3: b->altavoz = 0; break;
    case 0xD8: sb_da(b, b->altavoz ? 0xFF : 0); break;
    case 0xDA: b->parar = 1; break;
    case 0xE0: sb_da(b, (uint8_t)~b->args[0]); break;
    case 0xE1: sb_da(b, 2); sb_da(b, 1); break;
    case 0xE4: b->prueba = b->args[0]; break;
    case 0xE8: sb_da(b, b->prueba); break;
    case 0xF2: pcm_irq(m, SB_IRQ); break;
    case 0xF8: sb_da(b, 0); break;
    default: break;
    }
}
/* ADPCM de Creative: nb bits (el de arriba, el signo) sobre la muestra anterior; el paso se dobla con los valores altos y se parte con los ceros */
static void adpcm(struct pc_sb *b, uint32_t q, int nb, int desp)
{
    int val = (int)(q & ((1u << (nb - 1)) - 1)), d = val << (b->paso + desp), r = b->ref + (q >> (nb - 1) & 1 ? -d : d);
    b->ref = (uint8_t)(r < 0 ? 0 : r > 255 ? 255 : r);
    if (val >= 2 * nb - 3) { if (b->paso < 3) b->paso++; } else if (!val && b->paso) b->paso--;
}
/* le toca otra muestra */
static void sb_muestra(struct pc_maq *m)
{
    struct pc_sb *b = SB; int v, otro = 1;
    if (b->modo >= 2 && b->modo <= 4 && b->bits && b->bits != 255) {            /* quedan trozos del byte */
        if (b->modo == 2) adpcm(b, b->resto & 15, 4, 0); else if (b->modo == 4) adpcm(b, b->resto >> (2 * (b->bits - 1)) & 3, 2, 2); else if (b->bits == 2) adpcm(b, b->resto >> 2 & 7, 3, 1); else adpcm(b, b->resto & 3, 2, 2);
        b->bits--; otro = 0;
    }
    if (otro) {
        if (b->modo == 5) v = 128;
        else if ((v = dma_lee(m, SB_DMA)) < 0) return;        /* la DMA aun no esta: espera */
        if (b->modo == 1 || b->modo == 5) b->ref = (uint8_t)v;
        else if (b->bits == 255) { b->ref = (uint8_t)v; b->bits = 0; }
        else { b->resto = (uint8_t)v; if (b->modo == 2) { adpcm(b, (uint32_t)v >> 4, 4, 0); b->bits = 1; } else if (b->modo == 4) { adpcm(b, (uint32_t)v >> 6, 2, 2); b->bits = 3; } else { adpcm(b, (uint32_t)v >> 5, 3, 1); b->bits = 2; } }
        if (!--b->quedan) {
            pcm_irq(m, SB_IRQ);
            if (b->seguido && !b->parar) b->quedan = b->bloque + 1u; else if (!b->bits) b->modo = 0;
            else b->quedan = 0xFFFFFFFFu;                     /* los trozos que faltan del ultimo byte */
        }
        if (b->quedan > 0x20000u && !b->bits) b->modo = 0;
    } else if (b->quedan > 0x20000u && !b->bits) b->modo = 0;
    b->dac = (int16_t)((b->ref - 128) * 128);
}
uint64_t pcs_proximo(const struct pc_maq *m)
{
    const struct pc_sb *b = SB; if (!b->modo || b->pausa || b->quedan > 0x20000u || (b->modo != 5 && S->dma[SB_DMA].masc)) return 0;
    return S->t + ((uint64_t)b->quedan * PCS_HZ / (b->hz ? b->hz : 1) + 1) * PCS_TICS;
}

/* ---------------------------------------------------------------- la mezcla */
/* cuantos tics ha estado arriba la salida del 8253 entre a y b (con su cuenta de ahora) */
static uint32_t alto_hasta(const struct pc_pit *p, uint64_t x)
{
    uint32_t n = p->carga ? p->carga : 65536;
    if (p->modo == 3) { uint32_t h = (n + 1) / 2, r = (uint32_t)(x % n); return (uint32_t)(x / n * h) + (r < h ? r : h); }
    if (p->modo == 2) return (uint32_t)(x - x / n);
    return x > n ? (uint32_t)(x - n) : 0;
}
static uint32_t altavoz(const struct pc_maq *m, uint64_t a, uint64_t b)
{
    const struct pc_pit *p = &m->pit[2];
    if (!(m->p61 & 2)) return 0;
    if (!(m->p61 & 1) || !p->en_marcha) return !(m->p61 & 1) || p->modo ? (uint32_t)(b - a) : 0;
    if (a < p->t0) a = p->t0;
    return b <= a ? 0 : alto_hasta(p, b - p->t0) - alto_hasta(p, a - p->t0);
}
static void muestra(struct pc_maq *m)
{
    struct pc_son *s = S; struct pc_sb *b = SB;
    if (b->modo && !b->pausa) { b->ac += b->hz; while (b->ac >= PCS_HZ) { b->ac -= PCS_HZ; sb_muestra(m); if (!b->modo) break; } }
    int32_t v = (int32_t)s->alt * 400; s->alt = 0;            /* 0 a 9600, sin la continua */
    s->dc += (v * 256 - s->dc) >> 8; v -= s->dc >> 8;
    v += opl_muestra(&s->fm) * 2 + (b->altavoz ? b->dac : 0);
    v = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
    if (s->n < PCS_MAX) { s->buf[s->n * 2] = s->buf[s->n * 2 + 1] = (int16_t)v; s->n++; }
}
void pcs_hasta(struct pc_maq *m, uint64_t t)
{
    struct pc_son *s = S;
    while (s->t + PCS_TICS <= t) { uint64_t e = s->t + PCS_TICS; s->alt += altavoz(m, s->tp, e); s->tp = e; s->t = e; muestra(m); }
    if (t > s->tp) { s->alt += altavoz(m, s->tp, t); s->tp = t; }
}
void pcs_reinicia(struct pc_maq *m)
{
    struct pc_son *s = S; __builtin_memset(s, 0, sizeof *s);
    opl_reinicia(&s->fm); sb_reinicia(&s->sb); for (int i = 0; i < 8; i++) s->dma[i].masc = 1;
}

/* ---------------------------------------------------------------- los puertos */
static uint8_t fm_estado(const struct pc_maq *m)
{
    uint8_t r = S->fm.reg[4], e = 6; uint64_t t = pcm_ahora(m);
    if ((r & 0x41) == 1 && t - S->fm_t1 >= (256u - S->fm.reg[2]) * 96u) e |= 0xC0;       /* 80 y 320 microsegundos por paso */
    if ((r & 0x22) == 2 && t - S->fm_t2 >= (256u - S->fm.reg[3]) * 384u) e |= 0xA0;
    return e;
}
static void fm_escribe(struct pc_maq *m, uint8_t v)
{
    uint8_t r = S->fm.ind; uint64_t t = pcm_ahora(m);
    if (r == 4) {
        uint8_t a = S->fm.reg[4];
        if (v & 0x80) { S->fm_t1 = S->fm_t2 = t; return; }
        if ((v & 1) && !(a & 1)) S->fm_t1 = t;
        if ((v & 2) && !(a & 2)) S->fm_t2 = t;
    }
    pcs_hasta(m, t); opl_escribe(&S->fm, r, v);
}
int pcs_in(struct pc_maq *m, uint32_t p)
{
    if (p < 0x10 || (p >= 0x80 && p < 0x90) || (p >= 0xC0 && p < 0xE0)) { pcs_hasta(m, pcm_ahora(m)); return dma_in(m, p); }
    struct pc_sb *b = SB;
    switch (p) {
    case 0x388: case 0x228: return fm_estado(m);
    case 0x389: case 0x229: return 0xFF;
    case 0x22A: { if (!b->sal_n) return b->sal[(b->sal_i + sizeof b->sal - 1) % sizeof b->sal]; uint8_t v = b->sal[b->sal_i]; b->sal_i = (b->sal_i + 1) % sizeof b->sal; b->sal_n--; return v; }
    case 0x22C: return 0x7F;                                  /* siempre lista */
    case 0x22E: pcs_hasta(m, pcm_ahora(m)); return b->sal_n ? 0xFF : 0x7F;
    case 0x224: case 0x225: case 0x226: case 0x22F: return 0xFF;
    default: return -1;
    }
}
int pcs_out(struct pc_maq *m, uint32_t p, uint8_t v)
{
    if (p < 0x10 || (p >= 0x80 && p < 0x90) || (p >= 0xC0 && p < 0xE0)) { pcs_hasta(m, pcm_ahora(m)); dma_out(m, p, v); m->c.pide_salir = 1; return 1; }
    struct pc_sb *b = SB;
    switch (p) {
    case 0x388: case 0x228: S->fm.ind = v; return 1;
    case 0x389: case 0x229: fm_escribe(m, v); return 1;
    case 0x226: pcs_hasta(m, pcm_ahora(m)); if (b->rst && !(v & 1)) { sb_reinicia(b); sb_da(b, 0xAA); } else b->rst = v & 1; return 1;
    case 0x22C:
        pcs_hasta(m, pcm_ahora(m));
        if (b->faltan) { b->args[b->nargs++ & 3] = v; if (!--b->faltan) sb_orden(m); }
        else { b->cmd = v; b->nargs = 0; b->faltan = (uint8_t)sb_nargs(v); if (!b->faltan) sb_orden(m); }
        m->c.pide_salir = 1;                                  /* que se mire cuando acaba el bloque */
        return 1;
    default: return 0;
    }
}
