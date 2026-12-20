/* SOMA_712_LYNX: ver lynx.h */
#include "lynx.h"

#define RELOJ 16000000
#define CICLO 5                    /* relojes de 16 MHz por ciclo de la CPU (con la espera de la RAM) */
#define POR_CUADRO (RELOJ / 60)
static void cp(void *d, const void *o, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)o; while (n--) *a++ = *b++; }
static void cero(void *d, uint32_t n) { uint8_t *a = (uint8_t *)d; while (n--) *a++ = 0; }

/* ---------------------------------------------------------------- el descifrado del primer cargador (RSA con exponente 3) */
#define NB 51
static const uint8_t CLAVE[NB] = {                      /* el modulo publico del Lynx (el que lleva su ROM de arranque) */
    0x35, 0xB5, 0xA3, 0x94, 0x28, 0x06, 0xD8, 0xA2, 0x26, 0x95, 0xD7, 0x71, 0xB2, 0x3C, 0xFD, 0x56, 0x1C, 0x4A, 0x19, 0xB6,
    0xA3, 0xB0, 0x26, 0x00, 0x36, 0x5A, 0x30, 0x6E, 0x3C, 0x4D, 0x63, 0x38, 0x1B, 0xD4, 0x1C, 0x13, 0x64, 0x89, 0x36, 0x4C,
    0xF2, 0xBA, 0x2A, 0x58, 0xF4, 0xFE, 0xE1, 0xFD, 0xAC, 0x7E, 0x79 };
/* numeros de 52 bytes, el mas significativo primero (uno de sobra para el acarreo) */
static int mayor_igual(const uint8_t *a, const uint8_t *n)
{
    if (a[0]) return 1;
    for (int i = 0; i < NB; i++) { if (a[i + 1] != n[i]) return a[i + 1] > n[i]; }
    return 1;
}
static void resta(uint8_t *a, const uint8_t *n)
{
    int b = 0;
    for (int i = NB; i >= 0; i--) { int x = a[i] - (i ? n[i - 1] : 0) - b; b = x < 0; a[i] = (uint8_t)x; }
}
static void suma(uint8_t *a, const uint8_t *x)
{
    int k = 0;
    for (int i = NB; i >= 0; i--) { int s = a[i] + x[i] + k; k = s > 255; a[i] = (uint8_t)s; }
}
static void reduce(uint8_t *a) { while (mayor_igual(a, CLAVE)) resta(a, CLAVE); }
static void mulmod(uint8_t *r, const uint8_t *x, const uint8_t *y)     /* r = x * y mod N (x, y ya reducidos) */
{
    uint8_t t[NB + 1]; cero(t, sizeof t);
    for (int i = 1; i <= NB; i++)
        for (int b = 7; b >= 0; b--) {
            suma(t, t); reduce(t);
            if (y[i] >> b & 1) { suma(t, x); reduce(t); }
        }
    cp(r, t, sizeof t);
}
void lynx_descifra(const uint8_t *cifrado, uint8_t *claro, int bloques)
{
    uint8_t acc = 0;
    for (int k = 0; k < bloques; k++) {
        uint8_t b[NB + 1], c2[NB + 1], c3[NB + 1];
        b[0] = 0;
        for (int i = 0; i < NB; i++) b[NB - i] = cifrado[k * NB + i];       /* el bloque va al reves */
        reduce(b);
        mulmod(c2, b, b); mulmod(c3, c2, b);
        for (int i = NB - 1; i > 0; i--) { acc = (uint8_t)(acc + c3[i + 1]); *claro++ = acc; }
    }
}

/* ---------------------------------------------------------------- el cartucho */
static uint8_t cart_lee(struct lynx *l, int banco)
{
    uint32_t blq = banco ? l->blq1 : l->blq0;
    uint8_t v = 0xFF;
    if (blq) {
        uint32_t base = banco ? l->blq0 * 256 : 0;
        uint32_t a = base + (uint32_t)l->desp * blq + (l->contador & (blq - 1));
        if (a < l->cart_tam && (banco || a < l->blq0 * 256)) { v = l->cart[a]; if (l->deco_cart) l->deco_cart(l->deco_ctx, a); }   /* SOMA_789 */
    }
    if (!l->estrobo) l->contador = (uint16_t)((l->contador + 1) & 0x7FF);
    return v;
}
static void estrobo(struct lynx *l, int s)
{
    if (s) l->contador = 0;
    if (s && !l->estrobo) l->desp = (uint8_t)(l->desp << 1 | (l->dato_dir ? 1 : 0));
    l->estrobo = s;
}

