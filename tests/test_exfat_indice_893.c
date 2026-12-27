/* SOMA_893_EXFAT_INDICE: el indice de nombres de las carpetas de exFAT. Una carpeta de 5.000 ROM (como la de la NES de una coleccion
 * grande) con su caratula al lado de una de cada tres. Se comprueba:
 *  - buscar, como Buscar ROM, el tamano y las 5 caratulas posibles de cada ROM: con indice, mucho menos tiempo que sin el, y las
 *    mismas respuestas (las que estan y las que no);
 *  - sin distinguir mayusculas, como antes;
 *  - que crear, borrar y renombrar dejan el indice al dia: 4.000 operaciones al azar en dos carpetas, comparando siempre con una
 *    copia en memoria, con indice y sin el, y montando de nuevo. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include "exfat.h"

static uint8_t *disco; static uint64_t disco_sec;
static int rd_mem(void *c, uint64_t lba, uint32_t n, void *b) { (void)c; if (lba + n > disco_sec) return -1; memcpy(b, disco + lba * 512, (size_t)n * 512); return 0; }
static int wr_mem(void *c, uint64_t lba, uint32_t n, const void *b) { (void)c; if (lba + n > disco_sec) return -1; memcpy(disco + lba * 512, b, (size_t)n * 512); return 0; }
static int sin_indice;
static void *al(uint32_t n) { if (sin_indice && n == EXFAT_DIX_N * (uint32_t)sizeof(struct exfat_dix)) return 0; return malloc(n); }
static uint32_t ahora(void) { return (46u << 25) | (12u << 21) | (5u << 16); }
static struct exfat_io IO = { rd_mem, wr_mem, 0, al, free, ahora };
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static uint64_t rnd = 88172645463325252ull;
static uint32_t az(void) { rnd ^= rnd << 13; rnd ^= rnd >> 7; rnd ^= rnd << 17; return (uint32_t)rnd; }
#define NROM 5000
static const char *const EXT[] = { ".png", ".jpg", ".jpeg", ".webp", ".gif" };

/* Buscar ROM en la carpeta: devuelve una huella de las respuestas y el tiempo */
static uint32_t busca_todo(struct exfat_vol *v, double *seg)
{
    clock_t t0 = clock(); uint32_t h = 2166136261u; char n[200], c[220]; struct exfat_dirent de;
    for (int i = 0; i < NROM; i += 5) {
        snprintf(n, sizeof n, "/nes/Juego numero %05d (Europe) (En,Fr,De).nes", i);
        int e = exfat_stat(v, n, &de); h = (h ^ (uint32_t)(e ? 0xFFFF : de.size)) * 16777619u;
        for (int k = 0; k < 5; k++) {
            snprintf(c, sizeof c, "/nes/Juego numero %05d (Europe) (En,Fr,De)%s", i, EXT[k]);
            e = exfat_stat(v, c, &de); h = (h ^ (uint32_t)(e == 0 ? 1 : e == EXFAT_E_NOENT ? 2 : 3)) * 16777619u;
        }
    }
    *seg = (double)(clock() - t0) / CLOCKS_PER_SEC;
    return h;
}

#define NA 160
static struct { char ruta[80]; uint32_t n; int hay; } A[NA];
static int compara(struct exfat_vol *v, const char *cuando)
{
    int mal = 0; struct exfat_dirent d;
    for (int i = 0; i < NA; i++) {
        int e = exfat_stat(v, A[i].ruta, &d);
        if (!A[i].hay ? e != EXFAT_E_NOENT : (e || d.size != A[i].n)) { mal++; if (mal < 4) printf("  %s: %s (%d, hay %d)\n", cuando, A[i].ruta, e, A[i].hay); }
    }
    return mal;
}
static void coherencia(int con)
{
    sin_indice = !con;
    disco_sec = (32ull << 20) / 512; disco = calloc(disco_sec, 512);
    CHECK(exfat_format(&IO, 0, disco_sec, "PRUEBA", 0x893) == 0, "formatear");
    struct exfat_vol v; memset(&v, 0, sizeof v);
    CHECK(exfat_mount(&v, &IO, 0, disco_sec) == 0, "montar");
    CHECK(con ? v.dix != 0 : v.dix == 0, "indice %d", con);
    CHECK(exfat_mkdir(&v, "/a") == 0 && exfat_mkdir(&v, "/b") == 0, "carpetas");
    for (int i = 0; i < NA; i++) { snprintf(A[i].ruta, sizeof A[i].ruta, "/%c/Un nombre bastante largo para ocupar entradas %03d.bin", i & 1 ? 'a' : 'b', i); A[i].hay = 0; A[i].n = 0; }
    int malos = 0; static uint8_t d[4096];
    for (int paso = 0; paso < 4000 && !malos; paso++) {
        int i = (int)(az() % NA), op = (int)(az() % 5);
        if (op <= 1) { uint32_t n = az() % 4096; if (exfat_write(&v, A[i].ruta, d, n) == 0) { A[i].n = n; A[i].hay = 1; } else malos++; }
        else if (op == 2 && A[i].hay) { if (exfat_remove(&v, A[i].ruta) == 0) A[i].hay = 0; else malos++; }
        else if (op == 3 && A[i].hay) {
            int j = (int)(az() % NA);
            if (!A[j].hay && j != i) { if (exfat_rename(&v, A[i].ruta, A[j].ruta) == 0) { A[j].n = A[i].n; A[j].hay = 1; A[i].hay = 0; } else malos++; }
        } else if (op == 4) malos += compara(&v, "por el camino");
    }
    CHECK(malos == 0, "%d mal (%s indice)", malos, con ? "con" : "sin");
    CHECK(compara(&v, "al final") == 0, "al final (%s indice)", con ? "con" : "sin");
    uint32_t hechos = 0, resp = 0; exfat_indices(&v, &hechos, &resp);
    if (con) { /* SOMA_1232: crear y borrar ya no los tiran: se hacen pocas veces */ CHECK(hechos >= 2 && hechos < 60 && resp > 1000, "el indice se uso (%u hechos, %u respuestas)", hechos, resp); }
    exfat_umount(&v); memset(&v, 0, sizeof v);
    CHECK(exfat_mount(&v, &IO, 0, disco_sec) == 0, "montar otra vez");
    CHECK(compara(&v, "montado de nuevo") == 0, "en el disco (%s indice)", con ? "con" : "sin");
    exfat_umount(&v); free(disco); sin_indice = 0;
}

