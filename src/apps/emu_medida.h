/* SOMA_759_BANCO_SNES: medir de verdad, mientras se juega, por que una partida va a tirones (orden: megadrive medir).
 * La aplicacion Consolas (md_app.c) apunta aqui cada cuadro: cuanto tardo el proceso en emularlo y en filtrarlo, cuanto tardo
 * el viaje entero, cuanto sonido habia en cola, si hubo que esperar a la tarjeta o saltarse el dibujo, y cada cuanto llego un
 * cuadro nuevo a la ventana (lo que se ve: con una pantalla de 60 Hz, un hueco de mas de 25 ms es un cuadro repetido, un tiron;
 * dos cuadros a menos de 8 ms, uno que no llego a verse). Solo cuenta mientras se juega (sin pausa y con la ventana delante).
 * Parte pura: se prueba en el anfitrion (tests/test_emu_medida_759.c). */
#ifndef SOMA_EMU_MEDIDA_H
#define SOMA_EMU_MEDIDA_H
#include <stdint.h>
#include "medidas.h"
#include "medida_barrido.h"                          /* SOMA_903_MEDIR_VOLCADO */

struct em_coste { uint64_t suma; uint32_t n, max; };      /* microsegundos */

struct emu_med {
    int activa;                                            /* megadrive medir la enciende; la segunda vez, informe */
    uint64_t jugado_ms;                                    /* tiempo medido (solo jugando) */
    uint32_t cuadros, pintados, saltados, atras;           /* emulados, dibujados, sin dibujar, marcados como "vamos tarde" */
    uint32_t con_sonido, esperas;                          /* cuadros con el sonido abierto; veces que se espero a la tarjeta */
    uint64_t espera_ms;
    struct em_coste emu, fil, ida, son;                    /* emular, filtrar, pedir el cuadro y tenerlo, escribir el sonido */
    struct em_coste retrazo;
    uint32_t fil_dos;                                      /* SOMA_797_CRT: cuadros con el modo de imagen repartido en dos nucleos */                               /* SOMA_796_CAMINO: el escritorio esperando al retrazado antes de ensenarlo */
    uint32_t cola_min, cola_max;                           /* ms de sonido por delante de lo que suena (cola + tarjeta) */
    uint64_t cola_suma;                                    /* SOMA_795_RITMO: para la media */
    int64_t aj_suma; int32_t aj_min, aj_max; uint32_t aj_n; /* SOMA_795_RITMO: el ajuste fino del sonido (ppm) */
    uint32_t huecos, huecos_ult; int huecos_hay;           /* el sonido se quedo sin datos (se oye un corte); el contador de la tarjeta */
    struct med_hist hechos, vistos;                        /* ms entre dos cuadros dibujados / entre dos cuadros nuevos en la ventana */
    uint64_t t_hecho_us, t_visto_us;                       /* el ultimo de cada (0 = ninguno aun) */
    int filtro, dest_w, dest_h, sis_w, sis_h;
    /* SOMA_903_MEDIR_VOLCADO: pintar la imagen en la ventana, su tamano, y lo que conto el volcado a la pantalla */
    struct em_coste pinta;                                 /* fb_blit_scale del cuadro dentro de la ventana */
    int img_w, img_h, fil_w, fil_h;                        /* la imagen en la pantalla y la que dio el filtro (lo que se estira) */
    int pant_w, pant_h, log_w, log_h;                      /* la pantalla fisica y la resolucion del escritorio */
    struct barrido_medida bar;                             /* bar.hay = 0: sin barrido */
    /* SOMA_905_ATAR_RETRAZADO */
    uint32_t atados;                                       /* cuadros emulados al paso del retrazado */
    struct em_coste cruce;                                 /* lo que espero el hilo de la partida al barrido */
    struct em_coste vuelta;                                /* entre dos vueltas del escritorio (md_app_tick) */
    uint32_t vuelta_largas;                                /* de mas de 25 ms */
    char titulo[64], sistema[32], filtro_txt[24];
};

void em_reinicia(struct emu_med *m);
void em_coste_pon(struct em_coste *c, uint32_t us);
/* un cuadro emulado: si se dibujo, cuando (us), y lo que costo cada parte (us; 0 si no se sabe) */
void em_cuadro(struct emu_med *m, int dibujado, uint64_t ahora_us, uint32_t emu_us, uint32_t fil_us, uint32_t ida_us);
void em_visto(struct emu_med *m, uint64_t ahora_us);       /* llego un cuadro nuevo a la ventana */
void em_sonido(struct emu_med *m, int abierto, uint32_t cola_ms, uint32_t escribir_us, uint32_t huecos_total);
void em_espera(struct emu_med *m, uint32_t ms);
void em_ajuste(struct emu_med *m, int32_t ppm);
void em_retrazo(struct emu_med *m, uint32_t us);          /* SOMA_796_CAMINO: lo que espero el escritorio al retrazado */           /* SOMA_795_RITMO: el ajuste fino del sonido de este cuadro */            /* se espero porque la cola de sonido estaba llena */
/* SOMA_903_MEDIR_VOLCADO */
void em_pinta(struct emu_med *m, uint32_t us, int img_w, int img_h, int fil_w, int fil_h);   /* un blit de la imagen en la ventana */
void em_pantalla(struct emu_med *m, int pant_w, int pant_h, int log_w, int log_h);
void em_barrido(struct emu_med *m, const struct barrido_medida *b);                           /* 0 = sin barrido */
void em_atado(struct emu_med *m, uint32_t espera_us);                                        /* SOMA_905 */
void em_vuelta(struct emu_med *m, uint32_t us);
void em_pausa(struct emu_med *m);                          /* el juego se paro: el proximo hueco no cuenta */
uint32_t em_informe(const struct emu_med *m, char *out, uint32_t cap);
#endif
