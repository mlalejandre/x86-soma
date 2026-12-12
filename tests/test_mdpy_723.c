/* SOMA_723_CREADOR_MD: el Python de la Mega Drive (src/apps/mdpy.c + el motor src/apps/mdpy_motor.s).
 *  - programas que dejan sus resultados en una lista (r = [0] * 64, la primera de la RAM: 0xFF4004) y se ejecutan en la Mega Drive
 *    de SOMA (md_core): aritmetica (tambien con negativos), comparaciones (y encadenadas), and/or, bucles (range con paso, listas,
 *    break, continue), funciones (datos, return, global, recursion), listas, a, b = b, a, ** y operadores de bits;
 *  - el juego de ejemplo (MDPY_EJEMPLO): arranca, escribe, la nave se mueve con el mando y el motor no se para en 600 cuadros;
 *  - lo que no compila dice la linea y por que; y ningun programa raro rompe el compilador (fuzz con ASan).
 *    ./test_mdpy_723 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "md_core.h"
#include "mdpy.h"

static int ok_n, mal_n;
#define OK(c, m) do { if (c) ok_n++; else { mal_n++; printf("FALLO: %s (linea %d)\n", m, __LINE__); } } while (0)
static uint8_t g_rom[MDPY_ROM_MAX], g_buf[MD_ROM_MAX];
static struct md M;

static int32_t r(int i) { const uint8_t *p = &M.ram[0x4004 + i * 4]; return (int32_t)((uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]); }
static int motor_error(void) { return M.ram[0xD400 + 28] << 8 | M.ram[0xD400 + 29]; }
static int corre(const char *src, int cuadros)
{
    struct mdpy_error e; uint32_t tam = 0;
    if (mdpy_compila(src, (uint32_t)strlen(src), "prueba.py", g_rom, sizeof g_rom, &tam, &e)) { printf("   no compila: linea %d: %s\n", e.linea, e.msg); return -1; }
    memcpy(g_buf, g_rom, tam);
    memset(&M, 0, sizeof M); M.son.frec_salida = 48000;
    if (md_carga(&M, g_buf, tam, -1)) return -2;
    for (int i = 0; i < cuadros; i++) { md_cuadro(&M); M.son.n = 0; }
    return 0;
}
static int compila_mal(const char *src, int *linea, char *msg)
{
    struct mdpy_error e; uint32_t tam;
    int k = mdpy_compila(src, (uint32_t)strlen(src), "x.py", g_rom, sizeof g_rom, &tam, &e);
    *linea = e.linea; strcpy(msg, e.msg);
    return k;
}

int main(void)
{
    /* ---- el lenguaje */
    static const char P1[] =
        "from megadrive import *\n"
        "r = [0] * 64\n"
        "r[0] = 7 + 3 * 4\n"
        "r[1] = (7 + 3) * 4 - 1\n"
        "r[2] = 17 // 5\n"
        "r[3] = 17 % 5\n"
        "r[4] = -17 // 5\n"
        "r[5] = 1000 * 1000\n"
        "r[6] = -3 * 7\n"
        "r[7] = 0xF0 | 0x0F\n"
        "r[8] = 0xFF & 0x3C ^ 0x01\n"
        "r[9] = 1 << 10\n"
        "r[10] = -64 >> 2\n"
        "r[11] = ~0\n"
        "r[12] = 2 ** 10\n"
        "r[13] = 3 < 5 < 9\n"
        "r[14] = 3 < 5 < 4\n"
        "r[15] = not 0\n"
        "r[16] = 0 or 9\n"
        "r[17] = 4 and 0\n"
        "r[18] = 5 == 5 and 6 != 7\n"
        "x = 10\n"
        "x += 5\n"
        "x *= 3\n"
        "x -= 1\n"
        "x //= 2\n"
        "r[19] = x\n"
        "s = 0\n"
        "for i in range(10):\n"
        "    s += i\n"
        "r[20] = s\n"
        "s = 0\n"
        "for i in range(10, 0, -2):\n"
        "    s = s * 10 + i // 2\n"
        "r[21] = s\n"
        "s = 0\n"
        "i = 0\n"
        "while True:\n"
        "    i += 1\n"
        "    if i % 2 == 0:\n"
        "        continue\n"
        "    if i > 9:\n"
        "        break\n"
        "    s += i\n"
        "r[22] = s\n"
        "v = [3, 1, 4, 1, 5]\n"
        "s = 0\n"
        "for e in v:\n"
        "    s = s * 10 + e\n"
        "r[23] = s\n"
        "r[24] = len(v)\n"
        "v[2] += 10\n"
        "r[25] = v[2]\n"
        "r[26] = v[99]\n"
        "def suma(a, b, c):\n"
        "    return a * 100 + b * 10 + c\n"
        "r[27] = suma(1, 2, 3)\n"
        "def fact(n):\n"
        "    if n <= 1:\n"
        "        return 1\n"
        "    return n * fact(n - 1)\n"
        "r[28] = fact(10)\n"
        "cuenta = 0\n"
        "def sube():\n"
        "    global cuenta\n"
        "    cuenta += 1\n"
        "sube()\n"
        "sube()\n"
        "r[29] = cuenta\n"
        "def local():\n"
        "    cuenta = 50\n"
        "    return cuenta\n"
        "r[30] = local() + cuenta\n"
        "a, b = 1, 2\n"
        "a, b = b, a\n"
        "r[31] = a * 10 + b\n"
        "if 0:\n"
        "    r[32] = 1\n"
        "elif 2 > 3:\n"
        "    r[32] = 2\n"
        "else:\n"
        "    r[32] = 3\n"
        "r[33] = abs(-9) + min(4, 8) * 10 + max(4, 8) * 100\n"
        "r[34] = antes(4)\n"
        "def antes(z):\n"
        "    return z * z\n"
        "r[35] = choca(0, 0, 10, 10, 5, 5, 10, 10) * 10 + choca(0, 0, 10, 10, 20, 0, 5, 5)\n"
        "r[36] = -2147483647 - 1 < 0\n"
        "t = 0\n"
        "for q in range(3):\n"
        "    for w in range(3):\n"
        "        if w == q:\n"
        "            continue\n"
        "        t += 1\n"
        "r[37] = t\n"
        "r[63] = 12345\n";
    OK(corre(P1, 60) == 0, "el programa de prueba del lenguaje compila y carga");
    struct { int i; int32_t v; const char *m; } E[] = {
        { 0, 19, "7 + 3 * 4" }, { 1, 39, "(7 + 3) * 4 - 1" }, { 2, 3, "17 // 5" }, { 3, 2, "17 % 5" }, { 4, -3, "-17 // 5 (corta hacia cero)" },
        { 5, 1000000, "1000 * 1000 (32 bits)" }, { 6, -21, "-3 * 7" }, { 7, 0xFF, "|" }, { 8, 0x3D, "& y ^" }, { 9, 1024, "<<" }, { 10, -16, ">> con signo" },
        { 11, -1, "~0" }, { 12, 1024, "2 ** 10" }, { 13, 1, "3 < 5 < 9" }, { 14, 0, "3 < 5 < 4" }, { 15, 1, "not 0" }, { 16, 9, "0 or 9" }, { 17, 0, "4 and 0" },
        { 18, 1, "== y !=" }, { 19, 22, "+= *= -= //=" }, { 20, 45, "for range(10)" }, { 21, 54321, "range con paso negativo" }, { 22, 25, "while, continue y break" },
        { 23, 31415, "for en una lista" }, { 24, 5, "len" }, { 25, 14, "lista[i] +=" }, { 26, 0, "fuera de la lista vale 0" }, { 27, 123, "funcion con 3 datos" },
        { 28, 3628800, "recursion (10!)" }, { 29, 2, "global" }, { 30, 52, "una variable de la funcion no pisa la global" }, { 31, 21, "a, b = b, a" },
        { 32, 3, "if / elif / else" }, { 33, 849, "abs min max" }, { 34, 16, "llamar a una funcion definida mas abajo" }, { 35, 10, "choca()" },
        { 36, 1, "el entero mas negativo" }, { 37, 6, "continue en un bucle dentro de otro" }, { 63, 12345, "llega al final" } };
    for (unsigned i = 0; i < sizeof E / sizeof E[0]; i++) { char m[120]; snprintf(m, sizeof m, "%s = %d (sale %d)", E[i].m, E[i].v, r(E[i].i)); OK(r(E[i].i) == E[i].v, m); }
    OK(motor_error() == 0, "el motor no se ha parado");

    /* ---- el juego de ejemplo */
    OK(corre(MDPY_EJEMPLO, 60) == 0, "el ejemplo compila y carga");
    OK(motor_error() == 0, "el ejemplo arranca sin fallos");
    int t = M.vdp.vram[0xC000 + 64 * 2 + 2] << 8 | M.vdp.vram[0xC000 + 64 * 2 + 3];
    OK((t & 0xFF) + 32 == 'P' && (t & 0x8000), "escribe PUNTOS (casilla 1,1 del texto, por delante)");
    int x0 = (M.vdp.vram[0xF006] << 8 | M.vdp.vram[0xF007]) - 128;
    M.pad[0].botones = MD_DCHA; for (int i = 0; i < 10; i++) { md_cuadro(&M); M.son.n = 0; }
    int x1 = (M.vdp.vram[0xF006] << 8 | M.vdp.vram[0xF007]) - 128;
    OK(x0 == 150 && x1 > x0 + 20, "la nave se mueve a la derecha con el mando");
    M.pad[0].botones = 0; for (int i = 0; i < 600; i++) { md_cuadro(&M); M.son.n = 0; }
    OK(motor_error() == 0, "600 cuadros sin que el motor se pare");
    { uint32_t h = 2166136261u; int colores = 0; uint32_t vistos[8] = { 0 };
      for (int i = 0; i < VDP_ANCHO * 224; i++) { uint32_t c = M.pantalla[i]; h = (h ^ c) * 16777619u; int nuevo = 1; for (int k = 0; k < colores && k < 8; k++) if (vistos[k] == c) nuevo = 0; if (nuevo && colores < 8) vistos[colores++] = c; }
      OK(colores >= 3, "la pantalla tiene el fondo, el texto y los sprites"); }

    /* ---- los fallos: la linea y por que */
    int ln; char msg[200];
    OK(compila_mal("from megadrive import *\nx = 1\ny = z + 2\n", &ln, msg) && ln == 3 && strstr(msg, "no conozco") && strstr(msg, "'z'"), "un nombre que no existe: linea 3");
    OK(compila_mal("from megadrive import *\nif 1:\nx = 2\n", &ln, msg) && ln == 3 && strstr(msg, "sangria"), "falta la sangria");
    OK(compila_mal("from megadrive import *\nprint(1)\n", &ln, msg) && ln == 2 && strstr(msg, "print"), "print no existe (y dice que usar)");
    OK(compila_mal("from megadrive import *\nx = 1.5\n", &ln, msg) && strstr(msg, "enteros"), "solo enteros");
    OK(compila_mal("from megadrive import *\nimport os\n", &ln, msg) && strstr(msg, "megadrive"), "solo se importa megadrive");
    OK(compila_mal("from megadrive import *\nf(1)\n", &ln, msg) && strstr(msg, "funcion"), "una funcion que no se define");
    OK(compila_mal("from megadrive import *\nN = imagen(\"\"\"\n..1x..\n\"\"\")\n", &ln, msg) && strstr(msg, "imagenes"), "un caracter que no vale en una imagen");
    OK(compila_mal("from megadrive import *\ndef f():\n    l = [1, 2]\n", &ln, msg) && strstr(msg, "listas"), "las listas, fuera de las funciones");
    OK(compila_mal("from megadrive import *\nsprite(1, 2)\n", &ln, msg) && strstr(msg, "sprite"), "sprite() con pocos datos");
    OK(compila_mal("from megadrive import *\nwhile True\n    espera()\n", &ln, msg) && ln == 2 && strstr(msg, ":"), "falta ':'");

    /* ---- nada rompe el compilador: trozos al azar y programas cortados (ASan) */
    { uint32_t s = 12345; int sin_romper = 1; static char b[4096];
      for (int it = 0; it < 3000; it++) {
          uint32_t n = (uint32_t)strlen(MDPY_EJEMPLO); memcpy(b, MDPY_EJEMPLO, n);
          for (int k = 0; k < 1 + it % 8; k++) { s = s * 1103515245u + 12345u; b[(s >> 8) % n] = (char)(s >> 16); }
          s = s * 1103515245u + 12345u; uint32_t corta = it % 3 == 0 ? (s >> 8) % n : n;
          struct mdpy_error e; uint32_t tam; (void)mdpy_compila(b, corta, "f.py", g_rom, sizeof g_rom, &tam, &e);
          if (e.msg[0] && !e.linea) sin_romper = 0;
      }
      OK(sin_romper, "3000 programas estropeados: el compilador no se rompe y siempre dice la linea"); }

    printf("test_mdpy_723: %d comprobaciones, %d fallos\n", ok_n, mal_n);
    return mal_n ? 1 : 0;
}
