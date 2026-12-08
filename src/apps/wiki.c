/* SOMA_438_WIKIPEDIA: la Wikipedia en espanol sin conexion. Usa los archivos ZIM de Kiwix (la Wikipedia entera, con o sin imagenes,
 * que Kiwix rehace cada mes) guardados en /usuario/Wikipedia:
 *   - la estructura de la ZIM la lee zim.c (con limites); los clusters comprimidos (zstd) los descomprime el servicio aislado zdec y
 *     el HTML de cada articulo lo pasa a Markdown el servicio aislado leesvc (ring 3): nada de lo descargado se interpreta aqui;
 *   - las imagenes las decodifica el servicio aislado de imagenes;
 *   - la descarga va por partes (cabecera Range, 4 MiB cada vez, por el cliente HTTP aislado) y sigue donde se quedo; al acabar se
 *     abre la nueva y se borra la vieja. "Comprobar" mira en Kiwix si hay una version mas nueva;
 *   - la IA la usa sin conexion: wiki_pregunta busca el articulo y le pasa su texto al modelo para que responda con el.
 * SOMA_528_WIKI_SWK: la ZIM ya no se lee directamente: buscar en ella eran cientos de lecturas cortas por letra tecleada y cada
 * articulo obligaba a descomprimir un cluster de varios MiB (en un pendrive, el escritorio a 1 fotograma por segundo). Se convierte
 * una vez a una carpeta NOMBRE.swk (swk.h). La aplicacion solo abre carpetas .swk.
 * SOMA_535_WIKI_PC: la conversion se hace en el ordenador, con zim_a_soma.py (en la raiz del proyecto). Convertir aqui, en segundo
 * plano, dejaba el escritorio a tirones de 1,5-2 s (cada trozo escrito se anadia al final de un archivo de 1 GiB). SOMA ya no
 * convierte: si encuentra un .zim, explica como convertirlo. */
#include <stdint.h>
#include <stddef.h>
#include "wiki.h"
#include "zim.h"
#include "swk.h"
#include "web_inflate.h"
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

