/* SOMA_395_LLAVERO: el llavero de la sesion. Ver llavero.h. */
#include "llavero.h"
#include "tlscrypto.h"
#include "agent_policy.h"
#include "sesion.h"

static int llv_eq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static const uint8_t llv_aad[] = "soma-llavero-v1";

int llv_ruta_cifrada(const char *name)
{
    char c[AGENT_POLICY_PATH_MAX + 1];
    if (!name || !agent_path_canon(name, c, sizeof c)) return 0;
    if (llv_eq(c, "/etc/llm.conf") || llv_eq(c, "/etc/correo.conf")) return 1;
    if (llv_eq(c, "/etc/ssh_clave_soma") || llv_eq(c, "/etc/vpn_perfiles.conf")) return 1;   /* SOMA_397_CLAVES_RED */
    if (llv_eq(c, LLV_CLAVE_ARCHIVO) || llv_eq(c, SESION_ARCHIVO)) return 0;
    return agent_path_has_prefix(c, "/etc/secreto") && !llv_eq(c, "/etc/secreto");
}

uint32_t llv_cifra(const uint8_t mk[16], const uint8_t nonce[12], const uint8_t *in, uint32_t n, uint8_t *out)
{
    static const char m[] = "SOMALLV1";
    for (uint32_t i = 0; i < LLV_CAB; i++) out[i] = (uint8_t)m[i];
    for (uint32_t i = 0; i < 12u; i++) out[LLV_CAB + i] = nonce[i];
    gcm128_seal(mk, nonce, llv_aad, sizeof llv_aad - 1, in, n, out + LLV_CAB + 12u, out + LLV_CAB + 12u + n);
    return n + LLV_EXTRA;
}

int llv_descifra(const uint8_t mk[16], const uint8_t *in, uint32_t n, uint8_t *out)
{
    if (!llv_es_cifrado(in, n)) return -1;
    uint32_t m = n - LLV_EXTRA;
    if (gcm128_open(mk, in + LLV_CAB, llv_aad, sizeof llv_aad - 1, in + LLV_CAB + 12u, m, in + LLV_CAB + 12u + m, out) != 0) return -1;   /* 0 = bien */
    return (int)m;
}

static const uint8_t llv_aad_k[] = "soma-llavero-clave-v1";
void llv_envuelve(const uint8_t k[32], const uint8_t mk[16], const uint8_t nonce[12], uint8_t out[LLV_ENV_LEN])
{
    static const char m[] = "SOMALLK1";
    for (uint32_t i = 0; i < LLV_CAB; i++) out[i] = (uint8_t)m[i];
    for (uint32_t i = 0; i < 12u; i++) out[LLV_CAB + i] = nonce[i];
    gcm128_seal(k, nonce, llv_aad_k, sizeof llv_aad_k - 1, mk, 16, out + LLV_CAB + 12u, out + LLV_CAB + 28u);
}

int llv_desenvuelve(const uint8_t k[32], const uint8_t *in, uint32_t n, uint8_t mk[16])
{
    static const char m[] = "SOMALLK1";
    if (!in || n != LLV_ENV_LEN) return 0;
    for (uint32_t i = 0; i < LLV_CAB; i++) if (in[i] != (uint8_t)m[i]) return 0;
    return gcm128_open(k, in + LLV_CAB, llv_aad_k, sizeof llv_aad_k - 1, in + LLV_CAB + 12u, 16, in + LLV_CAB + 28u, mk) == 0 ? 1 : 0;
}

#ifndef LLV_HOST_TEST
/* ------------------------------------------------------------------ estado del nucleo */
#include "rng.h"
#include "mem.h"
#include "console.h"
#include "fs.h"

static uint8_t g_mk[16];
static int g_existe, g_abierto;

int llavero_existe(void) { return g_existe; }
int llavero_abierto(void) { return g_abierto; }

static int gancho_ruta(const char *name) { return g_existe && llv_ruta_cifrada(name); }
static int gancho_lee(const uint8_t *in, uint32_t n, uint8_t *out) { return g_abierto ? llv_descifra(g_mk, in, n, out) : -1; }
static int gancho_escribe(const uint8_t *in, uint32_t n, uint8_t *out)
{
    if (!g_abierto) return -1;
    uint8_t nonce[12]; rng_bytes(nonce, sizeof nonce);
    return (int)llv_cifra(g_mk, nonce, in, n, out);
}

