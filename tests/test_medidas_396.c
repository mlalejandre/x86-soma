/* SOMA_396_RENDIMIENTO: histograma y percentiles de src/core/medidas.c. */
#include <string.h>
#include "soma_test.h"
#include "medidas.h"

int main(void)
{
    static struct med_hist h, v;
    CHECK_EQ_INT((int)med_percentil(&h, 50), 0);
    for (uint32_t i = 1; i <= 100; i++) med_pon(&h, i);               /* 1..100 ms */
    CHECK_EQ_INT((int)h.n, 100); CHECK_EQ_INT((int)h.max, 100);
    CHECK_EQ_INT((int)med_percentil(&h, 50), 50); CHECK_EQ_INT((int)med_percentil(&h, 95), 95);
    CHECK_EQ_INT((int)med_percentil(&h, 99), 99); CHECK_EQ_INT((int)med_percentil(&h, 100), 100);
    CHECK_EQ_INT((int)med_percentil(&h, 1), 1); CHECK_EQ_INT((int)med_percentil(&h, 0), 1);
    CHECK_EQ_INT((int)med_mas_de(&h, 50), 50); CHECK_EQ_INT((int)med_mas_de(&h, 100), 0);
    med_pon(&h, 900); med_pon(&h, 5000);                               /* por encima del ultimo cubo: el maximo real */
    CHECK_EQ_INT((int)h.max, 5000); CHECK_EQ_INT((int)med_percentil(&h, 100), 5000); CHECK_EQ_INT((int)med_mas_de(&h, 199), 2);
    /* 16 ms casi siempre, con algun tiron */
    for (int i = 0; i < 97; i++) med_pon(&v, 16);
    med_pon(&v, 70); med_pon(&v, 80); med_pon(&v, 120);
    CHECK_EQ_INT((int)med_percentil(&v, 50), 16); CHECK_EQ_INT((int)med_percentil(&v, 95), 16); CHECK_EQ_INT((int)med_percentil(&v, 99), 80);
    char t[640]; uint32_t n = med_formatea(&v, &h, 12000, t, sizeof t);
    CHECK(n == strlen(t)); CHECK(strstr(t, "ultimos 12 s") != 0); CHECK(strstr(t, "fotogramas: 100") != 0);
    CHECK(strstr(t, "p50 16 ms") != 0); CHECK(strstr(t, "lentos (mas de 50 ms): 3") != 0); CHECK(strstr(t, "102 muestras") != 0);
    static struct med_hist z;
    n = med_formatea(&z, &z, 0, t, sizeof t); CHECK(strstr(t, "fotogramas: 0") != 0); CHECK(strstr(t, "sin muestras") != 0);
    char c[20]; n = med_formatea(&v, &h, 1000, c, sizeof c); CHECK(n == 19 && c[19] == 0);   /* no se sale del buffer */
    TEST_MAIN_END("medidas_396");
}
