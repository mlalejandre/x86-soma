/* SOMA_690_ATARI2600: prueba de anfitrion del Atari 2600 (a26.c con el 6502 de cpu6502.c) y de su sitio en Consolas (emu_sis.c).
 *   build/tests/test_a26_690 ROM_PROPIA
 * ROM_PROPIA la genera tests/a26_rom_690.py (F8 de 8 KB: cuadro NTSC con temporizador, campo de juego, jugador, bola, sonido). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>                                                 /* SOMA_917: offsetof */
#include "a26.h"
#include "a26_paleta.h"
#include "emu_sis.h"

int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam);
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam) { (void)tam; return c && n > 0x104 && !memcmp(c + 0x100, "SEGA", 4); }

static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static struct a26 A, B;
static uint8_t rom[A26_ROM_MAX];
static int16_t audio[1 << 16];
static uint32_t img1[A26_ANCHO * A26_LINEAS];

/* ---------------------------------------------------------------- cartuchos: cada KB lleva su numero */
static void marca(uint32_t tam, uint32_t trozo)
{
    for (uint32_t i = 0; i < tam; i++) rom[i] = (uint8_t)(i / trozo);
}
static void prueba_cartuchos(void)
{
    int sc;
    marca(2048, 1024); CK(a26_detecta(rom, 2048, &sc) == A26_2K, "2K");
    marca(4096, 1024); CK(a26_detecta(rom, 4096, &sc) == A26_4K, "4K");
    marca(8192, 1024); rom[5] = 1; CK(a26_detecta(rom, 8192, &sc) == A26_F8 && !sc, "F8 sin SuperChip (sc %d)", sc);
    memset(rom, 0x33, 8192); rom[300] = 0; rom[4096 + 300] = 1; CK(a26_detecta(rom, 8192, &sc) == A26_F8 && sc, "F8 con SuperChip");
    marca(8192, 1024); rom[100] = 0x8D; rom[101] = 0xE0; rom[102] = 0x1F; CK(a26_detecta(rom, 8192, &sc) == A26_E0, "E0 por su firma");
    marca(8192, 1024); rom[10] = 0x85; rom[11] = 0x3F; rom[20] = 0x85; rom[21] = 0x3F; CK(a26_detecta(rom, 8192, &sc) == A26_3F, "3F por su firma");
    marca(12288, 1024); CK(a26_detecta(rom, 12288, &sc) == A26_FA && sc, "FA");
    marca(16384, 1024); rom[5] = 1; CK(a26_detecta(rom, 16384, &sc) == A26_F6, "F6");
    marca(16384, 1024); rom[200] = 0xAD; rom[201] = 0xE5; rom[202] = 0xFF; CK(a26_detecta(rom, 16384, &sc) == A26_E7, "E7 por su firma");
    marca(32768, 1024); rom[5] = 1; CK(a26_detecta(rom, 32768, &sc) == A26_F4, "F4");
    CK(a26_detecta(rom, 1000, &sc) < 0, "1000 bytes: nada");

    /* F6: los puntos calientes $1FF6-$1FF9 */
    marca(16384, 4096); rom[1] = 1;
    CK(a26_carga(&A, rom, 16384, -1, "x.a26") == 0 && A.tipo == A26_F6, "carga F6");
    (void)a26_lee(&A, 0x1FF8); CK(a26_lee(&A, 0x1000) == 2, "F6 banco 2: %d", a26_lee(&A, 0x1000));
    a26_esc(&A, 0x1FF7, 0); CK(a26_lee(&A, 0x1800) == 1, "F6 banco 1 al escribir");
    CK(a26_lee(&A, 0xF000) == 1, "las 13 lineas: $F000 es $1000");
    /* E0: tres trozos de 1K que se eligen y el cuarto fijo */
    marca(8192, 1024); rom[100] = 0x8D; rom[101] = 0xE0; rom[102] = 0x1F; rom[1] = 0;
    CK(a26_carga(&A, rom, 8192, -1, "x.a26") == 0 && A.tipo == A26_E0, "carga E0");
    (void)a26_lee(&A, 0x1FE5); (void)a26_lee(&A, 0x1FEB); (void)a26_lee(&A, 0x1FF1);
    CK(a26_lee(&A, 0x1000) == 5 && a26_lee(&A, 0x1400) == 3 && a26_lee(&A, 0x1800) == 1 && a26_lee(&A, 0x1C00) == 7, "E0: %d %d %d %d",
       a26_lee(&A, 0x1000), a26_lee(&A, 0x1400), a26_lee(&A, 0x1800), a26_lee(&A, 0x1C00));
    /* 3F: el banco se elige escribiendo en $3F; los ultimos 2K fijos */
    marca(8192, 2048); rom[10] = 0x85; rom[11] = 0x3F; rom[20] = 0x85; rom[21] = 0x3F;
    CK(a26_carga(&A, rom, 8192, -1, "x.a26") == 0 && A.tipo == A26_3F, "carga 3F");
    a26_esc(&A, 0x3F, 2); CK(a26_lee(&A, 0x1100) == 2 && a26_lee(&A, 0x1900) == 3, "3F: %d %d", a26_lee(&A, 0x1100), a26_lee(&A, 0x1900));
    /* SuperChip: escribir en $1000-$107F, leer en $1080-$10FF */
    memset(rom, 0x44, 8192); rom[4096 + 300] = 1;
    CK(a26_carga(&A, rom, 8192, -1, "x.a26") == 0 && A.sc, "carga F8 SC");
    a26_esc(&A, 0x1012, 0x5A); CK(a26_lee(&A, 0x1092) == 0x5A, "SuperChip RAM");
    /* E7: 1K de RAM en $1000 (trozo 7) y 256 bytes en $1800/$1900 */
    marca(16384, 2048); rom[200] = 0xAD; rom[201] = 0xE5; rom[202] = 0xFF;
    CK(a26_carga(&A, rom, 16384, -1, "x.a26") == 0 && A.tipo == A26_E7, "carga E7");
    (void)a26_lee(&A, 0x1FE3); CK(a26_lee(&A, 0x1000) == 3, "E7 trozo 3");
    CK(a26_lee(&A, 0x1A00) == 7, "E7: lo fijo es el final del ultimo trozo");
    (void)a26_lee(&A, 0x1FE7); a26_esc(&A, 0x1010, 0x77); CK(a26_lee(&A, 0x1410) == 0x77, "E7 RAM de 1K");
    (void)a26_lee(&A, 0x1FE9); a26_esc(&A, 0x1820, 0x66); CK(a26_lee(&A, 0x1920) == 0x66, "E7 RAM de 256");
    (void)a26_lee(&A, 0x1FE8); CK(a26_lee(&A, 0x1920) != 0x66, "E7: otro banco de 256");
}

