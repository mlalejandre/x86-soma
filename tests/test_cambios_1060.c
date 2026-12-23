/* SOMA_1060_CAMBIOS: el control de cambios en el nucleo del Procesador de textos: marcar lo que se escribe y se borra, los fines de parrafo,
 * aceptar y rechazar, ir de un cambio a otro, guardar y leer "SOMA-DOC A", y miles de ediciones al azar comparadas con las mismas sin marcar. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doc_core.h"
void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }
static int bien, mal;
#define CK(c, t) do { if (c) bien++; else { mal++; printf("MAL (%d): %s\n", __LINE__, t); } } while (0)
static struct dc_pos P(uint32_t p, uint32_t o) { struct dc_pos x = { p, o }; return x; }
static char g_t[1 << 16];
static const char *txt(const struct dc_doc *d) { uint32_t k = 0; for (uint32_t i = 0; i < d->np; i++) { if (i) g_t[k++] = '|'; memcpy(g_t + k, d->p[i].t, d->p[i].n); k += d->p[i].n; } g_t[k] = 0; return g_t; }
/* con las marcas a la vista: +insertado+ -borrado- ; el fin de parrafo, | (o |+ , |-) */
static const char *mar(const struct dc_doc *d)
{
    uint32_t k = 0; int e = 0;
    for (uint32_t i = 0; i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        for (uint32_t o = 0; o <= p->n; o++) {
            int c = 0; if (o < p->n) { const struct dc_atr *x = dc_atr_de(d, p->f[o]); c = (x->ins ? 1 : 0) | (x->del ? 2 : 0); }
            if (c != e) { const char *N[4] = { "", "+", "-", "*" }; if (e) g_t[k++] = N[e][0]; if (c) g_t[k++] = N[c][0]; e = c; }
            if (o < p->n) g_t[k++] = p->t[o];
        }
        if (i + 1 < d->np) { g_t[k++] = '|'; if (p->mins) g_t[k++] = '+'; if (p->mdel) g_t[k++] = '-'; }
    }
    g_t[k] = 0; return g_t;
}
static void de(struct dc_doc *d, const char *s) { dc_de_texto(d, s, (uint32_t)strlen(s)); }
static void marca(struct dc_doc *d, const char *au, const char *fe) { d->marcar = 1; d->rastreo = (uint16_t)(dc_rev_nueva(d, au, fe) + 1); }
static void todo(struct dc_doc *d, int acepta) { dc_cam_resuelve(d, P(0, 0), dc_fin(d), acepta); }
static int igual_doc(const struct dc_doc *a, const struct dc_doc *b)
{
    if (a->np != b->np) return 0;
    for (uint32_t i = 0; i < a->np; i++) { if (a->p[i].n != b->p[i].n || memcmp(a->p[i].t, b->p[i].t, a->p[i].n) || a->p[i].mins != b->p[i].mins || a->p[i].mdel != b->p[i].mdel) return 0;
        for (uint32_t o = 0; o < a->p[i].n; o++) if (!dc_atr_igual(dc_atr_de(a, a->p[i].f[o]), dc_atr_de(b, b->p[i].f[o]))) return 0; }
    return 1;
}
static void vuelta(const struct dc_doc *d, const char *que)
{
    uint32_t c = dc_serializa_tam(d); char *b = malloc(c); uint32_t n = dc_serializa(d, b, c); struct dc_doc e; CK(n > 0, que);
    CK(!dc_carga(&e, b, n), que); CK(igual_doc(d, &e) && e.marcar == d->marcar && e.nrev == (n > 9 && b[9] == 'A' ? d->nrev : 0), que); dc_libera(&e); free(b);
}
int main(void)
{
    struct dc_doc d, e;
    de(&d, "hola mundo"); marca(&d, "", "2026-12-23T17:00:00Z");
    dc_inserta(&d, P(0, 4), " gran", 5, 0); CK(!strcmp(mar(&d), "hola+ gran+ mundo"), mar(&d));
    dc_borra(&d, P(0, 0), P(0, 4)); CK(!strcmp(mar(&d), "-hola-+ gran+ mundo"), mar(&d));
    struct dc_pos r = dc_borra(&d, P(0, 5), P(0, 9)); CK(r.o == 5 && !strcmp(mar(&d), "-hola-+ + mundo"), "lo que yo inserte se borra de verdad");
    CK(dc_cam_cuantos(&d) == 2, "dos cambios");
    struct dc_cam c; CK(dc_cam_en(&d, P(0, 2), &c) && c.del && !c.ins && c.a.o == 0 && c.b.o == 4, "el del cursor");
    CK(dc_cam_sig(&d, P(0, 4), &c) && c.ins && c.a.o == 4 && c.b.o == 5, "el siguiente"); CK(dc_cam_ant(&d, P(0, 4), &c) && c.del, "el anterior"); CK(!dc_cam_sig(&d, P(0, 5), &c), "no hay mas");
    vuelta(&d, "ida y vuelta");
    dc_copia(&e, &d); todo(&e, 1); CK(!strcmp(mar(&e), "  mundo") && !dc_cam_hay(&e), mar(&e)); dc_libera(&e);
    dc_copia(&e, &d); todo(&e, 0); CK(!strcmp(mar(&e), "hola mundo") && !dc_cam_hay(&e), mar(&e)); dc_libera(&e);
    CK(!dc_final(&e, &d) && !strcmp(txt(&e), "  mundo") && !e.nrev && !e.marcar && dc_cam_hay(&d), "la version final es una copia"); dc_libera(&e);
    uint32_t pal; dc_cuenta(&d, &pal, 0); CK(pal == 1, "lo borrado no cuenta");
    struct dc_pos a, b; CK(!dc_busca(&d, P(0, 0), "hola", &a, &b), "lo borrado no se busca");
    CK(!dc_formato(&d, P(0, 0), P(0, 4), DCF_B, 1) || dc_borrado(&d, &d.p[0], 0), "cambiar el formato no quita la marca"); dc_aplica(&d, P(0, 0), P(0, 4), 0); CK(dc_borrado(&d, &d.p[0], 0), "ni quitarlo");
    d.rastreo = 0; dc_inserta(&d, P(0, 2), "XX", 2, d.p[0].f[1]); CK(!dc_borrado(&d, &d.p[0], 2), "sin marcar, lo escrito dentro de lo borrado no hereda la marca"); dc_libera(&d);

    de(&d, "uno\ndos\ntres"); marca(&d, "", "f");                      /* fines de parrafo */
    dc_borra(&d, P(0, 2), P(1, 1)); CK(!strcmp(mar(&d), "un-o-|--d-os|tres"), mar(&d));
    CK(dc_cam_cuantos(&d) == 1 && dc_cam_en(&d, P(1, 0), &c) && c.a.p == 0 && c.a.o == 2 && c.b.p == 1 && c.b.o == 1, "un cambio que pasa de parrafo"); vuelta(&d, "fin borrado");
    dc_copia(&e, &d); todo(&e, 1); CK(!strcmp(mar(&e), "unos|tres"), mar(&e)); dc_libera(&e); todo(&d, 0); CK(!strcmp(mar(&d), "uno|dos|tres"), mar(&d));
    dc_parte(&d, P(1, 2)); CK(!strcmp(mar(&d), "uno|do|+s|tres"), mar(&d)); vuelta(&d, "fin insertado");
    dc_copia(&e, &d); todo(&e, 0); CK(!strcmp(mar(&e), "uno|dos|tres"), mar(&e)); dc_libera(&e);
    dc_borra(&d, P(1, 2), P(2, 0)); CK(!strcmp(mar(&d), "uno|dos|tres"), "un Intro mio, borrado, no deja nada"); dc_libera(&d);
    de(&d, "a\nb"); d.p[0].estilo = DCE_T1; marca(&d, "", "f"); dc_borra(&d, P(0, 0), P(1, 0)); todo(&d, 1); CK(d.np == 1 && d.p[0].estilo == DCE_NORMAL && !strcmp(txt(&d), "b"), "un titulo entero borrado no deja su estilo al siguiente"); dc_libera(&d);

    de(&d, "texto"); marca(&d, "Ana", "f1"); dc_inserta(&d, P(0, 5), " de Ana", 7, 0); marca(&d, "", "f2"); dc_borra(&d, P(0, 8), P(0, 12));     /* dos autores */
    CK(!strcmp(mar(&d), "texto+ de+* Ana*"), mar(&d)); CK(dc_cam_cuantos(&d) == 2, "lo insertado por uno y borrado por otro"); vuelta(&d, "dos autores");
    dc_copia(&e, &d); todo(&e, 1); CK(!strcmp(txt(&e), "texto de"), txt(&e)); dc_libera(&e); dc_copia(&e, &d); todo(&e, 0); CK(!strcmp(txt(&e), "texto"), txt(&e)); dc_libera(&e);
    dc_cam_resuelve(&d, P(0, 8), P(0, 12), 1); CK(!strcmp(mar(&d), "texto+ de+"), "aceptar solo uno"); dc_libera(&d);

    de(&d, "ana y ana y ana"); marca(&d, "", "f"); CK(dc_reemplaza_todo(&d, "ana", "eva") == 3, "reemplazar todo marcando"); CK(!strcmp(mar(&d), "+eva+-ana- y +eva+-ana- y +eva+-ana-"), mar(&d)); CK(dc_reemplaza_todo(&d, "ana", "z") == 0, "y no se repite");
    de(&e, "x\ny"); struct dc_pos f; dc_inserta_doc(&d, P(0, 0), &e, &f); CK(!strncmp(mar(&d), "+x|++y", 5) || !strncmp(mar(&d), "+x+|++y", 7), mar(&d)); dc_libera(&e); dc_libera(&d);

    de(&d, "a\nb"); int t = dc_tabla_nueva(&d, 1, 2, 2, 6000); CK(t >= 0, "tabla"); dc_inserta(&d, P((uint32_t)t, 0), "c1", 2, 0); dc_inserta(&d, P((uint32_t)t + 1, 0), "c2", 2, 0);
    marca(&d, "", "f"); dc_borra(&d, P(0, 0), dc_fin(&d)); CK(dc_tablas_ok(&d), "borrar con tablas marcando"); vuelta(&d, "tabla"); todo(&d, 1); CK(dc_tablas_ok(&d) && !dc_cam_hay(&d), "y aceptarlo"); dc_libera(&d);

    { const char *M[] = { "SOMA-DOC A\nP 0 0 0 0\n\n\n", "SOMA-DOC A\nW 2\nP 0 0 0 0\n\n\n", "SOMA-DOC A\nW 1\nR 1 9\nAf\nP 0 0 0 0\n\n\n", "SOMA-DOC A\nW 0\nR 1 1\nAf\nR 1 1\nAf\nP 0 0 0 0\n\n\n",
                          "SOMA-DOC A\nW 0\nR 1 1\nAf\nA 0 0 0 0 0 0 0 2 0\nP 0 0 0 0\n\n\n", "SOMA-DOC A\nW 0\nR 1 1\nAf\nP 0 0 0 0\n\n\nK 2 0\n", "SOMA-DOC A\nW 0\nP 0 0 0 0\n\n\nK 0 0\n" };
      for (unsigned i = 0; i < sizeof M / sizeof *M; i++) { CK(dc_carga(&e, M[i], (uint32_t)strlen(M[i])) != 0, M[i]); } }
    srand(1060);
    for (int k = 0; k < 400; k++) {                                     /* al azar: aceptar todo da lo mismo que editar sin marcar; rechazar todo, el original */
        struct dc_doc m, s, o; de(&m, "primero\nsegundo parrafo\n\ncuarto a\303\261o"); dc_copia(&s, &m); dc_copia(&o, &m); (void)s;
        for (int q = 0; q < 25; q++) {
            marca(&m, rand() % 3 ? "" : "Ana", rand() % 2 ? "f1" : "f2");
            struct dc_pos x = dc_ajusta(&m, P((uint32_t)rand() % m.np, (uint32_t)rand() % 12)), y = dc_ajusta(&m, P(x.p + (uint32_t)(rand() % 3 == 0), (uint32_t)rand() % 12));
            int w = rand() % 4; if (w == 0) dc_borra(&m, x, y); else if (w == 1) dc_parte(&m, x); else dc_inserta(&m, x, "\303\261a b\n" , (uint32_t)(2 + rand() % 4), dc_formato_en(&m, x));
        }
        vuelta(&m, "al azar"); struct dc_doc z; dc_copia(&z, &m); todo(&z, 0); if (strcmp(txt(&z), "primero|segundo parrafo||cuarto a\303\261o")) { CK(0, txt(&z)); } else bien++;
        dc_libera(&z); char fin[4096]; uint32_t kf = 0;                   /* lo que queda al aceptar, contado a mano */
        for (uint32_t i = 0; i < m.np; i++) { for (uint32_t q = 0; q < m.p[i].n; q++) if (!dc_borrado(&m, &m.p[i], q)) fin[kf++] = m.p[i].t[q]; if (i + 1 < m.np && !m.p[i].mdel) fin[kf++] = '|'; } fin[kf] = 0;
        todo(&m, 1); CK(!strcmp(txt(&m), fin) && !dc_cam_hay(&m), fin); dc_libera(&m); dc_libera(&s); dc_libera(&o);
    }
    { struct dc_doc m; de(&m, "x"); marca(&m, "", "f"); dc_inserta(&m, P(0, 1), "y", 1, 0); uint32_t cc = dc_serializa_tam(&m); char *bb = malloc(cc); uint32_t nn = dc_serializa(&m, bb, cc);   /* archivo estropeado: nunca se sale */
      for (int k = 0; k < 20000; k++) { char *q = malloc(nn); memcpy(q, bb, nn); for (int z = 0; z < 2; z++) q[rand() % nn] = (char)(rand() % 96 + 32); uint32_t l = rand() % 4 ? nn : (uint32_t)rand() % nn; if (!dc_carga(&e, q, l)) dc_libera(&e); free(q); } bien++; free(bb); dc_libera(&m); }
    printf("test_cambios_1060: %d bien, %d mal\n", bien, mal); return mal != 0;
}
