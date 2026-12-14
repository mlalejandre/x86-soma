/* SOMA_380_SNES: ver snes.h. El bus de la CPU, el tiempo de cada linea, DMA y HDMA, los registros de la CPU, los mandos,
 * el cartucho y las partidas guardadas. La PPU esta en snes_ppu.c y el sonido en snes_apu.c. */
#include "snes.h"
#include <stddef.h>

#define LINEA 1364                     /* ciclos maestros por linea */
#define EST_MAGIA 0x53534E53u          /* "SNSS" */

static void cero(void *p, uint32_t n) { uint8_t *d = (uint8_t *)p; while (n--) *d++ = 0; }
static void cp(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }

/* ================================================================ cartucho */
/* la ROM de tamano que no es potencia de 2 se repite como en la consola (la parte de arriba otra vez) */
static uint32_t espejo(uint32_t a, uint32_t tam)
{
    if (!tam) return 0;
    uint32_t base = 0, m = 1u << 23;
    while (a >= tam) {
        while (!(a & m)) m >>= 1;
        a -= m;
        if (tam > m) { tam -= m; base += m; }
        m >>= 1;
    }
    return base + a;
}
static int puntua(const uint8_t *r, uint32_t tam, uint32_t h, int mapa)
{
    if (h + 0x40 > tam) return -100;
    const uint8_t *c = r + h;
    int p = 0;
    uint8_t modo = c[0x15] & ~0x10;
    if ((mapa == 0 && (modo == 0x20 || modo == 0x22 || modo == 0x23)) || (mapa == 1 && modo == 0x21) || (mapa == 2 && modo == 0x25)) p += 3;
    if ((uint16_t)(c[0x1C] | (c[0x1D] << 8)) + (uint16_t)(c[0x1E] | (c[0x1F] << 8)) == 0xFFFF) p += 4;
    uint16_t rv = (uint16_t)(c[0x3C] | (c[0x3D] << 8));
    if (rv >= 0x8000) p += 2; else p -= 4;
    int ascii = 0; for (int i = 0; i < 21; i++) if (c[i] >= 0x20 && c[i] < 0x7F) ascii++;
    if (ascii >= 18) p += 2;
    if (c[0x17] >= 7 && c[0x17] <= 13) p++;                      /* tamano de la ROM razonable */
    /* la primera instruccion del vector de reinicio */
    uint32_t off = mapa == 0 ? (h & ~0x7FFFu) + (rv & 0x7FFF) : (h & ~0xFFFFu) + rv;
    if (rv >= 0x8000 && off < tam) {
        uint8_t o = r[off];
        if (o == 0x78 || o == 0x18 || o == 0x38 || o == 0x9C || o == 0x4C || o == 0x5C || o == 0xC2 || o == 0xE2 || o == 0xA9 || o == 0xA2 || o == 0x20 || o == 0x22) p += 2;
        if (o == 0x00 || o == 0xFF || o == 0xDB || o == 0x02) p -= 3;
    }
    return p;
}
int snes_cabecera(const uint8_t *rom, uint32_t tam, int *mapa, uint32_t *inicio, const char **chip)
{
    uint32_t ini = (tam & 0x3FF) == 0x200 ? 0x200 : 0;
    const uint8_t *r = rom + ini; uint32_t t = tam - ini;
    if (t < 0x8000) return 0;
    int pl = puntua(r, t, 0x7FC0, 0), ph = puntua(r, t, 0xFFC0, 1), pe = puntua(r, t, 0x40FFC0, 2);
    int m = 0, mejor = pl;
    if (ph > mejor) { m = 1; mejor = ph; }
    if (pe > mejor && t > 0x410000) { m = 2; mejor = pe; }
    if (mapa) *mapa = m;
    if (inicio) *inicio = ini;
    const uint8_t *c = r + (m == 0 ? 0x7FC0 : m == 1 ? 0xFFC0 : 0x40FFC0);
    if (chip) {
        uint8_t ct = c[0x16]; *chip = 0;
        if ((ct & 0x0F) >= 3 && ct != 0x00) {
            switch (ct >> 4) {
            case 0x0: *chip = "DSP-1"; break; case 0x1: *chip = "Super FX"; break; case 0x2: *chip = "OBC-1"; break;
            case 0x3: *chip = "SA-1"; break; case 0x4: *chip = "S-DD1"; break; case 0x5: *chip = "S-RTC"; break;
            case 0xE: *chip = "Super Game Boy"; break; default: *chip = "un chip especial"; break;
            }
        }
        if ((c[0x15] & 0x0F) == 0x03) *chip = "SA-1";
    }
    return mejor >= 4;
}

