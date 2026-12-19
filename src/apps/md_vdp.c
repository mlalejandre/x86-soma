/* SOMA_372_MEGADRIVE: ver md_vdp.h */
#include "md_vdp.h"

#ifndef SH14
#define SH14 1
#endif
static uint32_t rd16(const struct vdp *v, uint32_t a) { a &= 0xFFFE; return (uint32_t)v->vram[a] << 8 | v->vram[a + 1]; }
static uint32_t nivel8(uint32_t n4) { return n4 * 17u; }
static int g_bajo;                                   /* registro 0, bit 2 a cero: solo el bit bajo de cada componente */
static uint32_t color(uint16_t c, int modo)      /* modo 0 normal, 1 sombra, 2 brillo */
{
    uint32_t r = (c >> 1) & 7, g = (c >> 5) & 7, b = (c >> 9) & 7;
    if (g_bajo) { r &= 1; g &= 1; b &= 1; }
    if (modo == 0) { r <<= 1; g <<= 1; b <<= 1; }
    else if (modo == 2) { r += 7; g += 7; b += 7; }
    return nivel8(r) << 16 | nivel8(g) << 8 | nivel8(b);
}

void vdp_reinicia(struct vdp *v, int pal)
{
    uint32_t *p = v->pantalla; void *ctx = v->ctx; uint16_t (*lb)(void *, uint32_t) = v->lee_bus;
    uint32_t *tv = v->ti_vram, *tc = v->ti_cram; uint32_t (*tb)(void *, uint32_t) = v->ti_bus;   /* SOMA_896 */
    uint8_t *z = (uint8_t *)v; for (unsigned i = 0; i < sizeof *v; i++) z[i] = 0;
    v->pantalla = p; v->ctx = ctx; v->lee_bus = lb;
    v->ti_vram = tv; v->ti_cram = tc; v->ti_bus = tb;
    v->pal = pal; v->lineas_cuadro = pal ? 313 : 262;
    v->estado = 0x3400 | 0x0200 | (pal ? 1 : 0);
    v->reg[1] = 0x04;                                 /* modo 5 por defecto (el BIOS no existe aqui) */
    v->reg[12] = 0x81; v->reg[15] = 2;
}
int vdp_alto(const struct vdp *v) { return (v->reg[1] & 0x08) && v->pal ? 240 : 224; }
int vdp_ancho(const struct vdp *v) { return (v->reg[12] & 0x01) ? 320 : 256; }

/* ---------------------------------------------------------------- escribir en VRAM/CRAM/VSRAM */
static void escribe(struct vdp *v, uint16_t d)
{
    uint32_t t0 = 0, t1 = 0;                                             /* SOMA_896_DECO_ORIGEN: las etiquetas de esta palabra */
    if (v->ti_vram) { t0 = v->ti_np > 0 ? v->ti_pend[0] : 0; t1 = v->ti_np > 1 ? v->ti_pend[1] : 0; v->ti_np = 0; }
    switch (v->codigo & 0x0F) {
    case 0x01: { uint32_t a = v->dir; if (a & 1) { d = (uint16_t)(d >> 8 | d << 8); uint32_t x = t0; t0 = t1; t1 = x; } a &= 0xFFFE; v->vram[a] = (uint8_t)(d >> 8); v->vram[a + 1] = (uint8_t)d;
                 if (v->ti_vram) { v->ti_vram[a] = t0; v->ti_vram[a + 1] = t1; } break; }
    case 0x03: { int i = (v->dir >> 1) & 63; v->cram[i] = d & 0x0EEE; if (v->ti_cram) v->ti_cram[i] = t0; break; }
    case 0x05: { int i = (v->dir >> 1) & 63; if (i < 40) v->vsram[i] = d & 0x07FF; break; }
    default: break;
    }
    v->dir = (uint16_t)(v->dir + v->reg[15]);
}
static void lee_previo(struct vdp *v)
{
    switch (v->codigo & 0x0F) {
    case 0x00: v->leido = (uint16_t)rd16(v, v->dir); break;
    case 0x04: { int i = (v->dir >> 1) & 63; v->leido = (uint16_t)((i < 40 ? v->vsram[i] : v->vsram[0]) & 0x07FF); break; }
    case 0x08: { int i = (v->dir >> 1) & 63; v->leido = v->cram[i] & 0x0EEE; break; }
    case 0x0C: { uint32_t a = v->dir ^ 1; v->leido = v->vram[a & 0xFFFF]; break; }   /* VRAM de 8 bits (no documentado) */
    default: v->leido = 0; break;
    }
}

