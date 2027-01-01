#ifndef SOMA_IWL_H
#define SOMA_IWL_H
/* SOMA_175A_T480S: WiFi Intel 8265. Ver iwl.c. */
#include <stdint.h>
#include "wifi_ht.h"   /* SOMA_447_WIFI_HT */
#include "wifi_cola.h"   /* SOMA_1110_COLA_WIFI */
struct iwl_info {
    int ok, alive, rfkill, fail_section;
    const char *stage, *why;
    uint16_t dev_id; uint32_t subsys, hw_rev; uint64_t bar;
    uint32_t fw_size, bytes_loaded, sections_loaded, load_ms, total_ms;
    uint32_t alive_status, alive_len, lmac_major, lmac_minor, umac_major, umac_minor, err_table, scd_base, err_valid;
    int calibrated; uint8_t mac[6]; uint32_t phy_db, cmds_sent, cmd_timeouts, last_timeout_cmd, scd_sram;   /* SOMA_175B: fase B1 */
    uint32_t fw_err_valid, fw_err_id, fw_err_pc, fw_err_d1;
    uint32_t rerr_type, rerr_n; uint8_t rerr_cmd; uint16_t rerr_seq;   /* SOMA_175B1B: REPLY_ERROR */
    int up, init_alive, rt_alive, scan_result; uint32_t phy_db_sent, sta_status, mcc_status, mcc_chans; char mcc[3];   /* SOMA_175B2 */
    uint32_t sb1, sb2, wfpm, rx_cfg, rx_base, rx_wptr, rx_status, stts0, stts1, csr_reset, int_seen;   /* SOMA_175B: diagnostico */
    uint32_t csr_int, fh_int, gp_cntrl, load_status, drv_gp1, rb_closed, rx_packets, last_cmd, err_access;
};
/* SOMA_175B2: red encontrada. SOMA_175C: sec es SEC_* de wpa.h (wpa_sec_name); datos para asociarse. */
#define IWL_MAX_BSS 64
struct iwl_bss { uint8_t bssid[6]; char ssid[33]; uint8_t chan; int8_t rssi; uint8_t sec, group, nrates, nxrates; uint16_t capab, bi; uint8_t rates[8], xrates[8];
                 struct wifi_ap_ht ht; };   /* SOMA_447_WIFI_HT: lo que anuncia de 802.11n/ac */
/* SOMA_175C: estado de la conexion para Ajustes y el terminal */
struct iwl_wifi_status {
    int present, ready, enabled, state, scanning, connecting, nbss, rssi, rate_mbps;
    const char *state_name, *why;
    char ssid[33]; uint8_t bssid[6], chan; uint32_t tx, rx;
};
enum { IWL_W_IDLE = 0, IWL_W_JOIN, IWL_W_AUTH, IWL_W_ASSOC, IWL_W_KEYS, IWL_W_UP, IWL_W_FAIL };
void iwl_wifi_status(struct iwl_wifi_status *o);
int  iwl_wifi_request_scan(void);                                          /* en segundo plano; 0 = pedida */
int  iwl_wifi_request_connect(const char *ssid, const char *pass, int save);   /* pass puede ser NULL (red guardada o abierta) */
void iwl_wifi_request_disconnect(void);
int  iwl_wifi_is_saved(const char *ssid);
int  iwl_wifi_forget(const char *ssid);
int  iwl_wifi_saved_count(void);
const char *iwl_wifi_saved_name(int i);
void iwl_wifi_enable(int on);
struct netif_ops;
extern const struct netif_ops netif_iwl;                                   /* wlan0 (registrada en virtio_net.c) */
int iwl_scan(void);                          /* busqueda pasiva (bloquea unos segundos); 0 = bien */
const struct iwl_bss *iwl_bss_list(int *n);
void iwl_start(void);                       /* arranque en segundo plano (hilo "wifi") */
int  iwl_avisa(int on);                                /* SOMA_1642_AHORRO_A_PRUEBA: 1 puesto, 0 quitado, -1 no se puede (sin conexion o sin MSI) */
int  iwl_avisa_estado(void);                           /* irq_espera.h; -1 sin tarjeta */
uint32_t iwl_avisos(void);
void iwl_command(const char *args);         /* orden wifi */
void iwl_cola(uint32_t *tiradas, uint32_t *esperas);   /* SOMA_1108: tramas que no cupieron en la cola de envio, y las que esperaron sitio */
int  iwl_nombre(int i, char *out, uint32_t cap);       /* SOMA_1631_INFORME: el nombre de red i que SOMA conoce (0 = no hay mas) */
uint32_t iwl_medida_texto(char *o, uint32_t cap);      /* SOMA_1110: un renglon con como ha ido la radio desde la ultima vez; 0 sin conexion */
#endif
