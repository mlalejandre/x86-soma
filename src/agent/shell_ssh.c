/* SOMA_370_SSH: la orden `ssh`. Se incluye desde shell.c. La logica esta en src/apps/ssh_app.c: una orden en un equipo cuya huella ya
 * se confirmo (desde la aplicacion), entrando con la clave de SOMA; la contrasena no se pide nunca por aqui. */
#include "ssh_app.h"

static int cmd_ssh(const char *args, char *out_buf, uint32_t max_out) { return ssh_cmd(args, out_buf, max_out); }
