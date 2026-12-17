/* SOMA_864_VIDEO_HILOS: los ithread_* de libavc/libhevc con hilos POSIX, solo para el banco del anfitrion
 * (tests/test_video_hilos_864.py). En SOMA son los de src/user/vplay/vp_libc.c (hilos de calculo en los nucleos secundarios). */
#include <pthread.h>
#include <sched.h>
#include <stddef.h>
unsigned int ithread_get_handle_size(void) { return sizeof(pthread_t); }
unsigned int ithread_get_mutex_lock_size(void) { return sizeof(pthread_mutex_t); }
unsigned int ithread_get_cond_struct_size(void) { return sizeof(pthread_cond_t); }
int ithread_create(void *h, void *a, void *f, void *arg) { (void)a; return pthread_create((pthread_t *)h, 0, (void *(*)(void *))f, arg); }
int ithread_join(void *h, void **v) { return pthread_join(*(pthread_t *)h, v); }
int ithread_mutex_init(void *m) { return pthread_mutex_init((pthread_mutex_t *)m, 0); }
int ithread_mutex_destroy(void *m) { return pthread_mutex_destroy((pthread_mutex_t *)m); }
int ithread_mutex_lock(void *m) { return pthread_mutex_lock((pthread_mutex_t *)m); }
int ithread_mutex_unlock(void *m) { return pthread_mutex_unlock((pthread_mutex_t *)m); }
int ithread_cond_init(void *c) { return pthread_cond_init((pthread_cond_t *)c, 0); }
int ithread_cond_destroy(void *c) { return pthread_cond_destroy((pthread_cond_t *)c); }
int ithread_cond_wait(void *c, void *m) { return pthread_cond_wait((pthread_cond_t *)c, (pthread_mutex_t *)m); }
int ithread_cond_signal(void *c) { return pthread_cond_signal((pthread_cond_t *)c); }
void ithread_yield(void) { sched_yield(); }
void ithread_usleep(unsigned u) { (void)u; sched_yield(); }
void ithread_set_name(char *n) { (void)n; }
int ithread_set_affinity(int c) { (void)c; return 0; }
int vp_nucleos_libres(void) { return 8; }                    /* SOMA_865: con pthreads siempre hay (lo que se pida) */
void vp_toca(void *p, size_t n) { (void)p; (void)n; }
int vp_tocar_monton;                                         /* SOMA_865_VP9_HILOS */
int vp_hilo_crea(void *h, void *f, void *a) { return ithread_create(h, 0, f, a); }
