/* SOMA_1226_MAC_IICX: los Macintosh II (mac_maq.h), empezando por el IIcx de 1989: 68030 a 15,67 MHz con su MMU y su 68882, 8 MB, dos VIA, el chip de sonido ASC, ADB como
 * el del SE y ranuras NuBus. En la 9 hay una tarjeta de video propia: su ROM de declaracion se hace aqui al encender, con el controlador de tests/asm/mac_ii_1226.s.
 * Las direcciones, de «Guide to the Macintosh Family Hardware»; la tarjeta, de «Designing Cards and Drivers for the Macintosh Family» e «Inside Macintosh V». */
#include "mac_maq.h"
#include "mac_ii_rom.h"
#define II (&m->ii)
#define C (&m->c30)
const uint16_t MAI_PANT[3][2] = { { 640, 480 }, { 832, 624 }, { 1024, 768 } };
#define RANURA ((uint32_t)m->p->ranura)                         /* la 9; en el SE/30, la E, que es la de su pantalla */
#define MODOS (m->p->mono ? 1 : 4)
#define DECL_A 0xFD000u                                         /* donde esta la ROM de la tarjeta, en su megabyte: 4 KB con el controlador de discos y 8 de declaracion */
#define DECL_N 8192u
enum { I_CA1 = 2, I_CB1 = 16 };
static void w16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void w32(uint8_t *p, uint32_t v) { w16(p, v >> 16); w16(p + 2, v); }

