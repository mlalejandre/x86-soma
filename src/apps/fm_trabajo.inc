/* SOMA_762_MOTOR_ARCHIVOS: copiar y mover en segundo plano desde Archivos (incluido en fm.c).
 * Un trabajo a la vez para todas las ventanas: el motor (fop.c) corre en el hilo "archivos"; cada ventana de Archivos dibuja la
 * tarjeta de progreso (con Cancelar) abajo a la derecha y, si hay un conflicto, la pregunta. Mientras tanto se puede seguir
 * usando Archivos. Al acabar, un aviso dice lo que ha pasado, las ventanas se recargan y se selecciona lo pegado. */
#include "fop.h"
#include "fop_soma.h"
#include "thread.h"

#define FMJ_MAX 4096                      /* fuentes de una vez */
struct fm_job {
    volatile int estado;                  /* 0 libre, 1 trabajando, 2 acabado (lo recoge el primer dibujo) */
    struct fop_trabajo t;
    struct fop_ops o;
    char *blob; const char **fuentes;
    char destino[FOP_RUTA];
    int r, corte;
    uint64_t t0, ult;
    volatile int preg, resp, todos;       /* la pregunta de un conflicto y su respuesta */
    int preg_dir;
    char preg_ruta[FOP_RUTA];
    int hover;                            /* boton bajo el raton */
};
static struct fm_job *fmj;
static uint32_t fmj_gen;                 /* cada pegado acabado; cada ventana selecciona lo pegado una vez (visto_trabajo) */
static char fmj_sel_dir[FOP_RUTA], fmj_sel_nom[256];

static int fmj_activo(void) { return fmj && fmj->estado != 0; }
static int fmj_pregunta_abierta(void) { return fmj && fmj->estado == 1 && fmj->preg; }

static int fmj_pregunta(struct fop_trabajo *t, const char *ruta, int es_dir)
{
    (void)t;
    str_copy(fmj->preg_ruta, ruta, sizeof fmj->preg_ruta);
    fmj->preg_dir = es_dir; fmj->resp = 0; fmj->todos = 0; fmj->hover = -1;
    fmj->preg = 1; ++fm_ver;
    while (!fmj->resp && !fmj->t.cancelar) thread_sleep(20);
    int r = fmj->resp ? fmj->resp : FOP_D_CANCELAR;
    fmj->preg = 0; ++fm_ver;
    return r;
}
static void fmj_hilo(void *arg)
{
    (void)arg;
    if (fop_soma_abre(&fmj->o)) { fmj->r = FOP_E_MEMORIA; str_copy(fmj->t.error, "Memoria insuficiente", sizeof fmj->t.error); }
    else { fmj->t.o = &fmj->o; fmj->r = fop_haz(&fmj->t); fop_soma_cierra(&fmj->o); }
    fmj->estado = 2; ++fm_ver;
}

