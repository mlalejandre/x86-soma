/* SOMA_PARCHE_024_TERM: ver term_core.h */
#include "term_core.h"

static char g_clip[TC_CLIP_MAX + 1];
static int g_clip_n;

/* SOMA_377_GITHUB: definiciones debiles (sin portapapeles no hacen nada; clipboard.c pone las buenas). Antes eran referencias
 * debiles sin definir, que en macOS no enlazan en la prueba del anfitrion. */
__attribute__((weak)) int clip_set_text(const char *t, uint32_t n) { (void)t; (void)n; return -1; }
__attribute__((weak)) const char *clip_text(uint32_t *n) { if (n) *n = 0; return 0; }
__attribute__((weak)) uint32_t clip_seq(void) { return 0; }
static uint32_t g_seen;

void tc_clip_set(const char *s, int n)
{
    if (n < 0) n = 0;
    if (n > TC_CLIP_MAX) n = TC_CLIP_MAX;
    for (int i = 0; i < n; ++i) g_clip[i] = s[i];
    g_clip[n] = 0; g_clip_n = n;
    /* SOMA_PARCHE_PORTAPAPELES: compartir con el portapapeles global */
    if (n > 0) { clip_set_text(g_clip, (uint32_t)n); g_seen = clip_seq(); }
}
const char *tc_clip_get(int *n)
{
    if (clip_seq() != g_seen) {      /* algo se copio en otra aplicacion */
        uint32_t m = 0; const char *t = clip_text(&m); g_seen = clip_seq();
        if (t && m) { if (m > TC_CLIP_MAX) m = TC_CLIP_MAX; for (uint32_t i = 0; i < m; ++i) g_clip[i] = t[i]; g_clip[m] = 0; g_clip_n = (int)m; }
    }
    if (n) *n = g_clip_n;
    return g_clip;
}

/* ---- recorrido de caracteres visibles de una linea cruda ---- */
struct walk { const char *r; int n, i; uint8_t fg, bold; };

static int walk_next(struct walk *w, struct tc_cell *c)
{
    while (w->i < w->n) {
        uint8_t ch = (uint8_t)w->r[w->i];
        if (ch == 27 && w->i + 1 < w->n && w->r[w->i + 1] == '[') {
            int j = w->i + 2;
            while (j < w->n && ((w->r[j] >= '0' && w->r[j] <= '9') || w->r[j] == ';')) j++;
            if (j < w->n && w->r[j] == 'm') {                      /* SGR: ESC [ n ; n ; ... m */
                int num = 0, have = 0;
                for (int k = w->i + 2; k <= j; ++k) {
                    char q = (k < j) ? w->r[k] : ';';
                    if (q == ';') {
                        int v = have ? num : 0;
                        if (v == 0) { w->fg = 0; w->bold = 0; }
                        else if (v == 1) w->bold = 1;
                        else if (v >= 30 && v <= 37) w->fg = (uint8_t)v;
                        else if (v == 39) w->fg = 0;
                        num = 0; have = 0;
                    } else { num = num * 10 + (q - '0'); have = 1; if (num > 1000) num = 1000; }
                }
            }
            w->i = (j < w->n) ? j + 1 : w->n;                      /* salta la secuencia (completa o cortada) */
            continue;
        }
        c->fg = w->fg; c->bold = w->bold;
        if (ch >= 0xC2 && ch <= 0xDF && w->i + 1 < w->n && ((uint8_t)w->r[w->i + 1] & 0xC0) == 0x80) {
            c->b[0] = (char)ch; c->b[1] = w->r[w->i + 1]; c->nb = 2; w->i += 2;
        } else {
            c->b[0] = (ch < 32 || ch == 127 || ch >= 0x80) ? (ch == '\t' ? ' ' : (ch >= 0x80 ? '?' : ' ')) : (char)ch;
            c->b[1] = 0; c->nb = 1; w->i += 1;
        }
        return 1;
    }
    return 0;
}

static void walk_init(struct walk *w, const struct tc_line *l) { w->r = l->raw; w->n = l->len; w->i = 0; w->fg = 0; w->bold = 0; }

