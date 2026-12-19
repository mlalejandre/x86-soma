/* SOMA_892_EXFAT_BLOQUES: las carpetas y la FAT de exFAT a bloques de 32 KiB guardados en memoria. Una carpeta de 3.000 ROM con
 * nombres de largo normal, como la de las Consolas. Se comprueba:
 *  - cuantas ordenes de lectura cuesta buscar nombres (los que estan y los que no, como las caratulas que no existen): la primera
 *    vez la carpeta entera a bloques; despues, ninguna;
 *  - que listar la carpeta cuesta pocas ordenes (antes, una por sector);
 *  - que lo escrito se ve igual con los bloques guardados que montando de nuevo (crear, anadir, reescribir, renombrar, borrar y
 *    carpetas, al azar, comparando siempre con una copia en memoria);
 *  - que sin memoria para los bloques todo sigue funcionando como antes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "exfat.h"

static uint8_t *disco; static uint64_t disco_sec; static uint64_t ordenes, sectores;
static int rd_mem(void *c, uint64_t lba, uint32_t n, void *b)
{
    (void)c; if (lba + n > disco_sec) return -1;
    ordenes++; sectores += n;
    memcpy(b, disco + lba * 512, (size_t)n * 512); return 0;
}
static int wr_mem(void *c, uint64_t lba, uint32_t n, const void *b) { (void)c; if (lba + n > disco_sec) return -1; memcpy(disco + lba * 512, b, (size_t)n * 512); return 0; }
static int sin_bloques;
static void *al(uint32_t n) { if (sin_bloques && n >= 16u * EXFAT_BC_SECT * 512u) return 0; return malloc(n); }
static uint32_t ahora(void) { return (46u << 25) | (12u << 21) | (5u << 16); }
static struct exfat_io IO = { rd_mem, wr_mem, 0, al, free, ahora };
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static uint64_t rnd = 88172645463325252ull;
static uint32_t az(void) { rnd ^= rnd << 13; rnd ^= rnd >> 7; rnd ^= rnd << 17; return (uint32_t)rnd; }

#define NROM 3000
static void nombre(char *o, int i) { snprintf(o, 200, "/roms/Juego de prueba numero %05d (Europe) (En,Fr,De).md", i); }

/* la copia en memoria de lo que deberia haber */
#define NA 200
static struct { char ruta[64]; uint8_t *d; uint32_t n; int hay; } A[NA];
static int compara(struct exfat_vol *v, const char *cuando)
{
    int mal = 0; static uint8_t b[300000];
    for (int i = 0; i < NA; i++) {
        struct exfat_dirent d; int e = exfat_stat(v, A[i].ruta, &d);
        if (!A[i].hay) { if (e != EXFAT_E_NOENT) { mal++; if (mal < 4) printf("  %s: %s deberia no estar (%d)\n", cuando, A[i].ruta, e); } continue; }
        if (e || d.size != A[i].n) { mal++; if (mal < 4) printf("  %s: %s stat %d tam %llu/%u\n", cuando, A[i].ruta, e, (unsigned long long)d.size, A[i].n); continue; }
        int r = A[i].n ? exfat_read(v, A[i].ruta, 0, b, A[i].n) : 0;
        if (r != (int)A[i].n || memcmp(b, A[i].d, A[i].n)) { mal++; if (mal < 4) printf("  %s: %s datos distintos\n", cuando, A[i].ruta); }
    }
    return mal;
}
static void prueba_coherencia(int con_bloques)
{
    sin_bloques = !con_bloques;
    disco_sec = (64ull << 20) / 512; disco = calloc(disco_sec, 512);
    CHECK(exfat_format(&IO, 0, disco_sec, "PRUEBA", 0x892) == 0, "formatear");
    struct exfat_vol v; memset(&v, 0, sizeof v);
    CHECK(exfat_mount(&v, &IO, 0, disco_sec) == 0, "montar");
    uint32_t bloques = 0; exfat_bloques(&v, 0, 0, &bloques);
    CHECK(con_bloques ? bloques >= 16 : bloques == 0, "bloques %u", bloques);
    CHECK(exfat_mkdir(&v, "/a") == 0 && exfat_mkdir(&v, "/b") == 0, "carpetas");
    for (int i = 0; i < NA; i++) { snprintf(A[i].ruta, sizeof A[i].ruta, "/%c/archivo con nombre largo %03d.bin", i & 1 ? 'a' : 'b', i); A[i].hay = 0; A[i].d = 0; A[i].n = 0; }
    int malos = 0;
    for (int paso = 0; paso < 3000; paso++) {
        int i = (int)(az() % NA), op = (int)(az() % 6);
        if (op <= 1) {                                                /* crear o reescribir */
            uint32_t n = az() % 3 == 0 ? az() % 200000 : az() % 3000;
            uint8_t *d = malloc(n + 1); for (uint32_t k = 0; k < n; k++) d[k] = (uint8_t)az();
            if (exfat_write(&v, A[i].ruta, d, n) == 0) { free(A[i].d); A[i].d = d; A[i].n = n; A[i].hay = 1; } else { free(d); malos++; }
        } else if (op == 2 && A[i].hay) {                              /* anadir */
            uint32_t n = az() % 5000; uint8_t *d = realloc(A[i].d, A[i].n + n + 1);
            for (uint32_t k = 0; k < n; k++) d[A[i].n + k] = (uint8_t)az();
            A[i].d = d;
            if (exfat_append(&v, A[i].ruta, d + A[i].n, n) == 0) A[i].n += n; else malos++;
        } else if (op == 3 && A[i].hay) {                              /* borrar */
            if (exfat_remove(&v, A[i].ruta) == 0) A[i].hay = 0; else malos++;
        } else if (op == 4 && A[i].hay) {                              /* renombrar a otro que no este */
            int j = (int)(az() % NA);
            if (!A[j].hay && j != i) {
                if (exfat_rename(&v, A[i].ruta, A[j].ruta) == 0) { free(A[j].d); A[j].d = A[i].d; A[j].n = A[i].n; A[j].hay = 1; A[i].d = 0; A[i].n = 0; A[i].hay = 0; }
                else malos++;
            }
        } else if (op == 5 && paso % 50 == 0) {                        /* de vez en cuando, comparar todo */
            int m = compara(&v, "por el camino"); if (m) { malos += m; break; }
        }
    }
    CHECK(malos == 0, "%d operaciones o comparaciones mal (%s)", malos, con_bloques ? "con bloques" : "sin bloques");
    CHECK(compara(&v, "al final") == 0, "al final, lo que se ve (%s)", con_bloques ? "con bloques" : "sin bloques");
    exfat_umount(&v);
    memset(&v, 0, sizeof v);
    CHECK(exfat_mount(&v, &IO, 0, disco_sec) == 0, "montar otra vez");
    CHECK(compara(&v, "montado de nuevo") == 0, "lo que hay en el disco (%s)", con_bloques ? "con bloques" : "sin bloques");
    exfat_umount(&v);
    for (int i = 0; i < NA; i++) { free(A[i].d); A[i].d = 0; }
    free(disco);
    sin_bloques = 0;
}

