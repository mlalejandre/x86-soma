/* SOMA_413_MINERO: ver minero_core.h. Pura (sin libc). */
#include "minero_core.h"

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t k = 0; while (s && s[k] && k + 1 < cap) { d[k] = s[k]; k++; } if (cap) d[k] = 0; }
static void cat(char *d, const char *s, uint32_t cap) { uint32_t k = sl(d); while (s && *s && k + 1 < cap) d[k++] = *s++; if (cap) d[k < cap ? k : cap - 1] = 0; }
static void cat_num(char *d, uint32_t cap, uint64_t v)
{
    char t[24]; int n = 0;
    do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v && n < 22);
    char r[24]; for (int i = 0; i < n; i++) r[i] = t[n - 1 - i]; r[n] = 0;
    cat(d, r, cap);
}
static void set0(void *p, uint32_t n) { uint8_t *b = p; while (n--) *b++ = 0; }
static void mcpy(void *d, const void *s, uint32_t n) { uint8_t *a = d; const uint8_t *b = s; while (n--) *a++ = *b++; }
static int igual(const void *a, const char *s, uint32_t n) { const uint8_t *p = a; for (uint32_t i = 0; i < n; i++) if (p[i] != (uint8_t)s[i]) return 0; return 1; }
static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

uint32_t mn_crc32(uint32_t c, const void *p, uint32_t n)
{
    static uint32_t t[256];
    if (!t[1]) for (uint32_t i = 0; i < 256u; i++) { uint32_t x = i; for (int k = 0; k < 8; k++) x = (x & 1u) ? 0xEDB88320u ^ (x >> 1) : x >> 1; t[i] = x; }
    const uint8_t *b = p; c = ~c;
    while (n--) c = t[(c ^ *b++) & 255u] ^ (c >> 8);
    return ~c;
}

const char *mn_error(int e)
{
    switch (e) {
    case MN_E_IO: return "error de lectura del disco";
    case MN_E_NOFS: return "no hay un sistema de archivos que SOMA sepa leer";
    case MN_E_UNSUP: return "no soportado (cifrado o comprimido de una forma que SOMA no lee)";
    case MN_E_NOENT: return "no existe";
    case MN_E_NOTDIR: return "no es una carpeta";
    case MN_E_ISDIR: return "es una carpeta";
    case MN_E_CORRUPT: return "datos danados";
    case MN_E_ARG: return "argumento no valido";
    case MN_E_NOMEM: return "sin memoria";
    case MN_E_CERRADO: return "cifrado: hace falta la clave";
    case MN_E_DESTINO: return "no se pudo escribir en el destino";
    case MN_E_SITIO: return "no cabe en el destino";
    case MN_E_CANCELA: return "cancelado";
    default: return e >= 0 ? "bien" : "error";
    }
}
const char *mn_tipo_nombre(int t)
{
    static const char *const n[] = { "?", "NTFS", "ext4", "FAT", "exFAT", "BitLocker", "LUKS", "LVM", "intercambio de Linux", "XFS",
                                      "Btrfs", "ReFS", "APFS", "HFS+" };
    return t >= 0 && t <= MN_HFS ? n[t] : "?";
}

/* ---------------------------------------------------------------- que hay en la particion */
int mn_detecta(const uint8_t *c, uint32_t n)
{
    if (!c || n < MN_CAB) return MN_NADA;
    if (igual(c + 3, "-FVE-FS-", 8)) return MN_BITLOCKER;
    if (igual(c, "LUKS\xba\xbe", 6)) return MN_LUKS;
    if (igual(c + 3, "NTFS    ", 8)) return MN_NTFS;
    if (igual(c + 3, "EXFAT   ", 8)) return MN_EXFAT;
    if (igual(c + 3, "ReFS", 4)) return MN_REFS;
    if (igual(c + 512, "LABELONE", 8)) return MN_LVM;
    if (igual(c + 4086, "SWAPSPACE2", 10) || igual(c + 4086, "SWAP-SPACE", 10)) return MN_SWAP;
    if (igual(c, "XFSB", 4)) return MN_XFS;
    if (igual(c + 32, "NXSB", 4)) return MN_APFS;
    if (ext4_detect(c + 1024)) return MN_EXT;
    if ((c[1024] == 'H' && (c[1025] == '+' || c[1025] == 'X'))) return MN_HFS;
    /* FAT: firma, salto, 512 bytes por sector, sectores por cluster potencia de 2, y "FAT" donde va (12/16 o 32) */
    if (c[510] == 0x55 && c[511] == 0xAA && (c[0] == 0xEB || c[0] == 0xE9) && rd16(c + 11) == 512u && c[13] && !(c[13] & (c[13] - 1u)) &&
        (igual(c + 0x36, "FAT", 3) || igual(c + 0x52, "FAT", 3)))
        return MN_FAT;
    return MN_NADA;
}

