/* SOMA_708_ATARI7800: el Atari 7800 (ver a78.h) */
#include "a78.h"
#include "a26_paleta.h"
#include <stddef.h>

#define RELOJES_LINEA 454               /* a 7,16 MHz; la CPU va a la cuarta parte */
#define HBLANK 28                       /* SOMA_740: relojes de la linea antes de la DMA de MARIA */
#define PRIMERA 16                      /* la primera linea con DMA */
#define EST_MAGIA 0x38303741u           /* "A708" */

static void cp(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }
static void cero(void *d, uint32_t n) { uint8_t *a = (uint8_t *)d; while (n--) *a++ = 0; }

int a78_cabecera(const uint8_t *r, uint32_t tam)
{
    static const char F[9] = { 'A', 'T', 'A', 'R', 'I', '7', '8', '0', '0' };
    if (tam < 128 + 4096) return 0;
    for (int i = 0; i < 9; i++) if (r[1 + i] != (uint8_t)F[i]) return 0;
    return 1;
}

/* ---------------------------------------------------------------- el cartucho */
static uint8_t cart_lee(struct a78 *m, uint16_t a)
{
    if (m->supergame) {
        if (a >= 0xC000) return m->rom[(m->bancos - 1) * 0x4000u + (a & 0x3FFF)];
        if (a >= 0x8000) return m->rom[((m->banco + (uint32_t)m->sg144) % m->bancos) * 0x4000u + (a & 0x3FFF)];   /* SOMA_725: en los de 144 KB, uno mas */
        if (m->ram4000) return m->xram[a & 0x3FFF];
        if (m->sg144) return m->rom[a & 0x3FFF];                         /* SOMA_725: el banco 0, fijo en 4000 */
        return m->rom[((m->bancos >= 2 ? m->bancos - 2 : 0)) * 0x4000u + (a & 0x3FFF)];
    }
    uint32_t base = 0x10000u - (m->rom_tam > 0xC000u ? 0xC000u : m->rom_tam);
    if (a < base) return 0xFF;
    return m->rom[a - base];
}

