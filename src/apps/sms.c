/* SOMA_378_MASTER_SYSTEM: ver sms.h */
#include "sms.h"
#include <stddef.h>

#define CICLOS_LINEA 228
#define EST_MAGIA 0x31534D53u              /* "SMS1" */

static void cp(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }
static void cero(void *d, uint32_t n) { uint8_t *a = (uint8_t *)d; while (n--) *a++ = 0; }

/* ---------------------------------------------------------------- el SN76489 */
static const int16_t PSG_VOL[16] = { 8191, 6506, 5168, 4105, 3261, 2590, 2057, 1634, 1298, 1031, 819, 650, 516, 410, 326, 0 };
#define PSG_FREC 223722                    /* 3 579 545 / 16 */
static void psg_reinicia(struct sms *s)
{
    for (int i = 0; i < 4; i++) { s->psg_per[i] = 0; s->psg_vol[i] = 15; s->psg_cnt[i] = 0; s->psg_sal[i] = 0; }
    s->psg_ult = 0; s->psg_ruido = 0; s->psg_lfsr = 0x8000; s->psg_pan = 0xFF; s->psg_resto = 0;
}
static int32_t g_acc_l, g_acc_r, g_acc_n;  /* suma de los pasos de la muestra en curso (una consola a la vez) */
static void psg_paso(struct sms *s)
{
    for (int i = 0; i < 3; i++)
        if (--s->psg_cnt[i] <= 0) { int p = s->psg_per[i]; s->psg_cnt[i] = p ? p : 0x400; s->psg_sal[i] = p <= 1 ? 1 : !s->psg_sal[i]; }
    if (--s->psg_cnt[3] <= 0) {
        int t = s->psg_ruido & 3;
        s->psg_cnt[3] = t == 3 ? (s->psg_per[2] ? s->psg_per[2] : 0x400) : (0x10 << t);
        s->psg_sal[3] = !s->psg_sal[3];
        if (s->psg_sal[3]) {
            int fb = (s->psg_ruido & 4) ? ((s->psg_lfsr & 1) ^ ((s->psg_lfsr >> 3) & 1)) : (s->psg_lfsr & 1);
            s->psg_lfsr = (uint16_t)((s->psg_lfsr >> 1) | (fb << 15));
        }
    }
    if (!s->frec_salida) return;
    int l = 0, r = 0;
    for (int i = 0; i < 4; i++) {
        if (s->psg_vol[i] >= 15) continue;
        int on = i < 3 ? s->psg_sal[i] : (s->psg_lfsr & 1);
        int v = on ? PSG_VOL[s->psg_vol[i]] : -PSG_VOL[s->psg_vol[i]];
        if (s->psg_pan & (0x10 << i)) l += v;
        if (s->psg_pan & (1 << i)) r += v;
    }
    g_acc_l += l; g_acc_r += r; g_acc_n++;
    s->pos_rs += (uint32_t)s->frec_salida;
    if (s->pos_rs >= PSG_FREC) {
        s->pos_rs -= PSG_FREC;
        if (s->n + 2 <= (int)(sizeof s->buf / sizeof s->buf[0]) && g_acc_n) {
            s->buf[s->n++] = (int16_t)(g_acc_l / g_acc_n);
            s->buf[s->n++] = (int16_t)(g_acc_r / g_acc_n);
        }
        g_acc_l = g_acc_r = g_acc_n = 0;
    }
}
static void psg_avanza(struct sms *s, int ciclos)
{
    s->psg_resto += ciclos;
    while (s->psg_resto >= 16) { s->psg_resto -= 16; psg_paso(s); }
}
static void psg_esc(struct sms *s, uint8_t v)
{
    if (v & 0x80) {
        int c = (v >> 5) & 3; s->psg_ult = c << 1 | ((v >> 4) & 1);
        if (v & 0x10) s->psg_vol[c] = v & 15;
        else if (c == 3) { s->psg_ruido = v & 7; s->psg_lfsr = 0x8000; }
        else s->psg_per[c] = (s->psg_per[c] & 0x3F0) | (v & 15);
    } else {
        int c = s->psg_ult >> 1;
        if (s->psg_ult & 1) s->psg_vol[c] = v & 15;
        else if (c == 3) { s->psg_ruido = v & 7; s->psg_lfsr = 0x8000; }
        else s->psg_per[c] = (s->psg_per[c] & 15) | ((v & 0x3F) << 4);
    }
}
void sms_pon_salida(struct sms *s, int frec) { s->frec_salida = frec; s->n = 0; s->pos_rs = 0; g_acc_l = g_acc_r = g_acc_n = 0; }
int sms_saca(struct sms *s, int16_t *out, int max)
{
    int n = s->n / 2; if (n > max) n = max;
    for (int i = 0; i < n * 2; i++) out[i] = s->buf[i];
    int resto = s->n - n * 2;
    for (int i = 0; i < resto; i++) s->buf[i] = s->buf[n * 2 + i];
    s->n = resto;
    return n;
}