static int velocidad(const struct snes *s, uint32_t a)
{
    uint8_t b = (uint8_t)(a >> 16); uint16_t o = (uint16_t)a;
    if (!(b & 0x40)) {
        if (o < 0x2000) return 8;
        if (o < 0x4000) return 6;
        if (o < 0x4200) return 12;
        if (o < 0x6000) return 6;
        if (o < 0x8000) return 8;
        return (b & 0x80) && (s->memsel & 1) ? 6 : 8;
    }
    return (b & 0x80) && (s->memsel & 1) ? 6 : 8;
}

/* tipos de pagina: 0 ROM, 1 WRAM, 2 SRAM, 3 E/S, 4 nada (bus abierto) */
static void pon_pag(struct snes *s, int p, uint8_t *m, uint8_t t) { s->pag[p] = m; s->pag_t[p] = t; }
static void mapea(struct snes *s)
{
    uint32_t sm = s->sram_tam ? s->sram_tam - 1 : 0;
    for (int b = 0; b < 256; b++) for (int k = 0; k < 8; k++) {
        int p = b * 8 + k; uint32_t o = (uint32_t)k << 13;
        pon_pag(s, p, 0, 4);
        if (b == 0x7E || b == 0x7F) { pon_pag(s, p, s->wram + ((uint32_t)(b - 0x7E) << 16) + o, 1); continue; }
        int sis = !(b & 0x40);                                      /* 00-3F y 80-BF */
        if (sis && k == 0) { pon_pag(s, p, s->wram, 1); continue; }
        if (sis && (k == 1 || k == 2)) { pon_pag(s, p, 0, 3); continue; }
        if (s->mapa == 0) {                                         /* LoROM */
            if (o >= 0x8000) { pon_pag(s, p, s->rom + espejo((((uint32_t)b & 0x7F) << 15) | (o & 0x7FFF), s->rom_tam), 0); continue; }
            if ((b & 0x7F) >= 0x70 && (b & 0x7F) <= 0x7D && s->sram_tam) {
                pon_pag(s, p, s->sram + (((((uint32_t)b & 0x0F) << 15) | o) & sm & ~0x1FFFu), 2);
                if (s->sram_tam < 0x2000) s->pag[p] = s->sram;
                continue;
            }
            if (!sis && (b & 0x7F) < 0x70) pon_pag(s, p, s->rom + espejo((((uint32_t)b & 0x7F) << 15) | (o & 0x7FFF), s->rom_tam), 0);
        } else {                                                    /* HiROM y ExHiROM */
            uint32_t base = s->mapa == 2 && !(b & 0x80) ? 0x400000 : 0;
            if (sis && k == 3 && (b & 0x7F) >= 0x20 && s->sram_tam && (s->mapa == 1 || (b & 0x80))) {
                pon_pag(s, p, s->sram + ((((uint32_t)b & 0x1F) * 0x2000) & sm), 2);
                if (s->sram_tam < 0x2000) s->pag[p] = s->sram;
                continue;
            }
            if (o >= 0x8000 || !sis) pon_pag(s, p, s->rom + espejo(base + ((((uint32_t)b & 0x3F) << 16) | o), s->rom_tam), 0);
        }
    }
}

/* SOMA_779_DECO_SNES: el sitio en la ROM de la direccion a (por el mapa de paginas) */
uint32_t snes_rom_dir(const struct snes *s, uint32_t a)
{
    uint32_t p = (a >> 13) & 2047;
    if (s->pag_t[p] != 0 || !s->pag[p] || s->pag[p] < s->rom || s->pag[p] >= s->rom + s->rom_tam) return 0xFFFFFFFFu;
    return (uint32_t)(s->pag[p] - s->rom) + (a & 0x1FFF);
}

/* ================================================================ tiempo */
static void eventos(struct snes *s);
static inline void pasa(struct snes *s, int c)
{
    s->h += c; s->maestro += (uint64_t)c;
    if (s->h >= s->prox && !s->en_evento) eventos(s);
}

/* ================================================================ el bus */
static uint8_t lee_io(struct snes *s, uint32_t a);
static void esc_io(struct snes *s, uint32_t a, uint8_t v);

