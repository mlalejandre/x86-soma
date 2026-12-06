/* SOMA_535_WIKI_PC: leer al azar archivos grandes con cadena en la FAT (troceados) sin recorrer la cadena desde el principio cada
 * vez. Dos archivos de 24 MiB escritos a la vez a trozos (asi sus clusters quedan intercalados y con cadena), y luego lecturas al azar
 * alternando entre ellos, como hace la Wikipedia (ficha, nombre y bloque de cada articulo). Se comprueban los datos y cuantos sectores
 * de FAT hacen falta: antes, cientos por lectura; ahora, unos pocos. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "exfat.h"

static uint8_t *disco; static uint64_t disco_sec, fat_ini, fat_fin; static uint64_t lect_fat, lect_tot;
static int rd_mem(void *c, uint64_t lba, uint32_t n, void *b)
{
    (void)c; if (lba + n > disco_sec) return -1;
    if (lba >= fat_ini && lba < fat_fin) lect_fat += n;
    lect_tot += n;
    memcpy(b, disco + lba * 512, (size_t)n * 512); return 0;
}
static int wr_mem(void *c, uint64_t lba, uint32_t n, const void *b) { (void)c; if (lba + n > disco_sec) return -1; memcpy(disco + lba * 512, b, (size_t)n * 512); return 0; }
static void *al(uint32_t n) { return malloc(n); }
static uint32_t ahora(void) { return (46u << 25) | (12u << 21) | (5u << 16); }
static struct exfat_io IO = { rd_mem, wr_mem, 0, al, free, ahora };
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static uint8_t byte_de(int f, uint64_t o) { uint64_t x = o * 2654435761u + (uint64_t)f * 97u; return (uint8_t)(x ^ (x >> 13)); }

int main(void)
{
    disco_sec = (160ull << 20) / 512; disco = calloc(disco_sec, 512);
    CHECK(exfat_format(&IO, 0, disco_sec, "WIKI", 0x535) == 0, "formatear");
    struct exfat_vol v; memset(&v, 0, sizeof v);
    CHECK(exfat_mount(&v, &IO, 0, disco_sec) == 0, "montar");
    fat_ini = v.fat_off; fat_fin = v.fat_off + v.fat_len;
    enum { TAM = 24 << 20, TROZO = 32 << 10 };
    static uint8_t buf[TROZO];
    for (uint64_t o = 0; o < TAM; o += TROZO)
        for (int f = 0; f < 2; f++) {
            for (uint32_t i = 0; i < TROZO; i++) buf[i] = byte_de(f, o + i);
            CHECK(exfat_append(&v, f ? "/b.dat" : "/a.dat", buf, TROZO) == 0, "anadir %d en %llu", f, (unsigned long long)o);
        }
    struct exfat_file fa, fb;
    CHECK(exfat_open(&v, "/a.dat", &fa) == 0 && exfat_open(&v, "/b.dat", &fb) == 0, "abrir");
    CHECK(!fa.nofat && !fb.nofat, "los dos archivos tienen cadena en la FAT (nofat %d %d)", fa.nofat, fb.nofat);
    CHECK(fa.size == TAM && fb.size == TAM, "tamanos");
    uint64_t s = 12345; int malos = 0; lect_fat = 0;
    enum { N = 2000 };
    static uint8_t got[5000];
    for (int k = 0; k < N; k++) {
        s ^= s << 13; s ^= s >> 7; s ^= s << 17;
        int f = k & 1; uint32_t n = 24 + (uint32_t)(s % 4000); uint64_t off = (s >> 16) % (TAM - n);
        int r = exfat_pread(&v, f ? &fb : &fa, off, got, n);
        if (r != (int)n) { malos++; continue; }
        for (uint32_t i = 0; i < n; i++) if (got[i] != byte_de(f, off + i)) { malos++; break; }
    }
    CHECK(malos == 0, "%d lecturas al azar con datos mal", malos);
    double por = (double)lect_fat / N;
    printf("  sectores de FAT por lectura al azar: %.1f (cluster de %u bytes, %u clusters por archivo)\n", por, v.cluster_bytes, (unsigned)(TAM / v.cluster_bytes));
    CHECK(por < 8.0, "demasiadas lecturas de FAT por lectura: %.1f", por);
    /* lectura seguida de todo el archivo: tambien bien y sin recorrer de mas */
    lect_fat = 0; uint64_t bien = 0;
    for (uint64_t o = 0; o < TAM; o += TROZO) { int r = exfat_pread(&v, &fb, o, buf, TROZO); if (r == TROZO && buf[7] == byte_de(1, o + 7) && buf[TROZO - 1] == byte_de(1, o + TROZO - 1)) bien++; }
    CHECK(bien == TAM / TROZO, "lectura seguida: %llu trozos bien de %d", (unsigned long long)bien, TAM / TROZO);
    printf("  sectores de FAT al leer seguido 24 MiB: %llu\n", (unsigned long long)lect_fat);
    CHECK(lect_fat < (uint64_t)(TAM / v.cluster_bytes / 64 + 64), "lectura seguida: %llu sectores de FAT", (unsigned long long)lect_fat);
    /* escribir cambia la FAT: lo recordado se olvida y se sigue leyendo bien */
    for (uint32_t i = 0; i < TROZO; i++) buf[i] = byte_de(0, TAM + i);
    CHECK(exfat_append(&v, "/a.dat", buf, TROZO) == 0, "anadir al final");
    CHECK(exfat_open(&v, "/a.dat", &fa) == 0, "reabrir");
    int r = exfat_pread(&v, &fa, TAM + 100, got, 1000); int ok = r == 1000; for (int i = 0; ok && i < 1000; i++) ok = got[i] == byte_de(0, TAM + 100 + (uint64_t)i);
    CHECK(ok, "leer lo anadido despues de escribir");
    r = exfat_pread(&v, &fa, 12345, got, 1000); ok = r == 1000; for (int i = 0; ok && i < 1000; i++) ok = got[i] == byte_de(0, 12345 + (uint64_t)i);
    CHECK(ok, "leer el principio despues de escribir");
    CHECK(exfat_remove(&v, "/b.dat") == 0, "borrar b");
    for (uint32_t i = 0; i < TROZO; i++) buf[i] = 0x5A;
    CHECK(exfat_write(&v, "/c.dat", buf, TROZO) == 0, "escribir c donde estaba b");
    r = exfat_pread(&v, &fa, TAM - 2000, got, 1000); ok = r == 1000; for (int i = 0; ok && i < 1000; i++) ok = got[i] == byte_de(0, TAM - 2000 + (uint64_t)i);
    CHECK(ok, "a sigue bien tras borrar b y reutilizar sus clusters");
    exfat_umount(&v); free(disco);
    printf("%s test_exfat_cadena_535: %d comprobaciones, %d fallos\n", fails ? "MAL" : "OK", checks, fails);
    return fails ? 1 : 0;
}
