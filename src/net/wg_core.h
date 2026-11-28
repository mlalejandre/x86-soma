/* SOMA_371_VPN: WireGuard (cliente). Lo que no depende del sistema: el archivo .conf (el de wg-quick, el que dan los proveedores
 * de VPN y los routers), el saludo Noise_IKpsk2 (X25519, ChaCha20-Poly1305, BLAKE2s), cifrar y descifrar paquetes IP, la ventana
 * contra repeticiones, el encaminamiento por clave (AllowedIPs) y los temporizadores (renovar claves, reintentos, keepalive).
 * Puro: se prueba en el anfitrion contra wireguard-go de verdad (tests/test_vpn_371.py). */
#ifndef SOMA_WG_CORE_H
#define SOMA_WG_CORE_H
#include <stdint.h>
#include <stddef.h>

#define WG_MTU       1420
#define WG_PERMITIDAS 16
struct wg_conf {
    uint8_t priv[32], pub_srv[32], psk[32];
    int hay_psk;
    uint8_t dir[4], pref;                   /* Address (la IPv4) */
    uint8_t dns[4]; int hay_dns;
    char endpoint[128]; uint16_t puerto;
    uint16_t keepalive;                      /* PersistentKeepalive (s) */
    struct { uint8_t ip[4], pref; } perm[WG_PERMITIDAS]; int nperm;
    int mtu;
};
int  wg_conf_lee(const char *txt, struct wg_conf *c, char *err, uint32_t ecap);   /* 0 = bien */
uint32_t wg_conf_escribe(const struct wg_conf *c, char *o, uint32_t cap);
int  wg_b64_clave(const char *s, uint8_t out[32]);             /* 0 = bien (44 caracteres de base64) */
void wg_clave_b64(const uint8_t k[32], char out[45]);
void wg_publica(const uint8_t priv[32], uint8_t pub[32]);
int  wg_permitida(const struct wg_conf *c, const uint8_t ip[4]);   /* 1 si ip cae en AllowedIPs */
/* si un paquete a dst va por el tunel: en AllowedIPs, y no es el servidor, ni difusion, ni multidifusion, ni (salvo que AllowedIPs
 * la nombre con su mascara o mas) la red local local/mascara */
int  wg_decide(const struct wg_conf *c, const uint8_t srv[4], const uint8_t local[4], const uint8_t mascara[4], const uint8_t dst[4]);

struct wg_par {
    uint8_t k_env[32], k_rec[32];
    uint32_t id_local, id_remoto;
    uint64_t ctr_env, rec_max, ventana[16];   /* 1024 contadores hacia atras */
    uint64_t t_creado;
    int valido;
};
struct wg {
    struct wg_conf c;
    uint8_t pub_local[32];
    void (*rng)(uint8_t *d, size_t n);
    int hs_activo, hs_intentos; uint64_t hs_t, hs_primero; uint8_t hs_e[32], hs_ck[32], hs_h[32]; uint32_t hs_id;
    struct wg_par actual, anterior;
    uint64_t t_env, t_rec, t_hs_ok;
    uint64_t bytes_env, bytes_rec, paquetes_env, paquetes_rec;
    int errores;
};
enum { WG_NADA = 0, WG_IP = 1, WG_LISTO = 2, WG_ERR = -1 };
enum { WG_T_NADA = 0, WG_T_SALUDO = 1, WG_T_KEEPALIVE = 2, WG_T_CADUCO = 3 };

void wg_inicia(struct wg *w, const struct wg_conf *c, void (*rng)(uint8_t *, size_t));
/* mensaje de inicio del saludo (148 bytes) con la hora TAI64N */
int  wg_saludo(struct wg *w, uint64_t ahora_ms, const uint8_t tai64n[12], uint8_t out[148]);
/* lo que llega del servidor por UDP. WG_IP: out tiene el paquete IP (out_n bytes) */
int  wg_recibe(struct wg *w, const uint8_t *d, uint32_t n, uint64_t ahora_ms, uint8_t *out, uint32_t *out_n);
/* un paquete IP (0 bytes = keepalive) -> mensaje para el servidor. bytes o -1 (sin sesion) */
int  wg_cifra(struct wg *w, const uint8_t *ip, uint32_t n, uint64_t ahora_ms, uint8_t *out, uint32_t cap);
int  wg_tarea(struct wg *w, uint64_t ahora_ms);              /* WG_T_*: que hay que mandar ahora */
void wg_tai64n(uint64_t unix_s, uint32_t ns, uint8_t out[12]);
void wg_olvida(struct wg *w);                               /* borra las claves */

/* perfiles guardados (/etc/vpn_perfiles.conf): "### nombre" y debajo su .conf */
#define WG_PERF_MAX 16
struct wg_perfil { char nombre[48]; char conf[1200]; };
int  wg_perfiles_lee(const char *txt, struct wg_perfil *p, int max);
uint32_t wg_perfiles_escribe(const struct wg_perfil *p, int n, char *o, uint32_t cap);
void wg_nombre_de_ruta(const char *ruta, char *o, uint32_t cap);   /* "/home/ana/mullvad-es.conf" -> "mullvad-es" */
#endif
