/* SOMA_1411_NEOGEO_ESTUDIO: los archivos del proyecto (incluido en neo_est.c). Cada uno se lee una vez; un cambio guarda como estaba (para
 * deshacer), se escribe en el disco un momento despues y avisa de que hay que montar. Los textos son lineas "clave: valor". */
#define MAX_F 360
struct fich { char ruta[96]; uint8_t *d; uint32_t n; uint8_t hay, sucio; uint32_t ver, etq; uint64_t t; };
static struct fich g_f[MAX_F]; static int g_nf; static uint32_t g_fver = 1;
struct des { char ruta[96]; uint8_t *d; uint32_t n, etq, grupo; uint8_t hay; };
#define MAX_DES 400
static struct des g_des[MAX_DES], g_reh[MAX_DES]; static int g_ndes, g_nreh;
static uint32_t g_grupo; static uint64_t g_des_t; static int g_des_uno;    /* SOMA_1439_NEOGEO_BUSCA: 1, primero de varios archivos que se cambian a la vez; 2, los demas */
static uint64_t g_cambio; static int g_cambio_cod;                        /* cuando se cambio algo por ultima vez; y si fue el programa */
static void completa(char *o, uint32_t cap, const char *rel) { cpy(o, g_carpeta, cap); cat(o, "/", cap); cat(o, rel, cap); }
static struct fich *fi_hueco(const char *ruta)
{
    for (int i = 0; i < g_nf; i++) if (igual(g_f[i].ruta, ruta)) return &g_f[i];
    if (g_nf >= MAX_F) return 0;
    struct fich *f = &g_f[g_nf++]; memset(f, 0, sizeof *f); cpy(f->ruta, ruta, sizeof f->ruta); f->hay = 2;   /* 2: sin leer */
    return f;
}
/* el archivo, leido (acabado en un cero de mas); 0 si no existe */
static struct fich *fi(const char *ruta)
{
    if (!ruta[0]) return 0;
    struct fich *f = fi_hueco(ruta); if (!f) return 0;
    if (f->hay == 2) {
        char r[320]; completa(r, sizeof r, ruta); uint32_t n = 0; char *t = vfs_size(r) >= 0 ? vfs_read_alloc(r, &n) : 0;
        f->hay = 0; f->ver = ++g_fver;
        if (t) { uint8_t *b = (uint8_t *)kmalloc(n + 1); if (b) { memcpy(b, t, n); b[n] = 0; f->d = b; f->n = n; f->hay = 1; } kfree(t); }
    }
    return f->hay == 1 ? f : 0;
}
static void fi_olvida(const char *ruta) { for (int i = 0; i < g_nf; i++) if (igual(g_f[i].ruta, ruta) && !g_f[i].sucio) { if (g_f[i].d) kfree(g_f[i].d); g_f[i].d = 0; g_f[i].n = 0; g_f[i].hay = 2; g_f[i].ver = ++g_fver; } }
static void fi_todos_fuera(void) { for (int i = 0; i < g_nf; i++) if (g_f[i].d) kfree(g_f[i].d); g_nf = 0; }
static void des_libera(struct des *p, int *n) { for (int i = 0; i < *n; i++) if (p[i].d) kfree(p[i].d); *n = 0; }
static void carpetas_de(const char *ruta)
{
    for (uint32_t i = 0; ruta[i]; i++) if (ruta[i] == '/') { char p[96], r[320]; cpy(p, ruta, i + 1 < sizeof p ? i + 1 : sizeof p); completa(r, sizeof r, p); (void)vfs_unid_mkdir(r); }
}
static int fi_escribe(struct fich *f)
{
    char r[320]; completa(r, sizeof r, f->ruta); f->sucio = 0;
    if (f->hay != 1) { (void)vfs_delete(r); return 1; }
    if (vfs_write(r, (const char *)f->d, f->n) < 0) { carpetas_de(f->ruta); if (vfs_write(r, (const char *)f->d, f->n) < 0) { avisa_("No se puede escribir ", f->ruta, 1); return 0; } }
    return 1;
}
static void vuelca(int todo) { uint64_t t = ahora(); for (int i = 0; i < g_nf; i++) if (g_f[i].sucio && (todo || t - g_f[i].t > 500)) (void)fi_escribe(&g_f[i]); }
static int es_codigo(const char *r) { return empieza(r, "codigo/") || empieza(r, "motor/"); }
static void cur_toca(const char *r);
static void fi_cambia(struct fich *f, uint8_t *d, uint32_t n, int hay)     /* sin apuntar nada para deshacer */
{
    f->d = d; f->n = n; f->hay = (uint8_t)(hay ? 1 : 0); f->sucio = 1; f->t = g_cambio = ahora(); f->ver = ++g_fver; if (es_codigo(f->ruta)) g_cambio_cod = 1;
    des_cambia(f->ruta);                                                   /* SOMA_1434_NEOGEO_DESMONTADO */
    cur_toca(f->ruta);                                                     /* SOMA_1422: el curso */
    if (igual(f->ruta, "proyecto.txt") || igual(f->ruta, "sonido/efectos.txt")) g_arbol_mal = 1;   /* los efectos, SOMA_1442_NEOGEO_PISADAS: un efecto nuevo tiene que salir en los menus */
    g_ver++;
}
/* lo nuevo de un archivo. d: de kmalloc, con un cero de mas detras (pasa a ser suyo); 0 = borrarlo. etq: los cambios seguidos con la misma
 * etiqueta (arrastrar una barra) se deshacen de una vez */
