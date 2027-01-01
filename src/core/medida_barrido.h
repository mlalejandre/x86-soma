/* SOMA_903_MEDIR_VOLCADO: lo que cuenta el volcado de la pantalla mientras se juega (barrido.c lo escribe, megadrive medir lo lee).
 * Solo datos, sin dependencias: lo usan barrido.c (grafica Intel), fb.c, emu_medida.c y las pruebas del anfitrion.
 *   - panel: lo que se calibro (cuanto dura un cuadro del panel, cuantas lineas).
 *   - copias: cada volcado de la zona del juego a la memoria de video: cuanto tardo, en que linea estaba el barrido al empezar,
 *     y si el barrido pudo alcanzar la parte baja de lo copiado antes de acabar (desgarro posible; ver barrido_copia_acaba).
 *   - retrazos: entre dos cuadros nuevos del juego, cuantos retrazados del panel pasaron (1 = lo ideal; 0 = dos cuadros en el
 *     mismo retrazado, uno no se ve; 2 o mas = el cuadro se ve repetido). */
#ifndef SOMA_MEDIDA_BARRIDO_H
#define SOMA_MEDIDA_BARRIDO_H
#include <stdint.h>

#define MB_CUBOS 8                                         /* donde empieza la copia: octavos de las lineas del cuadro del panel */

struct barrido_medida {
    uint32_t hay;                                          /* 1 = se puede leer el barrido (el resto vale) */
    uint32_t cuadro_us, linea_ns, activas, totales;        /* el panel */
    const char *why;                                       /* por que no (si hay = 0) o de donde sale */
    uint32_t copias, desgarros, dentro_ini;                /* volcados del juego; con desgarro posible; con el barrido ya dentro al empezar */
    uint64_t copia_us_suma, filas_suma;
    uint32_t copia_us_max;
    int64_t margen_suma_us; int32_t margen_min_us;         /* lo que le sobraba a la copia antes de que el barrido llegara a su borde de abajo */
    uint32_t ini_hist[MB_CUBOS];
    uint32_t cuadros, retr0, retr1, retr2;                 /* cuadros nuevos del juego vistos y como cayeron respecto al retrazado */
    uint32_t rep_extra, rep_max;                           /* retrazados de mas (suma, y el peor de un cuadro) */
};

/* las funciones de medida que da la plataforma (barrido.c en x86_64 con grafica Intel); fb.c las llama si las hay */
struct barrido_med_ops {
    void (*ini)(int32_t y0, int32_t y1);                   /* empieza a copiar la zona [y0, y1) */
    void (*fin)(void);                                     /* acabo de copiar */
    void (*cuadro)(void);                                  /* lo copiado era un cuadro nuevo del juego */
    void (*cero)(void);
    void (*lee)(struct barrido_medida *o);
    /* SOMA_905_ATAR_RETRAZADO: para emular un cuadro por retrazado del panel */
    uint32_t (*cruce)(int32_t linea);                      /* espera a que el barrido pase por esa linea; us esperados */
    uint32_t (*panel_us)(void);                            /* lo que dura un cuadro del panel (0 = sin barrido) */
    void (*holgado)(int si);                               /* SOMA_1618_SIN_GIRAR: 1 = el cambio lo hace la grafica: el cruce no tiene que clavarse */
};
#endif
