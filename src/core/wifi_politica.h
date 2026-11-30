/* SOMA_388_WIFI_REBAJA: una red con clave no se rebaja a abierta. Funcion pura (tests/test_wifi_politica_388.c).
 *
 * El problema: al conectar a una red por su nombre se elegia el punto de acceso con mejor senal entre los que lo anuncian, fuera
 * cual fuera su seguridad. Si la red guardada era WPA2 y aparecia otro punto de acceso con el MISMO nombre pero ABIERTO (lo monta
 * cualquiera con un movil), SOMA se saltaba la clave y se conectaba sin cifrar a la red del atacante: este veia y cambiaba todo el
 * trafico que no va por TLS (el DNS, el servidor del LLM local, el panel web) y podia mandar a SOMA a sus propios servidores.
 * La conexion automatica lo hacia sola cada 30 s. En la Pi pasaba lo mismo al dar la contrasena: si la red se anunciaba abierta, se
 * conectaba abierta y la contrasena no se usaba.
 *
 * La regla (la de wpa_supplicant y Android): si se espera clave (el usuario la ha escrito o la red guardada tiene la suya), un punto
 * de acceso abierto con ese nombre NO sirve. Si no queda ninguno con cifrado, no se conecta y se dice por que. */
#ifndef SOMA_WIFI_POLITICA_H
#define SOMA_WIFI_POLITICA_H

/* 1 si se puede usar un punto de acceso que se anuncia abierto (ap_abierto) o cifrado, sabiendo si la conexion espera clave */
static inline int wifi_ap_valido(int ap_abierto, int espera_clave) { return !(ap_abierto && espera_clave); }

/* 1 si la conexion espera clave: contrasena escrita (no vacia) o red guardada con su clave (guardada = 1, guardada_abierta = 0) */
static inline int wifi_espera_clave(const char *pass, int guardada, int guardada_abierta)
{
    return (pass && pass[0]) || (guardada && !guardada_abierta);
}

#define WIFI_REBAJA_MOTIVO "la red tiene clave pero ahora se anuncia ABIERTA: no se conecta (podria ser un punto de acceso falso con el mismo nombre)"
#endif
