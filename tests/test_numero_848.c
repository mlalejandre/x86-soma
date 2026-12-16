/* SOMA_848_NUMERO_A_TEXTO: String(x) de un numero y Number(texto) tienen que dar lo mismo que V8. String(x): las potencias de dos (su intervalo de
 * redondeo es mas corto por abajo y antes salian con una cifra de mas), las mitades exactas (antes se subia; la norma pide la cifra
 * par) y numeros al azar de todos los tamanos. Number(texto): 2500 textos de 15 a 45 cifras (antes de 20 cifras en adelante salia a
 * veces el doble de al lado, y "18446744073709552000" daba 384). Casos de tests/gen_numero_848.py; durante el desarrollo, 200 000
 * numeros y 150 000 textos al azar: iguales. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "web_f64.h"
#include "numero_848_casos.h"
int main(void)
{
    int n = (int)(sizeof CASOS / sizeof CASOS[0]), mal = 0; char o[64];
    for (int i = 0; i < n; i++) {
        f64_to_str((f64)CASOS[i].b, o, 10); if (strcmp(o, CASOS[i].s) && ++mal <= 10) printf("FAIL %016llx: V8 %s, SOMA %s\n", (unsigned long long)CASOS[i].b, CASOS[i].s, o);
        f64 x = f64_parse(CASOS[i].s, 0); if (x != (f64)CASOS[i].b && ++mal <= 10) printf("FAIL %s no vuelve a dar %016llx\n", CASOS[i].s, (unsigned long long)CASOS[i].b);
    }
    int nt = (int)(sizeof TEXTOS / sizeof TEXTOS[0]);
    for (int i = 0; i < nt; i++) { f64 x = f64_parse(TEXTOS[i].s, 0); if (x != (f64)TEXTOS[i].b && ++mal <= 20) printf("FAIL Number(\"%s\"): V8 %016llx, SOMA %016llx\n", TEXTOS[i].s, (unsigned long long)TEXTOS[i].b, (unsigned long long)x); }
    printf("test_numero_848: %d numeros a texto y %d textos a numero, %d distintos de V8\n", n, nt, mal);
    return mal ? 1 : 0;
}
