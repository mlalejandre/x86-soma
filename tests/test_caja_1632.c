/* SOMA_1632_CAJA_NEGRA: la logica de la caja negra (src/arch/x86_64/caja_core.h, el mismo codigo que el nucleo): cual de las dos ranuras es
 * la del arranque anterior, que no se da por buena basura de la RAM, y que el texto sale en orden y limpio. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "caja_core.h"
static int n_comp, fallos;
#define CHECK(c, m) do { n_comp++; if (!(c)) { printf("FALLO: %s (linea %d)\n", m, __LINE__); fallos++; } } while (0)
#define CAP 1000u
static void escribe(struct caja_cab *c, char *t, const char *s) { for (; *s; s++) t[c->total++ % c->cap] = *s; c->suma = caja_suma(c); }

int main(void)
{
    struct caja_cab a, b; static char ta[CAP], tb[CAP], o[CAP + 1];
    memset(&a, 0, sizeof a); memset(&b, 0xFF, sizeof b);
    CHECK(caja_anterior(&a, &b, CAP) == -1, "RAM a ceros y a unos: nada");
    srand(7); int falsas = 0;
    for (int i = 0; i < 200000; i++) { uint8_t *p = (uint8_t *)&a; for (unsigned k = 0; k < sizeof a; k++) p[k] = (uint8_t)rand(); if (i & 1) { a.magia = CAJA_MAGIA; a.version = 1; a.cap = CAP; a.estado = 1; a.total = 5; } falsas += caja_vale(&a, CAP); }
    CHECK(!falsas, "basura, aunque lleve la marca: no vale sin su suma");

    caja_empieza(&a, CAP, 1, 0);
    CHECK(!caja_vale(&a, CAP), "recien empezada y sin texto: no hay nada que contar");
    escribe(&a, ta, "uno\n");
    CHECK(caja_vale(&a, CAP) && caja_anterior(&a, &b, CAP) == 0, "la primera");
    CHECK(!caja_vale(&a, CAP + 1), "otra version de SOMA con otro tamano: no vale");
    caja_empieza(&b, CAP, 2, 0); escribe(&b, tb, "dos\n");
    CHECK(caja_anterior(&a, &b, CAP) == 1, "la mas nueva de las dos");
    caja_empieza(&a, CAP, 3, 0); escribe(&a, ta, "tres\n");
    CHECK(caja_anterior(&a, &b, CAP) == 0, "se van turnando");
    a.arranque = 0; a.suma = caja_suma(&a); b.arranque = 0xFFFFFFFFu; b.suma = caja_suma(&b);
    CHECK(caja_anterior(&a, &b, CAP) == 0, "la cuenta de arranques puede dar la vuelta");
    for (unsigned k = 0; k < __builtin_offsetof(struct caja_cab, relleno); k++) for (int bit = 0; bit < 8; bit++) {
        ((uint8_t *)&a)[k] ^= (uint8_t)(1 << bit);
        if (caja_vale(&a, CAP)) { CHECK(0, "un bit cambiado en la cabecera"); }
        ((uint8_t *)&a)[k] ^= (uint8_t)(1 << bit);
    }
    CHECK(caja_vale(&a, CAP), "y como estaba, vale");

    CHECK(caja_lee(&a, ta, o, sizeof o) == 5 && !strcmp(o, "tres\n"), "el texto");
    caja_empieza(&a, CAP, 5, 0); char l[16]; for (int i = 0; i < 500; i++) { snprintf(l, sizeof l, "l%05d\n", i); escribe(&a, ta, l); }
    uint32_t n = caja_lee(&a, ta, o, sizeof o);
    CHECK(n == CAP && !strcmp(o + n - 7, "l00499\n") && strstr(o, "l00498\nl00499\n"), "al dar la vuelta, lo ultimo y en orden");
    CHECK(caja_lee(&a, ta, o, 15) == 14 && !strcmp(o, "l00498\nl00499\n"), "recortado, tambien lo ultimo");
    caja_empieza(&a, CAP, 6, 0); escribe(&a, ta, "a\x01" "b\x7f" "c\033[1md\t\303\261\n"); n = caja_lee(&a, ta, o, sizeof o);
    CHECK(!strcmp(o, "a.b.c\033[1md\t\303\261\n"), "lo que no se imprime sale como un punto");
    CHECK(caja_lee(&a, ta, o, 0) == 0, "sin sitio, nada");
    printf("[caja_1632] %d comprobaciones, %d fallos\n", n_comp, fallos);
    return fallos ? 1 : 0;
}
