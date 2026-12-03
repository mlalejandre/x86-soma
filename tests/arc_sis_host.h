/* SOMA_461_FORMATOS: el sistema falso para probar arc.c en el anfitrion (como en tests/test_arc_gui_460.c): /usuario es una carpeta
 * del anfitrion (RAIZ) con las reglas de exFAT (pwrite solo en sectores enteros dentro del archivo), hilos con pthread. Se incluye
 * una vez desde la herramienta de pruebas. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include <sched.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/stat.h>
#include "unidades.h"
#include "fs.h"
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
uint64_t web_now_ms(void) { return 0; }
void web_yield(void) { }
uint64_t timer_get_uptime_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000u + (uint64_t)t.tv_nsec / 1000000u; }
static int g_ctrl, g_shift;
int keyboard_ctrl_held(void) { return g_ctrl; }
int keyboard_shift_held(void) { return g_shift; }
static char g_clip[4096];
const char *clip_text(uint32_t *n) { *n = (uint32_t)strlen(g_clip); return g_clip; }
int clip_set_text(const char *t, uint32_t n) { if (!n) n = (uint32_t)strlen(t); if (n > sizeof g_clip - 1) n = sizeof g_clip - 1; memcpy(g_clip, t, n); g_clip[n] = 0; return 0; }
uint32_t clip_seq(void) { return 1; }
int clip_kind(void) { return 1; }
int g_wf182_on = 1;
void rng_bytes(void *o, size_t n) { for (size_t i = 0; i < n; i++) ((uint8_t *)o)[i] = (uint8_t)rand(); }
int64_t hora_utc_seg(void) { return (int64_t)time(0); }
static char g_fm_abierto[1024]; static int g_fm_avisos;
void gui_open_file_manager(const char *f) { snprintf(g_fm_abierto, sizeof g_fm_abierto, "%s", f); }
void fm_avisa_cambio(const char *c) { (void)c; g_fm_avisos++; }
void gui_open_compresor(const char *r) { (void)r; }

/* ---------------------------------------------------------------- unidad /usuario falsa (archivos del anfitrion) */
static char RAIZ[512];
static void real(const char *ruta, char *o, size_t cap) { snprintf(o, cap, "%s%s", RAIZ, ruta); }
int unid_ruta(const char *ruta, const char **resto) { if (!strncmp(ruta, "/usuario", 8) && (ruta[8] == '/' || !ruta[8])) { if (resto) *resto = ruta + 8; return 0; } return -1; }
int unid_activa(int u) { return u == 0; }
int unid_tam(const char *ruta, uint64_t *tam, int *dir)
{
    char r[1600]; real(ruta, r, sizeof r); struct stat st;
    if (unid_ruta(ruta, 0) < 0 || stat(r, &st)) return EXFAT_E_NOENT;
    *tam = S_ISDIR(st.st_mode) ? 0 : (uint64_t)st.st_size; *dir = S_ISDIR(st.st_mode); return 0;
}
int unid_leer(const char *ruta, uint64_t off, void *buf, uint32_t n) { char r[1600]; real(ruta, r, sizeof r); int fd = open(r, O_RDONLY); if (fd < 0) return EXFAT_E_NOENT; ssize_t k = pread(fd, buf, n, (off_t)off); close(fd); return k < 0 ? EXFAT_E_IO : (int)k; }
static int g_escrituras, g_pwrites;
int unid_escribir(const char *ruta, const void *d, uint64_t n, int priv) { (void)priv; char r[1600]; real(ruta, r, sizeof r); FILE *f = fopen(r, "wb"); if (!f) return EXFAT_E_NOENT; fwrite(d, 1, n, f); fclose(f); g_escrituras++; return 0; }
int unid_anadir(const char *ruta, const void *d, uint32_t n, int priv) { (void)priv; char r[1600]; real(ruta, r, sizeof r); FILE *f = fopen(r, "ab"); if (!f) return EXFAT_E_NOENT; fwrite(d, 1, n, f); fclose(f); g_escrituras++; return 0; }
int unid_pwrite(const char *ruta, uint64_t off, const void *d, uint32_t n, int priv)
{
    (void)priv; char r[1600]; real(ruta, r, sizeof r); struct stat st;
    if (stat(r, &st)) return EXFAT_E_NOENT;
    if ((off & 511u) || (n & 511u) || off + n > (uint64_t)st.st_size) { printf("pwrite no valido: off %llu n %u tam %lld\n", (unsigned long long)off, n, (long long)st.st_size); return EXFAT_E_ARG; }   /* como exfat_pwrite */
    int fd = open(r, O_WRONLY); if (fd < 0) return EXFAT_E_IO; ssize_t k = pwrite(fd, d, n, (off_t)off); close(fd); g_pwrites++; return k == (ssize_t)n ? 0 : EXFAT_E_IO;
}
int unid_fecha(const char *ruta, uint32_t dos, uint8_t utc, int priv) { (void)ruta; (void)dos; (void)utc; (void)priv; return 0; }
int unid_borrar(const char *ruta, int priv) { (void)priv; char r[1600]; real(ruta, r, sizeof r); return (unlink(r) && rmdir(r)) ? EXFAT_E_NOENT : 0; }
static void borra_rec(const char *r) { DIR *d = opendir(r); if (d) { struct dirent *e; while ((e = readdir(d))) { if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue; char s[2000]; snprintf(s, sizeof s, "%s/%s", r, e->d_name); borra_rec(s); } closedir(d); rmdir(r); } else unlink(r); }
int unid_borrar_rec(const char *ruta, int priv) { (void)priv; char r[1600]; real(ruta, r, sizeof r); borra_rec(r); return 0; }
int unid_mkdir(const char *ruta, int priv) { (void)priv; char r[1600]; real(ruta, r, sizeof r); if (mkdir(r, 0755)) return EXFAT_E_EXIST; return 0; }
int unid_listar(const char *ruta, struct exfat_dirent *out, int max, int *total)
{
    char r[1600]; real(ruta, r, sizeof r); DIR *d = opendir(r); if (!d) return EXFAT_E_NOENT;
    int n = 0, t = 0; struct dirent *e;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        if (out && n < max) {
            char s[2000]; snprintf(s, sizeof s, "%s/%s", r, e->d_name); struct stat st; stat(s, &st);
            memset(&out[n], 0, sizeof out[n]); snprintf(out[n].name, sizeof out[n].name, "%s", e->d_name);
            out[n].is_dir = S_ISDIR(st.st_mode); out[n].size = out[n].is_dir ? 0 : (uint64_t)st.st_size; out[n].mtime = (45u << 25) | (6u << 21) | (15u << 16);
            n++;
        }
        t++;
    }
    closedir(d); if (total) *total = t; return n;
}
static char g_fds[64][1600]; static int g_nfds;
int unid_abrir(const char *ruta, struct unid_fd *fd) { uint64_t t; int dir; if (unid_tam(ruta, &t, &dir) || dir) return EXFAT_E_NOENT; int i = g_nfds++ % 64; real(ruta, g_fds[i], sizeof g_fds[i]); fd->u = 0; fd->gen = (uint32_t)i; return 0; }
int unid_pread(const struct unid_fd *fd, uint64_t off, void *buf, uint32_t n) { int f = open(g_fds[fd->gen % 64], O_RDONLY); if (f < 0) return EXFAT_E_NOENT; ssize_t k = pread(f, buf, n, (off_t)off); close(f); return (int)k; }
const struct vfs_medios_ops *vfs_medios = 0;
int vfs_es_usb(const char *n) { return !strncmp(n, "/usb", 4); }
int vfs_size(const char *n) { (void)n; return -1; }
char *vfs_read_alloc(const char *n, uint32_t *l) { (void)n; (void)l; return 0; }
int vfs_read_at(const char *n, uint64_t off, void *b, uint32_t k) { (void)n; (void)off; (void)b; (void)k; return -1; }
int vfs_agent_secret(const char *n) { (void)n; return 0; }

struct tcb; typedef void (*thread_func_t)(void *);
struct arranque { thread_func_t f; void *a; };
static void *pt_arranca(void *p) { struct arranque q = *(struct arranque *)p; free(p); q.f(q.a); return 0; }
struct tcb *thread_create(const char *name, thread_func_t f, void *a) { (void)name; struct arranque *q = malloc(sizeof *q); q->f = f; q->a = a; pthread_t t; if (pthread_create(&t, 0, pt_arranca, q)) return 0; pthread_detach(t); return (struct tcb *)1; }

