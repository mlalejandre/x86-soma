/* SOMA_370_SSH: cliente SSH-2 (RFC 4250-4254) sin dependencias: lo que corre dentro del proceso aislado sshtun (ring 3) y en las
 * pruebas del anfitrion contra un sshd de verdad (tests/test_ssh_370.c).
 *   - intercambio de claves curve25519-sha256 (y @libssh.org), con "strict KEX" (kex-strict-c-v00@openssh.com: CVE-2023-48795);
 *   - clave del servidor ssh-ed25519, ecdsa-sha2-nistp256, rsa-sha2-512 o rsa-sha2-256 (huella SHA256 como la de OpenSSH);
 *   - cifrado aes128-gcm@openssh.com o aes128-ctr con hmac-sha2-256 (los routers con Dropbear no traen GCM);
 *   - entrar con la clave Ed25519 de SOMA, con contrasena o con keyboard-interactive;
 *   - una sesion: terminal (pty-req + shell) o una orden (exec); tamano de la ventana; el servidor puede renegociar las claves.
 * Todo lo que llega del servidor se comprueba antes de usarlo. Memoria con kmalloc. */
#ifndef SOMA_SSH_PROTO_H
#define SOMA_SSH_PROTO_H
#include <stdint.h>
#include <stddef.h>

struct ssh_io {
    void *c;
    int (*send)(void *c, const uint8_t *d, uint32_t n);                 /* 0 = bien */
    int (*recv)(void *c, uint8_t *d, uint32_t max, uint32_t ms);        /* > 0 bytes, 0 nada aun, -1 cerrado, -2 error */
    uint64_t (*now)(void);                                               /* ms */
    void (*rng)(uint8_t *d, size_t n);
};

#define SSH_PKT_MAX   (256u * 1024u)
#define SSH_VENTANA   (1024u * 1024u)        /* lo que dejamos mandar al servidor sin confirmar */
#define SSH_TROZO     32768u                 /* paquete de datos mas grande que aceptamos */

enum { SSH_AUTH_OK = 0, SSH_AUTH_FALLO = -1, SSH_AUTH_PIDE_CLAVE = -2 };

struct ssh {
    struct ssh_io io;
    char err[160];
    char v_s[256];                           /* la version del servidor */
    uint8_t *i_c, *i_s; uint32_t i_c_n, i_s_n;
    uint8_t sesion[32]; int hay_sesion;
    int estricto, gcm;                       /* gcm: 1 aes128-gcm; 0 aes128-ctr + hmac-sha2-256 */
    int hk_alg;                              /* SSH_HK_* negociado */
    /* claves en uso (tx: a enviar; rx: lo recibido) */
    int tx_on, rx_on, tx_gcm, rx_gcm;
    uint8_t k_tx[16], iv_tx[16], mac_tx[32], k_rx[16], iv_rx[16], mac_rx[32];
    uint8_t rk_tx[176], rk_rx[176];          /* AES expandido (struct aes128) */
    uint32_t seq_tx, seq_rx;
    uint8_t *rb; uint32_t rn, rcap;          /* lo leido del socket aun sin usar */
    uint8_t *pk; uint32_t pk_cap;            /* el paquete descifrado */
    /* la clave del servidor */
    char hk_tipo[32]; uint8_t hk_blob[1100]; uint32_t hk_n; char huella[64];
    /* autenticacion */
    char metodos[160]; char *banner; uint32_t banner_n;
    /* el canal */
    int ch_abierto, ch_eof, ch_cerrado; uint32_t ch_remoto, win_remota, maxpk_remoto, win_local;
    int32_t salida;                          /* exit-status (-1 si no llego) */
    uint8_t *pend; uint32_t pend_n, pend_off;   /* datos del canal que no cupieron en la ultima lectura */
    uint64_t bytes_rx;
};
enum { SSH_HK_NADA = 0, SSH_HK_ED25519, SSH_HK_P256, SSH_HK_RSA512, SSH_HK_RSA256 };

/* version, intercambio de claves y clave del servidor (deja la huella en s->huella). 0 = bien; -1 con s->err */
int  ssh_conecta(struct ssh *s, const struct ssh_io *io, uint32_t ms);
/* entrar: semilla (clave Ed25519 de SOMA, puede ser 0) y luego la contrasena (puede ser 0 o ""). */
int  ssh_entra(struct ssh *s, const char *usuario, const uint8_t *semilla, const char *clave, uint32_t ms);
/* abre la sesion: exec != 0 -> esa orden (sin terminal si cols == 0); si no, terminal (term, cols x filas) y shell. 0 = bien */
int  ssh_sesion(struct ssh *s, const char *term, int cols, int filas, const char *exec, uint32_t ms);
int  ssh_envia(struct ssh *s, const uint8_t *d, uint32_t n, uint32_t ms);   /* bytes que caben en la ventana del servidor (>= 0) o -1 */
int  ssh_lee(struct ssh *s, uint8_t *o, uint32_t cap, uint32_t ms);         /* > 0 datos, 0 nada en ms, -1 sesion cerrada, -2 error */
int  ssh_tamano(struct ssh *s, int cols, int filas);
void ssh_cierra(struct ssh *s);           /* se despide (canal y conexion) */
void ssh_libera(struct ssh *s);

/* piezas (pruebas y la aplicacion) */
void ssh_huella_de(const uint8_t *blob, uint32_t n, char out[64]);   /* "SHA256:..." como OpenSSH */
uint32_t ssh_b64(const uint8_t *d, uint32_t n, char *o, uint32_t cap, int relleno);
/* "ssh-ed25519 AAAA... comentario" de una clave publica Ed25519 */
void ssh_linea_publica(const uint8_t pub[32], const char *comentario, char *o, uint32_t cap);
#endif
