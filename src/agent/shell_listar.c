/* shell_listar.c: SOMA_646_ORQUESTA. La orden `listar`: los archivos de una carpeta con filtros, para personas y para la IA.
 *   listar [carpeta] [patron] [-c] [-d] [-f] [-r]
 *     carpeta  /usuario/Documentos, Documentos, documentos, clase, Proyectos/web... (sin ruta se busca en Mi unidad)
 *     patron   a*  *.txt  *tema*  *.jpg,*.png   (sin distinguir mayusculas ni tildes)
 *     -c contar  -d solo carpetas  -f solo archivos  -r tambien en las subcarpetas
 * La logica (resolver el nombre, filtrar, ordenar, escribir la lista) esta en arch_lista.c, con su prueba en el anfitrion.
 * NO se compila por separado: lo incluye src/agent/shell.c (despues de shell_utilidades.c: usa shell_next_arg y shell_emit). */
#include "arch_lista.h"

#define LS_MAX_ENTS 512
#define LS_MAX_COLA 256
#define LS_MAX_HITS 1024

static struct exfat_dirent *ls_de;                    /* para unid_listar (cada una ocupa ~800 bytes) */
int arch_lee_carpeta(void *ctx, const char *ruta, struct al_ent *out, int max)
{
    (void)ctx;
    if (unid_ruta(ruta, 0) >= 0) {                                   /* Mi unidad y las demas unidades exFAT */
        if (!ls_de) ls_de = (struct exfat_dirent *)kmalloc(sizeof(struct exfat_dirent) * LS_MAX_ENTS);
        if (!ls_de) return -1;
        if (max > LS_MAX_ENTS) max = LS_MAX_ENTS;
        int total = 0, n = unid_listar(ruta, ls_de, max, &total);
        if (n < 0) return -1;
        for (int i = 0; i < n; i++) {
            uint32_t k = 0; while (ls_de[i].name[k] && k + 1 < AL_NOMBRE) { out[i].nombre[k] = ls_de[i].name[k]; k++; }
            out[i].nombre[k] = 0; out[i].tam = ls_de[i].size; out[i].carpeta = ls_de[i].is_dir;
        }
        return n;
    }
    /* el RamFS del sistema (/workspace, /etc...): nombres planos con '/'; las carpetas se deducen */
    static char lista[16384];
    lista[0] = 0;
    vfs_format_list_ext(1, 0, lista, sizeof lista);
    uint32_t rl = 0; while (ruta[rl]) rl++;
    while (rl > 1 && ruta[rl - 1] == '/') rl--;
    int n = 0, existe = rl <= 1;
    const char *q = lista; while (*q && *q != ':') q++;
    if (*q == ':') q++;
    while (*q) {
        while (*q == ' ' || *q == ',') q++;
        const char *a = q; while (*q && *q != ',') q++;
        uint32_t l = (uint32_t)(q - a);
        while (l && a[l - 1] == ' ') l--;
        if (l <= rl || (rl > 1 && (a[rl] != '/'))) continue;
        uint32_t k = 0; while (k < rl && a[k] == ruta[k]) k++;
        if (k < rl && rl > 1) continue;
        existe = 1;
        const char *r = a + (rl > 1 ? rl + 1 : 1); uint32_t rlen = (uint32_t)(a + l - r);
        uint32_t c = 0; while (c < rlen && r[c] != '/') c++;
        int dir = c < rlen;
        int rep = 0;
        for (int i = 0; i < n && !rep; i++) { uint32_t z = 0; while (z < c && out[i].nombre[z] == r[z]) z++; if (z == c && !out[i].nombre[c]) rep = 1; }
        if (rep || n >= max || !c) continue;
        uint32_t z = 0; for (; z < c && z + 1 < AL_NOMBRE; z++) out[n].nombre[z] = r[z];
        out[n].nombre[z] = 0; out[n].carpeta = dir;
        if (!dir) { char full[AL_RUTA]; uint32_t f = 0; for (uint32_t i = 0; i < l && f + 1 < sizeof full; i++) full[f++] = a[i]; full[f] = 0; int s = vfs_size(full); out[n].tam = s > 0 ? (uint64_t)s : 0; }
        else out[n].tam = 0;
        n++;
    }
    return existe ? n : -1;
}