/* 0 = empezado */
static int fm_trabajo_lanza(int modo, const char *const *fuentes, int nf, const char *destino, int corte)
{
    if (fmj_activo()) { fmc_toast("Espera a que termine la copia que est\303\241 en marcha"); return -1; }
    if (nf <= 0 || nf > FMJ_MAX || !destino) return -1;
    if (!fmj) {
        fmj = (struct fm_job *)kmalloc(sizeof *fmj);
        if (!fmj) { fmc_toast("Memoria insuficiente"); return -1; }
        uint8_t *z = (uint8_t *)fmj; for (uint32_t i = 0; i < sizeof *fmj; ++i) z[i] = 0;
    }
    uint32_t tot = 0;
    for (int i = 0; i < nf; ++i) tot += str_len(fuentes[i]) + 1;
    char *blob = (char *)kmalloc(tot + 1);
    const char **fu = (const char **)kmalloc((size_t)nf * sizeof *fu);
    if (!blob || !fu) { if (blob) kfree(blob); if (fu) kfree((void *)fu); fmc_toast("Memoria insuficiente"); return -1; }
    uint32_t p = 0;
    for (int i = 0; i < nf; ++i) { fu[i] = blob + p; str_copy(blob + p, fuentes[i], tot + 1 - p); p += str_len(fuentes[i]) + 1; }
    uint8_t *z = (uint8_t *)&fmj->t; for (uint32_t i = 0; i < sizeof fmj->t; ++i) z[i] = 0;
    fmj->blob = blob; fmj->fuentes = fu;
    str_copy(fmj->destino, destino, sizeof fmj->destino);
    fmj->t.modo = modo; fmj->t.fuentes = fu; fmj->t.nf = nf; fmj->t.destino = fmj->destino;
    fmj->t.pregunta = fmj_pregunta; fmj->t.dueno = fmj;
    fmj->corte = corte; fmj->r = 0; fmj->preg = 0; fmj->resp = 0; fmj->hover = -1;
    fmj->t0 = fmj->ult = timer_get_uptime_ms();
    fmj->estado = 1; ++fm_ver;
    if (!thread_create("archivos", fmj_hilo, 0)) fmj_hilo(0);
    return 0;
}

/* la carpeta de una ruta (sin la barra final) */
static void fmj_padre(const char *r, char *out, uint32_t max)
{
    str_copy(out, r, max);
    uint32_t l = str_len(out);
    while (l > 0 && out[l - 1] != '/') l--;
    if (l > 1) l--;
    out[l ? l : 0] = 0;
    if (!out[0]) str_copy(out, "/", max);
}
static int fmj_misma_carpeta(const char *a, const char *b)
{
    uint32_t la = str_len(a), lb = str_len(b);
    while (la > 1 && a[la - 1] == '/') la--;
    while (lb > 1 && b[lb - 1] == '/') lb--;
    if (la != lb) return 0;
    for (uint32_t i = 0; i < la; ++i) if (a[i] != b[i]) return 0;
    return 1;
}

/* pegar lo del portapapeles (una o varias rutas, una por linea) en `destino` */
static void fm_trabajo_pega(const char *clip, uint32_t n, const char *destino, int corte)
{
    const char *fu[64]; char *copia = (char *)kmalloc(n + 1);
    if (!copia) { fmc_toast("Memoria insuficiente"); return; }
    for (uint32_t i = 0; i < n; ++i) copia[i] = clip[i];
    copia[n] = 0;
    const char **lista = fu; int cap = 64, k = 0, todas_aqui = 1;
    for (uint32_t i = 0; i <= n; ++i) if (copia[i] == '\n' || copia[i] == '\r' || i == n) {
        copia[i] = 0;
    }
    uint32_t i = 0;
    while (i < n) {
        while (i < n && !copia[i]) i++;
        if (i >= n) break;
        if (k == cap) {
            int nc = cap * 4 > FMJ_MAX ? FMJ_MAX : cap * 4;
            if (nc == cap) break;
            const char **nl = (const char **)kmalloc((size_t)nc * sizeof *nl);
            if (!nl) break;
            for (int j = 0; j < k; ++j) nl[j] = lista[j];
            if (lista != fu) kfree((void *)lista);
            lista = nl; cap = nc;
        }
        lista[k++] = copia + i;
        char pd[FOP_RUTA]; fmj_padre(copia + i, pd, sizeof pd);
        if (!fmj_misma_carpeta(pd, destino)) todas_aqui = 0;
        i += str_len(copia + i);
    }
    if (!k) fmc_toast("El portapapeles est\303\241 vac\303\255o");
    else if (corte && todas_aqui) fmc_toast(k == 1 ? "Ya est\303\241 en esta carpeta" : "Ya est\303\241n en esta carpeta");
    else fm_trabajo_lanza(corte ? FOP_MOVER : FOP_COPIAR, lista, k, destino, corte);
    if (lista != fu) kfree((void *)lista);
    kfree(copia);
}

