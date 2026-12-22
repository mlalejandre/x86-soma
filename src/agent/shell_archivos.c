/* shell_archivos.c: archivos: ls, cat, write, rm, cp, mv, grep, head, tail, nano, checkpoints y sectores.
 * SOMA_233_SHELL_PARTIDO: NO se compila por separado. Lo incluye src/agent/shell.c en su sitio (una sola unidad de
 * compilacion: usa las funciones auxiliares y la tabla de ordenes de shell.c, y el nucleo compilado sale identico). */
static int cmd_listar(const char *args, char *out_buf, uint32_t max_out);   /* SOMA_646_ORQUESTA: shell_listar.c */
#include "arch_lista.h"
/* SOMA_646_ORQUESTA: un argumento (entre comillas si lleva espacios) de hasta cap-1 bytes: las rutas de Mi unidad no caben en 48 */
static const char *arch_arg(const char *s, char *d, uint32_t cap)
{
    uint32_t n = 0; char q = 0;
    while (*s == ' ') s++;
    if (*s == '"' || *s == '\'') q = *s++;
    while (*s && n + 1 < cap) { if (q ? *s == q : *s == ' ') break; d[n++] = *s++; }
    if (q && *s == q) s++;
    d[n] = 0;
    while (*s == ' ') s++;
    return s;
}
/* SOMA_646_ORQUESTA: "cat acta.txt" sin ruta: si no esta en el sistema, se busca por su nombre en Mi unidad */
static int arch_en_mi_unidad(const char *nombre, char *ruta, uint32_t cap)
{
    for (const char *p = nombre; *p; p++) if (*p == '/') return -1;
    struct al_trabajo w; if (arch_trabajo_pide(&w) != 0) return -1;
    char otros[8];
    int r = al_busca(arch_lee_carpeta, 0, &w, "/usuario", nombre, 1, ruta, cap, otros, sizeof otros);
    arch_trabajo_suelta(&w);
    return r == 0 ? 0 : -1;
}
static const char *shell_next_arg(const char *s, char *out, uint32_t max);   /* shell_utilidades.c */
static int cmd_ls(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    int show_all = 0, por_tam = 0;
    /* SOMA_953_A_SALVO: la ruta puede llevar espacios, entre comillas (o sin ellas: las palabras se unen con uno). Antes se pegaban
     * («Sin guardar» -> «Singuardar») y a los 63 bytes se cortaba: no encontraba nada y no lo decia */
    char filter[512], tok[256]; uint32_t fp = 0; filter[0] = 0;
    while (*args) {
        args = shell_next_arg(args, tok, sizeof tok);
        if (!tok[0]) { if (!*args) break; continue; }
        if (tok[0] == '-') {
            for (const char *o = tok; *o; ++o) { if (*o == 'a' || *o == 'A') show_all = 1; if (*o == 'S') por_tam = 1; }   /* SOMA_687_UNIX2: ls -S, por tamano */
            continue;
        }
        if (fp) soma_str_put(filter, sizeof filter, &fp, " ");
        soma_str_put(filter, sizeof filter, &fp, tok);
    }
    int persona = !agent_dispatch_mode;
    if (persona && filter[0] != '/') {                                   /* sin ruta o relativa: desde la carpeta en la que esta */
        const char *c = shell_cwd_get();
        if (c && c[0] && unid_ruta(c, 0) >= 0) {
            char r[512]; uint32_t q = 0; r[0] = 0; soma_str_put(r, sizeof r, &q, c); if (filter[0]) { soma_str_put(r, sizeof r, &q, "/"); soma_str_put(r, sizeof r, &q, filter); }
            fp = 0; filter[0] = 0; soma_str_put(filter, sizeof filter, &fp, r);
        }
    }

    {   /* SOMA_646_ORQUESTA: "ls /usuario/Documentos/a*" o "ls *.txt": con comodines, la lista filtrada de listar */
        int glob = 0; for (uint32_t i = 0; filter[i]; i++) if (filter[i] == '*' || filter[i] == '?') glob = 1;
        /* SOMA_647_TERMINAL: una carpeta de Mi unidad, pedida por una persona: la tabla de listar (carpetas primero, tamanos, total).
         * Los agentes siguen recibiendo la lista de siempre ("Archivos: a, b, ...") */
        if (glob || por_tam || (persona && filter[0] && unid_ruta(filter, 0) >= 0)) {
            static char fa[560]; uint32_t q = 0; fa[0] = 0;
            const char *c = shell_cwd_get(), *f = filter[0] ? filter : c && c[0] ? c : "/usuario";
            soma_str_put(fa, sizeof fa, &q, "\""); soma_str_put(fa, sizeof fa, &q, f); soma_str_put(fa, sizeof fa, &q, por_tam ? "\" -S" : "\"");
            return cmd_listar(fa, out_buf, max_out);
        }
    }
    vfs_list_ext(show_all, filter[0] ? filter : 0);
    vfs_format_list_ext(show_all, filter[0] ? filter : 0, out_buf, max_out);
    return 1;
}

