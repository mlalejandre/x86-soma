/* SOMA_460_COMPRESOR: ver arc_gui.h */
#include <stdint.h>
#include <stddef.h>
#include "arc_gui.h"
#include "rueda.h"   /* SOMA_1304_RUEDA */
#include "arc.h"
#include "fb.h"
#include "web_font.h"
#include "gui_font.h"
#include "textfield.h"
#include "clipboard.h"
#include "mem.h"
#include "fs.h"
#include "unidades.h"
#include "thread.h"
#include "idt.h"
#include "selector.h"                     /* SOMA_926_SELECTOR: «Elegir...» junto a cada ruta */

extern int keyboard_ctrl_held(void);
extern int keyboard_shift_held(void);
extern void gui_open_file_manager(const char *folder);
extern void fm_avisa_cambio(const char *carpeta);

#define K_WIN   0x000C111Bu
#define K_BAR   0x00131A27u
#define K_LINE  0x00212B3Bu
#define K_TXT   0x00E5EAF2u
#define K_DIM   0x008592A8u
#define K_FAINT 0x00505B70u
#define K_ACC   0x00F59E0Bu          /* ambar: el color del Compresor */
#define K_SEL   0x00243552u
#define K_RED   0x00F87171u
#define K_OK    0x0034D399u
#define TB_H 46
#define PATH_H 34
#define HEAD_H 26
#define ROW_H 28
#define PIE_H 34

/* ---------------------------------------------------------------- cadenas */
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void put(char *d, uint32_t cap, uint32_t *p, const char *s) { while (s && *s && *p + 1 < cap) d[(*p)++] = *s++; if (cap) d[*p < cap ? *p : cap - 1] = 0; }
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t p = 0; if (!cap) return; d[0] = 0; put(d, cap, &p, s); }
static void putn(char *d, uint32_t cap, uint32_t *p, uint64_t v) { char t[24]; int k = 0; do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 23); while (k && *p + 1 < cap) d[(*p)++] = t[--k]; if (cap) d[*p < cap ? *p : cap - 1] = 0; }
static int empieza(const char *s, const char *pre) { while (*pre) if (*s++ != *pre++) return 0; return 1; }
static char minus(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
static const char *base(const char *r) { const char *b = r; for (const char *p = r; *p; p++) if (*p == '/' && p[1]) b = p + 1; return b; }
static const char *normal(const char *s) { for (;;) { if (s[0] == '.' && s[1] == '/') s += 2; else if (s[0] == '/') s++; else break; } return s; }

/* ---------------------------------------------------------------- estado */
struct fila { const char *nom; uint16_t nlen; uint8_t carpeta, cifrado, tam_no; uint32_t ent; uint64_t tam, comp; uint32_t fecha, n; };
#define SIN_ENT 0xFFFFFFFFu
static int g_init;
static uint32_t g_ver = 1;
static struct arc_abierto *g_a;                /* el comprimido abierto (0 = ninguno) */
static char g_dir[ARC_MAX_NOMBRE + 2];         /* la carpeta de dentro que se ve ("" = la raiz; si no, "a/b/") */
static struct fila *g_f; static uint32_t g_nf;
static uint8_t *g_sel;
static int g_scroll, g_cur = -1, g_ancla = -1;
static uint64_t g_t_clic; static int g_clic_fila = -1;
static char g_msg[480]; static int g_msg_err;
static char g_ult_dest[ARC_RUTA];              /* la ultima carpeta extraida (boton Ver la carpeta) */
static char g_clave[128];
static char g_clave_ruta[ARC_RUTA];               /* SOMA_461: el comprimido para el que vale g_clave (7z con los nombres cifrados) */
/* el trabajo (en un hilo) */
enum { J_NADA = 0, J_ABRIR, J_EXTRAER, J_PROBAR, J_CREAR };
static volatile int g_job;                     /* 0 libre, 1 trabajando, 2 hecho */
static int g_job_tipo, g_job_r, g_job_modo, g_job_nivel, g_job_nf;
static struct arc_prog g_prog;
static char g_job_err[400], g_job_ruta[ARC_RUTA], g_job_dest[ARC_RUTA], g_job_quita[ARC_MAX_NOMBRE + 2];
static uint8_t *g_job_sel;
static char *g_job_fuentes[32];
static struct arc_abierto *g_job_a;
static uint64_t g_job_t0, g_ult_tick;
static int g_tras_abrir;                       /* 1: al abrir, extraer todo en g_pend_dest */
static char g_pend_dest[ARC_RUTA];
static int g_tras_clave;                       /* el trabajo que espera la contrasena */
/* dialogos */
enum { D_NO = 0, D_ABRIR, D_EXTRAER, D_CLAVE, D_CREAR };
static int g_dlg, g_foco, g_ver_clave, g_xmodo, g_cfmt, g_cnivel = 6;
static struct tfield g_tf_ruta, g_tf_dest, g_tf_clave, g_tf_salida, g_tf_fuentes, g_tf_cclave;
static char g_b_ruta[ARC_RUTA], g_b_dest[ARC_RUTA], g_b_clave[128], g_b_salida[ARC_RUTA], g_b_fuentes[4096], g_b_cclave[128];
/* comprimidos que se ven en la pantalla de inicio */
#define NREC 24
static char g_rec[NREC][ARC_RUTA]; static int g_nrec, g_rec_hecho;

static void padre(const char *r, char *o, uint32_t cap) { cpy(o, r, cap); uint32_t n = sl(o); while (n && o[n - 1] != '/') n--; if (n > 1) o[n - 1] = 0; else if (cap > 1) { o[0] = '/'; o[1] = 0; } }
static void msg(const char *a, const char *b, int err) { uint32_t p = 0; g_msg[0] = 0; put(g_msg, sizeof g_msg, &p, a); if (b) put(g_msg, sizeof g_msg, &p, b); g_msg_err = err; ++g_ver; }

void arc_gui_init(void)
{
    if (g_init) return;
    tf_init(&g_tf_ruta, g_b_ruta, sizeof g_b_ruta, 0);
    tf_init(&g_tf_dest, g_b_dest, sizeof g_b_dest, 0);
    tf_init(&g_tf_clave, g_b_clave, sizeof g_b_clave, 0);
    tf_init(&g_tf_salida, g_b_salida, sizeof g_b_salida, 0);
    tf_init(&g_tf_fuentes, g_b_fuentes, sizeof g_b_fuentes, 1);
    tf_init(&g_tf_cclave, g_b_cclave, sizeof g_b_cclave, 0);
    g_init = 1;
}
static uint32_t sel_ver930(void);   /* SOMA_930_GRABADORA: el cuadro de abrir/guardar cuenta en la version */
uint32_t arc_gui_version(void) { return sel_ver930() + g_ver; }
int arc_gui_ocupada(void) { return g_job == 1; }

/* ---------------------------------------------------------------- filas de la carpeta que se ve */
static int cmp_fila(const struct fila *a, const struct fila *b)
{
    if (a->carpeta != b->carpeta) return a->carpeta ? -1 : 1;
    uint32_t n = a->nlen < b->nlen ? a->nlen : b->nlen;
    for (uint32_t i = 0; i < n; i++) {
        char x = minus(a->nom[i]), y = minus(b->nom[i]);
        if (x != y) return (uint8_t)x < (uint8_t)y ? -1 : 1;
    }
    if (a->nlen != b->nlen) return a->nlen < b->nlen ? -1 : 1;
    for (uint32_t i = 0; i < n; i++) if (a->nom[i] != b->nom[i]) return (uint8_t)a->nom[i] < (uint8_t)b->nom[i] ? -1 : 1;
    return 0;
}
static void ordena(struct fila *v, struct fila *t, uint32_t n)
{
    if (n < 2) return;
    uint32_t m = n / 2;
    ordena(v, t, m); ordena(v + m, t, n - m);
    uint32_t i = 0, j = m, k = 0;
    while (i < m && j < n) t[k++] = cmp_fila(&v[j], &v[i]) < 0 ? v[j++] : v[i++];
    while (i < m) t[k++] = v[i++];
    while (j < n) t[k++] = v[j++];
    for (uint32_t q = 0; q < n; q++) v[q] = t[q];
}
static void construye(void)
{
    if (g_f) { kfree(g_f); g_f = 0; }
    if (g_sel) { kfree(g_sel); g_sel = 0; }
    g_nf = 0; g_scroll = 0; g_cur = -1; g_ancla = -1;
    if (!g_a || !g_a->l.n) return;
    const struct arc_lista *l = &g_a->l;
    struct fila *v = (struct fila *)kmalloc(l->n * sizeof *v), *t = (struct fila *)kmalloc(l->n * sizeof *t);
    if (!v || !t) { if (v) kfree(v); if (t) kfree(t); msg("Sin memoria para ver el contenido", 0, 1); return; }
    uint32_t dl = sl(g_dir), n = 0;
    for (uint32_t i = 0; i < l->n; i++) {
        const struct arc_ent *e = &l->e[i];
        const char *nm = normal(arc_nombre(l, i));
        if (!empieza(nm, g_dir)) continue;
        const char *r = nm + dl;
        if (!*r || (r[0] == '.' && !r[1])) continue;
        uint32_t k = 0; while (r[k] && r[k] != '/') k++;
        struct fila *f = &v[n];
        f->nom = r; f->nlen = (uint16_t)(k > 65535 ? 65535 : k); f->cifrado = e->cifrado ? 1 : 0; f->tam_no = (e->extra & ARC_X_TAM_NO) ? 1 : 0; f->fecha = e->fecha;
        if (r[k] == '/' && r[k + 1]) { f->carpeta = 1; f->ent = SIN_ENT; f->tam = e->tam; f->comp = e->comp; f->n = 1; }
        else if (r[k] == '/' || e->tipo == ARC_T_CARPETA) { f->carpeta = 1; f->ent = SIN_ENT; f->tam = 0; f->comp = 0; f->n = 0; }
        else { f->carpeta = 0; f->ent = i; f->tam = e->tam; f->comp = e->comp; f->n = 0; }
        n++;
    }
    ordena(v, t, n);
    uint32_t m = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (m && v[i].carpeta && v[m - 1].carpeta && v[i].nlen == v[m - 1].nlen && cmp_fila(&v[i], &v[m - 1]) == 0) {
            struct fila *a = &v[m - 1];
            a->tam += v[i].tam; a->comp += v[i].comp; a->n += v[i].n; a->cifrado |= v[i].cifrado; a->tam_no |= v[i].tam_no;
            if (v[i].fecha > a->fecha) a->fecha = v[i].fecha;
            continue;
        }
        v[m++] = v[i];
    }
    kfree(t);
    g_f = v; g_nf = m;
    g_sel = (uint8_t *)kmalloc(m + 1);
    if (g_sel) for (uint32_t i = 0; i <= m; i++) g_sel[i] = 0;
    ++g_ver;
}
static void entra(const char *nom, uint32_t nlen)
{
    uint32_t p = sl(g_dir);
    if (p + nlen + 2 > sizeof g_dir) return;
    for (uint32_t i = 0; i < nlen; i++) g_dir[p++] = nom[i];
    g_dir[p++] = '/'; g_dir[p] = 0;
    construye();
}
static void sube(void)
{
    uint32_t p = sl(g_dir);
    if (!p) return;
    p--; while (p && g_dir[p - 1] != '/') p--;
    g_dir[p] = 0;
    construye();
}
static uint32_t n_sel(void) { uint32_t k = 0; if (g_sel) for (uint32_t i = 0; i < g_nf; i++) k += g_sel[i] ? 1 : 0; return k; }

