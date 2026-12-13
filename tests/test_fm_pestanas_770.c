/* SOMA_770_PESTANAS: las cuentas de las pestanas de Archivos (src/apps/fm_pestanas.h). */
#include <stdio.h>
#include <string.h>
#include "fm_pestanas.h"

static int ok_n, fallos_n;
#define CK(c, ...) do { if (c) ok_n++; else { fallos_n++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void)
{
    CK(fmp_ancho(600, 2) == 220, "dos caben anchas");
    CK(fmp_ancho(800, 8) == (800 - FMP_MAS_W - 6) / 8, "ocho reparten");
    CK(fmp_ancho(300, 8) == 72, "nunca menos de 72");
    CK(fmp_tras_cerrar(3, 1, 1) == 1, "cerrar la activa: la de la derecha");
    CK(fmp_tras_cerrar(3, 2, 2) == 1, "la ultima: la de la izquierda");
    CK(fmp_tras_cerrar(3, 2, 0) == 1, "una de la izquierda: la activa se corre");
    CK(fmp_tras_cerrar(3, 0, 2) == 0, "una de la derecha: igual");
    CK(fmp_siguiente(3, 2, 1) == 0 && fmp_siguiente(3, 0, -1) == 2, "dan la vuelta");
    int c;
    CK(fmp_hit(10, 600, 2, 15, &c) == 0 && !c, "la primera");
    CK(fmp_hit(10, 600, 2, 10 + 220 + 30, &c) == 1 && !c, "la segunda");
    CK(fmp_hit(10, 600, 2, 10 + 220 - 4 - 10, &c) == 0 && c, "su x");
    CK(fmp_hit(10, 600, 2, 10 + 440 + 10, &c) == -2, "el +");
    CK(fmp_hit(10, 600, 2, 590, &c) == -1, "nada");
    char n[64];
    fmp_nombre("/usuario", n, sizeof n); CK(!strcmp(n, "Mi unidad"), "%s", n);
    fmp_nombre("/usuario/Fotos/Playa", n, sizeof n); CK(!strcmp(n, "Playa"), "%s", n);
    fmp_nombre("/usb/KINGSTON", n, sizeof n); CK(!strcmp(n, "KINGSTON"), "%s", n);
    fmp_nombre("/usuario/Docs/", n, sizeof n); CK(!strcmp(n, "Docs"), "barra al final: %s", n);
    fmp_nombre("/", n, sizeof n); CK(!strcmp(n, "/"), "%s", n);
    fmp_nombre("/usuarios", n, sizeof n); CK(!strcmp(n, "usuarios"), "%s", n);
    printf("test_fm_pestanas_770: %d comprobaciones, %d fallos\n", ok_n + fallos_n, fallos_n);
    return fallos_n ? 1 : 0;
}
