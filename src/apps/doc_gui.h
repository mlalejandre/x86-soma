/* SOMA_368_DOCUMENTOS: la ventana del procesador de textos: paginas A4 con su maquetacion (las mismas que salen en el PDF), estilos
 * de parrafo, negrita/cursiva/subrayado/tachado, alineacion, listas, cursor y seleccion con raton y teclado, deshacer/rehacer,
 * buscar y reemplazar, copiar y pegar (con formato dentro de SOMA), abrir/guardar DOCX, ODT, PDF, Markdown y texto, y la IA
 * (corregir, resumir, mejorar, traducir, continuar o lo que se pida). Trabaja con el documento actual de doc.c. */
#ifndef DOC_GUI_H
#define DOC_GUI_H
#include <stdint.h>
void doc_gui_init(void);
void doc_gui_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focused);
int  doc_gui_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h);   /* 0 = nada mas */
int  doc_gui_key(char c);                       /* 1 = tecla usada; 0 = Esc sin nada abierto (cerrar la ventana) */
int  doc_gui_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held, int rclick);   /* 1 = repintar */
int  doc_gui_tick(void);                        /* 1 = repintar */
const char *doc_gui_url_pendiente(void);       /* SOMA_455_VINCULOS: el vinculo que se pidio abrir (una vez) o 0; lo abre gui.c */
void doc_gui_maquetado(const char *ruta);       /* SOMA_457_MAQUETA: la vista del documento maquetado (ruta 0: el que hay) */
void doc_gui_maquetado_fuente(const char *src, uint32_t n, const char *ruta);   /* uno que llega en memoria (vista en vivo) */
int  doc_gui_en_maquetado(void);
int  doc_gui_indice(int en_parrafo, char *msg, uint32_t cap);   /* SOMA_456_INDICE: `textos indice`: actualiza el indice o pone uno (delante del parrafo en_parrafo, desde 1) */
uint32_t doc_gui_version(void);
int  doc_gui_clip_op(int op);                   /* Ctrl+C / Ctrl+X / Ctrl+V (CLIP_OP_*) */
#endif
