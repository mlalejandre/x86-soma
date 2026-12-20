/* SOMA_716_MEGACD: ver mcd.h */
#include <stddef.h>
#include "mcd.h"

#define EST_MAGIA 0x3144434Du             /* "MCD1" */
#define MCLK_LINEA 3420
#define MCLK_SEG 53693175
#define SUB_MCLK_MIL 4295                 /* milesimas de reloj maestro por ciclo de la CPU secundaria (12,5 MHz) */
#define CICLOS_30US 384                   /* 30,72 us en ciclos de la CPU secundaria */
#define MCLK_SECTOR (MCLK_SEG / 75)
#define RTS 0x4E75
#define RTE 0x4E73
#define NOP 0x4E71

static void cero(void *p, uint32_t n) { uint8_t *b = (uint8_t *)p; for (uint32_t i = 0; i < n; i++) b[i] = 0; }
static void cp(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; for (uint32_t i = 0; i < n; i++) a[i] = b[i]; }
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void pon16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void pon32(uint8_t *p, uint32_t v) { pon16(p, (uint16_t)(v >> 16)); pon16(p + 2, (uint16_t)v); }
static uint8_t bcd(uint32_t v) { return (uint8_t)((v / 10) << 4 | (v % 10)); }
static uint32_t de_bcd(uint32_t v) { return (v >> 4) * 10 + (v & 15); }
static struct mcd *de_md(struct md *m) { return (struct mcd *)(void *)m; }

/* ================================================================ la Word RAM */
static uint32_t w1m(int banco, uint32_t o) { return ((o >> 1) << 2) | (uint32_t)banco << 1 | (o & 1); }   /* 1M: las mitades, por palabras */
static int banco_main(const struct mcd *c) { return c->ret ? 1 : 0; }
static int banco_sub(const struct mcd *c) { return c->ret ? 0 : 1; }
/* la direccion en wram de un byte de la CPU principal ($200000..$23FFFF), o -1 si no es suya */
static int32_t wram_main(const struct mcd *c, uint32_t a)
{
    a &= 0x3FFFF;
    if (!c->modo) return c->ret ? (int32_t)a : -1;
    return (int32_t)w1m(banco_main(c), a & 0x1FFFF);    /* $220000: la imagen de celdas, vista igual que la mitad (no se reordena) */
}

/* ================================================================ la CPU secundaria: su bus */
static void sub_esc8(struct mcd *c, uint32_t a, uint8_t v);
static uint8_t pcm_lee(struct mcd *c, uint32_t a)
{
    uint32_t r = (a >> 1) & 0x1FFF;
    if (a >= 0xFF2000) return c->pcm_ram[((uint32_t)(c->pcm_sel & 15) << 12) | ((a >> 1) & 0xFFF)];
    if (r >= 0x10 && r < 0x20) { const struct mcd_pcm_canal *k = &c->can[(r - 0x10) >> 1]; uint32_t d = k->dir >> 11; return (r & 1) ? (uint8_t)(d >> 8) : (uint8_t)d; }
    return 0;
}
static void pcm_esc(struct mcd *c, uint32_t a, uint8_t v)
{
    if (a >= 0xFF2000) { c->pcm_ram[((uint32_t)(c->pcm_sel & 15) << 12) | ((a >> 1) & 0xFFF)] = v; return; }
    struct mcd_pcm_canal *k = &c->can[c->pcm_sel >> 4 & 7];
    switch ((a >> 1) & 0x1F) {
    case 0: k->env = v; break;
    case 1: k->pan = v; break;
    case 2: k->fd = (uint16_t)((k->fd & 0xFF00) | v); break;
    case 3: k->fd = (uint16_t)((k->fd & 0x00FF) | v << 8); break;
    case 4: k->ls = (uint16_t)((k->ls & 0xFF00) | v); break;
    case 5: k->ls = (uint16_t)((k->ls & 0x00FF) | v << 8); break;
    case 6: k->st = v; break;
    case 7:
        c->pcm_ctrl = v;
        if (v & 0x40) c->pcm_sel = (uint8_t)((c->pcm_sel & 15) | (v & 7) << 4);   /* MOD: el canal */
        else c->pcm_sel = (uint8_t)((c->pcm_sel & 0x70) | (v & 15));              /* el banco de la ventana */
        break;
    case 8:
        for (int i = 0; i < 8; i++) if ((c->pcm_on & (1u << i)) && !(v & (1u << i))) c->can[i].dir = (uint32_t)c->can[i].st << 19;   /* se enciende: desde ST */
        c->pcm_on = v;
        break;
    default: break;
    }
}
static uint16_t letra(const struct mcd *c, int k)                      /* $FF8050 + 2k: 4 puntos de la letra */
{
    uint16_t r = 0;
    for (int i = 0; i < 4; i++) {
        int b = (c->letra_bits >> (15 - k * 4 - i)) & 1;
        r = (uint16_t)(r << 4 | (b ? (c->letra_color >> 4) & 15 : c->letra_color & 15));
    }
    return r;
}
static uint8_t host_lee8(struct mcd *c, int alta);
static uint16_t ga_sub_lee16(struct mcd *c, uint32_t r)
{
    switch (r) {
    case 0x00: return (uint16_t)(c->led << 8 | 1);
    case 0x02: return (uint16_t)(c->wp << 8 | c->pm << 3 | c->modo << 2 | c->dmna << 1 | c->ret);
    case 0x04: return c->cdc_modo;
    case 0x06: return 0;
    case 0x08: { uint16_t h = (uint16_t)(host_lee8(c, 1) << 8); return (uint16_t)(h | host_lee8(c, 0)); }
    case 0x0A: return c->dma_dir;
    case 0x0C: return (uint16_t)(c->cronometro & 0xFFF);
    case 0x0E: return c->comflags;
    case 0x30: return c->temporizador;
    case 0x32: return c->mascara;
    case 0x4C: return c->letra_color;
    case 0x4E: return c->letra_bits;
    case 0x50: case 0x52: case 0x54: case 0x56: return letra(c, (int)(r - 0x50) >> 1);
    default:
        if (r >= 0x10 && r < 0x20) return c->comcmd[(r - 0x10) >> 1];
        if (r >= 0x20 && r < 0x30) return c->comstat[(r - 0x20) >> 1];
        if (r >= 0x58 && r < 0x68) return c->asic[(r - 0x58) >> 1];
        return 0;
    }
}
static void ga_sub_esc8(struct mcd *c, uint32_t r, uint8_t v)
{
    switch (r) {
    case 0x00: c->led = v; return;
    case 0x03:
        c->pm = (uint8_t)((v >> 3) & 3); c->modo = (uint8_t)((v >> 2) & 1);
        if (c->modo) { c->ret = (uint8_t)(v & 1); c->dmna = 0; }        /* 1M: RET cambia las mitades */
        else if (v & 1) { c->ret = 1; c->dmna = 0; }                     /* 2M: se la devuelve a la principal */
        return;
    case 0x04: c->cdc_modo = (uint16_t)((c->cdc_modo & 0x00FF) | (v & 7) << 8); return;   /* DD; borra DSR y EDT */
    case 0x05: c->cdc_modo = (uint16_t)((c->cdc_modo & 0xFF00) | (v & 15)); return;
    case 0x0C: case 0x0D: c->cronometro = 0; return;
    case 0x0F: c->comflags = (uint16_t)((c->comflags & 0xFF00) | v); return;
    case 0x31: c->temporizador = v; c->tim_cont = v; return;
    case 0x33: c->mascara = (uint8_t)(v & 0x7E); c->pend &= c->mascara; return;
    case 0x4D: c->letra_color = v; return;
    default: break;
    }
    if (r >= 0x20 && r < 0x30) { uint16_t *s = &c->comstat[(r - 0x20) >> 1]; *s = (r & 1) ? (uint16_t)((*s & 0xFF00) | v) : (uint16_t)((*s & 0xFF) | v << 8); }
}
static void ga_sub_esc16(struct mcd *c, uint32_t r, uint16_t v)
{
    switch (r) {
    case 0x04: c->cdc_modo = (uint16_t)((v & 0x070F)); return;
    case 0x0A: c->dma_dir = v; return;
    case 0x4C: c->letra_color = (uint16_t)(v & 0xFF); return;
    case 0x4E: c->letra_bits = v; return;
    default: break;
    }
    if (r >= 0x20 && r < 0x30) { c->comstat[(r - 0x20) >> 1] = v; return; }
    if (r >= 0x58 && r < 0x68) {
        int i = (int)(r - 0x58) >> 1;
        c->asic[i] = i == 0 ? (uint16_t)((c->asic[0] & 0x8000) | (v & 7)) : v;
        if (i == 7) mcd_asic(c);                                         /* la base de los vectores: empieza a dibujar */
        return;
    }
    ga_sub_esc8(c, r, (uint8_t)(v >> 8)); ga_sub_esc8(c, r | 1, (uint8_t)v);
}
uint8_t mcd_sub_lee8(struct mcd *c, uint32_t a)
{
    a &= 0xFFFFFF;
    if (a < 0x80000) return c->prg[a];
    if (a < 0xC0000) {
        if (!c->modo) return c->ret ? 0xFF : c->wram[a & 0x3FFFF];
        uint32_t o = a & 0x3FFFF; uint8_t b = c->wram[w1m(banco_sub(c), o >> 1)];   /* 1M: la imagen de puntos, un punto por byte */
        return (uint8_t)((o & 1) ? b & 15 : b >> 4);
    }
    if (a < 0xE0000) return c->modo ? c->wram[w1m(banco_sub(c), a & 0x1FFFF)] : 0xFF;
    if (a >= 0xFE0000 && a < 0xFF0000) return (a & 1) ? c->bram[(a >> 1) & (MCD_BRAM - 1)] : 0xFF;
    if (a >= 0xFF0000 && a < 0xFF8000) return (a & 1) ? pcm_lee(c, a) : 0;
    if (a >= 0xFF8000) { uint16_t w = ga_sub_lee16(c, a & 0x1FE); return (a & 1) ? (uint8_t)w : (uint8_t)(w >> 8); }
    return 0xFF;
}
uint16_t mcd_sub_lee16(struct mcd *c, uint32_t a)
{
    a &= 0xFFFFFE;
    if (a < 0x80000) return (uint16_t)(c->prg[a] << 8 | c->prg[a + 1]);
    if (a >= 0xFF8000) return ga_sub_lee16(c, a & 0x1FE);
    return (uint16_t)(mcd_sub_lee8(c, a) << 8 | mcd_sub_lee8(c, a + 1));
}
static void punto(struct mcd *c, uint32_t i, int bajo, uint8_t v)     /* escribe un punto (nibble) con el modo de prioridad */
{
    uint8_t *b = &c->wram[i]; uint8_t ahora = (uint8_t)(bajo ? *b & 15 : *b >> 4);
    v &= 15;
    if (c->pm == 1 && ahora) return;                                     /* por debajo: solo donde no hay nada */
    if (c->pm == 2 && !v) return;                                        /* por encima: el 0 no tapa */
    *b = bajo ? (uint8_t)((*b & 0xF0) | v) : (uint8_t)((*b & 0x0F) | v << 4);
}
static void sub_esc8(struct mcd *c, uint32_t a, uint8_t v)
{
    a &= 0xFFFFFF;
    if (a < 0x80000) { if (a >= (uint32_t)c->wp * 0x200u) c->prg[a] = v; return; }
    if (a < 0xC0000) {
        if (!c->modo) { if (!c->ret) c->wram[a & 0x3FFFF] = v; return; }
        uint32_t o = a & 0x3FFFF; punto(c, w1m(banco_sub(c), o >> 1), (int)(o & 1), v);
        return;
    }
    if (a < 0xE0000) { if (c->modo) c->wram[w1m(banco_sub(c), a & 0x1FFFF)] = v; return; }
    if (a >= 0xFE0000 && a < 0xFF0000) { if (a & 1) { c->bram[(a >> 1) & (MCD_BRAM - 1)] = v; c->bram_sucia = 1; } return; }
    if (a >= 0xFF0000 && a < 0xFF8000) { if (a & 1) pcm_esc(c, a, v); return; }
    if (a >= 0xFF8000) ga_sub_esc8(c, a & 0x1FF, v);
}
void mcd_sub_esc8(struct mcd *c, uint32_t a, uint8_t v) { sub_esc8(c, a, v); }
void mcd_sub_esc16(struct mcd *c, uint32_t a, uint16_t v)
{
    a &= 0xFFFFFE;
    if (a >= 0xFF8000) { ga_sub_esc16(c, a & 0x1FE, v); return; }
    if ((a >= 0xFF0000 && a < 0xFF8000) || (a >= 0xFE0000 && a < 0xFF0000)) { sub_esc8(c, a | 1, (uint8_t)v); return; }
    if (a >= 0x80000 && a < 0xC0000 && c->modo) { sub_esc8(c, a, (uint8_t)(v >> 8)); sub_esc8(c, a + 1, (uint8_t)v); return; }
    sub_esc8(c, a, (uint8_t)(v >> 8)); sub_esc8(c, a + 1, (uint8_t)v);
}
static uint32_t sub_lee32(struct mcd *c, uint32_t a) { return (uint32_t)mcd_sub_lee16(c, a) << 16 | mcd_sub_lee16(c, a + 2); }
static void sub_esc32(struct mcd *c, uint32_t a, uint32_t v) { mcd_sub_esc16(c, a, (uint16_t)(v >> 16)); mcd_sub_esc16(c, a + 2, (uint16_t)v); }

