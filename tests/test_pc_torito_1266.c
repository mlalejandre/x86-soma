/* SOMA_1266_ARRANQUE_CD: arrancar desde un CD: disquete emulado y programa suelto, con C: vacio, recien hecho por SOMA o con sistema, y con disquete en A: */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc_motor.h"
#include "pc_fat.h"
static struct pc_motor M; static struct pc_ctl K; static uint8_t SON[PC_SON_MAX * 4], CD[60 * 2048 + 2880 * 512], A[2880 * 512], C[4096 * 512]; static uint8_t *buf;
/* los fuentes, en tests/asm/pc_torito_1266.asm */
static const uint8_t DISQ[] = { 0x88, 0x16, 0x08, 0x05, 0xB8, 0x01, 0x02, 0xBB, 0x00, 0x05, 0x8E, 0xC3, 0x31, 0xDB, 0xB9, 0x02, 0x01, 0xB6, 0x00, 0xCD, 0x13, 0x26, 0xA1, 0x00, 0x00, 0xA3, 0x00, 0x05, 0xB8, 0x01, 0x03, 0xB9, 0x02, 0x00, 0xCD, 0x13, 0x88, 0x26, 0x04, 0x05, 0xB8, 0x01, 0x4B, 0xBE, 0x10, 0x05, 0xCD, 0x13, 0xB4, 0x08, 0xCD, 0x13, 0x89, 0x0E, 0x06, 0x05, 0xC6, 0x06, 0x0A, 0x05, 0xAC, 0xFB, 0xF4, 0xEB, 0xFD };
static const uint8_t SUELTO[] = { 0x88, 0x16, 0x08, 0x05, 0xBE, 0x36, 0x7C, 0xB4, 0x42, 0xCD, 0x13, 0x18, 0xC0, 0xA2, 0x04, 0x05, 0xBB, 0x00, 0x50, 0x8E, 0xC3, 0x26, 0xA1, 0x00, 0x08, 0xA3, 0x00, 0x05, 0xA1, 0xFE, 0x83, 0xA3, 0x02, 0x05, 0xB4, 0x41, 0xBB, 0xAA, 0x55, 0xCD, 0x13, 0x89, 0x1E, 0x06, 0x05, 0xC6, 0x06, 0x0A, 0x05, 0xAD, 0xFB, 0xF4, 0xEB, 0xFD, 0x10, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x50, 0x1E };
static const uint8_t DURO[] = { 0x88, 0x16, 0x08, 0x05, 0xC6, 0x06, 0x0A, 0x05, 0xC0, 0xFB, 0xF4, 0xEB, 0xFD };
static int archivo(void *x, struct pcr_op *o, uint8_t *d)
{
    (void)x; o->res = -1; uint32_t t = sizeof CD / 2048;
    if (o->op == PCR_CD_TOC) { struct pcr_toc q; memset(&q, 0, sizeof q); q.n = 1; q.fin = t; q.p[0].num = 1; memcpy(d, &q, sizeof q); o->res = sizeof q; }
    if (o->op == PCR_CD_LEE && o->off < t && o->n <= t - o->off) { memcpy(d, CD + o->off * 2048, o->n * 2048); o->res = (int)(o->n * 2048); }
    return 0;
}
static int fallos;
#define OK(x) do { if (!(x)) { printf("test_pc_torito_1266: FALLO linea %d (caso %d): %s\n", __LINE__, k, #x); fallos++; } } while (0)
static void corre(double s)
{
    for (double t = 0; t < s; t += .016) { K.a[0] = 16000; for (;;) { pcmo_orden(&M, PC_C_CORRE); if (!K.r[0]) break;
        uint8_t *p = K.d_unidad == 0 ? A : C; uint32_t n = K.d_unidad == 0 ? sizeof A : sizeof C; int bien = K.d_escribe == 0 && (K.d_lba + K.d_n) * 512 <= n; if (bien) memcpy(buf, p + K.d_lba * 512, K.d_n * 512); K.d_res = bien ? 0 : -1; K.d_listo = 1; K.a[0] = K.r[1] > 0 ? K.r[1] : 1; } }
}
static void catalogo(int medio, uint32_t n, uint32_t lba)
{
    memset(CD, 0, 40 * 2048); uint8_t *v = CD + 17 * 2048, *c = CD + 20 * 2048; memcpy(v + 1, "CD001\1EL TORITO SPECIFICATION", 30); v[0x47] = 20;
    c[0] = 1; c[30] = 0x55; c[31] = 0xAA; uint32_t t = 0; for (int i = 0; i < 32; i += 2) t += c[i] | (uint32_t)c[i + 1] << 8;
    t = 0x10000 - (t & 0xFFFF); c[28] = (uint8_t)t; c[29] = (uint8_t)(t >> 8); c[32] = 0x88; c[33] = (uint8_t)medio; c[38] = (uint8_t)n; c[40] = (uint8_t)lba; memcpy(CD + 31 * 2048, "\x34\x12", 2);
}
int main(void)
{
    uint8_t *img = malloc(PC_IMG_MAX), *ram; buf = malloc(PC_BUF_MAX); ram = malloc(pcmo_ram(5));
    memset(A, 0, sizeof A); memcpy(A, DURO, sizeof DURO); A[510] = 0x55; A[511] = 0xAA;
    /* 0: disquete del CD, sin disco C:. 1: programa suelto, sin C:. 2: C: recien hecho por SOMA. 3: C: con sistema y sin tocar nada. 4: lo mismo, con una tecla.
     * 5: con disquete en A:. 6: un CD que no arranca. 7: la suma del catalogo, mal. 8: un juego (C: antes que nada) */
    for (int k = 0; k < 9; k++) {
        static struct pc_req q; memset(&q, 0, sizeof q); q.ipms = 54000; q.perfil = 5; q.cd = 1; memset((void *)&K, 0, sizeof K); memset(ram, 0, 1024 * 1024);
        if (k == 0) { catalogo(2, 1, 40); uint8_t *f = CD + 40 * 2048; memset(f, 0, 2880 * 512); memcpy(f, DISQ, sizeof DISQ); f[510] = 0x55; f[511] = 0xAA; f[37 * 512] = 0x78; f[37 * 512 + 1] = 0x56; }
        if (k == 1) { catalogo(0, 4, 40); memset(CD + 40 * 2048, 0, 2048); memcpy(CD + 40 * 2048, SUELTO, sizeof SUELTO); CD[41 * 2048 - 2] = 0x57; CD[41 * 2048 - 1] = 0x7E; }
        if (k == 6) { CD[17 * 2048 + 8] ^= 1; }
        if (k == 7) { CD[17 * 2048 + 8] ^= 1; CD[20 * 2048 + 28] ^= 1; }
        if (k == 8) { CD[20 * 2048 + 28] ^= 1; }
        if (k >= 2) { memset(C, 0, sizeof C); q.d[2].total = sizeof C / 512; if (k == 2) for (uint32_t l = 0; l < 64; l++) (void)pcf_nuevo(sizeof C / 512 / PCF_CIL_SECT, 1, l, C + l * 512);
            else { C[446] = 0x80; C[446 + 8] = 63; C[510] = 0x55; C[511] = 0xAA; memcpy(C, "\xBE\x00\x7C\xBF\x00\x06\xB9\x00\x01\xFC\x31\xC0\x8E\xD8\x8E\xC0\xF3\xA5\xEA\x17\x06\x00\x00\xB8\x01\x02\xBB\x00\x7C\xB9\x01\x00\xBA\x80\x01\xCD\x13\xEA\x00\x7C\x00\x00", 42); memcpy(C + 63 * 512, DURO, sizeof DURO); C[63 * 512 + 510] = 0x55; C[63 * 512 + 511] = 0xAA; }
            if (k > 2) { q.d[2].total = sizeof C / 512; } memcpy(q.mbr[0], C, 512); }
        if (k == 5) q.d[0].total = sizeof A / 512;
        if (k == 8) q.arranque = 1;
        OK(pcmo_enciende(&M, &K, img, buf, SON, ram, pcmo_ram(5), &q, archivo) == 0);
        uint8_t *r = ram + 0x500; corre(3);
        if (k == 3 || k == 4) { OK(r[10] == 0 && M.m.tor.paso == 3); if (k == 4) { K.teclas[0x39 >> 3] |= 1 << (0x39 & 7); corre(.06); K.teclas[0x39 >> 3] = 0; } corre(4); }
        if (k == 0) { OK(r[10] == 0xAC && r[8] == 0 && r[0] == 0x78 && r[1] == 0x56 && r[4] == 3 && r[6] == 18 && r[7] == 79); OK(r[0x10] == 19 && r[0x11] == 2 && r[0x14] == 40); }
        if (k == 1 || k == 2 || k == 4) { OK(r[10] == 0xAD && r[8] == 0xE0 && r[0] == 0x34 && r[1] == 0x12 && r[2] == 0x57 && r[3] == 0x7E && r[4] == 0); OK(r[6] == 0x55 && r[7] == 0xAA); }
        if (k == 3 || k >= 5) OK(r[10] == 0xC0 && r[8] == (k == 5 ? 0 : 0x80));
    }
    free(img); free(buf); free(ram); if (fallos) return 1;
    printf("test_pc_torito_1266: OK\n"); return 0;
}