/* ---------------------------------------------------------------- la ROM de declaracion */
struct hoja { uint8_t *b; uint32_t n; };                        /* se escribe de arriba abajo; las listas apuntan a lo que ya esta escrito, con distancias desde cada entrada */
static uint32_t pon(struct hoja *h, const void *d, uint32_t n) { uint32_t a = h->n; for (uint32_t i = 0; i < n; i++) h->b[h->n++] = ((const uint8_t *)d)[i]; while (h->n & 3) h->b[h->n++] = 0; return a; }
static uint32_t texto(struct hoja *h, const char *s) { uint32_t n = 0; while (s[n]) n++; return pon(h, s, n + 1); }
static void ent(struct hoja *h, uint32_t id, uint32_t a) { w32(h->b + h->n, id << 24 | ((a - h->n) & 0xFFFFFF)); h->n += 4; }      /* una entrada que apunta a a */
static void dato(struct hoja *h, uint32_t id, uint32_t v) { w32(h->b + h->n, id << 24 | (v & 0xFFFFFF)); h->n += 4; }
static uint32_t bloque(struct hoja *h, const uint8_t *cab, uint32_t nc, const uint8_t *d, uint32_t n) { uint32_t a = h->n; w32(h->b + a, 4 + nc + n); h->n += 4; for (uint32_t i = 0; i < nc; i++) h->b[h->n++] = cab[i]; (void)pon(h, d, n); return a; }
static uint32_t fila_de(const struct mac_maq *m, int md) { return m->w << md >> 3; }
static void declara(struct mac_maq *m)
{
    uint8_t *b = II->decl + 4096; struct hoja h = { b, 0 }; for (uint32_t i = 0; i < MAI_DECL; i++) II->decl[i] = i < sizeof MAI_SONY ? MAI_SONY[i] : 0;
    static const uint8_t T_PLACA[8] = { 0, 1, 0, 0, 0, 0, 0, 0 }, T_VIDEO[8] = { 0, 3, 0, 1, 0, 1, 0x53, 0x41 }, CAB[8] = { 2, 2, 0, 0, 0, 0, 0, 4 }; uint8_t l[4];
    uint32_t placa = pon(&h, T_PLACA, 8), video = pon(&h, T_VIDEO, 8), n1 = texto(&h, "SOMA MAC"), n2 = texto(&h, "Display_Video_SOMA"), ini = bloque(&h, CAB, 8, MAI_INICIO, sizeof MAI_INICIO), drv = bloque(&h, 0, 0, MAI_VIDEO, sizeof MAI_VIDEO);
    w32(l, 0); uint32_t cero = pon(&h, l, 4); w32(l, MAI_VRAM); uint32_t largo = pon(&h, l, 4), md[4];
    for (int k = 0; k < MODOS; k++) {
        uint8_t v[46]; for (int i = 0; i < 46; i++) v[i] = 0;
        w32(v, 46); w16(v + 8, fila_de(m, k)); w16(v + 14, m->h); w16(v + 16, m->w); w32(v + 26, 0x480000); w32(v + 30, 0x480000); w16(v + 36, 1u << k); w16(v + 38, 1); w16(v + 40, 1u << k);      /* VPBlock */
        uint32_t p = pon(&h, v, 46); md[k] = h.n; ent(&h, 1, p); dato(&h, 3, 1); dato(&h, 4, 0); dato(&h, 0xFF, 0);
    }
    uint32_t dd = h.n; ent(&h, 1, drv); ent(&h, 2, drv); dato(&h, 0xFF, 0);      /* el mismo para 68000 y 68020 en adelante */
    uint32_t r1 = h.n; ent(&h, 1, placa); ent(&h, 2, n1); dato(&h, 32, 0x5341); ent(&h, 34, ini); dato(&h, 0xFF, 0);
    uint32_t r2 = h.n; ent(&h, 1, video); ent(&h, 2, n2); ent(&h, 4, dd); dato(&h, 8, 1); ent(&h, 10, cero); ent(&h, 11, largo); for (uint32_t k = 0; k < (uint32_t)MODOS; k++) ent(&h, 128 + k, md[k]);
    dato(&h, 0xFF, 0);
    uint32_t dir = DECL_N - 20 - 12; h.n = dir; ent(&h, 1, r1); ent(&h, 128, r2); dato(&h, 0xFF, 0);
    uint8_t *f = b + DECL_N - 20; w32(f, (uint32_t)-12 & 0xFFFFFF); w32(f + 4, DECL_N); w32(f + 8, 0); f[12] = 1; f[13] = 1; w32(f + 14, 0x5A932BC7); f[18] = 0; f[19] = 0x0F;      /* el bloque del final */
    uint32_t s = 0; for (uint32_t i = 0; i < DECL_N; i++) s = (s << 1 | s >> 31) + b[i]; w32(f + 8, s);
}
/* ---------------------------------------------------------------- la tarjeta: lo que pide su controlador */
static void gris(struct mac_maq *m)                             /* la pantalla, a puntos blancos y negros alternos */
{
    static const uint32_t G[4][2] = { { 0xAAAAAAAA, 0x55555555 }, { 0xCCCCCCCC, 0x33333333 }, { 0xF0F0F0F0, 0x0F0F0F0F }, { 0xFF00FF00, 0x00FF00FF } }; uint32_t f = fila_de(m, II->modo);
    for (uint32_t y = 0; y < m->h; y++) for (uint32_t x = 0; x < f; x += 4) w32(II->vram + y * f + x, G[II->modo][y & 1]);
}
static void paleta_gris(struct mac_maq *m) { uint32_t n = 1u << (1u << II->modo); for (uint32_t i = 0; i < 256; i++) { uint32_t v = 255 - (i % n) * 255 / (n - 1); II->pal[i] = v * 0x10101; } }
static void pagina_info(struct mac_maq *m, uint32_t p, int datos) { mac_e16(m, p, 128u + II->modo); if (datos) mac_e32(m, p + 2, 0); mac_e16(m, p + 6, 0); mac_e32(m, p + 8, mac_l32(m, m->ra[1] + 42)); }      /* VDPageInfo; la base, la de dCtlDevBase */
static int32_t control(struct mac_maq *m, uint32_t pb)
{
    uint32_t cs = mac_l16(m, pb + 26), p = mac_l32(m, pb + 28);
    switch (cs) {
    case 0: II->modo = 0; paleta_gris(m); gris(m); II->irq_on = 1; pagina_info(m, p, 1); return 0;
    case 1: return 0;
    case 2: { uint32_t k = mac_l16(m, p) - 128; if (k >= (uint32_t)MODOS || mac_l16(m, p + 6)) return -17; if (k != II->modo) { II->modo = (uint8_t)k; paleta_gris(m); gris(m); } mac_e32(m, p + 8, mac_l32(m, m->ra[1] + 42)); return 0; }
    case 3: case 8: {                                           /* la paleta: valor, rojo, verde y azul, de 16 bits cada uno */
        uint32_t t = mac_l32(m, p), i = mac_l16(m, p + 4), n = mac_l16(m, p + 6) + 1, tope = 1u << (1u << II->modo); if (!t || n > 256) return -17;
        for (uint32_t k = 0; k < n; k++, t += 8) { uint32_t q = i == 0xFFFF ? mac_l16(m, t) & 255 : i + k; if (q < tope) II->pal[q] = mac_l8(m, t + 2) << 16 | mac_l8(m, t + 4) << 8 | mac_l8(m, t + 6); }
        return 0; }
    case 4: return 0;                                           /* gamma: la pantalla de SOMA ya tiene la suya */
    case 5: gris(m); return 0;
    case 6: return 0;
    case 7: II->irq_on = !mac_l8(m, p); return 0;
    default: return -17;
    }
}
static int32_t estado(struct mac_maq *m, uint32_t pb)
{
    uint32_t cs = mac_l16(m, pb + 26), p = mac_l32(m, pb + 28);
    switch (cs) {
    case 2: pagina_info(m, p, 1); return 0;
    case 3: { uint32_t t = mac_l32(m, p), i = mac_l16(m, p + 4), n = mac_l16(m, p + 6) + 1; if (!t || n > 256) return -18; for (uint32_t k = 0; k < n; k++, t += 8) { uint32_t q = i == 0xFFFF ? mac_l16(m, t) & 255 : (i + k) & 255, c = II->pal[q]; if (i != 0xFFFF) mac_e16(m, t, q); mac_e16(m, t + 2, (c >> 16) * 257); mac_e16(m, t + 4, (c >> 8 & 255) * 257); mac_e16(m, t + 6, (c & 255) * 257); } return 0; }
    case 4: mac_e16(m, p + 6, 1); return 0;
    case 5: mac_e32(m, p + 8, mac_l32(m, m->ra[1] + 42)); return 0;
    case 6: mac_e8(m, p, 0); return 0;
    case 7: mac_e8(m, p, !II->irq_on); return 0;
    default: return -18;
    }
}
/* SOMA_1242_MAC_IICI: el RBV hace en el IIci lo del segundo VIA, con otros registros. Los avisos llevan los mismos bits (el 1, las ranuras; el 4, el sonido), asi que se
 * guardan en ifr e ier del VIA. El de las ranuras no espera a un flanco: dura lo que dure la ranura. Su salida de video se deja sin monitor: la pantalla va en la tarjeta */