/* ================================================================ el CD: los sectores del CDC */
static const uint8_t *sector(const struct mcd *c, uint32_t lba) { return disco_datos(&c->disco, lba); }
static uint32_t cabecera(uint32_t lba)                                   /* MM SS FF y el modo 1, en BCD */
{
    uint32_t f = lba + 150;
    return (uint32_t)bcd(f / 4500) << 24 | (uint32_t)bcd(f / 75 % 60) << 16 | (uint32_t)bcd(f % 75) << 8 | 1;
}
static uint8_t host_lee8(struct mcd *c, int alta)
{
    uint32_t dd = (c->cdc_modo >> 8) & 7;
    if (!c->hay_actual || (dd != 2 && dd != 3) || c->host_pos >= 2048) return 0;
    const uint8_t *s = sector(c, c->actual);
    uint8_t v = s ? s[c->host_pos + (alta ? 0 : 1)] : 0;
    if (!alta) {
        c->host_pos += 2;
        if (c->host_pos >= 2048) c->cdc_modo = (uint16_t)((c->cdc_modo & ~0x4000) | 0x8000);   /* EDT */
    }
    return v;
}
static void dma_sector(struct mcd *c)                                    /* el CDC le pasa el sector a su destino */
{
    const uint8_t *s = sector(c, c->actual);
    uint32_t dd = (c->cdc_modo >> 8) & 7;
    if (dd == 2 || dd == 3) { c->host_pos = 0; c->cdc_modo = (uint16_t)((c->cdc_modo & ~0x8000) | 0x4000); return; }   /* DSR */
    for (uint32_t i = 0; s && i < 2048; i++) {
        if (dd == 4) c->pcm_ram[((uint32_t)(c->pcm_sel & 15) << 12) | ((((uint32_t)c->dma_dir << 2) + i) & 0xFFF)] = s[i];
        else if (dd == 5) { uint32_t d = (((uint32_t)c->dma_dir << 3) + i) & 0x7FFFF; if (d >= (uint32_t)c->wp * 0x200u) c->prg[d] = s[i]; }
        else if (dd == 7) {
            uint32_t d = ((uint32_t)c->dma_dir << 3) + i;
            if (!c->modo) c->wram[d & 0x3FFFF] = s[i]; else c->wram[w1m(banco_sub(c), d & 0x1FFFF)] = s[i];
        }
    }
    c->dma_dir = (uint16_t)(c->dma_dir + (dd == 4 ? 2048 / 4 : 2048 / 8));
    c->cdc_modo = (uint16_t)((c->cdc_modo & ~0x4000) | 0x8000);        /* EDT */
}
static void cd_lee(struct mcd *c, uint32_t lba, uint32_t n)
{
    c->leyendo = 1; c->lba = lba; c->quedan = n; c->fifo_n = 0; c->hay_actual = 0; c->cd_acum = 0; c->sonando = 0;
}
static void cd_tiempo(struct mcd *c)                                    /* una linea: los sectores que van llegando */
{
    if (!c->leyendo) return;
    c->cd_acum += MCLK_LINEA;
    while (c->cd_acum >= MCLK_SECTOR && c->quedan && c->fifo_n < MCD_FIFO) {
        c->cd_acum -= MCLK_SECTOR;
        if (!sector(c, c->lba)) { c->leyendo = 0; break; }
        c->fifo[c->fifo_n++] = c->lba++; c->quedan--;
        if (c->mascara & 0x20) c->pend |= 0x20;                         /* INT5: el CDC tiene un sector */
    }
    if (c->cd_acum > MCLK_SECTOR) c->cd_acum = MCLK_SECTOR;
    if (!c->quedan) c->leyendo = 0;
}

