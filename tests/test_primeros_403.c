/* SOMA_403_PRIMEROS_MEMORIA: la logica de los pasos de memoria y detalles (src/ui/primeros_logica.h). */
#include <stdio.h>
#include <string.h>
#include "soma_test.h"
#include "primeros_logica.h"

int main(void)
{
    /* memoria y detalles van despues de la IA y antes del resumen */
    CHECK_EQ_INT(pp_mueve(PP_IA, PPA_SIGUE), PP_MEMORIA); CHECK_EQ_INT(pp_mueve(PP_MEMORIA, PPA_SIGUE), PP_DETALLES);
    CHECK_EQ_INT(pp_mueve(PP_DETALLES, PPA_SIGUE), PP_RESUMEN); CHECK_EQ_INT(pp_mueve(PP_DETALLES, PPA_ATRAS), PP_MEMORIA);
    CHECK(!strcmp(pp_nombre(PP_MEMORIA), "Memoria")); CHECK(!strcmp(pp_nombre(PP_DETALLES), "Detalles"));
    /* lo que dice `memoria config` */
    const char *t = "activa=1 ingesta=0 sueno=1 sueno_s=90 hechos=10 episodios=20 emb_url=http://10.0.2.2:8089 emb_modelo=bge-m3 emb_motor=servidor";
    char v[96];
    CHECK(pp_conf_valor(t, "activa", v, sizeof v) && !strcmp(v, "1"));
    CHECK(pp_conf_valor(t, "ingesta", v, sizeof v) && !strcmp(v, "0"));
    CHECK(pp_conf_valor(t, "emb_url", v, sizeof v) && !strcmp(v, "http://10.0.2.2:8089"));
    CHECK(pp_conf_valor(t, "emb_motor", v, sizeof v) && !strcmp(v, "servidor"));
    CHECK(pp_conf_valor(t, "sueno", v, sizeof v) && !strcmp(v, "1"));          /* no confunde sueno con sueno_s */
    CHECK(pp_conf_valor(t, "sueno_s", v, sizeof v) && !strcmp(v, "90"));
    CHECK(!pp_conf_valor(t, "url", v, sizeof v) && !v[0]);                    /* solo la clave entera */
    CHECK(!pp_conf_valor(t, "emb", v, sizeof v));
    CHECK(pp_conf_valor("emb_url= hechos=3", "emb_url", v, sizeof v) && !v[0]); /* vacio vale */
    { char c[4]; CHECK(pp_conf_valor(t, "emb_url", c, sizeof c) && !strcmp(c, "htt")); }   /* se corta sin pasarse */
    CHECK(!pp_conf_valor(0, "activa", v, sizeof v)); CHECK(!pp_conf_valor(t, "", v, sizeof v));
    /* ciclos */
    CHECK_EQ_INT(pp_ciclo(0, -1, 3), 2); CHECK_EQ_INT(pp_ciclo(2, 1, 3), 0); CHECK_EQ_INT(pp_ciclo(1, 1, 3), 2); CHECK_EQ_INT(pp_ciclo(5, 1, 0), 0);
    /* las filas de ajustes caben (hasta 4) por encima de los botones */
    static const uint32_t res[][2] = { { 1024, 768 }, { 1280, 720 }, { 1920, 1080 }, { 3840, 2160 } };
    for (unsigned k = 0; k < 4; k++) {
        struct pp_rect t2 = pp_tarjeta(res[k][0], res[k][1]);
        for (int i = 0; i < 4; i++) { struct pp_rect r = pp_fila_aj(res[k][0], res[k][1], i); CHECK(r.x >= t2.x && r.x + r.w <= t2.x + t2.w && r.y + r.h < pp_boton(res[k][0], res[k][1], 0).y); }
    }
    TEST_MAIN_END("primeros_403");
}
