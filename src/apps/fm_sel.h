/* SOMA_763_SELECCION_MULTIPLE: la seleccion de varios elementos de Archivos, como en los gestores de archivos habituales.
 * Puro (sin kernel) para probarlo en el anfitrion (tests/test_fm_sel_763.c). La marca de cada elemento es un byte dentro de su
 * struct (bit 0 = seleccionado); `paso` es el tamano de esa struct. El foco es el elemento activo (el que abre Intro y donde va
 * el cursor del teclado); el ancla, desde donde Mayus marca un tramo. */
#ifndef FM_SEL_H
#define FM_SEL_H
#include <stdint.h>
#include <stddef.h>

struct fms { uint8_t *m; size_t paso; int n; };
#define FMS_M(s, i) ((s)->m[(size_t)(i) * (s)->paso])

static inline int fms_esta(const struct fms *s, int i) { return i >= 0 && i < s->n && (FMS_M(s, i) & 1); }
static inline int fms_cuenta(const struct fms *s) { int k = 0; for (int i = 0; i < s->n; ++i) k += FMS_M(s, i) & 1; return k; }
static inline void fms_nada(struct fms *s) { for (int i = 0; i < s->n; ++i) FMS_M(s, i) &= (uint8_t)~1u; }
static inline void fms_todo(struct fms *s) { for (int i = 0; i < s->n; ++i) FMS_M(s, i) |= 1; }
static inline void fms_pon(struct fms *s, int i, int on)
{
    if (i < 0 || i >= s->n) return;
    if (on) FMS_M(s, i) |= 1; else FMS_M(s, i) &= (uint8_t)~1u;
}
static inline void fms_rango(struct fms *s, int a, int b)                     /* de a a b, los dos incluidos */
{
    if (a > b) { int t = a; a = b; b = t; }
    if (a < 0) a = 0;
    if (b >= s->n) b = s->n - 1;
    for (int i = a; i <= b; ++i) FMS_M(s, i) |= 1;
}

/* un clic en idx: sin teclas, solo ese; Ctrl lo anade o lo quita; Mayus marca del ancla a idx (con Ctrl, ademas de lo que hubiera) */
static inline void fms_clic(struct fms *s, int idx, int ctrl, int shift, int *foco, int *ancla)
{
    if (idx < 0 || idx >= s->n) return;
    if (shift) {
        int a = (*ancla >= 0 && *ancla < s->n) ? *ancla : (*foco >= 0 && *foco < s->n ? *foco : idx);
        if (!ctrl) fms_nada(s);
        fms_rango(s, a, idx);
        *ancla = a; *foco = idx;
        return;
    }
    if (ctrl) { fms_pon(s, idx, !fms_esta(s, idx)); *foco = idx; *ancla = idx; return; }
    fms_nada(s); fms_pon(s, idx, 1); *foco = idx; *ancla = idx;
}

/* el teclado lleva el foco a `nuevo`: sin teclas, solo ese; Mayus marca del ancla a nuevo; Ctrl solo mueve el foco */
static inline void fms_mueve(struct fms *s, int nuevo, int ctrl, int shift, int *foco, int *ancla)
{
    if (nuevo < 0 || nuevo >= s->n) return;
    if (shift) {
        int a = (*ancla >= 0 && *ancla < s->n) ? *ancla : (*foco >= 0 && *foco < s->n ? *foco : nuevo);
        if (!ctrl) fms_nada(s);
        fms_rango(s, a, nuevo);
        *ancla = a; *foco = nuevo;
        return;
    }
    if (ctrl) { *foco = nuevo; return; }
    fms_nada(s); fms_pon(s, nuevo, 1); *foco = nuevo; *ancla = nuevo;
}

/* teclear para saltar: minusculas de ASCII y de las letras latinas de dos bytes (A con tilde = a con tilde) */
static inline uint8_t fms_baja(uint8_t prev, uint8_t c)
{
    if (c >= 'A' && c <= 'Z') return (uint8_t)(c + 32);
    if (prev == 0xC3 && c >= 0x80 && c <= 0x9E && c != 0x97) return (uint8_t)(c + 0x20);
    return c;
}
static inline int fms_empieza(const char *nombre, const char *pre, int npre)
{
    uint8_t pa = 0, pb = 0;
    for (int i = 0; i < npre; ++i) {
        uint8_t a = (uint8_t)nombre[i], b = (uint8_t)pre[i];
        if (!a) return 0;
        if (fms_baja(pa, a) != fms_baja(pb, b)) return 0;
        pa = a; pb = b;
    }
    return 1;
}
/* el elemento al que salta lo tecleado (pre, npre bytes) o -1. Una sola letra (o la misma repetida, "aaa") va al siguiente que
 * empieza por ella despues del foco, dando la vuelta; varias distintas, al primero desde el foco que empieza asi. */
static inline int fms_salta(const char *(*nombre)(void *ctx, int i), void *ctx, int n, int foco, const char *pre, int npre)
{
    if (n <= 0 || npre <= 0) return -1;
    int igual = 1;
    for (int i = 1; i < npre; ++i) if (pre[i] != pre[0]) igual = 0;
    if ((uint8_t)pre[0] >= 0x80) igual = npre <= 2;                 /* una letra con tilde son dos bytes */
    int len = igual ? ((uint8_t)pre[0] >= 0x80 ? (npre < 2 ? npre : 2) : 1) : npre;
    int desde = igual ? foco + 1 : (foco < 0 ? 0 : foco);
    for (int k = 0; k < n; ++k) {
        int i = ((desde < 0 ? 0 : desde) + k) % n;
        if (fms_empieza(nombre(ctx, i), pre, len)) return i;
    }
    return -1;
}
#endif