static int count_vis(const char *raw, int len)
{
    struct walk w; w.r = raw; w.n = len; w.i = 0; w.fg = 0; w.bold = 0;
    struct tc_cell c; int n = 0;
    while (walk_next(&w, &c)) n++;
    return n;
}

/* ---- anillo ---- */
static struct tc_line *line_at(const struct term_core *t, int idx) { return (struct tc_line *)&t->lines[(t->first + idx) % TC_LINES]; }

void tc_init(struct term_core *t, int cols)
{
    t->first = 0; t->count = 0; t->next_id = 0; t->cols = cols < 1 ? 1 : cols; t->scroll = 0; t->sel_active = 0;
    t->sa_id = t->sb_id = 0; t->sa_col = t->sb_col = 0; t->head = 0;
}

void tc_clear(struct term_core *t)
{
    t->first = 0; t->count = 0; t->scroll = 0; t->sel_active = 0; t->head = 0;      /* los ids siguen creciendo */
}

int tc_vis_len(const struct term_core *t, int idx) { return (idx >= 0 && idx < t->count) ? line_at(t, idx)->vis : 0; }

int tc_rows_of(const struct term_core *t, int idx)
{
    int v = tc_vis_len(t, idx);
    if (v <= 0) return 1;
    return (v + t->cols - 1) / t->cols;
}

int tc_total_rows(const struct term_core *t)
{
    int s = 0;
    for (int i = 0; i < t->count; ++i) s += tc_rows_of(t, i);
    return s;
}

/* SOMA_652_PAGINA: filas visuales desde la linea de id absoluto `id` hasta el final (-1 si ya no esta en el anillo) */
int tc_rows_since(const struct term_core *t, uint32_t id)
{
    uint32_t primero = t->next_id - (uint32_t)t->count;
    if (id < primero || id >= t->next_id) return -1;
    int s = 0;
    for (int i = (int)(id - primero); i < t->count; ++i) s += tc_rows_of(t, i);
    return s;
}
/* SOMA_652_PAGINA: lo que hay que desplazar para que la linea `id` quede arriba de una vista de view_rows filas; 0 si todo cabe */
int tc_scroll_para(const struct term_core *t, uint32_t id, int view_rows)
{
    int r = tc_rows_since(t, id);
    if (r < 0 || view_rows < 1 || r <= view_rows) return 0;
    int m = tc_scroll_max(t, view_rows), s = r - view_rows;
    return s > m ? m : s;
}

/* ---- SOMA_680_MEMORIA: el anillo de bytes ---- */
static void drop_oldest(struct term_core *t)
{
    int dropped = tc_rows_of(t, 0);
    t->first = (t->first + 1) % TC_LINES; t->count--;
    if (t->scroll > 0) { t->scroll -= dropped; if (t->scroll < 0) t->scroll = 0; }
    if (t->count == 0) t->head = 0;
}
static int solapa(const struct term_core *t, const struct tc_line *l, uint32_t a, uint32_t b)
{
    if (!l->cap) return 0;
    uint32_t la = (uint32_t)(l->raw - t->arena), lb = la + l->cap;
    return la < b && a < lb;
}
/* sitio para need bytes; descarta las lineas mas viejas que esten en medio (y vacia alguna de en medio que se movio, 660) */
static char *reserva(struct term_core *t, uint32_t need)
{
    if (t->head + need > TC_ARENA) {                     /* vuelta al principio: lo del final es de la vuelta anterior (lo mas viejo) */
        uint32_t h = t->head;
        while (t->count > 0) { const struct tc_line *o = line_at(t, 0); if (!o->cap || (uint32_t)(o->raw - t->arena) >= h) drop_oldest(t); else break; }
        t->head = 0;
    }
    uint32_t a = t->head, b = a + need;
    while (t->count > 0 && (!line_at(t, 0)->cap || solapa(t, line_at(t, 0), a, b))) drop_oldest(t);
    for (int i = 1; i < t->count; i++) { struct tc_line *l = line_at(t, i); if (solapa(t, l, a, b)) { static char vacia[1]; l->cap = 0; l->len = 0; l->vis = 0; l->raw = vacia; } }   /* pisada: vacia */
    t->head = b;
    return t->arena + a;
}
static void pon_texto(struct term_core *t, struct tc_line *l, const char *raw, int n, uint32_t cap)
{
    (void)t;
    for (int i = 0; i < n; ++i) l->raw[i] = raw[i];
    l->raw[n] = 0; l->len = (uint16_t)n; l->vis = (uint16_t)count_vis(l->raw, n); l->cap = (uint16_t)cap;
}

