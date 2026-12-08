/* SOMA_626_MONTAJE_SONIDO: el sonido del editor de video (Montaje).
 * - Un almacen del sonido de cada archivo que usa el proyecto (clips y musica), decodificado a 48 kHz estereo por el decodificador
 *   aislado (vplay, instancia "vpsonido") en un hilo propio, con un pico por cada 512 muestras para dibujar la forma de onda.
 * - La mezcla del montaje (mj_mezcla de montaje_core.c) sobre ese almacen.
 * - El sonido de la vista previa: un hilo que abre la tarjeta y le va dando la mezcla; su reloj manda sobre la imagen. */
#ifndef SOMA_MONTAJE_SONIDO_H
#define SOMA_MONTAJE_SONIDO_H
#include <stdint.h>
struct mj_proy;
void     montaje_sonido_despierta(void);                                  /* el proyecto ha cambiado: mirar que hay que decodificar */
int      montaje_sonido_listo(const struct mj_proy *p, uint32_t *hechos, uint32_t *total);   /* 1 = todo lo que usa p esta decodificado */
void     montaje_sonido_mezcla(const struct mj_proy *p, uint64_t f0, uint32_t n, int16_t *out);
int      montaje_sonido_pico(const char *ruta, uint32_t desde_ms, uint32_t hasta_ms);   /* 0..255; -1 = aun no se sabe; -2 = sin sonido */
int      montaje_sonido_hay(const struct mj_proy *p);                    /* algun clip o musica suena */
uint32_t montaje_sonido_version(void);                                    /* sube cuando llega sonido nuevo (para repintar) */
uint32_t montaje_sonido_dur(const char *ruta);                            /* duracion del sonido del archivo (ms); 0 = no se sabe */
void     montaje_sonido_estado(char *out, uint32_t max);
/* vista previa: toca desde el instante t del montaje; calla; *ms = lo que ha sonado desde que empezo (1 = el reloj es el del sonido) */
void     montaje_sonido_toca(uint32_t t_ms);
void     montaje_sonido_calla(void);
int      montaje_sonido_reloj(uint32_t *ms);
/* SOMA_629: la envolvente de un archivo entero (un pico 0..255 cada 512 muestras); espera hasta espera_ms. 0 = bien */
int      montaje_sonido_envolvente(const char *ruta, uint8_t *dst, uint32_t max, uint32_t *n, uint32_t *dur_ms, uint32_t espera_ms);
#endif