/* ---------------------------------------------------------------- DMA */
static uint32_t largo_dma(const struct vdp *v) { uint32_t n = (uint32_t)v->reg[20] << 8 | v->reg[19]; return n ? n : 0x10000; }
static void dma_68k(struct vdp *v)
{
    uint32_t n = largo_dma(v);
    uint32_t src = ((uint32_t)(v->reg[23] & 0x7F) << 17) | ((uint32_t)v->reg[22] << 9) | ((uint32_t)v->reg[21] << 1);
    for (uint32_t i = 0; i < n; i++) {
        uint16_t d = v->lee_bus ? v->lee_bus(v->ctx, src) : 0;
        if (v->ti_vram && v->ti_bus) { v->ti_pend[0] = v->ti_bus(v->ctx, src); v->ti_pend[1] = v->ti_bus(v->ctx, src + 1); v->ti_np = 2; }   /* SOMA_896 */
        escribe(v, d);
        src = (src & 0xFE0000) | ((src + 2) & 0x1FFFF);
    }
    v->reg[19] = v->reg[20] = 0;
    v->reg[21] = (uint8_t)(src >> 1); v->reg[22] = (uint8_t)(src >> 9);
    /* SOMA_718_MD_FLUIDEZ: la 68000 se para mientras dura; cuanto, lo calcula md_core.c, que sabe en que linea y en que punto de
     * ella esta (antes se contaba aqui y siempre como si fuera con imagen: el bit del borrado vertical no se guarda en v->estado,
     * se calcula al leerlo, asi que la DMA de la interrupcion V costaba diez veces mas de la cuenta y los juegos se ralentizaban) */
    v->dma_ciclos += (int)n;
}
static void dma_relleno(struct vdp *v, uint16_t d)
{
    uint32_t n = largo_dma(v);
    for (uint32_t i = 0; i < n; i++) {
        switch (v->codigo & 0x0F) {
        case 0x01: v->vram[v->dir] = (uint8_t)(d >> 8); if (v->ti_vram) v->ti_vram[v->dir] = 0; break;
        case 0x03: v->cram[(v->dir >> 1) & 63] = d & 0x0EEE; break;
        case 0x05: { int k = (v->dir >> 1) & 63; if (k < 40) v->vsram[k] = d & 0x07FF; break; }
        default: break;
        }
        v->dir = (uint16_t)(v->dir + v->reg[15]);
    }
    uint32_t src = (uint32_t)v->reg[22] << 8 | v->reg[21]; src += n;
    v->reg[19] = v->reg[20] = 0; v->reg[21] = (uint8_t)src; v->reg[22] = (uint8_t)(src >> 8);
}
static void dma_copia(struct vdp *v)
{
    uint32_t n = largo_dma(v);
    uint32_t src = (uint32_t)v->reg[22] << 8 | v->reg[21];
    for (uint32_t i = 0; i < n; i++) {
        v->vram[v->dir] = v->vram[src & 0xFFFF];
        if (v->ti_vram) v->ti_vram[v->dir] = v->ti_vram[src & 0xFFFF];      /* SOMA_896 */
        src = (src + 1) & 0xFFFF;
        v->dir = (uint16_t)(v->dir + v->reg[15]);
    }
    v->reg[19] = v->reg[20] = 0; v->reg[21] = (uint8_t)src; v->reg[22] = (uint8_t)(src >> 8);
}