static int cmd_cat(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    if (*args == '\0') {
        if (pipe_stdin_data != 0) {
            kprint(pipe_stdin_data);
            uint32_t p = 0; soma_str_put(out_buf, max_out, &p, pipe_stdin_data);
            return 1;
        }
        kprint("Uso: cat <archivo1> [archivo2 ...]\n");
        uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "Uso: cat <archivo>");
        return 1;
    }

    uint32_t out_pos = 0;
    if (out_buf && max_out) out_buf[0] = '\0';

    while (*args) {
        while (*args == ' ') args++;
        if (*args == '\0') break;

        char fn[AL_RUTA];                                                  /* SOMA_646_ORQUESTA: antes 64 */
        args = arch_arg(args, fn, sizeof fn);
        if (!fn[0]) break;

        char buf[2048];
        int r = vfs_read(fn, buf, sizeof(buf) - 1);
        if (r < 0) { char alt[AL_RUTA]; if (arch_en_mi_unidad(fn, alt, sizeof alt) == 0) { kprint(alt); kprint(":\n"); r = vfs_read(alt, buf, sizeof(buf) - 1); } }
        if (r >= 0) {
            buf[r] = '\0';
            {   /* SOMA_664_VISTA: para la persona, un .csv como tabla y un .md con formato (no para agentes ni tuberias) */
                extern int shell_en_tuberia;
                uint32_t L = 0; while (fn[L]) L++;
                int csv = L > 4 && (fn[L - 4] == '.' && (fn[L - 3] | 32) == 'c' && (fn[L - 2] | 32) == 's' && (fn[L - 1] | 32) == 'v');
                int md = L > 3 && fn[L - 3] == '.' && (fn[L - 2] | 32) == 'm' && (fn[L - 1] | 32) == 'd';
                if ((csv || md) && !agent_dispatch_mode && !shell_en_tuberia) {
                    static char vista[6144];
                    uint32_t n = csv ? tc_csv_tabla(buf, vista, sizeof vista) : tc_md_terminal(buf, vista, sizeof vista);
                    if (n) { kprint(vista); soma_str_put(out_buf, max_out, &out_pos, vista); continue; }
                }
            }
            kprint(buf);
            if (r > 0 && buf[r - 1] != '\n') kprint("\n");                  /* SOMA_647_TERMINAL: que el indicador no quede pegado */
            soma_str_put(out_buf, max_out, &out_pos, buf);
            if (r > 0 && buf[r - 1] != '\n') soma_str_put(out_buf, max_out, &out_pos, "\n");
        } else {
            kprint("cat: no encontrado '"); kprint(fn); kprint("'\n");
            if (out_pos && out_buf[out_pos - 1] != '\n') soma_str_put(out_buf, max_out, &out_pos, "\n");   /* SOMA_656_TUBERIA: uno por linea */
            soma_str_put(out_buf, max_out, &out_pos, "cat: no encontrado '"); soma_str_put(out_buf, max_out, &out_pos, fn); soma_str_put(out_buf, max_out, &out_pos, "'\n");
        }
    }
    return 1;
}

static int cmd_write(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    char fn[AL_RUTA]; uint32_t fi = 0;
    if (*args == '"' || *args == '\'') { args = arch_arg(args, fn, sizeof fn); fi = 1; }   /* SOMA_671_CONFIRMA: write "mi nota.txt" ... */
    else { while (*args && *args != ' ' && fi < sizeof(fn) - 1) fn[fi++] = *args++;
           fn[fi] = '\0'; }
    while (*args == ' ') args++;

    if (agent_write_denied(fn, "write", out_buf, max_out)) return 1;       /* PARCHE 110: toda la zona protegida, no solo dos archivos */
    if (agent_dispatch_mode && (str_eq(fn, "/etc/init.sh") || str_eq(fn, "/etc/soma_manifest.txt"))) {
        kprint("write: operacion denegada por seguridad (Agente no puede modificar scripts de arranque).\n");
        uint32_t pos = 0; soma_str_put(out_buf, max_out, &pos, "Error: Operacion denegada por politica de seguridad.");
        return 1;
    }

        char q = 0;
    if (*args == '"' || *args == '\'') {
        q = *args++;
    }

    const char *end_q = 0; /*PL7_WRITE_ROBUST*/
    if (q) {
        const char *scan = args;
        while (*scan) {
            if (*scan == '\\' && *(scan + 1) != '\0') {
                scan += 2;
                continue;
            }
            if (*scan == q) end_q = scan;
            scan++;
        }
    }

    char *payload = (char *)kmalloc(FS_DATA_MAX);
    if (!payload) {
        kprint("write: sin memoria para buffer de escritura.\n");
        return 1;
    }

    uint32_t pi = 0;
    while (*args && pi < FS_DATA_MAX - 1) {
        if (q && args == end_q) {
            break;
        }
        if (*args == '\\' && *(args + 1) != '\0') { /*PL6_WRITE_ESCAPES*/
            char nx = *(args + 1);
            if (nx == 'n') { payload[pi++] = '\n'; args += 2; continue; }
            if (nx == 't') { payload[pi++] = '\t'; args += 2; continue; }
            if (nx == '"') { payload[pi++] = '"'; args += 2; continue; }
            if (nx == '\'') { payload[pi++] = '\''; args += 2; continue; }
            if (nx == '\\') { payload[pi++] = '\\'; args += 2; continue; }
        }
        payload[pi++] = *args++;
    }
    payload[pi] = '\0';

    int wres = vfs_write(fn, payload, pi);
    kfree(payload);

    if (wres == -2) {
        kprint("write: error, archivo demasiado grande (max 16383 bytes).\n");
        uint32_t pos = 0; soma_str_put(out_buf, max_out, &pos, "Error: El archivo excede la cuota maxima de 16383 bytes.");
        return 1;
    }
    if (wres < 0) {
        kprint("write: error al escribir '"); kprint(fn); kprint("' (acceso denegado o fallo de disco).\n");
        uint32_t epos = 0;
        soma_str_put(out_buf, max_out, &epos, "Error: no se pudo escribir el archivo (denegado o fallo de I/O).");
        return 1;
    }
    kprint("Escrito en '"); kprint(fn); kprint("' (");
    kprint_dec(pi); kprint(" bytes)\n");
    uint32_t pos = 0; soma_str_put(out_buf, max_out, &pos, "Archivo escrito.");
    return 1;
}

/* SOMA_653_DESHAZ: la ultima operacion con Mi unidad, para deshaz */
static struct dz_op g_dz;
void deshaz_anota(int tipo, const char *a, const char *b) { dz_pon(&g_dz, tipo, a, b); }
static int cmd_deshaz(const char *args, char *out_buf, uint32_t max_out)
{
    (void)args;
    uint32_t pos = 0; static char ord[1200], fr[600], sal[1200];
    if (!dz_orden(&g_dz, ord, sizeof ord, fr, sizeof fr)) {
        soma_str_put(out_buf, max_out, &pos, "No hay nada que deshacer. (deshaz vuelve atr\303\241s lo \303\272ltimo movido, renombrado o mandado a la Papelera en Mi unidad.)");
        kprint(out_buf); kprint("\n"); return 1;
    }
    struct dz_op antes = g_dz;
    g_dz.tipo = DZ_NADA;                               /* mv apunta la vuelta (otro deshaz lo rehace); recuperar no */
    sal[0] = 0;
    (void)dispatch_command_usuario(ord, sal, sizeof sal);
    uint64_t t = 0; int dir = 0;
    int hecho = antes.tipo == DZ_MUEVE ? unid_tam(antes.a, &t, &dir) == 0 : unid_tam(antes.a, &t, &dir) == 0 || (sal[0] == 'R');
    if (!hecho) { g_dz = antes; soma_str_put(out_buf, max_out, &pos, "No he podido deshacerlo: "); soma_str_put(out_buf, max_out, &pos, sal[0] ? sal : ord); }
    else { soma_str_put(out_buf, max_out, &pos, "Deshecho: "); soma_str_put(out_buf, max_out, &pos, fr); soma_str_put(out_buf, max_out, &pos, "."); }
    kprint(out_buf); kprint("\n");
    return 1;
}

