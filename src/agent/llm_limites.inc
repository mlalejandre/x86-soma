/* SOMA_260_LLM_TAM: los tamanos del dialogo con el modelo de lenguaje dejan de ser fijos.
 *
 * Lo incluye src/agent/llm.c. Antes: peticion 64 KB, respuesta HTTP 64-256 KB, texto de la respuesta 32-48 KB, respuesta final
 * 8 KB, prompt del agente 16 KB, historial 8 KB, y de cada orden el modelo solo veia 400 caracteres. Con un modelo de 250 000
 * tokens de contexto, SOMA no le mandaba ni el 5 % y cortaba en silencio las respuestas largas.
 *
 * /etc/llm_limites.conf (orden llm-limites):
 *   contexto=<tokens>   ventana de contexto del modelo. 0 = como antes (los tamanos de siempre, para no cambiar el comportamiento).
 *   salida=<tokens>     cuanto puede escribir el modelo (max_tokens). Sin fijar = sin limite (SOMA_598; antes 8192).
 * Todo lo demas se calcula de esos dos numeros (llm_tam_calcula), contando 3 caracteres por token (el espanol da unos 4: sobra
 * margen) y reservando sitio para la salida. Si no hay memoria para un tamano grande, se vuelve al de siempre. */

#define TAM_CPT        3u                        /* caracteres por token (a la baja) */
#define TAM_PROMPT_MAX (8u << 20)                /* 8 MB de prompt como mucho */
#define TAM_TEXTO_MAX  (4u << 20)
/* SOMA_598_LLM_SIN_CORTES: el limite que se manda al modelo: el que haya elegido el usuario con llm-limites salida, o ninguno (0).
 * Lo que pidan las aplicaciones (3000, 6000, 16000 tokens...) ya no recorta: era lo que dejaba a medias las respuestas largas. */
uint32_t llm_tam_limite(void) { const struct llm_tam *t = llm_tam(); return t->salida_fijada ? t->salida : 0u; }

static struct llm_tam g_tam; static int g_tam_listo;
static int g_tam_auto;                       /* SOMA_537_SEPPIA_1M: sin /etc/llm_limites.conf (o con "auto"): el contexto lo dice el servidor */
static uint32_t tam_max(uint32_t a, uint32_t b) { return a > b ? a : b; }
static uint32_t tam_min(uint32_t a, uint32_t b) { return a < b ? a : b; }

/* Calcula los tamanos a partir de t->contexto y t->salida (t->salida_fijada dice si la eligio el usuario). Sin efectos. */
void llm_tam_calcula(struct llm_tam *t)
{
    /* SOMA_598_LLM_SIN_CORTES: sin salida elegida por el usuario, SIN LIMITE (salida = 0: no se manda max_tokens; escribe lo que
     * necesite, hasta llenar su contexto). El prompt deja entonces sitio para 16 K tokens de respuesta como poco (lo que pasa de ahi
     * cabe igual si el prompt no llena el contexto, y si no, sigue la continuacion) y el texto de una respuesta es el maximo
     * (4 MB: unas 600 000 palabras). */
    if (!t->salida_fijada) t->salida = 0;
    else { if (t->salida < 256u) t->salida = 256u; if (t->salida > LLM_TAM_SALIDA_MAX) t->salida = LLM_TAM_SALIDA_MAX; }
    uint32_t sal = t->salida ? t->salida : 16384u;                  /* lo que se le deja de contexto para escribir (como poco) */
    if (t->contexto && t->contexto < LLM_TAM_CONTEXTO_MIN) t->contexto = LLM_TAM_CONTEXTO_MIN;
    if (t->contexto > LLM_TAM_CONTEXTO_MAX) t->contexto = LLM_TAM_CONTEXTO_MAX;
    /* texto de una respuesta: lo que cabe en 'salida' tokens (razonamiento incluido) con holgura; como poco lo de antes (32 KB) */
    t->texto = t->salida ? tam_min(tam_max(32768u, sal * 5u + 8192u), TAM_TEXTO_MAX) : TAM_TEXTO_MAX;
    /* cuerpo HTTP: el JSON escapa los acentos (á = 6 bytes por letra) */
    t->http = tam_max(1u << 20, tam_min(t->texto * 6u, 24u << 20));
    if (!t->contexto) {                                              /* como antes */
        t->prompt = 16384u; t->historial = 8192u; t->herramienta = 16384u; t->paso = 450u; t->directa = 8192u;
    } else {
        uint64_t p = (uint64_t)t->contexto * TAM_CPT, reserva = (uint64_t)sal * 4u + 4096u;
        p = p > reserva ? p - reserva : 0;
        if (p < 16384u) p = 16384u;
        if (p > TAM_PROMPT_MAX) p = TAM_PROMPT_MAX;
        t->prompt = (uint32_t)p;
        t->historial = tam_max(8192u, t->prompt / 5u * 3u);          /* el historial de pasos, lo que mas crece */
        t->herramienta = tam_min(tam_max(16384u, t->prompt / 8u), 1u << 20);
        t->paso = tam_min(tam_max(450u, t->prompt / 24u), t->herramienta);   /* lo que el modelo ve de cada orden */
        t->directa = t->prompt;
    }
    /* la peticion: el prompt escapado en JSON (hasta el doble) + indicaciones del sistema */
    t->peticion = tam_max(65536u, t->prompt * 2u + 32768u);
}

