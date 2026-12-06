/* wiki_zim.h: SOMA_494_WIKI_PENDRIVE: que archivo ZIM abrir de los que haya en el pendrive. Logica pura (la prueba el anfitrion:
 * tests/test_wiki_494.c); la usa src/apps/wiki.c.
 *
 * Antes solo se miraba /usuario/Wikipedia y se elegia "la de fecha mayor" por las ultimas letras del nombre. Al copiar el .zim desde
 * un Mac, macOS deja al lado un "._wikipedia_es_..._2025-01.zim" de 4 KB (sus metadatos) con el mismo final: si salia antes en la
 * carpeta, SOMA intentaba abrir ese y no habia Wikipedia. Ahora:
 *   - se descartan los nombres que empiezan por '.' (los "._" de macOS) y los archivos de menos de 16 KiB (los de macOS ocupan 4);
 *   - valen los .zim enteros y los partidos de Kiwix para FAT32 (.zimaa, .zimab...: se da la primera parte);
 *   - se ordenan por la fecha del nombre (AAAA-MM, la mas nueva primero) y, a igual fecha, por tamano (la mas grande primero);
 *   - wiki.c los prueba en ese orden hasta que uno se abre. */
#ifndef SOMA_WIKI_ZIM_H
#define SOMA_WIKI_ZIM_H
#include <stdint.h>

#define WZ_MIN (16u * 1024u)
/* 1 = un .zim entero, 2 = la primera parte de uno partido (.zimaa), 0 = no vale */
static inline int wz_tipo(const char *n, uint64_t tam)
{
    uint32_t l = 0; while (n && n[l]) l++;
    if (!l || n[0] == '.') return 0;
    if (l > 4 && n[l - 4] == '.' && (n[l - 3] | 32) == 'z' && (n[l - 2] | 32) == 'i' && (n[l - 1] | 32) == 'm') return tam >= WZ_MIN ? 1 : 0;
    if (l > 6 && n[l - 6] == '.' && (n[l - 5] | 32) == 'z' && (n[l - 4] | 32) == 'i' && (n[l - 3] | 32) == 'm' && (n[l - 2] | 32) == 'a' && (n[l - 1] | 32) == 'a') return tam >= WZ_MIN ? 2 : 0;
    return 0;
}
/* SOMA_528_WIKI_SWK: una carpeta "SOMA Wiki" (NOMBRE.swk, ver swk.h): 3; si no, 0 */
static inline int wz_tipo_swk(const char *n)
{
    uint32_t l = 0; while (n && n[l]) l++;
    if (!l || n[0] == '.') return 0;
    return l > 4 && n[l - 4] == '.' && (n[l - 3] | 32) == 's' && (n[l - 2] | 32) == 'w' && (n[l - 1] | 32) == 'k' ? 3 : 0;
}
/* el nombre base (sin .zim, .zimaa ni .swk): "wikipedia_es_all_maxi_2025-01" */
static inline void wz_base(const char *n, char *o, uint32_t cap)
{
    uint32_t l = 0; while (n && n[l]) l++;
    uint32_t q = l;
    if (l > 6 && n[l - 6] == '.' && (n[l - 5] | 32) == 'z' && (n[l - 4] | 32) == 'i' && (n[l - 3] | 32) == 'm') q = l - 6;
    else if (l > 4 && n[l - 4] == '.' && (((n[l - 3] | 32) == 'z' && (n[l - 2] | 32) == 'i' && (n[l - 1] | 32) == 'm') || ((n[l - 3] | 32) == 's' && (n[l - 2] | 32) == 'w' && (n[l - 1] | 32) == 'k'))) q = l - 4;
    uint32_t i = 0; for (; i < q && i + 1 < cap; i++) o[i] = n[i];
    if (cap) o[i] = 0;
}
/* la fecha del nombre como AAAAMM (el ultimo "AAAA-MM" que aparezca), 0 si no tiene */
static inline uint32_t wz_fecha(const char *n)
{
    uint32_t f = 0;
    for (const char *s = n; s && s[0]; s++) {
        int ok = 1; for (int k = 0; k < 7 && ok; k++) { char c = s[k]; if (!c) ok = 0; else if (k == 4) ok = c == '-'; else ok = c >= '0' && c <= '9'; }
        if (!ok) continue;
        if (s != n && s[-1] >= '0' && s[-1] <= '9') continue;
        if (s[7] >= '0' && s[7] <= '9') continue;
        uint32_t a = (uint32_t)(s[0] - '0') * 1000u + (uint32_t)(s[1] - '0') * 100u + (uint32_t)(s[2] - '0') * 10u + (uint32_t)(s[3] - '0');
        uint32_t m = (uint32_t)(s[5] - '0') * 10u + (uint32_t)(s[6] - '0');
        if (a >= 2000 && a <= 2999 && m >= 1 && m <= 12) f = a * 100u + m;
    }
    return f;
}
struct wz_cand { char ruta[200]; char nombre[128]; uint64_t tam; uint32_t fecha; int tipo; };
/* <0 si a va antes que b */
static inline int wz_cmp(const struct wz_cand *a, const struct wz_cand *b)
{
    if (a->fecha != b->fecha) return a->fecha > b->fecha ? -1 : 1;
    if (a->tam != b->tam) return a->tam > b->tam ? -1 : 1;
    return 0;
}
static inline void wz_ordena(struct wz_cand *c, int n)
{
    for (int i = 1; i < n; i++) { struct wz_cand x = c[i]; int j = i; while (j > 0 && wz_cmp(&x, &c[j - 1]) < 0) { c[j] = c[j - 1]; j--; } c[j] = x; }
}
/* el nombre de la parte k (0 = "aa", 1 = "ab"... 25 = "az", 26 = "ba"...) de un .zimaa: cambia las dos ultimas letras. 0 si no cabe */
static inline int wz_parte(const char *primera, int k, char *o, uint32_t cap)
{
    uint32_t l = 0; while (primera[l]) l++;
    if (l < 2 || l + 1 > cap || k < 0 || k >= 26 * 26) return 0;
    for (uint32_t i = 0; i <= l; i++) o[i] = primera[i];
    o[l - 2] = (char)('a' + k / 26); o[l - 1] = (char)('a' + k % 26);
    return 1;
}
#endif