/* SOMA_669_UNIX: comodines (rm *.md, mv *.txt Viejos/, cp a*.csv Copias/) y cp -r en Mi unidad */
static int cmd_rm(const char *args, char *out_buf, uint32_t max_out);
static int cmd_mv(const char *args, char *out_buf, uint32_t max_out);
static int cmd_cp(const char *args, char *out_buf, uint32_t max_out);
static int arch_comodines(int (*fn)(const char *, char *, uint32_t), const char *nombre, const char *args, char *out_buf, uint32_t max_out)
{
    char pat[AL_RUTA], resto[AL_RUTA]; const char *r = arch_arg(args, pat, sizeof pat);
    while (*r == ' ') r++;
    uint32_t L = 0; while (pat[L]) L++;
    uint32_t b = L; while (b && pat[b - 1] != '/') b--;
    int glob = 0; for (uint32_t i = b; i < L; i++) if (pat[i] == '*' || pat[i] == '?') glob = 1;
    if (!glob || pat[0] != '/' || !pap_admite(pat)) return 0;
    char dir[AL_RUTA]; for (uint32_t i = 0; i + 1 < b && i + 1 < sizeof dir; i++) { dir[i] = pat[i]; dir[i + 1] = 0; }
    if (b <= 1) { dir[0] = '/'; dir[1] = 0; }
    uint32_t k = 0; while (r[k] && k + 1 < sizeof resto) { resto[k] = r[k]; k++; } resto[k] = 0;
    static struct al_ent ents[256];
    int n = arch_lee_carpeta(0, dir, ents, 256), hechos = 0;
    uint32_t pos = 0;
    for (int i = 0; i < n; i++) {
        if (ents[i].nombre[0] == '.' || !al_glob(pat + b, ents[i].nombre)) continue;
        char a[AL_RUTA * 2 + 8]; uint32_t q = 0;
        soma_str_put(a, sizeof a, &q, "\""); soma_str_put(a, sizeof a, &q, dir); soma_str_put(a, sizeof a, &q, "/"); soma_str_put(a, sizeof a, &q, ents[i].nombre); soma_str_put(a, sizeof a, &q, "\"");
        if (resto[0]) { soma_str_put(a, sizeof a, &q, " "); soma_str_put(a, sizeof a, &q, resto); }
        static char sal[600]; sal[0] = 0;
        (void)fn(a, sal, sizeof sal);
        hechos++;
    }
    if (!hechos) { soma_str_put(out_buf, max_out, &pos, nombre); soma_str_put(out_buf, max_out, &pos, ": ning\303\272n archivo se llama as\303\255: "); soma_str_put(out_buf, max_out, &pos, pat + b); }
    else { soma_str_put(out_buf, max_out, &pos, nombre); soma_str_put(out_buf, max_out, &pos, ": "); soma_str_put_dec(out_buf, max_out, &pos, (uint32_t)hechos); soma_str_put(out_buf, max_out, &pos, hechos == 1 ? " archivo" : " archivos"); }
    kprint(out_buf); kprint("\n");
    return 1;
}
/* SOMA_675_PRINCIPIANTE: "Documentos/" (con barra) es una carpeta: sin la barra; si aqui no hay ninguna con ese nombre, la de Mi unidad
 * ("mueve acta.txt a Documentos" estando en Fotos); si tampoco, se dice (antes se renombraba el archivo a "Documentos"). -1 = error */
static int arch_destino_carpeta(char *dst, uint32_t cap, char *out_buf, uint32_t max_out)
{
    uint32_t k = 0; while (dst[k]) k++;
    int barra = k > 1 && dst[k - 1] == '/';
    while (k > 1 && dst[k - 1] == '/') dst[--k] = 0;
    if (!barra || dst[0] != '/') return 0;
    uint64_t t = 0; int dir = 0;
    if (unid_tam(dst, &t, &dir) == 0 && dir) return 0;
    const char *b = dst; for (const char *z = dst; *z; z++) if (*z == '/' && z[1]) b = z + 1;
    char alt[AL_RUTA]; uint32_t q = 0; soma_str_put(alt, sizeof alt, &q, "/usuario/"); soma_str_put(alt, sizeof alt, &q, b);
    if (unid_tam(alt, &t, &dir) == 0 && dir) { q = 0; soma_str_put(dst, cap, &q, alt); return 0; }
    q = 0; soma_str_put(out_buf, max_out, &q, "Error: no existe la carpeta "); soma_str_put(out_buf, max_out, &q, b);
    soma_str_put(out_buf, max_out, &q, " (cr\303\251ala con: mkdir "); soma_str_put(out_buf, max_out, &q, b); soma_str_put(out_buf, max_out, &q, ")");
    return -1;
}
static int arch_copia_carpeta(const char *de, const char *a, int nivel, uint32_t *n)
{
    if (nivel > 8) return -1;
    (void)unid_mkdir(a, 0);
    static struct al_ent pila[9][128];
    int k = arch_lee_carpeta(0, de, pila[nivel], 128);
    for (int i = 0; i < k; i++) {
        char o[AL_RUTA], d[AL_RUTA]; uint32_t q = 0, z = 0;
        soma_str_put(o, sizeof o, &q, de); soma_str_put(o, sizeof o, &q, "/"); soma_str_put(o, sizeof o, &q, pila[nivel][i].nombre);
        soma_str_put(d, sizeof d, &z, a); soma_str_put(d, sizeof d, &z, "/"); soma_str_put(d, sizeof d, &z, pila[nivel][i].nombre);
        if (pila[nivel][i].carpeta) { if (arch_copia_carpeta(o, d, nivel + 1, n) < 0) return -1; continue; }
        uint32_t L = 0; char *b = vfs_read_alloc(o, &L);
        if (!b) return -1;
        int r = unid_escribir(d, b, L, 0); kfree(b);
        if (r < 0) return -1;
        (*n)++;
    }
    return 0;
}