uint32_t a78_rom_dir(const struct a78 *m, uint16_t a)                    /* SOMA_786: como cart_lee, sin leer */
{
    if (a < 0x4000) return 0xFFFFFFFFu;
    if (m->supergame) {
        if (a >= 0xC000) return (m->bancos - 1) * 0x4000u + (a & 0x3FFF);
        if (a >= 0x8000) return ((m->banco + (uint32_t)m->sg144) % m->bancos) * 0x4000u + (a & 0x3FFF);
        if (m->ram4000) return 0xFFFFFFFFu;
        if (m->sg144) return a & 0x3FFF;
        return (m->bancos >= 2 ? m->bancos - 2 : 0) * 0x4000u + (a & 0x3FFF);
    }
    uint32_t base = 0x10000u - (m->rom_tam > 0xC000u ? 0xC000u : m->rom_tam);
    return a >= base ? a - base : 0xFFFFFFFFu;
}
/* ---------------------------------------------------------------- el bus */
/* el temporizador del RIOT: t_cnt son ciclos (INTIM * intervalo + lo que falta); al pasar de 0 cuenta de 1 en 1 desde FF */
static void riot_tick(struct a78 *m, int c)
{
    m->t_cnt -= c;
    if (m->t_cnt >= 0) return;
    if (!m->t_irq) { m->t_irq = 1; m->t_div = 0; }
    m->t_cnt = (256 + m->t_cnt % 256) % 256;
}
static uint8_t intim(const struct a78 *m) { static const uint16_t D[4] = { 1, 8, 64, 1024 }; return (uint8_t)(m->t_cnt / D[m->t_div & 3]); }
static uint8_t tia_lee(struct a78 *m, uint8_t r)
{
    uint8_t b0 = m->botones[0], b1 = m->botones[1];
    switch (r & 0x0F) {
    case 0x08: return (b0 & A78_B2) ? 0x80 : 0;                         /* INPT0: el boton derecho del jugador 1 */
    case 0x09: return (b0 & A78_B1) ? 0x80 : 0;                         /* INPT1: el izquierdo */
    case 0x0A: return (b1 & A78_B2) ? 0x80 : 0;
    case 0x0B: return (b1 & A78_B1) ? 0x80 : 0;
    case 0x0C: return (b0 & (A78_B1 | A78_B2)) ? 0 : 0x80;              /* INPT4: el del 2600, a 0 al pulsar */
    case 0x0D: return (b1 & (A78_B1 | A78_B2)) ? 0 : 0x80;
    default: return 0;
    }
}
static uint8_t joy_nibble(uint8_t b) { return (uint8_t)(~(((b & A78_DCHA) ? 8 : 0) | ((b & A78_IZQ) ? 4 : 0) | ((b & A78_ABAJO) ? 2 : 0) | ((b & A78_ARRIBA) ? 1 : 0)) & 15); }
uint8_t a78_lee(struct a78 *m, uint16_t a)
{
    if (a >= 0x4000) return (m->supergame && a < 0x8000 && m->ram4000) ? m->xram[a & 0x3FFF] : cart_lee(m, a);
    if (a >= 0x1800) return m->ram[(a - 0x1800) & 0xFFF];
    if (a < 0x400) {
        uint16_t b = a & 0x3FF;
        if ((b & 0xFF) < 0x20 && b < 0x200) return tia_lee(m, (uint8_t)b);
        if ((b & 0xFF) < 0x40 && b < 0x200) {
            uint8_t r = b & 0x1F;
            if (r == 0x08) { int vb = m->linea < PRIMERA || m->linea >= PRIMERA + (m->pal ? 293 : 243); return vb ? 0x80 : 0; }   /* MSTAT */
            return m->maria[r];
        }
        if (b < 0x200) return m->ram[0x800 + (b & 0x1FF)];
        if (b >= 0x280 && b < 0x300) {
            switch (b & 0x1F) {
            case 0x00: case 0x10: return (uint8_t)(joy_nibble(m->botones[0]) << 4 | joy_nibble(m->botones[1]));
            case 0x01: case 0x11: return m->swacnt;
            case 0x02: case 0x12: {                                     /* SWCHB: Reset, Select y Pausa, a 0 al pulsar */
                uint8_t v = 0xFF;
                if (m->consola & A78_RESET) v &= (uint8_t)~1;
                if (m->consola & A78_SELECT) v &= (uint8_t)~2;
                if (m->consola & A78_PAUSA) v &= (uint8_t)~8;
                return v;
            }
            case 0x03: case 0x13: return m->swbcnt;
            case 0x04: case 0x14: case 0x06: case 0x16: return intim(m);
            case 0x05: case 0x15: case 0x07: case 0x17: { uint8_t r = m->t_irq ? 0x80 : 0; return r; }
            default: return 0;
            }
        }
        return 0;
    }
    if (a >= 0x480 && a < 0x500) return m->riot_ram[a & 0x7F];
    return 0xFF;
}
void a78_esc(struct a78 *m, uint16_t a, uint8_t v)
{
    if (a >= 0x4000) {
        if (m->supergame && a < 0x8000 && m->ram4000) { m->xram[a & 0x3FFF] = v; return; }
        if (m->supergame && a >= 0x8000 && a < 0xC000) m->banco = v;
        return;
    }
    if (a >= 0x1800) { m->ram[(a - 0x1800) & 0xFFF] = v; return; }
    if (a < 0x400) {
        uint16_t b = a & 0x3FF;
        if ((b & 0xFF) < 0x20 && b < 0x200) {
            switch (b & 0x1F) {
            case 0x01: m->vblank_tia = v; break;
            case 0x15: m->audc[0] = v & 15; break;
            case 0x16: m->audc[1] = v & 15; break;
            case 0x17: m->audf[0] = v & 31; break;
            case 0x18: m->audf[1] = v & 31; break;
            case 0x19: m->audv[0] = v & 15; break;
            case 0x1A: m->audv[1] = v & 15; break;
            default: break;
            }
            return;
        }
        if ((b & 0xFF) < 0x40 && b < 0x200) {
            uint8_t r = b & 0x1F;
            if (r == 0x04) { m->wsync = 1; return; }                     /* WSYNC */
            if (r == 0x08) return;
            m->maria[r] = v; return;
        }
        if (b < 0x200) { m->ram[0x800 + (b & 0x1FF)] = v; return; }
        if (b >= 0x280 && b < 0x300) {
            switch (b & 0x1F) {
            case 0x01: m->swacnt = v; break;
            case 0x03: m->swbcnt = v; break;
            case 0x14: case 0x15: case 0x16: case 0x17: {
                static const uint16_t D[4] = { 1, 8, 64, 1024 };
                m->t_div = (uint16_t)(b & 3); m->t_cnt = (int32_t)v * D[b & 3]; m->t_irq = 0;
                break;
            }
            default: break;
            }
        }
        return;
    }
    if (a >= 0x480 && a < 0x500) m->riot_ram[a & 0x7F] = v;
}
static uint8_t lee_cb(void *c, uint16_t a) { return a78_lee((struct a78 *)c, a); }
static void esc_cb(void *c, uint16_t a, uint8_t v) { a78_esc((struct a78 *)c, a, v); }