static void fi_pon(const char *ruta, uint8_t *d, uint32_t n, uint32_t etq)
{
    struct fich *f = fi_hueco(ruta); if (!f) { if (d) kfree(d); return; }
    (void)fi(ruta); uint64_t t = ahora();
    if (d && f->hay == 1 && f->n == n) { uint32_t i = 0; while (i < n && d[i] == f->d[i]) i++; if (i == n) { kfree(d); return; } }
    int junta = etq && g_ndes && g_des[g_ndes - 1].etq == etq && igual(g_des[g_ndes - 1].ruta, ruta) && t - g_des_t < 1500;
    if (g_des_uno == 1 || !g_grupo || (!g_des_uno && t - g_des_t > 40)) g_grupo++;
    if (g_des_uno) g_des_uno = 2;                           /* lo que se hace de una vez, se deshace de una vez */
    g_des_t = t; des_libera(g_reh, &g_nreh);
    if (junta) { if (f->d) kfree(f->d); }
    else {
        if (g_ndes == MAX_DES) { if (g_des[0].d) kfree(g_des[0].d); memmove(g_des, g_des + 1, sizeof g_des[0] * (MAX_DES - 1)); g_ndes--; }
        struct des *q = &g_des[g_ndes++]; cpy(q->ruta, ruta, sizeof q->ruta); q->d = f->d; q->n = f->n; q->hay = f->hay == 1; q->etq = etq; q->grupo = g_grupo;
        uint32_t s = 0; for (int i = g_ndes - 1; i >= 0; i--) { s += g_des[i].n; if (s > (48u << 20)) { for (int j = 0; j <= i; j++) if (g_des[j].d) kfree(g_des[j].d); memmove(g_des, g_des + i + 1, sizeof g_des[0] * (size_t)(g_ndes - i - 1)); g_ndes -= i + 1; break; } }
    }
    fi_cambia(f, d, n, d != 0);
}
static int deshaz(struct des *a, int *na, struct des *b, int *nb)
{
    if (!*na) return 0;
    uint32_t g = a[*na - 1].grupo;
    while (*na && a[*na - 1].grupo == g) {
        struct des q = a[--*na]; struct fich *f = fi_hueco(q.ruta); if (!f) { if (q.d) kfree(q.d); continue; } (void)fi(q.ruta);
        if (*nb < MAX_DES) { struct des *z = &b[(*nb)++]; *z = q; z->d = f->d; z->n = f->n; z->hay = f->hay == 1; } else if (f->d) kfree(f->d);
        fi_cambia(f, q.d, q.n, q.hay);
    }
    g_arbol_mal = 1; return 1;
}

