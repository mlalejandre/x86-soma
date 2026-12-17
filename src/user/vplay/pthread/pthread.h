#ifndef VP_PTHREAD_H
#define VP_PTHREAD_H
/* SOMA_865_VP9_HILOS: el <pthread.h> de libvpx en el reproductor aislado (ring 3; solo se pone delante de las cabeceras del sistema
 * al compilar libvpx para vplay.elf: el banco del anfitrion usa los pthreads de verdad).
 * libvpx (CONFIG_MULTITHREAD = 1) usa cerrojos y condiciones entre los hilos que decodifican las columnas de tiles y filtran. En
 * SOMA esos hilos son hilos de calculo en los nucleos secundarios (vp_vp9.c, sobre los ithread_* de vp_libc.c), que no pueden hacer
 * llamadas al sistema: los cerrojos son de espera activa y esperar una condicion es soltar el cerrojo, ceder y volver a cogerlo
 * (un despertar espurio, que POSIX permite: libvpx siempre vuelve a mirar su condicion en un bucle). Los hilos de pthread_create
 * no se usan: vp_vp9.c cambia la interfaz de trabajadores de libvpx (vpx_set_worker_interface). */
#include <stddef.h>
#include <sys/types.h>                        /* los tipos pthread_* (glibc los define ahi): se usan tal cual */

#define PTHREAD_ONCE_INIT 0
#define VP_CERROJO(m) ((volatile int *)(void *)(m))   /* el cerrojo es el primer entero del pthread_mutex_t */

void ithread_yield(void);                     /* vp_libc.c: "pause" en un secundario, ceder al sistema en el principal */

static inline int pthread_mutex_init(pthread_mutex_t *m, const pthread_mutexattr_t *a) { (void)a; *VP_CERROJO(m) = 0; return 0; }
static inline int pthread_mutex_destroy(pthread_mutex_t *m) { (void)m; return 0; }
static inline int pthread_mutex_lock(pthread_mutex_t *m) { while (__atomic_exchange_n(VP_CERROJO(m), 1, __ATOMIC_ACQUIRE)) __asm__ volatile ("pause"); return 0; }
static inline int pthread_mutex_trylock(pthread_mutex_t *m) { return __atomic_exchange_n(VP_CERROJO(m), 1, __ATOMIC_ACQUIRE) ? 16 : 0; }   /* 16 = EBUSY */
static inline int pthread_mutex_unlock(pthread_mutex_t *m) { __atomic_store_n(VP_CERROJO(m), 0, __ATOMIC_RELEASE); return 0; }
static inline int pthread_cond_init(pthread_cond_t *c, const pthread_condattr_t *a) { (void)c; (void)a; return 0; }
static inline int pthread_cond_destroy(pthread_cond_t *c) { (void)c; return 0; }
static inline int pthread_cond_signal(pthread_cond_t *c) { (void)c; return 0; }
static inline int pthread_cond_broadcast(pthread_cond_t *c) { (void)c; return 0; }
static inline int pthread_cond_wait(pthread_cond_t *c, pthread_mutex_t *m) { (void)c; pthread_mutex_unlock(m); ithread_yield(); pthread_mutex_lock(m); return 0; }
static inline int pthread_once(pthread_once_t *o, void (*f)(void)) { if (!*o) { *o = 1; f(); } return 0; }   /* solo el hilo principal */
static inline int pthread_create(pthread_t *t, const pthread_attr_t *a, void *(*f)(void *), void *arg) { (void)t; (void)a; (void)f; (void)arg; return 11; }
static inline int pthread_join(pthread_t t, void **r) { (void)t; (void)r; return 0; }
static inline pthread_t pthread_self(void) { return 1; }
static inline int pthread_setname_np(pthread_t t, const char *n) { (void)t; (void)n; return 0; }
#endif
