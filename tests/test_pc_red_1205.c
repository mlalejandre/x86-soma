/* SOMA_1205_PC_COMPARTIDA: la unidad S: de SOMA PC. 1) las peticiones (pc_comparte.c) sobre exFAT de verdad en memoria: nombres largos con un
 * alias de 8.3 que no cambia, leer y escribir por trozos sueltos contra un modelo, y nada de salir de la carpeta; 2) peticiones al azar con basura;
 * 3) con PC_DOS=disquete.img (un FreeDOS o un MS-DOS ), DOS de verdad usando la carpeta, sin S.COM (SOMA_1261_UNIDADES). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "unidades.h"
#include "pc_comparte.h"
#include "pc_motor.h"
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
#define SEC (96u * 2048u)
static uint8_t SON[6144 * 4];   /* SOMA_1207_PC_SONIDO */
static uint8_t *D; static int fallos; static struct pcr_op O; static uint8_t B[PCR_MAX];
static int d_rd(void *c, uint64_t l, uint32_t n, void *b) { (void)c; if (l + n > SEC) return -1; memcpy(b, D + l * 512, (size_t)n * 512); return 0; }
static uint32_t g_wr; static int d_wr(void *c, uint64_t l, uint32_t n, const void *b) { (void)c; g_wr += n; if (l + n > SEC) return -1; memcpy(D + l * 512, b, (size_t)n * 512); return 0; }
static void *al(uint32_t n) { return malloc(n); }
static uint32_t ahora(void) { return 0x5D9A6000u; }
static uint32_t rnd(void) { static uint32_t x = 4242; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }
#define OK(x) do { if (!(x)) { printf("test_pc_red_1205: FALLO linea %d: %s\n", __LINE__, #x); if (++fallos > 15) exit(1); } } while (0)
static int op(uint32_t q, const char *r, uint32_t off, uint32_t n) { memset(&O, 0, sizeof O); O.op = q; O.off = off; O.n = n; snprintf(O.ruta, sizeof O.ruta, "%s", r); pcs_atiende(&O, B); return O.res; }
#define C PCS_CARPETA
static void nombre(const char *n, char *o) { uint8_t e[11]; pcs_alias(n, e); int k = 0; for (int i = 0; i < 11; i++) { if (i == 8 && e[8] != ' ') o[k++] = '.'; if (e[i] != ' ') o[k++] = (char)e[i]; } o[k] = 0; }
/* ---- con DOS */
static struct pc_motor *M; static struct pc_ctl K; static uint8_t *img, *buf, *ram, *fd; static uint32_t fn;
static int archivo(void *x, struct pcr_op *o, uint8_t *d) { (void)x; pcs_atiende(o, d); return 0; }
static void corre(double s) { for (double t = 0; t < s; t += .016) { K.a[0] = 16000; for (;;) { pcmo_orden(M, PC_C_CORRE); if (!K.r[0]) break; if (K.d_escribe) memcpy(fd + K.d_lba * 512, buf, K.d_n * 512); else memcpy(buf, fd + K.d_lba * 512, K.d_n * 512); K.d_res = (K.d_lba + K.d_n) * 512 <= fn ? 0 : -1; K.d_listo = 1; K.a[0] = (uint32_t)K.r[1] + 1; } } }
static void teclea(const char *s)
{
    static const char Bj[] = "\0\0331234567890-=\b\tqwertyuiop[]\r\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ", A[] = "\0\033!@#$%^&*()_+\b\tQWERTYUIOP{}\r\0ASDFGHJKL:\"~\0|ZXCVBNM<>?\0*\0 ";
    for (; *s; s++) { int ch = *s == '\n' ? '\r' : *s; for (int i = 1; i < 58; i++) if (Bj[i] == ch || A[i] == ch) { memset((void *)K.teclas, 0, 32); K.teclas[i >> 3] |= (uint8_t)(1 << (i & 7)); if (Bj[i] != ch) K.teclas[0x2A >> 3] |= 1 << (0x2A & 7); corre(.04); memset((void *)K.teclas, 0, 32); corre(.04); break; } if (ch == '\r') corre(.7); }
}
static const char *texto(void) { pcmo_orden(M, PC_C_TEXTO); buf[K.r[0]] = 0; return (char *)buf; }

