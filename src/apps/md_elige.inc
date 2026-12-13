/* SOMA_732_CARATULA_MANUAL: elegir la caratula de un juego con una imagen tuya (incluido en md_app.c).
 * En la ficha, "Elegir imagen" (o "Cambiar caratula") abre esta vista: los sitios habituales a la izquierda (Descargas, Imagenes,
 * Mi unidad, la carpeta de ROM, los USB), las carpetas y las imagenes (PNG, JPEG, WebP, GIF) en medio y la vista previa a la derecha
 * (decodificada en imgdec, ring 3). "Usar esta" la copia a <roms>/caratulas/mias/<consola>/<nombre del juego>.<ext>: desde ese
 * momento es la de ese juego (gana a las descargadas y a las de las carpetas) y sigue siendolo al volver a buscar. "Quitar la mia"
 * la borra y vuelve la de antes. La imagen original no se toca. */
#define PK_MAX 4000                                                      /* SOMA_740: antes 400 */
#define PK_TAM_MAX (8u << 20)                                            /* = JTC_ARCHIVO_MAX */
struct pk_e { char nom[96]; uint8_t dir; uint32_t tam; };
static struct {
    char dir[220]; int n; struct pk_e e[PK_MAX]; int sel, scroll, mas;
    uint32_t *prev; int pw, ph, prev_de;                                 /* la vista previa: de la entrada prev_de */
    int it, cat, lib, consola; char titulo[96]; int modo_ant;
    int rom;                                                             /* SOMA_738_ROM_DISCO: se elige la ROM del juego, no su caratula */
} g_pk;

