/* SOMA_409_EXT4: ext2/ext3/ext4 de solo lectura. Ver ext4.h. */
#include "ext4.h"

#define S_TIPO   0xF000u
#define S_DIR    0x4000u
#define S_REG    0x8000u
#define S_LNK    0xA000u
#define FL_ENCRYPT 0x800u
#define FL_EXTENTS 0x80000u
#define FL_INLINE  0x10000000u
#define IC_HAS_JOURNAL 0x4u
#define IC_SPARSE2     0x200u
#define II_COMPRESSION 0x1u
#define II_FILETYPE    0x2u
#define II_RECOVER     0x4u
#define II_JOURNAL_DEV 0x8u
#define II_META_BG     0x10u
#define II_64BIT       0x80u
#define II_DIRDATA     0x1000u
#define II_LARGEDIR    0x4000u
#define IR_SPARSE      0x1u
#define PROF_MAX 5u
#define JMAGIA 0xC03B3998u
#define J_TAGS_MAX (1u << 18)                  /* bloques de un diario que se repasan como mucho (1 GiB de diario con 4 KiB) */
#define J_REV_MAX  (1u << 16)

static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t be16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | (uint32_t)p[3]; }
static void cpy(void *d, const void *s, uint32_t n) { uint8_t *a = d; const uint8_t *b = s; while (n--) *a++ = *b++; }
static void set0(void *d, uint32_t n) { uint8_t *a = d; while (n--) *a++ = 0; }

const char *ext4_strerror(int e)
{
    switch (e) {
    case EXT4_E_IO: return "error de lectura del disco";
    case EXT4_E_NOFS: return "no es ext2/ext3/ext4";
    case EXT4_E_UNSUP: return "no soportado (cifrado o funcion rara)";
    case EXT4_E_NOENT: return "no existe";
    case EXT4_E_NOTDIR: return "no es una carpeta";
    case EXT4_E_ISDIR: return "es una carpeta";
    case EXT4_E_CORRUPT: return "volumen danado";
    case EXT4_E_ARG: return "argumento no valido";
    case EXT4_E_NOMEM: return "sin memoria";
    default: return e >= 0 ? "bien" : "error";
    }
}

int ext4_detect(const uint8_t *sb)
{
    return rd16(sb + 0x38) == 0xEF53u && rd32(sb + 0x18) <= 6u && rd32(sb + 0x20) != 0 && rd32(sb + 0x28) != 0 && rd32(sb + 4) != 0;
}

static uint32_t crc_tab[256];
uint32_t ext4_crc32c(uint32_t c, const void *p, uint32_t n)
{
    if (!crc_tab[1])
        for (uint32_t i = 0; i < 256u; i++) {
            uint32_t x = i;
            for (int k = 0; k < 8; k++) x = (x & 1u) ? 0x82F63B78u ^ (x >> 1) : x >> 1;
            crc_tab[i] = x;
        }
    const uint8_t *b = p;
#if defined(__x86_64__)
    /* SOMA_1639_CIFRADO_AGIL: la instruccion CRC32 (SSE4.2, pero va en registros normales: vale en el nucleo), de 8 en 8 octetos */
    static int8_t hay = -1;
    if (hay < 0) { uint32_t a = 1, bx, cx = 0, dx; __asm__ volatile ("cpuid" : "+a"(a), "=b"(bx), "+c"(cx), "=d"(dx)); hay = (int8_t)(cx >> 20 & 1); }
    if (hay) {
        uint64_t v = c, w;
        for (; n >= 8; n -= 8, b += 8) { __builtin_memcpy(&w, b, 8); __asm__ ("crc32q %1, %0" : "+r"(v) : "rm"(w)); }
        c = (uint32_t)v;
    }
#endif
    while (n--) c = crc_tab[(c ^ *b++) & 255u] ^ (c >> 8);
    return c;
}
/* CRC32 "big endian" (sumas v1 del diario: el commit lleva la de sus descriptores y bloques) */
static uint32_t crcbe_tab[256];
static uint32_t crc32_be(uint32_t c, const uint8_t *b, uint32_t n)
{
    if (!crcbe_tab[1])
        for (uint32_t i = 0; i < 256u; i++) {
            uint32_t x = i << 24;
            for (int k = 0; k < 8; k++) x = (x & 0x80000000u) ? (x << 1) ^ 0x04C11DB7u : x << 1;
            crcbe_tab[i] = x;
        }
    while (n--) c = (c << 8) ^ crcbe_tab[((c >> 24) ^ *b++) & 255u];
    return c;
}
/* suma de un bloque del diario con los 4 bytes de off a cero (donde va la propia suma) */
static uint32_t jsuma(uint32_t semilla, const uint8_t *b, uint32_t bs, uint32_t off)
{
    static const uint8_t ceros[4] = { 0, 0, 0, 0 };
    uint32_t c = ext4_crc32c(semilla, b, off);
    c = ext4_crc32c(c, ceros, 4);
    return ext4_crc32c(c, b + off + 4, bs - off - 4u);
}