/* ---------------------------------------------------------------- temporizadores (0-7) y canales de sonido (8-11) */
static const int8_t SIG[12] = { 2, 3, 4, 5, -1, 7, -1, 8, 9, 10, 11, -1 };
static uint8_t *u_ctl(struct lynx *l, int k) { return k < 8 ? &l->tim[k].ctla : &l->aud[k - 8].ctl; }
static uint8_t *u_cnt(struct lynx *l, int k) { return k < 8 ? &l->tim[k].cnt : &l->aud[k - 8].cnt; }
static uint8_t u_bkup(struct lynx *l, int k) { return k < 8 ? l->tim[k].bkup : l->aud[k - 8].bkup; }
static uint8_t *u_est(struct lynx *l, int k) { return k < 8 ? &l->tim[k].ctlb : &l->aud[k - 8].otro; }
static int64_t *u_ult(struct lynx *l, int k) { return k < 8 ? &l->tim[k].ult : &l->aud[k - 8].ult; }
static int u_vivo(struct lynx *l, int k) { uint8_t c = *u_ctl(l, k); return (c & 8) && ((c & 0x10) || !(*u_est(l, k) & 8)); }

static void pinta_fila(struct lynx *l)
{
    if (!l->destino || l->fila >= LYNX_ALTO) { l->dma_dir = (uint16_t)((l->dispctl & 2) ? l->dma_dir - 80 : l->dma_dir + 80); l->fila++; return; }
    uint32_t *o = l->destino + l->fila * LYNX_ANCHO;
    if (l->dispctl & 2) {
        for (int i = 0; i < 80; i++) { uint8_t b = l->ram[l->dma_dir]; l->dma_dir--; o[i * 2] = l->rgb[b & 15]; o[i * 2 + 1] = l->rgb[b >> 4]; }
    } else {
        for (int i = 0; i < 80; i++) { uint8_t b = l->ram[l->dma_dir]; l->dma_dir++; o[i * 2] = l->rgb[b >> 4]; o[i * 2 + 1] = l->rgb[b & 15]; }
    }
    l->fila++;
}
static void hbl(struct lynx *l)
{
    if (!(l->dispctl & 1)) { if (l->linea) l->linea--; return; }
    if (l->linea == l->tim[2].bkup - 3) {
        l->dma_dir = (uint16_t)((l->dispadr & 0xFFFC) + ((l->dispctl & 2) ? 3 : 0));
        l->lineas_dma = LYNX_ALTO; l->fila = 0;
    }
    if (l->linea) l->linea--;
    if (l->lineas_dma) { l->lineas_dma--; pinta_fila(l); }
}
static void vbl(struct lynx *l)
{
    l->lineas_dma = 0;
    l->linea = l->tim[2].bkup;
    l->cuadros++;
}
static uint16_t lfsr_sig(struct lynx_aud *a)
{
    uint16_t r = (uint16_t)(a->lfsr | (a->otro >> 4) << 8);
    static const uint8_t TOMA[9] = { 7, 0, 1, 2, 3, 4, 5, 10, 11 };
    unsigned sw = (unsigned)((a->ctl >> 7) & 1) | (unsigned)a->fb << 1, x = 0;
    for (int i = 0; i < 9; i++) if (sw >> i & 1) x ^= (r >> TOMA[i]) & 1;
    r = (uint16_t)(((r << 1) & 0xFFE) | (x ? 0 : 1));
    a->lfsr = (uint8_t)r; a->otro = (uint8_t)((a->otro & 0x0F) | (r >> 8) << 4);
    return r;
}
static void desborde(struct lynx *l, int k);
static void baja_uno(struct lynx *l, int k)
{
    uint8_t *c = u_cnt(l, k);
    if (*c) (*c)--; else desborde(l, k);
}
static void desborde(struct lynx *l, int k)
{
    uint8_t *ctl = u_ctl(l, k), *est = u_est(l, k), *cnt = u_cnt(l, k);
    if (*ctl & 0x10) *cnt = u_bkup(l, k);
    else { *cnt = 0; *est |= 8; }
    if (k < 8) {
        if (*ctl & 0x80) l->intst |= (uint8_t)(1u << k);
        if (k == 0) hbl(l);
        else if (k == 2) vbl(l);
    } else {
        struct lynx_aud *a = &l->aud[k - 8];
        if (a->bkup || (a->ctl & 7) == 7) lfsr_sig(a);
        int8_t v = (int8_t)a->vol, s = (int8_t)a->sal;
        if (a->ctl & 0x20) { int x = s + ((a->lfsr & 1) ? v : -v); a->sal = (uint8_t)(int8_t)(x > 127 ? 127 : x < -128 ? -128 : x); }
        else a->sal = (uint8_t)((a->lfsr & 1) ? v : (int8_t)-v);
    }
    int h = SIG[k];
    if (h >= 0 && (*u_ctl(l, h) & 7) == 7 && u_vivo(l, h)) baja_uno(l, h);
}
static void avanza(struct lynx *l, int k)
{
    int64_t *u = u_ult(l, k);
    uint8_t ctl = *u_ctl(l, k);
    if ((ctl & 7) == 7) return;
    if (!u_vivo(l, k)) { *u = l->t; return; }
    int64_t p = (int64_t)16 << (ctl & 7);
    int64_t n = (l->t - *u) / p;
    *u += n * p;
    uint8_t *c = u_cnt(l, k);
    while (n > 0) {
        if (n <= *c) { *c = (uint8_t)(*c - n); break; }
        n -= *c + 1;
        desborde(l, k);
        if (!u_vivo(l, k)) { *u = l->t; break; }
    }
}
static void sincroniza(struct lynx *l)
{
    int64_t sig = l->t + RELOJ;
    for (int k = 0; k < 12; k++) {
        avanza(l, k);
        uint8_t ctl = *u_ctl(l, k);
        if ((ctl & 7) != 7 && u_vivo(l, k)) {
            int64_t e = *u_ult(l, k) + (int64_t)(*u_cnt(l, k) + 1) * ((int64_t)16 << (ctl & 7));
            if (e < sig) sig = e;
        }
    }
    l->t_evento = sig;
    l->cpu.irq = l->intst != 0;
}