/* ---------------------------------------------------------------- el VDP */
static int alto_activo(const struct sms *s)
{
    const uint8_t *r = s->vdp.reg;
    int m4 = r[0] & 4, m2 = r[0] & 2, m1 = r[1] & 16, m3 = r[1] & 8;
    if (s->gg || !m4 || !m2) return 192;
    if (m1 && !m3) return 224;
    if (m3 && !m1 && s->pal) return 240;
    return 192;
}
int sms_ancho(const struct sms *s) { return s->gg ? 160 : 256; }
int sms_alto(const struct sms *s) { return s->gg ? 144 : alto_activo(s); }
const uint32_t *sms_imagen(const struct sms *s, int *stride)
{
    if (stride) *stride = SMS_ANCHO;
    return s->gg ? s->pantalla + 24 * SMS_ANCHO + 48 : s->pantalla;
}
static void irq(struct sms *s)
{
    const struct sms_vdp *v = &s->vdp;
    s->z.irq = ((v->estado & 0x80) && (v->reg[1] & 0x20)) || (v->linea_pend && (v->reg[0] & 0x10));
}
uint32_t sms_color(const struct sms *s, int i);
static uint32_t color(const struct sms *s, int i) { return sms_color(s, i); }
uint32_t sms_color(const struct sms *s, int i)
{
    if (s->gg) {
        int lo = s->vdp.cram[i * 2], hi = s->vdp.cram[i * 2 + 1];
        int r = (lo & 15) * 17, g = (lo >> 4) * 17, b = (hi & 15) * 17;
        return (uint32_t)(r << 16 | g << 8 | b);
    }
    int c = s->vdp.cram[i & 31];
    return (uint32_t)(((c & 3) * 85) << 16 | (((c >> 2) & 3) * 85) << 8 | ((c >> 4) & 3) * 85);
}
static uint8_t vdp_status(struct sms *s)
{
    uint8_t v = (uint8_t)(s->vdp.estado | 0x1F);
    s->vdp.estado = 0; s->vdp.linea_pend = 0; s->vdp.latch = 0;
    irq(s);
    return v;
}
static void vdp_ctrl(struct sms *s, uint8_t v)
{
    struct sms_vdp *d = &s->vdp;
    if (!d->latch) { d->primero = v; d->dir = (uint16_t)((d->dir & 0x3F00) | v); d->latch = 1; return; }
    d->latch = 0;
    d->codigo = (uint8_t)(v >> 6);
    d->dir = (uint16_t)(((v & 0x3F) << 8) | d->primero);
    if (d->codigo == 0) { d->buffer = d->vram[d->dir & 0x3FFF]; d->dir = (uint16_t)((d->dir + 1) & 0x3FFF); }
    else if (d->codigo == 2) { d->reg[v & 15] = d->primero; irq(s); }
}
static void vdp_dato(struct sms *s, uint8_t v)
{
    struct sms_vdp *d = &s->vdp;
    d->latch = 0;
    if (d->codigo == 3) {
        if (s->gg) {
            if (!(d->dir & 1)) d->cram_latch = v;
            else { d->cram[(d->dir - 1) & 63] = d->cram_latch; d->cram[d->dir & 63] = (uint8_t)(v & 15); }
        } else d->cram[d->dir & 31] = (uint8_t)(v & 63);
    } else d->vram[d->dir & 0x3FFF] = v;
    d->buffer = v;
    d->dir = (uint16_t)((d->dir + 1) & 0x3FFF);
}
static uint8_t vdp_lee(struct sms *s)
{
    struct sms_vdp *d = &s->vdp;
    d->latch = 0;
    uint8_t r = d->buffer;
    d->buffer = d->vram[d->dir & 0x3FFF];
    d->dir = (uint16_t)((d->dir + 1) & 0x3FFF);
    return r;
}
static uint8_t contador_v(const struct sms *s)
{
    int y = s->vdp.linea, h = alto_activo(s);
    if (!s->pal) { if (h == 192 && y > 0xDA) y -= 6; else if (h == 224 && y > 0xEA) y -= 6; }
    else { if (h == 192 && y > 0xF2) y -= 57; else if (h == 224 && y > 0xFF) y -= 57; else if (h == 240 && y > 0xFF) y -= 57; }
    return (uint8_t)y;
}
static uint8_t contador_h(const struct sms *s) { int c = s->ciclo_linea < 0 ? 0 : s->ciclo_linea; return (uint8_t)((c * 171 / CICLOS_LINEA + 0xF4) & 0xFF); }

