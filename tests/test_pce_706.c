/* SOMA_706_PCENGINE: el HuC6280 (instrucciones propias, SET, decimal, transferencias de bloque, MPR, interrupciones, velocidad),
 * el VDC (registros, VRAM, incremento, fondo, sprites, colision, desbordamiento, DMA), el VCE, el sonido, el temporizador, el
 * mando, los HuCards (volcado al reves, 3 Mbit, Street Fighter II) y la consola entera con la HuCard de prueba de
 * tests/pce_rom_706.py.
 *   test_pce_706 ROM.pce */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "huc6280.h"
#include "pce.h"
#include "emu_sis.h"
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam);
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam) { (void)tam; return c && n > 0x104 && !memcmp(c + 0x100, "SEGA", 4); }

static int checks, fails;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)

/* ---------------------------------------------------------------- el procesador con 2 MB planos */
static uint8_t M[0x200000];
static uint32_t ult_esc; static uint8_t ult_v;
static uint8_t m_lee(void *x, uint32_t f) { (void)x; return M[f & 0x1FFFFF]; }
static void m_esc(void *x, uint32_t f, uint8_t v) { (void)x; M[f & 0x1FFFFF] = v; ult_esc = f; ult_v = v; }
static struct huc6280 C;
/* el programa en E000 (MPR7 = 0: fisica 0000), la pagina cero en 2000 (MPR1 = F8: fisica 1F0000) */
static void prepara(const uint8_t *prog, int n)
{
    memset(M, 0, sizeof M);
    memcpy(M, prog, (size_t)n);
    M[0x1FFE] = 0x00; M[0x1FFF] = 0xE0;
    C.ctx = 0; C.lee = m_lee; C.esc = m_esc;
    huc_reinicia(&C);
    C.mpr[1] = 0xF8;
}
static int corre_n(int n) { int c = 0; while (n--) c += huc_paso(&C); return c; }
#define ZPF(z) (0x1F0000u + (z))

