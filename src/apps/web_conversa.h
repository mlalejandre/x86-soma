/* SOMA_1035_CONVERSA: lo del panel "Preguntar a SOMA" que no depende del nucleo (se prueba en el anfitrion: tests/test_conversa_1035.c).
 *
 *   cv_limpia    la respuesta del modelo, sin las marcas de Markdown (llega a trozos: vale para un texto a medias)
 *   cv_renglones parte en renglones por palabras y recuerda lo partido: si el texto crece por el final solo parte lo nuevo
 *   cv_accion    en los modos asistido y autonomo: si el renglon ACCION ya esta entero no hace falta que el modelo siga escribiendo */
#ifndef SOMA_WEB_CONVERSA_H
#define SOMA_WEB_CONVERSA_H
#include <stdint.h>

#define CV_REN 420
struct cv_tab { uint16_t ini[CV_REN], len[CV_REN]; int n, ancho; uint32_t hecho; };   /* hecho: bytes ya partidos */
typedef int (*cv_mide)(const char *s, int n);

/* o: el texto limpio. Devuelve su largo. No corta un caracter UTF-8 */
static uint32_t cv_limpia(char *o, uint32_t cap, const char *s)
{
    uint32_t n = 0; int prin = 1;
    #define CV_P(c) do { if (n + 4 < cap) o[n++] = (char)(c); else goto lleno; } while (0)
    if (!cap) return 0;
    while (*s == '\n' || *s == ' ' || *s == '\r') s++;
    while (*s) {
        if (prin) {
            const char *q = s; int sang = 0; while (*q == ' ' || *q == '\t') { q++; sang++; }
            if (q[0] == '`' && q[1] == '`' && q[2] == '`') { while (*q && *q != '\n') q++; s = *q ? q + 1 : q; continue; }
            if (q[0] == '#') { const char *h = q; while (*h == '#') h++; if (*h == ' ' || !*h) { while (*h == ' ') h++; s = h; prin = 0; continue; } }
            if ((q[0] == '-' || q[0] == '*' || q[0] == '_') && q[1] == q[0] && q[2] == q[0]) { const char *h = q; while (*h == *q) h++; while (*h == ' ') h++; if (*h == '\n' || !*h) { s = *h ? h + 1 : h; continue; } }
            if ((q[0] == '-' || q[0] == '*' || q[0] == '+') && q[1] == ' ') {
                for (int k = 0; k < sang && k < 6; k++) CV_P(' ');
                CV_P(0xE2); CV_P(0x80); CV_P(0xA2); CV_P(' ');
                s = q + 2; while (*s == ' ') s++;
                prin = 0; continue;
            }
            prin = 0;
        }
        if (*s == '\r') { s++; continue; }
        if (s[0] == '*' && s[1] == '*') { s += 2; continue; }
        if (*s == '`') { s++; continue; }
        if (*s == '[') {                                           /* [texto](direccion): se queda el texto */
            const char *e = s + 1; while (*e && *e != ']' && *e != '\n' && e - s < 200) e++;
            if (e[0] == ']' && e[1] == '(') { const char *f = e + 2; while (*f && *f != ')' && *f != '\n' && *f != ' ') f++;
                if (*f == ')') { for (const char *k = s + 1; k < e; k++) if (*k != '*' && *k != '`') CV_P(*k); s = f + 1; continue; } }
        }
        if (*s == '\n') { if (n >= 2 && o[n - 1] == '\n' && o[n - 2] == '\n') { s++; prin = 1; continue; } prin = 1; }
        CV_P(*s); s++;
    }
    #undef CV_P
lleno:
    if (*s) {                                                      /* no cabe: sin medio caracter al final y con puntos suspensivos */
        while (n && ((unsigned char)o[n - 1] & 0xC0) == 0x80) n--;
        if (n && ((unsigned char)o[n - 1] & 0x80)) n--;
        if (n + 4 <= cap) { o[n++] = (char)0xE2; o[n++] = (char)0x80; o[n++] = (char)0xA6; }
    } else while (n && (o[n - 1] == '\n' || o[n - 1] == ' ')) n--;
    o[n] = 0; return n;
}
/* pone en o un texto nuevo y olvida solo los renglones que cambian: los anteriores al primer byte distinto se quedan */
static void cv_pon(struct cv_tab *t, char *o, uint32_t cap, const char *s)
{
    uint32_t c = 0; while (o[c] && o[c] == s[c]) c++;
    int n = t->n; while (n > 0 && (uint32_t)t->ini[n - 1] + t->len[n - 1] >= c) n--;
    /* el ultimo que queda se vuelve a partir: con lo que viene detras puede caberle otra palabra */
    if (n > 0) n--;
    t->hecho = n < t->n ? t->ini[n] : t->hecho; t->n = n; if (!n) t->hecho = 0;
    uint32_t i = 0; for (; s[i] && i + 1 < cap; i++) o[i] = s[i];
    while (i && s[i] && ((unsigned char)s[i] & 0xC0) == 0x80) i--;
    o[i] = 0;
}
static int cv_sig(const char *s, int i) { i++; while (((unsigned char)s[i] & 0xC0) == 0x80) i++; return i; }
/* devuelve cuantos renglones de ancho w tiene s */
static int cv_renglones(struct cv_tab *t, const char *s, int w, cv_mide mide)
{
    if (t->ancho != w) { t->ancho = w; t->n = 0; t->hecho = 0; }
    int p = (int)t->hecho;
    while (s[p] && t->n < CV_REN) {
        int e = p, ult = -1;
        if (s[p] != '\n') {
            for (;;) {                                             /* palabra a palabra: se mide el renglon una vez por palabra, no por letra */
                int f = e; while (s[f] == ' ') f++;
                while (s[f] && s[f] != ' ' && s[f] != '\n') f++;
                if (f == e) break;
                if (mide(s + p, f - p) > w) {
                    if (ult < 0) { int a = p; for (int k = cv_sig(s, p); k <= f; k = cv_sig(s, k)) { if (mide(s + p, k - p) > w) break; a = k; if (!s[k]) break; } e = a > p ? a : cv_sig(s, p); }
                    break;
                }
                e = ult = f;
                if (!s[e] || s[e] == '\n') break;
            }
        }
        t->ini[t->n] = (uint16_t)p; t->len[t->n] = (uint16_t)(e - p); t->n++;
        p = e; while (s[p] == ' ') p++;
        if (s[p] == '\n') p++;
        t->hecho = (uint32_t)p;
    }
    return t->n;
}
static int cv_min(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static const char *cv_tras(const char *s, const char *clave)       /* lo que va tras "clave:" al principio de un renglon; 0 si aun no esta */
{
    for (int prin = 1; *s; s++) {
        if (prin && *s != ' ' && *s != '*') {
            int k = 0; while (clave[k] && cv_min((unsigned char)s[k]) == clave[k]) k++;
            if (!clave[k]) { const char *q = s + k; while (*q == '*' || *q == ' ') q++; if (*q == ':') { q++; while (*q == ' ' || *q == '*') q++; return q; } }
            prin = 0;
        }
        if (*s == '\n') prin = 1;
    }
    return 0;
}
/* pienso: lo que dice que va a hacer, hasta donde ha llegado. 1 = la accion esta entera (FIN y PREGUNTA pueden seguir en mas renglones) */
static int cv_accion(const char *s, char *pienso, uint32_t cap)
{
    if (cap) { pienso[0] = 0; const char *q = cv_tras(s, "pienso"); uint32_t n = 0; for (; q && *q && *q != '\n' && n + 1 < cap; q++) pienso[n++] = *q;
        if (q && *q && *q != '\n') while (n && ((unsigned char)pienso[n - 1] & 0xC0) == 0x80) n--;
        pienso[n] = 0; }
    const char *a = cv_tras(s, "accion"); if (!a) return 0;
    static const char *const LARGA[] = { "fin", "pregunta" };
    for (int i = 0; i < 2; i++) { int k = 0; while (LARGA[i][k] && cv_min((unsigned char)a[k]) == LARGA[i][k]) k++; if (!LARGA[i][k]) return 0; }
    const char *q = a; while (*q && *q != '\n') q++;
    return *q == '\n' && q > a;
}
#endif
