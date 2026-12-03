/* SOMA_373_MATEMATICO: la aplicacion Calculadora. Basica, cientifica y de matematicas (derivar, integrar, resolver, limites, series,
 * matrices, ecuaciones diferenciales) con el MISMO motor exacto que la hoja de calculo y el agente "el matematico": numeros enteros sin
 * limite, fracciones, radicales y simbolico; la aproximacion decimal al lado. Historial (clic = reutilizar), variables (a := 3,
 * f(x) := ...), ans, grados o radianes, copiar el resultado. El calculo va en un hilo: la ventana no se para. */
#ifndef SOMA_CALC_APP_H
#define SOMA_CALC_APP_H
#include <stdint.h>
void calc_app_init(void);
void calc_app_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focused);
int  calc_app_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int  calc_app_key(char c);                          /* 0 = Esc con la entrada vacia (cerrar la ventana) */
int  calc_app_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held, int rclick);
int  calc_app_tick(void);                           /* 1 = redibujar (ha terminado un calculo) */
uint32_t calc_app_version(void);
int  calc_app_clip_op(int op);
void calc_app_pon(const char *expr, int calcula);   /* deja una expresion en la entrada (y la calcula) */
int  calc_app_ocupada(void);                         /* calculando */
void calc_app_problema(const char *enunciado);        /* SOMA_464_PROBLEMAS: abre el modo Problemas con ese enunciado */
void calc_app_pon_maquetador(void (*f)(const char *ruta));   /* SOMA_465: quien abre el .tex exportado (pruebas) */
#endif