/* ---------------------------------------------------------------- el CD de audio */
static int pista_idx(const struct mcd *c, uint32_t t) { for (int i = 0; i < c->disco.n; i++) if (c->disco.p[i].num == t) return i; return -1; }
static void toca(struct mcd *c, uint32_t t, int modo)                   /* 0: hasta el final del disco; 1: una vez; 2: repite */
{
    int i = pista_idx(c, t);
    if (i < 0 || c->disco.p[i].tipo != DP_AUDIO) { c->sonando = 0; return; }
    c->leyendo = 0;
    c->sonando = 1; c->pausa = 0; c->bucle = modo == 2; c->pista = (uint8_t)t;
    c->cd_ini = c->cd_lba = c->disco.p[i].lba; c->cd_m = 0;
    c->cd_hasta = modo == 0 ? c->disco.fin : c->disco.p[i].lba + c->disco.p[i].sectores;
}
static void cd_audio(struct mcd *c, int64_t mclk)
{
    c->cdda_acum += 44100ll * mclk;
    int n = (int)(c->cdda_acum / MCLK_SEG);
    c->cdda_acum -= (int64_t)n * MCLK_SEG;
    if (n > MCD_CDDA_MAX) n = MCD_CDDA_MAX;
    c->cdda_n = n;
    for (int i = 0; i < n; i++) {
        int16_t l = 0, r = 0;
        if (c->sonando && !c->pausa) {
            if (c->cd_lba >= c->cd_hasta) { if (c->bucle) { c->cd_lba = c->cd_ini; c->cd_m = 0; } else c->sonando = 0; }
            const uint8_t *s = c->sonando ? disco_audio(&c->disco, c->cd_lba) : 0;
            if (s) {
                int32_t vl = (int16_t)(s[c->cd_m * 4] | s[c->cd_m * 4 + 1] << 8), vr = (int16_t)(s[c->cd_m * 4 + 2] | s[c->cd_m * 4 + 3] << 8);
                l = (int16_t)(vl * c->fader / 0x400); r = (int16_t)(vr * c->fader / 0x400);
            }
            if (c->sonando && ++c->cd_m == 588) { c->cd_m = 0; c->cd_lba++; int k = disco_pista(&c->disco, c->cd_lba); if (k >= 0) c->pista = c->disco.p[k].num; }
        }
        c->cdda[i * 2] = l; c->cdda[i * 2 + 1] = r;
    }
}

/* ---------------------------------------------------------------- el PCM */
void mcd_pcm_muestra(struct mcd *c, int16_t *ol, int16_t *or_)
{
    int32_t l = 0, r = 0;
    if (c->pcm_ctrl & 0x80) {
        for (int i = 0; i < 8; i++) {
            if (c->pcm_on & (1u << i)) continue;
            struct mcd_pcm_canal *k = &c->can[i];
            uint8_t d = c->pcm_ram[(k->dir >> 11) & 0xFFFF];
            if (d == 0xFF) { k->dir = (uint32_t)k->ls << 11; d = c->pcm_ram[k->ls]; if (d == 0xFF) continue; }
            int32_t v = (d & 0x80) ? (int32_t)(d & 0x7F) : -(int32_t)(d & 0x7F);   /* signo y magnitud: el bit 7 es el +' */
            v *= k->env;
            l += v * (k->pan & 15) >> 5; r += v * (k->pan >> 4) >> 5;
            k->dir = (k->dir + k->fd) & 0x7FFFFFF;
        }
    }
    *ol = (int16_t)(l > 32767 ? 32767 : l < -32768 ? -32768 : l);
    *or_ = (int16_t)(r > 32767 ? 32767 : r < -32768 ? -32768 : r);
}
static void pcm_cuadro(struct mcd *c, int64_t mclk)
{
    c->pcm_acum += 32552ll * mclk;
    int n = (int)(c->pcm_acum / MCLK_SEG);
    c->pcm_acum -= (int64_t)n * MCLK_SEG;
    if (n > MCD_PCM_MAX) n = MCD_PCM_MAX;
    c->pcm_n = n;
    for (int i = 0; i < n; i++) mcd_pcm_muestra(c, &c->pcm_buf[i * 2], &c->pcm_buf[i * 2 + 1]);
}

/* ---------------------------------------------------------------- el procesador de graficos */
void mcd_asic(struct mcd *c)
{
    if (c->modo || c->ret) { c->asic[0] &= 0x7FFF; return; }           /* trabaja en la Word RAM de 2M, de la secundaria */
    int rpt = c->asic[0] & 1, s32 = (c->asic[0] >> 1) & 1, grande = (c->asic[0] >> 2) & 1;
    uint32_t mapa = ((uint32_t)c->asic[1] << 2) & 0x3FFFF, img = ((uint32_t)c->asic[3] << 2) & 0x3FFFF, tv = ((uint32_t)c->asic[7] << 2) & 0x3FFFF;
    int vceldas = (c->asic[2] & 0x1F) + 1, xoff = c->asic[4] & 7, yoff = (c->asic[4] >> 3) & 7;
    int ancho = c->asic[5] & 0x1FF, lineas = c->asic[6] & 0xFF;
    int S = s32 ? 32 : 16, M = grande ? 4096 : 256, por_fila = M / S;
    for (int l = 0; l < lineas; l++) {
        const uint8_t *v = &c->wram[(tv + (uint32_t)l * 8) & 0x3FFFC];
        int32_t x = (int32_t)(uint32_t)(v[0] << 8 | v[1]) << 8, y = (int32_t)(uint32_t)(v[2] << 8 | v[3]) << 8;
        int32_t dx = (int16_t)(v[4] << 8 | v[5]), dy = (int16_t)(v[6] << 8 | v[7]);
        for (int d = 0; d < ancho; d++) {
            int px = (x >> 11) & 0xFFFF, py = (y >> 11) & 0xFFFF; uint8_t col = 0;
            if (rpt) { px &= M - 1; py &= M - 1; }
            if (px < M && py < M) {
                uint32_t e = mapa + (uint32_t)((py / S) * por_fila + px / S) * 2;
                uint16_t ent = (uint16_t)(c->wram[e & 0x3FFFF] << 8 | c->wram[(e + 1) & 0x3FFFF]);
                uint32_t num = ent & 0x7FF; if (s32) num &= ~3u;
                if (num) {
                    int sx = px % S, sy = py % S, t;
                    if (ent & 0x8000) sx = S - 1 - sx;                      /* volteo horizontal */
                    switch ((ent >> 13) & 3) {                              /* giro de 90, 180 y 270 grados */
                    case 1: t = sx; sx = sy; sy = S - 1 - t; break;
                    case 2: sx = S - 1 - sx; sy = S - 1 - sy; break;
                    case 3: t = sx; sx = S - 1 - sy; sy = t; break;
                    default: break;
                    }
                    uint32_t celda = (uint32_t)((sx >> 3) * (S >> 3) + (sy >> 3));
                    uint8_t b = c->wram[(num * 128 + celda * 32 + (uint32_t)(sy & 7) * 4 + (uint32_t)(sx & 7) / 2) & 0x3FFFF];
                    col = (uint8_t)((sx & 1) ? b & 15 : b >> 4);
                }
            }
            int bx = d + xoff, by = l + yoff;
            uint32_t a = img + (uint32_t)(((bx >> 3) * vceldas + (by >> 3)) * 32 + (by & 7) * 4 + (bx & 7) / 2);
            punto(c, a & 0x3FFFF, bx & 1, col);
            x += dx; y += dy;
        }
    }
    c->asic[6] = (uint16_t)(c->asic[6] & 0xFF00);
    c->asic[0] &= 0x7FFF;
    if (c->mascara & 2) c->pend |= 2;                                    /* INT1: la imagen esta hecha */
}

