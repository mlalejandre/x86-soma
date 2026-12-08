#ifndef SOMA_PRES_IA_CORE_H
#define SOMA_PRES_IA_CORE_H
/* SOMA_636_PRES_IA: crear una presentacion a partir de una frase ("SOMA, hazme una presentacion de 8 diapositivas sobre la energia
 * solar, estilo oceano, y exportala a PowerPoint"). Puro (se prueba en el anfitrion): entender la peticion, pedirle el guion al
 * modelo de lenguaje y convertir un guion en Markdown (el del modelo, un documento, unas notas o un articulo de la Wikipedia
 * local) en diapositivas con su diseno, su tema, sus transiciones y, si se pide, sus animaciones. */
#include <stdint.h>
#include "pres_core.h"

struct pr_ia_pide {
    char tema[160];                  /* de que va ("la energia solar") */
    char fuente[192];                /* "a partir de <ruta>" (un .md o .txt) */
    int  n;                          /* diapositivas pedidas (0 = las que salgan, 8 con el modelo) */
    int  tema_visual;                /* 0..PR_TEMAS-1 o -1 = segun de que trate */
    int  ancho43, animar, pdf, pptx, presentar, del_documento;
    int  publico;                    /* 0 general, 1 ninos, 2 empresa/profesional, 3 clase/universidad */
};
/* 1 si la frase pide una presentacion (y la deja entendida en p) */
int  pr_ia_entiende(const char *frase, struct pr_ia_pide *p);
/* las instrucciones para el modelo: un guion en Markdown con el formato que pr_ia_markdown entiende */
void pr_ia_prompt(const struct pr_ia_pide *p, char *sys, uint32_t scap, char *usr, uint32_t ucap);
/* el guion -> la presentacion: "# titulo" (portada; el primer parrafo, subtitulo), "## diapositiva", "- vineta" (sangrada: nivel),
 * "1. numerada", parrafos (frases como vinetas), "> cita -- autor" (diapositiva de cita), "![texto](ruta)" (imagen y texto),
 * "Notas: ..." (notas del orador), "=== seccion ===" o "# Parte" despues de la portada (diapositiva de seccion). Tambien el
 * texto de la Wikipedia ("== Seccion =="). Divide lo que no cabe, recorta lo que sobra y cierra con "Gracias". 0 = bien */
int  pr_ia_markdown(const char *md, const struct pr_ia_pide *p, struct pr_pres *out);
/* sin modelo ni texto de partida: un esqueleto ordenado sobre el tema para rellenar (lo dice en las notas) */
void pr_ia_esqueleto(const struct pr_ia_pide *p, struct pr_pres *out);
int  pr_ia_tema_para(const char *tema);  /* el tema visual que pega con el asunto */
#endif
