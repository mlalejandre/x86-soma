/* SOMA_769_RENOMBRAR_LOTE: los nombres nuevos al renombrar varios a la vez (puro; tests/test_fm_lote_769.c).
 *  - Numerar: "Vacaciones 1.jpg", "Vacaciones 2.jpg"... (cada uno conserva su extension; con 10 o mas, "01", "02"...).
 *  - Reemplazar: cambia un texto por otro en el nombre (sin tocar la extension), sin distinguir mayusculas.
 * Y si los nombres nuevos chocan entre si o con otro de la carpeta (exFAT no distingue mayusculas). */
#ifndef FM_LOTE_H
#define FM_LOTE_H
#include <stdint.h>

enum { FML_NUMERAR = 0, FML_REEMPLAZAR = 1 };

static inline uint32_t fml_len(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static inline char fml_baja(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
/* donde empieza la extension (".jpg"); el largo si no tiene (o es carpeta, o empieza por punto) */
static inline uint32_t fml_ext(const char *n, int es_dir)
{
    uint32_t l = fml_len(n);
    if (es_dir) return l;
    for (uint32_t i = l; i > 1; --i) if (n[i - 1] == '.') return i - 1;
    return l;
}
static inline int fml_pon(char *out, uint32_t max, uint32_t *p, const char *s, uint32_t n)
{
    for (uint32_t i = 0; i < n; ++i) { if (*p + 1 >= max) return -1; out[(*p)++] = s[i]; }
    out[*p] = 0;
    return 0;
}
/* el nombre nuevo del elemento numero `num` (desde 1) de `total`. 0 = bien, -1 = no cabe */
static inline int fml_nombre(int modo, const char *viejo, int es_dir, const char *a, const char *b, int num, int total, char *out, uint32_t max)
{
    uint32_t p = 0, e = fml_ext(viejo, es_dir), lv = fml_len(viejo);
    if (!max) return -1;
    out[0] = 0;
    if (modo == FML_NUMERAR) {
        char d[12]; int nd = 0, ancho = total >= 1000 ? 4 : total >= 100 ? 3 : total >= 10 ? 2 : 1, v = num < 0 ? 0 : num;
        do { d[nd++] = (char)('0' + v % 10); v /= 10; } while (v && nd < 10);
        while (nd < ancho) d[nd++] = '0';
        uint32_t la = fml_len(a);
        while (la && a[la - 1] == ' ') la--;
        if (la) { if (fml_pon(out, max, &p, a, la) || fml_pon(out, max, &p, " ", 1)) return -1; }
        while (nd) { char c = d[--nd]; if (fml_pon(out, max, &p, &c, 1)) return -1; }
        return fml_pon(out, max, &p, viejo + e, lv - e);
    }
    uint32_t la = fml_len(a), lb = fml_len(b);
    for (uint32_t i = 0; i < e; ) {
        uint32_t k = 0;
        while (la && k < la && i + k < e && fml_baja(viejo[i + k]) == fml_baja(a[k])) k++;
        if (la && k == la) { if (fml_pon(out, max, &p, b, lb)) return -1; i += la; }
        else { if (fml_pon(out, max, &p, viejo + i, 1)) return -1; i++; }
    }
    return fml_pon(out, max, &p, viejo + e, lv - e);
}
static inline int fml_igual(const char *x, const char *y)            /* sin distinguir mayusculas */
{
    while (*x && fml_baja(*x) == fml_baja(*y)) { x++; y++; }
    return fml_baja(*x) == fml_baja(*y);
}
#endif
