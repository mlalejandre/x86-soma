/* SOMA_1244_MAC_LC: la familia LC. Un solo chip de Apple hace de casi todo: memoria, video en la placa, sonido y el segundo VIA. Son cinco, muy parecidos:
 *   V8, en el LC (68020) y el LC II; Eagle, en el Classic II, con pantalla de 512 x 342 en blanco y negro sacada de la RAM; Spice, en el Color Classic, de 512 x 384;
 *   VASP, en el IIvx; y Sonora, en el LC III, de 32 bits y con mas monitores.
 * El teclado, el raton, el reloj y los ajustes, por Egret (mac_egret.c). Las direcciones y los registros, de las notas de Apple para cada uno y de lo que MAME documenta de
 * los aparatos de verdad; el codigo es propio. Los discos, como en los demas: aqui el controlador se pone encima del de la ROM, que ya no se usa. */
#include "mac_maq.h"
#define II (&m->ii)
#define C (&m->c30)
#define LC (m->p->lc)
#define DE24 (LC <= LC_SPICE)                                    /* solo miran 25 hilos de la direccion: el 31 y del 23 al 0 */
#define SON8 (LC != LC_SPICE && LC < LC_SONORA)                  /* el sonido, de una sola cola */
#define R(i) (II->rbv[i])
enum { R_PB = 0, R_CONF = 1, R_RANURAS = 2, R_VIDEO = 0x10, R_RAN_ON = 0x12, R_IER = 0x13 };
enum { S_MODO = 0x18, S_FONDO, S_MONITOR, S_PRUEBA };             /* los cuatro registros de video del Sonora, guardados detras */
enum { A_VER = 0, A_MODO, A_CTRL, A_COLA, A_EST, A_ONDAS, A_VOL, A_RELOJ };