/* al acabar: el aviso, recargar las ventanas y seleccionar lo pegado */
static void fmj_recoge(void)
{
    if (!fmj || fmj->estado != 2) return;
    struct fop_trabajo *t = &fmj->t;
    char m[200]; m[0] = 0;
    int mover = t->modo == FOP_MOVER;
    uint32_t hechos = t->arch_tot;
    if (fmj->r == FOP_BIEN) {
        if (t->nf == 1 && hechos <= 1) ap(m, sizeof m, mover ? "Movido aqu\303\255: " : "Pegado: ");
        else { ap(m, sizeof m, mover ? "Movidos " : "Copiados "); ap_u(m, sizeof m, hechos); ap(m, sizeof m, " elementos"); }
        if (t->nf == 1 && hechos <= 1) ap(m, sizeof m, fop_base(t->primero[0] ? t->primero : fmj->fuentes[0]));
        if (t->saltados) { ap(m, sizeof m, " ("); ap_u(m, sizeof m, t->saltados); ap(m, sizeof m, t->saltados == 1 ? " saltado)" : " saltados)"); }
        if (t->sin_borrar) ap(m, sizeof m, ". El original no se pudo borrar");
    } else if (fmj->r == FOP_E_CANCELADO) {
        ap(m, sizeof m, "Cancelado");
        if (t->arch_hechos) ap(m, sizeof m, ": lo que ya estaba hecho se queda");
    } else if (fmj->r == FOP_E_ALGUNOS) {
        ap_u(m, sizeof m, t->fallos); ap(m, sizeof m, t->fallos == 1 ? " no se pudo " : " no se pudieron ");
        ap(m, sizeof m, mover ? "mover. " : "copiar. "); ap(m, sizeof m, t->error);
    } else ap(m, sizeof m, t->error[0] ? t->error : "No se pudo hacer");
    if (fmj->corte && (fmj->r == FOP_BIEN || fmj->r == FOP_E_ALGUNOS) && clip_file_done) clip_file_done();
    fmj->estado = 0;
    fm_avisa_cambio("");                                          /* todas las ventanas en una carpeta real se recargan */
    if (fm_view == FV_BIG) { lib_dirty = 1; fm_reload(); }
    str_copy(fmj_sel_dir, fmj->destino, sizeof fmj_sel_dir);
    str_copy(fmj_sel_nom, t->primero[0] ? fop_base(t->primero) : "", sizeof fmj_sel_nom);
    ++fmj_gen;
    if (fmj->blob) kfree(fmj->blob);
    if (fmj->fuentes) kfree((void *)fmj->fuentes);
    fmj->blob = 0; fmj->fuentes = 0;
    fmc_toast(m);
}

/* al dibujar (tras recargar): la ventana que muestra la carpeta de destino selecciona lo pegado, una vez */
static void fmj_selecciona(void)
{
    if (FMI->visto_trabajo == fmj_gen) return;
    FMI->visto_trabajo = fmj_gen;
    if (!fmj_sel_nom[0] || !(fm_view == FV_RAM || fm_view == FV_BIG)) return;
    char dst[FOP_RUTA]; dst[0] = 0;
    if (fm_view == FV_BIG) ap(dst, sizeof dst, "/big");
    ap(dst, sizeof dst, current_folder);
    if (!fmj_misma_carpeta(dst, fmj_sel_dir)) return;
    fm_select_name(fmj_sel_nom);                                  /* fm_set_sel la deja a la vista */
}

