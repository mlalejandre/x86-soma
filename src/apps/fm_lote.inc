/* SOMA_769_RENOMBRAR_LOTE: renombrar varios a la vez (incluido en fm.c, antes de fm_modal_confirm).
 * Con varios elementos seleccionados, Renombrar (Ctrl+R, F2 o el menu) abre este dialogo:
 *  - Numerar: "Vacaciones 1.jpg", "Vacaciones 2.jpg"... en el orden en que se ven (cada uno con su extension).
 *  - Reemplazar texto: cambia un trozo del nombre por otro en todos (sin distinguir mayusculas; la extension no se toca).
 * Se ve como quedaran antes de aceptar, y no deja si algun nombre queda mal o repetido. Ctrl+Z lo deshace.
 * Los nombres los hace fm_lote.h (puro, con test). Si un nombre nuevo es el viejo de otro de los elegidos (a->b, b->c),
 * se renombra en dos pasos, pasando antes por un nombre provisional. */
#include "fm_lote.h"

#define LOTE_MAX 512

static void fm_lote_nombre(int i, int k, int total, char *out, uint32_t max)     /* el nombre nuevo del elemento i (k-esimo) */
{
    const char *a = FMI->lote_campo == 0 ? modal_input : FMI->lote_otro;
    const char *b = FMI->lote_campo == 0 ? FMI->lote_otro : modal_input;
    struct fm_item *e = &file_list[i];
    if (fml_nombre(FMI->lote_modo, e->name, e->is_dir, a, b, k + 1, total, out, max)) str_copy(out, "", max);
}
static int fm_lote_cuenta(void)
{
    int n = 0;
    for (int i = 0; i < file_count; ++i) if ((file_list[i].marca & 1) && file_list[i].store != ST_VIRT) n++;
    return n;
}
/* mira si se puede: deja el error en modal_err (vacio si todo bien) y cuantos cambian */
static int fm_lote_revisa(void)
{
    static char nuevos[LOTE_MAX][256];
    int total = fm_lote_cuenta(), k = 0, cambian = 0;
    modal_err[0] = 0;
    if (total > LOTE_MAX) { str_copy(modal_err, "Son demasiados: como mucho 512 a la vez", sizeof(modal_err)); return 0; }
    if (FMI->lote_modo == FML_REEMPLAZAR && !(FMI->lote_campo == 0 ? modal_input : FMI->lote_otro)[0]) return 0;
    for (int i = 0; i < file_count; ++i) {
        struct fm_item *e = &file_list[i];
        if (!(e->marca & 1) || e->store == ST_VIRT) continue;
        fm_lote_nombre(i, k, total, nuevos[k], sizeof nuevos[k]);
        const char *n = nuevos[k];
        if (!n[0] || !fm_valid_name(n)) {
            str_copy(modal_err, n[0] ? "Un nombre quedar\303\255a mal: sin / \\ : * ? \" < > | ni punto al final" : "Un nombre quedar\303\255a vac\303\255o o demasiado largo", sizeof(modal_err));
            return 0;
        }
        if (!str_eq(n, e->name)) cambian++;
        for (int j = 0; j < k; ++j)
            if (fml_igual(nuevos[j], n)) { str_copy(modal_err, "Dos quedar\303\255an con el mismo nombre", sizeof(modal_err)); return 0; }
        int o = fm_find_item_index(n);                                  /* choca con otro de la carpeta que no se renombra */
        if (o < 0) for (int j = 0; j < file_count; ++j) if (fml_igual(file_list[j].name, n)) { o = j; break; }
        if (o >= 0 && o != i && !(file_list[o].marca & 1)) { str_copy(modal_err, "Ya hay algo con ese nombre en la carpeta: ", sizeof(modal_err)); ap(modal_err, sizeof(modal_err), n); return 0; }
        k++;
    }
    return cambian;
}

