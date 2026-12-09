/* SOMA_653_DESHAZ: deshacer lo ultimo que se hizo con los archivos de Mi unidad (mover, renombrar, mandar a la Papelera). */
#ifndef SOMA_DESHAZ_CORE_H
#define SOMA_DESHAZ_CORE_H
#include <stdint.h>
enum { DZ_NADA = 0, DZ_MUEVE = 1, DZ_PAPELERA = 2 };
struct dz_op { int tipo; char a[512], b[512]; };      /* MUEVE: a -> b; PAPELERA: a = de donde salio, b = nombre en la Papelera */
void dz_pon(struct dz_op *o, int tipo, const char *a, const char *b);
/* la orden que lo deshace ("mv \"b\" \"a\"" o "papelera recupera b") y una frase para el usuario; 0 si no hay nada */
int dz_orden(const struct dz_op *o, char *orden, uint32_t ocap, char *frase, uint32_t fcap);
/* el nombre en la Papelera de un "En la Papelera: <nombre>" de pap_mueve; 0 si el texto no es ese */
const char *dz_nombre_papelera(const char *msg);
/* En el nucleo (shell_archivos.c): apunta la ultima operacion (la ve la orden deshaz). */
void deshaz_anota(int tipo, const char *a, const char *b);
#endif