/* ---- la tarjeta de progreso */
static int fmj_tarjeta(const struct fl *L, int32_t *x, int32_t *y, int32_t *w, int32_t *h)
{
    if (!fmj || fmj->estado != 1) return 0;
    if (timer_get_uptime_ms() - fmj->t0 < 300 && !fmj->preg) return 0;          /* lo rapido no parpadea */
    *w = L->w - 40 < 400 ? L->w - 40 : 400; *h = 84;
    *x = L->x + L->w - *w - 16; *y = L->st_y - *h - 12;
    return *w > 160;
}
static void fmj_cancelar_rect(int32_t x, int32_t y, int32_t w, int32_t *bx, int32_t *by) { *bx = x + w - 100; *by = y + 12; }
static void fmj_dibuja_tarjeta(const struct fl *L)
{
    int32_t x, y, w, h;
    if (!fmj_tarjeta(L, &x, &y, &w, &h)) return;
    struct fop_trabajo *t = &fmj->t;
    fb_draw_shadow(x, y, w, h, 10, 18, 8, 0xA0000000u);
    fb_fill_rounded_rect(x, y, w, h, 12, 0x00171E2C);
    fb_stroke_rrect_aa(x, y, w, h, 12, 0xFF334055u);
    char s[160]; s[0] = 0;
    if (t->fase == 0) ap(s, sizeof s, t->modo == FOP_MOVER ? "Preparando para mover..." : "Preparando la copia...");
    else {
        uint32_t k = t->arch_hechos + 1; if (k > t->arch_tot) k = t->arch_tot;
        ap(s, sizeof s, t->modo == FOP_MOVER ? "Moviendo " : "Copiando ");
        ap_u(s, sizeof s, k); ap(s, sizeof s, " de "); ap_u(s, sizeof s, t->arch_tot);
    }
    ftx_fit(x + 16, y + 10, 22, s, 13, 0x00F8FAFC, 1, w - 130);
    int32_t bx, by; fmj_cancelar_rect(x, y, w, &bx, &by);
    fb_fill_rounded_rect(bx, by, 84, 28, 8, fmj->hover == 9 ? 0x00334055 : 0x00252E40);
    ftx(bx + (84 - ftw("Cancelar", 12)) / 2, by, 28, "Cancelar", 12, KC_TXT, 0);
    uint64_t tot = t->bytes_tot, he = t->bytes_hechos;
    uint32_t pm = tot ? (uint32_t)(he * 1000u / tot) : (t->arch_tot ? t->arch_hechos * 1000u / t->arch_tot : 0);
    if (pm > 1000) pm = 1000;
    int32_t bw = w - 32;
    fb_fill_rounded_rect(x + 16, y + 46, bw, 6, 3, 0x000C1119);
    if (t->fase) fb_fill_rounded_rect(x + 16, y + 46, (int32_t)((uint32_t)bw * pm / 1000u) < 6 ? 6 : (int32_t)((uint32_t)bw * pm / 1000u), 6, 3, KC_ACC);
    char d[64]; d[0] = 0;
    if (t->fase && tot) { ap_size(d, sizeof d, he); ap(d, sizeof d, " de "); ap_size(d, sizeof d, tot); }
    int32_t dw = d[0] ? ftw(d, 11) : 0;
    if (d[0]) ftx(x + w - 16 - dw, y + 56, 20, d, 11, KC_FAINT, 0);
    ftx_fit(x + 16, y + 56, 20, t->actual, 11, KC_DIM, 0, w - 40 - dw);
}

