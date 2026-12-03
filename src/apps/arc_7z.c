/* SOMA_461_FORMATOS: ver arc_7z.h. Formato: 7zFormat.txt de 7-Zip (Igor Pavlov). */
#include "arc_7z.h"

static void zero(void *d, uint32_t n) { uint8_t *a = (uint8_t *)d; while (n--) *a++ = 0; }
static void cpy(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }
static void scpy(char *d, const char *s, uint32_t cap) { uint32_t i = 0; if (!cap) return; while (s[i] && i + 1 < cap) { d[i] = s[i]; i++; } d[i] = 0; }
static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint64_t r64(const uint8_t *p) { return (uint64_t)r32(p) | ((uint64_t)r32(p + 4) << 32); }

#define MAXCOD 4
#define MAX_FOLD 1000000u
#define CAB_MAX (64u << 20)
#define K_END 0x00
#define K_HEADER 0x01
#define K_ARCHPROPS 0x02
#define K_ADDSTREAMS 0x03
#define K_MAINSTREAMS 0x04
#define K_FILES 0x05
#define K_PACK 0x06
#define K_UNPACK 0x07
#define K_SUBSTREAMS 0x08
#define K_SIZE 0x09
#define K_CRC 0x0A
#define K_FOLDER 0x0B
#define K_CODERS_UNP 0x0C
#define K_NUM_UNP 0x0D
#define K_EMPTY_STREAM 0x0E
#define K_EMPTY_FILE 0x0F
#define K_NAME 0x11
#define K_MTIME 0x14
#define K_ATTR 0x15
#define K_ENCODED 0x17
#define K_DUMMY 0x19

/* tipos de codificador */
#define C_NO 0
#define C_COPY 1
#define C_LZMA 2
#define C_LZMA2 3
#define C_BZ2 4
#define C_DEFLATE 5
#define C_AES 6
#define C_FILTRO 7

struct cod { int tipo, filtro; uint32_t nin, nout; uint8_t props[32]; uint32_t np; };
struct carpeta {
    uint32_t ncod, nbind, npack;
    struct cod c[MAXCOD];
    uint32_t bin[MAXCOD], bout[MAXCOD], pack_in[MAXCOD];
    uint64_t unp[MAXCOD];
    uint32_t crc; int hay_crc, soportada, aes;
    uint32_t primer_pack, nsub;
    uint64_t pack_off, pack_tam;
    uint32_t cadena[MAXCOD], ncadena;      /* de la salida principal hacia el flujo empaquetado */
};
struct arc_7z {
    uint32_t nf; struct carpeta *f;
    uint32_t np; uint64_t *pack_tam; uint64_t pack_pos;
    uint32_t ns; uint64_t *st_tam; uint32_t *st_crc; uint8_t *st_hay; uint32_t *st_carpeta;
    uint8_t clave[32]; int clave_ok; uint8_t sal[16]; uint32_t nsal, ciclos; char clave_txt[128];
    int cab_aes;                           /* la cabecera venia cifrada: si no se entiende, la contrasena esta mal */
};

struct rd { const uint8_t *p; uint64_t n, i; int err; };
static uint8_t byte(struct rd *r) { if (r->i >= r->n) { r->err = 1; return 0; } return r->p[r->i++]; }
static uint64_t num(struct rd *r)
{
    uint8_t f = byte(r), m = 0x80; uint64_t v = 0;
    for (int i = 0; i < 8; i++) {
        if (!(f & m)) { v |= (uint64_t)(f & (m - 1)) << (8 * i); return v; }
        v |= (uint64_t)byte(r) << (8 * i);
        m >>= 1;
    }
    return v;
}
static void salta(struct rd *r, uint64_t n) { if (n > r->n - r->i) { r->err = 1; r->i = r->n; } else r->i += n; }
/* vector de bits (el primero en el bit mas alto); devuelve cuantos estan a 1 */
static uint32_t bits(struct rd *r, uint8_t *v, uint32_t n)
{
    uint32_t k = 0; uint8_t b = 0;
    for (uint32_t i = 0; i < n; i++) { if (!(i & 7)) b = byte(r); v[i] = (b >> (7 - (i & 7))) & 1; k += v[i]; }
    return k;
}
static void digests(struct rd *r, uint32_t n, uint8_t *hay, uint32_t *crc)
{
    uint8_t todos = byte(r);
    if (todos) for (uint32_t i = 0; i < n; i++) hay[i] = 1;
    else bits(r, hay, n);
    for (uint32_t i = 0; i < n && !r->err; i++) if (hay[i]) { uint8_t b[4]; for (int k = 0; k < 4; k++) b[k] = byte(r); crc[i] = r32(b); }
}

