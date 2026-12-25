#ifndef SOMA_SMP_H
#define SOMA_SMP_H
/* PARCHE 082: varios nucleos. Modelo asimetrico y seguro para un nucleo de sistema que no tiene cerrojos en todas partes:
 *  - el nucleo 0 sigue ejecutando todo el sistema (hilos, interrupciones, red, escritorio) exactamente como antes;
 *  - los nucleos 1..N-1 arrancan por PSCI, se quedan dormidos (wfe) y solo ejecutan trabajos de calculo que les manda el nucleo 0.
 * Un trabajo NO debe llamar a kprint, kmalloc, red, ficheros ni nada que no sea calcular sobre su propio trozo de memoria.
 * En x86_64 (SOMA_159_T480S) los secundarios arrancan con INIT-SIPI por el LAPIC y duermen con hlt; mpidr = ID del LAPIC. */
#include <stdint.h>

typedef void (*smp_fn)(int idx, int n, void *arg);
void smp_init(void);                     /* arranca los secundarios (una vez) e informa */
int  smp_cpus(void);                     /* nucleos disponibles para smp_parallel (>= 1) */
int  smp_enabled(void);                  /* 0 si el usuario lo apago con 'cpus 1' */
void smp_set_enabled(int on);
/* Ejecuta fn(i, n, arg) para i = 0..n-1 repartido entre los nucleos (i = 0 en el nucleo 0) y espera a que terminen todos. */
void smp_parallel(smp_fn fn, void *arg);
/* Igual pero con n trozos concretos (n <= smp_cpus()); devuelve los trozos usados. */
int  smp_parallel_n(smp_fn fn, void *arg, int n);
int  smp_busy(void);                     /* SOMA_221_RESCATE: 1 = hay un reparto en curso (x86_64) */
/* SOMA_449_CONSOLAS: un nucleo secundario para un trabajo largo que corre mientras el 0 sigue (las consolas). reserve: el nucleo
 * (>0) o -1 si no hay; start lo lanza sin esperar (si c no es el reservado, lo ejecuta aqui mismo); done = 1 si termino. */
int  smp_kjob_reserve(void);
void smp_kjob_start(int c, smp_fn fn, void *arg);
int  smp_kjob_done(int c);
void smp_kjob_release(int c);
/* Informacion para 'cpus' */
struct smp_core_info { int online; uint32_t mpidr; uint64_t jobs; uint64_t busy_ticks; };
int  smp_core_info(int i, struct smp_core_info *o);
const char *smp_method(void);
#ifdef __x86_64__
const char *smp_why(void);               /* SOMA_159: por que no hay mas nucleos (o "activo") */
int smp_found(void);                     /* procesadores que declara el firmware (MADT) */
int smp_nucleo_actual(void);             /* SOMA_862_NUCLEOS: el procesador logico que ejecuta esto (indice de nucleo, -1 = ?) */
uint64_t smp_core_wakes(int i);          /* veces que el secundario i desperto de hlt */
uint32_t smp_core_boot_ms(int i);        /* lo que tardo en arrancar */
uint32_t smp_tramp_addr(void);
/* SOMA_244_HILOS: hilos de usuario (solo calculo) en los nucleos secundarios; ver smp.c */
int  smp_user_free(void);
int  smp_user_free_fisicos(void);      /* SOMA_361: libres en nucleos fisicos distintos (y distintos del 0) */
int  smp_smt_shift(void);              /* SOMA_361: bits de hilo SMT en el ID de LAPIC (0 = sin SMT) */
int  smp_user_start(uint64_t cr3, uint64_t rip, uint64_t rsp, uint64_t arg, uint64_t exit_rip, uint32_t owner, uint64_t fs);   /* SOMA_329: fs = base de FS */
int  smp_user_poll(int core, uint32_t owner, int64_t *status);
int  smp_user_kill_owner(uint32_t owner);   /* SOMA_878: devuelve cuantos hilos no se detuvieron */
void smp_tlb_proceso(uint64_t as);          /* SOMA_878_TLB_PROCESO: tras quitar paginas de `as`, vaciar la TLB de sus hilos */
uint32_t smp_tlb_vaciados(void);
int  smp_user_fault(uint64_t vector, uint64_t rip, uint64_t cr2);
/* SOMA_867_HILOS_MEMORIA: fallos de pagina de los hilos de calculo, servidos por el nucleo 0 (ver smp.c) */
int  smp_user_pf(uint64_t cr2, uint64_t err);            /* en el secundario: 1 = servido (reintentar), 0 = no (termina) */
int  smp_user_pf_hay(void);
int  smp_user_pf_pedido(uint32_t owner, uint64_t *addr, uint64_t *err);
void smp_user_pf_responde(int c, int ok);
uint32_t smp_user_pf_servidos(void);
/* SOMA_871_NUCLEO_PROPIO: el hilo principal de un proceso en un nucleo propio (ver smp.c) */
int  smp_np_start(uint64_t cr3, uint64_t rip, uint64_t rsp, uint32_t owner, uint64_t fs, volatile int *aviso, int hilos, uint32_t local);   /* SOMA_883: local = llamadas que se hacen en su nucleo */
uint32_t smp_np_texto(char *o, uint32_t cap);                   /* SOMA_1108_RAFAGAS */
void smp_np_cuentas(uint32_t *locales, uint32_t *reenviadas);   /* SOMA_883_NP_LOCAL */
int  smp_np_syscall(uint64_t *rax, uint64_t rdi, uint64_t rsi, uint64_t rdx, uint64_t *rip);
int  smp_np_mira(int c, uint32_t owner, uint64_t *nr, uint64_t a[3], int64_t *st);
void smp_np_responde(int c, int64_t r);
void smp_np_info(int c, int *vec, uint64_t *rip, uint64_t *cr2);
void smp_np_despierta(void);
int  smp_np_elegible(void);
int  smp_np_cuantos(void);
void smp_user_info(int core, int *vec, uint64_t *rip, uint64_t *cr2);
#endif
#endif
