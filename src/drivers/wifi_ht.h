/* SOMA_447_WIFI_HT: 802.11n/ac (HT/VHT) para la WiFi: lo que no depende de la tarjeta.
 *  - leer lo que anuncia el AP (HT, VHT, WMM) y decidir con que se asocia SOMA: ancho de canal (20/40/80 MHz), posicion del canal
 *    primario, flujos, parametros de las colas;
 *  - los elementos de capacidades que van en la peticion de asociacion;
 *  - Block Ack (ADDBA/DELBA) y el bufer de reordenacion de cada TID (las tramas de un A-MPDU llegan desordenadas si se pierde
 *    alguna: se devuelven en orden, como mac80211);
 *  - separar un A-MSDU en sus tramas;
 *  - la velocidad de un rate_n_flags (para mostrarla).
 * Sin memoria dinamica ni nada del hardware: lo prueba tests/test_wifi_ht_447.c en el anfitrion. */
#ifndef SOMA_WIFI_HT_H
#define SOMA_WIFI_HT_H
#include <stdint.h>

/* lo que el AP anuncia en sus balizas */
struct wifi_ap_ht {
    uint8_t ht, vht, wmm;           /* elementos presentes */
    uint8_t ht_ampdu;               /* parametros A-MPDU del AP: factor (bits 0-1) y densidad (bits 2-4) */
    uint16_t ht_cap;                /* HT capabilities info */
    uint8_t ht_ss;                  /* flujos que recibe el AP (de su conjunto MCS), 1-4 */
    uint8_t ht_primary, ht_sec;     /* HT operation: canal primario; secundario 0 = ninguno, 1 = arriba, 3 = abajo */
    uint8_t ht_width_any;           /* HT operation: STA channel width (puede usarse 40 MHz) */
    uint8_t ht_prot;                /* HT operation: proteccion (0 ninguna, 1 no miembro, 2 20 MHz, 3 mixta) */
    uint32_t vht_cap;
    uint8_t vht_width, vht_seg0, vht_seg1;   /* VHT operation: 0 = 20/40, 1 = 80 (160 si seg1), 2 = 160, 3 = 80+80 */
    uint8_t vht_ss;
    uint8_t wmm_param;              /* trae los parametros EDCA */
    uint8_t ac_aifsn[4], ac_ecw[4]; uint16_t ac_txop[4];   /* por ACI (0 BE, 1 BK, 2 VI, 3 VO); ecw: min en bits 0-3, max en 4-7 */
};
void wifi_ht_parse(const uint8_t *ies, uint32_t len, struct wifi_ap_ht *o);

/* con lo que se asocia SOMA */
enum { WHT_W20 = 0, WHT_W40 = 1, WHT_W80 = 2 };
struct wifi_ht_link {
    uint8_t ht, vht, wmm;
    uint8_t width;                  /* WHT_W20/40/80 (modo del contexto PHY) */
    uint8_t ctrl_pos;               /* posicion del primario dentro del canal ancho (PHY_VHT_CTRL_POS_*) */
    uint8_t primary;                /* canal primario */
    uint8_t center;                 /* centro del canal ancho */
    uint8_t nss;                    /* flujos en comun (1-2) */
    uint32_t sta_flags, sta_flags_msk;      /* ADD_STA: FAT_EN, MIMO, tamano maximo de A-MPDU, densidad */
    uint32_t prot_flags, qos_flags;         /* MAC_CONTEXT */
    uint16_t ac_cwmin[4], ac_cwmax[4], ac_txop_us[4]; uint8_t ac_aifsn[4];   /* MAC_CONTEXT por AC del firmware (0 BK, 1 BE, 2 VI, 3 VO) */
};
/* allow = 0 (o el AP sin HT): asociacion 11a/g como siempre. rx_chains: antenas de recepcion (1-2). Devuelve link->ht. */
int wifi_ht_negotiate(const struct wifi_ap_ht *ap, uint8_t chan, int band5, int rx_chains, int allow, struct wifi_ht_link *l);
/* SOMA_1115_BANDA: lo que se puede esperar de ese AP con esa senal, en Mbit/s en el aire: el ancho y los flujos que se negociarian y la modulacion que aguanta la senal
 * (sensibilidad minima de IEEE 802.11-2020, tabla 21-25). En 2,4 GHz, la mitad: son tres canales para todo el vecindario. 0 = no llega. */