/* ---------------------------------------------------------------- MARIA */
/* SOMA_740_A7800_MARIA: la linea de MARIA como la de verdad: 160 celdas de 5 bits (paleta y color); cada celda son dos puntos de 320
 * y el modo de lectura (CTRL) decide al mostrarla que color sale en cada uno. Antes se pintaba directamente en 320 con un modo
 * por objeto y 320B/320D estaban cambiados (y 160B salia el doble de ancho): los juegos en 320 salian con letras dobles */
static void celda1(struct a78 *m, uint8_t d, int canguro)              /* modo de escritura 0: 2 bits */
{
    if (m->hpos < 160) { if (d) m->celdas[m->hpos] = (uint8_t)(m->cpal | d); else if (canguro) m->celdas[m->hpos] = m->cpal; }
    m->hpos = (uint8_t)(m->hpos + 1);
}
static void celda2(struct a78 *m, uint8_t alto, uint8_t bajo, int canguro)   /* modo de escritura 1: 2 bits y 2 de paleta */
{
    uint8_t c = (uint8_t)((m->cpal & 0x10) | alto | bajo);
    if (((c & 3) || canguro) && m->hpos < 160) m->celdas[m->hpos] = c;
    m->hpos = (uint8_t)(m->hpos + 1);
}
static int hueco(const struct a78 *m, uint16_t a) { return (a & 0x8000) && ((m->zona_h16 && (a & 0x1000)) || (m->zona_h8 && (a & 0x0800))); }
static void grafico(struct a78 *m, uint16_t a, int wm, int canguro)
{
    if (hueco(m, a)) return;                                             /* un hueco de la DMA: no lee nada ni avanza */
    if (m->deco_graf) m->deco_graf(m->deco_ctx, a, wm, m->maria[0x1C] & 3);   /* SOMA_786 */
    uint8_t d = a78_lee(m, a);
    if (wm) { celda2(m, d & 12, (uint8_t)((d >> 6) & 3), canguro); celda2(m, (uint8_t)((d >> 4) & 3), (uint8_t)((d & 3) << 2), canguro); }
    else { celda1(m, (uint8_t)(d >> 6), canguro); celda1(m, (uint8_t)((d >> 4) & 3), canguro); celda1(m, (uint8_t)((d >> 2) & 3), canguro); celda1(m, d & 3, canguro); }
}
/* las 160 celdas, a 320 puntos con el modo de lectura y los colores de ahora */
static void muestra(const struct a78 *m, const uint8_t *cel, uint32_t *o)
{
    uint8_t ctrl = m->maria[0x1C]; int rm = ctrl & 3; uint8_t mata = (ctrl & 0x80) ? 0x0F : 0xFF;
    for (int x = 0; x < A78_ANCHO; x++) {
        uint8_t c = cel[x >> 1], k;
        if (rm < 2) k = c;                                                               /* 160A/160B: los dos puntos iguales */
        else if (rm == 2) k = (x & 1) ? (uint8_t)((c & 16) | ((c & 4) >> 2) | ((c & 1) << 1)) : (uint8_t)((c & 16) | ((c & 8) >> 3) | (c & 2));   /* 320B/320D */
        else k = (x & 1) ? (uint8_t)((c & 28) | ((c & 1) << 1)) : (uint8_t)(c & 30);   /* 320A/320C */
        o[x] = m->paleta[(uint8_t)(m->maria[(k & 3) ? k : 0] & mata)];
    }
}
static void zona_carga(struct a78 *m)
{
    uint8_t b0 = a78_lee(m, m->dll);
    m->dl = (uint16_t)(a78_lee(m, (uint16_t)(m->dll + 1)) << 8 | a78_lee(m, (uint16_t)(m->dll + 2)));
    m->zona_ofs = b0 & 15; m->zona_dli = b0 >> 7; m->zona_h16 = (b0 >> 6) & 1; m->zona_h8 = (b0 >> 5) & 1;
    m->dll = (uint16_t)(m->dll + 3);
    /* SOMA_740_A7800_DLI: la DLI de una zona salta al leer su entrada, al acabar la DMA de la ultima linea de la zona de antes: asi el
     * juego prepara la zona (CHARBASE, colores, CTRL) antes de que empiece. Antes saltaba al acabar la propia zona: una zona tarde,
     * y los textos y graficos salian con los registros de la zona anterior (asi lo hacen ProSystem y MAME) */
    if (m->zona_dli) m->cpu.nmi_pend = 1;
}
#define DMA_TOPE 430                    /* SOMA_740: relojes de DMA de una linea como mucho */
static int linea_dma(struct a78 *m, int primera)
{
    for (int i = 0; i < 160; i++) m->celdas[i] = 0;
    uint8_t ctrl = m->maria[0x1C];
    int canguro = (ctrl >> 2) & 1, cw = (ctrl >> 4) & 1, dma = primera ? 24 : 16;   /* el arranque (la primera linea del cuadro, mas) */
    uint16_t p = m->dl;
    while (dma < DMA_TOPE) {
        uint8_t b1 = a78_lee(m, (uint16_t)(p + 1));
        if (!(b1 & 0x5F)) break;
        uint8_t lo = a78_lee(m, p), hi = a78_lee(m, (uint16_t)(p + 2)); int ancho, ind = 0;
        if (b1 & 0x1F) {                                                 /* cabecera de 4 bytes */
            m->cpal = (uint8_t)((b1 & 0xE0) >> 3); m->hpos = a78_lee(m, (uint16_t)(p + 3)); ancho = 32 - (b1 & 31);
            p = (uint16_t)(p + 4); dma += 8;
        } else {                                                         /* de 5: el modo de escritura (se queda) y el indirecto */
            uint8_t pw = a78_lee(m, (uint16_t)(p + 3));
            m->cpal = (uint8_t)((pw & 0xE0) >> 3); m->hpos = a78_lee(m, (uint16_t)(p + 4)); ind = (b1 >> 5) & 1; m->wm = b1 >> 7;
            ancho = (pw & 31) ? 32 - (pw & 31) : 32;
            p = (uint16_t)(p + 5); dma += 10;
        }
        int hueco_visto = 0;
        if (!ind) {
            uint16_t g = (uint16_t)((((hi + m->zona_ofs) & 0xFF) << 8) | lo);
            for (int i = 0; i < ancho && dma < DMA_TOPE; i++, g++) {
                if (hueco(m, g)) { if (!hueco_visto) { dma += 3; hueco_visto = 1; } } else dma += 3;
                grafico(m, g, m->wm, canguro);
            }
        } else {
            uint16_t q = (uint16_t)(hi << 8 | lo);
            for (int i = 0; i < ancho && dma < DMA_TOPE; i++) {
                uint16_t g = (uint16_t)((((m->maria[0x14] + m->zona_ofs) & 0xFF) << 8) | a78_lee(m, q++));
                if (hueco(m, g)) { if (!hueco_visto) { dma += cw ? 9 : 6; hueco_visto = 1; } } else dma += cw ? 9 : 6;
                grafico(m, g, m->wm, canguro);
                if (cw) grafico(m, (uint16_t)(g + 1), m->wm, canguro);
            }
        }
    }
    if (m->zona_ofs == 0) dma += 8;                                      /* la ultima linea de la zona */
    return dma;
}
int a78_linea_dma(struct a78 *m, uint32_t *o)                           /* las pruebas: una linea, mostrada al momento */
{
    int dma = linea_dma(m, 0);
    if (o) muestra(m, m->celdas, o);
    return dma;
}

