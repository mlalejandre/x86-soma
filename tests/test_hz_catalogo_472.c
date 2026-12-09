/* SOMA_472_HZ_CAMPO: prueba del anfitrion de la busqueda del campo (src/ui/horizonte_catalogo.h):
 * normalizacion (mayusculas, acentos, signos), nombres y alias exactos, prefijos, frases, erratas, nada que buscar,
 * orden estable (la misma consulta da siempre lo mismo), consultas larguisimas o raras sin salirse de los bufferes, y que cada
 * entrada tiene nombre, clave y al menos una categoria. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../src/ui/horizonte_catalogo.h"

static int fallos, n;
#define CK(c, ...) do { n++; if (!(c)) { fallos++; printf("  FALLO: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static const char *primero(const char *q)
{
    int idx[8], pts[8];
    int k = hz_busca(q, idx, pts, 8);
    return k ? hz_catalogo[idx[0]].clave : "";
}

int main(void)
{
    char b[64];
    hz_norm("  \303\201rbol  \303\221and\303\272, \302\277Qu\303\251?  ", b, sizeof b); CK(strcmp(b, "arbol nandu que") == 0, "normalizar: '%s'", b);
    hz_norm("HOJA de C\303\201LCULO", b, sizeof b); CK(strcmp(b, "hoja de calculo") == 0, "mayusculas y acentos: '%s'", b);
    for (int i = 0; i < HZ_CATALOGO_N; ++i) {
        CK(hz_catalogo[i].clave[0] && hz_catalogo[i].nombre[0] && hz_catalogo[i].cat, "entrada %d incompleta", i);
        for (int j = i + 1; j < HZ_CATALOGO_N; ++j) CK(strcmp(hz_catalogo[i].clave, hz_catalogo[j].clave) != 0, "clave repetida %s", hz_catalogo[i].clave);
        CK(strcmp(primero(hz_catalogo[i].nombre), hz_catalogo[i].clave) == 0, "su propio nombre no la encuentra: %s", hz_catalogo[i].nombre);
    }
    static const char *const casos[][2] = {
        { "terminal", "TERM" }, { "TERM", "TERM" }, { "consola", "TERM" }, { "term", "TERM" },
        { "internet", "WEB" }, { "navegador", "WEB" }, { "chrome", "WEB" },
        { "word", "TEXTOS" }, { "excel", "HOJA" }, { "hoja de calculo", "HOJA" }, { "Hoja de c\303\241lculo", "HOJA" },
        { "calcu", "CALCULADORA" }, { "calculadora", "CALCULADORA" }, { "wikipedia", "WIKI" },
        { "correo", "CORREO" }, { "gmail", "CORREO" }, { "fotos", "IMG" }, { "camara", "CAMARA" }, { "c\303\241mara", "CAMARA" },
        { "ajustes", "AJUSTES" }, { "configuracion", "AJUSTES" }, { "musica", "MEDIA" }, { "youtube", "YOUTUBE" },
        { "notas", "NOTES" }, { "files", "FILES" }, { "mis archivos", "FILES" }, { "dibujar", "PAINT" },
        { "jugar", "CONSOLAS" }, { "juegos", "CONSOLAS" }, { "recuperar archivos borrados", "MINERO" },
        { "calculdora", "CALCULADORA" }, { "terminl", "TERM" }, { "wikipdia", "WIKI" },
    };
    for (unsigned i = 0; i < sizeof casos / sizeof casos[0]; ++i)
        CK(strcmp(primero(casos[i][0]), casos[i][1]) == 0, "'%s' da %s y deberia dar %s", casos[i][0], primero(casos[i][0]), casos[i][1]);
    {   /* frases que no son una aplicacion: nada fuerte */
        int idx[8], pts[8];
        int k = hz_busca("cual es la capital de mongolia", idx, pts, 8);
        CK(k == 0 || pts[0] < 90, "una pregunta no debe dar una aplicacion fuerte (%d)", k ? pts[0] : 0);
        k = hz_busca("", idx, pts, 8); CK(k == 0, "vacio");
        k = hz_busca("   ", idx, pts, 8); CK(k == 0, "solo espacios");
        k = hz_busca("!!??", idx, pts, 8); CK(k == 0, "solo signos");
        k = hz_busca("a", idx, pts, 8); CK(k == 0, "una letra no coincide con todo (%d)", k);
        k = hz_busca(":;a", idx, pts, 8); CK(k == 0, "signos y una letra (%d)", k);
        k = hz_busca("de la", idx, pts, 8); CK(k == 0, "solo palabras cortas (%d)", k);
        k = hz_busca("escribir", idx, pts, 3); CK(k == 3, "verbo con varias aplicaciones (%d)", k);
        for (int i = 1; i < k; ++i) CK(pts[i - 1] >= pts[i], "orden por puntuacion");
    }
    CK(hz_es_orden("ls") == 0 && hz_es_orden("") == 0 && hz_es_orden("a > b") == 0, "no es una orden");
    CK(hz_es_orden(">uptime") && strcmp(hz_es_orden(">uptime"), "uptime") == 0, "orden pegada");
    CK(hz_es_orden("  >  ps -a") && strcmp(hz_es_orden("  >  ps -a"), "ps -a") == 0, "orden con espacios");
    CK(hz_es_orden(">") && hz_es_orden(">")[0] == 0, "solo el signo");
    {   /* estable: 20 veces la misma consulta, el mismo resultado */
        static const char *const qs[] = { "escribir", "ver", "red", "a", "ca", "documentos", "leer" };
        for (unsigned j = 0; j < sizeof qs / sizeof qs[0]; ++j) {
            int i0[8], p0[8], k0 = hz_busca(qs[j], i0, p0, 8);
            for (int r = 0; r < 20; ++r) { int i1[8], p1[8], k1 = hz_busca(qs[j], i1, p1, 8); CK(k1 == k0 && !memcmp(i0, i1, sizeof(int) * (size_t)k0), "inestable: %s", qs[j]); }
        }
    }
    {   /* consultas raras y largas */
        char largo[4000]; for (int i = 0; i < 3999; ++i) largo[i] = (char)("ab \303\251zq"[i % 7]); largo[3999] = 0;
        int idx[8], pts[8]; (void)hz_busca(largo, idx, pts, 8); CK(1, "larga");
        srand(3);
        for (int t = 0; t < 20000; ++t) { char q[40]; int L = rand() % 39; for (int i = 0; i < L; ++i) q[i] = (char)(1 + rand() % 255); q[L] = 0; int k = hz_busca(q, idx, pts, 8); CK(k >= 0 && k <= 8, "al azar"); }
    }
    {   /* SOMA_644_LANZADORES: cada aplicacion esta en alguna categoria, y cada categoria de Inicio cabe entera (con «Volver») */
        for (int i = 0; i < HZ_CATALOGO_N; ++i) CK(hz_catalogo[i].cat != 0, "%s no esta en ninguna categoria de Inicio", hz_catalogo[i].clave);
        for (int c = 0; c < HZC_N; ++c) {
            int k = 0; for (int i = 0; i < HZ_CATALOGO_N; ++i) if (hz_catalogo[i].cat & (1 << c)) ++k;
            CK(k + 1 <= HZ_INI_FILAS, "la categoria %s tiene %d aplicaciones y solo caben %d", hz_cat_nombre[c], k, HZ_INI_FILAS - 1);
        }
        int pres = 0, mont = 0;
        for (int i = 0; i < HZ_CATALOGO_N; ++i) { if (!strcmp(hz_catalogo[i].clave, "PRESENTA") && (hz_catalogo[i].cat & HZC_CREAR)) pres = 1;
                                                  if (!strcmp(hz_catalogo[i].clave, "MONTAJE") && (hz_catalogo[i].cat & HZC_CREAR)) mont = 1; }
        CK(pres && mont, "Presentaciones y Montaje estan en Crear");
    }
    printf("test_hz_catalogo_472: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
