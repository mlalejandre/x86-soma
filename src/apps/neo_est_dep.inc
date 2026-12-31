/* SOMA_1419_NEOGEO_DEPURADOR: el juego por dentro (incluido en neo_est.c): en que se va el tiempo, que vale cada variable y pararse en una linea */
struct trozo { uint32_t d; uint16_t a; uint16_t l; };                     /* donde empieza, y de que linea de que archivo sale */
#define DEP_ARCH 48
#define DEP_FUN 6000
static struct trozo *g_tr; static uint32_t g_ntr, g_tr_ver, g_tr_fin; static char g_ta[DEP_ARCH][64]; static int g_nta;
static uint32_t *g_tcor, *g_tcic, *g_tvec, *g_tsum, g_tcua; static int g_dep_on, g_dep_hay;   /* g_tsum: lo de los ultimos segundos, por linea, en ciclos por cuadro */
struct fundep { char n[48]; uint32_t d, fin, cic, vec; int a, l; }; static struct fundep *g_fd; static int g_nfd;
struct parada { char r[64]; int l; }; static struct parada g_par[16]; static int g_npar;
static int g_dep_foto; static struct ngd_foto g_df; static uint8_t *g_df_ram; static char g_dep_busca[40]; static struct tfield g_dtfb; static int g_dep_desp, g_dep_desf; static char g_dep_abre[8][40]; static int g_ndab;
static int dep_ver_n;
/* SOMA_1434_NEOGEO_DESMONTADO: un juego desmontado puede tener cientos de miles de instrucciones, y una linea es una instruccion. Si no caben (g_dep_parte), los
 * trozos son las rutinas y donde hay una parada; la linea exacta se busca en salida/lineas.txt, que va por orden */
