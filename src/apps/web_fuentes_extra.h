/* SOMA_517_FUENTES: los bytes de las familias de fuentes_lista.h (subconjuntos latinos sin hinting hechos con tools/fuentes_517.py;
 * licencias en docs/FUENTES_517_LICENCIAS.md). Solo lo incluye web_font.c, y no en el navegador aislado (SOMA_WEBSVC): alli no se usan.
 * Las rutas de .incbin son relativas a la raiz del proyecto, desde donde corre make. */
#ifndef SOMA_WEB_FUENTES_EXTRA_H
#define SOMA_WEB_FUENTES_EXTRA_H
#include <stdint.h>
#include "fuentes_lista.h"
#if !defined(SOMA_WEBSVC) || !SOMA_WEBSVC
__asm__(".section .rodata\n"
        ".balign 4\n.globl fx_roboto\n.globl fx_roboto_fin\nfx_roboto:\n.incbin \"src/fonts/extra/roboto.ttf\"\nfx_roboto_fin:\n"
        ".balign 4\n.globl fx_roboto_b\n.globl fx_roboto_b_fin\nfx_roboto_b:\n.incbin \"src/fonts/extra/roboto-b.ttf\"\nfx_roboto_b_fin:\n"
        ".balign 4\n.globl fx_opensans\n.globl fx_opensans_fin\nfx_opensans:\n.incbin \"src/fonts/extra/opensans.ttf\"\nfx_opensans_fin:\n"
        ".balign 4\n.globl fx_opensans_b\n.globl fx_opensans_b_fin\nfx_opensans_b:\n.incbin \"src/fonts/extra/opensans-b.ttf\"\nfx_opensans_b_fin:\n"
        ".balign 4\n.globl fx_firasans\n.globl fx_firasans_fin\nfx_firasans:\n.incbin \"src/fonts/extra/firasans.ttf\"\nfx_firasans_fin:\n"
        ".balign 4\n.globl fx_firasans_b\n.globl fx_firasans_b_fin\nfx_firasans_b:\n.incbin \"src/fonts/extra/firasans-b.ttf\"\nfx_firasans_b_fin:\n"
        ".balign 4\n.globl fx_montserrat\n.globl fx_montserrat_fin\nfx_montserrat:\n.incbin \"src/fonts/extra/montserrat.ttf\"\nfx_montserrat_fin:\n"
        ".balign 4\n.globl fx_montserrat_b\n.globl fx_montserrat_b_fin\nfx_montserrat_b:\n.incbin \"src/fonts/extra/montserrat-b.ttf\"\nfx_montserrat_b_fin:\n"
        ".balign 4\n.globl fx_dmsans\n.globl fx_dmsans_fin\nfx_dmsans:\n.incbin \"src/fonts/extra/dmsans.ttf\"\nfx_dmsans_fin:\n"
        ".balign 4\n.globl fx_dmsans_b\n.globl fx_dmsans_b_fin\nfx_dmsans_b:\n.incbin \"src/fonts/extra/dmsans-b.ttf\"\nfx_dmsans_b_fin:\n"
        ".balign 4\n.globl fx_comicrelief\n.globl fx_comicrelief_fin\nfx_comicrelief:\n.incbin \"src/fonts/extra/comicrelief.ttf\"\nfx_comicrelief_fin:\n"
        ".balign 4\n.globl fx_comicrelief_b\n.globl fx_comicrelief_b_fin\nfx_comicrelief_b:\n.incbin \"src/fonts/extra/comicrelief-b.ttf\"\nfx_comicrelief_b_fin:\n"
        ".balign 4\n.globl fx_anton\n.globl fx_anton_fin\nfx_anton:\n.incbin \"src/fonts/extra/anton.ttf\"\nfx_anton_fin:\n"
        ".balign 4\n.globl fx_archivoblack\n.globl fx_archivoblack_fin\nfx_archivoblack:\n.incbin \"src/fonts/extra/archivoblack.ttf\"\nfx_archivoblack_fin:\n"
        ".balign 4\n.globl fx_dejavuserif\n.globl fx_dejavuserif_fin\nfx_dejavuserif:\n.incbin \"src/fonts/extra/dejavuserif.ttf\"\nfx_dejavuserif_fin:\n"
        ".balign 4\n.globl fx_dejavuserif_b\n.globl fx_dejavuserif_b_fin\nfx_dejavuserif_b:\n.incbin \"src/fonts/extra/dejavuserif-b.ttf\"\nfx_dejavuserif_b_fin:\n"
        ".balign 4\n.globl fx_caladea\n.globl fx_caladea_fin\nfx_caladea:\n.incbin \"src/fonts/extra/caladea.ttf\"\nfx_caladea_fin:\n"
        ".balign 4\n.globl fx_caladea_b\n.globl fx_caladea_b_fin\nfx_caladea_b:\n.incbin \"src/fonts/extra/caladea-b.ttf\"\nfx_caladea_b_fin:\n"
        ".balign 4\n.globl fx_crimson\n.globl fx_crimson_fin\nfx_crimson:\n.incbin \"src/fonts/extra/crimson.ttf\"\nfx_crimson_fin:\n"
        ".balign 4\n.globl fx_crimson_b\n.globl fx_crimson_b_fin\nfx_crimson_b:\n.incbin \"src/fonts/extra/crimson-b.ttf\"\nfx_crimson_b_fin:\n"
        ".balign 4\n.globl fx_gelasio\n.globl fx_gelasio_fin\nfx_gelasio:\n.incbin \"src/fonts/extra/gelasio.ttf\"\nfx_gelasio_fin:\n"
        ".balign 4\n.globl fx_gelasio_b\n.globl fx_gelasio_b_fin\nfx_gelasio_b:\n.incbin \"src/fonts/extra/gelasio-b.ttf\"\nfx_gelasio_b_fin:\n"
        ".balign 4\n.globl fx_cardo\n.globl fx_cardo_fin\nfx_cardo:\n.incbin \"src/fonts/extra/cardo.ttf\"\nfx_cardo_fin:\n"
        ".balign 4\n.globl fx_cardo_b\n.globl fx_cardo_b_fin\nfx_cardo_b:\n.incbin \"src/fonts/extra/cardo-b.ttf\"\nfx_cardo_b_fin:\n"
        ".byte 0\n"
        ".previous\n");
