/* SOMA_706_PCENGINE: la PC Engine / TurboGrafx-16 (ver pce.h) */
#include "pce.h"
#include <stddef.h>

#define CICLOS_LINEA 455                /* a 7,16 MHz */
#define LINEAS 263
#define VOFS 20                         /* la linea del cuadro que sale arriba con la pantalla corriente (VPR 0F02) */
#define RELOJ_PSG 3579545u
#define EST_MAGIA 0x36454350u           /* "PCE6" */

static void cp(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }
static void cero(void *d, uint32_t n) { uint8_t *a = (uint8_t *)d; while (n--) *a++ = 0; }

/* el volumen en pasos de 1,5 dB (21760 * 10^(-1,5 k / 20)) */
static const uint16_t VOL[31] = {
    21760, 18309, 15405, 12962, 10906, 9176, 7721, 6496, 5466, 4599, 3870, 3256, 2739, 2305, 1939, 1632, 1373, 1155, 972, 818,
    688, 579, 487, 410, 345, 290, 244, 205, 173, 145, 122 };

uint32_t pce_rgb(uint16_t c)
{
    static const uint8_t N[8] = { 0, 36, 73, 109, 146, 182, 219, 255 };
    return (uint32_t)N[(c >> 3) & 7] << 16 | (uint32_t)N[(c >> 6) & 7] << 8 | N[c & 7];
}
static void pon_color(struct pce *p, int i) { p->pal32[i] = pce_rgb(p->cram[i]); }

/* ---------------------------------------------------------------- el VDC */
static int incremento(const struct pce *p) { static const uint8_t I[4] = { 1, 32, 64, 128 }; return I[(p->reg[5] >> 11) & 3]; }
static void irq_vdc(struct pce *p, uint8_t bit) { p->estado |= bit; p->cpu.irq |= HUC_IRQ1; }
static void dma_vram(struct pce *p)
{
    uint16_t o = p->reg[0x10], d = p->reg[0x11]; uint32_t n = (uint32_t)p->reg[0x12] + 1;
    int so = (p->reg[0x0F] & 4) ? -1 : 1, sd = (p->reg[0x0F] & 8) ? -1 : 1;
    while (n--) { if (d < 0x8000) p->vram[d] = p->vram[o & 0x7FFF]; o = (uint16_t)(o + so); d = (uint16_t)(d + sd); }
    p->reg[0x10] = o; p->reg[0x11] = d; p->reg[0x12] = 0xFFFF;
    if (p->reg[0x0F] & 2) irq_vdc(p, 0x10); else p->estado |= 0x10;
}
static void dma_satb(struct pce *p)
{
    uint16_t o = p->reg[0x13];
    for (int i = 0; i < 256; i++) p->satb[i] = p->vram[(o + i) & 0x7FFF];
    if (p->reg[0x0F] & 1) irq_vdc(p, 0x08); else p->estado |= 0x08;
}
static uint8_t vdc_lee(struct pce *p, uint32_t a)
{
    switch (a & 3) {
    case 0: { uint8_t r = p->estado; p->estado &= 0x40; p->cpu.irq &= (uint8_t)~HUC_IRQ1; return r; }
    case 2: return (uint8_t)p->lectura;
    default: {
        uint8_t r = (uint8_t)(p->lectura >> 8);
        if (p->ar == 2) { p->reg[1] = (uint16_t)(p->reg[1] + incremento(p)); p->lectura = p->vram[p->reg[1] & 0x7FFF]; }
        return r;
    }
    }
}
static void vdc_esc(struct pce *p, uint32_t a, uint8_t v)
{
    switch (a & 3) {
    case 0: p->ar = v & 0x1F; return;
    case 1: return;
    case 2:
        if (p->ar == 2) { p->dato_lo = v; return; }
        p->reg[p->ar] = (uint16_t)((p->reg[p->ar] & 0xFF00) | v);
        break;
    default:
        if (p->ar == 2) {
            uint16_t d = p->reg[0];
            if (d < 0x8000) p->vram[d] = (uint16_t)(p->dato_lo | v << 8);
            p->reg[0] = (uint16_t)(d + incremento(p));
            return;
        }
        p->reg[p->ar] = (uint16_t)((p->reg[p->ar] & 0x00FF) | v << 8);
        if (p->ar == 1) p->lectura = p->vram[p->reg[1] & 0x7FFF];
        else if (p->ar == 0x12) dma_vram(p);
        else if (p->ar == 0x13) p->satb_pend = 1;
        break;
    }
    if (p->ar == 8) p->yoff = p->reg[8] & 0x1FF;                         /* la siguiente linea sale con BYR + 1 */
}

