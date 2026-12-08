/* fuzz_discos_571.c: SOMA_571_FUZZ_ARCHIVOS: fuzzer de los lectores de exFAT, NTFS y ext4 (lo que se lee de un pendrive o de un
 * disco ajeno, en ring 0). Parte de un volumen valido, estropea unos pocos bytes de sus sectores con datos (los de metadatos casi
 * siempre) y monta, recorre el arbol entero y lee cada archivo, con ASan y UBSan. Un bucle sin fin cuenta como fallo (5 s).
 * Al fallar deja la imagen estropeada en build/fuzz/discos_<formato>_fallo.img para reproducirlo:
 *     fuzz_discos_571 <exfat|ntfs|ext4> <semilla.img|-> <iteraciones> [semilla_rng]      ('-' = exFAT creado aqui)
 *     fuzz_discos_571 <formato> <imagen> 0                                                (prueba una imagen tal cual) */
#define _GNU_SOURCE
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "exfat.h"
#include "ntfs.h"
#include "ext4.h"

static uint8_t *img, *semilla;
static size_t tam;
static const char *formato;
static uint64_t rng = 0x9E3779B97F4A7C15ull;
static long iter_actual = -1;
static uint64_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return rng; }

static void guarda_fallo(void)
{
    char n[128]; snprintf(n, sizeof n, "build/fuzz/discos_%s_fallo.img", formato);
    FILE *f = fopen(n, "wb"); if (f) { fwrite(img, 1, tam, f); fclose(f); }
    fprintf(stderr, "fuzz_discos: fallo en la iteracion %ld; imagen en %s\n", iter_actual, n);
}
static void al_morir(void) { guarda_fallo(); }
static void alarma(int s) { (void)s; fprintf(stderr, "fuzz_discos: mas de 5 s (bucle sin fin?)\n"); guarda_fallo(); _exit(3); }

static int lee(void *ctx, uint64_t lba, uint32_t n, void *buf)
{
    (void)ctx;
    if (n == 0 || n > 128) return -1;
    if (lba > tam / 512 || (uint64_t)n > tam / 512 - lba) return -1;
    memcpy(buf, img + lba * 512, (size_t)n * 512);
    return 0;
}
static int escribe(void *ctx, uint64_t lba, uint32_t n, const void *buf)
{
    (void)ctx;
    if (lba > tam / 512 || (uint64_t)n > tam / 512 - lba) return -1;
    memcpy(img + lba * 512, buf, (size_t)n * 512);
    return 0;
}
static void *reserva(uint32_t n) { return malloc(n ? n : 1); }
static void libera(void *p) { free(p); }
static uint32_t ahora(void) { return 0x5A210000u; }

static uint8_t bufl[65536];
static long leidos, entradas;

/* ---- exFAT ---- */
static void exfat_recorre(struct exfat_vol *v, const char *ruta, int prof)
{
    if (prof > 8) return;
    static struct exfat_dirent d[64];
    int total = 0, n = exfat_readdir(v, ruta, d, 64, &total);
    if (n <= 0) return;
    struct exfat_dirent *mio = malloc(sizeof(struct exfat_dirent) * (size_t)n);
    if (!mio) return;
    memcpy(mio, d, sizeof(struct exfat_dirent) * (size_t)n);
    for (int i = 0; i < n; ++i) {
        char hijo[EXFAT_PATH_MAX];
        if (snprintf(hijo, sizeof hijo, "%s/%s", strcmp(ruta, "/") ? ruta : "", mio[i].name) >= (int)sizeof hijo) continue;
        entradas++;
        if (mio[i].is_dir) exfat_recorre(v, hijo, prof + 1);
        else {
            uint64_t off = 0;
            for (int k = 0; k < 64; ++k) {
                int r = exfat_read(v, hijo, off, bufl, sizeof bufl);
                if (r <= 0) break;
                leidos += r; off += (uint64_t)r;
            }
            struct exfat_dirent st; (void)exfat_stat(v, hijo, &st);
        }
    }
    free(mio);
}
static void prueba_exfat(void)
{
    struct exfat_io io = { lee, 0, 0, reserva, libera, ahora };
    struct exfat_vol *v = calloc(1, sizeof *v);
    if (exfat_mount(v, &io, 0, tam / 512) == 0) {
        exfat_recorre(v, "/", 0);
        exfat_umount(v);
    }
    free(v);
}
static int crea_exfat(void)
{
    tam = 8u << 20; img = calloc(1, tam);
    struct exfat_io io = { lee, escribe, 0, reserva, libera, ahora };
    if (exfat_format(&io, 0, tam / 512, "FUZZ", 0x12345678u) != 0) return -1;
    struct exfat_vol *v = calloc(1, sizeof *v);
    if (exfat_mount(v, &io, 0, tam / 512) != 0) return -1;
    char t[9000]; for (size_t i = 0; i < sizeof t; ++i) t[i] = (char)('a' + i % 26);
    exfat_mkdir(v, "/Carpeta");
    exfat_mkdir(v, "/Carpeta/Dentro");
    exfat_write(v, "/hola.txt", "hola mundo\n", 11);
    exfat_write(v, "/Carpeta/grande.bin", t, sizeof t);
    exfat_write(v, "/Carpeta/Dentro/nombre largo con acentos \303\241\303\251\303\255.txt", t, 700);
    for (int i = 0; i < 20; ++i) { char n[64]; snprintf(n, sizeof n, "/Carpeta/f%02d.dat", i); exfat_write(v, n, t, (uint64_t)(100 + i * 37)); }
    exfat_umount(v); free(v);
    return 0;
}

