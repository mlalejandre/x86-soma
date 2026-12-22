#ifndef SOMA_WEB_DIAG_H
#define SOMA_WEB_DIAG_H
/* SOMA_959_DIAGNOSTICO: lo que a una pagina le falto en este navegador. Lo apunta web_css.c (wc_new vacia la lista: una por pagina), avisan
 * el CSS y el JavaScript, y se lee desde la pagina con __diag(desde): asi llega al nucleo por la consola de siempre.
 * tipo: 'C' propiedad CSS que no se conoce, 'A' nombre global (API) que la pagina busco y no existe, 'E' error, 'V' aviso, 'H' descarga. */
#include <stdint.h>
__attribute__((weak)) void (*web_diag_hook)(char tipo, const char *t, uint32_t n);   /* 0 = nadie apunta (pruebas sin CSS) */
__attribute__((weak)) uint32_t (*web_diag_lee)(char *o, uint32_t cap);
__attribute__((weak)) int web_diag_quieto;                                           /* >0: lo que mira el propio motor no cuenta */
#endif