/* ---------------------------------------------------------------- la TIA: HMOVE, VDEL y la RIOT */
static void prueba_tia(void)
{
    marca(4096, 1024);
    rom[0xFFC] = 0x00; rom[0xFFD] = 0xF0;
    CK(a26_carga(&A, rom, 4096, -1, "x.a26") == 0, "carga 4K");
    A.tia.pos[0] = 50; A.tia.pos[4] = 0;
    a26_esc(&A, 0x20, 0x10); a26_esc(&A, 0x24, 0xF0); a26_esc(&A, 0x2A, 0);
    CK(A.tia.pos[0] == 49 && A.tia.pos[4] == 1, "HMOVE: %d %d", A.tia.pos[0], A.tia.pos[4]);
    a26_esc(&A, 0x2B, 0); a26_esc(&A, 0x2A, 0); CK(A.tia.pos[0] == 49, "HMCLR");
    a26_esc(&A, 0x1B, 0xAA); a26_esc(&A, 0x1C, 0x55); CK(A.tia.grp_v[0] == 0xAA && A.tia.grp[1] == 0x55, "VDEL: GRP1 copia GRP0");
    a26_esc(&A, 0x1B, 0x11); CK(A.tia.grp_v[1] == 0x55, "VDEL: GRP0 copia GRP1");
    /* RAM de la RIOT y su espejo en la pila ($180) */
    a26_esc(&A, 0x85, 0x99); CK(a26_lee(&A, 0x185) == 0x99, "RAM en $80 y $180");
    /* el temporizador: 10 x 8 ciclos */
    A.ini = A.reloj = 0; A.cpu.op_ciclos = 0;
    a26_esc(&A, 0x295, 10);
    A.ini = 3u * 8u * 4u; CK(a26_lee(&A, 0x284) == 6, "INTIM tras 32 ciclos: %d", a26_lee(&A, 0x284));
    CK(!(a26_lee(&A, 0x285) & 0x80), "TIMINT todavia no");
    A.ini = 3u * 8u * 11u + 6u; CK(a26_lee(&A, 0x285) & 0x80, "TIMINT al pasar por cero");
    /* interruptores: Reset y Select a 0 mientras se pulsan, color en el bit 3 */
    A.consola = A26_RESET; CK((a26_lee(&A, 0x282) & 0x0B) == 0x0A, "SWCHB con Reset: %02X", a26_lee(&A, 0x282));
    A.consola = 0; A.color_bn = 1; CK((a26_lee(&A, 0x282) & 0x0B) == 0x03, "SWCHB en blanco y negro");
    /* los paddles: el condensador tarda en cargarse segun la posicion */
    A.hay_paddles = 1; A.paddle[0] = 200; A.paddle[1] = 0;
    a26_esc(&A, 0x01, 0x80); a26_esc(&A, 0x01, 0x00);
    A.reloj += 228u * 20u;
    CK(!(a26_lee(&A, 0x08) & 0x80) && (a26_lee(&A, 0x09) & 0x80), "paddles: 0 cargado, 200 todavia no");
    A.reloj += 228u * 200u; A.ini = A.reloj;
    CK(a26_lee(&A, 0x08) & 0x80, "paddle 0 cargado al rato");
}

