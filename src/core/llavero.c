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
    if (llv_en_caja(c)) return 1;                                /* SOMA_585_CAJA_FUERTE */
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
#include "unidades.h"          /* SOMA_585_CAJA_FUERTE */

static uint8_t g_mk[16];
/* SOMA_585_CAJA_FUERTE: cuantos archivos hay en la caja (todas sus carpetas, hasta 8 niveles); -1 = no hay Mi unidad */
static int caja_cuenta(const char *dir, int nivel)
{
    enum { NMAX = 64 };
    struct exfat_dirent *d = (struct exfat_dirent *)kmalloc(NMAX * sizeof *d);
    if (!d) return 0;
    int tot = 0, n = unid_listar(dir, d, NMAX, &tot), c = 0;
    if (n < 0) { kfree(d); return nivel || unid_activa(UNID_USUARIO) ? 0 : -1; }   /* sin la carpeta aun: vacia */
    for (int i = 0; i < n; i++) {
        if (d[i].name[0] == '.') continue;
        if (!d[i].is_dir) { c++; continue; }
        if (nivel < 8) {
            char sub[300]; uint32_t k = 0;
            for (const char *q = dir; *q && k + 1 < sizeof sub; q++) sub[k++] = *q;
            if (k + 1 < sizeof sub) sub[k++] = '/';
            for (const char *q = d[i].name; *q && k + 1 < sizeof sub; q++) sub[k++] = *q;
            sub[k] = 0;
            c += caja_cuenta(sub, nivel + 1);
        }
    }
    if (tot > n) c += tot - n;                                    /* lo que no cupo en la lista: cuenta como archivos */
    kfree(d);
    return c;
}
int llavero_caja_archivos(void) { return caja_cuenta(LLV_CAJA, 0); }
static void caja_prepara(void) { uint64_t t = 0; int dir = 0; if (unid_tam(LLV_CAJA, &t, &dir) != 0) (void)unid_mkdir(LLV_CAJA, 0); }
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
    vfs_llv_caja = llv_en_caja;                                  /* SOMA_585_CAJA_FUERTE */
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
    caja_prepara();                                               /* SOMA_585: la carpeta de la caja fuerte, si no estaba */
    kprint("[LLAVERO] abierto\n");
    return 1;
}

int llavero_crea(const uint8_t k[32])
{
    rng_bytes(g_mk, sizeof g_mk);
    g_abierto = 1;
    if (!llv_guarda_clave(k)) { g_abierto = 0; for (int i = 0; i < 16; i++) g_mk[i] = 0; return 0; }
    caja_prepara();                                               /* SOMA_585 */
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
    if (llavero_caja_archivos() > 0) {                            /* SOMA_585: su clave se iria con el llavero */
        kprint("[LLAVERO] la caja fuerte tiene archivos: sacalos antes de quitar la contrasena (se perderian)\n");
        return 0;
    }
    if (llv_migra(0)) { kprint("[LLAVERO] no se pudo descifrar todo: se mantiene el llavero\n"); return 0; }
    g_existe = 0; g_abierto = 0;
    vfs_delete(LLV_CLAVE_ARCHIVO);
    for (int i = 0; i < 16; i++) g_mk[i] = 0;
    kprint("[LLAVERO] quitado: los archivos vuelven a estar sin cifrar\n");
    return 1;
}

