/* SOMA_632_PRES_NUCLEO: Presentaciones en el nucleo (ver pres.h). El modelo, el archivo y el dibujo son de pres_core.c (puro); aqui
 * estan las letras de SOMA, las imagenes (decodificadas en ring 3 por imgdec: wi_decode_fit), los archivos y la orden "presenta". */
#include <stdint.h>
#include <stddef.h>
#include "pres.h"
#include "web_font.h"
#include "web_img.h"
#include "png_enc.h"
#include "pdfw.h"
#include "gui.h"
#include "fb.h"
#include "mem.h"
#include "thread.h"
#include "console.h"
#include "bigfs.h"
#include "bigfs_glue.h"
#include "unidades.h"
#include "acceso.h"
#include "fs.h"
#include "idt.h"
#include "../lang/soma_str.h"
#include "pres_pptx.h"                                 /* SOMA_635_PRES_PPTX */
#include "hoja_core.h"
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
#include "sandbox.h"
#include "sbx_abi.h"
#endif

static struct pr_pres *P;                                      /* se reserva al usarla por primera vez (1,8 MB) */
static char ruta_ult[PR_RUTA];                                  /* SOMA_633: la del ultimo guardar o abrir */
const char *pres_ruta(void) { return ruta_ult; }
static volatile int pc_pide, pc_desde;                          /* SOMA_634 */
void pres_presentar(int desde) { pc_desde = desde; pc_pide = 1; gui_despierta(); }
int  pres_completa_pedida(int *desde) { if (!pc_pide) return 0; pc_pide = 0; *desde = pc_desde; return 1; }
static volatile uint32_t P_ver = 1;
struct pr_pres *pres_actual(void)
{
    if (!P) { P = (struct pr_pres *)kmalloc(sizeof *P); if (P) pr_nueva(P, "Presentaci\xc3\xb3n", 0, 0); }
    return P;
}
void pres_tocada(void) { P_ver++; }
uint32_t pres_version(void) { return P_ver; }
static uint32_t P_guardada = 1;                                 /* SOMA_953_A_SALVO: la version guardada o recien abierta */
int pres_cambiada(void) { return P && P_ver != P_guardada; }
void pres_como_guardada(void) { P_guardada = P_ver; }           /* recien nueva: nada que perder */

/* ---- archivos: Mi unidad (/usuario), el almacen BIGFS o el sistema */
uint8_t *pres_lee_archivo(const char *ruta, uint32_t max, uint32_t *n)
{
    *n = 0;
    uint64_t tam = 0; int carpeta = 0;
    if (unid_ruta(ruta, 0) >= 0) {
        if (unid_tam(ruta, &tam, &carpeta) != 0 || carpeta || !tam || tam > max) return 0;
        uint8_t *b = (uint8_t *)kmalloc((size_t)tam + 1); if (!b) return 0;
        if (unid_leer(ruta, 0, b, (uint32_t)tam) != (int)tam) { kfree(b); return 0; }
        b[tam] = 0; *n = (uint32_t)tam; return b;
    }
    int e = 0; struct bigfs *fs = bigfs_sys(&e); uint32_t ino; struct bigfs_stat st;
    if (fs && bigfs_lookup(fs, ruta, &ino) == (int)BIGFS_T_FILE && bigfs_stat(fs, ino, &st) >= 0) {
        if (!st.size || st.size > max) return 0;
        uint8_t *b = (uint8_t *)kmalloc((size_t)st.size + 1); if (!b) return 0;
        if (bigfs_read(fs, ino, 0, b, (uint32_t)st.size) != (int64_t)st.size) { kfree(b); return 0; }
        b[st.size] = 0; *n = (uint32_t)st.size; return b;
    }
    uint32_t rn = 0; char *r = vfs_read_alloc(ruta, &rn);
    if (!r) return 0;
    if (!rn || rn > max) { kfree(r); return 0; }
    *n = rn; return (uint8_t *)r;
}
int pres_escribe_archivo(const char *ruta, const void *d, uint32_t n)
{
    if (unid_ruta(ruta, 0) >= 0) return unid_escribir(ruta, d, n, 0) == 0 ? 0 : -1;
    int e = 0; struct bigfs *fs = bigfs_sys(&e); uint32_t ino;
    if (!fs) return vfs_write(ruta, d, n) < 0 ? -1 : 0;
    if (ruta[0] == '/') {                                            /* la carpeta de arriba, si no existe */
        char dir[PR_RUTA]; uint32_t k = 0, ult = 0; for (; ruta[k] && k + 1 < sizeof dir; k++) { dir[k] = ruta[k]; if (ruta[k] == '/') ult = k; }
        dir[ult] = 0; if (ult > 0 && bigfs_lookup(fs, dir, &ino) != (int)BIGFS_T_DIR) (void)bigfs_mkdir(fs, dir);
    }
    if (bigfs_lookup(fs, ruta, &ino) >= 0) bigfs_unlink(fs, ruta);
    return bigfs_create(fs, ruta, &ino) >= 0 && bigfs_write(fs, ino, 0, d, n) == (int64_t)n ? 0 : -1;
}
static void ruta_def(char *def, uint32_t cap, const char *ext)
{
    uint32_t p = 0; def[0] = 0;
    if (acceso_usuario()) { char dir[96]; acceso_carpeta(ACC_DOCUMENTOS, dir, sizeof dir); soma_str_put(def, cap, &p, dir); soma_str_put(def, cap, &p, "/"); }
    else soma_str_put(def, cap, &p, "/presentaciones/");
    for (uint32_t i = 0; P->nombre[i] && p + 12 < cap; i++) { char c = P->nombre[i]; def[p++] = (c == '/' || c == '\\' || c == ':' || c == '"' || c == '|' || c == '<' || c == '>' || c == '?' || c == '*' || (uint8_t)c < 32) ? '_' : c;   /* SOMA_636: nombres de archivo limpios */ }
    def[p] = 0; soma_str_put(def, cap, &p, ext);
}