/* ---------------------------------------------------------------- la ROM de prueba entera */
static uint32_t pix(struct a26 *a, int linea, int x) { return a->pantalla[(uint32_t)linea * A26_ANCHO + (uint32_t)x]; }
static void prueba_rom(const char *ruta)
{
    FILE *f = fopen(ruta, "rb"); if (!f) { CK(0, "no puedo leer %s", ruta); return; }
    uint32_t n = (uint32_t)fread(rom, 1, sizeof rom, f); fclose(f);
    CK(n == 8192, "la ROM de prueba es de 8 KB");
    CK(a26_carga(&A, rom, n, -1, ruta) == 0 && A.tipo == A26_F8 && !A.sc, "carga F8 (tipo %d)", A.tipo);
    a26_pon_salida(&A, 48000);
    int na = 0;
    for (int i = 0; i < 30; i++) { A.destino = A.pantalla; a26_cuadro(&A); na += a26_saca(&A, audio + 2 * na, (int)(sizeof audio / 4) - na); }
    CK(A.lineas_cuadro == 262, "262 lineas por cuadro (%d)", A.lineas_cuadro);
    CK(A.norma == A26_NTSC, "NTSC");
    CK(A.ram[0] == 0x42, "el trampolin del banco 0 ha escrito $42 ($%02X)", A.ram[0]);
    CK(A.ystart == 31, "la imagen empieza en la linea 31 (%d)", A.ystart);
    int w, h; const uint32_t *im = a26_imagen(&A, &w, &h);
    CK(w == 160 && h == 210 && im == A.mezcla + 31 * 160 && !memcmp(im, A.pantalla + 31 * 160, 160 * 210 * 4), "imagen de 160x210 (SOMA_735: la del fosforo, igual en una imagen quieta)");
    uint32_t fondo = A26_PAL_NTSC[0x84 >> 1], cpf = A26_PAL_NTSC[0xC6 >> 1], cp0 = A26_PAL_NTSC[0x1E >> 1];
    int l = 120;
    CK(pix(&A, l, 0) == cpf && pix(&A, l, 3) == cpf && pix(&A, l, 4) == fondo, "PF0 a la izquierda (%06X %06X)", pix(&A, l, 0), pix(&A, l, 4));
    CK(pix(&A, l, 80) == cpf && pix(&A, l, 83) == cpf && pix(&A, l, 84) == fondo, "PF0 repetido a la derecha");
    CK(pix(&A, l, 17) == fondo && pix(&A, l, 18) == cp0 && pix(&A, l, 25) == cp0 && pix(&A, l, 26) == fondo, "jugador 0 en x = 18..25 (%06X %06X %06X)",
       pix(&A, l, 17), pix(&A, l, 18), pix(&A, l, 26));
    CK(pix(&A, 39, 50) == 0 && pix(&A, 40, 50) == fondo && pix(&A, 231, 50) == fondo && pix(&A, 232, 50) == 0, "VBLANK negro hasta la 39 y desde la 232");
    CK(A.ram[1] & 0x80, "colision bola-campo (CXBLPF $%02X)", A.ram[1]);
    CK(A.ram[2] & 0x80, "boton suelto");
    CK(A.ram[3] == 0xFF, "palancas sueltas ($%02X)", A.ram[3]);
    uint8_t c0 = A.ram[4];
    A.joy[0] = A26_DCHA | A26_FUEGO; A.joy[1] = A26_ARRIBA;
    a26_cuadro(&A); a26_cuadro(&A);
    CK(!(A.ram[2] & 0x80), "boton pulsado (INPT4 $%02X)", A.ram[2]);
    CK(A.ram[3] == 0x7E, "SWCHA: derecha del 1 y arriba del 2 ($%02X)", A.ram[3]);
    CK((uint8_t)(A.ram[4] - c0) == 2, "un INC por cuadro");
    A.joy[0] = A.joy[1] = 0;
    /* el sonido: un tono de unos 1,4 kHz */
    na += a26_saca(&A, audio + 2 * na, (int)(sizeof audio / 4) - na);
    CK(na > 48000 * 30 / 60 * 9 / 10 && na < 48000 * 32 / 60 * 11 / 10, "muestras de sonido: %d", na);
    int cruces = 0; long e = 0;
    for (int i = 2000; i < na; i++) { e += labs(audio[2 * i]); if ((audio[2 * i] >= 0) != (audio[2 * i - 2] >= 0)) cruces++; }
    double hz = cruces / 2.0 / ((na - 2000) / 48000.0);
    CK(e / (na - 2000) > 1000 && hz > 1200 && hz < 1700, "tono: energia %ld, %.0f Hz", e / (na - 2000), hz);
    /* partida guardada: cargarla y repetir da lo mismo */
    static uint8_t est[1 << 16];
    uint32_t t = a26_estado_guarda(&A, est, sizeof est);
    CK(t == a26_estado_tam() && t > 1000, "estado de %u bytes", t);
    A.joy[0] = A26_IZQ;
    for (int i = 0; i < 5; i++) a26_cuadro(&A);
    memcpy(img1, A.pantalla, sizeof img1); uint8_t r4 = A.ram[4];
    CK(a26_estado_carga(&A, est, t) == 0, "carga el estado");
    A.joy[0] = A26_IZQ; A.destino = A.pantalla;
    for (int i = 0; i < 5; i++) a26_cuadro(&A);
    CK(!memcmp(img1, A.pantalla, sizeof img1) && A.ram[4] == r4, "mismo resultado tras cargar el estado");
    CK(a26_estado_carga(&A, est, t - 1) != 0, "estado corto: no");
    {   /* SOMA_917_PARTIDAS_SEGURAS: un banco o un desplazamiento de la ROM enormes en la partida (0xFFFFFC00 + 1024 = 0 pasaba el
         * limite) se quedan dentro de la ROM */
        static uint8_t e2[1 << 16]; memcpy(e2, est, t);
        uint32_t enorme = 0xFFFFFC00u; for (int i = 0; i < 4; i++) memcpy(e2 + 8 + offsetof(struct a26, map) + 4u * (uint32_t)i, &enorme, 4);
        int bmal = 0x7FFFFFFF; memcpy(e2 + 8 + offsetof(struct a26, banco), &bmal, 4);
        CK(a26_estado_carga(&A, e2, t) == 0 && A.map[0] + 1024u <= A.rom_tam && A.map[3] + 1024u <= A.rom_tam && A.banco >= 0 && A.banco < 256, "SOMA_917: banco y ROM de la partida, dentro");
        for (int i = 0; i < 3; i++) a26_cuadro(&A);
        CK(a26_estado_carga(&A, est, t) == 0, "SOMA_917: y la buena otra vez");
    }
    est[8 + 4] ^= 0xFF; (void)a26_estado_carga(&A, est, t);       /* basura: no debe romper nada */
    for (int i = 0; i < 3; i++) a26_cuadro(&A);
    /* PAL forzada */
    CK(a26_carga(&B, rom, n, 2, ruta) == 0 && B.norma == A26_PAL && B.alto == 250, "PAL a la fuerza");
    for (int i = 0; i < 10; i++) { B.destino = B.pantalla; a26_cuadro(&B); }
    CK(B.norma == A26_PAL, "sigue PAL aunque el cuadro sea de 262");
    CK(B.pantalla[120 * 160 + 0] == A26_PAL_PAL[0xC6 >> 1], "colores de la paleta PAL");
}

