/* SOMA_460_COMPRESOR: el Compresor entero en el anfitrion: la ventana (arc_gui.c) pintada de verdad, la capa del sistema (arc.c:
 * leer y escribir en las unidades, la cola que escribe en sectores enteros, las carpetas, los nombres libres) sobre una unidad falsa
 * hecha con archivos del anfitrion (con las reglas de exFAT: pwrite solo en sectores enteros dentro del archivo), y el hilo de
 * trabajo en un pthread. Se crean comprimidos con el dialogo (ZIP con contrasena, TAR.GZ, GZ), se abren, se navega por carpetas,
 * se extrae lo elegido (con la contrasena mala y la buena), todo, se prueba, se cancela, y se comparan los bytes.
 *   ./build/tests/test_arc_gui_460 [CARPETA]   (con carpeta: capturas PNG) */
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
#include "png_enc.h"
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

extern uint32_t *g_fb; extern int g_fbw, g_fbh;
void fb_set_clip(int32_t x, int32_t y, int32_t w, int32_t h);
void fb_fill_rect_alpha(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color);
void fb_fill_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb);
void fb_reset_clip(void) { fb_set_clip(0, 0, 1 << 30, 1 << 30); }
void fb_fill_rounded_rect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t c) { fb_fill_rrect_aa(x, y, w, h, r, 0xFF000000u | c); }
void fb_stroke_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb) { (void)r; fb_fill_rect_alpha(x, y, w, 1, argb); fb_fill_rect_alpha(x, y + h - 1, w, 1, argb); fb_fill_rect_alpha(x, y, 1, h, argb); fb_fill_rect_alpha(x + w - 1, y, 1, h, argb); }
void font_draw_string(uint32_t x, uint32_t y, const char *s, uint32_t c, int sc) { (void)x; (void)y; (void)s; (void)c; (void)sc; }
void fb_damage(int32_t x, int32_t y, int32_t w, int32_t h) { (void)x; (void)y; (void)w; (void)h; }

#include "../src/apps/arc_gui.c"

static int fails, checks;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static const char *g_cap; static int g_shots;
#define WW 1100
#define HH 700
static void pinta(void) { for (int i = 0; i < g_fbw * g_fbh; i++) g_fb[i] = 0; arc_gui_render(0, 0, WW, HH, 1); }
static void foto(const char *nombre)
{
    if (!g_cap) return;
    pinta();
    size_t cap = (size_t)g_fbw * g_fbh * 4 + 4096; uint8_t *out = malloc(cap); void *wk = malloc(png_work_size(g_fbw, g_fbh));
    size_t k = png_encode_rgb(g_fb, g_fbw, g_fbh, out, cap, wk);
    char r[300]; snprintf(r, sizeof r, "%s/%s.png", g_cap, nombre); FILE *f = fopen(r, "wb"); if (f) { fwrite(out, 1, k, f); fclose(f); g_shots++; }
    free(out); free(wk);
}
static int pulsa(int tipo, int val) { pinta(); for (int i = 0; i < g_nhit; i++) if (g_hit[i].tipo == tipo && g_hit[i].val == val) { arc_gui_click(g_hit[i].x + g_hit[i].w / 2, g_hit[i].y + g_hit[i].h / 2, 0, 0, WW, HH); return 1; } return 0; }
static int boton_activo(int val) { pinta(); for (int i = 0; i < g_nhit; i++) if (g_hit[i].tipo == H_BOTON && g_hit[i].val == val) return 1; return 0; }
static void teclea(const char *s) { for (; *s; s++) arc_gui_key(*s); }
static void espera_job(void) { for (int i = 0; i < 6000; i++) { arc_gui_tick(); if (!g_job) break; usleep(5000); } }
static void pon(const char *rel, const void *d, size_t n) { char r[1600]; snprintf(r, sizeof r, "%s/usuario/%s", RAIZ, rel); char t[1600]; snprintf(t, sizeof t, "%s", r); for (char *p = t + strlen(RAIZ) + 1; *p; p++) if (*p == '/') { *p = 0; mkdir(t, 0755); *p = '/'; } FILE *f = fopen(r, "wb"); fwrite(d, 1, n, f); fclose(f); }
static char *lee(const char *rel, size_t *n) { char r[1600]; snprintf(r, sizeof r, "%s/usuario/%s", RAIZ, rel); FILE *f = fopen(r, "rb"); if (!f) return 0; fseek(f, 0, SEEK_END); long k = ftell(f); rewind(f); char *b = malloc((size_t)k + 1); if (fread(b, 1, (size_t)k, f) != (size_t)k) k = 0; fclose(f); *n = (size_t)k; return b; }
static int igual(const char *a, const char *b) { size_t na, nb; char *x = lee(a, &na), *y = lee(b, &nb); int r = x && y && na == nb && !memcmp(x, y, na); free(x); free(y); return r; }
static int existe(const char *rel) { char r[1600]; snprintf(r, sizeof r, "%s/usuario/%s", RAIZ, rel); struct stat st; return !stat(r, &st); }
static int fila(const char *nombre) { for (uint32_t i = 0; i < g_nf; i++) if (g_f[i].nlen == strlen(nombre) && !memcmp(g_f[i].nom, nombre, g_f[i].nlen)) return (int)i; return -1; }