static int pk_menor(const struct pk_e *a, const struct pk_e *b)
{
    if (a->dir != b->dir) return a->dir > b->dir;
    for (int i = 0; ; i++) { char x = baja(a->nom[i]), y = baja(b->nom[i]); if (x != y) return (uint8_t)x < (uint8_t)y; if (!x) return 0; }
}
static void pk_pon(const char *nom, int dir, uint64_t tam)
{
    if (nom[0] == '.' || g_pk.n >= PK_MAX || sl(nom) >= sizeof g_pk.e[0].nom) { if (g_pk.n >= PK_MAX) g_pk.mas = 1; return; }
    if (!dir && g_pk.rom && (!emu_es_rom(nom) || !tam)) return;          /* SOMA_738: las ROM (y los .zip) */
    if (!dir && !g_pk.rom && (!jtc_es_imagen(nom) || tam > PK_TAM_MAX || !tam)) return;
    struct pk_e *e = &g_pk.e[g_pk.n++]; cpy(e->nom, nom, sizeof e->nom); e->dir = (uint8_t)(dir != 0); e->tam = (uint32_t)tam;
}
static void pk_lista(const char *dir)
{
    cpy(g_pk.dir, dir, sizeof g_pk.dir);
    g_pk.n = 0; g_pk.sel = -1; g_pk.scroll = 0; g_pk.mas = 0;
    if (g_pk.prev) { kfree(g_pk.prev); g_pk.prev = 0; } g_pk.prev_de = -1;
#ifndef WEB_HOST_TEST
    if (medios_es_raiz(dir)) {                                           /* /usb: cada medio */
        for (int i = 0; i < medios_n(); i++) { struct medio_info mi; if (medios_info(i, &mi) || mi.tipo == MEDIO_OTRO) continue;
            const char *b = mi.ruta; for (const char *q = mi.ruta; *q; q++) if (*q == '/') b = q + 1; pk_pon(b, 1, 0); }
    } else if (medios_fat_es(dir)) {
        int tot = 0; (void)medios_fat_listar(dir, 0, 0, &tot);          /* SOMA_740: cuantas hay, y se leen todas */
        int cap = tot + 16 < LIB_DIR_MAX ? tot + 16 : LIB_DIR_MAX;
        struct fat_dirent *d = (struct fat_dirent *)kmalloc((size_t)cap * sizeof *d);
        if (d) { int n = medios_fat_listar(dir, d, cap, &tot); for (int i = 0; i < n; i++) pk_pon(d[i].name, d[i].is_dir, d[i].size); kfree(d); if (tot > n) g_pk.mas = 1; }
    } else if (unid_ruta(dir, 0) >= 0) {
#endif
        int tot = 0; (void)unid_listar(dir, 0, 0, &tot);                /* SOMA_740: cuantas hay, y se leen todas */
        int cap = tot + 16 < LIB_DIR_MAX ? tot + 16 : LIB_DIR_MAX;
        struct exfat_dirent *d = (struct exfat_dirent *)kmalloc((size_t)cap * sizeof *d);
        if (d) { int n = unid_listar(dir, d, cap, &tot); for (int i = 0; i < n; i++) pk_pon(d[i].name, d[i].is_dir, d[i].size); kfree(d); if (tot > n) g_pk.mas = 1; }
#ifndef WEB_HOST_TEST
    } else { int e = 0; struct bigfs *fs = bigfs_sys(&e); uint32_t ino;
        if (fs && bigfs_lookup(fs, dir, &ino) == (int)BIGFS_T_DIR) { uint32_t cur = 0; struct bigfs_stat st;
            while (bigfs_readdir(fs, ino, &cur, &st) > 0) pk_pon(st.name, st.type == BIGFS_T_DIR, st.size); } }
#endif
    for (int a = 1; a < g_pk.n; a++) { struct pk_e t = g_pk.e[a]; int b = a; while (b > 0 && pk_menor(&t, &g_pk.e[b - 1])) { g_pk.e[b] = g_pk.e[b - 1]; b--; } g_pk.e[b] = t; }
}
static void pk_ruta(int i, char *o, uint32_t cap) { cpy(o, g_pk.dir, cap); if (sl(o) > 1) cat(o, "/", (int)cap); cat(o, g_pk.e[i].nom, (int)cap); }
/* la carpeta y el nombre de la mia: el nombre del juego (el de su ROM, si es tuyo; el del catalogo, si no) */
static int pk_destino(const char *ext, char *o, uint32_t cap)
{
    const struct jt_ficha_consola *f = g_pk.consola >= 0 && g_pk.consola < JT_N ? jt_consola(g_pk.consola) : 0;
    char b[160];
    if (g_pk.lib >= 0 && g_pk.lib < g_nlib) md_base(g_lib[g_pk.lib].ruta, b, sizeof b);
    else if (g_pk.cat >= 0) jtc_nombre_libretro(jt_juego(g_pk.cat)->titulo, b, sizeof b);
    else return -1;
    for (uint32_t i = 0; b[i]; i++) if (b[i] == '/' || b[i] == '\\' || b[i] == ':') b[i] = '_';
    char d[200]; cpy(d, roms_dir(), sizeof d); crea_carpeta(d);
    cat(d, "/caratulas", sizeof d); crea_carpeta(d); cat(d, "/mias", sizeof d); crea_carpeta(d);
    if (f) { cat(d, "/", sizeof d); cat(d, f->clave, sizeof d); crea_carpeta(d); }
    cpy(o, d, cap); cat(o, "/", (int)cap); cat(o, b, (int)cap); cat(o, ext, (int)cap);
    return sl(o) + 1 < cap && sl(o) < 200 ? 0 : -1;
}
/* las mias de este juego que hay ya (con cualquier extension), fuera */
static int pk_quita_mias(void)
{
    static const char *const X[] = { ".png", ".jpg", ".jpeg", ".webp", ".gif" };
    int n = 0;
    for (unsigned i = 0; i < sizeof X / sizeof X[0]; i++) { char r[220]; if (pk_destino(X[i], r, sizeof r) == 0 && tam_archivo(r) >= 0 && vfs_delete(r) == 0) n++; }
    return n;
}
static void pk_abre(int it)
{
    if (it < 0 || it >= g_nit) return;
    const struct jt_item *t = &g_it[it];
    g_pk.it = it; g_pk.cat = t->cat; g_pk.lib = t->lib; g_pk.consola = t->consola;
    char tmp[96]; cpy(g_pk.titulo, it_titulo(t, tmp, sizeof tmp), sizeof g_pk.titulo);
    g_pk.modo_ant = g_modo; g_modo = MO_ELIGE; g_pk.rom = 0;
    pk_lista(g_pk.dir[0] ? g_pk.dir : "/usuario/Descargas");             /* donde se quedo la ultima vez */
    if (!g_pk.n && !iguales(g_pk.dir, "/usuario")) pk_lista("/usuario");
}
static void pk_cierra(void) { if (g_pk.prev) { kfree(g_pk.prev); g_pk.prev = 0; } g_pk.prev_de = -1; g_modo = g_pk.modo_ant == MO_ELIGE ? MO_FICHA : g_pk.modo_ant; }
/* SOMA_738_ROM_DISCO: buscar en el disco la ROM de un juego del catalogo (la que tengas en una carpeta, un pendrive...) */
static void pk_abre_rom(int it)
{
    pk_abre(it);
    if (g_modo != MO_ELIGE) return;
    g_pk.rom = 1;
    { static char dir_rom[220]; if (!dir_rom[0]) cpy(dir_rom, roms_dir(), sizeof dir_rom); pk_lista(dir_rom); }
    if (!g_pk.n) pk_lista("/usuario/Descargas");
}

