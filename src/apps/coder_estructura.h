/* SOMA_516_PROGRAMADOR: reparar y describir la estructura (llaves, parentesis, comillas) del codigo de los lenguajes de llaves. */
#ifndef CODER_ESTRUCTURA_H
#define CODER_ESTRUCTURA_H
#include <stdint.h>
#define CE_SOMA 0
#define CE_C    1
#define CE_JS   2
#define CE_CIERRA_FINAL 1   /* cerrar tambien lo que sigue abierto al final del archivo (si no, eso se trata como respuesta CORTADA) */
/* Arregla lo que el recuento dice que falta o sobra (ver coder_estructura.c). Usa out (outcap bytes) como espacio de trabajo y deja
 * el resultado en src. Devuelve cuantos arreglos hizo (0: no toca src). */
int cc_estructura_repara(char *src, uint32_t *len, uint32_t cap, int lang, int flags, char *out, uint32_t outcap);
/* El primer problema, en una frase para el modelo ("El '{' abierto en la linea 12 no se cierra nunca..."). 0 si no hay. */
int cc_estructura_diag(const char *src, uint32_t n, int lang, char *msg, uint32_t cap, uint32_t *linea);
#endif
