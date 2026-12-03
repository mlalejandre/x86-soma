/* SOMA_368_DOCUMENTOS: la orden `textos` (procesador de textos; `documento` es el maquetador con IA). Se incluye desde shell.c. La logica esta en src/apps/doc.c.
 * `textos ventana [archivo]` abre la ventana (con ese archivo). Las demas ordenes, con el turno de la GUI: los documentos los
 * toca tambien la ventana. */
#include "doc.h"
#include "doc_gui.h"                                                   /* SOMA_456_INDICE */
#include "gui.h"
#include "doc_core.h"                                                  /* SOMA_454_ORTOGRAFIA */
#include "ortografia_sis.h"

/* SOMA_454_ORTOGRAFIA: `textos ortografia` (las faltas del documento de ahora, con la primera sugerencia), `textos ortografia
 * PALABRA...` (bien o mal, y las sugerencias), `textos ortografia anadir|quitar PALABRA` (el diccionario personal) y
 * `textos ortografia personal` (lo que tiene). */
static int soma_termina_ci(const char *s, const char *f)              /* SOMA_457_MAQUETA */
{
    uint32_t a = 0, b = 0; while (s[a]) a++; while (f[b]) b++;
    if (b > a) return 0;
    for (uint32_t i = 0; i < b; i++) { char c = s[a - b + i]; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if (c != f[i]) return 0; }
    return 1;
}
static int ort_igual(const char *a, uint32_t n, const char *b) { uint32_t i = 0; while (i < n && b[i] && a[i] == b[i]) i++; return i == n && !b[i]; }
static void ort_pon_n(char *o, uint32_t max, uint32_t *p, const char *w, uint32_t n) { for (uint32_t i = 0; i < n; i++) soma_str_putc(o, max, p, w[i]); }
static int ort_raro(const char *t, uint32_t n, uint32_t a, uint32_t b)       /* lleva cifras, @, /, \ o un punto entre letras (correo, enlace, ruta) */
{
    while (a > 0 && t[a - 1] != ' ' && t[a - 1] != '\t') a--;
    while (b < n && t[b] != ' ' && t[b] != '\t') b++;
    for (uint32_t i = a; i < b; i++) {
        char c = t[i];
        if (c == '@' || c == '/' || c == '\\' || c == '_' || (c >= '0' && c <= '9')) return 1;
        if (c == '.' && i + 1 < b && ((uint8_t)t[i + 1] >= 0x80 || ((t[i + 1] | 32) >= 'a' && (t[i + 1] | 32) <= 'z'))) return 1;   /* www.algo.com */
    }
    return 0;
}
static int cmd_textos_ortografia(const char *a, char *o, uint32_t max)
{
    uint32_t p = 0;
    struct or_dic *d = ort_sistema();
    if (!d) { soma_str_put(o, max, &p, "No hay diccionario de espa\303\261ol."); return 1; }
    while (*a == ' ') ++a;
    const char *w = a; uint32_t n = 0; while (w[n] && w[n] != ' ') n++;
    if (n && (ort_igual(w, n, "anadir") || ort_igual(w, n, "a\303\261adir") || ort_igual(w, n, "quitar"))) {
        int quita = w[0] == 'q'; const char *x = w + n; while (*x == ' ') ++x; uint32_t k = 0; while (x[k] && x[k] != ' ') k++;
        if (!k) { soma_str_put(o, max, &p, "Uso: textos ortografia anadir|quitar PALABRA"); return 1; }
        int ok = quita ? ort_quita_personal(x, k) : ort_anade_personal(x, k);
        soma_str_put(o, max, &p, ok ? (quita ? "Quitada del diccionario personal: " : "A\303\261adida al diccionario personal: ") : (quita ? "No estaba en el diccionario personal: " : "No se pudo a\303\261adir: "));
        ort_pon_n(o, max, &p, x, k); return 1;
    }
    if (n && ort_igual(w, n, "personal")) {
        uint32_t cap = 16384; char *b = (char *)kmalloc(cap); if (!b) return 1;
        uint32_t k = or_personales(d, b, cap);
        soma_str_put(o, max, &p, k ? "Diccionario personal (" ORT_PERSONAL "):\n" : "El diccionario personal est\303\241 vac\303\255o.");
        ort_pon_n(o, max, &p, b, k); kfree(b); return 1;
    }
    char sg[6][OR_SUGW];
    if (n) {                                                            /* las palabras dadas */
        for (const char *x = a; *x;) {
            while (*x == ' ') ++x;
            uint32_t k = 0;
            while (x[k] && x[k] != ' ') k++;
            if (!k) break;
            if (p) soma_str_putc(o, max, &p, '\n');
            ort_pon_n(o, max, &p, x, k);
            if (or_bien(d, x, k)) soma_str_put(o, max, &p, ": bien");
            else {
                int ns = or_sugiere(d, x, k, sg, 6);
                soma_str_put(o, max, &p, ns ? ": mal. Quiz\303\241s: " : ": mal (sin sugerencias)");
                for (int i = 0; i < ns; i++) { if (i) soma_str_put(o, max, &p, ", "); soma_str_put(o, max, &p, sg[i]); }
            }
            x += k;
        }
        return 1;
    }
    int tk = gui_turn_begin();                                           /* el documento de ahora */
    struct dc_doc *doc = doc_doc(doc_actual());
    if (!doc) { gui_turn_end(tk); soma_str_put(o, max, &p, "No hay ning\303\272n documento abierto (textos ventana)."); return 1; }
    uint32_t nf = 0, listadas = 0;
    for (uint32_t pi = 0; pi < doc->np; pi++) {
        const struct dc_par *q = &doc->p[pi];
        for (uint32_t i = 0; i < q->n;) {
            uint32_t j = i, c = or_utf8(q->t, q->n, &j);
            if (!or_es_letra(c)) { i = j; continue; }
            uint32_t ini = i; i = j;
            while (i < q->n) { uint32_t k = i, c2 = or_utf8(q->t, q->n, &k); if (!or_es_letra(c2)) break; i = k; }
            if (ort_raro(q->t, q->n, ini, i) || or_bien(d, q->t + ini, i - ini)) continue;
            nf++;
            if (listadas < 30) {
                listadas++; soma_str_put(o, max, &p, "\n  p\303\241rrafo "); soma_str_put_dec(o, max, &p, pi + 1); soma_str_put(o, max, &p, ": ");
                ort_pon_n(o, max, &p, q->t + ini, i - ini);
                int ns = or_sugiere(d, q->t + ini, i - ini, sg, 3);
                if (ns) { soma_str_put(o, max, &p, " -> "); for (int s2 = 0; s2 < ns; s2++) { if (s2) soma_str_put(o, max, &p, ", "); soma_str_put(o, max, &p, sg[s2]); } }
            }
        }
    }
    gui_turn_end(tk);
    char cab[96]; uint32_t cp = 0;
    if (!nf) soma_str_put(cab, sizeof cab, &cp, "No hay faltas de ortograf\303\255a.");
    else { soma_str_put_dec(cab, sizeof cab, &cp, nf); soma_str_put(cab, sizeof cab, &cp, nf == 1 ? " falta de ortograf\303\255a:" : " faltas de ortograf\303\255a:"); }
    /* la cabecera delante de la lista */
    if (max <= cp + 8) return 1;
    uint32_t lc = cp, lo = p < max ? p : max - 1;
    if (lo + lc >= max) lo = max - 1 - lc;
    for (uint32_t i = lo; i-- > 0;) o[i + lc] = o[i];
    for (uint32_t i = 0; i < lc; i++) o[i] = cab[i];
    o[lo + lc] = 0;
    if (nf > listadas) { uint32_t q2 = lo + lc; soma_str_put(o, max, &q2, "\n  ..."); }
    return 1;
}

