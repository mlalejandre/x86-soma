/* SOMA_1248_MAC_040: la MMU del 68040, sin sistema debajo: tablas al azar, PTEST y accesos con MOVES, y lo que sale (MMUSR, las tablas, el dato y el marco de los fallos), por
 * una consola en FF008000h. Los bits U y M no se comparan: QEMU los apunta de otra manera (se miran en tests/test_mac_cpu_1248.c). El mismo binario corre en «qemu-system-m68k -M virt» y en el procesador de SOMA MAC (tools/mac_prueba_mmu.py los compara).
 *   m68k-linux-gnu-gcc -m68040 -O1 -ffreestanding -nostdlib -Ttext 0x100000 */
typedef unsigned int u32; typedef unsigned short u16; typedef unsigned char u8;
#define TTY (*(volatile u32 *)0xFF008000u)
#define M(a) (*(volatile u32 *)(a))
#ifndef N
#define N 3000
#endif
#ifndef SEM
#define SEM 1
#endif
__asm__(".text\n.globl _start\n_start: lea 0x180000,%sp\n move.w #0x2700,%sr\n bra todo\n"
        /* el fallo de acceso: guarda el marco en 1F0000h, y vuelve a donde diga 1F0100h */
        "falta: movem.l %d0/%a0-%a1,-(%sp)\n lea 12(%sp),%a0\n lea 0x1F0000,%a1\n moveq #15,%d0\n1: move.l (%a0)+,(%a1)+\n dbf %d0,1b\n movem.l (%sp)+,%d0/%a0-%a1\n lea 60(%sp),%sp\n move.l #1,0x1F0104\n move.l 0x1F0100,-(%sp)\n rts\n");
extern void falta(void);
static u32 sem = SEM; static u32 az(void) { sem ^= sem << 13; sem ^= sem >> 17; sem ^= sem << 5; return sem; }
static void c(int x) { TTY = (u32)x; }
static void h(u32 v) { for (int i = 28; i >= 0; i -= 4) c("0123456789ABCDEF"[v >> i & 15]); c(' '); }
#define CR(r, v) __asm__ volatile("movec %0,%%" r : : "d"(v))
#define TAB 0x400000u      /* raiz, 512; punteros, en +1000h; paginas, en +2000h; datos, en 500000h */
static u32 hoja(void) { u32 v = 0x500000 + (az() & 15) * 0x2000, t = az() & 15; v |= az() & 0x7F8; if (az() & 1) v &= ~0x80u; if (az() & 1) v &= ~4u; return t == 0 ? v & ~3u : t == 1 ? (TAB + 0x3000 + (az() & 63) * 4) | 2 : v | (t & 2) | 1; }
static u32 mesa(u32 a) { u32 t = az() & 31; return a | (az() & 8) | (t < 3 ? 4 : 0) | (t == 9 ? az() & 1 : 2 | (t & 1)); }
void todo(void)
{
    M(8) = (u32)falta; CR("vbr", 0); CR("dtt0", 0x0000C000u); CR("itt0", 0x0000C000u); CR("dtt1", 0xFF00C040u); CR("itt1", 0); CR("cacr", 0);
    for (int k = 0; k < N; k++) {
        CR("tc", 0);
        if (!(k & 3)) {
            for (int i = 0; i < 128; i++) M(TAB + i * 4) = mesa(TAB + 0x1000 + (az() & 3) * 0x200), M(TAB + 0x200 + i * 4) = mesa(TAB + 0x1000 + (az() & 3) * 0x200);
            for (int i = 0; i < 512; i++) M(TAB + 0x1000 + i * 4) = mesa(TAB + 0x2000 + (az() & 7) * 0x100);
            for (int i = 0; i < 512; i++) M(TAB + 0x2000 + i * 4) = hoja();
            for (int i = 0; i < 64; i++) M(TAB + 0x3000 + i * 4) = (hoja() & ~3u) | 1;      /* un indirecto que lleva a otro, o a nada, QEMU lo da por bueno; el manual, no */
        }
        u32 a = 0x10000000u + (az() & 0x6FFFFFFF), fc = az() & 1 ? 5 : 1, op = az() % 8, tt = az() % 6 == 0 ? (az() & 0xFF000000u) | (az() & 0xFF) << 16 | 0x8000 | (az() & 0x6000) | (az() & 4) : 0, tc = 0x8000 | (az() & 0x4000), v = 0, d = az(); if ((tt ^ 0xFF000000u) >> 24 == 0) tt = 0;
        CR("urp", TAB); CR("srp", az() & 1 ? TAB : TAB + 0x200); CR("sfc", fc); CR("dfc", fc); CR("dtt1", 0xFF00C040u); __asm__ volatile("pflusha"); CR("dtt0", 0x0000C000u); CR("itt1", tt); CR("tc", tc); __asm__ volatile("pflusha");
        M(0x1F0104) = 0; for (int i = 0; i < 16; i++) M(0x1F0000 + i * 4) = 0;
        if (op < 2) { register u32 a0 __asm__("a0") = a; if (op) __asm__ volatile("ptestw (%0)" : : "a"(a0)); else __asm__ volatile("ptestr (%0)" : : "a"(a0)); __asm__ volatile("movec %%mmusr,%0" : "=d"(v)); v &= ~0x18u; if (v & 4 || !(v & 1)) v = 0; }      /* protegida o sin pagina: ahi QEMU no dice lo mismo que el manual */
        else {
            u32 z = op == 2 || op == 5 ? 0 : op == 3 || op == 6 ? 1 : 3, dd = d; a &= ~z; __asm__ volatile("move.l #9f,0x1F0100\n" : : : "memory");
            switch (op) {
            case 2: __asm__ volatile("moves.b (%1),%0" : "+d"(v) : "a"(a)); break; case 3: __asm__ volatile("moves.w (%1),%0" : "+d"(v) : "a"(a)); break; case 4: __asm__ volatile("moves.l (%1),%0" : "+d"(v) : "a"(a)); break;
            case 5: __asm__ volatile("moves.b %0,(%1)" : : "d"(dd), "a"(a) : "memory"); break; case 6: __asm__ volatile("moves.w %0,(%1)" : : "d"(dd), "a"(a) : "memory"); break; default: __asm__ volatile("moves.l %0,(%1)" : : "d"(dd), "a"(a) : "memory"); break;
            }
            __asm__ volatile("nop\n9: nop" : : : "memory", "d0", "d1", "a0", "a1");
        }
        CR("tc", 0); CR("itt1", 0); u32 q = 0; for (u32 i = 0x500000; i < 0x520000; i += 4) q = (q << 5 | q >> 27) + M(i);
        h((u32)k); h(op); h(fc); h(tc); h(a); h(v); h(M(0x1F0104)); if (M(0x1F0104)) { h(M(0x1F0004) & 0xFFFF); h(M(0x1F000C) >> 16 & 0x77F); h(M(0x1F0014)); } h(q); c('\n');
    }
    c('F'); c('I'); c('N'); c('\n'); for (;;) ;
}