/* ---------------------------------------------------------------- el sonido */
static void psg_esc(struct pce *p, uint32_t a, uint8_t v)
{
    if (p->deco_oye) p->deco_oye(p->deco_ctx, (uint8_t)(a & 15), v, p->deco_ciclos);   /* SOMA_780 */
    struct pce_canal *c = &p->ch[p->psg_sel < 6 ? p->psg_sel : 5];
    switch (a & 15) {
    case 0: p->psg_sel = v & 7; break;
    case 1: p->psg_ppal = v; break;
    case 2: c->freq = (uint16_t)((c->freq & 0xF00) | v); break;
    case 3: c->freq = (uint16_t)((c->freq & 0x0FF) | (v & 15) << 8); break;
    case 4:
        if ((v & 0xC0) == 0x40) c->idx = 0;                              /* apagar con la DDA: vuelve al principio de la onda */
        c->ctrl = v; break;
    case 5: c->bal = v; break;
    case 6:
        if (c->ctrl & 0x40) c->dda = v & 0x1F;
        else { c->onda[c->idx & 31] = v & 0x1F; if (!(c->ctrl & 0x80)) c->idx = (uint8_t)((c->idx + 1) & 31); }
        break;
    case 7: if (p->psg_sel >= 4) c->ruido = v; break;
    default: break;
    }
}
#define N5(n) (0x1F - (((n) << 1) | ((n) >> 3)))
static void psg_muestra(struct pce *p)
{
    int32_t l = 0, r = 0; uint32_t fr = (uint32_t)p->frec_salida;
    for (int i = 0; i < 6; i++) {
        struct pce_canal *c = &p->ch[i];
        int ruido = i >= 4 && (c->ruido & 0x80);
        if (!(c->ctrl & 0x40)) {                                         /* avanza aunque no suene, como el de verdad */
            if (ruido) {
                uint32_t per = (uint32_t)((c->ruido & 0x1F) ^ 0x1F) * 64u; if (!per) per = 32;
                c->ncnt += RELOJ_PSG; uint32_t paso = per * fr, k = c->ncnt / paso; c->ncnt -= k * paso;
                while (k--) { uint32_t f = c->lfsr; f = (f >> 1) | (((f ^ (f >> 1) ^ (f >> 11) ^ (f >> 12) ^ (f >> 17)) & 1u) << 17); c->lfsr = f; }
            } else if (c->ctrl & 0x80) {
                uint32_t per = c->freq ? c->freq : 4096u;
                c->cnt += RELOJ_PSG; uint32_t paso = per * fr, k = c->cnt / paso; c->cnt -= k * paso;
                c->idx = (uint8_t)((c->idx + k) & 31);
            }
        }
        if (!(c->ctrl & 0x80)) continue;
        int s = (c->ctrl & 0x40) ? c->dda : ruido ? ((c->lfsr & 1) ? 31 : 0) : c->onda[c->idx & 31];
        if (!ruido && !(c->ctrl & 0x40) && c->freq < 8) s = 16;          /* tan aguda que no se oye */
        /* la atenuacion en pasos de 1,5 dB: la del canal, su balance y el general (los de 4 bits, de 3 dB); de 31 abajo, nada */
        int base = 0x1F - (c->ctrl & 0x1F);
        int al = base + N5(c->bal >> 4) + N5(p->psg_ppal >> 4), ar = base + N5(c->bal & 15) + N5(p->psg_ppal & 15);
        s -= 16;
        if (al < 31) l += s * VOL[al];
        if (ar < 31) r += s * VOL[ar];
    }
    if (p->n + 2 > 4096) return;
    l >>= 6; r >>= 6;
    l = l > 32767 ? 32767 : l < -32768 ? -32768 : l;
    r = r > 32767 ? 32767 : r < -32768 ? -32768 : r;
    p->buf[p->n++] = (int16_t)l; p->buf[p->n++] = (int16_t)r;
}