/* ---------------------------------------------------------------- el segundo VIA */
static void mira(struct mac_maq *m)
{
    if (LC >= LC_JR) { m40_mira(m); return; }
    uint8_t *f = &II->v2.ifr; if (~R(R_RANURAS) & R(R_RAN_ON) & 0x78) *f |= 2; else *f &= (uint8_t)~2;
    if (II->a.pide) *f |= 0x10; else *f &= (uint8_t)~0x10;       /* los dos duran lo que dure su causa */
    mac_via2_pide(m, 0);
}
static void pantalla(struct mac_maq *m)                          /* de que tamano es y cuantos colores tiene */
{
    uint32_t w = 640, h = 480, k = R(R_VIDEO) & 7; II->negro = 0;
    if (LC == LC_EAGLE) { w = MAC_W; h = MAC_H; k = 0; II->fila = 64; }
    else if (LC == LC_SONORA) {
        switch (R(S_MODO) & 0x1F) { case 2: w = 512; h = 384; break; case 6: case 11: break; case 9: w = 832; h = 624; break; default: II->negro = 1; w = m->w; h = m->h; }
        k = R(S_FONDO) & 7; if (R(S_MODO) & 0x80) II->negro = 1;
        if (k > 4 || (k == 4 && w == 832)) k = 3;
        II->fila = w << k >> 3;
    } else { if (LC == LC_SPICE || II->pant) { w = 512; h = 384; } if (k > 4) k = 4; II->fila = LC == LC_VASP ? 2048 : k == 4 ? w * 2 : 1024; }
    m->w = w; m->h = h; II->modo = (uint8_t)k; m->pinta = 1;
}
static uint32_t rv_l(struct mac_maq *m, uint32_t r)
{
    static const uint8_t MON[3] = { 6, 2, 2 }; const struct mac_via *v = &II->v2; r &= LC == LC_SONORA ? 0x1F : 0x13;
    switch (r) {
    case R_PB: return DE24 ? R(r) : 0; case R_CONF: return DE24 ? R(r) | 4u : 0; case R_RANURAS: return R(r);
    case 3: return v->ifr | (v->ifr & v->ier & 0x7F ? 0x80u : 0); case R_IER: return v->ier; case R_RAN_ON: return R(r);
    case R_VIDEO: return (R(r) & 0xC7u) | (LC == LC_SONORA || LC == LC_EAGLE ? 0u : LC == LC_SPICE ? 0x10u : (uint32_t)MON[II->pant] << 3);      /* que monitor hay */
    default: return 0;
    }
}
static void rv_e(struct mac_maq *m, uint32_t o, uint8_t d)
{
    struct mac_via *v = &II->v2; uint32_t r = o & (LC == LC_SONORA ? 0x1F : 0x13); uint8_t *q = r == R_IER ? &v->ier : &R(r); if (DE24 && (o >> 9 & 15) == 1) return;
    switch (r) {
    case R_PB: *q = d; if (m->p->cpu == 20) { uint8_t b = !(d & 8); if (b != II->b24) { II->b24 = b; mcpu_vacia(C); } } return;      /* el LC no tiene MMU: PB3 le tapa los ocho hilos de arriba */
    case R_CONF: if (*q != d) { *q = d; mcpu_vacia(C); } return;      /* donde va cada banco de memoria */
    case R_RANURAS: *q |= d & 0x40; break;
    case 3: v->ifr &= (uint8_t)~(d & 0x7F); break;
    case R_VIDEO: *q = d; pantalla(m); return;
    case R_RAN_ON: case R_IER: if (d & 0x80) *q |= d & 0x7F; else *q &= (uint8_t)~d; break;
    default: return;
    }
    mira(m);
}
/* ---------------------------------------------------------------- la paleta, y los registros de video del Sonora */
static uint32_t dac_l(struct mac_maq *m, uint32_t r)
{
    if (r == 0) { II->d_i = 0; return II->d_dir; }
    if (r == 1) { uint32_t v = II->pal[II->d_dir] >> (16 - 8 * II->d_i) & 255; if (++II->d_i == 3) { II->d_i = 0; II->d_dir++; } return v; }
    return r == 2 ? II->d_modo : 0;
}
static void dac_e(struct mac_maq *m, uint32_t r, uint8_t d)
{
    if (r == 0) { II->d_dir = d; II->d_i = 0; } else if (r == 2) II->d_modo = d;
    else if (r == 1) { uint32_t s = 16u - 8u * II->d_i, *p = &II->pal[II->d_dir]; *p = (*p & ~(255u << s)) | (uint32_t)d << s; if (++II->d_i == 3) { II->d_i = 0; II->d_dir++; } }
}
static uint32_t son_l(struct mac_maq *m, uint32_t r)
{
    if (r == 2) {                                                /* el Mac tira de cada uno de los tres hilos del monitor y mira que pasa en los otros */
        uint32_t f = R(S_MONITOR), v = 7;
        if (II->pant == 1) { if (!(f & 12)) v &= 6; if (!(f & 10)) v &= 7; if (!(f & 9)) v &= 3; }      /* el de 832 x 624 */
        else { v = II->pant ? 2 : 6; if (!(f & 8)) v &= f & 7; }
        return f | v << 4;
    }
    return r < 4 ? R(S_MODO + r) : r == 6 ? m->linea >> 8 : r == 7 ? m->linea & 255 : 0;
}
static void son_e(struct mac_maq *m, uint32_t r, uint8_t d) { if (r > 3) return; R(S_MODO + r) = r == 0 ? d & 0x9F : r == 1 ? d & 7 : r == 2 ? d & 15 : d & 1; if (r < 2) pantalla(m); }
/* ---------------------------------------------------------------- el sonido: el ASC, sin ondas y sin apagarse; en el V8, de un solo canal */
static void est(struct mac_maq *m)
{
    struct mac_asc *a = &II->a; uint32_t x = a->n[0], y = a->n[1]; if (LC >= LC_JR) { a->r[A_EST] = (uint8_t)((x < 512) | (!x || x > 1022) << 1 | (y < 512) << 2 | (!y || y > 1022) << 3); return; }      /* cada oreja, lo suyo */
    a->r[A_EST] = (uint8_t)(SON8 ? (x < 512) | (!x || x > 1022) << 1 : 2 | (x < 512 || y < 512) << 2 | (!x || !y || x > 1022 || y > 1022) << 3);
}
uint32_t mlc_asc_l(struct mac_maq *m, uint32_t o)
{
    struct mac_asc *a = &II->a; o &= 0xFFF; if (o < 0x800) return a->f[o]; if (o == 0xF09 || o == 0xF29) return SON8 ? 1 : a->no[o >> 5 & 1]; o -= 0x800;
    switch (o) {
    case A_VER: return SON8 ? 0xE8 : LC >= LC_JR ? 0xB0 : 0xBC; case A_MODO: return 1; case A_CTRL: case A_COLA: return SON8; case A_ONDAS: case A_RELOJ: case 10: return 0;
    case A_EST: { uint8_t v; est(m); v = a->r[A_EST]; if (!(v & (SON8 ? 1 : 4)) && a->pide) { a->pide = 0; mira(m); } return v; }
    default: return o < sizeof a->r ? a->r[o] : 0;
    }
}
void mlc_asc_e(struct mac_maq *m, uint32_t o, uint8_t d)
{
    struct mac_asc *a = &II->a; o &= 0xFFF;
    if (o < 0x800) { uint32_t k = o >> 10; if (k && SON8) return; if (a->n[k] < 1024) { a->f[k * 1024 + ((a->lee[k] + a->n[k]) & 1023)] = d; a->n[k]++; } if (SON8 && a->pide) { est(m); if (!a->r[A_EST]) { a->pide = 0; mira(m); } } return; }
    if (o == 0xF09 || o == 0xF29) { if (SON8) return; a->no[o >> 5 & 1] = d & 1; if (d & 1) a->pide = 0; mira(m); return; }
    o -= 0x800; if (o == A_COLA && d & 0x80) a->n[0] = a->n[1] = a->lee[0] = a->lee[1] = 0;
    if (o == A_VOL) a->r[o] = d;
}
int mlc_muestra(struct mac_maq *m)
{
    struct mac_asc *a = &II->a; int s = 0, antes = a->pide;
    for (uint32_t k = 0; k < (SON8 ? 1u : 2u); k++) if (a->n[k]) { s += (int)a->f[k * 1024 + a->lee[k]] - 128; a->lee[k] = (uint16_t)((a->lee[k] + 1) & 1023); a->n[k]--; }
    if (SON8) { s *= 2; if (a->n[0] < 512) a->pide = 1; } else if (LC >= LC_JR) { if ((a->n[0] < 512 && !a->no[0]) || (a->n[1] < 512 && !a->no[1])) a->pide = 1; } else if (!a->no[0] || ((a->n[0] < 512 || a->n[1] < 512) && !a->no[1])) a->pide = 1;
    if (a->pide != antes) mira(m);
    return s * (m->mcu.volumen + 1) * 14;                        /* el volumen lo lleva otro chip, al que se le habla por Egret */
}
/* ---------------------------------------------------------------- la disquetera nueva (SWIM2), sin disco. Los discos los lleva el controlador de SOMA */
uint32_t mlc_swim2(struct mac_maq *m, uint32_t r, int esc, uint8_t d)
{
    uint8_t *s = II->swim; r &= 7;                               /* 0 a 3, los parametros; 4, las fases; 5, ajustes; 6, el modo; 7, por que parametro va */
    if (esc) { if (r == 3) { s[s[7]] = d; s[7] = (uint8_t)((s[7] + 1) & 3); } else if (r == 4 || r == 5) s[r] = d; else if (r == 6) { s[6] = (uint8_t)((s[6] & ~d) | 0x40); s[7] = 0; } else if (r == 7) s[6] |= d; return 0; }
    if (r == 3) { uint32_t v = s[7] & 1 ? 0 : s[s[7]] & 0xF0u; s[7] = (uint8_t)((s[7] + 1) & 3); return v; }
    return r < 2 ? 0xFF : r == 2 ? 0 : r == 7 ? (s[6] & 0x10 ? 0xC8 : 0x08) : s[r];
}
/* ---------------------------------------------------------------- la memoria */
/* en el V8 la de la placa va detras de la anadida, y sus dos primeros megas se ven siempre en 800000h. Lo dice el registro 1: los bits 6 y 7, cuanta hay anadida; el 5, media placa */
static uint8_t *ram_v8(struct mac_maq *m, uint32_t a)
{
    static const uint32_t T[4] = { 0, 0x200000, 0x400000, 0x800000 }; uint32_t base = m->p->cpu == 20 ? 0x200000 : 0x400000, mas = m->ram_n - base, c = R(R_CONF), en = T[c >> 6 & 3];
    if (a >= 0x800000) return m->ram + (a - 0x800000);
    if ((c & 0xC0) != 0xC0 && a >= en && a - en < (c & 0x20 ? 0x200000u : base)) return m->ram + (a - en);
    return c & 0xC0 && a < mas ? m->ram + base + a : 0;
}
static uint8_t *rom(struct mac_maq *m, uint32_t a, int que) { if (m->cubre) { m->cubre = 0; mcpu_vacia(C); } return que == 1 ? 0 : (que == 2 || II->rom_v ? II->rom_e : (uint8_t *)(uintptr_t)m->rom) + (a & (m->rom_n - 1)); }
uint8_t *mlc_pagina(void *x, uint32_t f, int que)
{
    struct mac_maq *m = (struct mac_maq *)x;
    if (DE24) {
        f &= II->b24 ? 0xFFFFFF : 0x80FFFFFF; if (f >> 31) return 0;
        if (f < 0xA00000) return !m->cubre ? ram_v8(m, f) : que == 1 ? 0 : (uint8_t *)(uintptr_t)m->rom + (f & (m->rom_n - 1));
        if (f < 0xB00000) return rom(m, f, que);
        return f >= 0xF40000 && f < 0xFC0000 ? II->vram + (f - 0xF40000) : 0;
    }
    if (f < 0x40000000) return m->cubre ? que == 1 ? 0 : (uint8_t *)(uintptr_t)m->rom + (f & (m->rom_n - 1)) : f < m->ram_n ? m->ram + f : 0;
    if (f >> 28 == 4) return rom(m, f, que);
    return f >> 28 == 6 && (f & 0xFFFFF) < (LC == LC_SONORA ? 0xC0000u : MLC_VRAM) ? II->vram + (f & 0xFFFFF) : 0;
}
/* un byte de un aparato: o, dentro de su megabyte. -1: ahi no hay nada, y se lee un cero */
static int aparato(struct mac_maq *m, uint32_t o, int esc, uint8_t d)
{
    switch (o >> 13) {
    case 0x00: if (esc) mac_via_e(m, &m->v, o >> 9 & 15, d); else return (int)mac_via_l(m, &m->v, o >> 9 & 15); return 0;
    case 0x02: if (esc) mac_scc_e(m, o, d); else return (int)mac_scc_l(m, o); return 0;
    case 0x08: if (esc) mac_scsi_e(m, o, d); else return (int)mac_scsi_l(m, o); return 0;
    case 0x0A: if (esc) mlc_asc_e(m, o & 0x1FFF, d); else return (int)mlc_asc_l(m, o & 0x1FFF); return 0;
    case 0x0B: return LC == LC_SPICE || LC == LC_SONORA ? (int)mlc_swim2(m, o >> 9, esc, d) : (int)mac_iwm(m, o, esc, d);
    case 0x12: if (esc) dac_e(m, o & 3, d); else return (int)dac_l(m, o & 3); return 0;
    case 0x13: if (esc) rv_e(m, o & 0x1FFF, d); else return (int)rv_l(m, o); return 0;
    case 0x14: if (LC != LC_SONORA) return -1; if (esc) son_e(m, o & 7, d); else return (int)son_l(m, o & 7); return 0;
    default: return -1;
    }
}
static int suelto(uint32_t o) { uint32_t k = o >> 13; return k == 0x0A || k >= 0x12; }      /* sus registros van byte a byte; los demas dan lo mismo en todos */
static int llega(struct mac_maq *m, uint32_t f, uint32_t *o)     /* 0: un aparato, y o es donde; 1: un hueco que se lee a cero; 2: el numero de la placa; -1: fallo de bus */
{
    if (DE24) { f &= II->b24 ? 0xFFFFFF : 0x80FFFFFF; if (f >> 31 || (f >= 0xC00000 && f < 0xF00000)) return -1; if (f < 0xF00000 || f >= 0xF40000) return 1; *o = f & 0xFFFFF; return 0; }
    if (f >= 0x80000000) return -1;
    if (f >= 0x5FFFFFFC && f < 0x60000000) return 2;
    if (f >> 24 != 0x50) return 1;
    *o = f & 0xFFFFF; if ((*o & 0x3E000) == 0) *o &= 0x3FFFF; return 0;
}
int mlc_lee(void *x, uint32_t f, int n, uint32_t *v)
{
    struct mac_maq *m = (struct mac_maq *)x; uint32_t o = 0; int e = llega(m, f, &o); *v = 0;
    if (e == 2) *v = (LC == LC_VASP ? 0xA55A2015u : 0xA55A0001u) >> (8 * (4 - n - (int)(f & 3))) & (n == 4 ? ~0u : (1u << 8 * n) - 1);
    else if (!e && suelto(o)) for (int i = 0; i < n; i++) { int b = aparato(m, o + (uint32_t)i, 0, 0); *v = *v << 8 | (b < 0 ? 0u : (uint32_t)b); }
    else if (!e) { int b = aparato(m, o, 0, 0); if (b > 0) *v = n == 1 ? (uint32_t)b : n == 2 ? (uint32_t)b * 0x101u : (uint32_t)b * 0x1010101u; }
    mac_anota(m, C->pc0, f, e < 0 ? 0xDEADBEEF : *v, 0); return e < 0 ? -1 : 0;
}
int mlc_escribe(void *x, uint32_t f, int n, uint32_t v)
{
    struct mac_maq *m = (struct mac_maq *)x; uint32_t o = 0; int e = llega(m, f, &o); mac_anota(m, C->pc0, f, v, 1);
    if (e) return e < 0 ? -1 : 0;
    if (suelto(o)) for (int i = 0; i < n; i++) (void)aparato(m, o + (uint32_t)i, 1, (uint8_t)(v >> (8 * (n - 1 - i)))); else (void)aparato(m, o, 1, (uint8_t)(v >> (8 * (n - 1))));
    return 0;
}
/* ---------------------------------------------------------------- los discos: el controlador de SOMA se copia encima del de la ROM, en el mayor hueco entre dos de sus
 * entradas. Hasta que el sistema lo abre, el Mac lee la ROM de verdad, y su suma sale bien; despues lee la copia, porque el sistema mira que llamada le hacen */