/* ---- NTFS ---- (igual que ext4: se apunta lo listado y se recorre despues) */
struct nhijo { char name[NTFS_NAME_MAX]; uint64_t mref; uint8_t dir; };
struct nctx { struct nhijo h[128]; int n; };
static int ntfs_cb(void *u, const struct ntfs_dirent *e)
{
    struct nctx *c = u;
    if (++entradas > 4000) return 1;
    if (!strcmp(e->name, ".") || !strcmp(e->name, "..") || c->n >= 128) return 0;
    snprintf(c->h[c->n].name, sizeof c->h[c->n].name, "%s", e->name); c->h[c->n].mref = e->mref; c->h[c->n].dir = e->is_dir; c->n++;
    return 0;
}
static void ntfs_recorre(struct ntfs_vol *v, const char *ruta, int prof)
{
    if (prof > 8) return;
    struct nctx *c = calloc(1, sizeof *c);
    (void)ntfs_list(v, ruta, 1, ntfs_cb, c);
    for (int i = 0; i < c->n; ++i) {
        char hijo[1024];
        if (snprintf(hijo, sizeof hijo, "%s/%s", strcmp(ruta, "/") ? ruta : "", c->h[i].name) >= (int)sizeof hijo) continue;
        if (c->h[i].dir) ntfs_recorre(v, hijo, prof + 1);
        else {
            uint64_t off = 0;
            for (int k = 0; k < 32; ++k) { int64_t r = ntfs_read_mref(v, c->h[i].mref, off, bufl, sizeof bufl); if (r <= 0) break; leidos += r; off += (uint64_t)r; }
            struct ntfs_dirent st; (void)ntfs_stat(v, hijo, &st);
            (void)ntfs_read(v, hijo, 0, bufl, 4096);
        }
    }
    free(c);
}
static void prueba_ntfs(void)
{
    struct ntfs_io io = { lee, 0, reserva, libera };
    struct ntfs_vol *v = calloc(1, sizeof *v);
    if (ntfs_detect(img) && ntfs_mount(v, &io) == 0) {
        ntfs_recorre(v, "/", 0);
        ntfs_unmount(v);
    }
    free(v);
}

/* ---- ext4 ---- (no se puede listar otra carpeta desde dentro de la funcion de vuelta: comparten bufer; se apunta y se sigue) */
struct ehijo { uint32_t ino; uint8_t dir, especial; };
struct ectx { struct ehijo h[256]; int n; };
static int ext4_cb(void *u, const struct ext4_dirent *e)
{
    struct ectx *c = u;
    if (++entradas > 4000) return 1;
    if (c->n < 256) { c->h[c->n].ino = e->ino; c->h[c->n].dir = e->is_dir; c->h[c->n].especial = e->is_special || e->is_link; c->n++; }
    return 0;
}
static void ext4_recorre(struct ext4_vol *v, uint32_t ino, int prof)
{
    if (prof > 8) return;
    struct ectx *c = calloc(1, sizeof *c);
    (void)ext4_list_ino(v, ino, ext4_cb, c);
    for (int i = 0; i < c->n; ++i) {
        if (c->h[i].dir) ext4_recorre(v, c->h[i].ino, prof + 1);
        else {                                   /* tambien enlaces y especiales: un enlace da su destino */
            uint64_t off = 0;
            for (int k = 0; k < 32; ++k) { int64_t r = ext4_read_ino(v, c->h[i].ino, off, bufl, sizeof bufl); if (r <= 0) break; leidos += r; off += (uint64_t)r; }
        }
    }
    free(c);
}
static void prueba_ext4(void)
{
    struct ext4_io io = { lee, 0, reserva, libera };
    struct ext4_vol *v = calloc(1, sizeof *v);
    if (tam >= 2048 && ext4_detect(img + 1024) && ext4_mount(v, &io) == 0) {
        ext4_recorre(v, EXT4_ROOT, 0);
        struct ext4_dirent st; (void)ext4_stat(v, "/", &st);
        ext4_unmount(v);
    }
    free(v);
}