/* ---------------------------------------------------------------- bloques (y el diario repasado en memoria) */
static int lee_sect(struct ext4_vol *v, uint64_t lba, uint64_t n, uint8_t *buf)
{
    if (lba > v->total_sectors || n > v->total_sectors - lba) return EXT4_E_CORRUPT;
    while (n) {
        uint32_t k = n > 128u ? 128u : (uint32_t)n;
        if (v->io.read(v->io.ctx, lba, k, buf)) return EXT4_E_IO;
        lba += k; n -= k; buf += (uint32_t)k * 512u;
    }
    return 0;
}
static int jbusca(const struct ext4_vol *v, uint64_t b)            /* primera entrada con fs >= b */
{
    uint32_t a = 0, z = v->njmap;
    while (a < z) { uint32_t m = a + (z - a) / 2; if (v->jmap[m].fs < b) a = m + 1; else z = m; }
    return (int)a;
}
static int blk(struct ext4_vol *v, uint64_t b, uint8_t *buf)
{
    if (b >= v->blocks) return EXT4_E_CORRUPT;
    uint64_t f = b; uint32_t esc = 0;
    if (v->njmap) {
        uint32_t i = (uint32_t)jbusca(v, b);
        if (i < v->njmap && v->jmap[i].fs == b) { f = v->jmap[i].jfs; esc = v->jmap[i].escapado; }
    }
    int r = lee_sect(v, f * v->spb, v->spb, buf);
    if (!r && esc) { buf[0] = 0xC0; buf[1] = 0x3B; buf[2] = 0x39; buf[3] = 0x98; }
    return r;
}
/* cuantos bloques desde b (de n) no tienen copia en el diario */
static uint64_t sin_diario(const struct ext4_vol *v, uint64_t b, uint64_t n)
{
    if (!v->njmap) return n;
    uint32_t i = (uint32_t)jbusca(v, b);
    if (i < v->njmap && v->jmap[i].fs < b + n) return v->jmap[i].fs - b;
    return n;
}

/* ---------------------------------------------------------------- inodos */
static int lee_inodo(struct ext4_vol *v, uint32_t ino, uint8_t *out)
{
    if (ino < 1 || ino > v->inodes) return EXT4_E_CORRUPT;
    uint32_t g = (ino - 1) / v->ipg, idx = (ino - 1) % v->ipg;
    if (g >= v->ngroups || !v->itabla[g]) return EXT4_E_CORRUPT;
    uint64_t byte = (uint64_t)idx * v->isize;
    uint64_t b = v->itabla[g] + byte / v->bs; uint32_t dentro = (uint32_t)(byte % v->bs);
    if (b >= v->blocks) return EXT4_E_CORRUPT;
    if (v->c_ino != b) {
        int r = blk(v, b, v->b_ino);
        if (r) { v->c_ino = 0; return r; }
        v->c_ino = b;
    }
    uint32_t n = v->isize > EXT4_INO_MAX ? EXT4_INO_MAX : v->isize;
    cpy(out, v->b_ino + dentro, n);
    if (n < EXT4_INO_MAX) set0(out + n, EXT4_INO_MAX - n);
    return 0;
}
static uint64_t tam_ino(const struct ext4_vol *v, const uint8_t *in)
{
    uint64_t t = rd32(in + 4);
    uint32_t m = rd16(in) & S_TIPO;
    if (m == S_REG || m == S_LNK || (m == S_DIR && (v->incompat & II_LARGEDIR))) t |= (uint64_t)rd32(in + 0x6C) << 32;
    return t;
}
static int es_enlace_rapido(const struct ext4_vol *v, const uint8_t *in)
{
    return (rd16(in) & S_TIPO) == S_LNK && !(rd32(in + 0x20) & (FL_EXTENTS | FL_INLINE)) && tam_ino(v, in) < 60u;
}
static void rellena(const struct ext4_vol *v, const uint8_t *in, struct ext4_dirent *e)
{
    e->mode = rd16(in);
    e->size = tam_ino(v, in);
    e->uid = rd16(in + 2) | (uint32_t)rd16(in + 0x78) << 16;
    e->gid = rd16(in + 0x18) | (uint32_t)rd16(in + 0x7A) << 16;
    e->flags = rd32(in + 0x20);
    int64_t t = (int64_t)(int32_t)rd32(in + 0x10);
    if (v->isize > 128u && 128u + rd16(in + 0x80) >= 0x8Cu) t += (int64_t)(rd32(in + 0x88) & 3u) << 32;
    e->mtime = t;
    uint32_t m = e->mode & S_TIPO;
    e->is_dir = m == S_DIR; e->is_link = m == S_LNK; e->is_special = m != S_DIR && m != S_LNK && m != S_REG;
    if (e->is_dir) e->size = 0;
}

