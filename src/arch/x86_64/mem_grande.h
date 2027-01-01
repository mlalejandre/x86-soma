#ifndef SOMA_MEM_GRANDE_H
#define SOMA_MEM_GRANDE_H
/* SOMA_1637_BLOQUES_GRANDES: los bloques de 1 MiB o mas del monton (pantallas, ventanas guardadas, fotos) van en una ventana de direcciones propia
 * (a partir de 1 TiB), cada uno con su hueco sin proyectar detras:
 *   - con paginas de 2 MiB donde cabe una entera: la pantalla son 5 entradas de la TLB en vez de 2025;
 *   - al liberarlos, la memoria vuelve al sistema. En el monton solo volvia si el bloque era el ultimo;
 *   - salirse por detras es un fallo de pagina en el acto, no un bloque vecino estropeado.
 * Los que se acaban de soltar se guardan hasta 10 s: el escritorio pide y suelta los mismos tamanos en cada fotograma.
 * Lo llama solo mem.c, con su guarda de reentrada puesta: como el monton, es del nucleo 0. */
#include <stdint.h>
#include <stddef.h>
#define GR_MINIMO   (1u << 20)                /* desde que tamano */
#define GR_RANURAS  8192u                     /* de 2 MiB: 16 GiB de direcciones */
#define GR_BLOQUES  1024u
#define GR_GUARDA_MS 10000u

void   gr_inicia(uint64_t ventana);           /* alineada a 2 MiB; 0 = sin bloques grandes (soma.grandes=off) */
void  *gr_pide(size_t n, uint8_t dueno, size_t margen, uint64_t ms);   /* margen: octetos que aun puede crecer el monton entero */
int    gr_es(const void *p);                  /* cae en la ventana */
int    gr_suelta(void *p, size_t margen_guardado, uint64_t ms);        /* 1 bien; 0 no es el principio de un bloque vivo; -1 bien, pero estaba desbordado */
void   gr_caduca(uint64_t ms);                /* devuelve lo guardado hace mas de GR_GUARDA_MS */
void   gr_vacia(void);                        /* devuelve todo lo guardado */
struct gr_cuenta { uint64_t vivos, usado, guardado, proyectado, grandes, devuelto; };   /* bloques; octetos; paginas de 2 MiB puestas ahora */
void   gr_cuentas(struct gr_cuenta *c);
void   gr_duenos(uint64_t out[256], uint32_t bloques[256]);
int    gr_comprueba(void);                    /* problemas encontrados */
#endif
