/* SOMA_759_BANCO_SNES: src/apps/emu_medida.c (la orden megadrive medir): que cuenta bien los cuadros, los huecos entre ellos, los
 * costes y el sonido, que una pausa no cuenta como tiron, y que el informe dice lo que tiene que decir. */
#include <stdio.h>
#include <string.h>
#include "emu_medida.h"

static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static struct emu_med M;
static char T[4096];

int main(void)
{
    em_reinicia(&M); M.activa = 1;
    /* 600 cuadros a 60 Hz, dibujados; uno de cada 100 llega tarde (33 ms: un tiron) */
    uint64_t t = 1000000;
    for (int i = 0; i < 600; i++) {
        t += (i % 100 == 50) ? 33333 : 16667;
        em_cuadro(&M, 1, t, 3000 + (uint32_t)(i % 7) * 100, 8000, 12000);
        em_visto(&M, t + 400);
        em_sonido(&M, 1, 180 + (uint32_t)(i % 20), 50, i < 300 ? 2 : 3);   /* un corte a mitad */
    }
    M.jugado_ms = 10000;
    CK(M.cuadros == 600 && M.pintados == 600 && M.saltados == 0, "cuadros %u %u %u", M.cuadros, M.pintados, M.saltados);
    CK(M.hechos.n == 599 && M.vistos.n == 599, "599 huecos entre 600 cuadros: %u %u", M.hechos.n, M.vistos.n);
    CK(med_mas_de(&M.vistos, 25) == 6, "6 tirones: %u", med_mas_de(&M.vistos, 25));
    CK(med_percentil(&M.vistos, 50) == 17, "mediana 17 ms: %u", med_percentil(&M.vistos, 50));
    CK(M.emu.n == 600 && M.emu.max == 3600 && M.emu.suma / M.emu.n >= 3200 && M.emu.suma / M.emu.n <= 3400, "coste de emular: media %llu, peor %u",
       (unsigned long long)(M.emu.suma / M.emu.n), M.emu.max);
    CK(M.fil.max == 8000 && M.ida.max == 12000, "filtro e ida");
    CK(M.con_sonido == 600 && M.cola_min == 180 && M.cola_max == 199 && M.huecos == 1, "sonido: %u, cola %u-%u, %u cortes", M.con_sonido, M.cola_min, M.cola_max, M.huecos);
    /* sin dibujar: cuenta como saltado y no mueve el reloj de los dibujados */
    em_cuadro(&M, 0, t + 16667, 3000, 0, 4000);
    CK(M.saltados == 1 && M.hechos.n == 599 && M.fil.n == 600, "un cuadro sin dibujar");
    /* una pausa larga: el hueco no cuenta */
    em_pausa(&M);
    em_cuadro(&M, 1, t + 5000000, 3000, 8000, 12000); em_visto(&M, t + 5000400);
    CK(M.hechos.n == 599 && M.vistos.n == 599 && M.hechos.max < 100, "tras una pausa no hay hueco de 5 s: max %u", M.hechos.max);
    /* el contador de cortes de la tarjeta vuelve a empezar al reabrir: no cuenta al reves */
    em_sonido(&M, 1, 150, 40, 0);
    CK(M.huecos == 1, "tras la pausa, el contador de la tarjeta no resta: %u", M.huecos);
    em_sonido(&M, 0, 999, 0, 99);
    CK(M.cola_max == 199, "con el sonido cerrado no se apunta nada");
    /* el informe */
    strcpy(M.titulo, "Juego de prueba"); strcpy(M.sistema, "Super Nintendo"); strcpy(M.filtro_txt, "CRT");
    M.dest_w = 1280; M.dest_h = 960; M.sis_w = 256; M.sis_h = 224;
    em_ajuste(&M, 300); em_ajuste(&M, -1250); em_ajuste(&M, 50);       /* SOMA_795_RITMO */
    em_retrazo(&M, 2000); em_retrazo(&M, 9000);                          /* SOMA_796_CAMINO */
    M.fil_dos = 7;                                                       /* SOMA_797_CRT */
    uint32_t n = em_informe(&M, T, sizeof T);
    CK(strstr(T, "esperando al retrazado: media 5,50 ms, peor 9,00 ms"), "SOMA_796: el retrazado:\n%s", T);
    CK(strstr(T, "modo de imagen en dos n\303\272cleos: 7 de 601 cuadros"), "SOMA_797: en dos nucleos:\n%s", T);
    CK(strstr(T, "sonido por delante: media ") && strstr(T, "ajuste fino del sonido: media -0,03 %, entre -0,13 % y +0,03 %"), "SOMA_795: la media y el ajuste:\n%s", T);
    CK(n == strlen(T) && n > 300, "informe de %u bytes", n);
    CK(strstr(T, "Juego de prueba (Super Nintendo)") && strstr(T, "CRT a 1280x960") && strstr(T, "256x224") && strstr(T, "con sonido"), "cabecera:\n%s", T);
    CK(strstr(T, "6 tirones (>25 ms)") && strstr(T, "36 y 0 por minuto"), "tirones por minuto:\n%s", T);
    CK(strstr(T, "emular un cuadro: media 3,") && strstr(T, "peor 3,60 ms") && strstr(T, "modo de imagen: media 8,00 ms"), "costes:\n%s", T);
    CK(strstr(T, "entre 150 y 199 ms") && strstr(T, "1 cortes del sonido"), "sonido:\n%s", T);
    CK(strstr(T, "60 dibujados por segundo"), "por segundo:\n%s", T);
    /* SOMA_914_MEDIR_VISTOS: con el barrido leido, la linea de los cuadros que recoge el escritorio no cuenta tirones (no es lo que
     * se ve) y remite a la de los retrazados */
    {   struct emu_med B = M; static char U[16384];
        B.bar.hay = 1; B.bar.cuadros = 600; B.bar.retr1 = 600; B.bar.copias = 600; B.bar.cuadro_us = 16661; B.bar.activas = 1080; B.bar.totales = 1112;
        em_informe(&B, U, sizeof U);
        CK(strstr(U, "entre cuadros que recoge el escritorio: mediana ") && strstr(U, "no es lo que se ve") && !strstr(U, "llegan a la ventana (lo que se ve)"),
           "SOMA_914: con barrido, la linea dice que no es lo que se ve:\n%s", U);
        const char *l = strstr(U, "recoge el escritorio"); const char *e = l ? strchr(l, '\n') : 0;
        char lin[400]; size_t ll = l && e ? (size_t)(e - l) : 0; if (ll >= sizeof lin) ll = sizeof lin - 1;
        if (l) memcpy(lin, l, ll);
        lin[ll] = 0;
        CK(l && e && !strstr(lin, "tirones"), "SOMA_914: y no cuenta tirones");
        CK(strstr(U, "cuadros nuevos del juego en pantalla: 600"), "SOMA_914: la de los retrazados sigue:\n%s", U);
        em_informe(&M, T, sizeof T);
        CK(strstr(T, "entre cuadros que llegan a la ventana (lo que se ve): "), "SOMA_914: sin barrido, como antes");
    }
    /* un informe que no cabe se corta sin salirse */
    char c[40]; memset(c, 'x', sizeof c);
    n = em_informe(&M, c, 32);
    CK(n <= 31 && c[n] == 0 && c[31] == 0 && c[32] == 'x', "cortado a 32: %u", n);
    /* sin jugar */
    em_reinicia(&M); M.activa = 1;
    em_informe(&M, T, sizeof T);
    CK(strstr(T, "no se ha jugado mientras se med") && strstr(T, "sin sonido") && M.activa == 1, "sin jugar:\n%s", T);
    printf("test_emu_medida_759: %d comprobaciones, %d fallos\n", total, fallos);
    return fallos ? 1 : 0;
}
