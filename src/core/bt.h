/* SOMA_589_BLUETOOTH: el Bluetooth. Transporte USB en el nucleo (bt_usb.h); la pila, en el proceso aislado btsvc (bt_abi.h).
 * Encender (con el firmware del Intel 8265), apagar y buscar dispositivos cercanos (clasicos y LE); SOMA_590: emparejar y usar
 * ratones y teclados de bajo consumo, que se reconectan solos.
 * Se recuerda en /etc/bluetooth.conf (encendido=si|no; por defecto apagado). */
#ifndef SOMA_BT_H
#define SOMA_BT_H
#include <stdint.h>
#include "bt_abi.h"
#include "obs_meta.h"
/* SOMA_1064_OBS_BLUETOOTH: escuchar los anuncios de alrededor para el Observatorio (pasivo: no se envia ni se pregunta nada) */
struct obs_bt_ev { uint64_t t_ms; uint8_t addr[6], aleatoria, marcas; int8_t rssi, tx; uint16_t apar, fab; char nombre[33];
    uint8_t con_meta; struct obs_bmeta m; };   /* addr: el byte mas significativo primero; marcas: BT_OB_*; con_meta (SOMA_1068_OBS_METADATOS): no es una medida, sino lo que ese aparato dice de si mismo (m) */
struct obs_bt_estado { int presente, encendido, escucha; uint32_t anuncios, perdidas; };   /* escucha: 0 no, 1 si, 2 preguntando nombres */
void     bt_obs_pon(int on);  /* 0 no; 1 solo escuchar; 2 (SOMA_1066_OBS_NOMBRES) pidiendo ademas el nombre a cada aparato, que si emite */                         /* lo que se quiere; lo cumple bt_obs_mantiene (tambien si el Bluetooth se apaga y vuelve) */
void     bt_obs_mantiene(void);                       /* llamarla de vez en cuando (puede esperar al proceso: nunca desde el escritorio) */
/* SOMA_1067_OBS_PREGUNTA: conecta un momento con ese aparato LE y le pregunta quien es (hasta 20 s; nunca desde el escritorio).
 * 0 bien; <0 no se pudo (por que, en r->porque). Emite y conecta: es cosa de quien lo pide, con sus aparatos */
struct obs_bt_resp { char nombre[40], fab[32], modelo[32]; const char *porque; };
int      bt_obs_pregunta(const uint8_t addr[6], int aleatoria, struct obs_bt_resp *r);
int      bt_obs_lee(struct obs_bt_ev *e);             /* 1 = habia uno. Un solo lector */
void     bt_obs_estado(struct obs_bt_estado *o);
int      bt_enciende(char *err, uint32_t cap);        /* 0 = listo */
void     bt_apaga(void);
int      bt_encendido(void);
int      bt_busca(uint32_t seg, char *err, uint32_t cap);   /* 0 = hecha (la lista, en bt_lista) */
uint32_t bt_lista(const struct bt_disp **l);          /* los de la ultima busqueda (nombres ya limpios) */
const char *bt_tipo_de(const struct bt_disp *d);      /* "raton", "auriculares"... o "" */
void     bt_limpia_nombre(char *s, uint32_t cap);
int      bt_nombre(int i, char *out, uint32_t cap);   /* SOMA_1631_INFORME: el nombre del aparato i que SOMA conoce, vinculado o cercano (0 = no hay mas) */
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