/* ---------------------------------------------------------------- abrir */
static int de_ntfs(int e) { return e == NTFS_E_NOENT ? MN_E_NOENT : e == NTFS_E_NOTDIR ? MN_E_NOTDIR : e == NTFS_E_ISDIR ? MN_E_ISDIR : e == NTFS_E_UNSUP ? MN_E_UNSUP : e == NTFS_E_NOMEM ? MN_E_NOMEM : e == NTFS_E_IO ? MN_E_IO : e == NTFS_E_NOFS ? MN_E_NOFS : MN_E_CORRUPT; }
static int de_ext(int e) { return e == EXT4_E_NOENT ? MN_E_NOENT : e == EXT4_E_NOTDIR ? MN_E_NOTDIR : e == EXT4_E_ISDIR ? MN_E_ISDIR : e == EXT4_E_UNSUP ? MN_E_UNSUP : e == EXT4_E_NOMEM ? MN_E_NOMEM : e == EXT4_E_IO ? MN_E_IO : e == EXT4_E_NOFS ? MN_E_NOFS : MN_E_CORRUPT; }
static int de_fat(int e) { return e == FAT_E_NOENT ? MN_E_NOENT : e == FAT_E_NOTDIR ? MN_E_NOTDIR : e == FAT_E_ISDIR ? MN_E_ISDIR : e == FAT_E_UNSUP ? MN_E_UNSUP : e == FAT_E_IO ? MN_E_IO : e == FAT_E_NOFAT ? MN_E_NOFS : MN_E_CORRUPT; }
static int de_xf(int e) { return e == EXFAT_E_NOENT ? MN_E_NOENT : e == EXFAT_E_NOTDIR ? MN_E_NOTDIR : e == EXFAT_E_ISDIR ? MN_E_ISDIR : e == EXFAT_E_UNSUP ? MN_E_UNSUP : e == EXFAT_E_IO ? MN_E_IO : e == EXFAT_E_NOFS ? MN_E_NOFS : MN_E_CORRUPT; }
/* SOMA_414_MINERO: un nombre que exFAT no admitiria ("a?b") no puede existir en un exFAT: se dice "no existe", no "datos danados" */
static int de_xf_414(int e) { return e == EXFAT_E_NAME ? MN_E_NOENT : de_xf(e); }
#define de_xf de_xf_414

static int lee_io(void *ctx, uint64_t lba, uint32_t n, void *buf)
{
    struct mn_vol *v = ctx;
    if (lba >= v->io.sectores || n > v->io.sectores - lba) return -1;
    return v->io.read(v->io.ctx, lba, n, buf);
}
static uint32_t ahora_dos(void) { return (uint32_t)((46u << 9 | 1u << 5 | 1u) << 16); }   /* exFAT solo lee: no se usa */

void mn_cierra(struct mn_vol *v)
{
    if (v->tipo == MN_NTFS) ntfs_unmount(&v->u.n);
    else if (v->tipo == MN_EXT) ext4_unmount(&v->u.e);
    else if (v->tipo == MN_EXFAT) exfat_umount(&v->u.x);
    v->tipo = MN_NADA;
}
int mn_abre(struct mn_vol *v, const struct mn_io *io)
{
    set0(v, sizeof *v);
    if (!io || !io->read || !io->alloc || !io->free || io->sectores < 8) return MN_E_ARG;
    v->io = *io;
    uint8_t *cab = io->alloc(MN_CAB);
    if (!cab) return MN_E_NOMEM;
    int r = 0;
    for (uint32_t s = 0; s < MN_CAB / 512u && !r; s++) r = lee_io(v, s, 1, cab + s * 512u);
    int t = r ? MN_NADA : mn_detecta(cab, MN_CAB);
    io->free(cab);
    if (r) return MN_E_IO;
    if (t == MN_BITLOCKER || t == MN_LUKS) return MN_E_CERRADO;
    if (t == MN_NTFS) {
        struct ntfs_io ni = { lee_io, v, io->alloc, io->free };
        r = ntfs_mount(&v->u.n, &ni);
        if (r) return de_ntfs(r);
        cpy(v->etiqueta, v->u.n.etiqueta, sizeof v->etiqueta);
        v->total = v->u.n.total_sectors * 512u;
    } else if (t == MN_EXT) {
        struct ext4_io ei = { lee_io, v, io->alloc, io->free };
        r = ext4_mount(&v->u.e, &ei);
        if (r) return de_ext(r);
        cpy(v->etiqueta, v->u.e.etiqueta, sizeof v->etiqueta);
        v->total = v->u.e.blocks * v->u.e.bs; v->libre = v->u.e.libres * v->u.e.bs;
        if (v->u.e.diario == EXT4_DIARIO_REPASADO) v->aviso |= MN_AVISO_DIARIO;
        if (v->u.e.diario == EXT4_DIARIO_PENDIENTE) v->aviso |= MN_AVISO_PENDIENTE;
    } else if (t == MN_FAT) {
        struct fat_io fi = { lee_io, v, io->sectores };
        r = fat_mount(&v->u.f, &fi);
        if (r) return de_fat(r);
        cpy(v->etiqueta, v->u.f.label, sizeof v->etiqueta);
        uint32_t k = sl(v->etiqueta); while (k && v->etiqueta[k - 1] == ' ') v->etiqueta[--k] = 0;
        if (!sl(v->etiqueta) || (k == 7 && igual(v->etiqueta, "NO NAME", 7))) v->etiqueta[0] = 0;
        v->total = (uint64_t)v->u.f.clusters * v->u.f.cluster_bytes;
    } else if (t == MN_EXFAT) {
        struct exfat_io xi = { lee_io, 0, v, io->alloc, io->free, ahora_dos };
        r = exfat_mount(&v->u.x, &xi, 0, io->sectores);
        if (r) return de_xf(r);
        cpy(v->etiqueta, v->u.x.label, sizeof v->etiqueta);
        v->total = (uint64_t)v->u.x.clusters * v->u.x.cluster_bytes; v->libre = (uint64_t)v->u.x.free_count * v->u.x.cluster_bytes;
    } else return t == MN_NADA ? MN_E_NOFS : MN_E_UNSUP;
    v->tipo = t;
    return 0;
}

