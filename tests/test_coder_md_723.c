/* SOMA_723_CREADOR_MD: el Programador escribiendo juegos de Mega Drive en Python (CC_LANG_MD). En el anfitrion, con un LLM falso y
 * el compilador de verdad (src/apps/mdpy.c) como check_src, con el mismo formato de fallo que md_py_comprueba:
 *  - la referencia y el ejemplo que ve la IA son los de megadrive (sprite, espera...), no los de soma.win;
 *  - un juego que no compila llega a la reparacion con su linea y su motivo, y el arreglado se guarda;
 *  - un juego con print/pygame se rechaza con una pista;
 *  - y lo que guarda compila a una ROM de Mega Drive. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "soma_test.h"
#include "host_stubs.h"
#include "lang.h"
#include "vm.h"
#include "coder_core.h"
#include "mdpy.h"

static char g_file[65536]; static uint32_t g_flen; static int g_has;
static int fs_read(const char *p, char *b, uint32_t max) { if (strcmp(p, "/usuario/roms/megadrive/j.py") || !g_has) return -1; uint32_t n = g_flen < max ? g_flen : max; memcpy(b, g_file, n); return (int)n; }
static int fs_write(const char *p, const char *b, uint32_t len)
{
    if (strcmp(p, "/usuario/roms/megadrive/j.py")) return (int)len;            /* lecciones */
    if (len >= sizeof g_file) return -1;
    memcpy(g_file, b, len); g_flen = len; g_file[len] = 0; g_has = 1; return (int)len;
}
static void nolog(const char *m) { (void)m; }
static const char *const *g_replies; static int g_call; static char g_prompts[8][65536];
static int fake_llm(const char *prompt, char *out, uint32_t max, uint32_t to)
{
    (void)to;
    if (g_call < 8) snprintf(g_prompts[g_call], sizeof g_prompts[0], "%s", prompt);
    const char *r = strstr(prompt, "revisor") ? "OK" : g_replies[g_call] ? g_replies[g_call] : "OK";
    if (!strstr(prompt, "revisor")) g_call++;
    snprintf(out, max, "%s", r);
    return 1;
}
static uint8_t g_rom[MDPY_ROM_MAX];
static int md_check(const char *src, uint32_t n, char *out, uint32_t max)    /* como md_py_comprueba (md_app.c) */
{
    struct mdpy_error e; uint32_t tam;
    if (!mdpy_compila(src, n, "juego.py", g_rom, sizeof g_rom, &tam, &e)) { snprintf(out, max, "OK\n"); return 0; }
    snprintf(out, max, "Traceback (most recent call last):\n  File \"juego.py\", line %d\nSyntaxError: %s\n", e.linea, e.msg);
    return 1;
}
static int md_run(const char *src, uint32_t n, const char *in, char *out, uint32_t max) { (void)in; return md_check(src, n, out, max); }
static struct cc_result R;
static int mision(const char *m, const char *const *rep)
{
    struct cc_env e; memset(&e, 0, sizeof e);
    e.llm = fake_llm; e.read = fs_read; e.write = fs_write; e.log = nolog; e.max_llm_calls = 7;
    e.lang = CC_LANG_MD; e.check_src = md_check; e.run_src = md_run;
    g_replies = rep; g_call = 0; g_has = 0; memset(g_prompts, 0, sizeof g_prompts);
    cc_run(&e, "/usuario/roms/megadrive/j.py", m, &R);
    return R.ok;
}
static int en_prompt(int i, const char *s) { return i < 8 && strstr(g_prompts[i], s) != 0; }
static int alguno(const char *s) { for (int i = 0; i < 8; i++) if (strstr(g_prompts[i], s)) return 1; return 0; }

#define BUENO "```python\nfrom megadrive import *\ntitulo(\"PELOTA\")\nx = 160\ny = 100\ndx = 2\nwhile True:\n    x += dx\n    if x < 0 or x > 312:\n        dx = -dx\n    sprite(0, x, y, BOLA)\n    espera()\n```"
#define CON_FALLO "```python\nfrom megadrive import *\nx = 160\nwhile True:\n    x += velocidad\n    espera()\n```"
#define ARREGLADO "```python\nfrom megadrive import *\nx = 160\nvelocidad = 1\nwhile True:\n    x += velocidad\n    texto(1, 1, \"HOLA\")\n    espera()\n```"
#define PYGAME "```python\nimport pygame\npygame.init()\nwhile True:\n    pygame.display.flip()\n```"

int main(void)
{
    /* 1. lo que ve la IA */
    { static const char *const r[] = { ARREGLADO, 0 };
      mision("un juego de Mega Drive: una nave que esquiva meteoritos", r);
      CHECK(en_prompt(0, "sprite(") && en_prompt(0, "espera()"));
      CHECK(en_prompt(0, "from megadrive import"));
      CHECK(!en_prompt(0, "win.create"));
      CHECK(R.ok && g_has && strstr(g_file, "texto(1, 1")); }

    /* 2. un fallo de compilacion se repara con su linea */
    { static const char *const r[] = { CON_FALLO, ARREGLADO, 0 };
      int ok = mision("un juego de Mega Drive que mueva algo", r);
      CHECK(alguno("linea 4") && alguno("no conozco 'velocidad'"));
      CHECK(alguno("define la variable antes de usarla"));
      CHECK(ok && g_has && strstr(g_file, "velocidad = 1"));
      uint32_t tam; struct mdpy_error e;
      CHECK(mdpy_compila(g_file, g_flen, "j.py", g_rom, sizeof g_rom, &tam, &e) == 0 && tam >= 65536 && !memcmp(g_rom + 0x100, "SEGA", 4)); }

    /* 3. pygame no */
    { static const char *const r[] = { PYGAME, PYGAME, PYGAME, PYGAME, PYGAME, PYGAME, PYGAME, 0 };
      mision("un juego de Mega Drive", r);
      CHECK(!R.ok || !g_has || !strstr(g_file, "pygame"));
      CHECK(alguno("megadrive")); }

    /* 4. el ejemplo de la referencia compila */
    { uint32_t tam; struct mdpy_error e; static const char b[] = BUENO;
      CHECK(mdpy_compila(MDPY_EJEMPLO, (uint32_t)strlen(MDPY_EJEMPLO), "e.py", g_rom, sizeof g_rom, &tam, &e) == 0);
      (void)b; }
    TEST_MAIN_END("programador_md_723");
}
