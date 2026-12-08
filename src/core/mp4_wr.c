/* SOMA_616_GRABACION_HD: escritor de MP4/MOV (ISO/IEC 14496-12 y 14496-15; ver mp4_wr.h) */
#include "mp4_wr.h"

static void be32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static void be64(uint8_t *p, uint64_t v) { be32(p, (uint32_t)(v >> 32)); be32(p + 4, (uint32_t)v); }

static int pon(struct mp4w *m, const void *b, uint32_t n)
{
    if (m->err) return -1;
    const uint8_t *q = (const uint8_t *)b;
    for (uint32_t i = 0; i < n && m->pos + i < sizeof m->cab; i++) m->cab[m->pos + i] = q[i];
    if (m->pos < sizeof m->cab) { uint64_t f = m->pos + n; m->cab_n = (uint32_t)(f > sizeof m->cab ? sizeof m->cab : f); }
    if (n && m->c.pon(m->c.u, m->pos, b, n)) { m->err = 1; return -1; }
    m->pos += n;
    return 0;
}

static uint64_t al8(uint64_t x) { return (x + 7u) & ~7ull; }
uint64_t mp4w_tam_indices(uint32_t mt, uint32_t ma)
{
    return al8((uint64_t)mt * 4u) * 3u + al8((uint64_t)mt * 8u) + al8((uint64_t)ma * 8u) + al8((uint64_t)ma * 4u);
}
int mp4w_abre(struct mp4w *m, const struct mp4w_cfg *c, void *mem, uint32_t ma)
{
    uint8_t *p = (uint8_t *)mem;
    m->c = *c; m->pos = 0; m->cab_n = 0; m->n = m->nclave = m->nach = 0; m->a_tot = 0; m->dur_ms = 0; m->err = 0; m->max_a = ma;
    m->tam = (uint32_t *)p; p += al8((uint64_t)c->max_tramas * 4u);
    m->dur = (uint32_t *)p; p += al8((uint64_t)c->max_tramas * 4u);
    m->clave = (uint32_t *)p; p += al8((uint64_t)c->max_tramas * 4u);
    m->off = (uint64_t *)p; p += al8((uint64_t)c->max_tramas * 8u);
    m->a_off = (uint64_t *)p; p += al8((uint64_t)ma * 8u);
    m->a_n = (uint32_t *)p;
    uint8_t f[48]; uint32_t k = 0;
    be32(f, 32); f[4] = 'f'; f[5] = 't'; f[6] = 'y'; f[7] = 'p'; k = 8;
    const char *mar = c->mov ? "qt  " : "isom";
    for (int i = 0; i < 4; i++) f[k++] = (uint8_t)mar[i];
    be32(f + k, c->mov ? 0x20050300u : 0x200u); k += 4;
    const char *comp = c->mov ? "qt  isomiso2avc1" : "isomiso2avc1mp41";
    for (int i = 0; i < 16; i++) f[k++] = (uint8_t)comp[i];
    /* mdat con tamano de 64 bits (se corrige al cerrar) */
    be32(f + k, 1); f[k + 4] = 'm'; f[k + 5] = 'd'; f[k + 6] = 'a'; f[k + 7] = 't'; be64(f + k + 8, 0); k += 16;
    if (pon(m, f, k)) return -1;
    m->mdat_ini = m->pos;
    return 0;
}
int mp4w_video(struct mp4w *m, const uint8_t *d, uint32_t n, uint32_t dur_ms, int clave)
{
    if (m->err || m->n >= m->c.max_tramas) return -1;
    if (m->n) { m->dur[m->n - 1] = dur_ms ? dur_ms : 1; }
    m->off[m->n] = m->pos; m->tam[m->n] = n; m->dur[m->n] = 33;
    if (clave) m->clave[m->nclave++] = m->n + 1;
    m->n++;
    return pon(m, d, n);
}
int mp4w_audio(struct mp4w *m, const int16_t *s, uint32_t muestras)
{
    if (m->err || !m->c.arate || m->nach >= m->max_a || !muestras) return -1;
    m->a_off[m->nach] = m->pos; m->a_n[m->nach] = muestras; m->nach++; m->a_tot += muestras;
    /* little-endian ('sowt'): el nucleo ya es little-endian; se copia tal cual */
    return pon(m, s, muestras * 2u);
}
int mp4w_audio_aac(struct mp4w *m, const uint8_t *d, uint32_t n)       /* SOMA_625_AAC */
{
    if (m->err || !m->c.arate || !m->c.aac || m->nach >= m->max_a || !n) return -1;
    m->a_off[m->nach] = m->pos; m->a_n[m->nach] = n; m->nach++; m->a_tot += 1024u;
    return pon(m, d, n);
}

