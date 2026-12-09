/* SOMA_647_TERMINAL: ver terminal_core.h */
#include "terminal_core.h"

static uint32_t tl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void tput(char *o, uint32_t cap, uint32_t *p, const char *s, uint32_t n)
{
    for (uint32_t i = 0; i < n && s[i] && *p + 1 < cap; i++) o[(*p)++] = s[i];
    if (cap) o[*p < cap ? *p : cap - 1] = 0;
}
static void tputs(char *o, uint32_t cap, uint32_t *p, const char *s) { tput(o, cap, p, s, 0xFFFFFFFFu); }
static int teq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static char tmin(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }

int tc_ruta(const char *cwd, const char *arg, char *out, uint32_t cap)
{
    char tmp[600]; uint32_t p = 0; tmp[0] = 0;
    if (!arg) arg = "";
    if (arg[0] == '~' && (arg[1] == 0 || arg[1] == '/')) { tputs(tmp, sizeof tmp, &p, TC_CASA); tputs(tmp, sizeof tmp, &p, arg + 1); }
    else if (arg[0] == '/') tputs(tmp, sizeof tmp, &p, arg);
    else {
        tputs(tmp, sizeof tmp, &p, cwd && cwd[0] ? cwd : "/");
        tputs(tmp, sizeof tmp, &p, "/"); tputs(tmp, sizeof tmp, &p, arg);
    }
    /* limpia: // . .. y la barra final */
    const char *comp[64]; uint32_t clen[64]; int n = 0;
    for (const char *s = tmp; *s; ) {
        while (*s == '/') s++;
        if (!*s) break;
        const char *a = s; while (*s && *s != '/') s++;
        uint32_t l = (uint32_t)(s - a);
        if (l == 1 && a[0] == '.') continue;
        if (l == 2 && a[0] == '.' && a[1] == '.') { if (n) n--; continue; }
        if (n < 64) { comp[n] = a; clen[n] = l; n++; }
    }
    uint32_t q = 0; if (cap) out[0] = 0;
    if (!n) { tputs(out, cap, &q, "/"); return 0; }
    for (int i = 0; i < n; i++) { tputs(out, cap, &q, "/"); tput(out, cap, &q, comp[i], clen[i]); }
    return q + 1 < cap ? 0 : -1;
}

void tc_ruta_corta(const char *ruta, char *out, uint32_t cap)
{
    uint32_t p = 0; if (cap) out[0] = 0;
    uint32_t c = tl(TC_CASA), i = 0;
    while (i < c && ruta[i] == TC_CASA[i]) i++;
    if (i == c && (ruta[c] == 0 || ruta[c] == '/')) { tputs(out, cap, &p, "~"); tputs(out, cap, &p, ruta + c); return; }
    tputs(out, cap, &p, ruta);
}

/* ---------------------------------------------------------------- reescribir con la carpeta actual */
/* que argumentos son rutas: 'T' todos, '1' solo el primero, 'U' el ultimo (si hay dos o mas), '2' el segundo, 'X' todos menos el
 * valor de -c y -n (comprimir, extraer) */
static char tc_tipo(const char *orden)
{
    static const char *const todos[] = { "ls", "cat", "head", "tail", "wc", "stat", "du", "sort", "uniq", "hexdump", "xxd", "touch", "rm",
        "cp", "mv", "mkdir", "rmdir", "tree", "nano", "edit", "suma", 0 };
    for (int i = 0; todos[i]; i++) if (teq(orden, todos[i])) return 'T';
    if (teq(orden, "write")) return '1';
    if (teq(orden, "grep")) return 'U';
    if (teq(orden, "find") || teq(orden, "descargar")) return '2';
    if (teq(orden, "comprimir") || teq(orden, "extraer")) return 'X';
    if (teq(orden, "listar")) return 'L';
    return 0;
}
static int tc_es_num(const char *s, uint32_t n) { if (!n) return 0; for (uint32_t i = 0; i < n; i++) if (s[i] < '0' || s[i] > '9') return 0; return 1; }