int arch_trabajo_pide(struct al_trabajo *w)
{
    w->ents = (struct al_ent *)kmalloc(sizeof(struct al_ent) * LS_MAX_ENTS); w->max_ents = LS_MAX_ENTS;
    w->cola = (char (*)[AL_RUTA])kmalloc((uint32_t)AL_RUTA * LS_MAX_COLA); w->max_cola = LS_MAX_COLA;
    w->hits = (struct al_hit *)kmalloc(sizeof(struct al_hit) * LS_MAX_HITS); w->max_hits = LS_MAX_HITS;
    if (w->ents && w->cola && w->hits) return 0;
    arch_trabajo_suelta(w);
    return -1;
}
void arch_trabajo_suelta(struct al_trabajo *w)
{
    if (w->ents) kfree(w->ents);
    if (w->cola) kfree(w->cola);
    if (w->hits) kfree(w->hits);
    w->ents = 0; w->cola = 0; w->hits = 0;
}

static int cmd_listar(const char *args, char *out_buf, uint32_t max_out)
{
    char tok[256], carpeta[AL_RUTA], patron[200];
    uint32_t flags = 0;
    carpeta[0] = patron[0] = 0;
    if (!args) args = "";
    int npos = 0;
    while (*args) {
        args = shell_next_arg(args, tok, sizeof tok);
        if (!tok[0]) { if (!*args) break; continue; }
        if (tok[0] == '-' && tok[1] && !tok[2]) {
            switch (tok[1]) { case 'c': flags |= AL_CUENTA; break; case 'd': flags |= AL_CARPETAS; break; case 'f': flags |= AL_ARCHIVOS; break;
                              case 'r': flags |= AL_RECURSIVO; break; case 'S': flags |= AL_TAMANO; break; default: break; }   /* SOMA_687: -S */
            continue;
        }
        int glob = 0; for (uint32_t i = 0; tok[i]; i++) if (tok[i] == '*' || tok[i] == '?') glob = 1;
        int barra = 0; for (uint32_t i = 0; tok[i]; i++) if (tok[i] == '/') barra = 1;
        if (npos == 0 && (!glob || barra)) {   /* SOMA_953: la carpeta y el filtro en un argumento: se separan abajo */ shell_copy(carpeta, tok, sizeof carpeta); npos = 1; continue; }
        if (!patron[0]) shell_copy(patron, tok, sizeof patron);
        npos = 2;
    }
    if (!carpeta[0] && !patron[0]) {
        shell_emit("Uso: listar [carpeta] [patron] [-c contar] [-d solo carpetas] [-f solo archivos] [-r con subcarpetas]\n"
                   "  listar Documentos a*        listar /usuario/Descargas *.pdf -c        listar clase *.txt,*.md -r\n", out_buf, max_out);
        return 1;
    }
    /* "/usuario/Documentos/a*" en un solo argumento */
    if (!patron[0]) {
        uint32_t l = 0; while (carpeta[l]) l++;
        uint32_t b = l; while (b && carpeta[b - 1] != '/') b--;
        int glob = 0; for (uint32_t i = b; i < l; i++) if (carpeta[i] == '*' || carpeta[i] == '?') glob = 1;
        if (glob) { shell_copy(patron, carpeta + b, sizeof patron); carpeta[b ? b - 1 : 0] = 0; if (!carpeta[0] && b) shell_copy(carpeta, "/", sizeof carpeta); }
    }
    struct al_trabajo w;
    char *rep = (char *)kmalloc(32768);
    if (!rep || arch_trabajo_pide(&w) != 0) {
        if (rep) kfree(rep);
        shell_emit("listar: sin memoria.\n", out_buf, max_out);
        return 1;
    }
    char ruta[AL_RUTA];
    const char *base = "/usuario";
    if (!carpeta[0]) { shell_copy(ruta, base, sizeof ruta); flags |= AL_RECURSIVO; }
    else if (al_resuelve(arch_lee_carpeta, 0, &w, carpeta[0] == '/' && unid_ruta(carpeta, 0) < 0 ? "/" : base, carpeta, ruta, sizeof ruta) != 0) {
        uint32_t p = 0;
        soma_str_put(rep, 32768, &p, "No encuentro la carpeta \"");
        soma_str_put(rep, 32768, &p, carpeta);
        soma_str_put(rep, 32768, &p, "\" en Mi unidad (/usuario). Mira las que hay con: listar /usuario -d\n");
        shell_emit(rep, out_buf, max_out);
        arch_trabajo_suelta(&w); kfree(rep);
        return 1;
    }
    (void)al_lista(arch_lee_carpeta, 0, &w, ruta, patron, flags, rep, 32768);
    {   extern int shell_en_tuberia;                                     /* SOMA_669_UNIX: en una tuberia, un nombre por linea */
        if (shell_en_tuberia && !(flags & AL_CUENTA)) {
            uint32_t o = 0;
            for (const char *z = rep; *z; ) {
                const char *e = z; while (*e && *e != '\n') e++;
                if (z[0] == ' ' && z[1] == ' ' && z[2] != ' ') {
                    const char *a = z + 2, *b = a; while (b < e && !(b[0] == ' ' && b[1] == ' ')) b++;
                    while (a < b) rep[o++] = *a++;                       /* o <= posicion de lectura: se puede escribir encima */
                    rep[o++] = '\n';
                }
                z = *e ? e + 1 : e;
            }
            rep[o] = 0;
        }
    }
    shell_emit(rep, out_buf, max_out);
    arch_trabajo_suelta(&w); kfree(rep);
    return 1;
}

