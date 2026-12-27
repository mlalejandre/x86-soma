/* SOMA_1224_MAC_VENTANA: la carpeta compartida de SOMA MAC (mac_comparte.c) sobre una carpeta de verdad, la del argumento. Con las hfsutils, si estan, un programa ajeno
 * hace de Mac: mete, cambia y borra archivos en el volumen, y se mira que queda en la carpeta. */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "mac_comparte.h"
#include "mac_hfs.h"
#include "unidades.h"
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
static char D[4096]; static int fallos, g_leidas;
#define OK(x) do { if (!(x)) { printf("test_mac_comparte_1224: FALLO linea %d: %s\n", __LINE__, #x); fallos++; } } while (0)
static const char *R(const char *r) { static char b[4][5000]; static int i; i = (i + 1) & 3; snprintf(b[i], sizeof b[i], "%s%s", D, r); return b[i]; }
int unid_mkdir(const char *r, int p) { (void)p; char b[5000]; snprintf(b, sizeof b, "%s", R(r)); for (char *q = b + strlen(D) + 1; *q; q++) if (*q == '/') { *q = 0; mkdir(b, 0777); *q = '/'; } return mkdir(b, 0777) ? -1 : 0; }
int unid_tam(const char *r, uint64_t *t, int *d) { struct stat s; if (stat(R(r), &s)) return -1; if (t) *t = (uint64_t)s.st_size; if (d) *d = S_ISDIR(s.st_mode); return 0; }
int unid_leer(const char *r, uint64_t o, void *b, uint32_t n) { FILE *f = fopen(R(r), "rb"); if (!f) return -1; fseek(f, (long)o, 0); int k = (int)fread(b, 1, n, f); fclose(f); g_leidas++; return k; }
static int pon(const char *r, const void *b, uint64_t n, const char *m) { FILE *f = fopen(R(r), m); if (!f) return -1; fwrite(b, 1, n, f); fclose(f); return 0; }
int unid_escribir(const char *r, const void *b, uint64_t n, int p) { (void)p; return pon(r, b, n, "wb"); }
int unid_anadir(const char *r, const void *b, uint32_t n, int p) { (void)p; return pon(r, b, n, "ab"); }
int unid_borrar(const char *r, int p) { (void)p; return unlink(R(r)); }
int unid_renombrar(const char *a, const char *b, int p) { (void)p; if (!access(R(b), F_OK)) return -1; return rename(R(a), R(b)); }
int unid_listar(const char *r, struct exfat_dirent *o, int max, int *tot) { DIR *d = opendir(R(r)); struct dirent *e; int n = 0; if (!d) return -1; while ((e = readdir(d)) && n < max) { if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue; memset(&o[n], 0, sizeof o[n]); strcpy(o[n].name, e->d_name); char q[6000]; struct stat s; snprintf(q, sizeof q, "%s/%s", R(r), e->d_name); stat(q, &s); o[n].size = (uint64_t)s.st_size; o[n].is_dir = S_ISDIR(s.st_mode); n++; } closedir(d); *tot = n; return n; }
static uint8_t *todo(const char *r, long *n) { FILE *f = fopen(R(r), "rb"); if (!f) { *n = -1; return calloc(1, 1); } fseek(f, 0, 2); *n = ftell(f); rewind(f); uint8_t *b = calloc(1, (size_t)*n + 1); OK((long)fread(b, 1, (size_t)*n, f) == *n); fclose(f); return b; }
static int dice(const char *r, const char *s) { long n; uint8_t *b = todo(r, &n); int k = n == (long)strlen(s) && !memcmp(b, s, (size_t)n); free(b); return k; }
static int cuantos(const char *r) { struct exfat_dirent *e = malloc(200 * sizeof *e); int t = 0, n = unid_listar(r, e, 200, &t); free(e); return n; }
#define C "/usuario/SOMA MAC/Compartida"
/* el volumen, a un archivo; y de vuelta, solo lo que ha cambiado, como lo escribiria el Mac */
static uint8_t *g_a; static uint32_t g_s;
static void saca(void) { g_s = mco_sectores(); g_a = malloc((size_t)g_s * 512); for (uint32_t s = 0; s < g_s; s += 64) OK(!mco_lee(s, g_s - s < 64 ? g_s - s : 64, g_a + (size_t)s * 512)); pon("/vol.hfs", g_a, (uint64_t)g_s * 512, "wb"); }
static int vuelve(void) { long n; uint8_t *b = todo("/vol.hfs", &n); int k = 0; OK(n == (long)g_s * 512); for (uint32_t s = 0; s < g_s && n > 0; s++) if (memcmp(b + (size_t)s * 512, g_a + (size_t)s * 512, 512)) { OK(!mco_escribe(s, 1, b + (size_t)s * 512)); k++; } free(b); free(g_a); return k; }
static int hf(const char *o) { char c[9000]; snprintf(c, sizeof c, "cd '%s' && HOME='%s' %s >/dev/null 2>salida.txt", D, D, o); return system(c); }
int main(int argc, char **av)
{
    if (argc < 2) return 2;
    if (!realpath(av[1], D)) return 2;
    static char o[9000]; snprintf(o, sizeof o, "rm -rf '%s/usuario' '%s/vol.hfs'", D, D); OK(!system(o));
    /* una carpeta con de todo */
    unid_mkdir(C "/Cartas/Viejas", 0); static uint8_t g[300000]; for (uint32_t i = 0; i < sizeof g; i++) g[i] = (uint8_t)(i * 7 ^ i >> 9);
    unid_escribir(C "/hola.txt", "hola", 4, 0); unid_escribir(C "/Cartas/a.txt", "carta a", 7, 0); unid_escribir(C "/Cartas/Viejas/grande.sit", g, sizeof g, 0); unid_escribir(C "/vacio", "", 0, 0); unid_escribir(C "/.oculto", "x", 1, 0);
    unid_escribir(C "/Un nombre larguisimo que no cabe en el Mac 1.txt", "1", 1, 0); unid_escribir(C "/Un nombre larguisimo que no cabe en el Mac 2.txt", "2", 1, 0);
    {   struct mhf_ent e; memset(&e, 0, sizeof e); strcpy(e.nom, "Juego"); e.tipo = 0x4150504C; e.creador = 0x3F3F3F3F; e.datos = 5; e.recursos = 1000; uint8_t h[128 + 128 + 1024]; memset(h, 0, sizeof h); mhf_macbin_haz(&e, h); memcpy(h + 128, "datos", 5); memcpy(h + 256, g, 1000); unid_escribir(C "/juego.bin", h, sizeof h, 0); }
    OK(mco_monta(3000000000u) > 65536); OK(mco_archivos() == 7); OK(mco_recoge() == 0); saca();
    int mac = !system("command -v hmount >/dev/null 2>&1 && command -v hcopy >/dev/null 2>&1");
    if (mac) {
        OK(!hf("hmount vol.hfs")); OK(!hf("hls -R")); hf("hls -a > lista.txt; true"); long n; uint8_t *b = todo("/lista.txt", &n); OK(strstr((char *)b, "Juego")); OK(!strstr((char *)b, "oculto")); OK(strstr((char *)b, "larguisimo que")); OK(strstr((char *)b, " 2.txt")); free(b);
        OK(!hf("hcopy -r ':Cartas:Viejas:grande.sit' fuera.bin")); b = todo("/fuera.bin", &n); OK(n == (long)sizeof g && !memcmp(b, g, sizeof g)); free(b);
        /* el Mac: cambia uno, mete dos (uno con recursos), hace una carpeta con otro, borra uno y cambia el juego */
        pon("/n1.txt", "carta cambiada", 14, "wb"); pon("/n2.txt", "nuevo", 5, "wb"); pon("/n3.bin", g, 0, "wb");
        OK(!hf("hdel ':Cartas:a.txt'")); OK(!hf("hcopy -r n1.txt ':Cartas:a.txt'")); OK(!hf("hattrib -t TEXT -c ttxt ':Cartas:a.txt'")); OK(!hf("hcopy -r n2.txt ':nuevo.txt'")); OK(!hf("hattrib -t TEXT -c ttxt ':nuevo.txt'"));
        OK(!hf("hmkdir ':Del Mac'")); OK(!hf("hcopy -r n2.txt ':Del Mac:Carta'")); OK(!hf("hattrib -t WORD -c MACA ':Del Mac:Carta'")); OK(!hf("hdel ':vacio'")); OK(!hf("hmkdir ':Trash'")); OK(!hf("hcopy -r n2.txt ':Trash:basura'")); OK(!hf("hdel ':Cartas:Viejas:grande.sit'")); OK(!hf("humount"));
        OK(vuelve() > 5); OK(mco_recoge() == 3);
        OK(dice(C "/Cartas/a.txt", "carta cambiada")); OK(dice(C "/nuevo.txt", "nuevo")); OK(dice(C "/hola.txt", "hola")); OK(dice(C "/vacio", ""));      /* lo borrado alli, aqui sigue */
        b = todo(C "/Del Mac/Carta.bin", &n); struct mhf_ent e; memset(&e, 0, sizeof e); OK(n == 256 && mhf_macbin(b, (uint64_t)n, &e)); OK(e.tipo == 0x574F5244 && e.datos == 5 && !memcmp(b + 128, "nuevo", 5) && !strcmp(e.nom, "Carta")); free(b);
        OK(access(R(C "/Trash"), F_OK)); OK(cuantos(C) == 9); OK(access(R("/usuario/SOMA MAC/recibiendo.tmp"), F_OK));
        mco_suelta(); OK(mco_monta(3000000000u) > 0); OK(mco_archivos() == 9); OK(mco_recoge() == 0);      /* y otra vez dentro */
    } else free(g_a);
    /* sin nada, y con la memoria acabada */
    mco_suelta(); OK(!mco_sectores() && mco_lee(0, 1, g) < 0); snprintf(o, sizeof o, "rm -rf '%s/usuario'", D); OK(!system(o)); OK(mco_monta(1) == 65536); OK(!mco_archivos()); mco_suelta();
    if (fallos) return 1;
    printf("test_mac_comparte_1224: OK (%d lecturas%s)\n", g_leidas, mac ? "; las hfsutils han hecho de Mac" : "");
    return 0;
}