/* ================================================================ la BIOS de SOMA en la CPU secundaria */
static void bios_sub_monta(struct mcd *c)
{
    uint8_t *p = c->prg;
    cero(p, 0x6000);
    pon32(p, 0x5E80); pon32(p + 4, SB_ARRANQUE);
    for (uint32_t v = 2; v < 64; v++) pon32(p + v * 4, SB_RTE);
    static const uint16_t ERR[10] = { 0x5F40, 0x5F40, 0x5F46, 0x5F4C, 0x5F52, 0x5F58, 0x5F5E, 0x5F64, 0x5F6A, 0x5F70 };   /* vectores 2..11 */
    for (int v = 2; v < 12; v++) pon32(p + v * 4, ERR[v - 2]);
    for (int n = 1; n <= 7; n++) pon32(p + (uint32_t)(24 + n) * 4, 0x5F76u + (uint32_t)(n - 1) * 6);
    for (int n = 0; n < 16; n++) pon32(p + (uint32_t)(32 + n) * 4, 0x5FA0u + (uint32_t)n * 6);
    /* la tabla de saltos ($5F0A...): JMP a lo de la BIOS */
    for (uint32_t a = 0x5F0A; a < 0x6000; a += 6) { pon16(p + a, 0x4EF9); pon32(p + a + 2, SB_RTE); }
    pon32(p + 0x5F0A + 2, SB_RTS); pon32(p + 0x5F10 + 2, SB_VSYNC); pon32(p + 0x5F16 + 2, SB_BURAM); pon32(p + 0x5F1C + 2, SB_CDBOOT);
    pon32(p + 0x5F22 + 2, SB_CDBIOS);
    for (int k = 0; k < 4; k++) pon32(p + 0x5F28 + (uint32_t)k * 6 + 2, c->sp_usercall[k] ? c->sp_usercall[k] : SB_RTS);
    pon32(p + 0x5F7C + 2, SB_INT2);                                       /* _LEVEL2: la de la BIOS, que llama a _USERCALL2 */
    /* el arranque: _USERCALL0 y luego _USERCALL1 para siempre */
    static const uint16_t ARR[] = { NOP, 0x4EB8, 0x5F28, 0x46FC, 0x2000, 0x4EB8, 0x5F2E, 0x60FA };
    for (unsigned i = 0; i < sizeof ARR / 2; i++) pon16(p + SB_ARRANQUE + i * 2, ARR[i]);
    static const uint16_t INT2[] = { 0x48E7, 0xFFFE, NOP, 0x4EB8, 0x5F34, 0x4CDF, 0x7FFF, RTE };
    for (unsigned i = 0; i < sizeof INT2 / 2; i++) pon16(p + SB_INT2 + i * 2, INT2[i]);
    pon16(p + SB_RTE, RTE); pon16(p + SB_RTS, RTS);
    pon16(p + SB_CDBIOS, RTS); pon16(p + SB_BURAM, RTS); pon16(p + SB_CDBOOT, RTS);
    static const uint16_t VS[] = { 0x4238, 0x5E9F, 0x4A38, 0x5E9F, 0x67FA, RTS };   /* espera a la siguiente INT2 */
    for (unsigned i = 0; i < sizeof VS / 2; i++) pon16(p + SB_VSYNC + i * 2, VS[i]);
}
static void acarreo(struct m68k *k, int si) { k->sr = (uint16_t)(si ? k->sr | 1 : k->sr & ~1u); }
static void estado_cd(struct mcd *c)                                    /* la tabla de CDBSTAT ($5E80) */
{
    uint8_t *t = &c->prg[0x5E80];
    uint16_t st = c->leyendo || c->fifo_n ? 0x0100 : c->sonando ? (c->pausa ? 0x0500 : 0x0100) : 0x0000;
    pon16(t, st); pon16(t + 2, (uint16_t)(c->led & 3) << 8);
    uint32_t lba = c->sonando ? c->cd_lba : c->lba, f = lba + 150;
    int i = disco_pista(&c->disco, lba), rel = i >= 0 ? (int)(lba - c->disco.p[i].lba) : 0;
    t[4] = c->sonando && !c->pausa ? 1 : c->leyendo ? 1 : 0; t[5] = 0; t[6] = 0;
    t[7] = bcd(i >= 0 ? c->disco.p[i].num : 0);
    t[8] = bcd(f / 4500); t[9] = bcd(f / 75 % 60); t[10] = bcd(f % 75); t[11] = 0;
    t[12] = bcd((uint32_t)rel / 4500); t[13] = bcd((uint32_t)rel / 75 % 60); t[14] = bcd((uint32_t)rel % 75); t[15] = 0;
    t[16] = bcd(c->disco.n ? c->disco.p[0].num : 1); t[17] = bcd(c->disco.n ? c->disco.p[c->disco.n - 1].num : 1);
    t[18] = 0; t[19] = (uint8_t)(i >= 0 && c->disco.p[i].tipo != DP_AUDIO ? 4 : 0);
    pon32(t + 20, 0xFFFFFFFFu);
    pon32(t + 24, (uint32_t)0x400 << 16 | (uint32_t)c->fader);
    pon32(t + 28, cabecera(lba));
}
static void cdbios(struct mcd *c)
{
    struct m68k *k = &c->sub;
    uint32_t a0 = k->a[0];
    acarreo(k, 0);
    switch (k->d[0] & 0xFFFF) {
    case 0x02: c->sonando = 0; break;                                       /* MSCSTOP */
    case 0x03: c->pausa = 1; break;                                         /* MSCPAUSEON */
    case 0x04: c->pausa = 0; break;
    case 0x08: c->leyendo = 0; break;                                       /* ROMPAUSEON */
    case 0x09: if (c->quedan) c->leyendo = 1; break;
    case 0x10: { uint8_t t0 = mcd_sub_lee8(c, a0); if (t0 & 0x80) toca(c, t0 & 0x7F, 0); break; }   /* DRVINIT */
    case 0x11: toca(c, mcd_sub_lee16(c, a0), 0); break;                     /* MSCPLAY */
    case 0x12: toca(c, mcd_sub_lee16(c, a0), 1); break;                     /* MSCPLAY1 */
    case 0x13: toca(c, mcd_sub_lee16(c, a0), 2); break;                     /* MSCPLAYR */
    case 0x14: {                                                            /* MSCPLAYT: mm:ss:ff:00 */
        uint32_t t = sub_lee32(c, a0), f = (de_bcd(t >> 24) * 60 + de_bcd((t >> 16) & 0xFF)) * 75 + de_bcd((t >> 8) & 0xFF);
        int i = disco_pista(&c->disco, f >= 150 ? f - 150 : 0);
        if (i >= 0 && c->disco.p[i].tipo == DP_AUDIO) { toca(c, c->disco.p[i].num, 0); c->cd_lba = f - 150; }
        break; }
    case 0x15: case 0x19: toca(c, mcd_sub_lee16(c, a0), 1); c->pausa = 1; break;   /* MSCSEEK: alli, en pausa */
    case 0x17: cd_lee(c, sub_lee32(c, a0), 0xFFFFFFFFu); break;             /* ROMREAD */
    case 0x18: c->leyendo = 0; c->lba = sub_lee32(c, a0); c->fifo_n = 0; break;   /* ROMSEEK */
    case 0x20: cd_lee(c, sub_lee32(c, a0), sub_lee32(c, a0 + 4)); break;   /* ROMREADN */
    case 0x21: { uint32_t i0 = sub_lee32(c, a0), i1 = sub_lee32(c, a0 + 4); cd_lee(c, i0, i1 >= i0 ? i1 - i0 + 1 : 1); break; }   /* ROMREADE */
    case 0x80: break;                                                       /* CDBCHK: siempre hecho */
    case 0x81: estado_cd(c); k->a[0] = 0x5E80; break;                       /* CDBSTAT */
    case 0x83: {                                                            /* CDBTOCREAD */
        int i = pista_idx(c, k->d[1] & 0xFF);
        if (i < 0) { acarreo(k, 1); break; }
        uint32_t f = c->disco.p[i].lba + 150;
        k->d[0] = (uint32_t)bcd(f / 4500) << 24 | (uint32_t)bcd(f / 75 % 60) << 16 | (uint32_t)bcd(f % 75) << 8 | bcd(c->disco.p[i].num);
        k->d[1] = (k->d[1] & ~0xFFu) | (c->disco.p[i].tipo == DP_AUDIO ? 0x00u : 0xFFu);
        break; }
    case 0x85: if (!(k->d[1] & 0x8000)) c->fader = (int)(k->d[1] & 0x7FF) > 0x400 ? 0x400 : (int)(k->d[1] & 0x7FF); break;   /* FDRSET */
    case 0x86: { int v = (int)((k->d[1] >> 16) & 0x7FF); c->fader = v > 0x400 ? 0x400 : v; break; }   /* FDRCHG */
    case 0x87: case 0x88: if (c->quedan) c->leyendo = 1; break;            /* CDCSTART */
    case 0x89: c->leyendo = 0; c->fifo_n = 0; c->hay_actual = 0; break;    /* CDCSTOP */
    case 0x8A: acarreo(k, c->fifo_n == 0); break;                           /* CDCSTAT */
    case 0x8B:                                                              /* CDCREAD */
        if (!c->fifo_n) { acarreo(k, 1); break; }
        c->actual = c->fifo[0]; for (int i = 1; i < c->fifo_n; i++) c->fifo[i - 1] = c->fifo[i];
        c->fifo_n--; c->hay_actual = 1;
        k->d[0] = cabecera(c->actual);
        dma_sector(c);
        break;
    case 0x8C: {                                                            /* CDCTRN */
        const uint8_t *s = c->hay_actual ? sector(c, c->actual) : 0;
        if (!s) { acarreo(k, 1); break; }
        uint32_t d = k->a[0];
        for (uint32_t i = 0; i < 2048; i++) sub_esc8(c, d + i, s[i]);
        if (k->a[1]) sub_esc32(c, k->a[1], cabecera(c->actual));
        k->a[0] = d + 2048; k->a[1] += 4;
        c->cdc_modo = (uint16_t)((c->cdc_modo & ~0x4000) | 0x8000);
        break; }
    case 0x8D: c->hay_actual = 0; break;                                    /* CDCACK */
    case 0x95: c->led = (uint8_t)k->d[1]; break;                            /* LEDSET */
    default: break;                                                         /* subcodigos, Wondermega...: nada */
    }
}
/* ---------------------------------------------------------------- la memoria de partidas (_BURAM), en un formato de SOMA */
#define BR_DIR 16
#define BR_MAX 48
#define BR_DATOS 1024
#define BR_BLOQUES ((MCD_BRAM - BR_DATOS) / 64)
static int br_ok(const struct mcd *c) { const uint8_t *b = c->bram; return b[0] == 'S' && b[1] == 'O' && b[2] == 'M' && b[3] == 'A' && b[4] == 'B' && b[5] == 'R' && b[6] == 'A' && b[7] == 'M'; }
static void br_formatea(struct mcd *c) { cero(c->bram, MCD_BRAM); cp(c->bram, "SOMABRAM", 8); c->bram_sucia = 1; }
static uint8_t *br_ent(struct mcd *c, int i) { return &c->bram[BR_DIR + i * 16]; }
static int br_usados(struct mcd *c) { int n = 0; for (int i = 0; i < BR_MAX; i++) if (br_ent(c, i)[0]) n += br_ent(c, i)[12] << 8 | br_ent(c, i)[13]; return n; }
static int br_busca(struct mcd *c, uint32_t nombre, int comodin)
{
    uint8_t nm[11]; for (int j = 0; j < 11; j++) nm[j] = mcd_sub_lee8(c, nombre + (uint32_t)j);
    for (int i = 0; i < BR_MAX; i++) {
        uint8_t *e = br_ent(c, i); if (!e[0]) continue;
        int ok = 1; for (int j = 0; j < 11 && ok; j++) { if (comodin && (nm[j] == '*' || !nm[j])) break; if (e[j] != nm[j]) ok = 0; }
        if (ok) return i;
    }
    return -1;
}
static void br_compacta(struct mcd *c)                                   /* los datos de los archivos, seguidos, en el orden del directorio */
{
    static uint8_t t[MCD_BRAM]; uint32_t p = 0;
    for (int i = 0; i < BR_MAX; i++) {
        uint8_t *e = br_ent(c, i); if (!e[0]) continue;
        uint32_t n = (uint32_t)(e[12] << 8 | e[13]) * 64, o = (uint32_t)(e[14] << 8 | e[15]) * 64;
        if (BR_DATOS + o + n > MCD_BRAM || p + n > MCD_BRAM - BR_DATOS) { e[0] = 0; continue; }
        cp(t + p, c->bram + BR_DATOS + o, n); pon16(e + 14, (uint16_t)(p / 64)); p += n;
    }
    cp(c->bram + BR_DATOS, t, MCD_BRAM - BR_DATOS);
}
static void buram(struct mcd *c)
{
    struct m68k *k = &c->sub; uint32_t a0 = k->a[0], a1 = k->a[1];
    acarreo(k, 0);
    if (!br_ok(c)) br_formatea(c);
    switch (k->d[0] & 0xFFFF) {
    case 0: k->d[0] = (k->d[0] & 0xFFFF0000u) | MCD_BRAM / 1024; k->d[1] = 0; break;   /* BRMINIT */
    case 1: { int n = 0; for (int i = 0; i < BR_MAX; i++) if (br_ent(c, i)[0]) n++;   /* BRMSTAT */
        k->d[0] = (k->d[0] & 0xFFFF0000u) | (uint32_t)(BR_BLOQUES - br_usados(c)); k->d[1] = (k->d[1] & 0xFFFF0000u) | (uint32_t)n; break; }
    case 2: case 3: case 8: {                                               /* BRMSERCH, BRMREAD, BRMVERIFY */
        int i = br_busca(c, a0, 0); if (i < 0) { acarreo(k, 1); k->d[0] &= 0xFFFF0000u; break; }
        uint8_t *e = br_ent(c, i); uint32_t bl = (uint32_t)(e[12] << 8 | e[13]), o = BR_DATOS + (uint32_t)(e[14] << 8 | e[15]) * 64;
        uint32_t n = bl * (e[11] ? 0x20u : 0x40u);
        if ((k->d[0] & 0xFFFF) == 3) for (uint32_t j = 0; j < n && o + j < MCD_BRAM; j++) sub_esc8(c, a1 + j, c->bram[o + j]);
        if ((k->d[0] & 0xFFFF) == 8) { for (uint32_t j = 0; j < n && o + j < MCD_BRAM; j++) if (mcd_sub_lee8(c, a1 + j) != c->bram[o + j]) { acarreo(k, 1); k->d[0] = 0xFFFF; return; } }
        k->d[0] = (k->d[0] & 0xFFFF0000u) | bl; k->d[1] = (k->d[1] & ~0xFFu) | (e[11] ? 0xFFu : 0u);
        break; }
    case 4: {                                                               /* BRMWRITE */
        int i = br_busca(c, a0, 0);
        if (i >= 0) br_ent(c, i)[0] = 0;
        br_compacta(c);
        uint8_t flag = mcd_sub_lee8(c, a0 + 11); uint32_t bl = mcd_sub_lee16(c, a0 + 12);
        int libre = -1; for (int j = 0; j < BR_MAX && libre < 0; j++) if (!br_ent(c, j)[0]) libre = j;
        uint32_t usados = (uint32_t)br_usados(c);
        if (libre < 0 || !bl || usados + bl > BR_BLOQUES) { acarreo(k, 1); break; }
        uint8_t *e = br_ent(c, libre);
        for (int j = 0; j < 11; j++) e[j] = mcd_sub_lee8(c, a0 + (uint32_t)j);
        e[11] = flag; pon16(e + 12, (uint16_t)bl); pon16(e + 14, (uint16_t)usados);
        uint32_t n = bl * (flag ? 0x20u : 0x40u), o = BR_DATOS + usados * 64;
        for (uint32_t j = 0; j < n && o + j < MCD_BRAM; j++) c->bram[o + j] = mcd_sub_lee8(c, a1 + j);
        c->bram_sucia = 1;
        break; }
    case 5: { int i = br_busca(c, a0, 0); if (i < 0) { acarreo(k, 1); break; } br_ent(c, i)[0] = 0; br_compacta(c); c->bram_sucia = 1; break; }   /* BRMDEL */
    case 6: br_formatea(c); break;                                         /* BRMFORMAT */
    case 7: {                                                               /* BRMDIR */
        uint32_t salta = k->d[1] >> 16, cabe = k->d[1] & 0xFFFF, n = 0, vistos = 0;
        for (int i = 0; i < BR_MAX; i++) {
            uint8_t *e = br_ent(c, i); if (!e[0]) continue;
            uint8_t nm[11]; for (int j = 0; j < 11; j++) nm[j] = mcd_sub_lee8(c, a0 + (uint32_t)j);
            int ok = 1; for (int j = 0; j < 11 && ok; j++) { if (nm[j] == '*' || !nm[j]) break; if (e[j] != nm[j]) ok = 0; }
            if (!ok || vistos++ < salta) continue;
            if (n >= cabe) { acarreo(k, 1); break; }
            for (int j = 0; j < 16; j++) sub_esc8(c, a1 + n * 16 + (uint32_t)j, e[j]);
            n++;
        }
        break; }
    default: break;
    }
}

