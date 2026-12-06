#include <stdint.h>

#include "console.h"
#include "http.h"
#include "llm.h"
#include "llm_proto.h"
#include "web_net.h"
#include "fs.h"
#include "thread.h"
#include "idt.h"            /* timer_get_uptime_ms */
#include "mem.h"
#include "net.h"
#include "sysinfo.h"
#include "llm_limites.inc"        /* SOMA_260_LLM_TAM: tamanos segun el contexto del modelo */
#include "llm_vivo.h"             /* SOMA_364_CHAT_VIVO */

/* SOMA_195: el servidor y el modelo ya no estan fijos en el codigo. Se leen de /etc/llm.conf (Ajustes > IA o la orden llm-config):
 * un servidor local o de la red local, o las API de ChatGPT, Claude o Gemini (llm_proto.h). Sin archivo vale lo de siempre
 * (192.168.1.200:8087, modelo nail-35b), y un servidor local por IP y sin clave se sigue pidiendo exactamente igual que antes. */
static struct llm_conf g_conf; static int g_conf_loaded;
char llm_last_error[200];
static volatile char g_llm_busy;

static void set_err(const char *a, const char *b)
{
    uint32_t n = 0;
    for (; a && *a && n < sizeof llm_last_error - 1; a++) llm_last_error[n++] = *a;
    for (; b && *b && n < sizeof llm_last_error - 1; b++) llm_last_error[n++] = (*b == '\n' || *b == '\r') ? ' ' : *b;
    llm_last_error[n] = 0;
}
static void conf_load(void)
{
    if (g_conf_loaded) return;
    static char t[4096];
    /* /etc/llm.conf es un secreto para los agentes (parche 193). Esta lectura es del nucleo, no del agente: el contenido no sale de aqui. */
    struct tcb *th = thread_current(); int am = th ? th->agent_mode : 0;
    if (th) th->agent_mode = 0;
    int n = vfs_read("/etc/llm.conf", t, sizeof t - 1);
    if (th) th->agent_mode = am;
    t[n > 0 ? n : 0] = 0;
    llm_conf_parse(&g_conf, t);
    g_conf_loaded = 1;
}
const struct llm_conf *llm_conf_get(void) { conf_load(); return &g_conf; }
void llm_conf_recarga(void) { g_conf_loaded = 0; }            /* SOMA_395_LLAVERO */
int llm_conf_save(const struct llm_conf *c)
{
    static char t[4096];
    uint32_t n = llm_conf_format(c, t, sizeof t);
    g_conf = *c; g_conf_loaded = 1;
    return vfs_write("/etc/llm.conf", t, n) < 0 ? -1 : 0;
}
/* SOMA_327_RED_FUERA: el servidor local sin clave (y el de embeddings de la memoria) por netsvc en x86_64: ring 3, un proceso por
 * peticion, hasta 10 min. Mismo contrato que http_post_json / http_get (body = 0: GET). En aarch64 (sin EL0) el cliente minimo de
 * siempre: alli wn_fetch_isolated seria el cliente del navegador, que fallaba con el servidor de casa (parche 286). */
int llm_http_local(const uint8_t ip[4], uint16_t port, const char *path, const char *body, char *resp_buf, uint32_t cap,
                   struct http_response *r, uint32_t ms, const volatile int *cancel)
{
    r->body = 0; r->body_len = 0; r->status_code = 0;
#if defined(__x86_64__)
    char url[96]; uint32_t k = 0;   /* en la pila: lo llaman el chat y la memoria desde hilos distintos */
    const char *pre = "http://"; while (*pre) url[k++] = *pre++;
    for (int i = 0; i < 4; ++i) { char d[4]; int n = 0; uint32_t v = ip[i]; do { d[n++] = (char)('0' + v % 10); v /= 10; } while (v); while (n) url[k++] = d[--n]; if (i < 3) url[k++] = '.'; }
    url[k++] = ':'; { char d[6]; int n = 0; uint32_t v = port; do { d[n++] = (char)('0' + v % 10); v /= 10; } while (v); while (n) url[k++] = d[--n]; }
    for (const char *q = path; *q && k + 1 < sizeof url; ++q) url[k++] = *q;
    url[k] = 0;
    return wn_http_simple(url, body, resp_buf, cap, r, ms, cancel);
#else
    (void)cancel;
    net_client_lock();
    int code = body ? http_post_json(ip, port, path, body, resp_buf, cap, r, ms) : http_get(ip, port, path, resp_buf, cap, r, ms);
    net_client_unlock();
    return code;
#endif
}
/* SOMA_329_IA_LOCAL: proveedor "En SOMA": el modelo (un .gguf de /modelos) corre en el motor local de ring 3 (src/arch/x86_64/ia_sys.c).
 * Recibe el mismo cuerpo que un servidor compatible con OpenAI y devuelve la misma respuesta. Si el modelo no esta en el almacen, se
 * copia una vez de la carpeta MODELOS del pendrive. Devuelve los bytes de la respuesta o < 0 (motivo en llm_last_error). */
#if defined(__x86_64__)
#include "ia_sys.h"
#include "ia_abi.h"
#endif
struct vivo_ctx { struct llm_vivo *v; struct lv_res *r; int fmt; uint64_t t; };        /* SOMA_364_CHAT_VIVO (ver mas abajo) */
static int vivo_res(struct lv_res *r, uint32_t tcap, uint32_t pcap);
static void vivo_res_libera(struct lv_res *r);
static void vivo_soma_cb(const char *t, uint32_t n, void *a);
static int llm_soma(const struct llm_conf *c, const char *body, uint32_t blen, char *resp, uint32_t cap, uint32_t ms, const volatile int *cancel, struct llm_vivo *viv)
{
#if defined(__x86_64__)
    static char ruta[160], err[220];
    const char *m = c->model[LLM_SOMA];
    if (ia_modelo_ruta(m, ruta, sizeof ruta) != 0) {
        if (ia_instala(m, err, sizeof err) != 0 || ia_modelo_ruta(m, ruta, sizeof ruta) != 0) {
            set_err("LLM: no esta el modelo en /modelos ni en la carpeta MODELOS del pendrive: ", m);
            return -1;
        }
    }
    struct lv_res r; struct vivo_ctx x = { viv, &r, 0, 0 }; int con = 0;   /* SOMA_364_CHAT_VIVO: el texto mientras se genera */
    if (viv) { con = vivo_res(&r, viv->cap ? viv->cap : 4096, viv->pcap ? viv->pcap : 4096); if (!con) vivo_res_libera(&r); else { viv->vivo = 1; viv->n = viv->pn = 0; viv->ver++; } }
    int n = ia_orden_cb(IA_CMD_CHAT, ruta, body, blen, resp, cap, ms, cancel, err, sizeof err, con ? vivo_soma_cb : 0, &x);
    if (con) vivo_res_libera(&r);
    if (n < 0) { set_err(n == -2 && !cancel ? "LLM: el modelo no admite imagenes: " : "LLM (motor local): ", err); return n == -2 ? -2 : -1; }
    return n;
#else
    (void)c; (void)body; (void)blen; (void)resp; (void)cap; (void)ms; (void)cancel; (void)viv;
    set_err("LLM: el motor local solo esta en x86_64", "");
    return -1;
#endif
}
/* "http://A.B.C.D:puerto" sin clave: el servidor local (SOMA_327: por netsvc en x86_64, ver llm_http_local) */
static int conf_legacy(uint8_t ip[4], uint16_t *port)
{
    const struct llm_conf *c = llm_conf_get();
    if (c->prov != LLM_LOCAL || c->key[LLM_LOCAL][0]) return 0;
    const char *b = c->base[LLM_LOCAL];
    const char *pre = "http://"; for (int i = 0; i < 7; i++) if (b[i] != pre[i]) return 0;
    b += 7;
    for (int k = 0; k < 4; k++) {
        uint32_t v = 0; int nd = 0;
        while (*b >= '0' && *b <= '9' && nd < 4) { v = v * 10 + (uint32_t)(*b - '0'); b++; nd++; }
        if (!nd || v > 255) return 0;
        ip[k] = (uint8_t)v;
        if (k < 3) { if (*b != '.') return 0; b++; }
    }
    uint32_t p = 80;
    if (*b == ':') { b++; p = 0; while (*b >= '0' && *b <= '9' && p < 100000) p = p * 10 + (uint32_t)(*b++ - '0'); }
    if (*b || p == 0 || p > 65535) return 0;
    *port = (uint16_t)p;
    return 1;
}

char llm_last_reply[4096];
int  llm_test_passed = 0;

static char *http_resp_buf = 0;
static char *payload_buf = 0;

/* SOMA_260_LLM_TAM: del tamano que diga llm_tam() (antes 64 KB fijos); si no hay memoria, 64 KB como antes. Con puede_cambiar
 * (solo con g_llm_busy tomado) se rehacen si cambio el tamano. */
