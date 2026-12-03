/* SOMA_459_NOTAS: las notas al pie en el nucleo del procesador de textos: crear e insertar, el texto de la nota (con formato e
 * imagen), su numero por orden, borrar la llamada, limpiar (las que sobran fuera, las repetidas copiadas, en orden), copiar el
 * documento, pegar texto con notas (se copian), lo de fuera no trae notas, SOMA-DOC 8 (ida y vuelta y archivos mal formados),
 * Markdown ([^1] y "[^1]: texto"), texto plano y basura al cargar. Sin fugas (ASan).
 *   cc ... tests/test_doc_459.c src/apps/doc_core.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doc_core.h"

void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }

static int fails, checks;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static char *txt(const struct dc_doc *d, uint32_t p) { static char b[600]; uint32_t n = d->p[p].n < 590 ? d->p[p].n : 590; memcpy(b, d->p[p].t, n); b[n] = 0; return b; }
static struct dc_pos fin(const struct dc_doc *d) { return dc_fin(d); }
static int nota(struct dc_doc *d, struct dc_pos at, const char *texto)   /* una nota en at con ese texto: su numero */
{
    int k = dc_nota_nueva(d); if (k < 0) return -1;
    struct dc_pos z = { 0, 0 }; dc_inserta(d->nota[k], z, texto, (uint32_t)strlen(texto), 0);
    dc_inserta_nota(d, at, k, 0);
    return k;
}
static char *ser(const struct dc_doc *d, uint32_t *n) { uint32_t c = dc_serializa_tam(d) + 16; char *b = malloc(c); *n = dc_serializa(d, b, c); return b; }
static int mismo(const struct dc_doc *a, const struct dc_doc *b) { uint32_t n1, n2; char *x = ser(a, &n1), *y = ser(b, &n2); int r = n1 == n2 && !memcmp(x, y, n1); free(x); free(y); return r; }