static uint8_t lee_bus(struct snes *s, uint32_t a)
{
    int p = (int)(a >> 13);
    switch (s->pag_t[p]) {
    case 0: case 1: return s->pag[p][a & 0x1FFF];
    case 2: return s->sram_tam < 0x2000 ? s->sram[a & (s->sram_tam - 1)] : s->pag[p][a & 0x1FFF];
    case 3: return lee_io(s, a);
    }
    return s->mdr;
}
static void esc_bus(struct snes *s, uint32_t a, uint8_t v)
{
    int p = (int)(a >> 13);
    switch (s->pag_t[p]) {
    case 1: s->pag[p][a & 0x1FFF] = v; return;
    case 2: if (s->sram_tam < 0x2000) s->sram[a & (s->sram_tam - 1)] = v; else s->pag[p][a & 0x1FFF] = v; s->sram_sucia = 1; return;
    case 3: esc_io(s, a, v); return;
    }
}
uint8_t snes_lee(struct snes *s, uint32_t a) { return lee_bus(s, a & 0xFFFFFF); }
void snes_esc(struct snes *s, uint32_t a, uint8_t v) { esc_bus(s, a & 0xFFFFFF, v); }

static uint8_t c_lee(void *x, uint32_t a)
{
    struct snes *s = (struct snes *)x;
    pasa(s, velocidad(s, a));
    uint8_t v = lee_bus(s, a);
    s->mdr = v;
    return v;
}
static void c_esc(void *x, uint32_t a, uint8_t v)
{
    struct snes *s = (struct snes *)x;
    pasa(s, velocidad(s, a));
    s->mdr = v;
    esc_bus(s, a, v);
}
static void c_io(void *x) { pasa((struct snes *)x, 6); }

/* ================================================================ DMA y HDMA */
static const uint8_t PATRON[8][4] = { { 0, 0, 0, 0 }, { 0, 1, 0, 1 }, { 0, 0, 0, 0 }, { 0, 0, 1, 1 }, { 0, 1, 2, 3 }, { 0, 1, 0, 1 }, { 0, 0, 0, 0 }, { 0, 0, 1, 1 } };
static const uint8_t LARGO[8] = { 1, 2, 2, 4, 4, 4, 2, 4 };

/* un byte entre el bus A (direccion de 24 bits) y el bus B ($21xx) */
static void mueve(struct snes *s, uint32_t a, uint8_t b, int hacia_a)
{
    uint16_t o = (uint16_t)a; int ab_invalida = !((a >> 16) & 0x40) && ((o & 0xFF00) == 0x2100 || (o >= 0x4300 && o < 0x4380) || o == 0x420B || o == 0x420C);
    if (hacia_a) {
        uint8_t v = lee_io(s, 0x2100u | b);
        if (!ab_invalida) esc_bus(s, a, v);
    } else {
        uint8_t v = ab_invalida ? s->mdr : lee_bus(s, a);
        esc_io(s, 0x2100u | b, v);
    }
}
static void dma(struct snes *s, uint8_t canales)
{
    s->en_dma = 1;
    pasa(s, 8);
    for (int c = 0; c < 8; c++) {
        if (!(canales & (1 << c))) continue;
        struct snes_dma *d = &s->dma[c];
        pasa(s, 8);
        int modo = d->ctrl & 7, k = 0;
        do {
            uint32_t a = ((uint32_t)d->banco << 16) | d->a;
            mueve(s, a, (uint8_t)(d->dest + PATRON[modo][k & 3]), d->ctrl & 0x80);
            k++;
            if (!(d->ctrl & 0x08)) d->a = (uint16_t)(d->a + ((d->ctrl & 0x10) ? -1 : 1));
            pasa(s, 8);
            d->cuenta--;
        } while (d->cuenta);
    }
    s->en_dma = 0;
}
static void hdma_inicio(struct snes *s)
{
    for (int c = 0; c < 8; c++) {
        struct snes_dma *d = &s->dma[c];
        d->hdma_fin = 0; d->hdma_hacer = 0;
        if (!(s->hdmaen & (1 << c))) continue;
        d->ha = d->a;
        d->linea = lee_bus(s, ((uint32_t)d->banco << 16) | d->ha); d->ha++;
        if (d->ctrl & 0x40) { uint16_t l = lee_bus(s, ((uint32_t)d->banco << 16) | d->ha); d->ha++; l |= (uint16_t)(lee_bus(s, ((uint32_t)d->banco << 16) | d->ha) << 8); d->ha++; d->cuenta = l; }
        if (!d->linea) d->hdma_fin = 1;
        d->hdma_hacer = 1;
        pasa(s, 8);
    }
}
static void hdma_linea(struct snes *s)
{
    int alguno = 0;
    for (int c = 0; c < 8; c++) {
        struct snes_dma *d = &s->dma[c];
        if (!(s->hdmaen & (1 << c)) || d->hdma_fin) continue;
        alguno = 1;
        if (d->hdma_hacer) {
            int modo = d->ctrl & 7;
            for (int k = 0; k < LARGO[modo]; k++) {
                uint32_t a;
                if (d->ctrl & 0x40) { a = ((uint32_t)d->hbanco << 16) | d->cuenta; d->cuenta++; }
                else { a = ((uint32_t)d->banco << 16) | d->ha; d->ha++; }
                mueve(s, a, (uint8_t)(d->dest + PATRON[modo][k]), d->ctrl & 0x80);
                pasa(s, 8);
            }
        }
        d->linea--;
        d->hdma_hacer = (d->linea & 0x80) != 0;
        if (!(d->linea & 0x7F)) {
            d->linea = lee_bus(s, ((uint32_t)d->banco << 16) | d->ha); d->ha++;
            if (d->ctrl & 0x40) { uint16_t l = lee_bus(s, ((uint32_t)d->banco << 16) | d->ha); d->ha++; l |= (uint16_t)(lee_bus(s, ((uint32_t)d->banco << 16) | d->ha) << 8); d->ha++; d->cuenta = l; }
            if (!d->linea) d->hdma_fin = 1;
            d->hdma_hacer = 1;
        }
        pasa(s, 8);
    }
    if (alguno) pasa(s, 18);
}

