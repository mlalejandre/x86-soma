/* SOMA_762_MOTOR_ARCHIVOS: el motor de copiar y mover (fop.c) sobre los discos de SOMA.
 * Rutas como las ve Archivos: las unidades exFAT (/usuario, /modelos/roms, /usb/<exFAT>) se leen y escriben por trozos; los USB FAT
 * se leen por trozos y no se escriben; RamFS (/tmp...) y los archivos cifrados (llavero y caja fuerte) se leen y escriben enteros
 * por vfs_read_alloc/vfs_write, que cifran y descifran; BIGFS va con el prefijo "/big" (como en el portapapeles). */
#include "fop_soma.h"
#include "fs.h"
#include "unidades.h"
#include "medios.h"
#include "fat.h"
#include "exfat.h"
#include "llavero.h"
#include "bigfs_glue.h"
#include "agent_policy.h"
#include "fm_edit.h"
#include "mem.h"
#include "thread.h"

enum { K_BIG, K_UNID, K_FAT, K_RAM };

struct fs_ctx {
    struct bigfs *big;
    /* escritura entera (RamFS y cifrados): se junta y se guarda en el ultimo trozo */
    char acu_ruta[FOP_RUTA]; char *acu; uint64_t acu_n, acu_cap;
    /* lectura entera (RamFS y cifrados) */
    char lee_ruta[FOP_RUTA]; char *lb; uint32_t lb_n;
    /* BIGFS: el inodo del ultimo archivo abierto */
    char ino_ruta[FOP_RUTA]; uint32_t ino;
};

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static void cpy(char *d, const char *s, uint32_t max) { uint32_t i = 0; for (; s[i] && i + 1 < max; i++) d[i] = s[i]; d[i] = 0; }
static void mcpy(void *d, const void *s, uint64_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; for (uint64_t i = 0; i < n; i++) a[i] = b[i]; }
static int empieza(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }

int fop_soma_es_big(const char *p) { return p && empieza(p, "/big") && (p[4] == 0 || p[4] == '/'); }
static const char *bp(const char *p) { return p[4] ? p + 4 : "/"; }
static int clase(const char *p)
{
    if (fop_soma_es_big(p)) return K_BIG;
    if (unid_ruta(p, 0) >= 0) return K_UNID;
    if (vfs_es_usb(p)) return K_FAT;
    return K_RAM;
}
static int cifrado(const char *p) { return (vfs_llv_ruta && vfs_llv_ruta(p)) || (vfs_llv_caja && vfs_llv_caja(p)); }
static int entero(const char *p) { int k = clase(p); return k == K_RAM || (k == K_UNID && cifrado(p)); }

int fop_soma_escribible(const char *p)
{
    if (!p) return 0;
    int k = clase(p);
    if (k == K_BIG) return 1;
    if (k == K_FAT) return 0;
    return usuario_ruta_escribible(p) || (fm_ed_es_roms(p) && fm_ed_ruta_ok(p));
}

static struct bigfs *big(struct fs_ctx *c) { if (!c->big) { int e = 0; c->big = bigfs_sys(&e); } return c->big; }
static void suelta_lectura(struct fs_ctx *c) { if (c->lb) kfree(c->lb); c->lb = 0; c->lb_n = 0; c->lee_ruta[0] = 0; }
static void suelta_acu(struct fs_ctx *c) { if (c->acu) kfree(c->acu); c->acu = 0; c->acu_n = c->acu_cap = 0; c->acu_ruta[0] = 0; }
static int carga(struct fs_ctx *c, const char *p)
{
    if (c->lb && igual(c->lee_ruta, p)) return 0;
    suelta_lectura(c);
    uint32_t n = 0; char *b = vfs_read_alloc(p, &n);
    if (!b) return -1;
    c->lb = b; c->lb_n = n; cpy(c->lee_ruta, p, sizeof c->lee_ruta);
    return 0;
}