static void fm_lote_modo(int modo)
{
    FMI->lote_modo = (uint8_t)modo;
    FMI->lote_campo = 0;
    FMI->lote_otro[0] = 0;
    const char *ini = "";
    if (modo == FML_NUMERAR) {                                      /* el nombre de la carpeta, si tiene; si no, "Archivo" */
        ini = fm_base(current_folder);
        if (!ini[0] || str_eq(current_folder, "/") || str_len(ini) > 60) ini = "Archivo";
    }
    struct fm_ed e; fm_ed_set(&e, modal_input, sizeof(modal_input), ini); fm_ed_select_all(&e); fm_ed_store(&e);
    fm_lote_revisa();
}
static void fm_ask_lote(void)
{
    if (fm_view == FV_BUSCA) { fm_say("Para renombrar varios a la vez, abre su carpeta"); return; }
    FMI->lote_n = fm_lote_cuenta();
    if (FMI->lote_n < 2) { fm_say("Las categor\303\255as de la Biblioteca no se pueden renombrar"); return; }
    modal_mode = FM_MODAL_LOTE;
    fm_lote_modo(FML_NUMERAR);
}
/* el otro campo pasa a ser el que se edita (los dos textos se cambian de sitio) */
static void fm_lote_campo(int c)
{
    if (FMI->lote_modo != FML_REEMPLAZAR || c == FMI->lote_campo) return;
    char t[128]; str_copy(t, FMI->lote_otro, sizeof t);
    str_copy(FMI->lote_otro, modal_input, sizeof FMI->lote_otro);
    struct fm_ed e; fm_ed_set(&e, modal_input, sizeof(modal_input), t); fm_ed_end(&e); fm_ed_store(&e);
    FMI->lote_campo = (uint8_t)c;
}

