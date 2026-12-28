/* SOMA_1211_PC_JUEGOS: la lista de juegos de DOS, sobre un disco C: hecho aqui: que programa se elige, el .BAT que se escribe, lo que se recuerda y basura */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/pc_juegos.h"
#define CIL 40u
static uint8_t D[CIL * 1008 * 512]; static struct pcf_vol V; static struct pcj J[PCJ_MAX]; static int mal;
#define OK(c, ...) do { if (!(c)) { mal++; printf("  MAL (%d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static int le(void *x, uint32_t l, uint32_t n, void *b) { (void)x; if (l + n > sizeof D / 512) return -1; memcpy(b, D + l * 512, n * 512); return 0; }
static int es(void *x, uint32_t l, uint32_t n, const void *b) { (void)x; if (l + n > sizeof D / 512) return -1; memcpy(D + l * 512, b, n * 512); return 0; }
static void juego(const char *dir, const char *archivos)
{
    char r[300]; snprintf(r, sizeof r, "/JUEGOS/%s", dir); OK(!pcf_carpeta(&V, r, 0x5000, 0), "%s", r);
    for (const char *p = archivos; *p; ) { char a[64]; int n = 0; while (*p && *p != ' ') a[n++] = *p++; a[n] = 0; while (*p == ' ') p++; snprintf(r, sizeof r, "/JUEGOS/%s/%s", dir, a); OK(!pcf_escribe(&V, r, "MZ", 2, 0x5000, 0), "%s", r); }
}
static struct pcj *de(int n, const char *q) { for (int i = 0; i < n; i++) if (!strcmp(J[i].nombre, q)) return &J[i]; OK(0, "falta %s", q); return &J[0]; }
int main(void)
{
    for (uint32_t l = 0; l < sizeof D / 512; l++) (void)pcf_nuevo(CIL, 0x1234, l, D + l * 512);
    struct pcf_io io = { 0, le, es, sizeof D / 512 }; OK(!pcf_monta(&V, &io), "monta"); OK(pcj_escanea(&V, J, PCJ_MAX) == -1, "sin carpeta"); OK(!pcf_carpeta(&V, "/JUEGOS", 0x5000, 0), "carpeta");
    juego("MONKEY", "INSTALL.EXE MONKEY.EXE DISK01.LEC 000.LFL"); juego("DOOM2", "DM.EXE SETUP.EXE DOOM2.EXE DOOM2.WAD README.TXT SERSETUP.EXE"); juego("PCF5", "INSTALAR.EXE PCF.EXE CONFIG.EXE");
    juego("Prince of Persia", "PRINCE.EXE README.COM"); juego("KQ5", "SIERRA.COM INSTALL.EXE SCIDHUV.EXE"); juego("COSAS", "LEEME.TXT"); juego("AVENTURA", "GO.BAT A.EXE Z.COM"); juego("SOLO", "SETUP.EXE");
    int n = pcj_escanea(&V, J, PCJ_MAX); OK(n == 7, "hay %d", n);
    for (int i = 1; i < n; i++) OK(strcasecmp(J[i - 1].nombre, J[i].nombre) < 0, "orden");
    OK(!strcmp(de(n, "MONKEY")->prog[0], "MONKEY.EXE"), "monkey"); OK(!strcmp(de(n, "DOOM2")->prog[0], "DOOM2.EXE") && de(n, "DOOM2")->n == 4, "doom2"); OK(!strcmp(de(n, "PCF5")->prog[0], "PCF.EXE"), "pcf");
    OK(!strcmp(de(n, "Prince of Persia")->prog[0], "PRINCE.EXE"), "prince"); OK(!strcmp(de(n, "KQ5")->prog[0], "SIERRA.COM"), "kq5: %s", de(n, "KQ5")->prog[0]); OK(!strcmp(de(n, "AVENTURA")->prog[0], "GO.BAT"), "bat"); OK(!strcmp(de(n, "SOLO")->prog[0], "SETUP.EXE"), "solo");
    char t[4096]; (void)pcj_bat(de(n, "Prince of Persia"), t, sizeof t); OK(!strncmp(t, "@ECHO OFF\r\nC:\r\nCD \\JUEGOS\\PRINCE~1\r\nPRINCE.EXE\r\nC:\r\nCD \\\r\n", 58) && strstr(t, "\r\nPAUSE > NUL\r\nIF EXIST C:\\SOMA\\FIN.COM C:\\SOMA\\FIN\r\n"), "%s", t); (void)pcj_bat(de(n, "AVENTURA"), t, sizeof t); OK(strstr(t, "\r\nCALL GO.BAT\r\n") != 0, "%s", t);
    struct pcj *d = de(n, "DOOM2"); d->cual = 2; d->per = 1; d->vel = 6; d->visto = 1; char elegido[13]; strcpy(elegido, d->prog[2]);
    OK(pcj_guarda(J, n, t, sizeof t) > 10, "guarda"); n = pcj_escanea(&V, J, PCJ_MAX); pcj_lee(J, n, t, 2, 8); d = de(n, "DOOM2"); OK(d->visto && !strcmp(d->prog[d->cual], elegido) && d->per == 1 && d->vel == 6, "recuerda"); OK(!de(n, "MONKEY")->visto, "los demas, no");
    pcj_lee(J, n, "DOOM2 DOOM2.EXE 9 1\nDOOM2 DOOM2.EXE 1 9\nDOOM2\n\n \nDOOM2 X\nNOESTA A.EXE 1 1\nDOOM2 DOOM2.EXE 1", 2, 8); OK(de(n, "DOOM2")->vel == 6, "lineas malas");
    srand(5); for (int v = 0; v < 20000; v++) { int k = rand() % 200; for (int i = 0; i < k; i++) t[i] = "DOOM2 .EXE019\n~\xC3"[rand() % 15]; t[k] = 0; pcj_lee(J, n, t, 2, 8); }
    for (int i = 0; i < n; i++) OK(J[i].cual >= 0 && J[i].cual < J[i].n && J[i].per < 2 && J[i].vel < 8, "basura");
    for (int v = 0; v < 300; v++) { uint32_t p = 63 * 512 + (uint32_t)rand() % (300 * 512); uint8_t a = D[p]; D[p] = (uint8_t)rand(); struct pcf_vol W; if (!pcf_monta(&W, &io)) (void)pcj_escanea(&W, J, 8); D[p] = a; }
    /* SOMA_1294_QUITAR_JUEGOS: uno quitado va al final, se guarda y se recuerda; los de antes, sin la marca, siguen a la vista */
    n = pcj_escanea(&V, J, PCJ_MAX); d = de(n, "DOOM2"); d->oculto = d->visto = 1; OK(pcj_aparta(J, n) == n - 1 && !strcmp(J[n - 1].nombre, "DOOM2"), "al final"); for (int i = 1; i < n - 1; i++) OK(strcasecmp(J[i - 1].nombre, J[i].nombre) < 0, "orden de los demas");
    OK(pcj_guarda(J, n, t, sizeof t) > 10 && strstr(t, " -\n"), "marca: %s", t); n = pcj_escanea(&V, J, PCJ_MAX); pcj_lee(J, n, t, 2, 8); OK(de(n, "DOOM2")->oculto && !de(n, "MONKEY")->oculto && pcj_aparta(J, n) == n - 1, "se recuerda"); pcj_lee(J, n, "DOOM2 DOOM2.EXE 1 1\n", 2, 8); OK(!de(n, "DOOM2")->oculto && pcj_aparta(J, n) == n, "vuelve");
    if (mal) { puts("test_pc_juegos_1211: MAL"); return 1; }
    puts("test_pc_juegos_1211: OK (que programa arranca cada juego, su .BAT y lo que se recuerda)"); return 0;
}
