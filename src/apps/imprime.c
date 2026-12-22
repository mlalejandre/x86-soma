/* SOMA_600_IMPRESION: impresion sin controladores (ver imprime.h). */
#include "imprime.h"
#include "ipp.h"
#include "pwg.h"
#include "pdf.h"
#include "pdfview.h"
#include "doc.h"
#include "red.h"
#include "web_net.h"
#include "fs.h"
#include "mem.h"
#include "thread.h"
#include "console.h"
#include "soma_str.h"

extern uint64_t timer_get_uptime_ms(void);
#define CONF "/etc/impresora.conf"

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cpy(char *d, uint32_t cap, const char *s) { uint32_t i = 0; if (!cap) return; while (s && s[i] && i + 1 < cap) { d[i] = s[i]; i++; } d[i] = 0; }
static void cat(char *d, uint32_t cap, const char *s) { uint32_t n = sl(d); while (s && *s && n + 1 < cap) d[n++] = *s++; if (cap) d[n < cap ? n : cap - 1] = 0; }
static void catn(char *d, uint32_t cap, long v) { char t[24]; int k = 0; int neg = v < 0; unsigned long u = neg ? (unsigned long)-v : (unsigned long)v; do { t[k++] = (char)('0' + u % 10); u /= 10; } while (u); char o[26]; int j = 0; if (neg) o[j++] = '-'; while (k) o[j++] = t[--k]; o[j] = 0; cat(d, cap, o); }
static int empieza(const char *a, const char *b) { while (*b) if (*a++ != *b++) return 0; return 1; }
static int termina(const char *s, const char *t) { uint32_t a = sl(s), b = sl(t); if (b > a) return 0; for (uint32_t i = 0; i < b; i++) { char x = s[a - b + i], y = t[i]; if (x >= 'A' && x <= 'Z') x = (char)(x + 32); if (x != y) return 0; } return 1; }

static struct imp_impresora g_imp[IMP_MAX]; static int g_nimp;
static struct imp_estado g_e;
static volatile int g_ocupado;
static char g_uri[128];                 /* la elegida */
static int g_uri_cargada;

static void estado(int fase, const char *m) { g_e.fase = fase; cpy(g_e.msg, sizeof g_e.msg, m); g_e.ver++; kprint("[imprimir] "); kprint(m); kprint("\n"); }

/* ---------------------------------------------------------------- direcciones */
/* "192.168.1.20" -> "http://192.168.1.20:631/ipp/print"; una URL entera se deja (ipp:// pasa a http://) */
static void a_uri(const char *s, char *o, uint32_t cap)
{
    while (*s == ' ') s++;
    o[0] = 0;
    if (empieza(s, "ipp://")) { cpy(o, cap, "http://"); cat(o, cap, s + 6); }
    else if (empieza(s, "http://")) cpy(o, cap, s);
    else {
        cpy(o, cap, "http://"); cat(o, cap, s);
        int puerto = 0; for (const char *z = s; *z && *z != '/'; z++) if (*z == ':') puerto = 1;
        int ruta = 0; for (const char *z = s; *z; z++) if (*z == '/') ruta = 1;
        if (!puerto && !ruta) cat(o, cap, ":631");
        if (!ruta) cat(o, cap, "/ipp/print");
    }
    uint32_t n = sl(o); while (n && (o[n - 1] == ' ' || o[n - 1] == '\n' || o[n - 1] == '\r')) o[--n] = 0;
}
static void uri_ipp(const char *http, char *o, uint32_t cap) { cpy(o, cap, "ipp://"); cat(o, cap, http + (empieza(http, "http://") ? 7 : 0)); }
static void carga_conf(void)
{
    if (g_uri_cargada) return;
    g_uri_cargada = 1;
    uint32_t n = 0; char *b = vfs_read_alloc(CONF, &n);
    if (!b) return;
    for (char *l = b; *l; ) {
        char *e = l; while (*e && *e != '\n') e++;
        char c = *e; *e = 0;
        if (empieza(l, "uri=")) a_uri(l + 4, g_uri, sizeof g_uri);
        *e = c; l = *e ? e + 1 : e;
    }
    kfree(b);
}
const char *imp_elegida(void) { carga_conf(); return g_uri; }
int imp_elige(const char *s)
{
    char u[128]; a_uri(s, u, sizeof u);
    if (!empieza(u, "http://") || sl(u) < 12) return -1;
    for (const char *z = u; *z; z++) if ((uint8_t)*z < 33 || *z == '"' || *z == '\\') return -1;
    cpy(g_uri, sizeof g_uri, u); g_uri_cargada = 1;
    char b[160]; cpy(b, sizeof b, "uri="); cat(b, sizeof b, u); cat(b, sizeof b, "\n");
    return vfs_write(CONF, b, sl(b)) < 0 ? -2 : 0;
}