void tc_add(struct term_core *t, const char *raw)
{
    int n = 0;
    while (raw && raw[n] && n < TC_RAW - 1) n++;
    if (t->count == TC_LINES) drop_oldest(t);            /* anillo lleno: se descarta la mas antigua */
    uint32_t cap = (uint32_t)n + 1;
    if (t->count == 0) t->head = 0;
    char *dst = reserva(t, cap);
    struct tc_line *l = line_at(t, t->count);
    l->raw = dst;
    pon_texto(t, l, raw, n, cap);
    t->count++; t->next_id++;
    if (t->scroll > 0) t->scroll += tc_rows_of(t, t->count - 1);   /* la vista no salta mientras el usuario mira mas arriba */
    if (t->count == 0) t->scroll = 0;
}

void tc_pop(struct term_core *t)
{
    if (t->count == 0) return;
    struct tc_line *l = line_at(t, t->count - 1);
    if (l->cap && (uint32_t)(l->raw - t->arena) + l->cap == t->head) t->head = (uint32_t)(l->raw - t->arena);   /* su sitio, libre */
    t->count--; t->next_id--;
    if (t->count == 0) { t->scroll = 0; t->head = 0; }
}

void tc_replace_last(struct term_core *t, const char *raw)
{
    if (t->count == 0) { tc_add(t, raw); return; }
    int before = tc_rows_of(t, t->count - 1);
    int n = 0;
    while (raw && raw[n] && n < TC_RAW - 1) n++;
    struct tc_line *l = line_at(t, t->count - 1);
    if ((uint32_t)n + 1 <= l->cap) pon_texto(t, l, raw, n, l->cap);
    else {                                                /* no cabe en su sitio (la linea del prompt crece): se vuelve a poner */
        int sc = t->scroll;
        tc_pop(t);
        t->scroll = 0; tc_add(t, raw); t->scroll = sc;
    }
    if (t->scroll > 0) t->scroll += tc_rows_of(t, t->count - 1) - before;     /* la vista no salta */
    if (t->scroll < 0) t->scroll = 0;
}

void tc_set_cols(struct term_core *t, int cols)
{
    if (cols < 1) cols = 1;
    if (cols == t->cols) return;
    t->cols = cols;
    int tr = tc_total_rows(t);
    if (t->scroll > tr) t->scroll = tr;
}

int tc_scroll_max(const struct term_core *t, int view_rows)
{
    int m = tc_total_rows(t) - view_rows;
    return m > 0 ? m : 0;
}

void tc_scroll_set(struct term_core *t, int scroll, int view_rows)
{
    int m = tc_scroll_max(t, view_rows);
    if (scroll < 0) scroll = 0;
    if (scroll > m) scroll = m;
    t->scroll = scroll;
}

void tc_scroll_by(struct term_core *t, int delta, int view_rows) { tc_scroll_set(t, t->scroll + delta, view_rows); }

int tc_screen_row(const struct term_core *t, int view_rows, int row, int *idx, int *sub)
{
    if (row < 0 || row >= view_rows) return 0;
    int total = tc_total_rows(t);
    int g;
    if (total <= view_rows) g = row;                   // cabe todo: el contenido empieza arriba
    else g = (total - 1 - t->scroll) - (view_rows - 1) + row;   // si no, se cuenta desde la ultima fila visible
    if (g < 0 || g >= total) return 0;
    int acc = 0;
    for (int i = 0; i < t->count; ++i) {
        int r = tc_rows_of(t, i);
        if (g < acc + r) { *idx = i; *sub = g - acc; return 1; }
        acc += r;
    }
    return 0;
}