/* ---- la pregunta de un conflicto */
enum { FMJ_B_REEMPLAZAR, FMJ_B_AMBOS, FMJ_B_SALTAR, FMJ_B_CANCELAR, FMJ_B_TODOS, FMJ_B_N };
static void fmj_preg_rect(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int32_t *x, int32_t *y, int32_t *w, int32_t *h)
{
    *w = 480; *h = 200;
    *x = (int32_t)wx + ((int32_t)ww > *w ? ((int32_t)ww - *w) / 2 : 10);
    *y = (int32_t)wy + ((int32_t)wh > *h ? ((int32_t)wh - *h) / 2 : 10);
}
static int fmj_quedan(void) { return fmj->t.arch_tot > fmj->t.arch_hechos + 1; }
/* rectangulo del boton b (0 = no se ve) */
static int fmj_boton(int b, int32_t x, int32_t y, int32_t w, int32_t h, int32_t *bx, int32_t *by, int32_t *bw, int32_t *bh)
{
    static const int32_t ancho[4] = { 104, 146, 76, 86 };
    if (b == FMJ_B_TODOS) { if (!fmj_quedan()) return 0; *bx = x + 22; *by = y + 94; *bw = w - 44; *bh = 26; return 1; }
    if (b == FMJ_B_REEMPLAZAR && fmj->preg_dir) return 0;
    int32_t cx = x + w - 20;
    for (int i = 3; i >= b; --i) { if (i == FMJ_B_REEMPLAZAR && fmj->preg_dir) continue; cx -= ancho[i]; if (i > b) cx -= 8; }
    *bx = cx; *by = y + h - 62; *bw = ancho[b]; *bh = 32;
    return 1;
}
static void fmj_dibuja_pregunta(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh)
{
    if (!fmj_pregunta_abierta()) return;
    int32_t x, y, w, h; fmj_preg_rect(wx, wy, ww, wh, &x, &y, &w, &h);
    fb_fill_rect_alpha((int32_t)wx, (int32_t)wy, (int32_t)ww, (int32_t)wh, 0x90060910u);
    fb_draw_shadow(x, y, w, h, 12, 24, 10, 0xB0000000u);
    fb_fill_rounded_rect(x, y, w, h, 12, 0x00171E2C);
    fb_stroke_rrect_aa(x, y, w, h, 12, 0xFF334055u);
    char s[200]; s[0] = 0;
    ap(s, sizeof s, "Ya existe \302\253"); ap(s, sizeof s, fop_base(fmj->preg_ruta)); ap(s, sizeof s, "\302\273");
    ftx_fit(x + 22, y + 14, 24, s, 16, 0x00F8FAFC, 1, w - 44);
    ftx(x + 22, y + 48, 18, fmj->preg_dir ? "En la carpeta de destino hay una carpeta con ese nombre."
                                          : "En la carpeta de destino ya hay un archivo con ese nombre.", 13, KC_DIM, 0);
    char pd[FOP_RUTA]; fmj_padre(fmj->preg_ruta, pd, sizeof pd);
    ftx_fit(x + 22, y + 68, 18, pd, 12, KC_FAINT, 0, w - 44);
    int32_t bx, by, bw, bh;
    if (fmj_boton(FMJ_B_TODOS, x, y, w, h, &bx, &by, &bw, &bh)) {
        fb_fill_rounded_rect(bx, by + 4, 18, 18, 4, fmj->todos ? KC_PRIMARY : KC_FIELD);
        fb_stroke_rrect_aa(bx, by + 4, 18, 18, 4, 0xFF3A4760u);
        if (fmj->todos) ftx(bx + 4, by + 4, 18, "x", 12, 0x00FFFFFF, 1);
        ftx(bx + 28, by, 26, "Hacer lo mismo con los dem\303\241s que se repitan", 12, KC_TXT, 0);
    }
    static const char *const et[4] = { "Reemplazar", "Conservar los dos", "Saltar", "Cancelar" };
    for (int b = 0; b < 4; ++b) {
        if (!fmj_boton(b, x, y, w, h, &bx, &by, &bw, &bh)) continue;
        uint32_t col = b == FMJ_B_AMBOS ? KC_PRIMARY : b == FMJ_B_REEMPLAZAR ? 0x00B45309 : 0x00252E40;
        if (fmj->hover == b) col = b == FMJ_B_AMBOS ? 0x003B82F6 : b == FMJ_B_REEMPLAZAR ? 0x00D97706 : 0x00334055;
        fb_fill_rounded_rect(bx, by, bw, bh, 8, col);
        ftx(bx + (bw - ftw(et[b], 13)) / 2, by, bh, et[b], 13, b == FMJ_B_AMBOS || b == FMJ_B_REEMPLAZAR ? 0x00FFFFFF : KC_TXT, b == FMJ_B_AMBOS);
    }
    ftx(x + 22, y + h - 24, 16, "Intro: conservar los dos    Esc: cancelar", 11, KC_FAINT, 0);
}
static void fmj_contesta(int b)
{
    int r = b == FMJ_B_REEMPLAZAR ? FOP_D_REEMPLAZAR : b == FMJ_B_AMBOS ? FOP_D_AMBOS : b == FMJ_B_SALTAR ? FOP_D_SALTAR : FOP_D_CANCELAR;
    if (fmj->todos && r != FOP_D_CANCELAR) r |= FOP_D_TODOS;
    if (r == FOP_D_CANCELAR) fmj->t.cancelar = 1;
    fmj->resp = r; ++fm_ver;
}