/* ---------------------------------------------------------------- puertos */
void vdp_esc_ctrl(struct vdp *v, uint16_t d)
{
    if (v->pendiente) {
        v->dir = (uint16_t)((v->dir & 0x3FFF) | ((d & 3) << 14));
        v->codigo = (uint8_t)((v->codigo & 0x03) | ((d >> 2) & 0x3C));
        v->pendiente = 0;
        if ((v->codigo & 0x20) && (v->reg[1] & 0x10)) {
            switch (v->reg[23] >> 6) {
            case 2: v->dma_fill_pend = 1; break;
            case 3: dma_copia(v); break;
            default: dma_68k(v); break;
            }
        } else if (!(v->codigo & 1)) lee_previo(v);
        return;
    }
    if ((d & 0xC000) == 0x8000) {
        int r = (d >> 8) & 0x1F;
        if (r < 24) v->reg[r] = (uint8_t)d;
        return;
    }
    v->dir = (uint16_t)((v->dir & 0xC000) | (d & 0x3FFF));
    v->codigo = (uint8_t)((v->codigo & 0x3C) | (d >> 14));
    v->pendiente = 1;
}
void vdp_esc_datos(struct vdp *v, uint16_t d)
{
    v->pendiente = 0;
    escribe(v, d);
    if (v->dma_fill_pend) { v->dma_fill_pend = 0; dma_relleno(v, d); }
}
uint16_t vdp_lee_datos(struct vdp *v)
{
    v->pendiente = 0;
    uint16_t r = v->leido;
    v->dir = (uint16_t)(v->dir + v->reg[15]);
    lee_previo(v);
    return r;
}
uint16_t vdp_lee_ctrl(struct vdp *v)
{
    v->pendiente = 0;
    uint16_t e = v->estado;
    int alto = vdp_alto(v);
    e &= (uint16_t)~(0x0008 | 0x0004 | 0x0080);
    if (v->linea >= alto || !(v->reg[1] & 0x40)) e |= 0x0008;
    if (v->hcont_ciclos > 400 || v->hcont_ciclos < 12) e |= 0x0004;
    if (v->vint_pend) e |= 0x0080;
    if (v->impar && (v->reg[12] & 2)) e |= 0x0010;
    v->estado &= (uint16_t)~0x0060;                      /* desbordamiento y colision se borran al leer */
    return e;
}
uint16_t vdp_lee_hv(struct vdp *v)
{
    int l = v->linea, vc;
    if (!v->pal) vc = l <= 0xEA ? l : l - 6;
    else if (vdp_alto(v) == 240) vc = l <= 0x10A ? l : l - 0x39;
    else vc = l <= 0x102 ? l : l - 0x39;
    vc &= 0xFF;
    int h40 = v->reg[12] & 1, c = v->hcont_ciclos; if (c < 0) c = 0;
    int hp = c * (h40 ? 210 : 171) / 488, hc;
    if (h40) hc = hp <= 0xB6 ? hp : hp - 0xB7 + 0xE4;
    else hc = hp <= 0x93 ? hp : hp - 0x94 + 0xE9;
    if ((v->reg[12] & 6) == 6) vc = ((vc << 1) | (vc >> 7)) & 0xFF;   /* entrelazado 2 */
    return (uint16_t)(vc << 8 | (hc & 0xFF));
}
int vdp_nivel_irq(const struct vdp *v)
{
    if (v->vint_pend && (v->reg[1] & 0x20)) return 6;
    if (v->hint_pend && (v->reg[0] & 0x10)) return 4;
    return 0;
}
void vdp_ack(struct vdp *v, int nivel)
{
    if (nivel == 6) v->vint_pend = 0;
    else if (nivel == 4) v->hint_pend = 0;
}

