/* SOMA_744_COMMODORE64: pruebas del Commodore 64 (src/apps/c64*.c) con lo que hace tests/c64_prueba_744.py.
 * Uso: test_c64_744 <carpeta de c64_prueba_744.py> [carpeta con las ROM de verdad: kernal, basic y chargen]
 * Con las ROM de verdad (si se dan) tambien: el BASIC arranca, el .prg se teclea con RUN y el .d64 con LOAD"*",8,1. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "c64.h"

static int checks, fails;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static struct c64 M, M2;
static uint8_t *lee(const char *d, const char *n, uint32_t *t)
{
    char r[600]; snprintf(r, sizeof r, "%s/%s", d, n);
    FILE *f = fopen(r, "rb"); if (!f) { *t = 0; return 0; }
    fseek(f, 0, SEEK_END); long k = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = (uint8_t *)malloc((size_t)k + 1); *t = (uint32_t)fread(b, 1, (size_t)k, f); fclose(f); return b;
}
static uint32_t px(const struct c64 *m, int x, int y) { return m->pantalla[y * C64_ANCHO + x] & 0xFFFFFF; }

int main(int argc, char **argv)
{
    if (argc < 2) { printf("uso: test_c64_744 <carpeta> [roms]\n"); return 2; }
    uint32_t nk, nke, ncrt, nprg, nd;
    uint8_t *k = lee(argv[1], "kernal_744.rom", &nk), *ke = lee(argv[1], "kernal_espera_744.rom", &nke), *crt = lee(argv[1], "prueba_744.crt", &ncrt);
    uint8_t *prg = lee(argv[1], "prueba_744.prg", &nprg), *d64 = lee(argv[1], "prueba_744.d64", &nd);
    CK(k && ke && crt && prg && d64 && nk == 8192, "los archivos de prueba");
    if (!k || !crt || !prg || !d64) { printf("MAL  Commodore 64 (744): faltan los archivos\n"); return 1; }

    /* los formatos */
    CK(c64_tipo_de(crt, ncrt, "x.crt") == C64_CRT && c64_tipo_de(prg, nprg, "j.prg") == C64_PRG && c64_tipo_de(d64, nd, "d.d64") == C64_D64, "reconoce .crt, .prg y .d64");
    CK(c64_tipo_de(prg, nprg, "j.bin") == 0, "un .bin cualquiera no es del C64");
    CK(c64_carga(&M, crt, ncrt, 0, 0, 0, "x.crt") == -2, "sin KERNAL no arranca (-2)");

    /* el cartucho de prueba */
    CK(c64_carga(&M, crt, ncrt, k, 0, 0, "x.crt") == 0 && !strcmp(M.titulo, "SOMA PRUEBA 744"), "el cartucho carga, con su nombre (%s)", M.titulo);
    c64_pon_salida(&M, 48000);
    static int16_t snd[48000 * 2]; long ener = 0; int ns = 0;
    M.destino = M.pantalla;
    for (int i = 0; i < 60; i++) { c64_cuadro(&M); int n = c64_saca(&M, snd, 48000); ns += n; for (int j = 0; j < n * 2; j++) ener += snd[j] < 0 ? -snd[j] : snd[j]; }
    uint8_t irqs0 = M.ram[0xC000];
    for (int i = 0; i < 50; i++) { c64_cuadro(&M); ns += c64_saca(&M, snd, 48000); }
    CK((uint8_t)(M.ram[0xC000] - irqs0) == 50, "una IRQ de raster por cuadro (%d en 50)", (uint8_t)(M.ram[0xC000] - irqs0));
    CK(ns > 110 * 900 && ns < 110 * 1000, "el sonido: unas 958 muestras por cuadro a 48 kHz (%d en 110)", ns);
    CK(ener > 1000000, "el SID suena (triangulo sostenido): %ld", ener);
    CK(px(&M, 4, 4) == c64_color(2), "el borde rojo");
    CK(px(&M, 200, 35 + 8 * 8) == c64_color(6), "el fondo azul (la fila 8, con espacios)");
    CK(px(&M, 32 + 100, 35) == c64_color(1), "la fila de caracteres llenos, en blanco (raster 51)");
    CK(px(&M, 32 + 10, 35) == c64_color(7) && px(&M, 32 + 23, 35 + 20) == c64_color(7) && px(&M, 32 + 24, 36) == c64_color(1), "el sprite (24 x 21) delante de los caracteres");
    CK(px(&M, 32 + 5, 35) == c64_color(2), "con 38 columnas (CSEL = 0) el borde tapa los 7 primeros puntos (y el sprite)");
    CK(M.ram[0xC003] & 1, "el choque del sprite con el fondo");
    CK(M.ram[0xC001] == 0xFF && M.ram[0xC002] == 0xFF, "sin teclas ni joystick, todo a 1 (%02X %02X)", M.ram[0xC001], M.ram[0xC002]);
    M.pad[0] = C64_ARRIBA | C64_FUEGO; uint8_t tc[32] = { 0 }; tc[0x0E >> 3] |= 1 << (0x0E & 7);   /* y el Retroceso (DEL) */
    c64_teclas_pc(&M, tc); c64_cuadro(&M); c64_cuadro(&M);
    CK(M.ram[0xC001] == (0xFF & ~(1 | 16)), "el joystick del puerto 2: arriba y fuego (%02X)", M.ram[0xC001]);
    CK(!(M.ram[0xC002] & 1), "la tecla DEL: columna 0, fila 0 (%02X)", M.ram[0xC002]);
    M.pad[0] = 0; memset(tc, 0, sizeof tc); c64_teclas_pc(&M, tc);
    /* las lineas malas le quitan tiempo a la CPU: el bucle da menos vueltas con la pantalla encendida */
    uint8_t v0 = M.ram[0xC004]; c64_cuadro(&M); int con = (uint8_t)(M.ram[0xC004] - v0);
    M.vic[0x11] &= (uint8_t)~0x10; c64_cuadro(&M); v0 = M.ram[0xC004]; c64_cuadro(&M); int sin = (uint8_t)(M.ram[0xC004] - v0);
    M.vic[0x11] |= 0x10;
    CK(sin != con, "las lineas malas paran a la CPU (vueltas %d con pantalla, %d sin ella; contador de 8 bits)", con, sin);
    /* partidas guardadas */
    static uint8_t est[200000]; uint32_t t = c64_estado_guarda(&M, est, sizeof est);
    CK(t == c64_estado_tam() && t > 65536, "el estado se guarda (%u bytes)", t);
    for (int i = 0; i < 20; i++) c64_cuadro(&M);
    uint8_t c20 = M.ram[0xC000];
    memcpy(&M2, &M, sizeof M2);
    CK(c64_estado_carga(&M2, est, t) == 0 && (uint8_t)(c20 - M2.ram[0xC000]) == 20, "y se carga (20 cuadros atras)");
    est[0] ^= 1; CK(c64_estado_carga(&M2, est, t) != 0, "un estado de otra cosa no se carga");

    /* el .d64: buscar archivos */
    static uint8_t buf[70000]; uint32_t n = 0;
    CK(c64_d64_busca(d64, nd, (const uint8_t *)"DATOS", 5, buf, sizeof buf, &n) && n == 2 + 512 + 3 && buf[0] == 0 && buf[1] == 0xC0 && buf[2 + 255] == 255 && !memcmp(buf + n - 3, "FIN", 3), "DATOS, entero (%u bytes, dos sectores y algo)", n);
    CK(c64_d64_busca(d64, nd, (const uint8_t *)"D?TOS", 5, buf, sizeof buf, &n) && buf[1] == 0xC0, "con ?");
    CK(c64_d64_busca(d64, nd, (const uint8_t *)"*", 1, buf, sizeof buf, &n) && buf[0] == 0x01 && buf[1] == 0x08, "con * sale el primero (JUEGO)");
    CK(c64_d64_busca(d64, nd, (const uint8_t *)"JU*", 3, buf, sizeof buf, &n) && n == nprg, "JU*");
    CK(!c64_d64_busca(d64, nd, (const uint8_t *)"NADA", 4, buf, sizeof buf, &n), "uno que no esta");

    /* la orden LOAD del KERNAL ($F4A5) con la unidad 8 se atiende sin 1541 */
    CK(c64_carga(&M, d64, nd, k, 0, 0, "d.d64") == 0 && M.tipo == C64_D64, "el disco carga");
    M.ram[0x1000] = 0x4C; M.ram[0x1001] = 0x00; M.ram[0x1002] = 0x10;    /* JMP $1000: adonde vuelve LOAD */
    memcpy(M.ram + 0x2000, "DATOS", 5);
    M.ram[0xBA] = 8; M.ram[0xB7] = 5; M.ram[0xBB] = 0x00; M.ram[0xBC] = 0x20; M.ram[0xB9] = 1;
    M.cpu.s = 0xFD; M.ram[0x1FE] = 0xFF; M.ram[0x1FF] = 0x0F;           /* la vuelta: $0FFF + 1 */
    M.cpu.pc = 0xF4A5; M.cpu.p |= C6_I;
    c64_cuadro(&M);
    CK(M.ram[0xC000] == 0 && M.ram[0xC001] == 1 && M.ram[0xC0FF] == 255 && M.ram[0xC200] == 'F' && M.ram[0xC202] == 'N', "LOAD\"DATOS\",8,1 deja el archivo en $C000");
    CK(M.cpu.pc == 0x1000 && M.cpu.x == 0x03 && M.cpu.y == 0xC2 && !(M.cpu.p & C6_C) && M.ram[0x90] == 0x40, "y vuelve con el final en X/Y ($C203), sin error");
    memcpy(M.ram + 0x2000, "$", 1); M.ram[0xB7] = 1; M.ram[0xB9] = 0; M.cpu.x = 0x01; M.cpu.y = 0x08;
    M.cpu.s = 0xFD; M.cpu.pc = 0xF4A5; c64_cuadro(&M);
    CK(M.ram[0x0805] == 0x12 && M.ram[0x0806] == '"' && !memcmp(M.ram + 0x0807, "SOMA PRUEBA", 11), "LOAD\"$\",8: el directorio como programa BASIC");
    memcpy(M.ram + 0x2000, "NADA", 4); M.ram[0xB7] = 4; M.cpu.s = 0xFD; M.cpu.pc = 0xF4A5; c64_cuadro(&M);
    CK((M.cpu.p & C6_C) && M.cpu.a == 4, "uno que no esta: FILE NOT FOUND (acarreo y A = 4)");

    /* un .prg: con el KERNAL esperando una tecla, el programa va a $0801, los punteros del BASIC y se teclea RUN */
    CK(c64_carga(&M, prg, nprg, ke, 0, 0, "j.prg") == 0, "el .prg carga");
    for (int i = 0; i < 6; i++) c64_cuadro(&M);
    CK(!memcmp(M.ram + 0x0801, prg + 2, nprg - 2), "el programa en $0801");
    CK((M.ram[0x2D] | M.ram[0x2E] << 8) == (int)(0x0801 + nprg - 2), "VARTAB al final del programa");
    CK(M.ram[0xC6] == 4 && !memcmp(M.ram + 0x277, "RUN\r", 4), "RUN en el bufer del teclado (C6 %d, listo %d, pc %04X)", M.ram[0xC6], M.listo, M.cpu.pc);

    /* con las ROM de verdad */
    if (argc > 2) {
        uint32_t a, b, c;
        uint8_t *rk = lee(argv[2], "kernal-901227-03.bin", &a), *rb = lee(argv[2], "basic-901226-01.bin", &b), *rc = lee(argv[2], "chargen-901225-01.bin", &c);
        if (rk && rb && rc) {
            CK(c64_carga(&M, prg, nprg, rk, rb, rc, "j.prg") == 0, "con las ROM de verdad");
            M.destino = M.pantalla;
            for (int i = 0; i < 250; i++) c64_cuadro(&M);
            int hay = 0; for (int i = 0; i < 1000; i++) if (!memcmp(M.ram + 0x400 + i, "\x13\x0F\x0D\x01\x20\x37\x34\x34", 8)) hay = 1;   /* "SOMA 744" en codigos de pantalla */
            CK(hay, "el BASIC arranca, se teclea RUN y el programa escribe SOMA 744");
            CK(c64_carga(&M, d64, nd, rk, rb, rc, "d.d64") == 0, "el disco con las ROM de verdad");
            for (int i = 0; i < 400; i++) c64_cuadro(&M);
            hay = 0; for (int i = 0; i < 1000; i++) if (!memcmp(M.ram + 0x400 + i, "\x13\x0F\x0D\x01\x20\x37\x34\x34", 8)) hay = 1;
            CK(hay, "LOAD\"*\",8,1 y RUN: el primer programa del disco se carga y corre");
        } else printf("   (sin las ROM de verdad en %s)\n", argv[2]);
    }
    printf("%s  Commodore 64 (744): %d comprobaciones, %d fallos\n", fails ? "MAL" : "ok ", checks, fails);
    return fails != 0;
}