static int cmd_rm(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    uint32_t pos = 0;
    if (!agent_dispatch_mode && !(args[0] == '-' && args[1] == 'f') && arch_comodines(cmd_rm, "rm", args, out_buf, max_out)) return 1;   /* SOMA_669_UNIX */
    int fuerza = 0;                                                        /* SOMA_653_DESHAZ: rm -f borra de verdad */
    while (args[0] == '-' && (args[1] == 'f' || args[1] == 'r') && (args[2] == ' ' || args[2] == 'f' || args[2] == 'r')) {
        for (const char *z = args + 1; *z && *z != ' '; z++) if (*z == 'f') fuerza = 1;
        while (*args && *args != ' ') args++;
        while (*args == ' ') args++;
    }
    static char ruta[AL_RUTA]; (void)arch_arg(args, ruta, sizeof ruta);   /* SOMA_671_CONFIRMA: "rm -f \"/usuario/mi nota.txt\"" */
    if (ruta[0]) args = ruta;
    {
        if (!fuerza && pap_admite(ruta) && !agent_dispatch_mode) {   /* en Mi unidad, a la Papelera (como en el Escritorio) */
            char m[300];
            {   uint64_t t = 0; int dir = 0;                              /* SOMA_684_PARECIDO: lo que pasa de verdad */
                if (unid_tam(ruta, &t, &dir) != 0) { soma_str_put(out_buf, max_out, &pos, "rm: no existe "); soma_str_put(out_buf, max_out, &pos, ruta);
                    kprint(out_buf); kprint("\n"); return 1; } }
            if (pap_mueve(ruta, m, sizeof m) == 0) {
                const char *nm = dz_nombre_papelera(m);
                if (nm) deshaz_anota(DZ_PAPELERA, ruta, nm);
                soma_str_put(out_buf, max_out, &pos, m);
                soma_str_put(out_buf, max_out, &pos, "   (deshaz la devuelve; rm -f borra sin Papelera)");
            } else soma_str_put(out_buf, max_out, &pos, m[0] ? m : "rm: no se pudo mover a la Papelera");
            kprint(out_buf); kprint("\n");
            return 1;
        }
    }
    if (*args == '\0') {
        kprint("Uso: rm <archivo>\n");
        soma_str_put(out_buf, max_out, &pos, "Error: falta el nombre del archivo.");
        return 1;
    }
    if (agent_write_denied(args, "rm", out_buf, max_out)) return 1;
    int r = vfs_delete(args);
    if (r == 0) {
        kprint("Eliminado '"); kprint(args); kprint("'\n");
        soma_str_put(out_buf, max_out, &pos, "Archivo eliminado.");
    } else {
        kprint("rm: no se pudo eliminar '"); kprint(args); kprint("'\n");
        soma_str_put(out_buf, max_out, &pos,
                "Error: archivo no encontrado o eliminacion denegada.");
    }
    return 1;
}

static int cmd_cp(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    int rec = 0;                                                           /* SOMA_669_UNIX: cp -r (y -R, -a) */
    while (args[0] == '-' && (args[1] == 'r' || args[1] == 'R' || args[1] == 'a') && (args[2] == ' ' || !args[2] || args[2] == 'f' || args[2] == 'v')) { rec = 1; while (*args && *args != ' ') args++; while (*args == ' ') args++; }
    if (!agent_dispatch_mode && arch_comodines(cmd_cp, "cp", args, out_buf, max_out)) return 1;
    char src[AL_RUTA], dst[AL_RUTA];                                       /* SOMA_646_ORQUESTA: antes 48 (no cabian las rutas de Mi unidad) */
    args = arch_arg(args, src, sizeof src);
    (void)arch_arg(args, dst, sizeof dst);
    if (arch_destino_carpeta(dst, sizeof dst, out_buf, max_out) < 0) return 1;   /* SOMA_669_UNIX: "Proyectos/"; 675: o la de Mi unidad */
    if (agent_write_denied(dst, "cp", out_buf, max_out)) return 1;
    if (pap_admite(src) && pap_admite(dst)) {                              /* SOMA_669_UNIX: en Mi unidad, a una carpeta y carpetas enteras */
        uint64_t t = 0; int sdir = 0, ddir = 0; uint32_t pos = 0;
        if (unid_tam(src, &t, &sdir) != 0) { soma_str_put(out_buf, max_out, &pos, "cp: no existe "); soma_str_put(out_buf, max_out, &pos, src); kprint(out_buf); kprint("\n"); return 1; }
        if (unid_tam(dst, &t, &ddir) == 0 && ddir) {                       /* a una carpeta que existe: dentro, con su nombre */
            const char *b = src; for (const char *z = src; *z; z++) if (*z == '/' && z[1]) b = z + 1;
            uint32_t k = 0; while (dst[k]) k++;
            if (k && dst[k - 1] != '/' && k + 1 < sizeof dst) dst[k++] = '/';
            while (*b && k + 1 < sizeof dst) dst[k++] = *b++;
            dst[k] = 0;
        }
        if (sdir) {
            if (!rec) { soma_str_put(out_buf, max_out, &pos, "cp: es una carpeta; para copiarla entera: cp -r"); kprint(out_buf); kprint("\n"); return 1; }
            uint32_t n = 0;
            if (arch_copia_carpeta(src, dst, 0, &n) < 0) soma_str_put(out_buf, max_out, &pos, "cp: no se pudo copiar todo (sin sitio o demasiado hondo)");
            else { soma_str_put(out_buf, max_out, &pos, "Copiada: "); soma_str_put(out_buf, max_out, &pos, dst); soma_str_put(out_buf, max_out, &pos, " ("); soma_str_put_dec(out_buf, max_out, &pos, n); soma_str_put(out_buf, max_out, &pos, n == 1 ? " archivo)" : " archivos)"); }
            kprint(out_buf); kprint("\n"); return 1;
        }
    }
    uint32_t rl = 0; char *cp_buf = vfs_read_alloc(src, &rl);   /* PARCHE 087: antes copiaba solo los primeros 4 KiB */
    uint32_t pos = 0;
    if (!cp_buf) { kprint("cp: origen no encontrado\n"); soma_str_put(out_buf, max_out, &pos, "cp: error (no existe o sin memoria)"); }
    else if (vfs_write(dst, cp_buf, rl) >= 0) { kprint("cp: copiado OK\n"); soma_str_put(out_buf, max_out, &pos, "cp: OK"); }
    else soma_str_put(out_buf, max_out, &pos, "cp: no se pudo escribir");
    if (cp_buf) kfree(cp_buf);
    return 1;
}

