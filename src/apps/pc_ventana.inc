/* SOMA_1290_VENTANA_DOS: la INT 10h dentro de una ventana de MS-DOS de Windows (lo incluye pc_bios.c). Alli los puertos de la grafica estan vedados: el programa corre en modo virtual 8086 y la
 * pantalla de verdad es la de Windows, que guarda aparte la de cada ventana. La BIOS de SOMA PC cambiaba la grafica por dentro, sin pasar por los puertos, y le habria cambiado la pantalla a
 * Windows. Ahora calcula lo que tocaria, lo deja en una lista y es la ROM la que lo manda con OUT (tests/asm/pc_ventana_1290.asm): cada uno pasa por Windows, que lo apunta en la ventana.
 * La memoria de la pantalla se escribe por las paginas del programa, como siempre. */
enum { VG_OUT, VG_IN, VG_LETRA, VG_TEXTO, VG_PLANOS, VG_CGA };
static void vg(struct pc_vig *v, uint32_t op, uint32_t p, uint32_t x) { if (v->n < sizeof v->o / sizeof v->o[0]) v->o[v->n++] = op << 24 | (x & 255) << 16 | p; }
static void vgi(struct pc_vig *v, uint32_t p, uint32_t i, uint32_t x) { vg(v, VG_OUT, p, i); vg(v, VG_OUT, p + 1, x); }
static void vga_(struct pc_vig *v, uint32_t i, uint32_t x) { vg(v, VG_IN, 0x3DA, 0); vg(v, VG_OUT, 0x3C0, i); vg(v, VG_OUT, 0x3C0, x); }
static void vg_attr(struct pc_vig *v, const struct pc_maq *m, uint32_t i, uint32_t n) { for (n += i; i < n; i++) vga_(v, i, m->attr[i]); vg(v, VG_IN, 0x3DA, 0); vg(v, VG_OUT, 0x3C0, 0x20); }      /* y la imagen, encendida otra vez */
static void vg_dac(struct pc_vig *v, const struct pc_maq *m, uint32_t i, uint32_t n) { vg(v, VG_OUT, 0x3C8, i); for (uint32_t k = i * 3; k < (i + n) * 3 && k < 768; k++) vg(v, VG_OUT, 0x3C9, m->dac[k]); }
static void vg_letra(struct pc_vig *v, const struct pc_maq *m, uint32_t alto)      /* el plano 2, suelto en A000h, y como estaba */
{
    vgi(v, 0x3C4, 2, 4); vgi(v, 0x3C4, 4, 7); vgi(v, 0x3CE, 5, 0); vgi(v, 0x3CE, 6, 4); vg(v, VG_LETRA, 0, alto);
    vgi(v, 0x3C4, 2, 3); vgi(v, 0x3C4, 4, 3); vgi(v, 0x3CE, 5, m->gc[5] | 0x10); vgi(v, 0x3CE, 6, m->gc[6] ? m->gc[6] : 0x0E);
}
static void vg_modo(struct pc_vig *v, const struct pc_maq *m, int limpia)
{
    /* los tiempos del barrido, que aqui no hacen falta y por eso no se guardan: los de la VGA de siempre, de 40 y 80 columnas, y de 400 y 480 lineas */
    static const uint8_t H80[7] = { 0x5F, 0x4F, 0x50, 0x82, 0x55, 0x81, 0xBF }, H40[7] = { 0x2D, 0x27, 0x28, 0x90, 0x2B, 0xA0, 0xBF }; uint32_t md = m->modo, hi = md > 0x13, m480 = md == 0x11 || md == 0x12, m350 = md == 0x0F || md == 0x10, tx = md <= 3 || md == 7;
    vgi(v, 0x3C4, 0, 1); vg(v, VG_OUT, 0x3C2, m->misc); for (uint32_t i = 1; i < 5; i++) vgi(v, 0x3C4, i, tx && i == 2 ? 3 : m->seq[i]); vgi(v, 0x3C4, 0, 3);
    vgi(v, 0x3D4, 0x11, 0x0E);
    for (uint32_t i = 0; i < 25; i++) {
        uint32_t x = m->crtc[i]; if (hi) { vgi(v, 0x3D4, i, x); continue; }
        if (i < 7) x = m->crtc[1] < 60 ? H40[i] : H80[i];
        if (i == 6 && m480) x = 0x0B;
        if (i == 0x10) x = m480 ? 0xEA : m350 ? 0x83 : 0x9C;
        if (i == 0x11) x = m480 ? 0x8C : m350 ? 0x85 : 0x8E;
        if (i == 0x15) x = m480 ? 0xE7 : m350 ? 0x63 : 0x96;
        if (i == 0x16) x = m480 ? 4 : m350 ? 0xBA : 0xB9;
        vgi(v, 0x3D4, i, x); }
    for (uint32_t i = 0; i < 9; i++) vgi(v, 0x3CE, i, m->gc[i]);
    vg_attr(v, m, 0, 21);
    if (pcir_hay(m)) {                                                     /* lo propio de la Cirrus: la llave y sus registros; en los modos de siempre, a cero */
        static const uint8_t R[3] = { 9, 0x0A, 0x0B }, Q[3] = { 0x1A, 0x1B, 0x1D }; vgi(v, 0x3C4, 6, 0x12); vgi(v, 0x3C4, 0x12, 0);
        for (int i = 0; i < 3; i++) { vgi(v, 0x3CE, R[i], m->cir.gr[R[i]]); vgi(v, 0x3D4, Q[i], m->cir.cr[Q[i] - 0x18]); }
        vg(v, VG_IN, 0x3C8, 0); for (int i = 0; i < 4; i++) vg(v, VG_IN, 0x3C6, 0);
        vg(v, VG_OUT, 0x3C6, m->cir.dac); vg(v, VG_IN, 0x3C8, 0); vgi(v, 0x3C4, 7, m->cir.sr[7]); if (m->cir.sr[6] != 0x12) vgi(v, 0x3C4, 6, 0x0F);
    }
    vg(v, VG_OUT, 0x3C6, 0xFF); vg_dac(v, m, 0, 256);
    if (tx) vg_letra(v, m, m->alto);
    if (limpia && m->sv.on) { for (uint32_t b = 0, n = (m->sv.paso * m->sv.h + 65535) >> 16; b < n; b++) { vgi(v, 0x3CE, 9, b << 4); vg(v, VG_PLANOS, 0, 0); } vgi(v, 0x3CE, 9, 0); }      /* de 64 en 64 KB */
    else if (limpia) vg(v, tx ? VG_TEXTO : md <= 6 ? VG_CGA : VG_PLANOS, 0, 0);
}
static void vig_deja(struct pc_maq *m) { if (!m->vig_on) return; if (m->vig_on > 1) pcc_tlb_vacia(&m->c); __builtin_memcpy(&m->crtc_i, m->vig_r, VIG_REGS(m)); m->sv = m->vig_sv; m->cir = m->vig_cir; m->vig_on = 0; }
static void vig_suelta(void *x) { vig_deja((struct pc_maq *)x); }      /* una falta de pagina a medias: Windows no puede encontrarse otra pantalla */
/* 1: queda una lista que mandar */
static int int10_ventana(struct pc_maq *m)
{
    struct pcc *c = &m->c; uint32_t f = AH, al = AL, bl = BL, bx = BX, cx = CX, pag = f == 5 ? al & 7 : BH & 7; struct pc_vig *v = &m->vig[m->vig_k = (uint8_t)((m->vig_k + 1) & 3)]; v->n = v->i = 0;
    /* SOMA_1291_COLORES_WINDOWS: los controladores de Windows de 256 colores ponen su modo con la BIOS desde aqui. Los modos VESA, por su igual de la Cirrus */
    if (f == 0x4F) {
        static const uint8_t VE[][2] = { { 0x00, 0x5E }, { 0x01, 0x5F }, { 0x02, 0x6A }, { 0x03, 0x5C }, { 0x05, 0x60 }, { 0x07, 0x6D }, { 0x10, 0x66 }, { 0x11, 0x64 }, { 0x12, 0x71 }, { 0x13, 0x67 }, { 0x14, 0x65 }, { 0x15, 0x78 }, { 0x16, 0x68 }, { 0x17, 0x74 }, { 0x18, 0x79 }, { 0x19, 0x69 }, { 0x1A, 0x75 } };
        uint32_t q = bx & 0x1FF; if (al < 2 || !pcg_hay(m)) return pcg_vbe(m);
        if (al == 3) { q = b8(c, 0x49) & 127; for (uint32_t i = 0; i < sizeof VE / sizeof VE[0]; i++) if (VE[i][1] == q) q = 0x100u + VE[i][0]; BX = (uint16_t)q; AX = 0x004F; return 0; }
        if (al == 5 && bl == 0 && BH < 2 && (b8(c, 0x49) & 127) > 0x13) { if (BH) DX = m->cir.gr[9] >> 4; else { if (DX >= m->vga_n >> 16) { AX = 0x014F; return 0; } vgi(v, 0x3CE, 9, (DX & 15u) << 4); } AX = 0x004F; return v->n != 0; }
        if (al != 2) { AX = 0x014F; return 0; }
        f = 0x100; al = 0; if (q < 0x14) al = q; else for (uint32_t i = 0; i < sizeof VE / sizeof VE[0]; i++) if (0x100u + VE[i][0] == q) al = VE[i][1];
        if (!al || (al > 0x13 && al != 0x6A && !pcir_cabe(m, al))) { AX = 0x014F; return 0; }
        al |= bx >> 8 & 0x80;
    }
    __builtin_memcpy(m->vig_r, &m->crtc_i, VIG_REGS(m)); m->vig_sv = m->sv; m->vig_cir = m->cir; m->vig_on = 1; c->suelta = vig_suelta;
    m->modo = b8(c, 0x49) & 0x7F; m->alto = b8(c, 0x85); int g = grafico(m);
    if (g || !(f & 0xFF) || f == 0x0B || f == 0x10 || f == 0x11) { m->vig_on = 2; pcc_tlb_vacia(c); if (f & 0xFF) (void)pcv_modo(m, m->modo, 0); m->alto = b8(c, 0x85); if (f == 0x0B) m->cga_color = b8(c, 0x66); }      /* los registros, como los deja su modo: los que hay son los de Windows */
    /* dibujar en los modos de 16 colores, que van por planos, no; con la CGA y los 256 colores, por sus paginas (g_l y g_e) */
    if (!(f & 0xFF)) modo_pon(m, al);
    else if (!(g && m->modo > 6 && m->modo != 0x13 && ((f >= 6 && f <= 0x0A) || (f >= 0x0C && f <= 0x0E) || f == 0x13))) int10(m);
    uint32_t p = b8(c, 0x62);
    if (!(f & 0xFF)) { if ((b8(c, 0x49) & 127) == (al & 127)) vg_modo(v, m, !(al & 0x80)); if (f) AX = 0x004F; }
    else if (f == 1) { vgi(v, 0x3D4, 10, m->crtc[10]); vgi(v, 0x3D4, 11, m->crtc[11]); }
    else if ((f == 2 || f == 5 || f == 0x0E || f == 0x13) && !g && (f == 0x0E || pag == p)) { if (f == 5) { vgi(v, 0x3D4, 12, m->crtc[12]); vgi(v, 0x3D4, 13, m->crtc[13]); } vgi(v, 0x3D4, 14, m->crtc[14]); vgi(v, 0x3D4, 15, m->crtc[15]); }
    else if (f == 5) { vgi(v, 0x3D4, 12, m->crtc[12]); vgi(v, 0x3D4, 13, m->crtc[13]); }
    else if (f == 0x10) {
        if (al == 0 && bl < 21) vga_(v, bl, m->attr[bl]); else if (al == 1) vga_(v, 17, m->attr[17]); else if (al == 2) { for (uint32_t i = 0; i < 18; i++) if (i != 16) vga_(v, i, m->attr[i]); } else if (al == 3) vga_(v, 16, m->attr[16]); else if (al == 0x13) vga_(v, bl ? 20 : 16, m->attr[bl ? 20 : 16]);
        else if (al == 0x10) vg_dac(v, m, bx & 255, 1); else if (al == 0x12) vg_dac(v, m, bx & 255, cx > 256 ? 256 : cx);
        else if (al == 0x1B) vg_dac(v, m, bx & 255, cx > 256 ? 256 : cx);
        if (v->n && (al < 0x10 || al == 0x13)) vg_attr(v, m, 0, 0);
    } else if (f == 0x0B && m->modo >= 4 && m->modo <= 6) vg_attr(v, m, 0, 16);
    else if (f == 0x11 && al < 0x20 && !g) {
        uint32_t a = (al & 15) == 1 ? 14 : (al & 15) == 2 ? 8 : (al & 15) == 4 ? 16 : 0; if (a) vg_letra(v, m, a);
        if ((al & 0x10) && (al & 15) != 3) for (uint32_t i = 9; i < 12; i++) vgi(v, 0x3D4, i, m->crtc[i]);
    }
    c->suelta = 0; vig_deja(m); return v->n != 0;
}
/* lo siguiente de la lista: DX el puerto; AH 0, escribir AL; 1, leer. Con acarreo, se acabo. La memoria se escribe aqui, y si falta una pagina se repite entera */
static void ventana_sigue(struct pc_maq *m)
{
    struct pcc *c = &m->c; struct pc_vig *v = &m->vig[BX & 3]; int fin = v->i >= v->n; uint32_t o = fin ? 0 : v->o[v->i], op = o >> 24;
    if (!fin) {
        if (op == VG_LETRA) { for (uint32_t ch = 0; ch < 256; ch++) { const uint8_t *g = pcv_letra((int)(o >> 16 & 255), (uint8_t)ch); for (uint32_t y = 0; y < 32; y++) pcc_e8(c, 0xA0000u + ch * 32 + y, y < (o >> 16 & 255) ? g[y] : 0); } }
        else if (op == VG_TEXTO) for (uint32_t i = 0; i < 0x8000; i += 2) pcc_e16(c, 0xB8000u + i, 0x0720);
        else if (op == VG_CGA) for (uint32_t i = 0; i < 0x4000; i += 2) pcc_e16(c, 0xB8000u + i, 0);
        else if (op == VG_PLANOS) for (uint32_t i = 0; i < 0x10000; i += 2) pcc_e16(c, 0xA0000u + i, 0);
        v->i++; AH = op != VG_OUT; AL = (uint8_t)(o >> 16); DX = op > VG_IN ? 0x3DA : (uint16_t)o;
    }
    pcc_flags_pon(c, (pcc_flags(c) & ~(uint32_t)PF_C) | (fin ? PF_C : 0));
}
/* antes de mover texto con paginas de por medio: que falten ahora las que falten, no a mitad de un desplazamiento */
static void toca_texto(struct pc_maq *m)
{
    struct pcc *c = &m->c; if (!(c->cr0 & 0x80000000u) || !(c->fl & PF_VM) || AH < 6 || (AH > 0x0E && AH != 0x13)) return;
    uint32_t md = b8(c, 0x49) & 0x7F; if (md > 7 && md != 0x13) return;
    uint32_t a = 0xB8000u + (b16(c, 0x4E) & 0x7FFF), z = a + (b16(c, 0x4C) & 0x7FFF); if (md == 0x13) { a = 0xA0000u; z = a + 64000u; } for (a &= ~0xFFFu; a < z && a < 0xC0000u; a += 4096) { uint8_t x = pcc_l8(c, a); if (AH != 8) pcc_e8(c, a, x); }
}
