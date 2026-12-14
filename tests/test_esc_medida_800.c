/* SOMA_800_ESCRITORIO_MEDIR: la parte pura de escritorio medir (src/ui/esc_medida.c) */
#include <stdio.h>
#include <string.h>
#include "esc_medida.h"

static int fails, checks;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static const char *nombre(int a) { return a == 3 ? "Consolas" : a == 5 ? "Archivos" : a == 7 ? "Navegador web" : ""; }
static struct esc_med M;
static char T[4096];

int main(void)
{
    escm_reinicia(&M, 1000000); M.activa = 1;
    uint32_t n = escm_informe(&M, 2000000, nombre, T, sizeof T);
    CK(n == strlen(T) && strstr(T, "ninguna vuelta"), "sin vueltas:\n%s", T);
    for (int i = 0; i < 100; i++) escm_vuelta(&M, i < 90 ? 2000 : i < 98 ? 20000 : 60000);   /* 90 de 2 ms, 8 de 20, 2 de 60 */
    for (int i = 0; i < 40; i++) escm_pinta(&M, 3, 4000);                                  /* Consolas: 40 x 4 ms = 160 ms */
    for (int i = 0; i < 10; i++) escm_pinta(&M, 5, 1000 + i * 100);                         /* Archivos: 14,5 ms */
    escm_pinta(&M, 7, 30000);                                                               /* el navegador, una vez, 30 ms */
    escm_pinta(&M, -1, 5); escm_pinta(&M, ESC_APPS, 5);                                     /* fuera de rango: no cuenta */
    escm_recompone(&M, 8000); escm_recompone(&M, 12000);
    for (int i = 0; i < 50; i++) escm_volcado(&M, 1000, 200000);
    M.lat_completos = 12; M.lat_barra = 290; M.lat_al_dia = 41;                             /* SOMA_801 */
    n = escm_informe(&M, 11000000, nombre, T, sizeof T);                                    /* 10 s */
    CK(strstr(T, "latidos: 12 completos y 290 solo de la barra; la ventana de arriba ya estaba al d\303\255a 41 veces"), "SOMA_801: latidos:\n%s", T);
    CK(n == strlen(T) && n > 400, "informe de %u bytes", n);
    CK(strstr(T, "Medida del escritorio: 10 s"), "cabecera:\n%s", T);
    CK(strstr(T, "vueltas del escritorio: 100 (10 por segundo); trabajando: media 4,60 ms, p95 20 ms, peor 60,00 ms"), "vueltas:\n%s", T);
    CK(strstr(T, "16 ms (un cuadro de pantalla): 10;") && strstr(T, "50 ms (se nota al mover el rat\303\263n): 2"), "vueltas largas:\n%s", T);
    CK(strstr(T, "ocupado por el escritorio: 4,6 %"), "ocupado:\n%s", T);
    CK(strstr(T, "recomponer el escritorio entero: 2 veces, media 10,00 ms, peor 12,00 ms, en total 20,00 ms"), "recomponer:\n%s", T);
    CK(strstr(T, "volcar a la pantalla: 50 veces, media 1,00 ms") && strstr(T, "1000 mil puntos por segundo"), "volcar:\n%s", T);
    const char *c = strstr(T, "Consolas"), *w = strstr(T, "Navegador web"), *a = strstr(T, "Archivos");
    CK(c && w && a && c < w && w < a, "de la que mas tiempo se llevo a la que menos:\n%s", T);
    CK(strstr(T, "    Consolas              40 veces, media 4,00 ms, peor 4,00 ms, en total 160,00 ms"), "columnas:\n%s", T);
    CK(strstr(T, "Navegador web         1 vez, media 30,00 ms"), "una vez:\n%s", T);
    CK(strstr(T, "Archivos              10 veces, media 1,45 ms, peor 1,90 ms"), "Archivos:\n%s", T);
    /* se corta sin salirse */
    char corto[64]; memset(corto, 'x', sizeof corto);
    n = escm_informe(&M, 11000000, nombre, corto, 40);
    CK(n < 40 && corto[39] == 0 && corto[40] == 'x', "cortado: %u", n);
    /* reiniciar deja la medida activa y a cero */
    escm_reinicia(&M, 5); CK(M.activa == 1 && M.vuelta.n == 0 && M.app[3].n == 0 && M.t0_us == 5, "reinicia");
    printf("test_esc_medida_800: %d comprobaciones, %d fallos\n", checks, fails);
    return fails != 0;
}
