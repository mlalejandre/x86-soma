/* SOMA_528_WIKI_SWK: la Wikipedia convertida a "SOMA Wiki" (src/apps/swk.h) se lee igual que la ZIM de la que sale.
 *   - la ZIM de prueba de 494 (libzim 9, zstd) y otra hecha aqui con 3000 articulos, redirecciones, imagenes, metadatos y una
 *     entrada X (que no se copia), en clusters sin comprimir;
 *   - cada articulo se encuentra por su ruta y por su titulo (sin mayusculas ni tildes, y por prefijo), y sus bytes son los mismos;
 *   - las redirecciones llevan a su articulo; al azar sale siempre un articulo; las claves que caen en el borde de una pagina;
 *   - con --sin-imagenes las imagenes quedan sin datos; una cabecera, una ficha o un bloque danados se rechazan sin leer fuera. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "zim.h"
#include "swk.h"
#include "arc_inflate.h"

#define ZIM_A_SOMA_SIN_MAIN
#include "../tools/zim_a_soma.c"

static int n, fallos;
static void ck(int c, const char *q) { n++; if (!c) { fallos++; printf("FALLO: %s\n", q); } }

/* ---------------------------------------------------------------- una ZIM pequena hecha a mano (clusters sin comprimir) */
struct zitem { char ns; char url[64], tit[96]; int mime, redir; uint32_t dest; uint8_t *d; uint32_t dn; uint32_t cl, bl; };
static struct zitem *ZI; static int NZ;
static int cmp_zi(const void *a, const void *b) { const struct zitem *x = a, *y = b; if (x->ns != y->ns) return x->ns - y->ns; return strcmp(x->url, y->url); }
static void p32(FILE *f, uint32_t v) { uint8_t b[4]; swk_pon32(b, v); fwrite(b, 1, 4, f); }
static void p64(FILE *f, uint64_t v) { p32(f, (uint32_t)v); p32(f, (uint32_t)(v >> 32)); }
static void p16(FILE *f, uint16_t v) { uint8_t b[2]; swk_pon16(b, v); fwrite(b, 1, 2, f); }
static const char *PAL[] = { "madrid", "sevilla", "lince", "rio", "monta\303\261a", "historia", "ciencia", "\303\241rbol", "m\303\272sica", "pa\303\255s", "\303\261u", "Zaragoza" };
static void hace_zim(const char *ruta, int narts)
{
    NZ = 0; ZI = calloc((size_t)narts * 2 + 64, sizeof *ZI);
    srand(5);
    for (int i = 0; i < narts; i++) {
        struct zitem *z = &ZI[NZ++]; z->ns = 'C'; snprintf(z->url, sizeof z->url, "Art_%05d", i);
        snprintf(z->tit, sizeof z->tit, "%s %s %d", PAL[rand() % 12], PAL[rand() % 12], i);
        if (i % 7 == 0) z->tit[0] = (char)('A' + i % 26);
        int len = 100 + rand() % 3000; z->d = malloc((size_t)len); z->dn = (uint32_t)len;
        int k = snprintf((char *)z->d, (size_t)len, "<html><body><h1>%s</h1>", z->tit);
        for (int j = k; j < len; j++) z->d[j] = (uint8_t)('a' + (i * 7 + j) % 26);
        z->mime = 0;
    }
    for (int i = 0; i < narts; i += 3) { struct zitem *z = &ZI[NZ++]; z->ns = 'C'; snprintf(z->url, sizeof z->url, "Red_%05d", i); snprintf(z->tit, sizeof z->tit, "Desv\303\255o %d", i); z->redir = 1; z->dest = (uint32_t)i; }
    for (int i = 0; i < 20; i++) { struct zitem *z = &ZI[NZ++]; z->ns = 'C'; snprintf(z->url, sizeof z->url, "img/%02d.png", i); z->mime = 1; z->dn = 5000 + (uint32_t)i * 300; z->d = malloc(z->dn); for (uint32_t j = 0; j < z->dn; j++) z->d[j] = (uint8_t)(rand() & 255); }
    { struct zitem *z = &ZI[NZ++]; z->ns = 'M'; strcpy(z->url, "Title"); z->mime = 2; z->d = (uint8_t *)strdup("Wiki de prueba"); z->dn = 14; }
    { struct zitem *z = &ZI[NZ++]; z->ns = 'M'; strcpy(z->url, "Date"); z->mime = 2; z->d = (uint8_t *)strdup("2025-01-15"); z->dn = 10; }
    { struct zitem *z = &ZI[NZ++]; z->ns = 'X'; strcpy(z->url, "fulltext/xapian"); z->mime = 2; z->d = (uint8_t *)strdup("indice que no se copia"); z->dn = 22; }
    { struct zitem *z = &ZI[NZ++]; z->ns = 'C'; strcpy(z->url, "Lince_iberico"); strcpy(z->tit, "Lince ib\303\251rico"); z->mime = 0; z->d = (uint8_t *)strdup("<html><body>El lince ib\xc3\xa9rico</body></html>"); z->dn = (uint32_t)strlen((char *)z->d); }
    /* las redirecciones apuntan por ruta: se resuelven tras ordenar */
    for (int i = 0; i < NZ; i++) if (ZI[i].redir) { char u[64]; snprintf(u, sizeof u, "Art_%05u", ZI[i].dest); strcpy(ZI[i].tit + 60, u); }
    qsort(ZI, (size_t)NZ, sizeof *ZI, cmp_zi);
    for (int i = 0; i < NZ; i++) if (ZI[i].redir) for (int j = 0; j < NZ; j++) if (ZI[j].ns == 'C' && !strcmp(ZI[j].url, ZI[i].tit + 60)) ZI[i].dest = (uint32_t)j;
    /* clusters: 20 entradas cada uno */
    int ncl = 0, enc = 0;
    for (int i = 0; i < NZ; i++) if (!ZI[i].redir) { ZI[i].cl = (uint32_t)ncl; ZI[i].bl = (uint32_t)enc; if (++enc == 20) { enc = 0; ncl++; } }
    if (enc) ncl++;
    FILE *f = fopen(ruta, "wb");
    static const char *mimes[] = { "text/html", "image/png", "text/plain" };
    uint64_t pos_mime = 80, p = 80; for (int i = 0; i < 3; i++) p += strlen(mimes[i]) + 1;
    p += 1;
    uint64_t pos_url = p; p += (uint64_t)NZ * 8;
    uint64_t pos_tit = p; p += (uint64_t)NZ * 4;
    uint64_t pos_cl = p; p += (uint64_t)ncl * 8;
    uint64_t *doff = malloc((size_t)NZ * 8);
    for (int i = 0; i < NZ; i++) { doff[i] = p; p += (ZI[i].redir ? 12 : 16) + strlen(ZI[i].url) + 1 + (ZI[i].redir ? strlen(ZI[i].tit) : strlen(ZI[i].tit)) + 1; }
    uint64_t *coff = malloc((size_t)ncl * 8 + 8);
    for (int c = 0; c < ncl; c++) {
        coff[c] = p; uint32_t nb = 0, tam = 0; for (int i = 0; i < NZ; i++) if (!ZI[i].redir && ZI[i].cl == (uint32_t)c) { nb++; tam += ZI[i].dn; }
        p += 1 + 4 * (nb + 1) + tam;
    }
    uint64_t pos_chk = p;
    p32(f, 72173914u); p16(f, 6); p16(f, 1); for (int i = 0; i < 16; i++) fputc(i, f);
    p32(f, (uint32_t)NZ); p32(f, (uint32_t)ncl); p64(f, pos_url); p64(f, pos_tit); p64(f, pos_cl); p64(f, pos_mime);
    uint32_t principal = 0; for (int i = 0; i < NZ; i++) if (!strcmp(ZI[i].url, "Lince_iberico")) principal = (uint32_t)i;
    p32(f, principal); p32(f, 0xFFFFFFFFu); p64(f, pos_chk);
    for (int i = 0; i < 3; i++) fwrite(mimes[i], 1, strlen(mimes[i]) + 1, f);
    fputc(0, f);
    for (int i = 0; i < NZ; i++) p64(f, doff[i]);
    for (int i = 0; i < NZ; i++) p32(f, (uint32_t)i);
    for (int c = 0; c < ncl; c++) p64(f, coff[c]);
    for (int i = 0; i < NZ; i++) {
        struct zitem *z = &ZI[i];
        p16(f, z->redir ? 0xFFFF : (uint16_t)z->mime); fputc(0, f); fputc(z->ns, f); p32(f, 0);
        if (z->redir) p32(f, z->dest); else { p32(f, z->cl); p32(f, z->bl); }
        fwrite(z->url, 1, strlen(z->url) + 1, f);
        if (z->redir) { char t[96]; strcpy(t, z->tit); t[59] = 0; fwrite(z->tit, 1, strlen(z->tit) + 1, f); } else fwrite(z->tit, 1, strlen(z->tit) + 1, f);
    }
    for (int c = 0; c < ncl; c++) {
        fputc(1, f); uint32_t nb = 0; for (int i = 0; i < NZ; i++) if (!ZI[i].redir && ZI[i].cl == (uint32_t)c) nb++;
        uint32_t o = 4 * (nb + 1); p32(f, o);
        for (int i = 0; i < NZ; i++) if (!ZI[i].redir && ZI[i].cl == (uint32_t)c) { o += ZI[i].dn; p32(f, o); }
        for (int i = 0; i < NZ; i++) if (!ZI[i].redir && ZI[i].cl == (uint32_t)c) fwrite(ZI[i].d, 1, ZI[i].dn, f);
    }
    for (int i = 0; i < 16; i++) fputc(0, f);
    fclose(f); free(doff); free(coff);
}