/* RamFS: los nombres de todos los archivos ("a, b, c"), en el monton */
static char *ram_todos(void)
{
    uint32_t cap = 32768;
    char *b = (char *)kmalloc(cap);
    if (!b) return 0;
    int n = vfs_format_list_ext(1, 0, b, cap - 1);
    if (n < 0) n = 0;
    b[n] = 0;
    return b;
}
/* siguiente nombre de la lista de RamFS */
static int ram_sig(const char **pp, char *out, uint32_t max)
{
    const char *p = *pp;
    while (*p == ' ' || *p == ',') p++;
    if (!*p) { *pp = p; return 0; }
    uint32_t k = 0;
    while (*p && *p != ',') { if (k + 1 < max) out[k++] = *p; p++; }
    while (k && out[k - 1] == ' ') k--;
    out[k] = 0; *pp = p;
    return 1;
}
static const char *ram_inicio(const char *b) { const char *p = b; if (p[0] == 'A' && p[1] == 'r') { while (*p && *p != ':') p++; if (*p == ':') p++; } return p; }
/* 1 si hay algo de RamFS dentro de la carpeta `d` (sin contar `salvo`) */
static int ram_hay_dentro(const char *d, const char *salvo)
{
    char *b = ram_todos(); if (!b) return 0;
    const char *p = ram_inicio(b); char f[96]; uint32_t l = sl(d); int r = 0;
    while (!r && ram_sig(&p, f, sizeof f))
        if (empieza(f, d) && (l == 1 || f[l] == '/') && f[l + (l == 1 ? 0 : 1)] && !(salvo && igual(f, salvo))) r = 1;
    kfree(b);
    return r;
}

static void *o_reserva(void *c, uint32_t n) { (void)c; return kmalloc(n); }
static void o_libera(void *c, void *p) { (void)c; kfree(p); }

static int o_info(void *cv, const char *p, uint64_t *tam, int *dir)
{
    struct fs_ctx *c = (struct fs_ctx *)cv;
    *tam = 0; *dir = 0;
    switch (clase(p)) {
    case K_BIG: {
        struct bigfs *fs = big(c); uint32_t ino; struct bigfs_stat st;
        if (!fs) return -1;
        int t = bigfs_lookup(fs, bp(p), &ino);
        if (t < 0 || bigfs_stat(fs, ino, &st) < 0) return -1;
        *dir = t == (int)BIGFS_T_DIR; *tam = *dir ? 0 : st.size;
        return 0;
    }
    case K_UNID:
        if (unid_tam(p, tam, dir)) return -1;
        if (!*dir && cifrado(p)) { if (carga(c, p)) return -1; *tam = c->lb_n; }
        return 0;
    case K_FAT:
        if (!vfs_medios || !vfs_medios->tam) return -1;
        return vfs_medios->tam(p, tam, dir) ? -1 : 0;
    default: {
        int s = vfs_size(p);
        if (s >= 0) { *tam = (uint64_t)s; return 0; }
        if (igual(p, "/")) { *dir = 1; return 0; }
        if (ram_hay_dentro(p, 0)) { *dir = 1; return 0; }
        return -1;
    }
    }
}

/* anade un nombre a la lista de o_lista; devuelve la nueva posicion */
static uint32_t pon(char *out, uint32_t max, uint32_t pos, const char *n)
{
    uint32_t l = sl(n) + 1;
    if (out && pos + l <= max) mcpy(out + pos, n, l);
    return pos + l;
}
static int ya_esta(const char *out, uint32_t hasta, const char *n)
{
    for (uint32_t p = 0; p < hasta; p += sl(out + p) + 1) if (igual(out + p, n)) return 1;
    return 0;
}
static int o_lista(void *cv, const char *d, char *out, uint32_t max)
{
    struct fs_ctx *c = (struct fs_ctx *)cv;
    uint32_t pos = 0;
    switch (clase(d)) {
    case K_BIG: {
        struct bigfs *fs = big(c); uint32_t dir, cur = 0; struct bigfs_stat st;
        if (!fs || bigfs_lookup(fs, bp(d), &dir) != (int)BIGFS_T_DIR) return -1;
        while (bigfs_readdir(fs, dir, &cur, &st) == 1)
            if (!igual(st.name, ".") && !igual(st.name, "..")) pos = pon(out, max, pos, st.name);
        return (int)pos;
    }
    case K_UNID: {
        int total = 0;
        if (unid_listar(d, 0, 0, &total) < 0) return -1;
        if (total <= 0) return 0;
        struct exfat_dirent *e = (struct exfat_dirent *)kmalloc((size_t)(total + 4) * sizeof *e);
        if (!e) return -1;
        int n = unid_listar(d, e, total + 4, &total);
        for (int i = 0; i < n; i++) pos = pon(out, max, pos, e[i].name);
        kfree(e);
        return n < 0 ? -1 : (int)pos;
    }
    case K_FAT: {
        int total = 0;
        if (medios_fat_listar(d, 0, 0, &total) < 0) return -1;
        if (total <= 0) return 0;
        struct fat_dirent *e = (struct fat_dirent *)kmalloc((size_t)(total + 4) * sizeof *e);
        if (!e) return -1;
        int n = medios_fat_listar(d, e, total + 4, &total);
        for (int i = 0; i < n; i++) if (!igual(e[i].name, ".") && !igual(e[i].name, "..")) pos = pon(out, max, pos, e[i].name);
        kfree(e);
        return n < 0 ? -1 : (int)pos;
    }
    default: {
        char *b = ram_todos(); if (!b) return -1;
        const char *p = ram_inicio(b); char f[96], nom[96]; uint32_t l = sl(d);
        while (ram_sig(&p, f, sizeof f)) {
            const char *rel;
            if (l == 1) { if (f[0] != '/') continue; rel = f + 1; }
            else { if (!empieza(f, d) || f[l] != '/') continue; rel = f + l + 1; }
            uint32_t k = 0;
            while (rel[k] && rel[k] != '/' && k + 1 < sizeof nom) { nom[k] = rel[k]; k++; }
            nom[k] = 0;
            if (!k || igual(nom, ".dir")) continue;
            if (out && pos <= max && ya_esta(out, pos, nom)) continue;
            pos = pon(out, max, pos, nom);
        }
        kfree(b);
        return (int)pos;
    }
    }
}

