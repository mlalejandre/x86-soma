/* SOMA_1440_NEOGEO_SUGIERE: al escribir en un .ns o un .asm, lo que puede venir detras, con lo que hace cada cosa; y dentro de los parentesis de una funcion, lo que va en cada
 * sitio (incluido en neo_est.c). Sale de neo_est_idx.inc, del texto que se esta escribiendo y de los comentarios del programa. */
struct sug { char n[40]; int s; uint8_t c; };                             /* s: cual, en g_ix; -1 - k: del lenguaje; -1000: un nombre de los datos; -1001: una palabra de esta funcion. c: lo bien que va */
#define SUG_MAX 80
#define SUG_VE 8
static struct sug g_su[SUG_MAX]; static int g_nsu, g_su_i, g_su_de, g_su_mov; static uint32_t g_su_a, g_su_b;   /* la palabra a medias: de a a b. g_su_mov: se ha elegido con las flechas */
static int g_su_firma; static uint32_t g_su_cur, g_su_ir;                          /* se esta escribiendo: se ensena la funcion en la que se esta */
/* lo del lenguaje: nombre, como se llama y que hace */
static const char *const LENG[][3] = {
    { "abs", "abs(x)", "el n\303\272mero sin signo" }, { "min", "min(a, b)", "el m\303\241s peque\303\261o" }, { "max", "max(a, b)", "el m\303\241s grande" }, { "len", "len(tabla)", "cu\303\241ntos elementos tiene" }, { "sizeof", "sizeof(Tipo)", "cu\303\241ntos bytes ocupa" },
    { "int", "int(f)", "un fix sin sus decimales" }, { "bits", "bits(f)", "los 32 bits de un fix" }, { "de_bits", "de_bits(n)", "un fix, de sus 32 bits" }, { "alto", "alto(x)", "los 16 bits de arriba" }, { "bajo", "bajo(x)", "los 16 bits de abajo" }, { "ord", "ord(\"A\")", "el n\303\272mero de una letra" },
    { "color", "color(r, g, b)", "un color de la consola, con cada uno de 0 a 31" }, { "sen", "sen(a)", "para hacer tablas: la vuelta entera son 256" }, { "cos", "cos(a)", "para hacer tablas: la vuelta entera son 256" }, { "raiz", "raiz(x)", "para hacer tablas" }, { "range", "range(n)", "de 0 a n - 1. Tambi\303\251n range(de, hasta) y range(de, hasta, paso)" },
    { "imagen", "imagen(\"x.png\")", "la primera casilla de un gr\303\241fico de sprites" }, { "letras", "letras(\"x.png\")", "la primera casilla de un gr\303\241fico de la capa fija" }, { "paleta", "paleta(\"x.png\")", "la direcci\303\263n de sus colores" }, { "archivo", "archivo(\"x.bin\")", "la direcci\303\263n de sus bytes" }, { "voz", "voz(\"x.bin\")", "la primera p\303\241gina de una voz" }, { "banco", "banco(tabla)", "en qu\303\251 banco est\303\241" },
    { "if", "if condici\303\263n:", "si se cumple" }, { "elif", "elif condici\303\263n:", "y si no, si se cumple esta otra" }, { "else", "else:", "si no" }, { "while", "while condici\303\263n:", "mientras se cumpla" }, { "for", "for x in range(n):", "una vez por cada uno. Tambi\303\251n con una tabla" }, { "break", "break", "sale del bucle" }, { "continue", "continue", "a la vuelta siguiente del bucle" },
    { "return", "return valor", "acaba la funci\303\263n" }, { "match", "match x:", "seg\303\272n lo que valga; dentro, case" }, { "case", "case valor:", "varios, con |: case 1 | 2:" }, { "pass", "pass", "no hace nada" }, { "def", "def nombre(x: i16) -> i16:", "una funci\303\263n" }, { "struct", "struct Nombre:", "una estructura; dentro, sus campos" }, { "enum", "enum: UNO, DOS", "nombres para 0, 1, 2..." }, { "const", "const", "que vaya en el cartucho y no cambie" }, { "extern", "extern def nombre(...)", "una rutina escrita en ensamblador" }, { "import", "import archivo", "lo de otro archivo de codigo/ o de motor/" }, { "include", "include \"codigo/x.asm\"", "un archivo de ensamblador" }, { "asm", "asm:", "ensamblador del 68000; {x} es la variable x" },
    { "and", "a and b", "los dos" }, { "or", "a or b", "uno de los dos" }, { "not", "not a", "lo contrario" }, { "True", "True", "verdad: 1" }, { "False", "False", "mentira: 0" }, { "None", "None", "un puntero a nada" },
    { "u8", "u8", "de 0 a 255" }, { "i8", "i8", "de -128 a 127" }, { "u16", "u16", "de 0 a 65535" }, { "i16", "i16", "de -32768 a 32767" }, { "u32", "u32", "de 0 a 4294967295" }, { "i32", "i32", "de -2147483648 a 2147483647" }, { "fix", "fix", "un n\303\272mero con decimales, de -32768 a 32767" }, { "bool", "bool", "True o False" }, { "ptr", "ptr[T]", "la direcci\303\263n de un T" }, { "func", "func(T) -> T", "una funci\303\263n, para guardarla" } };
