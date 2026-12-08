/* SOMA_612_BUSQUEDA: busqueda global (ver buscador.h) */
#include "buscador.h"
#include "mem.h"
#include "thread.h"
#include "mutex.h"
#include "idt.h"
#include "fs.h"
#include "unidades.h"
#include "exfat.h"
#include "gui.h"
#include "correo_core.h"
#if defined(__x86_64__)
#include "sandbox.h"
#endif

#define BUS_DOCS      4096
#define BUS_TERM_DOC  4000          /* palabras distintas por documento, como mucho */
#define BUS_TOK_MAX   80000         /* palabras de un documento que se miran */
#define BUS_TAM_MAX   (8u << 20)    /* archivos de mas no se leen (el nombre si cuenta) */
#define BUS_TEXTO_MAX (1u << 20)    /* de un texto plano, el primer MiB */

struct bdoc {
    char ruta[192], titulo[96], donde[96], extracto[140];   /* extracto: solo el correo (el de los archivos se saca al buscar) */
    uint64_t tam; uint32_t mtime; uint8_t tipo, visto, en_uso, pad;
    uint32_t n, largo;
    uint32_t *h; uint16_t *tf;
};
static struct bdoc *g_doc; static uint32_t g_ndoc;
static struct kmutex g_lk; static int g_ini;
static volatile int g_ya, g_pasando; static uint64_t g_ult;

/* ---------------------------------------------------------------- palabras */
#include "buscador_pal.h"                                    /* las palabras: se prueba en el anfitrion */
uint32_t bus_hash_palabra(const char *p, uint32_t n)
{
    char w[33]; uint32_t i = 0, k = palabra(p, n, &i, w, 0);
    return k ? hpal(w, k) : 0;
}
static int vacia(const char *w, uint32_t k)                  /* las que no dicen nada */
{
    static const char *const V[] = { "de", "la", "el", "en", "y", "a", "los", "las", "del", "un", "una", "que", "por", "con", "para", "se", "al", "lo", "su", "es", "no", "o", "the", "of", "and", "to", "in", "is", 0 };
    for (int i = 0; V[i]; i++) { uint32_t j = 0; while (j < k && V[i][j] == w[j]) j++; if (j == k && !V[i][j]) return 1; }
    return 0;
}
static void ordena(uint32_t *a, uint32_t n)                  /* shell sort: sin recursion ni memoria */
{
    static const uint32_t G[] = { 1750, 701, 301, 132, 57, 23, 10, 4, 1 };
    for (int g = 0; g < 9; g++) for (uint32_t i = G[g]; i < n; i++) { uint32_t v = a[i], j = i; while (j >= G[g] && a[j - G[g]] > v) { a[j] = a[j - G[g]]; j -= G[g]; } a[j] = v; }
}
/* las palabras de un texto (y las del titulo, que cuentan triple) -> el documento */
static int pon_palabras(struct bdoc *d, const char *t, uint32_t n)
{
    uint32_t *v = (uint32_t *)kmalloc(BUS_TOK_MAX * 4u);
    if (!v) return -1;
    uint32_t m = 0, i = 0; char w[33];
    for (int r = 0; r < 3; r++) { uint32_t j = 0, k; while ((k = palabra(d->titulo, (uint32_t)sizeof d->titulo, &j, w, 0)) && m < BUS_TOK_MAX) if (!vacia(w, k)) v[m++] = hpal(w, k); }
    uint32_t k;
    while (t && (k = palabra(t, n, &i, w, 0)) && m < BUS_TOK_MAX) if (!vacia(w, k)) v[m++] = hpal(w, k);
    ordena(v, m);
    uint32_t u = 0; for (uint32_t j = 0; j < m; j++) if (!j || v[j] != v[j - 1]) u++;
    if (u > BUS_TERM_DOC) u = BUS_TERM_DOC;
    uint32_t *h = (uint32_t *)kmalloc((u ? u : 1) * 4u); uint16_t *tf = (uint16_t *)kmalloc((u ? u : 1) * 2u);
    if (!h || !tf) { if (h) kfree(h); if (tf) kfree(tf); kfree(v); return -1; }
    uint32_t q = 0;
    for (uint32_t j = 0; j < m && q < u; j++) {
        if (j && v[j] == v[j - 1]) { if (tf[q - 1] < 65535) tf[q - 1]++; continue; }
        h[q] = v[j]; tf[q] = 1; q++;
    }
    kfree(v);
    kmutex_lock(&g_lk);
    if (d->h) kfree(d->h);
    if (d->tf) kfree(d->tf);
    d->h = h; d->tf = tf; d->n = q; d->largo = m;
    kmutex_unlock(&g_lk);
    return 0;
}

