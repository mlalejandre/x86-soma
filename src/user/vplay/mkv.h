/* SOMA_583_MEDIA_WEBM: Matroska y WebM (.mkv, .webm) para el reproductor aislado. Solo lee: cabecera EBML, Info (escala y
 * duracion), Tracks (la primera pista de video y la primera de audio que SOMA sabe decodificar), Cues (para saltar) y los Cluster
 * con sus SimpleBlock y BlockGroup, con los tres tipos de "lacing". No lee el archivo entero al abrir: las muestras se van
 * anadiendo a las tablas (mkv_scan) unos segundos por delante de lo que suena, y un salto vuelve a empezar desde el Cluster que
 * dicen los Cues (o el que se encuentra saltando de Cluster en Cluster).
 * Todo lo que se lee se comprueba: tamanos, numeros de pista, longitudes de lacing. Un archivo malo da error o se para, nunca
 * lee fuera de lo que pide. */
#ifndef SOMA_MKV_H
#define SOMA_MKV_H
#include <stdint.h>
#include "mp4.h"

#define MKV_ID_EBML      0x1A45DFA3u
#define MKV_ID_SEGMENT   0x18538067u
#define MKV_ID_SEEKHEAD  0x114D9B74u
#define MKV_ID_SEEK      0x4DBBu
#define MKV_ID_SEEKID    0x53ABu
#define MKV_ID_SEEKPOS   0x53ACu
#define MKV_ID_INFO      0x1549A966u
#define MKV_ID_TCSCALE   0x2AD7B1u
#define MKV_ID_DURATION  0x4489u
#define MKV_ID_TRACKS    0x1654AE6Bu
#define MKV_ID_TRACK     0xAEu
#define MKV_ID_TNUM      0xD7u
#define MKV_ID_TTYPE     0x83u
#define MKV_ID_CODECID   0x86u
#define MKV_ID_CODECPRIV 0x63A2u
#define MKV_ID_VIDEO     0xE0u
#define MKV_ID_AUDIO     0xE1u
#define MKV_ID_PIXW      0xB0u
#define MKV_ID_PIXH      0xBAu
#define MKV_ID_SRATE     0xB5u
#define MKV_ID_CHANS     0x9Fu
#define MKV_ID_CUES      0x1C53BB6Bu
#define MKV_ID_CUEPOINT  0xBBu
#define MKV_ID_CUETIME   0xB3u
#define MKV_ID_CUETRKPOS 0xB7u
#define MKV_ID_CUECLPOS  0xF1u
#define MKV_ID_CLUSTER   0x1F43B675u
#define MKV_ID_TIMECODE  0xE7u
#define MKV_ID_SBLOCK    0xA3u
#define MKV_ID_BGROUP    0xA0u
#define MKV_ID_BLOCK     0xA1u
#define MKV_ID_REFBLOCK  0xFBu
#define MKV_UNKNOWN      0xFFFFFFFFFFFFFFFFULL

/* codecs que SOMA sabe decodificar */
enum { MKV_V_AVC = 0, MKV_V_HEVC = 1, MKV_V_VP9 = 2 };
enum { MKV_A_AAC = 0, MKV_A_OPUS = 1 };

typedef int (*mkv_rd_fn)(uint64_t off, uint32_t n, uint8_t *dst);   /* 1 = copiados (espera lo que falte); -1 = no llegaran */

struct mkv_trk { int present; uint32_t num, codec, w, h, rate, ch; uint8_t *priv; uint32_t privn; };
struct mkv_cue { uint64_t t_us, pos; };
struct mkv {
    mkv_rd_fn rd; uint64_t fsize;
    uint64_t seg0, seg_end;                       /* datos del Segment (los Cues cuentan desde seg0) */
    uint64_t scale_ns;                            /* TimecodeScale */
    uint64_t dur_us;
    struct mkv_trk v, a;
    uint64_t first_cluster;
    struct mkv_cue *cues; uint32_t ncues;
    /* exploracion de Cluster */
    uint64_t pos; int fin; uint64_t cl_tc; uint64_t last_us;
    uint64_t hay;                                 /* SOMA_1032_VIDEO: un flujo en marcha: hasta donde ha llegado (0 = es un archivo). No se espera a lo que falta: se vuelve luego */
};