/* ---------------------------------------------------------------- lectura de la carpeta convertida */
static char g_carp[512]; static int g_rompe = -1; static uint64_t g_rompe_off;
static int lee_swk(void *ctx, int fich, uint64_t off, void *b, uint32_t nn)
{
    (void)ctx; char nm[64], p[700]; swk_nombre_fich(fich, nm, sizeof nm); snprintf(p, sizeof p, "%s/%s", g_carp, nm);
    FILE *f = fopen(p, "rb"); if (!f) return -1;
    fseeko(f, (off_t)off, SEEK_SET); size_t r = fread(b, 1, nn, f); fclose(f);
    if (fich == g_rompe && off <= g_rompe_off && g_rompe_off < off + r) ((uint8_t *)b)[g_rompe_off - off] ^= 0x5A;
    return (int)r;
}
static uint8_t *datos(struct swk *w, uint32_t idx, uint32_t *dn)
{
    struct swk_ficha f; struct swk_blq b; if (swk_ficha(w, idx, &f) || f.tipo != SWK_T_DATOS || swk_blq(w, f.bloque, &b)) return 0;
    uint8_t *c = malloc(b.clen ? b.clen : 1), *u = malloc(b.ulen ? b.ulen : 1);
    if (lee_swk(0, SWK_F_DATOS + b.fich, b.desp, c, b.clen) != (int)b.clen) { free(c); free(u); return 0; }
    if (b.comp == SWK_C_DEFLATE) {
        struct ainf *z = malloc(sizeof *z); ainf_ini(z); uint32_t us = 0, he = 0;
        int r = ainf_paso(z, c, b.clen, 1, u, b.ulen, &us, &he); free(z);
        if (r < 0 || he != b.ulen) { free(c); free(u); return 0; }
    } else memcpy(u, c, b.clen);
    free(c);
    uint32_t ini, lar; if (swk_trozo(&f, &b, &ini, &lar)) { free(u); return 0; }
    uint8_t *o = malloc(lar ? lar : 1); memcpy(o, u + ini, lar); free(u); *dn = lar; return o;
}