static uint32_t g_resp_cap = 65536, g_pay_cap = 65536;
static int ensure_llm_buffers_ex(int puede_cambiar)
{
    const struct llm_tam *t = llm_tam();
    if (puede_cambiar && http_resp_buf && g_resp_cap != t->http) { kfree(http_resp_buf); http_resp_buf = 0; }
    if (puede_cambiar && payload_buf && g_pay_cap != t->peticion) { kfree(payload_buf); payload_buf = 0; }
    if (!http_resp_buf) {
        http_resp_buf = (char *)kmalloc(t->http); g_resp_cap = t->http;
        if (!http_resp_buf) { http_resp_buf = (char *)kmalloc(65536); g_resp_cap = 65536; }
    }
    if (!payload_buf) {
        payload_buf = (char *)kmalloc(t->peticion); g_pay_cap = t->peticion;
        if (!payload_buf) { payload_buf = (char *)kmalloc(65536); g_pay_cap = 65536; }
    }
    return (http_resp_buf != 0 && payload_buf != 0);
}
static int ensure_llm_buffers(void) { return ensure_llm_buffers_ex(0); }

static uint32_t my_strlen(const char *s)
{
    uint32_t len = 0;
    while (s && s[len]) {
        len++;
    }
    return len;
}

static const char *strstr_simple(const char *haystack, const char *needle)
{
    if (!haystack || !needle) return 0;
    if (!*needle) return haystack;

    for (; *haystack; haystack++) {
        const char *h = haystack;
        const char *n = needle;
        while (*h && *n && (*h == *n)) {
            h++;
            n++;
        }
        if (!*n) {
            return haystack;
        }
    }
    return 0;
}

static int build_chat_payload_mode(const char *prompt, char *dst, uint32_t max, int json_mode)
{
    const char *prefix = 
        "{\"model\":\"qwen4-35b-a3b\","   /* SOMA_536_SEPPIA */
        
        "\"messages\":["
        "{\"role\":\"system\",\"content\":\"Eres el nucleo de inteligencia artificial de SOMA (Sistema Operativo Multi-Agente) x86_64. Responde con el objeto JSON estructurado cuando se solicite.\"},"
        "{\"role\":\"user\",\"content\":\"";

    const char *suffix_plain = "\"}],\"temperature\":0.2,\"max_tokens\":8192}";
    const char *suffix_json  = "\"}],\"response_format\":{\"type\":\"json_object\",\"schema\":{\"type\":\"object\",\"properties\":{\"thought\":{\"type\":\"string\"},\"action\":{\"type\":\"string\",\"enum\":[\"tool\",\"final\"]},\"cmd\":{\"type\":\"string\"},\"verdict\":{\"type\":\"string\"}},\"required\":[\"thought\",\"action\",\"cmd\",\"verdict\"]}},\"temperature\":0.1,\"max_tokens\":8192}";
    const char *suffix = json_mode ? suffix_json : suffix_plain;

    uint32_t p = 0;
    while (*prefix && p < max - 1) {
        dst[p++] = *prefix++;
    }

    for (const char *s = prompt; *s && p < max - 1; ++s) {
        if (*s == '"' || *s == '\\') {
            if (p >= max - 2) return -1;
            dst[p++] = '\\';
            dst[p++] = *s;
        } else if (*s == '\n') {
            if (p >= max - 2) return -1;
            dst[p++] = '\\';
            dst[p++] = 'n';
        } else if (*s == '\t') {
            if (p >= max - 2) return -1;
            dst[p++] = '\\';
            dst[p++] = 't';
        } else if (*s == '\r' || (unsigned char)*s < 0x20) {
            /* omitir controles */
        } else {
            dst[p++] = *s;
        }
    }

    while (*suffix && p < max - 1) {
        dst[p++] = *suffix++;
    }

    if (p >= max) return -1;
    dst[p] = '\0';
    return (int)p;
}

static int build_chat_payload(const char *prompt, char *dst, uint32_t max)
{
    return build_chat_payload_mode(prompt, dst, max, 0);
}

static int extract_json_field(const char *json, const char *key, char *out, uint32_t out_max)
{
    if (!json || !key || !out || out_max == 0) {
        return 0;
    }

    const char *p = json;

    for (;;) {
        p = strstr_simple(p, key);
        if (!p) {
            return 0;
        }

        p += my_strlen(key);

        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') {
            p++;
        }

        if (*p != ':') {
            continue;
        }

        p++;

        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') {
            p++;
        }

        if (*p != '"') {
            continue;
        }

        p++;
        break;
    }

    uint32_t len = 0;
    while (*p && *p != '"' && len < out_max - 1) {
        if (*p == '\\') {
            p++;
            if (*p == '"') {
                out[len++] = '"';
            } else if (*p == '\\') {
                out[len++] = '\\';
            } else if (*p == 'n') {
                out[len++] = '\n';
            } else if (*p == 'r') {
                out[len++] = '\r';
            } else if (*p == 't') {
                out[len++] = '\t';
            } else if (*p == '/') {
                out[len++] = '/';
            } else if (*p == 'u') {                               /* SOMA_251_RUTAS: \uXXXX (y pares sustitutos) a UTF-8 */
                uint32_t cp = 0; int ok = 1;
                for (int k = 1; k <= 4; k++) { char c = p[k]; int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; if (v < 0) { ok = 0; break; } cp = cp * 16 + (uint32_t)v; }
                if (!ok) { out[len++] = 'u'; }
                else {
                    p += 4;
                    if (cp >= 0xD800 && cp < 0xDC00 && p[1] == '\\' && p[2] == 'u') {
                        uint32_t lo = 0; int ok2 = 1;
                        for (int k = 3; k <= 6; k++) { char c = p[k]; int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; if (v < 0) { ok2 = 0; break; } lo = lo * 16 + (uint32_t)v; }
                        if (ok2 && lo >= 0xDC00 && lo < 0xE000) { cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00); p += 6; }
                    }
                    if (cp < 0x80) out[len++] = (char)cp;
                    else if (cp < 0x800) { if (len + 2 >= out_max) break; out[len++] = (char)(0xC0 | (cp >> 6)); out[len++] = (char)(0x80 | (cp & 0x3F)); }
                    else if (cp < 0x10000) { if (len + 3 >= out_max) break; out[len++] = (char)(0xE0 | (cp >> 12)); out[len++] = (char)(0x80 | ((cp >> 6) & 0x3F)); out[len++] = (char)(0x80 | (cp & 0x3F)); }
                    else { if (len + 4 >= out_max) break; out[len++] = (char)(0xF0 | (cp >> 18)); out[len++] = (char)(0x80 | ((cp >> 12) & 0x3F)); out[len++] = (char)(0x80 | ((cp >> 6) & 0x3F)); out[len++] = (char)(0x80 | (cp & 0x3F)); }
                }
            } else if (*p) {
                out[len++] = *p;
            } else {
                break;
            }
            if (*p) p++;
        } else {
            out[len++] = *p++;
        }
    }

    out[len] = '\0';
    return (int)len;
}

static int extract_json_content(const char *json, char *out, uint32_t out_max)
{
    if (!json || !out || out_max == 0) return 0;

    uint32_t c_cap = out_max > 49152u ? out_max : 49152u, r_cap = out_max > 32768u ? out_max : 32768u;   /* SOMA_260_LLM_TAM */
    char *c_buf = (char *)kmalloc(c_cap);
    char *r_buf = (char *)kmalloc(r_cap);
    if (!c_buf || !r_buf) {
        if (c_buf) kfree(c_buf);
        if (r_buf) kfree(r_buf);
        return 0;
    }
    c_buf[0] = '\0';
    r_buf[0] = '\0';

    int c_len = extract_json_field(json, "\"content\"", c_buf, c_cap);
    int r_len = extract_json_field(json, "\"reasoning_content\"", r_buf, r_cap);

    if (c_len <= 0 && r_len <= 0) {
        kfree(c_buf);
        kfree(r_buf);
        return 0;
    }

    uint32_t p = 0;

    if (r_len > 0) {
        if (c_len <= 0) {
            const char *r_ptr = r_buf;
            while (*r_ptr && p < out_max - 1) out[p++] = *r_ptr++;
        } else if (c_buf[0] != '{') {
            const char *r_hdr = "[Razonamiento]:\n";
            while (*r_hdr && p < out_max - 1) out[p++] = *r_hdr++;
            const char *r_ptr = r_buf;
            while (*r_ptr && p < out_max - 1) out[p++] = *r_ptr++;
            if (p < out_max - 2) { out[p++] = '\n'; out[p++] = '\n'; }
            const char *c_hdr = "[Respuesta]:\n";
            while (*c_hdr && p < out_max - 1) out[p++] = *c_hdr++;
            const char *c_ptr = c_buf;
            while (*c_ptr && p < out_max - 1) out[p++] = *c_ptr++;
        } else {
            if (strstr_simple(c_buf, "\"thought\":\"\"") != 0 || strstr_simple(c_buf, "\"thought\"") == 0) {
                const char *r_hdr = "<think>";
                while (*r_hdr && p < out_max - 1) out[p++] = *r_hdr++;
                const char *r_ptr = r_buf;
                while (*r_ptr && p < out_max - 1) out[p++] = *r_ptr++;
                const char *r_ftr = "</think>\n";
                while (*r_ftr && p < out_max - 1) out[p++] = *r_ftr++;
            }
            const char *c_ptr = c_buf;
            while (*c_ptr && p < out_max - 1) out[p++] = *c_ptr++;
        }
    } else {
        const char *c_ptr = c_buf;
        while (*c_ptr && p < out_max - 1) {
            out[p++] = *c_ptr++;
        }
    }
    out[p] = '\0';

    kfree(c_buf);
    kfree(r_buf);

    char *start = out;
    while (*start == ' ' || *start == '\t' || *start == '\r' || *start == '\n') {
        start++;
    }
    if (start != out) {
        uint32_t i = 0;
        while (start[i]) {
            out[i] = start[i];
            i++;
        }
        out[i] = '\0';
        p = i;
    }

    while (p > 0 && (out[p - 1] == ' ' || out[p - 1] == '\t' ||
                     out[p - 1] == '\r' || out[p - 1] == '\n')) {
        out[--p] = '\0';
    }

    return (int)p;
}

