/* SOMA_1226_MAC_IICX: una ROM de prueba para los Mac II de SOMA, propia, sin nada de Apple: hace lo que haria la de verdad con cada aparato y deja lo que ve en 3000h.
 * Lleva una imitacion minima del gestor de ranuras (busca la ROM de la tarjeta, comprueba su suma, saca su controlador y lo abre) y de las llamadas que usan los dos
 * controladores. SOMA_1241_MAC_MAS: vale para el II, el IIx, el SE/30 y el IIcx: mira cual es como la de verdad (PA6 y PB3), y cambia de ranura y de modo de pasar a
 * 24 bits. La junta tests/asm/mac_rom_1226.py en tests/mac_rom_1226.dat */
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
#define B(a) (*(volatile u8 *)(a))
#define W(a) (*(volatile u16 *)(a))
#define L(a) (*(volatile u32 *)(a))
#define V1(r) B(0x50F00000 + (r) * 512)
#define V2(r) B(G->rbv ? 0x50F26000 + ((r) == 0 ? 0 : (r) == 13 ? 3 : (r) == 14 ? 0x13 : (r) == 15 ? 2 : 1) : 0x50F02000 + (r) * 512)      /* SOMA_1242_MAC_IICI: en el IIci, otro chip */
#define ASC 0x50F14000
#define RES 0x3000
struct glob { u32 n, libre, cola[8], ncola, vbl, eventos[8], nev, sr_n, t1_n, sint, slotvbl, asc_n, berr, ran, rbv; u8 sr[64], asc_e; };
#define G ((volatile struct glob *)0x2000)
static void dice(u32 v) { L(RES + 4 + 4 * G->n) = v; G->n++; }
__asm__(
"        .section .vec,\"ax\"\n        .long 0x97221136, inicio, 0\n"
"inicio: move.w #0x2700,%sr\n lea 0x1F00,%sp\n jmp empieza\n"
"        .text\n"
"trampa: movem.l %d1-%d2/%a1-%a2,-(%sp)\n move.l 18(%sp),%a2\n move.w (%a2)+,%d1\n move.l %a2,18(%sp)\n move.l %a0,-(%sp)\n move.l %d0,-(%sp)\n moveq #0,%d2\n move.w %d1,%d2\n move.l %d2,-(%sp)\n jsr llamada\n lea 12(%sp),%sp\n move.l 0x1FF0,%a0\n movem.l (%sp)+,%d1-%d2/%a1-%a2\n rte\n"
"int1:   movem.l %d0-%d2/%a0-%a2,-(%sp)\n jsr aviso1\n movem.l (%sp)+,%d0-%d2/%a0-%a2\n rte\n"
"int2:   movem.l %d0-%d2/%a0-%a2,-(%sp)\n jsr aviso2\n movem.l (%sp)+,%d0-%d2/%a0-%a2\n rte\n"
"mal:    move.l #0xBAD,0x3000\n move.l (%sp),0x3400\n move.l 4(%sp),0x3404\n move.l 0x10(%sp),0x3408\n stop #0x2700\n bra.s mal\n"
"iodone: move.w #1,0x1FF4\n rts\n"
"lineaf: addq.l #6,2(%sp)\n addq.l #1,0x1FDC\n rte\n"
"jvbl:   add.l #1,0x1FE0\n move.l %d0,0x1FE4\n rts\n"
"berr:   move.l 0x1FE8,%sp\n move.l #1,0x1FEC\n movem.l (%sp)+,%d2-%d7/%a2-%a6\n moveq #0,%d0\n rts\n"             /* tira el marco y vuelve a quien miraba, como la ROM de verdad */
"        .globl mira\nmira: move.l 4(%sp),%a0\n movem.l %d2-%d7/%a2-%a6,-(%sp)\n move.l %sp,0x1FE8\n clr.l 0x1FEC\n move.l 8,-(%sp)\n move.l #berr,8\n move.b (%a0),%d0\n move.l (%sp)+,8\n movem.l (%sp)+,%d2-%d7/%a2-%a6\n rts\n"
"        .globl llama_drv\nllama_drv: movem.l %d2-%d7/%a2-%a6,-(%sp)\n move.l 48(%sp),%a2\n move.l 52(%sp),%a0\n move.l 56(%sp),%a1\n jsr (%a2)\n movem.l (%sp)+,%d2-%d7/%a2-%a6\n rts\n"
"        .globl llama_int\nllama_int: movem.l %d2-%d7/%a2-%a6,-(%sp)\n move.l 48(%sp),%a0\n move.l 12(%a0),%a1\n move.l 8(%a0),%a0\n jsr (%a0)\n movem.l (%sp)+,%d2-%d7/%a2-%a6\n rts\n");
extern void trampa(void), int1(void), int2(void), mal(void), iodone(void), jvbl(void), lineaf(void); extern u8 mira(u32 a); extern int llama_drv(u32 f, u32 a0, u32 a1); extern int llama_int(u32 q);
u32 llamada(u32 t, u32 d0, u32 a0)
{
    L(0x1FF0) = a0;
    switch (t) {
    case 0xA71E: { u32 p = G->libre; G->libre += (d0 + 3) & ~3u; for (u32 i = 0; i < d0; i++) B(p + i) = 0; L(0x1FF0) = p; return 0; }
    case 0xA04E: W(a0 + 6) = d0 >> 16; W(a0 + 8) = d0; G->cola[G->ncola++] = a0; return 0;
    case 0xA033: G->vbl = a0; return 0;
    case 0xA02F: G->eventos[G->nev++] = a0 << 16 | (d0 & 0xFFFF); return 0;
    case 0xA075: G->sint = d0 == G->ran ? a0 : 0; return 0;
    case 0xA076: G->sint = 0; return 0;
    default: L(RES) = 0xBAD00000 | t; for (;;) { }
    }
}
void aviso1(void) { u8 f = V1(13) & V1(14) & 0x7F; if (f & 4) G->sr[G->sr_n++ & 63] = V1(10); if (f & 1) V1(13) = 1; if (f & 0x40) { (void)V1(4); G->t1_n++; } if (f & 2) { V1(13) = 2; L(0x16A)++; if (G->vbl && W(G->vbl + 10) && --W(G->vbl + 10) == 0) { register u32 a0 __asm__("a0") = G->vbl; register u32 a1 __asm__("a1") = L(G->vbl + 6); __asm__ volatile("jsr (%%a1)" : "+a"(a0), "+a"(a1) :: "d0", "d1", "d2", "cc", "memory"); } } }
void aviso2(void) { u8 f = V2(13) & V2(14) & 0x7F; if (f & 2) { if (!(V2(15) >> (G->ran - 9) & 1) && G->sint) (void)llama_int(G->sint); V2(13) = 2; } if (f & 16) { G->asc_e |= B(ASC + 0x804); V2(13) = 16; G->asc_n++; } }
static void ticks(u32 n) { u32 t = L(0x16A); while (L(0x16A) - t < n) { } }
static int disco(u32 e, u32 pb, u32 dce, int esc, int u, u32 pos, u32 dir, u32 n)      /* el controlador de la ROM: si se ejecuta el, es que la maquina no lo ha sustituido */
{
    extern u8 sony[]; W(pb + 6) = esc ? 0xA003 : 0xA002; W(pb + 22) = u; L(pb + 32) = dir; L(pb + 36) = n; W(pb + 44) = 1; L(dce + 16) = pos; W(0x1FF4) = 0; int r = (short)llama_drv((u32)sony + W((u32)sony + 8 + e * 2), pb, dce); return r;
}
__asm__("        .text\n .even\n .globl sony\n sony: .short 0x4F00,0,0,0, s1-sony,s1-sony+2,s1-sony+4,s1-sony+6,s1-sony+10\n .byte 5\n .ascii \".Sony\"\n .even\n .space 40\n s1: .short 0x4E71,0x4E71,0x4E71,0x4E71,0x4E71,0x4E71,0x4E71\n jmp mal\n .space 600\n");
static u32 sig(u32 a) { u32 v = L(a) & 0xFFFFFF; if (v & 0x800000) v |= 0xFF000000; return a + v; }      /* a donde apunta una entrada */
static u32 busca(u32 l, u32 id) { for (; B(l) != 0xFF; l += 4) if (B(l) == id) return l; return 0; }
#define ST(e) (V1(0) = (V1(0) & ~0x30) | (e) << 4)
static int adb(u8 c, u8 *o) { int n = 0; u32 a = G->sr_n; V1(11) = 0x1C; V1(10) = c; ST(0); while (G->sr_n == a) { } V1(11) = 0x0C; for (int k = 0; k < 9; k++) { a = G->sr_n; ST(k & 1 ? 2 : 1); while (G->sr_n == a) { } int irq = !(V1(0) & 8); if (irq && k != 1) break; o[n++] = G->sr[(G->sr_n - 1) & 63]; } ST(3); return n; }
void empieza(void)
{
    dice(L(0x40800000) == 0x97221136); for (u32 a = 0x400; a < 0x10000; a += 4) L(a) = 0; for (u32 a = 8; a < 0x400; a += 4) L(a) = (u32)mal;
    L(0x28) = (u32)trampa; L(0x64) = (u32)int1; L(0x68) = (u32)int2; L(0x8FC) = (u32)iodone; L(0xD28) = (u32)jvbl; G->libre = 0x8000; G->n = 0;
    G->rbv = !(V1(1) >> 4 & 1); u32 pa6 = V1(1) >> 6 & 1, pb3 = G->rbv ? 1 : V2(0) >> 3 & 1, se30 = pa6 && !pb3, dos = !pa6 && pb3, S = G->rbv ? 12 : se30 ? 14 : 9, SB = 0xF0000000 | S << 24, fila = se30 ? 64 : 80, mm = se30 ? 128 : 131; G->ran = S; dice(pa6); dice(pb3); V1(2) = 0xF7; V1(0) = 0x34; V1(14) = 0x7F; V1(13) = 0x7F; V2(14) = 0x7F; V2(13) = 0x7F; V1(14) = 0x87; __asm__ volatile("move.w #0x2000,%sr");
    { u32 n = 0x100000; L(0x100) = 0x1234; while (n < 0x8000000 && L(n + 0x100) != 0x1234) n <<= 1; dice(n); if (G->rbv) { L(0x100) = 1; L(0x4000100) = 7; dice(L(0x100) == 1 && L(0x4400100) == 7); (void)mira(0x50F02000); dice(L(0x1FEC)); dice(B(0x50F26010) >> 3 & 7); B(0x50F26012) = 0x80 | 1 << (S - 9); } }
    /* que hay enchufado: la ranura de la pantalla, si; la 10 y un hueco, fallo de bus */
    (void)mira(SB + 0xFFFFFF); dice(L(0x1FEC)); (void)mira(0xFAFFFFFF); dice(L(0x1FEC)); (void)mira(0x58000000); dice(L(0x1FEC));
    /* el gestor de ranuras */
    u32 f = SB + 0xFFFFEC; dice(B(f + 19) == 0x0F && L(f + 14) == 0x5A932BC7 && B(f + 13) == 1); u32 lar = L(f + 4), s = 0; for (u32 i = 0; i < lar; i++) { u32 a = SB + 0x1000000 - lar + i; s = (s << 1 | s >> 31) + (a >= f + 8 && a < f + 12 ? 0 : B(a)); } dice(s == L(f + 8));
    u32 dir = sig(f), pl = sig(busca(dir, 1)), vi = sig(busca(dir, 128)), ini = sig(busca(pl, 34)), se = 0x7000; dice(L(sig(busca(pl, 1)))); dice(L(sig(busca(vi, 1)))); dice(L(busca(pl, 32)) & 0xFFFFFF);
    B(se) = S; (void)llama_drv(ini + 8 + L(ini + 8), se, 0); dice(W(se + 2)); dice(L(SB)); dice(L(SB + fila));      /* gris, a filas alternas: 640 puntos son 80 bytes */
    u32 dd = sig(busca(sig(busca(vi, 4)), 2)), n = L(dd) - 4, d = G->libre; G->libre += n; for (u32 i = 0; i < n; i++) B(d + i) = B(dd + 4 + i); dice(L(d + 18) == 0x132E4469);      /* .Di... */
    u32 dce = 0x6200, pb = 0x6000, p = 0x6400; B(dce + 40) = S; L(dce + 42) = SB; W(dce + 24) = (u16)-50; dice(llama_drv(d + W(d + 8), pb, dce) & 0xFFFF); dice(G->sint != 0);
#define VC(e, cs) (W(pb + 6) = 0xA204 + ((e) == 14), W(pb + 26) = (cs), L(pb + 28) = p, llama_drv(d + W(d + (e)), pb, dce), (u32)(int)(short)W(pb + 16))
    W(p) = mm; W(p + 6) = 0; dice(VC(12, 2)); dice(L(p + 8)); { u32 t = 0x6800; for (u32 i = 0; i < 4; i++) { W(t + i * 8) = i; W(t + i * 8 + 2) = i * 0x1111; W(t + i * 8 + 4) = 0x8000; W(t + i * 8 + 6) = 0xFFFF - i * 0x1000; } L(p) = t; W(p + 4) = se30 ? 0 : 10; W(p + 6) = 3; dice(VC(12, 3)); }
    dice(VC(14, 2)); dice((u32)W(p) << 16 | W(p + 6)); dice(VC(12, 77)); W(p) = se30 ? 129 : 200; dice(VC(12, 2));
    u32 m3 = sig(busca(vi, mm)), vp = sig(busca(m3, 1)); dice((u32)W(vp + 8) << 16 | W(vp + 14)); dice((u32)W(vp + 16) << 16 | W(vp + 36)); if (se30) for (u32 i = 0; i < 64 * 342; i++) B(SB + i) = i & 1 ? 0xFF : 0xF0; else for (u32 y = 0; y < 480; y++) for (u32 x = 0; x < 640; x++) B(SB + y * 640 + x) = 10 + (x >> 4 & 3);
    /* el aviso de cada cuadro */
    V2(14) = 0x82; L(0x1FE0) = 0; ticks(30); dice(L(0x1FE0)); dice(L(0x1FE4)); V2(14) = 2;
    /* los discos, en 32 bits */
    u32 pbd = 0x6100, dc = 0x6300; W(dc + 24) = (u16)-5; dice(disco(0, pbd, dc, 0, 0, 0, 0, 0)); dice(G->ncola); dice(disco(1, pbd, dc, 0, 1, 512, 0x20000, 1024)); s = 0; for (u32 i = 0; i < 1024; i++) s = s * 3 + B(0x20000 + i); dice(s);
    /* 24 bits con la MMU, como el sistema viejo: ocho megas de RAM, la ROM en 800000h, las ranuras y los aparatos arriba. Y un puntero con etiquetas en su byte alto */
    L(0x2C) = (u32)lineaf; L(0x1FDC) = 0; if (dos) { L(0x7710) = 0; __asm__ volatile("pmove 0x7710,%%tc" ::: "memory"); V2(0) = 0; V2(2) = 8; }      /* el II no tiene MMU: lo hace un chip, con PB3 */
    else { u32 t = 0x7800; for (u32 i = 0; i < 16; i++) L(t + i * 4) = (i < 8 ? (G->rbv && i > 3 ? 0x4000000 + (i - 4 << 20) : i << 20) : i == 8 ? 0x40800000 : i == 15 ? 0x50F00000 : 0xF0000000 | i << 24) | 1; static const u32 R[3] = { 0x80000002, 0x7800, 0x80F84500 }; L(0x7700) = R[0]; L(0x7704) = R[1]; L(0x7708) = R[2]; L(0x770C) = 0x40008143 | 0xF0000; L(0x7710) = 0;
      __asm__ volatile("pmove 0x770C,%%tt0\n pmove 0x7700,%%crp\n pmove 0x7708,%%tc" ::: "memory"); }
    dice(L(0x800000)); dice(L(S << 20) == L(0xF000000 | S << 20)); dice(L(0x1FDC)); dice(disco(1, pbd, dc, 0, 1, 1024, 0xC0024000, 512)); s = 0; for (u32 i = 0; i < 512; i++) s = s * 3 + B(0x80024000 + i); dice(s); { int e = B(0xF00000) != 256; dice(e); }
    if (dos) V2(0) = 8; else __asm__ volatile("pmove 0x7710,%%tc" ::: "memory");
    dice(L(SB) == L(0x800000)); L(0x2C) = (u32)mal;      /* ya en 32 bits: 800000h es RAM otra vez, o su copia */
    /* cuentas */
    { double x = 1; __asm__ volatile("fsin.d %1,%0" : "=f"(x) : "m"(x)); dice((u32)(x * 1000000.0)); }
    /* el sonido: una cola entera y a esperar el aviso de media */
    B(ASC + 0x801) = 1; B(ASC + 0x806) = 0xE0; B(ASC + 0x803) = 0x80; B(ASC + 0x803) = 0; V2(14) = 0x90; for (u32 i = 0; i < 1024; i++) { B(ASC + i % 1024) = i / 32 % 2 ? 0xF0 : 0x10; B(ASC + 0x400) = 0x80; } dice(B(ASC + 0x804)); ticks(8); dice(G->asc_n); dice(G->asc_e);
    /* el ADB, como en el SE */
    { u8 o[16]; V1(14) = 0x84; dice(adb(0x2F, o)); dice((u32)o[0] << 8 | o[1]); }
    L(0x2AE) = 0x40800000; B(0x8CF) = 0xFF; L(RES) = 1; ticks(6); dice(L(0x82C)); L(RES) = 0x600D; while (L(RES) == 0x600D) { }
    V2(0) = 0; V2(2) = 4; for (;;) { }                           /* apagar */
}
