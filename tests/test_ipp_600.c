/* SOMA_600_IMPRESION: IPP/2.0 (ipp.c) y PWG Raster (pwg.c) en el anfitrion. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "ipp.h"
#include "pwg.h"

static int n, fallos;
#define CK(c, ...) do { ++n; if (!(c)) { ++fallos; printf("FALLO: " __VA_ARGS__); printf("\n"); } } while (0)

/* respuesta de una impresora, hecha con el mismo escritor */
static int respuesta(uint8_t *b, uint32_t cap, int pdf)
{
    struct ipp_w w; ipp_w_ini(&w, b, cap, 0x0000, 7);
    ipp_w_grupo(&w, IPP_TAG_OPERATION);
    ipp_w_str(&w, IPP_V_CHARSET, "attributes-charset", "utf-8");
    ipp_w_grupo(&w, IPP_TAG_PRINTER);
    ipp_w_str(&w, IPP_V_TEXT, "printer-make-and-model", "HP LaserJet Falsa M404");
    ipp_w_int(&w, IPP_V_ENUM, "printer-state", 3);
    ipp_w_str(&w, IPP_V_MIME, "document-format-supported", "application/octet-stream");
    ipp_w_str(&w, IPP_V_MIME, "", "image/pwg-raster");
    if (pdf) ipp_w_str(&w, IPP_V_MIME, "", "application/pdf");
    uint8_t r1[9] = { 0, 0, 1, 44, 0, 0, 1, 44, 3 }, r2[9] = { 0, 0, 2, 88, 0, 0, 2, 88, 3 };
    ipp_w_attr(&w, IPP_V_RESOLUTION, "pwg-raster-document-resolution-supported", r1, 9);
    ipp_w_attr(&w, IPP_V_RESOLUTION, "", r2, 9);
    ipp_w_str(&w, IPP_V_KEYWORD, "pwg-raster-document-type-supported", "sgray_8");
    ipp_w_str(&w, IPP_V_KEYWORD, "", "srgb_8");
    uint8_t f = 0; ipp_w_attr(&w, IPP_V_BOOLEAN, "color-supported", &f, 1);
    ipp_w_str(&w, IPP_V_KEYWORD, "sides-supported", "one-sided");
    ipp_w_str(&w, IPP_V_KEYWORD, "", "two-sided-long-edge");
    ipp_w_str(&w, IPP_V_KEYWORD, "media-default", "iso_a4_210x297mm");
    ipp_w_str(&w, IPP_V_KEYWORD, "printer-state-reasons", "none");
    return ipp_w_fin(&w);
}
/* lector de PWG minimo: devuelve los pixeles de la pagina p (gris) */
static uint8_t *lee_pwg(const uint8_t *b, uint32_t len, int pag, uint32_t *w, uint32_t *h, uint32_t *bpp)
{
    if (len < 4 || memcmp(b, "RaS2", 4)) return 0;
    uint32_t p = 4;
    for (int k = 0; p + 1796 <= len; k++) {
        const uint8_t *hd = b + p; p += 1796;
#define BE(o) (((uint32_t)hd[o] << 24) | ((uint32_t)hd[o + 1] << 16) | ((uint32_t)hd[o + 2] << 8) | hd[o + 3])
        uint32_t W = BE(372), H = BE(376), B = BE(388) / 8, bpl = BE(392);
        if (bpl != W * B) return 0;
        uint8_t *px = malloc((size_t)W * H * B);
        for (uint32_t y = 0; y < H;) {
            uint32_t rep = b[p++] + 1u, x = 0; uint8_t *l = px + (size_t)y * bpl;
            while (x < W) {
                uint8_t c = b[p++];
                if (c < 128) { for (uint32_t i = 0; i <= c; i++) memcpy(l + (x + i) * B, b + p, B); x += c + 1u; p += B; }
                else { uint32_t m = 257u - c; memcpy(l + x * B, b + p, m * B); x += m; p += m * B; }
            }
            for (uint32_t r = 1; r < rep; r++) memcpy(px + (size_t)(y + r) * bpl, l, bpl);
            y += rep;
        }
        if (k == pag) { *w = W; *h = H; *bpp = B; return px; }
        free(px);
    }
    return 0;
}
static void *crece(void *v, uint32_t n0, uint32_t n1) { (void)n0; return realloc(v, n1); }

