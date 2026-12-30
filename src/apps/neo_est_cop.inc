/* SOMA_1422_NEOGEO_LINEAS: las copias del proyecto y el curso (incluido en neo_est_vis.inc). Una copia es un solo archivo, copias/FECHA NOMBRE.copia, con todo
 * lo que se escribe a mano (lo de salida/ se vuelve a hacer): el nombre acabado en 0, el tamano (4 bytes) y los bytes, uno detras de otro. Volver a una copia
 * guarda antes otra de como estaba */
static char g_cop[64][48]; static int g_ncop, g_cop_desp;
static const char *const COP_DIR[] = { "personajes", "niveles", "escenas", "graficos", "sonido", "codigo", "motor", "pruebas", "datos" };
static void cop_lee(void) { g_ncop = lee_dir("copias", ".copia", 0, g_cop, 64); g_cop_leidas = 1; }
struct cop_ { uint8_t *d; uint32_t n, cap; int mal; };
static void cop_mete(struct cop_ *c, const char *ruta)
{
    struct fich *f = fi(ruta); if (!f || c->mal) return; uint32_t L = sl(ruta) + 1, h = L + 4 + f->n; if (c->n + h > 64u << 20) { c->mal = 1; return; }
    if (c->n + h > c->cap) { uint32_t nc = c->cap ? c->cap * 2 : 1u << 20; while (nc < c->n + h) nc *= 2; uint8_t *q = (uint8_t *)kmalloc(nc); if (!q) { c->mal = 1; return; } if (c->d) { memcpy(q, c->d, c->n); kfree(c->d); } c->d = q; c->cap = nc; }
    memcpy(c->d + c->n, ruta, L); c->n += L; for (int i = 0; i < 4; i++) c->d[c->n++] = (uint8_t)(f->n >> (8 * i)); memcpy(c->d + c->n, f->d, f->n); c->n += f->n;
}
static int cop_ext(const char *n) { static const char *const E[] = { ".txt", ".png", ".ns", ".asm", ".wav", ".bin" }; for (int i = 0; i < 6; i++) if (acaba(n, E[i])) return 1; return 0; }
/* los archivos que hay ahora en el proyecto: f, una vez por cada uno */
static char (*g_cop_l)[48];
static int cop_cada(void (*f)(void *, const char *), void *x)
{
    if (!g_cop_l && !(g_cop_l = (char (*)[48])kmalloc(600 * 48))) return 0;
    int k = 0; for (unsigned i = 0; i < sizeof COP_DIR / sizeof COP_DIR[0]; i++) { static const char *const E[][2] = { { ".txt", ".png" }, { ".ns", ".asm" }, { ".wav", ".bin" } }; for (int e = 0; e < 3; e++) { int n = lee_dir(COP_DIR[i], E[e][0], E[e][1], g_cop_l, 600); for (int j = 0; j < n; j++) { char r[96]; cpy(r, COP_DIR[i], sizeof r); cat(r, "/", sizeof r); cat(r, g_cop_l[j], sizeof r); f(x, r); k++; } } }
    f(x, "proyecto.txt"); f(x, "textos.txt"); f(x, "creditos.txt"); return k + 3;
}
static void cop_uno(void *x, const char *r) { cop_mete((struct cop_ *)x, r); }
static int cop_guarda(const char *nombre)
{
    texto_cierra(); vuelca(1); struct cop_ c; memset(&c, 0, sizeof c); if (!cop_cada(cop_uno, &c) || c.mal || !c.d) { if (c.d) kfree(c.d); avisa_("No ha cabido la copia en la memoria.", "", 1); return 0; }
    struct rtc_time t; memset(&t, 0, sizeof t); hora_local(&t); char n[48], r[320], q[96]; n[0] = 0; int v[5] = { t.year, t.month, t.day, t.hour, t.min }; for (int i = 0; i < 5; i++) { if (v[i] < 10) cat(n, "0", sizeof n); num(n, sizeof n, v[i]); cat(n, i < 2 ? "-" : i == 2 ? " " : i == 3 ? "." : "", sizeof n); }
    if (t.sec < 10) cat(n, ".0", sizeof n); else cat(n, ".", sizeof n);
    num(n, sizeof n, t.sec); if (nombre[0]) { cat(n, " ", sizeof n); uint32_t k = sl(n); for (const char *p = nombre; *p && k < 40; p++) if ((uint8_t)*p >= 0x80 || cifra(*p) || (*p | 32) >= 'a' || *p == ' ' || *p == '_') { if (*p != '/' && *p != ':' && *p != '|') n[k++] = *p; } while (k && ((uint8_t)n[k - 1] >= 0xC0)) k--; n[k] = 0; } cat(n, ".copia", sizeof n);
    completa(r, sizeof r, "copias"); (void)vfs_unid_mkdir(r); cpy(q, "copias/", sizeof q); cat(q, n, sizeof q); completa(r, sizeof r, q); int ok = vfs_write(r, (const char *)c.d, c.n) >= 0; kfree(c.d); if (!ok) { avisa_("No se puede guardar la copia. ", "\302\277Queda sitio en el disco?", 1); return 0; }
    cop_lee(); if (g_ncop > 40) { cpy(q, "copias/", sizeof q); cat(q, g_cop[0], sizeof q); completa(r, sizeof r, q); (void)vfs_delete(r); cop_lee(); } g_ver++; return 1;      /* las mas viejas se van solas */
}
struct cop_v { const uint8_t *d; uint32_t n; };
static int cop_tiene(const struct cop_v *c, const char *ruta) { for (uint32_t p = 0; p < c->n; ) { const char *r = (const char *)c->d + p; uint32_t L = sl(r) + 1; p += L; uint32_t n = (uint32_t)c->d[p] | (uint32_t)c->d[p + 1] << 8 | (uint32_t)c->d[p + 2] << 16 | (uint32_t)c->d[p + 3] << 24; p += 4 + n; if (igual(r, ruta)) return 1; } return 0; }
static void cop_sobra(void *x, const char *r) { if (!cop_tiene((const struct cop_v *)x, r)) { char q[320]; fi_olvida(r); completa(q, sizeof q, r); (void)vfs_delete(q); } }
/* esta bien hecha? (los nombres, dentro del proyecto) */
static int cop_vale(const uint8_t *d, uint32_t n)
{
    int py = 0; for (uint32_t p = 0; p < n; ) { uint32_t a = p; while (p < n && d[p] && p - a < 95) { if (d[p] < 32 || d[p] == '\\' || d[p] == ':' || (d[p] == '.' && p + 1 < n && d[p + 1] == '.')) return 0; p++; } if (p >= n || d[p] || p == a || d[a] == '/') return 0; const char *r = (const char *)d + a; p++; if (n - p < 4) return 0; uint32_t L = (uint32_t)d[p] | (uint32_t)d[p + 1] << 8 | (uint32_t)d[p + 2] << 16 | (uint32_t)d[p + 3] << 24; p += 4; if (L > n - p) return 0; p += L;
        if (igual(r, "proyecto.txt")) py = 1; else if (!igual(r, "textos.txt") && !igual(r, "creditos.txt")) { int si = 0; for (unsigned i = 0; i < sizeof COP_DIR / sizeof COP_DIR[0]; i++) si |= empieza(r, COP_DIR[i]) && r[sl(COP_DIR[i])] == '/'; if (!si || !cop_ext(r)) return 0; } }
    return py;
}
static void cop_vuelve(const char *cual)
{
    char q[96] = "copias/", r[320]; cat(q, cual, sizeof q); completa(r, sizeof r, q); uint32_t n = 0; char *d = vfs_size(r) > 0 ? vfs_read_alloc(r, &n) : 0; if (!d || !cop_vale((const uint8_t *)d, n)) { if (d) kfree(d); avisa_("Esa copia est\303\241 estropeada.", "", 1); return; }
    if (!cop_guarda("antes de volver")) { kfree(d); return; }
    struct cop_v c = { (const uint8_t *)d, n }; (void)cop_cada(cop_sobra, &c); int mal = 0;
    for (uint32_t p = 0; p < n; ) { const char *ru = d + p; p += sl(ru) + 1; const uint8_t *b = (const uint8_t *)d + p; uint32_t L = (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; p += 4; completa(r, sizeof r, ru); if (vfs_write(r, d + p, L) < 0) { carpetas_de(ru); if (vfs_write(r, d + p, L) < 0) mal = 1; } p += L; }
    kfree(d); g_nerr = 0; fi_todos_fuera(); des_libera(g_des, &g_ndes); des_libera(g_reh, &g_nreh); lee_carpetas(); arbol(); elige(&g_no[0], PE_COP, 0); if (mal) avisa_("Alg\303\272n archivo no se ha podido escribir. ", "Lo de antes est\303\241 en la \303\272ltima copia.", 1); else avisa("El juego est\303\241 como en esa copia. Lo de antes tambi\303\251n est\303\241 guardado."); if (g_j.jugando) monta(M_JUGAR);
}
static void pinta_copias(int x, int y, int w, int h)
{
    if (!g_cop_leidas) cop_lee();
    (void)boton(x, y + 6, 0, 36, I_MAS, "Guardar una copia", 2, A_COPG, 0, "Todo el juego como est\303\241 ahora, para poder volver"); int yy = y + 56, al = y + h - yy;
    if (!g_ncop) { (void)parrafo(x, yy, w, 20, "Aqu\303\255 salen las copias del juego. Guarda una antes de probar algo grande: volver a ella es un bot\303\263n. No hace falta para lo peque\303\261o, que para eso est\303\241 Ctrl+Z.", 14, K_DIM, 3); return; }
    if (g_cop_desp > g_ncop * 48 - al) g_cop_desp = g_ncop * 48 - al;
    if (g_cop_desp < 0) g_cop_desp = 0;
    corta(x, yy, w, al); for (int i = 0; i < g_ncop; i++) { int k = g_ncop - 1 - i, f = yy + i * 48 - g_cop_desp; if (f < yy - 48 || f > yy + al) continue; char fe[24], no[48]; uint32_t j = 0; const char *n = g_cop[k]; while (n[j] && j < 16) { fe[j] = n[j]; j++; } fe[j] = 0; if (j > 13) fe[13] = ':'; const char *z = n; for (int s = 0; *z && s < 2; z++) s += *z == ' '; cpy(no, z, sizeof no); uint32_t L = sl(no); if (L > 6) no[L - 6] = 0; else no[0] = 0;
        rr(x, f, w, 42, 8, K_CAJA); txc(x + 14, f, w - 330, 42, no[0] ? no : "Sin nombre", 14, no[0] ? K_TXT : K_DIM, 0); tx(x + w - 300, f, 42, fe, 13, K_DIM, 0); int q = boton(x + w - 44, f + 6, 34, 30, I_BORRA, 0, 0, A_COPB, k, "Borrar esta copia"); (void)boton(x + w - 160, f + 6, 0, 30, I_ATRAS, "Volver", 0, A_COPV, k, "Dejar el juego como estaba en esa copia. Lo de ahora se guarda antes"); (void)q; }
    corta_no();
}

/* ---------------------------------------------------------------- el curso: diez pasos, y el estudio sabe cual se ha hecho */
struct paso_c { const char *t, *q; int va; };
static const struct paso_c PASOS[] = {
    { "Juega", "Pulsa Jugar. A salta y B dispara, con el mando o con las teclas que tengas en Consolas.", 0 },
    { "Cambia al protagonista", "Mueve sus barras con el juego en marcha: cambia al momento.", N_PERS },
    { "Haz un trozo de nivel", "En el mapa, elige una casilla y pinta. Pon un enemigo y una moneda.", N_NIVEL },
    { "Dibuja", "Cambia el color de algo, o c\303\241mbiale la cara. Los dibujos son los del cartucho.", N_DIB },
    { "Anima", "En Animaciones, cambia lo que dura un dibujo o el orden.", N_PERS },
    { "Que suene", "Abre una canci\303\263n y cambia unas notas, o un efecto.", N_CANCION },
    { "Cuenta algo", "A\303\261ade una escena o cambia un texto.", N_TEXTOS },
    { "Que lo juegue SOMA", "En Pruebas, SOMA intenta pasarse los niveles y dice d\303\263nde se muere.", PE_PRU + 100 },
    { "Mira el c\303\263digo", "Cambia algo en principal.ns. Al lado tienes lo que cuesta.", N_COD },
    { "Saca el cartucho", "En Cartucho, mira la lista y exporta. El .neo vale para una consola.", PE_CART + 100 } };
#define N_PASOS ((int)(sizeof PASOS / sizeof PASOS[0]))
static uint32_t g_curso;
static void cur_lee(void) { g_curso = 0; g_cur_leido = 1; uint32_t n = 0; char *t = lee_salida("salida/curso.txt", &n); if (t) { const char *p = t; int v = 0; if (entero(&p, &v)) g_curso = (uint32_t)v; kfree(t); } }
static void cur_hecho(int i) { if (!hay_proy()) return; if (!g_cur_leido) cur_lee(); if (g_curso >> i & 1) return; g_curso |= 1u << i; char r[320], t[16] = ""; num(t, sizeof t, (int64_t)g_curso); completa(r, sizeof r, "salida"); (void)vfs_unid_mkdir(r); completa(r, sizeof r, "salida/curso.txt"); (void)vfs_write(r, t, sl(t)); g_ver++; }
static void cur_toca(const char *r)                                       /* se ha cambiado un archivo */
{
    static const struct { const char *d; int p; } D[] = { { "personajes/", 1 }, { "niveles/", 2 }, { "graficos/", 3 }, { "sonido/", 5 }, { "escenas/", 6 }, { "textos.txt", 6 }, { "creditos.txt", 6 }, { "codigo/", 8 } };
    for (unsigned i = 0; i < sizeof D / sizeof D[0]; i++) if (empieza(r, D[i].d)) cur_hecho(D[i].p == 1 && g_pest == PE_ANIM ? 4 : D[i].p);
}
static void pinta_curso(int x, int y, int w, int h)
{
    if (!g_cur_leido) cur_lee();
    int n = 0; for (int i = 0; i < N_PASOS; i++) n += (int)(g_curso >> i & 1); char t[60] = "Paso a paso: "; num(t, sizeof t, n); cat(t, " de ", sizeof t); num(t, sizeof t, N_PASOS); tx(x, y, 24, n == N_PASOS ? "Ya has pasado por todo" : t, 15, K_TXT, WF_BOLD); int yy = y + 32, col = w > 620 ? 2 : 1, lw = (w - (col - 1) * 10) / col, sig = 0; while (sig < N_PASOS && (g_curso >> sig & 1)) sig++;
    corta(x, yy, w, y + h - yy); for (int i = 0; i < N_PASOS; i++) { int f = yy + i / col * 62, cx = x + i % col * (lw + 10), si = (int)(g_curso >> i & 1), b = bajo(A_CURSO, i); if (f > y + h) break; rr(cx, f, lw, 56, 9, b ? K_CAJA2 : K_CAJA); if (i == sig) borde(cx, f, lw, 56, 9, K_ACC); if (si) ico(cx + 12, f + 18, 20, I_BIEN, K_OK); else { char k[4] = ""; num(k, sizeof k, i + 1); rr(cx + 11, f + 17, 22, 22, 11, K_CAJA2); txcen(cx + 11, f + 17, 22, 22, k, 12, i == sig ? K_ACC : K_DIM, WF_BOLD); } tx(cx + 44, f + 4, 18, PASOS[i].t, 13, si ? K_DIM : K_TXT, WF_BOLD); (void)parrafo(cx + 44, f + 21, lw - 54, 16, PASOS[i].q, 11, K_DIM, 2); zona(cx, f, lw, 56, A_CURSO, i); if (b) g_ayuda = "Ll\303\251vame"; }
    corta_no();
}
static int cop_accion(int a, int v)
{
    switch (a) {
    case A_COPG: dlg_abre(D_COPIA, "Guardar una copia", "Para encontrarla luego: qu\303\251 tiene, o qu\303\251 vas a probar.", "Guardarla", "", 0); return 1;
    case A_COPV: if (v < g_ncop) dlg_abre(D_COPV, "\302\277Volver a esa copia?", "El juego queda como estaba entonces. Lo de ahora se guarda antes en otra copia.", "Volver", 0, g_cop[v]); return 1;
    case A_COPB: if (v < g_ncop) dlg_abre(D_COPB, "\302\277Borrar esta copia?", "El juego no cambia. La copia no se puede recuperar.", "Borrarla", 0, g_cop[v]); return 1;
    case A_CURSO: { if (v >= N_PASOS) return 1; int q = PASOS[v].va; if (!q) { monta(M_JUGAR); return 1; } if (q >= 100) { elige_pest(q - 100, 0); return 1; } if ((q == N_COD || q == N_DIB) && !g_vista) { g_vista = 1; arbol(); } for (int i = 0; i < g_nno; i++) if (g_no[i].tipo == q) { elige(&g_no[i], q == N_PERS && v == 4 ? PE_ANIM : g_pest, 0); break; } return 1; }
    default: return 0;
    }
}