/* SOMA_647_TERMINAL: cd y pwd (la carpeta actual vive en shell.c: shell_cwd_get / shell_cwd_pon) */
static char cd_antes[256];
static int cmd_pwd(const char *args, char *out_buf, uint32_t max_out)
{
    (void)args;
    const char *c = shell_cwd_get();
    char t[300]; uint32_t p = 0; soma_str_put(t, sizeof t, &p, c[0] ? c : "/"); soma_str_put(t, sizeof t, &p, "\n");
    shell_emit(t, out_buf, max_out);
    return 1;
}
/* SOMA_657_ALIAS: alias guardados (/etc/terminal_alias.txt) y carpetas visitadas (/etc/terminal_carpetas.txt) */
int shell_command_info(const char *name, uint32_t *flags_out, const char **help_out);
#define ALIAS_ARCH "/etc/terminal_alias.txt"
#define FREC_ARCH  "/etc/terminal_carpetas.txt"
static char g_alias[4096]; static int g_alias_leido;
static const char *alias_tabla(void)
{
    if (!g_alias_leido) { g_alias_leido = 1; int r = vfs_read(ALIAS_ARCH, g_alias, sizeof g_alias - 1); g_alias[r > 0 ? r : 0] = 0; }
    return g_alias;
}
int shell_alias_expande(const char *linea, char *out, uint32_t cap);
int shell_alias_expande(const char *linea, char *out, uint32_t cap) { return tc_alias_expande(alias_tabla(), linea, out, cap); }
int shell_es_alias(const char *nombre);
int shell_es_alias(const char *nombre) { char e[8]; return tc_alias_busca(alias_tabla(), nombre, e, sizeof e) != 0; }
static int cmd_alias(const char *args, char *out_buf, uint32_t max_out)
{
    uint32_t p = 0; const char *a = args ? args : ""; while (*a == ' ') a++;
    const char *t = alias_tabla();
    if (!*a) {
        if (!t[0]) soma_str_put(out_buf, max_out, &p, "No hay alias. Crea uno as\303\255: \033[1;33malias docs = cd ~/Documentos\033[0m  (y luego escribe docs)");
        else {
            soma_str_put(out_buf, max_out, &p, "Tus alias (alias -q nombre lo quita):\n");
            for (const char *z = t; *z; ) {
                const char *e = z; while (*e && *e != '\n') e++;
                soma_str_put(out_buf, max_out, &p, "  \033[1;32m");
                while (z < e && *z != '\t' && p + 2 < max_out) out_buf[p++] = *z++;
                out_buf[p] = 0; soma_str_put(out_buf, max_out, &p, "\033[0m = ");
                if (*z == '\t') z++;
                while (z < e && p + 2 < max_out) out_buf[p++] = *z++;
                out_buf[p] = 0; soma_str_put(out_buf, max_out, &p, "\n");
                z = *e ? e + 1 : e;
            }
        }
        kprint(out_buf); kprint("\n"); return 1;
    }
    static char nueva[4096]; char nom[48], exp[400];
    if (a[0] == '-' && a[1] == 'q' && a[2] == ' ') {
        a += 3; while (*a == ' ') a++;
        char e[8];
        if (!tc_alias_busca(t, a, e, sizeof e)) { soma_str_put(out_buf, max_out, &p, "alias: no hay ninguno que se llame "); soma_str_put(out_buf, max_out, &p, a); }
        else { uint32_t n = tc_alias_pon(t, a, 0, nueva, sizeof nueva); (void)vfs_write(ALIAS_ARCH, nueva, n); shell_copy(g_alias, nueva, sizeof g_alias); soma_str_put(out_buf, max_out, &p, "Quitado: "); soma_str_put(out_buf, max_out, &p, a); }
        kprint(out_buf); kprint("\n"); return 1;
    }
    {   /* SOMA_666_RECETAS: "alias limpieza -u 3": las 3 ultimas ordenes, una detras de otra */
        char n2[48]; uint32_t k = 0; const char *z = a;
        while (*z && *z != ' ' && k + 1 < sizeof n2) n2[k++] = *z++;
        n2[k] = 0; while (*z == ' ') z++;
        if (k && z[0] == '-' && z[1] == 'u' && (z[2] == ' ' || !z[2])) {
            z += 2; while (*z == ' ') z++;
            int nn = 0; while (*z >= '0' && *z <= '9') nn = nn * 10 + (*z++ - '0');
            if (nn <= 0) nn = 1;
            if (nn > 20) nn = 20;
            static char h[64 * 257 + 8]; int r = vfs_read("/etc/terminal_historial.txt", h, sizeof h - 1); h[r > 0 ? r : 0] = 0;
            int got = tc_hist_ultimas(h, nn, "alias ", exp, sizeof exp);
            if (!got) { soma_str_put(out_buf, max_out, &p, "alias: el historial est\303\241 vac\303\255o"); kprint(out_buf); kprint("\n"); return 1; }
            if (shell_command_info(n2, 0, 0)) { soma_str_put(out_buf, max_out, &p, "Error: "); soma_str_put(out_buf, max_out, &p, n2); soma_str_put(out_buf, max_out, &p, " ya es una orden de SOMA; elige otro nombre."); kprint(out_buf); kprint("\n"); return 1; }
            uint32_t L = tc_alias_pon(t, n2, exp, nueva, sizeof nueva);
            (void)vfs_write(ALIAS_ARCH, nueva, L); shell_copy(g_alias, nueva, sizeof g_alias);
            soma_str_put(out_buf, max_out, &p, "Hecho: \033[1;32m"); soma_str_put(out_buf, max_out, &p, n2);
            soma_str_put(out_buf, max_out, &p, "\033[0m hace, una detr\303\241s de otra: "); soma_str_put(out_buf, max_out, &p, exp);
            kprint(out_buf); kprint("\n"); return 1;
        }
    }
    if (!tc_alias_def(a, nom, sizeof nom, exp, sizeof exp)) {
        soma_str_put(out_buf, max_out, &p, "Uso: alias <nombre> = <orden>   (alias docs = cd ~/Documentos; alias limpieza -u 3 guarda las 3 \303\272ltimas \303\263rdenes; alias los lista; alias -q nombre lo quita)");
        kprint(out_buf); kprint("\n"); return 1;
    }
    if (shell_command_info(nom, 0, 0)) {
        soma_str_put(out_buf, max_out, &p, "Error: "); soma_str_put(out_buf, max_out, &p, nom); soma_str_put(out_buf, max_out, &p, " ya es una orden de SOMA; elige otro nombre.");
        kprint(out_buf); kprint("\n"); return 1;
    }
    uint32_t n = tc_alias_pon(t, nom, exp, nueva, sizeof nueva);
    (void)vfs_write(ALIAS_ARCH, nueva, n); shell_copy(g_alias, nueva, sizeof g_alias);
    soma_str_put(out_buf, max_out, &p, "Hecho: \033[1;32m"); soma_str_put(out_buf, max_out, &p, nom); soma_str_put(out_buf, max_out, &p, "\033[0m hace ");
    soma_str_put(out_buf, max_out, &p, exp); soma_str_put(out_buf, max_out, &p, "  (se guarda para siempre)");
    kprint(out_buf); kprint("\n"); return 1;
}
static void frec_anota(const char *ruta)
{
    static char t[8192], t2[8192];
    int r = vfs_read(FREC_ARCH, t, sizeof t - 1); t[r > 0 ? r : 0] = 0;
    uint32_t n = tc_frec_suma(t, ruta, t2, sizeof t2);
    (void)vfs_write(FREC_ARCH, t2, n);
}
static int frec_busca(const char *q, char *out, uint32_t cap)
{
    static char t[8192];
    int r = vfs_read(FREC_ARCH, t, sizeof t - 1); t[r > 0 ? r : 0] = 0;
    return tc_frec_elige(t, q, out, cap);
}

