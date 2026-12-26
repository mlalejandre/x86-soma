/* SOMA_1136_WEBGL: vm.inc con vectores de 4 (SSE2) */
#define W 4
#define CORRE sl_corre4
#include "vm.inc"
void (*sl_corre)(const struct sl_prog *p, struct sl_ej *e, const struct sl_in *c, uint32_t nc, int n) = sl_corre4;