/* ---------------------------------------------------------------- la ROM propia (las entradas que usan los juegos) */
static void hace_rom(struct lynx *l)
{
    cero(l->rom, sizeof l->rom);
    static const uint16_t E[] = { 0xFE00, 0xFE19, 0xFE4A, 0xFF80 };
    for (int i = 0; i < 4; i++) { uint8_t *p = l->rom + (E[i] - 0xFE00); p[0] = 0x8D; p[1] = 0x97; p[2] = 0xFD; p[3] = 0x60; }   /* STA $FD97; RTS */
    l->rom[0x1F0] = 0x40;                                                   /* RTI */
    l->rom[0x1FA] = 0xF0; l->rom[0x1FB] = 0xFF; l->rom[0x1FC] = 0x80; l->rom[0x1FD] = 0xFF; l->rom[0x1FE] = 0xF0; l->rom[0x1FF] = 0xFF;
}
static void prepara_mikey(struct lynx *l)     /* lo que deja la ROM de verdad: la imagen a 60 Hz */
{
    l->tim[0].bkup = 0x9E; l->tim[0].ctla = 0x18; l->tim[0].cnt = 0x9E;
    l->tim[2].bkup = 0x68; l->tim[2].ctla = 0x1F; l->tim[2].cnt = 0x68;
    l->dispctl = 0x09;
    l->tim[0].ult = l->tim[2].ult = l->t;
    l->linea = l->tim[2].bkup;
}
static void rom_carga(struct lynx *l)          /* FE4A: el cargador cifrado del bloque actual, a ($05) y a correr en $200 */
{
    uint16_t dir = (uint16_t)(l->ram[5] | l->ram[6] << 8);
    uint8_t cif[NB * 5], cla[50 * 5];
    int b = 256 - cart_lee(l, 0);
    if (b < 1 || b > 5) b = 1;
    for (int i = 0; i < NB * b; i++) cif[i] = cart_lee(l, 0);
    lynx_descifra(cif, cla, b);
    for (int i = 0; i < 50 * b; i++) l->ram[(uint16_t)(dir + i)] = cla[i];
    l->cpu.pc = 0x0200;
}
static void rom_llamada(struct lynx *l)
{
    switch (l->cpu.pc) {
    case 0xFE03: l->desp = l->cpu.a; l->contador = 0; break;
    case 0xFE1C: case 0xFF83:
        cero(l->ram, sizeof l->ram);
        l->ram[5] = 0x00; l->ram[6] = 0x02;
        l->desp = 0; l->contador = 0;
        prepara_mikey(l);
        rom_carga(l);
        break;
    case 0xFE4D: rom_carga(l); break;
    default: break;
    }
}