/* ---------------------------------------------------------------- listar */
int64_t mn_dos_unix(uint32_t dos)
{
    uint32_t f = dos >> 16, h = dos & 0xFFFFu;
    int64_t a = 1980 + (f >> 9), m = (f >> 5) & 15u, d = f & 31u;
    if (m < 1 || m > 12 || d < 1) return 0;
    /* dias desde 1970 (algoritmo de los dias civiles) */
    int64_t y = a - (m <= 2), era = y / 400, yoe = y - era * 400, mp = (m + 9) % 12, doy = (153 * mp + 2) / 5 + d - 1;
    int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy, dias = era * 146097 + doe - 719468;
    return dias * 86400 + (int64_t)(h >> 11) * 3600 + (int64_t)((h >> 5) & 63u) * 60 + (int64_t)(h & 31u) * 2;
}
struct lst { int (*cb)(void *, const struct mn_ent *); void *u; int n, parar; };
static int lst_ntfs(void *uu, const struct ntfs_dirent *d)
{
    struct lst *L = uu; struct mn_ent e; set0(&e, sizeof e);
    cpy(e.nombre, d->name, sizeof e.nombre); e.tam = d->size; e.id = d->mref; e.mtime = d->mtime;
    e.carpeta = d->is_dir; e.enlace = d->is_link; e.oculto = (d->attr & 2u) != 0; e.sistema = (d->attr & 4u) != 0;
    L->n++; L->parar = L->cb(L->u, &e); return L->parar;
}
static int lst_ext(void *uu, const struct ext4_dirent *d)
{
    struct lst *L = uu; struct mn_ent e; set0(&e, sizeof e);
    cpy(e.nombre, d->name, sizeof e.nombre); e.tam = d->size; e.id = d->ino; e.mtime = d->mtime;
    e.carpeta = d->is_dir; e.enlace = d->is_link; e.especial = d->is_special; e.danado = d->danado; e.oculto = d->name[0] == '.';
    L->n++; L->parar = L->cb(L->u, &e); return L->parar;
}
#define MN_DIR_MAX 32768                       /* entradas de una carpeta FAT/exFAT que se ven */
int mn_lista(struct mn_vol *v, const char *ruta, int (*cb)(void *u, const struct mn_ent *e), void *u)
{
    struct lst L = { cb, u, 0, 0 };
    const char *r = ruta ? ruta : "";
    if (v->tipo == MN_NTFS) { int k = ntfs_list(&v->u.n, r, 0, lst_ntfs, &L); return k < 0 ? de_ntfs(k) : L.n; }
    if (v->tipo == MN_EXT) { int k = ext4_list(&v->u.e, r, lst_ext, &L); return k < 0 ? de_ext(k) : L.n; }
    if (v->tipo != MN_FAT && v->tipo != MN_EXFAT) return MN_E_ARG;
    int total = 0, k;
    if (v->tipo == MN_FAT) {
        struct fat_dirent una; k = fat_readdir(&v->u.f, r, &una, 1, &total);
        if (k < 0) return de_fat(k);
        if (total > MN_DIR_MAX) total = MN_DIR_MAX;
        struct fat_dirent *t = total ? v->io.alloc((uint32_t)total * (uint32_t)sizeof *t) : 0;
        if (total && !t) return MN_E_NOMEM;
        k = total ? fat_readdir(&v->u.f, r, t, total, &total) : 0;
        for (int i = 0; i < k && !L.parar; i++) {
            struct mn_ent e; set0(&e, sizeof e);
            cpy(e.nombre, t[i].name, sizeof e.nombre); e.tam = t[i].size; e.id = t[i].cluster;
            e.mtime = mn_dos_unix((uint32_t)t[i].date << 16 | t[i].time); e.carpeta = t[i].is_dir;
            e.oculto = (t[i].attr & 2u) != 0; e.sistema = (t[i].attr & 4u) != 0;
            L.n++; L.parar = cb(u, &e);
        }
        if (t) v->io.free(t);
        return k < 0 ? de_fat(k) : L.n;
    }
    struct exfat_dirent una; k = exfat_readdir(&v->u.x, r, &una, 1, &total);
    if (k < 0) return de_xf(k);
    if (total > MN_DIR_MAX) total = MN_DIR_MAX;
    struct exfat_dirent *t = total ? v->io.alloc((uint32_t)total * (uint32_t)sizeof *t) : 0;
    if (total && !t) return MN_E_NOMEM;
    k = total ? exfat_readdir(&v->u.x, r, t, total, &total) : 0;
    for (int i = 0; i < k && !L.parar; i++) {
        struct mn_ent e; set0(&e, sizeof e);
        cpy(e.nombre, t[i].name, sizeof e.nombre); e.tam = t[i].size; e.id = t[i].first_cluster;
        e.mtime = mn_dos_unix(t[i].mtime); e.carpeta = t[i].is_dir; e.oculto = (t[i].attr & 2u) != 0; e.sistema = (t[i].attr & 4u) != 0;
        L.n++; L.parar = cb(u, &e);
    }
    if (t) v->io.free(t);
    return k < 0 ? de_xf(k) : L.n;
}
int mn_stat(struct mn_vol *v, const char *ruta, struct mn_ent *e)
{
    const char *r = ruta ? ruta : "";
    set0(e, sizeof *e);
    int raiz = 1; for (const char *p = r; *p; p++) if (*p != '/') raiz = 0;
    if (raiz) { e->carpeta = 1; return 0; }
    if (v->tipo == MN_NTFS) {
        struct ntfs_dirent d; int k = ntfs_stat(&v->u.n, r, &d); if (k) return de_ntfs(k);
        cpy(e->nombre, d.name, sizeof e->nombre); e->tam = d.size; e->id = d.mref; e->mtime = d.mtime; e->carpeta = d.is_dir; e->enlace = d.is_link;
        e->oculto = (d.attr & 2u) != 0; e->sistema = (d.attr & 4u) != 0;
        return 0;
    }
    if (v->tipo == MN_EXT) {
        struct ext4_dirent d; int k = ext4_stat(&v->u.e, r, &d); if (k) return de_ext(k);
        cpy(e->nombre, d.name, sizeof e->nombre); e->tam = d.size; e->id = d.ino; e->mtime = d.mtime; e->carpeta = d.is_dir; e->enlace = d.is_link;
        e->especial = d.is_special; e->oculto = d.name[0] == '.';
        return 0;
    }
    if (v->tipo == MN_FAT) {
        struct fat_dirent d; int k = fat_stat(&v->u.f, r, &d); if (k) return de_fat(k);
        cpy(e->nombre, d.name, sizeof e->nombre); e->tam = d.size; e->id = d.cluster; e->mtime = mn_dos_unix((uint32_t)d.date << 16 | d.time);
        e->carpeta = d.is_dir; e->oculto = (d.attr & 2u) != 0; e->sistema = (d.attr & 4u) != 0;
        return 0;
    }
    if (v->tipo == MN_EXFAT) {
        struct exfat_dirent d; int k = exfat_stat(&v->u.x, r, &d); if (k) return de_xf(k);
        cpy(e->nombre, d.name, sizeof e->nombre); e->tam = d.size; e->id = d.first_cluster; e->mtime = mn_dos_unix(d.mtime);
        e->carpeta = d.is_dir; e->oculto = (d.attr & 2u) != 0; e->sistema = (d.attr & 4u) != 0;
        return 0;
    }
    return MN_E_ARG;
}

