/* SOMA_1222_MAC: una ROM de prueba para SOMA MAC, propia, sin nada de Apple: hace lo que haria la de un Mac con cada aparato y deja lo que ve en 3000h. Tiene
 * una imitacion minima de las llamadas del sistema que usa el controlador de discos (_NewPtr, _AddDrive, _VInstall, _PostEvent y jIODone).
 * La junta tests/asm/mac_rom_1222.py en tests/mac_rom_1222.dat */
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
#define B(a) (*(volatile u8 *)(a))
#define W(a) (*(volatile u16 *)(a))
#define L(a) (*(volatile u32 *)(a))
#define VIA(r) B(0xEFE1FE + (r) * 512)
#define RES 0x3000
static u32 *S; 
#define G ((volatile struct glob *)0x2000)
struct glob { u32 n, libre, cola[8], ncola, vbl, eventos[8], nev, sr_n, seg, t1_n, hecho; u8 sr[64]; };
static void dice(u32 v) { L(RES + 4 + 4 * G->n) = v; G->n++; }
__asm__(
"        .section .vec,\"ax\"\n"
"        .long 0x4D1EEEE1, inicio, 0\n"                         /* la suma, que de paso es la pila de arranque; y donde empezar */
"        .globl inicio\n"
"inicio: move.w #0x2700,%sr\n lea 0x1F00,%sp\n jmp empieza\n"
"        .text\n"
"trampa: movem.l %d1-%d2/%a1-%a2,-(%sp)\n move.l 18(%sp),%a2\n move.w (%a2)+,%d1\n move.l %a2,18(%sp)\n move.l %a0,-(%sp)\n move.l %d0,-(%sp)\n moveq #0,%d2\n move.w %d1,%d2\n move.l %d2,-(%sp)\n jsr llamada\n lea 12(%sp),%sp\n move.l 0x1FF0,%a0\n movem.l (%sp)+,%d1-%d2/%a1-%a2\n rte\n"
"via1:   movem.l %d0-%d2/%a0-%a2,-(%sp)\n jsr aviso\n movem.l (%sp)+,%d0-%d2/%a0-%a2\n rte\n"
"mal:    move.l #0xBAD,0x3000\n stop #0x2700\n bra.s mal\n"
"iodone: move.w #1,0x1FF4\n rts\n"                             /* jIODone: d0, el resultado */
);
extern void trampa(void), via1(void), mal(void), iodone(void);
u32 llamada(u32 t, u32 d0, u32 a0)
{
    L(0x1FF0) = a0;
    switch (t) {
    case 0xA71E: { u32 p = G->libre; G->libre += (d0 + 3) & ~3u; for (u32 i = 0; i < d0; i++) B(p + i) = 0; L(0x1FF0) = p; return 0; }
    case 0xA04E: W(a0 + 6) = d0 >> 16; W(a0 + 8) = d0; G->cola[G->ncola++] = a0; return 0;
    case 0xA033: G->vbl = a0; return 0;
    case 0xA02F: G->eventos[G->nev++] = a0 << 16 | (d0 & 0xFFFF); return 0;
    default: L(RES) = 0xBAD00000 | t; for (;;) { }
    }
}
void aviso(void)
{
    u8 f = VIA(13) & VIA(14) & 0x7F;
    if (f & 4) { G->sr[G->sr_n++ & 63] = VIA(10); }
    if (f & 1) { VIA(13) = 1; G->seg++; }
    if (f & 0x40) { (void)VIA(4); G->t1_n++; }
    if (f & 2) {
        VIA(13) = 2; L(0x16A)++;
        if (G->vbl && W(G->vbl + 10) && --W(G->vbl + 10) == 0) { register u32 a0 __asm__("a0") = G->vbl; register u32 a1 __asm__("a1") = L(G->vbl + 6); __asm__ volatile("jsr (%%a1)" : "+a"(a0), "+a"(a1) :: "d0", "d1", "d2", "cc", "memory"); }
    }
}
static void ticks(u32 n) { u32 t = L(0x16A); while (L(0x16A) - t < n) { } }
/* el controlador que deberia llevar la ROM: si se ejecuta el, es que la maquina no lo ha sustituido */
__asm__("        .text\n .even\n sony: .short 0x4F00,0,0,0, s1-sony,s1-sony+2,s1-sony+4,s1-sony+6,s1-sony+8\n .byte 5\n .ascii \".Sony\"\n .even\n s1: .short 0x4E71,0x4E71,0x4E71,0x4E71,0x4E71\n jmp mal\n");
extern u8 sony[];
static int driver(int e, u32 pb, u32 dce)                       /* entrada e, como la llama el gestor de aparatos */
{
    register u32 d0 __asm__("d0") = 0; register u32 a0 __asm__("a0") = pb; register u32 a1 __asm__("a1") = dce; register u32 a2 __asm__("a2") = (u32)sony + W((u32)sony + 8 + e * 2);
    __asm__ volatile("jsr (%%a2)" : "+d"(d0), "+a"(a0), "+a"(a1), "+a"(a2) :: "d1", "d2", "cc", "memory"); return (int)(short)d0;
}
static int es(u32 pb, u32 dce, int esc, int u, u32 pos, u32 dir, u32 n) { W(pb + 6) = esc ? 0xA003 : 0xA002; W(pb + 22) = u; L(pb + 32) = dir; L(pb + 36) = n; W(pb + 44) = 1; L(dce + 16) = pos; W(0x1FF4) = 0; int r = driver(1, pb, dce); return W(0x1FF4) == 1 ? r : -999; }
static int control(u32 pb, u32 dce, int e, int u, int cs) { W(pb + 6) = e == 2 ? 0xA004 : 0xA005; W(pb + 22) = u; W(pb + 26) = cs; W(0x1FF4) = 0; return driver(e, pb, dce); }
/* el reloj, bit a bit */
static void bit(int b) { VIA(0) = (VIA(0) & ~3) | b; VIA(0) |= 2; }
static void manda(u8 v) { for (int i = 7; i >= 0; i--) bit(v >> i & 1); }
static u8 recibe(void) { u8 v = 0; VIA(2) &= ~1; for (int i = 0; i < 8; i++) { VIA(0) &= ~2; VIA(0) |= 2; v = v << 1 | (VIA(0) & 1); } VIA(2) |= 1; return v; }
static void hilo(int e) { VIA(2) |= 7; if (e) VIA(0) &= ~4; else VIA(0) |= 4; }
static u8 rtc_l(u8 c) { hilo(1); manda(c | 0x80); u8 v = recibe(); hilo(0); return v; }
static void rtc_e(u8 c, u8 v) { hilo(1); manda(c); manda(v); hilo(0); }
static u8 rtc_xl(u8 a) { hilo(1); manda(0xB8 | a >> 5); manda((a & 31) << 2); u8 v = recibe(); hilo(0); return v; }
static void rtc_xe(u8 a, u8 v) { hilo(1); manda(0x38 | a >> 5); manda((a & 31) << 2); manda(v); hilo(0); }
static int sr(void) { u32 n = G->sr_n, t = L(0x16A); while (G->sr_n == n) if (L(0x16A) - t > 60) return -1; return G->sr[(G->sr_n - 1) & 63]; }
/* el teclado del Plus */
static int teclado(u8 c) { VIA(11) = 0x1C; u32 n = G->sr_n; VIA(10) = c; while (G->sr_n == n) { } n = G->sr_n; VIA(11) = 0x0C; u32 t = L(0x16A); while (G->sr_n == n) if (L(0x16A) - t > 60) return -1; return G->sr[(G->sr_n - 1) & 63]; }
/* el ADB: manda una orden y recoge lo que conteste */
#define ST(e) (VIA(0) = (VIA(0) & ~0x30) | (e) << 4)
static int adb(u8 c, const u8 *d, int nd, u8 *o)
{
    int n = 0, k; u32 a = G->sr_n; VIA(11) = 0x1C; VIA(10) = c; ST(0); while (G->sr_n == a) { }
    if (nd) { for (k = 0; k < nd; k++) { a = G->sr_n; VIA(10) = d[k]; ST(k & 1 ? 2 : 1); while (G->sr_n == a) { } } VIA(11) = 0x0C; ST(3); return 0; }
    VIA(11) = 0x0C; if ((c & 0x0C) != 0x0C) { ST(3); return 0; }
    for (k = 0; k < 9; k++) { a = G->sr_n; ST(k & 1 ? 2 : 1); while (G->sr_n == a) { } int irq = !(VIA(0) & 8); if (irq && k != 1) break; o[n++] = G->sr[(G->sr_n - 1) & 63]; }
    ST(3); return n;
}
void empieza(void)
{
    if (!(VIA(3) & 0x10)) { VIA(1) = 0x6F; VIA(3) = 0x7F; }        /* fuera la ROM del cero (en el Plus; en los otros ya se ha quitado) */
    S = 0; for (u32 a = 0x400; a < 0x10000; a += 4) L(a) = 0;
    for (u32 a = 8; a < 0x400; a += 4) L(a) = (u32)mal;
    L(0x28) = (u32)trampa; L(0x64) = (u32)via1; L(0x8FC) = (u32)iodone; G->libre = 0x8000;
    VIA(2) = 0x87; VIA(0) = 0x04; int viejo = B(0x400008) == 1, plus = viejo || B(0x400008) == 0; u32 alto = 0x400000;      /* SOMA_1241_MAC_MAS: 1, el 128K y el 512K */
    if (!plus) { VIA(2) = 0xF7; VIA(0) = 0x34; }
    VIA(14) = 0x7F; VIA(13) = 0x7F; VIA(14) = 0x87; __asm__ volatile("move.w #0x2000,%sr");
    dice(0x1222); 
    /* memoria: cuanta hay, por donde se repite */
    { u32 n = 0x20000; W(0x100) = 0x1234; while (n < 0x400000 && W(n + 0x100) != 0x1234) n <<= 1; W(0x100) = 0x4321; if (n < 0x400000 && W(n + 0x100) != 0x4321) n = 0; alto = n; dice(n); }
    /* temporizador 1: 7833 cuentas son 10 ms; en 30 barridos (0,4988 s), unas 49 */
    VIA(11) = 0x40; VIA(4) = 7831 & 255; VIA(14) = 0xC0; ticks(1); VIA(5) = 7831 >> 8; G->t1_n = 0; ticks(30); dice(G->t1_n); VIA(14) = 0x40; VIA(11) = 0;
    /* el dos, a mano */
    { VIA(8) = 0xFF; VIA(9) = 0x3F; u32 k = 0; while (!(VIA(13) & 0x20)) k++; dice(k); (void)VIA(8); dice(VIA(13) & 0x20); }
    /* el reloj */
    rtc_e(0x35, 0); { u8 a = rtc_l(1), b = rtc_l(5), c = rtc_l(9), d = rtc_l(13); dice((u32)d << 24 | (u32)c << 16 | (u32)b << 8 | a); } rtc_e(0x41 + (5 << 2), 0x5A); rtc_e(0x21 + (2 << 2), 0xA5); rtc_xe(0x9C, 0x77); dice((u32)rtc_l(0x41 + (5 << 2)) << 16 | (u32)rtc_l(0x21 + (2 << 2)) << 8 | rtc_xl(0x9C)); dice((u32)rtc_xl(0x15) << 8 | rtc_xl(0x0A)); rtc_e(0x35, 0x80); rtc_e(0x41, 0x99); dice(rtc_l(0x41));
    /* los discos */
    u32 pb = 0x6000, dce = 0x6100; W(dce + 24) = (u16)-5; dice(driver(0, pb, dce)); dice(G->ncola); if (viejo) { for (u32 i = 0; i < 2; i++) dice((u32)B(G->cola[i] - 3) << 24 | W(G->cola[i] + 12)); dice(es(pb, dce, 0, 1, 512, 0x12000, 1024)); u32 s = 0; for (u32 i = 0; i < 1024; i++) s = s * 3 + B(0x12000 + i); dice(s); dice(es(pb, dce, 0, 2, 0, 0x12000, 512)); dice(es(pb, dce, 0, 4, 0, 0x12000, 512)); dice(control(pb, dce, 3, 1, 8)); goto teclas; }
     for (u32 i = 0; i < 6; i++) dice((u32)B(G->cola[i] - 3) << 24 | (u32)W(G->cola[i] + 4) << 20 | (u32)W(G->cola[i] + 6) << 16 | W(G->cola[i] + 12));
    dice(L(0x134) != 0); dice(es(pb, dce, 0, 1, 0, 0x20000, 1024)); dice(L(pb + 40)); dice(L(dce + 16)); { u32 s = 0; for (u32 i = 0; i < 1024; i++) s = s * 3 + B(0x20000 + i); dice(s); }
    for (u32 i = 0; i < 1024; i++) B(0x30000 + i) = i * 5; dice(es(pb, dce, 1, 4, 512 * 7, 0x30000, 1024)); dice(es(pb, dce, 0, 4, 512 * 6, 0x20000, 512 * 200)); { u32 s = 0; for (u32 i = 0; i < 1024; i++) s += B(0x20200 + i) != (u8)(i * 5); dice(s); }
    dice(es(pb, dce, 0, 2, 0, 0x20000, 512)); dice(es(pb, dce, 0, 1, 512 * 1600, 0x20000, 512)); dice(es(pb, dce, 1, 5, 0, 0x20000, 512)); dice(es(pb, dce, 0, 9, 0, 0x20000, 512));
    dice(control(pb, dce, 3, 1, 8)); dice(L(pb + 30)); dice(control(pb, dce, 2, 1, 65)); dice(control(pb, dce, 2, 1, 7)); dice(es(pb, dce, 0, 1, 0, 0x20000, 512)); W(pb + 6) = 0xA205; W(0x1FF4) = 0; W(pb + 26) = 99; W(pb + 16) = 1; driver(3, pb, dce); dice((u32)W(0x1FF4) << 16 | W(pb + 16));
    L(RES) = 1; { u32 t = L(0x16A); while (!G->nev && L(0x16A) - t < 200) { } } dice(G->eventos[0]); dice(es(pb, dce, 0, 2, 0, 0x20000, 512));      /* la prueba mete un disco */
    /* el teclado y el raton */
teclas:
    L(RES) = 2; ticks(4);
    if (plus) { dice(teclado(0x16)); dice(teclado(0x36)); for (int i = 0; i < 8; i++) dice(teclado(0x10)); dice(teclado(0x14)); }
    else {
        u8 o[16]; u8 d[2]; (void)adb(0, 0, 0, o); dice(adb(0x2F, 0, 0, o)); dice((u32)o[0] << 8 | o[1]); dice(adb(0x3F, 0, 0, o)); dice((u32)o[0] << 8 | o[1]); dice(adb(0x4F, 0, 0, o));
        d[0] = 0x69; d[1] = 0xFE; (void)adb(0x2B, d, 2, o); dice(adb(0x9F, 0, 0, o)); dice(adb(0x2F, 0, 0, o)); d[0] = 0x62; (void)adb(0x9B, d, 2, o); dice(adb(0x2F, 0, 0, o));
        for (int i = 0; i < 3; i++) { int k = adb(0x2C, 0, 0, o); dice((u32)k << 16 | (k ? (u32)o[0] << 8 | o[1] : 0)); }
        L(RES) = 3; G->sr_n = 0; { int v = sr(); dice(v); int irq = !(VIA(0) & 8); dice(irq); u32 a = G->sr_n; ST(1); while (G->sr_n == a) { } u8 x = G->sr[(G->sr_n - 1) & 63]; a = G->sr_n; ST(2); while (G->sr_n == a) { } u8 y = G->sr[(G->sr_n - 1) & 63]; a = G->sr_n; ST(1); while (G->sr_n == a) { } dice((u32)x << 8 | y); dice(!(VIA(0) & 8)); ST(3); }      /* sola, sin preguntar */
    }
    /* la pantalla y el sonido: un dibujo y un tono; y el puntero en la memoria baja */
    { u32 v = alto - 0x5900; for (u32 y = 0; y < 342; y++) for (u32 x = 0; x < 64; x++) B(v + y * 64 + x) = (y & 8) ? 0xF0 : 0x0F; for (u32 i = 0; i < 370; i++) B(alto - 0x300 + i * 2) = (i / 37) & 1 ? 0xFF : 1; VIA(1) |= 7; VIA(0) &= ~0x80; }
    L(0x2AE) = 0x400000; B(0x8CF) = 0xFF; L(RES) = 4; ticks(6); dice(L(0x82C)); dice(B(0x8CE)); dice(G->seg > 0); L(RES) = 0x600D; for (;;) { }
}
