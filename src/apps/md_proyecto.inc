/* SOMA_1408_NEOGEO_PROYECTO: crear juegos de Neo Geo, desde la Terminal (incluido en md_app.c, tras md_deco.inc). El trabajo lo hace el mismo
 * proceso aislado que el Deconstructor (neo_proy.c), asi que va uno cada vez.
 *   megadrive neogeo nuevo <nombre> [plataformas|naves|lucha|puzle|aventura|vacio|ensamblador|calibra]   la carpeta /usuario/neogeo/<nombre> (los espacios, guiones), con un juego que ya funciona
 *   megadrive neogeo juega [nombre]      lo monta y lo abre (sin nombre, el ultimo)
 *   megadrive neogeo monta [nombre]      solo lo monta;  exporta: y ademas, un archivo por chip
 *   megadrive neogeo estudio [nombre]    lo abre en la ventana del estudio (SOMA_1411: neo_est.c)
 *   megadrive neogeo depura [orden]      SOMA_1429_NEOGEO_ORDENES: el depurador del estudio, desde aqui (juega, para archivo:linea, paso, sigue, vigila, lee)
 *   megadrive neogeo informe [nombre]    lo que ocupa;  proyectos: los que hay */
#define PY_BASE "/usuario/neogeo"
static char g_py_ultimo[96];
static const char *py_base(void)                                         /* sin la unidad del usuario (un SOMA sin disco), en /tmp */
{
    static const char L[] = "Aqu\303\255 est\303\241n tus juegos de Neo Geo, una carpeta por juego. Cada una tiene su LEEME.txt.\n";
    (void)vfs_unid_mkdir("/usuario"); (void)vfs_unid_mkdir(PY_BASE);
    if (vfs_size(PY_BASE "/LEEME.txt") > 0 || vfs_write(PY_BASE "/LEEME.txt", L, sizeof L - 1) >= 0) return PY_BASE;
    (void)vfs_unid_mkdir("/tmp/neogeo"); return "/tmp/neogeo";
}
/* SOMA_1410_NEOGEO_MOTOR: sin la unidad del usuario, los archivos van a la memoria de SOMA, que tiene FS_MAX_FILES sitios para todo. 1 si no cabe */
static int py_no_cabe(const char *base, const char *pl)
{
    if (base[1] != 't') return 0;
    uint32_t f = 0, by = 0, d = 0; vfs_get_stats(&f, &by, &d);
    return f + (iguales(pl, "vacio") || iguales(pl, "ensamblador") ? 40u : 110u) > (uint32_t)FS_MAX_FILES;
}
static void py_resultado(char *out, uint32_t max, uint32_t *pp)
{
    char m[700]; m[0] = 0;
    if (g_dc.estado == 1) { cat(m, "Trabajando en ", sizeof m); cat(m, g_dc.titulo, sizeof m); cat(m, " (", sizeof m); num(m, sizeof m, g_dc.pct); cat(m, " %). M\303\255ralo con: megadrive neogeo proyecto\n", sizeof m); }
    else if (g_dc.r) { cat(m, g_dc.err[0] ? g_dc.err : "No se pudo.", sizeof m); cat(m, "\n", sizeof m); }
    else if (g_dc.op == 3) {
        cat(m, "Hecho: ", sizeof m); cat(m, g_dc.carpeta, sizeof m); cat(m, "\nYa funciona. Para verlo: megadrive neogeo juega ", sizeof m); cat(m, g_py_ultimo, sizeof m);
        cat(m, "\nLos personajes est\303\241n en personajes, los niveles en niveles y los dibujos en graficos; ", sizeof m); cat(m, iguales(g_dc.plantilla, "ensamblador") ? "LEEME.txt" : "motor/LEEME.txt", sizeof m); cat(m, " lo explica.\n", sizeof m);
    } else if (g_dc.op == 6) {                                              /* SOMA_1417_NEOGEO_PRUEBAS */
        num(m, sizeof m, (int)g_dc.cambios); cat(m, " de ", sizeof m); num(m, sizeof m, (int)g_dc.cuenta[2]); cat(m, " niveles se pueden pasar. Lo dem\303\241s, en ", sizeof m); cat(m, g_dc.carpeta, sizeof m); cat(m, "/salida/pruebas.txt\n", sizeof m);
    } else {
        cat(m, "Montado: ", sizeof m); cat(m, g_dc.carpeta, sizeof m); cat(m, "/" NEO_PROY_NEO " (", sizeof m); num(m, sizeof m, (int)((g_dc.cuenta[13] + 1023) >> 10)); cat(m, " KB, ", sizeof m);
        num(m, sizeof m, (int)g_dc.cuenta[1]); cat(m, " instrucciones)", sizeof m);
        if (g_dc.op == 5) cat(m, ", y los chips en salida/chips", sizeof m);
        if (g_dc.cambios) { cat(m, ". Hay ", sizeof m); num(m, sizeof m, (int)g_dc.cambios); cat(m, g_dc.cambios == 1 ? " aviso" : " avisos", sizeof m); cat(m, " en salida/informe.txt", sizeof m); }
        cat(m, g_dc.jugar ? ". A jugar.\n" : ".\n", sizeof m);
    }
    put(out, max, pp, m);
}
static int py_ordenes(const char *args, char *out, uint32_t max, uint32_t *pp)
{
    const char *r = 0; int op = 0, jugar = 0;
    if ((r = palabra(args, "nuevo"))) op = 3; else if ((r = palabra(args, "monta"))) op = 4; else if ((r = palabra(args, "juega"))) { op = 4; jugar = 1; } else if ((r = palabra(args, "exporta"))) op = 5; else if ((r = palabra(args, "prueba"))) op = 6;   /* SOMA_1417 */
    else if ((r = palabra(args, "informe"))) op = 9;
    else if ((r = palabra(args, "estudio"))) {                             /* SOMA_1411_NEOGEO_ESTUDIO */
        char n[96], d[240]; dc_nombre_de(r, n, sizeof n); for (char *c = n; *c; c++) if (*c == ' ') *c = '-';
        cpy(d, py_base(), sizeof d); cat(d, "/", sizeof d); cat(d, n, sizeof d); cat(d, "/proyecto.txt", sizeof d);
        if (n[0] && vfs_size(d) < 0) {                                       /* SOMA_1434_NEOGEO_DESMONTADO: o uno de los del Deconstructor, con sus espacios */
            char m[96] = "*"; dc_nombre_de(r, m + 1, sizeof m - 1); cpy(d, dc_base(), sizeof d); cat(d, "/", sizeof d); cat(d, m + 1, sizeof d); cat(d, "/codigo/p_00.asm", sizeof d);
            if (vfs_size(d) > 0) { abre_estudio(m); put(out, max, pp, "Abierto en el estudio: es un juego desmontado.\n"); return 1; } put(out, max, pp, "No hay ning\303\272n proyecto que se llame "); put(out, max, pp, n); put(out, max, pp, ". megadrive neogeo proyectos: los que hay.\n"); return 1; }
        if (n[0]) cpy(g_py_ultimo, n, sizeof g_py_ultimo);
        abre_estudio(n); put(out, max, pp, n[0] ? "Abierto en el estudio.\n" : "El estudio de juegos de Neo Geo est\303\241 abierto.\n"); return 1;
    }
    else if ((r = palabra(args, "depura"))) {                              /* SOMA_1429_NEOGEO_ORDENES */
        if (iguales(r, "ayuda")) { put(out, max, pp, "megadrive neogeo depura: donde esta parado el juego del estudio, y sus registros.\n  juega\n  para <archivo>:<l\303\255nea>   pararse ah\303\255; otra vez, dejar de hacerlo\n  paso [entra|sale|instruccion]   la l\303\255nea siguiente\n  sigue   hasta la pr\303\263xima parada\n  vigila [variable]   pararse cuando cambie; sin nombre, dejar de hacerlo\n  lee <variable>\n"); return 1; }
        const char *s = est_depura(r);
        put(out, max, pp, s ? s : "El estudio no contesta: tiene que estar abierto y a la vista (megadrive neogeo estudio <nombre>).\n"); return 1;
    }
    else if (palabra(args, "proyectos")) {
        const char *b = py_base(); int tot = 0, k = 0;
        if (b[1] == 't') { if (g_py_ultimo[0]) { put(out, max, pp, "  "); put(out, max, pp, g_py_ultimo); put(out, max, pp, "\n"); } put(out, max, pp, "Sin la unidad del usuario, los proyectos van a /tmp/neogeo y se pierden al apagar.\n"); return 1; }
        (void)unid_listar(b, 0, 0, &tot); if (tot > 512) tot = 512;
        struct exfat_dirent *d = (struct exfat_dirent *)kmalloc((uint32_t)(tot + 1) * sizeof *d); if (!d) return 1;
        int n = tot > 0 ? unid_listar(b, d, tot, &tot) : 0;
        for (int i = 0; i < n; i++) if (d[i].is_dir) { put(out, max, pp, "  "); put(out, max, pp, d[i].name); put(out, max, pp, "\n"); k++; }
        if (!k) put(out, max, pp, "A\303\272n no hay ninguno. Empieza uno con: megadrive neogeo nuevo <nombre>\n");
        kfree(d); return 1;
    } else if (palabra(args, "proyecto")) {
        if (g_dc.op < 3 || !g_dc.estado) put(out, max, pp, "No hay ning\303\272n proyecto en marcha. megadrive neogeo proyectos: los que hay.\n"); else py_resultado(out, max, pp);
        return 1;
    } else return 0;
    char pide[96], pl[16]; pl[0] = 0; cpy(pide, r, sizeof pide); r = pide;     /* SOMA_1410_NEOGEO_MOTOR: nuevo Mi Juego naves */
    if (op == 3) for (int i = 0; neo_proy_plantilla(i); i++) { const char *t = neo_proy_plantilla(i); uint32_t n = (uint32_t)sl(pide), k = (uint32_t)sl(t); if (n > k + 1 && pide[n - k - 1] == ' ' && iguales(pide + n - k, t)) { cpy(pl, t, sizeof pl); pide[n - k - 1] = 0; break; } }
    char nom[96]; if (*r) dc_nombre_de(r, nom, sizeof nom); else cpy(nom, op == 3 ? "" : g_py_ultimo, sizeof nom);
    if (!nom[0]) { put(out, max, pp, op == 3 ? "Dale un nombre, y si quieres una plantilla (plataformas, naves, lucha, puzle, aventura, vacio o ensamblador): megadrive neogeo nuevo <nombre> [plantilla]\n" : "\302\277Cu\303\241l? megadrive neogeo proyectos: los que hay.\n"); return 1; }
    char car[200]; cpy(car, py_base(), sizeof car); cat(car, "/", sizeof car);
    char dir[96]; cpy(dir, nom, sizeof dir); for (char *c = dir; *c; c++) if (*c == ' ') *c = '-';   /* sin espacios: en la Terminal se parten las rutas */
    cat(car, dir, sizeof car);
    char pt[240]; cpy(pt, car, sizeof pt); cat(pt, "/proyecto.txt", sizeof pt);
    if (op != 3 && vfs_size(pt) < 0) { put(out, max, pp, "No hay ning\303\272n proyecto que se llame "); put(out, max, pp, nom); put(out, max, pp, ". megadrive neogeo proyectos: los que hay.\n"); return 1; }
    if (op == 3 && py_no_cabe(car, pl)) { put(out, max, pp, "Sin tu unidad de SOMA no hay sitio para los archivos de esta plantilla. Arranca con el pendrive o el disco en el que se pueda guardar, o empieza con la vacia: megadrive neogeo nuevo <nombre> vacio\n"); return 1; }
    cpy(g_py_ultimo, dir, sizeof g_py_ultimo);
    if (op == 9) {
        cpy(pt, car, sizeof pt); cat(pt, "/salida/informe.txt", sizeof pt); uint32_t n = 0; char *t = vfs_read_alloc(pt, &n);
        if (!t) { put(out, max, pp, "Todav\303\255a no se ha montado: megadrive neogeo monta "); put(out, max, pp, nom); put(out, max, pp, "\n"); return 1; }
        char *z = (char *)kmalloc(n + 1); if (z) { memcpy(z, t, n); z[n] = 0; put(out, max, pp, z); kfree(z); }
        kfree(t); return 1;
    }
    if (g_dc.estado == 1) { put(out, max, pp, "Espera a que acabe lo que est\303\241 en marcha (el Deconstructor u otro proyecto).\n"); return 1; }
    if (g_dc.prev) kfree(g_dc.prev);
    memset(&g_dc, 0, sizeof g_dc);
    cpy(g_dc.titulo, nom, sizeof g_dc.titulo); cpy(g_dc.carpeta, car, sizeof g_dc.carpeta); g_dc.consola = JT_NG; g_dc.sis = DECO_NG; g_dc.cat = g_dc.lib = -1; g_dc.jugar = jugar; cpy(g_dc.plantilla, pl, sizeof g_dc.plantilla);
    if (g_modo == MO_DECO) g_modo = MO_BIBLIO;                           /* la vista del Deconstructor ya no tiene de que hablar */
    if (!dc_empieza(op)) { put(out, max, pp, "No se pudo empezar.\n"); return 1; }
#ifndef WEB_HOST_TEST
    for (int i = 0; i < 600 && __atomic_load_n(&g_dc.estado, __ATOMIC_ACQUIRE) == 1; i++) thread_sleep(5);   /* lo normal es que acabe enseguida; si es grande, no se espera mas de 3 s */
#endif
    if (g_dc.estado == 2) {
        g_dc.estado = 3; py_resultado(out, max, pp);
        if (jugar && !g_dc.r) { char ru[320]; dc_completa(ru, sizeof ru, NEO_PROY_NEO); extern void gui_open_megadrive(const char *rom); gui_open_megadrive(ru); }
        ++g_ver;
    } else py_resultado(out, max, pp);
    return 1;
}
