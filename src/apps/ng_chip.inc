/* SOMA_1406_NEOGEO_CHIPS: los cartuchos con un chip propio en la zona de bancos ($200000-$2FFFFF). Se incluye en ng.c.
 *
 *  - NEO-SMA (KOF 99, Garou, Metal Slug 3, KOF 2000): bancos en sitios sueltos de la ROM (el numero de banco va con los bits barajados y pasa
 *    por una tabla), un generador de numeros (16 bits, realimentado) y una senal de que el chip esta.
 *  - NEO-PVC (Metal Slug 5, SVC Chaos, KOF 2003): 8 KB de RAM al final de la zona, con un conversor de colores y un banco que empieza donde
 *    se quiera.
 *  - Metal Slug X: un chip que da, bit a bit, un trozo de la propia ROM.
 *  - KOF 98: tapa la cabecera del cartucho ($100) segun lo que se le escriba.
 *  - Fatal Fury 2: el PRO-CT0 (el que pone en serie los graficos en los cartuchos de la AES) puesto a contestar al 68000.
 *  - Jockey Grand Prix: 8 KB de RAM.
 *  - NEO-CMC: la capa fija de 512 KB, con un banco por fila (tipo 1) o por casilla (tipo 2).
 *
 * El juego se reconoce por el numero de su cabecera ($108). La ROM P tiene que venir descifrada y en orden, como en un .neo.
 * Los datos (direcciones, tablas, orden de los bits) salen de wiki.neogeodev.org y de lo que documenta MAME (S. Smith, D. Haywood,
 * F. Priuli, Razoola, Mr K, iq_132; BSD-3-Clause); el codigo es de SOMA. */

enum { NGC_NADA = 0, NGC_SMA, NGC_PVC, NGC_MSLUGX, NGC_KOF98, NGC_FF2, NGC_RAM };

struct ng_sma { uint16_t ngh; uint8_t variante; uint32_t banco, azar1, azar2; uint8_t bit[6]; uint8_t n; const uint16_t *tabla; };
/* las tablas, en unidades de 2 KB desde $100000 de la ROM P */
#define K(x) ((uint16_t)((x) >> 11))
static const uint16_t SMA_KOF99[] = {
    K(0x000000), K(0x100000), K(0x200000), K(0x300000), K(0x3CC000), K(0x4CC000), K(0x3F2000), K(0x4F2000), K(0x407800), K(0x507800), K(0x40D000),
    K(0x50D000), K(0x417800), K(0x517800), K(0x420800), K(0x520800), K(0x424800), K(0x524800), K(0x429000), K(0x529000), K(0x42E800), K(0x52E800),
    K(0x431800), K(0x531800), K(0x54D000), K(0x551000), K(0x567000), K(0x592800), K(0x588800), K(0x581800), K(0x599800), K(0x594800), K(0x598000) };
static const uint16_t SMA_GAROU[] = {
    K(0x000000), K(0x100000), K(0x200000), K(0x300000), K(0x280000), K(0x380000), K(0x2D0000), K(0x3D0000), K(0x2F0000), K(0x3F0000), K(0x400000),
    K(0x500000), K(0x420000), K(0x520000), K(0x440000), K(0x540000), K(0x498000), K(0x598000), K(0x4A0000), K(0x5A0000), K(0x4A8000), K(0x5A8000),
    K(0x4B0000), K(0x5B0000), K(0x4B8000), K(0x5B8000), K(0x4C0000), K(0x5C0000), K(0x4C8000), K(0x5C8000), K(0x4D0000), K(0x5D0000), K(0x458000),
    K(0x558000), K(0x460000), K(0x560000), K(0x468000), K(0x568000), K(0x470000), K(0x570000), K(0x478000), K(0x578000), K(0x480000), K(0x580000),
    K(0x488000), K(0x588000), K(0x490000), K(0x590000), K(0x5D0000), K(0x5D8000), K(0x5E0000), K(0x5E8000), K(0x5F0000), K(0x5F8000), K(0x600000) };