/* ================================================================ registros de la CPU ($4016-$437F, $2140-$2183) */
static uint8_t lee_io(struct snes *s, uint32_t a)
{
    uint16_t o = (uint16_t)a;
    if (o >= 0x2100 && o < 0x2140) return snes_ppu_lee(s, (uint8_t)o);
    if (o >= 0x2140 && o < 0x2180) { snes_apu_pon_al_dia(s); return snes_apu_lee_puerto(s, o & 3); }
    if (o == 0x2180) { uint8_t v = s->wram[s->wram_dir]; s->wram_dir = (s->wram_dir + 1) & 0x1FFFF; return v; }
    if (o == 0x4016 || o == 0x4017) {
        int j = o & 1; uint8_t bit = (uint8_t)(s->sh_joy[j] >> 31 & 1);
        if (!s->estrobo) s->sh_joy[j] = (s->sh_joy[j] << 1) | 1;
        return (uint8_t)((s->mdr & (j ? 0xE0 : 0xFC)) | (j ? 0x1C : 0) | bit);
    }
    if (o >= 0x4300 && o < 0x4380) {
        struct snes_dma *d = &s->dma[(o >> 4) & 7];
        switch (o & 0xF) {
        case 0: return d->ctrl; case 1: return d->dest; case 2: return (uint8_t)d->a; case 3: return (uint8_t)(d->a >> 8);
        case 4: return d->banco; case 5: return (uint8_t)d->cuenta; case 6: return (uint8_t)(d->cuenta >> 8); case 7: return d->hbanco;
        case 8: return (uint8_t)d->ha; case 9: return (uint8_t)(d->ha >> 8); case 0xA: return d->linea; case 0xB: case 0xF: return d->sin_uso;
        }
        return s->mdr;
    }
    switch (o) {
    case 0x4210: { uint8_t v = (uint8_t)((s->rdnmi & 0x80) | 0x02 | (s->mdr & 0x70)); s->rdnmi &= 0x7F; return v; }
    case 0x4211: { uint8_t v = (uint8_t)((s->timeup & 0x80) | (s->mdr & 0x7F)); s->timeup = 0; s->cpu.irq = 0; return v; }
    case 0x4212: {
        uint8_t v = (uint8_t)(s->mdr & 0x3E);
        if (s->vblank) v |= 0x80;
        if (s->h < 4 || s->h >= 1096) v |= 0x40;
        if (s->auto_joy_cont > 0) v |= 0x01;
        return v; }
    case 0x4213: return s->wrio;
    case 0x4214: return (uint8_t)s->rddiv; case 0x4215: return (uint8_t)(s->rddiv >> 8);
    case 0x4216: return (uint8_t)s->rdmpy; case 0x4217: return (uint8_t)(s->rdmpy >> 8);
    case 0x4218: case 0x421A: case 0x421C: case 0x421E: return (uint8_t)s->joy[(o - 0x4218) >> 1];
    case 0x4219: case 0x421B: case 0x421D: case 0x421F: return (uint8_t)(s->joy[(o - 0x4219) >> 1] >> 8);
    }
    return s->mdr;
}
static void esc_io(struct snes *s, uint32_t a, uint8_t v)
{
    uint16_t o = (uint16_t)a;
    if (o >= 0x2100 && o < 0x2140) { snes_ppu_esc(s, (uint8_t)o, v); return; }
    if (o >= 0x2140 && o < 0x2180) { snes_apu_pon_al_dia(s); snes_apu_esc_puerto(s, o & 3, v); return; }
    switch (o) {
    case 0x2180: s->wram[s->wram_dir] = v; s->wram_dir = (s->wram_dir + 1) & 0x1FFFF; return;
    case 0x2181: s->wram_dir = (s->wram_dir & 0x1FF00) | v; return;
    case 0x2182: s->wram_dir = (s->wram_dir & 0x100FF) | ((uint32_t)v << 8); return;
    case 0x2183: s->wram_dir = (s->wram_dir & 0x0FFFF) | ((uint32_t)(v & 1) << 16); return;
    case 0x4016:
        if ((v & 1) && !s->estrobo) { }
        s->estrobo = v & 1;
        if (s->estrobo) { s->sh_joy[0] = (uint32_t)s->botones[0] << 16; s->sh_joy[1] = (uint32_t)s->botones[1] << 16; }
        return;
    case 0x4200:
        if ((v & 0x80) && !(s->nmitimen & 0x80) && (s->rdnmi & 0x80)) s->cpu.nmi = 1;   /* encender la NMI dentro del VBlank */
        s->nmitimen = v;
        if (!(v & 0x30)) { s->timeup = 0; s->cpu.irq = 0; }
        s->prox = s->h; return;
    case 0x4201: s->wrio = v; return;
    case 0x4202: s->wrmpya = v; return;
    case 0x4203: s->rdmpy = (uint16_t)(s->wrmpya * v); s->rddiv = v; return;
    case 0x4204: s->wrdiv = (uint16_t)((s->wrdiv & 0xFF00) | v); return;
    case 0x4205: s->wrdiv = (uint16_t)((s->wrdiv & 0x00FF) | (v << 8)); return;
    case 0x4206:
        if (!v) { s->rddiv = 0xFFFF; s->rdmpy = s->wrdiv; }
        else { s->rddiv = (uint16_t)(s->wrdiv / v); s->rdmpy = (uint16_t)(s->wrdiv % v); }
        return;
    case 0x4207: s->htime = (uint16_t)((s->htime & 0x100) | v); s->prox = s->h; return;
    case 0x4208: s->htime = (uint16_t)((s->htime & 0xFF) | ((v & 1) << 8)); s->prox = s->h; return;
    case 0x4209: s->vtime = (uint16_t)((s->vtime & 0x100) | v); s->prox = s->h; return;
    case 0x420A: s->vtime = (uint16_t)((s->vtime & 0xFF) | ((v & 1) << 8)); s->prox = s->h; return;
    case 0x420B: if (v && !s->en_dma) dma(s, v); return;
    case 0x420C: s->hdmaen = v; return;
    case 0x420D: s->memsel = v & 1; return;
    }
    if (o >= 0x4300 && o < 0x4380) {
        struct snes_dma *d = &s->dma[(o >> 4) & 7];
        switch (o & 0xF) {
        case 0: d->ctrl = v; break; case 1: d->dest = v; break;
        case 2: d->a = (uint16_t)((d->a & 0xFF00) | v); break; case 3: d->a = (uint16_t)((d->a & 0xFF) | (v << 8)); break;
        case 4: d->banco = v; break;
        case 5: d->cuenta = (uint16_t)((d->cuenta & 0xFF00) | v); break; case 6: d->cuenta = (uint16_t)((d->cuenta & 0xFF) | (v << 8)); break;
        case 7: d->hbanco = v; break;
        case 8: d->ha = (uint16_t)((d->ha & 0xFF00) | v); break; case 9: d->ha = (uint16_t)((d->ha & 0xFF) | (v << 8)); break;
        case 0xA: d->linea = v; break; case 0xB: case 0xF: d->sin_uso = v; break;
        }
    }
}