/* ---------------------------------------------------------------- trabajos */
static void hilo(void *arg)
{
    (void)arg;
    int r = 0;
    if (g_job_tipo == J_ABRIR) {
        struct arc_abierto *a = (struct arc_abierto *)kmalloc(sizeof *a);
        if (!a) { r = ARC_E_MEMORIA; cpy(g_job_err, "Sin memoria", sizeof g_job_err); }
        else {
            r = arc_abre_clave(g_job_ruta, a, g_clave[0] ? g_clave : 0, &g_prog, g_job_err, sizeof g_job_err);
            if (r) { arc_cierra(a); kfree(a); } else g_job_a = a;
        }
    } else if (g_job_tipo == J_EXTRAER || g_job_tipo == J_PROBAR) {
        r = arc_extrae(g_a, g_job_sel, g_job_quita[0] ? g_job_quita : 0, g_job_tipo == J_PROBAR ? 0 : g_job_dest, g_clave[0] ? g_clave : 0,
                       g_job_modo, &g_prog, g_job_err, sizeof g_job_err);
    } else if (g_job_tipo == J_CREAR) {
        r = arc_crea(g_job_dest, (const char *const *)g_job_fuentes, g_job_nf, g_job_nivel, g_b_cclave[0] && g_cfmt == 0 ? g_b_cclave : 0,
                     &g_prog, g_job_err, sizeof g_job_err);
    }
    g_job_r = r;
    g_job = 2;
}
static int lanza(int tipo)
{
    if (g_job) return -1;
    for (uint32_t i = 0; i < sizeof g_prog; i++) ((volatile uint8_t *)&g_prog)[i] = 0;
    g_job_err[0] = 0; g_job_r = 0; g_job_tipo = tipo; g_job_t0 = timer_get_uptime_ms();
    g_job = 1;
    msg(tipo == J_ABRIR ? "Leyendo el comprimido..." : tipo == J_EXTRAER ? "Extrayendo..." : tipo == J_PROBAR ? "Probando..." : "Comprimiendo...", 0, 0);
    if (!thread_create("compresor", hilo, 0)) hilo(0);
    return 0;
}
static void libera_fuentes(void) { for (int i = 0; i < 32; i++) if (g_job_fuentes[i]) { kfree(g_job_fuentes[i]); g_job_fuentes[i] = 0; } g_job_nf = 0; }
static int mismo_txt(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static void abre_ruta(const char *ruta)
{
    if (g_job) { msg("Espera a que termine lo que se est\303\241 haciendo", 0, 1); return; }
    if (!mismo_txt(ruta, g_clave_ruta)) { g_clave[0] = 0; cpy(g_clave_ruta, ruta, sizeof g_clave_ruta); }   /* la contrasena es de un comprimido */
    cpy(g_job_ruta, ruta, sizeof g_job_ruta);
    lanza(J_ABRIR);
}
/* prepara la seleccion para extraer: lo elegido en la carpeta que se ve (las carpetas con todo lo que tienen) */
static int prepara_sel(int solo_sel)
{
    if (g_job_sel) { kfree(g_job_sel); g_job_sel = 0; }
    g_job_quita[0] = 0;
    if (!solo_sel || !g_a) return 0;
    const struct arc_lista *l = &g_a->l;
    g_job_sel = (uint8_t *)kmalloc(l->n + 1);
    if (!g_job_sel) return -1;
    for (uint32_t i = 0; i < l->n; i++) g_job_sel[i] = 0;
    uint32_t dl = sl(g_dir);
    char pre[ARC_MAX_NOMBRE + 4];
    for (uint32_t k = 0; k < g_nf; k++) {
        if (!g_sel || !g_sel[k]) continue;
        struct fila *f = &g_f[k];
        if (!f->carpeta) { g_job_sel[f->ent] = 1; continue; }
        uint32_t p = 0; pre[0] = 0;
        put(pre, sizeof pre, &p, g_dir);
        for (uint32_t i = 0; i < f->nlen && p + 2 < sizeof pre; i++) pre[p++] = f->nom[i];
        pre[p++] = '/'; pre[p] = 0;
        uint32_t pl = p;
        for (uint32_t i = 0; i < l->n; i++) {
            const char *nm = normal(arc_nombre(l, i));
            if (empieza(nm, pre) || (sl(nm) == pl - 1 && empieza(pre, nm))) g_job_sel[i] = 1;
        }
    }
    cpy(g_job_quita, g_dir, sizeof g_job_quita);
    (void)dl;
    return 0;
}
static void extrae(int solo_sel, const char *dest, int modo)
{
    if (!g_a || g_job) return;
    if (prepara_sel(solo_sel)) { msg("Sin memoria", 0, 1); return; }
    cpy(g_job_dest, dest, sizeof g_job_dest);
    g_job_modo = modo;
    lanza(J_EXTRAER);
}
static void abre_dlg_clave(int tras)
{
    g_dlg = D_CLAVE; g_foco = 0; g_tras_clave = tras; g_ver_clave = 0;
    tf_set(&g_tf_clave, "");
    ++g_ver;
}
static void termina_job(void)
{
    int r = g_job_r, tipo = g_job_tipo;
    char tam[32], extra[96]; uint32_t q = 0; extra[0] = 0;
    put(extra, sizeof extra, &q, " ("); putn(extra, sizeof extra, &q, g_prog.ok); put(extra, sizeof extra, &q, g_prog.ok == 1 ? " elemento" : " elementos");
    if (g_prog.mal) { put(extra, sizeof extra, &q, ", "); putn(extra, sizeof extra, &q, g_prog.mal); put(extra, sizeof extra, &q, " con error"); }
    if (g_prog.saltados) { put(extra, sizeof extra, &q, ", "); putn(extra, sizeof extra, &q, g_prog.saltados); put(extra, sizeof extra, &q, " saltados"); }
    put(extra, sizeof extra, &q, ")");
    g_job = 0;
    if (tipo == J_ABRIR) {
        if (r == ARC_E_CLAVE) { abre_dlg_clave(J_ABRIR); msg(g_job_err[0] ? g_job_err : "Los nombres est\xC3\xA1n cifrados: hace falta la contrase\xC3\xB1" "a", 0, 1); return; }
        if (r) { msg(g_job_err[0] ? g_job_err : arc_error(r), 0, 1); g_tras_abrir = 0; return; }
        if (g_a) { arc_cierra(g_a); kfree(g_a); }
        g_a = g_job_a; g_job_a = 0; g_dir[0] = 0;
        construye();
        char t1[32], t2[32]; arc_tam_txt(g_a->l.total_tam, t1, sizeof t1); arc_tam_txt(g_a->tam, t2, sizeof t2);
        uint32_t p = 0; g_msg[0] = 0;
        putn(g_msg, sizeof g_msg, &p, g_a->l.n); put(g_msg, sizeof g_msg, &p, g_a->l.n == 1 ? " elemento, " : " elementos, ");
        int sin_tam = 0; for (uint32_t i = 0; i < g_a->l.n; i++) if (g_a->l.e[i].extra & ARC_X_TAM_NO) sin_tam = 1;
        if (sin_tam) put(g_msg, sizeof g_msg, &p, "el tama\xC3\xB1o sin comprimir no se sabe hasta extraerlo; el comprimido ocupa ");
        else { put(g_msg, sizeof g_msg, &p, t1); put(g_msg, sizeof g_msg, &p, " sin comprimir en "); }
        put(g_msg, sizeof g_msg, &p, t2);
        if (g_a->l.cifradas) put(g_msg, sizeof g_msg, &p, " \xC2\xB7 con contrase\xC3\xB1" "a");
        if (g_a->l.raras) put(g_msg, sizeof g_msg, &p, " \xC2\xB7 hay archivos con un m\xC3\xA9todo que no se sabe leer");
        g_msg_err = 0;
        if (g_tras_abrir) { g_tras_abrir = 0; if (!g_pend_dest[0]) arc_destino_para(g_a, g_pend_dest, sizeof g_pend_dest); extrae(0, g_pend_dest, ARC_X_RENOMBRA); }
        return;
    }
    if (tipo == J_EXTRAER || tipo == J_PROBAR) {
        if (r == ARC_E_CLAVE) { abre_dlg_clave(tipo); msg(g_job_err[0] ? g_job_err : "Hace falta la contrase\xC3\xB1" "a", 0, 1); return; }
        if (r == ARC_E_CANCELA) { msg("Cancelado", tipo == J_EXTRAER ? " (lo que se estaba escribiendo se ha borrado)" : 0, 1); return; }
        if (tipo == J_EXTRAER) fm_avisa_cambio("");
        if (r) { msg(g_job_err[0] ? g_job_err : arc_error(r), g_prog.ok || g_prog.mal ? extra : 0, 1); if (tipo == J_EXTRAER && g_prog.ok) cpy(g_ult_dest, g_job_dest, sizeof g_ult_dest); return; }
        if (tipo == J_PROBAR) { msg("Todo est\xC3\xA1 bien: se puede descomprimir sin errores", extra, 0); return; }
        cpy(g_ult_dest, g_job_dest, sizeof g_ult_dest);
        uint32_t p = 0; g_msg[0] = 0;
        put(g_msg, sizeof g_msg, &p, "Extra\xC3\xAD" "do en "); put(g_msg, sizeof g_msg, &p, g_job_dest); put(g_msg, sizeof g_msg, &p, extra);
        g_msg_err = 0; ++g_ver;
        return;
    }
    if (tipo == J_CREAR) {
        if (r) { msg(g_job_err[0] ? g_job_err : arc_error(r), 0, 1); libera_fuentes(); return; }
        arc_tam_txt(g_prog.total, tam, sizeof tam);
        char ruta[ARC_RUTA]; cpy(ruta, g_job_dest, sizeof ruta);
        libera_fuentes();
        padre(ruta, g_ult_dest, sizeof g_ult_dest);
        fm_avisa_cambio("");
        g_clave[0] = 0; cpy(g_clave_ruta, ruta, sizeof g_clave_ruta);
        cpy(g_job_ruta, ruta, sizeof g_job_ruta);
        lanza(J_ABRIR);                              /* se ve lo que se ha creado */
        uint32_t p = 0; g_msg[0] = 0;
        put(g_msg, sizeof g_msg, &p, "Creado "); put(g_msg, sizeof g_msg, &p, ruta); put(g_msg, sizeof g_msg, &p, extra);
        g_msg_err = 0;
        return;
    }
}
int arc_gui_tick(void)
{
    if (!g_init) return 0;
    if (g_job == 2) { termina_job(); ++g_ver; return 1; }
    if (g_job == 1) {
        uint64_t t = timer_get_uptime_ms();
        if (t - g_ult_tick >= 250) { g_ult_tick = t; ++g_ver; return 1; }
    }
    return 0;
}

/* ---------------------------------------------------------------- comprimidos de la pantalla de inicio */
static void busca_recientes(void)
{
    if (g_rec_hecho) return;
    g_rec_hecho = 1; g_nrec = 0;
    static const char *const dirs[] = { "/usuario/Descargas", "/usuario/Documentos", "/usuario", 0 };
    struct exfat_dirent *d = (struct exfat_dirent *)kmalloc(64 * sizeof *d);
    if (!d) return;
    for (int k = 0; dirs[k] && g_nrec < NREC; k++) {
        int tot = 0, n = unid_listar(dirs[k], d, 64, &tot);
        for (int i = 0; i < n && g_nrec < NREC; i++) {
            if (d[i].is_dir || !arc_es_comprimido(d[i].name)) continue;
            uint32_t p = 0; g_rec[g_nrec][0] = 0;
            put(g_rec[g_nrec], ARC_RUTA, &p, dirs[k]); put(g_rec[g_nrec], ARC_RUTA, &p, "/"); put(g_rec[g_nrec], ARC_RUTA, &p, d[i].name);
            g_nrec++;
        }
    }
    kfree(d);
}

/* ---------------------------------------------------------------- dibujo */
struct hit { int x, y, w, h, tipo, val; };
enum { H_BOTON = 1, H_FILA, H_MIGA, H_REC, H_CAMPO, H_OPCION };
#define MAXH 200
static struct hit g_hit[MAXH]; static int g_nhit;
static void hit(int x, int y, int w, int h, int tipo, int val) { if (g_nhit < MAXH) { struct hit *t = &g_hit[g_nhit++]; t->x = x; t->y = y; t->w = w; t->h = h; t->tipo = tipo; t->val = val; } }
static int g_wf = -1;
static int has_wf(void) { if (g_wf < 0) g_wf = wf_init() ? 1 : 0; return g_wf; }
static int twn(const char *s, uint32_t n, int px, int fl) { return has_wf() ? wf_width(s, n, px, fl) : (int)n * 8; }
static int tw(const char *s, int px, int fl) { return twn(s, sl(s), px, fl); }
static void txn(int x, int top, int h, const char *s, uint32_t n, int px, uint32_t col, int fl)
{
    if (!n) return;
    if (has_wf()) { int p = wf_ui_px(px); wf_draw(x, top + (h + (p * 72) / 100) / 2, s, n, px, col, fl, 255); return; }
    char b[256]; uint32_t k = n < 255 ? n : 255; for (uint32_t i = 0; i < k; i++) b[i] = s[i]; b[k] = 0;
    font_draw_string((uint32_t)(x < 0 ? 0 : x), (uint32_t)(top + (h - 10) / 2 < 0 ? 0 : top + (h - 10) / 2), b, col, 1);
}
static void tx(int x, int top, int h, const char *s, int px, uint32_t col, int fl) { txn(x, top, h, s, sl(s), px, col, fl); }
/* texto cortado con "..." si no cabe en maxw */
static void txc(int x, int top, int h, const char *s, uint32_t n, int maxw, int px, uint32_t col, int fl)
{
    if (twn(s, n, px, fl) <= maxw) { txn(x, top, h, s, n, px, col, fl); return; }
    int pw = tw("\xE2\x80\xA6", px, fl);
    uint32_t lo = 0, hi = n;
    while (lo < hi) { uint32_t m = (lo + hi + 1) / 2; if (twn(s, m, px, fl) + pw <= maxw) lo = m; else hi = m - 1; }
    while (lo && ((uint8_t)s[lo] & 0xC0u) == 0x80u) lo--;
    txn(x, top, h, s, lo, px, col, fl);
    tx(x + twn(s, lo, px, fl), top, h, "\xE2\x80\xA6", px, col, fl);
}
static void rect(int x, int y, int w, int h, uint32_t c) { if (w > 0 && h > 0) { if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; } if (w > 0 && h > 0) fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, c); } }
static int boton(int x, int y, int w, const char *t, int estilo, int activo, int val)
{
    if (!w) w = tw(t, 13, 0) + 22;
    uint32_t fondo = !activo ? 0xFF111827u : estilo == 1 ? 0xFF4A3510u : 0xFF151E2Eu;
    fb_fill_rrect_aa(x, y, w, 30, 7, fondo);
    tx(x + (w - tw(t, 13, 0)) / 2, y, 30, t, 13, !activo ? K_FAINT : estilo == 1 ? K_ACC : K_TXT, 0);
    if (activo) hit(x, y, w, 30, H_BOTON, val);
    return w;
}
static void icono_carpeta(int x, int y) { rect(x, y + 3, 8, 3, 0x00D9A441u); rect(x, y + 5, 18, 12, 0x00F2C45Au); }
static void icono_archivo(int x, int y) { rect(x + 2, y, 12, 17, 0x00A9B7CCu); rect(x + 10, y, 4, 4, K_WIN); rect(x + 4, y + 7, 8, 1, 0x006B7A90u); rect(x + 4, y + 10, 8, 1, 0x006B7A90u); rect(x + 4, y + 13, 6, 1, 0x006B7A90u); }
static void icono_candado(int x, int y) { rect(x + 1, y, 6, 2, K_ACC); rect(x, y + 1, 2, 5, K_ACC); rect(x + 6, y + 1, 2, 5, K_ACC); rect(x - 1, y + 5, 10, 7, K_ACC); }
static void icono_caja(int x, int y, int s)
{
    rect(x, y + s / 4, s, s * 3 / 4, 0x00B7791Fu); rect(x, y + s / 4, s, s / 6, 0x00D69E2Eu);
    rect(x + s / 2 - s / 12, y + s / 4, s / 6, s * 3 / 4, 0x00F6E05Eu);
}
static void fecha_txt(uint32_t dos, char *o, uint32_t cap)
{
    uint32_t p = 0; o[0] = 0;
    if (!dos || dos == 0x00210000u) return;             /* sin fecha (o 01/01/1980 00:00, lo que queda de un 0) */
    uint32_t d = (dos >> 16) & 31, m = (dos >> 21) & 15, a = 1980 + (dos >> 25), h = (dos >> 11) & 31, mi = (dos >> 5) & 63;
    if (d < 10) put(o, cap, &p, "0");
    putn(o, cap, &p, d); put(o, cap, &p, "/");
    if (m < 10) put(o, cap, &p, "0");
    putn(o, cap, &p, m); put(o, cap, &p, "/"); putn(o, cap, &p, a); put(o, cap, &p, " ");
    if (h < 10) put(o, cap, &p, "0");
    putn(o, cap, &p, h); put(o, cap, &p, ":");
    if (mi < 10) put(o, cap, &p, "0");
    putn(o, cap, &p, mi);
}

