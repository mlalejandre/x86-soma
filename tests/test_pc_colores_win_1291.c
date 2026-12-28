/* SOMA_1291_COLORES_WINDOWS: los modos de 256 colores y mas (y 800 x 600 con 16) puestos por la BIOS con los puertos vigilados, como los ponen los controladores de Windows: la grafica queda igual
 * que en un ordenador suelto. Y el raton sabe que hay graficos, y cuanto miden, aunque la BIOS no haya puesto el modo */
#define main main_1290
#include "test_pc_ventana_1290.c"
#undef main
static uint8_t FO[2][1u << 21];
static void igual(int linea)
{
    struct pc_maq *R = &MO[2].m; int mal = 0; if (R->modo > 0x13) for (uint32_t i = 0; i < 25; i++) mal += V->crtc[i] != R->crtc[i];      /* en los de siempre, la BIOS suelta no guarda los tiempos */
    if (mal || memcmp(V->attr, R->attr, 21) || memcmp(V->dac, R->dac, 768) || memcmp(V->gc + 4, R->gc + 4, 4) || V->misc != R->misc || V->seq[1] != R->seq[1] || ((V->seq[4] ^ R->seq[4]) & 12)) { printf("  registros distintos (crtc %d), linea %d, orden %X\n", mal, linea, que); fallos++; }
    if (memcmp(V->cir.cr, R->cir.cr, 16) || memcmp(V->cir.gr + 9, R->cir.gr + 9, 3) || V->cir.dac != R->cir.dac || V->cir.sr[7] != R->cir.sr[7]) { printf("  Cirrus distinta, linea %d, orden %X\n", linea, que); fallos++; }
    if (V->sv.on != R->sv.on || (V->sv.on && (V->sv.w != R->sv.w || V->sv.h != R->sv.h || V->sv.bpp != R->sv.bpp || V->sv.paso != R->sv.paso || V->sv.ini != R->sv.ini))) { printf("  tamano distinto, linea %d, orden %X: %d %u x %u x %u y %d %u x %u x %u\n", linea, que, V->sv.on, V->sv.w, V->sv.h, V->sv.bpp, R->sv.on, R->sv.w, R->sv.h, R->sv.bpp); fallos++; }
    if (memcmp(RAM[0] + 0x449, RAM[2] + 0x449, 0x1E) || memcmp(RAM[0] + 0x484, RAM[2] + 0x484, 3)) { printf("  datos de la BIOS distintos, linea %d, orden %X\n", linea, que); fallos++; }
    int w1, h1, w2, h2, g1 = pcv_talla(V, &w1, &h1), g2 = pcv_talla(R, &w2, &h2); OK(g1 == g2 && w1 == w2 && h1 == h2); (void)FO;
}
int main(void)
{
    uint8_t *img = malloc(PC_IMG_MAX), *buf = malloc(PC_BUF_MAX); static const int P[3] = { PCP_VGA, PCP_GOLD, PCP_TURBO }; static const uint8_t HI[] = { 0x5F, 0x5C, 0x5E, 0x60, 0x64, 0x65, 0x66, 0x71, 0x6A };
    static const uint16_t VE[][2] = { { 0x101, 0x5F }, { 0x103, 0x5C }, { 0x102, 0x6A }, { 0x105, 0x60 }, { 0x111, 0x64 }, { 0x114, 0x65 }, { 0x112, 0x71 } };
    for (int i = 0; i < 3 && !fallos; i++) {
        p = P[i];
        for (int n = 0; n < 3; n++) { prepara(n, img, buf); }
        V = &MO[1].m; quien(0); PAG = C->pagina; LEE = C->lee; ESC = C->esc; foto(); C->pagina = w_pag; C->lee = w_lee; C->esc = w_esc; pcc_tlb_vacia(C);
        for (uint32_t z = 0; z < sizeof HI && !fallos; z++) {
            struct pc_maq *R = &MO[2].m; int cabe = HI[z] == 0x6A || pcir_cabe(R, HI[z]); memset(V->vga, 0x5A, V->vga_n);
            quien(2); int10(0, HI[z], 0, 0, 0); quien(0); int10(1, HI[z], 0, 0, 0); OK(intacta()); if (cabe) { igual(__LINE__); OK((HI[z] == 0x6A) == !V->sv.on); }
            if (cabe && V->sv.on) { uint32_t q = 0; for (uint32_t k = 0; k < V->sv.paso * V->sv.h; k++) q += V->vga[k] != 0; OK(!q); int10(1, 0x4F05, 0, 0, 3); OK(AX_ == 0x4F && V->cir.gr[9] == 0x30); int10(1, 0x4F05, 0, 0, 0); }
            quien(2); int10(0, 3, 0, 0, 0); quien(0); int10(1, 3, 0, 0, 0); igual(__LINE__); OK(!V->sv.on && !(V->cir.sr[7] & 1));
        }
        for (uint32_t z = 0; z < sizeof VE / sizeof VE[0] && !fallos; z++) {
            if (VE[z][1] != 0x6A && !pcir_cabe(&MO[2].m, VE[z][1])) { quien(0); int10(1, 0x4F02, VE[z][0], 0, 0); OK(AX_ == 0x14F); continue; }
            quien(2); int10(0, VE[z][1], 0, 0, 0); quien(0); int10(1, 0x4F02, VE[z][0], 0, 0); OK(AX_ == 0x004F && intacta()); igual(__LINE__); int10(1, 0x4F03, 0, 0, 0); OK(AX_ == 0x4F && BX_ == VE[z][0]);
        }
        quien(0); int10(1, 0x4F00, 0, 0, 0); OK(AX_ == 0x4F && intacta() && memoria_intacta());
        /* el raton: 640 x 480 puesto por los puertos, con la BIOS creyendo que sigue en texto */
        quien(2); int10(0, 3, 0, 0, 0); { struct pc_maq *R = M; R->ps2.on = 1; R->k_cfg &= (uint8_t)~0x20; int w, h; OK(!pcr_usa(R) && !pcv_talla(R, &w, &h) && h == 400);
            pcv_out(R, 0x3CE, 6); pcv_out(R, 0x3CF, 5); pcv_out(R, 0x3CE, 5); pcv_out(R, 0x3CF, 0); pcv_out(R, 0x3D4, 0x11); pcv_out(R, 0x3D5, 0x0C); pcv_out(R, 0x3D4, 7); pcv_out(R, 0x3D5, 0x3E); pcv_out(R, 0x3D4, 0x12); pcv_out(R, 0x3D5, 0xDF);
            OK(R->modo == 3 && pcr_usa(R) && pcv_talla(R, &w, &h) && w == 640 && h == 480); }
        { struct pc_maq *R = &MO[2].m; if (pcir_hay(R)) {      /* SOMA_1292_QUE_ESPERA: los hilos del monitor se leen como se ponen */
            pcv_out(R, 0x3C4, 6); pcv_out(R, 0x3C5, 0x12); pcv_out(R, 0x3C4, 8); pcv_out(R, 0x3C5, 0x40); OK((pcv_in(R, 0x3C5) & 0x87) == 0); pcv_out(R, 0x3C5, 0x41); OK((pcv_in(R, 0x3C5) & 0x87) == 0x05);
            pcv_out(R, 0x3C5, 0x43); OK((pcv_in(R, 0x3C5) & 0x87) == 0x87); pcv_out(R, 0x3C5, 0x42); OK((pcv_in(R, 0x3C5) & 0x87) == 0x82); pcv_out(R, 0x3C5, 0); } }
        for (int n = 0; n < 3; n++) free(RAM[n]);
    }
    free(img); free(buf); free(F.vga); if (fallos) return 1;
    printf("test_pc_colores_win_1291: OK (los modos de la Cirrus y los VESA, vigilados, como en un ordenador suelto; el raton ve los graficos)\n"); return 0;
}