static void prueba_cpu(void)
{
    /* reinicio */
    { static const uint8_t p[] = { 0xEA }; prepara(p, 1); CK(C.pc == 0xE000 && (C.p & HUC_I) && C.mpr[7] == 0 && C.s == 0xFF, "reinicio"); }
    /* CLA/CLX/CLY, SAX, SAY, SXY */
    { static const uint8_t p[] = { 0xA9, 0x11, 0xA2, 0x22, 0xA0, 0x33, 0x22, 0x42, 0x02, 0x62, 0x82 };
      prepara(p, sizeof p); corre_n(6); CK(C.a == 0x33 && C.x == 0x22 && C.y == 0x11, "SAX, SAY y SXY");
      corre_n(2); CK(C.a == 0 && C.x == 0 && C.y == 0x11, "CLA y CLX"); }
    /* TAM / TMA */
    { static const uint8_t p[] = { 0xA9, 0x42, 0x53, 0x0C, 0x62, 0x43, 0x08 };
      prepara(p, sizeof p); corre_n(4); CK(C.mpr[2] == 0x42 && C.mpr[3] == 0x42 && C.mpr[1] == 0xF8, "TAM a varios MPR");
      CK(C.a == 0x42, "TMA"); }
    /* la pagina cero y la pila en 2000 y 2100 */
    { static const uint8_t p[] = { 0xA9, 0x5A, 0x85, 0x10, 0x48 };
      prepara(p, sizeof p); corre_n(3); CK(M[ZPF(0x10)] == 0x5A, "la pagina cero esta en 2000"); CK(M[ZPF(0x1FF)] == 0x5A, "la pila esta en 2100"); }
    /* SET: la siguiente operacion va sobre (X) de la pagina cero */
    { static const uint8_t p[] = { 0xA2, 0x20, 0xA9, 0x77, 0xF4, 0x09, 0xF0, 0xF4, 0x69, 0x01 };
      prepara(p, sizeof p); M[ZPF(0x20)] = 0x0F; corre_n(4);
      CK(M[ZPF(0x20)] == 0xFF && C.a == 0x77, "SET + ORA: el resultado en la memoria, A intacto");
      corre_n(2); CK(M[ZPF(0x20)] == 0x00 && C.a == 0x77 && (C.p & HUC_C), "SET + ADC"); CK(!(C.p & HUC_T), "la T solo dura una instruccion"); }
    /* decimal */
    { static const uint8_t p[] = { 0xF8, 0x18, 0xA9, 0x19, 0x69, 0x28, 0x38, 0xE9, 0x09 };
      prepara(p, sizeof p); corre_n(4); CK(C.a == 0x47, "ADC decimal"); corre_n(2); CK(C.a == 0x38, "SBC decimal"); }
    /* transferencias de bloque: TII, TDD, TIN, TIA, TAI */
    { static const uint8_t p[] = { 0x73, 0x00, 0xF0, 0x00, 0x30, 0x04, 0x00,     /* TII F000 -> 3000, 4 */
                                   0xC3, 0x03, 0xF0, 0x13, 0x30, 0x04, 0x00,     /* TDD F003 -> 3013, 4 */
                                   0xE3, 0x00, 0xF0, 0x20, 0x30, 0x04, 0x00,     /* TIA: alterna 3020/3021 */
                                   0xF3, 0x00, 0xF0, 0x30, 0x30, 0x04, 0x00,     /* TAI: alterna F000/F001 */
                                   0xD3, 0x00, 0xF0, 0x40, 0x30, 0x03, 0x00 };   /* TIN: siempre 3040 */
      prepara(p, sizeof p); C.mpr[1] = 0xF8; C.mpr[7] = 0; M[0x1000] = 1; M[0x1001] = 2; M[0x1002] = 3; M[0x1003] = 4;
      int cic = corre_n(1);
      CK(M[0x1F1000] == 1 && M[0x1F1003] == 4, "TII"); CK(cic == (17 + 6 * 4) * 4, "TII: 17 + 6 por byte (a velocidad baja, por 4)");
      corre_n(1); CK(M[0x1F1013] == 4 && M[0x1F1010] == 1, "TDD");
      corre_n(1); CK(M[0x1F1020] == 3 && M[0x1F1021] == 4, "TIA");
      corre_n(1); CK(M[0x1F1030] == 1 && M[0x1F1031] == 2 && M[0x1F1032] == 1 && M[0x1F1033] == 2, "TAI");
      corre_n(1); CK(M[0x1F1040] == 3, "TIN"); }
    /* ST0, ST1, ST2 van a la E/S del video (fisica 1FE000-1FE003) sin mirar los MPR */
    { static const uint8_t p[] = { 0x03, 0x05, 0x13, 0xAA, 0x23, 0xBB };
      prepara(p, sizeof p); corre_n(1); CK(ult_esc == 0x1FE000u && ult_v == 5, "ST0");
      corre_n(1); CK(ult_esc == 0x1FE002u, "ST1"); corre_n(1); CK(ult_esc == 0x1FE003u && ult_v == 0xBB, "ST2"); }
    /* BBR, BBS, RMB, SMB, TST, TSB, TRB */
    { static const uint8_t p[] = { 0x87, 0x40, 0x8F, 0x40, 0x02, 0xEA, 0xEA, 0x07, 0x40, 0x0F, 0x40, 0x01, 0xEA, 0xA9, 0x00 };
      prepara(p, sizeof p); corre_n(1); CK(M[ZPF(0x40)] == 0x01, "SMB0");
      corre_n(1); CK(C.pc == 0xE007, "BBS0 salta"); corre_n(1); CK(M[ZPF(0x40)] == 0, "RMB0");
      corre_n(1); CK(C.pc == 0xE00D, "BBR0 salta"); }
    { static const uint8_t p[] = { 0x83, 0x81, 0x50, 0xA9, 0x0F, 0x04, 0x51, 0x14, 0x52 };
      prepara(p, sizeof p); M[ZPF(0x50)] = 0xC1; corre_n(1);
      CK(!(C.p & HUC_Z) && (C.p & HUC_N) && (C.p & HUC_V), "TST: N y V de la memoria, Z de la mascara");
      M[ZPF(0x51)] = 0xF0; M[ZPF(0x52)] = 0xFF; corre_n(3); CK(M[ZPF(0x51)] == 0xFF && M[ZPF(0x52)] == 0xF0, "TSB y TRB"); }
    /* BSR y RTS */
    { static const uint8_t p[] = { 0x44, 0x02, 0xEA, 0xEA, 0x60 };
      prepara(p, sizeof p); corre_n(1); CK(C.pc == 0xE004, "BSR"); corre_n(1); CK(C.pc == 0xE002, "RTS vuelve detras del BSR"); }
    /* CSH / CSL: los ciclos en unidades de 7,16 MHz */
    { static const uint8_t p[] = { 0xEA, 0xD4, 0xEA, 0x54, 0xEA };
      prepara(p, sizeof p); CK(corre_n(1) == 8, "NOP a 1,79 MHz: 8"); corre_n(1); CK(C.veloz && corre_n(1) == 2, "CSH: NOP en 2");
      corre_n(1); CK(!C.veloz, "CSL"); }
    /* interrupciones: el temporizador antes que el video, la mascara, los vectores */
    { static const uint8_t p[] = { 0x58, 0xEA, 0xEA };
      prepara(p, sizeof p); M[0x1FFA] = 0x00; M[0x1FFB] = 0xF1; M[0x1FF8] = 0x00; M[0x1FF9] = 0xF2;
      corre_n(1); C.irq = HUC_IRQ1 | HUC_TIRQ; corre_n(1); CK(C.pc == 0xF100 && (C.p & HUC_I), "el temporizador primero");
      prepara(p, sizeof p); M[0x1FF8] = 0x00; M[0x1FF9] = 0xF2; corre_n(1); C.mascara = HUC_IRQ1; C.irq = HUC_IRQ1; corre_n(1);
      CK(C.pc == 0xE002, "la mascara la tapa"); C.mascara = 0; corre_n(1); CK(C.pc == 0xF200, "sin mascara, IRQ1"); }
}

