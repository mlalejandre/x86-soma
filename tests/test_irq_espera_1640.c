/* SOMA_1640_USB_AVISA: cuando se fia irq_espera.h de las interrupciones de un aparato y cuando deja de hacerlo */
#include <stdio.h>
#include "soma_test.h"
#include "../src/core/irq_espera.h"
#include "../src/arch/x86_64/mmio_alto.h"
static uint64_t m_va, m_fis, m_n; static int m_falla;
int vmm_map_page(uint64_t va, uint64_t fis, uint64_t fl) { if (m_falla && m_n == 2) return -1; if (!m_n++) { m_va = va; m_fis = fis; } return (va - m_va) != (fis - m_fis) || (fl & 0x18) != 0x18; }
static uint64_t ms; static int cada, llamadas; static struct irq_espera *de;
uint64_t timer_get_uptime_ms(void) { if (++llamadas % 4 == 0) ms++; if (cada && de) { irq_espera_avisa(de); cada = 0; } return ms; }
void kprint(const char *s) { (void)s; }
static uint32_t dormido;
void despertador_espera(struct despertador *d, uint32_t m) { dormido = d->aviso ? 0 : m; ms += dormido; d->aviso = 0; }
void despertador_avisa(struct despertador *d) { d->aviso = 1; }
int main(void)
{
    struct irq_espera a = { 0 };
    irq_espera_prueba(&a, a.n, 1, "x"); CHECK_EQ_INT(irq_espera_estado(&a), 0); CHECK_EQ_INT((int)ms, 0);      /* sin MSI: ni se prueba ni se espera */
    a.msi = 1; CHECK_EQ_INT(irq_espera_estado(&a), 2);
    for (int i = 0; i < 5; i++) { uint32_t n = a.n; irq_espera_avisa(&a); irq_espera_prueba(&a, n, 1, "x"); }
    CHECK_EQ_INT(irq_espera_estado(&a), 2); irq_espera_prueba(&a, a.n, 1, "x"); CHECK_EQ_INT((int)a.bien, 0);   /* la sexta, sin aviso: a empezar */
    for (int i = 0; i < 6; i++) { uint32_t n = a.n; de = &a; cada = 1; irq_espera_prueba(&a, n, 1, "x"); }       /* el aviso llega un poco despues que el resultado */
    CHECK_EQ_INT(irq_espera_estado(&a), 3);
    uint64_t t = ms; irq_espera_prueba(&a, a.n, 1, "x"); CHECK(ms == t);                                       /* en marcha ya no espera a nada */
    a.d.aviso = 0; CHECK_EQ_INT(irq_espera_duerme(&a, 50), 0); CHECK_EQ_INT((int)dormido, 50); CHECK(a.d.hilo == 0);
    irq_espera_cuenta(&a, 0, 6, "x"); irq_espera_cuenta(&a, 0, 6, "x"); irq_espera_cuenta(&a, 1, 6, "x"); irq_espera_cuenta(&a, 0, 6, "x"); irq_espera_cuenta(&a, 0, 6, "x"); CHECK_EQ_INT(irq_espera_estado(&a), 3);   /* dos fallos sueltos no bastan */
    irq_espera_cuenta(&a, 0, 6, "x"); CHECK_EQ_INT(irq_espera_estado(&a), 1);                                  /* tres seguidos, si: y ya no vuelve */
    for (int i = 0; i < 20; i++) { uint32_t n = a.n; irq_espera_avisa(&a); irq_espera_prueba(&a, n, 1, "x"); irq_espera_cuenta(&a, 1, 6, "x"); }
    CHECK_EQ_INT(irq_espera_estado(&a), 1); CHECK(!a.ok);
    /* en marcha, orden a orden: una falta suelta de vez en cuando no cuenta; un aviso que llega tras vencer el plazo, tampoco; lo que acaba sin dormir no dice nada */
    struct irq_espera b = { .msi = 1, .ok = 1 }; de = &b;
    for (int i = 0; i < 50; i++) { uint32_t n = b.n; if (i % 3) irq_espera_avisa(&b); irq_espera_juzga(&b, n, 1, "x"); }
    CHECK_EQ_INT(irq_espera_estado(&b), 3);
    for (int i = 0; i < 50; i++) { uint32_t n = b.n; cada = 1; irq_espera_juzga(&b, n, 1, "x"); } CHECK_EQ_INT(irq_espera_estado(&b), 3); CHECK_EQ_INT((int)b.mal, 0);
    t = ms; for (int i = 0; i < 50; i++) irq_espera_juzga(&b, b.n, 0, "x"); CHECK(ms == t); CHECK_EQ_INT(irq_espera_estado(&b), 3);
    for (int i = 0; i < 3; i++) { CHECK_EQ_INT(irq_espera_estado(&b), 3); irq_espera_juzga(&b, b.n, 1, "x"); } CHECK_EQ_INT(irq_espera_estado(&b), 1);
    /* mmio_alto.h: por debajo de 512 GiB, en su sitio; por encima, nunca en la zona de los programas (512 GiB a 1 TiB) ni en la de los bloques grandes, y los mismos registros */
    static const uint64_t F[] = { 0xFEB00000ull, 0x2FFE020000ull, 0x7FFFFF0000ull, 0x8000000000ull, 0xC000000000ull, 0x380000010000ull };
    for (int i = 0; i < 6; i++) {
        m_n = 0; uint64_t va = mmio_pon(F[i], 0x10000); CHECK(va == mmio_va(F[i]) && m_va == va && m_fis == F[i] && m_n == 16);
        if (i < 3) CHECK(va == F[i]); else CHECK(va >> 39 == 5 && (va & 0x1FFFFF) == (F[i] & 0x1FFFFF));
    }
    m_falla = 1; m_n = 0; CHECK(mmio_pon(F[4], 0x10000) == 0);
    TEST_MAIN_END("irq_espera_1640");
}