enum { RB_DATO = 0, RB_RANURAS = 2, RB_IFR = 3, RB_MON = 0x10, RB_RANURAS_ON = 0x12, RB_IER = 0x13 };
static void rbv_mira(struct mac_maq *m) { if (II->irq && II->rbv[RB_RANURAS_ON] >> (RANURA - 9) & 1) II->v2.ifr |= I_CA1; else II->v2.ifr &= (uint8_t)~I_CA1; mac_via2_pide(m, 0); }
static uint32_t rbv_l(struct mac_maq *m, uint32_t r)
{
    const struct mac_via *v = &II->v2;
    switch (r) {
    case RB_RANURAS: return 0x7Fu & ~(II->irq ? 1u << (RANURA - 9) : 0u);
    case RB_IFR: return v->ifr | (v->ifr & v->ier & 0x7F ? 0x80u : 0u); case RB_IER: return v->ier;
    case RB_MON: return (II->rbv[r] & 0xC7u) | 0x38u;               /* 7: no hay monitor enchufado */
    default: return II->rbv[r];
    }
}
static void rbv_e(struct mac_maq *m, uint32_t r, uint8_t d)
{
    struct mac_via *v = &II->v2; uint8_t *q = r == RB_IER ? &v->ier : &II->rbv[r];
    switch (r) {
    case RB_RANURAS: return;
    case RB_IFR: v->ifr &= (uint8_t)~(d & 0x7F); break;
    case RB_IER: case RB_RANURAS_ON: if (d & 0x80) *q |= d & 0x7F; else *q &= (uint8_t)~d; break;
    default: *q = d; if (r == RB_DATO && !(d & 4)) II->apagado = 1; return;
    }
    rbv_mira(m);
}
static void ranura(struct mac_maq *m, int si) { II->irq = (uint8_t)si; if (m->p->rbv) rbv_mira(m); else if (si) mac_via2_pide(m, I_CA1); }
static int gancho(void *x, uint16_t n)
{
    struct mac_maq *m = (struct mac_maq *)x; uint32_t *d = m->rd, *a = m->ra;
    if (m->sony) { uint32_t o = C->pc0 & (m->rom_n - 1); for (uint32_t i = 0; i < 5; i++) if (o == (m->sony & (m->rom_n - 1)) + m->sony_e[i]) { if (m->p->lc) return mlc_salta(m, i); C->pc = (II->b24 || (C->tc >> 31 && (C->tc >> 16 & 15) == 8) ? RANURA << 20 : 0xF0000000u | RANURA << 24) + DECL_A + i * 4; return 1; } }
    if (n >= 1 && n <= 5) { mad_hook(m, n); if (m->espera) C->queda = 0; return 1; }
    switch (n) {
    case 0x11: II->irq_on = 1; return 1;
    case 0x12: ranura(m, 0); d[0] = RANURA; return 1;
    case 0x13: d[0] = (uint32_t)control(m, a[0]); return 1;
    case 0x14: d[0] = (uint32_t)estado(m, a[0]); return 1;
    case 0x15: II->irq_on = 0; ranura(m, 0); return 1;
    case 0x16: II->modo = 0; II->irq_on = 0; paleta_gris(m); gris(m); return 1;
    default: return 0;
    }
}
/* ---------------------------------------------------------------- el sonido: el ASC. Dos colas de 1 KB (una por oreja) o cuatro voces de ondas de 512 muestras */
enum { A_VER = 0, A_MODO, A_CTRL, A_COLA, A_EST, A_ONDAS, A_VOL, A_RELOJ };
static void asc_avisa(struct mac_maq *m, uint32_t b) { II->a.r[A_EST] |= (uint8_t)b; mac_via2_pide(m, I_CB1); }
static uint32_t asc_l(struct mac_maq *m, uint32_t o)
{
    struct mac_asc *a = &II->a; o &= 0xFFF; if (o < 0x800) return a->f[o]; o -= 0x800; if (o >= sizeof a->r) return 0;
    if (o == A_EST) { uint8_t v = a->r[A_EST]; a->r[A_EST] = 0; return v; }
    return o == A_VER ? 0 : a->r[o];
}
static void asc_e(struct mac_maq *m, uint32_t o, uint8_t d)
{
    struct mac_asc *a = &II->a; o &= 0xFFF;
    if (o < 0x800) { int k = o >> 10 & 1; if (a->r[A_MODO] != 1) { a->f[o] = d; return; } if (a->n[k] < 1024) { a->f[k * 1024 + ((a->lee[k] + a->n[k]) & 1023)] = d; if (++a->n[k] == 1024) a->r[A_EST] |= (uint8_t)(2 << (2 * k)); if (a->n[k] >= 512) a->r[A_EST] &= (uint8_t)~(1 << (2 * k)); } return; }
    o -= 0x800; if (o >= sizeof a->r || o == A_VER) return;
    if (o == A_MODO) { d &= 3; if (d != a->r[A_MODO]) { a->n[0] = a->n[1] = a->lee[0] = a->lee[1] = 0; a->r[A_EST] = 0; } }
    if (o == A_COLA && d & 0x80) { a->n[0] = a->n[1] = a->lee[0] = a->lee[1] = 0; }
    if (o == A_EST) return;
    a->r[o] = d; if (o >= 0x10 && o < 0x30) { uint32_t c = (o - 0x10) >> 3; if (((o - 0x10) & 7) < 4) a->fase[c] = (uint32_t)a->r[0x10 + c * 8] << 24 | (uint32_t)a->r[0x11 + c * 8] << 16 | (uint32_t)a->r[0x12 + c * 8] << 8 | a->r[0x13 + c * 8]; }
}
static int asc_muestra(struct mac_maq *m)
{
    struct mac_asc *a = &II->a; int s = 0, v = a->r[A_VOL] >> 5;
    if (a->r[A_MODO] == 1) for (uint32_t k = 0; k < 2; k++) {
        if (a->n[k]) { s += (int)a->f[k * 1024 + a->lee[k]] - 128; a->lee[k] = (uint16_t)((a->lee[k] + 1) & 1023); a->n[k]--; if (a->n[k] == 511) asc_avisa(m, 1u << (2 * k)); else if (!a->n[k]) asc_avisa(m, 2u << (2 * k)); }
    } else if (a->r[A_MODO] == 2) for (uint32_t k = 0; k < 4; k++) {
        const uint8_t *i = a->r + 0x14 + k * 8; a->fase[k] = (a->fase[k] + ((uint32_t)i[0] << 24 | (uint32_t)i[1] << 16 | (uint32_t)i[2] << 8 | i[3])) & 0xFFFFFF; s += ((int)a->f[k * 512 + (a->fase[k] >> 15 & 511)] - 128) / 2;
    }
    return s * (v + 1) * 14;
}
/* ---------------------------------------------------------------- las lineas del segundo VIA */
uint8_t mai_pa(struct mac_maq *m) { const struct mac_via *v = &II->v2; uint8_t e = 0xFF; if (II->irq) e &= (uint8_t)~(1u << (RANURA - 9)); return (uint8_t)((v->ora & v->ddra) | (e & ~v->ddra)); }
uint8_t mai_pb(struct mac_maq *m) { const struct mac_via *v = &II->v2; return (uint8_t)((v->orb & v->ddrb) | ((m->p->id & 2 ? 0xBF : 0xB7) & ~v->ddrb)); }      /* PB3, con PA6 del primero, dice que modelo es */
/* SOMA_1241_MAC_MAS: el Macintosh II no tiene MMU: un chip de la placa convierte las direcciones de 24 bits, y se le dice con PB3 (a cero, 24 bits) */
static uint32_t amu(const struct mac_maq *m, uint32_t f)
{
    if (!II->b24) return f;
    f &= 0xFFFFFF; uint32_t k = f >> 20; return k < 8 ? f : k == 8 ? 0x40800000u | (f & 0xFFFFF) : k == 15 ? 0x50F00000u | (f & 0xFFFFF) : 0xF0000000u | k << 24 | f;
}
void mai_via2(struct mac_maq *m)
{
    const struct mac_via *v = &II->v2; if ((v->ddrb & 4) && !(v->orb & 4) && !m->p->mono) II->apagado = 1;      /* el SE/30 se apaga con su interruptor */
    int b = m->p->cpu == 20 && (v->ddrb & 8) && !(v->orb & 8); if (b != II->b24) { II->b24 = (uint8_t)b; mcpu_vacia(C); }
}      /* PB2 corta la corriente: es lo que hace «Apagar» */