/* ---------------------------------------------------------------- IPP sobre HTTP (proceso aislado de red) */
static int post_ipp(const char *uri, const uint8_t *cuerpo, uint32_t n, uint32_t ms, struct ipp_resp *r, char *err, uint32_t ecap)
{
    static struct wn_resp rs;
    struct wn_req rq; uint8_t *z = (uint8_t *)&rq; for (uint32_t i = 0; i < sizeof rq; i++) z[i] = 0;
    for (uint32_t i = 0; i < sizeof rs; i++) ((uint8_t *)&rs)[i] = 0;
    rq.url = uri; rq.method = "POST"; rq.body = (const char *)cuerpo; rq.body_len = n; rq.ctype = "application/ipp"; rq.accept = "application/ipp";
    rq.timeout_ms = ms; rq.max_body = 1u << 20; rq.no_redirect = 1; rq.want_binary = 1; rq.direct = 1;
    int rc = wn_fetch_isolated(&rq, &rs);
    int ok = -1;
    if (rc != 0 || !rs.body) { cpy(err, ecap, "la impresora no contesta"); if (rs.err[0]) { cat(err, ecap, " ("); cat(err, ecap, rs.err); cat(err, ecap, ")"); } }
    else if (rs.status != 200) { cpy(err, ecap, "la impresora contesta HTTP "); catn(err, ecap, rs.status); }
    else if (ipp_lee((const uint8_t *)rs.body, rs.len, r) != 0) cpy(err, ecap, "la respuesta de la impresora no es IPP");
    else ok = 0;
    wn_free_isolated(&rs);
    return ok;
}
static uint32_t g_req = 1;
static int consulta(const char *uri, struct ipp_resp *r, char *err, uint32_t ecap)
{
    static uint8_t q[1024]; char ui[140]; uri_ipp(uri, ui, sizeof ui);
    int n = ipp_pide_atributos(q, sizeof q, ui, g_req++);
    if (n < 0) { cpy(err, ecap, "direcci\303\263n demasiado larga"); return -1; }
    if (post_ipp(uri, q, (uint32_t)n, 8000, r, err, ecap) != 0) return -1;
    if (r->estado > 0xFF) { cpy(err, ecap, ipp_estado_texto(r->estado)); return -1; }
    return 0;
}

/* ---------------------------------------------------------------- buscar */
static void busca_hilo(void *a)
{
    (void)a;
    estado(IMP_BUSCANDO, "Buscando impresoras en la red local...");
    int r = red_escanea();
    if (r == -1) { estado(IMP_ERROR, "No hay red: conecta el cable o la wifi."); g_ocupado = 0; return; }
    red_espera(90000);
    struct red_vista v; red_vista(&v);
    int bit = red_puerto_bit(631), n = 0;
    struct imp_impresora nuevas[IMP_MAX];
    for (int i = 0; i < v.n && n < IMP_MAX; i++) {
        struct red_disp d; if (!red_disp_lee(i, &d) || bit < 0 || !(d.puertos & (1u << bit))) continue;
        char ip[20]; red_ip_txt(d.ip, ip, sizeof ip);
        struct imp_impresora *p = &nuevas[n]; uint8_t *z = (uint8_t *)p; for (uint32_t k = 0; k < sizeof *p; k++) z[k] = 0;
        a_uri(ip, p->uri, sizeof p->uri);
        struct ipp_resp rr; char err[96];
        if (consulta(p->uri, &rr, err, sizeof err) != 0) continue;   /* el 631 abierto pero no es IPP (o no en /ipp/print) */
        cpy(p->nombre, sizeof p->nombre, rr.modelo[0] ? rr.modelo : rr.info[0] ? rr.info : rr.nombre[0] ? rr.nombre : red_titulo(&d));
        p->estado = rr.estado_impresora; p->pdf = ipp_admite(&rr, "application/pdf"); p->raster = ipp_admite(&rr, "image/pwg-raster");
        p->color = rr.color; p->doble_cara = rr.doble_cara;
        n++;
    }
    for (int i = 0; i < n; i++) g_imp[i] = nuevas[i];
    g_nimp = n;
    char m[160]; m[0] = 0;
    if (!n) cpy(m, sizeof m, "No he encontrado impresoras IPP en la red local (si sabes su IP: imprimir usar <ip>).");
    else { cpy(m, sizeof m, "Impresoras encontradas: "); catn(m, sizeof m, n); if (!imp_elegida()[0]) { imp_elige(g_imp[0].uri); cat(m, sizeof m, ". Elegida: "); cat(m, sizeof m, g_imp[0].nombre); } }
    estado(IMP_LIBRE, m);
    g_ocupado = 0;
}
int imp_busca(void)
{
    if (__atomic_exchange_n(&g_ocupado, 1, __ATOMIC_ACQ_REL)) return -1;
    if (!thread_create("imprime", busca_hilo, 0)) { g_ocupado = 0; return -1; }
    return 0;
}
int imp_lista(struct imp_impresora *o, int max) { int n = g_nimp < max ? g_nimp : max; for (int i = 0; i < n; i++) o[i] = g_imp[i]; return n; }
void imp_estado(struct imp_estado *e) { *e = g_e; }