/* ================================================================ la CPU secundaria: enganches y tiempo */
static int bios_sub(struct mcd *c, uint32_t pc, uint16_t *op)           /* una entrada de la BIOS que se esta leyendo para ejecutar */
{
    switch (pc) {
    case SB_ARRANQUE: c->mascara = 0x04; c->sub_arrancada = 1; *op = NOP; return 1;   /* la INT2, abierta */
    case SB_INT2 + 4: c->prg[0x5E9F] = 1; *op = NOP; return 1;              /* la VSYNC de _WAITVSYNC */
    case SB_CDBIOS: cdbios(c); *op = RTS; return 1;
    case SB_BURAM: buram(c); *op = RTS; return 1;
    case SB_CDBOOT: acarreo(&c->sub, 0); *op = RTS; return 1;
    default: return 0;
    }
}
static uint8_t s_lee8(void *x, uint32_t a) { return mcd_sub_lee8((struct mcd *)x, a); }
static uint16_t s_lee16(void *x, uint32_t a)
{
    struct mcd *c = (struct mcd *)x; uint16_t op;
    if (a < SB_FIN && a == (c->sub.pc & 0xFFFFFF) && bios_sub(c, a, &op)) return op;
    return mcd_sub_lee16(c, a);
}
static void s_esc8(void *x, uint32_t a, uint8_t v) { sub_esc8((struct mcd *)x, a, v); }
static void s_esc16(void *x, uint32_t a, uint16_t v) { mcd_sub_esc16((struct mcd *)x, a, v); }
static void s_ack(void *x, int nivel) { struct mcd *c = (struct mcd *)x; if (nivel > 0 && nivel < 8) c->pend &= (uint8_t)~(1u << nivel); }
static int sub_nivel(const struct mcd *c) { uint8_t p = c->pend & c->mascara; for (int n = 6; n >= 1; n--) if (p & (1u << n)) return n; return 0; }
static void sub_corre(struct mcd *c, int64_t hasta_mclk)
{
    int64_t hasta = hasta_mclk * 1000;
    if (!c->sres || c->sbrq) { if (c->sub_t < hasta) c->sub_t = hasta; return; }
    int guarda = 0;
    while (c->sub_t < hasta && guarda++ < 100000) {
        c->sub.ipl = sub_nivel(c);
        int k = m68k_paso(&c->sub);
        c->sub_t += (int64_t)k * SUB_MCLK_MIL;
        c->crono_ciclos += k;
        while (c->crono_ciclos >= CICLOS_30US) {
            c->crono_ciclos -= CICLOS_30US;
            c->cronometro = (uint16_t)((c->cronometro + 1) & 0xFFF);
            if (c->temporizador && --c->tim_cont <= 0) { c->tim_cont = c->temporizador; if (c->mascara & 8) c->pend |= 8; }
        }
    }
    if (c->sub_t < hasta) c->sub_t = hasta;
}
static void enlaza_sub(struct mcd *c)
{
    c->sub.ctx = c; c->sub.lee8 = s_lee8; c->sub.lee16 = s_lee16; c->sub.esc8 = s_esc8; c->sub.esc16 = s_esc16; c->sub.ack = s_ack; c->sub.reset_ext = 0;
    c->sub.ti = 0; c->sub.ti_mem = 0; c->sub.ti_esc = 0;                 /* SOMA_917_PARTIDAS_SEGURAS: sin el rastreo del 896 (de una partida, punteros cualquiera) */
}

