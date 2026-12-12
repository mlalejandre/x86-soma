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
    static const char *const todos[] = { "ls", "cat", "head", "tail", "wc", "stat", "du", "uniq", "hexdump", "xxd", "touch", "rm",
        "cp", "mv", "mkdir", "rmdir", "tree", "nano", "edit", "suma", 0 };
    for (int i = 0; todos[i]; i++) if (teq(orden, todos[i])) return 'T';
    if (teq(orden, "write")) return '1';
    if (teq(orden, "grep") || teq(orden, "sed") || teq(orden, "awk")) return 'U';   /* SOMA_677_EXPERTO: + sed, awk */
    if (teq(orden, "cut") || teq(orden, "sort")) return 'C';          /* SOMA_688: sort -t , -k 2 archivo */                                  /* SOMA_677: el ultimo, si no es el valor de -d/-f/-c */
    if (teq(orden, "find") || teq(orden, "descargar") || teq(orden, "contiene")) return '2';   /* SOMA_669_UNIX: + contiene */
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
    if (tipo == 'L' && cwd && cwd[0]) {                                  /* SOMA_666_RECETAS: "listar a*" = en la carpeta actual */
        int prim = -1; for (int i = 0; i < n; i++) if (!(tn[i] && ta[i][0] == '-' && !tq[i])) { prim = i; break; }
        int patron = 0; if (prim >= 0) for (uint32_t j = 0; j < tn[prim]; j++) if (ta[prim][j] == '*' || ta[prim][j] == '?') patron = 1;
        if (prim >= 0 && !patron && !tq[prim] && (ta[prim][0] == '.' || ta[prim][0] == '~')) {   /* SOMA_669_UNIX: "listar . *.txt -r" */
            char tok[512], abs[600]; uint32_t k = 0; tput(tok, sizeof tok, &k, ta[prim], tn[prim]);
            tc_ruta(cwd, tok, abs, sizeof abs);
            for (int i = 0; i < n; i++) {
                tputs(out, cap, &p, " ");
                if (i == prim) { int esp = 0; for (const char *z = abs; *z; z++) if (*z == ' ') esp = 1; if (esp) tputs(out, cap, &p, "\""); tputs(out, cap, &p, abs); if (esp) tputs(out, cap, &p, "\""); }
                else { if (tq[i]) tput(out, cap, &p, &tq[i], 1); tput(out, cap, &p, ta[i], tn[i]); if (tq[i]) tput(out, cap, &p, &tq[i], 1); }
            }
            return 1;
        }
        if (patron) {
            int esp = 0; for (const char *z = cwd; *z; z++) if (*z == ' ') esp = 1;
            tputs(out, cap, &p, esp ? " \"" : " "); tputs(out, cap, &p, cwd); if (esp) tputs(out, cap, &p, "\"");
            for (int i = 0; i < n; i++) { tputs(out, cap, &p, " "); if (tq[i]) tput(out, cap, &p, &tq[i], 1); tput(out, cap, &p, ta[i], tn[i]); if (tq[i]) tput(out, cap, &p, &tq[i], 1); }
            return 1;
        }
    }
    int saltar = 0, ult_c = -1;
    if (tipo == 'C') for (int i = 0; i < n; i++) {                       /* SOMA_677_EXPERTO: cut -d , -f 1 archivo */
        int op = tn[i] && ta[i][0] == '-' && !tq[i];
        int valor = i > 0 && tn[i - 1] >= 2 && ta[i - 1][0] == '-' && !tq[i - 1] && (ta[i - 1][tn[i - 1] - 1] == 'd' || ta[i - 1][tn[i - 1] - 1] == 'f' || ta[i - 1][tn[i - 1] - 1] == 'c' || ta[i - 1][tn[i - 1] - 1] == 't' || ta[i - 1][tn[i - 1] - 1] == 'k');   /* 688: -t -k, y -rnt */
        if (!op && !valor) ult_c = i;
    }
    for (int i = 0; i < n; i++) {
        int opcion = tn[i] && ta[i][0] == '-' && !tq[i];
        int es_ruta = 0;
        if (!opcion && !saltar) {
            pos++;
            es_ruta = tipo == 'T' || (tipo == '1' && pos == 1) || (tipo == 'U' && pos == nopc && nopc >= 2) || (tipo == '2' && pos == 2) || tipo == 'X';
            if (tipo == 'T' && (teq(orden, "head") || teq(orden, "tail")) && tc_es_num(ta[i], tn[i])) es_ruta = 0;
            if (tipo == 'C') es_ruta = i == ult_c;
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
            if (k > 1 && tok[k - 1] == '/') { uint32_t al = 0; while (abs[al]) al++; if (al && abs[al - 1] != '/' && al + 1 < sizeof abs) { abs[al] = '/'; abs[al + 1] = 0; } }   /* SOMA_675: "Documentos/" sigue siendo una carpeta */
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
    int lim = lw <= 6 ? 1 : 2;                                          /* SOMA_668_SINONIMOS: antes <= 4 ("borrar" -> "cerrar") */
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
        { "programador", "programando" }, { "matematico", "calculando" }, { "jugador", "preparando el juego" },   /* SOMA_726_JUGADOR */ { "hecho", "terminando" }, { 0, 0 } };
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

/* SOMA_651_HISTORIAL */
static int tch_prefijo(const char *a, const char *pre) { while (*pre) { if (*a != *pre) return 0; a++; pre++; } return 1; }
const char *tc_hist_cola(const char (*h)[TC_HIST_ANCHO], int n, const char *linea)
{
    if (!h || !linea || !linea[0]) return 0;
    uint32_t L = tc_largo(linea);
    for (int i = n - 1; i >= 0; --i)
        if (tch_prefijo(h[i], linea) && h[i][L]) return h[i] + L;
    return 0;
}
static char tch_min(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c; }
int tc_hist_busca(const char (*h)[TC_HIST_ANCHO], int n, const char *texto, int desde)
{
    if (!h || !texto || !texto[0]) return -1;
    if (desde > n) desde = n;
    for (int i = desde - 1; i >= 0; --i)
        for (const char *a = h[i]; *a; ++a) {
            const char *x = a, *t = texto;
            while (*t && *x && tch_min(*x) == tch_min(*t)) { x++; t++; }
            if (!*t) return i;
        }
    return -1;
}
int tc_hist_secreta(const char *l)
{
    static const char *const pre[] = { "wifi conectar ", "wpa psk ", "llm-config clave", "llm-config lanzador clave", "correo clave", "correo cuenta", 0 };
    if (!l) return 0;
    while (*l == ' ') l++;
    for (int k = 0; pre[k]; ++k) if (tch_prefijo(l, pre[k])) return 1;
    static const char *const pal[] = { "contrasena", "contrase\303\261a", "password", "clave=", "token=", 0 };
    for (const char *a = l; *a; ++a)
        for (int k = 0; pal[k]; ++k) {
            const char *x = a, *t = pal[k];
            while (*t && *x && tch_min(*x) == *t) { x++; t++; }
            if (!*t) return 1;
        }
    return 0;
}
uint32_t tc_hist_texto(const char (*h)[TC_HIST_ANCHO], int n, char *out, uint32_t cap)
{
    uint32_t q = 0;
    if (!out || !cap) return 0;
    for (int i = 0; h && i < n; ++i) {
        if (!h[i][0] || tc_hist_secreta(h[i])) continue;
        uint32_t L = tc_largo(h[i]);
        if (q + L + 2 > cap) break;
        for (uint32_t k = 0; k < L; k++) out[q++] = h[i][k];
        out[q++] = '\n';
    }
    out[q < cap ? q : cap - 1] = 0;
    return q;
}
int tc_hist_carga(const char *texto, char (*h)[TC_HIST_ANCHO], int max)
{
    int n = 0;
    if (!h || max <= 0) return 0;
    for (const char *p = texto; p && *p; ) {
        const char *e = p; while (*e && *e != '\n' && *e != '\r') e++;
        uint32_t L = (uint32_t)(e - p);
        if (L && L < TC_HIST_ANCHO) {
            char l[TC_HIST_ANCHO]; for (uint32_t k = 0; k < L; k++) l[k] = p[k]; l[L] = 0;
            int igual = n > 0; for (uint32_t k = 0; igual && k <= L; k++) if (h[n - 1][k] != l[k]) igual = 0;
            if (!igual && !tc_hist_secreta(l)) {
                if (n == max) { for (int i = 0; i < max - 1; i++) for (int k = 0; k < TC_HIST_ANCHO; k++) h[i][k] = h[i + 1][k]; n--; }
                for (uint32_t k = 0; k <= L; k++) h[n][k] = l[k];
                n++;
            }
        }
        p = e; while (*p == '\n' || *p == '\r') p++;
    }
    return n;
}

/* SOMA_654_COLOR */
static int tcc_pon(char *o, uint32_t cap, uint32_t *q, const char *s, uint32_t n)
{
    if (*q + n + 1 > cap) return 0;
    for (uint32_t i = 0; i < n; i++) o[(*q)++] = s[i];
    o[*q] = 0;
    return 1;
}
uint32_t tc_colorea(const char *cmd, uint32_t len, int (*tipo)(const char *palabra), char *out, uint32_t cap)
{
    uint32_t q = 0, i = 0;
    if (!out || !cap) return 0;
    out[0] = 0;
    if (!cmd || !len) return 0;
    while (i < len && cmd[i] == ' ') i++;
    uint32_t a = i; while (i < len && cmd[i] != ' ') i++;
    uint32_t b = i;
    char w[64]; uint32_t wl = b - a < sizeof w - 1 ? b - a : sizeof w - 1;
    for (uint32_t k = 0; k < wl; k++) w[k] = cmd[a + k];
    w[wl] = 0;
    int palabras = 0;
    for (uint32_t k = 0, dentro = 0; k < len; k++) { if (cmd[k] != ' ' && !dentro) { palabras++; dentro = 1; } else if (cmd[k] == ' ') dentro = 0; }
    int t = tipo && wl ? tipo(w) : 0, acabada = b < len;
    const char *c0 = t == 1 ? "\033[1;32m" : (!t && palabras >= 3) ? "\033[36m" : (!t && acabada) ? "\033[31m" : 0;
    int frase = !t && palabras >= 3;
    int ok = tcc_pon(out, cap, &q, cmd, a);
    if (c0) ok = ok && tcc_pon(out, cap, &q, c0, (uint32_t)tc_largo(c0));
    ok = ok && tcc_pon(out, cap, &q, cmd + a, b - a);
    if (c0) ok = ok && tcc_pon(out, cap, &q, "\033[0m", 4);
    for (uint32_t k = b; ok && k < len; ) {
        if (!frase && cmd[k] == '"') {                                   /* "texto" */
            uint32_t e = k + 1; while (e < len && cmd[e] != '"') e++;
            if (e < len) e++;
            ok = tcc_pon(out, cap, &q, "\033[33m", 5) && tcc_pon(out, cap, &q, cmd + k, e - k) && tcc_pon(out, cap, &q, "\033[0m", 4);
            k = e; continue;
        }
        if (!frase && cmd[k] == '-' && (k == 0 || cmd[k - 1] == ' ') && k + 1 < len && cmd[k + 1] != ' ') {   /* -c, --todo */
            uint32_t e = k; while (e < len && cmd[e] != ' ') e++;
            ok = tcc_pon(out, cap, &q, "\033[36m", 5) && tcc_pon(out, cap, &q, cmd + k, e - k) && tcc_pon(out, cap, &q, "\033[0m", 4);
            k = e; continue;
        }
        ok = tcc_pon(out, cap, &q, cmd + k, 1); k++;
    }
    if (!ok) {                                                           /* no cabe con color: tal cual */
        q = 0; uint32_t n = len < cap - 1 ? len : cap - 1;
        for (uint32_t k = 0; k < n; k++) out[q++] = cmd[k];
        out[q] = 0;
    }
    return q;
}
const char *tc_pista_uso(const char *nombre, const char *uso, const char *ayuda)
{
    uint32_t n = tc_largo(nombre);
    if (!n) return 0;
    const char *fuentes[2] = { uso, ayuda };
    for (int f = 0; f < 2; f++) {
        const char *s = fuentes[f];
        if (!s) continue;
        for (const char *p = s; *p; p++) {
            if (p != s && p[-1] != ' ' && p[-1] != ':' && p[-1] != '(') continue;
            uint32_t k = 0; while (k < n && p[k] == nombre[k]) k++;
            if (k < n || p[n] != ' ') continue;
            const char *r = p + n; while (*r == ' ') r++;
            if (*r) return r;
        }
    }
    return 0;
}

/* SOMA_655_ERRORES */
static int tce_igual_ci(const char *a, const char *b)
{
    for (; *a && *b; a++, b++) { char x = *a, y = *b; if (x >= 'A' && x <= 'Z') x += 32; if (y >= 'A' && y <= 'Z') y += 32; if (x != y) return 0; }
    return !*a && !*b;
}
int tc_corrige_args(const char *orden, const char *const *nombres, int n, char *out, uint32_t cap)
{
    uint32_t q = 0; int cambios = 0, primera = 1;
    if (!out || !cap) return 0;
    out[0] = 0;
    for (const char *p = orden ? orden : ""; *p; ) {
        if (*p == ' ') { if (q + 1 < cap) out[q++] = ' '; p++; continue; }
        const char *e = p; while (*e && *e != ' ') e++;
        char w[128]; uint32_t wl = (uint32_t)(e - p) < sizeof w - 1 ? (uint32_t)(e - p) : sizeof w - 1;
        for (uint32_t k = 0; k < wl; k++) w[k] = p[k];
        w[wl] = 0;
        const char *pon = w;
        int es_ruta = 0; for (uint32_t k = 0; k < wl; k++) if (w[k] == '/' || w[k] == '"' || w[k] == '*') es_ruta = 1;
        if (!primera && w[0] != '-' && !es_ruta && wl >= 2) {
            int esta = 0, mejor = -1, md = 3;
            for (int i = 0; i < n && !esta; i++) { const char *x = nombres[i], *y = w; while (*x && *x == *y) { x++; y++; } if (!*x && !*y) esta = 1; }
            for (int i = 0; i < n && !esta; i++) {
                if (tce_igual_ci(nombres[i], w)) { mejor = i; md = 0; break; }
                int d = tc_distancia(w, nombres[i], 2);
                if (d >= 0 && d <= 2 && d < md) { md = d; mejor = i; }
            }
            if (!esta && mejor >= 0) { pon = nombres[mejor]; cambios++; }
        }
        for (const char *z = pon; *z && q + 1 < cap; z++) out[q++] = *z;
        primera = 0;
        p = e;
    }
    out[q < cap ? q : cap - 1] = 0;
    return cambios;
}

/* SOMA_656_TUBERIA */
int tc_tuberia_ia(const char *l, int (*es_orden)(const char *palabra))
{
    if (!l) return -1;
    int ult = -1; char q = 0;
    for (int i = 0; l[i]; i++) {
        char c = l[i];
        if (c == '"' || c == '\'') { if (!q) q = c; else if (q == c) q = 0; }
        else if (!q && c == '|') { if (l[i + 1] == '|') { i++; continue; } ult = i; }
    }
    if (ult <= 0) return -1;
    int izq = 0; for (int i = 0; i < ult; i++) if (l[i] != ' ') izq = 1;
    if (!izq) return -1;
    int r = ult + 1; while (l[r] == ' ') r++;
    if (!l[r]) return -1;
    char w[48]; int k = 0; while (l[r + k] && l[r + k] != ' ' && k + 1 < (int)sizeof w) { w[k] = l[r + k]; k++; }
    w[k] = 0;
    if (es_orden && es_orden(w)) return -1;
    return r;
}

/* SOMA_657_ALIAS */
static int ta_es_nombre(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.'; }
int tc_alias_def(const char *a, char *nom, uint32_t ncap, char *exp, uint32_t ecap)
{
    uint32_t k = 0;
    if (!a || !ncap || !ecap) return 0;
    nom[0] = exp[0] = 0;
    while (*a == ' ') a++;
    while (ta_es_nombre(*a) && k + 1 < ncap) nom[k++] = *a++;
    nom[k] = 0;
    if (!k || (*a && *a != ' ' && *a != '=')) return 0;
    while (*a == ' ') a++;
    if (*a == '=') { a++; while (*a == ' ') a++; }
    char q = (*a == '"' || *a == '\'') ? *a++ : 0;
    k = 0; while (*a && *a != '\n' && *a != '\t' && k + 1 < ecap) exp[k++] = *a++;
    while (k && (exp[k - 1] == ' ' || (q && exp[k - 1] == q))) k--;
    exp[k] = 0;
    return k > 0;
}
static int ta_linea_es(const char *l, const char *nom) { while (*nom && *l == *nom) { l++; nom++; } return !*nom && *l == '\t'; }
uint32_t tc_alias_pon(const char *tabla, const char *nom, const char *exp, char *out, uint32_t cap)
{
    uint32_t q = 0;
    if (!out || !cap) return 0;
    out[0] = 0;
    for (const char *p = tabla ? tabla : ""; *p; ) {
        const char *e = p; while (*e && *e != '\n') e++;
        if (e > p && !ta_linea_es(p, nom)) { while (p < e && q + 2 < cap) out[q++] = *p++; if (q + 1 < cap) out[q++] = '\n'; }
        p = *e ? e + 1 : e;
    }
    if (exp && exp[0]) {
        for (const char *z = nom; *z && q + 3 < cap; z++) out[q++] = *z;
        if (q + 2 < cap) out[q++] = '\t';
        for (const char *z = exp; *z && q + 2 < cap; z++) out[q++] = *z;
        if (q + 1 < cap) out[q++] = '\n';
    }
    out[q < cap ? q : cap - 1] = 0;
    return q;
}
const char *tc_alias_busca(const char *tabla, const char *nom, char *exp, uint32_t ecap)
{
    if (!nom || !nom[0] || !ecap) return 0;
    for (const char *p = tabla ? tabla : ""; *p; ) {
        const char *e = p; while (*e && *e != '\n') e++;
        if (ta_linea_es(p, nom)) {
            const char *v = p + tc_largo(nom) + 1; uint32_t k = 0;
            while (v < e && k + 1 < ecap) exp[k++] = *v++;
            exp[k] = 0;
            return exp;
        }
        p = *e ? e + 1 : e;
    }
    return 0;
}
int tc_alias_expande(const char *tabla, const char *linea, char *out, uint32_t cap)
{
    const char *a = linea ? linea : ""; while (*a == ' ') a++;
    char w[48]; uint32_t k = 0; while (a[k] && a[k] != ' ' && k + 1 < sizeof w) { w[k] = a[k]; k++; }
    w[k] = 0;
    if (a[k] && a[k] != ' ') return 0;
    char exp[400];
    if (!tc_alias_busca(tabla, w, exp, sizeof exp)) return 0;
    uint32_t q = 0;
    for (const char *z = exp; *z && q + 1 < cap; z++) out[q++] = *z;
    for (const char *z = a + k; *z && q + 1 < cap; z++) out[q++] = *z;
    out[q] = 0;
    return 1;
}
static uint32_t tf_num(const char *p, const char **fin) { uint32_t v = 0; while (*p >= '0' && *p <= '9') v = v * 10u + (uint32_t)(*p++ - '0'); if (fin) *fin = p; return v; }
static void tf_pon_num(char *o, uint32_t cap, uint32_t *q, uint32_t v) { char t[12]; int k = 0; do { t[k++] = (char)('0' + v % 10u); v /= 10u; } while (v && k < 11); while (k && *q + 1 < cap) o[(*q)++] = t[--k]; }
uint32_t tc_frec_suma(const char *tabla, const char *ruta, char *out, uint32_t cap)
{
    uint32_t q = 0, n = 0, menos = 0xFFFFFFFFu; int hay = 0; const char *menor = 0;
    if (!out || !cap) return 0;
    for (const char *p = tabla ? tabla : ""; *p; ) {         /* cuantas hay y cual es la menos visitada */
        const char *e = p; while (*e && *e != '\n') e++;
        const char *r; uint32_t v = tf_num(p, &r);
        if (*r == '\t') { n++; if (v < menos) { menos = v; menor = p; } }
        p = *e ? e + 1 : e;
    }
    for (const char *p = tabla ? tabla : ""; *p; ) {
        const char *e = p; while (*e && *e != '\n') e++;
        const char *r; uint32_t v = tf_num(p, &r);
        if (*r == '\t') {
            r++;
            uint32_t L = (uint32_t)(e - r); int igual = L == tc_largo(ruta);
            for (uint32_t i = 0; igual && i < L; i++) if (r[i] != ruta[i]) igual = 0;
            if (igual) { v++; hay = 1; }
            if (igual || !(n >= 100 && p == menor)) {
                tf_pon_num(out, cap, &q, v); if (q + 1 < cap) out[q++] = '\t';
                while (r < e && q + 2 < cap) out[q++] = *r++;
                if (q + 1 < cap) out[q++] = '\n';
            }
        }
        p = *e ? e + 1 : e;
    }
    if (!hay && ruta && ruta[0]) { tf_pon_num(out, cap, &q, 1); if (q + 1 < cap) out[q++] = '\t'; for (const char *z = ruta; *z && q + 2 < cap; z++) out[q++] = *z; if (q + 1 < cap) out[q++] = '\n'; }
    out[q < cap ? q : cap - 1] = 0;
    return q;
}
static char tf_min(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
int tc_frec_elige(const char *tabla, const char *q, char *out, uint32_t cap)
{
    uint32_t mejor = 0; int hay = 0;
    if (!q || !q[0] || !cap) return 0;
    for (const char *p = tabla ? tabla : ""; *p; ) {
        const char *e = p; while (*e && *e != '\n') e++;
        const char *r; uint32_t v = tf_num(p, &r);
        if (*r == '\t') {
            r++;
            const char *b = r; for (const char *z = r; z < e; z++) if (*z == '/' && z + 1 < e) b = z + 1;   /* el nombre de la carpeta */
            int esta = 0;
            for (const char *z = b; z < e && !esta; z++) { const char *x = z, *y = q; while (*y && x < e && tf_min(*x) == tf_min(*y)) { x++; y++; } if (!*y) esta = 1; }
            if (esta && v >= mejor) {
                mejor = v; hay = 1; uint32_t k = 0;
                while (r + k < e && k + 1 < cap) { out[k] = r[k]; k++; }
                out[k] = 0;
            }
        }
        p = *e ? e + 1 : e;
    }
    return hay;
}

/* SOMA_658_MENU */
uint32_t tc_menu_aplica(const char *linea, const char *op, char *out, uint32_t cap)
{
    uint32_t L = tc_largo(linea), ini = L, q = 0, comilla = 0; int abierta = 0;
    if (!out || !cap) return 0;
    for (uint32_t i = 0; i < L; i++) if (linea[i] == '"') { abierta = !abierta; comilla = i; }
    if (abierta) { ini = L; while (ini > comilla + 1 && linea[ini - 1] != '/') ini--; }        /* dentro de "...": hasta la comilla */
    else while (ini && linea[ini - 1] != ' ' && linea[ini - 1] != '"' && linea[ini - 1] != '/') ini--;
    for (uint32_t i = 0; i < ini && q + 1 < cap; i++) out[q++] = linea[i];
    uint32_t n = tc_largo(op); int esp = 0;
    for (uint32_t i = 0; i < n; i++) if (op[i] == ' ') esp = 1;
    int pone = esp && !abierta && (ini == 0 || linea[ini - 1] != '/');      /* un nombre con espacios: entre comillas */
    if (pone && q + 1 < cap) out[q++] = '"';
    for (uint32_t i = 0; i < n && q + 1 < cap; i++) out[q++] = op[i];
    int carpeta = n && op[n - 1] == '/';
    if (!carpeta && (abierta || pone) && q + 1 < cap) out[q++] = '"';
    if (!carpeta && q + 1 < cap) out[q++] = ' ';
    out[q] = 0;
    return q;
}
int tc_menu_opciones(const char *l, char (*out)[64], int max)
{
    int n = 0;
    for (const char *p = l ? l : ""; *p && n < max; ) {
        while (*p == ' ') p++;
        if (!*p) break;
        const char *e = p; while (*e && !(e[0] == ' ' && e[1] == ' ')) e++;
        uint32_t k = 0; while (p < e && k + 1 < 64) out[n][k++] = *p++;
        while (k && out[n][k - 1] == ' ') k--;
        out[n][k] = 0;
        if (k && !(k == 3 && out[n][0] == '.' && out[n][1] == '.' && out[n][2] == '.')) n++;
        p = e;
    }
    return n;
}

/* SOMA_659_PROGRESO */
static void tb_tam(uint64_t b, char *o, uint32_t cap, uint32_t *q)
{
    static const char *const U[] = { " B", " KB", " MB", " GB" };
    int u = 0; uint64_t ent = b, dec = 0;
    while (ent >= 1024u && u < 3) { dec = (ent % 1024u) * 10u / 1024u; ent /= 1024u; u++; }
    char t[24]; int k = 0; uint64_t v = ent; do { t[k++] = (char)('0' + v % 10u); v /= 10u; } while (v && k < 20);
    while (k && *q + 1 < cap) o[(*q)++] = t[--k];
    if (u && ent < 100 && *q + 3 < cap) { o[(*q)++] = ','; o[(*q)++] = (char)('0' + dec); }
    tce_pon(o, cap, q, U[u], 4);
}
uint32_t tc_barra(uint64_t hecho, uint64_t total, uint32_t seg, char *out, uint32_t cap)
{
    uint32_t q = 0;
    if (!out || !cap) return 0;
    out[0] = 0;
    if (total && hecho > total) hecho = total;
    if (total) {
        uint32_t pc = (uint32_t)(hecho * 100u / total), llenas = pc * 20u / 100u;
        tce_pon(out, cap, &q, "[", 1);
        for (uint32_t i = 0; i < 20 && q + 1 < cap; i++) { out[q++] = i < llenas ? '#' : '-'; out[q] = 0; }
        tce_pon(out, cap, &q, "]  ", 3);
        char t[8]; int k = 0; uint32_t v = pc; do { t[k++] = (char)('0' + v % 10u); v /= 10u; } while (v);
        while (k && q + 1 < cap) { out[q++] = t[--k]; out[q] = 0; }
        tce_pon(out, cap, &q, " %  ", 4);
    }
    tb_tam(hecho, out, cap, &q);
    if (total) { tce_pon(out, cap, &q, " de ", 4); tb_tam(total, out, cap, &q); }
    if (total && seg >= 2 && hecho > 0 && hecho < total) {
        uint64_t quedan = ((total - hecho) * seg + hecho / 2) / hecho;
        tce_pon(out, cap, &q, "  quedan ", 9);
        if (quedan >= 60) { char t[12]; int k = 0; uint64_t v = (quedan + 30) / 60; do { t[k++] = (char)('0' + v % 10u); v /= 10u; } while (v && k < 10); while (k && q + 1 < cap) out[q++] = t[--k]; tce_pon(out, cap, &q, " min", 4); }
        else { char t[4]; int k = 0; uint64_t v = quedan ? quedan : 1; do { t[k++] = (char)('0' + v % 10u); v /= 10u; } while (v && k < 3); while (k && q + 1 < cap) out[q++] = t[--k]; tce_pon(out, cap, &q, " s", 2); }
    }
    out[q < cap ? q : cap - 1] = 0;
    return q;
}

/* SOMA_663_SIGUIENTE */
static int ts_es(const char *l, const char *o) { while (*o && *l == *o) { l++; o++; } return !*o && (*l == ' ' || !*l); }
static const char *ts_arg(const char *l, int n, char *w, uint32_t cap)   /* el argumento n (1 = el primero tras la orden) */
{
    const char *p = l; while (*p == ' ') p++;
    for (int i = 0; i <= n; i++) {
        if (!*p) { if (cap) w[0] = 0; return 0; }
        const char *e = p; char q = 0;
        if (*p == '"') { q = '"'; e = p + 1; while (*e && *e != '"') e++; }
        else while (*e && *e != ' ') e++;
        if (i == n) {
            const char *a = q ? p + 1 : p; uint32_t k = 0;
            while (a < e && k + 1 < cap) w[k++] = *a++;
            w[k] = 0;
            return w;
        }
        p = *e == '"' ? e + 1 : e; while (*p == ' ') p++;
    }
    return 0;
}
int tc_siguiente(const char *orden, const char *salida, char *out, uint32_t cap)
{
    uint32_t q = 0; char a[300];
    if (!orden || !cap) return 0;
    out[0] = 0;
    const char *o = orden; while (*o == ' ') o++;
    for (const char *z = o; *z; z++) if (*z == ';' || *z == '|' || (*z == '&' && z[1] == '&')) return 0;   /* SOMA_669_UNIX: varias: no */
    if (ts_es(o, "extraer") && salida) {
        const char *h = salida; while (*h && !(h[0] == 'H' && h[1] == 'e' && h[2] == 'c' && h[3] == 'h' && h[4] == 'o' && h[5] == ':')) h++;
        if (!*h) return 0;
        h += 6; while (*h == ' ') h++;
        char r[300]; uint32_t k = 0; while (h[k] && h[k] != '\n' && h[k] != ':' && !(h[k] == ' ' && h[k + 1] == '(') && k + 1 < sizeof r) { r[k] = h[k]; k++; }
        while (k && r[k - 1] == ' ') k--;
        r[k] = 0;
        if (!k || r[0] != '/') return 0;
        char c[300]; tc_ruta_corta(r, c, sizeof c);
        int esp = 0; for (const char *z = c; *z; z++) if (*z == ' ') esp = 1;
        tce_pon(out, cap, &q, "cd ", 3); if (esp) tce_pon(out, cap, &q, "\"", 1); tce_pon(out, cap, &q, c, 300); if (esp) tce_pon(out, cap, &q, "\"", 1);
        return 1;
    }
    if ((ts_es(o, "cd") || ts_es(o, "ir")) && salida && salida[0] != 'c') { tce_pon(out, cap, &q, "ls", 2); return 1; }
    if (ts_es(o, "mkdir") && ts_arg(o, 1, a, sizeof a) && a[0]) {
        int esp = 0; for (const char *z = a; *z; z++) if (*z == ' ') esp = 1;
        tce_pon(out, cap, &q, "cd ", 3); if (esp) tce_pon(out, cap, &q, "\"", 1); tce_pon(out, cap, &q, a, 300); if (esp) tce_pon(out, cap, &q, "\"", 1);
        return 1;
    }
    if (ts_es(o, "write") && ts_arg(o, 1, a, sizeof a) && a[0]) {
        int esp = 0; for (const char *z = a; *z; z++) if (*z == ' ') esp = 1;
        tce_pon(out, cap, &q, "cat ", 4); if (esp) tce_pon(out, cap, &q, "\"", 1); tce_pon(out, cap, &q, a, 300); if (esp) tce_pon(out, cap, &q, "\"", 1);
        return 1;
    }
    if (ts_es(o, "descargar") || ts_es(o, "comprimir")) { tce_pon(out, cap, &q, "ls", 2); return 1; }
    return 0;
}

/* SOMA_664_VISTA */
static uint32_t tv_ancho(const char *s, uint32_t n) { uint32_t v = 0; for (uint32_t i = 0; i < n; i++) if (((unsigned char)s[i] & 0xC0) != 0x80) v++; return v; }
uint32_t tc_csv_tabla(const char *txt, char *out, uint32_t cap)
{
    if (!txt || !out || cap < 2) return 0;
    out[0] = 0;
    /* el separador: el que mas sale en la primera linea */
    int nc = 0, ns = 0, nt = 0; const char *p = txt;
    for (; *p && *p != '\n'; p++) { nc += *p == ','; ns += *p == ';'; nt += *p == '\t'; }
    char sep = nt >= nc && nt >= ns ? '\t' : ns > nc ? ';' : ',';
    int n1 = sep == '\t' ? nt : sep == ';' ? ns : nc;
    if (n1 < 1) return 0;
    enum { MAXC = 16, MAXW = 24 };
    uint32_t w[MAXC]; int cols = n1 + 1 < MAXC ? n1 + 1 : MAXC, filas = 0;
    for (int c = 0; c < MAXC; c++) w[c] = 0;
    for (p = txt; *p; ) {                                       /* anchos */
        const char *e = p; while (*e && *e != '\n') e++;
        if (e > p) {
            int c = 0; const char *a = p;
            while (a <= e && c < cols) {
                const char *b = a; while (b < e && *b != sep && *b != '\r') b++;
                uint32_t v = tv_ancho(a, (uint32_t)(b - a)); if (v > MAXW) v = MAXW;
                if (v > w[c]) w[c] = v;
                c++; a = b + 1; if (b >= e || *b == '\r') break;
            }
            filas++;
        }
        p = *e ? e + 1 : e;
    }
    if (filas < 1) return 0;
    uint32_t q = 0; int fila = 0;
    for (p = txt; *p && q + 8 < cap; ) {
        const char *e = p; while (*e && *e != '\n') e++;
        if (e > p) {
            if (fila == 0) tce_pon(out, cap, &q, "\033[1;37m", 7);
            int c = 0; const char *a = p;
            while (a <= e && c < cols) {
                const char *b = a; while (b < e && *b != sep && *b != '\r') b++;
                uint32_t n = (uint32_t)(b - a), v = tv_ancho(a, n);
                if (c) tce_pon(out, cap, &q, "  ", 2);
                if (v > MAXW) {                                   /* corta por caracteres (UTF-8 entero) */
                    uint32_t k = 0, vv = 0; while (k < n && vv < MAXW - 3) { k++; while (k < n && ((unsigned char)a[k] & 0xC0) == 0x80) k++; vv++; }
                    for (uint32_t i = 0; i < k && q + 1 < cap; i++) out[q++] = a[i];
                    tce_pon(out, cap, &q, "...", 3); v = vv + 3;
                } else for (uint32_t i = 0; i < n && q + 1 < cap; i++) out[q++] = a[i];
                if (c + 1 < cols) for (uint32_t i = v; i < w[c] && q + 1 < cap; i++) out[q++] = ' ';
                c++; a = b + 1; if (b >= e || *b == '\r') break;
            }
            if (fila == 0) {
                tce_pon(out, cap, &q, "\033[0m\n\033[1;30m", 13);
                uint32_t t = 0; for (int i = 0; i < cols; i++) t += w[i] + (i ? 2 : 0);
                for (uint32_t i = 0; i < t && q + 1 < cap; i++) out[q++] = '-';
                tce_pon(out, cap, &q, "\033[0m", 4);
            }
            if (q + 1 < cap) out[q++] = '\n';
            fila++;
        }
        p = *e ? e + 1 : e;
    }
    out[q < cap ? q : cap - 1] = 0;
    return q;
}
uint32_t tc_md_terminal(const char *txt, char *out, uint32_t cap)
{
    uint32_t q = 0; int codigo = 0;
    if (!txt || !out || !cap) return 0;
    out[0] = 0;
    for (const char *p = txt; *p && q + 16 < cap; ) {
        const char *e = p; while (*e && *e != '\n') e++;
        const char *a = p;
        if (a[0] == '`' && a[1] == '`' && a[2] == '`') { codigo = !codigo; p = *e ? e + 1 : e; continue; }   /* las vallas fuera */
        if (codigo) { tce_pon(out, cap, &q, "\033[32m  ", 7); while (a < e && q + 6 < cap) out[q++] = *a++; tce_pon(out, cap, &q, "\033[0m\n", 5); p = *e ? e + 1 : e; continue; }
        int h = 0; while (a < e && *a == '#' && h < 6) { a++; h++; }
        if (h && a < e && *a == ' ') {
            while (a < e && *a == ' ') a++;
            tce_pon(out, cap, &q, "\033[1;36m", 7);
            while (a < e && q + 6 < cap) out[q++] = *a++;
            tce_pon(out, cap, &q, "\033[0m\n", 5); p = *e ? e + 1 : e; continue;
        }
        const char *sp = a; while (sp < e && *sp == ' ') sp++;
        if (sp + 1 < e && (*sp == '-' || *sp == '*' || *sp == '+') && sp[1] == ' ') {   /* lista */
            while (a < sp && q + 1 < cap) out[q++] = *a++;
            tce_pon(out, cap, &q, "\033[36m-\033[0m", 10); a = sp + 1;
        }
        int neg = 0, cod = 0;
        while (a < e && q + 12 < cap) {
            if (a[0] == '*' && a + 1 < e && a[1] == '*') { tce_pon(out, cap, &q, neg ? "\033[0m" : "\033[1;33m", neg ? 4 : 7); neg = !neg; a += 2; continue; }
            if (a[0] == '`') { tce_pon(out, cap, &q, cod ? "\033[0m" : "\033[32m", cod ? 4 : 5); cod = !cod; a++; continue; }
            out[q++] = *a++;
        }
        if (neg || cod) tce_pon(out, cap, &q, "\033[0m", 4);
        if (q + 1 < cap) out[q++] = '\n';
        p = *e ? e + 1 : e;
    }
    out[q < cap ? q : cap - 1] = 0;
    return q;
}

/* SOMA_666_RECETAS */
int tc_hist_ultimas(const char *texto, int n, const char *salta, char *out, uint32_t cap)
{
    if (!out || !cap) return 0;
    out[0] = 0;
    if (!texto || n <= 0) return 0;
    const char *ini[64]; uint32_t lar[64]; int k = 0;
    const char *fin = texto;                                   /* de la ultima hacia atras */ while (*fin) fin++;
    const char *e = fin;
    while (e > texto && k < n && k < 64) {
        while (e > texto && (e[-1] == '\n' || e[-1] == '\r')) e--;
        const char *b = e; while (b > texto && b[-1] != '\n') b--;
        if (e > b) {
            uint32_t L = (uint32_t)(e - b); int sal = 0;
            if (salta && salta[0]) { uint32_t i = 0; while (salta[i] && i < L && b[i] == salta[i]) i++; sal = !salta[i]; }
            if (!sal) { ini[k] = b; lar[k] = L; k++; }
        }
        e = b;
    }
    uint32_t q = 0;
    for (int i = k - 1; i >= 0; i--) {
        if (i != k - 1) tce_pon(out, cap, &q, " ; ", 3);
        for (uint32_t j = 0; j < lar[i] && q + 1 < cap; j++) out[q++] = ini[i][j];
        out[q] = 0;
    }
    return k;
}
const char *tc_receta_paso(const char *l, char *uno, uint32_t cap)
{
    char qt = 0; int par = 0; uint32_t i = 0;
    if (!l) { if (cap) uno[0] = 0; return 0; }
    while (*l == ' ') l++;
    for (; l[i]; i++) {
        char c = l[i];
        if (c == '"' || c == '\'') { if (!qt) qt = c; else if (qt == c) qt = 0; }
        else if (!qt && c == '(') par++;
        else if (!qt && c == ')' && par) par--;
        else if (!qt && !par && c == ';') break;
    }
    uint32_t n = i; while (n && l[n - 1] == ' ') n--;
    uint32_t k = 0; while (k < n && k + 1 < cap) { uno[k] = l[k]; k++; }
    if (cap) uno[k] = 0;
    if (!l[i]) return 0;
    const char *r = l + i + 1; while (*r == ' ') r++;
    return *r ? r : 0;
}

/* SOMA_668_SINONIMOS */
static void ts_pliega(const char *s, char *o, uint32_t cap)          /* minusculas, sin tildes ni signos de pregunta */
{
    uint32_t k = 0;
    for (; *s && k + 1 < cap; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == 0xC2 && ((unsigned char)s[1] == 0xBF || (unsigned char)s[1] == 0xA1)) { s++; continue; }
        if (c == 0xC3 && s[1]) { unsigned char d = (unsigned char)*++s;
            c = (d == 0xA1 || d == 0x81) ? 'a' : (d == 0xA9 || d == 0x89) ? 'e' : (d == 0xAD || d == 0x8D) ? 'i' : (d == 0xB3 || d == 0x93) ? 'o' :
                (d == 0xBA || d == 0x9A || d == 0xBC) ? 'u' : (d == 0xB1 || d == 0x91) ? 'n' : '?'; }
        if (c == '?' || c == '!') continue;
        if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + 32);
        o[k++] = (char)c;
    }
    while (k && o[k - 1] == ' ') k--;
    o[k] = 0;
}
static int tcv_eq(const char *a, const char *b);   /* SOMA_675_PRINCIPIANTE: mas abajo */
int tc_sinonimo(const char *linea, char *out, uint32_t cap, char *nota, uint32_t ncap)
{
    {   /* SOMA_671_CONFIRMA: "borra b.txt definitivamente": una frase (SOMA lo propone y pregunta), no rm a la Papelera */
        static const char *const fr[] = { "definitivamente", "para siempre", "permanentemente", "del todo", "sin papelera", 0 };
        for (int f = 0; fr[f]; f++) for (const char *z = linea; z && *z; z++) {
            uint32_t k = 0; while (fr[f][k] && z[k] == fr[f][k]) k++;
            if (!fr[f][k]) { if (cap) out[0] = 0; if (ncap) nota[0] = 0; return 0; }
        }
    }
    uint32_t q = 0, nq = 0;
    if (!out || !cap) return 0;
    out[0] = 0; if (ncap) nota[0] = 0;
    if (!linea) return 0;
    const char *l = linea; while (*l == ' ') l++;
    if (l[0] == '!' && l[1] == '!' && !l[2]) { tce_pon(out, cap, &q, "repetir", 10); return 2; }
    char f[256]; ts_pliega(l, f, sizeof f);
    if (!f[0]) return 0;
    /* frases enteras */
    static const char *const FR[][3] = {
        { "donde estoy", "pwd", 0 }, { "en que carpeta estoy", "pwd", 0 }, { "que carpeta es esta", "pwd", 0 },
        { "que puedo hacer", "help", 0 }, { "que puedo hacer aqui", "help", 0 }, { "que hago", "help", 0 }, { "ayudame", "help", 0 },
        { "no se que hacer", "help", 0 }, { "que ordenes hay", "help", 0 },
        { "atras", "cd ..", "cd .. sube a la carpeta de arriba" }, { "volver", "cd ..", "cd .. sube a la carpeta de arriba" },
        { "sube", "cd ..", "cd .. sube a la carpeta de arriba" }, { "subir", "cd ..", "cd .. sube a la carpeta de arriba" },
        { "inicio", "cd", "cd vuelve a Mi unidad" }, { "casa", "cd", "cd vuelve a Mi unidad" },
        { "que hay aqui", "ls", "ls lista la carpeta" }, { "que hay", "ls", "ls lista la carpeta" },
        { "limpiar pantalla", "@limpiar", 0 }, { "limpia la pantalla", "@limpiar", 0 }, { "limpiar", "@limpiar", 0 }, { "limpia", "@limpiar", 0 },
        { "borra la pantalla", "@limpiar", 0 }, { "cls", "@limpiar", 0 },
        { "salir", "@salir", 0 }, { "exit", "@salir", 0 }, { "quit", "@salir", 0 }, { "logout", "@salir", 0 }, { "adios", "@salir", 0 },
        { "cerrar terminal", "@salir", 0 }, { "cierra la terminal", "@salir", 0 },
        { "repite", "@repetir", 0 }, { "otra vez", "@repetir", 0 },
        /* SOMA_678_DIARIO */
        { "vacia la papelera", "papelera vacia", 0 }, { "vaciar la papelera", "papelera vacia", 0 }, { "vacia papelera", "papelera vacia", 0 },
        { "que hay en la papelera", "papelera lista", 0 }, { "papelera", "papelera lista", 0 },
        /* SOMA_673_PESTANAS */
        { "pestana", "@pestana", 0 }, { "nueva pestana", "@pestana", 0 }, { "otra pestana", "@pestana", 0 }, { "abre otra pestana", "@pestana", 0 },
        { "otra terminal", "@pestana", 0 }, { "abre otra terminal", "@pestana", 0 }, { "nueva terminal", "@pestana", 0 }, { "new tab", "@pestana", 0 },
        { "divide", "@divide", 0 }, { "dividir", "@divide", 0 }, { "divide la pantalla", "@divide", 0 }, { "divide la terminal", "@divide", 0 },
        { "al lado", "@divide", 0 }, { "otra al lado", "@divide", 0 }, { "otra terminal al lado", "@divide", 0 }, { "split", "@divide", 0 },
        { 0, 0, 0 } };
    for (int i = 0; FR[i][0]; i++) {
        const char *a = FR[i][0], *b = f; while (*a && *a == *b) { a++; b++; }
        if (*a || *b) continue;
        tce_pon(out, cap, &q, FR[i][1][0] == '@' ? FR[i][1] + 1 : FR[i][1], 40);
        if (FR[i][2]) tce_pon(nota, ncap, &nq, FR[i][2], 80);
        return FR[i][1][0] == '@' ? 2 : 1;
    }
    /* la primera palabra */
    char w[32]; uint32_t k = 0; const char *r = f; while (*r && *r != ' ' && k + 1 < sizeof w) w[k++] = *r++;
    w[k] = 0;
    {   /* SOMA_675_PRINCIPIANTE: "copia acta.txt a Fotos" / "mueve X a Y" con nombres de archivo: cp / mv (antes, "copia" era la
         * orden de las copias de seguridad y respondia con su uso) */
        int es_cp = tcv_eq(w, "copia") || tcv_eq(w, "copiar") || tcv_eq(w, "copy"), es_mv = tcv_eq(w, "mueve") || tcv_eq(w, "mover") || tcv_eq(w, "move");
        if (es_cp || es_mv) {
            const char *a = l; while (*a && *a != ' ') a++;
            while (*a == ' ') a++;
            static const char *const SUB[] = { "hacer", "lista", "restaura", "estado", "ayuda", 0 };
            int sub = 0; for (int i = 0; SUB[i]; i++) { uint32_t n = tc_largo(SUB[i]); const char *x = SUB[i]; uint32_t j = 0; while (j < n && a[j] == x[j]) j++; if (j == n && (a[n] == ' ' || !a[n])) sub = 1; }
            char ori[256]; uint32_t on = 0; char qt = 0;
            const char *z = a; if (*z == '"' || *z == '\'') qt = *z++;
            while (*z && (qt ? *z != qt : *z != ' ') && on + 1 < sizeof ori) ori[on++] = *z++;
            ori[on] = 0; if (qt && *z == qt) z++;
            int archivo = 0; for (uint32_t i = 0; i < on; i++) if (ori[i] == '.' || ori[i] == '/') archivo = 1;
            while (*z == ' ') z++;
            int sep = (z[0] == 'a' && z[1] == ' ') ? 2 : (z[0] == 'e' && z[1] == 'n' && z[2] == ' ') ? 3 : (z[0] == 'a' && z[1] == 'l' && z[2] == ' ') ? 3 : 0;
            if (!sub && archivo && sep && z[sep]) {
                const char *d = z + sep; while (*d == ' ') d++;
                int det = (d[0] == 'l' && d[1] == 'a' && d[2] == ' ') ? 3 : 0;        /* "a la carpeta X" */
                d += det; if (d[0] == 'c' && d[1] == 'a' && d[2] == 'r' && d[3] == 'p' && d[4] == 'e' && d[5] == 't' && d[6] == 'a' && d[7] == ' ') d += 8;
                tce_pon(out, cap, &q, es_cp ? "cp " : "mv ", 4);
                { int esp = 0; for (uint32_t i = 0; i < on; i++) if (ori[i] == ' ') esp = 1; if (esp) tce_pon(out, cap, &q, "\"", 2); tce_pon(out, cap, &q, ori, 250); if (esp) tce_pon(out, cap, &q, "\"", 2); }
                tce_pon(out, cap, &q, " ", 2); tce_pon(out, cap, &q, d, 250);
                if (q && out[q - 1] != '/') tce_pon(out, cap, &q, "/", 2);           /* "a Fotos": a la carpeta (no renombrar) */
                tce_pon(nota, ncap, &nq, es_cp ? "copiar archivos es cp en SOMA" : "mover archivos es mv en SOMA", 80);
                return 1;
            }
        }
    }
    const char *resto = l; while (*resto && *resto != ' ') resto++;      /* el resto, tal cual (con mayusculas) */
    while (*resto == ' ') resto++;
    if (tcv_eq(w, "date") && resto[0] == '+') {                          /* SOMA_687_UNIX2: "date +%A %e de %B": el formato no es una frase */
        tce_pon(out, cap, &q, "hora ", 8); tce_pon(out, cap, &q, resto, 200);
        tce_pon(nota, ncap, &nq, "date es hora en SOMA", 40);
        return 1;
    }
    static const char *const ART[] = { "a", "al", "en", "de", "del", "el", "la", "los", "las", "un", "una", "para", "con", "mis", "mi", "todo", "todos", 0 };
    for (const char *z = r; *z; ) {                                     /* con articulos o preposiciones: es una frase */
        while (*z == ' ') z++;
        char p2[16]; uint32_t j = 0; while (*z && *z != ' ' && j + 1 < sizeof p2) p2[j++] = *z++;
        p2[j] = 0; while (*z && *z != ' ') z++;
        for (int i = 0; ART[i]; i++) { const char *a = ART[i], *b = p2; while (*a && *a == *b) { a++; b++; } if (!*a && !*b) return 0; }
    }
    static const char *const W[][3] = {   /* palabra, orden de SOMA, "otro sistema" (para la nota) */
        { "dir", "ls", "Windows" }, { "ll", "ls", 0 }, { "la", "ls", 0 }, { "type", "cat", "Windows" }, { "more", "cat", 0 }, { "less", "cat", 0 },
        { "copy", "cp", "Windows" }, { "copiar", "cp", 0 }, { "move", "mv", "Windows" }, { "mover", "mv", 0 }, { "mueve", "mv", 0 },
        { "ren", "mv", "Windows" }, { "rename", "mv", 0 }, { "renombrar", "mv", 0 }, { "renombra", "mv", 0 },
        { "del", "rm", "Windows" }, { "erase", "rm", "Windows" }, { "borrar", "rm", 0 }, { "borra", "rm", 0 }, { "eliminar", "rm", 0 }, { "elimina", "rm", 0 },
        { "md", "mkdir", "Windows" }, { "rd", "rmdir", "Windows" }, { "chdir", "cd", 0 },
        { "abre", "abrir", 0 }, { "open", "abrir", "macOS" }, { "start", "abrir", "Windows" }, { "xdg-open", "abrir", "Linux" },
        { "ver", "cat", 0 }, { "mostrar", "cat", 0 }, { "muestra", "cat", 0 }, { "leer", "cat", 0 }, { "lee", "cat", 0 },
        { "top", "monitor", 0 }, { "htop", "monitor", 0 }, { "free", "ram", 0 }, { "tasklist", "ps", "Windows" },
        { "man", "help", 0 }, { "info", "help", 0 }, { "which", "help", 0 }, { "whatis", "help", 0 }, { "whereis", "help", 0 }, { "apropos", "help", 0 },
        { "ipconfig", "red", "Windows" }, { "ifconfig", "red", 0 }, { "ip", "red", 0 }, { "date", "hora", 0 }, { "fecha", "hora", 0 },
        { 0, 0, 0 } };
    if (!*resto) {                                                       /* sin nada detras, solo las que tienen sentido solas */
        static const char *const SOLAS[] = { "dir", "ll", "la", "top", "htop", "free", "tasklist", "ipconfig", "ifconfig", "ip", "date", "fecha", "man", 0 };
        int vale = 0; for (int i = 0; SOLAS[i]; i++) { const char *a = SOLAS[i], *b = w; while (*a && *a == *b) { a++; b++; } if (!*a && !*b) vale = 1; }
        if (!vale) return 0;
    }
    if ((w[0] == 's' && w[1] == 'u' && w[2] == 'd' && w[3] == 'o' && !w[4]) || (w[0] == 'd' && w[1] == 'o' && w[2] == 'a' && w[3] == 's' && !w[4])) {
        if (!*resto) return 0;
        tce_pon(out, cap, &q, resto, 250);
        tce_pon(nota, ncap, &nq, "en SOMA no hace falta sudo: eres el due\303\261o del equipo", 80);
        return 1;
    }
    for (int i = 0; W[i][0]; i++) {
        const char *a = W[i][0], *b = w; while (*a && *a == *b) { a++; b++; }
        if (*a || *b) continue;
        const char *dest = W[i][1];
        if (dest[0] == 'c' && dest[1] == 'a' && dest[2] == 't' && !dest[3] && *resto) {   /* "ver foto.jpg": abrir; "ver nota.txt": cat */
            const char *e = 0; for (const char *z = resto; *z && *z != ' '; z++) if (*z == '.') e = z + 1;
            static const char *const TXT[] = { "txt", "md", "csv", "log", "json", "conf", "ini", "c", "h", "py", "js", "html", "css", "soma", "sh", 0 };
            int texto = !e;
            for (int t = 0; e && TXT[t]; t++) { const char *x = TXT[t], *y = e; while (*x && (*y | 32) == *x) { x++; y++; } if (!*x && (!*y || *y == ' ')) texto = 1; }
            if (!texto) dest = "abrir";
        }
        tce_pon(out, cap, &q, dest, 20);
        if (*resto) { tce_pon(out, cap, &q, " ", 1); tce_pon(out, cap, &q, resto, 250); }
        tce_pon(nota, ncap, &nq, w, 30); tce_pon(nota, ncap, &nq, W[i][2] ? " (de " : "", 5); if (W[i][2]) { tce_pon(nota, ncap, &nq, W[i][2], 20); tce_pon(nota, ncap, &nq, ")", 1); }
        tce_pon(nota, ncap, &nq, " es ", 4); tce_pon(nota, ncap, &nq, dest, 20); tce_pon(nota, ncap, &nq, " en SOMA", 8);
        return 1;
    }
    return 0;
}

/* SOMA_669_UNIX */
static int tu_eq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return !*a && !*b; }
int tc_unix(const char *linea, char *out, uint32_t cap)
{
    char tk[16][200]; int n = 0; uint32_t q = 0;
    if (!out || !cap) return 0;
    out[0] = 0;
    if (!linea) return 0;
    for (const char *p = linea; *p && n < 16; ) {                         /* trocea (las comillas se conservan) */
        while (*p == ' ') p++;
        if (!*p) break;
        uint32_t k = 0; char qt = 0;
        while (*p && (qt || *p != ' ') && k + 1 < sizeof tk[0]) { if (*p == '"' || *p == '\'') { if (!qt) qt = *p; else if (qt == *p) qt = 0; } tk[n][k++] = *p++; }
        tk[n][k] = 0; n++;
        while (*p && *p != ' ') p++;
    }
    if (!n) return 0;
    for (int i = 0; i < n; i++) if (tk[i][0] == '|' || tk[i][0] == ';' || (tk[i][0] == '&' && tk[i][1] == '&')) return 0;
    const char *o = tk[0];
#define PON(s) tce_pon(out, cap, &q, (s), 250)
    if (tu_eq(o, "find")) {
        const char *dir = ".", *pat = 0; const char *tipo = 0; int hay = 0;
        for (int i = 1; i < n; i++) {
            if (tu_eq(tk[i], "-name") || tu_eq(tk[i], "-iname")) { if (i + 1 < n) pat = tk[++i]; hay = 1; }
            else if (tu_eq(tk[i], "-type")) { if (i + 1 < n) { i++; tipo = tk[i][0] == 'd' ? "-d" : "-f"; } hay = 1; }
            else if (tk[i][0] != '-') dir = tk[i];
        }
        if (!hay) return 0;
        PON("listar "); PON(dir);
        if (pat) { PON(" "); const char *z = pat; char pq[200]; uint32_t k = 0; while (*z) { if (*z != '"' && *z != '\'') pq[k++] = *z; z++; } pq[k] = 0; PON(pq); }
        PON(" -r"); if (tipo) { PON(" "); PON(tipo); }
        return 1;
    }
    if (tu_eq(o, "grep")) {
        int r = 0, ii = 0, np = 0; const char *pos[4] = { 0, 0, 0, 0 };
        for (int i = 1; i < n; i++) {
            if (tk[i][0] == '-' && tk[i][1]) { for (const char *z = tk[i] + 1; *z; z++) { if (*z == 'r' || *z == 'R') r = 1; if (*z == 'i') ii = 1; } }
            else if (np < 4) pos[np++] = tk[i];
        }
        if (!r || np < 1) return 0;
        (void)ii;
        PON("contiene "); PON(pos[0]); PON(" "); PON(np > 1 ? pos[1] : ".");
        return 1;
    }
    if (tu_eq(o, "du")) {
        const char *dir = "."; int op = 0;
        for (int i = 1; i < n; i++) { if (tk[i][0] == '-') op = 1; else dir = tk[i]; }
        if (!op && n > 1) return 0;                                       /* du <ruta> tal cual: lo de siempre */
        PON("listar "); PON(dir); PON(" -r -c");
        return 1;
    }
    {   /* quitar opciones que SOMA no tiene (y no cambian el resultado) */
        static const char *const QUITA[][4] = { { "mkdir", "-p", 0, 0 }, { "ls", "-l", "-la", "-al" }, { "ls", "-1", "-lh", "-lt" }, { "rm", "-r", "-R", 0 }, { 0, 0, 0, 0 } };
        int cambio = 0; char tmp[16][200]; int m = 0;
        for (int i = 0; i < n; i++) {
            int fuera = 0;
            for (int t = 0; i && QUITA[t][0]; t++) if (tu_eq(o, QUITA[t][0])) for (int u = 1; u < 4 && QUITA[t][u]; u++) if (tu_eq(tk[i], QUITA[t][u])) fuera = 1;
            if (tu_eq(o, "rm") && (tu_eq(tk[i], "-rf") || tu_eq(tk[i], "-fr"))) { tce_pon(tmp[m], 200, &(uint32_t){0}, "-f", 3); m++; cambio = 1; continue; }
            if ((tu_eq(o, "head") || tu_eq(o, "tail")) && i && tk[i][0] == '-' && tk[i][1] >= '0' && tk[i][1] <= '9') {
                uint32_t z = 0; tce_pon(tmp[m], 200, &z, "-n ", 3); tce_pon(tmp[m], 200, &z, tk[i] + 1, 20); m++; cambio = 1; continue;
            }
            if (fuera) { cambio = 1; continue; }
            uint32_t z = 0; tce_pon(tmp[m], 200, &z, tk[i], 200); m++;
        }
        if (!cambio) return 0;
        for (int i = 0; i < m; i++) { if (i) PON(" "); PON(tmp[i]); }
        return 1;
    }
#undef PON
}
const char *tc_secuencia(const char *l, char *uno, uint32_t cap, int *sep)
{
    char qt = 0; int par = 0; uint32_t i = 0;
    *sep = 0;
    if (!l) { if (cap) uno[0] = 0; return 0; }
    while (*l == ' ') l++;
    for (const char *z = l; *z; z++) if (!qt && z[0] == '|' && z[1] == '|') { uint32_t k = 0; while (l[k] && k + 1 < cap) { uno[k] = l[k]; k++; } uno[k] = 0; return 0; }
    for (; l[i]; i++) {
        char c = l[i];
        if (c == '"' || c == '\'') { if (!qt) qt = c; else if (qt == c) qt = 0; }
        else if (!qt && c == '(') par++;
        else if (!qt && c == ')' && par) par--;
        else if (!qt && !par && c == ';') { *sep = 1; break; }
        else if (!qt && !par && c == '&' && l[i + 1] == '&') { *sep = 2; break; }
    }
    uint32_t n = i; while (n && l[n - 1] == ' ') n--;
    uint32_t k = 0; while (k < n && k + 1 < cap) { uno[k] = l[k]; k++; }
    if (cap) uno[k] = 0;
    if (!*sep) return 0;
    const char *r = l + i + (*sep == 2 ? 2 : 1); while (*r == ' ') r++;
    if (!*r) { *sep = 0; return 0; }
    return r;
}

