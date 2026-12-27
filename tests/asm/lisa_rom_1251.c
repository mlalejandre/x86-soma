/* SOMA_1251_LISA: la ROM de prueba del Lisa, propia: hace a sus chips lo mismo que les hace la de verdad (medir el retorno de la pantalla, leer el numero de serie al compas, mandar ordenes al COPS, leer y
 * escribir el disquete y el ProFile, forzar un error de paridad) y deja lo que ve en 1000h, para tests/test_lisa_1251.c. La junta tests/asm/lisa_rom_1251.py */
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
#define B(a) (*(volatile u8 *)(a))
#define W(a) (*(volatile u16 *)(a))
#define L(a) (*(volatile u32 *)(a))
#define K(r) B(0xFCDD81 + (r) * 2)
#define P(r) B(0xFCD901 + (r) * 8)
#define F(n) B(0xFCC001 + (n) * 2)
#define R ((volatile u32 *)0x1000)
#define NOP __asm__ volatile ("nop")
u32 __umodsi3(u32 a, u32 b) { u32 r = 0; for (u32 i = 0; i < 32; i++) { r = r << 1 | a >> 31; a <<= 1; if (r >= b) r -= b; } return r; }      /* la de gcc es del 68020 */
u32 __mulsi3(u32 a, u32 b) { u32 r = 0; for (; b; b >>= 1, a <<= 1) if (b & 1) r += a; return r; }
extern u16 fallo[8]; extern u32 vuelve; void prueba(void);
__asm__ (".section .vec,\"ax\"\n .long 0xF000, inicio\n .rept 62\n .long 0\n .endr\n"
    "inicio: move.w #0x2700,%sr\n moveq #0,%d0\n lea 0x8000,%a0\n lea 0x8008,%a1\n"
    "1: move.l %d0,%d1\n lsl.l #8,%d1\n move.w %d1,(%a1)\n move.w #0x700,(%a0)\n cmp.w #16,%d0\n jlt 2f\n move.w #0xC00,(%a0)\n"
    "2: cmp.w #126,%d0\n jne 3f\n move.w #0x900,(%a0)\n clr.w (%a1)\n 3: cmp.w #127,%d0\n jne 4f\n move.w #0xF00,(%a0)\n clr.w (%a1)\n"
    "4: add.l #0x20000,%a0\n add.l #0x20000,%a1\n addq.l #1,%d0\n cmp.w #128,%d0\n jne 1b\n"
    " clr.w 0xFCE012\n lea 0xF000,%sp\n jmp prueba\n"
    ".globl salta, bur, nmih, irqh, serieh, usu\n"
    "salta: movem.l %d2-%d7/%a2-%a6,-(%sp)\n move.l %sp,vuelve\n move.l 48(%sp),%a0\n move.l 52(%sp),%a1\n jsr (%a0)\n movem.l (%sp)+,%d2-%d7/%a2-%a6\n rts\n"      /* salta(f, a): llama a f con a en A1; un fallo de bus vuelve aqui */
    "bur: move.l %a0,-(%sp)\n lea fallo,%a0\n move.l 4(%sp),(%a0)+\n move.l 8(%sp),(%a0)+\n move.l 12(%sp),(%a0)+\n move.w 16(%sp),(%a0)+\n move.l %sp,(%a0)\n addq.w #1,cuenta\n move.l vuelve,%sp\n movem.l (%sp)+,%d2-%d7/%a2-%a6\n rts\n"
    "nmih: addq.w #1,nm\n move.w 0xFCF800,nmst\n move.w 0xFCF000,nmdi\n clr.w 0xFCE01C\n rte\n"
    "irqh: addq.w #1,ir1\n clr.w 0xFCE018\n clr.w 0xFCE01A\n move.b #0xFF,0xFCC003\n move.b #0x85,0xFCC001\n rte\n"
    ".globl lee7\n"      /* siete veces, ocho palabras seguidas del registro que lleva el bit de serie: una vuelta son 256 ciclos, una linea y ocho bits */
    "lee7: move.l 4(%sp),%a0\n movem.l %d2-%d7/%a3/%a6,-(%sp)\n move.l %a0,%a3\n lea 0xFE8000,%a1\n link %a6,#-8\n moveq #7,%d0\n move.l %d0,-4(%a6)\n"
    "1: movem.w (%a1),%d0-%d7\n movem.w %d0-%d7,(%a3)\n addq.l #8,%a3\n addq.l #8,%a3\n nop\n moveq #8,%d0\n subq.l #1,-4(%a6)\n 2: dble %d0,2b\n jgt 1b\n unlk %a6\n movem.l (%sp)+,%d2-%d7/%a3/%a6\n rts\n"
    ".globl espera\n espera: move.l 4(%sp),%d0\n 1: subq.l #1,%d0\n jne 1b\n rts\n"
    ".globl f_tst, f_jsr, f_link, f_lee, f_esc, f_rts\n f_tst: tst.w 0x10(%a1)\n rts\n f_jsr: jsr 0x40000\n nop\n rts\n f_link: move.l %a1,%sp\n link %a6,#-4\n f_lee: move.w (%a1),%d0\n rts\n f_esc: move.w %d0,(%a1)\n rts\n f_rts: move.l %a1,-(%sp)\n rts\n"
    ".globl a_usuario\n a_usuario: movem.l %d2-%d7/%a2-%a6,-(%sp)\n move.l %sp,vuelve\n move.l #trampa,0x80\n lea 0x1F00,%a0\n move.l %a0,%usp\n move.l 48(%sp),-(%sp)\n move.w #0,-(%sp)\n rte\n trampa: move.l vuelve,%sp\n movem.l (%sp)+,%d2-%d7/%a2-%a6\n rts\n"
    ".globl u_cod, u_fin\n u_cod: move.w 0x3000,%d0\n move.w %d0,0x3002\n move.w #0x1234,0x5000\n trap #0\n u_fin:\n .previous\n");