/* ---------------------------------------------------------------- el texto de un archivo */
static int ext(const char *r, const char *e)
{
    uint32_t n = 0, m = 0; while (r[n]) n++; while (e[m]) m++;
    if (n <= m || r[n - m - 1] != '.') return 0;
    for (uint32_t i = 0; i < m; i++) { char c = r[n - m + i]; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if (c != e[i]) return 0; }
    return 1;
}
enum { TX_NADA = 0, TX_PLANO, TX_DOC, TX_HOJA };
static int clase(const char *r)
{
    static const char *const P[] = { "txt", "md", "markdown", "csv", "tsv", "html", "htm", "c", "h", "py", "js", "json", "xml", "tex", "ini", "conf", "log",
                                     "rs", "go", "java", "sh", "s", "abc", "srt", "vtt", "css", "yaml", "yml", "soma", 0 };
    for (int i = 0; P[i]; i++) if (ext(r, P[i])) return TX_PLANO;
    if (ext(r, "docx") || ext(r, "odt") || ext(r, "dotx") || ext(r, "ott")) return TX_DOC;
    if (ext(r, "xlsx") || ext(r, "xlsm") || ext(r, "ods")) return TX_HOJA;
    return TX_NADA;
}
static uint8_t *lee(const char *ruta, uint64_t tam, uint32_t max, uint32_t *n)
{
    *n = 0;
    uint32_t k = tam > max ? max : (uint32_t)tam;
    uint8_t *b = (uint8_t *)kmalloc(k + 1u);
    if (!b) return 0;
    int r = vfs_read_at(ruta, 0, b, k);
    if (r < 0) { kfree(b); return 0; }
    b[r] = 0; *n = (uint32_t)r;
    return b;
}
#if defined(__x86_64__)
/* DOCX/ODT/XLSX/ODS -> el texto propio de SOMA (SOMA-DOC / SOMA-HOJA), en el servicio aislado: nada de lo que llega se lee aqui */
static char *aislado(const uint8_t *d, uint32_t n, int hoja, uint32_t *tn)
{
    *tn = 0;
    if (n > SBX_IN_MAX) return 0;
    struct sbx_call *c = (struct sbx_call *)kmalloc(sizeof *c);
    if (!c) return 0;
    sbx_prepare(c, hoja ? SBX_MIME_HOJA : SBX_MIME_DOC, d, n, 0);
    c->in.arg[0] = 0;
    char *b = 0;
    if (sbx_svc_call(SBX_SVC_MIME, c, 60000) == 0 && c->out.status == 0 && c->out.val[0] == 0 && c->out.data_len > 11 && c->out.data_len < (64u << 20)) {
        b = (char *)kmalloc((size_t)c->out.data_len + 1u);
        if (b && sbx_copy_data(c, b, c->out.data_len) == 0) { b[c->out.data_len] = 0; *tn = (uint32_t)c->out.data_len; }
        else if (b) { kfree(b); b = 0; }
    }
    sbx_release(c); kfree(c);
    return b;
}
#endif
/* el texto que se indexa (kmalloc) o 0 si solo cuenta el nombre */
static char *texto_de(const char *ruta, uint64_t tam, uint32_t *n)
{
    *n = 0;
    int c = clase(ruta);
    if (c == TX_NADA || tam == 0 || tam > BUS_TAM_MAX) return 0;
    uint32_t k;
    uint8_t *b = lee(ruta, tam, c == TX_PLANO ? BUS_TEXTO_MAX : BUS_TAM_MAX, &k);
    if (!b) return 0;
    if (c == TX_PLANO) { *n = k; return (char *)b; }
#if defined(__x86_64__)
    char *t = aislado(b, k, c == TX_HOJA, n);
    kfree(b);
    return t;
#else
    kfree(b); return 0;
#endif
}