static uint32_t g_dep_caben = NGD_MAX; static int g_dep_parte; static uint32_t g_par_ver, g_par_leido;
static uint32_t dep_hexa(const char *p) { uint32_t v = 0; for (int i = 0; i < 8 && *p && *p != ' '; i++) { int c = *p++; v = v << 4 | (uint32_t)(c <= '9' ? c - '0' : (c | 32) - 'a' + 10); } return v; }
/* SOMA_1426_NEOGEO_PASOS: el paso que se ha pedido y de que linea salio; la variable vigilada; y que se ve en "Por dentro" (0 tiempo y variables, 1 el video) */
static int g_dep_modo, g_dep_a0, g_dep_l0, g_dep_rep, g_dep_que; static uint64_t g_dep_t;
static char g_vig_n[56], g_vig_t[32]; static uint32_t g_vig_d, g_vig_base; static uint32_t g_vneo_ver = 1;
static int dep_tam(const char *t) { return empieza(t, "u8") || empieza(t, "i8") || empieza(t, "bool") ? 1 : empieza(t, "u16") || empieza(t, "i16") ? 2 : 4; }
static int dep_trozo(uint32_t pc) { if (!g_ntr || pc < g_tr[0].d || pc >= g_tr_fin) return -1; uint32_t a = 0, b = g_ntr; while (b - a > 1) { uint32_t m = (a + b) >> 1; if (g_tr[m].d <= pc) a = m; else b = m; } return (int)a; }
static int dep_arch_n(const char *q, uint32_t L) { for (int i = 0; i < g_nta; i++) if (sl(g_ta[i]) == L && empieza(q, g_ta[i])) return i; return -1; }
static int dep_sitio(uint32_t pc, int *a, int *l)                         /* de que archivo y linea sale; 0 si no es del programa */
{
    int ti = dep_trozo(pc); *a = ti >= 0 ? g_tr[ti].a : -1; *l = ti >= 0 ? g_tr[ti].l : 0; if (!g_dep_parte) return ti >= 0;
    struct fich *f = fi("salida/lineas.txt"); if (!f || !f->n) return ti >= 0;
    const char *t = (const char *)f->d; uint32_t lo = 0, hi = f->n;      /* [lo: el principio de una linea que no pasa de pc */
    while (lo < hi) { uint32_t m = lo + (hi - lo) / 2; while (m > lo && t[m - 1] != '\n') m--; uint32_t e = m; while (e < f->n && t[e] != '\n') e++; if (t[m] == 'p' && dep_hexa(t + m + 2) <= pc) { if (e + 1 >= hi) { lo = m; break; } uint32_t s = e + 1; if (dep_hexa(t + s + 2) > pc) { lo = m; break; } lo = s; } else { if (m == lo) break; hi = m; } }
    if (t[lo] != 'p' || pc - dep_hexa(t + lo + 2) > 10) { *a = -1; *l = 0; return 0; }
    const char *q = t + lo + 2; while (*q && *q != ' ') q++;
    q = salta(q); uint32_t L = 0; while (q[L] && q[L] != ':' && q[L] != '\n') L++;
    *a = dep_arch_n(q, L); const char *z = q + L + 1; (void)entero(&z, l); return *a >= 0;
}
static uint32_t dep_base(const char *n) { struct fich *s = fi("salida/simbolos.txt"); char b[56]; cpy(b, n, sizeof b); for (char *p = b; *p; p++) if (*p == '.' || *p == '[') { *p = 0; break; } return s ? simbolo((const char *)s->d, b) : 0; }
static void dep_lee(void)                                                 /* salida/lineas.txt y salida/simbolos.txt del ultimo montaje */
{
    struct fich *f = fi("salida/lineas.txt"), *s = fi("salida/simbolos.txt"); if (!f || !s) { g_ntr = 0; g_nfd = 0; return; }
    if (g_tr_ver == f->ver + s->ver * 7919u && g_ntr && (!g_dep_parte || g_par_leido == g_par_ver)) return;
    if (!g_tr) { g_tr = (struct trozo *)kmalloc(sizeof *g_tr * (NGD_MAX + 1)); g_tcor = (uint32_t *)kmalloc((NGD_MAX + 1) * 4); g_tcic = (uint32_t *)kmalloc((NGD_MAX + 2) * 4); g_tvec = (uint32_t *)kmalloc((NGD_MAX + 2) * 4); g_tsum = (uint32_t *)kmalloc((NGD_MAX + 2) * 4); g_fd = (struct fundep *)kmalloc(sizeof *g_fd * DEP_FUN); if (!g_tr || !g_tcor || !g_tcic || !g_tvec || !g_tsum || !g_fd) { g_ntr = 0; return; } }
    g_tr_ver = f->ver + s->ver * 7919u; g_ntr = 0; g_nta = 0; g_dep_hay = 0; memset(g_tsum, 0, (NGD_MAX + 2) * 4); int ua = -1;
    /* SOMA_1434: si no caben todas, las que empiezan una rutina y las de las paradas */
    g_par_leido = g_par_ver; g_dep_parte = 0; uint32_t tot = 0; const char *sp = (const char *)s->d; uint8_t vista[16] = { 0 }; if (g_desm) for (uint32_t i = 0; i < f->n; i++) tot += f->d[i] == '\n';
    g_dep_parte = tot > g_dep_caben;
    for (const char *p = (const char *)f->d; *p && g_ntr < NGD_MAX; ) {   /* p 000122 motor/arranque.asm:18 */
        const char *e = p; while (*e && *e != '\n') e++;
        if (p[0] == 'p' && p[1] == ' ') {
            uint32_t v = 0; const char *q = p + 2; while (q < e && *q != ' ') { int c = *q++; v = v << 4 | (uint32_t)(c <= '9' ? c - '0' : (c | 32) - 'a' + 10); } q = salta(q); const char *d = e; while (d > q && *d != ':') d--;
            uint32_t L = (uint32_t)(d - q); int l = 0; const char *z = d + 1; (void)entero(&z, &l); int vale = 1;
            if (g_dep_parte) {
                vale = 0; while (*sp && dep_hexa(sp) < v) { while (*sp && *sp != '\n') sp++; if (*sp) sp++; }
                if (*sp && dep_hexa(sp) == v && g_ntr < g_dep_caben - 64) vale = 1;
                for (int i = 0; i < g_npar; i++) if (!vista[i] && l >= g_par[i].l && sl(g_par[i].r) == L && empieza(q, g_par[i].r)) { vista[i] = 1; vale = 1; }
            }
            if (L < 64 && l > 0) {
                if (ua < 0 || sl(g_ta[ua]) != L || !empieza(q, g_ta[ua])) { ua = -1; for (int i = 0; i < g_nta; i++) if (sl(g_ta[i]) == L && empieza(q, g_ta[i])) ua = i; if (ua < 0 && g_nta < DEP_ARCH) { memcpy(g_ta[g_nta], q, L); g_ta[g_nta][L] = 0; ua = g_nta++; } }
                if (ua >= 0 && vale) { struct trozo *t = g_ntr ? &g_tr[g_ntr - 1] : 0; if (!t || (v > t->d && (t->a != ua || t->l != l))) { t = &g_tr[g_ntr++]; t->d = v; t->a = (uint16_t)ua; t->l = (uint16_t)(l > 65535 ? 65535 : l); } } }
        }
        p = *e ? e + 1 : e;
    }
    g_nfd = 0; for (const char *p = (const char *)s->d; *p && g_nfd < DEP_FUN; ) {
        const char *e = p; while (*e && *e != '\n') e++;
        uint32_t v = 0; const char *q = p; while (q < e && *q != ' ') { int c = *q++; v = v << 4 | (uint32_t)(c <= '9' ? c - '0' : (c | 32) - 'a' + 10); }
        if (q[0] == ' ' && q[1] == 'p') { q = salta(q + 2); int mal = 0; for (const char *z = q; z < e; z++) mal |= *z == '.'; if (empieza(q, "_fin_") || empieza(q, "_texto") || (q[0] == '_' && q[1] == 'L' && cifra(q[2]))) mal = 1; if (!mal && (!g_nfd || g_fd[g_nfd - 1].d != v)) { struct fundep *z = &g_fd[g_nfd++]; uint32_t L = (uint32_t)(e - q); if (L > 47) L = 47; memcpy(z->n, q, L); z->n[L] = 0; z->d = v; z->cic = z->vec = 0; z->a = -1; z->l = 0; } }
        p = *e ? e + 1 : e;
    }
    g_tr_fin = g_ntr ? g_tr[g_ntr - 1].d + (g_dep_parte ? 4096 : 64) : 0; for (uint32_t i = 0; i < g_ntr; i++) g_tcor[i] = g_tr[i].d;
    if (g_ntr) g_tcor[g_ntr] = g_tr_fin;
    uint32_t k = 0; for (int i = 0; i < g_nfd; i++) { g_fd[i].fin = i + 1 < g_nfd ? g_fd[i + 1].d : g_tr_fin; while (k < g_ntr && g_tr[k].d < g_fd[i].d) k++; if (k < g_ntr && g_tr[k].d < g_fd[i].fin) { g_fd[i].a = g_tr[k].a; g_fd[i].l = g_tr[k].l; } }
}
static int dep_arch(const char *r) { for (int i = 0; i < g_nta; i++) if (igual(g_ta[i], r)) return i; return -1; }
static int dep_dir(const char *r, int l, uint32_t *d)                     /* la primera instruccion de esa linea, o de la siguiente que tenga */
{
    int a = dep_arch(r), m = -1; if (a < 0) return 0; for (uint32_t i = 0; i < g_ntr; i++) if (g_tr[i].a == a && g_tr[i].l >= l && (m < 0 || g_tr[i].l < g_tr[m].l)) m = (int)i; if (m < 0) return 0; *d = g_tr[m].d; return m + 1;
}
static int dep_quiere(void) { return hay_proy() && (g_npar || g_vig_n[0] || g_dep_foto || g_dep_modo || (g_pest == PE_DEP) || ((g_vista == 2 || g_desm) && g_pest == PE_TEXTO && g_sel.tipo == N_COD)); }
static void dep_pide(void)                                                /* que se mida (o que no), con lo que hay montado ahora */
{
    int q = dep_quiere() && g_j.jugando && !g_monta; if (!q) { if (g_dep_on && g_j.jugando) nj_depura(0, 0, 0, 0); g_dep_on = 0; return; }
    dep_lee(); if (!g_ntr) return;
    uint32_t p[NGD_PARA], np = 0; for (int i = 0; i < g_npar; i++) { uint32_t d; int k = dep_dir(g_par[i].r, g_par[i].l, &d); if (k) for (uint32_t t = 0; t < g_ntr && np < NGD_PARA; t++) if (g_tr[t].a == g_tr[k - 1].a && g_tr[t].l == g_tr[k - 1].l) p[np++] = g_tr[t].d; }
    nj_depura(g_tcor, g_ntr, p, np); g_dep_on = 1; dep_ver_n = 0;
    if (g_vig_n[0]) { uint32_t b = dep_base(g_vig_n); if (!b) { g_vig_n[0] = 0; nj_vigila(0, 0); } else { g_vig_d += b - g_vig_base; g_vig_base = b; nj_vigila(g_vig_d, dep_tam(g_vig_t)); } }   /* en otro cartucho puede estar en otro sitio */
}
static void dep_val(char *o, uint32_t cap, const char *t, uint32_t v)   /* un valor suelto, escrito segun su tipo */
{
    o[0] = 0; if (empieza(t, "i8")) num(o, cap, (int8_t)v); else if (empieza(t, "i16")) num(o, cap, (int16_t)v); else if (empieza(t, "i32")) num(o, cap, (int32_t)v);
    else if (empieza(t, "fix")) { int32_t q = (int32_t)v; int64_t c = ((int64_t)q * 100 + 32768) >> 16; if (c < 0) { cat(o, "-", cap); c = -c; } num(o, cap, c / 100); cat(o, ",", cap); if (c % 100 < 10) cat(o, "0", cap); num(o, cap, c % 100); }
    else if (empieza(t, "bool")) cat(o, v ? "True" : "False", cap); else if (empieza(t, "ptr") || empieza(t, "func")) { if (!v) cat(o, "None", cap); else { cat(o, "$", cap); hex(o, cap, v, 6); } } else num(o, cap, v);
}
/* un paso: desde donde esta parado (o, si solo estaba en pausa, hasta la primera linea del cuadro siguiente) */
static void dep_paso(int modo)
{
    if (g_j.jugando && !g_dep_on) { g_dep_modo = modo; dep_pide(); }     /* SOMA_1434: con un paso pedido, hace falta medir */
    if (!g_j.jugando || !g_dep_on) { g_dep_modo = 0; avisa_("Pulsa Jugar primero.", "", 1); return; }
    if (g_dep_foto) (void)dep_sitio(g_df.pc, &g_dep_a0, &g_dep_l0); else { g_dep_a0 = -1; g_dep_l0 = 0; }
    if (g_desm) modo = modo == NGD_LINEA ? NGD_INSTR : modo == NGD_SOBRE ? NGD_SOBRE1 : modo == NGD_SALE ? NGD_SALE1 : modo;   /* SOMA_1434: una linea, una instruccion */
    g_dep_rep = 0; g_dep_modo = modo; g_dep_t = ahora();
    if (modo == NGD_SIGUE) { g_dep_modo = 0; g_dep_foto = 0; ce_set_error(0, 0); g_foco_juego = 1; }
    nj_paso(modo); g_ver++;
}
static int dep_botones(int x, int y, int h)                               /* los de ir paso a paso; devuelve lo que ocupan */
{
    int x0 = x, on = g_j.jugando && g_j.pausa ? 0 : -1; x += boton(x, y, 0, h, I_PLAY, "Seguir", on, A_DEPS, NGD_SIGUE, "Sigue hasta la pr\303\263xima parada (F6)") + 4;
    x += boton(x, y, 0, h, I_PASO, "L\303\255nea", on, A_DEPS, NGD_SOBRE, "La l\303\255nea siguiente, sin entrar en las funciones que llame (F7)") + 4;
    x += boton(x, y, 0, h, 0, "Entrar", on, A_DEPS, NGD_LINEA, "La l\303\255nea siguiente, entrando en la funci\303\263n que llame (May\303\272s+F7)") + 4;   /* en un desmontado, lo mismo que Instruccion */
    x += boton(x, y, 0, h, 0, "Salir", on, A_DEPS, NGD_SALE, "Hasta que acabe esta funci\303\263n") + 4;
    x += boton(x, y, 0, h, 0, "Instrucci\303\263n", on, A_DEPS, NGD_INSTR, "Una sola instrucci\303\263n del procesador (Ctrl+F7)");
    return x - x0;
}
static void dep_otra(void) { g_dep_on = 0; g_vneo_ver++; }                              /* hay otro cartucho puesto: se vuelve a pedir */
/* SOMA_1429_NEOGEO_ORDENES: lo mismo desde la Terminal (megadrive neogeo depura ...). La orden se deja apuntada y la hace la ventana en su turno; el informe se
 * escribe en g_dep_inf y se lee cuando esta entero */