/* ---- la ventana ---- */
#define LOTE_SEG_Y 48
#define LOTE_CAMPO_Y 112
#define LOTE_PREV_Y 166
static void fm_lote_campo_rect(uint32_t mx, uint32_t mw, int c, int32_t *x, int32_t *w)
{
    int32_t ancho = (int32_t)mw - 44;
    if (FMI->lote_modo == FML_NUMERAR) { *x = (int32_t)mx + 22; *w = ancho; return; }
    *w = (ancho - 12) / 2; *x = (int32_t)mx + 22 + (c ? *w + 12 : 0);
}
static void fm_lote_campo_dibuja(int32_t fx, int32_t fy, int32_t fw, const char *t, int activo, uint64_t now)
{
    fb_fill_rounded_rect(fx, fy, fw, 34, 8, KC_FIELD);
    fb_stroke_rrect_aa(fx, fy, fw, 34, 8, activo ? (modal_err[0] ? 0xFFEF4444u : (0xFF000000u | KC_ACC)) : 0xFF334055u);
    int32_t tx0 = fx + 12;
    if (activo) { int32_t cx = fm_pw(t, modal_caret); if (cx > fw - 36) tx0 -= cx - (fw - 36); }
    fb_set_clip(fx + 6, fy, fw - 12, 34);
    if (activo && modal_s1 > modal_s0) {
        int32_t x0 = tx0 + fm_pw(t, modal_s0), x1 = tx0 + fm_pw(t, modal_s1);
        fb_fill_rounded_rect(x0 - 1, fy + 6, x1 - x0 + 2, 22, 4, 0x00265E9A);
    }
    ftx(tx0, fy, 34, t, 14, 0x00FFFFFF, 0);
    if (activo && ((now / 530) & 1) == 0) fb_fill_rect((uint32_t)(tx0 + fm_pw(t, modal_caret) + 1), (uint32_t)(fy + 8), 2, 18, KC_ACC);
    fb_reset_clip();
}
static void fm_lote_dibuja(uint32_t mx, uint32_t my, uint32_t mw, uint64_t now)
{
    char t[64]; t[0] = 0;
    ap(t, sizeof t, "Renombrar "); ap_u(t, sizeof t, (uint64_t)FMI->lote_n); ap(t, sizeof t, " elementos");
    ftx((int32_t)mx + 22, (int32_t)my + 14, 24, t, 16, 0x00F8FAFC, 1);
    /* el selector de modo */
    int32_t sx = (int32_t)mx + 22, sy = (int32_t)my + LOTE_SEG_Y, sw = 300;
    fb_fill_rounded_rect(sx, sy, sw, 32, 16, 0x000F141F);
    for (int m = 0; m < 2; ++m) {
        int32_t x = sx + 3 + m * (sw / 2 - 3);
        const char *l = m ? "Reemplazar texto" : "Numerar";
        if (FMI->lote_modo == m) fb_fill_rounded_rect(x, sy + 3, sw / 2 - 3, 26, 13, KC_PRIMARY);
        ftx(x + (sw / 2 - 3 - ftw(l, 13)) / 2, sy + 3, 26, l, 13, FMI->lote_modo == m ? 0x00FFFFFF : KC_DIM, FMI->lote_modo == m);
    }
    /* los campos */
    int campos = FMI->lote_modo == FML_REEMPLAZAR ? 2 : 1;
    for (int c = 0; c < campos; ++c) {
        int32_t fx, fw; fm_lote_campo_rect(mx, mw, c, &fx, &fw);
        const char *lab = FMI->lote_modo == FML_NUMERAR ? "Nombre (se a\303\261ade 1, 2, 3...)" : (c ? "Cambiar por" : "Buscar");
        ftx(fx, (int32_t)my + LOTE_CAMPO_Y - 22, 18, lab, 12, KC_DIM, 0);
        int act = c == FMI->lote_campo;
        fm_lote_campo_dibuja(fx, (int32_t)my + LOTE_CAMPO_Y, fw, act ? modal_input : FMI->lote_otro, act, now);
    }
    /* como quedaran (los tres primeros) */
    int32_t y = (int32_t)my + LOTE_PREV_Y;
    ftx((int32_t)mx + 22, y, 18, "As\303\255 quedar\303\241n:", 12, KC_DIM, 0);
    y += 20;
    int k = 0, total = fm_lote_cuenta();
    for (int i = 0; i < file_count && k < 3; ++i) {
        struct fm_item *e = &file_list[i];
        if (!(e->marca & 1) || e->store == ST_VIRT) continue;
        char nn[256]; fm_lote_nombre(i, k, total, nn, sizeof nn);
        int32_t mitad = ((int32_t)mw - 44 - 24) / 2;
        ftx_fit((int32_t)mx + 22, y, 18, e->name, 12, KC_FAINT, 0, mitad);
        ftx((int32_t)mx + 22 + mitad + 4, y, 18, "\342\206\222", 12, KC_DIM, 0);
        ftx_fit((int32_t)mx + 22 + mitad + 24, y, 18, nn[0] ? nn : "?", 12, str_eq(nn, e->name) ? KC_DIM : 0x0086EFAC, 0, mitad);
        y += 19; k++;
    }
    if (total > 3) { char m[40]; m[0] = 0; ap(m, sizeof m, "y "); ap_u(m, sizeof m, (uint64_t)(total - 3)); ap(m, sizeof m, total - 3 == 1 ? " m\303\241s" : " m\303\241s"); ftx((int32_t)mx + 22, y, 18, m, 12, KC_FAINT, 0); }
    y = (int32_t)my + LOTE_PREV_Y + 20 + 3 * 19 + 20;
    if (modal_err[0]) ftx_fit((int32_t)mx + 22, y, 16, modal_err, 12, 0x00FCA5A5, 0, (int)mw - 44);
    else ftx((int32_t)mx + 22, y, 16, FMI->lote_modo == FML_REEMPLAZAR ? "Tab: el otro campo    Intro: renombrar    Esc: cancelar" : "Intro: renombrar    Esc: cancelar", 11, KC_FAINT, 0);
}
/* un clic dentro del dialogo (que no sea en los botones): 1 si era suyo */
static int fm_lote_click(uint32_t mx, uint32_t my, uint32_t mw, int32_t x, int32_t y)
{
    int32_t sx = (int32_t)mx + 22, sy = (int32_t)my + LOTE_SEG_Y;
    if (y >= sy && y < sy + 32 && x >= sx && x < sx + 300) {
        int m = x >= sx + 150 ? FML_REEMPLAZAR : FML_NUMERAR;
        if (m != FMI->lote_modo) fm_lote_modo(m);
        return 1;
    }
    if (y >= (int32_t)my + LOTE_CAMPO_Y && y < (int32_t)my + LOTE_CAMPO_Y + 34)
        for (int c = 0; c < (FMI->lote_modo == FML_REEMPLAZAR ? 2 : 1); ++c) {
            int32_t fx, fw; fm_lote_campo_rect(mx, mw, c, &fx, &fw);
            if (x >= fx && x < fx + fw) { fm_lote_campo(c); return 1; }
        }
    return 0;
}

