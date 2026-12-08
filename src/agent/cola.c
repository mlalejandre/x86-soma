/* SOMA_496_COLA: la cola de peticiones a SOMA. Ver cola.h. */
#include "cola.h"

struct cola cola_sis;
volatile uint32_t cola_pide_quitar;
int cola_carriles_sis = 1, cola_nucleo_sis = 1;

static void cz(void *p, uint32_t n) { uint8_t *z = (uint8_t *)p; while (n--) *z++ = 0; }
static void cmv(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void put(char *o, uint32_t cap, uint32_t *p, const char *s) { if (!cap) return; uint32_t q = *p; if (q >= cap) { o[cap - 1] = 0; return; } while (s && *s && q + 1 < cap) o[q++] = *s++; o[q] = 0; *p = q; }   /* SOMA_642_GCC15 */
static void putd(char *o, uint32_t cap, uint32_t *p, uint32_t v) { char t[12]; int n = 0; do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v); char s[12]; int k = 0; while (n) s[k++] = t[--n]; s[k] = 0; put(o, cap, p, s); }
static uint32_t utf8_corta(const char *s, uint32_t n)                /* no partir un caracter */
{
    while (n && ((uint8_t)s[n] & 0xC0) == 0x80) n--;
    return n;
}
static void cpy(char *d, const char *s, uint32_t cap)
{
    uint32_t n = 0; if (!cap) return;
    while (s && s[n] && n + 1 < cap) { d[n] = s[n]; n++; }
    if (s && s[n]) n = utf8_corta(s, n);
    d[n] = 0;
}
/* minusculas sin acentos (para buscar palabras) */
static void norm(const char *s, char *o, uint32_t cap)
{
    uint32_t n = 0;
    for (uint32_t i = 0; s && s[i] && n + 1 < cap; ) {
        uint8_t c = (uint8_t)s[i];
        if (c == 0xC3 && s[i + 1]) {
            uint8_t d = (uint8_t)s[i + 1] | 0x20; char r = '?';
            if (d == 0xA1 || d == 0xA0) r = 'a'; else if (d == 0xA9 || d == 0xA8) r = 'e'; else if (d == 0xAD || d == 0xAC) r = 'i';
            else if (d == 0xB3 || d == 0xB2) r = 'o'; else if (d == 0xBA || d == 0xB9 || d == 0xBC) r = 'u'; else if (d == 0xB1) r = 'n';
            o[n++] = r; i += 2; continue;
        }
        if (c >= 0x80) { i++; continue; }
        o[n++] = (char)(c >= 'A' && c <= 'Z' ? c + 32 : c); i++;
    }
    o[n] = 0;
}
static int tiene(const char *h, const char *a)                        /* a como palabra (o principio de palabra) en h */
{
    uint32_t la = sl(a);
    for (uint32_t i = 0; h[i]; i++) {
        if (i && h[i - 1] != ' ' && h[i - 1] != ',' && h[i - 1] != '.') continue;
        uint32_t k = 0; while (k < la && h[i + k] == a[k]) k++;
        if (k == la) return 1;
    }
    return 0;
}
static int alguna(const char *h, const char *const *v) { for (; *v; v++) if (tiene(h, *v)) return 1; return 0; }

void cola_inicia(struct cola *c) { cz(c, sizeof *c); c->sig = 1; }

int cola_busca(const struct cola *c, uint32_t id) { for (int i = 0; i < c->n; i++) if (c->t[i].id == id) return i; return -1; }
int cola_cuantas(const struct cola *c, int est) { int k = 0; for (int i = 0; i < c->n; i++) if (c->t[i].est == est) k++; return k; }
int cola_pendientes(const struct cola *c) { return cola_cuantas(c, CT_ESPERA) + cola_cuantas(c, CT_PAUSADA); }
int cola_marcha(const struct cola *c) { for (int i = 0; i < c->n; i++) if (c->t[i].est == CT_MARCHA || c->t[i].est == CT_PAUSANDO) return i; return -1; }

