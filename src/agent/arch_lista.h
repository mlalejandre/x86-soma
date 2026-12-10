/* SOMA_646_ORQUESTA: listar los archivos de una carpeta del usuario con filtros ("los que empiezan por a", "los .txt", "cuantos hay").
 * Codigo puro (sin nucleo): el que lo usa da una funcion que lee una carpeta y los buferes de trabajo. Lo usan la orden `listar`
 * (src/agent/shell_archivos.c), el enrutador de SOMA (agent.c, ar_archivos) y la prueba del anfitrion tests/test_arch_lista_646.c. */
#ifndef ARCH_LISTA_H
#define ARCH_LISTA_H
#include <stdint.h>

#define AL_NOMBRE 256
#define AL_RUTA 512
struct al_ent { char nombre[AL_NOMBRE]; uint64_t tam; int carpeta; };
/* lee la carpeta `ruta`: hasta max entradas en out; devuelve cuantas (o <0 si no existe / no es carpeta) */
typedef int (*al_lee_fn)(void *ctx, const char *ruta, struct al_ent *out, int max);

#define AL_CUENTA     1u      /* solo cuantas */
#define AL_CARPETAS   2u      /* solo carpetas */
#define AL_ARCHIVOS   4u      /* solo archivos */
#define AL_RECURSIVO  8u      /* tambien en las subcarpetas */
#define AL_TAMANO    16u      /* SOMA_687_UNIX2: por tamano, de mayor a menor (ls -S, listar -S); las carpetas, primero */

struct al_hit { char rel[AL_RUTA]; uint64_t tam; int carpeta; };
struct al_trabajo {
    struct al_ent *ents; int max_ents;        /* una carpeta cada vez */
    char (*cola)[AL_RUTA]; int max_cola;       /* carpetas por mirar (recursivo y resolver nombres) */
    struct al_hit *hits; int max_hits;         /* lo encontrado */
};

/* minusculas y sin tildes (UTF-8 de las vocales con tilde, la ene y la cedilla) */
void al_pliega(const char *in, char *out, uint32_t cap);
/* el nombre cumple el patron: '*' y '?' como comodines, sin distinguir mayusculas ni tildes; varios patrones separados por ',' o '|' */
int al_glob(const char *patron, const char *nombre);
/* una carpeta del usuario por su nombre ("Documentos", "documentos", "clase", "Proyectos/web", "/usuario/Descargas"...): la ruta
 * completa en `ruta`. Busca primero /usuario/<nombre> y luego en las subcarpetas (hasta 3 niveles, la menos profunda). 0 = hallada */
int al_resuelve(al_lee_fn lee, void *ctx, struct al_trabajo *w, const char *base, const char *nombre, char *ruta, uint32_t cap);
/* la lista ya escrita para una persona (cabecera, una linea por elemento con su tamano y un total). Devuelve cuantos cumplen o <0
 * si la carpeta no existe (y deja el motivo en out) */
int al_lista(al_lee_fn lee, void *ctx, struct al_trabajo *w, const char *ruta, const char *patron, uint32_t flags, char *out, uint32_t cap);
/* un archivo o una carpeta por como lo nombra la persona: "acta_reunion.txt", "acta_reunion", "la receta de la paella" (las palabras
 * con contenido deben estar en el nombre). Busca en `base` y sus subcarpetas (4 niveles). que: 0 cualquiera, 1 archivo, 2 carpeta.
 * 0 = hallado (en `ruta`); -1 = nada; -2 = varios igual de buenos (en `ruta` el primero y en `otros` hasta 3 nombres mas) */
int al_busca(al_lee_fn lee, void *ctx, struct al_trabajo *w, const char *base, const char *desc, int que, char *ruta, uint32_t cap, char *otros, uint32_t ocap);
/* en el nucleo (src/agent/shell_listar.c): leer una carpeta de Mi unidad o del sistema, y pedir/soltar los buferes de trabajo */
int arch_lee_carpeta(void *ctx, const char *ruta, struct al_ent *out, int max);
int arch_trabajo_pide(struct al_trabajo *w);
void arch_trabajo_suelta(struct al_trabajo *w);
/* "12 KB", "3,4 MB" */
void al_tam_texto(uint64_t n, char *out, uint32_t cap);

#endif