/* SOMA_668_SINONIMOS: abrir <archivo|carpeta|enlace>: como el doble clic de la Terminal */
static int cmd_cd(const char *args, char *out_buf, uint32_t max_out);
static int cmd_abrir(const char *args, char *out_buf, uint32_t max_out)
{
    extern int gui_is_running(void);
    extern int gui_abre_archivo(const char *ruta);
    {   const char *s = args ? args : ""; while (*s == ' ') s++;                    /* SOMA_1203_PC_VENTANA: abrir somapc [orden] */
        if (shell_starts_with(s, "somapc") && (!s[6] || s[6] == ' ')) {
            extern int pc_cmd(const char *a, char *o, uint32_t max); extern void gui_open_somapc(void);
            if (!gui_is_running()) kprint("abrir somapc: hace falta el escritorio (vsoma)\n");
            else { if (!s[6]) gui_open_somapc(); (void)pc_cmd(s + 6, out_buf, max_out); kprint(out_buf); }
            return 1;
        }
        if (shell_starts_with(s, "somamac") && (!s[7] || s[7] == ' ')) {               /* SOMA_1224_MAC_VENTANA: SOMA MAC: abrir somamac [orden] */
            extern int mac_cmd(const char *a, char *o, uint32_t max); extern void gui_open_somamac(void);
            if (!gui_is_running()) kprint("abrir somamac: hace falta el escritorio (vsoma)\n");
            else { if (!s[7]) gui_open_somamac(); (void)mac_cmd(s + 7, out_buf, max_out); kprint(out_buf); }
            return 1;
        }
    }
    uint32_t p = 0; char a[AL_RUTA]; (void)arch_arg(args ? args : "", a, sizeof a);
    if (!a[0]) { soma_str_put(out_buf, max_out, &p, "Uso: abrir <archivo, carpeta o enlace>   (abrir carta.txt | abrir Documentos | abrir https://...)"); kprint(out_buf); kprint("\n"); return 1; }
    int url = (a[0] == 'h' && a[1] == 't' && a[2] == 't' && a[3] == 'p') || (a[0] == 'w' && a[1] == 'w' && a[2] == 'w' && a[3] == '.');
    char ruta[AL_RUTA]; uint64_t t = 0; int dir = 0;
    if (!url) {
        tc_ruta(shell_cwd_get(), a, ruta, sizeof ruta);
        if (unid_tam(ruta, &t, &dir) != 0 && vfs_size(ruta) < 0) {
            struct al_trabajo w; char otros[200]; int ok = -1;
            if (arch_trabajo_pide(&w) == 0) { ok = al_busca(arch_lee_carpeta, 0, &w, "/usuario", a, 0, ruta, sizeof ruta, otros, sizeof otros); arch_trabajo_suelta(&w); }
            if (ok != 0) { soma_str_put(out_buf, max_out, &p, "abrir: no encuentro \""); soma_str_put(out_buf, max_out, &p, a); soma_str_put(out_buf, max_out, &p, "\" (mira lo que hay con ls)"); kprint(out_buf); kprint("\n"); return 1; }
            if (unid_tam(ruta, &t, &dir) != 0) dir = 0;
        }
        if (dir) {                                                        /* una carpeta: entra y la lista */
            char c[AL_RUTA + 8]; uint32_t q = 0; soma_str_put(c, sizeof c, &q, "\""); soma_str_put(c, sizeof c, &q, ruta); soma_str_put(c, sizeof c, &q, "\"");
            (void)cmd_cd(c, out_buf, max_out);
            if (out_buf && max_out) out_buf[0] = 0;
            return dispatch_command_usuario("ls", out_buf, max_out);
        }
    } else shell_copy(ruta, a, sizeof ruta);
    if (!gui_is_running()) { soma_str_put(out_buf, max_out, &p, "abrir: hace falta el escritorio (aqui: cat para verlo)"); kprint(out_buf); kprint("\n"); return 1; }
    (void)gui_abre_archivo(ruta);
    { char c[300]; tc_ruta_corta(ruta, c, sizeof c); soma_str_put(out_buf, max_out, &p, "Abierto: "); soma_str_put(out_buf, max_out, &p, url ? ruta : c); }
    kprint(out_buf); kprint("\n");
    return 1;
}

