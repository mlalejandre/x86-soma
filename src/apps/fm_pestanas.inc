/* SOMA_770_PESTANAS: pestanas en Archivos (incluido en fm.c, antes de fm_render_window).
 * Varias carpetas en la misma ventana. La tira sale bajo la barra de herramientas solo cuando hay dos o mas.
 *   Ctrl+T              otra pestana en la carpeta que se ve ("+" en la tira, o "Nueva pestana" en el menu del hueco)
 *   "Abrir en una pestana nueva" en el menu de una carpeta
 *   Ctrl+W              cerrar la pestana (o la x de la pestana)
 *   Ctrl+Tab / Ctrl+Mayus+Tab, Ctrl+AvPag / Ctrl+RePag    la siguiente / la anterior
 * Soltar algo arrastrado (764) sobre una pestana lo lleva a su carpeta.
 * La pestana que se ve vive en la ventana de siempre (current_folder, historial...); las otras guardan su carpeta, donde estaba
 * la lista y su historial (fm_tab). Las pestanas se piden al abrir la segunda (8 como mucho) y se liberan al cerrar la ventana. */
#include "fm_pestanas.h"

struct fm_tab { char path[FM_PATH]; int scroll, hn, hpos; struct fm_hist hist[16]; };

static void fm_tab_guarda(void)
{
    struct fm_tab *t = &FMI->tabs[FMI->tab_act];
    if (fm_view == FV_BUSCA) fm_busca_sal();                       /* SOMA_767: los resultados no se guardan; vuelve a la carpeta */
    str_copy(t->path, current_folder, sizeof t->path);
    t->scroll = scroll_offset; t->hn = fm_hn; t->hpos = fm_hpos;
    for (int i = 0; i < fm_hn && i < 16; ++i) t->hist[i] = fm_histv[i];
}
static void fm_tab_carga(int k)
{
    struct fm_tab *t = &FMI->tabs[k];
    FMI->tab_act = k;
    for (int i = 0; i < t->hn && i < 16; ++i) fm_histv[i] = t->hist[i];
    fm_hn = t->hn; fm_hpos = t->hpos;
    fm_ctx_open = 0;
    fm_goto(FV_RAM, t->path, 0);
    scroll_offset = t->scroll;
    if (scroll_offset > file_count - 1) scroll_offset = 0;
    fm_reveal = 0;
}
static int fm_tab_nueva(const char *ruta)
{
    if (!FMI->tabs) {
        FMI->tabs = (struct fm_tab *)kmalloc(FMP_MAX * sizeof(struct fm_tab));
        if (!FMI->tabs) { fm_say("Memoria insuficiente para otra pesta\303\261a"); return 0; }
    }
    if (FMI->ntabs < 1) { FMI->ntabs = 1; FMI->tab_act = 0; }
    if (FMI->ntabs >= FMP_MAX) { fm_say("Como mucho 8 pesta\303\261as por ventana"); return 0; }
    char r[FM_PATH]; str_copy(r, ruta && *ruta ? ruta : current_folder, sizeof r);  /* (ruta puede ser current_folder) */
    fm_tab_guarda();
    int k = FMI->tab_act + 1;
    for (int i = FMI->ntabs; i > k; --i) FMI->tabs[i] = FMI->tabs[i - 1];
    FMI->ntabs++;
    struct fm_tab *t = &FMI->tabs[k];
    str_copy(t->path, r, sizeof t->path); t->scroll = 0; t->hn = 0; t->hpos = -1;
    fm_tab_carga(k);
    return 1;
}
static void fm_tab_ve(int k)
{
    if (FMI->ntabs < 2 || k < 0 || k >= FMI->ntabs || k == FMI->tab_act) return;
    fm_tab_guarda();
    fm_tab_carga(k);
}
static void fm_tab_cierra(int k)
{
    int n = FMI->ntabs, act = FMI->tab_act;
    if (n < 2 || k < 0 || k >= n) return;
    int nueva = fmp_tras_cerrar(n, act, k);
    for (int i = k; i + 1 < n; ++i) FMI->tabs[i] = FMI->tabs[i + 1];
    FMI->ntabs = n - 1;
    if (k == act) fm_tab_carga(nueva);                               /* la que se veia se va: se ve la de al lado */
    else FMI->tab_act = nueva;
    FMI->tab_hover = -1;
}
static void fm_tab_libera(struct fm_inst *p)
{
    if (p->tabs) kfree(p->tabs);
    p->tabs = 0; p->ntabs = 0; p->tab_act = 0;
}

