/* SOMA_643_PROGRAMAS_MODULO: los programas grandes de ring 3 y el modelo del traductor de ordenes vienen en el modulo de arranque
 * programas.mod (tools/programas_mod.py), no dentro de la imagen del nucleo: unos 12 MiB menos de imagen, y la imagen deja de crecer
 * cada vez que crece un programa aislado. GRUB lo carga junto al nucleo; el PMM ya reserva la memoria de los modulos.
 * El nucleo solo acepta el modulo con el que se compilo: lleva la lista y la huella SHA-256 de cada entrada (programas_huellas.h)
 * y la comprueba la primera vez que se pide la entrada. Si falta o no cuadra, ese programa no se ejecuta y se dice por que. */
#include <stdint.h>
#include <stddef.h>
#include "progmod.h"
#include "bootfb.h"
#include "console.h"
#include "vmm.h"
#include "tlscrypto.h"
#include "programas_huellas.h"

static const uint8_t *g_mod; static uint32_t g_len; static int g_estado;   /* 0 sin mirar, 1 listo, -1 no hay o no vale */
static uint8_t g_visto[PROGMOD_N];                                         /* 1 = huella comprobada y buena, 2 = mala */

static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

/* el modulo, proyectado: el primer GiB ya lo esta por identidad; por encima (GRUB lo puede dejar ahi con UEFI) se proyecta igual,
 * solo lectura y sin ejecutar, como las tablas de ACPI */
static int proyecta(uint64_t a, uint64_t l)
{
    for (uint64_t va = a & ~0xFFFull; va < a + l; va += 4096) {
        if (va < 0x40000000ULL) continue;
        uint64_t cur = vmm_virt_to_phys(va);
        if (cur == va) continue;
        if (cur != 0) return -1;
        if (vmm_map_page(va, va, VMM_FLAG_PRESENT | VMM_FLAG_NX) != 0) return -1;
    }
    return 0;
}
static int abre(void)
{
    if (g_estado) return g_estado;
    uint64_t a = 0, l = 0;
    g_estado = -1;
    if (!bootinfo_module("programas.mod", &a, &l) || !l) { kprint("[PROGMOD] falta el modulo de arranque programas.mod: los programas grandes (IA, video, navegador, voz, Python, C, JavaScript) no se pueden abrir\n"); return -1; }
    if (l != PROGMOD_TOTAL || a + l > 0x100000000ULL) { kprint("[PROGMOD] programas.mod no es el de este nucleo (tamano distinto); no se usa\n"); return -1; }
    if (proyecta(a, l) != 0) { kprint("[PROGMOD] no se pudo proyectar programas.mod\n"); return -1; }
    const uint8_t *m = (const uint8_t *)(uintptr_t)a;
    if (m[0] != 'S' || m[1] != 'O' || m[2] != 'M' || m[3] != 'A' || m[4] != 'P' || m[5] != 'R' || m[6] != 'G' || m[7] != '1'
        || le32(m + 8) != PROGMOD_N || le32(m + 12) != l) { kprint("[PROGMOD] programas.mod no tiene la cabecera esperada; no se usa\n"); return -1; }
    g_mod = m; g_len = (uint32_t)l; g_estado = 1;
    kprint("[PROGMOD] programas del modulo de arranque: "); kprint_dec((uint32_t)(l >> 10)); kprint(" KiB\n");
    return 1;
}
int progmod_busca(const char *nombre, const uint8_t **ini, uint32_t *largo)
{
    if (ini) *ini = 0;
    if (largo) *largo = 0;
    int k = -1; for (int i = 0; i < PROGMOD_N; i++) if (igual(PROGMOD_LISTA[i].nombre, nombre)) k = i;
    if (k < 0 || abre() != 1) return -1;
    const uint8_t *e = g_mod + 16 + (uint32_t)k * 32u;               /* la entrada k de la tabla (24 de nombre + 8) */
    uint32_t off = le32(e + 24), len = le32(e + 28);
    if (!igual((const char *)e, nombre) || len != PROGMOD_LISTA[k].largo || off < 16u || off > g_len || len > g_len - off) {
        kprint("[PROGMOD] "); kprint(nombre); kprint(": la entrada no cuadra con este nucleo\n"); return -1;
    }
    if (!g_visto[k]) {
        uint8_t h[32]; sha256(g_mod + off, len, h);
        int ok = 1; for (int i = 0; i < 32; i++) if (h[i] != PROGMOD_LISTA[k].sha256[i]) ok = 0;
        g_visto[k] = ok ? 1 : 2;
        if (!ok) { kprint("[PROGMOD] "); kprint(nombre); kprint(": la huella SHA-256 no coincide con la de este nucleo; no se usa\n"); }
    }
    if (g_visto[k] != 1) return -1;
    if (ini) *ini = g_mod + off;
    if (largo) *largo = len;
    return 0;
}
const uint8_t *progmod_ini(const char *nombre) { const uint8_t *p; uint32_t n; return progmod_busca(nombre, &p, &n) == 0 ? p : 0; }
const uint8_t *progmod_fin(const char *nombre) { const uint8_t *p; uint32_t n; return progmod_busca(nombre, &p, &n) == 0 ? p + n : 0; }