/* ---------------------------------------------------------------- el bus */
uint32_t pce_rom_dir(const struct pce *p, uint16_t l)
{
    uint32_t b = p->cpu.mpr[l >> 13];
    if (b >= 0x80) return 0xFFFFFFFFu;
    uint32_t d = ((p->rom_tam > 0x100000u && b >= 0x40) ? 0x80000u + p->sf2 * 0x80000u + (b - 0x40) * 0x2000u : p->mapa[b]) + (l & 0x1FFFu);
    return d < p->rom_tam ? d : 0xFFFFFFFFu;
}
uint8_t pce_lee(struct pce *p, uint32_t f)
{
    uint32_t b = (f >> 13) & 0xFF, o = f & 0x1FFF;
    if (b < 0x80) {
        uint32_t d = (p->rom_tam > 0x100000u && b >= 0x40) ? 0x80000u + p->sf2 * 0x80000u + (b - 0x40) * 0x2000u : p->mapa[b];
        d += o;
        return d < p->rom_tam ? p->rom[d] : 0xFF;
    }
    if (b >= 0xF8 && b <= 0xFB) return p->ram[o];
    if (b != 0xFF) return 0xFF;
    switch (o >> 10) {
    case 0: return vdc_lee(p, o);
    case 1:
        if ((o & 7) == 4) return (uint8_t)p->cram[p->cdir];
        if ((o & 7) == 5) { uint8_t r = (uint8_t)(0xFE | p->cram[p->cdir] >> 8); p->cdir = (p->cdir + 1) & 0x1FF; return r; }
        return 0xFF;
    case 3: return (uint8_t)(p->t_cnt & 0x7F);
    case 4: {
        uint8_t r = (uint8_t)(0xB0 | (p->region_us ? 0 : 0x40)), b8 = p->tap < 2 ? p->botones[p->tap] : 0, n;
        if (p->joy_clr) n = 0;
        else if (p->joy_sel) n = (uint8_t)((b8 & PCE_ARRIBA ? 1 : 0) | (b8 & PCE_DCHA ? 2 : 0) | (b8 & PCE_ABAJO ? 4 : 0) | (b8 & PCE_IZQ ? 8 : 0));
        else n = (uint8_t)(b8 >> 4);
        return (uint8_t)(r | (~n & 15));
    }
    case 5:
        if ((o & 3) == 2) return (uint8_t)(p->cpu.mascara & 7);
        if ((o & 3) == 3) return (uint8_t)(p->cpu.irq & 7);
        return 0;
    default: return 0;
    }
}
void pce_esc(struct pce *p, uint32_t f, uint8_t v)
{
    uint32_t b = (f >> 13) & 0xFF, o = f & 0x1FFF;
    if (b < 0x80) {
        if (p->rom_tam > 0x100000u && b == 0 && (o & 0x1FF0) == 0x1FF0) p->sf2 = o & 3;   /* Street Fighter II */
        return;
    }
    if (b >= 0xF8 && b <= 0xFB) { p->ram[o] = v; return; }
    if (b != 0xFF) return;
    switch (o >> 10) {
    case 0: vdc_esc(p, o, v); break;
    case 1:
        switch (o & 7) {
        case 0: p->vce_ctrl = v; break;
        case 2: p->cdir = (uint16_t)((p->cdir & 0x100) | v); break;
        case 3: p->cdir = (uint16_t)((p->cdir & 0xFF) | (v & 1) << 8); break;
        case 4: p->cram[p->cdir] = (uint16_t)((p->cram[p->cdir] & 0x100) | v); pon_color(p, p->cdir); break;
        case 5: p->cram[p->cdir] = (uint16_t)((p->cram[p->cdir] & 0xFF) | (v & 1) << 8); pon_color(p, p->cdir); p->cdir = (p->cdir + 1) & 0x1FF; break;
        default: break;
        }
        break;
    case 2: psg_esc(p, o, v); break;
    case 3:
        if (o & 1) { uint8_t on = v & 1; if (on && !p->t_on) p->t_cnt = p->t_recarga; p->t_on = on; }
        else p->t_recarga = v & 0x7F;
        break;
    case 4: {
        uint8_t sel = v & 1, clr = (v >> 1) & 1;
        if (sel && !p->joy_sel) p->tap = (uint8_t)((p->tap + 1) & 7);
        if (clr) p->tap = 0;
        p->joy_sel = sel; p->joy_clr = clr;
        break;
    }
    case 5:
        if ((o & 3) == 2) p->cpu.mascara = v & 7;
        else if ((o & 3) == 3) p->cpu.irq &= (uint8_t)~HUC_TIRQ;
        break;
    default: break;
    }
}
static uint8_t lee_cb(void *ctx, uint32_t f) { return pce_lee((struct pce *)ctx, f); }
static void esc_cb(void *ctx, uint32_t f, uint8_t v) { pce_esc((struct pce *)ctx, f, v); }