/* ================================================================ la CPU principal: su bus (md_ext) y su BIOS */
static uint32_t crc32(const uint8_t *p, uint32_t n)
{
    uint32_t r = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < n; i++) { r ^= p[i]; for (int k = 0; k < 8; k++) r = (r >> 1) ^ (0xEDB88320u & (0u - (r & 1))); }
    return ~r;
}
static int disco_bytes(const struct mcd *c, uint32_t off, uint8_t *dst, uint32_t n)
{
    for (uint32_t i = 0; i < n; ) {
        const uint8_t *s = sector(c, (off + i) / 2048);
        if (!s) return -1;
        uint32_t o = (off + i) % 2048, k = 2048 - o; if (k > n - i) k = n - i;
        cp(dst + i, s + o, k); i += k;
    }
    return 0;
}
static void arranca(struct mcd *c)                                      /* lo que hace la BIOS de verdad hasta entrar en el IP */
{
    struct md *m = &c->md;
    uint8_t h[0x200]; if (disco_bytes(c, 0, h, sizeof h)) { c->fallo = MB_ARRANQUE; return; }
    /* el IP: los 0x600 bytes del sector 0 y, si sigue, lo que diga la cabecera */
    disco_bytes(c, 0x200, m->ram, 0x600);
    uint32_t ip_off = be32(h + 0x30), ip_tam = be32(h + 0x34), sp_off = be32(h + 0x40), sp_tam = be32(h + 0x44);
    if (ip_off >= 0x800 && ip_tam && ip_tam <= 0x8000) disco_bytes(c, ip_off, m->ram + 0x600, ip_tam);
    cero(c->prg, sizeof c->prg);
    if (sp_tam > 0x7A000) sp_tam = 0x7A000;
    if (sp_tam) disco_bytes(c, sp_off, c->prg + 0x6000, sp_tam);
    /* el SP: su tabla de saltos da _USERCALL0..3 */
    uint32_t tabla = 0x6000 + be32(c->prg + 0x6018);
    for (int k = 0; k < 4; k++) c->sp_usercall[k] = 0;
    if (tabla < 0x7FFF0) for (int k = 0; k < 4; k++) { uint16_t o = (uint16_t)(c->prg[tabla + (uint32_t)k * 2] << 8 | c->prg[tabla + (uint32_t)k * 2 + 1]); if (!o) break; c->sp_usercall[k] = tabla + o; }
    bios_sub_monta(c);
    /* el codigo de seguridad: no se ejecuta; se salta si es uno de los tres de Sega (por su tamano y su CRC) */
    static const uint32_t TAM[3] = { 0x156, 0x584, 0x56E }, CRC[3] = { 0x2730B954u, 0xF361AB57u, 0x6FFB4732u };
    uint32_t entra = 0;
    for (int i = 0; i < 3; i++) if (crc32(m->ram, TAM[i]) == CRC[i]) entra = TAM[i];
    /* la tabla de saltos de la principal en $FFFD00: JMP a un RTE */
    for (uint32_t a = 0xFD00; a < 0xFDAA; a += 6) { pon16(m->ram + a, 0x4EF9); pon32(m->ram + a + 2, MB_RTE); }
    pon32(m->ram + 0xFD02, MB_ARRANQUE);
    /* las dos CPU, como las deja la BIOS: la Word RAM en 2M para la principal */
    c->modo = 0; c->ret = 1; c->dmna = 0; c->wp = 0; c->bk = 0; c->pm = 0;
    c->sres = 1; c->sbrq = 0; c->mascara = 0; c->pend = 0; c->hint = 0xFD0C; c->fader = 0x400;
    cero(c->comcmd, sizeof c->comcmd); cero(c->comstat, sizeof c->comstat); c->comflags = 0;
    m68k_reinicia(&c->sub);
    c->arrancado = 1;
    m68k_pon_sr(&m->cpu, 0x2700); m->cpu.a[7] = 0xFFFD00; m->cpu.pc = 0xFF0000 + entra;
}
static int bios_main(struct mcd *c, uint32_t pc, uint16_t *op)
{
    struct md *m = &c->md;
    if (pc == MB_ARRANQUE) { arranca(c); m->cpu.pc -= 2; *op = NOP; return 1; }   /* el PC sube 2 al leer: vuelve donde toca */
    if (pc < MB_STUBS || pc >= MB_STUBS + 0x200 || (pc & 3)) return 0;
    switch (MB_TABLA + (pc - MB_STUBS)) {
    case 0x364: break;                                                      /* el logo de SEGA: nada */
    case 0x360: if (c->mascara & 4) c->pend |= 4; c->ifl2 = 1; break;     /* INT2 a la secundaria */
    case 0x340: c->comflags &= 0x00FF; cero(c->comcmd, sizeof c->comcmd); break;
    case 0x2D8: md_esc16(m, 0xC00004, (uint16_t)(0x8100 | (m->vdp.reg[1] | 0x40))); break;
    case 0x2DC: md_esc16(m, 0xC00004, (uint16_t)(0x8100 | (m->vdp.reg[1] & ~0x40))); break;
    default: c->fallo = MB_TABLA + (pc - MB_STUBS); *op = 0x60FE; return 1;   /* no la tiene: se queda alli (BRA.S a si misma) */
    }
    *op = RTS; return 1;
}
static void bios_main_monta(struct mcd *c)
{
    uint8_t *r = c->rom;
    for (uint32_t i = 0; i < sizeof c->rom; i += 2) pon16(r + i, NOP);
    pon32(r, 0xFFFD00); pon32(r + 4, MB_ARRANQUE);
    for (uint32_t v = 2; v < 64; v++) pon32(r + v * 4, MB_RTE);
    static const uint8_t E[12] = { 0, 0, 0x7E, 0x7E, 0x7E, 0x84, 0x78, 0x8A, 0x9C, 0xA2, 0x90, 0x96 };   /* vectores 2..11: errores */
    for (int v = 2; v < 12; v++) pon32(r + v * 4, 0xFFFD00u + E[v]);
    pon32(r + 0x68, 0xFFFD12); pon32(r + 0x70, 0xFFFD0C); pon32(r + 0x78, 0xFFFD06);
    for (int n = 0; n < 16; n++) pon32(r + (uint32_t)(32 + n) * 4, 0xFFFD18u + (uint32_t)n * 6);
    pon16(r + MB_RTE, RTE);
    for (uint32_t i = 0; i < 0x80; i++) { pon16(r + MB_TABLA + i * 4, 0x4EF8); pon16(r + MB_TABLA + i * 4 + 2, (uint16_t)(MB_STUBS + i * 4)); pon16(r + MB_STUBS + i * 4, RTS); }
}
static uint8_t ga_main_lee8(struct mcd *c, uint32_t r)
{
    switch (r) {
    case 0x00: return (uint8_t)(((c->pend & 4) ? 1 : 0) | ((c->mascara & 4) ? 0x80 : 0));
    case 0x01: return (uint8_t)(c->sres | c->sbrq << 1);
    case 0x02: return c->wp;
    case 0x03: return (uint8_t)(c->bk << 6 | c->modo << 2 | c->dmna << 1 | c->ret);
    case 0x04: return (uint8_t)(c->cdc_modo >> 8);
    case 0x05: return 0;
    case 0x06: return (uint8_t)(c->hint >> 8);
    case 0x07: return (uint8_t)c->hint;
    case 0x08: return host_lee8(c, 1);
    case 0x09: return host_lee8(c, 0);
    case 0x0C: return (uint8_t)(c->cronometro >> 8 & 15);
    case 0x0D: return (uint8_t)c->cronometro;
    case 0x0E: return (uint8_t)(c->comflags >> 8);
    case 0x0F: return (uint8_t)c->comflags;
    default:
        if (r >= 0x10 && r < 0x20) { uint16_t w = c->comcmd[(r - 0x10) >> 1]; return (r & 1) ? (uint8_t)w : (uint8_t)(w >> 8); }
        if (r >= 0x20 && r < 0x30) { uint16_t w = c->comstat[(r - 0x20) >> 1]; return (r & 1) ? (uint8_t)w : (uint8_t)(w >> 8); }
        return 0;
    }
}
static void ga_main_esc8(struct mcd *c, uint32_t r, uint8_t v)
{
    switch (r) {
    case 0x00: if (v & 1) { if (c->mascara & 4) c->pend |= 4; } return;   /* IFL2: INT2 a la secundaria */
    case 0x01: {
        uint8_t antes = c->sres;
        c->sres = v & 1; c->sbrq = (uint8_t)((v >> 1) & 1);
        if (!antes && c->sres) m68k_reinicia(&c->sub);                  /* sale de reset */
        return; }
    case 0x02: c->wp = v; return;
    case 0x03:
        c->bk = (uint8_t)((v >> 6) & 3);
        if (v & 2) { if (!c->modo) { c->ret = 0; c->dmna = 1; } else c->dmna = 1; }   /* DMNA: la Word RAM, para la secundaria */
        return;
    case 0x06: c->hint = (uint16_t)((c->hint & 0xFF) | v << 8); return;
    case 0x07: c->hint = (uint16_t)((c->hint & 0xFF00) | v); return;
    case 0x0E: c->comflags = (uint16_t)((c->comflags & 0xFF) | v << 8); return;
    case 0x0F: c->comflags = (uint16_t)((c->comflags & 0xFF) | v << 8); return;   /* un byte en la impar tambien va a las de la principal */
    default:
        if (r >= 0x10 && r < 0x20) { uint16_t *w = &c->comcmd[(r - 0x10) >> 1]; *w = (r & 1) ? (uint16_t)((*w & 0xFF00) | v) : (uint16_t)((*w & 0xFF) | v << 8); }
        return;
    }
}
static uint8_t m_lee8(struct md *m, uint32_t a)
{
    struct mcd *c = de_md(m); a &= 0xFFFFFF;
    if (a < 0x20000) return a == 0x72 || a == 0x73 ? (uint8_t)(a & 1 ? c->hint : c->hint >> 8) : c->rom[a];
    if (a < 0x40000) return c->prg[(uint32_t)c->bk * 0x20000u + (a & 0x1FFFF)];
    if (a >= 0x200000 && a < 0x240000) { int32_t i = wram_main(c, a); return i < 0 ? 0xFF : c->wram[i]; }
    if (a < 0x400000) return 0xFF;
    if (a >= 0xA12000 && a < 0xA12030) return ga_main_lee8(c, a & 0x3F);
    return md_lee8(m, a);
}
static uint16_t m_lee16(struct md *m, uint32_t a)
{
    struct mcd *c = de_md(m); a &= 0xFFFFFE;
    if (a < 0x20000) {
        uint16_t op;
        if (a == (m->cpu.pc & 0xFFFFFF) && bios_main(c, a, &op)) return op;
        if (a == 0x72) return c->hint;
        return (uint16_t)(c->rom[a] << 8 | c->rom[a + 1]);
    }
    if (a < 0x40000) { uint32_t o = (uint32_t)c->bk * 0x20000u + (a & 0x1FFFF); return (uint16_t)(c->prg[o] << 8 | c->prg[o + 1]); }
    if (a >= 0x200000 && a < 0x240000) { int32_t i = wram_main(c, a); if (i < 0) return 0xFFFF; int32_t j = wram_main(c, a + 1); return (uint16_t)(c->wram[i] << 8 | c->wram[j]); }
    if (a < 0x400000) return 0xFFFF;
    if (a >= 0xA12000 && a < 0xA12030) {
        if ((a & 0x3F) == 0x08) { uint16_t h = (uint16_t)(host_lee8(c, 1) << 8); return (uint16_t)(h | host_lee8(c, 0)); }
        return (uint16_t)(ga_main_lee8(c, a & 0x3F) << 8 | ga_main_lee8(c, (a & 0x3F) | 1));
    }
    return md_lee16(m, a);
}
static void m_esc8(struct md *m, uint32_t a, uint8_t v)
{
    struct mcd *c = de_md(m); a &= 0xFFFFFF;
    if (a < 0x20000) return;
    if (a < 0x40000) { c->prg[(uint32_t)c->bk * 0x20000u + (a & 0x1FFFF)] = v; return; }
    if (a >= 0x200000 && a < 0x240000) { int32_t i = wram_main(c, a); if (i >= 0) c->wram[i] = v; return; }
    if (a < 0x400000) return;
    if (a >= 0xA12000 && a < 0xA12030) { ga_main_esc8(c, a & 0x3F, v); return; }
    md_esc8(m, a, v);
}
static void m_esc16(struct md *m, uint32_t a, uint16_t v)
{
    struct mcd *c = de_md(m); a &= 0xFFFFFE;
    if (a >= 0xA12000 && a < 0xA12030) {
        uint32_t r = a & 0x3F;
        if (r == 0x02) { ga_main_esc8(c, 3, (uint8_t)v); c->wp = (uint8_t)(v >> 8); return; }
        if (r == 0x0E) { c->comflags = (uint16_t)((c->comflags & 0xFF) | (v & 0xFF00)); return; }
        ga_main_esc8(c, r, (uint8_t)(v >> 8)); ga_main_esc8(c, r | 1, (uint8_t)v);
        return;
    }
    if (a < 0x400000) { m_esc8(m, a, (uint8_t)(v >> 8)); m_esc8(m, a + 1, (uint8_t)v); return; }
    md_esc16(m, a, v);
}
static uint16_t m_dma16(struct md *m, uint32_t a)                        /* la DMA del VDP desde la Word RAM lee una palabra atrasada */
{
    a &= 0xFFFFFE;
    if (a >= 0x200000 && a < 0x240000) return m_lee16(m, a - 2);
    return m_lee16(m, a);
}
static void m_tramo(struct md *m, int64_t mclk) { sub_corre(de_md(m), mclk); }
static void m_linea(struct md *m, int linea, int alto) { (void)linea; (void)alto; cd_tiempo(de_md(m)); }
static const struct md_ext EXT = { m_lee8, m_lee16, m_esc8, m_esc16, m_tramo, m_linea, m_dma16 };