uint32_t wifi_ap_mbps(const struct wifi_ap_ht *ap, uint8_t chan, int rssi, int rx_chains, int allow);
/* HT capabilities, VHT capabilities y WMM para la peticion de asociacion (como mucho WIFI_HT_IES_MAX bytes) */
#define WIFI_HT_IES_MAX 64
uint32_t wifi_ht_assoc_ies(const struct wifi_ht_link *l, int band5, int rx_chains, uint8_t *out);

/* Block Ack: cuerpo de la trama de accion (tras la cabecera de 24 bytes) */
struct wifi_addba { uint8_t token, tid, amsdu, policy; uint16_t bufsz, timeout, ssn; };
int wifi_addba_req_parse(const uint8_t *b, uint32_t n, struct wifi_addba *o);            /* 0 = ADDBA Request valida */
int wifi_delba_parse(const uint8_t *b, uint32_t n, uint8_t *tid, int *initiator);        /* 0 = DELBA valida */
/* ADDBA Response completa (cabecera incluida): status 0 = aceptada (37 = rechazada). Devuelve los bytes. */
uint32_t wifi_addba_resp(uint8_t *f, const uint8_t *ap, const uint8_t *me, const struct wifi_addba *r, uint16_t status, uint16_t bufsz);
uint32_t wifi_delba(uint8_t *f, const uint8_t *ap, const uint8_t *me, uint8_t tid, uint16_t reason);   /* nosotros como receptor */

/* bufer de reordenacion de un TID (como ieee80211_sta_manage_reorder_buf) */
#define WIFI_ROB_MAX 64
#define WIFI_ROB_SLOT 4096
#define WIFI_ROB_TIMEOUT_MS 100
typedef void (*wifi_rob_out)(const uint8_t *f, uint32_t n, uint32_t stat);
struct wifi_rob {
    uint8_t on; uint16_t head, size, stored;
    uint8_t *mem;                                   /* WIFI_ROB_MAX huecos de WIFI_ROB_SLOT bytes */
    uint16_t len[WIFI_ROB_MAX]; uint8_t have[WIFI_ROB_MAX]; uint32_t stat[WIFI_ROB_MAX]; uint64_t t[WIFI_ROB_MAX];
    uint32_t in, out, old, dup, timeouts, big;      /* contadores */
};
void wifi_rob_start(struct wifi_rob *r, uint8_t *mem, uint16_t ssn, uint16_t size);
void wifi_rob_stop(struct wifi_rob *r, wifi_rob_out out);        /* entrega lo guardado, en orden */
void wifi_rob_rx(struct wifi_rob *r, uint16_t sn, const uint8_t *f, uint32_t n, uint32_t stat, uint64_t now_ms, wifi_rob_out out);
void wifi_rob_bar(struct wifi_rob *r, uint16_t ssn, wifi_rob_out out);          /* Block Ack Request: la ventana empieza en ssn */
void wifi_rob_tick(struct wifi_rob *r, uint64_t now_ms, wifi_rob_out out);      /* lo que espera mas de 100 ms por un hueco sale */

/* A-MSDU: llama a fn con cada trama (DA, SA y el cuerpo con su LLC). Devuelve cuantas, o -1 si no es valido (se descarta entero). */
typedef void (*wifi_msdu_fn)(void *ctx, const uint8_t *da, const uint8_t *sa, const uint8_t *llc, uint32_t n);
int wifi_amsdu_split(const uint8_t *b, uint32_t n, wifi_msdu_fn fn, void *ctx);

/* rate_n_flags (formato v1 de las mvm) */
#define WIFI_RATE_HT   (1u << 8)
#define WIFI_RATE_CCK  (1u << 9)
#define WIFI_RATE_VHT  (1u << 26)
#define WIFI_RATE_SGI  (1u << 13)
#define WIFI_RATE_ANT_A (1u << 14)
uint32_t wifi_rate_kbps(uint32_t rnf);                          /* 0 si no se reconoce */
uint32_t wifi_rate_name(uint32_t rnf, char *o, uint32_t cap);   /* "VHT MCS 9 x2 80 MHz" */
uint32_t wifi_ht_tx_rate(int mcs);                              /* HT SISO 20 MHz, antena A */
#endif
