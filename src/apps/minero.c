/* SOMA_414_MINERO: ver minero.h. */
#include <stdint.h>
#include "minero.h"
#include "blk.h"
#include "discos.h"
#include "discos_core.h"
#include "unidades.h"
#include "exfat.h"
#include "mutex.h"
#include "thread.h"
#include "mem.h"
#include "idt.h"
#include "hora.h"
#include "minero_img.h"                                          /* SOMA_416_MINERO */
#include "minero_rec.h"                                          /* SOMA_417_MINERO */
#include "minero_firmas.h"                                       /* SOMA_418_MINERO */
#include "ext4w.h"                                               /* SOMA_421_MINERO */
#include "ntfsw.h"                                               /* SOMA_429_MINERO */
#include "minero_libre.h"                                        /* SOMA_425_MINERO */

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t k = 0; while (s && s[k] && k + 1 < cap) { d[k] = s[k]; k++; } if (cap) d[k] = 0; }
static void cat(char *d, const char *s, uint32_t cap) { uint32_t k = sl(d); while (s && *s && k + 1 < cap) d[k++] = *s++; if (cap) d[k < cap ? k : cap - 1] = 0; }
static void num(char *d, uint32_t cap, uint64_t v) { char t[24]; int n = 0; do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v && n < 22); char r[24]; for (int i = 0; i < n; i++) r[i] = t[n - 1 - i]; r[n] = 0; cat(d, r, cap); }
static void num2(char *d, uint32_t cap, uint32_t v) { char t[3] = { (char)('0' + v / 10u % 10u), (char)('0' + v % 10u), 0 }; cat(d, t, cap); }
static void tam(char *d, uint32_t cap, uint64_t b)
{
    static const char *const u[] = { " B", " KB", " MB", " GB", " TB" };
    int k = 0; uint64_t ent = b, dec = 0;
    while (ent >= 1000u && k < 4) { dec = (ent % 1000u) / 100u; ent /= 1000u; k++; }
    num(d, cap, ent);
    if (k && ent < 100u) { cat(d, ",", cap); num(d, cap, dec); }
    cat(d, u[k], cap);
}
static void fecha(char *d, uint32_t cap, int64_t t)                       /* AAAA-MM-DD HH:MM (UTC) */
{
    if (t <= 0) { cat(d, "                ", cap); return; }
    int64_t dias = t / 86400, s = t % 86400;
    int64_t z = dias + 719468, era = z / 146097, doe = z - era * 146097, yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t y = yoe + era * 400, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    int64_t dd = doy - (153 * mp + 2) / 5 + 1, mm = mp < 10 ? mp + 3 : mp - 9; if (mm <= 2) y++;
    num(d, cap, (uint64_t)y); cat(d, "-", cap); num2(d, cap, (uint32_t)mm); cat(d, "-", cap); num2(d, cap, (uint32_t)dd);
    cat(d, " ", cap); num2(d, cap, (uint32_t)(s / 3600)); cat(d, ":", cap); num2(d, cap, (uint32_t)(s / 60 % 60));
}

/* ---------------------------------------------------------------- lecturas de disco (un cerrojo: un solo bufer de DMA en AHCI) */
static struct kmutex g_io, g_tabla;
static int g_init;
static void inicia(void) { if (!g_init) { kmutex_init(&g_io, "minero_io"); kmutex_init(&g_tabla, "minero_tabla"); g_init = 1; } }
struct parte { int dev; uint64_t lba, n; };
static int lee_parte(void *ctx, uint64_t lba, uint32_t n, void *buf)
{
    const struct parte *p = ctx;
    if (lba >= p->n || n > p->n - lba) return -1;
    kmutex_lock(&g_io);
    int r = blk_read(p->dev, p->lba + lba, n, buf);
    kmutex_unlock(&g_io);
    thread_preempt_point();                                            /* la copia no deja sin CPU al escritorio */
    return r == 0 ? 0 : -1;
}
static void *al(uint32_t n) { return kmalloc(n ? n : 1); }
static void li(void *p) { kfree(p); }

/* ---------------------------------------------------------------- volumenes */
struct mvol { struct minero_vol info; struct parte p; struct mn_vol *v; struct kmutex lk; int lk_ok; };
static struct mvol g_v[MINERO_VOL_MAX];
static int g_nv;
static volatile uint32_t g_ver;

static void cierra(struct mvol *m) { if (m->v) { mn_cierra(m->v); kfree(m->v); m->v = 0; } }
static void mira(struct mvol *m)
{
    uint8_t *c = kmalloc(MN_CAB);
    m->info.tipo = MN_NADA;
    if (!c) return;
    int ok = 1;
    for (uint32_t s = 0; s < MN_CAB / 512u && ok; s++) ok = lee_parte(&m->p, s, 1, c + s * 512u) == 0;
    if (ok) m->info.tipo = mn_detecta(c, MN_CAB);
    kfree(c);
    if (m->info.tipo == MN_BITLOCKER) cpy(m->info.aviso, "cifrado con BitLocker: sin la clave de recuperaci\303\263n no se puede leer", sizeof m->info.aviso);
    else if (m->info.tipo == MN_LUKS) cpy(m->info.aviso, "cifrado con LUKS: no se puede leer sin la contrase\303\261a", sizeof m->info.aviso);
    else if (m->info.tipo == MN_LVM) cpy(m->info.aviso, "volumen f\303\255sico LVM: SOMA a\303\272n no lee LVM", sizeof m->info.aviso);
    else if (m->info.tipo > MN_EXFAT) { cpy(m->info.aviso, mn_tipo_nombre(m->info.tipo), sizeof m->info.aviso); cat(m->info.aviso, ": SOMA no lo lee", sizeof m->info.aviso); }
}
/* abrir (con el cerrojo del volumen tomado) */
static int abre(struct mvol *m)
{
    if (m->v) return 0;
    if (m->info.tipo < MN_NTFS || m->info.tipo > MN_EXFAT) return m->info.tipo == MN_BITLOCKER || m->info.tipo == MN_LUKS ? MN_E_CERRADO : MN_E_NOFS;
    struct mn_vol *v = kmalloc(sizeof *v);
    if (!v) return MN_E_NOMEM;
    struct mn_io io = { lee_parte, &m->p, m->p.n, al, li };
    int r = mn_abre(v, &io);
    if (r) { kfree(v); return r; }
    m->v = v;
    cpy(m->info.etiqueta, v->etiqueta, sizeof m->info.etiqueta);
    m->info.total = v->total; m->info.libre = v->libre;
    m->info.aviso[0] = 0;
    if (v->aviso & MN_AVISO_DIARIO) cpy(m->info.aviso, "no se apag\303\263 bien: el diario se ha repasado en memoria (no se escribe nada)", sizeof m->info.aviso);
    if (v->aviso & MN_AVISO_PENDIENTE) cpy(m->info.aviso, "no se apag\303\263 bien y el diario no se pudo repasar: puede faltar lo \303\272ltimo", sizeof m->info.aviso);
    if (v->tipo == MN_NTFS) {                                              /* Windows hibernado o con inicio rapido */
        struct mn_ent e; struct mn_arch *a = kmalloc(sizeof *a); uint8_t h[8];
        if (a && mn_stat(v, "/hiberfil.sys", &e) == 0 && e.tam >= 4096u && mn_abre_arch(v, "/hiberfil.sys", a) == 0 && mn_lee(v, a, 0, h, 8) == 8 &&
            ((h[0] == 'h' && h[1] == 'i' && h[2] == 'b' && h[3] == 'r') || (h[0] == 'H' && h[1] == 'I' && h[2] == 'B' && h[3] == 'R')))
            cpy(m->info.aviso, "Windows est\303\241 hibernado (o con inicio r\303\241pido): lo \303\272ltimo que se hizo puede no estar en el disco", sizeof m->info.aviso);
        if (a) kfree(a);
    }
    return 0;
}
static void nombre_vol(struct mvol *m, const char *disco, int part)
{
    cpy(m->info.id, disco, sizeof m->info.id);
    if (part > 0) {
        uint32_t k = sl(m->info.id);
        if (k && m->info.id[k - 1] >= '0' && m->info.id[k - 1] <= '9') cat(m->info.id, "p", sizeof m->info.id);   /* nvme0p1, como Linux */
        num(m->info.id, sizeof m->info.id, (uint64_t)part);
    }
}
int minero_volumenes(void)
{
    inicia();
    kmutex_lock(&g_tabla);
    for (int i = 0; i < g_nv; i++) { if (g_v[i].lk_ok) kmutex_lock(&g_v[i].lk); cierra(&g_v[i]); if (g_v[i].lk_ok) kmutex_unlock(&g_v[i].lk); }
    g_nv = 0;
    int nd = discos_lista();
    for (int d = 0; d < nd && g_nv < MINERO_VOL_MAX; d++) {
        const struct disco_info *di = discos_info(d);
        if (!di || di->sistema || di->error_lectura) continue;            /* nunca el disco del sistema ni el pendrive de SOMA */
        int np = di->tabla.esquema == DC_NADA ? 1 : di->tabla.n;
        for (int p = 0; p < np && g_nv < MINERO_VOL_MAX; p++) {
            struct mvol *m = &g_v[g_nv];
            struct minero_vol *x = &m->info;
            for (uint32_t k = 0; k < sizeof *x; k++) ((uint8_t *)x)[k] = 0;
            m->v = 0;
            if (!m->lk_ok) { kmutex_init(&m->lk, "minero_vol"); m->lk_ok = 1; }
            x->dev = di->dev; cpy(x->disco, di->nombre, sizeof x->disco); cpy(x->driver, di->driver, sizeof x->driver);
            if (di->tabla.esquema == DC_NADA) { x->part = 0; x->lba = 0; x->n = di->sectores; cpy(x->etiqueta, di->etiqueta_disco, sizeof x->etiqueta); }
            else { x->part = p + 1; x->lba = di->tabla.p[p].lba; x->n = di->tabla.p[p].n; cpy(x->etiqueta, di->etiqueta[p], sizeof x->etiqueta); }
            x->total = x->n * 512u;
            nombre_vol(m, x->disco, x->part);
            m->p.dev = x->dev; m->p.lba = x->lba; m->p.n = x->n;
            if (x->n < 8) continue;
            mira(m);
            if (x->tipo == MN_NADA && di->tabla.esquema != DC_NADA && di->tabla.p[p].n < 2048u) continue;   /* huecos pequenos (MSR...) */
            kmutex_lock(&m->lk); (void)abre(m); kmutex_unlock(&m->lk);
            g_nv++;
        }
    }
    g_ver++;
    int n = g_nv;
    kmutex_unlock(&g_tabla);
    return n;
}
const struct minero_vol *minero_vol(int i) { return i >= 0 && i < g_nv ? &g_v[i].info : 0; }
int minero_busca(const char *id)
{
    for (int i = 0; i < g_nv; i++) {
        const char *a = g_v[i].info.id, *b = id; while (*a && *a == *b) { a++; b++; }
        if (!*a && !*b) return i;
    }
    return -1;
}
int minero_lista(int i, const char *ruta, int (*cb)(void *u, const struct mn_ent *e), void *u)
{
    if (i < 0 || i >= g_nv) return MN_E_ARG;
    struct mvol *m = &g_v[i];
    kmutex_lock(&m->lk);
    int r = abre(m);
    if (!r) r = mn_lista(m->v, ruta, cb, u);
    kmutex_unlock(&m->lk);
    return r;
}
int minero_stat(int i, const char *ruta, struct mn_ent *e)
{
    if (i < 0 || i >= g_nv) return MN_E_ARG;
    struct mvol *m = &g_v[i];
    kmutex_lock(&m->lk);
    int r = abre(m);
    if (!r) r = mn_stat(m->v, ruta, e);
    kmutex_unlock(&m->lk);
    return r;
}
int64_t minero_lee(int i, const char *ruta, uint64_t off, void *buf, uint32_t n)
{
    if (i < 0 || i >= g_nv) return MN_E_ARG;
    struct mvol *m = &g_v[i];
    struct mn_arch *a = kmalloc(sizeof *a);
    if (!a) return MN_E_NOMEM;
    kmutex_lock(&m->lk);
    int64_t r = abre(m);
    if (!r) r = mn_abre_arch(m->v, ruta, a);
    if (!r) r = mn_lee(m->v, a, off, buf, n);
    kmutex_unlock(&m->lk);
    kfree(a);
    return r;
}

/* ---------------------------------------------------------------- destinos (unidades exFAT que se pueden escribir) */
int minero_destinos(char rutas[][48], uint64_t *libre, int max)
{
    int n = 0;
    for (int u = 0; u < UNID_N && n < max; u++) {
        if (u == UNID_MODELOS || !unid_activa(u)) continue;
        rutas[n][0] = 0; cat(rutas[n], "/", 48); cat(rutas[n], unid_nombre(u), 48);
        uint64_t l = 0, t = 0; char et[8]; (void)unid_info(u, &l, &t, et, sizeof et);
        if (libre) libre[n] = l;
        n++;
    }
    return n;
}
static int d_fecha(void *u, const char *r, int64_t mt, int utc) { (void)u; return unid_fecha(r, mn_unix_dos(mt), utc ? 0x80 : 0, 0) == 0 ? 0 : -1; }   /* SOMA_419_MINERO */
static int d_mkdir(void *u, const char *r)
{
    (void)u;
    const char *resto; int x = unid_ruta(r, &resto);
    if (x >= 0 && (!resto[0] || (resto[0] == '/' && !resto[1]))) return unid_activa(x) ? 0 : -1;   /* la raiz de la unidad ya existe */
    int e = unid_mkdir(r, 0); return e == 0 || e == EXFAT_E_EXIST ? 0 : -1;
}
static int d_existe(void *u, const char *r) { (void)u; uint64_t t; int d; return unid_tam(r, &t, &d) == 0; }
static int d_escribe(void *u, const char *r, const void *d, uint32_t n, int primero)
{
    (void)u;
    int k = (primero ? unid_escribir(r, d, n, 0) : unid_anadir(r, d, n, 0)) >= 0 ? 0 : -1;
    thread_preempt_point();
    return k;
}
static int64_t d_lee(void *u, const char *r, uint64_t off, void *b, uint32_t n) { (void)u; int k = unid_leer(r, off, b, n); thread_preempt_point(); return k; }
static uint64_t d_libre(void *u)
{
    const char *resto; int x = unid_ruta((const char *)u, &resto);
    uint64_t l = 0, t = 0; char et[8];
    return x >= 0 && unid_info(x, &l, &t, et, sizeof et) == 0 ? l : 0;
}
static int d_borra(void *u, const char *r) { (void)u; return unid_borrar(r, 0); }
/* mkdir -p dentro de una unidad */
static int mkdir_p(const char *ruta)
{
    char t[MN_RUTA]; uint32_t n = sl(ruta);
    if (n + 1 > sizeof t) return -1;
    for (uint32_t i = 1; i <= n; i++) {
        if (ruta[i] == '/' || ruta[i] == 0) {
            cpy(t, ruta, i + 1u);
            const char *resto; int u = unid_ruta(t, &resto);
            if (u < 0) continue;                                           /* "/usb" todavia no es una unidad */
            if (resto[0] == '/' && resto[1] == 0) continue;                /* la raiz de la unidad */
            if (d_mkdir(0, t)) return -1;
        }
    }
    return 0;
}

/* ---------------------------------------------------------------- SOMA_421_MINERO: otro disco interno como destino (ext4)
 * Solo si se desbloquea a mano (minero desbloquea <vol>, o en la ventana). Las rutas son "nvme0p2:/carpeta/archivo". Se escribe con
 * ext4w (sumas, contadores y lo reservado para root intactos); al terminar se vuelve a abrir el volumen para que se vea lo nuevo. */