static int o_lee(void *cv, const char *p, uint64_t off, void *buf, uint32_t n)
{
    struct fs_ctx *c = (struct fs_ctx *)cv;
    int k = clase(p);
    if (k == K_BIG) {
        struct bigfs *fs = big(c);
        if (!fs) return -1;
        if (!igual(c->ino_ruta, p)) {
            if (bigfs_lookup(fs, bp(p), &c->ino) != (int)BIGFS_T_FILE) return -1;
            cpy(c->ino_ruta, p, sizeof c->ino_ruta);
        }
        int64_t r = bigfs_read(fs, c->ino, off, buf, n);
        return r < 0 ? -1 : (int)r;
    }
    if (entero(p)) {
        if (carga(c, p)) return -1;
        if (off >= c->lb_n) return 0;
        if (n > c->lb_n - off) n = (uint32_t)(c->lb_n - off);
        mcpy(buf, c->lb + off, n);
        return (int)n;
    }
    if (k == K_UNID) return unid_leer(p, off, buf, n);
    return vfs_read_at(p, off, buf, n);
}

static int o_escribe(void *cv, const char *p, uint64_t off, const void *buf, uint32_t n, uint64_t total, int fin)
{
    struct fs_ctx *c = (struct fs_ctx *)cv;
    int k = clase(p);
    if (!fop_soma_escribible(p)) return -1;
    if (k == K_BIG) {
        struct bigfs *fs = big(c);
        if (!fs) return -1;
        if (off == 0) {
            uint32_t ino;
            if (bigfs_lookup(fs, bp(p), &ino) >= 0) bigfs_unlink(fs, bp(p));
            if (bigfs_create(fs, bp(p), &c->ino) != 0) return -1;
            cpy(c->ino_ruta, p, sizeof c->ino_ruta);
        } else if (!igual(c->ino_ruta, p)) return -1;
        return n == 0 || bigfs_write(fs, c->ino, off, buf, n) == (int64_t)n ? (int)n : -1;
    }
    if (entero(p)) {
        if (off == 0) {
            suelta_acu(c);
            if (k == K_RAM && (total > FS_FILE_MAX || sl(p) >= FS_NAME_MAX)) return -1;
            if (total > 0x7FFFFFFFull) return -1;
            c->acu = (char *)kmalloc((size_t)total + 1);
            if (!c->acu) return -1;
            c->acu_cap = total; cpy(c->acu_ruta, p, sizeof c->acu_ruta);
        }
        if (!c->acu || !igual(c->acu_ruta, p) || off != c->acu_n || c->acu_n + n > c->acu_cap) { suelta_acu(c); return -1; }
        mcpy(c->acu + c->acu_n, buf, n); c->acu_n += n;
        if (!fin) return (int)n;
        int r = vfs_write(p, c->acu, (uint32_t)c->acu_n);
        suelta_acu(c);
        return r < 0 ? -1 : (int)n;
    }
    if (k != K_UNID) return -1;
    if (off == 0) return unid_escribir(p, buf, n, 0) == 0 ? (int)n : -1;
    return unid_anadir(p, buf, n, 0) < 0 ? -1 : (int)n;
}

static int o_mkdir(void *cv, const char *p)
{
    struct fs_ctx *c = (struct fs_ctx *)cv;
    if (!fop_soma_escribible(p)) return -1;
    switch (clase(p)) {
    case K_BIG: return big(c) && bigfs_mkdir(big(c), bp(p)) == 0 ? 0 : -1;
    case K_UNID: return unid_mkdir(p, 0) == 0 ? 0 : -1;
    case K_RAM: {
        char m[FS_NAME_MAX + 8]; uint32_t l = sl(p);
        if (l + 5 >= FS_NAME_MAX) return -1;
        cpy(m, p, sizeof m); cpy(m + l, "/.dir", sizeof m - l);
        return vfs_write(m, "", 0) >= 0 ? 0 : -1;
    }
    default: return -1;
    }
}

