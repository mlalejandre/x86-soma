/* SOMA_410_IA_EQUIPO: IA.TXT del pendrive (llm_semilla_aplica) y el diagnostico del servidor de la red local (llm_diag_texto). */
#include <stdio.h>
#include <string.h>
#include "llm_proto.h"

static int fallos, n;
#define CK(c) do { n++; if (!(c)) { fallos++; fprintf(stderr, "FALLA %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static int aplica(struct llm_conf *c, const char *t) { return llm_semilla_aplica(c, t, (uint32_t)strlen(t)); }

int main(void)
{
    struct llm_conf c, antes;
    /* lo normal: lo que escribe ejecutar.py (con \r\n y relleno de saltos de linea, como en el FAT del pendrive) */
    llm_conf_defaults(&c); c.prov = LLM_CLAUDE; c.model[LLM_LOCAL][0] = 0;        /* Claude sin clave: no se puede usar */
    int r = aplica(&c, "# SOMA: IA del portatil\r\nservidor=http://192.168.1.200:8087\r\nclave-lanzador=abcdefghjkmnpqrs\r\nmodelo=nail-35b\r\n\n\n\n");
    CK(r == (LLM_S_SERVIDOR | LLM_S_CLAVE | LLM_S_MODELO | LLM_S_PROVEEDOR));
    CK(!strcmp(c.base[LLM_LOCAL], "http://192.168.1.200:8087") && !strcmp(c.launcher_key, "abcdefghjkmnpqrs"));
    CK(!strcmp(c.model[LLM_LOCAL], "nail-35b") && c.prov == LLM_LOCAL);
    /* el modelo elegido por el usuario no se pisa; un proveedor que funciona (Claude con clave) tampoco */
    llm_conf_defaults(&c); c.prov = LLM_CLAUDE; strcpy(c.key[LLM_CLAUDE], "sk-ant-x"); strcpy(c.model[LLM_LOCAL], "mio");
    r = aplica(&c, "servidor=192.168.1.50:8087\nclave-lanzador=zzzzzzzzzzzzzzzz\nmodelo=otro\n");
    CK(r == (LLM_S_SERVIDOR | LLM_S_CLAVE) && c.prov == LLM_CLAUDE && !strcmp(c.model[LLM_LOCAL], "mio"));
    CK(!strcmp(c.base[LLM_LOCAL], "http://192.168.1.50:8087"));
    /* el lanzador en otra direccion */
    llm_conf_defaults(&c);
    CK(aplica(&c, "lanzador=192.168.1.9:9000\n") == LLM_S_LANZADOR && !strcmp(c.launcher, "http://192.168.1.9:9000"));
    char lb[LLM_BASE_MAX]; llm_launcher_base(&c, lb, sizeof lb); CK(!strcmp(lb, "http://192.168.1.9:9000"));
    /* en blanco (ya importado), solo comentarios o vacio: nada */
    llm_conf_defaults(&c); antes = c;
    CK(aplica(&c, "# IA.TXT: SOMA ya ha importado...\r\n\n\n\n") == -1 && !memcmp(&c, &antes, sizeof c));
    CK(aplica(&c, "") == -1 && aplica(&c, "\n\n") == -1 && aplica(&c, "servidor=\n") == -1);
    /* un valor que no vale: no se cambia nada (tampoco lo que si valia) */
    llm_conf_defaults(&c); antes = c;
    CK(aplica(&c, "servidor=http://192.168.1.200:8087\nclave-lanzador=con espacio\n") == -2 && !memcmp(&c, &antes, sizeof c));
    CK(aplica(&c, "servidor=ftp://x y\n") == -2 && !memcmp(&c, &antes, sizeof c));
    /* campos desconocidos y lineas raras se ignoran; no pasa de n */
    llm_conf_defaults(&c);
    CK(aplica(&c, "hola\nproveedor=claude\nclave.claude=robada\n=x\nservidor=10.0.0.5:8087\n") == LLM_S_SERVIDOR && !c.key[LLM_CLAUDE][0]);
    const char *t = "servidor=10.0.0.6:8087\nclave-lanzador=aaaa";
    llm_conf_defaults(&c); CK(llm_semilla_aplica(&c, t, 23) == LLM_S_SERVIDOR && !c.launcher_key[0]);

    /* diagnostico: cada caso, y que el texto cabe en el aviso de Ajustes (220 con "No funciona. " delante) */
    struct { int ip, llama, lanz, clave, esp; const char *trozo; } k[] = {
        { 0, 0, 0, 0, LLM_D_SIN_RED, "Sin red" },
        { 1, 200, 0, 0, LLM_D_LISTO, "responde en http://192.168.1.200:8087" },
        { 1, 503, 0, 0, LLM_D_CARGANDO, "cargando" },
        { 1, 0, 200, 1, LLM_D_APAGADO, "Arrancar servidor" },
        { 1, 0, 401, 0, LLM_D_FALTA_CLAVE, "soma_lanzador.py --clave" },
        { 1, 0, 401, 1, LLM_D_CLAVE_MALA, "no es la del servidor" },
        { 1, 0, 403, 1, LLM_D_RECHAZA, "red local" },
        { 1, 404, 0, 0, LLM_D_SIN_LANZADOR, "no hay lanzador en http://192.168.1.200:8086" },
        { 1, 0, 0, 0, LLM_D_NADIE, "Nada responde en 192.168.1.200" },
        { 1, 0, 500, 1, LLM_D_NADIE, "--preparar-ia" },
    };
    for (unsigned i = 0; i < sizeof k / sizeof k[0]; i++) {
        struct llm_diag d = { k[i].ip, k[i].llama, k[i].lanz, k[i].clave, "http://192.168.1.200:8087", "http://192.168.1.200:8086" };
        char o[400]; int e = llm_diag_texto(&d, o, sizeof o);
        CK(e == k[i].esp); CK(strstr(o, k[i].trozo) != 0); CK(strlen(o) + 13 < 220);
        if (e != k[i].esp || !strstr(o, k[i].trozo)) fprintf(stderr, "  caso %u: %d \"%s\"\n", i, e, o);
        char corto[16]; llm_diag_texto(&d, corto, sizeof corto); CK(strlen(corto) == 15);   /* recorta sin salirse */
    }
    printf("[ia_equipo_410] %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
