/* SOMA_1408_NEOGEO_PROYECTO: la plantilla, el montaje de una carpeta de proyecto y el juego que sale, jugado en el emulador con la BIOS de SOMA. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "neo_proy.h"
#include "../src/apps/neo_plantilla.h"
#include "neo_ens.h"
#include "ng.h"
#include "ng_zip.h"

void *deco_alloc(uint32_t n) { return malloc(n ? n : 1); }
void deco_free(void *p) { free(p); }
void rng_bytes(void *p, size_t n); void rng_bytes(void *p, size_t n) { memset(p, 0, n); }
static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static struct { char r[100]; uint8_t *d; uint32_t n; } F[64]; static int NF, lleno;
static int busca(const char *r) { for (int i = 0; i < NF; i++) if (!strcmp(F[i].r, r)) return i; return -1; }
static int esc(void *c, const char *r, const uint8_t *d, uint32_t n) { (void)c; int i = busca(r); if (i < 0) { if (lleno && NF >= lleno) return -1; i = NF++; snprintf(F[i].r, 100, "%s", r); } else free(F[i].d); F[i].d = malloc(n + 1); memcpy(F[i].d, d, n); F[i].d[n] = 0; F[i].n = n; return 0; }
static int lee(void *c, const char *r, uint8_t **d) { (void)c; int i = busca(r); if (i < 0) return -1; *d = malloc(F[i].n + 1); memcpy(*d, F[i].d, F[i].n); return (int)F[i].n; }
static int trozo(void *c, const char *r, uint32_t off, uint8_t *d, uint32_t n, uint32_t *t) { (void)c; int i = busca(r); if (i < 0 || off > F[i].n) return -1; *t = F[i].n; if (n > F[i].n - off) n = F[i].n - off; if (n > 1u << 20) n = 1u << 20; memcpy(d, F[i].d + off, n); return (int)n; }
static const struct deco_es ES = { 0, esc, lee, 0, 0, trozo };
static const char *T(const char *r) { int i = busca(r); return i < 0 ? "" : (const char *)F[i].d; }
static void vacia(void) { while (NF) free(F[--NF].d); }
static void cambia(const char *r, const char *a, const char *b)            /* en un archivo, a por b */
{
    int i = busca(r); char *p = i < 0 ? 0 : strstr((char *)F[i].d, a); if (!p) { CK(0, "no esta '%s' en %s", a, r); return; }
    size_t na = strlen(a), nb = strlen(b), o = (size_t)(p - (char *)F[i].d), n = F[i].n; char *q = malloc(n + nb + 1);
    memcpy(q, F[i].d, o); memcpy(q + o, b, nb); memcpy(q + o + nb, p + na, n - o - na); esc(0, r, (uint8_t *)q, (uint32_t)(n - na + nb)); free(q);
}

static struct ng *N; static uint8_t bios[NG_BIOS_TAM], sfix[NG_SFIX_TAM]; static uint32_t ruido;
static uint8_t r8(uint32_t a) { return ng_lee8(N, a); }
static uint32_t sim(const char *n)                                          /* de salida/simbolos.txt */
{
    char b[80]; snprintf(b, sizeof b, " %s\n", n); const char *t = T("salida/simbolos.txt"), *p = strstr(t, b); if (!p) { CK(0, "no esta el simbolo %s", n); return 0; }
    while (p > t && p[-1] != '\n') p--;
    return (uint32_t)strtoul(p, 0, 16);
}
static void anda(int n) { static int16_t s[4096]; while (n--) { ng_cuadro(N); int k = ng_son_saca(&N->son, s, 2048); for (int i = 0; i < k * 2; i++) ruido += (uint32_t)abs(s[i]) > 200; } }
static void arranca(int mvs)
{
    const uint8_t *pz[NGP_N] = { bios, sfix, 0, 0 }; uint32_t pt[NGP_N] = { NG_BIOS_TAM, NG_SFIX_TAM, 0, 0 }; int i = busca(NEO_PROY_NEO);
    CK(i >= 0 && ng_carga(N, F[i].d, F[i].n, pz, pt, mvs) == 0, "carga"); ng_son_pon_salida(&N->son, 48000); N->destino = N->pantalla; ruido = 0;
}
/* cuantos puntos de un color hay en un trozo de la pantalla */
static int hay(uint32_t rgb, int x0, int y0, int x1, int y1) { uint32_t c = ng_color(nens_color(rgb)) & 0xFFFFFF; int k = 0; for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) k += (N->pantalla[y * NG_ANCHO + x] & 0xFFFFFF) == c; return k; }
#define HEROE 0x9654C8
static int columna_heroe(void) { for (int x = 0; x < NG_ANCHO; x++) if (hay(HEROE, x, 0, x + 1, NG_ALTO)) return x; return -1; }