/* ---------------------------------------------------------------- la imagen */
static int ancho_activo(const struct pce *p) { int w = ((p->reg[0x0B] & 0x7F) + 1) * 8; return w > PCE_ANCHO ? PCE_ANCHO : w < 16 ? 16 : w; }
void pce_linea(struct pce *p, int ln, uint32_t *o)
{
    static uint16_t px[PCE_ANCHO + 64];        /* lo que sale: 0 el fondo transparente, 1-255 el fondo, 256-511 los sprites */
    static uint8_t sp[PCE_ANCHO + 64];         /* 1: hay sprite, 2: delante del fondo, 4: del sprite 0 */
    int w = ancho_activo(p);
    uint16_t cr = p->reg[5];
    for (int x = 0; x < w; x++) { px[x] = 0; sp[x] = 0; }
    if (cr & 0x80) {                                                     /* el fondo */
        static const uint8_t MW[4] = { 32, 64, 128, 128 };
        int mw = MW[(p->reg[9] >> 4) & 3], mh = (p->reg[9] & 0x40) ? 64 : 32;
        int y = p->yoff & (mh * 8 - 1), fila = y >> 3, yy = y & 7;
        int xx = p->reg[7] & 0x3FF;
        for (int x = 0; x < w;) {
            int cx = ((xx + x) >> 3) & (mw - 1), dentro = (xx + x) & 7;
            uint16_t e = p->vram[(fila * mw + cx) & 0x7FFF];
            uint32_t t = (uint32_t)(e & 0x7FF) * 16u;
            uint16_t w0 = p->vram[t + yy], w1 = p->vram[t + 8 + yy];
            uint16_t pal = (uint16_t)((e >> 12) << 4);
            for (int b = 7 - dentro; b >= 0 && x < w; b--, x++) {
                int c = (w0 >> b & 1) | (w0 >> (b + 8) & 1) << 1 | (w1 >> b & 1) << 2 | (w1 >> (b + 8) & 1) << 3;
                if (c) px[x] = (uint16_t)(pal | c);
            }
        }
    }
    if (cr & 0x40) {                                                     /* los sprites: el 0 es el de delante */
        int linea = ln + 64, cuantos = 0;
        for (int i = 0; i < 64; i++) {
            const uint16_t *s = &p->satb[i * 4];
            int sy = s[0] & 0x3FF; static const uint8_t H[4] = { 16, 32, 64, 64 };
            int h = H[(s[3] >> 12) & 3];
            if (linea < sy || linea >= sy + h) continue;
            if (++cuantos > 16) { if (cr & 2) irq_vdc(p, 0x02); else p->estado |= 0x02; break; }
            int an = (s[3] & 0x100) ? 32 : 16, sx = (s[1] & 0x3FF) - 32;
            uint32_t idx = (s[2] >> 1) & 0x3FF;
            if (an == 32) idx &= ~1u;
            if (h == 32) idx &= ~2u; else if (h == 64) idx &= ~6u;
            int r = linea - sy; if (s[3] & 0x8000) r = h - 1 - r;
            int cy = r >> 4; r &= 15;
            uint16_t pal = (uint16_t)(256 | (s[3] & 15) << 4);
            uint8_t marca = (uint8_t)(1 | ((s[3] & 0x80) ? 2 : 0) | (i == 0 ? 4 : 0));
            for (int k = 0; k < an; k++) {
                int x = sx + k; if (x < 0 || x >= w) continue;
                int xs = (s[3] & 0x800) ? an - 1 - k : k;
                uint32_t base = ((idx + (uint32_t)(xs >> 4) + (uint32_t)cy * 2u) * 64u) & 0x7FFF;
                int b = 15 - (xs & 15);
                int c = (p->vram[base + r] >> b & 1) | (p->vram[(base + 16 + r) & 0x7FFF] >> b & 1) << 1
                      | (p->vram[(base + 32 + r) & 0x7FFF] >> b & 1) << 2 | (p->vram[(base + 48 + r) & 0x7FFF] >> b & 1) << 3;
                if (!c) continue;
                if (sp[x]) { if ((sp[x] & 4) && i) { if (cr & 1) irq_vdc(p, 0x01); else p->estado |= 0x01; } continue; }
                sp[x] = marca;
                if ((marca & 2) || !px[x]) px[x] = (uint16_t)(pal | c);
                else px[x] |= 0x8000;                                     /* detras del fondo: se queda el fondo */
            }
        }
    }
    if (!o) return;
    for (int x = 0; x < w; x++) o[x] = p->pal32[(px[x] & 0x1FF) ? px[x] & 0x1FF : 0];
}

