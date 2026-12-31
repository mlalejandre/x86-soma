/* SOMA_1411_NEOGEO_ESTUDIO: abrir y crear proyectos, y anadir, copiar, quitar y cambiar de nombre lo que llevan (incluido en neo_est.c) */
struct proy { char n[96], tit[64]; };
static struct proy g_pr[80]; static int g_npr, g_pr_desp;
static int g_plant; static struct tfield g_ntf; static char g_nbuf[64]; static int g_nfoco; static int g_creando;
static char g_ultimo[96];
static void ajustes_ruta(char *r, uint32_t cap) { cpy(r, nj_base(), cap); cat(r, "/estudio.txt", cap); }
static void ajustes_guarda(void) { char r[200], t[200]; ajustes_ruta(r, sizeof r); t[0] = 0; cat(t, "ultimo: ", sizeof t); cat(t, g_ultimo, sizeof t); cat(t, "\nvista: ", sizeof t); num(t, sizeof t, g_vista); cat(t, "\n", sizeof t); (void)vfs_write(r, t, sl(t)); }
static void ajustes_lee(void) { char r[200], q[16]; ajustes_ruta(r, sizeof r); uint32_t n = 0; char *t = vfs_size(r) > 0 ? vfs_read_alloc(r, &n) : 0; if (!t) return; char b[200]; uint32_t k = n < sizeof b - 1 ? n : (uint32_t)sizeof b - 1; memcpy(b, t, k); b[k] = 0; kfree(t); (void)dt_de(b, "ultimo", g_ultimo, sizeof g_ultimo); if (dt_de(b, "vista", q, sizeof q) && q[0] >= '0' && q[0] <= '2') g_vista = q[0] - '0'; }
static void proy_mira(const char *nom)                                    /* un proyecto de la lista: su nombre y un dibujo */
{
    char r[320]; car_de(nom, r, sizeof r);
    if (nom[0] == DES_MARCA) { if (g_npr < 80 && des_vale(r)) { struct proy *p = &g_pr[g_npr++]; memset(p, 0, sizeof *p); cpy(p->n, nom, sizeof p->n); cpy(p->tit, nom + 1, sizeof p->tit); } return; }   /* SOMA_1434 */
    cat(r, "/proyecto.txt", sizeof r); uint32_t n = 0; char *t = vfs_size(r) > 0 ? vfs_read_alloc(r, &n) : 0; if (!t || g_npr >= 80) { if (t) kfree(t); return; }
    char *b = (char *)kmalloc(n + 1); if (!b) { kfree(t); return; }
    memcpy(b, t, n); b[n] = 0; kfree(t); struct proy *p = &g_pr[g_npr++]; memset(p, 0, sizeof *p); cpy(p->n, nom, sizeof p->n); if (!dt_de(b, "nombre", p->tit, sizeof p->tit) || !p->tit[0]) cpy(p->tit, nom, sizeof p->tit);
    kfree(b);
}
static void proy_carpetas(int des)                                         /* des: los del Deconstructor */
{
    const char *b = des ? nj_base_des() : nj_base(), *fin = des ? "/codigo/p_00.asm" : "/proyecto.txt"; char n[96]; n[0] = DES_MARCA;
    if (b[1] == 't') { static char l[16384]; uint32_t L = sl(b); (void)vfs_format_list_ext(1, b, l, sizeof l); for (const char *p = l; *p; p++) if (empieza(p, b) && p[L] == '/') { const char *q = p + L + 1; uint32_t k = 0; while (q[k] && q[k] != '/' && q[k] != ',' && k < 90) { n[k + (uint32_t)des] = q[k]; k++; } n[k + (uint32_t)des] = 0; if (!k || !empieza(q + k, fin)) continue; proy_mira(n); } }
    else {
        int tot = 0; if (unid_listar(b, 0, 0, &tot) < 0 || tot <= 0) return;
        if (tot > 400) tot = 400;
        struct exfat_dirent *d = (struct exfat_dirent *)kmalloc((uint32_t)(tot + 1) * sizeof *d); if (!d) return;
        int k = unid_listar(b, d, tot, &tot); for (int i = 0; i < k; i++) if (d[i].is_dir && sl(d[i].name) < 94) { cpy(n + des, d[i].name, sizeof n - 1); proy_mira(n); }
        kfree(d);
    }
}
static void proy_lista(void)
{
    g_npr = 0; proy_carpetas(0); proy_carpetas(1);                         /* SOMA_1434_NEOGEO_DESMONTADO: y los del Deconstructor */
    for (int i = 0; i < g_npr; i++) if (igual(g_pr[i].n, g_ultimo) && i) { struct proy t = g_pr[i]; memmove(g_pr + 1, g_pr, sizeof g_pr[0] * (size_t)i); g_pr[0] = t; }
}
static void cierra_proy(void)
{
    if (hay_proy()) { texto_cierra(); vuelca(1); nj_estado(&g_j); if (g_j.puesto) nj_orden(NJ_PARA, 0); }
    fi_todos_fuera(); im_todas_fuera(); niv_suelta(); des_libera(g_des, &g_ndes); des_libera(g_reh, &g_nreh); g_nerr = 0; g_sim = 0; g_monta_luego = 0; g_cambio = 0; g_cambio_cod = 0; g_listo = 0; g_pj_ver = 0; g_prueba_n[0] = g_prueba_l[0] = g_prueba_e[0] = g_prueba_g[0] = 0; g_prueba_x = -1; g_dir_nivel = g_dir_jug = 0; g_monta_tam = 0; g_sala = g_toca = 0; g_can_mudos = 0;
    ia_cierra(); memset(&g_sel, 0, sizeof g_sel); g_foco_juego = 0; g_grande = 0; g_izq_desp = 0; g_pop.si = 0; g_dlg.si = 0;
}
static int abre_proy(const char *nom)
{
    char r[320], c[200]; car_de(nom, c, sizeof c); cpy(r, c, sizeof r); cat(r, "/proyecto.txt", sizeof r);
    if (nom[0] == DES_MARCA && !des_prepara(c, nom + 1)) { avisa_("Esa carpeta no es de un juego de Neo Geo desmontado: ", nom + 1, 1); return 0; }   /* SOMA_1434 */
    if (vfs_size(r) <= 0) { avisa_("No encuentro ese proyecto: ", nom, 1); return 0; }
    cierra_proy(); g_ref_hay = -1; g_pr_ver = 0; /* SOMA_1430_NEOGEO_COMPARA */ cpy(g_carpeta, c, sizeof g_carpeta); { char q[8]; g_desm = dt("proyecto.txt", "desmontado", q, sizeof q) && q[0] == 's'; g_dcam_todo = 1; g_dtod_va = 0; g_dcam[0] = g_dcam_va[0] = 0; g_fcw = g_fch = 0; } cpy(g_nombre, nom, sizeof g_nombre); g_pant = P_PROY; g_cur_leido = g_cop_leidas = 0; cpy(g_ultimo, nom, sizeof g_ultimo); ajustes_guarda();
    lee_carpetas(); arbol(); int k = 0; for (int i = g_nno - 1; i >= 0; i--) if (g_no[i].tipo == N_NIVEL) k = i;
    elige(&g_no[k], PE_MAPA, 0); g_ver++; return 1;
}
static void a_inicio(void) { cierra_proy(); g_pant = P_INICIO; proy_lista(); g_ver++; }
static void nombre_carpeta(const char *t, char *o, uint32_t cap)          /* "Mi Juego!" -> "Mi-Juego" */
{
    uint32_t k = 0; for (const uint8_t *p = (const uint8_t *)t; *p && k + 1 < cap; p++) { int c = *p; if (c == 0xC3 && p[1]) { int d = p[1] | 0x20; p++; c = d == 0xA1 ? 'a' : d == 0xA9 ? 'e' : d == 0xAD ? 'i' : d == 0xB3 ? 'o' : d == 0xBA || d == 0xBC ? 'u' : d == 0xB1 ? 'n' : 0; if (!c) continue; } if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || cifra((char)c) || c == '_') o[k++] = (char)c; else if (k && o[k - 1] != '-') o[k++] = '-'; }
    while (k && o[k - 1] == '-') k--;
    o[k] = 0;
}
static void crea_proy(void)
{
    char dir[96], car[200]; nombre_carpeta(g_nbuf, dir, sizeof dir); if (!dir[0]) { avisa_("Escribe un nombre para el juego.", "", 1); g_nfoco = 1; return; }
    for (int i = 0; i < g_npr; i++) if (igual(g_pr[i].n, dir)) { avisa_("Ya tienes un juego que se llama as\303\255: ", dir, 1); return; }
    cpy(car, nj_base(), sizeof car); cat(car, "/", sizeof car); cat(car, dir, sizeof car);
    if (!nj_trabaja(3, car, g_nbuf, neo_proy_plantilla(g_plant))) { avisa_("Espera a que acabe lo que se est\303\241 montando.", "", 1); return; }
    g_creando = 1; cpy(g_nombre, dir, sizeof g_nombre); g_ver++;
}