static int o_borra(void *cv, const char *p, int dir)
{
    struct fs_ctx *c = (struct fs_ctx *)cv;
    if (c->acu && igual(c->acu_ruta, p)) suelta_acu(c);
    if (c->lb && igual(c->lee_ruta, p)) suelta_lectura(c);
    if (igual(c->ino_ruta, p)) c->ino_ruta[0] = 0;
    if (!fop_soma_escribible(p)) return -1;
    switch (clase(p)) {
    case K_BIG: { struct bigfs *fs = big(c); if (!fs) return -1; return (dir ? bigfs_rmdir(fs, bp(p)) : bigfs_unlink(fs, bp(p))) == 0 ? 0 : -1; }
    case K_UNID: return unid_borrar(p, 0) == 0 ? 0 : -1;
    case K_RAM: {
        if (!dir) return vfs_delete(p) == 0 ? 0 : (vfs_size(p) < 0 ? 0 : -1);
        char m[FS_NAME_MAX + 8]; uint32_t l = sl(p);
        if (l + 5 < FS_NAME_MAX) { cpy(m, p, sizeof m); cpy(m + l, "/.dir", sizeof m - l); }
        else m[0] = 0;
        if (ram_hay_dentro(p, m[0] ? m : 0)) return -1;
        if (m[0]) vfs_delete(m);
        return 0;
    }
    default: return -1;
    }
}

static int o_mismo(void *cv, const char *a, const char *b)
{
    (void)cv;
    int ka = clase(a), kb = clase(b);
    if (ka != kb) return 0;
    if (ka == K_BIG) return 1;
    if (ka == K_UNID) {
        const char *r;
        if (unid_ruta(a, &r) != unid_ruta(b, &r)) return 0;
        if (llv_en_caja(a) != llv_en_caja(b)) return 0;                  /* SOMA_585: a la caja o desde ella hay que cifrar o descifrar */
        return (vfs_llv_ruta && vfs_llv_ruta(a)) == (vfs_llv_ruta && vfs_llv_ruta(b));
    }
    return 0;                                                            /* RamFS: copiar y borrar (son pequenos) */
}

static int o_renombra(void *cv, const char *de, const char *a)
{
    struct fs_ctx *c = (struct fs_ctx *)cv;
    if (!fop_soma_escribible(de) || !fop_soma_escribible(a) || !o_mismo(cv, de, a)) return -1;
    if (c->lb && igual(c->lee_ruta, de)) suelta_lectura(c);
    if (clase(de) == K_BIG) { struct bigfs *fs = big(c); return fs && bigfs_rename(fs, bp(de), bp(a)) == 0 ? 0 : -1; }
    return unid_renombrar(de, a, 0) == 0 ? 0 : -1;
}

static int o_escribible(void *cv, const char *p) { (void)cv; return fop_soma_escribible(p); }
/* SOMA_764_ARRASTRAR: el mismo disco (para decidir si arrastrar mueve o copia): la misma unidad exFAT, RamFS o BIGFS */
int fop_soma_mismo_disco(const char *a, const char *b)
{
    if (!a || !b) return 0;
    int ka = clase(a), kb = clase(b);
    if (ka != kb || ka == K_FAT) return 0;
    if (ka == K_UNID) { const char *r; return unid_ruta(a, &r) == unid_ruta(b, &r); }
    return 1;
}
static void o_cede(void *cv) { (void)cv; thread_preempt_point(); }

int fop_soma_abre(struct fop_ops *o)
{
    struct fs_ctx *c = (struct fs_ctx *)kmalloc(sizeof *c);
    if (!c) return -1;
    uint8_t *z = (uint8_t *)c;
    for (uint32_t i = 0; i < sizeof *c; i++) z[i] = 0;
    o->ctx = c;
    o->reserva = o_reserva; o->libera = o_libera; o->info = o_info; o->lista = o_lista; o->lee = o_lee; o->escribe = o_escribe;
    o->mkdir = o_mkdir; o->borra = o_borra; o->renombra = o_renombra; o->mismo_vol = o_mismo; o->escribible = o_escribible;
    o->cede = o_cede;
    return 0;
}
void fop_soma_cierra(struct fop_ops *o)
{
    struct fs_ctx *c = (struct fs_ctx *)o->ctx;
    if (!c) return;
    suelta_lectura(c); suelta_acu(c);
    kfree(c);
    o->ctx = 0;
}