static int llm_health_unlocked(void)
{
    if (!ensure_llm_buffers()) return 0;
    struct http_response resp;
    uint8_t ip[4]; uint16_t port;
    if (llm_conf_get()->prov == LLM_SOMA) {               /* SOMA_329_IA_LOCAL: "sano" = el modelo esta en el almacen (o en el pendrive) */
#if defined(__x86_64__)
        char r[160]; const char *why;
        if (!ia_disponible(&why)) { set_err("LLM: ", why); return 0; }
        if (ia_modelo_ruta(llm_conf_get()->model[LLM_SOMA], r, sizeof r) == 0) return 1;
        set_err("LLM: no esta el modelo en /modelos: ", llm_conf_get()->model[LLM_SOMA]);
#else
        set_err("LLM: el motor local solo esta en x86_64", "");
#endif
        return 0;
    }
    if (!conf_legacy(ip, &port)) {                       /* SOMA_195: API en la nube o servidor con nombre/clave: "sano" = bien configurado (sin gastar una peticion) */
        struct llm_http h; int r = llm_proto_models(llm_conf_get(), &h);
        if (r != LLM_P_OK) { set_err("LLM: ", llm_proto_strerror(r)); return 0; }
        return 1;
    }
    int code = llm_http_local(ip, port, "/health", 0, http_resp_buf, g_resp_cap, &resp, 5000, 0);   /* SOMA_260_LLM_TAM; SOMA_327 */
    if (code == 404) code = llm_http_local(ip, port, "/v1/models", 0, http_resp_buf, g_resp_cap, &resp, 5000, 0);   /* SOMA_355_STRATA: servidor sin /health */
    if (code != 200) set_err("LLM: el servidor local no responde en ", llm_conf_get()->base[LLM_LOCAL]);
    else {
        /* SOMA_355_STRATA: si el servidor sirve UN solo modelo y no es el configurado (p. ej. ejecutar.py lanzo Strata, que tiene su
         * propio nombre y puede no aceptar otro), se adopta el suyo. Con llama-server no cambia nada: sirve el alias configurado. */
        struct http_response r2;
        if (llm_http_local(ip, port, "/v1/models", 0, http_resp_buf, g_resp_cap, &r2, 5000, 0) == 200 && r2.body) {
            static char lista[1024]; static const struct llm_conf oa = { .prov = LLM_LOCAL };
            int n = llm_proto_model_list(&oa, r2.body, lista, sizeof lista);
            const char *cur = llm_conf_get()->model[LLM_LOCAL]; uint32_t l = 0; while (lista[l] && lista[l] != '\n') l++;
            int igual = l > 0 && my_strlen(cur) == l; for (uint32_t i = 0; igual && i < l; i++) if (cur[i] != lista[i]) igual = 0;
            if (n == 1 && l > 0 && l < LLM_MODEL_MAX && !igual) {
                static struct llm_conf c; c = *llm_conf_get(); lista[l] = 0;
                if (llm_conf_set(&c, LLM_LOCAL, "modelo", lista) == 0) (void)llm_conf_save(&c);
                kprint("LLM: el servidor sirve el modelo "); kprint(lista); kprint(" (adoptado)\n");
            }
            llm_tam_auto(llm_tam_contexto_de(r2.body, llm_conf_get()->model[LLM_LOCAL]), llm_tam_salida_de(llm_conf_get()->model[LLM_LOCAL]));   /* SOMA_537_SEPPIA_1M: el contexto que anuncia */
        }
    }
    return (code == 200);
}

int llm_json_get(const char *json, const char *key, char *out, uint32_t out_max)
{
    if (!json || !key || !out || out_max == 0) return 0;
    char quoted_key[64];
    if (key[0] == '"') {
        return extract_json_field(json, key, out, out_max);
    }
    uint32_t klen = 0;
    quoted_key[klen++] = '"';
    while (key[klen - 1] && klen < sizeof(quoted_key) - 2) {
        quoted_key[klen] = key[klen - 1];
        klen++;
    }
    quoted_key[klen++] = '"';
    quoted_key[klen] = '\0';
    return extract_json_field(json, quoted_key, out, out_max);
}

/* SOMA_195: peticion por el cliente HTTP/HTTPS del navegador (nombres DNS, TLS 1.3 con certificado verificado, gzip). */
static int llm_fetch(const struct llm_http *h, const char *body, uint32_t blen, uint32_t timeout_ms, struct wn_resp *rs)
{
    struct wn_req rq; memset(&rq, 0, sizeof rq); memset(rs, 0, sizeof *rs);
    rq.url = h->url; rq.method = h->method; rq.body = body; rq.body_len = blen; rq.ctype = "application/json"; rq.accept = "application/json";
    rq.timeout_ms = timeout_ms; rq.max_body = llm_tam()->http; rq.no_redirect = 1;   /* SOMA_260_LLM_TAM: antes 256 KB */      /* sin redirecciones: la clave no viaja a otro sitio */
    rq.extra_headers = h->headers; rq.direct = 1;
    return wn_fetch_isolated(&rq, rs);         /* SOMA_325_LLM_AISLADO: HTTP y TLS en netsvc (ring 3), un proceso por peticion */
}
static void llm_fetch_error(int rc, const struct wn_resp *rs)
{
    static char m[160];
#ifdef __x86_64__
    const char *t = "";                         /* SOMA_325_LLM_AISLADO: el motivo de TLS ya viene en rs->err (netsvc); el del nucleo no es de esta peticion */
#else
    const char *t = wn_tls_last_error();
#endif
    if (rc != 0) { set_err("LLM: sin conexion con el servidor: ", rs->err[0] ? rs->err : (t[0] ? t : "error de red")); if (t[0] && rs->err[0]) { uint32_t n = 0; while (llm_last_error[n]) n++; if (n < sizeof llm_last_error - 4) { llm_last_error[n++] = ' '; llm_last_error[n++] = '('; while (*t && n < sizeof llm_last_error - 2) llm_last_error[n++] = *t++; llm_last_error[n++] = ')'; llm_last_error[n] = 0; } } return; }
    if (rs->body && llm_proto_error(rs->body, m, sizeof m)) { set_err(rs->status == 401 || rs->status == 403 ? "LLM: el proveedor rechaza la clave: " : "LLM: el proveedor responde: ", m); return; }
    char st[40] = "LLM: respuesta HTTP "; uint32_t n = 20; int v = rs->status; char d[8]; int k = 0;
    do { d[k++] = (char)('0' + v % 10); v /= 10; } while (v > 0 && k < 7);
    while (k) st[n++] = d[--k];
    st[n] = 0; set_err(st, "");
}

/* ---------------------------------------------------------------- SOMA_251_RUTAS: traza de cada llamada al modelo
 * /agent/traza.txt: hora de arranque, quien llama, milisegundos, caracteres de prompt y respuesta, y los tokens que diga el servidor
 * (entrada, salida, razonamiento oculto, velocidad). Ultimas 40 llamadas. Orden "traza". */