static char g_dep_ped[120], g_dep_inf[900]; static volatile int g_dep_ped_hay, g_dep_inf_v, g_dep_cont;
static const char *dep_tipo(const char *n)                                /* el tipo de una variable suelta: "v cuadros u16" */
{
    struct fich *f = fi("salida/variables.txt"); static char t[32]; if (!f) return 0; uint32_t k = sl(n);
    for (const char *p = (const char *)f->d; *p; ) { if (p[0] == 'v' && p[1] == ' ' && empieza(p + 2, n) && p[2 + k] == ' ') { p += 3 + k; uint32_t i = 0; while (*p && *p != '\n' && i + 1 < sizeof t) t[i++] = *p++; t[i] = 0; return t; } while (*p && *p != '\n') p++; if (*p) p++; }
    return 0;
}
static int dep_suelta(const char *t) { for (const char *p = t; *p; p++) if (*p == '[' && !empieza(t, "ptr[")) return 0; return empieza(t, "u8") || empieza(t, "i8") || empieza(t, "u16") || empieza(t, "i16") || empieza(t, "u32") || empieza(t, "i32") || empieza(t, "fix") || empieza(t, "bool") || empieza(t, "ptr["); }
static void dep_ins(char *o, uint32_t cap);
static void dep_informe(const char *mas)
{
    char *o = g_dep_inf; const uint32_t cap = sizeof g_dep_inf; __atomic_store_n(&g_dep_inf_v, 0, __ATOMIC_RELEASE); o[0] = 0;
    if (mas && mas[0]) { cat(o, mas, cap); cat(o, "\n", cap); }
    cat(o, !g_j.jugando ? "No se est\303\241 jugando a nada en el estudio.\n" : !g_dep_foto ? g_j.pausa ? "En pausa.\n" : "En marcha.\n" : "", cap);
    if (g_dep_foto && g_j.jugando) {
        uint32_t pc = g_df.por == NGD_POR_CAMBIO ? g_df.antes : g_df.pc; int sa, sn, ti = dep_sitio(pc, &sa, &sn) ? 0 : -1;
        cat(o, "Parado (", cap); num(o, cap, g_dep_cont); cat(o, ") ", cap); cat(o, g_df.por == NGD_POR_CAMBIO ? "porque ha cambiado " : g_df.por == NGD_POR_PASO ? "tras un paso" : "en una parada", cap);
        if (g_df.por == NGD_POR_CAMBIO) { char v[40]; cat(o, g_vig_n, cap); cat(o, ": ", cap); dep_val(v, sizeof v, g_vig_t, g_df.v_antes); cat(o, v, cap); cat(o, " -> ", cap); dep_val(v, sizeof v, g_vig_t, g_df.v_ahora); cat(o, v, cap); }
        cat(o, "\n  sitio: ", cap); if (ti >= 0) { cat(o, g_ta[sa], cap); cat(o, ":", cap); num(o, cap, sn); int m = -1; for (int i = 0; i < g_nfd; i++) if (g_fd[i].d <= pc && pc < g_fd[i].fin) m = i; if (m >= 0) { cat(o, "  en ", cap); cat(o, g_fd[m].n, cap); } } else cat(o, "fuera del programa", cap);
        cat(o, "\n  instrucci\303\263n: ", cap); { char t[120]; dep_ins(t, sizeof t); cat(o, t, cap); }
        cat(o, "\n  cuadro ", cap); num(o, cap, g_j.cuadro); cat(o, ", instrucci\303\263n ", cap); num(o, cap, g_df.cuenta); cat(o, " del cuadro\n ", cap);
        for (int i = 0; i < 16; i++) { char n[4] = { ' ', i < 8 ? 'D' : 'A', (char)('0' + (i & 7)), 0 }; cat(o, n, cap); cat(o, "=", cap); hex(o, cap, i < 8 ? g_df.d[i] : g_df.a[i - 8], 8); if (i == 7) cat(o, "\n ", cap); }
        cat(o, "  SR=", cap); hex(o, cap, g_df.sr, 4); cat(o, "\n", cap);
    }
    __atomic_store_n(&g_dep_inf_v, 1, __ATOMIC_RELEASE);
}
static void accion(int a, int v, int mx, int my);
static void dep_paso(int modo);
static void dep_para(const char *r, int l);
static uint32_t dep_ram(uint32_t d, int n);
static void dep_orden(void)
{
    char *p = g_dep_ped, m[200]; m[0] = 0; char q[12]; uint32_t k = 0; while (*p && *p != ' ' && k + 1 < sizeof q) q[k++] = *p++; q[k] = 0; while (*p == ' ') p++;
    if (!hay_proy()) cat(m, "No hay ning\303\272n proyecto abierto en el estudio.", sizeof m);
    else if (igual(q, "para")) { char *c = p; while (*c && *c != ':') c++; int l = 0; const char *z = c + 1; if (*c != ':' || !entero(&z, &l) || l < 1) cat(m, "Va con el archivo y la l\303\255nea: para codigo/principal.ns:12", sizeof m); else { *c = 0; int n = g_npar; dep_para(p, l); cat(m, g_npar > n ? "Se parar\303\241 ah\303\255." : g_npar < n ? "Ya no se para ah\303\255." : g_msg, sizeof m); } }
    else if (igual(q, "paso")) { int modo = igual(p, "entra") ? NGD_LINEA : igual(p, "sale") ? NGD_SALE : igual(p, "instruccion") ? NGD_INSTR : NGD_SOBRE; if (!g_j.jugando) cat(m, "Primero hay que jugar.", sizeof m); else dep_paso(modo); }
    else if (igual(q, "sigue")) { if (!g_j.jugando) cat(m, "Primero hay que jugar.", sizeof m); else dep_paso(NGD_SIGUE); }
    else if (igual(q, "juega")) accion(A_JUGAR, 0, 0, 0);
    else if (igual(q, "vigila") || igual(q, "lee")) {
        const char *t = dep_tipo(p); uint32_t d = t ? dep_base(p) : 0;
        if (q[0] == 'v' && !*p) { g_vig_n[0] = 0; nj_vigila(0, 0); dep_pide(); cat(m, "Ya no se vigila nada.", sizeof m); }
        else if (!t || !d || !dep_suelta(t)) { cat(m, "No hay ninguna variable suelta que se llame ", sizeof m); cat(m, p, sizeof m); }
        else if (q[0] == 'l') { char v[40]; dep_val(v, sizeof v, t, dep_ram(d, dep_tam(t))); cat(m, p, sizeof m); cat(m, " = ", sizeof m); cat(m, v, sizeof m); }
        else { cpy(g_vig_n, p, sizeof g_vig_n); cpy(g_vig_t, t, sizeof g_vig_t); g_vig_d = g_vig_base = d; nj_vigila(d, dep_tam(t)); dep_pide(); cat(m, "Se parar\303\241 cuando cambie ", sizeof m); cat(m, p, sizeof m); }
    } else if (q[0]) cat(m, "No entiendo esa orden.", sizeof m);
    g_ver++; dep_informe(m);
}
void neo_est_depura(const char *o) { __atomic_store_n(&g_dep_inf_v, 0, __ATOMIC_RELEASE); cpy(g_dep_ped, o ? o : "", sizeof g_dep_ped); __atomic_store_n(&g_dep_ped_hay, 1, __ATOMIC_RELEASE); }
const char *neo_est_depura_dice(void) { return __atomic_load_n(&g_dep_inf_v, __ATOMIC_ACQUIRE) ? g_dep_inf : 0; }
static void dep_tick(void)
{
    static int tenia; int q = dep_quiere(); if (q != tenia || (q && !g_dep_on && g_j.jugando && !g_monta && !g_j.cargando)) { tenia = q; dep_pide(); }
    if (!g_dep_on) return;
    uint32_t c; if (g_ntr && nj_perfil(g_tcic, g_tvec, g_ntr, &c) && c) {
        g_tcua = c; for (uint32_t i = 0; i < g_ntr + 2; i++) { uint32_t v = g_tcic[i] / c; g_tsum[i] = g_dep_hay ? (g_tsum[i] * 3 + v) / 4 : v; } g_dep_hay = 1; dep_ver_n++;
        uint32_t k = 0; for (int i = 0; i < g_nfd; i++) { g_fd[i].cic = g_fd[i].vec = 0; while (k < g_ntr && g_tr[k].d < g_fd[i].d) k++; int prim = 1; while (k < g_ntr && g_tr[k].d < g_fd[i].fin) { g_fd[i].cic += g_tsum[k]; if (prim) { g_fd[i].vec = g_tvec[k]; prim = 0; } k++; } }
        if (g_pest == PE_DEP || g_pest == PE_TEXTO) g_ver++;
    }
    if (!g_df_ram) g_df_ram = (uint8_t *)kmalloc(65536);
    if (g_df_ram && nj_foto(&g_df, g_df_ram)) {
        /* SOMA_1426_NEOGEO_PASOS: por un punto, por un paso o porque ha cambiado la variable vigilada (entonces se ensena quien la cambio) */
        uint32_t pc = g_df.por == NGD_POR_CAMBIO ? g_df.antes : g_df.pc; int a, l; (void)dep_sitio(pc, &a, &l);
        if (g_df.por == NGD_POR_PASO && (g_dep_modo == NGD_SOBRE || g_dep_modo == NGD_LINEA) && a >= 0 && a == g_dep_a0 && l == g_dep_l0 && g_dep_rep < 40) { g_dep_rep++; g_dep_t = ahora(); nj_paso(g_dep_modo); return; }   /* una linea puede tener varios trozos */
        int era = g_dep_modo; g_dep_modo = 0; g_dep_foto = 1; g_dep_cont++; g_foco_juego = 0; g_grande = 0;
        if (a >= 0) {
            char r[64]; cpy(r, g_ta[a], sizeof r); char t[200]; t[0] = 0;
            if (g_df.por == NGD_POR_CAMBIO) { char v0[40], v1[40]; dep_val(v0, sizeof v0, g_vig_t, g_df.v_antes); dep_val(v1, sizeof v1, g_vig_t, g_df.v_ahora); cat(t, g_vig_n, sizeof t); cat(t, " ha pasado de ", sizeof t); cat(t, v0, sizeof t); cat(t, " a ", sizeof t); cat(t, v1, sizeof t); cat(t, ": lo ha hecho ", sizeof t); cat(t, r, sizeof t); cat(t, ", l\303\255nea ", sizeof t); num(t, sizeof t, l); cat(t, ".", sizeof t); }
            else if (g_df.por == NGD_POR_PASO && era) { cat(t, r, sizeof t); cat(t, ", l\303\255nea ", sizeof t); num(t, sizeof t, l); cat(t, ".", sizeof t); }
            else { cat(t, "Parado en ", sizeof t); cat(t, r, sizeof t); cat(t, ", l\303\255nea ", sizeof t); num(t, sizeof t, l); cat(t, ". F6 sigue; F7, l\303\255nea a l\303\255nea.", sizeof t); }
            if (!empieza(r, "salida/") && elige_ruta(r, PE_TEXTO, l)) { if (g_pest != PE_TEXTO) elige_pest(PE_TEXTO, l); else ce_goto_line(l); char m[80]; m[0] = 0; cat(m, g_df.por == NGD_POR_CAMBIO ? "Aqu\303\255 ha cambiado (l\303\255nea " : "Aqu\303\255 est\303\241 parado (l\303\255nea ", sizeof m); num(m, sizeof m, l); cat(m, ")", sizeof m); ce_set_error(l, m); }
            if (t[0]) avisa(t);
        } else { char t[80] = "Parado fuera de tu programa, en $"; hex(t, sizeof t, g_df.pc, 6); cat(t, pc >= 0xC00000u ? " (la BIOS)." : ".", sizeof t); avisa(t); }
        g_ver++;
    }
    if (g_dep_modo && ahora() - g_dep_t > 4000) { g_dep_modo = 0; avisa("En tres segundos de juego no ha pasado por ah\303\255."); }
    if (g_dep_foto && g_j.jugando && !g_j.pausa) { g_dep_foto = 0; g_ver++; }
}
static int dep_hay_parada(const char *r, int l) { for (int i = 0; i < g_npar; i++) if (g_par[i].l == l && igual(g_par[i].r, r)) return i; return -1; }
static void dep_para(const char *r, int l)
{
    int i = dep_hay_parada(r, l); if (i >= 0) { for (; i + 1 < g_npar; i++) g_par[i] = g_par[i + 1]; g_npar--; g_par_ver++; avisa("Ya no se para ah\303\255."); }
    else { if (g_npar >= 16) { avisa_("Caben 16 puntos de parada.", "", 1); return; } uint32_t d; dep_lee(); if (g_ntr && !g_dep_parte && !dep_dir(r, l, &d)) { avisa_("En esa l\303\255nea, y despu\303\251s, no hay nada que se ejecute.", "", 1); return; } cpy(g_par[g_npar].r, r, sizeof g_par[0].r); g_par[g_npar++].l = l; g_par_ver++; avisa("Se parar\303\241 al pasar por ah\303\255."); }
    dep_pide(); g_ver++;
}

