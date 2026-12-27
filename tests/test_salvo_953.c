/* SOMA_953_A_SALVO: src/ui/gui_salvo.c con aplicaciones de mentira: que hay sin guardar, donde va cada cosa y, sobre todo, que nunca se
 * pisa un archivo que no sea el suyo (ni al «guardar todo», ni en las copias que se dejan al apagar con el boton). */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static int fallos, n;
#define CK(c, ...) do { n++; if (!(c)) { fallos++; if (fallos < 30) { printf("  FALLO (linea %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)

/* ---- el escritorio y los discos ---- */
enum app_mode { APP_DESKTOP, APP_NOTEPAD, APP_PAINT, APP_CODER_APP, APP_DOCUMENTO, APP_HOJA, APP_PRESENTA, APP_PARTITURA, APP_MODELADO, APP_MONTAJE };
#define DOC_ABIERTOS 8
#define HOJA_LIBROS 8
struct her_win_node { enum app_mode app; int term_slot; };
static struct her_win_node her_windows[16], her_minimized[16]; static int her_num_windows, her_min_count, g_gui_loop_on = 1; static enum app_mode current_app;
static char disco[64][256]; static int nd, falla;              /* los archivos que hay */
static int esta(const char *r) { for (int i = 0; i < nd; i++) if (!strcmp(disco[i], r)) return 1; return 0; }
static char escrito[64][256]; static int ne;                   /* lo que se ha escrito, en orden */
static int escribe(const char *r) { if (falla) return -1; strcpy(escrito[ne++], r); if (!esta(r)) strcpy(disco[nd++], r); return 0; }
static int unid_ruta(const char *r, const char **x) { (void)x; return strncmp(r, "/usuario", 8) ? -1 : 0; }
static int unid_tam(const char *r, uint64_t *t, int *d) { *t = 1; *d = 0; return esta(r) ? 0 : -1; }
static int vfs_size(const char *r) { return esta(r) ? 1 : -1; }
static int unid_mkdir(const char *r, int p) { (void)r; (void)p; return 0; }
static void soma_str_put(char *d, uint32_t cap, uint32_t *p, const char *s) { while (*s && *p + 1 < cap) d[(*p)++] = *s++; if (cap) d[*p] = 0; }
static void soma_str_put_dec(char *d, uint32_t cap, uint32_t *p, uint32_t v) { char t[16]; snprintf(t, sizeof t, "%u", v); soma_str_put(d, cap, p, t); }
static void kprint(const char *s) { (void)s; } static void kprint_dec(uint32_t v) { (void)v; }
static int gui_turn_begin(void) { return 1; } static void gui_turn_end(int t) { (void)t; }
static const char *gui_app_title(int a) { return a == APP_PRESENTA ? "Presentaciones" : a == APP_MODELADO ? "Modelado 3D" : a == APP_PARTITURA ? "Partituras" : a == APP_NOTEPAD ? "Notas" : "Otra"; }
static void her_win_focus(enum app_mode a, int s) { (void)a; (void)s; }
/* ---- las aplicaciones: ruta, si es suya, si tiene cambios ---- */
struct ap { char ruta[256]; int suya, sucia; };
static struct ap N[4], T[4], C[4], D[DOC_ABIERTOS], H[HOJA_LIBROS], PR, PT, M3; static int hay_d[DOC_ABIERTOS], hay_h[HOJA_LIBROS], montajes;
static const char *base_(const char *r) { const char *b = strrchr(r, '/'); return b ? b + 1 : r; }
static int salva_(struct ap *a, const char *r) { if (!r || !*r) r = a->ruta; if (escribe(r)) return -1; if (r != a->ruta) { char t[256]; strcpy(t, r); strcpy(a->ruta, t); } a->suya = 1; a->sucia = 0; return 0; }
static int her_inst_dirty(enum app_mode a, int s) { return a == APP_NOTEPAD ? N[s].sucia : a == APP_PAINT ? T[s].sucia : a == APP_CODER_APP ? C[s].sucia : 0; }
static const char *her_inst_name(enum app_mode a, int s) { struct ap *q = a == APP_NOTEPAD ? &N[s] : a == APP_PAINT ? &T[s] : &C[s]; return q->suya ? base_(q->ruta) : ""; }
static const char *notepad_inst_ruta(int s) { return N[s].ruta; } static const char *notepad_inst_name(int s) { return her_inst_name(APP_NOTEPAD, s); } static int notepad_inst_salva(int s, const char *r) { return salva_(&N[s], r); }
static const char *paint_inst_ruta(int s) { return T[s].ruta; } static const char *paint_inst_name(int s) { return her_inst_name(APP_PAINT, s); } static int paint_inst_salva(int s, const char *r) { return salva_(&T[s], r); }
static const char *ce_inst_path(int s) { return C[s].ruta; } static int ce_inst_salva(int s, const char *r) { return salva_(&C[s], r); }
static void *doc_doc(int i) { return hay_d[i] ? &D[i] : 0; } static int doc_cambiado(int i) { return D[i].sucia; } static const char *doc_titulo(int i) { return base_(D[i].ruta); }
static int doc_bautiza(int i) { if (D[i].suya) return 0; strcpy(D[i].ruta, "/usuario/Documentos/Primera linea.docx"); return 1; }
static int doc_guarda(int i, const char *r, char *m, uint32_t c) { (void)m; (void)c; return salva_(&D[i], r); }
static void *hoja_libro(int i) { return hay_h[i] ? &H[i] : 0; } static int hoja_cambiado(int i) { return H[i].sucia; } static const char *hoja_ruta(int i) { return H[i].ruta; } static int hoja_guarda(int i, const char *r, char *m, uint32_t c) { (void)m; (void)c; return salva_(&H[i], r); }
static int pres_cambiada(void) { return PR.sucia; } static const char *pres_ruta(void) { return PR.ruta; }
static int pres_guarda(const char *r, char *u, uint32_t c) { (void)u; (void)c; return salva_(&PR, r ? r : "/usuario/Documentos/Presentacion 2.pres"); }
static int partitura_gui_cambiada(void) { return PT.sucia; } static const char *partitura_gui_ruta(void) { return PT.ruta; } static int partitura_gui_salva(const char *r) { return salva_(&PT, r); }
static int m3d_gui_cambiada(void) { return M3.sucia; } static const char *m3d_gui_ruta(void) { return M3.ruta; } static int m3d_gui_salva(const char *r) { return salva_(&M3, r); }
static int montaje_gui_salva(void) { montajes++; return 0; }
static int g_fin; void pc_app_fin(void) { g_fin |= 1; } void mac_app_fin(void) { g_fin |= 2; }      /* SOMA_1253: al apagar SOMA, las maquinas acaban de escribir */
#include "../src/ui/gui_salvo.c"

