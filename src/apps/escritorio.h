/* SOMA_771_ESCRITORIO: los archivos del escritorio (la carpeta /usuario/Escritorio) y ordenarlos por tipo.
 * Lo que se suelta en el escritorio se lleva a /usuario/Escritorio (moviendo si es del mismo disco, copiando si no; nunca se
 * pisa nada: si ya hay uno con ese nombre, se guardan los dos). Al acabar, el escritorio pregunta si se ordena; ordenar mueve
 * cada uno a su carpeta segun el tipo (esc_orden.h). Los trabajos corren en un hilo ("escritorio"); uno a la vez.
 * El dibujo y el raton estan en src/ui/gui_escritorio.c. */
#ifndef SOMA_ESCRITORIO_H
#define SOMA_ESCRITORIO_H
#include <stdint.h>

#define ESC_DIR "/usuario/Escritorio"
#define ESC_MAX 96

struct esc_item { char nombre[256]; uint8_t es_dir; uint64_t tam; };

int  esc_recarga(void);                         /* vuelve a leer la carpeta; 1 si ha cambiado algo */
int  esc_n(void);
const struct esc_item *esc_item(int i);
void esc_ruta(int i, char *out, uint32_t max);  /* la ruta entera del i */
int  esc_ocupado(void);                         /* un trabajo en marcha */
/* lleva las rutas (una por linea) al escritorio. 0 = empezado */
int  esc_recibe(const char *rutas, uint32_t n, int copia);
/* ordena los nombres dados (una por linea; 0 = todo lo del escritorio). 0 = empezado */
int  esc_ordena(const char *nombres);
/* lo que ha pasado al acabar un trabajo (una vez): 1 = hay; en msg el aviso y, si era recibir, en nombres los recibidos
 * (uno por linea) para preguntar si se ordenan */
int  esc_resultado(char *msg, uint32_t max_msg, char *nombres, uint32_t max_nombres);
/* lo arrastrado (rutas, una por linea) se puede soltar en el escritorio: alguna no esta ya en el */
int  esc_acepta_rutas(const char *rutas, uint32_t n);
/* lo que esta pasando ahora, para la barra ("Copiando 3 de 10") */
void esc_progreso(char *out, uint32_t max);

#endif