/* ---------------------------------------------------------------- el indice: Mi unidad y el correo */
static struct bdoc *doc_de(const char *ruta, uint8_t tipo)
{
    for (uint32_t i = 0; i < g_ndoc; i++) if (g_doc[i].en_uso && g_doc[i].tipo == tipo) { uint32_t j = 0; while (ruta[j] && ruta[j] == g_doc[i].ruta[j]) j++; if (!ruta[j] && !g_doc[i].ruta[j]) return &g_doc[i]; }
    for (uint32_t i = 0; i < g_ndoc; i++) if (!g_doc[i].en_uso) return &g_doc[i];
    if (g_ndoc < BUS_DOCS) return &g_doc[g_ndoc++];
    return 0;
}
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t i = 0; while (s && s[i] && i + 1 < cap) { d[i] = s[i]; i++; } if (cap) d[i] = 0; }
static void indexa_archivo(const char *ruta, const char *nombre, uint64_t tam, uint32_t mtime)
{
    kmutex_lock(&g_lk);
    struct bdoc *d = doc_de(ruta, BUS_ARCHIVO);
    if (!d) { kmutex_unlock(&g_lk); return; }
    int igual = d->en_uso && d->tam == tam && d->mtime == mtime;
    d->visto = 1;
    if (igual) { kmutex_unlock(&g_lk); return; }
    if (!d->en_uso) { cpy(d->ruta, ruta, sizeof d->ruta); d->tipo = BUS_ARCHIVO; d->h = 0; d->tf = 0; d->n = 0; }
    cpy(d->titulo, nombre, sizeof d->titulo);
    { uint32_t l = 0; while (ruta[l]) l++; while (l && ruta[l - 1] != '/') l--; char c[96]; uint32_t k = l > 1 ? l - 1 : l; if (k >= sizeof c) k = sizeof c - 1; for (uint32_t i = 0; i < k; i++) c[i] = ruta[i]; c[k] = 0; cpy(d->donde, c, sizeof d->donde); }
    d->tam = tam; d->mtime = mtime; d->en_uso = 1; d->extracto[0] = 0;
    kmutex_unlock(&g_lk);
    uint32_t n; char *t = texto_de(ruta, tam, &n);
    (void)pon_palabras(d, t, n);
    if (t) kfree(t);
}
/* Mi unidad, carpeta a carpeta (sin recursion: una cola de rutas) */
#define COLA 128
static void pasa_unidad(void)
{
    static char cola[COLA][192]; int ini = 0, fin = 0;
    cpy(cola[fin++], "/usuario", 192);
    struct exfat_dirent *e = (struct exfat_dirent *)kmalloc(256 * sizeof *e);
    if (!e) return;
    while (ini < fin) {
        char dir[192]; cpy(dir, cola[ini++ % COLA], sizeof dir);
        int total = 0, n = unid_listar(dir, e, 256, &total);
        if (n < 0) continue;
        for (int i = 0; i < n; i++) {
            if (e[i].name[0] == '.' || (e[i].name[0] == '$')) continue;
            char r[192]; uint32_t p = 0; while (dir[p] && p + 1 < sizeof r) { r[p] = dir[p]; p++; }
            if (p + 1 < sizeof r) r[p++] = '/';
            uint32_t q = 0; while (e[i].name[q] && p + 1 < sizeof r) r[p++] = e[i].name[q++];
            r[p] = 0;
            if (e[i].name[q]) continue;                         /* ruta demasiado larga */
            if (e[i].is_dir) {
                if (!(dir[8] == 0 && (e[i].name[0] == 'P' && e[i].name[1] == 'a' && e[i].name[2] == 'p'))) {   /* la Papelera no */
                    if (fin - ini < COLA) cpy(cola[fin++ % COLA], r, 192);
                }
                continue;
            }
            indexa_archivo(r, e[i].name, e[i].size, e[i].mtime);
            thread_sleep(2);                                     /* poco a poco: es trabajo de fondo */
        }
    }
    kfree(e);
}
static void pasa_correo(void)
{
    char lista[2048]; lista[0] = 0;
    int n = vfs_format_list_ext(1, "/correo", lista, sizeof lista);
    if (n <= 0) return;
    struct co_msg *v = (struct co_msg *)kmalloc(400 * sizeof *v);
    if (!v) return;
    for (char *l = lista; *l;) {                              /* "Archivos: /correo/c1.txt, /correo/c2.txt" */
        char *p = l; while (*p && *p != '/') p++;
        if (!*p) break;
        char *e = p; while (*e && *e != ',' && *e != ' ' && *e != '\n') e++;
        char ruta[64]; uint32_t k = 0; while (p < e && k + 1 < sizeof ruta) ruta[k++] = *p++;
        ruta[k] = 0;
        if (k > 8 && ruta[k - 4] == '.' && ruta[k - 3] == 't') {
            uint32_t tn = 0; char *t = vfs_read_alloc(ruta, &tn);
            if (t) {
                uint32_t i = 0; while (i < tn && t[i] != '\n') i++;      /* "#uidv ..." */
                int m = i < tn ? co_msgs_carga(t + i + 1, tn - i - 1, v, 400) : 0;
                for (int j = 0; j < m; j++) {
                    char id[192]; uint32_t q = 0; const char *a = "correo:"; while (*a) id[q++] = *a++;
                    for (uint32_t z = 0; ruta[z] && q + 12 < sizeof id; z++) id[q++] = ruta[z];
                    id[q++] = '#'; uint32_t u = v[j].uid; char dg[11]; int nd = 0; do { dg[nd++] = (char)('0' + u % 10); u /= 10; } while (u); while (nd) id[q++] = dg[--nd];
                    id[q] = 0;
                    kmutex_lock(&g_lk);
                    struct bdoc *d = doc_de(id, BUS_CORREO);
                    if (!d) { kmutex_unlock(&g_lk); break; }
                    int ya = d->en_uso; d->visto = 1;
                    if (!ya) {
                        cpy(d->ruta, id, sizeof d->ruta); d->tipo = BUS_CORREO; d->h = 0; d->tf = 0; d->n = 0; d->en_uso = 1;
                        cpy(d->titulo, v[j].asunto[0] ? v[j].asunto : "(sin asunto)", sizeof d->titulo);
                        char dn[96] = "Correo de "; cpy(dn + 10, v[j].de[0] ? v[j].de : v[j].de_email, sizeof dn - 10); cpy(d->donde, dn, sizeof d->donde);
                        cpy(d->extracto, v[j].extracto, sizeof d->extracto);
                    }
                    kmutex_unlock(&g_lk);
                    if (!ya) {
                        char tx[600]; uint32_t q2 = 0;
                        const char *ps[4] = { v[j].de, v[j].de_email, v[j].para, v[j].extracto };
                        for (int z = 0; z < 4; z++) { for (const char *c = ps[z]; *c && q2 + 2 < sizeof tx; c++) tx[q2++] = *c; tx[q2++] = ' '; }
                        tx[q2] = 0;
                        (void)pon_palabras(d, tx, q2);
                    }
                }
                kfree(t);
            }
        }
        l = e;
    }
    kfree(v);
}
static void hilo(void *a)
{
    (void)a;
    thread_sleep(30000);                                         /* que acabe de arrancar todo */
    for (;;) {
        g_pasando = 1; g_ya = 0;
        kmutex_lock(&g_lk); for (uint32_t i = 0; i < g_ndoc; i++) g_doc[i].visto = 0; kmutex_unlock(&g_lk);
        pasa_unidad();
        pasa_correo();
        kmutex_lock(&g_lk);
        for (uint32_t i = 0; i < g_ndoc; i++) if (g_doc[i].en_uso && !g_doc[i].visto) {   /* lo que ya no esta */
            if (g_doc[i].h) kfree(g_doc[i].h);
            if (g_doc[i].tf) kfree(g_doc[i].tf);
            g_doc[i].h = 0; g_doc[i].tf = 0; g_doc[i].en_uso = 0;
        }
        kmutex_unlock(&g_lk);
        g_pasando = 0; g_ult = timer_get_uptime_ms();
        for (int s = 0; s < 600 && !g_ya; s++) thread_sleep(1000);  /* 10 minutos, o antes si se pide */
    }
}
void bus_inicia(void)
{
    if (g_ini) return;
    g_doc = (struct bdoc *)kmalloc(BUS_DOCS * sizeof *g_doc);
    if (!g_doc) return;
    for (uint32_t i = 0; i < BUS_DOCS * sizeof *g_doc; i++) ((uint8_t *)g_doc)[i] = 0;
    kmutex_init(&g_lk, "buscador");
    g_ini = 1;
    thread_create("indice", hilo, 0);
}
void bus_rehace(void) { g_ya = 1; }
void bus_estado(uint32_t *docs, uint32_t *pal, int *pasando, uint64_t *ult)
{
    uint32_t d = 0, p = 0;
    if (g_ini) { kmutex_lock(&g_lk); for (uint32_t i = 0; i < g_ndoc; i++) if (g_doc[i].en_uso) { d++; p += g_doc[i].n; } kmutex_unlock(&g_lk); }
    *docs = d; *pal = p; *pasando = g_pasando; *ult = g_ult;
}

