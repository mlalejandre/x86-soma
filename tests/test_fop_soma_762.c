/* SOMA_762_MOTOR_ARCHIVOS: el motor de copiar y mover con las operaciones de SOMA (src/apps/fop_soma.c) sobre unidades exFAT de
 * verdad (src/core/unidades.c + exfat.c, en memoria): Mi unidad, MODELOS con su carpeta de ROM y un pendrive. RamFS, la caja
 * fuerte (cifrada: aqui con una marca delante) y lo demas del VFS son de mentira, lo justo para lo que usa fop_soma.c. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "unidades.h"
#include "exfat.h"
#include "fs.h"
#include "llavero.h"
#include "fop.h"
#include "fop_soma.h"
#include "medios.h"
#include "bigfs_glue.h"
#include "gui_arrastre.h"   /* SOMA_764_ARRASTRAR: arr_copia */

static int ok_n, fallos_n;
#define CK(c, ...) do { if (c) ok_n++; else { fallos_n++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* ---- el nucleo, de mentira */
static long vivos;
void *kmalloc(size_t n) { vivos++; return malloc(n ? n : 1); }
void kfree(void *p) { if (p) { vivos--; free(p); } }
static int cedidas;
void thread_preempt_point(void) { cedidas++; }

/* RamFS: 64 archivos en memoria */
struct ram { char nombre[FS_NAME_MAX]; char *d; uint32_t n; int usado; };
static struct ram ram[64];
static struct ram *ram_busca(const char *n) { for (int i = 0; i < 64; i++) if (ram[i].usado && !strcmp(ram[i].nombre, n)) return &ram[i]; return 0; }
static int empieza(const char *s, const char *p) { return !strncmp(s, p, strlen(p)); }
static int en_caja(const char *n) { return empieza(n, LLV_CAJA) && (n[strlen(LLV_CAJA)] == '/' || !n[strlen(LLV_CAJA)]); }
int vfs_es_usb(const char *n) { return n && empieza(n, "/usb") && (n[4] == 0 || n[4] == '/'); }
static int es_unid(const char *n) { return unid_ruta(n, 0) >= 0; }
int vfs_size(const char *n)
{
    if (es_unid(n)) { uint64_t t = 0; int d = 0; return unid_tam(n, &t, &d) || d ? -1 : (int)t; }
    struct ram *r = ram_busca(n); return r ? (int)r->n : -1;
}
/* la caja: en el disco "SOMALLV1" + contenido; se descifra al leer */
char *vfs_read_alloc(const char *n, uint32_t *len)
{
    if (es_unid(n)) {
        uint64_t t = 0; int d = 0;
        if (unid_tam(n, &t, &d) || d) return 0;
        char *b = (char *)kmalloc(t + 1);
        if (unid_leer(n, 0, b, (uint32_t)t) != (int)t) { kfree(b); return 0; }
        b[t] = 0;
        if (en_caja(n)) { if (t < 8 || memcmp(b, "SOMALLV1", 8)) { kfree(b); return 0; } memmove(b, b + 8, t - 8); t -= 8; b[t] = 0; }
        *len = (uint32_t)t; return b;
    }
    struct ram *r = ram_busca(n); if (!r) return 0;
    char *b = (char *)kmalloc(r->n + 1); memcpy(b, r->d, r->n); b[r->n] = 0; *len = r->n; return b;
}
int vfs_write(const char *n, const char *d, uint32_t l)
{
    if (es_unid(n)) {
        if (en_caja(n)) { char *e = malloc(l + 8); memcpy(e, "SOMALLV1", 8); memcpy(e + 8, d, l); int r = unid_escribir(n, e, l + 8, 0); free(e); return r ? -1 : (int)l; }
        return unid_escribir(n, d, l, 0) ? -1 : (int)l;
    }
    if (vfs_es_usb(n) || strlen(n) >= FS_NAME_MAX) return -1;
    struct ram *r = ram_busca(n);
    if (!r) for (int i = 0; i < 64 && !r; i++) if (!ram[i].usado) { r = &ram[i]; memset(r, 0, sizeof *r); r->usado = 1; strcpy(r->nombre, n); }
    if (!r) return -1;
    free(r->d); r->d = malloc(l + 1); memcpy(r->d, d, l); r->n = l; return (int)l;
}
int vfs_delete(const char *n) { struct ram *r = ram_busca(n); if (!r) return -1; free(r->d); r->d = 0; r->usado = 0; return 0; }
int vfs_format_list_ext(int todo, const char *dir, char *out, uint32_t max)
{
    (void)todo; (void)dir; uint32_t p = 0;
    p += (uint32_t)snprintf(out + p, max - p, "Archivos: ");
    int primero = 1;
    for (int i = 0; i < 64; i++) if (ram[i].usado) { p += (uint32_t)snprintf(out + p, max - p, "%s%s", primero ? "" : ", ", ram[i].nombre); primero = 0; }
    return (int)p;
}
int vfs_read_at(const char *n, uint64_t off, void *buf, uint32_t k) { (void)n; (void)off; (void)buf; (void)k; return -1; }   /* solo FAT */
const struct vfs_medios_ops *vfs_medios;
int (*vfs_llv_ruta)(const char *name);
static int caja(const char *n) { return en_caja(n); }
int (*vfs_llv_caja)(const char *name) = caja;
int medios_fat_listar(const char *r, struct fat_dirent *o, int m, int *t) { (void)r; (void)o; (void)m; (void)t; return -1; }
struct bigfs *bigfs_sys(int *e) { if (e) *e = -1; return 0; }
int bigfs_lookup(struct bigfs *f, const char *p, uint32_t *i) { (void)f; (void)p; (void)i; return -1; }
int bigfs_stat(struct bigfs *f, uint32_t i, struct bigfs_stat *s) { (void)f; (void)i; (void)s; return -1; }
int bigfs_readdir(struct bigfs *f, uint32_t d, uint32_t *c, struct bigfs_stat *s) { (void)f; (void)d; (void)c; (void)s; return -1; }
int64_t bigfs_read(struct bigfs *f, uint32_t i, uint64_t o, void *b, uint64_t l) { (void)f; (void)i; (void)o; (void)b; (void)l; return -1; }
int64_t bigfs_write(struct bigfs *f, uint32_t i, uint64_t o, const void *b, uint64_t l) { (void)f; (void)i; (void)o; (void)b; (void)l; return -1; }
int bigfs_create(struct bigfs *f, const char *p, uint32_t *i) { (void)f; (void)p; (void)i; return -1; }
int bigfs_unlink(struct bigfs *f, const char *p) { (void)f; (void)p; return -1; }
int bigfs_mkdir(struct bigfs *f, const char *p) { (void)f; (void)p; return -1; }
int bigfs_rmdir(struct bigfs *f, const char *p) { (void)f; (void)p; return -1; }
int bigfs_rename(struct bigfs *f, const char *a, const char *b) { (void)f; (void)a; (void)b; return -1; }

