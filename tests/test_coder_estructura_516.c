/* SOMA_516_PROGRAMADOR: pruebas de coder_estructura.c (reparar llaves, parentesis y comillas del codigo de los modelos pequenos).
 * 1) casos sueltos (SOMA-LANG, C, JS): lo que se arregla, lo que NO se toca, y el diagnostico en palabras;
 * 2) estres: en los programas de ejemplo (workspace/ *.soma y unos de C/JS) se BORRA cada llave de cierre que empieza linea, una a
 *    una, y se comprueba que la reparacion devuelve exactamente el programa original y que compila; luego se ANADE una } de mas al
 *    final de cada linea con codigo y lo mismo. Imprime el porcentaje recuperado (minimo exigido: 90 %). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "soma_test.h"
#include "lang.h"
#include "coder_estructura.h"

static char g_work[1 << 17];
static uint8_t g_bc[1 << 16];

static int repara(char *b, uint32_t cap, int lang, int flags)
{
    uint32_t n = (uint32_t)strlen(b);
    int f = cc_estructura_repara(b, &n, cap, lang, flags, g_work, sizeof g_work);
    CHECK(strlen(b) == n);
    return f;
}
static int compila(const char *s) { uint32_t bl = 0; return lang_compile(s, (uint32_t)strlen(s), g_bc, sizeof g_bc, &bl) == 0; }

/* compara sin espacios al final de linea */
static int igual(const char *a, const char *b)
{
    for (;;) {
        while (*a == ' ' && (a[1] == '\n' || a[1] == ' ' || !a[1])) { const char *t = a; while (*t == ' ') t++; if (*t == '\n' || !*t) a = t; else break; }
        while (*b == ' ' && (b[1] == '\n' || b[1] == ' ' || !b[1])) { const char *t = b; while (*t == ' ') t++; if (*t == '\n' || !*t) b = t; else break; }
        if (*a != *b) return 0;
        if (!*a) return 1;
        a++; b++;
    }
}

