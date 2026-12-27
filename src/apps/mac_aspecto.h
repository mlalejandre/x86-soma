/* SOMA_1224_MAC_VENTANA: como se ve SOMA MAC: plastico claro, lineas negras de un punto, botones blancos y ventanas con su barra rayada, a la manera de los
 * ordenadores de escritorio de los 80. Todo dibujado aqui, sin imagenes ni marcas de nadie. Solo dibuja; las zonas son de mac_app.c. */
#ifndef SOMA_MAC_ASPECTO_H
#define SOMA_MAC_ASPECTO_H
#include <stdint.h>
enum { MAA_ENCIMA = 1, MAA_PUESTO = 2, MAA_NO = 4 };                              /* con el raton encima; elegido; no se puede ahora */
enum { MAA_DISQ = 0, MAA_DURO, MAA_CARPETA };
int  maa_ancho(const char *s, int px, int negrita);
void maa_texto(int x, int y, int h, const char *s, int px, uint32_t col, int negrita);
void maa_texto_en(int x, int y, int w, int h, const char *s, int px, uint32_t col, int negrita, int centro);      /* recortado a w */
void maa_fondo(int x, int y, int w, int h);                                       /* el gris de puntos del escritorio */
void maa_caja(int x, int y, int w, int h, int abajo);                             /* una franja de plastico; abajo: es la de abajo */
void maa_ventana(int x, int y, int w, int h, const char *titulo, int activa);     /* barra de 22 */
void maa_boton(int x, int y, int w, int h, const char *s, int estado, int principal);
void maa_compacto(int x, int y, int w, int h, int modelo, int encendido);         /* el ordenador, visto de frente: de una pieza, o el monitor sobre su caja (3; 4, la caja grande de los Macintosh II); 5, el Apple 1; 6, el Apple II; 7, los LC; 8, el Color Classic; 9, el Lisa */
void maa_unidad(int x, int y, int lado, int clase, int hay, int luz);
void maa_expulsar(int cx, int cy, uint32_t col);
void maa_marca(int x, int y, int l, int bien);                                    /* una casilla: marcada o vacia */
#endif