/* SOMA_671_CONFIRMA */
int tc_peligrosa(const char *orden, char *motivo, uint32_t cap)
{
    uint32_t q = 0;
    if (cap) motivo[0] = 0;
    if (!orden) return 0;
    const char *o = orden; while (*o == ' ') o++;
    static const char *const P[][2] = {
        { "rm ", "lo borra para siempre" }, { "rmdir ", "borra la carpeta" }, { "papelera vacia", "vac\303\255a la Papelera: no se podr\303\241 recuperar" },
        { "fs-format", "formatea el sistema de archivos" }, { "discos formatear", "formatea un disco" }, { "discos borrar", "borra una partici\303\263n" },
        { "sector_write", "escribe directamente en el disco" }, { "copia restaura", "restaura una copia encima de lo que hay" },
        { "rollback", "vuelve el sistema a una instant\303\241nea" }, { "reboot", "reinicia el equipo" }, { "poweroff", "apaga el equipo" },
        { "halt", "detiene el equipo" }, { "kill ", "cierra un programa a la fuerza" }, { "correo envia", "env\303\255a un correo" },
        { 0, 0 } };
    for (int i = 0; P[i][0]; i++) {
        const char *a = P[i][0], *b = o; while (*a && *a == *b) { a++; b++; }
        if (*a) continue;
        if (P[i][0][tc_largo(P[i][0]) - 1] != ' ' && *b && *b != ' ') continue;
        tce_pon(motivo, cap, &q, P[i][1], 120);
        return 1;
    }
    if (o[0] == 'w' && o[1] == 'r' && o[2] == 'i' && o[3] == 't' && o[4] == 'e' && o[5] == ' ') {
        const char *r = o + 6; while (*r == ' ') r++;
        char qt = (*r == '"' || *r == '\'') ? *r++ : 0;
        while (*r && (qt ? *r != qt : *r != ' ') && q + 1 < cap) motivo[q++] = *r++;
        if (cap) motivo[q < cap ? q : cap - 1] = 0;
        return q ? 2 : 0;
    }
    return 0;
}