int tc_reescribe(const char *cwd, const char *linea, char *out, uint32_t cap)
{
    uint32_t p = 0; if (cap) out[0] = 0;
    if (!linea) return 0;
    for (const char *s = linea; *s; s++) if (*s == ';' || *s == '|' || *s == '>' || *s == '<' || (*s == '&' && s[1] == '&')) { tputs(out, cap, &p, linea); return 0; }
    const char *s = linea; while (*s == ' ') s++;
    const char *a = s; while (*s && *s != ' ') s++;
    char orden[32]; uint32_t ol = (uint32_t)(s - a); if (ol >= sizeof orden) { tputs(out, cap, &p, linea); return 0; }
    for (uint32_t i = 0; i < ol; i++) orden[i] = a[i];
    orden[ol] = 0;
    char tipo = tc_tipo(orden);
    if (!tipo) { tputs(out, cap, &p, linea); return 0; }
    /* trocea los argumentos (con comillas) */
    const char *ta[24]; uint32_t tn[24]; char tq[24]; int n = 0;
    while (*s && n < 24) {
        while (*s == ' ') s++;
        if (!*s) break;
        char q = 0; if (*s == '"' || *s == '\'') q = *s++;
        const char *b = s; while (*s && (q ? *s != q : *s != ' ')) s++;
        ta[n] = b; tn[n] = (uint32_t)(s - b); tq[n] = q; n++;
        if (q && *s == q) s++;
    }
    int cambio = 0, pos = 0, nopc = 0;
    for (int i = 0; i < n; i++) if (!(tn[i] && ta[i][0] == '-' && !tq[i])) nopc++;
    tputs(out, cap, &p, orden);
    if (!nopc && cwd && cwd[0] && (teq(orden, "ls") || teq(orden, "tree") || teq(orden, "du") || teq(orden, "listar"))) {   /* sin ruta: la actual */
        for (int i = 0; i < n; i++) { tputs(out, cap, &p, " "); tput(out, cap, &p, ta[i], tn[i]); }
        int esp = 0; for (const char *z = cwd; *z; z++) if (*z == ' ') esp = 1;
        tputs(out, cap, &p, esp ? " \"" : " "); tputs(out, cap, &p, cwd); if (esp) tputs(out, cap, &p, "\"");
        return 1;
    }
    int saltar = 0;
    for (int i = 0; i < n; i++) {
        int opcion = tn[i] && ta[i][0] == '-' && !tq[i];
        int es_ruta = 0;
        if (!opcion && !saltar) {
            pos++;
            es_ruta = tipo == 'T' || (tipo == '1' && pos == 1) || (tipo == 'U' && pos == nopc && nopc >= 2) || (tipo == '2' && pos == 2) || tipo == 'X';
            if (tipo == 'T' && (teq(orden, "head") || teq(orden, "tail")) && tc_es_num(ta[i], tn[i])) es_ruta = 0;
        }
        saltar = tipo == 'X' && opcion && tn[i] == 2 && (ta[i][1] == 'c' || ta[i][1] == 'n');
        if (tipo == '1' && pos > 1) {                                    /* write: el resto, tal cual (el texto) */
            tputs(out, cap, &p, " "); tputs(out, cap, &p, ta[i] - (tq[i] ? 1 : 0)); break;
        }
        char tok[512]; uint32_t k = 0; tput(tok, sizeof tok, &k, ta[i], tn[i]);
        int rel = es_ruta && tok[0] != '/' && !(tok[0] == 'h' && tok[1] == 't' && tok[2] == 't' && tok[3] == 'p');
        int casa = es_ruta && tok[0] == '~';
        if (rel && ((cwd && cwd[0]) || casa)) {
            char abs[600]; tc_ruta(cwd, tok, abs, sizeof abs);
            int esp = 0; for (const char *z = abs; *z; z++) if (*z == ' ') esp = 1;
            tputs(out, cap, &p, esp ? " \"" : " "); tputs(out, cap, &p, abs); if (esp) tputs(out, cap, &p, "\"");
            cambio = 1;
        } else {
            tputs(out, cap, &p, " ");
            if (tq[i]) { char qq[2] = { tq[i], 0 }; tputs(out, cap, &p, qq); tputs(out, cap, &p, tok); tputs(out, cap, &p, qq); }
            else tputs(out, cap, &p, tok);
        }
    }
    return cambio;
}