enum { A_ABRIR = 1, A_EXT_TODO, A_EXT_SEL, A_PROBAR, A_NUEVO, A_SUBIR, A_CANCELA_JOB, A_VER_CARPETA, A_CERRAR_ARC,
       A_DLG_OK, A_DLG_NO, A_MOSTRAR, A_XMODO0, A_XMODO1, A_XMODO2, A_FMT0, A_FMT1, A_FMT2, A_FMT3, A_NIV0, A_NIV1, A_NIV6, A_NIV9,
       A_EL_RUTA, A_EL_DEST, A_EL_SALIDA, A_EL_FARCH, A_EL_FCARP };   /* SOMA_926_SELECTOR */

static int g_list_y, g_list_h, g_vis;
static void pinta_lista(int x, int y, int w, int h)
{
    int cw_tam = 110, cw_comp = 110, cw_fecha = 140;
    int compacto = w < 640;
    if (compacto) { cw_comp = 0; cw_fecha = 0; }
    if (g_a && g_a->formato != ARC_ZIP && g_a->formato != ARC_7Z && g_a->formato != ARC_RAR) { cw_tam += cw_comp; cw_comp = 0; }   /* SOMA_462_RAR: RAR tambien lo sabe */   /* TAR, GZ, XZ...: no se sabe lo comprimido de cada uno */
    int xn = x + 14, xt = x + w - 14 - cw_fecha - cw_comp - cw_tam, xc = xt + cw_tam, xf = xc + cw_comp;
    rect(x, y, w, HEAD_H, K_BAR);
    tx(xn + 26, y, HEAD_H, "Nombre", 12, K_DIM, 0);
    tx(xt + cw_tam - 10 - tw("Tama\xC3\xB1o", 12, 0), y, HEAD_H, "Tama\xC3\xB1o", 12, K_DIM, 0);
    if (cw_comp) tx(xc + cw_comp - 10 - tw("Comprimido", 12, 0), y, HEAD_H, "Comprimido", 12, K_DIM, 0);
    if (cw_fecha) tx(xf + 12, y, HEAD_H, "Fecha", 12, K_DIM, 0);
    int ly = y + HEAD_H;
    g_list_y = ly; g_list_h = h - HEAD_H; g_vis = g_list_h / ROW_H;
    if (g_vis < 1) g_vis = 1;
    if (g_scroll > (int)g_nf - g_vis) g_scroll = (int)g_nf - g_vis;
    if (g_scroll < 0) g_scroll = 0;
    if (!g_nf) { tx(x + 20, ly + 10, 30, g_a && g_a->l.n ? "Esta carpeta est\xC3\xA1 vac\xC3\xAD" "a" : "El comprimido est\xC3\xA1 vac\xC3\xAD" "o", 13, K_DIM, 0); return; }
    fb_set_clip(x, ly, w, g_list_h);
    for (int i = 0; i < g_vis + 1 && g_scroll + i < (int)g_nf; i++) {
        int k = g_scroll + i, ry = ly + i * ROW_H;
        const struct fila *f = &g_f[k];
        if (g_sel && g_sel[k]) rect(x + 4, ry + 1, w - 8, ROW_H - 2, K_SEL);
        else if (k == g_cur) rect(x + 4, ry + 1, w - 8, ROW_H - 2, 0x00182233u);
        if (f->carpeta) icono_carpeta(xn, ry + 5); else icono_archivo(xn, ry + 5);
        int nx = xn + 26, maxn = xt - nx - 12 - (f->cifrado ? 16 : 0);
        txc(nx, ry, ROW_H, f->nom, f->nlen, maxn, 13, K_TXT, 0);
        int fin = nx + (twn(f->nom, f->nlen, 13, 0) < maxn ? twn(f->nom, f->nlen, 13, 0) : maxn);
        char t[40];
        if (f->carpeta && f->n) {                       /* cuantos archivos lleva, en gris detras del nombre */
            uint32_t p = 0; t[0] = 0; put(t, sizeof t, &p, "("); putn(t, sizeof t, &p, f->n); put(t, sizeof t, &p, ")");
            if (fin + 8 + tw(t, 12, 0) < xt - 8) { tx(fin + 8, ry, ROW_H, t, 12, K_FAINT, 0); fin += 8 + tw(t, 12, 0); }
        }
        if (f->cifrado) icono_candado(fin + 8, ry + 8);
        t[0] = 0;
        if (f->tam_no && !f->tam) cpy(t, "\xE2\x80\x94", sizeof t);          /* un .bz2 o un .zst sin tamano: no se sabe hasta sacarlo */
        else if (!f->carpeta || f->n) arc_tam_txt(f->tam, t, sizeof t);
        tx(xt + cw_tam - 10 - tw(t, 12, 0), ry, ROW_H, t, 12, K_DIM, 0);
        if (cw_comp && (!f->carpeta || f->n)) { arc_tam_txt(f->comp, t, sizeof t); tx(xc + cw_comp - 10 - tw(t, 12, 0), ry, ROW_H, t, 12, K_DIM, 0); }
        if (cw_fecha) { fecha_txt(f->fecha, t, sizeof t); tx(xf + 12, ry, ROW_H, t, 12, K_DIM, 0); }
        hit(x + 4, ry, w - 8, ROW_H, H_FILA, k);
    }
    fb_reset_clip();
    if ((int)g_nf > g_vis) {                         /* barra de desplazamiento */
        int bh = g_list_h * g_vis / (int)g_nf; if (bh < 24) bh = 24;
        int by = ly + (g_list_h - bh) * g_scroll / ((int)g_nf - g_vis);
        rect(x + w - 6, by, 4, bh, 0x00334155u);
    }
}
static void pinta_migas(int x, int y, int w)
{
    rect(x, y, w, PATH_H, 0x00101622u);
    int px = x + 12;
    icono_caja(px, y + 8, 18); px += 26;
    const char *nombre = base(g_a->ruta);
    int nw = tw(nombre, 13, 1);
    if (nw > w / 3) nw = w / 3;
    txc(px, y, PATH_H, nombre, sl(nombre), nw, 13, g_dir[0] ? K_DIM : K_TXT, 1);
    hit(px, y, nw, PATH_H, H_MIGA, 0);
    px += nw + 6;
    uint32_t a = 0, n = sl(g_dir); int seg = 1;
    while (a < n && px < x + w - 120) {
        uint32_t b = a; while (b < n && g_dir[b] != '/') b++;
        tx(px, y, PATH_H, "\xE2\x80\xBA", 14, K_FAINT, 0); px += 14;
        int sw = twn(g_dir + a, b - a, 13, 0); if (sw > 220) sw = 220;
        txc(px, y, PATH_H, g_dir + a, b - a, sw, 13, b + 1 >= n ? K_TXT : K_DIM, 0);
        hit(px, y, sw, PATH_H, H_MIGA, seg++);
        px += sw + 6; a = b + 1;
    }
    if (g_dir[0]) boton(x + w - 90, y + 2, 80, "Subir", 0, 1, A_SUBIR);
}
static void pinta_inicio(int x, int y, int w, int h)
{
    busca_recientes();
    int cx = x + w / 2;
    icono_caja(cx - 28, y + 24, 56);
    const char *t1 = "Compresor";
    tx(cx - tw(t1, 22, 1) / 2, y + 90, 34, t1, 22, K_TXT, 1);
    const char *t2 = "ZIP, RAR, 7Z, TAR, GZ, XZ, BZ2 y ZST: ver lo que hay dentro y extraer; crear ZIP, TAR y TAR.GZ";
    tx(cx - tw(t2, 13, 0) / 2, y + 124, 24, t2, 13, K_DIM, 0);
    int bw = 210;
    boton(cx - bw - 8, y + 160, bw, "Abrir un comprimido", 1, !g_job, A_ABRIR);
    boton(cx + 8, y + 160, bw, "Crear un comprimido", 0, !g_job, A_NUEVO);
    int ry = y + 214;
    if (g_nrec) {
        tx(x + 30, ry, 24, "En Mi unidad:", 12, K_DIM, 0); ry += 26;
        for (int i = 0; i < g_nrec && ry + 26 < y + h; i++) {
            rect(x + 26, ry, w - 52, 24, 0x00111827u);
            icono_caja(x + 34, ry + 4, 16);
            const char *r = g_rec[i] + 9;                 /* sin "/usuario/" */
            txc(x + 58, ry, 24, r, sl(r), w - 100, 13, K_TXT, 0);
            hit(x + 26, ry, w - 52, 24, H_REC, i);
            ry += 28;
        }
    } else tx(cx - tw("Tambi\xC3\xA9n desde el gestor de archivos: doble clic en un comprimido o clic derecho > Comprimir", 12, 0) / 2, ry, 24,
              "Tambi\xC3\xA9n desde el gestor de archivos: doble clic en un comprimido o clic derecho > Comprimir", 12, K_DIM, 0);
}
static void campo_clave(struct tfield *t, int x, int y, int w, int focused, const char *ph)
{
    if (g_ver_clave) { tf_render(t, x, y, w, 34, focused, ph, K_TXT); hit(x, y, w, 34, H_CAMPO, (int)(t == &g_tf_clave ? 10 : 11)); return; }
    fb_fill_rrect_aa(x, y, w, 34, 6, focused ? 0xFF1B2638u : 0xFF141B28u);
    uint32_t n = 0; for (const char *s = t->buf; *s; s++) if (((uint8_t)*s & 0xC0u) != 0x80u) n++;
    char pts[200]; uint32_t p = 0; pts[0] = 0;
    for (uint32_t i = 0; i < n && i < 60; i++) put(pts, sizeof pts, &p, "\xE2\x80\xA2");
    if (n) tx(x + 10, y, 34, pts, 13, K_TXT, 0); else tx(x + 10, y, 34, ph, 13, K_FAINT, 0);
    if (focused) rect(x + 12 + (n ? tw(pts, 13, 0) : 0), y + 8, 2, 18, K_ACC);
    hit(x, y, w, 34, H_CAMPO, (int)(t == &g_tf_clave ? 10 : 11));
}
static void panel(int x, int y, int w, int h, const char *titulo)
{
    fb_fill_rrect_aa(x - 1, y - 1, w + 2, h + 2, 12, 0xFF2A3446u);
    fb_fill_rrect_aa(x, y, w, h, 12, 0xFF0F1521u);
    tx(x + 20, y + 10, 30, titulo, 15, K_TXT, 1);
}
/* SOMA_926_SELECTOR: «Elegir...» abre el cuadro comun y lo elegido va al campo (abrir: se abre ya) */
static struct selector g_selec; static int g_sel_para, g_smx, g_smy;
static uint32_t sel_ver930(void) { return selector_activo(&g_selec) ? selector_gen() * 31u + 1u : 0u; }   /* SOMA_930 */
static void pon_ext_salida(void);
static const char *ext_fmt_sel(void) { static const char *const E[4] = { "zip,tgz,gz,tar", "gz,tgz,zip,tar", "tar,zip,tgz,gz", "gz,zip,tgz,tar" }; return E[g_cfmt & 3]; }
static void sel_abre_arc(int a)
{
    char c[SEL_RUTA_MAX]; const char *b; uint32_t n;
    g_sel_para = a;
    switch (a) {
    case A_EL_RUTA: cpy(c, g_b_ruta[0] == '/' ? g_b_ruta : "/usuario/Descargas", sizeof c);
        n = sl(c); if (n > 1 && c[n - 1] == '/') c[n - 1] = 0; else if (g_b_ruta[0] == '/') sel_sube(c);   /* una carpeta («.../») o un archivo */
        selector_abre(&g_selec, SEL_ABRIR, "Abrir un comprimido", c, 0, "zip,rar,7z,tar,gz,tgz,xz,txz,bz2,tbz,tbz2,zst,tzst,cbz,cbr,jar,epub"); break;
    case A_EL_DEST: cpy(c, g_b_dest[0] == '/' ? g_b_dest : "/usuario/Descargas", sizeof c);
        selector_abre(&g_selec, SEL_CARPETA, "Extraer en la carpeta", c, 0, 0); break;
    case A_EL_SALIDA: cpy(c, g_b_salida[0] == '/' ? g_b_salida : "/usuario/Documentos/comprimido.zip", sizeof c);
        b = c; for (const char *q = c; *q; q++) if (*q == '/') b = q + 1;
        { char nb[SEL_NOMBRE_MAX]; cpy(nb, b, sizeof nb); sel_sube(c);
          selector_abre(&g_selec, SEL_GUARDAR, "Guardar el comprimido como", c, nb, ext_fmt_sel()); } break;
    case A_EL_FARCH: selector_abre(&g_selec, SEL_ABRIR, "A\xC3\xB1" "adir un archivo", "/usuario/Documentos", 0, 0); break;
    case A_EL_FCARP: selector_abre(&g_selec, SEL_CARPETA, "A\xC3\xB1" "adir una carpeta", "/usuario", 0, 0); break;
    default: return;
    }
    ++g_ver;
}
static void dlg_ok(void);
static int sel_fin_arc(int res)
{
    if (res != SEL_LISTO) return 1;
    const char *r = selector_ruta(&g_selec);
    switch (g_sel_para) {
    case A_EL_RUTA: tf_set(&g_tf_ruta, r); dlg_ok(); break;
    case A_EL_DEST: tf_set(&g_tf_dest, r); break;
    case A_EL_SALIDA: tf_set(&g_tf_salida, r); pon_ext_salida(); break;   /* con la extension de su formato (.tar.gz...) */
    case A_EL_FARCH: case A_EL_FCARP: {                           /* una linea mas en «Que comprimir» */
        char t[sizeof g_b_fuentes]; cpy(t, g_b_fuentes, sizeof t);
        uint32_t n = sl(t); while (n && (t[n - 1] == '\n' || t[n - 1] == ' ')) t[--n] = 0;
        if (n) put(t, sizeof t, &n, "\n");
        put(t, sizeof t, &n, r);
        tf_set(&g_tf_fuentes, t); g_foco = 1; break;
    }
    default: break;
    }
    ++g_ver;
    return 1;
}
static void pinta_dialogo(int x, int y, int w, int h, int focused)
{
    fb_fill_rrect_aa(x, y, w, h, 0, 0xC8060910u);                /* lo de detras, oscurecido */
    int pw = w - 80 < 620 ? w - 80 : 620, px = x + (w - pw) / 2;
    if (g_dlg == D_ABRIR) {
        int ph = 150, py = y + (h - ph) / 2;
        panel(px, py, pw, ph, "Abrir un comprimido");
        tx(px + 20, py + 44, 22, "Ruta del archivo (ZIP, RAR, 7Z, TAR, GZ, XZ, BZ2, ZST...):", 12, K_DIM, 0);
        tf_render(&g_tf_ruta, px + 20, py + 68, pw - 40 - 108, 34, focused && g_foco == 0, "/usuario/Descargas/archivo.zip", K_TXT);
        hit(px + 20, py + 68, pw - 40 - 108, 34, H_CAMPO, 0);
        boton(px + pw - 20 - 100, py + 70, 100, "Elegir\xE2\x80\xA6", 0, 1, A_EL_RUTA);   /* SOMA_926_SELECTOR */
        boton(px + pw - 220, py + ph - 42, 100, "Abrir", 1, 1, A_DLG_OK);
        boton(px + pw - 112, py + ph - 42, 92, "Cancelar", 0, 1, A_DLG_NO);
    } else if (g_dlg == D_EXTRAER) {
        int ph = 210, py = y + (h - ph) / 2;
        uint32_t ns = n_sel();
        char t[96]; uint32_t q = 0; t[0] = 0;
        if (ns) { put(t, sizeof t, &q, "Extraer "); putn(t, sizeof t, &q, ns); put(t, sizeof t, &q, ns == 1 ? " elemento elegido" : " elementos elegidos"); }
        else put(t, sizeof t, &q, "Extraer todo");
        panel(px, py, pw, ph, t);
        tx(px + 20, py + 44, 22, "En la carpeta (se crea si no existe):", 12, K_DIM, 0);
        tf_render(&g_tf_dest, px + 20, py + 68, pw - 40 - 108, 34, focused && g_foco == 0, "/usuario/Descargas", K_TXT);
        hit(px + 20, py + 68, pw - 40 - 108, 34, H_CAMPO, 0);
        boton(px + pw - 20 - 100, py + 70, 100, "Elegir\xE2\x80\xA6", 0, 1, A_EL_DEST);   /* SOMA_926_SELECTOR */
        tx(px + 20, py + 112, 30, "Si ya existe:", 12, K_DIM, 0);
        int bx = px + 20 + tw("Si ya existe:", 12, 0) + 12;
        bx += boton(bx, py + 112, 0, "Guardar los dos", g_xmodo == 0, 1, A_XMODO0) + 6;
        bx += boton(bx, py + 112, 0, "Reemplazar", g_xmodo == 1, 1, A_XMODO1) + 6;
        boton(bx, py + 112, 0, "Saltar", g_xmodo == 2, 1, A_XMODO2);
        boton(px + pw - 230, py + ph - 42, 110, "Extraer", 1, 1, A_DLG_OK);
        boton(px + pw - 112, py + ph - 42, 92, "Cancelar", 0, 1, A_DLG_NO);
    } else if (g_dlg == D_CLAVE) {
        int ph = 170, py = y + (h - ph) / 2;
        panel(px, py, pw, ph, "Este comprimido tiene contrase\xC3\xB1" "a");
        tx(px + 20, py + 44, 22, g_msg_err && g_msg[0] ? g_msg : "Escr\xC3\xAD" "bela para seguir:", 12, g_msg_err ? K_RED : K_DIM, 0);
        campo_clave(&g_tf_clave, px + 20, py + 68, pw - 140, focused, "Contrase\xC3\xB1" "a");
        boton(px + pw - 110, py + 70, 90, g_ver_clave ? "Ocultar" : "Mostrar", 0, 1, A_MOSTRAR);
        boton(px + pw - 220, py + ph - 42, 100, "Aceptar", 1, 1, A_DLG_OK);
        boton(px + pw - 112, py + ph - 42, 92, "Cancelar", 0, 1, A_DLG_NO);
    } else if (g_dlg == D_CREAR) {
        int ph = 380, py = y + (h - ph) / 2; if (py < y + 4) py = y + 4;
        panel(px, py, pw, ph, "Crear un comprimido");
        tx(px + 20, py + 42, 22, "Qu\xC3\xA9 comprimir (una ruta por l\xC3\xAD" "nea):", 12, K_DIM, 0);
        {   int b2 = px + pw - 20 - 124, b1 = b2 - 6 - 124;          /* SOMA_926_SELECTOR */
            boton(b1, py + 34, 124, "A\xC3\xB1" "adir archivo\xE2\x80\xA6", 0, 1, A_EL_FARCH);
            boton(b2, py + 34, 124, "A\xC3\xB1" "adir carpeta\xE2\x80\xA6", 0, 1, A_EL_FCARP); }
        tf_render(&g_tf_fuentes, px + 20, py + 64, pw - 40, 76, focused && g_foco == 1, "/usuario/Documentos", K_TXT);
        hit(px + 20, py + 64, pw - 40, 76, H_CAMPO, 1);
        tx(px + 20, py + 146, 22, "Guardar como:", 12, K_DIM, 0);
        tf_render(&g_tf_salida, px + 20, py + 168, pw - 40 - 108, 34, focused && g_foco == 0, "/usuario/Documentos.zip", K_TXT);
        hit(px + 20, py + 168, pw - 40 - 108, 34, H_CAMPO, 0);
        boton(px + pw - 20 - 100, py + 170, 100, "Elegir\xE2\x80\xA6", 0, 1, A_EL_SALIDA);   /* SOMA_926_SELECTOR */
        int bx = px + 20; int fy = py + 212;
        tx(bx, fy, 30, "Formato:", 12, K_DIM, 0); bx += tw("Formato:", 12, 0) + 10;
        bx += boton(bx, fy, 0, "ZIP", g_cfmt == 0, 1, A_FMT0) + 6;
        bx += boton(bx, fy, 0, "TAR.GZ", g_cfmt == 1, 1, A_FMT1) + 6;
        bx += boton(bx, fy, 0, "TAR", g_cfmt == 2, 1, A_FMT2) + 6;
        boton(bx, fy, 0, "GZ", g_cfmt == 3, 1, A_FMT3);
        bx = px + 20; fy += 40;
        tx(bx, fy, 30, "Compresi\xC3\xB3n:", 12, K_DIM, 0); bx += tw("Compresi\xC3\xB3n:", 12, 0) + 10;
        int tar = g_cfmt == 2;
        bx += boton(bx, fy, 0, "Sin comprimir", !tar && g_cnivel == 0, !tar && g_cfmt == 0, A_NIV0) + 6;
        bx += boton(bx, fy, 0, "R\xC3\xA1pida", !tar && g_cnivel == 1, !tar, A_NIV1) + 6;
        bx += boton(bx, fy, 0, "Normal", !tar && g_cnivel == 6, !tar, A_NIV6) + 6;
        boton(bx, fy, 0, "M\xC3\xA1xima", !tar && g_cnivel == 9, !tar, A_NIV9);
        fy += 42;
        if (g_cfmt == 0) {
            tx(px + 20, fy, 34, "Contrase\xC3\xB1" "a (opcional, AES-256):", 12, K_DIM, 0);
            int cx = px + 30 + tw("Contrase\xC3\xB1" "a (opcional, AES-256):", 12, 0);
            {
                struct tfield *t = &g_tf_cclave;
                if (g_ver_clave) { tf_render(t, cx, fy, px + pw - 120 - cx, 34, focused && g_foco == 2, "sin contrase\xC3\xB1" "a", K_TXT); hit(cx, fy, px + pw - 120 - cx, 34, H_CAMPO, 2); }
                else {
                    fb_fill_rrect_aa(cx, fy, px + pw - 120 - cx, 34, 6, focused && g_foco == 2 ? 0xFF1B2638u : 0xFF141B28u);
                    uint32_t n = 0; for (const char *s = t->buf; *s; s++) if (((uint8_t)*s & 0xC0u) != 0x80u) n++;
                    char pts[200]; uint32_t q = 0; pts[0] = 0; for (uint32_t i = 0; i < n && i < 60; i++) put(pts, sizeof pts, &q, "\xE2\x80\xA2");
                    if (n) tx(cx + 10, fy, 34, pts, 13, K_TXT, 0); else tx(cx + 10, fy, 34, "sin contrase\xC3\xB1" "a", 13, K_FAINT, 0);
                    if (focused && g_foco == 2) rect(cx + 12 + (n ? tw(pts, 13, 0) : 0), fy + 8, 2, 18, K_ACC);
                    hit(cx, fy, px + pw - 120 - cx, 34, H_CAMPO, 2);
                }
            }
            boton(px + pw - 110, fy + 2, 90, g_ver_clave ? "Ocultar" : "Mostrar", 0, 1, A_MOSTRAR);
        } else tx(px + 20, fy, 34, g_cfmt == 3 ? "GZ comprime un solo archivo. Sin contrase\xC3\xB1" "a (solo en ZIP)." : "Sin contrase\xC3\xB1" "a (solo en ZIP).", 12, K_FAINT, 0);
        boton(px + pw - 220, py + ph - 42, 100, "Crear", 1, 1, A_DLG_OK);
        boton(px + pw - 112, py + ph - 42, 92, "Cancelar", 0, 1, A_DLG_NO);
    }
}
static void pinta_pie(int x, int y, int w)
{
    rect(x, y, w, PIE_H, K_BAR);
    if (g_job == 1) {
        uint64_t tot = g_prog.total, he = g_prog.hecho;
        int pct = tot ? (int)(he * 100 / tot) : 0; if (pct > 100) pct = 100;
        int bw = w / 3; if (bw > 260) bw = 260;
        fb_fill_rrect_aa(x + 14, y + 12, bw, 10, 5, 0xFF1F2937u);
        if (pct) fb_fill_rrect_aa(x + 14, y + 12, bw * pct / 100 < 10 ? 10 : bw * pct / 100, 10, 5, 0xFFF59E0Bu);
        char t[320]; uint32_t p = 0; t[0] = 0;
        putn(t, sizeof t, &p, (uint64_t)pct); put(t, sizeof t, &p, " %  ");
        char act[256]; for (int i = 0; i < 255; i++) { act[i] = g_prog.actual[i]; if (!act[i]) break; } act[255] = 0;
        put(t, sizeof t, &p, act[0] ? act : g_msg);
        fb_set_clip(x, y, w - 110, PIE_H);
        tx(x + 24 + bw, y, PIE_H, t, 12, K_TXT, 0);
        fb_reset_clip();
        boton(x + w - 100, y + 2, 90, "Cancelar", 0, 1, A_CANCELA_JOB);
        return;
    }
    int bx = w;
    if (g_ult_dest[0] && !g_msg_err) bx = w - 150;
    fb_set_clip(x, y, bx - 10, PIE_H);
    tx(x + 14, y, PIE_H, g_msg[0] ? g_msg : (g_a ? "Clic: elegir \xC2\xB7 Ctrl+clic y May\xC3\xBAs+clic: varios \xC2\xB7 doble clic en una carpeta: entrar \xC2\xB7 Retroceso: subir" : ""),
       12, g_msg_err ? K_RED : (g_msg[0] ? K_OK : K_DIM), 0);
    fb_reset_clip();
    if (g_ult_dest[0] && !g_msg_err) boton(x + w - 140, y + 2, 130, "Ver la carpeta", 0, 1, A_VER_CARPETA);
}
void arc_gui_render(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int focused)
{
    arc_gui_init();
    g_nhit = 0;
    int x = (int)wx, y = (int)wy, w = (int)ww, h = (int)wh;
    fb_fill_rect(wx, wy, ww, wh, K_WIN);
    /* barra de herramientas */
    rect(x, y, w, TB_H, K_BAR);
    int bx = x + 10, by = y + 8, libre = !g_job;
    bx += boton(bx, by, 0, "Abrir", 0, libre, A_ABRIR) + 6;
    bx += boton(bx, by, 0, "Extraer todo", 1, libre && g_a, A_EXT_TODO) + 6;
    bx += boton(bx, by, 0, "Extraer lo elegido", 0, libre && g_a && n_sel(), A_EXT_SEL) + 6;
    bx += boton(bx, by, 0, "Probar", 0, libre && g_a, A_PROBAR) + 6;
    bx += boton(bx, by, 0, "Nuevo comprimido", 0, libre, A_NUEVO) + 6;
    if (g_a && bx + 90 < x + w) {
        const char *f = arc_formato_nombre(g_a->formato);
        tx(x + w - 14 - tw(f, 12, 1), y, TB_H, f, 12, K_ACC, 1);
    }
    int cy = y + TB_H, ch = h - TB_H - PIE_H;
    if (!g_a) pinta_inicio(x, cy, w, ch);
    else {
        pinta_migas(x, cy, w);
        pinta_lista(x, cy + PATH_H, w, ch - PATH_H);
    }
    pinta_pie(x, y + h - PIE_H, w);
    if (g_dlg) { g_nhit = 0; pinta_dialogo(x, y, w, h, focused); }
    if (selector_activo(&g_selec)) selector_dibuja(&g_selec, x, y, w, h, g_smx, g_smy);   /* SOMA_926_SELECTOR */
}