/* ---- las letras (las de los documentos de SOMA) y las imagenes */
static int wfl(int fl)
{
    int f = WF_RAW | ((fl & PR_NEGRITA) ? WF_BOLD : 0) | ((fl & PR_CURSIVA) ? WF_ITALIC : 0), fam = fl >> 8;
    return fam == PR_FAM_SERIF ? f | WF_LIB | WF_SERIF : fam == PR_FAM_MONO ? f | WF_MONO : f | WF_LIB;
}
static int l_ancho(void *u, const char *s, uint32_t n, int px, int fl) { (void)u; return wf_width(s, n, px, wfl(fl)); }
static void l_texto(void *u, uint32_t *buf, int W, int H, int x, int y, const char *s, uint32_t n, int px, uint32_t rgb, int fl, int alpha)
{ (void)u; (void)buf; (void)W; (void)H; wf_draw(x, y, s, n, px, rgb, wfl(fl), alpha); }   /* el bufer ya es el destino (fb_target) */
static int l_asc(void *u, int px) { (void)u; return wf_ascent(px); }
#define IMG_N 12
static struct { char ruta[PR_RUTA]; uint32_t *px; uint32_t w, h; uint64_t uso; int malo; } IM[IMG_N];
static volatile int im_ocupado;
static const uint32_t *l_imagen(void *u, const char *ruta, uint32_t *w, uint32_t *h)
{
    (void)u;
    while (__sync_lock_test_and_set(&im_ocupado, 1)) thread_sleep(1);
    int k = -1, viejo = 0;
    for (int i = 0; i < IMG_N; i++) {
        if (IM[i].ruta[0] && soma_sbuf_eq(IM[i].ruta, ruta)) { k = i; break; }
        if (!IM[i].ruta[0] || IM[i].uso < IM[viejo].uso) viejo = i;
    }
    if (k < 0) {                                                     /* decodificar (en ring 3), a 1920x1080 como mucho */
        k = viejo; if (IM[k].px) kfree(IM[k].px);
        IM[k].px = 0; IM[k].malo = 1; uint32_t q = 0; IM[k].ruta[0] = 0; soma_str_put(IM[k].ruta, PR_RUTA, &q, ruta);
        uint32_t n = 0; uint8_t *d = pres_lee_archivo(ruta, 48u << 20, &n);
        if (d) {
            struct wimg im; im.px = 0;
            if (wi_decode_fit(d, n, &im, 1920, 1080) == 0 && im.px && im.w > 0 && im.h > 0) {
                IM[k].w = (uint32_t)im.w; IM[k].h = (uint32_t)im.h;
                IM[k].px = (uint32_t *)kmalloc((size_t)im.w * im.h * 4u);
                if (IM[k].px) { for (uint64_t i = 0; i < (uint64_t)im.w * im.h; i++) IM[k].px[i] = im.px[i]; IM[k].malo = 0; }
            }
            wi_free(&im); kfree(d);
        }
    }
    IM[k].uso = timer_get_uptime_ms();
    const uint32_t *r = IM[k].malo ? 0 : IM[k].px; *w = IM[k].w; *h = IM[k].h;
    __sync_lock_release(&im_ocupado);
    return r;
}
static const struct pr_lienzo LZ = { 0, l_ancho, l_texto, l_asc, l_imagen };
const struct pr_lienzo *pres_lienzo(void) { return &LZ; }
void pres_pinta(const struct pr_pres *p, int d, uint32_t *buf, int W, int H, uint32_t modo, const struct pr_anim *an)
{
    int tok = gui_turn_begin();                                      /* las letras dibujan en el destino de fb: un hilo cada vez */
    fb_target_begin(buf, (uint32_t)W, (uint32_t)H);
    pr_pinta(p, d, buf, W, H, &LZ, modo, an);
    fb_target_end();
    gui_turn_end(tok);
}

/* ---- guardar, abrir, exportar */
static int existe(const char *ruta)
{
    if (unid_ruta(ruta, 0) >= 0) { uint64_t t = 0; int c = 0; return unid_tam(ruta, &t, &c) == 0; }
    int e = 0; struct bigfs *fs = bigfs_sys(&e); uint32_t ino; return fs && bigfs_lookup(fs, ruta, &ino) >= 0;
}
#define TXT_MAX (PR_MAX * PR_ELEM * 1600u + 65536u)
int pres_guarda(const char *ruta, char *usada, uint32_t ucap)
{
    if (!pres_actual()) return -1;
    char def[PR_RUTA]; if (!ruta || !*ruta) { ruta_def(def, sizeof def, ".pres"); ruta = def;
        for (int k = 2; k < 100 && existe(def); k++) {                    /* SOMA_636: una nueva nunca pisa otra ("Nombre 2.pres") */
            uint32_t n = 0; ruta_def(def, sizeof def, ""); while (def[n]) n++; soma_str_putc(def, sizeof def, &n, ' '); soma_str_put_dec(def, sizeof def, &n, (uint32_t)k); soma_str_put(def, sizeof def, &n, ".pres"); } }
    char *t = (char *)kmalloc(TXT_MAX); if (!t) return -1;
    int n = pr_guarda(P, t, TXT_MAX), r = n < 0 ? -1 : pres_escribe_archivo(ruta, t, (uint32_t)n);
    kfree(t);
    if (r == 0 && ruta != ruta_ult) { uint32_t q = 0; ruta_ult[0] = 0; soma_str_put(ruta_ult, sizeof ruta_ult, &q, ruta); }
    if (r == 0) P_guardada = P_ver;                              /* SOMA_953 */
    if (usada) { uint32_t q = 0; usada[0] = 0; soma_str_put(usada, ucap, &q, ruta); }
    char l[PR_RUTA + 48]; uint32_t q = 0; soma_str_put(l, sizeof l, &q, r == 0 ? "[PRESENTA] guardada " : "[PRESENTA] no se pudo guardar "); soma_str_put(l, sizeof l, &q, ruta); soma_str_put(l, sizeof l, &q, "\n"); kprint(l);
    return r;
}
int pres_abre(const char *ruta, char *err, uint32_t emax)
{
    uint32_t p = 0; if (emax) err[0] = 0;
    if (!pres_actual()) { soma_str_put(err, emax, &p, "Sin memoria"); return -1; }
    uint32_t n = 0; uint8_t *d = pres_lee_archivo(ruta, TXT_MAX, &n);
    if (!d) { soma_str_put(err, emax, &p, "No se puede leer el archivo"); return -1; }
    struct pr_pres *q = (struct pr_pres *)kmalloc(sizeof *q);
    int r = q ? pr_lee(q, (const char *)d, n) : -2;
    kfree(d);
    if (r != 0) { if (q) kfree(q); soma_str_put(err, emax, &p, r == -2 ? "Sin memoria" : "No es una presentaci\xc3\xb3n de SOMA v\xc3\xa1lida"); return -1; }
    *P = *q; kfree(q); pres_tocada(); P_guardada = P_ver;
    if (ruta != ruta_ult) { uint32_t q2 = 0; ruta_ult[0] = 0; soma_str_put(ruta_ult, sizeof ruta_ult, &q2, ruta); }
    return 0;
}
int pres_png(int d, const char *ruta, int ancho, char *err, uint32_t emax)
{
    uint32_t p = 0; if (emax) err[0] = 0;
    if (!pres_actual() || d < 0 || d >= (int)P->n) { soma_str_put(err, emax, &p, "No hay esa diapositiva"); return -1; }
    if (ancho < 160 || ancho > 3840) ancho = 1920;
    int W = ancho, H = W * PR_ALTO / pr_ancho(P);
    uint32_t *b = (uint32_t *)kmalloc((size_t)W * H * 4u); size_t wk = png_work_size(W, H), cap = (size_t)W * H * 3u + 65536u;
    void *w = kmalloc(wk); uint8_t *o = (uint8_t *)kmalloc(cap); int r = -1;
    if (b && w && o) {
        pres_pinta(P, d, b, W, H, 0, 0);
        size_t n = png_encode_rgb(b, W, H, o, cap, w);
        if (n && pres_escribe_archivo(ruta, o, (uint32_t)n) == 0) r = 0; else soma_str_put(err, emax, &p, "No se pudo escribir la imagen");
    } else soma_str_put(err, emax, &p, "Sin memoria");
    if (b) kfree(b);
    if (w) kfree(w);
    if (o) kfree(o);
    return r;
}
int pres_pdf(const char *ruta, char *usada, uint32_t ucap, char *err, uint32_t emax)
{
    uint32_t p = 0; if (emax) err[0] = 0;
    if (!pres_actual()) { soma_str_put(err, emax, &p, "Sin memoria"); return -1; }
    char def[PR_RUTA]; if (!ruta || !*ruta) { ruta_def(def, sizeof def, ".pdf"); ruta = def; }
    int W = pr_ancho(P), H = PR_ALTO, wpt = P->ancho43 ? 720 : 960, hpt = 540;   /* 10" o 13,33" x 7,5": el tamano de pagina de PowerPoint */
    uint32_t *b = (uint32_t *)kmalloc((size_t)W * H * 4u);
    struct pdfw *pw = b ? pdfw_new(P->nombre, "SOMA Presentaciones") : 0;
    int r = -1, paginas = 0;
    if (b && pw) {
        int ok = 1;
        for (uint32_t i = 0; i < P->n && ok; i++) { if (P->d[i].oculta) continue; pres_pinta(P, (int)i, b, W, H, 0, 0); if (pdfw_page(pw, b, W, H, wpt, hpt) != 0) ok = 0; else paginas++; thread_yield(); }
        uint32_t n = 0; uint8_t *pdf = ok ? pdfw_finish(pw, &n) : 0; if (!ok) pdfw_free(pw);
        pw = 0;
        if (pdf && pres_escribe_archivo(ruta, pdf, n) == 0) r = 0; else soma_str_put(err, emax, &p, "No se pudo escribir el PDF");
        if (pdf) kfree(pdf);
    } else soma_str_put(err, emax, &p, "Sin memoria");
    if (pw) pdfw_free(pw);
    if (b) kfree(b);
    if (usada) { uint32_t q = 0; usada[0] = 0; soma_str_put(usada, ucap, &q, ruta); }
    char l[PR_RUTA + 64]; uint32_t q = 0; soma_str_put(l, sizeof l, &q, r == 0 ? "[PRESENTA] PDF: " : "[PRESENTA] PDF fallido: "); soma_str_put(l, sizeof l, &q, ruta);
    soma_str_put(l, sizeof l, &q, " ("); soma_str_put_dec(l, sizeof l, &q, (uint32_t)paginas); soma_str_put(l, sizeof l, &q, " paginas)\n"); kprint(l);
    return r;
}

