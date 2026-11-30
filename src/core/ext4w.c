/* SOMA_420_EXT4W: escribir en ext4 con cuidado (ver ext4w.h). */
#include "ext4w.h"

static uint16_t r16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void w16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void w32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static void cpy(void *d, const void *s, uint32_t n) { uint8_t *a = d; const uint8_t *b = s; while (n--) *a++ = *b++; }
static void set0(void *d, uint32_t n) { uint8_t *a = d; while (n--) *a++ = 0; }
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void dice(struct ext4w *e, const char *m) { uint32_t k = 0; while (m[k] && k + 1 < sizeof e->motivo) { e->motivo[k] = m[k]; k++; } e->motivo[k] = 0; }

#define IC_SPARSE2   0x200u
#define II_FILETYPE  0x2u
#define II_RECOVER   0x4u
#define II_META_BG   0x10u
#define II_EXTENTS   0x40u
#define II_64BIT     0x80u
#define II_FLEX      0x200u
#define II_EA_INODE  0x400u
#define II_CSUM_SEED 0x2000u
#define II_LARGEDIR  0x4000u
#define II_INLINE    0x8000u
#define II_ENCRYPT   0x10000u
#define II_CASEFOLD  0x20000u
#define II_SABE      (II_FILETYPE | II_EXTENTS | II_64BIT | II_FLEX | II_EA_INODE | II_CSUM_SEED | II_LARGEDIR | II_INLINE | II_ENCRYPT | II_CASEFOLD)
#define IR_SPARSE    0x1u
#define IR_LARGE     0x2u
#define IR_HUGE      0x8u
#define IR_GDT_CSUM  0x10u
#define IR_DIR_NLINK 0x20u
#define IR_EXTRA     0x40u
#define IR_CSUM      0x400u
#define IR_VERITY    0x8000u
#define IR_SABE      (IR_SPARSE | IR_LARGE | IR_HUGE | IR_GDT_CSUM | IR_DIR_NLINK | IR_EXTRA | IR_CSUM | IR_VERITY)
#define BG_INODE_UNINIT 1u
#define BG_BLOCK_UNINIT 2u
#define FL_INDEX    0x1000u
#define FL_ENCRYPT  0x800u
#define FL_HUGE     0x40000u
#define FL_EXTENTS  0x80000u
#define FL_INLINE   0x10000000u
#define FL_CASEFOLD 0x40000000u
#define EXT_MAGIA   0xF30Au
#define EXT_LARGO   32768u

const char *ext4w_error(int r)
{
    switch (r) {
    case 0: return "bien";
    case EXT4W_E_NO: return "este volumen no esta para escribir";
    case EXT4W_E_LLENO: return "no cabe";
    case EXT4W_E_EXISTE: return "ya hay algo con ese nombre";
    case EXT4W_E_CARPETA: return "en esa carpeta no se puede escribir (con indice, en linea o cifrada): elige otra";
    case EXT4W_E_TROZOS: return "el archivo saldria demasiado troceado (el disco esta muy lleno o fragmentado)";
    case EXT4W_E_CANCELA: return "parado a medias: lo que ya se borro, borrado esta";   /* SOMA_422_EXT4W */
    case EXT4W_E_HONDO: return "demasiadas carpetas una dentro de otra";
    case EXT4W_E_ATRIB: return "usa atributos guardados en otros inodos (ea_inode): eso no se sabe borrar";
    default: return ext4_strerror(r);
    }
}

/* ---------------------------------------------------------------- bloques */
static int lee_b(struct ext4w *e, uint64_t b, uint8_t *buf)
{
    struct ext4_vol *v = e->v;
    if (b >= v->blocks) return EXT4_E_CORRUPT;
    for (uint32_t i = 0; i < v->spb; i += 128u) { uint32_t k = v->spb - i < 128u ? v->spb - i : 128u; if (v->io.read(v->io.ctx, b * v->spb + i, k, buf + i * 512u)) return EXT4_E_IO; }
    return 0;
}
static void olvida(struct ext4_vol *v)                                   /* lo que ext4.c tenia guardado ya no vale */
{
    v->c_ino = 0;
    for (int i = 0; i < 5; i++) v->c_ext[i] = 0;
    for (int i = 0; i < 3; i++) v->c_ind[i] = 0;
}
static int esc_b(struct ext4w *e, uint64_t b, const uint8_t *buf, uint32_t n)   /* n bloques seguidos */
{
    struct ext4_vol *v = e->v;
    if (b < 1 || b + n > v->blocks) return EXT4_E_CORRUPT;
    uint64_t s = b * v->spb, total = (uint64_t)n * v->spb;
    for (uint64_t i = 0; i < total; i += 128u) { uint32_t k = total - i < 128u ? (uint32_t)(total - i) : 128u; if (e->w.write(e->w.ctx, s + i, k, buf + i * 512u)) return EXT4_E_IO; }
    olvida(v);
    return 0;
}

/* ---------------------------------------------------------------- sumas */
static uint32_t c32(uint32_t c, const void *p, uint32_t n) { return ext4_crc32c(c, p, n); }
static uint16_t crc16(uint16_t c, const uint8_t *p, uint32_t n)
{
    while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = (uint16_t)(c & 1u ? (c >> 1) ^ 0xA001u : c >> 1); }
    return c;
}
static uint8_t *gd(struct ext4w *e, uint32_t g) { return e->gd + (uint64_t)g * e->v->dsize; }
static uint16_t gd_suma(struct ext4w *e, uint32_t g)
{
    uint8_t *d = gd(e, g); uint8_t le[4]; w32(le, g);
    uint32_t ds = e->v->dsize;
    if (e->csum) {
        uint32_t c = c32(e->seed, le, 4); c = c32(c, d, 0x1E); uint8_t z[2] = { 0, 0 }; c = c32(c, z, 2);
        if (ds > 0x20u) c = c32(c, d + 0x20, ds - 0x20u);
        return (uint16_t)(c & 0xFFFFu);
    }
    uint16_t c = crc16(0xFFFFu, e->sb + 0x68, 16); c = crc16(c, le, 4); c = crc16(c, d, 0x1E);
    if ((e->v->incompat & II_64BIT) && ds > 0x20u) c = crc16(c, d + 0x20, ds - 0x20u);
    return c;
}
static uint32_t sb_suma(struct ext4w *e) { return c32(0xFFFFFFFFu, e->sb, 0x3FC); }
static uint32_t ino_semilla(struct ext4w *e, uint32_t ino, uint32_t gen) { uint8_t a[4]; w32(a, ino); uint32_t c = c32(e->seed, a, 4); w32(a, gen); return c32(c, a, 4); }
static void ino_suma(struct ext4w *e, uint32_t ino, uint8_t *in)
{
    if (!e->csum) return;
    uint32_t is = e->v->isize, hi = is > 128u && r16(in + 0x80) >= 4u;
    w16(in + 0x7C, 0); if (hi) w16(in + 0x82, 0);
    uint32_t c = c32(ino_semilla(e, ino, r32(in + 0x64)), in, is);
    w16(in + 0x7C, c & 0xFFFFu); if (hi) w16(in + 0x82, c >> 16);
}
static void dir_suma(struct ext4w *e, uint32_t ino, uint32_t gen, uint8_t *b)
{
    if (!e->csum) return;
    uint32_t bs = e->v->bs;
    uint8_t *t = b + bs - 12u;
    w32(t, 0); w16(t + 4, 12); t[6] = 0; t[7] = 0xDE;
    w32(t + 8, c32(ino_semilla(e, ino, gen), b, bs - 12u));
}
static void ext_suma(struct ext4w *e, uint32_t ino, uint32_t gen, uint8_t *b)
{
    if (!e->csum) return;
    uint32_t off = 12u + 12u * r16(b + 4);
    w32(b + off, c32(ino_semilla(e, ino, gen), b, off));
}