static inline int mkv_vint(const uint8_t *b, uint32_t n, uint64_t *v, uint32_t *len, int keep_marker)
{
    if (!n || !b[0]) return 0;
    uint32_t l = 1; uint8_t m = 0x80;
    while (!(b[0] & m)) { m >>= 1; l++; }
    if (l > 8 || l > n) return 0;
    uint64_t x = keep_marker ? b[0] : (uint64_t)(b[0] & (m - 1));
    int todo_unos = (b[0] & (m - 1)) == (uint8_t)(m - 1);
    for (uint32_t i = 1; i < l; i++) { x = (x << 8) | b[i]; if (b[i] != 0xFF) todo_unos = 0; }
    *v = (!keep_marker && todo_unos) ? MKV_UNKNOWN : x; *len = l;
    return 1;
}
/* cabecera de elemento en off: id, tamano de los datos y donde empiezan. 0 = no se puede leer */
static inline int mkv_hdr(struct mkv *k, uint64_t off, uint32_t *id, uint64_t *size, uint64_t *data)
{
    uint8_t b[12]; uint32_t n = k->fsize - off < 12 ? (uint32_t)(k->fsize - off) : 12u;
    if (off >= k->fsize || n < 2 || k->rd(off, n, b) < 0) return 0;
    uint64_t v; uint32_t l1, l2;
    if (!mkv_vint(b, n, &v, &l1, 1) || l1 > 4) return 0;
    *id = (uint32_t)v;
    if (!mkv_vint(b + l1, n - l1, size, &l2, 0)) return 0;
    *data = off + l1 + l2;
    if (*size != MKV_UNKNOWN && (*data > k->fsize || *size > k->fsize - *data)) *size = k->fsize - *data;   /* recortado: se lee hasta el final */
    return 1;
}
static inline uint64_t mkv_uint(struct mkv *k, uint64_t off, uint64_t n)
{
    uint8_t b[8]; if (n > 8 || !n || k->rd(off, (uint32_t)n, b) < 0) return 0;
    uint64_t v = 0; for (uint64_t i = 0; i < n; i++) v = (v << 8) | b[i];
    return v;
}
static inline double mkv_float(struct mkv *k, uint64_t off, uint64_t n)
{
    uint64_t u = mkv_uint(k, off, n);
    if (n == 4) { union { uint32_t u; float f; } c; c.u = (uint32_t)u; return c.f; }
    if (n == 8) { union { uint64_t u; double d; } c; c.u = u; return c.d; }
    return 0;
}

static inline int mkv_codec_v(const char *c) { if (!__builtin_strcmp(c, "V_MPEG4/ISO/AVC")) return MKV_V_AVC; if (!__builtin_strcmp(c, "V_MPEGH/ISO/HEVC")) return MKV_V_HEVC; if (!__builtin_strcmp(c, "V_VP9")) return MKV_V_VP9; return -1; }
static inline int mkv_codec_a(const char *c) { if (!__builtin_strncmp(c, "A_AAC", 5)) return MKV_A_AAC; if (!__builtin_strcmp(c, "A_OPUS")) return MKV_A_OPUS; return -1; }

