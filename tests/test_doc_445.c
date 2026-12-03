/* SOMA_445_IMAGENES: las imagenes en el nucleo del procesador de textos: reconocer PNG, JPEG (base y progresivo) y GIF por su
 * cabecera (y no lo demas), crearlas (a 96 ppp o a un tamano), insertarlas en el texto como un caracter, cambiar su tamano (con
 * sus limites), el texto y la busqueda sin ellas, lo de fuera no trae imagenes falsas (U+E100..: U+FFFD), copiar el documento
 * (los mismos bytes con un contador: deshacer no los duplica), pegar en otro documento (se copian), quitar las que ya no estan
 * (y renumerar), "SOMA-DOC 6" (ida y vuelta; el 5 si no hay; lo que se rechaza), Markdown (data: con los bytes; para la IA,
 * "[imagen]") y fuzz. Sin fugas (ASan).
 *   cc ... tests/test_doc_445.c src/apps/doc_core.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doc_core.h"

void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }

static int fails, checks;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static void pon(struct dc_doc *d, uint32_t p, const char *s) { struct dc_pos x = { p, d->p[p].n }; dc_inserta(d, x, s, (uint32_t)strlen(s), 0); }
/* cabeceras de verdad (lo que mira SOMA): PNG 300 x 200, JPEG 640 x 480 (con APP0 y DQT delante del SOF0), JPEG progresivo, GIF */
static const uint8_t PNG[] = { 0x89, 'P', 'N', 'G', 13, 10, 26, 10, 0, 0, 0, 13, 'I', 'H', 'D', 'R', 0, 0, 1, 44, 0, 0, 0, 200, 8, 2, 0, 0, 0, 1, 2, 3, 4 };
static const uint8_t JPG[] = { 0xFF, 0xD8, 0xFF, 0xE0, 0, 16, 'J', 'F', 'I', 'F', 0, 1, 1, 0, 0, 1, 0, 1, 0, 0, 0xFF, 0xDB, 0, 4, 0, 1,
                               0xFF, 0xC0, 0, 17, 8, 1, 0xE0, 2, 0x80, 3, 1, 0x22, 0, 2, 0x11, 1, 3, 0x11, 1, 0xFF, 0xD9 };
static const uint8_t JPP[] = { 0xFF, 0xD8, 0xFF, 0xC2, 0, 17, 8, 0, 10, 0, 20, 3, 1, 0x22, 0, 2, 0x11, 1, 3, 0x11, 1, 0xFF, 0xD9 };
static const uint8_t GIF[] = { 'G', 'I', 'F', '8', '9', 'a', 64, 0, 32, 0, 0, 0, 0, 0x3B };
static int carga(struct dc_doc *e, const char *s, uint32_t n) { return dc_carga(e, s, n); }
static uint32_t ser(const struct dc_doc *d, char **o) { uint32_t c = dc_serializa_tam(d) + 64; *o = malloc(c); return dc_serializa(d, *o, c); }