int main(void)
{
    /* el coste: una carpeta de 3.000 ROM */
    disco_sec = (128ull << 20) / 512; disco = calloc(disco_sec, 512);
    CHECK(exfat_format(&IO, 0, disco_sec, "MODELOS", 0x892) == 0, "formatear");
    struct exfat_vol v; memset(&v, 0, sizeof v);
    CHECK(exfat_mount(&v, &IO, 0, disco_sec) == 0, "montar");
    CHECK(exfat_mkdir(&v, "/roms") == 0, "carpeta");
    static uint8_t cab[1024]; for (int i = 0; i < 1024; i++) cab[i] = (uint8_t)i;
    char n[200];
    for (int i = 0; i < NROM; i++) { nombre(n, i); if (exfat_write(&v, n, cab, sizeof cab)) { CHECK(0, "escribir %d", i); break; } }
    exfat_umount(&v); memset(&v, 0, sizeof v);
    CHECK(exfat_mount(&v, &IO, 0, disco_sec) == 0, "montar de nuevo");
    struct exfat_dirent de; CHECK(exfat_stat(&v, "/roms", &de) == 0, "stat roms");
    uint32_t sect_carpeta = (uint32_t)(de.size / 512);
    /* listar: antes, una orden por sector de la carpeta */
    ordenes = sectores = 0;
    int total = 0; int k = exfat_readdir(&v, "/roms", 0, 0, &total);
    CHECK(k == 0 && total == NROM, "listar: %d (%d)", k, total);
    uint64_t o_listar = ordenes;
    printf("  carpeta de %d ROM: %u sectores; listarla: %llu ordenes de lectura (%llu sectores)\n", NROM, sect_carpeta, (unsigned long long)ordenes, (unsigned long long)sectores);
    CHECK(o_listar * 5 < sect_carpeta,   /* con cluster de 4 KiB, la carpeta crecio intercalada con los datos: un bloque por cluster */ "listar cuesta %llu ordenes para %u sectores", (unsigned long long)o_listar, sect_carpeta);
    /* buscar como Buscar ROM: el tamano y 5 caratulas que no estan, de 200 ROM */
    ordenes = sectores = 0;
    for (int i = 0; i < 200; i++) {
        int r = i * (NROM / 200);
        nombre(n, r); CHECK(exfat_stat(&v, n, &de) == 0 && de.size == sizeof cab, "stat %d", r);
        static const char *const EXT[] = { ".png", ".jpg", ".jpeg", ".webp", ".gif" };
        for (int e = 0; e < 5; e++) { char c[220]; snprintf(c, sizeof c, "%.*s%s", (int)(strlen(n) - 3), n, EXT[e]); CHECK(exfat_stat(&v, c, &de) == EXFAT_E_NOENT, "caratula"); }
    }
    printf("  200 ROM, como Buscar ROM (tamano y 5 caratulas): %llu ordenes de lectura (antes: unas %u)\n", (unsigned long long)ordenes, 200u * 5u * sect_carpeta);
    CHECK(ordenes == 0, "con la carpeta ya en memoria, buscar no deberia leer nada (%llu)", (unsigned long long)ordenes);
    uint32_t ac = 0, fa = 0; exfat_bloques(&v, &ac, &fa, 0);
    printf("  bloques: %u aciertos, %u leidos del disco\n", ac, fa);
    /* leer la cabecera de cada una de esas ROM: tampoco hace falta mas que eso */
    ordenes = 0; static uint8_t b[1024];
    for (int i = 0; i < 200; i++) { nombre(n, i * (NROM / 200)); CHECK(exfat_read(&v, n, 0, b, 512) == 512 && !memcmp(b, cab, 512), "cabecera"); }
    CHECK(ordenes <= 200, "la cabecera de 200 ROM: %llu ordenes", (unsigned long long)ordenes);
    exfat_umount(&v); free(disco);

    prueba_coherencia(1);
    prueba_coherencia(0);
    printf("[exfat_bloques_892] %d comprobaciones, %d fallos\n", checks, fails);
    return fails ? 1 : 0;
}
