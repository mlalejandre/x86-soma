/* SOMA_364_CHAT_VIVO: ver llm_vivo.h */
#include "llm_vivo.h"

static void put(char *d, uint32_t cap, uint32_t *n, const char *s, uint32_t k)
{
    if (!d || !cap) return;
    for (uint32_t i = 0; i < k && *n + 1 < cap; ++i) d[(*n)++] = s[i];
    d[*n < cap ? *n : cap - 1] = 0;
}
static void putc_(char *d, uint32_t cap, uint32_t *n, char c) { put(d, cap, n, &c, 1); }
static void put_utf8(char *d, uint32_t cap, uint32_t *n, uint32_t c)
{
    char b[4]; uint32_t k;
    if (c < 0x80) { b[0] = (char)c; k = 1; }
    else if (c < 0x800) { b[0] = (char)(0xC0 | (c >> 6)); b[1] = (char)(0x80 | (c & 63)); k = 2; }
    else if (c < 0x10000) { b[0] = (char)(0xE0 | (c >> 12)); b[1] = (char)(0x80 | ((c >> 6) & 63)); b[2] = (char)(0x80 | (c & 63)); k = 3; }
    else { b[0] = (char)(0xF0 | (c >> 18)); b[1] = (char)(0x80 | ((c >> 12) & 63)); b[2] = (char)(0x80 | ((c >> 6) & 63)); b[3] = (char)(0x80 | (c & 63)); k = 4; }
    put(d, cap, n, b, k);
}
static int hexv(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

/* ---------------------------------------------------------------- JSON minimo */
static const char *sp(const char *p, const char *e) { while (p < e && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++; return p; }
/* p apunta a la comilla de una cadena: la decodifica en d (si d) y devuelve el puntero de detras (0 si esta incompleta) */
static const char *jstr(const char *p, const char *e, char *d, uint32_t cap, uint32_t *n)
{
    if (p >= e || *p != '"') return 0;
    p++;
    while (p < e && *p != '"') {
        if (*p != '\\') { if (d) putc_(d, cap, n, *p); p++; continue; }
        if (++p >= e) return 0;
        char c = *p++;
        switch (c) {
        case 'n': if (d) putc_(d, cap, n, '\n'); break;
        case 't': if (d) putc_(d, cap, n, '\t'); break;
        case 'r': if (d) putc_(d, cap, n, '\r'); break;
        case 'b': case 'f': break;
        case 'u': {
            if (e - p < 4) return 0;
            uint32_t u = 0; for (int k = 0; k < 4; ++k) { int v = hexv(p[k]); if (v < 0) return 0; u = u * 16 + (uint32_t)v; }
            p += 4;
            if (u >= 0xD800 && u < 0xDC00 && e - p >= 6 && p[0] == '\\' && p[1] == 'u') {
                uint32_t w = 0; int ok = 1; for (int k = 0; k < 4; ++k) { int v = hexv(p[2 + k]); if (v < 0) { ok = 0; break; } w = w * 16 + (uint32_t)v; }
                if (ok && w >= 0xDC00 && w < 0xE000) { u = 0x10000 + ((u - 0xD800) << 10) + (w - 0xDC00); p += 6; }
            }
            if (d) put_utf8(d, cap, n, u);
            break; }
        default: if (d) putc_(d, cap, n, c);
        }
    }
    return p < e ? p + 1 : 0;
}
/* busca "clave": desde `desde` hasta e (como clave: seguida de ':'); devuelve el puntero al valor o 0 */
static const char *jkey(const char *desde, const char *e, const char *k)
{
    uint32_t kl = 0; while (k[kl]) kl++;
    for (const char *p = desde; p + kl + 2 < e; ++p) {
        if (*p != '"') continue;
        uint32_t i = 0; while (i < kl && p + 1 + i < e && p[1 + i] == k[i]) i++;
        if (i < kl || p + 1 + kl >= e || p[1 + kl] != '"') continue;
        const char *q = sp(p + 2 + kl, e);
        if (q < e && *q == ':') return sp(q + 1, e);
    }
    return 0;
}
/* el valor de "clave" (cadena) a partir de `desde`, anadido a d; 1 si habia */
static int jget(const char *desde, const char *e, const char *k, char *d, uint32_t cap, uint32_t *n)
{
    const char *v = jkey(desde, e, k);
    if (!v || v >= e || *v != '"') return 0;
    return jstr(v, e, d, cap, n) != 0;
}
static int contiene(const char *a, const char *e, const char *s)
{
    uint32_t sl = 0; while (s[sl]) sl++;
    for (const char *p = a; p + sl <= e; ++p) { uint32_t i = 0; while (i < sl && p[i] == s[i]) i++; if (i == sl) return 1; }
    return 0;
}

/* ---------------------------------------------------------------- un evento (lo de detras de "data:") */
static void evento(int fmt, const char *j, const char *e, struct lv_res *r)
{
    j = sp(j, e);
    if (j >= e || *j != '{') return;                             /* [DONE] y similares */
    r->eventos++;
    if (jkey(j, e, "error")) {                                   /* {"error":{"message":...}} (OpenAI, Claude, llama-server) */
        uint32_t k = 0; r->err[0] = 0;
        const char *x = jkey(j, e, "error");
        if (!jget(x, e, "message", r->err, sizeof r->err, &k) && *x == '"') (void)jstr(x, e, r->err, sizeof r->err, &k);
        if (!r->err[0]) { k = 0; put(r->err, sizeof r->err, &k, "error del servidor", 18); }
        return;
    }
    {   /* SOMA_598: por que paro (llega en el ultimo trozo; null mientras tanto, que no es cadena y no se lee) */
        char f[24]; uint32_t k = 0; f[0] = 0;
        if (jget(j, e, "finish_reason", f, sizeof f, &k) || (k = 0, jget(j, e, "stop_reason", f, sizeof f, &k)) || (k = 0, jget(j, e, "finishReason", f, sizeof f, &k)))
            if (f[0]) { uint32_t q = 0; r->fin[0] = 0; put(r->fin, sizeof r->fin, &q, f, k); }
    }
    if (fmt == LV_CLAUDE) {
        if (!contiene(j, e, "\"content_block_delta\"")) return;
        const char *d = jkey(j, e, "delta"); if (!d) return;
        if (!jget(d, e, "text", r->txt, r->tcap, &r->tn)) (void)jget(d, e, "thinking", r->pen, r->pcap, &r->pn);
        return;
    }
    if (fmt == LV_GEMINI) {                                      /* cada parte: {"text":"...", "thought":true?} */
        const char *p = j;
        for (;;) {
            const char *v = jkey(p, e, "text");
            if (!v || *v != '"') return;
            const char *f = jstr(v, e, 0, 0, 0); if (!f) return;
            const char *cierre = f; while (cierre < e && *cierre != '}') cierre++;
            const char *ab = v; while (ab > j && *ab != '{') ab--;
            int pensado = contiene(ab, cierre, "\"thought\":true") || contiene(ab, cierre, "\"thought\": true");
            if (pensado) (void)jstr(v, e, r->pen, r->pcap, &r->pn); else (void)jstr(v, e, r->txt, r->tcap, &r->tn);
            p = f;
        }
    }
    /* compatible con OpenAI: choices[0].delta.{content, reasoning_content|reasoning} */
    const char *d = jkey(j, e, "delta"); if (!d) return;
    if (!jget(d, e, "reasoning_content", r->pen, r->pcap, &r->pn)) (void)jget(d, e, "reasoning", r->pen, r->pcap, &r->pn);
    (void)jget(d, e, "content", r->txt, r->tcap, &r->tn);
}
static void linea(int fmt, const char *l, uint32_t n, struct lv_res *r)
{
    while (n && (l[n - 1] == '\r')) n--;
    if (n >= 5 && l[0] == 'd' && l[1] == 'a' && l[2] == 't' && l[3] == 'a' && l[4] == ':') evento(fmt, l + 5, l + n, r);
}

/* ---------------------------------------------------------------- lector del cuerpo (con o sin chunked) */
struct rd { const char *p; uint32_t n, i, left; int chunked, crlf; };
static int rd_get(struct rd *r)
{
    if (!r->chunked) return r->i < r->n ? (unsigned char)r->p[r->i++] : -1;
    for (;;) {
        if (r->left) { if (r->i >= r->n) return -1; r->left--; if (!r->left) r->crlf = 1; return (unsigned char)r->p[r->i++]; }
        if (r->crlf) { if (r->i + 2 > r->n) return -1; r->i += 2; r->crlf = 0; }
        uint32_t j = r->i, v = 0; int nd = 0;
        while (j < r->n && hexv(r->p[j]) >= 0 && nd < 8) { v = v * 16 + (uint32_t)hexv(r->p[j]); j++; nd++; }
        while (j < r->n && r->p[j] != '\n') j++;
        if (j >= r->n || !nd || !v) return -1;                   /* incompleto, mal formado o fin (0) */
        r->i = j + 1; r->left = v;
    }
}
static int es_chunked(const char *h, uint32_t n)
{
    for (uint32_t i = 0; i + 18 <= n; ++i) {
        if (i && h[i - 1] != '\n') continue;
        const char *k = "transfer-encoding:"; uint32_t j = 0;
        while (j < 18 && (h[i + j] | 0x20) == k[j]) j++;
        if (j < 18) continue;
        for (uint32_t q = i + 18; q + 7 <= n && h[q] != '\r' && h[q] != '\n'; ++q) {
            const char *c = "chunked"; uint32_t t = 0; while (t < 7 && (h[q + t] | 0x20) == c[t]) t++;
            if (t == 7) return 1;
        }
    }
    return 0;
}

void lv_think(const char *s, uint32_t n, struct lv_res *r)
{
    uint32_t i = 0; while (i < n && (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t')) i++;
    static const char A[] = "<think>", B[] = "</think>";
    if (n - i >= 7) {
        uint32_t k = 0; while (k < 7 && s[i + k] == A[k]) k++;
        if (k == 7) {
            uint32_t a = i + 7, f = a;
            for (; f + 8 <= n; ++f) { uint32_t t = 0; while (t < 8 && s[f + t] == B[t]) t++; if (t == 8) break; }
            if (f + 8 > n) { put(r->pen, r->pcap, &r->pn, s + a, n - a); return; }   /* aun pensando */
            put(r->pen, r->pcap, &r->pn, s + a, f - a);
            uint32_t q = f + 8; while (q < n && (s[q] == ' ' || s[q] == '\n' || s[q] == '\r')) q++;
            put(r->txt, r->tcap, &r->tn, s + q, n - q);
            return;
        }
    } else {                                                     /* "<thi" a medias: aun no se sabe */
        uint32_t k = 0; while (i + k < n && s[i + k] == A[k]) k++;
        if (k && i + k == n) return;
    }
    put(r->txt, r->tcap, &r->tn, s, n);
}

int lv_fin_por_limite(const char *f)
{
    static const char *const L[] = { "length", "max_tokens", "MAX_TOKENS", "model_length", 0 };
    for (int i = 0; L[i]; i++) { const char *a = f, *b = L[i]; while (*b && *a == *b) { a++; b++; } if (!*b && !*a) return 1; }
    return 0;
}
void lv_fin_json(const char *json, char *fin, uint32_t cap)
{
    if (!cap) return;
    fin[0] = 0;
    if (!json) return;
    const char *e = json; while (*e) e++;
    uint32_t k = 0;
    if (!jget(json, e, "finish_reason", fin, cap, &k)) { k = 0; if (!jget(json, e, "stop_reason", fin, cap, &k)) { k = 0; (void)jget(json, e, "finishReason", fin, cap, &k); } }
}
int lv_sse(int fmt, const char *raw, uint32_t n, int cabeceras, int final, struct lv_res *r)
{
    r->tn = r->pn = 0; r->eventos = 0; r->err[0] = 0; r->fin[0] = 0;
    if (r->txt && r->tcap) r->txt[0] = 0;
    if (r->pen && r->pcap) r->pen[0] = 0;
    struct rd d = { raw, n, 0, 0, 0, 0 };
    if (cabeceras) {
        uint32_t h = 0; while (h + 4 <= n && !(raw[h] == '\r' && raw[h + 1] == '\n' && raw[h + 2] == '\r' && raw[h + 3] == '\n')) h++;
        if (h + 4 > n) return -1;
        d.chunked = es_chunked(raw, h);
        d.i = h + 4;
    }
    /* primer caracter del cuerpo: '{' o '[' = JSON normal (sin streaming) */
    {
        struct rd t = d; int c;
        do c = rd_get(&t); while (c == ' ' || c == '\r' || c == '\n' || c == '\t');
        if (c < 0) return -1;
        if (c == '{' || c == '[') return 0;
    }
    uint32_t ln = 0; int c;
    while ((c = rd_get(&d)) >= 0) {
        if (c == '\n') { if (r->lin) linea(fmt, r->lin, ln, r); ln = 0; continue; }
        if (r->lin && ln + 1 < r->lcap) r->lin[ln++] = (char)c;
    }
    if (final && ln && r->lin) linea(fmt, r->lin, ln, r);
    /* el <think> dentro del texto (modelos razonadores servidos sin separar) */
    if (r->txt && r->tn >= 7) {
        uint32_t i = 0; while (i < r->tn && (r->txt[i] == ' ' || r->txt[i] == '\n')) i++;
        if (r->tn - i >= 7 && r->txt[i] == '<' && r->txt[i + 1] == 't' && r->txt[i + 2] == 'h' && r->txt[i + 3] == 'i' && r->txt[i + 4] == 'n' && r->txt[i + 5] == 'k' && r->txt[i + 6] == '>') {
            /* se vuelve a partir el texto en el sitio: lo de dentro al razonamiento, lo de despues queda como texto */
            uint32_t tn = r->tn; r->tn = 0;
            char *s = r->txt;                                    /* se copia hacia atras: nunca pisa lo que falta por leer */
            uint32_t a = i + 7, f = a;
            for (; f + 8 <= tn; ++f) if (s[f] == '<' && s[f + 1] == '/' && s[f + 2] == 't' && s[f + 3] == 'h' && s[f + 4] == 'i' && s[f + 5] == 'n' && s[f + 6] == 'k' && s[f + 7] == '>') break;
            if (f + 8 > tn) { put(r->pen, r->pcap, &r->pn, s + a, tn - a); s[0] = 0; return 1; }
            put(r->pen, r->pcap, &r->pn, s + a, f - a);
            uint32_t p = f + 8; while (p < tn && (s[p] == ' ' || s[p] == '\n' || s[p] == '\r')) p++;
            uint32_t k = 0; while (p < tn) s[k++] = s[p++];
            s[k] = 0; r->tn = k;
        }
    }
    return 1;
}

int lv_pide_stream(char *body, uint32_t *len, uint32_t cap)
{
    static const char S[] = "\"stream\":true,";
    const uint32_t sl = sizeof S - 1;
    uint32_t n = *len, i = 0;
    while (i < n && body[i] != '{') i++;
    if (i >= n || n + sl + 1 > cap) return -1;
    for (uint32_t k = n; k > i + 1; --k) body[k - 1 + sl] = body[k - 1];
    for (uint32_t k = 0; k < sl; ++k) body[i + 1 + k] = S[k];
    *len = n + sl; body[*len] = 0;
    return 0;
}