static void libera(struct arc_7z *z)
{
    if (z->f) arc_free(z->f);
    if (z->pack_tam) arc_free(z->pack_tam);
    if (z->st_tam) arc_free(z->st_tam);
    if (z->st_crc) arc_free(z->st_crc);
    if (z->st_hay) arc_free(z->st_hay);
    if (z->st_carpeta) arc_free(z->st_carpeta);
    z->f = 0; z->pack_tam = 0; z->st_tam = 0; z->st_crc = 0; z->st_hay = 0; z->st_carpeta = 0;
    z->nf = z->np = z->ns = 0;
}
void arc_7z_cierra(struct arc_7z *z) { if (!z) return; libera(z); zero(z, sizeof *z); arc_free(z); }

static void id_de(struct cod *c, const uint8_t *id, uint32_t n)
{
    c->tipo = C_NO;
    uint32_t v = 0; for (uint32_t i = 0; i < n && i < 4; i++) v = (v << 8) | id[i];
    if (n == 1 && v == 0x00) c->tipo = C_COPY;
    else if (n == 1 && v == 0x21) c->tipo = C_LZMA2;
    else if (n == 1 && v == 0x03) { c->tipo = C_FILTRO; c->filtro = ARC_F_DELTA; }
    else if (n == 3 && v == 0x030101) c->tipo = C_LZMA;
    else if (n == 3 && v == 0x040108) c->tipo = C_DEFLATE;
    else if (n == 3 && v == 0x040202) c->tipo = C_BZ2;
    else if (n == 4 && v == 0x03030103) { c->tipo = C_FILTRO; c->filtro = ARC_F_X86; }
    else if (n == 4 && v == 0x03030205) { c->tipo = C_FILTRO; c->filtro = ARC_F_PPC; }
    else if (n == 4 && v == 0x03030501) { c->tipo = C_FILTRO; c->filtro = ARC_F_ARM; }
    else if (n == 4 && v == 0x03030701) { c->tipo = C_FILTRO; c->filtro = ARC_F_ARMT; }
    else if (n == 4 && v == 0x03030805) { c->tipo = C_FILTRO; c->filtro = ARC_F_SPARC; }
    else if (n == 4 && v == 0x06F10701) c->tipo = C_AES;
}
static int carpeta_lee(struct rd *r, struct carpeta *f)
{
    zero(f, sizeof *f);
    uint64_t nc = num(r);
    if (nc < 1 || nc > 64) return -1;
    uint32_t tin = 0, tout = 0;
    f->soportada = nc <= MAXCOD;
    for (uint64_t i = 0; i < nc && !r->err; i++) {
        uint8_t fl = byte(r);
        uint32_t idn = fl & 0x0F;
        uint8_t id[16];
        for (uint32_t k = 0; k < idn; k++) id[k] = byte(r);
        uint64_t ni = 1, no = 1;
        if (fl & 0x10) { ni = num(r); no = num(r); if (ni > 64 || no > 64) return -1; }
        uint64_t np = 0; const uint8_t *pp = 0;
        if (fl & 0x20) { np = num(r); if (np > r->n - r->i) return -1; pp = r->p + r->i; salta(r, np); }
        if (fl & 0x80) return -1;                               /* metodos alternativos: no existen en la practica */
        if (i < MAXCOD) {
            struct cod *c = &f->c[i];
            id_de(c, id, idn);
            c->nin = (uint32_t)ni; c->nout = (uint32_t)no;
            if (np <= sizeof c->props) { c->np = (uint32_t)np; if (np) cpy(c->props, pp, (uint32_t)np); } else c->tipo = C_NO;
            if (c->tipo == C_NO || ni != 1 || no != 1) f->soportada = 0;
            if (c->tipo == C_AES) f->aes = 1;
        }
        tin += (uint32_t)ni; tout += (uint32_t)no;
    }
    if (r->err || tout < 1 || tout > 64 || tin > 64) return -1;
    f->ncod = nc > MAXCOD ? MAXCOD : (uint32_t)nc;
    uint32_t nb = tout - 1;
    if (nb > tin) return -1;
    for (uint32_t i = 0; i < nb; i++) { uint64_t a = num(r), b = num(r); if (a >= tin || b >= tout) return -1; if (i < MAXCOD) { f->bin[i] = (uint32_t)a; f->bout[i] = (uint32_t)b; } }
    f->nbind = nb;
    uint32_t npk = tin - nb;
    if (npk < 1) return -1;
    if (npk == 1) {
        for (uint32_t k = 0; k < tin; k++) { int atado = 0; for (uint32_t j = 0; j < nb && j < MAXCOD; j++) if (f->bin[j] == k) atado = 1; if (!atado) { f->pack_in[0] = k; break; } }
    } else for (uint32_t i = 0; i < npk; i++) { uint64_t a = num(r); if (i < MAXCOD) f->pack_in[i] = (uint32_t)a; }
    f->npack = npk;
    if (npk != 1 || tout > MAXCOD || nb > MAXCOD) f->soportada = 0;
    /* la cadena: de la salida no atada hacia el flujo empaquetado (todos con una entrada y una salida) */
    if (f->soportada) {
        uint32_t out = 0;
        for (uint32_t k = 0; k < tout; k++) { int atado = 0; for (uint32_t j = 0; j < nb; j++) if (f->bout[j] == k) atado = 1; if (!atado) { out = k; break; } }
        for (uint32_t paso = 0; paso <= f->ncod; paso++) {
            uint32_t c = out;                                   /* con 1 entrada y 1 salida, el codificador c tiene la salida c y la entrada c */
            if (c >= f->ncod) { f->soportada = 0; break; }
            f->cadena[f->ncadena++] = c;
            if (c == f->pack_in[0]) break;
            int hay = 0;
            for (uint32_t j = 0; j < nb; j++) if (f->bin[j] == c) { out = f->bout[j]; hay = 1; break; }
            if (!hay || f->ncadena >= f->ncod) { if (!hay) f->soportada = 0; if (f->ncadena >= f->ncod && hay) f->soportada = 0; break; }
        }
    }
    return 0;
}
static uint64_t carpeta_tam(const struct carpeta *f)
{
    if (!f->ncadena) {
        /* la salida no atada */
        uint32_t tout = 0; for (uint32_t i = 0; i < f->ncod; i++) tout += f->c[i].nout;
        for (uint32_t k = 0; k < tout && k < MAXCOD; k++) { int atado = 0; for (uint32_t j = 0; j < f->nbind; j++) if (f->bout[j] == k) atado = 1; if (!atado) return f->unp[k]; }
        return 0;
    }
    return f->unp[f->cadena[0]];
}