static char g_trace_tag[40] = "?";
void llm_trace_tag(const char *t) { uint32_t i = 0; while (t && t[i] && i + 1 < sizeof g_trace_tag) { g_trace_tag[i] = t[i]; i++; } g_trace_tag[i] = 0; }
#define TRACE_N 40
static char g_trace[TRACE_N][160]; static int g_trace_head, g_trace_n;
static long json_num(const char *j, const char *key)
{
    if (!j) return -1;
    uint32_t kl = my_strlen(key);
    for (const char *p = j; *p; p++) {
        if (*p != '"') continue;
        uint32_t k = 0; while (k < kl && p[1 + k] == key[k]) k++;
        if (k != kl || p[1 + kl] != '"') continue;
        const char *v = p + 2 + kl; while (*v == ' ' || *v == ':') v++;
        if (*v < '0' || *v > '9') continue;
        long n = 0; while (*v >= '0' && *v <= '9') n = n * 10 + (*v++ - '0');
        return n;
    }
    return -1;
}
static void tput(char *o, uint32_t cap, uint32_t *q, const char *s) { while (s && *s && *q + 1 < cap) o[(*q)++] = *s++; o[*q] = 0; }
static void tnum(char *o, uint32_t cap, uint32_t *q, long v) { char b[24]; int i = 23; b[i] = 0; if (v < 0) { tput(o, cap, q, "?"); return; } if (!v) b[--i] = '0'; while (v) { b[--i] = (char)('0' + v % 10); v /= 10; } tput(o, cap, q, b + i); }
static void trace_record(uint64_t t0, uint32_t prompt_chars, const char *json, uint32_t reply_chars, int ok)
{
    char *l = g_trace[g_trace_head]; uint32_t q = 0; l[0] = 0;
    uint64_t now = timer_get_uptime_ms();
    tnum(l, 160, &q, (long)(t0 / 1000)); tput(l, 160, &q, "s "); tput(l, 160, &q, g_trace_tag);
    tput(l, 160, &q, ": "); tnum(l, 160, &q, (long)(now - t0)); tput(l, 160, &q, " ms, prompt "); tnum(l, 160, &q, (long)prompt_chars);
    tput(l, 160, &q, " c, respuesta "); tnum(l, 160, &q, (long)reply_chars); tput(l, 160, &q, " c");
    long pi = json_num(json, "prompt_tokens"); if (pi < 0) pi = json_num(json, "input_tokens"); if (pi < 0) pi = json_num(json, "promptTokenCount");
    long co = json_num(json, "completion_tokens"); if (co < 0) co = json_num(json, "output_tokens"); if (co < 0) co = json_num(json, "candidatesTokenCount");
    long re = json_num(json, "reasoning_tokens"); if (re < 0) re = json_num(json, "thoughtsTokenCount");
    long cached = json_num(json, "cached_tokens"); if (cached < 0) cached = json_num(json, "cache_n");
    if (pi >= 0 || co >= 0) { tput(l, 160, &q, " | tokens "); tnum(l, 160, &q, pi); tput(l, 160, &q, "->"); tnum(l, 160, &q, co); }
    if (re > 0) { tput(l, 160, &q, " (razonamiento "); tnum(l, 160, &q, re); tput(l, 160, &q, ")"); }
    if (cached > 0) { tput(l, 160, &q, " (reutilizados "); tnum(l, 160, &q, cached); tput(l, 160, &q, ")"); }
    if (!ok) tput(l, 160, &q, " | FALLO");
    g_trace_head = (g_trace_head + 1) % TRACE_N; if (g_trace_n < TRACE_N) g_trace_n++;
    static char f[TRACE_N * 162]; uint32_t fq = 0; f[0] = 0;
    for (int i = 0; i < g_trace_n; i++) { int k = (g_trace_head - g_trace_n + i + TRACE_N) % TRACE_N; tput(f, sizeof f, &fq, g_trace[k]); tput(f, sizeof f, &fq, "\n"); }
    (void)vfs_write("/agent/traza.txt", f, fq);
    llm_trace_tag("?");
}
static uint32_t slen_(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }

static int llm_request(const char *prompt, int json_mode, char *reply_out, uint32_t reply_max, uint32_t timeout_ms)
{
    const struct llm_conf *c = llm_conf_get();
    static struct llm_http h;
    while (__atomic_test_and_set(&g_llm_busy, __ATOMIC_ACQUIRE)) thread_sleep(5);          /* una peticion al LLM cada vez (bufferes compartidos) */
    if (!ensure_llm_buffers_ex(1)) { __atomic_clear(&g_llm_busy, __ATOMIC_RELEASE); return 0; }   /* SOMA_260_LLM_TAM: con el turno tomado */
    int ok = 0;
    llm_last_error[0] = 0; llm_recortada = 0;
    uint64_t t_start = timer_get_uptime_ms();
    llm_proto_max_tokens = llm_tam()->salida;
    int blen = llm_proto_chat(c, prompt, json_mode, payload_buf, g_pay_cap, &h);
    if (blen < 0) { set_err("LLM: ", llm_proto_strerror(blen)); kprint(llm_last_error); kprint("\n"); goto out; }
    uint8_t ip[4]; uint16_t port;
    if (c->prov == LLM_SOMA) {                                                              /* SOMA_329_IA_LOCAL */
        int n = llm_soma(c, payload_buf, (uint32_t)blen, http_resp_buf, g_resp_cap, timeout_ms, 0, 0);
        if (n >= 0 && !llm_proto_reply(c, http_resp_buf, reply_out, reply_max)) set_err("LLM: la respuesta del motor local no trae texto", "");
        else if (n >= 0) ok = 1;
        if (!ok) { kprint(llm_last_error); kprint("\n"); }
        if (ok) llm_marca_recorte(reply_out, reply_max);
        trace_record(t_start, slen_(prompt), n >= 0 ? http_resp_buf : 0, ok ? slen_(reply_out) : 0, ok);
        goto out;
    }
    if (conf_legacy(ip, &port)) {                                                           /* el camino de siempre */
        struct http_response resp;
        int code = llm_http_local(ip, port, "/v1/chat/completions", payload_buf, http_resp_buf, g_resp_cap, &resp, timeout_ms, 0);   /* SOMA_327 */
        if (code != 200) {
            set_err("LLM: el servidor local no responde bien en ", c->base[LLM_LOCAL]);
            kprint("LLM: HTTP error status "); if (code >= 0) kprint_dec((uint32_t)code); else kprint("CONN_ERR"); kprint("\n");
        } else if (!resp.body) { set_err("LLM: respuesta vacia", ""); kprint("LLM: empty HTTP response body\n"); }
        else if (!llm_proto_reply(c, resp.body, reply_out, reply_max) && !extract_json_content(resp.body, reply_out, reply_max)) { set_err("LLM: no se pudo leer la respuesta del servidor", ""); kprint("LLM: could not extract content from JSON response\n"); }
        else ok = 1;
        if (ok) llm_marca_recorte(reply_out, reply_max);                                    /* SOMA_260_LLM_TAM */
        trace_record(t_start, slen_(prompt), code == 200 ? resp.body : 0, ok ? slen_(reply_out) : 0, ok);
        goto out;
    }
    {
        static struct wn_resp rs;
        int rc = llm_fetch(&h, payload_buf, (uint32_t)blen, timeout_ms, &rs);
        if (rc != 0 || rs.status != 200 || !rs.body) { llm_fetch_error(rc, &rs); kprint(llm_last_error); kprint("\n"); }
        else if (!llm_proto_reply(c, rs.body, reply_out, reply_max)) { set_err("LLM: la respuesta no trae texto (", llm_prov_label(c->prov)); kprint(llm_last_error); kprint(")\n"); }
        else ok = 1;
        if (ok) llm_marca_recorte(reply_out, reply_max);                                    /* SOMA_260_LLM_TAM */
        trace_record(t_start, slen_(prompt), rc == 0 ? rs.body : 0, ok ? slen_(reply_out) : 0, ok);
        wn_free_isolated(&rs);
    }
out:
    __atomic_clear(&g_llm_busy, __ATOMIC_RELEASE);
    return ok;
}

