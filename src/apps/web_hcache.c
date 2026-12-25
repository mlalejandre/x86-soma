/* SOMA_353_CACHE_HTTP: cache de subrecursos en memoria (ver web_hcache.h).
 * En el portatil SOMA habla TLS directamente y no habia ninguna cache: cada pagina volvia a bajar todo su CSS, JavaScript,
 * fuentes e imagenes, tambien al volver atras o al abrir otra noticia del mismo sitio. Solo se guardan respuestas que el
 * servidor declara frescas (web_net.c: wn_cache_secs). La navegacion principal (el HTML de la pagina) nunca sale de aqui.
 * SOMA_1105_CACHE: lo caducado con ETag o Last-Modified se queda y se pregunta si ha cambiado (304: vale el que hay); lo que depende de quien pide (Vary: Origin, Accept)
 * se guarda con quien lo pidio.
 * SOMA_1111_FETCH_CACHE: de lo que pide el JavaScript se guardan tambien las cabeceras, que la pagina puede leer.
 * SOMA_1105: caben cuatro veces mas cosas: una portada grande son 50 MB y con 48 en total se echaba a si misma. */
#include "web_hcache.h"
#include "web_util.h"

#define HC_N 2048
#define HC_MAX_ONE (16u << 20)           /* SOMA_1105: eran 4 MiB; una respuesta mayor no se guarda */
#define HC_MAX_SECS (30u * 86400u)

struct hc_ent { uint32_t h, quien; uint8_t bin, varia, acac; char *url, *final_url, *body, *acao, *cab; uint32_t len, cab_n; char ctype[96], charset[24], etag[128], modif[40]; uint64_t exp, mientras, used; };
static struct hc_ent *hc_tab;            /* HC_N; se pide la primera vez */
static uint32_t hc_used_bytes, hc_n, hc_budget_set;

