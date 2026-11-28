/* SOMA_369_OFICINA: la hoja de calculo y el procesador de textos al servicio de SOMA (el orbe, el chat y los agentes).
 *   - "escribe una carta ... en Word", "redacta un documento sobre ...": el modelo lo redacta (Markdown) y queda en el Procesador de
 *     textos con sus estilos, guardado en /usuario/Documentos (DOCX u ODT) y abierto para revisarlo.
 *   - "hazme una hoja de calculo con ...", "crea un excel de ...": el modelo da la tabla (con formulas) y queda en la Hoja de calculo,
 *     guardada en /usuario/Documentos/Hojas de calculo (XLSX u ODS) y abierta.
 *   - "corrige / traduce / mejora / resume el documento": se hace sobre el documento abierto (Ctrl+Z en la ventana lo deshace).
 *   - El agente con herramientas recibe siempre, si la mision habla de ellos, el documento y el libro abiertos y sus ordenes
 *     (`textos ...` y `hoja ...`).
 * Lo que toca documentos o libros desde el hilo del agente se hace con el turno de la GUI. */
#ifndef OFICINA_H
#define OFICINA_H
#include <stdint.h>

void oficina_contexto(const char *mision, char *dst, uint32_t max, uint32_t *pos);   /* para el prompt del agente */
int  oficina_texto(const char *mision, char *out, uint32_t cap);   /* 0 = hecho; out: lo que se dice a la persona */
int  oficina_hoja(const char *mision, char *out, uint32_t cap);
int  oficina_edita(const char *mision, char *out, uint32_t cap);

/* piezas puras (pruebas en el anfitrion) */
#define OF_CELDA 160
#define OF_COLS  20
void of_titulo(const char *md, char *out, uint32_t cap);           /* el "# Titulo" (o la primera linea), sin marcas */
void of_nombre(const char *titulo, char *out, uint32_t cap);       /* nombre de archivo seguro (sin extension) */
const char *of_ext_texto(const char *mision);                      /* ".odt" si lo piden para LibreOffice; si no ".docx" */
const char *of_ext_hoja(const char *mision);                       /* ".ods" o ".xlsx" */
int  of_fila(const char *linea, uint32_t n, char celdas[][OF_CELDA], int max);   /* columnas de una fila (tabuladores o |); 0 = no es fila */
int  of_resumir(const char *mision);                               /* 1 = la persona quiere un resumen (no cambiar el documento) */
#endif