/* ================================================================ las lineas */
static int alto_visible(const struct snes *s) { return (s->ppu.setini & 4) ? 239 : 224; }

static void fin_de_cuadro(struct snes *s)
{
    /* si alguna fila fue de 512 puntos (o el cuadro va entrelazado): todas a 512; sin entrelazar se doblan de alto
     * (asi la imagen guarda su proporcion) */
    if (!s->destino) return;
    int filas = s->entrelazado ? 2 * s->alto : s->alto, hay = s->entrelazado;
    for (int y = 0; y < filas && !hay; y++) if (s->linea_alta[y]) hay = 1;
    s->alta_res = hay;
    if (!hay) return;
    for (int y = filas - 1; y >= 0; y--) {
        uint32_t *src = s->destino + (uint32_t)y * SNES_ANCHO;
        if (!s->linea_alta[y]) for (int x = 255; x >= 0; x--) { uint32_t c = src[x]; src[2 * x] = c; src[2 * x + 1] = c; }
        if (s->entrelazado) continue;
        uint32_t *d0 = s->destino + (uint32_t)(2 * y) * SNES_ANCHO, *d1 = d0 + SNES_ANCHO;
        if (y) for (int x = 0; x < 512; x++) d0[x] = src[x];
        for (int x = 0; x < 512; x++) d1[x] = d0[x];
    }
}