/* ---------------------------------------------------------------- SOMA_248_DOC: chat con sistema propio e imagenes */
static char g_novis_model[LLM_MODEL_MAX]; static int g_novis_prov = -1;
int llm_vision_unsupported(void)
{
    const struct llm_conf *c = llm_conf_get();
    if (g_novis_prov != c->prov) return 0;
    for (int i = 0; i < LLM_MODEL_MAX; i++) { if (g_novis_model[i] != c->model[c->prov][i]) return 0; if (!g_novis_model[i]) break; }
    return 1;
}
int llm_chat_ex(const char *system, const char *prompt, const struct llm_img *img, int nimg, int max_tokens,
                char *reply_out, uint32_t reply_max, uint32_t timeout_ms)
{
    struct llm_msg m = { LLM_ROL_USER, prompt ? prompt : "" };
    return llm_chat_hist(system, &m, 1, img, nimg, max_tokens, reply_out, reply_max, timeout_ms, 0);
}
/* SOMA_285_CHAT: conversacion de varios turnos (la aplicacion de chat). cancel != NULL: se puede cortar la espera (*cancel = 1). */
/* ---------------------------------------------------------------- SOMA_364_CHAT_VIVO: la respuesta mientras llega */
static struct { uint32_t tid; struct llm_vivo *v; } g_vreg[4];
void llm_vivo_pon(struct llm_vivo *v)
{
    struct tcb *t = thread_current(); if (!t) return;
    int libre = -1;
    for (int i = 0; i < 4; i++) {
        if (g_vreg[i].v && g_vreg[i].tid == t->tid) { g_vreg[i].v = v; return; }
        if (!g_vreg[i].v && libre < 0) libre = i;
    }
    if (v && libre >= 0) { g_vreg[libre].tid = t->tid; g_vreg[libre].v = v; }
}
static struct llm_vivo *vivo_hilo(void)
{
    struct tcb *t = thread_current(); if (!t) return 0;
    for (int i = 0; i < 4; i++) if (g_vreg[i].v && g_vreg[i].tid == t->tid) return g_vreg[i].v;
    return 0;
}
static void vivo_copia(char *d, uint32_t cap, volatile uint32_t *dn, const char *s, uint32_t n)
{
    if (!d || !cap) return;
    if (n > cap - 1) n = cap - 1;
    for (uint32_t i = 0; i < n; i++) d[i] = s[i];
    d[n] = 0; *dn = n;
}
/* el nucleo es cooperativo: mientras se copia, la ventana (otro hilo del nucleo 0) no puede leer a medias */
static void vivo_publica(struct llm_vivo *v, const struct lv_res *r)
{
    vivo_copia(v->txt, v->cap, &v->n, r->txt ? r->txt : "", r->tn);
    vivo_copia(v->pen, v->pcap, &v->pn, r->pen ? r->pen : "", r->pn);
    v->vivo = 1; v->ver++;
}
static int vivo_res(struct lv_res *r, uint32_t tcap, uint32_t pcap)
{
    r->txt = (char *)kmalloc(tcap); r->pen = (char *)kmalloc(pcap); r->lin = (char *)kmalloc(65536);
    r->tcap = tcap; r->pcap = pcap; r->lcap = 65536; r->tn = r->pn = 0; r->err[0] = 0;
    if (r->txt && r->pen && r->lin) { r->txt[0] = r->pen[0] = 0; return 1; }
    return 0;
}
static void vivo_res_libera(struct lv_res *r) { if (r->txt) kfree(r->txt); if (r->pen) kfree(r->pen); if (r->lin) kfree(r->lin); r->txt = r->pen = r->lin = 0; }
/* al acabar: el <think> de la respuesta va al razonamiento (motor local, servidores sin streaming) */
static void vivo_final(struct llm_vivo *v, char *reply, uint32_t reply_max, int ok)
{
    v->vivo = 0;
    if (ok == 1 && reply) {
        struct lv_res r;
        if (vivo_res(&r, reply_max, v->pcap ? v->pcap : 4096)) {
            lv_think(reply, slen_(reply), &r);
            if (r.pn) { vivo_copia(reply, reply_max, &r.tn, r.txt, r.tn); vivo_copia(v->pen, v->pcap, &v->pn, r.pen, r.pn); }
        }
        vivo_res_libera(&r);
        vivo_copia(v->txt, v->cap, &v->n, reply, slen_(reply));
    }
    v->ver++;
}
static void vivo_soma_cb(const char *t, uint32_t n, void *a)            /* motor local: el texto acumulado */
{
    struct vivo_ctx *x = (struct vivo_ctx *)a;
    x->r->tn = x->r->pn = 0; x->r->txt[0] = x->r->pen[0] = 0;
    lv_think(t, n, x->r);
    vivo_publica(x->v, x->r);
}
static void vivo_http_cb(const char *raw, uint32_t n, void *a)          /* servidor: lo recibido en bruto (cabeceras incluidas) */
{
    struct vivo_ctx *x = (struct vivo_ctx *)a;
    uint64_t t = timer_get_uptime_ms();
    if (t - x->t < 80) return;
    x->t = t;
    if (lv_sse(x->fmt, raw, n, 1, 0, x->r) == 1) vivo_publica(x->v, x->r);
}
/* Peticion en streaming a un servidor (compatible con OpenAI, Claude o Gemini). 1 bien, 0 fallo (motivo en llm_last_error), -2 sin
 * vision, -9 = no se puede pedir asi (se hace como siempre). */
static int chat_hist_vivo(const struct llm_conf *c, const struct llm_http *h, char *body, uint32_t blen, uint32_t bcap, struct llm_vivo *v,
                          char *reply_out, uint32_t reply_max, uint32_t timeout_ms, const volatile int *cancel, int nimg, uint32_t pchars)
{
    int fmt = c->prov == LLM_CLAUDE ? LV_CLAUDE : c->prov == LLM_GEMINI ? LV_GEMINI : LV_OPENAI;
    static char url[480]; uint32_t q = 0; url[0] = 0;
    uint8_t lip[4]; uint16_t lport; int legacy = conf_legacy(lip, &lport);
    if (legacy) {
        tput(url, sizeof url, &q, "http://");
        for (int i = 0; i < 4; i++) { tnum(url, sizeof url, &q, lip[i]); if (i < 3) tput(url, sizeof url, &q, "."); }
        tput(url, sizeof url, &q, ":"); tnum(url, sizeof url, &q, lport); tput(url, sizeof url, &q, "/v1/chat/completions");
    } else if (fmt == LV_GEMINI) {
        const char *u = h->url, *g = strstr_simple(u, ":generateContent");
        if (!g) return -9;
        for (const char *s = u; s < g && q + 1 < sizeof url; s++) url[q++] = *s;
        url[q] = 0;
        tput(url, sizeof url, &q, ":streamGenerateContent");
        const char *rest = g + 16;
        tput(url, sizeof url, &q, rest);
        tput(url, sizeof url, &q, rest[0] == '?' ? "&alt=sse" : "?alt=sse");
    } else tput(url, sizeof url, &q, h->url);
    if (q + 2 >= sizeof url) return -9;
    if (fmt != LV_GEMINI && lv_pide_stream(body, &blen, bcap) != 0) return -9;
    struct lv_res r;
    if (!vivo_res(&r, reply_max, v->pcap ? v->pcap : 4096)) { vivo_res_libera(&r); return -9; }
    struct vivo_ctx x = { v, &r, fmt, 0 };
    static struct wn_resp rs;
    struct wn_req rq; memset(&rq, 0, sizeof rq); memset(&rs, 0, sizeof rs);
    rq.url = url; rq.method = legacy ? "POST" : h->method; rq.body = body; rq.body_len = blen; rq.ctype = "application/json"; rq.accept = "text/event-stream";
    rq.timeout_ms = timeout_ms; rq.max_body = tam_max(1u << 20, llm_tam()->http); rq.no_redirect = 1; rq.extra_headers = legacy ? 0 : h->headers;
    rq.direct = 1; rq.cancel = cancel; rq.stream = 1;
    uint64_t t_start = timer_get_uptime_ms();
    int ok = 0;
    v->vivo = 1; v->n = v->pn = 0; v->ver++;
    int rc = wn_fetch_isolated_vivo(&rq, &rs, vivo_http_cb, &x);
    if (cancel && *cancel) set_err("LLM: cancelado", "");
    else if (rc != 0 || rs.status != 200 || !rs.body) {
        static char m[200]; m[0] = 0;
        if (rc == 0 && rs.body) (void)llm_proto_error(rs.body, m, sizeof m);
        if (rc == 0 && nimg > 0 && llm_proto_no_vision(rs.status, m[0] ? m : rs.body)) {
            g_novis_prov = c->prov; for (int i = 0; i < LLM_MODEL_MAX; i++) { g_novis_model[i] = c->model[c->prov][i]; if (!g_novis_model[i]) break; }
            set_err("LLM: el modelo no admite imagenes: ", m); ok = -2;
        } else if (rc == 0 && m[0]) set_err("LLM: el servidor responde: ", m);
        else llm_fetch_error(rc, &rs);
        kprint(llm_last_error); kprint("\n");
    } else {
        int k = lv_sse(fmt, rs.body, rs.len, 0, 1, &r);
        if (k == 0) {                                                  /* el servidor contesto sin streaming: JSON normal */
            if (llm_proto_reply(c, rs.body, reply_out, reply_max) || (legacy && extract_json_content(rs.body, reply_out, reply_max))) ok = 1;
            else set_err("LLM: la respuesta no trae texto (", llm_prov_label(c->prov));
        } else if (r.tn) { uint32_t dn = 0; vivo_copia(reply_out, reply_max, &dn, r.txt, r.tn); vivo_publica(v, &r); ok = 1; }
        else if (r.err[0]) set_err("LLM: el servidor responde: ", r.err);
        else if (r.pn) { vivo_publica(v, &r); set_err("LLM: el modelo solo ha razonado (sin respuesta); prueba a darle mas salida", ""); }
        else set_err("LLM: respuesta vacia", "");
        if (!ok) { kprint(llm_last_error); kprint("\n"); }
    }
    if (ok == 1) llm_marca_recorte(reply_out, reply_max);
    trace_record(t_start, pchars, rc == 0 ? rs.body : 0, ok == 1 ? slen_(reply_out) : 0, ok == 1);
    wn_free_isolated(&rs);
    vivo_res_libera(&r);
    return ok;
}

