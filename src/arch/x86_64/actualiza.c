/* SOMA_586_ACTUALIZA_SEGURA: la version nueva, a prueba, y la vuelta a la anterior (ver grub/grub-t480s.cfg y tools/soma_disco.py).
 * El estado vive en /EFI/SOMA/GRUBENV de la particion de arranque del pendrive (un bloque de entorno de GRUB de 4096 bytes):
 * soma_prueba = 0 normal, 1 recien grabada, 2 arrancando a prueba, 3 se volvio a la anterior.
 * Aqui: cuando el escritorio ya esta en marcha (bootdiag), si la version que corre estaba a prueba (2), se da por buena (0). Y la
 * orden `actualizacion` lo cuenta y deja elegir la proxima: `actualizacion anterior` o `actualizacion nueva`. */
#include <stdint.h>
#include "usbdisk.h"
#include "console.h"
#include "mem.h"

#define AE_ARCHIVO "EFI/SOMA/GRUBENV"
#define AE_TAM 4096u

static const char AE_CAB[] = "# GRUB Environment Block\n";

/* el valor de soma_prueba: '0'..'3', 0 si no hay archivo o no es un bloque de GRUB */
static int ae_lee(char *b, const char **why)
{
    uint32_t tam = 0;
    int r = usbdisk_bootfile_read(AE_ARCHIVO, 0, b, AE_TAM, &tam, why);
    if (r < (int)sizeof AE_CAB - 1 || tam != AE_TAM) return 0;
    for (uint32_t i = 0; i < sizeof AE_CAB - 1; i++) if (b[i] != AE_CAB[i]) return 0;
    for (uint32_t i = 0; i + 12 < (uint32_t)r; i++) {
        if ((i == 0 || b[i - 1] == '\n') && !__builtin_memcmp(b + i, "soma_prueba=", 12)) {
            char c = b[i + 12]; return c >= '0' && c <= '3' ? c : 0;
        }
    }
    return '0';
}
static int ae_pon(char v, const char **why)
{
    char *b = (char *)kmalloc(AE_TAM);
    if (!b) { *why = "sin memoria"; return -1; }
    uint32_t k = 0;
    for (const char *s = AE_CAB; *s; s++) b[k++] = *s;
    for (const char *s = "soma_prueba="; *s; s++) b[k++] = *s;
    b[k++] = v; b[k++] = '\n';
    while (k < AE_TAM) b[k++] = '#';
    int r = usbdisk_bootfile_write(AE_ARCHIVO, b, AE_TAM, why);
    kfree(b);
    return r;
}

void actualiza_confirma(void)
{
    char *b = (char *)kmalloc(AE_TAM); const char *why = "";
    if (!b) return;
    int v = ae_lee(b, &why);
    kfree(b);
    if (v != '2') return;
    if (ae_pon('0', &why) == 0) kprint("[ACTUALIZACION] la version nueva ha arrancado bien: queda confirmada\n");
    else { kprint("[ACTUALIZACION] no se pudo confirmar la version nueva: "); kprint(why); kprint("\n"); }
}

static void put(char *o, uint32_t max, uint32_t *p, const char *s) { while (s && *s && *p + 1 < max) o[(*p)++] = *s++; if (max) o[*p < max ? *p : max - 1] = 0; }
int actualiza_cmd(const char *args, char *out, uint32_t max)
{
    uint32_t p = 0; if (max) out[0] = 0;
    while (args && *args == ' ') args++;
    char *b = (char *)kmalloc(AE_TAM); const char *why = "";
    if (!b) { put(out, max, &p, "Sin memoria.\n"); return 1; }
    int v = ae_lee(b, &why);
    kfree(b);
    if (!v) {
        put(out, max, &p, "Actualizaciones: este arranque no tiene la vuelta atras (");
        put(out, max, &p, why && *why ? why : "pendrive sin /EFI/SOMA/GRUBENV: grabalo con la version actual de construyeimagen.py");
        put(out, max, &p, ").\n");
        return 1;
    }
    if (args && args[0] == 'a') {                               /* anterior */
        put(out, max, &p, ae_pon('3', &why) == 0 ? "El proximo arranque ira a la version anterior (si el pendrive la tiene).\n" : "No se pudo cambiar: ");
        if (*why) { put(out, max, &p, why); put(out, max, &p, "\n"); }
        return 1;
    }
    if (args && args[0] == 'n') {                               /* nueva */
        put(out, max, &p, ae_pon('1', &why) == 0 ? "El proximo arranque probara otra vez la version nueva; si no llega al escritorio, se vuelve a la anterior.\n" : "No se pudo cambiar: ");
        if (*why) { put(out, max, &p, why); put(out, max, &p, "\n"); }
        return 1;
    }
    static const char *const E[] = { "normal: la version que corre es la buena", "recien grabada: el proximo arranque la prueba",
                                     "a prueba: se confirma al llegar al escritorio", "se volvio a la version anterior (la nueva no arranco)" };
    put(out, max, &p, "Actualizaciones: "); put(out, max, &p, E[v - '0']);
    put(out, max, &p, ".\nUso: actualizacion | actualizacion anterior | actualizacion nueva\n");
    return 1;
}