static int streams_lee(struct rd *r, struct arc_7z *z)
{
    uint64_t t = num(r);
    if (t == K_PACK) {
        z->pack_pos = num(r);
        uint64_t np = num(r);
        if (np > MAX_FOLD) return -1;
        z->np = (uint32_t)np;
        z->pack_tam = (uint64_t *)arc_alloc((z->np + 1) * 8u);
        if (!z->pack_tam) return ARC_E_MEMORIA;
        zero(z->pack_tam, (z->np + 1) * 8u);
        for (;;) {
            t = num(r);
            if (r->err) return -1;
            if (t == K_END) break;
            if (t == K_SIZE) { for (uint32_t i = 0; i < z->np; i++) z->pack_tam[i] = num(r); continue; }
            if (t == K_CRC) {
                uint8_t *hay = (uint8_t *)arc_alloc(z->np + 1); uint32_t *crc = (uint32_t *)arc_alloc((z->np + 1) * 4u);
                if (!hay || !crc) { if (hay) arc_free(hay); if (crc) arc_free(crc); return ARC_E_MEMORIA; }
                digests(r, z->np, hay, crc); arc_free(hay); arc_free(crc); continue;
            }
            salta(r, num(r));
        }
        t = num(r);
    }
    if (t == K_UNPACK) {
        if (num(r) != K_FOLDER) return -1;
        uint64_t nf = num(r);
        if (nf > MAX_FOLD || byte(r) != 0) return -1;
        z->nf = (uint32_t)nf;
        z->f = (struct carpeta *)arc_alloc((z->nf + 1) * (uint32_t)sizeof(struct carpeta));
        if (!z->f) return ARC_E_MEMORIA;
        for (uint32_t i = 0; i < z->nf; i++) if (carpeta_lee(r, &z->f[i]) || r->err) return -1;
        if (num(r) != K_CODERS_UNP) return -1;
        for (uint32_t i = 0; i < z->nf; i++) {
            uint32_t tout = 0; for (uint32_t k = 0; k < z->f[i].ncod; k++) tout += z->f[i].c[k].nout;
            for (uint32_t k = 0; k < tout; k++) { uint64_t v = num(r); if (k < MAXCOD) z->f[i].unp[k] = v; }
            z->f[i].nsub = 1;
        }
        for (;;) {
            t = num(r);
            if (r->err) return -1;
            if (t == K_END) break;
            if (t == K_CRC) {
                uint8_t *hay = (uint8_t *)arc_alloc(z->nf + 1); uint32_t *crc = (uint32_t *)arc_alloc((z->nf + 1) * 4u);
                if (!hay || !crc) { if (hay) arc_free(hay); if (crc) arc_free(crc); return ARC_E_MEMORIA; }
                digests(r, z->nf, hay, crc);
                for (uint32_t i = 0; i < z->nf; i++) { z->f[i].hay_crc = hay[i]; z->f[i].crc = crc[i]; }
                arc_free(hay); arc_free(crc); continue;
            }
            salta(r, num(r));
        }
        t = num(r);
    }
    /* flujos de salida (los archivos): por defecto uno por carpeta */
    uint64_t total = 0;
    int sub = t == K_SUBSTREAMS;
    if (t == K_SUBSTREAMS) {
        t = num(r);
        if (t == K_NUM_UNP) {
            for (uint32_t i = 0; i < z->nf; i++) { uint64_t v = num(r); if (v > ARC_MAX_ENTRADAS) return -1; z->f[i].nsub = (uint32_t)v; }
            t = num(r);
        }
    }
    for (uint32_t i = 0; i < z->nf; i++) { total += z->f[i].nsub; if (total > ARC_MAX_ENTRADAS) return -1; }
    z->ns = (uint32_t)total;
    z->st_tam = (uint64_t *)arc_alloc((z->ns + 1) * 8u); z->st_crc = (uint32_t *)arc_alloc((z->ns + 1) * 4u);
    z->st_hay = (uint8_t *)arc_alloc(z->ns + 1); z->st_carpeta = (uint32_t *)arc_alloc((z->ns + 1) * 4u);
    if (!z->st_tam || !z->st_crc || !z->st_hay || !z->st_carpeta) return ARC_E_MEMORIA;
    zero(z->st_hay, z->ns + 1);
    uint32_t s = 0;
    int hay_tam = t == K_SIZE;
    for (uint32_t i = 0; i < z->nf; i++) {
        uint64_t ft = carpeta_tam(&z->f[i]), suma = 0;
        for (uint32_t k = 0; k < z->f[i].nsub; k++) {
            z->st_carpeta[s] = i;
            if (k + 1 < z->f[i].nsub) { uint64_t v = hay_tam ? num(r) : 0; z->st_tam[s] = v; suma += v; }
            else { if (suma > ft) return -1; z->st_tam[s] = ft - suma; }
            s++;
        }
    }
    if (hay_tam) t = num(r);
    /* los CRC: los que no sabe ya la carpeta */
    if (t == K_CRC) {
        uint32_t nd = 0;
        for (uint32_t i = 0; i < z->nf; i++) if (!(z->f[i].nsub == 1 && z->f[i].hay_crc)) nd += z->f[i].nsub;
        uint8_t *hay = (uint8_t *)arc_alloc(nd + 1); uint32_t *crc = (uint32_t *)arc_alloc((nd + 1) * 4u);
        if (!hay || !crc) { if (hay) arc_free(hay); if (crc) arc_free(crc); return ARC_E_MEMORIA; }
        digests(r, nd, hay, crc);
        uint32_t q = 0; s = 0;
        for (uint32_t i = 0; i < z->nf; i++) {
            if (z->f[i].nsub == 1 && z->f[i].hay_crc) { z->st_hay[s] = 1; z->st_crc[s] = z->f[i].crc; s++; continue; }
            for (uint32_t k = 0; k < z->f[i].nsub; k++, s++, q++) { z->st_hay[s] = hay[q]; z->st_crc[s] = crc[q]; }
        }
        arc_free(hay); arc_free(crc);
        t = num(r);
    } else {
        s = 0;
        for (uint32_t i = 0; i < z->nf; i++) { if (z->f[i].nsub == 1 && z->f[i].hay_crc) { z->st_hay[s] = 1; z->st_crc[s] = z->f[i].crc; } s += z->f[i].nsub; }
    }
    while (t != K_END && !r->err) { salta(r, num(r)); t = num(r); }
    if (sub && !r->err) t = num(r);                              /* el final de StreamsInfo, tras el de SubStreamsInfo */
    if (r->err || t != K_END) return -1;
    /* donde empieza el flujo empaquetado de cada carpeta */
    uint64_t off = 32 + z->pack_pos; uint32_t pk = 0;
    for (uint32_t i = 0; i < z->nf; i++) {
        z->f[i].primer_pack = pk;
        if (pk + z->f[i].npack > z->np) return -1;
        z->f[i].pack_off = off; z->f[i].pack_tam = z->f[i].npack == 1 ? z->pack_tam[pk] : 0;
        for (uint32_t k = 0; k < z->f[i].npack; k++) off += z->pack_tam[pk + k];
        pk += z->f[i].npack;
    }
    return 0;
}

