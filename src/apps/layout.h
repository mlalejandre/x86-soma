#ifndef SOMA_LAYOUT_H
#define SOMA_LAYOUT_H

#include <stdint.h>

void layout_init(void);
void layout_render_window(uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h, int show_cursor);
int  layout_handle_click(int32_t mx, int32_t my, uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h);
void layout_handle_key(char c);
int  layout_escape(void);               /* SOMA_254: Esc suelta el campo de texto (1 = lo ha usado; 0 = cerrar la ventana) */
int  layout_clip_op(int op);            /* SOMA_254: Ctrl+C / Ctrl+X / Ctrl+V (CLIP_OP_*): campo con foco, o copia el codigo fuente */

/* Carga un documento LaTeX (PARCHE 084) o #SOMA-LAYOUT v1 (se convierte a LaTeX) */
void layout_set_source(const char *src, uint32_t len);

/* PARCHE 084: abrir un .tex, rueda y arrastre de la barra de desplazamiento (1 = hay que redibujar) */
void layout_open_file(const char *path);
int  layout_mouse(int32_t mx, int32_t my, uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h, int wheel, int held);

/* SOMA_457_MAQUETA: el Maquetador vive dentro del Procesador de textos (doc_gui.c), que pinta su barra; esto es lo de dentro */
int  layout_hay(void);                                                /* hay un documento maquetado cargado */
uint32_t layout_version(void);                                        /* cambia cuando hay que repintar (estado, exportacion) */
const char *layout_ruta(void);
const char *layout_estado(int *ok);                                   /* el ultimo aviso (y si es bueno) */
const char *layout_fuente(uint32_t *n);                               /* el HTML o LaTeX */
void layout_info(char *o, int cap);                                   /* "3 paginas · A4 · LaTeX" */
int  layout_viendo_fuente(void);
void layout_ver(int fuente);                                          /* 0 las paginas, 1 la fuente */
void layout_zoom(int d);
void layout_zoom_txt(char *o, int cap);
void layout_recargar(void);
void layout_editar(void);                                             /* en el Bloc de notas */
void layout_copiar(void);                                             /* la fuente, al portapapeles */
int  layout_ocupado(void);                                            /* exportando */
int  layout_exportar(const char *fmt);                                /* "pdf" o "html", en un hilo; 0 = empezada */
int  layout_generar(const char *desc);                                /* lo pide al agente de documentos; 0 = pedido */
int  layout_revisar(const char *deseos);                              /* revisarlo con IA; 0 = pedido */
void layout_abre_fuente(const char *src, uint32_t len, const char *ruta);
void layout_abre_fuente_ruta(const char *ruta);                     /* lee ese .tex o .html */
void layout_area(int x, int y, int w, int h);                         /* las paginas (o la fuente) y su barra de desplazamiento */
int  layout_area_raton(int32_t mx, int32_t my, int x, int y, int w, int h, int wheel, int held, int clic);   /* 1 = repintar */
int  layout_area_tecla(char c, int ctrl);                             /* 1 si la uso */
#endif
