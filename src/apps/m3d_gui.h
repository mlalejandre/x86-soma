/* SOMA_813_MODELADO_3D: la ventana "Modelado 3D" (al estilo de Blender, sencilla). Arriba, archivo (nuevo, abrir, guardar, exportar a
 * OBJ y STL) y las piezas que se pueden anadir; en medio, la vista 3D (arrastrar: girar; Mayus+arrastrar: desplazar; rueda: acercar;
 * arrastrar la pieza elegida: moverla por el suelo, con Mayus en altura); a la derecha, la lista de piezas y las propiedades de la
 * elegida (nombre, posicion, giro, medidas, color); abajo, la barra para pedirle a la IA lo que se quiera construir o cambiar, o para
 * escribir una pieza directamente ("cubo caja tam=1,1,0.5 color=rojo"). Ctrl+Z deshace. Abre .s3d, .obj y .stl. */
#ifndef SOMA_M3D_GUI_H
#define SOMA_M3D_GUI_H
#include <stdint.h>
void m3d_gui_init(void);
void m3d_gui_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focused);
int  m3d_gui_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int  m3d_gui_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held, int rclick);
int  m3d_gui_key(char c);                 /* 0 = Esc sin nada que hacer (cerrar la ventana) */
int  m3d_gui_tick(void);                  /* 1 = repintar (la IA trabaja o ha terminado) */
uint32_t m3d_gui_version(void);
int  m3d_gui_cambiada(void);          /* SOMA_953_A_SALVO */
const char *m3d_gui_ruta(void);
int  m3d_gui_salva(const char *ruta);
int  m3d_gui_clip_op(int op);
int  m3d_gui_ocupada(void);               /* la IA esta disenando (borde vivo) */
void m3d_gui_abre(const char *ruta);      /* .s3d, .obj o .stl */
/* lo que hay ahora (para las pruebas y el agente) */
int  m3d_gui_texto(char *out, uint32_t cap);
int  m3d_gui_aplica(const char *lineas);  /* como escribirlo en la barra (piezas, no peticiones a la IA). Cuantas lineas malas */
#endif