static uint32_t tam_num(const char *c, const char *clave, uint32_t def)
{
    for (const char *p = c; *p; ++p) {
        const char *a = p, *b = clave; while (*b && *a == *b) { ++a; ++b; }
        if (*b || (p != c && p[-1] != '\n')) continue;
        uint32_t v = 0; int d = 0; while (*a >= '0' && *a <= '9' && v < 100000000u) { v = v * 10u + (uint32_t)(*a++ - '0'); d = 1; }
        return d ? v : def;
    }
    return def;
}
static void tam_lee(void)
{
    char c[160]; int n;
    {   /* lectura del nucleo, no del agente (como /etc/llm.conf) */
        struct tcb *th = thread_current(); int am = th ? th->agent_mode : 0;
        if (th) th->agent_mode = 0;
        n = vfs_read("/etc/llm_limites.conf", c, sizeof c - 1);
        if (th) th->agent_mode = am;
    }
    c[n > 0 ? n : 0] = 0;
    g_tam_auto = n <= 0 || tam_num(c, "auto=", 0) == 1;      /* SOMA_537_SEPPIA_1M */
    g_tam.contexto = tam_num(c, "contexto=", 0);
    g_tam.salida = tam_num(c, "salida=", 0);
    g_tam.salida_fijada = g_tam.salida != 0;
    llm_tam_calcula(&g_tam);
}
const struct llm_tam *llm_tam(void)
{
    if (!g_tam_listo) { tam_lee(); g_tam_listo = 1; }
    return &g_tam;
}
static void tam_pon(char *o, uint32_t cap, uint32_t *q, const char *s) { while (*s && *q + 1 < cap) o[(*q)++] = *s++; o[*q] = 0; }
static void tam_pon_n(char *o, uint32_t cap, uint32_t *q, uint32_t v) { char b[12]; int i = 11; b[i] = 0; if (!v) b[--i] = '0'; while (v) { b[--i] = (char)('0' + v % 10u); v /= 10u; } tam_pon(o, cap, q, b + i); }
/* contexto 0 = como antes; salida 0 = sin fijar (8192). 0 = guardado. */
int llm_tam_fija(uint32_t contexto, uint32_t salida)
{
    g_tam_auto = 0;                                          /* SOMA_537_SEPPIA_1M: lo elegido a mano manda */
    struct llm_tam t; t.contexto = contexto; t.salida = salida; t.salida_fijada = salida != 0;
    llm_tam_calcula(&t);
    char b[96]; uint32_t q = 0; b[0] = 0;
    tam_pon(b, sizeof b, &q, "contexto="); tam_pon_n(b, sizeof b, &q, t.contexto); tam_pon(b, sizeof b, &q, "\n");
    if (t.salida_fijada) { tam_pon(b, sizeof b, &q, "salida="); tam_pon_n(b, sizeof b, &q, t.salida); tam_pon(b, sizeof b, &q, "\n"); }
    g_tam = t; g_tam_listo = 1;
    return vfs_write("/etc/llm_limites.conf", b, q) < 0 ? -1 : 0;
}