/* ---------------------------------------------------------------- el trabajo */
static void *crece(void *v, uint32_t n, uint32_t nn)
{
    uint8_t *b = (uint8_t *)kmalloc(nn); if (!b) return 0;
    for (uint32_t i = 0; i < n; i++) b[i] = ((uint8_t *)v)[i];
    if (v) kfree(v);
    return b;
}
int pdfview_rasteriza(const struct pdf_page *pg, uint32_t *buf, int w, int h);   /* pdfview.c */

/* el PDF en PWG Raster: cada pagina dibujada a ppp; *n el tamano. kmalloc o 0 */
static uint8_t *a_raster(const uint8_t *pdf, uint32_t pn, int ppp, int gris, const char *papel, uint32_t *n, char *err, uint32_t ecap)
{
    char e2[96]; struct pdf *p = pdf_open(pdf, pn, e2, sizeof e2);
    if (!p) { cpy(err, ecap, "no se pudo leer el PDF: "); cat(err, ecap, e2); return 0; }
    int np = pdf_page_count(p);
    struct pwg w; pwg_empieza(&w, 0, 0, crece);
    g_e.paginas = np;
    for (int i = 0; i < np && !w.err; i++) {
        g_e.pagina = i + 1; g_e.ver++;
        struct pdf_page pg;
        if (pdf_render_page(p, i, ppp * 256 / 72, &pg) != 0) { cpy(err, ecap, "no se pudo dibujar la p\303\241gina "); catn(err, ecap, i + 1); w.err = 2; break; }
        uint32_t *px = (uint32_t *)kmalloc((uint32_t)pg.w * (uint32_t)pg.h * 4u);
        if (!px) { pdf_page_free(&pg); cpy(err, ecap, "sin memoria para dibujar la p\303\241gina"); w.err = 2; break; }
        pdfview_rasteriza(&pg, px, pg.w, pg.h);
        uint32_t pw = (uint32_t)pg.w, ph = (uint32_t)pg.h;
        pdf_page_free(&pg);                                   /* (deja pg a cero) */
        if (pwg_pagina(&w, px, pw, ph, (uint32_t)ppp, gris ? PWG_SGRAY8 : PWG_SRGB8, (uint32_t)np, papel) != 0 && !err[0])
            cpy(err, ecap, "sin memoria para el trabajo");
        kfree(px);
        thread_yield();                                       /* el escritorio respira entre pagina y pagina */
    }
    pdf_close(p);
    if (w.err) { if (w.b) kfree(w.b); if (!err[0]) cpy(err, ecap, "sin memoria para el trabajo"); return 0; }
    *n = w.n; return w.b;
}

static uint8_t *g_pdf; static uint32_t g_pdf_n; static char g_titulo[96]; static struct imp_opciones g_op;
static char g_ruta[200];

