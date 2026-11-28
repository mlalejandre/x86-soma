/* SOMA_370_SSH: una conexion SSH desde el nucleo: lanza el proceso aislado sshtun (ring 3) y le pasa y recibe el texto de la
 * terminal. Nada bloquea: la ventana pregunta el estado y lee o escribe lo que haya. Ver src/core/ssh_abi.h. */
#ifndef SSH_TUN_H
#define SSH_TUN_H
#include <stdint.h>
#include "ssh_abi.h"
struct ssht;
struct ssht_param {
    const char *host; uint16_t port; const char *usuario; const char *clave;
    const uint8_t *semilla;          /* la clave de SOMA (0 = sin ella) */
    const char *huella_conocida;     /* "" o 0 = equipo nuevo */
    const char *exec;                /* 0 = terminal */
    int cols, filas;
};
struct ssht *ssht_abre(const struct ssht_param *p, char *err, uint32_t ecap);
int  ssht_estado(struct ssht *t);                       /* SSHT_E_* */
void ssht_info(struct ssht *t, char *huella, char *tipo, char *version, char *err, char *banner);   /* copias (64, 32, 96, 160, 512) */
int  ssht_intentos(struct ssht *t);
void ssht_acepta(struct ssht *t, int si);
void ssht_clave(struct ssht *t, const char *clave);
int  ssht_envia(struct ssht *t, const void *d, uint32_t n);   /* lo que cabe (sin esperar); -1 si no esta lista */
int  ssht_recibe(struct ssht *t, void *b, uint32_t max);       /* lo que haya (sin esperar) */
void ssht_tamano(struct ssht *t, int cols, int filas);
int  ssht_salida(struct ssht *t);
void ssht_cierra(struct ssht *t);                       /* libera t */
#endif