/* ---------------------------------------------------------------- la memoria */
static void descubre(struct mac_maq *m) { if (m->cubre) { m->cubre = 0; mcpu_vacia(C); } }
static uint8_t *pagina(void *x, uint32_t f, int que)
{
    struct mac_maq *m = (struct mac_maq *)x; f = amu(m, f); if (f >> 28 == RANURA) return f < (RANURA << 28) + MAI_VRAM ? II->vram + (f & 0xFFFFF) : 0;
    switch (f >> 28) {
    case 0: case 1: case 2: case 3: if (m->cubre) return que == 1 ? 0 : (uint8_t *)(uintptr_t)m->rom + (f & (m->rom_n - 1));
        if (m->p->rbv) return f >> 27 ? 0 : m->ram + (f >> 26 ? m->ram_n / 2 : 0) + (f & (m->ram_n / 2 - 1));      /* dos bancos iguales: el segundo, en los 64 MB */
        return m->ram + (f & (m->ram_n - 1));
    case 4: if (m->cubre) descubre(m); return que == 1 ? 0 : que == 2 ? II->rom_e + (f & (m->rom_n - 1)) : (uint8_t *)(uintptr_t)m->rom + (f & (m->rom_n - 1));
    case 0xF: if ((f >> 24 & 15) != RANURA) return 0; f &= 0xFFFFF; if (f < MAI_VRAM) return II->vram + f; return f >= DECL_A && que != 1 ? II->decl + (f - DECL_A) : 0;
    default: return 0;
    }
}
static int es8(uint32_t o) { return (o >= 0x14000 && o < 0x16000); }      /* el sonido, byte a byte seguidos; los demas chips dan lo mismo en todos */
static int lee_(void *x, uint32_t f, int n, uint32_t *v)
{
    struct mac_maq *m = (struct mac_maq *)x; uint32_t o = f & 0x1FFFF, b = 0xFF; if (f >> 28 == 5 && f >> 24 != 0x50) return -1;      /* los aparatos solo estan en 50xxxxxxh, cada 128 KB */
    if (f >> 28 != 5) return f >> 28 < 5 || (f >> 24) == 0xF0 + RANURA ? 0 : -1;
    if (m->p->rbv && (f & 0x3FFFF) >> 13 > 11) {
        uint32_t q = (f & 0x3FFFF) >> 13; if (q != 18 && q != 19) return -1;
        *v = 0; for (int i = 0; i < n; i++) *v = *v << 8 | (q == 19 ? rbv_l(m, (f + (uint32_t)i) & 31) : 0); return 0;
    }
    if (es8(o)) { *v = 0; for (int i = 0; i < n; i++) *v = *v << 8 | asc_l(m, o + (uint32_t)i); return 0; }
    switch (o >> 13) {
    case 0: b = mac_via_l(m, &m->v, o >> 9 & 15); break; case 1: if (m->p->rbv) return -1;
            b = mac_via_l(m, &II->v2, o >> 9 & 15); break; case 2: b = mac_scc_l(m, o); break;
    case 8: b = mac_scsi_l(m, o); break; case 11: b = mac_iwm(m, o, 0, 0); break; default: return -1;
    }
    *v = n == 1 ? b : n == 2 ? b * 0x101 : b * 0x1010101; return 0;
}
static int lee(void *x, uint32_t f, int n, uint32_t *v) { struct mac_maq *m = (struct mac_maq *)x; f = amu(m, f); int e = lee_(x, f, n, v); mac_anota(m, C->pc0, f, e ? 0xDEADBEEF : *v, 0); return e; }      /* DEADBEEF en el informe: no hay nada ahi */
static int escr(void *x, uint32_t f, int n, uint32_t v)
{
    struct mac_maq *m = (struct mac_maq *)x; f = amu(m, f); mac_anota(m, C->pc0, f, v, 1); uint32_t o = f & 0x1FFFF; if (f >> 28 == 4) { descubre(m); return 0; }
    if (f >> 28 == 5 && f >> 24 != 0x50) return -1;
    if (f >> 28 != 5) return f >> 28 < 5 || (f >> 24) == 0xF0 + RANURA ? 0 : -1;
    if (m->p->rbv && (f & 0x3FFFF) >> 13 > 11) {
        uint32_t q = (f & 0x3FFFF) >> 13; if (q != 18 && q != 19) return -1;
        if (q == 19) for (int i = 0; i < n; i++) rbv_e(m, (f + (uint32_t)i) & 31, (uint8_t)(v >> (8 * (n - 1 - i))));
        return 0;
    }
    if (es8(o)) { for (int i = 0; i < n; i++) asc_e(m, o + (uint32_t)i, (uint8_t)(v >> (8 * (n - 1 - i)))); return 0; }
    uint8_t b = (uint8_t)(v >> (8 * (n - 1)));
    switch (o >> 13) {
    case 0: mac_via_e(m, &m->v, o >> 9 & 15, b); break; case 1: if (m->p->rbv) return -1;
            mac_via_e(m, &II->v2, o >> 9 & 15, b); break; case 2: mac_scc_e(m, o, b); break;
    case 8: mac_scsi_e(m, o, b); break; case 11: (void)mac_iwm(m, o, 1, b); break; default: return -1;
    }
    return 0;
}
static void reset_ext(void *x) { mac_aparatos((struct mac_maq *)x); }