/* clic: 1 = lo ha usado el trabajo */
static int fmj_click(const struct fl *L, int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh)
{
    if (fmj_pregunta_abierta()) {
        int32_t x, y, w, h, bx, by, bw, bh; fmj_preg_rect(wx, wy, ww, wh, &x, &y, &w, &h);
        for (int b = 0; b < FMJ_B_N; ++b)
            if (fmj_boton(b, x, y, w, h, &bx, &by, &bw, &bh) && mx >= bx && mx < bx + bw && my >= by && my < by + bh) {
                if (b == FMJ_B_TODOS) fmj->todos = !fmj->todos; else fmj_contesta(b);
                ++fm_ver; break;
            }
        return 1;                                                 /* la pregunta tapa la ventana */
    }
    int32_t x, y, w, h;
    if (!fmj_tarjeta(L, &x, &y, &w, &h) || mx < x || mx >= x + w || my < y || my >= y + h) return 0;
    int32_t bx, by; fmj_cancelar_rect(x, y, w, &bx, &by);
    if (mx >= bx && mx < bx + 84 && my >= by && my < by + 28) { fmj->t.cancelar = 1; ++fm_ver; }
    return 1;
}
/* raton: el boton bajo el puntero; 1 = hay que redibujar */
static int fmj_mouse(const struct fl *L, int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh)
{
    if (!fmj || fmj->estado != 1) return 0;
    int hv = -1;
    if (fmj->preg) {
        int32_t x, y, w, h, bx, by, bw, bh; fmj_preg_rect(wx, wy, ww, wh, &x, &y, &w, &h);
        for (int b = 0; b < 4; ++b) if (fmj_boton(b, x, y, w, h, &bx, &by, &bw, &bh) && mx >= bx && mx < bx + bw && my >= by && my < by + bh) hv = b;
    } else {
        int32_t x, y, w, h, bx, by;
        if (fmj_tarjeta(L, &x, &y, &w, &h)) { fmj_cancelar_rect(x, y, w, &bx, &by); if (mx >= bx && mx < bx + 84 && my >= by && my < by + 28) hv = 9; }
    }
    if (hv == fmj->hover) return 0;
    fmj->hover = hv; ++fm_ver;
    return 1;
}
/* teclas mientras se pregunta: 1 = usada */
static int fmj_tecla(char c)
{
    if (!fmj_pregunta_abierta()) return 0;
    if (c == 27) fmj_contesta(FMJ_B_CANCELAR);
    else if (c == '\r' || c == '\n') fmj_contesta(FMJ_B_AMBOS);
    return 1;
}

/* ==================================================================== SOMA_767_BUSCAR
 * Buscar en las subcarpetas: Intro en el cuadro de busqueda busca lo escrito en la carpeta que se ve y en todas las de dentro, en
 * el hilo "buscar" (fop_busca, sin distinguir mayusculas ni tildes). Los resultados aparecen segun se encuentran (la vista
 * FV_BUSCA, con la columna Ubicacion); Esc para la busqueda y, otra vez, vuelve a la carpeta. Una busqueda a la vez. */
