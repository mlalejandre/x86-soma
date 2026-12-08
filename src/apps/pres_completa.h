#ifndef SOMA_PRES_COMPLETA_H
#define SOMA_PRES_COMPLETA_H
/* SOMA_634_PRES_PRESENTAR: presentar a pantalla completa (pres_completa.c). El escritorio lo llama desde su bucle cuando
 * pres_completa_pedida() dice que se ha pedido; vuelve al salir (Esc o despues de la ultima diapositiva). */
#include <stdint.h>
int  pres_completa_pedida(int *desde);
void pres_completa(uint32_t W, uint32_t H, int desde);
#endif