static void pon(struct ap *a, const char *r, int suya, int sucia) { strcpy(a->ruta, r); a->suya = suya; a->sucia = sucia; }
static void vacia(void) { memset(N, 0, sizeof N); memset(T, 0, sizeof T); memset(C, 0, sizeof C); memset(D, 0, sizeof D); memset(H, 0, sizeof H); memset(&PR, 0, sizeof PR); memset(&PT, 0, sizeof PT); memset(&M3, 0, sizeof M3); memset(hay_d, 0, sizeof hay_d); memset(hay_h, 0, sizeof hay_h); nd = ne = falla = 0; her_num_windows = her_min_count = 0; }
static void monta(void)
{
    vacia();
    strcpy(disco[nd++], "/usuario/Documentos/notas.txt"); strcpy(disco[nd++], "/usuario/Documentos/mio.txt"); strcpy(disco[nd++], "/usuario/Documentos/tesis.docx");
    pon(&N[1], "/usuario/Documentos/mio.txt", 1, 1); pon(&N[2], "/usuario/Documentos/notas.txt", 0, 1); pon(&N[3], "/usuario/limpia.txt", 1, 0);
    her_windows[0].app = APP_NOTEPAD; her_windows[0].term_slot = 1; her_windows[1].app = APP_NOTEPAD; her_windows[1].term_slot = 3; her_num_windows = 2;
    her_minimized[0].app = APP_NOTEPAD; her_minimized[0].term_slot = 2; her_min_count = 1;
    hay_d[0] = hay_d[2] = 1; pon(&D[0], "/usuario/Documentos/tesis.docx", 1, 1); pon(&D[2], "/usuario/Documentos/Documento.docx", 0, 1);
    pon(&M3, "", 0, 1);
}
int main(void)
{
    char m[64], f[160];
    vacia(); CK(salvo_frase(f, sizeof f) == 0 && !f[0] && salvo_todo(0, m, sizeof m) == 0 && ne == 0, "sin nada pendiente no se escribe nada");
    monta();
    CK(salvo_frase(f, sizeof f) == 5, "cinco cosas: %s", f); CK(!strcmp(f, "mio.txt, Notas y 3 m\303\241s"), "la frase: %s", f);
    CK(salvo_todo(0, m, sizeof m) == 0 && ne == 5 && salvo_frase(f, sizeof f) == 0, "todo guardado (%d)", ne);
    CK(!strcmp(escrito[0], "/usuario/Documentos/mio.txt"), "lo suyo, en su sitio: %s", escrito[0]);
    CK(!strcmp(escrito[1], SALVO_DIR "/notas.txt"), "sin nombre y con otro notas.txt ahi: aparte (%s)", escrito[1]);
    CK(!strcmp(escrito[2], "/usuario/Documentos/tesis.docx") && !strcmp(escrito[3], "/usuario/Documentos/Primera linea.docx"), "documentos: %s, %s", escrito[2], escrito[3]);
    CK(!strcmp(escrito[4], SALVO_DIR "/Modelado 3D.s3d"), "sin ruta: el nombre de la aplicacion (%s)", escrito[4]);
    /* las copias del boton de encendido: el original no se toca, y dos veces seguidas no se pisan */
    for (int v = 0; v < 3; v++) {
        int nd0; monta(); if (v) { strcpy(disco[nd++], SALVO_DIR "/mio.txt"); if (v > 1) strcpy(disco[nd++], SALVO_DIR "/mio 2.txt"); } nd0 = nd;
        gui_salvo_copias();
        CK(ne == 5, "cinco copias (%d)", ne);
        for (int i = 0; i < ne; i++) { CK(!strncmp(escrito[i], SALVO_DIR "/", strlen(SALVO_DIR) + 1), "aparte: %s", escrito[i]); for (int k = 0; k < nd0; k++) CK(strcmp(escrito[i], disco[k]), "pisa %s", escrito[i]); }
        CK(!strcmp(base_(escrito[0]), v == 0 ? "mio.txt" : v == 1 ? "mio 2.txt" : "mio 3.txt"), "numerada: %s", escrito[0]);
    }
    /* si el disco falla, se dice que y no se da por guardado */
    monta(); falla = 1; CK(salvo_todo(0, m, sizeof m) == 5 && !strcmp(m, "mio.txt") && salvo_frase(f, sizeof f) == 5, "con el disco lleno: %s", m);
    /* nombres largos: caben y no parten una letra */
    monta(); { char r[256] = "/usuario/"; for (int i = 0; i < 60; i++) strcat(r, "\303\241"); strcat(r, ".txt"); pon(&N[1], r, 1, 1); } gui_salvo_copias();
    { const char *b = base_(escrito[0]); int mal = 0; for (int i = 0; b[i]; i++) if (((uint8_t)b[i] == 0xC3) && ((uint8_t)b[i + 1] & 0xC0) != 0x80) mal = 1; CK(!mal && strlen(escrito[0]) < 200, "nombre largo: %s", escrito[0]); }
    CK(montajes > 0, "Montaje tambien");
    CK(g_fin == 3, "SOMA_1253: SOMA PC y SOMA MAC, apagadas antes (%d)", g_fin);
    printf("test_salvo_953: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