#define FMB_MAX 2000
struct fm_res { char ruta[FM_PATH + 8]; uint8_t dir; uint64_t tam; };
static struct {
    volatile int estado, cancelar, n, lleno;          /* estado: 0 nada, 1 buscando, 2 acabada */
    volatile uint32_t carpetas;
    uint32_t gen;
    char raiz[FM_PATH + 8], patron[24];
    struct fm_res *res;
    struct fop_ops o;
} fmb;

static int fm_busca_ocupada(void) { return fmb.estado == 1; }
static int fmb_sigue(const struct fm_res *e)
{
    if (fop_soma_es_big(e->ruta)) return 1;
    if (unid_ruta(e->ruta, 0) >= 0) { uint64_t t = 0; int d = 0; return unid_tam(e->ruta, &t, &d) == 0; }
    return e->dir || vfs_size(e->ruta) >= 0;
}
static int fmb_cb(void *ctx, const char *r, int dir, uint64_t tam)
{
    (void)ctx;
    if (fmb.n >= FMB_MAX) { fmb.lleno = 1; return 1; }
    if (str_len(r) >= sizeof fmb.res[0].ruta) return 0;
    struct fm_res *e = &fmb.res[fmb.n];
    str_copy(e->ruta, r, sizeof e->ruta); e->dir = (uint8_t)(dir ? 1 : 0); e->tam = tam;
    __atomic_thread_fence(__ATOMIC_RELEASE);                  /* la ventana lee n y despues la entrada */
    fmb.n = fmb.n + 1;
    return 0;
}
static void fmb_hilo(void *arg)
{
    (void)arg;
    if (fop_soma_abre(&fmb.o) == 0) {
        fop_busca(&fmb.o, fmb.raiz, fmb.patron, fmb_cb, 0, &fmb.cancelar, &fmb.carpetas);
        fop_soma_cierra(&fmb.o);
    }
    fmb.estado = 2; ++fm_ver;
}
static void fm_busca_lanza(void)
{
    if (fmb.estado == 1) { fmb.cancelar = 1; fm_say("Parando la b\303\272squeda anterior: pulsa Intro otra vez"); return; }
    if (!fmb.res) fmb.res = (struct fm_res *)kmalloc((size_t)FMB_MAX * sizeof *fmb.res);
    if (!fmb.res) { fm_say("Memoria insuficiente"); return; }
    fmb.raiz[0] = 0;
    if (fm_view == FV_BIG) ap(fmb.raiz, sizeof fmb.raiz, "/big");
    ap(fmb.raiz, sizeof fmb.raiz, current_folder);
    str_copy(fmb.patron, fm_filter, sizeof fmb.patron);
    fmb.n = 0; fmb.lleno = 0; fmb.carpetas = 0; fmb.cancelar = 0; fmb.gen++;
    FMI->busca_gen = fmb.gen; FMI->busca_visto = 0; FMI->busca_orden = 0; FMI->busca_vista = fm_view;
    fm_view = FV_BUSCA; fm_search_active = 0;
    file_count = 0; selected_idx = -1; scroll_offset = 0; preview_text[0] = 0; preview_extra[0] = 0;
    fmb.estado = 1; ++fm_ver;
    if (!thread_create("buscar", fmb_hilo, 0)) fmb_hilo(0);
}
/* volver a la carpeta desde la que se busco (y parar la busqueda si sigue) */
static void fm_busca_sal(void)
{
    if (fmb.estado == 1 && FMI->busca_gen == fmb.gen) fmb.cancelar = 1;
    int v = FMI->busca_vista == FV_BIG ? FV_BIG : FV_RAM;
    char d[FM_PATH]; str_copy(d, current_folder, sizeof d);
    fm_view = v;
    fm_goto(v, d, 0);
}
/* los resultados que han llegado desde la ultima vez; al acabar, ordenados (sin perder el elemento activo) */
static void fm_busca_actualiza(void)
{
    if (fm_view != FV_BUSCA || FMI->busca_gen != fmb.gen || !fmb.res) return;
    int n = fmb.n;
    __atomic_thread_fence(__ATOMIC_ACQUIRE);
    int antes = FMI->busca_visto;
    for (int i = FMI->busca_visto; i < n && fm_sitio(); ++i) {
        const struct fm_res *e = &fmb.res[i];
        FMI->busca_visto = i + 1;
        if (FMI->busca_mira && !fmb_sigue(e)) continue;           /* al recargar: lo borrado o movido ya no sale */
        if (fm_es_oculto(fop_base(e->ruta), 0)) continue;         /* SOMA_768: los ocultos, solo si se piden */
        const char *r = e->ruta; int big = fop_soma_es_big(r);
        if (big) r = r[4] ? r + 4 : "/";
        struct fm_item *it = &file_list[file_count++];
        fm_item_clear(it);
        str_copy(it->name, fop_base(r), sizeof(it->name));
        str_copy(it->full_path, r, sizeof(it->full_path));
        it->store = (uint8_t)(big ? ST_BIG : ST_RAM);
        it->is_dir = e->dir;
        if (!e->dir) { it->size = e->tam; it->cat = (uint8_t)fm_cat_of(it->name); }
    }
    if (FMI->busca_visto != antes) ++fm_ver;
    if (fmb.estado == 2 && !FMI->busca_orden && FMI->busca_visto == fmb.n) {
        char foco[FM_PATH]; foco[0] = 0;
        if (selected_idx >= 0 && selected_idx < file_count) str_copy(foco, file_list[selected_idx].full_path, sizeof foco);
        fm_sort_list();
        if (foco[0]) for (int i = 0; i < file_count; ++i) if (str_eq(file_list[i].full_path, foco)) { selected_idx = i; break; }
        FMI->busca_orden = 1; ++fm_ver;
    }
}
static void fm_reload_busca(void)
{
    FMI->busca_visto = 0; FMI->busca_orden = 0;
    if (FMI->busca_gen != fmb.gen) return;                    /* otra ventana ha buscado despues: estos resultados ya no estan */
    FMI->busca_mira = fmb.n <= 600;                           /* rehacer la lista (tras borrar, mover...): mirar que sigue */
    fm_busca_actualiza();
    FMI->busca_mira = 0;
}
/* la linea de estado; con out = 0, para la busqueda (Esc) */
static void fm_busca_estado(char *out, uint32_t max)
{
    if (!out) { if (fmb.estado == 1) { fmb.cancelar = 1; fm_say("B\303\272squeda parada"); } return; }
    out[0] = 0;
    if (FMI->busca_gen != fmb.gen) { ap(out, max, "Se ha buscado otra cosa en otra ventana: vuelve atr\303\241s"); return; }
    uint32_t n = (uint32_t)fmb.n, c = fmb.carpetas;
    if (fmb.estado == 1) {
        ap(out, max, "Buscando \302\253"); ap(out, max, fmb.patron); ap(out, max, "\302\273...  ");
        ap_u(out, max, c); ap(out, max, c == 1 ? " carpeta, " : " carpetas, "); ap_u(out, max, n); ap(out, max, n == 1 ? " encontrado" : " encontrados");
        ap(out, max, "   (Esc para)");
        return;
    }
    ap_u(out, max, n); ap(out, max, n == 1 ? " encontrado" : " encontrados"); ap(out, max, " con \302\253"); ap(out, max, fmb.patron);
    ap(out, max, "\302\273 en "); ap_u(out, max, c); ap(out, max, c == 1 ? " carpeta" : " carpetas");
    if (fmb.lleno) ap(out, max, "  (hay m\303\241s: escribe algo m\303\241s concreto)");
    else if (fmb.cancelar) ap(out, max, "  (parada)");
}
