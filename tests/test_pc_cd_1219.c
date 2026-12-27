/* SOMA_1219_PC_CD: el lector de CD-ROM de SOMA PC. 1) la imagen (pc_cdimg.c): .iso, .cue y .bin; 2) los archivos del disco (ISO 9660) y todo lo que
 * contesta MSCDEX, el controlador y la musica, muestra a muestra; 3) con PC_DOS=disquete.img (un FreeDOS con S.COM), DOS de verdad leyendo D:.
 *     test_pc_cd_1219 carpeta    (la que ha hecho tests/pc_cd_1219.py) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc_motor.h"
#include "pc_cdimg.h"
#include "pc_son.h"
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
int vfs_size(const char *r) { FILE *f = fopen(r, "rb"); if (!f) return -1; fseek(f, 0, SEEK_END); int n = (int)ftell(f); fclose(f); return n; }
int vfs_read_at(const char *r, uint64_t o, void *b, uint32_t n) { FILE *f = fopen(r, "rb"); if (!f) return -1; fseek(f, (long)o, SEEK_SET); int k = (int)fread(b, 1, n, f); fclose(f); return k; }
void *vfs_read_alloc(const char *r, uint32_t *n) { int t = vfs_size(r); if (t < 0) return 0; uint8_t *b = malloc((size_t)t + 1); *n = (uint32_t)vfs_read_at(r, 0, b, (uint32_t)t); return b; }
static uint8_t SON[6144 * 4]; static int fallos;
#define OK(x) do { if (!(x)) { printf("test_pc_cd_1219: FALLO linea %d: %s\n", __LINE__, #x); if (++fallos > 15) exit(1); } } while (0)
static struct pc_motor *M; static struct pc_ctl K; static uint8_t *img, *buf, *ram, *fd; static uint32_t fn; static int pedidos;
static int archivo(void *x, struct pcr_op *o, uint8_t *d) { (void)x; pedidos++; if (o->op >= PCR_CD_TOC) pci_atiende(o, d); else o->res = -21; return 0; }
static void corre(double s) { for (double t = 0; t < s; t += .016) { K.a[0] = 16000; for (;;) { pcmo_orden(M, PC_C_CORRE); if (!K.r[0]) break; if (K.d_escribe) memcpy(fd + K.d_lba * 512, buf, K.d_n * 512); else memcpy(buf, fd + K.d_lba * 512, K.d_n * 512); K.d_res = (K.d_lba + K.d_n) * 512 <= fn ? 0 : -1; K.d_listo = 1; K.a[0] = (uint32_t)K.r[1] + 1; } } }
static void teclea(const char *s)
{
    static const char Bj[] = "\0\0331234567890-=\b\tqwertyuiop[]\r\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ", A[] = "\0\033!@#$%^&*()_+\b\tQWERTYUIOP{}\r\0ASDFGHJKL:\"~\0|ZXCVBNM<>?\0*\0 ";
    for (; *s; s++) { int ch = *s == '\n' ? '\r' : *s; for (int i = 1; i < 58; i++) if (Bj[i] == ch || A[i] == ch) { memset((void *)K.teclas, 0, 32); K.teclas[i >> 3] |= (uint8_t)(1 << (i & 7)); if (Bj[i] != ch) K.teclas[0x2A >> 3] |= 1 << (0x2A & 7); corre(.04); memset((void *)K.teclas, 0, 32); corre(.04); break; } if (ch == '\r') corre(.7); }
}
static const char *texto(void) { pcmo_orden(M, PC_C_TEXTO); buf[K.r[0]] = 0; return (char *)buf; }
static uint8_t b[PCR_MAX]; static struct pcr_op O;
static int op(uint32_t q, const char *r, uint32_t off, uint32_t n) { memset(&O, 0, sizeof O); O.op = q; O.off = off; O.n = n; snprintf(O.ruta, sizeof O.ruta, "%s", r); pcd_archivo(&M->cd, &O, b); return O.res; }
#define R(x) c->r[PC_##x].w
static uint8_t *m8(uint32_t a) { return ram + a; }
static uint32_t m32(uint32_t a) { uint32_t v; memcpy(&v, m8(a), 4); return v; }
static uint32_t m16(uint32_t a) { uint16_t v; memcpy(&v, m8(a), 2); return v; }
static int i2f(uint32_t al) { struct pcc *c = &M->m.c; R(AX) = (uint16_t)(0x1500 | al); return pcd_int2f(&M->cd, &M->m); }
/* una peticion al controlador: en 3000:0, con los datos en 3100:0. Devuelve su estado */
static uint32_t pet(uint32_t orden, const void *cuerpo, uint32_t n) { struct pcc *c = &M->m.c; memset(m8(0x30000), 0, 32); m8(0x30000)[0] = 26; m8(0x30000)[2] = (uint8_t)orden; if (n) memcpy(m8(0x3000D), cuerpo, n); R(BX) = 0; R(CX) = 3; OK(i2f(0x10) == 0); return m16(0x30003); }
static uint32_t ioctl(uint32_t q, uint32_t p1) { static const uint8_t A[] = { 0, 0, 0, 0, 0x31, 128, 0 }; m8(0x31000)[0] = (uint8_t)q; m8(0x31000)[1] = (uint8_t)p1; return pet(3, A, 7); }
static uint32_t toca(uint32_t lba, uint32_t n, int rojo) { uint8_t p[9]; if (rojo) { lba += 150; lba = lba / 4500 << 16 | lba / 75 % 60 << 8 | lba % 75; } p[0] = (uint8_t)rojo; memcpy(p + 1, &lba, 4); memcpy(p + 5, &n, 4); return pet(132, p, 9); }