/* ---------------------------------------------------------------- descriptores y superbloque */
static uint64_t g_bb(struct ext4w *e, uint32_t g) { uint8_t *d = gd(e, g); return r32(d) | (e->v->dsize >= 64u ? (uint64_t)r32(d + 0x20) << 32 : 0); }
static uint64_t g_ib(struct ext4w *e, uint32_t g) { uint8_t *d = gd(e, g); return r32(d + 4) | (e->v->dsize >= 64u ? (uint64_t)r32(d + 0x24) << 32 : 0); }
static uint64_t g_it(struct ext4w *e, uint32_t g) { uint8_t *d = gd(e, g); return r32(d + 8) | (e->v->dsize >= 64u ? (uint64_t)r32(d + 0x28) << 32 : 0); }
static uint32_t g_n(struct ext4w *e, uint32_t g, uint32_t off) { uint8_t *d = gd(e, g); return r16(d + off) | (e->v->dsize >= 64u ? (uint32_t)r16(d + off + 0x20) << 16 : 0); }
static void g_pon(struct ext4w *e, uint32_t g, uint32_t off, uint32_t v) { uint8_t *d = gd(e, g); w16(d + off, v & 0xFFFFu); if (e->v->dsize >= 64u) w16(d + off + 0x20, v >> 16); }
static int gd_escribe(struct ext4w *e, uint32_t g)                      /* su suma y el bloque de descriptores donde esta */
{
    if (e->csum || e->gdt_csum) w16(gd(e, g) + 0x1E, gd_suma(e, g));
    uint32_t dpb = e->v->bs / e->v->dsize, k = g / dpb;
    return esc_b(e, (uint64_t)e->v->first_data + 1u + k, e->gd + (uint64_t)k * e->v->bs, 1);
}
static uint64_t sb_libres(struct ext4w *e) { return r32(e->sb + 0x0C) | ((e->v->incompat & II_64BIT) ? (uint64_t)r32(e->sb + 0x158) << 32 : 0); }
static void sb_pon_libres(struct ext4w *e, uint64_t n) { w32(e->sb + 0x0C, (uint32_t)n); if (e->v->incompat & II_64BIT) w32(e->sb + 0x158, (uint32_t)(n >> 32)); e->sucios = 1; }
static int sb_escribe(struct ext4w *e)
{
    if (e->csum) w32(e->sb + 0x3FC, sb_suma(e));
    /* el superbloque esta en el byte 1024: sectores 2 y 3 */
    if (e->w.write(e->w.ctx, 2, 2, e->sb)) return EXT4_E_IO;
    olvida(e->v);
    e->sucios = 0;
    return 0;
}

/* ---------------------------------------------------------------- abrir */
int ext4w_abre(struct ext4w *e, struct ext4_vol *v, const struct ext4w_io *w)
{
    set0(e, sizeof *e);
    e->v = v; e->w = *w;
    if (!w->write) return EXT4_E_ARG;
    if (v->io.read(v->io.ctx, 2, 2, e->sb)) return EXT4_E_IO;
    uint32_t inc = r32(e->sb + 0x60), ro = r32(e->sb + 0x64), est = r16(e->sb + 0x3A);
    if (inc & II_RECOVER || v->diario != EXT4_DIARIO_LIMPIO) { dice(e, "no se desmonto bien (el diario tiene cosas pendientes): arrancalo en Linux o pasale e2fsck"); return EXT4W_E_NO; }
    if (!(est & 1u)) { dice(e, "esta montado o no se desmonto bien: apaga Linux del todo (sin hibernar) o pasale e2fsck"); return EXT4W_E_NO; }
    if (est & 2u) { dice(e, "tiene errores apuntados: pasale e2fsck antes"); return EXT4W_E_NO; }
    if (ro & 0x10000u) { dice(e, "tiene archivos huerfanos pendientes: pasale e2fsck antes"); return EXT4W_E_NO; }
    if (!(inc & II_EXTENTS)) { dice(e, "es ext2 o ext3 (sin extensiones): de momento solo se escribe en ext4"); return EXT4W_E_NO; }
    if (inc & II_META_BG) { dice(e, "usa meta_bg: de momento no se escribe ahi"); return EXT4W_E_NO; }
    if (inc & ~II_SABE) { dice(e, "usa algo que aqui no se sabe escribir (MMP, dirdata...)"); return EXT4W_E_NO; }
    if (ro & 0x200u) { dice(e, "usa bigalloc: de momento no se escribe ahi"); return EXT4W_E_NO; }
    if (ro & (0x100u | 0x2000u)) { dice(e, "usa cuotas: de momento no se escribe ahi"); return EXT4W_E_NO; }
    if (ro & ~IR_SABE) { dice(e, "usa algo que aqui no se sabe escribir"); return EXT4W_E_NO; }
    if (r32(e->sb + 0x4C) < 1u) { dice(e, "es de la revision 0 de ext2"); return EXT4W_E_NO; }
    e->csum = (ro & IR_CSUM) != 0; e->gdt_csum = !e->csum && (ro & IR_GDT_CSUM) != 0;
    if (e->csum) {
        if (e->sb[0x175] != 1) { dice(e, "tipo de suma de control desconocido"); return EXT4W_E_NO; }
        e->seed = (inc & II_CSUM_SEED) ? r32(e->sb + 0x270) : c32(0xFFFFFFFFu, e->sb + 0x68, 16);
        if (sb_suma(e) != r32(e->sb + 0x3FC)) { dice(e, "la suma del superbloque no cuadra: no se toca"); return EXT4W_E_NO; }
    }
    e->cpg = r32(e->sb + 0x24);
    if (e->cpg != v->bpg) { dice(e, "grupos raros (bigalloc?)"); return EXT4W_E_NO; }
    uint32_t dpb = v->bs / v->dsize;
    e->gd_blocks = (v->ngroups + dpb - 1u) / dpb;
    e->gd = v->io.alloc(e->gd_blocks * v->bs);
    e->b1 = v->io.alloc(v->bs * 3u);
    if (!e->gd || !e->b1) { ext4w_cierra(e); return EXT4_E_NOMEM; }
    e->b2 = e->b1 + v->bs; e->b3 = e->b2 + v->bs;
    for (uint32_t k = 0; k < e->gd_blocks; k++) { int r = lee_b(e, (uint64_t)v->first_data + 1u + k, e->gd + (uint64_t)k * v->bs); if (r) { ext4w_cierra(e); return r; } }
    if (e->csum || e->gdt_csum) for (uint32_t g = 0; g < v->ngroups; g++) if (gd_suma(e, g) != r16(gd(e, g) + 0x1E)) { dice(e, "la suma de un descriptor de grupo no cuadra: no se toca"); ext4w_cierra(e); return EXT4W_E_NO; }
    e->gen = w->ahora ? w->ahora() * 2654435761u : 0x50AA420u;
    return 0;
}
void ext4w_cierra(struct ext4w *e)
{
    if (e->sucios && e->gd) (void)sb_escribe(e);
    if (e->gd) e->v->io.free(e->gd);
    if (e->b1) e->v->io.free(e->b1);
    e->gd = 0; e->b1 = e->b2 = e->b3 = 0;
}
uint64_t ext4w_libre(const struct ext4w *e)
{
    uint64_t l = r32(e->sb + 0x0C) | ((e->v->incompat & II_64BIT) ? (uint64_t)r32(e->sb + 0x158) << 32 : 0);
    uint64_t res = r32(e->sb + 0x08) | ((e->v->incompat & II_64BIT) ? (uint64_t)r32(e->sb + 0x154) << 32 : 0);
    return l > res ? (l - res) * e->v->bs : 0;
}