/* ---------------------------------------------------------------- Mikey */
static uint32_t color(const struct lynx *l, int i)
{
    uint32_t g = l->verde[i] & 15, b = l->azulrojo[i] >> 4, r = l->azulrojo[i] & 15;
    return (r * 17) << 16 | (g * 17) << 8 | (b * 17);
}
static uint8_t mikey_lee(struct lynx *l, uint8_t o)
{
    if (o < 0x40) {
        sincroniza(l);
        if (o < 0x20) { struct lynx_tim *t = &l->tim[o >> 2]; switch (o & 3) { case 0: return t->bkup; case 1: return t->ctla; case 2: return t->cnt; default: return t->ctlb; } }
        struct lynx_aud *a = &l->aud[(o - 0x20) >> 3];
        switch (o & 7) { case 0: return a->vol; case 1: return a->fb; case 2: return a->sal; case 3: return a->lfsr; case 4: return a->bkup; case 5: return a->ctl; case 6: return a->cnt; default: return a->otro; }
    }
    if (o < 0x44) return l->atten[o - 0x40];
    if (o >= 0xA0 && o < 0xB0) return l->verde[o - 0xA0];
    if (o >= 0xB0 && o < 0xC0) return l->azulrojo[o - 0xB0];
    switch (o) {
    case 0x44: return l->mpan;
    case 0x50: return l->mstereo;
    case 0x80: case 0x81: sincroniza(l); return l->intst;
    case 0x86: return 0x80;
    case 0x88: return 0x01;
    case 0x8B: {
        uint8_t r = (uint8_t)((l->iodir & 0x10) ? (l->iodat & 0x10) : 0x10);
        r |= (l->iodir & 0x08) ? (l->iodat & 0x08) : 0;
        r |= (l->iodir & 0x04) ? (l->iodat & 0x04) : 0;
        r |= (l->iodir & 0x02) ? (l->iodat & 0x02) : 0;
        r |= (l->iodir & 0x01) ? (l->iodat & 0x01) : 0x01;
        return r; }
    case 0x8C: return 0xA0;                                     /* el puerto serie: listo y vacio */
    case 0x8D: return 0;
    default: return 0xFF;
    }
}
static void mikey_esc(struct lynx *l, uint8_t o, uint8_t v)
{
    if (o < 0x40) {
        sincroniza(l);
        if (o < 0x20) {
            int k = o >> 2; struct lynx_tim *t = &l->tim[k];
            switch (o & 3) {
            case 0: t->bkup = v; break;
            case 1: if (v & 0x40) t->ctlb &= (uint8_t)~8; if ((v & 8) && !(t->ctla & 8)) t->ult = l->t; t->ctla = v & 0xBF; if (!(v & 0x80)) l->intst &= (uint8_t)~(1u << k); break;
            case 2: t->cnt = v; t->ult = l->t; break;
            default: t->ctlb = v; break;
            }
        } else {
            struct lynx_aud *a = &l->aud[(o - 0x20) >> 3];
            switch (o & 7) {
            case 0: a->vol = v; break; case 1: a->fb = v; break; case 2: a->sal = v; break; case 3: a->lfsr = v; break;
            case 4: a->bkup = v; break;
            case 5: if (v & 0x40) a->otro &= (uint8_t)~8; if ((v & 8) && !(a->ctl & 8)) a->ult = l->t; a->ctl = v & 0xBF; break;
            case 6: a->cnt = v; a->ult = l->t; break;
            default: a->otro = (uint8_t)((a->otro & 0x0F) | (v & 0xF0)); break;
            }
        }
        sincroniza(l);
        return;
    }
    if (o < 0x44) { l->atten[o - 0x40] = v; return; }
    if (o >= 0xA0 && o < 0xB0) { l->verde[o - 0xA0] = v & 15; l->rgb[o - 0xA0] = color(l, o - 0xA0); return; }
    if (o >= 0xB0 && o < 0xC0) { l->azulrojo[o - 0xB0] = v; l->rgb[o - 0xB0] = color(l, o - 0xB0); return; }
    switch (o) {
    case 0x44: l->mpan = v; return;
    case 0x50: l->mstereo = v; return;
    case 0x80: sincroniza(l); l->intst &= (uint8_t)~v; l->cpu.irq = l->intst != 0; return;
    case 0x81: sincroniza(l); l->intst |= v; l->cpu.irq = l->intst != 0; return;
    case 0x87: l->sysctl1 = v; estrobo(l, v & 1); return;
    case 0x8A: l->iodir = v; return;
    case 0x8B: l->iodat = v; l->dato_dir = (v & 2) != 0; return;
    case 0x8C: l->serctl = v; return;
    case 0x8D: l->serdat = v; return;
    case 0x91: {                                                    /* la CPU se duerme: Suzy pinta, o hasta la interrupcion */
        int r = (l->sprgo & 1) && (l->busen & 1) ? suzy_pinta(l) : 0;
        l->dormida = 1; l->despierta = r ? l->t + r : 0;
        return; }
    case 0x92: l->dispctl = v; return;
    case 0x93: l->pbkup = v; return;
    case 0x94: l->dispadr = (uint16_t)((l->dispadr & 0xFF00) | v); return;
    case 0x95: l->dispadr = (uint16_t)((l->dispadr & 0x00FF) | v << 8); return;
    case 0x97: rom_llamada(l); return;
    default: return;
    }
}

