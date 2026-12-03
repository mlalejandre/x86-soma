/* SOMA_460_COMPRESOR: arc_deflate + arc_inflate sin nada de fuera (ASan/UBSan):
 *   - ida y vuelta en todos los niveles con datos de varias clases, escribiendo y leyendo a trozos de tamanos al azar, y con el
 *     estado del descompresor copiado entre trozos (como cuando viaja al servicio aislado)
 *   - el estado estropeado a proposito (cualquier byte) no rompe nada: o sigue o da AINF_E_ESTADO/AINF_E_DATOS
 *   - flujos cortados dan AINF_E_CORTO; basura da error sin salirse de la memoria
 *   - AES-128/192/256 con los vectores de FIPS-197, CRC-32 con el de referencia y fechas DOS */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "arc_core.h"
#include "arc_inflate.h"
#include "arc_deflate.h"

void *arc_alloc(uint32_t n) { return malloc(n ? n : 1); }
void arc_free(void *p) { free(p); }

static int fallos, n;
#define CK(c, ...) do { n++; if (!(c)) { fallos++; printf("FALLO: "); printf(__VA_ARGS__); printf("\n"); } } while (0)
static unsigned semilla = 460;
static unsigned rr(void) { semilla = semilla * 1103515245u + 12345u; return semilla >> 8; }
struct ob { uint8_t *p; size_t n, cap; };
static int em(void *c, const uint8_t *p, uint32_t k) { struct ob *o = c; if (o->n + k > o->cap) { o->cap = (o->n + k) * 2; o->p = realloc(o->p, o->cap); } memcpy(o->p + o->n, p, k); o->n += k; return 0; }

static int descomprime(const uint8_t *c, size_t cn, uint8_t *o, size_t cap, size_t *on, int copiar)
{
    struct ainf *z = malloc(sizeof *z); ainf_ini(z);
    size_t ip = 0; *on = 0; int r;
    for (;;) {
        uint32_t trozo = AINF_MIN_ENTRADA + rr() % 9000; if (ip + trozo > cn) trozo = (uint32_t)(cn - ip);
        int fin = ip + trozo >= cn;
        uint32_t sitio = 1 + rr() % 20000; if (*on + sitio > cap) sitio = (uint32_t)(cap - *on);
        uint32_t u, h;
        if (copiar) { struct ainf *z2 = malloc(sizeof *z2); memcpy(&z2->e, &z->e, sizeof z->e); memset(&z2->lit, 0xA5, sizeof z2->lit + sizeof z2->dist); free(z); z = z2; }
        r = ainf_paso(z, c + ip, trozo, fin, o + *on, sitio, &u, &h);
        ip += u; *on += h;
        if (r != AINF_SIGUE) break;
        if (!sitio && !u) break;
    }
    free(z);
    return r;
}