/* SOMA_585_CAJA_FUERTE: la orden `caja` */
static void cput(char *o, uint32_t max, uint32_t *p, const char *s) { while (s && *s && *p + 1 < max) o[(*p)++] = *s++; if (max) o[*p < max ? *p : max - 1] = 0; }
static const char *cpal(const char *s, const char *w) { while (*s == ' ') s++; while (*w && *s == *w) { s++; w++; } if (*w || (*s && *s != ' ')) return 0; while (*s == ' ') s++; return s; }
static uint32_t clen(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static uint32_t ctok(const char *s, char *o, uint32_t cap) { uint32_t k = 0; while (s[k] && s[k] != ' ' && k + 1 < cap) { o[k] = s[k]; k++; } o[k] = 0; return k; }
static void cruta(char *o, uint32_t cap, const char *nombre) { uint32_t k = 0; for (const char *q = LLV_CAJA "/"; *q && k + 1 < cap; q++) o[k++] = *q; for (const char *q = nombre; *q && k + 1 < cap; q++) o[k++] = *q; o[k] = 0; }
/* copia de -> a por el VFS (cifrando o descifrando lo que toque) y, si borrar, quita el original. 0 = bien */
static int caja_copia(const char *de, const char *a, int borrar)
{
    uint32_t n = 0; char *b = vfs_read_alloc(de, &n);
    if (!b) return -1;
    int r = vfs_write(a, b, n) >= 0 ? 0 : -1;
    for (uint32_t i = 0; i < n; i++) b[i] = 0;
    kfree(b);
    if (!r && borrar) (void)vfs_delete(de);
    return r;
}
int llavero_caja_cmd(const char *args, char *out, uint32_t max)
{
    uint32_t p = 0; if (max) out[0] = 0;
    const char *r; char nom[120], ruta[300];
    if (!args) args = "";
    if ((r = cpal(args, "escribe"))) {                           /* caja escribe <nombre> <texto> */
        uint32_t k = ctok(r, nom, sizeof nom); const char *t = r + k; while (*t == ' ') t++;
        if (!nom[0]) { cput(out, max, &p, "Uso: caja escribe <nombre> <texto>\n"); return 1; }
        cruta(ruta, sizeof ruta, nom);
        cput(out, max, &p, vfs_write(ruta, t, clen(t)) >= 0 ? "Guardado cifrado en la caja fuerte.\n" : "No se pudo guardar (sin contrasena de sesion o la caja esta cerrada).\n");
        return 1;
    }
    if ((r = cpal(args, "lee"))) {                               /* caja lee <nombre> */
        ctok(r, nom, sizeof nom); cruta(ruta, sizeof ruta, nom);
        uint32_t n = 0; char *b = vfs_read_alloc(ruta, &n);
        if (!b) { cput(out, max, &p, "No se puede leer (no existe o la caja esta cerrada).\n"); return 1; }
        if (n > 4000) b[4000] = 0;
        cput(out, max, &p, b); cput(out, max, &p, "\n");
        for (uint32_t i = 0; i < n; i++) b[i] = 0;
        kfree(b);
        return 1;
    }
    if ((r = cpal(args, "mete"))) {                              /* caja mete <ruta de Mi unidad>: se cifra y se borra el original */
        ctok(r, ruta, sizeof ruta);
        const char *bn = ruta; for (const char *q = ruta; *q; q++) if (*q == '/') bn = q + 1;
        if (!ruta[0] || llv_toca_caja(ruta) || !*bn) { cput(out, max, &p, "Uso: caja mete /usuario/<ruta del archivo>\n"); return 1; }
        char dst[300]; cruta(dst, sizeof dst, bn);
        cput(out, max, &p, caja_copia(ruta, dst, 1) == 0 ? "Metido en la caja fuerte (cifrado) y borrado de donde estaba.\n" : "No se pudo (sin contrasena, caja cerrada o no se lee el archivo).\n");
        return 1;
    }
    if ((r = cpal(args, "saca"))) {                              /* caja saca <nombre>: descifrado a /usuario/<nombre> */
        ctok(r, nom, sizeof nom); cruta(ruta, sizeof ruta, nom);
        char dst[300]; uint32_t k = 0; for (const char *q = "/usuario/"; *q; q++) dst[k++] = *q; for (const char *q = nom; *q && k + 1 < sizeof dst; q++) dst[k++] = *q; dst[k] = 0;
        cput(out, max, &p, nom[0] && caja_copia(ruta, dst, 0) == 0 ? "Copiado sin cifrar a Mi unidad (en la caja sigue el original).\n" : "No se pudo (no existe o la caja esta cerrada).\n");
        return 1;
    }
    int n = llavero_caja_archivos();
    cput(out, max, &p, "Caja fuerte: " LLV_CAJA "\n");
    if (n < 0) { cput(out, max, &p, "  No hay Mi unidad (la caja fuerte vive en ella).\n"); return 1; }
    if (!g_existe) cput(out, max, &p, "  Sin contrasena de sesion: no se puede guardar nada en ella. Ponla con `bloqueo contrasena`.\n");
    else if (!g_abierto) cput(out, max, &p, "  Cerrada: se abre al desbloquear la sesion.\n");
    else { caja_prepara(); cput(out, max, &p, "  Abierta: lo que guardes en ella se cifra (AES-128-GCM) con la clave del llavero.\n"); }
    char b[16]; uint32_t k = 0, v = (uint32_t)(n > 0 ? n : 0); char t[12]; int m = 0; do { t[m++] = (char)('0' + v % 10); v /= 10; } while (v); while (m) b[k++] = t[--m]; b[k] = 0;
    cput(out, max, &p, "  Archivos: "); cput(out, max, &p, b);
    cput(out, max, &p, ". Los nombres no van cifrados; cada archivo, hasta 32 MB.\n");
    cput(out, max, &p, "  Uso: caja | caja escribe <nombre> <texto> | caja lee <nombre> | caja mete /usuario/<ruta> | caja saca <nombre>\n");
    return 1;
}
#endif