static void mkv_tracks(struct mkv *k, uint64_t p, uint64_t end, void *(*alloc)(uint64_t))
{
    while (p < end) {
        uint32_t id; uint64_t sz, d;
        if (!mkv_hdr(k, p, &id, &sz, &d) || sz == MKV_UNKNOWN) return;
        if (id == MKV_ID_TRACK) {
            struct mkv_trk t; __builtin_memset(&t, 0, sizeof t); uint32_t type = 0; char codec[40]; codec[0] = 0;
            uint64_t privp = 0, privn = 0;
            for (uint64_t q = d; q < d + sz;) {
                uint32_t id2; uint64_t s2, d2;
                if (!mkv_hdr(k, q, &id2, &s2, &d2) || s2 == MKV_UNKNOWN) break;
                if (id2 == MKV_ID_TNUM) t.num = (uint32_t)mkv_uint(k, d2, s2);
                else if (id2 == MKV_ID_TTYPE) type = (uint32_t)mkv_uint(k, d2, s2);
                else if (id2 == MKV_ID_CODECID && s2 < sizeof codec) { if (k->rd(d2, (uint32_t)s2, (uint8_t *)codec) < 0) return; codec[s2] = 0; }
                else if (id2 == MKV_ID_CODECPRIV && s2 <= (1u << 20)) { privp = d2; privn = s2; }
                else if (id2 == MKV_ID_VIDEO || id2 == MKV_ID_AUDIO) {
                    for (uint64_t r = d2; r < d2 + s2;) {
                        uint32_t id3; uint64_t s3, d3;
                        if (!mkv_hdr(k, r, &id3, &s3, &d3) || s3 == MKV_UNKNOWN) break;
                        if (id3 == MKV_ID_PIXW) t.w = (uint32_t)mkv_uint(k, d3, s3);
                        else if (id3 == MKV_ID_PIXH) t.h = (uint32_t)mkv_uint(k, d3, s3);
                        else if (id3 == MKV_ID_SRATE) { double f = mkv_float(k, d3, s3); t.rate = f > 0 && f < 1e7 ? (uint32_t)f : 0; }   /* SOMA_750_GITHUB: un archivo roto no da un numero imposible (UB al convertir) */
                        else if (id3 == MKV_ID_CHANS) t.ch = (uint32_t)mkv_uint(k, d3, s3);
                        r = d3 + s3;
                    }
                }
                q = d2 + s2;
            }
            int c = type == 1 ? mkv_codec_v(codec) : type == 2 ? mkv_codec_a(codec) : -1;
            struct mkv_trk *dst = type == 1 ? &k->v : &k->a;
            if (c >= 0 && t.num && !dst->present) {
                t.present = 1; t.codec = (uint32_t)c;
                if (privn) { t.priv = (uint8_t *)alloc(privn); if (t.priv && k->rd(privp, (uint32_t)privn, t.priv) > 0) t.privn = (uint32_t)privn; }
                *dst = t;
            }
        }
        p = d + sz;
    }
}
static void mkv_read_cues(struct mkv *k, uint64_t p, uint64_t end, void *(*alloc)(uint64_t))
{
    uint32_t cap = 0;
    for (uint64_t q = p; q < end;) {                       /* cuantos */
        uint32_t id; uint64_t sz, d; if (!mkv_hdr(k, q, &id, &sz, &d) || sz == MKV_UNKNOWN) break;
        if (id == MKV_ID_CUEPOINT) cap++;
        q = d + sz;
    }
    if (!cap || cap > 1000000u) return;
    k->cues = (struct mkv_cue *)alloc((uint64_t)cap * sizeof *k->cues);
    if (!k->cues) return;
    for (uint64_t q = p; q < end && k->ncues < cap;) {
        uint32_t id; uint64_t sz, d; if (!mkv_hdr(k, q, &id, &sz, &d) || sz == MKV_UNKNOWN) break;
        if (id == MKV_ID_CUEPOINT) {
            uint64_t t = 0, pos = MKV_UNKNOWN;
            for (uint64_t r = d; r < d + sz;) {
                uint32_t id2; uint64_t s2, d2; if (!mkv_hdr(k, r, &id2, &s2, &d2) || s2 == MKV_UNKNOWN) break;
                if (id2 == MKV_ID_CUETIME) t = mkv_uint(k, d2, s2);
                else if (id2 == MKV_ID_CUETRKPOS && pos == MKV_UNKNOWN) {
                    for (uint64_t x = d2; x < d2 + s2;) {
                        uint32_t id3; uint64_t s3, d3; if (!mkv_hdr(k, x, &id3, &s3, &d3) || s3 == MKV_UNKNOWN) break;
                        if (id3 == MKV_ID_CUECLPOS) pos = mkv_uint(k, d3, s3);
                        x = d3 + s3;
                    }
                }
                r = d2 + s2;
            }
            if (pos != MKV_UNKNOWN && k->seg0 + pos < k->fsize && (!k->ncues || t * k->scale_ns / 1000u >= k->cues[k->ncues - 1].t_us)) {
                k->cues[k->ncues].t_us = t * k->scale_ns / 1000u; k->cues[k->ncues].pos = k->seg0 + pos; k->ncues++;
            }
        }
        q = d + sz;
    }
}

