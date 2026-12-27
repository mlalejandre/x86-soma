/* SOMA_1218_PC_ASPECTO: como se ve SOMA PC: los microchips, los botones de la caja, los numeros de los megahercios y las unidades. Solo dibuja; las zonas donde
 * se pulsa son de pc_app.c. Todo a cualquier tamano y sin imagenes: rectangulos redondeados, degradados y lineas. */
#ifndef SOMA_PC_ASPECTO_H
#define SOMA_PC_ASPECTO_H
#include <stdint.h>
enum { PCA_NORMAL = 0, PCA_ENCIMA = 1, PCA_PUESTO = 2 };                          /* estado de un boton: con el raton encima, encendido */
enum { PCA_DISQ5 = 0, PCA_DISQ3, PCA_DURO, PCA_CARPETA, PCA_CD };                 /* unidades */
void pca_texto(int x, int y, int h, const char *s, int px, uint32_t col, int negrita);
int  pca_ancho(const char *s, int px, int negrita);
void pca_caja(int x, int y, int w, int h);                                        /* el frontal de la caja, de chapa */
void pca_chip(int x, int y, int w, int h, int perfil);                            /* el procesador de ese ordenador, visto desde arriba */
void pca_encender(int cx, int cy, int r, int estado);
void pca_reset(int cx, int cy, int r, int estado);
void pca_turbo(int x, int y, int w, int h, int estado);
int  pca_lcd_ancho(int h);
void pca_lcd(int x, int y, int h, const char *mhz, int on);                       /* hasta cuatro cifras y un punto, de siete segmentos */
void pca_unidad(int x, int y, int lado, int clase, int hay, int luz);             /* el icono, cuadrado; luz: esta leyendo o escribiendo */
void pca_expulsar(int cx, int cy, uint32_t argb);
#endif