int tc_row_cells(const struct term_core *t, int idx, int sub, struct tc_cell *out, int max)
{
    if (idx < 0 || idx >= t->count || sub < 0) return 0;
    const struct tc_line *l = line_at(t, idx);
    struct walk w; walk_init(&w, l);
    struct tc_cell c; int pos = 0, n = 0, start = sub * t->cols, end = start + t->cols;
    while (walk_next(&w, &c)) {
        if (pos >= end) break;
        if (pos >= start && n < max) out[n++] = c;
        pos++;
    }
    return n;
}

int tc_thumb(const struct term_core *t, int view_rows, int track_h, int min_thumb, int *thumb_y, int *thumb_h)
{
    int total = tc_total_rows(t);
    if (total <= view_rows || track_h <= 0 || view_rows <= 0) return 0;
    int h = (int)((int64_t)track_h * view_rows / total);
    if (h < min_thumb) h = min_thumb;
    if (h > track_h) h = track_h;
    int range = track_h - h, maxs = total - view_rows;
    int from_top = maxs - (t->scroll > maxs ? maxs : t->scroll);
    int y = maxs > 0 ? (int)((int64_t)range * from_top / maxs) : 0;
    *thumb_y = y; *thumb_h = h;
    return 1;
}

int tc_scroll_from_thumb(const struct term_core *t, int view_rows, int track_h, int min_thumb, int thumb_y)
{
    int ty, th;
    if (!tc_thumb(t, view_rows, track_h, min_thumb, &ty, &th)) return 0;
    int range = track_h - th, maxs = tc_total_rows(t) - view_rows;
    if (thumb_y < 0) thumb_y = 0;
    if (thumb_y > range) thumb_y = range;
    int from_top = range > 0 ? (int)((int64_t)thumb_y * maxs / range) : 0;
    return maxs - from_top;
}

/* ---- seleccion ---- */
static int id_to_idx(const struct term_core *t, uint32_t id)
{
    uint32_t oldest = t->next_id - (uint32_t)t->count;
    if (id < oldest) return -1;
    uint32_t i = id - oldest;
    return i < (uint32_t)t->count ? (int)i : -2;
}
static uint32_t idx_to_id(const struct term_core *t, int idx) { return t->next_id - (uint32_t)t->count + (uint32_t)idx; }

int tc_hit(const struct term_core *t, int view_rows, int row, int col, int *idx, int *vcol)
{
    int i, sub;
    if (!tc_screen_row(t, view_rows, row, &i, &sub)) return 0;
    int v = tc_vis_len(t, i);
    int c = sub * t->cols + (col < 0 ? 0 : col);
    if (c > v) c = v;
    *idx = i; *vcol = c;
    return 1;
}

void tc_sel_begin(struct term_core *t, int idx, int vcol)
{
    t->sa_id = t->sb_id = idx_to_id(t, idx); t->sa_col = t->sb_col = vcol; t->sel_active = 1;
}
void tc_sel_extend(struct term_core *t, int idx, int vcol)
{
    if (!t->sel_active) { tc_sel_begin(t, idx, vcol); return; }
    t->sb_id = idx_to_id(t, idx); t->sb_col = vcol;
}
void tc_sel_clear(struct term_core *t) { t->sel_active = 0; }

static void ordered(const struct term_core *t, uint32_t *i0, int *c0, uint32_t *i1, int *c1)
{
    int swap = (t->sa_id > t->sb_id) || (t->sa_id == t->sb_id && t->sa_col > t->sb_col);
    if (swap) { *i0 = t->sb_id; *c0 = t->sb_col; *i1 = t->sa_id; *c1 = t->sa_col; }
    else { *i0 = t->sa_id; *c0 = t->sa_col; *i1 = t->sb_id; *c1 = t->sb_col; }
}

