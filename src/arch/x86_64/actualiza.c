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


/* SOMA_1633_DIAGNOSTICO: el bloque guarda ya dos variables (soma_prueba y soma_arranque): cambiar una conserva las demas. Las funciones
 * de arriba abajo trabajan sobre un bloque en memoria (las usa tambien la prueba del anfitrion, tests/test_diag_1633.c) */
#include "grubenv.h"
/* el valor de una variable: una cifra, '0' si el bloque vale y no esta, 0 si no hay archivo o no es un bloque de GRUB */
static int ae_lee_de(const char *clave, char *b, const char **why)
{
    uint32_t tam = 0;
    int r = usbdisk_bootfile_read(AE_ARCHIVO, 0, b, AE_TAM, &tam, why);
    if (r != (int)AE_TAM || tam != AE_TAM || !genv_vale(b, AE_TAM)) return 0;
    int c = genv_lee(b, AE_TAM, clave);
    return c < 0 ? '0' : c;
}
static int ae_pon_en(const char *clave, char v, const char **why)
{
    char *b = (char *)kmalloc(AE_TAM);
    if (!b) { *why = "sin memoria"; return -1; }
    int r = -1;
    if (!ae_lee_de(clave, b, why)) genv_nuevo(b, AE_TAM);
    if (genv_pon(b, AE_TAM, clave, v) != 0) *why = "el bloque de GRUB esta lleno";
    else r = usbdisk_bootfile_write(AE_ARCHIVO, b, AE_TAM, why);
    kfree(b);
    return r;
}
/* el valor de soma_prueba: '0'..'3', 0 si no hay archivo o no es un bloque de GRUB */
static int ae_lee(char *b, const char **why) { int c = ae_lee_de("soma_prueba", b, why); return c >= '0' && c <= '3' ? c : 0; }
static int ae_pon(char v, const char **why) { return ae_pon_en("soma_prueba", v, why); }

/* SOMA_1633_DIAGNOSTICO: el escritorio esta en marcha: GRUB ya no tiene que sospechar de este arranque (soma_arranque = 0). Solo escribe
 * si hace falta; sin el archivo (ISO, pendrive antiguo, arranque por BIOS) no hace nada. */
void arranque_confirma(void)
{
    char *b = (char *)kmalloc(AE_TAM); const char *why = "";
    if (!b) return;
    int v = ae_lee_de("soma_arranque", b, &why);
    kfree(b);
    if (v && v != '0' && ae_pon_en("soma_arranque", '0', &why) != 0) { kprint("[ARRANQUE] no se pudo apuntar en el pendrive que ha ido bien: "); kprint(why); kprint("\n"); }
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