/* ---------------------------------------------------------------- en Consolas */
static void prueba_consolas(const char *ruta)
{
    CK(emu_detecta("/roms/pitfall.a26", rom, 0x200, 4096) == &EMU_A26, ".a26");
    CK(emu_detecta("/roms/combat.bin", rom, 0x200, 2048) == &EMU_A26, ".bin de 2K sin cabecera SEGA");
    CK(emu_detecta("/roms/raro.bin", rom, 0x200, 5000) == 0, ".bin de 5000 bytes: nada");
    CK(emu_es_rom("x.A26"), "emu_es_rom .a26");
    FILE *f = fopen(ruta, "rb"); if (!f) return;
    uint32_t n = (uint32_t)fread(rom, 1, sizeof rom, f); fclose(f);
    const struct emu_sis *s = &EMU_A26;
    void *e = calloc(1, s->tam);
    CK(s->carga(e, rom, n, -1, ruta) == 0, "carga por emu_sis");
    s->salida(e, 48000);
    s->mandos(e, EB_X, 0, 0); s->mandos(e, EB_X | EB_Z, 0, 0);   /* Q sigue pulsada: no vuelve a cambiar */
    struct a26 *a = (struct a26 *)e;
    CK(a->dificultad[0] == 1 && a->color_bn == 1, "Q y E alternan dificultad y color (%d %d)", a->dificultad[0], a->color_bn);
    s->mandos(e, EB_B | EB_DCHA | EB_IZQ | EB_START, 0, 0);
    CK(a->joy[0] == (A26_FUEGO | A26_IZQ) && (a->consola & A26_RESET), "boton, cruceta sin opuestas y Reset");
    for (int i = 0; i < 4; i++) s->cuadro(e, 1);
    int w, h, st; const uint32_t *p = s->imagen(e, &w, &h, &st);
    CK(p && w == 160 && h == 210 && st == 160 && s->ancho_tv(e, w) == 320, "imagen %dx%d, en pantalla %d", w, h, s->ancho_tv(e, w));
    CK(!s->pal(e) && strstr(s->region_txt(e), "F8"), "region: %s", s->region_txt(e));
    uint32_t sr; int su; CK(!s->sram(e, &sr, &su) && !sr, "sin memoria de cartucho");
    /* SOMA_691_ATARI_MANDOS: los interruptores vuelven a la ventana y los paddles llegan por extra */
    CK(s->interruptores && s->extra, "el 2600 tiene interruptores y extra");
    uint32_t in = s->interruptores(e);
    CK((in & EI_HAY) && (in & EI_DIF1) && (in & EI_BN) && !(in & EI_DIF2) && !(in & EI_PADDLES), "interruptores %X", in);
    s->extra(e, EX_PADDLES | 200u);
    CK(a->hay_paddles && a->paddle[0] == 55 && (s->interruptores(e) & EI_PADDLES), "paddles a la derecha: resistencia baja (%d)", a->paddle[0]);
    s->extra(e, 0); CK(!a->hay_paddles, "sin paddles");
    CK(EMU_MD.interruptores == 0 && EMU_SNES.extra == 0, "las demas consolas no tienen");
    s->mandos(e, EB_B, 0, 0); s->extra(e, EX_PADDLES | 10u);
    CK((a26_lee(a, 0x280) & 0x80) == 0, "el boton del paddle 1 va en SWCHA bit 7");
    void *e3 = calloc(1, s->tam);
    CK(s->carga(e3, rom, n, 3, ruta) == 0 && ((struct a26 *)e3)->norma == A26_SECAM && strstr(s->region_txt(e3), "SECAM"), "SECAM con la region 3");
    free(e3);
    CK(s->estado_tam() <= 512u * 1024u, "el estado cabe en la region compartida");
    free(e);
}

