/* SOMA_402_PRIMEROS_IA: la logica del paso de la IA (src/ui/primeros_logica.h). */
#include <stdio.h>
#include <string.h>
#include "soma_test.h"
#include "primeros_logica.h"

int main(void)
{
    /* la IA va despues de la contrasena (asi la clave queda en el llavero) y antes del resumen */
    CHECK_EQ_INT(pp_mueve(PP_CLAVE, PPA_SIGUE), PP_IA); CHECK_EQ_INT(pp_mueve(PP_IA, PPA_ATRAS), PP_CLAVE);
    CHECK(pp_indice(PP_IA) < pp_indice(PP_RESUMEN)); CHECK(!strcmp(pp_nombre(PP_IA), "IA"));
    /* la lista de modelos de llm_list_models: una por linea */
    char b[256]; const char *m[PP_MODELOS_MAX];
    strcpy(b, "qwen2.5-7b\r\n  llama-3.1-8b  \n\n\nmistral-small\n");
    int n = pp_parte_lineas(b, m, PP_MODELOS_MAX);
    CHECK_EQ_INT(n, 3); CHECK(!strcmp(m[0], "qwen2.5-7b")); CHECK(!strcmp(m[1], "llama-3.1-8b")); CHECK(!strcmp(m[2], "mistral-small"));
    strcpy(b, "solo"); CHECK_EQ_INT(pp_parte_lineas(b, m, PP_MODELOS_MAX), 1); CHECK(!strcmp(m[0], "solo"));
    strcpy(b, ""); CHECK_EQ_INT(pp_parte_lineas(b, m, PP_MODELOS_MAX), 0);
    strcpy(b, " \n\t\n"); CHECK_EQ_INT(pp_parte_lineas(b, m, PP_MODELOS_MAX), 0);
    strcpy(b, "a\nb\nc\nd"); CHECK_EQ_INT(pp_parte_lineas(b, m, 2), 2);
    CHECK_EQ_INT(pp_parte_lineas(0, m, 4), 0);
    /* la ventana de filas sigue a la seleccion */
    CHECK_EQ_INT(pp_desde(0, 5, 3), 0); CHECK_EQ_INT(pp_desde(10, 5, 30), 8); CHECK_EQ_INT(pp_desde(29, 5, 30), 25); CHECK_EQ_INT(pp_desde(1, 5, 30), 0);
    for (int s = 0; s < 30; s++) { int d = pp_desde(s, 5, 30); CHECK(d <= s && s < d + 5 && d >= 0 && d + 5 <= 30); }
    /* las tres tarjetas caben, en fila y sin pisarse, de 640x480 a 3840x2160 */
    static const uint32_t res[][2] = { { 640, 480 }, { 1280, 720 }, { 1920, 1080 }, { 3840, 2160 } };
    for (unsigned k = 0; k < 4; k++) {
        struct pp_rect t = pp_tarjeta(res[k][0], res[k][1]);
        for (int i = 0; i < 3; i++) {
            struct pp_rect o = pp_opcion3(res[k][0], res[k][1], i);
            CHECK(o.x >= t.x && o.x + o.w <= t.x + t.w && o.y + o.h < pp_boton(res[k][0], res[k][1], 0).y);
            if (i) CHECK(pp_opcion3(res[k][0], res[k][1], i - 1).x + o.w < o.x);
        }
    }
    TEST_MAIN_END("primeros_402");
}