u16 fallo[8], cuenta, nm, nmst, nmdi, ir1; u32 vuelve; static u16 mues[2][64]; static u8 ser[28];
void salta(void *f, u32 a); void bur(void); void nmih(void); void irqh(void); void lee7(u16 *b); void espera(u32 n); void f_tst(void); void f_jsr(void); void f_lee(void); void f_esc(void); void f_rts(void); void f_link(void); void a_usuario(u32 pc); extern u16 u_cod[], u_fin[];
static int serie(void (*lee7)(u16 *))
{
    W(0xFCE018) = 0; W(0xFCE01A) = 0; while (B(0xFCF801) & 4) { }
    lee7(mues[0]); W(0xFCE018) = 0; espera(103); lee7(mues[1]); u32 s = 0;      /* unas nueve lineas entre medias */
    for (u32 b = 0; b < 2; b++) {
        u32 i, v = 0; for (i = 0; i < 112 && (v & 255) != 255; i++) v = v << 1 | mues[b][i % 56] >> 15;
        if ((v & 255) != 255) return 0;
        for (u32 k = 0; k < 14; k++) { v = 0; for (u32 j = 0; j < 4; j++) v = v << 1 | mues[b][(i - 8 + k * 4 + j) % 56] >> 15; ser[b * 14 + k] = v; }
    }
    for (u32 i = 0; i < 24; i++) s += ser[i];
    return s + ser[27] - 60 == ser[24] * 100u + ser[25] * 10u + ser[26];
}
static int cops(u8 c) { u32 n; K(15) = c; for (n = 1562; n && (K(0) & 0x40); n--) { } if (!n) return -1; for (n = 1562; n && (K(0) & 0x40); n--) { } K(3) = 0xFF; for (n = 1562; n && !(K(0) & 0x40); n--) { } espera(10); K(3) = 0; K(14) = 0x82; return n ? 0 : -1; }
static int tecla(u32 n) { while (n--) if (K(13) & 2) return K(1); return -1; }
static int f_orden(u8 o) { u32 n = 200000; F(0) = o; while (F(0) && --n) { } return n ? 0 : -1; }
static int f_rwts(u8 c, u8 pista, u8 sec) { u32 n; F(2) = 0x80; F(3) = 0; F(4) = sec; F(5) = pista; F(1) = c; if (f_orden(0x81)) return 0x100; for (n = 400000; n && !(K(0) & 0x10); n--) { } if (!n) return 0x101; u8 e = F(8); F(1) = 0xFF; f_orden(0x85); F(1) = 0xCC; f_orden(0x85); return K(0) & 0x10 ? 0x102 : e; }
static int bsy(int v) { u32 n = 900000; while (n-- && (P(0) >> 1 & 1) != v) { } return n == ~0u; }
static int pf_pide(u8 q) { u8 r; P(0) &= 0xEF; P(3) = 0; if (bsy(0)) return -1; r = P(15); P(0) &= 0xE7; P(3) = 0xFF; P(15) = r == q ? 0x55 : 0; P(0) |= 0x10; if (r != q) { bsy(1); P(3) = 0; P(0) |= 8; return r; } return 0; }
static int pf(int o, u32 n, u8 *b)      /* 532 bytes: 20 de etiqueta y 512 */
{
    u32 s = 0; int e; if ((e = pf_pide(1))) return e; if (bsy(1)) return -2; P(0) &= 0xF7; P(3) = 0xFF; P(1) = o; P(1) = n >> 16; P(1) = n >> 8; P(1) = n; P(1) = 10; P(1) = 3; P(0) |= 8; P(3) = 0;
    if ((e = pf_pide(o + 2))) return 256 + e; if (bsy(1)) return -3;
    if (o) { P(0) &= 0xF7; P(3) = 0xFF; for (u32 i = 0; i < 532; i++) P(1) = b[i]; if ((e = pf_pide(6))) return 512 + e; if (bsy(1)) return -4; }
    P(3) = 0; P(0) |= 8; for (u32 i = 0; i < 4; i++) s = s << 8 | P(1); if (!o) for (u32 i = 0; i < 532; i++) b[i] = P(1); return s ? 0x400 : 0;
}
void prueba(void)
{
    u32 n = 0; u8 *z = (u8 *)0x20000; L(8) = (u32)bur; L(0x7C) = (u32)nmih; L(0x64) = (u32)irqh; for (u32 i = 0; i < 64; i++) R[i] = 0; cuenta = nm = ir1 = 0;
    R[0] = 0x4C495341; W(0xFCE800) = 0x0E00;                      /* la pantalla, en 70000 */
    for (u32 y = 0; y < 364; y++) for (u32 x = 0; x < 45; x++) ((volatile u16 *)0x70000)[y * 45 + x] = y & 1 ? 0xAAAA : x & 1 ? 0xFFFF : 0;
    /* el retorno de la pantalla */
    W(0xFCE018) = 0; W(0xFCE01A) = 0; for (n = 0; n < 3572 && (B(0xFCF801) & 4); n++) { } W(0xFCE018) = 0; W(0xFCE01A) = 0; R[1] = n < 3572 && (B(0xFCF801) & 4);
    R[2] = serie(lee7); for (u32 i = 0; i < 64; i++) ((u16 *)0xB0000)[i] = ((u16 *)lee7)[i];
    R[43] = serie((void (*)(u16 *))0xB0000);      /* y desde la memoria, como lo leen los programas */
    for (u32 i = 0; i < 28; i++) B(0x1100 + i) = ser[i];
    /* el contraste, los temporizadores y el COPS */
    P(2) = 0x84; P(0) = 4; P(3) = 0xFF; P(1) = 0x80; P(0) = 0x84; P(3) = 0;
    K(6) = 0x5A; K(7) = 0xA5; R[3] = K(6) == 0x5A && K(7) == 0xA5; K(4) = 100; K(5) = 0; for (n = 0; n < 1000 && !(K(13) & 0x40); n++) { } R[4] = n > 3 && n < 1000;
    K(11) = 1; K(12) = 9; K(14) = 0x7F; K(13) = 0x7F; K(0) = 0xA0; K(2) = 0xAE; K(2) |= 1; espera(3000); K(0) |= 1; for (n = 0; n < 8; n++) { int c = tecla(60000); if (c < 0) break; B(0x1120 + n) = c; } R[5] = n;
    R[6] = cops(0) | cops(0x70) | cops(0x50) | cops(0x60); cops(2); for (n = 0; n < 7; n++) B(0x1130 + n) = tecla(5000);
    cops(0x2C); { static const u8 H[16] = { 0, 0, 0, 0, 0, 4, 1, 2, 3, 2, 1, 5, 4, 3, 2, 0 }; for (n = 0; n < 16; n++) cops(0x10 | H[n]); } cops(0x25); cops(2); for (n = 0; n < 7; n++) B(0x1140 + n) = tecla(5000);
    /* el puerto serie, hablando solo */
    { volatile u8 *c = (u8 *)0xFCD243; u32 bien = 0; c[0] = 9; c[0] = 0xC0; for (u32 i = 0; i < 256; i++) { c[0] = 2; c[0] = i; c[0] = 2; bien += c[0] == i; } c = (u8 *)0xFCD241; c[0] = 14; c[0] = 0x13; for (u32 i = 0; i < 256; i++) { while (!(c[0] & 4)) { } c[4] = i; for (n = 99; n && !(c[0] & 1); n--) { } bien += c[4] == i; } R[7] = bien; }
    /* un error de paridad a proposito */
    W(0xFCE01C) = 0; W(0xFCE006) = 0; W(0x30300) = 0x1FF; W(0xFCE004) = 0; W(0xFCE01E) = 0; (void)W(0x30300); NOP; NOP; R[8] = nm; R[9] = nmst; R[10] = nmdi; W(0x30300) = 0; W(0xFCE01E) = 0; (void)W(0x30300); R[11] = nm;
    /* la MMU: una ranura vacia, una pila corta, solo leer, y saltar a donde no hay nada */
#define GUARDA(k) { for (u32 i = 0; i < 9; i++) W(0x1200 + (k) * 32 + i * 2) = fallo[i]; fallo[0] = 0; }
    W(0xFCE010) = 0; W(0x48000) = 0xC00; W(0x68008) = 0x300; W(0x68000) = 0x603; W(0x88008) = 0x400; W(0x88000) = 0x500 | 0xF0; W(0xFCE012) = 0;      /* 2: nada; 3: pila de cuatro paginas; 4: solo leer, 16 paginas */
    salta(f_lee, 0xFC0000); GUARDA(0) salta(f_tst, 0x7F000); GUARDA(1) salta(f_tst, 0x7F7F0); GUARDA(2) salta(f_lee, 0x80000); GUARDA(3) salta(f_esc, 0x80000); GUARDA(4) salta(f_lee, 0x82000); GUARDA(5) salta(f_jsr, 0); GUARDA(6) salta(f_rts, 0x40100); GUARDA(7) salta(f_lee, 0x7F801 & ~1); GUARDA(8) R[12] = cuenta;
    /* un programa de usuario en el contexto 1: su direccion 0 es otra, y la 4000 no la puede escribir */
    for (u16 *p = u_cod, *q = (u16 *)0xA0100; p < u_fin; ) *q++ = *p++;
    W(0xA3000) = 0xBEEF; W(0xFCE010) = 0; W(0xFCE00A) = 0; W(0x8008) = 0x500; W(0x8000) = 0x700 | 0xE0; W(0xFCE012) = 0; a_usuario(0x100); GUARDA(9) W(0xFCE010) = 0; W(0x8000) = 0x500 | 0xE0; W(0xFCE012) = 0; R[13] = W(0xA3002) | (u32)W(0xA5000) << 16; W(0xA3002) = 0; a_usuario(0x100); GUARDA(10) W(0xFCE008) = 0; R[14] = W(0xA3002); R[15] = cuenta;
    __asm__ volatile ("move.w #0x2700,%sr");
    /* el disquete */
    R[16] = B(0xFCC031) | F(0xB) << 8; P(2) &= 0xBF; R[17] = P(0) >> 6 & 1; F(1) = 0x88; f_orden(0x86); F(1) = 0xFF; f_orden(0x85); K(2) &= 0xEF; R[18] = F(0x20); R[19] = f_rwts(0, 0, 0); for (n = 0; n < 12; n++) B(0x1160 + n) = F(0x1F4 + n); for (n = 0; n < 512; n++) z[n] = F(0x200 + n); R[20] = L(z);
    R[21] = f_rwts(0, 79, 7); R[22] = F(0x200) << 8 | F(0x3FF); R[23] = f_rwts(0, 20, 11); R[24] = f_rwts(0, 80, 0);
    for (n = 0; n < 12; n++) F(0x1F4 + n) = 0xC0 + n; for (n = 0; n < 512; n++) F(0x200 + n) = n * 3; R[25] = f_rwts(1, 17, 3); for (n = 0; n < 524; n++) F(0x1F4 + n) = 0; R[26] = f_rwts(0, 17, 3); R[27] = F(0x1F4 + 11) << 8 | F(0x200 + 5);
    /* el ProFile */
    P(12) = 0x6B; K(0) |= 0xA0; P(3) = 0; P(0) |= 0x18; P(0) &= 0xFB; P(2) = 0x1C; R[28] = P(0) & 1; R[29] = pf(0, 0, z); R[30] = L(z + 4); R[31] = L(z + 20); R[32] = pf(0, 0xFFFFFF, z); for (n = 0; n < 32; n++) B(0x1180 + n) = z[n];
    for (n = 0; n < 532; n++) z[n] = n * 5 + 1; R[33] = pf(1, 77, z); for (n = 0; n < 532; n++) z[n] = 0; R[34] = pf(2, 78, z); R[35] = pf(0, 77, z); for (R[36] = 0, n = 0; n < 532; n++) R[36] += z[n] == (u8)(n * 5 + 1); R[37] = pf(0, 0x100000, z);
    R[38] = f_rwts(2, 0, 0); R[39] = F(0x20);
    /* y a mover el raton, con el retorno por interrupcion y un pitido */
    K(8) = 0x60; K(0) |= 0xE; K(11) = 0x11; K(10) = 0x0F; cops(0x7C); K(14) = 0x7F; R[40] = 0x46494E; u8 *q = (u8 *)0x2000; __asm__ volatile ("move.w #0x2000,%sr"); W(0xFCE01A) = 0;
    for (;;) { int c = tecla(100); if (c >= 0 && q < (u8 *)0x2800) { *q++ = c; R[41]++; } R[42] = ir1; if (B(0x2900)) { cops(0x21); for (;;) { } } }
}