int main(void)
{
    struct exfat_dirent d[8]; int tot; char n1[20], n2[20], r[80]; uint8_t e[11], e2[11];
    D = calloc(SEC, 512); struct exfat_io io = { d_rd, d_wr, 0, al, free, ahora };
    OK(exfat_format(&io, 0, SEC, "USUARIO", 1) == 0 && unid_montar(UNID_USUARIO, &io, SEC) == 0 && unid_mkdir("/usuario/SOMA PC", 0) == 0 && unid_mkdir(C, 0) == 0);
    unid_escribir("/usuario/secreto.txt", "x", 1, 0);
    unid_escribir(C "/carta de Ana.txt", "hola", 4, 0); unid_escribir(C "/carta de Pedro.txt", "adios", 5, 0); unid_escribir(C "/leeme.txt", "123", 3, 0); unid_mkdir(C "/Juegos de los 90", 0); unid_escribir(C "/Juegos de los 90/a.exe", "MZ", 2, 0);
    nombre("carta de Ana.txt", n1); nombre("carta de Pedro.txt", n2); OK(strcmp(n1, n2) && !memcmp(n1, "CART~", 5) && strlen(n1) == 12);
    OK(op(PCR_LISTA, "", 0, 0) == 4 && !O.mas); { struct pcr_ent *x = (void *)B; OK(!memcmp(x[2].nombre, "LEEME   TXT", 11) && x[2].tam == 3 && x[2].attr == 0x20 && x[3].attr == 0x10); }
    snprintf(r, sizeof r, "\\%s", n1); OK(op(PCR_LEE, r, 1, 100) == 3 && !memcmp(B, "ola", 3)); OK(op(PCR_LEE, "\\leeme.TXT", 0, 9) == 3);
    nombre("Juegos de los 90", n2); snprintf(r, sizeof r, "\\%s\\A.EXE", n2); OK(op(PCR_ATTR, r, 0, 0) == 0 && O.e.tam == 2);
    unid_borrar(C "/carta de Pedro.txt", 0); pcs_alias("carta de Ana.txt", e); op(PCR_LISTA, "", 0, 0); memcpy(e2, B, 11); OK(!memcmp(e, e2, 11));      /* el alias no depende de los demas */
    /* fuera de la carpeta, nada */
    OK(op(PCR_ATTR, "\\..\\..\\SECRETO.TXT", 0, 0) < 0 && op(PCR_LEE, "\\..\\SECRETO.TXT", 0, 9) < 0 && op(PCR_CREA, "\\..\\X", 0, 0) < 0 && op(PCR_CREA, "\\A/..\\X", 0, 0) < 0 && op(PCR_BORRA, "", 0, 0) < 0 && op(PCR_RMDIR, "", 0, 0) < 0);
    OK(op(PCR_ATTR, "\\NO", 0, 0) == -2 && op(PCR_ATTR, "\\NO\\X", 0, 0) == -3 && op(PCR_CREA, "\\A*B", 0, 0) < 0 && op(PCR_CREA, "\\NOMBRELARGO.TXT", 0, 0) < 0);
    OK(op(PCR_MKDIR, "\\NUEVA", 0, 0) == 0 && op(PCR_MKDIR, "\\NUEVA", 0, 0) < 0 && op(PCR_CREA, "\\NUEVA\\F.DAT", 0, 0) == 0 && op(PCR_RMDIR, "\\NUEVA", 0, 0) == -5);
    memset(&O, 0, sizeof O); O.op = PCR_RENOMBRA; strcpy(O.ruta, "\\NUEVA\\F.DAT"); strcpy(O.a, "\\G.DAT"); pcs_atiende(&O, B); OK(O.res == 0 && op(PCR_RMDIR, "\\NUEVA", 0, 0) == 0); OK(unid_listar(C, d, 8, &tot) >= 0 && tot == 4);
    OK(op(PCR_SITIO, "", 0, 0) == 0 && O.mas > 80000 && O.total >= O.mas);
    /* SOMA_1233_MAQ_DISCOS: los nombres normales se preguntan de uno en uno, sin leer la carpeta: lo mismo que antes, y sin que dependa de cuantos archivos haya */
    { OK(op(PCR_MKDIR, "\\MUCHOS", 0, 0) == 0); for (int i = 0; i < 700; i++) { snprintf(r, sizeof r, C "/MUCHOS/Un archivo con nombre largo %d.txt", i); unid_escribir(r, "x", 1, 0); }
      unid_escribir(C "/MUCHOS/Datos.Bin", "0123456789", 10, 0); unid_escribir(C "/MUCHOS/sin", "ab", 2, 0); unid_mkdir(C "/MUCHOS/Dir", 0); unid_escribir(C "/MUCHOS/Dir/Fin de todo.txt", "fin", 3, 0);
      OK(op(PCR_LEE, "\\muchos\\DATOS.BIN", 3, 100) == 7 && B[0] == '3' && op(PCR_LEE, "\\MUCHOS\\SIN", 0, 9) == 2 && op(PCR_LEE, "\\MUCHOS\\NO.BIN", 0, 9) == -2 && op(PCR_LEE, "\\MUCHOS\\NO\\A", 0, 9) == -3);
      OK(op(PCR_LEE, "\\MUCHOS\\DIR", 0, 9) == -5 && op(PCR_LEE, "\\MUCHOS\\DATOS.BIN\\A", 0, 9) == -3 && op(PCR_LISTA, "\\MUCHOS\\DATOS.BIN", 0, 0) == -3 && op(PCR_LISTA, "\\MUCHOS\\DIR", 0, 0) == 1);
      nombre("Fin de todo.txt", n1); snprintf(r, sizeof r, "\\MUCHOS\\DIR\\%s", n1); OK(op(PCR_LEE, r, 0, 9) == 3 && !memcmp(B, "fin", 3)); nombre("Un archivo con nombre largo 7.txt", n1); snprintf(r, sizeof r, "\\MUCHOS\\%s", n1); OK(op(PCR_LEE, r, 0, 9) == 1);
      OK(op(PCR_ESCRIBE, "\\MUCHOS\\DATOS.BIN", 9, 3) == 3 && op(PCR_ATTR, "\\MUCHOS\\DATOS.BIN", 0, 0) == 0 && O.e.tam == 12); uint64_t t = 0; int dir; OK(unid_tam(C "/MUCHOS/Datos.Bin", &t, &dir) == 0 && t == 12);
      clock_t c0 = clock(); for (int i = 0; i < 2000; i++) op(PCR_LEE, "\\MUCHOS\\DATOS.BIN", 0, 9); double s1 = (double)(clock() - c0); c0 = clock(); for (int i = 0; i < 200; i++) op(PCR_ATTR, "\\MUCHOS\\DATOS.BIN", 0, 0); double s2 = (double)(clock() - c0) * 10; OK(s1 * 3 < s2);
      OK(unid_borrar_rec(C "/MUCHOS", 0) == 0); }
    /* escribir a trozos, contra un modelo */
    { static uint8_t m[200000]; uint32_t t = 0; for (int k = 0; k < 600; k++) {
        uint32_t off = rnd() % (t + 700), n = 1 + rnd() % (rnd() % 5 ? 900 : 20000); if (off + n > sizeof m) continue;
        if (rnd() % 40 == 0) { uint32_t c = rnd() % (t + 1); OK(op(PCR_ESCRIBE, "\\G.DAT", c, 0) == 0); memset(m + c, 0, t - c); t = c; continue; }
        for (uint32_t i = 0; i < n; i++) m[off + i] = B[i] = (uint8_t)rnd();
        OK(op(PCR_ESCRIBE, "\\G.DAT", off, n) == (int)n); if (off + n > t) t = off + n;
        uint32_t a = rnd() % (t + 1); int q = op(PCR_LEE, "\\G.DAT", a, 5000); OK(q == (int)(t - a > 5000 ? 5000 : t - a) && !memcmp(B, m + a, (size_t)q)); }
      OK(op(PCR_ATTR, "\\G.DAT", 0, 0) == 0 && O.e.tam == t); }
    /* SOMA_1230_FICHAS_LIGERAS: colocarse muy lejos no llena la unidad; un hueco razonable, a ceros; y cambiar el final de un archivo grande no lo escribe entero */
    { OK(op(PCR_CREA, "\\H.DAT", 0, 0) == 0); B[0] = 7; g_wr = 0; OK(op(PCR_ESCRIBE, "\\H.DAT", 2000000000u, 1) == -39 && g_wr < 8); OK(op(PCR_ESCRIBE, "\\H.DAT", 70000000u, 0) == -39); OK(op(PCR_ATTR, "\\H.DAT", 0, 0) == 0 && O.e.tam == 0);
      B[0] = 7; OK(op(PCR_ESCRIBE, "\\H.DAT", 5000001, 1) == 1); OK(op(PCR_ATTR, "\\H.DAT", 0, 0) == 0 && O.e.tam == 5000002); OK(op(PCR_LEE, "\\H.DAT", 4999990, 100) == 12 && B[11] == 7 && B[10] == 0 && B[0] == 0);
      B[0] = 9; g_wr = 0; OK(op(PCR_ESCRIBE, "\\H.DAT", 5000000, 1) == 1); OK(g_wr < 40); OK(op(PCR_LEE, "\\H.DAT", 5000000, 9) == 2 && B[0] == 9 && B[1] == 7); OK(op(PCR_BORRA, "\\H.DAT", 0, 0) == 0); }
    /* basura */
    for (int k = 0; k < 20000; k++) { uint8_t *p = (uint8_t *)&O; for (uint32_t i = 0; i < sizeof O; i++) p[i] = (uint8_t)rnd(); if (rnd() & 1) { O.op = 1 + rnd() % 11; O.ruta[0] = '\\'; for (int i = 1; i < 12; i++) O.ruta[i] = "AB.\\\0:/?~C"[rnd() % 10]; O.off = rnd() % 100000; } pcs_atiende(&O, B); }
    { uint64_t t = 0; int dir; OK(unid_tam("/usuario/secreto.txt", &t, &dir) == 0 && t == 1); }

    if (getenv("PC_DOS")) {
        FILE *f = fopen(getenv("PC_DOS"), "rb"); if (!f) return 2;
        fd = calloc(1, 1474560); fn = (uint32_t)fread(fd, 1, 1474560, f); fclose(f);
        OK(unid_borrar_rec(C, 0) == 0 && unid_mkdir(C, 0) == 0); unid_escribir(C "/carta de Ana.txt", "hola de SOMA\r\n", 14, 0); nombre("carta de Ana.txt", n1);
        M = malloc(sizeof *M); img = malloc(PC_IMG_MAX); buf = malloc(PC_BUF_MAX); ram = malloc(640 * 1024); static struct pc_req q; q.ipms = 8000; q.compartida = 1; q.d[0].total = fn / 512; q.hora = 1798288496;
        OK(pcmo_enciende(M, &K, img, buf, SON, ram, 640 * 1024, &q, archivo) == 0); corre(8); printf("%s", texto()); OK(M->red.puesta && M->red.unidad >= 3 && M->cd.letra == 3 && (K.letras >> 8) == (uint32_t)M->red.unidad + 1);      /* SOMA_1261_UNIDADES: se ha puesto sola, sin S.COM */
        char u = (char)('a' + M->red.unidad), w[400];
        snprintf(r, sizeof r, "cls\ndir %c:\ntype %c:\\%s\n", u, u, n1); teclea(r); printf("%s", texto()); OK(strstr((char *)buf, "hola de SOMA"));
        unid_escribir(C "/en vivo.txt", "x", 1, 0); snprintf(w, sizeof w, "cls\ndir %c:\n", u); teclea(w); OK(strstr(texto(), "2 file(s)"));      /* copiado desde SOMA con DOS en marcha */
        snprintf(w, sizeof w, "cls\n%c:\n", u); teclea(w); teclea("cls\nmkdir dos\ncd dos\ncopy a:\\command.com x.com\ncopy x.com y.com\nren y.com z.com\necho uno > n.txt\necho dos >> n.txt\ntype n.txt\ndir\n"); corre(3); printf("%s", texto());
        { uint64_t t = 0; int dir; uint32_t n = 0; uint8_t *a = malloc(200000), *b = malloc(200000); OK(unid_tam(C "/DOS/X.COM", &t, &dir) == 0 && t > 50000); n = (uint32_t)t; OK(unid_leer(C "/DOS/X.COM", 0, a, n) == (int)n && unid_leer(C "/DOS/Z.COM", 0, b, n) == (int)n && !memcmp(a, b, n)); FILE *g = fopen("build/tests/x.com", "wb"); if (g) { fwrite(a, 1, n, g); fclose(g); } int k = unid_leer(C "/DOS/N.TXT", 0, a, 100); a[k > 0 ? k : 0] = 0; printf("[%s]\n", a); free(a); free(b); }
        teclea("cls\nx\nver\nexit\ndel *.*\ny\ncd ..\nrmdir dos\ndir\n"); corre(3); printf("%s", texto());
        { uint64_t t = 0; int dir; OK(unid_tam(C "/DOS", &t, &dir) != 0); }
        free(M); free(img); free(buf); free(ram); free(fd);
    }
    unid_desmontar(UNID_USUARIO); free(D);
    if (fallos) return 1;
    printf("test_pc_red_1205: OK\n");
    return 0;
}
