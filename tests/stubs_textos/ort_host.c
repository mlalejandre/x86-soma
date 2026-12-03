/* SOMA_454_ORTOGRAFIA: el diccionario del sistema en las pruebas del anfitrion: se lee de third_party/ortografia_es (sin .incbin).
 * Solo si la prueba lo pide (g_ort_host_on = 1): las pruebas antiguas del procesador de textos siguen sin subrayados. */
#include <stdio.h>
#include <stdlib.h>
#include "ortografia_sis.h"
char *vfs_read_alloc(const char *name, uint32_t *len);
int vfs_write(const char *name, const char *data, uint32_t len);
int g_ort_host_on;
static struct or_dic *g_dic; static uint32_t g_gen = 1;
static char *lee(const char *p, uint32_t *n)
{
    FILE *f = fopen(p, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long k = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = (char *)malloc((size_t)k + 1); if (!b || fread(b, 1, (size_t)k, f) != (size_t)k) { fclose(f); free(b); return 0; }
    fclose(f); *n = (uint32_t)k; return b;
}
struct or_dic *ort_sistema(void)
{
    if (!g_ort_host_on) return 0;
    if (!g_dic) {
        uint32_t na, nd; char *a = lee("third_party/ortografia_es/es.aff", &na), *d = lee("third_party/ortografia_es/es.dic", &nd);
        if (a && d) g_dic = or_carga(a, na, d, nd);
        free(a); free(d);
        uint32_t n = 0; char *b = vfs_read_alloc(ORT_PERSONAL, &n);
        if (b && g_dic) { for (uint32_t i = 0; i < n;) { uint32_t s = i; while (i < n && b[i] != '\n') i++; if (i > s) or_anade(g_dic, b + s, i - s); if (i < n) i++; } }
        free(b);
    }
    return g_dic;
}
static void guarda(void) { static char o[65536]; uint32_t n = or_personales(g_dic, o, sizeof o); vfs_write(ORT_PERSONAL, o, n); }
int ort_anade_personal(const char *w, uint32_t n) { if (!ort_sistema() || !or_anade(g_dic, w, n)) return 0; guarda(); g_gen++; return 1; }
int ort_quita_personal(const char *w, uint32_t n) { if (!ort_sistema() || !or_quita(g_dic, w, n)) return 0; guarda(); g_gen++; return 1; }
uint32_t ort_generacion(void) { return g_gen; }