/* ---------------------------------------------------------------- un cuadro */
static void corre(struct pce *p, int32_t hasta)
{
    while (p->ciclo_linea < hasta) {
        if (p->deco_traza) p->deco_traza(p->deco_ctx, p->cpu.pc);          /* SOMA_780 */
        int c = huc_paso(&p->cpu);
        p->deco_ciclos += (uint64_t)c;
        p->ciclo_linea += c;
        p->t_ciclos -= c;
        while (p->t_ciclos <= 0) {
            p->t_ciclos += 1024;
            if (p->t_on) { if (p->t_cnt == 0) { p->t_cnt = p->t_recarga; p->cpu.irq |= HUC_TIRQ; } else p->t_cnt--; }
        }
    }
}
void pce_cuadro(struct pce *p)
{
    uint16_t vpr = p->reg[0x0C];
    int inicio = (vpr & 0x1F) + (vpr >> 8) + 3, fin = inicio + (p->reg[0x0D] & 0x1FF) + 1;
    if (fin > LINEAS - 2) fin = LINEAS - 2;
    int w = ancho_activo(p);
    p->ancho = w;
    for (int l = 0; l < LINEAS; l++) {
        int activa = l >= inicio && l < fin;
        if (l == inicio) p->yoff = p->reg[8] & 0x1FF;
        else if (activa) p->yoff = (p->yoff + 1) & 0x1FF;
        int fila = l - VOFS;
        uint32_t *o = (p->destino && fila >= 0 && fila < PCE_ALTO) ? p->destino + fila * PCE_ANCHO : 0;
        if (activa) pce_linea(p, l - inicio, o);
        else if (o) for (int x = 0; x < w; x++) o[x] = p->pal32[256];
        if (l == fin) {                                                  /* el retrazado vertical */
            if (p->reg[5] & 8) irq_vdc(p, 0x20); else p->estado |= 0x20;
            if (p->satb_pend || (p->reg[0x0F] & 0x10)) { p->satb_pend = 0; dma_satb(p); }
        }
        /* la interrupcion de linea: la cuenta empieza en 64 con la primera linea activa */
        int sig = l + 1 - inicio + 64;
        if ((p->reg[5] & 4) && sig == (p->reg[6] & 0x3FF) && l + 1 >= inicio && l + 1 < fin) irq_vdc(p, 0x04);
        corre(p, CICLOS_LINEA);
        p->ciclo_linea -= CICLOS_LINEA;
        if (p->frec_salida > 0) {
            p->frac += (uint32_t)p->frec_salida * CICLOS_LINEA;
            while (p->frac >= 7159090u) { p->frac -= 7159090u; psg_muestra(p); }
        }
    }
    p->cuadros++;
}
void pce_pon_salida(struct pce *p, int frec) { p->frec_salida = frec; p->frac = 0; p->n = 0; }
int pce_saca(struct pce *p, int16_t *o, int max)
{
    int n = p->n / 2; if (n > max) n = max;
    for (int i = 0; i < n * 2; i++) o[i] = p->buf[i];
    int resto = p->n - n * 2;
    for (int i = 0; i < resto; i++) p->buf[i] = p->buf[n * 2 + i];
    p->n = resto;
    return n;
}

