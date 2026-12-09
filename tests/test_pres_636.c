/* SOMA_636_PRES_IA: crear presentaciones a partir de una frase, en el anfitrion (con ASan): entender la peticion, el guion en
 * Markdown -> diapositivas (titulo, subtitulo, vinetas con niveles, numeradas, parrafos, citas, imagenes, notas, secciones,
 * Wikipedia, dividir lo que no cabe, recortar a lo pedido, cierre, transiciones y animaciones), el esqueleto sin modelo, y guiones
 * al azar que siempre dan una presentacion valida. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/pres_ia_core.h"

static int fallos, comprob;
#define CHECK(c, ...) do { comprob++; if (!(c)) { fallos++; if (fallos < 40) { printf("  FALLO (linea %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)
static uint32_t rnd = 636; static uint32_t al(void) { rnd = rnd * 1103515245u + 12345u; return rnd >> 8; }
static int valida(const struct pr_pres *p) { static char t[1 << 20]; static struct pr_pres q; int n = pr_guarda(p, t, sizeof t); return n > 0 && pr_lee(&q, t, (uint32_t)n) == 0; }
static const char *titulo(const struct pr_pres *p, int d) { int t = pr_hueco(&p->d[d], PR_P_TITULO); return t >= 0 ? p->d[d].e[t].texto : ""; }
static const char *cuerpo(const struct pr_pres *p, int d) { int t = pr_hueco(&p->d[d], PR_P_CUERPO); return t >= 0 ? p->d[d].e[t].texto : ""; }

int main(void)
{
    struct pr_ia_pide q;
    /* ---- entender */
    CHECK(pr_ia_entiende("hazme una presentaci\xc3\xb3n de 8 diapositivas sobre la energ\xc3\xad" "a solar, estilo oc\xc3\xa9" "ano, y exp\xc3\xb3rtala a PowerPoint", &q), "la frase completa");
    CHECK(q.n == 8 && q.tema_visual == 2 && q.pptx == 1 && !strcmp(q.tema, "la energ\xc3\xad" "a solar"), "8, oceano, pptx, tema: [%s] %d %d %d", q.tema, q.n, q.tema_visual, q.pptx);
    CHECK(pr_ia_entiende("Prepara unas diapositivas acerca de la Revoluci\xc3\xb3n Francesa para mi clase", &q) && !strcmp(q.tema, "la Revoluci\xc3\xb3n Francesa") && q.publico == 3, "acerca de, publico clase: [%s] %d", q.tema, q.publico);
    CHECK(pr_ia_entiende("crea un powerpoint de cinco diapositivas sobre los volcanes para ni\xc3\xb1os con animaciones", &q) && q.n == 5 && q.publico == 1 && q.animar && !strcmp(q.tema, "los volcanes"), "cinco, ninos, animaciones: [%s] %d", q.tema, q.n);
    CHECK(pr_ia_entiende("convierte este documento en una presentaci\xc3\xb3n", &q) && q.del_documento, "del documento");
    CHECK(pr_ia_entiende("haz una presentaci\xc3\xb3n a partir de /usuario/Documentos/notas.md en pdf", &q) && !strcmp(q.fuente, "/usuario/Documentos/notas.md") && q.pdf, "fuente y pdf: [%s]", q.fuente);
    CHECK(pr_ia_entiende("hazme una presentacion sobre los volcanes de 5 diapositivas y en pdf", &q) && q.n == 5 && q.pdf && !strcmp(q.tema, "los volcanes"), "de 5 diapositivas y en pdf: [%s] %d", q.tema, q.n);   /* QEMU */
    CHECK(pr_ia_entiende("haz una presentacion sobre ciencia y tecnologia con 6 diapositivas", &q) && q.n == 6 && !strcmp(q.tema, "ciencia y tecnologia"), "la y del tema se queda: [%s]", q.tema);
    CHECK(pr_ia_entiende("crea una presentacion sobre el agua en 10 diapositivas", &q) && q.n == 10 && !strcmp(q.tema, "el agua"), "en 10 diapositivas: [%s]", q.tema);
    CHECK(pr_ia_entiende("hazme una presentacion oscura sobre ciberseguridad en 4:3", &q) && q.tema_visual == 7 && q.ancho43 && !strcmp(q.tema, "ciberseguridad"), "oscura, 4:3: [%s] %d", q.tema, q.tema_visual);
    CHECK(!pr_ia_entiende("qu\xc3\xa9 es una presentaci\xc3\xb3n", &q), "una pregunta no");
    CHECK(!pr_ia_entiende("abre la presentaci\xc3\xb3n de ayer", &q), "abrir no");
    CHECK(!pr_ia_entiende("haz un montaje con los v\xc3\xad" "deos de ayer", &q), "un montaje no");
    CHECK(!pr_ia_entiende("escribe una carta a mi madre", &q), "una carta no");
    CHECK(pr_ia_tema_para("resultados del trimestre") == 6 && pr_ia_tema_para("el bosque mediterr\xc3\xa1neo") == 3 && pr_ia_tema_para("historia del arte") == 5, "temas segun el asunto");
    char sys[4096], usr[1024]; pr_ia_entiende("haz una presentacion de 6 diapositivas sobre el agua para ninos", &q); pr_ia_prompt(&q, sys, sizeof sys, usr, sizeof usr);
    CHECK(strstr(sys, "## Titulo de la diapositiva") && strstr(usr, "el agua") && strstr(usr, ": 4") && strstr(usr, "ninos"), "las instrucciones: %s", usr);   /* SOMA_646_ORQUESTA: 6 = portada + 4 + cierre */
    /* ---- guion -> diapositivas */
    static struct pr_pres p;
    const char *md = "```markdown\n# La energ\xc3\xad" "a solar\nC\xc3\xb3mo el sol mueve el mundo. Y m\xc3\xa1s cosas.\n\n## Agenda\n- Qu\xc3\xa9 es\n- C\xc3\xb3mo funciona\n  - Paneles\n  - Inversores\n- **Ventajas**\nNotas: Empezar con una pregunta.\n\n"
                     "## Cifras\n1. Primero\n2. Segundo\n\n## Explicaci\xc3\xb3n\nEl sol emite luz. Los paneles la convierten en electricidad; la red la reparte! Es limpio.\n\n> La energ\xc3\xad" "a no se crea ni se destruye -- Lavoisier\n\n"
                     "![Un panel](/usuario/Im\xc3\xa1genes/panel.png)\n\n=== Segunda parte ===\n\n## Muchas\n- a1\n- a2\n- a3\n- a4\n- a5\n- a6\n- a7\n- a8\n```\n";
    pr_ia_entiende("haz una presentacion sobre la energia solar con animaciones", &q);
    CHECK(pr_ia_markdown(md, &q, &p) == 0, "convierte");
    CHECK(!strcmp(titulo(&p, 0), "La energ\xc3\xad" "a solar") && !strcmp(p.nombre, "La energ\xc3\xad" "a solar"), "portada: %s", titulo(&p, 0));
    { int su = pr_hueco(&p.d[0], PR_P_SUBTITULO); CHECK(su >= 0 && !strcmp(p.d[0].e[su].texto, "C\xc3\xb3mo el sol mueve el mundo. Y m\xc3\xa1s cosas."), "subtitulo"); }
    CHECK(!strcmp(titulo(&p, 1), "Agenda") && !strcmp(cuerpo(&p, 1), "Qu\xc3\xa9 es\nC\xc3\xb3mo funciona\n\tPaneles\n\tInversores\nVentajas"), "agenda con niveles y sin **: [%s]", cuerpo(&p, 1));
    CHECK(!strcmp(p.d[1].notas, "Empezar con una pregunta."), "notas");
    { int c = pr_hueco(&p.d[2], PR_P_CUERPO); CHECK(c >= 0 && (p.d[2].e[c].flags & PR_NUMERADA) && !strcmp(p.d[2].e[c].texto, "Primero\nSegundo"), "numerada"); }
    CHECK(!strcmp(cuerpo(&p, 3), "El sol emite luz\nLos paneles la convierten en electricidad\nla red la reparte\nEs limpio"), "parrafo en frases: [%s]", cuerpo(&p, 3));
    CHECK(p.d[4].diseno == PR_D_CITA && strstr(cuerpo(&p, 4), "ni se destruye") && strstr(p.d[4].e[pr_hueco(&p.d[4], PR_P_SUBTITULO)].texto, "Lavoisier"), "cita");
    CHECK(p.d[5].diseno == PR_D_IMAGEN_TEXTO && !strcmp(p.d[5].e[pr_hueco(&p.d[5], PR_P_IMAGEN)].ruta, "/usuario/Im\xc3\xa1genes/panel.png") && !strcmp(cuerpo(&p, 5), "Un panel"), "imagen");
    CHECK(p.d[6].diseno == PR_D_SECCION && !strcmp(titulo(&p, 6), "Segunda parte"), "seccion");
    CHECK(!strcmp(titulo(&p, 7), "Muchas") && !strcmp(titulo(&p, 8), "Muchas (cont.)") && !strcmp(cuerpo(&p, 8), "a7\na8"), "lo que no cabe sigue en otra: %s / %s", titulo(&p, 8), cuerpo(&p, 8));
    CHECK(!strcmp(titulo(&p, (int)p.n - 1), "Gracias"), "cierre");
    CHECK(p.d[1].trans == PR_T_FUNDIDO && p.d[6].trans == PR_T_ZOOM && p.d[1].e[pr_hueco(&p.d[1], PR_P_CUERPO)].anim == PR_AN_SUBE, "transiciones y animaciones");
    CHECK(p.tema == 0 || p.tema < PR_TEMAS, "tema");
    CHECK(valida(&p), "es valida");
    /* lo pedido: 4 diapositivas = portada, 2 y el cierre */
    q.n = 4; CHECK(pr_ia_markdown(md, &q, &p) == 0 && p.n == 4 && !strcmp(titulo(&p, 3), "Gracias") && !strcmp(titulo(&p, 2), "Cifras"), "recortada a 4: %u, %s", p.n, titulo(&p, 2));
    /* la Wikipedia */
    q.n = 0; CHECK(pr_ia_markdown("Fotos\xc3\xadntesis\nLa fotos\xc3\xadntesis es un proceso. Lo hacen las plantas.\n== Historia ==\nSe descubri\xc3\xb3 en 1779. Fue Ingenhousz.\n== Fases ==\nHay dos fases.\n", &q, &p) == 0, "wikipedia");
    CHECK(p.n >= 3 && !strcmp(titulo(&p, 1), "Historia") && strstr(cuerpo(&p, 1), "1779"), "secciones de la wikipedia: %s", titulo(&p, 1));
    /* lineas larguisimas: recortadas por palabra */
    { char big[3000]; strcpy(big, "## Larga\n- "); for (int k = 0; k < 60; k++) strcat(big, "palabra "); strcat(big, "\n");
      CHECK(pr_ia_markdown(big, &q, &p) == 0 && strlen(cuerpo(&p, 1)) <= 120 && strstr(cuerpo(&p, 1), "\xe2\x80\xa6"), "vineta larga recortada: %zu", strlen(cuerpo(&p, 1))); }
    CHECK(pr_ia_markdown("", &q, &p) != 0, "vacio: no");
    /* ---- el esqueleto */
    pr_ia_entiende("haz una presentacion sobre las abejas", &q); pr_ia_esqueleto(&q, &p);
    CHECK(p.n == 8 && !strcmp(titulo(&p, 0), "Las abejas") && !strcmp(titulo(&p, 1), "Agenda") && strstr(p.d[2].notas, "sin modelo") && valida(&p), "esqueleto: %u diapositivas", p.n);
    q.n = 4; pr_ia_esqueleto(&q, &p); CHECK(p.n == 4, "esqueleto de 4: %u", p.n);
    /* ---- al azar: siempre valida */
    for (int it = 0; it < 4000; it++) {
        char m[4000]; uint32_t k = 0;
        static const char *const P[] = { "# ", "## ", "- ", "  - ", "1. ", "> ", "![a](/x.png)", "Notas: ", "=== ", "== ", "### ", "```", "", "**", "[e](u)", "\t- ", "\xc3\xb1", "\xe2\x80\x94", "\xff", "a. b! c? d; ", "x" };
        while (k < sizeof m - 200) { const char *s = P[al() % (sizeof P / sizeof *P)]; uint32_t n = (uint32_t)strlen(s); memcpy(m + k, s, n); k += n; for (int z = (int)(al() % 60); z > 0; z--) m[k++] = "abcdefgh ijk.,;!?"[al() % 17]; if (al() % 3 == 0) m[k++] = '\n'; }
        m[k] = 0;
        struct pr_ia_pide q2; memset(&q2, 0, sizeof q2); q2.tema_visual = -1; q2.n = (int)(al() % 15); q2.animar = (int)(al() & 1); strcpy(q2.tema, "azar");
        int r = pr_ia_markdown(m, &q2, &p);
        if (r == 0) { CHECK(valida(&p), "azar %d: valida", it); if (q2.n) CHECK((int)p.n <= q2.n, "azar %d: %u <= %d", it, p.n, q2.n); }
    }
    printf("[pres_636] %d comprobaciones, %d fallos\n", comprob, fallos);
    return fallos ? 1 : 0;
}