#define N_LENG ((int)(sizeof LENG / sizeof LENG[0]))
/* "SOMA_1424_NEOGEO_RAPIDO: hace..." -> "hace..." */
static const char *sin_marca(const char *p, const char *e) { while (p < e && (*p == ' ' || *p == '#')) p++; if (e - p > 6 && empieza(p, "SOMA_")) { while (p < e && *p != ' ' && *p != ':') p++; while (p < e && (*p == ' ' || *p == ':')) p++; } return p; }
/* lo que dice el programa de algo: el comentario de su linea o, si no lo lleva, los de justo encima */
static void ix_doc(int i, char *o, uint32_t cap)
{
    o[0] = 0; if (i < 0 || i >= g_nix) return;
    struct fich *f = fi(g_ixf[g_ix[i].arch]); if (!f || g_ix[i].p >= f->n) return;
    const char *t = (const char *)f->d, *p = t + g_ix[i].p, *l = p; char mar = acaba_en(g_ixf[g_ix[i].arch], ".asm") || g_ix[i].que == SI_ETQ ? ';' : '#'; int com = 0; for (; *p && *p != '\n'; p++) { if (*p == '"') com = !com; if (*p == mar && !com) break; }
    if (*p == mar) { const char *e = p; while (*e && *e != '\n') e++; const char *q = sin_marca(p + (mar == ';'), e); if (q < e) { if (*q == ' ') q++; cpy(o, q, (uint32_t)(e - q) + 1 < cap ? (uint32_t)(e - q) + 1 : cap); } if (o[0]) return; }
    if (g_ix[i].que == SI_CAMPO || g_ix[i].que == SI_LOCAL || g_ix[i].que == SI_PARAM) return;
    while (l > t && l[-1] != '\n') l--;
    const char *ini = l; int n = 0; while (ini > t && n < 40) { const char *a = ini - 1; while (a > t && a[-1] != '\n') a--; if (*a == '@' && ini == l) { ini = a; l = a; continue; } if (*a != mar || a[1] == mar || empieza(a, "# ---")) break; ini = a; n++; }
    int li = 0; for (const char *a = ini; a < l && li < 3; li++) {          /* las tres primeras lineas de los de encima */
         const char *e = a; while (*e && *e != '\n') e++; const char *q = sin_marca(a + (mar == ';'), e); if (o[0]) cat(o, " ", cap); uint32_t k = sl(o); while (q < e && k + 1 < cap) { if (*q == ' ' && k && o[k - 1] == ' ') { q++; continue; } o[k++] = *q++; } o[k] = 0; a = *e ? e + 1 : e; }
}
static void ix_firma(int i, char *o, uint32_t cap) { o[0] = 0; if (i < 0 || i >= g_nix) return; struct fich *f = fi(g_ixf[g_ix[i].arch]); if (!f || g_ix[i].fp + g_ix[i].fl > f->n) return; uint32_t k = 0; for (uint32_t j = 0; j < g_ix[i].fl && k + 1 < cap; j++) { char c = (char)f->d[g_ix[i].fp + j]; if (c == '\n' || c == '\r' || c == '\t') c = ' '; if (c == ' ' && k && o[k - 1] == ' ') continue; o[k++] = c; } while (k && o[k - 1] == ' ') k--; o[k] = 0; }
/* ---- lo que puede ir */
static int casa(const char *n, const char *q, uint32_t k) { if (!k) return 1; uint32_t i = 0; while (i < k && n[i] == q[i]) i++; if (i == k) return 4; i = 0; while (i < k && min_(n[i]) == min_(q[i])) i++; if (i == k) return 3; if (k < 3) return 0; for (uint32_t j = 1; n[j]; j++) { i = 0; while (i < k && min_(n[j + i]) == min_(q[i])) i++; if (i == k) return n[j - 1] == '_' ? 2 : 1; } return 0; }
static int antes_(const char *a, const char *b) { while (*a && min_(*a) == min_(*b)) { a++; b++; } return min_(*a) < min_(*b); }
static void su_mas(const char *n, int s, int c)
{
    if (!c || sl(n) >= 40) return;
    for (int i = 0; i < g_nsu; i++) if (igual(g_su[i].n, n)) return;
    int i = g_nsu; if (g_nsu == SUG_MAX) { if (g_su[SUG_MAX - 1].c >= c) return; i--; } else g_nsu++;
    for (; i > 0 && (g_su[i - 1].c < c || (g_su[i - 1].c == c && antes_(n, g_su[i - 1].n))); i--) g_su[i] = g_su[i - 1];
    cpy(g_su[i].n, n, 40); g_su[i].s = s; g_su[i].c = (uint8_t)c;
}
static void su_dato(const char *pre, const struct lista *L, const char *q, uint32_t k) { for (int i = 0; i < L->k; i++) { char n[40]; cpy(n, pre, sizeof n); cat(n, L->n[i], sizeof n); for (char *p = n; *p; p++) if (*p >= 'a' && *p <= 'z') *p = (char)(*p - 32); int c = casa(n, q, k); if (c > 1) su_mas(n, -1000, c * 4); } }
/* en que funcion se esta, mirando el texto de ahora (el indice puede ser de hace un segundo). de: donde empieza */
static int su_funcion(const char *t, uint32_t p, int arch, uint32_t *de)
{
    uint32_t a = p; *de = p; while (a) { while (a && t[a - 1] != '\n') a--; if (id_ini(t[a]) || t[a] == '@') { if (!empieza(t + a, "def ")) return -1; uint32_t b = a + 4, c = b; while (id_c(t[c])) c++; char n[40]; if (c - b >= sizeof n) return -1; memcpy(n, t + b, c - b); n[c - b] = 0; *de = a; for (int i = 0; i < g_nix; i++) if (g_ix[i].que == SI_FUN && g_ix[i].arch == arch && igual(g_ix[i].n, n)) return i; return -1; } if (!a) break; a--; }
    return -1;
}
/* esta el cursor dentro de un comentario o de un texto? */
static int su_dentro(const char *t, uint32_t p, char mar) { uint32_t a = p; while (a && t[a - 1] != '\n') a--; char c = 0; for (; a < p; a++) { if (c) { if (t[a] == '\\') a++; else if (t[a] == c) c = 0; } else if (t[a] == '"' || t[a] == '\'') c = t[a]; else if (t[a] == mar) return 1; } return c != 0; }
static void su_haz(int pide)                                              /* pide: con Ctrl y espacio, aunque no haya nada escrito */
{
    g_nsu = 0; g_su_i = g_su_de = g_su_mov = 0; if (g_pest != PE_TEXTO || !es_codigo(g_sel.ruta) || g_sel.tipo != N_COD || ce_barra()) return;
    uint32_t n, p = ce_cursor(); const char *t = ce_text(&n); int as = acaba_en(g_sel.ruta, ".asm"); g_su_b = p; while (p && id_c(t[p - 1])) p--; g_su_a = p; uint32_t k = g_su_b - p; if (g_su_b < n && id_c(t[g_su_b])) return;
    if (k && cifra(t[p])) return;
    if (su_dentro(t, p, as ? ';' : '#')) return;
    ix_haz(); int arch = ix_arch(g_sel.ruta); if (arch < 0) return;
    const char *q = t + p; uint32_t de = p; int fun = as ? -1 : su_funcion(t, p, arch, &de);
    { uint32_t a = p; while (a && t[a - 1] == ' ') a--; if (!as && a > 3 && a < p && !k && !pide) return; if (a > 2 && (es_id(t + a - 3, 3, "def") || (a > 5 && es_id(t + a - 6, 6, "struct")))) return; }   /* un nombre nuevo */
    if (!as && p && t[p - 1] == '.') { char st[40]; if (cifra(p > 1 ? t[p - 2] : '0') || !tipo_antes(t, p - 1, fun, st)) return; for (int i = 0; i < g_nix; i++) if (g_ix[i].que == SI_CAMPO && igual(g_ix[i].due, st)) su_mas(g_ix[i].n, i, casa(g_ix[i].n, q, k) * 4);
        for (int i = 0; i + 1 < g_nix; i++) if (g_ix[i].que == SI_FUN && g_ix[i].n[0] != '_' && g_ix[i + 1].que == SI_PARAM && (!k || casa(g_ix[i].n, q, k) > 2)) { char o[40]; struct fich *f = fi(g_ixf[g_ix[i].arch]); if (f && tipo_txt((const char *)f->d, g_ix[i + 1].tp, g_ix[i + 1].tp + g_ix[i + 1].tl, o) && igual(o, st)) su_mas(g_ix[i].n, i, k ? casa(g_ix[i].n, q, k) * 4 - 6 : 1); }   /* b.mueve(3) es mueve(b, 3) */
        return; }
    if (k < 2 && !pide) return;
    if (g_desm && k < 3) return;
    if (!as) {
        if (fun >= 0) for (int i = fun + 1; i < g_nix && g_ix[i].que != SI_FUN && g_ix[i].arch == arch; i++) if (g_ix[i].que == SI_LOCAL || g_ix[i].que == SI_PARAM) su_mas(g_ix[i].n, i, casa(g_ix[i].n, q, k) * 4 + (casa(g_ix[i].n, q, k) ? 3 : 0));
        for (int i = 0; i < N_LENG; i++) su_mas(LENG[i][0], -1 - i, casa(LENG[i][0], q, k) > 2 ? casa(LENG[i][0], q, k) * 4 + (sl(LENG[i][0]) == k ? 2 : 0) : 0);
    }
    for (int i = 0; i < g_nix; i++) { struct simb *s = &g_ix[i]; if (s->que == SI_CAMPO || s->que == SI_LOCAL || s->que == SI_PARAM || (!as && s->que == SI_ETQ)) continue; int mot = empieza(g_ixf[s->arch], "motor/"); if (s->arch != arch && (!g_ixv[s->arch] || (mot && s->n[0] == '_' && q[0] != '_'))) continue; int c = casa(s->n, q, k); if (c) su_mas(s->n, ix_global(s->n), c * 4 + (mot ? 1 : 2)); }
    if (!as && !g_desm) { su_dato("P_", &g_lpe, q, k); su_dato("S_", &g_lef, q, k); su_dato("M_", &g_lca, q, k); su_dato("E_", &g_les, q, k); static const char *const G[] = { "PERSONAJES", "NIVELES" }; for (int i = 0; i < 2; i++) su_mas(G[i], -1000, casa(G[i], q, k) * 4); }
    if (!as && fun >= -1) { struct lex x; uint32_t a, b, fin = p; while (fin < n && !(t[fin] == '\n' && fin + 1 < n && id_ini(t[fin + 1]))) fin++; if (de < p) { lex_abre(&x, t + de, fin - de, 0); while (lex_id(&x, &a, &b)) if (de + a != p && b - a < 40 && b - a > 2) { char w[40]; memcpy(w, t + de + a, b - a); w[b - a] = 0; if (!(de + a && t[de + a - 1] == '.') && !es_id(q, k, w)) su_mas(w, -1001, !k ? 8 : casa(w, q, k) > 2 ? casa(w, q, k) * 4 : 0); } } }
    /* lo que ya esta escrito entero, si no hay mas, no hace falta decirlo */
    if (g_nsu == 1 && !pide && es_id(q, k, g_su[0].n)) g_nsu = 0;
}
static int su_llama(int s) { return s >= 0 ? g_ix[s].que == SI_FUN : s > -1000 ? LENG[-1 - s][1][sl(LENG[-1 - s][0])] == '(' && !igual(LENG[-1 - s][0], "func") : 0; }
static void su_pon(int i)
{
    if (i < 0 || i >= g_nsu) return;
    struct sug u = g_su[i]; uint32_t n; const char *t = ce_text(&n); char o[48]; cpy(o, u.n, sizeof o); int par = su_llama(u.s) && !(g_su_b < n && t[g_su_b] == '(') && !acaba_en(g_sel.ruta, ".asm"), vac = 0; if (par) { cat(o, "()", sizeof o); if (u.s >= 0) { char f[200]; ix_firma(u.s, f, sizeof f); const char *z = f; while (*z && *z != '(') z++; vac = z[0] && z[1] == ')'; } }
    ce_cambia(g_su_a, g_su_b, o, sl(o)); if (par && !vac) { ce_elige(g_su_a + sl(o) - 1, 0); g_su_firma = 1; } g_su_cur = ce_cursor(); g_nsu = 0; g_ver++;
}
/* las teclas de la lista. 1 si se ha quedado con ella */
static int su_tecla(int c, int ctrl, int shift)
{
    if ((c == ' ' || c == 0) && ctrl) { su_haz(1); if (!g_nsu) avisa_("Aqu\303\255 no se me ocurre nada.", "", 0); g_su_firma = 1; g_su_cur = ce_cursor(); return 1; }
    if (g_nsu && !ctrl && !shift) {
        if (c == 14 || c == 16) { g_su_i = (g_su_i + (c == 14 ? 1 : g_nsu - 1)) % g_nsu; g_su_mov = 1; if (g_su_i < g_su_de) g_su_de = g_su_i; if (g_su_i >= g_su_de + SUG_VE) g_su_de = g_su_i - SUG_VE + 1; return 1; }
        if (c == '\t' || ((c == 13 || c == 10) && g_su_mov)) { su_pon(g_su_i); return 1; }
    }
    if (c == 27 && (g_nsu || g_su_firma)) { g_nsu = 0; g_su_firma = 0; return 1; }
    return 0;
}
/* detras de lo que haya hecho el editor con la tecla */
static void su_tras(int c, int ctrl)
{
    int letra = !ctrl && (id_c((char)c) || c == '.'), borra = c == 8 || c == 127; if (!ctrl && c >= 32 && c != 127) g_su_firma = 1; else if (!borra && c != '\t') g_su_firma = 0;
    if (letra && !(c == '.' && 0)) su_haz(0); else if (borra && g_nsu) su_haz(0); else g_nsu = 0;
    g_su_cur = ce_cursor();
}
/* ---- en que funcion se esta, y por cual de lo suyo se va. Devuelve cual (como en struct sug), o -2000 */
static int su_donde(int *arg)
{
    uint32_t n, p = ce_cursor(); const char *t = ce_text(&n); int d = 0; *arg = 0; if (su_dentro(t, p, '#') && !su_dentro(t, p, 1)) return -2000;
    for (uint32_t i = p, v = 0; i && v < 1500; i--, v++) {
        char c = t[i - 1]; if (c == '"') { uint32_t j = i - 1; while (j && t[j - 1] != '"' && t[j - 1] != '\n') j--; if (j && t[j - 1] == '"') i = j; continue; }
        if (c == ')' || c == ']') d++; else if ((c == '(' || c == '[') && d) d--; else if (c == '[') { *arg = 0; continue; } else if (c == ',' && !d) (*arg)++;
        else if (c == '(') { uint32_t b = i - 1, a = b; while (a && id_c(t[a - 1])) a--; char w[40]; if (a == b || b - a >= sizeof w) { *arg = 0; continue; } memcpy(w, t + a, b - a); w[b - a] = 0; if (a > 3 && es_id(t + a - 4, 3, "def")) return -2000; ix_haz(); if (a && t[a - 1] == '.') (*arg)++;
            int g = ix_global(w); if (g >= 0 && (g_ix[g].que == SI_FUN || g_ix[g].que == SI_STRUCT)) return g; for (int k = 0; k < N_LENG; k++) if (igual(LENG[k][0], w)) return su_llama(-1 - k) ? -1 - k : -2000; return -2000; }
        else if (c == '\n' && !d) { uint32_t j = i; while (j < n && t[j] == ' ') j++; if (j == i || (i > 1 && t[i - 2] == ':')) return -2000; }
    }
    return -2000;
}
static void su_que(const struct sug *u, char *f, uint32_t cf, char *d, uint32_t cd)
{
    f[0] = d[0] = 0; if (u->s >= 0) { ix_firma(u->s, f, cf); ix_doc(u->s, d, cd); if (!d[0] && g_ix[u->s].due[0]) { cat(d, "de ", cd); cat(d, g_ix[u->s].due, cd); } return; }
    if (u->s > -1000) { cpy(f, LENG[-1 - u->s][1], cf); cpy(d, LENG[-1 - u->s][2], cd); return; }
    if (u->s == -1000) { char r[96]; uint32_t p; cpy(f, u->n, cf); if (de_datos(u->n, r, sizeof r, &p)) cpy(d, r, cd); else cpy(d, "lo hace SOMA con los datos del proyecto", cd); }
}
static void pinta_sug(void)                                               /* encima de todo lo del estudio */
{
    if (g_pest != PE_TEXTO || g_foco_juego || g_pop.si || g_dlg.si || !g_red.w || g_sel.tipo != N_COD) { g_nsu = 0; return; }
    if (ce_cursor() != g_su_cur) { g_nsu = 0; g_su_firma = 0; }
    int x, y, h; ce_cursor_en(&x, &y, &h); if (y < g_red.y || y > g_red.y + g_red.h) return;
    char f[260], d[400]; if (g_su_firma && !g_nsu && !acaba_en(g_sel.ruta, ".asm")) {
        int arg, s = su_donde(&arg); if (s > -2000) {
            struct sug u; u.s = s; u.n[0] = 0; su_que(&u, f, sizeof f, d, sizeof d); if (s >= 0 && g_ix[s].que == SI_STRUCT) { cpy(f, g_ix[s].n, sizeof f); cat(f, "(", sizeof f); int k = 0; for (int i = 0; i < g_nix; i++) if (g_ix[i].que == SI_CAMPO && g_ix[i].arch == g_ix[s].arch && igual(g_ix[i].due, g_ix[s].n)) { if (k++) cat(f, ", ", sizeof f); cat(f, g_ix[i].n, sizeof f); } cat(f, ")", sizeof f); arg = -1; }
            /* en claro, lo que toca escribir */
            uint32_t a = 0, b = sl(f); { uint32_t i = 0; while (f[i] && f[i] != '(') i++; int dd = 0, k = 0; uint32_t ini = f[i] ? i + 1 : i; a = b = 0; for (i = ini; f[i]; i++) { char c = f[i]; if (c == '(' || c == '[') dd++; else if ((c == ')' || c == ']') && dd) dd--; else if (!dd && (c == ',' || c == ')')) { if (k == arg) { a = ini; b = i; } k++; ini = i + 1; if (c == ')') break; } } while (a < b && f[a] == ' ') a++; }
            int w = tw(f, 12, WF_FAM_MONO) + 24, md = g_red.x + g_red.w - 20, hh = d[0] ? 46 : 26; { int q = tw(d, 12, 0) + 24; if (q > w) w = q; } if (w > g_red.w - 30) w = g_red.w - 30; int px = x - 20, py = y - hh - 6; if (px + w > md) px = md - w;
            if (px < g_red.x + 6) px = g_red.x + 6;
            if (py < g_red.y) py = y + h + 6;
            rr(px - 1, py - 1, w + 2, hh + 2, 8, 0x003A475Fu); rr(px, py, w, hh, 7, 0x00182133u); char z[260]; int xx = px + 12; corta(px + 2, py, w - 4, hh); cpy(z, f, a + 1 < sizeof z ? a + 1 : sizeof z); if (a < b) { tx(xx, py + 3, 20, z, 12, 0x00B4BED0u, WF_FAM_MONO); xx += tw(z, 12, WF_FAM_MONO); cpy(z, f + a, b - a + 1 < sizeof z ? b - a + 1 : sizeof z); tx(xx, py + 3, 20, z, 12, K_ACC, WF_FAM_MONO | WF_BOLD); xx += tw(z, 12, WF_FAM_MONO | WF_BOLD); tx(xx, py + 3, 20, f + b, 12, 0x00B4BED0u, WF_FAM_MONO); } else tx(xx, py + 3, 20, f, 12, 0x00B4BED0u, WF_FAM_MONO);
            if (d[0]) txc(px + 12, py + 23, w - 22, 18, d, 12, K_DIM, 0);
            corta_no();
        } return;
    }
    if (!g_nsu) return;
    int v = g_nsu < SUG_VE ? g_nsu : SUG_VE, w = 190; for (int i = 0; i < v; i++) { int q = tw(g_su[g_su_de + i].n, 12, WF_FAM_MONO) + 60; if (q > w) w = q; } su_que(&g_su[g_su_i], f, sizeof f, d, sizeof d); int dw = f[0] ? tw(f, 12, WF_FAM_MONO) + 24 : 0, q = tw(d, 12, 0) + 24; if (q > 420) q = 420; if (q > dw) dw = q; if (dw > 420) dw = 420; dw = !f[0] && !d[0] ? 0 : dw < 200 ? 200 : dw;
    int hh = v * 24 + 8, px = x - 10, py = y + h + 4; if (px + w + dw > g_x + g_w - 10) px = g_x + g_w - 10 - w - dw; if (px < g_red.x) px = g_red.x; if (py + (hh > 96 ? hh : 96) > g_y + g_h - 8) py = y - hh - 4;
    if (dw) { int dh = 34 + (d[0] ? 18 * (1 + (tw(d, 12, 0) - 1) / (dw - 24) + (tw(d, 12, 0) > dw - 24)) : 0); if (dh > 110) dh = 110; rr(px + w - 8, py - 1, dw + 9, dh + 2, 8, 0x003A475Fu); rr(px + w - 8, py, dw + 8, dh, 7, 0x00141C2Bu); txc(px + w + 12, py + 6, dw - 20, 20, f, 12, K_TXT, WF_FAM_MONO); if (d[0]) (void)parrafo(px + w + 12, py + 28, dw - 22, 18, d, 12, K_DIM, 4); }
    rr(px - 1, py - 1, w + 2, hh + 2, 8, 0x003A475Fu); rr(px, py, w, hh, 7, 0x00182133u);
    for (int i = 0; i < v; i++) {
        int j = g_su_de + i, yy = py + 4 + i * 24, on = j == g_su_i; struct sug *u = &g_su[j]; if (on || bajo(A_SUG, j)) rr(px + 4, yy, w - 8, 24, 5, on ? 0x0033415Cu : K_CAJA2);
        int s = u->s, qq = s >= 0 ? g_ix[s].que : 0; const char *let = s <= -1000 ? "D" : s < 0 ? "N" : qq == SI_FUN ? "f" : qq == SI_STRUCT ? "S" : qq == SI_CONST || qq == SI_ENUM ? "C" : qq == SI_CAMPO ? "." : "x"; uint32_t col = s <= -1000 ? K_OK : s < 0 ? 0x00F472B6u : qq == SI_FUN ? K_AZUL : qq == SI_STRUCT || qq == SI_CONST || qq == SI_ENUM ? K_ACC : 0x00B4BED0u; if (s == -1001) { let = "x"; col = 0x00B4BED0u; }
        txcen(px + 6, yy, 22, 24, let, 12, col, WF_BOLD); txc(px + 32, yy, w - 40, 24, u->n, 12, K_TXT, WF_FAM_MONO | (on ? WF_BOLD : 0)); if (on) tx(px + w - 32, yy, 24, "Tab", 10, K_DIM, 0); zona(px + 4, yy, w - 8, 24, A_SUG, j); }
    if (g_nsu > v) { int al = hh - 8, t2 = al * v / g_nsu; if (t2 < 10) t2 = 10; rr(px + w - 5, py + 4 + (al - t2) * g_su_de / (g_nsu - v), 3, t2, 1, 0x004A5875u); }
}
/* "Que es": la palabra del cursor, en un cuadro */
static void su_explica(uint32_t p)
{
    struct pal_ w; if (!palabra(p, &w)) return; int s; char st[40], r[96]; uint32_t pp; struct sug u; cpy(u.n, w.n, sizeof u.n); int q = que_es(&w, &s, st); u.s = -2000; if (s >= 0) u.s = s; else if (!q) { for (int k = 0; k < N_LENG; k++) if (igual(LENG[k][0], w.n)) u.s = -1 - k; if (u.s == -2000 && (de_datos(w.n, r, sizeof r, &pp) || de_soma(w.n, st))) u.s = -1000; }
    char f[260], d[400]; if (u.s == -2000) { avisa_("No encuentro d\303\263nde se hace: ", w.n, 1); return; } su_que(&u, f, sizeof f, d, sizeof d); if (s >= 0) { if (d[0]) { char z = d[sl(d) - 1]; cat(d, z == '.' ? " " : ". ", sizeof d); } cat(d, "Est\303\241 en ", sizeof d); cat(d, g_ixf[g_ix[s].arch], sizeof d); cat(d, ".", sizeof d); }
    dlg_abre(D_QUEES, w.n, "", s >= 0 ? "Ir all\303\255" : "Vale", 0, ""); cpy(g_dlg.txt, f, sizeof g_dlg.txt); cat(g_dlg.txt, "\n", sizeof g_dlg.txt); cat(g_dlg.txt, d, sizeof g_dlg.txt); g_su_ir = s >= 0 ? p : 0xFFFFFFFFu;
}
