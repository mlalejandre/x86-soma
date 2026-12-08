/* SOMA_589_BLUETOOTH: el transporte USB del adaptador Bluetooth (src/arch/x86_64/xhci_bt.inc). Solo mueve paquetes HCI. */
#ifndef SOMA_BT_USB_H
#define SOMA_BT_USB_H
#include <stdint.h>
#include "bt_abi.h"
#define BT_USB_PKT 1100u
int      bt_usb_presente(uint16_t *vid, uint16_t *pid);          /* 1 si hay un adaptador listo */
uint32_t bt_usb_generacion(void);                                 /* cambia cada vez que el adaptador se (re)configura o se va */
const char *bt_usb_porque(void);
void     bt_usb_cuentas(uint32_t *tx, uint32_t *rx, uint32_t *err, uint32_t *stalls);
int      bt_usb_recibe(uint8_t *tipo, uint8_t *p, uint32_t cap); /* bytes de un paquete (BT_T_EVT o BT_T_ACL), 0 nada, <0 sin adaptador */
void     bt_usb_cargador(int si);                         /* SOMA_592: Intel en modo cargador: por bulk llegan eventos */
void     bt_usb_silencio(void);                            /* SOMA_596: el adaptador va a rearrancar: no tocarlo */
int      bt_usb_reanima(void);                             /* 0 = extremos listos otra vez; 1 = hay que reexplorar el USB */
void     bt_usb_diag(char *o, uint32_t cap);                /* SOMA_593: el estado del transporte, en texto */
int      bt_usb_envia(uint8_t tipo, const uint8_t *p, uint32_t n); /* BT_T_CMD, BT_T_ACL o BT_T_CMD_BULK; 0 bien */
#endif