void mlc_discos(struct mac_maq *m, const uint8_t *b, uint32_t n)
{
    uint32_t en[5], base = m->sony & (m->rom_n - 1), mejor = 0, sitio = 0; II->rom_v = 0; II->sony_b = 0; if (!m->sony) return;
    for (uint32_t i = 0; i < 5; i++) { uint32_t k = i, e = m->sony_e[i]; for (; k && en[k - 1] > e; k--) en[k] = en[k - 1]; en[k] = e; }
    for (uint32_t i = 0; i < 4; i++) if (en[i + 1] - en[i] > mejor) { mejor = en[i + 1] - en[i]; sitio = en[i]; }
    if (mejor < n + 12) sitio = en[4];                           /* no cabe entre ellas: detras de la ultima */
    sitio = (base + sitio + 11) & ~3u; if (sitio + n > m->rom_n) return;
    for (uint32_t i = 0; i < n; i++) II->rom_e[sitio + i] = b[i];
    II->sony_b = sitio;
}
int mlc_salta(struct mac_maq *m, uint32_t entrada) { if (!II->sony_b) return 0; if (!II->rom_v) { II->rom_v = 1; mcpu_vacia(C); } C->pc = (C->pc0 & ~(m->rom_n - 1)) | (II->sony_b + entrada * 4); return 1; }
/* ---------------------------------------------------------------- encender y andar */
uint32_t mlc_pa(const struct mac_maq *m) { if (LC >= LC_JR) return m40_pa(m);
    static const uint8_t P[6] = { 0, 0xD5, 0x93, 0x82, 0xD5, 0x80 }; return P[LC]; }      /* las ocho lineas que dicen a la ROM que placa es */