int main(int n, char **v)
{
    char r[300]; const char *e; const char *dir = n > 1 ? v[1] : "build/tests/cd_1219"; struct pcc *c;
    /* 1: las imagenes */
    snprintf(r, sizeof r, "%s/no.iso", dir); OK(pci_abre(r, &e) && e && !pci_sectores()); snprintf(r, sizeof r, "%s/pista2.wav", dir); OK(pci_abre(r, &e) && !pci_sectores());
    snprintf(r, sizeof r, "%s/cd.iso", dir); OK(pci_abre(r, &e) == 0 && pci_audio() == 0); uint32_t datos = pci_sectores(); OK(datos == (uint32_t)vfs_size(r) / 2048);
    static uint8_t iso[1 << 20], d[PCR_MAX]; vfs_read_at(r, 0, iso, sizeof iso);
    static const char *const T[] = { "cd.iso", "cd.cue", "cd2.cue", "cd.bin" };
    for (int i = 0; i < 4; i++) {
        snprintf(r, sizeof r, "%s/%s", dir, T[i]); OK(pci_abre(r, &e) == 0); struct pcr_op o; memset(&o, 0, sizeof o);
        for (uint32_t s = 0; s < datos; s += 7) { o.op = PCR_CD_LEE; o.off = s; o.n = datos - s < 7 ? datos - s : 7; pci_atiende(&o, d); OK(o.res == (int)o.n * 2048 && !memcmp(d, iso + s * 2048, o.n * 2048)); }
        o.off = pci_sectores(); o.n = 1; pci_atiende(&o, d); OK(o.res < 0); o.off = 0xFFFFFFFF; o.n = 2; pci_atiende(&o, d); OK(o.res < 0); o.off = 0; o.n = 32; pci_atiende(&o, d); OK(o.res < 0);
        if (i == 1 || i == 2) { uint32_t p = i == 1 ? datos + 150 : datos; OK(pci_audio() == (i == 1 ? 2 : 1)); o.op = PCR_CD_CRUDO; o.off = p + 3; o.n = 2; pci_atiende(&o, d); OK(o.res == 4704 && (d[0] | d[1] << 8) == 3 * 588 && (d[4700] | d[4701] << 8) == 5 * 588 - 1); o.op = PCR_CD_LEE; o.off = p; o.n = 1; pci_atiende(&o, d); OK(o.res < 0); }
    }
    /* 2: la maquina, sin DOS */
    snprintf(r, sizeof r, "%s/cd.cue", dir); OK(pci_abre(r, &e) == 0);
    M = malloc(sizeof *M); img = malloc(PC_IMG_MAX); buf = malloc(PC_BUF_MAX); ram = malloc(640 * 1024); static struct pc_req q; q.ipms = 8000; q.cd = 1; q.hora = 1798288496; c = &M->m.c;
    OK(pcmo_enciende(M, &K, img, buf, SON, ram, 640 * 1024, &q, archivo) == 0); corre(.1); OK(M->cd.hay && M->cd.toc.n == 3);
    M->cd.letra = 3; M->cd.cab = 0x12340100; uint8_t t[12]; t[11] = 0; OK(pcd_etiqueta(&M->cd, t) == 0 && !memcmp(t, "SOMACD1219 ", 11));
    { struct pcr_ent *x = (void *)b; OK(op(PCR_LISTA, "", 0, 0) == 5 && !O.mas); int g = 0; for (int i = 0; i < 5; i++) { if (!memcmp(x[i].nombre, "LEEME   TXT", 11)) g |= x[i].tam == 18 && x[i].attr == 1 && x[i].fecha == (13 << 9 | 12 << 5 | 24) && x[i].hora == (18 << 11 | 30 << 5 | 5); if (!memcmp(x[i].nombre, "NOMBRE_MTEX", 11)) g |= 2; if (!memcmp(x[i].nombre, "VACIO      ", 11)) g |= 4; if (!memcmp(x[i].nombre, "DATOS      ", 11) && x[i].attr == 0x10) g |= 8; } OK(g == 15); }
    OK(op(PCR_LISTA, "\\MUCHOS", 0, 0) == 120 && !memcmp(((struct pcr_ent *)(void *)b)[119].nombre, "F119    DAT", 11)); OK(op(PCR_LISTA, "\\MUCHOS", 100, 0) == 20);
    OK(op(PCR_ATTR, "\\DATOS\\MAS\\FONDO.TXT", 0, 0) == 0 && O.e.tam == 13); OK(op(PCR_ATTR, "\\NO", 0, 0) == -2 && op(PCR_ATTR, "\\NO\\X", 0, 0) == -3 && op(PCR_ATTR, "\\LEEME.TXT\\X", 0, 0) == -3 && op(PCR_LISTA, "\\LEEME.TXT", 0, 0) == -3 && op(PCR_LEE, "\\DATOS", 0, 9) == -5);
    OK(op(PCR_LEE, "\\LEEME.TXT", 5, 100) == 13 && !memcmp(b, "desde el CD", 11) && op(PCR_LEE, "\\LEEME.TXT", 18, 100) == 0 && op(PCR_LEE, "\\VACIO", 0, 10) == 0);
    OK(op(PCR_ESCRIBE, "\\LEEME.TXT", 0, 1) == -19 && op(PCR_CREA, "\\X", 0, 0) == -19 && op(PCR_BORRA, "\\LEEME.TXT", 0, 0) == -19 && op(PCR_MKDIR, "\\X", 0, 0) == -19);
    for (uint32_t a = 0, k = 1; a < 200123; a += k, k = (k * 5 + 77) % 60000) { int g = op(PCR_LEE, "\\DATOS\\GRANDE.DAT", a, k), w = (int)(200123 - a < k ? 200123 - a : k); OK(g == w); for (int i = 0; i < g; i++) { uint32_t j = a + (uint32_t)i; if (b[i] != (uint8_t)(j * 7 + (j >> 8) * 13 + (j >> 16))) { OK(!"GRANDE.DAT"); break; } } }
    /* MSCDEX */
    R(BX) = 0; OK(i2f(0) == 0 && R(BX) == 1 && R(CX) == 3); OK(i2f(0x0C) == 0 && R(BX) == 0x217); R(CX) = 3; OK(i2f(0x0B) == 0 && R(BX) == 0xADAD && R(AX)); R(CX) = 2; OK(i2f(0x0B) == 0 && !R(AX)); OK(i2f(0x02) == 15);
    c->s[PC_ES].sel = 0x3000; c->s[PC_ES].base = 0x30000; R(BX) = 0x200; OK(i2f(0x0D) == 0 && *m8(0x30200) == 3); OK(i2f(1) == 0 && m32(0x30201) == 0x12340100); R(CX) = 3; OK(i2f(2) == 0 && !strcmp((char *)m8(0x30200), "LEEME.TXT")); R(DX) = 0; OK(i2f(5) == 0 && R(AX) == 1 && !memcmp(m8(0x30201), "CD001", 5));
    R(SI) = 0; R(DI) = 16; R(DX) = 2; OK(i2f(8) == 0 && !memcmp(m8(0x30200), iso + 16 * 2048, 4096)); R(SI) = 0x7FFF; OK(i2f(8) == 27);
    strcpy((char *)m8(0x30200), "\\datos\\grande.dat"); R(SI) = 0x3000; R(DI) = 0x400; OK(i2f(0x0F) == 0 && R(AX) == 1 && m32(0x3040A) == 200123 && !memcmp(iso + m32(0x30402) * 2048, "\0\7\16", 3)); strcpy((char *)m8(0x30200), "\\NADA"); OK(i2f(0x0F) == 2);
    /* el controlador */
    OK(ioctl(9, 0) == 0x100 && m8(0x31001)[0] == 0xFF && ioctl(9, 0) == 0x100 && m8(0x31001)[0] == 1); OK(ioctl(6, 0) == 0x100 && !(m32(0x31001) & 0x800)); OK(ioctl(8, 0) == 0x100 && m32(0x31001) == datos + 600); OK(ioctl(7, 0) == 0x100 && m16(0x31002) == 2048); OK((ioctl(77, 0) & 0x80FF) == 0x8003);
    #define ROJO(s) (((s) + 150) / 4500 << 16 | ((s) + 150) / 75 % 60 << 8 | ((s) + 150) % 75)
    OK(ioctl(10, 0) == 0x100 && m8(0x31001)[0] == 1 && m8(0x31002)[0] == 3 && m32(0x31003) == ROJO(datos + 600)); OK(ioctl(11, 2) == 0x100 && m32(0x31002) == ROJO(datos + 150) && !(m8(0x31006)[0] & 0x40)); OK(ioctl(11, 1) == 0x100 && m32(0x31002) == ROJO(0u) && (m8(0x31006)[0] & 0x40)); OK(ioctl(11, 9) & 0x8000);
    { uint8_t p[12] = { 0, 0, 0, 0, 0x31, 3, 0, 17, 0, 0, 0, 0 }; OK(pet(128, p, 12) == 0x100 && !memcmp(m8(0x31000), iso + 17 * 2048, 6144)); p[0] = 1; p[7] = 17 + 2 * 1 + 0; p[8] = 2; OK(pet(128, p, 12) == 0x100 && !memcmp(m8(0x31000), iso + 19 * 2048, 6144)); }
    /* la musica: muestra a muestra. 49716 por segundo hacia fuera, 44100 en el disco */
    OK((toca(5, 10, 0) & 0x80FF) == 0x8008); uint32_t p2 = datos + 150; OK(toca(p2, 100, 1) == 0x300); { int ant = -1, malos = 0, huecos = 0, cuenta = 0; for (int i = 0; i < 49716; i++) { int32_t a = 0, z = 0; pcd_mezcla(&M->cd, &a, &z); if (a != -z) malos++; if (a != ant && a != ((ant + 1) & 32767)) huecos++; cuenta += a != ant; ant = a; } OK(!malos && !huecos && cuenta > 44000 && cuenta < 44200); }
    OK(ioctl(1, 0) == 0x300 && m32(0x31002) == p2 + 75); OK(ioctl(12, 0) == 0x300 && m8(0x31002)[0] == 2 && m8(0x31005)[0] == 1 && m8(0x31006)[0] == 0 && m8(0x31009)[0] == ((p2 + 225) / 75 % 60));
    OK(pet(133, 0, 0) == 0x100); { int32_t a = 0, z = 0; pcd_mezcla(&M->cd, &a, &z); OK(!a && !z); } OK(ioctl(15, 0) == 0x100 && m16(0x31001) == 1 && m32(0x31003) == ROJO(p2) && m32(0x31007) == ROJO(p2 + 100)); OK(pet(136, 0, 0) == 0x300);
    { int32_t a = 0, z = 0; int i = 0; for (; i < 49716 && M->cd.suena; i++) pcd_mezcla(&M->cd, &a, &z); OK(i > 49716 / 3 - 700 && i < 49716 / 3 + 700); } OK(ioctl(1, 0) == 0x100 && pet(136, 0, 0) == 0x800C);
    { uint8_t p[7] = { 0, 0, 0, 0, 0x31, 9, 0 }, k[9] = { 3, 1, 255, 1, 0, 2, 0, 3, 0 }; memcpy(m8(0x31000), k, 9); OK(pet(12, p, 7) == 0x100); OK(toca(p2, 5, 0) == 0x300); int32_t a = 0, z = 0; for (int i = 0; i < 100; i++) { a = z = 0; pcd_mezcla(&M->cd, &a, &z); } OK(a < -80 && !z); OK(ioctl(4, 0) == 0x300 && m8(0x31001)[0] == 1); }
    /* sacarlo y poner otro con la maquina en marcha */
    pci_cierra(); K.a[0] = PC_U_CD; K.a[1] = 0; pcmo_orden(M, PC_C_DISCO); OK(!M->cd.hay && !M->cd.suena && op(PCR_ATTR, "\\LEEME.TXT", 0, 0) == -21 && ioctl(8, 0) == 0x8002 && ioctl(6, 0) == 0x100 && (m32(0x31001) & 0x800));
    snprintf(r, sizeof r, "%s/cd.iso", dir); OK(pci_abre(r, &e) == 0); K.a[0] = PC_U_CD; K.a[1] = 1; pcmo_orden(M, PC_C_DISCO); OK(M->cd.hay && M->cd.toc.n == 1 && op(PCR_ATTR, "\\LEEME.TXT", 0, 0) == 0 && ioctl(9, 0) == 0x100 && m8(0x31001)[0] == 0xFF);
    /* un disco estropeado: bytes cambiados al azar en las carpetas; no se cuelga ni se sale (con los comprobadores del compilador) */
    { static uint32_t x = 12345; for (int k = 0; k < 3000; k++) { x = x * 1103515245 + 12345; pcd_disco(&M->cd, 1); op(PCR_LISTA, "\\DATOS", 0, 0); for (int i = 0; i < PCD_CACHE; i++) for (int j = 0; j < 4; j++) { x = x * 1103515245 + 12345; M->cd.c[i].d[(x >> 8) % (j ? 400 : 2048)] = (uint8_t)(x >> 24); } M->cd.u_ruta[0] = 1; op(PCR_LISTA, "", 0, 0); op(PCR_LISTA, "\\DATOS", 0, 0); op(PCR_LEE, "\\DATOS\\GRANDE.DAT", x % 100000, 50000); } }
    pcd_disco(&M->cd, 1);

    if (getenv("PC_DOS")) {
        FILE *f = fopen(getenv("PC_DOS"), "rb"); if (!f) return 2;
        fd = calloc(1, 1474560); fn = (uint32_t)fread(fd, 1, 1474560, f); fclose(f); snprintf(r, sizeof r, "%s/cd.cue", dir); OK(pci_abre(r, &e) == 0); q.d[0].total = fn / 512;
        OK(pcmo_enciende(M, &K, img, buf, SON, ram, 640 * 1024, &q, archivo) == 0); corre(8); teclea("s\n"); printf("%s", texto()); OK(strstr((char *)buf, "D:"));
        teclea("cls\ndir d:\ntype d:\\leeme.txt\n"); printf("%s", texto()); OK(strstr((char *)buf, "hola desde el CD") && strstr((char *)buf, "SOMACD1219"));
        teclea("cls\ncopy d:\\datos\\mas\\fondo.txt a:\\f.txt\ntype a:\\f.txt\ncopy a:\\f.txt d:\\x.txt\nd:\ncd datos\\mas\ndir\n"); corre(2); printf("%s", texto()); OK(strstr((char *)buf, "en el fondo"));
        if (getenv("PC_CDP")) { teclea("cls\na:\ncdp\n"); corre(3); printf("%s", texto()); }
        free(fd);
    }
    pci_cierra(); free(M); free(img); free(buf); free(ram);
    if (fallos) return 1;
    printf("test_pc_cd_1219: OK (%d peticiones)\n", pedidos);
    return 0;
}
