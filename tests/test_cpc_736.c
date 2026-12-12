/* SOMA_736_AMSTRAD_CPC: el Amstrad CPC en el anfitrion (cpc.c y cpc_fdc.c con el Z80 de md_z80.c y el AY de ay8910.c), sin la ROM
 * de Amstrad: tests/cpc_prueba_736.py hace una instantanea con un programa propio (tests/asm/cpc_736.s), una ROM del sistema vacia
 * y dos .dsk (uno normal y otro extendido con un sector de proteccion).
 *   build/tests/test_cpc_736 CARPETA   [CARPETA_ROM_REAL: cpc6128.rom y amsdos.rom, opcional; con el .dsk normal arranca AMSDOS]
 * Comprueba: la imagen (modo 1, plumas, borde), la interrupcion cada 52 lineas, el teclado y el joystick por el AY, el tono, las
 * partidas guardadas, el uPD765 (recalibrar, buscar, leer, escribir, READ ID, sector que no esta, unidad B), los .dsk, lo que se
 * teclea al arrancar y su sitio en Consolas (emu_sis). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cpc.h"
#include "emu_sis.h"

int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam);
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam) { (void)tam; return c && n > 0x104 && !memcmp(c + 0x100, "SEGA", 4); }

static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static struct cpc C;
static uint8_t *lee(const char *d, const char *n, uint32_t *t)
{
    char r[512]; snprintf(r, sizeof r, "%s/%s", d, n);
    FILE *f = fopen(r, "rb"); if (!f) { *t = 0; return 0; }
    fseek(f, 0, SEEK_END); long k = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)k + 1); *t = fread(b, 1, (size_t)k, f) == (size_t)k ? (uint32_t)k : 0; fclose(f); return b;
}
static void fdc_orden(const uint8_t *v, int n) { for (int i = 0; i < n; i++) { CK((cpc_ent(&C, 0xFB7E) & 0xC0) == 0x80, "el FDC espera la orden"); cpc_sal(&C, 0xFB7F, v[i]); } }
static int fdc_resultado(uint8_t *r) { int n = 0; while ((cpc_ent(&C, 0xFB7E) & 0xD0) == 0xD0 && n < 7) r[n++] = cpc_ent(&C, 0xFB7F); return n; }
static uint8_t dato(int p, int s, int i) { return (uint8_t)(p * 16 + s + i); }

int main(int argc, char **argv)
{
    if (argc < 2) { printf("uso: test_cpc_736 carpeta [carpeta_rom_real]\n"); return 2; }
    uint32_t ns, nsis, nd, ne; uint8_t *sna = lee(argv[1], "prueba_736.sna", &ns), *sis = lee(argv[1], "sistema_736.rom", &nsis);
    uint8_t *dsk = lee(argv[1], "datos_736.dsk", &nd), *dske = lee(argv[1], "sistema_736.dsk", &ne);
    if (!ns || !nsis || !nd || !ne) { printf("faltan los archivos de tests/cpc_prueba_736.py\n"); return 2; }
    static uint8_t amsdos[16384];
    /* ---------------------------------------------------------------- la instantanea: imagen, interrupcion, teclado, sonido */
    CK(cpc_es_sna(sna, ns) && !cpc_es_dsk(sna, ns) && cpc_es_dsk(dsk, nd) && cpc_es_dsk(dske, ne), "los formatos");
    CK(cpc_carga(&C, sna, ns, 0, 0, 0, 0, "x.sna") == -2, "sin la ROM del sistema, -2");
    CK(cpc_carga(&C, sna, 100, sis, nsis, 0, 0, "x.sna") == -1, "una instantanea cortada no vale");
    CK(cpc_carga(&C, sna, ns, sis, nsis, 0, 0, "/r/Prueba CPC.sna") == 0 && C.tipo == CPC_SNA && !strcmp(C.titulo, "Prueba CPC"), "la instantanea se carga");
    cpc_pon_salida(&C, 48000);
    static int16_t son[1 << 17]; int np = 0;
    for (int i = 0; i < 30; i++) { C.destino = C.pantalla; cpc_cuadro(&C); (void)cpc_saca(&C, son, (int)(sizeof son / 4)); }   /* el programa llena la pantalla */
    uint8_t i0 = C.ram[0x8002]; int64_t l0 = C.lineas;
    for (int i = 0; i < 50; i++) { C.destino = C.pantalla; cpc_cuadro(&C); np += cpc_saca(&C, son + 2 * np, (int)(sizeof son / 4) - np); }
    CK((uint8_t)(C.ram[0x8002] - i0) == (uint8_t)300, "300 interrupciones por segundo: %d en 50 cuadros", (uint8_t)(C.ram[0x8002] - i0));
    CK(C.lineas - l0 == 50 * 312, "312 lineas por cuadro (%lld en 50)", (long long)(C.lineas - l0));
    CK(C.modo == 1 && C.paleta[1] == 0x0A && C.paleta[16] == 0x14, "modo 1, la paleta y el borde");
    {   int col[4] = { 0, 0, 0, 0 }, borde = 0, raro = 0;
        uint32_t P[4] = { cpc_color(0x04), cpc_color(0x0A), cpc_color(0x0C), cpc_color(0x0B) };
        for (int y = 40; y < 230; y += 3) for (int x = 40; x < 340; x += 5) { uint32_t v = C.pantalla[y * CPC_ANCHO + x]; int k = 0; while (k < 4 && v != P[k]) k++; if (k < 4) col[k]++; else raro++; }
        for (int y = 2; y < 20; y++) if (C.pantalla[y * CPC_ANCHO + 200] == cpc_color(0x14)) borde++;
        CK(col[0] && col[1] && col[2] && col[3] && !raro, "las cuatro plumas en la pantalla (%d %d %d %d, %d de otro color)", col[0], col[1], col[2], col[3], raro);
        CK(borde == 18, "el borde, negro (%d)", borde); }
    {   int cruces = 0; for (int i = 1; i < np; i++) if ((son[2 * i] >= 0) != (son[2 * i - 2] >= 0)) cruces++;
        double f = cruces / 2.0 / (np / 48000.0);
        CK(f > 400 && f < 480, "el tono del AY: %.0f Hz (440)", f); }
    CK(C.ram[0x8000] == 0xFF && C.ram[0x8001] == 0xFF, "sin teclas, todo a 1 (%02X %02X)", C.ram[0x8000], C.ram[0x8001]);
    {   uint8_t k[32] = { 0 }; k[0x39 >> 3] |= (uint8_t)(1 << (0x39 & 7));   /* la barra espaciadora del PC */
        cpc_teclas_pc(&C, k); C.joy[0] = CPC_ARRIBA | CPC_F1; cpc_cuadro(&C);
        CK(!(C.ram[0x8001] & 0x80) && (C.ram[0x8001] | 0x80) == 0xFF, "el espacio, en la fila 5 bit 7 (%02X)", C.ram[0x8001]);
        CK((C.ram[0x8000] & 0x21) == 0 && (C.ram[0x8000] | 0x21) == 0xFF, "el joystick: arriba y disparo 1 en la fila 9 (%02X)", C.ram[0x8000]);
        memset(k, 0, sizeof k); k[0x43 >> 3] |= (uint8_t)(1 << (0x43 & 7)); cpc_teclas_pc(&C, k);
        CK(C.teclado[8] == 0x04, "F9 del PC es ESC (fila 8 bit 2)");
        memset(k, 0, sizeof k); cpc_teclas_pc(&C, k); C.joy[0] = 0; }
    {   static uint8_t e[300000]; uint32_t t = cpc_estado_guarda(&C, e, sizeof e);
        static struct cpc copia; memcpy(&copia, &C, sizeof C);
        for (int i = 0; i < 5; i++) cpc_cuadro(&C);
        CK(t > 131072 && cpc_estado_carga(&C, e, t) == 0 && !memcmp(C.ram, copia.ram, sizeof C.ram) && C.cuadros == copia.cuadros, "partida guardada y cargada");
        e[8] ^= 1; CK(cpc_estado_carga(&C, e, 7) < 0, "una partida cortada no vale"); }
    /* ---------------------------------------------------------------- el .dsk normal y el uPD765 */
    CK(cpc_carga(&C, dsk, nd, sis, nsis, 0, 0, "x.dsk") == -3, "un disco sin AMSDOS: -3");
    CK(cpc_carga(&C, dsk, nd, sis, nsis, amsdos, sizeof amsdos, "/r/datos.dsk") == 0 && C.pistas == 40 && C.caras == 1, "el disco: 40 pistas, una cara");
    CK(!strcmp(C.teclea, "RUN\"JUEGO.BAS\n"), "al arrancar se teclea RUN\"JUEGO.BAS (no el borrado) [%s]", C.teclea);
    {   uint8_t r[8]; uint8_t o1[] = { 0x07, 0x00 }; fdc_orden(o1, 2);
        uint8_t o2[] = { 0x08 }; fdc_orden(o2, 1); int n = fdc_resultado(r);
        CK(n == 2 && r[0] == 0x20 && r[1] == 0, "RECALIBRATE y SENSE INTERRUPT: ST0 20, pista 0");
        uint8_t o3[] = { 0x0F, 0x00, 0x05 }; fdc_orden(o3, 3); fdc_orden(o2, 1); n = fdc_resultado(r);
        CK(n == 2 && r[0] == 0x20 && r[1] == 5, "SEEK a la 5");
        fdc_orden(o2, 1); n = fdc_resultado(r); CK(n == 1 && r[0] == 0x80, "otro SENSE sin nada: orden no valida");
        uint8_t o4[] = { 0x46, 0x00, 5, 0, 0xC3, 2, 0xC4, 0x2A, 0xFF }; fdc_orden(o4, 9);
        int bien = 0, leidos = 0;
        while ((cpc_ent(&C, 0xFB7E) & 0xF0) == 0xF0 && leidos < 2000) { uint8_t v = cpc_ent(&C, 0xFB7F); int s = leidos < 512 ? 0xC3 : 0xC4; if (v == dato(5, s, leidos % 512)) bien++; leidos++; }
        n = fdc_resultado(r);
        CK(leidos == 1024 && bien == 1024, "READ DATA: dos sectores (%d leidos, %d bien)", leidos, bien);
        CK(n == 7 && r[0] == 0x40 && r[1] == 0x80 && r[5] == 0xC4, "y acaba por fin de cilindro, como en el CPC");
        uint8_t o5[] = { 0x46, 0x00, 5, 0, 0x99, 2, 0x99, 0x2A, 0xFF }; fdc_orden(o5, 9); n = fdc_resultado(r);
        CK(n == 7 && r[0] == 0x40 && r[1] == 0x04, "un sector que no esta: ST1 04");
        uint8_t o6[] = { 0x4A, 0x00 }; int ids = 0; for (int i = 0; i < 9; i++) { fdc_orden(o6, 2); n = fdc_resultado(r); if (n == 7 && r[3] == 5 && r[5] >= 0xC1 && r[5] <= 0xC9) ids |= 1 << (r[5] - 0xC1); }
        CK(ids == 0x1FF, "READ ID: los 9 sectores de la pista, girando");
        uint8_t o7[] = { 0x45, 0x00, 5, 0, 0xC5, 2, 0xC5, 0x2A, 0xFF }; fdc_orden(o7, 9);
        int esc = 0; while ((cpc_ent(&C, 0xFB7E) & 0xF0) == 0xB0 && esc < 600) { cpc_sal(&C, 0xFB7F, (uint8_t)(0xA0 ^ esc)); esc++; }
        n = fdc_resultado(r); uint32_t l; uint8_t *s = cpc_sector(&C, 5, 0, 0xC5, &l);
        CK(esc == 512 && n == 7 && s && l == 512 && s[0] == 0xA0 && s[511] == (uint8_t)(0xA0 ^ 511), "WRITE DATA: llega al .dsk en memoria");
        uint8_t o8[] = { 0x46, 0x01, 0, 0, 0xC1, 2, 0xC1, 0x2A, 0xFF }; fdc_orden(o8, 9); n = fdc_resultado(r);
        CK(n == 7 && (r[0] & 0x48) == 0x48 && (r[0] & 3) == 1, "la unidad B: no lista");
        uint8_t o9[] = { 0x04, 0x00 }; fdc_orden(o9, 2); n = fdc_resultado(r);
        CK(n == 1 && (r[0] & 0x20), "SENSE DRIVE STATUS: la A, lista"); }
    /* ---------------------------------------------------------------- el .dsk extendido: CP/M y un sector de proteccion */
    CK(cpc_carga(&C, dske, ne, sis, nsis, amsdos, sizeof amsdos, "x.dsk") == 0 && C.dsk_ext && C.pistas == 3, "el extendido");
    CK(!strcmp(C.teclea, "|CPM\n"), "formato SYSTEM sin archivos: |CPM [%s]", C.teclea);
    {   uint8_t r[8]; uint8_t o3[] = { 0x0F, 0x00, 0x01 }, o2[] = { 0x08 }; fdc_orden(o3, 3); fdc_orden(o2, 1); fdc_resultado(r);
        uint8_t o4[] = { 0x46, 0x00, 1, 0, 0xF0, 3, 0xF0, 0x2A, 0xFF }; fdc_orden(o4, 9);
        int leidos = 0, bien = 0; while ((cpc_ent(&C, 0xFB7E) & 0xF0) == 0xF0 && leidos < 2000) { if (cpc_ent(&C, 0xFB7F) == 0x5A) bien++; leidos++; }
        int n = fdc_resultado(r);
        CK(leidos == 512 && bien == 512 && n == 7 && r[0] == 0x40 && (r[1] & 0x20) && (r[2] & 0x20), "el sector de proteccion: sus 512 bytes y su error de datos (%d)", leidos); }
    {   uint8_t raro[0x200]; memset(raro, 0, sizeof raro); memcpy(raro, "MV - CPCEMU Disk-File\r\n", 23); raro[0x30] = 200; raro[0x31] = 3;
        CK(cpc_carga(&C, raro, sizeof raro, sis, nsis, amsdos, sizeof amsdos, "x.dsk") == -1, "un .dsk con 3 caras no vale"); }
    /* ---------------------------------------------------------------- en Consolas */
    CK(EMU_CPC.reconoce("/r/x.dsk", dsk, 256, nd) == 2 && EMU_CPC.reconoce("/r/x.sna", sna, 256, ns) == 2 && EMU_CPC.reconoce("/r/x.dsk", amsdos, 256, 9000) == 1, "reconoce .dsk y .sna");
    CK(emu_detecta("/r/x.dsk", dsk, 256, nd) == &EMU_CPC && emu_por_ext("juego.dsk") == &EMU_CPC && emu_por_ext("juego.sna") == &EMU_CPC, "emu_detecta y los .zip con un .dsk dentro");
    {   void *e = calloc(1, EMU_CPC.tam); const uint8_t *pz[3] = { sis, amsdos, sis + 16384 }; uint32_t pt[3] = { 16384, sizeof amsdos, 16384 };
        CK(EMU_CPC.carga_piezas(e, dsk, nd, pz, pt, -1, "x.dsk") == 0 && ((struct cpc *)e)->amsdos, "el sistema y el BASIC en dos archivos de 16 KB");
        int w, h, st; const uint32_t *im = EMU_CPC.imagen(e, &w, &h, &st);
        CK(im && w == CPC_ANCHO && h == CPC_ALTO && EMU_CPC.ancho_tv(e, w) == w && EMU_CPC.pal(e) && EMU_CPC.teclado, "la imagen, 50 Hz y el teclado");
        CK(strstr(EMU_CPC.no_juega(sna, ns), "cpc6128.rom") && strstr(EMU_CPC.no_juega(amsdos, 100), "No parece"), "y lo que dice si no juega");
        free(e); }
    /* ---------------------------------------------------------------- con la ROM de verdad (si se da): AMSDOS arranca el disco */
    if (argc > 2) {
        uint32_t nr, na; uint8_t *rr = lee(argv[2], "cpc6128.rom", &nr), *ra = lee(argv[2], "amsdos.rom", &na);
        if (rr && ra) {
            CK(cpc_carga(&C, dsk, nd, rr, nr, ra, na, "x.dsk") == 0, "con la ROM real");
            for (int i = 0; i < 300; i++) { C.destino = C.pantalla; cpc_cuadro(&C); }
            CK(C.fdc.pista[0] == 0 && C.teclea_t >= 300, "AMSDOS ha leido el disco (y no ha encontrado JUEGO.BAS, que no es BASIC)");
            free(rr); free(ra);
        } else printf("   (sin cpc6128.rom y amsdos.rom en %s: se salta)\n", argv[2]);
    }
    printf("%s Amstrad CPC (736): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", total, fallos);
    free(sna); free(sis); free(dsk); free(dske);
    return fallos ? 1 : 0;
}
