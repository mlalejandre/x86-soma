/* SOMA_1204_PC_DISCO: el disco C: de SOMA PC como carpeta de SOMA (ver pc_unidad.h). Las operaciones llegan de unidades.c con el cerrojo de
 * las unidades cogido: aqui se lee y se escribe la imagen con unid_dentro_*, que no lo cogen. */
#include "pc_unidad.h"
#include "pc_fat.h"
#include "pc_juegos.h"
#include "../core/unidades.h"
#include "../core/hora.h"
#include "mem.h"

static struct pcf_vol V;                             /* con el cerrojo de las unidades */
static char g_img[256], g_quiere[256]; static int g_uso, g_solo, g_on;

static int io_l(void *c, uint32_t l, uint32_t n, void *b) { (void)c; return unid_dentro_lee(g_img, (uint64_t)l * 512u, b, n * 512u) == (int)(n * 512u) ? 0 : -1; }
static int g_libres_ok;
static int io_e(void *c, uint32_t l, uint32_t n, const void *b) { (void)c; g_libres_ok = 0; return !g_solo && unid_dentro_escribe(g_img, (uint64_t)l * 512u, b, n * 512u) >= 0 ? 0 : -1; }
static int err(int e)
{
    switch (e) {
    case PCF_E_NOENT: return EXFAT_E_NOENT; case PCF_E_IO: return EXFAT_E_IO; case PCF_E_LLENO: case PCF_E_LLENA: return EXFAT_E_NOSPC; case PCF_E_NOMBRE: return EXFAT_E_NAME;
    case PCF_E_EXISTE: return EXFAT_E_EXIST; case PCF_E_SOLO: return EXFAT_E_RO; case PCF_E_CARPETA: return EXFAT_E_ISDIR; case PCF_E_MAL: return EXFAT_E_CORRUPT; default: return e < 0 ? EXFAT_E_IO : e;
    }
}
static void fresca(void) { if (g_solo) V.c_ok = 0; }     /* encendida, DOS cambia la FAT por debajo: no fiarse de lo guardado */
static uint32_t ahora(void)                              /* fecha y hora de DOS */
{
    struct rtc_time t; hora_local(&t);
    int y = t.year < 1980 ? 1980 : t.year > 2099 ? 2099 : t.year;
    return (uint32_t)(((y - 1980) << 9 | t.month << 5 | t.day) << 16 | (t.hour << 11 | t.min << 5 | t.sec / 2));
}
static int o_tam(const char *r, uint64_t *t, int *dir) { struct pcf_ent e; fresca(); int x = pcf_busca(&V, r, &e); if (x) return err(x); if (t) *t = e.tam; if (dir) *dir = e.carpeta; return 0; }
static int o_leer(const char *r, uint64_t off, void *b, uint32_t n) { struct pcf_ent e; fresca(); int x = pcf_busca(&V, r, &e); if (x) return err(x); if (off > 0xFFFFFFFFu) return 0; if (n > 0x40000000u) n = 0x40000000u; return err(pcf_lee(&V, &e, (uint32_t)off, b, n)); }
static int o_escribir(const char *r, const void *d, uint64_t n)
{
    if (g_solo) return EXFAT_E_RO;
    if (n > 0x7FFFFFFFu) return EXFAT_E_NOSPC;
    uint32_t t = ahora(); return err(pcf_escribe(&V, r, d, (uint32_t)n, (uint16_t)(t >> 16), (uint16_t)t));
}
static int o_pon(const char *r, uint64_t off, const void *d, uint32_t n, int anade)
{
    if (g_solo) return EXFAT_E_RO;
    struct pcf_ent e; int x = pcf_busca(&V, r, &e);
    if (anade && x == PCF_E_NOENT) return o_escribir(r, d, n);
    if (x) return err(x);
    if (!anade && off + n > e.tam) return EXFAT_E_ARG;    /* como exfat_pwrite: solo dentro del archivo */
    return err(pcf_pon(&V, r, anade ? e.tam : (uint32_t)off, d, n));
}
static int o_fecha(const char *r, uint32_t dos) { return g_solo ? EXFAT_E_RO : err(pcf_fecha(&V, r, (uint16_t)(dos >> 16), (uint16_t)dos)); }
static int o_borrar(const char *r) { if (g_solo) return EXFAT_E_RO; struct pcf_ent e; int x = pcf_busca(&V, r, &e); if (x) return err(x); x = pcf_borra(&V, r); return x == PCF_E_EXISTE ? EXFAT_E_NOTEMPTY : err(x); }
static int o_mkdir(const char *r) { if (g_solo) return EXFAT_E_RO; uint32_t t = ahora(); return err(pcf_carpeta(&V, r, (uint16_t)(t >> 16), (uint16_t)t)); }
static int o_renombrar(const char *a, const char *b) { return g_solo ? EXFAT_E_RO : err(pcf_renombra(&V, a, b)); }
static int o_listar(const char *r, struct exfat_dirent *o, int max, int *total)
{
    struct pcf_ent d, e; uint32_t i = 0; int n = 0, t = 0; fresca();
    int x = pcf_busca(&V, r, &d); if (x) return err(x);
    if (!d.carpeta) return EXFAT_E_NOTDIR;
    while ((x = pcf_sigue(&V, &d, &i, &e)) == 1) {
        t++; if (n >= max || !o) continue;
        struct exfat_dirent *q = &o[n++]; uint32_t k = 0; for (; e.nombre[k] && k + 1 < sizeof q->name; k++) q->name[k] = e.nombre[k];
        q->name[k] = 0; q->size = e.tam; q->first_cluster = e.clus; q->mtime = (uint32_t)e.fecha << 16 | e.hora; q->attr = e.attr; q->is_dir = (uint8_t)e.carpeta; q->nofat = 0;
    }
    if (total) *total = t;
    return x < 0 ? err(x) : n;
}
static int o_pread(uint32_t clus, uint64_t tam, uint64_t off, void *b, uint32_t n) { struct pcf_ent e; __builtin_memset(&e, 0, sizeof e); fresca(); e.clus = clus; e.tam = (uint32_t)tam; return off >= tam ? 0 : err(pcf_lee(&V, &e, (uint32_t)off, b, n)); }
static uint32_t o_primero(const char *r) { struct pcf_ent e; return pcf_busca(&V, r, &e) ? 0 : e.clus; }
/* contar lo libre recorre la FAT entera, y Archivos lo pregunta al pintar: se guarda hasta que se escriba algo */
static uint32_t g_libres;
static void o_info(uint64_t *libre, uint64_t *total) { uint64_t c = V.spc * 512u; if (!g_libres_ok) { fresca(); g_libres = pcf_libres(&V); g_libres_ok = 1; } if (libre) *libre = g_libres * c; if (total) *total = (V.clus - 2) * c; }
static const struct unid_otro_ops OPS = { o_tam, o_leer, o_escribir, o_pon, o_fecha, o_borrar, o_mkdir, o_renombrar, o_listar, o_pread, o_primero, o_info };

