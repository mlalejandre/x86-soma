/* SOMA_368_DOCUMENTOS: el nucleo del procesador de textos (doc_core.c). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doc_core.h"
#include "doc_ia.h"

void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }
static int fallos = 0, n = 0;
#define CK(c, m) do { ++n; if (!(c)) { ++fallos; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static char b[1 << 16];
static struct dc_pos P(uint32_t p, uint32_t o) { struct dc_pos x = { p, o }; return x; }

int main(void)
{
    struct dc_doc d;
    CK(dc_nuevo(&d) == 0 && d.np == 1 && d.p[0].n == 0, "nuevo");
    struct dc_pos x = dc_inserta(&d, P(0, 0), "Hola mundo", 10, 0);
    CK(x.p == 0 && x.o == 10 && !strcmp(d.p[0].t, "Hola mundo"), "inserta");
    x = dc_parte(&d, P(0, 4));
    CK(d.np == 2 && !strcmp(d.p[0].t, "Hola") && !strcmp(d.p[1].t, " mundo") && x.p == 1 && x.o == 0, "parte");
    x = dc_borra(&d, P(0, 4), P(1, 0));
    CK(d.np == 1 && !strcmp(d.p[0].t, "Hola mundo") && x.o == 4, "borra une parrafos");
    dc_inserta(&d, P(0, 10), "\nsegunda\ntercera", 16, DCF_B);
    CK(d.np == 3 && !strcmp(d.p[2].t, "tercera") && d.p[2].f[0] == DCF_B, "inserta con saltos");
    dc_borra(&d, P(0, 2), P(2, 3));
    CK(d.np == 1 && !strcmp(d.p[0].t, "Hocera"), "borra varios");
    CK(d.p[0].f[0] == 0 && d.p[0].f[2] == DCF_B, "el formato viaja con el texto");
    /* UTF-8 */
    dc_libera(&d); dc_nuevo(&d);
    dc_inserta(&d, P(0, 0), "a\303\261o", 4, 0);
    CK(dc_sig(&d.p[0], 1) == 3 && dc_ant(&d.p[0], 3) == 1, "saltos UTF-8");
    CK(dc_ajusta(&d, P(0, 2)).o == 1, "posicion al principio del caracter");
    /* formato */
    dc_libera(&d); dc_nuevo(&d);
    dc_inserta(&d, P(0, 0), "uno dos tres", 12, 0);
    CK(dc_formato(&d, P(0, 4), P(0, 7), DCF_B, 1) == 1, "pone negrita");
    CK(dc_tiene(&d, P(0, 4), P(0, 7), DCF_B) && !dc_tiene(&d, P(0, 3), P(0, 7), DCF_B), "tiene negrita");
    CK(dc_formato_en(&d, P(0, 7)) == DCF_B && dc_formato_en(&d, P(0, 8)) == 0, "formato para escribir");
    /* estilos y Intro */
    dc_estilo(&d, 0, 0, DCE_T1);
    x = dc_parte(&d, dc_fin(&d));
    CK(d.p[1].estilo == DCE_NORMAL, "tras un titulo, normal");
    dc_estilo(&d, 1, 1, DCE_VINETA);
    dc_inserta(&d, x, "elemento", 8, 0);
    x = dc_parte(&d, dc_fin(&d));
    CK(d.np == 3 && d.p[2].estilo == DCE_VINETA, "la lista sigue");
    x = dc_parte(&d, x);
    CK(d.np == 3 && d.p[2].estilo == DCE_NORMAL, "Intro en un elemento vacio acaba la lista");
    /* buscar y reemplazar (sin tildes ni mayusculas) */
    dc_libera(&d); dc_nuevo(&d);
    const char *t = "La canci\303\263n del verano.\nOtra CANCION aqui.";
    dc_inserta(&d, P(0, 0), t, (uint32_t)strlen(t), 0);
    struct dc_pos a, bb;
    CK(dc_busca(&d, P(0, 0), "cancion", &a, &bb) && a.p == 0 && a.o == 3 && bb.o == 11, "busca con tilde");
    CK(dc_busca(&d, bb, "cancion", &a, &bb) && a.p == 1 && a.o == 5, "busca la siguiente");
    CK(dc_busca(&d, bb, "cancion", &a, &bb) && a.p == 0, "vuelve al principio");
    CK(!dc_busca(&d, P(0, 0), "zzz", &a, &bb), "no hallado");
    CK(dc_reemplaza_todo(&d, "cancion", "copla") == 2 && !strcmp(d.p[0].t, "La copla del verano.") && !strcmp(d.p[1].t, "Otra copla aqui."), "reemplaza todo");
    uint32_t w, c; dc_cuenta(&d, &w, &c);
    CK(w == 7 && c == 36, "cuenta palabras y caracteres");
    /* formato propio: ida y vuelta */
    dc_formato(&d, P(0, 3), P(0, 8), DCF_I | DCF_U, 1);
    dc_alin(&d, 1, 1, DCA_CENTRO); dc_estilo(&d, 1, 1, DCE_CITA);
    uint32_t k = dc_serializa(&d, b, sizeof b);
    CK(k > 0 && k <= dc_serializa_tam(&d), "serializa");
    struct dc_doc e;
    CK(dc_carga(&e, b, k) == 0 && e.np == 2 && !strcmp(e.p[0].t, d.p[0].t) && e.p[0].f[4] == (DCF_I | DCF_U) && e.p[1].alin == DCA_CENTRO && e.p[1].estilo == DCE_CITA, "carga");
    dc_libera(&e);
    /* carga rota: nunca se fia */
    b[13] = '9'; b[14] = '9';                                     /* SOMA_456_INDICE: el 9 ya es un estilo (Indice 3): el 99... */
    CK(dc_carga(&e, b, k) != 0, "estilo fuera de rango");
    CK(dc_carga(&e, "SOMA-DOC 1\nP 0 0 99999\nabc", 27) != 0, "longitud mentirosa");
    CK(dc_carga(&e, "SOMA-DOC 1\nP 0 0 2\n\377\376aa\n", 25) != 0, "UTF-8 roto");
    CK(dc_carga(&e, "SOMA-DOC 1\n", 11) == 0 && e.np == 1, "vacio: un parrafo"); dc_libera(&e);
    for (int r = 0; r < 3000; r++) {                              /* fuzz: bytes al azar tras la cabecera */
        char z[96]; memcpy(z, "SOMA-DOC 1\nP ", 13); for (int q = 13; q < 96; q++) z[q] = "0123 \nPabc\303\261"[rand() % 13];
        if (dc_carga(&e, z, (uint32_t)(rand() % 96)) == 0) dc_libera(&e);
    }
    CK(1, "fuzz sin romper");
    /* Markdown */
    const char *md = "# T\303\255tulo\n\nTexto con **negrita**, *cursiva*, ~~tachado~~ y <u>subrayado</u>.\n\n- uno\n- dos\n\n1. primero\n2. segundo\n\n> cita\n\nprecio 3 * 4 = 12\n";
    dc_libera(&d);
    CK(dc_de_markdown(&d, md, (uint32_t)strlen(md)) == 0 && d.np == 8, "Markdown: parrafos");
    CK(d.p[0].estilo == DCE_T1 && !strcmp(d.p[0].t, "T\303\255tulo"), "titulo");
    CK(!strcmp(d.p[1].t, "Texto con negrita, cursiva, tachado y subrayado."), "marcas fuera");
    CK(d.p[1].f[10] == DCF_B && d.p[1].f[19] == DCF_I && d.p[1].f[28] == DCF_S && d.p[1].f[39] == DCF_U && d.p[1].f[9] == 0, "marcas al formato");
    CK(d.p[2].estilo == DCE_VINETA && d.p[4].estilo == DCE_NUMERADA && !strcmp(d.p[4].t, "primero") && d.p[6].estilo == DCE_CITA, "listas y cita");
    CK(!strcmp(d.p[7].t, "precio 3 * 4 = 12") && d.p[7].f[7] == 0, "un * suelto se queda");
    k = dc_a_markdown(&d, b, sizeof b);
    struct dc_doc f;
    CK(dc_de_markdown(&f, b, k) == 0 && f.np == d.np, "Markdown de vuelta");
    int igual = 1;
    for (uint32_t i = 0; i < d.np && i < f.np; i++) if (strcmp(d.p[i].t, f.p[i].t) || memcmp(d.p[i].f, f.p[i].f, d.p[i].n) || d.p[i].estilo != f.p[i].estilo) { igual = 0; printf("  [%u] '%s' / '%s'\n", i, d.p[i].t, f.p[i].t); }
    CK(igual, "Markdown ida y vuelta igual");
    dc_libera(&f);
    /* texto */
    k = dc_a_texto(&d, b, sizeof b);
    CK(k > 0 && strstr(b, "primero\nsegundo\n"), "a texto");
    /* copiar y pegar un documento */
    struct dc_doc g; dc_nuevo(&g); dc_inserta(&g, P(0, 0), "AB", 2, 0);
    struct dc_pos fin;
    CK(dc_inserta_doc(&g, P(0, 1), &d, &fin) == 0 && g.np == d.np && !strncmp(g.p[0].t, "AT\303\255tulo", 9), "pega un documento");
    CK(!strcmp(g.p[g.np - 1].t, "precio 3 * 4 = 12B") && fin.p == g.np - 1 && fin.o == 17, "lo de detras queda al final");
    struct dc_doc h; CK(dc_copia(&h, &g) == 0 && h.np == g.np && !strcmp(h.p[1].t, g.p[1].t), "copia");
    dc_libera(&h); dc_libera(&g);
    k = dc_texto(&d, P(2, 0), P(3, 2), b, sizeof b);
    CK(!strcmp(b, "uno\ndo"), "texto de un tramo");
    dc_libera(&d);
    /* la respuesta de la IA, limpia */
    { char r[] = "Aqu\303\255 tienes el texto corregido:\n\n```markdown\n# Hola\n\nTexto **bien**.\n```\n"; int er; char *t = doc_ia_limpia(r, &er);
      CK(!er && !strcmp(t, "# Hola\n\nTexto **bien**."), "IA: fuera la cortesia y las vallas"); }
    { char r[] = "RESPUESTA: Tiene 3 p\303\241rrafos."; int er; char *t = doc_ia_limpia(r, &er); CK(er && !strcmp(t, "Tiene 3 p\303\241rrafos."), "IA: contestacion"); }
    { char r[] = "Claramente el texto mejora."; int er; char *t = doc_ia_limpia(r, &er); CK(!er && !strcmp(t, "Claramente el texto mejora."), "IA: no se come frases que solo empiezan igual"); }
    printf("%s: %d comprobaciones, %d fallos\n", fallos ? "MAL" : "OK", n, fallos);
    return fallos != 0;
}
