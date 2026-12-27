/* SOMA_1249_MAC_QUADRA: los Mac del 68040: LC 475, Centris 650, Quadra 650 y Performa 580 y 630. Son dos chips. Uno lleva la memoria y, casi siempre, la pantalla: djMEMC (los
 * 650), MEMCjr (el LC 475) y F108 (los Performa, con la pantalla en otro, Valkyrie). El otro, los aparatos: IOSB y PrimeTime, con los dos VIA, el sonido, la disquetera y el SCSI.
 * El teclado y el reloj van por Cuda (mac_egret.c), menos en los 650, que los llevan como el IIcx. Las direcciones y los registros, de las notas de Apple para programadores y de
 * lo que MAME documenta de los aparatos de verdad; el codigo es propio. Los discos los lleva el controlador de SOMA: aqui SCSI, IDE y disquetera estan, pero vacios. */
#include "mac_maq.h"
#define II (&m->ii)
#define Q (&m->q4)
#define C (&m->c30)
#define LC (m->p->lc)
#define VAL (LC == LC_F108)
enum { PB_IFR_RAN = 2, PB_IFR_SCSI = 8, PB_IFR_SON = 0x10 };

/* ---------------------------------------------------------------- el segundo VIA: avisa cuando algo empieza a pedir, y hay que quitarlo a mano */
void m40_mira(struct mac_maq *m)
{
    uint8_t v = (uint8_t)((Q->vbl && (VAL ? Q->reg[6] & 1 : Q->sw[1] & 1) ? PB_IFR_RAN : 0) | (Q->scsi_int ? PB_IFR_SCSI : 0) | (II->a.pide ? PB_IFR_SON : 0)), n = (uint8_t)(v & ~Q->antes); Q->antes = v; mac_via2_pide(m, n);
}
static uint32_t via2_l(struct mac_maq *m, uint32_t r)
{
    const struct mac_via *v = &II->v2;
    switch (r) {
    case 0: return v->orb & v->ddrb; case 1: case 15: return Q->antes & PB_IFR_RAN ? 0xBF : 0xFF;      /* que ranura pide: la pantalla, en el bit 6 */
    case 2: return v->ddrb; case 3: return v->ddra; case 11: return v->acr; case 12: return v->pcr; case 13: return v->ifr | (v->ifr & v->ier & 0x7F ? 0x80u : 0); case 14: return v->ier | 0x80u; default: return 0;
    }
}
static void via2_e(struct mac_maq *m, uint32_t r, uint8_t d)
{
    struct mac_via *v = &II->v2; C->queda = 0;
    switch (r) { case 0: v->orb = d; return; case 2: v->ddrb = d; return; case 3: v->ddra = d; return; case 11: v->acr = d; return; case 12: v->pcr = d; return; case 13: v->ifr &= (uint8_t)~(d & 0x7F); break; case 14: if (d & 0x80) v->ier |= d & 0x3B; else v->ier &= (uint8_t)~(d & 0x3B); break; default: return; }
    mac_via2_pide(m, 0);
}
/* ---------------------------------------------------------------- el SCSI (53C96), sin nada enchufado: a quien se llame, no contesta */
static uint32_t scsi_l(struct mac_maq *m, uint32_t r)
{
    struct mac_96 *s = &Q->s; switch (r) {
    case 2: { uint8_t v = s->fifo[0]; if (s->n) { s->n--; for (int i = 0; i < 15; i++) s->fifo[i] = s->fifo[i + 1]; } return v; }
    case 4: return Q->scsi_int ? 0x80 : 0; case 5: { uint32_t v = s->motivo; s->motivo = 0; s->paso = 0; Q->scsi_int = 0; m40_mira(m); return v; } case 6: return s->paso; case 7: return s->n | (uint32_t)s->paso << 5;
    default: return s->r[r]; }
}
static void scsi_pide(struct mac_maq *m, uint8_t por) { Q->s.motivo |= por; Q->scsi_int = 1; m40_mira(m); }
static void scsi_e(struct mac_maq *m, uint32_t r, uint8_t d)
{
    struct mac_96 *s = &Q->s; if (r == 2) { if (s->n < 16) s->fifo[s->n++] = d; return; }
    s->r[r] = d; if (r != 3) return;
    switch (d & 0x7F) {
    case 0: return; case 1: s->n = 0; return; case 2: __builtin_memset(s, 0, sizeof *s); Q->scsi_int = 0; m40_mira(m); return;
    case 3: if (!(s->r[8] & 0x40)) scsi_pide(m, 0x80); return;
    case 0x41: case 0x42: case 0x43: case 0x46: s->t = m->t + mac_us(4000); return;      /* llamar a un aparato: a los 4 ms, que no hay nadie (el de verdad espera 250) */
    case 0x44: return; case 0x45: scsi_pide(m, 8); return; default: scsi_pide(m, 0x40); return;
    }
}
/* ---------------------------------------------------------------- la pantalla */
static uint32_t hilos(const struct mac_maq *m, uint32_t tira)    /* que monitor hay: el Mac tira de uno de los tres hilos y mira los otros dos */
{
    static const uint8_t X[3][3] = { { 0, 0, 0 }, { 2, 3, 1 }, { 3, 2, 2 } }; uint32_t v = 7, p = II->pant; if (!p) return 6;
    if (VAL && p == 2) return 2;
    if (tira == 4) v &= 4u | X[p][0]; else if (tira == 2) v &= (X[p][1] & 2u) << 1 | 2u | (X[p][1] & 1u); else if (tira == 1) v &= (uint32_t)X[p][2] << 1 | 1u;
    return v;
}
static void pantalla(struct mac_maq *m)
{
    uint32_t w = 640, h = 480, k, f, ini; II->negro = 0;
    if (VAL) {
        switch (Q->reg[0]) { case 2: w = 512; h = 384; break; case 6: case 11: break; case 9: w = 832; h = 624; break; case 12: case 13: w = 800; h = 600; break; default: II->negro = 1; w = m->w; h = m->h; break; }
        k = Q->reg[1] & 7; if (k > 4) k = 3; f = (w == 800 ? 104 : w / 8) << k; ini = 0x1000;
    } else {
        static const uint8_t K[8] = { 0, 0, 1, 1, 2, 2, 3, 5 }; uint32_t d = 1u << (Q->pb >> 5 & 3), a = (Q->sw[17] - Q->sw[16]) * d, b = (Q->sw[24] >> 1) - (Q->sw[23] >> 1);
        if (a >= 256 && a <= 1024 && b >= 192 && b <= 768 && Q->sw[17] > Q->sw[16] && Q->sw[24] > Q->sw[23]) { w = a & ~7u; h = b; } else { w = m->w; h = m->h; }
        k = (Q->pb1 & 0xC0) == 0xC0 && (Q->pb & 6) == 6 ? 4 : K[Q->pb >> 2 & 7]; II->negro = Q->sw[0] & 1; f = Q->da[2] * 4; ini = Q->da[0] << 9 | (Q->da[1] & 15) << 5;
    }
    II->fila = f; Q->ini = ini; m->w = w; m->h = h; II->modo = (uint8_t)k; m->pinta = 1;
}
static uint32_t vid_l(struct mac_maq *m, uint32_t r)             /* DAFB: r, el numero de registro de 32 bits */
{
    if (r < 0x40) return r == 7 ? hilos(m, Q->tira) ^ 7 : r == 11 ? (Q->da[11] & 0x1FF) | 3u << 9 : r < 6 ? Q->da[r] : 0;
    if (r < 0x80) { r -= 0x40; if (r == 2) return Q->vbl; if (r == 5) { Q->vbl = 0; m40_mira(m); return 0; } return r > 7 && r < 26 ? Q->sw[r] : 0; }
    if (r == 0x80) { II->d_i = 0; return II->d_dir; }
    if (r == 0x84) { uint32_t v = II->d_i < 3 ? II->pal[II->d_dir] >> (16 - 8 * II->d_i) & 255 : 0; if (++II->d_i == 3) { II->d_i = 0; II->d_dir++; } return v; }
    return r == 0x88 ? II->d_dir == 1 && (Q->pb & 6) == 6 ? Q->pb1 : Q->pb : 0;
}
static void color(struct mac_maq *m, uint8_t d) { uint32_t s = 16u - 8u * II->d_i, *p = &II->pal[II->d_dir]; *p = (*p & ~(255u << s)) | (uint32_t)d << s; if (++II->d_i == 3) { II->d_i = 0; II->d_dir++; } }
static void vid_e(struct mac_maq *m, uint32_t r, uint32_t v)
{
    if (r < 0x40) { v &= 0xFFF; if (r == 7) Q->tira = (v & 7) ^ 7; else if (r < 12) { Q->da[r] = (uint16_t)v; if (r < 3) pantalla(m); } return; }
    if (r < 0x80) { r -= 0x40; v &= 0xFFF; if (r == 3 || r == 5) { if (r == 5) Q->vbl = 0; } else if (r < 26) { Q->sw[r] = (uint16_t)v; if (r == 1 && !(v & 1)) Q->vbl = 0; if (!r || r > 15) pantalla(m); } m40_mira(m); return; }
    if (r == 0x80) { II->d_dir = (uint8_t)v; II->d_i = 0; } else if (r == 0x84) color(m, (uint8_t)v);
    else if (r == 0x88) { if (II->d_dir == 1 && (Q->pb & 6) == 6) Q->pb1 = (uint8_t)((v & 0xF0) | (LC == LC_JR ? 2 : 1)); else Q->pb = (uint8_t)v; pantalla(m); }
}
/* en el MEMCjr los registros de la pantalla van de seis en seis bits: los de arriba se dejan antes en otro sitio */
static uint32_t dafb_l(struct mac_maq *m, uint32_t r) { uint32_t v = vid_l(m, r); if (LC != LC_JR || r >= 0x80) return v; Q->guarda = v >> 6 & 63; return v & 63; }
static void dafb_e(struct mac_maq *m, uint32_t r, uint32_t v) { if (LC == LC_JR && r < 0x80) { v = (v & 63) | Q->guarda << 6; Q->guarda = 0; } vid_e(m, r, v); }
static uint32_t valk_l(struct mac_maq *m, uint32_t o)            /* Valkyrie: un byte cada cuatro */
{
    switch (o) { case 0: return Q->reg[0]; case 4: return Q->reg[1]; case 0x10: return (Q->reg[4] & 0x7Eu) | (m->linea * (m->h + 28) >= m->h * MAC_LINEAS ? 0x80u : 0) | Q->vbl; case 0x14: return Q->vbl && Q->reg[6] & 1 ? 0x81 : 0; case 0x18: return Q->reg[6]; case 0x1C: return hilos(m, Q->tira) << 4; default: return 0; }
}
static void valk_e(struct mac_maq *m, uint32_t o, uint8_t d)
{
    switch (o) {
    case 0: Q->reg[0] = d; pantalla(m); return; case 4: Q->reg[1] = d & 7; pantalla(m); return;
    case 8: Q->reg[0] = 0x9F; Q->reg[1] = Q->reg[6] = 0; pantalla(m); break; case 0x10: Q->reg[4] = d; if (d & 1) Q->vbl = 0; break;
    case 0x18: if (d & 0x80) Q->reg[6] |= d & 3; else Q->reg[6] &= (uint8_t)~d; break; case 0x1C: Q->tira = d & 7; return; default: return; }
    m40_mira(m);
}
/* ---------------------------------------------------------------- lo que hay en cada direccion */
static uint8_t *rom(struct mac_maq *m, uint32_t a, int que) { if (m->cubre) { m->cubre = 0; mcpu_vacia(C); } return que == 1 ? 0 : (que == 2 || II->rom_v ? II->rom_e : (uint8_t *)(uintptr_t)m->rom) + (a & (m->rom_n - 1)); }
uint8_t *m40_pagina(void *x, uint32_t f, int que)
{
    struct mac_maq *m = (struct mac_maq *)x;
    if (f < 0x40000000) return m->cubre ? que == 1 ? 0 : (uint8_t *)(uintptr_t)m->rom + (f & (m->rom_n - 1)) : f < m->ram_n ? m->ram + f : 0;
    if (f >> 28 == 4) return rom(m, f, que);
    return f >= 0xF9000000 && f < 0xF9000000 + MLC_VRAM ? II->vram + (f & (MLC_VRAM - 1)) : 0;
}
static uint8_t mac_eth(uint32_t i) { static const uint8_t D[6] = { 8, 0, 7, 0x53, 0x4F, 0x4D }; uint8_t v = D[i], r = 0; for (int k = 0; k < 8; k++) r = (uint8_t)(r << 1 | (v >> k & 1)); return r; }      /* el numero de su Ethernet, con los bits del reves */
/* un acceso de n bytes en o, dentro de los 256 KB de los aparatos. -1: ahi no hay nada, y se lee un cero */
static int aparato(struct mac_maq *m, uint32_t o, int n, int esc, uint32_t v, uint32_t *q)
{
    uint8_t b = (uint8_t)(v >> (8 * (n - 1))); uint32_t r, z = o >> 13; *q = 0;
#define UNO(e) do { r = (e); *q = n == 1 ? r : n == 2 ? r * 0x101u : r * 0x1010101u; return 0; } while (0)
    switch (z) {
    case 0: if (esc) { mac_via_e(m, &m->v, o >> 9 & 15, b); return 0; } UNO(mac_via_l(m, &m->v, o >> 9 & 15));
    case 1: if (esc) { via2_e(m, o >> 9 & 15, b); return 0; } UNO(via2_l(m, o >> 9 & 15));
    case 4: if (LC != LC_DJ || esc) return -1; for (int i = 0; i < n; i++) { uint32_t k = (o + (uint32_t)i) & 0x1FFF; b = 0; if (k < 6) b = mac_eth(k); else if (k == 7) { b = 0xFF; for (uint32_t j = 0; j < 6; j++) b ^= mac_eth(j); } *q = *q << 8 | b; } return 0;
    case 5: {                                                    /* Ethernet (SONIC), sin cable: guarda sus registros y da por hecho lo que se le manda */
        if (LC != LC_DJ) return -1;
        uint32_t k = o >> 2 & 63; if (!esc) { *q = n == 1 && !(o & 1) ? Q->eth[k] >> 8 : Q->eth[k]; return 0; } if (n == 1) return 0;
        v &= 0xFFFF; if (k == 5) { Q->eth[5] &= (uint16_t)~v; return 0; }
        if (k == 0) { if (v & 0x80) Q->eth[0] = 0x94; else { Q->eth[0] = (uint16_t)((Q->eth[0] & 0x80 ? 0 : Q->eth[0]) | (v & 0x3F)); if (v & 0x200) Q->eth[5] |= 0x1000; if (v & 0x100) Q->eth[5] |= 0x800; if (v & 2) { Q->eth[0] &= (uint16_t)~2; Q->eth[5] |= 0x200; } } return 0; }
        if (k != 40) Q->eth[k] = (uint16_t)v;
        return 0; }
    case 6: if (esc) { mac_scc_e(m, o, b); return 0; } UNO(mac_scc_l(m, o));
    case 7: {                                                    /* el que lleva la memoria: como estan puestos los bancos */
        uint32_t k = o >> 2 & 31; if (VAL) return -1; if (LC == LC_JR) { if (k == 31) { if (esc) Q->guarda = v & 63; else *q = Q->guarda; } return 0; }
        if (esc) Q->mem[k] = n == 4 ? v : v << (8 * (4 - n - (int)(o & 3))); else *q = Q->mem[k] >> (8 * (4 - n - (int)(o & 3))); if (n < 4) *q &= n == 1 ? 0xFF : 0xFFFF; return 0; }
    case 8: if ((o & 0x1FFF) < 0x100) { if (esc) { scsi_e(m, o >> 4 & 15, b); return 0; } UNO(scsi_l(m, o >> 4 & 15)); } return 0;
    case 10: for (int i = 0; i < n; i++) { uint32_t a = (o + (uint32_t)i) & 0x1FFF; if (esc) mlc_asc_e(m, a, (uint8_t)(v >> (8 * (n - 1 - i)))); else *q = *q << 8 | mlc_asc_l(m, a); } return 0;
    case 12: { uint32_t k = o >> 8 & 31; if (esc) Q->iosb[k] = (uint16_t)(n == 1 ? v << (o & 1 ? 0 : 8) : v); else *q = n == 1 ? (Q->iosb[k] >> (o & 1 ? 0 : 8)) & 255 : Q->iosb[k]; return 0; }
    case 13: if (!VAL) return -1; if (!esc) { r = (o & 0x1FFF) >= 0x100 ? (o & 0x1FFF) < 0x104 ? 0xFF00u | (Q->vbl ? 0xC0u : 0) : 0 : (o & 0x1FFF) < 0x40 ? 0x7F7F : 0x2020; *q = n == 1 ? r >> (o & 1 ? 0 : 8) & 255 : n == 2 ? r : r * 0x10001u; } return 0;      /* IDE, sin disco: el bit de ocupado, a tierra */
    case 15: b = (uint8_t)(n == 2 && !(v >> 8) ? v : b); if (esc) { (void)mlc_swim2(m, o >> 9, 1, b); return 0; } r = mlc_swim2(m, o >> 9, 0, 0); *q = n == 1 ? r : r << 8; return 0;
    case 18: { if (!VAL) return -1; uint32_t k = o >> 2 & 7; if (!esc) { r = k == 0 ? (II->d_i = 0, II->d_dir) : k == 1 ? II->pal[II->d_dir] >> (16 - 8 * II->d_i) & 255 : 0; if (k == 1 && ++II->d_i == 3) { II->d_i = 0; II->d_dir++; } *q = r << (8 * (n - 1)); return 0; } if (k == 0) { II->d_dir = b; II->d_i = 0; } else if (k == 1) color(m, b); return 0; }
    case 21: if (!VAL) return -1; if (esc) valk_e(m, o & 0x3C, b); else *q = valk_l(m, o & 0x3C) << (8 * (n - 1)); return 0;
    default: return -1;
    }
}
/* 0: un aparato; 1: un hueco que se lee a cero; -1: fallo de bus, que es como se sabe que en una ranura no hay nada */
static int llega(struct mac_maq *m, uint32_t f, int n, int esc, uint32_t v, uint32_t *q)
{
    *q = 0; if (f < 0x50000000) return 1;
    if (f < 0x60000000) {
        if (f >= 0x5FFF0000) { static const uint32_t ID[4] = { 0xA55A2221, 0xA55A2BAD, 0xA55A2252, 0xA55A225A }; if (!esc) *q = ID[LC == LC_JR ? 0 : LC == LC_DJ ? 1 : m->modelo == MACP_P580 ? 3 : 2] >> (8 * (4 - n - (int)(f & 3))) & (n == 4 ? ~0u : (1u << 8 * n) - 1); return 1; }
        if (f >> 24 != 0x50) return 1;
        uint32_t o = f & (VAL && (f & 0xFFFFF) >= 0x20000 ? 0xFFFFF : 0x3FFFF); return aparato(m, o, n, esc, v, q);      /* todo esta repetido cada 256 KB, menos Valkyrie */
    }
    if (f >> 24 != 0xF9) return -1;
    if (VAL || f < 0xF9800000 || f >= 0xF9800400) return 1;
    uint32_t r = f >> 2 & 0xFF; int s = 8 * (4 - n - (int)(f & 3)); if (esc) dafb_e(m, r, v << s); else { *q = dafb_l(m, r) >> s; if (n < 4) *q &= n == 1 ? 0xFF : 0xFFFF; }
    return 0;
}
int m40_lee(void *x, uint32_t f, int n, uint32_t *v) { struct mac_maq *m = (struct mac_maq *)x; int e = llega(m, f, n, 0, 0, v); mac_anota(m, C->pc0, f, e < 0 && f >= 0x60000000 ? 0xDEADBEEF : *v, 0); return e < 0 && f >= 0x60000000 ? -1 : 0; }
int m40_escribe(void *x, uint32_t f, int n, uint32_t v) { struct mac_maq *m = (struct mac_maq *)x; uint32_t q; mac_anota(m, C->pc0, f, v, 1); return llega(m, f, n, 1, v, &q) < 0 && f >= 0x60000000 ? -1 : 0; }
/* ---------------------------------------------------------------- encender y andar */
uint32_t m40_pa(const struct mac_maq *m) { return LC != LC_DJ ? 0x80 : m->modelo == MACP_C650 ? 0xC6 : 0xD2; }      /* en los 650, cuatro patas dicen a la ROM cual es */
void m40_reinicia(struct mac_maq *m)
{
    uint8_t p = II->pant; __builtin_memset(&II->v2, 0, sizeof II->v2); __builtin_memset(&II->a, 0, sizeof II->a); II->a.no[0] = II->a.no[1] = 1; __builtin_memset(II->swim, 0, sizeof II->swim); __builtin_memset(Q, 0, sizeof *Q); II->swim[6] = 0x40; II->b24 = 0; II->rom_v = 0; II->d_i = II->d_dir = 0; II->pant = p;
    Q->reg[0] = 0x80; Q->sw[0] = 1; Q->eth[0] = 0x94; Q->eth[40] = 6; for (uint32_t i = 0; i < 256; i++) II->pal[i] = (255 - i) * 0x10101u; pantalla(m); mcpu_vacia(C);
}
int m40_linea(struct mac_maq *m)
{
    if (Q->s.t && m->t >= Q->s.t) { Q->s.t = 0; Q->s.n = 0; scsi_pide(m, 0x20); }
    if (m->linea == m->h * MAC_LINEAS / (m->h + 28)) { Q->vbl = 1; m40_mira(m); }
    return mlc_muestra(m);
}
const uint8_t *m40_video(const struct mac_maq *m, uint32_t *n) { *n = II->fila * m->h; if (Q->ini >= MLC_VRAM) { *n = 0; return II->vram; } if (*n > MLC_VRAM - Q->ini) *n = MLC_VRAM - Q->ini; return II->vram + Q->ini; }
void m40_imagen(const struct mac_maq *m, uint32_t *px)
{
    uint32_t n, k = II->modo, w = m->w; const uint8_t *v = m40_video(m, &n), *fin = v + n;
    for (uint32_t y = 0; y < m->h; y++, v += II->fila) {
        if (II->negro || v + (w << k >> 3) > fin) { for (uint32_t x = 0; x < w; x++) *px++ = 0; continue; }
        if (k == 5) for (uint32_t x = 0; x < w; x++) *px++ = (uint32_t)v[x * 4 + 1] << 16 | (uint32_t)v[x * 4 + 2] << 8 | v[x * 4 + 3];
        else if (k == 4) for (uint32_t x = 0; x < w; x++) { uint32_t p = (uint32_t)v[x * 2] << 8 | v[x * 2 + 1], r = p >> 10 & 31, g = p >> 5 & 31, a = p & 31; *px++ = (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (a << 3 | a >> 2); }
        else if (k == 3) for (uint32_t x = 0; x < w; x++) *px++ = II->pal[v[x]];
        else { uint32_t b = 1u << k, mk = (1u << b) - 1; for (uint32_t x = 0; x < w; x++) { uint32_t s = x * b; *px++ = II->pal[v[s >> 3] >> (8 - b - (s & 7)) & mk]; } }
    }
}