static void trabajo_hilo(void *a)
{
    (void)a;
    char err[192]; err[0] = 0;
    uint8_t *doc = 0; uint32_t dn = 0; const char *fmt = 0; uint8_t *cuerpo = 0;
    g_e.paginas = g_e.pagina = 0; g_e.job_id = 0;
    estado(IMP_PREPARANDO, "Preparando el documento...");
    /* 1. el PDF */
    if (!g_pdf && g_ruta[0]) {
        if (termina(g_ruta, ".pdf")) { g_pdf = (uint8_t *)vfs_read_alloc(g_ruta, &g_pdf_n); if (!g_pdf) cpy(err, sizeof err, "no encuentro ese archivo"); }
        else {
            int ya = -1; for (int i = 0; i < 16; i++) { const char *r = doc_ruta(i); uint32_t k = 0; while (r[k] && r[k] == g_ruta[k]) k++; if (r[0] && !r[k] && !g_ruta[k]) ya = i; }
            char m[160]; int i = doc_abre(g_ruta, m, sizeof m);
            if (i < 0) cpy(err, sizeof err, m[0] ? m : "no se pudo abrir el documento");
            else {
                int pags = 0; g_pdf = doc_gui_pdf(doc_doc(i), g_titulo, &g_pdf_n, &pags);
                if (ya < 0) doc_cierra(i);
                if (!g_pdf) cpy(err, sizeof err, "no se pudo convertir el documento a PDF");
            }
        }
    }
    char uri[128]; cpy(uri, sizeof uri, imp_elegida());   /* la de este trabajo, aunque luego se elija otra */
    struct ipp_resp r;
    if (!err[0] && consulta(uri, &r, err, sizeof err) == 0) {
        /* 2. el formato: PDF si lo acepta; si no, PWG Raster */
        if (ipp_admite(&r, "application/pdf")) { fmt = "application/pdf"; doc = g_pdf; dn = g_pdf_n; }
        else if (ipp_admite(&r, "image/pwg-raster")) {
            int ppp = 300; if (r.nres) { ppp = r.res_x[0]; for (int k = 0; k < r.nres; k++) if (r.res_x[k] == 300) ppp = 300; }
            if (ppp < 150 || ppp > 600) ppp = 300;
            int gris = g_op.gris || (!r.raster_srgb8 && r.raster_sgray8) || r.color == 0;
            estado(IMP_PREPARANDO, "Dibujando las p\303\241ginas para la impresora...");
            doc = a_raster(g_pdf, g_pdf_n, ppp, gris, r.papel[0] ? r.papel : "iso_a4_210x297mm", &dn, err, sizeof err);
            fmt = "image/pwg-raster";
        } else cpy(err, sizeof err, "la impresora no acepta PDF ni PWG Raster (no es IPP Everywhere)");
    } else if (!err[0]) cpy(err, sizeof err, "la impresora no contesta");
    /* 3. Print-Job */
    if (!err[0] && doc) {
        estado(IMP_ENVIANDO, "Enviando a la impresora...");
        char ui[140]; uri_ipp(uri, ui, sizeof ui);
        struct ipp_trabajo t = { ui, "soma", g_titulo, fmt, g_op.copias > 0 ? g_op.copias : 1, 0,
                                 g_op.doble_cara ? "two-sided-long-edge" : 0, g_op.gris ? "monochrome" : 0 };
        static uint8_t cab[2048];
        int hn = ipp_pide_imprimir(cab, sizeof cab, &t, g_req++);
        cuerpo = hn > 0 ? (uint8_t *)kmalloc((uint32_t)hn + dn) : 0;
        if (!cuerpo) cpy(err, sizeof err, "sin memoria para el trabajo");
        else {
            for (int k = 0; k < hn; k++) cuerpo[k] = cab[k];
            for (uint32_t k = 0; k < dn; k++) cuerpo[(uint32_t)hn + k] = doc[k];
            struct ipp_resp pr;
            if (post_ipp(uri, cuerpo, (uint32_t)hn + dn, 300000, &pr, err, sizeof err) == 0) {
                if (pr.estado > 0xFF) { cpy(err, sizeof err, "la impresora rechaza el trabajo: "); cat(err, sizeof err, ipp_estado_texto(pr.estado)); if (pr.mensaje[0]) { cat(err, sizeof err, " ("); cat(err, sizeof err, pr.mensaje); cat(err, sizeof err, ")"); } }
                else g_e.job_id = pr.job_id;
            }
        }
    }
    if (doc && doc != g_pdf) kfree(doc);
    if (cuerpo) kfree(cuerpo);
    if (g_pdf) kfree(g_pdf);
    g_pdf = 0; g_pdf_n = 0;
    if (err[0]) { char m[192]; cpy(m, sizeof m, "No se ha podido imprimir: "); cat(m, sizeof m, err); estado(IMP_ERROR, m); g_ocupado = 0; return; }
    /* 4. seguir el trabajo (un minuto como mucho) */
    char m[192]; cpy(m, sizeof m, "Enviado a la impresora (trabajo "); catn(m, sizeof m, g_e.job_id); cat(m, sizeof m, ").");
    estado(IMP_EN_IMPRESORA, m);
    uint64_t fin = timer_get_uptime_ms() + 60000;
    while (g_e.job_id > 0 && timer_get_uptime_ms() < fin) {
        thread_sleep(2000);
        static uint8_t q[512]; char ui[140]; uri_ipp(uri, ui, sizeof ui);
        int n = ipp_pide_estado_trabajo(q, sizeof q, ui, g_e.job_id, g_req++);
        struct ipp_resp jr; char e2[96];
        if (n < 0 || post_ipp(uri, q, (uint32_t)n, 8000, &jr, e2, sizeof e2) != 0 || jr.estado > 0xFF) break;
        if (jr.estado_trabajo >= 7) {
            cpy(m, sizeof m, jr.estado_trabajo == 9 ? "Impreso." : "La impresora no lo ha impreso: ");
            if (jr.estado_trabajo != 9) { cat(m, sizeof m, ipp_estado_trabajo_texto(jr.estado_trabajo)); if (jr.razones[0]) { cat(m, sizeof m, " ("); cat(m, sizeof m, jr.razones); cat(m, sizeof m, ")"); } }
            estado(jr.estado_trabajo == 9 ? IMP_HECHO : IMP_ERROR, m);
            g_ocupado = 0; return;
        }
        if (jr.estado_trabajo == 5 && g_e.fase != IMP_EN_IMPRESORA) estado(IMP_EN_IMPRESORA, "Imprimiendo...");
    }
    estado(IMP_HECHO, "Enviado a la impresora.");
    g_ocupado = 0;
}
static int lanza(const struct imp_opciones *o)
{
    if (o) g_op = *o; else { g_op.copias = 1; g_op.doble_cara = 0; g_op.gris = 0; }
    if (!thread_create("imprime", trabajo_hilo, 0)) { g_ocupado = 0; return -1; }
    return 0;
}
static void titulo_de(const char *ruta)
{
    const char *t = ruta; for (const char *z = ruta; *z; z++) if (*z == '/') t = z + 1;
    cpy(g_titulo, sizeof g_titulo, t);
}
int imp_imprime(const char *ruta, const struct imp_opciones *o)
{
    if (!imp_elegida()[0]) return -2;
    if (!ruta || ruta[0] != '/' || sl(ruta) >= sizeof g_ruta) return -3;
    if (__atomic_exchange_n(&g_ocupado, 1, __ATOMIC_ACQ_REL)) return -1;
    cpy(g_ruta, sizeof g_ruta, ruta); titulo_de(ruta); g_pdf = 0; g_pdf_n = 0;
    return lanza(o);
}
int imp_imprime_pdf(uint8_t *pdf, uint32_t n, const char *titulo, const struct imp_opciones *o)
{
    if (!imp_elegida()[0]) { kfree(pdf); return -2; }
    if (__atomic_exchange_n(&g_ocupado, 1, __ATOMIC_ACQ_REL)) { kfree(pdf); return -1; }
    g_ruta[0] = 0; cpy(g_titulo, sizeof g_titulo, titulo && titulo[0] ? titulo : "Documento"); g_pdf = pdf; g_pdf_n = n;
    return lanza(o);
}