/* ---------------------------------------------------------------- bloque logico -> fisico */
static int map_ext(struct ext4_vol *v, const uint8_t *nodo, uint32_t tam, int prof_esp, uint32_t lb, uint64_t lim,
                   uint64_t *pb, uint64_t *cont, uint32_t nivel)
{
    if (tam < 12u || rd16(nodo) != 0xF30Au) return EXT4_E_CORRUPT;
    uint32_t n = rd16(nodo + 2), prof = rd16(nodo + 6);
    if (n > (tam - 12u) / 12u || prof >= PROF_MAX || nivel >= PROF_MAX) return EXT4_E_CORRUPT;
    if (prof_esp >= 0 && prof != (uint32_t)prof_esp) return EXT4_E_CORRUPT;
    const uint8_t *e = nodo + 12;
    if (prof == 0) {
        for (uint32_t i = 0; i < n; i++, e += 12) {
            uint32_t eb = rd32(e), len = rd16(e + 4); int sin = len > 32768u;
            if (sin) len -= 32768u;
            uint64_t st = (uint64_t)rd16(e + 6) << 32 | rd32(e + 8);
            if (lb < eb) { *pb = 0; *cont = (uint64_t)eb - lb; if (lim > lb && *cont > lim - lb) *cont = lim - lb; return 0; }
            if ((uint64_t)lb < (uint64_t)eb + len) {
                if (!sin && (st == 0 || st >= v->blocks || len > v->blocks - st)) return EXT4_E_CORRUPT;
                *pb = sin ? 0 : st + (lb - eb); *cont = (uint64_t)eb + len - lb;
                return 0;
            }
        }
        *pb = 0; *cont = lim > lb ? lim - lb : 1;
        return 0;
    }
    int k = -1;
    for (uint32_t i = 0; i < n; i++) { if (rd32(e + 12u * i) <= lb) k = (int)i; else break; }
    if (k < 0) {
        *pb = 0; *cont = n ? (uint64_t)rd32(e) - lb : (lim > lb ? lim - lb : 1);
        return 0;
    }
    const uint8_t *x = e + 12u * (uint32_t)k;
    uint64_t hijo = (uint64_t)rd16(x + 8) << 32 | rd32(x + 4);
    uint64_t lim2 = ((uint32_t)k + 1u < n) ? rd32(x + 12) : lim;
    if (lim2 > lim) lim2 = lim;
    if (lim2 <= lb) return EXT4_E_CORRUPT;                               /* indices desordenados */
    uint8_t *b = v->b_ext + nivel * v->bs;
    if (v->c_ext[nivel] != hijo) {
        int r = blk(v, hijo, b);
        if (r) { v->c_ext[nivel] = 0; return r; }
        v->c_ext[nivel] = hijo;
    }
    return map_ext(v, b, v->bs, (int)prof - 1, lb, lim2, pb, cont, nivel + 1u);
}
static int map_ind(struct ext4_vol *v, const uint8_t *ib, uint64_t lb, uint64_t *pb, uint64_t *cont)
{
    uint32_t apb = v->bs / 4u;
    if (lb < 12u) {
        uint32_t x = rd32(ib + 4u * lb), k = 1;
        while (lb + k < 12u && rd32(ib + 4u * (lb + k)) == (x ? x + k : 0u)) k++;
        if (x && ((uint64_t)x + k > v->blocks)) return EXT4_E_CORRUPT;
        *pb = x; *cont = k;
        return 0;
    }
    lb -= 12u;
    uint32_t niveles; uint64_t raiz, a1 = apb, a2 = (uint64_t)apb * apb, a3 = a2 * apb;
    if (lb < a1) { niveles = 1; raiz = rd32(ib + 48); }
    else if (lb - a1 < a2) { lb -= a1; niveles = 2; raiz = rd32(ib + 52); }
    else if (lb - a1 - a2 < a3) { lb -= a1 + a2; niveles = 3; raiz = rd32(ib + 56); }
    else { *pb = 0; *cont = 1; return 0; }
    uint64_t b = raiz;
    for (uint32_t l = 0; l < niveles; l++) {
        uint64_t trozo = 1;
        for (uint32_t j = l + 1u; j < niveles; j++) trozo *= apb;          /* bloques que cubre cada entrada de este nivel */
        uint64_t cubre = trozo * apb;
        if (b == 0) { *pb = 0; *cont = cubre - lb % cubre; return 0; }
        if (b >= v->blocks) return EXT4_E_CORRUPT;
        uint8_t *buf = v->b_ind + l * v->bs;
        if (v->c_ind[l] != b) {
            int r = blk(v, b, buf);
            if (r) { v->c_ind[l] = 0; return r; }
            v->c_ind[l] = b;
        }
        uint32_t i = (uint32_t)((lb / trozo) % apb);
        if (l + 1u == niveles) {
            uint32_t x = rd32(buf + 4u * i), k = 1;
            while (i + k < apb && rd32(buf + 4u * (i + k)) == (x ? x + k : 0u)) k++;
            if (x && ((uint64_t)x + k > v->blocks)) return EXT4_E_CORRUPT;
            *pb = x; *cont = k;
            return 0;
        }
        b = rd32(buf + 4u * i);
    }
    return EXT4_E_CORRUPT;
}
static int mapea(struct ext4_vol *v, const uint8_t *in, uint64_t lb, uint64_t *pb, uint64_t *cont)
{
    if (lb >= (1ull << 32)) { *pb = 0; *cont = 1; return 0; }
    if (rd32(in + 0x20) & FL_EXTENTS) {
        /* la raiz cambia con cada inodo: los bloques guardados de los niveles valen si la raiz apunta a ellos */
        return map_ext(v, in + 0x28, 60u, -1, (uint32_t)lb, 1ull << 32, pb, cont, 0);
    }
    return map_ind(v, in + 0x28, lb, pb, cont);
}
int ext4_map(struct ext4_vol *v, uint32_t ino, uint64_t lb, uint64_t *pb, uint64_t *cont)
{
    uint8_t in[EXT4_INO_MAX];
    int r = lee_inodo(v, ino, in);
    return r ? r : mapea(v, in, lb, pb, cont);
}

