/* SOMA_612_BUSQUEDA: busqueda global. Un indice de los archivos de Mi unidad (su nombre y su contenido: texto, codigo, Markdown,
 * HTML; documentos y hojas DOCX, ODT, XLSX, ODS, leidos en el servicio aislado) y del correo guardado (remitente, asunto y
 * extracto). Se pone al dia en segundo plano, con la prioridad mas baja (lo que ha cambiado desde la ultima pasada, cada 10 min o
 * al pedirlo). Se busca desde el orbe (Inicio: lo encontrado sale con las aplicaciones) y con la orden `buscar`.
 * El indice vive en memoria: palabras normalizadas (minusculas, sin tildes) guardadas como resumenes de 32 bits por documento. */
#ifndef SOMA_BUSCADOR_H
#define SOMA_BUSCADOR_H
#include <stdint.h>

enum { BUS_ARCHIVO = 1, BUS_CORREO = 2 };
struct bus_res {
    uint8_t tipo; int32_t puntos;
    char ruta[192];                      /* archivo: la ruta; correo: el asunto */
    char titulo[96];                     /* lo que se ensena (nombre o asunto) */
    char donde[96];                      /* la carpeta, o "Correo de <remitente>" */
    char extracto[140];                  /* el trozo donde sale lo buscado */
};
void bus_inicia(void);                              /* el hilo del indice */
int  bus_busca(const char *q, struct bus_res *r, int max);   /* cuantos (de mejor a peor) */
int  bus_busca_rapido(const char *q, struct bus_res *r, int max);   /* sin el extracto de los archivos (no los lee): para el orbe */
void bus_rehace(void);                              /* que la siguiente pasada sea ya */
void bus_estado(uint32_t *docs, uint32_t *palabras, int *pasando, uint64_t *ult_ms);
int  bus_abre(const struct bus_res *r);             /* abre el archivo con su aplicacion (o el correo); 0 = bien */
int  bus_cmd(const char *args, char *out, uint32_t cap);     /* orden "buscar" */
/* para las pruebas: normaliza una palabra (minusculas, sin tildes ni dieresis) y su resumen */
uint32_t bus_hash_palabra(const char *p, uint32_t n);
#endif
