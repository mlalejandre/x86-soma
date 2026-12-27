/* SOMA_1224_MAC_VENTANA: ver mac_comparte.h. La usa un solo hilo a la vez (el de la maquina, o la ventana antes de encenderla). */
#include "mac_comparte.h"
#include "mac_hfs.h"
#include "unidades.h"
#include "mem.h"

#define RUTA   320
#define MAX_E  1500u                                /* archivos y carpetas */
#define MAX_A  (512u << 20)                         /* lo que mide como mucho uno */
#define LIBRE  (32u << 20)
#define MAX_T  (96u << 20)                          /* lo que puede escribir el Mac de una vez, en memoria */
struct org { uint32_t nom, padre, b_d, b_r; uint8_t bin; };      /* el archivo de SOMA: su nombre (en g_nom), su carpeta (indice + 1), donde empieza cada parte y si es MacBinary */
static struct mhf_vol V; static struct org *g_o; static char *g_nom; static uint32_t g_nn, g_nc, g_escrito;
static uint32_t sl(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static int une(char *d, const char *s) { uint32_t n = sl(d), k = sl(s); if (n + k + 1 >= RUTA) return -1; for (uint32_t i = 0; i <= k; i++) d[n + i] = s[i]; return 0; }
static uint32_t baja(uint32_t c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int igual(const char *a, const char *b) { while (*a && baja((uint8_t)*a) == baja((uint8_t)*b)) { a++; b++; } return !*a && !*b; }      /* como los compara el Mac */
void mco_carpetas(void) { (void)unid_mkdir(MCO_RAIZ, 0); (void)unid_mkdir(MCO_ROM, 0); (void)unid_mkdir(MCO_CARPETA, 0); }
static int ruta_de(uint32_t i, char *r)             /* la de la entrada i, en SOMA */
{
    uint32_t p[16], n = 0; for (uint32_t k = i + 1; k; k = g_o[k - 1].padre) { if (n == 16) return -1; p[n++] = k - 1; }
    r[0] = 0; if (une(r, MCO_CARPETA)) return -1;
    while (n) if (une(r, "/") || une(r, g_nom + g_o[p[--n]].nom)) return -1;
    return 0;
}
static int lee(void *x, const struct mhf_ent *e, int rec, uint32_t off, uint8_t *b, uint32_t n)
{
    (void)x; char r[RUTA]; uint32_t i = e->origen; if (i >= V.n || ruta_de(i, r)) return -1; return unid_leer(r, (uint64_t)(rec ? g_o[i].b_r : g_o[i].b_d) + off, b, n) == (int)n ? 0 : -1;
}
static void *pide(uint32_t n) { if (g_escrito + n > MAX_T) return 0; g_escrito += n; return kmalloc(n); }
void mco_suelta(void)
{
    if (V.tr) { for (uint32_t i = 0; i < V.n_tr; i++) if (V.tr[i]) kfree(V.tr[i]); kfree(V.tr); }
    if (V.meta) kfree(V.meta);
    if (V.e) kfree(V.e);
    if (g_o) kfree(g_o);
    if (g_nom) kfree(g_nom);
    memset(&V, 0, sizeof V); g_o = 0; g_nom = 0; g_nn = g_nc = g_escrito = 0;
}
static int nombre(const char *s)                    /* lo guarda: su sitio, o -1 */
{
    uint32_t k = sl(s) + 1; if (g_nn + k > g_nc) { uint32_t c = g_nc * 2 + k + 16384; char *q = (char *)kmalloc(c); if (!q) return -1; if (g_nom) { memcpy(q, g_nom, g_nn); kfree(g_nom); } g_nom = q; g_nc = c; }
    memcpy(g_nom + g_nn, s, k); g_nn += k; return (int)(g_nn - k);
}
static void distinto(uint32_t i)                    /* en el Mac, dos archivos no se pueden llamar igual cambiando mayusculas ni con las mismas 31 letras */
{
    struct mhf_ent *e = &V.e[i]; char antes[MHF_NOM + 1]; for (uint32_t v = 2; v < 100; v++) {
        uint32_t j = 0; while (j < i && !(V.e[j].padre == e->padre && igual(V.e[j].nom, e->nom))) j++;
        if (j == i) return;
        char b[MHF_NOM + 1], q[4]; uint32_t n = sl(e->nom), p = n, k = 0; if (v == 2) memcpy(antes, e->nom, sizeof antes); else { memcpy(e->nom, antes, sizeof antes); n = p = sl(e->nom); }
        for (uint32_t x = n; x-- > 1 && n - x <= 5; ) if (e->nom[x] == '.') { p = x; break; }      /* el numero, delante de la terminacion */
        q[k++] = ' '; if (v > 9) q[k++] = (char)('0' + v / 10);
        q[k++] = (char)('0' + v % 10); uint32_t c = n - p, m = p + k + c > MHF_NOM ? MHF_NOM - k - c : p; memcpy(b, e->nom, m); memcpy(b + m, q, k); memcpy(b + m + k, e->nom + p, c); b[m + k + c] = 0; memcpy(e->nom, b, m + k + c + 1);
    }
}
/* las entradas de una carpeta (d: indice + 1; 0, la raiz) */
static int lista(uint32_t d, struct exfat_dirent *de, int max, uint32_t fecha, uint64_t *suma)
{
    char r[RUTA]; r[0] = 0; if (d ? ruta_de(d - 1, r) : une(r, MCO_CARPETA)) return 0;
    int tot = 0, n = unid_listar(r, de, max, &tot); if (n < 0) return d ? 0 : -1;
    for (int k = 0; k < n && V.n < MAX_E; k++) {
        if (de[k].name[0] == '.' || (!de[k].is_dir && de[k].size > MAX_A)) continue;
        uint32_t i = V.n; struct mhf_ent *e = &V.e[i]; memset(e, 0, sizeof *e); int q = nombre(de[k].name); if (q < 0) return -1;
        g_o[i].nom = (uint32_t)q; g_o[i].padre = d; g_o[i].b_d = g_o[i].b_r = 0; g_o[i].bin = 0; e->padre = d; e->origen = i; e->dir = de[k].is_dir; e->fecha = fecha; char s[RUTA]; if (ruta_de(i, s)) continue;
        mhf_a_mac(de[k].name, e->nom);
        if (!e->dir) {
            uint8_t h[128]; struct mhf_ent m; memset(&m, 0, sizeof m); uint32_t t = (uint32_t)de[k].size, l = sl(de[k].name); e->datos = t; mhf_adivina(de[k].name, &e->tipo, &e->creador);
            if (t >= 128 && l > 4 && igual(de[k].name + l - 4, ".bin") && unid_leer(s, 0, h, 128) == 128 && mhf_macbin(h, t, &m)) {
                memcpy(e->nom, m.nom, sizeof e->nom); e->tipo = m.tipo; e->creador = m.creador; e->marcas = (uint16_t)(m.marcas & ~0x4100u); e->datos = m.datos; e->recursos = m.recursos; if (m.fecha) e->fecha = m.fecha;
                g_o[i].bin = 1; g_o[i].b_d = 128; g_o[i].b_r = 128 + ((m.datos + 127) & ~127u);
            }
            *suma += e->datos + e->recursos + 65536u;
        }
        V.n++; distinto(i);
    }
    return 0;
}
int mco_monta(uint32_t fecha)
{
    mco_suelta(); mco_carpetas();
    struct exfat_dirent *de = (struct exfat_dirent *)kmalloc(512 * sizeof *de); V.e = (struct mhf_ent *)kmalloc(MAX_E * sizeof *V.e); g_o = (struct org *)kmalloc(MAX_E * sizeof *g_o);
    uint64_t suma = 0; int mal = !de || !V.e || !g_o; if (!mal) mal = lista(0, de, 512, fecha, &suma);
    for (uint32_t i = 0; i < V.n && !mal; i++) if (V.e[i].dir) mal = lista(i + 1, de, 512, fecha, &suma);
    if (de) kfree(de);
    if (!mal) {
        while (V.n && suma > (1900ull << 20)) { V.n--; if (!V.e[V.n].dir) suma -= V.e[V.n].datos + V.e[V.n].recursos + 65536u; }      /* un volumen no pasa de 2 GB */
        V.sect = (uint32_t)((suma + LIBRE) >> 9) & ~7u; uint32_t m = mhf_meta(V.sect, V.n); V.n_tr = V.sect / 8 + 1; V.lee = lee;
        V.meta = m ? (uint8_t *)kmalloc(m) : 0; V.tr = (uint8_t **)kmalloc(V.n_tr * sizeof *V.tr); if (V.tr) memset(V.tr, 0, V.n_tr * sizeof *V.tr);
        mal = !V.meta || !V.tr || mhf_haz(&V, "Compartida", fecha);
    }
    if (mal) { mco_suelta(); return -1; }
    return (int)V.sect;
}
uint32_t mco_sectores(void) { return V.meta ? V.sect : 0; }
uint32_t mco_archivos(void) { uint32_t k = 0; for (uint32_t i = 0; i < V.n; i++) k += !V.e[i].dir; return k; }
int mco_lee(uint32_t s, uint32_t n, uint8_t *b) { return V.meta ? mhf_lee(&V, s, n, b) : -1; }
int mco_escribe(uint32_t s, uint32_t n, const uint8_t *b) { return V.meta ? mhf_escribe(&V, s, n, b, pide) : -1; }

/* ---------------------------------------------------------------- de vuelta */
#define MAX_R 4096u
struct vuelta { struct mhf_lector l; struct mhf_ent *e; uint32_t n; uint8_t *b, *c; };
#define TROZO 32768u
static int sector(void *x, uint32_t s, uint8_t *b) { (void)x; return mhf_lee(&V, s, 1, b); }
static int junta(void *x, const struct mhf_ent *e) { struct vuelta *u = (struct vuelta *)x; if (u->n < MAX_R) u->e[u->n++] = *e; return 0; }
/* la entrada de SOMA de la que salio e: mismo nombre y misma carpeta (po: la de SOMA, indice + 1). El numero de e, si no la ha cambiado de sitio, tambien vale. -1: es nueva */
static int origen(const struct mhf_ent *e, uint32_t po) { for (uint32_t i = 0; i < V.n; i++) if (V.e[i].padre == po && V.e[i].dir == e->dir && igual(V.e[i].nom, e->nom)) return (int)i; return -1; }
/* la carpeta id del volumen: su ruta en SOMA (se crea si es nueva) y *po, de cual salio (0: la raiz; -1: es nueva). -1: es de las que no se guardan */
static int carpeta(struct vuelta *u, uint32_t id, char *r, int64_t *po, int prof)
{
    if (id == 2) { r[0] = 0; *po = 0; return une(r, MCO_CARPETA); }
    if (prof > 14) return -1;
    uint32_t i = 0; while (i < u->n && !(u->e[i].dir && u->e[i].id == id)) i++;
    if (i == u->n || igual(u->e[i].nom, "Trash") || igual(u->e[i].nom, "Temporary Items") || carpeta(u, u->e[i].padre, r, po, prof + 1)) return -1;
    if (igual(u->e[i].nom, "Desktop Folder") && u->e[i].padre == 2) { *po = -1; return 0; }      /* lo que se deja en el escritorio, con lo demas */
    int o = *po < 0 ? -1 : origen(&u->e[i], (uint32_t)*po); char n[128]; if (une(r, "/")) return -1;
    if (o >= 0) { *po = o + 1; return une(r, g_nom + g_o[o].nom); }
    *po = -1; mhf_de_mac(u->e[i].nom, n, sizeof n); if (une(r, n)) return -1;
    uint64_t t; int dir = 0; if (unid_tam(r, &t, &dir)) return unid_mkdir(r, 0) < 0 ? -1 : 0;
    return dir ? 0 : -1;
}
static int tocado(const struct mhf_ent *e)          /* 1: el Mac ha escrito encima de alguno de sus trozos (o tiene mas de tres: no se sabe) */
{
    for (int r = 0; r < 2; r++) {
        uint32_t t = r ? e->recursos : e->datos, k = 0, bs = V.bloque / 512; for (int i = 0; i < 6; i += 2) { k += e->ext[r][i + 1]; for (uint32_t s = V.bl0 + e->ext[r][i] * bs, f = s + e->ext[r][i + 1] * bs; s < f; s += 1) if (s / 8 < V.n_tr && V.tr[s / 8]) return 1; }
        if ((uint64_t)k * V.bloque < t) return 1;
    }
    return 0;
}
static int cambiado(struct vuelta *u, const struct mhf_ent *e, uint32_t o)
{
    const struct mhf_ent *a = &V.e[o]; if (a->datos != e->datos || a->recursos != e->recursos) return 1;
    if (!tocado(e)) return 0;
    for (int r = 0; r < 2; r++) for (uint32_t p = 0, t = r ? e->recursos : e->datos; p < t; p += TROZO) { uint32_t k = t - p < TROZO ? t - p : TROZO; if (mhf_saca(&u->l, e, r, p, u->b, k)) return 0; if (lee(0, a, r, p, u->c, k) || memcmp(u->b, u->c, k)) return 1; }
    return 0;
}
static int guarda(struct vuelta *u, const struct mhf_ent *e, const char *r, int bin)      /* primero aparte, y luego a su sitio: el que se cambia puede ser el que se esta leyendo */
{
    static const char T[] = MCO_RAIZ "/recibiendo.tmp"; uint8_t h[128]; int mal; memset(u->b, 0, 128);
    if (bin) { mhf_macbin_haz(e, h); mal = unid_escribir(T, h, 128, 0) < 0; } else mal = unid_escribir(T, u->b, 0, 0) < 0;
    for (int f = 0; f < (bin ? 2 : 1) && !mal; f++) {
        uint32_t t = f ? e->recursos : e->datos; for (uint32_t p = 0; p < t && !mal; p += TROZO) { uint32_t k = t - p < TROZO ? t - p : TROZO; mal = mhf_saca(&u->l, e, f, p, u->b, k) || unid_anadir(T, u->b, k, 0) < 0; }
        if (bin && (t & 127) && !mal) { memset(u->b, 0, 128); mal = unid_anadir(T, u->b, 128 - (t & 127), 0) < 0; }
    }
    uint64_t t; int dir = 0; if (!mal && !unid_tam(r, &t, &dir)) mal = dir || unid_borrar(r, 0) < 0;
    if (!mal) mal = unid_renombrar(T, r, 0) < 0;
    if (mal) (void)unid_borrar(T, 0);
    return mal ? -1 : 0;
}
int mco_recoge(void)
{
    if (!V.meta || !g_escrito) return 0;
    struct vuelta *u = (struct vuelta *)kmalloc(sizeof *u); int hechos = 0, mal = 0; if (!u) return -1;
    memset(u, 0, sizeof *u); u->l.sector = sector; u->e = (struct mhf_ent *)kmalloc(MAX_R * sizeof *u->e); u->b = (uint8_t *)kmalloc(TROZO); u->c = (uint8_t *)kmalloc(TROZO);
    if (!u->e || !u->b || !u->c || mhf_abre(&u->l) || mhf_recorre(&u->l, junta, u) < 0) mal = 1;
    for (uint32_t i = 0; i < u->n && !mal; i++) {
        const struct mhf_ent *e = &u->e[i]; char r[RUTA], n[140]; int64_t po = 0;
        if (e->dir) { if (!igual(e->nom, "Desktop Folder")) (void)carpeta(u, e->id, r, &po, 0); continue; }
        if (e->marcas & 0x4000) continue;                                 /* los invisibles son del Finder */
        if (igual(e->nom, "Desktop") || igual(e->nom, "Desktop DB") || igual(e->nom, "Desktop DF") || carpeta(u, e->padre, r, &po, 0)) continue;
        int o = po < 0 ? -1 : origen(e, (uint32_t)po); if (o >= 0 && !cambiado(u, e, (uint32_t)o)) continue;
        int bin; uint32_t t, c; if (o >= 0) { bin = g_o[o].bin; if (!bin && e->recursos) o = -1; }
        mhf_de_mac(e->nom, n, sizeof n - 8); if (o < 0) { mhf_adivina(n, &t, &c); bin = e->recursos || (e->tipo != 0x54455854u && e->tipo != t); }      /* con recursos, o de un tipo que por el nombre no se sabria: en MacBinary */
        uint32_t b = sl(r); if (une(r, "/")) { mal = 1; break; }
        if (o >= 0) { if (une(r, g_nom + g_o[o].nom)) continue; }
        else for (int v = 1; v < 100; v++) {                               /* sin pisar nada */
            r[b + 1] = 0; if (v > 1) { char k[5] = { ' ', 0, 0, 0, 0 }; int q = 1; if (v > 9) k[q++] = (char)('0' + v / 10); k[q] = (char)('0' + v % 10); if (une(r, n) || une(r, k)) break; } else if (une(r, n)) break;
            uint64_t z; int dir; if (bin && une(r, ".bin")) break;
            if (unid_tam(r, &z, &dir)) break;
        }
        if (guarda(u, e, r, bin)) { mal = 1; break; }
        hechos++;
    }
    if (u->e) kfree(u->e);
    if (u->b) kfree(u->b);
    if (u->c) kfree(u->c);
    kfree(u); return mal ? -1 : hechos;
}