/* ---------------------------------------------------------------- acciones */
static void abre_dlg_extraer(void)
{
    if (!g_a || g_job) return;
    char d[ARC_RUTA]; arc_destino_para(g_a, d, sizeof d);
    tf_set(&g_tf_dest, d);
    g_dlg = D_EXTRAER; g_foco = 0; ++g_ver;
}
static const char *const ext_fmt[4] = { ".zip", ".tar.gz", ".tar", ".gz" };
static void pon_ext_salida(void)
{
    char t[ARC_RUTA]; cpy(t, g_b_salida, sizeof t);
    uint32_t n = sl(t);
    static const char *const todas[] = { ".tar.gz", ".tgz", ".zip", ".tar", ".gz", 0 };
    for (int i = 0; todas[i]; i++) { uint32_t k = sl(todas[i]); if (n >= k) { int ok = 1; for (uint32_t j = 0; j < k; j++) if (minus(t[n - k + j]) != todas[i][j]) { ok = 0; break; } if (ok) { t[n - k] = 0; break; } } }
    n = sl(t); put(t, sizeof t, &n, ext_fmt[g_cfmt]);
    tf_set(&g_tf_salida, t);
}
static void abre_dlg_crear(const char *const *fuentes, int nf)
{
    if (g_job) return;
    char f[4096]; uint32_t p = 0; f[0] = 0;
    for (int i = 0; i < nf; i++) { if (i) put(f, sizeof f, &p, "\n"); put(f, sizeof f, &p, fuentes[i]); }
    tf_set(&g_tf_fuentes, f);
    char s[ARC_RUTA]; s[0] = 0;
    if (nf > 0) {
        char t[ARC_RUTA]; uint32_t q = 0; t[0] = 0;
        put(t, sizeof t, &q, fuentes[0]); while (q > 1 && t[q - 1] == '/') t[--q] = 0;
        if (!arc_puede_escribir(t)) { q = 0; t[0] = 0; put(t, sizeof t, &q, "/usuario/"); put(t, sizeof t, &q, base(fuentes[0])); }
        put(t, sizeof t, &q, g_cfmt == 3 && nf == 1 ? ".gz" : ext_fmt[g_cfmt == 3 ? 0 : g_cfmt]);
        arc_libre(t, s, sizeof s);
    } else cpy(s, "/usuario/nuevo.zip", sizeof s);
    tf_set(&g_tf_salida, s);
    if (g_cfmt == 3 && nf != 1) g_cfmt = 0;
    tf_set(&g_tf_cclave, "");
    g_ver_clave = 0;
    g_dlg = D_CREAR; g_foco = nf ? 0 : 1; ++g_ver;
}
static void crea_desde_dlg(void)
{
    libera_fuentes();
    const char *s = g_b_fuentes;
    while (*s && g_job_nf < 32) {
        while (*s == '\n' || *s == ' ') s++;
        const char *a = s; while (*s && *s != '\n') s++;
        uint32_t n = (uint32_t)(s - a); while (n && (a[n - 1] == ' ' || a[n - 1] == '/')) n--;
        if (!n) continue;
        char *r = (char *)kmalloc(ARC_RUTA);
        if (!r) break;
        uint32_t p = 0; r[0] = 0;
        if (a[0] != '/') put(r, ARC_RUTA, &p, "/usuario/");
        for (uint32_t i = 0; i < n && p + 1 < ARC_RUTA; i++) r[p++] = a[i];
        r[p] = 0;
        g_job_fuentes[g_job_nf++] = r;
    }
    if (!g_job_nf) { msg("Escribe qu\xC3\xA9 comprimir", 0, 1); return; }
    const char *o = g_b_salida; uint32_t p = 0; g_job_dest[0] = 0;
    if (o[0] != '/') put(g_job_dest, sizeof g_job_dest, &p, "/usuario/");
    put(g_job_dest, sizeof g_job_dest, &p, o);
    g_job_nivel = g_cfmt == 2 ? 0 : g_cnivel;
    if (g_cfmt == 1 || g_cfmt == 3) { if (!g_job_nivel) g_job_nivel = 1; }
    g_dlg = D_NO;
    lanza(J_CREAR);
}
static void dlg_ok(void)
{
    if (g_dlg == D_ABRIR) {
        char r[ARC_RUTA]; uint32_t p = 0; r[0] = 0;
        if (g_b_ruta[0] != '/') put(r, sizeof r, &p, "/usuario/");
        put(r, sizeof r, &p, g_b_ruta);
        g_dlg = D_NO; abre_ruta(r);
    } else if (g_dlg == D_EXTRAER) {
        char d[ARC_RUTA]; uint32_t p = 0; d[0] = 0;
        if (g_b_dest[0] != '/') put(d, sizeof d, &p, "/usuario/");
        put(d, sizeof d, &p, g_b_dest);
        while (p > 1 && d[p - 1] == '/') d[--p] = 0;
        g_dlg = D_NO; extrae(n_sel() > 0, d, g_xmodo);
    } else if (g_dlg == D_CLAVE) {
        cpy(g_clave, g_b_clave, sizeof g_clave);
        tf_set(&g_tf_clave, "");
        g_dlg = D_NO;
        int tras = g_tras_clave; g_tras_clave = 0;
        if (tras == J_EXTRAER || tras == J_PROBAR || tras == J_ABRIR) lanza(tras);
    } else if (g_dlg == D_CREAR) crea_desde_dlg();
    ++g_ver;
}
static void accion(int a)
{
    switch (a) {
    case A_ABRIR:
        if (g_job) return;
        tf_set(&g_tf_ruta, g_a ? g_a->ruta : "/usuario/Descargas/");
        g_dlg = D_ABRIR; g_foco = 0; break;
    case A_EXT_TODO: if (g_sel) for (uint32_t i = 0; i < g_nf; i++) g_sel[i] = 0; abre_dlg_extraer(); break;
    case A_EXT_SEL: abre_dlg_extraer(); break;
    case A_PROBAR: if (g_a && !g_job) { prepara_sel(0); lanza(J_PROBAR); } break;
    case A_NUEVO: abre_dlg_crear(0, 0); break;
    case A_SUBIR: sube(); break;
    case A_CANCELA_JOB: g_prog.cancelar = 1; msg("Cancelando...", 0, 0); break;
    case A_VER_CARPETA: if (g_ult_dest[0]) gui_open_file_manager(g_ult_dest); break;
    case A_DLG_OK: dlg_ok(); break;
    case A_DLG_NO: g_dlg = D_NO; if (g_tras_clave) { int ab = g_tras_clave == J_ABRIR; g_tras_clave = 0; if (ab) g_tras_abrir = 0; msg(ab ? "Sin contrase\xC3\xB1" "a no se puede ver lo que hay dentro" : "Sin contrase\xC3\xB1" "a no se puede extraer lo cifrado", 0, 1); } break;
    case A_MOSTRAR: g_ver_clave = !g_ver_clave; break;
    case A_XMODO0: case A_XMODO1: case A_XMODO2: g_xmodo = a - A_XMODO0; break;
    case A_FMT0: case A_FMT1: case A_FMT2: case A_FMT3: g_cfmt = a - A_FMT0; if (g_cfmt != 0 && g_cnivel == 0) g_cnivel = 6; pon_ext_salida(); break;
    case A_NIV0: g_cnivel = 0; break;
    case A_NIV1: g_cnivel = 1; break;
    case A_NIV6: g_cnivel = 6; break;
    case A_NIV9: g_cnivel = 9; break;
    case A_EL_RUTA: case A_EL_DEST: case A_EL_SALIDA: case A_EL_FARCH: case A_EL_FCARP: sel_abre_arc(a); break;   /* SOMA_926_SELECTOR */
    default: break;
    }
    ++g_ver;
}
static struct tfield *tf_foco(void)
{
    if (g_dlg == D_ABRIR) return &g_tf_ruta;
    if (g_dlg == D_EXTRAER) return &g_tf_dest;
    if (g_dlg == D_CLAVE) return &g_tf_clave;
    if (g_dlg == D_CREAR) return g_foco == 1 ? &g_tf_fuentes : g_foco == 2 ? &g_tf_cclave : &g_tf_salida;
    return 0;
}
static void elige(int k, int ctrl, int shift)
{
    if (!g_sel || k < 0 || k >= (int)g_nf) return;
    if (shift && g_ancla >= 0) {
        int a = g_ancla < k ? g_ancla : k, b = g_ancla < k ? k : g_ancla;
        if (!ctrl) for (uint32_t i = 0; i < g_nf; i++) g_sel[i] = 0;
        for (int i = a; i <= b; i++) g_sel[i] = 1;
    } else if (ctrl) { g_sel[k] = !g_sel[k]; g_ancla = k; }
    else { for (uint32_t i = 0; i < g_nf; i++) g_sel[i] = 0; g_sel[k] = 1; g_ancla = k; }
    g_cur = k;
}
static void visible(void) { if (g_cur < g_scroll) g_scroll = g_cur; if (g_cur >= g_scroll + g_vis) g_scroll = g_cur - g_vis + 1; if (g_scroll < 0) g_scroll = 0; }
int arc_gui_click(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh)
{
    (void)wx; (void)wy; (void)ww; (void)wh;
    arc_gui_init();
    ++g_ver;
    if (selector_activo(&g_selec)) return sel_fin_arc(selector_clic(&g_selec, mx, my));   /* SOMA_926_SELECTOR */
    for (int i = g_nhit - 1; i >= 0; i--) {
        struct hit *t = &g_hit[i];
        if (mx < t->x || mx >= t->x + t->w || my < t->y || my >= t->y + t->h) continue;
        switch (t->tipo) {
        case H_BOTON: accion(t->val); return 1;
        case H_CAMPO: {
            g_foco = t->val >= 10 ? 0 : t->val;
            if (t->val == 10 && !g_ver_clave) { g_foco = 0; return 1; }
            if (t->val == 2 && !g_ver_clave) return 1;
            struct tfield *f = tf_foco();
            if (f) tf_press(f, mx, my, keyboard_shift_held());
            return 1;
        }
        case H_FILA: {
            uint64_t ahora = timer_get_uptime_ms();
            int doble = g_clic_fila == t->val && ahora - g_t_clic < 450;
            g_t_clic = ahora; g_clic_fila = t->val;
            if (doble && t->val < (int)g_nf && g_f[t->val].carpeta) { struct fila f = g_f[t->val]; entra(f.nom, f.nlen); g_clic_fila = -1; return 1; }
            if (doble && t->val < (int)g_nf) { elige(t->val, 0, 0); abre_dlg_extraer(); return 1; }
            elige(t->val, keyboard_ctrl_held(), keyboard_shift_held());
            return 1;
        }
        case H_MIGA: {
            if (!t->val) { g_dir[0] = 0; construye(); return 1; }
            uint32_t p = 0, seg = 0;
            while (g_dir[p]) { if (g_dir[p] == '/') { seg++; if ((int)seg == t->val) { g_dir[p + 1] = 0; construye(); return 1; } } p++; }
            return 1;
        }
        case H_REC: if (t->val < g_nrec) abre_ruta(g_rec[t->val]); return 1;
        default: return 1;
        }
    }
    return 0;
}
int arc_gui_mouse(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int wheel, int held, int rclick)
{
    (void)wx; (void)wy; (void)ww; (void)wh; (void)rclick;
    if (!g_init) return 0;
    int r = 0;
    if (selector_activo(&g_selec)) {                              /* SOMA_926_SELECTOR */
        if (selector_arrastra(&g_selec, mx, my, held)) r = 1;          /* SOMA_930: se mueve arrastrando la cabecera */
        if (wheel) { selector_rueda(&g_selec, -wheel); r = 1; }
        if (mx != g_smx || my != g_smy) { g_smx = mx; g_smy = my; r = 1; }
        if (r) ++g_ver;
        return r;
    }
    g_smx = mx; g_smy = my;
    struct tfield *f = tf_foco();
    if (f && held && f->dragging && tf_drag(f, mx, my, held)) r = 1;
    if (f && !held && f->dragging) { tf_drag(f, mx, my, 0); r = 1; }
    if (wheel && !g_dlg && g_a && g_nf) {
        g_scroll -= rueda_filas(wheel, 3);
        if (g_scroll > (int)g_nf - g_vis) g_scroll = (int)g_nf - g_vis;
        if (g_scroll < 0) g_scroll = 0;
        r = 1;
    }
    if (r) ++g_ver;
    return r;
}
int arc_gui_key(char ch)
{
    int c = (uint8_t)ch, ctrl = keyboard_ctrl_held(), shift = keyboard_shift_held();
    arc_gui_init();
    ++g_ver;
    if (selector_activo(&g_selec)) return sel_fin_arc(selector_tecla(&g_selec, ch));   /* SOMA_926_SELECTOR */
    if (g_dlg) {
        if (c == 27) { accion(A_DLG_NO); return 1; }
        if (c == 13 && !(g_dlg == D_CREAR && g_foco == 1)) { dlg_ok(); return 1; }
        if (c == 9 && g_dlg == D_CREAR) { g_foco = (g_foco + 1) % (g_cfmt == 0 ? 3 : 2); return 1; }
        struct tfield *f = tf_foco();
        if (f) tf_key(f, ch, ctrl, shift);
        return 1;
    }
    if (c == 27) {
        if (g_job == 1) { g_prog.cancelar = 1; return 1; }
        if (n_sel()) { for (uint32_t i = 0; i < g_nf; i++) g_sel[i] = 0; return 1; }
        if (g_dir[0]) { sube(); return 1; }
        return 0;
    }
    if (ctrl && (c == 'o' || c == 'O' || c == 15)) { accion(A_ABRIR); return 1; }
    if (ctrl && (c == 'n' || c == 'N' || c == 14) && c != 14) { accion(A_NUEVO); return 1; }
    if (!g_a) return 1;
    if (ctrl && (c == 'a' || c == 'A' || c == 1)) { if (g_sel) for (uint32_t i = 0; i < g_nf; i++) g_sel[i] = 1; return 1; }
    if (ctrl && (c == 'e' || c == 'E' || c == 5)) { accion(n_sel() ? A_EXT_SEL : A_EXT_TODO); return 1; }
    if (c == 8) { sube(); return 1; }
    if (!g_nf) return 1;
    if (c == 16 || c == 14 || c == 28 || c == 29 || c == 1 || c == 5) {
        int k = g_cur < 0 ? 0 : g_cur;
        if (c == 16) k--; else if (c == 14) k++; else if (c == 28) k -= g_vis; else if (c == 29) k += g_vis; else if (c == 1) k = 0; else k = (int)g_nf - 1;
        if (g_cur < 0 && c == 14) k = 0;
        if (k < 0) k = 0;
        if (k >= (int)g_nf) k = (int)g_nf - 1;
        elige(k, 0, shift);
        visible();
        return 1;
    }
    if (c == 13 && g_cur >= 0 && g_cur < (int)g_nf) {
        if (g_f[g_cur].carpeta) { struct fila f = g_f[g_cur]; entra(f.nom, f.nlen); }
        else abre_dlg_extraer();
        return 1;
    }
    return 1;
}
int arc_gui_clip_op(int op)
{
    struct tfield *f = tf_foco();
    if (f && (f != &g_tf_clave || g_ver_clave) && (f != &g_tf_cclave || g_ver_clave)) return tf_clip(f, op);
    return 0;
}

