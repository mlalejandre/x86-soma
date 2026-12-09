/* SOMA_599_PROGRAMADOR_GRANDE: el programador trabaja con programas de mas de 64 KB (antes el tope). Con un LLM falso que devuelve un
 * programa de Python de ~1,1 MB (30 000 lineas) y otro de SOMA-LANG de ~400 KB (3000 variables, 1500 funciones), el archivo se
 * escribe ENTERO; y al modificarlo, el programa entero va en el prompt. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "soma_test.h"
#include "host_stubs.h"
#include "lang.h"
#include "vm.h"
#include "coder_core.h"

static char *g_file; static uint32_t g_flen; static int g_has;
static int fs_read(const char *p, char *b, uint32_t max) { (void)p; if (!g_has) return -1; uint32_t n = g_flen < max ? g_flen : max; memcpy(b, g_file, n); return (int)n; }
static int fs_write(const char *p, const char *b, uint32_t len)
{
    if (strstr(p, "lecciones")) return (int)len;
    free(g_file); g_file = malloc(len + 1); memcpy(g_file, b, len); g_flen = len; g_file[len] = 0; g_has = 1; return (int)len;
}
static void nolog(const char *m) { (void)m; }
static char *g_resp; static uint32_t g_prompt_max;
static int fake_llm(const char *prompt, char *out, uint32_t max, uint32_t to)
{
    (void)to;
    uint32_t pl = (uint32_t)strlen(prompt); if (pl > g_prompt_max) g_prompt_max = pl;
    const char *r = strstr(prompt, "revisor") ? "OK" : g_resp;
    uint32_t n = (uint32_t)strlen(r); if (n >= max) return 0;
    memcpy(out, r, n + 1);
    return 1;
}
static int ok_check(const char *src, uint32_t n, char *out, uint32_t max) { (void)src; (void)n; snprintf(out, max, "OK\n"); return 0; }
static int ok_run(const char *src, uint32_t n, const char *in, char *out, uint32_t max) { (void)src; (void)n; (void)in; snprintf(out, max, "ok\n"); return 0; }

int main(void)
{
    /* Python: 30 000 lineas */
    uint32_t cap = 2u << 20; char *code = malloc(cap); uint32_t k = 0;
    k += (uint32_t)snprintf(code + k, cap - k, "```python\n");
    for (int i = 0; i < 15000; i++) k += (uint32_t)snprintf(code + k, cap - k, "def funcion_numero_%05d(a, b):\n    return a * %d + b  # comentario largo para ocupar\n", i, i);
    k += (uint32_t)snprintf(code + k, cap - k, "print(funcion_numero_00001(2, 3))\n```\n");
    g_resp = code;
    struct cc_env e; memset(&e, 0, sizeof e); struct cc_result R;
    e.llm = fake_llm; e.read = fs_read; e.write = fs_write; e.log = nolog; e.max_llm_calls = 3;
    e.lang = CC_LANG_PYTHON; e.check_src = ok_check; e.run_src = ok_run;
    cc_run(&e, "/workspace/grande.py", "un programa enorme en python", &R);
    uint32_t cuerpo = k - 10 - 4;                                     /* sin las vallas */
    CHECK(R.ok);
    CHECK(g_has && g_flen + 2 >= cuerpo && g_flen > (1u << 20));
    CHECK(g_has && strstr(g_file, "def funcion_numero_14999(a, b):") != 0 && strstr(g_file, "print(funcion_numero_00001(2, 3))") != 0);
    printf("  python: %u bytes escritos (antes el tope era 65536)\n", g_flen);
    /* modificarlo: el programa entero en el prompt */
    g_prompt_max = 0; e.force_new = 0;
    cc_run(&e, "/workspace/grande.py", "anade un comentario al principio", &R);
    CHECK(g_prompt_max > g_flen);
    printf("  modificar: prompt de %u bytes\n", g_prompt_max);
    /* SOMA-LANG: 3000 variables globales y 1500 funciones (antes 1024 y 512) */
    k = 0; k += (uint32_t)snprintf(code + k, cap - k, "```soma\n");
    for (int i = 0; i < 3000; i++) k += (uint32_t)snprintf(code + k, cap - k, "let v%d = %d;\n", i, i);
    for (int i = 0; i < 1500; i++) k += (uint32_t)snprintf(code + k, cap - k, "fn f%d(x) { return x + v%d; }\n", i, i);
    k += (uint32_t)snprintf(code + k, cap - k, "print(f1499(1));\n```\n");
    memset(&e, 0, sizeof e); e.llm = fake_llm; e.read = fs_read; e.write = fs_write; e.log = nolog; e.max_llm_calls = 3; e.force_new = 1;
    g_has = 0;
    cc_run(&e, "/workspace/grande.soma", "un programa enorme", &R);
    CHECK(g_has && strstr(g_file, "fn f1499(x)") != 0 && g_flen > 100000);
    { static uint8_t bc[8u << 20]; uint32_t bl = 0;
      CHECK(lang_compile(g_file, g_flen, bc, sizeof bc, &bl) == 0 && bl > 0); }
    printf("  soma-lang: %u bytes\n", g_flen);
    TEST_MAIN_END("coder_grande_599");
}
