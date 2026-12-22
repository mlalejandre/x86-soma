/* SOMA_451_PARTITURAS: la aplicacion Partituras (al estilo de Encore): editor de partituras con su sintetizador MIDI.
 * Escribir con el raton (modo escritura: clic en el pentagrama) o con el teclado (A-G notas, 1-7 figuras, punto, 0 silencio,
 * flechas, Mayus+letra acorde, T ligadura), grabar en tiempo real con el teclado del ordenador como piano y metronomo,
 * reproducir con tempo, volumen, repeticiones y dinamicas; transportar, extraer partes, compases por sistema, cifrado,
 * letra, tablatura de guitarra; guarda .spt y exporta/importa MIDI y MusicXML. */
#ifndef SOMA_PARTITURA_GUI_H
#define SOMA_PARTITURA_GUI_H
#include <stdint.h>
void partitura_gui_init(void);
void partitura_gui_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focused);
int  partitura_gui_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int  partitura_gui_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held, int rclick);
int  partitura_gui_key(char c);                   /* 0 = Esc sin nada que cerrar (cerrar la ventana) */
int  partitura_gui_tick(void);                    /* 1 = redibujar (reproduciendo o grabando) */
uint32_t partitura_gui_version(void);
int  partitura_gui_cambiada(void);                /* SOMA_953_A_SALVO */
const char *partitura_gui_ruta(void);
int  partitura_gui_salva(const char *ruta);
int  partitura_gui_clip_op(int op);
int  partitura_gui_ocupada(void);                 /* reproduciendo o grabando (para el borde animado) */
void partitura_gui_cierra(void);                  /* la ventana se ha cerrado: para lo que suene */
void partitura_gui_abre(const char *ruta);        /* .spt, .mid o .musicxml */
int  partitura_cmd(const char *args, char *out, uint32_t max);   /* la orden `partitura` */
#endif