static void nueva_linea(struct snes *s)
{
    s->v++;
    s->renderizada = s->hdma_hecha = s->refresco_hecho = s->irq_hecha = 0;
    if (s->auto_joy_cont > 0) s->auto_joy_cont--;
    if (s->v >= s->lineas) {
        s->v = 0; s->vblank = 0; s->rdnmi &= 0x7F;
        s->ppu.stat77 &= 0x3F;
        s->alto = alto_visible(s);
        s->entrelazado = s->ppu.setini & 1;
        for (int y = 0; y < 480; y++) s->linea_alta[y] = 0;
        hdma_inicio(s);
    }
    if (s->v == s->alto + 1) {                                     /* empieza el VBlank */
        s->vblank = 1;
        s->rdnmi |= 0x80;
        if (s->nmitimen & 0x80) s->cpu.nmi = 1;
        snes_ppu_vblank(s);
        if (s->nmitimen & 1) {                                      /* lectura automatica de los mandos */
            s->joy[0] = s->botones[0]; s->joy[1] = s->botones[1]; s->joy[2] = s->joy[3] = 0;
            s->auto_joy_cont = 3;
        }
        fin_de_cuadro(s);
        s->cuadro_listo = 1; s->cuadros++;
    }
}

static int64_t irq_h(const struct snes *s)
{
    int modo = (s->nmitimen >> 4) & 3;
    if (!modo || s->irq_hecha) return -1;
    if (modo != 1 && s->v != s->vtime) return -1;
    if (modo == 2) return 10;
    if (s->htime > 339) return -1;
    return (int64_t)s->htime * 4 + 14;
}

static void eventos(struct snes *s)
{
    s->en_evento = 1;
    for (;;) {
        int64_t ih = irq_h(s);
        if (ih >= 0 && s->h >= ih) { s->irq_hecha = 1; s->timeup = 0x80; s->cpu.irq = 1; continue; }
        if (!s->refresco_hecho && s->h >= 538) { s->refresco_hecho = 1; s->h += 40; s->maestro += 40; continue; }
        if (!s->renderizada && s->h >= 1096) {
            s->renderizada = 1;
            if (s->v >= 1 && s->v <= s->alto && s->destino) snes_ppu_linea(s, s->v);
            continue;
        }
        if (!s->hdma_hecha && s->h >= 1104) { s->hdma_hecha = 1; if (s->v < s->alto) hdma_linea(s); continue; }
        if (s->h >= LINEA) { s->h -= LINEA; nueva_linea(s); continue; }
        break;
    }
    int64_t p = LINEA, ih = irq_h(s);
    if (ih >= 0 && ih < p) p = ih;
    if (!s->refresco_hecho && 538 < p) p = 538;
    if (!s->renderizada && 1096 < p) p = 1096;
    if (!s->hdma_hecha && 1104 < p) p = 1104;
    s->prox = p;
    s->en_evento = 0;
}

