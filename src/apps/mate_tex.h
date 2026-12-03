/* SOMA_464_PROBLEMAS: de la sintaxis del motor matematico a LaTeX (para ensenar las formulas como en un libro).
 *   "sqrt(2*h/g)" -> "\sqrt{\frac{2h}{g}}",  "v0 + 9.8*t" -> "v_{0} + 9{,}8\,t",  "integra(x^2, x, 0, 3)" -> "\int_{0}^{3} x^{2}\,dx".
 *   Es un lector propio (no usa el motor ni su cerrojo): no simplifica nada, la formula sale tal como se escribio.
 *   Numeros con coma decimal ({,}), notacion cientifica con \cdot 10^{n}, letras griegas por su nombre (alpha, theta, Delta...),
 *   subindices (v0 -> v_{0}, vf -> v_{f}, v_max -> v_{\mathrm{max}}), funciones y ordenes del motor (deriva, integra, limite,
 *   sumatorio, resuelve...), listas y matrices.
 *   sust (puede ser 0): para cada nombre, el texto (en la sintaxis del motor) que lo sustituye, o 0 si se deja; asi sale la linea
 *   "con los datos": g*t^2/2 -> 9{,}8\cdot 2{,}02^{2}/2 con los parentesis que hagan falta. */
#ifndef SOMA_MATE_TEX_H
#define SOMA_MATE_TEX_H
#include <stdint.h>

typedef const char *(*mt_tex_sust_fn)(const char *nombre, void *u);
/* 0 bien; -1 no se entiende (en o queda el texto tal cual, escapado para LaTeX) */
int mt_tex(const char *expr, char *o, uint32_t cap, mt_tex_sust_fn sust, void *u);
/* un nombre de variable en LaTeX (v0 -> v_{0}, theta -> \theta) */
void mt_tex_nombre(const char *nombre, char *o, uint32_t cap);
/* un numero del motor ("9.8", "1.6e-19", "-3") con coma decimal; cifras: significativas (0 = todas) */
void mt_tex_numero(const char *num, char *o, uint32_t cap);
/* texto normal dentro de una formula: escapa # $ % & _ { } ~ ^ \ */
void mt_tex_texto(const char *s, char *o, uint32_t cap);
#endif
