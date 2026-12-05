/* SOMA_438_WIKIPEDIA: pruebas de la Wikipedia sin conexion: descompresor zstd (con dos tramas hechas con zstd de verdad, niveles 3 y
 * 19), lectura de ZIM (una ZIM construida aqui: espacio de nombres nuevo, redirecciones, imagenes, metadatos), el paso de HTML a
 * Markdown y el listado de Kiwix. Y datos rotos o al azar con ASan. (Ademas, a mano: 62 tramas de zstd de los niveles 1 a 22
 * coinciden byte a byte y 12 400 tramas estropeadas no se salen.) */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "zstd_dec.h"
#include "zim.h"
#include "wiki_md.h"
static int f, n;
#define CK(c, m) do { n++; if (!(c)) { f++; printf("FALLO: %s\n", m); } } while (0)
static const uint8_t ZV3[429] = {40,181,47,253,100,162,62,253,12,0,150,156,64,29,176,39,203,1,76,26,134,9,4,90,20,205,161,107,133,72,116,0,42,75,41,83,74,41,9,118,77,50,12,70,0,52,0,51,0,51,51,51,51,255,255,255,191,109,219,182,221,182,109,219,146,36,73,146,219,182,109,155,136,136,136,136,20,205,93,78,10,0,18,28,60,56,52,48,36,40,48,80,72,56,48,40,32,28,14,24,22,28,16,28,10,20,16,18,20,12,134,4,133,40,4,16,48,128,64,85,69,68,68,68,68,52,51,51,51,51,243,255,255,255,219,182,109,219,109,219,182,45,73,146,36,185,109,219,182,137,136,136,136,72,68,68,68,68,132,84,85,85,85,85,17,17,17,17,17,205,4,85,85,85,85,68,68,68,68,68,51,51,51,51,51,255,255,255,191,109,219,182,221,182,109,219,146,36,73,146,219,182,109,155,136,136,136,136,72,44,22,139,197,98,177,88,44,86,85,85,85,1,85,85,85,85,85,68,68,68,68,68,51,51,51,51,51,255,255,255,191,109,219,182,221,182,109,219,146,36,73,146,219,182,109,155,136,136,136,136,72,48,24,12,6,131,193,96,48,88,21,129,144,168,33,240,238,255,25,193,103,84,171,1,18,72,16,248,255,31,65,0,130,127,247,249,95,255,253,220,247,190,239,222,246,215,126,254,73,42,228,35,31,249,136,207,122,223,243,191,223,219,95,254,249,173,191,237,221,183,245,31,249,200,71,62,228,227,238,183,254,247,126,247,179,191,222,243,175,126,251,185,117,118,254,76,215,43,29,86,57,172,110,88,213,176,154,97,21,195,234,133,213,22,86,87,88,105,10,3,0,1,18,8,0,0,0,0,0,0,0,0,116,147,148,36,69,36,5,73,61,82,142,84,35,197,72,77,139,180,162,158,55,243,230,188,153,111,74,121,229,10,144,86,1,93,47,31,50};
static const uint8_t ZV19[394] = {40,181,47,253,100,162,62,229,11,0,230,29,59,28,160,169,208,24,15,255,255,135,114,170,151,237,200,22,74,217,8,153,223,123,75,41,83,34,203,234,159,48,72,0,59,0,40,0,133,140,179,90,26,43,100,156,213,210,84,153,60,190,237,250,157,158,139,196,225,105,150,171,228,88,200,56,171,37,42,100,156,213,82,2,96,1,34,98,241,160,88,96,56,72,44,44,28,18,6,11,4,69,195,34,97,81,144,48,80,72,40,20,10,137,73,4,8,12,16,4,103,181,52,87,200,56,171,165,177,66,198,89,45,77,21,50,206,106,105,46,100,156,213,210,88,200,56,171,165,161,66,198,89,237,208,12,21,50,206,106,105,74,33,227,172,150,134,20,50,206,106,105,70,33,227,172,150,230,2,170,170,170,170,170,170,170,170,170,170,170,170,170,170,170,170,170,170,170,170,206,88,200,56,171,165,41,133,140,179,90,26,82,200,56,171,165,25,133,140,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,170,170,170,170,26,129,144,168,17,144,159,253,239,209,55,42,203,1,18,72,16,248,255,63,65,227,15,126,251,127,255,254,127,255,254,255,254,254,255,254,253,255,254,254,255,254,253,255,253,253,255,253,251,255,251,251,255,251,247,255,251,251,27,15,160,242,232,235,145,255,115,255,206,237,31,247,62,215,223,220,253,113,223,231,252,155,219,159,66,98,148,165,48,5,66,250,84,64,155,12,104,147,4,109,18,161,77,2,186,127,22,111,38,127,102,31,46,31,46,63,92,62,92,62,92,62,92,62,92,18,33,89,84,197,63,215,172,89,115,101,35,204,21,128,170,2,93,47,31,50};

