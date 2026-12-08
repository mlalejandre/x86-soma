#ifndef MYOS_THREAD_H
#define MYOS_THREAD_H

#include <stdint.h>
#include <stddef.h>

#define THREAD_STATE_READY    0
#define THREAD_STATE_RUNNING  1
#define THREAD_STATE_SLEEPING 2
#define THREAD_STATE_DEAD     3

typedef void (*thread_func_t)(void *arg);

struct tcb {
    uint64_t        rsp;            /* Offset 0: 8 bytes */
    uint64_t        sleep_until_ms; /* Offset 8: 8 bytes */
    uint64_t        stack_slot;     /* Offset 16: 8 bytes */
    uint64_t        ticks_run;      /* Offset 24: 8 bytes */
    thread_func_t   entry;          /* Offset 32: 8 bytes */
    void           *arg;            /* Offset 40: 8 bytes */
    struct tcb     *next;           /* Offset 48: 8 bytes */
    uint32_t        tid;            /* Offset 56: 4 bytes */
    uint32_t        state;          /* Offset 60: 4 bytes */
    char            name[32];       /* Offset 64: 32 bytes -> total 96 B */

    /* PARCHE 046: estado por hilo (politica del agente, recursion del shell) */
    int             agent_mode;     /* Offset 96: 1 = ejecutando bajo politica Agente */
    int             source_depth;   /* Offset 100: anidamiento de 'source' */
    int             dispatch_depth; /* Offset 104: anidamiento de dispatch_command */
    int             pad_ext;        /* Offset 108 -> total 112 B */

    /* SOMA_PARCHE_015_PROC: proceso de usuario asociado (0 = hilo de kernel puro) */
    void           *uproc;
    uint64_t        kstack_top;     /* cima de la pila de kernel del hilo */
    /* PARCHE 089: Monitor del sistema */
    uint64_t        cyc_total;      /* ciclos en CPU */
    uint64_t        cyc_start;      /* inicio de la rodaja actual */
    uint8_t         owner;          /* dueno (acct.h) */
    uint8_t         prio;           /* SOMA_602_PLANIFICADOR: PRIO_* */
    uint64_t        listo_desde;    /* SOMA_602: ms desde que esta listo esperando la CPU (envejecimiento) */
    uint64_t        turno;          /* SOMA_602: orden de llegada a la cola de listos */
} __attribute__((aligned(16)));
/* SOMA_602_PLANIFICADOR: prioridades. Entre los hilos listos se elige el de mas prioridad (el audio, luego el escritorio y la
 * entrada, luego lo normal y al final los trabajos de fondo), en turno entre los iguales. Uno que espera sube un nivel cada
 * SCHED_ENVEJECE_MS: nadie se queda sin CPU. Ceder (thread_yield) sigue dejando pasar a los demas aunque tengan menos prioridad.
 * Apropiacion: un proceso de ring 3 se desaloja en cuanto despierta un hilo de audio o del escritorio (no espera su rodaja); en el
 * nucleo, en los puntos seguros (thread_preempt_point). */
enum { PRIO_TIEMPO_REAL = 0, PRIO_INTERACTIVA = 1, PRIO_NORMAL = 2, PRIO_FONDO = 3 };
#define SCHED_ENVEJECE_MS 40
void thread_set_prio(struct tcb *t, int prio);
int  thread_prio_de_nombre(const char *name);
extern volatile int sched_urgente;
extern volatile int sched_prioridades;      /* SOMA_602: 0 = planificador clasico (en turno, sin prioridades) */
uint64_t thread_sched_stats(uint64_t *por_prio);          /* un hilo de PRIO_INTERACTIVA o mejor espera la CPU */
extern volatile uint64_t sched_prox_urgente_ms;   /* cuando despierta el proximo de esos (para el temporizador) */
const char *thread_prio_nombre(int prio);

/* Ganchos de arquitectura (los implementa usermode.c; en AArch64 son vacios):
 *  arch_thread_switch : se llama justo antes de conmutar de `prev` a `next` (cualquiera puede ser 0)
 *  arch_thread_cleanup: se llama al liberar un hilo muerto (libera lo que tuviera de modo usuario) */
void arch_thread_switch(struct tcb *prev, struct tcb *next);
void arch_thread_cleanup(struct tcb *t);

void thread_init(void);
struct tcb *thread_create(const char *name, thread_func_t entry, void *arg);
void thread_yield(void);
void thread_preempt_point(void);          /* PARCHE 072: cede la CPU si ha vencido la rodaja (sched_need_resched) */
extern volatile int sched_need_resched;
extern volatile uint32_t sched_preempt_count;
#define SCHED_SLICE_MS 10
void thread_sleep(uint32_t ms);
void thread_sleep_aviso(uint32_t ms, volatile int *aviso);   /* SOMA_560_ESCRITORIO_ESPERA: no duerme si *aviso ya esta puesto */
/* SOMA_561_HILOS_AVISADOS: un hilo de servicio que antes miraba cada pocos ms si tenia trabajo duerme hasta que se lo avisan (o
 * hasta un plazo). despertador_espera borra el aviso al volver, ANTES de que el hilo mire su trabajo: lo que llegue despues
 * vuelve a avisar. despertador_avisa se puede llamar desde cualquier hilo o interrupcion. */
struct despertador { struct tcb *volatile hilo; volatile int aviso; };
uint64_t thread_proximo_despertar(void);   /* SOMA_562_RELOJ_SIN_TIC: el primer despertar pendiente (0 = hay hilos listos) */
void despertador_espera(struct despertador *d, uint32_t ms_max);
void despertador_avisa(struct despertador *d);
void thread_exit(void);
int  thread_kill(uint32_t tid);
int  thread_wake(uint32_t tid);          /* PARCHE 139: adelanta el despertar de un hilo dormido */
struct tcb *thread_current(void);
void thread_reap_dead(void);
void thread_dump(void);
int  thread_format_stacks(char *out, uint32_t max);   /* PARCHE 132: marca de agua de pila por hilo; devuelve los que pasan del 80 % */
const char *thread_guard_owner(uint64_t addr);        /* SOMA_306_PILAS: hilo cuya pagina de guarda contiene addr (0 = ninguno) */
int  thread_test_self(void);
int  thread_format_table(char *out, uint32_t max);

#endif