/* ---- la orden "presenta" */
static const char *salta(const char *s) { while (*s == ' ') s++; return s; }
static const char *palabra(const char *s, char *d, uint32_t cap) { s = salta(s); uint32_t k = 0; while (*s && *s != ' ') { if (k + 1 < cap) d[k++] = *s; s++; } d[k] = 0; return salta(s); }
static int numero(const char **s, int *v)
{
    const char *a = salta(*s); int neg = 0; if (*a == '-') { neg = 1; a++; }
    if (*a < '0' || *a > '9') return 0;
    int r = 0; while (*a >= '0' && *a <= '9') { r = r * 10 + (*a - '0'); if (r > 1000000) return 0; a++; }
    *v = neg ? -r : r; *s = salta(a); return 1;
}
static int busca(const char *w, const char *(*nombre)(int), int n) { for (int k = 0; k < n; k++) if (soma_sbuf_eq(w, nombre(k))) return k; return -1; }
static const char *nom_tema(int i) { return pr_tema(i)->nombre; }
static int tema_de(const char *w)
{
    if (w[0] >= '0' && w[0] <= '9') { int v = 0; while (*w >= '0' && *w <= '9') v = v * 10 + (*w++ - '0'); return v < PR_TEMAS ? v : -1; }
    for (int i = 0; i < PR_TEMAS; i++) {                             /* por su nombre, sin mirar mayusculas ni tildes (la de Oceano) */
        const char *a = pr_tema(i)->nombre, *b = w; int ok = 1;
        while (*a && *b) {
            char x = *a, y = *b;
            if ((unsigned char)x == 0xC3 && (unsigned char)a[1] == 0xA9) { x = 'e'; a++; }
            if ((unsigned char)y == 0xC3 && (unsigned char)b[1] == 0xA9) { y = 'e'; b++; }
            if (x >= 'A' && x <= 'Z') x = (char)(x + 32);
            if (y >= 'A' && y <= 'Z') y = (char)(y + 32);
            if (x != y) { ok = 0; break; }
            a++; b++;
        }
        if (ok && !*a && !*b) return i;
    }
    (void)nom_tema; return -1;
}
/* el texto de la orden: "//" separa parrafos y un "+" al principio de un parrafo baja un nivel ("++" dos; en el shell ">" es redirigir) */
static void texto_de(const char *a, char *t, uint32_t cap)
{
    uint32_t k = 0; int ini = 1;
    while (*a && k + 2 < cap) {
        if (a[0] == '/' && a[1] == '/') { while (k && t[k - 1] == ' ') k--; t[k++] = '\n'; a += 2; while (*a == ' ') a++; ini = 1; continue; }
        if (ini && *a == '+') { t[k++] = '\t'; a++; if (*a == ' ') a++; continue; }
        ini = 0; t[k++] = *a++;
    }
    t[k] = 0;
}
static void lista(char *out, uint32_t max, uint32_t *p)
{
    soma_str_put(out, max, p, "presenta: \""); soma_str_put(out, max, p, P->nombre); soma_str_put(out, max, p, "\", ");
    soma_str_put_dec(out, max, p, P->n); soma_str_put(out, max, p, P->n == 1 ? " diapositiva, tema " : " diapositivas, tema ");
    soma_str_put(out, max, p, pr_tema(P->tema)->nombre); soma_str_put(out, max, p, P->ancho43 ? ", 4:3\n" : ", 16:9\n");
    for (uint32_t i = 0; i < P->n; i++) {
        const struct pr_diapo *dp = &P->d[i];
        soma_str_put(out, max, p, "  "); soma_str_put_dec(out, max, p, i + 1); soma_str_put(out, max, p, ". "); soma_str_put(out, max, p, pr_nombre_diseno(dp->diseno));
        int t = pr_hueco(dp, PR_P_TITULO);
        if (t >= 0 && dp->e[t].texto[0]) { soma_str_put(out, max, p, "  \""); for (uint32_t k = 0; dp->e[t].texto[k] && k < 60; k++) soma_str_putc(out, max, p, dp->e[t].texto[k] == '\n' ? ' ' : dp->e[t].texto[k]); soma_str_put(out, max, p, "\""); }
        soma_str_put(out, max, p, "  ("); soma_str_put_dec(out, max, p, dp->nelem); soma_str_put(out, max, p, " elementos, "); soma_str_put(out, max, p, pr_nombre_trans(dp->trans));
        if (dp->oculta) soma_str_put(out, max, p, ", oculta");
        soma_str_put(out, max, p, ")\n");
    }
}
static uint32_t color_de(const char *w, int *ok)
{
    *ok = 1;
    if (soma_sbuf_eq(w, "-") || soma_sbuf_eq(w, "nada")) return PR_NADA;
    if (soma_sbuf_eq(w, "tema")) return PR_NADA;
    if (w[0] == 't' && w[1] >= '0' && w[1] <= '7' && !w[2]) return PR_C((uint32_t)(w[1] - '0'));
    if (w[0] == '#') w++;
    uint32_t v = 0; int n = 0;
    for (; w[n]; n++) { char h = w[n]; int d = h >= '0' && h <= '9' ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 : h >= 'A' && h <= 'F' ? h - 'A' + 10 : -1; if (d < 0) { *ok = 0; return 0; } v = v << 4 | (uint32_t)d; }
    if (n != 6) *ok = 0;
    return v;
}
#define USO "uso: presenta nueva [nombre] | lista | tema <nombre|0-7> | formato 16:9|4:3 | diapo anade [tras] <diseno> | diapo quita|duplica <n> | " \
            "diapo mueve <n> <a> | diapo diseno <n> <diseno> | diapo trans <n> <trans> [ms] | diapo fondo <n> <rrggbb|tema> | diapo oculta <n> | notas <n> <texto> | " \
            "titulo <n> <texto> | texto <n> <texto> (// parrafo, + nivel) | subtitulo <n> <texto> | elem <n> anade texto|imagen|forma [forma] | elem <n> <e> pos <x> <y> <w> <h> | " \
            "elem <n> <e> texto|ruta <...> | elem <n> <e> relleno|borde|color <rrggbb|tN|-> | elem <n> <e> anim <anim> <orden> | elem <n> <e> quita | " \
            "elem <n> anade tabla|grafico [tipo] | elem <n> <e> datos <a::b // c::d> | celda <f> <c> <texto> | fila|columna mas|menos <k> | estilo cabecera bandas col1 | " \
            "tipo columnas|barras|lineas|tarta|anillo | valores si|no | alinea izquierda|centro|derecha|arriba|medio|abajo | pie <texto|-> | numeros si|no | logo <ruta|-> | " \
            "guarda [ruta] | abre <ruta.pres|.pptx> | pdf [ruta] | pptx [ruta] | png <n> <ruta> [ancho] | presentar [n] | ia <frase>\n"
