/* SOMA_769_RENOMBRAR_LOTE: los nombres nuevos al renombrar varios a la vez (src/apps/fm_lote.h). */
#include <stdio.h>
#include <string.h>
#include "fm_lote.h"

static int ok_n, fallos_n;
#define CK(c, ...) do { if (c) ok_n++; else { fallos_n++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static const char *n(int modo, const char *v, int d, const char *a, const char *b, int num, int tot)
{
    static char o[300];
    if (fml_nombre(modo, v, d, a, b, num, tot, o, sizeof o)) return "ERROR";
    return o;
}

int main(void)
{
    CK(!strcmp(n(FML_NUMERAR, "IMG_0001.JPG", 0, "Vacaciones", "", 1, 3), "Vacaciones 1.JPG"), "numerar: %s", n(FML_NUMERAR, "IMG_0001.JPG", 0, "Vacaciones", "", 1, 3));
    CK(!strcmp(n(FML_NUMERAR, "IMG_0001.JPG", 0, "Vacaciones", "", 7, 12), "Vacaciones 07.JPG"), "con 12, dos cifras");
    CK(!strcmp(n(FML_NUMERAR, "a.tar.gz", 0, "Copia", "", 3, 150), "Copia 003.gz"), "con 150, tres cifras; la ultima extension");
    CK(!strcmp(n(FML_NUMERAR, "Fotos de Ana", 1, "Album", "", 2, 2), "Album 2"), "una carpeta no tiene extension");
    CK(!strcmp(n(FML_NUMERAR, ".oculto", 0, "x", "", 1, 1), "x 1"), "el punto inicial no es extension");
    CK(!strcmp(n(FML_NUMERAR, "nota.txt", 0, "", "", 4, 9), "4.txt"), "sin nombre: solo el numero");
    CK(!strcmp(n(FML_NUMERAR, "nota.txt", 0, "Viaje  ", "", 1, 1), "Viaje 1.txt"), "los espacios del final se quitan");
    CK(!strcmp(n(FML_REEMPLAZAR, "IMG_0001.jpg", 0, "img_", "Playa ", 0, 0), "Playa 0001.jpg"), "reemplazar sin mayusculas: %s", n(FML_REEMPLAZAR, "IMG_0001.jpg", 0, "img_", "Playa ", 0, 0));
    CK(!strcmp(n(FML_REEMPLAZAR, "a-b-c.txt", 0, "-", " ", 0, 0), "a b c.txt"), "todas las veces");
    CK(!strcmp(n(FML_REEMPLAZAR, "foto.jpg", 0, "jpg", "png", 0, 0), "foto.jpg"), "la extension no se toca");
    CK(!strcmp(n(FML_REEMPLAZAR, "foto.jpg", 0, "", "x", 0, 0), "foto.jpg"), "sin buscar nada, igual");
    CK(!strcmp(n(FML_REEMPLAZAR, "borrador final.docx", 0, " final", "", 0, 0), "borrador.docx"), "quitar un trozo");
    char o[8];
    CK(fml_nombre(FML_NUMERAR, "foto.jpg", 0, "Vacaciones", "", 1, 1, o, sizeof o) == -1, "no cabe: -1");
    CK(fml_igual("Foto.JPG", "foto.jpg") && !fml_igual("foto1.jpg", "foto.jpg"), "comparar sin mayusculas");
    printf("test_fm_lote_769: %d comprobaciones, %d fallos\n", ok_n + fallos_n, fallos_n);
    return fallos_n ? 1 : 0;
}
