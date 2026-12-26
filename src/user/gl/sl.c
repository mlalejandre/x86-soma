/* SOMA_1136_WEBGL: compilador de GLSL ES 1.00 y 3.00 (lo de WebGL 1 y 2). Se parte en sl_pp.inc (texto y preprocesador), sl_an.inc (arbol y
 * tipos) y sl_cg.inc (operaciones y registros); las operaciones las ejecuta vm.inc. No entiende de pantallas: eso es de gl.c. */
#include "sl.h"
#include "cad.h"
void *kmalloc(size_t n);
void kfree(void *p);
#include "sl_pp.inc"
#include "sl_an.inc"
#include "sl_cg.inc"
static void genera(struct sl *S, struct gn *glob)
{
    struct cg *g = (struct cg *)kmalloc(sizeof *g); struct sl_prog *P = S->P; if (!g) { S->mal = 2; return; } memset(g, 0, sizeof *g); S->g = g;
    g->cab = (int *)kmalloc(NCAB * 4); if (!g->cab) { S->mal = 2; goto fin; } memset(g->cab, 0xFF, NCAB * 4);
    g->cte0 = cte(S, 0); g->cte1 = ctf(S, 1); g->todo = cte(S, 0xFFFFFFFFu); g->cm = g->todo; g->mata = g->cte0;
    static int nada; g->f.ret = &nada; nada = g->cte0;
    struct va *esp[8] = { 0 }, *outs[64]; int no = 0;
    for (struct sim *s = S->amb; s; s = s->ant) if (s->v) { struct va *v = s->v; if (v->cal == Q_SAL || v->cal == Q_ESP) nace(S, v); if (v->cal == Q_SAL && no < 64) outs[no++] = v; if (v->cal == Q_ESP) esp[v->esp - ES_POS] = v; }
    for (struct gn *q = glob; q && !S->mal; q = q->sig) sent(S, q);
    struct gn *lla = nn(S, N_LLAMA, S->main->t, 0); lla->f = S->main; int o[4]; llama(S, lla, o); if (S->mal) goto fin;
    /* salidas: las que van al otro sombreador, y las de la norma */
    { int n = P->frag ? 0 : P->tsal, *sal = enteros(S, n + 64), k = n; for (int i = 0; i < n + 64; i++) sal[i] = -1;
      if (!P->frag) {
          for (int i = 0; i < no; i++) for (int c = 0; c < outs[i]->tam; c++) sal[outs[i]->slot + c] = outs[i]->b[c];
          for (int c = 0; c < 4; c++) sal[k + c] = esp[ES_POS - ES_POS]->b[c]; sal[k + 4] = esp[ES_TAM - ES_POS]->escrito ? esp[ES_TAM - ES_POS]->b[0] : -1;
      } else {
          struct va *co = esp[ES_COLOR - ES_POS], *da = esp[ES_DATA - ES_POS], *pr = esp[ES_PROF - ES_POS]; P->ncolor = 0; for (int i = 0; i < 8; i++) P->tcolor[i] = SB_FLOAT;
          if (co && co->escrito && da && da->escrito) falla(S, 0, "gl_FragColor", "cannot use both gl_FragData and gl_FragColor");
          if (co && co->escrito) { for (int c = 0; c < 4; c++) sal[k + c] = co->b[c]; P->ncolor = 1; P->usa_data = 0; P->reparte = (S->ext & SLX_DBUF) != 0; }
          else if (da && da->escrito) { P->ncolor = da->t.n; P->usa_data = 1; for (int c = 0; c < da->t.n * 4 && c < 32; c++) sal[k + c] = da->b[c]; }
          for (int i = 0; i < no; i++) {
              struct sl_var *q = &P->sal[outs[i]->idx]; int loc = q->loc; if (loc < 0) { if (no > 1) { falla(S, outs[i]->lin, q->nom, "must explicitly specify all locations when using multiple fragment outputs"); break; } loc = 0; }
              int m = q->t.n ? q->t.n : 1; q->loc = loc; if (loc + m > 8) { falla(S, outs[i]->lin, q->nom, "output location must be < MAX_DRAW_BUFFERS"); break; }
              for (int e = 0; e < m; e++) { if (sal[k + (loc + e) * 4] >= 0) falla(S, outs[i]->lin, q->nom, "conflicting output locations"); P->tcolor[loc + e] = q->t.b; for (int c = 0; c < 4; c++) sal[k + (loc + e) * 4 + c] = c < q->t.r ? outs[i]->b[e * q->t.r + c] : c == 3 ? q->t.b == SB_FLOAT ? g->cte1 : cte(S, 1) : g->cte0; if (loc + e + 1 > P->ncolor) P->ncolor = loc + e + 1; }
          }
          if (pr && pr->escrito) sal[k + 32] = pr->b[0]; if (g->mata != g->cte0) sal[k + 33] = g->mata;
      }
      if (S->mal) goto fin;
      termina(S, sal, n + 64); if (S->mal) goto fin;
      P->rs = (uint16_t *)kmalloc((size_t)(n + 1) * 2); if (!P->rs) { S->mal = 2; goto fin; } for (int i = 0; i < n; i++) P->rs[i] = sal[i] < 0 ? 0xFFFF : (uint16_t)sal[i];
      if (!P->frag) { for (int c = 0; c < 4; c++) P->rpos[c] = sal[k + c]; P->rtam = sal[k + 4]; } else { for (int i = 0; i < 32; i++) P->rcolor[i / 4][i % 4] = sal[k + i]; P->rprof = sal[k + 32]; P->rmata = sal[k + 33]; }
      for (int i = 0; i < SI_NUM; i++) P->esp[i] = -1; uint32_t w = 0; for (uint32_t i = 0; i < P->nre; i++) { if (P->re[i].slot >= 1000) P->esp[P->re[i].slot - 1000] = P->re[i].reg; else P->re[w++] = P->re[i]; } P->nre = w; }
fin:
    if (g->v) kfree(g->v); if (g->i) kfree(g->i); if (g->ax) kfree(g->ax); if (g->w) kfree(g->w); if (g->cs) kfree(g->cs); if (g->cab) kfree(g->cab); kfree(g); S->g = 0;
}
struct sl_prog *sl_compila(const char *src, uint32_t n, int frag, int gl2, uint32_t ext)
{
    struct sl *S = (struct sl *)kmalloc(sizeof *S); struct sl_prog *P = (struct sl_prog *)kmalloc(sizeof *P); if (!S || !P) { if (S) kfree(S); if (P) kfree(P); return 0; }
    memset(S, 0, sizeof *S); memset(P, 0, sizeof *P); P->refs = 1; P->frag = frag; P->rtam = P->rprof = P->rmata = -1; S->P = P; S->src = src; S->n = n; S->gl2 = gl2; S->disp = gl2 ? 0 : ext;
    mac_num(S, "GL_ES", 1); mac_num(S, "__VERSION__", 100); mac_num(S, "__LINE__", 0); idde(S, "__LINE__", 8)->m = 0; mac_num(S, "__FILE__", 0); mac_num(S, "GL_FRAGMENT_PRECISION_HIGH", 1); for (unsigned i = 0; i < sizeof EXTS / sizeof *EXTS; i++) if (S->disp & EXTS[i].b) mac_num(S, EXTS[i].n, 1);
    preprocesa(S); P->version = S->ver; struct gn *g = 0; if (!S->mal) g = analiza(S); if (!S->mal) genera(S, g);
    if (S->mal) { P->err = 1; if (S->mal == 2 && !P->nlog) lg(P, "ERROR: out of memory\n"); }
    if (S->cru.v) kfree(S->cru.v); if (S->tok.v) kfree(S->tok.v); while (S->ar) { struct trozo *t = S->ar; S->ar = t->sig; kfree(t); } kfree(S); return P;
}
void sl_libera(struct sl_prog *P)
{
    if (!P || --P->refs > 0) return; void *v[] = { P->uni, P->ent, P->sal, P->mb, P->bl, P->pre, P->cod, P->aux, P->cte, P->ru, P->re, P->rs }; for (unsigned i = 0; i < sizeof v / sizeof *v; i++) if (v[i]) kfree(v[i]);
    for (int i = 0; i < P->nst; i++) if (P->st[i].c) kfree(P->st[i].c); if (P->st) kfree(P->st); kfree(P);
}