/* datos en linea: el valor del atributo system.data, dentro del inodo (lo que no cabe en los 60 bytes de i_block) */
static int en_linea(const struct ext4_vol *v, const uint8_t *in, const uint8_t **extra, uint32_t *nextra)
{
    *extra = 0; *nextra = 0;
    if (v->isize <= 128u) return 0;
    uint32_t xi = rd16(in + 0x80), base = 128u + xi;
    uint32_t tope = v->isize > EXT4_INO_MAX ? EXT4_INO_MAX : v->isize;
    if ((xi & 3u) || base + 4u > tope || rd32(in + base) != 0xEA020000u) return 0;
    uint32_t inicio = base + 4u, p = inicio;
    while (p + 16u <= tope && rd32(in + p) != 0) {
        uint32_t nl = in[p], idx = in[p + 1], voff = rd16(in + p + 2), vino = rd32(in + p + 4), vsz = rd32(in + p + 8);
        uint32_t t = (16u + nl + 3u) & ~3u;
        if (p + t > tope) break;
        if (idx == 7u && nl == 4u && in[p + 16] == 'd' && in[p + 17] == 'a' && in[p + 18] == 't' && in[p + 19] == 'a' && !vino) {
            if (voff > tope || vsz > tope - inicio - voff || inicio + voff > tope) return EXT4_E_CORRUPT;
            *extra = in + inicio + voff; *nextra = vsz;
            return 0;
        }
        p += t;
    }
    return 0;
}

/* ---------------------------------------------------------------- carpetas */
typedef int (*vis_t)(void *u, uint32_t ino, const uint8_t *nom, uint32_t nl, uint32_t tipo);
static int dir_bloque(struct ext4_vol *v, const uint8_t *b, uint32_t len, vis_t cb, void *u)
{
    uint32_t p = 0;
    while (p + 8u <= len) {
        uint32_t ino = rd32(b + p), rl = rd16(b + p + 4), nl, tipo = 0;
        if (v->bs >= 65536u) rl = (rl == 65535u || rl == 0) ? 65536u : ((rl & 65532u) | ((rl & 3u) << 16));
        if (v->incompat & II_FILETYPE) { nl = b[p + 6]; tipo = b[p + 7]; } else nl = rd16(b + p + 6);
        if (rl < 8u || (rl & 3u) || rl > len - p || nl + 8u > rl) return 0;   /* entrada rota: se salta el resto del bloque */
        const uint8_t *nom = b + p + 8;
        if (ino && nl && nl < EXT4_NAME_MAX && ino <= v->inodes && !(nl == 1u && nom[0] == '.') &&
            !(nl == 2u && nom[0] == '.' && nom[1] == '.')) {
            int r = cb(u, ino, nom, nl, tipo);
            if (r) return r;
        }
        p += rl;
    }
    return 0;
}
static int recorre(struct ext4_vol *v, uint32_t dino, vis_t cb, void *u)
{
    uint8_t in[EXT4_INO_MAX];
    int r = lee_inodo(v, dino, in);
    if (r) return r;
    if ((rd16(in) & S_TIPO) != S_DIR) return EXT4_E_NOTDIR;
    uint32_t fl = rd32(in + 0x20);
    if (fl & FL_ENCRYPT) return EXT4_E_UNSUP;
    if (fl & FL_INLINE) {                                               /* 4 bytes con la carpeta de arriba y luego entradas */
        r = dir_bloque(v, in + 0x28 + 4, 56u, cb, u);
        if (r) return r < 0 ? r : 0;
        const uint8_t *x; uint32_t nx;
        r = en_linea(v, in, &x, &nx);
        if (r) return r;
        if (nx) { r = dir_bloque(v, x, nx, cb, u); if (r) return r < 0 ? r : 0; }
        return 0;
    }
    uint64_t nb = (tam_ino(v, in) + v->bs - 1u) / v->bs;
    if (nb > (1u << 22)) return EXT4_E_CORRUPT;
    for (uint64_t lb = 0; lb < nb;) {
        uint64_t pb, cont;
        r = mapea(v, in, lb, &pb, &cont);
        if (r) return r;
        if (!pb) { lb += cont ? cont : 1u; continue; }
        if (blk(v, pb, v->b_dir) == 0) {                                 /* un bloque que no se lee se salta */
            r = dir_bloque(v, v->b_dir, v->bs, cb, u);
            if (r) return r < 0 ? r : 0;
        }
        lb++;
    }
    return 0;
}