/* ---------------------------------------------------------------- encender y andar */
void mac_monitor(struct mac_maq *m, uint32_t cual) { II->pant = cual < 3 ? cual : 0; }
/* la ROM que se ejecuta es una copia con las cinco entradas de su controlador de discos cambiadas por un 4AFB, que lleva al nuestro. La que se lee es la de verdad: la suma
 * sigue bien. El nuestro esta en la ROM de la tarjeta, que se ve igual en 24 y en 32 bits: tiene que poder leerse, porque el sistema mira que llamada es la que se le hace */
static void parchea(struct mac_maq *m)
{
    for (uint32_t i = 0; i < m->rom_n; i++) II->rom_e[i] = m->rom[i];
    if (m->sony) for (uint32_t i = 0; i < 5; i++) w16(II->rom_e + (m->sony & 0xFFFFF) + m->sony_e[i], 0x4AFB);
}
void mai_enciende(struct mac_maq *m)
{
    uint8_t *q = m->ram + m->ram_n; II->vram = q; II->decl = q + MLC_VRAM; II->rom_e = II->decl + MAI_DECL; if (m->p->mono) { m->w = MAC_W; m->h = MAC_H; } else { m->w = MAI_PANT[II->pant][0]; m->h = MAI_PANT[II->pant][1]; }
    __builtin_memset(C, 0, sizeof *C); C->modelo = m->p->cpu; C->con_fpu = !(m->p->cpu == 40 && m->p->id & 4); C->ctx = m; C->pagina = pagina; C->lee = lee; C->esc = escr; C->reset_ext = reset_ext; C->gancho = gancho; __builtin_memset(II->vram, 0, MLC_VRAM); parchea(m);
    if (m->p->lc) { if (m->p->lc < LC_JR) { C->pagina = mlc_pagina; C->lee = mlc_lee; C->esc = mlc_escribe; } else { C->pagina = m40_pagina; C->lee = m40_lee; C->esc = m40_escribe; } mlc_discos(m, MAI_SONY, sizeof MAI_SONY); } else declara(m);      /* SOMA_1244_MAC_LC: la pantalla va en la placa */
}
void mai_aparatos(struct mac_maq *m) { if (m->p->lc) { mlc_reinicia(m); return; }
    __builtin_memset(&II->v2, 0, sizeof II->v2); __builtin_memset(&II->a, 0, sizeof II->a); II->irq = II->irq_on = 0; __builtin_memset(II->rbv, 0, sizeof II->rbv); II->rbv[RB_DATO] = 0xFF; if (II->b24) { II->b24 = 0; mcpu_vacia(C); } }