/* ---------------------------------------------------------------- mapas de bits */
static uint64_t g_ini(struct ext4w *e, uint32_t g) { return (uint64_t)e->v->first_data + (uint64_t)g * e->v->bpg; }
static uint32_t g_largo(struct ext4w *e, uint32_t g) { uint64_t a = g_ini(e, g), n = e->v->blocks - a; return n < e->v->bpg ? (uint32_t)n : e->v->bpg; }
static void pon_bit(uint8_t *m, uint32_t i) { m[i / 8u] |= (uint8_t)(1u << (i % 8u)); }
static int bit(const uint8_t *m, uint32_t i) { return m[i / 8u] >> (i % 8u) & 1; }
static void quita_bit(uint8_t *m, uint32_t i) { m[i / 8u] &= (uint8_t)~(1u << (i % 8u)); }
/* el mapa de bloques de un grupo (si no estaba inicializado, se calcula como hace mke2fs) */
static int mapa_bloques(struct ext4w *e, uint32_t g, uint8_t *m)
{
    struct ext4_vol *v = e->v;
    if (!(r16(gd(e, g) + 0x12) & BG_BLOCK_UNINIT)) return lee_b(e, g_bb(e, g), m);
    set0(m, v->bs);
    uint64_t a = g_ini(e, g); uint32_t n = g_largo(e, g);
    if (ext4_grupo_con_super(v, g)) { uint32_t k = 1u + e->gd_blocks + r16(e->sb + 0xCE); for (uint32_t i = 0; i < k && i < n; i++) pon_bit(m, i); }
    uint32_t itb = (v->ipg * v->isize + v->bs - 1u) / v->bs;
    for (uint32_t h = 0; h < v->ngroups; h++) {
        uint64_t x[3] = { g_bb(e, h), g_ib(e, h), g_it(e, h) };
        for (int k = 0; k < 3; k++) {
            uint32_t len = k == 2 ? itb : 1u;
            for (uint32_t i = 0; i < len; i++) if (x[k] + i >= a && x[k] + i < a + n) pon_bit(m, (uint32_t)(x[k] + i - a));
        }
    }
    for (uint32_t i = n; i < v->bs * 8u; i++) pon_bit(m, i);
    return 0;
}
static int escribe_mapa_bloques(struct ext4w *e, uint32_t g, uint8_t *m)
{
    uint8_t *d = gd(e, g);
    w16(d + 0x12, r16(d + 0x12) & ~BG_BLOCK_UNINIT);
    if (e->csum) { uint32_t c = c32(e->seed, m, e->cpg / 8u); w16(d + 0x18, c & 0xFFFFu); if (e->v->dsize >= 64u) w16(d + 0x38, c >> 16); }
    int r = esc_b(e, g_bb(e, g), m, 1); if (r) return r;
    return gd_escribe(e, g);
}
static int mapa_inodos(struct ext4w *e, uint32_t g, uint8_t *m)
{
    if (!(r16(gd(e, g) + 0x12) & BG_INODE_UNINIT)) return lee_b(e, g_ib(e, g), m);
    set0(m, e->v->bs);
    for (uint32_t i = e->v->ipg; i < e->v->bs * 8u; i++) pon_bit(m, i);
    return 0;
}
static int escribe_mapa_inodos(struct ext4w *e, uint32_t g, uint8_t *m)
{
    uint8_t *d = gd(e, g);
    w16(d + 0x12, r16(d + 0x12) & ~BG_INODE_UNINIT);
    if (e->csum) { uint32_t c = c32(e->seed, m, e->v->ipg / 8u); w16(d + 0x1A, c & 0xFFFFu); if (e->v->dsize >= 64u) w16(d + 0x3A, c >> 16); }
    int r = esc_b(e, g_ib(e, g), m, 1); if (r) return r;
    return gd_escribe(e, g);
}

/* reserva hasta quiero bloques seguidos, lo mas cerca posible de objetivo: *pb y *n. Primero busca un hueco de un tamano decente
 * (para no trocear el archivo en mil pedazos) y solo si no lo hay se conforma con huecos pequenos */
static int reserva(struct ext4w *e, uint64_t objetivo, uint32_t quiero, uint64_t *pb, uint32_t *n)
{
    struct ext4_vol *v = e->v;
    if (!quiero) return EXT4_E_ARG;
    uint64_t res = r32(e->sb + 0x08) | ((v->incompat & II_64BIT) ? (uint64_t)r32(e->sb + 0x154) << 32 : 0), hay = sb_libres(e);
    if (hay <= res) return EXT4W_E_LLENO;                                /* lo reservado para root se deja: que el Linux de ese disco siga arrancando */
    if (quiero > hay - res) quiero = (uint32_t)(hay - res);
    if (objetivo < v->first_data || objetivo >= v->blocks) objetivo = v->first_data;
    uint32_t g0 = (uint32_t)((objetivo - v->first_data) / v->bpg);
    for (uint32_t minimo = quiero < 64u ? quiero : 64u;; minimo = 1) {
        for (uint32_t k = 0; k <= v->ngroups; k++) {
            uint32_t g = (g0 + k) % v->ngroups;
            if (g_n(e, g, 0x0C) < minimo) continue;
            uint8_t *m = e->b2;
            int r = mapa_bloques(e, g, m); if (r) return r;
            uint32_t len = g_largo(e, g), off = (uint32_t)((objetivo - v->first_data) % v->bpg);
            uint32_t desde = k == 0 ? off : 0, hasta = k == v->ngroups ? off : len;   /* al final, el principio del primer grupo */
            for (uint32_t i = desde; i < hasta;) {
                if (bit(m, i)) { i++; continue; }
                uint32_t j = i;
                while (j < len && !bit(m, j) && j - i < quiero) j++;
                if (j - i < minimo) { i = j; continue; }
                for (uint32_t x = i; x < j; x++) pon_bit(m, x);
                g_pon(e, g, 0x0C, g_n(e, g, 0x0C) - (j - i));
                r = escribe_mapa_bloques(e, g, m); if (r) return r;
                sb_pon_libres(e, sb_libres(e) - (j - i));
                *pb = g_ini(e, g) + i; *n = j - i;
                return 0;
            }
        }
        if (minimo == 1) break;
    }
    return EXT4W_E_LLENO;
}
static int libera(struct ext4w *e, uint64_t pb, uint64_t n)
{
    struct ext4_vol *v = e->v;
    while (n) {
        uint32_t g = (uint32_t)((pb - v->first_data) / v->bpg), i = (uint32_t)((pb - v->first_data) % v->bpg);
        uint8_t *m = e->b2;
        int r = mapa_bloques(e, g, m); if (r) return r;
        uint32_t k = 0;
        while (n && i < v->bpg) { if (bit(m, i)) { quita_bit(m, i); k++; } i++; pb++; n--; }
        g_pon(e, g, 0x0C, g_n(e, g, 0x0C) + k);
        r = escribe_mapa_bloques(e, g, m); if (r) return r;
        sb_pon_libres(e, sb_libres(e) + k);
    }
    return 0;
}
static int nuevo_inodo(struct ext4w *e, uint32_t padre, int carpeta, uint32_t *ino)
{
    struct ext4_vol *v = e->v;
    uint32_t g0 = (padre - 1u) / v->ipg;
    uint32_t primero = r32(e->sb + 0x54);
    for (uint32_t k = 0; k < v->ngroups; k++) {
        uint32_t g = (g0 + k) % v->ngroups;
        if (!g_n(e, g, 0x0E)) continue;
        uint8_t *m = e->b2;
        int r = mapa_inodos(e, g, m); if (r) return r;
        for (uint32_t i = 0; i < v->ipg; i++) {
            if (bit(m, i)) continue;
            uint32_t n = g * v->ipg + i + 1u;
            if (n < primero) continue;
            pon_bit(m, i);
            g_pon(e, g, 0x0E, g_n(e, g, 0x0E) - 1u);
            if (carpeta) g_pon(e, g, 0x10, g_n(e, g, 0x10) + 1u);
            if (e->csum || e->gdt_csum) { uint32_t un = g_n(e, g, 0x1C); if (i >= v->ipg - un) g_pon(e, g, 0x1C, v->ipg - i - 1u); }
            r = escribe_mapa_inodos(e, g, m); if (r) return r;
            w32(e->sb + 0x10, r32(e->sb + 0x10) - 1u); e->sucios = 1;
            *ino = n;
            return 0;
        }
    }
    return EXT4W_E_LLENO;
}
static int suelta_inodo(struct ext4w *e, uint32_t ino, int carpeta)
{
    struct ext4_vol *v = e->v;
    uint32_t g = (ino - 1u) / v->ipg, i = (ino - 1u) % v->ipg;
    uint8_t *m = e->b2;
    int r = mapa_inodos(e, g, m); if (r) return r;
    if (!bit(m, i)) return 0;
    quita_bit(m, i);
    g_pon(e, g, 0x0E, g_n(e, g, 0x0E) + 1u);
    if (carpeta) g_pon(e, g, 0x10, g_n(e, g, 0x10) - 1u);
    r = escribe_mapa_inodos(e, g, m); if (r) return r;
    w32(e->sb + 0x10, r32(e->sb + 0x10) + 1u); e->sucios = 1;
    return 0;
}

