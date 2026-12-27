/* SOMA_1218_PC_ASPECTO: ver pc_suelta.h. El trabajo lo hace el motor de copias de SOMA (fop.h): carpetas enteras, por trozos y sin dejar nada a medias; si ya
 * hay algo con ese nombre, se quedan los dos. */
#include "pc_suelta.h"
#include "pc_comparte.h"
#include "fop.h"
#include "fop_soma.h"
#include "unidades.h"
#include "mem.h"
#include "thread.h"

#define MAX_F 256
struct trabajo { const char *madre, *carpeta, *uno, *varios; struct fop_ops o; struct fop_trabajo t; const char *f[MAX_F]; void (*fin)(const char *, int); char msg[200]; char r[]; };
static volatile int g_en;
static int ambos(struct fop_trabajo *t, const char *ruta, int es_dir) { (void)t; (void)ruta; (void)es_dir; return FOP_D_AMBOS | FOP_D_TODOS; }
static void cat(char *d, const char *s, uint32_t cap) { uint32_t n = 0; while (d[n]) n++; while (*s && n + 1 < cap) d[n++] = *s++; d[n] = 0; }
static void num(char *d, uint32_t v, uint32_t cap) { char b[12]; int i = 11; b[i] = 0; do b[--i] = (char)('0' + v % 10); while (v /= 10); cat(d, b + i, cap); }
static void hilo(void *a)
{
    struct trabajo *j = (struct trabajo *)a; int mal = 0;
    (void)unid_mkdir(j->madre, 0); (void)unid_mkdir(j->carpeta, 0);
    if (fop_soma_abre(&j->o)) { mal = 1; cat(j->msg, "No hay memoria para copiar.", sizeof j->msg); }
    else {
        j->t.o = &j->o; j->t.modo = FOP_COPIAR; j->t.fuentes = j->f; j->t.destino = j->carpeta; j->t.pregunta = ambos; int r = fop_haz(&j->t);
        if (r) { mal = 1; cat(j->msg, j->t.error[0] ? j->t.error : "No se pudo copiar.", sizeof j->msg); }
        else { num(j->msg, j->t.arch_hechos, sizeof j->msg); cat(j->msg, j->t.arch_hechos == 1 ? j->uno : j->varios, sizeof j->msg); }
        fop_soma_cierra(&j->o);
    }
    j->fin(j->msg, mal); kfree(j); __atomic_store_n(&g_en, 0, __ATOMIC_RELEASE);
}
int pcx_recibe(const char *rutas, uint32_t n, void (*fin)(const char *, int)) { return pcx_recibe_en(rutas, n, "/usuario/SOMA PC", PCS_CARPETA, " archivo copiado. DOS lo ve en S:", " archivos copiados. DOS los ve en S:", fin); }
int pcx_recibe_en(const char *rutas, uint32_t n, const char *madre, const char *carpeta, const char *uno, const char *varios, void (*fin)(const char *, int))
{
    if (!rutas || !n || __atomic_exchange_n(&g_en, 1, __ATOMIC_ACQ_REL)) return -1;
    struct trabajo *j = (struct trabajo *)kmalloc(sizeof *j + n + 1); if (!j) { g_en = 0; return -1; }
    memset(j, 0, sizeof *j); memcpy(j->r, rutas, n); j->r[n] = 0; j->fin = fin; j->madre = madre; j->carpeta = carpeta; j->uno = uno; j->varios = varios;
    for (uint32_t i = 0; i < n && j->t.nf < MAX_F; ) { j->f[j->t.nf++] = j->r + i; while (i < n && j->r[i] != '\n') i++; if (i < n) j->r[i++] = 0; }
    while (j->t.nf && !*j->f[j->t.nf - 1]) j->t.nf--;
    if (!j->t.nf || !thread_create("somapc-copia", hilo, j)) { kfree(j); g_en = 0; return -1; }
    return 0;
}