/* ---- moov: se va componiendo en trozos de un bufer pequeno y se escribe en orden; los tamanos de las cajas se calculan antes */
struct cajas { struct mp4w *m; uint8_t b[512]; uint32_t n; };
static void cv(struct cajas *k) { if (k->n) { (void)pon(k->m, k->b, k->n); k->n = 0; } }
static void c8(struct cajas *k, uint32_t v) { if (k->n + 1 > sizeof k->b) cv(k); k->b[k->n++] = (uint8_t)v; }
static void c16(struct cajas *k, uint32_t v) { c8(k, v >> 8); c8(k, v); }
static void c32(struct cajas *k, uint32_t v) { c16(k, v >> 16); c16(k, v); }
static void c64(struct cajas *k, uint64_t v) { c32(k, (uint32_t)(v >> 32)); c32(k, (uint32_t)v); }
static void cs(struct cajas *k, const char *s, uint32_t n) { for (uint32_t i = 0; i < n; i++) c8(k, (uint8_t)s[i]); }
static void caja(struct cajas *k, uint32_t tam, const char *tipo) { c32(k, tam); cs(k, tipo, 4); }
static void cajaf(struct cajas *k, uint32_t tam, const char *tipo, uint32_t vf) { caja(k, tam, tipo); c32(k, vf); }
static void matriz(struct cajas *k) { static const uint32_t mt[9] = { 0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x40000000 }; for (int i = 0; i < 9; i++) c32(k, mt[i]); }

static uint32_t stts_n(const struct mp4w *m) { uint32_t r = 0; for (uint32_t i = 0; i < m->n; i++) if (!i || m->dur[i] != m->dur[i - 1]) r++; return r; }
static uint32_t a_stsc_n(const struct mp4w *m) { uint32_t r = 0; for (uint32_t i = 0; i < m->nach; i++) if (!i || m->a_n[i] != m->a_n[i - 1]) r++; return r; }

