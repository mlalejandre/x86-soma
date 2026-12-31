/* SOMA_1602_CAMBIO_BUFER: el controlador de la tarjeta Bochs (la "VGA estandar" de QEMU). Primer controlador de pantalla con una
 * capacidad de mas (pantalla_ctl.h): el cambio de bufer. Ver pc_bochs.c. */
#ifndef SOMA_PC_BOCHS_H
#define SOMA_PC_BOCHS_H
#include <stdint.h>

/* los registros se leen y se escriben por aqui: asi la prueba del anfitrion pone una tarjeta simulada */
struct pb_puertos { uint16_t (*lee)(void *ctx, uint16_t reg); void (*escribe)(void *ctx, uint16_t reg, uint16_t v); void *ctx; };
enum { PB_ID = 0, PB_XRES = 1, PB_YRES = 2, PB_BPP = 3, PB_ENABLE = 4, PB_VIRT_W = 6, PB_VIRT_H = 7, PB_X_OFF = 8, PB_Y_OFF = 9, PB_MEM_64K = 10 };

/* 0 = hay sitio para dos pantallas de ancho x alto una debajo de otra y la tarjeta sabe ensenar la segunda. Negativo = por que no:
 * -1 no es una Bochs, -2 no esta en ese modo a 32 bits, -3 no cabe en su memoria, -4 no cabe en lo proyectado, -5 la pantalla virtual
 * no llega a dos alturas, -6 no hay con que hablarle */
int pb_prepara(const struct pb_puertos *p, uint32_t ancho, uint32_t alto, uint64_t proyectado);
void pb_ensena(const struct pb_puertos *p, uint32_t alto, int cual);

int pc_bochs_activa(void);      /* se ofrece a fb.c. 0 = ofrecido; 1 = no toca (pantalla del firmware, soma.cambio=off, no es una Bochs) */
#endif
