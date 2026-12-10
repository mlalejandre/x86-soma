/* SOMA_687_UNIX2: date +FORMATO */
#include <stdio.h>
#include <string.h>
#include "terminal_core.h"
static int total, fallos;
static void ck(const char *f, const char *esp)
{
    char o[200]; tc_fecha(f, 2026, 12, 10, 1, 5, 9, o, sizeof o);
    total++; if (strcmp(o, esp)) { fallos++; printf("FALLO '%s' -> '%s' (esperado '%s')\n", f, o, esp); }
}
int main(void)
{
    ck("+%Y", "2026");
    ck("+%Y-%m-%d %H:%M:%S", "2026-12-10 01:05:09");
    ck("+%F %T", "2026-12-10 01:05:09");
    ck("+%A %e de %B", "jueves 10 de diciembre");
    ck("+%a %b %D %y", "jue dic 10/12/26 26");   /* %D: dd/mm/aa, como en Espana */
    ck("+%j", "344");
    ck("+100%% %Q", "100% %Q");
    { char o[64]; tc_fecha("+%A", 2024, 2, 29, 0, 0, 0, o, sizeof o); total++; if (strcmp(o, "jueves")) { fallos++; printf("FALLO bisiesto %s\n", o); } }
    { char o[64]; tc_fecha("+%A %j", 2000, 3, 1, 0, 0, 0, o, sizeof o); total++; if (strcmp(o, "mi\303\251rcoles 061")) { fallos++; printf("FALLO 2000 %s\n", o); } }
    {   char o[200], nt[100]; int r = tc_sinonimo("date +%A %e de %B", o, sizeof o, nt, sizeof nt);
        total++; if (r != 1 || strcmp(o, "hora +%A %e de %B")) { fallos++; printf("FALLO sinonimo '%s'\n", o); } }
    printf("test_terminal_687: %d/%d bien\n", total - fallos, total);
    return fallos != 0;
}