void mlc_reinicia(struct mac_maq *m)
{
    if (LC >= LC_JR) { m40_reinicia(m); return; }
    __builtin_memset(&II->v2, 0, sizeof II->v2); __builtin_memset(&II->a, 0, sizeof II->a); __builtin_memset(II->rbv, 0, sizeof II->rbv); __builtin_memset(II->swim, 0, sizeof II->swim); II->b24 = 0; II->rom_v = 0; II->d_i = II->d_dir = II->d_modo = 0;
    R(R_RANURAS) = 0x7F; R(R_CONF) = 0xC0; R(S_MODO) = 0x9F; R(S_MONITOR) = 8; II->swim[6] = 0x40; for (uint32_t i = 0; i < 256; i++) II->pal[i] = (255 - i) * 0x10101u; pantalla(m); mcpu_vacia(C);
}
int mlc_linea(struct mac_maq *m)
{
    if (LC >= LC_JR) return m40_linea(m);
    if (m->linea == m->h * MAC_LINEAS / (m->h + 28) && !(LC == LC_SONORA && (R(S_MODO) & 0x1F) == 0x1F)) { R(R_RANURAS) &= 0xBF; mira(m); } else if (!m->linea) { R(R_RANURAS) |= 0x40; mira(m); }      /* el aviso de la pantalla, mientras vuelve arriba */
    return mlc_muestra(m);
}
const uint8_t *mlc_video(const struct mac_maq *m, uint32_t *n) { if (LC >= LC_JR) return m40_video(m, n);
    *n = II->fila * m->h; return LC == LC_EAGLE ? m->ram + 0x1F9A80 : II->vram; }      /* el Classic II la lleva en los dos primeros megas de la placa */