/* ================================================================ cargar, cuadro, sonido */
void mcd_reinicia(struct mcd *c)
{
    c->md.ext = &EXT;
    bios_main_monta(c);
    cero(c->prg, sizeof c->prg); cero(c->wram, sizeof c->wram); cero(c->pcm_ram, sizeof c->pcm_ram);
    c->sres = 0; c->sbrq = 0; c->ifl2 = 0; c->wp = 0; c->bk = 0; c->modo = 0; c->dmna = 0; c->ret = 1; c->pm = 0;
    c->hint = 0xFD0C; c->comflags = 0; cero(c->comcmd, sizeof c->comcmd); cero(c->comstat, sizeof c->comstat);
    c->mascara = 0; c->pend = 0; c->temporizador = 0; c->tim_cont = 0; c->tim_ciclos = 0; c->cronometro = 0; c->crono_ciclos = 0;
    c->led = 0; c->cdc_modo = 0; c->dma_dir = 0; c->letra_color = 0; c->letra_bits = 0; cero(c->asic, sizeof c->asic);
    cero(c->can, sizeof c->can); c->pcm_ctrl = 0; c->pcm_on = 0xFF; c->pcm_sel = 0; c->pcm_n = 0; c->pcm_acum = 0;
    c->leyendo = 0; c->lba = 0; c->quedan = 0; c->fifo_n = 0; c->hay_actual = 0; c->host_pos = 0; c->cd_acum = 0;
    c->sonando = 0; c->bucle = 0; c->pausa = 0; c->cd_lba = c->cd_hasta = c->cd_m = c->cd_ini = 0; c->fader = 0x400; c->cdda_acum = 0; c->cdda_n = 0; c->pista = 0;
    c->arrancado = 0; c->sub_arrancada = 0; c->fallo = 0; c->sub_t = 0;
    enlaza_sub(c);
    cero(&c->sub.d, sizeof c->sub.d);
    md_reinicia(&c->md);                                                 /* la principal lee sus vectores: la BIOS de SOMA */
}
int mcd_carga(struct mcd *c, uint8_t *img, uint32_t tam, int region)
{
    cero(c, (uint32_t)offsetof(struct mcd, rom));
    if (disco_abre(&c->disco, img, tam)) return -1;
    uint8_t h[0x200];
    if (disco_bytes(c, 0, h, sizeof h)) return -2;
    static const char A[] = "SEGADISCSYSTEM", B[] = "SEGABOOTDISC";
    int ok = 1; for (int i = 0; A[i]; i++) if (h[i] != (uint8_t)A[i]) ok = 0;
    int ok2 = 1; for (int i = 0; B[i]; i++) if (h[i] != (uint8_t)B[i]) ok2 = 0;
    if (!ok && !ok2) return -2;
    /* el titulo (el de fuera de Japon, o el japones) */
    const uint8_t *t = h + 0x150; int vacio = 1; for (int i = 0; i < 48; i++) if (t[i] != ' ' && t[i]) vacio = 0;
    if (vacio) t = h + 0x120;
    int k = 0, esp = 0;
    for (int i = 0; i < 48; i++) { uint8_t ch = t[i]; if (ch < 32 || ch > 126) ch = ' '; if (ch == ' ') { if (k && !esp) c->titulo[k++] = ' '; esp = 1; } else { c->titulo[k++] = (char)ch; esp = 0; } }
    while (k && c->titulo[k - 1] == ' ') k--;
    c->titulo[k] = 0;
    for (int i = 0; i <= k; i++) c->md.titulo[i] = c->titulo[i];
    if (region < 0) {                                                    /* la region, de la cabecera */
        int j = 0, u = 0, e = 0;
        for (int i = 0; i < 16; i++) { if (h[0x1F0 + i] == 'J') j = 1; if (h[0x1F0 + i] == 'U') u = 1; if (h[0x1F0 + i] == 'E') e = 1; }
        region = u ? 1 : e ? 2 : j ? 0 : 1;
    }
    c->md.pal = region == 2; c->md.extranjera = region != 0;
    c->frec = 0;
    mcd_reinicia(c);
    return 0;
}
void mcd_cuadro(struct mcd *c)
{
    int antes = c->md.lineas_hechas;
    md_cuadro(&c->md);
    int64_t mclk = (int64_t)(c->md.lineas_hechas - antes) * MCLK_LINEA;
    if (c->sub_t > (int64_t)c->md.lineas_hechas * MCLK_LINEA * 1000 + 1000000) c->sub_t = (int64_t)c->md.lineas_hechas * MCLK_LINEA * 1000;
    cd_audio(c, mclk);
    pcm_cuadro(c, mclk);
}
void mcd_salida(struct mcd *c, int frec) { c->frec = frec; son_pon_salida(&c->md.son, frec); }
int mcd_saca(struct mcd *c, int16_t *o, int max)
{
    int k = son_saca(&c->md.son, o, max);
    for (int i = 0; i < k; i++) {
        int jc = c->cdda_n ? (int)((int64_t)i * c->cdda_n / k) : -1, jp = c->pcm_n ? (int)((int64_t)i * c->pcm_n / k) : -1;
        for (int h = 0; h < 2; h++) {
            int32_t v = o[i * 2 + h];
            if (jc >= 0) v += c->cdda[jc * 2 + h] * 3 / 4;
            if (jp >= 0) v += c->pcm_buf[jp * 2 + h] / 2;
            o[i * 2 + h] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
        }
    }
    c->cdda_n = 0; c->pcm_n = 0;
    return k;
}