/* SOMA_461_FORMATOS: generado con py7zr, bz2 y lzma de Python */
static const uint8_t g7z[266] = {55,122,188,175,39,28,0,4,90,252,64,251,192,0,0,0,0,0,0,0,42,0,0,0,0,0,0,0,107,81,93,160,108,122,124,43,119,89,79,202,201,15,117,108,110,39,37,174,52,196,61,113,225,207,121,227,85,154,112,124,103,77,17,190,146,181,251,164,230,250,146,148,212,122,193,175,249,163,133,181,60,148,214,53,224,61,158,127,161,45,95,242,143,89,171,249,4,173,120,230,9,219,13,28,112,96,153,206,218,175,222,8,21,43,69,23,251,90,26,67,174,99,44,64,57,216,21,171,145,113,62,6,138,21,188,170,216,74,208,176,14,18,179,88,90,20,105,80,91,44,248,150,207,29,31,140,230,196,56,107,238,209,142,178,14,139,36,62,77,188,9,54,241,110,6,31,140,86,111,87,7,7,166,224,254,155,237,189,201,161,173,22,15,11,221,122,179,253,255,25,222,32,235,69,94,242,187,200,163,54,74,18,45,185,96,239,56,151,188,30,29,5,128,55,23,6,32,1,9,128,160,0,7,11,1,0,1,36,6,241,7,1,18,83,15,35,254,32,62,175,193,78,32,170,43,138,99,52,214,51,222,12,128,145,0,0};
static const uint8_t gbz[61] = {66,90,104,57,49,65,89,38,83,89,23,75,114,227,0,0,59,209,128,0,16,64,0,20,32,200,16,32,0,80,131,38,32,41,84,26,121,76,19,4,236,79,4,209,62,19,4,209,52,79,197,220,145,78,20,36,5,210,220,184,192};
static const uint8_t gxz[80] = {253,55,122,88,90,0,0,4,230,214,180,70,2,0,33,1,22,0,0,0,116,47,229,163,224,1,23,0,14,93,0,60,30,128,6,81,231,195,34,199,1,34,0,0,0,0,0,0,161,81,43,119,183,129,121,22,0,1,42,152,2,0,0,0,215,86,29,46,177,196,103,251,2,0,0,0,0,4,89,90};
/* SOMA_462_RAR: un RAR 4 con los nombres cifrados (AES-128), hecho con rar 5.50 */
static const uint8_t grar[204] = {82,97,114,33,26,7,0,206,153,115,128,0,13,0,0,0,0,0,0,0,175,12,16,97,54,181,98,21,157,242,99,176,60,238,247,204,160,77,5,185,61,72,37,63,24,243,70,82,207,124,114,146,241,156,176,87,217,229,172,10,93,169,145,60,108,183,229,83,83,196,173,174,182,233,170,249,183,166,150,74,14,224,55,86,113,163,235,164,243,247,207,72,130,105,85,22,134,113,98,103,215,245,87,43,50,43,234,202,115,166,9,93,32,128,199,21,38,158,187,128,189,244,172,157,175,12,16,97,54,181,98,21,220,227,189,177,26,77,68,247,169,226,66,81,159,72,186,205,21,161,199,144,218,49,127,217,43,105,149,176,65,142,250,88,181,77,196,52,225,116,17,3,185,0,134,148,238,240,238,187,175,12,16,97,54,181,98,21,83,109,88,225,82,184,255,121,162,28,136,184,85,191,190,38};
int main(int argc, char **argv)
{
    g_cap = argc > 1 ? argv[1] : 0;
    g_fbw = WW; g_fbh = HH; g_fb = calloc((size_t)WW * HH, 4);
    snprintf(RAIZ, sizeof RAIZ, "/tmp/arcgui460_XXXXXX");
    if (!mkdtemp(RAIZ)) { printf("sin carpeta temporal\n"); return 1; }
    char u[600]; snprintf(u, sizeof u, "%s/usuario", RAIZ); mkdir(u, 0755);
    srand(460);
    /* el proyecto de ejemplo */
    char *txt = malloc(300000); size_t nt = 0; for (int i = 0; nt + 80 < 300000; i++) nt += (size_t)snprintf(txt + nt, 300000 - nt, "linea %d: hola, compresor de SOMA\n", i);
    pon("Documentos/proyecto/notas.txt", txt, nt);
    pon("Documentos/proyecto/src/main.c", "int main(void) { return 0; }\n", 29);
    uint8_t *az = malloc(70000); for (int i = 0; i < 70000; i++) az[i] = (uint8_t)rand();
    pon("Documentos/proyecto/src/datos.bin", az, 70000);
    pon("Documentos/proyecto/a\xC3\xB1o/vac\xC3\xAD" "o.txt", "", 0);
    pon("Documentos/proyecto/foto.jpg", az, 5000);

    arc_gui_init();
    pinta(); foto("01_inicio");
    CK(boton_activo(A_ABRIR) && boton_activo(A_NUEVO) && !boton_activo(A_EXT_TODO), "al empezar: Abrir y Nuevo, sin Extraer");

    /* --- crear un ZIP con contrasena con el dialogo --- */
    CK(pulsa(H_BOTON, A_NUEVO) && g_dlg == D_CREAR, "Nuevo comprimido abre el dialogo");
    tf_set(&g_tf_fuentes, "Documentos/proyecto");
    tf_set(&g_tf_salida, "/usuario/Documentos/proyecto.zip");
    g_foco = 2; teclea("secreto 1"); g_ver_clave = 0;
    foto("02_crear");
    CK(pulsa(H_BOTON, A_NIV9), "nivel maximo");
    CK(pulsa(H_BOTON, A_DLG_OK) && g_dlg == D_NO, "Crear");
    espera_job();
    CK(existe("Documentos/proyecto.zip"), "se ha creado proyecto.zip (%s)", g_msg);
    CK(g_a && g_a->formato == ARC_ZIP && g_a->l.n == 8 && g_a->l.cifradas == 5, "y se abre solo: %u entradas, %u cifradas", g_a ? g_a->l.n : 0, g_a ? g_a->l.cifradas : 0);
    CK(g_pwrites > 0 || g_escrituras > 0, "escrito en la unidad (pwrite de sectores: %d)", g_pwrites);
    CK(!strcmp(g_ult_dest, "/usuario/Documentos"), "Ver la carpeta lleva a donde esta (%s)", g_ult_dest);
    foto("03_abierto");
    CK(g_nf == 1 && g_f[0].carpeta && fila("proyecto") == 0, "la raiz: la carpeta proyecto");
    /* entrar con doble clic */
    pinta();
    for (int i = 0; i < g_nhit; i++) if (g_hit[i].tipo == H_FILA && g_hit[i].val == 0) { arc_gui_click(g_hit[i].x + 30, g_hit[i].y + 5, 0, 0, WW, HH); arc_gui_click(g_hit[i].x + 30, g_hit[i].y + 5, 0, 0, WW, HH); break; }
    CK(!strcmp(g_dir, "proyecto/") && g_nf == 4, "doble clic entra en proyecto/ (%s, %u filas)", g_dir, g_nf);
    CK(g_f[0].carpeta && g_f[1].carpeta && !g_f[2].carpeta, "carpetas primero");
    foto("04_carpeta");
    /* elegir src y notas.txt y extraer lo elegido: sin contrasena pide la contrasena */
    int ks = fila("src"), kn = fila("notas.txt");
    CK(ks >= 0 && kn >= 0, "src y notas.txt");
    elige(ks, 0, 0); g_ctrl = 1; elige(kn, 1, 0); g_ctrl = 0;
    CK(n_sel() == 2 && boton_activo(A_EXT_SEL), "dos elegidos: Extraer lo elegido");
    CK(pulsa(H_BOTON, A_EXT_SEL) && g_dlg == D_EXTRAER, "dialogo de extraer");
    CK(!strcmp(g_b_dest, "/usuario/Documentos/proyecto (2)"), "destino propuesto: %s", g_b_dest);
    tf_set(&g_tf_dest, "/usuario/Salida");
    foto("05_extraer");
    CK(pulsa(H_BOTON, A_DLG_OK), "Extraer");
    espera_job();
    CK(g_dlg == D_CLAVE && g_tras_clave == J_EXTRAER, "pide la contrasena");
    CK(!existe("Salida"), "sin contrasena no se crea nada");
    foto("06_clave");
    teclea("mala"); arc_gui_key(13); espera_job();
    CK(g_dlg == D_CLAVE && strstr(g_msg, "no es correcta"), "la mala: otra vez (%s)", g_msg);
    teclea("secreto 1"); arc_gui_key(13); espera_job();
    CK(g_dlg == D_NO && !g_msg_err, "la buena: %s", g_msg);
    CK(igual("Salida/notas.txt", "Documentos/proyecto/notas.txt") && igual("Salida/src/datos.bin", "Documentos/proyecto/src/datos.bin") && igual("Salida/src/main.c", "Documentos/proyecto/src/main.c"), "lo elegido, igual (sin la carpeta de arriba)");
    CK(!existe("Salida/foto.jpg") && !existe("Salida/proyecto"), "solo lo elegido");
    foto("07_extraido");
    CK(pulsa(H_BOTON, A_VER_CARPETA) && !strcmp(g_fm_abierto, "/usuario/Salida"), "Ver la carpeta: %s", g_fm_abierto);
    /* otra vez lo mismo: Guardar los dos */
    accion(A_EXT_SEL); tf_set(&g_tf_dest, "/usuario/Salida"); accion(A_DLG_OK); espera_job();
    CK(existe("Salida/notas (2).txt") && existe("Salida/src/main (2).c"), "si ya existe: guardar los dos");
    accion(A_EXT_SEL); tf_set(&g_tf_dest, "/usuario/Salida"); accion(A_XMODO2); accion(A_DLG_OK); espera_job();
    CK(!existe("Salida/notas (3).txt") && g_prog.saltados >= 2, "Saltar (%u saltados)", g_prog.saltados);
    g_xmodo = 0;
    /* Probar */
    CK(pulsa(H_BOTON, A_PROBAR), "Probar"); espera_job();
    CK(!g_msg_err && strstr(g_msg, "Todo"), "todo bien: %s", g_msg);
    /* subir con Retroceso y extraer todo */
    arc_gui_key(8);
    CK(g_dir[0] == 0 && g_nf == 1, "Retroceso sube");
    accion(A_EXT_TODO); CK(g_dlg == D_EXTRAER, "Extraer todo");
    tf_set(&g_tf_dest, "/usuario/Todo"); accion(A_DLG_OK); espera_job();
    CK(igual("Todo/proyecto/notas.txt", "Documentos/proyecto/notas.txt") && igual("Todo/proyecto/foto.jpg", "Documentos/proyecto/foto.jpg") && existe("Todo/proyecto/a\xC3\xB1o/vac\xC3\xAD" "o.txt"), "todo igual: %s", g_msg);

    /* --- TAR.GZ con el dialogo, desde fuera (como el gestor de archivos) --- */
    const char *f1[1] = { "/usuario/Documentos/proyecto" };
    arc_gui_comprime(f1, 1, 0, 0);
    CK(g_dlg == D_CREAR && !strcmp(g_b_salida, "/usuario/Documentos/proyecto (2).zip"), "Comprimir...: propone un nombre libre (%s)", g_b_salida);
    accion(A_FMT1);
    CK(!strcmp(g_b_salida, "/usuario/Documentos/proyecto (2).tar.gz"), "TAR.GZ cambia la extension (%s)", g_b_salida);
    foto("08_crear_tgz");
    accion(A_DLG_OK); espera_job();
    CK(g_a && g_a->formato == ARC_TGZ && g_a->l.n == 8, "el TAR.GZ: %s (%u)", g_msg, g_a ? g_a->l.n : 0);
    foto("09_tgz");
    accion(A_EXT_TODO); tf_set(&g_tf_dest, "/usuario/T2"); accion(A_DLG_OK); espera_job();
    CK(igual("T2/proyecto/src/datos.bin", "Documentos/proyecto/src/datos.bin") && igual("T2/proyecto/notas.txt", "Documentos/proyecto/notas.txt"), "TAR.GZ extraido igual: %s", g_msg);
    /* --- Comprimir en ZIP directo (sin dialogo) y Extraer en una carpeta --- */
    const char *f2[1] = { "/usuario/Documentos/proyecto/notas.txt" };
    arc_gui_comprime(f2, 1, "/usuario/notas.zip", 1);
    espera_job();
    CK(existe("notas.zip") && g_a && g_a->l.n == 1 && !g_a->l.cifradas, "Comprimir en ZIP: %s", g_msg);
    arc_gui_extrae("/usuario/notas.zip", 0);
    espera_job();
    CK(igual("notas/notas.txt", "Documentos/proyecto/notas.txt"), "Extraer en una carpeta: notas/ (%s)", g_msg);
    /* --- GZ: un archivo, se extrae al lado --- */
    accion(A_NUEVO); tf_set(&g_tf_fuentes, "/usuario/Documentos/proyecto/src/main.c"); tf_set(&g_tf_salida, "/usuario/x/main.c.gz"); accion(A_FMT3);
    CK(!strcmp(g_b_salida, "/usuario/x/main.c.gz"), "GZ: %s", g_b_salida);
    accion(A_DLG_OK); espera_job();
    CK(g_msg_err && !existe("x/main.c.gz"), "en una carpeta que no existe: error (%s)", g_msg);
    accion(A_NUEVO); tf_set(&g_tf_fuentes, "/usuario/Documentos/proyecto/src/main.c"); tf_set(&g_tf_salida, "/usuario/main.c.gz"); accion(A_FMT3); accion(A_DLG_OK); espera_job();
    CK(g_a && g_a->formato == ARC_GZ && g_a->l.n == 1 && !strcmp(arc_nombre(&g_a->l, 0), "main.c"), "el GZ se abre: %s", g_msg);
    accion(A_EXT_TODO);
    CK(!strcmp(g_b_dest, "/usuario"), "un .gz se extrae al lado (%s)", g_b_dest);
    accion(A_DLG_OK); espera_job();
    CK(existe("main.c") && igual("main.c", "Documentos/proyecto/src/main.c"), "main.c al lado: %s", g_msg);
    /* --- cancelar --- */
    uint8_t *gran = malloc(8 << 20); for (int i = 0; i < (8 << 20); i++) gran[i] = (uint8_t)(rand() >> 3);
    pon("gran.bin", gran, 8 << 20);
    const char *f3[1] = { "/usuario/gran.bin" };
    arc_gui_comprime(f3, 1, "/usuario/gran.zip", 1);
    for (int i = 0; i < 200 && g_job == 1 && !g_prog.hecho; i++) usleep(2000);
    pinta(); foto("10_progreso");
    CK(boton_activo(A_CANCELA_JOB), "mientras trabaja: Cancelar");
    CK(!boton_activo(A_ABRIR), "y lo demas no");
    pulsa(H_BOTON, A_CANCELA_JOB);
    espera_job();
    CK(!existe("gran.zip") && g_msg_err && strstr(g_msg, "Cancelado"), "cancelado y borrado (%s)", g_msg);
    /* --- archivo que no es un comprimido / que no existe --- */
    pon("no.zip", "hola", 4);
    arc_gui_abre("/usuario/no.zip"); espera_job();
    CK(g_msg_err && g_a && g_a->formato == ARC_GZ, "no.zip: error y sigue abierto el anterior (%s)", g_msg);
    arc_gui_abre("/usuario/nada.zip"); espera_job();
    CK(g_msg_err, "nada.zip: %s", g_msg);
    /* --- teclado: Esc --- */
    accion(A_ABRIR); CK(g_dlg == D_ABRIR, "Abrir");
    CK(arc_gui_key(27) == 1 && g_dlg == D_NO, "Esc cierra el dialogo");
    CK(arc_gui_key(27) == 0, "Esc sin nada: cerrar la ventana");
    /* --- SOMA_461_FORMATOS: 7z con los nombres cifrados (pide la contrasena al abrir), .bz2 sin tamano, .xz --- */
    pon("h.7z", g7z, sizeof g7z);
    arc_gui_abre("/usuario/h.7z"); espera_job();
    CK(g_dlg == D_CLAVE && g_tras_clave == J_ABRIR, "7z cifrado: pide la contrasena para abrirlo (%s)", g_msg);
    foto("20_7z_clave");
    teclea("mala"); arc_gui_key(13); espera_job();
    CK(g_dlg == D_CLAVE && strstr(g_msg, "no es correcta"), "7z cifrado, la mala: otra vez (%s)", g_msg);
    teclea("clave 7"); arc_gui_key(13); espera_job();
    CK(g_dlg == D_NO && g_a && g_a->formato == ARC_7Z && fila("dentro") >= 0, "7z cifrado, la buena: se ve dentro (%s)", g_msg);
    foto("21_7z");
    accion(A_EXT_TODO); CK(g_dlg == D_EXTRAER, "7z: extraer");
    tf_set(&g_tf_dest, "/usuario/S7");
    CK(pulsa(H_BOTON, A_DLG_OK), "7z: Extraer"); espera_job();
    { size_t n7 = 0; char *t7 = lee("S7/dentro/n.txt", &n7); CK(g_dlg == D_NO && !g_msg_err && t7 && n7 == 450 && !memcmp(t7, "hola 461\n", 9), "7z: extraido sin volver a pedirla (%s)", g_msg); free(t7); }
    arc_gui_abre("/usuario/h.7z"); espera_job();
    CK(g_dlg == D_NO && g_a && g_a->formato == ARC_7Z, "el mismo 7z otra vez: no la vuelve a pedir (%s)", g_msg);
    pon("b.txt.bz2", gbz, sizeof gbz);
    arc_gui_abre("/usuario/b.txt.bz2"); espera_job();
    CK(g_a && g_a->formato == ARC_BZ2 && g_nf == 1 && g_f[0].tam_no && strstr(g_msg, "no se sabe"), "bz2: un archivo sin tamano (%s)", g_msg);
    foto("22_bz2");
    pon("x.txt.xz", gxz, sizeof gxz);
    arc_gui_abre("/usuario/x.txt.xz"); espera_job();
    CK(g_a && g_a->formato == ARC_XZ && g_nf == 1 && !g_f[0].tam_no && g_f[0].tam == 280 && fila("x.txt") == 0, "xz: el tamano del indice (%s)", g_msg);
    accion(A_EXT_TODO); tf_set(&g_tf_dest, "/usuario/SX"); pulsa(H_BOTON, A_DLG_OK); espera_job();
    { size_t nx = 0; char *tx_ = lee("SX/x.txt", &nx); CK(tx_ && nx == 280 && !memcmp(tx_, "xz uno\n", 7), "xz: extraido (%s)", g_msg); free(tx_); }
    arc_gui_abre("/usuario/h.7z"); espera_job();
    CK(g_dlg == D_CLAVE, "otro comprimido entre medias: la vuelve a pedir");
    CK(pulsa(H_BOTON, A_DLG_NO) && g_dlg == D_NO && strstr(g_msg, "ver lo que hay dentro") && g_a && g_a->formato == ARC_XZ, "Cancelar: sigue el anterior (%s)", g_msg);
    /* --- SOMA_462_RAR: un RAR con los nombres cifrados: pide la contrasena al abrirlo; se extrae --- */
    pon("h.rar", grar, sizeof grar);
    arc_gui_abre("/usuario/h.rar"); espera_job();
    CK(g_dlg == D_CLAVE && g_tras_clave == J_ABRIR, "RAR cifrado: pide la contrasena para abrirlo (%s)", g_msg);
    teclea("mala"); arc_gui_key(13); espera_job();
    CK(g_dlg == D_CLAVE && strstr(g_msg, "no es correcta"), "RAR cifrado, la mala: otra vez (%s)", g_msg);
    teclea("clave4"); arc_gui_key(13); espera_job();
    CK(g_dlg == D_NO && g_a && g_a->formato == ARC_RAR && fila("dentro") >= 0, "RAR cifrado, la buena: se ve dentro (%s)", g_msg);
    foto("23_rar");
    accion(A_EXT_TODO); tf_set(&g_tf_dest, "/usuario/S8"); pulsa(H_BOTON, A_DLG_OK); espera_job();
    { size_t n8 = 0; char *t8 = lee("S8/dentro/n.txt", &n8); CK(g_dlg == D_NO && !g_msg_err && t8 && n8 == 270 && !memcmp(t8, "hola 462\n", 9), "RAR: extraido (%s)", g_msg); free(t8); }
    /* la ventana estrecha y con muchas filas */
    for (int i = 0; i < 2; i++) { g_fbw = 560; arc_gui_render(0, 0, 560, 420, 1); }
    g_fbw = WW;
    CK(g_fm_avisos > 0, "el gestor de archivos se entera (%d)", g_fm_avisos);
    printf("test_arc_gui_460: %d comprobaciones, %d fallos%s\n", checks, fails, g_cap ? "" : "");
    if (g_cap) printf("%d capturas en %s\n", g_shots, g_cap);
    borra_rec(RAIZ);
    free(txt); free(az); free(gran); free(g_fb);
    return fails ? 1 : 0;
}