int mp4w_cierra(struct mp4w *m, uint32_t ult)
{
    if (m->err) return -1;
    if (!m->n) return -1;
    m->dur[m->n - 1] = ult ? ult : 33;
    uint64_t dv = 0; for (uint32_t i = 0; i < m->n; i++) dv += m->dur[i];
    while (m->pos < 512) { static const uint8_t z[64]; uint32_t k = 512 - (uint32_t)m->pos; if (pon(m, z, k > 64 ? 64 : k)) return -1; }
    uint64_t mdat_fin = m->pos;
    int au = m->c.arate && m->nach;
    uint64_t da_ms = au ? (m->c.aac && m->a_tot > m->c.retraso ? m->a_tot - m->c.retraso : m->a_tot) * 1000u / m->c.arate : 0;
    uint64_t dmov = dv > da_ms ? dv : da_ms;
    /* tamanos (de dentro afuera) */
    uint32_t avcc = 8 + 6 + 2 + m->c.sps_n + 1 + 2 + m->c.pps_n;
    uint32_t avc1 = 8 + 78 + avcc;
    uint32_t stsd = 16 + avc1;
    uint32_t stts = 16 + 8 * stts_n(m), stss = 16 + 4 * m->nclave, stsc = 16 + 12, stsz = 20 + 4 * m->n, co64 = 16 + 8 * m->n;
    uint32_t stbl = 8 + stsd + stts + stss + stsc + stsz + co64;
    uint32_t dinf = 8 + 28, vmhd = 20, minf = 8 + vmhd + dinf + stbl;
    uint32_t hdlr = 32 + 5, mdhd = 32, mdia = 8 + mdhd + hdlr + minf, tkhd = 92, trak = 8 + tkhd + mdia;
    uint32_t a_stsd = 16 + 36, a_stts = 24, a_stsc = 16 + 12 * a_stsc_n(m), a_stsz = 20, a_co64 = 16 + 8 * m->nach;
    uint32_t a_edts = 0;
    if (m->c.aac) { a_stsd = 16 + 36 + 39; a_stsc = 16 + 12; a_stsz = 20 + 4 * m->nach; a_edts = 8 + 28; }   /* SOMA_625_AAC: mp4a + esds; edts */
    uint32_t a_stbl = 8 + a_stsd + a_stts + a_stsc + a_stsz + a_co64, smhd = 16, a_minf = 8 + smhd + dinf + a_stbl;
    uint32_t a_mdia = 8 + mdhd + hdlr + a_minf, a_trak = 8 + tkhd + a_edts + a_mdia;
    uint32_t mvhd = 108, moov = 8 + mvhd + trak + (au ? a_trak : 0);
    struct cajas K; K.m = m; K.n = 0; struct cajas *k = &K;
    caja(k, moov, "moov");
    cajaf(k, mvhd, "mvhd", 0); c32(k, 0); c32(k, 0); c32(k, 1000); c32(k, (uint32_t)dmov); c32(k, 0x10000); c16(k, 0x100); c16(k, 0);
    c32(k, 0); c32(k, 0); matriz(k); for (int i = 0; i < 6; i++) c32(k, 0); c32(k, au ? 3 : 2);
    /* video */
    caja(k, trak, "trak");
    cajaf(k, tkhd, "tkhd", 3); c32(k, 0); c32(k, 0); c32(k, 1); c32(k, 0); c32(k, (uint32_t)dv); c32(k, 0); c32(k, 0);
    c16(k, 0); c16(k, 0); c16(k, 0); c16(k, 0); matriz(k); c32(k, m->c.w << 16); c32(k, m->c.h << 16);
    caja(k, mdia, "mdia");
    cajaf(k, mdhd, "mdhd", 0); c32(k, 0); c32(k, 0); c32(k, 1000); c32(k, (uint32_t)dv); c16(k, 0x55C4); c16(k, 0);
    cajaf(k, hdlr, "hdlr", 0); c32(k, 0); cs(k, "vide", 4); c32(k, 0); c32(k, 0); c32(k, 0); cs(k, "SOMA", 5);
    caja(k, minf, "minf");
    cajaf(k, vmhd, "vmhd", 1); c16(k, 0); c16(k, 0); c16(k, 0); c16(k, 0);
    caja(k, dinf, "dinf"); cajaf(k, 28, "dref", 0); c32(k, 1); cajaf(k, 12, "url ", 1);
    caja(k, stbl, "stbl");
    cajaf(k, stsd, "stsd", 0); c32(k, 1);
    caja(k, avc1, "avc1"); for (int i = 0; i < 6; i++) c8(k, 0); c16(k, 1); c16(k, 0); c16(k, 0); c32(k, 0); c32(k, 0); c32(k, 0);
    c16(k, m->c.w); c16(k, m->c.h); c32(k, 0x480000); c32(k, 0x480000); c32(k, 0); c16(k, 1);
    { char nom[32] = { 0 }; const char *t = "SOMA H.264"; uint32_t i = 0; while (t[i]) { nom[1 + i] = t[i]; i++; } nom[0] = (char)i; cs(k, nom, 32); }
    c16(k, 0x18); c16(k, 0xFFFF);
    caja(k, avcc, "avcC"); c8(k, 1); c8(k, m->c.sps[1]); c8(k, m->c.sps[2]); c8(k, m->c.sps[3]); c8(k, 0xFF); c8(k, 0xE1);
    c16(k, m->c.sps_n); for (uint32_t i = 0; i < m->c.sps_n; i++) c8(k, m->c.sps[i]);
    c8(k, 1); c16(k, m->c.pps_n); for (uint32_t i = 0; i < m->c.pps_n; i++) c8(k, m->c.pps[i]);
    cajaf(k, stts, "stts", 0); c32(k, stts_n(m));
    for (uint32_t i = 0; i < m->n;) { uint32_t j = i; while (j < m->n && m->dur[j] == m->dur[i]) j++; c32(k, j - i); c32(k, m->dur[i]); i = j; }
    cajaf(k, stss, "stss", 0); c32(k, m->nclave); for (uint32_t i = 0; i < m->nclave; i++) c32(k, m->clave[i]);
    cajaf(k, stsc, "stsc", 0); c32(k, 1); c32(k, 1); c32(k, 1); c32(k, 1);
    cajaf(k, stsz, "stsz", 0); c32(k, 0); c32(k, m->n); for (uint32_t i = 0; i < m->n; i++) c32(k, m->tam[i]);
    cajaf(k, co64, "co64", 0); c32(k, m->n); for (uint32_t i = 0; i < m->n; i++) c64(k, m->off[i]);
    if (au) {
        uint64_t util = m->c.aac && m->a_tot > m->c.retraso ? m->a_tot - m->c.retraso : m->a_tot;
        uint32_t ad = (uint32_t)(util * 1000u / m->c.arate);
        caja(k, a_trak, "trak");
        cajaf(k, tkhd, "tkhd", 3); c32(k, 0); c32(k, 0); c32(k, 2); c32(k, 0); c32(k, ad); c32(k, 0); c32(k, 0);
        c16(k, 0); c16(k, 1); c16(k, 0x100); c16(k, 0); matriz(k); c32(k, 0); c32(k, 0);
        if (m->c.aac) {                                       /* SOMA_625_AAC: se salta la trama de arranque */
            caja(k, a_edts, "edts"); cajaf(k, 28, "elst", 0); c32(k, 1); c32(k, ad); c32(k, m->c.retraso); c32(k, 0x10000);
        }
        caja(k, a_mdia, "mdia");
        cajaf(k, mdhd, "mdhd", 0); c32(k, 0); c32(k, 0); c32(k, m->c.arate); c32(k, (uint32_t)m->a_tot); c16(k, 0x55C4); c16(k, 0);
        cajaf(k, hdlr, "hdlr", 0); c32(k, 0); cs(k, "soun", 4); c32(k, 0); c32(k, 0); c32(k, 0); cs(k, "SOMA", 5);
        caja(k, a_minf, "minf");
        cajaf(k, smhd, "smhd", 0); c16(k, 0); c16(k, 0);
        caja(k, dinf, "dinf"); cajaf(k, 28, "dref", 0); c32(k, 1); cajaf(k, 12, "url ", 1);
        caja(k, a_stbl, "stbl");
        cajaf(k, a_stsd, "stsd", 0); c32(k, 1);
        if (m->c.aac) {                                       /* SOMA_625_AAC */
            uint32_t br = m->c.aac_kbps * 1000u;
            caja(k, 36 + 39, "mp4a"); for (int i = 0; i < 6; i++) c8(k, 0); c16(k, 1); c32(k, 0); c32(k, 0); c16(k, m->c.ach); c16(k, 16); c16(k, 0); c16(k, 0); c32(k, m->c.arate << 16);
            cajaf(k, 39, "esds", 0);
            c8(k, 3); c8(k, 25); c16(k, 0); c8(k, 0);                                    /* ES_Descriptor */
            c8(k, 4); c8(k, 17); c8(k, 0x40); c8(k, 0x15); c8(k, 0); c16(k, 1536 * m->c.ach / 2 * 2); c32(k, br); c32(k, br);   /* DecoderConfig */
            c8(k, 5); c8(k, 2); c8(k, m->c.asc[0]); c8(k, m->c.asc[1]);                    /* AudioSpecificConfig */
            c8(k, 6); c8(k, 1); c8(k, 2);                                                /* SLConfig */
            cajaf(k, a_stts, "stts", 0); c32(k, 1); c32(k, m->nach); c32(k, 1024);
            cajaf(k, a_stsc, "stsc", 0); c32(k, 1); c32(k, 1); c32(k, 1); c32(k, 1);
            cajaf(k, a_stsz, "stsz", 0); c32(k, 0); c32(k, m->nach); for (uint32_t i = 0; i < m->nach; i++) c32(k, m->a_n[i]);
            cajaf(k, a_co64, "co64", 0); c32(k, m->nach); for (uint32_t i = 0; i < m->nach; i++) c64(k, m->a_off[i]);
            goto fin_audio;
        }
        caja(k, 36, "sowt"); for (int i = 0; i < 6; i++) c8(k, 0); c16(k, 1); c32(k, 0); c32(k, 0); c16(k, 1); c16(k, 16); c16(k, 0); c16(k, 0); c32(k, m->c.arate << 16);
        cajaf(k, a_stts, "stts", 0); c32(k, 1); c32(k, (uint32_t)m->a_tot); c32(k, 1);
        cajaf(k, a_stsc, "stsc", 0); c32(k, a_stsc_n(m));
        for (uint32_t i = 0; i < m->nach; i++) if (!i || m->a_n[i] != m->a_n[i - 1]) { c32(k, i + 1); c32(k, m->a_n[i]); c32(k, 1); }
        cajaf(k, a_stsz, "stsz", 0); c32(k, 2); c32(k, (uint32_t)m->a_tot);
        cajaf(k, a_co64, "co64", 0); c32(k, m->nach); for (uint32_t i = 0; i < m->nach; i++) c64(k, m->a_off[i]);
    fin_audio:;
    }
    cv(k);
    if (m->err) return -1;
    /* el tamano de mdat, en los primeros 512 bytes */
    be64(m->cab + 32 + 8, mdat_fin - 32);
    if (m->c.reescribe(m->c.u, 0, m->cab, 512)) return -1;
    m->dur_ms = dmov;
    return 0;
}
