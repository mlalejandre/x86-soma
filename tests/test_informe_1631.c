/* SOMA_1631_INFORME: lo que se tapa en el informe de arranque (src/core/informe_tapa.h, el mismo codigo que el nucleo) y como se recorta el
 * registro cuando no cabe. Ni de menos (una MAC, una red, un numero de serie) ni de mas (direcciones PCI, versiones, "puerto serie"). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "informe_tapa.h"

static int n_comp, fallos;
#define CHECK(c, m) do { n_comp++; if (!(c)) { printf("FALLO: %s (linea %d)\n", m, __LINE__); fallos++; } } while (0)
static char b[512];
static const char *mac(const char *s) { snprintf(b, sizeof b, "%s", s); it_mac(b, (uint32_t)strlen(b)); return b; }
static const char *nom(const char *s, const char *n) { snprintf(b, sizeof b, "%s", s); it_nombre(b, (uint32_t)strlen(b), n); return b; }
static const char *ser(const char *s) { snprintf(b, sizeof b, "%s", s); it_serie(b, (uint32_t)strlen(b)); return b; }
#define IGUAL(a, q) CHECK(!strcmp(a, q), q)

int main(void)
{
    IGUAL(mac("NET: MAC 8C:16:45:AB:CD:EF fin"), "NET: MAC 8C:16:45:**:**:** fin");
    IGUAL(mac("8c-16-45-ab-cd-ef"), "8c-16-45-**-**-**");
    IGUAL(mac("a 00:00:00:00:00:00 b ff:ff:ff:ff:ff:ff"), "a 00:00:00:00:00:00 b ff:ff:ff:ff:ff:ff");
    IGUAL(mac("00:1F.6  8086:15D7 a 10:22:33 fe80:16:45:ab:cd:ef:12"), "00:1F.6  8086:15D7 a 10:22:33 fe80:16:45:ab:cd:ef:12");
    IGUAL(mac("8C:16:45:AB:CD:EF,8C:16:45:AB:CD:E0"), "8C:16:45:**:**:**,8C:16:45:**:**:**");
    IGUAL(mac("8C:16:45:AB:CD:E"), "8C:16:45:AB:CD:E");

    IGUAL(nom("wifi: CONECTADA a MiCasa 5G (canal 36)", "MiCasa 5G"), "wifi: CONECTADA a ********* (canal 36)");
    IGUAL(nom("red casa; casado y casa", "casa"), "red ****; casado y ****");
    IGUAL(nom("A1 a 'A1' (A1)", "A1"), "A1 a '**' (**)");
    IGUAL(nom("sin nada", ""), "sin nada");

    IGUAL(ser("Serial Number: PF1ABC23, modelo 20L8"), "Serial Number: ********, modelo 20L8");
    IGUAL(ser("numero de serie 4C530001230415"), "numero de serie **************");
    IGUAL(ser("UUID=1a2b3c4d-0001"), "UUID=*************");
    IGUAL(ser("el puerto serie 1 en consola serie lista; serializa 1234"), "el puerto serie 1 en consola serie lista; serializa 1234");
    IGUAL(ser("serie 8250 detectada"), "serie **** detectada");      /* mejor de mas que de menos */

    /* el registro: entero si cabe; si no, principio y final por lineas, y siempre dentro del sitio */
    enum { N = 300000 };
    char *log = malloc(N + 1), *o = malloc(N + 200);
    uint32_t n = 0; for (int i = 0; n + 32 < N; i++) n += (uint32_t)snprintf(log + n, 32, "linea %06d\n", i);
    uint32_t r = it_registro(o, N + 100, log, n);
    CHECK(r == n && !memcmp(o, log, n), "si cabe, entero");
    for (uint32_t cap = 128; cap < 200000; cap = cap * 3 + 7) {
        memset(o, 0x7E, N + 200);
        r = it_registro(o, cap, log, n);
        int dentro = r < cap; for (uint32_t i = r; i < cap + 50; i++) if (o[i] != 0x7E) dentro = 0;
        CHECK(dentro, "no se sale del sitio");
        o[r] = 0;
        if (cap > 1000) {
            CHECK(!strncmp(o, "linea 000000\nlinea 000001\n", 26), "empieza por el principio");
            CHECK(r > 13 && !strncmp(o + r - 13, log + n - 13, 13), "acaba por el final");
            CHECK(strstr(o, "aqui faltan") != 0, "dice que falta");
            CHECK(r > cap - 200, "aprovecha el sitio");
        }
    }
    CHECK(it_registro(o, 100, log, n) == 0, "sin sitio, nada");
    memset(log, 'x', N); r = it_registro(o, 4096, log, N);
    CHECK(r < 4096, "una sola linea enorme no se sale");
    free(log); free(o);
    printf("[informe_1631] %d comprobaciones, %d fallos\n", n_comp, fallos);
    return fallos ? 1 : 0;
}
