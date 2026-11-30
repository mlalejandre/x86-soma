/* SOMA_425_MINERO: lo libre de un volumen (ver minero_libre.h). */
#include "minero_libre.h"

#define VENT_BITS (512u * 1024u)                                    /* lo que se carga de cada vez: 64 KiB de mapa */
static uint32_t r16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void pon(uint8_t *b, uint32_t i, int v) { if (v) b[i / 8u] |= (uint8_t)(1u << (i % 8u)); else b[i / 8u] &= (uint8_t)~(1u << (i % 8u)); }
static int lee(struct ml_mapa *m, uint64_t sec, uint32_t n, uint8_t *b)
{
    for (uint32_t i = 0; i < n; i += 128u) { uint32_t k = n - i < 128u ? n - i : 128u; if (m->v->io.read(m->v->io.ctx, sec + i, k, b + (uint64_t)i * 512u)) return MN_E_IO; }
    return 0;
}

int ml_abre(struct ml_mapa *m, struct mn_vol *v)
{
    for (uint32_t k = 0; k < sizeof *m; k++) ((uint8_t *)m)[k] = 0;
    m->v = v;
    switch (v->tipo) {
    case MN_NTFS: m->primer = 0; m->spb = v->u.n.cluster / 512u; m->nbits = v->u.n.total_clusters; break;
    case MN_EXFAT: if (!v->u.x.bitmap) return MN_E_UNSUP; m->primer = v->u.x.heap_off; m->spb = 1u << v->u.x.spc_shift; m->nbits = v->u.x.clusters; break;
    case MN_FAT: m->primer = v->u.f.data_lba; m->spb = v->u.f.spc; m->nbits = v->u.f.clusters; break;
    case MN_EXT: {
        struct ext4_vol *e = &v->u.e;
        if (e->incompat & 0x10u) return MN_E_UNSUP;                      /* meta_bg: los descriptores van repartidos */
        m->primer = (uint64_t)e->first_data * e->spb; m->spb = e->spb; m->nbits = e->blocks - e->first_data;
        uint32_t dpb = e->bs / e->dsize, nb = (e->ngroups + dpb - 1u) / dpb;
        { uint8_t sb[1024]; int r0 = lee(m, 2, 2, sb); if (r0) return r0; m->resgdt = r16(sb + 0xCE); }
        m->gd_n = nb * e->bs; m->gd = v->io.alloc(m->gd_n);
        if (!m->gd) return MN_E_NOMEM;
        int r = lee(m, ((uint64_t)e->first_data + 1u) * e->spb, nb * e->spb, m->gd);
        if (r) { ml_cierra(m); return r; }
        break;
    }
    default: return MN_E_UNSUP;
    }
    if (!m->spb || !m->nbits) { ml_cierra(m); return MN_E_CORRUPT; }
    m->bits = v->io.alloc(VENT_BITS / 8u);
    if (!m->bits) { ml_cierra(m); return MN_E_NOMEM; }
    m->bits_n = 0;
    return 0;
}
void ml_cierra(struct ml_mapa *m)
{
    if (m->bits) m->v->io.free(m->bits);
    if (m->gd) m->v->io.free(m->gd);
    m->bits = 0; m->gd = 0; m->bits_n = 0;
}
/* carga los bits [ini, ini + VENT_BITS) (ini multiplo de 8) */
static int carga(struct ml_mapa *m, uint64_t ini)
{
    struct mn_vol *v = m->v;
    uint64_t n = m->nbits - ini < VENT_BITS ? m->nbits - ini : VENT_BITS;
    uint32_t bytes = (uint32_t)((n + 7u) / 8u);
    for (uint32_t i = 0; i < VENT_BITS / 8u; i++) m->bits[i] = 0xFF;
    int r = 0;
    if (v->tipo == MN_NTFS) {
        int64_t k = ntfs_read_mref(&v->u.n, 6, ini / 8u, m->bits, bytes);
        if (k < 0) r = MN_E_IO; else if ((uint64_t)k < bytes) r = MN_E_CORRUPT;
    } else if (v->tipo == MN_EXFAT) {
        if (ini / 8u + bytes > v->u.x.bitmap_bytes) r = MN_E_CORRUPT;
        else for (uint32_t i = 0; i < bytes; i++) m->bits[i] = v->u.x.bitmap[ini / 8u + i];
    } else if (v->tipo == MN_FAT) {                                       /* un cluster libre tiene 0 en la FAT */
        struct fat_vol *f = &v->u.f;
        uint8_t s[1024]; uint64_t cargado = ~0ull;
        for (uint64_t i = 0; i < n && !r; i++) {
            uint64_t c = ini + i + 2u, off = f->type == 32 ? c * 4u : f->type == 16 ? c * 2u : c * 3u / 2u;
            uint64_t sec = f->fat_lba + off / 512u;
            if (sec != cargado) { if (lee(m, sec, sec + 1u < f->fat_lba + f->fat_sectors ? 2u : 1u, s)) { r = MN_E_IO; break; } cargado = sec; }
            uint32_t o = (uint32_t)(off % 512u), e;
            if (f->type == 32) e = r32(s + o) & 0x0FFFFFFFu;
            else if (f->type == 16) e = r16(s + o);
            else { e = r16(s + o); e = (c & 1u) ? e >> 4 : e & 0xFFFu; }
            pon(m->bits, (uint32_t)i, e != 0);
        }
    } else {                                                             /* ext4: el mapa de bloques de cada grupo */
        struct ext4_vol *e = &v->u.e;
        uint8_t *b = v->io.alloc(e->bs); if (!b) return MN_E_NOMEM;
        for (uint64_t i = 0; i < n && !r;) {
            uint64_t blq = ini + i; uint32_t g = (uint32_t)(blq / e->bpg), d = (uint32_t)(blq % e->bpg);
            if (g >= e->ngroups) break;
            const uint8_t *gd = m->gd + (uint64_t)g * e->dsize;
            uint32_t k = e->bpg - d; if (k > n - i) k = (uint32_t)(n - i);
            if (r16(gd + 0x12) & 2u) {                                   /* sin inicializar: libre menos lo suyo (como lo calcula mke2fs) */
                for (uint32_t j = 0; j < e->bs; j++) b[j] = 0;
                uint64_t g0 = (uint64_t)g * e->bpg;                        /* en bits (bloques desde first_data) */
                if (ext4_grupo_con_super(e, g)) { uint32_t dpb = e->bs / e->dsize, nk = 1u + (e->ngroups + dpb - 1u) / dpb + m->resgdt; for (uint32_t j = 0; j < nk && j < e->bpg; j++) b[j / 8u] |= (uint8_t)(1u << (j % 8u)); }
                uint32_t itb = (e->ipg * e->isize + e->bs - 1u) / e->bs;
                for (uint32_t h = 0; h < e->ngroups; h++) {
                    const uint8_t *q = m->gd + (uint64_t)h * e->dsize;
                    for (int z = 0; z < 3; z++) {
                        uint64_t x = r32(q + z * 4) | (e->dsize >= 64u ? (uint64_t)r32(q + 0x20 + z * 4) << 32 : 0);
                        uint32_t largo = z == 2 ? itb : 1u;
                        for (uint32_t y = 0; y < largo; y++) { uint64_t bit = x + y - e->first_data; if (x + y >= e->first_data && bit >= g0 && bit < g0 + e->bpg) { uint32_t o = (uint32_t)(bit - g0); b[o / 8u] |= (uint8_t)(1u << (o % 8u)); } }
                    }
                }
                for (uint32_t j = 0; j < k; j++) pon(m->bits, (uint32_t)(i + j), b[(d + j) / 8u] >> ((d + j) % 8u) & 1u);
            }
            else {
                uint64_t bb = r32(gd) | (e->dsize >= 64u ? (uint64_t)r32(gd + 0x20) << 32 : 0);
                if (!bb || bb >= e->blocks || lee(m, bb * e->spb, e->spb, b)) { r = MN_E_IO; break; }
                for (uint32_t j = 0; j < k; j++) pon(m->bits, (uint32_t)(i + j), b[(d + j) / 8u] >> ((d + j) % 8u) & 1u);
            }
            i += k;
        }
        v->io.free(b);
    }
    if (r) { m->bits_n = 0; return r; }
    m->bits_ini = ini; m->bits_n = (uint32_t)n;
    return 0;
}
static int ocupado(struct ml_mapa *m, uint64_t bit)
{
    if (bit >= m->nbits) return 1;
    if (!m->bits_n || bit < m->bits_ini || bit >= m->bits_ini + m->bits_n) { int r = carga(m, bit & ~7ull); if (r) return r; }
    uint32_t i = (uint32_t)(bit - m->bits_ini);
    return m->bits[i / 8u] >> (i % 8u) & 1u;
}
int ml_siguiente(void *mm, uint64_t sec, uint64_t *ini, uint64_t *n)
{
    struct ml_mapa *m = mm;
    uint64_t b = sec <= m->primer ? 0 : (sec - m->primer + m->spb - 1u) / m->spb;   /* el primer bit entero desde sec */
    for (; b < m->nbits; b++) {
        int o = ocupado(m, b); if (o < 0) return o;
        if (o) {                                                         /* bytes enteros ocupados: de 8 en 8 */
            if (!(b % 8u)) {
                uint32_t i = (uint32_t)(b - m->bits_ini); uint64_t b0 = b;
                while (b < m->nbits && i + 8u <= m->bits_n && m->bits[i / 8u] == 0xFF) { b += 8u; i += 8u; }
                if (b != b0) b--;                                        /* el for suma uno: se mira b */
            }
            continue;
        }
        uint64_t f = b + 1;
        while (f < m->nbits) { int o2 = ocupado(m, f); if (o2 < 0) return o2; if (o2) break; f++; }
        *ini = m->primer + b * m->spb; *n = (f - b) * m->spb;
        if (*ini >= m->v->io.sectores) return 1;
        if (*n > m->v->io.sectores - *ini) *n = m->v->io.sectores - *ini;
        return 0;
    }
    return 1;
}
uint64_t ml_libres(struct ml_mapa *m)
{
    uint64_t t = 0, s = 0, i, n;
    while (ml_siguiente(m, s, &i, &n) == 0) { t += n; s = i + n; }
    return t;
}