/* ---------------------------------------------------------------- erratas */
int tc_distancia(const char *a, const char *b, int max)
{
    int la = (int)tl(a), lb = (int)tl(b);
    if (la > 40 || lb > 40) return max + 1;
    if (la - lb > max || lb - la > max) return max + 1;
    int d[42][42];
    for (int i = 0; i <= la; i++) d[i][0] = i;
    for (int j = 0; j <= lb; j++) d[0][j] = j;
    for (int i = 1; i <= la; i++) {
        int fila = max + 1;
        for (int j = 1; j <= lb; j++) {
            int c = tmin(a[i - 1]) == tmin(b[j - 1]) ? 0 : 1;
            int v = d[i - 1][j] + 1; if (d[i][j - 1] + 1 < v) v = d[i][j - 1] + 1; if (d[i - 1][j - 1] + c < v) v = d[i - 1][j - 1] + c;
            if (i > 1 && j > 1 && tmin(a[i - 1]) == tmin(b[j - 2]) && tmin(a[i - 2]) == tmin(b[j - 1]) && d[i - 2][j - 2] + 1 < v) v = d[i - 2][j - 2] + 1;
            d[i][j] = v; if (v < fila) fila = v;
        }
        if (fila > max) return max + 1;
    }
    return d[la][lb] > max ? max + 1 : d[la][lb];
}
/* la mejor orden si la palabra es casi seguro una errata de ella (una sola a distancia 1, o el comienzo de una con una errata) */
int tc_errata_clara(const char *w, const char *const *nombres, int n, const char **mejor)
{
    const char *s[3]; int k = tc_sugiere(w, nombres, n, s, 3);
    if (k < 1 || tl(w) < 4) return 0;
    if (tc_distancia(w, s[0], 1) > 1) {                                  /* solo por el comienzo: tambien sirve si es la unica */
        if (k != 1) return 0;
    } else if (k > 1 && tc_distancia(w, s[1], 1) <= 1) return 0;          /* dos igual de buenas: no esta claro */
    *mejor = s[0];
    return 1;
}
int tc_sugiere(const char *w, const char *const *nombres, int n, const char **out, int max)
{
    int lw = (int)tl(w), k = 0;
    if (!lw || max <= 0) return 0;
    int lim = lw <= 4 ? 1 : 2;
    for (int nivel = 0; nivel <= lim && k < max; nivel++) {
        for (int i = 0; i < n && k < max; i++) {
            int dd = tc_distancia(w, nombres[i], lim);
            if (dd > 1 && lw >= 3 && (int)tl(nombres[i]) > lw) {          /* "lsit" -> "list"(ar): el comienzo del nombre con una errata */
                char pre[44]; int j = 0; for (; j < lw && j < 43; j++) pre[j] = nombres[i][j];
                pre[j] = 0;
                if (tc_distancia(w, pre, 1) <= 1) dd = 1;
            }
            /* tambien si lo escrito es el comienzo ("list" -> listar), como si estuviera a 1 */
            int pre = 1; for (int j = 0; j < lw; j++) if (tmin(w[j]) != tmin(nombres[i][j])) { pre = 0; break; }
            if (pre && lw >= 3 && !teq(w, nombres[i]) && dd > 1) dd = 1;
            if (dd != nivel) continue;
            int rep = 0; for (int z = 0; z < k; z++) if (teq(out[z], nombres[i])) rep = 1;
            if (!rep) out[k++] = nombres[i];
        }
    }
    return k;
}

