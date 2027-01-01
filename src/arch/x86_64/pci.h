#ifndef MYOS_PCI_H
#define MYOS_PCI_H

#include <stdint.h>

uint32_t pci_config_read32(
    uint8_t bus,
    uint8_t slot,
    uint8_t function,
    uint8_t offset
);

uint16_t pci_vendor_id(
    uint8_t bus,
    uint8_t slot,
    uint8_t function
);

uint16_t pci_device_id(
    uint8_t bus,
    uint8_t slot,
    uint8_t function
);

/* SOMA_PARCHE_020_AUDIO */
void pci_config_write32(uint8_t bus, uint8_t slot, uint8_t function, uint8_t offset, uint32_t value);

uint32_t pci_bar0(
    uint8_t bus,
    uint8_t slot,
    uint8_t function
);

/* SOMA_575_RED_AVISA: MSI o MSI-X al vector dado (1 MSI, 2 MSI-X, 0 nada) */
/* SOMA_1642_AHORRO_A_PRUEBA */
void pci_msi_quita(uint8_t bus, uint8_t slot, uint8_t function);
int pci_duerme(uint8_t bus, uint8_t slot, uint8_t function, int on);   /* 1 = a D3hot, 0 = despierto y como estaba, -1 = no sabe. De uno en uno */
int pci_duerme_bdf(void);                      /* el que duerme (bus << 8 | slot << 3 | fn), o -1 */
int pci_aspm(int on);                          /* L1 en los enlaces PCIe que lo admiten en los dos extremos: cuantos; 0 al quitarlo (vuelven a como estaban) */
int pci_msi_pon(uint8_t bus, uint8_t slot, uint8_t function, uint8_t vector, int solo_msi);

#endif