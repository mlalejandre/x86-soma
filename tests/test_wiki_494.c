/* SOMA_494_WIKI_PENDRIVE: prueba del anfitrion de lo que impedia ver una Wikipedia copiada al pendrive:
 *   - las ZIM 6.3 (libzim 9, las de Kiwix recientes) no traen la lista por titulo en la cabecera: zim_abre las rechazaba. Ahora se
 *     abren y la lista sale de X/listing/titleOrdered/v0 o v1 (tests/data/wiki_zim63_494.zim, hecha con libzim 9);
 *   - los "._" de macOS al lado del .zim, los partidos de Kiwix (.zimaa...) y el orden por fecha y tamano (src/apps/wiki_zim.h). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "zim.h"
#include "zstd_dec.h"
#include "wiki_zim.h"

static int n, fallos;
static void ck(int c, const char *q) { n++; if (!c) { fallos++; printf("FALLO: %s\n", q); } }
static uint8_t *Z; static long ZN;
static int lee(void *c, uint64_t off, void *b, uint32_t k) { (void)c; if ((long)(off + k) > ZN) return -1; memcpy(b, Z + off, k); return (int)k; }
/* el blob de una entrada (cluster con o sin zstd), como blob_de de wiki.c */
static uint8_t *blob(struct zim *z, const struct zim_ent *e, uint32_t *bn)
{
    uint64_t off; uint32_t tam; int comp, ext;
    if (zim_cluster(z, e->cluster, &off, &tam, &comp, &ext)) return 0;
    uint8_t *c = Z + off, *d = c; uint32_t dn = tam;
    static uint8_t buf[1 << 20];
    if (comp == 5) { int64_t k = zstd_descomprime(c, tam, buf, sizeof buf); if (k <= 0) return 0; d = buf; dn = (uint32_t)k; }
    uint32_t ini, lar; if (zim_blob(d, dn, ext, e->blob, &ini, &lar)) return 0;
    uint8_t *o = malloc(lar + 1); memcpy(o, d + ini, lar); o[lar] = 0; *bn = lar; return o;
}
int main(void)
{
    /* que archivos valen */
    ck(wz_tipo("wikipedia_es_all_maxi_2025-01.zim", 90ull << 30) == 1, "una ZIM grande");
    ck(wz_tipo("._wikipedia_es_all_maxi_2025-01.zim", 4096) == 0 && wz_tipo("._wikipedia_es_all_maxi_2025-01.zim", 1ull << 30) == 0, "los ._ de macOS no");
    ck(wz_tipo("WIKIPEDIA.ZIM", 1u << 20) == 1 && wz_tipo("a.zim", 1000) == 0 && wz_tipo("a.zip", 1u << 20) == 0, "mayusculas; diminuta o de otro tipo no");
    ck(wz_tipo("wikipedia_es_all_maxi_2025-01.zimaa", 4ull << 30) == 2 && wz_tipo("wikipedia_es_all_maxi_2025-01.zimab", 4ull << 30) == 0, "partida: solo la primera parte");
    ck(wz_fecha("wikipedia_es_all_maxi_2025-01.zim") == 202501 && wz_fecha("wikipedia_es_2023-12_extra.zim") == 202312 && wz_fecha("wikipedia.zim") == 0 && wz_fecha("x_12025-01.zim") == 0, "la fecha del nombre");
    struct wz_cand c[4]; memset(c, 0, sizeof c);
    strcpy(c[0].nombre, "w_2024-06.zim"); c[0].fecha = 202406; c[0].tam = 100;
    strcpy(c[1].nombre, "w_2025-01.zim"); c[1].fecha = 202501; c[1].tam = 5;
    strcpy(c[2].nombre, "w_2025-01b.zim"); c[2].fecha = 202501; c[2].tam = 50;
    strcpy(c[3].nombre, "w.zim"); c[3].fecha = 0; c[3].tam = 1000;
    wz_ordena(c, 4);
    ck(!strcmp(c[0].nombre, "w_2025-01b.zim") && !strcmp(c[1].nombre, "w_2025-01.zim") && !strcmp(c[2].nombre, "w_2024-06.zim") && !strcmp(c[3].nombre, "w.zim"), "la mas nueva primero; a igual fecha, la mas grande");
    char p[64]; ck(wz_parte("/u/w.zimaa", 1, p, sizeof p) && !strcmp(p, "/u/w.zimab") && wz_parte("/u/w.zimaa", 27, p, sizeof p) && !strcmp(p, "/u/w.zimbb"), "nombres de las partes");

    /* una ZIM 6.3 de verdad (libzim 9) */
    FILE *f = fopen("tests/data/wiki_zim63_494.zim", "rb"); ck(f != 0, "la ZIM de prueba");
    if (f) { fseek(f, 0, SEEK_END); ZN = ftell(f); fseek(f, 0, SEEK_SET); Z = malloc((size_t)ZN); if (fread(Z, 1, (size_t)ZN, f) != (size_t)ZN) ZN = 0; fclose(f); }
    static struct zim z;
    ck(zim_abre(&z, lee, 0, (uint64_t)ZN) == ZIM_OK && z.mayor == 6 && z.menor == 3, "se abre (antes: formato no valido)");
    ck(z.sin_titulos && zim_ntitulos(&z) == 0, "sin la lista de la cabecera");
    uint32_t ix; struct zim_ent e; uint8_t *lt = 0; uint32_t ln = 0;
    if (zim_busca_ruta(&z, 'X', "listing/titleOrdered/v0", &ix) != 0) ck(zim_busca_ruta(&z, 'X', "listing/titleOrdered/v1", &ix) == 0, "la lista esta en X/listing/titleOrdered");
    if (zim_entrada(&z, ix, &e) == 0) lt = blob(&z, &e, &ln);
    ck(lt && zim_pon_titulos(&z, lt, ln) == ZIM_OK && zim_ntitulos(&z) >= 2, "la lista por titulo, cargada");
    uint32_t r[8]; int k = zim_busca_titulos(&z, "lince", r, 8);
    ck(k == 1 && zim_entrada(&z, r[0], &e) == 0 && !strcmp(e.ruta, "Lince_iberico"), "buscar \"lince\" encuentra el articulo");
    ck(zim_busca_titulos(&z, "Port", r, 8) == 1, "y la portada");
    { uint8_t mal[8] = { 1, 0, 0, 0, 255, 255, 0, 0 }; struct zim z2 = z; ck(zim_pon_titulos(&z2, mal, 8) != ZIM_OK && zim_pon_titulos(&z2, mal, 6) != ZIM_OK, "una lista que no cuadra se rechaza"); }
    /* SOMA_513_WIKI: la lista leida del archivo a demanda (sin cargarla) y la busqueda por ruta (las redirecciones) */
    {   uint64_t off; uint32_t tam; int comp, ext;
        if (zim_cluster(&z, e.cluster, &off, &tam, &comp, &ext) == 0 && (comp == 1 || comp == 0)) {
            uint32_t ini, lar; struct zim z3 = z; z3.tit = 0; z3.ntit = 0;
            ck(zim_blob(Z + off, tam, ext, e.blob, &ini, &lar) == 0 && zim_pon_titulos_disco(&z3, off + ini, lar) == ZIM_OK && zim_ntitulos(&z3) == lar / 4, "513: la lista, en el archivo");
            ck(zim_busca_titulos(&z3, "lince", r, 8) == 1 && zim_entrada(&z3, r[0], &e) == 0 && !strcmp(e.ruta, "Lince_iberico"), "513: buscar con la lista en el archivo");
            ck(zim_pon_titulos_disco(&z3, (uint64_t)ZN, 8) != ZIM_OK && zim_pon_titulos_disco(&z3, off, 6) != ZIM_OK, "513: fuera del archivo o que no cuadra: no");
        } else ck(1, "513: la lista va comprimida en esta ZIM");
        struct zim z4 = z; z4.tit = 0; z4.ntit = 0; z4.tit_disco = 0;
        ck(zim_ntitulos(&z4) == 0 && zim_busca_titulos(&z4, "lince ib", r, 8) == 1 && zim_entrada(&z4, r[0], &e) == 0 && !strcmp(e.ruta, "Lince_iberico"), "513: sin lista por titulo, se encuentra por la ruta");
        ck(zim_busca_rutas(&z, "lince", r, 8) == 1 && zim_busca_rutas(&z, "", r, 8) == 0 && zim_busca_rutas(&z, "zzzz", r, 8) == 0, "513: buscar por la ruta");
    }
    printf("%s test_wiki_494: %d comprobaciones, %d fallos\n", fallos ? "FALLO" : "ok ", n, fallos);
    free(lt); free(Z);
    return fallos ? 1 : 0;
}