int pcu_montada(void) { return g_on; }
void pcu_quiere(const char *img, int enc)
{
    uint32_t k = 0; for (; img && img[k] && k + 1 < sizeof g_quiere; k++) g_quiere[k] = img[k];
    g_quiere[k] = 0; g_uso = enc;
    pcu_mira();
}
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
/* con el cerrojo cogido (unid_con_cerrojo) */
static void reconcilia(void *a)
{
    (void)a;
    uint64_t t = 0; int dir = 0, hay = g_quiere[0] && !unid_dentro_tam(g_quiere, &t, &dir) && !dir;
    if (g_on && (!hay || !igual(g_img, g_quiere) || g_solo != g_uso)) { unid_otro_pon(0); g_on = 0; }
    if (g_on || !hay) return;
    for (uint32_t k = 0; k < sizeof g_img; k++) g_img[k] = g_quiere[k];
    g_solo = g_uso;
    struct pcf_io io = { 0, io_l, g_solo ? 0 : io_e, (uint32_t)(t / 512u) };
    if (pcf_monta(&V, &io)) return;                      /* sin formato (o con uno que no es FAT): solo lo ve DOS */
    g_libres_ok = 0; g_on = 1; unid_otro_pon(&OPS);
}
void pcu_mira(void) { unid_con_cerrojo(reconcilia, 0); }

struct pide_j { struct pcj *o; int max, n; };
static void juegos(void *a) { struct pide_j *p = (struct pide_j *)a; fresca(); p->n = g_on ? pcj_escanea(&V, p->o, p->max) : -1; }
int pcu_juegos(struct pcj *o, int max) { struct pide_j p = { o, max, -1 }; unid_con_cerrojo(juegos, &p); return p.n; }
int pcu_crea(const char *img, uint32_t cil, int (*avance)(int pc))
{
    if (cil < 20 || cil > 1024) return EXFAT_E_ARG;
    const uint32_t P = 2048; uint32_t tot = cil * PCF_CIL_SECT, ocupa = pcf_nuevo_ocupa(cil); int e = 0;
    uint8_t *b = (uint8_t *)kmalloc(P * 512u); if (!b) return EXFAT_E_NOMEM;
    uint32_t serie = ahora() ^ (uint32_t)hora_utc_seg();
    for (uint32_t l = 0; l < tot && !e; l += P) {
        uint32_t n = tot - l < P ? tot - l : P;
        for (uint32_t i = 0; i < n; i++) if (l + i < ocupa) (void)pcf_nuevo(cil, serie, l + i, b + i * 512u); else __builtin_memset(b + i * 512u, 0, 512);
        e = l ? unid_anadir(img, b, n * 512u, 0) : unid_escribir(img, b, n * 512u, 0);
        if (!e && avance && avance((int)((uint64_t)(l + n) * 100u / tot))) e = EXFAT_E_ARG;
    }
    kfree(b);
    if (e) (void)unid_borrar(img, 0);
    return e;
}