static const uint16_t SMA_GAROU2[] = {
    K(0x000000), K(0x100000), K(0x200000), K(0x300000), K(0x280000), K(0x380000), K(0x2D0000), K(0x3D0000), K(0x2C8000), K(0x3C8000), K(0x400000),
    K(0x500000), K(0x420000), K(0x520000), K(0x440000), K(0x540000), K(0x598000), K(0x698000), K(0x5A0000), K(0x6A0000), K(0x5A8000), K(0x6A8000),
    K(0x5B0000), K(0x6B0000), K(0x5B8000), K(0x6B8000), K(0x5C0000), K(0x6C0000), K(0x5C8000), K(0x6C8000), K(0x5D0000), K(0x6D0000), K(0x458000),
    K(0x558000), K(0x460000), K(0x560000), K(0x468000), K(0x568000), K(0x470000), K(0x570000), K(0x478000), K(0x578000), K(0x480000), K(0x580000),
    K(0x488000), K(0x588000), K(0x490000), K(0x590000), K(0x5D8000), K(0x6D8000), K(0x5E0000), K(0x6E0000), K(0x5E8000), K(0x6E8000), K(0x6E8000) };
static const uint16_t SMA_MSLUG3[] = {
    K(0x000000), K(0x020000), K(0x040000), K(0x060000), K(0x070000), K(0x090000), K(0x0B0000), K(0x0D0000), K(0x0E0000), K(0x0F0000), K(0x120000),
    K(0x130000), K(0x140000), K(0x150000), K(0x180000), K(0x190000), K(0x1A0000), K(0x1B0000), K(0x1E0000), K(0x1F0000), K(0x200000), K(0x210000),
    K(0x240000), K(0x250000), K(0x260000), K(0x270000), K(0x2A0000), K(0x2B0000), K(0x2C0000), K(0x2D0000), K(0x300000), K(0x310000), K(0x320000),
    K(0x330000), K(0x360000), K(0x370000), K(0x380000), K(0x390000), K(0x3C0000), K(0x3D0000), K(0x400000), K(0x410000), K(0x440000), K(0x450000),
    K(0x460000), K(0x470000), K(0x4A0000), K(0x4B0000), K(0x4C0000) };
static const uint16_t SMA_MSLUG3B[] = {
    K(0x000000), K(0x030000), K(0x040000), K(0x070000), K(0x080000), K(0x0A0000), K(0x0C0000), K(0x0E0000), K(0x0F0000), K(0x100000), K(0x130000),
    K(0x140000), K(0x150000), K(0x160000), K(0x190000), K(0x1A0000), K(0x1B0000), K(0x1C0000), K(0x1F0000), K(0x200000), K(0x210000), K(0x220000),
    K(0x250000), K(0x260000), K(0x270000), K(0x280000), K(0x2B0000), K(0x2C0000), K(0x2D0000), K(0x2E0000), K(0x310000), K(0x320000), K(0x330000),
    K(0x340000), K(0x370000), K(0x380000), K(0x390000), K(0x3A0000), K(0x3D0000), K(0x3E0000), K(0x400000), K(0x410000), K(0x440000), K(0x450000),
    K(0x460000), K(0x470000), K(0x4A0000), K(0x4B0000), K(0x4C0000) };
static const uint16_t SMA_KOF2000[] = {
    K(0x000000), K(0x100000), K(0x200000), K(0x300000), K(0x3F7800), K(0x4F7800), K(0x3FF800), K(0x4FF800), K(0x407800), K(0x507800), K(0x40F800),
    K(0x50F800), K(0x416800), K(0x516800), K(0x41D800), K(0x51D800), K(0x424000), K(0x524000), K(0x523800), K(0x623800), K(0x526000), K(0x626000),
    K(0x528000), K(0x628000), K(0x52A000), K(0x62A000), K(0x52B800), K(0x62B800), K(0x52D000), K(0x62D000), K(0x52E800), K(0x62E800), K(0x618000),
    K(0x619000), K(0x61A000), K(0x61A800) };