/* ---------------------------------------------------------------- lo que piden otros */
void arc_gui_abre(const char *ruta)
{
    arc_gui_init();
    g_dlg = D_NO;
    if (ruta && ruta[0]) abre_ruta(ruta);
    ++g_ver;
}
void arc_gui_extrae(const char *ruta, const char *dest)
{
    arc_gui_init();
    if (g_job) { msg("Espera a que termine lo que se est\303\241 haciendo", 0, 1); return; }
    g_dlg = D_NO;
    if (dest && dest[0]) cpy(g_pend_dest, dest, sizeof g_pend_dest);
    else g_pend_dest[0] = 0;                                      /* se decide al abrirlo (un .gz va al lado) */
    g_tras_abrir = 1;
    abre_ruta(ruta);
}
void arc_gui_comprime(const char *const *fuentes, int n, const char *salida, int directo)
{
    arc_gui_init();
    if (g_job) { msg("Espera a que termine lo que se est\303\241 haciendo", 0, 1); return; }
    g_cfmt = 0;
    abre_dlg_crear(fuentes, n);
    if (salida && salida[0]) tf_set(&g_tf_salida, salida);
    if (directo) { g_cnivel = 6; tf_set(&g_tf_cclave, ""); crea_desde_dlg(); }
}

extern void gui_open_compresor(const char *ruta);
int arc_gui_cmd(const char *args, char *out, uint32_t cap)
{
    uint32_t p = 0; out[0] = 0;
    while (args && *args == ' ') args++;
    char r[ARC_RUTA]; r[0] = 0;
    if (args && *args) {
        uint32_t q = 0;
        if (*args == '"') { args++; }
        if (*args != '/') put(r, sizeof r, &q, "/usuario/");
        put(r, sizeof r, &q, args);
        while (q && (r[q - 1] == ' ' || r[q - 1] == '"')) r[--q] = 0;
    }
    gui_open_compresor(r);
    put(out, cap, &p, "Compresor abierto.\n");
    return 1;
}