/* Abre: 1 bien; 0 no es Matroska o no tiene pistas que SOMA sepa leer */
static int mkv_open(struct mkv *k, mkv_rd_fn rd, uint64_t fsize, void *(*alloc)(uint64_t))
{
    __builtin_memset(k, 0, sizeof *k); k->rd = rd; k->fsize = fsize; k->scale_ns = 1000000u;
    uint32_t id; uint64_t sz, d;
    if (!mkv_hdr(k, 0, &id, &sz, &d) || id != MKV_ID_EBML || sz == MKV_UNKNOWN) return 0;
    uint64_t p = d + sz;
    if (!mkv_hdr(k, p, &id, &sz, &d) || id != MKV_ID_SEGMENT) return 0;
    k->seg0 = d; k->seg_end = sz == MKV_UNKNOWN ? fsize : d + sz;
    uint64_t cues_pos = 0; double dur = 0;
    for (p = d; p < k->seg_end;) {
        if (!mkv_hdr(k, p, &id, &sz, &d)) break;
        if (id == MKV_ID_CLUSTER) { if (!k->first_cluster) k->first_cluster = p; if (sz == MKV_UNKNOWN) break; p = d + sz; if (k->v.present || k->a.present) break; continue; }
        if (sz == MKV_UNKNOWN) break;
        if (id == MKV_ID_INFO) {
            for (uint64_t q = d; q < d + sz;) {
                uint32_t id2; uint64_t s2, d2; if (!mkv_hdr(k, q, &id2, &s2, &d2) || s2 == MKV_UNKNOWN) break;
                if (id2 == MKV_ID_TCSCALE) { uint64_t s = mkv_uint(k, d2, s2); if (s >= 1 && s <= 1000000000u) k->scale_ns = s; }
                else if (id2 == MKV_ID_DURATION) dur = mkv_float(k, d2, s2);
                q = d2 + s2;
            }
        } else if (id == MKV_ID_TRACKS) mkv_tracks(k, d, d + sz, alloc);
        else if (id == MKV_ID_CUES) cues_pos = p;
        else if (id == MKV_ID_SEEKHEAD) {
            for (uint64_t q = d; q < d + sz;) {
                uint32_t id2; uint64_t s2, d2; if (!mkv_hdr(k, q, &id2, &s2, &d2) || s2 == MKV_UNKNOWN) break;
                if (id2 == MKV_ID_SEEK) {
                    uint64_t sid = 0, spos = 0;
                    for (uint64_t r = d2; r < d2 + s2;) {
                        uint32_t id3; uint64_t s3, d3; if (!mkv_hdr(k, r, &id3, &s3, &d3) || s3 == MKV_UNKNOWN) break;
                        if (id3 == MKV_ID_SEEKID) sid = mkv_uint(k, d3, s3); else if (id3 == MKV_ID_SEEKPOS) spos = mkv_uint(k, d3, s3);
                        r = d3 + s3;
                    }
                    if (sid == MKV_ID_CUES && k->seg0 + spos < fsize) cues_pos = k->seg0 + spos;
                }
                q = d2 + s2;
            }
        }
        p = d + sz;
    }
    if (!k->first_cluster || (!k->v.present && !k->a.present)) return 0;
    if (dur > 0 && dur < 1e15) { double v = dur * (double)k->scale_ns / 1000.0; if (v < 1.8e19) k->dur_us = (uint64_t)v; }   /* SOMA_750_GITHUB: sin desbordar */
    if (cues_pos && mkv_hdr(k, cues_pos, &id, &sz, &d) && id == MKV_ID_CUES && sz != MKV_UNKNOWN) mkv_read_cues(k, d, d + sz, alloc);
    k->pos = k->first_cluster;
    return 1;
}

/* una muestra nueva: la pone en la tabla de su pista (que crece). 0 = sin memoria */
typedef int (*mkv_add_fn)(int video, uint64_t off, uint32_t size, uint64_t pts_us, int key);

