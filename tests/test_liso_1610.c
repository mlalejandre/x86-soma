/* SOMA_1610_ARRASTRE_LISO: prueba de anfitrion de fb_liso.h con un panel simulado: el barrido recorre 1112 lineas en 16670 us y la copia
 * baja por la zona mucho mas deprisa. Empezando en cualquier momento, con la espera la imagen que ensena el panel es toda vieja o toda
 * nueva; sin ella, en muchos momentos sale partida (es lo que se veia en el T480s). */
#include <stdio.h>
#include "fb_liso.h"
static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { if (fallos++ < 10) { printf("FALLO %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)
enum { ALTO = 1080, LINEAS = 1112, CUADRO = 16670 };
static double linea_en(double t) { double f = t / CUADRO; f -= (double)(long)f; return f * LINEAS; }
/* 1 = el pase del barrido por la zona [y0, y1) ve parte vieja y parte nueva. La copia empieza en t0 (us) y tarda dur */
static int partida(double t0, int y0, int y1, double dur)
{
    int nuevas = 0, viejas = 0;
    /* el pase que esta en marcha en t0, o el siguiente si ya acabo con la zona */
    double inicio = t0 - linea_en(t0) * CUADRO / LINEAS;
    if (linea_en(t0) >= y1) inicio += CUADRO;
    for (int y = y0; y < y1; y++) { double ve = inicio + (double)y * CUADRO / LINEAS, copia = t0 + dur * (y - y0 + 1) / (y1 - y0); if (copia <= ve) nuevas++; else viejas++; }
    return nuevas && viejas;
}
int main(void)
{
    int32_t a, b;
    int32_t v[3][4] = { { 0, 0, 1920, 56 }, { 300, 200, 920, 800 }, { 340, 210, 960, 810 } };
    CK(liso_zona(&v[0][0], 3, ALTO, &a, &b) == 1 && a == 200 - LISO_MARGEN && b == 810, "la barra no cuenta; la zona es la de la ventana, vieja y nueva (%d, %d)", a, b);
    CK(liso_zona(&v[0][0], 1, ALTO, &a, &b) == 0, "solo la barra: nada que esperar");
    int32_t p[1][4] = { { 500, 500, 520, 530 } }; CK(liso_zona(&p[0][0], 1, ALTO, &a, &b) == 0, "solo el puntero: nada");
    int32_t g[1][4] = { { 0, 20, 1920, 1200 } }; CK(liso_zona(&g[0][0], 1, ALTO, &a, &b) == 1 && a == 0 && b == ALTO, "se recorta a la pantalla");
    CK(liso_zona(&g[0][0], 0, ALTO, &a, &b) == 0, "sin rectangulos, nada");
    /* todas las alturas de ventana y todos los momentos */
    int sin = 0, con = 0, n = 0; double peor = 0;
    for (int y0 = 0; y0 < 700; y0 += 37) for (int h = 200; y0 + h <= ALTO; h += 170) for (int t = 0; t < CUADRO; t += 61) for (int d = 300; d <= 1700; d += 700) {
        n++; sin += partida(t, y0, y0 + h, d);
        int32_t r[4] = { 100, y0, 700, y0 + h }, z0, z1; double e = t;
        if (liso_zona(r, 1, ALTO, &z0, &z1)) { double l = linea_en(t); if (l >= z0 && l < z1) e = t + (z1 - l) * CUADRO / LINEAS + 1; }
        if (e - t > peor) peor = e - t;
        con += partida(e, y0, y0 + h, d);
    }
    CK(sin * 10 > n, "sin esperar tendria que salir partida a menudo (%d de %d)", sin, n);
    CK(con == 0, "esperando no puede salir partida nunca (%d de %d)", con, n);
    CK(peor < CUADRO + 5, "nunca se espera mas de un cuadro (%.0f us)", peor);
    printf("test_liso_1610: %d comprobaciones, %d fallos (partidas sin esperar: %d %%; esperando: %d de %d)\n", total, fallos, sin * 100 / n, con, n);
    return fallos != 0;
}