static uint32_t hc_budget(void)
{
    if (hc_budget_set) return hc_budget_set;
#if defined(SOMA_WEBSVC)
    size_t m = kheap_max_bytes(); return m >= ((size_t)1536 << 20) ? (256u << 20) : m >= ((size_t)768 << 20) ? (96u << 20) : web_big_mem() ? (48u << 20) : (12u << 20);
#else
    return 12u << 20;
#endif
}
static char *hc_dup(const char *s) { uint32_t n = wu_strlen(s); char *p = (char *)kmalloc(n + 1u); if (p) memcpy(p, s, n + 1u); return p; }
static uint32_t hc_cost(const struct hc_ent *e) { return e->len + 1u + e->cab_n + wu_strlen(e->url) + wu_strlen(e->final_url) + 2u + (uint32_t)sizeof *e; }
static void hc_drop(struct hc_ent *e)
{
    if (!e->url) return;
    hc_used_bytes -= hc_cost(e); hc_n--;
    kfree(e->url); kfree(e->final_url); kfree(e->body); if (e->acao) kfree(e->acao);
    if (e->cab) kfree(e->cab);
    memset(e, 0, sizeof *e);
}
static struct hc_ent *hc_find(const char *url, uint32_t h, int bin, uint32_t quien)
{
    if (hc_tab) for (int i = 0; i < HC_N; i++) { struct hc_ent *e = &hc_tab[i]; if (e->h == h && e->url && e->bin == (uint8_t)bin && (!e->varia || e->quien == quien) && wu_streq(e->url, url)) return e; }
    return 0;
}
static int hc_copia(struct hc_ent *e, uint32_t max_body, struct wn_resp *rs)
{
    if (max_body && e->len > max_body) return 0;                         /* quien pide ahora acepta menos */
    char *b = (char *)kmalloc(e->len + 1u); if (!b) return 0;
    memcpy(b, e->body, e->len); b[e->len] = 0;
    memset(rs, 0, sizeof *rs); rs->status = 200; rs->body = b; rs->len = e->len; rs->acac = e->acac; if (e->acao) wu_copy(rs->acao, e->acao, sizeof rs->acao);
    wu_copy(rs->ctype, e->ctype, sizeof rs->ctype); wu_copy(rs->charset, e->charset, sizeof rs->charset); wu_copy(rs->final_url, e->final_url, sizeof rs->final_url);
    if (e->cab && (rs->cab = (char *)kmalloc(e->cab_n + 1u))) { memcpy(rs->cab, e->cab, e->cab_n); rs->cab[e->cab_n] = 0; rs->cab_n = e->cab_n; }      /* SOMA_1111 */
    e->used = web_now_ms();
    return 1;
}
/* SOMA_1111_FETCH_CACHE: 0: no esta; 1: esta y v dice con que preguntar (cache: 'no-cache'); con rs, ademas, una copia aunque haya caducado (cache: 'force-cache') */
int whc_como_sea(const char *url, int bin, uint32_t quien, uint32_t max_body, struct wn_resp *rs, struct wn_fresca *v)
{
    struct hc_ent *e = url ? hc_find(url, wu_hash(url, wu_strlen(url)), bin != 0, quien) : 0; if (!e || (max_body && e->len > max_body)) return 0;
    if (v) { memset(v, 0, sizeof *v); memcpy(v->etag, e->etag, sizeof v->etag); memcpy(v->modif, e->modif, sizeof v->modif); }
    return rs ? hc_copia(e, max_body, rs) : 1;
}
int whc_busca(const char *url, int bin, uint32_t quien, uint32_t max_body, struct wn_resp *rs, struct wn_fresca *v)
{
    if (!url || !rs) return 0;
    struct hc_ent *e = hc_find(url, wu_hash(url, wu_strlen(url)), bin != 0, quien);
    if (!e) return 0;
    uint64_t now = web_now_ms();
    if (now < e->exp) return hc_copia(e, max_body, rs);
    if (!e->etag[0] && !e->modif[0] && now >= e->mientras) { hc_drop(e); return 0; }      /* caducada y sin nada con que preguntar */
    if (v) { memset(v, 0, sizeof *v); memcpy(v->etag, e->etag, sizeof v->etag); memcpy(v->modif, e->modif, sizeof v->modif); }
    return now < e->mientras && hc_copia(e, max_body, rs) ? 2 : max_body && e->len > max_body ? 0 : 3;
}
int whc_get(const char *url, int bin, uint32_t max_body, struct wn_resp *rs) { struct wn_resp t; int r = whc_busca(url, bin, 0, max_body, &t, 0); if (r == 1) { *rs = t; return 1; } if (r == 2) { kfree(t.body); if (t.cab) kfree(t.cab); } return 0; }
static void hc_plazo(struct hc_ent *e, const struct wn_fresca *v)
{
    uint64_t now = web_now_ms(); uint32_t s = v->secs > 0 ? (uint32_t)v->secs : 0, m = v->mientras > 0 ? (uint32_t)v->mientras : 0;
    if (s > HC_MAX_SECS) s = HC_MAX_SECS;
    if (m > HC_MAX_SECS) m = HC_MAX_SECS;
    e->exp = now + (uint64_t)s * 1000u; e->mientras = e->exp + (uint64_t)m * 1000u; e->used = now;
}
/* 304: lo guardado sigue valiendo. 1 = rs es una copia */
int whc_renueva(const char *url, int bin, uint32_t quien, uint32_t max_body, const struct wn_fresca *v, struct wn_resp *rs)
{
    struct hc_ent *e = hc_find(url, wu_hash(url, wu_strlen(url)), bin != 0, quien); if (!e) return 0;
    hc_plazo(e, v); if (v->etag[0]) memcpy(e->etag, v->etag, sizeof e->etag);
    if (v->modif[0]) memcpy(e->modif, v->modif, sizeof e->modif);
    return rs ? hc_copia(e, max_body, rs) : 1;
}
void whc_pon(const char *url, int bin, uint32_t quien, const struct wn_resp *rs, const struct wn_fresca *v)
{
    if (!url || !rs || v->no || rs->status != 200 || !rs->body || (v->secs <= 0 && v->mientras <= 0 && !v->etag[0] && !v->modif[0])) return;
    uint32_t bud = hc_budget(); if (rs->len > HC_MAX_ONE || rs->len > bud / 4) return;
    if (!hc_tab) { hc_tab = (struct hc_ent *)kmalloc(HC_N * sizeof *hc_tab); if (!hc_tab) return; memset(hc_tab, 0, HC_N * sizeof *hc_tab); }
    uint32_t h = wu_hash(url, wu_strlen(url));
    struct hc_ent *old = hc_find(url, h, bin != 0, quien); if (old) hc_drop(old);
    struct hc_ent n; memset(&n, 0, sizeof n);
    n.url = hc_dup(url); n.final_url = hc_dup(rs->final_url[0] ? rs->final_url : url); n.body = (char *)kmalloc(rs->len + 1u); n.acao = rs->acao[0] ? hc_dup(rs->acao) : 0;
    if (rs->cab && rs->cab_n && rs->cab_n <= 16384 && (n.cab = (char *)kmalloc(rs->cab_n))) { memcpy(n.cab, rs->cab, rs->cab_n); n.cab_n = rs->cab_n; }      /* SOMA_1111; si no cabe, se hacen al servirla */
    if (!n.url || !n.final_url || !n.body || (rs->acao[0] && !n.acao)) { kfree(n.url); kfree(n.final_url); kfree(n.body); kfree(n.acao); if (n.cab) kfree(n.cab); return; }
    memcpy(n.body, rs->body, rs->len); n.body[rs->len] = 0; n.len = rs->len; n.h = h; n.bin = (uint8_t)(bin != 0); n.varia = v->varia != 0; n.quien = quien; n.acac = rs->acac != 0;
    wu_copy(n.ctype, rs->ctype, sizeof n.ctype); wu_copy(n.charset, rs->charset, sizeof n.charset); memcpy(n.etag, v->etag, sizeof n.etag); memcpy(n.modif, v->modif, sizeof n.modif);
    hc_plazo(&n, v);
    for (;;) {   /* sitio: se echa la menos usada hasta que quepa */
        int fr = -1, lru = -1;
        for (int i = 0; i < HC_N; i++) { if (!hc_tab[i].url) { if (fr < 0) fr = i; } else if (lru < 0 || hc_tab[i].used < hc_tab[lru].used) lru = i; }
        if (fr >= 0 && hc_used_bytes + hc_cost(&n) <= bud) { hc_tab[fr] = n; hc_used_bytes += hc_cost(&n); hc_n++; return; }
        if (lru < 0) { kfree(n.url); kfree(n.final_url); kfree(n.body); kfree(n.acao); if (n.cab) kfree(n.cab); return; }
        hc_drop(&hc_tab[lru]);
    }
}
void whc_put(const char *url, int bin, const struct wn_resp *rs) { if (!rs || rs->cache_s <= 0) return; struct wn_fresca v; memset(&v, 0, sizeof v); v.secs = rs->cache_s; whc_pon(url, bin, 0, rs, &v); }
void whc_set_budget(uint32_t bytes) { hc_budget_set = bytes; }
void whc_clear(void) { if (hc_tab) for (int i = 0; i < HC_N; i++) hc_drop(&hc_tab[i]); }
uint32_t whc_bytes(void) { return hc_used_bytes; }
uint32_t whc_count(void) { return hc_n; }
