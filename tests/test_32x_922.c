/* SOMA_922_Z80_VENTANA: el Z80 ve la 68000 del 32X por su ventana de 32 KB (0x8000-0xFFFF + el banco).
 * El controlador de sonido estandar del 32X lee la musica del cartucho desde el Z80 (en 0x880000/0x900000: con el 32X, ahi esta el
 * cartucho) y habla con los SH-2 por los registros de 0xA15100. Antes, el Z80 iba directo a la Mega Drive: leia 0xFF y lo que
 * escribia se perdia (el Spider-Man: ni PWM ni FM). Aqui un programa del Z80 lee la cabecera por 0x880000 y escribe un registro
 * de comunicacion; y sin el adaptador en marcha, por 0x880000 no hay nada. */
#include <stdio.h>
#include <string.h>
#include "s32x.h"

static int checks, fails;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam);
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam) { (void)tam; return c && n > 0x104 && !memcmp(c + 0x100, "SEGA", 4); }

static struct s32x S;
static uint8_t ROM[0x20000];
static void pon32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }

/* el programa del Z80: banco = dir >> 15, nueve escrituras en 0x6000, el bit bajo primero */
static int banco(uint8_t *p, int i, uint32_t dir)
{
    p[i++] = 0x21; p[i++] = 0x00; p[i++] = 0x60;                         /* ld hl,6000h */
    uint32_t b = dir >> 15;
    for (int k = 0; k < 9; k++) { p[i++] = 0x36; p[i++] = (uint8_t)(b >> k & 1); }   /* ld (hl),n */
    return i;
}
static void prueba(int con_adaptador)
{
    CK(s32x_carga(&S, ROM, sizeof ROM, -1) == 0, "carga");
    s32x_pon_salida(&S, 44100);
    if (con_adaptador) S.adaptador |= 1;
    uint8_t *z = S.md.zram; int i = 0;
    memset(z, 0, 0x2000);
    i = banco(z, i, 0x880000);
    z[i++] = 0x3A; z[i++] = 0x00; z[i++] = 0x81;                         /* ld a,(8100h): el cartucho en 0x880100 */
    z[i++] = 0x32; z[i++] = 0x00; z[i++] = 0x10;                         /* ld (1000h),a */
    z[i++] = 0x3A; z[i++] = 0x01; z[i++] = 0x81;                         /* ld a,(8101h) */
    z[i++] = 0x32; z[i++] = 0x01; z[i++] = 0x10;                         /* ld (1001h),a */
    i = banco(z, i, 0xA10000);
    z[i++] = 0x3E; z[i++] = 0x5A;                                         /* ld a,5Ah */
    z[i++] = 0x32; z[i++] = 0x21; z[i++] = 0xD1;                         /* ld (0D121h),a: 0xA15121, el byte bajo de COMM0 */
    z[i++] = 0x18; z[i++] = 0xFE;                                         /* jr $ */
    S.md.z80_reset = 0; S.md.z80_busreq = 0;
    for (int f = 0; f < 3; f++) s32x_cuadro(&S);
}

int main(void)
{
    setvbuf(stdout, 0, _IONBF, 0);
    memset(ROM, 0, sizeof ROM);
    memcpy(ROM + 0x100, "SEGA 32X        ", 16); pon32(ROM, 0x00FFFF00); pon32(ROM + 4, 0x200); ROM[0x200] = 0x60; ROM[0x201] = 0xFE;

    prueba(1);
    CK(S.md.zram[0x1000] == 'S' && S.md.zram[0x1001] == 'E', "con el 32X, el Z80 lee el cartucho por 0x880000");
    CK((S.comm[0] & 0xFF) == 0x5A, "con el 32X, el Z80 escribe en los registros de comunicacion (0xA15121)");
    if (fails) printf("  leido %02X %02X, COMM0 %04X\n", S.md.zram[0x1000], S.md.zram[0x1001], S.comm[0]);

    prueba(0);
    CK(S.md.zram[0x1000] != 'S', "sin el adaptador en marcha, en 0x880000 no esta el cartucho");

    printf("test_32x_922: %d comprobaciones, %d fallos\n", checks, fails);
    return fails != 0;
}
