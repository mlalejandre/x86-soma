/* SOMA_1249_MAC_QUADRA: una ROM de prueba para los Mac del 68040 de SOMA MAC, propia, sin nada de Apple: la de la familia LC (mac_rom_1244.c, de donde salen el arranque, Cuda y los
 * discos) con lo que cambia en estas placas: el segundo VIA, DAFB o Valkyrie, el SCSI vacio, las ranuras, el sonido por orejas y la MMU del 68040. La junta mac_rom_1244.py */
#define OTRA
#include "mac_rom_1244.c"
#define V2(r) B(0x50F02000 + (r) * 512)
#define S96(r) B(0x50F10000 + (r) * 16)
#define DA(o) L(0xF9800000 + (o))
#define VK(o) B(0x50F2A000 + (o))
#define ID (*(volatile u32 *)0x1FE0)
static int valk(void) { return (ID >> 4 & 15) == 5; } static int jr(void) { return ID == 0xA55A2221; }
static void da(u32 o, u32 v) { if (jr() && o < 0x200) L(0x5000E07C) = v >> 6 & 63; DA(o) = jr() && o < 0x200 ? v & 63 : v; }
static u32 dal(u32 o) { u32 v = DA(o); return jr() && o < 0x200 ? v | L(0x5000E07C) << 6 : v; }
void aviso2(void)
{
    u8 f = V2(13) & V2(14) & 0x7F; G->avisos2++; V2(13) = f;
    if (f & 2) { if (!(V2(1) & 0x40)) G->vbl++; if (valk()) VK(0x10) = 1; else da(0x114, 0); if (!(V2(1) & 0x40)) L(RES) = 0xBAD0111; }
    if (f & 0x10) { G->asc_n++; G->son |= B(ASC + 0x804); V2(14) = 0x10; }
}
void empieza(void)
{
    u32 n; for (u32 a = 0x400; a < 0x10000; a += 4) L(a) = 0; for (u32 a = 8; a < 0x400; a += 4) L(a) = v_mal();
    L(0x28) = v_trampa(); L(0x64) = v_int1(); L(0x68) = v_int2(); L(0x8FC) = v_iodone(); G->libre = 0x8000; ID = L(0x5FFFFFFC); u32 dj = ID == 0xA55A2BAD; G->cuda = !dj;
    dice(ID); dice(V1(1)); { u32 a, c = 0; for (a = 0; a < 0x8000000; a += 0x400000) L(a + 0xFFF0) = 0xA5000000 | a; for (a = 0; a < 0x8000000 && L(a + 0xFFF0) == (0xA5000000 | a); a += 0x400000) c++; dice(c); }
    (void)mira(0xFCFFFFFF); dice(L(0x1FEC)); (void)mira(0xF9FFFFFF); dice(L(0x1FEC)); (void)mira(0x51000000); dice(L(0x1FEC));
    V1(14) = 0x7F; V1(13) = 0x7F; V1(0) = 0x30; V1(2) = 0x30; V1(11) = 0x0C; V2(14) = 0x7F; V2(13) = 0x7F;
    if (!dj) { pausa(); V1(0) &= ~0x10; while (V1(0) & 8) { } (void)llega(); V1(0) |= 0x10; while (!(V1(0) & 8)) { } (void)llega(); }
    V1(14) = 0x82; __asm__ volatile("move.w #0x2000,%sr");
    if (!dj) { u8 o[24]; static const u8 H[2] = { 1, 3 }, E1[7] = { 1, 12, 0, 0x10, 0xCA, 0xFE, 0x42 }, K[2] = { 0, 0x2F }; int k; k = manda(H, 2, o, 24); dice(k); dice(junto(o + 3)); (void)manda(E1, 7, o, 24); k = manda(K, 2, o, 24); dice(k); dice(junto(o + 1)); }
    else { dice(V1(0) & 8); dice(0); dice(0); dice(0); }
    /* que monitor hay, y la pantalla como la pondria su controlador */
    { u32 q[4]; static const u8 T[4] = { 0, 4, 2, 1 }; for (int i = 0; i < 4; i++) { if (valk()) { VK(0x1C) = T[i]; q[i] = VK(0x1C) >> 4 & 7; } else { da(0x1C, T[i] ^ 7); q[i] = dal(0x1C) & 7 ^ 7; } } n = q[0] << 12 | q[1] << 8 | q[2] << 4 | q[3]; dice(n); }
    u32 w = n == 0x6666 ? 640 : n == 0x2222 ? 512 : (n & 0xF00) == 0x600 ? 832 : 1024, h = w == 640 ? 480 : w == 512 ? 384 : w == 832 ? 624 : 768, vr = 0xF9000000, fila = w, dac = valk() ? 0x50F24000 : 0;
    if (valk()) { VK(0) = 0x80; VK(4) = 3; VK(0) = w == 640 ? 6 : w == 512 ? 2 : 9; vr += 0x1000; }
    else {
        da(0x100, 1); da(0, 2); da(4, 3); vr += 2 * 512 + 3 * 32; fila = 1024; da(8, 256); da(0x140, 100); da(0x144, 100 + w / 2); da(0x15C, 80); da(0x160, 80 + h * 2); da(0x148, 700); DA(0x220) = 0x38; dice(dal(0x144)); dice(dal(0x2C) >> 9); da(0x100, 0);      /* medio reloj: el ancho, a la mitad */
    }
#define DAC_D(v) do { if (dac) L(dac) = (u32)(v) << 24; else DA(0x200) = (v); } while (0)
#define DAC_V(v) do { if (dac) L(dac + 4) = (u32)(v) << 24; else DA(0x210) = (v); } while (0)
#define DAC_L() (dac ? L(dac + 4) >> 24 : DA(0x210) & 255)
    DAC_D(10); for (u32 i = 0; i < 4; i++) { DAC_V(i * 0x11); DAC_V(0x80); DAC_V(0xFF - i * 0x10); } DAC_D(11); { u32 r = DAC_L(), g = DAC_L(), b = DAC_L(); dice(r << 16 | g << 8 | b); }
    for (u32 y = 0; y < h; y++) for (u32 x = 0; x < w; x++) B(vr + y * fila + x) = 10 + (x >> 4 & 3);
    G->vbl = 0; V2(14) = 0x82; if (valk()) VK(0x18) = 0x81; else da(0x104, 1); ticks(30); dice(G->vbl); if (valk()) VK(0x18) = 1; else da(0x104, 0); V2(14) = 2;
    /* el SCSI: se llama al 0, y nadie contesta */
    S96(3) = 2; S96(3) = 0; S96(8) = 7; dice(S96(8)); S96(4) = 0; S96(2) = 0xC0; dice(S96(7) & 31); V2(13) = 8; S96(3) = 0x42; { u32 t = L(0x16A); while (!(V2(13) & 8) && L(0x16A) - t < 60) { } dice(S96(4) >> 7); dice(S96(5)); dice(S96(4) >> 7); }
    /* los discos y el sonido */
    { u32 pb = 0x6100, dc = 0x6300, s = 0; W(dc + 24) = (u16)-5; dice(disco(0, pb, dc, 0, 0, 0, 0, 0)); dice(disco(1, pb, dc, 0, 1, 512, 0x20000, 1024)); for (u32 i = 0; i < 1024; i++) s = s * 3 + B(0x20000 + i); dice(s); }
    dice(B(ASC + 0x800)); B(ASC + 0x803) = 0x80; B(ASC + 0x803) = 0; G->son = 0; for (u32 i = 0; i < 1000; i++) { B(ASC + i % 1024) = i / 32 % 2 ? 0xF0 : 0x10; B(ASC + 0x400 + i % 1024) = 0x80; } dice(B(ASC + 0x804)); V2(13) = 0x10; V2(14) = 0x90; B(ASC + 0xF29) = 0; ticks(1); dice(G->asc_n); ticks(3); dice(G->asc_n); dice(G->son);
    /* la MMU, como la pone un Quadra en 24 bits: los ocho de arriba no cuentan. La raiz y los punteros en 40000h; una pagina de tablas para los dos primeros megas */
    {
        u32 raiz = 0x40000, pun = 0x40200, pag = 0x41000; for (u32 i = 0; i < 128; i++) L(raiz + i * 4) = pun | 2; for (u32 i = 0; i < 128; i++) L(pun + i * 4) = (pag + (i & 63) * 128) | 2;
        for (u32 i = 0; i < 2048; i++) { u32 a = i << 13; L(pag + i * 4) = (a >= 0xF00000 ? 0x50F00000 | (a & 0xFFFFF) : a >= 0xA00000 ? 0 : a >= 0x800000 ? 0x40800000 | (a & 0xFFFFF) : a) | (a >= 0x900000 && a < 0xF00000 ? 0 : 1); }
        __asm__ volatile("movec %0,%%urp\n movec %0,%%srp\n movec %1,%%itt0\n movec %1,%%dtt0\n pflusha" : : "d"(raiz), "d"(0));
        u32 aqui = 0x4000C000; __asm__ volatile("movec %0,%%itt0\n movec %1,%%tc" : : "d"(aqui), "d"(0xC000));      /* la ROM, transparente */
        L(0x81020000) = 0x77; dice(L(0x20000)); dice(L(0xC0800004) == L(0x40800004)); dice(B(0xA5F00000 + 512 * 2)); (void)mira(0x12A00000); dice(L(0x1FEC));
        u32 r; { register u32 a0 __asm__("a0") = 0x7F021234; __asm__ volatile("moveq #5,%%d0\n movec %%d0,%%dfc\n ptestr (%1)\n movec %%mmusr,%0" : "=d"(r) : "a"(a0) : "d0"); } dice(r & 0xFFFFF001);
        __asm__ volatile("movec %0,%%tc\n movec %0,%%itt0\n pflusha" : : "d"(0));
    }
    { register u32 a0 __asm__("a0") = 0x20000, a1 __asm__("a1") = 0x30000; __asm__ volatile("move16 (%0)+,(%1)+\n move16 (%0)+,(%1)+" : "+a"(a0), "+a"(a1) : : "memory"); dice(a0 == 0x20020 && L(0x3001C) == L(0x2001C) && L(0x30000) == 0x77); }
    L(0x2AE) = v_rom(); B(0x8CF) = 0xFF; L(RES) = 1; ticks(6); dice(L(0x82C)); L(RES) = 0x600D; while (L(RES) == 0x600D) { }
    if (!dj) { u8 o[8]; static const u8 Z[2] = { 1, 0x0A }; (void)manda(Z, 2, o, 8); } L(RES) = 4; for (;;) { }
}