/* la cadena de etapas que descomprime la carpeta f */
static int clave_de(struct arc_7z *z, const struct cod *c, const char *clave, uint8_t iv[16])
{
    if (!clave || !*clave) return ARC_E_CLAVE;
    if (c->np < 1) return ARC_E_FORMATO;
    uint32_t b0 = c->props[0], ciclos = b0 & 0x3F, ns = 0, ni = 0;
    if (b0 & 0xC0) {
        if (c->np < 2) return ARC_E_FORMATO;
        uint32_t b1 = c->props[1];
        ns = ((b0 >> 7) & 1) + (b1 >> 4); ni = ((b0 >> 6) & 1) + (b1 & 0x0F);
    }
    if (2 + ns + ni > c->np || ns > 16 || ni > 16) return ARC_E_FORMATO;
    const uint8_t *sal = c->props + 2;
    zero(iv, 16); cpy(iv, sal + ns, ni);
    uint32_t cl = 0; while (clave[cl]) cl++;
    int igual = z->clave_ok && z->ciclos == ciclos && z->nsal == ns && cl < sizeof z->clave_txt;
    for (uint32_t i = 0; igual && i < ns; i++) if (z->sal[i] != sal[i]) igual = 0;
    for (uint32_t i = 0; igual && i <= cl; i++) if (z->clave_txt[i] != clave[i]) igual = 0;
    if (!igual) {
        if (arc_7zaes_clave(clave, sal, ns, ciclos, z->clave)) return ARC_E_METODO;
        z->clave_ok = 1; z->ciclos = ciclos; z->nsal = ns; cpy(z->sal, sal, ns); scpy(z->clave_txt, clave, sizeof z->clave_txt);
    }
    return 0;
}
static struct arc_et *carpeta_et(struct arc_7z *z, const struct arc_io *io, struct carpeta *f, const char *clave, int *err)
{
    *err = 0;
    if (!f->soportada) { *err = ARC_E_METODO; return 0; }
    if (f->pack_off > io->tam || f->pack_tam > io->tam - f->pack_off) { *err = ARC_E_CORTADO; return 0; }
    struct arc_et *e = arc_et_rango(io, f->pack_off, f->pack_tam);
    if (!e) { *err = ARC_E_MEMORIA; return 0; }
    for (int k = (int)f->ncadena - 1; k >= 0; k--) {
        uint32_t ci = f->cadena[k];
        struct cod *c = &f->c[ci];
        uint64_t unp = f->unp[ci];
        struct arc_et *n = 0;
        if (c->tipo == C_COPY) n = arc_et_limite(e, unp);
        else if (c->tipo == C_LZMA) { if (c->np < 5) { *err = ARC_E_FORMATO; break; } n = arc_et_vdec(e, AV_LZMA, c->props[0], r32(c->props + 1), unp, err); }
        else if (c->tipo == C_LZMA2) { uint32_t d = c->np >= 1 ? alz_lzma2_dic(c->props[0]) : 0; if (!d) { *err = ARC_E_FORMATO; break; } n = arc_et_vdec(e, AV_LZMA2, 0, d, unp, err); }
        else if (c->tipo == C_BZ2) { n = arc_et_vdec(e, AV_BZ2, 0, 0, unp, err); }
        else if (c->tipo == C_DEFLATE) { struct arc_et *d = arc_et_infla(e); n = d ? arc_et_limite(d, unp) : 0; if (d && !n) arc_et_cierra(d), e = 0; }
        else if (c->tipo == C_AES) {
            uint8_t iv[16];
            int r = clave_de(z, c, clave, iv);
            if (r) { *err = r; break; }
            struct arc_et *d = arc_et_aes(e, z->clave, iv);
            n = d ? arc_et_limite(d, unp) : 0;
            if (d && !n) arc_et_cierra(d), e = 0;
        } else if (c->tipo == C_FILTRO) {
            uint32_t dist = c->filtro == ARC_F_DELTA ? (c->np >= 1 ? (uint32_t)c->props[0] + 1 : 1) : 0;
            if (c->filtro != ARC_F_DELTA && c->np >= 4 && r32(c->props)) { *err = ARC_E_METODO; break; }
            n = arc_et_filtro(e, c->filtro, dist);
        } else { *err = ARC_E_METODO; break; }
        if (!n) { if (!*err) *err = ARC_E_MEMORIA; break; }
        e = n;
    }
    if (*err) { if (e) arc_et_cierra(e); return 0; }
    return e;
}

