/* SOMA_942_PRIVADO_CERRADAS: la lista de pestanas cerradas del navegador (src/apps/nav_cerradas.h) con el modo privado aparte.
 * Reproduce el fallo de antes (una sola lista de 10: llena en privado, una privada echaba a una normal y otra privada se quedaba
 * al salir) y comprueba que ya no pasa, tambien entrando y saliendo muchas veces y sin fugas. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "soma_test.h"
#include "nav_cerradas.h"

struct pest { int privada; int id; };
static int vivas;
static struct pest *nueva(int privada, int id) { struct pest *p = malloc(sizeof *p); p->privada = privada; p->id = id; vivas++; return p; }
static void suelta(void *p) { if (p) { vivas--; free(p); } }

int main(void)
{
    struct nav_cerradas c; memset(&c, 0, sizeof c);
    /* 1. llena de normales, en privado se cierran 12: al salir estan las 10 normales en su orden y ninguna privada */
    for (int i = 0; i < NC_MAX; i++) nc_pon(&c, nueva(0, i), suelta);
    nc_entra_privado(&c);
    CHECK_EQ_INT(c.n, 0);
    CHECK(nc_saca(&c) == 0);                                        /* Ctrl+Mayus+T en privado no reabre una normal */
    for (int i = 0; i < 12; i++) nc_pon(&c, nueva(1, 100 + i), suelta);
    CHECK_EQ_INT(c.n, NC_MAX);
    nc_sale_privado(&c, suelta);
    CHECK_EQ_INT(c.n, NC_MAX);
    for (int i = 0; i < c.n; i++) { struct pest *p = c.t[i]; CHECK(!p->privada); CHECK_EQ_INT(p->id, i); }
    CHECK_EQ_INT(vivas, NC_MAX);
    /* 2. reabrir en privado lo cerrado en privado si funciona, y lo ultimo cerrado sale primero */
    nc_entra_privado(&c);
    nc_pon(&c, nueva(1, 200), suelta); nc_pon(&c, nueva(1, 201), suelta);
    struct pest *p = nc_saca(&c);
    CHECK(p && p->privada && p->id == 201); suelta(p);
    nc_sale_privado(&c, suelta);
    CHECK_EQ_INT(vivas, NC_MAX);
    /* 3. entrar y salir muchas veces, cerrando de los dos modos */
    for (int r = 0; r < 200; r++) {
        nc_entra_privado(&c); nc_entra_privado(&c);                 /* entrar dos veces no pierde las normales */
        for (int i = 0; i < r % 15; i++) nc_pon(&c, nueva(1, 1000 + i), suelta);
        if (r % 3 == 0) suelta(nc_saca(&c));
        nc_sale_privado(&c, suelta); nc_sale_privado(&c, suelta);
        for (int i = 0; i < c.n; i++) CHECK(!((struct pest *)c.t[i])->privada);
        nc_pon(&c, nueva(0, 5000 + r), suelta);
        CHECK_EQ_INT(vivas, c.n);
    }
    /* 4. la logica de antes (una sola lista, se recorta al numero de normales que habia al entrar) si dejaba privadas */
    {
        void *t[NC_MAX]; int n = 0, marca;
        int privadas_quedan = 0;
        for (int i = 0; i < NC_MAX; i++) t[n++] = nueva(0, i);
        marca = n;
        for (int i = 0; i < 3; i++) { suelta(t[0]); for (int k = 1; k < NC_MAX; k++) t[k - 1] = t[k]; t[NC_MAX - 1] = nueva(1, 300 + i); }
        while (n > marca) suelta(t[--n]);
        for (int i = 0; i < n; i++) privadas_quedan += ((struct pest *)t[i])->privada;
        CHECK(privadas_quedan == 3);                                /* el fallo que habia: 3 privadas siguen tras salir */
        for (int i = 0; i < n; i++) suelta(t[i]);
    }
    while (c.n) suelta(nc_saca(&c));
    CHECK_EQ_INT(vivas, 0);
    TEST_MAIN_END("privado_cerradas_942");
}
