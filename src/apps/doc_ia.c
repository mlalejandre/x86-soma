/* SOMA_368_DOCUMENTOS: ver doc_ia.h. El texto lo copia la ventana (en su hilo): el hilo de la IA no toca el documento. */
#include <stdint.h>
#include <stddef.h>
#include "doc_ia.h"
#ifndef WEB_HOST_TEST
#include "mem.h"
#include "thread.h"
#include "llm.h"
#include "inv_tema.h"
#endif

#define IA_ORDEN 1200
#define IA_TXT   (48u * 1024u)
#define IA_RESP  (64u * 1024u)
static volatile int g_estado, g_hilo, g_es_resp;
static volatile uint32_t g_ver = 1;
static char *g_texto = (char *)"";
#ifndef WEB_HOST_TEST
static char g_orden[IA_ORDEN], *g_txt, *g_ctx, *g_resp;
static int g_es_sel;
static const char SYS[] =
    "Eres el asistente del procesador de textos de SOMA. Te paso un texto del documento de la persona y lo que quiere que hagas con \303\251l. "
    "Escribe siempre en el idioma del texto (o en el que te pidan si es una traducci\303\263n).\n"
    "- Si te piden escribir, corregir, resumir, reescribir, traducir, continuar o dar formato, devuelve SOLO el texto resultante, listo para "
    "el documento, en Markdown sencillo: # T\303\255tulo, ## Subt\303\255tulo, - para vi\303\261etas, 1. para listas numeradas, > para citas, **negrita**, "
    "*cursiva*, una l\303\255nea en blanco entre p\303\241rrafos. Sin explicaciones antes ni despu\303\251s, sin vallas de c\303\263digo y sin inventar datos.\n"
    "- Al corregir, conserva el sentido y el formato; arregla ortograf\303\255a, tildes, puntuaci\303\263n y concordancia.\n"
    "- Si lo que te hacen es una PREGUNTA sobre el texto (y no piden un texto nuevo), empieza la contestaci\303\263n con RESPUESTA: y contesta breve.";

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) ++n; return n; }
static void cpy(char *d, uint32_t cap, const char *s) { uint32_t i = 0; while (s && s[i] && i + 1 < cap) { d[i] = s[i]; ++i; } if (cap) d[i] = 0; }
#endif
static char baja(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
static int empieza_ci(const char *s, const char *p) { while (*p) { if (baja(*s) != *p) return 0; ++s; ++p; } return 1; }

char *doc_ia_limpia(char *r, int *es_resp)
{
    *es_resp = 0;
    while (*r == ' ' || *r == '\n' || *r == '\r') ++r;
    if (empieza_ci(r, "respuesta:")) { *es_resp = 1; r += 10; while (*r == ' ' || *r == '\n') ++r; }
    /* "Aqui tienes el texto corregido:" y similares en la primera linea */
    if (!*es_resp) {
        static const char *const CORT[] = { "aqu\303\255 tienes", "aqui tienes", "claro", "por supuesto", "este es el texto", "texto corregido:", "here is", "sure" };
        for (int k = 0; k < 8; ++k) if (empieza_ci(r, CORT[k])) {
            char *fin = r; while (*fin && *fin != '\n') ++fin;
            if (fin > r && (fin[-1] == ':' || (fin - r < 60 && *fin))) { r = *fin ? fin + 1 : fin; while (*r == '\n' || *r == ' ') ++r; }
            break;
        }
    }
    /* fuera las vallas ``` (las lineas que solo son la valla) */
    char *w = r;
    for (char *l = r; *l; ) {
        char *fin = l; while (*fin && *fin != '\n') ++fin;
        char *q = l; while (*q == ' ') ++q;
        int valla = q[0] == '`' && q[1] == '`' && q[2] == '`';
        if (!valla) { while (l < fin) *w++ = *l++; if (*fin) *w++ = '\n'; }
        l = *fin ? fin + 1 : fin;
    }
    *w = 0;
    while (w > r && (w[-1] == '\n' || w[-1] == ' ' || w[-1] == '\r')) *--w = 0;
    return r;
}

#ifndef WEB_HOST_TEST
static void hilo(void *a)
{
    (void)a;
    uint32_t cap = IA_TXT + IA_ORDEN + 4096;
    char *pr = (char *)kmalloc(cap), *r = (char *)kmalloc(IA_RESP);
    if (!pr || !r) { if (pr) kfree(pr); if (r) kfree(r); g_texto = (char *)"Sin memoria para preguntar a la IA."; g_estado = DIA_ERROR; ++g_ver; g_hilo = 0; return; }
    uint32_t p = 0; const char *s;
#define PON(z) for (s = (z); s && *s && p + 1 < cap; ) pr[p++] = *s++
    if (g_ctx && g_ctx[0]) { PON("Contexto (el principio del documento, para que sepas de qu\303\251 va):\n"); PON(g_ctx); PON("\n\n"); }
    PON(g_es_sel ? "El texto elegido por la persona:\n" : "El documento:\n");
    PON(g_txt); PON("\n\nLo que quiere: "); PON(g_orden);
#undef PON
    pr[p] = 0; r[0] = 0;
    llm_trace_tag("documento");
    int ok = llm_chat_ex(SYS, pr, 0, 0, 3000, r, IA_RESP, 300000u);
    kfree(pr);
    if (ok == 1 && it_sin_razonamiento(r) == 0) ok = 0;
    if (ok != 1) cpy(r, IA_RESP, llm_last_error[0] ? llm_last_error : "El modelo de lenguaje no ha contestado (mira Ajustes > Inteligencia artificial).");
    g_resp = r;
    int er = 0; char *t = ok == 1 ? doc_ia_limpia(r, &er) : r;
    if (ok == 1 && !t[0]) { cpy(r, IA_RESP, "El modelo ha devuelto una respuesta vac\303\255a."); t = r; ok = 0; }
    g_texto = t; g_es_resp = er;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    g_estado = ok == 1 ? DIA_LISTA : DIA_ERROR;
    ++g_ver; g_hilo = 0;
}
int doc_ia_pide(const char *orden, const char *texto, int es_sel, const char *contexto)
{
    if (g_estado == DIA_PENSANDO || __atomic_exchange_n(&g_hilo, 1, __ATOMIC_ACQ_REL)) return -1;
    if (!g_txt) g_txt = (char *)kmalloc(IA_TXT);
    if (!g_ctx) g_ctx = (char *)kmalloc(4096);
    if (!g_txt || !g_ctx) { g_hilo = 0; return -1; }
    cpy(g_orden, sizeof g_orden, orden); cpy(g_txt, IA_TXT, texto); cpy(g_ctx, 4096, contexto ? contexto : "");
    if (sl(texto) >= IA_TXT - 1) { uint32_t k = IA_TXT - 40; while (k && ((uint8_t)g_txt[k] & 0xC0) == 0x80) --k; cpy(g_txt + k, 40, "\n[\342\200\246 sigue]"); }
    g_es_sel = es_sel; g_texto = (char *)""; g_es_resp = 0;
    if (g_resp) { kfree(g_resp); g_resp = 0; }
    g_estado = DIA_PENSANDO; ++g_ver;
    if (!thread_create("doc-ia", hilo, 0)) { g_estado = DIA_NADA; g_hilo = 0; return -1; }
    return 0;
}
#endif
int doc_ia_estado(void) { return g_estado; }
const char *doc_ia_texto(void) { return g_estado == DIA_LISTA || g_estado == DIA_ERROR ? g_texto : ""; }
int doc_ia_es_respuesta(void) { return g_estado == DIA_LISTA && g_es_resp; }
void doc_ia_olvida(void) { if (g_estado != DIA_PENSANDO) { g_estado = DIA_NADA; ++g_ver; } }
uint32_t doc_ia_version(void) { return g_ver; }