static struct swk g_w; static int g_ok;                           /* SOMA_528_WIKI_SWK */
static struct unid_fd g_sf[SWK_F_BLQ + 1]; static int g_sf_ok;
#define SDAT 4
static struct { int fich; struct unid_fd fd; uint32_t uso; } g_sd[SDAT]; static uint32_t g_sd_t;
static char g_swk[200];                                          /* la carpeta abierta */
static uint32_t bc_num = 0xFFFFFFFFu; static uint8_t *bc_buf; static uint32_t bc_n;   /* el ultimo bloque descomprimido */
/* SOMA_494_WIKI_PENDRIVE: la ZIM puede venir partida (Kiwix la parte en .zimaa, .zimab... para FAT32): se lee como un solo archivo */
#define WIKI_PARTES 64
static struct { struct unid_fd fd; uint64_t base, tam; } g_pt[WIKI_PARTES]; static int g_np;
static struct wiki_estado g_e; static struct wiki_art g_a;
static struct kmutex g_lk, g_zk; static int g_lk_ok;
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
static void put(char *o, uint32_t cap, uint32_t *p, const char *s) { if (!cap) return; uint32_t q = *p; if (q >= cap) { o[cap - 1] = 0; return; } while (s && *s && q + 1 < cap) o[q++] = *s++; o[q] = 0; *p = q; }   /* SOMA_642_GCC15 */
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
        thread_preempt_point();                                   /* SOMA_515_FLUIDEZ: buscar son cientos de lecturas cortas seguidas */
        if (r <= 0) return hecho ? (int)hecho : r;
        hecho += (uint32_t)r; off += (uint64_t)r;
        if ((uint32_t)r < k) break;
    }
    return (int)hecho;
}
static int blob_de(const struct zim_ent *e, uint8_t **out, uint32_t *n);
/* SOMA_528_WIKI_SWK: los archivos de la carpeta .swk */
static void ruta_fich(char *o, uint32_t cap, const char *dir, int f) { char n[32]; uint32_t p = 0; o[0] = 0; put(o, cap, &p, dir); put(o, cap, &p, "/"); put(o, cap, &p, swk_nombre_fich(f, n, sizeof n)); }
static int lee_swk(void *ctx, int f, uint64_t off, void *b, uint32_t n)
{
    (void)ctx; const struct unid_fd *fd = 0;
    if (f >= 0 && f <= SWK_F_BLQ) { if (g_sf_ok & (1 << f)) fd = &g_sf[f]; }
    else if (f >= SWK_F_DATOS) {
        int libre = 0;
        for (int i = 0; i < SDAT; i++) { if (g_sd[i].fich == f) { fd = &g_sd[i].fd; g_sd[i].uso = ++g_sd_t; break; } if (g_sd[i].uso < g_sd[libre].uso) libre = i; }
        if (!fd) {
            char r[240]; ruta_fich(r, sizeof r, g_swk, f);
            if (unid_abrir(r, &g_sd[libre].fd) != 0) { g_sd[libre].fich = -1; g_sd[libre].uso = 0; return -1; }
            g_sd[libre].fich = f; g_sd[libre].uso = ++g_sd_t; fd = &g_sd[libre].fd;
        }
    }
    if (!fd) return -1;
    int r = unid_pread(fd, off, b, n);
    thread_preempt_point();
    return r;
}
static void cierra_swk(void)
{
    if (g_ok) swk_cierra(&g_w);
    g_ok = 0; g_sf_ok = 0; for (int i = 0; i < SDAT; i++) { g_sd[i].fich = -1; g_sd[i].uso = 0; }
    if (bc_buf) kfree(bc_buf);
    bc_buf = 0; bc_num = 0xFFFFFFFFu; bc_n = 0;
}
static int abre_swk(const char *dir)
{
    zk();
    cierra_swk();
    int r = -1;
    scpy(g_swk, dir, sizeof g_swk);
    for (int f = 0; f <= SWK_F_BLQ; f++) { char rr[240]; ruta_fich(rr, sizeof rr, dir, f); if (unid_abrir(rr, &g_sf[f]) == 0) g_sf_ok |= 1 << f; }
    for (int i = 0; i < SDAT; i++) g_sd[i].fich = -1;
    if ((g_sf_ok & 0xFF) == 0xFF && swk_abre(&g_w, lee_swk, 0) == SWK_OK) {
        g_ok = 1; r = 0;
        wiki_bloquea();
        g_e.abierta = 1; g_e.tam = 0; g_e.articulos = g_w.titulos;
        const char *b = dir; for (const char *p = dir; *p; p++) if (*p == '/') b = p + 1;
        char base[128]; wz_base(b, base, sizeof base);
        scpy(g_e.archivo, g_w.fuente[0] ? g_w.fuente : base, sizeof g_e.archivo);
        scpy(g_e.titulo, g_w.titulo[0] ? g_w.titulo : "Wikipedia", sizeof g_e.titulo); scpy(g_e.fecha, g_w.fecha, sizeof g_e.fecha); g_e.err[0] = 0; ver();
        wiki_suelta();
    } else g_sf_ok = 0;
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
        int tp = d[i].is_dir ? wz_tipo_swk(d[i].name) : wz_tipo(d[i].name, d[i].size);   /* SOMA_528_WIKI_SWK: y las carpetas .swk */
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
    int abierta = 0, nzim = -1, nswk = 0;
    for (int i = 0; i < n && !abierta; i++) if (c[i].tipo == 3) { nswk++; if (abre_swk(c[i].ruta) == 0) abierta = 1; }
    if (!abierta) for (int i = 0; i < n && nzim < 0; i++) if (c[i].tipo != 3) nzim = i;
    wiki_bloquea();
    uint32_t p = 0; g_e.zim_aviso[0] = 0;
    if (!abierta && nzim >= 0) {   /* SOMA_535_WIKI_PC: la ZIM no se usa ni se convierte aqui */
        put(g_e.zim_aviso, sizeof g_e.zim_aviso, &p, "Hay un .zim ("); put(g_e.zim_aviso, sizeof g_e.zim_aviso, &p, c[nzim].nombre);
        put(g_e.zim_aviso, sizeof g_e.zim_aviso, &p, "): SOMA no lo usa. Prep\303\241ralo en el ordenador con zim_a_soma.py (en la carpeta del proyecto).");
    }
    else if (!abierta && nswk) put(g_e.zim_aviso, sizeof g_e.zim_aviso, &p, "Hay una carpeta .swk pero no se puede abrir: \302\277se copi\303\263 entera?");
    else if (!abierta) { put(g_e.zim_aviso, sizeof g_e.zim_aviso, &p, "No encuentro ninguna Wikipedia (.swk o .zim; la busco en "); put(g_e.zim_aviso, sizeof g_e.zim_aviso, &p, donde); put(g_e.zim_aviso, sizeof g_e.zim_aviso, &p, " y en sus ra\303\255ces)."); }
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
/* SOMA_528_WIKI_SWK: los datos de una entrada: su bloque (el ultimo queda descomprimido en memoria) y el trozo que le toca.
 * El DEFLATE se deshace en el servicio aislado (wz_inflate): lo que viene del disco no se interpreta aqui. */
static int blob_de(const struct zim_ent *e, uint8_t **out, uint32_t *n)
{
    struct swk_ficha f; struct swk_blq b; uint32_t ini, lar;
    if (!g_ok || swk_ficha(&g_w, e->blob, &f) || f.tipo != SWK_T_DATOS || swk_blq(&g_w, f.bloque, &b)) return -1;
    if (bc_num != f.bloque) {
        uint8_t *c = (uint8_t *)kmalloc((size_t)b.clen + 1); if (!c) return -1;
        if (b.clen && lee_swk(0, SWK_F_DATOS + b.fich, b.desp, c, b.clen) != (int)b.clen) { kfree(c); return -1; }
        uint8_t *u = 0; uint32_t un = 0;
        if (b.comp == SWK_C_DEFLATE) {
            struct wb w; w.p = 0; w.len = w.cap = 0; w.err = 0;
            int r = wz_inflate(c, b.clen, 0, &w, b.ulen);
            kfree(c);
            if (r || w.len != b.ulen) { if (w.p) kfree(w.p); return -1; }
            u = (uint8_t *)w.p; un = w.len;
        } else { u = c; un = b.clen; }
        if (bc_buf) kfree(bc_buf);
        bc_buf = u; bc_n = un; bc_num = f.bloque;
    }
    if (swk_trozo(&f, &b, &ini, &lar) || (uint64_t)ini + lar > bc_n) return -1;
    uint8_t *d = (uint8_t *)kmalloc((size_t)lar + 1); if (!d) return -1;
    for (uint32_t i = 0; i < lar; i++) d[i] = bc_buf[ini + i];
    d[lar] = 0; *out = d; *n = lar;
    return 0;
}

/* ---------------------------------------------------------------- buscar y leer */
int wiki_busca(const char *q, char titulos[][128], int max)
{
    if (!wiki_disponible() || max <= 0) return 0;
    if (max > 32) max = 32;
    uint32_t ix[32]; zk(); int n = swk_busca_titulos(&g_w, q, ix, max);
    for (int i = 0; i < n; i++) { struct zim_ent e; if (swk_entrada(&g_w, ix[i], &e) == 0) scpy(titulos[i], e.titulo, 128); else titulos[i][0] = 0; }
    zuk();
    return n;
}
/* el articulo de un titulo (exacto o el primero que empieza asi), ya sin redirecciones */
static int busca_art(const char *titulo, struct zim_ent *e)
{
    uint32_t ix[8]; int n = swk_busca_titulos(&g_w, titulo, ix, 8);
    char pt[256], pq[256]; zim_pliega(titulo, pq, sizeof pq);
    int elegido = -1;
    for (int i = 0; i < n && elegido < 0; i++) { struct zim_ent t; if (swk_entrada(&g_w, ix[i], &t)) continue; zim_pliega(t.titulo, pt, sizeof pt); int k = 0; while (pt[k] && pt[k] == pq[k]) k++; if (!pt[k] && !pq[k]) elegido = i; }
    if (elegido < 0) elegido = n ? 0 : -1;
    if (elegido < 0) return -1;
    uint32_t fin;
    if (swk_resuelve(&g_w, ix[elegido], e, &fin)) return -1;
    return zim_es_articulo(&g_w.z, e) ? 0 : -1;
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
        if (principal) { if (g_w.principal < g_w.entradas && swk_resuelve(&g_w, g_w.principal, &e, 0) == 0) ok = 0; }
        else if (modo == 1) {                                           /* SOMA_513_WIKI: un enlace del articulo (ruta ya resuelta) */
            uint32_t ix; char ns = g_w.z.nuevo ? 'C' : 'A', ruta[256]; scpy(ruta, t, sizeof ruta);
            if (ruta[1] == '/' && ruta[0] >= 'A' && ruta[0] <= 'Z' && !g_w.z.nuevo) { ns = ruta[0]; scpy(ruta, t + 2, sizeof ruta); }
            if (swk_busca_ruta(&g_w, ns, ruta, &ix) == 0 && swk_resuelve(&g_w, ix, &e, 0) == 0 && zim_es_articulo(&g_w.z, &e)) ok = 0;
            if (ok) { for (char *q = ruta; *q; q++) if (*q == '_') *q = ' '; ok = busca_art(ruta, &e); }
        }
        else if (modo == 2) {                                           /* SOMA_513_WIKI: un articulo al azar */
            static uint32_t azar = 0x2545F491u; azar ^= (uint32_t)timer_get_uptime_ms();
            uint32_t ix;
            for (int intento = 0; intento < 8 && ok; intento++) {
                azar ^= azar << 13; azar ^= azar >> 17; azar ^= azar << 5;
                if (swk_al_azar(&g_w, azar, &ix) == 0 && swk_entrada(&g_w, ix, &e) == 0 && zim_es_articulo(&g_w.z, &e)) ok = 0;
            }
        }
        else ok = busca_art(t, &e);
        int br = ok ? -1 : blob_de(&e, &h, &hn);
        zuk();
        if (ok || br) {
            wiki_bloquea(); g_e.cargando = 0; scpy(g_e.err, "No se encuentra ese articulo.", sizeof g_e.err); ver(); wiki_suelta();
            continue;
        }
        static char img[WIKI_MAXIMG][WMD_IMG_RUTA]; char *md = 0; uint32_t mdn = 0; int ni = 0;
        int r = a_markdown(h, hn, &md, &mdn, img, &ni, WIKI_MAXIMG);
        kfree(h);
        wiki_bloquea();
        if (r) { g_e.cargando = 0; scpy(g_e.err, "No se pudo leer el articulo.", sizeof g_e.err); ver(); wiki_suelta(); continue; }
        if (g_a.md) kfree(g_a.md);
        for (int i = 0; i < g_a.nimg; i++) if (g_a.img[i].px) { kfree(g_a.img[i].px); g_a.img[i].px = 0; }
        g_a.md = md; g_a.mdn = mdn; g_a.nimg = ni; g_a.ver_md++; scpy(g_a.titulo, e.titulo, sizeof g_a.titulo); scpy(g_a.ruta, e.ruta, sizeof g_a.ruta); g_a.ns = e.ns;
        for (int i = 0; i < ni; i++) { scpy(g_a.img[i].ruta, img[i], WMD_IMG_RUTA); g_a.img[i].estado = 0; g_a.img[i].w = g_a.img[i].h = 0; }
        g_a.ver++; g_e.cargando = 0; g_e.err[0] = 0; ver();
        wiki_suelta();
        for (int i = 0; i < ni; i++) {
            wiki_bloquea(); int otra = g_pide[0] || g_pide_principal; wiki_suelta();
            if (otra) break;                                            /* ya se ha pedido otro articulo */
            char ns, ruta[256]; uint32_t ix; struct zim_ent ei; uint8_t *d = 0; uint32_t dn = 0; int bien = -1;
            zk();
            if (zim_enlace(&g_w.z, e.ns, e.ruta, img[i], &ns, ruta, sizeof ruta) == 0 && swk_busca_ruta(&g_w, ns, ruta, &ix) == 0 &&
                swk_resuelve(&g_w, ix, &ei, 0) == 0 && blob_de(&ei, &d, &dn) == 0) bien = 0;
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
    int r = zim_enlace(&g_w.z, ans ? ans : (g_w.z.nuevo ? 'C' : 'A'), art, href, &ns, ruta, sizeof ruta);   /* solo lee g_w.z.nuevo: sin esperar al cerrojo del disco */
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
        struct zim zt; int zok = 0;                                         /* SOMA_528_WIKI_SWK: se comprueba que es una ZIM (SOMA_535_WIKI_PC: se convierte en el ordenador) */
        if (unid_renombrar(parte, fin, 0) == 0) {
            zk(); g_np = 0;
            if (unid_abrir(fin, &g_pt[0].fd) == 0) { int64_t tp = unid_fd_tam(&g_pt[0].fd); if (tp > 0) { g_pt[0].base = 0; g_pt[0].tam = (uint64_t)tp; g_np = 1; zok = zim_abre(&zt, lee_fd, 0, (uint64_t)tp) == ZIM_OK; } }
            zuk();
        }
        if (zok) {
            ok = 1;
            enum { NMAX = 64 };                                          /* la nueva vale: se borran las ZIM viejas */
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
    scpy(g_e.msg, ok && !err ? "Wikipedia descargada en la carpeta Wikipedia. Para usarla, p\303\241sala por zim_a_soma.py en el ordenador y copia aqu\303\255 la carpeta .swk." : err ? err : g_cancel ? "Descarga en pausa: pulsa Descargar para seguir donde se qued\303\263." : "La descarga no ha terminado.", sizeof g_e.msg);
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
void wiki_cancela_conversion(void) { }   /* SOMA_535_WIKI_PC: ya no hay conversion en SOMA */
int wiki_cmd(const char *a, char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    while (a && *a == ' ') a++;
    if (!a || !*a) {
        if (gui_is_running()) { gui_open_wiki(0); put(o, cap, &p, "Wikipedia abierta.\n"); }
        else put(o, cap, &p, "uso: wiki <titulo> | wiki pregunta <pregunta> | wiki buscar <texto> | wiki estado | wiki convertir (c\303\263mo prepararla)\n");
        return 1;
    }
    if (empieza(a, "estado")) {
        struct wiki_estado e; wiki_inicia(); wiki_estado(&e);
        if (!e.abierta) { put(o, cap, &p, "No hay ninguna Wikipedia abierta. "); put(o, cap, &p, e.zim_aviso[0] ? e.zim_aviso : "(carpeta Wikipedia del disco de usuario)"); put(o, cap, &p, "\n"); }   /* SOMA_494 */
        else { put(o, cap, &p, e.titulo); put(o, cap, &p, " ("); put(o, cap, &p, e.fecha); put(o, cap, &p, "): "); put(o, cap, &p, e.archivo); put(o, cap, &p, ", "); putd(o, cap, &p, e.articulos); put(o, cap, &p, " art\303\255culos\n"); }
        if (e.convirtiendo) { put(o, cap, &p, "Convirtiendo "); put(o, cap, &p, e.conv_nombre); put(o, cap, &p, ": "); putd(o, cap, &p, e.conv_pct); put(o, cap, &p, " %\n"); }   /* SOMA_528_WIKI_SWK */
        if (e.msg[0]) { put(o, cap, &p, e.msg); put(o, cap, &p, "\n"); }
        return 1;
    }
    if (empieza(a, "buscar ")) {
        char t[16][128]; int n = wiki_busca(a + 7, t, 16);
        if (!n) put(o, cap, &p, "Nada.\n");
        for (int i = 0; i < n; i++) { put(o, cap, &p, t[i]); put(o, cap, &p, "\n"); }
        return 1;
    }
    if (empieza(a, "pregunta ")) { wiki_pregunta(a + 9, o, cap); return 1; }
    if (empieza(a, "convertir")) {                                       /* SOMA_535_WIKI_PC */
        put(o, cap, &p, "SOMA ya no convierte la Wikipedia (dejaba el escritorio a tirones). En el ordenador, desde la carpeta del proyecto:\n"
                        "  python3 zim_a_soma.py ARCHIVO.zim /Volumes/PENDRIVE\n"
                        "y luego enchufa el pendrive: la carpeta Wikipedia/NOMBRE.swk se abre sola.\n");
        return 1;
    }
    char tit[256];
    uint32_t n = wiki_texto(a, o, cap, tit, sizeof tit);
    if (!n) put(o, cap, &p, "No encuentro ese art\303\255culo.\n");
    else if (gui_is_running()) gui_open_wiki(tit);
    return 1;
}
