/* SOMA_396_RENDIMIENTO: medidas de fluidez del escritorio, siempre activas y baratas (unos ciclos por fotograma).
 *   - entre fotogramas: tiempo entre dos fb_present seguidos mientras hay actividad (intervalos de mas de 1 s no cuentan: el
 *     escritorio en reposo no pinta, y eso esta bien);
 *   - tecla/raton -> pantalla: desde que llega la tecla (o el raton se mueve) hasta el siguiente fb_present.
 * Orden: rendimiento [reiniciar]. Histograma de 1 ms hasta 200 ms (la parte pura se prueba en tests/test_medidas_396.c). */
#ifndef SOMA_MEDIDAS_H
#define SOMA_MEDIDAS_H
#include <stdint.h>

#define MED_CUBOS 201u                  /* 0..199 ms, y el ultimo para 200 ms o mas */
struct med_hist { uint32_t n, max; uint64_t suma; uint32_t c[MED_CUBOS]; };

void     med_pon(struct med_hist *h, uint32_t ms);
uint32_t med_percentil(const struct med_hist *h, uint32_t pct);     /* ms; 0 si no hay muestras */
uint32_t med_mas_de(const struct med_hist *h, uint32_t ms);          /* muestras de mas de `ms` */
/* Escribe el informe (una linea por medida). Devuelve la longitud. */
uint32_t med_formatea(const struct med_hist *fot, const struct med_hist *ent, uint64_t ventana_ms, char *out, uint32_t cap);

void med_entrada(void);                 /* teclado y raton */
void med_presente(void);                /* fb_present */
void med_reinicia(void);
void med_informe(char *out, uint32_t cap);
#endif
