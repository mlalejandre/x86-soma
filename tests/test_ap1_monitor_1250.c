/* SOMA_1250_AP1_MONITOR: el monitor propio del Apple 1: mirar una casilla y un tramo, guardar, seguir guardando, ejecutar, corregir, y las entradas que usan los programas */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mac_maq.h"
#include "ap_maq.h"
static int fallos; static struct ap_maq *M; static uint8_t ram[AP_RAM];
#define OK(x) do { if (!(x)) { printf("test_ap1_monitor_1250: FALLO linea %d: %s\n", __LINE__, #x); for (int y = 0; y < 24; y++) printf("  |%.40s|\n", (char *)M->txt[y]); if (++fallos > 5) exit(1); } } while (0)
static void corre(int ms) { while (ms-- > 0) { uint32_t f, us = 1000; while (ap_corre(M, us, &f)) us = f; } }
static void di(const char *s) { memset(M->txt, ' ', sizeof M->txt); M->cx = M->cy = 0; for (; *s; s++) { OK(ap_tecla(M, (uint8_t)*s)); corre(40); } corre(1500); }
static int lin(int y, const char *s) { char b[41]; memcpy(b, M->txt[y], 40); b[40] = 0; for (int i = 39; i >= 0 && b[i] == ' '; i--) b[i] = 0; return !strcmp(b, s); }
int main(void)
{
    M = calloc(1, sizeof *M); M->factor = 4; const char *q = 0; int bien = 0; OK(mac_rom_que(AP1_MONITOR, 256, &q, &bien) == 1u << MACP_AP1 && !strcmp(q, "Apple 1"));
    OK(!ap_enciende(M, AP_UNO, ram, AP1_MONITOR, 256)); corre(400); OK(lin(0, "\\") && M->cy == 1);
    di("300: a9 1f 0 FF\r"); OK(ram[0x300] == 0xA9 && ram[0x301] == 0x1F && ram[0x302] == 0 && ram[0x303] == 0xFF);
    di(":12 34\r"); OK(ram[0x304] == 0x12 && ram[0x305] == 0x34);                                        /* sigue donde se quedo */
    di("300\r"); OK(lin(2, "0300: A9")); di(".305\r"); OK(lin(1, " 1F 00 FF 12 34")); di("300.311\r"); OK(lin(2, "0300: A9 1F 00 FF 12 34 FF FF") && lin(3, "0308: 00 00 FF FF 00 00 FF FF") && lin(4, "0310: 00 00"));
    di("300.302 304 303\r"); OK(lin(2, "0300: A9 1F 00") && lin(3, "0304: 12") && lin(4, "0303: FF")); di("ff00\r"); OK(lin(2, "FF00: D8")); di("123456\r"); OK(!strncmp((char *)M->txt[2], "3456:", 5));
    di("30_04\r"); OK(lin(2, "0304: 12")); di("30G\r"); OK(lin(2, "0030: 00\\")); di("300\x1b"); OK(M->cx == 0 && M->txt[0][0] == '3'); di("304\r"); OK(lin(2, "0304: 12")); di("\r"); OK(M->cy == 2);
    /* el programa del manual: ensena todas las letras sin parar */
    di("0:a9 0 aa 20 ef ff e8 8a 4c 2 0\r"); OK(ram[0] == 0xA9 && ram[10] == 0); di("0.a\r"); OK(lin(2, "0000: A9 00 AA 20 EF FF E8 8A") && lin(3, "0008: 4C 02 00")); di("0R\r"); corre(6000); { int n = 0; for (int i = 0; i < 24 * 40; i++) n += ((char *)M->txt)[i] != ' '; OK(n > 500); }
    ap_tecla(M, 0x80); corre(400); di("\r"); OK(ram[0] == 0xA9);
    /* un programa que escribe un numero y una letra y vuelve al monitor: A=5C, una linea nueva, y JMP FF1F */
    di("280: a9 5c 20 dc ff a9 c1 20 ef ff a9 0b 20 e5 ff 4c 1f ff\r"); di("280R\r"); { int y = 2; OK(lin(y, "0280: A95CAB")); } di("280\r"); OK(lin(2, "0280: A9"));
    { char l[300]; memset(l, 'A', 299); l[299] = 0; di(l); di("\r"); di("280\r"); di("280\r"); OK(lin(2, "0280: A9")); }      /* una linea larguisima no lo pierde */
    if (fallos) return 1;
    printf("test_ap1_monitor_1250: OK (el monitor propio del Apple 1)\n"); return 0;
}
