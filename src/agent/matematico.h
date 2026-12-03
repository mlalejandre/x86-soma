/* SOMA_373_MATEMATICO: el agente "el matematico" (ver matematico.c). */
#ifndef SOMA_MATEMATICO_H
#define SOMA_MATEMATICO_H
#include <stdint.h>
int matematico_should_handle(const char *mision);                       /* 1 si es de matematicas */
int matematico_expresion(const char *frase, char *out, uint32_t cap);   /* 1 si la frase es un calculo directo (deja la expresion) */
int matematico_run(const char *mision, char *out, uint32_t cap);        /* 1 si ha respondido */
int matematico_grafica(const char *frase, char *out, uint32_t cap);   /* SOMA_376: "dibuja x^2 - 4" -> grafica(x^2 - 4) */
void matematico_pon_abre_calculadora(void (*f)(const char *expr));   /* SOMA_376/377: quien abre la Calculadora */
/* SOMA_464_PROBLEMAS: quien resuelve un problema con enunciado por fases (en el nucleo, problema_orbe: lo ensena en la Calculadora).
 * Devuelve 1 si lo ha resuelto (respuesta en out); si no, -1 y se sigue como antes. En las pruebas del anfitrion no hay ninguno. */
void matematico_pon_problemas(int (*f)(const char *mision, char *out, uint32_t cap));
int matematico_directo(const char *mision, char *out, uint32_t cap);   /* 1 si era un calculo directo (sin modelo) y esta en out */
#endif
