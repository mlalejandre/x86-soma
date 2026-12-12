/* SOMA_710_GBA: la BIOS propia de la Game Boy Advance (ver gba.h). Los vectores y dos rutinas en codigo ARM (la interrupcion,
 * que guarda registros y llama a la del juego en [03FFFFFC]; y la espera de interrupciones, que se para con HALTCNT hasta que el
 * juego marca la suya en [03FFFFF8]); las demas llamadas (SWI) se hacen aqui, en C, sin pasar por el procesador. Escrita para SOMA:
 * no es una copia de la de Nintendo. */
#include "gba_int.h"

/* el codigo ARM, ensamblado con arm-none-eabi-as (la fuente esta en tests/asm/gba_bios_710.s). La interrupcion acaba en 13C y la
 * llamada empieza en 140, donde las tiene la de verdad: lo que queda en el bus al leer la BIOS es lo mismo */
static const uint32_t CODIGO[0x6A] = {
    [0x000] = 0xEA000006u, [0x001] = 0xEAFFFFFEu, [0x002] = 0xEA00004Cu, [0x003] = 0xEAFFFFFEu, [0x004] = 0xEAFFFFFEu, [0x005] = 0xE1A00000u,
    [0x006] = 0xEA000042u, [0x007] = 0xEAFFFFFEu, [0x008] = 0xE3A0F302u,
    [0x04A] = 0xE92D500Fu, [0x04B] = 0xE3A00301u, [0x04C] = 0xE28FE000u, [0x04D] = 0xE510F004u, [0x04E] = 0xE8BD500Fu, [0x04F] = 0xE25EF004u,
    [0x050] = 0xE92D5800u, [0x051] = 0xE55EC002u, [0x052] = 0xE92D000Cu, [0x053] = 0xE3A03301u, [0x054] = 0xE3500000u, [0x055] = 0x0A000002u,
    [0x056] = 0xE15320B8u, [0x057] = 0xE1C22001u, [0x058] = 0xE14320B8u, [0x059] = 0xE10F2000u, [0x05A] = 0xE3C22080u, [0x05B] = 0xE121F002u,
    [0x05C] = 0xE3A02000u, [0x05D] = 0xE5C32301u, [0x05E] = 0xE10F2000u, [0x05F] = 0xE3822080u, [0x060] = 0xE121F002u, [0x061] = 0xE15320B8u,
    [0x062] = 0xE0122001u, [0x063] = 0x0AFFFFF4u, [0x064] = 0xE15320B8u, [0x065] = 0xE1C22001u, [0x066] = 0xE14320B8u, [0x067] = 0xE8BD000Cu,
    [0x068] = 0xE8BD5800u, [0x069] = 0xE1B0F00Eu };
static uint8_t BIOS[GBA_BIOS_TAM];
static int hecha;
const uint8_t *gba_bios_propia(void)
{
    if (!hecha) {
        for (uint32_t i = 0; i < 0x6A; i++) { uint32_t v = CODIGO[i]; BIOS[i * 4] = (uint8_t)v; BIOS[i * 4 + 1] = (uint8_t)(v >> 8); BIOS[i * 4 + 2] = (uint8_t)(v >> 16); BIOS[i * 4 + 3] = (uint8_t)(v >> 24); }
        hecha = 1;
    }
    return BIOS;
}