static int lee_cabecera(struct arc_7z *z, const struct arc_io *io, const char *clave, uint8_t **cab, uint64_t *ncab, char *aviso, uint32_t cap)
{
    uint8_t s[32];
    if (io->tam < 32 || io->lee(io->lctx, 0, s, 32) != 32) return ARC_E_CORTADO;
    static const uint8_t mg[6] = { '7', 'z', 0xBC, 0xAF, 0x27, 0x1C };
    for (int i = 0; i < 6; i++) if (s[i] != mg[i]) return ARC_E_FORMATO;
    if (s[6] != 0) return ARC_E_METODO;
    if (arc_crc32(0, s + 12, 20) != r32(s + 8)) return ARC_E_FORMATO;
    uint64_t off = r64(s + 12), tam = r64(s + 20); uint32_t crc = r32(s + 28);
    if (tam == 0) { *cab = 0; *ncab = 0; return 0; }               /* archivo vacio */
    if (tam > CAB_MAX || off > io->tam - 32 || tam > io->tam - 32 - off) return ARC_E_CORTADO;
    uint8_t *b = (uint8_t *)arc_alloc((uint32_t)tam);
    if (!b) return ARC_E_MEMORIA;
    if (io->lee(io->lctx, 32 + off, b, (uint32_t)tam) != (int)tam) { arc_free(b); return ARC_E_LEER; }
    if (arc_crc32(0, b, (uint32_t)tam) != crc) { arc_free(b); return ARC_E_CRC; }
    for (int vuelta = 0; vuelta < 4 && tam && b[0] == K_ENCODED; vuelta++) {
        struct rd r = { b, tam, 1, 0 };
        struct arc_7z t; zero(&t, sizeof t);
        int q = streams_lee(&r, &t);
        if (q || t.nf < 1) { libera(&t); arc_free(b); return q == ARC_E_MEMORIA ? q : ARC_E_FORMATO; }
        uint64_t nt = carpeta_tam(&t.f[0]);
        if (nt > CAB_MAX) { libera(&t); arc_free(b); return ARC_E_LIMITE; }
        int err = 0;
        cpy(t.clave, z->clave, 32); t.clave_ok = z->clave_ok; t.ciclos = z->ciclos; t.nsal = z->nsal; cpy(t.sal, z->sal, 16); scpy(t.clave_txt, z->clave_txt, sizeof t.clave_txt);
        struct arc_et *e = carpeta_et(&t, io, &t.f[0], clave, &err);
        uint8_t *nb = e ? (uint8_t *)arc_alloc((uint32_t)nt + 1) : 0;
        int k = (e && nb) ? arc_et_lee_todo(e, nb, (uint32_t)nt) : -1;
        if (e && e->aviso[0] && aviso && !aviso[0]) scpy(aviso, e->aviso, cap);
        if (e) arc_et_cierra(e);
        if (t.clave_ok) { cpy(z->clave, t.clave, 32); z->clave_ok = 1; z->ciclos = t.ciclos; z->nsal = t.nsal; cpy(z->sal, t.sal, 16); scpy(z->clave_txt, t.clave_txt, sizeof z->clave_txt); }
        int aes = t.f[0].aes;
        if (aes) z->cab_aes = 1;
        int crc_mal = nb && k == (int)nt && t.f[0].hay_crc && arc_crc32(0, nb, (uint32_t)nt) != t.f[0].crc;
        libera(&t); arc_free(b);
        if (!e) { if (nb) arc_free(nb); return err ? err : ARC_E_MEMORIA; }
        if (!nb) return ARC_E_MEMORIA;
        if (k != (int)nt || crc_mal) { arc_free(nb); return aes ? ARC_E_CLAVE : (k < 0 ? k : ARC_E_CRC); }
        b = nb; tam = nt;
    }
    *cab = b; *ncab = tam;
    return 0;
}