int main(void)
{
    struct swk w; uint32_t r[16]; struct zim_ent e;
    /* 1. la ZIM de 494 (zstd, libzim 9) */
    if (system("rm -rf build/tests/swk528 && mkdir -p build/tests/swk528")) {}
    ck(zim_a_soma("tests/data/wiki_zim63_494.zim", "build/tests/swk528", 0, 1) == 0, "convierte la ZIM de 494");
    snprintf(g_carp, sizeof g_carp, "build/tests/swk528/wiki_zim63_494.swk");
    ck(swk_abre(&w, lee_swk, 0) == SWK_OK, "se abre la carpeta");
    int k = swk_busca_titulos(&w, "lince", r, 8);
    ck(k >= 1 && swk_resuelve(&w, r[0], &e, 0) == 0 && !strcmp(e.ruta, "Lince_iberico"), "buscar \"lince\" (494)");
    ck(swk_busca_titulos(&w, "Port", r, 8) >= 1, "y la portada (494)");
    swk_cierra(&w);
    /* 2. una ZIM con 3000 articulos */
    hace_zim("build/tests/swk528/grande.zim", 3000);
    ck(zim_a_soma("build/tests/swk528/grande.zim", "build/tests/swk528", 0, 1) == 0, "convierte la ZIM grande");
    snprintf(g_carp, sizeof g_carp, "build/tests/swk528/grande.swk");
    ck(swk_abre(&w, lee_swk, 0) == SWK_OK && w.entradas == (uint32_t)NZ, "se abre: mismas entradas");
    ck(w.pag_rutas > 3 && w.pag_titulos > 3, "varias paginas de rutas y de titulos");
    ck(!strcmp(w.titulo, "Wiki de prueba") && !strcmp(w.fecha, "2025-01-15"), "titulo y fecha de los metadatos");
    ck(w.principal < w.entradas && swk_entrada(&w, w.principal, &e) == 0 && !strcmp(e.ruta, "Lince_iberico"), "la portada");
    int malr = 0, malt = 0, mald = 0, malred = 0;
    for (int i = 0; i < NZ; i++) {
        struct zitem *z = &ZI[i]; uint32_t ix;
        if (z->ns == 'X') { if (swk_busca_ruta(&w, 'X', z->url, &ix) != SWK_E_NO) malr++; continue; }
        if (swk_busca_ruta(&w, z->ns, z->url, &ix) || ix != (uint32_t)i) { malr++; continue; }
        if (z->redir) { if (swk_resuelve(&w, ix, &e, &ix) || ix != z->dest) malred++; continue; }
        uint32_t dn; uint8_t *d = datos(&w, (uint32_t)i, &dn);
        if (!d || dn != z->dn || memcmp(d, z->d, dn)) mald++;
        free(d);
        if (z->ns == 'C' && z->mime == 0) {
            int m = swk_busca_titulos(&w, z->tit, r, 16), hay = 0;
            for (int j = 0; j < m; j++) if (r[j] == (uint32_t)i) hay = 1;
            if (!hay) malt++;
        }
    }
    ck(!malr, "cada entrada se encuentra por su ruta (y la X no)");
    ck(!mald, "los datos de cada entrada son los mismos (texto en DEFLATE, imagenes tal cual)");
    ck(!malt, "cada articulo se encuentra por su titulo");
    ck(!malred, "las redirecciones llevan a su articulo");
    if (malr || mald || malt || malred) printf("   rutas %d, datos %d, titulos %d, redirecciones %d\n", malr, mald, malt, malred);
    k = swk_busca_titulos(&w, "LINCE IBERICO", r, 8);
    ck(k >= 1 && swk_entrada(&w, r[0], &e) == 0 && !strcmp(e.ruta, "Lince_iberico"), "sin mayusculas ni tildes");
    k = swk_busca_titulos(&w, "desvio 3", r, 16);
    ck(k >= 1 && swk_resuelve(&w, r[0], &e, 0) == 0 && !strncmp(e.ruta, "Art_", 4), "las redirecciones estan en la lista por titulo");
    k = swk_busca_titulos(&w, "m", r, 16); ck(k == 16, "un prefijo corto llena la lista (cruza paginas)");
    ck(swk_busca_titulos(&w, "zzzzzz", r, 8) == 0 && swk_busca_titulos(&w, "", r, 8) == 0, "sin resultados");
    int azar_ok = 1; for (uint32_t s = 1; s < 200; s++) { uint32_t ix; if (swk_al_azar(&w, s * 7919u, &ix) || swk_entrada(&w, ix, &e) || !zim_es_articulo(&w.z, &e)) azar_ok = 0; }
    ck(azar_ok, "al azar: siempre un articulo");
    {   /* las primeras claves de cada pagina: se encuentran (bordes) */
        int bordes = 0, mal = 0;
        for (uint32_t p = 0; p < w.pag_rutas; p++) {
            const uint8_t *ix = w.ridx + (size_t)p * SWK_IDX; if (ix[0] < 2 || ix[0] >= SWK_IDX - 1) continue;
            char ru[80]; memcpy(ru, ix + 2, ix[0] - 1u); ru[ix[0] - 1] = 0; uint32_t q;
            bordes++; if (swk_busca_ruta(&w, (char)ix[1], ru, &q)) mal++;
        }
        ck(bordes > 3 && !mal, "las rutas en el borde de una pagina");
    }
    swk_cierra(&w);
    /* 3. sin imagenes */
    if (system("rm -rf build/tests/swk528/si && mkdir -p build/tests/swk528/si")) {}
    ck(zim_a_soma("build/tests/swk528/grande.zim", "build/tests/swk528/si", 1, 1) == 0, "--sin-imagenes");
    snprintf(g_carp, sizeof g_carp, "build/tests/swk528/si/grande.swk");
    if (swk_abre(&w, lee_swk, 0) == SWK_OK) {
        uint32_t ix; struct swk_ficha f;
        ck(swk_busca_ruta(&w, 'C', "img/03.png", &ix) == 0 && swk_ficha(&w, ix, &f) == 0 && f.tipo == SWK_T_NADA, "la imagen queda sin datos");
        ck(swk_busca_ruta(&w, 'C', "Art_00010", &ix) == 0 && swk_ficha(&w, ix, &f) == 0 && f.tipo == SWK_T_DATOS, "el texto si");
        swk_cierra(&w);
    } else ck(0, "--sin-imagenes: se abre");
    /* 4. danos */
    snprintf(g_carp, sizeof g_carp, "build/tests/swk528/grande.swk");
    g_rompe = SWK_F_CAB; g_rompe_off = 3; ck(swk_abre(&w, lee_swk, 0) == SWK_E_FORMATO, "cabecera danada: se rechaza");
    g_rompe = SWK_F_CAB; g_rompe_off = 15; ck(swk_abre(&w, lee_swk, 0) == SWK_E_FORMATO, "un numero de entradas imposible: se rechaza");
    g_rompe = -1;
    if (swk_abre(&w, lee_swk, 0) == SWK_OK) {
        struct swk_ficha f; struct swk_blq b;
        g_rompe = SWK_F_ENT; g_rompe_off = 5 * SWK_ENT + 23; ck(swk_ficha(&w, 5, &f) == SWK_E_FORMATO, "ficha con un tipo imposible");
        g_rompe = SWK_F_ENT; g_rompe_off = 5 * SWK_ENT + 3; ck(swk_ficha(&w, 5, &f) != SWK_OK || f.bloque < w.bloques, "ficha con un bloque fuera de rango");
        g_rompe = SWK_F_BLQ; g_rompe_off = 0; ck(swk_blq(&w, 0, &b) == SWK_E_FORMATO, "bloque en un archivo que no existe");
        g_rompe = SWK_F_BLQ; g_rompe_off = 15; ck(swk_blq(&w, 0, &b) == SWK_E_FORMATO, "bloque descomprimido enorme");
        g_rompe = SWK_F_RPAG; g_rompe_off = 1; uint32_t ix; ck(swk_busca_ruta(&w, 'C', "Art_00001", &ix) != SWK_OK || ix < w.entradas, "pagina danada: nada fuera de rango");
        g_rompe = -1; ck(swk_entrada(&w, w.entradas, &e) == SWK_E_FORMATO, "entrada fuera de rango");
        swk_cierra(&w);
    }
    for (int i = 0; i < NZ; i++) free(ZI[i].d);
    free(ZI);
    printf("%s test_wiki_528: %d comprobaciones, %d fallos\n", fallos ? "FALLO" : "ok ", n, fallos);
    return fallos ? 1 : 0;
}
