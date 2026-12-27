/* corredor de casos, para m68k: lo ejecutan qemu-m68k y el nuestro */
typedef unsigned int u32; typedef unsigned short u16; typedef unsigned char u8;
struct caso { u32 r[16], ccr, fpcr; u32 fp[24]; u16 cod[20]; u32 sem; };
struct sal { u32 r[16], ccr, fpsr; u32 fp[24]; u32 h; };
struct caso E; struct sal S; u32 pila_;
u8 *const B = (u8 *)0x300000;
static int sys3(int n, int a, int b, int c) { register int d0 __asm__("d0") = n; register int d1 __asm__("d1") = a; register int d2 __asm__("d2") = b; register int d3 __asm__("d3") = c; __asm__ volatile("trap #0" : "+d"(d0) : "d"(d1), "d"(d2), "d"(d3) : "memory"); return d0; }
extern void corre(void);
__asm__(
" .globl corre\ncorre: movem.l %d2-%d7/%a2-%a6,-(%sp)\n move.l %sp,pila_\n"
" fmovem.x E+72,%fp0-%fp7\n fmove.l E+68,%fpcr\n fmove.l #0,%fpsr\n move.w E+66,%ccr\n movem.l E,%d0-%d7/%a0-%a7\n jmp 0x308000\n"
" .globl vuelve\nvuelve: movem.l %d0-%d7/%a0-%a7,S\n move.w %ccr,S+66\n move.l pila_,%sp\n fmove.l %fpsr,S+68\n fmovem.x %fp0-%fp7,S+72\n fmove.l #0,%fpcr\n movem.l (%sp)+,%d2-%d7/%a2-%a6\n rts\n"
" .globl _start\n_start: jsr principal\n moveq #1,%d0\n moveq #0,%d1\n trap #0\n");
extern void vuelve(void);
static int lee(u8 *p, int n) { while (n) { int k = sys3(3, 0, (int)p, n); if (k <= 0) return -1; p += k; n -= k; } return 0; }
void principal(void)
{
    while (!lee((u8 *)&E, sizeof E)) {
        u32 s = E.sem; for (int i = 0; i < 4096; i += 4) { s = s * 1664525 + 1013904223; *(u32 *)(B + i) = s ^ s >> 13; }
        for (int i = 0; i < 64; i++) *(u32 *)(B + 3840 + i * 4) = (u32)B + 512 + i * 32;      /* punteros buenos */
        volatile u16 *c = (u16 *)0x308000; for (int i = 0; i < 20; i++) c[i] = E.cod[i]; c[20] = 0x4EF9; c[21] = (u32)vuelve >> 16; c[22] = (u32)vuelve;
        corre(); u32 h = 0; for (int i = 0; i < 4096; i += 4) h = (h << 5 | h >> 27) + *(u32 *)(B + i); S.h = h; sys3(4, 1, (int)&S, sizeof S);
    }
}