static int is_word_char(const struct tc_cell *c)
{
    if (c->nb == 2) return 1;
    char x = c->b[0];
    return (x >= '0' && x <= '9') || (x >= 'a' && x <= 'z') || (x >= 'A' && x <= 'Z') || x == '_' || x == '-' || x == '.' || x == '/' || x == ':' || x == '~' || x == '@';
}

void tc_select_word(struct term_core *t, int idx, int vcol)
{
    if (idx < 0 || idx >= t->count) return;
    const struct tc_line *l = line_at(t, idx);
    int n = l->vis;
    if (n == 0) return;
    if (vcol >= n) vcol = n - 1;
    if (vcol < 0) vcol = 0;
    struct walk w; walk_init(&w, l);
    struct tc_cell c; int pos = 0, a = vcol, b = vcol, cls = -1;
    static struct tc_cell cells[TC_RAW];
    while (walk_next(&w, &c) && pos < TC_RAW) cells[pos++] = c;
    cls = is_word_char(&cells[vcol]);
    while (a > 0 && is_word_char(&cells[a - 1]) == cls) a--;
    while (b < n - 1 && is_word_char(&cells[b + 1]) == cls) b++;
    t->sa_id = t->sb_id = idx_to_id(t, idx); t->sa_col = a; t->sb_col = b + 1 > n ? n : b; t->sel_active = 1;
}

void tc_select_line(struct term_core *t, int idx)
{
    if (idx < 0 || idx >= t->count) return;
    int n = tc_vis_len(t, idx);
    t->sa_id = t->sb_id = idx_to_id(t, idx); t->sa_col = 0; t->sb_col = n > 0 ? n - 1 : 0; t->sel_active = n > 0;
}

void tc_select_all(struct term_core *t)
{
    if (t->count == 0) { t->sel_active = 0; return; }
    t->sa_id = idx_to_id(t, 0); t->sa_col = 0;
    t->sb_id = idx_to_id(t, t->count - 1);
    int n = tc_vis_len(t, t->count - 1); t->sb_col = n > 0 ? n - 1 : 0;
    t->sel_active = 1;
}

int tc_is_selected(const struct term_core *t, int idx, int vcol)
{
    if (!t->sel_active || idx < 0 || idx >= t->count) return 0;
    uint32_t i0, i1; int c0, c1;
    ordered(t, &i0, &c0, &i1, &c1);
    uint32_t id = idx_to_id(t, idx);
    if (id < i0 || id > i1) return 0;
    if (id == i0 && vcol < c0) return 0;
    if (id == i1 && vcol > c1) return 0;
    return vcol < tc_vis_len(t, idx);
}

int tc_sel_text(const struct term_core *t, char *out, int max)
{
    if (!t->sel_active || max <= 0) { if (max > 0) out[0] = 0; return 0; }
    uint32_t i0, i1; int c0, c1;
    ordered(t, &i0, &c0, &i1, &c1);
    int n = 0;
    for (uint32_t id = i0; id <= i1; ++id) {
        int idx = id_to_idx(t, id);
        if (idx < 0) continue;
        if (idx == -2) break;
        const struct tc_line *l = line_at(t, idx);
        struct walk w; walk_init(&w, l);
        struct tc_cell c; int pos = 0;
        int from = (id == i0) ? c0 : 0, to = (id == i1) ? c1 : 0x7FFFFFFF;
        int line_start = n;
        while (walk_next(&w, &c)) {
            if (pos >= from && pos <= to) {
                for (int k = 0; k < c.nb; ++k) if (n < max - 1) out[n++] = c.b[k];
            }
            pos++;
        }
        while (n > line_start && out[n - 1] == ' ' && id != i1) n--;       /* sin espacios sobrantes al final de cada linea */
        if (id != i1 && n < max - 1) out[n++] = '\n';
        if (id == 0xFFFFFFFFu) break;
    }
    out[n] = 0;
    return n;
}