/* ---------------------------------------------------------------- buscar */
static int busca_h(const struct bdoc *d, uint32_t h)
{
    uint32_t a = 0, b = d->n;
    while (a < b) { uint32_t m = (a + b) / 2; if (d->h[m] < h) a = m + 1; else b = m; }
    return a < d->n && d->h[a] == h ? (int)a : -1;
}
static uint32_t ilog2_q8(uint32_t x) { uint32_t r = 0; while (x >= 2) { x >>= 1; r += 256; } return r + 128; }   /* log2 aproximado en Q8 */
/* el trozo del texto con la primera palabra buscada */
static void extracto(const char *ruta, uint64_t tam, const uint32_t *qh, int nq, char *o, uint32_t cap)
{
    o[0] = 0;
    uint32_t n; char *t = texto_de(ruta, tam, &n);
    if (!t) return;
    uint32_t i = 0, ini = 0, k; char w[33]; int hallado = -1;
    while ((k = palabra(t, n, &i, w, &ini))) { uint32_t h = hpal(w, k); for (int j = 0; j < nq; j++) if (qh[j] == h) { hallado = (int)ini; break; } if (hallado >= 0) break; }
    if (hallado >= 0) {
        uint32_t a = (uint32_t)hallado > 40 ? (uint32_t)hallado - 40 : 0;
        while (a > 0 && ((uint8_t)t[a] & 0xC0) == 0x80) a--;
        uint32_t p = 0; if (a) { o[p++] = '.'; o[p++] = '.'; o[p++] = '.'; }
        for (uint32_t z = a; z < n && p + 4 < cap; z++) { char c = t[z]; o[p++] = (uint8_t)c < 32 ? ' ' : c; }
        while (p && ((uint8_t)o[p - 1] & 0xC0) == 0x80) p--;     /* sin cortar un caracter */
        if (p && ((uint8_t)o[p - 1] & 0xC0) == 0xC0) p--;
        o[p] = 0;
    }
    kfree(t);
}
static int busca_(const char *q, struct bus_res *r, int max, int con_extracto);
int bus_busca(const char *q, struct bus_res *r, int max) { return busca_(q, r, max, 1); }
int bus_busca_rapido(const char *q, struct bus_res *r, int max) { return busca_(q, r, max, 0); }
static int busca_(const char *q, struct bus_res *r, int max, int con_extracto)
{
    if (!g_ini || !q || max <= 0) return 0;
    uint32_t qh[8]; int nq = 0; uint32_t i = 0, k, qn = 0; char w[33];
    while (q[qn]) qn++;
    while ((k = palabra(q, qn, &i, w, 0)) && nq < 8) if (!vacia(w, k)) qh[nq++] = hpal(w, k);
    if (!nq) return 0;
    kmutex_lock(&g_lk);
    uint32_t ndocs = 0, larg = 0, df[8] = { 0 };
    for (uint32_t d = 0; d < g_ndoc; d++) if (g_doc[d].en_uso) { ndocs++; larg += g_doc[d].largo; for (int j = 0; j < nq; j++) if (g_doc[d].n && busca_h(&g_doc[d], qh[j]) >= 0) df[j]++; }
    uint32_t medio = ndocs ? larg / ndocs + 1 : 1;
    int nr = 0;
    for (uint32_t d = 0; d < g_ndoc; d++) {
        const struct bdoc *D = &g_doc[d];
        if (!D->en_uso || !D->n) continue;
        int32_t pts = 0; int todas = 1;
        for (int j = 0; j < nq; j++) {
            int x = busca_h(D, qh[j]);
            if (x < 0) { todas = 0; break; }
            uint32_t tf = D->tf[x], idf = ilog2_q8((ndocs + 1) * 4 / (df[j] + 1)) ;
            uint32_t den = tf * 256u + 307u * (64u + 192u * D->largo / medio) / 256u;   /* BM25: k1 = 1,2; b = 0,75 */
            pts += (int32_t)((uint64_t)idf * tf * 563u / (den ? den : 1));
        }
        if (!todas) continue;
        int pos = nr;                                            /* insercion ordenada en los max mejores */
        while (pos > 0 && r[pos - 1].puntos < pts) pos--;
        if (pos >= max) continue;
        int fin = nr < max ? nr : max - 1;
        for (int z = fin; z > pos; z--) r[z] = r[z - 1];
        r[pos].tipo = D->tipo; r[pos].puntos = pts;
        cpy(r[pos].ruta, D->ruta, sizeof r[pos].ruta); cpy(r[pos].titulo, D->titulo, sizeof r[pos].titulo); cpy(r[pos].donde, D->donde, sizeof r[pos].donde);
        cpy(r[pos].extracto, D->extracto, sizeof r[pos].extracto);
        if (nr < max) nr++;
    }
    kmutex_unlock(&g_lk);
    for (int z = 0; con_extracto && z < nr; z++) if (r[z].tipo == BUS_ARCHIVO) {   /* el trozo, fuera del cerrojo (lee el archivo) */
        uint64_t tam = 0; int dir = 0;
        if (unid_tam(r[z].ruta, &tam, &dir) == 0 && !dir) extracto(r[z].ruta, tam, qh, nq, r[z].extracto, sizeof r[z].extracto);
    }
    return nr;
}
int bus_abre(const struct bus_res *r)
{
    if (r->tipo == BUS_CORREO) { gui_open_correo(); return 0; }
    const char *p = r->ruta;
    if (ext(p, "docx") || ext(p, "odt") || ext(p, "dotx") || ext(p, "ott")) gui_open_documento(p);
    else if (ext(p, "xlsx") || ext(p, "xlsm") || ext(p, "ods") || ext(p, "csv") || ext(p, "tsv")) gui_open_hoja(p);
    else if (ext(p, "pdf")) gui_open_pdf(p);
    else if (ext(p, "html") || ext(p, "htm")) gui_open_browser(p);
    else if (ext(p, "png") || ext(p, "jpg") || ext(p, "jpeg") || ext(p, "bmp") || ext(p, "gif")) gui_open_imgview(p);
    else gui_open_notepad(p);
    return 0;
}

