/* SOMA_1635_DIBUJO_SIMD: ver fb_simd.h. Se compila con SSE2 (lo tiene todo x86_64) y cada version AVX2 con su propio permiso: el resto del
 * archivo no la usa. -mstackrealign: un hilo del nucleo no garantiza la pila alineada a 16 que esperan estas instrucciones. */
#include <stdint.h>
#include <immintrin.h>
#include "../../drivers/fb_simd.h"

/* las cuentas de fb.c, para los puntos sueltos del final */
static inline uint32_t e_mix255(uint32_t t, uint32_t u, uint32_t a)
{
    uint32_t ia = 255 - a, rb = ((t & 0x00FF00FFu) * a + (u & 0x00FF00FFu) * ia + 0x00800080u) >> 8, g = ((t & 0x0000FF00u) * a + (u & 0x0000FF00u) * ia + 0x00008000u) >> 8;
    return (rb & 0x00FF00FFu) | (g & 0x0000FF00u);
}
static inline uint32_t e_mix256(uint32_t d, uint32_t rgb, uint32_t a)
{
    uint32_t ia = 256u - a, rb = (((rgb & 0x00FF00FFu) * a + (d & 0x00FF00FFu) * ia) >> 8) & 0x00FF00FFu, g = (((rgb & 0x0000FF00u) * a + (d & 0x0000FF00u) * ia) >> 8) & 0x0000FF00u;
    return rb | g;
}
static inline uint32_t e_blend(uint32_t bg, uint32_t fg)
{
    uint32_t a = fg >> 24; if (!a) return bg;
    if (a == 255) return fg;
    uint32_t na = 255 - a, rb = (fg & 0xFF00FFu) * a + (bg & 0xFF00FFu) * na + 0x10001u, g = ((fg >> 8) & 0xFFu) * a + ((bg >> 8) & 0xFFu) * na + 1u;
    rb = ((rb + ((rb >> 8) & 0xFF00FFu)) >> 8) & 0xFF00FFu; g = (g + (g >> 8)) & 0xFF00u;
    return 0xFF000000u | rb | g;
}
static inline uint32_t e_mascara(uint32_t d, uint32_t rgb, uint32_t a)
{
    uint32_t ia = 255u - a, r = (((rgb >> 16) & 255u) * a + ((d >> 16) & 255u) * ia + 127u) / 255u, g = (((rgb >> 8) & 255u) * a + ((d >> 8) & 255u) * ia + 127u) / 255u;
    return r << 16 | g << 8 | ((rgb & 255u) * a + (d & 255u) * ia + 127u) / 255u;
}

/* ---- 4 puntos: SSE2 */
#define N(x) x##_sse2
#define TGT
#define ANCHO 4
#define V __m128i
#define CERO _mm_setzero_si128()
#define LEE(p) _mm_loadu_si128((const __m128i *)(const void *)(p))
#define PON(p, v) _mm_storeu_si128((__m128i *)(void *)(p), v)
#define TODOS16 _mm_set1_epi16
#define TODOS32 _mm_set1_epi32
#define UNPLO _mm_unpacklo_epi8
#define UNPHI _mm_unpackhi_epi8
#define UNPLO32 _mm_unpacklo_epi32
#define UNPHI32 _mm_unpackhi_epi32
#define PACK _mm_packus_epi16
#define MUL16 _mm_mullo_epi16
#define ADD16 _mm_add_epi16
#define SUB16 _mm_sub_epi16
#define SRL16 _mm_srli_epi16
#define SRL32 _mm_srli_epi32
#define SLL32 _mm_slli_epi32
#define AND _mm_and_si128
#define ANDNOT _mm_andnot_si128
#define OR _mm_or_si128
#define IGUAL32 _mm_cmpeq_epi32
#define TODOIGUAL(v) (_mm_movemask_epi8(v) == 0xFFFF)
static inline uint32_t m4(const uint8_t *p) { uint32_t v; __builtin_memcpy(&v, p, 4); return v; }
#define HAYMASCARA(p) (m4(p) != 0)
#define LEEMASCARA(p) _mm_unpacklo_epi16(_mm_unpacklo_epi8(_mm_cvtsi32_si128((int)m4(p)), CERO), CERO)
#define FIN() ((void)0)
#include "fb_simd.inc"
#undef N
#undef TGT
#undef ANCHO
#undef V
#undef CERO
#undef LEE
#undef PON
#undef TODOS16
#undef TODOS32
#undef UNPLO
#undef UNPHI
#undef UNPLO32
#undef UNPHI32
#undef PACK
#undef MUL16
#undef ADD16
#undef SUB16
#undef SRL16
#undef SRL32
#undef SLL32
#undef AND
#undef ANDNOT
#undef OR
#undef IGUAL32
#undef TODOIGUAL
#undef HAYMASCARA
#undef LEEMASCARA
#undef FIN

/* ---- 8 puntos: AVX2 */
#define N(x) x##_avx2
#define TGT __attribute__((target("avx2")))
#define ANCHO 8
#define V __m256i
#define CERO _mm256_setzero_si256()
#define LEE(p) _mm256_loadu_si256((const __m256i *)(const void *)(p))
#define PON(p, v) _mm256_storeu_si256((__m256i *)(void *)(p), v)
#define TODOS16 _mm256_set1_epi16
#define TODOS32 _mm256_set1_epi32
#define UNPLO _mm256_unpacklo_epi8
#define UNPHI _mm256_unpackhi_epi8
#define UNPLO32 _mm256_unpacklo_epi32
#define UNPHI32 _mm256_unpackhi_epi32
#define PACK _mm256_packus_epi16
#define MUL16 _mm256_mullo_epi16
#define ADD16 _mm256_add_epi16
#define SUB16 _mm256_sub_epi16
#define SRL16 _mm256_srli_epi16
#define SRL32 _mm256_srli_epi32
#define SLL32 _mm256_slli_epi32
#define AND _mm256_and_si256
#define ANDNOT _mm256_andnot_si256
#define OR _mm256_or_si256
#define IGUAL32 _mm256_cmpeq_epi32
#define TODOIGUAL(v) (_mm256_movemask_epi8(v) == -1)
static inline uint64_t m8(const uint8_t *p) { uint64_t v; __builtin_memcpy(&v, p, 8); return v; }
#define HAYMASCARA(p) (m8(p) != 0)
#define LEEMASCARA(p) _mm256_cvtepu8_epi32(_mm_cvtsi64_si128((long long)m8(p)))
#define FIN() _mm256_zeroupper()
#include "fb_simd.inc"

static struct fb_simd g_t[2] = {
    { translucida_sse2, mezcla_sse2, tramo_sse2, velo_sse2, imagen_sse2, mascara_sse2, 0, "SSE2" },
    { translucida_avx2, mezcla_avx2, tramo_avx2, velo_avx2, imagen_avx2, mascara_avx2, 0, "AVX2" },
};
const struct fb_simd *fb_simd_tabla(int avx2) { return &g_t[avx2 ? 1 : 0]; }
void fb_simd_pon(int avx2, void *const volatile *proceso) { g_t[avx2 ? 1 : 0].proceso = proceso; __atomic_store_n(&fb_simd, &g_t[avx2 ? 1 : 0], __ATOMIC_RELEASE); }
