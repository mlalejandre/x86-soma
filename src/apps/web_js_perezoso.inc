/* SOMA_973_PEREZOSO: el cuerpo de una funcion no se analiza hasta que se llama. Se incluye en web_js_parse.c.
 *
 * Un script grande trae miles de funciones y al abrir la pagina se usan pocas. Antes se analizaban todas: 25 bytes de memoria por cada byte de
 * script y varios segundos con las aplicaciones web (10 MB de codigo eran 250 MB). Ahora se busca la llave que cierra (contando cadenas, plantillas,
 * comentarios y expresiones regulares), se apunta donde empieza el cuerpo y se sigue. js_analiza hace el resto la primera vez que se llama.
 *
 * Las que se llaman en el sitio, (function(){...})(), se analizan ya. Un script que con esto no se entiende se vuelve a analizar entero sin pereza:
 * los avisos de error son los de siempre. */
#ifndef PZ_MIN_SCRIPT
#define PZ_MIN_SCRIPT 4096u
#endif
#define PZ_MIN_CUERPO 60
enum { PZ_PC = 1, PZ_P, PZ_LB, PZ_LO, PZ_C };                            /* ( de if/for/while, (, { de bloque, { de objeto, [ */
static void prv_mete(struct ps *p, const char *s, uint32_t l, const char *c)
{
    struct jprv *q = p->prv_col; while (c < p->e && wu_isspace(*c)) c++;
    if (c + 2 < p->e && c[0] == 'i' && c[1] == 'n' && !idpart((uint8_t)c[2])) return;                   /* #x in o */
    jstr *k = js_intern_n(p->rt, s, l); for (int i = 0; i < q->n; i++) if (q->nom[i] == k) return;
    if (q->n >= q->tope) { int t = q->tope ? q->tope * 2 : 8; jstr **a = (jstr **)pal(p, (uint32_t)t * 2 * sizeof *a); if (!a) return; for (int i = 0; i < q->n; i++) a[i] = q->nom[i]; q->nom = a; q->real = a + t; q->tope = t; }
    q->nom[q->n++] = k;
}
/* p->tok es la '{' y p->cur va justo detras. Devuelve donde esta la '}' que la cierra (0 = no se sabe) y cuantas lineas hay en medio */
static const char *pz_cierre(struct ps *p, int *lineas, int *args)
{
    uint8_t pila[400]; int n = 0, op = 0, ctl = 0, punto = 0, lin = 0, blq = 1; const char *c = p->cur, *e = p->e; uint32_t v = 0;   /* op: lo anterior es un operando ("/" divide); blq: una "{" aqui abre un bloque */
    pila[n++] = PZ_LB;
    while (c < e) {
        uint8_t ch = (uint8_t)*c;
        if ((++v & 0xFFFF) == 0) wu_tick();
        if (idstart(ch) || ch == '\\') {
            int antes = punto; const char *s = c++; while (c < e && (idpart((uint8_t)*c) || *c == '\\')) c++;
            uint32_t l = (uint32_t)(c - s); int kw = !punto && l > 1 && l < 11 && is_kw(s, l); ctl = 0; op = 1; blq = 1;
            if (kw) {
                op = (l == 4 && (s[0] == 't' || s[0] == 'n') && (wu_strneq(s, "this", 4) || wu_strneq(s, "true", 4) || wu_strneq(s, "null", 4))) || (l == 5 && (wu_strneq(s, "false", 5) || wu_strneq(s, "super", 5)));
                ctl = (l == 2 && s[0] == 'i' && s[1] == 'f') || (l == 3 && wu_strneq(s, "for", 3)) || (l == 5 && wu_strneq(s, "while", 5)) || (l == 4 && wu_strneq(s, "with", 4));
                blq = op || (l == 4 && wu_strneq(s, "else", 4)) || (l == 2 && s[0] == 'd') || (l == 3 && wu_strneq(s, "try", 3)) || (l == 7 && wu_strneq(s, "finally", 7)) || (l == 5 && (wu_strneq(s, "catch", 5) || wu_strneq(s, "class", 5)));
            } else if (l == 9 && !punto && s[0] == 'a' && !memcmp(s, "arguments", 9)) *args = 1;
            if (s[0] == '#' && p->prv_col && n == 1 && !antes) prv_mete(p, s, l, c);
            punto = 0; continue;
        }
        if (ch == ' ' || ch == '\t' || ch == '\r') { c++; continue; }
        if (ch == '\n') { lin++; c++; continue; }
        if (wu_isdigit(ch)) { c++; while (c < e && (idpart((uint8_t)*c) || *c == '.')) c++; op = 1; ctl = punto = 0; blq = 0; continue; }
        if (ch == '"' || ch == '\'') {
            c++; while (c < e && *c != (char)ch) { if (*c == '\\') { c++; if (c < e && *c == '\r' && c + 1 < e && c[1] == '\n') c++; } if (c < e && *c == '\n') { if (c[-1] != '\\' && c[-1] != '\r') return 0; lin++; } c++; }
            c++; op = 1; ctl = punto = 0; blq = 0; continue;
        }
        if (ch == '`') { const char *g = p->cur; int l0 = p->line; p->cur = c + 1; tpl_salta(p, 0); c = p->cur + 1; lin += p->line - l0; p->line = l0; p->cur = g; op = 1; ctl = punto = 0; blq = 0; continue; }
        if (ch == '/') {
            if (c + 1 < e && c[1] == '/') { while (c < e && !FIN_LIN(c, e)) c++; continue; }
            if (c + 1 < e && c[1] == '*') { c += 2; while (c + 1 < e && !(c[0] == '*' && c[1] == '/')) { if (*c == '\n') lin++; c++; } c += 2; continue; }
            if (!op) {
                int cl = 0; c++; while (c < e && (*c != '/' || cl)) { if (*c == '\n') return 0; if (*c == '\\') c++; else if (*c == '[') cl = 1; else if (*c == ']') cl = 0; c++; }
                c++; while (c < e && wu_isalpha((uint8_t)*c)) c++; op = 1; ctl = punto = 0; blq = 0; continue;
            }
            c++; op = ctl = punto = 0; blq = 0; continue;
        }
        if (ch == '<' && c + 3 < e && !memcmp(c, "<!--", 4)) { while (c < e && *c != '\n') c++; continue; }
        c++;
        switch (ch) {
        case '(': if (n >= (int)sizeof pila) return 0; pila[n++] = ctl ? PZ_PC : PZ_P; op = 0; blq = 0; break;
        case '[': if (n >= (int)sizeof pila) return 0; pila[n++] = PZ_C; op = 0; blq = 0; break;
        case '{': if (n >= (int)sizeof pila) return 0; pila[n++] = blq ? PZ_LB : PZ_LO; op = 0; blq = 1; break;
        case ')': { int t = pila[--n]; if (t != PZ_PC && t != PZ_P) return 0; op = t == PZ_P; blq = 1; break; }
        case ']': if (pila[--n] != PZ_C) return 0; op = 1; blq = 0; break;
        case '}': { int t = pila[--n]; if (t != PZ_LB && t != PZ_LO) return 0; if (!n) { *lineas = lin; return c - 1; } op = t == PZ_LO; blq = 1; break; }
        case ';': op = 0; blq = 1; break;
        case '.': if (c < e && *c == '.') { c++; if (c < e && *c == '.') c++; op = 0; blq = 0; ctl = 0; continue; } if (c < e && wu_isdigit((uint8_t)*c)) { while (c < e && idpart((uint8_t)*c)) c++; op = 1; blq = 0; ctl = 0; continue; } punto = 1; ctl = 0; op = 0; continue;
        case '+': case '-': if (c < e && *c == (char)ch) { c++; op = 1; } else op = 0; blq = 0; break;
        case '=': blq = c < e && *c == '>'; if (blq) c++; op = 0; break;
        case '?': if (c < e && *c == '.' && !(c + 1 < e && wu_isdigit((uint8_t)c[1]))) { c++; punto = 1; ctl = 0; op = 0; continue; } op = 0; blq = 0; break;
        default: op = 0; blq = 0;
        }
        ctl = punto = 0;
    }
    return 0;
}
/* SOMA_1321: el texto de los scripts del navegador (web_js_*.h) es una constante y se analiza entero en cada pagina y en cada marco: donde cierra cada funcion se apunta la primera vez */
#define PZ_NC 16384u
static struct { const char *de; uint32_t n; uint16_t lin; uint16_t args; } pz_c[PZ_NC];
static const char *pz_casa(struct ps *p, int *lin, int *args)
{
    if (!p->rt->de_casa || p->prv_col || js_gc_suya(p->rt, p->cur)) return pz_cierre(p, lin, args);
    const char *c = p->cur; const uint32_t i = ((uint32_t)(uintptr_t)c * 2654435761u) >> 18;
    if (pz_c[i].de == c) { *lin = pz_c[i].lin; *args = pz_c[i].args; return c + pz_c[i].n; }
    const char *f = pz_cierre(p, lin, args); if (f && *lin < 65536) { pz_c[i].de = c; pz_c[i].n = (uint32_t)(f - c); pz_c[i].lin = (uint16_t)*lin; pz_c[i].args = (uint16_t)*args; }
    return f;
}
/* en el sitio: "(function" o "!function": se va a llamar enseguida */
static int pz_ya(struct ps *p, const char *src0)
{
    const char *q = src0; while (q > p->s && (q[-1] == ' ' || q[-1] == '\n' || q[-1] == '\t' || q[-1] == '\r')) q--;
    if (q <= p->s) return 0;
    if (q[-1] == '!' || q[-1] == '+' || q[-1] == '~') return 1;
    if (q[-1] != '(') return 0;
    q--; while (q > p->s && (q[-1] == ' ' || q[-1] == '\n' || q[-1] == '\t')) q--;
    return q <= p->s || !(idpart((uint8_t)q[-1]) || q[-1] == ')' || q[-1] == ']' || q[-1] == '.');
}
#ifdef PZ_COMPRUEBA
static struct jn *parse_fn_body(struct ps *p); int pz_n;
#endif
/* el cuerpo de una funcion: apuntado (1) o hay que analizarlo ya (0) */
static int pz_apunta(struct ps *p, struct jfi *fi, int fl, const char *src0)
{
    if (!p->pereza || p->spec || !isp(p, "{") || pz_ya(p, src0)) return 0;
    int lin = 0, args = 0; const char *f = pz_casa(p, &lin, &args); if (!f || f - p->cur < PZ_MIN_CUERPO) return 0;
#ifdef PZ_COMPRUEBA                                                     /* prueba del anfitrion: lo que dice pz_cierre contra lo que dice el analisis de verdad */
    { int l0 = p->tok.line; (void)parse_fn_body(p); const char *r = p->prev_end - 1; extern int printf(const char *, ...); pz_n++; if (r != f) printf("PZ_MAL %d linea %d lineas %d: %.60s\n", (int)(f - r), l0, lin, f - 30); return 2; }
#endif
    if (args && p->fc->is_arrow) for (struct jfc *q = p->fc->up; q; q = q->up) { q->fi->uses_args |= 1; if (!q->is_arrow) break; }
    fi->pz = p->tok.start; fi->pz_fin = f + 1; fi->pz_lin = p->tok.line; fi->pz_fl = (uint16_t)fl; fi->pz_strict = (uint8_t)(p->strict != 0); fi->prv = p->prv;
    p->nperez++; p->cur = f; p->line += lin; lex(p); next(p); return 1;
}
static void desp_mete(struct jrt *rt, struct jn *f)
{
    if (rt->ndesp == rt->cdesp) { uint32_t c = rt->cdesp ? rt->cdesp * 2 : 1024; struct jn **q = (struct jn **)kmalloc((size_t)c * sizeof *q); if (q) { if (rt->ndesp) memcpy(q, rt->desp, (size_t)rt->ndesp * sizeof *q); if (rt->desp) kfree(rt->desp); rt->desp = q; rt->cdesp = c; } }
    if (rt->ndesp < rt->cdesp) rt->desp[rt->ndesp++] = f;
}
/* se analiza ya. SOMA_1326: si es larga, se apunta tambien como volver a hacerlo, para poder soltarla despues: el guion principal de YouTube es una sola funcion de 10 MB que se llama
 * una vez, y su analisis (60 MB) se quedaba para siempre */