static const int16_t SENO[256] = {
    0, 402, 804, 1205, 1606, 2006, 2404, 2801, 3196, 3590, 3981, 4370, 4756, 5139, 5520, 5897,
    6270, 6639, 7005, 7366, 7723, 8076, 8423, 8765, 9102, 9434, 9760, 10080, 10394, 10702, 11003, 11297,
    11585, 11866, 12140, 12406, 12665, 12916, 13160, 13395, 13623, 13842, 14053, 14256, 14449, 14635, 14811, 14978,
    15137, 15286, 15426, 15557, 15679, 15791, 15893, 15986, 16069, 16143, 16207, 16261, 16305, 16340, 16364, 16379,
    16384, 16379, 16364, 16340, 16305, 16261, 16207, 16143, 16069, 15986, 15893, 15791, 15679, 15557, 15426, 15286,
    15137, 14978, 14811, 14635, 14449, 14256, 14053, 13842, 13623, 13395, 13160, 12916, 12665, 12406, 12140, 11866,
    11585, 11297, 11003, 10702, 10394, 10080, 9760, 9434, 9102, 8765, 8423, 8076, 7723, 7366, 7005, 6639,
    6270, 5897, 5520, 5139, 4756, 4370, 3981, 3590, 3196, 2801, 2404, 2006, 1606, 1205, 804, 402,
    0, -402, -804, -1205, -1606, -2006, -2404, -2801, -3196, -3590, -3981, -4370, -4756, -5139, -5520, -5897,
    -6270, -6639, -7005, -7366, -7723, -8076, -8423, -8765, -9102, -9434, -9760, -10080, -10394, -10702, -11003, -11297,
    -11585, -11866, -12140, -12406, -12665, -12916, -13160, -13395, -13623, -13842, -14053, -14256, -14449, -14635, -14811, -14978,
    -15137, -15286, -15426, -15557, -15679, -15791, -15893, -15986, -16069, -16143, -16207, -16261, -16305, -16340, -16364, -16379,
    -16384, -16379, -16364, -16340, -16305, -16261, -16207, -16143, -16069, -15986, -15893, -15791, -15679, -15557, -15426, -15286,
    -15137, -14978, -14811, -14635, -14449, -14256, -14053, -13842, -13623, -13395, -13160, -12916, -12665, -12406, -12140, -11866,
    -11585, -11297, -11003, -10702, -10394, -10080, -9760, -9434, -9102, -8765, -8423, -8076, -7723, -7366, -7005, -6639,
    -6270, -5897, -5520, -5139, -4756, -4370, -3981, -3590, -3196, -2801, -2404, -2006, -1606, -1205, -804, -402 };

/* ---------------------------------------------------------------- las cuentas */
static int32_t arcotan(int32_t t)                                       /* t en 1.14: el resultado, 0x4000 = un cuarto de vuelta */
{
    int32_t a = -((t * t) >> 14), b;
    b = ((0xA9 * a) >> 14) + 0x390; b = ((b * a) >> 14) + 0x91C; b = ((b * a) >> 14) + 0xFB6; b = ((b * a) >> 14) + 0x16AA;
    b = ((b * a) >> 14) + 0x2081; b = ((b * a) >> 14) + 0x3651; b = ((b * a) >> 14) + 0xA2F9;
    return (t * b) >> 16;
}
static uint32_t arcotan2(int32_t x, int32_t y)
{
    int32_t r;
    if (y == 0) r = x >= 0 ? 0 : 0x8000;
    else if (x == 0) r = y >= 0 ? 0x4000 : 0xC000;
    else if (y >= 0) {
        if (x >= 0) r = x >= y ? arcotan((y << 14) / x) : 0x4000 - arcotan((x << 14) / y);
        else r = -x >= y ? 0x8000 + arcotan((y << 14) / x) : 0x4000 - arcotan((x << 14) / y);
    } else {
        if (x <= 0) r = -x > -y ? 0x8000 + arcotan((y << 14) / x) : 0xC000 - arcotan((x << 14) / y);
        else r = x >= -y ? 0x10000 + arcotan((y << 14) / x) : 0xC000 - arcotan((x << 14) / y);
    }
    return (uint32_t)r & 0xFFFF;
}
static uint32_t raiz(uint32_t v)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; }
    return r;
}

