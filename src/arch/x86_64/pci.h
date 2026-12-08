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
int pci_msi_pon(uint8_t bus, uint8_t slot, uint8_t function, uint8_t vector, int solo_msi);

#endif