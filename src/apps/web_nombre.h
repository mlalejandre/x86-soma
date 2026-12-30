/* SOMA_1324_NOMBRE: con que nombre se presenta el navegador, en un solo sitio (la red, los WebSocket y navigator.userAgent).
 * Como los demas navegadores que no son los primeros (Edge, Opera), dice a cual se parece y luego quien es: "SOMA-Browser/2.0". Se parece a Chrome, que es con el que se compara
 * cada parche. "like Linux", porque hay webs que toman por telefono a quien no diga un sistema de ordenador que conozcan (rtve.es dejaba su menu vacio). Antes decia parecerse a
 * Safari 26. */
#ifndef SOMA_WEB_NOMBRE_H
#define SOMA_WEB_NOMBRE_H
#define WEB_PARECIDO "AppleWebKit/537.36 (KHTML, like Gecko) Chrome/140.0.0.0 Safari/537.36"
#define WEB_NOMBRE "Mozilla/5.0 (X11; SOMA; like Linux x86_64) " WEB_PARECIDO " SOMA-Browser/2.0"
/* Las webs que solo abren a los nombres de una lista, y a cualquier otro le piden que actualice el navegador, aunque sepa hacer lo mismo: ahi, el nombre pelado (Firefox lleva una lista
 * asi, "webcompat"). Es solo lo que se dice al pedir la pagina: dentro, navigator.userAgent
 * lleva siempre nuestro nombre. Y solo para eso: una web que comprueba si hay una persona no entra aqui nunca */
static inline const char *web_nombre(const char *sitio)
{
    static const char *const SOLO[] = { "web.whatsapp.com" };
    for (unsigned i = 0; sitio && i < sizeof SOLO / sizeof *SOLO; i++) { const char *a = sitio, *b = SOLO[i]; while (*b && *a == *b) { a++; b++; } if (!*b && (!*a || *a == ':' || *a == '/')) return "Mozilla/5.0 (X11; Linux x86_64) " WEB_PARECIDO; }
    return WEB_NOMBRE;
}
#endif