struct lista_u { struct ext4_vol *v; int (*cb)(void *, const struct ext4_dirent *); void *u; int n; };
static int lista_f(void *uu, uint32_t ino, const uint8_t *nom, uint32_t nl, uint32_t tipo)
{
    struct lista_u *L = uu;
    struct ext4_dirent e;
    (void)tipo;
    set0(&e, sizeof e);
    for (uint32_t i = 0; i < nl; i++) e.name[i] = (nom[i] == '/' || nom[i] == 0) ? '?' : (char)nom[i];
    e.ino = ino;
    uint8_t in[EXT4_INO_MAX];
    if (lee_inodo(L->v, ino, in) == 0) rellena(L->v, in, &e); else e.danado = 1;
    L->n++;
    return L->cb(L->u, &e);
}
struct busca_u { const char *nom; uint32_t nl, ino; };
static int busca_f(void *uu, uint32_t ino, const uint8_t *nom, uint32_t nl, uint32_t tipo)
{
    struct busca_u *B = uu;
    (void)tipo;
    if (nl != B->nl) return 0;
    for (uint32_t i = 0; i < nl; i++) if ((uint8_t)B->nom[i] != nom[i]) return 0;
    B->ino = ino;
    return 1;
}
static int resuelve(struct ext4_vol *v, const char *path, uint32_t *ino)
{
    uint32_t cur = EXT4_ROOT, pasos = 0;
    const char *p = path ? path : "";
    while (*p) {
        while (*p == '/') p++;
        if (!*p) break;
        const char *q = p;
        while (*q && *q != '/') q++;
        uint32_t nl = (uint32_t)(q - p);
        if (nl >= EXT4_NAME_MAX) return EXT4_E_NOENT;
        if (++pasos > 256u) return EXT4_E_ARG;
        struct busca_u B = { p, nl, 0 };
        int r = recorre(v, cur, busca_f, &B);
        if (r < 0) return r;
        if (!B.ino) return EXT4_E_NOENT;
        cur = B.ino; p = q;
    }
    *ino = cur;
    return 0;
}
int ext4_list_ino(struct ext4_vol *v, uint32_t ino, int (*cb)(void *u, const struct ext4_dirent *e), void *u)
{
    struct lista_u L = { v, cb, u, 0 };
    int r = recorre(v, ino, lista_f, &L);
    return r < 0 ? r : L.n;
}
int ext4_list(struct ext4_vol *v, const char *path, int (*cb)(void *u, const struct ext4_dirent *e), void *u)
{
    uint32_t ino;
    int r = resuelve(v, path, &ino);
    return r ? r : ext4_list_ino(v, ino, cb, u);
}
int ext4_stat(struct ext4_vol *v, const char *path, struct ext4_dirent *out)
{
    uint32_t ino;
    int r = resuelve(v, path, &ino);
    if (r) return r;
    uint8_t in[EXT4_INO_MAX];
    r = lee_inodo(v, ino, in);
    if (r) return r;
    set0(out, sizeof *out);
    const char *nom = path ? path : "", *ult = nom;
    for (const char *p = nom; *p; p++) if (*p == '/' && p[1]) ult = p + 1;
    uint32_t i = 0;
    while (ult[i] && ult[i] != '/' && i + 1u < EXT4_NAME_MAX) { out->name[i] = ult[i]; i++; }
    out->ino = ino;
    rellena(v, in, out);
    return 0;
}

/* ---------------------------------------------------------------- leer */
int64_t ext4_read_ino(struct ext4_vol *v, uint32_t ino, uint64_t off, void *buf, uint32_t n)
{
    uint8_t in[EXT4_INO_MAX];
    int r = lee_inodo(v, ino, in);
    if (r) return r;
    uint32_t m = rd16(in) & S_TIPO, fl = rd32(in + 0x20);
    if (m == S_DIR) return EXT4_E_ISDIR;
    if (fl & FL_ENCRYPT) return EXT4_E_UNSUP;
    uint64_t tam = tam_ino(v, in);
    if (m != S_REG && m != S_LNK) tam = 0;                              /* dispositivos, tuberias...: sin contenido */
    if (off >= tam) return 0;
    if (n > tam - off) n = (uint32_t)(tam - off);
    uint8_t *o = buf;
    if ((fl & FL_INLINE) || es_enlace_rapido(v, in)) {
        const uint8_t *x = 0; uint32_t nx = 0;
        if (fl & FL_INLINE) { r = en_linea(v, in, &x, &nx); if (r) return r; }
        for (uint32_t i = 0; i < n; i++) {
            uint64_t p = off + i;
            o[i] = p < 60u ? in[0x28 + p] : (p - 60u < nx ? x[p - 60u] : 0);
        }
        return n;
    }
    uint32_t hecho = 0;
    while (hecho < n) {
        uint64_t pos = off + hecho, lb = pos / v->bs, pb, cont;
        uint32_t dentro = (uint32_t)(pos % v->bs);
        r = mapea(v, in, lb, &pb, &cont);
        if (r) return r;
        if (!cont) cont = 1;
        if (cont > (1u << 20)) cont = 1u << 20;
        uint64_t quiere = cont * v->bs - dentro;
        uint32_t k = quiere > n - hecho ? n - hecho : (uint32_t)quiere;
        if (!pb) set0(o + hecho, k);
        else {
            uint64_t nb = k / v->bs;
            if (!dentro && nb && (nb = sin_diario(v, pb, nb)) != 0) {
                r = lee_sect(v, pb * v->spb, nb * v->spb, o + hecho);
                if (r) return r;
                k = (uint32_t)(nb * v->bs);
            } else {
                r = blk(v, pb, v->b_aux);
                if (r) return r;
                if (k > v->bs - dentro) k = v->bs - dentro;
                cpy(o + hecho, v->b_aux + dentro, k);
            }
        }
        hecho += k;
    }
    return hecho;
}
int64_t ext4_read(struct ext4_vol *v, const char *path, uint64_t off, void *buf, uint32_t n)
{
    uint32_t ino;
    int r = resuelve(v, path, &ino);
    return r ? r : ext4_read_ino(v, ino, off, buf, n);
}