static int cmd_mv(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    const char *args0 = args;
    char src[AL_RUTA], dst[AL_RUTA];                                       /* SOMA_646_ORQUESTA: antes 48 (no cabian las rutas de Mi unidad) */
    args = arch_arg(args, src, sizeof src);
    (void)arch_arg(args, dst, sizeof dst);
    if (arch_destino_carpeta(dst, sizeof dst, out_buf, max_out) < 0) return 1;   /* SOMA_675_PRINCIPIANTE */
    if (agent_write_denied(src, "mv", out_buf, max_out) || agent_write_denied(dst, "mv", out_buf, max_out)) return 1;
    uint32_t pos = 0;
    if (!agent_dispatch_mode && arch_comodines(cmd_mv, "mv", args0, out_buf, max_out)) return 1;   /* SOMA_669_UNIX */
    if (pap_admite(src) && dst[0] == '/' && dst[1] == 'u' && pap_admite(dst[8] ? dst : "/usuario/x")) {   /* SOMA_653_DESHAZ: en Mi unidad, renombrar */
        uint64_t t = 0; int dir = 0;
        if (unid_tam(dst, &t, &dir) == 0 && dir) {                        /* a una carpeta: dentro, con su nombre */
            const char *b = src; for (const char *z = src; *z; z++) if (*z == '/' && z[1]) b = z + 1;
            uint32_t k = 0; while (dst[k]) k++;
            if (k && dst[k - 1] != '/' && k + 1 < sizeof dst) dst[k++] = '/';
            while (*b && k + 1 < sizeof dst) dst[k++] = *b++;
            dst[k] = 0;
        }
        if (unid_tam(dst, &t, &dir) == 0) { soma_str_put(out_buf, max_out, &pos, "mv: ya existe "); soma_str_put(out_buf, max_out, &pos, dst); soma_str_put(out_buf, max_out, &pos, " (no lo piso)"); kprint(out_buf); kprint("\n"); return 1; }
        if (vfs_unid_rename(src, dst) != 0) { soma_str_put(out_buf, max_out, &pos, "mv: no se pudo (no existe o la unidad no lo permite)"); kprint(out_buf); kprint("\n"); return 1; }
        deshaz_anota(DZ_MUEVE, src, dst);
        soma_str_put(out_buf, max_out, &pos, "Movido: "); soma_str_put(out_buf, max_out, &pos, src); soma_str_put(out_buf, max_out, &pos, " -> "); soma_str_put(out_buf, max_out, &pos, dst);
        soma_str_put(out_buf, max_out, &pos, "   (deshaz lo devuelve)");
        kprint(out_buf); kprint("\n");
        return 1;
    }
    uint32_t rl = 0; char *mv_buf = vfs_read_alloc(src, &rl);   /* PARCHE 087 */
    if (!mv_buf) { kprint("mv: origen no encontrado\n"); soma_str_put(out_buf, max_out, &pos, "mv: error (no existe o sin memoria)"); }
    else if (vfs_write(dst, mv_buf, rl) >= 0) { vfs_delete(src); kprint("mv: movido OK\n"); soma_str_put(out_buf, max_out, &pos, "mv: OK"); }
    else soma_str_put(out_buf, max_out, &pos, "mv: no se pudo escribir");
    if (mv_buf) kfree(mv_buf);
    return 1;
}

static int cmd_touch(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    char tmp[8]; uint32_t pos = 0;
    if (agent_write_denied(args, "touch", out_buf, max_out)) return 1;
    if (vfs_read(args, tmp, sizeof(tmp)) < 0) { vfs_write(args, "", 0); kprint("touch: creado\n"); soma_str_put(out_buf, max_out, &pos, "touch: OK"); }
    else { kprint("touch: ya existe\n"); soma_str_put(out_buf, max_out, &pos, "touch: existe"); }
    return 1;
}

static int cmd_tree(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    int show_all = 0;
    if (args[0] == '-' && (args[1] == 'a' || args[1] == 'A')) {
        show_all = 1;
    }
    {   /* SOMA_647_TERMINAL: "tree /usuario/Documentos" ensenaba siempre el arbol interno del sistema: una carpeta de Mi unidad, con
         * todo lo que tiene dentro (la lista de listar -r) */
        const char *r = args; if (show_all) { while (*r && *r != ' ') r++; while (*r == ' ') r++; }
        if (r[0] == '/' && unid_ruta(r, 0) >= 0) {
            char a[300]; uint32_t p = 0; soma_str_put(a, sizeof a, &p, r); soma_str_put(a, sizeof a, &p, " -r");
            return cmd_listar(a, out_buf, max_out);
        }
    }
    vfs_tree_ext(show_all, out_buf, max_out);
    return 1;
}