/* un pixel de un patron de 4 bits (planos intercalados) */
static int pix(const uint8_t *fila, int x) { int b = 7 - x; return ((fila[0] >> b) & 1) | ((fila[1] >> b) & 1) << 1 | ((fila[2] >> b) & 1) << 2 | ((fila[3] >> b) & 1) << 3; }
void sms_linea(struct sms *s, int y)
{
    struct sms_vdp *d = &s->vdp;
    uint32_t *o = (s->destino ? s->destino : s->pantalla) + y * SMS_ANCHO;
    uint32_t pal[32]; for (int i = 0; i < 32; i++) pal[i] = color(s, i);
    uint32_t fondo = pal[16 + (d->reg[7] & 15)];
    if (!(d->reg[1] & 0x40)) { for (int x = 0; x < SMS_ANCHO; x++) o[x] = fondo; return; }
    int h = alto_activo(s);
    uint8_t ci[SMS_ANCHO], prio[SMS_ANCHO];
    /* el fondo */
    int base = h == 192 ? (d->reg[2] & 0x0E) << 10 : (((d->reg[2] & 0x0C) << 10) | 0x700);
    int filas = h == 192 ? 224 : 256;
    int hs = ((d->reg[0] & 0x40) && y < 16) ? 0 : d->reg[8];
    for (int x = 0; x < SMS_ANCHO; x++) {
        int vy = ((d->reg[0] & 0x80) && x >= 192) ? y : (y + d->vscroll_cuadro) % filas;
        int bx = (x - hs) & 255;
        int e = base + ((vy >> 3) * 32 + (bx >> 3)) * 2;
        int t = d->vram[e & 0x3FFF] | d->vram[(e + 1) & 0x3FFF] << 8;
        int fy = vy & 7, fx = bx & 7;
        if (t & 0x400) fy = 7 - fy;
        if (t & 0x200) fx = 7 - fx;
        const uint8_t *f = &d->vram[((t & 0x1FF) * 32 + fy * 4) & 0x3FFF];
        int c = pix(f, fx);
        ci[x] = (uint8_t)(c | ((t & 0x800) ? 16 : 0));
        prio[x] = (uint8_t)((t & 0x1000) && c);
    }
    /* los sprites */
    int alto_spr = (d->reg[1] & 2) ? 16 : 8, zoom = (d->reg[1] & 1) ? 2 : 1;
    int sat = (d->reg[5] & 0x7E) << 7;
    int lista[8], n = 0;
    for (int i = 0; i < 64; i++) {
        int sy = d->vram[(sat + i) & 0x3FFF];
        if (h == 192 && sy == 0xD0) break;
        sy++;
        if (sy > 240) sy -= 256;
        if (y < sy || y >= sy + alto_spr * zoom) continue;
        if (n == 8) { if (y < h) d->estado |= 0x40; break; }
        lista[n++] = i;
    }
    uint8_t ocup[SMS_ANCHO]; for (int x = 0; x < SMS_ANCHO; x++) ocup[x] = 0;
    for (int k = 0; k < n; k++) {
        int i = lista[k];
        int sy = d->vram[(sat + i) & 0x3FFF] + 1; if (sy > 240) sy -= 256;
        int sx = d->vram[(sat + 0x80 + i * 2) & 0x3FFF] - ((d->reg[0] & 8) ? 8 : 0);
        int pt = d->vram[(sat + 0x81 + i * 2) & 0x3FFF] | ((d->reg[6] & 4) ? 0x100 : 0);
        if (alto_spr == 16) pt &= ~1;
        int fila = (y - sy) / zoom;
        const uint8_t *f = &d->vram[((pt + (fila >> 3)) * 32 + (fila & 7) * 4) & 0x3FFF];
        for (int px = 0; px < 8 * zoom; px++) {
            int x = sx + px; if (x < 0 || x >= SMS_ANCHO) continue;
            int c = pix(f, px / zoom); if (!c) continue;
            if (ocup[x]) { d->estado |= 0x20; continue; }
            ocup[x] = 1;
            if (!prio[x]) ci[x] = (uint8_t)(16 + c);
        }
    }
    for (int x = 0; x < SMS_ANCHO; x++) o[x] = pal[ci[x]];
    if (d->reg[0] & 0x20) for (int x = 0; x < 8; x++) o[x] = fondo;
}

