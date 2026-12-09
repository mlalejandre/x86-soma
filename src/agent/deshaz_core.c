/* SOMA_653_DESHAZ: ver deshaz_core.h (puro: se prueba en el anfitrion, tests/test_deshaz_653.c) */
#include "deshaz_core.h"
static void dz_cpy(char *d, uint32_t cap, const char *s) { uint32_t i = 0; while (s && s[i] && i + 1 < cap) { d[i] = s[i]; i++; } if (cap) d[i] = 0; }
static void dz_put(char *d, uint32_t cap, uint32_t *k, const char *s) { while (s && *s && *k + 1 < cap) d[(*k)++] = *s++; if (cap) d[*k < cap ? *k : cap - 1] = 0; }
static const char *dz_base(const char *r) { const char *b = r; for (const char *p = r; *p; p++) if (*p == '/' && p[1]) b = p + 1; return b; }
void dz_pon(struct dz_op *o, int tipo, const char *a, const char *b)
{
    o->tipo = tipo; dz_cpy(o->a, sizeof o->a, a); dz_cpy(o->b, sizeof o->b, b);
    if (!o->a[0] || !o->b[0]) o->tipo = DZ_NADA;
}
int dz_orden(const struct dz_op *o, char *orden, uint32_t ocap, char *frase, uint32_t fcap)
{
    uint32_t k = 0, f = 0;
    if (ocap) orden[0] = 0;
    if (fcap) frase[0] = 0;
    if (!o || o->tipo == DZ_NADA) return 0;
    if (o->tipo == DZ_MUEVE) {
        dz_put(orden, ocap, &k, "mv \""); dz_put(orden, ocap, &k, o->b); dz_put(orden, ocap, &k, "\" \""); dz_put(orden, ocap, &k, o->a); dz_put(orden, ocap, &k, "\"");
        dz_put(frase, fcap, &f, "vuelve "); dz_put(frase, fcap, &f, dz_base(o->b)); dz_put(frase, fcap, &f, " a "); dz_put(frase, fcap, &f, o->a);
        return 1;
    }
    if (o->tipo == DZ_PAPELERA) {
        dz_put(orden, ocap, &k, "papelera recupera "); dz_put(orden, ocap, &k, o->b);
        dz_put(frase, fcap, &f, "saca "); dz_put(frase, fcap, &f, dz_base(o->a)); dz_put(frase, fcap, &f, " de la Papelera");
        return 1;
    }
    return 0;
}
const char *dz_nombre_papelera(const char *msg)
{
    static const char P[] = "En la Papelera: ";
    uint32_t i = 0;
    if (!msg) return 0;
    while (P[i] && msg[i] == P[i]) i++;
    return P[i] || !msg[i] ? 0 : msg + i;
}
