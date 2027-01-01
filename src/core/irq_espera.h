#ifndef SOMA_IRQ_ESPERA_H
#define SOMA_IRQ_ESPERA_H
/* SOMA_1640_USB_AVISA: esperar a un aparato durmiendo, hasta que avise con una interrupcion, sin fiarse de ella hasta verla funcionar. Lo usan el USB (xhci.c) y los discos
 * NVMe y SATA (1641). Quien espera sigue mirando el registro o la cola del aparato, como siempre: el aviso solo sirve para no mirar sin parar. Mientras no haya
 * pruebas (seis ordenes seguidas con su aviso, u ocho cosas que llegan), se sondea como antes; y si despues falla tres veces seguidas, se vuelve al sondeo para siempre. Todo en el
 * nucleo 0. */
#include <stdint.h>
#include "thread.h"
#include "console.h"
uint64_t timer_get_uptime_ms(void);
struct irq_espera { struct despertador d; volatile uint32_t n; uint32_t bien, mal; int msi, ok, no; };
/* en la interrupcion */
static inline void irq_espera_avisa(struct irq_espera *a) { a->n++; despertador_avisa(&a->d); }
/* duerme hasta el aviso o hasta ms: 1 = le han avisado */
static inline int irq_espera_duerme(struct irq_espera *a, uint32_t ms)
{
    uint32_t n = a->n; despertador_espera(&a->d, ms); a->d.hilo = 0;             /* el hilo puede acabarse: que nadie lo despierte despues */
    return a->n != n;
}
/* ha llegado algo, con su aviso o sin el. `hacen` = cuantos seguidos hacen falta para fiarse */
static inline void irq_espera_cuenta(struct irq_espera *a, int con_aviso, uint32_t hacen, const char *quien)
{
    if (a->no) return;
    if (con_aviso) { a->mal = 0; if (!a->ok && ++a->bien >= hacen) a->ok = 1; }
    else if (!a->ok) a->bien = 0;
    else if (++a->mal >= 3) { a->ok = 0; a->no = 1; kprint(quien); kprint(": no siempre avisa: se le pregunta, como antes\n"); }
}
/* tras una orden que ha ido bien: n0 = avisos que habia al darla. El aviso puede tardar un poco mas que el resultado: se le esperan 2 ms, solo mientras esta a prueba */
static inline void irq_espera_prueba(struct irq_espera *a, uint32_t n0, int puede, const char *quien)
{
    if (!a->msi || a->ok || a->no || !puede) return;
    uint64_t t = timer_get_uptime_ms();
    while (a->n == n0 && timer_get_uptime_ms() - t < 2) __asm__ volatile ("" ::: "memory");
    irq_espera_cuenta(a, a->n != n0, 6, quien);
}
/* ya en marcha, al acabar una orden (n0 = avisos que habia al darla; dormido = se ha dormido esperandola). El aviso puede llegar justo detras de un plazo que vence o de un resultado
 * que ya se ha visto: antes de contar una falta se le esperan 2 ms. Un acierto pone las faltas a cero */
static inline void irq_espera_juzga(struct irq_espera *a, uint32_t n0, int dormido, const char *quien)
{
    if (!a->ok) return;
    if (a->n == n0) {
        if (!dormido) return;                                                     /* acabo enseguida: no dice nada */
        uint64_t t = timer_get_uptime_ms();
        while (a->n == n0 && timer_get_uptime_ms() - t < 2) __asm__ volatile ("" ::: "memory");
    }
    irq_espera_cuenta(a, a->n != n0, 6, quien);
}
/* 0 no avisa, 1 no es de fiar, 2 a prueba, 3 en marcha */
static inline int irq_espera_estado(const struct irq_espera *a) { return !a->msi ? 0 : a->no ? 1 : a->ok ? 3 : 2; }
const char *irq_espera_texto(int estado);
#endif