/* ---------------------------------------------------------------- orden */
static void put(char *o, uint32_t cap, uint32_t *p, const char *s) { if (!cap) return; uint32_t q = *p; if (q >= cap) { o[cap - 1] = 0; return; } while (s && *s && q + 1 < cap) o[q++] = *s++; o[q] = 0; *p = q; }   /* SOMA_642_GCC15 */
static void putn(char *o, uint32_t cap, uint32_t *p, uint32_t v) { char t[12]; int i = 11; t[i] = 0; if (!v) t[--i] = '0'; while (v) { t[--i] = (char)('0' + v % 10); v /= 10; } put(o, cap, p, t + i); }
int bus_cmd(const char *a, char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    while (a && *a == ' ') a++;
    if (!a || !*a || (a[0] == 'e' && a[1] == 's' && a[2] == 't' && (a[6] == 0 || a[6] == ' '))) {   /* estado */
        uint32_t d, pal; int pa; uint64_t u; bus_estado(&d, &pal, &pa, &u);
        put(o, cap, &p, "indice: "); putn(o, cap, &p, d); put(o, cap, &p, " documentos, "); putn(o, cap, &p, pal); put(o, cap, &p, " palabras");
        put(o, cap, &p, pa ? " (poniendose al dia)\n" : u ? " (al dia)\n" : " (aun no ha pasado)\n");
        put(o, cap, &p, "uso: buscar <palabras> | buscar rehace\n");
        return 1;
    }
    if (a[0] == 'r' && a[1] == 'e' && a[2] == 'h' && a[3] == 'a') { bus_rehace(); put(o, cap, &p, "buscar: el indice se pone al dia ya\n"); return 1; }
    static struct bus_res r[8];
    int n = bus_busca(a, r, 8);
    if (!n) { put(o, cap, &p, "buscar: nada (el indice se pone al dia cada 10 min: buscar rehace)\n"); return 1; }
    put(o, cap, &p, "encontrado: "); putn(o, cap, &p, (uint32_t)n); put(o, cap, &p, "\n");
    for (int i = 0; i < n; i++) {
        put(o, cap, &p, r[i].tipo == BUS_CORREO ? "  [correo] " : "  "); put(o, cap, &p, r[i].tipo == BUS_CORREO ? r[i].titulo : r[i].ruta);
        if (r[i].tipo == BUS_CORREO) { put(o, cap, &p, "  ("); put(o, cap, &p, r[i].donde); put(o, cap, &p, ")"); }
        put(o, cap, &p, "\n");
        if (r[i].extracto[0]) { put(o, cap, &p, "      "); put(o, cap, &p, r[i].extracto); put(o, cap, &p, "\n"); }
    }
    return 1;
}