/* ---------------------------------------------------------------- clave: valor. "color#1" es la segunda palabra del valor de color */
static const char *dt_linea(const char *t, const char *clave, uint32_t cl, const char **val)
{
    for (const char *p = t; p && *p; ) {
        const char *s = salta(p); uint32_t i = 0; while (i < cl && s[i] == clave[i]) i++;
        if (i == cl) { const char *q = salta(s + i); if (*q == ':') { *val = salta(q + 1); return p; } }
        while (*p && *p != '\n') p++;
        if (*p) p++;
    }
    return 0;
}
static int gol_dt(const char *t, const char *clave, char *o, uint32_t cap); static void gol_pon(const char *ruta, const char *clave, const char *valor);   /* SOMA_1437_NEOGEO_GOLPES: "@NOMBRE.campo", neo_est_gol.inc */
static uint32_t clave_n(const char *c, int *pal) { uint32_t k = 0; while (c[k] && c[k] != '#') k++; *pal = -1; if (c[k]) *pal = c[k + 1] - '0'; return k; }
static int dt_de(const char *t, const char *clave, char *o, uint32_t cap)
{
    if (clave[0] == '@') return gol_dt(t, clave, o, cap);
    int pal; uint32_t cl = clave_n(clave, &pal); const char *v; if (cap) o[0] = 0;
    if (!t || !dt_linea(t, clave, cl, &v)) return 0;
    uint32_t k = 0; if (pal >= 0) { while (pal--) { while (*v && *v != ' ' && *v != '\n' && *v != '\t') v++; v = salta(v); } while (*v && *v != ' ' && *v != '\t' && *v != '\n' && *v != '\r' && k + 1 < cap) o[k++] = *v++; }
    else { while (*v && *v != '\n' && *v != '\r' && k + 1 < cap) o[k++] = *v++; while (k && o[k - 1] == ' ') k--; }
    o[k] = 0; return 1;
}
static int dt(const char *ruta, const char *clave, char *o, uint32_t cap) { struct fich *f = fi(ruta); if (cap) o[0] = 0; return f ? dt_de((const char *)f->d, clave, o, cap) : 0; }
static int g_junta;                                                       /* se esta arrastrando una barra */
/* cambia (o anade, detras de las otras claves; o quita, si valor es 0) */
static void dt_pon(const char *ruta, const char *clave, const char *valor)
{
    if (clave[0] == '@') { gol_pon(ruta, clave, valor); return; }
    struct fich *f = fi(ruta); const char *t = f ? (const char *)f->d : ""; uint32_t n = f ? f->n : 0; int pal; uint32_t cl = clave_n(clave, &pal); const char *v = 0, *l = dt_linea(t, clave, cl, &v);
    char ent[600];
    if (pal >= 0) {                                                       /* solo una palabra: se rehace el valor entero */
        char viejo[300], q[60]; char cc[40]; cpy(cc, clave, cl + 1 < sizeof cc ? cl + 1 : sizeof cc); dt_de(t, cc, viejo, sizeof viejo); const char *p = viejo; ent[0] = 0;
        for (int i = 0; ; i++) { p = salta(p); uint32_t k = 0; while (*p && *p != ' ' && k + 1 < sizeof q) q[k++] = *p++; q[k] = 0; if (!k && i > pal) break; if (i) cat(ent, " ", sizeof ent); cat(ent, i == pal ? valor : k ? q : "0", sizeof ent); if (i > 40) break; }
        valor = ent;
    }
    uint32_t a, b;                                                        /* lo que se cambia: de a a b */
    if (l) { a = (uint32_t)(l - t); b = a; while (t[b] && t[b] != '\n') b++; if (t[b]) b++; }
    else {
        if (!valor) return;
        a = 0; for (uint32_t p = 0; p < n; ) { const char *s = salta(t + p); uint32_t e = p; while (t[e] && t[e] != '\n') e++; int dos = 0; for (const char *z = s; *z && *z != '\n' && *z != '#'; z++) if (*z == ':') { dos = 1; break; }
            if (empieza(s, "anim ") || empieza(s, "movimiento ") || empieza(s, "mapa") || empieza(s, "objeto ")) break;
            p = t[e] ? e + 1 : e; if (dos) a = p; }
        b = a;
    }
    char cc[40]; cpy(cc, clave, cl + 1 < sizeof cc ? cl + 1 : sizeof cc);
    uint32_t vn = valor ? sl(valor) : 0, ln = valor ? cl + 2 + vn + 1 : 0, falta = a && t[a - 1] != '\n' ? 1 : 0;
    uint8_t *d = (uint8_t *)kmalloc(n - (b - a) + ln + falta + 1); if (!d) return;
    uint32_t k = a; memcpy(d, t, a); if (falta && valor) d[k++] = '\n';
    if (valor) { memcpy(d + k, cc, cl); k += cl; d[k++] = ':'; d[k++] = ' '; memcpy(d + k, valor, vn); k += vn; d[k++] = '\n'; }
    memcpy(d + k, t + b, n - b); k += n - b; d[k] = 0;
    fi_pon(ruta, d, k, g_junta ? suma_h(2166136261u, (const uint8_t *)clave, sl(clave)) : 0);
}
static void texto_pon(const char *ruta, const char *t, uint32_t n, uint32_t etq) { uint8_t *d = (uint8_t *)kmalloc(n + 1); if (!d) return; memcpy(d, t, n); d[n] = 0; fi_pon(ruta, d, n, etq); }