int main(void)
{
    static struct adef d;
    for (int it = 0; it < 120; it++) {
        size_t len = it < 4 ? (size_t)it : rr() % (it % 15 == 0 ? 400000 : 60000);
        uint8_t *src = malloc(len + 1);
        int clase = (int)(rr() % 5);
        for (size_t i = 0; i < len; i++)
            src[i] = clase == 0 ? (uint8_t)rr() : clase == 1 ? (uint8_t)"abcabcxyz"[rr() % 9] : clase == 2 ? (uint8_t)((i / 100) % 7)
                   : clase == 3 ? (uint8_t)(rr() % 10 ? 'a' : rr()) : (uint8_t)(i > 1000 && rr() % 40 ? src[i - 1 - rr() % 1000] : rr() % 64);
        int nivel = (int)(rr() % 10);
        struct ob o = { 0, 0, 0 };
        adef_ini(&d, nivel, em, &o);
        for (size_t p = 0; p < len; ) { size_t k = 1 + rr() % 70000; if (k > len - p) k = len - p; adef_escribe(&d, src + p, (uint32_t)k); p += k; }
        CK(adef_fin(&d) == 0, "adef_fin");
        uint8_t *dst = malloc(len + 16); size_t on;
        int r = descomprime(o.p, o.n, dst, len + 16, &on, it & 1);
        CK(r == AINF_FIN && on == len && !memcmp(dst, src, len), "ida y vuelta it=%d nivel=%d len=%zu r=%d on=%zu", it, nivel, len, r, on);
        if (len > 100 && clase != 0 && nivel > 0) CK(o.n < len, "comprime (it=%d nivel %d clase %d: %zu -> %zu)", it, nivel, clase, len, o.n);
        if (o.n > 10) {                                          /* cortado */
            size_t on2; r = descomprime(o.p, o.n / 2, dst, len + 16, &on2, 0);
            CK(r == AINF_E_CORTO || r == AINF_E_DATOS, "cortado it=%d r=%d", it, r);
        }
        for (int k = 0; k < 6 && o.n; k++) {                     /* basura en medio */
            uint8_t *x = malloc(o.n); memcpy(x, o.p, o.n);
            for (int j = 0; j < 4; j++) x[rr() % o.n] ^= (uint8_t)(1 + rr() % 255);
            size_t on3; (void)descomprime(x, o.n, dst, len + 16, &on3, 0);
            free(x);
        }
        free(src); free(dst); free(o.p);
    }
    /* estado estropeado: cualquier byte */
    {
        uint8_t txt[50000]; for (size_t i = 0; i < sizeof txt; i++) txt[i] = (uint8_t)("hola mundo "[i % 11] + (i % 97 == 0));
        struct ob o = { 0, 0, 0 };
        adef_ini(&d, 6, em, &o); adef_escribe(&d, txt, sizeof txt); adef_fin(&d);
        struct ainf *z = malloc(sizeof *z);
        uint8_t *out = malloc(1 << 20);
        int estados = 0;
        for (int it = 0; it < 3000; it++) {
            ainf_ini(z);
            uint32_t u, h;
            uint32_t corte = 1 + rr() % (uint32_t)o.n;
            ainf_paso(z, o.p, corte, 0, out, 1000 + rr() % 50000, &u, &h);
            uint8_t *e = (uint8_t *)&z->e;
            for (int j = 0; j < 1 + (int)(rr() % 4); j++) {
                size_t off = rr() % 4 ? rr() % 360 : rr() % sizeof z->e;
                e[off] = (uint8_t)rr();
            }
            int r = ainf_paso(z, o.p + u, (uint32_t)o.n - u, 1, out, 1 << 20, &u, &h);
            if (r == AINF_E_ESTADO) estados++;
            CK(r >= AINF_E_ESTADO && r <= AINF_FIN && h <= (1u << 20), "estado estropeado: r=%d", r);
        }
        CK(estados > 100, "se reconocen estados estropeados (%d)", estados);
        free(z); free(out); free(o.p);
    }
    /* AES (FIPS-197, apendice C) */
    {
        static const uint8_t pt[16] = { 0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff };
        static const uint8_t c128[16] = { 0x69, 0xc4, 0xe0, 0xd8, 0x6a, 0x7b, 0x04, 0x30, 0xd8, 0xcd, 0xb7, 0x80, 0x70, 0xb4, 0xc5, 0x5a };
        static const uint8_t c192[16] = { 0xdd, 0xa9, 0x7c, 0xa4, 0x86, 0x4c, 0xdf, 0xe0, 0x6e, 0xaf, 0x70, 0xa0, 0xec, 0x0d, 0x71, 0x91 };
        static const uint8_t c256[16] = { 0x8e, 0xa2, 0xb7, 0xca, 0x51, 0x67, 0x45, 0xbf, 0xea, 0xfc, 0x49, 0x90, 0x4b, 0x49, 0x60, 0x89 };
        uint8_t k[32], c[16]; for (int i = 0; i < 32; i++) k[i] = (uint8_t)i;
        struct arc_aes a;
        arc_aes_ini(&a, k, 16); arc_aes_bloque(&a, pt, c); CK(!memcmp(c, c128, 16), "AES-128");
        arc_aes_ini(&a, k, 24); arc_aes_bloque(&a, pt, c); CK(!memcmp(c, c192, 16), "AES-192");
        arc_aes_ini(&a, k, 32); arc_aes_bloque(&a, pt, c); CK(!memcmp(c, c256, 16), "AES-256");
    }
    CK(arc_crc32(0, "123456789", 9) == 0xCBF43926u, "CRC-32");
    CK(arc_crc32(arc_crc32(0, "1234", 4), "56789", 5) == 0xCBF43926u, "CRC-32 a trozos");
    CK(arc_dos_de_unix(1700000000ull) == ((uint32_t)(2023 - 1980) << 25 | 11u << 21 | 14u << 16 | 22u << 11 | 13u << 5 | 10u), "fecha DOS");
    CK(arc_unix_de_dos(arc_dos_de_unix(1700000000ull)) == 1700000000ull, "fecha DOS de vuelta");
    CK(arc_dos_de_unix(0) == (1u << 21 | 1u << 16), "antes de 1980");
    {
        uint8_t z[600]; memset(z, 0, sizeof z);
        CK(arc_formato(z, 600, "x.zip") == ARC_ZIP && arc_formato(z, 600, "x.rar") == ARC_DESCONOCIDO, "formato por la extension");
        CK(arc_formato((const uint8_t *)"Rar!\x1a\x07\x01\x00", 8, "a") == ARC_RAR && arc_formato((const uint8_t *)"7z\xbc\xaf\x27\x1c\0\4", 8, "a") == ARC_7Z, "firmas");
        CK(arc_formato((const uint8_t *)"\x1f\x8b\x08\0", 4, "a.tgz") == ARC_TGZ && arc_formato((const uint8_t *)"\x1f\x8b\x08\0", 4, "a.gz") == ARC_GZ, "gzip");
    }
    printf("test_arc_460: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
