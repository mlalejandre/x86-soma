/* SOMA_629_MONTAJE_IA: el montaje automatico (ver montaje_ia.c) */
#ifndef SOMA_MONTAJE_IA_H
#define SOMA_MONTAJE_IA_H
#include <stdint.h>
int  montaje_ia_lanza(const char *frase, char *out, uint32_t cap);   /* en un hilo; out: lo que se va a hacer. 0 = en marcha */
int  montaje_ia_estado(const char **fase, uint32_t *hechos, uint32_t *total, const char **res);   /* 0 nada, 1 en marcha, 2 hecho, 3 error */
void montaje_ia_cancela(void);
int  montaje_ia_quiere(const char *frase);                             /* 1 = la frase pide un montaje */
int  montaje_ia_orbe(const char *frase, char *out, uint32_t cap);      /* para el agente: lo hace y espera; out = la respuesta */
#endif
