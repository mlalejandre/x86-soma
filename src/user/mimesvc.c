/* SOMA_311_CORREO_AISLADO: servicio aislado que LEE el correo (ring 3, solo exit + svc_next). Lo usa el nucleo desde
 * src/apps/correo_sbx.c. Todo lo que interpreta bytes de un mensaje que llega de Internet (MIME, base64, quoted-printable,
 * juegos de caracteres, RFC 2047, HTML) corre aqui, con el MISMO codigo de antes (src/apps/correo_core.c).
 * Sin estado entre peticiones. Las respuestas no llevan punteros: el nucleo valida y sanea todo (correo_sbx.h). */
#include "sbxrt.h"
#include "../apps/correo_core.h"
#include "../apps/contactos_core.h"     /* SOMA_357_CONTACTOS */
#include "../apps/hoja_fmt.h"           /* SOMA_358_HOJA */
#include "../apps/doc_fmt.h"            /* SOMA_368_DOCUMENTOS */
#include "../apps/pres_pptx.h"          /* SOMA_635_PRES_PPTX */

void *co_alloc(uint32_t n) { return kmalloc(n ? n : 1); }
void  co_free(void *p) { if (p) kfree(p); }

_Static_assert(sizeof(struct co_msg) <= SBX_OUT_INLINE, "la ficha tiene que caber en la respuesta");

#define MIME_TEXTO_MAX (16u << 20)

/* El mensaje llega en la entrada (solo lectura) y sin NUL detras: se copia al monton terminado en NUL. */
static char *copia(const uint8_t *d, uint32_t n)
{
    char *p = (char *)kmalloc((size_t)n + 1u);
    if (!p) return 0;
    memcpy(p, d, n); p[n] = 0;
    return p;
}

static int lee(const struct sbx_in *in, const uint8_t *data, struct sbx_out *out)
{
    uint32_t cap = (uint32_t)in->arg[0];
    if (cap < 2 || cap > MIME_TEXTO_MAX) { out->status = -1; return 0; }
    char *raw = copia(data, in->len);
    uint8_t *buf = (uint8_t *)kmalloc(sizeof(struct co_mime) + (size_t)cap);
    if (!raw || !buf) { out->status = -2; return 0; }
    struct co_mime *m = (struct co_mime *)buf;
    char *tx = (char *)(buf + sizeof(struct co_mime));
    memset(m, 0, sizeof *m); tx[0] = 0;
    int ok = co_mime_lee(raw, in->len, m, tx, cap);
    if (m->texto_n > cap - 1) m->texto_n = cap - 1;
    out->val[0] = ok;
    out->status = 0;
    out->data_va = (uint64_t)(uintptr_t)buf;
    out->data_len = (uint64_t)sizeof(struct co_mime) + m->texto_n;
    return 0;
}

static int adjunto(const struct sbx_in *in, const uint8_t *data, struct sbx_out *out)
{
    uint32_t cap = (uint32_t)in->arg[0];
    if (in->len < sizeof(struct co_adj) || cap == 0 || cap > SBX_HEAP_MAX / 2) { out->status = -1; return 0; }
    struct co_adj a; memcpy(&a, data, sizeof a);
    uint32_t rn = in->len - (uint32_t)sizeof a;
    if (a.off > rn || a.len > rn - a.off) { out->status = -1; return 0; }
    char *raw = copia(data + sizeof a, rn);
    uint8_t *o = (uint8_t *)kmalloc(cap);
    if (!raw || !o) { out->status = -2; return 0; }
    uint32_t n = co_adj_saca(raw, rn, &a, o, cap);
    if (n > cap) n = cap;
    out->status = 0; out->val[0] = (int32_t)n;
    if (n) { out->data_va = (uint64_t)(uintptr_t)o; out->data_len = n; }
    return 0;
}