/* ---------------------------------------------------------------- la tarjeta */
static uint8_t al_reves8(uint8_t v) { v = (uint8_t)((v & 0xF0) >> 4 | (v & 0x0F) << 4); v = (uint8_t)((v & 0xCC) >> 2 | (v & 0x33) << 2); return (uint8_t)((v & 0xAA) >> 1 | (v & 0x55) << 1); }
/* el vector de inicio esta al final del primer banco de 8 KB y apunta a E000-FFFF */
static int vector_bien(const uint8_t *rom, uint32_t tam, int reves)
{
    if (tam < 0x2000) return 0;
    uint8_t hi = rom[0x1FFF]; if (reves) hi = al_reves8(hi);
    return hi >= 0xE0;
}
int pce_al_reves(const uint8_t *rom, uint32_t tam) { return !vector_bien(rom, tam, 0) && vector_bien(rom, tam, 1); }
static void mapea(struct pce *p)
{
    uint32_t t = p->rom_tam;
    for (uint32_t b = 0; b < 128; b++) {
        uint32_t d;
        if (t == 0x60000u) { uint32_t bb = b & 0x3F; d = bb < 0x20 ? bb * 0x2000u : 0x40000u + ((bb - 0x20) & 0x0F) * 0x2000u; }
        else if (t > 0x100000u) d = (b & 0x3F) * 0x2000u;                 /* el mapeador: 40-7F se calcula al leer */
        else { d = b * 0x2000u; if (t && d >= t) d %= t; }                 /* las pequenas se repiten */
        p->mapa[b] = d;
    }
}
void pce_reinicia(struct pce *p)
{
    uint8_t *rom = p->rom; uint32_t tam = p->rom_tam; int fs = p->frec_salida, us = p->region_us;
    uint32_t *dest = p->destino; char tit[40]; cp(tit, p->titulo, 40);
    uint8_t bot[2] = { p->botones[0], p->botones[1] };
    cero(p, (uint32_t)offsetof(struct pce, rom));
    p->rom = rom; p->rom_tam = tam; p->region_us = us; p->destino = dest; cp(p->titulo, tit, 40);
    p->botones[0] = bot[0]; p->botones[1] = bot[1];
    p->reg[0x09] = 0x10; p->reg[0x0B] = 0x1F; p->reg[0x0C] = 0x0F02; p->reg[0x0D] = 0xEF; p->reg[0x0E] = 0x04;
    for (int i = 0; i < 6; i++) p->ch[i].lfsr = 1;
    for (int i = 0; i < 512; i++) pon_color(p, i);
    p->t_ciclos = 1024; p->ancho = 256;
    p->cpu.ctx = p; p->cpu.lee = lee_cb; p->cpu.esc = esc_cb;
    mapea(p);
    huc_reinicia(&p->cpu);
    pce_pon_salida(p, fs);
}
int pce_carga(struct pce *p, uint8_t *rom, uint32_t tam, int region, const char *ruta)
{
    if ((tam & 0x1FFF) == 512) { for (uint32_t i = 0; i + 512 < tam; i++) rom[i] = rom[i + 512]; tam -= 512; }   /* la cabecera de copiadora */
    if (tam < 0x2000 || tam > 0x280000u) return -1;
    int reves = pce_al_reves(rom, tam);
    if (reves) for (uint32_t i = 0; i < tam; i++) rom[i] = al_reves8(rom[i]);
    if (!vector_bien(rom, tam, 0)) return -1;
    p->rom = rom; p->rom_tam = tam;
    p->deco_traza = 0; p->deco_oye = 0; p->deco_ctx = 0; p->deco_ciclos = 0;   /* SOMA_780 */
    p->region_us = region >= 0 ? region == 1 : reves;
    const char *n = ruta ? ruta : ""; for (const char *q = n; *q; q++) if (*q == '/') n = q + 1;
    int k = 0; while (n[k] && n[k] != '.' && k < 38) { p->titulo[k] = n[k]; k++; }
    p->titulo[k] = 0;
    pce_reinicia(p);
    return 0;
}