static void pk_usa_rom(void)
{
    int i = g_pk.sel;
    if (i < 0 || i >= g_pk.n || g_pk.e[i].dir) { avisa_t("Elige la ROM de la lista.", 1); return; }
    char de[300]; pk_ruta(i, de, sizeof de);
    char err[160];
    if (lib_lista_vincula(de, g_pk.cat, g_pk.consola, err, sizeof err)) { avisa_t(err, 1); return; }
    int it = g_pk.it;
    pk_cierra();
    g_it_hecho = 0; items_rehace();
    if (it >= 0) for (int k = 0; k < g_nit; k++) if (g_it[k].cat == g_pk.cat && g_it[k].lib >= 0) { g_sel = k; break; }
    char m[300]; m[0] = 0; cat(m, "ROM a\303\261adida a tus juegos: ", sizeof m); cat(m, de, sizeof m); avisa(m);
}
static void pk_usa(void)
{
    if (g_pk.rom) { pk_usa_rom(); return; }
    int i = g_pk.sel;
    if (i < 0 || i >= g_pk.n || g_pk.e[i].dir) { avisa_t("Elige una imagen de la lista.", 1); return; }
    char de[300]; pk_ruta(i, de, sizeof de);
    const char *x = g_pk.e[i].nom; for (const char *q = g_pk.e[i].nom; *q; q++) if (*q == '.') x = q;
    char ext[8]; uint32_t k = 0; for (; x[k] && k + 1 < sizeof ext; k++) ext[k] = baja(x[k]); ext[k] = 0;
    uint32_t n = 0; char *d = vfs_read_alloc(de, &n);
    if (!d) { avisa_t("No se puede leer esa imagen.", 1); return; }
    uint32_t *px = 0; int w = 0, h = 0;                                  /* que sea una imagen de verdad (imgdec, ring 3) */
    if (n > PK_TAM_MAX || jc_dec((const uint8_t *)d, n, 64, 64, &px, &w, &h) || !px || w < 8 || h < 8) {
        if (px) kfree(px);
        kfree(d); avisa_t("Esa imagen no se puede usar (no se entiende o es muy grande).", 1); return; }
    kfree(px);
    (void)pk_quita_mias();
    char a[220];
    if (pk_destino(ext, a, sizeof a) || vfs_write(a, d, n) < 0) { kfree(d); avisa_t("No se pudo guardar la car\303\241tula en la carpeta de ROM.", 1); return; }
    kfree(d);
    jtc_olvida(a);                                                       /* SOMA_760: si ya habia una con ese nombre, no vuelve la vieja */
    (void)jtc_anade(a, 1);                                               /* ya es la de este juego */
    lib_reindexa_caratulas(); lib_lista_guarda();                       /* SOMA_737_LISTA_ROMS: sin la de antes, y apuntada */
    for (int j = 0; j < g_nlib; j++) g_lib[j].cov_ver = 0;
    if (g_pk.it >= 0 && g_pk.it < g_nit) {                               /* la ficha abierta, ya con ella */
        struct jt_item *t = &g_it[g_pk.it];
        t->cov = (int16_t)jtc_busca(t->consola, t->cat, t->lib >= 0 && t->lib < g_nlib ? g_lib[t->lib].ruta : 0);
    }
    pk_cierra();
    char m[300]; m[0] = 0; cat(m, "Car\303\241tula puesta: ", sizeof m); cat(m, a, sizeof m); avisa(m);
}
static void pk_quita(void)
{
    int n = pk_quita_mias();
    pk_cierra();
    if (!n) { avisa("Este juego no tiene una car\303\241tula elegida por ti."); return; }
    if (g_pk.it >= 0 && g_pk.it < g_nit) g_it[g_pk.it].cov = -1;         /* hasta que se vuelva a buscar: la hecha aqui */
    lib_reindexa_caratulas(); lib_lista_guarda();                       /* SOMA_737: el indice sin ella (vuelve la de antes), sin buscar */
    avisa("Car\303\241tula quitada: vuelve la de antes.");
}
static int pk_tiene_mia(void)
{
    static const char *const X[] = { ".png", ".jpg", ".jpeg", ".webp", ".gif" };
    for (unsigned i = 0; i < sizeof X / sizeof X[0]; i++) { char r[220]; if (pk_destino(X[i], r, sizeof r) == 0 && tam_archivo(r) >= 0) return 1; }
    return 0;
}
static void pk_accion(int a)
{
    if (a == A_PK_CANCELA) { pk_cierra(); return; }
    if (a == A_PK_USA) { pk_usa(); return; }
    if (a == A_PK_QUITA) { pk_quita(); return; }
    if (a == A_PK_ARRIBA) {
        char d[220]; cpy(d, g_pk.dir, sizeof d); int k = (int)sl(d); while (k > 0 && d[k - 1] != '/') k--;
        if (k > 1) { d[k - 1] = 0; pk_lista(d); } return;
    }
    if (a >= A_PK_LUGAR0 && a < A_PK_LUGAR0 + 6) {
        static const char *const L[] = { "/usuario/Descargas", "/usuario/Im\303\241genes", "/usuario", 0, "/usb", "/tmp" };
        pk_lista(L[a - A_PK_LUGAR0] ? L[a - A_PK_LUGAR0] : roms_dir()); return;
    }
    if (a >= A_PK_ITEM0 && a < A_PK_ITEM0 + PK_MAX) {
        int i = a - A_PK_ITEM0; if (i >= g_pk.n) return;
        if (g_pk.e[i].dir) { char d[300]; pk_ruta(i, d, sizeof d); if (sl(d) < sizeof g_pk.dir) pk_lista(d); return; }
        if (g_pk.sel == i) { pk_usa(); return; }                        /* dos veces: usarla */
        g_pk.sel = i;
    }
}
/* la vista previa de la elegida (una sola, en imgdec) */
static void pk_previa(void)
{
    if (g_pk.sel == g_pk.prev_de) return;
    if (g_pk.prev) { kfree(g_pk.prev); g_pk.prev = 0; }
    g_pk.prev_de = g_pk.sel;
    if (g_pk.sel < 0 || g_pk.sel >= g_pk.n || g_pk.e[g_pk.sel].dir || g_pk.rom) return;
    char r[300]; pk_ruta(g_pk.sel, r, sizeof r);
    uint32_t n = 0; char *d = vfs_read_alloc(r, &n); if (!d) return;
    uint32_t *px = 0; int w = 0, h = 0;
    if (!jc_dec((const uint8_t *)d, n, 360, 480, &px, &w, &h) && px) { g_pk.prev = px; g_pk.pw = w; g_pk.ph = h; }
    kfree(d);
}
static void pinta_elige(int x, int y, int w, int h)
{
    rect(x, y, w, h, K_WIN);
    int cx = x + 30, yy = y + 18;
    ibtn(cx, yy, 0, I_ATRAS, "Volver", "Volver a la ficha (Esc)", 0, A_PK_CANCELA, 0);
    { char t[200]; t[0] = 0; cat(t, g_pk.rom ? "Busca la ROM de " : "Elige la car\303\241tula de ", sizeof t); cat(t, g_pk.titulo, sizeof t); txc(cx + 120, yy, w - 180, 30, t, 18, K_TXT, WF_BOLD); }
    yy += 50;
    /* los sitios */
    int lw = 190;
    static const char *const LN[] = { "Descargas", "Im\303\241genes", "Mi unidad", "Carpeta de ROM", "USB", "Temporal" };
    static const int LI[] = { I_BAJA, I_IMAGEN, I_CARPETA, I_CHIP, I_ABRIR, I_CARPETA };
    for (int i = 0; i < 6; i++) ibtn(cx, yy + i * 40, lw, LI[i], LN[i], 0, 0, A_PK_LUGAR0 + i, 0);
    /* la carpeta */
    int mx = cx + lw + 20, pw = w > 1000 ? 300 : 220, mw = x + w - 30 - pw - 20 - mx, mh = h - (yy - y) - 70;
    ibtn(mx, yy, 36, I_ATRAS, 0, "Carpeta de arriba", 0, A_PK_ARRIBA, 0);
    txc(mx + 46, yy, mw - 46, 30, g_pk.dir, 13, K_ACC2, 0);
    int ly = yy + 40, fila = 34, cab = mh - 40 > fila ? (mh - 40) / fila : 1;
    fb_fill_rrect_aa(mx, ly, mw, cab * fila + 8, 10, 0xFF0F1622u);
    if (!g_pk.n) txcen(mx, ly + 20, mw, 24, g_pk.rom ? "Aqu\303\255 no hay carpetas ni ROM." : "Aqu\303\255 no hay carpetas ni im\303\241genes (PNG, JPEG, WebP o GIF).", 13, K_DIM, 0);
    if (g_pk.scroll > g_pk.n - cab) g_pk.scroll = g_pk.n - cab;
    if (g_pk.scroll < 0) g_pk.scroll = 0;
    if (g_pk.sel >= 0 && g_pk.sel < g_pk.scroll) g_pk.scroll = g_pk.sel;
    if (g_pk.sel >= g_pk.scroll + cab) g_pk.scroll = g_pk.sel - cab + 1;
    for (int k = 0; k < cab && g_pk.scroll + k < g_pk.n; k++) {
        int i = g_pk.scroll + k; const struct pk_e *e = &g_pk.e[i];
        int fy = ly + 4 + k * fila;
        if (i == g_pk.sel) fb_fill_rrect_aa(mx + 4, fy, mw - 8, fila - 2, 6, 0xFF1A3558u);
        icono(e->dir ? I_CARPETA : g_pk.rom ? I_CHIP : I_IMAGEN, mx + 14, fy + 8, 16, e->dir ? 0x00FBBF24u : K_ACC2);
        txc(mx + 40, fy, mw - 150, fila - 2, e->nom, 13, K_TXT, i == g_pk.sel ? WF_BOLD : 0);
        if (!e->dir) { char t[24]; t[0] = 0; num(t, sizeof t, e->tam >= 1024 ? e->tam / 1024 : e->tam); cat(t, e->tam >= 1024 ? " KB" : " B", sizeof t); txc(mx + mw - 100, fy, 90, fila - 2, t, 11, K_DIM, 0); }
        hit(mx + 4, fy, mw - 8, fila - 2, H_BOTON, A_PK_ITEM0 + i);
    }
    if (g_pk.mas) txc(mx, ly + cab * fila + 12, mw, 20, "Hay m\303\241s de los que caben: entra en una carpeta m\303\241s concreta.", 11, K_DIM, 0);
    /* la vista previa y los botones */
    int px = x + w - 30 - pw, ph = pw * 4 / 3;
    pk_previa();
    fb_fill_rrect_aa(px, yy, pw, ph, 10, 0xFF0F1622u);
    if (g_pk.prev && g_pk.pw > 0 && g_pk.ph > 0) {
        int dw = pw - 16, dh = g_pk.ph * dw / g_pk.pw; if (dh > ph - 16) { dh = ph - 16; dw = g_pk.pw * dh / g_pk.ph; }
        fb_blit_scale(px + (pw - dw) / 2, yy + (ph - dh) / 2, dw, dh, g_pk.prev, g_pk.pw, g_pk.ph, g_pk.pw);
    } else if (g_pk.rom) {                                               /* SOMA_738: de la ROM, de que consola parece */
        const char *t = "Elige la ROM (o el .zip) de este juego. Queda en tus juegos, donde est\303\241: no se copia.";
        if (g_pk.sel >= 0 && g_pk.sel < g_pk.n && !g_pk.e[g_pk.sel].dir) {
            const struct emu_sis *s = emu_por_ext(g_pk.e[g_pk.sel].nom);
            t = acaba(g_pk.e[g_pk.sel].nom, ".zip") ? "Un .zip: se juega la ROM que lleva dentro." : s ? s->nombre : "Se mira al usarla.";
        }
        struct recorte rc_ = clip_mete(px + 10, yy + 10, pw - 20, ph - 20); parrafo(px + 14, yy + ph / 2 - 30, pw - 28, t, 12, K_DIM, 4); clip_saca(rc_);
    } else txcen(px, yy + ph / 2 - 12, pw, 24, g_pk.sel >= 0 ? "No se puede ver" : "Elige una imagen", 12, K_DIM, 0);
    int by = yy + ph + 14;
    ibtn(px, by, pw, g_pk.rom ? I_PLAY : I_FOTO, g_pk.rom ? "Es esta" : "Usar esta", g_pk.rom ? "A\303\261adirla a tus juegos como la ROM de este juego" : "Ponerla como car\303\241tula (se copia a la carpeta de ROM)", 0, A_PK_USA, g_pk.sel >= 0 && !g_pk.e[g_pk.sel].dir ? 0x0086EFACu : K_DIM);
    if (!g_pk.rom && pk_tiene_mia()) ibtn(px, by + 44, pw, I_CERRAR, "Quitar la m\303\255a", "Volver a la car\303\241tula de antes", 0, A_PK_QUITA, 0);
}
static int pk_tecla(int c)
{
    if (c == 27) { pk_cierra(); return 1; }
    if (c == 13) { if (g_pk.sel >= 0 && g_pk.sel < g_pk.n) pk_accion(A_PK_ITEM0 + g_pk.sel); return 1; }
    if (c == 8) { pk_accion(A_PK_ARRIBA); return 1; }
    if (c == 14 || c == 16) { int s = g_pk.sel + (c == 14 ? 1 : -1); if (s < 0) s = 0; if (s >= g_pk.n) s = g_pk.n - 1; g_pk.sel = s; return 1; }
    return 0;
}
