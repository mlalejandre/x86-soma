/* SOMA_824_CLAVES: las contrasenas guardadas del navegador (src/apps/web_claves.c).   cc ... tests/test_web_claves_824.c src/apps/web_claves.c */
#include <stdio.h>
#include <string.h>
#include "../src/apps/web_claves.h"
static int fails, checks;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static struct wc C, D;
static char buf[100000];
int main(void)
{
    const char *O = "https://correo.example";
    CK(wc_que_ofrecer(&C, O, "ana", "x1") == 1, "nueva: ofrecer guardarla");
    CK(wc_que_ofrecer(&C, O, "ana", "") == 0 && wc_que_ofrecer(&C, "", "ana", "x") == 0, "sin contrasena o sin sitio: nada");
    CK(wc_guarda_cuenta(&C, O, "ana", "x1") && C.n == 1, "guardar");
    CK(wc_que_ofrecer(&C, O, "ana", "x1") == 0, "la misma: nada");
    CK(wc_que_ofrecer(&C, O, "ana", "x2") == 2, "otra contrasena: ofrecer actualizarla");
    CK(wc_guarda_cuenta(&C, O, "ana", "x2") && C.n == 1 && !strcmp(C.e[0].clave, "x2"), "actualizar, sin repetir");
    CK(wc_que_ofrecer(&C, O, "luis", "y") == 1, "otro usuario en el mismo sitio: nueva");
    wc_guarda_cuenta(&C, O, "luis", "y\tz");
    CK(C.n == 2 && !strcmp(C.e[1].clave, "y z"), "sin tabuladores en lo guardado");
    CK(wc_primera(&C, O) == 0 && wc_primera(&C, "https://otro") < 0, "la primera del sitio");
    CK(wc_pon_nunca(&C, "https://banco.example") && wc_nunca(&C, "https://banco.example") && wc_que_ofrecer(&C, "https://banco.example", "a", "b") == 0, "nunca en este sitio");
    CK(wc_primera(&C, "https://banco.example") < 0, "un 'nunca' no se rellena");
    uint32_t n = wc_texto(&C, buf, sizeof buf);
    wc_carga(&D, buf, n);
    CK(D.n == 3 && !strcmp(D.e[1].usuario, "luis") && D.e[2].nunca, "guardar y cargar");
    { const char *r = "roto\nhttps://a\tu\t\t0\nhttps://b\tu\tk\t0\n"; wc_carga(&D, r, (uint32_t)strlen(r)); }
    CK(D.n == 1 && !strcmp(D.e[0].origen, "https://b"), "lineas rotas y sin contrasena: fuera");
    n = wc_pagina(&C, 1, 0, "file:///sys/claves_web.html", buf, sizeof buf);
    CK(strstr(buf, "correo.example") && strstr(buf, "luis") && !strstr(buf, "x2") && !strstr(buf, "y z"), "la pagina no ensena las contrasenas");
    CK(strstr(buf, "Nunca se guardan") && strstr(buf, "?quitar=2") && strstr(buf, "sin cifrar"), "con 'nunca', quitar y el aviso sin cifrar");
    wc_pagina(&C, 1, 1, "x", buf, sizeof buf);
    CK(strstr(buf, "cifradas con la contrase"), "con llavero: cifradas");
    CK(wc_quita_i(&C, 0) && C.n == 2 && !strcmp(C.e[0].usuario, "luis"), "quitar");
    int limpio = 1; for (unsigned i = 0; i < sizeof C.e[2]; i++) if (((unsigned char *)&C.e[2])[i]) limpio = 0;
    CK(limpio, "el hueco queda a cero (sin restos de contrasenas)");
    for (int i = 0; i < WC_MAX + 3; i++) { char o[40]; snprintf(o, sizeof o, "https://s%d", i); wc_guarda_cuenta(&D, o, "u", "k"); }
    CK(D.n == WC_MAX, "como mucho 100");
    printf("test_web_claves_824: %d comprobaciones, %d fallos\n", checks, fails);
    return fails != 0;
}
