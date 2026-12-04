/* SOMA_469_HZ_ORBE: prueba del anfitrion de la geometria del orbe minimo (src/ui/horizonte_orbe.h).
 * - el seno entero es simetrico, va de -1024 a 1024 y no se sale de la tabla en ningun angulo;
 * - a cualquier alto de pantalla (200..4320) los semiejes son positivos y todo punto de toda orbita, en cualquier inclinacion,
 *   cae dentro de la caja del orbe (ext) y no la caja de las capas del escritorio (R*3/2+8 con R = h/5 entre 100 y 300);
 * - cada orbita se cierra (el ultimo tramo acaba donde empezo el primero) y la mitad de los puntos estan delante del disco;
 * - la caja cabe en la pantalla de 1024x768 sin tapar la zona del texto del orbe (142 px por encima del centro a 1080). */
#include <stdio.h>
#include <stdlib.h>
#include "../src/ui/horizonte_orbe.h"

static int fallos, n;
#define CK(c, ...) do { n++; if (!(c)) { fallos++; printf("  FALLO: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void)
{
    for (uint32_t a = 0; a < 4096u; ++a) {
        int32_t s = hz_sin(a);
        CK(s >= -1024 && s <= 1024, "seno fuera de rango en %u", a);
        CK(hz_sin(a) == -hz_sin(1024u - (a & 1023u)) || (a & 1023u) == 0, "seno no impar en %u", a);
    }
    CK(hz_sin(0) == 0 && hz_sin(256) == 1024 && hz_sin(512) == 0 && hz_sin(768) == -1024, "seno en los cuadrantes");
    CK(hz_cos(0) == 1024 && hz_cos(512) == -1024, "coseno");

    for (uint32_t h = 200; h <= 4320; h += 7) {
        struct hz_orbe_g g; hz_orbe_geom(h, &g);
        CK(g.rc >= 18 && g.rc <= 44, "radio del disco %d a %u", g.rc, h);
        int32_t R = (int32_t)h / 5; if (R < 100) R = 100; if (R > 300) R = 300;
        CK(g.ext <= R * 3 / 2 + 8, "la caja del orbe (%d) se sale de la capa del escritorio (%d) a %u", g.ext, R * 3 / 2 + 8, h);
        for (int i = 0; i < HZ_ORB_N; ++i) {
            CK(g.a[i] > g.rc && g.b[i] > 0 && g.b[i] < g.a[i], "semiejes de la orbita %d a %u", i, h);
            CK(g.b[i] <= g.rc * 13 / 10, "la orbita %d no llega a cruzar el disco a %u", i, h);
            for (uint32_t incl = 0; incl < 1024u; incl += 31u) {
                int delante_n = 0, x0 = 0, y0 = 0;
                for (int k = 0; k <= HZ_ORB_SEG; ++k) {
                    int32_t x, y; int d;
                    hz_orbe_punto(g.a[i], g.b[i], incl, (uint32_t)(k * 1024 / HZ_ORB_SEG), &x, &y, &d);
                    if (k == 0) { x0 = x; y0 = y; }
                    if (k < HZ_ORB_SEG) delante_n += d;
                    CK(abs(x) <= g.ext * 16 && abs(y) <= g.ext * 16, "punto fuera de la caja (orbita %d, h %u)", i, h);
                    if (k == HZ_ORB_SEG) CK(x == x0 && y == y0, "la orbita %d no se cierra", i);
                }
                CK(delante_n >= HZ_ORB_SEG / 2 - 1 && delante_n <= HZ_ORB_SEG / 2 + 1, "mitad delante (%d)", delante_n);
            }
        }
    }
    {   /* a 1080 la orbita mas alta no llega a la linea del texto del orbe (142 px por encima del centro) */
        struct hz_orbe_g g; hz_orbe_geom(1080, &g);
        int32_t maxy = 0;
        for (int i = 0; i < HZ_ORB_N; ++i)
            for (uint32_t incl = 0; incl < 1024u; incl += 8u)
                for (int k = 0; k < HZ_ORB_SEG; ++k) {
                    int32_t x, y; int d; hz_orbe_punto(g.a[i], g.b[i], incl, (uint32_t)(k * 1024 / HZ_ORB_SEG), &x, &y, &d);
                    if (-y / 16 > maxy) maxy = -y / 16;
                }
        CK(maxy < 130, "a 1080 la orbita sube %d px (el texto del orbe acaba 132 px por encima del centro)", maxy);
    }
    for (uint64_t ms = 0; ms < 600000u; ms += 997u)
        for (int i = 0; i < HZ_ORB_N; ++i) {
            CK(hz_orbe_incl(i, ms, 0) < 1024u && hz_orbe_incl(i, ms, 1) < 1024u, "inclinacion fuera de rango");
        }
    printf("test_hz_orbe_469: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