/* ---------------------------------------------------------------- un cuadro */
static void sonido(struct a78 *m)
{
    int v = 0;
    for (int i = 0; i < 2; i++) { a26_canal_tick(&m->son[i], m->audc[i], m->audf[i]); if (m->son[i].sal) v += m->audv[i]; }
    if (m->frec_salida <= 0) return;
    uint32_t ticks = (uint32_t)(m->lineas * 2) * (m->pal ? 50u : 60u);
    m->frac += (uint32_t)m->frec_salida;
    while (m->frac >= ticks) {
        m->frac -= ticks;
        int32_t x = v * 1000;
        int32_t y = x - m->hp_x + m->hp_y * 1015 / 1024; m->hp_x = x; m->hp_y = y;
        if (y > 32767) y = 32767;
        if (y < -32768) y = -32768;
        if (m->n + 2 <= 4096) { m->buf[m->n++] = (int16_t)y; m->buf[m->n++] = (int16_t)y; }
    }
}
static void cpu_hasta(struct a78 *m, int32_t relojes)
{
    m->frac_cpu += relojes;
    while (m->frac_cpu >= 4 && !m->wsync) { if (m->deco_traza) m->deco_traza(m->deco_ctx, m->cpu.pc); int c = c6502_paso(&m->cpu); m->frac_cpu -= c * 4; riot_tick(m, c); }   /* SOMA_786 */
}
#define ACTIVA (RELOJES_LINEA - 320)    /* SOMA_740: donde empieza la parte visible de la linea */
void a78_cuadro(struct a78 *m)
{
    int fin = PRIMERA + (m->pal ? 293 : 243);
    for (m->linea = 0; m->linea < m->lineas; m->linea++) {
        int l = m->linea, dma = 0;
        /* SOMA_740_A7800_HBLANK: la CPU corre el principio de la linea (28 relojes) antes de que MARIA lea la imagen: lo que se
         * escribe justo tras un WSYNC ya vale para esa linea */
        cpu_hasta(m, HBLANK);
        int dma_on = (m->maria[0x1C] & 0x60) == 0x40, hay = 0;
        if (dma_on && l >= PRIMERA && l < fin) {
            if (l == PRIMERA) { m->dll = (uint16_t)(m->maria[0x0C] << 8 | m->maria[0x10]); zona_carga(m); }
            dma = linea_dma(m, l == PRIMERA); hay = 1;
            if (l > PRIMERA) {                                           /* (la primera linea repite la de la zona: asi MARIA) */
                if (m->zona_ofs == 0) zona_carga(m);                     /* la zona acaba: la siguiente (y su DLI) */
                else m->zona_ofs--;
            }
        }
        /* SOMA_740_A7800_MARIA: MARIA prepara una linea mientras ensena la anterior; los colores, los de cuando se ve */
        int32_t t = HBLANK + dma;
        int parada = dma >= DMA_TOPE;                                    /* la DMA ocupa la linea: la CPU espera a la siguiente */
        if (!parada && t < ACTIVA) { cpu_hasta(m, ACTIVA - t); t = ACTIVA; }
        int fila = l - PRIMERA;
        if (m->destino && fila >= 0 && fila < A78_ALTO) {
            uint32_t *o = m->destino + fila * A78_ANCHO;
            if (m->previa_hay) muestra(m, m->previa, o);
            else { uint32_t c = (m->maria[0x1C] & 8) ? 0 : m->paleta[m->maria[0]]; for (int i = 0; i < A78_ANCHO; i++) o[i] = c; }
        }
        if (hay) { for (int i = 0; i < 160; i++) m->previa[i] = m->celdas[i]; }
        m->previa_hay = hay;
        if (parada) { m->frac_cpu = 0; m->wsync = 0; }
        else {
            cpu_hasta(m, RELOJES_LINEA - t);
            if (m->wsync) { m->wsync = 0; if (m->frac_cpu > 0) m->frac_cpu = 0; }
        }
        sonido(m); sonido(m);
    }
    m->linea = 0;
    m->cuadros++; m->cuadro_listo = 1;
}
void a78_pon_salida(struct a78 *m, int frec) { m->frec_salida = frec; m->frac = 0; m->n = 0; }
int a78_saca(struct a78 *m, int16_t *o, int max)
{
    int n = m->n / 2; if (n > max) n = max;
    for (int i = 0; i < n * 2; i++) o[i] = m->buf[i];
    int resto = m->n - n * 2;
    for (int i = 0; i < resto; i++) m->buf[i] = m->buf[n * 2 + i];
    m->n = resto;
    return n;
}

