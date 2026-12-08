#ifndef SOMA_PRES_IA_H
#define SOMA_PRES_IA_H
/* SOMA_636_PRES_IA: crear una presentacion con una frase (pres_ia.c). */
#include <stdint.h>
int  pres_ia_quiere(const char *frase);                       /* 1 = la frase pide una presentacion */
int  pres_ia_lanza(const char *frase);                        /* en su hilo; 0 = en marcha, -1 ya hay una */
int  pres_ia_estado(const char **fase, const char **res);     /* 0 nada, 1 en marcha, 2 hecho, 3 no se pudo */
int  pres_ia_vez(void);                                     /* cuenta las terminadas (para avisar una vez) */
int  pres_ia_orbe(const char *frase, char *out, uint32_t cap);   /* para el agente: espera y contesta */
#endif
