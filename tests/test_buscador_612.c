/* SOMA_612_BUSQUEDA: las palabras del indice (src/core/buscador_pal.h): tildes, mayusculas, enes, separadores */
#include <stdio.h>
#include <string.h>
#include "soma_test.h"
#include "../src/core/buscador_pal.h"
static uint32_t h1(const char *s) { char w[33]; uint32_t i = 0, k = palabra(s, (uint32_t)strlen(s), &i, w, 0); return k ? hpal(w, k) : 0; }
int main(void)
{
    CHECK(h1("Canción") == h1("cancion"));
    CHECK(h1("MURCIÉLAGO") == h1("murcielago"));
    CHECK(h1("Ñandú") == h1("nandu"));
    CHECK(h1("pingüino") == h1("PINGUINO"));
    CHECK(h1("Àèìòù") == h1("aeiou"));
    CHECK(h1("cocina") != h1("cocinas"));
    CHECK(h1("a") == 0);                                    /* menos de 2 letras: no es palabra */
    {   const char *t = "uno, DOS; tres-cuatro\nCinco"; char w[33]; uint32_t i = 0, k, n = 0, ini = 0;
        while ((k = palabra(t, (uint32_t)strlen(t), &i, w, &ini))) n++;
        CHECK_EQ_INT(n, 5); }
    {   const char *t = "  zarzamora junto"; char w[33]; uint32_t i = 0, ini = 99;
        CHECK(palabra(t, (uint32_t)strlen(t), &i, w, &ini) == 9 && ini == 2); }
    {   char largo[80]; memset(largo, 'x', 79); largo[79] = 0; char w[33]; uint32_t i = 0;   /* las larguisimas se cortan a 32 */
        CHECK(palabra(largo, 79, &i, w, 0) == 32); }
    TEST_MAIN_END("buscador: palabras (SOMA_612)");
}