/* SOMA_660_BLOQUES: cambiar una linea ya escrita (el eco de una orden, al acabar) y el texto de un tramo de lineas */
int tc_replace_id(struct term_core *t, uint32_t id, const char *raw)
{
    int idx = id_to_idx(t, id);
    if (idx < 0) return 0;
    int n = 0;
    while (raw && raw[n] && n < TC_RAW - 1) n++;
    struct tc_line *l = line_at(t, idx);
    if ((uint32_t)n + 1 <= l->cap) { pon_texto(t, l, raw, n, l->cap); return 1; }
    if (idx == t->count - 1) { int sc = t->scroll; tc_pop(t); t->scroll = 0; tc_add(t, raw); t->scroll = sc; return 1; }
    /* SOMA_680_MEMORIA: crece y no es la ultima: a un sitio nuevo (copia antes: reserva puede reutilizar su sitio) */
    static char tmp[TC_RAW]; for (int i = 0; i < n; ++i) tmp[i] = raw[i];
    char *dst = reserva(t, (uint32_t)n + 1);
    idx = id_to_idx(t, id);
    if (idx < 0) return 0;
    l = line_at(t, idx);
    l->raw = dst; pon_texto(t, l, tmp, n, (uint32_t)n + 1);
    return 1;
}
const char *tc_raw_id(const struct term_core *t, uint32_t id)
{
    int idx = id_to_idx(t, id);
    return idx < 0 ? 0 : line_at(t, idx)->raw;
}
int tc_text_range(const struct term_core *t, uint32_t id0, uint32_t id1, char *out, int max)
{
    int n = 0;
    if (max <= 0) return 0;
    for (uint32_t id = id0; id < id1; ++id) {
        int idx = id_to_idx(t, id);
        if (idx == -1) continue;
        if (idx < 0) break;
        const struct tc_line *l = line_at(t, idx);
        struct walk w; walk_init(&w, l);
        struct tc_cell c; int ini = n;
        while (walk_next(&w, &c)) for (int k = 0; k < c.nb; ++k) if (n < max - 1) out[n++] = c.b[k];
        while (n > ini && out[n - 1] == ' ') n--;
        if (n < max - 1) out[n++] = '\n';
    }
    while (n > 0 && out[n - 1] == '\n') n--;
    out[n] = 0;
    return n;
}

/* SOMA_670_BUSCAR: buscar texto en lo que hay en la Terminal (sin mayusculas en ASCII). Hacia atras desde la linea antes_de
 * (exclusiva; 0xFFFFFFFF = desde el final): la linea y la columna (visible) de la ultima coincidencia. 1 si hay. */
static char tb_min(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
static int tb_en_linea(const struct tc_line *l, const char *q, int desde_fin, int *col)
{
    char vis[TC_RAW]; int pos[TC_RAW]; int n = 0, c = 0;
    struct walk w; walk_init(&w, l); struct tc_cell ce;
    while (walk_next(&w, &ce)) { for (int k = 0; k < ce.nb && n < TC_RAW - 1; ++k) { vis[n] = ce.b[k]; pos[n] = c; n++; } c++; }
    vis[n] = 0;
    int ql = 0; while (q[ql]) ql++;
    int hallado = -1;
    for (int i = 0; i + ql <= n; i++) {
        int j = 0; while (j < ql && tb_min(vis[i + j]) == tb_min(q[j])) j++;
        if (j == ql) { hallado = i; if (!desde_fin) break; }
    }
    if (hallado < 0) return 0;
    *col = pos[hallado];
    return 1;
}
int tc_busca(const struct term_core *t, const char *q, uint32_t antes_de, uint32_t *id, int *col)
{
    if (!q || !q[0] || !t->count) return 0;
    uint32_t primero = t->next_id - (uint32_t)t->count;
    uint32_t desde = antes_de > t->next_id ? t->next_id : antes_de;
    for (uint32_t i = desde; i-- > primero; ) {
        int c;
        if (tb_en_linea(line_at(t, (int)(i - primero)), q, 1, &c)) { *id = i; *col = c; return 1; }
    }
    return 0;
}
int tc_cuenta(const struct term_core *t, const char *q)
{
    int n = 0, c;
    if (!q || !q[0]) return 0;
    for (int i = 0; i < t->count; i++) if (tb_en_linea(line_at(t, i), q, 0, &c)) n++;
    return n;
}
