/* SOMA_1633_DIAGNOSTICO: el bloque de entorno de GRUB (src/arch/x86_64/grubenv.h): cambiar una variable no toca las demas ni el tamano. Con
 * --lee ARCHIVO ensena las dos variables de un bloque hecho por grub-editenv, y con --pon lo cambia (tests/test_diag_1633.py). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "grubenv.h"
static int n_comp, fallos;
#define CHECK(c, m) do { n_comp++; if (!(c)) { printf("FALLO: %s (linea %d)\n", m, __LINE__); fallos++; } } while (0)
#define N 1024u
static char b[N + 8], c[N];
static void carga(const char *txt) { memset(b, '#', N); memcpy(b, GENV_CAB, GENV_CAB_N); memcpy(b + GENV_CAB_N, txt, strlen(txt)); memcpy(b + N, "GUARDA!", 8); }
static int cuerpo(const char *txt) { size_t l = strlen(txt); return !memcmp(b + GENV_CAB_N, txt, l) && b[GENV_CAB_N + l] == '#' && !memcmp(b + N, "GUARDA!", 8); }

int main(int argc, char **argv)
{
    if (argc == 3 || argc == 5) {
        FILE *f = fopen(argv[2], "r+b"); if (!f || fread(b, 1, N, f) != N || !genv_vale(b, N)) return 2;
        if (argc == 5) { if (genv_pon(b, N, argv[3], argv[4][0])) return 3; rewind(f); fwrite(b, 1, N, f); }
        printf("%d %d\n", genv_lee(b, N, "soma_prueba"), genv_lee(b, N, "soma_arranque")); fclose(f); return 0;
    }
    genv_nuevo(b, N); CHECK(genv_vale(b, N) && genv_lee(b, N, "x") == -1, "nuevo: vale y esta vacio");
    memset(c, 0, N); CHECK(!genv_vale(c, N) && !genv_vale(b, 10), "lo que no es un bloque no vale");
    carga("soma_prueba=1\nsoma_arranque=0\n");
    CHECK(genv_lee(b, N, "soma_prueba") == '1' && genv_lee(b, N, "soma_arranque") == '0', "las dos");
    CHECK(genv_lee(b, N, "soma") == -1 && genv_lee(b, N, "prueba") == -1 && genv_lee(b, N, "soma_arranque2") == -1, "el nombre entero");
    CHECK(!genv_pon(b, N, "soma_arranque", '1') && cuerpo("soma_prueba=1\nsoma_arranque=1\n"), "cambia una y deja la otra");
    carga("soma_prueba=2\n"); CHECK(!genv_pon(b, N, "soma_arranque", '3') && cuerpo("soma_prueba=2\nsoma_arranque=3\n"), "anade la que falta");
    carga("a=\nsoma_prueba=0\n"); CHECK(!genv_pon(b, N, "a", '9') && cuerpo("soma_prueba=0\na=9\n"), "una vacia se rehace");
    carga("a=muchas\nz=5\n"); CHECK(!genv_pon(b, N, "a", '9') && cuerpo("z=5\na=9\n"), "una larga tambien");
    carga(""); int k = 0; char cl[4] = "v00"; while (k < 1000) { cl[1] = (char)('A' + k / 26 % 26); cl[2] = (char)('A' + k % 26); if (genv_pon(b, N, cl, '1')) break; k++; }
    CHECK(k > 100 && !memcmp(b + N, "GUARDA!", 8), "lleno: lo dice y no se sale");
    CHECK(genv_lee(b, N, "vAA") == '1' && !genv_pon(b, N, "vAB", '2') && genv_lee(b, N, "vAB") == '2', "lleno, pero lo que esta se cambia");
    srand(3); for (int i = 0; i < 20000; i++) { for (unsigned j = GENV_CAB_N; j < N; j++) b[j] = "=\n#asoma_x"[rand() % 10]; memcpy(b, GENV_CAB, GENV_CAB_N); memcpy(b + N, "GUARDA!", 8);
        (void)genv_pon(b, N, "soma_arranque", '1'); if (memcmp(b + N, "GUARDA!", 8) || memcmp(b, GENV_CAB, GENV_CAB_N)) { CHECK(0, "basura: se sale del bloque"); break; } }
    printf("[diag_1633] %d comprobaciones, %d fallos\n", n_comp, fallos);
    return fallos ? 1 : 0;
}
