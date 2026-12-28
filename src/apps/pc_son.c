/* SOMA_1207_PC_SONIDO: altavoz, AdLib, Sound Blaster y DMA (ver pc_son.h) */
#include "pc_maq.h"
#include "pc_cd.h"

#define S (&m->son)
#define SB (&m->son.sb)

/* ---------------------------------------------------------------- 8237: DMA */
static const uint8_t PAG[8] = { 0x87, 0x83, 0x81, 0x82, 0x8F, 0x8B, 0x89, 0x8A };
/* el siguiente dato del canal k (0 a 3, de 8 bits; 5 a 7, de 16); -1 si esta tapado. graba: al reves, v a la memoria. La DMA va por direcciones fisicas */
static int dma_pasa(struct pc_maq *m, int k, int graba, uint32_t v)
{
    struct pc_dma *d = &S->dma[k]; uint32_t n = k > 3 ? 2 : 1, a = k > 3 ? (uint32_t)(d->pag & 0xFE) << 16 | (uint32_t)d->dir << 1 : (uint32_t)d->pag << 16 | d->dir;
    if (d->masc) return -1;
    if (a >= 0xA0000 && a < 0x100000) a = m->ram_n;
    for (uint32_t i = 0; i < n; i++) if (a + i < m->ram_n) { if (graba) m->ram[a + i] = (uint8_t)(v >> (8 * i)); else v = (i ? v : 0) | (uint32_t)m->ram[a + i] << (8 * i); }
    d->dir = (uint16_t)(d->modo & 0x20 ? d->dir - 1 : d->dir + 1);
    if (!d->n--) { d->tc = d->pulso = 1; if (d->modo & 0x10) { d->dir = d->base; d->n = d->cuenta; } else d->masc = 1; }
    return (int)(v & (n == 2 ? 0xFFFF : 0xFF));
}
int pcs_dma(struct pc_maq *m, int k, int graba, uint32_t v) { if (!graba) return dma_pasa(m, k, 0, 0); return dma_pasa(m, k, (S->dma[k].modo & 0x0C) == 4, v); }
int pcs_dma_fin(struct pc_maq *m, int k) { int v = S->dma[k].pulso; S->dma[k].pulso = 0; return v; }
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
#include "pc_midi.inc"
static void sb_reinicia(struct pc_sb *b)
{
    /* el mezclador no se entera del reinicio del DSP */
    uint8_t p = b->prueba, ti = b->tipo, M[256], i = b->mi, l[3] = { b->irq, b->d8, b->d16 }, mp[3] = { b->mpu, b->mpu_uart, b->mpu_hay }; int32_t g[6] = { b->gv[0], b->gv[1], b->gf[0], b->gf[1], b->gc[0], b->gc[1] }; __builtin_memcpy(M, b->mez, sizeof M);
    __builtin_memset(b, 0, sizeof *b); b->prueba = p; b->hz = 11111; b->tc = 1; b->ida = 0xAA; b->idx = 0x96; b->tipo = ti; b->mpu = mp[0]; b->mpu_uart = mp[1]; b->mpu_hay = mp[2]; b->mi = i; __builtin_memcpy(b->mez, M, sizeof M); b->irq = l[0]; b->d8 = l[1]; b->d16 = l[2]; b->gv[0] = g[0]; b->gv[1] = g[1]; b->gf[0] = g[2]; b->gf[1] = g[3]; b->gc[0] = g[4]; b->gc[1] = g[5];
}
/* SOMA_1215_PC_SB16: el mezclador: CT1345 (Pro) y CT1745 (16). Los volumenes, de 2 en 2 dB */
static const uint16_t DB[32] = { 0, 0, 0, 0, 1, 1, 1, 1, 1, 2, 2, 3, 3, 4, 5, 6, 8, 10, 13, 16, 20, 26, 32, 41, 51, 64, 81, 102, 128, 162, 203, 256 };
static void mez_cuentas(struct pc_sb *b)
{
    for (int i = 0; i < 2; i++) { int32_t t = DB[b->mez[0x30 + i] >> 3]; b->gv[i] = b->tipo ? t * DB[b->mez[0x32 + i] >> 3] >> 8 : 256; b->gf[i] = b->tipo ? t * DB[b->mez[0x34 + i] >> 3] >> 8 : 256; b->gc[i] = b->tipo ? t * DB[b->mez[0x36 + i] >> 3] >> 8 : 256; }
    if (b->tipo < 2) return;
    uint8_t q = b->mez[0x80], d = b->mez[0x81]; b->irq = q & 1 ? 9 : q & 2 ? 5 : q & 4 ? 7 : 10; b->d8 = d & 1 ? 0 : d & 8 ? 3 : 1; b->d16 = d & 0x40 ? 6 : d & 0x80 ? 7 : 5;
}
static void mez_reinicia(struct pc_sb *b)
{
    uint8_t q = b->mez[0x80], d = b->mez[0x81]; __builtin_memset(b->mez, 0, sizeof b->mez); b->mez[0x80] = q ? q : 2; b->mez[0x81] = d ? d : 0x22;
    for (int i = 0x30; i < 0x38; i++) b->mez[i] = 0xF8;
    b->mez[0x44] = b->mez[0x45] = b->mez[0x46] = b->mez[0x47] = 0x80; b->mez[0x3C] = 0x1F; b->mez[0x3D] = 0x15; b->mez[0x3E] = 0x0B; b->irq = 5; b->d8 = 1; b->d16 = 5; mez_cuentas(b);
}
/* 04h, 22h, 26h, 28h y 2Eh (cuatro bits por lado) son otra forma de ver 32h, 30h, 34h, 36h y 38h */
static int mez_par(uint8_t i) { return i == 4 ? 0x32 : i == 0x22 ? 0x30 : i == 0x26 ? 0x34 : i == 0x28 ? 0x36 : i == 0x2E ? 0x38 : 0; }
static uint8_t mez_l(const struct pc_sb *b)
{
    int p = mez_par(b->mi); if (p) return (uint8_t)((b->mez[p] & 0xF0) | b->mez[p + 1] >> 4 | (b->tipo == 1 ? 0x11 : 0));
    return b->mi == 0x82 ? b->aviso | 0x20 : b->tipo < 2 && b->mi >= 0x30 ? 0xFF : b->mez[b->mi];
}
static void mez_e(struct pc_sb *b, uint8_t v)
{
    int p = mez_par(b->mi); if (!b->mi) { mez_reinicia(b); return; }
    if (p) { b->mez[p] = (uint8_t)((v & 0xF0) | (v & 0x80 ? 8 : 0)); b->mez[p + 1] = (uint8_t)(v << 4 | (v & 8 ? 8 : 0)); }
    else if (b->mi != 0x82 && (b->tipo == 2 || b->mi < 0x30)) b->mez[b->mi] = v;
    mez_cuentas(b);
}
static void sb_avisa(struct pc_maq *m, int b16) { SB->aviso |= (uint8_t)(b16 ? 2 : 1); pcm_irq(m, SB->irq); }
static void sb_empieza(struct pc_sb *b, int modo, uint32_t n, int seguido, int con_ref)
{
    b->modo = (uint8_t)modo; b->quedan = b->largo = n; b->seguido = (uint8_t)seguido; b->parar = 0; b->pausa = 0; b->ac = 0; b->bits = (uint8_t)(con_ref ? 255 : 0); b->paso = 0;
    b->signo = b->b16 = b->graba = 0; b->canales = (uint8_t)(modo == 1 && b->tipo == 1 && (b->mez[0x0E] & 2) ? 2 : 1);
    if (con_ref) b->ref = 128;
}
/* Bxh (16 bits) y Cxh (8): modo y cuantas muestras, contando las de los dos lados */
static void sb16_empieza(struct pc_sb *b)
{
    sb_empieza(b, 1, ((uint32_t)b->args[1] | (uint32_t)b->args[2] << 8) + 1, b->cmd >> 2 & 1, 0);
    b->b16 = b->cmd < 0xC0; b->graba = b->cmd >> 3 & 1; b->canales = (uint8_t)(b->args[0] & 0x20 ? 2 : 1); b->signo = b->args[0] >> 4 & 1; b->modo = 6;
}
static uint32_t dos(const struct pc_sb *b) { return ((uint32_t)b->args[0] | (uint32_t)b->args[1] << 8) + 1; }
static int sb_nargs(const struct pc_sb *b, uint8_t c)
{
    if (b->tipo == 2) { if (c >= 0xB0 && c < 0xD0) return 3; if (c == 0x41 || c == 0x42 || c == 0x0E || c == 0x05) return 2; if (c == 0x04 || c == 0x08 || c == 0x0F || c == 0xF9) return 1; }
    switch (c) { case 0x10: case 0x40: case 0xE0: case 0xE2: case 0xE4: case 0x38: return 1; case 0x14: case 0x16: case 0x17: case 0x24: case 0x48: case 0x74: case 0x75: case 0x76: case 0x77: case 0x80: return 2; default: return 0; }
}
static void sb_orden(struct pc_maq *m)
{
    struct pc_sb *b = SB;
    if (b->tipo == 2 && b->cmd >= 0xB0 && b->cmd < 0xD0) { sb16_empieza(b); return; }
    switch (b->cmd) {
    case 0x10: b->dac = b->dacd = (int16_t)((b->args[0] - 128) * 128); break;
    case 0x24: sb_empieza(b, 1, dos(b), 0, 0); b->graba = 1; break;
    case 0x2C: case 0x98: sb_empieza(b, 1, b->bloque + 1u, 1, 0); b->graba = 1; break;
    case 0x99: sb_empieza(b, 1, b->bloque + 1u, 0, 0); b->graba = 1; break;
    case 0x41: case 0x42: if (b->tipo == 2) { b->hz = (uint32_t)b->args[0] << 8 | b->args[1]; b->tc = 0; if (b->hz < 4000) b->hz = 4000; if (b->hz > 45454) b->hz = 45454; } break;
    case 0x38: gm_byte(&S->gm, b->args[0]); break;          /* SOMA_1268_MIDI */
    case 0x34: case 0x35: case 0x36: case 0x37: b->uart = 1; break;
    case 0x0F: sb_da(b, 0); break;
    case 0xD5: if (b->tipo == 2 && b->b16) b->pausa = 1; break;
    case 0xD6: b->pausa = 0; break;
    case 0xD9: if (b->b16) b->parar = 1; break;
    case 0x45: case 0x47: if (b->tipo == 2 && b->modo == 6 && b->b16 == (b->cmd == 0x47)) { b->seguido = 1; b->parar = 0; } break;      /* SOMA_1291_COLORES_WINDOWS: seguir, tras haber pedido parar al acabar el bloque */
    case 0xE3: if (b->tipo) { static const char K[] = "COPYRIGHT (C) CREATIVE TECHNOLOGY LTD, 1992."; for (uint32_t i = 0; i < sizeof K; i++) sb_da(b, (uint8_t)K[i]); } break;     /* lo miran algunos programas para saber cual es */
    case 0xF3: sb_avisa(m, 1); break;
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
    case 0x40: b->hz = 1000000u / (256u - b->args[0]); b->tc = 1; break;
    case 0x48: b->bloque = (uint16_t)(b->args[0] | b->args[1] << 8); break;
    case 0x80: sb_empieza(b, 5, dos(b), 0, 0); break;
    case 0xD0: b->pausa = 1; break;
    case 0xD4: b->pausa = 0; break;
    case 0xD1: b->altavoz = 1; break;
    case 0xD3: b->altavoz = 0; break;
    case 0xD8: sb_da(b, b->altavoz ? 0xFF : 0); break;
    case 0xDA: if (!b->b16) b->parar = 1; break;
    case 0xE0: sb_da(b, (uint8_t)~b->args[0]); break;
    case 0xE1: sb_da(b, (uint8_t)(b->tipo + 2)); sb_da(b, b->tipo == 2 ? 5 : (uint8_t)(b->tipo + 1)); break;      /* 2.01, 3.02 y 4.05 */
    /* SOMA_1245_PC_CIRRUS: los controladores de Windows se aseguran de que es una Sound Blaster y de que la DMA va: mandan bytes y el DSP deja en la memoria una cuenta hecha con ellos */
    case 0xE2: b->ida = (uint8_t)(b->ida + (b->args[0] ^ b->idx)); b->idx = (uint8_t)(b->idx >> 2 | b->idx << 6); (void)dma_pasa(m, b->d8, 1, b->ida); break;
    case 0x08: if (b->args[0] == 3) sb_da(b, 0x18); break;     /* del chip de efectos: que modelo es */
    case 0xF9: sb_da(b, b->args[0] == 0x0E ? 0xFF : b->args[0] == 0x0F ? 7 : b->args[0] == 0x37 ? 0x38 : 0); break;
    case 0xE4: b->prueba = b->args[0]; break;
    case 0xE8: sb_da(b, b->prueba); break;
    case 0xF2: sb_avisa(m, 0); break;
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
/* SOMA_1215_PC_SB16: PCM: de 8 o 16 bits, con o sin signo, de uno o dos canales */
static void sb_pcm(struct pc_maq *m)
{
    struct pc_sb *b = SB; int k = b->b16 ? b->d16 : b->d8;
    for (int i = 0; i < b->canales; i++) {
        int v = dma_pasa(m, k, b->graba, b->signo ? 0 : b->b16 ? 0x8000 : 0x80); if (v < 0) return;      /* la DMA aun no esta: espera */
        if (b->graba) v = 0; else if (b->b16) v = (b->signo ? (int16_t)v : v - 32768) / 2; else v = (b->signo ? (int8_t)v : v - 128) * 128;
        if (!i) b->dac = (int16_t)v;
        if (i || b->canales == 1) b->dacd = (int16_t)v;
        if (!--b->quedan) { sb_avisa(m, b->b16); if (b->seguido && !b->parar) b->quedan = b->modo == 6 ? b->largo : b->bloque + 1u; else { b->modo = 0; return; } }
    }
}
/* le toca otra muestra */
static void sb_muestra(struct pc_maq *m)
{
    struct pc_sb *b = SB; int v, otro = 1;
    if (b->modo == 1 || b->modo == 6) { sb_pcm(m); return; }
    if (b->modo >= 2 && b->modo <= 4 && b->bits && b->bits != 255) {            /* quedan trozos del byte */
        if (b->modo == 2) adpcm(b, b->resto & 15, 4, 0); else if (b->modo == 4) adpcm(b, b->resto >> (2 * (b->bits - 1)) & 3, 2, 2); else if (b->bits == 2) adpcm(b, b->resto >> 2 & 7, 3, 1); else adpcm(b, b->resto & 3, 2, 2);
        b->bits--; otro = 0;
    }
    if (otro) {
        if (b->modo == 5) v = 128;
        else if ((v = dma_pasa(m, b->d8, 0, 0)) < 0) return;        /* la DMA aun no esta: espera */
        if (b->modo == 5) b->ref = (uint8_t)v;
        else if (b->bits == 255) { b->ref = (uint8_t)v; b->bits = 0; }
        else { b->resto = (uint8_t)v; if (b->modo == 2) { adpcm(b, (uint32_t)v >> 4, 4, 0); b->bits = 1; } else if (b->modo == 4) { adpcm(b, (uint32_t)v >> 6, 2, 2); b->bits = 3; } else { adpcm(b, (uint32_t)v >> 5, 3, 1); b->bits = 2; } }
        if (!--b->quedan) {
            sb_avisa(m, 0);
            if (b->seguido && !b->parar) b->quedan = b->bloque + 1u; else if (!b->bits) b->modo = 0;
            else b->quedan = 0xFFFFFFFFu;                     /* los trozos que faltan del ultimo byte */
        }
        if (b->quedan > 0x20000u && !b->bits) b->modo = 0;
    } else if (b->quedan > 0x20000u && !b->bits) b->modo = 0;
    b->dac = b->dacd = (int16_t)((b->ref - 128) * 128);
}
static uint32_t sb_hz(const struct pc_sb *b) { uint32_t h = b->canales == 2 && b->tc ? b->hz / 2 : b->hz; return h ? h : 1; }      /* veces por segundo que toca */
uint64_t pcs_proximo(const struct pc_maq *m)
{
    const struct pc_sb *b = SB; if (!b->modo || b->pausa || b->quedan > 0x20000u || (b->modo != 5 && S->dma[b->b16 ? b->d16 : b->d8].masc)) return 0;
    return S->t + ((uint64_t)(b->quedan / (b->canales ? b->canales : 1u)) * PCS_HZ / sb_hz(b) + 1) * PCS_TICS;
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
    if (b->modo && !b->pausa) { b->ac += sb_hz(b); while (b->ac >= PCS_HZ) { b->ac -= PCS_HZ; sb_muestra(m); if (!b->modo) break; } }
    int32_t v = (int32_t)s->alt * 400; s->alt = 0;            /* 0 a 9600, sin la continua */
    s->dc += (v * 256 - s->dc) >> 8; v -= s->dc >> 8;
    int32_t cd[2] = { 0, 0 }; if (m->cd) pcd_mezcla(m->cd, &cd[0], &cd[1]);     /* SOMA_1219_PC_CD */
    int32_t fm[2], gm[2]; opl_par(&s->fm, fm); gm_par(&s->gm, gm); int voz = b->altavoz || b->tipo == 2;
    for (int i = 0; i < 2; i++) {
        int32_t x = v + (cd[i] * b->gc[i] >> 8) + ((fm[i] * 2 + gm[i]) * b->gf[i] >> 8) + (voz ? (i ? b->dacd : b->dac) * b->gv[i] >> 8 : 0); x = x > 32767 ? 32767 : x < -32768 ? -32768 : x;
        if (s->n < PCS_MAX) s->buf[s->n * 2 + (uint32_t)i] = (int16_t)x;
    }
    if (s->n < PCS_MAX) s->n++;
    /* SOMA_1280_COMO_USUARIO: la ultima muestra no se queda puesta: vuelve a cero en unas centesimas, como tras el condensador de la salida. Si no, cada sonido acaba en un chasquido */
    if (!b->modo || b->pausa) { b->dac = (int16_t)(b->dac - b->dac / 512 - (b->dac > 0) + (b->dac < 0)); b->dacd = (int16_t)(b->dacd - b->dacd / 512 - (b->dacd > 0) + (b->dacd < 0)); }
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
    int nv = m->perfil->nivel; s->sb.tipo = nv >= PCN_486 ? 2 : nv >= PCN_386 ? 1 : 0; mez_reinicia(&s->sb); s->fm.tres = s->sb.tipo != 0; opl_reinicia(&s->fm); gm_reinicia(&s->gm); sb_reinicia(&s->sb); for (int i = 0; i < 8; i++) s->dma[i].masc = 1;
}

/* ---------------------------------------------------------------- los puertos */
static uint8_t fm_estado(const struct pc_maq *m)
{
    uint8_t r = S->fm.reg[4], e = S->fm.tres ? 0 : 6; uint64_t t = pcm_ahora(m);
    if ((r & 0x41) == 1 && t - S->fm_t1 >= (256u - S->fm.reg[2]) * 96u) e |= 0xC0;       /* 80 y 320 microsegundos por paso */
    if ((r & 0x22) == 2 && t - S->fm_t2 >= (256u - S->fm.reg[3]) * 384u) e |= 0xA0;
    return e;
}
static void fm_escribe(struct pc_maq *m, uint8_t v)
{
    uint32_t r = S->fm.ind; uint64_t t = pcm_ahora(m);
    if (r == 4) {
        uint8_t a = S->fm.reg[4];
        if (v & 0x80) { S->fm_t1 = S->fm_t2 = t; return; }
        if ((v & 1) && !(a & 1)) S->fm_t1 = t;
        if ((v & 2) && !(a & 2)) S->fm_t2 = t;
    }
    pcs_hasta(m, t); opl_escribe(&S->fm, (uint16_t)r, v);
}
int pcs_in(struct pc_maq *m, uint32_t p)
{
    if (p < 0x10 || (p >= 0x80 && p < 0x90) || (p >= 0xC0 && p < 0xE0)) { pcs_hasta(m, pcm_ahora(m)); return dma_in(m, p); }
    struct pc_sb *b = SB;
    switch (p) {
    case 0x220: case 0x222: if (!b->tipo) return -1;
    /* fallthrough */
    case 0x388: case 0x228: return fm_estado(m);
    case 0x38A: return b->tipo ? fm_estado(m) : -1;
    case 0x221: case 0x223: case 0x38B: return b->tipo ? 0xFF : -1;
    case 0x389: case 0x229: return 0xFF;
    case 0x22A: { if (!b->sal_n) return b->sal[(b->sal_i + sizeof b->sal - 1) % sizeof b->sal]; uint8_t v = b->sal[b->sal_i]; b->sal_i = (b->sal_i + 1) % sizeof b->sal; b->sal_n--; return v; }
    case 0x22C: return 0x7F;                                  /* siempre lista */
    case 0x22E: pcs_hasta(m, pcm_ahora(m)); b->aviso &= 2; return b->sal_n ? 0xFF : 0x7F;
    case 0x22F: if (b->tipo == 2) { pcs_hasta(m, pcm_ahora(m)); b->aviso &= 1; } return 0xFF;
    case 0x224: return b->tipo ? b->mi : 0xFF;
    case 0x225: if (!b->tipo) return 0xFF;
        pcs_hasta(m, pcm_ahora(m)); return mez_l(b);
    case 0x226: return 0xFF;
    case 0x330: if (!b->tipo) return -1;
        b->mpu_hay = 0; b->aviso &= 3; return b->mpu;
    case 0x331: return !b->tipo ? -1 : b->mpu_hay ? 0x3F : 0xBF;      /* bit 7, nada que leer; bit 6, sin sitio para otro */
    default: return -1;
    }
}
int pcs_out(struct pc_maq *m, uint32_t p, uint8_t v)
{
    if (p < 0x10 || (p >= 0x80 && p < 0x90) || (p >= 0xC0 && p < 0xE0)) { pcs_hasta(m, pcm_ahora(m)); dma_out(m, p, v); m->c.pide_salir = 1; return 1; }
    struct pc_sb *b = SB;
    switch (p) {
    case 0x220: case 0x222: case 0x38A: if (!b->tipo) return 0;
        S->fm.ind = (uint16_t)(v | (p == 0x220 ? 0 : 0x100)); return 1;
    case 0x221: case 0x223: case 0x38B: if (!b->tipo) return 0;
        fm_escribe(m, v); return 1;
    case 0x388: case 0x228: S->fm.ind = v; return 1;
    case 0x389: case 0x229: fm_escribe(m, v); return 1;
    case 0x224: b->mi = v; return 1;
    case 0x225: if (b->tipo) { pcs_hasta(m, pcm_ahora(m)); mez_e(b, v); } return 1;
    case 0x226: pcs_hasta(m, pcm_ahora(m)); if (b->rst && !(v & 1)) { sb_reinicia(b); sb_da(b, 0xAA); } else b->rst = v & 1; return 1;
    case 0x330: if (!b->tipo) return 0;                       /* SOMA_1268_MIDI: las notas, al sintetizador */
        pcs_hasta(m, pcm_ahora(m)); gm_byte(&S->gm, v); return 1;
    case 0x331: if (!b->tipo) return 0;                   /* solo el modo UART, como la de verdad; el reinicio desde el no contesta */
        if (v == 0xFF) { pcs_hasta(m, pcm_ahora(m)); gm_calla(&S->gm, -1, 0); }
        if (v == 0xFF || v == 0x3F) { int calla = v == 0xFF && b->mpu_uart; b->mpu_uart = v == 0x3F; b->mpu_hay = 0; if (!calla) { b->mpu = 0xFE; b->mpu_hay = 1; b->aviso |= 4; pcm_irq(m, b->irq); m->c.pide_salir = 1; } }
        return 1;
    case 0x22C:
        pcs_hasta(m, pcm_ahora(m)); if (b->uart) { gm_byte(&S->gm, v); return 1; }
        if (b->faltan) { b->args[b->nargs++ & 3] = v; if (!--b->faltan) sb_orden(m); }
        else { b->cmd = v; b->nargs = 0; b->faltan = (uint8_t)sb_nargs(b, v); if (!b->faltan) sb_orden(m); }
        m->c.pide_salir = 1;                                  /* que se mire cuando acaba el bloque */
        return 1;
    default: return 0;
    }
}