/* ---------------------------------------------------------------- memoria */
static uint8_t rom_banco(struct sms *s, uint32_t banco, uint16_t a)
{
    uint32_t p = ((banco & (s->bancos - 1)) << 14) | (a & 0x3FFF);
    return p < s->rom_tam ? s->rom[p] : 0xFF;
}
uint8_t sms_lee(struct sms *s, uint16_t a)
{
    if (a >= 0xC000) return s->ram[a & 0x1FFF];
    if (s->codemasters) return rom_banco(s, s->cm[a >> 14], a);
    if (a < 0x400) return a < s->rom_tam ? s->rom[a] : 0xFF;
    if (a < 0x4000) return rom_banco(s, s->marco[1], a);
    if (a < 0x8000) return rom_banco(s, s->marco[2], a);
    if (s->marco[0] & 8) return s->sram[((s->marco[0] & 4) ? 0x4000 : 0) | (a & 0x3FFF)];
    return rom_banco(s, s->marco[3], a);
}
void sms_esc(struct sms *s, uint16_t a, uint8_t v)
{
    if (a >= 0xC000) {
        s->ram[a & 0x1FFF] = v;
        if (a >= 0xFFFC && !s->codemasters) s->marco[a - 0xFFFC] = v;
        return;
    }
    if (s->codemasters) { if ((a & 0x3FFF) == 0) s->cm[a >> 14] = v; return; }
    if (a >= 0x8000 && (s->marco[0] & 8)) { s->sram[((s->marco[0] & 4) ? 0x4000 : 0) | (a & 0x3FFF)] = v; s->sram_usada = 1; s->sram_sucia = 1; }
}
/* SOMA_778_DECO_SMS: el sitio en la ROM de lo que el Z80 ve en a (como sms_lee) */
uint32_t sms_rom_dir(const struct sms *s, uint16_t a)
{
    uint32_t b;
    if (a >= 0xC000) return 0xFFFFFFFFu;
    if (s->codemasters) b = s->cm[a >> 14];
    else if (a < 0x400) return a < s->rom_tam ? a : 0xFFFFFFFFu;
    else if (a < 0x4000) b = s->marco[1];
    else if (a < 0x8000) b = s->marco[2];
    else if (s->marco[0] & 8) return 0xFFFFFFFFu;
    else b = s->marco[3];
    uint32_t p = ((b & (s->bancos - 1)) << 14) | (a & 0x3FFF);
    return p < s->rom_tam ? p : 0xFFFFFFFFu;
}
/* ---------------------------------------------------------------- puertos */
static uint8_t th(const struct sms *s, int puerto_b)
{
    int dir = s->io_ctrl & (puerto_b ? 8 : 2), nivel = s->io_ctrl & (puerto_b ? 0x80 : 0x20);
    if (dir) return 1;                                     /* entrada */
    return (uint8_t)(s->japon ? !nivel : !!nivel);         /* la Master System japonesa lo da al reves */
}
uint8_t sms_ent(struct sms *s, uint8_t p)
{
    if (s->gg && p < 7) {
        static const uint8_t SERIE[7] = { 0, 0x7F, 0xFF, 0x00, 0xFF, 0x00, 0xFF };
        if (p) return SERIE[p];
        return (uint8_t)(((s->botones[0] & SMS_PAUSA) ? 0 : 0x80) | (s->japon ? 0 : 0x40));
    }
    switch (p & 0xC1) {
    case 0x40: return contador_v(s);
    case 0x41: return contador_h(s);
    case 0x80: return vdp_lee(s);
    case 0x81: return vdp_status(s);
    case 0xC0: {
        uint8_t b0 = s->botones[0], b1 = s->gg ? 0 : s->botones[1];
        uint8_t v = (uint8_t)((b0 & 0x3F) | (b1 & 3) << 6);
        return (uint8_t)~v;
    }
    case 0xC1: {
        uint8_t b1 = s->gg ? 0 : s->botones[1];
        uint8_t v = (uint8_t)(((b1 >> 2) & 15) | ((s->botones[0] & SMS_RESET) && !s->gg ? 0 : 0x10) | 0x20);
        v = (uint8_t)((~v & 0x0F) | (v & 0x30));
        v |= (uint8_t)(th(s, 0) << 6 | th(s, 1) << 7);
        return v;
    }
    default: return 0xFF;
    }
}
void sms_sal(struct sms *s, uint8_t p, uint8_t v)
{
    if (s->gg && p < 7) { if (p == 6) { s->psg_pan = v; if (s->deco_oye) s->deco_oye(s->deco_ctx, 1, v, s->ciclos); } return; }   /* SOMA_778 */
    switch (p & 0xC1) {
    case 0x00: s->mem_ctrl = v; return;
    case 0x01: s->io_ctrl = v; return;
    case 0x40: case 0x41: if (s->deco_oye) s->deco_oye(s->deco_ctx, 0, v, s->ciclos); psg_esc(s, v); return;
    case 0x80: vdp_dato(s, v); return;
    case 0x81: vdp_ctrl(s, v); return;
    default: return;
    }
}
static uint8_t z_lee(void *c, uint16_t a) { return sms_lee((struct sms *)c, a); }
static void z_esc(void *c, uint16_t a, uint8_t v) { sms_esc((struct sms *)c, a, v); }
static uint8_t z_ent(void *c, uint16_t p) { return sms_ent((struct sms *)c, (uint8_t)p); }
static void z_sal(void *c, uint16_t p, uint8_t v) { sms_sal((struct sms *)c, (uint8_t)p, v); }

