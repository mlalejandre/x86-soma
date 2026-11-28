/* SOMA_371_VPN: la orden `vpn`. Se incluye desde shell.c. La logica esta en src/apps/vpn_app.c (perfiles) y src/net/vpn.c (el tunel). */
#include "vpn_app.h"

static int cmd_vpn(const char *args, char *out_buf, uint32_t max_out) { return vpn_cmd(args, out_buf, max_out); }