static int ficha(const struct sbx_in *in, const uint8_t *data, struct sbx_out *out)
{
    uint32_t cn = (uint32_t)in->arg[0], bn = (uint32_t)in->arg[1];
    int con_cuerpo = in->arg[2] != 0;
    if (in->arg[0] < 0 || in->arg[1] < 0 || (uint64_t)cn + bn != in->len) { out->status = -1; return 0; }
    char *cab = copia(data, cn), *cuerpo = con_cuerpo ? copia(data + cn, bn) : 0;
    if (!cab || (con_cuerpo && !cuerpo)) { out->status = -2; return 0; }
    struct co_msg m; memset(&m, 0, sizeof m);
    co_ficha(&m, cab, cn, cuerpo, bn);
    memcpy(out->inline_data, &m, sizeof m);
    out->inline_len = (uint32_t)sizeof m;
    out->status = 0;
    return 0;
}

/* SOMA_358_HOJA: lee un XLSX/ODS/CSV que llega de fuera y lo devuelve en el formato propio de SOMA (el nucleo lo valida al cargarlo) */
void *hj_alloc(uint32_t n) { return kmalloc(n ? n : 1); }
void  hj_free(void *p) { if (p) kfree(p); }
uint64_t web_now_ms(void) { return 0; }
void web_yield(void) { }
static int hoja(const struct sbx_in *in, const uint8_t *data, struct sbx_out *out)
{
    struct hj_libro *l = (struct hj_libro *)kmalloc(sizeof *l);
    if (!l) { out->status = -2; return 0; }
    char err[192]; err[0] = 0;
    int r = hj_lee_archivo(l, data, in->len, in->arg[0] >= 0 && in->arg[0] <= HJF_SOMA ? in->arg[0] : 0, err, sizeof err);
    out->status = 0;
    if (r) {
        uint32_t k = 0; while (err[k] && k + 1 < sizeof err && k < SBX_OUT_INLINE) { out->inline_data[k] = (uint8_t)err[k]; ++k; }
        out->inline_len = k; out->val[0] = r < 0 ? r : -1; hj_libro_libera(l); return 0;
    }
    uint32_t cap = hj_serializa_tam(l); char *b = (char *)kmalloc(cap);
    uint32_t n = b ? hj_serializa(l, b, cap) : 0;
    hj_libro_libera(l);
    if (!n) { out->val[0] = -2; return 0; }
    out->val[0] = 0; out->data_va = (uint64_t)(uintptr_t)b; out->data_len = n;
    return 0;
}

/* SOMA_368_DOCUMENTOS: lee un DOCX, ODT, Markdown, texto (SOMA_458: HTML o LaTeX) que llega de fuera y lo devuelve en "SOMA-DOC 4" (SOMA_440_PAGINA: con la pagina, el encabezado y el pie) */
static int documento(const struct sbx_in *in, const uint8_t *data, struct sbx_out *out)
{
    struct dc_doc d; char err[192]; err[0] = 0;
    int r = dc_lee_archivo(&d, data, in->len, in->arg[0] >= 0 && in->arg[0] <= DCF_TEX ? in->arg[0] : 0, err, sizeof err);
    out->status = 0;
    if (r) {
        uint32_t k = 0; while (err[k] && k + 1 < sizeof err && k < SBX_OUT_INLINE) { out->inline_data[k] = (uint8_t)err[k]; ++k; }
        out->inline_len = k; out->val[0] = r < 0 ? r : -1; dc_libera(&d); return 0;
    }
    uint32_t cap = dc_serializa_tam(&d); char *b = (char *)kmalloc(cap);
    uint32_t n = b ? dc_serializa(&d, b, cap) : 0;
    dc_libera(&d);
    if (!n) { out->val[0] = -2; return 0; }
    out->val[0] = 0; out->data_va = (uint64_t)(uintptr_t)b; out->data_len = n;
    return 0;
}