/* ---------------------------------------------------------------- anadir, copiar, quitar, cambiar de nombre */
static int limpio(const char *t, char *o, uint32_t cap)                   /* un nombre para el programa: letras, cifras y _ */
{
    char b[96]; nombre_carpeta(t, b, sizeof b); uint32_t k = 0; for (const char *p = b; *p && k + 1 < cap && k < 30; p++) { char c = *p; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if (c == '-') c = '_'; if (!k && (cifra(c) || c == '_')) continue; o[k++] = c; } o[k] = 0; return k > 0;
}
static const char *dir_de(int tipo) { return tipo == N_NIVEL ? "niveles" : tipo == N_PERS ? "personajes" : tipo == N_ESCENA ? "escenas" : "sonido"; }
static const char *clave_de(int tipo) { return tipo == N_NIVEL ? "niveles" : tipo == N_PERS ? "personajes" : tipo == N_ESCENA ? "escenas" : "canciones"; }
static struct lista *lista_de(int tipo) { return tipo == N_NIVEL ? &g_lni : tipo == N_PERS ? &g_lpe : tipo == N_ESCENA ? &g_les : &g_lca; }
static int hay_nombre(int tipo, const char *n)
{
    if (tipo == N_DIB || tipo == N_COD) { char r[96]; cpy(r, tipo == N_DIB ? "graficos/" : "codigo/", sizeof r); cat(r, n, sizeof r); cat(r, tipo == N_DIB ? ".png" : ".ns", sizeof r); return fi(r) != 0; }
    if (tipo == N_CANCION && (igual(n, "efectos") || igual(n, "instrumentos"))) return 1;
    return en_lista(lista_de(tipo), n) >= 0;
}
static void sin_repetir(int tipo, char *n, uint32_t cap) { if (!hay_nombre(tipo, n)) return; char b[40]; cpy(b, n, 28); while (sl(b) && cifra(b[sl(b) - 1])) b[sl(b) - 1] = 0; for (int i = 2; i < 100; i++) { cpy(n, b, cap); num(n, cap, i); if (!hay_nombre(tipo, n)) return; } }
/* un monigote para empezar a dibujar: dos cuadros de una bola con ojos */
static void monigote(const char *ruta, int w, int h, int cuadros, uint32_t color)
{
    int W = w * cuadros; uint32_t *p = (uint32_t *)kmalloc((uint32_t)(W * h) * 4u); if (!p) return;
    memset(p, 0, (uint32_t)(W * h) * 4u);
    for (int c = 0; c < cuadros; c++) {
        int b = c & 1, cx = w / 2, cy = h * 5 / 8 + b, rx = w * 3 / 8 + b, ry = h * 3 / 8 - b * 2;
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int dx = 2 * (x - cx) + 1, dy = 2 * (y - cy) + 1; int64_t e = (int64_t)dx * dx * ry * ry + (int64_t)dy * dy * rx * rx, u = 4ll * rx * rx * ry * ry; if (e > u || y >= h - 1) continue; uint32_t k = e > u * 78 / 100 ? 0xFF1A1420u : 0xFF000000u | (dy < -ry && dx < 0 ? color : (color >> 1 & 0x7F7F7F) + (color >> 2 & 0x3F3F3F)); p[y * W + c * w + x] = k; }
        for (int o = 0; o < 2; o++) for (int y = 0; y < h / 8; y++) for (int x = 0; x < w / 10; x++) { int px = cx + (o ? w / 12 : -w / 12 - w / 10 + 1) + w / 10 + x, py = cy - ry / 3 + y; p[py * W + c * w + px] = x >= w / 20 ? 0xFF1A1420u : 0xFFFFFFFFu; }
    }
    im_guarda(ruta, p, W, h, 0); kfree(p);
}
static void anade(int tipo, const char *nom, const char *copia)           /* copia: el nombre del que se copia, o 0 */
{
    char n[40], r[96], r2[96]; if (!limpio(nom, n, sizeof n)) { avisa_("Ese nombre no vale: pon letras y cifras.", "", 1); return; }
    sin_repetir(tipo, n, sizeof n); static char t[4096]; t[0] = 0;
    if (tipo == N_DIB || tipo == N_COD) {
        cpy(r, tipo == N_DIB ? "graficos/" : "codigo/", sizeof r); cat(r, n, sizeof r); cat(r, tipo == N_DIB ? ".png" : ".ns", sizeof r);
        if (copia) { cpy(r2, tipo == N_DIB ? "graficos/" : "codigo/", sizeof r2); cat(r2, copia, sizeof r2); struct fich *f = fi(r2); if (f) texto_pon(r, (const char *)f->d, f->n, 0); }
        else if (tipo == N_DIB) monigote(r, 32, 32, 4, 0x5FB8F0u);
        else { cat(t, "# Para usarlo, en codigo/principal.ns: import ", sizeof t); cat(t, n, sizeof t); cat(t, "\nimport juego\n\ndef saluda():\n    escribe_centro(12, \"HOLA\")\n", sizeof t); texto_pon(r, t, sl(t), 0); }
        vuelca(1); lee_carpetas(); (void)elige_ruta(r, tipo == N_DIB ? PE_DIB : PE_TEXTO, 0); return;
    }
    struct lista *L = lista_de(tipo); if (L->k >= 64) { avisa_("Ya hay 64: no caben m\303\241s.", "", 1); return; }
    ruta_de(r, sizeof r, dir_de(tipo), n);
    if (copia) { ruta_de(r2, sizeof r2, dir_de(tipo), copia); struct fich *f = fi(r2); if (f) texto_pon(r, (const char *)f->d, f->n, 0); }
    else if (tipo == N_PERS) {
        char g[96]; cpy(g, "graficos/", sizeof g); cat(g, n, sizeof g); cat(g, ".png", sizeof g); static const uint32_t C[] = { 0xF07F5Fu, 0x5FD08Au, 0xF0C850u, 0xB48CF0u, 0x5FB8F0u }; if (!fi(g)) monigote(g, 32, 32, 4, C[L->k % 5]);
        cat(t, "imagen: ", sizeof t); cat(t, g, sizeof t); cat(t, "\ncuadro: 32x32\ncomportamiento: patrulla\nvelocidad: 1\nvida: 1\ndano: 1\npuntos: 100\ncuerpo: 6 8 20 24\n\nanim quieto: 0*20 1*20\nanim anda: 0*8 1*8 2*8 3*8\nanim muere: 1*20 una\n", sizeof t); texto_pon(r, t, sl(t), 0);
    } else if (tipo == N_NIVEL) {
        char c[96] = "graficos/suelo.png", q[96], v[200]; int ti = 0; if (g_lni.k) { ruta_de(q, sizeof q, "niveles", g_lni.n[g_sel.tipo == N_NIVEL ? g_sel.i : 0]); (void)dt(q, "casillas", c, sizeof c); ti = 1; }
        cat(t, "titulo: ", sizeof t); cat(t, nom, sizeof t); cat(t, "\ncasillas: ", sizeof t); cat(t, c, sizeof t); cat(t, "\n", sizeof t);
        static const char *const K[] = { "tipos", "fondo", "fondo_velocidad", "color", "musica", "camara" }; for (int i = 0; i < 6; i++) if (ti && dt(q, K[i], v, sizeof v) && v[0]) { cat(t, K[i], sizeof t); cat(t, ": ", sizeof t); cat(t, v, sizeof t); cat(t, "\n", sizeof t); }
        int s = 1; if (ti) { struct niv *z = niv_lee(g_lni.n[g_sel.tipo == N_NIVEL ? g_sel.i : 0]); if (z) for (int i = 1; i < 4096; i++) if (z->tipo[i] == 1) { s = i; break; } }
        cat(t, "mapa: 40x14\n", sizeof t); for (int y = 0; y < 14; y++) { for (int x = 0; x < 40; x++) { if (y < 12) cat(t, " .", sizeof t); else { cat(t, " ", sizeof t); num(t, sizeof t, s); } } cat(t, "\n", sizeof t); }
        for (int k = 0; k < 2; k++) for (int i = 0; i < g_lpe.k; i++) { struct persj *p = pers_lee(g_lpe.n[i]); if (p && (k ? p->modo == 11 : p->modo <= 1)) { cat(t, "objeto ", sizeof t); cat(t, g_lpe.n[i], sizeof t); cat(t, " ", sizeof t); num(t, sizeof t, k ? 576 : 32); cat(t, " ", sizeof t); num(t, sizeof t, 192 - p->fh); cat(t, "\n", sizeof t); break; } }
        texto_pon(r, t, sl(t), 0);
    } else if (tipo == N_ESCENA) {
        cat(t, "pagina: ", sizeof t); char q[96] = "no"; for (int i = 0; i < g_ndib; i++) { char z[96] = "graficos/"; cat(z, g_dib[i], sizeof z); struct img *m = im(z); if (m && m->w >= 320 && m->h >= 224) { cpy(q, z, sizeof q); break; } } cat(t, q, sizeof t);
        cat(t, "\n  es: Aqu\303\255 empieza la historia...\n", sizeof t); texto_pon(r, t, sl(t), 0); if (!dt("proyecto.txt", "escena_inicio", q, sizeof q) || !q[0]) dt_pon("proyecto.txt", "escena_inicio", n);
    } else {
        static const char *const PI[] = { "fm bajo", "fm piano", "ssg pulso", "voz" }; cat(t, "titulo: ", sizeof t); cat(t, nom, sizeof t); cat(t, "\ntempo: 7\norden: A\n\n", sizeof t);
        struct fich *f = fi("sonido/instrumentos.txt"); int nc = 0; for (int i = 0; i < 4; i++) { const char *v; if (i < 3 && (!f || !dt_linea((const char *)f->d, PI[i], sl(PI[i]), &v))) continue; cat(t, "canal ", sizeof t); cat(t, PI[i], sizeof t); cat(t, " vol 12\n", sizeof t); nc++; }
        cat(t, "\npatron A 32\n", sizeof t); for (int y = 0; y < 32; y++) { for (int i = 0; i < nc; i++) cat(t, i ? "   ..." : "...", sizeof t); cat(t, "\n", sizeof t); } texto_pon(r, t, sl(t), 0);
    }
    cpy(L->n[L->k++], n, 32); escribe_lista(clave_de(tipo), L); arbol(); (void)elige_ruta(r, tipo == N_NIVEL ? PE_MAPA : tipo == N_PERS ? PE_ANIM : tipo == N_ESCENA ? PE_HIS : PE_SON, 0);
}
static int g_borra_t; static char g_borra_n[48];
/* SOMA_1416: lo que nombraba a lo que se quita se queda sin nada, y no da error al montar */
static void sin_ref(const char *ruta, const char *cl, const char *n) { char v[96]; if (dt(ruta, cl, v, sizeof v) && igual(v, n)) dt_pon(ruta, cl, 0); }
static const char *const REF_P[] = { "dispara", "suelta", 0 }, *const REF_E[] = { "escena_inicio", "escena_final", 0 }, *const REF_C[] = { "musica_titulo", "musica_creditos", 0 };
static void cambia_palabra(const char *ruta, const char *pre, const char *v, const char *n);
static void con_refs(int tipo, const char *v, const char *n)              /* n: el nombre nuevo, o 0 si se quita */
{
    char q[96];
#define REF(ruta, cl) do { if (n) cambia_palabra(ruta, cl, v, n); else sin_ref(ruta, cl, v); } while (0)
    for (int k = 0; k < g_lpe.k; k++) { ruta_de(q, sizeof q, "personajes", g_lpe.n[k]); if (tipo == N_PERS) for (int i = 0; REF_P[i]; i++) REF(q, REF_P[i]); if (tipo == N_ESCENA) REF(q, "dice"); }
    for (int k = 0; k < g_lni.k; k++) { ruta_de(q, sizeof q, "niveles", g_lni.n[k]); if (tipo == N_ESCENA) REF(q, "escena"); if (tipo == N_CANCION) REF(q, "musica"); }
    for (int k = 0; k < g_les.k; k++) { ruta_de(q, sizeof q, "escenas", g_les.n[k]); if (tipo == N_CANCION) REF(q, "musica"); if (tipo == N_PERS) { if (n) cambia_palabra(q, "  habla", v, n); else { char pre[60] = "  habla: "; cat(pre, v, sizeof pre); struct fich *f = fi(q); if (f) { uint8_t *d = (uint8_t *)kmalloc(f->n + 1); if (d) { uint32_t o = 0; for (const char *p = (const char *)f->d; *p; ) { const char *e = p; while (*e && *e != '\n') e++; const char *z = e; if (*e) e++; if (!(empieza(p, pre) && salta(p + sl(pre)) == z)) { memcpy(d + o, p, (size_t)(e - p)); o += (uint32_t)(e - p); } p = e; } d[o] = 0; if (o == f->n) kfree(d); else fi_pon(q, d, o, 0); } } } } }
    if (tipo == N_PERS) REF("proyecto.txt", "segundo");
    if (tipo == N_ESCENA) for (int i = 0; REF_E[i]; i++) REF("proyecto.txt", REF_E[i]);
    if (tipo == N_CANCION) for (int i = 0; REF_C[i]; i++) REF("proyecto.txt", REF_C[i]);
#undef REF
}
static void sin_el(int tipo, const char *n) { con_refs(tipo, n, 0); }
static void quita_nodo(void)
{
    char r[96]; if (g_borra_t == N_DIB || g_borra_t == N_COD) { cpy(r, g_borra_t == N_DIB ? "graficos/" : "codigo/", sizeof r); cat(r, g_borra_n, sizeof r); fi_pon(r, 0, 0, 0); vuelca(1); lee_carpetas(); }
    else { struct lista *L = lista_de(g_borra_t); int i = en_lista(L, g_borra_n); if (i < 0) return; for (; i + 1 < L->k; i++) cpy(L->n[i], L->n[i + 1], 32); L->k--; escribe_lista(clave_de(g_borra_t), L); ruta_de(r, sizeof r, dir_de(g_borra_t), g_borra_n); fi_pon(r, 0, 0, 0);
        sin_el(g_borra_t, g_borra_n);
        if (g_borra_t == N_PERS) for (int k = 0; k < g_lni.k; k++) {       /* y los que habia puestos en los niveles */
            ruta_de(r, sizeof r, "niveles", g_lni.n[k]); struct fich *f = fi(r); if (!f) continue; uint8_t *d = (uint8_t *)kmalloc(f->n + 1); if (!d) continue; uint32_t o = 0; char pre[48] = "objeto "; cat(pre, g_borra_n, sizeof pre); cat(pre, " ", sizeof pre);
            for (const char *p = (const char *)f->d; *p; ) { const char *e = p; while (*e && *e != '\n') e++; if (*e) e++; if (!empieza(p, pre)) { memcpy(d + o, p, (size_t)(e - p)); o += (uint32_t)(e - p); } p = e; } d[o] = 0; fi_pon(r, d, o, 0); }
    }
    arbol(); elige(&g_no[0], PE_VER, 0); avisa("Quitado. Ctrl+Z lo trae de vuelta.");
}
/* en todo el archivo, la palabra vieja tras ese principio de linea, por la nueva */
static void cambia_palabra(const char *ruta, const char *pre, const char *v, const char *n)
{
    struct fich *f = fi(ruta); if (!f) return; uint32_t pl = sl(pre), vl = sl(v), nl = sl(n), cap = f->n + 1; const char *t = (const char *)f->d; for (const char *p = t; *p; p++) cap += *p == '\n' ? nl : 0; uint8_t *d = (uint8_t *)kmalloc(cap + nl); if (!d) return; uint32_t o = 0; int hay = 0;
    for (const char *p = t; *p; ) { const char *e = p; while (*e && *e != '\n') e++; if (*e) e++; const char *q = p + pl; if (empieza(p, pre)) { q = salta(q); if (*q == ':') q = salta(q + 1); } if (empieza(p, pre) && empieza(q, v) && (q[vl] == ' ' || q[vl] == '\n' || !q[vl] || q[vl] == '\r')) { memcpy(d + o, p, (size_t)(q - p)); o += (uint32_t)(q - p); memcpy(d + o, n, nl); o += nl; memcpy(d + o, q + vl, (size_t)(e - q - vl)); o += (uint32_t)(e - q - vl); hay = 1; } else { memcpy(d + o, p, (size_t)(e - p)); o += (uint32_t)(e - p); } p = e; }
    d[o] = 0; if (hay) fi_pon(ruta, d, o, 0); else kfree(d);
}
static void renombra(int tipo, const char *v, const char *nom)
{
    char n[40], r[96], r2[96]; if (!limpio(nom, n, sizeof n)) { avisa_("Ese nombre no vale: pon letras y cifras.", "", 1); return; }
    if (igual(n, v)) return;
    if (hay_nombre(tipo, n)) { avisa_("Ya hay algo que se llama as\303\255: ", n, 1); return; }
    if (tipo == N_DIB || tipo == N_COD) {
        const char *e = tipo == N_DIB ? ".png" : ".ns", *c = tipo == N_DIB ? "graficos/" : "codigo/"; cpy(r, c, sizeof r); cat(r, v, sizeof r); cpy(r2, c, sizeof r2); cat(r2, n, sizeof r2); cat(r2, e, sizeof r2); struct fich *f = fi(r); if (!f || igual(r, "codigo/principal.ns")) { avisa_("Ese archivo tiene que llamarse as\303\255.", "", 1); return; }
        texto_pon(r2, (const char *)f->d, f->n, 0); fi_pon(r, 0, 0, 0); char q[96]; if (tipo == N_DIB) { for (int i = 0; i < g_lpe.k; i++) { ruta_de(q, sizeof q, "personajes", g_lpe.n[i]); cambia_palabra(q, "imagen", r, r2); } for (int i = 0; i < g_lni.k; i++) { ruta_de(q, sizeof q, "niveles", g_lni.n[i]); cambia_palabra(q, "casillas", r, r2); cambia_palabra(q, "fondo", r, r2); cambia_palabra(q, "suelo", r, r2); /* SOMA_1432_NEOGEO_SUELO */ } }
        vuelca(1); lee_carpetas(); (void)elige_ruta(r2, g_pest, 0); return;
    }
    struct lista *L = lista_de(tipo); int i = en_lista(L, v); if (i < 0) return;
    ruta_de(r, sizeof r, dir_de(tipo), v); ruta_de(r2, sizeof r2, dir_de(tipo), n); struct fich *f = fi(r); if (f) texto_pon(r2, (const char *)f->d, f->n, 0); fi_pon(r, 0, 0, 0); cpy(L->n[i], n, 32); escribe_lista(clave_de(tipo), L); char q[96];
    if (tipo == N_PERS) { for (int k = 0; k < g_lni.k; k++) { ruta_de(q, sizeof q, "niveles", g_lni.n[k]); cambia_palabra(q, "objeto ", v, n); } }
    con_refs(tipo, v, n);
    arbol(); (void)elige_ruta(r2, g_pest, 0);
}
static void mueve_nodo(int d)                                             /* el orden de los niveles es el del juego */
{
    if (g_sel.tipo != N_NIVEL && g_sel.tipo != N_PERS && g_sel.tipo != N_CANCION && g_sel.tipo != N_ESCENA) return;
    struct lista *L = lista_de(g_sel.tipo); int i = g_sel.i, j = i + d; if (j < 0 || j >= L->k) return;
    char t[32]; cpy(t, L->n[i], 32); cpy(L->n[i], L->n[j], 32); cpy(L->n[j], t, 32); escribe_lista(clave_de(g_sel.tipo), L); arbol(); char r[96]; cpy(r, g_sel.ruta, sizeof r); (void)elige_ruta(r, g_pest, 0);
}