/* ---------------------------------------------------------------- inodos */
static int ino_pos(struct ext4w *e, uint32_t ino, uint64_t *b, uint32_t *off)
{
    struct ext4_vol *v = e->v;
    if (ino < 1 || ino > v->inodes) return EXT4_E_CORRUPT;
    uint32_t g = (ino - 1u) / v->ipg; uint64_t byte = (uint64_t)((ino - 1u) % v->ipg) * v->isize;
    *b = g_it(e, g) + byte / v->bs; *off = (uint32_t)(byte % v->bs);
    return 0;
}
static int lee_ino(struct ext4w *e, uint32_t ino, uint8_t *in)
{
    uint64_t b; uint32_t off; int r = ino_pos(e, ino, &b, &off); if (r) return r;
    r = lee_b(e, b, e->b3); if (r) return r;
    cpy(in, e->b3 + off, e->v->isize);
    return 0;
}
static int esc_ino(struct ext4w *e, uint32_t ino, uint8_t *in)
{
    uint64_t b; uint32_t off; int r = ino_pos(e, ino, &b, &off); if (r) return r;
    ino_suma(e, ino, in);
    r = lee_b(e, b, e->b3); if (r) return r;
    cpy(e->b3 + off, in, e->v->isize);
    return esc_b(e, b, e->b3, 1);
}
static uint64_t ino_tam(const uint8_t *in) { return r32(in + 4) | (uint64_t)r32(in + 0x6C) << 32; }
static void ino_pon_tam(uint8_t *in, uint64_t t) { w32(in + 4, (uint32_t)t); w32(in + 0x6C, (uint32_t)(t >> 32)); }
static uint64_t ino_bloques(const uint8_t *in) { return r32(in + 0x1C) | (uint64_t)r16(in + 0x74) << 32; }   /* en sectores de 512 */
static void ino_pon_bloques(uint8_t *in, uint64_t n) { w32(in + 0x1C, (uint32_t)n); w16(in + 0x74, (uint32_t)(n >> 32)); }
static void ino_nuevo(struct ext4w *e, uint8_t *in, uint16_t modo, const uint8_t *padre)
{
    uint32_t t = e->w.ahora ? e->w.ahora() : 0;
    set0(in, e->v->isize);
    w16(in, modo);
    w16(in + 2, r16(padre + 2)); w16(in + 0x18, r16(padre + 0x18)); w16(in + 0x78, r16(padre + 0x78)); w16(in + 0x7A, r16(padre + 0x7A));   /* el dueno de la carpeta */
    w32(in + 8, t); w32(in + 0x0C, t); w32(in + 0x10, t);
    w32(in + 0x20, FL_EXTENTS);
    w16(in + 0x28, EXT_MAGIA); w16(in + 0x2A, 0); w16(in + 0x2C, 4); w16(in + 0x2E, 0);
    e->gen = e->gen * 1103515245u + 12345u;
    w32(in + 0x64, e->gen);
    if (e->v->isize > 128u) { uint32_t ex = r16(e->sb + 0x15E); if (ex < 32u) ex = 32u; if (128u + ex > e->v->isize) ex = e->v->isize - 128u; w16(in + 0x80, ex); if (ex >= 0x18u) w32(in + 0x90, t); }
}

/* ---------------------------------------------------------------- extensiones (de un inodo nuestro o de una carpeta) */
/* el arbol se guarda con profundidad 0 (4 en el inodo), 1 (hasta 4 hojas) o 2 (hasta 4 bloques indice): sobra para lo que se escribe */
struct ext { uint32_t lb, len; uint64_t pb; };
struct lista { struct ext *x; uint32_t n, cap; uint64_t *t; uint32_t nt, tcap; };   /* extensiones y bloques del arbol */
#define EXTS_MAX (1u << 18)
static int crece(struct ext4w *e, void **p, uint32_t *cap, uint32_t tam, uint32_t quiero)
{
    if (quiero <= *cap) return 0;
    if (quiero > EXTS_MAX) return EXT4W_E_TROZOS;
    uint32_t nc = *cap ? *cap : 64u; while (nc < quiero) nc *= 2u;
    void *q = e->v->io.alloc(nc * tam); if (!q) return EXT4_E_NOMEM;
    if (*p) { cpy(q, *p, *cap * tam); e->v->io.free(*p); }
    *p = q; *cap = nc;
    return 0;
}
static int mete(struct ext4w *e, struct lista *l, uint32_t lb, uint32_t len, uint64_t pb)
{
    int r = crece(e, (void **)&l->x, &l->cap, (uint32_t)sizeof *l->x, l->n + 1u); if (r) return r;
    l->x[l->n].lb = lb; l->x[l->n].len = len; l->x[l->n].pb = pb; l->n++;
    return 0;
}
static int mete_t(struct ext4w *e, struct lista *l, uint64_t b)
{
    int r = crece(e, (void **)&l->t, &l->tcap, 8u, l->nt + 1u); if (r) return r;
    l->t[l->nt++] = b;
    return 0;
}
static void suelta_lista(struct ext4w *e, struct lista *l)
{
    if (l->x) e->v->io.free(l->x);
    if (l->t) e->v->io.free(l->t);
    set0(l, sizeof *l);
}
static int recorre(struct ext4w *e, const uint8_t *h, uint32_t prof, struct lista *l)
{
    if (r16(h) != EXT_MAGIA || r16(h + 6) != prof) return EXT4_E_CORRUPT;
    uint32_t en = r16(h + 2);
    if (en > r16(h + 4)) return EXT4_E_CORRUPT;
    for (uint32_t i = 0; i < en; i++) {
        const uint8_t *p = h + 12 + i * 12u;
        int r;
        if (!prof) { r = mete(e, l, r32(p), r16(p + 4), r32(p + 8) | (uint64_t)r16(p + 6) << 32); if (r) return r; continue; }
        uint64_t hb = r32(p + 4) | (uint64_t)r16(p + 8) << 32;
        r = mete_t(e, l, hb); if (r) return r;
        uint8_t *b = e->v->io.alloc(e->v->bs); if (!b) return EXT4_E_NOMEM;
        r = lee_b(e, hb, b);
        if (!r) r = recorre(e, b, prof - 1u, l);
        e->v->io.free(b);
        if (r) return r;
    }
    return 0;
}
/* todas las extensiones de un inodo (y los bloques de su arbol) */
static int lee_exts(struct ext4w *e, const uint8_t *in, struct lista *l)
{
    set0(l, sizeof *l);
    uint32_t prof = r16(in + 0x28 + 6);
    if (prof > 2u) return EXT4W_E_TROZOS;
    int r = recorre(e, in + 0x28, prof, l);
    if (r) suelta_lista(e, l);
    return r;
}
static void pon_ent(uint8_t *p, const struct ext *x) { w32(p, x->lb); w16(p + 4, x->len); w16(p + 6, (uint32_t)(x->pb >> 32)); w32(p + 8, (uint32_t)x->pb); }
static void pon_idx(uint8_t *p, uint32_t lb, uint64_t b) { w32(p, lb); w32(p + 4, (uint32_t)b); w16(p + 8, (uint32_t)(b >> 32)); w16(p + 10, 0); }
static void cabeza(uint8_t *h, uint32_t n, uint32_t max, uint32_t prof) { w16(h, EXT_MAGIA); w16(h + 2, n); w16(h + 4, max); w16(h + 6, prof); w32(h + 8, 0); }
/* escribe las extensiones x[0..n) en el inodo; reutiliza los bloques del arbol viejo (viejas) y pide o suelta los que falten o sobren,
 * apuntandolos en i_blocks */