/* ---- una ZIM en memoria (clusters sin comprimir) */
static uint8_t Z[1 << 16]; static uint32_t ZN;
static int lee(void *c, uint64_t off, void *b, uint32_t k) { (void)c; if (off + k > ZN) return -1; memcpy(b, Z + off, k); return (int)k; }
static void w16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void w32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }
static void w64(uint8_t *p, uint64_t v) { for (int i = 0; i < 8; i++) p[i] = (uint8_t)(v >> (8 * i)); }
struct ent { char ns; const char *ruta, *tit; int mime, redir_a; const char *datos; };
static void hazzim(void)
{
    static const struct ent E[] = {              /* ya ordenadas por (ns, ruta) */
        { 'C', "Albert_Einstein", "Albert Einstein", 0, -1, "<html><body><h1>Albert Einstein</h1><p>F\xC3\xADsico alem\xC3\xA1n.</p></body></html>" },
        { 'C', "Einstein", "Einstein", -1, 0, 0 },
        { 'C', "Espa\xC3\xB1" "a", "Espa\xC3\xB1" "a", 0, -1, "<html><body><p>Pa\xC3\xADs de Europa. <img src=\"_res_/b.png\" alt=\"Bandera\"></p></body></html>" },
        { 'C', "Madrid", "Madrid", 0, -1, "<html><head><title>Madrid</title></head><body><p><b>Madrid</b> es la capital de <a href=\"Espa%C3%B1a\">Espa\xC3\xB1" "a</a>.</p></body></html>" },
        { 'C', "_res_/b.png", "", 1, -1, "\x89PNG" },
        { 'C', "\xC3\x81vila", "\xC3\x81vila", 0, -1, "<p>\xC3\x81vila.</p>" },
        { 'M', "Title", "", 2, -1, "Wikipedia de prueba" } };
    int ne = (int)(sizeof E / sizeof E[0]);
    static const char *const MIME[3] = { "text/html", "image/png", "text/plain" };
    uint32_t o = 80;
    uint32_t pmime = o; for (int i = 0; i < 3; i++) { uint32_t l = (uint32_t)strlen(MIME[i]) + 1; memcpy(Z + o, MIME[i], l); o += l; }
    Z[o++] = 0;
    uint32_t purl = o; o += 8u * (uint32_t)ne;
    uint32_t ptit = o; o += 4u * (uint32_t)ne;
    uint32_t pdir[16];
    int blob = 0; int bl[16];
    for (int i = 0; i < ne; i++) {
        pdir[i] = o;
        if (E[i].redir_a >= 0) { w16(Z + o, 0xFFFF); Z[o + 2] = 0; Z[o + 3] = (uint8_t)E[i].ns; w32(Z + o + 4, 0); w32(Z + o + 8, (uint32_t)E[i].redir_a); o += 12; bl[i] = -1; }
        else { w16(Z + o, (uint32_t)E[i].mime); Z[o + 2] = 0; Z[o + 3] = (uint8_t)E[i].ns; w32(Z + o + 4, 0); w32(Z + o + 8, 0); w32(Z + o + 12, (uint32_t)blob); bl[i] = blob++; o += 16; }
        uint32_t l = (uint32_t)strlen(E[i].ruta) + 1; memcpy(Z + o, E[i].ruta, l); o += l;
        l = (uint32_t)strlen(E[i].tit) + 1; memcpy(Z + o, E[i].tit, l); o += l;
        w64(Z + purl + 8u * (uint32_t)i, pdir[i]);
    }
    /* titulos: (ns, titulo o ruta) ordenados */
    int ord[16]; for (int i = 0; i < ne; i++) ord[i] = i;
    for (int i = 0; i < ne; i++) for (int j = i + 1; j < ne; j++) {
        const char *a = E[ord[i]].tit[0] ? E[ord[i]].tit : E[ord[i]].ruta, *b = E[ord[j]].tit[0] ? E[ord[j]].tit : E[ord[j]].ruta;
        int c = E[ord[i]].ns != E[ord[j]].ns ? E[ord[i]].ns - E[ord[j]].ns : strcmp(a, b);
        if (c > 0) { int t = ord[i]; ord[i] = ord[j]; ord[j] = t; }
    }
    for (int i = 0; i < ne; i++) w32(Z + ptit + 4u * (uint32_t)i, (uint32_t)ord[i]);
    uint32_t pclu = o; o += 8;
    uint32_t c0 = o; Z[o++] = 1;                                      /* cluster 0 sin comprimir */
    uint32_t base = o, off = 4u * (uint32_t)(blob + 1); o += off;
    for (int i = 0; i < ne; i++) if (bl[i] >= 0) { w32(Z + base + 4u * (uint32_t)bl[i], off); uint32_t l = (uint32_t)strlen(E[i].datos); memcpy(Z + base + off, E[i].datos, l); off += l; }
    w32(Z + base + 4u * (uint32_t)blob, off); o = base + off;
    w64(Z + pclu, c0);
    uint32_t pchk = o; o += 16;
    memcpy(Z, "\x5A\x49\x4D\x04", 4); w16(Z + 4, 6); w16(Z + 6, 1);
    w32(Z + 24, (uint32_t)ne); w32(Z + 28, 1); w64(Z + 32, purl); w64(Z + 40, ptit); w64(Z + 48, pclu); w64(Z + 56, pmime); w32(Z + 64, 3); w32(Z + 68, 0xFFFFFFFF); w64(Z + 72, pchk);
    ZN = o;
}
static int blob_txt(struct zim *z, const struct zim_ent *e, char *o, uint32_t cap)
{
    uint64_t off; uint32_t tam; int comp, ext;
    if (zim_cluster(z, e->cluster, &off, &tam, &comp, &ext) || comp != 1) return -1;
    uint32_t a, l; if (zim_blob(Z + off, tam, ext, e->blob, &a, &l) || l + 1 > cap) return -1;
    memcpy(o, Z + off + a, l); o[l] = 0; return 0;
}

