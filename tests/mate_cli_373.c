/* SOMA_373_MATEMATICO: el motor por linea de ordenes (para las pruebas contra sympy). Una orden por linea; "#sesion" reinicia. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "mate.h"
void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }
/* con MATE_PILA=bytes cada calculo corre en un hilo con esa pila (como los hilos del kernel, 60 KiB) */
static struct mate_sesion *g_s; static struct mate_res *g_r; static const char *g_l;
static void *hilo(void *p) { (void)p; mate_evalua(g_s, g_l, g_r); return 0; }
static void evalua(struct mate_sesion *s, const char *l, struct mate_res *r)
{
    const char *pila = getenv("MATE_PILA");
    if (!pila) { mate_evalua(s, l, r); return; }
    pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setstacksize(&at, (size_t)atol(pila));
    pthread_t th; g_s = s; g_r = r; g_l = l;
    pthread_create(&th, &at, hilo, 0); pthread_join(th, 0);
}
int main(int argc, char **argv)
{
    static struct mate_sesion s; static struct mate_res r; char l[8192];
    int crudo = argc > 1 && !strcmp(argv[1], "-c");
    while (fgets(l, sizeof l, stdin)) {
        size_t n = strlen(l); while (n && (l[n - 1] == '\n' || l[n - 1] == '\r')) l[--n] = 0;
        if (!strcmp(l, "#sesion")) { mate_sesion_limpia(&s); continue; }
        if (!strcmp(l, "#grados")) { s.grados = 1; continue; }
        if (!strncmp(l, "#limite ", 8)) { mate_limite_ms = (uint32_t)atoi(l + 8); continue; }
        if (!strcmp(l, "#radianes")) { s.grados = 0; continue; }
        evalua(&s, l, &r);
        if (crudo) { char o[8192]; mate_formatea(&r, o, sizeof o); printf("%s\n", o); }
        else printf("%d\t%s\t%s\t%s\t%s\t%s\n", r.ok, r.ok ? r.txt : r.err, r.aprox, r.nota, r.tipo, r.es_num ? "num" : "-");
        fflush(stdout);
    }
    return 0;
}