static int cmd_head(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    char fn[48]; uint32_t fi = 0;
    uint32_t lines = 10;
    const char *src_text = 0;
    static char hbuf[4096];

    /* Parsear opciones: -n <N> o -<N> */
    while (*args == '-') {
        args++;
        if (*args == 'n' || *args == 'N') {
            args++;
            while (*args == ' ') args++;
            lines = 0;
            while (*args >= '0' && *args <= '9') lines = lines * 10 + (*args++ - '0');
        } else if (*args >= '0' && *args <= '9') {
            lines = 0;
            while (*args >= '0' && *args <= '9') lines = lines * 10 + (*args++ - '0');
        }
        while (*args == ' ') args++;
    }

    if (pipe_stdin_data != 0 && *args == '\0') {
        src_text = pipe_stdin_data;
    } else {
        while (*args && *args != ' ' && fi < sizeof(fn) - 1) {
            fn[fi++] = *args++;
        }
        fn[fi] = '\0';
        while (*args == ' ') args++;
        if (*args >= '0' && *args <= '9' && lines == 10) {
            lines = 0; while (*args >= '0' && *args <= '9') lines = lines * 10 + (*args++ - '0');
        }
        if (fn[0] == '\0') {
            if (pipe_stdin_data != 0) {
                src_text = pipe_stdin_data;
            } else {
                kprint("Uso: head [-n N] <archivo>\n");
                uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "Uso: head [-n N] <archivo>");
                return 1;
            }
        } else {
            int r = vfs_read(fn, hbuf, sizeof(hbuf) - 1);
            if (r < 0) {
                kprint("head: no encontrado: '"); kprint(fn); kprint("'\n");
                uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "head: no encontrado");
                return 1;
            }
            hbuf[r] = '\0';
            src_text = hbuf;
        }
    }

    if (lines == 0) lines = 10;
    uint32_t lc = 0, pos = 0;
    for (int i = 0; src_text[i] && lc < lines; ++i) {
        kputc(src_text[i]);
        if (pos < max_out - 1) out_buf[pos++] = src_text[i];
        if (src_text[i] == '\n') lc++;
    }
    out_buf[pos] = '\0';
    return 1;
}

static int cmd_tail(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    char fn[48]; uint32_t fi = 0;
    uint32_t lines = 10;
    const char *src_text = 0;
    static char tbuf[4096];
    uint32_t total_len = 0;

    /* Parsear opciones: -n <N> o -<N> */
    while (*args == '-') {
        args++;
        if (*args == 'n' || *args == 'N') {
            args++;
            while (*args == ' ') args++;
            lines = 0;
            while (*args >= '0' && *args <= '9') lines = lines * 10 + (*args++ - '0');
        } else if (*args >= '0' && *args <= '9') {
            lines = 0;
            while (*args >= '0' && *args <= '9') lines = lines * 10 + (*args++ - '0');
        }
        while (*args == ' ') args++;
    }

    if (pipe_stdin_data != 0 && *args == '\0') {
        src_text = pipe_stdin_data;
        total_len = pipe_stdin_len;
    } else {
        while (*args && *args != ' ' && fi < sizeof(fn) - 1) {
            fn[fi++] = *args++;
        }
        fn[fi] = '\0';
        while (*args == ' ') args++;
        if (*args >= '0' && *args <= '9' && lines == 10) {
            lines = 0; while (*args >= '0' && *args <= '9') lines = lines * 10 + (*args++ - '0');
        }
        if (fn[0] == '\0') {
            if (pipe_stdin_data != 0) {
                src_text = pipe_stdin_data;
                total_len = pipe_stdin_len;
            } else {
                kprint("Uso: tail [-n N] <archivo>\n");
                uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "Uso: tail [-n N] <archivo>");
                return 1;
            }
        } else {
            int r = vfs_read(fn, tbuf, sizeof(tbuf) - 1);
            if (r < 0) {
                kprint("tail: no encontrado: '"); kprint(fn); kprint("'\n");
                uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "tail: no encontrado");
                return 1;
            }
            total_len = (uint32_t)r;
            tbuf[r] = '\0';
            src_text = tbuf;
        }
    }

    if (lines == 0) lines = 10;
    uint32_t tl = 0; for (uint32_t i = 0; i < total_len; ++i) if (src_text[i] == '\n') tl++;
    uint32_t skip = (tl > lines) ? (tl - lines) : 0, cl = 0, si = 0;
    while (si < total_len && cl < skip) if (src_text[si++] == '\n') cl++;
    uint32_t pos = 0;
    for (uint32_t i = si; i < total_len; ++i) {
        kputc(src_text[i]);
        if (pos < max_out - 1) out_buf[pos++] = src_text[i];
    }
    out_buf[pos] = '\0';
    return 1;
}

static int cmd_wc(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    int solo = 0;                                                          /* SOMA_669_UNIX: wc -l | -w | -c */
    while (args[0] == '-' && args[1] && (args[2] == ' ' || !args[2])) { solo = args[1]; args += 2; while (*args == ' ') args++; }
    char *wcbuf = 0;                          /* SOMA_599: el archivo entero (antes 4 KB y se contaba solo el principio) */
    const char *src_text = 0;
    uint32_t text_len = 0;

    if (*args != '\0') {
        wcbuf = vfs_read_alloc(args, &text_len);
        if (!wcbuf) {
            uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "wc: no encontrado");
            return 1;
        }
        src_text = wcbuf;
    } else if (pipe_stdin_data != 0) {
        src_text = pipe_stdin_data;
        text_len = pipe_stdin_len;
    } else {
        kprint("Uso: wc [archivo]  (o bien: <cmd> | wc)\n");
        return 1;
    }

    uint32_t l = 0, w = 0; int in_w = 0;
    for (uint32_t i = 0; i < text_len; ++i) {
        if (src_text[i] == '\n') l++;
        if (src_text[i] == ' ' || src_text[i] == '\t' || src_text[i] == '\n' || src_text[i] == '\r') in_w = 0;
        else if (!in_w) { in_w = 1; w++; }
    }
    if (text_len && src_text[text_len - 1] != '\n') l++;                  /* la ultima linea sin salto tambien cuenta */
    if (solo == 'l' || solo == 'w' || solo == 'c') {
        uint32_t v = solo == 'l' ? l : solo == 'w' ? w : text_len, pos = 0;
        kprint_dec(v); kprint("\n"); soma_str_put_dec(out_buf, max_out, &pos, v);
        if (wcbuf) kfree(wcbuf);
        return 1;
    }
    kprint("  "); kprint_dec(l); kprint(" lineas  "); kprint_dec(w); kprint(" palabras  "); kprint_dec(text_len); kprint(" bytes\n");
    uint32_t pos = 0;
    soma_str_put_dec(out_buf, max_out, &pos, l); soma_str_put(out_buf, max_out, &pos, " lineas, ");
    soma_str_put_dec(out_buf, max_out, &pos, w); soma_str_put(out_buf, max_out, &pos, " palabras, ");
    soma_str_put_dec(out_buf, max_out, &pos, text_len); soma_str_put(out_buf, max_out, &pos, " bytes");
    if (wcbuf) kfree(wcbuf);
    return 1;
}