/* ---------------------------------------------------------------- el video y la consola sin tarjeta */
static uint8_t R[0x2000];
static struct pce P;
static void vreg(int r, int v) { pce_esc(&P, 0x1FE000, (uint8_t)r); pce_esc(&P, 0x1FE002, (uint8_t)v); pce_esc(&P, 0x1FE003, (uint8_t)(v >> 8)); }
static void vram(int a, const uint16_t *d, int n) { vreg(0, a); pce_esc(&P, 0x1FE000, 2); for (int i = 0; i < n; i++) { pce_esc(&P, 0x1FE002, (uint8_t)d[i]); pce_esc(&P, 0x1FE003, (uint8_t)(d[i] >> 8)); } }
static void color(int i, int c) { pce_esc(&P, 0x1FE402, (uint8_t)i); pce_esc(&P, 0x1FE403, (uint8_t)(i >> 8)); pce_esc(&P, 0x1FE404, (uint8_t)c); pce_esc(&P, 0x1FE405, (uint8_t)(c >> 8)); }
static uint32_t L[PCE_ANCHO];
static void tarjeta_vacia(void)
{
    memset(R, 0xEA, sizeof R); R[0x1FFE] = 0x00; R[0x1FFF] = 0xE0;
    memset(&P, 0, sizeof P);
    CK(pce_carga(&P, R, sizeof R, 0, "/x/Prueba.pce") == 0, "carga una tarjeta minima");
}
static void prueba_video(void)
{
    tarjeta_vacia();
    CK(!strcmp(P.titulo, "Prueba"), "el titulo es el nombre del archivo");
    /* VRAM: escritura con incremento de 1 y de 32, lectura */
    uint16_t d[2] = { 0x1234, 0xABCD }; vram(0x100, d, 2); CK(P.vram[0x100] == 0x1234 && P.vram[0x101] == 0xABCD, "escribir la VRAM");
    vreg(5, 0x0800); vram(0x200, d, 2); CK(P.vram[0x200] == 0x1234 && P.vram[0x220] == 0xABCD, "incremento de 32");
    vreg(5, 0); vreg(1, 0x100); pce_esc(&P, 0x1FE000, 2);
    uint8_t lo = pce_lee(&P, 0x1FE002), hi = pce_lee(&P, 0x1FE003), lo2 = pce_lee(&P, 0x1FE002);
    CK(lo == 0x34 && hi == 0x12 && lo2 == 0xCD, "leer la VRAM y avanzar al leer el byte alto");
    /* VCE */
    color(5, 0x1FF); CK(P.cram[5] == 0x1FF && P.pal32[5] == 0xFFFFFF, "VCE: un color");
    CK(pce_rgb(0x038) == 0xFF0000 && pce_rgb(0x1C0) == 0x00FF00 && pce_rgb(7) == 0x0000FF, "VCE: GRB de 3 bits");
    /* el fondo: el mapa de 32x32, la casilla 0x80 en VRAM 0x800 */
    color(0, 0x007); color(0x21, 0x038); color(0x100 + 0x31, 0x1C0); color(0x100 + 0x32, 0x1FF);
    uint16_t bat = (uint16_t)(0x2000 | 0x80); for (int i = 0; i < 1024; i++) P.vram[i] = 0;
    P.vram[3] = bat;                                                    /* columna 3 de la fila 0 */
    uint16_t casilla[16] = { 0x0080, 0x0040, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    for (int i = 0; i < 16; i++) P.vram[0x800 + i] = casilla[i];
    vreg(9, 0); vreg(5, 0x80); vreg(7, 0); P.yoff = 0;
    pce_linea(&P, 0, L); CK(L[24] == 0xFF0000 && L[25] == 0x0000FF && L[0] == 0x0000FF, "fondo: el pixel de la paleta 2");
    P.yoff = 1; pce_linea(&P, 1, L); CK(L[25] == 0xFF0000 && L[24] == 0x0000FF, "fondo: la segunda fila de la casilla");
    vreg(7, 1); P.yoff = 0; pce_linea(&P, 0, L); CK(L[23] == 0xFF0000, "BXR desplaza un pixel");
    vreg(7, 0);
    /* sprites: el 0 en (10, 5) de 16x16 con la paleta 3 (plano 0 lleno: color 1); el 1 encima, de la paleta 3 color 2 */
    for (int i = 0; i < 64; i++) P.vram[0x1000 + i] = 0;
    for (int i = 0; i < 16; i++) P.vram[0x1000 + i] = 0xFFFF;            /* plano 0 */
    for (int i = 0; i < 64; i++) P.vram[0x1040 + i] = 0;
    for (int i = 0; i < 16; i++) P.vram[0x1040 + 16 + i] = 0x8000;       /* el 1: solo su primera columna, plano 1 */
    memset(P.satb, 0, sizeof P.satb);
    P.satb[0] = 64 + 5; P.satb[1] = 32 + 10; P.satb[2] = (0x1000 / 64) << 1; P.satb[3] = 0x0083;
    P.satb[4] = 64 + 5; P.satb[5] = 32 + 10; P.satb[6] = (0x1040 / 64) << 1; P.satb[7] = 0x0083;
    vreg(5, 0xC0); P.estado = 0;
    P.yoff = 5; pce_linea(&P, 5, L);
    CK(L[10] == 0x00FF00 && L[25] == 0x00FF00 && L[26] != 0x00FF00, "sprite de 16 de ancho");
    CK(P.estado & 1, "la colision con el sprite 0");
    pce_linea(&P, 4, L); CK(L[10] != 0x00FF00, "encima de su primera linea no hay sprite");
    P.satb[3] = 0x0803; P.satb[7] = 0x0003; P.satb[5] = 0; pce_linea(&P, 5, L); CK(L[10] == 0x00FF00, "volteado en X");
    /* sprite detras del fondo */
    P.satb[3] = 0x0003; P.satb[1] = 32 + 24; pce_linea(&P, 0, L);       /* linea 0: sin sprite, el fondo */
    P.satb[0] = 64; P.yoff = 0; pce_linea(&P, 0, L); CK(L[24] == 0xFF0000 && L[26] == 0x00FF00, "detras del fondo: tapa solo donde hay fondo");
    /* 17 sprites en la linea: desbordamiento */
    for (int i = 0; i < 20; i++) { P.satb[i * 4] = 64 + 50; P.satb[i * 4 + 1] = 32; P.satb[i * 4 + 2] = (0x1000 / 64) << 1; P.satb[i * 4 + 3] = 3; }
    P.estado = 0; pce_linea(&P, 50, L); CK(P.estado & 2, "mas de 16 en la linea");
    /* DMA de VRAM a VRAM */
    for (int i = 0; i < 4; i++) P.vram[0x3000 + i] = (uint16_t)(0x100 + i);
    vreg(0x0F, 0x02); vreg(0x10, 0x3000); vreg(0x11, 0x3100); P.cpu.irq = 0; vreg(0x12, 3);
    CK(P.vram[0x3100] == 0x100 && P.vram[0x3103] == 0x103 && P.vram[0x3104] == 0, "DMA de VRAM");
    CK((P.estado & 0x10) && (P.cpu.irq & HUC_IRQ1), "fin de la DMA con interrupcion");
    uint8_t e = pce_lee(&P, 0x1FE000); CK((e & 0x10) && !(P.cpu.irq & HUC_IRQ1) && !(P.estado & 0x10), "leer el estado lo borra");
    /* la DMA de la tabla de sprites llega en el retrazado */
    for (int i = 0; i < 256; i++) P.vram[0x7F00 + i] = (uint16_t)i;
    vreg(0x0F, 0); vreg(0x13, 0x7F00); vreg(5, 0x08); P.satb[7] = 0xFFFF;
    pce_cuadro(&P); CK(P.satb[7] == 7 && P.satb[255] == 255, "DMA de la tabla de sprites en el retrazado");
    CK(P.estado & 0x20, "el retrazado vertical en el estado");
}

static void prueba_mando_tempor(void)
{
    tarjeta_vacia();
    P.botones[0] = PCE_ARRIBA | PCE_I | PCE_RUN; P.botones[1] = PCE_IZQ;
    pce_esc(&P, 0x1FF000, 3); pce_esc(&P, 0x1FF000, 1);
    uint8_t v = pce_lee(&P, 0x1FF000); CK((v & 15) == 0x0E, "las direcciones del mando 1");
    CK((v & 0x40) && (v & 0x80), "Japon y sin CD");
    pce_esc(&P, 0x1FF000, 0); v = pce_lee(&P, 0x1FF000); CK((v & 15) == 0x06, "los botones del mando 1 (I y Run)");
    pce_esc(&P, 0x1FF000, 1); v = pce_lee(&P, 0x1FF000); CK((v & 15) == 0x07, "multitap: el mando 2, izquierda");
    pce_esc(&P, 0x1FF000, 0); pce_esc(&P, 0x1FF000, 1); v = pce_lee(&P, 0x1FF000); CK((v & 15) == 0x0F, "el mando 3 no esta");
    pce_esc(&P, 0x1FF000, 2); v = pce_lee(&P, 0x1FF000); CK((v & 15) == 0x0F, "con CLR, nada");
    P.region_us = 1; v = pce_lee(&P, 0x1FF000); CK(!(v & 0x40), "TurboGrafx: el bit de la region a 0");
    /* temporizador */
    tarjeta_vacia();
    pce_esc(&P, 0x1FEC00, 3); pce_esc(&P, 0x1FEC01, 1);
    CK(pce_lee(&P, 0x1FEC00) == 3, "el temporizador carga el valor");
    P.cpu.p |= HUC_I;                                                   /* que no la atienda */
    pce_cuadro(&P);
    CK(P.cpu.irq & HUC_TIRQ, "el temporizador interrumpe");
    pce_esc(&P, 0x1FF403, 0); CK(!(P.cpu.irq & HUC_TIRQ), "1403 la reconoce");
    pce_esc(&P, 0x1FF402, 5); CK(pce_lee(&P, 0x1FF402) == 5, "la mascara de interrupciones");
}

static void prueba_sonido(void)
{
    tarjeta_vacia(); pce_pon_salida(&P, 48000);
    pce_esc(&P, 0x1FE800, 0); pce_esc(&P, 0x1FE801, 0xFF);
    pce_esc(&P, 0x1FE804, 0x40); pce_esc(&P, 0x1FE804, 0x00);
    for (int i = 0; i < 32; i++) pce_esc(&P, 0x1FE806, i < 16 ? 31 : 0);
    CK(P.ch[0].onda[15] == 31 && P.ch[0].onda[16] == 0, "escribir la onda");
    pce_esc(&P, 0x1FE802, 254); pce_esc(&P, 0x1FE803, 0); pce_esc(&P, 0x1FE805, 0xFF); pce_esc(&P, 0x1FE804, 0x9F);
    static int16_t o[48000 * 2]; int n = 0;
    for (int f = 0; f < 60; f++) { pce_cuadro(&P); n += pce_saca(&P, o + n * 2, 48000 - n); }
    CK(n > 47000 && n < 49000, "un segundo de sonido");
    int cruces = 0, maxv = 0;
    for (int i = 1; i < n; i++) { if ((o[i * 2] > 0) != (o[i * 2 - 2] > 0)) cruces++; if (o[i * 2] > maxv) maxv = o[i * 2]; }
    CK(cruces > 850 && cruces < 910, "440 Hz (unos 880 cruces)");
    CK(maxv > 4000, "se oye");
    CK(o[100] == o[101], "con el balance centrado, igual en los dos lados");
    /* balance: solo a la izquierda */
    pce_saca(&P, o, 4096); pce_esc(&P, 0x1FE805, 0xF0); pce_cuadro(&P); n = pce_saca(&P, o, 1000);
    int dcha = 0; for (int i = 0; i < n; i++) if (o[i * 2 + 1]) dcha++;
    CK(dcha == 0, "el balance a la izquierda calla la derecha");
    /* DDA */
    pce_esc(&P, 0x1FE805, 0xFF); pce_esc(&P, 0x1FE804, 0xDF); pce_esc(&P, 0x1FE806, 31); pce_saca(&P, o, 4096); pce_cuadro(&P); n = pce_saca(&P, o, 1000);
    CK(n > 0 && o[0] > 4000 && o[n * 2 - 2] == o[0], "la DDA saca el valor tal cual");
    /* ruido en el canal 5 */
    pce_esc(&P, 0x1FE804, 0x00); pce_esc(&P, 0x1FE800, 4); pce_esc(&P, 0x1FE807, 0x9F); pce_esc(&P, 0x1FE805, 0xFF); pce_esc(&P, 0x1FE804, 0x9F);
    pce_saca(&P, o, 4096); pce_cuadro(&P); n = pce_saca(&P, o, 1000);
    int dist = 0; for (int i = 1; i < n; i++) if (o[i * 2] != o[i * 2 - 2]) dist++;
    CK(dist > 50, "ruido");
}

static void prueba_tarjetas(void)
{
    /* el volcado de America con los bits al reves */
    static uint8_t r[0x4000]; memset(r, 0xEA, sizeof r); r[0x1FFE] = 0x00; r[0x1FFF] = 0xE0;
    static uint8_t rv[0x4000];
    for (int i = 0; i < 0x4000; i++) { uint8_t v = r[i], w = 0; for (int b = 0; b < 8; b++) if (v >> b & 1) w |= (uint8_t)(0x80 >> b); rv[i] = w; }
    CK(!pce_al_reves(r, sizeof r) && pce_al_reves(rv, sizeof rv), "reconoce el volcado al reves");
    memset(&P, 0, sizeof P);
    CK(pce_carga(&P, rv, sizeof rv, -1, "x.pce") == 0 && rv[0] == 0xEA && P.region_us, "lo endereza y es de America");
    /* la cabecera de copiadora de 512 bytes */
    static uint8_t rc[0x2000 + 512]; memset(rc, 0, 512); memcpy(rc + 512, r, 0x2000);
    memset(&P, 0, sizeof P); CK(pce_carga(&P, rc, sizeof rc, -1, "x.pce") == 0 && P.rom_tam == 0x2000 && !P.region_us, "quita la cabecera");
    /* lo que no es una tarjeta */
    static uint8_t malo[0x2000]; memset(malo, 0, sizeof malo); memset(&P, 0, sizeof P);
    CK(pce_carga(&P, malo, sizeof malo, -1, "x.pce") != 0, "sin vector de inicio no carga");
    /* 3 Mbit: 00-1F los primeros 256 KB, 20-3F los 128 KB siguientes dos veces, y 40-7F igual */
    static uint8_t t3[0x60000]; for (uint32_t i = 0; i < sizeof t3; i += 0x2000) memset(t3 + i, (int)(i >> 13), 0x2000);
    t3[0x1FFE] = 0; t3[0x1FFF] = 0xE0;
    memset(&P, 0, sizeof P); CK(pce_carga(&P, t3, sizeof t3, 0, "x.pce") == 0, "carga 3 Mbit");
    CK(pce_lee(&P, 0x1Fu << 13) == 0x1F && pce_lee(&P, 0x20u << 13) == 0x20 && pce_lee(&P, 0x30u << 13) == 0x20 && pce_lee(&P, 0x2Fu << 13) == 0x2F,
       "3 Mbit: el reparto de los bancos");
    CK(pce_lee(&P, 0x40u << 13) == 0x00 && pce_lee(&P, 0x60u << 13) == 0x20, "3 Mbit: 40-7F repite");
    /* una pequena se repite */
    memset(&P, 0, sizeof P); pce_carga(&P, r, sizeof r, 0, "x.pce"); CK(pce_lee(&P, (2u << 13) + 5) == r[5], "256 KB o menos: se repite");
    /* Street Fighter II: 2,5 MB, el banco de 40-7F se elige escribiendo en 1FF0-1FF3 */
    static uint8_t sf[0x280000];
    for (uint32_t i = 0; i < sizeof sf; i += 0x80000) memset(sf + i, (int)(0xA0 + (i >> 19)), 0x80000);
    sf[0x1FFE] = 0; sf[0x1FFF] = 0xE0;
    memset(&P, 0, sizeof P); CK(pce_carga(&P, sf, sizeof sf, 0, "sf2.pce") == 0, "carga 2,5 MB");
    CK(pce_lee(&P, 0x3Fu << 13) == 0xA0 && pce_lee(&P, 0x40u << 13) == 0xA1, "SF2: el banco 0 de la parte alta");
    pce_esc(&P, 0x1FF2, 0); CK(pce_lee(&P, 0x40u << 13) == 0xA3 && pce_lee(&P, 0x7Fu << 13) == 0xA3, "SF2: el banco 2");
    pce_esc(&P, 0x1FF3, 0); CK(pce_lee(&P, 0x50u << 13) == 0xA4, "SF2: el banco 3");
}

/* ---------------------------------------------------------------- la tarjeta de prueba */
static uint8_t T[0x2000 + 512];
static void prueba_rom(const char *ruta)
{
    FILE *f = fopen(ruta, "rb"); if (!f) { CK(0, "abrir la HuCard de prueba"); return; }
    uint32_t n = (uint32_t)fread(T, 1, sizeof T, f); fclose(f);
    memset(&P, 0, sizeof P);
    CK(pce_carga(&P, T, n, -1, ruta) == 0, "carga la HuCard de prueba");
    P.destino = P.pantalla; pce_pon_salida(&P, 48000);
    static int16_t o[4096];
    for (int i = 0; i < 30; i++) { pce_cuadro(&P); pce_saca(&P, o, 2048); }
    CK(P.ram[2] == 30, "una interrupcion de cuadro por cuadro");
    CK(P.ram[4] & 0x20, "lee el estado del video");
    CK(P.ram[3] >= 25 && P.ram[3] <= 29, "el temporizador: cada 128 tics de 1024 ciclos, unas 55 por segundo");
    CK(P.ram[0x21] == 0xF8, "TMA");
    CK(P.ram[0x20] == 0xFF, "SET + ORA");
    CK(P.ram[0x22] == 0x47, "ADC decimal");
    CK(P.ram[0x200] == 0xDE && P.ram[0x203] == 0xEF, "TII");
    CK(P.ancho == 256, "256 de ancho");
    CK(P.pantalla[0] == 0xFF0000 && P.pantalla[5] == 0x0000FF, "el fondo");
    CK(P.pantalla[105 * PCE_ANCHO + 125] == 0x00FF00 && P.pantalla[100 * PCE_ANCHO + 135] == 0x00FF00, "el sprite");
    CK(P.pantalla[99 * PCE_ANCHO + 125] != 0x00FF00 && P.pantalla[105 * PCE_ANCHO + 136] != 0x00FF00, "el sprite acaba donde debe");
    P.botones[0] = PCE_ABAJO | PCE_II; pce_cuadro(&P);
    CK((P.ram[0x10] & 15) == 0x0B && (P.ram[0x11] & 15) == 0x0D, "el programa lee el mando");
    int nn = pce_saca(&P, o, 2048); int cr = 0; for (int i = 1; i < nn; i++) if ((o[i * 2] > 0) != (o[i * 2 - 2] > 0)) cr++;
    CK(nn > 700 && cr > 10 && cr < 20, "el tono de 440 Hz");
    /* partidas guardadas */
    static uint8_t e1[sizeof(struct pce) + 64];
    uint32_t t = pce_estado_guarda(&P, e1, sizeof e1);
    CK(t == pce_estado_tam() && t > 8, "guardar");
    uint8_t c0 = P.ram[2];
    for (int i = 0; i < 5; i++) pce_cuadro(&P);
    CK(pce_estado_carga(&P, e1, t) == 0 && P.ram[2] == c0, "cargar vuelve atras");
    pce_cuadro(&P); CK(P.ram[2] == (uint8_t)(c0 + 1), "y sigue");
    e1[0] ^= 0xFF; CK(pce_estado_carga(&P, e1, t) != 0, "una partida ajena no se carga");
    /* por la ficha */
    CK(EMU_PCE.reconoce("a/b.pce", T, 64, n) == 2, "la ficha reconoce .pce");
    CK(EMU_PCE.reconoce("a/b.sgx", T, 64, n) == 0, "pero no SuperGrafx");
    CK(emu_detecta("x.pce", T, 64, n) == &EMU_PCE, "emu_detecta");
}

int main(int argc, char **argv)
{
    prueba_cpu();
    prueba_video();
    prueba_mando_tempor();
    prueba_sonido();
    prueba_tarjetas();
    if (argc > 1) prueba_rom(argv[1]);
    printf("%s  PC Engine (706): %d comprobaciones, %d fallos\n", fails ? "MAL" : "ok", checks, fails);
    return fails ? 1 : 0;
}