static int pon_exts(struct ext4w *e, uint32_t ino, uint8_t *in, const struct ext *x, uint32_t n, const uint64_t *viejas, uint32_t nviejas)
{
    struct ext4_vol *v = e->v;
    uint8_t *h = in + 0x28;
    uint32_t ph = (v->bs - 12u - (e->csum ? 4u : 0u)) / 12u, gen = r32(in + 0x64);
    uint32_t nh = n <= 4u ? 0 : (n + ph - 1u) / ph;                       /* hojas */
    uint32_t ni = nh <= 4u ? 0 : (nh + ph - 1u) / ph;                     /* bloques indice */
    if (ni > 4u) return EXT4W_E_TROZOS;
    uint32_t nt = nh + ni;
    uint64_t *t = 0; uint32_t tcap = 0;
    if (nt) { int r = crece(e, (void **)&t, &tcap, 8u, nt); if (r) return r; }
    for (uint32_t i = 0; i < nt; i++) {
        if (i < nviejas) { t[i] = viejas[i]; continue; }
        uint32_t got; int r = reserva(e, i ? t[i - 1] + 1u : x[0].pb, 1, &t[i], &got);
        if (r) { for (uint32_t k = nviejas; k < i; k++) { (void)libera(e, t[k], 1); ino_pon_bloques(in, ino_bloques(in) - v->spb); } v->io.free(t); return r; }
        ino_pon_bloques(in, ino_bloques(in) + v->spb);
    }
    for (uint32_t i = nt; i < nviejas; i++) { int r = libera(e, viejas[i], 1); if (r) { if (t) v->io.free(t); return r; } ino_pon_bloques(in, ino_bloques(in) - v->spb); }
    int r = 0;
    set0(h, 60);
    if (!nh) {
        cabeza(h, n, 4, 0);
        for (uint32_t i = 0; i < n; i++) pon_ent(h + 12 + i * 12u, &x[i]);
        return 0;
    }
    uint8_t *bl = e->b3;
    for (uint32_t k = 0; k < nh && !r; k++) {                            /* las hojas */
        uint32_t a = k * ph, b = a + ph < n ? a + ph : n;
        set0(bl, v->bs); cabeza(bl, b - a, ph, 0);
        for (uint32_t i = a; i < b; i++) pon_ent(bl + 12 + (i - a) * 12u, &x[i]);
        ext_suma(e, ino, gen, bl);
        r = esc_b(e, t[k], bl, 1);
    }
    if (!r && !ni) {
        cabeza(h, nh, 4, 1);
        for (uint32_t k = 0; k < nh; k++) pon_idx(h + 12 + k * 12u, x[k * ph].lb, t[k]);
    }
    for (uint32_t j = 0; j < ni && !r; j++) {                            /* los indices, si hacen falta */
        uint32_t a = j * ph, b = a + ph < nh ? a + ph : nh;
        set0(bl, v->bs); cabeza(bl, b - a, ph, 1);
        for (uint32_t k = a; k < b; k++) pon_idx(bl + 12 + (k - a) * 12u, x[k * ph].lb, t[k]);
        ext_suma(e, ino, gen, bl);
        r = esc_b(e, t[nh + j], bl, 1);
    }
    if (!r && ni) {
        cabeza(h, ni, 4, 2);
        for (uint32_t j = 0; j < ni; j++) pon_idx(h + 12 + j * 12u, x[j * ph * ph].lb, t[nh + j]);
    }
    v->io.free(t);
    return r;
}

/* ---------------------------------------------------------------- rutas */
static int parte(const char *ruta, char *dir, uint32_t cap, const char **nombre)
{
    uint32_t n = sl(ruta);
    while (n > 1 && ruta[n - 1] == '/') n--;
    uint32_t i = n; while (i > 0 && ruta[i - 1] != '/') i--;
    if (i == n || n - i > 255u) return EXT4_E_ARG;
    uint32_t dl = i > 1 ? i - 1u : 0; if (dl + 1u > cap) return EXT4_E_ARG;
    cpy(dir, ruta, dl); dir[dl] = 0;
    *nombre = ruta + i;
    return (int)(n - i);
}
static int carpeta_ok(const uint8_t *in)
{
    uint32_t fl = r32(in + 0x20);
    if ((r16(in) & 0xF000u) != 0x4000u) return EXT4_E_NOTDIR;
    if (fl & (FL_INDEX | FL_INLINE | FL_ENCRYPT | FL_CASEFOLD) || !(fl & FL_EXTENTS)) return EXT4W_E_CARPETA;
    return 0;
}
/* pone (nombre -> ino) en la carpeta padre (lineal, con extensiones) */
static int pon_entrada(struct ext4w *e, uint32_t padre, const char *nom, uint32_t nl, uint32_t ino, uint8_t tipo)
{
    struct ext4_vol *v = e->v;
    uint8_t pin[1024]; int r = lee_ino(e, padre, pin); if (r) return r;
    r = carpeta_ok(pin); if (r) return r;
    uint32_t gen = r32(pin + 0x64), lim = e->csum ? v->bs - 12u : v->bs, quiero = (8u + nl + 3u) & ~3u;
    uint64_t nb = ino_tam(pin) / v->bs, ultimo = 0;
    for (uint64_t lb = 0; lb < nb; lb++) {
        uint64_t pb, cont;
        r = ext4_map(v, padre, lb, &pb, &cont); if (r) return r;
        if (!pb) continue;
        ultimo = pb;
        uint8_t *b = e->b1;
        r = lee_b(e, pb, b); if (r) return r;
        for (uint32_t p = 0; p + 8u <= lim;) {
            uint32_t ei = r32(b + p), rl = r16(b + p + 4), el = b[p + 6];
            if (rl < 8u || p + rl > lim + (e->csum ? 0u : 0u) || (rl & 3u)) break;
            uint32_t usado = ei ? (8u + el + 3u) & ~3u : 0;
            if (rl - usado >= quiero) {
                uint32_t q = p;
                if (ei) { w16(b + p + 4, usado); q = p + usado; w16(b + q + 4, rl - usado); }
                w32(b + q, ino); b[q + 6] = (uint8_t)nl; b[q + 7] = tipo; cpy(b + q + 8, nom, nl);
                dir_suma(e, padre, gen, b);
                return esc_b(e, pb, b, 1);
            }
            p += rl;
        }
    }
    /* no cabe: un bloque mas para la carpeta */
    struct lista l;
    r = lee_exts(e, pin, &l);
    if (r) return r == EXT4W_E_TROZOS ? EXT4W_E_CARPETA : r;
    uint64_t pb; uint32_t got;
    r = reserva(e, ultimo ? ultimo + 1u : 0, 1, &pb, &got); if (r) { suelta_lista(e, &l); return r; }
    uint8_t *b = e->b1; set0(b, v->bs);
    w32(b, ino); w16(b + 4, lim); b[6] = (uint8_t)nl; b[7] = tipo; cpy(b + 8, nom, nl);
    dir_suma(e, padre, gen, b);
    r = esc_b(e, pb, b, 1);
    struct ext *u = l.n ? &l.x[l.n - 1] : 0;
    if (r) { }
    else if (u && u->pb + u->len == pb && u->lb + u->len == nb && u->len < EXT_LARGO) u->len++;
    else r = mete(e, &l, (uint32_t)nb, 1, pb);
    if (!r) r = pon_exts(e, padre, pin, l.x, l.n, l.t, l.nt);
    suelta_lista(e, &l);
    if (r) { (void)libera(e, pb, 1); return r == EXT4W_E_TROZOS ? EXT4W_E_CARPETA : r; }
    ino_pon_tam(pin, (nb + 1u) * v->bs);
    ino_pon_bloques(pin, ino_bloques(pin) + v->spb);
    uint32_t t = e->w.ahora ? e->w.ahora() : 0; w32(pin + 0x0C, t); w32(pin + 0x10, t);
    return esc_ino(e, padre, pin);
}
static int quita_entrada(struct ext4w *e, uint32_t padre, const char *nom, uint32_t nl, uint32_t *ino)
{
    struct ext4_vol *v = e->v;
    uint8_t pin[1024]; int r = lee_ino(e, padre, pin); if (r) return r;
    r = carpeta_ok(pin); if (r) return r;
    uint32_t gen = r32(pin + 0x64), lim = e->csum ? v->bs - 12u : v->bs;
    uint64_t nb = ino_tam(pin) / v->bs;
    for (uint64_t lb = 0; lb < nb; lb++) {
        uint64_t pb, cont;
        r = ext4_map(v, padre, lb, &pb, &cont); if (r) return r;
        if (!pb) continue;
        uint8_t *b = e->b1;
        r = lee_b(e, pb, b); if (r) return r;
        for (uint32_t p = 0, ant = UINT32_MAX; p + 8u <= lim;) {
            uint32_t ei = r32(b + p), rl = r16(b + p + 4), el = b[p + 6];
            if (rl < 8u || p + rl > lim || (rl & 3u)) break;
            if (ei && el == nl) {
                uint32_t k = 0; while (k < nl && b[p + 8 + k] == (uint8_t)nom[k]) k++;
                if (k == nl) {
                    *ino = ei;
                    if (ant != UINT32_MAX) w16(b + ant + 4, r16(b + ant + 4) + rl);
                    else w32(b + p, 0);
                    dir_suma(e, padre, gen, b);
                    return esc_b(e, pb, b, 1);
                }
            }
            ant = p; p += rl;
        }
    }
    return EXT4_E_NOENT;
}