/* grep V2: sin archivo → busca en TODO el RamFS.
 * Sintaxis: grep [-i] [-l] <patron> [archivo]
 *   -i  ignore case
 *   -l  solo listar nombres de archivo con match
 * Un solo archivo opcional (no multi-file estilo GNU). */
/* SOMA_676_INTERMEDIO: "grep X *.txt" pregunta a cada archivo sin que hable: solo se ensenan los que lo tienen */
int shell_grep_callado;
static void grep_kp(const char *t) { if (!shell_grep_callado) kprint(t); }
static void grep_kpd(uint32_t v) { if (!shell_grep_callado) kprint_dec(v); }
static int cmd_grep(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    int ignore_case = 0;
    int list_only = 0;

    /* Flags: -i -l -r ( -r = global, se ignora la lista de archivos posterior ); SOMA_677_EXPERTO: -c cuenta, -v las que no, -n
     * (ya salen numeradas), juntas o separadas (-ci, -vn...) */
    int force_global = 0, cuenta = 0, invierte = 0;
    while (args[0] == '-' && args[1] && args[1] != ' ') {
        const char *z = args + 1; int ok = 1;
        for (const char *y = z; *y && *y != ' '; y++) if (*y != 'i' && *y != 'l' && *y != 'r' && *y != 'c' && *y != 'v' && *y != 'n') ok = 0;
        if (!ok) break;
        for (; *z && *z != ' '; z++) { if (*z == 'i') ignore_case = 1; else if (*z == 'l') list_only = 1; else if (*z == 'r') force_global = 1; else if (*z == 'c') cuenta = 1; else if (*z == 'v') invierte = 1; }
        args = z; while (*args == ' ') args++;
    }

    char pat[64]; uint32_t pi = 0; char q = 0;
    if (*args == '\'' || *args == '"') q = *args++;
    while (*args && pi < sizeof(pat) - 1) {
        if (q && *args == q) { args++; break; }
        if (!q && *args == ' ') break;
        pat[pi++] = *args++;
    }
    pat[pi] = '\0';
    while (*args == ' ') args++;

    if (pat[0] == '\0') {
        grep_kp("Uso: grep [-i] [-l] <patron> [archivo]\n");
        grep_kp("  Sin archivo: busca en los archivos del sistema (en Mi unidad: buscar <palabras>).\n");
        uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "Uso: grep [-i] [-l] <patron> [archivo]");
        return 1;
    }

    /* Extraer SOLO el primer path (ignorar multi-file GNU) */
    char fname[FS_NAME_MAX];
    uint32_t fi = 0;
    if (*args != '\0') {
        if (*args == '\'' || *args == '"') {
            char qq = *args++;
            while (*args && *args != qq && fi < sizeof(fname) - 1) fname[fi++] = *args++;
            if (*args == qq) args++;
        } else {
            while (*args && *args != ' ' && fi < sizeof(fname) - 1) fname[fi++] = *args++;
        }
        fname[fi] = '\0';
    } else {
        fname[0] = '\0';
    }

    uint32_t pos = 0;
    if (out_buf && max_out) out_buf[0] = '\0';

    /* -r o sin archivo → búsqueda global (ignora paths extra estilo GNU) */
    if (force_global) fname[0] = '\0';

    /* ---- Sin archivo y sin pipe → búsqueda global en RamFS ---- */
    if (fname[0] == '\0' && pipe_stdin_data == 0) {
        static char g_all[2048];
        int hits = vfs_grep_all(pat, ignore_case, list_only, g_all, sizeof(g_all));
        grep_kp(g_all);
        soma_str_put(out_buf, max_out, &pos, g_all);
        if (hits > 0) {
            grep_kp("("); grep_kpd((uint32_t)hits); grep_kp(" archivo(s) con coincidencias)\n");
        }
        return 1;
    }

    /* ---- Un archivo o pipe (comportamiento clásico) ---- */
    const char *src_text = 0;
    static char gbuf[4096];

    if (fname[0] != '\0') {
        int r = vfs_read(fname, gbuf, sizeof(gbuf) - 1);
        if (r < 0) {
            grep_kp("grep: archivo no encontrado: '"); grep_kp(fname); grep_kp("'\n");
            soma_str_put(out_buf, max_out, &pos, "grep: archivo no encontrado");
            return 1;
        }
        gbuf[r] = '\0';
        src_text = gbuf;
    } else {
        src_text = pipe_stdin_data;
    }

    uint32_t line_num = 1;
    int matches = 0;
    const char *p = src_text;

    while (*p) {
        const char *line_start = p;
        while (*p && *p != '\n') p++;
        uint32_t line_len = (uint32_t)(p - line_start);
        char line_tmp[256];
        uint32_t copy_len = line_len < sizeof(line_tmp) - 1 ? line_len : sizeof(line_tmp) - 1;
        for (uint32_t k = 0; k < copy_len; ++k) line_tmp[k] = line_start[k];
        line_tmp[copy_len] = '\0';

        int coincide = find_substr_ci(line_tmp, pat, ignore_case) ? 1 : 0;
        if (invierte) coincide = !coincide;                               /* SOMA_677_EXPERTO: -v */
        if (coincide && cuenta) { matches++; line_num++; if (*p == '\n') p++; continue; }   /* -c: solo se cuentan */
        if (coincide) {
            matches++;
            if (list_only) {
                if (fname[0]) {
                    grep_kp(fname); grep_kp("\n");
                    soma_str_put(out_buf, max_out, &pos, fname);
                    soma_str_put(out_buf, max_out, &pos, "\n");
                }
                break;
            }
            if (fname[0]) { grep_kpd(line_num); grep_kp(": "); }        /* SOMA_669_UNIX: de una tuberia, sin numeros (como en Unix) */
            grep_kp(line_tmp); grep_kp("\n");
            if (fname[0]) { soma_str_put_dec(out_buf, max_out, &pos, line_num); soma_str_put(out_buf, max_out, &pos, ": "); }
            soma_str_put(out_buf, max_out, &pos, line_tmp);
            soma_str_put(out_buf, max_out, &pos, "\n");
        }

        line_num++;
        if (*p == '\n') p++;
    }

    if (cuenta) {                                                         /* SOMA_677_EXPERTO: grep -c */
        grep_kpd((uint32_t)matches); grep_kp("\n");
        soma_str_put_dec(out_buf, max_out, &pos, (uint32_t)matches);
        return 1;
    }
    if (matches == 0) {
        grep_kp("grep: sin coincidencias.\n");
        soma_str_put(out_buf, max_out, &pos, "grep: sin coincidencias.");
    }
    return 1;
}