/* ---------------------------------------------------------------- el mapa */
uint8_t lynx_lee(struct lynx *l, uint16_t a)
{
    if (a < 0xFC00) return l->ram[a];
    if (a < 0xFD00) return (l->mapctl & 1) ? l->ram[a] : suzy_lee(l, a);
    if (a < 0xFE00) return (l->mapctl & 2) ? l->ram[a] : mikey_lee(l, (uint8_t)a);
    if (a < 0xFFF8) return (l->mapctl & 4) ? l->ram[a] : l->rom[a - 0xFE00];
    if (a == 0xFFF9) return l->mapctl;
    if (a < 0xFFFA) return l->ram[a];
    return (l->mapctl & 8) ? l->ram[a] : l->rom[a - 0xFE00];
}
void lynx_esc(struct lynx *l, uint16_t a, uint8_t v)
{
    if (a >= 0xFC00 && a < 0xFD00 && !(l->mapctl & 1)) { suzy_esc(l, a, v); return; }
    if (a >= 0xFD00 && a < 0xFE00 && !(l->mapctl & 2)) { mikey_esc(l, (uint8_t)a, v); return; }
    if (a == 0xFFF9) { l->mapctl = v; return; }
    l->ram[a] = v;
}
uint8_t lynx_cart(struct lynx *l, int banco) { return cart_lee(l, banco); }
static uint8_t c_lee(void *x, uint16_t a) { return lynx_lee((struct lynx *)x, a); }
static void c_esc(void *x, uint16_t a, uint8_t v) { lynx_esc((struct lynx *)x, a, v); }
static void enlaza(struct lynx *l) { l->cpu.ram = l->ram; l->cpu.io = 0xFC00; l->cpu.ctx = l; l->cpu.lee = c_lee; l->cpu.esc = c_esc; }