/* ================================================================ la consola */
void snes_reinicia(struct snes *s)
{
    s->cpu.ctx = s; s->cpu.lee = c_lee; s->cpu.esc = c_esc; s->cpu.io = c_io;
    s->nmitimen = 0; s->wrio = 0xFF; s->memsel = 0; s->rdnmi = 0x02; s->timeup = 0; s->hdmaen = 0;
    s->htime = s->vtime = 0x1FF; s->auto_joy_cont = 0; s->estrobo = 0;
    for (int c = 0; c < 8; c++) { struct snes_dma *d = &s->dma[c]; d->ctrl = 0xFF; d->dest = 0xFF; d->a = 0xFFFF; d->banco = 0xFF; d->cuenta = 0xFFFF; d->hbanco = 0xFF; d->ha = 0xFFFF; d->linea = 0xFF; d->sin_uso = 0xFF; }
    s->h = 0; s->v = 0; s->prox = 0; s->lineas = s->region_pal ? 312 : 262;
    s->renderizada = s->hdma_hecha = s->refresco_hecho = s->irq_hecha = 0;
    s->vblank = 0; s->cuadro_listo = 0; s->en_dma = 0; s->en_evento = 0; s->alto = 224;
    snes_ppu_reinicia(s);
    snes_apu_reinicia(s);
    s->apu_maestro = s->maestro;
    s->cpu.irq = 0; s->cpu.nmi = 0;
    c65816_reinicia(&s->cpu);
    s->n = 0; s->acc_n = 0;
}

int snes_carga(struct snes *s, uint8_t *rom, uint32_t tam, int region)
{
    int mapa; uint32_t ini; const char *chip;
    if (!snes_cabecera(rom, tam, &mapa, &ini, &chip)) return -1;
    if (chip) return -2;
    int frec = s->frec_salida;
    cero(s, (uint32_t)offsetof(struct snes, pantalla));
    s->frec_salida = frec;
    s->rom = rom + ini; s->rom_tam = tam - ini; s->mapa = mapa;
    const uint8_t *c = s->rom + (mapa == 0 ? 0x7FC0 : mapa == 1 ? 0xFFC0 : 0x40FFC0);
    s->sram_tam = c[0x18] && c[0x18] <= 7 ? 1024u << c[0x18] : 0;
    for (uint32_t i = 0; i < sizeof s->sram; i++) s->sram[i] = 0xFF;
    uint8_t dest = c[0x19];
    int pal = (dest >= 0x02 && dest <= 0x0C) || dest == 0x11;
    s->region_pal = region == 2 ? 1 : region >= 0 ? 0 : pal;
    int k = 0; for (int i = 0; i < 21 && k < (int)sizeof s->titulo - 1; i++) { uint8_t ch = c[i]; s->titulo[k++] = (char)(ch >= 0x20 && ch < 0x7F ? ch : ' '); }
    while (k > 0 && s->titulo[k - 1] == ' ') k--;
    s->titulo[k] = 0;
    for (uint32_t i = 0; i < sizeof s->wram; i++) s->wram[i] = 0x55;
    mapea(s);
    snes_reinicia(s);
    return 0;
}

void snes_cuadro(struct snes *s)
{
    s->cuadro_listo = 0;
    long tope = 0;
    while (!s->cuadro_listo && tope++ < 2000000) { if (s->deco_traza) s->deco_traza(s->deco_ctx, (uint32_t)s->cpu.pb << 16 | s->cpu.pc, s->cpu.p, s->cpu.e); c65816_paso(&s->cpu); }   /* SOMA_779 */
    snes_apu_pon_al_dia(s);
}
int snes_ancho(const struct snes *s) { return s->alta_res ? 512 : 256; }
int snes_alto(const struct snes *s) { return s->alta_res ? 2 * s->alto : s->alto; }   /* entrelazado: siempre en alta */

