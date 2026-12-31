/* SOMA_1342_DETRAS: expresiones al azar con (?<=...) y (?<!...) en el motor de src/apps/web_regex.c, con ASan. Cada renglon de la entrada: banderas TAB expresion TAB texto (sin tabuladores); da todas
 * las coincidencias, y las que da el motor de repuesto (WRE_SOLO_PILA) si se compila asi. tests/test_regex_1342.py las compara con las de Node, si lo hay, y mira lo que tarda en un texto largo */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
void *kmalloc(size_t n) { return calloc(1, n ? n : 1); }
void kfree(void *p) { free(p); }
#include <stdint.h>
uint64_t web_now_ms(void) { return 0; } void web_yield(void) {}
#include "../src/apps/web_regex.c"
int main(void)
{
    static char l[200000];
    while (fgets(l, sizeof l, stdin)) {
        l[strcspn(l, "\n")] = 0; char *f = l, *p = strchr(l, '\t'), *t = p ? strchr(p + 1, '\t') : 0; if (!t) continue;
        *p++ = 0; *t++ = 0; int fl = WRE_G; for (; *f; f++) fl |= *f == 'i' ? WRE_I : *f == 'm' ? WRE_M : *f == 's' ? WRE_S : *f == 'u' ? WRE_U : 0;
        struct wa_arena ar; memset(&ar, 0, sizeof ar); char e[200]; struct wre *r = wre_compile(&ar, p, (uint32_t)strlen(p), fl, e, sizeof e); if (!r) { printf("ERR\n"); wa_free_all(&ar); continue; }
        int32_t c[2 * (WRE_MAXG + 1)]; uint32_t n = (uint32_t)strlen(t), i = 0; int k; while (i <= n && (k = wre_exec(r, t, n, i, c)) != 0) { if (k < 0) { printf("TOPE "); break; } for (int g = 0; g <= wre_ngroups(r); g++) printf("%d-%d%c", c[2 * g], c[2 * g + 1], g < wre_ngroups(r) ? ',' : ' '); i = (uint32_t)(c[1] > c[0] ? c[1] : c[1] + 1); while (i < n && ((unsigned char)t[i] & 0xC0) == 0x80) i++; }
        printf("\n"); wa_free_all(&ar);
    }
    return 0;
}