/* ---------------------------------------------------------------- la descompresion: a la RAM de byte en byte, a la VRAM de 16 en 16 */
struct salida { struct gba *g; uint32_t dst; int vram; uint16_t mitad; int tiene; };
static void sale(struct salida *s, uint8_t v)
{
    if (!s->vram) { gba_esc8(s->g, s->dst++, v); return; }
    if (!s->tiene) { s->mitad = v; s->tiene = 1; return; }
    gba_esc16(s->g, s->dst & ~1u, (uint16_t)(s->mitad | v << 8)); s->dst += 2; s->tiene = 0;
}
static uint8_t ya_escrito(struct salida *s, uint32_t atras)                /* el byte de hace 'atras' (LZ77) */
{
    uint32_t pos = s->dst + (s->tiene ? 1u : 0u) - atras;
    if (s->tiene && pos == s->dst) return (uint8_t)s->mitad;
    return gba_lee8(s->g, pos);
}
static void lz77(struct gba *g, uint32_t org, uint32_t dst, int vram)
{
    uint32_t cab = gba_lee32(g, org), tam = cab >> 8; org += 4;
    struct salida s = { g, dst, vram, 0, 0 };
    uint32_t hechos = 0;
    while (hechos < tam) {
        uint8_t f = gba_lee8(g, org++);
        for (int i = 0; i < 8 && hechos < tam; i++, f = (uint8_t)(f << 1)) {
            if (!(f & 0x80)) { sale(&s, gba_lee8(g, org++)); hechos++; continue; }
            uint8_t b0 = gba_lee8(g, org++), b1 = gba_lee8(g, org++);
            uint32_t atras = (uint32_t)((b0 & 15) << 8 | b1) + 1, n = (uint32_t)(b0 >> 4) + 3;
            while (n-- && hechos < tam) { sale(&s, ya_escrito(&s, atras)); hechos++; }
        }
    }
    if (s.tiene) sale(&s, 0);
}
static void rle(struct gba *g, uint32_t org, uint32_t dst, int vram)
{
    uint32_t tam = gba_lee32(g, org) >> 8; org += 4;
    struct salida s = { g, dst, vram, 0, 0 }; uint32_t hechos = 0;
    while (hechos < tam) {
        uint8_t f = gba_lee8(g, org++);
        if (f & 0x80) { uint32_t n = (uint32_t)(f & 0x7F) + 3; uint8_t v = gba_lee8(g, org++); while (n-- && hechos < tam) { sale(&s, v); hechos++; } }
        else { uint32_t n = (uint32_t)f + 1; while (n-- && hechos < tam) { sale(&s, gba_lee8(g, org++)); hechos++; } }
    }
    if (s.tiene) sale(&s, 0);
}
static void huffman(struct gba *g, uint32_t org, uint32_t dst)
{
    uint32_t cab = gba_lee32(g, org), tam = cab >> 8; int bits = cab & 15; if (bits != 4 && bits != 8) bits = 8;
    uint32_t arbol = org + 4, datos = arbol + ((uint32_t)gba_lee8(g, arbol) + 1) * 2;
    uint32_t nodo = arbol + 1, acc = 0; int nacc = 0; uint32_t hechos = 0;
    uint32_t palabra = 0; int quedan = 0;
    while (hechos < tam) {
        if (!quedan) { palabra = gba_lee32(g, datos); datos += 4; quedan = 32; }
        int b = (int)(palabra >> 31); palabra <<= 1; quedan--;
        uint8_t n = gba_lee8(g, nodo);
        uint32_t hijo = (nodo & ~1u) + (uint32_t)(n & 0x3F) * 2u + 2u + (uint32_t)b;
        if (n & (b ? 0x40 : 0x80)) {                                     /* hoja */
            acc |= (uint32_t)gba_lee8(g, hijo) << nacc; nacc += bits; nodo = arbol + 1;
            if (nacc == 32) { gba_esc32(g, dst, acc); dst += 4; hechos += 4; acc = 0; nacc = 0; }
        } else nodo = hijo;
    }
}
static void desfiltro(struct gba *g, uint32_t org, uint32_t dst, int ancho16, int vram)
{
    uint32_t tam = gba_lee32(g, org) >> 8; org += 4;
    struct salida s = { g, dst, vram, 0, 0 };
    uint16_t v = 0;
    for (uint32_t i = 0; i < tam; i += ancho16 ? 2u : 1u) {
        if (ancho16) { v = (uint16_t)(v + gba_lee16(g, org)); org += 2; gba_esc16(g, dst + i, v); }
        else { v = (uint8_t)(v + gba_lee8(g, org++)); sale(&s, (uint8_t)v); }
    }
    if (!ancho16 && s.tiene) sale(&s, 0);
}
static void desempaqueta(struct gba *g, uint32_t org, uint32_t dst, uint32_t info)
{
    uint16_t tam = gba_lee16(g, info); uint8_t ao = gba_lee8(g, info + 2), ad = gba_lee8(g, info + 3);
    uint32_t suma = gba_lee32(g, info + 4), base = suma & 0x7FFFFFFF; int cero_tambien = (suma >> 31) & 1;
    if (!ao || !ad || ad > 32) return;
    uint32_t acc = 0; int nacc = 0;
    for (uint32_t i = 0; i < tam; i++) {
        uint8_t b = gba_lee8(g, org + i);
        for (int k = 0; k < 8; k += ao) {
            uint32_t v = (uint32_t)(b >> k) & ((1u << ao) - 1);
            if (v || cero_tambien) v += base;
            acc |= v << nacc; nacc += ad;
            if (nacc >= 32) { gba_esc32(g, dst, acc); dst += 4; acc = 0; nacc = 0; }
        }
    }
}