/* ---------------------------------------------------------------- las variables */
static uint32_t dep_ram(uint32_t a, int n) { const uint8_t *m = g_dep_foto ? g_df_ram : g_ram; uint32_t v = 0; if (!m) return 0; while (n--) v = v << 8 | m[a++ & 0xFFFF]; return v; }
static void dep_valor(char *o, uint32_t cap, const char *t, uint32_t a)   /* lo que vale, escrito como se escribiria */
{
    uint32_t v = dep_ram(a, dep_tam(t)); o[0] = 0;
    if (empieza(t, "i8")) num(o, cap, (int8_t)v); else if (empieza(t, "i16")) num(o, cap, (int16_t)v); else if (empieza(t, "i32")) num(o, cap, (int32_t)v);
    else if (empieza(t, "fix")) { int32_t q = (int32_t)v; int64_t c = ((int64_t)q * 100 + 32768) >> 16; if (c < 0) { cat(o, "-", cap); c = -c; } num(o, cap, c / 100); cat(o, ",", cap); if (c % 100 < 10) cat(o, "0", cap); num(o, cap, c % 100); }
    else if (empieza(t, "bool")) cat(o, v ? "True" : "False", cap); else if (empieza(t, "ptr") || empieza(t, "func")) { if (!v) cat(o, "None", cap); else { cat(o, "$", cap); hex(o, cap, v, 6); } } else num(o, cap, v);
    if (dep_tam(t) == 2 && !empieza(t, "i") && v > 9) { cat(o, "  $", cap); hex(o, cap, v, 4); }
}
static const char *dep_struct(const char *vt, const char *n, int *tam)    /* donde empiezan los campos de una estructura en variables.txt */
{
    for (const char *p = vt; *p; ) { const char *e = p; while (*e && *e != '\n') e++; if (p[0] == 's') { const char *q = p + 2; uint32_t L = sl(n); if (empieza(q, n) && q[L] == ' ') { const char *z = q + L + 1; if (tam) (void)entero(&z, tam); return *e ? e + 1 : e; } } p = *e ? e + 1 : e; }
    return 0;
}
static int dep_abierta(const char *n) { for (int i = 0; i < g_ndab; i++) if (igual(g_dep_abre[i], n)) return i; return -1; }
#define DEP_FIL 2500
struct dfila { char n[56], t[32]; uint32_t d; int niv, mas; }; static struct dfila g_dfi[DEP_FIL]; static int g_ndfi;   /* mas: 0 nada, 1 se puede abrir, 2 abierta */
static void dep_mete(const char *n, const char *t, uint32_t d, int niv, const char *vt)
{
    if (g_ndfi >= DEP_FIL) return;
    struct dfila *q = &g_dfi[g_ndfi++]; cpy(q->n, n, sizeof q->n); cpy(q->t, t, sizeof q->t); q->d = d; q->niv = niv; q->mas = 0; char b[32]; cpy(b, t, sizeof b); int cu = 0, pt = 0; for (char *p = b; *p; p++) if (*p == '[') { if (empieza(b, "ptr[")) { pt = 1; char c[32]; cpy(c, b + 4, sizeof c); for (char *z = c; *z; z++) if (*z == ']') { *z = 0; break; } cpy(b, c, sizeof b); } else { *p = 0; const char *z = p + 1; (void)entero(&z, &cu); } break; }
    int tam = 0; const char *c = dep_struct(vt, b, &tam); if (!c && cu <= 0) return;
    if (pt && !c) return;
    char id[40]; cpy(id, n, sizeof id); int ab = niv < 2 && dep_abierta(id) >= 0; q->mas = ab ? 2 : 1; if (niv >= 2) q->mas = 0; if (!ab) return;
    if (pt) { d = dep_ram(d, 4); if (d < 0x100000 || d > 0x10FFFF) return; }
    if (cu > 0) { int t1 = c ? tam : dep_tam(b); for (int i = 0; i < cu && i < 64; i++) { char m[56]; cpy(m, n, sizeof m); cat(m, "[", sizeof m); num(m, sizeof m, i); cat(m, "]", sizeof m); dep_mete(m, b, d + (uint32_t)(i * t1), niv + 1, vt); } return; }
    for (const char *p = c; *p == 'c'; ) { const char *e = p; while (*e && *e != '\n') e++; char m[56], ti[32]; uint32_t k = 0; const char *z = p + 2; while (*z && *z != ' ' && k < 40) m[k++] = *z++; m[k] = 0; int of = 0; z = salta(z); (void)entero(&z, &of); z = salta(z); k = 0; while (z < e && k < 31) ti[k++] = *z++; ti[k] = 0; char nn[56]; cpy(nn, n, sizeof nn); cat(nn, ".", sizeof nn); cat(nn, m, sizeof nn); dep_mete(nn, ti, d + (uint32_t)of, niv + 1, vt); p = *e ? e + 1 : e; }
}
static void dep_filas(void)
{
    g_ndfi = 0; struct fich *v = fi("salida/variables.txt"), *s = fi("salida/simbolos.txt"); if (!v || !s) return; const char *vt = (const char *)v->d;
    static const char *const AN[] = { "jugador", "puntos", "vidas", "llaves", "nivel_actual", "cam_x", "cam_y", "guardado" }; int bu = g_dep_busca[0] != 0;
    for (int pas = 0; pas < 2; pas++) for (const char *p = vt; *p; ) {
        const char *e = p; while (*e && *e != '\n') e++;
        if (p[0] == 'v') { char n[56], t[32]; uint32_t k = 0; const char *z = p + 2; while (*z && *z != ' ' && k < 55) n[k++] = *z++; n[k] = 0; z = salta(z); k = 0; while (z < e && k < 31) t[k++] = *z++; t[k] = 0; int an = 0; for (unsigned i = 0; i < sizeof AN / sizeof AN[0]; i++) an |= igual(AN[i], n); int si = pas == 0 ? an : !an; if (bu) { int h = 0; for (const char *q = n; *q; q++) h |= empieza(q, g_dep_busca); si = si && h; } else if (n[0] == '_' && g_vista < 2) si = 0; if (si) { uint32_t d = simbolo((const char *)s->d, n); if (d) dep_mete(n, t, d, 0, vt); } }
        p = *e ? e + 1 : e;
    }
}
static void dep_escribe(int i, const char *t)                             /* cambiar lo que vale, en la partida */
{
    if (i < 0 || i >= g_ndfi) return;
    struct dfila *q = &g_dfi[i]; int64_t v = 0; const char *p = salta(t); if (empieza(q->t, "fix")) { int c = 0; if (!centesimas(p, &c)) { avisa_("Eso no es un n\303\272mero.", "", 1); return; } v = ((int64_t)c << 16) / 100; } else if (*p == '$') { p++; while (*p) { int c = *p++ | 32; v = v << 4 | (cifra((char)c) ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 0); } } else if (empieza(p, "True")) v = 1; else if (empieza(p, "False") || empieza(p, "None")) v = 0; else { int c; if (!entero(&p, &c)) { avisa_("Eso no es un n\303\272mero.", "", 1); return; } v = c; }
    nj_ram_pon(q->d, (uint32_t)v, dep_tam(q->t)); avisa_("Cambiado en la partida: ", q->n, 0);
}