int llm_chat_hist(const char *system, const struct llm_msg *msgs, int nmsg, const struct llm_img *img, int nimg, int max_tokens,
                  char *reply_out, uint32_t reply_max, uint32_t timeout_ms, const volatile int *cancel)
{
    const struct llm_conf *c = llm_conf_get();
    if (nimg > 0 && llm_vision_unsupported()) { set_err("LLM: el modelo no admite imagenes", ""); return -2; }
    uint32_t cap = llm_proto_chat_hist_size(system, msgs, nmsg, img, nimg);
    struct llm_vivo *viv = vivo_hilo();                                  /* SOMA_364_CHAT_VIVO */
    char *body = (char *)kmalloc(cap + 64);
    if (!body) { set_err("LLM: sin memoria para la peticion", ""); return 0; }
    static struct llm_http h;
    while (__atomic_test_and_set(&g_llm_busy, __ATOMIC_ACQUIRE)) thread_sleep(5);
    int ok = 0;
    llm_last_error[0] = 0;
    llm_recortada = 0;
    { const struct llm_tam *t = llm_tam();                    /* SOMA_260_LLM_TAM: la salida elegida en llm-limites manda si es mayor */
      if (max_tokens <= 0) max_tokens = (int)t->salida; else if (t->salida_fijada && (uint32_t)max_tokens < t->salida) max_tokens = (int)t->salida; }
    int blen = llm_proto_chat_hist(c, system, msgs, nmsg, img, nimg, max_tokens, body, cap, &h);
    if (blen < 0) { set_err("LLM: ", llm_proto_strerror(blen)); goto out; }
    if (viv && c->prov != LLM_SOMA) {                                    /* SOMA_364_CHAT_VIVO: los servidores, en streaming */
        uint32_t pchars = slen_(system); for (int k = 0; k < nmsg; k++) pchars += slen_(msgs[k].text);
        if (ensure_llm_buffers_ex(1)) {
            int r = chat_hist_vivo(c, &h, body, (uint32_t)blen, cap + 64, viv, reply_out, reply_max, timeout_ms, cancel, nimg, pchars);
            if (r != -9) { ok = r; goto out; }
        }
    }
    {   /* SOMA_286_YOUTUBE: el servidor local (http://IP:puerto sin clave) va por el mismo camino que el agente (llm_request), el que
         * funciona en la red de casa. Antes iba por el cliente del navegador y YouTube y el chat decian "sin conexion con el servidor". */
        uint8_t lip[4]; uint16_t lport;
        if (c->prov == LLM_SOMA) {                                                          /* SOMA_329_IA_LOCAL */
            uint64_t t_start = timer_get_uptime_ms();
            uint32_t pchars = slen_(system); for (int k = 0; k < nmsg; k++) pchars += slen_(msgs[k].text);
            if (!ensure_llm_buffers_ex(1)) { set_err("LLM: sin memoria para la respuesta", ""); goto out; }
            int n = llm_soma(c, body, (uint32_t)blen, http_resp_buf, g_resp_cap, timeout_ms, cancel, viv);
            if (cancel && *cancel) { set_err("LLM: cancelado", ""); ok = 0; }
            else if (n == -2) {
                g_novis_prov = c->prov; for (int i = 0; i < LLM_MODEL_MAX; i++) { g_novis_model[i] = c->model[c->prov][i]; if (!g_novis_model[i]) break; }
                ok = -2;
            } else if (n >= 0 && llm_proto_reply(c, http_resp_buf, reply_out, reply_max)) ok = 1;
            else if (n >= 0) set_err("LLM: la respuesta del motor local no trae texto", "");
            if (ok == 1) llm_marca_recorte(reply_out, reply_max);
            trace_record(t_start, pchars, n >= 0 ? http_resp_buf : 0, ok == 1 ? slen_(reply_out) : 0, ok == 1);
            goto out;
        }
        if (conf_legacy(lip, &lport)) {
            uint64_t t_start = timer_get_uptime_ms();
            uint32_t pchars = slen_(system); for (int k = 0; k < nmsg; k++) pchars += slen_(msgs[k].text);
            if (!ensure_llm_buffers_ex(1)) { set_err("LLM: sin memoria para la respuesta", ""); goto out; }
            struct http_response resp; memset(&resp, 0, sizeof resp);
            int code = llm_http_local(lip, lport, "/v1/chat/completions", body, http_resp_buf, g_resp_cap, &resp, timeout_ms, cancel);   /* SOMA_327 */
            if (cancel && *cancel) { set_err("LLM: cancelado", ""); ok = 0; }
            else if (code != 200) {
                static char m[200]; m[0] = 0;
                if (resp.body && code > 0) (void)llm_proto_error(resp.body, m, sizeof m);
                if (code > 0 && nimg > 0 && llm_proto_no_vision(code, m[0] ? m : resp.body)) {
                    g_novis_prov = c->prov; for (int i = 0; i < LLM_MODEL_MAX; i++) { g_novis_model[i] = c->model[c->prov][i]; if (!g_novis_model[i]) break; }
                    set_err("LLM: el modelo no admite imagenes: ", m); ok = -2;
                } else if (code > 0 && m[0]) set_err("LLM: el servidor responde: ", m);
                else if (code > 0) set_err("LLM: el servidor local no responde bien en ", c->base[LLM_LOCAL]);
                else set_err("LLM: no hay respuesta del servidor local en ", c->base[LLM_LOCAL]);
                kprint(llm_last_error); kprint("\n");
            }
            else if (!resp.body) set_err("LLM: respuesta vacia", "");
            else if (!llm_proto_reply(c, resp.body, reply_out, reply_max) && !extract_json_content(resp.body, reply_out, reply_max)) set_err("LLM: no se pudo leer la respuesta del servidor", "");
            else ok = 1;
            if (ok == 1) llm_marca_recorte(reply_out, reply_max);
            trace_record(t_start, pchars, code == 200 ? resp.body : 0, ok == 1 ? slen_(reply_out) : 0, ok == 1);
            goto out;
        }
    }
    {
        static struct wn_resp rs;
        struct wn_req rq; memset(&rq, 0, sizeof rq); memset(&rs, 0, sizeof rs);
        rq.url = h.url; rq.method = h.method; rq.body = body; rq.body_len = (uint32_t)blen; rq.ctype = "application/json"; rq.accept = "application/json";
        rq.timeout_ms = timeout_ms; rq.max_body = tam_max(1u << 20, llm_tam()->http); rq.no_redirect = 1; rq.extra_headers = h.headers; rq.direct = 1; rq.cancel = cancel;
        uint64_t t_start = timer_get_uptime_ms();
        uint32_t pchars = slen_(system); for (int k = 0; k < nmsg; k++) pchars += slen_(msgs[k].text);
        int rc = wn_fetch_isolated(&rq, &rs);   /* SOMA_325_LLM_AISLADO */
        if (rc != 0 || rs.status != 200 || !rs.body) {
            static char m[200]; m[0] = 0;
            if (rc == 0 && rs.body) (void)llm_proto_error(rs.body, m, sizeof m);
            if (rc == 0 && nimg > 0 && llm_proto_no_vision(rs.status, m[0] ? m : rs.body)) {
                g_novis_prov = c->prov; for (int i = 0; i < LLM_MODEL_MAX; i++) { g_novis_model[i] = c->model[c->prov][i]; if (!g_novis_model[i]) break; }
                set_err("LLM: el modelo no admite imagenes: ", m); ok = -2;
            } else llm_fetch_error(rc, &rs);
            kprint(llm_last_error); kprint("\n");
        } else if (!llm_proto_reply(c, rs.body, reply_out, reply_max)) { set_err("LLM: la respuesta no trae texto (", llm_prov_label(c->prov)); kprint(llm_last_error); kprint(")\n"); }
        else ok = 1;
        if (ok == 1) llm_marca_recorte(reply_out, reply_max);                               /* SOMA_260_LLM_TAM */
        trace_record(t_start, pchars, rc == 0 ? rs.body : 0, ok == 1 ? slen_(reply_out) : 0, ok == 1);
        wn_free_isolated(&rs);
    }
out:
    if (viv) vivo_final(viv, reply_out, reply_max, ok);                  /* SOMA_364_CHAT_VIVO */
    __atomic_clear(&g_llm_busy, __ATOMIC_RELEASE);
    kfree(body);
    return ok;
}