/* ---------------------------------------------------------------- las llamadas */
int gba_swi(void *ctx, struct arm7 *c, uint32_t n)
{
    struct gba *g = (struct gba *)ctx;
    if (g->bios_usuario) return 0;                                       /* la del usuario: por su vector */
    uint32_t *r = c->r;
    g->bios_ultimo = 0xE3A02004u;                                        /* lo que queda en el bus tras una llamada */
    switch (n) {
    case 0x00: {                                                         /* SoftReset */
        int ram = gba_lee8(g, 0x03007FFA) != 0;
        for (uint32_t a = 0x03007E00; a < 0x03008000; a += 4) gba_esc32(g, a, 0);
        arm7_modo(c, M_IRQ); r[13] = 0x03007FA0; r[14] = 0; c->spsr = 0;
        arm7_modo(c, M_SVC); r[13] = 0x03007FE0; r[14] = 0; c->spsr = 0;
        arm7_modo(c, M_SYS); r[13] = 0x03007F00;
        for (int i = 0; i < 13; i++) r[i] = 0;
        c->cpsr = M_SYS; arm7_salta(c, ram ? 0x02000000 : 0x08000000);
        return 1;
    }
    case 0x01: {                                                         /* RegisterRamReset */
        uint32_t f = r[0];
        if (f & 1) for (uint32_t i = 0; i < sizeof g->ewram; i++) g->ewram[i] = 0;
        if (f & 2) for (uint32_t i = 0; i < 0x7E00; i++) g->iwram[i] = 0;
        if (f & 4) for (uint32_t i = 0; i < sizeof g->pal; i++) g->pal[i] = 0;
        if (f & 8) for (uint32_t i = 0; i < sizeof g->vram; i++) g->vram[i] = 0;
        if (f & 16) for (uint32_t i = 0; i < sizeof g->oam; i++) g->oam[i] = 0;
        if (f & 0x80) { gba_esc16(g, 0x04000000, 0x80); }
        return 1;
    }
    case 0x02: case 0x03: c->parado = 1; gba_irq_mira(g); return 1;     /* Halt, Stop */
    case 0x04: return 0;                                                 /* IntrWait: en ARM, por el vector */
    case 0x05: r[0] = 1; r[1] = 1; return 0;                             /* VBlankIntrWait */
    case 0x06: case 0x07: {                                              /* Div, DivArm */
        int32_t a = (int32_t)(n == 6 ? r[0] : r[1]), b = (int32_t)(n == 6 ? r[1] : r[0]);
        if (!b) { r[0] = a < 0 ? 0xFFFFFFFFu : 1; r[1] = (uint32_t)a; r[3] = 1; return 1; }
        if (a == INT32_MIN && b == -1) { r[0] = (uint32_t)a; r[1] = 0; r[3] = (uint32_t)a; return 1; }
        int32_t q = a / b; r[0] = (uint32_t)q; r[1] = (uint32_t)(a % b); r[3] = (uint32_t)(q < 0 ? -q : q);
        return 1;
    }
    case 0x08: r[0] = raiz(r[0]); return 1;
    case 0x09: r[0] = (uint32_t)arcotan((int16_t)r[0]); return 1;
    case 0x0A: r[0] = arcotan2((int32_t)r[0], (int32_t)r[1]); return 1;
    case 0x0B: case 0x0C: {                                              /* CpuSet, CpuFastSet */
        uint32_t org = r[0], dst = r[1], cnt = r[2] & 0x1FFFFF; int relleno = (r[2] >> 24) & 1, w32 = n == 0x0C || (r[2] >> 26) & 1;
        if (n == 0x0C) cnt = (cnt + 7) & ~7u;
        if (w32) { org &= ~3u; dst &= ~3u; uint32_t v = gba_lee32(g, org); for (uint32_t i = 0; i < cnt; i++) { if (!relleno) v = gba_lee32(g, org + i * 4); gba_esc32(g, dst + i * 4, v); } }
        else { org &= ~1u; dst &= ~1u; uint16_t v = gba_lee16(g, org); for (uint32_t i = 0; i < cnt; i++) { if (!relleno) v = gba_lee16(g, org + i * 2); gba_esc16(g, dst + i * 2, v); } }
        return 1;
    }
    case 0x0D: r[0] = 0xBAAE187Fu; return 1;                             /* la suma de la BIOS de verdad, por si la miran */
    case 0x0E: {                                                         /* BgAffineSet */
        uint32_t org = r[0], dst = r[1];
        for (uint32_t i = 0; i < r[2]; i++, org += 20, dst += 16) {
            int32_t ox = (int32_t)gba_lee32(g, org), oy = (int32_t)gba_lee32(g, org + 4);
            int32_t cx = (int16_t)gba_lee16(g, org + 8), cy = (int16_t)gba_lee16(g, org + 10);
            int32_t sx = (int16_t)gba_lee16(g, org + 12), sy = (int16_t)gba_lee16(g, org + 14);
            int ang = gba_lee16(g, org + 16) >> 8;
            int32_t co = SENO[(ang + 64) & 255], se = SENO[ang];
            int32_t pa = (sx * co) >> 14, pb = -((sx * se) >> 14), pc = (sy * se) >> 14, pd = (sy * co) >> 14;
            gba_esc16(g, dst, (uint16_t)pa); gba_esc16(g, dst + 2, (uint16_t)pb); gba_esc16(g, dst + 4, (uint16_t)pc); gba_esc16(g, dst + 6, (uint16_t)pd);
            gba_esc32(g, dst + 8, (uint32_t)(ox - pa * cx - pb * cy)); gba_esc32(g, dst + 12, (uint32_t)(oy - pc * cx - pd * cy));
        }
        return 1;
    }
    case 0x0F: {                                                         /* ObjAffineSet */
        uint32_t org = r[0], dst = r[1], paso = r[3];
        for (uint32_t i = 0; i < r[2]; i++, org += 8) {
            int32_t sx = (int16_t)gba_lee16(g, org), sy = (int16_t)gba_lee16(g, org + 2); int ang = gba_lee16(g, org + 4) >> 8;
            int32_t co = SENO[(ang + 64) & 255], se = SENO[ang];
            gba_esc16(g, dst, (uint16_t)((sx * co) >> 14)); dst += paso;
            gba_esc16(g, dst, (uint16_t)(-((sx * se) >> 14))); dst += paso;
            gba_esc16(g, dst, (uint16_t)((sy * se) >> 14)); dst += paso;
            gba_esc16(g, dst, (uint16_t)((sy * co) >> 14)); dst += paso;
        }
        return 1;
    }
    case 0x10: desempaqueta(g, r[0], r[1], r[2]); return 1;
    case 0x11: case 0x12: lz77(g, r[0], r[1], n == 0x12); return 1;
    case 0x13: huffman(g, r[0], r[1]); return 1;
    case 0x14: case 0x15: rle(g, r[0], r[1], n == 0x15); return 1;
    case 0x16: case 0x17: desfiltro(g, r[0], r[1], 0, n == 0x17); return 1;
    case 0x18: desfiltro(g, r[0], r[1], 1, 1); return 1;
    case 0x19: { uint16_t b = (uint16_t)(gba_lee16(g, 0x04000088) & 0xFC00); gba_esc16(g, 0x04000088, (uint16_t)(b | (r[0] ? 0x200 : 0))); return 1; }
    default: return 1;                                                   /* el controlador de sonido de la BIOS y el resto: nada */
    }
}