int main(void)
{
    {   /* SOMA_513_WIKI: los enlaces a otros articulos se quedan (clicables en la ventana); los de la pagina y los externos, no */
        static const char H[] = "<p>Ver <a href=\"./Madrid_(ciudad)\" title=\"x\">Madrid</a>, <a href=\"#cite_note-1\">nota</a> y <a href=\"https://x.org/\">fuera</a> [corchetes].</p>";
        static char o[2048]; char im[4][WMD_IMG_RUTA]; int ni = 0; char t[64];
        wmd_convierte(H, sizeof H - 1, o, sizeof o, im, &ni, 4, t, sizeof t);
        CK(strstr(o, "[Madrid](wiki:./Madrid_%28ciudad%29)") != 0, "513: enlace interno con ( ) en %XX");
        CK(!strstr(o, "cite_note") && !strstr(o, "x.org") && strstr(o, "nota") && strstr(o, "fuera"), "513: los de la pagina y los externos quedan como texto");
        CK(strstr(o, "\\[corchetes\\]") != 0, "513: los corchetes del texto, escapados");
    }

    /* --- zstd */
    static char raw[20000]; uint32_t rn = 0;
    for (int i = 0; i < 400; i++) rn += (uint32_t)snprintf(raw + rn, sizeof raw - rn, "SOMA %d lee la Wikipedia sin conexi\xC3\xB3n. ", i);
    static uint8_t out[1 << 16];
    CK(zstd_descomprime(ZV3, sizeof ZV3, out, sizeof out) == (int64_t)rn && !memcmp(out, raw, rn), "zstd nivel 3");
    CK(zstd_descomprime(ZV19, sizeof ZV19, out, sizeof out) == (int64_t)rn && !memcmp(out, raw, rn), "zstd nivel 19 (Huffman y FSE)");
    CK(zstd_descomprime(ZV19, sizeof ZV19, out, 100) == ZSTD_E_SITIO || zstd_descomprime(ZV19, sizeof ZV19, out, 100) == ZSTD_E_DATOS, "zstd sin sitio");
    CK(zstd_descomprime((const uint8_t *)"hola", 4, out, sizeof out) == ZSTD_E_DATOS, "zstd: no es zstd");
    srand(369);
    for (int it = 0; it < 4000; it++) {
        static uint8_t c[512]; uint32_t cn = it & 1 ? sizeof ZV3 : sizeof ZV19; memcpy(c, it & 1 ? ZV3 : ZV19, cn);
        for (int j = 0; j < 1 + it % 6; j++) c[rand() % cn] ^= (uint8_t)(1 << (rand() % 8));
        (void)zstd_descomprime(c, (uint32_t)(rand() % (cn + 1)), out, 1 + (uint32_t)(rand() % sizeof out));
    }
    CK(1, "zstd: 4000 tramas estropeadas sin salirse");
    /* --- ZIM */
    hazzim();
    struct zim z; CK(zim_abre(&z, lee, 0, ZN) == ZIM_OK && z.nuevo && z.entradas == 7 && z.nmime == 3, "zim: abre");
    uint32_t ix[8]; struct zim_ent e; char t[512];
    int k = zim_busca_titulos(&z, "madr", ix, 8);
    CK(k == 1 && zim_entrada(&z, ix[0], &e) == 0 && !strcmp(e.titulo, "Madrid"), "zim: busca madr");
    k = zim_busca_titulos(&z, "avila", ix, 8);
    CK(k == 1 && zim_entrada(&z, ix[0], &e) == 0 && !strcmp(e.titulo, "\xC3\x81vila"), "zim: avila encuentra Avila con tilde");
    k = zim_busca_titulos(&z, "einstein", ix, 8);
    CK(k == 1 && zim_resuelve(&z, ix[0], &e, 0) == 0 && !strcmp(e.titulo, "Albert Einstein"), "zim: redireccion Einstein");
    CK(zim_busca_titulos(&z, "zzz", ix, 8) == 0, "zim: nada");
    CK(zim_busca_titulos(&z, "madr", ix, 8) == 1 && zim_entrada(&z, ix[0], &e) == 0 && blob_txt(&z, &e, t, sizeof t) == 0 && strstr(t, "capital"), "zim: blob del articulo");
    char ns, ruta[200]; uint32_t ii;
    CK(zim_enlace(&z, e.ns, e.ruta, "Espa%C3%B1a#Historia", &ns, ruta, sizeof ruta) == 0 && ns == 'C' && !strcmp(ruta, "Espa\xC3\xB1" "a"), "zim: enlace con %XX y fragmento");
    CK(zim_enlace(&z, 'C', "Espa\xC3\xB1" "a", "_res_/b.png", &ns, ruta, sizeof ruta) == 0 && zim_busca_ruta(&z, ns, ruta, &ii) == 0 && zim_entrada(&z, ii, &e) == 0 && !strcmp(zim_mime(&z, e.mime), "image/png"), "zim: imagen del articulo");
    CK(zim_enlace(&z, 'C', "Madrid", "https://es.wikipedia.org/", &ns, ruta, sizeof ruta) != 0, "zim: enlace de fuera");
    CK(zim_busca_ruta(&z, 'M', "Title", &ii) == 0 && zim_entrada(&z, ii, &e) == 0 && blob_txt(&z, &e, t, sizeof t) == 0 && !strcmp(t, "Wikipedia de prueba"), "zim: metadatos");
    CK(z.principal == 3 && zim_entrada(&z, z.principal, &e) == 0 && !strcmp(e.ruta, "Madrid"), "zim: pagina principal");
    /* ZIM rotas: nunca se sale */
    static uint8_t copia[1 << 16]; memcpy(copia, Z, ZN);
    for (int it = 0; it < 3000; it++) {
        memcpy(Z, copia, ZN);
        for (int j = 0; j < 1 + it % 5; j++) Z[rand() % ZN] = (uint8_t)rand();
        struct zim zz; if (zim_abre(&zz, lee, 0, ZN) != ZIM_OK) continue;
        (void)zim_busca_titulos(&zz, it & 1 ? "a" : "madrid", ix, 8);
        for (uint32_t q = 0; q < 10; q++) { struct zim_ent ee; if (zim_resuelve(&zz, q, &ee, 0) == 0) { uint64_t of; uint32_t ta; int co, ex; if (zim_cluster(&zz, ee.cluster, &of, &ta, &co, &ex) == 0 && of + ta <= ZN) { uint32_t a, l; (void)zim_blob(Z + of, ta, ex, ee.blob, &a, &l); } } }
    }
    memcpy(Z, copia, ZN);
    CK(1, "zim: 3000 ZIM estropeadas sin salirse");
    /* --- HTML -> Markdown */
    static char md[4000], img[4][WMD_IMG_RUTA], tit[64]; int ni;
    const char *h = "<html><head><title>Madrid</title><style>x{}</style></head><body><h1>Madrid</h1><p><b>Madrid</b> es la capital &amp; m\xC3\xA1s.<sup class=\"reference\">[1]</sup></p>"
                    "<figure><img src=\"_res_/m.webp\" alt=\"Puerta\"><figcaption>La Puerta</figcaption></figure><h2>Historia<span class=\"mw-editsection\">[editar]</span></h2>"
                    "<ul><li>Prado</li><li>Retiro</li></ul><img src=\"flag.png\" width=\"20\"><script>x()</script><table class=\"navbox\"><tr><td>nav</td></tr></table></body></html>";
    uint32_t mn = wmd_convierte(h, (uint32_t)strlen(h), md, sizeof md, img, &ni, 4, tit, sizeof tit);
    CK(mn > 0 && !strcmp(tit, "Madrid"), "md: titulo");
    CK(strstr(md, "# Madrid") && strstr(md, "**Madrid** es la capital & m\xC3\xA1s.") && !strstr(md, "[1]"), "md: parrafo, negrita, entidades y sin notas");
    CK(ni == 1 && !strcmp(img[0], "_res_/m.webp") && strstr(md, "![Puerta](zimg:0)") && strstr(md, "*La Puerta*"), "md: imagen y pie");
    CK(strstr(md, "## Historia") && !strstr(md, "editar") && strstr(md, "- Prado\n- Retiro") && !strstr(md, "nav") && !strstr(md, "x()"), "md: titulos, listas y lo que no se lee");
    for (int it = 0; it < 20000; it++) {
        static char b[2000]; int bn = rand() % 2000; for (int i = 0; i < bn; i++) b[i] = "<>&;#x/= \"'abcdefgimpsrc-!"[rand() % 26];
        (void)wmd_convierte(b, (uint32_t)bn, md, 1 + (uint32_t)(rand() % sizeof md), img, &ni, rand() % 5, tit, 1 + (uint32_t)(rand() % sizeof tit));
    }
    CK(1, "md: 20000 HTML al azar sin salirse");
    /* --- listado de Kiwix */
    const char *kw = "<a href=\"wikipedia_es_all_maxi_2024-01.zim\">x</a> 11-Jan-2024 10:02  38G\n<a href=\"wikipedia_es_all_maxi_2024-05.zim\">x</a> 21-May-2024 10:02  39G\n"
                     "<a href=\"wikipedia_es_all_mini_2024-06.zim\">x</a> 21-Jun-2024 10:02  1.9G\n<a href=\"wikipedia_es_all_mini_2024-06.zim.torrent\">t</a>\n<a href=\"wikipedia_en_all_maxi_2024-07.zim\">e</a>\n";
    struct wmd_var v[3]; int nv = wmd_kiwix(kw, (uint32_t)strlen(kw), v, 3);
    CK(nv == 2 && !strcmp(v[0].nombre, "wikipedia_es_all_mini_2024-06.zim") && !strcmp(v[0].tam, "1.9G") && !v[1].nombre[0] && !strcmp(v[2].fecha, "2024-05") && !strcmp(v[2].tam, "39G"), "kiwix: la ultima de cada variante");
    printf("test_wiki_438: %d comprobaciones, %d fallos\n", n, f);
    return f ? 1 : 0;
}