/* ---- hacerlo ---- */
static int fm_renombra_item(struct fm_item *it, const char *nf)      /* lo mismo que Renombrar de uno en uno */
{
    if (it->store == ST_RAM && (!fm_puede(it->full_path) || !fm_puede(nf))) return -5;   /* SOMA_268_ACCESO */
    if (it->is_dir && it->store == ST_RAM && fm_es_unid(nf)) return vfs_unid_rename(it->full_path, nf);
    if (it->is_dir && it->store == ST_RAM) return fm_rename_ram_dir(it->full_path, nf);
    return fm_move(it->store, it->full_path, nf);
}
static int fm_renombra_ruta(int store, int es_dir, const char *de, const char *a)   /* para deshacer */
{
    if (es_dir && store == ST_RAM) return fm_es_unid(a) ? vfs_unid_rename(de, a) : fm_rename_ram_dir(de, a);
    return fm_move(store, de, a);
}
static void fm_lote_hazlo(void)
{
    static char nuevos[LOTE_MAX][256];
    static int idx[LOTE_MAX];
    if (!fm_lote_revisa()) { if (modal_err[0]) modal_mode = FM_MODAL_LOTE; else fm_say("No cambia ning\303\272n nombre"); return; }
    int total = fm_lote_cuenta(), n = 0;
    for (int i = 0; i < file_count && n < LOTE_MAX; ++i) {
        if (!(file_list[i].marca & 1) || file_list[i].store == ST_VIRT) continue;
        fm_lote_nombre(i, n, total, nuevos[n], sizeof nuevos[n]);
        idx[n++] = i;
    }
    /* dos pasos si algun nombre nuevo es el viejo de otro de la lista */
    int cruce = 0;
    for (int a = 0; a < n && !cruce; ++a)
        for (int b = 0; b < n; ++b)
            if (a != b && fml_igual(nuevos[a], file_list[idx[b]].name)) { cruce = 1; break; }
    undo_n = 0;
    int ok = 0, mal = 0;
    char parent[FM_PATH], nf[FM_PATH], tmp[FM_PATH];
    static char viejo[LOTE_MAX][FM_PATH];
    for (int k = 0; k < n; ++k) {
        struct fm_item *e = &file_list[idx[k]];
        str_copy(viejo[k], e->full_path, FM_PATH);
        if (str_eq(nuevos[k], e->name)) { idx[k] = -1; continue; }
        if (!cruce) continue;
        char tn[32]; tn[0] = 0; ap(tn, sizeof tn, ".soma-lote-"); ap_u(tn, sizeof tn, (uint64_t)k);
        fm_get_parent_folder(e->full_path, parent, sizeof parent);
        fm_build_path(parent, tn, tmp, sizeof tmp);
        if (fm_renombra_item(e, tmp) == 0) str_copy(e->full_path, tmp, FM_PATH);
        else { mal++; idx[k] = -1; }
    }
    for (int k = 0; k < n; ++k) {
        if (idx[k] < 0) continue;
        struct fm_item *e = &file_list[idx[k]];
        fm_get_parent_folder(e->full_path, parent, sizeof parent);
        fm_build_path(parent, nuevos[k], nf, sizeof nf);
        int rc = fm_renombra_item(e, nf);
        if (rc == 0) { ok++; fm_undo_push(e->store | (e->is_dir ? 0x80 : 0), viejo[k], nf); }
        else {
            mal++;
            if (cruce) fm_renombra_item(e, viejo[k]);                   /* vuelve a su nombre de antes */
        }
    }
    lib_dirty = 1; fm_reload();
    for (int k = 0; k < n; ++k) {                                      /* quedan seleccionados con sus nombres nuevos */
        int j = fm_find_item_index(nuevos[k]);
        if (j < 0) j = fm_find_item_index(fm_base(viejo[k]));
        if (j >= 0) { file_list[j].marca |= 1; if (k == 0) selected_idx = j; }
    }
    char m[120]; m[0] = 0;
    ap_u(m, sizeof m, (uint64_t)ok); ap(m, sizeof m, ok == 1 ? " renombrado" : " renombrados");
    if (mal) { ap(m, sizeof m, "; "); ap_u(m, sizeof m, (uint64_t)mal); ap(m, sizeof m, " no se pudieron"); }
    if (ok) ap(m, sizeof m, " (Ctrl+Z lo deshace)");
    fm_say(m);
}
