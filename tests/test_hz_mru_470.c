/* SOMA_470_HZ_IDENT: prueba del anfitrion del registro de uso reciente (src/ui/horizonte_mru.h):
 * alta, uso, baja, lleno (sale la menos reciente), wid 0 ignorado, wid desconocido, limpieza sin cambiar el orden, siguiente
 * en el orden (Alt+Tab) y 100000 operaciones al azar contra un modelo simple. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/ui/horizonte_mru.h"

static int fallos, n;
#define CK(c, ...) do { n++; if (!(c)) { fallos++; printf("  FALLO: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static int vivas[1000];
static int viva(uint32_t w) { return w < 1000 && vivas[w]; }

int main(void)
{
    struct hz_mru m; memset(&m, 0, sizeof m);
    hz_mru_usa(&m, 0); CK(m.n == 0, "el wid 0 no entra");
    hz_mru_usa(&m, 5); hz_mru_usa(&m, 7); hz_mru_usa(&m, 9);
    CK(m.n == 3 && m.id[0] == 9 && m.id[1] == 7 && m.id[2] == 5, "orden de uso");
    hz_mru_usa(&m, 5); CK(m.id[0] == 5 && m.id[1] == 9 && m.id[2] == 7 && m.n == 3, "volver a usar");
    CK(hz_mru_siguiente(&m, 5) == 9 && hz_mru_siguiente(&m, 7) == 5, "siguiente (da la vuelta)");
    CK(hz_mru_siguiente(&m, 123) == 5, "siguiente de una desconocida: la primera");
    hz_mru_anade(&m, 11); CK(m.n == 4 && m.id[3] == 11, "anadir al final");
    hz_mru_anade(&m, 9); CK(m.n == 4 && m.id[1] == 9, "anadir una que ya esta no la mueve");
    hz_mru_quita(&m, 11);
    hz_mru_quita(&m, 9); CK(m.n == 2 && m.id[0] == 5 && m.id[1] == 7, "quitar");
    hz_mru_quita(&m, 42); CK(m.n == 2, "quitar una que no esta");
    for (uint32_t w = 100; w < 100 + HZ_MRU_MAX + 5; ++w) hz_mru_usa(&m, w);
    CK(m.n == HZ_MRU_MAX && m.id[0] == 100 + HZ_MRU_MAX + 4, "lleno: entra la nueva");
    CK(hz_mru_pos(&m, 5) < 0 && hz_mru_pos(&m, 100) < 0, "lleno: salen las menos recientes");
    memset(vivas, 0, sizeof vivas);
    for (int i = 0; i < m.n; i += 2) vivas[m.id[i]] = 1;
    uint32_t antes[HZ_MRU_MAX]; int na = 0; for (int i = 0; i < m.n; ++i) if (vivas[m.id[i]]) antes[na++] = m.id[i];
    hz_mru_limpia(&m, viva);
    CK(m.n == na && memcmp(m.id, antes, (size_t)na * 4) == 0, "limpiar conserva el orden");
    { struct hz_mru u; memset(&u, 0, sizeof u); hz_mru_usa(&u, 3); CK(hz_mru_siguiente(&u, 3) == 0, "una sola ventana: no hay siguiente"); }

    /* al azar contra un modelo */
    srand(1234);
    struct hz_mru r; memset(&r, 0, sizeof r);
    uint32_t mod[HZ_MRU_MAX]; int mn = 0;
    for (int it = 0; it < 100000; ++it) {
        uint32_t w = (uint32_t)(rand() % 60) + 1;
        if (rand() % 4) {
            hz_mru_usa(&r, w);
            int p = -1; for (int i = 0; i < mn; ++i) if (mod[i] == w) p = i;
            if (p < 0) { p = mn < HZ_MRU_MAX ? mn++ : HZ_MRU_MAX - 1; }
            for (int i = p; i > 0; --i) mod[i] = mod[i - 1];
            mod[0] = w;
        } else {
            hz_mru_quita(&r, w);
            int p = -1; for (int i = 0; i < mn; ++i) if (mod[i] == w) p = i;
            if (p >= 0) { for (int i = p; i < mn - 1; ++i) mod[i] = mod[i + 1]; mn--; }
        }
        if (r.n != mn || memcmp(r.id, mod, (size_t)mn * 4) != 0) { CK(0, "distinto del modelo en la operacion %d", it); break; }
        for (int i = 0; i < r.n; ++i) for (int j = i + 1; j < r.n; ++j) if (r.id[i] == r.id[j]) { CK(0, "repetido"); i = r.n; break; }
    }
    CK(1, "al azar");
    printf("test_hz_mru_470: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
