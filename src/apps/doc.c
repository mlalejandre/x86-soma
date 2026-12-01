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


#define NPASOS 60
#define PASOS_BYTES (32u << 20)
struct paso { struct dc_doc d; uint32_t bytes; };
struct doc_abierto {
    struct dc_doc d; char ruta[192]; uint32_t version, ver_guardada;
    struct paso des[NPASOS]; int nd;           /* deshacer: el mas reciente al final */
    struct paso reh[NPASOS]; int nr;
    int ult_tipo; uint32_t ult_ver;
};
static struct doc_abierto *g_doc[DOC_ABIERTOS];
static int g_actual = -1;
static uint32_t g_ver = 1;

/* ---------------------------------------------------------------- cadenas */
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) ++n; return n; }
static void put(char *o, uint32_t cap, uint32_t *p, const char *s) { while (s && *s && *p + 1 < cap) o[(*p)++] = *s++; if (cap) o[*p < cap ? *p : cap - 1] = 0; }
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
int doc_nuevo(const char *nombre)
{
    int i = hueco(); if (i < 0) return -1;
    struct doc_abierto *a = nuevo_abierto(); if (!a) return -1;
    if (dc_nuevo(&a->d)) { kfree(a); return -1; }
    char nb[96]; cpy(nb, sizeof nb, nombre && nombre[0] ? nombre : "Documento");
    for (char *z = nb; *z; ++z) if (*z == '/' || *z == '\\' || *z == ':' || (uint8_t)*z < 32) *z = '_';
    uint32_t p = 0; put(a->ruta, sizeof a->ruta, &p, doc_carpeta()); put(a->ruta, sizeof a->ruta, &p, nb);
    if (!formato_guardar(a->ruta) || termina(a->ruta, ".pdf")) put(a->ruta, sizeof a->ruta, &p, ".docx");
    a->version = a->ver_guardada = 1;
    g_doc[i] = a; g_actual = i; ++g_ver;
    return i;
}
int doc_abre(const char *ruta, char *msg, uint32_t cap)
{
    if (cap) msg[0] = 0;
    for (int i = 0; i < DOC_ABIERTOS; ++i) if (g_doc[i] && iguales(g_doc[i]->ruta, ruta)) { g_actual = i; ++g_ver; return i; }
    if (!doc_ruta_valida(ruta, 0)) { cpy(msg, cap, "Solo abro documentos: .docx, .odt, .md, .txt o .sdoc (con la ruta entera, /usuario/...)."); return -1; }
    int i = hueco(); if (i < 0) { cpy(msg, cap, "Hay 8 documentos abiertos: cierra alguno."); return -3; }
    uint32_t n = 0; uint8_t *d = lee_archivo(ruta, &n, DC_MAX_ENTRADA);
    if (!d) { cpy(msg, cap, n ? "El archivo es demasiado grande (48 MB como mucho)." : "No encuentro ese archivo."); return -1; }
    int tipo = dc_formato_de(d, n, ruta);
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
int doc_guarda(int i, const char *ruta, char *msg, uint32_t cap)
{
    struct dc_doc *d = doc_doc(i); if (cap) msg[0] = 0;
    if (!d) { cpy(msg, cap, "No hay ning\303\272n documento abierto."); return -1; }
    const char *dst = ruta && ruta[0] ? ruta : g_doc[i]->ruta;
    int f = formato_guardar(dst);
    if (!f) { cpy(msg, cap, "Pon la extensi\303\263n: .docx (Word), .odt (LibreOffice), .pdf, .md, .txt o .sdoc."); return -1; }
    if (termina(dst, ".docm")) { cpy(msg, cap, "Gu\303\241rdalo como .docx (SOMA no escribe macros)."); return -1; }
    if (!doc_ruta_valida(dst, 1)) { cpy(msg, cap, "Solo se guarda en /usuario/, en un USB o en /tmp/."); return -1; }
    char tit[128]; { const char *t = dst; for (const char *z = dst; *z; ++z) if (*z == '/') t = z + 1; cpy(tit, sizeof tit, t); for (char *z = tit + sl(tit); z > tit; --z) if (*z == '.') { *z = 0; break; } }
    uint8_t *b = 0; uint32_t n = 0; int pags = 0;
    if (f == DCF_DOCX) b = dc_escribe_docx(d, tit, &n);
    else if (f == DCF_ODT) b = dc_escribe_odt(d, tit, &n);
    else if (f == 100) b = doc_gui_pdf(d, tit, &n, &pags);
    else {
        uint32_t c = dc_serializa_tam(d) * 2 + 256; b = (uint8_t *)kmalloc(c);
        if (b) n = f == DCF_MD ? dc_a_markdown(d, (char *)b, c) : f == DCF_TXT ? dc_a_texto(d, (char *)b, c) : dc_serializa(d, (char *)b, c);
    }
    if (!b || !n) { if (b) kfree(b); cpy(msg, cap, "Sin memoria para escribir el archivo."); return -2; }
    int w = vfs_write(dst, (const char *)b, n); kfree(b);
    if (w < 0) { cpy(msg, cap, emp(dst, "/usuario/") ? "No se pudo escribir en /usuario (\302\277est\303\241 conectada tu unidad de usuario?). Prueba en /tmp/." : "No se pudo escribir el archivo."); return -1; }
    uint32_t p = 0;
    if (f == 100) { put(msg, cap, &p, "PDF exportado a "); put(msg, cap, &p, dst); put(msg, cap, &p, " ("); putn(msg, cap, &p, pags); put(msg, cap, &p, pags == 1 ? " p\303\241gina)." : " p\303\241ginas)."); ++g_ver; return 0; }
    if (dst != g_doc[i]->ruta) cpy(g_doc[i]->ruta, sizeof g_doc[i]->ruta, dst);
    g_doc[i]->ver_guardada = g_doc[i]->version;
    put(msg, cap, &p, "Guardado en "); put(msg, cap, &p, dst);
    if (f == DCF_TXT) put(msg, cap, &p, " (texto: sin formato)");
    else if (f == DCF_MD) put(msg, cap, &p, " (Markdown: sin alineaci\303\263n)");
    put(msg, cap, &p, ".");
    ++g_ver;
    return 0;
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
void doc_paso(int i, int tipo)
{
    struct doc_abierto *a = i >= 0 && i < DOC_ABIERTOS ? g_doc[i] : 0; if (!a) return;
    if (tipo && tipo == a->ult_tipo && a->ult_ver == a->version && a->nd) { a->ult_ver = a->version + 1; return; }   /* sigue la misma racha (p. ej. escribir) */
    empuja(a->des, &a->nd, &a->d);
    pasos_libera(a->reh, &a->nr);
    a->ult_tipo = tipo; a->ult_ver = a->version + 1;
}
static int cambia(int i, struct paso *de, int *nde, struct paso *a, int *na)
{
    struct doc_abierto *x = i >= 0 && i < DOC_ABIERTOS ? g_doc[i] : 0; if (!x || !*nde) return 0;
    empuja(a, na, &x->d);
    dc_libera(&x->d);
    x->d = de[*nde - 1].d; --*nde;                                   /* el paso pasa a ser el documento (sin copiar) */
    x->version++; x->ult_tipo = 0; ++g_ver;
    return 1;
}
int doc_deshace(int i) { struct doc_abierto *x = i >= 0 && i < DOC_ABIERTOS ? g_doc[i] : 0; return x ? cambia(i, x->des, &x->nd, x->reh, &x->nr) : 0; }
int doc_rehace(int i) { struct doc_abierto *x = i >= 0 && i < DOC_ABIERTOS ? g_doc[i] : 0; return x ? cambia(i, x->reh, &x->nr, x->des, &x->nd) : 0; }
int doc_puede(int i, int rehacer) { struct doc_abierto *x = i >= 0 && i < DOC_ABIERTOS ? g_doc[i] : 0; return x ? (rehacer ? x->nr : x->nd) > 0 : 0; }
char *doc_markdown(int i, uint32_t *n)
{
    struct dc_doc *d = doc_doc(i); *n = 0; if (!d) return 0;
    uint32_t c = dc_serializa_tam(d) * 2 + 256; char *b = (char *)kmalloc(c);
    if (b) *n = dc_a_markdown(d, b, c);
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
    "  textos buscar <texto> | reemplazar <texto> por <otro> | cuenta | deshacer | rehacer\n";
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
        uint32_t k = dc_a_markdown(&uno, tmp, DC_MAXN * 2 + 64);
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
            for (uint32_t o = 0; o < q->n && *p + 16 < max; ) { int k = dc_campo(q, o); if (k) { put(out, max, p, k == DCK_PAG ? "{pagina}" : "{paginas}"); o += 3; continue; } char c[2] = { q->t[o], 0 }; put(out, max, p, c); ++o; } }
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
    if (palabra(args, "deshacer") || palabra(args, "deshaz")) { put(out, max, &p, doc_deshace(i) ? "Deshecho.\n" : "No hay nada que deshacer.\n"); return 1; }
    if (palabra(args, "rehacer") || palabra(args, "rehaz")) { put(out, max, &p, doc_rehace(i) ? "Rehecho.\n" : "No hay nada que rehacer.\n"); return 1; }
    put(out, max, &p, "No lo he entendido.\n"); put(out, max, &p, AYUDA);
    return 1;
}