/* ---------------------------------------------------------------- Tab */
static uint32_t tc_comun(const char *a, const char *b, uint32_t hasta)
{
    uint32_t i = 0; while (i < hasta && a[i] && tmin(a[i]) == tmin(b[i])) i++;
    return i;
}
int tc_completa(const char *linea, const char *cwd, const char *const *ordenes, int n_ordenes, al_lee_fn lee, void *ctx,
                struct al_ent *ents, int max_ents, char *nueva, uint32_t ncap, char *lista, uint32_t lcap)
{
    uint32_t p = 0, lp = 0;
    if (ncap) nueva[0] = 0;
    if (lcap) lista[0] = 0;
    if (!linea) return 0;
    uint32_t L = tl(linea);
    uint32_t ini = L; while (ini && linea[ini - 1] != ' ' && linea[ini - 1] != '"') ini--;   /* la palabra que se esta escribiendo */
    const char *pal = linea + ini; uint32_t pl = L - ini;
    int primera = 1; for (uint32_t i = 0; i < ini; i++) if (linea[i] != ' ') { primera = 0; break; }
    /* "help ls<Tab>": tambien ordenes */
    int de_orden = primera;
    if (!primera) { const char *s = linea; while (*s == ' ') s++; if ((s[0] == 'h' && s[1] == 'e' && s[2] == 'l' && s[3] == 'p' && s[4] == ' ') ||
                                                                       (s[0] == 'm' && s[1] == 'a' && s[2] == 'n' && s[3] == ' ')) de_orden = 1; }
    if (de_orden) {
        const char *m[64]; int k = 0;
        for (int i = 0; i < n_ordenes && k < 64; i++) {
            uint32_t j = 0; while (j < pl && ordenes[i][j] == pal[j]) j++;
            if (j == pl) m[k++] = ordenes[i];
        }
        if (!k) return 0;
        uint32_t c = tl(m[0]); for (int i = 1; i < k; i++) { uint32_t x = tc_comun(m[0], m[i], c); if (x < c) c = x; }
        tput(nueva, ncap, &p, linea, ini); tput(nueva, ncap, &p, m[0], c);
        if (k == 1) { tputs(nueva, ncap, &p, " "); return 1; }
        for (int i = 0; i < k && i < 40; i++) { if (lp) tputs(lista, lcap, &lp, "  "); tputs(lista, lcap, &lp, m[i]); }
        if (k > 40) tputs(lista, lcap, &lp, "  ...");
        return c > pl ? 1 : 2;
    }
    if (!lee || !ents) return 0;
    /* una ruta: la carpeta y el comienzo del nombre */
    char tok[512]; uint32_t t = 0; tput(tok, sizeof tok, &t, pal, pl);
    uint32_t b = t; while (b && tok[b - 1] != '/') b--;
    char dir[600], parte[256]; uint32_t q = 0;
    if (b) { char d0[512]; uint32_t z = 0; tput(d0, sizeof d0, &z, tok, b); tc_ruta(cwd, d0, dir, sizeof dir); }
    else tc_ruta(cwd, ".", dir, sizeof dir);
    tput(parte, sizeof parte, &q, tok + b, t - b);
    int n = lee(ctx, dir, ents, max_ents);
    if (n <= 0) return 0;
    int k = 0, prim = -1; uint32_t c = 0;
    for (int i = 0; i < n; i++) {
        const char *nm = ents[i].nombre;
        if (nm[0] == '.' && parte[0] != '.') continue;
        if (tc_comun(nm, parte, q) != q) continue;
        if (prim < 0) { prim = i; c = tl(nm); }
        else { uint32_t x = tc_comun(ents[prim].nombre, nm, c); if (x < c) c = x; }
        if (lp + 2 < lcap && k < 60) { if (lp) tputs(lista, lcap, &lp, "  "); tputs(lista, lcap, &lp, nm); if (ents[i].carpeta) tputs(lista, lcap, &lp, "/"); }
        k++;
    }
    if (!k) { if (lcap) lista[0] = 0; return 0; }
    tput(nueva, ncap, &p, linea, ini + b);
    tput(nueva, ncap, &p, ents[prim].nombre, c);
    if (k == 1) { tputs(nueva, ncap, &p, ents[prim].carpeta ? "/" : " "); if (lcap) lista[0] = 0; return 1; }
    return c > q ? 1 : 2;
}

/* SOMA_649_TERMINAL_VIVA */
static uint32_t tc_largo(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void tce_pon(char *o, uint32_t cap, uint32_t *q, const char *s, uint32_t lim)
{
    for (uint32_t i = 0; s && s[i] && i < lim && *q + 1 < cap; i++) o[(*q)++] = s[i];
    o[*q] = 0;
}
void tc_estado(const char *fase, const char *orden, uint32_t segundos, char *out, uint32_t cap)
{
    static const struct { const char *f, *t; } FT[] = { { "pensar", "pensando" }, { "buscar", "buscando" }, { "orden", "ejecutando" },
        { "lcm", "ejecutando" }, { "escribir", "escribiendo" }, { "documento", "preparando el documento" }, { "mayordomo", "trabajando" },
        { "programador", "programando" }, { "matematico", "calculando" }, { "hecho", "terminando" }, { 0, 0 } };
    uint32_t q = 0;
    if (!out || !cap) return;
    out[0] = 0;
    if (fase) {
        const char *fl = "trabajando"; int ej = 0;
        for (int i = 0; FT[i].f; i++) {
            const char *a = FT[i].f, *b = fase;
            while (*a && *a == *b) { a++; b++; }
            if (!*a && !*b) { fl = FT[i].t; ej = FT[i].t[0] == 'e' && FT[i].t[1] == 'j'; }
        }
        tce_pon(out, cap, &q, " SOMA: ", 99); tce_pon(out, cap, &q, fl, 99);
        if (ej && orden && orden[0]) { tce_pon(out, cap, &q, " ", 1); tce_pon(out, cap, &q, orden, 40); if (tc_largo(orden) > 40) tce_pon(out, cap, &q, "...", 3); }
    } else {
        tce_pon(out, cap, &q, " en marcha: ", 99); tce_pon(out, cap, &q, orden, 40); if (tc_largo(orden) > 40) tce_pon(out, cap, &q, "...", 3);
    }
    char n[12]; int k = 0; uint32_t v = segundos;
    do { n[k++] = (char)('0' + v % 10u); v /= 10u; } while (v && k < 11);
    tce_pon(out, cap, &q, " \302\267 ", 99);
    while (k > 0 && q + 1 < cap) { out[q++] = n[--k]; out[q] = 0; }
    tce_pon(out, cap, &q, " s", 99);
    if (fase) tce_pon(out, cap, &q, "   (Ctrl+C para parar)", 99);
}