/* ---------------------------------------------------------------- montar */
static int potencia(uint64_t g, uint32_t b)
{
    while (g > 1u && g % b == 0) g /= b;
    return g == 1u;
}
int ext4_grupo_con_super(const struct ext4_vol *v, uint64_t g)
{
    if (g == 0) return 1;
    if (v->compat & IC_SPARSE2) return g == v->bgs[0] || g == v->bgs[1];
    if (!(v->ro_compat & IR_SPARSE)) return 1;
    return g == 1u || potencia(g, 3) || potencia(g, 5) || potencia(g, 7);
}
static int lee_grupos(struct ext4_vol *v)
{
    uint32_t dpb = v->bs / v->dsize, nbl = (v->ngroups + dpb - 1u) / dpb;
    for (uint32_t d = 0; d < nbl; d++) {
        uint64_t b;
        if ((v->incompat & II_META_BG) && d >= v->first_meta_bg) {
            uint64_t g = (uint64_t)d * dpb;
            b = g * v->bpg + v->first_data + (ext4_grupo_con_super(v, g) ? 1u : 0u);
        } else b = (uint64_t)v->first_data + 1u + d;
        int r = blk(v, b, v->b_aux);
        if (r) return r;
        for (uint32_t i = 0; i < dpb && d * dpb + i < v->ngroups; i++) {
            const uint8_t *g = v->b_aux + i * v->dsize;
            uint64_t t = rd32(g + 8);
            if (v->dsize >= 64u) t |= (uint64_t)rd32(g + 0x28) << 32;
            v->itabla[d * dpb + i] = t < v->blocks ? t : 0;
        }
    }
    return 0;
}

/* ordenar sin libc (Shell sort; las tablas son de decenas de miles como mucho) */
static int jmenor(const struct ext4_jmap *a, const struct ext4_jmap *b) { return a->fs < b->fs || (a->fs == b->fs && a->orden < b->orden); }
static void jordena(struct ext4_jmap *t, uint32_t n)
{
    uint32_t h = 1;
    while (h < n / 3u) h = 3u * h + 1u;
    for (; h; h /= 3u)
        for (uint32_t i = h; i < n; i++) {
            struct ext4_jmap x = t[i]; uint32_t j = i;
            while (j >= h && jmenor(&x, &t[j - h])) { t[j] = t[j - h]; j -= h; }
            t[j] = x;
        }
}

/* El diario (jbd2): si el volumen quedo a medias, se buscan las transacciones completas desde s_start y se apunta, para cada
 * bloque, la copia mas nueva no revocada. Nada se escribe: blk() lee esa copia en lugar del bloque del volumen. */