/* ---------------------------------------------------------------- partidas guardadas */
#define EST_HASTA ((uint32_t)offsetof(struct pce, rom))
uint32_t pce_estado_tam(void) { return 8 + EST_HASTA; }
uint32_t pce_estado_guarda(const struct pce *p, uint8_t *b, uint32_t cap)
{
    uint32_t t = pce_estado_tam();
    if (cap < t) return 0;
    uint32_t m = EST_MAGIA; cp(b, &m, 4); cp(b + 4, &t, 4);
    cp(b + 8, p, EST_HASTA);
    return t;
}
int pce_estado_carga(struct pce *p, const uint8_t *b, uint32_t n)
{
    uint32_t m, t;
    if (n < 8) return -1;
    cp(&m, b, 4); cp(&t, b + 4, 4);
    if (m != EST_MAGIA || t != pce_estado_tam() || n < t) return -1;
    uint8_t bot[2] = { p->botones[0], p->botones[1] }; int us = p->region_us;
    cp(p, b + 8, EST_HASTA);
    p->botones[0] = bot[0]; p->botones[1] = bot[1]; p->region_us = us;
    p->cpu.ctx = p; p->cpu.lee = lee_cb; p->cpu.esc = esc_cb;
    /* lo que podria venir torcido de un archivo ajeno */
    p->ar &= 0x1F; p->cdir &= 0x1FF; p->psg_sel &= 7; p->tap &= 7; p->sf2 &= 3; p->t_recarga &= 0x7F; p->t_cnt &= 0x7F;
    for (int i = 0; i < 6; i++) { p->ch[i].idx &= 31; p->ch[i].dda &= 31; p->ch[i].freq &= 0xFFF; if (!p->ch[i].lfsr) p->ch[i].lfsr = 1; for (int k = 0; k < 32; k++) p->ch[i].onda[k] &= 31; }
    for (int i = 0; i < 512; i++) { p->cram[i] &= 0x1FF; pon_color(p, i); }
    if (p->ciclo_linea < 0 || p->ciclo_linea > CICLOS_LINEA * 4) p->ciclo_linea = 0;
    if (p->t_ciclos <= 0 || p->t_ciclos > 1024) p->t_ciclos = 1024;
    p->frac = 0; p->n = 0;
    return 0;
}
