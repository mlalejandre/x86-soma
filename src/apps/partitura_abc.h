#ifndef SOMA_PARTITURA_ABC_H
#define SOMA_PARTITURA_ABC_H
/* SOMA_463_PARTITURA_IA: la notacion ABC (2.1) <-> struct pt_part. ABC es el texto con el que la IA escribe musica (los modelos
 * de lenguaje la conocen bien) y tambien un formato de archivo (.abc). Puro: lo prueba tests/test_partitura_abc_463.c.
 *
 * Se lee: cabecera (X T C M L Q K V, %%MIDI program), notas con alteraciones (^ _ =), octavas (' ,), duraciones (A2 A/2 A3/2),
 * silencios (z x Z), acordes [CEG], ligaduras (-), puntillos partidos (> <), tresillos ((3), cifrado ("Am"), dinamicas y
 * articulaciones (!p! !mf! . !accent! !fermata! !tenuto!), barras y repeticiones (| || |] |: :| ::), cambios dentro ([K:] [M:]
 * [L:] [Q:] [V:]), varias voces (cada una, un pentagrama, con su clave, nombre e instrumento) y letra (w:). Lo que no se entiende
 * (adornos, notas de gracia, ligaduras de expresion) se salta. Cada compas va a su sitio aunque no sume lo que debe (se anota en
 * pt_abc_info para pedir que se corrija); una anacrusa al principio se alinea a la derecha. */
#include <stdint.h>
#include "partitura.h"

#define PT_ABC_MALOS 16
struct pt_abc_info {
    int voces, compases, notas;
    int malos;                              /* compases que no suman lo que pide su compas */
    int malo_m[PT_ABC_MALOS], malo_v[PT_ABC_MALOS];
    uint32_t malo_tiene[PT_ABC_MALOS], malo_debe[PT_ABC_MALOS];   /* en ticks */
    int anacrusa;                           /* el primer compas es incompleto (y se ha alineado a la derecha) */
    char error[120];
};
/* lee el primer tema ABC de b (lo de antes de la cabecera se ignora). 0 bien (P queda hecha; liberar con pt_libera), -1 mal */
int pt_de_abc(struct pt_part *P, const char *b, uint32_t n, struct pt_abc_info *inf);
/* escribe la partitura en ABC (L:1/16, un V: por pentagrama, 4 compases por linea). Bytes o -1 si no cabe */
int pt_a_abc(const struct pt_part *P, char *b, uint32_t cap);
/* el principio del tema en un texto cualquiera (la respuesta de un modelo): la linea X: (o la primera de cabecera) o 0 */
const char *pt_abc_busca(const char *b);
/* la armadura (-7..7) de una tonalidad ABC ("C", "Am", "F#m", "Bb", "Dmix"...); 99 si no se entiende */
int pt_abc_armadura(const char *k);
#endif