static void pz_entera(struct ps *p, struct jn *f, struct jfi *fi)
{
    const char *z = p->tok.start; const int l = p->tok.line, v = fi->nvn, c = fi->ncap; const uint8_t e = (uint8_t)(p->strict != 0);
    f->b = parse_fn_body(p); fi->strict = p->strict;
    if (p->spec || p->rt->de_casa || p->prev_end - z < 4000) return;
    fi->pz0 = z; fi->pz_fin = p->prev_end; fi->pz_lin = l; fi->pz_fl = f->fl; fi->pz_strict = e; fi->prv = p->prv; fi->nvn0 = v; fi->ncap0 = c; fi->uso = p->rt->epoca; desp_mete(p->rt, f);
}
/* la primera llamada: ahora si */
void js_analiza(struct jrt *rt, struct jn *f)
{
    struct jfi *fi = (struct jfi *)f->p; if (!fi->pz) return;
    if ((char *)__builtin_frame_address(0) < rt->stack_lo + 24 * 1024) js_throw_err(rt, E_RANGE, "Maximum call stack size exceeded");
    struct ps *p = (struct ps *)js_alloc(rt, sizeof *p); __builtin_memset(p, 0, sizeof *p);
    p->rt = rt; p->s = p->cur = p->fsrc = fi->pz; p->e = fi->pz_fin; p->line = fi->pz_lin; p->prev_regex_ok = 1; p->pereza = 1; p->strict = fi->pz_strict; p->prv = fi->prv;
    int nvn = fi->nvn, ncap = fi->ncap; struct jfc fc; fc.up = 0; fc.fi = fi; fc.is_arrow = (fi->pz_fl & NF_ARROW) != 0; p->fc = &fc;
    p->in_async = (fi->pz_fl & NF_ASYNC) != 0; p->in_gen = (fi->pz_fl & (NF_GEN | NF_ARROW)) == NF_GEN; p->in_fn = 1;
    struct pjmp jb; jb.up = 0; p->jmp = &jb; struct ps *volatile vp = p; struct jfi *volatile vfi = fi; volatile int v1 = nvn, v2 = ncap; struct jrt *volatile vrt = rt; volatile uint8_t casa = rt->de_casa; rt->de_casa = fi->casa;
    if (__builtin_setjmp(jb.jb)) { vrt->de_casa = casa; vfi->nvn = v1; vfi->ncap = v2; vfi->vh = 0; js_throw(vrt, jobjv(js_err_sintaxis(vrt, vp->err, 0, vp->err_line))); }
    p->tok.type = TK_PUNCT; next(p); struct jlx *lx = lx_nuevo(p); p->bcap = fc.top = fi->lx = lx;
    struct jn *b = parse_fn_body(p); f->b = b; fi->strict = p->strict; fi->ncap += lx->cuenta; rt->de_casa = casa;
    fi->pz0 = fi->pz; fi->pz = 0; fi->nvn0 = v1; fi->ncap0 = v2; fi->uso = rt->epoca; if (!fi->fijo && !fi->dinamico) desp_mete(rt, f);
}
/* SOMA_1123_MEMORIA: lo analizado de una funcion que no se ha llamado en un rato se suelta, y si se la vuelve a llamar se analiza otra vez, como hace Chrome con su codigo. Una web
 * grande ejecuta una sola vez la mitad de lo que trae (cada modulo, su preparacion): en trivago.es eran 150 MB de analisis guardado. Se llama al empezar una recogida. Lo que
 * se este ejecutando no se pierde: las llamadas en marcha tienen en la pila las sentencias por las que van, y la pila cuenta como duena */
