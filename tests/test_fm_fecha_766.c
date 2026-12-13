/* SOMA_766_FECHAS: la fecha de los archivos en Archivos (src/apps/fm_fecha.h): hoy, ayer, este ano, otro ano, el cambio de ano
 * y de mes, bisiestos y fechas que no son. */
#include <stdio.h>
#include <string.h>
#include "fm_fecha.h"

static int ok_n, fallos_n;
#define CK(c, ...) do { if (c) ok_n++; else { fallos_n++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static const char *t(uint32_t dos, int a, int m, int d) { static char b[40]; fmf_txt(dos, a, m, d, b, sizeof b); return b; }

int main(void)
{
    CK(fmf_dias(1970, 1, 1) == 0 && fmf_dias(1970, 1, 2) == 1 && fmf_dias(2000, 3, 1) - fmf_dias(2000, 2, 28) == 2, "dias (2000 es bisiesto)");
    CK(fmf_dias(2100, 3, 1) - fmf_dias(2100, 2, 28) == 1, "2100 no es bisiesto");
    CK(fmf_dias(2027, 1, 1) - fmf_dias(2026, 12, 31) == 1, "cambio de ano");
    CK(!strcmp(t(fmf_dos(2026, 12, 13, 14, 30), 2026, 12, 13), "Hoy 14:30"), "hoy: %s", t(fmf_dos(2026, 12, 13, 14, 30), 2026, 12, 13));
    CK(!strcmp(t(fmf_dos(2026, 12, 12, 9, 5), 2026, 12, 13), "Ayer 09:05"), "ayer: %s", t(fmf_dos(2026, 12, 12, 9, 5), 2026, 12, 13));
    CK(!strcmp(t(fmf_dos(2026, 12, 31, 23, 59), 2027, 1, 1), "Ayer 23:59"), "ayer, con cambio de ano: %s", t(fmf_dos(2026, 12, 31, 23, 59), 2027, 1, 1));
    CK(!strcmp(t(fmf_dos(2026, 2, 28, 8, 0), 2026, 3, 1), "Ayer 08:00"), "ayer, con cambio de mes");
    CK(!strcmp(t(fmf_dos(2026, 3, 3, 18, 20), 2026, 12, 13), "3 mar, 18:20"), "este ano: %s", t(fmf_dos(2026, 3, 3, 18, 20), 2026, 12, 13));
    CK(!strcmp(t(fmf_dos(2024, 12, 3, 18, 20), 2026, 12, 13), "3 dic 2024"), "otro ano: %s", t(fmf_dos(2024, 12, 3, 18, 20), 2026, 12, 13));
    CK(!strcmp(t(fmf_dos(2026, 12, 14, 10, 0), 2026, 12, 13), "14 dic, 10:00"), "manana (reloj adelantado): fecha normal");
    CK(!strcmp(t(0, 2026, 12, 13), ""), "sin fecha: nada");
    CK(!strcmp(t(fmf_dos(2026, 13, 1, 0, 0), 2026, 12, 13), "") && !strcmp(t(fmf_dos(2026, 1, 0, 0, 0), 2026, 12, 13), ""), "mes 13 o dia 0: nada");
    char b[40]; fmf_completa(fmf_dos(2026, 1, 5, 7, 3), b, sizeof b);
    CK(!strcmp(b, "05/01/2026 07:03"), "completa: %s", b);
    char c[6]; fmf_txt(fmf_dos(2024, 12, 3, 18, 20), 2026, 12, 13, c, sizeof c);
    CK(strlen(c) == 5, "no se pasa del bufer");
    printf("test_fm_fecha_766: %d comprobaciones, %d fallos\n", ok_n + fallos_n, fallos_n);
    return fallos_n ? 1 : 0;
}
