/* SOMA_739_RAPIDO: las imagenes de las consolas (third_party/retroarch_assets: el tema Systematic de libretro retroarch-assets,
 * CC BY 4.0), incrustadas con .incbin (la ruta es relativa a la raiz del proyecto, desde donde corre make). PNG de 192 x 192; se
 * decodifican en imgdec (ring 3) la primera vez que se ven. */
#include "jt_consolas_img.h"
__asm__(".section .rodata\n"
        ".balign 4\n.globl ci_md_ini\n.globl ci_md_fin\nci_md_ini:\n.incbin \"third_party/retroarch_assets/consolas/md.png\"\nci_md_fin:\n"
        ".balign 4\n.globl ci_sms_ini\n.globl ci_sms_fin\nci_sms_ini:\n.incbin \"third_party/retroarch_assets/consolas/sms.png\"\nci_sms_fin:\n"
        ".balign 4\n.globl ci_gg_ini\n.globl ci_gg_fin\nci_gg_ini:\n.incbin \"third_party/retroarch_assets/consolas/gg.png\"\nci_gg_fin:\n"
        ".balign 4\n.globl ci_nes_ini\n.globl ci_nes_fin\nci_nes_ini:\n.incbin \"third_party/retroarch_assets/consolas/nes.png\"\nci_nes_fin:\n"
        ".balign 4\n.globl ci_snes_ini\n.globl ci_snes_fin\nci_snes_ini:\n.incbin \"third_party/retroarch_assets/consolas/snes.png\"\nci_snes_fin:\n"
        ".balign 4\n.globl ci_a26_ini\n.globl ci_a26_fin\nci_a26_ini:\n.incbin \"third_party/retroarch_assets/consolas/a26.png\"\nci_a26_fin:\n"
        ".balign 4\n.globl ci_ng_ini\n.globl ci_ng_fin\nci_ng_ini:\n.incbin \"third_party/retroarch_assets/consolas/ng.png\"\nci_ng_fin:\n"
        ".balign 4\n.globl ci_sg_ini\n.globl ci_sg_fin\nci_sg_ini:\n.incbin \"third_party/retroarch_assets/consolas/sg.png\"\nci_sg_fin:\n"
        ".balign 4\n.globl ci_cv_ini\n.globl ci_cv_fin\nci_cv_ini:\n.incbin \"third_party/retroarch_assets/consolas/cv.png\"\nci_cv_fin:\n"
        ".balign 4\n.globl ci_msx_ini\n.globl ci_msx_fin\nci_msx_ini:\n.incbin \"third_party/retroarch_assets/consolas/msx.png\"\nci_msx_fin:\n"
        ".balign 4\n.globl ci_pce_ini\n.globl ci_pce_fin\nci_pce_ini:\n.incbin \"third_party/retroarch_assets/consolas/pce.png\"\nci_pce_fin:\n"
        ".balign 4\n.globl ci_gb_ini\n.globl ci_gb_fin\nci_gb_ini:\n.incbin \"third_party/retroarch_assets/consolas/gb.png\"\nci_gb_fin:\n"
        ".balign 4\n.globl ci_gbc_ini\n.globl ci_gbc_fin\nci_gbc_ini:\n.incbin \"third_party/retroarch_assets/consolas/gbc.png\"\nci_gbc_fin:\n"
        ".balign 4\n.globl ci_a78_ini\n.globl ci_a78_fin\nci_a78_ini:\n.incbin \"third_party/retroarch_assets/consolas/a78.png\"\nci_a78_fin:\n"
        ".balign 4\n.globl ci_ws_ini\n.globl ci_ws_fin\nci_ws_ini:\n.incbin \"third_party/retroarch_assets/consolas/ws.png\"\nci_ws_fin:\n"
        ".balign 4\n.globl ci_wsc_ini\n.globl ci_wsc_fin\nci_wsc_ini:\n.incbin \"third_party/retroarch_assets/consolas/wsc.png\"\nci_wsc_fin:\n"
        ".balign 4\n.globl ci_gba_ini\n.globl ci_gba_fin\nci_gba_ini:\n.incbin \"third_party/retroarch_assets/consolas/gba.png\"\nci_gba_fin:\n"
        ".balign 4\n.globl ci_s32x_ini\n.globl ci_s32x_fin\nci_s32x_ini:\n.incbin \"third_party/retroarch_assets/consolas/32x.png\"\nci_s32x_fin:\n"
        ".balign 4\n.globl ci_lynx_ini\n.globl ci_lynx_fin\nci_lynx_ini:\n.incbin \"third_party/retroarch_assets/consolas/lynx.png\"\nci_lynx_fin:\n"
        ".balign 4\n.globl ci_ngp_ini\n.globl ci_ngp_fin\nci_ngp_ini:\n.incbin \"third_party/retroarch_assets/consolas/ngp.png\"\nci_ngp_fin:\n"
        ".balign 4\n.globl ci_ngpc_ini\n.globl ci_ngpc_fin\nci_ngpc_ini:\n.incbin \"third_party/retroarch_assets/consolas/ngpc.png\"\nci_ngpc_fin:\n"
        ".balign 4\n.globl ci_ngcd_ini\n.globl ci_ngcd_fin\nci_ngcd_ini:\n.incbin \"third_party/retroarch_assets/consolas/ngcd.png\"\nci_ngcd_fin:\n"
        ".balign 4\n.globl ci_mcd_ini\n.globl ci_mcd_fin\nci_mcd_ini:\n.incbin \"third_party/retroarch_assets/consolas/mcd.png\"\nci_mcd_fin:\n"
        ".balign 4\n.globl ci_cpc_ini\n.globl ci_cpc_fin\nci_cpc_ini:\n.incbin \"third_party/retroarch_assets/consolas/cpc.png\"\nci_cpc_fin:\n"
        ".balign 4\n.globl ci_c64_ini\n.globl ci_c64_fin\nci_c64_ini:\n.incbin \"third_party/retroarch_assets/consolas/c64.png\"\nci_c64_fin:\n"
        ".previous\n");