/* SOMA_537_SEPPIA_1M: tamanos automaticos. Mientras el usuario no fije los suyos (llm-limites contexto/salida/como-antes), el
 * contexto es el que dice el servidor en /v1/models (max_model_len, context_length, n_ctx...) o, si no lo dice, el conocido del
 * modelo: Seppia (qwen4-35b-a3b), 1 048 576 tokens. La salida, la recomendada del modelo (Seppia: 16384); si no se conoce, la de
 * siempre. No se guarda: al cambiar de modelo vuelve a decidirse. */
static int tam_ieq_pre(const char *s, const char *p)
{
    for (; *s; ++s) {
        const char *a = s, *b = p;
        while (*b) { char x = *a, y = *b; if (x >= 'A' && x <= 'Z') x = (char)(x + 32); if (x != y) break; ++a; ++b; }
        if (!*b) return 1;
    }
    return 0;
}
uint32_t llm_tam_contexto_de(const char *modelos_json, const char *modelo)
{
    static const char *const K[] = { "\"max_model_len\"", "\"context_length\"", "\"context_window\"", "\"n_ctx\"", "\"contexto\"", "\"n_ctx_train\"", 0 };
    for (int k = 0; modelos_json && K[k]; ++k) {
        for (const char *p = modelos_json; *p; ++p) {
            const char *a = p, *b = K[k]; while (*b && *a == *b) { ++a; ++b; }
            if (*b) continue;
            while (*a == ' ' || *a == ':') ++a;
            uint64_t v = 0; int d = 0; while (*a >= '0' && *a <= '9' && v < 100000000u) { v = v * 10u + (uint32_t)(*a++ - '0'); d = 1; }
            if (d && v >= LLM_TAM_CONTEXTO_MIN) return (uint32_t)(v > LLM_TAM_CONTEXTO_MAX ? LLM_TAM_CONTEXTO_MAX : v);
        }
    }
    if (modelo && tam_ieq_pre(modelo, "qwen4-35b-a3b")) return 1048576u;   /* Seppia */
    return 0;
}
uint32_t llm_tam_salida_de(const char *modelo) { return modelo && tam_ieq_pre(modelo, "qwen4-35b-a3b") ? 16384u : 0u; }
int llm_tam_es_auto(void) { (void)llm_tam(); return g_tam_auto; }
void llm_tam_recarga(void) { g_tam_listo = 0; (void)llm_tam(); }
void llm_tam_auto(uint32_t contexto, uint32_t salida)
{
    (void)llm_tam();
    if (!g_tam_auto || !contexto || (contexto == g_tam.contexto && (!salida || salida == g_tam.salida))) return;
    g_tam.contexto = contexto;
    (void)salida;                                            /* SOMA_598: sin salida elegida, sin limite (la del modelo) */
    llm_tam_calcula(&g_tam);
    char m[96]; uint32_t q = 0; m[0] = 0;
    tam_pon(m, sizeof m, &q, "LLM: contexto del modelo "); tam_pon_n(m, sizeof m, &q, contexto);
    tam_pon(m, sizeof m, &q, " tokens (automatico; llm-limites para cambiarlo)\n"); kprint(m);
}

/* SOMA_260_LLM_TAM: si el texto llena el sitio que le dio quien llama, se dice (antes se cortaba en silencio) */
int llm_recortada;
static void llm_marca_recorte(char *out, uint32_t max)
{
    if (!out || max < 256u) return;
    uint32_t n = 0; while (n < max && out[n]) ++n;
    if (n + 1u < max) return;
    static const char m[] = "\n\n[... respuesta recortada: no cabia entera. Mira la orden llm-limites.]";
    uint32_t L = (uint32_t)sizeof m - 1u, k = max - 1u - L;
    while (k > 0 && ((unsigned char)out[k] & 0xC0u) == 0x80u) --k;      /* sin partir una letra UTF-8 */
    for (uint32_t i = 0; i < L; ++i) out[k + i] = m[i];
    out[k + L] = 0;
    llm_recortada = 1;
    kprint("LLM: la respuesta no cabia y se ha recortado (llm-limites).\n");
}
/* SOMA_260_LLM_TAM fin */
