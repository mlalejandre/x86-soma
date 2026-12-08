/* SOMA_600_IMPRESION: IPP/2.0 (ver ipp.h). */
#include "ipp.h"

static uint32_t ln(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cp(char *d, uint32_t cap, const uint8_t *s, uint32_t n)
{
    if (!cap) return;
    uint32_t k = 0;
    for (uint32_t i = 0; i < n && k + 1 < cap; i++) { uint8_t c = s[i]; d[k++] = (c < 32 || c == 127) ? ' ' : (char)c; }
    d[k] = 0;
}
static int igual(const uint8_t *a, uint32_t an, const char *b) { uint32_t bn = ln(b); if (an != bn) return 0; for (uint32_t i = 0; i < an; i++) if (a[i] != (uint8_t)b[i]) return 0; return 1; }
static int empieza(const uint8_t *a, uint32_t an, const char *b) { uint32_t bn = ln(b); if (an < bn) return 0; for (uint32_t i = 0; i < bn; i++) if (a[i] != (uint8_t)b[i]) return 0; return 1; }
static uint32_t be16(const uint8_t *p) { return ((uint32_t)p[0] << 8) | p[1]; }
static uint32_t be32(const uint8_t *p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }

/* ---------------------------------------------------------------- escribir */
static void put(struct ipp_w *w, const void *v, uint32_t n)
{
    if (w->err || n > w->cap - w->n) { w->err = 1; return; }
    const uint8_t *s = (const uint8_t *)v; for (uint32_t i = 0; i < n; i++) w->b[w->n + i] = s[i];
    w->n += n;
}
static void put8(struct ipp_w *w, uint8_t v) { put(w, &v, 1); }
static void put16(struct ipp_w *w, uint32_t v) { uint8_t b[2] = { (uint8_t)(v >> 8), (uint8_t)v }; put(w, b, 2); }
static void put32(struct ipp_w *w, uint32_t v) { uint8_t b[4] = { (uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v }; put(w, b, 4); }

void ipp_w_ini(struct ipp_w *w, uint8_t *buf, uint32_t cap, uint16_t op, uint32_t req_id)
{
    w->b = buf; w->n = 0; w->cap = cap; w->err = 0;
    put8(w, 2); put8(w, 0); put16(w, op); put32(w, req_id);
}
void ipp_w_grupo(struct ipp_w *w, uint8_t tag) { put8(w, tag); }
void ipp_w_attr(struct ipp_w *w, uint8_t vtag, const char *nombre, const void *v, uint32_t vn)
{
    uint32_t nn = ln(nombre);
    if (nn > 0x7FFF || vn > 0x7FFF) { w->err = 1; return; }
    put8(w, vtag); put16(w, nn); put(w, nombre, nn); put16(w, vn); put(w, v, vn);
}
void ipp_w_str(struct ipp_w *w, uint8_t vtag, const char *nombre, const char *s) { ipp_w_attr(w, vtag, nombre, s, ln(s)); }
void ipp_w_int(struct ipp_w *w, uint8_t vtag, const char *nombre, int32_t v)
{
    uint8_t b[4] = { (uint8_t)((uint32_t)v >> 24), (uint8_t)((uint32_t)v >> 16), (uint8_t)((uint32_t)v >> 8), (uint8_t)v };
    ipp_w_attr(w, vtag, nombre, b, 4);
}
int ipp_w_fin(struct ipp_w *w) { put8(w, IPP_TAG_END); return w->err ? -1 : (int)w->n; }

static void cabecera_op(struct ipp_w *w, const char *uri, const char *usuario)
{
    ipp_w_grupo(w, IPP_TAG_OPERATION);
    ipp_w_str(w, IPP_V_CHARSET, "attributes-charset", "utf-8");
    ipp_w_str(w, IPP_V_LANGUAGE, "attributes-natural-language", "es");
    ipp_w_str(w, IPP_V_URI, "printer-uri", uri);
    ipp_w_str(w, IPP_V_NAME, "requesting-user-name", usuario && usuario[0] ? usuario : "soma");
}
int ipp_pide_atributos(uint8_t *buf, uint32_t cap, const char *uri, uint32_t req_id)
{
    static const char *const Q[] = { "printer-make-and-model", "printer-name", "printer-info", "printer-location", "printer-state",
        "printer-state-message", "printer-state-reasons", "document-format-supported", "pwg-raster-document-resolution-supported",
        "pwg-raster-document-type-supported", "color-supported", "sides-supported", "media-default", 0 };
    struct ipp_w w; ipp_w_ini(&w, buf, cap, IPP_OP_GET_PRINTER_ATTRIBUTES, req_id);
    cabecera_op(&w, uri, 0);
    for (int i = 0; Q[i]; i++) ipp_w_str(&w, IPP_V_KEYWORD, i ? "" : "requested-attributes", Q[i]);
    return ipp_w_fin(&w);
}
int ipp_pide_imprimir(uint8_t *buf, uint32_t cap, const struct ipp_trabajo *t, uint32_t req_id)
{
    struct ipp_w w; ipp_w_ini(&w, buf, cap, IPP_OP_PRINT_JOB, req_id);
    cabecera_op(&w, t->uri, t->usuario);
    ipp_w_str(&w, IPP_V_NAME, "job-name", t->nombre && t->nombre[0] ? t->nombre : "Documento de SOMA");
    ipp_w_str(&w, IPP_V_MIME, "document-format", t->formato);
    ipp_w_grupo(&w, IPP_TAG_JOB);
    ipp_w_int(&w, IPP_V_INTEGER, "copies", t->copias > 0 ? t->copias : 1);
    if (t->papel && t->papel[0]) ipp_w_str(&w, IPP_V_KEYWORD, "media", t->papel);
    if (t->caras && t->caras[0]) ipp_w_str(&w, IPP_V_KEYWORD, "sides", t->caras);
    if (t->color && t->color[0]) ipp_w_str(&w, IPP_V_KEYWORD, "print-color-mode", t->color);
    return ipp_w_fin(&w);
}
int ipp_pide_estado_trabajo(uint8_t *buf, uint32_t cap, const char *uri, int32_t job_id, uint32_t req_id)
{
    struct ipp_w w; ipp_w_ini(&w, buf, cap, IPP_OP_GET_JOB_ATTRIBUTES, req_id);
    cabecera_op(&w, uri, 0);
    ipp_w_int(&w, IPP_V_INTEGER, "job-id", job_id);
    ipp_w_str(&w, IPP_V_KEYWORD, "requested-attributes", "job-state");
    ipp_w_str(&w, IPP_V_KEYWORD, "", "job-state-reasons");
    return ipp_w_fin(&w);
}

/* ---------------------------------------------------------------- leer */
int ipp_lee(const uint8_t *m, uint32_t n, struct ipp_resp *r)
{
    uint8_t *z = (uint8_t *)r; for (uint32_t i = 0; i < sizeof *r; i++) z[i] = 0;
    r->color = -1;
    if (!m || n < 9) return -1;
    r->version = (uint16_t)be16(m); r->estado = (uint16_t)be16(m + 2); r->req_id = be32(m + 4);
    uint32_t p = 8;
    const uint8_t *nombre = 0; uint32_t nn = 0;                   /* el del atributo en curso (los valores de mas vienen sin nombre) */
    while (p < n) {
        uint8_t tag = m[p++];
        if (tag == IPP_TAG_END) { r->ok = 1; return 0; }
        if (tag < 0x10) continue;                                   /* delimitador de grupo */
        if (p + 2 > n) return -1;
        uint32_t l = be16(m + p); p += 2;
        if (p + l + 2 > n) return -1;
        if (l) { nombre = m + p; nn = l; }
        p += l;
        uint32_t vl = be16(m + p); p += 2;
        if (p + vl > n) return -1;
        const uint8_t *v = m + p; p += vl;
        if (!nombre) continue;
        if (igual(nombre, nn, "printer-make-and-model")) cp(r->modelo, sizeof r->modelo, v, vl);
        else if (igual(nombre, nn, "printer-name")) cp(r->nombre, sizeof r->nombre, v, vl);
        else if (igual(nombre, nn, "printer-info")) cp(r->info, sizeof r->info, v, vl);
        else if (igual(nombre, nn, "printer-location")) cp(r->ubicacion, sizeof r->ubicacion, v, vl);
        else if (igual(nombre, nn, "printer-state-message") || igual(nombre, nn, "status-message")) { if (!r->mensaje[0]) cp(r->mensaje, sizeof r->mensaje, v, vl); }
        else if (igual(nombre, nn, "printer-state") && vl == 4) r->estado_impresora = (int)be32(v);
        else if (igual(nombre, nn, "job-state") && vl == 4) r->estado_trabajo = (int)be32(v);
        else if (igual(nombre, nn, "job-id") && vl == 4) r->job_id = (int32_t)be32(v);
        else if (igual(nombre, nn, "color-supported") && vl == 1) r->color = v[0] ? 1 : 0;
        else if (igual(nombre, nn, "media-default")) cp(r->papel, sizeof r->papel, v, vl);
        else if (igual(nombre, nn, "sides-supported")) { if (empieza(v, vl, "two-sided")) r->doble_cara = 1; }
        else if (igual(nombre, nn, "document-format-supported")) { if (r->nformatos < IPP_MAX_FMT) cp(r->formatos[r->nformatos++], sizeof r->formatos[0], v, vl); }
        else if (igual(nombre, nn, "pwg-raster-document-type-supported")) {
            if (igual(v, vl, "srgb_8")) r->raster_srgb8 = 1; else if (igual(v, vl, "sgray_8")) r->raster_sgray8 = 1;
        }
        else if (igual(nombre, nn, "pwg-raster-document-resolution-supported") && vl == 9 && r->nres < IPP_MAX_RES) {
            int x = (int)be32(v), y = (int)be32(v + 4);
            if (v[8] == 4) { x = x * 254 / 100; y = y * 254 / 100; }     /* puntos por cm -> por pulgada */
            r->res_x[r->nres] = x; r->res_y[r->nres] = y; r->nres++;
        }
        else if ((igual(nombre, nn, "job-state-reasons") || igual(nombre, nn, "printer-state-reasons")) && !r->razones[0] && !igual(v, vl, "none"))
            cp(r->razones, sizeof r->razones, v, vl);
    }
    return -1;                                                      /* sin la etiqueta de fin */
}
int ipp_admite(const struct ipp_resp *r, const char *f)
{
    for (int i = 0; i < r->nformatos; i++) if (igual((const uint8_t *)r->formatos[i], ln(r->formatos[i]), f)) return 1;
    return 0;
}
const char *ipp_estado_texto(uint16_t e)
{
    if (e <= 0x00FF) return "correcto";
    switch (e) {
    case 0x0400: return "peticion no valida";
    case 0x0401: return "prohibido";
    case 0x0402: case 0x0403: return "hace falta identificarse";
    case 0x0406: return "no encontrada";
    case 0x040A: return "documento no admitido (formato)";
    case 0x040B: return "atributos no admitidos";
    case 0x040C: return "uri no admitida";
    case 0x0500: return "error interno de la impresora";
    case 0x0501: return "operacion no admitida";
    case 0x0506: return "la impresora no acepta trabajos";
    case 0x0507: return "la impresora esta ocupada";
    default: return e >= 0x0500 ? "error de la impresora" : "error en la peticion";
    }
}
const char *ipp_estado_impresora_texto(int e) { return e == 3 ? "lista" : e == 4 ? "imprimiendo" : e == 5 ? "parada" : "sin estado"; }
const char *ipp_estado_trabajo_texto(int e)
{
    switch (e) {
    case 3: return "en cola"; case 4: return "retenido"; case 5: return "imprimiendo"; case 6: return "detenido";
    case 7: return "cancelado"; case 8: return "abortado"; case 9: return "terminado"; default: return "sin estado";
    }
}