void mlc_imagen(const struct mac_maq *m, uint32_t *px)
{
    if (LC >= LC_JR) { m40_imagen(m, px); return; }
    uint32_t n, k = II->modo, b = 1u << k, w = m->w; const uint8_t *v = mlc_video(m, &n);
    for (uint32_t y = 0; y < m->h; y++, v += II->fila) {
        if (II->negro) { for (uint32_t x = 0; x < w; x++) *px++ = 0; }
        else if (LC == LC_EAGLE) for (uint32_t x = 0; x < w; x++) *px++ = v[x >> 3] >> (7 - (x & 7)) & 1 ? 0 : 0xFFFFFF;
        else if (k == 4) for (uint32_t x = 0; x < w; x++) { uint32_t p = (uint32_t)v[x * 2] << 8 | v[x * 2 + 1], r = p >> 10 & 31, g = p >> 5 & 31, a = p & 31; *px++ = (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (a << 3 | a >> 2); }
        else if (k == 3) for (uint32_t x = 0; x < w; x++) *px++ = II->pal[v[x]];
        else for (uint32_t x = 0; x < w >> (3 - k); x++) for (uint32_t s = 0; s < 8; s += b) *px++ = II->pal[((uint32_t)v[x] << s & 0xFF & ~(0xFFu >> b)) | 0xFFu >> b];      /* con menos colores, el numero va en los bits altos y los demas valen uno */
    }
}