#undef K
#define T(t) (uint8_t)(sizeof(t) / sizeof(t)[0]), t
static const struct ng_sma SMA[] = {     /* bit[0]: el bit alto del numero de banco */
    { 0x251, 0, 0x2FFFF0, 0x2FFFF8, 0x2FFFFA, { 5, 12, 10, 8, 6, 14 }, T(SMA_KOF99) },
    { 0x253, 0, 0x2FFFC0, 0x2FFFCC, 0x2FFFF0, { 12, 14, 6, 7, 9, 5 }, T(SMA_GAROU) },
    { 0x253, 1, 0x2FFFC0, 0x2FFFCC, 0x2FFFF0, { 13, 11, 2, 14, 8, 4 }, T(SMA_GAROU2) },
    { 0x256, 0, 0x2FFFE4, 0, 0, { 9, 3, 6, 15, 12, 14 }, T(SMA_MSLUG3) },
    { 0x256, 1, 0x2FFFE4, 0, 0, { 11, 12, 6, 1, 3, 15 }, T(SMA_MSLUG3B) },
    { 0x257, 0, 0x2FFFEC, 0x2FFFD8, 0x2FFFDA, { 5, 10, 3, 7, 14, 15 }, T(SMA_KOF2000) },
};
#undef T

/* que cartucho es: al cargar */
static void chip_elige(struct ng *n, int variante)
{
    uint16_t ngh = p16(n, 0x108);
    n->chip = NGC_NADA; n->sma = 0; n->fija_tipo = 0;
    /* los de un chip que baraja la ROM miden 8 o 9 MB; de los mismos juegos hay versiones de 5 MB con bancos corrientes */
    int grande = n->p_tam >= 0x700000u;
    switch (ngh) {
    case 0x251: case 0x253: case 0x256: case 0x257:
        if (!grande) break;
        n->chip = NGC_SMA;
        for (uint32_t i = 0; i < sizeof SMA / sizeof SMA[0]; i++) if (SMA[i].ngh == ngh && (!n->sma || SMA[i].variante == variante)) n->sma = &SMA[i];
        break;
    case 0x268: case 0x269: case 0x271: if (grande) n->chip = NGC_PVC; break;
    case 0x250: n->chip = NGC_MSLUGX; break;
    case 0x242: n->chip = NGC_KOF98; break;
    case 0x047: if (n->p_tam <= 0x100000u) n->chip = NGC_FF2; break;
    case 0x008: n->chip = NGC_RAM; break;
    default: break;
    }
    if (n->s_tam > 0x20000u) switch (ngh) {
    case 0x070: case 0x251: case 0x252: case 0x253: case 0x254: case 0x255: case 0x256: case 0x259: case 0x260: case 0x261: case 0x262:
    case 0x263: case 0x264: case 0x267: case 0x268: case 0x270: case 0x272: n->fija_tipo = 1; break;
    case 0x257: case 0x266: case 0x269: case 0x271: n->fija_tipo = 2; break;
    default: break;
    }
}
static void chip_reinicia(struct ng *n) { cero(&n->ce, sizeof n->ce); n->ce.base = 0x100000u; n->ce.azar = 0x2345; }
static void chip_banco(struct ng *n, uint32_t base) { n->ce.base = base & 0xFFFFFEu; n->p_banco = n->ce.base != 0x100000u; }

static uint16_t sma_azar(struct ng *n)                            /* cada lectura da el valor y lo mueve */
{
    uint16_t v = n->ce.azar, b = v & 0x98EC;                       /* los bits 2, 3, 5, 6, 7, 11, 12 y 15 */
    b ^= b >> 8; b ^= b >> 4; b ^= b >> 2; b ^= b >> 1;
    n->ce.azar = (uint16_t)(v << 1 | (b & 1));
    return v;
}
static void sma_banco(struct ng *n, uint16_t v)
{
    uint32_t k = 0;
    for (int i = 0; i < 6; i++) k = k << 1 | ((uint32_t)v >> n->sma->bit[i] & 1u);
    chip_banco(n, 0x100000u + (k < n->sma->n ? (uint32_t)n->sma->tabla[k] << 11 : 0u));
}