/* ---------------------------------------------------------------- leer */
/* FAT: el siguiente cluster de la cadena (fat_read recorre la cadena desde el principio en cada llamada: con trozos de 1 MiB de
 * un archivo de 4 GiB serian millones de saltos; aqui se sigue con un cursor). Devuelve 0 al final o si esta roto. */
static uint32_t fat_sig(struct mn_vol *v, uint32_t cl)
{
    struct fat_vol *f = &v->u.f;
    if (cl < 2 || cl >= f->clusters + 2u) return 0;
    uint32_t off = f->type == 32 ? cl * 4u : f->type == 16 ? cl * 2u : cl + cl / 2u;
    uint32_t s = off / 512u, o = off % 512u;
    if (s >= f->fat_sectors) return 0;
    uint8_t *b = v->fat_b;                                             /* dos sectores de la FAT (una entrada de FAT12 puede cruzar) */
    if (v->fat_bs != s + 1u) {
        if (lee_io(v, f->part_lba + f->fat_lba + s, 1, b)) { v->fat_bs = 0; return 0; }
        if (s + 1u < f->fat_sectors) { if (lee_io(v, f->part_lba + f->fat_lba + s + 1u, 1, b + 512)) { v->fat_bs = 0; return 0; } }
        else set0(b + 512, 512);
        v->fat_bs = s + 1u;
    }
    uint32_t x;
    if (f->type == 32) { x = rd32(b + o) & 0x0FFFFFFFu; if (x >= 0x0FFFFFF7u) return 0; }
    else if (f->type == 16) { x = rd16(b + o); if (x >= 0xFFF7u) return 0; }
    else { x = rd16(b + o); x = (cl & 1u) ? x >> 4 : x & 0xFFFu; if (x >= 0xFF7u) return 0; }
    return x >= 2u && x < f->clusters + 2u ? x : 0;
}
int mn_abre_arch(struct mn_vol *v, const char *ruta, struct mn_arch *a)
{
    set0(a, sizeof *a);
    int r = mn_stat(v, ruta, &a->e);
    if (r) return r;
    if (a->e.carpeta) return MN_E_ISDIR;
    cpy(a->ruta, ruta, sizeof a->ruta);
    if (v->tipo == MN_EXFAT) { r = exfat_open(&v->u.x, ruta, &a->xf); if (r) return de_xf(r); }
    if (v->tipo == MN_FAT) { a->fat_cl = (uint32_t)a->e.id; a->fat_idx = 0; }
    return 0;
}
int64_t mn_lee(struct mn_vol *v, struct mn_arch *a, uint64_t off, void *buf, uint32_t n)
{
    if (off >= a->e.tam) return 0;
    if (n > a->e.tam - off) n = (uint32_t)(a->e.tam - off);
    if (!n) return 0;
    if (v->tipo == MN_NTFS) { int64_t k = ntfs_read_mref(&v->u.n, a->e.id, off, buf, n); return k < 0 ? de_ntfs((int)k) : k; }
    if (v->tipo == MN_EXT) { int64_t k = ext4_read_ino(&v->u.e, (uint32_t)a->e.id, off, buf, n); return k < 0 ? de_ext((int)k) : k; }
    if (v->tipo == MN_EXFAT) { int k = exfat_pread(&v->u.x, &a->xf, off, buf, n); return k < 0 ? de_xf(k) : k; }
    if (v->tipo != MN_FAT) return MN_E_ARG;
    struct fat_vol *f = &v->u.f;
    uint32_t cb = f->cluster_bytes; if (!cb) return MN_E_CORRUPT;
    uint32_t quiero = (uint32_t)(off / cb);
    if (quiero < a->fat_idx || !a->fat_cl) { a->fat_cl = (uint32_t)a->e.id; a->fat_idx = 0; }   /* hacia atras: desde el principio */
    while (a->fat_idx < quiero) {
        uint32_t s = fat_sig(v, a->fat_cl);
        if (!s) return MN_E_CORRUPT;
        a->fat_cl = s; a->fat_idx++;
    }
    uint8_t *o = buf; uint32_t hecho = 0;
    while (hecho < n) {
        uint64_t pos = off + hecho; uint32_t dentro = (uint32_t)(pos % cb);
        if (a->fat_cl < 2u || a->fat_cl >= f->clusters + 2u) return hecho ? (int64_t)hecho : MN_E_CORRUPT;
        /* clusters seguidos en el disco: una sola lectura */
        uint32_t seguidos = 1, cl = a->fat_cl;
        uint32_t falta = n - hecho, cabe = cb - dentro;
        while (cabe < falta && seguidos < 64u) { uint32_t s = fat_sig(v, cl); if (s != cl + 1u) break; cl = s; seguidos++; cabe += cb; }
        uint32_t k = cabe < falta ? cabe : falta;
        uint64_t lba = f->part_lba + f->data_lba + (uint64_t)(a->fat_cl - 2u) * f->spc;
        uint64_t s0 = lba + dentro / 512u; uint32_t o0 = dentro % 512u;
        if (o0 == 0 && k % 512u == 0) {
            for (uint32_t q = 0; q < k / 512u;) { uint32_t m = k / 512u - q > 128u ? 128u : k / 512u - q; if (lee_io(v, s0 + q, m, o + hecho + q * 512u)) return MN_E_IO; q += m; }
        } else {
            uint8_t sb[512];
            for (uint32_t q = 0; q < k;) {
                uint64_t s = s0 + (o0 + q) / 512u; uint32_t ds = (o0 + q) % 512u, t = 512u - ds; if (t > k - q) t = k - q;
                if (lee_io(v, s, 1, sb)) return MN_E_IO;
                mcpy(o + hecho + q, sb + ds, t); q += t;
            }
        }
        hecho += k;
        /* avanzar el cursor hasta el cluster que contiene off + hecho */
        uint32_t nuevo = (uint32_t)((off + hecho) / cb);
        while (a->fat_idx < nuevo) {
            uint32_t s = fat_sig(v, a->fat_cl);
            if (!s) { a->fat_cl = 0; return hecho; }                      /* fin de la cadena (al final del archivo, normal) */
            a->fat_cl = s; a->fat_idx++;
        }
    }
    return hecho;
}

