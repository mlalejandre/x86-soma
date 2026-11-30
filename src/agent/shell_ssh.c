/* SOMA_370_SSH: la orden `ssh`. Se incluye desde shell.c. La logica esta en src/apps/ssh_app.c: una orden en un equipo cuya huella ya
 * se confirmo (desde la aplicacion), entrando con la clave de SOMA; la contrasena no se pide nunca por aqui. */
#include "ssh_app.h"

static int cmd_ssh(const char *args, char *out_buf, uint32_t max_out) { return ssh_cmd(args, out_buf, max_out); }
/* SOMA_414_MINERO: explorar y rescatar los discos internos (solo la persona: no es CMD_F_SAFE, los agentes no la tienen) */
#include "minero.h"
static int cmd_minero(const char *args, char *out_buf, uint32_t max_out) { return minero_cmd(args, out_buf, max_out); }