/* ---------------------------------------------------------------- dibujo */
/* un pixel de capa: bit 7 prioridad, bits 5-4 paleta, bits 3-0 color (0 = transparente); bit 6 = hay prioridad aunque sea transparente */
static void plano(struct vdp *v, int cual, int y, uint8_t *buf, int ancho, int ventana_x0, int ventana_x1, int im2)
{
    int hsz = v->reg[16] & 3, vsz = (v->reg[16] >> 4) & 3;
    int wc = hsz == 3 ? 128 : hsz == 1 ? 64 : 32;
    int hc = vsz == 3 ? 128 : vsz == 1 ? 64 : 32;
    if (wc == 128 && hc > 32) hc = 32;
    if (wc == 64 && hc == 128) hc = 64;
    uint32_t base = cual == 0 ? (uint32_t)(v->reg[2] & 0x38) << 10 : (uint32_t)(v->reg[4] & 0x07) << 13;
    uint32_t hsb = (uint32_t)(v->reg[13] & 0x3F) << 10;
    int hmodo = v->reg[11] & 3;
    int idx = hmodo == 0 ? 0 : hmodo == 1 ? (y & 7) : hmodo == 2 ? (y & ~7) : y;
    int xs = (int)(rd16(v, hsb + (uint32_t)idx * 4 + (cual ? 2u : 0u)) & 0x3FF);
    int col2 = (v->reg[11] & 4) != 0;
    int shift = xs & 15;
    int th = im2 ? 16 : 8, tb = im2 ? 64 : 32;
    int linea_y = im2 ? y * 2 + (v->impar ? 1 : 0) : y;
    int alto_px = hc * th, ancho_px = wc * 8;
    /* SOMA_718_MD_FLUIDEZ: la casilla (su entrada del mapa y su fila de 8 puntos) se lee una vez y vale para los puntos que caen en
     * ella; antes cada punto leia el mapa y hacia dos divisiones. El resultado es el mismo punto a punto (desplazamiento por columnas,
     * el fallo de la ventana...): solo se reutiliza lo leido mientras la casilla y la fila no cambian. */
    int tsh = im2 ? 4 : 3;
    if (!col2 && !(cual == 0 && ventana_x0 == 0 && ventana_x1 > 0 && shift)) {
        /* lo comun: el mismo desplazamiento vertical en toda la linea; casilla a casilla, ocho puntos de cada vez */
        int py = (linea_y + (v->vsram[cual] & (im2 ? 0x7FF : 0x3FF))) & (alto_px - 1);
        int fy0 = py & (th - 1);
        uint32_t fila_mapa = base + (uint32_t)((py >> tsh) * wc) * 2;
        int x = 0;
        while (x < ancho) {
            if (x >= ventana_x0 && x < ventana_x1) { buf[x++] = 0; continue; }
            int px = (x - xs) & (ancho_px - 1);
            uint32_t ent = rd16(v, fila_mapa + (uint32_t)(px >> 3) * 2);
            int fy = (ent & 0x1000) ? th - 1 - fy0 : fy0;
            uint32_t a = (ent & 0x7FF) * (uint32_t)tb + (uint32_t)fy * 4;
            uint32_t fila = (uint32_t)v->vram[a & 0xFFFF] << 24 | (uint32_t)v->vram[(a + 1) & 0xFFFF] << 16 | (uint32_t)v->vram[(a + 2) & 0xFFFF] << 8 | v->vram[(a + 3) & 0xFFFF];
            uint8_t atr = (uint8_t)(((ent >> 9) & 0x30) | ((ent & 0x8000) ? 0xC0 : 0));
            int vuelta = (ent & 0x0800) ? 7 : 0;
            for (int fx = px & 7; fx < 8 && x < ancho; fx++, x++) {
                if (x >= ventana_x0 && x < ventana_x1) { buf[x] = 0; continue; }
                buf[x] = (uint8_t)(((fila >> (28 - (fx ^ vuelta) * 4)) & 15) | atr);
            }
        }
        return;
    }
    uint32_t clave_ant = 0xFFFFFFFFu, ent = 0, fila = 0; uint8_t atr = 0;
    for (int x = 0; x < ancho; x++) {
        if (x >= ventana_x0 && x < ventana_x1) { buf[x] = 0; continue; }
        int vs, bug = 0;
        if (col2) {
            int col = (x - shift) >> 4;
            if (x < shift) vs = (v->reg[12] & 1) ? (v->vsram[38] & v->vsram[39]) : 0;   /* la columna partida de la izquierda (verificado en una MD2) */
            else { if (col > 19) col = 19; vs = v->vsram[col * 2 + cual]; }
        } else vs = v->vsram[cual];
        if (cual == 0 && ventana_x0 == 0 && ventana_x1 > 0 && shift && x >= ventana_x1 && x < ventana_x1 + shift) {   /* fallo de la ventana: columna siguiente */
            bug = 16;
            if (col2) vs = (v->reg[12] & 1) ? (v->vsram[38] & v->vsram[39]) : 0;   /* como la columna partida de la izquierda */
        }
        vs &= im2 ? 0x7FF : 0x3FF;
        int py = (linea_y + vs) & (alto_px - 1);
        int px = (x - xs + bug) & (ancho_px - 1);
        uint32_t clave = (uint32_t)py << 16 | (uint32_t)(px >> 3);
        if (clave != clave_ant) {
            clave_ant = clave;
            ent = rd16(v, base + (uint32_t)((py >> tsh) * wc + (px >> 3)) * 2);
            int fy = py & (th - 1);
            if (ent & 0x1000) fy = th - 1 - fy;
            uint32_t a = (ent & 0x7FF) * (uint32_t)tb + (uint32_t)fy * 4;
            fila = (uint32_t)v->vram[a & 0xFFFF] << 24 | (uint32_t)v->vram[(a + 1) & 0xFFFF] << 16 | (uint32_t)v->vram[(a + 2) & 0xFFFF] << 8 | v->vram[(a + 3) & 0xFFFF];
            atr = (uint8_t)(((ent >> 9) & 0x30) | ((ent & 0x8000) ? 0xC0 : 0));
        }
        int fx = px & 7;
        if (ent & 0x0800) fx = 7 - fx;
        buf[x] = (uint8_t)(((fila >> (28 - fx * 4)) & 15) | atr);
    }
}
static void ventana(struct vdp *v, int y, uint8_t *buf, int x0, int x1, int im2)
{
    int h40 = v->reg[12] & 1;
    uint32_t base = (uint32_t)(v->reg[3] & (h40 ? 0x3C : 0x3E)) << 10;
    int wc = h40 ? 64 : 32;
    int th = im2 ? 16 : 8, tb = im2 ? 64 : 32;
    int ly = im2 ? y * 2 + (v->impar ? 1 : 0) : y;
    for (int x = x0; x < x1; x++) {
        uint32_t ent = rd16(v, base + (uint32_t)((ly >> (im2 ? 4 : 3)) * wc + (x >> 3)) * 2);
        int fy = ly & (th - 1), fx = x & 7;
        if (ent & 0x1000) fy = th - 1 - fy;
        if (ent & 0x0800) fx = 7 - fx;
        uint32_t a = ((ent & 0x7FF) * (uint32_t)tb + (uint32_t)fy * 4 + (uint32_t)(fx >> 1)) & 0xFFFF;
        uint8_t b = v->vram[a];
        int c = (fx & 1) ? (b & 15) : (b >> 4);
        buf[x] = (uint8_t)(c | ((ent >> 9) & 0x30) | ((ent & 0x8000) ? 0xC0 : 0));
    }
}
static int g_desb_ant;                 /* la linea anterior se quedo sin puntos (afecta a la mascara) */
static void sprites(struct vdp *v, int y, uint8_t *buf, int ancho, int im2)
{
    int h40 = v->reg[12] & 1;
    uint32_t base = (uint32_t)(v->reg[5] & (h40 ? 0x7E : 0x7F)) << 9;
    int max_total = h40 ? 80 : 64, max_linea = h40 ? 20 : 16, max_puntos = h40 ? 320 : 256;
    int ly = im2 ? y * 2 + (v->impar ? 1 : 0) : y;
    int th = im2 ? 16 : 8, tb = im2 ? 64 : 32;
    int n = 0, enlace = 0, en_linea = 0, puntos = 0, visto_x = g_desb_ant, enmascarado = 0, desb_puntos = 0;
    for (int i = 0; i < ancho; i++) buf[i] = 0;
    while (n < max_total) {
        uint32_t a = base + (uint32_t)enlace * 8;
        int sy = (int)(rd16(v, a) & (im2 ? 0x3FF : 0x1FF)) - (im2 ? 256 : 128);
        uint32_t tam = v->vram[(a + 2) & 0xFFFF];
        int sig = v->vram[(a + 3) & 0xFFFF] & 0x7F;
        int hcel = (int)(tam & 3) + 1, wcel = (int)((tam >> 2) & 3) + 1;
        if (ly >= sy && ly < sy + hcel * th) {
            if (en_linea >= max_linea) { v->estado |= 0x0040; break; }
            en_linea++;
            uint32_t at = rd16(v, a + 4);
            int sx = (int)(rd16(v, a + 6) & 0x1FF);
            if (sx == 0) { if (visto_x) enmascarado = 1; }
            else visto_x = 1;
            int fila = ly - sy;
            if (at & 0x1000) fila = hcel * th - 1 - fila;
            int ancho_spr = wcel * 8;
            int x0 = sx - 128;
            uint32_t fcel = (uint32_t)(fila >> (im2 ? 4 : 3)), foff = (uint32_t)(fila & (th - 1)) * 4;   /* SOMA_718: sin divisiones */
            uint8_t atr = (uint8_t)(((at >> 9) & 0x30) | ((at & 0x8000) ? 0xC0 : 0));
            int hflip = (at & 0x0800) != 0;
            if (enmascarado || x0 >= ancho || x0 + ancho_spr <= 0) {     /* no se ve: solo cuenta sus puntos */
                if (puntos + ancho_spr > max_puntos) { puntos = max_puntos; desb_puntos = 1; } else puntos += ancho_spr;
            } else for (int cx = 0; cx < wcel && !desb_puntos; cx++) {   /* SOMA_718: casilla a casilla (su fila de 8 puntos, una vez) */
                uint32_t tile = ((at & 0x7FF) + (uint32_t)(hflip ? wcel - 1 - cx : cx) * (uint32_t)hcel + fcel) & 0x7FF;
                uint32_t dir = tile * (uint32_t)tb + foff;
                uint32_t f8 = (uint32_t)v->vram[dir & 0xFFFF] << 24 | (uint32_t)v->vram[(dir + 1) & 0xFFFF] << 16 | (uint32_t)v->vram[(dir + 2) & 0xFFFF] << 8 | v->vram[(dir + 3) & 0xFFFF];
                for (int k = 0; k < 8; k++) {
                    if (puntos >= max_puntos) { desb_puntos = 1; break; }
                    puntos++;
                    int xx = x0 + cx * 8 + k;
                    if (xx < 0 || xx >= ancho) continue;
                    int col = (int)(f8 >> (28 - (hflip ? 7 - k : k) * 4)) & 15;
                    if (!col) continue;
                    if (buf[xx] & 15) { v->estado |= 0x0020; continue; }
                    buf[xx] = (uint8_t)(col | atr);
                }
            }
            if (desb_puntos) { v->estado |= 0x0040; break; }
        }
        n++;
        enlace = sig;
        if (!enlace || enlace >= max_total) break;
    }
    g_desb_ant = desb_puntos;
}