/* ================================================================ partidas guardadas */
#define MC_DESDE ((uint32_t)offsetof(struct mcd, sub))
#define MC_HASTA ((uint32_t)offsetof(struct mcd, disco))
uint32_t mcd_estado_tam(void) { return 8 + md_estado_tam() + (MC_HASTA - MC_DESDE); }
uint32_t mcd_estado_guarda(const struct mcd *c, uint8_t *b, uint32_t cap)
{
    uint32_t t = mcd_estado_tam();
    if (cap < t) return 0;
    uint32_t m = EST_MAGIA; cp(b, &m, 4); cp(b + 4, &t, 4);
    if (!md_estado_guarda(&c->md, b + 8, md_estado_tam())) return 0;
    cp(b + 8 + md_estado_tam(), (const uint8_t *)c + MC_DESDE, MC_HASTA - MC_DESDE);
    return t;
}
int mcd_estado_carga(struct mcd *c, const uint8_t *b, uint32_t len)
{
    uint32_t m, t;
    if (len < 8) return -1;
    cp(&m, b, 4); cp(&t, b + 4, 4);
    if (m != EST_MAGIA || t != mcd_estado_tam() || len < t) return -1;
    const char *tit = (const char *)b + 8 + md_estado_tam() + (offsetof(struct mcd, titulo) - MC_DESDE);   /* del mismo disco */
    for (int i = 0; i < 49; i++) { if (tit[i] != c->titulo[i]) return -1; if (!tit[i]) break; }
    if (md_estado_carga(&c->md, b + 8, md_estado_tam())) return -1;
    int frec = c->frec;
    cp((uint8_t *)c + MC_DESDE, b + 8 + md_estado_tam(), MC_HASTA - MC_DESDE);
    c->md.ext = &EXT;
    enlaza_sub(c);
    c->titulo[48] = 0; c->frec = frec;
    if (c->fifo_n < 0 || c->fifo_n > MCD_FIFO) c->fifo_n = 0;
    if (c->cdda_n < 0 || c->cdda_n > MCD_CDDA_MAX) c->cdda_n = 0;
    if (c->pcm_n < 0 || c->pcm_n > MCD_PCM_MAX) c->pcm_n = 0;
    if (c->cd_m >= 588) c->cd_m = 0;
    if (c->host_pos > 2048) c->host_pos = 2048;
    if (c->fader < 0 || c->fader > 0x400) c->fader = 0x400;
    if (c->sub.ipl < 0 || c->sub.ipl > 7) c->sub.ipl = 0;
    c->sub_t = (int64_t)c->md.lineas_hechas * MCLK_LINEA * 1000;
    son_pon_salida(&c->md.son, frec);
    return 0;
}