static int cmd_textos(const char *args, char *out_buf, uint32_t max_out)
{
    const char *a = args ? args : "";
    while (*a == ' ') ++a;
    if (a[0] == 'v' && a[1] == 'e' && a[2] == 'n' && a[3] == 't' && a[4] == 'a' && a[5] == 'n' && a[6] == 'a' && (a[7] == 0 || a[7] == ' ')) {
        const char *r = a + 7; while (*r == ' ') ++r;
        uint32_t p = 0;
        if (*r && (soma_termina_ci(r, ".tex") || soma_termina_ci(r, ".html") || soma_termina_ci(r, ".htm"))) { gui_open_layout_file(r); soma_str_put(out_buf, max_out, &p, "Procesador de textos abierto (maquetaci\303\263n)."); return 1; }   /* SOMA_457_MAQUETA */
        if (*r) { char m[200]; int tk = gui_turn_begin(); int k = doc_abre(r, m, sizeof m); if (k >= 0) doc_pon_actual(k); gui_turn_end(tk); if (k < 0) { soma_str_put(out_buf, max_out, &p, m); return 1; } }
        gui_open_documento(0); soma_str_put(out_buf, max_out, &p, "Procesador de textos abierto."); return 1;
    }
    if (a[0] == 'o' && a[1] == 'r' && a[2] == 't' && a[3] == 'o' && a[4] == 'g' && a[5] == 'r' && a[6] == 'a' && a[7] == 'f' && a[8] == 'i' && a[9] == 'a' && (a[10] == 0 || a[10] == ' '))
        return cmd_textos_ortografia(a + 10, out_buf, max_out);              /* SOMA_454_ORTOGRAFIA */
    if (a[0] == 'i' && a[1] == 'n' && a[2] == 'd' && a[3] == 'i' && a[4] == 'c' && a[5] == 'e' && (a[6] == 0 || a[6] == ' ')) {   /* SOMA_456_INDICE: el indice (necesita la maquetacion: la ventana) */
        const char *q = a + 6; while (*q == ' ') ++q; int en = 0; while (*q >= '0' && *q <= '9' && en < 100000) en = en * 10 + (*q++ - '0');
        uint32_t p = 0; char m[160]; int tk = gui_turn_begin(); (void)doc_gui_indice(en, m, sizeof m); gui_turn_end(tk);
        soma_str_put(out_buf, max_out, &p, m); return 1;
    }
    int tok = gui_turn_begin();
    int r = doc_cmd(a, out_buf, max_out);
    gui_turn_end(tok);
    return r;
}