static int tc_igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
int tc_respuesta_si(const char *l)
{
    static const char *const SI[] = { "s", "si", "s\303\255", "y", "yes", "vale", "ok", "hazlo", "adelante", "claro", "venga", 0 };
    static const char *const NO[] = { "n", "no", "nada", "cancela", "cancelar", "mejor no", "para", "deja", 0 };
    char w[24]; uint32_t k = 0;
    if (!l) return 0;
    while (*l == ' ') l++;
    while (*l && k + 1 < sizeof w) { char c = *l++; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if (c == '!' || c == '.' || c == ',') continue; w[k++] = c; }
    while (k && w[k - 1] == ' ') k--;
    w[k] = 0;
    for (int i = 0; SI[i]; i++) if (tc_igual(w, SI[i])) return 1;
    for (int i = 0; NO[i]; i++) if (tc_igual(w, NO[i])) return -1;
    return 0;
}

/* SOMA_672_DICTADO */
static int tcd_pal(const char *a, uint32_t n, const char *b)          /* la palabra a[0..n) es b, sin mayusculas */
{
    uint32_t i = 0;
    for (; i < n && b[i]; i++) { char c = a[i]; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if (c != b[i]) return 0; }
    return i == n && !b[i];
}
static int tcd_es(const char *a, uint32_t n, const char *const *l) { for (int i = 0; l[i]; i++) if (tcd_pal(a, n, l[i])) return 1; return 0; }
int tc_dictado(const char *in, char *out, uint32_t cap)
{
    static const char *const EXT[] = { "txt", "md", "csv", "pdf", "png", "jpg", "jpeg", "gif", "zip", "tar", "gz", "html", "htm", "py", "c", "h",
                                       "js", "json", "soma", "wav", "mp3", "mp4", "doc", "docx", "xls", "xlsx", "log", "ini", "sh", "smem", 0 };
    static const char *const PUNTO[] = { "punto", 0 };
    static const char *const GUION[] = { "guion", "gui\303\263n", "menos", 0 };
    static const char *const BARRA[] = { "barra", 0 };
    static const char *const ENVIA[] = { "intro", "enter", "envialo", "env\303\255alo", "ejecutalo", "ejec\303\272talo", "dale", 0 };
    /* las palabras */
    const char *w[64]; uint32_t wn[64]; int n = 0;
    if (cap) out[0] = 0;
    if (!in || !cap) return 0;
    for (const char *s = in; *s && n < 64; ) {
        while (*s == ' ' || *s == '\n' || *s == '\t') s++;
        if (!*s) break;
        w[n] = s; while (*s && *s != ' ' && *s != '\n' && *s != '\t') s++;
        wn[n] = (uint32_t)(s - w[n]);
        while (wn[n] && (w[n][wn[n] - 1] == '.' || w[n][wn[n] - 1] == ',' || w[n][wn[n] - 1] == ';' || w[n][wn[n] - 1] == ':')) {
            if (s == w[n] + wn[n] && !*s) { wn[n]--; continue; }               /* el punto final */
            if (w[n][wn[n] - 1] == ',' || w[n][wn[n] - 1] == ';') { wn[n]--; continue; }   /* comas del dictado */
            break;
        }
        if (wn[n]) n++;
    }
    int envia = 0;
    if (n && tcd_es(w[n - 1], wn[n - 1], ENVIA)) { envia = 1; n--; }
    uint32_t q = 0;
    int pegado = 1;                                                       /* la siguiente palabra va sin espacio delante */
    for (int i = 0; i < n; i++) {
        if (i + 1 < n && tcd_es(w[i], wn[i], PUNTO) && i > 0 && tcd_es(w[i + 1], wn[i + 1], EXT)) {   /* "acta punto txt" */
            if (q + 1 < cap) out[q++] = '.';
            pegado = 1; continue;
        }
        if (i + 1 < n && tcd_es(w[i], wn[i], GUION) && wn[i + 1] <= 3) {  /* "guion r" -> "-r" */
            if (!pegado && q + 1 < cap) out[q++] = ' ';
            if (q + 1 < cap) out[q++] = '-';
            pegado = 1; continue;
        }
        if (tcd_es(w[i], wn[i], BARRA)) {                                 /* "Documentos barra clase" -> "Documentos/clase" */
            if (q && out[q - 1] == ' ') q--;
            if (q + 1 < cap) out[q++] = '/';
            pegado = 1; continue;
        }
        if (!pegado && q + 1 < cap) out[q++] = ' ';
        int pdx = (q > 0 && (out[q - 1] == '-' || out[q - 1] == '.'));    /* tras "-" o ".": en minusculas ("-R" no, "-r" si) */
        for (uint32_t k = 0; k < wn[i] && q + 1 < cap; k++) {
            char c = w[i][k];
            if ((i == 0 && k == 0) || pdx) { if (c >= 'A' && c <= 'Z') c = (char)(c + 32); }   /* "Cat" -> "cat" */
            out[q++] = c;
        }
        pegado = 0;
    }
    out[q] = 0;
    return envia;
}