/* ---------------------------------------------------------------- lo que se usa desde fuera */
static int busca_padre(struct ext4w *e, const char *ruta, uint32_t *padre, const char **nom, uint32_t *nl)
{
    char dir[EXT4_PATH_MAX];
    int n = parte(ruta, dir, sizeof dir, nom); if (n <= 0) return EXT4_E_ARG;
    *nl = (uint32_t)n;
    for (uint32_t i = 0; i < *nl; i++) if (!(*nom)[i]) return EXT4_E_ARG;
    if ((*nl == 1 && (*nom)[0] == '.') || (*nl == 2 && (*nom)[0] == '.' && (*nom)[1] == '.')) return EXT4_E_ARG;
    olvida(e->v);
    struct ext4_dirent d;
    int r = ext4_stat(e->v, dir, &d); if (r) return r;
    if (!d.is_dir) return EXT4_E_NOTDIR;
    *padre = d.ino;
    return 0;
}
static int ya_esta(struct ext4w *e, const char *ruta, struct ext4_dirent *d) { olvida(e->v); return ext4_stat(e->v, ruta, d) == 0; }

int ext4w_mkdir(struct ext4w *e, const char *ruta)
{
    struct ext4_vol *v = e->v;
    struct ext4_dirent d;
    if (ya_esta(e, ruta, &d)) return d.is_dir ? 0 : EXT4W_E_EXISTE;
    uint32_t padre, nl; const char *nom;
    int r = busca_padre(e, ruta, &padre, &nom, &nl); if (r) return r;
    uint8_t pin[1024]; r = lee_ino(e, padre, pin); if (r) return r;
    r = carpeta_ok(pin); if (r) return r;
    uint32_t ino; r = nuevo_inodo(e, padre, 1, &ino); if (r) return r;
    uint64_t pb; uint32_t got;
    r = reserva(e, g_it(e, (ino - 1u) / v->ipg), 1, &pb, &got); if (r) { (void)suelta_inodo(e, ino, 1); return r; }
    uint8_t in[1024]; ino_nuevo(e, in, 0x41EDu, pin);
    w16(in + 0x1A, 2);
    uint8_t *b = e->b1; set0(b, v->bs);
    uint32_t lim = e->csum ? v->bs - 12u : v->bs;
    w32(b, ino); w16(b + 4, 12); b[6] = 1; b[7] = 2; b[8] = '.';
    w32(b + 12, padre); w16(b + 16, lim - 12u); b[18] = 2; b[19] = 2; b[20] = '.'; b[21] = '.';
    dir_suma(e, ino, r32(in + 0x64), b);
    r = esc_b(e, pb, b, 1); if (r) return r;
    struct ext x = { 0, 1, pb };
    r = pon_exts(e, ino, in, &x, 1, 0, 0); if (r) return r;
    ino_pon_tam(in, v->bs); ino_pon_bloques(in, v->spb);
    r = esc_ino(e, ino, in); if (r) return r;
    r = pon_entrada(e, padre, nom, nl, ino, 2); if (r) return r;
    r = lee_ino(e, padre, pin); if (r) return r;                         /* la de arriba: un enlace mas (..) */
    uint32_t links = r16(pin + 0x1A);
    if (links >= 64999u && (v->ro_compat & IR_DIR_NLINK)) w16(pin + 0x1A, 1); else if (links > 1u) w16(pin + 0x1A, links + 1u);
    return esc_ino(e, padre, pin);
}
int ext4w_crea(struct ext4w *e, const char *ruta, struct ext4w_arch *a)
{
    struct ext4_dirent d;
    set0(a, sizeof *a);
    if (ya_esta(e, ruta, &d)) return EXT4W_E_EXISTE;
    uint32_t padre, nl; const char *nom;
    int r = busca_padre(e, ruta, &padre, &nom, &nl); if (r) return r;
    uint8_t pin[1024]; r = lee_ino(e, padre, pin); if (r) return r;
    r = carpeta_ok(pin); if (r) return r;
    uint32_t ino; r = nuevo_inodo(e, padre, 0, &ino); if (r) return r;
    ino_nuevo(e, a->in, 0x81A4u, pin);
    w16(a->in + 0x1A, 1);
    r = esc_ino(e, ino, a->in); if (r) { (void)suelta_inodo(e, ino, 0); return r; }
    r = pon_entrada(e, padre, nom, nl, ino, 1); if (r) { (void)suelta_inodo(e, ino, 0); return r; }
    a->ino = ino; a->padre = padre; a->ok = 1;
    a->cola = e->v->io.alloc(e->v->bs);
    if (!a->cola) return EXT4_E_NOMEM;
    return 0;
}
/* las extensiones del archivo que se escribe van en la memoria de a */
static int datos(struct ext4w *e, struct ext4w_arch *a, const uint8_t *d, uint32_t nbloques)
{
    struct ext4_vol *v = e->v;
    struct lista *xa = a->exts;
    if (!xa) {
        xa = v->io.alloc((uint32_t)sizeof *xa); if (!xa) return EXT4_E_NOMEM;
        set0(xa, sizeof *xa);
        a->exts = xa;
    }
    while (nbloques) {
        uint64_t pb; uint32_t got;
        uint32_t quiero = nbloques > EXT_LARGO ? EXT_LARGO : nbloques;
        int r = reserva(e, a->ultimo ? a->ultimo + 1u : g_it(e, (a->ino - 1u) / v->ipg), quiero, &pb, &got); if (r) return r;
        r = esc_b(e, pb, d, got); if (r) { (void)libera(e, pb, got); return r; }
        uint32_t lb = (uint32_t)a->bloques;
        struct ext *u = xa->n ? &xa->x[xa->n - 1] : 0;
        if (u && u->pb + u->len == pb && u->lb + u->len == lb && u->len + got <= EXT_LARGO) u->len += got;
        else { r = mete(e, xa, lb, got, pb); if (r) { (void)libera(e, pb, got); return r; } }
        a->bloques += got; a->ultimo = pb + got - 1u;
        ino_pon_bloques(a->in, ino_bloques(a->in) + (uint64_t)got * v->spb);
        d += (uint64_t)got * v->bs; nbloques -= got;
    }
    return 0;
}
int ext4w_escribe(struct ext4w *e, struct ext4w_arch *a, const void *dd, uint32_t n)
{
    struct ext4_vol *v = e->v;
    const uint8_t *d = dd;
    if (!a->ok) return EXT4_E_ARG;
    while (n) {
        if (a->ncola || n < v->bs) {
            uint32_t k = v->bs - a->ncola < n ? v->bs - a->ncola : n;
            cpy(a->cola + a->ncola, d, k); a->ncola += k; d += k; n -= k; a->tam += k;
            if (a->ncola == v->bs) { int r = datos(e, a, a->cola, 1); if (r) return r; a->ncola = 0; }
            continue;
        }
        uint32_t nb = n / v->bs;
        int r = datos(e, a, d, nb); if (r) return r;
        d += (uint64_t)nb * v->bs; n -= nb * v->bs; a->tam += (uint64_t)nb * v->bs;
    }
    return 0;
}
int ext4w_termina(struct ext4w *e, struct ext4w_arch *a)
{
    struct ext4_vol *v = e->v;
    if (!a->ok) return EXT4_E_ARG;
    int r = 0;
    if (a->ncola) { set0(a->cola + a->ncola, v->bs - a->ncola); r = datos(e, a, a->cola, 1); a->ncola = 0; }
    struct lista *xa = a->exts;
    if (!r) r = pon_exts(e, a->ino, a->in, xa ? xa->x : 0, xa ? xa->n : 0, 0, 0);
    if (r && xa) {                                                       /* no se pudo apuntar donde estan sus datos: se sueltan y queda vacio */
        for (uint32_t i = 0; i < xa->n; i++) (void)libera(e, xa->x[i].pb, xa->x[i].len);
        xa->n = 0; a->tam = 0;
        ino_pon_bloques(a->in, 0);
        set0(a->in + 0x28, 60); cabeza(a->in + 0x28, 0, 4, 0);
        ino_pon_tam(a->in, 0);
        (void)esc_ino(e, a->ino, a->in);
    }
    if (!r) {
        ino_pon_tam(a->in, a->tam);
        if (a->tam > 0x7FFFFFFFull && !(r32(e->sb + 0x64) & IR_LARGE)) { w32(e->sb + 0x64, r32(e->sb + 0x64) | IR_LARGE); e->sucios = 1; }
        r = esc_ino(e, a->ino, a->in);
    }
    if (xa) { suelta_lista(e, xa); v->io.free(xa); }
    a->exts = 0;
    if (a->cola) v->io.free(a->cola);
    a->cola = 0; a->ok = 0;
    if (e->sucios) { int r2 = sb_escribe(e); if (!r) r = r2; }
    return r;
}
int ext4w_fecha(struct ext4w *e, const char *ruta, int64_t mtime)
{
    struct ext4_dirent d;
    if (!ya_esta(e, ruta, &d)) return EXT4_E_NOENT;
    uint8_t in[1024]; int r = lee_ino(e, d.ino, in); if (r) return r;
    w32(in + 0x10, (uint32_t)mtime);
    if (e->v->isize > 128u && r16(in + 0x80) >= 0x0Cu) w32(in + 0x88, (uint32_t)((mtime - (int64_t)(int32_t)(uint32_t)mtime) >> 32) & 3u);
    return esc_ino(e, d.ino, in);
}
int ext4w_borra(struct ext4w *e, const char *ruta)
{
    uint32_t padre, nl; const char *nom;
    int r = busca_padre(e, ruta, &padre, &nom, &nl); if (r) return r;
    struct ext4_dirent d;
    if (!ya_esta(e, ruta, &d)) return EXT4_E_NOENT;
    if (!d.ino || d.is_dir || d.is_link || d.is_special) return EXT4_E_ARG;
    uint8_t in[1024]; r = lee_ino(e, d.ino, in); if (r) return r;
    if (!(r32(in + 0x20) & FL_EXTENTS) || r16(in + 0x1A) != 1u) return EXT4_E_ARG;   /* solo los nuestros: con un solo nombre */
    struct lista l;
    r = lee_exts(e, in, &l); if (r) return r;
    uint32_t ino;
    r = quita_entrada(e, padre, nom, nl, &ino);
    for (uint32_t i = 0; i < l.n && !r; i++) if (l.x[i].len <= EXT_LARGO) r = libera(e, l.x[i].pb, l.x[i].len);
    for (uint32_t i = 0; i < l.nt && !r; i++) r = libera(e, l.t[i], 1);
    suelta_lista(e, &l);
    if (r) return r;
    uint32_t t = e->w.ahora ? e->w.ahora() : 1;
    w16(in + 0x1A, 0); w32(in + 0x14, t ? t : 1); ino_pon_tam(in, 0); ino_pon_bloques(in, 0);
    set0(in + 0x28, 60); w16(in + 0x28, EXT_MAGIA); w16(in + 0x2C, 4);
    r = esc_ino(e, d.ino, in); if (r) return r;
    r = suelta_inodo(e, d.ino, 0); if (r) return r;
    return sb_escribe(e);
}

