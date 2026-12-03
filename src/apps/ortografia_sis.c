/* SOMA_454_ORTOGRAFIA: el diccionario del sistema (ver ortografia_sis.h). Los dos archivos del diccionario es_ES de LibreOffice
 * (third_party/ortografia_es, MPL 1.1) van incrustados con .incbin (la ruta es relativa a la raiz del proyecto, desde donde corre
 * make); se leen una vez (unos 30 ms) y quedan en memoria (unos 3 MiB). */
#include "ortografia_sis.h"
#include "fs.h"
#include "mem.h"
__asm__(".section .rodata\n"
        ".balign 4\n"
        ".globl ort_aff_ini\n.globl ort_aff_fin\n.globl ort_dic_ini\n.globl ort_dic_fin\n"
        "ort_aff_ini:\n"
        ".incbin \"third_party/ortografia_es/es.aff\"\n"
        "ort_aff_fin:\n"
        ".balign 4\n"
        "ort_dic_ini:\n"
        ".incbin \"third_party/ortografia_es/es.dic\"\n"
        "ort_dic_fin:\n"
        ".byte 0\n"
        ".previous\n");
extern const char ort_aff_ini[], ort_aff_fin[], ort_dic_ini[], ort_dic_fin[];

static struct or_dic *g_dic; static int g_intentado; static uint32_t g_gen = 1;
static void lee_personal(void)
{
    uint32_t n = 0; char *b = vfs_read_alloc(ORT_PERSONAL, &n);
    if (!b) return;
    for (uint32_t i = 0; i < n;) {
        uint32_t a = i; while (i < n && b[i] != '\n' && b[i] != '\r') i++;
        if (i > a) (void)or_anade(g_dic, b + a, i - a);
        while (i < n && (b[i] == '\n' || b[i] == '\r')) i++;
    }
    kfree(b);
}
static void guarda_personal(void)
{
    uint32_t cap = 256u * 1024u; char *o = (char *)kmalloc(cap);
    if (!o) return;
    uint32_t n = or_personales(g_dic, o, cap);
    (void)vfs_write(ORT_PERSONAL, o, n);
    kfree(o);
}
struct or_dic *ort_sistema(void)
{
    if (!g_dic && !g_intentado) {
        g_intentado = 1;
        g_dic = or_carga(ort_aff_ini, (uint32_t)(ort_aff_fin - ort_aff_ini), ort_dic_ini, (uint32_t)(ort_dic_fin - ort_dic_ini));
        if (g_dic) lee_personal();
    }
    return g_dic;
}
int ort_anade_personal(const char *w, uint32_t n) { if (!ort_sistema() || !or_anade(g_dic, w, n)) return 0; guarda_personal(); g_gen++; return 1; }
int ort_quita_personal(const char *w, uint32_t n) { if (!ort_sistema() || !or_quita(g_dic, w, n)) return 0; guarda_personal(); g_gen++; return 1; }
uint32_t ort_generacion(void) { return g_gen; }
