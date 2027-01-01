#ifndef SOMA_PANICO_QR_H
#define SOMA_PANICO_QR_H
/* SOMA_1634_QR_PANICO: en un panico, un codigo QR en la pantalla: la camara del movil abre un aviso nuevo en el GitHub del proyecto, ya
 * escrito (que paso, donde, en que etapa y las ultimas lineas del registro). Para cuando no se puede guardar nada. Quien lo abre lo lee
 * antes de enviarlo; lleva los mismos datos tapados que el informe (MAC y numeros de serie). */
#include <stdint.h>
void panico_qr_marca(void);        /* al empezar el panico: el registro hasta aqui es lo que interesa */
void panico_qr(const char *que, uint64_t rip, uint64_t cr2, uint64_t err, uint64_t rbp, uint64_t rsp);   /* al acabar el informe */
#endif