/* ---------------------------------------------------------------- el cartucho */
int sms_cabecera(const uint8_t *rom, uint32_t tam, int *reg)
{
    static const uint32_t POS[3] = { 0x7FF0, 0x3FF0, 0x1FF0 };
    for (int i = 0; i < 3; i++) {
        uint32_t p = POS[i];
        if (p + 16 > tam) continue;
        const char *m = "TMR SEGA"; int ok = 1;
        for (int k = 0; k < 8 && ok; k++) if (rom[p + k] != (uint8_t)m[k]) ok = 0;
        if (ok) { if (reg) *reg = rom[p + 15] >> 4; return 1; }
    }
    if (reg) *reg = 0;
    return 0;
}
static int es_codemasters(const uint8_t *rom, uint32_t tam)
{
    /* cabecera de Codemasters en 0x7FE0: la suma de comprobacion y su complemento suman 0x10000 */
    if (tam <= 0x8000) return 0;
    uint16_t suma = (uint16_t)(rom[0x7FE6] | rom[0x7FE7] << 8), comp = (uint16_t)(rom[0x7FE8] | rom[0x7FE9] << 8);
    return (uint32_t)suma + comp == 0x10000u && rom[0x7FE0] < 0x20;
}
void sms_reinicia(struct sms *s)
{
    cero(&s->vdp, sizeof s->vdp);
    s->vdp.gg = s->gg;
    static const uint8_t R[11] = { 0x36, 0x80, 0xFF, 0xFF, 0xFF, 0xFF, 0xFB, 0x00, 0x00, 0x00, 0xFF };   /* como los deja la BIOS */
    for (int i = 0; i < 11; i++) s->vdp.reg[i] = R[i];
    cero(s->ram, sizeof s->ram);
    s->marco[0] = 0; s->marco[1] = 0; s->marco[2] = 1; s->marco[3] = 2;
    s->cm[0] = 0; s->cm[1] = 1; s->cm[2] = 0;
    s->mem_ctrl = 0xAB; s->io_ctrl = 0xFF;
    psg_reinicia(s);
    z80_reinicia(&s->z);
    s->z.ctx = s; s->z.lee = z_lee; s->z.esc = z_esc; s->z.ent = z_ent; s->z.sal = z_sal;
    s->z.sp = 0xDFF0;
    s->z.im = 1;
    s->ciclos = 0; s->ciclo_linea = 0; s->cuadros = 0; s->pausa_ant = 0;
    s->n = 0;
    for (int i = 0; i < SMS_ANCHO * SMS_ALTO; i++) s->pantalla[i] = 0;
}
int sms_carga(struct sms *s, uint8_t *rom, uint32_t tam, int gg, int region)
{
    if (tam % 16384 == 512) { for (uint32_t i = 0; i + 512 < tam; i++) rom[i] = rom[i + 512]; tam -= 512; }   /* cabecera de copiadora */
    if (tam < 0x2000 || tam > SMS_ROM_MAX) return -1;
    int cod = 0, cab = sms_cabecera(rom, tam, &cod);
    int frec = s->frec_salida;
    uint8_t *z = (uint8_t *)s; for (uint32_t i = 0; i < sizeof *s; i++) z[i] = 0;
    s->frec_salida = frec;
    s->rom = rom; s->rom_tam = tam;
    uint32_t b = 1; while (b * 16384 < tam) b <<= 1;
    s->bancos = b;
    s->gg = gg >= 0 ? gg : (cab && cod >= 5 && cod <= 7);
    int japon = cab ? (cod == 3 || cod == 5) : 0;
    s->pal = region == 2;
    s->japon = region >= 0 ? region == 0 : japon;
    s->codemasters = es_codemasters(rom, tam);
    s->lineas = s->pal ? 313 : 262;
    for (uint32_t i = 0; i < sizeof s->sram; i++) s->sram[i] = 0;
    /* el titulo: el nombre de la cabecera SDSC (homebrew) si lo hay */
    s->titulo[0] = 0;
    if (cab && tam >= 0x7FF0 && rom[0x7FE0] == 'S' && rom[0x7FE1] == 'D' && rom[0x7FE2] == 'S' && rom[0x7FE3] == 'C') {
        uint32_t pn = (uint32_t)(rom[0x7FEC] | rom[0x7FED] << 8);
        if (pn != 0xFFFF && pn < tam) { int k = 0; while (k < 38 && pn + (uint32_t)k < tam && rom[pn + (uint32_t)k] >= 32 && rom[pn + (uint32_t)k] < 127) { s->titulo[k] = (char)rom[pn + (uint32_t)k]; k++; } s->titulo[k] = 0; }
    }
    sms_reinicia(s);
    return 0;
}

