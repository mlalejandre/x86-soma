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
                              case 'r': flags |= AL_RECURSIVO; break; default: break; }
            continue;
        }
        int glob = 0; for (uint32_t i = 0; tok[i]; i++) if (tok[i] == '*' || tok[i] == '?') glob = 1;
        if (npos == 0 && !glob) { shell_copy(carpeta, tok, sizeof carpeta); npos = 1; continue; }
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
    if (!ok) {
        char t[400]; uint32_t p = 0;
        soma_str_put(t, sizeof t, &p, "cd: no existe la carpeta \""); soma_str_put(t, sizeof t, &p, a); soma_str_put(t, sizeof t, &p, "\" (mira las que hay con: ls)\n");
        shell_emit(t, out_buf, max_out);
        return 1;
    }
    shell_copy(cd_antes, cwd, sizeof cd_antes);
    shell_cwd_pon(destino);
    char t[300], c[300]; uint32_t p = 0; tc_ruta_corta(destino, c, sizeof c);
    soma_str_put(t, sizeof t, &p, c); soma_str_put(t, sizeof t, &p, "\n");
    shell_emit(t, out_buf, max_out);
    return 1;
}

