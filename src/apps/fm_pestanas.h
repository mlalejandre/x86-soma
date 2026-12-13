/* SOMA_770_PESTANAS: las cuentas de las pestanas de Archivos (puro; tests/test_fm_pestanas_770.c). */
#ifndef FM_PESTANAS_H
#define FM_PESTANAS_H
#include <stdint.h>

#define FMP_MAX 8          /* pestanas por ventana */
#define FMP_ALTO 34        /* la tira, bajo la barra de herramientas (solo con dos o mas) */
#define FMP_MAS_W 30       /* el boton + del final */

/* el ancho de cada pestana: reparten el sitio, entre 72 y 220 */
static inline int32_t fmp_ancho(int32_t sitio, int n)
{
    if (n < 1) n = 1;
    int32_t w = (sitio - FMP_MAS_W - 6) / n;
    if (w > 220) w = 220;
    if (w < 72) w = 72;
    return w;
}
/* la activa despues de cerrar la k (de n): la de la derecha, o la de la izquierda si era la ultima */
static inline int fmp_tras_cerrar(int n, int act, int k)
{
    if (n <= 1) return 0;
    if (k < act) return act - 1;
    if (k > act) return act;
    return k < n - 1 ? k : k - 1;
}
/* la siguiente (d = 1) o la anterior (d = -1), dando la vuelta */
static inline int fmp_siguiente(int n, int act, int d)
{
    if (n < 1) return 0;
    return ((act + d) % n + n) % n;
}
/* que hay en x (dentro de la tira): la pestana (0..n-1), -2 el +, -1 nada; *cierra = 1 si es su x */
static inline int fmp_hit(int32_t x0, int32_t sitio, int n, int32_t x, int *cierra)
{
    int32_t w = fmp_ancho(sitio, n);
    *cierra = 0;
    if (x < x0) return -1;
    int k = (int)((x - x0) / w);
    if (k < n && (x - x0) - k * w < w - 4) {
        int32_t dentro = (x - x0) - k * w;
        if (dentro >= w - 4 - 26) *cierra = 1;
        return k;
    }
    int32_t mas = x0 + n * w + 2;
    if (x >= mas && x < mas + FMP_MAS_W) return -2;
    return -1;
}
/* el nombre que se ve: Mi unidad, el nombre del USB o la ultima carpeta */
static inline void fmp_nombre(const char *ruta, char *out, uint32_t max)
{
    const char *u = "/usuario";
    int i = 0; while (u[i] && ruta[i] == u[i]) i++;
    const char *s;
    if (!u[i] && !ruta[i]) s = "Mi unidad";
    else {
        s = ruta; for (const char *p = ruta; *p; ++p) if (*p == '/' && p[1]) s = p + 1;
    }
    if (s[0] == '/') { if (max > 1) { out[0] = '/'; out[1] = 0; } return; }
    uint32_t k = 0;
    while (s[k] && s[k] != '/' && k + 1 < max) { out[k] = s[k]; k++; }
    if (max) out[k] = 0;
}
#endif
