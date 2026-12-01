#ifndef SOMA_ACPI_S5_H
#define SOMA_ACPI_S5_H
/* SOMA_434_APAGADO: apagado S5 "a mano", sin el interprete de ACPI (uACPI). Lo que hace falta de la FADT (registros PM1a/PM1b,
 * SMI_CMD para pasar a modo ACPI, el registro de reposo de las placas "hardware-reduced") y el paquete \_S5 de la DSDT o de una
 * SSDT (SLP_TYPa / SLP_TYPb). Logica pura: se prueba en el anfitrion (tests/test_apagado_434.c). Lo usa acpi_sys.c cuando uACPI
 * no esta activo o su apagado no ha funcionado (sobremesas en los que el equipo no se apagaba). */
#include <stdint.h>

struct s5_gas { uint8_t space, bits, off, acc; uint64_t addr; };     /* Generic Address Structure: space 0 memoria, 1 E/S */
struct s5_fadt {
    uint64_t dsdt;                                  /* X_DSDT si esta, si no DSDT */
    uint32_t smi_cmd; uint8_t acpi_enable;          /* para pasar a modo ACPI (si SCI_EN esta a 0) */
    struct s5_gas pm1a, pm1b;                       /* PM1a_CNT / PM1b_CNT (los X_ si estan, si no los de 32 bits en E/S) */
    struct s5_gas evta, evtb;                       /* PM1a_EVT / PM1b_EVT: el estado (WAK_STS) se limpia antes de entrar */
    struct s5_gas sleep_ctl;                        /* SLEEP_CONTROL_REG (ACPI 5+, hardware-reduced) */
    int hw_reduced;
};
/* 0 si la tabla vale (firma FACP y largo suficiente). */
int s5_fadt_parse(const uint8_t *t, uint32_t len, struct s5_fadt *o);
/* Busca Name(_S5_, Package(){a, b, ...}) en el AML (sin cabecera o con ella). 1 si lo encuentra (typa, typb de 0 a 7). */
int s5_aml_find(const uint8_t *aml, uint32_t len, uint8_t *typa, uint8_t *typb);
/* Valor de PM1_CNT para entrar en reposo: SLP_TYP (bits 10-12) y SLP_EN (bit 13) sobre lo que habia (sin tocar el resto). */
uint16_t s5_pm1_valor(uint16_t antes, uint8_t typ, int con_en);
/* Valor del SLEEP_CONTROL_REG (hardware-reduced): SLP_TYP en los bits 2-4 y SLP_EN (bit 5). */
uint8_t s5_sleepctl_valor(uint8_t typ);
#endif
