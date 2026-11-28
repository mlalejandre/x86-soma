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
uint32_t doc_gui_version(void);
int  doc_gui_clip_op(int op);                   /* Ctrl+C / Ctrl+X / Ctrl+V (CLIP_OP_*) */
#endif
