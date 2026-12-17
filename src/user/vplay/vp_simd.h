#ifndef VP_SIMD_H
#define VP_SIMD_H
/* SOMA_863_VIDEO_SIMD: que rutinas de libavc (H.264) y libhevc (H.265) usa el reproductor. Hasta el 862 siempre las de C generico;
 * ahora las de SSE4.2 o AVX2 (third_party/libavc/x86 y third_party/libhevc/x86) segun lo que tenga el procesador. Las rutinas que las bibliotecas llaman
 * "ssse3" usan tambien SSE4.1 (Android y sus CMake compilan todo x86/ con -msse4.2): el minimo es SSE4.2. Se pregunta a la CPU en ring 3 (CPUID) y, para AVX2, tambien si el sistema guarda los registros YMM
 * (XCR0 con SSE y AVX: lo activa usermode.c con XSAVE). En una CPU sin SSE4.2 (QEMU con -cpu qemu64) quedan las de C.
 * Las dos bibliotecas dan la misma imagen con cualquier nivel (lo comprueba tests/test_video_simd_863.py, bit a bit). */
#include <stdint.h>
#include <stddef.h>

enum { VP_SIMD_C = 0, VP_SIMD_SSE42 = 2, VP_SIMD_AVX2 = 3 };

/* -1 = segun el procesador; 0, 2 o 3 = ese nivel como maximo (el banco del anfitrion compara los niveles). Definida en vp_vdec.c. */
extern int vp_simd_forzado;

#if defined(__x86_64__) || defined(__i386__)
static inline void vp_cpuid(uint32_t hoja, uint32_t sub, uint32_t r[4])
{
    __asm__ volatile ("cpuid" : "=a"(r[0]), "=b"(r[1]), "=c"(r[2]), "=d"(r[3]) : "0"(hoja), "2"(sub));
}
static inline int vp_simd_cpu(void)
{
    uint32_t r[4];
    vp_cpuid(0, 0, r);
    uint32_t max = r[0];
    if (max < 1) return VP_SIMD_C;
    vp_cpuid(1, 0, r);
    int ssse3 = (r[2] >> 9) & 1, sse41 = (r[2] >> 19) & 1, sse42 = (r[2] >> 20) & 1, osxsave = (r[2] >> 27) & 1, avx = (r[2] >> 28) & 1;
    if (!ssse3 || !sse41 || !sse42) return VP_SIMD_C;
    if (!osxsave || !avx || max < 7) return VP_SIMD_SSE42;
    uint32_t lo, hi;
    __asm__ volatile ("xgetbv" : "=a"(lo), "=d"(hi) : "c"(0));
    if ((lo & 6u) != 6u) return VP_SIMD_SSE42;               /* el sistema no guarda los YMM: sin AVX */
    vp_cpuid(7, 0, r);
    return ((r[1] >> 5) & 1) ? VP_SIMD_AVX2 : VP_SIMD_SSE42;
}
#define VP_SIMD_X86 1
#else
static inline int vp_simd_cpu(void) { return VP_SIMD_C; }
#define VP_SIMD_X86 0
#endif

/* SOMA_864_VIDEO_HILOS: nucleos con los que decodificar. vp_nucleos_video < 1 = automatico: H.264 con uno (los hilos de libavc no
 * aceleraban) y H.265 con el principal y hasta dos hilos en los nucleos libres (vp_nucleos_libres, en vp_libc.c: la llamada 32
 * del sistema; en el anfitrion, 0). Un numero lo fuerza (el banco del anfitrion, con SOMA_VP_NUCLEOS). Definida en vp_vdec.c. */
extern int vp_nucleos_video;
int  vp_nucleos_libres(void);
void vp_toca(void *p, size_t n);                             /* toca cada pagina: los hilos no pueden provocar fallos de pagina */
static inline int vp_nucleos_h264(void) { int n = vp_nucleos_video; return n < 1 ? 1 : n > 3 ? 3 : n; }   /* libavc: 1, 2 o 3 */
static inline int vp_nucleos_hevc(void)
{
    int n = vp_nucleos_video;
    if (n < 1) { int l = vp_nucleos_libres(); n = 1 + (l > 2 ? 2 : l); }
    return n > 4 ? 4 : n;                                     /* libhevc: hasta 4 aqui */
}
static inline int vp_nucleos_vp9(void) { return vp_nucleos_hevc(); }   /* SOMA_865_VP9_HILOS: igual que el H.265 */

static inline int vp_simd_nivel(void)
{
    int n = vp_simd_cpu();
    if (vp_simd_forzado >= 0 && vp_simd_forzado < n) n = vp_simd_forzado < VP_SIMD_SSE42 ? VP_SIMD_C : vp_simd_forzado;
    return n;
}
#endif