static uint32_t dos_de_filetime(uint64_t ft)
{
    if (ft < 116444736000000000ull) return arc_dos_de_unix(0);
    return arc_dos_de_unix((ft - 116444736000000000ull) / 10000000ull);
}

int arc_7z_abre(const struct arc_io *io, const char *clave, struct arc_lista *l, struct arc_7z **zp, char *aviso, uint32_t cap)
{
    *zp = 0;
    if (aviso && cap) aviso[0] = 0;
    struct arc_7z *z = (struct arc_7z *)arc_alloc(sizeof *z);
    if (!z) return ARC_E_MEMORIA;
    zero(z, sizeof *z);
    uint8_t *cab = 0; uint64_t ncab = 0;
    int r = lee_cabecera(z, io, clave, &cab, &ncab, aviso, cap);
    if (r) { arc_7z_cierra(z); return r; }
    if (!ncab) { *zp = z; return ARC_OK; }
    struct rd R = { cab, ncab, 0, 0 };
    uint8_t *vacio = 0, *vfile = 0, *esdir = 0; uint32_t *attr = 0; uint64_t *mt = 0; uint8_t *hay_mt = 0, *hay_attr = 0;
    char *nb = (char *)arc_alloc(ARC_MAX_NOMBRE * 3 + 8);
    uint64_t nfiles = 0; const uint8_t *nombres = 0; uint64_t nnombres = 0;
    r = ARC_E_FORMATO;
    if (!nb) { r = ARC_E_MEMORIA; goto fin; }
    if (byte(&R) != K_HEADER) goto fin;
    uint64_t t = num(&R);
    if (t == K_ARCHPROPS) { for (;;) { uint64_t p = num(&R); if (R.err) goto fin; if (!p) break; salta(&R, num(&R)); } t = num(&R); }
    if (t == K_ADDSTREAMS) { struct arc_7z x; zero(&x, sizeof x); int q = streams_lee(&R, &x); libera(&x); if (q) goto fin; t = num(&R); }
    if (t == K_MAINSTREAMS) { int q = streams_lee(&R, z); if (q) { r = q == ARC_E_MEMORIA ? q : ARC_E_FORMATO; goto fin; } t = num(&R); }
    if (t == K_FILES) {
        nfiles = num(&R);
        if (nfiles > ARC_MAX_ENTRADAS || R.err) goto fin;
        uint32_t nf = (uint32_t)nfiles;
        vacio = (uint8_t *)arc_alloc(nf + 1); vfile = (uint8_t *)arc_alloc(nf + 1); esdir = (uint8_t *)arc_alloc(nf + 1);
        attr = (uint32_t *)arc_alloc((nf + 1) * 4u); mt = (uint64_t *)arc_alloc((nf + 1) * 8u); hay_mt = (uint8_t *)arc_alloc(nf + 1); hay_attr = (uint8_t *)arc_alloc(nf + 1);
        if (!vacio || !vfile || !esdir || !attr || !mt || !hay_mt || !hay_attr) { r = ARC_E_MEMORIA; goto fin; }
        zero(vacio, nf + 1); zero(vfile, nf + 1); zero(hay_mt, nf + 1); zero(hay_attr, nf + 1);
        uint32_t nvacios = 0;
        for (;;) {
            uint64_t p = num(&R);
            if (R.err) goto fin;
            if (p == K_END) break;
            uint64_t sz = num(&R);
            if (sz > R.n - R.i) goto fin;
            struct rd S = { R.p + R.i, sz, 0, 0 };
            if (p == K_EMPTY_STREAM) nvacios = bits(&S, vacio, nf);
            else if (p == K_EMPTY_FILE) { uint8_t *tmp = (uint8_t *)arc_alloc(nvacios + 1); if (!tmp) { r = ARC_E_MEMORIA; goto fin; } bits(&S, tmp, nvacios); uint32_t k = 0; for (uint32_t i = 0; i < nf; i++) if (vacio[i]) vfile[i] = tmp[k++]; arc_free(tmp); }
            else if (p == K_NAME) { if (byte(&S) != 0) goto fin; nombres = S.p + 1; nnombres = sz - 1; }
            else if (p == K_MTIME || p == K_ATTR) {
                uint8_t *hay = p == K_MTIME ? hay_mt : hay_attr;
                if (byte(&S)) for (uint32_t i = 0; i < nf; i++) hay[i] = 1; else bits(&S, hay, nf);
                if (byte(&S) != 0) goto fin;
                for (uint32_t i = 0; i < nf && !S.err; i++) if (hay[i]) {
                    uint8_t b8[8]; uint32_t w = p == K_MTIME ? 8 : 4;
                    for (uint32_t k = 0; k < w; k++) b8[k] = byte(&S);
                    if (p == K_MTIME) mt[i] = r64(b8); else attr[i] = r32(b8);
                }
            }
            if (S.err) goto fin;
            R.i += sz;
        }
        /* las entradas */
        uint32_t s = 0, q = 0;
        uint64_t streams_usados = 0;
        for (uint32_t i = 0; i < nf; i++) {
            struct arc_ent e; zero(&e, sizeof e);
            uint32_t k = 0;                                     /* el nombre: UTF-16LE hasta el 0 */
            while (nombres && q + 2 * k + 1 < nnombres && (nombres[q + 2 * k] || nombres[q + 2 * k + 1])) k++;
            uint32_t hn = nombres ? arc_utf16le_a_utf8(nombres + q, k > ARC_MAX_NOMBRE ? ARC_MAX_NOMBRE : k, nb, ARC_MAX_NOMBRE * 3 + 8) : 0;
            if (nombres) q += 2 * k + 2;
            if (!hn) { nb[0] = '_'; nb[1] = 0; hn = 1; }
            uint32_t a = hay_attr[i] ? attr[i] : 0;
            if ((a & 0x8000u)) e.modo = a >> 16;
            if (vacio[i]) {
                e.tipo = (!vfile[i] || (a & 0x10u)) ? ARC_T_CARPETA : ARC_T_ARCHIVO;
                e.off = ~0ull;
            } else {
                if (s >= z->ns) goto fin;
                e.tipo = ARC_T_ARCHIVO;
                e.off = s; e.tam = z->st_tam[s]; e.crc = z->st_crc[s];
                if (!z->st_hay[s]) e.extra |= ARC_X_SIN_CRC;
                struct carpeta *f = &z->f[z->st_carpeta[s]];
                e.cifrado = f->aes ? ARC_C_AES : 0;
                if (!f->soportada) { e.metodo = 0xFFFF; l->raras++; }
                s++; streams_usados++;
            }
            if ((e.modo & 0170000u) == 0120000u) e.tipo = ARC_T_ENLACE;
            e.fecha = hay_mt[i] ? dos_de_filetime(mt[i]) : 0;
            if ((r = arc_lista_pon(l, &e, nb, hn)) != 0) goto fin;
        }
        if (streams_usados != z->ns) { r = ARC_E_FORMATO; goto fin; }
        t = num(&R);
    }
    if (t != K_END || R.err) { r = ARC_E_FORMATO; goto fin; }
    /* lo comprimido de cada carpeta, repartido por sus archivos para que el listado diga algo */
    for (uint32_t i = 0; i < l->n; i++) if (l->e[i].off != ~0ull && l->e[i].off < z->ns) {
        struct carpeta *f = &z->f[z->st_carpeta[l->e[i].off]];
        uint64_t ft = carpeta_tam(f);
        uint64_t q = (ft && f->pack_tam < (1ull << 50)) ? (f->pack_tam << 12) / ft : 0;   /* la proporcion, en 1/4096 (sin coma flotante) */
        l->e[i].comp = (l->e[i].tam >> 12) * q + (((l->e[i].tam & 4095u) * q) >> 12);
    }
    r = ARC_OK;
fin:
    if (r == ARC_E_FORMATO && z->cab_aes) r = ARC_E_CLAVE;      /* una cabecera cifrada que no se entiende: la contrasena */
    if (cab) arc_free(cab);
    if (nb) arc_free(nb);
    if (vacio) arc_free(vacio);
    if (vfile) arc_free(vfile);
    if (esdir) arc_free(esdir);
    if (attr) arc_free(attr);
    if (mt) arc_free(mt);
    if (hay_mt) arc_free(hay_mt);
    if (hay_attr) arc_free(hay_attr);
    if (r) { arc_7z_cierra(z); return r; }
    *zp = z;
    return ARC_OK;
}

