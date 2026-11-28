/* SOMA_367_NOTICIAS_ORBE: que noticias pide una frase (nt_intencion, src/apps/noticias_rss.c) */
#include <stdio.h>
#include <string.h>
#include "noticias_rss.h"
static int fallos, n;
#define CK(c, ...) do { ++n; if (!(c)) { ++fallos; printf("FALLO: " __VA_ARGS__); printf("\n"); } } while (0)
static int cat_de(const char *f, char *lug) { int c = -9; char l[64]; if (!nt_intencion(f, &c, l, sizeof l)) return -1; if (lug) strcpy(lug, l); return c; }
int main(void)
{
    char l[64];
    CK(cat_de("¿Cuáles son las noticias locales de hoy?", l) == NTC_LOCAL && !l[0], "locales");
    CK(cat_de("dime las noticias de España", l) == NTC_ESPANA && !l[0], "espana: lugar [%s]", l);
    CK(cat_de("qué noticias tecnológicas hay", 0) == NTC_TECNO, "tecnologicas");
    CK(cat_de("Noticias de tecnología", 0) == NTC_TECNO, "de tecnologia");
    CK(cat_de("cuéntame las últimas noticias de deportes", 0) == NTC_DEPORTES, "deportes");
    CK(cat_de("titulares de economía", 0) == NTC_ECONOMIA, "titulares economia");
    CK(cat_de("qué ha pasado hoy en el mundo", 0) == NTC_MUNDO, "mundo");
    CK(cat_de("dame las noticias", 0) == NTC_PORTADA, "sin categoria: portada");
    CK(cat_de("¿hay alguna noticia importante?", 0) == NTC_PORTADA, "una noticia importante");
    CK(cat_de("noticias de Villafranca del Bierzo", l) == NTC_LOCAL && !strcmp(l, "Villafranca del Bierzo"), "lugar compuesto [%s]", l);
    CK(cat_de("qué noticias hay en León?", l) == NTC_LOCAL && !strcmp(l, "León"), "lugar con tilde [%s]", l);
    CK(cat_de("noticias locales de Ponferrada", l) == NTC_LOCAL && !strcmp(l, "Ponferrada"), "local con lugar [%s]", l);
    CK(cat_de("noticias de la ciencia", 0) == NTC_CIENCIA, "de la ciencia");
    CK(cat_de("¿qué dice la prensa hoy?", 0) == NTC_PORTADA, "la prensa");
    /* lo que no es "dame las noticias" */
    CK(cat_de("investiga las noticias sobre la vivienda", 0) == -1, "investigar: no");
    CK(cat_de("busca noticias sobre la guerra", 0) == -1, "tema concreto: no");
    CK(cat_de("escribe un informe con las noticias de hoy", 0) == -1, "informe: no");
    CK(cat_de("qué tiempo hace mañana", 0) == -1, "otra cosa: no");
    CK(cat_de("abre el navegador", 0) == -1, "otra cosa 2: no");
    CK(cat_de("guarda las noticias en memoria", 0) == -1, "guardar: no");
    /* imagenes de los titulares */
    {   const char *X = "<rss><channel><title>Diario</title>"
            "<item><title>Uno con media</title><link>https://d.es/1</link><media:content url=\"https://d.es/1.jpg\" medium=\"image\" /></item>"
            "<item><title>Dos con enclosure</title><link>https://d.es/2</link><enclosure url=\"https://d.es/2.png\" type=\"image/png\" length=\"9\"/></item>"
            "<item><title>Tres con audio</title><link>https://d.es/3</link><enclosure url=\"https://d.es/3.mp3\" type=\"audio/mpeg\"/></item>"
            "<item><title>Cuatro con img</title><link>https://d.es/4</link><description>&lt;p&gt;&lt;img src=&quot;https://d.es/4.webp&quot; alt=&quot;x&quot;&gt;Texto largo de la noticia&lt;/p&gt;</description></item>"
            "<item><title>Cinco con thumbnail</title><link>https://d.es/5</link><media:thumbnail url=\"https://d.es/5.jpg\"/></item>"
            "<item><title>Seis sin nada</title><link>https://d.es/6</link><media:content url=\"javascript:x\"/></item>"
            "</channel></rss>";
        struct nt_item it[8]; int k = nt_rss(X, (uint32_t)strlen(X), it, 8, 0); nt_sanea(it, k);
        CK(k == 6, "items: %d", k);
        CK(!strcmp(it[0].img, "https://d.es/1.jpg"), "media:content [%s]", it[0].img);
        CK(!strcmp(it[1].img, "https://d.es/2.png"), "enclosure de imagen [%s]", it[1].img);
        CK(!it[2].img[0], "enclosure de audio: nada [%s]", it[2].img);
        CK(!strcmp(it[3].img, "https://d.es/4.webp") && strstr(it[3].desc, "Texto largo") && !strstr(it[3].desc, "img"), "img del resumen [%s] [%s]", it[3].img, it[3].desc);
        CK(!strcmp(it[4].img, "https://d.es/5.jpg"), "thumbnail [%s]", it[4].img);
        CK(!it[5].img[0], "url no valida: nada"); }
    printf("test_noticias_orbe_367: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
