/* SOMA_1601_BANCO: el guion del banco del escritorio (orden `escritorio banco`), en limpio: las escenas, el camino del puntero y el recorte
 * del registro. No toca el sistema: lo usan src/core/banco_esc.c y tests/test_banco_1601.c. Ver docs/PARCHE_1601_BANCO.md. */
#ifndef SOMA_BANCO_GUION_H
#define SOMA_BANCO_GUION_H
#include <stdint.h>

enum { BQ_QUIETO = 0, BQ_RATON, BQ_ARRASTRA };
struct bq_escena {
    const char *nombre;
    const char *abre[5];         /* ordenes que abren ventanas antes de medir; acaba en 0 */
    int opacidad;                /* 0 = la que haya; si no, el tanto por ciento que se pone mientras dura */
    int accion;                  /* BQ_* */
    uint32_t ms;                 /* lo que se mide */
};
#define BQ_PASO_MS 16u           /* el puntero se mueve a cada cuadro de un panel de 60 Hz */
#define BQ_MARCA "[BANCO] empieza"

/* Siempre las mismas, en el mismo orden: asi dos pasadas se pueden comparar. La ultima ventana que se abre es la que queda delante. */
static const struct bq_escena bq_escenas[] = {
    { "escritorio vacio",                        { 0 },                                            0,  BQ_QUIETO,   6000 },
    { "una ventana quieta",                      { "calculadora", 0 },                             0,  BQ_QUIETO,   6000 },
    { "cinco ventanas quietas",                  { "paint", "terminal", "ajustes", "archivos", 0 }, 0, BQ_QUIETO,   6000 },
    { "el puntero sobre la ventana de delante",  { 0 },                                            0,  BQ_RATON,    6000 },
    { "arrastrar la ventana de delante",         { 0 },                                            0,  BQ_ARRASTRA, 6000 },
    { "cinco ventanas translucidas quietas",     { 0 },                                            85, BQ_QUIETO,   6000 },
    { "arrastrar con las ventanas translucidas", { 0 },                                            85, BQ_ARRASTRA, 6000 },
};
#define BQ_N ((int)(sizeof bq_escenas / sizeof bq_escenas[0]))

/* un circulo de 64 pasos (una vuelta por segundo a 16 ms el paso): coseno por 1024 */
static const int16_t bq_cos64[64] = { 1024, 1019, 1004, 980, 946, 903, 851, 792, 724, 650, 569, 483, 392, 297, 200, 100, 0, -100, -200, -297, -392, -483, -569, -650, -724, -792, -851, -903, -946, -980, -1004, -1019, -1024, -1019, -1004, -980, -946, -903, -851, -792, -724, -650, -569, -483, -392, -297, -200, -100, 0, 100, 200, 297, 392, 483, 569, 650, 724, 792, 851, 903, 946, 980, 1004, 1019 };
/* el punto del paso `paso` de un circulo de radio r que EMPIEZA en (x0, y0) (el centro queda a su izquierda): el paso 0 y el 64 son (x0, y0) */
static inline void bq_circulo(uint32_t paso, int32_t x0, int32_t y0, int32_t r, int32_t *x, int32_t *y)
{
    uint32_t k = paso & 63u;
    *x = x0 - r + r * bq_cos64[k] / 1024;
    *y = y0 + r * bq_cos64[(k + 48u) & 63u] / 1024;       /* seno(k) = coseno(k - 16) */
}
/* el radio con el que se arrastra una ventana en una pantalla de ese alto: grande para que se note, sin sacarla de la pantalla */
static inline int32_t bq_radio(uint32_t alto_pantalla) { int32_t r = (int32_t)(alto_pantalla / 6u); return r > 120 ? 120 : r < 16 ? 16 : r; }

/* donde empieza, dentro del registro, la ultima pasada del banco (la ultima LINEA que empieza por BQ_MARCA); -1 si no hay ninguna */
static inline int32_t bq_ultimo(const char *log, uint32_t n)
{
    static const char m[] = BQ_MARCA;
    const uint32_t lm = (uint32_t)sizeof m - 1u;
    int32_t donde = -1;
    for (uint32_t i = 0; i + lm <= n; i++) {
        if (i && log[i - 1] != '\n') continue;
        uint32_t k = 0;
        while (k < lm && log[i + k] == m[k]) k++;
        if (k == lm) donde = (int32_t)i;
    }
    return donde;
}
/* quita los colores de la consola (ESC [ ... letra) en el sitio; devuelve la longitud nueva */
static inline uint32_t bq_sin_color(char *t, uint32_t n)
{
    uint32_t o = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (t[i] == 27 && i + 1u < n && t[i + 1] == '[') {
            i += 2;
            while (i < n && !((t[i] >= 'A' && t[i] <= 'Z') || (t[i] >= 'a' && t[i] <= 'z'))) i++;
            continue;
        }
        t[o++] = t[i];
    }
    return o;
}
#endif
