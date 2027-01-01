#ifndef SOMA_GRUBENV_H
#define SOMA_GRUBENV_H
/* SOMA_1633_DIAGNOSTICO: el bloque de entorno de GRUB ("# GRUB Environment Block", lineas clave=valor y relleno de #), en memoria. Logica
 * pura con prueba del anfitrion. Aqui los valores son de un solo caracter. */
#include <stdint.h>
#define GENV_CAB "# GRUB Environment Block\n"
#define GENV_CAB_N 25u

static inline int genv_vale(const char *b, uint32_t n)
{
    if (n < GENV_CAB_N) return 0;
    for (uint32_t i = 0; i < GENV_CAB_N; i++) if (b[i] != GENV_CAB[i]) return 0;
    return 1;
}
static inline void genv_nuevo(char *b, uint32_t n) { for (uint32_t i = 0; i < n; i++) b[i] = i < GENV_CAB_N ? GENV_CAB[i] : '#'; }
/* 1 = en i empieza una linea (tambien una de comentario: "# ..."); 0 = el relleno final de # */
static inline int genv_linea(const char *b, uint32_t n, uint32_t i) { return i < n && !(b[i] == '#' && (i + 1 >= n || b[i + 1] != ' ')); }
/* donde empieza el valor de `clave`, o -1 */
static inline int32_t genv_busca(const char *b, uint32_t n, const char *clave)
{
    uint32_t i = GENV_CAB_N;
    while (genv_linea(b, n, i)) {
        uint32_t k = 0; while (clave[k] && i + k < n && b[i + k] == clave[k]) k++;
        if (!clave[k] && i + k < n && b[i + k] == '=') return (int32_t)(i + k + 1);
        while (i < n && b[i] != '\n') i++;
        i++;
    }
    return -1;
}
static inline int genv_lee(const char *b, uint32_t n, const char *clave)
{
    int32_t p = genv_busca(b, n, clave);
    return p < 0 || (uint32_t)p >= n || b[p] == '\n' || b[p] == '#' ? -1 : (unsigned char)b[p];
}
/* 0 = hecho; -1 = no cabe. Las demas lineas no se tocan */
static inline int genv_pon(char *b, uint32_t n, const char *clave, char v)
{
    int32_t p = genv_busca(b, n, clave);
    if (p >= 0 && (uint32_t)p + 1 < n && b[p] != '\n' && b[p + 1] == '\n') { b[p] = v; return 0; }
    if (p >= 0) {                                              /* vacia o de mas de un caracter: se quita la linea entera */
        uint32_t ini = (uint32_t)p; while (ini > GENV_CAB_N && b[ini - 1] != '\n') ini--;
        uint32_t fin = (uint32_t)p; while (fin < n && b[fin] != '\n') fin++;
        if (fin < n) fin++;
        uint32_t o = ini; for (uint32_t i = fin; i < n; i++) b[o++] = b[i];
        while (o < n) b[o++] = '#';
    }
    uint32_t i = GENV_CAB_N, l = 0; while (clave[l]) l++;
    while (genv_linea(b, n, i)) { while (i < n && b[i] != '\n') i++; i++; }
    if (i + l + 3 > n) return -1;
    for (uint32_t k = 0; k < l; k++) b[i++] = clave[k];
    b[i++] = '='; b[i++] = v; b[i] = '\n';
    return 0;
}
#endif
