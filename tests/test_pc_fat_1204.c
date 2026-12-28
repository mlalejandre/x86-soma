/* SOMA_1204_PC_DISCO: los discos de SOMA PC vistos desde SOMA. 1) discos nuevos de varios tamanos; 2) miles de operaciones al azar
 * comparadas con un modelo en memoria, y al final la FAT entera comprobada (ni cadenas rotas, ni cruzadas, ni perdidas, y las dos copias
 * iguales); 3) cortes: falla la escritura numero n y lo que habia sigue bien; 4) imagenes estropeadas al azar: ni cuelgues ni salirse de la
 * memoria; 5) un disco nuevo, en SOMA PC: su sector de arranque dice que falta el sistema. Con una ruta como argumento, deja la imagen. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/pc_fat.h"
#include "../src/apps/pc_maq.h"
static uint8_t *img; static uint32_t sect; static int corte = -1, fallos;
#define OK(x) do { if (!(x)) { printf("test_pc_fat_1204: FALLO linea %d: %s\n", __LINE__, #x); if (++fallos > 20) exit(1); } } while (0)
static int le(void *c, uint32_t l, uint32_t n, void *b) { (void)c; if (l >= sect || n > sect - l) return -1; memcpy(b, img + (size_t)l * 512, (size_t)n * 512); return 0; }
static int es(void *c, uint32_t l, uint32_t n, const void *b) { (void)c; if (l >= sect || n > sect - l) return -1; if (corte >= 0 && corte-- == 0) { corte = 0; return -1; } memcpy(img + (size_t)l * 512, b, (size_t)n * 512); return 0; }
static uint32_t rnd(void) { static uint32_t x = 777; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }
static struct pcf_vol V; static struct pcf_io IO = { 0, le, es, 0 };
static void nuevo(uint32_t cil) { free(img); sect = cil * PCF_CIL_SECT; img = calloc(sect, 512); if (!img) exit(2); for (uint32_t i = 0; i < pcf_nuevo_ocupa(cil); i++) (void)pcf_nuevo(cil, 0x12345678, i, img + (size_t)i * 512); IO.total = sect; }
/* la FAT, entera */
static uint8_t *usado; static uint32_t n_usados;
static uint32_t fat(uint32_t c) { const uint8_t *f = img + (size_t)(V.ini + V.fat) * 512; if (V.bits == 16) return f[c * 2] | (uint32_t)f[c * 2 + 1] << 8; uint32_t x = f[c + c / 2] | (uint32_t)f[c + c / 2 + 1] << 8; x = c & 1 ? x >> 4 : x & 0xFFF; return x >= 0xFF8 ? x | 0xF000 : x; }
static uint32_t cadena(uint32_t c) { uint32_t n = 0; while (c >= 2 && c < 0xFFF8) { if (c >= V.clus || usado[c]) { OK(!"cadena rota o cruzada"); return n; } usado[c] = 1; n_usados++; n++; c = fat(c); } if (n) OK(c >= 0xFFF8); return n; }
static void mira(const char *ruta, int prof)
{
    struct pcf_ent d, e; uint32_t i = 0; int r; OK(pcf_busca(&V, ruta, &d) == 0 && d.carpeta); if (d.clus) cadena(d.clus);
    while ((r = pcf_sigue(&V, &d, &i, &e)) == 1) {
        char h[1200]; snprintf(h, sizeof h, "%s%s%s", ruta, ruta[1] ? "/" : "", e.nombre);
        if (e.carpeta) { if (prof < 6) mira(h, prof + 1); } else { uint32_t n = cadena(e.clus), cb = V.spc * 512; OK(n == (e.tam + cb - 1) / cb); }
    }
    OK(r == 0);
}
static void fsck(void)
{
    struct pcf_vol g = V; (void)g; OK(!V.c_sucio);
    usado = calloc(V.clus + 1, 1); n_usados = 0; mira("/", 0);
    uint32_t ocup = 0; for (uint32_t c = 2; c < V.clus; c++) if (fat(c)) ocup++;
    OK(ocup == n_usados); OK(pcf_libres(&V) == V.clus - 2 - ocup);
    OK(!memcmp(img + (size_t)(V.ini + V.fat) * 512, img + (size_t)(V.ini + V.fat + V.spf) * 512, (size_t)V.spf * 512));
    free(usado);
}
#define NF 60
static struct { char r[200]; uint8_t *d; uint32_t n; int hay; } F[NF];
static void azar(int vueltas)
{
    static const char *const D[] = { "", "/JUEGOS", "/JUEGOS/MONKEY", "/Mis cosas de a\303\261o nuevo" };
    OK(pcf_carpeta(&V, D[1], 1, 2) == 0); OK(pcf_carpeta(&V, D[2], 1, 2) == 0); OK(pcf_carpeta(&V, D[3], 1, 2) == 0); OK(pcf_carpeta(&V, "/juegos", 1, 2) == PCF_E_EXISTE);
    for (int i = 0; i < NF; i++) { F[i].hay = 0; free(F[i].d); F[i].d = 0; snprintf(F[i].r, sizeof F[i].r, i % 3 ? "%s/Archivo n\303\272mero %d con nombre largo.texto" : "%s/F%d.DAT", D[i % 4], i); }
    for (int k = 0; k < vueltas; k++) {
        int i = (int)(rnd() % NF); uint32_t op = rnd() % 10;
        if (op < 4) {
            uint32_t n = rnd() % (rnd() % 4 ? 3000 : 90000); uint8_t *b = malloc(n + 1); for (uint32_t j = 0; j < n; j++) b[j] = (uint8_t)rnd();
            OK(pcf_escribe(&V, F[i].r, b, n, 0x5D9A, 0x6000) == 0); free(F[i].d); F[i].d = b; F[i].n = n; F[i].hay = 1;
        } else if (op < 5 && F[i].hay) { OK(pcf_borra(&V, F[i].r) == 0); F[i].hay = 0; }
        else if (op < 7 && F[i].hay) {
            uint32_t off = rnd() % (F[i].n + 1), n = rnd() % 5000; uint8_t *b = malloc(n + 1); for (uint32_t j = 0; j < n; j++) b[j] = (uint8_t)rnd();
            OK(pcf_pon(&V, F[i].r, off, b, n) == 0); if (off + n > F[i].n) { F[i].d = realloc(F[i].d, off + n + 1); F[i].n = off + n; } memcpy(F[i].d + off, b, n); free(b);
        } else if (op < 8 && F[i].hay) {
            char a[200]; snprintf(a, sizeof a, "%s/Movido %d.%s", D[rnd() % 4], i, rnd() & 1 ? "txt" : "otra cosa"); int e = pcf_renombra(&V, F[i].r, a); OK(e == 0); if (!e) snprintf(F[i].r, sizeof F[i].r, "%s", a);
        } else {
            struct pcf_ent e; int r = pcf_busca(&V, F[i].r, &e); OK(r == (F[i].hay ? 0 : PCF_E_NOENT));
            if (!r && F[i].hay) { OK(e.tam == F[i].n); uint8_t *b = malloc(e.tam + 1); uint32_t h = 0; while (h < e.tam) { int q = pcf_lee(&V, &e, h, b + h, 1 + rnd() % 20000 > e.tam - h ? e.tam - h : 1 + rnd() % 700); if (q <= 0) break; h += (uint32_t)q; } OK(h == e.tam && !memcmp(b, F[i].d, h)); free(b); }
        }
    }
    for (int i = 0; i < NF; i++) if (F[i].hay) { struct pcf_ent e; OK(pcf_busca(&V, F[i].r, &e) == 0 && e.tam == F[i].n); uint8_t *b = malloc(e.tam + 1); OK(pcf_lee(&V, &e, 0, b, e.tam) == (int)e.tam && !memcmp(b, F[i].d, e.tam)); free(b); }
}
static struct pc_maq M; static char T[4096];
static int sec(void *x, int u, uint32_t l, uint32_t n, uint8_t *b, int e) { (void)u; return e ? es(x, l, n, b) : le(x, l, n, b); }

