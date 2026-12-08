/* SOMA_611_CORTAFUEGOS: la decision del cortafuegos (src/net/cortafuegos_pol.h) en el anfitrion */
#include <stdio.h>
#include "soma_test.h"
#include "../src/net/cortafuegos_pol.h"
int main(void)
{
    const uint8_t mia[4] = { 192, 168, 1, 20 }, m24[4] = { 255, 255, 255, 0 }, m16[4] = { 255, 255, 0, 0 }, cero[4] = { 0, 0, 0, 0 };
    const uint8_t vecino[4] = { 192, 168, 1, 7 }, fuera[4] = { 8, 8, 8, 8 }, otra[4] = { 192, 168, 2, 7 }, enlace[4] = { 169, 254, 3, 4 };
    CHECK(cf_es_local(vecino, mia, m24));
    CHECK(!cf_es_local(fuera, mia, m24));
    CHECK(!cf_es_local(otra, mia, m24));                     /* otra subred: no es local */
    CHECK(cf_es_local(otra, mia, m16));                      /* con /16 si */
    CHECK(cf_es_local(enlace, mia, m24));
    CHECK(!cf_es_local(vecino, cero, m24));                  /* sin IP propia, nada es local */
    CHECK(!cf_es_local(vecino, mia, cero));
    CHECK(!cf_es_local(cero, mia, m24));
    CHECK(cf_decide(CF_TODOS, 0, fuera, mia, m24));
    CHECK(!cf_decide(CF_LOCAL, 0, fuera, mia, m24));
    CHECK(cf_decide(CF_LOCAL, 0, vecino, mia, m24));
    CHECK(!cf_decide(CF_NADIE, 0, vecino, mia, m24));
    CHECK(!cf_decide(CF_TODOS, 1, vecino, mia, m24));        /* cortado: nada entra */
    CHECK(!cf_decide(7, 0, vecino, mia, m24));               /* regla rara: no */
    TEST_MAIN_END("cortafuegos (SOMA_611)");
}