static void casos(void)
{
    char b[2048];
    /* equilibrado: no se toca nada (ni las llaves de las cadenas y comentarios) */
    strcpy(b, "let s = \"{ ( [\";\n// } } }\nwhile (1) { print(s); }\n/* { */\n");
    CHECK_EQ_INT(repara(b, sizeof b, CE_SOMA, CE_CIERRA_FINAL), 0);
    CHECK_STR(b, "let s = \"{ ( [\";\n// } } }\nwhile (1) { print(s); }\n/* { */\n");

    /* falta la } del while: se cierra donde baja la sangria */
    strcpy(b, "let i = 0;\nwhile (i < 3) {\n    print(to_str(i));\n    i = i + 1;\nprint(\"fin\");\n");
    CHECK_EQ_INT(repara(b, sizeof b, CE_SOMA, 0), 1);
    CHECK_STR(b, "let i = 0;\nwhile (i < 3) {\n    print(to_str(i));\n    i = i + 1;\n}\nprint(\"fin\");\n");
    CHECK(compila(b));

    /* falta la } antes del else */
    strcpy(b, "if (1) {\n    print(\"a\");\nelse {\n    print(\"b\");\n}\n");
    CHECK_EQ_INT(repara(b, sizeof b, CE_SOMA, 0), 1);
    CHECK_STR(b, "if (1) {\n    print(\"a\");\n} else {\n    print(\"b\");\n}\n");
    CHECK(compila(b));

    /* anidados: faltan dos (la del if y la del while) */
    strcpy(b, "let i = 0;\nwhile (i < 3) {\n    if (i == 1) {\n        print(\"uno\");\n    i = i + 1;\nprint(\"fin\");\n");
    CHECK_EQ_INT(repara(b, sizeof b, CE_SOMA, 0), 2);
    CHECK_STR(b, "let i = 0;\nwhile (i < 3) {\n    if (i == 1) {\n        print(\"uno\");\n    }\n    i = i + 1;\n}\nprint(\"fin\");\n");
    CHECK(compila(b));

    /* al final del archivo: sin CE_CIERRA_FINAL es una respuesta cortada (no se inventa el final); con el, se cierra */
    strcpy(b, "fn f() {\n    print(\"x\");\n");
    CHECK_EQ_INT(repara(b, sizeof b, CE_SOMA, 0), 0);
    CHECK_EQ_INT(repara(b, sizeof b, CE_SOMA, CE_CIERRA_FINAL), 1);
    CHECK_STR(b, "fn f() {\n    print(\"x\");\n}\n");

    /* una } de mas */
    strcpy(b, "print(\"a\");\n}\nprint(\"b\");\n");
    CHECK_EQ_INT(repara(b, sizeof b, CE_SOMA, 0), 1);
    CHECK_STR(b, "print(\"a\");\n\nprint(\"b\");\n");
    strcpy(b, "while (1) {\n    if (1) { print(\"a\"); } }\n    print(\"b\");\n}\n");
    CHECK_EQ_INT(repara(b, sizeof b, CE_SOMA, 0), 1);
    CHECK_STR(b, "while (1) {\n    if (1) { print(\"a\"); }\n    print(\"b\");\n}\n");

    /* falta la { de una cabecera */
    strcpy(b, "while (i < 3)\n    i = i + 1;\n}\nif (i == 3) {\n    print(\"a\");\n} else\n    print(\"b\");\n}\n");
    CHECK_EQ_INT(repara(b, sizeof b, CE_SOMA, 0), 2);
    CHECK_STR(b, "while (i < 3) {\n    i = i + 1;\n}\nif (i == 3) {\n    print(\"a\");\n} else {\n    print(\"b\");\n}\n");

    /* parentesis sin cerrar delante de { y de ; (pero no los ; de un for de C) */
    strcpy(b, "if (x > 0 {\n    f(a, b;\n}\n");
    CHECK_EQ_INT(repara(b, sizeof b, CE_C, 0), 2);
    CHECK_STR(b, "if (x > 0) {\n    f(a, b);\n}\n");
    strcpy(b, "for (int i = 0; i < 3; i++) {\n    g(i);\n}\n");
    CHECK_EQ_INT(repara(b, sizeof b, CE_C, 0), 0);

    /* comilla sin cerrar */
    strcpy(b, "print(\"Fizz);\nprint(\"Hola\" + x);\n");
    CHECK_EQ_INT(repara(b, sizeof b, CE_SOMA, 0), 1);
    CHECK_STR(b, "print(\"Fizz\");\nprint(\"Hola\" + x);\n");
    strcpy(b, "if (i == 3) { print(\"Fizz); } else { print(to_str(i)); }\n");
    CHECK_EQ_INT(repara(b, sizeof b, CE_SOMA, 0), 1);
    CHECK_STR(b, "if (i == 3) { print(\"Fizz\"); } else { print(to_str(i)); }\n");
    CHECK(compila(b));

    /* JS: las plantillas `...` de varias lineas no son cadenas sin cerrar; la llave del for se cierra */
    strcpy(b, "const t = `a\n{b}`;\nfunction f(a) {\n  for (let i = 0; i < a.length; i++) {\n    s += a[i];\n  return s;\n}\n");
    CHECK_EQ_INT(repara(b, sizeof b, CE_JS, 0), 1);
    CHECK_STR(b, "const t = `a\n{b}`;\nfunction f(a) {\n  for (let i = 0; i < a.length; i++) {\n    s += a[i];\n  }\n  return s;\n}\n");

    /* C: switch/case con la sangria tipica no confunde (case al nivel del switch) */
    strcpy(b, "int f(int x) {\n    switch (x) {\n    case 1:\n        return 2;\n    default:\n        return 0;\n    }\n}\n");
    CHECK_EQ_INT(repara(b, sizeof b, CE_C, 0), 0);

    /* diagnostico en palabras */
    char m[200]; uint32_t l = 0;
    CHECK(cc_estructura_diag("fn f() {\n    print(1);\n", 21, CE_SOMA, m, sizeof m, &l) && l == 1 && strstr(m, "linea 1") && strstr(m, "no se cierra"));
    strcpy(b, "print(1);\n}\n");
    CHECK(cc_estructura_diag(b, (uint32_t)strlen(b), CE_SOMA, m, sizeof m, &l) && l == 2 && strstr(m, "Sobra"));
    strcpy(b, "f(a, [1, 2);\n");
    CHECK(cc_estructura_diag(b, (uint32_t)strlen(b), CE_SOMA, m, sizeof m, &l) && l == 1 && strstr(m, "lo abierto es un '['"));
    strcpy(b, "print(\"hola);\nprint(1);\n");
    CHECK(cc_estructura_diag(b, (uint32_t)strlen(b), CE_SOMA, m, sizeof m, &l) && l == 1 && strstr(m, "cadena sin cerrar"));
    strcpy(b, "while (1) { print(\"}\"); }\n");
    CHECK_EQ_INT(cc_estructura_diag(b, (uint32_t)strlen(b), CE_SOMA, m, sizeof m, &l), 0);
    /* cabe justo: con un cap pequeno no se escribe fuera */
    char p[24]; strcpy(p, "if (1) {\n  x;\nelse {\n}\n");
    uint32_t pn = (uint32_t)strlen(p); CHECK_EQ_INT(cc_estructura_repara(p, &pn, (uint32_t)strlen(p) + 1, CE_SOMA, 0, g_work, sizeof g_work), 0);
}

/* ---------------------------------------------------------------- estres */
static char *lee(const char *ruta)
{
    FILE *f = fopen(ruta, "rb"); if (!f) return 0;
    char *b = malloc(1 << 16); size_t n = fread(b, 1, (1 << 16) - 1, f); fclose(f); b[n] = 0; return b;
}

static int g_total, g_bien, g_compila;

