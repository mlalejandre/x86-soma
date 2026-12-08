/* SOMA_629_MONTAJE_IA: el montaje automatico en el sistema. Busca los videos y fotos del dia (o de la semana...) en Mi unidad
 * (Videos, Imagenes, Descargas) y en /montaje del almacen, mira cada fotograma (la nota de montaje_ia_core.c), escucha la musica
 * (su pulso, para cortar a golpe), elige los mejores trozos, monta el proyecto, lo guarda, abre la ventana y, si se pide, lo
 * exporta. Lo usan la orden "montaje auto <frase>", la ventana (boton Automatico) y el agente ("SOMA, haz un montaje con los
 * videos de ayer"). En un hilo; el agente espera a que termine. */
#include <stdint.h>
#include <stddef.h>
#include "montaje_ia.h"
#include "montaje_ia_core.h"
#include "montaje.h"
#include "montaje_sonido.h"
#include "acceso.h"
#include "unidades.h"
#include "bigfs.h"
#include "bigfs_glue.h"
#include "hora.h"
#include "gui.h"
extern int gui_is_running(void);
#include "mem.h"
#include "thread.h"
#include "console.h"
#include "../lang/soma_str.h"
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
#include "idt.h"
#endif

#ifdef MONTAJE_VIDEO
#define MAX_MEDIOS 48
static struct {
    volatile int estado;                         /* 0 nada, 1 en marcha, 2 hecho, 3 error */
    volatile int cancela;
    char fase[96]; volatile uint32_t hechos, total;
    char res[600];
    struct mj_ia_pide p;
    char frase[400];
} A;
static struct mj_ia_medio M[MAX_MEDIOS];
static char rutas[MAX_MEDIOS][MJ_RUTA];
static uint32_t nmed;

static void pon_fase(const char *t, uint32_t h, uint32_t tot) { uint32_t p = 0; A.fase[0] = 0; soma_str_put(A.fase, sizeof A.fase, &p, t); A.hechos = h; A.total = tot; gui_despierta(); }
static int scmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
static int termina(const char *r, const char *const *E)
{
    uint32_t n = 0; while (r[n]) n++;
    for (int k = 0; E[k]; k++) { uint32_t m = 0; while (E[k][m]) m++; if (n < m) continue; int ok = 1; for (uint32_t i = 0; i < m; i++) { char c = r[n - m + i]; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if (c != E[k][i]) { ok = 0; break; } } if (ok) return 1; }
    return 0;
}
static const char *const EXT_V[] = { ".mp4", ".m4v", ".mov", ".mkv", ".webm", 0 };
static const char *const EXT_F[] = { ".jpg", ".jpeg", ".png", ".webp", ".gif", ".bmp", 0 };
static const char *const EXT_M[] = { ".mp3", ".flac", ".ogg", ".oga", ".m4a", ".aac", 0 };
/* lo que sale de exportar ("Nombre 001.mp4") o de grabar la pantalla no es material */
static int descarta(const char *nombre)
{
    uint32_t n = 0; while (nombre[n]) n++;
    if (n > 8 && nombre[0] == 'p' && nombre[1] == 'a' && nombre[2] == 'n' && nombre[3] == 't' && nombre[4] == 'a' && nombre[5] == 'l' && nombre[6] == 'l' && nombre[7] == 'a') return 1;
    if (n > 8 && nombre[n - 8] == ' ' && nombre[n - 7] >= '0' && nombre[n - 7] <= '9' && nombre[n - 6] >= '0' && nombre[n - 6] <= '9' && nombre[n - 5] >= '0' && nombre[n - 5] <= '9' && nombre[n - 4] == '.') return 1;
    return 0;
}

/* ---- fechas: dias desde 1970 (calendario civil) */
static int64_t dia_num(int y, int m, int d)
{
    y -= m <= 2; int64_t era = (y >= 0 ? y : y - 399) / 400; int yoe = (int)(y - era * 400);
    int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1; int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}