/* SOMA_357_CONTACTOS: lee un .vcf que llega de fuera (Google, el movil...). Fichas de tamano fijo y, detras, las fotos en bytes. */
static int vcard(const struct sbx_in *in, const uint8_t *data, struct sbx_out *out)
{
    int32_t max = in->arg[0]; int32_t fcap = in->arg[1], fmax = in->arg[2];
    if (max < 1 || max > CT_MAX || fcap < 0 || fcap > (32 << 20) || fmax < 0 || fmax > fcap) { out->status = -1; return 0; }
    uint64_t fichas = (uint64_t)(uint32_t)max * sizeof(struct ct_contacto);
    uint8_t *buf = (uint8_t *)kmalloc((size_t)(fichas + (uint32_t)fcap + 1u));
    if (!buf) { out->status = -2; return 0; }
    memset(buf, 0, (size_t)fichas);
    uint32_t fn = 0;
    int n = ct_vcard_lee((const char *)data, in->len, (struct ct_contacto *)buf, max, fcap ? buf + fichas : 0, (uint32_t)fcap, (uint32_t)fmax, &fn);
    out->status = 0; out->val[0] = n; out->val[1] = (int32_t)fn;
    if (n > 0) {
        if (fn) memmove(buf + (uint64_t)n * sizeof(struct ct_contacto), buf + fichas, fn);   /* las fotos, pegadas a la ultima ficha */
        out->data_va = (uint64_t)(uintptr_t)buf; out->data_len = (uint64_t)n * sizeof(struct ct_contacto) + fn;
    }
    return 0;
}

/* SOMA_635_PRES_PPTX: lee un PowerPoint que llega de fuera y lo devuelve en "SOMA-PRES 1" con sus imagenes detras */
static int presentacion(const struct sbx_in *in, const uint8_t *data, struct sbx_out *out)
{
    static struct pr_pres p; static struct pr_medios m; int av = 0; char err[192]; err[0] = 0;
    out->status = 0;
    int r = pr_lee_pptx(&p, data, in->len, &m, &av, err, sizeof err);
    if (r) { uint32_t k = 0; while (err[k] && k < SBX_OUT_INLINE) { out->inline_data[k] = (uint8_t)err[k]; ++k; } out->inline_len = k; out->val[0] = -1; return 0; }
    uint32_t cap = 4u << 20; char *t = (char *)kmalloc(cap); int n = t ? pr_guarda(&p, t, cap) : -1;
    if (n < 0) { if (t) kfree(t); pr_medios_suelta(&m); out->val[0] = -2; return 0; }
    uint64_t tot = (uint64_t)n + 1u; for (int i = 0; i < m.n; i++) tot += 12u + m.m[i].n;
    uint8_t *b = tot < (160u << 20) ? (uint8_t *)kmalloc((size_t)tot) : 0;
    if (!b) { kfree(t); pr_medios_suelta(&m); out->val[0] = -2; return 0; }
    uint64_t o = 0; memcpy(b, t, (size_t)n); o = (uint64_t)n; b[o++] = 0; kfree(t);
    for (int i = 0; i < m.n; i++) { uint32_t l = m.m[i].n; memcpy(b + o, &l, 4); o += 4; memcpy(b + o, m.m[i].ext, 8); o += 8; memcpy(b + o, m.m[i].d, l); o += l; }
    out->val[0] = 0; out->val[1] = m.n; out->val[2] = av; out->data_va = (uint64_t)(uintptr_t)b; out->data_len = o;
    pr_medios_suelta(&m);
    return 0;
}
int sbx_main(const struct sbx_in *in, const uint8_t *data, struct sbx_out *out)
{
    if (in->op == SBX_MIME_PRES) return presentacion(in, data, out);   /* SOMA_635_PRES_PPTX */
    if (in->op == SBX_MIME_VCARD) return vcard(in, data, out);
    if (in->op == SBX_MIME_HOJA) return hoja(in, data, out);
    if (in->op == SBX_MIME_DOC) return documento(in, data, out);   /* SOMA_368_DOCUMENTOS */
    if (in->op == SBX_MIME_LEE) return lee(in, data, out);
    if (in->op == SBX_MIME_ADJ) return adjunto(in, data, out);
    if (in->op == SBX_MIME_FICHA) return ficha(in, data, out);
    out->status = -1;
    return 0;
}
