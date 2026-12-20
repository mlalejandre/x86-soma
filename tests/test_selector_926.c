/* SOMA_926_SELECTOR: prueba del anfitrion de la logica del cuadro de abrir y guardar (src/ui/selector_logica.h): subir de carpeta,
 * unir sin cortar, migas, extensiones del filtro, orden (carpetas primero, numeros por su valor, sin mayusculas), el nombre al
 * guardar (extension que falta, nombres que no valen), buscar escribiendo y la fila bajo el raton; y 200 000 nombres al azar que no
 * rompen nada (con ASan/UBSan). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/ui/selector_logica.h"

static int fallos, n;
#define CK(c, ...) do { n++; if (!(c)) { fallos++; if (fallos < 40) { printf("  FALLO %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)

static void sube(const char *a, const char *b) { char r[SEL_RUTA_MAX]; strcpy(r, a); sel_sube(r); CK(!strcmp(r, b), "sube(%s) = %s, no %s", a, r, b); }

int main(void)
{
    sube("/usuario/Documentos", "/usuario"); sube("/usuario", "/"); sube("/", "/"); sube("/usuario/Documentos/", "/usuario");
    sube("/usb/KINGSTON/fotos/2024", "/usb/KINGSTON/fotos");

    char o[32];
    CK(sel_une("/usuario", "a.txt", o, sizeof o) && !strcmp(o, "/usuario/a.txt"), "une");
    CK(sel_une("/", "a.txt", o, sizeof o) && !strcmp(o, "/a.txt"), "une en la raiz");
    CK(!sel_une("/usuario/Documentos", "un_nombre_largo.txt", o, 20), "no cabe: 0, nunca cortada");

    uint32_t ini[8], fin[8];
    int m = sel_migas("/usuario/Documentos/Cartas", 8, ini, fin);
    CK(m == 4, "migas: raiz + 3 (%d)", m);
    CK(ini[1] == 1 && fin[1] == 8 && ini[3] == 20 && fin[3] == 26, "migas: donde empieza cada una y su ruta");
    CK(sel_migas("/", 8, ini, fin) == 1, "la raiz sola");
    CK(sel_migas("/a/b/c/d/e/f/g/h/i", 4, ini, fin) == 4, "no se pasa del maximo");

    char ext[SEL_EXTS_MAX][12];
    int ne = sel_exts("txt, MD,.markdown", ext, SEL_EXTS_MAX);
    CK(ne == 3 && !strcmp(ext[0], "txt") && !strcmp(ext[1], "md") && !strcmp(ext[2], "markdown"), "extensiones del filtro (%d)", ne);
    CK(sel_exts("", ext, SEL_EXTS_MAX) == 0 && sel_exts(0, ext, SEL_EXTS_MAX) == 0, "sin filtro");
    ne = sel_exts("txt,md", ext, SEL_EXTS_MAX);
    CK(sel_ext_vale("Notas.TXT", ext, ne) && sel_ext_vale("x.md", ext, ne) && !sel_ext_vale("foto.png", ext, ne) && !sel_ext_vale("txt", ext, ne), "filtro");
    CK(!sel_ext_vale(".txt", ext, ne), "'.txt' es un nombre oculto, no una extension");
    CK(sel_ext_vale("cualquiera.zzz", ext, 0), "sin filtro, todo vale");

    struct sel_item v[8]; memset(v, 0, sizeof v);
    const char *nom[] = { "foto10.png", "Zeta", "foto2.png", "alfa", "Foto1.png", "beta.txt" }; int dir[] = { 0, 1, 0, 1, 0, 0 };
    for (int i = 0; i < 6; ++i) { strcpy(v[i].nombre, nom[i]); v[i].carpeta = (uint8_t)dir[i]; }
    sel_ordena(v, 6);
    const char *esp[] = { "alfa", "Zeta", "beta.txt", "Foto1.png", "foto2.png", "foto10.png" };
    int ok = 1; for (int i = 0; i < 6; ++i) if (strcmp(v[i].nombre, esp[i])) ok = 0;
    CK(ok, "orden: %s %s %s %s %s %s", v[0].nombre, v[1].nombre, v[2].nombre, v[3].nombre, v[4].nombre, v[5].nombre);
    CK(sel_cmp_nombre("a007", "a7") == 0 && sel_cmp_nombre("a9", "a10") < 0 && sel_cmp_nombre("B", "a") > 0, "numeros por su valor; sin mayusculas");

    char f[SEL_NOMBRE_MAX];
    CK(sel_nombre_final("notas", ext, ne, f, sizeof f) == SEL_NOM_BIEN && !strcmp(f, "notas.txt"), "le pone la primera extension");
    CK(sel_nombre_final("notas.md", ext, ne, f, sizeof f) == SEL_NOM_BIEN && !strcmp(f, "notas.md"), "deja la que ya vale");
    CK(sel_nombre_final("  carta.  ", ext, ne, f, sizeof f) == SEL_NOM_BIEN && !strcmp(f, "carta.txt"), "sin espacios ni punto al final");
    CK(sel_nombre_final("foto.png", ext, ne, f, sizeof f) == SEL_NOM_BIEN && !strcmp(f, "foto.png.txt"), "otra extension: se anade la buena");
    CK(sel_nombre_final("libre", ext, 0, f, sizeof f) == SEL_NOM_BIEN && !strcmp(f, "libre"), "sin filtro, tal cual");
    CK(sel_nombre_final("", ext, ne, f, sizeof f) == SEL_NOM_VACIO && sel_nombre_final("   ", ext, ne, f, sizeof f) == SEL_NOM_VACIO, "vacio");
    CK(sel_nombre_final("a/b", ext, ne, f, sizeof f) == SEL_NOM_BARRA && sel_nombre_final("a\\b", ext, ne, f, sizeof f) == SEL_NOM_BARRA, "barras");
    CK(sel_nombre_final("..", ext, 0, f, sizeof f) == SEL_NOM_VACIO || sel_nombre_final("..", ext, 0, f, sizeof f) == SEL_NOM_PUNTOS, "..");
    CK(sel_nombre_final("a?b", ext, ne, f, sizeof f) == SEL_NOM_RARO && sel_nombre_final("a\tb", ext, ne, f, sizeof f) == SEL_NOM_RARO, "caracteres que no valen");
    CK(sel_nombre_final("abcdef", ext, ne, f, 6) == SEL_NOM_LARGO, "no cabe: largo");
    CK(sel_nombre_final("ma\303\261ana", ext, ne, f, sizeof f) == SEL_NOM_BIEN && !strcmp(f, "ma\303\261ana.txt"), "con letras de fuera del ASCII");
    CK(sel_nombre_error(SEL_NOM_BARRA)[0] && !sel_nombre_error(SEL_NOM_BIEN)[0], "los avisos");

    CK(sel_busca(v, 6, 0, "fo") == 3, "buscar: la primera que empieza asi");
    CK(sel_busca(v, 6, 4, "fo") == 4 && sel_busca(v, 6, 5, "FOTO1.") == 3, "desde la siguiente, dando la vuelta, sin mayusculas");
    CK(sel_busca(v, 6, 0, "nada") == -1 && sel_busca(v, 6, 0, "") == -1 && sel_busca(v, 0, 0, "a") == -1, "ninguna");

    CK(sel_fila_en(100, 100, 30, 0, 6, 300) == 0 && sel_fila_en(161, 100, 30, 2, 6, 300) == 4, "fila bajo el raton");
    CK(sel_fila_en(99, 100, 30, 0, 6, 300) == -1 && sel_fila_en(400, 100, 30, 0, 6, 300) == -1 && sel_fila_en(300, 100, 30, 0, 6, 300) == -1, "fuera");
    CK(sel_desde_para(9, 0, 5, 20) == 5 && sel_desde_para(2, 5, 5, 20) == 2 && sel_desde_para(19, 0, 5, 20) == 15 && sel_desde_para(0, 3, 10, 4) == 0, "desplazar para ver la elegida");

    /* al azar: nada se sale (ASan/UBSan) y lo que se acepta nunca lleva barra ni esta vacio */
    srand(926);
    for (int k = 0; k < 200000; ++k) {
        char t[200]; int L = rand() % 190;
        for (int i = 0; i < L; ++i) t[i] = (char)(rand() % 255 + 1);
        t[L] = 0;
        char g[SEL_NOMBRE_MAX];
        int e = sel_nombre_final(t, ext, rand() % 3, g, sizeof g);
        if (e == SEL_NOM_BIEN) { CK(g[0] && !strchr(g, '/') && !strchr(g, '\\') && strlen(g) < sizeof g, "aceptado malo: %s", g); }
        char r[SEL_RUTA_MAX]; strncpy(r, t, sizeof r - 1); r[sizeof r - 1] = 0; if (r[0] != '/') r[0] = '/';
        sel_sube(r); CK(r[0] == '/', "sube deja una ruta");
        uint32_t a[16], b[16]; int mm = sel_migas(r, 16, a, b);
        for (int i = 0; i < mm; ++i) CK(b[i] <= strlen(r) && a[i] <= b[i], "migas dentro");
        char z[60]; sel_cpy(z, t, sizeof z); CK(strlen(z) < sizeof z, "copia");
    }
    printf("test_selector_926: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos != 0;
}