/* ---- discos */
#define SEC 65536u                                         /* 32 MiB por disco */
struct disco { uint8_t *d; };
static int d_rd(void *c, uint64_t lba, uint32_t n, void *b) { struct disco *k = c; if (lba + n > SEC) return -1; memcpy(b, k->d + lba * 512, (size_t)n * 512); return 0; }
static int d_wr(void *c, uint64_t lba, uint32_t n, const void *b) { struct disco *k = c; if (lba + n > SEC) return -1; memcpy(k->d + lba * 512, b, (size_t)n * 512); return 0; }
static void *al(uint32_t n) { return malloc(n); }
static uint32_t ahora(void) { return (46u << 25) | (11u << 21) | (27u << 16); }

static void escribe(const char *r, uint32_t n, unsigned semilla)
{
    uint8_t *b = malloc(n ? n : 1);
    for (uint32_t i = 0; i < n; i++) b[i] = (uint8_t)((i * 2654435761u + semilla) >> 11);
    if (unid_escribir(r, b, n, 1)) printf("no se pudo preparar %s\n", r);
    free(b);
}
static int igual_unid(const char *a, const char *b)
{
    uint64_t ta = 0, tb = 0; int da = 0, db = 0;
    if (unid_tam(a, &ta, &da) || unid_tam(b, &tb, &db) || da || db || ta != tb) return 0;
    uint8_t *x = malloc(ta + 1), *y = malloc(tb + 1);
    int r = unid_leer(a, 0, x, (uint32_t)ta) == (int)ta && unid_leer(b, 0, y, (uint32_t)tb) == (int)tb && !memcmp(x, y, ta);
    free(x); free(y);
    return r;
}
static int existe(const char *r) { uint64_t t; int d; return unid_tam(r, &t, &d) == 0; }
static int es_txt(const char *r, const char *txt)
{
    char b[256] = { 0 }; uint64_t t = 0; int d = 0;
    return unid_tam(r, &t, &d) == 0 && !d && t == strlen(txt) && unid_leer(r, 0, b, (uint32_t)t) == (int)t && !memcmp(b, txt, t);
}

