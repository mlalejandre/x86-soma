/* SOMA_612_BUSQUEDA: como se parten y se normalizan las palabras (minusculas, sin tildes ni dieresis, n por n con virgulilla). Puro:
 * lo usan el indice (buscador.c) y su prueba del anfitrion. */
#ifndef SOMA_BUSCADOR_PAL_H
#define SOMA_BUSCADOR_PAL_H
#include <stdint.h>
static inline int letra(uint8_t c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); }
/* siguiente palabra de t[0..n) a partir de *i: la deja normalizada en w (<= 32) y devuelve su largo (0 = no hay mas) */
static inline uint32_t palabra(const char *t, uint32_t n, uint32_t *i, char *w, uint32_t *ini)
{
    uint32_t k = 0;
    while (*i < n) {
        uint8_t c = (uint8_t)t[*i], o = 0; uint32_t ad = 1;
        if (c >= 'A' && c <= 'Z') o = (uint8_t)(c + 32);
        else if (letra(c)) o = c;
        else if (c == 0xC3 && *i + 1 < n) {                   /* Latin-1: vocales con tilde, n con virgulilla, c cedilla */
            uint8_t d = (uint8_t)(0xC0u | ((uint8_t)t[*i + 1] & 0x3Fu)); ad = 2;   /* el punto de codigo (U+00C0..U+00FF) */
            if (d < 0xDF && d != 0xD7) d |= 0x20;                                     /* mayuscula -> minuscula */
            o = (d >= 0xE0 && d <= 0xE5) ? 'a' : (d >= 0xE8 && d <= 0xEB) ? 'e' : (d >= 0xEC && d <= 0xEF) ? 'i' : ((d >= 0xF2 && d <= 0xF6) || d == 0xF8) ? 'o' :
                (d >= 0xF9 && d <= 0xFC) ? 'u' : d == 0xF1 ? 'n' : d == 0xE7 ? 'c' : d == 0xFD || d == 0xFF ? 'y' : 0;
        }
        if (o) { if (!k && ini) *ini = *i; if (k < 32) w[k++] = (char)o; *i += ad; continue; }
        *i += ad;
        if (k >= 2) return k;
        k = 0;
    }
    return k >= 2 ? k : 0;
}
static inline uint32_t hpal(const char *w, uint32_t k) { uint32_t h = 2166136261u; for (uint32_t j = 0; j < k; j++) { h ^= (uint8_t)w[j]; h *= 16777619u; } return h ? h : 1u; }
#endif