/* sectores de la semilla que no son todo ceros (casi siempre metadatos o datos de archivos pequenos) */
static uint32_t *llenos; static size_t nllenos;
static void estropea(void)
{
    memcpy(img, semilla, tam);
    int veces = 1 + (int)(rnd() % 6);
    for (int k = 0; k < veces; ++k) {
        size_t s = nllenos ? llenos[rnd() % nllenos] : (size_t)(rnd() % (tam / 512));
        size_t p = s * 512 + (size_t)(rnd() % 512);
        switch (rnd() % 6) {
        case 0: img[p] ^= (uint8_t)(1u << (rnd() % 8)); break;
        case 1: img[p] = (uint8_t)rnd(); break;
        case 2: img[p] = (uint8_t)(img[p] + 1); break;
        case 3: if (p + 4 <= tam) { static const uint32_t v[] = { 0, 1, 0x7FFFFFFFu, 0x80000000u, 0xFFFFFFFFu, 0xFFFFu, 512, 4096 }; uint32_t x = v[rnd() % 8]; memcpy(img + p, &x, 4); } break;
        case 4: if (p + 8 <= tam) { uint64_t x = rnd() % 3 ? (uint64_t)rnd() : ~0ull; memcpy(img + p, &x, 8); } break;
        default: { size_t q = (size_t)(rnd() % (tam - 64)); memcpy(img + p - (p % 512), img + q - (q % 512), 64); } break;   /* trozo de otro sector */
        }
    }
}

int main(int argc, char **argv)
{
    if (argc < 4) { fprintf(stderr, "uso: %s <exfat|ntfs|ext4> <semilla.img|-> <iteraciones> [semilla_rng]\n", argv[0]); return 2; }
    formato = argv[1];
    long n = atol(argv[3]);
    if (argc > 4) rng ^= (uint64_t)strtoull(argv[4], 0, 0) * 0x2545F4914F6CDD1Dull;
    void (*prueba)(void) = !strcmp(formato, "exfat") ? prueba_exfat : !strcmp(formato, "ntfs") ? prueba_ntfs : !strcmp(formato, "ext4") ? prueba_ext4 : 0;
    if (!prueba) { fprintf(stderr, "formato desconocido: %s\n", formato); return 2; }
    if (!strcmp(argv[2], "-")) {
        if (strcmp(formato, "exfat") || crea_exfat() != 0) { fprintf(stderr, "no se pudo crear la semilla\n"); return 2; }
    } else {
        FILE *f = fopen(argv[2], "rb"); if (!f) { perror(argv[2]); return 2; }
        fseek(f, 0, SEEK_END); tam = (size_t)ftell(f); fseek(f, 0, SEEK_SET);
        tam &= ~(size_t)511;
        img = malloc(tam ? tam : 512); if (!img || fread(img, 1, tam, f) != tam) { fprintf(stderr, "no se pudo leer %s\n", argv[2]); return 2; }
        fclose(f);
    }
    semilla = malloc(tam); memcpy(semilla, img, tam);
    llenos = malloc(sizeof(uint32_t) * (tam / 512 + 1));
    for (size_t s = 0; s < tam / 512; ++s) { const uint8_t *p = semilla + s * 512; size_t i = 0; while (i < 512 && !p[i]) i++; if (i < 512) llenos[nllenos++] = (uint32_t)s; }
    if (!strcmp(formato, "ntfs")) {                      /* en NTFS casi todo son datos: solo el arranque, los registros FILE y los INDX */
        size_t m = 0;
        for (size_t s = 0; s < tam / 512; ++s) { const uint8_t *p = semilla + s * 512; if (s == 0 || !memcmp(p, "FILE", 4) || !memcmp(p, "INDX", 4) || (s && (!memcmp(p - 512, "FILE", 4) || !memcmp(p - 512, "INDX", 4)))) llenos[m++] = (uint32_t)s; }
        if (m) nllenos = m;
    }
    {   extern void __sanitizer_set_death_callback(void (*)(void)) __attribute__((weak));
        if (__sanitizer_set_death_callback) __sanitizer_set_death_callback(al_morir); }
    signal(SIGALRM, alarma);
    /* la semilla tal cual: tiene que montarse y leerse */
    alarm(20); prueba(); alarm(0);
    long e0 = entradas, l0 = leidos;
    if (n > 0 && (e0 == 0 || l0 == 0)) { fprintf(stderr, "fuzz_discos %s: la semilla no se monta o esta vacia (%ld entradas)\n", formato, e0); return 1; }
    for (long i = 0; i < n; ++i) {
        iter_actual = i;
        estropea();
        alarm(5); prueba(); alarm(0);
    }
    printf("fuzz_discos_571 %s: %ld iteraciones limpias (%zu sectores con datos en la semilla; semilla: %ld entradas, %ld bytes)\n", formato, n, nllenos, e0, l0);
    return 0;
}