/* ---------------------------------------------------------------- lo que se ve */
static void por_ciento(char *o, uint32_t cap, uint32_t cic) { uint32_t m = (uint32_t)((uint64_t)cic * 1000 / NGM_CUADRO); num(o, cap, m / 10); cat(o, ",", cap); num(o, cap, m % 10); cat(o, " %", cap); }
static void dep_ins(char *o, uint32_t cap)                               /* la instruccion en la que esta parado */
{
    /* tal como la escribio el ensamblador (salida/listado.txt: "002770 jsr _pasa_cuadro"); si no esta ahi, sus bytes */
    char k[8]; k[0] = 0; hex(k, sizeof k, g_df.pc, 6); o[0] = 0; cat(o, "$", cap); cat(o, k, cap); cat(o, "  ", cap); struct fich *f = fi("salida/listado.txt");
    if (f) for (const char *p = (const char *)f->d; *p; ) { const char *e = p; while (*e && *e != '\n') e++; if (e - p > 7 && p[6] == ' ' && !memcmp(p, k, 6)) { uint32_t n = sl(o), j = 7; while (p + j < e && n + 1 < cap) o[n++] = p[j++]; o[n] = 0; return; } p = *e ? e + 1 : e; }
    for (int i = 0; i < 6; i += 2) { hex(o, cap, (uint32_t)g_df.cod[i] << 8 | g_df.cod[i + 1], 4); cat(o, " ", cap); }
}
static int pinta_registros(int x, int y, int w)                         /* como estaba el procesador al pararse; devuelve el alto */
{
    int h = 268; rr(x, y, w, h, 8, K_CAJA); char t[140]; dep_ins(t, sizeof t); txc(x + 12, y + 6, w - 24, 22, t, 13, K_ACC, WF_FAM_MONO);
    int sa, sn; t[0] = 0; if (dep_sitio(g_df.pc, &sa, &sn)) { cat(t, g_ta[sa], sizeof t); cat(t, ", l\303\255nea ", sizeof t); num(t, sizeof t, sn); } else cat(t, "fuera de tu programa", sizeof t);
    txc(x + 12, y + 26, w - 24, 18, t, 12, K_DIM, 0); int cw = (w - 24) / 2;
    for (int i = 0; i < 16; i++) { int cx = x + 12 + (i >> 3) * cw, cy = y + 50 + (i & 7) * 18; char n[4] = { i < 8 ? 'D' : 'A', (char)('0' + (i & 7)), 0, 0 }; tx(cx, cy, 18, n, 11, K_DIM, 0); t[0] = 0; cat(t, "$", sizeof t); hex(t, sizeof t, i < 8 ? g_df.d[i] : g_df.a[i - 8], 8); tx(cx + 26, cy, 18, t, 12, K_TXT, WF_FAM_MONO); }
    t[0] = 0; cat(t, "SR $", sizeof t); hex(t, sizeof t, g_df.sr, 4); cat(t, "  ", sizeof t); static const char FL[] = "XNZVC"; for (int i = 0; i < 5; i++) { char c[2] = { g_df.sr >> (4 - i) & 1 ? FL[i] : '-', 0 }; cat(t, c, sizeof t); } cat(t, "  nivel ", sizeof t); num(t, sizeof t, g_df.sr >> 8 & 7);
    txc(x + 12, y + 200, w - 24, 18, t, 12, K_TXT, WF_FAM_MONO); (void)dep_botones(x + 8, y + 230, 28);
    return h + 8;
}
#include "neo_est_vid.inc"
static void pinta_dentro(int x, int y, int w, int h)
{
    if (!g_dtfb.buf) { tf_init(&g_dtfb, g_dep_busca, sizeof g_dep_busca, 0); g_dtfb.prop = 1; }
    { int bx = x + w; static const char *const Q[] = { "Tiempo y variables", "V\303\255deo" }; for (int i = 1; i >= 0; i--) { int bw = tw(Q[i], 12, 0) + 22; bx -= bw + 4; rr(bx, y - 2, bw, 24, 12, g_dep_que == i ? K_ACC : bajo(A_DEPQ, i) ? K_CAJA2 : K_CAJA); txcen(bx, y - 2, bw, 24, Q[i], 12, g_dep_que == i ? 0x00141414u : K_TXT, g_dep_que == i ? WF_BOLD : 0); zona(bx, y - 2, bw, 24, A_DEPQ, i); if (bajo(A_DEPQ, i)) g_ayuda = i ? "Los sprites, las paletas, la capa fija y las casillas, como est\303\241n ahora en la consola" : "Lo que tarda cada funci\303\263n, y lo que vale cada variable"; } }
    if (g_dep_que == 1) { pinta_video(x, y, w, h); return; }
    y += 30; h -= 30;
    int iw = (w - 16) / 2, x2 = x + iw + 16; tx(x, y, 24, g_dep_foto ? "Parado" : "En qu\303\251 se va el tiempo", 14, g_dep_foto ? K_ACC : K_TXT, WF_BOLD); tx(x2, y, 24, g_dep_foto ? "Las variables, al pararse" : "Las variables", 14, g_dep_foto ? K_ACC : K_TXT, WF_BOLD); int yy = y + 30, al = h - 30;
    if (g_dep_foto && g_j.jugando) yy += pinta_registros(x, yy, iw);
    if (!g_j.jugando) (void)parrafo(x, yy, iw, 20, "Pulsa Jugar. Aqu\303\255 sale, mientras juegas, lo que tarda cada parte del programa.", 13, K_DIM, 3);
    else if (!g_dep_hay) tx(x, yy, 20, "Midiendo\342\200\246", 13, K_DIM, 0);
    else {
        static int o[DEP_FUN]; int n = 0; uint32_t tot = 0; for (int i = 0; i < g_nfd; i++) if (g_fd[i].cic * 1000ull / NGM_CUADRO) { o[n++] = i; } for (int i = 1; i < n; i++) for (int j = i; j > 0 && g_fd[o[j]].cic > g_fd[o[j - 1]].cic; j--) { int t = o[j]; o[j] = o[j - 1]; o[j - 1] = t; }
        for (int i = 0; i < n; i++) if (!igual(g_fd[o[i]].n, "espera_cuadro")) tot += g_fd[o[i]].cic;
        tot += g_tsum[g_ntr] + g_tsum[g_ntr + 1]; char t[80]; t[0] = 0; por_ciento(t, sizeof t, tot); if (!g_desm) { rr(x, yy, iw, 38, 7, K_CAJA); tx(x + 10, yy, 38, "Trabajando", 12, K_DIM, 0); uint32_t p = tot > NGM_CUADRO ? NGM_CUADRO : tot; rr(x + 90, yy + 16, iw - 170, 6, 3, 0x00101826u); rr(x + 90, yy + 16, (int)((uint64_t)(iw - 170) * p / NGM_CUADRO), 6, 3, tot > NGM_CUADRO * 9 / 10 ? K_ERR : tot > NGM_CUADRO * 7 / 10 ? K_AVI : K_OK); tx(x + iw - 10 - tw(t, 13, WF_BOLD), yy, 38, t, 13, K_TXT, WF_BOLD); yy += 46; }   /* SOMA_1434: en un desmontado no se sabe cual es la rutina que espera */
        int fh = 24, ha = y + h - yy; if (g_dep_desf > n * fh - ha) g_dep_desf = n * fh - ha; if (g_dep_desf < 0) g_dep_desf = 0;
        corta(x, yy, iw, ha); for (int i = 0; i < n; i++) { int f = yy + i * fh - g_dep_desf; if (f < yy - fh || f > yy + ha) continue; struct fundep *q = &g_fd[o[i]]; int ocio = igual(q->n, "espera_cuadro"), b = bajo(A_DEPF, o[i]); rr(x, f, iw, fh - 2, 5, b ? K_CAJA2 : i & 1 ? K_WIN : 0x000F1522u); int bw = (int)((uint64_t)(iw - 8) * q->cic / (g_fd[o[0]].cic + 1)); rr(x, f + fh - 5, bw, 2, 1, ocio ? 0x003A475Fu : K_ACC); t[0] = 0; por_ciento(t, sizeof t, q->cic); int a = tw(t, 12, 0); txc(x + 8, f, iw - a - 80, fh - 2, ocio ? "esperando al cuadro siguiente" : q->n, 12, ocio ? K_DIM : K_TXT, 0); tx(x + iw - 8 - a, f, fh - 2, t, 12, ocio ? K_DIM : K_TXT, 0); if (g_tcua && !ocio) { char v[20]; v[0] = 0; num(v, sizeof v, (q->vec + g_tcua / 2) / g_tcua); if (v[0] != '0' || v[1]) { cat(v, "\303\227", sizeof v); tx(x + iw - 20 - a - tw(v, 11, 0), f, fh - 2, v, 11, K_DIM, 0); } } if (q->a >= 0) { zona(x, f, iw, fh - 2, A_DEPF, o[i]); if (b) g_ayuda = "Ir al c\303\263digo. \303\227: las veces que se llama en cada cuadro"; } }
        corta_no();
    }
    yy = y + 30; tf_render(&g_dtfb, x2, yy, iw, 30, g_dep_foco && !g_dlg.si, "Buscar una variable\342\200\246", K_TXT); zona(x2, yy, iw, 30, A_DEPB, 0); yy += 38; al = y + h - yy; if (!g_ram) g_ram = (uint8_t *)kmalloc(65536); if (g_ram && !g_dep_foto) (void)nj_ram(g_ram);
    dep_filas(); int fh = 23; if (g_dep_desp > g_ndfi * fh - al) g_dep_desp = g_ndfi * fh - al; if (g_dep_desp < 0) g_dep_desp = 0;
    if (!g_ndfi) (void)parrafo(x2, yy, iw, 20, "No hay ninguna con ese nombre.", 13, K_DIM, 2);
    corta(x2, yy, iw, al); for (int i = 0; i < g_ndfi; i++) { int f = yy + i * fh - g_dep_desp; if (f < yy - fh || f > yy + al) continue; struct dfila *q = &g_dfi[i]; int b = bajo(A_DEPV, i), in = 8 + q->niv * 16; if (!(i & 1)) rect(x2, f, iw, fh, 0x000F1522u); if (b) rr(x2, f, iw, fh, 5, K_CAJA2); if (q->mas) ico(x2 + in - 2, f + 4, 14, q->mas == 2 ? I_ABAJO : I_PLAY, K_DIM); const char *nn = q->n; if (q->niv) { for (const char *z = q->n; *z; z++) if (*z == '.' || (*z == '[' && q->niv)) nn = *z == '.' ? z + 1 : z; } txc(x2 + in + 16, f, iw * 5 / 10 - in, fh, nn, 12, q->niv ? 0x00B4BED0u : K_TXT, 0); if (q->mas != 1 && q->mas != 2) { char t[40]; dep_valor(t, sizeof t, q->t, q->d); txc(x2 + iw * 11 / 20 + 14, f, iw * 5 / 20, fh, t, 12, K_ACC, WF_FAM_MONO); } int vg = igual(q->n, g_vig_n), hoja = q->mas != 1 && q->mas != 2; tx(x2 + iw - (hoja ? 30 : 6) - tw(q->t, 10, 0), f, fh, q->t, 10, 0x00566379u, 0); zona(x2, f, iw, fh, A_DEPV, i); if (b) g_ayuda = q->mas ? "Ver lo que lleva dentro" : "Cambiarla en la partida";
        if (hoja) { int bo = bajo(A_DEPW, i); if (vg || b || bo) ico(x2 + iw - 24, f + 3, 17, I_OJO, vg ? K_ACC : bo ? K_TXT : K_DIM); zona(x2 + iw - 28, f, 28, fh, A_DEPW, i); if (bo) g_ayuda = vg ? "Dejar de vigilarla" : "Pararse cuando cambie, y ver qui\303\251n la cambia"; } }
    corta_no();
}
/* debajo del codigo: lo que cuesta la linea del cursor, y pararse en ella */
static void pinta_dep_linea(int x, int y, int w)
{
    int l, c, n, s; ce_status(&l, &c, &n, &s); (void)c; (void)n; (void)s; const char *r = g_sel.ruta; rect(x, y, w, 34, K_PANEL); rect(x, y, w, 1, K_LINE); char t[120] = "L\303\255nea "; num(t, sizeof t, l); int hay = dep_hay_parada(r, l) >= 0, a = g_ntr ? dep_arch(r) : -1; uint32_t cic = 0, ve = 0, ta = 0; if (a >= 0 && g_dep_hay) for (uint32_t i = 0; i < g_ntr; i++) if (g_tr[i].a == a) { ta += g_tsum[i]; if (g_tr[i].l == l) { cic += g_tsum[i]; if (g_tvec[i] > ve) ve = g_tvec[i]; } }
    if (g_dep_hay && g_j.jugando) { cat(t, ": ", sizeof t); por_ciento(t, sizeof t, cic); cat(t, " del cuadro", sizeof t); if (g_tcua && ve) { cat(t, ", ", sizeof t); num(t, sizeof t, (ve + g_tcua / 2) / g_tcua); cat(t, " veces", sizeof t); } cat(t, ".  Todo el archivo: ", sizeof t); por_ciento(t, sizeof t, ta); } else if (!g_j.jugando) cat(t, ".  Mientras juegas, aqu\303\255 sale lo que cuesta", sizeof t);
    int q = tw("Pararse aqu\303\255", 13, 0) + 40; if (g_j.jugando && g_j.pausa && g_dep_on) { int bw = dep_botones(x + 10, y + 4, 27); if (g_dep_foto) { char z[120]; dep_ins(z, sizeof z); txc(x + 20 + bw, y, w - q - 36 - bw, 34, z, 12, K_ACC, WF_FAM_MONO); } } else txc(x + 14, y, w - q - 30, 34, t, 12, K_DIM, 0); (void)boton(x + w - q - 8, y + 4, q, 27, I_PAUSA, "Pararse aqu\303\255", hay, A_DEPP, l, hay ? "Ya no pararse en esta l\303\255nea" : "Cuando el juego pase por esta l\303\255nea, se para y se ve c\303\263mo estaba todo");
}
static int dep_accion(int a, int v, int mx, int my)
{
    switch (a) {
    case A_DEPF: if (v < g_nfd && g_fd[v].a >= 0) { char r[64]; cpy(r, g_ta[g_fd[v].a], sizeof r); int l = g_fd[v].l; if (empieza(r, "salida/")) { avisa_("Eso lo hace SOMA: ", r, 0); return 1; } if (elige_ruta(r, PE_TEXTO, l) && g_pest != PE_TEXTO) elige_pest(PE_TEXTO, l); } return 1;
    case A_DEPB: g_dep_foco = 1; tf_press(&g_dtfb, mx, my, keyboard_shift_held()); return 1;
    case A_DEPV: if (v < g_ndfi) { struct dfila *q = &g_dfi[v]; if (q->mas) { int i = dep_abierta(q->n); if (i >= 0) { for (; i + 1 < g_ndab; i++) cpy(g_dep_abre[i], g_dep_abre[i + 1], 40); g_ndab--; } else { if (g_ndab == 8) { for (i = 0; i < 7; i++) cpy(g_dep_abre[i], g_dep_abre[i + 1], 40); g_ndab--; } cpy(g_dep_abre[g_ndab++], q->n, 40); } } else { char t[40]; dep_valor(t, sizeof t, q->t, q->d); for (char *p = t; *p; p++) if (*p == ' ') { *p = 0; break; } g_dlg_tipo = v; dlg_abre(D_DEPV, q->n, "Cambia lo que vale ahora, en la partida. El juego sigue siendo el mismo.", "Cambiarla", t, 0); } } return 1;
    case A_DEPP: dep_para(g_sel.ruta, v); return 1;
    case A_DEPS: dep_paso(v); return 1;                                  /* SOMA_1426_NEOGEO_PASOS */
    case A_DEPW: if (v < g_ndfi) { struct dfila *q = &g_dfi[v]; if (igual(q->n, g_vig_n)) { g_vig_n[0] = 0; nj_vigila(0, 0); avisa("Ya no se vigila."); } else { cpy(g_vig_n, q->n, sizeof g_vig_n); cpy(g_vig_t, q->t, sizeof g_vig_t); g_vig_d = q->d; g_vig_base = dep_base(q->n); nj_vigila(q->d, dep_tam(q->t)); avisa_("El juego se parar\303\241 cuando cambie ", q->n, 0); } dep_pide(); } return 1;
    case A_DEPQ: g_dep_que = v; nj_mira(v ? 3 : 1); return 1;
    case A_VIDQ: case A_VIDS: case A_VIDI: case A_VIDP: case A_VIDE: return vid_accion(a, v, mx, my);
    default: return 0;
    }
}
