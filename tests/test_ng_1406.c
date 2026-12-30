/* SOMA_1406_NEOGEO_CHIPS: los chips de los cartuchos (ng_chip.inc). Cartuchos inventados: cada trozo de 2 KB de la ROM P dice cual es. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ng.h"

int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam);
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam) { (void)c; (void)n; (void)tam; return 0; }
static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define MB 0x100000u
static struct ng *n; static uint8_t *neo, bios[NG_BIOS_TAM], sfix[NG_SFIX_TAM]; static uint32_t tneo;
static void p32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static uint8_t *P(uint32_t o) { return neo + 4096 + o; }
/* al: 1 con los bytes de cada palabra cambiados (como los .neo) */
static void hace(uint16_t ngh, uint32_t p, uint32_t s, int al)
{
    free(neo); tneo = 4096 + p + s; neo = calloc(1, tneo);
    memcpy(neo, "NEO\1", 4); p32(neo + 4, p); p32(neo + 8, s); memcpy(neo + 44, "PRUEBA", 6);
    for (uint32_t o = 0; o < p; o += 2) { uint16_t v = (uint16_t)((o & 0x7FE) ? (o >> 11) * 31u + (o & 0x7FE) : o >> 11); P(o)[al] = (uint8_t)(v >> 8); P(o)[!al] = (uint8_t)v; }
    const char *c = "NEO-GEO\0"; for (int i = 0; i < 8; i++) P(0x100)[i ^ al] = (uint8_t)c[i];
    P(0x108)[al] = (uint8_t)(ngh >> 8); P(0x108)[!al] = (uint8_t)ngh;
    const uint8_t *pz[NGP_N] = { bios, sfix, 0, 0 }; uint32_t pt[NGP_N] = { NG_BIOS_TAM, NG_SFIX_TAM, 0, 0 };
    CK(ng_carga(n, neo, tneo, pz, pt, 0) == 0, "carga %x", ngh);
}
#define W(a, v) ng_esc16(n, a, v)
#define R(a) ng_lee16(n, a)
/* lo que se ve en $200000 es el trozo de 2 KB `o` de la ROM */
static int ve(uint32_t o) { return R(0x200000) == (uint16_t)(o >> 11) && R(0x212800) == (uint16_t)((o + 0x12800) >> 11); }
/* el numero de banco k, con los bits donde los espera el chip (los demas, sucios) */
static uint16_t baraja(uint32_t k, const uint8_t *b) { uint16_t v = 0xFFFF; for (int i = 0; i < 6; i++) if (!(k >> (5 - i) & 1)) v = (uint16_t)(v & ~(1u << b[i])); return v; }
static uint32_t ff2(uint32_t esc, uint16_t v, uint32_t lee)          /* escribe y saca los 32 bits de 8 en 8 */
{
    uint32_t r = 0; W(0x200000 + esc, v);
    for (int i = 0; i < 4; i++) { r = r << 8 | R(0x200000 + lee); W(0x200000 + lee, 0); }
    return r;
}
int main(void)
{
    setvbuf(stdout, 0, _IONBF, 0);
    n = calloc(1, sizeof *n); ng_bios_soma(bios, sfix);
    /* corrientes */
    hace(0x201, 5 * MB, 0x20000, 1); CK(!n->chip && !n->fija_tipo && ve(MB), "un juego corriente");
    W(0x2FFFF0, 2); CK(ve(3 * MB), "su banco"); ng_esc8(n, 0x2FFFF1, 3); CK(ve(4 * MB), "y con un byte");
    hace(0x251, 5 * MB, 0x20000, 1); CK(!n->chip, "el KOF 99 de 5 MB (sin chip): bancos corrientes"); W(0x2FFFF0, 1); CK(ve(2 * MB), "y cambian");
    /* NEO-SMA */
    static const struct { uint16_t ngh; int var; uint32_t esc, a1, a2; uint8_t b[6]; struct { uint8_t k; uint32_t o; } t[5]; } S[] = {
        { 0x251, 0, 0x2FFFF0, 0x2FFFF8, 0x2FFFFA, { 5, 12, 10, 8, 6, 14 }, { { 0, 0 }, { 3, 0x300000 }, { 4, 0x3CC000 }, { 27, 0x592800 }, { 32, 0x598000 } } },
        { 0x253, 0, 0x2FFFC0, 0x2FFFCC, 0x2FFFF0, { 12, 14, 6, 7, 9, 5 }, { { 1, 0x100000 }, { 8, 0x2F0000 }, { 31, 0x5D0000 }, { 32, 0x458000 }, { 54, 0x600000 } } },
        { 0x253, 1, 0x2FFFC0, 0x2FFFCC, 0x2FFFF0, { 13, 11, 2, 14, 8, 4 }, { { 1, 0x100000 }, { 8, 0x2C8000 }, { 31, 0x6D0000 }, { 48, 0x5D8000 }, { 54, 0x6E8000 } } },
        { 0x256, 0, 0x2FFFE4, 0, 0, { 9, 3, 6, 15, 12, 14 }, { { 1, 0x20000 }, { 4, 0x70000 }, { 31, 0x310000 }, { 40, 0x400000 }, { 48, 0x4C0000 } } },
        { 0x256, 1, 0x2FFFE4, 0, 0, { 11, 12, 6, 1, 3, 15 }, { { 1, 0x30000 }, { 4, 0x80000 }, { 31, 0x320000 }, { 40, 0x400000 }, { 48, 0x4C0000 } } },
        { 0x257, 0, 0x2FFFEC, 0x2FFFD8, 0x2FFFDA, { 5, 10, 3, 7, 14, 15 }, { { 1, 0x100000 }, { 4, 0x3F7800 }, { 19, 0x623800 }, { 32, 0x618000 }, { 35, 0x61A800 } } } };
    for (unsigned i = 0; i < sizeof S / sizeof S[0]; i++) {
        hace(S[i].ngh, 9 * MB, 0x80000, (int)(i & 1)); ng_cartucho(n, S[i].var);
        CK(n->chip && ve(MB) && R(0x2FE446) == 0x9A37, "%x: el chip contesta", S[i].ngh);
        CK(ng_cartucho_dos(n) == (S[i].ngh == 0x253 || S[i].ngh == 0x256), "%x: dos cartuchos", S[i].ngh);
        for (int k = 0; k < 5; k++) { W(S[i].esc, baraja(S[i].t[k].k, S[i].b)); CK(ve(MB + S[i].t[k].o), "%x/%d: banco %d", S[i].ngh, S[i].var, S[i].t[k].k); }
        W(S[i].esc, baraja(63, S[i].b)); CK(ve(MB), "%x: un banco que no existe", S[i].ngh);
        W(S[i].esc ^ 0x10, 0x1234); W(0x200000, 0xFFFF); CK(ve(MB), "%x: lo demas no cambia el banco", S[i].ngh);
        if (S[i].a1) {
            uint16_t v = 0x2345; int bien = 1;
            for (int k = 0; k < 500; k++) {
                bien &= R(k & 1 ? S[i].a1 : S[i].a2) == v;
                int b = 0; static const int G[8] = { 2, 3, 5, 6, 7, 11, 12, 15 }; for (int g = 0; g < 8; g++) b ^= v >> G[g] & 1;
                v = (uint16_t)(v << 1 | b);
            }
            CK(bien, "%x: el generador", S[i].ngh);
        }
    }
    /* NEO-PVC */
    hace(0x269, 8 * MB, 0x80000, 1); CK(n->chip && n->fija_tipo == 2 && ve(MB), "PVC");
    W(0x2FFFF2, 0x0132); W(0x2FFFF0, 0x2800); CK(n->ce.base == 0x100000u + 0x013228u, "el banco empieza donde se quiera: %x", n->ce.base);
    W(0x2FFFF2, 0x0020); W(0x2FFFF0, 0x0000); CK(ve(MB + 0x2000), "banco a $2000");
    CK(R(0x2FFFF0) == 0x00A0 && R(0x2FFFF2) == 0x0020, "lo que queda en sus registros");
    W(0x2FE000, 0x1234); ng_esc8(n, 0x2FE001, 0x99); ng_esc8(n, 0x2FE002, 0x77); CK(R(0x2FE000) == 0x1299 && R(0x2FE002) == 0x7700 && ng_lee8(n, 0x2FE001) == 0x99, "su RAM, tambien a bytes");
    for (uint32_t c = 0; c < 0x10000; c += 0x35) {
        W(0x2FFFE0, (uint16_t)c); uint16_t gb = R(0x2FFFE2), dr = R(0x2FFFE4);
        uint16_t e1 = (uint16_t)((((c >> 4 & 15) << 1 | (c >> 13 & 1)) << 8) | ((c & 15) << 1 | (c >> 12 & 1))), e2 = (uint16_t)((c >> 15) << 8 | (c >> 8 & 15) << 1 | (c >> 14 & 1));
        W(0x2FFFE8, gb); W(0x2FFFEA, dr);
        if (gb != e1 || dr != e2 || R(0x2FFFEC) != c) { CK(0, "color %x: %x %x %x", c, gb, dr, R(0x2FFFEC)); break; }
    }
    CK(1, "colores");
    /* KOF 98 */
    hace(0x242, 6 * MB, 0x20000, 1); CK(R(0x100) == 0x4E45 && R(0x102) == 0x4F2D, "KOF 98: la cabecera");
    W(0x20AAAA, 0x0090); CK(R(0x100) == 0x00C2 && R(0x102) == 0x00FD && R(0x104) == 0x4745 && ng_lee8(n, 0x103) == 0xFD, "tapada");
    W(0x20AAAA, 0x00F0); CK(R(0x100) == 0x4E45 && R(0x102) == 0x4F2D, "y destapada"); W(0x2FFFF0, 4); CK(ve(5 * MB), "con sus bancos de siempre");
    /* Metal Slug X */
    hace(0x250, 5 * MB, 0x20000, 1);
    for (int i = 0; i < 64; i++) P(0xDEDD2)[i ^ 1] = (uint8_t)(i * 73 + 5);
    W(0x2FFFEA, 0); W(0x2FFFE0, 0); W(0x2FFFE2, 1); W(0x2FFFE2, 0); W(0x2FFFE6, 0);
    { int bien = 1; for (int i = 0; i < 512; i++) bien &= R(0x2FFFE8) == ((uint8_t)((i >> 3) * 73 + 5) >> (7 - (i & 7)) & 1); CK(bien, "Metal Slug X: los bits, en orden"); }
    W(0x2FFFE0, 0); W(0x2FFFE4, 0x0FFF);
    { int bien = 1; for (int i = 0; i < 512; i += 7) { W(0x10F00A, (uint16_t)(i + 1)); bien &= R(0x2FFFE8) == ((uint8_t)((i >> 3) * 73 + 5) >> (7 - (i & 7)) & 1); } CK(bien, "y el que se pide en $10F00A"); }
    W(0x2FFFF0, 2); CK(ve(3 * MB), "con sus bancos de siempre");
    /* Fatal Fury 2: lo que el juego espera (documentado aparte de como funciona el chip) */
    hace(0x047, MB, 0x20000, 1);
    CK(ff2(0x11112, 0x1111, 0x55550) == 0xFF000000u, "FF2 a"); CK(ff2(0x33332, 0x3333, 0x36008) == 0x0000FFFFu, "FF2 b");
    CK(ff2(0x44442, 0x4444, 0x36008) == 0x00FF0000u, "FF2 c"); CK(ff2(0x55552, 0x5555, 0x36000) == 0xFF00FF00u, "FF2 d");
    CK(ff2(0x56782, 0x1234, 0x55550) == 0xF05A3601u, "FF2 e"); CK(ff2(0x42812, 0x1824, 0x55550) == 0x81422418u, "FF2 f");
    W(0x256782, 0x1234); { uint16_t a = R(0x236000), b = R(0x236004); CK(a == 0xF0 && b == 0x0F, "FF2: con A2, los puntos cambiados: %x %x", a, b); }
    /* Jockey GP */
    hace(0x008, 2 * MB, 0x20000, 1); W(0x200000, 0xABCD); ng_esc8(n, 0x201FFF, 0x12); CK(R(0x200000) == 0xABCD && (R(0x201FFE) & 255) == 0x12 && R(0x202000) == (uint16_t)(0x102000 >> 11), "Jockey GP: su RAM");
    /* la capa fija de 512 KB: cada banco, de un color */
    static uint32_t linea[NG_ANCHO * NG_ALTO];
    #define COLOR(fil, col) (linea[((fil) * 8 - 16 + 4) * NG_ANCHO + (col) * 8 + 4])
    #define PINTA() do { n->destino = linea; n->fix_cart = 1; for (int y = 0; y < NG_ALTO; y++) ng_linea(n, y); } while (0)
    for (int t = 0; t < 3; t++) {
        static const uint16_t G[3] = { 0x253, 0x269, 0x201 };
        hace(G[t], 8 * MB, 0x80000, 1);
        for (uint32_t b = 0; b < 4; b++) memset(P(8 * MB) + b * 0x20000, (int)((b + 1) * 0x11), 0x20000);
        for (int i = 1; i <= 4; i++) ng_esc16(n, 0x400000 + (uint32_t)i * 2, (uint16_t)(i == 1 ? 0x000F : i == 2 ? 0x00F0 : i == 3 ? 0x0F00 : 0x0FFF));
        uint32_t q[4]; for (int b = 0; b < 4; b++) q[b] = n->rgb[0][b + 1];
        #define V(d, v) (n->vram[d] = (uint16_t)(v))
        if (t == 0) {                                              /* tipo 1 */
            for (int i = 0; i < 32; i++) V(0x7580 + i * 2, 0xFF03);
            PINTA(); CK(COLOR(5, 0) == q[3] && COLOR(20, 39) == q[3], "tipo 1, sin ordenes: el banco 3");
            V(0x7500, 0x0200); V(0x7580, 0xFF03);
            V(0x7500 + 8, 0x0200); V(0x7580 + 8, 0xFF01);           /* la orden 4: el banco 2 desde la fila 7 (dos sin ver, y cada cambio ocupa dos) */
            PINTA(); CK(COLOR(6, 3) == q[0] && COLOR(7, 3) == q[2] && COLOR(25, 3) == q[2], "tipo 1: cambia en una fila y se queda");
            V(0x7500 + 20, 0x0200); V(0x7580 + 20, 0xFF00); PINTA(); CK(COLOR(13, 3) == q[2] && COLOR(14, 3) == q[3], "tipo 1: y otra vez (cada orden ocupa dos filas)");
            V(0x7580 + 8, 0x0001); PINTA(); CK(COLOR(7, 3) == q[0], "tipo 1: sin la marca $FF no vale");
        } else if (t == 1) {                                       /* tipo 2: los ejemplos de la wiki */
            for (int i = 0; i < 0xE0; i++) V(0x7500 + i, 0x0FFF);
            PINTA(); CK(COLOR(5, 0) == q[0], "tipo 2: el banco 0");
            V(0x7504, 0x0FFF & ~(1 << 10)); V(0x7501 + 1, 0x0FFF & ~(3 << 4)); V(0x7528, 0x0FFF & ~(2 << 8));
            PINTA(); CK(COLOR(5, 0) == q[1] && COLOR(5, 1) == q[0], "casilla 0,5: campo a de $7504"); CK(COLOR(3, 3) == q[3] && COLOR(3, 2) == q[0], "casilla 3,3: campo d de $7502");
            CK(COLOR(9, 7) == q[2] && COLOR(9, 6) == q[0], "casilla 7,9: campo b de $7528");
        } else { for (int i = 0; i < 0x100; i++) V(0x7500 + i, 0); PINTA(); CK(COLOR(5, 0) == q[0], "un juego sin NEO-CMC no cambia de banco"); }
        n->fix_cart = 0;
    }
    /* partidas guardadas */
    {   hace(0x257, 9 * MB, 0x80000, 1); W(0x2FFFEC, baraja(19, S[5].b)); (void)R(0x2FFFD8); uint16_t az = n->ce.azar;
        uint32_t t = ng_estado_tam(); uint8_t *b = malloc(t); CK(ng_estado_guarda(n, b, t) == t, "guarda");
        ng_reinicia(n); CK(ve(MB) && n->ce.azar == 0x2345, "al reiniciar, el chip tambien");
        CK(ng_estado_carga(n, b, t) == 0 && ve(MB + 0x623800) && n->ce.azar == az, "y vuelve");
        uint32_t vieja = t - (uint32_t)sizeof(struct ng_chip_est); p32(b + 4, vieja); CK(ng_estado_carga(n, b, vieja) != 0, "una partida sin el chip no vale en este juego");
        hace(0x201, 5 * MB, 0x20000, 1); W(0x2FFFF0, 2); CK(ng_estado_guarda(n, b, t) == t, "guarda otro"); p32(b + 4, vieja);
        ng_reinicia(n); CK(ng_estado_carga(n, b, vieja) == 0 && ve(3 * MB), "pero si en uno corriente (las de antes de este parche)");
        p32(b + 4, t); memset(b + vieja, 0xFF, sizeof(struct ng_chip_est)); CK(ng_estado_carga(n, b, t) == 0, "una estropeada"); for (uint32_t a = 0x200000; a < 0x300000; a += 0x1FFE) (void)R(a);
        hace(0x268, 8 * MB, 0x80000, 1); (void)ng_estado_guarda(n, b, t); memset(b + vieja, 0xFF, sizeof(struct ng_chip_est)); CK(ng_estado_carga(n, b, t) == 0, "y con chip"); for (uint32_t a = 0x200000; a < 0x300000; a += 0x1FFE) (void)R(a);
        free(b); }
    free(neo); free(n);
    printf("%s Neo Geo, los chips de los cartuchos (1406): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", total, fallos);
    return fallos ? 1 : 0;
}