static int cmd_cd(const char *args, char *out_buf, uint32_t max_out)
{
    char a[256]; (void)shell_next_arg(args ? args : "", a, sizeof a);
    const char *cwd = shell_cwd_get();
    char destino[AL_RUTA];
    if (!a[0] || (a[0] == '~' && !a[1])) shell_copy(destino, "/usuario", sizeof destino);
    else if (a[0] == '-' && !a[1]) { if (!cd_antes[0]) { shell_emit("cd: no hay carpeta anterior\n", out_buf, max_out); return 1; } shell_copy(destino, cd_antes, sizeof destino); }
    else tc_ruta(cwd, a, destino, sizeof destino);
    struct al_ent e1[1];
    int ok = arch_lee_carpeta(0, destino, e1, 1) >= 0;
    if (!ok && a[0] && a[0] != '/' && a[0] != '.' && a[0] != '~') {               /* "cd clase": se busca por su nombre desde aqui o en Mi unidad */
        struct al_trabajo w;
        if (arch_trabajo_pide(&w) == 0) {
            char r[AL_RUTA];
            if (al_resuelve(arch_lee_carpeta, 0, &w, cwd[0] ? cwd : "/usuario", a, r, sizeof r) == 0 ||
                al_resuelve(arch_lee_carpeta, 0, &w, "/usuario", a, r, sizeof r) == 0) { shell_copy(destino, r, sizeof destino); ok = 1; }
            arch_trabajo_suelta(&w);
        }
    }
    if (!ok && a[0] && a[0] != '/' && a[0] != '.' && a[0] != '~') {               /* SOMA_657_ALIAS: un trozo del nombre de una carpeta visitada */
        char r[AL_RUTA];
        if (frec_busca(a, r, sizeof r) && arch_lee_carpeta(0, r, e1, 1) >= 0) { shell_copy(destino, r, sizeof destino); ok = 1; }
    }
    if (!ok) {
        char t[400]; uint32_t p = 0;
        soma_str_put(t, sizeof t, &p, "cd: no existe la carpeta \""); soma_str_put(t, sizeof t, &p, a); soma_str_put(t, sizeof t, &p, "\" (mira las que hay con: ls)\n");
        shell_emit(t, out_buf, max_out);
        return 1;
    }
    shell_copy(cd_antes, cwd, sizeof cd_antes);
    shell_cwd_pon(destino);
    if (!agent_dispatch_mode && !(destino[0] == '/' && destino[1] == 'u' && destino[2] == 's' && destino[8] == 0)) frec_anota(destino);   /* SOMA_657_ALIAS */
    if (!agent_dispatch_mode) { uint32_t L = 0; while (destino[L]) L++; (void)vfs_write("/etc/terminal_cwd.txt", destino, L); }   /* SOMA_667_SESION */
    char t[300], c[300]; uint32_t p = 0; tc_ruta_corta(destino, c, sizeof c);
    soma_str_put(t, sizeof t, &p, c); soma_str_put(t, sizeof t, &p, "\n");
    shell_emit(t, out_buf, max_out);
    return 1;
}

