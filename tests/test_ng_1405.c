/* SOMA_1405_NEOGEO_ZIP: donde va cada chip de un .zip de Neo Geo. Los .zip se hacen aqui, con chips de relleno (cada trozo de 64 KB dice de
 * que chip es y cual es), y se mira que lo montado este donde lo pone la placa. Sin argumentos. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ng.h"
#include "ng_zip.h"
#include "emu_sis.h"

int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam);
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam) { (void)c; (void)n; (void)tam; return 0; }
static int fallos, total;
static void *reserva(uint32_t n) { return malloc(n); }
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static uint32_t T[256];
static uint32_t crc(const uint8_t *d, uint32_t n) { uint32_t c = ~0u; for (uint32_t i = 0; i < n; i++) c = T[(c ^ d[i]) & 255] ^ (c >> 8); return ~c; }
/* cambia los 4 ultimos bytes para que el CRC sea q */
static void forja(uint8_t *b, uint32_t n, uint32_t q)
{
    uint32_t st = ~crc(b, n - 4), w = ~q;
    for (int k = 0; k < 4; k++) { uint32_t i = 0; while (T[i] >> 24 != w >> 24) i++; w = (w ^ T[i]) << 8 | i; }
    w ^= st; memcpy(b + n - 4, &w, 4);
}
struct ch { const char *nom; uint32_t tam; uint32_t crc; uint32_t cab; };        /* cab: donde lleva "NEO-GEO" (0: no) */
static uint8_t marca(const char *nom, uint32_t trozo) { uint32_t h = trozo * 37u + 11u; for (const char *p = nom; *p; p++) h = h * 131u + (uint8_t)*p; return (uint8_t)(h ^ h >> 8 ^ h >> 16); }
static uint8_t *zip(const struct ch *c, int n, uint32_t *tz)
{
    uint32_t t = 22; for (int i = 0; i < n; i++) t += c[i].tam + 76u + 2u * (uint32_t)strlen(c[i].nom);
    uint8_t *z = calloc(1, t); uint32_t o = 0, off[32];
    #define P16(p, v) do { (p)[0] = (uint8_t)(v); (p)[1] = (uint8_t)((v) >> 8); } while (0)
    #define P32(p, v) do { P16(p, v); P16((p) + 2, (v) >> 16); } while (0)
    uint32_t cr[32];
    for (int i = 0; i < n; i++) {
        uint32_t l = (uint32_t)strlen(c[i].nom); uint8_t *d = z + o + 30 + l;
        for (uint32_t k = 0; k < c[i].tam; k += 0x10000) memset(d + k, marca(c[i].nom, k >> 16), c[i].tam - k < 0x10000 ? c[i].tam - k : 0x10000);
        if (c[i].cab) memcpy(d + c[i].cab, "EN-OEG\0O", 8);
        if (c[i].crc) forja(d, c[i].tam, c[i].crc);
        cr[i] = crc(d, c[i].tam); off[i] = o;
        P32(z + o, 0x04034B50u); P16(z + o + 4, 20); P32(z + o + 14, cr[i]); P32(z + o + 18, c[i].tam); P32(z + o + 22, c[i].tam); P16(z + o + 26, l);
        memcpy(z + o + 30, c[i].nom, l); o += 30 + l + c[i].tam;
    }
    uint32_t cd = o;
    for (int i = 0; i < n; i++) {
        uint32_t l = (uint32_t)strlen(c[i].nom);
        P32(z + o, 0x02014B50u); P32(z + o + 16, cr[i]); P32(z + o + 20, c[i].tam); P32(z + o + 24, c[i].tam); P16(z + o + 28, l); P32(z + o + 42, off[i]);
        memcpy(z + o + 46, c[i].nom, l); o += 46 + l;
    }
    P32(z + o, 0x06054B50u); P16(z + o + 8, n); P16(z + o + 10, n); P32(z + o + 12, o - cd); P32(z + o + 16, cd);
    *tz = o + 22; return z;
}
static struct ng_neo h; static uint8_t *neo; static uint32_t tneo; static int cif;
static int monta(const struct ch *c, int n)
{
    static struct ngz_ent e[NGZ_MAX]; uint32_t tz; uint8_t *z = zip(c, n, &tz);
    int ne = ngz_lista(z, tz, e, NGZ_MAX), r = -9;
    free(neo); neo = 0; tneo = ngz_tam_neo(e, ne); cif = ngz_cifrado(e, ne);
    if (ne == n && tneo) {
        uint32_t ta = ngz_tam_aux(e, ne); uint8_t *aux = malloc(ta); neo = malloc(tneo);      /* justos: ASan ve si se sale */
        r = ngz_arma_neo(z, tz, e, ne, neo, tneo, aux, ta, "prueba"); free(aux);
        if (!r) r = ng_neo_cabecera(neo, tneo, &h);
    }
    free(z); return r;
}
enum { RP, RS, RM, RV, RW, RC };
static const uint8_t *reg(int r) { const uint8_t *d = neo + 4096; uint32_t t[5] = { h.p, h.s, h.m, h.v1, h.v2 }; for (int i = 0; i < r; i++) d += t[i]; return d; }
/* en la region r, desde off, el trozo k (64 KB) del chip nom, cada `paso` bytes */
static int esta(int r, uint32_t off, int paso, const char *nom, uint32_t k)
{
    const uint8_t *d = reg(r) + off; uint8_t m = marca(nom, k);
    for (uint32_t i = 0x200; i < 0xFFF0; i += 0x333) if (d[i * (uint32_t)paso] != m) return 0;
    return 1;
}
#define MB 0x100000u
#define N(a) ((int)(sizeof(a) / sizeof(a)[0]))
int main(void)
{
    setvbuf(stdout, 0, _IONBF, 0);
    for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; T[i] = c; }
    #define RESTO { "9-s1.s1", 0x20000, 0, 0 }, { "9-m1.m1", 0x20000, 0, 0 }, { "9-v1.v1", 0x80000, 0, 0 }, { "9-c1.c1", 0x80000, 0, 0 }, { "9-c2.c2", 0x80000, 0, 0 }
    {   struct ch c[] = { { "9-p1.p1", 2 * MB, 0, MB + 0x100 }, RESTO };                          /* las mitades cambiadas */
        CK(!monta(c, N(c)) && h.p == 2 * MB && !cif, "un p1 de 2 MB");
        CK(!memcmp(reg(RP) + 0x100, "EN-OEG", 6), "la cabecera, a $100");
        CK(esta(RP, 0x10000, 1, "9-p1.p1", 17) && esta(RP, MB, 1, "9-p1.p1", 0) && esta(RP, 2 * MB - 0x10000, 1, "9-p1.p1", 15), "la segunda mitad delante");
        c[0].cab = 0x100; CK(!monta(c, N(c)) && !memcmp(reg(RP) + 0x100, "EN-OEG", 6) && esta(RP, 0x10000, 1, "9-p1.p1", 1), "si ya esta en su sitio, no se toca");
        c[0].cab = 0; CK(!monta(c, N(c)) && esta(RP, 0, 1, "9-p1.p1", 0), "ni sin cabecera"); }
    {   struct ch c[] = { { "9-p1.p1", 2 * MB, 0, MB + 0x100 }, { "9-p2.sp2", 4 * MB, 0, 0 }, RESTO };
        CK(!monta(c, N(c)) && h.p == 6 * MB && esta(RP, 0, 1, "9-p1.p1", 0) && esta(RP, 2 * MB, 1, "9-p2.sp2", 0), "con p2, el p1 de 2 MB va seguido"); }
    {   struct ch c[] = { { "9-p1.p1", MB, 0, 0x100 }, { "9-p2.sp2", 4 * MB, 0, 0 }, RESTO };
        CK(!monta(c, N(c)) && h.p == 5 * MB && esta(RP, MB, 1, "9-p2.sp2", 0) && esta(RP, 5 * MB - 0x10000, 1, "9-p2.sp2", 63), "p1 de 1 MB y p2 detras"); }
    {   struct ch c[] = { { "9-p1.p1", MB / 2, 0, 0x100 }, { "9-p2.p2", 0x20000, 0, 0 }, RESTO };
        CK(!monta(c, N(c)) && h.p == 0xA0000 && esta(RP, 0x80000, 1, "9-p2.p2", 0), "p1 de 512 KB: p2 a los 512 KB, no al mega"); }
    {   struct ch c[] = { { "9-epr.ep1", MB / 2, 0, 0x100 }, { "9-epr.ep2", MB / 2, 0, 0 }, { "9-epr.ep3", MB / 2, 0, 0 }, { "9-epr.ep4", MB / 2, 0, 0 }, { "9-p5.p5", MB, 0, 0 }, RESTO };
        CK(!monta(c, N(c)) && h.p == 3 * MB && esta(RP, MB / 2, 1, "9-epr.ep2", 0) && esta(RP, 3 * MB / 2, 1, "9-epr.ep4", 0) && esta(RP, 2 * MB, 1, "9-p5.p5", 0), "ep1 a ep4 y p5"); }
    {   struct ch c[] = { { "9-epr.ep1", MB / 2, 0, 0x100 }, { "9-p1.p1", MB, 0, 0x100 }, RESTO };
        CK(!monta(c, N(c)) && h.p == MB && esta(RP, 0x10000, 1, "9-p1.p1", 1), "con p1, el ep1 de 512 KB es de otra version"); }
    {   struct ch c[] = { { "9-p1.p1", MB, 0, 0x100 }, { "9-ep1.ep1", 4 * MB, 0, 0 }, RESTO };
        CK(!monta(c, N(c)) && h.p == 5 * MB && esta(RP, MB, 1, "9-ep1.ep1", 0), "p1 y un ep1 grande: el banco"); }
    {   struct ch c[] = { { "9-p1.p1", MB, 0, 0x100 }, { "9-s1.s1", 0x20000, 0, 0 }, { "9-m1.m1", 0x20000, 0, 0 },
            { "9-v1.v1", 4 * MB, 0, 0 }, { "9-v2.v2", 2 * MB, 0, 0 }, { "9-v3.v3", MB, 0, 0 },
            { "9-c1.c1", 2 * MB, 0, 0 }, { "9-c2.c2", 2 * MB, 0, 0 }, { "9-c3.c3", 4 * MB, 0, 0 }, { "9-c4.c4", 4 * MB, 0, 0 }, { "9-c5.c5", MB, 0, 0 }, { "9-c6.c6", MB, 0, 0 } };
        CK(!monta(c, N(c)) && h.v1 == 9 * MB && esta(RV, 4 * MB, 1, "9-v2.v2", 0) && esta(RV, 8 * MB, 1, "9-v3.v3", 0) && !reg(RV)[7 * MB], "V de tamanos distintos: con su hueco");
        CK(h.c == 18 * MB && esta(RC, 0, 2, "9-c1.c1", 0) && esta(RC, 1, 2, "9-c2.c2", 0) && !reg(RC)[4 * MB] && !reg(RC)[8 * MB - 1], "C: el par c1/c2 y su hueco");
        CK(esta(RC, 8 * MB, 2, "9-c3.c3", 0) && esta(RC, 16 * MB - 0x1FFFF, 2, "9-c4.c4", 63) && esta(RC, 16 * MB, 2, "9-c5.c5", 0) && esta(RC, 18 * MB - 0x1FFFF, 2, "9-c6.c6", 15), "y los demas pares"); }
    {   static const uint32_t C1[8] = { 0x6D1C4AA9u, 0xFAA8EA99u, 0xBAD2D67Fu, 0xDDAB98A7u, 0xF72A939Eu, 0xD624C132u, 0x53E1C002u, 0x85EB5BCEu };
        struct ch c[] = { { "9-p1.p1", MB, 0, 0x100 }, { "9-s1.s1", 0x20000, 0, 0 }, { "9-m1.m1", 0x20000, 0, 0 }, { "9-v1.v1", MB, 0, 0 },
            { "9-c1.c1", 2 * MB, 0, 0 }, { "9-c2.c2", 2 * MB, 0, 0 }, { "9-c3.c3", 2 * MB, 0, 0 }, { "9-c4.c4", 2 * MB, 0, 0 } };
        CK(!monta(c, 8) && h.c == 8 * MB && esta(RC, 2 * MB, 2, "9-c1.c1", 16) && esta(RC, 4 * MB, 2, "9-c3.c3", 0), "chips de 2 MB corrientes: seguidos");
        for (int i = 0; i < 8; i++) {
            c[4].crc = C1[i];
            CK(!monta(c, 8) && h.c == 8 * MB && esta(RC, 0, 2, "9-c1.c1", 0) && esta(RC, 2 * MB, 2, "9-c3.c3", 0) && esta(RC, 4 * MB, 2, "9-c1.c1", 16) && esta(RC, 4 * MB + 1, 2, "9-c2.c2", 16) &&
               esta(RC, 6 * MB, 2, "9-c3.c3", 16) && esta(RC, 6 * MB + 1, 2, "9-c4.c4", 16), "partidos %d", i);
        }
        c[6].tam = c[7].tam = MB / 2; CK(!monta(c, 8) && h.c == 6 * MB && esta(RC, 2 * MB, 2, "9-c3.c3", 0) && !reg(RC)[3 * MB] && esta(RC, 4 * MB, 2, "9-c1.c1", 16), "partidos, con c3 de 512 KB");
        CK(!monta(c, 6) && h.c == 6 * MB && !reg(RC)[2 * MB] && esta(RC, 4 * MB, 2, "9-c1.c1", 16), "partidos, sin c3"); }
    {   struct ch c[] = { { "9-p1.p1", MB, 0, 0x100 }, { "9-s1.s1", 0x20000, 0, 0 }, { "9-m1.m1", 0x20000, 0, 0 }, { "9-v11.v11", MB, 0, 0 }, { "9-v22.v22", MB, 0, 0 },
            { "9-c1.c1", MB, 0, 0 }, { "9-c2.c2", MB, 0, 0 } };
        CK(!monta(c, N(c)) && h.v1 == 2 * MB && !h.v2 && esta(RV, MB, 1, "9-v22.v22", 0), "v22 sin v21: detras de v11");
        c[4].nom = "9-v21.v21"; CK(!monta(c, N(c)) && h.v1 == MB && h.v2 == MB && esta(RW, 0, 1, "9-v21.v21", 0), "v21: el ADPCM-B"); }
    {   struct ch c[] = { { "9-p1.p1", MB, 0, 0x100 }, { "9-m1.m1", 0x20000, 0, 0 }, { "9-v1.v1", MB, 0, 0 }, { "9-c1.c1", MB, 0, 0 }, { "9-c2.c2", MB, 0, 0 } };
        monta(c, N(c)); CK(cif, "sin chip S: cifrado");
        uint32_t tz; uint8_t *z = zip(c, N(c), &tz); const char *m = EMU_NG.no_juega(z, tz);
        CK(m && strstr(m, "cifrados") && strstr(m, ".neo"), "y se dice: %s", m ? m : "nada");
        void *e = calloc(1, EMU_NG.tam); emu_reserva = reserva; emu_libera = free;
        const uint8_t *pz[4] = { 0, 0, 0, 0 }; uint32_t pt[4] = { 0, 0, 0, 0 };
        CK(EMU_NG.carga_piezas(e, z, tz, pz, pt, -1, "x.zip") != 0, "y no se abre"); free(e); free(z); }
    free(neo);
    printf("%s Neo Geo, los chips del .zip (1405): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", total, fallos);
    return fallos ? 1 : 0;
}