int arc_7z_saca(struct arc_7z *z, const struct arc_io *io, const struct arc_lista *l, const char *clave, const uint8_t *sel,
                arc_7z_quiere_fn quiere, arc_7z_hecha_fn hecha, void *ctx, char *aviso, uint32_t cap)
{
    if (aviso && cap) aviso[0] = 0;
    /* del flujo a la entrada */
    uint32_t *ent = (uint32_t *)arc_alloc((z->ns + 1) * 4u);
    uint8_t *b = (uint8_t *)arc_alloc(65536);
    if (!ent || !b) { if (ent) arc_free(ent); if (b) arc_free(b); return ARC_E_MEMORIA; }
    for (uint32_t s = 0; s < z->ns; s++) ent[s] = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < l->n; i++) if (l->e[i].off != ~0ull && l->e[i].off < z->ns) ent[l->e[i].off] = i;
    int r = ARC_OK;
    uint32_t s0 = 0;
    for (uint32_t fi = 0; fi < z->nf && r != ARC_E_CANCELA; fi++) {
        struct carpeta *f = &z->f[fi];
        uint32_t ult = 0xFFFFFFFFu;                             /* el ultimo flujo que se quiere de esta carpeta */
        for (uint32_t k = 0; k < f->nsub; k++) { uint32_t i = ent[s0 + k]; if (i != 0xFFFFFFFFu && (!sel || sel[i])) ult = k; }
        if (ult == 0xFFFFFFFFu) { s0 += f->nsub; continue; }
        int err = 0;
        struct arc_et *e = carpeta_et(z, io, f, clave, &err);
        if (!e) {
            for (uint32_t k = 0; k <= ult; k++) { uint32_t i = ent[s0 + k]; if (i != 0xFFFFFFFFu && (!sel || sel[i])) hecha(ctx, i, err); }
            if (err == ARC_E_CLAVE || err == ARC_E_MEMORIA) { r = err; break; }
            s0 += f->nsub; continue;
        }
        int roto = 0;
        for (uint32_t k = 0; k <= ult; k++) {
            uint32_t s = s0 + k, i = ent[s];
            uint64_t quedan = z->st_tam[s];
            arc_sale_fn sale = 0; void *sctx = 0;
            int quiero = i != 0xFFFFFFFFu && (!sel || sel[i]);
            if (quiero && !roto) { int q = quiere(ctx, i, &sale, &sctx); if (q < 0) { r = q; break; } if (!q) sale = 0; }
            if (roto) { if (quiero) hecha(ctx, i, roto); continue; }
            uint32_t crc = 0; int q = 0;
            while (quedan) {
                uint32_t n = quedan < 65536 ? (uint32_t)quedan : 65536u;
                int k2 = arc_et_lee_todo(e, b, n);
                if (k2 < 0) { q = k2; break; }
                if ((uint32_t)k2 != n) { q = ARC_E_CORTADO; break; }
                if (sale) { crc = arc_crc32(crc, b, n); if (sale(sctx, b, n)) { q = ARC_E_ESCRIBIR; break; } }
                quedan -= n;
            }
            if (!q && sale && z->st_hay[s] && crc != z->st_crc[s]) q = ARC_E_CRC;
            if (q && f->aes && (q == ARC_E_FORMATO || q == ARC_E_CRC || q == ARC_E_CORTADO)) q = ARC_E_CLAVE;   /* con AES, casi seguro la contrasena */
            if (q == ARC_E_LIMITE && aviso && !aviso[0]) scpy(aviso, "el diccionario es demasiado grande", cap);
            if (sale) hecha(ctx, i, q);
            if (q) {
                if (q == ARC_E_CANCELA || q == ARC_E_ESCRIBIR || q == ARC_E_CLAVE) { r = q; break; }
                roto = q;                                       /* lo demas de esta carpeta ya no se puede sacar */
            }
        }
        arc_et_cierra(e);
        if (r) break;
        s0 += f->nsub;
    }
    arc_free(ent); arc_free(b);
    return r;
}
