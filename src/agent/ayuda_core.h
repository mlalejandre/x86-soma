/* SOMA_648_AYUDA: la ayuda interactiva de la Terminal, parte pura (prueba: tests/test_ayuda_648.c).
 * "? como comprimo una carpeta", "ayuda: como se copia un archivo", "¿que orden muestra la memoria?", "¿para que sirve grep?".
 * Aqui: reconocer la pregunta, pasarla a una peticion ("comprime una carpeta"), las tareas habituales con su orden y su ejemplo,
 * la orden que se nombra ("para que sirve grep") y la puntuacion de las ordenes para darle al modelo solo las que importan. */
#ifndef AYUDA_CORE_H
#define AYUDA_CORE_H
#include <stdint.h>

/* 1 si la linea pide ayuda: empieza por "?" o "ayuda" (no "ayuda" sola), o es una pregunta de como hacer algo en el equipo
 * ("¿como comprimo una carpeta?", "que orden...", "para que sirve X"). En `pregunta` queda lo preguntado, sin el prefijo. */
int ay_es_pregunta(const char *linea, char *pregunta, uint32_t cap);
/* la pregunta como peticion: "como puedo comprimir una carpeta?" -> "comprime una carpeta"; "como se copia un archivo" -> "copia un archivo" */
void ay_peticion(const char *pregunta, char *out, uint32_t cap);

struct ay_tarea { const char *orden; const char *uso; const char *ejemplo; const char *frase; };
/* una tarea habitual que encaja con la peticion (o 0): la orden, como se usa, un ejemplo y como pedirselo a SOMA con una frase */
const struct ay_tarea *ay_tarea(const char *peticion);
/* si la pregunta nombra una orden existente ("para que sirve grep", "como se usa listar", "que hace cd"): su indice; -1 si no */
int ay_orden_nombrada(const char *pregunta, const char *const *nombres, int n);
/* cuanto tiene que ver una orden (nombre + descripcion) con la pregunta (palabras en comun, por su raiz) */
int ay_puntua(const char *pregunta, const char *nombre, const char *descripcion);
/* SOMA_655_ERRORES: la primera linea de la salida dice que algo ha ido mal ("Error...", "Uso:", "mv: no se pudo", "no existe"...) */
int ay_es_error(const char *salida);
/* la linea pide que se explique el ultimo error: "?", "por que", "que ha pasado", "explica el error"... */
int ay_pide_explicacion(const char *linea);
#endif