/* ---- la tira ---- */
static int32_t fm_tab_x0(const struct fl *L) { return L->x + 8; }
static int32_t fm_tab_sitio(const struct fl *L) { return L->w - 16; }
static int fm_tab_hit(const struct fl *L, int32_t mx, int32_t my, int *cierra)
{
    *cierra = 0;
    if (FMI->ntabs < 2 || my < L->y + FM_TB_H || my >= L->y + FM_TB_H + FMP_ALTO || mx < L->x || mx >= L->x + L->w) return -1;
    return fmp_hit(fm_tab_x0(L), fm_tab_sitio(L), FMI->ntabs, mx, cierra);
}
static void fm_tab_x(int32_t cx, int32_t cy, uint32_t col)
{
    fb_line_aa((cx - 4) * 16, (cy - 4) * 16, (cx + 4) * 16, (cy + 4) * 16, 22, col);
    fb_line_aa((cx - 4) * 16, (cy + 4) * 16, (cx + 4) * 16, (cy - 4) * 16, 22, col);
}
static void fm_tab_dibuja(const struct fl *L, int arr_aqui)
{
    if (FMI->ntabs < 2) return;
    int32_t y = L->y + FM_TB_H, x0 = fm_tab_x0(L), sitio = fm_tab_sitio(L);
    int n = FMI->ntabs, cierra = 0, hov = fm_tab_hit(L, fm_mx, fm_my, &cierra);
    int32_t w = fmp_ancho(sitio, n);
    fb_fill_rect((uint32_t)L->x, (uint32_t)y, (uint32_t)L->w, FMP_ALTO, 0x000F1520);
    fb_fill_rect((uint32_t)L->x, (uint32_t)(y + FMP_ALTO - 1), (uint32_t)L->w, 1, KC_LINE);
    fb_set_clip(L->x, y, L->w, FMP_ALTO);
    for (int k = 0; k < n; ++k) {
        int32_t x = x0 + k * w, tw = w - 4;
        int act = k == FMI->tab_act, sobre = k == hov, destino = arr_aqui && k == FMI->arr_tab;
        char nom[64];
        if (act && fm_view == FV_BUSCA) str_copy(nom, "Resultados", sizeof nom);
        else fmp_nombre(act ? current_folder : FMI->tabs[k].path, nom, sizeof nom);
        if (destino) { fb_fill_rounded_rect(x, y + 4, tw, FMP_ALTO - 8, 8, 0x00173A5E); fb_stroke_rrect_aa(x, y + 4, tw, FMP_ALTO - 8, 8, 0xFF38BDF8u); }
        else if (act) fb_fill_rounded_rect(x, y + 4, tw, FMP_ALTO - 8, 8, 0x00222B3D);
        else if (sobre) fb_fill_rounded_rect(x, y + 4, tw, FMP_ALTO - 8, 8, 0x00182133);
        if (act) fb_fill_rounded_rect(x + 10, y + FMP_ALTO - 6, tw - 20, 2, 1, KC_ACC);
        else if (k + 1 < n && k + 1 != FMI->tab_act && !sobre && k + 1 != hov) fb_fill_rect((uint32_t)(x + w - 3), (uint32_t)(y + 11), 1, FMP_ALTO - 22, KC_LINE);
        /* una carpeta pequena y el nombre */
        int32_t ix = x + 12, iy = y + 12;
        uint32_t fc = act ? 0x00FBBF24 : 0x00A16207;
        fb_fill_rounded_rect(ix, iy, 6, 4, 1, fc);
        fb_fill_rounded_rect(ix, iy + 2, 14, 10, 2, fc);
        int muestra_x = act || sobre;
        ftx_fit(x + 32, y + 4, FMP_ALTO - 8, nom, 13, act ? 0x00F8FAFC : KC_DIM, act, tw - 32 - (muestra_x ? 26 : 8));
        if (muestra_x) {
            int32_t cx = x + tw - 14, cy = y + FMP_ALTO / 2;
            if (sobre && cierra) fb_fill_rounded_rect(cx - 9, cy - 9, 18, 18, 9, 0x00334055);
            fm_tab_x(cx, cy, sobre && cierra ? 0xFFFFFFFFu : 0xFF8B98ADu);
        }
    }
    int32_t mas = x0 + n * w + 2, my = y + FMP_ALTO / 2;
    if (n < FMP_MAX) {
        if (hov == -2) fb_fill_rounded_rect(mas, y + 5, FMP_MAS_W - 4, FMP_ALTO - 10, 8, 0x00222B3D);
        int32_t cx = mas + (FMP_MAS_W - 4) / 2;
        fb_fill_rect((uint32_t)(cx - 6), (uint32_t)my, 13, 2, hov == -2 ? 0x00FFFFFF : 0x008B98AD);
        fb_fill_rect((uint32_t)cx, (uint32_t)(my - 6), 2, 13, hov == -2 ? 0x00FFFFFF : 0x008B98AD);
    }
    fb_reset_clip();
}
/* un clic: 1 si era en la tira */
static int fm_tab_click(const struct fl *L, int32_t mx, int32_t my)
{
    if (FMI->ntabs < 2 || my < L->y + FM_TB_H || my >= L->y + FM_TB_H + FMP_ALTO) return 0;
    int cierra, k = fm_tab_hit(L, mx, my, &cierra);
    if (k >= 0) { if (cierra) fm_tab_cierra(k); else fm_tab_ve(k); }
    else if (k == -2 && FMI->ntabs < FMP_MAX) fm_tab_nueva(current_folder);
    return 1;
}
/* las teclas: 1 si eran suyas */
static int fm_tab_tecla(char c, int ctl, int shf)
{
    if (!ctl) return 0;
    if (c == 20) { fm_tab_nueva(current_folder); return 1; }                         /* Ctrl+T */
    if (FMI->ntabs < 2) return 0;
    if (c == 23) { fm_tab_cierra(FMI->tab_act); return 1; }                          /* Ctrl+W */
    if (c == '\t') { fm_tab_ve(fmp_siguiente(FMI->ntabs, FMI->tab_act, shf ? -1 : 1)); return 1; }
    if (c == 29 || c == 28) { fm_tab_ve(fmp_siguiente(FMI->ntabs, FMI->tab_act, c == 29 ? 1 : -1)); return 1; }   /* Ctrl+AvPag / RePag */
    return 0;
}