/* ---------------------------------------------------------------- orden "imprimir" */
static int pal(const char *a, const char *w) { while (*w && *a == *w) { a++; w++; } return !*w && (*a == 0 || *a == ' '); }
int imp_cmd(const char *a, char *out, uint32_t max)
{
    uint32_t p = 0; if (max) out[0] = 0;
    while (a && *a == ' ') a++;
    if (!a || !*a || pal(a, "ayuda")) {
        soma_str_put(out, max, &p, "Uso:\n  imprimir buscar                 busca impresoras IPP en la red local\n"
                                    "  imprimir impresoras             las encontradas y la elegida\n"
                                    "  imprimir usar <ip|url>          elige una (p. ej. imprimir usar 192.168.1.30)\n"
                                    "  imprimir <archivo> [copias N] [doble] [gris]   PDF o documento (.docx .odt .md .txt .html...)\n"
                                    "  imprimir estado                 como va el ultimo trabajo\n");
        return 1;
    }
    if (pal(a, "buscar")) {
        int r = imp_busca();
        soma_str_put(out, max, &p, r == 0 ? "Buscando impresoras en segundo plano (tarda un poco). Luego: imprimir impresoras." : "Ya hay algo en marcha: espera a que acabe.");
        return 1;
    }
    if (pal(a, "impresoras")) {
        soma_str_put(out, max, &p, "Elegida: "); soma_str_put(out, max, &p, imp_elegida()[0] ? imp_elegida() : "ninguna");
        soma_str_put(out, max, &p, "\n");
        for (int i = 0; i < g_nimp; i++) {
            soma_str_put(out, max, &p, "  "); soma_str_put(out, max, &p, g_imp[i].nombre); soma_str_put(out, max, &p, "  ");
            soma_str_put(out, max, &p, g_imp[i].uri); soma_str_put(out, max, &p, "  ("); soma_str_put(out, max, &p, ipp_estado_impresora_texto(g_imp[i].estado));
            soma_str_put(out, max, &p, g_imp[i].pdf ? ", PDF" : ""); soma_str_put(out, max, &p, g_imp[i].raster ? ", PWG" : "");
            soma_str_put(out, max, &p, g_imp[i].color > 0 ? ", color" : ""); soma_str_put(out, max, &p, g_imp[i].doble_cara ? ", doble cara" : "");
            soma_str_put(out, max, &p, ")\n");
        }
        if (!g_nimp) soma_str_put(out, max, &p, "(sin buscar todavia o ninguna encontrada: imprimir buscar)\n");
        return 1;
    }
    if (pal(a, "usar")) {
        a += 4; while (*a == ' ') a++;
        int r = imp_elige(a);
        if (r == -1) { soma_str_put(out, max, &p, "Esa direcci\303\263n no vale. Ejemplo: imprimir usar 192.168.1.30"); return 1; }
        struct ipp_resp rr; char err[128];
        if (consulta(imp_elegida(), &rr, err, sizeof err) != 0) { soma_str_put(out, max, &p, "Guardada, pero ahora no contesta: "); soma_str_put(out, max, &p, err); return 1; }
        soma_str_put(out, max, &p, "Impresora elegida: "); soma_str_put(out, max, &p, rr.modelo[0] ? rr.modelo : imp_elegida());
        soma_str_put(out, max, &p, " ("); soma_str_put(out, max, &p, ipp_estado_impresora_texto(rr.estado_impresora));
        soma_str_put(out, max, &p, ipp_admite(&rr, "application/pdf") ? ", acepta PDF" : ipp_admite(&rr, "image/pwg-raster") ? ", acepta PWG Raster" : ", ni PDF ni PWG: no es IPP Everywhere");
        soma_str_put(out, max, &p, ")");
        return 1;
    }
    if (pal(a, "estado")) {
        soma_str_put(out, max, &p, g_e.msg[0] ? g_e.msg : "No se ha impreso nada todav\303\255a.");
        if (g_e.paginas && (g_e.fase == IMP_PREPARANDO)) { soma_str_put(out, max, &p, " P\303\241gina "); soma_str_put_dec(out, max, &p, (uint32_t)g_e.pagina); soma_str_put(out, max, &p, " de "); soma_str_put_dec(out, max, &p, (uint32_t)g_e.paginas); }
        return 1;
    }
    /* imprimir <archivo> [copias N] [doble] [gris] */
    char ruta[200]; uint32_t k = 0; while (*a && *a != ' ' && k + 1 < sizeof ruta) ruta[k++] = *a++; ruta[k] = 0;
    struct imp_opciones o = { 1, 0, 0 };
    while (*a) {
        while (*a == ' ') a++;
        if (pal(a, "copias")) { a += 6; while (*a == ' ') a++; int v = 0; while (*a >= '0' && *a <= '9') v = v * 10 + (*a++ - '0'); o.copias = v < 1 ? 1 : v > 99 ? 99 : v; }
        else if (pal(a, "doble")) { o.doble_cara = 1; a += 5; }
        else if (pal(a, "gris")) { o.gris = 1; a += 4; }
        else while (*a && *a != ' ') a++;
    }
    int r = imp_imprime(ruta, &o);
    if (r == -2) soma_str_put(out, max, &p, "No hay impresora elegida: imprimir buscar, o imprimir usar <ip>.");
    else if (r == -3) soma_str_put(out, max, &p, "Pon la ruta entera del archivo (p. ej. /usuario/Documentos/carta.docx).");
    else if (r == -1) soma_str_put(out, max, &p, "Ya hay un trabajo en marcha: espera a que acabe (imprimir estado).");
    else { soma_str_put(out, max, &p, "Imprimiendo "); soma_str_put(out, max, &p, ruta); soma_str_put(out, max, &p, " en segundo plano (imprimir estado)."); }
    return 1;
}