/* ---------------------------------------------------------------- SOMA_422_EXT4W: borrar cualquier cosa (para cortar)
 * Archivos de Linux (extensiones de cualquier profundidad o bloques indirectos, en linea, enlaces, especiales, con enlaces duros o
 * con atributos en su bloque) y carpetas enteras, tambien con indice (htree). Primero se quita el nombre y luego se sueltan sus
 * bloques y su inodo: si se corta la luz, como mucho queda un inodo suelto que e2fsck recoge. */
#define EA_MAGIA 0xEA020000u
static int en_rango(struct ext4w *e, uint64_t b, uint64_t n) { return b >= e->v->first_data && n <= e->v->blocks && b <= e->v->blocks - n; }
static int libera_ind(struct ext4w *e, uint64_t b, int nivel)           /* un bloque indirecto y lo que cuelga de el */
{
    if (!b) return 0;
    if (!en_rango(e, b, 1)) return EXT4_E_CORRUPT;
    if (nivel > 0) {
        uint8_t *x = e->v->io.alloc(e->v->bs); if (!x) return EXT4_E_NOMEM;
        int r = lee_b(e, b, x);
        for (uint32_t i = 0; i < e->v->bs / 4u && !r; i++) { uint32_t c = r32(x + i * 4u); if (c) r = nivel > 1 ? libera_ind(e, c, nivel - 1) : en_rango(e, c, 1) ? libera(e, c, 1) : EXT4_E_CORRUPT; }
        e->v->io.free(x);
        if (r) return r;
    }
    return libera(e, b, 1);
}
static int ea_inodo(struct ext4w *e, const uint8_t *p, uint32_t n)      /* 1 si algun atributo guarda su valor en otro inodo */
{
    if (!(e->v->incompat & II_EA_INODE)) return 0;
    for (uint32_t o = 0; o + 16u <= n;) {
        if (!r32(p + o)) break;
        if (r32(p + o + 4)) return 1;
        o += (16u + p[o] + 3u) & ~3u;
    }
    return 0;
}
static uint64_t acl_de(const uint8_t *in) { return r32(in + 0x68) | (uint64_t)r16(in + 0x76) << 32; }
static int mira_xattr(struct ext4w *e, const uint8_t *in)               /* lo que no se sabe borrar */
{
    uint32_t is = e->v->isize;
    if (is > 128u) { uint32_t ex = r16(in + 0x80); if (128u + ex + 4u <= is && r32(in + 128 + ex) == EA_MAGIA && ea_inodo(e, in + 128 + ex + 4, is - 128u - ex - 4u)) return EXT4W_E_ATRIB; }
    uint64_t b = acl_de(in);
    if (b) {
        if (!en_rango(e, b, 1)) return EXT4_E_CORRUPT;
        int r = lee_b(e, b, e->b1); if (r) return r;
        if (r32(e->b1) != EA_MAGIA) return EXT4_E_CORRUPT;
        if (ea_inodo(e, e->b1 + 32, e->v->bs - 32u)) return EXT4W_E_ATRIB;
    }
    return 0;
}
static int suelta_xattr(struct ext4w *e, uint8_t *in)                   /* su bloque de atributos: uno menos que lo usa, o fuera */
{
    uint64_t b = acl_de(in);
    if (!b) return 0;
    int r = lee_b(e, b, e->b1); if (r) return r;
    uint32_t ref = r32(e->b1 + 4);
    if (ref > 1u) {
        w32(e->b1 + 4, ref - 1u);
        if (e->csum) { uint8_t le[8]; w32(le, (uint32_t)b); w32(le + 4, (uint32_t)(b >> 32)); w32(e->b1 + 0x10, 0); w32(e->b1 + 0x10, c32(c32(e->seed, le, 8), e->b1, e->v->bs)); }
        r = esc_b(e, b, e->b1, 1);
    } else r = libera(e, b, 1);
    if (!r) { w32(in + 0x68, 0); w16(in + 0x76, 0); }
    return r;
}
/* todos los bloques de datos (y de su arbol) de un inodo */
static int suelta_datos(struct ext4w *e, uint8_t *in)
{
    uint16_t modo = r16(in); uint32_t fl = r32(in + 0x20), tipo = modo & 0xF000u;
    if (fl & FL_INLINE) return 0;
    if (tipo != 0x8000u && tipo != 0x4000u && tipo != 0xA000u) return 0;   /* dispositivos, tuberias...: no tienen bloques */
    if (tipo == 0xA000u && !(fl & FL_EXTENTS)) {                         /* enlace rapido: el destino esta en el inodo */
        uint64_t sec = ino_bloques(in), acl = acl_de(in) ? e->v->spb : 0;
        if ((fl & FL_HUGE) ? sec == (acl ? 1u : 0u) : sec == acl) return 0;
    }
    int r = 0;
    if (fl & FL_EXTENTS) {
        if (r16(in + 0x28 + 6) > 5u) return EXT4_E_CORRUPT;
        struct lista l; set0(&l, sizeof l);
        r = recorre(e, in + 0x28, r16(in + 0x28 + 6), &l);
        for (uint32_t i = 0; i < l.n && !r; i++) {
            uint32_t n = l.x[i].len > EXT_LARGO ? l.x[i].len - EXT_LARGO : l.x[i].len;   /* las sin inicializar tambien ocupan */
            r = en_rango(e, l.x[i].pb, n) ? libera(e, l.x[i].pb, n) : EXT4_E_CORRUPT;
        }
        for (uint32_t i = 0; i < l.nt && !r; i++) r = en_rango(e, l.t[i], 1) ? libera(e, l.t[i], 1) : EXT4_E_CORRUPT;
        suelta_lista(e, &l);
        return r;
    }
    for (uint32_t i = 0; i < 15u && !r; i++) {                          /* ext2/ext3: 12 directos, indirecto, doble y triple */
        uint32_t b = r32(in + 0x28 + i * 4u);
        if (b) r = i < 12u ? (en_rango(e, b, 1) ? libera(e, b, 1) : EXT4_E_CORRUPT) : libera_ind(e, b, (int)i - 11);
    }
    return r;
}
/* quita el nombre de un trozo de entradas de carpeta (n bytes): 1 si estaba */
static int quita_de(uint8_t *b, uint32_t n, const char *nom, uint32_t nl, uint32_t *ino)
{
    for (uint32_t p = 0, ant = UINT32_MAX; p + 8u <= n;) {
        uint32_t ei = r32(b + p), rl = r16(b + p + 4), el = b[p + 6];
        if (rl < 8u || p + rl > n || (rl & 3u)) break;
        if (ei && el == nl) {
            uint32_t k = 0; while (k < nl && b[p + 8 + k] == (uint8_t)nom[k]) k++;
            if (k == nl) { *ino = ei; if (ant != UINT32_MAX) w16(b + ant + 4, r16(b + ant + 4) + rl); else w32(b + p, 0); return 1; }
        }
        ant = p; p += rl;
    }
    return 0;
}
/* quita el nombre de la carpeta (tambien de las que tienen indice: en las hojas es igual) */
static int quita_nombre(struct ext4w *e, uint32_t padre, const char *nom, uint32_t nl, uint32_t *ino)
{
    struct ext4_vol *v = e->v;
    uint8_t pin[1024]; int r = lee_ino(e, padre, pin); if (r) return r;
    uint32_t fl = r32(pin + 0x20);
    if ((r16(pin) & 0xF000u) != 0x4000u) return EXT4_E_NOTDIR;
    if (fl & FL_ENCRYPT) return EXT4W_E_CARPETA;
    if (fl & FL_INLINE) {                                               /* en linea: en el inodo (y lo que no cabe, en system.data) */
        if (quita_de(pin + 0x2C, 56u, nom, nl, ino)) return esc_ino(e, padre, pin);
        uint32_t is = v->isize, ex = is > 128u ? r16(pin + 0x80) : 0;
        if (is > 128u && 128u + ex + 4u <= is && r32(pin + 128 + ex) == EA_MAGIA) {
            uint8_t *base = pin + 128 + ex + 4; uint32_t n = is - 128u - ex - 4u;
            for (uint32_t o = 0; o + 16u <= n && r32(base + o);) {
                uint32_t vo = r16(base + o + 2), vs = r32(base + o + 8);
                if (base[o] == 4 && base[o + 1] == 7 && base[o + 16] == 'd' && base[o + 17] == 'a' && base[o + 18] == 't' && base[o + 19] == 'a' && vo + vs <= n && vs >= 8u)
                    return quita_de(base + vo, vs, nom, nl, ino) ? esc_ino(e, padre, pin) : EXT4_E_NOENT;
                o += (16u + base[o] + 3u) & ~3u;
            }
        }
        return EXT4_E_NOENT;
    }
    uint32_t gen = r32(pin + 0x64), lim = e->csum ? v->bs - 12u : v->bs;
    uint64_t nb = ino_tam(pin) / v->bs;
    for (uint64_t lb = 0; lb < nb; lb++) {
        uint64_t pb, cont;
        r = ext4_map(v, padre, lb, &pb, &cont); if (r) return r;
        if (!pb) continue;
        uint8_t *b = e->b1;
        r = lee_b(e, pb, b); if (r) return r;
        for (uint32_t p = 0, ant = UINT32_MAX; p + 8u <= lim;) {
            uint32_t ei = r32(b + p), rl = r16(b + p + 4), el = b[p + 6];
            if (rl < 8u || p + rl > lim || (rl & 3u)) break;
            if (ei && el == nl) {
                uint32_t k = 0; while (k < nl && b[p + 8 + k] == (uint8_t)nom[k]) k++;
                if (k == nl) {
                    *ino = ei;
                    if (ant != UINT32_MAX) w16(b + ant + 4, r16(b + ant + 4) + rl);
                    else w32(b + p, 0);
                    dir_suma(e, padre, gen, b);
                    return esc_b(e, pb, b, 1);
                }
            }
            ant = p; p += rl;
        }
    }
    return EXT4_E_NOENT;
}
struct nombres { char *t; uint32_t n, cap; };
static int junta(void *u, const struct ext4_dirent *d)
{
    struct nombres *s = u; uint32_t k = sl(d->name);
    if (s->n + k + 1u > s->cap) return 1;
    cpy(s->t + s->n, d->name, k + 1u); s->n += k + 1u;
    return 0;
}
static int elimina(struct ext4w *e, const char *ruta, int recursivo, volatile int *cancelar, uint32_t *cuantos, int hondo)
{
    struct ext4_vol *v = e->v;
    if (cancelar && *cancelar) return EXT4W_E_CANCELA;
    if (hondo > 64) return EXT4W_E_HONDO;
    struct ext4_dirent d;
    if (!ya_esta(e, ruta, &d)) return EXT4_E_NOENT;
    if (!d.ino || d.ino == 2u || d.ino < r32(e->sb + 0x54) || d.ino == 11u) return EXT4_E_ARG;   /* la raiz, lost+found y los del sistema no */
    int r;
    if (d.is_dir) {
        if (!recursivo) return EXT4_E_ISDIR;
        for (;;) {                                                      /* lo de dentro, a tandas (la lista cambia al borrar) */
            struct nombres s = { 0, 0, 32768u };
            s.t = v->io.alloc(s.cap); if (!s.t) return EXT4_E_NOMEM;
            olvida(v);
            r = ext4_list(v, ruta, junta, &s);
            if (r < 0) { v->io.free(s.t); return r; }
            if (!s.n) { v->io.free(s.t); break; }
            char *hijo = v->io.alloc(EXT4_PATH_MAX); if (!hijo) { v->io.free(s.t); return EXT4_E_NOMEM; }
            r = 0;
            for (uint32_t p = 0; p < s.n && !r; p += sl(s.t + p) + 1u) {
                uint32_t a = sl(ruta), b = sl(s.t + p);
                if (a + b + 2u > EXT4_PATH_MAX) { r = EXT4_E_ARG; break; }
                cpy(hijo, ruta, a); uint32_t k = a; if (!(a == 1 && ruta[0] == '/')) hijo[k++] = '/';
                cpy(hijo + k, s.t + p, b + 1u);
                r = elimina(e, hijo, 1, cancelar, cuantos, hondo + 1);
            }
            v->io.free(hijo); v->io.free(s.t);
            if (r) return r;
        }
    }
    uint32_t padre, nl; const char *nom;
    r = busca_padre(e, ruta, &padre, &nom, &nl); if (r) return r;
    uint8_t in[1024]; r = lee_ino(e, d.ino, in); if (r) return r;
    r = mira_xattr(e, in); if (r) return r;
    uint32_t ino;
    r = quita_nombre(e, padre, nom, nl, &ino); if (r) return r;
    uint32_t t = e->w.ahora ? e->w.ahora() : 1; if (!t) t = 1;
    if (d.is_dir) {                                                     /* la de arriba pierde el ".." */
        uint8_t pin[1024]; r = lee_ino(e, padre, pin); if (r) return r;
        uint32_t links = r16(pin + 0x1A);
        if (links > 2u) w16(pin + 0x1A, links - 1u);
        w32(pin + 0x0C, t); w32(pin + 0x10, t);
        r = esc_ino(e, padre, pin); if (r) return r;
    } else {
        uint32_t links = r16(in + 0x1A);
        if (links > 1u) { w16(in + 0x1A, links - 1u); w32(in + 0x0C, t); if (cuantos) (*cuantos)++; return esc_ino(e, d.ino, in); }   /* le quedan otros nombres */
    }
    r = suelta_datos(e, in);
    if (!r) r = suelta_xattr(e, in);
    if (r) return r;
    w16(in + 0x1A, 0); w32(in + 0x14, t); ino_pon_tam(in, 0); ino_pon_bloques(in, 0);
    if (!(r32(in + 0x20) & FL_INLINE)) set0(in + 0x28, 60);
    if (r32(in + 0x20) & FL_EXTENTS) cabeza(in + 0x28, 0, 4, 0);
    r = esc_ino(e, d.ino, in); if (r) return r;
    r = suelta_inodo(e, d.ino, d.is_dir); if (r) return r;
    if (cuantos) (*cuantos)++;
    return 0;
}
int ext4w_elimina(struct ext4w *e, const char *ruta, int recursivo, volatile int *cancelar, uint32_t *cuantos)
{
    if (!ruta || !ruta[0] || (ruta[0] == '/' && !ruta[1])) return EXT4_E_ARG;
    int r = elimina(e, ruta, recursivo, cancelar, cuantos, 0);
    int r2 = e->sucios ? sb_escribe(e) : 0;
    olvida(e->v);
    return r ? r : r2;
}
