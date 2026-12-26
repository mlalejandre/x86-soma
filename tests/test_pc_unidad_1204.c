/* SOMA_1204_PC_DISCO: el disco C: de SOMA PC como carpeta de SOMA, por la capa de unidades de verdad (unidades.c y exfat.c sobre un
 * disco en memoria): crearlo, verlo en /usb/SOMA_PC, y listar, leer, escribir, anadir, cambiar de nombre y borrar como hace Archivos;
 * con la maquina encendida, solo leer, y lo que escribe DOS se ve al momento; al quitar la imagen, desaparece. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "unidades.h"
#include "hora.h"
#include "pc_unidad.h"
#include "pc_fat.h"
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
void hora_local(struct rtc_time *t) { memset(t, 0, sizeof *t); t->year = 2026; t->month = 12; t->day = 26; t->hour = 12; t->min = 34; t->sec = 56; }
int64_t hora_utc_seg(void) { return 1798288496; }
#define SEC (96u * 2048u)
static uint8_t *D; static int fallos, cerr, avances;
static int d_rd(void *c, uint64_t l, uint32_t n, void *b) { (void)c; if (l + n > SEC) return -1; memcpy(b, D + l * 512, (size_t)n * 512); return 0; }
static int d_wr(void *c, uint64_t l, uint32_t n, const void *b) { (void)c; if (l + n > SEC) return -1; memcpy(D + l * 512, b, (size_t)n * 512); return 0; }
static void *al(uint32_t n) { return malloc(n); }
static uint32_t ahora(void) { return 0x5D9A0000u; }
static void lk(void) { if (cerr++) { printf("FALLO: el cerrojo ya estaba cogido\n"); abort(); } }
static void ulk(void) { cerr--; }
static int av(int pc) { avances++; return pc > 100; }
static int para(int pc) { return pc > 30; }
#define OK(x) do { if (!(x)) { printf("test_pc_unidad_1204: FALLO linea %d: %s\n", __LINE__, #x); fallos++; } } while (0)
/* DOS escribiendo en su disco por debajo */
static int p_l(void *c, uint32_t l, uint32_t n, void *b) { return unid_leer(c, (uint64_t)l * 512, b, n * 512) == (int)(n * 512) ? 0 : -1; }
static int p_e(void *c, uint32_t l, uint32_t n, const void *b) { return unid_pwrite(c, (uint64_t)l * 512, b, n * 512, 0) >= 0 ? 0 : -1; }

