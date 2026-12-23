/* SOMA_368_DOCUMENTOS: ver doc.h */
#include <stdint.h>
#include <stddef.h>
#include "doc.h"
#include "doc_fmt.h"
#include "fs.h"
#include "mem.h"
#include "bigfs.h"
#include "bigfs_glue.h"
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
#include "sandbox.h"
#endif
#include "acceso.h"
#ifndef WEB_HOST_TEST
#include "hora.h"                                                   /* SOMA_1060_CAMBIOS: cuando se hizo cada cambio */
#endif


#define NPASOS 60
#define PASOS_BYTES (32u << 20)
struct paso { struct dc_doc d; uint32_t bytes; };
struct doc_abierto {
    struct dc_doc d; char ruta[192]; uint32_t version, ver_guardada;
    struct paso des[NPASOS]; int nd;           /* deshacer: el mas reciente al final */
    struct paso reh[NPASOS]; int nr;
    int ult_tipo; uint32_t ult_ver;
    uint8_t sin_nombre;                        /* SOMA_483_HZ_DATOS: nuevo y aun sin guardar: al guardar toma el nombre de su primera linea */
};
static struct doc_abierto *g_doc[DOC_ABIERTOS];
static int g_actual = -1;
static uint32_t g_ver = 1;

/* ---------------------------------------------------------------- cadenas */
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) ++n; return n; }
static void put(char *o, uint32_t cap, uint32_t *p, const char *s) { if (!cap) return; uint32_t q = *p; if (q >= cap) { o[cap - 1] = 0; return; } while (s && *s && q + 1 < cap) o[q++] = *s++; o[q] = 0; *p = q; }   /* SOMA_642_GCC15 */
static void putn(char *o, uint32_t cap, uint32_t *p, int64_t v) { char b[24]; int n = 0; uint64_t u = v < 0 ? (uint64_t)(-v) : (uint64_t)v; if (v < 0) put(o, cap, p, "-"); do { b[n++] = (char)('0' + u % 10); u /= 10; } while (u && n < 22); while (n) { char c[2] = { b[--n], 0 }; put(o, cap, p, c); } }
static void cpy(char *d, uint32_t cap, const char *s) { uint32_t p = 0; if (cap) d[0] = 0; put(d, cap, &p, s); }
static char baja(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
static int emp(const char *s, const char *pre) { while (*pre) { if (baja(*s) != *pre) return 0; ++s; ++pre; } return 1; }
static const char *sin_blancos(const char *s) { while (*s == ' ') ++s; return s; }
static const char *palabra(const char *s, const char *w) { s = sin_blancos(s); uint32_t n = sl(w); if (!emp(s, w)) return 0; if (s[n] && s[n] != ' ') return 0; return sin_blancos(s + n); }
static int termina(const char *s, const char *suf) { uint32_t a = sl(s), b = sl(suf); if (b > a) return 0; for (uint32_t i = 0; i < b; ++i) if (baja(s[a - b + i]) != suf[i]) return 0; return 1; }
static int iguales(const char *a, const char *b) { while (*a && *a == *b) { ++a; ++b; } return !*a && !*b; }

/* ---------------------------------------------------------------- archivos */
static int formato_guardar(const char *r) { if (termina(r, ".pdf")) return 100; int f = dc_formato_nombre(r); return f == DCF_DESCONOCIDO ? 0 : f; }
/* Solo documentos (por extension) y, para escribir, solo en las carpetas de la persona: la orden no sirve para leer claves o
 * .conf ni para pisar archivos del sistema. */
int doc_ruta_valida(const char *r, int escribir)
{
    if (!r || r[0] != '/' || sl(r) >= 190) return 0;
    if (escribir ? !formato_guardar(r) : !dc_formato_nombre(r)) return 0;
    for (const char *z = r; *z; ++z) { if ((uint8_t)*z < 32 || *z == '\\') return 0; if (z[0] == '/' && z[1] == '.') return 0; }
    if (!escribir) return emp(r, "/usuario/") || emp(r, "/usb/") || emp(r, "/tmp/") || emp(r, "/workspace/");
    return emp(r, "/usuario/") || emp(r, "/usb/") || emp(r, "/tmp/");
}
static uint8_t *lee_archivo(const char *ruta, uint32_t *n, uint32_t max)
{
    *n = 0; int t = vfs_size(ruta);
    if (t >= 0) { if ((uint32_t)t > max) { *n = (uint32_t)t; return 0; } uint32_t k = 0; char *b = vfs_read_alloc(ruta, &k); if (b) { *n = k; return (uint8_t *)b; } }
    int e = 0; struct bigfs *fs = bigfs_sys(&e); uint32_t ino; struct bigfs_stat st;
    if (!fs || bigfs_lookup(fs, ruta, &ino) != (int)BIGFS_T_FILE || bigfs_stat(fs, ino, &st) < 0 || !st.size) return 0;
    if (st.size > max) { *n = (uint32_t)st.size; return 0; }
    uint8_t *b = (uint8_t *)kmalloc((size_t)st.size + 1u); if (!b) return 0;
    int64_t r = bigfs_read(fs, ino, 0, b, (uint32_t)st.size);
    if (r != (int64_t)st.size) { kfree(b); return 0; }
    b[st.size] = 0; *n = (uint32_t)st.size; return b;
}
/* SOMA_445_IMAGENES: los bytes de una imagen para insertarla (de /usuario, un USB o /tmp; se comprueba despues que lo sea) */
uint8_t *doc_lee_imagen(const char *ruta, uint32_t *n, char *msg, uint32_t cap)
{
    *n = 0; if (cap) msg[0] = 0;
    int ok = ruta && ruta[0] == '/';
    for (const char *z = ruta; ok && *z; ++z) if (z[0] == '.' && z[1] == '.') ok = 0;
    if (!ok) { cpy(msg, cap, "Escribe la ruta entera de la imagen (/usuario/...)."); return 0; }
    uint8_t *b = lee_archivo(ruta, n, DC_IMG_BYTES);
    if (!b) { cpy(msg, cap, *n ? "La imagen es demasiado grande (32 MB como mucho)." : "No encuentro esa imagen."); *n = 0; return 0; }
    return b;
}
/* el archivo de fuera -> texto "SOMA-DOC 4" (leido aislado en x86_64). 0 = bien */
static int a_texto_propio(const uint8_t *d, uint32_t n, int tipo, char **txt, uint32_t *tn, char *err, uint32_t cap)
{
    *txt = 0; *tn = 0;
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
    if (n > SBX_IN_MAX) { cpy(err, cap, "El archivo es demasiado grande."); return -1; }
    struct sbx_call *c = (struct sbx_call *)kmalloc(sizeof *c);
    if (!c) { cpy(err, cap, "Sin memoria."); return -2; }
    sbx_prepare(c, SBX_MIME_DOC, d, n, 0);
    c->in.arg[0] = tipo;
    int r = sbx_svc_call(SBX_SVC_MIME, c, 60000), res = -2;
    if (r == 0 && c->out.status == 0) {
        if (c->out.val[0] != 0) {
            uint32_t L = c->out.inline_len < 200 ? c->out.inline_len : 199; char m[200]; for (uint32_t i = 0; i < L; ++i) m[i] = (char)c->out.inline_data[i];
            m[L] = 0; for (uint32_t i = 0; i < L; ++i) if ((uint8_t)m[i] < 32) m[i] = ' ';
            cpy(err, cap, m[0] ? m : "No se pudo leer el archivo."); res = -1;
        } else if (c->out.data_len >= 11 && c->out.data_len < (256u << 20)) {
            char *b = (char *)kmalloc((size_t)c->out.data_len + 1u);
            if (b && sbx_copy_data(c, b, c->out.data_len) == 0) { b[c->out.data_len] = 0; *txt = b; *tn = (uint32_t)c->out.data_len; res = 0; }
            else { if (b) kfree(b); cpy(err, cap, "Sin memoria."); }
        } else cpy(err, cap, "El lector aislado no devolvi\303\263 nada.");
    } else cpy(err, cap, "El lector aislado no responde.");
    sbx_release(c); kfree(c);
    return res;
#else
    struct dc_doc x;
    int r = dc_lee_archivo(&x, d, n, tipo, err, cap);
    if (!r) {
        uint32_t c = dc_serializa_tam(&x); char *b = (char *)kmalloc(c);
        uint32_t k = b ? dc_serializa(&x, b, c) : 0;
        if (k) { *txt = b; *tn = k; } else { if (b) kfree(b); r = -2; cpy(err, cap, "Sin memoria."); }
    }
    dc_libera(&x);
    return r;
#endif
}
uint32_t doc_version(void) { return g_ver; }
struct dc_doc *doc_doc(int i) { return i >= 0 && i < DOC_ABIERTOS && g_doc[i] ? &g_doc[i]->d : 0; }
const char *doc_ruta(int i) { return i >= 0 && i < DOC_ABIERTOS && g_doc[i] ? g_doc[i]->ruta : ""; }
const char *doc_titulo(int i) { const char *r = doc_ruta(i), *t = r; for (; *r; ++r) if (*r == '/') t = r + 1; return t; }
int doc_cambiado(int i) { return i >= 0 && i < DOC_ABIERTOS && g_doc[i] && g_doc[i]->version != g_doc[i]->ver_guardada; }
void doc_toca(int i) { if (i >= 0 && i < DOC_ABIERTOS && g_doc[i]) { g_doc[i]->version++; ++g_ver; } }
int doc_actual(void) { return g_actual >= 0 && g_actual < DOC_ABIERTOS && g_doc[g_actual] ? g_actual : -1; }
void doc_pon_actual(int i) { if (i >= 0 && i < DOC_ABIERTOS && g_doc[i]) { g_actual = i; ++g_ver; } }
static int hueco(void) { for (int i = 0; i < DOC_ABIERTOS; ++i) if (!g_doc[i]) return i; return -1; }
const char *doc_carpeta(void)
{
    static char d[96];
    acceso_carpeta(ACC_DOCUMENTOS, d, sizeof d - 1);
    uint32_t n = 0; while (d[n]) n++;
    if (!n || d[n - 1] != '/') { d[n] = '/'; d[n + 1] = 0; }
    return d;
}
static struct doc_abierto *nuevo_abierto(void)
{
    struct doc_abierto *a = (struct doc_abierto *)kmalloc(sizeof *a);
    if (a) memset(a, 0, sizeof *a);
    return a;
}
/* SOMA_483_HZ_DATOS: un nombre que no pise nada: ni un archivo que ya existe ni otro documento abierto ("Documento 2.docx"...) */
static int ruta_ocupada(const char *r, const struct doc_abierto *yo)
{
    if (vfs_size(r) >= 0) return 1;
    for (int k = 0; k < DOC_ABIERTOS; ++k) if (g_doc[k] && g_doc[k] != yo) { const char *a = g_doc[k]->ruta, *b = r; while (*a && *a == *b) { ++a; ++b; } if (!*a && !*b) return 1; }
    return 0;
}
static void ruta_libre(char *r, uint32_t cap, const struct doc_abierto *yo)
{
    if (!ruta_ocupada(r, yo)) return;
    char base[192], ext[16]; cpy(base, sizeof base, r); ext[0] = 0;
    for (uint32_t k = sl(base); k > 0 && base[k - 1] != '/'; --k) if (base[k - 1] == '.') { cpy(ext, sizeof ext, base + k - 1); base[k - 1] = 0; break; }
    for (uint32_t n = 2; n < 1000; ++n) {
        uint32_t p = 0; r[0] = 0; put(r, cap, &p, base); put(r, cap, &p, " "); putn(r, cap, &p, (int)n); put(r, cap, &p, ext);
        if (!ruta_ocupada(r, yo)) return;
    }
}
int doc_nuevo(const char *nombre)
{
    int i = hueco(); if (i < 0) return -1;
    struct doc_abierto *a = nuevo_abierto(); if (!a) return -1;
    if (dc_nuevo(&a->d)) { kfree(a); return -1; }
    char nb[96]; cpy(nb, sizeof nb, nombre && nombre[0] ? nombre : "Documento");
    for (char *z = nb; *z; ++z) if (*z == '/' || *z == '\\' || *z == ':' || (uint8_t)*z < 32) *z = '_';
    uint32_t p = 0; put(a->ruta, sizeof a->ruta, &p, doc_carpeta()); put(a->ruta, sizeof a->ruta, &p, nb);
    if (!formato_guardar(a->ruta) || termina(a->ruta, ".pdf")) put(a->ruta, sizeof a->ruta, &p, ".docx");
    ruta_libre(a->ruta, sizeof a->ruta, a);                             /* SOMA_483_HZ_DATOS: antes, otro "Documento.docx" se pisaba */
    a->sin_nombre = !(nombre && nombre[0]);
    a->version = a->ver_guardada = 1;
    g_doc[i] = a; g_actual = i; ++g_ver;
    return i;
}
/* SOMA_458_CONVIERTE: las imagenes de fuera que dejo el lector ("[imagen: ruta, N mm]"), leidas junto al documento */
static void resuelve_imagenes(struct dc_doc *d, const char *ruta)
{
    char dir[192]; cpy(dir, sizeof dir, ruta); { uint32_t k = sl(dir); while (k && dir[k - 1] != '/') --k; dir[k] = 0; }
    int hechas = 0;
    for (uint32_t i = 0; i < d->np && hechas < 64; ++i) {
        struct dc_par *p = &d->p[i];
        for (uint32_t o = 0; o + 10 < p->n && hechas < 64; ++o) {
            if (p->t[o] != '[' || !emp(p->t + o, "[imagen: ")) continue;
            uint32_t a = o + 9, e = a; while (e < p->n && p->t[e] != ']' && e - a < 160) ++e;
            if (e >= p->n || p->t[e] != ']') continue;
            uint32_t ce = e, mm = 0;                                     /* ", 26 mm" */
            for (uint32_t q = a; q + 1 < e; ++q) if (p->t[q] == ',' && p->t[q + 1] == ' ') { ce = q; for (uint32_t z = q + 2; z < e && p->t[z] >= '0' && p->t[z] <= '9' && mm < 1000; ++z) mm = mm * 10 + (uint32_t)(p->t[z] - '0'); }
            char r[384]; uint32_t k = 0;
            if (p->t[a] != '/') { cpy(r, sizeof r, dir); k = sl(r); }
            if (k + (ce - a) + 1 >= sizeof r) continue;
            for (uint32_t q = a; q < ce; ++q) r[k++] = p->t[q];
            r[k] = 0;
            int ok = 1; for (const char *z = r; *z; ++z) if ((z[0] == '.' && z[1] == '.') || (uint8_t)*z < 32) ok = 0;
            if (!ok || !(emp(r, "/usuario/") || emp(r, "/usb/") || emp(r, "/tmp/") || emp(r, "/workspace/"))) continue;
            uint32_t n = 0; uint8_t *b = lee_archivo(r, &n, DC_IMG_BYTES);
            if (!b) continue;
            int w = 0, h = 0, f = dc_img_medidas(b, n, &w, &h);
            int32_t an = mm ? (int32_t)(mm * 5669u / 100u) : 0, al = an && w > 0 ? (int32_t)((int64_t)an * h / w) : 0;
            int img = f ? dc_img_nueva(d, b, n, an, al) : -1;
            kfree(b);
            if (img < 0) continue;
            uint16_t at = p->f[o];
            struct dc_pos x = { i, o }, y = { i, e + 1 };
            dc_borra(d, x, y);
            dc_inserta_img(d, x, img, at);
            p = &d->p[i]; ++hechas;
        }
    }
}
/* SOMA_458_CONVIERTE: un documento maquetado (LaTeX o HTML) -> uno editable nuevo, sin guardar, "<nombre>.docx" junto a el */
int doc_convierte(const uint8_t *src, uint32_t n, const char *ruta, char *msg, uint32_t cap)
{
    if (cap) msg[0] = 0;
    int tipo = dc_formato_nombre(ruta);
    if (tipo != DCF_HTML && tipo != DCF_TEX) { cpy(msg, cap, "Solo se convierten documentos LaTeX (.tex) o HTML (.html)."); return -1; }
    if (!src || !n) { cpy(msg, cap, "El documento maquetado est\303\241 vac\303\255o."); return -1; }
    if (n > DC_MAX_ENTRADA) { cpy(msg, cap, "El archivo es demasiado grande (48 MB como mucho)."); return -1; }
    int i = hueco(); if (i < 0) { cpy(msg, cap, "Hay 8 documentos abiertos: cierra alguno."); return -3; }
    char *txt; uint32_t tn;
    int r = a_texto_propio(src, n, tipo, &txt, &tn, msg, cap);
    if (r) return r;
    struct doc_abierto *a = nuevo_abierto();
    if (!a) { kfree(txt); cpy(msg, cap, "Sin memoria."); return -2; }
    r = dc_carga(&a->d, txt, tn);
    kfree(txt);
    if (r) { kfree(a); cpy(msg, cap, r == -4 ? "Sin memoria para el documento." : "El lector aislado devolvi\303\263 algo que no es un documento."); return -2; }
    resuelve_imagenes(&a->d, ruta);
    char base[192]; cpy(base, sizeof base, ruta);
    for (uint32_t k = sl(base); k > 0 && base[k - 1] != '/'; --k) if (base[k - 1] == '.') { base[k - 1] = 0; break; }
    for (int v = 1; v < 100; ++v) {                                    /* un nombre que no este abierto */
        uint32_t p = 0; a->ruta[0] = 0; put(a->ruta, sizeof a->ruta, &p, base);
        if (v > 1) { put(a->ruta, sizeof a->ruta, &p, "-"); putn(a->ruta, sizeof a->ruta, &p, v); }
        put(a->ruta, sizeof a->ruta, &p, ".docx");
        int usado = 0; for (int k = 0; k < DOC_ABIERTOS; ++k) if (g_doc[k] && iguales(g_doc[k]->ruta, a->ruta)) usado = 1;
        if (!usado) break;
    }
    a->version = 2; a->ver_guardada = 1;                               /* sin guardar */
    g_doc[i] = a; g_actual = i; ++g_ver;
    uint32_t p = 0; put(msg, cap, &p, tipo == DCF_TEX ? "LaTeX convertido en un documento editable: " : "HTML convertido en un documento editable: ");
    { const char *t = a->ruta; for (const char *z = a->ruta; *z; ++z) if (*z == '/') t = z + 1; put(msg, cap, &p, t); }
    put(msg, cap, &p, " (sin guardar).");
    return i;
}
int doc_abre(const char *ruta, char *msg, uint32_t cap)
{
    if (cap) msg[0] = 0;
    for (int i = 0; i < DOC_ABIERTOS; ++i) if (g_doc[i] && iguales(g_doc[i]->ruta, ruta)) { g_actual = i; ++g_ver; return i; }
    if (!doc_ruta_valida(ruta, 0)) { cpy(msg, cap, "Solo abro documentos: .docx, .odt, .md, .txt, .sdoc, .tex o .html (con la ruta entera, /usuario/...)."); return -1; }
    int i = hueco(); if (i < 0) { cpy(msg, cap, "Hay 8 documentos abiertos: cierra alguno."); return -3; }
    uint32_t n = 0; uint8_t *d = lee_archivo(ruta, &n, DC_MAX_ENTRADA);
    if (!d) { cpy(msg, cap, n ? "El archivo es demasiado grande (48 MB como mucho)." : "No encuentro ese archivo."); return -1; }
    int tipo = dc_formato_de(d, n, ruta);
    if (tipo == DCF_TEX || tipo == DCF_HTML) { int k = doc_convierte(d, n, ruta, msg, cap); kfree(d); return k; }   /* SOMA_458_CONVIERTE */
    if (!tipo) { kfree(d); cpy(msg, cap, termina(ruta, ".docx") || termina(ruta, ".odt") ? "Ese archivo no es un DOCX/ODT de verdad (\302\277un .doc antiguo renombrado?)." : "No s\303\251 leer ese archivo."); return -1; }
    char *txt; uint32_t tn;
    int r = a_texto_propio(d, n, tipo, &txt, &tn, msg, cap);
    kfree(d);
    if (r) return r;
    struct doc_abierto *a = nuevo_abierto();
    if (!a) { kfree(txt); cpy(msg, cap, "Sin memoria."); return -2; }
    r = dc_carga(&a->d, txt, tn);                                   /* lo que vuelve del servicio se vuelve a validar aqui */
    kfree(txt);
    if (r) { kfree(a); cpy(msg, cap, r == -4 ? "Sin memoria para el documento." : "El lector aislado devolvi\303\263 algo que no es un documento."); return -2; }
    cpy(a->ruta, sizeof a->ruta, ruta);
    a->version = a->ver_guardada = 1;
    g_doc[i] = a; g_actual = i; ++g_ver;
    return i;
}
static int guarda(struct dc_doc *d, int i, const char *ruta, char *msg, uint32_t cap);
/* SOMA_1060_CAMBIOS: Word, LibreOffice y SOMA guardan los cambios marcados; lo demas (PDF, HTML, LaTeX, Markdown, texto) sale como queda al aceptarlos */
int doc_guarda(int i, const char *ruta, char *msg, uint32_t cap)
{
    struct dc_doc *d = doc_doc(i), z; const char *r = ruta && ruta[0] ? ruta : d ? g_doc[i]->ruta : "";
    if (!d || !dc_cam_hay(d) || termina(r, ".docx") || termina(r, ".docm") || termina(r, ".odt") || termina(r, ".sdoc")) return guarda(d, i, ruta, msg, cap);
    if (dc_final(&z, d)) { cpy(msg, cap, "Sin memoria para escribir el archivo."); return -2; }
    int e = guarda(&z, i, ruta, msg, cap); dc_libera(&z);
    if (!e) { uint32_t p = sl(msg); put(msg, cap, &p, " (con los cambios aceptados; para conservarlos marcados, .docx u .odt)"); }
    return e;
}
static int guarda(struct dc_doc *d, int i, const char *ruta, char *msg, uint32_t cap)
{
    if (cap) msg[0] = 0;
    if (!d) { cpy(msg, cap, "No hay ning\303\272n documento abierto."); return -1; }
    const char *dst = ruta && ruta[0] ? ruta : g_doc[i]->ruta;
    int f = formato_guardar(dst);
    if (!f) { cpy(msg, cap, "Pon la extensi\303\263n: .docx (Word), .odt (LibreOffice), .pdf, .html, .tex, .md, .txt o .sdoc."); return -1; }
    if (termina(dst, ".docm")) { cpy(msg, cap, "Gu\303\241rdalo como .docx (SOMA no escribe macros)."); return -1; }
    if (!doc_ruta_valida(dst, 1)) { cpy(msg, cap, "Solo se guarda en /usuario/, en un USB o en /tmp/."); return -1; }
    dc_img_limpia(d);                                                  /* SOMA_445_IMAGENES: las borradas no se guardan */
    dc_notas_limpia(d);                                                /* SOMA_459_NOTAS: ni las notas sin llamada */
    char tit[128]; { const char *t = dst; for (const char *z = dst; *z; ++z) if (*z == '/') t = z + 1; cpy(tit, sizeof tit, t); for (char *z = tit + sl(tit); z > tit; --z) if (*z == '.') { *z = 0; break; } }
    uint8_t *b = 0; uint32_t n = 0; int pags = 0;
    if (f == DCF_DOCX) b = dc_escribe_docx(d, tit, &n);
    else if (f == DCF_ODT) b = dc_escribe_odt(d, tit, &n);
    else if (f == 100) b = doc_gui_pdf(d, tit, &n, &pags);
    else if (f == DCF_HTML) b = dc_escribe_html(d, tit, &n);           /* SOMA_458_CONVIERTE */
    else if (f == DCF_TEX) {
        b = dc_escribe_latex(d, tit, tit, &n);
        char base[192]; cpy(base, sizeof base, dst); for (uint32_t k = sl(base); k > 0 && base[k - 1] != '/'; --k) if (base[k - 1] == '.') { base[k - 1] = 0; break; }
        for (uint32_t k = 0; b && k < d->nimg; ++k) if (d->img[k].dat) {     /* las imagenes, aparte: <nombre>-imgN.png */
            char ri[224]; uint32_t p = 0; put(ri, sizeof ri, &p, base); put(ri, sizeof ri, &p, "-img"); putn(ri, sizeof ri, &p, k + 1);
            put(ri, sizeof ri, &p, d->img[k].fmt == DCIM_PNG ? ".png" : d->img[k].fmt == DCIM_GIF ? ".gif" : ".jpg");
            if (vfs_write(ri, (const char *)d->img[k].dat->b, d->img[k].dat->n) < 0) { kfree(b); b = 0; n = 0; break; }
            ++pags;
        }
    }
    else {
        uint32_t c = dc_serializa_tam(d) * 2 + 256; b = (uint8_t *)kmalloc(c);
        if (b) n = f == DCF_MD ? dc_a_markdown_img(d, (char *)b, c) : f == DCF_TXT ? dc_a_texto(d, (char *)b, c) : dc_serializa(d, (char *)b, c);
    }
    if (!b || !n) { if (b) kfree(b); cpy(msg, cap, "Sin memoria para escribir el archivo."); return -2; }
    int w = vfs_write(dst, (const char *)b, n); kfree(b);
    if (w < 0) { cpy(msg, cap, emp(dst, "/usuario/") ? "No se pudo escribir en /usuario (\302\277est\303\241 conectada tu unidad de usuario?). Prueba en /tmp/." : "No se pudo escribir el archivo."); return -1; }
    uint32_t p = 0;
    if (f == DCF_HTML || f == DCF_TEX) {                               /* SOMA_458_CONVIERTE: se exporta (el documento sigue siendo el suyo) */
        put(msg, cap, &p, f == DCF_HTML ? "Exportado a HTML: " : "Exportado a LaTeX: "); put(msg, cap, &p, dst);
        if (pags) { put(msg, cap, &p, " (y "); putn(msg, cap, &p, pags); put(msg, cap, &p, pags == 1 ? " imagen aparte)" : " im\303\241genes aparte)"); }
        put(msg, cap, &p, "."); ++g_ver; return 0;
    }
    if (f == 100) { put(msg, cap, &p, "PDF exportado a "); put(msg, cap, &p, dst); put(msg, cap, &p, " ("); putn(msg, cap, &p, pags); put(msg, cap, &p, pags == 1 ? " p\303\241gina)." : " p\303\241ginas)."); ++g_ver; return 0; }
    if (dst != g_doc[i]->ruta) cpy(g_doc[i]->ruta, sizeof g_doc[i]->ruta, dst);
    g_doc[i]->ver_guardada = g_doc[i]->version;
    g_doc[i]->sin_nombre = 0;                                          /* SOMA_483_HZ_DATOS: ya tiene nombre */
    put(msg, cap, &p, "Guardado en "); put(msg, cap, &p, dst);
    if (f == DCF_TXT) put(msg, cap, &p, " (texto: sin formato)");
    else if (f == DCF_MD) put(msg, cap, &p, " (Markdown: sin alineaci\303\263n)");
    put(msg, cap, &p, ".");
    ++g_ver;
    return 0;
}
/* SOMA_483_HZ_DATOS: al guardar por primera vez un documento nuevo (Ctrl+S), su nombre sale de su primera linea, como en los
 * procesadores de siempre: «Estimados senores» -> «Estimados senores.docx». Si ya existe un archivo asi, «... 2.docx». Nunca pisa. */
int doc_bautiza(int i)
{
    if (i < 0 || i >= DOC_ABIERTOS || !g_doc[i] || !g_doc[i]->sin_nombre) return 0;
    struct dc_doc *d = &g_doc[i]->d;
    char nb[64]; uint32_t n = 0;
    for (uint32_t k = 0; k < d->np && !n; ++k) {
        const char *t = d->p[k].t; uint32_t m = d->p[k].n, o = 0;
        while (o < m && (t[o] == ' ' || t[o] == '\t')) ++o;
        uint32_t ult_esp = 0;
        for (; o < m && n + 4 < 48; ++o) {
            uint8_t c = (uint8_t)t[o];
            if (c < 32 || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') { if (c < 32) break; c = ' '; }
            if (c == ' ') ult_esp = n;
            nb[n++] = (char)c;
        }
        if (o < m && ult_esp > 8) n = ult_esp;                       /* cortado en una palabra entera */
        {   uint32_t q = n; while (q && ((uint8_t)nb[q - 1] & 0xC0) == 0x80) --q;   /* no dejar media letra (UTF-8) al final */
            if (q && (uint8_t)nb[q - 1] >= 0xC0) { uint8_t c0 = (uint8_t)nb[q - 1]; uint32_t len = c0 >= 0xF0 ? 4 : c0 >= 0xE0 ? 3 : 2; if (n - (q - 1) < len) n = q - 1; } }
        while (n && (nb[n - 1] == ' ' || nb[n - 1] == '.' || nb[n - 1] == ',' || nb[n - 1] == ';' || nb[n - 1] == '-')) --n;
    }
    nb[n] = 0;
    if (!n) return 0;                                                  /* sin texto: se queda «Documento N» */
    char r[192]; uint32_t p = 0; r[0] = 0;
    { char dir[192]; cpy(dir, sizeof dir, g_doc[i]->ruta); uint32_t k = sl(dir); while (k && dir[k - 1] != '/') --k; dir[k] = 0; put(r, sizeof r, &p, dir); }
    put(r, sizeof r, &p, nb);
    { const char *e = g_doc[i]->ruta; for (const char *z = e; *z; ++z) if (*z == '.') e = z; put(r, sizeof r, &p, *e == '.' ? e : ".docx"); }
    ruta_libre(r, sizeof r, g_doc[i]);
    cpy(g_doc[i]->ruta, sizeof g_doc[i]->ruta, r);
    ++g_ver;
    return 1;
}
/* SOMA_1061_COMPARA: el archivo, leido aparte (sin abrirlo), con sus cambios aceptados */
int doc_compara(int i, const char *ruta, char *msg, uint32_t cap)
{
    struct dc_doc *d = doc_doc(i), x, z; if (cap) msg[0] = 0;
    if (!d) { cpy(msg, cap, "No hay ning\303\272n documento abierto."); return -1; }
    if (dc_cam_hay(d)) { cpy(msg, cap, "Este documento ya tiene cambios marcados: ac\303\251ptalos o rech\303\241zalos antes de comparar."); return -1; }
    if (!doc_ruta_valida(ruta, 0)) { cpy(msg, cap, "Solo comparo con documentos: .docx, .odt, .md, .txt o .sdoc (con la ruta entera)."); return -1; }
    uint32_t n = 0, tn = 0; uint8_t *b = lee_archivo(ruta, &n, DC_MAX_ENTRADA); char *txt = 0;
    if (!b) { cpy(msg, cap, n ? "El archivo es demasiado grande (48 MB como mucho)." : "No encuentro ese archivo."); return -1; }
    int tipo = dc_formato_de(b, n, ruta), r = tipo ? a_texto_propio(b, n, tipo, &txt, &tn, msg, cap) : -1; kfree(b);
    if (r) { if (!msg[0]) cpy(msg, cap, "No s\303\251 leer ese archivo."); return r; }
    r = dc_carga(&x, txt, tn); kfree(txt); if (r) { cpy(msg, cap, "Ese archivo no es un documento."); return -2; }
    r = dc_final(&z, &x); dc_libera(&x); if (r) { cpy(msg, cap, "Sin memoria."); return -2; }
    const char *nom = ruta; for (const char *q = ruta; *q; ++q) if (*q == '/') nom = q + 1;
    char fe[24]; doc_fecha(fe); struct dc_pos a = { 0, 0 };
    doc_paso(i, 0); int k = dc_rev_nueva(d, nom, fe); if (k >= 0) d->rastreo = (uint16_t)(k + 1);
    r = k < 0 ? -1 : dc_compara(d, a, dc_fin(d), &z, 0); d->rastreo = 0; dc_libera(&z); doc_toca(i);
    if (r) { (void)doc_deshace(i); cpy(msg, cap, "Sin memoria para comparar."); return -2; }
    uint32_t c = dc_cam_cuantos(d), p = 0;
    if (!c) put(msg, cap, &p, "Los dos documentos dicen lo mismo."); else { putn(msg, cap, &p, c); put(msg, cap, &p, c == 1 ? " diferencia con " : " diferencias con "); put(msg, cap, &p, nom); put(msg, cap, &p, ", marcadas: aceptarla" ); if (c > 1) put(msg, cap, &p, "s"); put(msg, cap, &p, " todas deja el texto de ese archivo."); }
    return (int)c;
}
static void pasos_libera(struct paso *p, int *n) { for (int k = 0; k < *n; ++k) dc_libera(&p[k].d); *n = 0; }
int doc_cierra(int i)
{
    if (i < 0 || i >= DOC_ABIERTOS || !g_doc[i]) return -1;
    pasos_libera(g_doc[i]->des, &g_doc[i]->nd); pasos_libera(g_doc[i]->reh, &g_doc[i]->nr);
    dc_libera(&g_doc[i]->d); kfree(g_doc[i]); g_doc[i] = 0;
    if (g_actual == i) { g_actual = -1; for (int k = 0; k < DOC_ABIERTOS; ++k) if (g_doc[k]) { g_actual = k; break; } }
    ++g_ver; return 0;
}

/* ---------------------------------------------------------------- deshacer */
static uint32_t peso(const struct dc_doc *d) { uint32_t b = d->np * (uint32_t)sizeof(struct dc_par) + 64; for (uint32_t i = 0; i < d->np; ++i) b += d->p[i].cap * 3; return b + d->nat * (uint32_t)sizeof(struct dc_atr); }   /* SOMA_431_FORMATO: 2 bytes de atributo por byte */
static void empuja(struct paso *p, int *n, const struct dc_doc *d)
{
    if (*n == NPASOS) { dc_libera(&p[0].d); memmove(&p[0], &p[1], (NPASOS - 1) * sizeof p[0]); --*n; }
    uint32_t total = 0; for (int k = 0; k < *n; ++k) total += p[k].bytes;
    uint32_t b = peso(d);
    while (*n && total + b > PASOS_BYTES) { total -= p[0].bytes; dc_libera(&p[0].d); memmove(&p[0], &p[1], (size_t)(*n - 1) * sizeof p[0]); --*n; }
    if (dc_copia(&p[*n].d, d)) return;
    p[*n].bytes = b; ++*n;
}
/* SOMA_1060_CAMBIOS: con que se marca lo que se edite desde ahora: quien usa SOMA y la hora, en tramos de diez minutos (una revision por tramo) */
void doc_fecha(char *o)
{
#ifdef WEB_HOST_TEST
    uint32_t v[6] = { 2026, 12, 23, 17, 5, 0 };                      /* (las pruebas del anfitrion: una fecha fija) */
#else
    struct rtc_time t; hora_utc(&t); uint32_t v[6] = { t.year, t.month, t.day, t.hour, t.min, t.sec };
#endif
    int an[6] = { 4, 2, 2, 2, 2, 2 }; const char sep[6] = { '-', '-', 'T', ':', ':', 'Z' };
    int k = 0; for (int i = 0; i < 6; i++) { for (int q = an[i] - 1; q >= 0; q--) { uint32_t d = v[i]; for (int z = 0; z < q; z++) d /= 10; o[k++] = (char)('0' + d % 10); } o[k++] = sep[i]; }
    o[k] = 0;
}
static void rastrea(struct dc_doc *d)
{
    d->rastreo = 0; if (!d->marcar) return;
    char f[24]; doc_fecha(f);
    for (uint32_t k = d->nrev; k-- > 0; ) if (!d->rev[k].autor[0]) { int m = 1; for (int q = 0; q < 15; q++) if (d->rev[k].fecha[q] != f[q]) m = 0; if (m) { d->rastreo = (uint16_t)(k + 1); return; } break; }
    int r = dc_rev_nueva(d, "", f); if (r >= 0) d->rastreo = (uint16_t)(r + 1);
}
void doc_marca(int i, int on)
{
    struct doc_abierto *a = i >= 0 && i < DOC_ABIERTOS ? g_doc[i] : 0; if (!a || a->d.marcar == !!on) return;
    a->d.marcar = (uint8_t)!!on; rastrea(&a->d); a->ult_tipo = 0; ++a->version; ++g_ver;
}
void doc_paso(int i, int tipo)
{
    struct doc_abierto *a = i >= 0 && i < DOC_ABIERTOS ? g_doc[i] : 0; if (!a) return;
    rastrea(&a->d);                                                   /* SOMA_1060_CAMBIOS */
    if (tipo && tipo == a->ult_tipo && a->ult_ver == a->version && a->nd) { a->ult_ver = a->version + 1; return; }   /* sigue la misma racha (p. ej. escribir) */
    empuja(a->des, &a->nd, &a->d);
    pasos_libera(a->reh, &a->nr);
    a->ult_tipo = tipo; a->ult_ver = a->version + 1;
}
static int cambia(int i, struct paso *de, int *nde, struct paso *a, int *na)
{
    struct doc_abierto *x = i >= 0 && i < DOC_ABIERTOS ? g_doc[i] : 0; if (!x || !*nde) return 0;
    empuja(a, na, &x->d); uint8_t marcar = x->d.marcar;
    dc_libera(&x->d);
    x->d = de[*nde - 1].d; --*nde;                                   /* el paso pasa a ser el documento (sin copiar) */
    x->d.marcar = marcar; rastrea(&x->d);                            /* SOMA_1060: deshacer no enciende ni apaga el marcar */
    x->version++; x->ult_tipo = 0; ++g_ver;
    return 1;
}
int doc_deshace(int i) { struct doc_abierto *x = i >= 0 && i < DOC_ABIERTOS ? g_doc[i] : 0; return x ? cambia(i, x->des, &x->nd, x->reh, &x->nr) : 0; }
int doc_rehace(int i) { struct doc_abierto *x = i >= 0 && i < DOC_ABIERTOS ? g_doc[i] : 0; return x ? cambia(i, x->reh, &x->nr, x->des, &x->nd) : 0; }
int doc_puede(int i, int rehacer) { struct doc_abierto *x = i >= 0 && i < DOC_ABIERTOS ? g_doc[i] : 0; return x ? (rehacer ? x->nr : x->nd) > 0 : 0; }
char *doc_markdown(int i, uint32_t *n)
{
    struct dc_doc *d = doc_doc(i); *n = 0; if (!d) return 0;
    struct dc_doc z; int fin = dc_cam_hay(d); if (fin) { if (dc_final(&z, d)) return 0; d = &z; }   /* SOMA_1060: sin lo borrado */
    uint32_t c = dc_serializa_tam(d) * 2 + 256; char *b = (char *)kmalloc(c);
    if (b) *n = dc_a_markdown(d, b, c);
    if (fin) dc_libera(&z);
    return b;
}

/* ---------------------------------------------------------------- la orden `textos` */
static const char *AYUDA =
    "Procesador de textos. Abre y guarda DOCX (Word), ODT (LibreOffice), Markdown y texto; exporta a PDF.\n"
    "  textos                        documentos abiertos\n"
    "  textos nuevo [nombre] | abrir <archivo> | guardar [archivo.docx|.odt|.pdf|.md|.txt] | cerrar | doc <n>\n"
    "  textos ver [n[-m]]            los parrafos numerados (en Markdown)\n"
    "  textos escribe <texto>        a\303\261ade al final (Markdown: # titulo, - lista, **negrita**; \\n = parrafo nuevo)\n"
    "  textos inserta <n> <texto> | cambia <n> <texto> | borra <n[-m]>\n"
    "  textos estilo <n[-m]> normal|titulo1|titulo2|titulo3|vinetas|numerada|cita\n"
    "  textos alinea <n[-m]> izquierda|centro|derecha|justificado\n"
    "  textos formato <n[-m]> [negrita] [cursiva] [subrayado] [tachado] [superindice|subindice] [serif|sans|mono]\n"
    "                 [<tamano>pt] [color <nombre|#RRGGBB>] [resaltado <nombre|#RRGGBB>] | sin   (sin = quita el formato)\n"
    "  textos pagina [a4|a5|carta|oficio] [vertical|horizontal] [margenes <cm> [<cm> <cm> <cm>]] [empieza <n>] [primera si|no]\n"
    "  textos encabezado|pie [izquierda|centro|derecha] <texto> | quitar   ({pagina} y {paginas}: los numeros) | pie numero\n"
    "  textos buscar <texto> | reemplazar <texto> por <otro> | cuenta | deshacer | rehacer\n"
    "  textos ortografia [palabra...] | ortografia anadir|quitar <palabra> | ortografia personal\n"   /* SOMA_454_ORTOGRAFIA */
    "  textos vinculos               los vinculos (con textos escribe: [texto](https://...))\n"   /* SOMA_455_VINCULOS */
    "  textos indice [n]             el indice de los titulos (delante del parrafo n; si ya hay uno, lo actualiza)\n"   /* SOMA_456_INDICE */
    "  textos nota <n> <texto>       una nota al pie al final del parrafo n (con textos escribe: texto[^1] y [^1]: la nota)\n"   /* SOMA_459_NOTAS */
    "  textos comentarios            los comentarios del documento (con su texto y su autor)\n"
    "  textos comparar <archivo>     las diferencias con otro documento, como cambios marcados\n"
    "  textos cambios [marcar si|no] | cambios aceptar|rechazar [n]   control de cambios (sin n, todos)\n";   /* SOMA_1060_CAMBIOS */   /* SOMA_934_COMENTARIOS */
static const char *ruta_entera(const char *r, char *b, uint32_t cap)
{
    if (!*r || *r == '/') return r;
    uint32_t p = 0; b[0] = 0; put(b, cap, &p, doc_carpeta()); put(b, cap, &p, r);
    if (vfs_size(b) >= 0 || !emp(r, "documentos/")) return b;
    p = 0; b[0] = 0; put(b, cap, &p, "/usuario/"); put(b, cap, &p, r);      /* "Documentos/x.docx" */
    return b;
}
static const char *rango(const char *s, uint32_t np, uint32_t *a, uint32_t *b)   /* "3", "3-5" (1 = el primero) -> indices */
{
    s = sin_blancos(s); uint32_t x = 0, y; int k = 0;
    while (*s >= '0' && *s <= '9' && k < 7) { x = x * 10 + (uint32_t)(*s++ - '0'); ++k; }
    if (!k || !x || x > np) return 0;
    y = x;
    if (*s == '-' || *s == ':') { ++s; y = 0; k = 0; while (*s >= '0' && *s <= '9' && k < 7) { y = y * 10 + (uint32_t)(*s++ - '0'); ++k; } if (!k || y < x) return 0; if (y > np) y = np; }
    if (*s && *s != ' ') return 0;
    *a = x - 1; *b = y - 1;
    return sin_blancos(s);
}
/* texto de la orden -> documento (Markdown; "\n" escrito como dos caracteres tambien parte el parrafo) */
static int de_orden(struct dc_doc *x, const char *t)
{
    uint32_t n = sl(t); char *b = (char *)kmalloc(n + 1); if (!b) return -1;
    uint32_t k = 0; for (uint32_t i = 0; i < n; ++i) { if (t[i] == '\\' && t[i + 1] == 'n') { b[k++] = '\n'; b[k++] = '\n'; ++i; if (k + 2 > n) break; continue; } b[k++] = t[i]; }
    if (k > n) k = n;
    int r = dc_de_markdown(x, b, k); kfree(b); return r;
}
static void ver(const struct dc_doc *d, uint32_t a, uint32_t b, char *out, uint32_t max, uint32_t *p)
{
    char *tmp = (char *)kmalloc(DC_MAXN * 2 + 64); if (!tmp) return;
    for (uint32_t i = a; i <= b && i < d->np; ++i) {
        struct dc_doc uno = *d; uno.p = (struct dc_par *)&d->p[i]; uno.np = 1; uno.cap = 1;   /* SOMA_431_FORMATO: con la tabla de atributos */
        struct dc_par vf; int sin = dc_par_final(&vf, d, i); if (sin) uno.p = &vf;   /* SOMA_1060_CAMBIOS: sin lo borrado */
        uint32_t k = dc_a_markdown(&uno, tmp, DC_MAXN * 2 + 64); if (sin) dc_par_suelta(&vf);
        while (k && (tmp[k - 1] == '\n')) tmp[--k] = 0;
        if (k > 600) { tmp[600] = 0; cpy(tmp + 597, 4, "\342\200\246"); }
        putn(out, max, p, (int64_t)i + 1); put(out, max, p, d->p[i].alin == DCA_CENTRO ? " [centro] " : d->p[i].alin == DCA_DER ? " [derecha] " : d->p[i].alin == DCA_JUST ? " [justificado] " : " ");
        put(out, max, p, tmp[0] ? tmp : "(vac\303\255o)"); put(out, max, p, "\n");
        if (*p + 700 >= max) { put(out, max, p, "\342\200\246 (textos ver <n-m> para el resto)\n"); break; }
    }
    kfree(tmp);
}
/* SOMA_440_PAGINA: la pagina, el encabezado y el pie */
static void cm_put(char *out, uint32_t max, uint32_t *p, uint32_t tw) { uint32_t v = (tw * 127 + 360) / 720;   /* centesimas de cm */ putn(out, max, p, v / 100); put(out, max, p, ","); char c[3] = { (char)('0' + v / 10 % 10), (char)('0' + v % 10), 0 }; put(out, max, p, c); }
static void pag_ver(const struct dc_doc *d, char *out, uint32_t max, uint32_t *p)
{
    struct dc_pag g; dc_pag_de(d, &g);
    static const struct { uint16_t w, h; const char *n; } T[] = { { 11906, 16838, "A4" }, { 8391, 11906, "A5" }, { 12240, 15840, "Carta" }, { 12240, 20160, "Oficio" } };
    const char *nom = 0; for (uint32_t k = 0; k < 4; ++k) if ((g.ancho == T[k].w && g.alto == T[k].h) || (g.ancho == T[k].h && g.alto == T[k].w)) nom = T[k].n;
    put(out, max, p, "P\303\241gina: "); if (nom) put(out, max, p, nom); else { cm_put(out, max, p, g.ancho); put(out, max, p, " x "); cm_put(out, max, p, g.alto); put(out, max, p, " cm"); }
    put(out, max, p, g.ancho > g.alto ? ", horizontal" : ", vertical"); put(out, max, p, ". M\303\241rgenes (cm): arriba "); cm_put(out, max, p, g.sup);
    put(out, max, p, ", abajo "); cm_put(out, max, p, g.inf); put(out, max, p, ", izquierda "); cm_put(out, max, p, g.izq); put(out, max, p, ", derecha "); cm_put(out, max, p, g.der); put(out, max, p, ".\n");
    static const char *const ZN[DCZ_N] = { "Encabezado", "Pie", "Encabezado de la primera", "Pie de la primera" };
    for (int z = 0; z < DCZ_N; ++z) {
        const struct dc_doc *x = d->zona[z]; if (dc_zona_vacia(x)) continue;
        if (z >= DCZ_CAB1 && !(g.marcas & DCG_PRIMERA)) continue;
        put(out, max, p, ZN[z]); put(out, max, p, ": ");
        for (uint32_t i = 0; i < x->np && i < 4; ++i) { if (i) put(out, max, p, " / "); const struct dc_par *q = &x->p[i];
            for (uint32_t o = 0; o < q->n && *p + 16 < max; ) { int k = dc_campo(q, o); if (k) { put(out, max, p, k == DCK_PAG ? "{pagina}" : "{paginas}"); o += 3; continue; } if (dc_img_en(q, o)) { put(out, max, p, "[imagen]"); o += 3; continue; } char c[2] = { q->t[o], 0 }; put(out, max, p, c); ++o; } }
        put(out, max, p, "\n");
    }
    if (g.marcas & DCG_PRIMERA) put(out, max, p, "La primera p\303\241gina lleva su propio encabezado y pie.\n");
    if (g.inicio != 1) { put(out, max, p, "La numeraci\303\263n empieza en el "); putn(out, max, p, g.inicio); put(out, max, p, ".\n"); }
}
static int cm_lee(const char **t, uint16_t *v)                    /* "2,5" o "2.5" (cm) -> twips */
{
    const char *s = sin_blancos(*t); uint32_t e = 0, f = 0, div = 1; int hay = 0;
    while (*s >= '0' && *s <= '9' && e < 1000) { e = e * 10 + (uint32_t)(*s++ - '0'); hay = 1; }
    if (*s == ',' || *s == '.') { ++s; while (*s >= '0' && *s <= '9') { if (div < 1000) { f = f * 10 + (uint32_t)(*s - '0'); div *= 10; } ++s; hay = 1; } }
    if (!hay) return 0;
    if (s[0] == 'c' && s[1] == 'm') s += 2;
    uint64_t tw = (((uint64_t)e * div + f) * 72000u + 63u * div) / (127u * div);
    *v = (uint16_t)(tw > DC_MAXMED ? DC_MAXMED : tw); *t = s; return 1;
}
static int zona_texto(struct dc_doc *d, int z, const char *t)    /* el texto de la orden -> el encabezado o pie z */
{
    int al = DCA_IZQ; const char *q;
    if ((q = palabra(t, "izquierda"))) { al = DCA_IZQ; t = q; } else if ((q = palabra(t, "centro")) || (q = palabra(t, "centrado"))) { al = DCA_CENTRO; t = q; } else if ((q = palabra(t, "derecha"))) { al = DCA_DER; t = q; }
    char b[400]; uint32_t k = 0;
    for (; *t && k + 4 < sizeof b; ++t) {
        if (emp(t, "{paginas}") || emp(t, "{p\303\241ginas}")) { b[k++] = (char)0xEE; b[k++] = (char)0x80; b[k++] = (char)0x81; t += emp(t, "{paginas}") ? 8 : 9; continue; }
        if (emp(t, "{pagina}") || emp(t, "{p\303\241gina}")) { b[k++] = (char)0xEE; b[k++] = (char)0x80; b[k++] = (char)0x80; t += emp(t, "{pagina}") ? 7 : 8; continue; }
        b[k++] = *t;
    }
    dc_zona_quita(d, z);
    struct dc_doc *x = dc_zona(d, z, 1); if (!x) return -1;
    struct dc_pos o = { 0, 0 }; dc_inserta(x, o, b, k, 0); dc_alin(x, 0, x->np - 1, al);
    return 0;
}
static int estilo_de(const char *s)
{
    if (emp(s, "normal") || emp(s, "texto") || emp(s, "parrafo") || emp(s, "p\303\241rrafo")) return DCE_NORMAL;
    if (emp(s, "titulo1") || emp(s, "t\303\255tulo1") || emp(s, "titulo 1") || emp(s, "t\303\255tulo 1") || emp(s, "h1") || iguales(s, "titulo") || iguales(s, "t\303\255tulo")) return DCE_T1;
    if (emp(s, "titulo2") || emp(s, "t\303\255tulo2") || emp(s, "titulo 2") || emp(s, "t\303\255tulo 2") || emp(s, "h2") || emp(s, "subtitulo") || emp(s, "subt\303\255tulo")) return DCE_T2;
    if (emp(s, "titulo3") || emp(s, "t\303\255tulo3") || emp(s, "titulo 3") || emp(s, "t\303\255tulo 3") || emp(s, "h3")) return DCE_T3;
    if (emp(s, "vi\303\261eta") || emp(s, "vineta") || emp(s, "lista") || emp(s, "puntos")) return DCE_VINETA;
    if (emp(s, "numerada") || emp(s, "numeros") || emp(s, "n\303\272meros")) return DCE_NUMERADA;
    if (emp(s, "cita")) return DCE_CITA;
    return -1;
}
int doc_cmd(const char *args, char *out, uint32_t max)
{
    uint32_t p = 0; out[0] = 0; if (!args) args = "";
    args = sin_blancos(args); const char *r;
    int i = doc_actual(); struct dc_doc *d = doc_doc(i);
    if (!*args) {
        int hay = 0;
        for (int k = 0; k < DOC_ABIERTOS; ++k) if (g_doc[k]) {
            uint32_t w, c; dc_cuenta(&g_doc[k]->d, &w, &c);
            hay = 1; put(out, max, &p, k == i ? "* " : "  "); putn(out, max, &p, k + 1); put(out, max, &p, ". "); put(out, max, &p, g_doc[k]->ruta);
            put(out, max, &p, " ("); putn(out, max, &p, g_doc[k]->d.np); put(out, max, &p, " p\303\241rrafos, "); putn(out, max, &p, w); put(out, max, &p, " palabras"); if (doc_cambiado(k)) put(out, max, &p, ", sin guardar"); put(out, max, &p, ")\n");
        }
        if (!hay) put(out, max, &p, "No hay ning\303\272n documento abierto. textos nuevo | textos abrir <archivo>\n");
        put(out, max, &p, "(textos ayuda: todas las \303\263rdenes)\n");
        return 1;
    }
    if (palabra(args, "ayuda") || palabra(args, "help") || palabra(args, "?")) { put(out, max, &p, AYUDA); return 1; }
    if ((r = palabra(args, "nuevo")) || (r = palabra(args, "nueva"))) {
        int k = doc_nuevo(r); if (k < 0) { put(out, max, &p, "No se pudo crear (8 documentos abiertos como mucho).\n"); return 1; }
        put(out, max, &p, "Documento nuevo: "); put(out, max, &p, g_doc[k]->ruta); put(out, max, &p, " (se guarda con: textos guardar)\n"); return 1;
    }
    if ((r = palabra(args, "abrir")) || (r = palabra(args, "abre"))) {
        if (!*r) { put(out, max, &p, "Uso: textos abrir <archivo.docx|.odt|.md|.txt>\n"); return 1; }
        char rb[200]; r = ruta_entera(r, rb, sizeof rb);
        char msg[200]; int k = doc_abre(r, msg, sizeof msg);
        if (k < 0) { put(out, max, &p, msg); put(out, max, &p, "\n"); return 1; }
        struct dc_doc *x = doc_doc(k); put(out, max, &p, "Abierto "); put(out, max, &p, r); put(out, max, &p, ": ");
        putn(out, max, &p, x->np); put(out, max, &p, " p\303\241rrafos.\n");
        ver(x, 0, 14, out, max, &p); return 1;
    }
    if ((r = palabra(args, "doc")) || (r = palabra(args, "documento"))) { int k = (int)(*r - '1'); if (k >= 0 && k < DOC_ABIERTOS && g_doc[k]) { doc_pon_actual(k); put(out, max, &p, "Documento actual: "); put(out, max, &p, g_doc[k]->ruta); put(out, max, &p, "\n"); } else put(out, max, &p, "No hay ese documento (textos: la lista).\n"); return 1; }
    if (!d) {
        /* escribir sin documento abierto: se crea uno */
        if (!(palabra(args, "escribe") || palabra(args, "escribir") || palabra(args, "a\303\261ade") || palabra(args, "anade"))) { put(out, max, &p, "No hay ning\303\272n documento abierto. textos nuevo | textos abrir <archivo>\n"); return 1; }
        i = doc_nuevo(0); d = doc_doc(i);
        if (!d) { put(out, max, &p, "Sin memoria.\n"); return 1; }
        put(out, max, &p, "Documento nuevo: "); put(out, max, &p, g_doc[i]->ruta); put(out, max, &p, "\n");
    }
    if ((r = palabra(args, "guardar")) || (r = palabra(args, "guarda")) || (r = palabra(args, "exportar")) || (r = palabra(args, "exporta"))) {
        char rb[200]; r = ruta_entera(r, rb, sizeof rb);
        char msg[300]; (void)doc_guarda(i, r, msg, sizeof msg); put(out, max, &p, msg); put(out, max, &p, "\n"); return 1;
    }
    if (palabra(args, "cerrar")) { char rt[192]; cpy(rt, sizeof rt, g_doc[i]->ruta); int c = doc_cambiado(i); doc_cierra(i); put(out, max, &p, "Cerrado "); put(out, max, &p, rt); put(out, max, &p, c ? " (ten\303\255a cambios sin guardar)\n" : "\n"); return 1; }
    if ((r = palabra(args, "ver")) || (r = palabra(args, "muestra")) || (r = palabra(args, "lee")) || (r = palabra(args, "texto"))) {
        uint32_t a = 0, b = d->np - 1;
        if (*r && !rango(r, d->np, &a, &b)) { put(out, max, &p, "Uso: textos ver 3-10   (hay "); putn(out, max, &p, d->np); put(out, max, &p, " p\303\241rrafos)\n"); return 1; }
        put(out, max, &p, g_doc[i]->ruta); put(out, max, &p, ":\n");
        ver(d, a, b, out, max, &p); return 1;
    }
    if ((r = palabra(args, "escribe")) || (r = palabra(args, "escribir")) || (r = palabra(args, "a\303\261ade")) || (r = palabra(args, "anade"))) {
        if (!*r) { put(out, max, &p, "Uso: textos escribe <texto en Markdown>\n"); return 1; }
        struct dc_doc x; if (de_orden(&x, r)) { put(out, max, &p, "Sin memoria.\n"); return 1; }
        doc_paso(i, 0);
        struct dc_pos fin = dc_fin(d), q;
        int vacio = d->np == 1 && d->p[0].n == 0;
        if (!vacio) fin = dc_parte(d, fin);
        if (!vacio || d->p[fin.p].estilo != DCE_NORMAL) d->p[fin.p].estilo = DCE_NORMAL;
        uint32_t desde = fin.p;
        (void)dc_inserta_doc(d, fin, &x, &q);
        uint32_t nn = x.np; dc_libera(&x); doc_toca(i);
        put(out, max, &p, "A\303\261adidos "); putn(out, max, &p, nn); put(out, max, &p, nn == 1 ? " p\303\241rrafo" : " p\303\241rrafos"); put(out, max, &p, " (desde el "); putn(out, max, &p, (int64_t)desde + 1); put(out, max, &p, ").\n");
        return 1;
    }
    if ((r = palabra(args, "inserta")) || (r = palabra(args, "insertar")) || (r = palabra(args, "cambia")) || (r = palabra(args, "cambiar")) || (r = palabra(args, "reescribe"))) {
        int cambiar = emp(sin_blancos(args), "cambia") || emp(sin_blancos(args), "reescribe");
        uint32_t a, b; const char *t = rango(r, d->np + (cambiar ? 0 : 1), &a, &b);
        if (!t || !*t) { put(out, max, &p, cambiar ? "Uso: textos cambia <n> <texto nuevo>\n" : "Uso: textos inserta <n> <texto>   (queda delante del p\303\241rrafo n)\n"); return 1; }
        struct dc_doc x; if (de_orden(&x, t)) { put(out, max, &p, "Sin memoria.\n"); return 1; }
        doc_paso(i, 0);
        if (cambiar) {
            struct dc_pos pa = { a, 0 }, pb = { b, d->p[b].n };
            (void)dc_borra(d, pa, pb);
            d->p[a].estilo = DCE_NORMAL; d->p[a].alin = DCA_IZQ;
            (void)dc_inserta_doc(d, pa, &x, 0);
        } else {
            struct dc_pos pa;
            if (a >= d->np) { pa = dc_parte(d, dc_fin(d)); d->p[pa.p].estilo = DCE_NORMAL; (void)dc_inserta_doc(d, pa, &x, 0); }
            else { pa.p = a; pa.o = 0; struct dc_pos q = dc_parte(d, pa); (void)q; d->p[a].estilo = DCE_NORMAL; d->p[a].alin = DCA_IZQ; (void)dc_inserta_doc(d, pa, &x, 0); }
        }
        uint32_t nn = x.np; dc_libera(&x); doc_toca(i);
        put(out, max, &p, cambiar ? "Cambiado (" : "Insertado ("); putn(out, max, &p, nn); put(out, max, &p, nn == 1 ? " p\303\241rrafo).\n" : " p\303\241rrafos).\n");
        return 1;
    }
    if ((r = palabra(args, "comparar")) || (r = palabra(args, "compara"))) {   /* SOMA_1061_COMPARA */
        r = sin_blancos(r); if (emp(r, "con ")) r = sin_blancos(r + 4);
        if (!*r) { put(out, max, &p, "Uso: textos comparar <archivo> (el documento abierto es el de antes; el archivo, el de despues)\n"); return 1; }
        char rb[192], m[300]; (void)doc_compara(i, ruta_entera(r, rb, sizeof rb), m, sizeof m); put(out, max, &p, m); put(out, max, &p, "\n"); return 1;
    }
    if ((r = palabra(args, "cambios"))) {                               /* SOMA_1060_CAMBIOS */
        const char *q; int ac = -1;
        if ((q = palabra(r, "marcar"))) { int on = !(palabra(q, "no") || palabra(q, "off")); doc_marca(i, on); put(out, max, &p, on ? "Se marca lo que se cambie desde ahora.\n" : "Ya no se marca lo que se cambie (lo marcado sigue ah\303\255).\n"); return 1; }
        if ((q = palabra(r, "aceptar")) || (q = palabra(r, "acepta"))) ac = 1; else if ((q = palabra(r, "rechazar")) || (q = palabra(r, "rechaza"))) ac = 0;
        struct dc_cam c; struct dc_pos x = { 0, 0 }; uint32_t k = 0, cual = 0;
        if (ac >= 0) {
            while (*q == ' ') q++;
            while (*q >= '0' && *q <= '9' && cual < 100000) cual = cual * 10 + (uint32_t)(*q++ - '0');
            if (!dc_cam_hay(d)) { put(out, max, &p, "No hay cambios marcados.\n"); return 1; }
            uint32_t n = dc_cam_cuantos(d);
            if (cual > n) { put(out, max, &p, "Solo hay "); putn(out, max, &p, n); put(out, max, &p, " (textos cambios los lista).\n"); return 1; }
            struct dc_pos a0 = { 0, 0 }, b0 = dc_fin(d);
            if (cual) { while (k < cual && dc_cam_sig(d, x, &c)) { k++; x = c.b; } a0 = c.a; b0 = c.b; }
            doc_paso(i, 0); (void)dc_cam_resuelve(d, a0, b0, ac); doc_toca(i);
            put(out, max, &p, ac ? "Aceptado" : "Rechazado"); if (!cual) { put(out, max, &p, "s los "); putn(out, max, &p, n); } put(out, max, &p, " (textos deshacer lo recupera).\n"); return 1;
        }
        put(out, max, &p, d->marcar ? "Marcando los cambios.\n" : "Sin marcar los cambios (textos cambios marcar si).\n");
        while (dc_cam_sig(d, x, &c) && p + 400 < max) {
            const struct dc_rev *v = &d->rev[(c.del ? c.del : c.ins) - 1];
            put(out, max, &p, "["); putn(out, max, &p, ++k); put(out, max, &p, "] (p\303\241rrafo "); putn(out, max, &p, (int64_t)c.a.p + 1); put(out, max, &p, c.del ? ") borrado \"" : ") insertado \"");
            for (uint32_t w = c.a.p, m = 0; w <= c.b.p && w < d->np && m < 160; w++) for (uint32_t o = w == c.a.p ? c.a.o : 0; o < (w == c.b.p ? c.b.o : d->p[w].n); o++) { if (m++ >= 160 && ((uint8_t)d->p[w].t[o] & 0xC0) != 0x80) { put(out, max, &p, "..."); break; } char ch[2] = { d->p[w].t[o], 0 }; put(out, max, &p, ch); }
            if (c.b.p > c.a.p) put(out, max, &p, "\302\266");
            put(out, max, &p, "\" \342\200\224 "); put(out, max, &p, v->autor[0] ? v->autor : "t\303\272"); if (v->fecha[0]) { put(out, max, &p, ", "); put(out, max, &p, v->fecha); } put(out, max, &p, "\n");
            if (dc_pos_cmp(c.b, x) <= 0) break;
            x = c.b;
        }
        if (!k) put(out, max, &p, "No hay cambios marcados.\n");
        return 1;
    }
    if (palabra(args, "comentarios")) {                                 /* SOMA_934_COMENTARIOS: la lista (se ponen en la ventana) */
        int lista[200]; uint32_t nc = dc_com_lista(d, lista, 200);
        if (!nc) { put(out, max, &p, "No hay comentarios. Se ponen en la ventana: elige el texto y pulsa Comentario.\n"); return 1; }
        for (uint32_t z = 0; z < nc && z < 200 && p + 400 < max; z++) {
            const struct dc_com *c = &d->com[lista[z]]; struct dc_pos a0, b0; char tro[120]; tro[0] = 0;
            if (dc_com_rango(d, lista[z], &a0, &b0)) { struct dc_pos b1 = b0; if (b1.p != a0.p || b1.o - a0.o > 60) { b1.p = a0.p; b1.o = a0.o + 60 < d->p[a0.p].n ? a0.o + 60 : d->p[a0.p].n; } b1 = dc_ajusta(d, b1); (void)dc_texto(d, a0, b1, tro, sizeof tro); }
            put(out, max, &p, "["); putn(out, max, &p, (int64_t)z + 1); put(out, max, &p, "] (p\303\241rrafo "); putn(out, max, &p, (int64_t)a0.p + 1); put(out, max, &p, c->hecho ? ", resuelto) \"" : ") \"");
            put(out, max, &p, tro); put(out, max, &p, "\" \342\200\224 "); put(out, max, &p, c->autor[0] ? c->autor : "t\303\272"); put(out, max, &p, ": ");
            for (uint32_t q = 0; q < c->n && p + 8 < max && q < 300; q++) { char ch[2] = { c->t[q] == '\n' ? ' ' : c->t[q], 0 }; put(out, max, &p, ch); }
            put(out, max, &p, "\n");
        }
        return 1;
    }
    if ((r = palabra(args, "nota")) || (r = palabra(args, "notas"))) {     /* SOMA_459_NOTAS */
        uint32_t a, b; const char *t = rango(r, d->np, &a, &b);
        if (!t || !*t) {
            uint32_t nn = dc_notas_hay(d);
            if (!nn) { put(out, max, &p, "No hay notas. Uso: textos nota <n> <texto>   (al final del p\303\241rrafo n)\n"); return 1; }
            uint32_t c = 0; char *tmp = (char *)kmalloc(4096); if (!tmp) return 1;
            for (uint32_t i2 = 0; i2 < d->np; ++i2) for (uint32_t q = 0; q + 3 <= d->p[i2].n; ++q) {
                int x = dc_nota_en(&d->p[i2], q); if (!x) continue; q += 2;
                if ((uint32_t)x > d->nnota || !d->nota[x - 1]) continue;
                struct dc_pos z0 = { 0, 0 }; uint32_t k = dc_texto(d->nota[x - 1], z0, dc_fin(d->nota[x - 1]), tmp, 4096);
                for (uint32_t z = 0; z < k; ++z) if (tmp[z] == '\n') tmp[z] = ' ';
                put(out, max, &p, "["); putn(out, max, &p, ++c); put(out, max, &p, "] (p\303\241rrafo "); putn(out, max, &p, (int64_t)i2 + 1); put(out, max, &p, ") "); put(out, max, &p, tmp); put(out, max, &p, "\n");
                if (p + 300 >= max) break;
            }
            kfree(tmp); return 1;
        }
        if (d->p[a].tabla) { put(out, max, &p, "Ese p\303\241rrafo est\303\241 en una tabla: elige uno del texto.\n"); return 1; }
        doc_paso(i, 0);
        int k = dc_nota_nueva(d); if (k < 0) { put(out, max, &p, "No cabe otra nota.\n"); return 1; }
        struct dc_doc x; if (de_orden(&x, t)) { put(out, max, &p, "Sin memoria.\n"); return 1; }
        struct dc_pos z0 = { 0, 0 }; dc_libera(d->nota[k]); if (dc_nuevo(d->nota[k])) { dc_libera(&x); put(out, max, &p, "Sin memoria.\n"); return 1; }
        for (uint32_t q = 0; q < x.np; ++q) x.p[q].tabla = 0;           /* (en una nota no hay tablas) */
        x.ntb = 0; (void)dc_inserta_doc(d->nota[k], z0, &x, 0); dc_libera(&x);
        struct dc_pos fin = { a, d->p[a].n }; while (fin.o > 0 && d->p[a].t[fin.o - 1] == ' ') fin.o--;
        (void)dc_inserta_nota(d, fin, k, d->p[a].n ? d->p[a].f[fin.o ? fin.o - 1 : 0] : 0);
        doc_toca(i); put(out, max, &p, "Nota "); putn(out, max, &p, dc_nota_orden(d, k)); put(out, max, &p, " al final del p\303\241rrafo "); putn(out, max, &p, (int64_t)a + 1); put(out, max, &p, ".\n");
        return 1;
    }
    if ((r = palabra(args, "borra")) || (r = palabra(args, "borrar"))) {
        uint32_t a, b; if (!rango(r, d->np, &a, &b)) { put(out, max, &p, "Uso: textos borra <n[-m]>\n"); return 1; }
        doc_paso(i, 0);
        if (a == 0 && b + 1 >= d->np) { dc_libera(d); dc_nuevo(d); }
        else if (b + 1 < d->np) { struct dc_pos pa = { a, 0 }, pb = { b + 1, 0 }; (void)dc_borra(d, pa, pb); }
        else { struct dc_pos pa = { a - 1, d->p[a - 1].n }, pb = { b, d->p[b].n }; (void)dc_borra(d, pa, pb); }
        doc_toca(i); put(out, max, &p, "Borrado.\n"); return 1;
    }
    if ((r = palabra(args, "estilo"))) {
        uint32_t a, b; const char *t = rango(r, d->np, &a, &b); int e = t ? estilo_de(t) : -1;
        if (e < 0) { put(out, max, &p, "Uso: textos estilo <n[-m]> normal|titulo1|titulo2|titulo3|vinetas|numerada|cita\n"); return 1; }
        doc_paso(i, 0); dc_estilo(d, a, b, e); doc_toca(i); put(out, max, &p, "Estilo: "); put(out, max, &p, dc_nombre_estilo(e)); put(out, max, &p, ".\n"); return 1;
    }
    if ((r = palabra(args, "alinea")) || (r = palabra(args, "alinear"))) {
        uint32_t a, b; const char *t = rango(r, d->np, &a, &b);
        int al = !t ? -1 : emp(t, "izq") ? DCA_IZQ : emp(t, "cen") ? DCA_CENTRO : emp(t, "der") ? DCA_DER : emp(t, "jus") ? DCA_JUST : -1;
        if (al < 0) { put(out, max, &p, "Uso: textos alinea <n[-m]> izquierda|centro|derecha|justificado\n"); return 1; }
        doc_paso(i, 0); dc_alin(d, a, b, al); doc_toca(i); put(out, max, &p, "Alineado.\n"); return 1;
    }
    if ((r = palabra(args, "formato"))) {                            /* SOMA_431_FORMATO */
        uint32_t a, b; const char *t = rango(r, d->np, &a, &b);
        static const char *const USO = "Uso: textos formato <n[-m]> negrita|cursiva|subrayado|tachado|superindice|subindice|serif|sans|mono|<tama\303\261o>pt|color <c>|resaltado <c>|sin\n";
        if (!t || !*t) { put(out, max, &p, USO); return 1; }
        struct dc_pos pa = { a, 0 }, pb = { b, d->p[b].n };
        doc_paso(i, 0); int hechos = 0;
        while (*t) {
            char w[40]; uint32_t k = 0; t = sin_blancos(t); while (*t && *t != ' ') { if (k + 1 < sizeof w) w[k++] = baja(*t); ++t; } w[k] = 0;
            if (!k) break;
            int campo = 0; uint32_t v = 0;
            if (emp(w, "neg")) { dc_formato(d, pa, pb, DCF_B, 1); ++hechos; continue; }
            if (emp(w, "cur")) { dc_formato(d, pa, pb, DCF_I, 1); ++hechos; continue; }
            if (emp(w, "subr")) { dc_formato(d, pa, pb, DCF_U, 1); ++hechos; continue; }
            if (emp(w, "tach")) { dc_formato(d, pa, pb, DCF_S, 1); ++hechos; continue; }
            if (emp(w, "super")) { dc_formato(d, pa, pb, DCF_SUP, 1); ++hechos; continue; }
            if (emp(w, "subi")) { dc_formato(d, pa, pb, DCF_SUB, 1); ++hechos; continue; }
            if (iguales(w, "sin") || emp(w, "quita") || emp(w, "normal")) { dc_aplica(d, pa, pb, 0); ++hechos; continue; }
            if (iguales(w, "serif")) { campo = DCC_FUENTE; v = DCL_SERIF; }
            else if (iguales(w, "sans")) { campo = DCC_FUENTE; v = DCL_SANS; }
            else if (iguales(w, "mono")) { campo = DCC_FUENTE; v = DCL_MONO; }
            else if (fx_busca(w) >= 0 && !DCL_X_REPITE(fx_busca(w))) { campo = DCC_FUENTE; v = (uint32_t)(DCL_X0 + fx_busca(w)); }   /* SOMA_517_FUENTES: "roboto", "lora"... */
            else if (w[0] >= '0' && w[0] <= '9') {                       /* 14, 14pt, 10,5, 10.5pt */
                uint32_t e = 0, q = 0; while (w[q] >= '0' && w[q] <= '9' && e < 1000) e = e * 10 + (uint32_t)(w[q++] - '0');
                v = e * 2; if ((w[q] == ',' || w[q] == '.') && w[q + 1] >= '5' && w[q + 1] <= '9') v++;
                if (v < DC_TAM_MIN || v > DC_TAM_MAX) { put(out, max, &p, "El tama\303\261o va de 1 a 200 puntos.\n"); return 1; }
                campo = DCC_TAM;
            }
            else if (iguales(w, "color") || emp(w, "resal")) {
                campo = iguales(w, "color") ? DCC_COLOR : DCC_FONDO;
                char c[40]; uint32_t j = 0; t = sin_blancos(t); while (*t && *t != ' ') { if (j + 1 < sizeof c) c[j++] = baja(*t); ++t; } c[j] = 0;
                static const struct { const char *n; uint32_t c; } NOM[] = { { "negro", 0x000000 }, { "blanco", 0xFFFFFF }, { "gris", 0x7F7F7F }, { "rojo", 0xFF0000 },
                    { "granate", 0xC00000 }, { "naranja", 0xFFC000 }, { "amarillo", 0xFFFF00 }, { "verde", 0x00B050 }, { "azul", 0x0070C0 },
                    { "marino", 0x002060 }, { "morado", 0x7030A0 }, { "rosa", 0xFF66CC }, { "cian", 0x00FFFF }, { "turquesa", 0x00B0F0 } };
                int hay = 0;
                if (iguales(c, "auto") || iguales(c, "automatico") || iguales(c, "ninguno") || iguales(c, "no")) { v = 0; hay = 1; }
                for (uint32_t z = 0; !hay && z < sizeof NOM / sizeof NOM[0]; ++z) if (iguales(c, NOM[z].n)) { v = DC_RGB(NOM[z].c); hay = 1; }
                if (!hay) { const char *h = c[0] == '#' ? c + 1 : c; uint32_t x = 0; int n = 0;
                    for (; h[n]; ++n) { char q = h[n]; int dv = q >= '0' && q <= '9' ? q - '0' : q >= 'a' && q <= 'f' ? q - 'a' + 10 : -1; if (dv < 0) { n = -1; break; } x = x << 4 | (uint32_t)dv; }
                    if (n == 6) { v = DC_RGB(x); hay = 1; } }
                if (!hay) { put(out, max, &p, "No conozco ese color: escribe #RRGGBB o rojo, azul, verde, amarillo...\n"); return 1; }
                if (campo == DCC_FONDO && v == DC_RGB(0x00B050)) v = DC_RGB(0x00FF00);   /* el verde de resaltar es el de Word */
            }
            else { put(out, max, &p, "No s\303\251 qu\303\251 es \302\253"); put(out, max, &p, w); put(out, max, &p, "\302\273.\n"); put(out, max, &p, USO); return 1; }
            dc_pon(d, pa, pb, campo, v); ++hechos;
        }
        if (!hechos) { put(out, max, &p, USO); return 1; }
        doc_toca(i); put(out, max, &p, "Formato puesto.\n"); return 1;
    }
    if ((r = palabra(args, "pagina")) || (r = palabra(args, "p\303\241gina"))) {   /* SOMA_440_PAGINA */
        if (!*r) { pag_ver(d, out, max, &p); return 1; }
        struct dc_pag g; dc_pag_de(d, &g); int hechos = 0;
        static const struct { const char *n; uint16_t w, h; } T[] = { { "a4", 11906, 16838 }, { "a5", 8391, 11906 }, { "carta", 12240, 15840 }, { "oficio", 12240, 20160 }, { "legal", 12240, 20160 } };
        while (*(r = sin_blancos(r))) {
            const char *q; int ok = 0;
            for (uint32_t k = 0; k < 5 && !ok; ++k) if ((q = palabra(r, T[k].n))) { int hz = g.ancho > g.alto; g.ancho = hz ? T[k].h : T[k].w; g.alto = hz ? T[k].w : T[k].h; r = q; ok = 1; }
            if (!ok && ((q = palabra(r, "vertical")) || (q = palabra(r, "horizontal")) || (q = palabra(r, "apaisada")))) { int hz = !emp(r, "vertical"); if ((g.ancho > g.alto) != hz) { uint16_t t = g.ancho; g.ancho = g.alto; g.alto = t; } r = q; ok = 1; }
            if (!ok && ((q = palabra(r, "margenes")) || (q = palabra(r, "m\303\241rgenes")))) {
                uint16_t v[4]; int nv = 0; while (nv < 4 && cm_lee(&q, &v[nv])) ++nv;
                if (nv == 1) g.sup = g.inf = g.izq = g.der = v[0]; else if (nv == 2) { g.sup = g.inf = v[0]; g.izq = g.der = v[1]; } else if (nv == 4) { g.sup = v[0]; g.inf = v[1]; g.izq = v[2]; g.der = v[3]; }
                else { put(out, max, &p, "Uso: textos pagina margenes <cm> | <arriba y abajo> <lados> | <arriba> <abajo> <izquierda> <derecha>\n"); return 1; }
                r = q; ok = 1;
            }
            if (!ok && ((q = palabra(r, "empieza")) || (q = palabra(r, "inicio")))) { q = sin_blancos(q); uint32_t v = 0; int k = 0; while (*q >= '0' && *q <= '9' && k < 5) { v = v * 10 + (uint32_t)(*q++ - '0'); ++k; } if (!k) { put(out, max, &p, "Uso: textos pagina empieza <n>\n"); return 1; } g.inicio = (uint16_t)v; r = q; ok = 1; }
            if (!ok && (q = palabra(r, "primera"))) { const char *w; if ((w = palabra(q, "si")) || (w = palabra(q, "s\303\255"))) { g.marcas |= DCG_PRIMERA; r = w; ok = 1; } else if ((w = palabra(q, "no"))) { g.marcas &= (uint8_t)~DCG_PRIMERA; r = w; ok = 1; } }
            if (!ok) { put(out, max, &p, "No s\303\251 qu\303\251 es \302\253"); put(out, max, &p, r); put(out, max, &p, "\302\273.\n"); put(out, max, &p, AYUDA); return 1; }
            ++hechos;
        }
        if (hechos) { doc_paso(i, 0); if (dc_pag_pon(d, &g)) doc_toca(i); }
        pag_ver(d, out, max, &p); return 1;
    }
    { int pie = 0;
      if ((r = palabra(args, "encabezado")) || (r = palabra(args, "cabecera")) || ((r = palabra(args, "pie")) && (pie = 1))) {   /* SOMA_440_PAGINA */
        int z = pie ? DCZ_PIE : DCZ_CAB;
        if (!*r) { pag_ver(d, out, max, &p); return 1; }
        doc_paso(i, 0);
        if (palabra(r, "quitar") || palabra(r, "quita") || palabra(r, "nada")) { dc_zona_quita(d, z); doc_toca(i); put(out, max, &p, pie ? "Pie quitado.\n" : "Encabezado quitado.\n"); return 1; }
        if (pie && (palabra(r, "numero") || palabra(r, "n\303\272mero"))) r = "centro {pagina}";
        if (zona_texto(d, z, r)) { put(out, max, &p, "Sin memoria.\n"); return 1; }
        doc_toca(i); pag_ver(d, out, max, &p); return 1;
      } }
    if ((r = palabra(args, "buscar")) || (r = palabra(args, "busca"))) {
        if (!*r) { put(out, max, &p, "Uso: textos buscar <texto>\n"); return 1; }
        struct dc_pos a = { 0, 0 }, b, x0 = { 0, 0 }; int n = 0;
        while (n < 20 && dc_busca(d, a, r, &a, &b)) {
            if (n && a.p == x0.p && a.o == x0.o) break;
            if (!n) x0 = a;
            char frag[160]; uint32_t o0 = a.o > 40 ? dc_ant(&d->p[a.p], a.o - 40 + 1) : 0; struct dc_pos f0 = { a.p, o0 }, f1 = { a.p, b.o + 40 < d->p[a.p].n ? b.o + 40 : d->p[a.p].n };
            f1 = dc_ajusta(d, f1); dc_texto(d, f0, f1, frag, sizeof frag);
            put(out, max, &p, "  p\303\241rrafo "); putn(out, max, &p, (int64_t)a.p + 1); put(out, max, &p, ": \342\200\246"); put(out, max, &p, frag); put(out, max, &p, "\342\200\246\n");
            ++n; a = b;
        }
        if (!n) put(out, max, &p, "No est\303\241.\n");
        return 1;
    }
    if ((r = palabra(args, "reemplazar")) || (r = palabra(args, "reemplaza")) || (r = palabra(args, "sustituye"))) {
        char a[200]; uint32_t k = 0; const char *q = r; while (*q && !(q[0] == ' ' && emp(q + 1, "por "))) { if (k + 1 < sizeof a) a[k++] = *q; ++q; }
        a[k] = 0; if (!*q || !a[0]) { put(out, max, &p, "Uso: textos reemplazar <texto> por <otro>\n"); return 1; }
        doc_paso(i, 0);
        int n = dc_reemplaza_todo(d, a, q + 5); if (n) doc_toca(i);
        put(out, max, &p, "Cambiados "); putn(out, max, &p, n); put(out, max, &p, n == 1 ? " sitio.\n" : " sitios.\n"); return 1;
    }
    if (palabra(args, "cuenta") || palabra(args, "palabras")) {
        uint32_t w, c; dc_cuenta(d, &w, &c);
        putn(out, max, &p, w); put(out, max, &p, " palabras, "); putn(out, max, &p, c); put(out, max, &p, " caracteres, "); putn(out, max, &p, d->np); put(out, max, &p, " p\303\241rrafos.\n"); return 1;
    }
    if (palabra(args, "vinculos") || palabra(args, "v\303\255nculos") || palabra(args, "enlaces")) {   /* SOMA_455_VINCULOS: los vinculos del documento */
        uint32_t nv = 0;
        for (uint32_t k = 0; k < d->np; k++) {
            const struct dc_par *q = &d->p[k];
            for (uint32_t o = 0; o < q->n; ) {
                uint16_t e = dc_atr_de(d, q->f[o])->enl;
                if (!e) { o++; continue; }
                uint32_t b = o; while (b < q->n && dc_atr_de(d, q->f[b])->enl == e) b++;
                if (nv < 40) {
                    put(out, max, &p, "  "); putn(out, max, &p, k + 1); put(out, max, &p, ": \302\253");
                    char t[120]; uint32_t n = b - o < sizeof t - 1 ? b - o : sizeof t - 1;
                    while (n > 0 && n < b - o && (q->t[o + n] & 0xC0) == 0x80) n--;   /* sin partir un caracter */
                    for (uint32_t z = 0; z < n; z++) t[z] = q->t[o + z];
                    t[n] = 0;
                    put(out, max, &p, t); put(out, max, &p, "\302\273 -> "); put(out, max, &p, dc_url(e)); put(out, max, &p, "\n");
                }
                nv++; o = b;
            }
        }
        if (!nv) put(out, max, &p, "El documento no tiene v\303\255nculos. (En Markdown: textos escribe [texto](https://...))\n");
        else { putn(out, max, &p, nv); put(out, max, &p, nv == 1 ? " v\303\255nculo.\n" : " v\303\255nculos.\n"); }
        return 1;
    }
    if (palabra(args, "deshacer") || palabra(args, "deshaz")) { put(out, max, &p, doc_deshace(i) ? "Deshecho.\n" : "No hay nada que deshacer.\n"); return 1; }
    if (palabra(args, "rehacer") || palabra(args, "rehaz")) { put(out, max, &p, doc_rehace(i) ? "Rehecho.\n" : "No hay nada que rehacer.\n"); return 1; }
    put(out, max, &p, "No lo he entendido.\n"); put(out, max, &p, AYUDA);
    return 1;
}