/* ---------------------------------------------------------------- carga, cuadro, sonido */
void lynx_reinicia(struct lynx *l)
{
    cero(l->ram, sizeof l->ram);
    hace_rom(l);
    l->mapctl = 0;
    cero(l->tim, sizeof l->tim); cero(l->aud, sizeof l->aud);
    cero(l->atten, sizeof l->atten); l->mpan = 0; l->mstereo = 0;
    l->intst = 0; l->iodir = l->iodat = l->sysctl1 = l->serctl = l->serdat = 0; l->dispctl = 0; l->pbkup = 0; l->dispadr = 0;
    cero(l->verde, 16); cero(l->azulrojo, 16); for (int i = 0; i < 16; i++) l->rgb[i] = 0;
    l->linea = 0; l->lineas_dma = 0; l->dma_dir = 0; l->fila = 0; l->dormida = 0; l->despierta = 0;
    l->desp = 0; l->contador = 0; l->estrobo = 0; l->dato_dir = 0;
    cero(l->sreg, sizeof l->sreg); cero(l->mat, sizeof l->mat);
    l->sreg[0x28 / 2] = 0x007F; l->sreg[0x2A / 2] = 0x007F;
    l->sprctl0 = l->sprctl1 = l->sprcoll = l->sprinit = l->busen = l->sprgo = l->sprsys = l->llevada = l->aviso_mat = 0;
    cero(l->pen, 16);
    l->t = 0; l->t_evento = 0; l->cuadros = 0; l->frac = 0; l->n = 0;
    enlaza(l);
    w65c02_reinicia(&l->cpu);
    sincroniza(l);
}
static int pot2(uint32_t v) { int b = 0; while ((1u << b) < v && b < 16) b++; return b; }
int lynx_carga(struct lynx *l, const uint8_t *rom, uint32_t tam, const char *ruta)
{
    (void)ruta;
    if (tam >= 64 && rom[0] == 'L' && rom[1] == 'Y' && rom[2] == 'N' && rom[3] == 'X') {
        l->blq0 = (uint32_t)(rom[4] | rom[5] << 8); l->blq1 = (uint32_t)(rom[6] | rom[7] << 8);
        int k = 0; for (int i = 0; i < 32 && rom[10 + i]; i++) { uint8_t ch = rom[10 + i]; l->titulo[k++] = (char)(ch >= 32 && ch < 127 ? ch : ' '); }
        while (k && l->titulo[k - 1] == ' ') k--;
        l->titulo[k] = 0;
        l->giro = rom[58] == 1 ? 1 : rom[58] == 2 ? 2 : 0;
        l->cart = rom + 64; l->cart_tam = tam - 64;
    } else {
        if (tam < 1024 || tam > (512u << 10) || (tam & 0xFF)) return -1;     /* volcado sin cabecera (.lyx) */
        l->blq0 = tam / 256; l->blq1 = 0; l->titulo[0] = 0; l->giro = 0;
        l->cart = rom; l->cart_tam = tam;
    }
    if (l->blq0 != 256 && l->blq0 != 512 && l->blq0 != 1024 && l->blq0 != 2048) return -1;
    if (l->blq1 && l->blq1 != 256 && l->blq1 != 512 && l->blq1 != 1024 && l->blq1 != 2048) l->blq1 = 0;
    l->bits0 = pot2(l->blq0); l->bits1 = pot2(l->blq1);
    if (l->cart_tam < 256) return -1;
    l->destino = l->pantalla;
    l->deco_traza = 0; l->deco_cart = 0; l->deco_spr = 0; l->deco_ctx = 0;   /* SOMA_789_DECO_LYNX: sin el Deconstructor */
    lynx_reinicia(l);
    return 0;
}
static void muestra(struct lynx *l)
{
    int32_t iz = 0, de = 0;
    for (int c = 0; c < 4; c++) {
        int32_t v = (int8_t)l->aud[c].sal;
        if (!(l->mstereo & (0x10 << c))) iz += (l->mpan & (0x10 << c)) ? v * (l->atten[c] >> 4) / 15 : v;
        if (!(l->mstereo & (0x01 << c))) de += (l->mpan & (0x01 << c)) ? v * (l->atten[c] & 15) / 15 : v;
    }
    if (l->n < 4096) { l->buf[l->n * 2] = (int16_t)(iz * 50); l->buf[l->n * 2 + 1] = (int16_t)(de * 50); l->n++; }
}
void lynx_cuadro(struct lynx *l)
{
    int64_t fin = l->t + POR_CUADRO;
    uint64_t paso = l->frec > 0 ? ((uint64_t)RELOJ << 16) / (uint64_t)l->frec : 0;
    if (paso && (l->frac >> 16 < (uint64_t)(l->t - RELOJ) || l->frac >> 16 > (uint64_t)(l->t + RELOJ))) l->frac = (uint64_t)l->t << 16;
    while (l->t < fin) {
        if (l->dormida) {
            if (l->despierta && l->t >= l->despierta) { l->dormida = 0; l->despierta = 0; }
            else if (l->intst) { l->dormida = 0; l->despierta = 0; }
            else {
                int64_t h = fin < l->t_evento ? fin : l->t_evento;
                if (l->despierta && l->despierta < h) h = l->despierta;
                if (paso && (int64_t)(l->frac >> 16) < h) h = (int64_t)(l->frac >> 16) + 1;
                if (h <= l->t) h = l->t + 1;
                l->t = h;
            }
        } else { if (l->deco_traza) l->deco_traza(l->deco_ctx, l->cpu.pc); l->t += (int64_t)w65c02_paso(&l->cpu) * CICLO; }   /* SOMA_789 */
        if (l->t >= l->t_evento) sincroniza(l);
        if (paso) while ((l->frac >> 16) <= (uint64_t)l->t) { muestra(l); l->frac += paso; }
    }
}
const uint32_t *lynx_imagen(struct lynx *l, int *w, int *h)
{
    if (!l->giro) { *w = LYNX_ANCHO; *h = LYNX_ALTO; return l->pantalla; }
    *w = LYNX_ALTO; *h = LYNX_ANCHO;
    for (int y = 0; y < LYNX_ALTO; y++)
        for (int x = 0; x < LYNX_ANCHO; x++) {
            uint32_t p = l->pantalla[y * LYNX_ANCHO + x];
            if (l->giro == 1) l->girada[(LYNX_ANCHO - 1 - x) * LYNX_ALTO + y] = p;          /* a la izquierda */
            else l->girada[x * LYNX_ALTO + (LYNX_ALTO - 1 - y)] = p;                        /* a la derecha */
        }
    return l->girada;
}
void lynx_pon_salida(struct lynx *l, int frec) { l->frec = frec; l->n = 0; l->frac = (uint64_t)l->t << 16; }
int lynx_saca(struct lynx *l, int16_t *o, int max)
{
    int k = l->n < max ? l->n : max;
    for (int i = 0; i < k * 2; i++) o[i] = l->buf[i];
    for (int i = 0; i < (l->n - k) * 2; i++) l->buf[i] = l->buf[k * 2 + i];
    l->n -= k;
    return k;
}