/* ---------------------------------------------------------------- carga */
void a78_reinicia(struct a78 *m)
{
    uint8_t bot[2] = { m->botones[0], m->botones[1] }, con = m->consola;
    cero(m, (uint32_t)offsetof(struct a78, rom));
    m->botones[0] = bot[0]; m->botones[1] = bot[1]; m->consola = con;
    m->lineas = m->pal ? 313 : 263;
    m->wm = 0;
    m->maria[0x1C] = 0x60;                                               /* DMA apagado hasta que el juego lo encienda */
    m->t_div = 3; m->t_cnt = 0xFF * 1024;
    m->cpu.ctx = m; m->cpu.lee = lee_cb; m->cpu.esc = esc_cb; m->cpu.decimal = 1;
    for (int i = 0; i < 2; i++) { m->son[i].p4 = 15; m->son[i].p5 = 31; m->son[i].p9 = 511; }
    c6502_reinicia(&m->cpu);
    a78_pon_salida(m, m->frec_salida);
}
int a78_carga(struct a78 *m, const uint8_t *rom, uint32_t tam, int region, const char *ruta)
{
    int cab = a78_cabecera(rom, tam), fs = m->frec_salida;
    uint8_t tipo = cab ? rom[54] : 0, tv = cab ? rom[57] : 0;
    if (cab) { rom += 128; tam -= 128; }
    if (tam < 2048 || tam > 512u * 1024u) return -1;
    m->rom = rom; m->rom_tam = tam;
    m->deco_traza = 0; m->deco_graf = 0; m->deco_ctx = 0;               /* SOMA_786: sin el Deconstructor */
    m->supergame = (tipo & 2) || tam > 0xC000u;
    m->ram4000 = (tipo & 4) != 0;
    m->bancos = tam / 0x4000u; if (m->supergame && m->bancos < 2) return -1;
    m->sg144 = m->supergame && m->bancos == 9;                           /* SOMA_725 */
    m->pal = region >= 0 ? region == 2 : (tv & 1);
    m->frec_salida = fs;
    /* la paleta: la del 2600 con las luminancias impares a medio camino */
    for (int c = 0; c < 256; c++) {
        uint32_t a = A26_PAL_NTSC[c >> 1];
        if (c & 1) {
            uint32_t b = (c >> 1) % 8 == 7 ? 0xFFFFFF : A26_PAL_NTSC[(c >> 1) + 1];
            a = (((a >> 16 & 255) + (b >> 16 & 255)) / 2) << 16 | (((a >> 8 & 255) + (b >> 8 & 255)) / 2) << 8 | ((a & 255) + (b & 255)) / 2;
        }
        m->paleta[c] = a;
    }
    const char *n = ruta ? ruta : ""; for (const char *s = n; *s; s++) if (*s == '/') n = s + 1;
    int k = 0; while (n[k] && n[k] != '.' && k < 38) { m->titulo[k] = n[k]; k++; }
    m->titulo[k] = 0;
    a78_reinicia(m);
    return 0;
}