/* SOMA_735_ATARI_FOSFORO: un cartucho de 4 KB que pinta las lineas pares en un cuadro y las impares en el siguiente (como los
 * textos de Ms. Pac-Man). Sin fosforo faltan la mitad de las lineas; con fosforo todas salen, a media luz y sin parpadeo. */
static void prueba_fosforo(void)
{
    static const uint8_t K[] = {
        0x78, 0xD8, 0xA2, 0xFF, 0x9A, 0xA9, 0x00, 0x85, 0x80,                         /* F000 */
        0xA9, 0x02, 0x85, 0x00, 0x85, 0x02, 0x85, 0x02, 0x85, 0x02, 0xA9, 0x00, 0x85, 0x00, /* F009 bucle: VSYNC */
        0xA9, 0x02, 0x85, 0x01, 0xA2, 0x25, 0x85, 0x02, 0xCA, 0xD0, 0xFB,            /* F017: 37 de VBLANK */
        0xA9, 0x00, 0x85, 0x01, 0xE6, 0x80, 0xA2, 0xC0,                              /* F022 */
        0x85, 0x02, 0x8A, 0x45, 0x80, 0x29, 0x01, 0xF0, 0x05, 0xA9, 0x00, 0x4C, 0x3A, 0xF0, /* F02A: la linea, blanca o negra */
        0xA9, 0x0E, 0x85, 0x09, 0xCA, 0xD0, 0xEB,                                    /* F038 */
        0xA9, 0x02, 0x85, 0x01, 0xA2, 0x1E, 0x85, 0x02, 0xCA, 0xD0, 0xFB, 0x4C, 0x09, 0xF0 };   /* F03F: 30 de overscan */
    memset(rom, 0xEA, 4096); memcpy(rom, K, sizeof K); rom[0xFFC] = 0x00; rom[0xFFD] = 0xF0;
    for (int fos = 0; fos < 2; fos++) {
        memset(&B, 0, sizeof B);
        CK(a26_carga(&B, rom, 4096, -1, "/r/rayas.a26") == 0, "el cartucho de rayas se carga");
        B.sin_fosforo = !fos;
        for (int i = 0; i < 40; i++) { B.destino = B.pantalla; a26_cuadro(&B); }
        int w, h; const uint32_t *im = a26_imagen(&B, &w, &h);
        int negras = 0, iguales = 0, lineas = 0; uint32_t gris = 0;
        for (int y = h / 4; y < h * 3 / 4; y++) {
            uint32_t c = im[y * A26_ANCHO + 80] & 0xFFFFFFu, d = im[(y + 1) * A26_ANCHO + 80] & 0xFFFFFFu;
            lineas++; if (!c) negras++; if (c == d) iguales++; if (c) gris = c;
        }
        if (!fos) CK(negras > lineas / 3 && iguales < lineas / 4, "sin fosforo: una linea si y otra no (%d negras de %d)", negras, lineas);
        else CK(!negras && iguales == lineas && (gris & 0xFF) > 0x30 && (gris & 0xFF) < 0xE0, "con fosforo: todas las lineas, a media luz (%06X, %d negras)", gris, negras);
    }
}

int main(int argc, char **argv)
{
    if (argc < 2) { printf("uso: test_a26_690 rom_propia.a26\n"); return 2; }
    prueba_cartuchos();
    prueba_tia();
    prueba_rom(argv[1]);
    prueba_consolas(argv[1]);
    prueba_fosforo();                                                 /* SOMA_735_ATARI_FOSFORO */
    printf("%s Atari 2600 (690): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", total, fallos);
    return fallos ? 1 : 0;
}