/* ---------------------------------------------------------------- SOMA_196: lanzador del servidor local (tools/soma_lanzador.py) */
static int launcher_call(int what, const char *model, struct wn_resp *rs)
{
    static struct llm_http h; static char body[256];
    int n = llm_proto_launcher(llm_conf_get(), what, model, body, sizeof body, &h);
    if (n < 0) { set_err("Lanzador: ", llm_proto_strerror(n)); return -1; }
    llm_last_error[0] = 0;
    int rc = llm_fetch(&h, n ? body : 0, (uint32_t)n, 20000, rs);
    if (rc != 0) { char b[LLM_BASE_MAX]; llm_launcher_base(llm_conf_get(), b, sizeof b); set_err("Lanzador: no responde en ", b); return -2; }
    if (rs->status != 200 || !rs->body) {
        static char m[160];
        if (rs->body && llm_proto_error(rs->body, m, sizeof m)) set_err("Lanzador: ", m); else set_err("Lanzador: respuesta no valida", "");
        return -1;
    }
    return 0;
}
/* Modelos que el lanzador puede arrancar, uno por linea. Devuelve cuantos o -1. */
int llm_launcher_models(char *out, uint32_t max)
{
    static struct wn_resp rs; static const struct llm_conf oa = { .prov = LLM_LOCAL };
    if (max) out[0] = 0;
    while (__atomic_test_and_set(&g_llm_busy, __ATOMIC_ACQUIRE)) thread_sleep(5);
    int n = launcher_call(LLM_L_MODELS, 0, &rs);
    if (n == 0) n = llm_proto_model_list(&oa, rs.body, out, max); else n = -1;
    wn_free_isolated(&rs);
    __atomic_clear(&g_llm_busy, __ATOMIC_RELEASE);
    return n;
}
/* Estado del servidor segun el lanzador: 1 listo, 2 cargando, 0 parado, -1 error, -2 el lanzador no responde (motivo en llm_last_error). */
int llm_launcher_status(char *model, uint32_t mmax)
{
    static struct wn_resp rs; char st[24]; static char det[180]; char mo[LLM_MODEL_MAX];
    if (model && mmax) model[0] = 0;
    while (__atomic_test_and_set(&g_llm_busy, __ATOMIC_ACQUIRE)) thread_sleep(5);
    int r = launcher_call(LLM_L_STATUS, 0, &rs);
    if (r == 0) {
        if (!llm_proto_launcher_status(rs.body, st, sizeof st, mo, sizeof mo, det, sizeof det)) { set_err("Lanzador: respuesta no valida", ""); r = -1; }
        else {
            if (model) { uint32_t i = 0; for (; mo[i] && i + 1 < mmax; i++) model[i] = mo[i]; if (mmax) model[i] = 0; }
            r = st[0] == 'l' ? 1 : st[0] == 'c' ? 2 : st[0] == 'p' ? 0 : -1;
            if (r < 0) set_err("Lanzador: ", det[0] ? det : "el servidor no arranco");
        }
    }
    wn_free_isolated(&rs);
    __atomic_clear(&g_llm_busy, __ATOMIC_RELEASE);
    return r;
}
static int launcher_post(int what, const char *model)
{
    static struct wn_resp rs;
    while (__atomic_test_and_set(&g_llm_busy, __ATOMIC_ACQUIRE)) thread_sleep(5);
    int r = launcher_call(what, model, &rs);
    wn_free_isolated(&rs);
    __atomic_clear(&g_llm_busy, __ATOMIC_RELEASE);
    return r;
}
int llm_launcher_stop(void) { return launcher_post(LLM_L_STOP, 0) == 0 ? 0 : -1; }

/* SOMA_278_EMBEDDINGS: el servidor de embeddings (memoria de SOMA). Es independiente del del LLM: arrancarlo o pararlo no lo toca. */
int llm_launcher_emb_status(void)
{
    static struct wn_resp rs; char st[24]; static char det[180]; char mo[LLM_MODEL_MAX];
    while (__atomic_test_and_set(&g_llm_busy, __ATOMIC_ACQUIRE)) thread_sleep(5);
    int r = launcher_call(LLM_L_EMB_STATUS, 0, &rs);
    if (r == 0) {
        if (!llm_proto_launcher_status(rs.body, st, sizeof st, mo, sizeof mo, det, sizeof det)) { set_err("Lanzador: respuesta no valida", ""); r = -1; }
        else {
            r = st[0] == 'l' ? 1 : st[0] == 'c' ? 2 : st[0] == 'p' ? 0 : -1;
            if (r < 0) set_err("Lanzador: ", det[0] ? det : "el servidor de embeddings no arranco");
        }
    }
    wn_free_isolated(&rs);
    __atomic_clear(&g_llm_busy, __ATOMIC_RELEASE);
    return r;
}
int llm_launcher_emb_stop(void) { return launcher_post(LLM_L_EMB_STOP, 0) == 0 ? 0 : -1; }
int llm_launcher_emb_start(uint32_t max_wait_ms, void (*progress)(uint32_t secs))
{
    if (launcher_post(LLM_L_EMB_START, 0) != 0) return 0;
    uint64_t t0 = timer_get_uptime_ms();
    int fails = 0;
    for (;;) {
        thread_sleep(1000);
        uint32_t el = (uint32_t)(timer_get_uptime_ms() - t0);
        if (progress) progress(el / 1000);
        int st = llm_launcher_emb_status();
        if (st == 1) return 1;
        if (st == 0) { set_err("Lanzador: el servidor de embeddings se ha parado sin llegar a arrancar", ""); return 0; }
        if (st == -1 || (st == -2 && ++fails > 5)) return 0;
        if (st == 2) fails = 0;
        if (el > max_wait_ms) { set_err("Lanzador: el servidor de embeddings no termino de cargar a tiempo", ""); return 0; }
    }
}
/* Arranca llama-server con ese modelo y espera a que este listo (cargar un modelo grande tarda). progress(segundos) se llama cada
 * par de segundos. Si arranca, deja el modelo y el proveedor local elegidos y guardados. 1 = listo. */
int llm_launcher_start(const char *model, uint32_t max_wait_ms, void (*progress)(uint32_t secs))
{
    if (launcher_post(LLM_L_START, model) != 0) return 0;
    if (model && model[0] == 's' && model[1] == 't' && model[2] == 'r' && model[3] == 'a' && model[4] == 't' && model[5] == 'a' && model[6] == '-' && max_wait_ms < 600000u)
        max_wait_ms = 600000u;                           /* SOMA_355_STRATA: un perfil de Strata con vision tarda mas en cargar */
    uint64_t t0 = timer_get_uptime_ms();
    int fails = 0;
    for (;;) {
        thread_sleep(2000);
        uint32_t el = (uint32_t)(timer_get_uptime_ms() - t0);
        if (progress) progress(el / 1000);
        int st = llm_launcher_status(0, 0);
        if (st == 1) break;
        if (st == 0) { set_err("Lanzador: el servidor se ha parado sin llegar a arrancar", ""); return 0; }
        if (st == -1 || (st == -2 && ++fails > 5)) return 0;                    /* llama-server fallo; o el lanzador dejo de responder */
        if (st == 2) fails = 0;
        if (el > max_wait_ms) { set_err("Lanzador: el modelo no termino de cargar a tiempo", ""); return 0; }
    }
    static struct llm_conf c; c = *llm_conf_get();
    c.prov = LLM_LOCAL;
    {   /* SOMA_355_STRATA: el nombre con el que el servidor sirve el modelo (/v1/models, segun el lanzador). llama-server usa el alias y
         * acepta cualquiera; Strata tiene el suyo y puede no aceptar otro. */
        char served[LLM_MODEL_MAX]; served[0] = 0;
        if (llm_launcher_status(served, sizeof served) == 1 && served[0]) model = served;
        if (llm_conf_set(&c, LLM_LOCAL, "modelo", model) == 0) (void)llm_conf_save(&c);
        llm_tam_auto(llm_tam_contexto_de(0, model), llm_tam_salida_de(model));                            /* SOMA_537_SEPPIA_1M: Seppia, 1M de contexto */
    }
    return 1;
}

/* Lista de modelos del proveedor activo, uno por linea. Devuelve cuantos (o -1; el motivo queda en llm_last_error). */
int llm_list_models(char *out, uint32_t max)
{
    const struct llm_conf *c = llm_conf_get();
    static struct llm_http h; static struct wn_resp rs;
    if (max) out[0] = 0;
    if (c->prov == LLM_SOMA) {                           /* SOMA_329_IA_LOCAL: los .gguf de /modelos, por su nombre sin la ruta */
#if defined(__x86_64__)
        static char t[4096]; int n = ia_modelos(t, sizeof t), k = 0; uint32_t o = 0;
        for (const char *l = t; *l && k < n;) {
            const char *e = l; while (*e && *e != '\n') e++;
            const char *nb = l; for (const char *q = l; q < e; q++) if (*q == '/') nb = q + 1;
            const char *fin = nb; while (fin < e && !(fin[0] == '.' && fin[1] == 'g' && fin[2] == 'g' && fin[3] == 'u' && fin[4] == 'f')) fin++;
            for (const char *q = nb; q < fin && o + 2 < max; q++) out[o++] = *q;
            if (o + 1 < max) out[o++] = '\n';
            k++; l = *e ? e + 1 : e;
        }
        if (max) out[o < max ? o : max - 1] = 0;
        if (!n) set_err("LLM: no hay modelos .gguf en /modelos (copialos en la carpeta MODELOS del pendrive; ia instalar <nombre>)", "");
        return n;
#else
        set_err("LLM: el motor local solo esta en x86_64", ""); return -1;
#endif
    }
    int r = llm_proto_models(c, &h);
    if (r != LLM_P_OK) { set_err("LLM: ", llm_proto_strerror(r)); return -1; }
    while (__atomic_test_and_set(&g_llm_busy, __ATOMIC_ACQUIRE)) thread_sleep(5);
    llm_last_error[0] = 0;
    int n = -1;
    int rc = llm_fetch(&h, 0, 0, 15000, &rs);
    if (rc != 0 || rs.status != 200 || !rs.body) llm_fetch_error(rc, &rs);
    else n = llm_proto_model_list(c, rs.body, out, max);
    wn_free_isolated(&rs);
    __atomic_clear(&g_llm_busy, __ATOMIC_RELEASE);
    return n;
}