uint8_t vdp_fondo[VDP_ANCHO];
void vdp_linea(struct vdp *v, int y)
{
    if (!v->pantalla || y < 0 || y >= VDP_ALTO) return;
    int ancho = vdp_ancho(v);
    uint32_t *out = v->pantalla + (uint32_t)y * VDP_ANCHO;
    g_bajo = !(v->reg[0] & 0x04);
    uint32_t bg = color(v->cram[v->reg[7] & 0x3F], 0);
    if (!(v->reg[1] & 0x40)) { for (int x = 0; x < VDP_ANCHO; x++) { out[x] = bg; vdp_fondo[x] = 1; } return; }
    static uint8_t A[320], B[320], S[320];
    int im2 = (v->reg[12] & 6) == 6;
    /* la ventana */
    int wx0 = 0, wx1 = 0;
    {
        int vp = (v->reg[18] & 0x1F) * 8, abajo = (v->reg[18] & 0x80) != 0;
        int hp = (v->reg[17] & 0x1F) * 16, dcha = (v->reg[17] & 0x80) != 0;
        if (hp > ancho) hp = ancho;
        if (abajo ? y >= vp : y < vp) { wx0 = 0; wx1 = ancho; }
        else if (dcha) { wx0 = hp; wx1 = ancho; }
        else { wx0 = 0; wx1 = hp; }
    }
    plano(v, 0, y, A, ancho, wx0, wx1, im2);
    if (wx1 > wx0) ventana(v, y, A, wx0, wx1, im2);
    plano(v, 1, y, B, ancho, 0, 0, im2);
    sprites(v, y, S, ancho, im2);
    int sh = (v->reg[12] & 0x08) != 0;
    static uint32_t pal[64]; static uint16_t pal_cram[64]; static int pal_bajo = -1;   /* SOMA_718: los 64 colores, convertidos solo si cambian */
    {   int cambia = pal_bajo != g_bajo;
        for (int i = 0; i < 64 && !cambia; i++) cambia = pal_cram[i] != v->cram[i];
        if (cambia) { for (int i = 0; i < 64; i++) { pal_cram[i] = v->cram[i]; pal[i] = color(v->cram[i], 0); } pal_bajo = g_bajo; } }
    static uint8_t gana[64]; static int gana_ok;                     /* SOMA_718: que capa se ve, por (B, prio B, A, prio A, S, prio S) */
    if (!gana_ok) {
        for (int k = 0; k < 64; k++) {
            int c = 0;
            if ((k & 1) && !(k & 2)) c = 1;
            if ((k & 4) && !(k & 8)) c = 2;
            if ((k & 16) && !(k & 32)) c = 3;
            if ((k & 1) && (k & 2)) c = 1;
            if ((k & 4) && (k & 8)) c = 2;
            if ((k & 16) && (k & 32)) c = 3;
            gana[k] = (uint8_t)c;
        }
        gana_ok = 1;
    }
    for (int x = 0; x < ancho; x++) {
        uint8_t a = A[x], b = B[x], s = S[x];
        int ah = a & 0x80, bh = b & 0x80, shi = s & 0x80;
        int capa = gana[((b & 15) ? 1 : 0) | (bh ? 2 : 0) | ((a & 15) ? 4 : 0) | (ah ? 8 : 0) | ((s & 15) ? 16 : 0) | (shi ? 32 : 0)];   /* 0 fondo, 1 B, 2 A, 3 sprite */
        uint8_t p = capa == 1 ? b : capa == 2 ? a : capa == 3 ? s : 0;
        vdp_fondo[x] = (uint8_t)(!capa || (p & 0x3F) == (v->reg[7] & 0x3F));
        if (!sh) { out[x] = capa ? pal[p & 0x3F] : bg; continue; }
        /* sombra y brillo */
        int modo = (ah || bh) ? 0 : 1;                       /* sin prioridad en los planos: sombra */
        if (capa == 3) {
            int op = (s & 0x3F) == 0x3E ? 2 : (s & 0x3F) == 0x3F ? 1 : 0;   /* paleta 3: color 14 brillo, 15 sombra */
            if (op) {
                /* el operador no se dibuja: cambia lo que hay debajo */
                p = 0; capa = 0;
                if ((b & 15) && !bh) { p = b; capa = 1; }
                if ((a & 15) && !ah) { p = a; capa = 2; }
                if ((b & 15) && bh) { p = b; capa = 1; }
                if ((a & 15) && ah) { p = a; capa = 2; }
                if (op == 2) modo = modo == 1 ? 0 : 2; else modo = 1;
            } else if (shi) modo = 0;
            else if (SH14 && ((s & 0x3F) == 0x0E || (s & 0x3F) == 0x1E || (s & 0x3F) == 0x2E)) modo = 0;   /* el color 14 de las paletas 0-2: siempre normal */
        }
        out[x] = color(capa ? v->cram[p & 0x3F] : v->cram[v->reg[7] & 0x3F], modo);
    }
    for (int x = ancho; x < VDP_ANCHO; x++) { out[x] = 0; vdp_fondo[x] = 1; }
}