/* ---------------------------------------------------------------- nombres en el destino (exFAT) */
static int reservado(const char *n)
{
    static const char *const r[] = { "CON", "PRN", "AUX", "NUL", 0 };
    char b[5]; uint32_t k = 0;
    while (n[k] && n[k] != '.' && k < 4) { char c = n[k]; b[k] = (c >= 'a' && c <= 'z') ? (char)(c - 32) : c; k++; }
    if (n[k] && n[k] != '.') return 0;
    b[k] = 0;
    for (int i = 0; r[i]; i++) if (sl(b) == 3 && igual(b, r[i], 3)) return 1;
    if (k == 4 && (igual(b, "COM", 3) || igual(b, "LPT", 3)) && b[3] >= '1' && b[3] <= '9') return 1;
    return 0;
}
int mn_nombre_seguro(const char *in, char *out, uint32_t cap)
{
    uint32_t k = 0, cp = 0; int cambio = 0;
    if (cap < 8) { if (cap) out[0] = 0; return 1; }
    if (reservado(in)) { out[k++] = '_'; cambio = 1; }
    /* hasta 255 caracteres (exFAT); se corta por caracter UTF-8 entero */
    for (uint32_t i = 0; in[i];) {
        uint8_t c = (uint8_t)in[i]; uint32_t l = c < 0x80u ? 1u : (c >> 5) == 6u ? 2u : (c >> 4) == 14u ? 3u : (c >> 3) == 30u ? 4u : 1u;
        int valido = 1;
        for (uint32_t j = 1; j < l; j++) if (((uint8_t)in[i + j] >> 6) != 2u) { valido = 0; break; }
        if (!valido || (l == 1 && c >= 0x80u)) { l = 1; c = '_'; cambio = 1; }
        if (cp + (l == 4 ? 2u : 1u) > 255u || k + l + 1 > cap) { cambio = 1; break; }
        if (l == 1) {
            char x = (char)c;
            if (c < 32u || x == '"' || x == '*' || x == '/' || x == ':' || x == '<' || x == '>' || x == '?' || x == '\\' || x == '|') { x = '_'; cambio = 1; }
            out[k++] = x;
        } else for (uint32_t j = 0; j < l; j++) out[k++] = in[i + j];
        cp += l == 4 ? 2u : 1u; i += valido ? l : 1u;
    }
    while (k && (out[k - 1] == ' ' || out[k - 1] == '.')) { out[k - 1] = '_'; cambio = 1; break; }
    if (!k) { out[k++] = '_'; cambio = 1; }
    out[k] = 0;
    return cambio;
}
int mn_nombre_libre(const struct mn_dest *d, const char *carpeta, const char *nombre, char *ruta, uint32_t cap)
{
    cpy(ruta, carpeta, cap); cat(ruta, "/", cap); cat(ruta, nombre, cap);
    if (!d->existe(d->u, ruta)) return 0;
    /* "nombre (2).ext": la extension es lo que va detras del ultimo punto (si no es el primer caracter) */
    uint32_t n = sl(nombre), p = n;
    for (uint32_t i = n; i > 1; i--) if (nombre[i - 1] == '.') { p = i - 1; break; }
    for (uint32_t k = 2; k < 10000u; k++) {
        cpy(ruta, carpeta, cap); cat(ruta, "/", cap);
        uint32_t b = sl(ruta);
        for (uint32_t i = 0; i < p && b + 1 < cap; i++) ruta[b++] = nombre[i];
        ruta[b] = 0;
        cat(ruta, " (", cap); cat_num(ruta, cap, k); cat(ruta, ")", cap); cat(ruta, nombre + p, cap);
        if (!d->existe(d->u, ruta)) return 1;
    }
    return -1;
}