void js_codigo_suelta(struct jrt *rt)
{
    uint64_t t = web_now_ms(); int viejo = 2;
#if defined(WEB_HOST_TEST)
    { extern char *getenv(const char *); if (getenv("HL_SUELTA")) { viejo = 0; rt->epoca_t = 0; } }
#endif
    if (t - rt->epoca_t >= 3000u) { rt->epoca_t = t; rt->epoca++; }
    uint32_t w = 0; for (uint32_t i = 0; i < rt->ndesp; i++) {
        struct jn *f = rt->desp[i]; struct jfi *fi = (struct jfi *)f->p;
        if (fi->fijo || fi->dinamico) continue;
        if (fi == rt->bc_en) { rt->desp[w++] = f; continue; }            /* SOMA_1314: la que se esta traduciendo */
        if ((uint8_t)(rt->epoca - fi->uso) < viejo) { rt->desp[w++] = f; continue; }
        f->b = 0; fi->lx = 0; fi->bc = fi->bcc = 0; fi->vh = 0; fi->vhcap = 0; fi->nvn = fi->nvn0; fi->ncap = fi->ncap0; fi->pz = fi->pz0;
    }
    rt->ndesp = w;
}
/* con lo vivo ya marcado: las que no tiene nadie salen de la lista */
void js_codigo_poda(struct jrt *rt) { uint32_t w = 0; for (uint32_t i = 0; i < rt->ndesp; i++) if (js_gc_marcado(rt, rt->desp[i])) rt->desp[w++] = rt->desp[i]; rt->ndesp = w; }
