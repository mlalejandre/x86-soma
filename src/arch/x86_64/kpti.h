/* SOMA_940_KPTI: aislamiento de las tablas de paginas del nucleo (contra Meltdown). Ver kpti.c. */
#ifndef SOMA_KPTI_H
#define SOMA_KPTI_H
#include <stdint.h>
#include <stddef.h>

#define KPTI_EJECUTA 0
#define KPTI_LEE     1
#define KPTI_ESCRIBE 2

extern volatile uint8_t kpti_on;                      /* la leen los stubs de entrada (boot.s, usermode.c) */
int kpti_iniciar(void);                               /* nucleo 0, tras idt_init/pmm/vmm y antes del primer proceso y de smp_init */
int kpti_mapea(const void *p, size_t n, int como);    /* a la vista de usuario (no hace nada si KPTI esta apagada) */
uint64_t kpti_trampolin(void);                        /* T para TSS.rsp0 (0 si apagada) */
void kpti_pon_rsp0(void *tss_rsp0, uint64_t pila);    /* el campo rsp0 de una TSS (empaquetada: sin alinear) */
int kpti_activa(void);
int kpti_pcid(int on);                                /* SOMA_1642_AHORRO_A_PRUEBA: 1 puesto, 0 quitado, -1 no se puede (sin KPTI o sin PCID) */
const char *kpti_estado(void);
uint32_t kpti_paginas(void);
uint32_t kpti_trampolines(void);
void vmm_kpti_pon(uint64_t sombra_pdpt);           /* vmm.c: desde aqui cada espacio nuevo lleva su PML4 de usuario */
uint64_t idt_kpti(void);                              /* idt.c: mapea IDT, TSS y pilas IST del nucleo 0; devuelve su trampolin (0 = fallo) */
void idt_kpti_rsp0(uint64_t t);                       /* idt.c: la TSS del nucleo 0 pasa a su trampolin */
void kpti_iret(void);                                 /* boot.s: vuelta comun de interrupcion (salta, no se llama) */
#endif
