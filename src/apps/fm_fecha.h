/* SOMA_766_FECHAS: la fecha de un archivo (formato DOS de exFAT y FAT: fecha << 16 | hora) como se ensena en Archivos: "Hoy 14:30",
 * "Ayer 09:05", "3 dic, 18:20" (este ano) o "3 dic 2024". Puro, para probarlo en el anfitrion (tests/test_fm_fecha_766.c). */
#ifndef FM_FECHA_H
#define FM_FECHA_H
#include <stdint.h>

static inline int32_t fmf_dias(int y, int m, int d)                 /* dias desde el 1-1-1970 (calendario civil) */
{
    y -= m <= 2;
    int32_t era = (y >= 0 ? y : y - 399) / 400;
    int32_t yoe = y - era * 400;
    int32_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    int32_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}
static inline int fmf_valida(uint32_t dos)
{
    int mo = (int)((dos >> 21) & 15), d = (int)((dos >> 16) & 31), h = (int)((dos >> 11) & 31), mi = (int)((dos >> 5) & 63);
    return dos && mo >= 1 && mo <= 12 && d >= 1 && h < 24 && mi < 60;
}
static inline void fmf_pon(char *out, uint32_t max, uint32_t *p, const char *s) { while (*s && *p + 1 < max) out[(*p)++] = *s++; out[*p] = 0; }
static inline void fmf_num(char *out, uint32_t max, uint32_t *p, int v, int dos_cifras)
{
    char t[8]; int n = 0;
    if (v < 0) v = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < 7);
    if (dos_cifras && n < 2) t[n++] = '0';
    while (n && *p + 1 < max) out[(*p)++] = t[--n];
    out[*p] = 0;
}
/* hoy: el dia de hoy (ano, mes, dia) en la hora local */
static inline void fmf_txt(uint32_t dos, int hoy_a, int hoy_m, int hoy_d, char *out, uint32_t max)
{
    static const char *const MES[12] = { "ene", "feb", "mar", "abr", "may", "jun", "jul", "ago", "sep", "oct", "nov", "dic" };
    uint32_t p = 0;
    if (!max) return;
    out[0] = 0;
    if (!fmf_valida(dos)) return;
    int y = (int)(dos >> 25) + 1980, mo = (int)((dos >> 21) & 15), d = (int)((dos >> 16) & 31), h = (int)((dos >> 11) & 31), mi = (int)((dos >> 5) & 63);
    int32_t f = fmf_dias(y, mo, d), hoy = fmf_dias(hoy_a, hoy_m, hoy_d);
    if (f == hoy || f == hoy - 1) fmf_pon(out, max, &p, f == hoy ? "Hoy " : "Ayer ");
    else {
        fmf_num(out, max, &p, d, 0); fmf_pon(out, max, &p, " "); fmf_pon(out, max, &p, MES[mo - 1]);
        if (y != hoy_a) { fmf_pon(out, max, &p, " "); fmf_num(out, max, &p, y, 0); return; }
        fmf_pon(out, max, &p, ", ");
    }
    fmf_num(out, max, &p, h, 1); fmf_pon(out, max, &p, ":"); fmf_num(out, max, &p, mi, 1);
}
/* para el panel de detalles: "13/12/2026 14:30" */
static inline void fmf_completa(uint32_t dos, char *out, uint32_t max)
{
    uint32_t p = 0;
    if (!max) return;
    out[0] = 0;
    if (!fmf_valida(dos)) return;
    fmf_num(out, max, &p, (int)((dos >> 16) & 31), 1); fmf_pon(out, max, &p, "/");
    fmf_num(out, max, &p, (int)((dos >> 21) & 15), 1); fmf_pon(out, max, &p, "/");
    fmf_num(out, max, &p, (int)(dos >> 25) + 1980, 0); fmf_pon(out, max, &p, " ");
    fmf_num(out, max, &p, (int)((dos >> 11) & 31), 1); fmf_pon(out, max, &p, ":");
    fmf_num(out, max, &p, (int)((dos >> 5) & 63), 1);
}
static inline uint32_t fmf_dos(int y, int mo, int d, int h, int mi)   /* al reves (para las pruebas) */
{
    return ((uint32_t)(y - 1980) << 25) | ((uint32_t)mo << 21) | ((uint32_t)d << 16) | ((uint32_t)h << 11) | ((uint32_t)mi << 5);
}
#endif