/* ---------------------------------------------------------------- copiar */
static void apunta(struct mn_copia *c, const char *a, const char *b, const char *z)
{
    if (!c->log || !c->log_cap) return;
    const char *p[3] = { a, b, z };
    for (int i = 0; i < 3; i++) for (const char *s = p[i]; s && *s && c->log_n + 2 < c->log_cap; s++) c->log[c->log_n++] = *s;
    if (c->log_n + 1 < c->log_cap) c->log[c->log_n++] = '\n';
    c->log[c->log_n] = 0;
}
static void une(char *o, uint32_t cap, const char *a, const char *b)
{
    cpy(o, a, cap);
    uint32_t k = sl(o);
    if (!k || o[k - 1] != '/') cat(o, "/", cap);
    cat(o, b, cap);
}
static const char *base_de(const char *ruta)
{
    const char *b = ruta;
    for (const char *p = ruta; *p; p++) if (*p == '/' && p[1]) b = p + 1;
    return b;
}

/* un archivo: ruta (origen) -> dst (ruta completa en el destino, ya libre) */
static int copia_arch2(struct mn_copia *c, const char *ruta, const char *dst, struct mn_arch *pa);
static int copia_arch(struct mn_copia *c, const char *ruta, const char *dst)
{
    struct mn_arch *pa = c->v->io.alloc((uint32_t)sizeof *pa);
    if (!pa) { apunta(c, "PARADO ", ruta, ": sin memoria"); return MN_E_NOMEM; }
    int r = copia_arch2(c, ruta, dst, pa);
    c->v->io.free(pa);
    return r;
}
static int copia_arch2(struct mn_copia *c, const char *ruta, const char *dst, struct mn_arch *pa)
{
    cpy(c->actual, ruta, sizeof c->actual);
    int r = mn_abre_arch(c->v, ruta, pa);
    if (r) { c->errores++; apunta(c, "ERROR ", ruta, r == MN_E_UNSUP ? ": no se puede leer (cifrado con EFS o fscrypt)" : ": no se pudo abrir"); return 0; }
    uint64_t libre = c->d->libre ? c->d->libre(c->d->u) : 0;
    if (c->d->libre && libre && pa->e.tam + 65536u > libre) { apunta(c, "PARADO ", ruta, ": no cabe en el destino"); return MN_E_SITIO; }
    if (c->d->escribe(c->d->u, dst, 0, 0, 1)) { apunta(c, "PARADO ", dst, ": no se pudo crear en el destino"); return MN_E_DESTINO; }
    uint32_t crc = 0; uint64_t off = 0, ceros = 0; int malo = 0;
    while (off < pa->e.tam) {
        if (c->cancelar) { if (c->d->borra) (void)c->d->borra(c->d->u, dst); apunta(c, "CANCELADO ", ruta, ""); return MN_E_CANCELA; }
        uint32_t n = c->buf_tam;
        if ((uint64_t)n > pa->e.tam - off) n = (uint32_t)(pa->e.tam - off);
        int64_t k = mn_lee(c->v, pa, off, c->buf, n);
        if (k == MN_E_IO) {                                            /* sectores malos: de 4 KiB en 4 KiB, lo ilegible a ceros */
            for (uint32_t q = 0; q < n; q += 4096u) {
                uint32_t t = n - q < 4096u ? n - q : 4096u;
                if (mn_lee(c->v, pa, off + q, c->buf + q, t) == (int64_t)t) continue;
                for (uint32_t z = 0; z < t; z += 512u) {               /* y de sector en sector: solo se pierde lo que de verdad no se lee */
                    uint32_t u = t - z < 512u ? t - z : 512u;
                    if (mn_lee(c->v, pa, off + q + z, c->buf + q + z, u) != (int64_t)u) { set0(c->buf + q + z, u); ceros += u; }
                }
            }
            k = n;
        } else if (k <= 0) { malo = 1; break; }
        if (c->d->escribe(c->d->u, dst, c->buf, (uint32_t)k, 0)) {
            if (c->d->borra) (void)c->d->borra(c->d->u, dst);
            apunta(c, "PARADO ", dst, ": fallo al escribir en el destino (lleno o desconectado?)"); return MN_E_DESTINO;
        }
        crc = mn_crc32(crc, c->buf, (uint32_t)k);
        off += (uint64_t)k; c->bytes_hechos += (uint64_t)k;
    }
    if (malo) {
        c->errores++; c->bytes_hechos += pa->e.tam - off;
        if (c->d->borra) (void)c->d->borra(c->d->u, dst);
        apunta(c, "ERROR ", ruta, ": datos danados, no se pudo leer entero (no se copia)"); return 0;
    }
    if (ceros) {
        c->parciales++; c->ilegibles += ceros;
        char t[96]; t[0] = 0; cat(t, ": copiado con ", sizeof t); cat_num(t, sizeof t, (ceros + 1023u) / 1024u); cat(t, " KiB ilegibles rellenos con ceros", sizeof t);
        apunta(c, "PARCIAL ", ruta, t);
    }
    if (c->verificar && c->d->lee) {                                   /* leerlo otra vez del destino */
        uint32_t c2 = 0; uint64_t o2 = 0; int ok = 1;
        while (o2 < pa->e.tam) {
            uint32_t n = c->buf_tam; if ((uint64_t)n > pa->e.tam - o2) n = (uint32_t)(pa->e.tam - o2);
            int64_t k = c->d->lee(c->d->u, dst, o2, c->vbuf ? c->vbuf : c->buf, n);
            if (k <= 0) { ok = 0; break; }
            c2 = mn_crc32(c2, c->vbuf ? c->vbuf : c->buf, (uint32_t)k); o2 += (uint64_t)k;
        }
        if (!ok || c2 != crc) { c->errores++; apunta(c, "ERROR ", dst, ": la copia no es igual al original (verificacion)"); return 0; }
        c->verificados++;
    }
    if (c->d->fecha && pa->e.mtime > 0) (void)c->d->fecha(c->d->u, dst, pa->e.mtime, c->v->tipo == MN_NTFS || c->v->tipo == MN_EXT);   /* SOMA_419_MINERO */
    c->arch_hechos++;
    return 0;
}
static int copia_rec(struct mn_copia *c, const char *ruta, const char *dst_carpeta, int nivel);
struct copia_u { struct mn_copia *c; const char *ruta, *dst; int nivel, r; };
/* las entradas de una carpeta se guardan primero (copiar mientras se lista reutilizaria los buferes del lector) */
struct hijo { char nombre[MN_NOMBRE]; uint64_t tam; uint8_t carpeta, enlace, especial; };
struct hijos { struct hijo *h; uint32_t n, cap; struct mn_copia *c; };
static int junta(void *uu, const struct mn_ent *e)
{
    struct hijos *H = uu;
    if (H->n == H->cap) {
        uint32_t nc = H->cap ? H->cap * 2u : 64u;
        struct hijo *x = H->c->v->io.alloc(nc * (uint32_t)sizeof *x);
        if (!x) return 1;
        for (uint32_t i = 0; i < H->n; i++) x[i] = H->h[i];
        if (H->h) H->c->v->io.free(H->h);
        H->h = x; H->cap = nc;
    }
    struct hijo *t = &H->h[H->n++];
    cpy(t->nombre, e->nombre, sizeof t->nombre); t->tam = e->tam; t->carpeta = e->carpeta; t->enlace = e->enlace; t->especial = e->especial;
    return 0;
}
/* contar: tambien se junta la carpeta antes de bajar (listar dentro de otro listado reutilizaria los buferes del lector) */
static int cuenta_rec(struct mn_copia *c, const char *ruta, int nivel)
{
    if (nivel > 64 || c->cancelar) return 0;
    struct hijos H = { 0, 0, 0, c };
    int r = mn_lista(c->v, ruta, junta, &H);
    if (r < 0) { if (H.h) c->v->io.free(H.h); return r; }
    char *sub = c->v->io.alloc(MN_RUTA);
    for (uint32_t i = 0; sub && i < H.n; i++) {
        struct hijo *h = &H.h[i];
        if (h->carpeta) { une(sub, MN_RUTA, ruta, h->nombre); (void)cuenta_rec(c, sub, nivel + 1); }
        else if (!h->enlace && !h->especial) { c->arch_total++; c->bytes_total += h->tam; }
    }
    if (sub) c->v->io.free(sub);
    if (H.h) c->v->io.free(H.h);
    return sub ? 0 : MN_E_NOMEM;
}
int mn_copia_cuenta(struct mn_copia *c, const char *ruta)
{
    struct mn_ent e;
    int r = mn_stat(c->v, ruta, &e);
    if (r) return r;
    if (!e.carpeta) { if (!e.enlace && !e.especial) { c->arch_total++; c->bytes_total += e.tam; } return 0; }
    return cuenta_rec(c, ruta, 0);
}
static int copia_rec(struct mn_copia *c, const char *ruta, const char *dst_carpeta, int nivel)
{
    if (nivel > 64) { c->errores++; apunta(c, "ERROR ", ruta, ": demasiado hondo (mas de 64 carpetas)"); return 0; }
    struct hijos H = { 0, 0, 0, c };
    int r = mn_lista(c->v, ruta, junta, &H);
    if (r < 0) { c->errores++; apunta(c, "ERROR ", ruta, ": no se pudo leer la carpeta"); if (H.h) c->v->io.free(H.h); return 0; }
    int fin = 0;
    char *src = c->v->io.alloc(MN_RUTA), *dst = c->v->io.alloc(MN_RUTA), *seg = c->v->io.alloc(MN_NOMBRE);
    if (!src || !dst || !seg) fin = MN_E_NOMEM;
    for (uint32_t i = 0; i < H.n && !fin; i++) {
        struct hijo *h = &H.h[i];
        une(src, MN_RUTA, ruta, h->nombre);
        if (h->enlace || h->especial) { c->saltados++; apunta(c, "SALTADO ", src, h->enlace ? ": enlace simbolico (no se sigue)" : ": archivo especial (dispositivo, tuberia...)"); continue; }
        if (mn_nombre_seguro(h->nombre, seg, MN_NOMBRE)) { c->renombrados++; apunta(c, "RENOMBRADO ", src, ""); }
        int ren = mn_nombre_libre(c->d, dst_carpeta, seg, dst, MN_RUTA);
        if (ren < 0) { c->errores++; apunta(c, "ERROR ", src, ": no hay nombre libre en el destino"); continue; }
        if (ren) c->renombrados++;
        if (ren) apunta(c, "RENOMBRADO ", src, ": en el destino ya habia uno con ese nombre (o que solo cambia en mayusculas, y exFAT no las distingue)");
        if (ren || sl(seg) != sl(h->nombre) || !igual(seg, h->nombre, sl(seg))) apunta(c, "    queda como ", dst, "");
        if (sl(src) + 2 >= MN_RUTA || sl(dst) + 2 >= MN_RUTA) { c->errores++; apunta(c, "ERROR ", src, ": la ruta es demasiado larga"); continue; }
        if (h->carpeta) {
            if (c->d->mkdir(c->d->u, dst)) { apunta(c, "PARADO ", dst, ": no se pudo crear la carpeta en el destino"); fin = MN_E_DESTINO; break; }
            c->carpetas++;
            fin = copia_rec(c, src, dst, nivel + 1);
        } else fin = copia_arch(c, src, dst);
    }
    if (src) c->v->io.free(src);
    if (dst) c->v->io.free(dst);
    if (seg) c->v->io.free(seg);
    if (H.h) c->v->io.free(H.h);
    return fin;
}
static int copia_raiz(struct mn_copia *c, const char *ruta, const struct mn_ent *pe, char *seg, char *dst);
int mn_copia(struct mn_copia *c, const char *ruta)
{
    if (!c->v || !c->d || !c->buf || c->buf_tam < 4096u || (c->buf_tam & 4095u)) return MN_E_ARG;
    struct mn_ent e;
    int r = mn_stat(c->v, ruta, &e);
    if (r) { c->errores++; apunta(c, "ERROR ", ruta, ": no existe"); return r; }
    if (c->d->mkdir(c->d->u, c->destino)) { apunta(c, "PARADO ", c->destino, ": no se pudo crear la carpeta en el destino"); return MN_E_DESTINO; }
    char *seg = c->v->io.alloc(MN_NOMBRE), *dst = c->v->io.alloc(MN_RUTA);
    if (!seg || !dst) { if (seg) c->v->io.free(seg); if (dst) c->v->io.free(dst); return MN_E_NOMEM; }
    r = copia_raiz(c, ruta, &e, seg, dst);
    c->v->io.free(seg); c->v->io.free(dst);
    return r;
}
static int copia_raiz(struct mn_copia *c, const char *ruta, const struct mn_ent *pe, char *seg, char *dst)
{
    struct mn_ent e = *pe;
    const char *nom = base_de(ruta);
    int raiz = 1; for (const char *p = ruta; *p; p++) if (*p != '/') raiz = 0;
    if (raiz) { if (!e.carpeta) return MN_E_ARG; return copia_rec(c, ruta, c->destino, 0); }   /* todo el volumen: dentro de destino */
    if (e.enlace || e.especial) { c->saltados++; apunta(c, "SALTADO ", ruta, ": enlace o archivo especial"); return 0; }
    if (mn_nombre_seguro(nom, seg, MN_NOMBRE)) { c->renombrados++; apunta(c, "RENOMBRADO ", ruta, ""); }
    int ren = mn_nombre_libre(c->d, c->destino, seg, dst, MN_RUTA);
    if (ren < 0) return MN_E_DESTINO;
    if (ren) c->renombrados++;
    if (ren) apunta(c, "RENOMBRADO ", ruta, ": en el destino ya habia uno con ese nombre");
    if (ren || sl(seg) != sl(nom) || !igual(seg, nom, sl(seg))) apunta(c, "    queda como ", dst, "");
    if (!e.carpeta) return copia_arch(c, ruta, dst);
    if (c->d->mkdir(c->d->u, dst)) return MN_E_DESTINO;
    c->carpetas++;
    return copia_rec(c, ruta, dst, 1);
}
void mn_copia_informe(struct mn_copia *c)
{
    char t[400]; t[0] = 0;
    cat(t, "-- ", sizeof t); cat_num(t, sizeof t, c->arch_hechos); cat(t, " de ", sizeof t); cat_num(t, sizeof t, c->arch_total);
    cat(t, " archivos copiados (", sizeof t); cat_num(t, sizeof t, c->bytes_hechos / 1048576u); cat(t, " MiB), ", sizeof t);
    cat_num(t, sizeof t, c->carpetas); cat(t, " carpetas, ", sizeof t); cat_num(t, sizeof t, c->verificados); cat(t, " verificados, ", sizeof t);
    cat_num(t, sizeof t, c->errores); cat(t, " errores, ", sizeof t); cat_num(t, sizeof t, c->parciales); cat(t, " con sectores ilegibles, ", sizeof t);
    cat_num(t, sizeof t, c->saltados); cat(t, " saltados, ", sizeof t); cat_num(t, sizeof t, c->renombrados); cat(t, " renombrados", sizeof t);
    apunta(c, t, "", "");
}

/* SOMA_419_MINERO: segundos desde 1970 a fecha y hora DOS (la cuenta inversa de mn_dos_unix) */
uint32_t mn_unix_dos(int64_t t)
{
    if (t < 315532800) t = 315532800;                                    /* 1980-01-01 */
    int64_t dias = t / 86400, s = t % 86400;
    int64_t z = dias + 719468, era = z / 146097, doe = z - era * 146097, yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t y = yoe + era * 400, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    int64_t d = doy - (153 * mp + 2) / 5 + 1, m = mp < 10 ? mp + 3 : mp - 9;
    if (m <= 2) y++;
    if (y > 2107) return 0xFF9FBF7Du;                                   /* 2107-12-31 23:59:58 */
    return (uint32_t)((y - 1980) << 25 | m << 21 | d << 16 | (s / 3600) << 11 | (s / 60 % 60) << 5 | (s % 60) / 2);
}
