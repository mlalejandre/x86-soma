/* SOMA_460_COMPRESOR: la aplicacion Compresor. Abre ZIP, TAR, GZ y TAR.GZ (con contrasena: ZipCrypto y AES), ensena lo que hay
 * dentro por carpetas, extrae todo o lo elegido, prueba que esta bien, y crea comprimidos nuevos (ZIP con AES-256 si se pone
 * contrasena, TAR, TAR.GZ y GZ). El trabajo va en un hilo, con barra de progreso y Cancelar. Lo abre tambien el gestor de
 * archivos (doble clic en un comprimido, Extraer aqui, Comprimir en ZIP). */
#ifndef SOMA_ARC_GUI_H
#define SOMA_ARC_GUI_H
#include <stdint.h>
void arc_gui_init(void);
void arc_gui_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focused);
int  arc_gui_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int  arc_gui_key(char c);                           /* 0 = Esc sin nada que cerrar (cerrar la ventana) */
int  arc_gui_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held, int rclick);
int  arc_gui_tick(void);                            /* 1 = redibujar */
uint32_t arc_gui_version(void);
int  arc_gui_clip_op(int op);
int  arc_gui_ocupada(void);
/* lo que piden el gestor de archivos y la consola */
void arc_gui_abre(const char *ruta);                                       /* abre (y lista) un comprimido */
void arc_gui_extrae(const char *ruta, const char *dest);                   /* abre y extrae todo en dest (0 = carpeta nueva al lado) */
void arc_gui_comprime(const char *const *fuentes, int n, const char *salida, int directo);   /* directo: sin dialogo (ZIP normal en salida) */
int  arc_gui_cmd(const char *args, char *out, uint32_t cap);               /* orden compresor [archivo] */
#endif