static int diario(struct ext4_vol *v)
{
    if (!(v->compat & IC_HAS_JOURNAL) || !(v->incompat & II_RECOVER)) return 0;
    v->diario = EXT4_DIARIO_PENDIENTE;
    if (!v->journal_ino) return 0;                                      /* diario en otro dispositivo */
    uint8_t ji[EXT4_INO_MAX];
    if (lee_inodo(v, v->journal_ino, ji)) return 0;
    uint64_t jtam = tam_ino(v, ji) / v->bs, pb, cont;
    uint8_t *b = v->b_jnl;
    if (jtam < 4u || mapea(v, ji, 0, &pb, &cont) || !pb || blk(v, pb, b)) return 0;
    if (be32(b) != JMAGIA || (be32(b + 4) != 3u && be32(b + 4) != 4u) || be32(b + 12) != v->bs) return 0;
    uint32_t maxlen = be32(b + 16), first = be32(b + 20), seq = be32(b + 24), start = be32(b + 28);
    uint32_t inc = be32(b + 4) == 4u ? be32(b + 40) : 0;
    if (maxlen > jtam) maxlen = (uint32_t)jtam;
    if (inc & 0x20u) {                                                  /* fast_commit: su zona va al final y no se repasa */
        uint32_t nfc = be32(b + 0x54) ? be32(b + 0x54) : 256u;
        if (nfc >= maxlen) return 0;
        maxlen -= nfc;
    }
    if (!start) { v->diario = EXT4_DIARIO_LIMPIO; return 0; }
    if (first < 1u || first >= maxlen || start < first || start >= maxlen) return 0;
    int v3 = (inc & 0x10u) != 0, j64 = (inc & 0x2u) != 0, csum = (inc & 0x18u) != 0;
    uint32_t tb = v3 ? 16u : (12u + ((inc & 0x8u) ? 2u : 0u) - (j64 ? 0u : 4u));
    uint32_t semilla = csum ? ext4_crc32c(0xFFFFFFFFu, b + 0x30, 16) : 0;
    int v1 = !csum && be32(b + 4) == 4u && (be32(b + 36) & 1u);         /* COMPAT_CHECKSUM */
    uint32_t suma1 = 0xFFFFFFFFu;

    uint32_t cap = maxlen < J_TAGS_MAX ? maxlen : J_TAGS_MAX;
    struct ext4_jmap *tags = v->io.alloc(cap * (uint32_t)sizeof *tags);
    struct ext4_jmap *rev = v->io.alloc(J_REV_MAX * (uint32_t)sizeof *rev);
    if (!tags || !rev) { if (tags) v->io.free(tags); if (rev) v->io.free(rev); return 0; }
    uint32_t ntags = 0, nrev = 0, tags_ok = 0, rev_ok = 0, ntx = 0, j = start, esperado = seq, vueltas = 0, roto = 0;
#define SIG(x) ((x) + 1u >= maxlen ? first : (x) + 1u)
    for (;;) {
        if (++vueltas > 2u * maxlen + 8u) break;
        if (mapea(v, ji, j, &pb, &cont) || !pb || blk(v, pb, b)) break;
        if (be32(b) != JMAGIA || be32(b + 8) != esperado) break;
        uint32_t tipo = be32(b + 4);
        if (csum && (tipo == 1u || tipo == 5u) && jsuma(semilla, b, v->bs, v->bs - 4u) != be32(b + v->bs - 4u)) break;
        if (csum && tipo == 2u && jsuma(semilla, b, v->bs, 16u) != be32(b + 16)) break;   /* commit roto: aqui acaba */
        if (v1 && tipo == 2u) {                                         /* commit v1: la suma de lo que va delante */
            uint32_t hs = be32(b + 16);
            int ok = (b[12] == 1u && b[13] == 4u && hs == suma1) || (b[12] == 0 && b[13] == 0 && hs == 0);
            if (!ok) break;
            suma1 = 0xFFFFFFFFu;
        }
        if (v1 && tipo == 1u) suma1 = crc32_be(suma1, b, v->bs);
        if (tipo == 1u) {                                               /* descriptor: etiquetas y, detras, los bloques */
            uint32_t p = 12u, fin = v->bs - (csum ? 4u : 0u), ultimo = 0;
            while (!ultimo && p + tb <= fin) {
                uint64_t fsb = be32(b + p); uint32_t f, su;
                if (v3) { f = be32(b + p + 4); su = be32(b + p + 12); if (j64) fsb |= (uint64_t)be32(b + p + 8) << 32; }
                else { f = be16(b + p + 6); su = be16(b + p + 4); if (j64) fsb |= (uint64_t)be32(b + p + 8) << 32; }
                p += tb;
                if (!(f & 2u)) p += 16u;                                 /* UUID */
                ultimo = f & 8u;
                j = SIG(j);
                if (v1) {                                               /* el bloque de datos entra en la suma v1 */
                    uint64_t dp, dc;
                    if (mapea(v, ji, j, &dp, &dc) || !dp || blk(v, dp, v->b_aux)) { roto = 2; break; }
                    suma1 = crc32_be(suma1, v->b_aux, v->bs);
                }
                if (ntags >= cap) { roto = 1; break; }
                tags[ntags].fs = fsb; tags[ntags].jfs = j; tags[ntags].orden = esperado; tags[ntags].escapado = f & 1u;
                tags[ntags].suma = su; tags[ntags].sec = esperado;
                ntags++;
            }
            if (roto) break;
            j = SIG(j);
            continue;
        }
        if (tipo == 2u) { tags_ok = ntags; rev_ok = nrev; ntx++; esperado++; j = SIG(j); continue; }   /* commit */
        if (tipo == 5u) {                                               /* revocaciones */
            uint32_t rc = be32(b + 12), t = j64 ? 8u : 4u;
            if (rc > v->bs - (csum ? 4u : 0u)) rc = v->bs - (csum ? 4u : 0u);
            for (uint32_t p = 16u; p + t <= rc; p += t) {
                if (nrev >= J_REV_MAX) { roto = 1; break; }
                rev[nrev].fs = j64 ? ((uint64_t)be32(b + p) << 32 | be32(b + p + 4)) : be32(b + p);
                rev[nrev].orden = esperado; rev[nrev].jfs = 0; rev[nrev].escapado = 0; rev[nrev].suma = 0; rev[nrev].sec = 0;
                nrev++;
            }
            if (roto) break;
            j = SIG(j);
            continue;
        }
        break;
    }
#undef SIG
    if (roto == 1) { v->io.free(tags); v->io.free(rev); return 0; }   /* demasiado grande: no se repasa */
    /* revocaciones: por bloque, la de secuencia mas alta; una etiqueta de secuencia <= esa no se aplica */
    jordena(rev, rev_ok);
    uint32_t nm = 0;
    for (uint32_t i = 0; i < tags_ok; i++) {
        struct ext4_jmap t = tags[i];
        if (t.fs >= v->blocks || t.fs == 0) continue;
        uint32_t a = 0, z = rev_ok;                                     /* ultima revocacion de ese bloque */
        while (a < z) { uint32_t m = a + (z - a) / 2; if (rev[m].fs <= t.fs) a = m + 1; else z = m; }
        if (a && rev[a - 1].fs == t.fs) {
            uint32_t mx = 0;
            for (uint32_t q = a; q-- > 0 && rev[q].fs == t.fs;) if (rev[q].orden >= mx) mx = rev[q].orden;
            if ((int32_t)(t.orden - mx) <= 0) continue;
        }
        if (mapea(v, ji, t.jfs, &pb, &cont) || !pb) continue;
        if (csum) {                                                     /* suma del bloque de datos: secuencia + bloque */
            uint8_t sq[4] = { (uint8_t)(t.sec >> 24), (uint8_t)(t.sec >> 16), (uint8_t)(t.sec >> 8), (uint8_t)t.sec };
            if (lee_sect(v, pb * v->spb, v->spb, b)) continue;
            uint32_t c = ext4_crc32c(ext4_crc32c(semilla, sq, 4), b, v->bs);
            if ((v3 ? c : (c & 0xFFFFu)) != t.suma) { v->jmalos++; continue; }
        }
        t.jfs = pb; t.orden = i;
        tags[nm++] = t;
    }
    v->io.free(rev);
    jordena(tags, nm);
    uint32_t w = 0;                                                     /* de cada bloque, la ultima copia */
    for (uint32_t i = 0; i < nm; i++) {
        if (w && tags[w - 1].fs == tags[i].fs) tags[w - 1] = tags[i]; else tags[w++] = tags[i];
    }
    v->jmap = tags; v->njmap = w; v->jtrans = ntx;
    v->diario = EXT4_DIARIO_REPASADO;
    v->c_ino = 0;
    for (uint32_t i = 0; i < PROF_MAX; i++) v->c_ext[i] = 0;
    for (uint32_t i = 0; i < 3u; i++) v->c_ind[i] = 0;
    if (lee_grupos(v)) { v->njmap = 0; v->diario = EXT4_DIARIO_PENDIENTE; lee_grupos(v); }   /* descriptores al dia */
    return 0;
}

