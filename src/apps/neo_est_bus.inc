/* SOMA_1439_NEOGEO_BUSCA: en Texto y en Codigo: buscar en todo el proyecto, ir a donde esta hecho algo, ver donde se usa y cambiarle el nombre en todas partes (incluido en
 * neo_est.c). Los resultados salen debajo del texto. Lo que hay en el programa lo dice neo_est_idx.inc */
struct hall { char r[96]; int l; uint32_t p, n; char t[140]; int m; };    /* n: cuantas letras; t: la linea, y m, donde empieza lo encontrado en ella */
#define HALL_MAX 500
static struct hall *g_ha; static int g_nha, g_ha_tot, g_ha_que, g_ha_desp; static char g_ha_t[64];   /* g_ha_que: 0 no se ve, 1 buscar, 2 donde se usa, 3 varias definiciones */
static struct rc g_rha; static struct { char r[96]; uint32_t p; } g_vu[24]; static int g_nvu;        /* g_vu: de donde se ha saltado */
static void su_explica(uint32_t p); static uint32_t g_bmp;                                                      /* donde se ha pulsado con el boton derecho */
static int ha_mas(const char *r, const char *t, uint32_t n, uint32_t p, uint32_t k)
{
    g_ha_tot++; if (g_nha >= HALL_MAX) return 0;
    if (!g_ha && !(g_ha = (struct hall *)kmalloc(sizeof *g_ha * HALL_MAX))) return 0;
    struct hall *h = &g_ha[g_nha++]; cpy(h->r, r, sizeof h->r); h->l = ix_linea(t, p); h->p = p; h->n = k; uint32_t a = p; while (a && t[a - 1] != '\n') a--;
    while (t[a] == ' ' || t[a] == '\t') a++;
    if (a > p) a = p;
    if (p - a > 60) { a = p - 50; while (((uint8_t)t[a] & 0xC0) == 0x80) a++; } uint32_t i = 0; while (a + i < n && t[a + i] != '\n' && t[a + i] != '\r' && i + 1 < sizeof h->t) { h->t[i] = t[a + i] == '\t' ? ' ' : t[a + i]; i++; } while (i && ((uint8_t)h->t[i - 1] & 0xC0) == 0x80 && a + i < n && ((uint8_t)t[a + i] & 0xC0) == 0x80) i--; h->t[i] = 0; h->m = (int)(p - a); return 1;
}
static void ha_vacia(int que, const char *t) { g_nha = g_ha_tot = 0; g_ha_que = que; g_ha_desp = 0; if (t != g_ha_t) cpy(g_ha_t, t, sizeof g_ha_t); }
/* todos los textos del proyecto; el motor, solo en la vista Experta, que es donde se ve */
static int bus_archivo(int i, char *r, uint32_t cap)
{
    static const char *const S[] = { "proyecto.txt", "textos.txt", "creditos.txt", "sonido/efectos.txt", "sonido/instrumentos.txt" };
    if (i < g_ncod) { cpy(r, "codigo/", cap); cat(r, g_cod[i], cap); return 1; } i -= g_ncod; if (g_desm) return 0;
    if (i < 5) { cpy(r, S[i], cap); return 1; } i -= 5; if (i < g_lpe.k) { ruta_de(r, cap, "personajes", g_lpe.n[i]); return 1; } i -= g_lpe.k; if (i < g_lni.k) { ruta_de(r, cap, "niveles", g_lni.n[i]); return 1; } i -= g_lni.k; if (i < g_lca.k) { ruta_de(r, cap, "sonido", g_lca.n[i]); return 1; } i -= g_lca.k;
    if (i < g_les.k) { ruta_de(r, cap, "escenas", g_les.n[i]); return 1; } i -= g_les.k; if (g_vista == 2 && i < g_nmot) { cpy(r, "motor/", cap); cat(r, g_mot[i], cap); return 1; } return 0;
}
static char min_(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static void busca_todo(const char *q)
{
    uint32_t k = sl(q); texto_cierra(); ha_vacia(1, q); if (!k) { g_ha_que = 0; return; } char r[96];
    for (int i = 0; bus_archivo(i, r, sizeof r); i++) { struct fich *f = fi(r); if (!f) continue; const char *t = (const char *)f->d; for (uint32_t p = 0; p + k <= f->n; p++) { uint32_t j = 0; while (j < k && min_(t[p + j]) == min_(q[j])) j++; if (j == k) { (void)ha_mas(r, t, f->n, p, k); p += k - 1; } } }
    g_ver++;
}
/* ---- saltar */
static void ir_marca(void) { if (g_pest != PE_TEXTO) return; if (g_nvu == 24) { memmove(g_vu, g_vu + 1, sizeof g_vu[0] * 23); g_nvu--; } cpy(g_vu[g_nvu].r, g_sel.ruta, 96); g_vu[g_nvu++].p = ce_cursor(); }
static int ir_a(const char *r, uint32_t p, uint32_t n) { struct fich *f = fi(r); if (!f) return 0; if (p > f->n) p = f->n; if (g_vista < 1) { g_vista = 1; arbol(); } if (!elige_ruta(r, PE_TEXTO, 0)) { avisa_("No est\303\241 entre los archivos del juego: ", r, 1); return 0; } if (g_pest != PE_TEXTO) elige_pest(PE_TEXTO, 0); ce_elige(p, n); g_ver++; return 1; }
/* ---- la palabra que hay en el cursor: su sitio en el texto que se esta editando, ya guardado */
struct pal_ { char r[96], n[40]; uint32_t a, b; const char *t; uint32_t tn; int arch, l, fun, as; char ant; };   /* as: es de ensamblador; ant: la letra de delante */
static int palabra(uint32_t p, struct pal_ *w)
{
    if (g_pest != PE_TEXTO) return 0;
    texto_cierra(); cpy(w->r, g_sel.ruta, sizeof w->r); struct fich *f = fi(w->r); if (!f || p > f->n) return 0;
    w->t = (const char *)f->d; w->tn = f->n; w->a = w->b = p; while (w->a && id_c(w->t[w->a - 1])) w->a--; while (w->b < f->n && id_c(w->t[w->b])) w->b++; if (w->b == w->a || w->b - w->a >= sizeof w->n || cifra(w->t[w->a])) return 0;
    memcpy(w->n, w->t + w->a, w->b - w->a); w->n[w->b - w->a] = 0; w->ant = w->a ? w->t[w->a - 1] : 0; ix_haz(); w->arch = ix_arch(w->r); w->l = ix_linea(w->t, w->a); w->fun = w->arch >= 0 ? ix_funcion(w->arch, w->l) : -1; w->as = acaba_en(w->r, ".asm");
    if (!w->as && w->arch >= 0) { struct lex x; uint32_t a, b; lex_abre(&x, w->t, w->tn, 0); while (lex_id(&x, &a, &b) && a < w->a) { } w->as = x.en; }
    return 1;
}
/* lo que hay entre dos etiquetas de las de verdad: ahi valen las que empiezan por un punto */
static void tramo(const struct pal_ *w, uint32_t *a, uint32_t *b)
{
    int arch = w->arch; *a = 0; *b = w->tn; for (int i = 0; i < g_nix; i++) if (g_ix[i].arch == arch && (g_ix[i].que == SI_ETQ || g_ix[i].que == SI_FUN)) { if (g_ix[i].p <= w->a && g_ix[i].p > *a) *a = g_ix[i].p; if (g_ix[i].p > w->a && g_ix[i].p < *b) *b = g_ix[i].p; }
}
/* que es: 0 no se sabe, 1 un nombre de fuera, 2 uno de dentro de su funcion, 3 un campo, 4 una etiqueta con punto. *s: cual, en g_ix (-1 si no hay uno solo); st: la estructura del campo */
static int que_es(const struct pal_ *w, int *s, char *st)
{
    *s = -1; st[0] = 0; if (w->arch < 0) return 0;
    if (w->as && w->ant == '.') return 4;
    if (!w->as && w->ant == '.') { if (tipo_antes(w->t, w->a - 1, w->fun, st)) { *s = ix_campo(st, w->n); if (*s >= 0) return 3; st[0] = 0; } if (w->t[w->b] == '(') { *s = ix_global(w->n); if (*s >= 0 && g_ix[*s].que == SI_FUN) return 1; *s = -1; }   /* b.mueve(3) es mueve(b, 3) */
        int n = 0; for (int i = 0; i < g_nix; i++) if (g_ix[i].que == SI_CAMPO && igual(g_ix[i].n, w->n)) { n++; *s = i; } if (n == 1) cpy(st, g_ix[*s].due, 40); else *s = -1; return n ? 3 : 0; }
    for (int i = 0; i < g_nix; i++) if (g_ix[i].que == SI_CAMPO && g_ix[i].arch == w->arch && g_ix[i].p == w->a) { *s = i; cpy(st, g_ix[i].due, 40); return 3; }
    if (!w->as) { *s = ix_local(w->fun, w->n); if (*s >= 0) { uint32_t q = blancos(w->t, w->b, w->tn); int d = 0; for (uint32_t i = w->a; i && w->t[i - 1] != '\n'; i--) { char c = w->t[i - 1]; d += c == '('; d -= c == ')'; } if (!(d > 0 && w->t[q] == '=' && w->t[q + 1] != '=')) return 2; } }
    /* "Golpe(dano=5)": el campo de la estructura que se esta haciendo */
    { uint32_t q = blancos(w->t, w->b, w->tn); if (!w->as && w->t[q] == '=' && w->t[q + 1] != '=') { int d = 0; for (uint32_t i = w->a; i; i--) { char c = w->t[i - 1]; if (c == ')' || c == ']') d++; else if ((c == '(' || c == '[') && d) d--; else if (c == '(') { uint32_t b = i - 1, a = b; while (a && id_c(w->t[a - 1])) a--; char f[40]; if (b > a && b - a < sizeof f) { memcpy(f, w->t + a, b - a); f[b - a] = 0; int g = ix_global(f); if (g >= 0 && g_ix[g].que == SI_STRUCT) { *s = ix_campo(f, w->n); if (*s >= 0) { cpy(st, f, 40); return 3; } } if (g >= 0 && g_ix[g].que == SI_FUN) { *s = ix_local(g, w->n); if (*s >= 0 && g_ix[*s].que == SI_PARAM) return 2; } } break; }   /* suma(b=2): el b de suma */ else if (c == '\n' && i > 1 && w->t[i - 2] == '\n') break; } } }
    *s = ix_global(w->n); return *s >= 0 ? 1 : 0;
}
/* un nombre de los que hace SOMA con los del proyecto: P_HEROE, M_CAMPO, S_SALTO, E_PRINCIPIO, N_... ; o, en las fichas, el nombre tal cual */
static int de_datos(const char *n, char *r, uint32_t cap, uint32_t *p)
{
    char q[40]; const char *z = n; int k = n[0] && n[1] == '_' ? n[0] : 0; if (k) z += 2; uint32_t i = 0; for (; z[i] && i + 1 < sizeof q; i++) q[i] = k ? min_(z[i]) : z[i]; q[i] = 0; *p = 0;
    if ((!k || k == 'P') && en_lista(&g_lpe, q) >= 0) { ruta_de(r, cap, "personajes", q); return 1; } if ((!k || k == 'M') && en_lista(&g_lca, q) >= 0) { ruta_de(r, cap, "sonido", q); return 1; } if ((!k || k == 'E') && en_lista(&g_les, q) >= 0) { ruta_de(r, cap, "escenas", q); return 1; } if ((!k || k == 'N') && en_lista(&g_lni, q) >= 0) { ruta_de(r, cap, "niveles", q); return 1; }
    if ((!k || k == 'S') && en_lista(&g_lef, q) >= 0) { struct fich *f = fi("sonido/efectos.txt"); const char *v, *l = f ? dt_linea((const char *)f->d, q, sl(q), &v) : 0; if (l) { cpy(r, "sonido/efectos.txt", cap); *p = (uint32_t)(salta(l) - (const char *)f->d); return 1; } }
    return 0;
}
static int bus_def(uint32_t p)                                            /* F12 */
{
    struct pal_ w; if (!palabra(p, &w)) { avisa_("Pon el cursor en un nombre.", "", 0); return 0; } int s; char st[40]; int q = que_es(&w, &s, st);
    if (q == 4) { uint32_t a, b; tramo(&w, &a, &b); uint32_t k = sl(w.n); for (uint32_t i = a; i + k + 1 < b; i++) if (w.t[i] == '.' && !id_c(i ? w.t[i - 1] : 0) && empieza(w.t + i + 1, w.n) && w.t[i + 1 + k] == ':') { ir_marca(); return ir_a(w.r, i + 1, k); } }
    if (s >= 0) { struct simb *z = &g_ix[s]; if (z->arch == w.arch && z->p == w.a) { avisa_("Est\303\241 aqu\303\255: ", w.n, 0); return 1; } char r[96]; cpy(r, g_ixf[z->arch], sizeof r); uint32_t pp = z->p, n = sl(z->n); ir_marca(); return ir_a(r, pp, n); }
    if (q == 3) { ha_vacia(3, w.n); for (int i = 0; i < g_nix; i++) if (g_ix[i].que == SI_CAMPO && igual(g_ix[i].n, w.n)) { struct fich *f = fi(g_ixf[g_ix[i].arch]); if (f) (void)ha_mas(g_ixf[g_ix[i].arch], (const char *)f->d, f->n, g_ix[i].p, sl(w.n)); } g_ver++; return 1; }
    char r[96]; uint32_t pp; for (int i = 0; i < 2 && w.arch >= 0; i++) { cpy(r, i ? "motor/" : "codigo/", sizeof r); cat(r, w.n, sizeof r); cat(r, ".ns", sizeof r); if (ix_arch(r) >= 0) { ir_marca(); return ir_a(r, 0, 0); } }
    if (de_datos(w.n, r, sizeof r, &pp)) { ir_marca(); return ir_a(r, pp, pp ? sl(w.n) - (w.n[1] == '_' ? 2 : 0) : 0); }
    if (w.arch >= 0 && !w.as && es_clave(w.n, sl(w.n))) avisa_(w.n, " es del lenguaje.", 0); else if (de_soma(w.n, st)) avisa_(w.n, " lo hace SOMA con los datos del proyecto.", 0); else avisa_("No encuentro d\303\263nde se hace: ", w.n, 1);
    return 0;
}
/* ---- donde se usa. Llama a una funcion con cada sitio; las del motor tambien cuentan */
static int g_dudas;                                                       /* de un campo: los sitios en los que no se sabe de que estructura es lo de delante del punto */
typedef void (*uso_f)(const char *r, const char *t, uint32_t n, uint32_t a, uint32_t b);
static void uso_apunta(const char *r, const char *t, uint32_t n, uint32_t a, uint32_t b) { (void)ha_mas(r, t, n, a, b - a); }
static int usos(const struct pal_ *w, int q, int s, const char *st, uso_f F)   /* cuantos */
{
    int n = 0; uint32_t k = sl(w->n), a, b; struct lex x; g_dudas = 0;
    for (int i = 0; i < g_nixf; i++) {
        if ((q == 4 || !q || (q == 2 && g_ix[s].que != SI_PARAM)) && i != w->arch) continue;
        struct fich *f = fi(g_ixf[i]); if (!f) continue; const char *t = (const char *)f->d; int as = acaba_en(g_ixf[i], ".asm"); uint32_t ta = 0, tb = f->n; if (q == 4) tramo(w, &ta, &tb); int l = 1; uint32_t pl = 0;
        lex_abre(&x, t, f->n, as);
        while (lex_id(&x, &a, &b)) {
            if (b - a != k || !es_id(t + a, k, w->n) || a < ta || a >= tb) continue;
            char c = a ? t[a - 1] : 0; int ens = as || x.en, sale = 0; for (; pl < a; pl++) l += t[pl] == '\n';
            if (q == 4) sale = ens && c == '.';
            else if (q == 3) {                                            /* un campo: detras de un punto de su estructura, donde se declara y al hacer una */
                if (ens) continue;
                struct pal_ v; v.t = t; v.tn = f->n; v.a = a; v.b = b; v.arch = i; v.l = l; v.as = 0; v.ant = c; memcpy(v.n, w->n, sizeof v.n); v.fun = ix_funcion(i, l); int z; char s2[40]; if (que_es(&v, &z, s2) != 3) continue;
                if (s2[0]) sale = igual(s2, st); else if (!empieza(g_ixf[i], "motor/")) g_dudas++;
            } else if (c != '.' || (q == 1 && t[b] == '(' && !ens)) {
                int g = ix_funcion(i, l), z = -1, c2; char s2[40]; if (ens && !as) c2 = c == '{' && (z = ix_local(g, w->n)) >= 0 ? 2 : 1;   /* en el ensamblador, las de la funcion van entre llaves */
                else { struct pal_ v; v.t = t; v.tn = f->n; v.a = a; v.b = b; v.arch = i; v.l = l; v.fun = g; v.as = ens; v.ant = c; memcpy(v.n, w->n, sizeof v.n); c2 = que_es(&v, &z, s2); }
                sale = q == 2 ? c2 == 2 && z == s : c2 < 2;
            }
            if (sale) { n++; F(g_ixf[i], t, f->n, a, b); }
        }
    }
    return n;
}
static void bus_usos(uint32_t p)                                          /* Mayus y F12 */
{
    struct pal_ w; if (!palabra(p, &w)) { avisa_("Pon el cursor en un nombre.", "", 0); return; } if (w.arch < 0) { busca_todo(w.n); return; }
    int s; char st[40]; int q = que_es(&w, &s, st); ha_vacia(2, w.n); (void)usos(&w, q ? q : 1, s, st, uso_apunta); g_ver++;
}
/* ---- cambiarle el nombre */
static char g_ren[40]; static struct { char r[96]; uint32_t a, b; } *g_rl; static int g_nrl, g_crl;   /* primero se apuntan todos, y luego se cambian: mientras, el indice vale */
static void ren_uno(const char *r, const char *t, uint32_t n, uint32_t a, uint32_t b)
{
    (void)t; (void)n; if (g_nrl == g_crl) { int c = g_crl ? g_crl * 2 : 256; void *q = kmalloc(sizeof *g_rl * (size_t)c); if (!q) return; if (g_rl) { memcpy(q, g_rl, sizeof *g_rl * (size_t)g_nrl); kfree(g_rl); } g_rl = q; g_crl = c; }
    cpy(g_rl[g_nrl].r, r, 96); g_rl[g_nrl].a = a; g_rl[g_nrl++].b = b;
}
static void ren_cambia(void)
{
    uint32_t k = sl(g_ren); for (int i = 0, j; i < g_nrl; i = j) {
        for (j = i; j < g_nrl && igual(g_rl[j].r, g_rl[i].r); j++) { }
        struct fich *f = fi(g_rl[i].r); uint8_t *d = f ? (uint8_t *)kmalloc(f->n + (size_t)(j - i) * k + 1) : 0; if (!d) continue;
        uint32_t o = 0, u = 0; for (int m = i; m < j; m++) { memcpy(d + o, f->d + u, g_rl[m].a - u); o += g_rl[m].a - u; memcpy(d + o, g_ren, k); o += k; u = g_rl[m].b; } memcpy(d + o, f->d + u, f->n - u); o += f->n - u; d[o] = 0; fi_pon(g_rl[i].r, d, o, 0);
    }
}
static int ix_suya(int s) { while (s > 0 && g_ix[s].que != SI_FUN) s--; return s; }   /* la funcion de una de dentro */
static uint32_t g_ren_p;
static void bus_ren_pide(uint32_t p)                                      /* F2 */
{
    struct pal_ w; if (!palabra(p, &w)) { avisa_("Pon el cursor en el nombre que quieras cambiar.", "", 0); return; } int s; char st[40], r[96]; uint32_t pp; int q = que_es(&w, &s, st);
    if (!q) { if (de_datos(w.n, r, sizeof r, &pp)) avisa_("Ese nombre se cambia en el \303\241rbol, con el l\303\241piz, y cambia tambi\303\251n aqu\303\255.", "", 0); else if (es_clave(w.n, sl(w.n))) avisa_(w.n, " es del lenguaje: no se le puede cambiar el nombre.", 1); else avisa_("No encuentro d\303\263nde se hace: ", w.n, 1); return; }
    if (q == 3 && !st[0]) { avisa_("Hay varias estructuras con ese campo. P\303\263nte donde se declara, en la que quieras cambiar.", "", 1); return; }
    if (q != 4 && s >= 0 && empieza(g_ixf[g_ix[s].arch], "motor/") && !empieza(w.r, "motor/")) { avisa_(w.n, " es del motor. Si quieres cambiarlo, hazlo desde su archivo.", 1); return; }
    ha_vacia(2, w.n); int n = usos(&w, q, s, st, uso_apunta), arch = 0; for (int i = 0; i < g_nha; i++) arch += !i || !igual(g_ha[i].r, g_ha[i - 1].r); char t[200] = "Sale "; num(t, sizeof t, n); cat(t, n == 1 ? " vez" : " veces", sizeof t); if (arch > 1) { cat(t, ", en ", sizeof t); num(t, sizeof t, arch); cat(t, " archivos", sizeof t); } cat(t, q == 2 ? ", solo dentro de su funci\303\263n." : ".", sizeof t); if (g_dudas) { cat(t, " En otros ", sizeof t); num(t, sizeof t, g_dudas); cat(t, " no se sabe de qu\303\251 estructura es, y se quedan igual: m\303\255ralos.", sizeof t); } else cat(t, " Lo que ponga en los comentarios y en los textos se queda como est\303\241.", sizeof t);
    g_ren_p = w.a; g_ha_que = 0; dlg_abre(D_BREN, "Cambiar el nombre", t, "Cambiarlo", w.n, w.r);
}
static void bus_ren(const char *nuevo)
{
    struct pal_ w; uint32_t k = sl(nuevo); if (!igual(g_sel.ruta, g_dlg.arg) || !palabra(g_ren_p, &w) || igual(w.n, nuevo)) return;
    int bien = k > 0 && k < 40 && id_ini(nuevo[0]); for (uint32_t i = 0; i < k; i++) if (!id_c(nuevo[i]) || (uint8_t)nuevo[i] >= 0x80) bien = 0;
    if (!bien) { avisa_("Un nombre lleva letras, cifras y _, sin espacios ni tildes, y no empieza por una cifra: ", nuevo, 1); return; }
    int s; char st[40]; int q = que_es(&w, &s, st); if (!q) return;
    if (!w.as && es_clave(nuevo, k)) { avisa_(nuevo, " es del lenguaje. Elige otro.", 1); return; }
    /* que no este cogido */
    int ya = q == 3 ? ix_campo(st, nuevo) >= 0 : q == 2 ? ix_local(ix_suya(s), nuevo) >= 0 || ix_global(nuevo) >= 0 : q == 1 ? ix_global(nuevo) >= 0 : 0; if (q == 1) for (int i = 0; i < g_nix && !ya; i++) if ((g_ix[i].que == SI_LOCAL || g_ix[i].que == SI_PARAM) && igual(g_ix[i].n, nuevo) && !empieza(g_ixf[g_ix[i].arch], "motor/")) ya = 1;
    if (q == 4) { struct pal_ v = w; cpy(v.n, nuevo, sizeof v.n); ha_vacia(0, ""); ya = usos(&v, 4, -1, "", uso_apunta) > 0; g_ha_que = 0; }
    if (ya) { avisa_("Ya hay algo que se llama as\303\255: ", nuevo, 1); return; }
    cpy(g_ren, nuevo, sizeof g_ren); g_nrl = 0; uint32_t cur = w.a; char r[96]; cpy(r, w.r, sizeof r); int ant = (int)sl(w.n);
    /* los de antes del cursor en este archivo lo corren */
    (void)usos(&w, q, s, st, ren_uno); int antes = 0; for (int i = 0; i < g_nrl; i++) antes += igual(g_rl[i].r, r) && g_rl[i].a < w.a;
    g_des_uno = 1; ren_cambia(); g_des_uno = 0; ix_haz(); (void)ir_a(r, (uint32_t)((int)cur + antes * ((int)k - ant)), k);
    char m[60]; m[0] = 0; cat(m, "Cambiado en ", sizeof m); num(m, sizeof m, g_nrl); cat(m, g_nrl == 1 ? " sitio." : " sitios.", sizeof m); avisa(m);
}
/* ---- cambiar en todas partes lo que se ha buscado */
static void bus_cambia(const char *por)
{
    if (g_ha_que != 1 || !g_ha_t[0]) return;
    char q[64]; cpy(q, g_ha_t, sizeof q); uint32_t k = sl(q), kn = sl(por); int tot = 0, arch = 0; char r[96]; texto_cierra(); g_des_uno = 1;
    for (int i = 0; bus_archivo(i, r, sizeof r); i++) {
        struct fich *f = fi(r); if (!f) continue; const char *t = (const char *)f->d; int n = 0; for (uint32_t p = 0; p + k <= f->n; p++) { uint32_t j = 0; while (j < k && min_(t[p + j]) == min_(q[j])) j++; if (j == k) { n++; p += k - 1; } } if (!n) continue;
        uint8_t *d = (uint8_t *)kmalloc(f->n + (size_t)n * kn + 1); if (!d) break;
        uint32_t o = 0; for (uint32_t p = 0; p < f->n; ) { uint32_t j = 0; while (j < k && p + j < f->n && min_(t[p + j]) == min_(q[j])) j++; if (j == k) { memcpy(d + o, por, kn); o += kn; p += k; } else d[o++] = (uint8_t)t[p++]; } d[o] = 0; fi_pon(r, d, o, 0); tot += n; arch++;
    }
    g_des_uno = 0; if (g_pest == PE_TEXTO) texto_abre(g_sel.ruta, 0); char m[80]; m[0] = 0; cat(m, "Cambiado en ", sizeof m); num(m, sizeof m, tot); cat(m, " sitios de ", sizeof m); num(m, sizeof m, arch); cat(m, arch == 1 ? " archivo. Se deshace de una vez." : " archivos. Se deshace de una vez.", sizeof m); busca_todo(por); avisa(m);
}
/* ---- lo que se ve: una barra debajo del texto y, encima de ella, lo encontrado */
#define BUS_H 34
static int bus_alto(int ch) { if (!g_ha_que) return BUS_H; int h = 34 + (g_nha ? g_nha : 1) * 22 + 8, m = ch * 2 / 5; return BUS_H + (h < m ? h : m); }
static void pinta_bus(int x, int y, int w, int h)
{
    int by = y + h - BUS_H; g_rha.w = 0; rect(x, y, w, h, K_PANEL); rect(x, by, w, 1, K_LINE);
    if (g_ha_que) {
        rect(x, y, w, 1, K_LINE); char t[160]; t[0] = 0; cat(t, g_ha_que == 1 ? "\302\253" : g_ha_que == 2 ? "Se usa \302\253" : "Hay varios \302\253", sizeof t); cat(t, g_ha_t, sizeof t); cat(t, "\302\273: ", sizeof t); num(t, sizeof t, g_ha_tot); cat(t, g_ha_tot == 1 ? " vez" : " veces", sizeof t); if (g_ha_tot > g_nha) { cat(t, ". Aqu\303\255, las ", sizeof t); num(t, sizeof t, g_nha); cat(t, " primeras", sizeof t); }
        int xd = x + w - 34; (void)boton(xd, y + 4, 26, 26, I_CIERRA, 0, 0, A_BUS, 5, "Cerrar la lista"); if (g_ha_que == 1 && g_nha) { int q = tw("Cambiarlo por\342\200\246", 13, 0) + 22; xd -= q + 6; (void)boton(xd, y + 4, q, 26, 0, "Cambiarlo por\342\200\246", 0, A_BUS, 6, "En todos los archivos de la lista. Se deshace de una vez"); } txc(x + 14, y + 2, xd - x - 24, 30, t, 13, K_TXT, WF_BOLD);
        int ly = y + 34, lh = by - ly - 4; g_rha.x = x; g_rha.y = ly; g_rha.w = w; g_rha.h = lh; if (g_ha_desp > g_nha * 22 - lh) g_ha_desp = g_nha * 22 - lh; if (g_ha_desp < 0) g_ha_desp = 0;
        if (!g_nha) tx(x + 14, ly, 22, "No sale en ning\303\272n sitio.", 13, K_DIM, 0);
        corta(x, ly, w, lh); for (int i = g_ha_desp / 22; i < g_nha && i * 22 - g_ha_desp < lh; i++) {
            struct hall *q = &g_ha[i]; int f = ly + i * 22 - g_ha_desp, b = bajo(A_BUSR, i); if (b) rr(x + 6, f, w - 12, 22, 5, K_CAJA2); char d[80]; const char *z = q->r; for (const char *p = q->r; *p; p++) if (*p == '/') z = p + 1; cpy(d, z, sizeof d); cat(d, ":", sizeof d); num(d, sizeof d, q->l); txc(x + 14, f, 170, 22, d, 12, K_DIM, 0);
            char a[140], c[140]; uint32_t m = (uint32_t)q->m; cpy(a, q->t, m + 1 < sizeof a ? m + 1 : sizeof a); cpy(c, q->t + (m < sl(q->t) ? m : sl(q->t)), q->n + 1 < sizeof c ? q->n + 1 : sizeof c); int xx = x + 190, la = tw(a, 12, WF_FAM_MONO), lc = tw(c, 12, WF_FAM_MONO); tx(xx, f, 22, a, 12, 0x00B4BED0u, WF_FAM_MONO); rr(xx + la - 1, f + 3, lc + 2, 16, 3, 0x005B4A10u); tx(xx + la, f, 22, c, 12, 0x00FFE3A0u, WF_FAM_MONO); if (m + q->n < sl(q->t)) tx(xx + la + lc, f, 22, q->t + m + q->n, 12, 0x00B4BED0u, WF_FAM_MONO);
            zona(x + 6, f < ly ? ly : f, w - 12, 22, A_BUSR, i); } corta_no();
        if (g_nha * 22 > lh) { int t2 = lh * lh / (g_nha * 22); if (t2 < 14) t2 = 14; rr(x + w - 5, ly + (int)((int64_t)g_ha_desp * (lh - t2) / (g_nha * 22 - lh)), 3, t2, 1, 0x003A475Fu); }
    }
    int xx = x + 8; xx += boton(xx, by + 4, 0, 27, I_OJO, "Buscar en todo", 0, A_BUS, 0, "En todos los archivos del proyecto (Ctrl+May\303\272s+F). Con Ctrl+F, solo en este") + 6;
    if (es_codigo(g_sel.ruta)) { xx += boton(xx, by + 4, 0, 27, 0, "Ir a donde se hace", 0, A_BUS, 1, "Donde est\303\241 hecho lo que hay en el cursor (F12). Tambi\303\251n con el bot\303\263n derecho") + 6; xx += boton(xx, by + 4, 0, 27, 0, "D\303\263nde se usa", 0, A_BUS, 2, "Todos los sitios en los que sale (May\303\272s+F12)") + 6; xx += boton(xx, by + 4, 0, 27, I_LAPIZ, "Cambiar el nombre", 0, A_BUS, 3, "En todo el programa de una vez (F2)") + 6; }
    if (g_nvu) (void)boton(x + w - 78, by + 4, 70, 27, 0, "Volver", 0, A_BUS, 4, "A donde estabas antes de saltar (Alt+izquierda)");
}
static void bus_volver(void) { if (!g_nvu) return; g_nvu--; char r[96]; cpy(r, g_vu[g_nvu].r, sizeof r); (void)ir_a(r, g_vu[g_nvu].p, 0); }
static void bus_pide(void)
{
    char v[60]; v[0] = 0; if (g_pest == PE_TEXTO) { uint32_t n, p = ce_cursor(); const char *t = ce_text(&n); int l, c, k, s; ce_status(&l, &c, &k, &s); uint32_t a = p, b = p; if (s > 0 && s < 50) { while (a && id_c(t[a - 1])) a--; while (b < n && id_c(t[b])) b++; if (b - a < 50 && b > a) { memcpy(v, t + a, b - a); v[b - a] = 0; } } }
    dlg_abre(D_BUSCA, "Buscar en todo el proyecto", "En el c\303\263digo, los personajes, los niveles, las canciones y los textos. May\303\272sculas y min\303\272sculas dan igual.", "Buscar", v[0] ? v : g_ha_que == 1 ? g_ha_t : "", 0);
}
static int bus_accion(int a, int v)
{
    if (a == A_BUSR) { if (v < g_nha) { struct hall h = g_ha[v]; ir_marca(); (void)ir_a(h.r, h.p, h.n); } return 1; }
    if (a != A_BUS) return 0;
    switch (v) {
    case 0: bus_pide(); break;
    case 1: (void)bus_def(ce_cursor()); break;
    case 2: bus_usos(ce_cursor()); break;
    case 3: bus_ren_pide(ce_cursor()); break;
    case 4: bus_volver(); break;
    case 5: g_ha_que = 0; break;
    case 6: dlg_abre(D_BUSC2, "Cambiarlo en todas partes", "Pon lo que va en su lugar. Se cambia tal cual, tambi\303\251n dentro de los comentarios y de los textos. Para el nombre de una funci\303\263n o de una variable es mejor Cambiar el nombre.", "Cambiarlo", g_ha_t, 0); break;
    default: break;
    }
    return 1;
}
/* con el boton derecho, encima de una palabra */
static int bus_derecho(int mx, int my)
{
    uint32_t p; if (g_pest != PE_TEXTO || !es_codigo(g_sel.ruta) || !ce_raton_en(mx, my, &p)) return 0;
    uint32_t n; const char *t = ce_text(&n); if (p >= n || !id_c(t[p])) return 0;
    uint32_t a = p, b = p; while (a && id_c(t[a - 1])) a--; while (b < n && id_c(t[b])) b++; ce_elige(a, b - a); g_bmp = a; pop_abre(mx, my + 8, 260, A_BUSM, "", ""); pop_mas("Ir a donde se hace|F12"); pop_mas("Ver d\303\263nde se usa|May\303\272s+F12"); pop_mas("Cambiar el nombre|F2"); pop_mas("Buscarlo en todo"); pop_mas("Qu\303\251 es"); return 1;
}
static int bus_pop(int a, const char *t)
{
    if (a != A_BUSM) return 0;
    if (t[0] == 'I') (void)bus_def(g_bmp); else if (t[0] == 'V') bus_usos(g_bmp); else if (t[0] == 'C') bus_ren_pide(g_bmp); else if (t[0] == 'Q') su_explica(g_bmp); else { struct pal_ w; if (palabra(g_bmp, &w)) { char n[40]; cpy(n, w.n, sizeof n); busca_todo(n); } } return 1;
}
