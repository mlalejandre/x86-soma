/* SOMA_1027_PESTANAS: que peticiones a SOMA son encargos para el navegador (ar_navega, src/agent/agent_ruta.c). */
#include <stdio.h>
#include "agent_ruta.h"

static int fallos, n;
static void ck(const char *m, int quiere)
{
    n++;
    int r = ar_navega(m);
    if (r != quiere) { fallos++; fprintf(stderr, "FALLA \"%s\": %d (se esperaba %d)\n", m, r, quiere); }
}
int main(void)
{
    ck("navega a idealista y busca pisos en Lugo", 1);
    ck("usa el navegador para comparar precios de un Kindle", 1);
    ck("Utiliza el navegador para mirar los trenes de ma\303\261ana a Valencia", 1);
    ck("entra en renfe.com y mira los trenes de ma\303\261ana", 1);
    ck("ve a www.aemet.es y dime el tiempo en Lugo", 1);
    ck("abre amazon.es y busca auriculares baratos", 1);
    ck("comp\303\241rame precios de un port\303\241til de 14 pulgadas", 1);
    ck("busca vuelos a Roma y abre las tres mejores opciones en pesta\303\261as", 1);
    ck("abre el navegador y busca un hotel en Oviedo", 1);
    ck("mu\303\251strame alternativas a este m\303\263vil en el navegador", 1);
    /* ordenes y otras cosas: no */
    ck("abre el navegador", 0);
    ck("navega a marca.com", 0);
    ck("abre marca.com", 0);
    ck("abre notas.txt y resume lo que pone", 0);
    ck("entra en la carpeta Documentos y borra los archivos viejos", 0);
    ck("abre ajustes y sube el brillo", 0);
    ck("investiga sobre el lince ib\303\251rico", 0);
    ck("\302\277qu\303\251 tiempo hace en Lugo?", 0);
    ck("escribe un correo a Ana", 0);
    ck("cu\303\241nto es 2.5 por 4 y para qu\303\251 sirve", 0);
    /* SOMA_1329_DE_CERO: "quiero que uses el navegador web para..." iba al agente general */
    ck("quiero que uses el navegador web para buscar un hotel en Oviedo", 1);
    ck("Quiero que utilices el navegador para comparar tres port\303\241tiles", 1);
    ck("\302\277puedes usar el navegador web para ver el horario del museo del Prado?", 1);
    ck("necesito que abras el navegador y busques una receta de pulpo", 1);
    ck("usa tu navegador web para descargar un archivo pdf del BOE", 1);
    ck("empieza de cero en el navegador", 1);
    ck("reinicia el contexto del navegador", 1);
    ck("c\303\263mo se usa el navegador para guardar una foto", 0);
    ck("escribe un programa que use el navegador para bajar fotos", 0);
    ck("usa el navegador de archivos para mover las fotos", 0);
    ck("", 0); ck(0, 0);
    printf("test_navega_1027: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
