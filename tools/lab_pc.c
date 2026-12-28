/* SOMA_1295_TRASPASO: el laboratorio de SOMA PC: el motor de verdad, fuera de SOMA, con imagenes de disco y de CD y guiado por un guion en la entrada. Se compila y se usa con tools/lab_pc.sh.
 *   lab_pc -p classic|286|vga|gold|turbo|mmx [-a A.img] [-c C.img | -C C.img (se escribe)] [-d cd.iso] [-v ipms] [-s sonido.raw] < guion
 * El guion, una orden por linea: espera S; hasta TEXTO|S; escribe TEXTO (~ es Intro, teclado de Estados Unidos); tecla HEX...; baja HEX; sube HEX; raton X Y [B]; doble; disco a RUTA; foto NOMBRE (.ppm);
 * texto; informe; caja; hilos; vuelta; mem DIR N; ints S; traza CS:IP; mide NOMBRE; reinicia. «#» comenta. */
#define _GNU_SOURCE
#include <signal.h>
#include <ucontext.h>
#include <sys/time.h>
/* banco de pruebas: el motor de SOMA PC de verdad, con imagenes de disco y CD, guiado por un guion en la entrada */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <sys/wait.h>
#include "unidades.h"
#include "pc_comparte.h"
#include "pc_motor.h"
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
#define SEC (96u * 2048u)
static uint8_t *DS;
static int s_rd(void *c, uint64_t l, uint32_t n, void *b) { if (l + n > SEC) return -1; memcpy(b, DS + l * 512, (size_t)n * 512); return 0; }
static int s_wr(void *c, uint64_t l, uint32_t n, const void *b) { if (l + n > SEC) return -1; memcpy(DS + l * 512, b, (size_t)n * 512); return 0; }
static void *s_al(uint32_t n) { return malloc(n); }
static uint32_t s_ahora(void) { return 0x5D9A6000u; }
static struct pc_ctl K; static uint8_t *img, *buf, *son, *ram; static struct pc_motor *M; static struct { uint8_t *p; uint32_t n; } D[4]; static uint8_t *CD; static uint32_t ncd; static double reloj; static uint64_t leidos, cdl; static uint32_t RX = 32768, RY = 32768, RB; static FILE *snd;
static double ahora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static int archivo(void *x, struct pcr_op *o, uint8_t *d)
{
    (void)x; if (o->op < PCR_CD_TOC || o->op > PCR_CD_CRUDO) { pcs_atiende(o, d); return 0; } o->res = -1; if (!ncd) return 0;
    if (o->op == PCR_CD_TOC) { struct pcr_toc t; memset(&t, 0, sizeof t); t.n = 1; t.fin = ncd; t.p[0].lba = 0; t.p[0].num = 1; memcpy(d, &t, sizeof t); o->res = sizeof t; return 0; }
    if (o->op == PCR_CD_LEE && o->n && o->off < ncd && o->n <= ncd - o->off) { memcpy(d, CD + (size_t)o->off * 2048, o->n * 2048); o->res = (int)(o->n * 2048); cdl += o->n; }
    return 0;
}
static uint64_t RI[400000]; static volatile uint32_t nri; static void toma(int a, siginfo_t *b, void *u) { if (nri < 400000) RI[nri++] = ((ucontext_t *)u)->uc_mcontext.gregs[REG_RIP]; }
static void perfil(int on) { struct itimerval t = { { 0, on ? 1000 : 0 }, { 0, on ? 1000 : 0 } }; struct sigaction a; memset(&a, 0, sizeof a); a.sa_sigaction = toma; a.sa_flags = SA_SIGINFO | SA_RESTART; sigaction(SIGPROF, &a, 0); setitimer(ITIMER_PROF, &t, 0); if (!on) { FILE *f = fopen("/tmp/rip.txt", "w"); for (uint32_t i = 0; i < nri; i++) fprintf(f, "0x%lx\n", (unsigned long)RI[i]); fclose(f); nri = 0; } }
static void corre(double s)
{
    for (double t = 0; t < s; t += .016) {
        K.raton_x = RX; K.raton_y = RY; K.raton_b = RB; K.a[0] = 16000;
        for (;;) { pcmo_orden(M, PC_C_CORRE); if (snd && K.son_n) fwrite(son, 4, K.son_n, snd); if (K.apaga) { printf("[el PC se ha apagado solo a los %.0f s]\n", reloj); exit(0); } if (!K.r[0]) break; uint32_t u = K.d_unidad; int bien = u < 4 && K.d_n && K.d_lba < D[u].n && K.d_n <= D[u].n - K.d_lba; leidos += K.d_n; if (bien) { if (K.d_escribe) memcpy(D[u].p + (size_t)K.d_lba * 512, buf, K.d_n * 512); else memcpy(buf, D[u].p + (size_t)K.d_lba * 512, K.d_n * 512); } K.d_res = bien ? 0 : -1; K.d_listo = 1; K.a[0] = K.r[1] > 0 ? K.r[1] : 1; }
        reloj += .016;
    }
}
static void tec(int k, int abajo) { if (abajo) K.teclas[k >> 3] |= (uint8_t)(1 << (k & 7)); else K.teclas[k >> 3] &= (uint8_t)~(1 << (k & 7)); }
static void toca(int k, int may) { if (may) { tec(0x2A, 1); corre(.02); } tec(k, 1); corre(.05); tec(k, 0); if (may) tec(0x2A, 0); corre(.05); }
static void (*sal0)(void *, uint16_t, uint32_t, int); static void sal2(void *x, uint16_t p, uint32_t v, int n) { if (p == 0x2F8) putchar((int)(v & 127)); sal0(x, p, v, n); }
static void escribe(const char *s)
{
    static const char B[] = "\0\0331234567890-=\b\tqwertyuiop[]\r\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ", A[] = "\0\033!@#$%^&*()_+\b\tQWERTYUIOP{}\r\0ASDFGHJKL:\"~\0|ZXCVBNM<>?\0*\0 ";
    for (; *s; s++) { int ch = *s == '~' ? '\r' : *s; for (int i = 1; i < 58; i++) if (B[i] == ch || A[i] == ch) { toca(i, B[i] != ch); break; } }
}
static char *texto(int inf) { static char t[65537]; K.a[0] = inf; pcmo_orden(M, PC_C_TEXTO); int n = K.r[0]; memcpy(t, buf, n); t[n] = 0; for (int i = 0; i < n; i++) if ((uint8_t)t[i] > 126 || ((uint8_t)t[i] < 32 && t[i] != '\n')) t[i] = '.'; return t; }
static void foto(const char *n) { char r[300]; snprintf(r, sizeof r, "%s.ppm", n); FILE *f = fopen(r, "wb"); if (!f || !K.w) return; fprintf(f, "P6 %u %u 255\n", K.w, K.h); uint32_t *q = (uint32_t *)(void *)img; for (uint32_t i = 0; i < K.w * K.h; i++) { uint8_t c[3] = { q[i] >> 16, q[i] >> 8, q[i] }; fwrite(c, 1, 3, f); } fclose(f); printf("[foto %s %ux%u a los %.0f s]\n", n, K.w, K.h, reloj); }
static void pon(int u, const char *r, int guarda) { int f = open(r, guarda ? O_RDWR : O_RDONLY); struct stat s; if (f < 0 || fstat(f, &s)) { printf("no esta %s\n", r); exit(2); } void *p = mmap(0, (size_t)s.st_size, PROT_READ | PROT_WRITE, guarda ? MAP_SHARED : MAP_PRIVATE, f, 0); close(f); if (u == 4) { CD = p; ncd = (uint32_t)(s.st_size / 2048); } else { D[u].p = p; D[u].n = (uint32_t)(s.st_size / 512); } }
int main(int c, char **v)
{
    struct pc_req *q = calloc(1, sizeof *q); q->hora = 1798416000; q->compartida = 1; DS = calloc(SEC, 512); { struct exfat_io io = { s_rd, s_wr, 0, s_al, free, s_ahora }; exfat_format(&io, 0, SEC, "USUARIO", 1); unid_montar(UNID_USUARIO, &io, SEC); unid_mkdir("/usuario/SOMA PC", 0); unid_mkdir(PCS_CARPETA, 0); unid_escribir(PCS_CARPETA "/hola.txt", "hola de SOMA\r\n", 14, 0); } int p = 3; setvbuf(stdout, 0, _IOLBF, 0);
    for (int i = 1; i + 1 < c; i += 2) { if (!strcmp(v[i], "-p")) { for (p = 0; p < PCP_N && strcmp(PC_PERFILES[p].clave, v[i + 1]); p++) { } } else if (!strcmp(v[i], "-a")) pon(0, v[i + 1], 0); else if (!strcmp(v[i], "-c")) pon(2, v[i + 1], 0); else if (!strcmp(v[i], "-C")) pon(2, v[i + 1], 1); else if (!strcmp(v[i], "-d")) pon(4, v[i + 1], 0); else if (!strcmp(v[i], "-v")) q->ipms = (uint32_t)atoi(v[i + 1]); else if (!strcmp(v[i], "-s")) snd = fopen(v[i + 1], "wb"); }
    if (p >= PCP_N) { for (p = 0; p < PCP_N; p++) printf("%s\n", PC_PERFILES[p].clave); return 2; }
    q->perfil = (uint32_t)p; q->cd = ncd != 0; for (int u = 0; u < 4; u++) q->d[u].total = D[u].n; for (int u = 2; u < 4; u++) if (D[u].n) memcpy(q->mbr[u - 2], D[u].p, 512);
    M = malloc(sizeof *M); img = calloc(1, PC_IMG_MAX); buf = malloc(PC_BUF_MAX); son = malloc(PC_SON_MAX * 4u); ram = malloc(pcmo_ram(p) + 4096); ram = (uint8_t *)(((uintptr_t)ram + 4095) & ~(uintptr_t)4095);
    if (pcmo_enciende(M, &K, img, buf, son, ram, pcmo_ram(p), q, archivo)) { puts("no enciende"); return 1; }
    setvbuf(stdin, 0, _IONBF, 0); static char l[2000]; double t0 = ahora();
    while (fgets(l, sizeof l, stdin)) {
        l[strcspn(l, "\n")] = 0; char *a = strchr(l, ' '); if (a) *a++ = 0; else a = l + strlen(l);
        if (!strcmp(l, "com2")) { if (!sal0) { sal0 = M->m.c.sal; M->m.c.sal = sal2; } } else if (!strcmp(l, "ints")) { double t = atof(a); uint32_t ant = 0; for (long k = 0; k < t * 1e6; k++) { K.d_listo = 0; (void)pcm_corre(&M->m, 1); struct pcc *c = &M->m.c; uint32_t q = c->s[PC_CS].sel, e = pcc_eip(c), id = q << 16 | e; if (q == 0xF000 && e >= 0xE100 && e < 0xE1A0 && !(e & 15) && id != ant) { uint32_t sp = c->s[PC_SS].base + c->r[PC_SP].w; printf("%02X ax %04X bx %04X cx %04X dx %04X de %04X:%04X  cur %02X%02X tic %02X\n", (e - 0xE000) >> 4, c->r[PC_AX].w, c->r[PC_BX].w, c->r[PC_CX].w, c->r[PC_DX].w, M->m.ram[sp + 2] | M->m.ram[sp + 3] << 8, M->m.ram[sp] | M->m.ram[sp + 1] << 8, M->m.ram[0x451], M->m.ram[0x450], M->m.ram[0x46C]); } ant = id; } } else if (!strcmp(l, "muere")) { double t0 = 0, t = 0; sscanf(a, "%lf %lf", &t0, &t); double h = 0; uint8_t po = 0; while (h < t0) { corre(.001); h += .001; if (h > 1 && po >= 0x40 && M->m.post < 0x40) { printf("muere a los %.3f\n", h); break; } po = M->m.post; }
            if (t > 0) { static uint32_t R[4096][10]; uint32_t n = 0; M->m.ipms = 1000; for (long k = 0; k < t * 1e6; k++) { K.d_listo = 0; if (pcm_corre(&M->m, 1) == 1) corre(.00002); struct pcc *c = &M->m.c; if (po >= 0x40 && M->m.post < 0x40) { for (uint32_t i = n > 90 ? n - 90 : 0; i < n; i++) { uint32_t *r = R[i & 4095]; printf("%04X:%08X ax %08X bx %08X cx %08X dx %08X sp %04X:%08X cr0 %08X fl %X\n", r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7], r[8], r[9]); } break; } po = M->m.post; uint32_t *r = R[n++ & 4095]; r[0] = c->s[PC_CS].sel; r[1] = pcc_eip(c); r[2] = c->r[PC_AX].d; r[3] = c->r[PC_BX].d; r[4] = c->r[PC_CX].d; r[5] = c->r[PC_DX].d; r[6] = c->s[PC_SS].sel; r[7] = c->r[PC_SP].d; r[8] = c->cr0; r[9] = pcc_flags(c); } } } else if (!strcmp(l, "traza")) { static uint32_t R[262144][2]; uint32_t n = 1, cs, ip, u = 0; sscanf(a, "%x:%x", &cs, &ip); for (long k = 0; k < 40000000; k++) { K.d_listo = 0; if (pcm_corre(&M->m, 1) == 1) { corre(.001); } uint32_t q = M->m.c.s[PC_CS].sel, e = pcc_eip(&M->m.c); if (e - u > 8 || q != R[(n - 1) & 262143][0] >> 16) { R[n & 262143][0] = q << 16 | (e & 0xFFFF); R[n++ & 262143][1] = M->m.c.r[PC_AX].w; } u = e; if (q == cs && e == ip) { printf("llega tras %ld\n", k); break; } } for (uint32_t i = 0; i < n; i++) printf("%04X:%04X/%04X%s", R[i & 262143][0] >> 16, R[i & 262143][0] & 0xFFFF, R[i & 262143][1], (i - n) % 10 ? " " : "\n"); puts(""); } else if (!strcmp(l, "mem")) { uint32_t A = 0, N = 64; sscanf(a, "%x %u", &A, &N); printf("%05X:", A); for (uint32_t i = 0; i < N; i++) printf(" %02X", M->m.ram[A + i]); puts(""); } else if (!strcmp(l, "espera")) corre(atof(a)); else if (!strcmp(l, "escribe")) escribe(a); else if (!strcmp(l, "foto")) foto(a); else if (!strcmp(l, "texto")) printf("%s", texto(0)); else if (!strcmp(l, "vuelta")) puts(texto(3)); else if (!strcmp(l, "hilos")) puts(texto(4)); else if (!strcmp(l, "caja")) puts(texto(2)); else if (!strcmp(l, "informe")) printf("%s", texto(1));
        else if (!strcmp(l, "tecla")) { while (*a) { int k = (int)strtol(a, &a, 16); if (!k) break; toca(k, 0); while (*a == ' ') a++; } } else if (!strcmp(l, "baja")) tec((int)strtol(a, 0, 16), 1); else if (!strcmp(l, "sube")) tec((int)strtol(a, 0, 16), 0);
        else if (!strcmp(l, "raton")) { int x, y, b = 0; sscanf(a, "%d %d %d", &x, &y, &b); int x0 = (int)RX, y0 = (int)RY; RB = 0; for (int i = 1; i <= 25; i++) { RX = (uint32_t)(x0 + (x - x0) * i / 25); RY = (uint32_t)(y0 + (y - y0) * i / 25); corre(.016); } corre(.3); if (b) { RB = (uint32_t)b; corre(.08); RB = 0; corre(.1); } }
        else if (!strcmp(l, "doble")) { for (int i = 0; i < 2; i++) { RB = 1; corre(.08); RB = 0; corre(.1); } }
        else if (!strcmp(l, "hasta")) { char *b = strrchr(a, '|'); double m = b ? atof(b + 1) : 60, t = 0; if (b) *b = 0; while (t < m && !strstr(texto(0), a)) { corre(.5); t += .5; } if (t >= m) { printf("[no ha salido «%s» en %.0f s]\n%s", a, m, texto(0)); } else printf("[«%s» a los %.0f s]\n", a, reloj); }
        else if (!strcmp(l, "letras")) printf("[letras %x, puesta %d, unidad %d]\n", K.letras, M->red.puesta, M->red.unidad); else if (!strcmp(l, "disco")) { int u = a[0] - 'a'; pon(u, a + 2, 0); K.a[0] = (uint32_t)u; K.a[1] = D[u].n; K.a[2] = 0; pcmo_orden(M, PC_C_DISCO); } else if (!strcmp(l, "rama")) { fflush(stdout); pid_t h = fork(); if (h) { waitpid(h, 0, 0); printf("[de vuelta a los %.0f s]\n", reloj); } } else if (!strcmp(l, "mide")) { static double h0, g0; static uint64_t i0; double h = ahora(); uint64_t i = M->m.c.hechas; printf("[%s: %.1f s del PC en %.2f s: %.0f %% de un nucleo, %.0f millones de instrucciones/s del PC, %.0f/s reales]\n", a, reloj - g0, h - h0, 100 * (h - h0) / (reloj - g0 + 1e-9), (i - i0) / 1e6 / (reloj - g0 + 1e-9), (i - i0) / 1e6 / (h - h0 + 1e-9)); h0 = h; g0 = reloj; i0 = i; } else if (!strcmp(l, "perfil")) perfil(atoi(a)); else if (!strcmp(l, "vuelve")) { fflush(stdout); _exit(0); } else if (!strcmp(l, "eco")) printf("%s\n", a); else if (!strcmp(l, "reinicia")) pcmo_orden(M, PC_C_REINICIA);
        else if (*l && *l != '#') printf("? %s\n", l);
    }
    printf("[%.0f s del PC en %.0f s; %llu sectores, %llu del CD]\n", reloj, ahora() - t0, (unsigned long long)leidos, (unsigned long long)cdl); return 0;
}