int main(void)
{
    static char IMG[] = "/usuario/SOMA PC/Disco C.img"; static uint8_t b[300000], c[300000]; static struct pcf_vol dos; struct exfat_dirent d[20]; uint64_t t = 0, li = 0, to = 0; int dir = 0, tot = 0;
    D = calloc(SEC, 512); struct exfat_io io = { d_rd, d_wr, 0, al, free, ahora };
    OK(exfat_format(&io, 0, SEC, "USUARIO", 1) == 0); unid_set_lock(lk, ulk); OK(unid_montar(UNID_USUARIO, &io, SEC) == 0); OK(unid_mkdir("/usuario/SOMA PC", 0) == 0);
    OK(unid_ruta("/usb/SOMA_PC", 0) < 0);
    OK(pcu_crea(IMG, 40, para) != 0 && unid_tam(IMG, &t, &dir) != 0);       /* a medias no queda nada */
    OK(pcu_crea(IMG, 40, av) == 0 && avances > 5); OK(unid_tam(IMG, &t, &dir) == 0 && t == 40u * PCF_CIL_SECT * 512u);
    pcu_quiere(IMG, 0); OK(pcu_montada()); OK(unid_ruta("/usb/SOMA_PC/X", 0) == UNID_OTRO); OK(unid_ruta("/usb/SOMA_PCX", 0) < 0);
    OK(unid_tam("/usb/SOMA_PC", &t, &dir) == 0 && dir); OK(unid_info(UNID_OTRO, &li, &to, 0, 0) == 0 && li == to && to > 19u << 20);
    for (uint32_t i = 0; i < sizeof b; i++) b[i] = (uint8_t)(i * 31 >> 3);
    OK(unid_mkdir("/usb/SOMA_PC/JUEGOS", 0) == 0); OK(unid_mkdir("/usb/SOMA_PC/juegos", 0) == EXFAT_E_EXIST);
    OK(unid_escribir("/usb/SOMA_PC/JUEGOS/Monkey Island.txt", b, 200000, 0) == 0); OK(unid_anadir("/usb/SOMA_PC/JUEGOS/Monkey Island.txt", b + 200000, 100000, 0) == 0);
    OK(unid_leer("/usb/SOMA_PC/JUEGOS/MONKEY~1.TXT", 0, c, sizeof c) == (int)sizeof c && !memcmp(b, c, sizeof b));
    { struct unid_fd f; OK(unid_abrir("/usb/SOMA_PC/JUEGOS/Monkey Island.txt", &f) == 0 && unid_fd_tam(&f) == 300000); OK(unid_pread(&f, 123456, c, 100000) == 100000 && !memcmp(b + 123456, c, 100000)); }
    OK(unid_pwrite("/usb/SOMA_PC/JUEGOS/Monkey Island.txt", 512, "SOMA", 4, 0) == 0 && unid_leer("/usb/SOMA_PC/JUEGOS/Monkey Island.txt", 510, c, 6) == 6 && !memcmp(c + 2, "SOMA", 4));
    OK(unid_anadir("/usb/SOMA_PC/nuevo.txt", "hola", 4, 0) == 0);
    OK(unid_listar("/usb/SOMA_PC", d, 20, &tot) == 2 && tot == 2 && d[0].is_dir && !strcmp(d[0].name, "JUEGOS") && !strcmp(d[1].name, "nuevo.txt") && d[1].size == 4 && d[1].mtime >> 16 == ((2026 - 1980) << 9 | 12 << 5 | 26));
    OK(unid_renombrar("/usb/SOMA_PC/nuevo.txt", "/usb/SOMA_PC/JUEGOS/otro.txt", 0) == 0); OK(unid_renombrar("/usb/SOMA_PC/JUEGOS/otro.txt", "/usuario/otro.txt", 0) == EXFAT_E_ARG);
    OK(unid_borrar("/usb/SOMA_PC/JUEGOS", 0) == EXFAT_E_NOTEMPTY); OK(unid_escribir("/usb/SOMA_PC/a?b", "x", 1, 0) == EXFAT_E_NAME); OK(unid_tam("/usb/SOMA_PC/no", &t, &dir) == EXFAT_E_NOENT);
    OK(unid_info(UNID_OTRO, &li, &to, 0, 0) == 0 && li < to - 300000);
    /* encendida: solo leer, y lo de DOS se ve */
    pcu_quiere(IMG, 1); OK(unid_ruta("/usb/SOMA_PC", 0) == UNID_OTRO); OK(unid_escribir("/usb/SOMA_PC/x.txt", "x", 1, 0) == EXFAT_E_RO); OK(unid_borrar_rec("/usb/SOMA_PC/JUEGOS", 0) == EXFAT_E_RO); OK(unid_mkdir("/usb/SOMA_PC/M", 0) == EXFAT_E_RO);
    { struct pcf_io p = { IMG, p_l, p_e, 40 * PCF_CIL_SECT }; OK(pcf_monta(&dos, &p) == 0); OK(pcf_escribe(&dos, "/DESDEDOS.TXT", b, 5000, 1, 1) == 0); }
    OK(unid_leer("/usb/SOMA_PC/DESDEDOS.TXT", 0, c, 9000) == 5000 && !memcmp(b, c, 5000));
    { struct pcf_io p = { IMG, p_l, p_e, 40 * PCF_CIL_SECT }; OK(pcf_monta(&dos, &p) == 0); OK(pcf_borra(&dos, "/DESDEDOS.TXT") == 0 && pcf_escribe(&dos, "/OTRO.TXT", b + 7, 9000, 1, 1) == 0); }
    OK(unid_tam("/usb/SOMA_PC/DESDEDOS.TXT", &t, &dir) == EXFAT_E_NOENT); OK(unid_leer("/usb/SOMA_PC/OTRO.TXT", 0, c, 9000) == 9000 && !memcmp(b + 7, c, 9000));
    /* apagada otra vez: se escribe, y con lo de DOS delante */
    pcu_quiere(IMG, 0); OK(unid_escribir("/usb/SOMA_PC/x.txt", b, 70000, 0) == 0); OK(unid_leer("/usb/SOMA_PC/OTRO.TXT", 0, c, 9000) == 9000 && !memcmp(b + 7, c, 9000));
    OK(unid_borrar_rec("/usb/SOMA_PC/JUEGOS", 0) == 0); OK(unid_borrar("/usb/SOMA_PC/OTRO.TXT", 0) == 0 && unid_borrar("/usb/SOMA_PC/X.TXT", 0) == 0); OK(unid_info(UNID_OTRO, &li, &to, 0, 0) == 0 && li == to);
    /* una imagen que no es un disco; quitarla; borrar la imagen */
    OK(unid_escribir("/usuario/mala.img", b, 51200, 0) == 0); pcu_quiere("/usuario/mala.img", 0); OK(!pcu_montada() && unid_ruta("/usb/SOMA_PC", 0) < 0);
    pcu_quiere(IMG, 0); OK(pcu_montada()); OK(unid_borrar(IMG, 0) == 0); pcu_mira(); OK(!pcu_montada() && unid_tam("/usb/SOMA_PC", &t, &dir) == EXFAT_E_NOENT);
    unid_desmontar(UNID_USUARIO); free(D);
    if (fallos) return 1;
    printf("test_pc_unidad_1204: OK\n");
    return 0;
}