static int terminada(int est) { return est == CT_HECHA || est == CT_ERROR; }
/* sitio para una nueva: si esta llena, se olvida la terminada mas antigua (la que ya se vio antes) */
static int hueco(struct cola *c)
{
    if (c->n < COLA_MAX) return 1;
    int q = -1;
    for (int pasada = 0; pasada < 2 && q < 0; pasada++)
        for (int i = 0; i < c->n; i++) if (terminada(c->t[i].est) && (pasada || c->t[i].vista)) { q = i; break; }
    if (q < 0) return 0;
    cola_quita(c, q);
    return 1;
}
int cola_mete(struct cola *c, const char *txt, uint64_t ms)
{
    if (!txt || !*txt || !hueco(c)) return -1;
    struct cola_t *t = &c->t[c->n];
    cz(t, sizeof *t);
    t->id = c->sig++; if (!c->sig) c->sig = 1;
    t->est = CT_ESPERA; t->alta_ms = ms;
    cpy(t->txt, txt, sizeof t->txt);
    c->n++; c->ver++;
    return c->n - 1;
}
int cola_siguiente(const struct cola *c, int carriles)
{
    if (carriles < 1) carriles = 1;
    int usando = cola_cuantas(c, CT_MARCHA) + cola_cuantas(c, CT_PAUSANDO);
    if (usando >= carriles) return -1;
    for (int i = 0; i < c->n; i++) if (c->t[i].est == CT_ESPERA || c->t[i].est == CT_PAUSADA) return i;   /* por orden de la lista */
    return -1;
}
void cola_estado(struct cola *c, int i, int est, uint64_t ms)
{
    if (i < 0 || i >= c->n) return;
    struct cola_t *t = &c->t[i];
    if (est == CT_MARCHA && !t->ini_ms) t->ini_ms = ms;
    if (est == CT_PAUSADA && t->est != CT_PAUSADA) t->pausas++;
    t->est = est; c->ver++;
}
void cola_paso(struct cola *c, int i, const char *orden)
{
    if (i < 0 || i >= c->n || !orden || !*orden) return;
    struct cola_t *t = &c->t[i];
    char l[120]; uint32_t n = 0;
    for (const char *s = orden; *s && *s != '\n' && n + 1 < sizeof l; s++) l[n++] = *s;
    if (orden[n] && orden[n] != '\n') { n = utf8_corta(l, n > 3 ? n - 3 : 0); l[n++] = '.'; l[n++] = '.'; l[n++] = '.'; }
    l[n] = 0;
    uint32_t h = sl(t->hecho);
    while (h && h + n + 2 >= sizeof t->hecho) {                       /* sin sitio: fuera la linea mas antigua */
        uint32_t k = 0; while (k < h && t->hecho[k] != '\n') k++;
        if (k < h) k++;
        cmv(t->hecho, t->hecho + k, h - k + 1); h -= k;
    }
    cmv(t->hecho + h, l, n); t->hecho[h + n] = '\n'; t->hecho[h + n + 1] = 0;
    t->npasos++; c->ver++;
}
void cola_fin(struct cola *c, int i, int ok, const char *resp, uint64_t ms)
{
    if (i < 0 || i >= c->n) return;
    struct cola_t *t = &c->t[i];
    t->est = ok ? CT_HECHA : CT_ERROR; t->fin_ms = ms; t->vista = 0;
    cpy(t->resp, resp && *resp ? resp : (ok ? "Hecho." : "No se ha podido terminar."), sizeof t->resp);
    if (resp && sl(resp) >= sizeof t->resp) {                         /* cortada: que se note */
        uint32_t n = utf8_corta(t->resp, sizeof t->resp - 5); t->resp[n++] = ' '; t->resp[n++] = '.'; t->resp[n++] = '.'; t->resp[n++] = '.'; t->resp[n] = 0;
    }
    c->ver++;
}
void cola_quita(struct cola *c, int i)
{
    if (i < 0 || i >= c->n) return;
    for (int k = i; k + 1 < c->n; k++) cmv(&c->t[k], &c->t[k + 1], sizeof c->t[k]);
    c->n--; cz(&c->t[c->n], sizeof c->t[c->n]); c->ver++;
}
void cola_delante(struct cola *c, int i)
{
    if (i < 0 || i >= c->n) return;
    int dest = 0;                                                     /* delante de la primera pendiente o de la que esta en marcha */
    while (dest < i && c->t[dest].est != CT_ESPERA && c->t[dest].est != CT_PAUSADA && c->t[dest].est != CT_MARCHA && c->t[dest].est != CT_PAUSANDO) dest++;
    if (dest >= i) return;
    static struct cola_t tmp;
    cmv(&tmp, &c->t[i], sizeof tmp);
    for (int k = i; k > dest; k--) cmv(&c->t[k], &c->t[k - 1], sizeof c->t[k]);
    cmv(&c->t[dest], &tmp, sizeof tmp);
    c->ver++;
}
int cola_mision(const struct cola *c, int i, char *out, uint32_t cap)
{
    uint32_t p = 0; if (cap) out[0] = 0;
    if (i < 0 || i >= c->n || !cap) return 0;
    const struct cola_t *t = &c->t[i];
    if (!t->pausas) { put(out, cap, &p, t->txt); return (int)p; }
    put(out, cap, &p, t->txt);
    put(out, cap, &p, "\n\n[Se reanuda una tarea que se paus\303\263 para atender otra petici\303\263n]");
    if (t->hecho[0]) { put(out, cap, &p, " Ya se hicieron estos pasos (no los repitas; sigue desde ah\303\255):\n"); put(out, cap, &p, t->hecho); }
    else put(out, cap, &p, " Todav\303\255a no se hab\303\255a completado ning\303\272n paso: empieza desde el principio.\n");
    return (int)p;
}