/* PRO-CT0: 32 bits que entran de golpe o se corren; salen los dos puntos de una punta u otra */
static uint32_t ct0_reparte(uint32_t v)                            /* los hilos: en cada byte, los 4 bits bajos en los pares y los altos en los impares */
{
    uint32_t r = 0;
    for (int by = 0; by < 32; by += 8) for (int i = 0; i < 4; i++) r |= (v >> (by + i) & 1u) << (by + 2 * i) | (v >> (by + 4 + i) & 1u) << (by + 2 * i + 1);
    return r;
}
static void ff2_escribe(struct ng *n, uint32_t a, uint16_t v)
{
    uint32_t s = n->ce.ct0;
    if (a & 2) s = ct0_reparte((a >> 4 & 0xFFFFu) << 16 | v);       /* A1: carga; los datos, y las direcciones A4-A19 en la mitad alta */
    else if (a & 8) s = (s & 0x3F3F3F3Fu) << 2;                      /* A3: hacia que lado se corre */
    else s = s >> 2 & 0x3F3F3F3Fu;
    n->ce.ct0 = s;
}
static uint16_t ff2_lee(const struct ng *n, uint32_t a)
{
    uint32_t s = n->ce.ct0; int alto = (a & 8) != 0;
    uint32_t ga = 0, gb = 0;
    for (int k = 3; k >= 0; k--) { ga = ga << 1 | (s >> (8 * k + (alto ? 7 : 0)) & 1u); gb = gb << 1 | (s >> (8 * k + (alto ? 6 : 1)) & 1u); }
    if (a & 4) { uint32_t t = ga; ga = gb; gb = t; }                /* A2: cambia un punto por el otro */
    return (uint16_t)((gb & 3) << 6 | (gb >> 2) << 4 | (ga & 3) << 2 | ga >> 2);
}

static uint16_t mslugx_lee(struct ng *n)
{
    uint32_t k;
    if (n->ce.orden == 0x0001) k = n->ce.cuenta++;
    else if (n->ce.orden == 0x0FFF) k = (uint32_t)(n->ram[0xF00A] << 8 | n->ram[0xF00B]) - 1u;
    else return 0;
    uint32_t d = 0xDEDD2u + (k >> 3 & 0xFFFu);
    uint16_t w = p16(n, d & ~1u);
    return (uint16_t)((d & 1 ? w : w >> 8) >> (~k & 7u) & 1u);
}

/* la RAM del PVC: las ultimas palabras son sus registros */
static void pvc_escribe(struct ng *n, uint32_t a, uint16_t v, uint16_t mascara)
{
    uint16_t *r = n->ce.ram; uint32_t i = a >> 1 & 0xFFFu;
    r[i] = (uint16_t)((r[i] & ~mascara) | (v & mascara));
    if (i == 0xFF0) {                                              /* $2FFFE0: un color de la paleta, en sus componentes de 5 bits */
        uint32_t c = r[0xFF0];
        r[0xFF1] = (uint16_t)((c >> 4 & 15) << 9 | (c >> 13 & 1) << 8 | (c & 15) << 1 | (c >> 12 & 1));
        r[0xFF2] = (uint16_t)((c >> 15) << 8 | (c >> 8 & 15) << 1 | (c >> 14 & 1));
    } else if (i == 0xFF4 || i == 0xFF5) {                          /* $2FFFE8 y $2FFFEA: al reves */
        uint32_t gb = r[0xFF4], dr = r[0xFF5];
        r[0xFF6] = (uint16_t)((dr >> 8 & 1) << 15 | (dr & 1) << 14 | (gb >> 8 & 1) << 13 | (gb & 1) << 12 | (dr >> 1 & 15) << 8 | (gb >> 9 & 15) << 4 | (gb >> 1 & 15));
    } else if (i >= 0xFF8) {                                       /* $2FFFF0 y $2FFFF2: donde empieza el banco */
        chip_banco(n, (((uint32_t)r[0xFF9] << 8 | r[0xFF8] >> 8) + 0x100000u) & 0xFFFFFFu);
        r[0xFF8] = (uint16_t)((r[0xFF8] & 0xFE00) | 0xA0); r[0xFF9] &= 0x7FFF;
    }
}

