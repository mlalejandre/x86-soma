/* SOMA_400_PRIMEROS_PASOS: la logica del asistente (src/ui/primeros_logica.h). */
#include <stdio.h>
#include <string.h>
#include "soma_test.h"
#include "primeros_logica.h"

static const char *g_hay[8];
static int existe(const char *r) { for (int i = 0; g_hay[i]; i++) if (!strcmp(g_hay[i], r)) return 1; return 0; }

int main(void)
{
    /* se abre solo en un SOMA sin configurar y que no esta en una prueba */
    g_hay[0] = "/etc/hostname"; g_hay[1] = "/etc/os-release"; g_hay[2] = 0;
    CHECK(pp_abrir_al_arrancar(existe, 0));
    CHECK(!pp_abrir_al_arrancar(existe, 1));
    CHECK(!pp_abrir_al_arrancar(0, 0));
    for (int i = 0; pp_ya_configurado[i]; i++) { g_hay[2] = pp_ya_configurado[i]; g_hay[3] = 0; CHECK(!pp_abrir_al_arrancar(existe, 0)); }
    g_hay[2] = "/etc/ui.conf"; CHECK(pp_abrir_al_arrancar(existe, 0));
    /* /etc/teclado.conf */
    CHECK_EQ_INT(pp_teclado_de_conf("es\n"), 1); CHECK_EQ_INT(pp_teclado_de_conf("us"), 0); CHECK_EQ_INT(pp_teclado_de_conf("  ES \n"), 1);
    CHECK_EQ_INT(pp_teclado_de_conf("teclado=us\n"), 0); CHECK_EQ_INT(pp_teclado_de_conf("\nteclado=es"), 1);
    CHECK_EQ_INT(pp_teclado_de_conf(""), -1); CHECK_EQ_INT(pp_teclado_de_conf("esp"), -1); CHECK_EQ_INT(pp_teclado_de_conf("fr"), -1);
    CHECK_EQ_INT(pp_teclado_de_conf(0), -1); CHECK_EQ_INT(pp_teclado_de_conf("u"), -1);
    /* pasos: con Siguiente se recorren todos en orden (bienvenida, teclado, ..., contrasena, ..., resumen) y con Atras se vuelve */
    {
        int seq[32], n = 0, p = PP_BIENVENIDA;
        while (p != PP_FIN && n < 32) { seq[n++] = p; p = pp_mueve(p, PPA_SIGUE); }
        CHECK(p == PP_FIN); CHECK_EQ_INT(n, pp_npasos());
        CHECK_EQ_INT(seq[0], PP_BIENVENIDA); CHECK_EQ_INT(seq[1], PP_TECLADO); CHECK_EQ_INT(seq[n - 1], PP_RESUMEN);
        CHECK(pp_indice(PP_TECLADO) < pp_indice(PP_CLAVE) && pp_indice(PP_CLAVE) < pp_indice(PP_RESUMEN));
        for (int i = n - 1; i > 0; i--) CHECK_EQ_INT(pp_mueve(seq[i], PPA_ATRAS), seq[i - 1]);
        CHECK_EQ_INT(pp_mueve(PP_BIENVENIDA, PPA_ATRAS), PP_BIENVENIDA);
        for (int i = 0; i < n; i++) { CHECK_EQ_INT(pp_mueve(seq[i], PPA_SALIR), PP_FIN); CHECK_EQ_INT(pp_mueve(seq[i], 0), seq[i]); CHECK(pp_nombre(seq[i])[0] != 0); }
        for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) CHECK(seq[i] != seq[j]);
    }
    CHECK_EQ_INT(pp_mueve(-1, PPA_SIGUE), PP_FIN); CHECK_EQ_INT(pp_mueve(PP_FIN, PPA_ATRAS), PP_FIN);
    /* la tarjeta y los botones caben en la pantalla y no se pisan (de 640x480 a 3840x2160) */
    static const uint32_t res[][2] = { { 640, 480 }, { 1024, 768 }, { 1280, 720 }, { 1920, 1080 }, { 3840, 2160 } };
    for (unsigned k = 0; k < sizeof res / sizeof res[0]; k++) {
        uint32_t w = res[k][0], h = res[k][1];
        struct pp_rect t = pp_tarjeta(w, h);
        CHECK(t.x >= 0 && t.y >= 0 && t.x + t.w <= (int32_t)w && t.y + t.h <= (int32_t)h);
        struct pp_rect b[3] = { pp_boton(w, h, 0), pp_boton(w, h, 1), pp_boton(w, h, 2) }, o[2] = { pp_opcion(w, h, 0), pp_opcion(w, h, 1) };
        for (int i = 0; i < 3; i++) CHECK(b[i].x >= t.x && b[i].y >= t.y && b[i].x + b[i].w <= t.x + t.w && b[i].y + b[i].h <= t.y + t.h);
        for (int i = 0; i < 2; i++) CHECK(o[i].x >= t.x && o[i].x + o[i].w <= t.x + t.w && o[i].y + o[i].h + 20 < b[0].y);
        CHECK(o[0].x + o[0].w < o[1].x);
        CHECK(b[1].x + b[1].w < b[0].x);
        CHECK(pp_dentro(b[0], b[0].x, b[0].y) && !pp_dentro(b[0], b[0].x + b[0].w, b[0].y) && !pp_dentro(b[0], b[0].x - 1, b[0].y));
    }
    TEST_MAIN_END("primeros_400");
}
