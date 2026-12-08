/* SOMA_619_HUELLA: lectores conocidos y la politica de la pantalla de bloqueo (src/core/huella.c) */
#include <stdio.h>
#include "../src/core/huella.h"
static int fallos;
#define CK(c, ...) do { if (!(c)) { fallos++; printf("FALLO %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
int main(void)
{
    const struct huella_modelo *m = huella_modelo(0x06CB, 0x009A);
    CK(m && m->nombre && m->falta, "el del T480s (06cb:009a) se conoce");
    CK(!huella_modelo(0x046D, 0xC52B), "un receptor de Logitech no es un lector");
    struct huella_politica p = { 0, 0, 0 }; const char *r = 0;
    uint64_t H = 3600ull * 1000u;
    CK(!huella_politica_permite(&p, 1000, &r) && r, "tras encender, nunca");
    huella_politica_clave(&p, 10 * H);
    CK(huella_politica_permite(&p, 10 * H + 5000, &r) && !r, "tras la contrasena, si");
    CK(huella_politica_permite(&p, 57 * H, 0) && !huella_politica_permite(&p, 59 * H, 0), "hasta 48 h despues de la contrasena");
    CK(!huella_politica_permite(&p, 9 * H, 0), "un reloj que va hacia atras no la deja");
    for (int i = 0; i < HU_MAX_FALLOS - 1; i++) huella_politica_fallo(&p);
    CK(huella_politica_permite(&p, 11 * H, 0), "4 fallos todavia");
    huella_politica_acierto(&p); for (int i = 0; i < HU_MAX_FALLOS; i++) huella_politica_fallo(&p);
    CK(!huella_politica_permite(&p, 11 * H, &r) && r, "5 fallos seguidos: contrasena");
    huella_politica_clave(&p, 12 * H);
    CK(huella_politica_permite(&p, 12 * H + 1, 0), "y la contrasena lo vuelve a permitir");
    printf("test_huella_619: %s\n", fallos ? "FALLOS" : "TODO BIEN");
    return fallos ? 1 : 0;
}
