/* SOMA_1244_MAC_LC: una ROM de prueba para la familia LC de SOMA MAC, propia, sin nada de Apple. Hace con cada aparato lo que haria la de verdad (habla con Egret o con Cuda
 * byte a byte, busca donde esta la memoria, mira que monitor hay, llena colas de sonido, abre su controlador de discos) y deja lo que ve en 3000h. Se coloca donde la
 * placa la espere: por eso todo va relativo a donde se ejecuta. La junta tests/asm/mac_rom_1244.py en tests/mac_rom_1244.dat */
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
#define B(a) (*(volatile u8 *)(a))
#define W(a) (*(volatile u16 *)(a))
#define L(a) (*(volatile u32 *)(a))
#define V1(r) B(0x50F00000 + (r) * 512)
#define RV(r) B(0x50F26000 + (r))
#define ASC 0x50F14000
#define RES 0x3000
struct glob { u32 n, t1, avisos2, vbl, son, asc_n, cuda, ncola, cola[8], libre; };
#define G ((volatile struct glob *)0x2000)
static void dice(u32 v) { L(RES + 4 + 4 * G->n) = v; G->n++; }
__asm__(
"        .section .vec,\"ax\"\n        .long 0x3000, 0x0000000C, 0\n"      /* al encender se ve en el cero */
"inicio: move.w #0x2700,%sr\n lea 0x1F00,%sp\n lea aqui(%pc),%a0\n move.l %a0,%d0\n .short 0x0680\n .globl donde\ndonde: .long 0x40800000\n move.l %d0,%a0\n jmp (%a0)\n"
"aqui:   tst.b (%a0)\n bra.l empieza\n"                                                          /* la primera lectura de su sitio quita la copia del cero */
"        .text\n"
"trampa: movem.l %d1-%d2/%a1-%a2,-(%sp)\n move.l 18(%sp),%a2\n move.w (%a2)+,%d1\n move.l %a2,18(%sp)\n move.l %a0,-(%sp)\n move.l %d0,-(%sp)\n moveq #0,%d2\n move.w %d1,%d2\n move.l %d2,-(%sp)\n bsr.l llamada\n lea 12(%sp),%sp\n move.l 0x1FF0,%a0\n movem.l (%sp)+,%d1-%d2/%a1-%a2\n rte\n"
"int1:   movem.l %d0-%d2/%a0-%a2,-(%sp)\n bsr.l aviso1\n movem.l (%sp)+,%d0-%d2/%a0-%a2\n rte\n"
"int2:   movem.l %d0-%d2/%a0-%a2,-(%sp)\n bsr.l aviso2\n movem.l (%sp)+,%d0-%d2/%a0-%a2\n rte\n"
"mal:    move.l #0xBAD,0x3000\n move.l (%sp),0x3400\n move.l 4(%sp),0x3404\n move.l 0x10(%sp),0x3408\n stop #0x2700\n bra.s mal\n"
"iodone: move.w #1,0x1FF4\n rts\n"
"berr:   move.l 0x1FE8,%sp\n move.l #1,0x1FEC\n movem.l (%sp)+,%d2-%d7/%a2-%a6\n moveq #0,%d0\n rts\n"
"        .globl mira\nmira: move.l 4(%sp),%a0\n movem.l %d2-%d7/%a2-%a6,-(%sp)\n move.l %sp,0x1FE8\n clr.l 0x1FEC\n move.l 8,-(%sp)\n lea berr(%pc),%a1\n move.l %a1,8\n move.b (%a0),%d0\n move.l (%sp)+,8\n movem.l (%sp)+,%d2-%d7/%a2-%a6\n rts\n"
"        .globl llama_drv\nllama_drv: movem.l %d2-%d7/%a2-%a6,-(%sp)\n move.l 48(%sp),%a2\n move.l 52(%sp),%a0\n move.l 56(%sp),%a1\n jsr (%a2)\n movem.l (%sp)+,%d2-%d7/%a2-%a6\n rts\n"
"        .globl v_trampa, v_int1, v_int2, v_mal, v_iodone, v_sony, v_rom\n"
"v_trampa: lea trampa(%pc),%a0\n move.l %a0,%d0\n rts\nv_int1: lea int1(%pc),%a0\n move.l %a0,%d0\n rts\nv_int2: lea int2(%pc),%a0\n move.l %a0,%d0\n rts\nv_mal: lea mal(%pc),%a0\n move.l %a0,%d0\n rts\n"
"v_iodone: lea iodone(%pc),%a0\n move.l %a0,%d0\n rts\nv_sony: lea sony(%pc),%a0\n move.l %a0,%d0\n rts\nv_rom: move.l donde(%pc),%d0\n rts\n"
" .even\nsony: .short 0x4F00,0,0,0, s1-sony,s2-sony,s3-sony,s4-sony,s5-sony\n .byte 5\n .ascii \".Sony\"\n .even\n .space 40\ns1: bra.w mal\ns2: bra.w mal\n .space 400\ns3: bra.w mal\ns4: bra.w mal\ns5: bra.w mal\n");
extern u32 v_trampa(void), v_int1(void), v_int2(void), v_mal(void), v_iodone(void), v_sony(void), v_rom(void); extern u8 mira(u32 a); extern int llama_drv(u32 f, u32 a0, u32 a1);
u32 llamada(u32 t, u32 d0, u32 a0)
{
    L(0x1FF0) = a0;
    if (t == 0xA71E) { u32 p = G->libre; G->libre += (d0 + 3) & ~3u; for (u32 i = 0; i < d0; i++) B(p + i) = 0; L(0x1FF0) = p; return 0; }
    if (t == 0xA04E) { W(a0 + 6) = d0 >> 16; W(a0 + 8) = d0; G->cola[G->ncola++] = a0; return 0; }
    if (t == 0xA033) return 0;
    L(RES) = 0xBAD00000 | t; for (;;) { }
}
void aviso1(void) { u8 f = V1(13) & V1(14) & 0x7F; if (f & 0x40) { (void)V1(4); G->t1++; } if (f & 2) { V1(13) = 2; L(0x16A)++; } if (f & 1) { V1(13) = 1; L(RES) = 0xBAD0CA2; } }
#ifndef OTRA                                                     /* tests/asm/mac_rom_1249.c lleva las suyas */
void aviso2(void) { u8 f = RV(3) & RV(0x13) & 0x7F; G->avisos2++; if (f & 2) { if (!(RV(2) & 0x40)) G->vbl++; RV(2) = 0x40; } if (f & 0x10) { G->asc_n++; G->son |= B(ASC + 0x804); RV(0x13) = 0x10; } }
#endif
static void ticks(u32 n) { u32 t = L(0x16A); while (L(0x16A) - t < n) { } }
/* ---------------------------------------------------------------- Egret y Cuda. Devuelve cuantos bytes; o[0] es el de aviso, que no vale */
static void pausa(void) { for (u32 i = 0; i < 6; i++) (void)V1(0); }
static u8 llega(void) { while (!(V1(13) & 4)) { } return V1(10); }
static int oye(u8 *o, int tope)
{
    int n = 0; V1(11) = 0x0C; while (V1(0) & 8) { } o[n++] = llega();
    if (G->cuda) { V1(0) &= ~0x20; for (;;) { o[n] = llega(); int fin = V1(0) & 8; n++; if (fin || n >= tope) break; V1(0) ^= 0x10; } V1(0) |= 0x30; (void)llega(); return n; }
    V1(0) |= 0x20; for (;;) { o[n] = llega(); int fin = V1(0) & 8; n++; V1(0) |= 0x10; pausa(); if (fin || n >= tope) break; V1(0) &= ~0x10; } V1(0) &= ~0x30; return n;
}
static int manda(const u8 *p, int n, u8 *o, int tope)
{
    while (!(V1(0) & 8)) { } V1(11) = 0x1C;
    if (G->cuda) { V1(10) = p[0]; V1(0) &= ~0x20; for (int i = 1; i <= n; i++) { while (!(V1(13) & 4)) { } if (i == n) break; V1(10) = p[i]; V1(0) ^= 0x10; } V1(11) = 0x0C; (void)V1(10); V1(0) |= 0x30; }
    else { V1(0) |= 0x20; for (int i = 0; i < n; i++) { V1(10) = p[i]; V1(0) |= 0x10; while (!(V1(13) & 4)) { } (void)V1(10); V1(0) &= ~0x10; pausa(); } V1(11) = 0x0C; V1(0) &= ~0x20; }
    return oye(o, tope);
}
static u32 junto(const u8 *o) { return (u32)o[1] << 24 | (u32)o[2] << 16 | (u32)o[3] << 8 | o[4]; }
static int disco(u32 e, u32 pb, u32 dce, int esc, int u, u32 pos, u32 dir, u32 n)
{
    u32 s = v_sony(); W(pb + 6) = esc ? 0xA003 : 0xA002; W(pb + 22) = u; L(pb + 32) = dir; L(pb + 36) = n; W(pb + 44) = 1; L(dce + 16) = pos; W(0x1FF4) = 0; return (short)llama_drv(s + W(s + 8 + e * 2), pb, dce);
}
#ifndef OTRA
void empieza(void)
{
    u32 rom = v_rom(), v8 = (rom & 0xF00000) == 0xA00000, sum = 0; u8 id = V1(1); if (v8) RV(1) = 0xC0;      /* toda la anadida que cabe: se ve lo que haya */
    u32 son = id == 0x80, spice = id == 0x82, eagle = id == 0x93, vasp = !v8 && !son, n = 0x100000;
    u32 dos = 0; if (v8) { L(0x200100) = 0xAA; dos = L(0x200100) != 0xAA; RV(1) = dos ? 0x60 : 0x80; }      /* el banco anadido, de dos o de cuatro */
    for (u32 a = 0x400; a < 0x10000; a += 4) L(a) = 0; for (u32 a = 8; a < 0x400; a += 4) L(a) = v_mal();
    L(0x28) = v_trampa(); L(0x64) = v_int1(); L(0x68) = v_int2(); L(0x8FC) = v_iodone(); G->libre = 0x8000; G->cuda = spice; dice(id);
    { u32 a; for (a = 0x100000; a < 0x800000; a += 0x100000) L(a + 0x500) = 0xA5000000 | a; u32 c = 1; for (a = 0x100000; a < 0x800000 && L(a + 0x500) == (0xA5000000 | a); a += 0x100000) c++; dice(c); }
    (void)mira(0xFEFFFFFF); dice(L(0x1FEC)); (void)mira(0x50F02000); dice(L(0x1FEC)); dice(v8 ? 0 : L(0x5FFFFFFC));
    { u32 k = 0; for (u32 i = 0; i < 0x8000; i += 4) k = k * 5 + L(rom + i); G->son = k; }
    V1(14) = 0x7F; V1(13) = 0x7F; V1(0) = spice ? 0x30 : 0; V1(2) = 0x30; V1(11) = 0x0C; RV(0x13) = 0x7F; RV(0x12) = 0x7F;
    if (spice) { pausa(); V1(0) &= ~0x10; while (V1(0) & 8) { } (void)llega(); V1(0) |= 0x10; while (!(V1(0) & 8)) { } (void)llega(); }      /* con Cuda, ponerse de acuerdo */
    V1(14) = 0x82; __asm__ volatile("move.w #0x2000,%sr");
    /* el reloj, los ajustes y el teclado */
    { u8 o[24]; static const u8 H[2] = { 1, 3 }, E1[7] = { 1, 12, 0, 0x10, 0xCA, 0xFE, 0x42 }, L1[4] = { 1, 7, 0, 0x0F }, L2[4] = { 1, 2, 1, 0x10 }, K[2] = { 0, 0x2F }, N[2] = { 0, 0x5F }, D[2] = { 0, 0x2C }, R1[2] = { 1, 0x63 }; int k;
      k = manda(H, 2, o, 24); dice(k); dice(junto(o + 3)); k = manda(E1, 7, o, 24); dice(k << 16 | o[1] << 8 | o[3]); k = manda(L1, 4, o, 9); dice(k); dice(junto(o + 3)); k = manda(L2, 4, o, 7); dice(junto(o + 3) >> 8);
      k = manda(K, 2, o, 24); dice(k); dice(junto(o + 1)); k = manda(N, 2, o, 24); dice(k << 8 | o[2]); k = manda(D, 2, o, 24); dice(k); dice(junto(o + 1)); (void)manda(R1, 2, o, 24); dice(o[1] << 8 | o[3]);
      static const u8 S3[3] = { 1, 0x1B, 3 }, P1[3] = { 1, 1, 1 }, S0[3] = { 1, 0x1B, 0 }; (void)manda(S3, 3, o, 24); u32 t = L(0x16A); k = oye(o, 24); dice(k << 8 | o[1]); k = oye(o, 24); dice(L(0x16A) - t < 130 && k == 2); (void)manda(S0, 3, o, 24);
      (void)manda(P1, 3, o, 24); L(RES) = 2; k = oye(o, 24); dice(k); dice(junto(o)); dice(o[5]); }      /* la prueba aprieta una tecla */
    /* la pantalla */
    u32 vr = v8 ? 0x50F40000 : 0x60000000;
    if (son) { u32 q[4]; for (int i = 0; i < 4; i++) { static const u8 M[4] = { 7 | 8, 3, 5, 6 }; B(0x50F28002) = i ? M[i] : 8 | 7; q[i] = B(0x50F28002) >> 4 & 7; } dice(q[0] << 12 | q[1] << 8 | q[2] << 4 | q[3]); B(0x50F28000) = q[0] == 7 ? 9 : q[0]; B(0x50F28001) = 3; }
    else { dice(RV(0x10) >> 3 & 7); RV(0x10) = 3; }
    B(0x50F24000) = 10; for (u32 i = 0; i < 4; i++) { B(0x50F24001) = i * 0x11; B(0x50F24001) = 0x80; B(0x50F24001) = 0xFF - i * 0x10; } B(0x50F24000) = 11; dice(B(0x50F24001) << 16 | B(0x50F24001) << 8 | B(0x50F24001));
    u32 fila = eagle ? 64 : vasp ? 2048 : v8 ? 1024 : son && (B(0x50F28000) & 31) == 9 ? 832 : son && (B(0x50F28000) & 31) == 2 ? 512 : 640; if (eagle) { u32 e = 0x9F9A80; for (u32 i = 0; i < 64 * 342; i++) B(e + i) = i & 1 ? 0xFF : 0xF0; } else for (u32 y = 0; y < 384; y++) for (u32 x = 0; x < 512; x++) B(vr + y * fila + x) = 10 + (x >> 4 & 3);
    RV(0x12) = 0xC0; RV(0x13) = 0x82; G->vbl = 0; ticks(30); dice(G->vbl); RV(0x13) = 2;
    /* los discos: el controlador de la ROM ya no se ejecuta, y despues de abrirlo se lee el de SOMA */
    { u32 pb = 0x6100, dc = 0x6300, s = 0; W(dc + 24) = (u16)-5; dice(disco(0, pb, dc, 0, 0, 0, 0, 0)); dice(G->ncola); dice(disco(1, pb, dc, 0, 1, 512, 0x20000, 1024)); for (u32 i = 0; i < 1024; i++) s = s * 3 + B(0x20000 + i); dice(s); dice(L(rom + 4) == 0x0C); }
    /* el sonido: una cola entera y a esperar el aviso de media */
    dice(B(ASC + 0x800)); dice(B(ASC + 0x804)); B(ASC + 0x803) = 0x80; B(ASC + 0x803) = 0; G->son = 0; B(ASC + 0xF09) = 1; B(ASC + 0xF29) = 1; for (u32 i = 0; i < 1000; i++) { B(ASC + i % 1024) = i / 32 % 2 ? 0xF0 : 0x10; B(ASC + 0x400) = 0x80; } B(ASC + 0xF29) = 0; dice(B(ASC + 0x804)); (void)B(ASC + 0x804); RV(0x13) = 0x90; dice(G->asc_n); ticks(3); dice(G->asc_n); dice(G->son);
    /* 24 bits. El LC lo hace con PB3 del segundo VIA; los demas, con la MMU, y eso ya lo prueba el IIcx */
    if (dos) { RV(0) = 0; dice(L(0xC0A00004) == 0x0C); dice(B(0xFFF00000) != 256); L(0x81020000) = 0x77; RV(0) = 8; dice(L(0x20000)); }
    L(0x2AE) = rom; B(0x8CF) = 0xFF; ticks(70); dice(L(0x20C)); L(RES) = 1; ticks(6); dice(L(0x82C)); L(RES) = 0x600D; while (L(RES) == 0x600D) { }
    { u8 o[8]; static const u8 Z[2] = { 1, 0x0A }, Q[2] = { 1, 0x11 }; (void)manda(L(RES) == 3 ? Q : Z, 2, o, 8); L(RES) = 4; for (;;) { } }
}
#endif
