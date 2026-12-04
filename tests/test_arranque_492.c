/* SOMA_492_ARRANQUE: prueba del anfitrion de la lectura de la linea de ordenes del arranque (src/core/arranque.h): el escritorio,
 * la terminal y el modo a prueba de fallos, como los piden las entradas del menu de GRUB (grub/grub.cfg, grub/grub-t480s.cfg). */
#include <stdio.h>
#include "arranque.h"

static int n, fallos;
static void ck(int c, const char *que) { n++; if (!c) { fallos++; printf("FALLO: %s\n", que); } }

int main(void)
{
    ck(arranque_de_linea("") == 0 && arranque_de_linea(0) == 0, "sin opciones: el escritorio");
    ck(arranque_de_linea("soma.maquina=t480s") == 0, "la entrada del escritorio del pendrive");
    ck(arranque_de_linea("soma.inicio=terminal") == ARRANQUE_TERMINAL, "la terminal");
    ck(arranque_de_linea("soma.maquina=t480s soma.inicio=terminal") == ARRANQUE_TERMINAL, "la terminal del pendrive");
    ck(arranque_de_linea("soma.inicio=seguro soma.seguro") == ARRANQUE_FALLOS, "a prueba de fallos (QEMU)");
    ck(arranque_de_linea("soma.maquina=t480s soma.inicio=seguro soma.seguro soma.usbdisk=on") == ARRANQUE_FALLOS, "a prueba de fallos (pendrive)");
    ck(arranque_de_linea("soma.maquina=t480s soma.seguro") == ARRANQUE_FALLOS, "el modo seguro de antes tambien se ve como a prueba de fallos");
    ck(arranque_de_linea("soma.maquina=t480s soma.inicio=terminal soma.seguro soma.usbdisk=on") == (ARRANQUE_TERMINAL | ARRANQUE_FALLOS), "terminal a prueba de fallos");
    ck(arranque_de_linea("soma.inicio=terminalx soma.seguros xsoma.seguro soma.inicio=") == 0, "solo palabras exactas");
    ck(arranque_de_linea("soma.inicio=escritorio") == 0, "otro valor: el escritorio");
    ck(arranque_tiene("a b c", "b") && arranque_tiene("a b c", "a") && arranque_tiene("a b c", "c") && !arranque_tiene("ab c", "b") && !arranque_tiene("a bc", "b"), "separadas por espacios");
    printf("%s test_arranque_492: %d comprobaciones, %d fallos\n", fallos ? "FALLO" : "ok ", n, fallos);
    return fallos ? 1 : 0;
}