static int cmd_echo(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    char clean[512];
    uint32_t ci = 0;

    char q = 0;
    if (*args == '"' || *args == '\'') {
        q = *args++;
    }

    while (*args && ci < sizeof(clean) - 1) {
        if (q && *args == q) {
            args++;
            while (*args == ' ') args++;
            if (*args == '"' || *args == '\'') q = *args++;
            else q = 0;
            continue;
        }
        clean[ci++] = *args++;
    }
    clean[ci] = '\0';

    kprint(clean); kprint("\n");
    uint32_t pos = 0; soma_str_put(out_buf, max_out, &pos, clean); soma_str_putc(out_buf, max_out, &pos, '\n');
    return 1;
}

static int cmd_nano(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    run_nano(args);
    uint32_t pos = 0; soma_str_put(out_buf, max_out, &pos, "nano cerrado.");
    return 1;
}

static int cmd_hexdump(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    do_hexdump(args, 128, out_buf, max_out);
    return 1;
}

static int cmd_checkpoint(const char *args, char *out_buf, uint32_t max_out)
{
    (void)args;
    if (vfs_checkpoint_save() == 0) {
        kprint("[CHECKPOINT OK]\n");
        uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "Checkpoint OK");
    } else { uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "Checkpoint: ERROR al guardar (el anterior sigue siendo el ultimo valido solo si no se llego a invalidar)"); }
    return 1;
}

static int cmd_rollback(const char *args, char *out_buf, uint32_t max_out)
{
    (void)args;
    if (vfs_checkpoint_restore() == 0) {
        kprint("[ROLLBACK OK]\n");
        uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "Rollback OK");
    } else { uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "Rollback: no hay checkpoint valido (ausente o corrupto); el sistema de archivos no se ha tocado"); }
    return 1;
}

static int cmd_fs_sync(const char *args, char *out_buf, uint32_t max_out)
{
    (void)args;
    vfs_sync();
    kprint("RamFS sincronizado.\n");
    uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "Sync OK");
    return 1;
}

static int cmd_fs_format(const char *args, char *out_buf, uint32_t max_out)
{
    (void)args;
    vfs_format();
    kprint("RamFS formateado a fabrica.\n");
    uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "Format OK");
    return 1;
}

static int cmd_sector_read(const char *args, char *out_buf, uint32_t max_out)
{
    uint64_t sec = parse_num(&args);
    char sbuf[512];
    if (agent_dispatch_mode && !soma_lba_user_zone(sec)) {          /* PARCHE 122: un agente no lee el disco entero (VFS privado, memoria, BIGFS) */
        kprint("Error: sector protegido para agentes.\n");
        uint32_t pe = 0; soma_str_put(out_buf, max_out, &pe, "sector protegido para agentes");
        return 1;
    }
    if (sysdisk_read(sec, sbuf) == 0) {
        kprint("\n[LBA "); kprint_dec((uint32_t)sec); kprint("]: ");
        for (int i=0; i<512 && sbuf[i]; i++) if (sbuf[i]>=32 && sbuf[i]<127) kputc(sbuf[i]);
        kprint("\n");
    }
    uint32_t pos = 0; soma_str_put(out_buf, max_out, &pos, "sector leido");
    return 1;
}

static int cmd_sector_write(const char *args, char *out_buf, uint32_t max_out)
{
    uint64_t sec = parse_num(&args);
    if (!soma_lba_user_zone(sec)) {                                  /* PARCHE 122: antes dejaba escribir sobre BIGFS y el checkpoint */
        kprint("Error: sector protegido.\n");
        return 1;
    }
    while (*args == ' ') args++;
    char sbuf[512]; memset(sbuf, 0, 512); int bi = 0;
    while (*args && bi < 511) sbuf[bi++] = *args++;
    sysdisk_write(sec, sbuf);
    kprint("Sector escrito.\n");
    uint32_t pos = 0; soma_str_put(out_buf, max_out, &pos, "sector escrito");
    return 1;
}


/* SOMA_674_VARIABLES: los nombres que encajan con un patron ("*.txt", "Documentos/a*"), uno por linea, para el for */
int shell_glob(const char *pat, char *out, uint32_t cap)
{
    uint32_t q = 0; if (cap) out[0] = 0;
    if (!pat || !*pat) return 0;
    uint32_t L = 0; while (pat[L]) L++;
    uint32_t b = L; while (b && pat[b - 1] != '/') b--;
    char dir[AL_RUTA]; uint32_t k = 0;
    if (pat[0] != '/') { const char *c = shell_cwd_get(); if (!c || !c[0]) c = "/usuario"; while (c[k] && k + 2 < sizeof dir) { dir[k] = c[k]; k++; } if (b) dir[k++] = '/'; }
    for (uint32_t i = 0; i + 1 < b && k + 1 < sizeof dir; i++) dir[k++] = pat[i];
    if (pat[0] == '/' && b <= 1) dir[k++] = '/';
    dir[k] = 0;
    static struct al_ent ents[256];
    int n = arch_lee_carpeta(0, dir, ents, 256), hechos = 0;
    for (int i = 0; i < n; i++) {
        if (ents[i].nombre[0] == '.' || !al_glob(pat + b, ents[i].nombre)) continue;
        for (uint32_t j = 0; j < b && q + 1 < cap; j++) out[q++] = pat[j];
        for (const char *z = ents[i].nombre; *z && q + 2 < cap; z++) out[q++] = *z;
        if (q + 1 < cap) out[q++] = '\n';
        hechos++;
    }
    if (cap) out[q < cap ? q : cap - 1] = 0;
    return hechos;
}