int main(int argc, char **argv)
{
    for (uint32_t i = 0; i < NEO_PL_N; i++) if (strncmp(NEO_PL[i].ruta, "graficos/", 9)) {   /* lo generado, al dia (los PNG, no: cada zlib comprime a su manera) */
        char ru[200]; snprintf(ru, sizeof ru, "src/apps/neo_plantilla/%s", NEO_PL[i].ruta); FILE *f = fopen(ru, "rb"); static uint8_t b[65536]; size_t n = f ? fread(b, 1, sizeof b, f) : 0; if (f) fclose(f);
        CK(n == NEO_PL[i].n && !memcmp(b, NEO_PL[i].d, n), "%s no esta al dia: python3 tools/neo_plantilla_hace.py", ru);
    }
    setvbuf(stdout, 0, _IONBF, 0);
    struct deco_res r; char e[300]; N = calloc(1, sizeof *N); ng_bios_soma(bios, sfix);
    CK(neo_proy_monta(&ES, 0, &r, e, sizeof e) == DECO_E_FORMATO && strstr(e, "falta proyecto.txt"), "sin proyecto: %s", e);
    CK(neo_proy_nuevo(&ES, "Aventura", &r, e, sizeof e) == 0 && r.archivos == 10 && strstr(T("proyecto.txt"), "nombre: Aventura\n") && strstr(T("LEEME.txt"), "juega Aventura"), "la plantilla: %s", e);
    CK(neo_proy_nuevo(&ES, "Otra", &r, e, sizeof e) != 0 && strstr(e, "Ya hay") && strstr(T("proyecto.txt"), "Aventura"), "no pisa uno que ya esta");
    CK(neo_proy_monta(&ES, 1, &r, e, sizeof e) == 0, "se monta: %s", e); if (fallos) return 1;
    if (argc > 1) { FILE *f = fopen(argv[1], "wb"); if (f) { fwrite(F[busca(NEO_PROY_NEO)].d, 1, r.rom_tam, f); fclose(f); } }
    CK(!strcmp(r.rom_nombre, NEO_PROY_NEO) && r.instrucciones > 200 && r.cambios == 1 && strstr(T("salida/informe.txt"), "digo de seguridad") && strstr(T("salida/informe.txt"), "Memoria de trabajo") && strstr(T("salida/lineas.txt"), "codigo/principal.asm:"), "el informe (%u avisos):\n%s", r.cambios, T("salida/informe.txt"));
    { struct ng_neo h; int i = busca(NEO_PROY_NEO); CK(!ng_neo_cabecera(F[i].d, F[i].n, &h) && !strcmp(h.nombre, "Aventura") && h.ngh == 0x8001 && h.anio == 2026 && h.genero == 5 && h.p == 0x80000 && h.s == 0x20000 && h.m == 0x20000 && h.c == 0x100000 && !memcmp(F[i].d + 4096 + 0x100, "EN-OEG", 6), "la cabecera del .neo: %s %x %u %u", h.nombre, h.ngh, h.anio, h.genero); }
    /* los chips sueltos vuelven a dar el mismo cartucho */
    {   static const char *const C[] = { "p1.p1", "s1.s1", "m1.m1", "c1.c1", "c2.c2" }; uint8_t *z = calloc(1, 4u << 20); uint32_t o = 0, off[5], cr[5];
        #define P16(p, v) do { (p)[0] = (uint8_t)(v); (p)[1] = (uint8_t)((v) >> 8); } while (0)
        #define P32(p, v) do { P16(p, v); P16((p) + 2, (v) >> 16); } while (0)
        char nm[5][32]; int ix[5];
        for (int i = 0; i < 5; i++) { snprintf(nm[i], 32, "8001-%s", C[i]); char q[64]; snprintf(q, 64, "salida/chips/%s", nm[i]); ix[i] = busca(q); CK(ix[i] >= 0, "falta %s", q); if (ix[i] < 0) return 1;
            uint32_t n = F[ix[i]].n, l = (uint32_t)strlen(nm[i]); cr[i] = deco_crc32(F[ix[i]].d, n); off[i] = o; P32(z + o, 0x04034B50u); P32(z + o + 14, cr[i]); P32(z + o + 18, n); P32(z + o + 22, n); P16(z + o + 26, l); memcpy(z + o + 30, nm[i], l); memcpy(z + o + 30 + l, F[ix[i]].d, n); o += 30 + l + n; }
        uint32_t cd = o; for (int i = 0; i < 5; i++) { uint32_t n = F[ix[i]].n, l = (uint32_t)strlen(nm[i]); P32(z + o, 0x02014B50u); P32(z + o + 16, cr[i]); P32(z + o + 20, n); P32(z + o + 24, n); P16(z + o + 28, l); P32(z + o + 42, off[i]); memcpy(z + o + 46, nm[i], l); o += 46 + l; }
        P32(z + o, 0x06054B50u); P16(z + o + 8, 5); P16(z + o + 10, 5); P32(z + o + 12, o - cd); P32(z + o + 16, cd); o += 22;
        static struct ngz_ent en[NGZ_MAX]; int ne = ngz_lista(z, o, en, NGZ_MAX); uint32_t t = ngz_tam_neo(en, ne), ta = ngz_tam_aux(en, ne); uint8_t *m = malloc(t), *a = malloc(ta); int i = busca(NEO_PROY_NEO);
        CK(ne == 5 && t == F[i].n && !ngz_arma_neo(z, o, en, ne, m, t, a, ta, "x") && !memcmp(m + 4096, F[i].d + 4096, t - 4096), "en un .zip dan el mismo cartucho"); free(m); free(a); free(z); }
    /* a jugar */
    for (int mvs = 0; mvs < 2; mvs++) {
        arranca(mvs); anda(200);
        uint32_t jug = sim("jugando"), hx = sim("heroe_x"), hy = sim("heroe_y"); int c0 = columna_heroe();
        CK(r8(0x10FD80) & 0x80 && !r8(jug) && r8(hx) * 256 + r8(hx + 1) == 144 && hay(HEROE, 144, 140, 176, 192) > 50 && hay(0x5CB852, 0, 190, 320, 200) > 800 && hay(0xFFFFFF, 88, 30, 240, 44) > 300, "%s: el titulo, el heroe y el suelo (%d, %d, %d)", mvs ? "MVS" : "AES", hay(HEROE, 144, 140, 176, 192), hay(0x5CB852, 0, 190, 320, 200), hay(0xFFFFFF, 88, 30, 240, 44));
        if (argc > 2 && !mvs) { FILE *f = fopen(argv[2], "wb"); if (f) { fprintf(f, "P6 320 224 255\n"); for (int i = 0; i < 320 * 224; i++) { uint8_t b[3] = { (uint8_t)(N->pantalla[i] >> 16), (uint8_t)(N->pantalla[i] >> 8), (uint8_t)N->pantalla[i] }; fwrite(b, 1, 3, f); } fclose(f); } }
        if (mvs) { N->mandos[0] = NG_START; anda(3); N->mandos[0] = 0; anda(3); CK(!r8(jug), "MVS: sin moneda no se juega"); N->mandos[0] = NG_SELECT; anda(6); N->mandos[0] = 0; anda(6); }
        ruido = 0; N->mandos[0] = NG_START; anda(4); N->mandos[0] = 0; anda(20);
        CK(r8(jug) == 1 && r8(0x10FDAF) == 2 && !hay(0xFFFFFF, 88, 30, 240, 44) && ruido > 1000, "Start: a jugar, sin titulo y con su sonido (%u)", ruido);
        N->mandos[0] = NG_DCHA; anda(30); N->mandos[0] = 0; anda(2); int c1 = columna_heroe(); CK(c1 >= c0 + 56 && c1 <= c0 + 64, "a la derecha: de %d a %d", c0, c1);
        N->mandos[0] = NG_IZQ; anda(300); N->mandos[0] = 0; anda(2); CK(r8(hx) == 0 && r8(hx + 1) == 0 && columna_heroe() < 10 && r8(sim("izquierda")) == 1, "a la izquierda, hasta el borde (%d)", columna_heroe());
        anda(60); ruido = 0; N->mandos[0] = NG_A; anda(12); int alto = r8(hy) * 256 + r8(hy + 1); CK(alto < 140 && ruido > 1000, "salta (%d) y suena (%u)", alto, ruido); N->mandos[0] = 0; anda(60); CK(r8(hy) * 256 + r8(hy + 1) == 160, "y cae al suelo");
        ng_mide(N, 1); anda(60); CK(N->med.perro_max <= 1 && N->med.peor_n >= 21 && N->med.peor_n <= 25, "el inspector: %u sprites en una linea, perro %u", N->med.peor_n, N->med.perro_max); ng_mide(N, 0);
        N->mandos[0] = NG_D; anda(3); N->mandos[0] = 0; anda(20); CK(!r8(jug) && r8(0x10FDAF) == 1 && hay(0xFFFFFF, 88, 30, 240, 44) > 300, "D: fin de la partida");
        anda(2200); CK(r8(0x10FD80) & 0x80 && hay(HEROE, 144, 140, 176, 192) > 50, "y al rato, por la BIOS, otra vez al principio");
    }
    /* los errores */
    cambia("codigo/principal.asm", "bsr     prepara", "bsr     prepra"); cambia("codigo/principal.asm", "clr.b   hay_cuadro", "clr.q   hay_cuadro"); cambia("codigo/graficos.asm", "\"graficos/suelo.png\"\n", "\"graficos/sueelo.png\"\n");
    CK(neo_proy_monta(&ES, 0, &r, e, sizeof e) == DECO_E_ENSAMBLA && strstr(e, "codigo/graficos.asm, l\303\255nea ") && strstr(e, "sueelo.png") && strstr(e, "salida/errores.txt") && r.cambios == 2 && strstr(T("salida/errores.txt"), "codigo/principal.asm, l"), "los errores, contados: %s | %s", e, T("salida/errores.txt"));
    cambia("codigo/graficos.asm", "sueelo", "suelo"); cambia("codigo/principal.asm", "clr.q", "clr.b"); CK(neo_proy_monta(&ES, 0, &r, e, sizeof e) == DECO_E_ENSAMBLA && strstr(e, "no existe prepra") && r.cambios == 1, "y el otro: %s", e); cambia("codigo/principal.asm", "prepra", "prepara");
    cambia("codigo/cabecera.asm", "PROYECTO_NUMERO ", "$1234"); CK(!neo_proy_monta(&ES, 0, &r, e, sizeof e) && r.cambios == 2 && strstr(T("salida/informe.txt"), "no es el de proyecto.txt"), "los avisos: %s", T("salida/informe.txt"));
    cambia("proyecto.txt", "numero: 8001", "numero: 80zz"); CK(neo_proy_monta(&ES, 0, &r, e, sizeof e) == DECO_E_FORMATO && strstr(e, "numero"), "un numero que no vale: %s", e); cambia("proyecto.txt", "numero: 80zz", "a\303\261o: 2027\nnumero: 0x");
    cambia("proyecto.txt", "numero: 0x", "numero: 12345"); CK(neo_proy_monta(&ES, 0, &r, e, sizeof e) == DECO_E_FORMATO, "ni uno largo"); cambia("proyecto.txt", "numero: 12345", "numero: 1"); cambia("proyecto.txt", "codigo: codigo", "codigo: ../codigo"); CK(neo_proy_monta(&ES, 0, &r, e, sizeof e) == DECO_E_FORMATO && strstr(e, "codigo"), "ni un codigo de fuera: %s", e);
    lleno = NF; cambia("proyecto.txt", "codigo: ../codigo", "codigo: codigo"); CK(neo_proy_monta(&ES, 1, &r, e, sizeof e) == DECO_E_ESCRIBE && strstr(e, "No se pudo escribir salida/chips/"), "sin sitio en el disco: %s", e); lleno = 0;
    /* uno grande, con bancos y voces */
    vacia(); esc(0, "proyecto.txt", (const uint8_t *)"nombre: Grande\nnumero: 1234\ncodigo: a.asm\n", 42);
    { const char *a = " org $100\n dc.b \"NEO-GEO\",0\n rept 3\n nop\n endr\nseccion banco 2\nx: dc.l $11223344\nseccion c\n ds.b 128*131072\ncc: ds.b 128,$5A\n seccion v1\n ds.b 5*1024*1024,1\nseccion v2\n ds.b 9,2\n"; esc(0, "a.asm", (const uint8_t *)a, (uint32_t)strlen(a)); }
    CK(!neo_proy_monta(&ES, 1, &r, e, sizeof e) && busca("salida/chips/1234-p2.sp2") >= 0 && busca("salida/chips/1234-v12.v12") >= 0 && busca("salida/chips/1234-v21.v21") >= 0 && busca("salida/chips/1234-c4.c4") >= 0 && busca("salida/chips/1234-c5.c5") < 0 && strstr(T("salida/informe.txt"), "Programa, banco 2"), "uno grande: %s", e);
    { int i = busca("salida/chips/1234-p2.sp2"), j = busca("salida/chips/1234-c3.c3"); CK(i >= 0 && F[i].n == 4u << 20 && F[i].d[2u << 20] == 0x22 && F[i].d[(2u << 20) + 1] == 0x11 && j >= 0 && F[j].d[0] == 0x5A && F[j].d[63] == 0x5A && !F[j].d[64], "sus bytes, en su sitio"); }
    vacia(); free(N);
    printf("%s Neo Geo, los proyectos (1408): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", total, fallos);
    return fallos ? 1 : 0;
}