int cmd_presenta(const char *args, char *out, uint32_t max)
{
    uint32_t p = 0; out[0] = 0;
    if (!pres_actual()) { soma_str_put(out, max, &p, "presenta: sin memoria\n"); return 1; }
    char w[24]; const char *a = palabra(args, w, sizeof w);
    int r = 0, n = 0;
#define MAL(t) do { soma_str_put(out, max, &p, "presenta: "); soma_str_put(out, max, &p, t); soma_str_put(out, max, &p, "\n"); return 1; } while (0)
#define DIAPO() do { if (!numero(&a, &n) || n < 1 || n > (int)P->n) MAL("esa diapositiva no existe"); n--; } while (0)
    if (soma_sbuf_eq(w, "lista")) { lista(out, max, &p); return 0; }
    if (!w[0]) { gui_open_presenta(); soma_str_put(out, max, &p, "presenta: ventana abierta\n"); return 0; }   /* SOMA_633: sin nada, la ventana */
    if (soma_sbuf_eq(w, "nueva")) { a = salta(a); pr_nueva(P, *a ? a : "Presentaci\xc3\xb3n", P->tema, P->ancho43); ruta_ult[0] = 0; }
    else if (soma_sbuf_eq(w, "presentar")) { int d = 1; if (*a) { if (!numero(&a, &d) || d < 1 || d > (int)P->n) MAL("esa diapositiva no existe"); }   /* SOMA_634 */
        pres_presentar(d - 1); soma_str_put(out, max, &p, "presenta: a pantalla completa (Esc sale)\n"); return 0; }
    else if (soma_sbuf_eq(w, "ia") || soma_sbuf_eq(w, "auto")) {   /* SOMA_636_PRES_IA: presenta ia <frase> */
        a = salta(a); if (!*a) MAL("uso: presenta ia <lo que quieras: 'sobre la energia solar, 8 diapositivas, estilo oceano'>");
        char frase[600]; uint32_t q = 0; frase[0] = 0; extern int pres_ia_quiere(const char *); extern int pres_ia_orbe(const char *, char *, uint32_t);
        if (!pres_ia_quiere(a)) soma_str_put(frase, sizeof frase, &q, "haz una presentacion sobre ");
        soma_str_put(frase, sizeof frase, &q, a);
        char r[400]; int k = pres_ia_orbe(frase, r, sizeof r); soma_str_put(out, max, &p, "presenta: "); soma_str_put(out, max, &p, r); soma_str_put(out, max, &p, "\n"); return k ? 1 : 0; }
    else if (soma_sbuf_eq(w, "ventana")) { gui_open_presenta(); soma_str_put(out, max, &p, "presenta: ventana abierta\n"); return 0; }   /* SOMA_633 */
    else if (soma_sbuf_eq(w, "tema")) { char t[24]; a = palabra(a, t, sizeof t); int k = tema_de(t); if (k < 0) MAL("temas: SOMA, Claro, Oceano, Bosque, Atardecer, Minimal, Corporativo, Pizarra"); pr_pon_tema(P, k); }
    else if (soma_sbuf_eq(w, "formato")) { char t[8]; a = palabra(a, t, sizeof t); if (soma_sbuf_eq(t, "4:3")) pr_pon_formato(P, 1); else if (soma_sbuf_eq(t, "16:9")) pr_pon_formato(P, 0); else MAL("formato 16:9 o 4:3"); }
    else if (soma_sbuf_eq(w, "diapo")) {
        char o[16]; a = palabra(a, o, sizeof o);
        if (soma_sbuf_eq(o, "anade") || soma_sbuf_eq(o, "a\xc3\xb1" "ade")) {
            int tras = (int)P->n; if (*a >= '0' && *a <= '9') { if (!numero(&a, &tras) || tras > (int)P->n) MAL("esa diapositiva no existe"); }
            char d[24]; a = palabra(a, d, sizeof d); int k = d[0] ? busca(d, pr_nombre_diseno, PR_D_N) : PR_D_TITULO_TEXTO;
            if (k < 0) MAL("disenos: portada, titulo-texto, dos-columnas, seccion, imagen-texto, solo-titulo, cita, blanco");
            r = pr_diapo_anade(P, tras - 1, k); if (r < 0) MAL("caben 100 diapositivas"); r = 0;
        }
        else if (soma_sbuf_eq(o, "quita")) { DIAPO(); r = pr_diapo_quita(P, n); }
        else if (soma_sbuf_eq(o, "duplica")) { DIAPO(); r = pr_diapo_duplica(P, n) < 0 ? -1 : 0; }
        else if (soma_sbuf_eq(o, "mueve")) { int b2; DIAPO(); if (!numero(&a, &b2)) MAL("uso: presenta diapo mueve <n> <a>"); r = pr_diapo_mueve(P, n, b2 - 1); }
        else if (soma_sbuf_eq(o, "diseno") || soma_sbuf_eq(o, "dise\xc3\xb1o")) { char d[24]; DIAPO(); a = palabra(a, d, sizeof d); int k = busca(d, pr_nombre_diseno, PR_D_N); if (k < 0) MAL("ese diseno no existe"); r = pr_diapo_diseno(P, n, k); }
        else if (soma_sbuf_eq(o, "trans")) { char d[16]; DIAPO(); a = palabra(a, d, sizeof d); int k = busca(d, pr_nombre_trans, PR_T_N), ms = 500; if (k < 0) MAL("transiciones: corte, fundido, empuja, barrido, zoom");
            if (*a) { if (!numero(&a, &ms) || ms > 5000) MAL("de 0 a 5000 ms"); } P->d[n].trans = (uint8_t)k; P->d[n].trans_ms = (uint16_t)ms; }
        else if (soma_sbuf_eq(o, "fondo")) { char d[16]; DIAPO(); a = palabra(a, d, sizeof d); int ok; uint32_t c = color_de(d, &ok); if (!ok) MAL("color: rrggbb o tema"); P->d[n].fondo = c; }
        else if (soma_sbuf_eq(o, "oculta")) { DIAPO(); P->d[n].oculta ^= 1; }
        else MAL("uso: presenta diapo anade|quita|duplica|mueve|diseno|trans|fondo|oculta");
    }
    else if (soma_sbuf_eq(w, "pie")) { const char *q = salta(a); uint32_t z = 0; P->pie[0] = 0; if (!soma_sbuf_eq(q, "-")) soma_str_put(P->pie, sizeof P->pie, &z, q); }   /* SOMA_639: el patron */
    else if (soma_sbuf_eq(w, "numeros")) { char m[8]; a = palabra(a, m, sizeof m); P->pie_num = (uint8_t)(soma_sbuf_eq(m, "si") || soma_sbuf_eq(m, "s\xc3\xad")); }
    else if (soma_sbuf_eq(w, "logo")) { const char *q = salta(a); uint32_t z = 0; P->logo[0] = 0; if (!soma_sbuf_eq(q, "-")) soma_str_put(P->logo, sizeof P->logo, &z, q); }
    else if (soma_sbuf_eq(w, "notas")) { DIAPO(); char t[PR_NOTAS]; texto_de(a, t, sizeof t); uint32_t q = 0; P->d[n].notas[0] = 0; soma_str_put(P->d[n].notas, PR_NOTAS, &q, t); }
    else if (soma_sbuf_eq(w, "titulo") || soma_sbuf_eq(w, "texto") || soma_sbuf_eq(w, "subtitulo")) {
        DIAPO(); int papel = soma_sbuf_eq(w, "titulo") ? PR_P_TITULO : soma_sbuf_eq(w, "subtitulo") ? PR_P_SUBTITULO : PR_P_CUERPO;
        int e = pr_hueco(&P->d[n], papel);
        if (e < 0 && papel == PR_P_CUERPO) e = pr_hueco(&P->d[n], PR_P_SUBTITULO);
        if (e < 0) MAL("esa diapositiva no tiene ese hueco (presenta diapo diseno, o elem)");
        char t[PR_TEXTO]; texto_de(a, t, sizeof t); r = pr_texto(P, n, e, t);
    }
    else if (soma_sbuf_eq(w, "elem")) {
        DIAPO(); char o[16]; const char *a0 = a; a = palabra(a, o, sizeof o);
        if (soma_sbuf_eq(o, "anade") || soma_sbuf_eq(o, "a\xc3\xb1" "ade")) {
            char t[16], f[16]; a = palabra(a, t, sizeof t); a = palabra(a, f, sizeof f);
            int tipo = soma_sbuf_eq(t, "texto") ? PR_E_TEXTO : soma_sbuf_eq(t, "imagen") ? PR_E_IMAGEN : soma_sbuf_eq(t, "forma") ? PR_E_FORMA
                     : soma_sbuf_eq(t, "tabla") ? PR_E_TABLA : soma_sbuf_eq(t, "grafico") ? PR_E_GRAFICO : 0;   /* SOMA_639_PRES_PRO */
            if (!tipo) MAL("elem <n> anade texto|imagen|forma [forma]|tabla|grafico [columnas|barras|lineas|tarta|anillo]");
            int e = pr_elem_anade(P, n, tipo); if (e < 0) MAL("caben 20 elementos por diapositiva");
            if (f[0] && tipo == PR_E_GRAFICO) { int k = busca(f, pr_nombre_grafico, PR_G_N); if (k < 0) { pr_elem_quita(P, n, e); MAL("graficos: columnas, barras, lineas, tarta, anillo"); } P->d[n].e[e].forma = (uint8_t)k; }
            else if (f[0] && tipo != PR_E_TABLA) { int k = busca(f, pr_nombre_forma, PR_F_N); if (k < 0) { pr_elem_quita(P, n, e); MAL("esa forma no existe"); } P->d[n].e[e].forma = (uint8_t)k; }
            soma_str_put(out, max, &p, "presenta: elemento "); soma_str_put_dec(out, max, &p, (uint32_t)e + 1); soma_str_put(out, max, &p, "\n");
        } else {
            int e; a = a0; if (!numero(&a, &e) || e < 1 || e > P->d[n].nelem) MAL("ese elemento no existe"); e--;
            struct pr_elem *el = &P->d[n].e[e]; a = palabra(a, o, sizeof o);
            if (soma_sbuf_eq(o, "pos")) { int x, y, ww, hh; if (!numero(&a, &x) || !numero(&a, &y) || !numero(&a, &ww) || !numero(&a, &hh) || ww < 1 || hh < 0 || ww > 8000 || hh > 8000 || x < -4000 || x > 6000 || y < -4000 || y > 6000) MAL("uso: elem <n> <e> pos <x> <y> <ancho> <alto>");
                el->x = (int16_t)x; el->y = (int16_t)y; el->w = (int16_t)ww; el->h = (int16_t)hh; }
            else if (soma_sbuf_eq(o, "texto")) { char t[PR_TEXTO]; texto_de(a, t, sizeof t); r = pr_texto(P, n, e, t); }
            else if (soma_sbuf_eq(o, "ruta")) { uint32_t q = 0; el->ruta[0] = 0; soma_str_put(el->ruta, PR_RUTA, &q, salta(a)); }
            else if (soma_sbuf_eq(o, "relleno") || soma_sbuf_eq(o, "borde") || soma_sbuf_eq(o, "color")) { char c[16]; a = palabra(a, c, sizeof c); int ok; uint32_t v = color_de(c, &ok); if (!ok) MAL("color: rrggbb, tN (del tema) o -");
                if (o[0] == 'r') el->relleno = v; else if (o[0] == 'b') el->borde = v; else el->color = v == PR_NADA ? PR_C(PR_CT_TEXTO) : v; }
            else if (soma_sbuf_eq(o, "tam")) { int v; if (!numero(&a, &v) || v < 6 || v > 400) MAL("tamano de 6 a 400"); el->tam = (uint16_t)v; }
            else if (soma_sbuf_eq(o, "anim")) { char an[16]; int ord = 1; a = palabra(a, an, sizeof an); int k = busca(an, pr_nombre_anim, PR_AN_N); if (k < 0) MAL("animaciones: nada, aparece, fundido, sube, zoom"); if (*a && (!numero(&a, &ord) || ord < 0 || ord > 99)) MAL("orden de 0 a 99"); el->anim = (uint8_t)k; el->anim_orden = (uint8_t)(k ? ord : 0); }
            else if (soma_sbuf_eq(o, "quita")) r = pr_elem_quita(P, n, e);
            /* SOMA_639_PRES_PRO: datos de tablas y graficos ("//" separa filas y "::" celdas), estilo, tipo, valores y alinear */
            else if (soma_sbuf_eq(o, "datos")) {
                if (el->tipo != PR_E_TABLA && el->tipo != PR_E_GRAFICO) MAL("datos: solo en tablas y graficos");
                char t[PR_TEXTO]; uint32_t k = 0; const char *q = salta(a);
                while (*q && k + 2 < sizeof t) {
                    if (q[0] == '/' && q[1] == '/') { while (k && t[k - 1] == ' ') k--; t[k++] = '\n'; q += 2; while (*q == ' ') q++; continue; }
                    if (q[0] == ':' && q[1] == ':') { while (k && t[k - 1] == ' ') k--; t[k++] = '\t'; q += 2; while (*q == ' ') q++; continue; }
                    t[k++] = *q++;
                }
                t[k] = 0; uint32_t z = 0; el->texto[0] = 0; soma_str_put(el->texto, PR_TEXTO, &z, t); }
            else if (soma_sbuf_eq(o, "celda")) { int fi, co; if (el->tipo != PR_E_TABLA && el->tipo != PR_E_GRAFICO) MAL("celda: solo en tablas y graficos");
                if (!numero(&a, &fi) || !numero(&a, &co) || fi < 1 || co < 1) MAL("uso: elem <n> <e> celda <fila> <columna> <texto>");
                if (pr_pon_celda(el->texto, PR_TEXTO, fi - 1, co - 1, salta(a)) != 0) MAL("no cabe (16 filas, 8 columnas)"); }
            else if (soma_sbuf_eq(o, "fila") || soma_sbuf_eq(o, "columna")) { char m[8]; int d0; a = palabra(a, m, sizeof m);
                if ((el->tipo != PR_E_TABLA && el->tipo != PR_E_GRAFICO) || (!soma_sbuf_eq(m, "mas") && !soma_sbuf_eq(m, "menos")) || !numero(&a, &d0)) MAL("uso: elem <n> <e> fila|columna mas|menos <cual>");
                int op = o[0] == 'f' ? (m[0] == 'm' && m[1] == 'a' ? PR_TC_FILA_MAS : PR_TC_FILA_MENOS) : (m[0] == 'm' && m[1] == 'a' ? PR_TC_COL_MAS : PR_TC_COL_MENOS);
                if (pr_tabla_cambia(el->texto, PR_TEXTO, op, d0 - 1) != 0) MAL("no se puede (16 filas y 8 columnas como mucho; al menos una)"); }
            else if (soma_sbuf_eq(o, "estilo")) { if (el->tipo != PR_E_TABLA) MAL("estilo: solo en tablas");
                uint8_t st = 0; char m[16]; while (*(a = salta(a))) { a = palabra(a, m, sizeof m); if (soma_sbuf_eq(m, "cabecera")) st |= PR_TB_CABECERA; else if (soma_sbuf_eq(m, "bandas")) st |= PR_TB_BANDAS; else if (soma_sbuf_eq(m, "col1")) st |= PR_TB_COL1; else if (!soma_sbuf_eq(m, "nada")) MAL("estilo: cabecera, bandas, col1 o nada"); }
                el->forma = st; }
            else if (soma_sbuf_eq(o, "tipo")) { char m[16]; a = palabra(a, m, sizeof m); int k = busca(m, pr_nombre_grafico, PR_G_N); if (el->tipo != PR_E_GRAFICO || k < 0) MAL("tipo: columnas, barras, lineas, tarta o anillo (en graficos)"); el->forma = (uint8_t)k; }
            else if (soma_sbuf_eq(o, "valores")) { char m[8]; a = palabra(a, m, sizeof m); if (soma_sbuf_eq(m, "si") || soma_sbuf_eq(m, "s\xc3\xad")) el->flags |= PR_NUMERADA; else el->flags &= (uint8_t)~PR_NUMERADA; }
            else if (soma_sbuf_eq(o, "alinea")) { char m[16]; a = palabra(a, m, sizeof m); static const char *const AL[6] = { "izquierda", "centro", "derecha", "arriba", "medio", "abajo" };
                int k = -1; for (int i = 0; i < 6; i++) if (soma_sbuf_eq(m, AL[i])) k = i;
                if (k < 0) MAL("alinea: izquierda, centro, derecha, arriba, medio o abajo");
                r = pr_elem_alinea(P, n, e, k); }
            else MAL("uso: elem <n> <e> pos|texto|ruta|relleno|borde|color|tam|anim|quita|datos|celda|fila|columna|estilo|tipo|valores|alinea");
        }
    }
    else if (soma_sbuf_eq(w, "guarda")) { char u[PR_RUTA]; if (pres_guarda(*salta(a) ? salta(a) : 0, u, sizeof u) != 0) MAL("no se pudo guardar"); soma_str_put(out, max, &p, "presenta: guardada en "); soma_str_put(out, max, &p, u); soma_str_put(out, max, &p, "\n"); return 0; }
    else if (soma_sbuf_eq(w, "abre")) { char e2[160]; const char *ru = salta(a); uint32_t L = 0; while (ru[L]) L++;   /* SOMA_635: tambien un .pptx */
        int pptx = L > 5 && (ru[L - 1] | 32) == 'x' && (ru[L - 2] | 32) == 't' && (ru[L - 3] | 32) == 'p' && (ru[L - 4] | 32) == 'p' && ru[L - 5] == '.';
        int av = 0; if ((pptx ? pres_importa_pptx(ru, &av, e2, sizeof e2) : pres_abre(ru, e2, sizeof e2)) != 0) MAL(e2);
        if (pptx && av) { soma_str_put(out, max, &p, "presenta: aviso: "); soma_str_put_dec(out, max, &p, (uint32_t)av); soma_str_put(out, max, &p, " cosas del PowerPoint no se han podido traer (tablas, graficos o demasiados elementos)\n"); } }
    else if (soma_sbuf_eq(w, "pptx")) { char u[PR_RUTA], e2[96]; if (pres_exporta_pptx(*salta(a) ? salta(a) : 0, u, sizeof u, e2, sizeof e2) != 0) MAL(e2); soma_str_put(out, max, &p, "presenta: PowerPoint en "); soma_str_put(out, max, &p, u); soma_str_put(out, max, &p, "\n"); return 0; }
    else if (soma_sbuf_eq(w, "pdf")) { char u[PR_RUTA], e2[96]; if (pres_pdf(*salta(a) ? salta(a) : 0, u, sizeof u, e2, sizeof e2) != 0) MAL(e2); soma_str_put(out, max, &p, "presenta: PDF en "); soma_str_put(out, max, &p, u); soma_str_put(out, max, &p, "\n"); return 0; }
    else if (soma_sbuf_eq(w, "png")) { char ru[PR_RUTA], e2[96]; int an = 1920; DIAPO(); a = palabra(a, ru, sizeof ru); if (!ru[0]) MAL("uso: presenta png <n> <ruta> [ancho]");
        if (*a) { (void)numero(&a, &an); }
        if (pres_png(n, ru, an, e2, sizeof e2) != 0) MAL(e2);
        soma_str_put(out, max, &p, "presenta: imagen en "); soma_str_put(out, max, &p, ru); soma_str_put(out, max, &p, "\n"); return 0; }
    else { soma_str_put(out, max, &p, USO); return 1; }
#undef DIAPO
#undef MAL
    if (r != 0) { soma_str_put(out, max, &p, "presenta: no se puede\n"); return 1; }
    pres_tocada();
    if (soma_sbuf_eq(w, "nueva")) pres_como_guardada();         /* SOMA_953_A_SALVO: vacia: nada que perder */
    lista(out, max, &p);
    return 0;
}

