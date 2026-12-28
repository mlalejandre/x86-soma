/* SOMA_1267_PUNTERO: el raton PS/2 no dice nada hasta que se mueve; con una pantalla nueva encuentra el puntero del sistema este donde este; y el reloj no vuelve atras al reiniciar */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc_motor.h"
static struct pc_motor MO; static struct pc_ctl K; static uint8_t SON[PC_SON_MAX * 4]; static struct pc_maq *M;
static int archivo(void *x, struct pcr_op *o, uint8_t *d) { (void)x; (void)d; o->res = -2; return 0; }
static int fallos;
#define OK(x) do { if (!(x)) { printf("test_pc_puntero_1267: FALLO linea %d: %s\n", __LINE__, #x); fallos++; } } while (0)
static uint32_t E(uint32_t p) { return M->c.ent(M, p, 1); }
static void S(uint32_t p, uint32_t v) { M->c.sal(M, p, v, 1); }
static int byte_raton(void) { for (int i = 0; i < 400; i++) { if ((E(0x64) & 0x21) == 0x21) return (int)E(0x60); (void)pcm_corre(M, 50); } return -1; }
static void orden(uint8_t v) { S(0x64, 0xD4); S(0x60, v); OK(byte_raton() == 0xFA); }
static int X, Y, pasos;                                                    /* el puntero del sistema, en 800 x 600 */
static void mueve(int fx, int fy, int b)
{
    pcm_raton(M, fx, fy, b); pasos = 0;
    for (;;) { int s = byte_raton(); if (s < 0) break; int dx = byte_raton(), dy = byte_raton(); OK((s & 8) && dx >= 0 && dy >= 0); if (s & 16) dx -= 256; if (s & 32) dy -= 256; X += dx; Y -= dy; X = X < 0 ? 0 : X > 799 ? 799 : X; Y = Y < 0 ? 0 : Y > 599 ? 599 : Y; pasos++; }
}
int main(void)
{
    uint8_t *img = malloc(PC_IMG_MAX), *buf = malloc(PC_BUF_MAX), *ram = calloc(1, pcmo_ram(5)); static struct pc_req q; q.ipms = 54000; q.perfil = 5; q.hora = 1798416000;
    OK(pcmo_enciende(&MO, &K, img, buf, SON, ram, pcmo_ram(5), &q, archivo) == 0); M = &MO.m; M->c.fl &= ~(uint32_t)PF_I; for (int i = 0; i < 10; i++) (void)pcm_corre(M, 16000);
    M->c.fl &= ~(uint32_t)PF_I; M->c.parado = 1; pcm_raton(M, 50000, 40000, 0); orden(0xF4);
    mueve(50000, 40000, 0); OK(pasos == 0);                                 /* encendido y quieto: callado, aunque los punteros no casen */
    M->sv.on = 1; M->sv.w = 800; M->sv.h = 600; X = 30; Y = 562; mueve(50000, 40000, 0); OK(pasos == 0);       /* pantalla nueva: tampoco */
    mueve(50200, 40000, 0); OK(X == 50200 * 799 / 65535 && Y == 40000 * 599 / 65535 && pasos > 160);           /* se mueve: a la esquina y a su sitio, saliera de donde saliera */
    mueve(20000, 10000, 1); OK(X == 20000 * 799 / 65535 && Y == 10000 * 599 / 65535 && pasos < 90);            /* y ya, sin rodeos */
    M->sv.w = 640; M->sv.h = 480; mueve(20000, 10000, 1); OK(pasos == 0);
    /* el reloj */
    while (M->t < 301ull * PC_HZ) (void)pcm_corre(M, 100000);
    pcm_reinicia(M); S(0x70, 2); uint32_t mi = E(0x71); OK(mi == 5);
    pcm_reinicia(M); S(0x70, 2); OK(E(0x71) == 5);
    free(img); free(buf); free(ram); if (fallos) return 1;
    printf("test_pc_puntero_1267: OK\n"); return 0;
}
