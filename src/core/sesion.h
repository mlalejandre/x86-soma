/* SOMA_394_BLOQUEO: la contrasena de la sesion (pantalla de bloqueo). Logica pura: se prueba en el anfitrion (tests/test_sesion_394.c).
 *
 * La contrasena NO se guarda: se guarda PBKDF2-HMAC-SHA256(contrasena, sal aleatoria de 16 bytes, N iteraciones) en
 * /etc/secreto/sesion.conf, que un agente no puede leer (agent_lectura.h). Una linea:
 *     soma-sesion v2 <iteraciones> <sal en hex> <verificador en hex>      (v1, del 394, guardaba PBKDF2 tal cual)
 * El numero de iteraciones va en el archivo: se puede subir mas adelante sin romper las contrasenas ya puestas. */
#ifndef SOMA_SESION_H
#define SOMA_SESION_H
#include <stddef.h>
#include <stdint.h>

#define SESION_ARCHIVO   "/etc/secreto/sesion.conf"
#define SESION_AJUSTES   "/etc/bloqueo.conf"        /* minutos=N (bloqueo por inactividad; 0 = nunca). No es secreto. */
#define SESION_ITER      20000u                     /* ~0,2 s en el T480s; en QEMU sin KVM, alrededor de 1 s */
#define SESION_MIN_LEN   4
#define SESION_MAX_LEN   64
#define SESION_LINEA_MAX 160                        /* la linea cabe holgada en 160 (unos 120 caracteres) */

void     sesion_pbkdf2_sha256(const char *pass, size_t plen, const uint8_t *salt, size_t slen, uint32_t iter, uint8_t out[32]);
/* Escribe la linea del archivo para esta contrasena. 0 = bien, -1 = contrasena no valida o no cabe. */
int      sesion_crea(char *out, size_t cap, const char *pass, const uint8_t salt[16], uint32_t iter);
/* SOMA_395_LLAVERO: como sesion_crea, y da la clave del llavero (32 bytes). Formato v2 (ver sesion.c). */
int      sesion_crea_k(char *out, size_t cap, const char *pass, const uint8_t salt[16], uint32_t iter, uint8_t k[32]);
/* 0 = no es; 2 = correcta (v2) y `k` es la clave del llavero; 1 = correcta pero el archivo es v1 (del 394): hay que rehacerlo
 * con sesion_crea_k (v1 guardaba un valor del que se sacaria la clave). Compara en tiempo constante. */
int      sesion_desbloquea(const char *linea, const char *pass, uint8_t k[32]);
/* 1 si `linea` (el contenido del archivo) es valida y corresponde a `pass`. Compara en tiempo constante. */
int      sesion_verifica(const char *linea, const char *pass);
/* 1 si la linea tiene el formato correcto (se usa para saber si hay contrasena puesta). */
int      sesion_linea_valida(const char *linea);
/* 1 si la contrasena se puede usar: 4 a 64 caracteres, sin caracteres de control. */
int      sesion_clave_valida(const char *pass);
/* Espera antes de aceptar otro intento tras `fallos` seguidos: nada los 3 primeros, luego 1, 2, 4... hasta 30 s. */
uint32_t sesion_espera_ms(uint32_t fallos);
/* Lee "minutos=N" de /etc/bloqueo.conf (texto). Sin el valor: `def`. Entre 0 y 1440. */
uint32_t sesion_minutos(const char *conf, uint32_t def);
#endif
