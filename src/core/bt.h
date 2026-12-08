/* SOMA_589_BLUETOOTH: el Bluetooth. Transporte USB en el nucleo (bt_usb.h); la pila, en el proceso aislado btsvc (bt_abi.h).
 * Encender (con el firmware del Intel 8265), apagar y buscar dispositivos cercanos (clasicos y LE); SOMA_590: emparejar y usar
 * ratones y teclados de bajo consumo, que se reconectan solos.
 * Se recuerda en /etc/bluetooth.conf (encendido=si|no; por defecto apagado). */
#ifndef SOMA_BT_H
#define SOMA_BT_H
#include <stdint.h>
#include "bt_abi.h"
int      bt_enciende(char *err, uint32_t cap);        /* 0 = listo */
void     bt_apaga(void);
int      bt_encendido(void);
int      bt_busca(uint32_t seg, char *err, uint32_t cap);   /* 0 = hecha (la lista, en bt_lista) */
uint32_t bt_lista(const struct bt_disp **l);          /* los de la ultima busqueda (nombres ya limpios) */
const char *bt_tipo_de(const struct bt_disp *d);      /* "raton", "auriculares"... o "" */
void     bt_limpia_nombre(char *s, uint32_t cap);
int      bt_empareja(uint32_t i, char *err, uint32_t cap);   /* SOMA_590: el i de la ultima busqueda (de bajo consumo) */
int      bt_olvida(uint32_t i, char *err, uint32_t cap);
int      bt_conecta(uint32_t i, char *err, uint32_t cap);   /* SOMA_608_BLUETOOTH_AUDIO: auriculares vinculados (el i de vinculados) */
int      bt_cmd(const char *args, char *out, uint32_t cap);   /* orden "bluetooth" */
void     bt_inicia(void);
/* SOMA_597_BLUETOOTH_AJUSTES: la pagina Bluetooth de Ajustes. Las operaciones van en su hilo; bt_ui da una copia del estado. */
enum { BT_UI_NADA = 0, BT_UI_ENCIENDE, BT_UI_APAGA, BT_UI_BUSCA, BT_UI_EMPAREJA, BT_UI_OLVIDA, BT_UI_CONECTA };   /* CONECTA: SOMA_608 */
struct bt_ui_vinc { char nombre[64]; uint8_t addr[6], hid, estado; uint32_t informes; };   /* estado: 0 no, 1 conectando, 2 conectado */
struct bt_ui_estado {
    int presente, encendido, buscando, ocupado, msg_ok; uint16_t vid, pid; uint8_t bdaddr[6]; uint32_t clave;
    char porque[80], paso[96], msg[160];
    uint32_t nvinc, ncerca;
    struct bt_ui_vinc vinc[BT_MAX_VINC];
    struct bt_disp cerca[BT_MAX_DISP];                /* el indice es el que pide BT_UI_EMPAREJA */
};
int      bt_ui_pide(int op, uint32_t arg);           /* 0 = en marcha; -1 = ya hay otra operacion */
void     bt_ui(struct bt_ui_estado *u);
uint32_t bt_ui_firma(void);                          /* cambia cuando cambia algo que se ve */                             /* al arrancar: si se dejo encendido */
#endif
