/* SOMA_1439_NEOGEO_BUSCA: que hay en el programa y donde (incluido en neo_est.c): funciones, estructuras y sus campos, enumerados, constantes, variables, etiquetas del
 * ensamblador y lo de dentro de cada funcion. Sale de leer el texto linea a linea, sin compilar: vale tambien con el programa a medias. Se rehace al cambiar un archivo */
enum { SI_FUN = 1, SI_STRUCT, SI_ENUM, SI_CONST, SI_VAR, SI_CAMPO, SI_LOCAL, SI_PARAM, SI_ETQ };
struct simb { char n[40], due[40]; uint8_t que, arch, seguro; int l, l2; uint32_t p, tp, tl, fp, fl; };   /* due: su funcion o su estructura. p: donde esta el nombre; tp: su tipo (o lo que se le da: seguro 0);
                                                                                                         * fp: lo que se ensena de el, hasta el final de la firma. l2: donde acaba la funcion */
#define IX_ARCH 100
static struct simb *g_ix; static int g_nix, g_cix; static char g_ixf[IX_ARCH][96]; static int g_nixf; static uint32_t g_ix_ver; static uint8_t g_ixv[IX_ARCH];   /* g_ixv: entra en el programa: es del juego, o lo importa alguien que entra */
static int id_c(char c) { uint8_t u = (uint8_t)c; return (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9') || u == '_' || u >= 0x80; }
static int id_ini(char c) { return id_c(c) && !cifra(c); }
static int es_id(const char *p, uint32_t n, const char *q) { uint32_t i = 0; while (i < n && q[i] && q[i] == p[i]) i++; return i == n && !q[i]; }
static const char *const NS_CLAVE[] = { "if", "elif", "else", "while", "for", "in", "break", "continue", "return", "match", "case", "pass", "and", "or", "not", "is", "asm", "def", "struct", "enum", "const", "extern", "import", "from", "include", "global",
    "i8", "u8", "i16", "u16", "i32", "u32", "fix", "bool", "ptr", "func", "str", "True", "False", "None", "range", "abs", "min", "max", "len", "sizeof", "int", "bits", "de_bits", "alto", "bajo", "ord", "color", "sen", "cos", "raiz", "imagen", "letras", "paleta",
    "archivo", "voz", "voz_b", "ancho", "altura", "casillas", "tamano", "existe", "banco", 0 };
static int es_clave(const char *p, uint32_t n) { for (int i = 0; NS_CLAVE[i]; i++) if (es_id(p, n, NS_CLAVE[i])) return i + 1; return 0; }
static int acaba_en(const char *s, const char *f) { uint32_t a = sl(s), b = sl(f); return a >= b && igual(s + a - b, f); }

/* ---- las palabras del programa, sin las de los comentarios ni las de los textos */
struct lex { const char *t; uint32_t n, p; int as, en, sang, ini; };      /* as: un .asm entero; en: dentro de un bloque asm: de NeoScript, que empieza en la sangria sang */
static void lex_abre(struct lex *x, const char *t, uint32_t n, int as) { x->t = t; x->n = n; x->p = 0; x->as = as; x->en = 0; x->sang = 0; x->ini = 1; }
static int lex_id(struct lex *x, uint32_t *a, uint32_t *b)
{
    const char *t = x->t; uint32_t n = x->n, p = x->p;
    while (p < n) {
        if (x->ini && !x->as) {
            uint32_t q = p; while (q < n && (t[q] == ' ' || t[q] == '\t')) q++; int s = (int)(q - p); x->ini = 0;
            if (q < n && t[q] != '\n' && t[q] != '\r') { if (x->en && s <= x->sang) x->en = 0; if (!x->en && q + 4 <= n && empieza(t + q, "asm:")) { x->en = 1; x->sang = s; while (p < n && t[p] != '\n') p++; continue; } }
        }
        char c = t[p]; int as = x->as || x->en; x->ini = 0;
        if (c == '\n') { x->ini = 1; p++; continue; }
        if (c == (as ? ';' : '#')) { while (p < n && t[p] != '\n') p++; continue; }
        if (c == '"' || c == '\'') { p++; while (p < n && t[p] != c && t[p] != '\n') { if (!as && t[p] == '\\' && p + 1 < n && t[p + 1] != '\n') p++; p++; } if (p < n && t[p] == c) p++; continue; }
        if (cifra(c) || c == '$') { p++; while (p < n && id_c(t[p])) p++; continue; }
        if (id_ini(c)) { *a = p; while (p < n && id_c(t[p])) p++; *b = p; x->p = p; return 1; }
        p++;
    }
    x->p = p; return 0;
}
static struct simb *ix_mas(const char *n, uint32_t k, int que, int arch, int l, uint32_t p)
{
    if (!k || k >= 40) return 0;
    if (g_nix == g_cix) { int c = g_cix ? g_cix * 2 : 1024; if (c > 65536) return 0; struct simb *q = (struct simb *)kmalloc(sizeof *q * (size_t)c); if (!q) return 0; if (g_ix) { memcpy(q, g_ix, sizeof *q * (size_t)g_nix); kfree(g_ix); } g_ix = q; g_cix = c; }
    struct simb *s = &g_ix[g_nix++]; memset(s, 0, sizeof *s); memcpy(s->n, n, k); s->que = (uint8_t)que; s->arch = (uint8_t)arch; s->l = l; s->p = p; return s;
}
/* de p, hasta la coma o el fin de su linea que no este dentro de un parentesis (o la que cierra) */
static uint32_t hasta_coma(const char *t, uint32_t p, uint32_t e) { int d = 0; for (; p < e; p++) { char c = t[p]; if (c == '(' || c == '[') d++; else if (c == ')' || c == ']') { if (!d) break; d--; } else if (!d && (c == ',' || c == '#')) break; } return p; }
static uint32_t blancos(const char *t, uint32_t p, uint32_t e) { while (p < e && (t[p] == ' ' || t[p] == '\t' || t[p] == '\r' || t[p] == '\n')) p++; return p; }
/* "a: tipo = valor, b: tipo" de una funcion o de una estructura */
static void ix_lista(const char *t, uint32_t p, uint32_t e, int que, int arch, int l, const char *due)
{
    while (p < e) {
        p = blancos(t, p, e); uint32_t a = p; while (p < e && id_c(t[p])) p++; uint32_t b = p, z = hasta_coma(t, p, e); p = blancos(t, p, z); struct simb *s = b > a && id_ini(t[a]) ? ix_mas(t + a, b - a, que, arch, l, a) : 0;
        if (s) { cpy(s->due, due, sizeof s->due); s->fp = a; s->fl = z - a; s->seguro = 1; if (p < z && t[p] == ':') { s->tp = blancos(t, p + 1, z); s->tl = z - s->tp; } }
        p = z; if (p >= e || t[p] != ',') { if (p < e && t[p] == '#') { while (p < e && t[p] != '\n') p++; continue; } if (p >= e || t[p] == ')' || t[p] == ']') break; } p++;
    }
}
/* lo que se estrena en un trozo de una linea de dentro de una funcion: "x = ...", "x: tipo = ..." y "for x in ..." */
static void ix_dentro(const char *t, uint32_t p, uint32_t e, int arch, int l, const char *due)
{
    for (int v = 0; v < 6; v++) {
        p = blancos(t, p, e); uint32_t a = p; if (p >= e || !id_ini(t[p])) return;
        while (p < e && id_c(t[p])) p++;
        uint32_t b = p; int k = es_clave(t + a, b - a);
        if (k && es_id(t + a, b - a, "for")) {
            a = blancos(t, p, e); p = a; while (p < e && id_c(t[p])) p++;
            { uint32_t c = blancos(t, p, e); if (c < e && t[c] == ',') { struct simb *i = ix_mas(t + a, p - a, SI_LOCAL, arch, l, a); if (i) { cpy(i->due, due, sizeof i->due); i->fp = a; i->fl = p - a; } a = blancos(t, c + 1, e); p = a; while (p < e && id_c(t[p])) p++; } }   /* for i, b in enumerate(balas) */
            struct simb *s = ix_mas(t + a, p - a, SI_LOCAL, arch, l, a); b = blancos(t, p, e); if (s) { cpy(s->due, due, sizeof s->due); s->fp = a; uint32_t z = b; int d = 0; while (z < e && !(t[z] == ':' && !d) && t[z] != '#') { d += t[z] == '(' || t[z] == '['; d -= t[z] == ')' || t[z] == ']'; z++; } s->fl = z - a; if (b + 3 < z && t[b] == 'i' && t[b + 1] == 'n') { s->tp = blancos(t, b + 2, z); if (empieza(t + s->tp, "enumerate(")) s->tp += 10; s->tl = z - s->tp; s->seguro = 2; } } }
        else if (!k) {
            uint32_t q = blancos(t, p, e); int tipo = q < e && t[q] == ':', da = q + 1 < e && t[q] == '=' && t[q + 1] != '='; if (!tipo && !da) return;
            struct simb *s = ix_mas(t + a, b - a, SI_LOCAL, arch, l, a); if (!s) return;
            cpy(s->due, due, sizeof s->due); s->tp = blancos(t, q + 1, e); uint32_t z = hasta_coma(t, s->tp, e); s->tl = z - s->tp; s->seguro = (uint8_t)tipo; s->fp = a; s->fl = z - a; return;
        }
        /* "if x: y = 3": lo de detras de los dos puntos */
        int d = 0; while (p < e && !(t[p] == ':' && !d)) { char c = t[p]; if (c == '#') return; if (c == '"') { p++; while (p < e && t[p] != '"') p++; } d += c == '(' || c == '['; d -= c == ')' || c == ']'; p++; } if (p >= e) return; p++;
    }
}
static void ix_ns(const char *t, uint32_t n, int arch)
{
    uint32_t p = 0; int l = 0, ctx = 0, sang = 0, fun = -1; char due[40]; due[0] = 0;   /* ctx: 0 fuera, 1 una funcion, 2 una estructura, 3 un enumerado, 4 ensamblador de fuera, 5 de dentro de una funcion */
    while (p < n) {
        uint32_t e = p; l++; while (e < n && t[e] != '\n') e++; uint32_t s = p, sig = e < n ? e + 1 : e; while (s < e && (t[s] == ' ' || t[s] == '\t')) s++; int in = (int)(s - p); p = sig;
        if (s >= e || t[s] == '\r' || (t[s] == '#' && ctx < 4)) continue;
        if (ctx == 5 && in <= sang) ctx = 1;
        if (!in) { if (fun >= 0) g_ix[fun].l2 = l - 1; fun = -1; ctx = 0; due[0] = 0; }
        if (ctx == 4 || ctx == 5) { uint32_t q = s; while (q < e && id_c(t[q])) q++; if (q > s && q < e && t[q] == ':' && id_ini(t[s])) { struct simb *z = ix_mas(t + s, q - s, SI_ETQ, arch, l, s); if (z) { z->fp = s; z->fl = q - s; } } continue; }
        if (empieza(t + s, "asm:")) { ctx = in ? 5 : 4; sang = in; continue; }
        if (ctx == 1) { ix_dentro(t, s, e, arch, l, due); continue; }
        if (ctx == 2) { ix_lista(t, s, e, SI_CAMPO, arch, l, due); continue; }
        if (ctx == 3) { ix_lista(t, s, e, SI_CONST, arch, l, due); continue; }
        if (in || t[s] == '@') continue;
        uint32_t q = s; if (empieza(t + q, "extern ")) q = blancos(t, q + 7, e);
        if (empieza(t + q, "def ")) {
            uint32_t a = blancos(t, q + 4, e), b = a; while (b < e && id_c(t[b])) b++; int g = g_nix; struct simb *z = ix_mas(t + a, b - a, SI_FUN, arch, l, a); if (!z) continue;
            memcpy(due, z->n, sizeof due); z->fp = a; z->l2 = l; uint32_t c = blancos(t, b, e), f = c; if (c < n && t[c] == '(') { int d = 0; for (f = c; f < n; f++) { if (t[f] == '(' || t[f] == '[') d++; else if ((t[f] == ')' || t[f] == ']') && !--d) break; } ix_lista(t, c + 1, f, SI_PARAM, arch, l, due); f++; }
            z = &g_ix[g]; uint32_t w = f; while (w < n && t[w] != ':' && t[w] != '\n') w++; { uint32_t y = blancos(t, f, w); if (y + 2 < w && t[y] == '-' && t[y + 1] == '>') { z->tp = blancos(t, y + 2, w); z->tl = w - z->tp; z->seguro = 1; } } z->fl = w - a; if (q == s) { ctx = 1; fun = g; } while (e < f && e < n) { e++; if (t[e - 1] == '\n') l++; } while (e < n && t[e] != '\n') e++; if (e + 1 > p) p = e < n ? e + 1 : e;
            if (w < e && q == s) ix_dentro(t, w + 1, e, arch, l, due);
            continue;
        }
        if (empieza(t + q, "struct ") || empieza(t + q, "enum")) {
            int st = t[q] == 's'; uint32_t a = blancos(t, q + (st ? 7 : 4), e), b = a; while (b < e && id_c(t[b])) b++; if (b > a) { struct simb *z = ix_mas(t + a, b - a, st ? SI_STRUCT : SI_ENUM, arch, l, a); if (z) { memcpy(due, z->n, sizeof due); z->fp = s; z->fl = b - s; } }
            ctx = st ? 2 : 3; while (b < e && t[b] != ':') b++; if (b < e) ix_lista(t, b + 1, e, st ? SI_CAMPO : SI_CONST, arch, l, due); continue;
        }
        if (empieza(t + q, "const ")) q = blancos(t, q + 6, e);
        uint32_t b = q; while (b < e && id_c(t[b])) b++; if (b == q || !id_ini(t[q]) || es_clave(t + q, b - q)) continue;
        uint32_t c = blancos(t, b, e); int tipo = c < e && t[c] == ':', da = c + 1 < e && t[c] == '=' && t[c + 1] != '='; if (!tipo && !da) continue;
        uint32_t w = blancos(t, c + 1, e), z = hasta_coma(t, w, e); int may = 1; for (uint32_t i = q; i < b; i++) if (t[i] >= 'a' && t[i] <= 'z') may = 0;
        struct simb *y = ix_mas(t + q, b - q, may || empieza(t + w, "const ") || q != s ? SI_CONST : SI_VAR, arch, l, q); if (y) { y->tp = w; uint32_t v = w; int d = 0; while (v < z && !(tipo && !d && t[v] == '=')) { d += t[v] == '['; d -= t[v] == ']'; v++; } y->tl = (tipo ? v : z) - w; y->seguro = (uint8_t)tipo; y->fp = q; y->fl = (z - q > 90 ? 90 : z - q); }
    }
    if (fun >= 0) g_ix[fun].l2 = l;
}
static void ix_asm(const char *t, uint32_t n, int arch)
{
    int l = 0; for (uint32_t p = 0; p < n; ) { uint32_t e = p, a = p; l++; while (e < n && t[e] != '\n') e++; while (p < e && id_c(t[p])) p++; if (p > a && id_ini(t[a])) { uint32_t q = p; while (q < e && (t[q] == ' ' || t[q] == '\t')) q++; int eq = q > p && (empieza(t + q, "equ ") || empieza(t + q, "equ\t") || t[q] == '='); if ((p < e && t[p] == ':') || eq) { struct simb *z = ix_mas(t + a, p - a, eq ? SI_CONST : SI_ETQ, arch, l, a); if (z) { z->fp = a; z->fl = eq ? (e - a > 90 ? 90 : e - a) : p - a; } } } p = e < n ? e + 1 : e; }
}
static void ix_uno(const char *dir, const char *f) { if (g_nixf >= IX_ARCH) return; cpy(g_ixf[g_nixf], dir, 96); cat(g_ixf[g_nixf++], f, 96); }
/* al dia. Las de una funcion que se llaman como una variable de fuera son la de fuera, salvo que lleven su tipo puesto */
static void ix_haz(void)
{
    uint32_t v = 7; g_nixf = 0; for (int i = 0; i < g_ncod; i++) ix_uno("codigo/", g_cod[i]); for (int i = 0; i < g_nmot; i++) ix_uno("motor/", g_mot[i]);
    for (int i = 0; i < g_nixf; i++) { struct fich *f = fi(g_ixf[i]); v = v * 31 + (f ? f->ver : 0) + 1; }
    if (v == g_ix_ver) return;
    g_ix_ver = v; g_nix = 0; for (int i = 0; i < g_nixf; i++) { struct fich *f = fi(g_ixf[i]); if (!f) continue; if (acaba_en(g_ixf[i], ".asm")) ix_asm((const char *)f->d, f->n, i); else ix_ns((const char *)f->d, f->n, i); }
    if (g_desm) { memset(g_ixv, 1, sizeof g_ixv); return; }
    for (int i = 0; i < g_nixf; i++) g_ixv[i] = empieza(g_ixf[i], "codigo/") || acaba_en(g_ixf[i], ".asm");
    for (int v = 0, mas = 1; mas && v < 12; v++) { mas = 0; for (int i = 0; i < g_nixf; i++) { if (g_ixv[i] != 1) continue; g_ixv[i] = 2; struct fich *f = fi(g_ixf[i]); if (!f) continue; for (const char *p = (const char *)f->d; *p; ) { if (empieza(p, "import ") || empieza(p, "from ")) { p = salta(p + (p[0] == 'i' ? 7 : 5)); while (id_ini(*p)) { char r[96] = "motor/"; uint32_t k = 6; while (id_c(*p) && k + 4 < sizeof r) r[k++] = *p++; r[k] = 0; cat(r, ".ns", sizeof r); for (int j = 0; j < g_nixf; j++) if (!g_ixv[j] && igual(g_ixf[j], r)) g_ixv[j] = 1, mas = 1; p = salta(p); if (*p == ',') p = salta(p + 1); else break; } } while (*p && *p != '\n') p++; if (*p) p++; } } }
    int k = 0; for (int i = 0; i < g_nix; i++) { struct simb *s = &g_ix[i]; int fuera = 0; if (s->que == SI_LOCAL) { if (s->seguro != 1) for (int j = 0; j < g_nix && !fuera; j++) fuera = g_ix[j].que == SI_VAR && igual(g_ix[j].n, s->n); for (int j = k - 1; j >= 0 && !fuera && g_ix[j].que >= SI_LOCAL && g_ix[j].arch == s->arch && igual(g_ix[j].due, s->due); j--) fuera = igual(g_ix[j].n, s->n); } if (!fuera) { if (k != i) g_ix[k] = *s; k++; } }
    g_nix = k;
}
static int ix_arch(const char *r) { for (int i = 0; i < g_nixf; i++) if (igual(g_ixf[i], r)) return i; return -1; }
static int ix_linea(const char *t, uint32_t p)                             /* sigue desde la de la vez anterior, si va por delante en el mismo texto */
{
    static const char *ut; static uint32_t up, uv; static int ul; if (ut != t || uv != g_fver || p < up) { ut = t; uv = g_fver; up = 0; ul = 1; }
    for (; up < p && t[up]; up++) ul += t[up] == '\n';
    return ul;
}
/* en que funcion esta esa linea: su indice, o -1 */
static int ix_funcion(int arch, int l) { for (int i = 0; i < g_nix; i++) if (g_ix[i].que == SI_FUN && g_ix[i].arch == arch && g_ix[i].l <= l && l <= g_ix[i].l2) return i; return -1; }
/* una de dentro de esa funcion */
static int ix_local(int f, const char *n) { if (f >= 0) for (int i = f + 1; i < g_nix && g_ix[i].que != SI_FUN && g_ix[i].arch == g_ix[f].arch; i++) if ((g_ix[i].que == SI_LOCAL || g_ix[i].que == SI_PARAM) && igual(g_ix[i].n, n) && igual(g_ix[i].due, g_ix[f].n)) return i; return -1; }
/* una de fuera: las del juego antes que las del motor, y las de NeoScript antes que la etiqueta que se llama igual */
static int ix_global(const char *n) { int m = -1; for (int i = 0; i < g_nix; i++) { int q = g_ix[i].que; if (q == SI_CAMPO || q == SI_LOCAL || q == SI_PARAM || !igual(g_ix[i].n, n)) continue; if (m < 0 || (g_ix[m].que == SI_ETQ && q != SI_ETQ)) m = i; } return m; }
static int ix_campo(const char *st, const char *n) { for (int i = 0; i < g_nix; i++) if (g_ix[i].que == SI_CAMPO && igual(g_ix[i].n, n) && (!st || igual(g_ix[i].due, st))) return i; return -1; }

/* las tablas que hace SOMA con los datos del proyecto: no estan en ningun archivo del programa. o: de que estructura son */
static int de_soma(const char *n, char *o) { static const char *const T[][2] = { { "PERSONAJES", "Personaje" }, { "NIVELES", "Nivel" }, { "ESCENAS", "Escena" }, { "GUIONES", "Guion" } }; for (int i = 0; i < 4; i++) if (igual(n, T[i][0])) { cpy(o, T[i][1], 40); return 1; } return 0; }
/* ---- de que estructura es algo: "a", "l.p", "PERSONAJES[i]", "actores"... 0 si no se sabe */
static int tipo_expr(const char *t, uint32_t p, uint32_t e, int fun, char *o, int niv);
static int tipo_txt(const char *t, uint32_t p, uint32_t e, char *o)       /* "ptr[Actor]", "const Golpe[] = ..." -> la estructura */
{
    for (int v = 0; v < 6; v++) { p = blancos(t, p, e); uint32_t a = p; while (p < e && id_c(t[p])) p++; if (p == a) return 0; if (es_id(t + a, p - a, "const")) continue; if (es_id(t + a, p - a, "ptr") && p < e && t[p] == '[') { p++; continue; }
        if (p - a >= 40) return 0;
        memcpy(o, t + a, p - a); o[p - a] = 0; int g = ix_global(o); return g >= 0 && g_ix[g].que == SI_STRUCT; }
    return 0;
}
static int tipo_simb(int i, int fun, char *o, int niv)
{
    if (i < 0 || niv > 6) return 0;
    struct simb *s = &g_ix[i]; if (s->que == SI_STRUCT) { cpy(o, s->n, 40); return 1; } struct fich *f = fi(g_ixf[s->arch]); if (!f || !s->tl) return 0;
    return s->seguro == 1 ? tipo_txt((const char *)f->d, s->tp, s->tp + s->tl, o) : tipo_expr((const char *)f->d, s->tp, s->tp + s->tl, s->que == SI_LOCAL ? fun : -1, o, niv + 1);
}
static int tipo_expr(const char *t, uint32_t p, uint32_t e, int fun, char *o, int niv)
{
    p = blancos(t, p, e); while (p < e && (t[p] == '&' || t[p] == '(')) p++; uint32_t a = p; char n[40]; while (p < e && id_c(t[p])) p++; if (p == a || p - a >= sizeof n) return 0;
    memcpy(n, t + a, p - a); n[p - a] = 0; int i = ix_local(fun, n); if (i < 0) i = ix_global(n); if (i < 0 && de_soma(n, o)) { } else if (!tipo_simb(i, fun, o, niv)) return 0;
    for (;;) {
        while (p < e && (t[p] == '[' || t[p] == '(')) { int d = 0; for (; p < e; p++) { d += t[p] == '[' || t[p] == '('; d -= t[p] == ']' || t[p] == ')'; if (!d) { p++; break; } } }
        if (p >= e || t[p] != '.') return 1;
        a = ++p; while (p < e && id_c(t[p])) p++; if (p == a || p - a >= sizeof n) return 0; memcpy(n, t + a, p - a); n[p - a] = 0; char st[40]; cpy(st, o, sizeof st); if (!tipo_simb(ix_campo(st, n), fun, o, niv + 1)) return 0;
    }
}
/* de que estructura es lo que hay delante del punto que esta en p */
static int tipo_antes(const char *t, uint32_t p, int fun, char *o)
{
    uint32_t a = p; for (;;) { uint32_t q = a; while (q && (t[q - 1] == ']' || t[q - 1] == ')')) { int d = 0; while (q) { q--; d += t[q] == ']' || t[q] == ')'; d -= t[q] == '[' || t[q] == '('; if (!d) break; } } uint32_t z = q; while (q && id_c(t[q - 1])) q--; if (q == z) break; a = q; if (!a || t[a - 1] != '.') break; a--; }
    return a < p && tipo_expr(t, a, p, fun, o, 0);
}
