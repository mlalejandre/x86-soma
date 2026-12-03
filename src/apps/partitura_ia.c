/* SOMA_463_PARTITURA_IA: ver partitura_ia.h */
#include <stdint.h>
#include <stddef.h>
#include "partitura_ia.h"
#include "partitura_abc.h"
#include "mem.h"
#include "thread.h"

static int sl(const char *s) { int n = 0; while (s && s[n]) n++; return n; }
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t i = 0; if (!cap) return; while (s && s[i] && i + 1 < cap) { d[i] = s[i]; i++; } d[i] = 0; }
static void put(char *d, uint32_t cap, uint32_t *p, const char *s) { while (s && *s && *p + 1 < cap) d[(*p)++] = *s++; if (cap) d[*p < cap ? *p : cap - 1] = 0; }
static void putn(char *d, uint32_t cap, uint32_t *p, int v) { char t[12]; int k = 0; if (v < 0) { put(d, cap, p, "-"); v = -v; } do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 11); char r[12]; int j = 0; while (k) r[j++] = t[--k]; r[j] = 0; put(d, cap, p, r); }
static int baja(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

const char *const PT_IA_SISTEMA =
    "Eres el compositor y arreglista del programa de partituras de SOMA. Escribes musica en notacion ABC (version 2.1) y el programa "
    "la pasa al pentagrama.\n"
    "Responde SOLO con la partitura en ABC y, al final, una linea que empiece por NOTA: con una frase en castellano que la describa. "
    "Nada mas: ni explicaciones, ni vallas de codigo.\n"
    "Reglas:\n"
    "- Cabecera, en este orden: X:1, T:titulo en castellano, C:IA de SOMA (o el autor que te digan), M:compas (3/4, 4/4, 6/8...), "
    "L:1/8, Q:1/4=tempo (allegro 132, allegretto 116, moderato 108, andante 84, adagio 66, largo 50, presto 168; en 6/8 y 9/8 "
    "Q:3/8=...), K:tonalidad (C, G, D, F, Bb, Am, Em, Dm...).\n"
    "- CADA COMPAS DEBE SUMAR EXACTAMENTE LO QUE PIDE M: con L:1/8, en 3/4 seis corcheas, en 4/4 ocho, en 2/4 cuatro, en 6/8 seis. "
    "Cuenta las duraciones de cada compas antes de escribirlo. Separa los compases con | y termina con |].\n"
    "- Escribe exactamente el numero de compases que te pidan (si no dicen nada, 8 o 16). Cuatro compases por linea.\n"
    "- Notas: C D E F G A B (la octava del do central), c d e f g a b (la de arriba), c' (otra mas), C, (la de abajo). Alteraciones "
    "delante: ^ sostenido, _ bemol, = becuadro. Duracion con L:1/8: A corchea, A2 negra, A3 negra con puntillo, A4 blanca, A6 blanca "
    "con puntillo, A8 redonda, A/2 semicorchea. Silencios: z, z2... Acordes: [CEG]2. Ligadura de union: A2-A. Tresillo: (3ABC.\n"
    "- Puedes poner el cifrado entre comillas delante de la nota (\"C\"E2 \"G7\"D2) y dinamicas como !p! !mf! !f!.\n"
    "- Si piden acompanamiento, bajo, acordes o varios instrumentos, usa voces: V:1 clef=treble name=\"Melodia\" y V:2 clef=bass "
    "name=\"Bajo\" (cada voz con TODOS sus compases completos; el bajo en C, D, E, ... c). Para elegir instrumento, una linea "
    "%%MIDI program N tras la V: (0 piano, 40 violin, 42 violonchelo, 73 flauta, 71 clarinete, 68 oboe, 56 trompeta, 24 guitarra, "
    "52 coro).\n"
    "- Que suene a musica: frases de cuatro compases, un motivo que se repite y se varia, empieza y acaba en la tonica, cadencia "
    "final (dominante y tonica), saltos pequenos y registro comodo para el instrumento.\n"
    "- Si te paso la partitura que hay y piden cambiarla (continuar, armonizar, anadir una voz, cambiar el ritmo...), devuelve la "
    "partitura COMPLETA con los cambios, en ABC.";

pt_ia_modelo_fn pt_ia_modelo;

#ifndef WEB_HOST_TEST
#include "llm.h"
#include "inv_tema.h"
static int modelo_soma(const char *sistema, const char *peticion, char *resp, uint32_t cap)
{
    llm_trace_tag("partitura");
    resp[0] = 0;
    int ok = llm_chat_ex(sistema, peticion, 0, 0, 3000, resp, cap, 300000u);
    if (ok == 1 && it_sin_razonamiento(resp) == 0) ok = 0;
    if (ok != 1) cpy(resp, llm_last_error[0] ? llm_last_error : "El modelo de lenguaje no ha contestado (mira Ajustes > Inteligencia artificial).", cap);
    return ok == 1;
}
static pt_ia_modelo_fn modelo(void) { return pt_ia_modelo ? pt_ia_modelo : modelo_soma; }
#else
static pt_ia_modelo_fn modelo(void) { return pt_ia_modelo; }
#endif

/* ---------------------------------------------------------------- lo que dice la peticion */
static int contiene(const char *s, const char *p)               /* sin mayusculas; p en minusculas y sin tildes */
{
    int n = sl(p);
    for (const char *q = s; *q; q++) { int i = 0; while (i < n && q[i] && baja((unsigned char)q[i]) == p[i]) i++; if (i == n) return 1; }
    return 0;
}
static void normaliza(const char *s, char *o, uint32_t cap)       /* minusculas, sin tildes */
{
    uint32_t k = 0;
    for (const unsigned char *p = (const unsigned char *)s; *p && k + 1 < cap; p++) {
        if (*p == 0xC3 && p[1]) {
            unsigned char c = p[1]; p++;
            char r = (c == 0xA1 || c == 0x81) ? 'a' : (c == 0xA9 || c == 0x89) ? 'e' : (c == 0xAD || c == 0x8D) ? 'i' : (c == 0xB3 || c == 0x93) ? 'o' :
                     (c == 0xBA || c == 0x9A || c == 0xBC || c == 0x9C) ? 'u' : (c == 0xB1 || c == 0x91) ? 'n' : '?';
            o[k++] = r; continue;
        }
        o[k++] = (char)baja(*p);
    }
    o[k] = 0;
}
int pt_ia_compases_pedidos(const char *peticion)
{
    char t[600]; normaliza(peticion, t, sizeof t);
    static const struct { const char *p; int n; } NUM[] = {
        { "sesenta y cuatro", 64 }, { "cuarenta y ocho", 48 }, { "treinta y dos", 32 }, { "veinticuatro", 24 }, { "veinte", 20 },
        { "dieciseis", 16 }, { "diez y seis", 16 }, { "doce", 12 }, { "diez", 10 }, { "ocho", 8 }, { "seis", 6 }, { "cuatro", 4 },
        { "dos", 2 }, { "tres", 3 }, { "cinco", 5 }, { "siete", 7 }, { "nueve", 9 }, { "once", 11 }, { "catorce", 14 }, { "quince", 15 },
        { "trece", 13 }, { "dieciocho", 18 }, { "treinta", 30 }, { "cuarenta", 40 }, { 0, 0 } };
    for (char *q = t; *q; q++) {
        if (!(q[0] == 'c' && q[1] == 'o' && q[2] == 'm' && q[3] == 'p' && q[4] == 'a' && q[5] == 's' && q[6] == 'e' && q[7] == 's')) continue;   /* "un compas de 3 por 4" no */
        /* la palabra de antes */
        char *e = q; while (e > t && e[-1] == ' ') e--;
        char *b = e; while (b > t && b[-1] != ' ' && b[-1] != ',') b--;
        if (b < e && b[0] >= '0' && b[0] <= '9') { int v = 0; for (char *z = b; z < e && *z >= '0' && *z <= '9'; z++) v = v * 10 + (*z - '0'); if (v >= 1 && v <= 500) return v; }
        for (int i = 0; NUM[i].p; i++) {
            int L = sl(NUM[i].p);
            if (e - t < L || (e - L != t && e[-L - 1] != ' ')) continue;
            int k = 0; while (k < L && e[k - L] == NUM[i].p[k]) k++;
            if (k == L) return NUM[i].n;
        }
    }
    return 0;
}
int pt_ia_tempo_pedido(const char *peticion)
{
    static const struct { const char *p; int t; } T[] = {
        { "prestissimo", 200 }, { "presto", 168 }, { "vivace", 150 }, { "allegretto", 116 }, { "allegro", 132 }, { "moderato", 108 },
        { "andantino", 92 }, { "andante", 84 }, { "adagio", 66 }, { "larghetto", 60 }, { "lento", 56 }, { "largo", 50 },
        { "muy rapid", 168 }, { "rapid", 140 }, { "muy lent", 50 }, { 0, 0 } };
    for (int i = 0; T[i].p; i++) if (contiene(peticion, T[i].p)) return T[i].t;
    return 0;
}

/* ---------------------------------------------------------------- componer */
static void duracion_txt(char *d, uint32_t cap, uint32_t *p, uint32_t ticks)   /* en corcheas (L:1/8) */
{
    uint32_t c = ticks / 240, r = ticks % 240;
    putn(d, cap, p, (int)c);
    if (r == 120) put(d, cap, p, " y media");
    else if (r) put(d, cap, p, " y pico");
    put(d, cap, p, c == 1 && !r ? " corchea" : " corcheas");
}
static void nota_de(const char *r, char *nota, uint32_t cap)
{
    nota[0] = 0;
    for (const char *l = r; *l; ) {
        const char *q = l; while (*q == ' ' || *q == '*') q++;
        if ((q[0] == 'N' || q[0] == 'n') && (q[1] == 'O' || q[1] == 'o') && (q[2] == 'T' || q[2] == 't') && (q[3] == 'A' || q[3] == 'a') && q[4] == ':') {
            q += 5; while (*q == ' ') q++;
            uint32_t k = 0; while (q[k] && q[k] != '\n' && k + 1 < cap) { nota[k] = q[k]; k++; }
            while (k && (nota[k - 1] == ' ' || nota[k - 1] == '\r' || nota[k - 1] == '*')) k--;
            nota[k] = 0; return;
        }
        while (*l && *l != '\n') l++;
        if (*l) l++;
    }
}
/* lo que falla, para decirselo al modelo (0 si nada) */
static int problemas(const struct pt_abc_info *inf, int pedidos, int compases, char *d, uint32_t cap)
{
    uint32_t p = 0; d[0] = 0;
    for (int i = 0; i < inf->malos && i < PT_ABC_MALOS && i < 8; i++) {
        put(d, cap, &p, "- El compas "); putn(d, cap, &p, inf->malo_m[i] + 1);
        if (inf->voces > 1) { put(d, cap, &p, " de la voz "); putn(d, cap, &p, inf->malo_v[i] + 1); }
        put(d, cap, &p, " suma "); duracion_txt(d, cap, &p, inf->malo_tiene[i]);
        put(d, cap, &p, " y debe sumar "); duracion_txt(d, cap, &p, inf->malo_debe[i]); put(d, cap, &p, " (con L:1/8).\n");
    }
    if (inf->malos > 8) { put(d, cap, &p, "- Y "); putn(d, cap, &p, inf->malos - 8); put(d, cap, &p, " compases mas no cuadran.\n"); }
    if (pedidos && compases != pedidos) {
        put(d, cap, &p, "- Tiene "); putn(d, cap, &p, compases); put(d, cap, &p, " compases y se pidieron "); putn(d, cap, &p, pedidos); put(d, cap, &p, ".\n");
    }
    return p > 0;
}
#define RESP_CAP (48u * 1024u)
static volatile int g_fase;                                      /* 0 componiendo, 1 comprobando, 2 corrigiendo */
int pt_ia_compone(const char *peticion, const char *actual, struct pt_part *P, char *texto, uint32_t cap)
{
    uint32_t tp = 0; if (cap) texto[0] = 0;
    pt_ia_modelo_fn md = modelo();
    if (!md) { put(texto, cap, &tp, "No hay modelo de lenguaje (mira Ajustes > Inteligencia artificial)."); return -1; }
    int pedidos = pt_ia_compases_pedidos(peticion), tempo = pt_ia_tempo_pedido(peticion);
    if (pedidos && actual && actual[0] && (contiene(peticion, "mas") || contiene(peticion, "m\303\241s") || contiene(peticion, "otros") || contiene(peticion, "contin") ||
                                            contiene(peticion, "a\303\261ade") || contiene(peticion, "anade") || contiene(peticion, "alarga"))) {
        struct pt_part A; struct pt_abc_info ia;                         /* "ocho compases mas": la obra entera tendra los que hay + 8 */
        if (pt_de_abc(&A, actual, (uint32_t)sl(actual), &ia) == 0) { pedidos += (int)A.nc; pt_libera(&A); }
    }
    uint32_t pc = (uint32_t)sl(peticion) + (actual ? (uint32_t)sl(actual) : 0) + 600;
    char *pr = (char *)kmalloc(pc), *r = (char *)kmalloc(RESP_CAP), *r2 = 0;
    if (!pr || !r) { if (pr) kfree(pr); if (r) kfree(r); put(texto, cap, &tp, "Sin memoria."); return -1; }
    uint32_t q = 0; pr[0] = 0;
    put(pr, pc, &q, "Lo que pide la persona: "); put(pr, pc, &q, peticion); put(pr, pc, &q, "\n");
    if (pedidos) { put(pr, pc, &q, actual && actual[0] ? "(La partitura entera, con los cambios, debe tener exactamente " : "(Exactamente "); putn(pr, pc, &q, pedidos); put(pr, pc, &q, " compases.)\n"); }
    if (actual && actual[0]) { put(pr, pc, &q, "\nLa partitura que hay ahora, en ABC:\n"); put(pr, pc, &q, actual); put(pr, pc, &q, "\n"); }
    g_fase = 0;
    int ok = md(PT_IA_SISTEMA, pr, r, RESP_CAP);
    if (!ok) { put(texto, cap, &tp, "La IA no ha contestado: "); put(texto, cap, &tp, r); kfree(pr); kfree(r); return -1; }
    g_fase = 1;
    struct pt_abc_info inf;
    const char *ini = pt_abc_busca(r);
    int bien = ini && pt_de_abc(P, ini, (uint32_t)sl(ini), &inf) == 0;
    char fallos[900];
    if (!bien || problemas(&inf, pedidos, inf.compases, fallos, sizeof fallos)) {
        /* una vez: que la corrija */
        g_fase = 2;
        uint32_t pc2 = (uint32_t)sl(r) + 1500 + (uint32_t)sl(peticion);
        char *pr2 = (char *)kmalloc(pc2); r2 = (char *)kmalloc(RESP_CAP);
        if (pr2 && r2) {
            uint32_t z = 0; pr2[0] = 0;
            put(pr2, pc2, &z, "Lo que pidio la persona: "); put(pr2, pc2, &z, peticion);
            put(pr2, pc2, &z, "\n\nEsta es tu partitura, pero ");
            if (!bien) put(pr2, pc2, &z, "no se entiende como ABC (o no tiene notas). Escribela de nuevo, completa, en ABC.\n");
            else { put(pr2, pc2, &z, "tiene errores:\n"); put(pr2, pc2, &z, fallos); put(pr2, pc2, &z, "Devuelvela corregida y completa, en ABC.\n"); }
            put(pr2, pc2, &z, "\n"); put(pr2, pc2, &z, ini ? ini : r);
            struct pt_part P2; struct pt_abc_info inf2;
            if (md(PT_IA_SISTEMA, pr2, r2, RESP_CAP)) {
                const char *ini2 = pt_abc_busca(r2);
                if (ini2 && pt_de_abc(&P2, ini2, (uint32_t)sl(ini2), &inf2) == 0) {
                    char f2[900];
                    int malo2 = problemas(&inf2, pedidos, inf2.compases, f2, sizeof f2);
                    int mejor = !bien || inf2.malos < inf.malos || (inf2.malos == inf.malos && pedidos && inf2.compases == pedidos && inf.compases != pedidos) || !malo2;
                    if (mejor) { if (bien) pt_libera(P); *P = P2; inf = inf2; bien = 1; cpy(fallos, f2, sizeof fallos); if (!malo2) fallos[0] = 0; char *t = r; r = r2; r2 = t; }
                    else pt_libera(&P2);
                }
            }
        }
        if (pr2) kfree(pr2);
    } else fallos[0] = 0;
    kfree(pr);
    if (!bien) { put(texto, cap, &tp, "La IA no ha escrito m\303\272sica que se pueda leer. Prueba a ped\303\255rselo de otra forma."); kfree(r); if (r2) kfree(r2); return -1; }
    if (tempo && !contiene(r, "\nq:")) pt_pon_tempo(P, 0, tempo);     /* el modelo no puso Q: */
    /* lo que ha salido */
    char nota[300]; nota_de(r, nota, sizeof nota);
    put(texto, cap, &tp, "\302\253"); put(texto, cap, &tp, P->titulo); put(texto, cap, &tp, "\302\273: ");
    putn(texto, cap, &tp, (int)P->nc); put(texto, cap, &tp, P->nc == 1 ? " comp\303\241s en " : " compases en ");
    putn(texto, cap, &tp, P->c[0].num); put(texto, cap, &tp, "/"); putn(texto, cap, &tp, P->c[0].den);
    put(texto, cap, &tp, ", tempo "); putn(texto, cap, &tp, P->c[0].tempo);
    if (P->np > 1) { put(texto, cap, &tp, ", "); putn(texto, cap, &tp, P->np); put(texto, cap, &tp, " pentagramas"); }
    put(texto, cap, &tp, ".");
    if (nota[0]) { put(texto, cap, &tp, " "); put(texto, cap, &tp, nota); }
    if (fallos[0]) { put(texto, cap, &tp, " (Ojo: "); int n = inf.malos; if (n) { putn(texto, cap, &tp, n); put(texto, cap, &tp, n == 1 ? " comp\303\241s no cuadraba y se ha ajustado" : " compases no cuadraban y se han ajustado"); } else put(texto, cap, &tp, "no tiene los compases que pediste"); put(texto, cap, &tp, ".)"); }
    kfree(r); if (r2) kfree(r2);
    return 0;
}

/* ---------------------------------------------------------------- en un hilo */
static volatile int g_estado;
static char *g_pet, *g_act;
static struct pt_part g_res; static int g_hay_res;
static char g_txt[600];
static volatile uint32_t g_t0;
extern uint64_t timer_get_uptime_ms(void);
static void hilo(void *a)
{
    (void)a;
    struct pt_part Q;
    int r = pt_ia_compone(g_pet, g_act, &Q, g_txt, sizeof g_txt);
    if (g_pet) { kfree(g_pet); g_pet = 0; }
    if (g_act) { kfree(g_act); g_act = 0; }
    if (r == 0) { g_res = Q; g_hay_res = 1; }
    __sync_synchronize();
    g_estado = r == 0 ? PT_IA_LISTA : PT_IA_FALLO;
}
int partitura_ia_pide(const char *peticion, const char *actual)
{
    if (g_estado == PT_IA_PENSANDO) return -1;
    if (g_hay_res) { pt_libera(&g_res); g_hay_res = 0; }
    int n = sl(peticion), m = actual ? sl(actual) : 0;
    g_pet = (char *)kmalloc((uint32_t)n + 1); g_act = m ? (char *)kmalloc((uint32_t)m + 1) : 0;
    if (!g_pet || (m && !g_act)) { if (g_pet) kfree(g_pet); g_pet = 0; if (g_act) kfree(g_act); g_act = 0; return -1; }
    cpy(g_pet, peticion, (uint32_t)n + 1); if (m) cpy(g_act, actual, (uint32_t)m + 1);
    g_txt[0] = 0; g_fase = 0;
    g_t0 = (uint32_t)timer_get_uptime_ms();
    g_estado = PT_IA_PENSANDO;
    if (!thread_create("partitura_ia", hilo, 0)) { g_estado = PT_IA_LIBRE; kfree(g_pet); g_pet = 0; if (g_act) kfree(g_act); g_act = 0; return -1; }
    return 0;
}
int partitura_ia_estado(void) { return g_estado; }
uint32_t partitura_ia_segundos(void) { return g_estado == PT_IA_PENSANDO ? ((uint32_t)timer_get_uptime_ms() - g_t0) / 1000u : 0; }
const char *partitura_ia_fase(void) { return g_fase == 2 ? "corrigiendo lo que no cuadra" : g_fase == 1 ? "comprobando los compases" : "componiendo"; }
int partitura_ia_toma(struct pt_part *P, char *texto, uint32_t cap)
{
    int e = g_estado;
    if (e != PT_IA_LISTA && e != PT_IA_FALLO) return -1;
    cpy(texto, g_txt, cap);
    int r = -1;
    if (e == PT_IA_LISTA && g_hay_res) { *P = g_res; g_hay_res = 0; r = 0; }
    g_estado = PT_IA_LIBRE;
    return r;
}

/* ---------------------------------------------------------------- desde el orbe */
#ifndef WEB_HOST_TEST
#include "fs.h"
#include "gui.h"
#include "acceso.h"
int partitura_ia_orbe(const char *peticion, char *out, uint32_t cap)
{
    uint32_t p = 0; if (cap) out[0] = 0;
    struct pt_part Q; char t[600];
    if (pt_ia_compone(peticion, 0, &Q, t, sizeof t)) { put(out, cap, &p, "No he podido componerla: "); put(out, cap, &p, t); return -1; }
    /* se guarda en Audio con su titulo */
    char ruta[200]; uint32_t q = 0; ruta[0] = 0;
    char dir[120]; dir[0] = 0; (void)acceso_carpeta(ACC_AUDIO, dir, sizeof dir); if (!dir[0]) cpy(dir, "/usuario", sizeof dir);
    put(ruta, sizeof ruta, &q, dir); if (q && ruta[q - 1] != '/') put(ruta, sizeof ruta, &q, "/");
    char nb[64]; int j = 0;
    for (const char *z = Q.titulo; *z && j < 56; z++) { char c = *z; nb[j++] = (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"') ? '_' : c; }
    nb[j] = 0; if (!j) cpy(nb, "Partitura", sizeof nb);
    uint32_t base = q; put(ruta, sizeof ruta, &q, nb); put(ruta, sizeof ruta, &q, ".spt");
    for (int k = 2; k < 100 && vfs_size(ruta) >= 0; k++) { q = base; ruta[q] = 0; put(ruta, sizeof ruta, &q, nb); put(ruta, sizeof ruta, &q, " "); putn(ruta, sizeof ruta, &q, k); put(ruta, sizeof ruta, &q, ".spt"); }
    uint32_t nf = 0; for (uint32_t i = 0; i < Q.nc; i++) for (int s = 0; s < Q.np; s++) nf += Q.c[i].ne[s];
    uint32_t bc = 16384 + nf * 400u; char *b = (char *)kmalloc(bc);
    int g = -1;
    if (b) { int n = pt_guarda(&Q, b, bc); if (n > 0) g = vfs_write(ruta, b, (uint32_t)n) < 0 ? -1 : 0; kfree(b); }
    pt_libera(&Q);
    put(out, cap, &p, "He compuesto "); put(out, cap, &p, t);
    if (g == 0) {
        put(out, cap, &p, "\nLa tienes en Partituras (guardada en "); put(out, cap, &p, ruta); put(out, cap, &p, ")");
        extern int gui_is_running(void);
        if (gui_is_running()) { gui_open_partitura(ruta); put(out, cap, &p, ": pulsa Espacio para o\303\255rla.\n"); }
        else { put(out, cap, &p, ". \303\201brela con: partitura abre "); put(out, cap, &p, ruta); put(out, cap, &p, "\n"); }
    } else put(out, cap, &p, "\nNo se pudo guardar.\n");
    return 0;
}
#else
int partitura_ia_orbe(const char *peticion, char *out, uint32_t cap) { (void)peticion; if (cap) out[0] = 0; return -1; }
#endif
