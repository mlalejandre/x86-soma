/* SOMA_372_MEGADRIVE: la orden `megadrive`. Se incluye desde shell.c. La logica esta en src/apps/md_app.c. */
#include "md_app.h"

static int cmd_megadrive(const char *args, char *out_buf, uint32_t max_out) { return md_cmd(args, out_buf, max_out); }