static int igual_id(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static char g_desb[MINERO_VOL_MAX][24];                               /* los desbloqueados, por nombre (sobreviven a volver a mirar) */
static struct { int activo; char id[24]; int dev; struct parte p; struct ext4_vol ev; struct ext4w w; struct ext4w_arch a; int abierto; char ruta[MN_RUTA]; int err; } X;
static int x_es(const char *id) { for (int i = 0; i < MINERO_VOL_MAX; i++) if (g_desb[i][0] && igual_id(g_desb[i], id)) return i; return -1; }
int minero_desbloqueado(int vol) { return vol >= 0 && vol < g_nv && x_es(g_v[vol].info.id) >= 0; }
int minero_hay_desbloqueados(void) { for (int i = 0; i < g_nv; i++) if (minero_desbloqueado(i)) return 1; return 0; }
/* el volumen de un destino "id:/ruta" (o -1 si no es de esos) */
static int x_vol(const char *d)
{
    char id[24]; uint32_t k = 0;
    while (d[k] && d[k] != ':' && d[k] != '/' && k + 1 < sizeof id) { id[k] = d[k]; k++; }
    if (d[k] != ':' || !k) return -1;
    id[k] = 0;
    return minero_busca(id);
}
static const char *x_ruta(const char *r) { while (*r && *r != ':') r++; if (*r) r++; return *r ? r : "/"; }
static int x_blk(void *ctx, uint64_t lba, uint32_t n, const void *b)
{
    const struct parte *p = ctx;
    if (lba >= p->n || n > p->n - lba) return -1;                      /* nunca fuera del volumen */
    kmutex_lock(&g_io);
    int r = blk_write(p->dev, p->lba + lba, n, b);
    kmutex_unlock(&g_io);
    thread_preempt_point();
    return r == 0 ? 0 : -1;
}
static uint32_t x_ahora(void) { int64_t t = hora_utc_seg(); return t > 0 ? (uint32_t)t : 0; }
/* SOMA_429_MINERO: un disco interno con NTFS (Windows) como destino. Lo mismo que con ext4, con ntfsw: solo carpetas y archivos
 * nuevos; nada de lo que ya hay se cambia. Las funciones x_* pasan aqui cuando XN.ntfs; las que no se pueden tocar se cambian en n_pon. */
static struct { int ntfs, abierto; struct ntfs_vol v; struct ntfsw w; struct ntfsw_arch a; char ruta[MN_RUTA]; char lee_ruta[MN_RUTA]; uint64_t lee_k; } XN;
static uint64_t n_ahora(void) { int64_t t = hora_utc_seg(); return t > 0 ? (uint64_t)t : 0; }
static int n_suelta(void)
{
    if (!XN.abierto) return 0;
    XN.abierto = 0;
    int r = ntfsw_termina(&XN.w, &XN.a);                                /* si falla, se deshace entero (no queda nada a medias) */
    if (r) X.err = r;
    return r;
}
static int n_mkdir(const char *r)                                      /* mkdir -p */
{
    n_suelta();
    const char *q = x_ruta(r); char t[MN_RUTA]; uint32_t n = sl(q);
    if (n + 1 > sizeof t) return -1;
    for (uint32_t i = 1; i <= n; i++) {
        if (q[i] != '/' && q[i] != 0) continue;
        cpy(t, q, i + 1u);
        if (sl(t) <= 1) continue;
        int k = ntfsw_mkdir(&XN.w, t);
        if (k) { X.err = k; return -1; }
    }
    return 0;
}
static int n_escribe(const char *r, const void *d, uint32_t n, int primero)
{
    int k = 0;
    if (primero) {
        n_suelta();
        k = ntfsw_crea(&XN.w, x_ruta(r), &XN.a);
        if (!k) { XN.abierto = 1; cpy(XN.ruta, r, sizeof XN.ruta); }
    } else if (!XN.abierto || !igual_id(XN.ruta, r)) k = NTFS_E_ARG;
    if (!k && n) { k = ntfsw_escribe(&XN.w, &XN.a, d, n); if (k) { ntfsw_descarta(&XN.w, &XN.a); XN.abierto = 0; } }
    if (k) X.err = k;
    return k ? -1 : 0;
}
static int n_existe(void *u, const char *r) { (void)u; n_suelta(); return ntfsw_existe(&XN.w, x_ruta(r)) > 0; }
static int64_t n_lee(void *u, const char *r, uint64_t off, void *b, uint32_t n)
{
    (void)u; n_suelta();
    if (!igual_id(XN.lee_ruta, r)) {                                    /* el registro, una vez por archivo (por los indices) */
        XN.lee_ruta[0] = 0;
        int k = ntfsw_registro(&XN.w, x_ruta(r), &XN.lee_k); if (k) return k;
        cpy(XN.lee_ruta, r, sizeof XN.lee_ruta);
    }
    int64_t k = ntfs_read_mref(&XN.v, XN.lee_k, off, b, n);
    thread_preempt_point();
    return k;
}
static uint64_t n_libre(void *u) { (void)u; return ntfsw_libre(&XN.w); }
static int n_borra(void *u, const char *r)                             /* solo lo que se esta escribiendo (borrar del todo, todavia no) */
{
    (void)u;
    if (XN.abierto && igual_id(XN.ruta, r)) { ntfsw_descarta(&XN.w, &XN.a); XN.abierto = 0; return 0; }
    return -1;
}
static int n_fecha(const char *r, int64_t mt, int utc)
{
    n_suelta();
    if (!utc) mt -= (int64_t)hora_desfase_en(mt / 60) * 60;             /* FAT y exFAT: hora local */
    return ntfsw_fecha(&XN.w, x_ruta(r), mt) == 0 ? 0 : -1;
}
static void n_pon(struct mn_dest *d) { d->existe = n_existe; d->lee = n_lee; d->libre = n_libre; d->borra = n_borra; }
static void n_cierra(void) { n_suelta(); ntfsw_cierra(&XN.w); ntfs_unmount(&XN.v); XN.ntfs = 0; XN.lee_ruta[0] = 0; }
static int x_suelta(void) { if (!X.abierto) return 0; X.abierto = 0; int r = ext4w_termina(&X.w, &X.a); if (r) X.err = r; return r; }
static int x_mkdir(void *u, const char *r)                             /* mkdir -p */
{
    if (XN.ntfs) { (void)u; return n_mkdir(r); }                     /* SOMA_429_MINERO */
    (void)u; x_suelta();
    const char *q = x_ruta(r); char t[MN_RUTA]; uint32_t n = sl(q);
    if (n + 1 > sizeof t) return -1;
    for (uint32_t i = 1; i <= n; i++) {
        if (q[i] != '/' && q[i] != 0) continue;
        cpy(t, q, i + 1u);
        if (sl(t) <= 1) continue;
        int k = ext4w_mkdir(&X.w, t);
        if (k) { X.err = k; return -1; }
    }
    return 0;
}
static int x_existe(void *u, const char *r) { (void)u; x_suelta(); struct ext4_dirent e; return ext4_stat(&X.ev, x_ruta(r), &e) == 0; }
static int x_escribe(void *u, const char *r, const void *d, uint32_t n, int primero)
{
    if (XN.ntfs) { (void)u; return n_escribe(r, d, n, primero); }   /* SOMA_429_MINERO */
    (void)u;
    int k = 0;
    if (primero) {
        x_suelta();
        k = ext4w_crea(&X.w, x_ruta(r), &X.a);
        if (!k) { X.abierto = 1; cpy(X.ruta, r, sizeof X.ruta); }
    } else if (!X.abierto || !igual_id(X.ruta, r)) k = EXT4_E_ARG;
    if (!k && n) k = ext4w_escribe(&X.w, &X.a, d, n);
    if (k) X.err = k;
    return k ? -1 : 0;
}
static int64_t x_lee(void *u, const char *r, uint64_t off, void *b, uint32_t n) { (void)u; x_suelta(); int64_t k = ext4_read(&X.ev, x_ruta(r), off, b, n); thread_preempt_point(); return k; }
static uint64_t x_libre(void *u) { (void)u; return ext4w_libre(&X.w); }
static int x_borra(void *u, const char *r) { (void)u; x_suelta(); return ext4w_borra(&X.w, x_ruta(r)) == 0 ? 0 : -1; }
static int x_fecha(void *u, const char *r, int64_t mt, int utc)
{
    if (XN.ntfs) { (void)u; return n_fecha(r, mt, utc); }           /* SOMA_429_MINERO */
    (void)u; x_suelta();
    if (!utc) mt -= (int64_t)hora_desfase_en(mt / 60) * 60;             /* FAT y exFAT: hora local */
    return ext4w_fecha(&X.w, x_ruta(r), mt) == 0 ? 0 : -1;
}
static void x_fin(void)
{
    if (!X.activo) return;
    if (XN.ntfs) {                                                     /* SOMA_429_MINERO */
        n_cierra(); X.activo = 0;
        int i = minero_busca(X.id);
        if (i >= 0) { struct mvol *m = &g_v[i]; kmutex_lock(&m->lk); cierra(m); (void)abre(m); kmutex_unlock(&m->lk); }
        g_ver++;
        return;
    }
    x_suelta();
    ext4w_cierra(&X.w);
    ext4_unmount(&X.ev);
    X.activo = 0;
    int i = minero_busca(X.id);                                         /* que la ventana vea lo nuevo */
    if (i >= 0) { struct mvol *m = &g_v[i]; kmutex_lock(&m->lk); cierra(m); (void)abre(m); kmutex_unlock(&m->lk); }
    g_ver++;
}
/* SOMA_429_MINERO: abrir un NTFS para escribir (sin escribir nada todavia) */
static int n_abre(struct mvol *m, char *err, uint32_t cap)
{
    for (uint32_t k = 0; k < sizeof XN.v; k++) ((uint8_t *)&XN.v)[k] = 0;
    X.p = m->p; X.dev = m->info.dev; cpy(X.id, m->info.id, sizeof X.id); X.abierto = 0; X.err = 0; XN.abierto = 0; XN.lee_ruta[0] = 0;
    struct ntfs_io io = { lee_parte, &X.p, al, li };
    int r = ntfs_mount(&XN.v, &io);
    if (r) { cpy(err, ntfs_strerror(r), cap); return -1; }
    struct ntfsw_io w = { x_blk, &X.p, n_ahora };
    r = ntfsw_abre(&XN.w, &XN.v, &w);
    if (r) { cpy(err, r == NTFSW_E_NO ? XN.w.motivo : ntfsw_error(r), cap); ntfs_unmount(&XN.v); return -1; }
    XN.ntfs = 1; X.activo = 1;
    return 0;
}
/* abre el volumen para escribir (sin escribir nada todavia); motivo si no se puede */
static int x_abre(int vol, char *err, uint32_t cap)
{
    x_fin();
    struct mvol *m = &g_v[vol];
    if (m->info.tipo == MN_NTFS) return n_abre(m, err, cap);          /* SOMA_429_MINERO */
    if (m->info.tipo != MN_EXT) { cpy(err, m->info.tipo == MN_NTFS ? "en NTFS todav\303\255a no se escribe: de momento solo en ext4 (Linux)" : "de momento solo se escribe en discos internos con ext4 (Linux)", cap); return -1; }
    for (uint32_t k = 0; k < sizeof X.ev; k++) ((uint8_t *)&X.ev)[k] = 0;
    X.p = m->p; X.dev = m->info.dev; cpy(X.id, m->info.id, sizeof X.id); X.abierto = 0; X.err = 0;
    struct ext4_io io = { lee_parte, &X.p, al, li };
    int r = ext4_mount(&X.ev, &io);
    if (r) { cpy(err, ext4_strerror(r), cap); return -1; }
    struct ext4w_io w = { x_blk, &X.p, x_ahora };
    r = ext4w_abre(&X.w, &X.ev, &w);
    if (r) { cpy(err, r == EXT4W_E_NO ? X.w.motivo : ext4w_error(r), cap); ext4_unmount(&X.ev); return -1; }
    X.activo = 1;
    return 0;
}
int minero_escribible(int vol, char *motivo, uint32_t cap)
{
    inicia();
    motivo[0] = 0;
    if (vol < 0 || vol >= g_nv) { cpy(motivo, "no conozco ese volumen (minero discos)", cap); return -1; }
    if (X.activo && igual_id(X.id, g_v[vol].info.id)) return 0;         /* es el que se esta escribiendo */
    if (X.activo) { cpy(motivo, "se est\303\241 escribiendo en otro disco: espera a que termine", cap); return -1; }
    if (x_abre(vol, motivo, cap)) return -1;
    if (XN.ntfs) { n_cierra(); X.activo = 0; return 0; }               /* SOMA_429_MINERO: solo era para mirar */
    ext4w_cierra(&X.w); ext4_unmount(&X.ev); X.activo = 0;              /* solo era para mirar */
    return 0;
}
int minero_desbloquea(int vol, int si, char *err, uint32_t cap)
{
    inicia();
    err[0] = 0;
    if (vol < 0 || vol >= g_nv) { cpy(err, "no conozco ese volumen (minero discos)", cap); return -1; }
    int i = x_es(g_v[vol].info.id);
    if (!si) { if (i >= 0) g_desb[i][0] = 0; g_ver++; return 0; }
    if (i >= 0) return 0;
    if (minero_escribible(vol, err, cap)) return -1;
    if (blk_desbloquea(g_v[vol].info.dev) != 0) { cpy(err, "este disco no admite escritura", cap); return -1; }
    for (i = 0; i < MINERO_VOL_MAX; i++) if (!g_desb[i][0]) { cpy(g_desb[i], g_v[vol].info.id, sizeof g_desb[i]); g_ver++; return 0; }
    cpy(err, "demasiados desbloqueados", cap);
    return -1;
}
/* un destino "id:/ruta": -1 si no lo es; -2 (y err) si lo es pero no vale; si vale, el volumen. origen_dev >= 0: no en ese disco */
static int x_valida(const char *destino, int origen_vol, int origen_dev, char *err, uint32_t cap)
{
    int v = x_vol(destino);
    if (v < 0) { if (destino[0] != '/') { cpy(err, "no conozco ese volumen de destino (minero discos)", cap); return -2; } return -1; }
    if (!minero_desbloqueado(v)) { cpy(err, "ese disco interno est\303\241 bloqueado: para escribir en \303\251l, minero desbloquea ", cap); cat(err, g_v[v].info.id, cap); cat(err, " (o en la ventana, Permitir escribir)", cap); return -2; }
    if (v == origen_vol) { cpy(err, "no se copia dentro del mismo volumen: elige otro destino", cap); return -2; }
    if (origen_dev >= 0 && g_v[v].info.dev == origen_dev) { cpy(err, "lo recuperado no va al mismo disco de donde sale (pisaria lo que se busca): elige otro disco", cap); return -2; }
    if (minero_imagen_activa()) { cpy(err, "se est\303\241 haciendo una imagen: espera a que termine", cap); return -2; }
    return v;
}
static void x_pon(struct mn_dest *d)
{
    d->u = &X; d->mkdir = x_mkdir; d->existe = x_existe; d->escribe = x_escribe; d->lee = x_lee; d->libre = x_libre; d->borra = x_borra; d->fecha = x_fecha;
}
static int x_prepara(int v, const char *destino, char *err, uint32_t cap)
{
    if (x_abre(v, err, cap)) return -1;
    if (XN.ntfs && x_mkdir(0, destino)) { cpy(err, "no se pudo crear la carpeta de destino: ", cap); cat(err, ntfsw_error(X.err), cap); x_fin(); return -1; }   /* SOMA_429_MINERO */
    if (x_mkdir(0, destino)) { cpy(err, "no se pudo crear la carpeta de destino: ", cap); cat(err, ext4w_error(X.err), cap); x_fin(); return -1; }
    return 0;
}

/* ---------------------------------------------------------------- la copia (una a la vez, en su hilo) */
static int g_ultimo;                                                   /* SOMA_416_MINERO: 1 = lo ultimo fue una copia, 2 = una imagen */
static struct {
    struct kmutex lk; int lk_ok;
    volatile int estado, resultado;
    struct mn_copia c;
    struct mn_dest d;
    struct parte p;
    struct mn_vol *v;
    char ruta[MN_RUTA], destino[MN_RUTA], vol[24], informe[200];   /* ruta: la primera (o la unica) */
    char *items; int n_items;                                    /* varias a la vez (la ventana): n_items rutas de MN_RUTA */
    uint64_t t0, t1;
    char *log;
    int cortar, corte_ok; uint32_t cortados; char corte[200];  /* SOMA_423_MINERO: cortar = copiar, comprobar y quitar del origen */
} J;
static int g_pide_cortar;                                              /* SOMA_423_MINERO: la proxima copia es cortar */
static const char *item(int i) { return J.items + (uint32_t)i * MN_RUTA; }
#define LOG_CAP (64u * 1024u)
static void escribe_informe(void)
{
    static char t[MN_RUTA], cab[4096];
    cpy(t, J.destino, sizeof t); cat(t, "/INFORME_MINERO.txt", sizeof t);
    char lib[MN_RUTA];
    if (mn_nombre_libre(&J.d, J.destino, "INFORME_MINERO.txt", lib, sizeof lib) >= 0) cpy(t, lib, sizeof t);
    struct rtc_time h; hora_local(&h);
    cab[0] = 0;
    cat(cab, "El Minero (SOMA) - informe de la copia\r\n", sizeof cab);
    cat(cab, "Fecha: ", sizeof cab); num(cab, sizeof cab, h.year); cat(cab, "-", sizeof cab); num2(cab, sizeof cab, h.month); cat(cab, "-", sizeof cab);
    num2(cab, sizeof cab, h.day); cat(cab, " ", sizeof cab); num2(cab, sizeof cab, h.hour); cat(cab, ":", sizeof cab); num2(cab, sizeof cab, h.min); cat(cab, "\r\n", sizeof cab);
    for (int i = 0; i < J.n_items; i++) {
        cat(cab, i ? "        " : "Origen: ", sizeof cab); cat(cab, J.vol, sizeof cab); cat(cab, ":", sizeof cab); cat(cab, item(i), sizeof cab); cat(cab, "\r\n", sizeof cab);
        if (i == 5 && J.n_items > 7) { cat(cab, "        (y ", sizeof cab); num(cab, sizeof cab, (uint32_t)(J.n_items - 6)); cat(cab, " mas)\r\n", sizeof cab); break; }
    }
    cat(cab, "Destino: ", sizeof cab); cat(cab, J.destino, sizeof cab); cat(cab, "\r\n", sizeof cab);
    cat(cab, "Resultado: ", sizeof cab); cat(cab, J.resultado ? mn_error(J.resultado) : "terminada", sizeof cab); cat(cab, "\r\n\r\n", sizeof cab);
    if (J.d.escribe == x_escribe && XN.ntfs) cat(cab, "El destino es un NTFS (Windows): cuando arranques Windows, pasale chkdsk /scan (solo mira).\r\n\r\n", sizeof cab);   /* SOMA_429_MINERO */
    if (J.d.escribe == x_escribe) { if (x_escribe(0, t, cab, sl(cab), 1) == 0 && J.c.log_n) (void)x_escribe(0, t, J.c.log, J.c.log_n, 0); } else   /* SOMA_421_MINERO */
    if (d_escribe(0, t, cab, sl(cab), 1) == 0 && J.c.log_n) (void)d_escribe(0, t, J.c.log, J.c.log_n, 0);
    cpy(J.informe, t, sizeof J.informe);
}
/* SOMA_423_MINERO: cortar. Solo si la copia salio entera y comprobada (sin errores, sin sectores ilegibles, sin nada saltado,
 * como enlaces o dispositivos que no se copian), se quita del origen lo que se eligio; si no, no se quita nada y se dice por que. */
static void log_pon(const char *a, const char *b)
{
    if (!J.c.log) return;
    uint32_t na = sl(a), nb = sl(b);
    if (J.c.log_n + na + nb + 3u > J.c.log_cap) return;
    for (uint32_t i = 0; i < na; i++) J.c.log[J.c.log_n++] = a[i];
    for (uint32_t i = 0; i < nb; i++) J.c.log[J.c.log_n++] = b[i];
    J.c.log[J.c.log_n++] = '\r'; J.c.log[J.c.log_n++] = '\n'; J.c.log[J.c.log_n] = 0;
}
static void corta_origen(int r)
{
    static struct { struct parte p; struct ext4_vol ev; struct ext4w w; } Y;
    J.cortados = 0; J.corte_ok = 0; J.corte[0] = 0;
    char por[120]; por[0] = 0;
    if (r) cpy(por, "la copia no termino", sizeof por);
    else if (J.c.cancelar) cpy(por, "se cancelo", sizeof por);
    else if (J.c.errores || J.c.parciales) cpy(por, "hubo archivos con errores o con sectores ilegibles", sizeof por);
    else if (J.c.saltados) cpy(por, "habia cosas que no se copian (enlaces, dispositivos...)", sizeof por);
    else if (J.c.arch_hechos != J.c.arch_total || J.c.verificados != J.c.arch_hechos) cpy(por, "no todo quedo comprobado", sizeof por);
    int v = minero_busca(J.vol);
    if (!por[0] && (v < 0 || !minero_desbloqueado(v))) cpy(por, "el disco de origen ya no esta desbloqueado", sizeof por);
    if (!por[0]) {
        for (uint32_t k = 0; k < sizeof Y.ev; k++) ((uint8_t *)&Y.ev)[k] = 0;
        Y.p = g_v[v].p;
        struct ext4_io io = { lee_parte, &Y.p, al, li };
        struct ext4w_io w = { x_blk, &Y.p, x_ahora };
        int k = ext4_mount(&Y.ev, &io);
        if (k) cpy(por, ext4_strerror(k), sizeof por);
        else if ((k = ext4w_abre(&Y.w, &Y.ev, &w)) != 0) { cpy(por, k == EXT4W_E_NO ? Y.w.motivo : ext4w_error(k), sizeof por); ext4_unmount(&Y.ev); }
        else {
            log_pon("", "");
            for (int i = 0; i < J.n_items && !k; i++) {
                uint32_t n = 0;
                k = ext4w_elimina(&Y.w, item(i), 1, &J.c.cancelar, &n);
                J.cortados += n;
                log_pon(k ? "NO SE QUITO DEL ORIGEN " : "QUITADO DEL ORIGEN ", item(i));
                if (k) { cpy(por, ext4w_error(k), sizeof por); log_pon("   motivo: ", por); }
            }
            ext4w_cierra(&Y.w); ext4_unmount(&Y.ev);
            if (!k) J.corte_ok = 1;
            int i = minero_busca(J.vol);                                  /* que la ventana vea el origen como queda */
            if (i >= 0) { struct mvol *m = &g_v[i]; kmutex_lock(&m->lk); cierra(m); (void)abre(m); kmutex_unlock(&m->lk); }
        }
    }
    if (J.corte_ok) { cpy(J.corte, "Cortado: copiado, comprobado y quitado de ", sizeof J.corte); cat(J.corte, J.vol, sizeof J.corte); cat(J.corte, ".", sizeof J.corte); }
    else {
        cpy(J.corte, J.cortados ? "Cortado a medias: " : "No se ha quitado nada del origen: ", sizeof J.corte); cat(J.corte, por, sizeof J.corte);
        if (J.cortados) cat(J.corte, " (lo que ya estaba copiado y comprobado si se quito)", sizeof J.corte);
        else cat(J.corte, ". Lo copiado est\303\241 en el destino; el origen sigue entero.", sizeof J.corte);
        log_pon("-- ", J.corte);
    }
    g_ver++;
}
static void hilo_copia(void *arg)
{
    (void)arg;
    J.estado = MINERO_CONTANDO; g_ver++;
    int r = 0;
    for (int i = 0; i < J.n_items && !r && !J.c.cancelar; i++) r = mn_copia_cuenta(&J.c, item(i));
    if (r == 0 && !J.c.cancelar) { J.estado = MINERO_COPIANDO; g_ver++; for (int i = 0; i < J.n_items && !r && !J.c.cancelar; i++) r = mn_copia(&J.c, item(i)); }
    if (J.c.cancelar && !r) r = MN_E_CANCELA;
    if (J.cortar) corta_origen(r);                                     /* SOMA_423_MINERO */
    mn_copia_informe(&J.c);
    J.resultado = r;
    escribe_informe();
    J.t1 = timer_get_uptime_ms();
    mn_cierra(J.v); kfree(J.v); J.v = 0;
    kfree(J.c.buf); kfree(J.c.vbuf); J.c.buf = J.c.vbuf = 0;
    if (J.d.escribe == x_escribe) x_fin();                             /* SOMA_421_MINERO: que se vea lo nuevo */
    J.estado = r ? MINERO_PARADO : MINERO_HECHO; g_ver++;
    thread_exit();
}
int minero_copia(int vol, const char *ruta, const char *destino, char *err, uint32_t cap)
{
    const char *una[1] = { ruta && ruta[0] ? ruta : "/" };
    return minero_copia_varias(vol, una, 1, destino, err, cap);
}
int minero_copia_varias(int vol, const char *const *rutas, int n, const char *destino, char *err, uint32_t cap)
{
    inicia();
    err[0] = 0;
    if (J.estado == MINERO_CONTANDO || J.estado == MINERO_COPIANDO) { cpy(err, "ya hay una copia en marcha (minero estado)", cap); return -1; }
    J.cortar = g_pide_cortar; g_pide_cortar = 0; J.corte[0] = 0;      /* SOMA_423_MINERO */
    if (minero_imagen_activa()) { cpy(err, "se est\303\241 haciendo una imagen (minero estado); espera a que termine o canc\303\251lala", cap); return -1; }   /* SOMA_416_MINERO */
    if (minero_borrados_activo()) { cpy(err, "se estan buscando o recuperando borrados (minero estado); espera a que termine", cap); return -1; }   /* SOMA_417_MINERO */
    if (minero_clon_activo()) { cpy(err, "se esta restaurando o clonando un disco (minero estado); espera a que termine", cap); return -1; }   /* SOMA_427_MINERO */
    g_ultimo = 1;
    if (vol < 0 || vol >= g_nv) { cpy(err, "no conozco ese volumen (minero discos)", cap); return -1; }
    int xi = x_valida(destino, vol, -1, err, cap);                     /* SOMA_421_MINERO: otro disco interno */
    if (xi == -2) return -1;
    if (xi >= 0) goto interno;
    const char *resto; int u = unid_ruta(destino, &resto);
    if (u >= 0 && u != UNID_MODELOS && !unid_activa(u)) { cpy(err, "esa unidad no esta disponible ahora (puede estar bloqueada o sin enchufar): minero destinos", cap); return -1; }
    if (u < 0 || u == UNID_MODELOS) { cpy(err, "el destino tiene que estar en el pendrive (/usuario) o en un USB externo (/usb/...): minero destinos", cap); return -1; }
interno:;                                                              /* SOMA_421_MINERO */
    struct mvol *m = &g_v[vol];
    if (m->info.tipo < MN_NTFS || m->info.tipo > MN_EXFAT) { cpy(err, m->info.aviso[0] ? m->info.aviso : "ese volumen no se puede leer", cap); return -1; }
    if (n < 1 || n > MINERO_ITEMS_MAX) { cpy(err, n < 1 ? "no hay nada que copiar" : "demasiadas cosas de una vez", cap); return -1; }
    for (int i = 0; i < n; i++) {   /* antes de crear nada en el destino, que el origen exista */
        struct mn_ent e; int r = minero_stat(vol, rutas[i], &e);
        if (r < 0) { cpy(err, mn_error(r), cap); if (n > 1) { cat(err, ": ", cap); cat(err, rutas[i], cap); } return -1; }
    }
    if (!J.items) J.items = kmalloc(MINERO_ITEMS_MAX * MN_RUTA);
    if (!J.items) { cpy(err, "sin memoria", cap); return -1; }
    if (mkdir_p(destino)) { cpy(err, "no se pudo crear la carpeta de destino", cap); return -1; }
    /* la copia abre su propio volumen: no comparte buferes con quien explora */
    if (xi >= 0 && x_prepara(xi, destino, err, cap)) return -1;        /* SOMA_421_MINERO */
    for (uint32_t k = 0; k < sizeof J.c; k++) ((uint8_t *)&J.c)[k] = 0;
    J.p = m->p;
    J.v = kmalloc(sizeof *J.v);
    if (!J.log) J.log = kmalloc(LOG_CAP);
    J.c.buf_tam = 256u * 1024u; J.c.buf = kmalloc(J.c.buf_tam); J.c.vbuf = kmalloc(J.c.buf_tam);
    if (xi >= 0 && (!J.v || !J.log || !J.c.buf || !J.c.vbuf)) x_fin();   /* SOMA_421_MINERO */
    if (!J.v || !J.log || !J.c.buf || !J.c.vbuf) { cpy(err, "sin memoria", cap); if (J.v) kfree(J.v); J.v = 0; if (J.c.buf) kfree(J.c.buf); if (J.c.vbuf) kfree(J.c.vbuf); J.c.buf = J.c.vbuf = 0; return -1; }
    struct mn_io io = { lee_parte, &J.p, J.p.n, al, li };
    int r = mn_abre(J.v, &io);
    if (r && xi >= 0) x_fin();                                         /* SOMA_421_MINERO */
    if (r) { cpy(err, mn_error(r), cap); kfree(J.v); J.v = 0; kfree(J.c.buf); kfree(J.c.vbuf); J.c.buf = J.c.vbuf = 0; return -1; }
    for (int i = 0; i < n; i++) cpy(J.items + (uint32_t)i * MN_RUTA, rutas[i][0] ? rutas[i] : "/", MN_RUTA);
    J.n_items = n; cpy(J.ruta, item(0), sizeof J.ruta); cpy(J.destino, destino, sizeof J.destino); cpy(J.vol, m->info.id, sizeof J.vol);
    uint32_t k = sl(J.destino); while (k > 1 && J.destino[k - 1] == '/') J.destino[--k] = 0;
    J.d.u = J.destino; J.d.mkdir = d_mkdir; J.d.existe = d_existe; J.d.escribe = d_escribe; J.d.lee = d_lee; J.d.libre = d_libre; J.d.borra = d_borra;
    J.d.fecha = d_fecha;                                               /* SOMA_419_MINERO: con la fecha del original */
    if (xi >= 0) x_pon(&J.d);                                          /* SOMA_421_MINERO */
    if (xi >= 0 && XN.ntfs) n_pon(&J.d);                               /* SOMA_429_MINERO */
    J.c.v = J.v; J.c.d = &J.d; cpy(J.c.destino, J.destino, sizeof J.c.destino); J.c.verificar = 1;
    J.c.log = J.log; J.c.log_cap = LOG_CAP; J.c.log_n = 0; J.log[0] = 0;
    J.informe[0] = 0; J.resultado = 0; J.t0 = timer_get_uptime_ms(); J.t1 = 0;
    J.estado = MINERO_CONTANDO;
    if (!thread_create("minero_copia", hilo_copia, 0)) {
        if (xi >= 0) x_fin();                                          /* SOMA_421_MINERO */
        J.estado = MINERO_LIBRE; mn_cierra(J.v); kfree(J.v); J.v = 0; kfree(J.c.buf); kfree(J.c.vbuf); J.c.buf = J.c.vbuf = 0;
        cpy(err, "no se pudo crear el hilo de la copia", cap); return -1;
    }
    g_ver++;
    return 0;
}
/* SOMA_423_MINERO: cortar (el origen tiene que estar desbloqueado) */
int minero_corta_varias(int vol, const char *const *rutas, int n, const char *destino, char *err, uint32_t cap)
{
    inicia();
    err[0] = 0;
    if (vol < 0 || vol >= g_nv) { cpy(err, "no conozco ese volumen (minero discos)", cap); return -1; }
    if (!minero_desbloqueado(vol)) { cpy(err, "para cortar, el disco de origen tiene que estar desbloqueado (minero desbloquea ", cap); cat(err, g_v[vol].info.id, cap); cat(err, ", o Permitir escribir en la ventana); si no, copia", cap); return -1; }
    if (g_v[vol].info.tipo == MN_NTFS) { cpy(err, "cortar de un disco con NTFS todav\303\255a no se puede (no se borra nada de Windows): copia", cap); return -1; }   /* SOMA_429_MINERO */
    for (int i = 0; i < n; i++) if (!rutas[i][0] || (rutas[i][0] == '/' && !rutas[i][1])) { cpy(err, "no se corta un volumen entero: elige carpetas o archivos", cap); return -1; }
    g_pide_cortar = 1;
    if (minero_copia_varias(vol, rutas, n, destino, err, cap)) { g_pide_cortar = 0; if (!(J.estado == MINERO_CONTANDO || J.estado == MINERO_COPIANDO)) J.cortar = 0; return -1; }
    return 0;
}
int minero_corte(char *txt, uint32_t cap)
{
    if (txt && cap) txt[0] = 0;
    if (!J.cortar) return 0;
    if (J.estado == MINERO_CONTANDO || J.estado == MINERO_COPIANDO) { if (txt) cpy(txt, "cortando: primero se copia y se comprueba", cap); return 1; }
    if (txt) cpy(txt, J.corte, cap);
    return J.corte_ok ? 1 : 2;
}
void minero_estado(struct minero_estado *e)
{
    for (uint32_t k = 0; k < sizeof *e; k++) ((uint8_t *)e)[k] = 0;
    e->estado = J.estado; e->resultado = J.resultado;
    e->bytes_total = J.c.bytes_total; e->bytes_hechos = J.c.bytes_hechos; e->ilegibles = J.c.ilegibles;
    e->arch_total = J.c.arch_total; e->arch_hechos = J.c.arch_hechos; e->errores = J.c.errores; e->parciales = J.c.parciales;
    e->saltados = J.c.saltados; e->verificados = J.c.verificados;
    e->ms = J.t0 ? (J.t1 ? J.t1 : timer_get_uptime_ms()) - J.t0 : 0;
    cpy(e->origen, J.vol, sizeof e->origen); cat(e->origen, ":", sizeof e->origen); cat(e->origen, J.ruta, sizeof e->origen);
    if (J.n_items > 1) { cat(e->origen, " y ", sizeof e->origen); num(e->origen, sizeof e->origen, (uint32_t)(J.n_items - 1)); cat(e->origen, " m\303\241s", sizeof e->origen); }
    cpy(e->actual, J.c.actual, sizeof e->actual); cpy(e->destino, J.destino, sizeof e->destino); cpy(e->informe, J.informe, sizeof e->informe);
}
void minero_cancela(void) { if (J.estado == MINERO_CONTANDO || J.estado == MINERO_COPIANDO) J.c.cancelar = 1; }
uint32_t minero_version(void) { return g_ver + (uint32_t)(J.c.bytes_hechos >> 20); }

/* ---------------------------------------------------------------- SOMA_416_MINERO: imagen de un disco o de una particion */
static struct {
    volatile int estado, resultado, fase_vista;
    struct mi_trabajo t;
    struct parte p;
    char origen[64], desc[160], img[MN_RUTA], mapa[MN_RUTA], informe[MN_RUTA], nombre[96];
    uint64_t t0, t1, tf, hf;                                           /* inicio, fin, inicio de la fase y donde estaba entonces */
} I;
int minero_imagen_activa(void) { return I.estado == MINERO_CONTANDO || I.estado == MINERO_COPIANDO; }
static int igual_txt(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static int64_t i_tam(void *u) { (void)u; uint64_t s; int d; return unid_tam(I.img, &s, &d) == 0 && !d ? (int64_t)s : -1; }
static int i_anade(void *u, const void *d, uint32_t n) { (void)u; int r = unid_anadir(I.img, d, n, 0); thread_preempt_point(); return r >= 0 ? 0 : -1; }
static int i_escribe_en(void *u, uint64_t off, const void *d, uint32_t n) { (void)u; int r = unid_pwrite(I.img, off, d, n, 0); thread_preempt_point(); return r >= 0 ? 0 : -1; }
static int64_t i_lee_img(void *u, uint64_t off, void *b, uint32_t n) { (void)u; int r = unid_leer(I.img, off, b, n); thread_preempt_point(); return r; }
static int i_guarda_mapa(void *u, const char *s, uint32_t n) { (void)u; return unid_escribir(I.mapa, s, n, 0) >= 0 ? 0 : -1; }
static int i_lee_mapa(void *u, char *s, uint32_t cap)
{
    (void)u; uint64_t n; int d;
    if (unid_tam(I.mapa, &n, &d) || d || n > cap) return -1;
    int r = unid_leer(I.mapa, 0, s, (uint32_t)n);
    return r == (int)n ? r : -1;
}
static uint64_t i_libre(void *u)
{
    (void)u; const char *resto; int x = unid_ruta(I.img, &resto);
    uint64_t l = 0, tt = 0; char et[8];
    return x >= 0 && unid_info(x, &l, &tt, et, sizeof et) == 0 ? l : 0;
}
static int i_lee(void *ctx, uint64_t lba, uint32_t n, void *buf) { return lee_parte(ctx, lba, n, buf); }
static void i_prepara(void)
{
    struct mi_trabajo *t = &I.t;
    for (uint32_t k = 0; k < sizeof *t; k++) ((uint8_t *)t)[k] = 0;
    t->lee = i_lee; t->ctx = &I.p; t->sectores = I.p.n;
    t->tam = i_tam; t->anade = i_anade; t->escribe_en = i_escribe_en; t->lee_img = i_lee_img; t->guarda_mapa = i_guarda_mapa;
    t->lee_mapa = i_lee_mapa; t->libre = i_libre; t->alloc = al; t->free = li;
}
/* que es el origen, sin depender de su nombre (sda puede ser sdb otro dia): tamano y CRC del principio y del final */
static void i_ident(char *o, uint32_t cap)
{
    uint8_t *b = kmalloc(8u * 512u);
    uint32_t c1 = 0, c2 = 0;
    if (b) {
        uint32_t k = I.p.n < 8u ? (uint32_t)I.p.n : 8u;
        c1 = lee_parte(&I.p, 0, k, b) == 0 ? mn_crc32(0, b, k * 512u) : 1u;
        c2 = lee_parte(&I.p, I.p.n - k, k, b) == 0 ? mn_crc32(0, b, k * 512u) : 1u;
        kfree(b);
    }
    char h[9], g[9]; static const char x[] = "0123456789abcdef";
    for (int i = 0; i < 8; i++) { h[i] = x[(c1 >> (28 - 4 * i)) & 15u]; g[i] = x[(c2 >> (28 - 4 * i)) & 15u]; }
    h[8] = g[8] = 0;
    o[0] = 0; num(o, cap, I.p.n); cat(o, " sectores, principio ", cap); cat(o, h, cap); cat(o, ", final ", cap); cat(o, g, cap);
}
static void i_informe(void)
{
    static char s[8192];
    struct mi_trabajo *t = &I.t;
    struct rtc_time h; hora_local(&h);
    s[0] = 0;
    cat(s, "El Minero (SOMA) - imagen de disco\r\n", sizeof s);
    cat(s, "Fecha: ", sizeof s); num(s, sizeof s, h.year); cat(s, "-", sizeof s); num2(s, sizeof s, h.month); cat(s, "-", sizeof s); num2(s, sizeof s, h.day);
    cat(s, " ", sizeof s); num2(s, sizeof s, h.hour); cat(s, ":", sizeof s); num2(s, sizeof s, h.min); cat(s, "\r\n", sizeof s);
    cat(s, "Origen: ", sizeof s); cat(s, I.desc, sizeof s); cat(s, "\r\n", sizeof s);
    cat(s, "Imagen: ", sizeof s); cat(s, I.img, sizeof s); cat(s, " (", sizeof s); tam(s, sizeof s, I.p.n * 512u); cat(s, ", copia exacta sector a sector)\r\n", sizeof s);
    cat(s, "Resultado: ", sizeof s);
    if (!I.resultado) cat(s, "terminada", sizeof s);
    else { cat(s, "parada: ", sizeof s); cat(s, mi_error(I.resultado), sizeof s); cat(s, ". Para seguir, pide otra vez la imagen de este disco a la misma carpeta (el mapa guarda por donde iba).", sizeof s); }
    cat(s, "\r\n", sizeof s);
    if (!I.resultado) {
        char hx[65]; mi_hex(t->sha, 32, hx);
        cat(s, "SHA-256 de la imagen: ", sizeof s); cat(s, hx, sizeof s); cat(s, "\r\n", sizeof s);
        cat(s, t->sha_igual == 1 ? "Comprobada: la imagen leida otra vez del destino es igual a lo que se leyo del disco.\r\n" :
               t->sha_igual == 0 ? "ATENCION: la imagen leida otra vez del destino NO es igual a lo que se leyo del disco: el destino falla.\r\n" :
               "La imagen se ha leido entera otra vez del destino (no se puede comparar con el disco: hubo sectores ilegibles o se corto a medias).\r\n", sizeof s);
    }
    cat(s, "Sectores ilegibles: ", sizeof s); num(s, sizeof s, t->ilegibles); cat(s, t->ilegibles ? " (en la imagen quedan a ceros):\r\n" : "\r\n", sizeof s);
    uint32_t vistos = 0;
    for (uint32_t i = 0; i < t->nr && vistos < 100; i++) if (t->r[i].n && t->r[i].estado == MI_ILEGIBLE) {
        cat(s, "  sector ", sizeof s); num(s, sizeof s, t->r[i].lba);
        if (t->r[i].n > 1) { cat(s, " a ", sizeof s); num(s, sizeof s, t->r[i].lba + t->r[i].n - 1); }
        cat(s, "\r\n", sizeof s); vistos++;
    }
    if (vistos == 100) cat(s, "  (y mas: estan todos en el .mapa)\r\n", sizeof s);
    cat(s, "\r\nPara devolverla: la de un disco entero, en SOMA con Discos > Grabar imagen (escribe desde el principio del disco). "
           "Una partici\303\263n sola, por ahora desde Linux: dd if=\"", sizeof s); cat(s, I.nombre, sizeof s);
    cat(s, "\" of=/dev/... bs=1M (con cuidado: borra lo que haya).\r\nPara comprobarla en otro equipo: sha256sum -c \"", sizeof s); cat(s, I.nombre, sizeof s); cat(s, ".sha256\"\r\n", sizeof s);
    (void)unid_escribir(I.informe, s, sl(s), 0);
    if (!I.resultado) {
        char hs[300], hx[65]; mi_hex(t->sha, 32, hx);
        hs[0] = 0; cat(hs, hx, sizeof hs); cat(hs, "  ", sizeof hs); cat(hs, I.nombre, sizeof hs); cat(hs, "\n", sizeof hs);
        char r2[MN_RUTA]; cpy(r2, I.img, sizeof r2); cat(r2, ".sha256", sizeof r2);
        (void)unid_escribir(r2, hs, sl(hs), 0);
    }
}
static void hilo_imagen(void *arg)
{
    (void)arg;
    int r;
    I.estado = MINERO_COPIANDO; g_ver++;
    I.fase_vista = I.t.fase; I.tf = timer_get_uptime_ms(); I.hf = I.t.hecho;
    while ((r = mi_paso(&I.t)) == 0) {
        if (I.t.fase != I.fase_vista) { I.fase_vista = I.t.fase; I.tf = timer_get_uptime_ms(); I.hf = I.t.hecho; g_ver++; }
        thread_preempt_point();
    }
    I.resultado = r == 1 ? 0 : r;
    I.t1 = timer_get_uptime_ms();
    i_informe();
    mi_libera(&I.t);
    I.estado = r == 1 ? MINERO_HECHO : MINERO_PARADO; g_ver++;
    thread_exit();
}
int minero_imagen(const char *fuente, const char *destino, char *err, uint32_t cap, char *aviso, uint32_t acap)
{
    inicia();
    err[0] = 0; if (aviso && acap) aviso[0] = 0;
    if (minero_imagen_activa()) { cpy(err, "ya se est\303\241 haciendo una imagen (minero estado)", cap); return -1; }
    if (J.estado == MINERO_CONTANDO || J.estado == MINERO_COPIANDO) { cpy(err, "hay una copia en marcha: espera a que termine", cap); return -1; }
    if (minero_borrados_activo()) { cpy(err, "se estan buscando o recuperando borrados: espera a que termine", cap); return -1; }   /* SOMA_417_MINERO */
    if (minero_clon_activo()) { cpy(err, "se esta restaurando o clonando un disco: espera a que termine", cap); return -1; }   /* SOMA_427_MINERO */
    const char *resto; int u = unid_ruta(destino, &resto);
    if (u >= 0 && u != UNID_MODELOS && !unid_activa(u)) { cpy(err, "esa unidad no esta disponible ahora: minero destinos", cap); return -1; }
    if (u < 0 || u == UNID_MODELOS) { cpy(err, "la imagen tiene que ir al pendrive (/usuario) o a un USB externo (/usb/...): minero destinos", cap); return -1; }
    /* el origen: un volumen de la lista, o un disco entero (que no sea el del sistema) */
    if (!g_nv) (void)minero_volumenes();
    int v = minero_busca(fuente);
    if (v >= 0) {
        const struct minero_vol *x = &g_v[v].info;
        I.p = g_v[v].p; cpy(I.origen, x->id, sizeof I.origen);
        I.desc[0] = 0; cat(I.desc, x->id, sizeof I.desc); cat(I.desc, " (", sizeof I.desc); cat(I.desc, x->tipo ? mn_tipo_nombre(x->tipo) : "?", sizeof I.desc);
        if (x->etiqueta[0]) { cat(I.desc, " \"", sizeof I.desc); cat(I.desc, x->etiqueta, sizeof I.desc); cat(I.desc, "\"", sizeof I.desc); }
        cat(I.desc, ") del disco ", sizeof I.desc); cat(I.desc, x->disco, sizeof I.desc); cat(I.desc, " (", sizeof I.desc); cat(I.desc, x->driver, sizeof I.desc); cat(I.desc, ")", sizeof I.desc);
    } else {
        int nd = discos_lista(), d = -1;
        for (int i = 0; i < nd; i++) { const struct disco_info *di = discos_info(i); if (di && igual_txt(di->nombre, fuente)) d = i; }
        if (d < 0) { cpy(err, "no conozco ese disco ni ese volumen (minero discos)", cap); return -1; }
        const struct disco_info *di = discos_info(d);
        if (di->sistema) { cpy(err, "es el disco del sistema (o el pendrive de SOMA): de ese no se hace imagen aqu\303\255", cap); return -1; }
        I.p.dev = di->dev; I.p.lba = 0; I.p.n = di->sectores; cpy(I.origen, di->nombre, sizeof I.origen);
        I.desc[0] = 0; cat(I.desc, "el disco entero ", sizeof I.desc); cat(I.desc, di->nombre, sizeof I.desc); cat(I.desc, " (", sizeof I.desc); cat(I.desc, di->driver, sizeof I.desc); cat(I.desc, ")", sizeof I.desc);
    }
    if (I.p.n < 8) { cpy(err, "ese origen est\303\241 vac\303\255o", cap); return -1; }
    if (mkdir_p(destino)) { cpy(err, "no se pudo crear la carpeta de destino", cap); return -1; }
    char ident[128]; i_ident(ident, sizeof ident);
    char base[MN_RUTA]; cpy(base, destino, sizeof base);
    { uint32_t k = sl(base); while (k > 1 && base[k - 1] == '/') base[--k] = 0; }
    int r = -1, nuevo = 1;
    for (int k = 1; k < 100; k++) {
        I.nombre[0] = 0; cat(I.nombre, I.origen, sizeof I.nombre);
        if (k > 1) { cat(I.nombre, " (", sizeof I.nombre); num(I.nombre, sizeof I.nombre, (uint64_t)k); cat(I.nombre, ")", sizeof I.nombre); }
        cat(I.nombre, ".img", sizeof I.nombre);
        cpy(I.img, base, sizeof I.img); cat(I.img, "/", sizeof I.img); cat(I.img, I.nombre, sizeof I.img);
        cpy(I.mapa, I.img, sizeof I.mapa); cat(I.mapa, ".mapa", sizeof I.mapa);
        cpy(I.informe, I.img, sizeof I.informe); cat(I.informe, ".txt", sizeof I.informe);
        uint64_t s; int dd;
        int hay_img = unid_tam(I.img, &s, &dd) == 0, hay_mapa = unid_tam(I.mapa, &s, &dd) == 0;
        if (hay_img && !hay_mapa) continue;                            /* otra imagen (o un archivo) con ese nombre */
        i_prepara(); cpy(I.t.ident, ident, sizeof I.t.ident);
        r = mi_empieza(&I.t);
        if (r == 0 && I.t.fase == MI_FASE_HECHA) { mi_libera(&I.t); continue; }   /* esa ya esta terminada: otra nueva */
        if (r == MI_E_MAPA) { mi_libera(&I.t); continue; }            /* el mapa es de otro disco */
        nuevo = !I.t.seguida;
        break;
    }
    if (r) { cpy(err, r == -1 ? "no hay un nombre libre para la imagen" : mi_error(r), cap); mi_libera(&I.t); return -1; }
    if (aviso && acap) {
        if (nuevo) { cpy(aviso, "Imagen nueva: ", acap); cat(aviso, I.img, acap); }
        else { cpy(aviso, "Se sigue la imagen que estaba a medias: ", acap); cat(aviso, I.img, acap); }
    }
    I.resultado = 0; I.t0 = timer_get_uptime_ms(); I.t1 = 0; I.estado = MINERO_CONTANDO; g_ultimo = 2;
    if (!thread_create("minero_imagen", hilo_imagen, 0)) { mi_libera(&I.t); I.estado = MINERO_LIBRE; cpy(err, "no se pudo crear el hilo", cap); return -1; }
    g_ver++;
    return 0;
}
void minero_imagen_cancela(void) { if (minero_imagen_activa()) I.t.cancelar = 1; }
int minero_ultimo(void) { return g_ultimo; }
void minero_imagen_estado(struct minero_img_estado *e)
{
    for (uint32_t k = 0; k < sizeof *e; k++) ((uint8_t *)e)[k] = 0;
    e->estado = I.estado; e->resultado = I.resultado; e->fase = I.t.fase; e->seguida = I.t.seguida; e->sha_igual = I.t.sha_igual;
    e->sectores = I.p.n; e->hecho = I.t.hecho; e->fase_total = I.t.fase == MI_FASE_COPIA || I.t.fase == MI_FASE_COMPRUEBA ? I.p.n : I.t.fase_total;
    e->pendientes = I.t.pendientes; e->ilegibles = I.t.ilegibles;
    uint64_t ahora = I.t1 ? I.t1 : timer_get_uptime_ms();
    e->ms = I.t0 ? ahora - I.t0 : 0;
    e->fase_ms = I.tf && ahora > I.tf ? ahora - I.tf : 0; e->fase_hecho = I.t.hecho >= I.hf ? I.t.hecho - I.hf : 0;
    cpy(e->origen, I.desc, sizeof e->origen); cpy(e->img, I.img, sizeof e->img); cpy(e->informe, I.informe, sizeof e->informe);
    if (I.estado == MINERO_HECHO) mi_hex(I.t.sha, 32, e->sha);
}
static void i_estado_txt(char *l, uint32_t cap)
{
    struct minero_img_estado e; minero_imagen_estado(&e);
    static const char *const est[] = { "ninguna", "preparando", "en marcha", "terminada", "parada" };
    static const char *const fas[] = { "", "1 de 3: copiando del disco", "2 de 3: rescatando sectores malos", "3 de 3: comprobando la imagen", "hecha" };
    cat(l, "Imagen: ", cap); cat(l, est[e.estado], cap);
    if (e.estado == MINERO_LIBRE) { cat(l, "\n", cap); return; }
    cat(l, " (", cap); cat(l, e.origen, cap); cat(l, " -> ", cap); cat(l, e.img, cap); cat(l, ")\n", cap);
    if (e.estado == MINERO_COPIANDO || e.estado == MINERO_CONTANDO) {
        cat(l, "  fase ", cap); cat(l, fas[e.fase >= 1 && e.fase <= 4 ? e.fase : 0], cap); cat(l, ": ", cap);
        tam(l, cap, e.hecho * 512u); cat(l, " de ", cap); tam(l, cap, e.fase_total * 512u);
        if (e.fase_ms > 1000u) { cat(l, ", ", cap); tam(l, cap, e.fase_hecho * 512u * 1000u / e.fase_ms); cat(l, "/s", cap); }
        cat(l, "\n", cap);
    }
    cat(l, "  sectores malos: pendientes ", cap); num(l, cap, e.pendientes); cat(l, ", ilegibles ", cap); num(l, cap, e.ilegibles); cat(l, "\n", cap);
    if (e.estado == MINERO_HECHO) {
        cat(l, "  SHA-256: ", cap); cat(l, e.sha, cap);
        cat(l, e.sha_igual == 1 ? " (comprobada: igual a lo leido)\n" : e.sha_igual == 0 ? " (ATENCION: distinta de lo leido)\n" : " (no se puede comparar: hubo sectores malos)\n", cap);
    }
    if (e.estado == MINERO_PARADO) { cat(l, "  motivo: ", cap); cat(l, mi_error(e.resultado), cap); cat(l, "\n", cap); }
    if (e.estado == MINERO_HECHO || e.estado == MINERO_PARADO) { cat(l, "  informe: ", cap); cat(l, e.informe, cap); cat(l, "\n", cap); }
}

/* ---------------------------------------------------------------- SOMA_417_MINERO: archivos borrados */
static struct {
    volatile int estado, resultado, que;                               /* MINERO_*; que: 1 = buscar, 2 = recuperar */
    volatile int cancelar;
    char vol[24], destino[MN_RUTA], filtro[128], informe[MN_RUTA];
    struct parte p; struct mn_io io;
    struct mr_lista l; int lista_ok;                                   /* lo encontrado (de R.vol) */
    struct mr_rec r; struct mn_dest d;
    uint32_t tipos;                                                    /* SOMA_418_MINERO: que = 3, buscar por firmas */
    uint8_t *elige;
    uint64_t t0, t1;
} R;
static int g_pide_libre, g_firmas_libre;                              /* SOMA_425_MINERO: buscar por firmas solo en lo libre */
int minero_borrados_activo(void) { return R.estado == MINERO_CONTANDO || R.estado == MINERO_COPIANDO; }
static int r_lee(void *ctx, uint64_t lba, uint32_t n, void *buf) { return lee_parte(ctx, lba, n, buf); }
static int coincide(const char *ruta, const char *f)                   /* el filtro: un trozo de la ruta, sin mirar mayusculas */
{
    if (!f || !f[0]) return 1;
    for (const char *s = ruta; *s; s++) {
        uint32_t k = 0;
        while (f[k] && s[k]) { char a = s[k], b = f[k]; if (a >= 'A' && a <= 'Z') a = (char)(a + 32); if (b >= 'A' && b <= 'Z') b = (char)(b + 32); if (a != b) break; k++; }
        if (!f[k]) return 1;
    }
    return 0;
}
/* SOMA_425_MINERO: por firmas, solo en lo libre del volumen (donde quedan los borrados) */
static int firmas_libre(void)
{
    struct mn_vol *v = kmalloc(sizeof *v); struct ml_mapa *m = kmalloc(sizeof *m);
    int r = v && m ? 0 : MN_E_NOMEM;
    if (!r) r = mn_abre(v, &R.io);
    if (!r) {
        r = ml_abre(m, v);
        if (!r) { r = mf_busca_libre(&R.io, &R.l, R.tipos, ml_siguiente, m); ml_cierra(m); }
        mn_cierra(v);
    }
    if (v) kfree(v);
    if (m) kfree(m);
    return r;
}
static void hilo_borrados(void *arg)
{
    (void)arg;
    int r;
    if (R.que == 3) {                                                  /* SOMA_418_MINERO: por firmas */
        mr_libera(&R.l);
        R.l.alloc = al; R.l.free = li; R.l.cancelar = &R.cancelar; R.l.buenos = R.l.dudosos = R.l.perdidos = R.l.demasiados = 0;
        if (g_firmas_libre) r = firmas_libre(); else                     /* SOMA_425_MINERO */
        r = mf_busca(&R.io, &R.l, R.tipos);
        R.lista_ok = r >= 0;
        R.resultado = r < 0 ? r : 0;
    } else
    if (R.que == 1) {
        mr_libera(&R.l);
        R.l.alloc = al; R.l.free = li; R.l.cancelar = &R.cancelar; R.l.buenos = R.l.dudosos = R.l.perdidos = R.l.demasiados = 0;
        r = mr_busca(&R.io, &R.l);
        R.lista_ok = r >= 0;
        R.resultado = r < 0 ? r : 0;
    } else {
        R.r.buf_tam = 256u * 1024u; R.r.buf = kmalloc(R.r.buf_tam); R.r.vbuf = kmalloc(R.r.buf_tam);
        R.r.log_cap = LOG_CAP; R.r.log = kmalloc(R.r.log_cap);
        if (!R.r.buf || !R.r.vbuf || !R.r.log) r = MN_E_NOMEM;
        else { R.r.log[0] = 0; R.r.log_n = 0; r = mr_recupera(&R.io, &R.l, R.elige, &R.r); }
        R.resultado = r;
        /* el informe */
        static char cab[1024];
        struct rtc_time h; hora_local(&h);
        cab[0] = 0;
        cat(cab, "El Minero (SOMA) - archivos borrados recuperados\r\n", sizeof cab);
        cat(cab, "Fecha: ", sizeof cab); num(cab, sizeof cab, h.year); cat(cab, "-", sizeof cab); num2(cab, sizeof cab, h.month); cat(cab, "-", sizeof cab); num2(cab, sizeof cab, h.day);
        cat(cab, " ", sizeof cab); num2(cab, sizeof cab, h.hour); cat(cab, ":", sizeof cab); num2(cab, sizeof cab, h.min); cat(cab, "\r\n", sizeof cab);
        cat(cab, "Origen: ", sizeof cab); cat(cab, R.vol, sizeof cab); if (R.filtro[0]) { cat(cab, " (solo los que tienen \"", sizeof cab); cat(cab, R.filtro, sizeof cab); cat(cab, "\")", sizeof cab); }
        cat(cab, "\r\nDestino: ", sizeof cab); cat(cab, R.destino, sizeof cab);
        cat(cab, "\r\nResultado: ", sizeof cab); cat(cab, r ? mn_error(r) : "terminada", sizeof cab);
        cat(cab, "\r\nRecuperados: ", sizeof cab); num(cab, sizeof cab, R.r.hechos); cat(cab, " de ", sizeof cab); num(cab, sizeof cab, R.r.total);
        cat(cab, " (comprobados ", sizeof cab); num(cab, sizeof cab, R.r.verificados); cat(cab, ", con errores ", sizeof cab); num(cab, sizeof cab, R.r.errores);
        cat(cab, ", con sectores ilegibles ", sizeof cab); num(cab, sizeof cab, R.r.parciales); cat(cab, ")\r\n", sizeof cab);
        cat(cab, "Los DUDOSOS pueden tener trozos de otros archivos: abrelos y mira.\r\n\r\n", sizeof cab);
        cpy(R.informe, R.destino, sizeof R.informe); cat(R.informe, "/INFORME_RECUPERADOS.txt", sizeof R.informe);
        char lib[MN_RUTA];
        if (mn_nombre_libre(&R.d, R.destino, "INFORME_RECUPERADOS.txt", lib, sizeof lib) >= 0) cpy(R.informe, lib, sizeof R.informe);
        if (R.d.escribe == x_escribe && XN.ntfs) cat(cab, "El destino es un NTFS (Windows): cuando arranques Windows, pasale chkdsk /scan (solo mira).\r\n\r\n", sizeof cab);   /* SOMA_429_MINERO */
        if (R.d.escribe == x_escribe) { if (x_escribe(0, R.informe, cab, sl(cab), 1) == 0 && R.r.log && R.r.log_n) (void)x_escribe(0, R.informe, R.r.log, R.r.log_n, 0); } else   /* SOMA_421_MINERO */
        if (d_escribe(0, R.informe, cab, sl(cab), 1) == 0 && R.r.log && R.r.log_n) (void)d_escribe(0, R.informe, R.r.log, R.r.log_n, 0);
        if (R.r.buf) kfree(R.r.buf);
        if (R.r.vbuf) kfree(R.r.vbuf);
        if (R.r.log) kfree(R.r.log);
        R.r.buf = R.r.vbuf = 0; R.r.log = 0;
        if (R.d.escribe == x_escribe) x_fin();                         /* SOMA_421_MINERO */
    }
    R.t1 = timer_get_uptime_ms();
    R.estado = R.resultado ? MINERO_PARADO : MINERO_HECHO; g_ver++;
    thread_exit();
}
static int r_ocupado(char *err, uint32_t cap)
{
    if (minero_borrados_activo()) { cpy(err, "ya se estan buscando o recuperando borrados (minero estado)", cap); return 1; }
    if (minero_imagen_activa()) { cpy(err, "se est\303\241 haciendo una imagen: espera a que termine", cap); return 1; }
    if (minero_clon_activo()) { cpy(err, "se esta restaurando o clonando un disco: espera a que termine", cap); return 1; }   /* SOMA_427_MINERO */
    if (J.estado == MINERO_CONTANDO || J.estado == MINERO_COPIANDO) { cpy(err, "hay una copia en marcha: espera a que termine", cap); return 1; }
    return 0;
}
/* busca los borrados de un volumen (en su hilo) */
int minero_borrados_busca(int vol, char *err, uint32_t cap)
{
    inicia();
    if (r_ocupado(err, cap)) return -1;
    if (vol < 0 || vol >= g_nv) { cpy(err, "no conozco ese volumen (minero discos)", cap); return -1; }
    const struct minero_vol *x = &g_v[vol].info;
    if (x->tipo != MN_NTFS && x->tipo != MN_FAT && x->tipo != MN_EXFAT) {
        cpy(err, x->tipo == MN_EXT ? "en ext4 los borrados no se pueden recuperar as\303\255 (al borrar se pierde donde estaban): queda la b\303\272squeda por firmas" :
                 x->aviso[0] ? x->aviso : "en este volumen no se pueden buscar borrados", cap);
        return -1;
    }
    cpy(R.vol, x->id, sizeof R.vol); R.p = g_v[vol].p;
    R.io.read = r_lee; R.io.ctx = &R.p; R.io.sectores = R.p.n; R.io.alloc = al; R.io.free = li;
    R.lista_ok = 0; R.cancelar = 0; R.que = 1; R.resultado = 0; R.t0 = timer_get_uptime_ms(); R.t1 = 0; R.estado = MINERO_CONTANDO; g_ultimo = 3;
    if (!thread_create("minero_borrados", hilo_borrados, 0)) { R.estado = MINERO_LIBRE; cpy(err, "no se pudo crear el hilo", cap); return -1; }
    g_ver++;
    return 0;
}
/* recupera los de la ultima busqueda (elige: uno por encontrado; 0 = los que casan con el filtro y no estan perdidos) */
int minero_borrados_recupera(const uint8_t *elige, const char *filtro, const char *destino, char *err, uint32_t cap)
{
    inicia();
    if (r_ocupado(err, cap)) return -1;
    if (!R.lista_ok) { cpy(err, "primero hay que buscar los borrados (minero borrados <volumen>)", cap); return -1; }
    int odev = -1;                                                     /* SOMA_421_MINERO: otro disco interno, pero no el de origen */
    for (int i = 0; i < g_nv; i++) if (igual_id(g_v[i].info.id, R.vol) || igual_id(g_v[i].info.disco, R.vol)) odev = g_v[i].info.dev;
    int xi = x_valida(destino, -1, odev, err, cap);
    if (xi == -2) return -1;
    if (xi >= 0) goto interno;
    const char *resto; int u = unid_ruta(destino, &resto);
    if (u >= 0 && u != UNID_MODELOS && !unid_activa(u)) { cpy(err, "esa unidad no esta disponible ahora: minero destinos", cap); return -1; }
    if (u < 0 || u == UNID_MODELOS) { cpy(err, "lo recuperado tiene que ir al pendrive (/usuario) o a un USB externo (/usb/...): minero destinos", cap); return -1; }
interno:;                                                              /* SOMA_421_MINERO */
    if (R.elige) kfree(R.elige);
    R.elige = kmalloc(R.l.n ? R.l.n : 1);
    if (!R.elige) { cpy(err, "sin memoria", cap); return -1; }
    uint32_t n = 0;
    for (uint32_t i = 0; i < R.l.n; i++) {
        R.elige[i] = (uint8_t)(elige ? elige[i] : coincide(mr_ruta(&R.l, i), filtro) && R.l.it[i].estado != MR_PERDIDO);
        n += R.elige[i] && R.l.it[i].estado != MR_PERDIDO;
    }
    if (!n) { cpy(err, "no hay nada que recuperar con eso", cap); return -1; }
    cpy(R.filtro, filtro ? filtro : "", sizeof R.filtro);
    cpy(R.destino, destino, sizeof R.destino);
    { uint32_t k = sl(R.destino); while (k > 1 && R.destino[k - 1] == '/') R.destino[--k] = 0; }
    if (mkdir_p(R.destino)) { cpy(err, "no se pudo crear la carpeta de destino", cap); return -1; }
    if (xi >= 0 && x_prepara(xi, R.destino, err, cap)) return -1;      /* SOMA_421_MINERO */
    for (uint32_t k = 0; k < sizeof R.r; k++) ((uint8_t *)&R.r)[k] = 0;
    R.d.u = R.destino; R.d.mkdir = d_mkdir; R.d.existe = d_existe; R.d.escribe = d_escribe; R.d.lee = d_lee; R.d.libre = d_libre; R.d.borra = d_borra;
    R.d.fecha = d_fecha;                                               /* SOMA_419_MINERO */
    if (xi >= 0) x_pon(&R.d);                                          /* SOMA_421_MINERO */
    if (xi >= 0 && XN.ntfs) n_pon(&R.d);                               /* SOMA_429_MINERO */
    R.r.d = &R.d; cpy(R.r.destino, R.destino, sizeof R.r.destino);
    R.cancelar = 0; R.que = 2; R.resultado = 0; R.t0 = timer_get_uptime_ms(); R.t1 = 0; R.estado = MINERO_COPIANDO; g_ultimo = 3;
    if (xi >= 0) { if (!thread_create("minero_recupera", hilo_borrados, 0)) { x_fin(); R.estado = MINERO_LIBRE; cpy(err, "no se pudo crear el hilo", cap); return -1; } } else   /* SOMA_421_MINERO */
    if (!thread_create("minero_recupera", hilo_borrados, 0)) { R.estado = MINERO_LIBRE; cpy(err, "no se pudo crear el hilo", cap); return -1; }
    g_ver++;
    return 0;
}
void minero_borrados_cancela(void) { if (minero_borrados_activo()) { R.cancelar = 1; R.r.cancelar = 1; } }
const struct mr_lista *minero_borrados_lista(char *vol, uint32_t cap) { if (vol) cpy(vol, R.vol, cap); return R.lista_ok && !minero_borrados_activo() ? &R.l : 0; }
void minero_borrados_estado(struct minero_rec_estado *e)
{
    for (uint32_t k = 0; k < sizeof *e; k++) ((uint8_t *)e)[k] = 0;
    e->estado = R.estado; e->resultado = R.resultado; e->que = R.que;
    e->vistos = R.l.vistos; e->total = R.l.total; e->encontrados = R.l.n; e->buenos = R.l.buenos; e->dudosos = R.l.dudosos; e->perdidos = R.l.perdidos;
    e->hechos = R.r.hechos; e->a_recuperar = R.r.total; e->bytes_hechos = R.r.bytes_hechos; e->bytes_total = R.r.bytes_total;
    e->errores = R.r.errores; e->verificados = R.r.verificados; e->parciales = R.r.parciales;
    uint64_t ahora = R.t1 ? R.t1 : timer_get_uptime_ms(); e->ms = R.t0 ? ahora - R.t0 : 0;
    cpy(e->vol, R.vol, sizeof e->vol); cpy(e->destino, R.destino, sizeof e->destino); cpy(e->informe, R.informe, sizeof e->informe); cpy(e->actual, R.r.actual, sizeof e->actual);
}
static void r_estado_txt(char *l, uint32_t cap)
{
    struct minero_rec_estado e; minero_borrados_estado(&e);
    if (e.que == 3) {                                                  /* SOMA_418_MINERO */
        cat(l, "Firmas en ", cap); cat(l, e.vol, cap); cat(l, ": ", cap);
        if (g_firmas_libre) cat(l, "(solo en lo libre) ", cap);          /* SOMA_425_MINERO */
        if (e.estado == MINERO_CONTANDO) { cat(l, "buscando", cap); if (e.total) { cat(l, " (", cap); num(l, cap, e.vistos * 100u / e.total); cat(l, " %)", cap); } cat(l, ", ", cap); num(l, cap, e.encontrados); cat(l, " encontrados\n", cap); return; }
        if (e.estado == MINERO_PARADO) { cat(l, "parada: ", cap); cat(l, mn_error(e.resultado), cap); cat(l, " (", cap); num(l, cap, e.encontrados); cat(l, " encontrados hasta ahi)\n", cap); return; }
        num(l, cap, e.encontrados); cat(l, " encontrados (enteros ", cap); num(l, cap, e.buenos); cat(l, ", dudosos ", cap); num(l, cap, e.dudosos); cat(l, ")\n", cap);
        return;
    }
    if (e.que == 1) {
        cat(l, "Borrados en ", cap); cat(l, e.vol, cap); cat(l, ": ", cap);
        if (e.estado == MINERO_CONTANDO) { cat(l, "buscando", cap); if (e.total) { cat(l, " (", cap); num(l, cap, e.vistos * 100u / e.total); cat(l, " %)", cap); } cat(l, ", ", cap); num(l, cap, e.encontrados); cat(l, " encontrados\n", cap); return; }
        if (e.estado == MINERO_PARADO) { cat(l, "parada: ", cap); cat(l, mn_error(e.resultado), cap); cat(l, "\n", cap); return; }
        num(l, cap, e.encontrados); cat(l, " encontrados (buenos ", cap); num(l, cap, e.buenos); cat(l, ", dudosos ", cap); num(l, cap, e.dudosos);
        cat(l, ", perdidos ", cap); num(l, cap, e.perdidos); cat(l, "). Para verlos: minero borrados ", cap); cat(l, e.vol, cap); cat(l, "\n", cap);
        return;
    }
    cat(l, "Recuperar de ", cap); cat(l, e.vol, cap); cat(l, " a ", cap); cat(l, e.destino, cap); cat(l, ": ", cap);
    cat(l, e.estado == MINERO_COPIANDO ? "en marcha" : e.estado == MINERO_HECHO ? "terminado" : "parado", cap); cat(l, "\n  ", cap);
    num(l, cap, e.hechos); cat(l, " de ", cap); num(l, cap, e.a_recuperar); cat(l, " archivos, ", cap); tam(l, cap, e.bytes_hechos); cat(l, " de ", cap); tam(l, cap, e.bytes_total);
    cat(l, "\n  comprobados ", cap); num(l, cap, e.verificados); cat(l, ", errores ", cap); num(l, cap, e.errores); cat(l, ", con sectores ilegibles ", cap); num(l, cap, e.parciales); cat(l, "\n", cap);
    if (e.estado == MINERO_PARADO) { cat(l, "  motivo: ", cap); cat(l, mn_error(e.resultado), cap); cat(l, "\n", cap); }
    if (e.estado != MINERO_COPIANDO) { cat(l, "  informe: ", cap); cat(l, e.informe, cap); cat(l, "\n", cap); }
}

static void put(char *o, uint32_t max, uint32_t *p, const char *s);   /* SOMA_418_MINERO: esta mas abajo, con la orden */
/* SOMA_418_MINERO: buscar por firmas en un volumen o en un disco entero (que no sea el del sistema) */
int minero_firmas_busca(const char *fuente, const char *tipos, char *err, uint32_t cap)
{
    inicia();
    if (r_ocupado(err, cap)) return -1;
    uint32_t tp = mf_tipos(tipos);
    g_firmas_libre = g_pide_libre; g_pide_libre = 0;                   /* SOMA_425_MINERO */
    if (!tp) { cpy(err, "no conozco alguno de esos tipos (jpg, png, gif, bmp, pdf, zip, docx, xlsx, odt, mp4, mov, fotos, documentos, videos)", cap); return -1; }
    if (!g_nv) (void)minero_volumenes();
    int v = minero_busca(fuente);
    if (v >= 0) { R.p = g_v[v].p; cpy(R.vol, g_v[v].info.id, sizeof R.vol); }
    else {
        int nd = discos_lista(), d = -1;
        for (int i = 0; i < nd; i++) { const struct disco_info *di = discos_info(i); if (di && igual_txt(di->nombre, fuente)) d = i; }
        if (d < 0) { cpy(err, "no conozco ese disco ni ese volumen (minero discos)", cap); return -1; }
        const struct disco_info *di = discos_info(d);
        if (di->sistema) { cpy(err, "es el disco del sistema (o el pendrive de SOMA)", cap); return -1; }
        R.p.dev = di->dev; R.p.lba = 0; R.p.n = di->sectores; cpy(R.vol, di->nombre, sizeof R.vol);
    }
    R.io.read = r_lee; R.io.ctx = &R.p; R.io.sectores = R.p.n; R.io.alloc = al; R.io.free = li;
    R.tipos = tp; R.lista_ok = 0; R.cancelar = 0; R.que = 3; R.resultado = 0; R.t0 = timer_get_uptime_ms(); R.t1 = 0; R.estado = MINERO_CONTANDO; g_ultimo = 3;
    if (!thread_create("minero_firmas", hilo_borrados, 0)) { R.estado = MINERO_LIBRE; cpy(err, "no se pudo crear el hilo", cap); return -1; }
    g_ver++;
    return 0;
}
/* SOMA_425_MINERO: buscar por firmas solo en lo libre de un volumen (no de un disco entero) */
int minero_firmas_libre(const char *fuente, const char *tipos, char *err, uint32_t cap)
{
    inicia();
    if (!g_nv) (void)minero_volumenes();
    int v = minero_busca(fuente);
    if (v < 0) { cpy(err, "solo en lo libre hace falta un volumen (como sda1), no el disco entero: su sistema de archivos dice que est\303\241 libre", cap); return -1; }
    int t = g_v[v].info.tipo;
    if (t < MN_NTFS || t > MN_EXFAT) { cpy(err, "ese volumen no se puede leer: busca en todo (sin libre)", cap); return -1; }
    g_pide_libre = 1;
    int r = minero_firmas_busca(fuente, tipos, err, cap);
    g_pide_libre = 0;
    return r;
}
/* ---------------------------------------------------------------- SOMA_427_MINERO: restaurar una imagen y clonar
 * Con el mismo motor que la imagen (minero_img.c): el destino es un disco o una particion en vez de un archivo. Fase 1, copiar
 * (lo que no se lee del origen, a ceros, y se apunta); fase 2, rescatar esos sectores uno a uno; fase 3, leer el destino entero y
 * comparar su SHA-256 con el de lo leido. Lo que haya en el destino se pierde: hace falta confirmarlo con su nombre. Nunca el
 * disco del sistema, ni encima del origen, ni en el USB donde esta la imagen. Si se corta, se empieza de nuevo (no hay mapa). */
static struct {
    volatile int estado, resultado, que;                               /* que: 1 restaurar, 2 clonar */
    struct mi_trabajo t;
    struct parte src, dst;
    char img[MN_RUTA], desc[200], destino[48], sha_img[65];             /* sha_img: el del .sha256 de la imagen ("" si no hay) */
    uint64_t escrito, t0, t1;
    int img_igual;                                                     /* 1 la imagen sigue igual que cuando se hizo, 0 no, -1 no se sabe */
} K;
int minero_clon_activo(void) { return K.estado == MINERO_CONTANDO || K.estado == MINERO_COPIANDO; }
static int k_lee_img(void *ctx, uint64_t lba, uint32_t n, void *buf) { (void)ctx; int r = unid_leer(K.img, lba * 512u, buf, n * 512u); thread_preempt_point(); return r == (int)(n * 512u) ? 0 : -1; }
static int k_lee_src(void *ctx, uint64_t lba, uint32_t n, void *buf) { return lee_parte(ctx, lba, n, buf); }
static int k_esc(uint64_t off, const void *d, uint32_t n)
{
    if ((off | n) & 511u) return -1;
    uint64_t lba = off / 512u; uint32_t s = n / 512u;
    if (lba >= K.dst.n || s > K.dst.n - lba) return -1;                  /* nunca fuera del destino */
    kmutex_lock(&g_io);
    int r = blk_write(K.dst.dev, K.dst.lba + lba, s, d);
    kmutex_unlock(&g_io);
    thread_preempt_point();
    return r == 0 ? 0 : -1;
}
static int64_t k_tam(void *u) { (void)u; return -1; }
static int k_anade(void *u, const void *d, uint32_t n) { (void)u; int r = k_esc(K.escrito, d, n); if (!r) K.escrito += n; return r; }
static int k_escribe_en(void *u, uint64_t off, const void *d, uint32_t n) { (void)u; return k_esc(off, d, n); }
static int64_t k_lee_dst(void *u, uint64_t off, void *b, uint32_t n) { (void)u; return lee_parte(&K.dst, off / 512u, n / 512u, b) == 0 ? (int64_t)n : -1; }
static int k_guarda_mapa(void *u, const char *s, uint32_t n) { (void)u; (void)s; (void)n; return 0; }
static int k_lee_mapa(void *u, char *s, uint32_t cap) { (void)u; (void)s; (void)cap; return -1; }
static void hilo_clon(void *arg)
{
    (void)arg;
    int r;
    K.estado = MINERO_COPIANDO; g_ver++;
    while ((r = mi_paso(&K.t)) == 0) thread_preempt_point();
    K.resultado = r == 1 ? 0 : r;
    if (r == 1 && K.que == 1 && K.sha_img[0]) {                          /* la imagen, igual que cuando se hizo? */
        uint8_t s1[32]; struct sha256_ctx c = K.t.sha1; sha256_final(&c, s1); char hx[65]; mi_hex(s1, 32, hx);
        K.img_igual = igual_txt(hx, K.sha_img);
    }
    K.t1 = timer_get_uptime_ms();
    mi_libera(&K.t);
    (void)discos_lista(); (void)minero_volumenes();                     /* la tabla de particiones puede haber cambiado */
    K.estado = r == 1 ? MINERO_HECHO : MINERO_PARADO; g_ver++;
    thread_exit();
}
/* el destino: un volumen o un disco entero; *dev y el tramo */
static int k_destino(const char *id, struct parte *p, char *desc, uint32_t dcap, int *es_usb, char *err, uint32_t cap)
{
    if (!g_nv) (void)minero_volumenes();
    int v = minero_busca(id);
    if (v >= 0) {
        const struct minero_vol *x = &g_v[v].info;
        *p = g_v[v].p; *es_usb = x->driver[0] == 'u' && x->driver[1] == 's' && x->driver[2] == 'b';
        desc[0] = 0; cat(desc, x->id, dcap); cat(desc, " (", dcap); cat(desc, x->tipo ? mn_tipo_nombre(x->tipo) : "sin formato conocido", dcap);
        if (x->etiqueta[0]) { cat(desc, " \"", dcap); cat(desc, x->etiqueta, dcap); cat(desc, "\"", dcap); }
        cat(desc, ", ", dcap); tam(desc, dcap, x->n * 512u); cat(desc, ")", dcap);
        return 0;
    }
    int nd = discos_lista();
    for (int i = 0; i < nd; i++) {
        const struct disco_info *di = discos_info(i);
        if (!di || !igual_txt(di->nombre, id)) continue;
        if (di->sistema) { cpy(err, "es el disco del sistema (o el pendrive de SOMA): ahi no se escribe", cap); return -1; }
        p->dev = di->dev; p->lba = 0; p->n = di->sectores;
        *es_usb = di->driver && di->driver[0] == 'u' && di->driver[1] == 's' && di->driver[2] == 'b';
        desc[0] = 0; cat(desc, "el disco entero ", dcap); cat(desc, di->nombre, dcap); cat(desc, " (", dcap); tam(desc, dcap, di->sectores * 512u); cat(desc, ")", dcap);
        return 0;
    }
    cpy(err, "no conozco ese disco ni ese volumen de destino (minero discos)", cap);
    return -1;
}
/* que: 1 restaurar (origen = ruta de la imagen), 2 clonar (origen = disco o volumen). confirma: el nombre del destino otra vez */
int minero_clona(int que, const char *origen, const char *destino, const char *confirma, char *err, uint32_t cap)
{
    inicia();
    err[0] = 0;
    if (minero_clon_activo()) { cpy(err, "ya se esta restaurando o clonando (minero estado)", cap); return -1; }
    if (minero_imagen_activa() || minero_borrados_activo() || J.estado == MINERO_CONTANDO || J.estado == MINERO_COPIANDO) { cpy(err, "hay otro trabajo en marcha (minero estado): espera a que termine", cap); return -1; }
    for (uint32_t k = 0; k < sizeof K.t; k++) ((uint8_t *)&K.t)[k] = 0;
    char ddesc[160]; int dusb = 0;
    if (k_destino(destino, &K.dst, ddesc, sizeof ddesc, &dusb, err, cap)) return -1;
    uint64_t sectores;
    if (que == 1) {
        uint64_t b; int dir;
        if (unid_tam(origen, &b, &dir) || dir) { cpy(err, "no encuentro esa imagen (tiene que estar en el pendrive o en un USB: /usuario/... o /usb/...)", cap); return -1; }
        if (!b || b & 511u) { cpy(err, "eso no parece una imagen de disco (su tama\303\261o no es de sectores enteros)", cap); return -1; }
        if (origen[0] == '/' && origen[1] == 'u' && origen[2] == 's' && origen[3] == 'b' && dusb) { cpy(err, "el destino es un USB y la imagen esta en un USB: por si es el mismo, no se deja (copia antes la imagen al pendrive)", cap); return -1; }
        sectores = b / 512u;
        cpy(K.img, origen, sizeof K.img);
        K.desc[0] = 0; cat(K.desc, origen, sizeof K.desc);
        K.sha_img[0] = 0; K.img_igual = -1;
        char sh[MN_RUTA]; cpy(sh, origen, sizeof sh); cat(sh, ".sha256", sizeof sh);
        char lin[96];
        if (unid_leer(sh, 0, lin, 64) == 64) { for (int i = 0; i < 64; i++) K.sha_img[i] = lin[i]; K.sha_img[64] = 0; }
        K.t.lee = k_lee_img; K.t.ctx = 0;
    } else {
        char sdesc[160]; int susb = 0;
        if (k_destino(origen, &K.src, sdesc, sizeof sdesc, &susb, err, cap)) return -1;
        if (K.src.dev == K.dst.dev && K.src.lba < K.dst.lba + K.dst.n && K.dst.lba < K.src.lba + K.src.n) { cpy(err, "el destino se pisa con el origen: elige otro disco o partici\303\263n", cap); return -1; }
        sectores = K.src.n;
        cpy(K.desc, sdesc, sizeof K.desc);
        K.t.lee = k_lee_src; K.t.ctx = &K.src;
    }
    if (sectores > K.dst.n) { cpy(err, "no cabe: el destino es m\303\241s peque\303\261o que el origen", cap); return -1; }
    if (!confirma || !igual_txt(confirma, destino)) {                    /* sin confirmar: se dice lo que se va a perder */
        cpy(err, "CUIDADO: se borra todo lo que hay en ", cap); cat(err, ddesc, cap); cat(err, ". Para hacerlo, repite el nombre del destino al final: ", cap); cat(err, destino, cap);
        return -2;
    }
    if (blk_desbloquea(K.dst.dev) != 0) { cpy(err, "ese disco no admite escritura", cap); return -1; }
    cpy(K.destino, destino, sizeof K.destino);
    K.t.sectores = sectores; K.t.u = &K; K.t.tam = k_tam; K.t.anade = k_anade; K.t.escribe_en = k_escribe_en; K.t.lee_img = k_lee_dst;
    K.t.guarda_mapa = k_guarda_mapa; K.t.lee_mapa = k_lee_mapa; K.t.alloc = al; K.t.free = li;
    K.escrito = 0; K.que = que;
    int r = mi_empieza(&K.t);
    if (r) { cpy(err, mi_error(r), cap); mi_libera(&K.t); return -1; }
    K.resultado = 0; K.t0 = timer_get_uptime_ms(); K.t1 = 0; K.estado = MINERO_CONTANDO; g_ultimo = 4;
    if (!thread_create("minero_clon", hilo_clon, 0)) { mi_libera(&K.t); K.estado = MINERO_LIBRE; cpy(err, "no se pudo crear el hilo", cap); return -1; }
    g_ver++;
    return 0;
}
void minero_clon_cancela(void) { if (minero_clon_activo()) K.t.cancelar = 1; }
void minero_clon_estado(struct minero_clon_estado *e)
{
    for (uint32_t k = 0; k < sizeof *e; k++) ((uint8_t *)e)[k] = 0;
    e->estado = K.estado; e->resultado = K.resultado; e->que = K.que; e->fase = K.t.fase; e->sha_igual = K.t.sha_igual; e->img_igual = K.img_igual;
    e->sectores = K.t.sectores; e->hecho = K.t.hecho; e->pendientes = K.t.pendientes; e->ilegibles = K.t.ilegibles;
    e->fase_total = K.t.fase == MI_FASE_RESCATE ? K.t.fase_total : K.t.sectores;
    uint64_t ahora = K.t1 ? K.t1 : timer_get_uptime_ms(); e->ms = K.t0 ? ahora - K.t0 : 0;
    cpy(e->origen, K.desc, sizeof e->origen); cpy(e->destino, K.destino, sizeof e->destino);
}
static void k_estado_txt(char *l, uint32_t cap)
{
    struct minero_clon_estado e; minero_clon_estado(&e);
    static const char *const est[] = { "nada", "preparando", "en marcha", "terminado", "parado" };
    static const char *const fas[] = { "", "1 de 3: copiando", "2 de 3: rescatando sectores malos", "3 de 3: comprobando el destino", "hecho" };
    cat(l, e.que == 1 ? "Restaurar: " : "Clonar: ", cap); cat(l, est[e.estado], cap);
    cat(l, " (", cap); cat(l, e.origen, cap); cat(l, " -> ", cap); cat(l, e.destino, cap); cat(l, ")\n", cap);
    if (e.estado == MINERO_COPIANDO || e.estado == MINERO_CONTANDO) {
        cat(l, "  fase ", cap); cat(l, fas[e.fase >= 1 && e.fase <= 4 ? e.fase : 0], cap); cat(l, ": ", cap);
        tam(l, cap, e.hecho * 512u); cat(l, " de ", cap); tam(l, cap, e.fase_total * 512u);
        if (e.ms > 1000u) { cat(l, ", ", cap); tam(l, cap, e.hecho * 512u * 1000u / e.ms); cat(l, "/s", cap); }
        cat(l, "\n", cap); return;
    }
    if (e.estado == MINERO_PARADO) { cat(l, "  motivo: ", cap); cat(l, mi_error(e.resultado), cap); cat(l, ". Lo que habia en el destino ya no esta entero.\n", cap); return; }
    cat(l, "  ", cap); tam(l, cap, e.sectores * 512u); cat(l, " escritos; ", cap);
    if (e.sha_igual == 1) cat(l, "comprobado: el destino es igual, byte a byte (SHA-256)", cap);
    else if (e.ilegibles) { cat(l, "con ", cap); num(l, cap, e.ilegibles); cat(l, " sectores ilegibles en el origen (a ceros en el destino)", cap); }
    else cat(l, "NO coincide al leerlo otra vez: el destino puede estar fallando", cap);
    if (e.que == 1) cat(l, e.img_igual == 1 ? "; la imagen estaba igual que cuando se hizo" : e.img_igual == 0 ? "; OJO: la imagen ya no es igual que cuando se hizo (su .sha256 no cuadra)" : "", cap);
    cat(l, "\n", cap);
}
static void r_lista_txt(char *out, uint32_t max, uint32_t *p, const char *filtro)
{
    uint32_t vistos = 0;
    for (uint32_t i = 0; i < R.l.n && vistos < 300; i++) {
        if (!coincide(mr_ruta(&R.l, i), filtro)) continue;
        const struct mr_item *x = &R.l.it[i];
        char t[MN_RUTA + 80]; t[0] = 0;
        cat(t, x->estado == MR_BUENO ? "  bueno    " : x->estado == MR_DUDOSO ? "  dudoso   " : "  perdido  ", sizeof t);
        char s[24]; s[0] = 0; tam(s, sizeof s, x->tam); for (uint32_t k = sl(s); k < 10; k++) cat(s, " ", sizeof s);
        cat(t, s, sizeof t); cat(t, " ", sizeof t); cat(t, mr_ruta(&R.l, i), sizeof t); cat(t, "\n", sizeof t);
        put(out, max, p, t); vistos++;
    }
    if (vistos == 300) put(out, max, p, "  (hay mas: pon un trozo del nombre, como jpg, para filtrar)\n");
}

/* ---------------------------------------------------------------- la orden */
static void put(char *o, uint32_t max, uint32_t *p, const char *s) { while (s && *s && *p + 1 < max) o[(*p)++] = *s++; if (max) o[*p < max ? *p : max - 1] = 0; }
/* palabras con comillas: "Mis documentos" cuenta como una */
static int palabras(const char *s, char w[][MN_RUTA], int max)
{
    int n = 0;
    while (*s && n < max) {
        while (*s == ' ') s++;
        if (!*s) break;
        uint32_t k = 0; int q = 0;                                     /* las comillas pueden ir en medio: sda1:"/Mis fotos" */
        while (*s && (q || *s != ' ')) { if (*s == '"') q = !q; else if (k + 1 < MN_RUTA) w[n][k++] = *s; s++; }
        w[n][k] = 0; n++;
    }
    return n;
}
/* "sda1:/ruta" o "sda1 /ruta" */
static int vol_ruta(char w[][MN_RUTA], int nw, int i, char *ruta, int *usadas)
{
    char *dp = w[i]; while (*dp && *dp != ':') dp++;
    *usadas = 1;
    if (*dp == ':') { *dp = 0; cpy(ruta, dp[1] ? dp + 1 : "/", MN_RUTA); }
    else if (i + 1 < nw && w[i + 1][0] == '/') { cpy(ruta, w[i + 1], MN_RUTA); *usadas = 2; }
    else cpy(ruta, "/", MN_RUTA);
    if (!g_nv) (void)minero_volumenes();
    return minero_busca(w[i]);
}
struct ls_u { char *o; uint32_t max, *p; int n, ocultos; };
static int ls_f(void *uu, const struct mn_ent *e)
{
    struct ls_u *U = uu;
    if ((e->oculto || e->sistema) && !U->ocultos) return 0;
    char l[MN_NOMBRE + 80]; l[0] = 0;
    cat(l, "  ", sizeof l); fecha(l, sizeof l, e->mtime); cat(l, "  ", sizeof l);
    char t[24]; t[0] = 0;
    if (e->carpeta) cpy(t, "<carpeta>", sizeof t); else if (e->enlace) cpy(t, "<enlace>", sizeof t); else tam(t, sizeof t, e->tam);
    for (uint32_t k = sl(t); k < 11u; k++) cat(l, " ", sizeof l);
    cat(l, t, sizeof l); cat(l, "  ", sizeof l); cat(l, e->nombre, sizeof l); cat(l, e->carpeta ? "/\n" : "\n", sizeof l);
    put(U->o, U->max, U->p, l);
    U->n++;
    return *U->p + 200 >= U->max;
}
int minero_cmd(const char *args, char *out, uint32_t max)
{
    inicia();
    uint32_t p = 0; out[0] = 0;
    static char w[4][MN_RUTA];
    int nw = palabras(args ? args : "", w, 4);
    const char *o = nw ? w[0] : "";
    if (!nw || !sl(o) || (o[0] == 'd' && o[1] == 'i')) {                 /* discos */
        int n = minero_volumenes();
        if (!n) put(out, max, &p, "No hay discos internos que explorar (el del sistema y el pendrive de SOMA no se muestran).\n");
        for (int i = 0; i < n; i++) {
            const struct minero_vol *x = &g_v[i].info; char l[300]; l[0] = 0;
            cat(l, "  ", sizeof l); cat(l, x->id, sizeof l);
            for (uint32_t k = sl(x->id); k < 9u; k++) cat(l, " ", sizeof l);
            cat(l, x->tipo ? mn_tipo_nombre(x->tipo) : "?", sizeof l);
            for (uint32_t k = sl(x->tipo ? mn_tipo_nombre(x->tipo) : "?"); k < 7u; k++) cat(l, " ", sizeof l);
            char t[24]; t[0] = 0; tam(t, sizeof t, x->total); for (uint32_t k = sl(t); k < 9u; k++) cat(l, " ", sizeof l); cat(l, t, sizeof l);
            if (x->etiqueta[0]) { cat(l, "  \"", sizeof l); cat(l, x->etiqueta, sizeof l); cat(l, "\"", sizeof l); }
            cat(l, "  (", sizeof l); cat(l, x->disco, sizeof l); cat(l, ", ", sizeof l); cat(l, x->driver, sizeof l); cat(l, ")", sizeof l);
            if (x->aviso[0]) { cat(l, "\n           AVISO: ", sizeof l); cat(l, x->aviso, sizeof l); }
            if (x->tipo == MN_EXFAT && x->driver[0] == 'u' && x->driver[1] == 's' && x->driver[2] == 'b') cat(l, "\n           (USB externo: tambien sirve de destino, mira minero destinos)", sizeof l);
            if (minero_desbloqueado(i)) cat(l, "\n           (desbloqueado: El Minero puede escribir aqui; minero bloquea para quitarlo)", sizeof l);   /* SOMA_421_MINERO */
            cat(l, "\n", sizeof l); put(out, max, &p, l);
        }
        if (n) put(out, max, &p, "Uso: minero ls <volumen>[:/ruta] | minero cp <volumen>:<ruta> <destino> | minero estado | minero cancelar | minero destinos\n");
        if (n) put(out, max, &p, "     minero desbloquea|bloquea <volumen> | minero corta <volumen>:<ruta> <destino>   (escribir en un disco interno con ext4)\n");   /* SOMA_423_MINERO */
        if (n) put(out, max, &p, "     (desbloquear tambien vale para NTFS, de Windows: ahi solo se copia, no se corta)\n");   /* SOMA_429_MINERO */
        return 1;
    }
    if (o[0] == 'v' && o[1] == 'e') {                                    /* SOMA_415_MINERO: minero ventana */
        extern void gui_open_minero(void);
        gui_open_minero();                                               /* arranca el escritorio si hace falta */
        put(out, max, &p, "El Minero abierto.\n"); return 1;
    }
    if (o[0] == 'f' && o[1] == 'i') {                                    /* SOMA_418_MINERO: minero firmas <volumen|disco> [tipos] */
        if (nw < 2) put(out, max, &p, "Tipos (SOMA_424): jpg png gif bmp tif raw cr2 nef arw dng psd webp | pdf zip docx xlsx odt doc xls ppt msg sqlite 7z | mp4 mov avi mkv webm | mp3 wav ogg opus\n");   /* SOMA_424_MINERO */
        if (nw < 2) { put(out, max, &p, "Uso: minero firmas <volumen|disco> [tipos]   (tipos: jpg,png,gif,bmp,pdf,zip,docx,xlsx,odt,mp4,mov, o fotos, documentos, videos)\n"); return 1; }
        char err[300];
        if (minero_borrados_activo() && R.que == 3) { char l[400]; l[0] = 0; r_estado_txt(l, sizeof l); put(out, max, &p, l); return 1; }
        if (R.lista_ok && R.que == 3 && igual_txt(R.vol, w[1]) && nw < 3) {
            char l[400]; l[0] = 0; r_estado_txt(l, sizeof l); put(out, max, &p, l);
            r_lista_txt(out, max, &p, "");
            put(out, max, &p, "Para recuperarlos: minero recupera "); put(out, max, &p, w[1]); put(out, max, &p, " <carpeta del pendrive o del USB> [jpg, pdf...]\n");
            return 1;
        }
        if (nw >= 3 && igual_txt(w[nw - 1], "libre")) {                 /* SOMA_425_MINERO: minero firmas sda1 [tipos] libre */
            if (minero_firmas_libre(w[1], nw >= 4 ? w[2] : "", err, sizeof err)) { put(out, max, &p, "minero: "); put(out, max, &p, err); put(out, max, &p, "\n"); return 1; }
            put(out, max, &p, "Buscando por firmas solo en lo libre de "); put(out, max, &p, w[1]); put(out, max, &p, " (donde quedan los borrados; minero estado; al terminar, minero firmas "); put(out, max, &p, w[1]); put(out, max, &p, " para verlos).\n");
            return 1;
        }
        if (minero_firmas_busca(w[1], nw >= 3 ? w[2] : "", err, sizeof err)) { put(out, max, &p, "minero: "); put(out, max, &p, err); put(out, max, &p, "\n"); return 1; }
        put(out, max, &p, "Buscando por firmas en segundo plano: se lee todo el disco (minero estado; al terminar, minero firmas "); put(out, max, &p, w[1]); put(out, max, &p, " para verlos).\n");
        return 1;
    }
    if (o[0] == 'b' && o[1] == 'o') {                                    /* SOMA_417_MINERO: minero borrados <volumen> [filtro] [-r] */
        if (nw < 2) { put(out, max, &p, "Uso: minero borrados <volumen> [trozo del nombre] [-r]   (busca los archivos borrados; -r vuelve a buscar)\n"); return 1; }
        char err[240]; int v = minero_busca(w[1]);
        int otra = nw >= 3 && w[nw - 1][0] == '-' && w[nw - 1][1] == 'r';
        const char *filtro = nw >= 3 && !(nw == 3 && otra) ? w[2] : "";
        if (v < 0) { put(out, max, &p, "minero: no conozco ese volumen (minero discos)\n"); return 1; }
        if (minero_borrados_activo() && R.que == 1) { char l[400]; l[0] = 0; r_estado_txt(l, sizeof l); put(out, max, &p, l); return 1; }
        if (otra || !R.lista_ok || !igual_txt(R.vol, w[1])) {
            if (minero_borrados_busca(v, err, sizeof err)) { put(out, max, &p, "minero: "); put(out, max, &p, err); put(out, max, &p, "\n"); return 1; }
            put(out, max, &p, "Buscando los borrados en segundo plano (minero estado; cuando termine, minero borrados "); put(out, max, &p, w[1]); put(out, max, &p, " otra vez para verlos).\n");
            return 1;
        }
        char l[400]; l[0] = 0; r_estado_txt(l, sizeof l); put(out, max, &p, l);
        uint32_t vistos = 0;
        for (uint32_t i = 0; i < R.l.n && vistos < 300; i++) {
            if (!coincide(mr_ruta(&R.l, i), filtro)) continue;
            const struct mr_item *x = &R.l.it[i];
            char t[MN_RUTA + 80]; t[0] = 0;
            cat(t, x->estado == MR_BUENO ? "  bueno    " : x->estado == MR_DUDOSO ? "  dudoso   " : "  perdido  ", sizeof t);
            char s[24]; s[0] = 0; tam(s, sizeof s, x->tam); for (uint32_t k = sl(s); k < 10; k++) cat(s, " ", sizeof s);
            cat(t, s, sizeof t); cat(t, " ", sizeof t); cat(t, mr_ruta(&R.l, i), sizeof t);
            if (x->nota && x->estado != MR_BUENO) { cat(t, "   (", sizeof t); cat(t, mr_nota(x->nota), sizeof t); cat(t, ")", sizeof t); }
            cat(t, "\n", sizeof t); put(out, max, &p, t); vistos++;
        }
        if (vistos == 300) put(out, max, &p, "  (hay mas: pon un trozo del nombre para filtrar)\n");
        put(out, max, &p, "Para recuperarlos: minero recupera "); put(out, max, &p, w[1]); put(out, max, &p, " <carpeta del pendrive o del USB> [trozo del nombre]\n");
        return 1;
    }
    if (o[0] == 'r' && o[1] == 'e' && o[2] == 'c') {                     /* SOMA_417_MINERO: minero recupera <volumen> <destino> [filtro] */
        if (nw < 3) { put(out, max, &p, "Uso: minero recupera <volumen> <carpeta> [trozo del nombre]   (antes: minero borrados <volumen>)\n"); return 1; }
        char err[240];
        if (!R.lista_ok || !igual_txt(R.vol, w[1])) { put(out, max, &p, "minero: primero busca los borrados de ese volumen: minero borrados "); put(out, max, &p, w[1]); put(out, max, &p, "\n"); return 1; }
        if (minero_borrados_recupera(0, nw >= 4 ? w[3] : "", w[2], err, sizeof err)) { put(out, max, &p, "minero: "); put(out, max, &p, err); put(out, max, &p, "\n"); return 1; }
        put(out, max, &p, "Recuperando en segundo plano (minero estado). Cada archivo va a su carpeta de antes, dentro de "); put(out, max, &p, w[2]); put(out, max, &p, ".\n");
        return 1;
    }
    if (o[0] == 'i' && o[1] == 'm') {                                    /* SOMA_416_MINERO: minero imagen <volumen|disco> <carpeta> */
        if (nw < 3) { put(out, max, &p, "Uso: minero imagen <volumen|disco> <carpeta>   (por ejemplo: minero imagen sda2 /usb/RESCATE; o el disco entero: minero imagen sda /usb/RESCATE)\n"); return 1; }
        char err[200], av[300];
        if (minero_imagen(w[1], w[2], err, sizeof err, av, sizeof av)) { put(out, max, &p, "minero: "); put(out, max, &p, err); put(out, max, &p, "\n"); return 1; }
        put(out, max, &p, av); put(out, max, &p, "\nHaciendo la imagen en segundo plano (minero estado para ver como va; minero cancelar para pararla: se puede seguir despues).\n");
        return 1;
    }
    if (o[0] == 'l' && o[1] == 's') {
        int us; static char ruta[MN_RUTA];
        if (nw < 2) { put(out, max, &p, "Uso: minero ls <volumen>[:/ruta] [-a]   (por ejemplo: minero ls sda2:/Users)\n"); return 1; }
        int v = vol_ruta(w, nw, 1, ruta, &us);
        if (v < 0) { put(out, max, &p, "No conozco ese volumen (minero discos).\n"); return 1; }
        int ocultos = nw > 1 + us && w[1 + us][0] == '-' && w[1 + us][1] == 'a';
        struct ls_u U = { out, max, &p, 0, ocultos };
        put(out, max, &p, g_v[v].info.id); put(out, max, &p, ":"); put(out, max, &p, ruta); put(out, max, &p, "\n");
        int r = minero_lista(v, ruta, ls_f, &U);
        if (r < 0) { put(out, max, &p, "  "); put(out, max, &p, mn_error(r)); put(out, max, &p, "\n"); }
        else if (!U.n) put(out, max, &p, "  (vacia)\n");
        return 1;
    }
    if (o[0] == 'c' && o[1] == 'o' && o[2] == 'r') {                     /* SOMA_423_MINERO: minero corta <vol>:<ruta> <destino> */
        int us; static char ruta[MN_RUTA];
        if (nw < 3) { put(out, max, &p, "Uso: minero corta <volumen>:<ruta> <destino>   (copia, comprueba y solo entonces lo quita del origen, que tiene que estar desbloqueado)\n"); return 1; }
        if (!g_nv) (void)minero_volumenes();
        int v = vol_ruta(w, nw, 1, ruta, &us);
        if (v < 0 || 1 + us >= nw) { put(out, max, &p, "No conozco ese volumen o falta el destino.\n"); return 1; }
        char err[300]; const char *una[1] = { ruta };
        if (minero_corta_varias(v, una, 1, w[1 + us], err, sizeof err)) { put(out, max, &p, "minero: "); put(out, max, &p, err); put(out, max, &p, "\n"); return 1; }
        put(out, max, &p, "Cortando en segundo plano: primero se copia y se comprueba; solo entonces se quita del origen (minero estado).\n");
        return 1;
    }
    if (o[0] == 'c' && o[1] == 'p') {
        int us; static char ruta[MN_RUTA];
        if (nw < 3) { put(out, max, &p, "Uso: minero cp <volumen>:<ruta> <destino>   (por ejemplo: minero cp sda2:\"/Users/Ana/Mis fotos\" /usb/RESCATE)\n"); return 1; }
        int v = vol_ruta(w, nw, 1, ruta, &us);
        if (v < 0 || 1 + us >= nw) { put(out, max, &p, "No conozco ese volumen o falta el destino.\n"); return 1; }
        char err[160];
        if (minero_copia(v, ruta, w[1 + us], err, sizeof err)) { put(out, max, &p, "minero: "); put(out, max, &p, err); put(out, max, &p, "\n"); return 1; }
        put(out, max, &p, "Copiando en segundo plano (minero estado para ver como va; minero cancelar para pararla).\n");
        return 1;
    }
    if ((o[0] == 'r' && o[1] == 'e' && o[2] == 's') || (o[0] == 'c' && o[1] == 'l')) {   /* SOMA_427_MINERO: minero restaura <imagen> <destino> [destino] | clona <origen> <destino> [destino] */
        int que = o[0] == 'r' ? 1 : 2;
        if (nw < 3) { put(out, max, &p, que == 1 ? "Uso: minero restaura <imagen> <disco|volumen>   (por ejemplo: minero restaura /usb/RESCATE/sda.img sdb)\n" : "Uso: minero clona <disco|volumen> <disco|volumen>   (por ejemplo: minero clona sda sdb)\n"); return 1; }
        char err[400];
        int r = minero_clona(que, w[1], w[2], nw >= 4 ? w[3] : 0, err, sizeof err);
        if (r) { put(out, max, &p, r == -2 ? "" : "minero: "); put(out, max, &p, err); put(out, max, &p, "\n"); return 1; }
        put(out, max, &p, que == 1 ? "Restaurando en segundo plano" : "Clonando en segundo plano"); put(out, max, &p, ": al final se lee el destino entero y se compara (minero estado; minero cancelar para pararlo).\n");
        return 1;
    }
    if (o[0] == 'e' && g_ultimo == 4) { char l[900]; l[0] = 0; k_estado_txt(l, sizeof l); put(out, max, &p, l); return 1; }   /* SOMA_427_MINERO */
    if (o[0] == 'c' && o[1] == 'a' && minero_clon_activo()) { minero_clon_cancela(); put(out, max, &p, "Parando (lo que habia en el destino ya no esta entero).\n"); return 1; }   /* SOMA_427_MINERO */
    if (o[0] == 'e' && g_ultimo == 3) { char l[1200]; l[0] = 0; r_estado_txt(l, sizeof l); put(out, max, &p, l); return 1; }   /* SOMA_417_MINERO */
    if (o[0] == 'e' && g_ultimo == 2) { char l[1200]; l[0] = 0; i_estado_txt(l, sizeof l); put(out, max, &p, l); return 1; }   /* SOMA_416_MINERO */
    if (o[0] == 'e') {
        struct minero_estado e; minero_estado(&e);
        static const char *const est[] = { "sin copias", "contando", "copiando", "terminada", "parada" };
        char l[900]; l[0] = 0;
        cat(l, "Copia: ", sizeof l); cat(l, est[e.estado], sizeof l);
        if (e.estado != MINERO_LIBRE) {
            cat(l, " (", sizeof l); cat(l, e.origen, sizeof l); cat(l, " -> ", sizeof l); cat(l, e.destino, sizeof l); cat(l, ")\n  ", sizeof l);
            num(l, sizeof l, e.arch_hechos); cat(l, " de ", sizeof l); num(l, sizeof l, e.arch_total); cat(l, " archivos, ", sizeof l);
            tam(l, sizeof l, e.bytes_hechos); cat(l, " de ", sizeof l); tam(l, sizeof l, e.bytes_total);
            if (e.ms > 1000u) { cat(l, ", ", sizeof l); tam(l, sizeof l, e.bytes_hechos * 1000u / e.ms); cat(l, "/s", sizeof l); }
            cat(l, "\n  verificados ", sizeof l); num(l, sizeof l, e.verificados); cat(l, ", errores ", sizeof l); num(l, sizeof l, e.errores);
            cat(l, ", con sectores ilegibles ", sizeof l); num(l, sizeof l, e.parciales); cat(l, ", saltados ", sizeof l); num(l, sizeof l, e.saltados);
            if (e.estado == MINERO_COPIANDO && e.actual[0]) { cat(l, "\n  ahora: ", sizeof l); cat(l, e.actual, sizeof l); }
            if (e.estado == MINERO_PARADO) { cat(l, "\n  motivo: ", sizeof l); cat(l, mn_error(e.resultado), sizeof l); }
            { char ct[220]; if (minero_corte(ct, sizeof ct) && ct[0]) { cat(l, "\n  ", sizeof l); cat(l, ct, sizeof l); } }   /* SOMA_423_MINERO */
            if (e.informe[0]) { cat(l, "\n  informe: ", sizeof l); cat(l, e.informe, sizeof l); }
        }
        cat(l, "\n", sizeof l); put(out, max, &p, l);
        return 1;
    }
    if (o[0] == 'c' && o[1] == 'a' && minero_borrados_activo()) { minero_borrados_cancela(); put(out, max, &p, "Cancelando.\n"); return 1; }   /* SOMA_417_MINERO */
    if (o[0] == 'c' && o[1] == 'a' && minero_imagen_activa()) { minero_imagen_cancela(); put(out, max, &p, "Cancelando la imagen (el mapa guarda por donde iba: pidela otra vez para seguir).\n"); return 1; }   /* SOMA_416_MINERO */
    if (o[0] == 'c' && o[1] == 'a') { minero_cancela(); put(out, max, &p, "Cancelando la copia (el archivo a medias se borra).\n"); return 1; }
    if ((o[0] == 'd' && o[1] == 'e' && o[2] == 's' && o[3] == 'b') || (o[0] == 'b' && o[1] == 'l')) {   /* SOMA_421_MINERO: minero desbloquea|bloquea <vol> */
        int si = o[0] == 'd';
        if (nw < 2) { put(out, max, &p, si ? "Uso: minero desbloquea <volumen>   (permite que El Minero escriba en ese disco interno; de momento, ext4)\n" : "Uso: minero bloquea <volumen>\n"); return 1; }
        if (minero_volumenes() < 0) return 1;
        int v = minero_busca(w[1]); char err[240];
        if (v < 0) { put(out, max, &p, "minero: no conozco ese volumen (minero discos)\n"); return 1; }
        if (minero_desbloquea(v, si, err, sizeof err)) { put(out, max, &p, "minero: no se puede escribir en "); put(out, max, &p, w[1]); put(out, max, &p, ": "); put(out, max, &p, err); put(out, max, &p, "\n"); return 1; }
        if (!si) { put(out, max, &p, w[1]); put(out, max, &p, " bloqueado otra vez: solo se lee.\n"); return 1; }
        put(out, max, &p, "Desbloqueado: El Minero puede escribir en "); put(out, max, &p, w[1]);
        put(out, max, &p, ". Solo crea carpetas y archivos nuevos (no cambia ni borra lo que ya hay) y deja libre lo reservado para el sistema.\n");
        if (g_v[v].info.tipo == MN_NTFS) put(out, max, &p, "Es un NTFS (Windows): escribir ahi es nuevo en SOMA; cuando arranques Windows, pasale chkdsk /scan (solo mira).\n");   /* SOMA_429_MINERO */
        put(out, max, &p, "Para copiar ahi: minero cp <volumen>:<ruta> "); put(out, max, &p, w[1]); put(out, max, &p, ":/RESCATE   Para bloquearlo: minero bloquea "); put(out, max, &p, w[1]); put(out, max, &p, "\n");
        return 1;
    }
    if (o[0] == 'd' && o[1] == 'e') {
        static char r[8][48]; uint64_t l[8];
        int n = minero_destinos(r, l, 8);
        if (!n) put(out, max, &p, "No hay donde copiar: enchufa un USB con exFAT (o arranca SOMA desde su pendrive, que tiene /usuario).\n");
        for (int i = 0; i < n; i++) { char t[100]; t[0] = 0; cat(t, "  ", sizeof t); cat(t, r[i], sizeof t); cat(t, "  (", sizeof t); tam(t, sizeof t, l[i]); cat(t, " libres)\n", sizeof t); put(out, max, &p, t); }
        for (int i = 0; i < g_nv; i++) if (minero_desbloqueado(i)) {   /* SOMA_421_MINERO */
            char t[160]; t[0] = 0; cat(t, "  ", sizeof t); cat(t, g_v[i].info.id, sizeof t); cat(t, ":/  (disco interno, ", sizeof t); cat(t, mn_tipo_nombre(g_v[i].info.tipo), sizeof t);
            if (g_v[i].info.libre) { cat(t, ", ", sizeof t); tam(t, sizeof t, g_v[i].info.libre); cat(t, " libres", sizeof t); }
            cat(t, ", desbloqueado)\n", sizeof t); put(out, max, &p, t);
        }
        for (int i = 0; i < g_nv; i++) if (g_v[i].info.tipo == MN_EXT && !minero_desbloqueado(i)) { put(out, max, &p, "  (los discos internos con ext4 tambien sirven: minero desbloquea <volumen>)\n"); break; }   /* SOMA_421_MINERO */
        for (int i = 0; i < g_nv; i++) if (g_v[i].info.tipo == MN_NTFS && !minero_desbloqueado(i)) { put(out, max, &p, "  (los discos internos con NTFS tambien sirven: minero desbloquea <volumen>)\n"); break; }   /* SOMA_429_MINERO */
        return 1;
    }
    put(out, max, &p, "Uso: minero [discos] | ls <volumen>[:/ruta] [-a] | cp <volumen>:<ruta> <destino> | estado | cancelar | destinos\n");
    return 1;
}
