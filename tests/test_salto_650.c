/* SOMA_650_CI_MAC: src/core/salto.h salta igual con los builtins (x86_64, gcc) que con setjmp de la libc (AArch64: el Mac) */
#include <stdio.h>
#include "salto.h"
static soma_salto_t b;
static volatile int prof, fallos, vuelta, pasos;
static void __attribute__((noinline)) hondo(void) { prof = 3; SALTO_VE(b); }
static void __attribute__((noinline)) medio(void) { prof = 2; hondo(); prof = -1; }
static void __attribute__((noinline)) arriba(void) { prof = 1; medio(); prof = -1; }
int main(void)
{
    for (vuelta = 0; vuelta < 3; vuelta++) {
        pasos = 0;
        if (SALTO_PON(b) == 0) { pasos = 1; arriba(); pasos = 99; }
        else pasos += 10;
        if (pasos != 11 || prof != 3) { fallos++; printf("FALLO vuelta %d: pasos %d prof %d\n", vuelta, pasos, prof); }
    }
    printf("test_salto_650: %s\n", fallos ? "FALLO" : "3/3 bien");
    return fallos != 0;
}
