/* SOMA_1061_COMPARA: llevar un documento a ser como otro cambiando solo lo que cambia: que lo que queda es el otro (y, al rechazar, el de antes), que los
 * cambios son los que haria una persona, que el formato y los comentarios de lo que sigue igual no se tocan, tablas, y miles de parejas al azar. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doc_core.h"
void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }
static int bien, mal;
#define CK(c, t) do { if (c) bien++; else { mal++; printf("MAL (%d): %s\n", __LINE__, t); } } while (0)
static struct dc_pos P(uint32_t p, uint32_t o) { struct dc_pos x = { p, o }; return x; }
static char g_t[1 << 20];
static const char *txt(const struct dc_doc *d) { uint32_t k = 0; for (uint32_t i = 0; i < d->np; i++) { if (i) g_t[k++] = '|'; memcpy(g_t + k, d->p[i].t, d->p[i].n); k += d->p[i].n; } g_t[k] = 0; return g_t; }
static const char *mar(const struct dc_doc *d)
{
    uint32_t k = 0; int e = 0;
    for (uint32_t i = 0; i < d->np; i++) { const struct dc_par *p = &d->p[i];
        for (uint32_t o = 0; o <= p->n; o++) { int c = 0; if (o < p->n) { const struct dc_atr *x = dc_atr_de(d, p->f[o]); c = (x->ins ? 1 : 0) | (x->del ? 2 : 0); }
            if (c != e) { const char *N[4] = { "", "+", "-", "*" }; if (e) g_t[k++] = N[e][0]; if (c) g_t[k++] = N[c][0]; e = c; } if (o < p->n) g_t[k++] = p->t[o]; }
        if (i + 1 < d->np) { g_t[k++] = '|'; if (p->mins) g_t[k++] = '+'; if (p->mdel) g_t[k++] = '-'; } }
    g_t[k] = 0; return g_t;
}
static void de(struct dc_doc *d, const char *s) { dc_de_texto(d, s, (uint32_t)strlen(s)); }
static void todo(struct dc_doc *d, int acepta) { dc_cam_resuelve(d, P(0, 0), dc_fin(d), acepta); }
static char *cop(const char *s) { return strcpy(malloc(strlen(s) + 1), s); }
static void prueba(const char *a, const char *b, const char *espera)
{
    struct dc_doc d, x, z; de(&d, a); de(&x, b); char *ta = cop(txt(&d)), *tb = cop(txt(&x));
    dc_copia(&z, &d); CK(!dc_compara(&z, P(0, 0), dc_fin(&z), &x, 0) && !strcmp(txt(&z), tb), txt(&z)); dc_libera(&z);
    d.rastreo = (uint16_t)(dc_rev_nueva(&d, "IA", "f") + 1); CK(!dc_compara(&d, P(0, 0), dc_fin(&d), &x, 0), "compara");
    if (espera) CK(!strcmp(mar(&d), espera), mar(&d));
    dc_copia(&z, &d); todo(&z, 1); if (strcmp(txt(&z), tb)) { CK(0, "al aceptar no queda el otro"); printf("  de  %s\n  a   %s\n  da  %s\n", ta, tb, txt(&z)); } else bien++;
    dc_libera(&z); todo(&d, 0); if (strcmp(txt(&d), ta)) { CK(0, "al rechazar no queda el de antes"); printf("  era %s\n  da  %s\n", ta, txt(&d)); } else bien++;
    dc_libera(&d); dc_libera(&x); free(ta); free(tb);
}
int main(void)
{
    prueba("Hola a todos, ke tal estais.", "Hola a todos, \302\277qu\303\251 tal est\303\241is?", "Hola a todos, -ke-+\302\277qu\303\251+ tal -estais.-+est\303\241is?+");
    prueba("La casa es roja y grande.", "La casa es roja y grande.", "La casa es roja y grande.");
    prueba("El informe tiene tres partes.\nLa primera es corta.\nLa segunda es larga.", "El informe tiene tres partes.\nLa segunda es muy larga.", "El informe tiene tres partes.|-La primera es corta.-|-La segunda es +muy +larga.");
    prueba("uno dos tres\ncuatro cinco seis", "uno dos tres\nnuevo del todo aqu\303\255\ncuatro cinco seis", "uno dos tres|++nuevo del todo aqu\303\255+|cuatro cinco seis");
    prueba("abc", "xyz", "-abc-+xyz+"); prueba("", "texto nuevo\ny otro", 0); prueba("texto\nviejo", "", 0); prueba("a\nb\nc", "c\nb\na", 0); prueba("a\n\n\nb", "\na\nb\n\nc", 0);
    prueba("p1 uno dos\np2 tres cuatro\np3 cinco seis", "p0 cero nada\np1 uno dos", 0); prueba("la misma frase con una palabra, y otra", "la misma frase con dos palabras y otra m\303\241s", 0);
    struct dc_doc d, x; de(&d, "El texto en negrita con vinculo sigue igual aqui"); dc_formato(&d, P(0, 12), P(0, 19), DCF_B, 1);   /* lo que no cambia conserva lo suyo */
    dc_pon(&d, P(0, 24), P(0, 31), DCC_ENL, dc_url_id("https://a.es", 12)); int k = dc_com_nuevo(&d, "ojo", 3, "", ""); dc_com_pon(&d, P(0, 32), P(0, 37), k);
    de(&x, "El texto en negrita con vinculo sigue m\303\241s igual aqu\303\255"); CK(!dc_compara(&d, P(0, 0), dc_fin(&d), &x, 1) && !strcmp(txt(&d), txt(&x) ? "El texto en negrita con vinculo sigue m\303\241s igual aqu\303\255" : ""), txt(&d));
    CK(dc_tiene(&d, P(0, 12), P(0, 19), DCF_B) && dc_atr_de(&d, d.p[0].f[26])->enl && dc_com_en(&d, P(0, 34)) == 1, "la negrita, el vinculo y el comentario siguen"); CK(!dc_atr_de(&d, d.p[0].f[39])->com, "lo nuevo no entra en el comentario"); dc_libera(&d); dc_libera(&x);
    de(&d, "antes Una frase mala despues"); de(&x, "Una frase buena"); CK(!dc_compara(&d, P(0, 6), P(0, 20), &x, 1) && !strcmp(txt(&d), "antes Una frase buena despues"), txt(&d)); dc_libera(&d); dc_libera(&x);   /* un trozo */
    de(&d, "a\nT\nb"); de(&x, "a\nT\nb"); int t1 = dc_tabla_nueva(&d, 2, 2, 2, 6000), t2 = dc_tabla_nueva(&x, 2, 2, 2, 6000); const char *C1[4] = { "nombre", "precio", "pan", "1,20" }, *C2[4] = { "nombre", "precio", "pan", "1,35" };
    for (uint32_t i = 0; i < 4; i++) { dc_inserta(&d, P((uint32_t)t1 + i, 0), C1[i], (uint32_t)strlen(C1[i]), 0); dc_inserta(&x, P((uint32_t)t2 + i, 0), C2[i], (uint32_t)strlen(C2[i]), 0); }
    d.rastreo = (uint16_t)(dc_rev_nueva(&d, "", "f") + 1); CK(!dc_compara(&d, P(0, 0), dc_fin(&d), &x, 0) && dc_tablas_ok(&d) && !strcmp(mar(&d), "a|T|nombre|precio|pan|-1,20-+1,35+|b"), mar(&d)); dc_libera(&d); dc_libera(&x);
    de(&d, "Una foto X aqui.\n\nOtro parrafo"); static const uint8_t PNG[] = { 0x89, 'P', 'N', 'G', 13, 10, 26, 10, 0, 0, 0, 13, 'I', 'H', 'D', 'R', 0, 0, 0, 9, 0, 0, 0, 9, 8, 2, 0, 0, 0, 0, 0, 0, 0 };   /* la IA no quita la imagen ni los parrafos vacios */
    dc_borra(&d, P(0, 9), P(0, 10)); int im = dc_img_nueva(&d, PNG, sizeof PNG, 600, 600); CK(im >= 0, "imagen"); dc_inserta_img(&d, P(0, 9), im, 0); de(&x, "Una foto muy bonita aqu\303\255.\nOtro p\303\241rrafo");
    CK(!dc_compara(&d, P(0, 0), dc_fin(&d), &x, 1) && d.np == 3 && dc_img_en(&d.p[0], 9) + dc_img_en(&d.p[0], 20) + dc_img_en(&d.p[0], 21) == 1 && strstr(d.p[0].t, "muy bonita") && !strcmp(d.p[2].t, "Otro p\303\241rrafo"), txt(&d)); dc_libera(&d); dc_libera(&x);
    srand(1061); static const char *PAL[] = { "casa", "perro", "el", "la", "de", "\303\241rbol", "corre", "azul", "tres", "y", "ma\303\261ana", "," };
    for (int q = 0; q < 3000; q++) {                                    /* una version y otra con retoques al azar */
        char a[4000] = "", b[4000] = ""; int np = 1 + rand() % 7;
        for (int i = 0; i < np; i++) { char l[600] = ""; int w = rand() % 12; for (int j = 0; j < w; j++) { if (j) strcat(l, rand() % 15 ? " " : "  "); strcat(l, PAL[rand() % 12]); }
            int quita = rand() % 6 == 0; if (!quita) { if (*a || i) strcat(a, "\n"); strcat(a, l); }
            if (rand() % 6 == 0) continue; if (*b || i) strcat(b, "\n");
            for (char *z = strtok(l, " "); z; z = strtok(0, " ")) { if (rand() % 8 == 0) continue; if (*b && b[strlen(b) - 1] != '\n') strcat(b, " "); strcat(b, rand() % 9 ? z : PAL[rand() % 12]); } }
        prueba(a, b, 0);
    }
    { static char a[400000], b[400000]; char *pa = a, *pb = b; for (int i = 0; i < 6000; i++) { pa += snprintf(pa, 60, "parrafo %d con algo de texto\n", i); if (i % 97) pb += snprintf(pb, 60, "parrafo %d con algo de %s\n", i, i % 53 ? "texto" : "cambio"); if (i % 211 == 0) pb += snprintf(pb, 60, "uno metido %d\n", i); } prueba(a, b, 0); }   /* largo: por tramos */
    printf("test_compara_1061: %d bien, %d mal\n", bien, mal); return mal != 0;
}