/* ---------------------------------------------------------------- partidas guardadas */
#define EST_HASTA ((uint32_t)offsetof(struct a78, rom))
uint32_t a78_estado_tam(void) { return 8 + EST_HASTA; }
uint32_t a78_estado_guarda(const struct a78 *m, uint8_t *b, uint32_t cap)
{
    uint32_t t = a78_estado_tam();
    if (cap < t) return 0;
    uint32_t g = EST_MAGIA; cp(b, &g, 4); cp(b + 4, &t, 4);
    cp(b + 8, m, EST_HASTA);
    return t;
}
int a78_estado_carga(struct a78 *m, const uint8_t *b, uint32_t n)
{
    uint32_t g, t;
    if (n < 8) return -1;
    cp(&g, b, 4); cp(&t, b + 4, 4);
    if (g != EST_MAGIA || t != a78_estado_tam() || n < t) return -1;
    uint8_t bot[2] = { m->botones[0], m->botones[1] }, con = m->consola;
    cp(m, b + 8, EST_HASTA);
    m->botones[0] = bot[0]; m->botones[1] = bot[1]; m->consola = con;
    m->cpu.ctx = m; m->cpu.lee = lee_cb; m->cpu.esc = esc_cb; m->cpu.decimal = 1;
    m->lineas = m->pal ? 313 : 263; m->linea = 0; m->t_div &= 3;
    if (m->t_cnt < 0 || m->t_cnt > 0xFF * 1024) m->t_cnt = 0;
    if (m->frac_cpu < -4000 || m->frac_cpu > 4000) m->frac_cpu = 0;
    for (int i = 0; i < 2; i++) { m->audc[i] &= 15; m->audf[i] &= 31; m->audv[i] &= 15; struct a26_canal *c = &m->son[i]; c->p4 &= 15; c->p5 &= 31; c->p9 &= 511; if (c->div < 0 || c->div > 31) c->div = 0; if (c->c31 < 0 || c->c31 > 30) c->c31 = 0; if (c->div3 < 0 || c->div3 > 2) c->div3 = 0; }
    m->frac = 0; m->n = 0;
    return 0;
}