/* una lectura en $200000-$2FFFFF (a par) */
static uint16_t chip_lee(struct ng *n, uint32_t a)
{
    switch (n->chip) {
    case NGC_SMA:
        if (a == 0x2FE446) return 0x9A37;
        if (n->sma->azar1 && (a == n->sma->azar1 || a == n->sma->azar2)) return sma_azar(n);
        return p16(n, n->ce.base + (a & 0xFFFFF));
    case NGC_PVC: return a >= 0x2FE000 ? n->ce.ram[a >> 1 & 0xFFF] : p16(n, n->ce.base + (a & 0xFFFFF));
    case NGC_MSLUGX: if (a >= 0x2FFFE0 && a < 0x2FFFF0) return mslugx_lee(n); break;
    case NGC_FF2: return ff2_lee(n, a);
    case NGC_RAM: if (a < 0x202000) return n->ce.ram[a >> 1 & 0xFFF]; break;
    default: break;
    }
    return p16(n, (n->p_tam > 0x200000 ? 0x100000u + n->p_banco * 0x100000u : 0x100000u) + (a & 0xFFFFF));
}
/* una escritura (mascara: $FFFF, o el byte que se escribe; el 68000 repite el byte en las dos mitades). 1 si era cosa del chip */
static int chip_escribe(struct ng *n, uint32_t a, uint16_t v, uint16_t mascara)
{
    switch (n->chip) {
    case NGC_SMA: if (a == n->sma->banco) sma_banco(n, v); return 1;
    case NGC_PVC: if (a >= 0x2FE000) pvc_escribe(n, a, v, mascara); return 1;
    case NGC_MSLUGX:
        if (a < 0x2FFFE0 || a >= 0x2FFFF0) return 0;
        switch (a & 0xE) {
        case 0x0: n->ce.orden = 0; break;
        case 0x2: case 0x4: n->ce.orden |= v; break;
        case 0xA: n->ce.orden = 0; n->ce.cuenta = 0; break;
        default: break;
        }
        return 1;
    case NGC_KOF98:
        if (a != 0x20AAAA) return 0;
        if (v == 0x0090) n->ce.tapa = 1; else if (v == 0x00F0) n->ce.tapa = 2;
        return 1;
    case NGC_FF2: ff2_escribe(n, a, v); return 1;
    case NGC_RAM:
        if (a >= 0x202000) return 0;
        { uint16_t *r = &n->ce.ram[a >> 1 & 0xFFF]; *r = (uint16_t)((*r & ~mascara) | (v & mascara)); }
        return 1;
    default: return 0;
    }
}
/* KOF 98: $100-$103 */
static uint16_t kof98_cabecera(struct ng *n, uint32_t a)
{
    if (n->ce.tapa == 1) return a & 2 ? 0x00FD : 0x00C2;
    if (n->ce.tapa == 2) return a & 2 ? 0x4F2D : 0x4E45;
    return p16(n, a);
}

/* el banco (en casillas) de la capa fija: la fila fil (0..31, con las que no se ven) y la columna */
static uint32_t fija_banco1(const struct ng *n, int fil)            /* tipo 1: ordenes por filas en $7500, y el banco en $7580 */
{
    uint32_t b = 0, y = 0; uint32_t quiero = (uint32_t)(fil - 2) & 31u;
    for (uint32_t k = 0; y <= quiero; k += 2) {
        uint16_t w = n->vram[0x7580 + k];
        if (n->vram[0x7500 + k] == 0x0200 && (w & 0xFF00) == 0xFF00) { b = w & 3u; if (y++ == quiero) break; }
        y++;
    }
    return (b ^ 3u) << 12;
}
static uint32_t fija_banco2(const struct ng *n, int fil, int col)   /* tipo 2: seis casillas por palabra desde $7500 */
{
    uint16_t w = n->vram[0x7500u + ((uint32_t)(fil - 1) & 31u) + 32u * (uint32_t)(col / 6)];
    return (((uint32_t)w >> (5 - col % 6) * 2 & 3u) ^ 3u) << 12;
}
