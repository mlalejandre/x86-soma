/* SOMA_438_WIKIPEDIA: la Wikipedia en espanol sin conexion. Usa los archivos ZIM de Kiwix (la Wikipedia entera, con o sin imagenes,
 * que Kiwix rehace cada mes) guardados en /usuario/Wikipedia:
 *   - la estructura de la ZIM la lee zim.c (con limites); los clusters comprimidos (zstd) los descomprime el servicio aislado zdec y
 *     el HTML de cada articulo lo pasa a Markdown el servicio aislado leesvc (ring 3): nada de lo descargado se interpreta aqui;
 *   - las imagenes las decodifica el servicio aislado de imagenes;
 *   - la descarga va por partes (cabecera Range, 4 MiB cada vez, por el cliente HTTP aislado) y sigue donde se quedo; al acabar se
 *     abre la nueva y se borra la vieja. "Comprobar" mira en Kiwix si hay una version mas nueva;
 *   - la IA la usa sin conexion: wiki_pregunta busca el articulo y le pasa su texto al modelo para que responda con el. */
#include <stdint.h>
#include <stddef.h>
#include "wiki.h"
#include "zim.h"
#include "zstd_dec.h"
#include "mem.h"
#include "mutex.h"
#include "thread.h"
#include "idt.h"
#include "fs.h"
#include "unidades.h"
#include "hora.h"
#include "llm.h"
#include "inv_tema.h"
#include "web_img.h"
#include "web_net.h"
#if defined(__x86_64__)
#include "sandbox.h"
#endif

#define DIR "/usuario/Wikipedia"
#include "wiki_zim.h"                                          /* SOMA_494_WIKI_PENDRIVE */
#define CONF "/etc/wikipedia.conf"
#define KIWIX "https://download.kiwix.org/zim/wikipedia/"
#define MD_CAP (768u * 1024u)
#define TROZO (4u << 20)

static struct zim g_z; static int g_ok;
/* SOMA_494_WIKI_PENDRIVE: la ZIM puede venir partida (Kiwix la parte en .zimaa, .zimab... para FAT32): se lee como un solo archivo */
#define WIKI_PARTES 64
static struct { struct unid_fd fd; uint64_t base, tam; } g_pt[WIKI_PARTES]; static int g_np;
static uint8_t *g_tit;                                          /* SOMA_494: la lista por titulo (ZIM 6.3) */
static struct wiki_estado g_e; static struct wiki_art g_a;
static struct kmutex g_lk, g_zk; static int g_lk_ok;
static uint32_t cc_num = 0xFFFFFFFFu; static uint8_t *cc_buf; static uint32_t cc_n; static int cc_ext;
static char g_pide[256]; static volatile int g_pide_principal, g_hilo, g_baja, g_cancel, g_comp;
static volatile int g_pide_modo;                                /* SOMA_513_WIKI: 0 por titulo, 1 por ruta (un enlace), 2 al azar */
static volatile int g_variante;