/* un Block: cabecera (pista, tiempo, banderas) y sus cuadros (con lacing) */
static int mkv_block(struct mkv *k, uint64_t d, uint64_t sz, int key_known, int key, mkv_add_fn add)
{
    uint8_t b[16]; uint32_t n = sz < 16 ? (uint32_t)sz : 16u;
    if (n < 4 || k->rd(d, n, b) < 0) return 0;
    uint64_t trk; uint32_t l;
    if (!mkv_vint(b, n, &trk, &l, 0) || l + 3 > n) return 1;
    int video = k->v.present && trk == k->v.num, audio = k->a.present && trk == k->a.num;
    if (!video && !audio) return 1;
    int16_t rel = (int16_t)(((uint16_t)b[l] << 8) | b[l + 1]); uint8_t fl = b[l + 2];
    int64_t tc = (int64_t)k->cl_tc + rel; if (tc < 0) tc = 0;
    uint64_t pts = (uint64_t)tc * k->scale_ns / 1000u;
    if (!key_known) key = (fl & 0x80) != 0;
    if (!video) key = 1;
    uint64_t p = d + l + 3, end = d + sz;
    int lacing = (fl >> 1) & 3;
    if (pts > k->last_us) k->last_us = pts;
    if (!lacing) return add(video, p, (uint32_t)(end - p), pts, key);
    uint8_t cnt8; if (k->rd(p, 1, &cnt8) < 0) return 0;
    uint32_t nf = (uint32_t)cnt8 + 1; p++;
    uint32_t tam[256]; uint64_t suma = 0;
    if (lacing == 2) {                                         /* tamanos iguales */
        uint64_t t = (end - p) / nf; for (uint32_t i = 0; i < nf; i++) tam[i] = (uint32_t)t;
        suma = t * nf;
    } else {
        for (uint32_t i = 0; i + 1 < nf; i++) {
            if (lacing == 1) {                                 /* Xiph: 255 + 255 + ... + resto */
                uint64_t t = 0; uint8_t c;
                do { if (p >= end || k->rd(p, 1, &c) < 0) return 1; p++; t += c; } while (c == 255);
                tam[i] = (uint32_t)t;
            } else {                                           /* EBML: el primero absoluto, los demas diferencias con signo */
                uint8_t v[8]; uint32_t m = end - p < 8 ? (uint32_t)(end - p) : 8u; uint64_t x; uint32_t ll;
                if (!m || k->rd(p, m, v) < 0 || !mkv_vint(v, m, &x, &ll, 0)) return 1;
                p += ll;
                if (i == 0) tam[i] = (uint32_t)x;
                else { int64_t dd = (int64_t)x - (((int64_t)1 << (7 * ll - 1)) - 1); int64_t t = (int64_t)tam[i - 1] + dd; if (t < 0) return 1; tam[i] = (uint32_t)t; }
            }
            suma += tam[i];
        }
        if (suma > end - p) return 1;
        tam[nf - 1] = (uint32_t)(end - p - suma); suma = end - p;
    }
    if (suma > end - p) return 1;
    for (uint32_t i = 0; i < nf; i++) { if (!add(video, p, tam[i], pts, key)) return 0; p += tam[i]; }
    return 1;
}

/* Explora Cluster desde k->pos hasta tener muestras con tiempo >= hasta_us (o el final). 0 = sin memoria; 1 = bien */
static int mkv_scan(struct mkv *k, uint64_t hasta_us, mkv_add_fn add)
{
    int vueltas = 0;
    while (!k->fin && k->last_us < hasta_us && ++vueltas < 20000) {
        uint32_t id; uint64_t sz, d;
        if (k->hay && k->pos + 32 > k->hay) break;
        if (k->pos >= k->seg_end || !mkv_hdr(k, k->pos, &id, &sz, &d)) { k->fin = 1; break; }
        if (id == MKV_ID_CLUSTER) { k->cl_tc = 0; k->pos = d; continue; }            /* se entra: sus hijos siguen */
        if (sz == MKV_UNKNOWN) { k->fin = 1; break; }
        if (id == MKV_ID_TIMECODE) k->cl_tc = mkv_uint(k, d, sz);
        else if (id == MKV_ID_SBLOCK) { if (!mkv_block(k, d, sz, 0, 0, add)) return 0; }
        else if (id == MKV_ID_BGROUP) {
            uint64_t bd = 0, bs = 0; int ref = 0;
            for (uint64_t q = d; q < d + sz;) {
                uint32_t id2; uint64_t s2, d2; if (!mkv_hdr(k, q, &id2, &s2, &d2) || s2 == MKV_UNKNOWN) break;
                if (id2 == MKV_ID_BLOCK) { bd = d2; bs = s2; } else if (id2 == MKV_ID_REFBLOCK) ref = 1;
                q = d2 + s2;
            }
            if (bs && !mkv_block(k, bd, bs, 1, !ref, add)) return 0;
        }
        k->pos = d + sz;
    }
    return 1;
}
/* Donde empezar a explorar para llegar a t: el ultimo Cue antes de t, o el primer Cluster */
static uint64_t mkv_seek_pos(struct mkv *k, uint64_t t_us)
{
    uint64_t pos = k->first_cluster;
    for (uint32_t i = 0; i < k->ncues; i++) { if (k->cues[i].t_us <= t_us) pos = k->cues[i].pos; else break; }
    return pos;
}
#endif