int main(void)
{
    static uint8_t b[4096], r[4096];
    /* peticiones */
    int k = ipp_pide_atributos(b, sizeof b, "ipp://192.168.1.30:631/ipp/print", 1);
    CK(k > 20 && b[0] == 2 && b[1] == 0 && b[2] == 0 && b[3] == 0x0B && b[8] == IPP_TAG_OPERATION && b[k - 1] == IPP_TAG_END, "Get-Printer-Attributes (%d)", k);
    CK(memmem(b, (size_t)k, "attributes-charset", 18) && memmem(b, (size_t)k, "utf-8", 5) && memmem(b, (size_t)k, "ipp://192.168.1.30:631/ipp/print", 32)
       && memmem(b, (size_t)k, "document-format-supported", 25), "con charset, uri y atributos pedidos");
    { const uint8_t *c = memmem(b, (size_t)k, "attributes-charset", 18); CK(c && c[-3] == IPP_V_CHARSET && c[-2] == 0 && c[-1] == 18, "el charset es el primer atributo"); }
    struct ipp_trabajo t = { "ipp://x/ipp/print", "soma", "Carta", "application/pdf", 3, 0, "two-sided-long-edge", 0 };
    k = ipp_pide_imprimir(b, sizeof b, &t, 2);
    CK(k > 0 && b[3] == 0x02 && memmem(b, (size_t)k, "document-format", 15) && memmem(b, (size_t)k, "application/pdf", 15), "Print-Job");
    { const uint8_t *c = memmem(b, (size_t)k, "copies", 6); CK(c && c[-3] == IPP_V_INTEGER && c[6] == 0 && c[7] == 4 && c[11] == 3, "copias = 3"); }
    CK(memchr(b, IPP_TAG_JOB, (size_t)k) && memmem(b, (size_t)k, "two-sided-long-edge", 19) && !memmem(b, (size_t)k, "print-color-mode", 16), "doble cara; sin color si no se pide");
    CK(ipp_pide_imprimir(b, 20, &t, 2) == -1, "sin sitio: -1");
    /* respuesta */
    struct ipp_resp rr;
    k = respuesta(r, sizeof r, 0);
    CK(ipp_lee(r, (uint32_t)k, &rr) == 0 && rr.ok && rr.estado == 0 && rr.req_id == 7, "se lee la respuesta");
    CK(!strcmp(rr.modelo, "HP LaserJet Falsa M404") && rr.estado_impresora == 3, "modelo y estado: [%s] %d", rr.modelo, rr.estado_impresora);
    CK(rr.nformatos == 2 && ipp_admite(&rr, "image/pwg-raster") && !ipp_admite(&rr, "application/pdf"), "formatos (%d)", rr.nformatos);
    CK(rr.nres == 2 && rr.res_x[0] == 300 && rr.res_x[1] == 600 && rr.raster_sgray8 && rr.raster_srgb8, "resoluciones y tipos");
    CK(rr.color == 0 && rr.doble_cara && !strcmp(rr.papel, "iso_a4_210x297mm") && rr.razones[0] == 0, "color, doble cara, papel; 'none' no es razon");
    k = respuesta(r, sizeof r, 1); ipp_lee(r, (uint32_t)k, &rr); CK(ipp_admite(&rr, "application/pdf"), "con PDF");
    for (int cut = 0; cut < k - 1; cut += 3) { struct ipp_resp x; if (ipp_lee(r, (uint32_t)cut, &x) == 0) { CK(0, "un mensaje cortado en %d no vale", cut); break; } }
    r[k - 1] = 0x77; CK(ipp_lee(r, (uint32_t)k, &rr) != 0, "sin etiqueta de fin: roto");
    for (int i = 0; i < 2000; i++) { for (int j = 0; j < 64; j++) r[j] = (uint8_t)rand(); struct ipp_resp x; (void)ipp_lee(r, 64, &x); }
    CK(1, "basura al azar no rompe nada");
    CK(!strcmp(ipp_estado_texto(0x040A), "documento no admitido (formato)") && !strcmp(ipp_estado_trabajo_texto(9), "terminado"), "textos");
    /* PWG Raster: una pagina con texto (pixeles sueltos), bloques y lineas repetidas */
    uint32_t W = 523, H = 300; uint32_t *px = malloc(W * H * 4);
    for (uint32_t y = 0; y < H; y++) for (uint32_t x = 0; x < W; x++) {
        uint32_t c = 0xFFFFFFFFu;
        if (y > 50 && y < 60) c = 0xFF000000u;                                        /* banda negra */
        if (y > 100 && y < 140 && ((x * 7 + y * 3) % 11 == 0)) c = 0xFF336699u;        /* "texto": pixeles sueltos */
        if (y == 200) c = (x & 1) ? 0xFFFF0000u : 0xFF00FF00u;                         /* alterno: todo literales */
        px[y * W + x] = c;
    }
    struct pwg w; pwg_empieza(&w, 0, 0, crece);
    CK(pwg_pagina(&w, px, W, H, 300, PWG_SRGB8, 2, "iso_a4_210x297mm") == 0, "pagina 1 en color");
    CK(pwg_pagina(&w, px, W, H, 300, PWG_SGRAY8, 2, "iso_a4_210x297mm") == 0, "pagina 2 en gris");
    CK(w.n < W * H * 3 / 4, "comprime: %u bytes de %u", w.n, W * H * 3);
    uint32_t w2, h2, bpp; uint8_t *d = lee_pwg(w.b, w.n, 0, &w2, &h2, &bpp);
    int ok = d && w2 == W && h2 == H && bpp == 3;
    for (uint32_t i = 0; ok && i < W * H; i++) if (d[i * 3] != (uint8_t)(px[i] >> 16) || d[i * 3 + 1] != (uint8_t)(px[i] >> 8) || d[i * 3 + 2] != (uint8_t)px[i]) { ok = 0; printf("  pixel %u distinto\n", i); }
    CK(ok, "se descomprime igual (color)"); free(d);
    d = lee_pwg(w.b, w.n, 1, &w2, &h2, &bpp);
    ok = d && bpp == 1 && d[55 * W] == 0 && d[0] == 255 && d[200 * W] == (uint8_t)((0 * 77 + 255 * 150 + 0 * 29) >> 8);
    CK(ok, "y en gris"); free(d);
    { const uint8_t *hd = w.b + 4;
      CK(!memcmp(hd, "PwgRaster", 9) && !memcmp(hd + 1732, "iso_a4_210x297mm", 16) && hd[279] == 44 && hd[455] == 2 && hd[403] == PWG_SRGB8, "cabecera"); }
    free(w.b); free(px);
    printf("test_ipp_600: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