/* ---- SOMA_633_PRES_VENTANA: los archivos que se pueden abrir (o las imagenes que se pueden poner) */
static int termina(const char *n, const char *const *ext)
{
    uint32_t l = 0; while (n[l]) l++;
    for (int k = 0; ext[k]; k++) {
        uint32_t m = 0; while (ext[k][m]) m++;
        if (l < m) continue;
        int ok = 1; for (uint32_t i = 0; i < m; i++) { char c = n[l - m + i]; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if (c != ext[k][i]) { ok = 0; break; } }
        if (ok) return 1;
    }
    return 0;
}
static void mete(struct pres_arch *a, int max, int *n, const char *dir, const char *nom, uint64_t tam)
{
    if (*n >= max) return;
    struct pres_arch *x = &a[(*n)++]; uint32_t q = 0; x->ruta[0] = 0;
    soma_str_put(x->ruta, PR_RUTA, &q, dir); soma_str_putc(x->ruta, PR_RUTA, &q, '/'); soma_str_put(x->ruta, PR_RUTA, &q, nom);
    q = 0; x->nombre[0] = 0; soma_str_put(x->nombre, sizeof x->nombre, &q, nom); x->tam = tam;
}
int pres_archivos(int imagenes, struct pres_arch *a, int max)
{
    static const char *const EP[] = { ".pres", ".pptx", 0 }, *const EI[] = { ".png", ".jpg", ".jpeg", ".gif", ".bmp", ".webp", ".svg", 0 };
    const char *const *ext = imagenes ? EI : EP; int n = 0;
    if (acceso_usuario()) {
        static const int CI[] = { ACC_IMAGENES, ACC_DESCARGAS, ACC_DOCUMENTOS, -1 }, CP[] = { ACC_DOCUMENTOS, ACC_PROYECTOS, ACC_DESCARGAS, -1 };
        const int *c = imagenes ? CI : CP;
        struct exfat_dirent *e = (struct exfat_dirent *)kmalloc(sizeof *e * 128u);
        for (int k = 0; e && c[k] >= 0; k++) {
            char dir[96]; acceso_carpeta(c[k], dir, sizeof dir); int tot = 0;
            int m = unid_listar(dir, e, 128, &tot);
            for (int i = 0; i < m; i++) if (!e[i].is_dir && e[i].name[0] != '.' && termina(e[i].name, ext)) mete(a, max, &n, dir, e[i].name, e[i].size);
        }
        if (e) kfree(e);
    }
    int er = 0; struct bigfs *fs = bigfs_sys(&er);
    static const char *const DB[] = { "/presentaciones", "/montaje", "/grabaciones", 0 };
    for (int k = 0; fs && DB[k]; k++) {
        if (!imagenes && k) break;
        uint32_t dir, cur = 0; struct bigfs_stat st;
        if (bigfs_lookup(fs, DB[k], &dir) != (int)BIGFS_T_DIR) continue;
        while (n < max && bigfs_readdir(fs, dir, &cur, &st) == 1) if (st.type == BIGFS_T_FILE && termina(st.name, ext)) mete(a, max, &n, DB[k], st.name, st.size);
    }
    return n;
}