void ext4_unmount(struct ext4_vol *v)
{
    void (*fr)(void *) = v->io.free;
    if (fr) {
        if (v->itabla) fr(v->itabla);
        if (v->b_dir) fr(v->b_dir);
        if (v->jmap) fr(v->jmap);
    }
    v->itabla = 0; v->b_dir = v->b_ino = v->b_aux = v->b_jnl = v->b_ext = v->b_ind = 0; v->jmap = 0; v->njmap = 0;
}
int ext4_mount(struct ext4_vol *v, const struct ext4_io *io)
{
    set0(v, sizeof *v);
    if (!io || !io->read || !io->alloc || !io->free) return EXT4_E_ARG;
    v->io = *io;
    uint8_t sb[1024];
    if (v->io.read(v->io.ctx, 2, 2, sb)) return EXT4_E_IO;
    if (!ext4_detect(sb)) return EXT4_E_NOFS;
    v->compat = rd32(sb + 0x5C); v->incompat = rd32(sb + 0x60); v->ro_compat = rd32(sb + 0x64);
    if (v->incompat & II_JOURNAL_DEV) return EXT4_E_NOFS;               /* es el diario externo de otro volumen */
    if (v->incompat & (II_COMPRESSION | II_DIRDATA)) return EXT4_E_UNSUP;
    v->bs = 1024u << rd32(sb + 0x18); v->spb = v->bs / 512u;
    v->blocks = rd32(sb + 4); v->libres = rd32(sb + 0x0C);
    if (v->incompat & II_64BIT) { v->blocks |= (uint64_t)rd32(sb + 0x150) << 32; v->libres |= (uint64_t)rd32(sb + 0x158) << 32; }
    v->inodes = rd32(sb); v->first_data = rd32(sb + 0x14); v->bpg = rd32(sb + 0x20); v->ipg = rd32(sb + 0x28);
    uint32_t rev = rd32(sb + 0x4C);
    v->isize = rev ? rd16(sb + 0x58) : 128u;
    v->dsize = (v->incompat & II_64BIT) ? rd16(sb + 0xFE) : 32u;
    if (v->dsize < 32u) v->dsize = 32u;
    v->first_meta_bg = rd32(sb + 0x104);
    v->journal_ino = rd32(sb + 0xE0);
    v->bgs[0] = rd32(sb + 0x24C); v->bgs[1] = rd32(sb + 0x250);
    for (int i = 0; i < 16; i++) { v->etiqueta[i] = (char)sb[0x78 + i]; v->uuid[i] = sb[0x68 + i]; }
    v->etiqueta[16] = 0;
    if (v->isize < 128u || (v->isize & (v->isize - 1u)) || v->isize > v->bs || (v->dsize & (v->dsize - 1u)) || v->dsize > 1024u ||
        v->ipg > v->bs * 8u || v->bpg < 8u || v->bpg > v->bs * 8u || v->first_data > 1u || v->blocks <= v->first_data ||
        v->blocks > (1ull << 48) || !v->inodes)
        return EXT4_E_CORRUPT;
    uint64_t ng = (v->blocks - v->first_data + v->bpg - 1u) / v->bpg;
    if (!ng || ng > (1u << 22) || ng * v->ipg < v->inodes) return EXT4_E_CORRUPT;
    v->ngroups = (uint32_t)ng;
    v->total_sectors = v->blocks * v->spb;
    v->itabla = v->io.alloc(v->ngroups * 8u);
    v->b_dir = v->io.alloc(v->bs * (4u + PROF_MAX + 3u));               /* dir, inodos, aux, diario, 5 niveles, 3 indirectos */
    if (!v->itabla || !v->b_dir) { ext4_unmount(v); return EXT4_E_NOMEM; }
    v->b_ino = v->b_dir + v->bs; v->b_aux = v->b_ino + v->bs; v->b_jnl = v->b_aux + v->bs;
    v->b_ext = v->b_jnl + v->bs; v->b_ind = v->b_ext + PROF_MAX * v->bs;
    int r = lee_grupos(v);
    if (r) { ext4_unmount(v); return r; }
    diario(v);
    uint8_t in[EXT4_INO_MAX];
    r = lee_inodo(v, EXT4_ROOT, in);
    if (!r && (rd16(in) & S_TIPO) != S_DIR) r = EXT4_E_CORRUPT;
    if (r) { ext4_unmount(v); return r; }
    return 0;
}