static void estres_uno(const char *nombre, const char *orig, int lang)
{
    static char b[1 << 16];
    int total = 0, bien = 0;
    /* a) quitar cada } que empieza una linea */
    for (const char *p = orig; *p; ) {
        const char *ls = p, *le = p; while (*le && *le != '\n') le++;
        const char *k = ls; while (k < le && (*k == ' ' || *k == '\t')) k++;
        if (k < le && *k == '}') {
            size_t pre = (size_t)(k - orig); const char *resto = k + 1;
            if (le == k + 1) { pre = (size_t)(ls - orig); resto = *le ? le + 1 : le; }          /* linea con solo }: fuera la linea */
            else if (*resto == ' ') resto++;                                                    /* "} else {" -> "else {" */
            memcpy(b, orig, pre); strcpy(b + pre, resto);
            total++;
            repara(b, sizeof b, lang, CE_CIERRA_FINAL);
            int ok = igual(b, orig);
            if (ok) bien++;
            else if (getenv("ESTRUCTURA_VER")) printf("---- %s: no recupera la } de la linea\n%.*s\n---- queda:\n%s\n", nombre, (int)(le - ls), ls, b);
            if (lang == CE_SOMA && ok) g_compila += compila(b);
        }
        p = *le ? le + 1 : le;
    }
    /* b) una } de mas al final de cada linea con codigo que acaba en ; */
    for (const char *p = orig; *p; ) {
        const char *le = p; while (*le && *le != '\n') le++;
        if (le > p && le[-1] == ';') {
            size_t pre = (size_t)(le - orig);
            memcpy(b, orig, pre); b[pre] = ' '; b[pre + 1] = '}'; strcpy(b + pre + 2, le);
            total++;
            repara(b, sizeof b, lang, CE_CIERRA_FINAL);
            if (igual(b, orig)) bien++;
            else if (getenv("ESTRUCTURA_VER")) printf("---- %s: no quita la } de mas en\n%.*s\n---- queda:\n%s\n", nombre, (int)(le - p), p, b);
        }
        p = *le ? le + 1 : le;
    }
    /* c) quitar la { del final de cada cabecera ("while (x) {" -> "while (x)") */
    for (const char *p = orig; *p; ) {
        const char *le = p; while (*le && *le != '\n') le++;
        if (le - p >= 2 && le[-1] == '{' && le[-2] == ' ') {
            size_t pre = (size_t)(le - 2 - orig);
            memcpy(b, orig, pre); strcpy(b + pre, le);
            total++;
            repara(b, sizeof b, lang, CE_CIERRA_FINAL);
            if (igual(b, orig)) bien++;
            else if (getenv("ESTRUCTURA_VER")) printf("---- %s: no repone la { de\n%.*s\n---- queda:\n%s\n", nombre, (int)(le - p), p, b);
        }
        p = *le ? le + 1 : le;
    }
    printf("  %-28s %3d/%3d recuperados\n", nombre, bien, total);
    g_total += total; g_bien += bien;
}

static const char *C_PROG =
    "#include <stdio.h>\n"
    "static int suma(const int *v, int n) {\n"
    "    int s = 0;\n"
    "    for (int i = 0; i < n; i++) {\n"
    "        if (v[i] > 0) {\n"
    "            s += v[i];\n"
    "        } else {\n"
    "            s -= 1;\n"
    "        }\n"
    "    }\n"
    "    return s;\n"
    "}\n"
    "int main(void) {\n"
    "    int v[4] = { 1, -2, 3, 4 };\n"
    "    while (1) {\n"
    "        printf(\"%d\\n\", suma(v, 4));\n"
    "        break;\n"
    "    }\n"
    "    return 0;\n"
    "}\n";
static const char *JS_PROG =
    "const nums = [1, 2, 3];\n"
    "function total(a) {\n"
    "  let t = 0;\n"
    "  for (let i = 0; i < a.length; i++) {\n"
    "    if (a[i] % 2 === 0) {\n"
    "      t += a[i] * 2;\n"
    "    } else {\n"
    "      t += a[i];\n"
    "    }\n"
    "  }\n"
    "  return t;\n"
    "}\n"
    "const o = { a: 1, b: { c: 2 } };\n"
    "console.log(`Total: ${total(nums)} ${o.b.c}`);\n";

static void estres(void)
{
    static const char *R[] = { "workspace/calc.soma", "workspace/demo_arrays.soma", "workspace/demo_graficos.soma", "workspace/dice_game.soma",
                               "workspace/pong.soma", "workspace/pong_terminal.soma" };
    printf("  ESTRES: se quita (o se anade) una llave y se repara\n");
    for (unsigned i = 0; i < sizeof R / sizeof R[0]; i++) {
        char *s = lee(R[i]); if (!s) { printf("  (falta %s)\n", R[i]); continue; }
        CHECK_EQ_INT(repara(s, 1 << 16, CE_SOMA, CE_CIERRA_FINAL), 0);         /* el original esta bien: no se toca */
        estres_uno(R[i] + 10, s, CE_SOMA);
        free(s);
    }
    estres_uno("programa C", C_PROG, CE_C);
    estres_uno("programa JavaScript", JS_PROG, CE_JS);
    printf("  total: %d/%d recuperados exactamente (%d%%)\n", g_bien, g_total, g_total ? g_bien * 100 / g_total : 0);
    CHECK(g_total > 50);
    CHECK(g_bien * 100 >= g_total * 90);
}

int main(void)
{
    casos();
    estres();
    TEST_MAIN_END("coder_estructura_516");
}
