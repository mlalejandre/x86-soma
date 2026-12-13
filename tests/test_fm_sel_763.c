/* SOMA_763_SELECCION_MULTIPLE: la seleccion de varios elementos de Archivos (src/apps/fm_sel.h): clic con Ctrl y Mayus, teclado
 * con Mayus y Ctrl, todo y nada, y teclear para saltar (sin distinguir mayusculas ni tildes). */
#include <stdio.h>
#include <string.h>
#include "fm_sel.h"

static int ok_n, fallos_n;
#define CK(c, ...) do { if (c) ok_n++; else { fallos_n++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

struct it { char nombre[32]; int x; uint8_t marca; int y; };      /* la marca va en medio, como en fm_item */
static struct it v[10];
static const char *nom(void *c, int i) { (void)c; return v[i].nombre; }
static struct fms S(void) { struct fms s = { &v[0].marca, sizeof v[0], 10 }; return s; }
static int marcados(char *out)                                   /* "0,3,4" */
{
    int k = 0; out[0] = 0;
    for (int i = 0; i < 10; ++i) if (v[i].marca & 1) { k++; snprintf(out + strlen(out), 64 - strlen(out), "%s%d", out[0] ? "," : "", i); }
    return k;
}

int main(void)
{
    static const char *const n[10] = { "Audio", "banda.txt", "Bolsa", "carta.doc", "\xC3\x81rbol", "\xC3\xA1nimo.txt", "datos", "Documentos", "dos.png", "zeta" };
    for (int i = 0; i < 10; ++i) { strcpy(v[i].nombre, n[i]); v[i].x = 7; v[i].y = 9; }
    struct fms s = S(); int foco = -1, ancla = -1; char m[64];

    fms_clic(&s, 3, 0, 0, &foco, &ancla);
    CK(marcados(m) == 1 && !strcmp(m, "3") && foco == 3 && ancla == 3, "clic: solo ese (%s)", m);
    fms_clic(&s, 6, 1, 0, &foco, &ancla);
    CK(marcados(m) == 2 && !strcmp(m, "3,6") && foco == 6, "Ctrl+clic anade (%s)", m);
    fms_clic(&s, 3, 1, 0, &foco, &ancla);
    CK(marcados(m) == 1 && !strcmp(m, "6") && foco == 3, "Ctrl+clic quita (%s)", m);
    fms_clic(&s, 8, 0, 1, &foco, &ancla);
    CK(marcados(m) == 6 && !strcmp(m, "3,4,5,6,7,8") && foco == 8 && ancla == 3, "Mayus+clic: del ancla (3) a 8 (%s)", m);
    fms_clic(&s, 1, 0, 1, &foco, &ancla);
    CK(marcados(m) == 3 && !strcmp(m, "1,2,3") && ancla == 3, "Mayus+clic hacia arriba: el ancla no se mueve (%s)", m);
    fms_clic(&s, 9, 1, 0, &foco, &ancla);
    fms_clic(&s, 7, 1, 1, &foco, &ancla);
    CK(!strcmp((marcados(m), m), "1,2,3,7,8,9"), "Ctrl+Mayus+clic anade un tramo (%s)", m);
    CK(v[0].x == 7 && v[0].y == 9 && v[9].x == 7 && v[9].y == 9, "no pisa el resto de la struct");

    /* teclado */
    fms_mueve(&s, 4, 0, 0, &foco, &ancla);
    CK(marcados(m) == 1 && !strcmp(m, "4") && ancla == 4, "flecha: solo ese (%s)", m);
    fms_mueve(&s, 5, 0, 1, &foco, &ancla); fms_mueve(&s, 6, 0, 1, &foco, &ancla);
    CK(!strcmp((marcados(m), m), "4,5,6") && foco == 6 && ancla == 4, "Mayus+flecha extiende (%s)", m);
    fms_mueve(&s, 5, 0, 1, &foco, &ancla);
    CK(!strcmp((marcados(m), m), "4,5"), "Mayus+flecha atras encoge (%s)", m);
    fms_mueve(&s, 9, 1, 0, &foco, &ancla);
    CK(!strcmp((marcados(m), m), "4,5") && foco == 9, "Ctrl+flecha solo mueve el foco");
    fms_todo(&s);
    CK(fms_cuenta(&s) == 10, "Ctrl+A: todo");
    fms_nada(&s);
    CK(fms_cuenta(&s) == 0, "nada");
    fms_rango(&s, 12, -3);
    CK(fms_cuenta(&s) == 10, "un tramo fuera de rango se recorta");
    fms_nada(&s); foco = -1; ancla = -1;
    fms_clic(&s, 2, 0, 1, &foco, &ancla);
    CK(!strcmp((marcados(m), m), "2") && ancla == 2, "Mayus+clic sin ancla: solo ese");

    /* teclear para saltar */
    CK(fms_salta(nom, 0, 10, -1, "b", 1) == 1, "b: banda.txt");
    CK(fms_salta(nom, 0, 10, 1, "b", 1) == 2, "otra b: Bolsa (sin mayusculas)");
    CK(fms_salta(nom, 0, 10, 2, "b", 1) == 1, "y da la vuelta");
    CK(fms_salta(nom, 0, 10, 1, "bb", 2) == 2, "bb repetida = la siguiente b");
    CK(fms_salta(nom, 0, 10, 1, "bo", 2) == 2, "bo: Bolsa");
    CK(fms_salta(nom, 0, 10, -1, "doc", 3) == 7, "doc: Documentos");
    CK(fms_salta(nom, 0, 10, 7, "do", 2) == 7, "do desde Documentos: se queda");
    CK(fms_salta(nom, 0, 10, -1, "\xC3\xA1", 2) == 4, "a con tilde: Arbol con tilde");
    CK(fms_salta(nom, 0, 10, 4, "\xC3\x81", 2) == 5, "A con tilde mayuscula: la siguiente, animo");
    CK(fms_salta(nom, 0, 10, -1, "x", 1) == -1, "x: nada");
    CK(fms_salta(nom, 0, 0, -1, "a", 1) == -1 && fms_salta(nom, 0, 10, 0, "", 0) == -1, "vacio");

    printf("test_fm_sel_763: %d comprobaciones, %d fallos\n", ok_n + fallos_n, fallos_n);
    return fallos_n ? 1 : 0;
}
