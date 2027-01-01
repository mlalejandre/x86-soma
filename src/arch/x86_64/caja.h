#ifndef SOMA_CAJA_H
#define SOMA_CAJA_H
/* SOMA_1632_CAJA_NEGRA: el registro del nucleo (dmesg) no vive en el monton sino en una zona fija de la RAM que SOMA no reparte ni borra.
 * Un reinicio en caliente (el del panico, el del vigilante, Ctrl+Alt+Supr, `reboot`) conserva la RAM: el arranque siguiente encuentra ahi
 * el registro entero del anterior, hasta su ultima linea, aunque aquel se colgara antes de tener disco. Apagar con el boton la borra.
 * No cuesta nada: se escribe donde antes, con los 256 KiB que ya gastaba. Cada linea acabada sale de la cache (clflush): al reiniciar, lo
 * que solo esta en la cache se pierde. */
#include <stdint.h>

#define CAJA_DIR   0x05F80000ULL       /* 95,5 MiB: detras de la imagen del nucleo (linker_x86_64.ld lo comprueba) */
#define CAJA_TAM   0x00080000ULL       /* dos ranuras de 256 KiB */

void caja_inicia(void);                                    /* tras pmm_init: encuentra el registro anterior y empieza el de ahora */
void caja_escrito(uint64_t total, const char *fin, uint32_t n);   /* console.c: acaba de escribirse una linea (n octetos que acaban en fin) */
void caja_etapa(uint32_t etapa);
void caja_estado(uint32_t estado);                         /* CAJA_* de caja_core.h */
void caja_reinicia(void);                                  /* reinicio en caliente (no vuelve) */
void caja_fin_panico(void);                                /* tras el informe del panico: espera una tecla y reinicia */
int  caja_hay_anterior(void);                              /* 1 = hay registro del arranque anterior y no acabo apagandose */
uint32_t caja_anterior_lee(char *out, uint32_t max);       /* su texto */
const char *caja_anterior_como(void);                      /* "se quedo arrancando (etapa 5)", "panico"... */
#endif
