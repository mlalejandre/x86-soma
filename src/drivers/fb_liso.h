/* SOMA_1610_ARRASTRE_LISO: que lineas hay que dejar libres del barrido antes de copiar un fotograma del arrastre. Sin tocar el sistema.
 *
 * El panel dibuja la pantalla linea a linea, de arriba abajo, sesenta veces por segundo. Si se copia una ventana en su sitio nuevo
 * mientras el barrido la esta recorriendo, la parte de arriba sale en el sitio viejo y la de abajo en el nuevo: al mover rapido hacia un
 * lado, un escalon. La copia es mucho mas rapida que el barrido (0,3 ms contra 16,7), asi que basta con empezarla cuando el barrido
 * este por debajo de la zona, o por encima a mas de LISO_MARGEN lineas (lo que tarda en mezclarse y copiarse, con holgura). */
#ifndef SOMA_FB_LISO_H
#define SOMA_FB_LISO_H
#include <stdint.h>
#define LISO_MARGEN 128          /* lineas: casi 2 ms a 60 Hz */
#define LISO_ALTO   72           /* lo que no es mas alto no cuenta: la barra (que no se mueve) y el puntero */
/* rect[i] = x0, y0, x1, y1. 1 y la zona en *z0, *z1 (con el margen por arriba); 0 = nada que esperar */
static inline int liso_zona(const int32_t *rect, int n, int32_t alto, int32_t *z0, int32_t *z1)
{
    int32_t a = 0x7FFFFFFF, b = -1;
    for (int i = 0; i < n; i++, rect += 4) {
        if (rect[3] - rect[1] <= LISO_ALTO) continue;
        if (rect[1] < a) a = rect[1];
        if (rect[3] > b) b = rect[3];
    }
    if (b <= a) return 0;
    a -= LISO_MARGEN;
    *z0 = a < 0 ? 0 : a; *z1 = b > alto ? alto : b;
    return *z1 > *z0;
}
#endif