/* ---------------------------------------------------------------- las listas de proyecto.txt */
struct lista { char n[64][32]; int k; };
static struct lista g_lpe, g_lni, g_lca, g_lef, g_les;                           /* personajes, niveles, canciones, efectos y escenas */
static void lee_lista(const char *clave, struct lista *l)
{
    struct fich *f = fi("proyecto.txt"); l->k = 0; const char *v; if (!f || !dt_linea((const char *)f->d, clave, sl(clave), &v)) return;
    while (*v && *v != '\n' && *v != '\r' && l->k < 64) { v = salta(v); uint32_t k = 0; while (*v && *v != ' ' && *v != ',' && *v != '\t' && *v != '\n' && *v != '\r') { if (k < 31) l->n[l->k][k++] = *v; v++; } l->n[l->k][k] = 0; if (k) l->k++; while (*v == ',' || *v == ' ' || *v == '\t') v++; }
}
static void escribe_lista(const char *clave, const struct lista *l) { static char t[64 * 33]; t[0] = 0; for (int i = 0; i < l->k; i++) { if (i) cat(t, " ", sizeof t); cat(t, l->n[i], sizeof t); } dt_pon("proyecto.txt", clave, t); }
static int en_lista(const struct lista *l, const char *n) { for (int i = 0; i < l->k; i++) if (igual(l->n[i], n)) return i; return -1; }
static void lee_efectos(void)                                             /* los nombres: antes de los dos puntos de cada linea */
{
    struct fich *f = fi("sonido/efectos.txt"); g_lef.k = 0; if (!f) return;
    for (const char *p = (const char *)f->d; *p; ) { const char *s = salta(p); uint32_t k = 0; if (*s != '#') { while (s[k] && s[k] != ':' && s[k] != ' ' && s[k] != '\n' && k < 31) k++; if (k && *salta(s + k) == ':' && g_lef.k < 64) { memcpy(g_lef.n[g_lef.k], s, k); g_lef.n[g_lef.k++][k] = 0; } } while (*p && *p != '\n') p++; if (*p) p++; }
}
/* lo que hay en una carpeta del proyecto con esa extension */
static char g_dib[160][48], g_cod[64][48], g_mot[32][48]; static int g_ndib, g_ncod, g_nmot;
static int lee_dir(const char *dir, const char *e1, const char *e2, char (*o)[48], int max)
{
    char r[320]; completa(r, sizeof r, dir); int n = 0;
    if (empieza(g_carpeta, "/tmp")) {                                      /* la memoria de SOMA: los nombres, separados por comas */
        static char b[16384]; (void)vfs_format_list_ext(1, r, b, sizeof b); uint32_t L = sl(r);
        for (const char *p = b; *p && n < max; ) { while (*p == ' ' || *p == ',' || *p == '\n') p++; char q[200]; uint32_t k = 0; while (*p && *p != ',' && *p != '\n') { if (k + 1 < sizeof q) q[k++] = *p; p++; } q[k] = 0; const char *c = empieza(q, r) && q[L] == '/' ? q + L + 1 : q; int hon = 0; for (const char *z = c; *z; z++) hon += *z == '/'; if (*c && !hon && sl(c) < 48 && (acaba(c, e1) || (e2 && acaba(c, e2)))) cpy(o[n++], c, 48); }
    } else {
        int tot = 0; if (unid_listar(r, 0, 0, &tot) < 0 || tot <= 0) return 0; if (tot > 600) tot = 600;
        struct exfat_dirent *d = (struct exfat_dirent *)kmalloc((uint32_t)(tot + 1) * sizeof *d); if (!d) return 0;
        int k = unid_listar(r, d, tot, &tot); for (int i = 0; i < k && n < max; i++) if (!d[i].is_dir && sl(d[i].name) < 48 && d[i].name[0] != '.' && (acaba(d[i].name, e1) || (e2 && acaba(d[i].name, e2)))) cpy(o[n++], d[i].name, 48);
        kfree(d);
    }
    for (int i = 1; i < n; i++) for (int j = i; j > 0; j--) { const char *a = o[j - 1], *b = o[j]; while (*a && *a == *b) { a++; b++; } if ((uint8_t)*a <= (uint8_t)*b) break; char t[48]; cpy(t, o[j], 48); cpy(o[j], o[j - 1], 48); cpy(o[j - 1], t, 48); }
    return n;
}
static void lee_carpetas(void) { if (g_desm) { g_ndib = lee_dir("tiles", ".png", 0, g_dib, 160); g_ncod = lee_dir("codigo", ".asm", 0, g_cod, 64); g_nmot = 0; g_arbol_mal = 1; return; }   /* SOMA_1434 */
    g_ndib = lee_dir("graficos", ".png", 0, g_dib, 160); g_ncod = lee_dir("codigo", ".ns", ".asm", g_cod, 64); g_nmot = lee_dir("motor", ".ns", ".asm", g_mot, 32); g_arbol_mal = 1; }
