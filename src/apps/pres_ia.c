/* SOMA_636_PRES_IA: crear una presentacion con una frase, en el nucleo. Un hilo hace el trabajo (la ventana y el agente nunca se
 * quedan esperando sin saber): entiende la frase (pres_ia_core.c), busca el contenido y la arma.
 * De donde sale el contenido, por orden:
 *   1. "a partir de <ruta>": ese archivo (.md o .txt; lo de dentro solo se trata como texto);
 *   2. "este documento": el abierto en el Procesador de textos (en Markdown);
 *   3. el modelo de lenguaje (Ajustes > Inteligencia artificial) escribe el guion;
 *   4. sin modelo: el articulo de la Wikipedia local sobre el tema, si esta descargada;
 *   5. si nada de eso: un esqueleto ordenado para rellenar (y lo dice).
 * La deja abierta en la ventana, la guarda en Documentos y, si se pide, la exporta a PDF o PowerPoint o la empieza a presentar. */
#include <stdint.h>
#include <stddef.h>
#include "pres.h"
#include "pres_ia.h"
#include "pres_ia_core.h"
#include "mem.h"
#include "thread.h"
#include "console.h"
#include "gui.h"
#include "idt.h"
#include "../lang/soma_str.h"
#include "../agent/llm.h"

extern int wiki_disponible(void);
extern uint32_t wiki_texto(const char *titulo, char *out, uint32_t cap, char *tit_real, uint32_t tcap);
extern int doc_actual(void);
extern char *doc_markdown(int i, uint32_t *n);
extern int gui_is_running(void);

static struct { volatile int estado, vez; char frase[600]; char fase[96]; char res[400]; } IA;   /* estado: 0 nada, 1 en marcha, 2 hecho, 3 no se pudo */
static void fase(const char *f) { uint32_t p = 0; IA.fase[0] = 0; soma_str_put(IA.fase, sizeof IA.fase, &p, f); gui_despierta(); }
static void res(const char *a, const char *b) { uint32_t p = 0; IA.res[0] = 0; soma_str_put(IA.res, sizeof IA.res, &p, a); if (b) soma_str_put(IA.res, sizeof IA.res, &p, b); }

