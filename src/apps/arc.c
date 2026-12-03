/* SOMA_460_COMPRESOR: ver arc.h. Pegamento con el sistema: lectura (unidades, USB FAT, RamFS), escritura (unidades),
 * descompresion aislada (x86_64: servicio zdec) y las ordenes de la consola. */
#include <stdint.h>
#include <stddef.h>
#include "arc.h"
#include "arc_ops.h"
#include "arc_flujos.h"   /* SOMA_461_FORMATOS */
#include "arc_7z.h"
#include "arc_rar.h"     /* SOMA_462_RAR */
#include "mem.h"
#include "fs.h"
#include "unidades.h"
#include "rng.h"
#include "hora.h"
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
#define ARC_AISLADO 1                 /* lo que se descomprime va al servicio zdec (las pruebas del anfitrion: aqui mismo) */
#include "sandbox.h"
#endif

void *arc_alloc(uint32_t n) { return kmalloc(n ? n : 1); }
void  arc_free(void *p) { kfree(p); }

/* ================================================================ cadenas */
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void put(char *d, uint32_t cap, uint32_t *p, const char *s) { while (s && *s && *p + 1 < cap) d[(*p)++] = *s++; if (cap) d[*p < cap ? *p : cap - 1] = 0; }
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t p = 0; if (!cap) return; d[0] = 0; put(d, cap, &p, s); }
static void putn(char *d, uint32_t cap, uint32_t *p, uint64_t v)
{
    char t[24]; int k = 0;
    do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 23);
    while (k && *p + 1 < cap) d[(*p)++] = t[--k];
    if (cap) d[*p < cap ? *p : cap - 1] = 0;
}
static int empieza(const char *s, const char *pre) { while (*pre) if (*s++ != *pre++) return 0; return 1; }
static char minus(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
static int termina(const char *s, const char *suf)
{
    uint32_t a = sl(s), b = sl(suf);
    if (b > a) return 0;
    for (uint32_t i = 0; i < b; i++) if (minus(s[a - b + i]) != suf[i]) return 0;
    return 1;
}
static const char *base(const char *r) { const char *b = r; for (const char *p = r; *p; p++) if (*p == '/' && p[1]) b = p + 1; return b; }
static void error(char *err, uint32_t cap, const char *a, const char *b)
{
    if (!err || !cap) return;
    uint32_t p = 0; err[0] = 0; put(err, cap, &p, a); if (b) put(err, cap, &p, b);
}

void arc_tam_txt(uint64_t b, char *out, uint32_t cap)
{
    static const char *const u[] = { "B", "KB", "MB", "GB", "TB" };
    uint32_t p = 0; out[0] = 0;
    if (b < 1024) { putn(out, cap, &p, b); put(out, cap, &p, " B"); return; }
    int k = 0; uint64_t d = 1;
    while (k < 4 && b >= d * 1024) { d *= 1024; k++; }
    uint64_t ent = b / d, dec = (b % d) * 10 / d;
    putn(out, cap, &p, ent);
    if (ent < 100 && dec) { put(out, cap, &p, ","); putn(out, cap, &p, dec); }
    put(out, cap, &p, " "); put(out, cap, &p, u[k]);
}

/* ================================================================ rutas */
int arc_puede_escribir(const char *ruta)
{
    int u = unid_ruta(ruta, 0);
    return u >= 0 && u != UNID_MODELOS && unid_activa(u);
}
int arc_existe(const char *ruta, int *es_carpeta)
{
    if (es_carpeta) *es_carpeta = 0;
    uint64_t t; int dir = 0;
    if (unid_ruta(ruta, 0) >= 0) { if (unid_tam(ruta, &t, &dir)) return 0; if (es_carpeta) *es_carpeta = dir; return 1; }
    if (vfs_es_usb(ruta)) { if (!vfs_medios || !vfs_medios->tam || vfs_medios->tam(ruta, &t, &dir)) return 0; if (es_carpeta) *es_carpeta = dir; return 1; }
    return vfs_size(ruta) >= 0;
}
static const char *const exts[] = { ".tar.gz", ".tar.xz", ".tar.bz2", ".tar.zst", ".tgz", ".txz", ".tbz2", ".tbz", ".tzst", ".tlz", ".zip", ".tar", ".gz", ".7z", ".rar", ".xz", ".bz2", ".zst", ".lzma", 0 };
static uint32_t ext_de(const char *r)
{
    for (int i = 0; exts[i]; i++) if (termina(r, exts[i])) return sl(exts[i]);
    const char *b = base(r); uint32_t n = sl(b);
    for (uint32_t i = n; i-- > 1; ) if (b[i] == '.') return n - i;
    return 0;
}
int arc_es_comprimido(const char *nombre)
{
    for (int i = 0; exts[i]; i++) if (termina(nombre, exts[i])) return 1;
    return 0;
}
void arc_libre(const char *ruta, char *out, uint32_t cap)
{
    cpy(out, ruta, cap);
    if (!arc_existe(ruta, 0)) return;
    uint32_t n = sl(ruta), e = ext_de(ruta);
    int dir = 0; arc_existe(ruta, &dir);
    if (dir) e = 0;
    for (uint32_t k = 2; k < 10000; k++) {
        uint32_t p = 0; out[0] = 0;
        for (uint32_t i = 0; i < n - e && p + 1 < cap; i++) out[p++] = ruta[i];
        out[p] = 0;
        put(out, cap, &p, " ("); putn(out, cap, &p, k); put(out, cap, &p, ")"); put(out, cap, &p, ruta + n - e);
        if (!arc_existe(out, 0)) return;
    }
}
void arc_carpeta_para(const char *archivo, char *out, uint32_t cap)
{
    char t[ARC_RUTA];
    uint32_t n = sl(archivo), e = 0;
    for (int i = 0; exts[i]; i++) if (termina(archivo, exts[i])) { e = sl(exts[i]); break; }
    if (!e) e = ext_de(archivo);
    if (e >= n) e = 0;
    uint32_t p = 0;
    for (uint32_t i = 0; i < n - e && p + 1 < sizeof t; i++) t[p++] = archivo[i];
    t[p] = 0;
    if (!e) put(t, sizeof t, &p, " (contenido)");
    arc_libre(t, out, cap);
}
static int mkdir_p(const char *ruta);
/* donde se extrae si no se dice: un .gz (un solo archivo), al lado; lo demas, en una carpeta nueva con su nombre. Si al lado no se
 * puede escribir (un USB FAT, RamFS), en Mi unidad */
void arc_destino_para(const struct arc_abierto *a, char *out, uint32_t cap)
{
    char t[ARC_RUTA];
    if (a->formato == ARC_GZ || a->formato == ARC_XZ || a->formato == ARC_BZ2 || a->formato == ARC_ZST || a->formato == ARC_LZMA) {   /* SOMA_461 */
        cpy(t, a->ruta, sizeof t);
        uint32_t n = sl(t); while (n && t[n - 1] != '/') n--;
        if (n > 1) t[n - 1] = 0; else cpy(t, "/usuario", sizeof t);
        if (!arc_puede_escribir(t)) cpy(t, "/usuario", sizeof t);
        cpy(out, t, cap);
        return;
    }
    arc_carpeta_para(a->ruta, t, sizeof t);
    if (!arc_puede_escribir(t)) { char u[ARC_RUTA]; uint32_t p = 0; u[0] = 0; put(u, sizeof u, &p, "/usuario/"); put(u, sizeof u, &p, base(t)); arc_libre(u, t, sizeof t); }
    cpy(out, t, cap);
}
static int mkdir_p(const char *ruta)
{
    char t[ARC_RUTA]; uint32_t n = sl(ruta);
    if (n >= sizeof t) return -1;
    cpy(t, ruta, sizeof t);
    int dir;
    if (arc_existe(t, &dir)) return dir ? 0 : -1;
    for (uint32_t i = 1; i <= n; i++) {
        if (t[i] != '/' && t[i] != 0) continue;
        char c = t[i]; t[i] = 0;
        if (!arc_existe(t, &dir)) { int e = unid_mkdir(t, 0); if (e && e != EXFAT_E_EXIST) return -1; }
        else if (!dir) return -1;
        t[i] = c;
    }
    return 0;
}

/* ================================================================ leer */
struct lector { int tipo; struct unid_fd fd; char ruta[ARC_RUTA]; uint8_t *mem; uint64_t tam; };
static int lector_abre(struct lector *l, const char *ruta)
{
    memset(l, 0, sizeof *l);
    cpy(l->ruta, ruta, sizeof l->ruta);
    if (vfs_agent_secret(ruta)) return ARC_E_LEER;                  /* un agente no lee archivos con secretos */
    uint64_t t = 0; int dir = 0;
    if (unid_ruta(ruta, 0) >= 0) {
        if (unid_tam(ruta, &t, &dir)) return ARC_E_LEER;
        if (dir) return ARC_E_FORMATO;
        if (unid_abrir(ruta, &l->fd)) return ARC_E_LEER;
        l->tipo = 0; l->tam = t; return ARC_OK;
    }
    if (vfs_es_usb(ruta)) {
        if (!vfs_medios || !vfs_medios->tam || vfs_medios->tam(ruta, &t, &dir) || dir) return ARC_E_LEER;
        l->tipo = 1; l->tam = t; return ARC_OK;
    }
    uint32_t n = 0;
    l->mem = (uint8_t *)vfs_read_alloc(ruta, &n);
    if (!l->mem) return ARC_E_LEER;
    l->tipo = 2; l->tam = n;
    return ARC_OK;
}
static void lector_cierra(struct lector *l) { if (l->mem) kfree(l->mem); l->mem = 0; }
static int lector_lee(void *ctx, uint64_t off, void *b, uint32_t n)
{
    struct lector *l = (struct lector *)ctx;
    if (off >= l->tam) return 0;
    if (n > l->tam - off) n = (uint32_t)(l->tam - off);
    if (l->tipo == 2) { memcpy(b, l->mem + off, n); return (int)n; }
    if (l->tipo == 0) return unid_pread(&l->fd, off, b, n);
    uint32_t h = 0;
    while (h < n) { int k = vfs_read_at(l->ruta, off + h, (uint8_t *)b + h, n - h); if (k <= 0) break; h += (uint32_t)k; }
    return h ? (int)h : -1;
}

/* ================================================================ escribir (solo unidades). Se anade en trozos de 512; lo que
 * se corrige despues (las cabeceras locales del ZIP) se cambia en memoria si aun no se ha volcado, o leyendo y reescribiendo
 * sectores enteros (exfat_pwrite solo admite sectores enteros dentro del archivo). */
#define COLA (1024u * 1024u)
struct escritor { char ruta[ARC_RUTA]; uint64_t volcado; uint8_t *cola; uint32_t ncola; int err; };
static int esc_abre(struct escritor *w, const char *ruta)
{
    memset(w, 0, sizeof *w);
    cpy(w->ruta, ruta, sizeof w->ruta);
    w->cola = (uint8_t *)kmalloc(COLA);
    if (!w->cola) return ARC_E_MEMORIA;
    if (unid_escribir(ruta, "", 0, 0) < 0) { kfree(w->cola); w->cola = 0; return ARC_E_ESCRIBIR; }
    return ARC_OK;
}
static void esc_vuelca(struct escritor *w, int todo)
{
    uint32_t k = todo ? w->ncola : (w->ncola & ~511u);
    if (!k || w->err) return;
    if (unid_anadir(w->ruta, w->cola, k, 0) < 0) { w->err = ARC_E_ESCRIBIR; return; }
    memmove(w->cola, w->cola + k, w->ncola - k);
    w->ncola -= k; w->volcado += k;
}
static int esc_pon(void *ctx, uint64_t off, const void *pv, uint32_t n)
{
    struct escritor *w = (struct escritor *)ctx;
    const uint8_t *p = (const uint8_t *)pv;
    if (w->err) return w->err;
    uint64_t fin = w->volcado + w->ncola;
    if (off == fin) {
        while (n) {
            uint32_t k = COLA - w->ncola; if (k > n) k = n;
            memcpy(w->cola + w->ncola, p, k); w->ncola += k; p += k; n -= k;
            if (w->ncola == COLA) { esc_vuelca(w, 0); if (w->err) return w->err; }
        }
        return 0;
    }
    if (off > fin || n > fin - off) return w->err = ARC_E_ESCRIBIR;
    while (n && off < w->volcado) {                         /* lo ya volcado: sectores enteros */
        uint64_t s = off & ~511ull;
        uint8_t sec[512];
        if (unid_leer(w->ruta, s, sec, 512) != 512) return w->err = ARC_E_ESCRIBIR;
        uint32_t a = (uint32_t)(off - s), k = 512 - a;
        if (k > n) k = n;
        if (off + k > w->volcado) k = (uint32_t)(w->volcado - off);
        memcpy(sec + a, p, k);
        if (unid_pwrite(w->ruta, s, sec, 512, 0) < 0) return w->err = ARC_E_ESCRIBIR;
        off += k; p += k; n -= k;
    }
    if (n) memcpy(w->cola + (off - w->volcado), p, n);
    return 0;
}
static int esc_cierra(struct escritor *w)
{
    esc_vuelca(w, 1);
    if (w->cola) kfree(w->cola);
    w->cola = 0;
    return w->err;
}
static int esc_sale(void *ctx, const uint8_t *p, uint32_t n) { struct escritor *w = (struct escritor *)ctx; return esc_pon(w, w->volcado + w->ncola, p, n); }
static int nulo_sale(void *ctx, const uint8_t *p, uint32_t n) { (void)ctx; (void)p; (void)n; return 0; }

/* ================================================================ descomprimir: aislado en x86_64 */
struct infla_ctx { uint8_t *buf; uint32_t cap; };
#define INFLA_CAP ((uint32_t)sizeof(struct ainf_est) + ARC_SALIDA + 4096u)
#if defined(ARC_AISLADO)
static int infla_fn(void *ctx, struct ainf *z, const uint8_t *in, uint32_t n, int fin, uint8_t *out, uint32_t cap, uint32_t *u, uint32_t *h)
{
    struct infla_ctx *x = (struct infla_ctx *)ctx;
    uint32_t es = (uint32_t)sizeof z->e;
    *u = 0; *h = 0;
    if (es + n > x->cap || es + cap > x->cap) return AINF_E_ESTADO;
    memcpy(x->buf, &z->e, es); memcpy(x->buf + es, in, n);
    struct sbx_call *c = (struct sbx_call *)kmalloc(sizeof *c);
    if (!c) return AINF_E_ESTADO;
    sbx_prepare(c, SBX_ARC_INFLA, x->buf, es + n, 0);
    c->in.arg[0] = (int32_t)cap; c->in.arg[1] = fin ? 1 : 0;
    int ret = AINF_E_ESTADO;
    if (sbx_svc_call(SBX_SVC_ZLIB, c, 30000u) == 0 && c->out.status == 0) {
        int32_t q = c->out.val[0]; uint32_t uu = (uint32_t)c->out.val[1], hh = (uint32_t)c->out.val[2];
        if (q >= AINF_E_ESTADO && q <= AINF_FIN && uu <= n && hh <= cap && c->out.data_len == (uint64_t)es + hh &&
            sbx_copy_data(c, x->buf, es + hh) == 0) {
            memcpy(&z->e, x->buf, es); memcpy(out, x->buf + es, hh);
            *u = uu; *h = hh; ret = q;
        }
    }
    sbx_release(c); kfree(c);
    return ret;
}
#else
static int infla_fn(void *ctx, struct ainf *z, const uint8_t *in, uint32_t n, int fin, uint8_t *out, uint32_t cap, uint32_t *u, uint32_t *h)
{
    (void)ctx;
    return ainf_paso(z, in, n, fin, out, cap, u, h);
}
#endif

/* SOMA_461_FORMATOS: LZMA, LZMA2, bzip2 y zstd: el estado y la historia van al servicio aislado con cada trozo */
struct vdec_ctx { uint8_t *buf; uint32_t cap; void *trabajo; };
#if defined(ARC_AISLADO)
static int vdec_fn(void *ctx, struct arc_vest *v, uint8_t *buf, uint32_t hist, uint32_t cap, const uint8_t *in, uint32_t n, int fin,
                   uint32_t *u, uint32_t *h)
{
    struct vdec_ctx *x = (struct vdec_ctx *)ctx;
    uint32_t es = arc_vdec_tam(v);                                  /* SOMA_462_RAR: con el monton de PPMd, si lo hay */
    *u = 0; *h = 0;
    if (v->extra > AV_EXTRA_MAX) return AV_E_ESTADO;
    uint64_t need_in = (uint64_t)es + hist + n, need_out = (uint64_t)es + (cap - hist);
    uint64_t need = need_in > need_out ? need_in : need_out;
    if (hist > cap || need_in > SBX_IN_MAX) return AV_E_ESTADO;
    if (need > x->cap) {
        if (x->buf) kfree(x->buf);
        x->cap = (uint32_t)need + 65536u;
        x->buf = (uint8_t *)kmalloc(x->cap);
        if (!x->buf) { x->cap = 0; return AV_E_ESTADO; }
    }
    memcpy(x->buf, v, es); memcpy(x->buf + es, buf, hist); memcpy(x->buf + es + hist, in, n);
    struct sbx_call *c = (struct sbx_call *)kmalloc(sizeof *c);
    if (!c) return AV_E_ESTADO;
    sbx_prepare(c, SBX_ARC_VDEC, x->buf, (uint32_t)need_in, 0);
    c->in.arg[0] = (int32_t)hist; c->in.arg[1] = (int32_t)n; c->in.arg[2] = (int32_t)cap; c->in.arg[3] = fin ? 1 : 0;
    int ret = AV_E_ESTADO;
    if (sbx_svc_call(SBX_SVC_ZLIB, c, 60000u) == 0 && c->out.status == 0) {
        int32_t q = c->out.val[0]; uint32_t uu = (uint32_t)c->out.val[1], hh = (uint32_t)c->out.val[2];
        if (q >= AV_E_CRC && q <= AV_FIN && uu <= n && hh <= cap - hist && c->out.data_len == (uint64_t)es + hh &&
            sbx_copy_data(c, x->buf, es + hh) == 0 &&
            ((const struct arc_vest *)(const void *)x->buf)->extra == v->extra && ((const struct arc_vest *)(const void *)x->buf)->tipo == v->tipo) {
            memcpy(v, x->buf, es); memcpy(buf + hist, x->buf + es, hh);
            *u = uu; *h = hh; ret = q;
        }
    }
    sbx_release(c); kfree(c);
    return ret;
}
#else
static int vdec_fn(void *ctx, struct arc_vest *v, uint8_t *buf, uint32_t hist, uint32_t cap, const uint8_t *in, uint32_t n, int fin,
                   uint32_t *u, uint32_t *h)
{
    struct vdec_ctx *x = (struct vdec_ctx *)ctx;
    if (!x->trabajo) { x->trabajo = kmalloc(AV_TRABAJO); if (!x->trabajo) { *u = 0; *h = 0; return AV_E_ESTADO; } }
    return arc_vdec(v, buf, hist, cap, in, n, fin, u, h, x->trabajo, AV_TRABAJO);
}
#endif

/* ================================================================ una operacion */
struct op { struct lector lec; struct arc_io io; struct infla_ctx ix; struct vdec_ctx vx; struct arc_prog *p; uint64_t base; };
static int prog_fn(void *ctx, uint64_t n)
{
    struct op *o = (struct op *)ctx;
    if (!o->p) return 0;
    o->p->hecho += n;
    return o->p->cancelar;
}
static int op_abre(struct op *o, const char *ruta, struct arc_prog *p)
{
    memset(o, 0, sizeof *o);
    o->p = p;
    int r = lector_abre(&o->lec, ruta);
    if (r) return r;
    o->ix.cap = INFLA_CAP;
#if defined(ARC_AISLADO)
    o->ix.buf = (uint8_t *)kmalloc(o->ix.cap);
    if (!o->ix.buf) { lector_cierra(&o->lec); return ARC_E_MEMORIA; }
#endif
    o->io.lee = lector_lee; o->io.lctx = &o->lec; o->io.tam = o->lec.tam;
    o->io.infla = infla_fn; o->io.ictx = &o->ix;
    o->io.prog = prog_fn; o->io.pctx = o;
    o->io.vdec = vdec_fn; o->io.vctx = &o->vx; o->io.ventana_max = ARC_VENTANA_MAX;
    return ARC_OK;
}
static void op_cierra(struct op *o)
{
    lector_cierra(&o->lec);
    if (o->ix.buf) kfree(o->ix.buf);
    if (o->vx.buf) kfree(o->vx.buf);
    if (o->vx.trabajo) kfree(o->vx.trabajo);
    o->ix.buf = 0; o->vx.buf = 0; o->vx.trabajo = 0;
}
/* SOMA_461_FORMATOS: los que son un flujo comprimido (con un archivo o un TAR dentro) */
static int base_de(int fm)
{
    switch (fm) {
    case ARC_TGZ: return ARC_GZ;
    case ARC_TXZ: return ARC_XZ;
    case ARC_TBZ2: return ARC_BZ2;
    case ARC_TZST: return ARC_ZST;
    default: return fm;
    }
}
static int es_flujo(int fm) { fm = base_de(fm); return fm == ARC_GZ || fm == ARC_XZ || fm == ARC_BZ2 || fm == ARC_ZST || fm == ARC_LZMA; }
static int con_tar(int fm) { return fm == ARC_TGZ ? 1 : fm == ARC_TXZ || fm == ARC_TBZ2 || fm == ARC_TZST; }
static int tar_de(int fm) { return fm == ARC_GZ ? ARC_TGZ : fm == ARC_XZ ? ARC_TXZ : fm == ARC_BZ2 ? ARC_TBZ2 : fm == ARC_ZST ? ARC_TZST : fm; }

/* ================================================================ abrir */
static int formato_de(struct op *o, const char *ruta)
{
    uint8_t c[512]; memset(c, 0, sizeof c);
    uint32_t n = o->io.tam < 512 ? (uint32_t)o->io.tam : 512;
    int k = n ? lector_lee(&o->lec, 0, c, n) : 0;
    int fm = arc_formato(c, k > 0 ? (uint32_t)k : 0, ruta);
    if (es_flujo(fm) && base_de(fm) != ARC_LZMA) {          /* un TAR dentro? se mira el principio de lo descomprimido */
        int err = 0;
        struct arc_et *e = arc_et_formato(&o->io, base_de(fm), &err, 0, 0);
        if (e) {
            uint8_t *b = (uint8_t *)kmalloc(512);
            int m = b ? arc_et_lee_todo(e, b, 512) : -1;
            fm = (m == 512 && arc_es_tar(b, 512)) ? tar_de(base_de(fm)) : base_de(fm);
            if (b) kfree(b);
            arc_et_cierra(e);
        }
        if (o->p) o->p->hecho = 0;
    }
    if (fm == ARC_DESCONOCIDO && k >= 4 && ((c[0] == 'M' && c[1] == 'Z') || (c[0] == 0x7F && c[1] == 'E' && c[2] == 'L' && c[3] == 'F') || arc_formato_de_nombre(ruta) == ARC_RAR)) {   /* SOMA_462_RAR: un autoextraible de RAR (un .exe, un programa de Linux o renombrado .rar) */
        uint8_t *b = (uint8_t *)kmalloc(65536 + 8);
        for (uint64_t base = 0; b && base < o->io.tam && base < (4u << 20) && fm == ARC_DESCONOCIDO; base += 65536) {
            uint32_t m = o->io.tam - base < 65536 + 8 ? (uint32_t)(o->io.tam - base) : 65536 + 8;
            if (lector_lee(&o->lec, base, b, m) != (int)m) break;
            for (uint32_t i = 0; i + 7 <= m && i < 65536; i++)
                if (b[i] == 'R' && b[i + 1] == 'a' && b[i + 2] == 'r' && b[i + 3] == '!' && b[i + 4] == 0x1A && b[i + 5] == 0x07 && b[i + 6] <= 1) { fm = ARC_RAR; break; }
        }
        if (b) kfree(b);
    }
    return fm;
}
int arc_abre(const char *ruta, struct arc_abierto *a, struct arc_prog *p, char *err, uint32_t cap) { return arc_abre_clave(ruta, a, 0, p, err, cap); }
static const char *const ext_flujo[] = { ".gz", ".xz", ".bz2", ".zst", ".lzma", ".tlz", 0 };
int arc_abre_clave(const char *ruta, struct arc_abierto *a, const char *clave, struct arc_prog *p, char *err, uint32_t cap)
{
    memset(a, 0, sizeof *a);
    if (err && cap) err[0] = 0;
    cpy(a->ruta, ruta, sizeof a->ruta);
    struct op *o = (struct op *)kmalloc(sizeof *o);
    if (!o) { error(err, cap, "Sin memoria", 0); return ARC_E_MEMORIA; }
    int r = op_abre(o, ruta, p);
    if (r) { kfree(o); error(err, cap, "No se pudo leer ", ruta); return r; }
    a->tam = o->io.tam;
    if (p) { p->hecho = 0; p->total = a->tam; }
    int fm = formato_de(o, ruta);
    a->formato = fm;
    arc_lista_ini(&a->l, fm);
    if (fm == ARC_ZIP) r = arc_zip_lista(&a->l, lector_lee, &o->lec, o->io.tam);
    else if (fm == ARC_TAR) { struct arc_ff ff; struct arc_flujo f; arc_ff_ini(&ff, &f, &o->io); r = arc_tar_lista(&a->l, &f); }
    else if (con_tar(fm)) {
        char av[96]; int e2 = 0;
        struct arc_et *e = arc_et_formato(&o->io, base_de(fm), &e2, av, sizeof av);
        if (!e) r = e2;
        else { struct arc_flujo f; arc_et_flujo(e, &f); r = arc_tar_lista(&a->l, &f); if (r && e->aviso[0]) cpy(av, e->aviso, sizeof av); arc_et_cierra(e); }
        if (r && av[0] && err) { error(err, cap, base(ruta), ": "); uint32_t q = sl(err); put(err, cap, &q, av); }
    } else if (es_flujo(fm)) {
        /* un solo archivo: su nombre (el de dentro del gzip, o el del archivo sin la extension) y su tamano si se sabe */
        char nm[256]; uint64_t tam = 0; int tam_ok = 0; uint32_t mt = 0;
        r = arc_flujo_info(&o->io, fm, &tam, &tam_ok, nm, sizeof nm, &mt);
        if (!r) {
            char sg[256];
            if (nm[0]) { if (!arc_ruta_segura(nm, sg, sizeof sg)) sg[0] = 0; } else sg[0] = 0;
            if (!sg[0]) {
                cpy(sg, base(ruta), sizeof sg); uint32_t k = sl(sg), hecho = 0;
                for (int x = 0; ext_flujo[x]; x++) if (termina(sg, ext_flujo[x]) && k > sl(ext_flujo[x])) { sg[k - sl(ext_flujo[x])] = 0; if (ext_flujo[x][1] == 't') { k = sl(sg); put(sg, sizeof sg, &k, ".tar"); } hecho = 1; break; }
                if (!hecho) { k = sl(sg); put(sg, sizeof sg, &k, ".descomprimido"); }
            }
            struct arc_ent e; memset(&e, 0, sizeof e);
            e.tam = tam; e.comp = o->io.tam; e.fecha = mt ? arc_dos_de_unix(mt) : 0;
            if (!tam_ok) e.extra |= ARC_X_TAM_NO;
            r = arc_lista_pon(&a->l, &e, sg, sl(sg));
        }
    } else if (fm == ARC_7Z) {
        struct arc_7z *z = 0; char av[96];
        r = arc_7z_abre(&o->io, clave, &a->l, &z, av, sizeof av);
        if (z) arc_7z_cierra(z);
        if (r == ARC_E_CLAVE) error(err, cap, clave && *clave ? "La contrase\303\261a no es correcta" : "Este 7z tiene cifrados hasta los nombres: hace falta la contrase\303\261a", 0);
        else if (r && av[0] && err) { error(err, cap, base(ruta), ": "); uint32_t q = sl(err); put(err, cap, &q, av); }
    } else if (fm == ARC_RAR) {                                       /* SOMA_462_RAR */
        struct arc_rar *z = 0; char av[96];
        r = arc_rar_abre(&o->io, clave, &a->l, &z, av, sizeof av);
        if (z) arc_rar_cierra(z);
        if (r == ARC_E_CLAVE) error(err, cap, clave && *clave ? "La contrase\303\261a no es correcta" : "Este RAR tiene cifrados hasta los nombres: hace falta la contrase\303\261a", 0);
        else if (r && av[0] && err) { error(err, cap, base(ruta), ": "); uint32_t q = sl(err); put(err, cap, &q, av); }
    } else r = ARC_E_FORMATO;
    op_cierra(o); kfree(o);
    if (r) {
        if (r == ARC_E_FORMATO && fm == ARC_DESCONOCIDO) error(err, cap, "No es un archivo comprimido que se sepa abrir: ", base(ruta));
        else if (r == ARC_E_CANCELA) error(err, cap, "Cancelado", 0);
        else if (!err || !err[0]) { error(err, cap, base(ruta), ": "); uint32_t q = sl(err); put(err, cap, &q, arc_error(r)); }
        arc_lista_libera(&a->l);
    }
    return r;
}
void arc_cierra(struct arc_abierto *a) { arc_lista_libera(&a->l); }

/* ================================================================ extraer */
static int destino_de(const char *dest, const char *nombre, const char *quita, char *out, uint32_t cap)
{
    char seg[ARC_RUTA];
    const char *n = nombre;
    for (;;) { if (n[0] == '.' && n[1] == '/') n += 2; else if (n[0] == '/') n++; else break; }   /* "./a" y "/a" como "a" (como los ve la app) */
    if (quita && *quita && empieza(n, quita)) n += sl(quita);
    if (!arc_ruta_segura(n, seg, sizeof seg)) return 0;
    uint32_t p = 0; out[0] = 0;
    put(out, cap, &p, dest);
    if (p && out[p - 1] != '/') put(out, cap, &p, "/");
    put(out, cap, &p, seg);
    return p + 1 < cap;
}
static int padre_p(const char *ruta)
{
    char t[ARC_RUTA]; cpy(t, ruta, sizeof t);
    uint32_t n = sl(t);
    while (n && t[n - 1] != '/') n--;
    if (n <= 1) return 0;
    t[n - 1] = 0;
    return mkdir_p(t);
}
struct saca { struct op *o; const struct arc_abierto *a; const char *dest; const char *quita; const char *clave; int modo; int prueba;
              struct arc_prog *p; char *err; uint32_t cap; char ruta[ARC_RUTA]; char ult_carpeta[ARC_RUTA]; };

static void anota(struct saca *s, const char *nombre, int r)
{
    if (!s->p || s->p->aviso[0]) return;
    uint32_t q = 0; put(s->p->aviso, sizeof s->p->aviso, &q, nombre); put(s->p->aviso, sizeof s->p->aviso, &q, ": "); put(s->p->aviso, sizeof s->p->aviso, &q, arc_error(r));
}
/* prepara el archivo de salida: 1 = escribir en s->ruta, 0 = saltar, <0 error */
static int prepara(struct saca *s, const char *nombre, int tipo)
{
    if (s->prueba) return tipo == ARC_T_ARCHIVO ? 1 : 0;
    if (!destino_de(s->dest, nombre, s->quita, s->ruta, sizeof s->ruta)) { if (s->p) s->p->saltados++; return 0; }
    if (tipo == ARC_T_CARPETA) { if (mkdir_p(s->ruta) && s->p) s->p->mal++; return 0; }
    if (tipo != ARC_T_ARCHIVO) { if (s->p) s->p->saltados++; return 0; }
    char padre[ARC_RUTA]; cpy(padre, s->ruta, sizeof padre);
    uint32_t n = sl(padre); while (n && padre[n - 1] != '/') n--;
    if (n) padre[n - 1] = 0;
    if (!s->ult_carpeta[0] || sl(padre) != sl(s->ult_carpeta) || !empieza(padre, s->ult_carpeta)) {
        if (padre_p(s->ruta)) return ARC_E_ESCRIBIR;
        cpy(s->ult_carpeta, padre, sizeof s->ult_carpeta);
    }
    int dir = 0;
    if (arc_existe(s->ruta, &dir)) {
        if (s->modo == ARC_X_SALTA) { if (s->p) s->p->saltados++; return 0; }
        if (s->modo == ARC_X_RENOMBRA || dir) { char t[ARC_RUTA]; arc_libre(s->ruta, t, sizeof t); cpy(s->ruta, t, sizeof s->ruta); }
    }
    if (s->p) cpy(s->p->actual, base(s->ruta), sizeof s->p->actual);
    return 1;
}
static int termina_uno(struct saca *s, struct escritor *w, int r, const char *nombre, uint32_t fecha)
{
    if (!s->prueba) {
        int e = esc_cierra(w);
        if (!r && e) r = e;
        if (r) unid_borrar(s->ruta, 0);
        else if (fecha) unid_fecha(s->ruta, fecha, 0, 0);
    }
    if (r) { if (s->p) s->p->mal++; anota(s, nombre, r); }
    else if (s->p) s->p->ok++;
    return r;
}
static int abre_salida(struct saca *s, struct escritor *w)
{
    if (s->prueba) { memset(w, 0, sizeof *w); return 0; }
    return esc_abre(w, s->ruta);
}
static int grave(int r) { return r == ARC_E_CLAVE || r == ARC_E_CANCELA || r == ARC_E_ESCRIBIR || r == ARC_E_MEMORIA || r == ARC_E_LEER; }

static int saca_zip(struct saca *s, const uint8_t *sel)
{
    const struct arc_lista *l = &s->a->l;
    /* la contrasena se comprueba antes de escribir nada */
    for (uint32_t i = 0; i < l->n; i++) {
        if (sel && !sel[i]) continue;
        const struct arc_ent *e = &l->e[i];
        if (!e->cifrado || e->tipo != ARC_T_ARCHIVO) continue;
        if (!s->clave || !*s->clave) { error(s->err, s->cap, "Hace falta la contrase\303\261a", 0); return ARC_E_CLAVE; }
        int r = arc_zip_prueba_clave(&s->o->io, e, s->clave);
        if (r == ARC_E_CLAVE) { error(s->err, s->cap, "La contrase\303\261a no es correcta", 0); return r; }
        break;
    }
    uint64_t total = 0;
    for (uint32_t i = 0; i < l->n; i++) if (!sel || sel[i]) total += l->e[i].comp;
    if (s->p) { s->p->total = total; s->p->hecho = 0; }
    for (uint32_t i = 0; i < l->n; i++) {
        if (sel && !sel[i]) continue;
        if (s->p && s->p->cancelar) return ARC_E_CANCELA;
        const struct arc_ent *e = &l->e[i];
        const char *nombre = arc_nombre(l, i);
        int k = prepara(s, nombre, e->tipo);
        if (k < 0) { anota(s, nombre, k); return k; }
        if (!k) continue;
        struct escritor w;
        int r = abre_salida(s, &w);
        if (!r) r = arc_zip_saca(&s->o->io, e, s->clave, s->prueba ? nulo_sale : esc_sale, &w);
        r = termina_uno(s, &w, r, nombre, e->fecha);
        if (r && grave(r)) return r;
    }
    return ARC_OK;
}
static int saca_tar(struct saca *s, const uint8_t *sel, struct arc_flujo *f)
{
    const struct arc_lista *l = &s->a->l;
    uint32_t quedan = 0;
    for (uint32_t i = 0; i < l->n; i++) if (!sel || sel[i]) quedan++;
    char *nombre = (char *)kmalloc(ARC_MAX_NOMBRE + 1);
    if (!nombre) return ARC_E_MEMORIA;
    int r = 0; uint32_t i = 0;
    struct arc_ent e;
    while (quedan && (r = arc_tar_siguiente(f, &e, nombre, ARC_MAX_NOMBRE + 1)) == 1) {
        int quiero = i < l->n && (!sel || sel[i]);
        const char *nm = i < l->n ? arc_nombre(l, i) : nombre;         /* el nombre ya convertido a UTF-8 del listado */
        i++;
        int k = 0;
        if (quiero) { quedan--; k = prepara(s, nm, e.tipo); if (k < 0) { anota(s, nm, k); r = k; break; } }
        if (k > 0) {
            struct escritor w;
            r = abre_salida(s, &w);
            if (!r) r = arc_flujo_copia(f, e.tam, s->prueba ? nulo_sale : esc_sale, &w, &s->o->io);
            r = termina_uno(s, &w, r, nm, e.fecha);
            if (r && (grave(r) || r == ARC_E_CORTADO || r == ARC_E_FORMATO || r == ARC_E_CRC)) break;
        } else { r = arc_flujo_salta(f, e.tam); if (r) break; }
        r = arc_flujo_salta(f, arc_tar_relleno(e.tam));
        if (r) break;
        if (s->p && s->p->cancelar) { r = ARC_E_CANCELA; break; }
    }
    if (!quedan && r == 1) r = 0;
    kfree(nombre);
    if (r < 0 && s->p && !s->p->aviso[0]) anota(s, base(s->a->ruta), r);
    return r < 0 ? r : ARC_OK;
}
static int saca_uno(struct saca *s, struct arc_flujo *f)
{
    if (s->a->l.n != 1) return ARC_E_FORMATO;
    const char *nm = arc_nombre(&s->a->l, 0);
    int k = prepara(s, nm, ARC_T_ARCHIVO);
    if (k <= 0) return k;
    struct escritor w;
    int r = abre_salida(s, &w);
    uint8_t *b = r ? 0 : (uint8_t *)kmalloc(65536);
    if (!r && !b) r = ARC_E_MEMORIA;
    while (!r) {
        int m = f->lee(f->ctx, b, 65536);
        if (m < 0) { r = m; break; }
        if (!m) break;
        if (!s->prueba) r = esc_sale(&w, b, (uint32_t)m);
    }
    if (b) kfree(b);
    return termina_uno(s, &w, r, nm, s->a->l.e[0].fecha);
}

/* SOMA_461_FORMATOS: 7z. Las carpetas y los archivos vacios salen de la lista; lo demas, carpeta a carpeta (arc_7z_saca) */
struct s7 { struct saca *s; struct escritor w; int abierto; };
static int s7_quiere(void *ctx, uint32_t i, arc_sale_fn *sale, void **sctx)
{
    struct s7 *x = (struct s7 *)ctx;
    struct saca *s = x->s;
    if (s->p && s->p->cancelar) return ARC_E_CANCELA;
    int k = prepara(s, arc_nombre(&s->a->l, i), s->a->l.e[i].tipo);
    if (k <= 0) return k;
    int r = abre_salida(s, &x->w);
    if (r) { anota(s, arc_nombre(&s->a->l, i), r); return r; }
    x->abierto = 1;
    *sale = s->prueba ? nulo_sale : esc_sale; *sctx = &x->w;
    return 1;
}
static int s7_hecha(void *ctx, uint32_t i, int r)
{
    struct s7 *x = (struct s7 *)ctx;
    struct saca *s = x->s;
    if (!x->abierto) { if (s->p) s->p->mal++; anota(s, arc_nombre(&s->a->l, i), r); return 0; }
    x->abierto = 0;
    termina_uno(s, &x->w, r, arc_nombre(&s->a->l, i), s->a->l.e[i].fecha);
    return 0;
}
static int saca_7z(struct saca *s, const uint8_t *sel)
{
    const struct arc_lista *l = &s->a->l;
    for (uint32_t i = 0; i < l->n; i++) {
        if (sel && !sel[i]) continue;
        if (l->e[i].cifrado && (!s->clave || !*s->clave)) { error(s->err, s->cap, "Hace falta la contrase\303\261a", 0); return ARC_E_CLAVE; }
    }
    /* carpetas y archivos vacios */
    for (uint32_t i = 0; i < l->n; i++) {
        if ((sel && !sel[i]) || l->e[i].off != ~0ull) continue;
        int k = prepara(s, arc_nombre(l, i), l->e[i].tipo);
        if (k < 0) return k;
        if (k > 0) { struct escritor w; int r = abre_salida(s, &w); termina_uno(s, &w, r, arc_nombre(l, i), l->e[i].fecha); }
    }
    struct arc_7z *z = 0; char av[96];
    struct arc_lista l2; arc_lista_ini(&l2, ARC_7Z);
    int r = arc_7z_abre(&s->o->io, s->clave, &l2, &z, av, sizeof av);
    if (!r && l2.n != l->n) r = ARC_E_FORMATO;
    arc_lista_libera(&l2);
    if (r) { if (r == ARC_E_CLAVE) error(s->err, s->cap, "La contrase\303\261a no es correcta", 0); return r; }
    struct s7 x; memset(&x, 0, sizeof x); x.s = s;
    if (s->p) { s->p->total = s->a->tam; s->p->hecho = 0; }
    r = arc_7z_saca(z, &s->o->io, l, s->clave, sel, s7_quiere, s7_hecha, &x, av, sizeof av);
    if (x.abierto) termina_uno(s, &x.w, r ? r : ARC_E_CANCELA, "", 0);
    arc_7z_cierra(z);
    if (r == ARC_E_CLAVE) error(s->err, s->cap, s->clave && *s->clave ? "La contrase\303\261a no es correcta" : "Hace falta la contrase\303\261a", 0);
    else if (r && av[0]) error(s->err, s->cap, av, 0);
    return r;
}

/* SOMA_462_RAR: RAR, como 7z (s7_quiere y s7_hecha valen igual) */
static int saca_rar(struct saca *s, const uint8_t *sel)
{
    const struct arc_lista *l = &s->a->l;
    for (uint32_t i = 0; i < l->n; i++) {
        if (sel && !sel[i]) continue;
        if (l->e[i].cifrado && (!s->clave || !*s->clave)) { error(s->err, s->cap, "Hace falta la contrase\303\261a", 0); return ARC_E_CLAVE; }
    }
    for (uint32_t i = 0; i < l->n; i++) {
        if ((sel && !sel[i]) || l->e[i].off != ~0ull || l->e[i].tipo == ARC_T_ENLACE) continue;
        int k = prepara(s, arc_nombre(l, i), l->e[i].tipo);
        if (k < 0) return k;
        if (k > 0) { struct escritor w; int r = abre_salida(s, &w); termina_uno(s, &w, r, arc_nombre(l, i), l->e[i].fecha); }
    }
    struct arc_rar *z = 0; char av[96];
    struct arc_lista l2; arc_lista_ini(&l2, ARC_RAR);
    int r = arc_rar_abre(&s->o->io, s->clave, &l2, &z, av, sizeof av);
    if (!r && l2.n != l->n) r = ARC_E_FORMATO;
    arc_lista_libera(&l2);
    if (r) { if (z) arc_rar_cierra(z); if (r == ARC_E_CLAVE) error(s->err, s->cap, "La contrase\303\261a no es correcta", 0); return r; }
    struct s7 x; memset(&x, 0, sizeof x); x.s = s;
    if (s->p) { s->p->total = s->a->tam; s->p->hecho = 0; }
    r = arc_rar_saca(z, &s->o->io, l, s->clave, sel, s7_quiere, s7_hecha, &x, av, sizeof av);
    if (x.abierto) termina_uno(s, &x.w, r ? r : ARC_E_CANCELA, "", 0);
    arc_rar_cierra(z);
    if (!r && av[0] && s->p && s->p->mal) cpy(s->p->aviso, av, sizeof s->p->aviso);   /* el porque mas claro */
    if (r == ARC_E_CLAVE) error(s->err, s->cap, s->clave && *s->clave ? "La contrase\303\261a no es correcta" : "Hace falta la contrase\303\261a", 0);
    else if (r && av[0]) error(s->err, s->cap, av, 0);
    return r;
}

int arc_extrae(const struct arc_abierto *a, const uint8_t *sel, const char *quita, const char *dest, const char *clave, int modo,
               struct arc_prog *p, char *err, uint32_t cap)
{
    if (err && cap) err[0] = 0;
    int prueba = dest == 0;
    if (!prueba && !arc_puede_escribir(dest)) { error(err, cap, "Solo se puede extraer en Mi unidad (/usuario) o en un USB", 0); return ARC_E_ESCRIBIR; }
    int creada = !prueba && !arc_existe(dest, 0);
    if (!prueba && mkdir_p(dest)) { error(err, cap, "No se pudo crear la carpeta ", dest); return ARC_E_ESCRIBIR; }
    struct saca *s = (struct saca *)kmalloc(sizeof *s);
    struct op *o = (struct op *)kmalloc(sizeof *o);
    if (!s || !o) { if (s) kfree(s); if (o) kfree(o); error(err, cap, "Sin memoria", 0); return ARC_E_MEMORIA; }
    memset(s, 0, sizeof *s);
    int r = op_abre(o, a->ruta, p);
    if (r) { kfree(s); kfree(o); error(err, cap, "No se pudo leer ", a->ruta); return r; }
    if (o->io.tam != a->tam) { op_cierra(o); kfree(s); kfree(o); error(err, cap, "El archivo ha cambiado desde que se abri\303\263: vuelve a abrirlo", 0); return ARC_E_FORMATO; }
    s->o = o; s->a = a; s->dest = dest; s->quita = quita; s->clave = clave; s->modo = modo; s->prueba = prueba; s->p = p; s->err = err; s->cap = cap;
    if (p) { p->ok = p->mal = p->saltados = 0; p->aviso[0] = 0; p->hecho = 0; p->total = a->tam; }
    if (a->formato == ARC_ZIP) r = saca_zip(s, sel);
    else if (a->formato == ARC_TAR) { struct arc_ff ff; struct arc_flujo f; arc_ff_ini(&ff, &f, &o->io); r = saca_tar(s, sel, &f); }
    else if (es_flujo(a->formato)) {
        int e2 = 0; char av[96]; av[0] = 0;
        struct arc_et *e = arc_et_formato(&o->io, base_de(a->formato), &e2, av, sizeof av);
        if (!e) r = e2;
        else {
            struct arc_flujo f; arc_et_flujo(e, &f);
            r = con_tar(a->formato) ? saca_tar(s, sel, &f) : saca_uno(s, &f);
            if (e->aviso[0]) cpy(av, e->aviso, sizeof av);
            arc_et_cierra(e);
        }
        if (r && av[0] && err && !err[0]) { error(err, cap, base(a->ruta), ": "); uint32_t q = sl(err); put(err, cap, &q, av); }
    } else if (a->formato == ARC_7Z) r = saca_7z(s, sel);
    else if (a->formato == ARC_RAR) r = saca_rar(s, sel);              /* SOMA_462_RAR */
    else r = ARC_E_METODO;
    if (r && err && !err[0]) {
        if (r == ARC_E_CANCELA) error(err, cap, "Cancelado", 0);
        else if (p && p->aviso[0]) error(err, cap, p->aviso, 0);
        else error(err, cap, arc_error(r), 0);
    }
    op_cierra(o); kfree(o); kfree(s);
    if (r && creada && p && !p->ok) unid_borrar_rec(dest, 0);          /* no ha salido nada: la carpeta nueva sobra */
    if (!r && p && p->mal) { r = ARC_E_FORMATO; if (err && cap && !err[0] && p->aviso[0]) error(err, cap, p->aviso, 0); }   /* SOMA_462_RAR: el porque */
    if (!r && err && cap && p && p->aviso[0]) error(err, cap, p->aviso, 0);
    return r;
}

/* ================================================================ crear */
struct item { char *ruta, *nombre; uint64_t tam; uint32_t fecha; uint8_t carpeta; };
struct items { struct item *v; uint32_t n, cap; uint64_t total; int err; char *salida; };
static int items_pon(struct items *it, const char *ruta, const char *nombre, uint64_t tam, uint32_t fecha, int carpeta)
{
    if (it->n >= ARC_MAX_ENTRADAS) return it->err = ARC_E_LIMITE;
    if (sl(nombre) > ARC_MAX_NOMBRE - 2) return it->err = ARC_E_LIMITE;
    if (it->n == it->cap) {
        uint32_t nc = it->cap ? it->cap * 2 : 64;
        struct item *v = (struct item *)kmalloc(nc * sizeof *v);
        if (!v) return it->err = ARC_E_MEMORIA;
        if (it->v) { memcpy(v, it->v, it->n * sizeof *v); kfree(it->v); }
        it->v = v; it->cap = nc;
    }
    struct item *x = &it->v[it->n];
    uint32_t a = sl(ruta) + 1, b = sl(nombre) + 1;
    x->ruta = (char *)kmalloc(a + b);
    if (!x->ruta) return it->err = ARC_E_MEMORIA;
    memcpy(x->ruta, ruta, a); x->nombre = x->ruta + a; memcpy(x->nombre, nombre, b);
    x->tam = tam; x->fecha = fecha; x->carpeta = (uint8_t)(carpeta ? 1 : 0);
    it->n++; it->total += tam;
    return 0;
}
static void items_libera(struct items *it) { for (uint32_t i = 0; i < it->n; i++) kfree(it->v[i].ruta); if (it->v) kfree(it->v); it->v = 0; it->n = 0; }
static void recorre(struct items *it, const char *ruta, const char *nombre, int prof)
{
    if (it->err || prof > 40) { if (!it->err) it->err = ARC_E_LIMITE; return; }
    int total = 0;
    int k = unid_listar(ruta, 0, 0, &total);
    if (k < 0 || total <= 0) return;
    struct exfat_dirent *d = (struct exfat_dirent *)kmalloc((uint32_t)total * sizeof *d);
    if (!d) { it->err = ARC_E_MEMORIA; return; }
    k = unid_listar(ruta, d, total, &total);
    char *r2 = (char *)kmalloc(ARC_RUTA), *n2 = (char *)kmalloc(ARC_RUTA);
    for (int i = 0; r2 && n2 && i < k && !it->err; i++) {
        uint32_t p = 0; r2[0] = 0; put(r2, ARC_RUTA, &p, ruta); put(r2, ARC_RUTA, &p, "/"); put(r2, ARC_RUTA, &p, d[i].name);
        p = 0; n2[0] = 0; put(n2, ARC_RUTA, &p, nombre); put(n2, ARC_RUTA, &p, "/"); put(n2, ARC_RUTA, &p, d[i].name);
        if (it->salida && sl(r2) == sl(it->salida) && empieza(r2, it->salida)) continue;      /* el propio archivo que se crea */
        items_pon(it, r2, n2, d[i].is_dir ? 0 : d[i].size, d[i].mtime, d[i].is_dir);
        if (d[i].is_dir) recorre(it, r2, n2, prof + 1);
    }
    if (!r2 || !n2) it->err = ARC_E_MEMORIA;
    if (r2) kfree(r2);
    if (n2) kfree(n2);
    kfree(d);
}
struct fuente_ctx { struct lector lec; int abierto; };
static int fuente_lee(void *ctx, uint64_t off, void *b, uint32_t n)
{
    struct fuente_ctx *f = (struct fuente_ctx *)ctx;
    uint32_t h = 0;
    while (h < n) { int k = lector_lee(&f->lec, off + h, (uint8_t *)b + h, n - h); if (k <= 0) break; h += (uint32_t)k; }
    return (int)h;
}
static int crea_prog_fn(void *ctx, uint64_t n) { struct arc_prog *p = (struct arc_prog *)ctx; if (!p) return 0; p->hecho += n; return p->cancelar; }

int arc_crea(const char *salida, const char *const *fuentes, int nf, int nivel, const char *clave, struct arc_prog *p, char *err, uint32_t cap)
{
    if (err && cap) err[0] = 0;
    int fm = arc_formato_de_nombre(salida);
    if (fm != ARC_ZIP && fm != ARC_TAR && fm != ARC_TGZ && fm != ARC_GZ) { error(err, cap, "Formato de salida no v\303\241lido (usa .zip, .tar, .tar.gz, .tgz o .gz): ", base(salida)); return ARC_E_METODO; }
    if (clave && *clave && fm != ARC_ZIP) { error(err, cap, "La contrase\303\261a solo se puede poner en un ZIP", 0); return ARC_E_METODO; }
    if (!arc_puede_escribir(salida)) { error(err, cap, "Solo se puede crear en Mi unidad (/usuario) o en un USB", 0); return ARC_E_ESCRIBIR; }
    if (arc_existe(salida, 0)) { error(err, cap, "Ya existe ", salida); return ARC_E_ESCRIBIR; }
    if (nf <= 0) { error(err, cap, "No hay nada que comprimir", 0); return ARC_E_FORMATO; }
    if (nivel < 0 || nivel > 9) nivel = 6;
    struct items it; memset(&it, 0, sizeof it);
    it.salida = (char *)salida;
    for (int i = 0; i < nf && !it.err; i++) {
        int dir = 0;
        if (!arc_existe(fuentes[i], &dir)) { error(err, cap, "No existe ", fuentes[i]); items_libera(&it); return ARC_E_LEER; }
        char nom[256]; cpy(nom, base(fuentes[i]), sizeof nom);
        uint32_t k = sl(nom); while (k && nom[k - 1] == '/') nom[--k] = 0;
        if (dir) {
            if (unid_ruta(fuentes[i], 0) < 0) { error(err, cap, "Solo se pueden comprimir carpetas de Mi unidad o de un USB exFAT: ", fuentes[i]); items_libera(&it); return ARC_E_LEER; }
            items_pon(&it, fuentes[i], nom, 0, 0, 1);
            recorre(&it, fuentes[i], nom, 0);
        } else {
            struct lector l; uint64_t tam = 0; uint32_t fecha = 0;
            if (lector_abre(&l, fuentes[i]) == 0) { tam = l.tam; lector_cierra(&l); }
            else { error(err, cap, "No se pudo leer ", fuentes[i]); items_libera(&it); return ARC_E_LEER; }
            if (unid_ruta(fuentes[i], 0) >= 0) {
                char pad[ARC_RUTA]; cpy(pad, fuentes[i], sizeof pad); uint32_t n = sl(pad); while (n && pad[n - 1] != '/') n--;
                if (n > 1) { pad[n - 1] = 0;
                    int tot = 0; int m = unid_listar(pad, 0, 0, &tot);
                    if (m >= 0 && tot > 0) {
                        struct exfat_dirent *d = (struct exfat_dirent *)kmalloc((uint32_t)tot * sizeof *d);
                        if (d) { m = unid_listar(pad, d, tot, &tot); for (int j = 0; j < m; j++) if (sl(d[j].name) == sl(nom) && empieza(d[j].name, nom)) { fecha = d[j].mtime; break; } kfree(d); }
                    }
                }
            }
            items_pon(&it, fuentes[i], nom, tam, fecha, 0);
        }
    }
    if (it.err) { error(err, cap, it.err == ARC_E_LIMITE ? "Demasiados archivos o rutas demasiado largas" : "Sin memoria", 0); items_libera(&it); return it.err; }
    if (fm == ARC_GZ && (it.n != 1 || it.v[0].carpeta)) { error(err, cap, "Un .gz lleva un solo archivo: para carpetas o varios, usa .zip o .tar.gz", 0); items_libera(&it); return ARC_E_FORMATO; }
    if (p) { p->total = it.total; p->hecho = 0; p->ok = p->mal = p->saltados = 0; p->aviso[0] = 0; }
    struct escritor *w = (struct escritor *)kmalloc(sizeof *w);
    struct fuente_ctx *fc = (struct fuente_ctx *)kmalloc(sizeof *fc);
    if (!w || !fc) { if (w) kfree(w); if (fc) kfree(fc); items_libera(&it); error(err, cap, "Sin memoria", 0); return ARC_E_MEMORIA; }
    int r = esc_abre(w, salida);
    if (r) { kfree(w); kfree(fc); items_libera(&it); error(err, cap, "No se pudo crear ", salida); return r; }
    struct arc_zipw zw; struct arc_sw sw; memset(&sw, 0, sizeof sw);
    if (fm == ARC_ZIP) arc_zipw_ini(&zw, esc_pon, w);
    else {
        uint64_t ahora = (uint64_t)hora_utc_seg();
        r = arc_sw_ini(&sw, esc_pon, w, fm != ARC_TAR, nivel, fm == ARC_GZ ? it.v[0].nombre : 0, fm == ARC_GZ ? (uint32_t)arc_unix_de_dos(it.v[0].fecha) : (uint32_t)ahora);
    }
    for (uint32_t i = 0; !r && i < it.n; i++) {
        struct item *x = &it.v[i];
        if (p) { cpy(p->actual, x->nombre, sizeof p->actual); if (p->cancelar) { r = ARC_E_CANCELA; break; } }
        struct arc_fuente fu; int abierto = 0;
        if (!x->carpeta) {
            if (lector_abre(&fc->lec, x->ruta)) { r = ARC_E_LEER; if (p) { error(p->aviso, sizeof p->aviso, "No se pudo leer ", x->ruta); } break; }
            abierto = 1;
            fu.lee = fuente_lee; fu.ctx = fc; fu.tam = fc->lec.tam;
            if (fu.tam != x->tam && p) p->total = p->total - x->tam + fu.tam;
        }
        if (fm == ARC_ZIP) {
            uint8_t sal[16]; rng_bytes(sal, sizeof sal);
            int nv = (!x->carpeta && arc_ya_comprimido(x->nombre)) ? 0 : nivel;
            r = arc_zip_mete(&zw, x->nombre, x->carpeta, x->fecha ? x->fecha : arc_dos_de_unix(0), 0, x->carpeta ? 0 : &fu, nv,
                             clave && *clave ? clave : 0, sal, crea_prog_fn, p);
        } else if (fm == ARC_GZ) {
            uint8_t *b = (uint8_t *)kmalloc(ARC_TROZO);
            if (!b) r = ARC_E_MEMORIA;
            for (uint64_t off = 0; !r && off < fu.tam; ) {
                uint32_t k = fu.tam - off < ARC_TROZO ? (uint32_t)(fu.tam - off) : ARC_TROZO;
                if (fuente_lee(fc, off, b, k) != (int)k) { r = ARC_E_LEER; break; }
                r = arc_sw_escribe(&sw, b, k); off += k;
                if (!r && crea_prog_fn(p, k)) r = ARC_E_CANCELA;
            }
            if (b) kfree(b);
        } else r = arc_tar_mete(&sw, x->nombre, x->carpeta, arc_unix_de_dos(x->fecha), 0, x->carpeta ? 0 : &fu, crea_prog_fn, p);
        if (abierto) lector_cierra(&fc->lec);
        if (!r && p) p->ok++;
    }
    if (!r) {
        if (fm == ARC_ZIP) r = arc_zipw_fin(&zw, 0);
        else { if (fm != ARC_GZ) r = arc_tar_cierra(&sw); if (!r) r = arc_sw_fin(&sw); }
    }
    if (fm == ARC_ZIP) arc_zipw_libera(&zw); else arc_sw_libera(&sw);
    int e = esc_cierra(w);
    if (!r && e) r = e;
    if (r) {
        unid_borrar(salida, 0);
        if (err && !err[0]) {
            if (r == ARC_E_CANCELA) error(err, cap, "Cancelado", 0);
            else if (p && p->aviso[0]) error(err, cap, p->aviso, 0);
            else if (r == ARC_E_ESCRIBIR) error(err, cap, "No se pudo escribir (\302\277no hay sitio?) en ", salida);
            else error(err, cap, arc_error(r), 0);
        }
    }
    kfree(w); kfree(fc);
    items_libera(&it);
    return r;
}

/* ================================================================ ordenes */
#define MAXARG 64
static int trocea(const char *s, char *buf, uint32_t cap, char **argv)
{
    int n = 0; uint32_t o = 0;
    while (*s && n < MAXARG) {
        while (*s == ' ' || *s == '\t') s++;
        if (!*s) break;
        argv[n++] = buf + o;
        char q = 0;
        if (*s == '"' || *s == '\'') q = *s++;
        while (*s && (q ? *s != q : (*s != ' ' && *s != '\t'))) { if (o + 1 < cap) buf[o++] = *s; s++; }
        if (q && *s == q) s++;
        if (o < cap) buf[o++] = 0;
    }
    return n;
}
static void ruta_entera(const char *r, char *out, uint32_t cap)
{
    uint32_t p = 0; out[0] = 0;
    if (r[0] == '/') { put(out, cap, &p, r); }
    else if (r[0] == '~' && (r[1] == '/' || !r[1])) { put(out, cap, &p, "/usuario"); put(out, cap, &p, r + 1); }
    else { put(out, cap, &p, "/usuario/"); put(out, cap, &p, r); }
    while (p > 1 && out[p - 1] == '/') out[--p] = 0;
}
static void resumen(char *out, uint32_t cap, uint32_t *p, const struct arc_prog *pr)
{
    put(out, cap, p, " ("); putn(out, cap, p, pr->ok); put(out, cap, p, pr->ok == 1 ? " elemento" : " elementos");
    if (pr->mal) { put(out, cap, p, ", "); putn(out, cap, p, pr->mal); put(out, cap, p, " con error"); }
    if (pr->saltados) { put(out, cap, p, ", "); putn(out, cap, p, pr->saltados); put(out, cap, p, " saltados"); }
    put(out, cap, p, ")\n");
}

int arc_cmd_comprimir(const char *args, char *out, uint32_t cap)
{
    uint32_t p = 0; out[0] = 0;
    char *buf = (char *)kmalloc(4096), *argv[MAXARG];
    char **rutas = (char **)kmalloc(MAXARG * sizeof(char *));
    struct arc_prog *pr = (struct arc_prog *)kmalloc(sizeof *pr);
    char *err = (char *)kmalloc(400);
    if (!buf || !rutas || !pr || !err) { put(out, cap, &p, "comprimir: sin memoria\n"); goto fin; }
    memset(pr, 0, sizeof *pr); memset(rutas, 0, MAXARG * sizeof(char *));
    int argc = trocea(args ? args : "", buf, 4096, argv), nivel = 6, nr = 0;
    const char *clave = 0;
    for (int i = 0; i < argc; i++) {
        if ((argv[i][0] == '-' && argv[i][1] == 'n' && !argv[i][2]) && i + 1 < argc) { nivel = argv[++i][0] - '0'; continue; }
        if ((argv[i][0] == '-' && argv[i][1] == 'c' && !argv[i][2]) && i + 1 < argc) { clave = argv[++i]; continue; }
        if (argv[i][0] == '-' && argv[i][1] >= '0' && argv[i][1] <= '9' && !argv[i][2]) { nivel = argv[i][1] - '0'; continue; }
        rutas[nr] = (char *)kmalloc(ARC_RUTA);
        if (!rutas[nr]) break;
        ruta_entera(argv[i], rutas[nr], ARC_RUTA); nr++;
    }
    if (nr < 2) {
        put(out, cap, &p, "Uso: comprimir <destino.zip|.tar|.tar.gz|.tgz|.gz> <archivo o carpeta>... [-n 0-9] [-c contrase\303\261a]\n"
                         "  Las rutas sin / son de Mi unidad: comprimir fotos.zip Imagenes/viaje\n"
                         "  -n nivel (0 = solo guardar, 9 = lo m\303\241s peque\303\261o; 6 por defecto); -c contrase\303\261a (ZIP con AES-256)\n");
        goto fin;
    }
    int r = arc_crea(rutas[0], (const char *const *)(rutas + 1), nr - 1, nivel, clave, pr, err, 400);
    if (r) { put(out, cap, &p, "comprimir: "); put(out, cap, &p, err); put(out, cap, &p, "\n"); }
    else {
        char a[32], b[32]; uint64_t t = 0;
        struct lector l; if (lector_abre(&l, rutas[0]) == 0) { t = l.tam; lector_cierra(&l); }
        arc_tam_txt(pr->total, a, sizeof a); arc_tam_txt(t, b, sizeof b);
        put(out, cap, &p, "Hecho: "); put(out, cap, &p, rutas[0]); put(out, cap, &p, ": "); put(out, cap, &p, a); put(out, cap, &p, " -> "); put(out, cap, &p, b);
        resumen(out, cap, &p, pr);
    }
fin:
    if (rutas) { for (int i = 0; i < MAXARG; i++) if (rutas[i]) kfree(rutas[i]); kfree(rutas); }
    if (buf) kfree(buf);
    if (pr) kfree(pr);
    if (err) kfree(err);
    return 1;
}

int arc_cmd_extraer(const char *args, char *out, uint32_t cap)
{
    uint32_t p = 0; out[0] = 0;
    char *buf = (char *)kmalloc(4096), *argv[MAXARG];
    struct arc_abierto *a = (struct arc_abierto *)kmalloc(sizeof *a);
    struct arc_prog *pr = (struct arc_prog *)kmalloc(sizeof *pr);
    char *err = (char *)kmalloc(400), *ruta = (char *)kmalloc(ARC_RUTA), *dest = (char *)kmalloc(ARC_RUTA);
    if (!buf || !a || !pr || !err || !ruta || !dest) { put(out, cap, &p, "extraer: sin memoria\n"); goto fin; }
    memset(pr, 0, sizeof *pr); memset(a, 0, sizeof *a);
    int argc = trocea(args ? args : "", buf, 4096, argv), modo = ARC_X_RENOMBRA, prueba = 0;
    const char *clave = 0, *pos[2] = { 0, 0 }; int np = 0;
    for (int i = 0; i < argc; i++) {
        if (argv[i][0] == '-' && argv[i][1] == 'c' && !argv[i][2] && i + 1 < argc) { clave = argv[++i]; continue; }
        if (argv[i][0] == '-' && argv[i][1] == 's' && !argv[i][2]) { modo = ARC_X_SOBRESCRIBE; continue; }
        if (argv[i][0] == '-' && argv[i][1] == 'p' && !argv[i][2]) { prueba = 1; continue; }
        if (np < 2) pos[np++] = argv[i];
    }
    if (!np) {
        put(out, cap, &p, "Uso: extraer <archivo.zip|.7z|.tar|.tar.gz|.tar.xz|.gz|.xz|.bz2|.zst...> [carpeta] [-c contrase\303\261a] [-s] [-p]\n"
                         "  Sin carpeta: una nueva junto al archivo, con su nombre (un .gz, al lado). -s sobrescribe lo que ya exista (si no, se renombra)\n"
                         "  -p solo prueba que todo se puede descomprimir bien (no escribe nada)\n");
        goto fin;
    }
    ruta_entera(pos[0], ruta, ARC_RUTA);
    int r = arc_abre_clave(ruta, a, clave, pr, err, 400);
    if (r) { put(out, cap, &p, "extraer: "); put(out, cap, &p, err); put(out, cap, &p, "\n"); goto fin; }
    if (np > 1) ruta_entera(pos[1], dest, ARC_RUTA);
    else arc_destino_para(a, dest, ARC_RUTA);
    r = arc_extrae(a, 0, 0, prueba ? 0 : dest, clave, modo, pr, err, 400);
    if (r) {
        put(out, cap, &p, "extraer: "); put(out, cap, &p, err);
        if (r == ARC_E_CLAVE) put(out, cap, &p, " (ponla con -c contrase\303\261a)");
        if (pr->ok || pr->mal || pr->saltados) resumen(out, cap, &p, pr); else put(out, cap, &p, "\n");
    } else {
        put(out, cap, &p, prueba ? "Todo bien: " : "Hecho: "); put(out, cap, &p, prueba ? ruta : dest);
        resumen(out, cap, &p, pr);
    }
fin:
    if (a) { arc_cierra(a); kfree(a); }
    if (buf) kfree(buf);
    if (pr) kfree(pr);
    if (err) kfree(err);
    if (ruta) kfree(ruta);
    if (dest) kfree(dest);
    return 1;
}

int arc_cmd_comprimido(const char *args, char *out, uint32_t cap)
{
    uint32_t p = 0; out[0] = 0;
    char *buf = (char *)kmalloc(4096), *argv[MAXARG];
    struct arc_abierto *a = (struct arc_abierto *)kmalloc(sizeof *a);
    char *err = (char *)kmalloc(400), *ruta = (char *)kmalloc(ARC_RUTA);
    if (!buf || !a || !err || !ruta) { put(out, cap, &p, "comprimido: sin memoria\n"); goto fin; }
    memset(a, 0, sizeof *a);
    int argc = trocea(args ? args : "", buf, 4096, argv);
    const char *clave = 0, *arch = 0;
    for (int i = 0; i < argc; i++) { if (argv[i][0] == '-' && argv[i][1] == 'c' && !argv[i][2] && i + 1 < argc) { clave = argv[++i]; continue; } if (!arch) arch = argv[i]; }
    if (!arch) { put(out, cap, &p, "Uso: comprimido <archivo> [-c contrase\303\261a]   (lo que hay dentro de un ZIP, 7Z, TAR, GZ, XZ, BZ2, ZST...)\n"); goto fin; }
    ruta_entera(arch, ruta, ARC_RUTA);
    int r = arc_abre_clave(ruta, a, clave, 0, err, 400);
    if (r) { put(out, cap, &p, "comprimido: "); put(out, cap, &p, err); put(out, cap, &p, "\n"); goto fin; }
    put(out, cap, &p, base(ruta)); put(out, cap, &p, " ("); put(out, cap, &p, arc_formato_nombre(a->formato)); put(out, cap, &p, ")\n");
    uint32_t nar = 0, ncar = 0;
    for (uint32_t i = 0; i < a->l.n; i++) {
        const struct arc_ent *e = &a->l.e[i];
        if (e->tipo == ARC_T_CARPETA) ncar++; else nar++;
        if (i >= 300) continue;
        char t[32]; arc_tam_txt(e->tam, t, sizeof t);
        put(out, cap, &p, "  ");
        if (e->tipo == ARC_T_CARPETA) put(out, cap, &p, "[carpeta]  ");
        else { if (e->extra & ARC_X_TAM_NO) cpy(t, "?", sizeof t); put(out, cap, &p, t); uint32_t k = sl(t); while (k++ < 10) put(out, cap, &p, " "); put(out, cap, &p, " "); }
        put(out, cap, &p, arc_nombre(&a->l, i));
        if (e->cifrado) put(out, cap, &p, "  (con contrase\303\261a)");
        if (e->tipo == ARC_T_ENLACE) put(out, cap, &p, "  (enlace: no se extrae)");
        if (e->tipo == ARC_T_ARCHIVO && (a->formato == ARC_ZIP || a->formato == ARC_7Z) && e->metodo != 0 && e->metodo != 8) put(out, cap, &p, "  (m\303\251todo no soportado)");
        put(out, cap, &p, "\n");
    }
    if (a->l.n > 300) { put(out, cap, &p, "  ... y "); putn(out, cap, &p, a->l.n - 300); put(out, cap, &p, " mas\n"); }
    char t1[32], t2[32]; arc_tam_txt(a->l.total_tam, t1, sizeof t1); arc_tam_txt(a->tam, t2, sizeof t2);
    putn(out, cap, &p, nar); put(out, cap, &p, " archivos, "); putn(out, cap, &p, ncar); put(out, cap, &p, " carpetas; ");
    if (a->l.n == 1 && (a->l.e[0].extra & ARC_X_TAM_NO)) put(out, cap, &p, "? sin comprimir (no se sabe sin descomprimir), ");
    else { put(out, cap, &p, t1); put(out, cap, &p, " sin comprimir, "); }
    put(out, cap, &p, t2); put(out, cap, &p, " el archivo\n");
fin:
    if (a) { arc_cierra(a); kfree(a); }
    if (buf) kfree(buf);
    if (err) kfree(err);
    if (ruta) kfree(ruta);
    return 1;
}
