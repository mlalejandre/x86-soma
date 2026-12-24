#ifndef SOMA_OBS_RADIO_H
#define SOMA_OBS_RADIO_H
/* SOMA_1063_OBS_WIFI: lo que las radios le dan al Observatorio. Solo se escucha: el Wi-Fi hace barridos pasivos (no envia sondeos) y el
 * Bluetooth, exploracion pasiva (no contesta ni pregunta). De cada baliza o anuncio se guarda quien la emite, con que intensidad
 * llega y lo que dice de si misma en abierto; nunca el contenido de lo que nadie transmite. */
#include <stdint.h>
#include "obs_meta.h"

/* una baliza oida */
struct obs_wifi_ev { uint64_t t_ms; uint8_t bssid[6]; uint8_t canal, seg; int8_t a, b, tx; char ssid[33];
    struct obs_wmeta m; };   /* seg: SEC_* de wpa.h; a, b: dBm de cada antena (-128 = no la oyo); tx: dBm con que dice emitir (SOMA_1066_OBS_NOMBRES: su elemento TPC Report; 127 = no lo dice); m (SOMA_1068_OBS_METADATOS): lo demas que la baliza dice de si misma */
struct obs_wifi_estado {
    int presente, lista, activo, barriendo;    /* hay tarjeta; firmware en marcha; escuchando para el Observatorio; barrido en curso */
    int asociada, con_red;                     /* conectada a una red; se barre tambien estando conectada */
    uint32_t barridos, fallos, balizas, perdidas, dura_ms;
    uint32_t canales;                          /* SOMA_1078_OBS_REPASO: en cuantos canales se ha oido algun router */
    uint32_t foco, barridos_foco;              /* SOMA_1074_OBS_FOCO: en cuantos canales se centra (0: en ninguno) y cuantos barridos cortos lleva */
    uint8_t bssid[6];                          /* el router al que esta conectado (a cero si no) */
    const char *porque;                        /* si algo no va, por que ("" = todo bien) */
};
/* on: empezar o dejar de escuchar. con_red: barrer todos los canales aunque se este conectado (la conexion se nota mas lenta) */
void iwl_obs_pon(int on, int con_red);
/* SOMA_1074_OBS_FOCO: centrar la escucha en unos canales (hasta 8; n = 0: todos por igual). Tres de cada cuatro barridos miran solo esos,
 * que asi se oyen varias veces por segundo; el cuarto sigue siendo entero, para no perder de vista lo demas */
void iwl_obs_canales(const uint8_t *c, int n);
/* SOMA_1078_OBS_REPASO: se esta midiendo un punto: barrer seguido solo los canales con routers */
void iwl_obs_medir(int on);
int  iwl_obs_lee(struct obs_wifi_ev *e);       /* la siguiente baliza (1) o nada (0). Un solo lector */
void iwl_obs_estado(struct obs_wifi_estado *o);
#endif