int main(int argc, char **av)
{
    static const uint32_t CIL[] = { 20, 63, 66, 208, 1024 };
    for (int k = 0; k < 5; k++) {
        nuevo(CIL[k]); OK(pcf_monta(&V, &IO) == 0); OK(V.bits == 16); OK(!strcmp(V.etiqueta, "SOMA PC")); fsck();
        { struct pc_disco d = { sect, 1, 1, 1, 0, 0 }; pcm_geometria(&d, img); OK(d.cab == 16 && d.sec == 63 && d.cil == CIL[k]); }
        if (k < 4) { azar(k == 1 ? 3000 : 500); fsck(); }
    }
    /* nombres */
    nuevo(20); OK(pcf_monta(&V, &IO) == 0);
    { struct pcf_ent e; OK(pcf_escribe(&V, "/carta de Ana.docx", "hola", 4, 1, 1) == 0); OK(pcf_escribe(&V, "/carta de Pedro.docx", "adios", 5, 1, 1) == 0); OK(pcf_busca(&V, "/CARTAD~1.DOC", &e) == 0 && !strcmp(e.nombre, "carta de Ana.docx") && e.tam == 4);
      OK(pcf_busca(&V, "/CARTAD~2.DOC", &e) == 0 && e.tam == 5); OK(pcf_escribe(&V, "/NI\303\221O.TXT", "x", 1, 1, 1) == 0); OK(pcf_busca(&V, "/ni\303\261o.txt", &e) == 0 && !e.largas && !strcmp(e.nombre, "NI\303\221O.TXT"));
      OK(pcf_escribe(&V, "/a:b", "x", 1, 1, 1) == PCF_E_NOMBRE); OK(pcf_escribe(&V, "/../x", "x", 1, 1, 1) == PCF_E_NOMBRE); OK(pcf_escribe(&V, "/nada/x", "x", 1, 1, 1) == PCF_E_NOENT);
      OK(pcf_carpeta(&V, "/D", 1, 1) == 0 && pcf_carpeta(&V, "/D/E", 1, 1) == 0); OK(pcf_renombra(&V, "/D", "/D/E/F") == PCF_E_MAL); OK(pcf_borra(&V, "/D") == PCF_E_EXISTE); OK(pcf_renombra(&V, "/D/E", "/E2") == 0); OK(pcf_borra(&V, "/D") == 0);
      for (int i = 0; i < 300; i++) { char r[60]; snprintf(r, sizeof r, "/E2/Otro archivo %d.txt", i); OK(pcf_escribe(&V, r, r, 20, 1, 1) == 0); } OK(pcf_busca(&V, "/E2/OTROA~99.TXT", &e) == 0); fsck(); }
    /* lleno: lo dice y no pierde nada */
    { uint32_t n = 6u << 20; uint8_t *b = calloc(1, n); OK(pcf_escribe(&V, "/GRANDE", b, n, 1, 1) == 0); OK(pcf_escribe(&V, "/GRANDE2", b, n, 1, 1) == PCF_E_LLENO); OK(pcf_escribe(&V, "/GRANDE", b, n, 1, 1) == PCF_E_LLENO); struct pcf_ent e; OK(pcf_busca(&V, "/GRANDE", &e) == 0 && e.tam == n); free(b); fsck(); }
    /* cortes al sustituir un archivo: queda el viejo o el nuevo, entero */
    for (int c = 0; c < 12; c++) {
        nuevo(20); OK(pcf_monta(&V, &IO) == 0); uint8_t a[5000], b[7000], s[7000]; memset(a, 'a', sizeof a); memset(b, 'b', sizeof b); OK(pcf_escribe(&V, "/X.DAT", a, sizeof a, 1, 1) == 0);
        corte = c; int r = pcf_escribe(&V, "/X.DAT", b, sizeof b, 1, 1); corte = -1; struct pcf_ent e; OK(pcf_monta(&V, &IO) == 0 && pcf_busca(&V, "/X.DAT", &e) == 0);
        int n = pcf_lee(&V, &e, 0, s, sizeof s); OK((n == 5000 && !memcmp(s, a, 5000)) || (n == 7000 && !memcmp(s, b, 7000))); if (!r) OK(n == 7000);
    }
    /* un disquete sin tabla de particiones (FAT12) */
    { free(img); sect = 2880; img = calloc(sect, 512); IO.total = sect; static const uint8_t B[] = { 0xEB, 0x3C, 0x90, 'S', 'O', 'M', 'A', 'P', 'C', '1', '0', 0, 2, 1, 1, 0, 2, 0xE0, 0, 0x40, 0x0B, 0xF0, 9, 0, 18, 0, 2, 0 }; memcpy(img, B, sizeof B); img[510] = 0x55; img[511] = 0xAA; img[512] = img[512 * 10] = 0xF0; img[513] = img[514] = img[512 * 10 + 1] = img[512 * 10 + 2] = 0xFF;
      OK(pcf_monta(&V, &IO) == 0 && V.bits == 12); uint8_t b[60000]; for (uint32_t i = 0; i < sizeof b; i++) b[i] = (uint8_t)(i * 7); for (int i = 0; i < 20; i++) { char r[20]; snprintf(r, sizeof r, "/D%d.BIN", i); OK(pcf_escribe(&V, r, b, sizeof b, 1, 1) == 0); if (i % 3 == 0) OK(pcf_borra(&V, r) == 0); } fsck(); }
    /* estropeadas */
    for (int t = 0; t < 400; t++) {
        if (t % 100 == 0) { nuevo(20); OK(pcf_monta(&V, &IO) == 0); azar(120); }
        uint8_t *bien = malloc((size_t)400 * 512); memcpy(bien, img, (size_t)400 * 512);
        for (int k = 0; k < 40; k++) img[rnd() % 3 ? 63 * 512 + rnd() % 64 : rnd() % (400 * 512)] = (uint8_t)rnd();
        if (pcf_monta(&V, &IO) == 0) {
            struct pcf_ent d, e; static uint8_t b[70000]; for (int q = 0; q < 4; q++) if (!pcf_busca(&V, q == 0 ? "/" : q == 1 ? "/JUEGOS" : q == 2 ? "/JUEGOS/MONKEY" : F[t % NF].r, &d)) { uint32_t i = 0; for (int z = 0; z < 3000 && pcf_sigue(&V, &d, &i, &e) == 1; z++) if (!e.carpeta) (void)pcf_lee(&V, &e, rnd() % 100, b, 60000); }
            (void)pcf_escribe(&V, "/JUEGOS/NUEVO ARCHIVO.TXT", b, 9000, 1, 1); (void)pcf_carpeta(&V, "/JUEGOS/Z", 1, 1); (void)pcf_borra(&V, F[t % NF].r); (void)pcf_renombra(&V, "/JUEGOS", "/OTRA"); (void)pcf_libres(&V);
        }
        nuevo(20); memcpy(img, bien, (size_t)400 * 512); free(bien);
    }
    /* en SOMA PC, un disco nuevo dice lo que falta */
    /* SOMA_1283_MAS_A_MANO: los grandes: menos de 1024 cilindros con mas cabezas, y la BIOS y la particion dicen lo mismo */
    { static const uint32_t G[4][3] = { { 1024, 16, 1024 }, { 1032, 32, 516 }, { 2048, 32, 1024 }, { 4096, 64, 1024 } };
      for (int k = 0; k < 4; k++) { uint8_t m[512], v[512]; struct pc_disco d; memset(&d, 0, sizeof d); d.total = G[k][0] * PCF_CIL_SECT; (void)pcf_nuevo(G[k][0], 7, 0, m); (void)pcf_nuevo(G[k][0], 7, 63, v); pcm_geometria(&d, m); OK(d.cab == G[k][1] && d.sec == 63 && d.cil == G[k][2]); OK(v[26] == G[k][1] && v[13] <= 64 && (m[446 + 6] | m[446 + 7]) && m[446 + 5] == G[k][1] - 1); } }
    { nuevo(66); uint8_t *ram = malloc(640 * 1024); M.sectores = sec; pcm_disco(&M, 2, sect, 0); pcm_geometria(&M.d[2], img); pcm_enciende(&M, &PC_PERFILES[0], ram, 640 * 1024); for (int i = 0; i < 200; i++) (void)pcm_corre(&M, 10000); pcm_texto(&M, T, sizeof T); OK(strstr(T, "Disco duro 1: 32 MB")); OK(strstr(T, "no tiene sistema operativo")); free(ram); }
    if (argc > 1) { nuevo(208); OK(pcf_monta(&V, &IO) == 0); azar(400); FILE *f = fopen(av[1], "wb"); if (f) { fwrite(img, 512, sect, f); fclose(f); } }
    free(img); for (int i = 0; i < NF; i++) free(F[i].d);
    if (fallos) return 1;
    printf("test_pc_fat_1204: OK\n");
    return 0;
}
