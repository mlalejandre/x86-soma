/* SOMA_1031_NUCLEOS: ayudantes del proceso del navegador en otros nucleos (hilos de calculo, SYS_SOMA_THR; la parte del sistema, en src/user/websvc.c, y
 * en el banco con hilos de Linux). Se toma un nucleo libre mientras hay trabajo y se devuelve al acabar.
 * Lo que corre en un ayudante solo calcula: puede pedir y soltar memoria (kmalloc lleva cerrojo mientras los hay) pero no llamar al sistema, ni tocar la
 * pagina ni el monton de JavaScript (salvo el propio recogedor, con todo parado). wu_tick, web_yield y web_now_ms alli no hacen nada. */
#ifndef SOMA_WEB_HILOS_H
#define SOMA_WEB_HILOS_H
#include <stdint.h>
#define WH_N 3                         /* ayudantes a la vez */
#define WH_PILA (256u << 10)
#if defined(SOMA_HILOS)               /* lo pone el Makefile, solo para websvc (y motor.sh) */
extern char *wh_base;                  /* las pilas de los ayudantes, seguidas */
static inline int wh_quien(void) { uintptr_t d = (uintptr_t)__builtin_frame_address(0) - (uintptr_t)wh_base; return d < (uintptr_t)WH_N * WH_PILA ? 1 + (int)(d / WH_PILA) : 0; }   /* 0 = el hilo principal; 1..WH_N = un ayudante */
int wh_libres(void);                                                     /* a cuantos se puede llamar ahora */
int wh_lanza(void (*fn)(void *), void *arg);                             /* cual; -1 = no hay nucleo: hazlo aqui */
int wh_sigue(int h);                                                     /* 1 = sigue; 0 = ha acabado; -1 = ha muerto a medias. Si acabo y le han dado otra cosa, sigue diciendo 1 hasta que acabe
                                                                          * esa: se espera un poco mas, nunca se da por acabado antes de tiempo. Llamarla muchas veces es barato */
/* SOMA_1343: que paginas de 4 KB de [lo, hi) se han escrito desde la ultima vez (un bit cada una; 0: solo empezar a contar). -1 = no se sabe */
int wh_paginas(uintptr_t lo, uintptr_t hi, uint8_t *bits);
#else
static inline int wh_quien(void) { return 0; }
#endif
#endif