/* ================================================================ sonido: de 32 kHz a la frecuencia de salida */
void snes_pon_salida(struct snes *s, int frec) { s->frec_salida = frec; s->n = 0; s->pos_rs = 0; s->acc_n = 0; }
void snes_apu_muestra(struct snes *s, int16_t l, int16_t r)
{
    if (s->frec_salida <= 0) return;
    /* interpolacion lineal entre la muestra anterior (acc_l/acc_r) y esta */
    s->pos_rs += (uint32_t)s->frec_salida;
    while (s->pos_rs >= 32000) {
        s->pos_rs -= 32000;
        int32_t f = (int32_t)((uint64_t)(s->frec_salida - s->pos_rs) * 256 / (uint32_t)s->frec_salida);   /* donde cae entre las dos */
        if (f < 0) f = 0;
        if (f > 256) f = 256;
        if (s->n + 2 <= (int)(sizeof s->buf / sizeof s->buf[0])) {
            s->buf[s->n++] = (int16_t)(s->acc_l + ((l - s->acc_l) * f >> 8));
            s->buf[s->n++] = (int16_t)(s->acc_r + ((r - s->acc_r) * f >> 8));
        }
    }
    s->acc_l = l; s->acc_r = r;
}
int snes_saca(struct snes *s, int16_t *out, int max)
{
    int k = s->n / 2; if (k > max) k = max;
    for (int i = 0; i < k * 2; i++) out[i] = s->buf[i];
    int resto = s->n - k * 2;
    for (int i = 0; i < resto; i++) s->buf[i] = s->buf[k * 2 + i];
    s->n = resto;
    return k;
}

/* ================================================================ partidas guardadas */
#define EST_HASTA ((uint32_t)offsetof(struct snes, buf))
uint32_t snes_estado_tam(void) { return 8 + EST_HASTA; }
uint32_t snes_estado_guarda(const struct snes *s, uint8_t *b, uint32_t cap)
{
    uint32_t t = snes_estado_tam();
    if (cap < t) return 0;
    uint32_t m = EST_MAGIA; cp(b, &m, 4); cp(b + 4, &t, 4); cp(b + 8, s, EST_HASTA);
    return t;
}
int snes_estado_carga(struct snes *s, const uint8_t *b, uint32_t len)
{
    uint32_t m, t;
    if (len < 8) return -1;
    cp(&m, b, 4); cp(&t, b + 4, 4);
    if (m != EST_MAGIA || t != snes_estado_tam() || len < t) return -1;
    uint32_t rt, st; int mp;
    cp(&rt, b + 8 + offsetof(struct snes, rom_tam), 4); cp(&st, b + 8 + offsetof(struct snes, sram_tam), 4); cp(&mp, b + 8 + offsetof(struct snes, mapa), sizeof mp);
    if (rt != s->rom_tam || st != s->sram_tam || mp != s->mapa) return -1;
    uint8_t *rom = s->rom; int frec = s->frec_salida; uint16_t bot[2] = { s->botones[0], s->botones[1] }; uint32_t *dest = s->destino;
    cp(s, b + 8, EST_HASTA);
    s->rom = rom; s->destino = dest; s->botones[0] = bot[0]; s->botones[1] = bot[1];
    s->frec_salida = frec; s->n = 0; s->pos_rs = 0; s->acc_n = 0;
    s->cpu.ctx = s; s->cpu.lee = c_lee; s->cpu.esc = c_esc; s->cpu.io = c_io;
    s->en_evento = 0; s->en_dma = 0;
    if (s->v < 0 || s->v >= 312) s->v = 0;
    if (s->h < 0 || s->h >= LINEA) s->h = 0;
    if (s->alto != 224 && s->alto != 239) s->alto = 224;
    s->lineas = s->region_pal ? 312 : 262;
    s->prox = s->h;
    s->wram_dir &= 0x1FFFF;
    for (int i = 0; i < 8; ++i) {                                      /* SOMA_571_FUZZ_ARCHIVOS: indices de las voces dentro de sus tablas */
        struct snes_voz *vz = &s->apu.v[i];
        if (vz->buf_pos < 0 || vz->buf_pos >= 12) vz->buf_pos = 0;
        if (vz->brr_pos < 0 || vz->brr_pos >= 8) vz->brr_pos = 0;
        vz->brr_pos &= ~1;
        if (vz->env_modo < 0 || vz->env_modo > 3) vz->env_modo = 3;
    }
    s->apu.eco_hist_pos &= 7;
    if (s->apu.eco_pos < 0 || s->apu.eco_pos >= 0x10000) s->apu.eco_pos = 0;
    mapea(s);
    snes_apu_reinicia_punteros(s);
    return 0;
}