/* ---------------------------------------------------------------- un cuadro */
void sms_cuadro(struct sms *s)
{
    struct sms_vdp *d = &s->vdp;
    /* la pausa: un flanco del boton (NMI); en la Game Gear es el Start (puerto 0) */
    int pausa = (s->botones[0] & SMS_PAUSA) != 0;
    if (!s->gg && pausa && !s->pausa_ant) s->ciclo_linea += z80_nmi(&s->z);
    s->pausa_ant = pausa;
    int h = alto_activo(s);
    d->vscroll_cuadro = d->reg[9];
    for (int y = 0; y < s->lineas; y++) {
        d->linea = y;
        if (y <= h) { if (--d->contador < 0) { d->contador = d->reg[10]; d->linea_pend = 1; } }
        else d->contador = d->reg[10];
        if (y == h) d->estado |= 0x80;
        irq(s);
        while (s->ciclo_linea < CICLOS_LINEA) {
            if (s->deco_traza) s->deco_traza(s->deco_ctx, s->z.pc);   /* SOMA_778 */
            int c = z80_paso(&s->z);
            if (c <= 0) c = 4;
            s->ciclo_linea += c; s->ciclos += c;
            psg_avanza(s, c);
        }
        s->ciclo_linea -= CICLOS_LINEA;
        if (y < h && s->destino) sms_linea(s, y);
    }
    if (s->destino) for (int y = h; y < SMS_ALTO; y++) for (int x = 0; x < SMS_ANCHO; x++) s->destino[y * SMS_ANCHO + x] = 0;
    s->cuadros++;
}