void llavero_init(void)
{
    uint8_t b[LLV_ENV_LEN + 4];
    g_existe = vfs_read_crudo(LLV_CLAVE_ARCHIVO, (char *)b, sizeof b) == (int)LLV_ENV_LEN;
    g_abierto = 0;
    vfs_llv_ruta = gancho_ruta; vfs_llv_lee = gancho_lee; vfs_llv_escribe = gancho_escribe;
    if (g_existe) kprint("[LLAVERO] hay llavero: las claves de la IA, del correo y /etc/secreto se abren al desbloquear\n");
}

/* Cifra (cifrar = 1) o descifra todos los archivos del llavero que esten al reves. Devuelve los que no se pudieron. */
static int llv_migra(int cifrar)
{
    int malos = 0;
    char nombre[160];
    for (int i = 0; vfs_nombre_i(i, nombre, sizeof nombre) >= 0; i++) {
        if (!nombre[0] || !llv_ruta_cifrada(nombre)) continue;
        int t = vfs_size(nombre);
        if (t < 0) continue;
        uint8_t *a = (uint8_t *)kmalloc((uint32_t)t + LLV_EXTRA + 1u), *o = (uint8_t *)kmalloc((uint32_t)t + LLV_EXTRA + 1u);
        if (!a || !o) { if (a) kfree(a); if (o) kfree(o); malos++; continue; }
        int n = vfs_read_crudo(nombre, (char *)a, (uint32_t)t + 1u);
        if (n >= 0) {
            int ya = llv_es_cifrado(a, (uint32_t)n);
            if (cifrar && !ya) {
                uint8_t nonce[12]; rng_bytes(nonce, sizeof nonce);
                uint32_t e = llv_cifra(g_mk, nonce, a, (uint32_t)n, o);
                if (vfs_write_crudo(nombre, (const char *)o, e) < 0) malos++;
            } else if (!cifrar && ya) {
                int d = llv_descifra(g_mk, a, (uint32_t)n, o);
                if (d < 0 || vfs_write_crudo(nombre, (const char *)o, (uint32_t)d) < 0) malos++;
            }
        }
        for (int j = 0; j < t; j++) { a[j] = 0; o[j] = 0; }
        kfree(a); kfree(o);
    }
    return malos;
}

static int llv_guarda_clave(const uint8_t k[32])
{
    uint8_t env[LLV_ENV_LEN], nonce[12];
    rng_bytes(nonce, sizeof nonce);
    llv_envuelve(k, g_mk, nonce, env);
    return vfs_write_crudo(LLV_CLAVE_ARCHIVO, (const char *)env, LLV_ENV_LEN) >= 0;
}

int llavero_abre(const uint8_t k[32])
{
    uint8_t b[LLV_ENV_LEN + 4];
    int n = vfs_read_crudo(LLV_CLAVE_ARCHIVO, (char *)b, sizeof b);
    if (n != (int)LLV_ENV_LEN || !llv_desenvuelve(k, b, (uint32_t)n, g_mk)) {
        kprint("[LLAVERO] no se pudo abrir (la clave no corresponde o el archivo esta estropeado)\n");
        return 0;
    }
    g_existe = 1; g_abierto = 1;
    if (llv_migra(1)) kprint("[LLAVERO] aviso: algun archivo del llavero no se pudo cifrar\n");
    kprint("[LLAVERO] abierto\n");
    return 1;
}

int llavero_crea(const uint8_t k[32])
{
    rng_bytes(g_mk, sizeof g_mk);
    g_abierto = 1;
    if (!llv_guarda_clave(k)) { g_abierto = 0; for (int i = 0; i < 16; i++) g_mk[i] = 0; return 0; }
    g_existe = 1;
    int m = llv_migra(1);
    kprint(m ? "[LLAVERO] creado, pero algun archivo no se pudo cifrar\n" : "[LLAVERO] creado: claves de la IA, correo y /etc/secreto cifrados\n");
    return 1;
}

int llavero_cambia(const uint8_t k[32])
{
    if (!g_abierto) return 0;
    if (!llv_guarda_clave(k)) return 0;
    kprint("[LLAVERO] clave nueva (los archivos no cambian)\n");
    return 1;
}

int llavero_quita(void)
{
    if (!g_existe) return 1;
    if (!g_abierto) return 0;
    if (llv_migra(0)) { kprint("[LLAVERO] no se pudo descifrar todo: se mantiene el llavero\n"); return 0; }
    g_existe = 0; g_abierto = 0;
    vfs_delete(LLV_CLAVE_ARCHIVO);
    for (int i = 0; i < 16; i++) g_mk[i] = 0;
    kprint("[LLAVERO] quitado: los archivos vuelven a estar sin cifrar\n");
    return 1;
}
#endif