/* ---------------------------------------------------------------- partidas guardadas */
#define EST_MAGIA 0x4C594E31u              /* "LYN1" */
#define EST_TAM ((uint32_t)__builtin_offsetof(struct lynx, cart))
uint32_t lynx_estado_tam(void) { return 8 + EST_TAM; }
uint32_t lynx_estado_guarda(const struct lynx *l, uint8_t *b, uint32_t cap)
{
    if (cap < lynx_estado_tam()) return 0;
    uint32_t m = EST_MAGIA, t = lynx_estado_tam();
    cp(b, &m, 4); cp(b + 4, &t, 4); cp(b + 8, l, EST_TAM);
    return t;
}
int lynx_estado_carga(struct lynx *l, const uint8_t *b, uint32_t n)
{
    uint32_t m, t;
    if (n < 8) return -1;
    cp(&m, b, 4); cp(&t, b + 4, 4);
    if (m != EST_MAGIA || t != lynx_estado_tam() || n < t) return -1;
    cp(l, b + 8, EST_TAM);
    enlaza(l);
    l->linea &= 0xFF; if (l->lineas_dma < 0 || l->lineas_dma > LYNX_ALTO) l->lineas_dma = 0;
    if (l->fila < 0 || l->fila > LYNX_ALTO) l->fila = LYNX_ALTO;
    l->contador &= 0x7FF;
    if (l->t < 0 || l->t > ((int64_t)1 << 46)) l->t = 0;               /* SOMA_917_PARTIDAS_SEGURAS: negativo, o tan grande que frac = t << 16 se sale: el sonido en un bucle sin fin (2^46: unos 50 dias de juego) */
    for (int k = 0; k < 12; k++) { int64_t *u = u_ult(l, k); if (*u > l->t || *u < l->t - (int64_t)RELOJ * 8) *u = l->t; }
    if (l->despierta > l->t + RELOJ) l->despierta = l->t;
    for (int i = 0; i < 16; i++) l->rgb[i] = color(l, i);
    l->n = 0; l->frac = (uint64_t)l->t << 16;
    sincroniza(l);
    return 0;
}