/* ================================================================== SOMA_635_PRES_PPTX: PowerPoint */
/* escribir: los bytes de cada imagen (y su tamano, del decodificador aislado) */
static const uint8_t *px_archivo(void *u, const char *ruta, uint32_t *n, char ext[8], uint32_t *w, uint32_t *h)
{
    (void)u; uint8_t *d = pres_lee_archivo(ruta, 48u << 20, n); if (!d) return 0;
    const char *e = ruta; for (const char *z = ruta; *z; z++) if (*z == '.') e = z + 1;
    uint32_t k = 0; for (; e[k] && k < 7; k++) { char c = e[k]; ext[k] = c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; } ext[k] = 0;
    if (!k || (ext[0] == 'j' && ext[1] == 'p' && ext[2] == 'e')) { ext[0] = 'j'; ext[1] = 'p'; ext[2] = 'g'; ext[3] = 0; }
    *w = *h = 0; (void)l_imagen(0, ruta, w, h);                                   /* su tamano (ya en la cache si se ha visto) */
    return d;
}
static void px_suelta(void *u, const uint8_t *d) { (void)u; kfree((void *)d); }
int pres_exporta_pptx(const char *ruta, char *usada, uint32_t ucap, char *err, uint32_t emax)
{
    uint32_t p = 0; if (emax) err[0] = 0;
    if (!pres_actual()) { soma_str_put(err, emax, &p, "Sin memoria"); return -1; }
    char def[PR_RUTA]; if (!ruta || !*ruta) { ruta_def(def, sizeof def, ".pptx"); ruta = def; }
    struct pr_pptx_fuente f = { 0, px_archivo, px_suelta };
    uint32_t n = 0; uint8_t *z = pr_escribe_pptx(P, &f, &n);
    int r = z && pres_escribe_archivo(ruta, z, n) == 0 ? 0 : -1;
    if (z) hj_free(z);
    if (r) soma_str_put(err, emax, &p, z ? "No se pudo escribir el archivo" : "Sin memoria para el PowerPoint");
    if (usada) { uint32_t q = 0; usada[0] = 0; soma_str_put(usada, ucap, &q, ruta); }
    char l[PR_RUTA + 64]; uint32_t q = 0; soma_str_put(l, sizeof l, &q, r == 0 ? "[PRESENTA] PowerPoint: " : "[PRESENTA] PowerPoint fallido: "); soma_str_put(l, sizeof l, &q, ruta);
    soma_str_put(l, sizeof l, &q, " ("); soma_str_put_dec(l, sizeof l, &q, n); soma_str_put(l, sizeof l, &q, " bytes)\n"); kprint(l);
    return r;
}
/* leer: en x86_64, en el servicio aislado; aqui solo llega el texto de SOMA y las imagenes, que se comprueban antes de usarlos */
int pres_importa_pptx(const char *ruta, int *avisos, char *err, uint32_t emax)
{
    uint32_t p = 0; if (emax) err[0] = 0; *avisos = 0;
    if (!pres_actual()) { soma_str_put(err, emax, &p, "Sin memoria"); return -1; }
    uint32_t n = 0; uint8_t *d = pres_lee_archivo(ruta, 48u << 20, &n);
    if (!d) { soma_str_put(err, emax, &p, "No se puede leer el archivo (o pasa de 48 MB)"); return -1; }
    uint8_t *res = 0; uint64_t rn = 0; int nimg = 0, r = -1;
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
    struct sbx_call *c = (struct sbx_call *)kmalloc(sizeof *c);
    if (!c) { kfree(d); soma_str_put(err, emax, &p, "Sin memoria"); return -1; }
    sbx_prepare(c, SBX_MIME_PRES, d, n, 0);
    int sr = sbx_svc_call(SBX_SVC_MIME, c, 60000);
    if (sr == 0 && c->out.status == 0) {
        if (c->out.val[0] != 0) { uint32_t L = c->out.inline_len < 150 ? c->out.inline_len : 150; char m[160]; for (uint32_t i = 0; i < L; ++i) m[i] = (char)(c->out.inline_data[i] < 32 ? ' ' : c->out.inline_data[i]); m[L] = 0; soma_str_put(err, emax, &p, m[0] ? m : "No se pudo leer el PowerPoint"); }
        else if (c->out.data_len > 12 && c->out.data_len < (160u << 20)) {
            res = (uint8_t *)kmalloc((size_t)c->out.data_len + 1u);
            if (res && sbx_copy_data(c, res, c->out.data_len) == 0) { rn = c->out.data_len; nimg = c->out.val[1]; *avisos = c->out.val[2]; } else { if (res) kfree(res); res = 0; soma_str_put(err, emax, &p, "Sin memoria"); }
        } else soma_str_put(err, emax, &p, "El lector aislado no devolvi\xc3\xb3 nada");
    } else soma_str_put(err, emax, &p, "El lector aislado no responde");
    sbx_release(c); kfree(c);
#else
    { static struct pr_pres q; static struct pr_medios m; char e2[160];
      if (pr_lee_pptx(&q, d, n, &m, avisos, e2, sizeof e2) != 0) soma_str_put(err, emax, &p, e2);
      else { uint32_t cap = 4u << 20; char *t = (char *)kmalloc(cap); int k = t ? pr_guarda(&q, t, cap) : -1;
             uint64_t tot = k > 0 ? (uint64_t)k + 1u : 0; for (int i = 0; i < m.n; i++) tot += 12u + m.m[i].n;
             res = k > 0 ? (uint8_t *)kmalloc((size_t)tot + 1u) : 0;
             if (res) { uint64_t o = (uint64_t)k; for (int i = 0; i < k; i++) res[i] = (uint8_t)t[i]; res[o++] = 0;
                        for (int i = 0; i < m.n; i++) { uint32_t l = m.m[i].n; for (int b = 0; b < 4; b++) res[o++] = (uint8_t)(l >> (8 * b)); for (int b = 0; b < 8; b++) res[o++] = (uint8_t)m.m[i].ext[b]; for (uint32_t b = 0; b < l; b++) res[o++] = m.m[i].d[b]; }
                        rn = o; nimg = m.n; }
             else soma_str_put(err, emax, &p, "Sin memoria");
             if (t) kfree(t);
             pr_medios_suelta(&m); } }
#endif
    kfree(d);
    if (!res) return -1;
    /* el texto de SOMA: se vuelve a leer y comprobar entero */
    uint32_t tl = 0; while (tl < rn && res[tl]) tl++;
    struct pr_pres *q = (struct pr_pres *)kmalloc(sizeof *q);
    if (!q || tl >= rn || pr_lee(q, (const char *)res, tl) != 0) { if (q) kfree(q); kfree(res); soma_str_put(err, emax, &p, "El PowerPoint no se pudo convertir"); return -1; }
    /* las imagenes: junto al archivo, en "<nombre>_imagenes/" */
    char dir[PR_RUTA]; { uint32_t k = 0; for (; ruta[k] && k + 1 < sizeof dir; k++) dir[k] = ruta[k]; dir[k] = 0; while (k && dir[k - 1] != '.' && dir[k - 1] != '/') k--; if (k && dir[k - 1] == '.') dir[k - 1] = 0; }
    uint32_t dl = 0; while (dir[dl]) dl++; soma_str_put(dir, sizeof dir, &dl, "_imagenes");
    if (unid_ruta(dir, 0) >= 0) (void)unid_mkdir(dir, 0);
    char nuevas[PR_MEDIOS][PR_RUTA]; int nn = 0; uint64_t o = (uint64_t)tl + 1u;
    for (int i = 0; i < nimg && i < PR_MEDIOS; i++) {
        if (o + 12u > rn) break;
        uint32_t l = (uint32_t)res[o] | (uint32_t)res[o + 1] << 8 | (uint32_t)res[o + 2] << 16 | (uint32_t)res[o + 3] << 24; o += 4;
        char ext[8]; for (int b = 0; b < 8; b++) { char c = (char)res[o + b]; ext[b] = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ? c : 0; } ext[7] = 0; if (!ext[0]) { ext[0] = 'b'; ext[1] = 'i'; ext[2] = 'n'; ext[3] = 0; } o += 8;
        if (l > rn - o) break;
        uint32_t k = 0; nuevas[nn][0] = 0; soma_str_put(nuevas[nn], PR_RUTA, &k, dir); soma_str_put(nuevas[nn], PR_RUTA, &k, "/imagen"); soma_str_put_dec(nuevas[nn], PR_RUTA, &k, (uint32_t)i + 1u); soma_str_putc(nuevas[nn], PR_RUTA, &k, '.'); soma_str_put(nuevas[nn], PR_RUTA, &k, ext);
        if (pres_escribe_archivo(nuevas[nn], res + o, l) != 0) nuevas[nn][0] = 0;
        nn++; o += l;
    }
    for (uint32_t s = 0; s < q->n; s++) for (int k = 0; k < q->d[s].nelem; k++) {   /* "pptx:N" -> la ruta guardada */
        struct pr_elem *e = &q->d[s].e[k];
        if (e->ruta[0] == 'p' && e->ruta[1] == 'p' && e->ruta[2] == 't' && e->ruta[3] == 'x' && e->ruta[4] == ':') {
            int i = 0; for (const char *z = e->ruta + 5; *z >= '0' && *z <= '9'; z++) i = i * 10 + (*z - '0');
            uint32_t w = 0; e->ruta[0] = 0; if (i < nn && nuevas[i][0]) soma_str_put(e->ruta, PR_RUTA, &w, nuevas[i]);
        } else if (e->ruta[0]) e->ruta[0] = 0;                                  /* ninguna otra ruta puede venir de fuera */
    }
    if (q->logo[0] == 'p' && q->logo[1] == 'p' && q->logo[2] == 't' && q->logo[3] == 'x' && q->logo[4] == ':') {   /* SOMA_639: el logo del patron, igual */
        int i = 0; for (const char *z = q->logo + 5; *z >= '0' && *z <= '9'; z++) i = i * 10 + (*z - '0');
        uint32_t w = 0; q->logo[0] = 0; if (i < nn && nuevas[i][0]) soma_str_put(q->logo, PR_RUTA, &w, nuevas[i]);
    } else q->logo[0] = 0;
    kfree(res);
    *P = *q; kfree(q); pres_tocada(); ruta_ult[0] = 0;                          /* se guarda como .pres (no se pisa el PowerPoint) */
    r = 0;
    char l[PR_RUTA + 80]; uint32_t w = 0; soma_str_put(l, sizeof l, &w, "[PRESENTA] PowerPoint abierto: "); soma_str_put(l, sizeof l, &w, ruta);
    soma_str_put(l, sizeof l, &w, " ("); soma_str_put_dec(l, sizeof l, &w, P->n); soma_str_put(l, sizeof l, &w, " diapositivas, "); soma_str_put_dec(l, sizeof l, &w, (uint32_t)nn); soma_str_put(l, sizeof l, &w, " imagenes, ");
    soma_str_put_dec(l, sizeof l, &w, (uint32_t)*avisos); soma_str_put(l, sizeof l, &w, " avisos)\n"); kprint(l);
    return r;
}
