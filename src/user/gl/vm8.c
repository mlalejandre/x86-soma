/* SOMA_1136_WEBGL: vm.inc con vectores de 8 (AVX2); gl.c mira si el procesador los tiene */
#define W 8
#define CORRE sl_corre8
#include "vm.inc"