static void ini_lk(void) { if (!g_lk_ok) { kmutex_init(&g_lk, "wiki"); kmutex_init(&g_zk, "wiki-zim"); g_lk_ok = 1; } }
void wiki_bloquea(void) { ini_lk(); kmutex_lock(&g_lk); }
void wiki_suelta(void) { kmutex_unlock(&g_lk); }
static void zk(void) { ini_lk(); kmutex_lock(&g_zk); }
static void zuk(void) { kmutex_unlock(&g_zk); }
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void scpy(char *d, const char *s, uint32_t cap) { uint32_t i = 0; if (!cap) return; while (s && s[i] && i + 1 < cap) { d[i] = s[i]; i++; } d[i] = 0; }
static void put(char *o, uint32_t cap, uint32_t *p, const char *s) { while (s && *s && *p + 1 < cap) o[(*p)++] = *s++; if (cap) o[*p < cap ? *p : cap - 1] = 0; }
static void putd(char *o, uint32_t cap, uint32_t *p, uint64_t v) { char b[24]; int k = 0; do { b[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 23); while (k) { char c[2] = { b[--k], 0 }; put(o, cap, p, c); } }
static int empieza(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }
static void ver(void) { g_e.ver++; }

/* ---------------------------------------------------------------- abrir la ZIM */
static int lee_fd(void *ctx, uint64_t off, void *b, uint32_t n)
{
    (void)ctx;
    uint8_t *o = (uint8_t *)b; uint32_t hecho = 0;
    while (hecho < n) {
        int i = 0; while (i < g_np && !(off >= g_pt[i].base && off < g_pt[i].base + g_pt[i].tam)) i++;
        if (i >= g_np) break;
        uint64_t dentro = off - g_pt[i].base, queda = g_pt[i].tam - dentro;
        uint32_t k = n - hecho; if ((uint64_t)k > queda) k = (uint32_t)queda;
        int r = unid_pread(&g_pt[i].fd, dentro, o + hecho, k);
        if (r <= 0) return hecho ? (int)hecho : r;
        hecho += (uint32_t)r; off += (uint64_t)r;
        if ((uint32_t)r < k) break;
    }
    return (int)hecho;
}
static int blob_de(const struct zim_ent *e, uint8_t **out, uint32_t *n);
static int blob_pos(const struct zim_ent *e, uint64_t *pos, uint32_t *n);
static void meta(const char *clave, char *o, uint32_t cap)
{
    o[0] = 0; uint32_t ix; struct zim_ent e;
    if (zim_busca_ruta(&g_z, 'M', clave, &ix) || zim_entrada(&g_z, ix, &e)) return;
    uint8_t *b; uint32_t n; if (blob_de(&e, &b, &n)) return;
    uint32_t k = 0; while (k < n && k + 1 < cap && b[k] >= 0x20) { o[k] = (char)b[k]; k++; }
    o[k] = 0; kfree(b);
}
static int abre_archivo(const char *ruta)
{
    zk();
    g_ok = 0; cc_num = 0xFFFFFFFFu; g_np = 0;
    int r = -1;
    uint64_t t = 0;
    {   /* SOMA_494_WIKI_PENDRIVE: entera o partida (.zimaa, .zimab... hasta que falte una) */
        uint32_t l = 0; while (ruta[l]) l++;
        int partida = l > 6 && (ruta[l - 2] | 32) == 'a' && (ruta[l - 1] | 32) == 'a' && (ruta[l - 3] | 32) == 'm' && ruta[l - 6] == '.';
        for (int k = 0; k < (partida ? WIKI_PARTES : 1); k++) {
            char rp[200]; if (partida) { if (!wz_parte(ruta, k, rp, sizeof rp)) break; } else scpy(rp, ruta, sizeof rp);
            if (unid_abrir(rp, &g_pt[g_np].fd) != 0) break;
            int64_t tp = unid_fd_tam(&g_pt[g_np].fd);
            if (tp <= 0) break;
            g_pt[g_np].base = t; g_pt[g_np].tam = (uint64_t)tp; t += (uint64_t)tp; g_np++;
        }
    }
    if (g_np > 0) {
        if (zim_abre(&g_z, lee_fd, 0, t) == ZIM_OK) {
            g_ok = 1; r = 0;
            if (g_tit) { kfree(g_tit); g_tit = 0; }
            if (g_z.sin_titulos) {                              /* SOMA_494: ZIM 6.3: la lista por titulo esta en una entrada */
                uint32_t ix; struct zim_ent et; uint8_t *d; uint32_t dn;
                static const char *const LT[] = { "listing/titleOrdered/v0", "listing/titleOrdered/v1", 0 };
                int puesta = 0;
                for (int k = 0; LT[k] && !puesta; k++) {
                    if (zim_busca_ruta(&g_z, 'X', LT[k], &ix) || zim_entrada(&g_z, ix, &et) || et.redir) continue;
                    uint64_t po; uint32_t pl;                       /* SOMA_513_WIKI: sin comprimir (lo normal): se lee del archivo a demanda */
                    if (blob_pos(&et, &po, &pl) == 0) { if (zim_pon_titulos_disco(&g_z, po, pl) == ZIM_OK) puesta = 1; continue; }
                    if (blob_de(&et, &d, &dn) == 0) {               /* comprimida: se carga (si no es enorme) */
                        if (dn <= (32u << 20) && zim_pon_titulos(&g_z, d, dn) == ZIM_OK) { g_tit = d; puesta = 1; } else kfree(d);
                    }
                }
            }
            wiki_bloquea();
            g_e.abierta = 1; g_e.tam = t; g_e.articulos = g_z.entradas;
            const char *b = ruta; for (const char *p = ruta; *p; p++) if (*p == '/') b = p + 1;
            scpy(g_e.archivo, b, sizeof g_e.archivo);
            wiki_suelta();
            char t1[96], t2[16]; meta("Title", t1, sizeof t1); meta("Date", t2, sizeof t2);
            wiki_bloquea(); scpy(g_e.titulo, t1[0] ? t1 : "Wikipedia", sizeof g_e.titulo); scpy(g_e.fecha, t2, sizeof g_e.fecha); g_e.err[0] = 0; ver(); wiki_suelta();
        }
    }
    zuk();
    return r;
}
/* SOMA_494_WIKI_PENDRIVE: los .zim de una carpeta (sin los "._" de macOS ni los archivos diminutos) */
static int lista_zims(const char *dir, struct wz_cand *c, int n, int max)
{
    enum { NMAX = 128 };
    struct exfat_dirent *d = (struct exfat_dirent *)kmalloc(NMAX * sizeof *d);
    if (!d) return n;
    int tot = 0, k = unid_listar(dir, d, NMAX, &tot);
    for (int i = 0; i < k && n < max; i++) {
        if (d[i].is_dir) continue;
        int tp = wz_tipo(d[i].name, d[i].size);
        if (!tp) continue;
        uint32_t p = 0; c[n].ruta[0] = 0; put(c[n].ruta, sizeof c[n].ruta, &p, dir); put(c[n].ruta, sizeof c[n].ruta, &p, "/"); put(c[n].ruta, sizeof c[n].ruta, &p, d[i].name);
        scpy(c[n].nombre, d[i].name, sizeof c[n].nombre); c[n].tam = d[i].size; c[n].fecha = wz_fecha(d[i].name); c[n].tipo = tp;
        n++;
    }
    kfree(d);
    return n;
}
/* donde se busca: la carpeta Wikipedia y la raiz de USUARIO y de MODELOS, y las de los pendrives o discos USB enchufados */
static int busca_zims(struct wz_cand *c, int max, char *donde, uint32_t dcap)
{
    int n = 0; uint32_t dp = 0; if (dcap) donde[0] = 0;
    for (int u = 0; u < UNID_N && n < max; u++) {
        if (!unid_activa(u)) continue;
        const char *nm = unid_nombre(u); if (!nm || !*nm) continue;
        char raiz[64], carpeta[80]; uint32_t p = 0; raiz[0] = 0; put(raiz, sizeof raiz, &p, "/"); put(raiz, sizeof raiz, &p, nm);
        p = 0; carpeta[0] = 0; put(carpeta, sizeof carpeta, &p, raiz); put(carpeta, sizeof carpeta, &p, "/Wikipedia");
        n = lista_zims(carpeta, c, n, max);
        n = lista_zims(raiz, c, n, max);
        if (dp) put(donde, dcap, &dp, ", ");
        put(donde, dcap, &dp, carpeta);
    }
    wz_ordena(c, n);
    return n;
}
void wiki_inicia(void)
{
    ini_lk();
    if (g_ok || !unid_activa(UNID_USUARIO)) return;
    (void)unid_mkdir(DIR, 0);
    enum { CMAX = 24 };
    struct wz_cand *c = (struct wz_cand *)kmalloc(CMAX * sizeof *c);
    if (!c) return;
    char donde[200]; int n = busca_zims(c, CMAX, donde, sizeof donde);
    int abierta = 0;
    for (int i = 0; i < n && !abierta; i++) if (abre_archivo(c[i].ruta) == 0) abierta = 1;
    wiki_bloquea();
    uint32_t p = 0; g_e.zim_aviso[0] = 0;
    if (!abierta && n) { put(g_e.zim_aviso, sizeof g_e.zim_aviso, &p, "Hay "); put(g_e.zim_aviso, sizeof g_e.zim_aviso, &p, c[0].nombre); put(g_e.zim_aviso, sizeof g_e.zim_aviso, &p, " pero no se puede abrir: no es un archivo ZIM o est\303\241 incompleto (\302\277se copi\303\263 entero?)."); }
    else if (!abierta) { put(g_e.zim_aviso, sizeof g_e.zim_aviso, &p, "No encuentro ning\303\272n .zim (lo busco en "); put(g_e.zim_aviso, sizeof g_e.zim_aviso, &p, donde); put(g_e.zim_aviso, sizeof g_e.zim_aviso, &p, " y en sus ra\303\255ces)."); }
    ver(); wiki_suelta();
    kfree(c);
}
void wiki_estado(struct wiki_estado *e) { wiki_bloquea(); *e = g_e; wiki_suelta(); }
/* SOMA_513_WIKI: abrir la ZIM (buscarla en los discos y leer su cabecera) en segundo plano: con la Wikipedia entera en un pendrive
 * tardaba y la ventana se quedaba congelada mientras */
static volatile int g_abre_hilo;
static void hilo_abre(void *arg) { (void)arg; wiki_inicia(); wiki_bloquea(); g_e.abriendo = 0; ver(); wiki_suelta(); g_abre_hilo = 0; }
void wiki_inicia_fondo(void)
{
    ini_lk();
    if (g_ok) return;
    if (__atomic_exchange_n(&g_abre_hilo, 1, __ATOMIC_ACQ_REL)) return;
    wiki_bloquea(); g_e.abriendo = 1; ver(); wiki_suelta();
    if (!thread_create("wiki-abre", hilo_abre, 0)) { wiki_bloquea(); g_e.abriendo = 0; wiki_suelta(); g_abre_hilo = 0; }
}
/* SOMA_513_WIKI: sugerencias en segundo plano: la ventana pide (wiki_busca_pide) y recoge (wiki_busca_lista) cuando estan; asi
 * escribir no espera a que el disco termine de leer un articulo o una imagen */
static char g_bq[200], g_bq_hecha[200], g_bres[WIKI_NSUG][128]; static int g_bn; static volatile int g_bq_pend, g_bq_hilo;
static void hilo_busca(void *arg)
{
    (void)arg;
    for (;;) {
        char q[200];
        wiki_bloquea(); if (!g_bq_pend) { g_bq_hilo = 0; wiki_suelta(); return; } scpy(q, g_bq, sizeof q); g_bq_pend = 0; wiki_suelta();
        static char t[WIKI_NSUG][128]; int n = q[0] ? wiki_busca(q, t, WIKI_NSUG) : 0;
        wiki_bloquea();
        for (int i = 0; i < n; i++) scpy(g_bres[i], t[i], 128);
        g_bn = n; scpy(g_bq_hecha, q, sizeof g_bq_hecha); ver();
        wiki_suelta();
    }
}
void wiki_busca_pide(const char *q)
{
    ini_lk();
    wiki_bloquea(); scpy(g_bq, q ? q : "", sizeof g_bq); g_bq_pend = 1;
    int lanzar = !g_bq_hilo; if (lanzar) g_bq_hilo = 1;
    wiki_suelta();
    if (lanzar && !thread_create("wiki-busca", hilo_busca, 0)) { wiki_bloquea(); g_bq_hilo = 0; wiki_suelta(); }
}
int wiki_busca_lista(char t[][128], int max, char *q, uint32_t qcap)    /* las ultimas sugerencias y para que texto eran */
{
    wiki_bloquea();
    int n = g_bn < max ? g_bn : max;
    for (int i = 0; i < n; i++) scpy(t[i], g_bres[i], 128);
    if (q) scpy(q, g_bq_hecha, qcap);
    int pend = g_bq_pend || g_bq_hilo;
    wiki_suelta();
    return pend ? -(n + 1) : n;                                         /* negativo: aun buscando (n = -r - 1) */
}
int wiki_disponible(void) { wiki_inicia(); return g_ok; }

/* ---------------------------------------------------------------- blobs (con el cluster descomprimido en cache) */
static int zstd_aislado(const uint8_t *in, uint32_t n, uint8_t **out, uint32_t *on)
{
#if defined(__x86_64__)
    struct sbx_call *c = (struct sbx_call *)kmalloc(sizeof *c);
    if (!c) return -1;
    sbx_prepare(c, SBX_ZSTD_DECODE, in, n, 0);
    c->in.arg[0] = (int32_t)(40u << 20);
    int r = -1;
    if (sbx_svc_call(SBX_SVC_ZLIB, c, 20000u) == 0 && c->out.status == 0 && c->out.val[0] > 0 && c->out.data_len == (uint64_t)c->out.val[0]) {
        uint8_t *b = (uint8_t *)kmalloc((size_t)c->out.data_len);
        if (b && sbx_copy_data(c, b, c->out.data_len) == 0) { *out = b; *on = (uint32_t)c->out.data_len; r = 0; }
        else if (b) kfree(b);
    }
    sbx_release(c); kfree(c);
    return r;
#else
    uint8_t *b = (uint8_t *)kmalloc(40u << 20);
    if (!b) return -1;
    int64_t k = zstd_descomprime(in, n, b, 40u << 20);
    if (k <= 0) { kfree(b); return -1; }
    *out = b; *on = (uint32_t)k; return 0;
#endif
}
/* SOMA_513_WIKI: donde esta en el archivo un blob de un cluster sin comprimir (para leerlo a trozos); -1 si esta comprimido */
static int blob_pos(const struct zim_ent *e, uint64_t *pos, uint32_t *n)
{
    uint64_t off; uint32_t tam; int comp, ext;
    if (zim_cluster(&g_z, e->cluster, &off, &tam, &comp, &ext) || (comp != 1 && comp != 0)) return -1;
    uint32_t w = ext ? 8 : 4; uint8_t h[16];
    if (lee_fd(0, off, h, w) != (int)w) return -1;
    uint64_t primero = 0; for (uint32_t k = 0; k < w; k++) primero |= (uint64_t)h[k] << (8 * k);
    if (primero % w || primero < w || primero > tam || (uint64_t)(e->blob + 2) * w > primero) return -1;
    uint8_t q[16]; if (lee_fd(0, off + (uint64_t)e->blob * w, q, 2 * w) != (int)(2 * w)) return -1;
    uint64_t a = 0, b = 0; for (uint32_t k = 0; k < w; k++) { a |= (uint64_t)q[k] << (8 * k); b |= (uint64_t)q[w + k] << (8 * k); }
    if (a < primero || a > b || b > tam || b - a > 0xFFFFFFF0ull) return -1;
    *pos = off + a; *n = (uint32_t)(b - a);
    return 0;
}
static int blob_de(const struct zim_ent *e, uint8_t **out, uint32_t *n)
{
    uint64_t off; uint32_t tam; int comp, ext;
    if (zim_cluster(&g_z, e->cluster, &off, &tam, &comp, &ext)) return -1;
    if (comp == 1 || comp == 0) {                                   /* sin comprimir (las imagenes): solo lo que hace falta */
        uint32_t w = ext ? 8 : 4; uint8_t h[16];
        if (lee_fd(0, off, h, w) != (int)w) return -1;
        uint64_t primero = ext ? ((uint64_t)h[0] | ((uint64_t)h[1] << 8) | ((uint64_t)h[2] << 16) | ((uint64_t)h[3] << 24) | ((uint64_t)h[4] << 32) | ((uint64_t)h[5] << 40) | ((uint64_t)h[6] << 48) | ((uint64_t)h[7] << 56))
                                   : (uint64_t)(h[0] | (h[1] << 8) | (h[2] << 16) | ((uint32_t)h[3] << 24));
        if (primero % w || primero < w || primero > tam || (uint64_t)(e->blob + 2) * w > primero) return -1;
        uint8_t q[16]; if (lee_fd(0, off + (uint64_t)e->blob * w, q, 2 * w) != (int)(2 * w)) return -1;
        uint64_t a, b;
        if (ext) { a = (uint64_t)q[0] | ((uint64_t)q[1] << 8) | ((uint64_t)q[2] << 16) | ((uint64_t)q[3] << 24) | ((uint64_t)q[4] << 32); b = (uint64_t)q[8] | ((uint64_t)q[9] << 8) | ((uint64_t)q[10] << 16) | ((uint64_t)q[11] << 24) | ((uint64_t)q[12] << 32); }
        else { a = (uint64_t)(q[0] | (q[1] << 8) | (q[2] << 16) | ((uint32_t)q[3] << 24)); b = (uint64_t)(q[4] | (q[5] << 8) | (q[6] << 16) | ((uint32_t)q[7] << 24)); }
        if (a < primero || a > b || b > tam || b - a > (48u << 20)) return -1;
        uint8_t *d = (uint8_t *)kmalloc((size_t)(b - a) + 1);
        if (!d) return -1;
        if (b > a && lee_fd(0, off + a, d, (uint32_t)(b - a)) != (int)(b - a)) { kfree(d); return -1; }
        d[b - a] = 0; *out = d; *n = (uint32_t)(b - a); return 0;
    }
    if (comp != 5) return -2;                                       /* 4 = xz: las ZIM antiguas */
    if (cc_num != e->cluster) {
        if (tam > (48u << 20)) return -1;
        uint8_t *z = (uint8_t *)kmalloc(tam);
        if (!z) return -1;
        if (lee_fd(0, off, z, tam) != (int)tam) { kfree(z); return -1; }
        uint8_t *d; uint32_t dn;
        int r = zstd_aislado(z, tam, &d, &dn); kfree(z);
        if (r) return -1;
        if (cc_buf) kfree(cc_buf);
        cc_buf = d; cc_n = dn; cc_num = e->cluster; cc_ext = ext;
    }
    uint32_t ini, lar;
    if (zim_blob(cc_buf, cc_n, cc_ext, e->blob, &ini, &lar)) return -1;
    uint8_t *d = (uint8_t *)kmalloc((size_t)lar + 1);
    if (!d) return -1;
    for (uint32_t i = 0; i < lar; i++) d[i] = cc_buf[ini + i];
    d[lar] = 0; *out = d; *n = lar;
    return 0;
}

/* ---------------------------------------------------------------- buscar y leer */
int wiki_busca(const char *q, char titulos[][128], int max)
{
    if (!wiki_disponible() || max <= 0) return 0;
    if (max > 32) max = 32;
    uint32_t ix[32]; zk(); int n = zim_busca_titulos(&g_z, q, ix, max);
    for (int i = 0; i < n; i++) { struct zim_ent e; if (zim_entrada(&g_z, ix[i], &e) == 0) scpy(titulos[i], e.titulo, 128); else titulos[i][0] = 0; }
    zuk();
    return n;
}
/* el articulo de un titulo (exacto o el primero que empieza asi), ya sin redirecciones */
static int busca_art(const char *titulo, struct zim_ent *e)
{
    uint32_t ix[8]; int n = zim_busca_titulos(&g_z, titulo, ix, 8);
    char pt[256], pq[256]; zim_pliega(titulo, pq, sizeof pq);
    int elegido = -1;
    for (int i = 0; i < n && elegido < 0; i++) { struct zim_ent t; if (zim_entrada(&g_z, ix[i], &t)) continue; zim_pliega(t.titulo, pt, sizeof pt); int k = 0; while (pt[k] && pt[k] == pq[k]) k++; if (!pt[k] && !pq[k]) elegido = i; }
    if (elegido < 0) elegido = n ? 0 : -1;
    if (elegido < 0) return -1;
    uint32_t fin;
    if (zim_resuelve(&g_z, ix[elegido], e, &fin)) return -1;
    return zim_es_articulo(&g_z, e) ? 0 : -1;
}
/* HTML -> Markdown + rutas de las imagenes (servicio aislado leesvc) */
static int a_markdown(const uint8_t *html, uint32_t n, char **md, uint32_t *mdn, char (*img)[WMD_IMG_RUTA], int *nimg, int maxi)
{
    uint32_t cap = MD_CAP + (uint32_t)maxi * WMD_IMG_RUTA + 2u;
#if defined(__x86_64__)
    if (n + 64u > SBX_IN_MAX) return -1;
    struct sbx_call *c = (struct sbx_call *)kmalloc(sizeof *c);
    if (!c) return -1;
    sbx_prepare(c, SBX_LEE_ZIMMD, html, n, 0);
    c->in.arg[0] = (int32_t)cap; c->in.arg[1] = maxi;
    int r = -1;
    if (sbx_svc_call(SBX_SVC_LEE, c, 15000u) == 0 && c->out.status == 0) {
        int32_t k = c->out.val[0], ni = c->out.val[1];
        if (k >= 0 && (uint32_t)k < MD_CAP && ni >= 0 && ni <= maxi && c->out.data_len == (uint64_t)k + 1u + (uint64_t)ni * WMD_IMG_RUTA) {
            char *b = (char *)kmalloc((size_t)c->out.data_len);
            if (b && sbx_copy_data(c, b, c->out.data_len) == 0) {
                b[k] = 0;
                for (int i = 0; i < ni; i++) { for (int q = 0; q < WMD_IMG_RUTA; q++) img[i][q] = b[k + 1 + i * WMD_IMG_RUTA + q]; img[i][WMD_IMG_RUTA - 1] = 0; }
                *md = b; *mdn = (uint32_t)k; *nimg = ni; r = 0;
            } else if (b) kfree(b);
        }
    }
    sbx_release(c); kfree(c);
    return r;
#else
    char *b = (char *)kmalloc(MD_CAP);
    if (!b) return -1;
    char t[256];
    *mdn = wmd_convierte((const char *)html, n, b, MD_CAP, img, nimg, maxi, t, sizeof t);
    *md = b; (void)cap; return 0;
#endif
}
uint32_t wiki_texto(const char *titulo, char *out, uint32_t cap, char *tit_real, uint32_t tcap)
{
    if (cap) out[0] = 0;
    if (!wiki_disponible()) return 0;
    zk();
    struct zim_ent e; uint8_t *h = 0; uint32_t hn = 0;
    if (busca_art(titulo, &e) || blob_de(&e, &h, &hn)) { zuk(); return 0; }
    zuk();
    if (tit_real) scpy(tit_real, e.titulo, tcap);
    static char img[WIKI_MAXIMG][WMD_IMG_RUTA]; char *md = 0; uint32_t mdn = 0; int ni = 0;
    int r = a_markdown(h, hn, &md, &mdn, img, &ni, 0);
    kfree(h);
    if (r) return 0;
    uint32_t p = 0;
    for (uint32_t i = 0; i < mdn && p + 1 < cap; i++) {               /* SOMA_513_WIKI: sin los enlaces: [texto](wiki:ruta) -> texto */
        if (md[i] == ']' && i + 6 < mdn && md[i + 1] == '(' && md[i + 2] == 'w' && md[i + 3] == 'i' && md[i + 4] == 'k' && md[i + 5] == 'i' && md[i + 6] == ':') {
            while (i < mdn && md[i] != ')') i++;
            continue;
        }
        if (md[i] == '[' && (i == 0 || md[i - 1] != '!')) {          /* el [ de un enlace (no el de una imagen) */
            uint32_t j = i + 1; while (j < mdn && md[j] != ']' && md[j] != '\n' && j - i < 400) j++;
            if (j + 6 < mdn && md[j] == ']' && md[j + 1] == '(' && md[j + 2] == 'w' && md[j + 3] == 'i' && md[j + 4] == 'k' && md[j + 5] == 'i' && md[j + 6] == ':') continue;
        }
        out[p++] = md[i];
    }
    out[p] = 0; kfree(md);
    return p;
}

/* el hilo que carga el articulo de la ventana (y luego sus imagenes, una a una) */
static void hilo(void *arg)
{
    (void)arg;
    for (;;) {
        char t[256]; int principal;
        int modo;
        wiki_bloquea(); scpy(t, g_pide, sizeof t); principal = g_pide_principal; modo = g_pide_modo; g_pide[0] = 0; g_pide_principal = 0; g_pide_modo = 0; wiki_suelta();
        if (!t[0] && !principal && modo != 2) {                         /* SOMA_513_WIKI: se sale con el cerrojo (si no, una peticion se perdia) */
            wiki_bloquea(); int otra = g_pide[0] || g_pide_principal || g_pide_modo == 2; if (!otra) g_hilo = 0; wiki_suelta();
            if (otra) continue;
            return;
        }
        zk();
        struct zim_ent e; uint8_t *h = 0; uint32_t hn = 0; int ok = -1;
        if (principal) { if (g_z.principal < g_z.entradas && zim_resuelve(&g_z, g_z.principal, &e, 0) == 0) ok = 0; }
        else if (modo == 1) {                                           /* SOMA_513_WIKI: un enlace del articulo (ruta ya resuelta) */
            uint32_t ix; char ns = g_z.nuevo ? 'C' : 'A', ruta[256]; scpy(ruta, t, sizeof ruta);
            if (ruta[1] == '/' && ruta[0] >= 'A' && ruta[0] <= 'Z' && !g_z.nuevo) { ns = ruta[0]; scpy(ruta, t + 2, sizeof ruta); }
            if (zim_busca_ruta(&g_z, ns, ruta, &ix) == 0 && zim_resuelve(&g_z, ix, &e, 0) == 0 && zim_es_articulo(&g_z, &e)) ok = 0;
            if (ok) { for (char *q = ruta; *q; q++) if (*q == '_') *q = ' '; ok = busca_art(ruta, &e); }
        }
        else if (modo == 2) {                                           /* SOMA_513_WIKI: un articulo al azar */
            static uint32_t azar = 0x2545F491u; azar ^= (uint32_t)timer_get_uptime_ms();
            uint32_t nt = zim_ntitulos(&g_z), ix;
            for (int intento = 0; intento < 40 && ok; intento++) {
                azar ^= azar << 13; azar ^= azar >> 17; azar ^= azar << 5;
                if (nt) { if (zim_entrada_titulo(&g_z, azar % nt, &e, &ix)) continue; }
                else { ix = azar % (g_z.entradas ? g_z.entradas : 1); if (zim_entrada(&g_z, ix, &e)) continue; }
                if (!e.redir && zim_es_articulo(&g_z, &e) && (g_z.principal >= g_z.entradas || ix != g_z.principal)) ok = 0;
            }
        }
        else ok = busca_art(t, &e);
        int br = ok ? -1 : blob_de(&e, &h, &hn);
        zuk();
        if (ok || br) {
            wiki_bloquea(); g_e.cargando = 0; scpy(g_e.err, br == -2 ? "Esta ZIM es antigua (comprimida con xz): descarga una version actual." : "No se encuentra ese articulo.", sizeof g_e.err); ver(); wiki_suelta();
            continue;
        }
        static char img[WIKI_MAXIMG][WMD_IMG_RUTA]; char *md = 0; uint32_t mdn = 0; int ni = 0;
        int r = a_markdown(h, hn, &md, &mdn, img, &ni, WIKI_MAXIMG);
        kfree(h);
        wiki_bloquea();
        if (r) { g_e.cargando = 0; scpy(g_e.err, "No se pudo leer el articulo.", sizeof g_e.err); ver(); wiki_suelta(); continue; }
        if (g_a.md) kfree(g_a.md);
        for (int i = 0; i < g_a.nimg; i++) if (g_a.img[i].px) { kfree(g_a.img[i].px); g_a.img[i].px = 0; }
        g_a.md = md; g_a.mdn = mdn; g_a.nimg = ni; scpy(g_a.titulo, e.titulo, sizeof g_a.titulo); scpy(g_a.ruta, e.ruta, sizeof g_a.ruta); g_a.ns = e.ns;
        for (int i = 0; i < ni; i++) { scpy(g_a.img[i].ruta, img[i], WMD_IMG_RUTA); g_a.img[i].estado = 0; g_a.img[i].w = g_a.img[i].h = 0; }
        g_a.ver++; g_e.cargando = 0; g_e.err[0] = 0; ver();
        wiki_suelta();
        for (int i = 0; i < ni; i++) {
            wiki_bloquea(); int otra = g_pide[0] || g_pide_principal; wiki_suelta();
            if (otra) break;                                            /* ya se ha pedido otro articulo */
            char ns, ruta[256]; uint32_t ix; struct zim_ent ei; uint8_t *d = 0; uint32_t dn = 0; int bien = -1;
            zk();
            if (zim_enlace(&g_z, e.ns, e.ruta, img[i], &ns, ruta, sizeof ruta) == 0 && zim_busca_ruta(&g_z, ns, ruta, &ix) == 0 &&
                zim_resuelve(&g_z, ix, &ei, 0) == 0 && blob_de(&ei, &d, &dn) == 0) bien = 0;
            zuk();
            struct wimg wi; wi.px = 0;
            if (!bien) { bien = (wi_is_svg(d, dn) ? wi_decode_svg(d, dn, &wi, 360, 240, 0x00202020) : wi_decode_fit(d, dn, &wi, 560, 420)) == 0 && wi.px ? 0 : -1; kfree(d); }
            wiki_bloquea();
            if (!bien) { g_a.img[i].px = (uint32_t *)kmalloc((size_t)wi.w * (size_t)wi.h * 4u); if (g_a.img[i].px) { for (int q = 0; q < wi.w * wi.h; q++) g_a.img[i].px[q] = wi.px[q]; g_a.img[i].w = wi.w; g_a.img[i].h = wi.h; g_a.img[i].estado = 1; } else g_a.img[i].estado = -1; }
            else g_a.img[i].estado = -1;
            g_a.ver++; ver();
            wiki_suelta();
            if (wi.px) wi_free(&wi);
        }
    }
    g_hilo = 0;
}
static int pide_m(const char *t, int principal, int modo)
{
    if (!wiki_disponible()) return -1;
    wiki_bloquea(); scpy(g_pide, t ? t : "", sizeof g_pide); g_pide_principal = principal; g_pide_modo = modo; g_e.cargando = 1; g_e.err[0] = 0; ver(); wiki_suelta();
    if (!__atomic_exchange_n(&g_hilo, 1, __ATOMIC_ACQ_REL) && !thread_create("wiki", hilo, 0)) { g_hilo = 0; return -1; }
    return 0;
}
static int pide(const char *t, int principal) { return pide_m(t, principal, 0); }
int wiki_abre(const char *titulo) { return pide(titulo, 0); }
/* SOMA_513_WIKI: un enlace del articulo abierto (href tal cual del HTML): se resuelve respecto a su ruta */
int wiki_abre_enlace(const char *href)
{
    if (!wiki_disponible() || !href || !href[0]) return -1;
    char ns, ruta[256], art[256]; char ans;
    wiki_bloquea(); scpy(art, g_a.ruta, sizeof art); ans = g_a.ns; wiki_suelta();
    int r = zim_enlace(&g_z, ans ? ans : (g_z.nuevo ? 'C' : 'A'), art, href, &ns, ruta, sizeof ruta);   /* solo lee g_z.nuevo: sin esperar al cerrojo del disco */
    if (r) return -1;
    return wiki_abre_ruta(ruta);
}
int wiki_abre_ruta(const char *ruta)
{
    if (!wiki_disponible()) return -1;
    return pide_m(ruta, 0, 1);
}
int wiki_abre_azar(void) { return pide_m("", 0, 2); }
int wiki_abre_principal(void) { return pide("", 1); }
const struct wiki_art *wiki_articulo(void) { return &g_a; }

/* ---------------------------------------------------------------- la IA, con la Wikipedia local */
static void tema_de(const char *q, char *o, uint32_t cap)            /* "¿quien fue Albert Einstein?" -> "Albert Einstein" */
{
    static const char *const FUERA[] = { "busca en la wikipedia", "segun la wikipedia", "según la wikipedia", "en la wikipedia", "wikipedia offline",
        "wikipedia sin conexion", "wikipedia sin conexión", "wikipedia", "que es una ", "qué es una ", "que es un ", "qué es un ", "que es el ", "qué es el ",
        "que es la ", "qué es la ", "que es ", "qué es ", "quien fue ", "quién fue ", "quien es ", "quién es ", "quienes fueron ", "háblame de ", "hablame de ",
        "cuentame sobre ", "cuéntame sobre ", "informacion sobre ", "información sobre ", "busca ", "dime ", "sobre ", "de que trata ", "de qué trata ", 0 };
    char t[300]; scpy(t, q, sizeof t);
    for (int cambio = 1; cambio; ) {
        cambio = 0;
        char *s = t; while (*s == ' ' || *s == '\xC2' || *s == '\xBF' || *s == ',' || *s == ':') s++;
        for (int i = 0; FUERA[i]; i++) {
            char pa[64], ps[64]; zim_pliega(FUERA[i], pa, sizeof pa); uint32_t l = sl(FUERA[i]);
            char cab[64]; uint32_t k = 0; while (k < l && s[k] && k + 1 < sizeof cab) { cab[k] = s[k]; k++; }
            cab[k] = 0; zim_pliega(cab, ps, sizeof ps);
            if (k == l && empieza(ps, pa) && sl(ps) == sl(pa)) { s += l; cambio = 1; break; }
        }
        if (s != t) { uint32_t i = 0; while (s[i]) { t[i] = s[i]; i++; } t[i] = 0; }
    }
    uint32_t n = sl(t);
    while (n && (t[n - 1] == '?' || t[n - 1] == '.' || t[n - 1] == ' ' || t[n - 1] == '!')) t[--n] = 0;
    scpy(o, t, cap);
}
int wiki_pregunta(const char *pregunta, char *out, uint32_t cap)
{
    uint32_t p = 0; if (cap) out[0] = 0;
    if (!wiki_disponible()) { put(out, cap, &p, "No hay ninguna Wikipedia descargada: abre la aplicaci\303\263n Wikipedia y desc\303\241rgala."); return 0; }
    char tema[256], tit[256]; tema_de(pregunta, tema, sizeof tema);
    uint32_t tcap = 9000; char *txt = (char *)kmalloc(tcap);
    if (!txt) return 0;
    uint32_t n = tema[0] ? wiki_texto(tema, txt, tcap, tit, sizeof tit) : 0;
    if (!n) {                                                             /* el modelo propone el titulo exacto */
        static const char SYS_T[] = "Responde SOLO con el titulo exacto del articulo de la Wikipedia en espanol que mejor responde a la pregunta, sin comillas ni nada mas.";
        char r[200]; r[0] = 0; llm_trace_tag("wikipedia");
        if (llm_chat_ex(SYS_T, pregunta, 0, 0, 40, r, sizeof r, 60000u) == 1) { it_sin_razonamiento(r); char *s = r; while (*s == '"' || *s == ' ' || *s == '\n') s++; uint32_t k = sl(s); while (k && (s[k - 1] == '"' || s[k - 1] == '.' || s[k - 1] == '\n' || s[k - 1] == ' ')) s[--k] = 0; if (*s) n = wiki_texto(s, txt, tcap, tit, sizeof tit); }
    }
    if (!n) { put(out, cap, &p, "No he encontrado ning\303\272n art\303\255culo sobre eso en la Wikipedia descargada."); kfree(txt); return 0; }
    static const char SYS[] = "Eres SOMA. Responde en espanol a la pregunta usando SOLO el articulo de la Wikipedia que te doy (una copia local, sin "
                              "conexion). Si el articulo no lo dice, dilo. Responde claro y breve (de 2 a 6 frases), sin inventar datos.";
    uint32_t pc = n + 1200; char *pr = (char *)kmalloc(pc);
    if (!pr) { kfree(txt); return 0; }
    uint32_t q = 0; pr[0] = 0; put(pr, pc, &q, "Pregunta: "); put(pr, pc, &q, pregunta); put(pr, pc, &q, "\n\nArticulo \""); put(pr, pc, &q, tit); put(pr, pc, &q, "\":\n"); put(pr, pc, &q, txt);
    char *r = (char *)kmalloc(4000); int ok = 0;
    if (r) {
        r[0] = 0; llm_trace_tag("wikipedia");
        if (llm_chat_ex(SYS, pr, 0, 0, 0, r, 4000, 120000u) == 1) { it_sin_razonamiento(r); put(out, cap, &p, r); ok = 1; }
        else { put(out, cap, &p, "(La IA no responde; esto es lo que dice el art\303\255culo:)\n\n"); uint32_t k = 0; while (k < 1500 && txt[k] && p + 1 < cap) out[p++] = txt[k++]; out[p] = 0; }
        kfree(r);
    }
    struct wiki_estado e; wiki_estado(&e);
    put(out, cap, &p, "\n\n*Fuente: Wikipedia sin conexi\303\263n \342\200\224 \302\253"); put(out, cap, &p, tit); put(out, cap, &p, "\302\273");
    if (e.fecha[0]) { put(out, cap, &p, " ("); put(out, cap, &p, e.fecha); put(out, cap, &p, ")"); }
    put(out, cap, &p, "*");
    kfree(pr); kfree(txt);
    return ok;
}

/* ---------------------------------------------------------------- comprobar y descargar (Kiwix) */
static void base_url(char *o, uint32_t cap)
{
    char b[400]; int n = vfs_read(CONF, b, sizeof b - 1); scpy(o, KIWIX, cap);
    if (n <= 0) return;
    b[n] = 0;
    for (char *l = b; *l; ) {
        char *e = l; while (*e && *e != '\n') e++;
        char sv = *e; *e = 0;
        if (empieza(l, "espejo=") && (empieza(l + 7, "http://") || empieza(l + 7, "https://"))) scpy(o, l + 7, cap);
        *e = sv; l = *e ? e + 1 : e;
    }
}
static uint64_t a_bytes(const char *t)                               /* "1.9G" -> bytes (aproximado) */
{
    uint64_t ent = 0, dec = 0, div = 1; const char *s = t;
    while (*s >= '0' && *s <= '9') ent = ent * 10 + (uint64_t)(*s++ - '0');
    if (*s == '.') { s++; while (*s >= '0' && *s <= '9') { dec = dec * 10 + (uint64_t)(*s++ - '0'); div *= 10; } }
    uint64_t m = *s == 'K' ? 1024ull : *s == 'M' ? 1048576ull : *s == 'G' ? 1073741824ull : *s == 'T' ? 1099511627776ull : 1;
    return ent * m + dec * m / div;
}
#if defined(__x86_64__)
static int pide_http(const char *url, const char *rango, uint32_t max, struct wn_resp *rs)
{
    struct wn_req rq; for (uint32_t i = 0; i < sizeof rq; i++) ((char *)&rq)[i] = 0;
    for (uint32_t i = 0; i < sizeof *rs; i++) ((char *)rs)[i] = 0;
    rq.url = url; rq.timeout_ms = 120000; rq.max_body = max; rq.want_binary = 1; rq.extra_headers = rango; rq.direct = 1; rq.cancel = &g_cancel;
    return wn_fetch_isolated(&rq, rs);
}
static void hilo_comprueba(void *arg)
{
    (void)arg;
    char base[300]; base_url(base, sizeof base);
    struct wn_resp rs; int r = pide_http(base, 0, 8u << 20, &rs);
    struct wmd_var v[3]; int n = -1;
    if (r == 0 && rs.status == 200 && rs.body) {
        struct sbx_call *c = (struct sbx_call *)kmalloc(sizeof *c);
        if (c) {
            sbx_prepare(c, SBX_LEE_KIWIX, rs.body, rs.len, 0); c->in.arg[0] = (int32_t)(3 * sizeof(struct wmd_var));
            if (sbx_svc_call(SBX_SVC_LEE, c, 15000u) == 0 && c->out.status == 0 && c->out.data_len == 3 * sizeof(struct wmd_var) && sbx_copy_data(c, v, sizeof v) == 0) n = c->out.val[0];
            sbx_release(c); kfree(c);
        }
    }
    wn_free_isolated(&rs);
    wiki_bloquea();
    g_e.comprobando = 0;
    if (n < 0) scpy(g_e.msg, "No se pudo consultar Kiwix (\302\277hay conexi\303\263n?).", sizeof g_e.msg);
    else {
        for (int k = 0; k < 3; k++) { v[k].nombre[63] = 0; v[k].fecha[7] = 0; v[k].tam[15] = 0; for (char *q = v[k].nombre; *q; q++) if (*q == '/' || *q == '\\') *q = '_'; g_e.ofertas[k] = v[k]; }
        g_e.nofertas = n; g_e.ofertas_t = (uint64_t)hora_utc_min();
        uint32_t p = 0; g_e.msg[0] = 0;
        if (!n) put(g_e.msg, sizeof g_e.msg, &p, "Kiwix no tiene ahora la Wikipedia en espa\303\261ol.");
        else if (g_e.abierta) {
            int nueva = 0; for (int k = 0; k < 3; k++) if (v[k].nombre[0] && g_e.fecha[0]) { const char *a = v[k].fecha, *b = g_e.fecha; int i = 0; while (i < 7 && a[i] == b[i]) i++; if (i < 7 && (unsigned char)a[i] > (unsigned char)b[i]) nueva = 1; }
            put(g_e.msg, sizeof g_e.msg, &p, nueva ? "Hay una versi\303\263n m\303\241s nueva de la Wikipedia: pulsa Actualizar." : "Tu Wikipedia est\303\241 al d\303\255a.");
        } else put(g_e.msg, sizeof g_e.msg, &p, "Elige qu\303\251 Wikipedia descargar.");
    }
    ver(); wiki_suelta();
    g_comp = 0;
}
static void hilo_baja(void *arg)
{
    (void)arg;
    struct wmd_var v; int var = g_variante;
    wiki_bloquea(); v = g_e.ofertas[var]; wiki_suelta();
    char base[300], url[400], fin[200], parte[220]; base_url(base, sizeof base);
    uint32_t p = 0; url[0] = 0; put(url, sizeof url, &p, base); put(url, sizeof url, &p, v.nombre);
    p = 0; fin[0] = 0; put(fin, sizeof fin, &p, DIR "/"); put(fin, sizeof fin, &p, v.nombre);
    p = 0; parte[0] = 0; put(parte, sizeof parte, &p, fin); put(parte, sizeof parte, &p, ".parte");
    (void)unid_mkdir(DIR, 0);
    uint64_t hecho = 0; int dir_ = 0; (void)unid_tam(parte, &hecho, &dir_);
    wiki_bloquea(); g_e.bajado = hecho; g_e.total = a_bytes(v.tam); scpy(g_e.bajando_nombre, v.nombre, sizeof g_e.bajando_nombre); scpy(g_e.msg, hecho ? "Sigo la descarga donde se qued\303\263\342\200\246" : "Descargando\342\200\246", sizeof g_e.msg); ver(); wiki_suelta();
    const char *err = 0; int fallos = 0, acabado = 0;
    while (!g_cancel && !acabado) {
        char rango[64]; uint32_t q = 0; rango[0] = 0; put(rango, sizeof rango, &q, "Range: bytes="); putd(rango, sizeof rango, &q, hecho); put(rango, sizeof rango, &q, "-"); putd(rango, sizeof rango, &q, hecho + TROZO - 1); put(rango, sizeof rango, &q, "\r\n");
        struct wn_resp rs; int r = pide_http(url, rango, TROZO + 4096, &rs);
        if (g_cancel) { wn_free_isolated(&rs); break; }
        if (r == 0 && rs.status == 416) { acabado = 1; wn_free_isolated(&rs); break; }
        if (r == 0 && (rs.status == 206 || (rs.status == 200 && hecho == 0)) && rs.body && rs.len) {
            if (rs.status == 200 && rs.len >= TROZO) { err = "El servidor no admite descargas por partes."; wn_free_isolated(&rs); break; }
            if (unid_anadir(parte, rs.body, rs.len, 0) != 0) { err = "No se pudo escribir en el disco (\302\277sin sitio?)."; wn_free_isolated(&rs); break; }
            hecho += rs.len; fallos = 0;
            if (rs.len < TROZO || rs.status == 200) acabado = 1;
            wiki_bloquea(); g_e.bajado = hecho; if (g_e.total < hecho) g_e.total = hecho; ver(); wiki_suelta();
        } else {
            if (++fallos > 6) { err = rs.err[0] ? "La descarga falla una y otra vez (la red o el servidor)." : "El servidor no responde."; wn_free_isolated(&rs); break; }
            thread_sleep(2000u * (uint32_t)fallos);
        }
        wn_free_isolated(&rs);
    }
    int ok = 0;
    if (acabado) {
        (void)unid_borrar(fin, 0);
        if (unid_renombrar(parte, fin, 0) == 0 && abre_archivo(fin) == 0) {
            ok = 1;
            enum { NMAX = 64 };                                          /* la nueva funciona: se borran las viejas */
            struct exfat_dirent *d = (struct exfat_dirent *)kmalloc(NMAX * sizeof *d);
            if (d) {
                int tot = 0, n = unid_listar(DIR, d, NMAX, &tot);
                for (int i = 0; i < n; i++) {
                    uint32_t l = sl(d[i].name); if (d[i].is_dir || l < 5 || !empieza(d[i].name + l - 4, ".zim")) continue;
                    if (empieza(d[i].name, v.nombre) && sl(d[i].name) == sl(v.nombre)) continue;
                    char r2[200]; uint32_t q2 = 0; r2[0] = 0; put(r2, sizeof r2, &q2, DIR "/"); put(r2, sizeof r2, &q2, d[i].name); (void)unid_borrar(r2, 0);
                }
                kfree(d);
            }
        } else err = "El archivo descargado no es una ZIM v\303\241lida.";
    }
    wiki_bloquea();
    g_e.bajando = 0;
    scpy(g_e.msg, ok ? "Wikipedia descargada y abierta. Ya funciona sin conexi\303\263n." : err ? err : g_cancel ? "Descarga en pausa: pulsa Descargar para seguir donde se qued\303\263." : "La descarga no ha terminado.", sizeof g_e.msg);
    ver(); wiki_suelta();
    g_baja = 0;
}
#endif
int wiki_comprueba(void)
{
#if defined(__x86_64__)
    if (__atomic_exchange_n(&g_comp, 1, __ATOMIC_ACQ_REL)) return -2;
    wiki_bloquea(); g_e.comprobando = 1; scpy(g_e.msg, "Consultando Kiwix\342\200\246", sizeof g_e.msg); ver(); wiki_suelta();
    g_cancel = 0;
    if (!thread_create("wiki-kiwix", hilo_comprueba, 0)) { g_comp = 0; return -1; }
    return 0;
#else
    wiki_bloquea(); scpy(g_e.msg, "Desde la Raspberry Pi no se puede descargar: copia el .zim en la carpeta Wikipedia.", sizeof g_e.msg); ver(); wiki_suelta();
    return -1;
#endif
}
int wiki_descarga(int variante)
{
#if defined(__x86_64__)
    if (variante < 0 || variante > 2) return -1;
    wiki_bloquea(); int hay = g_e.ofertas[variante].nombre[0] != 0; wiki_suelta();
    if (!hay) return -1;
    if (!unid_activa(UNID_USUARIO)) { wiki_bloquea(); scpy(g_e.msg, "No hay disco de usuario donde guardarla.", sizeof g_e.msg); ver(); wiki_suelta(); return -1; }
    if (__atomic_exchange_n(&g_baja, 1, __ATOMIC_ACQ_REL)) return -2;
    g_variante = variante; g_cancel = 0;
    wiki_bloquea(); g_e.bajando = 1; ver(); wiki_suelta();
    if (!thread_create("wiki-baja", hilo_baja, 0)) { g_baja = 0; wiki_bloquea(); g_e.bajando = 0; wiki_suelta(); return -1; }
    return 0;
#else
    (void)variante; return -1;
#endif
}
void wiki_para_descarga(void) { g_cancel = 1; }

/* ---------------------------------------------------------------- orden "wiki" */
void gui_open_wiki(const char *titulo);
int gui_is_running(void);
int wiki_cmd(const char *a, char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    while (a && *a == ' ') a++;
    if (!a || !*a) {
        if (gui_is_running()) { gui_open_wiki(0); put(o, cap, &p, "Wikipedia abierta.\n"); }
        else put(o, cap, &p, "uso: wiki <titulo> | wiki pregunta <pregunta> | wiki buscar <texto> | wiki estado\n");
        return 1;
    }
    if (empieza(a, "estado")) {
        struct wiki_estado e; wiki_inicia(); wiki_estado(&e);
        if (!e.abierta) { put(o, cap, &p, "No hay ninguna Wikipedia abierta. "); put(o, cap, &p, e.zim_aviso[0] ? e.zim_aviso : "(carpeta Wikipedia del disco de usuario)"); put(o, cap, &p, "\n"); }   /* SOMA_494 */
        else { put(o, cap, &p, e.titulo); put(o, cap, &p, " ("); put(o, cap, &p, e.fecha); put(o, cap, &p, "): "); put(o, cap, &p, e.archivo); put(o, cap, &p, ", "); putd(o, cap, &p, e.articulos); put(o, cap, &p, " entradas, "); putd(o, cap, &p, e.tam >> 20); put(o, cap, &p, " MiB\n"); }
        return 1;
    }
    if (empieza(a, "buscar ")) {
        char t[16][128]; int n = wiki_busca(a + 7, t, 16);
        if (!n) put(o, cap, &p, "Nada.\n");
        for (int i = 0; i < n; i++) { put(o, cap, &p, t[i]); put(o, cap, &p, "\n"); }
        return 1;
    }
    if (empieza(a, "pregunta ")) { wiki_pregunta(a + 9, o, cap); return 1; }
    char tit[256];
    uint32_t n = wiki_texto(a, o, cap, tit, sizeof tit);
    if (!n) put(o, cap, &p, "No encuentro ese art\303\255culo.\n");
    else if (gui_is_running()) gui_open_wiki(tit);
    return 1;
}