extern const uint8_t fx_roboto[], fx_roboto_fin[],
    fx_roboto_b[], fx_roboto_b_fin[],
    fx_opensans[], fx_opensans_fin[],
    fx_opensans_b[], fx_opensans_b_fin[],
    fx_firasans[], fx_firasans_fin[],
    fx_firasans_b[], fx_firasans_b_fin[],
    fx_montserrat[], fx_montserrat_fin[],
    fx_montserrat_b[], fx_montserrat_b_fin[],
    fx_dmsans[], fx_dmsans_fin[],
    fx_dmsans_b[], fx_dmsans_b_fin[],
    fx_comicrelief[], fx_comicrelief_fin[],
    fx_comicrelief_b[], fx_comicrelief_b_fin[],
    fx_anton[], fx_anton_fin[],
    fx_archivoblack[], fx_archivoblack_fin[],
    fx_dejavuserif[], fx_dejavuserif_fin[],
    fx_dejavuserif_b[], fx_dejavuserif_b_fin[],
    fx_caladea[], fx_caladea_fin[],
    fx_caladea_b[], fx_caladea_b_fin[],
    fx_crimson[], fx_crimson_fin[],
    fx_crimson_b[], fx_crimson_b_fin[],
    fx_gelasio[], fx_gelasio_fin[],
    fx_gelasio_b[], fx_gelasio_b_fin[],
    fx_cardo[], fx_cardo_fin[],
    fx_cardo_b[], fx_cardo_b_fin[];
static const struct { const uint8_t *r, *rf, *b, *bf; } FX_BLOB[FX_NFAM] = {
    { fx_roboto, fx_roboto_fin, fx_roboto_b, fx_roboto_b_fin },
    { fx_opensans, fx_opensans_fin, fx_opensans_b, fx_opensans_b_fin },
    { fx_firasans, fx_firasans_fin, fx_firasans_b, fx_firasans_b_fin },
    { fx_montserrat, fx_montserrat_fin, fx_montserrat_b, fx_montserrat_b_fin },
    { fx_dmsans, fx_dmsans_fin, fx_dmsans_b, fx_dmsans_b_fin },
    { fx_comicrelief, fx_comicrelief_fin, fx_comicrelief_b, fx_comicrelief_b_fin },
    { fx_anton, fx_anton_fin, 0, 0 },
    { fx_archivoblack, fx_archivoblack_fin, 0, 0 },
    { 0, 0, 0, 0 },                                                   /* Liberation Serif: la del navegador */
    { fx_dejavuserif, fx_dejavuserif_fin, fx_dejavuserif_b, fx_dejavuserif_b_fin },
    { fx_caladea, fx_caladea_fin, fx_caladea_b, fx_caladea_b_fin },
    { fx_crimson, fx_crimson_fin, fx_crimson_b, fx_crimson_b_fin },
    { fx_gelasio, fx_gelasio_fin, fx_gelasio_b, fx_gelasio_b_fin },
    { fx_cardo, fx_cardo_fin, fx_cardo_b, fx_cardo_b_fin },
};
#define FX_HAY_DATOS 1
#else
#define FX_HAY_DATOS 0
#endif
#endif