int main(void)
{
    struct dc_doc d; dc_nuevo(&d);
    { struct dc_pos x = { 0, 0 }; dc_inserta(&d, x, "Primero y segundo.", 18, 0); }
    /* --- insertar: tras "Primero" y tras "segundo" --- */
    struct dc_pos a = { 0, 7 }; int k0 = nota(&d, a, "Nota del primero.");
    struct dc_pos b = { 0, 20 }; int k1 = nota(&d, b, "Nota del segundo.");
    CK(k0 == 0 && k1 == 1 && d.nnota == 2, "dos notas");
    CK(d.p[0].n == 24 && dc_nota_en(&d.p[0], 7) == 1 && dc_nota_en(&d.p[0], 20) == 2 && !dc_nota_en(&d.p[0], 8), "sus llamadas en el texto (3 bytes)");
    CK(!strcmp(txt(d.nota[0], 0), "Nota del primero."), "el texto de la nota");
    CK(dc_nota_orden(&d, 0) == 1 && dc_nota_orden(&d, 1) == 2 && dc_notas_hay(&d) == 2, "numeradas por orden");
    /* una antes de las dos: la numeracion cambia */
    struct dc_pos c = { 0, 0 }; int k2 = nota(&d, c, "La de antes.");
    CK(k2 == 2 && dc_nota_orden(&d, 2) == 1 && dc_nota_orden(&d, 0) == 2 && dc_nota_orden(&d, 1) == 3, "una nota delante: 1, y las demas corren");
    /* texto plano: [n] y las notas al final */
    { char o[400]; dc_a_texto(&d, o, sizeof o); CK(!strcmp(o, "[1]Primero[2] y segundo[3].\n\n[1] La de antes.\n[2] Nota del primero.\n[3] Nota del segundo.\n"), o); }
    { char o[400]; struct dc_pos x = { 0, 0 }, y = fin(&d); dc_texto(&d, x, y, o, sizeof o); CK(!strcmp(o, "Primero y segundo."), "dc_texto: sin las llamadas"); }
    /* --- limpiar: en el orden en que salen --- */
    dc_notas_limpia(&d);
    CK(d.nnota == 3 && !strcmp(txt(d.nota[0], 0), "La de antes.") && !strcmp(txt(d.nota[1], 0), "Nota del primero.") && dc_nota_en(&d.p[0], 0) == 1, "limpiar: por orden");
    /* --- borrar una llamada: su nota se va al limpiar --- */
    { struct dc_pos x = { 0, 0 }, y = { 0, 3 }; dc_borra(&d, x, y); }
    CK(dc_notas_hay(&d) == 2 && dc_nota_orden(&d, 1) == 1, "borrada la llamada: ya no cuenta");
    dc_notas_limpia(&d);
    CK(d.nnota == 2 && !strcmp(txt(d.nota[0], 0), "Nota del primero."), "y al limpiar, fuera");
    /* --- copiar el documento --- */
    struct dc_doc e; CK(dc_copia(&e, &d) == 0 && e.nnota == 2 && e.nota[0] != d.nota[0] && mismo(&d, &e), "copiar: con sus notas (otras)");
    dc_inserta(e.nota[0], fin(e.nota[0]), " Cambiada.", 10, 0);
    CK(!strcmp(txt(d.nota[0], 0), "Nota del primero."), "cambiar la copia no cambia la de verdad");
    dc_libera(&e);
    /* --- SOMA-DOC 8 --- */
    { uint32_t n; char *s = ser(&d, &n);
      CK(n > 11 && !memcmp(s, "SOMA-DOC 8\n", 11) && strstr(s, "\nN "), "SOMA-DOC 8 con sus N");
      struct dc_doc f; CK(dc_carga(&f, s, n) == 0 && f.nnota == 2 && !strcmp(txt(f.nota[1], 0), "Nota del segundo.") && mismo(&d, &f), "ida y vuelta");
      dc_libera(&f);
      /* mal: una llamada a una nota que no hay, una nota que sobra, una nota con notas */
      char *m = calloc(n + 64, 1);
      memcpy(m, s, n); char *z = strstr(m, "\nN "); int cuantos = 0; for (char *q = m; (q = strstr(q, "\nN ")); q++) cuantos++;
      CK(cuantos == 2, "dos N");
      /* quitar la ultima nota: la llamada queda sin nota */
      { char *u = strstr(z + 1, "\nN "); uint32_t l = (uint32_t)atoi(u + 3); char *fn = strchr(u + 3, '\n') + 1 + l + 1; uint32_t quita = (uint32_t)(fn - (u + 1));
        memmove(u + 1, fn, n - (uint32_t)(fn - m)); struct dc_doc g; int r = dc_carga(&g, m, n - quita);
        CK(r == 0 && g.nnota == 1 && dc_notas_hay(&g) == 1, "una llamada sin su nota: U+FFFD (como las imagenes)"); if (!r) dc_libera(&g); }
      memcpy(m, s, n);
      { char *pp = strstr(m, "\nP "); char *t = strchr(pp + 1, '\n') + 1; char *q = t; while (!((unsigned char)q[0] == 0xEF && (unsigned char)q[1] < 0xA0)) q++; q[0] = 'x'; q[1] = 'y'; q[2] = 'z';   /* una llamada menos */
        struct dc_doc g; int r = dc_carga(&g, m, n); CK(r != 0, "una nota sin llamada: mal"); if (!r) dc_libera(&g); }
      memcpy(m, s, n); m[9] = '8';
      { const char *zona = "SOMA-DOC 8\nP 0 0 1 0\na\n0 1\n"; struct dc_doc g; CK(dc_carga(&g, zona, (uint32_t)strlen(zona)) == 0, "un 8 sin notas: vale"); dc_libera(&g); }
      free(m); free(s); }
    /* --- pegar texto con notas: se copian --- */
    { struct dc_doc s2; dc_nuevo(&s2); struct dc_pos x = { 0, 0 }; dc_inserta(&s2, x, "Pegado.", 7, 0); nota(&s2, fin(&s2), "Nota pegada.");
      struct dc_pos f2; CK(dc_inserta_doc(&d, fin(&d), &s2, &f2) == 0 && d.nnota == 3 && dc_notas_hay(&d) == 3, "pegar: su nota, en el documento");
      CK(!strcmp(txt(d.nota[2], 0), "Nota pegada.") && d.nota[2] != s2.nota[0], "una copia");
      struct dc_doc cp; dc_copia(&cp, &d);
      CK(dc_inserta_doc(&d, fin(&d), &cp, &f2) == 0 && dc_notas_hay(&d) == 6 && d.nnota == 6, "pegar una copia del documento: cada llamada con su nota");
      dc_libera(&cp);
      dc_notas_limpia(&d); CK(d.nnota == 6, "limpias");
      dc_libera(&s2); }
    /* --- lo de fuera no trae notas --- */
    { const char *falsa = "x\357\200\200y"; struct dc_pos x = fin(&d); dc_inserta(&d, x, falsa, 5, 0); CK(!dc_nota_en(&d.p[d.np - 1], d.p[d.np - 1].n - 4), "U+F000 de fuera: U+FFFD"); }
    /* --- dos llamadas a la misma: al limpiar, dos notas --- */
    { struct dc_doc g; dc_nuevo(&g); int k = nota(&g, fin(&g), "Una."); dc_inserta_nota(&g, fin(&g), k, 0); CK(g.nnota == 1 && dc_notas_hay(&g) == 2, "la misma dos veces");
      dc_notas_limpia(&g); CK(g.nnota == 2 && g.nota[0] != g.nota[1] && !strcmp(txt(g.nota[1], 0), "Una."), "limpiar: la segunda, copiada"); dc_libera(&g); }
    /* --- una nota con formato e imagen --- */
    { static const uint8_t PNG[] = { 0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0,0,0,0x0D,0x49,0x48,0x44,0x52,0,0,0,2,0,0,0,2,8,2,0,0,0,0xFD,0xD4,0x9A,0x73,0,0,0,0x13,0x49,0x44,0x41,0x54,0x78,0x9C,0x63,0xF8,0xCF,0xC0,0xC0,0xC0,0,0x21,0xFE,0xFF,0x67,0,0,0x1F,0xEF,4,0xFC,4,0x21,0x2B,0xA4,0,0,0,0,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82 };
      struct dc_doc *z = d.nota[0]; struct dc_pos x0 = { 0, 0 }, x1 = { 0, 4 }; dc_formato(z, x0, x1, DCF_B, 1);
      int im = dc_img_nueva(z, PNG, sizeof PNG, 300, 300); dc_inserta_img(z, fin(z), im, 0);
      uint32_t n; char *s = ser(&d, &n); struct dc_doc f; CK(dc_carga(&f, s, n) == 0 && mismo(&d, &f) && f.nota[0]->nimg == 1 && (dc_atr_de(f.nota[0], f.nota[0]->p[0].f[0])->fl & DCF_B), "una nota con negrita e imagen: ida y vuelta");
      dc_libera(&f); free(s); }
    /* --- Markdown --- */
    { uint32_t c = dc_serializa_tam(&d) * 3 + 64; char *o = malloc(c); dc_a_markdown(&d, o, c);
      CK(strstr(o, "Primero[^1] y segundo[^2].") && strstr(o, "\n[^1]: **Nota** del primero.") && strstr(o, "[^6]: "), o);
      struct dc_doc m; CK(dc_de_markdown(&m, o, (uint32_t)strlen(o)) == 0 && m.nnota == 6 && dc_notas_hay(&m) == 6, "Markdown: ida y vuelta (las notas)");
      CK(!strcmp(txt(m.nota[1], 0), "Nota del segundo.") && (dc_atr_de(m.nota[0], m.nota[0]->p[0].f[0])->fl & DCF_B), "con su formato");
      int defs = 0; for (uint32_t i = 0; i < m.np; i++) if (m.p[i].n > 2 && m.p[i].t[0] == '[' && m.p[i].t[1] == '^') defs++;
      CK(!defs, "las definiciones no son parrafos");
      dc_libera(&m); free(o); }
    { const char *md = "Texto[^a] y otra[^nota-larga] y [^falta].\n\n[^a]: La *a*.\n[^nota-larga]: La larga.\n"; struct dc_doc m;
      CK(dc_de_markdown(&m, md, (uint32_t)strlen(md)) == 0 && m.np == 1 && m.nnota == 2 && strstr(txt(&m, 0), "[^falta]") && !strcmp(txt(m.nota[1], 0), "La larga."), "Markdown con ids y una que falta (texto)");
      dc_libera(&m); }
    /* --- basura al cargar (con notas) --- */
    { uint32_t n; char *s = ser(&d, &n); unsigned r = 459;
      for (int t = 0; t < 3000; t++) { char *m = malloc(n); memcpy(m, s, n); for (int q = 0; q < 1 + t % 5; q++) { r = r * 1103515245u + 12345u; m[(r >> 8) % n] = (char)(r >> 3); }
        struct dc_doc g; if (dc_carga(&g, m, n) == 0) { CK(dc_notas_hay(&g) == g.nnota, "cargado: cada nota, una llamada"); dc_libera(&g); } free(m); }
      for (uint32_t k = 0; k < n; k += 3) { struct dc_doc g; if (dc_carga(&g, s, k) == 0) dc_libera(&g); }
      free(s); }
    dc_libera(&d);
    printf("test_doc_459: %d comprobaciones, %d fallos\n", checks, fails);
    return fails ? 1 : 0;
}
