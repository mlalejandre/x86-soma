#ifndef SOMA_REPOSO_H
#define SOMA_REPOSO_H
/* SOMA_584_REPOSO: reposo con la pantalla apagada (tapa cerrada u orden `reposo`). Ver src/core/reposo.c. */
#include <stdint.h>
enum { REPOSO_ORDEN = 1, REPOSO_TAPA = 2 };
void reposo_entra(int por);          /* lo pide la tapa (cerrada) o la orden */
void reposo_sale(void);              /* tapa abierta, una tecla o el raton, o `reposo fin` */
int  reposo_activo(void);            /* 0 = no; si no, por que */
int  reposo_pedido(void);            /* el escritorio: 1 = hay que entrar (lo atiende una vez) */
uint32_t reposo_veces(void);
uint64_t reposo_ms_total(void);
void reposo_cuenta(uint64_t ms);     /* el escritorio suma lo que ha durado */
int  reposo_cmd(const char *args, char *out, uint32_t max);
#endif