extern const uint8_t ci_md_ini[], ci_md_fin[], ci_sms_ini[], ci_sms_fin[], ci_gg_ini[], ci_gg_fin[], ci_nes_ini[], ci_nes_fin[], ci_snes_ini[], ci_snes_fin[], ci_a26_ini[], ci_a26_fin[], ci_ng_ini[], ci_ng_fin[], ci_sg_ini[], ci_sg_fin[], ci_cv_ini[], ci_cv_fin[], ci_msx_ini[], ci_msx_fin[], ci_pce_ini[], ci_pce_fin[], ci_gb_ini[], ci_gb_fin[], ci_gbc_ini[], ci_gbc_fin[], ci_a78_ini[], ci_a78_fin[], ci_ws_ini[], ci_ws_fin[], ci_wsc_ini[], ci_wsc_fin[], ci_gba_ini[], ci_gba_fin[], ci_s32x_ini[], ci_s32x_fin[], ci_lynx_ini[], ci_lynx_fin[], ci_ngp_ini[], ci_ngp_fin[], ci_ngpc_ini[], ci_ngpc_fin[], ci_ngcd_ini[], ci_ngcd_fin[], ci_mcd_ini[], ci_mcd_fin[], ci_cpc_ini[], ci_cpc_fin[], ci_c64_ini[], ci_c64_fin[];
static const struct { const char *clave; const uint8_t *ini, *fin; } T[] = {
    { "md", ci_md_ini, ci_md_fin },
    { "sms", ci_sms_ini, ci_sms_fin },
    { "gg", ci_gg_ini, ci_gg_fin },
    { "nes", ci_nes_ini, ci_nes_fin },
    { "snes", ci_snes_ini, ci_snes_fin },
    { "a26", ci_a26_ini, ci_a26_fin },
    { "ng", ci_ng_ini, ci_ng_fin },
    { "sg", ci_sg_ini, ci_sg_fin },
    { "cv", ci_cv_ini, ci_cv_fin },
    { "msx", ci_msx_ini, ci_msx_fin },
    { "pce", ci_pce_ini, ci_pce_fin },
    { "gb", ci_gb_ini, ci_gb_fin },
    { "gbc", ci_gbc_ini, ci_gbc_fin },
    { "a78", ci_a78_ini, ci_a78_fin },
    { "ws", ci_ws_ini, ci_ws_fin },
    { "wsc", ci_wsc_ini, ci_wsc_fin },
    { "gba", ci_gba_ini, ci_gba_fin },
    { "32x", ci_s32x_ini, ci_s32x_fin },
    { "lynx", ci_lynx_ini, ci_lynx_fin },
    { "ngp", ci_ngp_ini, ci_ngp_fin },
    { "ngpc", ci_ngpc_ini, ci_ngpc_fin },
    { "ngcd", ci_ngcd_ini, ci_ngcd_fin },
    { "mcd", ci_mcd_ini, ci_mcd_fin },
    { "cpc", ci_cpc_ini, ci_cpc_fin },
    { "c64", ci_c64_ini, ci_c64_fin } };
const uint8_t *jt_consola_png(const char *clave, uint32_t *n)
{
    for (unsigned i = 0; clave && i < sizeof T / sizeof T[0]; i++) {
        const char *a = T[i].clave, *b = clave; while (*a && *a == *b) { a++; b++; }
        if (!*a && !*b) { *n = (uint32_t)(T[i].fin - T[i].ini); return T[i].ini; }
    }
    *n = 0; return 0;
}