void mai_reinicia(struct mac_maq *m) { II->apagado = 0; m->cubre = 1; if (!m->p->lc) { II->modo = 0; paleta_gris(m); }
     mcpu_reinicia(C); }
int mai_linea(struct mac_maq *m) { if (m->p->lc) return mlc_linea(m); if (m->linea == MAC_H && II->irq_on) ranura(m, 1); return asc_muestra(m); }
void mai_imagen(const struct mac_maq *m, uint32_t *px)
{
    if (m->p->lc) { mlc_imagen(m, px); return; }
    uint32_t md = II->modo, bpp = 1u << md, f = fila_de(m, (int)md), mask = (1u << bpp) - 1;
    for (uint32_t y = 0; y < m->h; y++) { const uint8_t *p = II->vram + y * f; if (md == 3) { for (uint32_t x = 0; x < m->w; x++) *px++ = II->pal[p[x]]; continue; } for (uint32_t x = 0; x < f; x++) for (int s = 8 - (int)bpp; s >= 0; s -= (int)bpp) *px++ = II->pal[p[x] >> s & mask]; }
}
static uint32_t sale(char *o, uint32_t cap, uint32_t n, const char *s) { while (*s && n + 1 < cap) o[n++] = *s++; o[n] = 0; return n; }
static uint32_t sx(char *o, uint32_t cap, uint32_t n, const char *s, uint32_t v, int d) { char t[12]; n = sale(o, cap, n, s); for (int i = 0; i < d; i++) t[i] = "0123456789ABCDEF"[v >> (4 * (d - 1 - i)) & 15]; t[d] = 0; return sale(o, cap, n, t); }
uint32_t mai_informe(const struct mac_maq *cm, char *o, uint32_t cap)
{
    struct mac_maq *m = (struct mac_maq *)(uintptr_t)cm; const struct mcpu *c = C; uint32_t n = sale(o, cap, 0, m->p->largo);
    n = sx(o, cap, n, "  ROM ", (uint32_t)m->rom[0] << 24 | (uint32_t)m->rom[1] << 16 | (uint32_t)m->rom[2] << 8 | m->rom[3], 8); n = sx(o, cap, n, "\nPC ", c->pc, 8); n = sx(o, cap, n, " SR ", mcpu_sr(c), 4); n = sx(o, cap, n, " ultima ", c->ir, 4); n = sale(o, cap, n, c->doble_fallo ? " PARADO POR DOS FALLOS" : c->parado ? " en espera" : ""); n = sale(o, cap, n, m->cubre ? " ROM en el cero" : "");
    for (int i = 0; i < 8; i++) n = sx(o, cap, n, i ? " " : "\nD ", c->r[i], 8);
    for (int i = 0; i < 8; i++) n = sx(o, cap, n, i ? " " : "\nA ", c->r[8 + i], 8);
    n = sale(o, cap, n, "\nPila"); for (uint32_t i = 0; i < 12; i++) n = sx(o, cap, n, " ", mac_l16(m, c->r[15] + i * 2), 4);
    n = sale(o, cap, n, "\nCodigo"); for (uint32_t i = 0; i < 8; i++) n = sx(o, cap, n, i == 4 ? " >" : " ", mac_l16(m, c->pc - 8 + i * 2), 4);
    n = sx(o, cap, n, "\nMMU ", c->tc, 8); n = sx(o, cap, n, " VBR ", c->vbr, 8); n = sx(o, cap, n, " CACR ", c->cacr, 4); n = sale(o, cap, n, " Excepciones"); for (uint32_t i = 2; i < 64; i++) if (c->cuenta_exc[i] && i != 10) { n = sx(o, cap, n, " ", i, 2); n = sx(o, cap, n, ":", c->cuenta_exc[i], 4); }
    for (int k = 0; k < 2; k++) { const struct mac_via *v = k ? &II->v2 : &m->v; n = sx(o, cap, n, k ? "\nVIA2 A " : "\nVIA1 A ", v->ora, 2); n = sx(o, cap, n, "/", v->ddra, 2); n = sx(o, cap, n, " B ", v->orb, 2); n = sx(o, cap, n, "/", v->ddrb, 2); n = sx(o, cap, n, " ACR ", v->acr, 2); n = sx(o, cap, n, " PCR ", v->pcr, 2); n = sx(o, cap, n, " IFR ", v->ifr, 2); n = sx(o, cap, n, " IER ", v->ier, 2); }
    if (m->p->cpu == 40) {                                       /* SOMA_1249_MAC_QUADRA */
        const struct mac_q4 *q = &m->q4; n = sx(o, cap, n, "\nMMU40 ", c->tc4, 4); n = sx(o, cap, n, " URP ", c->urp, 8); n = sx(o, cap, n, " SRP ", c->srp4, 8); n = sx(o, cap, n, " ITT ", c->itt[0], 8); n = sx(o, cap, n, " ", c->itt[1], 8); n = sx(o, cap, n, " DTT ", c->dtt[0], 8); n = sx(o, cap, n, " ", c->dtt[1], 8);
        n = sale(o, cap, n, "\nPantalla"); for (uint32_t i = 0; i < 8; i++) n = sx(o, cap, n, " ", m->p->lc == LC_F108 ? q->reg[i] : q->da[i], 3); n = sale(o, cap, n, " /"); for (uint32_t i = 0; i < 26; i++) if (i < 2 || i > 15) n = sx(o, cap, n, " ", q->sw[i], 3); n = sx(o, cap, n, " DAC ", q->pb, 2); n = sx(o, cap, n, " ", q->pb1, 2); n = sx(o, cap, n, " fila ", II->fila, 4); n = sx(o, cap, n, " base ", q->ini, 6); n = sx(o, cap, n, "  SCSI orden ", q->s.r[3], 2);
    }
    if (m->p->lc) {                                              /* SOMA_1244_MAC_LC: los registros de su chip y lo ultimo que se ha hablado con Egret (> el Mac, < el) */
        const struct mac_mcu *e = &m->mcu; n = sale(o, cap, n, "\nPlaca"); for (uint32_t i = 0; i < 32; i++) if (i < 4 || i == 16 || i == 18 || i > 23) n = sx(o, cap, n, " ", II->rbv[i], 2);
        n = sx(o, cap, n, "\nEgret ", e->est, 1); n = sx(o, cap, n, " hilos ", (uint32_t)e->pide << 8 | (uint32_t)e->ses << 4 | e->llena, 3); n = sx(o, cap, n, " mira ", e->mira, 1); n = sx(o, cap, n, " segundo ", e->segundo, 1); n = sx(o, cap, n, " discos ", II->sony_b, 5);
        for (uint32_t k = 0; k < 16; k++) { const struct mac_mcu_dice *d = &e->dice[(e->i_dice + k) & 15]; if (!d->va) continue; n = sale(o, cap, n, d->sale ? "\n  <" : "\n  >"); for (uint32_t i = 0; i < d->n && i < 8; i++) n = sx(o, cap, n, " ", d->b[i], 2); if (d->n > 8) n = sx(o, cap, n, " ... ", d->n, 2); }
    }
    if (m->p->rbv) { n = sale(o, cap, n, "\nRBV"); for (uint32_t i = 0; i < 20; i++) if (i < 4 || i > 15) n = sx(o, cap, n, " ", rbv_l(m, i), 2); }
    n = sx(o, cap, n, "\nVideo: modo ", II->modo, 1); n = sale(o, cap, n, II->irq_on ? " con aviso" : " sin aviso"); n = sx(o, cap, n, "  Sonido: modo ", II->a.r[A_MODO], 1); n = sx(o, cap, n, " volumen ", II->a.r[A_VOL], 2);
    n = sx(o, cap, n, "\nDiscos: controlador ", m->sony, 8); n = sx(o, cap, n, " unidades ", m->vars, 8); n = sx(o, cap, n, " ultima orden ", m->a_ult, 4); n = sx(o, cap, n, " hechas ", m->lineas_a, 6);
    if (!m->cubre) { n = sx(o, cap, n, "\nError ", mac_l16(m, 0xAF0), 4); n = sx(o, cap, n, " Ticks ", mac_l32(m, 0x16A), 8); n = sx(o, cap, n, " sistema ", mac_l16(m, 0x15A), 4); }
    n = sx(o, cap, n, "\nADB ", m->adb.est, 1); n = sx(o, cap, n, " orden ", m->adb.cmd, 2); n = sx(o, cap, n, "  Cuadros ", m->cuadros, 8); return sale(o, cap, n, "\n");
}
