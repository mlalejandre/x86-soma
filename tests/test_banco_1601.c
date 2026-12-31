/* SOMA_1601_BANCO: prueba de anfitrion del guion del banco del escritorio (src/core/banco_guion.h).
 *   - las escenas: siempre las mismas, con nombre y duracion, cinco ventanas en total y la opacidad dentro de lo que admite Ajustes;
 *   - el camino del puntero: un circulo que empieza y acaba en el mismo punto, sin salirse del radio y sin saltos (un arrastre creible);
 *   - el recorte del registro: desde la ultima linea que abre un banco, aunque haya otra anterior o la marca salga a mitad de linea;
 *   - los colores de la consola se quitan. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "banco_guion.h"

static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void)
{
    /* --- las escenas */
    int abiertas = 0, arrastres = 0, translucidas = 0;
    CK(BQ_N >= 5 && BQ_N <= 16, "%d escenas", BQ_N);
    for (int k = 0; k < BQ_N; k++) {
        const struct bq_escena *e = &bq_escenas[k];
        CK(e->nombre && e->nombre[0], "escena %d sin nombre", k);
        CK(e->ms >= 2000 && e->ms <= 20000 && e->ms % BQ_PASO_MS == 0, "escena %d: %u ms", k, e->ms);
        CK(e->accion == BQ_QUIETO || e->accion == BQ_RATON || e->accion == BQ_ARRASTRA, "escena %d: accion %d", k, e->accion);
        CK(e->opacidad == 0 || (e->opacidad >= 40 && e->opacidad < 100), "escena %d: opacidad %d", k, e->opacidad);
        int fin = 0;
        for (int j = 0; j < 5; j++) { if (!e->abre[j]) { fin = 1; break; } CK(e->abre[j][0] && !strchr(e->abre[j], ';'), "orden rara"); abiertas++; }
        CK(fin, "escena %d: la lista de ventanas no acaba en 0", k);
        if (e->accion != BQ_QUIETO) CK(abiertas > 0, "escena %d: mueve el puntero sin ninguna ventana", k);
        if (e->accion == BQ_ARRASTRA) arrastres++;
        if (e->opacidad) translucidas++;
        for (int j = 0; j < k; j++) CK(strcmp(bq_escenas[j].nombre, e->nombre) != 0, "dos escenas se llaman igual: %s", e->nombre);
    }
    CK(bq_escenas[0].accion == BQ_QUIETO && !bq_escenas[0].abre[0], "la primera escena es el escritorio vacio");
    CK(abiertas == 5, "%d ventanas en total (el criterio del plan son cinco)", abiertas);
    CK(arrastres >= 2 && translucidas >= 2, "falta arrastrar con ventanas opacas y translucidas");

    /* --- el circulo */
    for (int32_t r = 16; r <= 400; r += 37) {
        int32_t x, y, xa, ya;
        bq_circulo(0, 1000, 500, r, &x, &y); CK(x == 1000 && y == 500, "radio %d: el paso 0 no es el punto de partida (%d,%d)", r, x, y);
        bq_circulo(64, 1000, 500, r, &x, &y); CK(x == 1000 && y == 500, "radio %d: la vuelta no cierra", r);
        bq_circulo(32, 1000, 500, r, &x, &y); CK(x == 1000 - 2 * r && y == 500, "radio %d: el punto opuesto (%d,%d)", r, x, y);
        bq_circulo(16, 1000, 500, r, &x, &y); CK(x == 1000 - r && y == 500 + r, "radio %d: un cuarto de vuelta (%d,%d)", r, x, y);
        xa = 1000; ya = 500;
        for (uint32_t k = 1; k <= 200; k++) {
            bq_circulo(k, 1000, 500, r, &x, &y);
            int64_t dx = x - (1000 - r), dy = y - 500, d2 = dx * dx + dy * dy, sx = x - xa, sy = y - ya;
            CK(d2 <= (int64_t)(r + 1) * (r + 1) && d2 >= (int64_t)(r - 2) * (r - 2), "radio %d paso %u: fuera del circulo", r, k);
            CK(sx * sx + sy * sy <= (int64_t)(r / 8 + 2) * (r / 8 + 2), "radio %d paso %u: un salto de (%lld,%lld)", r, k, (long long)sx, (long long)sy);
            xa = x; ya = y;
        }
    }
    CK(bq_radio(1080) == 120 && bq_radio(600) == 100 && bq_radio(60) == 16 && bq_radio(2160) == 120, "radio del arrastre");

    /* --- el recorte del registro */
    const char *log = "arranque\n[BANCO] empieza uno viejo\n[BANCO] fin\notra cosa\nfalso [BANCO] empieza a mitad de linea\n[BANCO] empieza el bueno\n[BANCO] escena 1\n[BANCO] fin\n";
    int32_t i = bq_ultimo(log, (uint32_t)strlen(log));
    CK(i > 0 && strncmp(log + i, "[BANCO] empieza el bueno\n", 25) == 0, "empieza en %d", i);
    CK(bq_ultimo("nada de nada\n", 13) == -1, "sin marca");
    CK(bq_ultimo(BQ_MARCA, (uint32_t)strlen(BQ_MARCA)) == 0, "la marca al principio y sin nada detras");
    CK(bq_ultimo(BQ_MARCA, (uint32_t)strlen(BQ_MARCA) - 1u) == -1, "la marca cortada");
    CK(bq_ultimo("", 0) == -1, "registro vacio");

    /* --- los colores */
    char c[] = "\033[1;33m[ARRANQUE]\033[0m bien\033[", d[] = "sin colores", e[] = "\033[31";
    uint32_t n = bq_sin_color(c, (uint32_t)strlen(c)); c[n] = 0;
    CK(strcmp(c, "[ARRANQUE] bien") == 0, "queda \"%s\"", c);
    n = bq_sin_color(d, (uint32_t)strlen(d)); CK(n == 11 && strcmp(d, "sin colores") == 0, "se toco un texto sin colores");
    n = bq_sin_color(e, (uint32_t)strlen(e)); CK(n == 0, "una secuencia cortada: quedan %u", n);

    printf("test_banco_1601: %d comprobaciones, %d fallos\n", total, fallos);
    return fallos ? 1 : 0;
}