int main(void)
{
    int w = 0, h = 0;
    CK(dc_img_medidas(PNG, sizeof PNG, &w, &h) == DCIM_PNG && w == 300 && h == 200, "PNG 300 x 200");
    CK(dc_img_medidas(JPG, sizeof JPG, &w, &h) == DCIM_JPEG && w == 640 && h == 480, "JPEG 640 x 480 (el SOF0 tras APP0 y DQT)");
    CK(dc_img_medidas(JPP, sizeof JPP, &w, &h) == DCIM_JPEG && w == 20 && h == 10, "JPEG progresivo (SOF2)");
    CK(dc_img_medidas(GIF, sizeof GIF, &w, &h) == DCIM_GIF && w == 64 && h == 32, "GIF 64 x 32");
    CK(!dc_img_medidas((const uint8_t *)"hola, no soy una imagen", 23, &w, &h) && !dc_img_medidas(PNG, 20, &w, &h) && !dc_img_medidas(JPG, 10, &w, &h), "lo demas (o cortado), no");
    { uint8_t z[sizeof PNG]; memcpy(z, PNG, sizeof z); z[16] = z[17] = z[18] = z[19] = 0; CK(!dc_img_medidas(z, sizeof z, &w, &h), "ancho 0, no"); }
    { uint8_t z[sizeof JPG]; memcpy(z, JPG, sizeof z); z[23] = 1; CK(!dc_img_medidas(z, sizeof z, &w, &h) || w == 640, "un segmento con largo 1 no lo cuelga"); }

    struct dc_doc d; dc_nuevo(&d); pon(&d, 0, "Hola mundo");
    int k = dc_img_nueva(&d, PNG, sizeof PNG, 0, 0);
    CK(k == 0 && d.nimg == 1 && d.img[0].ancho == 4500 && d.img[0].alto == 3000 && d.img[0].pw == 300 && d.img[0].fmt == DCIM_PNG && d.img[0].dat->ref == 1, "a 96 ppp: 300 px = 4500 twips");
    CK(dc_img_nueva(&d, (const uint8_t *)"nada", 4, 0, 0) < 0 && d.nimg == 1, "lo que no es una imagen no entra");
    struct dc_pos x = { 0, 5 }; struct dc_pos e = dc_inserta_img(&d, x, k, 0);
    CK(e.o == 8 && d.p[0].n == 13 && dc_img_en(&d.p[0], 5) == 1 && !dc_img_en(&d.p[0], 4) && dc_sig(&d.p[0], 5) == 8 && dc_ant(&d.p[0], 8) == 5, "en el texto: un caracter de 3 bytes");
    { char t[64]; struct dc_pos a = { 0, 0 }, b = dc_fin(&d); dc_texto(&d, a, b, t, sizeof t); CK(!strcmp(t, "Hola mundo"), "el texto, sin ella"); }
    { struct dc_pos a, b; CK(dc_busca(&d, (struct dc_pos){ 0, 0 }, "mundo", &a, &b) == 1 && a.o == 8, "la busqueda la salta"); }
    CK(dc_img_tam(&d, 0, 1000, 500) && d.img[0].ancho == 1000 && !dc_img_tam(&d, 0, 1000, 500), "otro tamano (1 si cambia)");
    CK(dc_img_tam(&d, 0, 1, 99999) && d.img[0].ancho == DC_IMG_MIN && d.img[0].alto == DC_MAXMED && !dc_img_tam(&d, 7, 100, 100), "con sus limites; una que no esta, nada");
    dc_img_tam(&d, 0, 1500, 1000);
    { struct dc_pos a = { 0, 0 }; dc_inserta(&d, a, "\356\204\200 falso \356\277\277", 13, 0);
      CK(!dc_img_en(&d.p[0], 0) && !memcmp(d.p[0].t, "\357\277\275 falso \357\277\275", 13) && dc_img_en(&d.p[0], 18) == 1, "lo de fuera no trae imagenes: U+FFFD (las de verdad siguen)"); }
    /* copiar: los mismos bytes */
    struct dc_doc c; CK(dc_copia(&c, &d) == 0 && c.nimg == 1 && c.img[0].dat == d.img[0].dat && d.img[0].dat->ref == 2, "copiar el documento comparte los bytes");
    dc_libera(&c); CK(d.img[0].dat->ref == 1, "y al liberarlo se suelta");
    /* pegar en otro documento */
    struct dc_doc o; dc_nuevo(&o); pon(&o, 0, "Otro ");
    CK(dc_inserta_doc(&o, dc_fin(&o), &d, 0) == 0 && o.nimg == 1 && dc_img_en(&o.p[0], 5 + 18) == 1 && o.img[0].dat == d.img[0].dat && o.img[0].ancho == 1500, "pegar: la imagen, en el otro (los mismos bytes)");
    { struct dc_doc t; dc_nuevo(&t); int kk = dc_img_nueva(&t, GIF, sizeof GIF, 0, 0); pon(&t, 0, "a"); dc_inserta_img(&t, dc_fin(&t), kk, 0); dc_parte(&t, dc_fin(&t));
      dc_inserta_img(&t, dc_fin(&t), kk, 0);
      CK(dc_inserta_doc(&o, dc_fin(&o), &t, 0) == 0 && o.nimg == 3 && dc_img_en(&o.p[o.np - 1], 0) == 3 && o.img[2].fmt == DCIM_GIF, "pegar dos parrafos con imagenes: cada una, la suya");
      dc_libera(&t); }
    /* quitar las que ya no estan */
    { struct dc_pos a = { 0, 0 }, b = { 0, 5 + 18 + 3 }; dc_borra(&o, a, b); }
    CK(o.nimg == 3, "borrar el caracter no la quita aun");
    dc_img_limpia(&o);
    CK(o.nimg == 2 && o.img[0].fmt == DCIM_GIF && dc_img_en(&o.p[0], dc_ant(&o.p[0], o.p[0].n)) == 1 && dc_img_en(&o.p[o.np - 1], 0) == 2, "dc_img_limpia: fuera, y las demas renumeradas en el orden en que salen");
    dc_libera(&o);
    /* SOMA-DOC 6 */
    char *s; uint32_t n = ser(&d, &s);
    CK(n && !memcmp(s, "SOMA-DOC 6\nI 1500 1000 33\n", 26), "SOMA-DOC 6: la imagen y sus bytes");
    struct dc_doc v; CK(carga(&v, s, n) == 0 && v.nimg == 1 && v.img[0].dat->n == sizeof PNG && !memcmp(v.img[0].dat->b, PNG, sizeof PNG) && v.img[0].ancho == 1500, "vuelve igual");
    { char *s2; uint32_t n2 = ser(&v, &s2); CK(n2 == n && !memcmp(s, s2, n), "y se vuelve a escribir igual"); free(s2); }
    dc_libera(&v);
    { char *r = malloc(n + 1); memcpy(r, s, n);
      char *p = strstr(r, "\nI "); p = strchr(p + 1, '\n') + 1; p[4] = '*'; CK(carga(&v, r, n) != 0, "base64 roto: no");
      memcpy(r, s, n); p = strstr(r, "1500 1000 33"); p[10] = '4'; CK(carga(&v, r, n) != 0, "otro largo: no");
      memcpy(r, s, n); p = strstr(r, "1500 1000"); p[0] = ' '; CK(carga(&v, r, n) != 0, "un ancho que no es un numero: no");
      free(r); }
    { const char *t = "SOMA-DOC 6\nI 100 100 4\nbmFkYQ==\nP 0 0 1 0\nx\n0 1\n"; CK(carga(&v, t, (uint32_t)strlen(t)) != 0, "bytes que no son una imagen: no"); }
    { const char *t = "SOMA-DOC 5\nP 0 0 4 0\n\356\204\205a\n0 4\n"; CK(carga(&v, t, (uint32_t)strlen(t)) == 0 && !v.nimg && !memcmp(v.p[0].t, "\357\277\275a", 4), "una imagen que no esta: U+FFFD"); dc_libera(&v); }
    free(s);
    { struct dc_doc t; dc_nuevo(&t); pon(&t, 0, "x"); n = ser(&t, &s); CK(!memcmp(s, "SOMA-DOC 3\n", 11), "sin imagenes, el de antes"); free(s); dc_libera(&t); }
    /* Markdown */
    { uint32_t cap = dc_serializa_tam(&d) * 3 + 64; char *m = malloc(cap);
      uint32_t l = dc_a_markdown(&d, m, cap); m[l] = 0; CK(strstr(m, "Hola [imagen]mundo") != 0, "Markdown para la IA: [imagen]");
      l = dc_a_markdown_img(&d, m, cap); m[l] = 0; CK(strstr(m, "Hola ![imagen](data:image/png;base64,iVBORw0KGgo") != 0, "Markdown de archivo: data:");
      struct dc_doc q; CK(dc_de_markdown(&q, m, l) == 0 && q.nimg == 1 && !memcmp(q.img[0].dat->b, PNG, sizeof PNG) && dc_img_en(&q.p[0], 18) == 1 && q.img[0].ancho == 4500, "y vuelve (a 96 ppp)");
      dc_libera(&q);
      const char *t = "a ![x](data:image/png;base64,no-es) b ![y](imagen.png) c";
      CK(dc_de_markdown(&q, t, (uint32_t)strlen(t)) == 0 && !q.nimg, "lo que no es una imagen en data:, como texto"); dc_libera(&q);
      free(m); }
    /* fuzz */
    n = ser(&d, &s); srand(445);
    for (int i = 0; i < 3000; i++) {
        char *r = malloc(n); memcpy(r, s, n);
        for (int j = 0, m = 1 + rand() % 6; j < m; j++) r[rand() % n] = "0123456789 \nIPA=+/x"[rand() % 19];
        uint32_t l = (i % 3) ? n : (uint32_t)(rand() % n);
        if (!carga(&v, r, l)) { CK(v.np >= 1, "fuzz"); for (uint32_t p = 0; p < v.np; p++) for (uint32_t q = 0; q < v.p[p].n; q++) { int im = dc_img_en(&v.p[p], q); if (im) CK((uint32_t)im <= v.nimg, "fuzz: solo imagenes que hay"); } dc_libera(&v); }
        free(r);
    }
    free(s);
    dc_libera(&d);
    printf("%s: %d comprobaciones, %d fallos\n", fails ? "FALLO" : "OK", checks, fails);
    return fails != 0;
}
