/* SOMA_395_LLAVERO: el llavero de la sesion (como el llavero de inicio de sesion de macOS o GNOME Keyring).
 *
 * Con contrasena de sesion puesta, estos archivos se guardan CIFRADOS (AES-128-GCM) en el disco y en la memoria del VFS:
 *     /etc/llm.conf (claves de los proveedores de IA), /etc/correo.conf (la cuenta de correo) y todo /etc/secreto/
 *     (menos sesion.conf y llavero.key, que son el propio llavero).
 *     SOMA_397_CLAVES_RED: y /etc/ssh_clave_soma (la identidad SSH de SOMA) y /etc/vpn_perfiles.conf (las claves WireGuard).
 * La WiFi (/etc/wifi.conf) NO: es un secreto del sistema, como en macOS (llavero del sistema) y Linux (NetworkManager), y la red
 * tiene que conectarse antes de que alguien escriba la contrasena.
 *
 * Claves (como los "keyslots" de LUKS):
 *   - clave maestra MK: 16 bytes aleatorios, cifra los archivos. No cambia al cambiar la contrasena.
 *   - clave de la contrasena K: HMAC-SHA256(PBKDF2(contrasena, sal), "soma-sesion-llavero") (src/core/sesion.c). Solo envuelve MK.
 *   - /etc/secreto/llavero.key = "SOMALLK1" | nonce(12) | AES-GCM_K(MK)(16) | etiqueta(16)   (52 bytes)
 *   - un archivo cifrado      = "SOMALLV1" | nonce(12) | AES-GCM_MK(contenido) | etiqueta(16)
 * Hasta el primer desbloqueo tras arrancar, MK no esta en memoria: leer esos archivos falla (como un archivo que no existe) y
 * escribirlos tambien (no se pierde nada: no se sobrescriben con datos vacios). */
#ifndef SOMA_LLAVERO_H
#define SOMA_LLAVERO_H
#include <stdint.h>

#define LLV_CLAVE_ARCHIVO "/etc/secreto/llavero.key"
#define LLV_CAB           8u
#define LLV_EXTRA         (LLV_CAB + 12u + 16u)     /* lo que ocupa de mas un archivo cifrado */
#define LLV_ENV_LEN       (LLV_CAB + 12u + 16u + 16u)

/* --- puras (tests/test_llavero_395.c) --- */
int llv_ruta_cifrada(const char *name);                          /* 1 si este archivo va en el llavero */
static inline int llv_es_cifrado(const uint8_t *d, uint32_t n)
{
    static const char m[] = "SOMALLV1";
    if (!d || n < LLV_EXTRA) return 0;
    for (uint32_t i = 0; i < LLV_CAB; i++) if (d[i] != (uint8_t)m[i]) return 0;
    return 1;
}
/* out debe tener n + LLV_EXTRA bytes. Devuelve el tamano escrito. */
uint32_t llv_cifra(const uint8_t mk[16], const uint8_t nonce[12], const uint8_t *in, uint32_t n, uint8_t *out);
/* -1 si no es un archivo del llavero, esta estropeado o la clave no es la suya. Si no: bytes en out (cabe en n - LLV_EXTRA). */
int llv_descifra(const uint8_t mk[16], const uint8_t *in, uint32_t n, uint8_t *out);
void llv_envuelve(const uint8_t k[32], const uint8_t mk[16], const uint8_t nonce[12], uint8_t out[LLV_ENV_LEN]);
int  llv_desenvuelve(const uint8_t k[32], const uint8_t *in, uint32_t n, uint8_t mk[16]);   /* 1 = bien */

/* --- ganchos del VFS (src/fs/fs.c; los pone llavero_init, nulos en las pruebas de fs) --- */
extern int (*vfs_llv_ruta)(const char *name);                                   /* 1 = esta ruta va cifrada ahora */
extern int (*vfs_llv_lee)(const uint8_t *in, uint32_t n, uint8_t *out);         /* descifra; -1 = cerrado o mal */
extern int (*vfs_llv_escribe)(const uint8_t *in, uint32_t n, uint8_t *out);     /* cifra (out: n + LLV_EXTRA); -1 = cerrado */
int vfs_read_crudo(const char *name, char *buf, uint32_t max);                 /* sin el llavero (lo que hay guardado) */
int vfs_write_crudo(const char *name, const char *data, uint32_t len);
int vfs_nombre_i(int i, char *out, uint32_t cap);                              /* nombre del archivo i (0..), -1 = no hay mas */

/* --- nucleo (no en las pruebas del anfitrion) --- */
void llavero_init(void);                    /* engancha el llavero al VFS (kernel.c, justo tras vfs_init) */
int  llavero_existe(void);                  /* 1 si hay llavero (los archivos van cifrados) */
int  llavero_abierto(void);
int  llavero_abre(const uint8_t k[32]);     /* desbloqueo: 1 = abierto */
int  llavero_crea(const uint8_t k[32]);     /* primera contrasena: crea MK y cifra lo que hubiera. 1 = bien */
int  llavero_cambia(const uint8_t k[32]);   /* nueva contrasena con el llavero abierto: reenvuelve MK. 1 = bien */
int  llavero_quita(void);                   /* sin contrasena: descifra todo y borra la clave. 1 = bien */
#endif