int main(void)
{
    disco_sec = (256ull << 20) / 512; disco = calloc(disco_sec, 512);
    CHECK(exfat_format(&IO, 0, disco_sec, "MODELOS", 0x893) == 0, "formatear");
    struct exfat_vol v; memset(&v, 0, sizeof v);
    CHECK(exfat_mount(&v, &IO, 0, disco_sec) == 0, "montar");
    CHECK(exfat_mkdir(&v, "/nes") == 0, "carpeta");
    static uint8_t cab[64]; char n[200];
    for (int i = 0; i < NROM; i++) {
        snprintf(n, sizeof n, "/nes/Juego numero %05d (Europe) (En,Fr,De).nes", i); cab[0] = (uint8_t)i;
        if (exfat_write(&v, n, cab, 16 + (uint32_t)(i % 40))) { CHECK(0, "escribir %d", i); break; }
        if (i % 3 == 0) { snprintf(n, sizeof n, "/nes/Juego numero %05d (Europe) (En,Fr,De)%s", i, EXT[i % 5]); if (exfat_write(&v, n, cab, 8)) { CHECK(0, "caratula %d", i); break; } }
    }
    exfat_umount(&v); memset(&v, 0, sizeof v);
    double con_s = 0, sin_s = 0;
    CHECK(exfat_mount(&v, &IO, 0, disco_sec) == 0, "montar");
    uint32_t h_con = busca_todo(&v, &con_s);
    uint32_t hechos = 0, resp = 0; exfat_indices(&v, &hechos, &resp);
    CHECK(hechos == 1 && resp >= 6u * (NROM / 5), "un indice para /nes y todas las respuestas de el (%u, %u)", hechos, resp);
    /* mayusculas */
    struct exfat_dirent de;
    CHECK(exfat_stat(&v, "/NES/juego NUMERO 00003 (europe) (EN,FR,DE).NES", &de) == 0 && de.size == 16 + 3, "sin mayusculas");
    CHECK(exfat_stat(&v, "/nes/Juego numero 00003 (Europe) (En,Fr,De).PNG", &de) == EXFAT_E_NOENT, "la de 3 es .jpg... no .png");
    CHECK(exfat_stat(&v, "/nes/JUEGO NUMERO 00003 (EUROPE) (EN,FR,DE).JPEG", &de) == EXFAT_E_NOENT, "ni .jpeg");
    exfat_umount(&v); memset(&v, 0, sizeof v);
    sin_indice = 1;
    CHECK(exfat_mount(&v, &IO, 0, disco_sec) == 0, "montar sin indice");
    uint32_t h_sin = busca_todo(&v, &sin_s);
    exfat_umount(&v); sin_indice = 0;
    printf("  %d ROM, buscar el tamano y 5 caratulas de %d: sin indice %.3f s, con indice %.3f s\n", NROM, NROM / 5, sin_s, con_s);
    CHECK(h_con == h_sin, "las mismas respuestas con y sin indice");
    CHECK(con_s * 10 < sin_s, "con indice, al menos 10 veces menos (%.3f s y %.3f s)", con_s, sin_s);
    free(disco);
    coherencia(1);
    coherencia(0);
    printf("[exfat_indice_893] %d comprobaciones, %d fallos\n", checks, fails);
    return fails ? 1 : 0;
}