/* ---------------------------------------------------------------- SOMA_410_IA_EQUIPO */
static int prueba_get(const char *base, const char *ruta, const char *clave)   /* codigo HTTP, 0 = no responde */
{
    static struct llm_http h; static struct wn_resp rs;
    uint32_t k = 0;
    for (const char *p = base; *p && k + 1 < sizeof h.url; p++) h.url[k++] = *p;
    for (const char *p = ruta; *p && k + 1 < sizeof h.url; p++) h.url[k++] = *p;
    h.url[k] = 0; h.method = "GET"; h.headers[0] = 0;
    if (clave && clave[0]) {
        uint32_t q = 0; const char *pre = "Authorization: Bearer ";
        while (*pre && q + 3 < sizeof h.headers) h.headers[q++] = *pre++;
        while (*clave && q + 3 < sizeof h.headers) h.headers[q++] = *clave++;
        h.headers[q++] = '\r'; h.headers[q++] = '\n'; h.headers[q] = 0;
    }
    int rc = llm_fetch(&h, 0, 0, 5000, &rs);
    int st = rc == 0 ? rs.status : 0;
    wn_free_isolated(&rs);
    for (uint32_t i = 0; i < sizeof h.headers; i++) h.headers[i] = 0;          /* la clave no se queda en memoria */
    return st;
}
int llm_diagnostico(char *out, uint32_t max)
{
    static struct llm_conf c; c = *llm_conf_get();
    static char lb[LLM_BASE_MAX];
    llm_launcher_base(&c, lb, sizeof lb);
    struct llm_diag d;
    d.ip = (net_ip[0] | net_ip[1] | net_ip[2] | net_ip[3]) != 0;
    d.base = c.base[LLM_LOCAL]; d.lbase = lb; d.con_clave = c.launcher_key[0] != 0; d.llama = 0; d.lanz = 0;
    if (d.ip) {
        while (__atomic_test_and_set(&g_llm_busy, __ATOMIC_ACQUIRE)) thread_sleep(5);
        d.llama = prueba_get(c.base[LLM_LOCAL], "/health", 0);
        if (d.llama == 404 && prueba_get(c.base[LLM_LOCAL], "/v1/models", 0) == 200) d.llama = 200;   /* Strata no tiene /health */
        if (d.llama != 200) d.lanz = prueba_get(lb, "/v1/estado", c.launcher_key);
        __atomic_clear(&g_llm_busy, __ATOMIC_RELEASE);
    }
    for (uint32_t i = 0; i < sizeof c.launcher_key; i++) c.launcher_key[i] = 0;
    return llm_diag_texto(&d, out, max);
}
#if defined(__x86_64__)
#include "usbdisk.h"
#include "llavero.h"
int llm_semilla_usb(void)
{
    static char t[4100]; static struct llm_conf c;
    uint32_t tam = 0; const char *why = "";
    int n = usbdisk_bootfile_read("IA.TXT", 0, t, 4096, &tam, &why);
    if (n <= 0) return 0;                                                       /* sin pendrive o sin IA.TXT */
    t[n] = 0;
    int hay = 0;
    for (int i = 0; i < n; i++) if (t[i] == '=') { hay = 1; break; }
    if (!hay) return 0;                                                         /* ya importado (en blanco) */
    if (llavero_existe() && !llavero_abierto()) return 0;                       /* con contrasena: tras desbloquear (gui_bloqueo.c) */
    c = *llm_conf_get();
    int r = llm_semilla_aplica(&c, t, (uint32_t)n);
    for (uint32_t i = 0; i < sizeof t; i++) t[i] = 0;
    if (r == -1) return 0;
    static const char vacio[] = "# IA.TXT: SOMA ya ha importado la configuracion de la IA que ejecutar.py dejo aqui (servidor y clave del\r\n"
                                "# lanzador) y la ha borrado del pendrive. Se vuelve a escribir cada vez que se graba el pendrive.\r\n";
    if (r < 0) {
        set_err("IA.TXT del pendrive: tiene un valor que no vale; no se ha importado", "");
        kprint("IA: "); kprint(llm_last_error); kprint("\n");
        (void)usbdisk_bootfile_write("IA.TXT", vacio, sizeof vacio - 1, &why);
        return -1;
    }
    if (llm_conf_save(&c) != 0) { set_err("IA: no se pudo guardar /etc/llm.conf con lo de IA.TXT", ""); kprint(llm_last_error); kprint("\n"); return -1; }
    for (uint32_t i = 0; i < sizeof c.launcher_key; i++) c.launcher_key[i] = 0;
    int b = usbdisk_bootfile_write("IA.TXT", vacio, sizeof vacio - 1, &why);
    kprint("IA: configuracion importada del pendrive (IA.TXT):");
    if (r & LLM_S_SERVIDOR) { kprint(" servidor "); kprint(llm_conf_get()->base[LLM_LOCAL]); }
    if (r & LLM_S_CLAVE) kprint(", clave del lanzador");
    if (r & LLM_S_MODELO) { kprint(", modelo "); kprint(llm_conf_get()->model[LLM_LOCAL]); }
    if (r & LLM_S_PROVEEDOR) kprint(", proveedor local");
    kprint(b == 0 ? ". IA.TXT queda en blanco.\n" : ". AVISO: no se pudo dejar IA.TXT en blanco: ");
    if (b != 0) { kprint(why); kprint("\n"); }
    return 1;
}
#else
int llm_semilla_usb(void) { return 0; }                                         /* la Raspberry no arranca del pendrive de SOMA */
#endif

void net_run_llm_test(void)
{
    kprint("\n============================================================\n");
    kprint("SOMA - HTTP & LLM INTEGRATION TEST\n");
    { const struct llm_conf *c = llm_conf_get();
      kprint("Target server: "); kprint(c->base[c->prov]); kprint(" ("); kprint(llm_prov_label(c->prov)); kprint(", model: "); kprint(c->model[c->prov][0] ? c->model[c->prov] : "sin elegir"); kprint(")\n"); }
    kprint("============================================================\n");

    if (!net_init()) {
        kprint("NET: init FAILED\n");
        return;
    }

    kprint("\n[STEP 1] Testing HTTP GET /health...\n");
    if (!llm_health()) {
        kprint("LLM: health check FAILED\n");
        return;
    }
    kprint("LLM: health check OK (HTTP 200 OK)\n");

    kprint("\n[STEP 2] Testing LLM Chat Completion (POST /v1/chat/completions)...\n");
    static const char test_prompt[] = "Responde unicamente: SOMA TEST OK";
    kprint("Prompt: \"");
    kprint(test_prompt);
    kprint("\"\n");
    kprint("Waiting for the model to generate response...\n");

    memset(llm_last_reply, 0, sizeof(llm_last_reply));

    if (llm_chat(test_prompt, llm_last_reply, sizeof(llm_last_reply), 30000)) {
        kprint("============================================================\n");
        kprint("LLM RESPONSE EXTRACTED:\n");
        kprint(">> ");
        kprint(llm_last_reply);
        kprint("\n============================================================\n");

        llm_test_passed = 1;
        kprint("\nNET: HTTP & LLM layer OK!\n\n");
    } else {
        kprint("\nNET: LLM layer FAILED\n\n");
    }
}

int llm_diagnose(const char *user_question, char *reply_out, uint32_t reply_max, uint32_t timeout_ms)
{
    static char prompt_combined[4096];
    uint32_t pos = 0;

    char telemetry[1024];
    sysinfo_format_telemetry(telemetry, sizeof(telemetry));

    for (const char *p = telemetry; *p && pos < sizeof(prompt_combined) - 1; ++p) {
        prompt_combined[pos++] = *p;
    }

    const char *intro = "\nInstruccion: ";
    for (const char *p = intro; *p && pos < sizeof(prompt_combined) - 1; ++p) {
        prompt_combined[pos++] = *p;
    }

    const char *q = (user_question && *user_question) 
        ? user_question 
        : "Analiza la telemetria de MYOS. Emite directamente tu diagnostico en 3 frases en 'content'. No uses razonamiento interno.";

    for (const char *p = q; *p && pos < sizeof(prompt_combined) - 1; ++p) {
        prompt_combined[pos++] = *p;
    }

    prompt_combined[pos] = '\0';

    return llm_chat(prompt_combined, reply_out, reply_max, timeout_ms);
}

int llm_health(void)
{   /* SOMA_327_RED_FUERA: sin el cerrojo de red aqui: llm_http_local lo coge alrededor del cliente minimo (aarch64), y en x86_64 netsvc
     * lo coge en cada llamada al sistema; retenerlo mientras se espera a netsvc lo bloqueaba (y con el, a toda la red) hasta el plazo. */
    return llm_health_unlocked();
}

int llm_chat_json(const char *prompt, char *reply_out, uint32_t reply_max, uint32_t timeout_ms)
{
    return llm_request(prompt, 1, reply_out, reply_max, timeout_ms);       /* SOMA_195 */
}

int llm_chat(const char *prompt, char *reply_out, uint32_t reply_max, uint32_t timeout_ms)
{
    return llm_request(prompt, 0, reply_out, reply_max, timeout_ms);       /* SOMA_195 */
}