/* ---------------------------------------------------------------- partidas guardadas */
#define EST_HASTA ((uint32_t)offsetof(struct sms, pantalla))
uint32_t sms_estado_tam(void) { return 8 + EST_HASTA; }
uint32_t sms_estado_guarda(const struct sms *s, uint8_t *b, uint32_t cap)
{
    uint32_t t = sms_estado_tam();
    if (cap < t) return 0;
    uint32_t m = EST_MAGIA; cp(b, &m, 4); cp(b + 4, &t, 4);
    cp(b + 8, s, EST_HASTA);
    return t;
}
int sms_estado_carga(struct sms *s, const uint8_t *b, uint32_t n)
{
    uint32_t m, t;
    if (n < 8) return -1;
    cp(&m, b, 4); cp(&t, b + 4, 4);
    if (m != EST_MAGIA || t != sms_estado_tam() || n < t) return -1;
    static struct sms tmp;
    cp(&tmp, b + 8, EST_HASTA);
    /* lo que no viene del archivo: la ROM, la salida de sonido y los enganches del Z80 */
    if (tmp.gg != s->gg || tmp.bancos != s->bancos) return -1;
    uint8_t *rom = s->rom; uint32_t rt = s->rom_tam; int frec = s->frec_salida; uint8_t bot[2] = { s->botones[0], s->botones[1] };
    uint32_t *dest = s->destino;
    cp(s, &tmp, EST_HASTA);
    s->rom = rom; s->rom_tam = rt; s->destino = dest; s->botones[0] = bot[0]; s->botones[1] = bot[1];
    s->z.ctx = s; s->z.lee = z_lee; s->z.esc = z_esc; s->z.ent = z_ent; s->z.sal = z_sal;
    s->frec_salida = frec; s->n = 0; s->pos_rs = 0;
    /* saneado: nada fuera de sus tablas */
    for (int i = 0; i < 4; i++) { s->psg_vol[i] &= 15; s->psg_per[i] &= 0x3FF; if (s->psg_cnt[i] < 0 || s->psg_cnt[i] > 0x400) s->psg_cnt[i] = 1; }
    s->psg_ult &= 7; s->psg_ruido &= 7; if (!s->psg_lfsr) s->psg_lfsr = 0x8000;
    s->vdp.dir &= 0x3FFF; s->vdp.codigo &= 3;
    if (s->ciclo_linea < 0 || s->ciclo_linea > CICLOS_LINEA) s->ciclo_linea = 0;
    if (s->lineas != 262 && s->lineas != 313) s->lineas = 262;
    if (s->psg_resto < 0 || s->psg_resto > 16) s->psg_resto = 0;
    if (s->vdp.contador < -1 || s->vdp.contador > 255) s->vdp.contador = 0;
    return 0;
}
