/* SOMA_566_PROGRAMADOR_PEQUENOS: lo que un modelo pequeno escribe con naturalidad y antes no compilaba, y los mensajes de error
 * que dicen que se esperaba. Se compila como test_lang_264.c. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "soma_test.h"
#include "host_stubs.h"
#include "lang.h"
#include "vm.h"

static struct soma_vm g_vm;
static uint8_t *g_bc;

static int run_prog(const char *src)
{
    uint32_t bl = 0;
    host_out_reset();
    if (lang_compile(src, (uint32_t)strlen(src), g_bc, LANG_BC_MAX, &bl) != 0) return -100;
    vm_init(&g_vm);
    int rc = vm_run(&g_vm, g_bc, bl);
    vm_release(&g_vm);
    return rc;
}
#define EXPECT_OUT(src, expected) do { int _rc = run_prog(src); CHECK_EQ_INT(_rc, 0); CHECK_STR(host_out(), expected); } while (0)
#define EXPECT_ERR(src, frag) do { int _rc = run_prog(src); CHECK_EQ_INT(_rc, -100); CHECK(strstr(lang_get_last_error_msg(), frag) != 0); } while (0)

static void comas_finales(void)
{
    EXPECT_OUT("let a = [1, 2, 3,]; print(a.len()); print(a[2]);", "3\n3\n");
    EXPECT_OUT("let a = [\n  [1, 2],\n  [3, 4],\n]; print(a[1][0]);", "3\n");
    EXPECT_OUT("let t = {x: 5, y: 6,}; print(t.y);", "6\n");
    EXPECT_OUT("fn f(a, b) { return a * 10 + b; } print(f(4, 2,));", "42\n");
    EXPECT_OUT("fn f(a, b,) { return a - b; } print(f(9, 2));", "7\n");
    EXPECT_OUT("print(max(3, 8,));", "8\n");
    EXPECT_OUT("let p = add(1, 2); fn add(a, b) { return a + b; } print(p);", "3\n");
}

static void push_varios(void)
{
    EXPECT_OUT("let p = []; p.push(1640, 260, 120); print(p.len()); print(p[0]); print(p[2]);", "3\n1640\n120\n");
    EXPECT_OUT("let p = []; push(p, 7, 8,); print(p.len()); print(p[1]);", "2\n8\n");
    EXPECT_OUT("let p = []; p.push([1, 2], [3, 4]); print(p[1][1]);", "4\n");
    EXPECT_OUT("let p = []; p.push(1); p.push(2,); print(p.len());", "2\n");
    EXPECT_OUT("let p = []; p.push(f(1, 2), f(3, 4)); fn f(a, b) { return a + b; } print(p[1]);", "7\n");
    /* lo de siempre sigue igual */
    EXPECT_OUT("let p = []; let i = 0; while (i < 5) { p.push(i * i); i += 1; } print(p[4]);", "16\n");
}

static void mensajes(void)
{
    EXPECT_ERR("let s = \"abc\".sub(0, 1, 2);", "Sobran argumentos");
    EXPECT_ERR("let s = \"abc\".sub(0);", "Faltan argumentos");
    EXPECT_ERR("fn f(a, b) { return a; } let x = f(1);", "pide 2 y recibe 1");
    EXPECT_ERR("let x = abs(1 2);", "Se esperaba ')'");
}

int main(void)
{
    g_bc = malloc(LANG_BC_MAX);
    lang_init();
    comas_finales();
    push_varios();
    mensajes();
    free(g_bc);
    TEST_MAIN_END("lang_566");
}