static struct fop_ops O;
static int respuesta = FOP_D_AMBOS;
static int pregunta(struct fop_trabajo *t, const char *r, int d) { (void)t; (void)r; (void)d; return respuesta; }
static int haz(int modo, const char *de, const char *a, struct fop_trabajo *t)
{
    static const char *f[1]; f[0] = de;
    memset(t, 0, sizeof *t);
    t->o = &O; t->modo = modo; t->fuentes = f; t->nf = 1; t->destino = a; t->pregunta = pregunta; t->trozo = 65536;
    return fop_haz(t);
}

int main(void)
{
    static struct disco dk[3]; struct exfat_io io[3];
    const char *et[3] = { "USUARIO", "MODELOS", "KINGSTON" };
    for (int i = 0; i < 3; ++i) {
        dk[i].d = calloc(SEC, 512);
        struct exfat_io x = { d_rd, d_wr, &dk[i], al, free, ahora }; io[i] = x;
        CK(exfat_format(&io[i], 0, SEC, et[i], 0x1234u + (uint32_t)i) == 0, "formatear %s", et[i]);
    }
    CK(unid_montar(UNID_USUARIO, &io[0], SEC) == 0 && unid_montar(UNID_MODELOS, &io[1], SEC) == 0, "montar USUARIO y MODELOS");
    CK(unid_montar_ext(UNID_EXT0, &io[2], SEC, "KINGSTON") == 0, "montar /usb/KINGSTON");
    unid_mkdir("/usuario/Juegos", 1); unid_mkdir("/usuario/Juegos/SNES", 1);
    escribe("/usuario/Juegos/SNES/grande.sfc", 3u * 1024u * 1024u + 123u, 1);
    escribe("/usuario/Juegos/SNES/chico.sfc", 1000, 2);
    escribe("/usuario/Juegos/leeme.txt", 0, 3);
    unid_mkdir("/modelos/roms", 1); unid_mkdir("/modelos/roms/snes", 1);
    escribe("/modelos/modelo.gguf", 4096, 9);
    CK(fop_soma_abre(&O) == 0, "abrir las operaciones");

    /* que se puede tocar */
    CK(fop_soma_escribible("/usuario/x") && fop_soma_escribible("/modelos/roms/snes") && fop_soma_escribible("/usb/KINGSTON/a") && fop_soma_escribible("/tmp/a"),
       "Mi unidad, la carpeta de ROM, el USB y /tmp");
    CK(!fop_soma_escribible("/modelos/modelo.gguf") && !fop_soma_escribible("/modelos") && !fop_soma_escribible("/modelos/roms/../x") && !fop_soma_escribible("/etc/a"),
       "ni los modelos ni el sistema");
    CK(fop_soma_es_big("/big") && fop_soma_es_big("/big/a") && !fop_soma_es_big("/bigote"), "el prefijo de BIGFS");
    /* SOMA_764_ARRASTRAR: arrastrar mueve en el mismo disco y copia entre discos; Ctrl copia, Mayus mueve */
    CK(fop_soma_mismo_disco("/usuario/a", "/usuario/Fotos/b") && fop_soma_mismo_disco("/tmp/a", "/tmp/b/c") && fop_soma_mismo_disco("/big/a", "/big"),
       "el mismo disco: Mi unidad, RamFS, BIGFS");
    CK(!fop_soma_mismo_disco("/usuario/a", "/modelos/roms/a") && !fop_soma_mismo_disco("/usuario/a", "/usb/KINGSTON/a") && !fop_soma_mismo_disco("/usuario/a", "/tmp")
       && !fop_soma_mismo_disco("/tmp/a", "/big/a") && !fop_soma_mismo_disco(0, "/tmp"), "discos distintos");
    CK(arr_copia(1, 1, 0, 0) == 0 && arr_copia(0, 1, 0, 0) == 1, "sin teclas: mueve en el mismo disco, copia entre discos");
    CK(arr_copia(1, 1, 1, 0) == 1 && arr_copia(0, 1, 0, 1) == 0 && arr_copia(1, 1, 1, 1) == 1, "Ctrl copia, Mayus mueve (con las dos, copia)");
    CK(arr_copia(1, 0, 0, 1) == 1, "lo que no se puede cambiar (un USB FAT, los modelos) siempre se copia");

    struct fop_trabajo t; int r;
    /* 1. una carpeta de Mi unidad a la carpeta de ROM (otro volumen): por trozos */
    r = haz(FOP_COPIAR, "/usuario/Juegos/SNES", "/modelos/roms/snes", &t);
    CK(r == FOP_BIEN, "copiar a la carpeta de ROM: %d (%s)", r, t.error);
    CK(igual_unid("/usuario/Juegos/SNES/grande.sfc", "/modelos/roms/snes/SNES/grande.sfc") && igual_unid("/usuario/Juegos/SNES/chico.sfc", "/modelos/roms/snes/SNES/chico.sfc"),
       "las ROM, iguales");
    CK(t.bytes_tot == 3u * 1024u * 1024u + 123u + 1000u && t.bytes_hechos == t.bytes_tot && cedidas > 40, "progreso y cede (%d)", cedidas);

    /* 2. mover dentro de Mi unidad: renombrar */
    unid_mkdir("/usuario/Otra", 1);
    r = haz(FOP_MOVER, "/usuario/Juegos/SNES", "/usuario/Otra", &t);
    CK(r == FOP_BIEN && existe("/usuario/Otra/SNES/grande.sfc") && !existe("/usuario/Juegos/SNES") && t.arch_tot == 1, "mover = renombrar");

    /* 3. mover de la carpeta de ROM a Mi unidad: copiar y borrar */
    r = haz(FOP_MOVER, "/modelos/roms/snes/SNES", "/usuario/Juegos", &t);
    CK(r == FOP_BIEN && igual_unid("/usuario/Juegos/SNES/grande.sfc", "/usuario/Otra/SNES/grande.sfc") && !existe("/modelos/roms/snes/SNES"),
       "mover entre volumenes: %d (%s)", r, t.error);

    /* 4. la parte de los modelos no se toca */
    r = haz(FOP_COPIAR, "/usuario/Juegos/leeme.txt", "/modelos", &t);
    CK(r == FOP_E_DESTINO && !existe("/modelos/leeme.txt"), "no se pega junto a los modelos: %d", r);
    r = haz(FOP_MOVER, "/modelos/modelo.gguf", "/usuario", &t);
    CK(r == FOP_BIEN && existe("/modelos/modelo.gguf") && existe("/usuario/modelo.gguf") && t.sin_borrar == 1, "un modelo se copia pero no se borra");

    /* 5. al pendrive y en la misma carpeta */
    r = haz(FOP_COPIAR, "/usuario/Juegos", "/usb/KINGSTON", &t);
    CK(r == FOP_BIEN && igual_unid("/usb/KINGSTON/Juegos/SNES/chico.sfc", "/usuario/Juegos/SNES/chico.sfc") && existe("/usb/KINGSTON/Juegos/leeme.txt"), "al USB");
    r = haz(FOP_COPIAR, "/usb/KINGSTON/Juegos/leeme.txt", "/usb/KINGSTON/Juegos", &t);
    CK(r == FOP_BIEN && existe("/usb/KINGSTON/Juegos/leeme (copia).txt"), "pegar en la misma carpeta");

    /* 6. reemplazar en el mismo volumen sin perder el original si algo falla (aqui no falla) */
    unid_escribir("/usuario/a.txt", "nuevo", 5, 0); unid_mkdir("/usuario/D", 0); unid_escribir("/usuario/D/a.txt", "viejo", 5, 0);
    respuesta = FOP_D_REEMPLAZAR;
    r = haz(FOP_COPIAR, "/usuario/a.txt", "/usuario/D", &t);
    CK(r == FOP_BIEN && es_txt("/usuario/D/a.txt", "nuevo") && !existe("/usuario/D/.~a.txt.soma-tmp"), "reemplazar con exFAT");
    unid_escribir("/usuario/D/a.txt", "viejo", 5, 0);
    r = haz(FOP_MOVER, "/usuario/a.txt", "/usuario/D", &t);
    CK(r == FOP_BIEN && es_txt("/usuario/D/a.txt", "nuevo") && !existe("/usuario/a.txt"), "mover encima con exFAT");

    /* 7. la caja fuerte: se cifra al entrar y se descifra al salir (enteros) */
    unid_mkdir(LLV_CAJA, 0);
    unid_escribir("/usuario/secreto.txt", "mi secreto", 10, 0);
    r = haz(FOP_COPIAR, "/usuario/secreto.txt", LLV_CAJA, &t);
    { uint32_t n = 0; char *b = vfs_read_alloc(LLV_CAJA "/secreto.txt", &n); uint64_t tc = 0; int d = 0; unid_tam(LLV_CAJA "/secreto.txt", &tc, &d);
      CK(r == FOP_BIEN && b && n == 10 && !memcmp(b, "mi secreto", 10) && tc == 18, "a la caja: cifrado (%llu bytes en disco)", (unsigned long long)tc); kfree(b); }
    unid_borrar("/usuario/secreto.txt", 0);
    r = haz(FOP_MOVER, LLV_CAJA "/secreto.txt", "/usuario", &t);
    CK(r == FOP_BIEN && es_txt("/usuario/secreto.txt", "mi secreto") && !existe(LLV_CAJA "/secreto.txt"), "de la caja: descifrado y sin renombrar");

    /* 8. RamFS (/tmp): archivos y carpetas de mentira (marca .dir) */
    r = haz(FOP_COPIAR, "/usuario/Juegos/SNES/chico.sfc", "/tmp", &t);
    CK(r == FOP_E_DESTINO, "/tmp no existe todavia como carpeta: %d", r);
    vfs_write("/tmp/.dir", "", 0);
    r = haz(FOP_COPIAR, "/usuario/Juegos/SNES", "/tmp", &t);
    CK(r == FOP_BIEN && ram_busca("/tmp/SNES/.dir") && ram_busca("/tmp/SNES/chico.sfc") && ram_busca("/tmp/SNES/chico.sfc")->n == 1000
       && ram_busca("/tmp/SNES/grande.sfc") && ram_busca("/tmp/SNES/grande.sfc")->n == 3u * 1024u * 1024u + 123u, "a RamFS (%s)", t.error);
    r = haz(FOP_MOVER, "/tmp/SNES", "/usuario/D", &t);
    CK(r == FOP_BIEN && igual_unid("/usuario/D/SNES/grande.sfc", "/usuario/Juegos/SNES/grande.sfc") && !ram_busca("/tmp/SNES/chico.sfc") && !ram_busca("/tmp/SNES/.dir"),
       "de RamFS a Mi unidad, moviendo (%s)", t.error);

    fop_soma_cierra(&O);
    CK(vivos == 0, "sin fugas (%ld)", vivos);
    for (int i = 0; i < 64; i++) if (ram[i].usado) free(ram[i].d);
    for (int i = 0; i < 3; i++) free(dk[i].d);
    printf("test_fop_soma_762: %d comprobaciones, %d fallos\n", ok_n + fallos_n, fallos_n);
    return fallos_n ? 1 : 0;
}