/* SOMA_674_VARIABLES */
static int tcv_letra(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
static int tcv_alnum(char c) { return tcv_letra(c) || (c >= '0' && c <= '9'); }
static int tcv_eq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static void tcv_put(char *o, uint32_t cap, uint32_t *q, const char *s) { while (s && *s && *q + 1 < cap) o[(*q)++] = *s++; if (cap) o[*q < cap ? *q : cap - 1] = 0; }
const char *tc_var_lee(const struct tc_vars *V, const char *nom)
{
    for (int i = 0; V && i < V->n; i++) if (tcv_eq(V->nom[i], nom)) return V->val[i];
    return 0;
}
int tc_var_asigna(struct tc_vars *V, const char *l, char *msg, uint32_t mcap)
{
    uint32_t q = 0; if (mcap) msg[0] = 0;
    if (!V || !l) return 0;
    while (*l == ' ') l++;
    int exp = 0;
    if (l[0] == 'e' && l[1] == 'x' && l[2] == 'p' && l[3] == 'o' && l[4] == 'r' && l[5] == 't' && (l[6] == ' ' || !l[6])) {
        exp = 1; l += 6; while (*l == ' ') l++;
        if (!*l) {                                                       /* export: la lista */
            if (!V->n) tcv_put(msg, mcap, &q, "No hay variables. Se ponen con: X=valor  (y se usan con $X)");
            for (int i = 0; i < V->n; i++) { tcv_put(msg, mcap, &q, V->nom[i]); tcv_put(msg, mcap, &q, "="); tcv_put(msg, mcap, &q, V->val[i]); if (i + 1 < V->n) tcv_put(msg, mcap, &q, "\n"); }
            return 1;
        }
    }
    if (l[0] == 'u' && l[1] == 'n' && l[2] == 's' && l[3] == 'e' && l[4] == 't' && l[5] == ' ') {
        const char *n = l + 6; while (*n == ' ') n++;
        for (int i = 0; i < V->n; i++) if (tcv_eq(V->nom[i], n)) {
            for (int j = i; j + 1 < V->n; j++) { for (int k = 0; k < 24; k++) V->nom[j][k] = V->nom[j + 1][k]; for (int k = 0; k < 200; k++) V->val[j][k] = V->val[j + 1][k]; }
            V->n--; tcv_put(msg, mcap, &q, "Variable borrada."); return 1;
        }
        tcv_put(msg, mcap, &q, "No hab\303\255a ninguna variable con ese nombre."); return 1;
    }
    uint32_t k = 0; while (tcv_alnum(l[k])) k++;
    if (exp && (!tcv_letra(l[0]) || (l[k] != '=' && l[k]) || k >= 24)) { tcv_put(msg, mcap, &q, "As\303\255: export X=valor   (y se usa con $X)"); return 1; }
    if (exp && !l[k]) return 1;                                          /* "export X": en SOMA todas lo estan */
    if (!tcv_letra(l[0])) return 0;
    if (l[k] != '=' || k >= 24) return 0;
    const char *v = l + k + 1;
    char val[200]; uint32_t vq = 0;
    char qt = (*v == '"' || *v == '\'') ? *v++ : 0;
    while (*v && (qt ? *v != qt : *v != ' ') && vq + 1 < sizeof val) val[vq++] = *v++;
    val[vq] = 0;
    if (qt && *v == qt) v++;
    while (*v == ' ') v++;
    if (*v) return 0;                                                    /* "X=1 orden": no es solo una asignacion */
    char nom[24]; for (uint32_t i = 0; i < k; i++) nom[i] = l[i]; nom[k] = 0;
    int i = 0; while (i < V->n && !tcv_eq(V->nom[i], nom)) i++;
    if (i == V->n) { if (V->n >= TC_NVARS) { tcv_put(msg, mcap, &q, "Hay demasiadas variables: borra alguna con unset."); return 1; } V->n++; }
    for (uint32_t j = 0; j <= k; j++) V->nom[i][j] = nom[j];
    for (uint32_t j = 0; j <= vq; j++) V->val[i][j] = val[j];
    (void)exp;
    return 1;
}
int tc_var_expande(const struct tc_vars *V, const char *cwd, const char *in, char *out, uint32_t cap)
{
    uint32_t q = 0; int cambio = 0; char qt = 0;
    if (cap) out[0] = 0;
    if (!in) return 0;
    for (const char *s = in; *s; ) {
        if (*s == '\'' && qt != '"') { qt = qt ? 0 : '\''; if (q + 1 < cap) out[q++] = *s; s++; continue; }
        if (*s == '"' && qt != '\'') { qt = qt ? 0 : '"'; if (q + 1 < cap) out[q++] = *s; s++; continue; }
        if (*s == '$' && qt != '\'' && (tcv_letra(s[1]) || (s[1] == '{' && tcv_letra(s[2])))) {
            int llave = s[1] == '{';
            const char *a = s + 1 + llave; uint32_t k = 0; char nom[24];
            while (tcv_alnum(a[k]) && k + 1 < sizeof nom) { nom[k] = a[k]; k++; }
            nom[k] = 0;
            const char *fin = a + k; if (llave) { if (*fin != '}') { if (q + 1 < cap) out[q++] = *s; s++; continue; } fin++; }
            const char *v = tc_var_lee(V, nom);
            if (!v && tcv_eq(nom, "HOME")) v = "/usuario";
            if (!v && tcv_eq(nom, "PWD")) v = cwd && cwd[0] ? cwd : "/usuario";
            if (!v && tcv_eq(nom, "USER")) v = "soma";
            if (!v) {
                q = 0; tcv_put(out, cap, &q, "La variable "); tcv_put(out, cap, &q, nom);
                tcv_put(out, cap, &q, " no existe. Se pone con: "); tcv_put(out, cap, &q, nom); tcv_put(out, cap, &q, "=valor   (export las lista)");
                return -1;
            }
            tcv_put(out, cap, &q, v); s = fin; cambio = 1; continue;
        }
        if (q + 1 < cap) out[q++] = *s;
        s++;
    }
    out[q < cap ? q : cap - 1] = 0;
    return cambio;
}
/* sustituye $v y ${v} de cuerpo por val (entre comillas si tiene espacios) */
static void tcf_cuerpo(const char *c, uint32_t cn, const char *v, uint32_t vn, const char *val, char *o, uint32_t cap, uint32_t *q)
{
    int esp = 0; for (const char *z = val; *z; z++) if (*z == ' ') esp = 1;
    for (uint32_t i = 0; i < cn; ) {
        if (c[i] == '$') {
            int ll = i + 1 < cn && c[i + 1] == '{';
            uint32_t a = i + 1 + (uint32_t)ll, k = 0;
            while (a + k < cn && k < vn && c[a + k] == v[k]) k++;
            int fin_ok = k == vn && (ll ? (a + k < cn && c[a + k] == '}') : (a + k >= cn || !tcv_alnum(c[a + k])));
            if (fin_ok) {
                int dentro = 0; for (uint32_t z = 0; z < i; z++) if (c[z] == '"') dentro = !dentro;
                if (esp && !dentro) tcv_put(o, cap, q, "\"");
                tcv_put(o, cap, q, val);
                if (esp && !dentro) tcv_put(o, cap, q, "\"");
                i = a + k + (uint32_t)ll; continue;
            }
        }
        if (*q + 1 < cap) { o[(*q)++] = c[i]; o[*q] = 0; }
        i++;
    }
}
int tc_for(const char *l, char *out, uint32_t cap, tc_glob_fn g)
{
    uint32_t q = 0; if (cap) out[0] = 0;
    if (!l) return 0;
    while (*l == ' ') l++;
    if (!(l[0] == 'f' && l[1] == 'o' && l[2] == 'r' && l[3] == ' ')) return 0;
    const char *uso = "As\303\255: for f in *.txt; do cat $f; done   (tambi\303\251n: for n in 1 2 3 ...; for n in {1..5} ...)";
    const char *s = l + 4; while (*s == ' ') s++;
    char v[24]; uint32_t vn = 0; while (tcv_alnum(*s) && vn + 1 < sizeof v) v[vn++] = *s++;
    v[vn] = 0;
    while (*s == ' ') s++;
    if (!vn || !(s[0] == 'i' && s[1] == 'n' && s[2] == ' ')) { tcv_put(out, cap, &q, uso); return -1; }
    s += 3;
    /* la lista, hasta "; do" o " do " */
    const char *d = s; while (*d && !((d[0] == ';' || d[0] == ' ') && d[1] == ' ' && d[2] == 'd' && d[3] == 'o' && d[4] == ' ') && !(d[0] == ';' && d[1] == 'd' && d[2] == 'o' && d[3] == ' ')) d++;
    if (!*d) { tcv_put(out, cap, &q, uso); return -1; }
    const char *lista = s; uint32_t ln = (uint32_t)(d - s);
    while (*d == ';' || *d == ' ') d++;
    d += 2; while (*d == ' ') d++;
    const char *cu = d;
    const char *e = cu + tc_largo(cu);
    while (e > cu && (e[-1] == ' ')) e--;
    if (!(e - cu >= 4 && e[-4] == 'd' && e[-3] == 'o' && e[-2] == 'n' && e[-1] == 'e')) { tcv_put(out, cap, &q, uso); return -1; }
    e -= 4; while (e > cu && (e[-1] == ' ' || e[-1] == ';')) e--;
    uint32_t cn = (uint32_t)(e - cu);
    if (!cn) { tcv_put(out, cap, &q, uso); return -1; }
    /* los elementos */
    static char items[4096]; uint32_t iq = 0; items[0] = 0;
    for (uint32_t i = 0; i < ln; ) {
        while (i < ln && lista[i] == ' ') i++;
        if (i >= ln) break;
        char it[256]; uint32_t k = 0; char qt = 0;
        if (lista[i] == '"' || lista[i] == '\'') qt = lista[i++];
        while (i < ln && (qt ? lista[i] != qt : lista[i] != ' ') && k + 1 < sizeof it) it[k++] = lista[i++];
        it[k] = 0; if (qt && i < ln) i++;
        int glob = 0; for (uint32_t z = 0; z < k; z++) if (it[z] == '*' || it[z] == '?') glob = 1;
        int a = 0, b = 0, rango = 0;
        if (!qt && it[0] == '{') {                                       /* {1..5} */
            const char *z = it + 1; int na = 0; while (*z >= '0' && *z <= '9') { a = a * 10 + (*z++ - '0'); na = 1; }
            if (na && z[0] == '.' && z[1] == '.') { z += 2; int nb = 0; while (*z >= '0' && *z <= '9') { b = b * 10 + (*z++ - '0'); nb = 1; } if (nb && *z == '}' && !z[1]) rango = 1; }
        }
        if (rango) {
            int paso = a <= b ? 1 : -1;
            for (int n = a; ; n += paso) {
                char t[12]; int tl = 0, x = n; char r[12]; int rl = 0; if (!x) r[rl++] = '0'; while (x) { r[rl++] = (char)('0' + x % 10); x /= 10; }
                while (rl) t[tl++] = r[--rl];
                t[tl] = 0; tcv_put(items, sizeof items, &iq, t); tcv_put(items, sizeof items, &iq, "\n");
                if (n == b) break;
            }
        } else if (glob && !qt && g) {
            char gl[2048]; gl[0] = 0;
            if (g(it, gl, sizeof gl) > 0) { tcv_put(items, sizeof items, &iq, gl); if (iq && items[iq - 1] != '\n') tcv_put(items, sizeof items, &iq, "\n"); }
        } else { tcv_put(items, sizeof items, &iq, it); tcv_put(items, sizeof items, &iq, "\n"); }
    }
    if (!items[0]) { tcv_put(out, cap, &q, "No hay nada con lo que repetirlo (ning\303\272n archivo se llama as\303\255)."); return -1; }
    int n = 0;
    for (const char *z = items; *z && n < 100; n++) {
        const char *f = z; while (*f && *f != '\n') f++;
        char val[256]; uint32_t k = 0; while (z < f && k + 1 < sizeof val) val[k++] = *z++;
        val[k] = 0; z = *f ? f + 1 : f;
        if (n) tcv_put(out, cap, &q, " ; ");
        tcf_cuerpo(cu, cn, v, vn, val, out, cap, &q);
    }
    return 1;
}
int tc_shell_no(const char *l, char *out, uint32_t cap)
{
    uint32_t q = 0; if (cap) out[0] = 0;
    if (!l) return 0;
    while (*l == ' ') l++;
    static const char *const P[][2] = {
        { "while ", "SOMA no tiene while (es de bash). Para repetir con varios archivos: for f in *.txt; do cat $f; done" },
        { "until ", "SOMA no tiene until (es de bash). Para repetir: for n in {1..5}; do ...; done" },
        { "if ", "SOMA no tiene if (es de bash). Encadena con && (lo de detr\303\241s solo si lo de delante va bien), o p\303\255deselo a SOMA con una frase" },
        { "case ", "SOMA no tiene case (es de bash): p\303\255deselo a SOMA con una frase" },
        { "function ", "En SOMA no hay funciones de bash; para guardar varias \303\263rdenes con un nombre: alias X 'orden1; orden2'" },
        { "source ", "SOMA no lee guiones de bash; para guardar varias \303\263rdenes con un nombre: alias X 'orden1; orden2'" },
        { 0, 0 } };
    for (int i = 0; P[i][0]; i++) { const char *a = P[i][0], *b = l; while (*a && *a == *b) { a++; b++; } if (!*a) { tcv_put(out, cap, &q, P[i][1]); return 1; } }
    char qt = 0;
    for (const char *z = l; *z; z++) {
        if (*z == '\'') qt = qt ? 0 : '\'';
        if (qt) continue;
        if ((z[0] == '$' && z[1] == '(') || z[0] == '`') { tcv_put(out, cap, &q, "SOMA no ejecuta \303\263rdenes dentro de otras ($(...) o `...`). Usa una tuber\303\255a (orden1 | orden2) o una variable: X=valor"); return 1; }
        if (z[0] == '(' && z[1] == ')' && z[2] == ' ' && z[3] == '{') { tcv_put(out, cap, &q, "En SOMA no hay funciones de bash; para guardar varias \303\263rdenes con un nombre: alias X 'orden1; orden2'"); return 1; }
    }
    return 0;
}

/* SOMA_676_INTERMEDIO */
int tc_redir_ruta(const char *cwd, const char *linea, char *out, uint32_t cap)
{
    uint32_t q = 0; if (cap) out[0] = 0;
    if (!linea || !cwd || !cwd[0]) return 0;
    char qt = 0; const char *gt = 0;
    for (const char *z = linea; *z; z++) {
        if (*z == '"' || *z == '\'') { if (!qt) qt = *z; else if (qt == *z) qt = 0; continue; }
        if (!qt && *z == '>' && z > linea && z[-1] == ' ') { gt = z; break; }
    }
    if (!gt) return 0;
    const char *f = gt + 1; if (*f == '>') f++;
    if (*f != ' ') return 0;
    while (*f == ' ') f++;
    if (!*f || *f == '/' || *f == '"' || *f == '\'') return 0;
    for (const char *z = linea; z < f; z++) if (q + 1 < cap) out[q++] = *z;
    out[q < cap ? q : cap - 1] = 0;
    char tok[256]; uint32_t k = 0; const char *e = f; while (*e && *e != ' ' && k + 1 < sizeof tok) tok[k++] = *e++;
    tok[k] = 0;
    char abs[600]; tc_ruta(cwd, tok, abs, sizeof abs);
    tcv_put(out, cap, &q, abs); tcv_put(out, cap, &q, e);
    return 1;
}
int tc_glob_secuencia(const char *linea, char *out, uint32_t cap, tc_glob_fn g)
{
    uint32_t q = 0; if (cap) out[0] = 0;
    if (!linea || !g) return 0;
    while (*linea == ' ') linea++;
    static const char *const ORD[] = { "grep", "cat", "head", "tail", "wc", 0 };
    int es = 0; for (int i = 0; ORD[i]; i++) { uint32_t n = tc_largo(ORD[i]); uint32_t j = 0; while (j < n && linea[j] == ORD[i][j]) j++; if (j == n && linea[n] == ' ') es = 1; }
    if (!es) return 0;
    for (const char *z = linea; *z; z++) if (*z == '|' || *z == '>' || *z == ';' || *z == '&') return 0;
    /* el ultimo argumento sin comillas con * o ? */
    const char *ga = 0, *ge = 0; char qt = 0;
    for (const char *z = linea; *z; ) {
        while (*z == ' ') z++;
        if (!*z) break;
        if (*z == '"' || *z == '\'') { qt = *z++; while (*z && *z != qt) z++; if (*z) z++; continue; }
        const char *a = z; int glob = 0; while (*z && *z != ' ') { if (*z == '*' || *z == '?') glob = 1; z++; }
        if (glob && a != linea) { ga = a; ge = z; }
    }
    if (!ga) return 0;
    char pat[256]; uint32_t k = 0; for (const char *z = ga; z < ge && k + 1 < sizeof pat; z++) pat[k++] = *z;
    pat[k] = 0;
    static char lista[4096]; lista[0] = 0;
    if (g(pat, lista, sizeof lista) <= 0) { tcv_put(out, cap, &q, "Ning\303\272n archivo se llama as\303\255: "); tcv_put(out, cap, &q, pat); return -1; }
    int n = 0;
    for (const char *z = lista; *z && n < 100; n++) {
        const char *f = z; while (*f && *f != '\n') f++;
        if (n) tcv_put(out, cap, &q, " ; ");
        for (const char *x = linea; x < ga && q + 1 < cap; x++) out[q++] = *x;
        int esp = 0; for (const char *x = z; x < f; x++) if (*x == ' ') esp = 1;
        if (esp && q + 1 < cap) out[q++] = '"';
        while (z < f && q + 1 < cap) out[q++] = *z++;
        if (esp && q + 1 < cap) out[q++] = '"';
        out[q < cap ? q : cap - 1] = 0;
        tcv_put(out, cap, &q, ge);
        z = *f ? f + 1 : f;
    }
    return 1;
}

/* SOMA_677_EXPERTO */
static void tx_put(char *o, uint32_t cap, uint32_t *q, const char *s, uint32_t n) { for (uint32_t i = 0; i < n && *q + 1 < cap; i++) o[(*q)++] = s[i]; if (cap) o[*q < cap ? *q : cap - 1] = 0; }
static int tx_num(const char **s) { int v = 0, hay = 0; while (**s >= '0' && **s <= '9') { v = v * 10 + (**s - '0'); (*s)++; hay = 1; } return hay ? v : -1; }
/* "1,3", "2-", "-3", "1-2,5": 1 si n entra */
static int tx_en_lista(const char *l, int n)
{
    const char *s = l;
    while (*s) {
        int a = tx_num(&s), b = a;
        if (*s == '-') { s++; b = tx_num(&s); if (a < 0) a = 1; if (b < 0) b = 1 << 30; }
        if (a < 0) return 0;
        if (n >= a && n <= b) return 1;
        if (*s == ',') s++; else if (*s) return 0;
    }
    return 0;
}
int tc_cut(const char *txt, char delim, const char *campos, int por_letras, char *out, uint32_t cap)
{
    uint32_t q = 0; if (cap) out[0] = 0;
    if (!campos || !campos[0] || !((campos[0] >= '0' && campos[0] <= '9') || campos[0] == '-')) { tcv_put(out, cap, &q, "As\303\255: cut -d, -f1,3 archivo   (o -c1-10: las letras)"); return -1; }
    if (!delim) delim = '\t';
    for (const char *l = txt ? txt : ""; *l; ) {
        const char *e = l; while (*e && *e != '\n') e++;
        if (por_letras) { int n = 1; for (const char *z = l; z < e; z++) { if (((uint8_t)*z & 0xC0) != 0x80 && z != l) n++; if (tx_en_lista(campos, n)) tx_put(out, cap, &q, z, 1); } }
        else {
            int hay = 0; for (const char *z = l; z < e; z++) if (*z == delim) hay = 1;
            if (!hay) tx_put(out, cap, &q, l, (uint32_t)(e - l));        /* sin el separador: la linea entera (como cut) */
            else {
                int n = 1, prim = 1; const char *a = l;
                for (const char *z = l; ; z++) {
                    if (z == e || *z == delim) {
                        if (tx_en_lista(campos, n)) { if (!prim) tx_put(out, cap, &q, &delim, 1); tx_put(out, cap, &q, a, (uint32_t)(z - a)); prim = 0; }
                        n++; a = z + 1;
                        if (z == e) break;
                    }
                }
            }
        }
        tx_put(out, cap, &q, "\n", 1);
        l = *e ? e + 1 : e;
    }
    return 0;
}
static int tx_busca(const char *h, uint32_t hn, const char *n, uint32_t nn, uint32_t desde)
{
    if (!nn) return -1;
    for (uint32_t i = desde; i + nn <= hn; i++) { uint32_t k = 0; while (k < nn && h[i + k] == n[k]) k++; if (k == nn) return (int)i; }
    return -1;
}
int tc_sed(const char *txt, const char *expr, char *out, uint32_t cap)
{
    uint32_t q = 0; if (cap) out[0] = 0;
    const char *uso = "As\303\255: sed 's/viejo/nuevo/' archivo   (g al final: todas las veces; '3d': borra la l\303\255nea 3; '/x/d': las que tienen x)";
    if (!expr) { tcv_put(out, cap, &q, uso); return -1; }
    int borrar_n = -1; char pat[200], rep[200]; uint32_t pn = 0, rn = 0; int glob = 0, borrar_pat = 0;
    const char *e = expr;
    if (e[0] == 's' && e[1] && e[1] != ' ') {
        char d = e[1]; e += 2;
        while (*e && *e != d && pn + 1 < sizeof pat) { if (*e == '\\' && e[1] == d) e++; pat[pn++] = *e++; }
        if (*e != d) { tcv_put(out, cap, &q, uso); return -1; }
        e++;
        while (*e && *e != d && rn + 1 < sizeof rep) { if (*e == '\\' && e[1] == d) e++; rep[rn++] = *e++; }
        if (*e != d) { tcv_put(out, cap, &q, uso); return -1; }
        e++; if (*e == 'g') { glob = 1; e++; }
        if (*e || !pn) { tcv_put(out, cap, &q, uso); return -1; }
    } else if (e[0] >= '0' && e[0] <= '9') { borrar_n = tx_num(&e); if (*e != 'd' || e[1]) { tcv_put(out, cap, &q, uso); return -1; } }
    else if (e[0] == '/') { e++; while (*e && *e != '/' && pn + 1 < sizeof pat) pat[pn++] = *e++; if (*e != '/' || e[1] != 'd' || e[2] || !pn) { tcv_put(out, cap, &q, uso); return -1; } borrar_pat = 1; }
    else { tcv_put(out, cap, &q, uso); return -1; }
    int n = 0;
    for (const char *l = txt ? txt : ""; *l; ) {
        const char *f = l; while (*f && *f != '\n') f++;
        uint32_t ln = (uint32_t)(f - l); n++;
        if (borrar_n == n || (borrar_pat && tx_busca(l, ln, pat, pn, 0) >= 0)) { l = *f ? f + 1 : f; continue; }
        if (borrar_n < 0 && !borrar_pat) {
            uint32_t i = 0; int hecho = 0;
            for (;;) {
                int at = (glob || !hecho) ? tx_busca(l, ln, pat, pn, i) : -1;
                if (at < 0) { tx_put(out, cap, &q, l + i, ln - i); break; }
                tx_put(out, cap, &q, l + i, (uint32_t)at - i);
                for (uint32_t k = 0; k < rn; k++) { if (rep[k] == '&') tx_put(out, cap, &q, pat, pn); else tx_put(out, cap, &q, rep + k, 1); }
                i = (uint32_t)at + pn; hecho = 1;
            }
        } else tx_put(out, cap, &q, l, ln);
        tx_put(out, cap, &q, "\n", 1);
        l = *f ? f + 1 : f;
    }
    return 0;
}
int tc_awk(const char *txt, const char *prog, char fs, char *out, uint32_t cap)
{
    uint32_t q = 0; if (cap) out[0] = 0;
    const char *uso = "SOMA entiende awk sencillo: awk '{print $1, $3}' archivo   ($NF la \303\272ltima, NR el n\303\272mero de l\303\255nea, -F, el separador, '/x/ {print $2}' solo las que tienen x)";
    if (!prog) { tcv_put(out, cap, &q, uso); return -1; }
    const char *p = prog; while (*p == ' ') p++;
    char filtro[120]; uint32_t fn = 0;
    if (*p == '/') { p++; while (*p && *p != '/' && fn + 1 < sizeof filtro) filtro[fn++] = *p++; if (*p != '/') { tcv_put(out, cap, &q, uso); return -1; } p++; while (*p == ' ') p++; }
    filtro[fn] = 0;
    /* lo que se imprime: lista de "$N", "$NF", "NR", "$0" o "texto" */
    char items[16][64]; int ni = 0;
    if (!*p) { tcv_put(items[ni++], 64, &(uint32_t){0}, "$0"); }
    else {
        if (*p != '{') { tcv_put(out, cap, &q, uso); return -1; }
        p++; while (*p == ' ') p++;
        if (!(p[0] == 'p' && p[1] == 'r' && p[2] == 'i' && p[3] == 'n' && p[4] == 't')) { tcv_put(out, cap, &q, uso); return -1; }
        p += 5;
        for (;;) {
            while (*p == ' ' || *p == ',') p++;
            if (*p == '}' || !*p) break;
            if (ni >= 16) break;
            uint32_t k = 0;
            if (*p == '"') { p++; items[ni][k++] = '"'; while (*p && *p != '"' && k + 1 < 64) items[ni][k++] = *p++; if (*p == '"') p++; }
            else while (*p && *p != ' ' && *p != ',' && *p != '}' && k + 1 < 64) items[ni][k++] = *p++;
            items[ni][k] = 0;
            if (!(items[ni][0] == '"' || items[ni][0] == '$' || (items[ni][0] == 'N' && items[ni][1] == 'R' && !items[ni][2]))) { q = 0; tcv_put(out, cap, &q, uso); return -1; }
            ni++;
        }
        if (*p != '}') { tcv_put(out, cap, &q, uso); return -1; }
        if (!ni) tcv_put(items[ni++], 64, &(uint32_t){0}, "$0");
    }
    int nr = 0;
    for (const char *l = txt ? txt : ""; *l; ) {
        const char *e = l; while (*e && *e != '\n') e++;
        uint32_t ln = (uint32_t)(e - l); nr++;
        if (fn && tx_busca(l, ln, filtro, fn, 0) < 0) { l = *e ? e + 1 : e; continue; }
        /* los campos */
        const char *fa[64]; uint32_t fl[64]; int nf = 0;
        for (const char *z = l; z < e && nf < 64; ) {
            if (!fs) { while (z < e && (*z == ' ' || *z == '\t')) z++; if (z >= e) break; fa[nf] = z; while (z < e && *z != ' ' && *z != '\t') z++; fl[nf] = (uint32_t)(z - fa[nf]); nf++; }
            else { fa[nf] = z; while (z < e && *z != fs) z++; fl[nf] = (uint32_t)(z - fa[nf]); nf++; if (z < e) { z++; if (z == e) { fa[nf] = z; fl[nf] = 0; nf++; } } }
        }
        for (int i = 0; i < ni; i++) {
            if (i && items[i - 1][0] != '"' && items[i][0] != '"') tx_put(out, cap, &q, " ", 1);
            const char *it = items[i];
            if (it[0] == '"') { tcv_put(out, cap, &q, it + 1); continue; }
            if (it[0] == 'N') { char t[12]; int tl = 0, x = nr; char r[12]; int rl = 0; while (x) { r[rl++] = (char)('0' + x % 10); x /= 10; } while (rl) t[tl++] = r[--rl]; tx_put(out, cap, &q, t, (uint32_t)tl); continue; }
            int k;
            if (it[1] == 'N' && it[2] == 'F') k = nf;
            else { const char *z = it + 1; k = tx_num(&z); if (k < 0 || *z) { q = 0; tcv_put(out, cap, &q, uso); return -1; } }
            if (k == 0) tx_put(out, cap, &q, l, ln);
            else if (k <= nf) tx_put(out, cap, &q, fa[k - 1], fl[k - 1]);
        }
        tx_put(out, cap, &q, "\n", 1);
        l = *e ? e + 1 : e;
    }
    return 0;
}
static uint32_t tx_conjunto(const char *s, char *o, uint32_t cap)       /* "a-z" -> "abc...z" */
{
    uint32_t n = 0;
    for (; s && *s && n + 1 < cap; s++) {
        if (s[1] == '-' && s[2]) { for (int c = (unsigned char)s[0]; c <= (unsigned char)s[2] && n + 1 < cap; c++) o[n++] = (char)c; s += 2; }
        else if (s[0] == '\\' && s[1] == 'n') { o[n++] = '\n'; s++; }
        else o[n++] = *s;
    }
    o[n] = 0; return n;
}
int tc_tr(const char *txt, const char *s1, const char *s2, int borrar, char *out, uint32_t cap)
{
    uint32_t q = 0; if (cap) out[0] = 0;
    char a[260], b[260]; uint32_t an = tx_conjunto(s1, a, sizeof a), bn = tx_conjunto(s2, b, sizeof b);
    if (!an || (!borrar && !bn)) { tcv_put(out, cap, &q, "As\303\255: tr a-z A-Z   (o tr -d '0-9' para quitar; con una tuber\303\255a: cat x | tr a-z A-Z)"); return -1; }
    for (const char *z = txt ? txt : ""; *z; z++) {
        int i = -1; for (uint32_t k = 0; k < an; k++) if (a[k] == *z) { i = (int)k; break; }
        if (i < 0) tx_put(out, cap, &q, z, 1);
        else if (!borrar) tx_put(out, cap, &q, &b[(uint32_t)i < bn ? (uint32_t)i : bn - 1], 1);
    }
    return 0;
}
int tc_seq(const char *args, char *out, uint32_t cap)
{
    uint32_t q = 0; if (cap) out[0] = 0;
    int v[3], n = 0; const char *s = args ? args : "";
    while (*s && n < 3) {
        while (*s == ' ') s++;
        if (!*s) break;
        int neg = *s == '-'; if (neg) s++;
        int x = tx_num(&s); if (x < 0 || (*s && *s != ' ')) { n = -1; break; }
        v[n++] = neg ? -x : x;
    }
    if (n <= 0) { tcv_put(out, cap, &q, "As\303\255: seq 5   (1 a 5)   seq 2 8   seq 0 5 50 (de 5 en 5)"); return -1; }
    int a = n == 1 ? 1 : v[0], paso = n == 3 ? v[1] : 1, b = v[n - 1];
    if (!paso) paso = 1;
    for (int i = 0, x = a; i < 10000 && (paso > 0 ? x <= b : x >= b); i++, x += paso) {
        char t[16]; int tl = 0; int y = x < 0 ? -x : x; char r[12]; int rl = 0; if (!y) r[rl++] = '0'; while (y) { r[rl++] = (char)('0' + y % 10); y /= 10; }
        if (x < 0) t[tl++] = '-';
        while (rl) t[tl++] = r[--rl];
        t[tl++] = '\n'; tx_put(out, cap, &q, t, (uint32_t)tl);
    }
    return 0;
}

/* SOMA_683_EDICION */
static int te_cont(char c) { return ((uint8_t)c & 0xC0) == 0x80; }
static int te_palabra(char c) { return c != ' ' && c != '/' && c != '\t'; }
static void te_quita(char *l, uint32_t *len, uint32_t a, uint32_t b)          /* quita [a, b) */
{
    if (b <= a) return;
    for (uint32_t i = b; i <= *len; i++) l[a + i - b] = l[i];
    *len -= b - a;
}
int tc_edita(char *l, uint32_t cap, uint32_t *len, uint32_t *pos, int op, char *corte, uint32_t ccap)
{
    if (!l || !len || !pos) return 0;
    uint32_t n = *len, p = *pos > n ? n : *pos;
    switch (op) {
    case TCE_IZQ: if (!p) return 0; p--; while (p && te_cont(l[p])) p--; *pos = p; return 1;
    case TCE_DER: if (p >= n) return 0; p++; while (p < n && te_cont(l[p])) p++; *pos = p; return 1;
    case TCE_PAL_IZQ: { uint32_t o = p; while (p && !te_palabra(l[p - 1])) p--; while (p && te_palabra(l[p - 1])) p--; *pos = p; return p != o; }
    case TCE_PAL_DER: { uint32_t o = p; while (p < n && !te_palabra(l[p])) p++; while (p < n && te_palabra(l[p])) p++; *pos = p; return p != o; }
    case TCE_INICIO: *pos = 0; return p != 0;
    case TCE_FIN: *pos = n; return p != n;
    case TCE_BORRA_ATRAS: { if (!p) return 0; uint32_t a = p - 1; while (a && te_cont(l[a])) a--; te_quita(l, len, a, p); *pos = a; return 1; }
    case TCE_BORRA_DELANTE: { if (p >= n) return 0; uint32_t b = p + 1; while (b < n && te_cont(l[b])) b++; te_quita(l, len, p, b); *pos = p; return 1; }
    case TCE_CORTA_INICIO: case TCE_CORTA_FIN: case TCE_CORTA_PALABRA: {
        uint32_t a = p, b = p;
        if (op == TCE_CORTA_INICIO) a = 0;
        else if (op == TCE_CORTA_FIN) b = n;
        else { while (a && l[a - 1] == ' ') a--; while (a && l[a - 1] != ' ') a--; }   /* Ctrl+W: la palabra de detras (hasta un espacio) */
        if (b <= a) return 0;
        if (corte && ccap) { uint32_t k = 0; for (uint32_t i = a; i < b && k + 1 < ccap; i++) corte[k++] = l[i]; corte[k] = 0; }
        te_quita(l, len, a, b); *pos = a; return 1;
    }
    case TCE_PEGA: {
        if (!corte || !corte[0]) return 0;
        uint32_t m = 0; while (corte[m]) m++;
        if (n + m + 1 > cap) return 0;
        for (uint32_t i = n + 1; i-- > p; ) l[i + m] = l[i];
        for (uint32_t i = 0; i < m; i++) l[p + i] = corte[i];
        *len = n + m; *pos = p + m; return 1;
    }
    }
    return 0;
}
int tc_bang(const char *l, const char *ant, char *out, uint32_t cap)
{
    uint32_t q = 0; int hay = 0; char qt = 0;
    if (cap) out[0] = 0;
    if (!l || !ant || !ant[0]) return 0;
    /* el ultimo argumento de la anterior (con sus comillas si las tiene) */
    const char *ua = ant, *ue = ant; char aq = 0;
    for (const char *z = ant; *z; ) {
        while (*z == ' ') z++;
        if (!*z) break;
        const char *a = z;
        if (*z == '"' || *z == '\'') { aq = *z++; while (*z && *z != aq) z++; if (*z) z++; }
        else while (*z && *z != ' ') z++;
        ua = a; ue = z;
    }
    for (const char *z = l; *z; z++) {
        if (*z == '\'' ) { qt = qt ? 0 : '\''; }
        if (!qt && z[0] == '!' && z[1] == '$') { for (const char *x = ua; x < ue && q + 1 < cap; x++) out[q++] = *x; z++; hay = 1; continue; }
        if (q + 1 < cap) out[q++] = *z;
    }
    if (cap) out[q < cap ? q : cap - 1] = 0;
    return hay;
}

/* SOMA_684_PARECIDO */
static char tp_min(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
static int tp_igual(const char *a, uint32_t an, const char *b)          /* sin mayusculas */
{
    uint32_t i = 0; for (; i < an && b[i]; i++) if (tp_min(a[i]) != tp_min(b[i])) return 0;
    return i == an && !b[i];
}
/* el nombre de dir mas parecido a [a, a+an); -1 si ninguno */
static int tp_mejor(const struct al_ent *e, int n, const char *a, uint32_t an)
{
    char q[128]; uint32_t k = 0; for (; k < an && k + 1 < sizeof q; k++) q[k] = tp_min(a[k]);
    q[k] = 0;
    int mejor = -1, md = 99, empate = 0;
    int max = an <= 4 ? 1 : an <= 9 ? 2 : 3;
    for (int i = 0; i < n; i++) {
        if (e[i].nombre[0] == '.') continue;
        char nm[128]; uint32_t j = 0; for (; e[i].nombre[j] && j + 1 < sizeof nm; j++) nm[j] = tp_min(e[i].nombre[j]);
        nm[j] = 0;
        int d = tc_distancia(q, nm, max);
        if (d > max) {                                                   /* "Descarga" -> "Descargas": un prefijo largo tambien vale */
            uint32_t p = 0; while (q[p] && q[p] == nm[p]) p++;
            if (!q[p] && an >= 4) d = max; else continue;
        }
        if (d < md) { md = d; mejor = i; empate = 0; } else if (d == md) empate = 1;
    }
    return empate ? -1 : mejor;
}
int tc_ruta_parecida(const char *linea, const char *cwd, al_lee_fn lee, void *ctx, struct al_ent *ents, int max_ents, char *out, uint32_t cap)
{
    uint32_t q = 0; int cambio = 0;
    if (cap) out[0] = 0;
    if (!linea || !lee || !ents) return 0;
    const char *s = linea; while (*s == ' ') s++;
    const char *c0 = s; while (*s && *s != ' ') s++;
    {   /* solo las ordenes que reciben rutas; grep, sed y awk: el primero es el patron */
        static const char *const OR[] = { "cd", "ls", "cat", "head", "tail", "wc", "cp", "mv", "rm", "rmdir", "abrir", "listar", "nano", "edit",
                                          "stat", "du", "tree", "grep", "sed", "awk", "cut", "sort", "uniq", "comprimir", "extraer", "ver", 0 };
        int ok = 0; for (int i = 0; OR[i]; i++) if (tp_igual(c0, (uint32_t)(s - c0), OR[i])) ok = 1;
        if (!ok) return 0;
    }
    int salta = (s - c0 == 4 && c0[0] == 'g') || (s - c0 == 3 && (c0[0] == 's' || c0[0] == 'a'));   /* grep / sed / awk */
    tx_put(out, cap, &q, c0, (uint32_t)(s - c0));
    while (*s) {
        while (*s == ' ') { tx_put(out, cap, &q, " ", 1); s++; }
        if (!*s) break;
        char qt = 0; if (*s == '"' || *s == '\'') qt = *s++;
        const char *a = s; while (*s && (qt ? *s != qt : *s != ' ')) s++;
        uint32_t an = (uint32_t)(s - a);
        if (qt) tx_put(out, cap, &q, &qt, 1);
        int ruta = an && a[0] != '-' && !(an > 4 && a[0] == 'h' && a[1] == 't' && a[2] == 't' && a[3] == 'p');
        if (ruta && salta) { ruta = 0; salta = 0; }                       /* el patron de grep/sed/awk */
        if (!ruta) tx_put(out, cap, &q, a, an);
        else {
            /* se recorre parte a parte desde la carpeta de partida */
            char dir[512]; uint32_t dn = 0;
            const char *p = a, *fin = a + an;
            if (*p == '/') { dir[0] = 0; dn = 0; }
            else if (*p == '~') { tcv_put(dir, sizeof dir, &dn, "/usuario"); }
            else tcv_put(dir, sizeof dir, &dn, cwd && cwd[0] ? cwd : "/usuario");
            int vivo = 1;
            while (p < fin) {
                const char *e = p; while (e < fin && *e != '/') e++;
                uint32_t pn = (uint32_t)(e - p);
                if (!pn || (pn == 1 && p[0] == '~') || (pn == 1 && p[0] == '.') || (pn == 2 && p[0] == '.' && p[1] == '.')) {
                    tx_put(out, cap, &q, p, pn);
                    if (pn == 2) { while (dn > 1 && dir[dn - 1] != '/') dn--; if (dn > 1) dn--; dir[dn] = 0; }
                    else if (pn == 1 && p[0] == '~') { dn = 0; tcv_put(dir, sizeof dir, &dn, "/usuario"); }
                } else if (!vivo) tx_put(out, cap, &q, p, pn);
                else {
                    int n = lee(ctx, dn ? dir : "/", ents, max_ents), hay = -1;
                    for (int i = 0; i < n; i++) if (tp_igual(p, pn, ents[i].nombre)) { hay = i; break; }
                    if (hay < 0) { hay = tp_mejor(ents, n < 0 ? 0 : n, p, pn); if (hay >= 0) cambio = 1; }
                    if (hay < 0) { tx_put(out, cap, &q, p, pn); vivo = 0; }
                    else {
                        const char *nm = hay >= 0 && !tp_igual(p, pn, ents[hay].nombre) ? ents[hay].nombre : 0;
                        if (nm) tcv_put(out, cap, &q, nm); else tx_put(out, cap, &q, p, pn);
                        if (dn == 0 || dir[dn - 1] != '/') tcv_put(dir, sizeof dir, &dn, "/");
                        tcv_put(dir, sizeof dir, &dn, ents[hay].nombre);
                        if (!ents[hay].carpeta) vivo = 0;
                    }
                }
                if (e < fin) tx_put(out, cap, &q, "/", 1);
                p = e + 1;
                if (e >= fin) break;
            }
        }
        if (qt) { tx_put(out, cap, &q, &qt, 1); if (*s == qt) s++; }
    }
    return cambio;
}

/* SOMA_685_COLORES */
static int tl_ext(const char *a, uint32_t n, const char *const *l)
{
    uint32_t p = n; while (p && a[p - 1] != '.') p--;
    if (!p || p == n) return 0;
    for (int i = 0; l[i]; i++) if (tp_igual(a + p, n - p, l[i])) return 1;
    return 0;
}
int tc_colorea_ls(const char *l, char *out, uint32_t cap)
{
    uint32_t q = 0; if (cap) out[0] = 0;
    if (!l) return 0;
    if (l[0] == 'T' && l[1] == 'o' && l[2] == 't' && l[3] == 'a' && l[4] == 'l' && l[5] == ':') {
        tcv_put(out, cap, &q, "\033[1;30m"); tcv_put(out, cap, &q, l); tcv_put(out, cap, &q, "\033[0m"); return 1;
    }
    if (l[0] != ' ' || l[1] != ' ' || l[2] == ' ' || !l[2]) return 0;
    /* "  nombre<2+ espacios>carpeta" o "  nombre<2+ espacios>123 B" (el nombre puede tener espacios sueltos) */
    const char *nb = l + 2, *ne = 0, *c = 0;
    for (const char *z = nb; *z; z++) if (z[0] == ' ' && z[1] == ' ') { ne = z; c = z; while (*c == ' ') c++; break; }
    if (!ne || !*c) return 0;
    int carpeta = 0;
    { const char *k = c; if (k[0] == 'c' && k[1] == 'a' && k[2] == 'r' && k[3] == 'p' && k[4] == 'e' && k[5] == 't' && k[6] == 'a' && !k[7]) carpeta = 1;
      else { if (!(*k >= '0' && *k <= '9')) return 0; while ((*k >= '0' && *k <= '9') || *k == ',' || *k == '.') k++;
             if (*k != ' ') return 0;
             k++;
             if (!(k[0] == 'B' || ((k[0] == 'K' || k[0] == 'M' || k[0] == 'G' || k[0] == 'T') && k[1] == 'B'))) return 0; } }
    uint32_t nn = (uint32_t)(ne - nb);
    if (nn && nb[nn - 1] == '/') carpeta = 1;
    static const char *const ZIP[] = { "zip", "tar", "gz", "tgz", "7z", "rar", "bz2", "xz", 0 };
    static const char *const IMG[] = { "png", "jpg", "jpeg", "gif", "bmp", "webp", "svg", "ico", 0 };
    static const char *const MED[] = { "mp3", "wav", "ogg", "flac", "m4a", "mp4", "webm", "avi", "mkv", "mov", 0 };
    static const char *const PRG[] = { "soma", "sh", "py", "js", "c", "h", "elf", 0 };
    const char *col = carpeta ? "\033[1;34m" : tl_ext(nb, nn, ZIP) ? "\033[1;31m" : (tl_ext(nb, nn, IMG) || tl_ext(nb, nn, MED)) ? "\033[1;35m"
                    : tl_ext(nb, nn, PRG) ? "\033[1;32m" : 0;
    tcv_put(out, cap, &q, "  ");
    if (col) tcv_put(out, cap, &q, col);
    tx_put(out, cap, &q, nb, nn);
    if (col) tcv_put(out, cap, &q, "\033[0m");
    tx_put(out, cap, &q, ne, (uint32_t)(c - ne));
    tcv_put(out, cap, &q, "\033[1;30m"); tcv_put(out, cap, &q, c); tcv_put(out, cap, &q, "\033[0m");
    return 1;
}

/* SOMA_686_SUBORDENES */
static int ts_letra(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || ((uint8_t)c >= 0x80) || c == '-' || c == '_'; }
int tc_subordenes(const char *nombre, const char *texto, char (*out)[24], int max)
{
    if (!nombre || !texto || !max) return 0;
    uint32_t nl = tl(nombre);
    /* desde "<nombre> " en el texto */
    const char *ini = 0;
    for (const char *z = texto; *z; z++) {
        if (z == texto || !ts_letra(z[-1])) {
            uint32_t k = 0; while (k < nl && z[k] == nombre[k]) k++;      /* tal cual (la orden va en minusculas; "Papelera de..." no) */
            if (k == nl && (z[nl] == ' ')) { ini = z + nl; break; }
        }
    }
    if (!ini) return 0;
    int barras = 0; for (const char *z = ini; *z; z++) if (*z == '|') barras++;
    if (!barras) return 0;
    int n = 0;
    for (const char *z = ini; *z && n < max; ) {
        while (*z == ' ' || *z == '[') z++;
        const char *a = z; while (*z && ts_letra(*z)) z++;
        uint32_t k = (uint32_t)(z - a);
        if (k >= 2 && k < 24 && *a != '-' && (*z == ' ' || *z == '|' || *z == ']' || !*z)) {
            int rep = 0; for (int i = 0; i < n; i++) if (tp_igual(a, k, out[i])) rep = 1;
            if (!rep && !tp_igual(a, k, nombre)) { for (uint32_t i = 0; i < k; i++) out[n][i] = a[i]; out[n][k] = 0; n++; }
        }
        while (*z && *z != '|') z++;                                      /* lo demas del tramo: argumentos */
        if (*z == '|') z++;
    }
    return n >= 2 ? n : 0;                                                /* una sola suele ser un ejemplo, no una suborden */
}
int tc_completa_sub(const char *linea, char (*subs)[24], int n, char *nueva, uint32_t ncap, char *lista, uint32_t lcap)
{
    uint32_t p = 0, lp = 0;
    if (ncap) nueva[0] = 0;
    if (lcap) lista[0] = 0;
    if (!linea || n <= 0) return 0;
    const char *s = linea; while (*s == ' ') s++;
    const char *e = s; while (*e && *e != ' ') e++;
    if (*e != ' ') return 0;                                              /* aun se escribe la orden */
    const char *pal = e; while (*pal == ' ') pal++;
    for (const char *z = pal; *z; z++) if (*z == ' ' || *z == '/' || *z == '.') return 0;   /* solo el primer argumento, sin ruta */
    uint32_t pl = tl(pal);
    int m[64], k = 0;
    for (int i = 0; i < n && k < 64; i++) { uint32_t j = 0; while (j < pl && tp_min(subs[i][j]) == tp_min(pal[j])) j++; if (j == pl) m[k++] = i; }
    if (!k) return 0;
    uint32_t c = tl(subs[m[0]]); for (int i = 1; i < k; i++) { uint32_t x = tc_comun(subs[m[0]], subs[m[i]], c); if (x < c) c = x; }
    tput(nueva, ncap, &p, linea, (uint32_t)(pal - linea)); tput(nueva, ncap, &p, subs[m[0]], c < pl ? pl : c);
    if (c < pl) { p = 0; tput(nueva, ncap, &p, linea, tl(linea)); }
    if (k == 1) { tputs(nueva, ncap, &p, " "); return 1; }
    for (int i = 0; i < k; i++) { if (lp) tputs(lista, lcap, &lp, "  "); tputs(lista, lcap, &lp, subs[m[i]]); }
    return c > pl ? 1 : 2;
}

/* SOMA_687_UNIX2 */
static void tfe_num(char *o, uint32_t cap, uint32_t *q, int v, int ancho, char rel)
{
    char t[12]; int n = 0; if (v < 0) v = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < 11);
    while (n < ancho) t[n++] = rel;
    while (n) tx_put(o, cap, q, &t[--n], 1);
}
int tc_fecha(const char *f, int y, int mo, int d, int h, int mi, int s, char *out, uint32_t cap)
{
    static const char *const DIA[] = { "domingo", "lunes", "martes", "mi\303\251rcoles", "jueves", "viernes", "s\303\241bado" };
    static const char *const MES[] = { "enero", "febrero", "marzo", "abril", "mayo", "junio", "julio", "agosto", "septiembre", "octubre", "noviembre", "diciembre" };
    static const int AC[] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
    uint32_t q = 0; if (cap) out[0] = 0;
    if (!f) return 0;
    if (*f == '+') f++;
    if (mo < 1 || mo > 12) mo = 1;
    int bis = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
    int yd = AC[mo - 1] + d + (mo > 2 && bis);
    int yy = mo < 3 ? y - 1 : y;                                          /* dia de la semana (Sakamoto) */
    static const int T[] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
    int wd = (yy + yy / 4 - yy / 100 + yy / 400 + T[mo - 1] + d) % 7;
    for (; *f; f++) {
        if (*f != '%' || !f[1]) { tx_put(out, cap, &q, f, 1); continue; }
        f++;
        switch (*f) {
        case 'Y': tfe_num(out, cap, &q, y, 4, '0'); break;
        case 'y': tfe_num(out, cap, &q, y % 100, 2, '0'); break;
        case 'm': tfe_num(out, cap, &q, mo, 2, '0'); break;
        case 'd': tfe_num(out, cap, &q, d, 2, '0'); break;
        case 'e': tfe_num(out, cap, &q, d, 2, ' '); break;
        case 'H': tfe_num(out, cap, &q, h, 2, '0'); break;
        case 'M': tfe_num(out, cap, &q, mi, 2, '0'); break;
        case 'S': tfe_num(out, cap, &q, s, 2, '0'); break;
        case 'j': tfe_num(out, cap, &q, yd, 3, '0'); break;
        case 'A': tcv_put(out, cap, &q, DIA[wd]); break;
        case 'a': tx_put(out, cap, &q, DIA[wd], 3); break;
        case 'B': tcv_put(out, cap, &q, MES[mo - 1]); break;
        case 'b': tx_put(out, cap, &q, MES[mo - 1], 3); break;
        case 'F': tfe_num(out, cap, &q, y, 4, '0'); tx_put(out, cap, &q, "-", 1); tfe_num(out, cap, &q, mo, 2, '0'); tx_put(out, cap, &q, "-", 1); tfe_num(out, cap, &q, d, 2, '0'); break;
        case 'T': tfe_num(out, cap, &q, h, 2, '0'); tx_put(out, cap, &q, ":", 1); tfe_num(out, cap, &q, mi, 2, '0'); tx_put(out, cap, &q, ":", 1); tfe_num(out, cap, &q, s, 2, '0'); break;
        case 'D': tfe_num(out, cap, &q, d, 2, '0'); tx_put(out, cap, &q, "/", 1); tfe_num(out, cap, &q, mo, 2, '0'); tx_put(out, cap, &q, "/", 1); tfe_num(out, cap, &q, y % 100, 2, '0'); break;
        case '%': tx_put(out, cap, &q, "%", 1); break;
        default: tx_put(out, cap, &q, f - 1, 2); break;
        }
    }
    return 1;
}

/* SOMA_688_SORT */
static const char *ts_campo(const char *l, int k, char sep)
{
    if (k <= 1) { if (!sep) while (*l == ' ' || *l == '\t') l++; return l; }
    int n = 1;
    if (sep) { while (*l && n < k) { if (*l == sep) n++; l++; } return l; }
    while (*l == ' ' || *l == '\t') l++;
    while (*l && n < k) {
        while (*l && *l != ' ' && *l != '\t') l++;
        while (*l == ' ' || *l == '\t') l++;
        n++;
    }
    return l;
}
static long long ts_num(const char *s, int *hay)
{
    while (*s == ' ') s++;
    int neg = 0; if (*s == '-') { neg = 1; s++; } else if (*s == '+') s++;
    long long v = 0; *hay = 0;
    while (*s >= '0' && *s <= '9') { v = v * 10 + (*s - '0'); s++; *hay = 1; if (v > 100000000000000LL) break; }
    return neg ? -v : v;
}
int tc_sort_compara(const char *a, const char *b, int k, char sep, int numerico, int sin_may)
{
    const char *x = ts_campo(a ? a : "", k, sep), *y = ts_campo(b ? b : "", k, sep);
    if (numerico) {
        int ha, hb; long long p = ts_num(x, &ha), q = ts_num(y, &hb);
        if (ha != hb) return ha ? 1 : -1;                                 /* sin numero, delante (como sort -n) */
        if (p != q) return p < q ? -1 : 1;
    }
    while (*x && *y) {
        char c = *x, d = *y;
        if (sin_may) { if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if (d >= 'A' && d <= 'Z') d = (char)(d + 32); }
        if (c != d) return (unsigned char)c < (unsigned char)d ? -1 : 1;
        x++; y++;
    }
    return *x ? 1 : *y ? -1 : 0;
}