static int64_t hoy_num(void) { struct rtc_time t; hora_local(&t); return dia_num(t.year, t.month, t.day); }
/* el dia de un archivo: exFAT (fecha DOS, hora local) o BIGFS (AAAAMMDDHHMMSS); -1 = no se sabe */
static int64_t dia_dos(uint32_t mt) { if (!mt) return -1; uint32_t f = mt >> 16; return dia_num((int)(1980 + (f >> 9)), (int)((f >> 5) & 15u), (int)(f & 31u)); }
static int64_t dia_big(uint64_t v) { if (!v) return -1; uint64_t d = v / 1000000u; return dia_num((int)(d / 10000u), (int)(d / 100u % 100u), (int)(d % 100u)); }
static int vale_dia(int64_t d)
{
    const struct mj_ia_pide *p = &A.p; int64_t h = hoy_num();
    switch (p->cuando) {
    case MJ_IA_TODO: return 1;
    case MJ_IA_HOY: return d == h;
    case MJ_IA_AYER: return d == h - 1;
    case MJ_IA_DIAS: return d == h - (int64_t)p->dias;
    case MJ_IA_SEMANA: return d >= h - 6 && d <= h;
    case MJ_IA_MES: return d >= h - 30 && d <= h;
    case MJ_IA_FECHA: {
        struct rtc_time t; hora_local(&t); int y = p->anio ? p->anio : t.year;
        if (!p->anio && (p->mes > t.month || (p->mes == t.month && p->dia > t.day))) y--;   /* el ultimo que ha pasado */
        return d == dia_num(y, p->mes, p->dia);
    }
    }
    return 0;
}
static void mete(const char *dir, const char *nombre, int tipo, int64_t dia, uint64_t orden)
{
    if (nmed >= MAX_MEDIOS || descarta(nombre)) return;
    if (dia < 0 ? A.p.cuando != MJ_IA_TODO : !vale_dia(dia)) return;
    uint32_t p = 0; rutas[nmed][0] = 0;
    soma_str_put(rutas[nmed], MJ_RUTA, &p, dir); soma_str_putc(rutas[nmed], MJ_RUTA, &p, '/'); soma_str_put(rutas[nmed], MJ_RUTA, &p, nombre);
    if (p + 1 >= MJ_RUTA) return;
    for (uint32_t i = 0; i < nmed; i++) if (!scmp(rutas[i], rutas[nmed])) return;
    struct mj_ia_medio *m = &M[nmed]; __builtin_memset(m, 0, sizeof *m);
    m->ruta = rutas[nmed]; m->tipo = tipo; m->fecha = orden;
    nmed++;
}
static void busca_unid(const char *dir, int hondo)
{
    int tot = 0; struct exfat_dirent *e = (struct exfat_dirent *)kmalloc(sizeof *e * 128u);
    if (!e) return;
    int k = unid_listar(dir, e, 128, &tot);
    for (int i = 0; i < k; i++) {
        if (e[i].name[0] == '.') continue;
        if (e[i].is_dir) { if (hondo && scmp(e[i].name, "Capturas") && scmp(e[i].name, "Dibujos")) { char sub[MJ_RUTA]; uint32_t p = 0; sub[0] = 0; soma_str_put(sub, sizeof sub, &p, dir); soma_str_putc(sub, sizeof sub, &p, '/'); soma_str_put(sub, sizeof sub, &p, e[i].name); busca_unid(sub, 0); } continue; }
        int tipo = termina(e[i].name, EXT_V) ? MJ_VIDEO : termina(e[i].name, EXT_F) ? MJ_FOTO : -1;
        if (tipo < 0 || (A.p.solo == 1 && tipo == MJ_FOTO) || (A.p.solo == 2 && tipo == MJ_VIDEO)) continue;
        mete(dir, e[i].name, tipo, dia_dos(e[i].mtime), e[i].mtime);
    }
    kfree(e);
}
static void reune(void)
{
    nmed = 0;
    if (acceso_usuario()) {
        char dir[96];
        acceso_carpeta(ACC_VIDEOS, dir, sizeof dir); busca_unid(dir, 1);
        acceso_carpeta(ACC_IMAGENES, dir, sizeof dir); busca_unid(dir, 1);
        acceso_carpeta(ACC_DESCARGAS, dir, sizeof dir); busca_unid(dir, 0);
    }
    int e = 0; struct bigfs *fs = bigfs_sys(&e); uint32_t dir;
    if (fs && bigfs_lookup(fs, "/montaje", &dir) == (int)BIGFS_T_DIR) {
        uint32_t cur = 0; struct bigfs_stat st;
        while (nmed < MAX_MEDIOS && bigfs_readdir(fs, dir, &cur, &st) == 1) {
            if (st.type != BIGFS_T_FILE) continue;
            int tipo = termina(st.name, EXT_V) ? MJ_VIDEO : termina(st.name, EXT_F) ? MJ_FOTO : -1;
            if (tipo < 0 || (A.p.solo == 1 && tipo == MJ_FOTO) || (A.p.solo == 2 && tipo == MJ_VIDEO)) continue;
            mete("/montaje", st.name, tipo, dia_big(st.mtime), st.mtime);
        }
    }
}
/* la musica: la que se nombre, o la primera que haya (Mi unidad/Audio, y /montaje del almacen) */
static void minus(const char *s, char *o, uint32_t cap) { uint32_t k = 0; for (; *s && k + 1 < cap; s++) { char c = *s; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); o[k++] = c; } o[k] = 0; }
static int contiene(const char *a, const char *b) { for (; *a; a++) { const char *x = a, *y = b; while (*y && *x == *y) { x++; y++; } if (!*y) return 1; } return !*b; }
static int busca_musica(char *ruta, uint32_t cap)
{
    char mejor[MJ_RUTA]; mejor[0] = 0; char quiere[64]; minus(A.p.cancion, quiere, sizeof quiere);
    char dirs[2][96]; int nd = 0;
    if (acceso_usuario()) { acceso_carpeta(ACC_AUDIO, dirs[nd], sizeof dirs[nd]); nd++; }
    for (int d = 0; d < nd && !(mejor[0] && !quiere[0]); d++) {
        int tot = 0; struct exfat_dirent *e = (struct exfat_dirent *)kmalloc(sizeof *e * 128u); if (!e) break;
        int k = unid_listar(dirs[d], e, 128, &tot);
        for (int i = 0; i < k; i++) {
            if (e[i].is_dir || !termina(e[i].name, EXT_M)) continue;
            char n2[MJ_RUTA]; minus(e[i].name, n2, sizeof n2);
            if (quiere[0] && !contiene(n2, quiere)) continue;
            uint32_t p = 0; mejor[0] = 0; soma_str_put(mejor, sizeof mejor, &p, dirs[d]); soma_str_putc(mejor, sizeof mejor, &p, '/'); soma_str_put(mejor, sizeof mejor, &p, e[i].name);
            break;
        }
        kfree(e);
    }
    if (!mejor[0]) {
        int er = 0; struct bigfs *fs = bigfs_sys(&er); uint32_t dir;
        if (fs && bigfs_lookup(fs, "/montaje", &dir) == (int)BIGFS_T_DIR) {
            uint32_t cur = 0; struct bigfs_stat st;
            while (bigfs_readdir(fs, dir, &cur, &st) == 1) {
                if (st.type != BIGFS_T_FILE || !termina(st.name, EXT_M)) continue;
                char n2[MJ_RUTA]; minus(st.name, n2, sizeof n2);
                if (quiere[0] && !contiene(n2, quiere)) continue;
                uint32_t p = 0; soma_str_put(mejor, sizeof mejor, &p, "/montaje/"); soma_str_put(mejor, sizeof mejor, &p, st.name);
                break;
            }
        }
    }
    uint32_t p = 0; ruta[0] = 0; soma_str_put(ruta, cap, &p, mejor);
    return mejor[0] != 0;
}
static const char *const MES[12] = { "enero", "febrero", "marzo", "abril", "mayo", "junio", "julio", "agosto", "septiembre", "octubre", "noviembre", "diciembre" };
static void nombres(char *nombre, uint32_t nc, char *titulo, uint32_t tc)
{
    uint32_t p = 0, q = 0; nombre[0] = titulo[0] = 0;
    const struct mj_ia_pide *x = &A.p;
    switch (x->cuando) {
    case MJ_IA_HOY: soma_str_put(nombre, nc, &p, "Montaje de hoy"); soma_str_put(titulo, tc, &q, "Hoy"); break;
    case MJ_IA_AYER: soma_str_put(nombre, nc, &p, "Montaje de ayer"); soma_str_put(titulo, tc, &q, "Ayer"); break;
    case MJ_IA_SEMANA: soma_str_put(nombre, nc, &p, "Montaje de la semana"); soma_str_put(titulo, tc, &q, "Esta semana"); break;
    case MJ_IA_MES: soma_str_put(nombre, nc, &p, "Montaje del mes"); soma_str_put(titulo, tc, &q, "Este mes"); break;
    case MJ_IA_DIAS: case MJ_IA_FECHA: {
        int64_t d = x->cuando == MJ_IA_DIAS ? hoy_num() - (int64_t)x->dias : -1; uint32_t dia = x->dia, mes = x->mes;
        if (d >= 0) {                                             /* de dias a fecha */
            int64_t z = d + 719468, era = z / 146097, doe = z - era * 146097, yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
            int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153; dia = (uint32_t)(doy - (153 * mp + 2) / 5 + 1); mes = (uint32_t)(mp < 10 ? mp + 3 : mp - 9);
        }
        soma_str_put(nombre, nc, &p, "Montaje del "); soma_str_put_dec(nombre, nc, &p, dia); soma_str_put(nombre, nc, &p, " de "); soma_str_put(nombre, nc, &p, MES[(mes + 11) % 12]);
        soma_str_put_dec(titulo, tc, &q, dia); soma_str_put(titulo, tc, &q, " de "); soma_str_put(titulo, tc, &q, MES[(mes + 11) % 12]);
        break; }
    default: soma_str_put(nombre, nc, &p, "Mi montaje"); break;
    }
    if (x->titulo[0]) { p = 0; nombre[0] = 0; soma_str_put(nombre, nc, &p, x->titulo); }
}
static void hilo(void *arg)
{
    (void)arg;
    uint32_t r = 0; A.res[0] = 0;
    char nombre[64], titulo[MJ_TITULO]; nombres(nombre, sizeof nombre, titulo, sizeof titulo);
    pon_fase("Buscando los v\xc3\xad" "deos y las fotos", 0, 0);
    reune();
    if (!nmed) {
        soma_str_put(A.res, sizeof A.res, &r, A.p.cuando == MJ_IA_TODO ? "No he encontrado v\xc3\xad" "deos ni fotos en Mi unidad (V\xc3\xad" "deos, Im\xc3\xa1genes, Descargas)." : "No he encontrado v\xc3\xad" "deos ni fotos de ese d\xc3\xad" "a.");
        A.estado = 3; pon_fase("", 0, 0); return;
    }
    /* mirar cada cosa */
    uint32_t nv = 0, nf = 0;
    for (uint32_t i = 0; i < nmed && !A.cancela; i++) {
        pon_fase(M[i].tipo == MJ_VIDEO ? "Mirando los v\xc3\xad" "deos" : "Mirando las fotos", i, nmed);
        if (M[i].tipo == MJ_VIDEO) {
            M[i].paso_ms = 500;
            if (montaje_nota_video(M[i].ruta, 500, 120000, M[i].nota, MJ_IA_NOTAS, &M[i].nn, &M[i].dur_ms, &A.cancela) != 0 && !M[i].dur_ms) { M[i].tipo = -1; continue; }
            if (M[i].dur_ms > M[i].nn * 500u + 120000u) M[i].dur_ms = M[i].nn * 500u + 120000u;   /* lo que no se ha mirado tambien cuenta, pero poco */
            nv++;
        } else { if (montaje_nota_foto(M[i].ruta, &M[i].nota_foto) != 0) { M[i].tipo = -1; continue; } nf++; }
    }
    if (A.cancela) { soma_str_put(A.res, sizeof A.res, &r, "Montaje autom\xc3\xa1tico cancelado."); A.estado = 3; return; }
    uint32_t k = 0; for (uint32_t i = 0; i < nmed; i++) if (M[i].tipo == MJ_VIDEO || M[i].tipo == MJ_FOTO) { if (k != i) { M[k] = M[i]; } k++; }
    nmed = k;
    if (!nmed) { soma_str_put(A.res, sizeof A.res, &r, "No he podido abrir ninguno de los v\xc3\xad" "deos ni de las fotos."); A.estado = 3; return; }
    /* la musica y su pulso */
    char mus[MJ_RUTA]; mus[0] = 0; uint32_t mus_ms = 0, bpm10 = 0, beat = 0;
    if (A.p.musica != 0 && busca_musica(mus, sizeof mus)) {
        pon_fase("Escuchando la m\xc3\xbasica", 0, 0);
        uint8_t *env = (uint8_t *)kmalloc(60000u); uint32_t n = 0;         /* SOMA_640_GITHUB: del monton */
        if (env && montaje_sonido_envolvente(mus, env, 60000u, &n, &mus_ms, 180000u) == 0) {
            uint32_t fase; bpm10 = mj_ia_ritmo(env, n, &fase);
            if (bpm10) { beat = 600000u / bpm10; while (beat < 350u) beat *= 2u; }   /* golpes de menos de 0,35 s: de dos en dos */
        } else mus[0] = 0;
        if (env) kfree(env);
    }
    /* elegir y montar */
    pon_fase("Montando", 0, 0);
    static struct mj_ia_trozo T[MJ_MAX];
    uint32_t nt = mj_ia_elige(M, nmed, &A.p, beat, T, MJ_MAX);
    struct mj_ia_pide pp = A.p; if (!pp.titulo[0]) { uint32_t z = 0; soma_str_put(pp.titulo, sizeof pp.titulo, &z, titulo); }
    struct mj_proy *P = montaje_proyecto();
    mj_ia_monta(P, M, T, nt, &pp, nombre, mus[0] ? mus : 0, mus_ms);
    montaje_tocado();
    char u[192]; (void)montaje_guarda(0, u, sizeof u);
    if (gui_is_running()) gui_open_montaje();
    int exp = 0;
    if (A.p.exporta) { char e2[128]; exp = montaje_exporta(0, e2, sizeof e2) == 0; }
    /* la respuesta, en una frase */
    uint32_t tot = mj_total(P);
    soma_str_put(A.res, sizeof A.res, &r, "He montado ");
    soma_str_put_dec(A.res, sizeof A.res, &r, P->n); soma_str_put(A.res, sizeof A.res, &r, P->n == 1 ? " trozo" : " trozos");
    if (nv) { soma_str_put(A.res, sizeof A.res, &r, " de "); soma_str_put_dec(A.res, sizeof A.res, &r, nv); soma_str_put(A.res, sizeof A.res, &r, nv == 1 ? " v\xc3\xad" "deo" : " v\xc3\xad" "deos"); }
    if (nf) { soma_str_put(A.res, sizeof A.res, &r, nv ? " y " : " de "); soma_str_put_dec(A.res, sizeof A.res, &r, nf); soma_str_put(A.res, sizeof A.res, &r, nf == 1 ? " foto" : " fotos"); }
    soma_str_put(A.res, sizeof A.res, &r, " en "); soma_str_put_dec(A.res, sizeof A.res, &r, (tot + 500u) / 1000u); soma_str_put(A.res, sizeof A.res, &r, " segundos");
    if (A.p.estilo) { soma_str_put(A.res, sizeof A.res, &r, ", estilo "); soma_str_put(A.res, sizeof A.res, &r, mj_ia_nombre_estilo(A.p.estilo)); }
    if (A.p.formato) soma_str_put(A.res, sizeof A.res, &r, A.p.formato == 1 ? ", en vertical" : ", en cuadrado");
    if (mus[0]) {
        const char *nm = mus; for (const char *z = mus; *z; z++) if (*z == '/') nm = z + 1;
        soma_str_put(A.res, sizeof A.res, &r, ", con \xc2\xab"); soma_str_put(A.res, sizeof A.res, &r, nm); soma_str_put(A.res, sizeof A.res, &r, "\xc2\xbb");
        if (bpm10) { soma_str_put(A.res, sizeof A.res, &r, " cortado al ritmo ("); soma_str_put_dec(A.res, sizeof A.res, &r, (bpm10 + 5u) / 10u); soma_str_put(A.res, sizeof A.res, &r, " ppm)"); }
    } else if (A.p.musica == 1) soma_str_put(A.res, sizeof A.res, &r, " (no he encontrado m\xc3\xbasica en Audio)");
    soma_str_put(A.res, sizeof A.res, &r, ". Est\xc3\xa1 abierto en Montaje");
    soma_str_put(A.res, sizeof A.res, &r, exp ? " y lo estoy exportando a V\xc3\xad" "deos." : ": puedes retocarlo o exportarlo.");
    { char l[700]; uint32_t q = 0; soma_str_put(l, sizeof l, &q, "[MONTAJE] automatico: "); soma_str_put(l, sizeof l, &q, A.res); soma_str_put(l, sizeof l, &q, "\n"); kprint(l); }
    pon_fase("", 0, 0);
    A.estado = 2;
}
int montaje_ia_lanza(const char *frase, char *out, uint32_t cap)
{
    uint32_t p = 0; if (cap) out[0] = 0;
    if (A.estado == 1) { soma_str_put(out, cap, &p, "Ya estoy haciendo un montaje autom\xc3\xa1tico."); return -1; }
    (void)mj_ia_entiende(frase ? frase : "", &A.p);
    uint32_t q = 0; A.frase[0] = 0; soma_str_put(A.frase, sizeof A.frase, &q, frase ? frase : "");
    A.cancela = 0; A.estado = 1; A.res[0] = 0;
    if (!thread_create("montaje_ia", hilo, 0)) { A.estado = 3; soma_str_put(out, cap, &p, "No se pudo crear el hilo."); return -1; }
    soma_str_put(out, cap, &p, "Preparo un montaje autom\xc3\xa1tico");
    static const char *const CU[] = { "", " de hoy", " de ayer", "", " de esta semana", " de este mes", "" };
    if (A.p.cuando >= 0 && A.p.cuando <= MJ_IA_FECHA) soma_str_put(out, cap, &p, CU[A.p.cuando]);
    soma_str_put(out, cap, &p, ": busco los v\xc3\xad" "deos y las fotos, miro cada fotograma y elijo lo mejor.");
    return 0;
}
int montaje_ia_estado(const char **fase, uint32_t *hechos, uint32_t *total, const char **res)
{
    if (fase) *fase = A.fase;
    if (hechos) *hechos = A.hechos;
    if (total) *total = A.total;
    if (res) *res = A.res;
    return A.estado;
}
void montaje_ia_cancela(void) { if (A.estado == 1) A.cancela = 1; }
int montaje_ia_quiere(const char *frase) { struct mj_ia_pide p; return mj_ia_entiende(frase, &p); }
int montaje_ia_orbe(const char *frase, char *out, uint32_t cap)
{
    char tmp[200];
    if (montaje_ia_lanza(frase, tmp, sizeof tmp) != 0) { uint32_t p = 0; soma_str_put(out, cap, &p, tmp); return -1; }
    uint64_t t0 = timer_get_uptime_ms();
    while (A.estado == 1 && timer_get_uptime_ms() - t0 < 30u * 60u * 1000u) thread_sleep(100);
    uint32_t p = 0; if (cap) out[0] = 0;
    soma_str_put(out, cap, &p, A.estado == 1 ? "El montaje sigue en marcha: te aviso en la ventana de Montaje." : A.res);
    return A.estado == 2 ? 0 : -1;
}
#else
int montaje_ia_lanza(const char *f, char *out, uint32_t cap) { (void)f; uint32_t p = 0; soma_str_put(out, cap, &p, "El montaje autom\xc3\xa1tico necesita un PC x86_64."); return -1; }
int montaje_ia_estado(const char **f, uint32_t *h, uint32_t *t, const char **r) { if (f) *f = ""; if (h) *h = 0; if (t) *t = 0; if (r) *r = ""; return 0; }
void montaje_ia_cancela(void) {}
int montaje_ia_quiere(const char *frase) { struct mj_ia_pide p; return mj_ia_entiende(frase, &p); }
int montaje_ia_orbe(const char *f, char *out, uint32_t cap) { return montaje_ia_lanza(f, out, cap); }
#endif
