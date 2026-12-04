/* SOMA_485_HZ_FRASES: prueba del anfitrion: una frase corriente que nombra una aplicacion la propone (despues de «Preguntarselo a
 * SOMA», con menos de 70 puntos), y una pregunta o un verbo suelto no proponen nada. */
#include <stdio.h>
#include <string.h>
#include "../src/ui/horizonte_catalogo.h"

static int fallos, n;
#define CK(c, ...) do { n++; if (!(c)) { fallos++; printf("  FALLO: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static const char *primero(const char *q, int *p)
{
    int idx[8], pts[8];
    int k = hz_busca(q, idx, pts, 8);
    *p = k ? pts[0] : 0;
    return k ? hz_catalogo[idx[0]].clave : "";
}

int main(void)
{
    static const char *const casos[][2] = {
        { "quiero escribir una partitura", "PARTITURAS" }, { "escribir una carta al ayuntamiento", "TEXTOS" },
        { "quiero ver mis fotos", "IMG" }, { "necesito hacer una hoja de calculo", "HOJA" }, { "mandar un correo a Juan", "CORREO" },
        { "Quiero escribir una Partitura para piano", "PARTITURAS" }, { "\302\277me abres el navegador?", "WEB" },
        { "abre la calculadora por favor", "CALCULADORA" },
    };
    for (unsigned i = 0; i < sizeof casos / sizeof casos[0]; ++i) {
        int p; const char *c = primero(casos[i][0], &p);
        CK(strcmp(c, casos[i][1]) == 0, "'%s' da '%s' y deberia dar %s", casos[i][0], c, casos[i][1]);
    }
    {   /* las frases no pasan delante de SOMA: menos de 70 cuando no coinciden palabra por palabra */
        int p; (void)primero("quiero escribir una partitura", &p); CK(p > 0 && p < 70, "puntos de una frase: %d", p);
        (void)primero("escribir una carta al ayuntamiento", &p); CK(p > 0 && p < 70, "puntos de una frase: %d", p);
    }
    {   /* nada que proponer */
        static const char *const nada[] = { "cual es la capital de mongolia", "que tiempo hace", "escribir algo", "quiero una cosa",
                                            "hazme un favor" };
        for (unsigned i = 0; i < sizeof nada / sizeof nada[0]; ++i) { int p; const char *c = primero(nada[i], &p); CK(!c[0], "'%s' propone %s (%d)", nada[i], c, p); }
    }
    {   /* lo de antes no cambia */
        int p;
        CK(strcmp(primero("calcu", &p), "CALCULADORA") == 0 && p == 92, "calcu (%d)", p);
        CK(strcmp(primero("word", &p), "TEXTOS") == 0 && p == 95, "word (%d)", p);
        CK(strcmp(primero("redactar un informe", &p), "TEXTOS") == 0 && p == 70, "redactar un informe (%d)", p);
    }
    printf("test_hz_frases_485: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
