/* SOMA_370_SSH: el cliente SSH aislado (src/user/sshtun.c, ring 3) y lo que comparte con el nucleo (src/apps/ssh_tun.c).
 * Una conexion por proceso. El proceso resuelve el nombre, abre el TCP y hace TODO el SSH (claves, cifrado, entrar, el canal); el
 * nucleo solo le pasa lo que se teclea y recibe lo que sale en la terminal, por dos anillos en una region compartida (como el tunel
 * TLS, tun_abi.h). Si un servidor hostil rompe el SSH, solo cae este proceso.
 *
 * Region en SSHT_SH_VA: pagina 0 = struct ssht_ctl; despues el anillo de salida (nucleo -> proceso, lo tecleado) y el de entrada
 * (proceso -> nucleo, lo que muestra la terminal). Contadores en bytes (mod 2^32): pendiente = w - r; w lo escribe quien produce. */
#ifndef SOMA_SSH_ABI_H
#define SOMA_SSH_ABI_H
#include <stdint.h>

#define SSHT_SH_VA     0x8020000000ULL
#define SSHT_RING      65536u
#define SSHT_TX_OFF    4096u
#define SSHT_RX_OFF    (4096u + SSHT_RING)
#define SSHT_SH_PAGES  (1u + 2u * (SSHT_RING / 4096u))
#define SSHT_MAGIC     0x48535354u           /* "TSSH" */
#define SSHT_VERSION   1u
#define SSHT_HEAP      (6u << 20)

enum { SSHT_CMD_NADA = 0, SSHT_CMD_ACEPTA = 1, SSHT_CMD_RECHAZA = 2, SSHT_CMD_CLAVE = 3, SSHT_CMD_TAMANO = 4, SSHT_CMD_CIERRA = 5 };
enum { SSHT_E_CONECTANDO = 0, SSHT_E_HUELLA = 1, SSHT_E_CLAVE = 2, SSHT_E_ENTRANDO = 3, SSHT_E_LISTO = 4, SSHT_E_CERRADO = -1, SSHT_E_ERROR = -2 };

struct ssht_ctl {
    uint32_t magic, version;
    volatile uint32_t cmd, cmd_seq, cmd_hecho;   /* el nucleo pone cmd y sube cmd_seq; el proceso responde con cmd_hecho = cmd_seq */
    volatile int32_t  estado;                    /* SSHT_E_*: lo escribe el proceso */
    volatile uint32_t tx_w, tx_r, rx_w, rx_r;
    volatile int32_t  cols, filas;               /* para SSHT_CMD_TAMANO */
    volatile int32_t  salida;                    /* codigo de salida de la orden (-1 si no llego) */
    volatile int32_t  intentos;                  /* contrasenas probadas */
    char huella[64], tipo[32], version_srv[96];  /* los escribe el proceso al conocer la clave del servidor */
    char banner[512];
    char clave[128];                             /* SSHT_CMD_CLAVE: la escribe el nucleo; el proceso la borra al leerla */
    char err[160];
};

/* entrada del proceso (datos de sbx_in) */
struct ssht_req {
    char     host[128];
    uint16_t port, hay_semilla;
    uint32_t ms;
    int32_t  cols, filas;
    char     usuario[64];
    char     clave[128];                         /* puede ir vacia: se pide si hace falta */
    uint8_t  semilla[32];                        /* la clave Ed25519 de SOMA */
    uint8_t  azar[32];
    char     huella_conocida[64];                /* "" = equipo nuevo: se pregunta a la persona */
    char     term[32];
    char     exec[1024];                         /* "" = terminal */
};
#endif