static const char *const LARGAS[] = { "dibuja", "dibujame", "pinta", "pintame", "ilustra", "partitura", "melodia", "compon", "componme", "cancion",
    "documento", "maqueta", "maquetador", "informe", "presentacion", "programa", "programame", "aplicacion", "juego", "web", "pagina",
    "investiga", "investigame", "redacta", "redactame", "carta", "hoja de calculo", "tabla", "traduce", "resume el libro", 0 };
static const char *const DIBUJO[] = { "dibuja", "dibujame", "pinta un", "pinta una", "pintame", "ilustra", "haz un dibujo", "hazme un dibujo", "crea un dibujo", 0 };
int cola_larga(const char *txt) { char n[COLA_TXT]; norm(txt, n, sizeof n); return alguna(n, LARGAS); }
int cola_dibujo(const char *txt)
{
    char n[COLA_TXT]; norm(txt, n, sizeof n);
    static const char *const no[] = { "como se dibuja", "como dibujar", "grafico", "grafica", "diagrama", "esquema", "explica", 0 };
    return !alguna(n, no) && alguna(n, DIBUJO);
}
int cola_recomienda_pausa(const char *actual, uint64_t lleva_ms, const char *nueva)
{
    int a_larga = cola_larga(actual) || lleva_ms > 45000u;
    return a_larga && !cola_larga(nueva);              /* algo rapido (una pregunta, unas noticias) mientras se hace algo largo */
}
int cola_carriles(int ranuras_local, int nubes)
{
    int k = (ranuras_local > 0 ? ranuras_local : 0) + (nubes > 0 ? nubes * 2 : 0);
    if (k < 1) k = 1;
    return k > COLA_CARRILES_MAX ? COLA_CARRILES_MAX : k;
}
int cola_ranuras_props(const char *j)
{
    if (!j) return 0;
    for (const char *s = j; *s; s++) {
        const char *k = "\"total_slots\""; uint32_t m = 0; while (k[m] && s[m] == k[m]) m++;
        if (k[m]) continue;
        s += m; while (*s == ' ' || *s == ':' || *s == '\t') s++;
        int v = 0; while (*s >= '0' && *s <= '9' && v < 1000) v = v * 10 + (*s++ - '0');
        return v;
    }
    return 0;
}
const char *cola_est_nombre(int est)
{
    switch (est) {
    case CT_ESPERA: return "en cola"; case CT_MARCHA: return "en marcha"; case CT_PAUSANDO: return "pausando";
    case CT_PAUSADA: return "en pausa"; case CT_FONDO: return "sigue en su aplicaci\303\263n"; case CT_HECHA: return "hecha";
    case CT_ERROR: return "con error"; default: return "";
    }
}
void cola_corto(const char *txt, char *out, uint32_t cap, uint32_t maxc)
{
    uint32_t n = 0, chars = 0, i = 0; if (cap < 5) { if (cap) out[0] = 0; return; }
    while (txt && txt[i]) {
        uint8_t c = (uint8_t)txt[i];
        uint32_t m = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
        if (chars == maxc || n + m + 4 > cap) break;                 /* sitio para el caracter y para los "..." */
        for (uint32_t k = 0; k < m && txt[i]; k++, i++) { char ch = txt[i]; out[n++] = (ch == '\n' || ch == '\r' || ch == '\t') ? ' ' : ch; }
        chars++;
    }
    out[n] = 0;
    if (txt && txt[i]) { while (n && out[n - 1] == ' ') n--; out[n++] = (char)0xE2; out[n++] = (char)0x80; out[n++] = (char)0xA6; out[n] = 0; }
}
int cola_lista(const struct cola *c, int carriles, int nucleo, char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    put(o, cap, &p, "Cola de peticiones a SOMA");
    if (!c->n) { put(o, cap, &p, ": vac\303\255a.\n"); }
    else {
        put(o, cap, &p, " ("); putd(o, cap, &p, (uint32_t)cola_pendientes(c)); put(o, cap, &p, " pendientes):\n");
        for (int i = 0; i < c->n; i++) {
            const struct cola_t *t = &c->t[i]; char cor[96];
            cola_corto(t->txt, cor, sizeof cor, 60);
            put(o, cap, &p, "  "); putd(o, cap, &p, t->id); put(o, cap, &p, ". ["); put(o, cap, &p, cola_est_nombre(t->est)); put(o, cap, &p, "] ");
            put(o, cap, &p, cor);
            if (t->npasos) { put(o, cap, &p, "  ("); putd(o, cap, &p, t->npasos); put(o, cap, &p, t->npasos == 1 ? " paso hecho)" : " pasos hechos)"); }
            put(o, cap, &p, "\n");
        }
    }
    put(o, cap, &p, "Carriles del modelo de IA: "); putd(o, cap, &p, (uint32_t)carriles);
    put(o, cap, &p, "; el agente atiende "); putd(o, cap, &p, (uint32_t)nucleo); put(o, cap, &p, nucleo == 1 ? " misi\303\263n a la vez" : " misiones a la vez");
    put(o, cap, &p, " (los dibujos de Paint siguen solos en paralelo).\n");
    put(o, cap, &p, "\"agentes cola quita N\" quita la N; \"agentes cola vacia\" quita las pendientes y las terminadas.\n");
    return (int)p;
}
static int ig(const char *a, const char *b) { while (*b && (*a | 32) == (*b | 32)) { a++; b++; } return !*b && (!*a || *a == ' '); }
int cola_cmd(const char *a, char *o, uint32_t cap)
{
    while (a && *a == ' ') a++;
    if (a && ig(a, "quita")) {
        a += 5; while (*a == ' ') a++;
        uint32_t id = 0; while (*a >= '0' && *a <= '9') id = id * 10 + (uint32_t)(*a++ - '0');
        uint32_t p = 0; if (cap) o[0] = 0;
        if (!id || cola_busca(&cola_sis, id) < 0) { put(o, cap, &p, "No hay ninguna petici\303\263n con ese n\303\272mero en la cola.\n"); return 1; }
        cola_pide_quitar = id;                                         /* la quita el escritorio (es quien la toca) */
        put(o, cap, &p, "Quitada de la cola la "); putd(o, cap, &p, id); put(o, cap, &p, ".\n");
        return 1;
    }
    if (a && ig(a, "vacia")) { uint32_t p = 0; cola_pide_quitar = 0xFFFFFFFFu; put(o, cap, &p, "Cola vaciada (lo que est\303\241 en marcha sigue).\n"); return 1; }
    cola_lista(&cola_sis, cola_carriles_sis, cola_nucleo_sis, o, cap);
    return 1;
}
