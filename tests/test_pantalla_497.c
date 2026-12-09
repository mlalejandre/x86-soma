/* SOMA_497_PANTALLA: que peticiones miran la pantalla (ar_pantalla, src/agent/agent_ruta.c). */
#include <stdio.h>
#include "agent_ruta.h"

static int fallos, n;
static void ck(const char *m, int quiere)
{
    n++;
    int r = ar_pantalla(m);
    if (r != quiere) { fallos++; fprintf(stderr, "FALLA \"%s\": %d (se esperaba %d)\n", m, r, quiere); }
}
int main(void)
{
    /* mirar lo que hay */
    ck("analiza lo que estoy viendo", 1);
    ck("\302\277Qu\303\251 hay en mi pantalla?", 1);
    ck("expl\303\255came este error", 1);
    ck("\302\277qu\303\251 significa este mensaje?", 1);
    ck("l\303\251eme lo que pone", 1);
    ck("resume esta p\303\241gina", 1);
    ck("trad\303\272ceme esta ventana al ingl\303\251s", 1);
    ck("\302\277qu\303\251 opinas de este gr\303\241fico?", 1);
    ck("mira mi pantalla y dime si ves algo raro", 1);
    ck("\302\277por qu\303\251 sale este aviso?", 1);
    ck("revisa este c\303\263digo", 1);
    ck("\302\277qu\303\251 es esto?", 1);
    /* como hacer algo aqui */
    ck("\302\277c\303\263mo hago esto?", 2);
    ck("no s\303\251 qu\303\251 hacer aqu\303\255", 2);
    ck("\302\277en qu\303\251 bot\303\263n le doy para guardar?", 2);
    ck("ay\303\272dame con esta aplicaci\303\263n", 2);
    ck("\302\277c\303\263mo se usa este programa?", 2);
    ck("\302\277d\303\263nde pulso para exportar?", 2);
    ck("no s\303\251 c\303\263mo hacer esto, ay\303\272dame", 2);
    /* no miran la pantalla */
    ck("\302\277c\303\263mo hago una tortilla de patatas?", 0);
    ck("no s\303\251 c\303\263mo se hace una declaraci\303\263n de la renta", 0);
    ck("haz una captura de pantalla", 0);
    ck("sube el brillo de la pantalla", 0);
    ck("pon un fondo de pantalla de monta\303\261as", 0);
    ck("busca las noticias de hoy", 0);
    ck("expl\303\255came la teor\303\255a de la relatividad", 0);
    ck("dibuja un gato en la pantalla", 0);
    ck("escribe un correo a Ana", 0);
    ck("qu\303\251 hora es", 0);
    ck("resume el libro El Quijote", 0);
    ck("\302\277qu\303\251 pone en el art\303\255culo 14 de la Constituci\303\263n?", 0);
    ck("", 0);
    /* SOMA_646_ORQUESTA: mas formas de preguntar por lo que se ve, y la captura con pregunta */
    ck("\302\277qu\303\251 aparece en pantalla?", 1);
    ck("\302\277qu\303\251 ves?", 1);
    ck("l\303\251eme el error que me sale", 1);
    ck("\302\277de qu\303\251 va el documento que tengo abierto?", 1);
    ck("\302\277qu\303\251 significa lo que pone en la terminal?", 1);
    ck("\302\277esto que me aparece es un virus?", 1);
    ck("\302\277qu\303\251 me est\303\241 pidiendo esta ventana?", 1);
    ck("\302\277qu\303\251 es ese icono de la barra de arriba?", 1);
    ck("\302\277cu\303\241ntas diapositivas tiene la presentaci\303\263n que tengo abierta?", 1);
    ck("\302\277qu\303\251 te parece la partitura que tengo delante?", 1);
    ck("haz una captura y dime qu\303\251 ves", 1);
    ck("haz un pantallazo y expl\303\255came c\303\263mo hago para exportar", 2);
    ck("mira el error que sale en la terminal, \302\277c\303\263mo lo arreglo?", 2);
    ck("haz una captura de pantalla y gu\303\241rdala", 0);
    ck("abre el navegador", 0);
    ck("\302\277qu\303\251 tengo en la agenda esta semana?", 0);
    ck("\302\277qu\303\251 echan hoy en la tele?", 0);
    ck("muestrame los archivos de la carpeta Documentos que empiecen por la letra a", 0);
    printf("test_pantalla_497: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