static void hilo(void *arg)
{
    (void)arg;
    struct pr_ia_pide q; pr_ia_entiende(IA.frase, &q);
    if (!q.tema[0] && !q.fuente[0] && !q.del_documento) {                 /* "hazme una presentacion": de que? la frase entera */
        uint32_t p = 0; soma_str_put(q.tema, sizeof q.tema, &p, IA.frase);
    }
    struct pr_pres *n = (struct pr_pres *)kmalloc(sizeof *n);
    if (!n) { res("Sin memoria.", 0); IA.estado = 3; IA.vez++; return; }
    const char *origen = 0; int hecho = 0;
    /* 1. un archivo */
    if (q.fuente[0]) {
        fase("Leyendo el archivo\xe2\x80\xa6");
        uint32_t len = 0; uint8_t *d = pres_lee_archivo(q.fuente, 4u << 20, &len);
        if (d) { if (pr_ia_markdown((const char *)d, &q, n) == 0) { hecho = 1; origen = "del archivo"; } kfree(d); }
        if (!hecho) { res("No he podido leer ", q.fuente); IA.estado = 3; IA.vez++; kfree(n); return; }
    }
    /* 2. el documento abierto */
    if (!hecho && q.del_documento) {
        int k = doc_actual(); uint32_t len = 0; char *md = k >= 0 ? doc_markdown(k, &len) : 0;
        if (md) { fase("Leyendo el documento\xe2\x80\xa6"); if (pr_ia_markdown(md, &q, n) == 0) { hecho = 1; origen = "del documento abierto"; } kfree(md); }
        if (!hecho) { res("No hay ning\xc3\xban documento abierto en el Procesador de textos.", 0); IA.estado = 3; IA.vez++; kfree(n); return; }
    }
    /* 3. el modelo de lenguaje */
    if (!hecho) {
        fase("El modelo de IA escribe el guion\xe2\x80\xa6");
        char *sys = (char *)kmalloc(4096), *usr = (char *)kmalloc(1024), *r = (char *)kmalloc(64u * 1024u);
        if (sys && usr && r) {
            pr_ia_prompt(&q, sys, 4096, usr, 1024); r[0] = 0;
            llm_trace_tag("presentacion");
            if (llm_chat_texto(sys, usr, 5000, r, 64u * 1024u, 300000u) == 1 && pr_ia_markdown(r, &q, n) == 0) { hecho = 1; origen = "del guion del modelo de IA"; }
        }
        if (sys) kfree(sys);
        if (usr) kfree(usr);
        if (r) kfree(r);
    }
    /* 4. la Wikipedia local */
    if (!hecho && q.tema[0] && wiki_disponible()) {
        fase("Busco el tema en la Wikipedia\xe2\x80\xa6");
        uint32_t cap = 256u * 1024u; char *t = (char *)kmalloc(cap); char tit[160];
        if (t && wiki_texto(q.tema, t, cap, tit, sizeof tit) > 200) {
            if (!q.n) q.n = 10;
            if (pr_ia_markdown(t, &q, n) == 0) { hecho = 1; origen = "de la Wikipedia"; }
        }
        if (t) kfree(t);
    }
    /* 5. un esqueleto */
    if (!hecho) { pr_ia_esqueleto(&q, n); hecho = 1; origen = 0; }
    fase("La monto\xe2\x80\xa6");
    struct pr_pres *P = pres_actual();
    if (!P) { kfree(n); res("Sin memoria.", 0); IA.estado = 3; IA.vez++; return; }
    *P = *n; kfree(n); pres_tocada();
    char u[PR_RUTA]; int g = pres_guarda(0, u, sizeof u);
    char extra[200]; extra[0] = 0; uint32_t e = 0;
    if (q.pdf) { char u2[PR_RUTA], er[96]; fase("Exporto a PDF\xe2\x80\xa6"); if (pres_pdf(0, u2, sizeof u2, er, sizeof er) == 0) { soma_str_put(extra, sizeof extra, &e, " Y en PDF: "); soma_str_put(extra, sizeof extra, &e, u2); soma_str_put(extra, sizeof extra, &e, "."); } }
    if (q.pptx) { char u2[PR_RUTA], er[96]; fase("Exporto a PowerPoint\xe2\x80\xa6"); if (pres_exporta_pptx(0, u2, sizeof u2, er, sizeof er) == 0) { soma_str_put(extra, sizeof extra, &e, " Y en PowerPoint: "); soma_str_put(extra, sizeof extra, &e, u2); soma_str_put(extra, sizeof extra, &e, "."); } }
    if (gui_is_running()) { gui_open_presenta(); if (q.presentar) pres_presentar(0); }
    uint32_t p = 0; IA.res[0] = 0;
    soma_str_put(IA.res, sizeof IA.res, &p, "He preparado \xc2\xab"); soma_str_put(IA.res, sizeof IA.res, &p, P->nombre); soma_str_put(IA.res, sizeof IA.res, &p, "\xc2\xbb: ");
    soma_str_put_dec(IA.res, sizeof IA.res, &p, P->n); soma_str_put(IA.res, sizeof IA.res, &p, " diapositivas con el tema "); soma_str_put(IA.res, sizeof IA.res, &p, pr_tema(P->tema)->nombre);
    if (origen) { soma_str_put(IA.res, sizeof IA.res, &p, ", a partir "); soma_str_put(IA.res, sizeof IA.res, &p, origen); soma_str_put(IA.res, sizeof IA.res, &p, "."); }
    else soma_str_put(IA.res, sizeof IA.res, &p, ". Es un esqueleto para rellenar: no hay modelo de IA configurado ni la Wikipedia descargada (Ajustes > Inteligencia artificial).");
    soma_str_put(IA.res, sizeof IA.res, &p, g == 0 ? " Guardada en " : " No se pudo guardar."); if (g == 0) { soma_str_put(IA.res, sizeof IA.res, &p, u); soma_str_put(IA.res, sizeof IA.res, &p, "."); }
    soma_str_put(IA.res, sizeof IA.res, &p, extra);
    char l[480]; uint32_t w = 0; soma_str_put(l, sizeof l, &w, "[PRESENTA] automatica: "); soma_str_put(l, sizeof l, &w, IA.res); soma_str_put(l, sizeof l, &w, "\n"); kprint(l);
    IA.estado = 2; IA.vez++; gui_despierta();
}
int pres_ia_quiere(const char *frase) { struct pr_ia_pide q; return pr_ia_entiende(frase, &q); }
int pres_ia_lanza(const char *frase)
{
    if (IA.estado == 1) return -1;
    uint32_t p = 0; IA.frase[0] = 0; soma_str_put(IA.frase, sizeof IA.frase, &p, frase);
    IA.estado = 1; fase("Entiendo lo que pides\xe2\x80\xa6"); IA.res[0] = 0;
    if (!thread_create("presenta-ia", hilo, 0)) { IA.estado = 3; res("No se pudo empezar.", 0); return -1; }
    return 0;
}
int pres_ia_vez(void) { return IA.vez; }
int pres_ia_estado(const char **f, const char **r) { if (f) *f = IA.fase; if (r) *r = IA.res; return IA.estado; }
int pres_ia_orbe(const char *frase, char *out, uint32_t cap)
{
    uint32_t p = 0; if (cap) out[0] = 0;
    if (pres_ia_lanza(frase) != 0) { soma_str_put(out, cap, &p, "Ya estoy preparando otra presentaci\xc3\xb3n."); return -1; }
    uint64_t t0 = timer_get_uptime_ms();
    while (IA.estado == 1 && timer_get_uptime_ms() - t0 < 10u * 60u * 1000u) thread_sleep(100);
    soma_str_put(out, cap, &p, IA.estado == 1 ? "La presentaci\xc3\xb3n sigue prepar\xc3\xa1ndose: te aviso en su ventana." : IA.res);
    return IA.estado == 2 ? 0 : -1;
}
