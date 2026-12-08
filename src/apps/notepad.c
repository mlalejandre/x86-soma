#include "acceso.h"      /* SOMA_363_ACCESO */
#include "notepad.h"
#include "fb.h"
#include "gui_font.h"
#include "fs.h"
#include "console.h"
#include "mem.h"
#include "clipboard.h"
#include "mouse.h"
#include "gui.h"
#include "web_font.h"
#include "settings.h"
#include "sysicon.h"      /* SOMA_255: iconos vectoriales y botones */
#include "textfield.h"    /* SOMA_255: campo de la barra de busqueda */
int keyboard_last_mods(void);

/* SOMA_PARCHE_028_UI: el raton llega por eventos reales de la GUI (notepad_handle_click / notepad_mouse). Antes se
 * consultaban mouse_get_x()/mouse_get_y(), que en este kernel son los valores fijos de relleno de la maquina virtual
 * (640,360): por eso la seleccion saltaba al centro de la pantalla y el menu contextual no salia bajo el puntero. */
extern void gui_open_browser(const char *path) __attribute__((weak));
uint64_t timer_get_uptime_ms(void);

#define NP_MAX_SIZE 131072                 /* PARCHE 087: 128 KiB (antes 16 KiB, el tope de RamFS) */

/* Seleccion de texto y arrastre del raton */
static int32_t np_mx = -1, np_my = -1;  /* ultima posicion REAL del puntero (la da la GUI) */
static int np_prev_left = 0;
static int np_hover_btn = -1;

/* Estado para acentos y teclas muertas (Dead Keys) */

/* SOMA Live Typewriter Hook (IA) */

/* Geometria visual */
#define NP_TOOLBAR_H   40
#define NP_CRUMB_H     26
#define NP_STATUS_H    26
#define NP_GUTTER_W    52
#define NP_CELL_W      8
#define NP_LINE_H      18
#define NP_PAD_X       10
#define NP_PAD_Y       8
#define NP_SB_W        12
#define NP_EM          13
#define NP_BASE        13

/* Paleta */
#define NC_BG        0x000B0E14
#define NC_BAR       0x00141926
#define NC_BAR2      0x000F131D
#define NC_LINE      0x00212938
#define NC_GUTTER    0x000D1119
#define NC_GUT_TXT   0x00485670
#define NC_TXT       0x00E2E8F0
#define NC_DIM       0x008A97AD
#define NC_ACCENT    0x0038BDF8
#define NC_SEL       0x00214E86
#define NC_CURLINE   0x00121722
#define NC_HOVER     0x00232C3F
#define NC_MATCH     0x00544411   /* SOMA_255: coincidencias de la busqueda */
#define NP_FIND_H    36

/* -------------------------------------------------------------------------
 * MENU CONTEXTUAL FLOTANTE (clic derecho)
 * ------------------------------------------------------------------------- */
#define CTX_W       252
#define CTX_ITEM_H  26
#define CTX_SEP_H   9
#define CTX_PAD     6
enum { MI_CUT = 0, MI_COPY, MI_PASTE, MI_DEL, MI_ALL, MI_LINE, MI_OPEN, MI_SAVE, MI_BROWSER, MI_SPEAK, MI_UNDO, MI_REDO, MI_FIND };
struct np_mi { const char *label; const char *key; int id; };
static const struct np_mi np_menu[] = {
    { "Deshacer",             "Ctrl+Z", MI_UNDO },
    { "Rehacer",              "Ctrl+Mayús+Z", MI_REDO },
    { 0, 0, -1 },
    { "Cortar",               "Ctrl+X", MI_CUT },
    { "Copiar",               "Ctrl+C", MI_COPY },
    { "Pegar",                "Ctrl+V", MI_PASTE },
    { "Eliminar",             "Supr",   MI_DEL },
    { 0, 0, -1 },
    { "Seleccionar todo",     "Ctrl+A", MI_ALL },
    { "Seleccionar l\xC3\xADnea", 0,    MI_LINE },
    { "Buscar...",            "Ctrl+F", MI_FIND },
    { 0, 0, -1 },
    { "Abrir archivo...",     "Ctrl+O", MI_OPEN },
    { "Guardar",              "Ctrl+S", MI_SAVE },
    { "Abrir en el navegador", "Ctrl+B", MI_BROWSER },
#if defined(__x86_64__)
    { 0, 0, -1 },
    { "Leer en voz alta",     0,        MI_SPEAK },                 /* SOMA_247_HABLA: la seleccion o todo el texto */
#endif
};
#define CTX_N ((int)(sizeof(np_menu) / sizeof(np_menu[0])))

/* -------------------------------------------------------------------------
 * MODAL DE ARCHIVOS (OPEN / SAVE AS)
 * ------------------------------------------------------------------------- */
enum np_dialog_mode {
    NP_DLG_NONE = 0,
    NP_DLG_OPEN,
    NP_DLG_SAVE_AS
};


#define DLG_MAX_FILES 64
struct dlg_item {
    char name[48];
    uint32_t size;
    int is_dir;
};
static char ram_buf[4096];

/* SOMA_211_NOTAS: varias ventanas del Bloc de notas. Todo lo que es de un documento (texto, ruta, cursor, seleccion, menu,
 * dialogo de abrir/guardar...) vive en una instancia; la GUI elige la de cada ventana con notepad_select() antes de dibujarla
 * o de pasarle eventos. Elegir es cambiar un puntero: no se copia el texto. La instancia 1 usa la memoria estatica de siempre;
 * las demas se reservan al abrir la ventana y se liberan al cerrarla. */
/* SOMA_255: historial de deshacer/rehacer. Cada registro es una insercion o un borrado de un tramo de texto; las teclas
 * seguidas se funden en un solo registro (una palabra = un paso) y reemplazar una seleccion deshace de una vez. */
#define UH_MAX   192
#define UH_POOL  24576
struct uh_rec { uint32_t pos, len, off; uint8_t kind, link; };   /* kind 0 = insercion, 1 = borrado; link = se deshace junto al anterior */
struct np_inst {
    char np_text[NP_MAX_SIZE];
    uint32_t np_len, np_cursor;
    char np_path[128];
    int np_scroll;
    char np_status[64];
    int np_dirty;
    int np_sel, np_dragging, np_sel_mode;
    uint32_t np_anchor_lo, np_anchor_hi;
    int np_click_count;
    uint64_t np_last_click_time;
    int32_t np_last_click_x, np_last_click_y;
    int np_swallow_click, np_sb_drag, np_sb_grab;
    uint64_t np_caret_t;
    int np_goal_col, np_dead_key;
    uint8_t np_utf8_lead;
    int np_follow, np_live;
    const char *np_live_src;
    uint32_t np_live_len, np_live_pos;
    int np_ctx_open; int32_t np_ctx_x, np_ctx_y; int np_ctx_hover;
    enum np_dialog_mode dlg_mode;
    char dlg_folder[128], dlg_filename[64];
    uint32_t dlg_filename_len;
    struct dlg_item dlg_items[DLG_MAX_FILES];
    int dlg_item_count, dlg_sel_idx, dlg_scroll;
    uint64_t dlg_last_click;
    uint32_t np_cols_last;
    int np_named;                      /* 1 = la ruta es la de un archivo abierto o guardado */
    struct uh_rec uh[UH_MAX]; uint32_t uh_n, uh_tot, uh_pool; int uh_link_next;
    uint8_t uh_data[UH_POOL];
    int find_open, find_focus; char fq[64]; struct tfield fq_tf;
};
#define NP_INST_MAX 8
static struct np_inst np_inst1 = {
    .np_path = "/usuario/Documentos/notas.txt", .np_status = "Listo", .np_sel = -1, .np_goal_col = -1, .np_ctx_hover = -1,
    .dlg_mode = NP_DLG_NONE, .dlg_folder = "/usuario/Documentos", .dlg_filename = "notas.txt", .dlg_filename_len = 9, .dlg_sel_idx = -1,
};
static struct np_inst *np_insts[NP_INST_MAX + 1] = { 0, &np_inst1 };
static struct np_inst *NP = &np_inst1;
#define np_text (NP->np_text)
#define np_len (NP->np_len)
#define np_cursor (NP->np_cursor)
#define np_path (NP->np_path)
#define np_scroll (NP->np_scroll)
#define np_status (NP->np_status)
#define np_dirty (NP->np_dirty)
#define np_sel (NP->np_sel)
#define np_dragging (NP->np_dragging)
#define np_sel_mode (NP->np_sel_mode)
#define np_anchor_lo (NP->np_anchor_lo)
#define np_anchor_hi (NP->np_anchor_hi)
#define np_click_count (NP->np_click_count)
#define np_last_click_time (NP->np_last_click_time)
#define np_last_click_x (NP->np_last_click_x)
#define np_last_click_y (NP->np_last_click_y)
#define np_swallow_click (NP->np_swallow_click)
#define np_sb_drag (NP->np_sb_drag)
#define np_sb_grab (NP->np_sb_grab)
#define np_caret_t (NP->np_caret_t)
#define np_goal_col (NP->np_goal_col)
#define np_dead_key (NP->np_dead_key)
#define np_utf8_lead (NP->np_utf8_lead)
#define np_follow (NP->np_follow)
#define np_live (NP->np_live)
#define np_live_src (NP->np_live_src)
#define np_live_len (NP->np_live_len)
#define np_live_pos (NP->np_live_pos)
#define np_ctx_open (NP->np_ctx_open)
#define np_ctx_x (NP->np_ctx_x)
#define np_ctx_y (NP->np_ctx_y)
#define np_ctx_hover (NP->np_ctx_hover)
#define dlg_mode (NP->dlg_mode)
#define dlg_folder (NP->dlg_folder)
#define dlg_filename (NP->dlg_filename)
#define dlg_filename_len (NP->dlg_filename_len)
#define dlg_items (NP->dlg_items)
#define dlg_item_count (NP->dlg_item_count)
#define dlg_sel_idx (NP->dlg_sel_idx)
#define dlg_scroll (NP->dlg_scroll)
#define dlg_last_click (NP->dlg_last_click)
#define np_cols_last (NP->np_cols_last)
#define np_named (NP->np_named)
#define np_uh (NP->uh)
#define np_uh_n (NP->uh_n)
#define np_uh_tot (NP->uh_tot)
#define np_uh_pool (NP->uh_pool)
#define np_uh_link_next (NP->uh_link_next)
#define np_uh_data (NP->uh_data)
#define np_find_open (NP->find_open)
#define np_find_focus (NP->find_focus)
#define np_fq (NP->fq)
#define np_fq_tf (NP->fq_tf)

/* -------------------------------------------------------------------------
 * Utilidades de Cadena y Codificación UTF-8
 * ------------------------------------------------------------------------- */
static void str_copy(char *dst, const char *src, uint32_t max) {
    uint32_t i = 0;
    while (src && src[i] && i + 1 < max) { dst[i] = src[i]; i++; }
    if (max > 0) dst[i] = '\0';
}

static int str_eq(const char *a, const char *b) {
    while (*a && *b) { if (*a != *b) return 0; a++; b++; }
    return (*a == *b);
}

static uint32_t str_len(const char *s) {
    uint32_t n = 0; while (s && s[n]) n++; return n;
}

static int str_starts_with(const char *s, const char *prefix) {
    if (!s || !prefix) return 0;
    while (*prefix) { if (*s++ != *prefix++) return 0; }
    return 1;
}

static void ap(char *buf, uint32_t max, const char *s) {
    uint32_t l = str_len(buf);
    while (s && *s && l + 1 < max) buf[l++] = *s++;
    buf[l] = '\0';
}

static const char *get_filename_part(const char *p) {
    if (!p || !*p) return "nuevo.txt";
    const char *last = p;
    while (*p) { if (*p == '/' || *p == '\\') last = p + 1; p++; }
    return (*last != '\0') ? last : "notas.txt";
}

static void u32_to_str(uint32_t val, char *buf) {
    char tmp[12]; int n = 0;
    if (val == 0) { buf[0] = '0'; buf[1] = '\0'; return; }
    while (val > 0) { tmp[n++] = '0' + (val % 10); val /= 10; }
    uint32_t len = 0;
    while (n > 0) buf[len++] = tmp[--n];
    buf[len] = '\0';
}

static void path_join(const char *dir, const char *file, char *out, uint32_t max) {
    uint32_t p = 0;
    while (dir && dir[p] && p + 1 < max) { out[p] = dir[p]; p++; }
    if (p > 0 && out[p - 1] != '/' && p + 1 < max) out[p++] = '/';
    uint32_t fp = 0;
    while (file && file[fp] && p + 1 < max) out[p++] = file[fp++];
    out[p] = '\0';
}

static int utf8_charlen(uint8_t c) {
    if (c < 0x80) return 1;
    if ((c & 0xE0) == 0xC0) return 2;
    if ((c & 0xF0) == 0xE0) return 3;
    if ((c & 0xF8) == 0xF0) return 4;
    return 1;
}

static uint32_t utf8_next(const char *s, uint32_t pos, uint32_t max) {
    if (pos >= max) return max;
    int len = utf8_charlen((uint8_t)s[pos]);
    if (pos + len > max) return max;
    return pos + len;
}

static uint32_t utf8_prev(const char *s, uint32_t pos) {
    if (pos == 0) return 0;
    pos--;
    while (pos > 0 && ((uint8_t)s[pos] & 0xC0) == 0x80) pos--;
    return pos;
}

/* -------------------------------------------------------------------------
 * Gestión del Explorador de Archivos Modal
 * ------------------------------------------------------------------------- */
static int np_es_persona(const char *f) { return acceso_ruta_ok(f); }       /* SOMA_363_ACCESO: /usuario o /usb */
static const char *np_ram_list_begin(void) {
    int len = vfs_format_list_ext(1, np_es_persona(dlg_folder) ? dlg_folder : 0, ram_buf, sizeof(ram_buf) - 1);
    if (len <= 0) return 0;
    ram_buf[len] = '\0';
    const char *p = ram_buf;
    if (p[0] == 'A' && p[1] == 'r') { while (*p && *p != ':') p++; if (*p == ':') p++; }
    return p;
}

static int np_ram_next(const char **pp, char *out, uint32_t max) {
    const char *p = *pp;
    while (*p == ' ' || *p == ',') p++;
    if (!*p) { *pp = p; return 0; }
    uint32_t k = 0;
    while (*p && *p != ',') { if (k + 1 < max) out[k++] = *p; p++; }
    out[k] = '\0'; *pp = p;
    return 1;
}

static void dlg_refresh_files(void) {
    dlg_item_count = 0;
    dlg_sel_idx = -1;
    dlg_scroll = 0;

    if (!str_eq(dlg_folder, "/") && !str_eq(dlg_folder, "/usuario") && !str_eq(dlg_folder, "/usb")) {   /* SOMA_363: no se sale de lo de la persona */
        str_copy(dlg_items[dlg_item_count].name, "..", sizeof(dlg_items[0].name));
        dlg_items[dlg_item_count].is_dir = 1;
        dlg_items[dlg_item_count].size = 0;
        dlg_item_count++;
    }

    uint32_t fol_len = str_len(dlg_folder);
    int is_root = str_eq(dlg_folder, "/");
    const char *p = np_ram_list_begin();
    char fname[80];

    while (p && dlg_item_count < DLG_MAX_FILES && np_ram_next(&p, fname, sizeof(fname))) {
        const char *rel = 0;
        if (is_root) {
            if (fname[0] == '/') rel = fname + 1;
        } else if (str_starts_with(fname, dlg_folder) && fname[fol_len] == '/') {
            rel = fname + fol_len + 1;
        }
        if (!rel || !*rel) continue;

        const char *slash = 0;
        for (const char *s = rel; *s; ++s) { if (*s == '/') { slash = s; break; } }
        if (slash) {
            char dname[48];
            uint32_t dl = (uint32_t)(slash - rel);
            if (dl >= sizeof(dname)) dl = sizeof(dname) - 1;
            for (uint32_t k = 0; k < dl; ++k) dname[k] = rel[k];
            dname[dl] = '\0';

            int dup = 0;
            for (int k = 0; k < dlg_item_count; ++k) {
                if (dlg_items[k].is_dir && str_eq(dlg_items[k].name, dname)) { dup = 1; break; }
            }
            if (!dup && dlg_item_count < DLG_MAX_FILES) {
                str_copy(dlg_items[dlg_item_count].name, dname, sizeof(dlg_items[0].name));
                dlg_items[dlg_item_count].is_dir = 1;
                dlg_items[dlg_item_count].size = 0;
                dlg_item_count++;
            }
        } else if (!str_eq(rel, ".dir")) {
            str_copy(dlg_items[dlg_item_count].name, rel, sizeof(dlg_items[0].name));
            dlg_items[dlg_item_count].is_dir = 0;
            char full[128];
            path_join(dlg_folder, rel, full, sizeof(full));
            char tmp[8];
            int sz = vfs_read(full, tmp, 1);
            dlg_items[dlg_item_count].size = (sz >= 0) ? 1 : 0;
            dlg_item_count++;
        }
    }
}

static void dlg_open_folder(const char *folder) {
    str_copy(dlg_folder, folder, sizeof(dlg_folder));
    if (!dlg_folder[0]) str_copy(dlg_folder, "/", sizeof(dlg_folder));
    dlg_refresh_files();
}

static void dlg_go_up(void) {
    if (str_eq(dlg_folder, "/") || str_eq(dlg_folder, "/usuario") || str_eq(dlg_folder, "/usb")) return;
    uint32_t len = str_len(dlg_folder);
    while (len > 1 && dlg_folder[len - 1] == '/') len--;
    int slash = -1;
    for (int i = (int)len - 1; i >= 0; --i) {
        if (dlg_folder[i] == '/') { slash = i; break; }
    }
    if (slash <= 0) str_copy(dlg_folder, "/", sizeof(dlg_folder));
    else { dlg_folder[slash] = '\0'; }
    dlg_refresh_files();
}

/* Abrir por defecto la carpeta de documentos donde residen los .txt */
static void dlg_open_documents_folder(void) {
    if (np_es_persona(dlg_folder) && !str_eq(dlg_folder, "/usb")) { dlg_refresh_files(); return; }   /* SOMA_363_ACCESO: la ultima carpeta usada */
    acceso_carpeta(ACC_DOCUMENTOS, dlg_folder, sizeof(dlg_folder));
    dlg_refresh_files();
}
/* SOMA_363_ACCESO: documento nuevo: /usuario/Documentos/notas.txt (o /tmp sin unidad) */
static void np_ruta_nueva(char *o, uint32_t cap) { acceso_carpeta(ACC_DOCUMENTOS, o, cap); ap(o, cap, "/notas.txt"); }

/* -------------------------------------------------------------------------
 * Ciclo de Vida y Persistencia
 * ------------------------------------------------------------------------- */
/* SOMA_550_NOTAS_QUIETAS: version de lo que se ve (copia de la ventana y latido del escritorio, SOMA_545). Sube con cada llamada
 * que puede cambiar el dibujo (al cargar un archivo, antes y despues: leer del disco puede ceder la CPU, SOMA_549) y le suma la
 * fase del parpadeo del cursor de la ventana activa (530 ms) y, con un dialogo abierto, la de su campo (400 ms), con las mismas
 * formulas que notepad_render_window. */
static volatile uint32_t np_ver = 1;
uint32_t notepad_version(void);
void notepad_init(void) {
    ++np_ver;                                                     /* SOMA_550_NOTAS_QUIETAS */

    np_named = 0;
    np_follow = 0;
    np_live = 0;
    np_len = 0;
    np_cursor = 0;
    np_scroll = 0;
    np_dirty = 0;
    np_sel = -1;
    np_dragging = 0;
    np_sel_mode = 0;
    np_click_count = 0;
    np_swallow_click = 0;
    np_sb_drag = 0;
    np_hover_btn = -1;
    np_goal_col = -1;
    np_ctx_hover = -1;
    np_dead_key = 0;
    np_utf8_lead = 0;
    np_ctx_open = 0;
    np_uh_n = np_uh_tot = np_uh_pool = 0; np_uh_link_next = 0; np_find_open = 0; np_find_focus = 0;   /* SOMA_255 */
    dlg_mode = NP_DLG_NONE;
    np_text[0] = '\0';
    str_copy(np_status, "Nuevo documento", sizeof(np_status));
}

static void np_carga(const char *path) {                    /* SOMA_550_NOTAS_QUIETAS: antes notepad_load_file (abajo, con la version) */
    notepad_init();
    np_named = 1, str_copy(np_path, path, sizeof(np_path));

    int r = vfs_read(np_path, np_text, NP_MAX_SIZE - 1);
    if (r >= 0) {
        np_len = (uint32_t)r;
        np_text[np_len] = '\0';
        np_cursor = 0;                 /* SOMA_PARCHE_028_UI: al abrir, el cursor al principio del documento */
        np_scroll = 0;
        np_dirty = 0;
        str_copy(np_status, "Archivo cargado", sizeof(np_status));
    } else {
        str_copy(np_status, "Nuevo documento (sin guardar)", sizeof(np_status));
    }
}

/* SOMA_255: "Guardar como": el cuadro de archivos con el nombre actual */
static void np_saveas_dialog(void)
{
    dlg_mode = NP_DLG_SAVE_AS;
    str_copy(dlg_filename, get_filename_part(np_path), sizeof(dlg_filename));
    dlg_filename_len = str_len(dlg_filename);
    dlg_open_documents_folder();
}
/* SOMA_255: "Nuevo" ya no deja la ruta del documento anterior (guardar sobrescribia el archivo viejo sin avisar) y,
 * si hay cambios sin guardar, pide pulsar otra vez para descartarlos */
static uint64_t np_new_t;
static void np_new_doc(void)
{
    uint64_t now = timer_get_uptime_ms();
    if (np_dirty && !np_live && (np_new_t == 0 || now - np_new_t > 4000)) {
        np_new_t = now;
        str_copy(np_status, "Hay cambios sin guardar: repite para descartarlos", sizeof(np_status));
        return;
    }
    np_new_t = 0;
    notepad_init();
    np_ruta_nueva(np_path, sizeof(np_path));
    str_copy(np_status, "Documento nuevo", sizeof(np_status));
}
static int notepad_save(void) {
    if (!np_named) { np_saveas_dialog(); return 0; }          /* SOMA_255: sin nombre aun: se pregunta donde guardar */
    if (vfs_write(np_path, np_text, np_len) >= 0) {
        np_dirty = 0;
        str_copy(np_status, "Guardado con exito", sizeof(np_status));
        return 1;
    } else {
        str_copy(np_status, "Error al guardar archivo", sizeof(np_status));
        return 0;
    }
}

void notepad_load_file(const char *path) { ++np_ver; np_carga(path); ++np_ver; }   /* SOMA_550_NOTAS_QUIETAS */
void notepad_open_in_browser(const char *path) {
    ++np_ver;                                                     /* SOMA_550_NOTAS_QUIETAS */

    if (np_dirty && !notepad_save()) return;
    const char *target = (path && *path) ? path : np_path;
    if (gui_open_browser) {
        gui_open_browser(target);
        str_copy(np_status, "Abierto en Navegador", sizeof(np_status));
    } else {
        str_copy(np_status, "Navegador no disponible", sizeof(np_status));
    }
}

/* -------------------------------------------------------------------------
 * Gestión de Rango de Selección y Búfer
 * ------------------------------------------------------------------------- */
static void np_sel_range(uint32_t *lo, uint32_t *hi) {
    uint32_t c = (np_cursor > np_len) ? np_len : np_cursor;
    if (np_sel < 0) { *lo = *hi = c; return; }
    uint32_t a = (uint32_t)np_sel;
    if (a > np_len) a = np_len;
    *lo = (a < c) ? a : c;
    *hi = (a < c) ? c : a;
}

static int np_has_sel(void) {
    uint32_t lo, hi;
    np_sel_range(&lo, &hi);
    return hi > lo;
}

/* ---- SOMA_255: deshacer / rehacer ---- */
static int np_uh_quiet;
static void np_delete_range(uint32_t lo, uint32_t hi);
static void np_insert_bytes(const char *s, uint32_t n);
static void np_uh_push(int kind, uint32_t pos, const char *s, uint32_t n)
{
    if (np_uh_quiet || n == 0) return;
    if (np_uh_n < np_uh_tot) {                                   /* un cambio nuevo descarta lo que quedaba por rehacer */
        np_uh_tot = np_uh_n;
        np_uh_pool = np_uh_n ? np_uh[np_uh_n - 1].off + np_uh[np_uh_n - 1].len : 0;
    }
    int link = np_uh_link_next; np_uh_link_next = 0;
    if (np_uh_n > 0 && !link) {
        struct uh_rec *l = &np_uh[np_uh_n - 1];
        uint8_t *d = np_uh_data + l->off;
        if (l->kind == kind && l->len + n <= 64 && np_uh_pool + n <= UH_POOL && !l->link) {
            if (kind == 0 && pos == l->pos + l->len && s[0] != '\n' && d[l->len - 1] != '\n' && !(s[0] == ' ' && d[l->len - 1] != ' ')) {
                for (uint32_t i = 0; i < n; i++) d[l->len + i] = (uint8_t)s[i];
                l->len += n; np_uh_pool += n; np_uh_tot = np_uh_n; return;
            }
            if (kind == 1 && pos == l->pos) {                     /* Supr seguido */
                for (uint32_t i = 0; i < n; i++) d[l->len + i] = (uint8_t)s[i];
                l->len += n; np_uh_pool += n; np_uh_tot = np_uh_n; return;
            }
            if (kind == 1 && pos + n == l->pos) {                 /* Retroceso seguido: lo borrado va delante */
                for (uint32_t i = l->len; i > 0; i--) d[i - 1 + n] = d[i - 1];
                for (uint32_t i = 0; i < n; i++) d[i] = (uint8_t)s[i];
                l->pos = pos; l->len += n; np_uh_pool += n; np_uh_tot = np_uh_n; return;
            }
        }
    }
    if (n > UH_POOL) { np_uh_n = np_uh_tot = np_uh_pool = 0; return; }
    if (np_uh_n >= UH_MAX || np_uh_pool + n > UH_POOL) { np_uh_n = np_uh_tot = np_uh_pool = 0; link = 0; }   /* lleno: se empieza de nuevo */
    struct uh_rec *r = &np_uh[np_uh_n++];
    r->kind = (uint8_t)kind; r->pos = pos; r->len = n; r->off = np_uh_pool; r->link = (uint8_t)link;
    for (uint32_t i = 0; i < n; i++) np_uh_data[np_uh_pool + i] = (uint8_t)s[i];
    np_uh_pool += n; np_uh_tot = np_uh_n;
}
static int np_undo(void)
{
    if (np_uh_n == 0) { str_copy(np_status, "Nada que deshacer", sizeof(np_status)); return 0; }
    np_uh_quiet = 1;
    for (;;) {
        struct uh_rec *r = &np_uh[--np_uh_n];
        np_sel = -1;
        if (r->kind == 0) np_delete_range(r->pos, r->pos + r->len);
        else { np_cursor = r->pos; np_insert_bytes((const char *)np_uh_data + r->off, r->len); }
        if (!r->link || np_uh_n == 0) break;
    }
    np_uh_quiet = 0; np_sel = -1; np_follow = 1; np_goal_col = -1; np_dirty = 1;
    str_copy(np_status, "Deshecho", sizeof(np_status));
    return 1;
}
static int np_redo(void)
{
    if (np_uh_n >= np_uh_tot) { str_copy(np_status, "Nada que rehacer", sizeof(np_status)); return 0; }
    np_uh_quiet = 1;
    do {
        struct uh_rec *r = &np_uh[np_uh_n++];
        np_sel = -1;
        if (r->kind == 0) { np_cursor = r->pos; np_insert_bytes((const char *)np_uh_data + r->off, r->len); }
        else np_delete_range(r->pos, r->pos + r->len);
    } while (np_uh_n < np_uh_tot && np_uh[np_uh_n].link);
    np_uh_quiet = 0; np_sel = -1; np_follow = 1; np_goal_col = -1; np_dirty = 1;
    str_copy(np_status, "Rehecho", sizeof(np_status));
    return 1;
}

/* ---- SOMA_255: busqueda (sin distinguir mayusculas en ASCII) ---- */
static int np_ci(char a) { return (a >= 'A' && a <= 'Z') ? a + 32 : a; }
static int np_match_at(uint32_t i, const char *q, uint32_t ql)
{
    if (ql == 0 || i + ql > np_len) return 0;
    for (uint32_t k = 0; k < ql; k++) if (np_ci(np_text[i + k]) != np_ci(q[k])) return 0;
    return 1;
}
static void np_find_open_bar(void)
{
    if (np_fq_tf.buf != np_fq) tf_init(&np_fq_tf, np_fq, sizeof np_fq, 0);
    uint32_t lo, hi;
    np_sel_range(&lo, &hi);
    if (hi > lo && hi - lo < sizeof np_fq) {                      /* la seleccion de una linea es la busqueda inicial */
        char tmp[64]; uint32_t k = 0; int ok = 1;
        for (uint32_t i = lo; i < hi; i++) { if (np_text[i] == '\n') { ok = 0; break; } tmp[k++] = np_text[i]; }
        tmp[k] = '\0';
        if (ok) tf_set(&np_fq_tf, tmp);
    }
    np_find_open = 1; np_find_focus = 1;
    tf_select_all(&np_fq_tf);
}
static void np_find_close(void) { np_find_open = 0; np_find_focus = 0; }
static int np_find_next(int dir, int incl)
{
    uint32_t ql = str_len(np_fq);
    if (!np_find_open || ql == 0) return 0;
    if (np_len < ql) { str_copy(np_status, "Sin resultados", sizeof(np_status)); return 0; }
    uint32_t lo, hi, n = np_len - ql + 1;
    np_sel_range(&lo, &hi);
    uint32_t start = dir > 0 ? (incl ? lo : hi) : (lo > 0 ? lo - 1 : n - 1);
    start %= n;
    for (uint32_t t = 0; t < n; t++) {
        uint32_t i = dir > 0 ? (start + t) % n : (start + n - (t % n)) % n;
        if (!np_match_at(i, np_fq, ql)) continue;
        np_sel = (int)i; np_cursor = i + ql; np_follow = 1; np_goal_col = -1;
        if (dir > 0 ? i < start : i > start) str_copy(np_status, "Vuelta al principio del documento", sizeof(np_status));
        else str_copy(np_status, "Coincidencia encontrada", sizeof(np_status));
        return 1;
    }
    str_copy(np_status, "Sin resultados", sizeof(np_status));
    return 0;
}
static void np_find_count(int *tot, int *idx)
{
    uint32_t ql = str_len(np_fq), lo, hi;
    *tot = 0; *idx = 0;
    if (ql == 0) return;
    np_sel_range(&lo, &hi);
    for (uint32_t i = 0; i + ql <= np_len; ) {
        if (np_match_at(i, np_fq, ql)) { (*tot)++; if (hi - lo == ql && i == lo) *idx = *tot; i += ql; }
        else i++;
    }
}
static void np_delete_range(uint32_t lo, uint32_t hi) {
    if (hi > np_len) hi = np_len;
    if (lo >= hi) return;
    uint32_t d = hi - lo;
    np_uh_push(1, lo, np_text + lo, d);
    for (uint32_t i = lo; i + d <= np_len; ++i) np_text[i] = np_text[i + d];
    np_len -= d;
    np_cursor = lo;
    np_sel = -1;
    np_dirty = 1;
    np_text[np_len] = '\0';
}

static void np_insert_bytes(const char *s, uint32_t n) {
    if (np_has_sel()) {
        uint32_t lo, hi;
        np_sel_range(&lo, &hi);
        np_delete_range(lo, hi);
        if (!np_uh_quiet) np_uh_link_next = 1;      /* SOMA_255: reemplazar la seleccion se deshace de una vez */
    }
    np_sel = -1;
    if (np_cursor > np_len) np_cursor = np_len;
    if (np_len + n > NP_MAX_SIZE - 2) {
        n = (NP_MAX_SIZE - 2 > np_len) ? (NP_MAX_SIZE - 2 - np_len) : 0;
    }
    if (n == 0) { np_uh_link_next = 0; return; }
    np_uh_push(0, np_cursor, s, n);

    for (uint32_t i = np_len + n; i >= np_cursor + n; --i) {
        np_text[i] = np_text[i - n];
        if (i == 0) break;
    }
    for (uint32_t i = 0; i < n; ++i) np_text[np_cursor + i] = s[i];

    np_cursor += n;
    np_len += n;
    np_text[np_len] = '\0';
    np_dirty = 1;
}

static uint32_t np_line_start(uint32_t p) {
    while (p > 0 && np_text[p - 1] != '\n') p--;
    return p;
}

static uint32_t np_line_end(uint32_t p) {
    while (p < np_len && np_text[p] != '\n') p++;
    return p;
}

static void np_move(uint32_t pos, int extend) {
    if (pos > np_len) pos = np_len;
    if (extend) {
        if (np_sel < 0) np_sel = (int)np_cursor;
    } else {
        np_sel = -1;
    }
    np_cursor = pos;
}

/* -------------------------------------------------------------------------
 * SOMA_PARCHE_028_UI: geometria, filas visuales y busqueda de la posicion del raton
 * Una sola tabla de filas (np_rows) sirve para dibujar, para situar el cursor y para seleccionar: asi lo que se ve
 * y lo que se pulsa coinciden siempre (antes cada parte calculaba el ajuste de linea por su cuenta).
 * ------------------------------------------------------------------------- */
struct np_geo {
    int32_t x, y, w, h;                 /* ventana (zona de la aplicacion) */
    int32_t crumb_y;                    /* tira con la ruta del archivo */
    int32_t find_y;                     /* SOMA_255: barra de busqueda (si esta abierta) */
    int32_t ed_x, ed_y, ed_w, ed_h;     /* editor: margen de numeros + texto + barra de desplazamiento */
    int32_t tx_x, tx_w;                 /* columna 0 del texto y ancho util */
    int32_t sb_x;                       /* barra de desplazamiento */
    int32_t st_y;                       /* barra de estado */
    uint32_t cols;                      /* caracteres por fila */
};

static void np_geo_of(struct np_geo *g, uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h)
{
    g->x = (int32_t)win_x; g->y = (int32_t)win_y; g->w = (int32_t)win_w; g->h = (int32_t)win_h;
    g->crumb_y = g->y + NP_TOOLBAR_H;
    g->find_y = g->crumb_y + NP_CRUMB_H;
    g->ed_x = g->x; g->ed_y = g->find_y + (np_find_open ? NP_FIND_H : 0); g->ed_w = g->w;
    g->st_y = g->y + g->h - NP_STATUS_H;
    g->ed_h = g->st_y - g->ed_y; if (g->ed_h < NP_LINE_H) g->ed_h = NP_LINE_H;
    g->tx_x = g->ed_x + NP_GUTTER_W + NP_PAD_X;
    g->sb_x = g->ed_x + g->ed_w - NP_SB_W;
    g->tx_w = g->sb_x - 6 - g->tx_x; if (g->tx_w < NP_CELL_W) g->tx_w = NP_CELL_W;
    g->cols = (uint32_t)(g->tx_w / NP_CELL_W); if (g->cols < 4) g->cols = 4;
    np_cols_last = g->cols;
}

static uint32_t np_rows0[2];                  /* SOMA_640_GITHUB: la tabla, del monton al primer uso (eran 512 KiB fijos) */
static uint32_t *np_rows = np_rows0;         /* inicio (indice en np_text) de cada fila visual */
static uint32_t np_rows_cap = 2;
static uint32_t np_nrows = 1;

static inline uint32_t np_step(uint32_t i)
{
    uint32_t s = (uint32_t)utf8_charlen((uint8_t)np_text[i]);
    if (i + s > np_len) return 1;
    for (uint32_t k = 1; k < s; ++k) if (((uint8_t)np_text[i + k] & 0xC0) != 0x80) return 1;   /* byte suelto (Latin-1) */
    return s;
}
static inline uint32_t np_adv(uint8_t c, uint32_t col) { return c == '\t' ? 4u - (col & 3u) : 1u; }

/* Ajuste de linea por palabras: se parte en el ultimo espacio; una palabra mas larga que la fila se corta. */
static void np_layout(uint32_t cols)
{
    uint32_t n = 0, i = 0, col = 0, brk = 0;
    if (cols < 1) cols = 1;
    if (np_rows == np_rows0) { uint32_t *b = (uint32_t *)kmalloc((size_t)(NP_MAX_SIZE + 2) * sizeof *b); if (b) { np_rows = b; np_rows_cap = NP_MAX_SIZE + 2; } }
    np_rows[n++] = 0;
    while (i < np_len && n < np_rows_cap) {
        uint8_t c = (uint8_t)np_text[i];
        if (c == '\n') { i++; np_rows[n++] = (uint32_t)i; col = 0; brk = 0; continue; }
        uint32_t a = np_adv(c, col);
        if (col + a > cols && col > 0) {
            uint32_t start = (brk > np_rows[n - 1]) ? brk : i;
            np_rows[n++] = (uint32_t)start;
            col = 0;
            for (uint32_t k = start; k < i; k += np_step(k)) col += np_adv((uint8_t)np_text[k], col);
            brk = 0;
            continue;
        }
        col += a; i += np_step(i);
        if (c == ' ' || c == '\t') brk = i;
    }
    np_nrows = n;
}

static uint32_t np_row_of(uint32_t pos)
{
    uint32_t lo = 0, hi = np_nrows;
    while (hi - lo > 1) { uint32_t mid = (lo + hi) / 2; if (np_rows[mid] <= pos) lo = mid; else hi = mid; }
    return lo;
}
static int np_row_soft(uint32_t r) { return r + 1 < np_nrows && np_rows[r + 1] > 0 && np_text[np_rows[r + 1] - 1] != '\n'; }
/* ultima posicion de cursor de la fila (sin contar el salto de linea) */
static uint32_t np_row_end(uint32_t r)
{
    if (r + 1 >= np_nrows) return np_len;
    uint32_t e = np_rows[r + 1];
    if (e > np_rows[r] && np_text[e - 1] == '\n') e--;
    return e;
}
static uint32_t np_col_of(uint32_t r, uint32_t pos)
{
    uint32_t col = 0;
    for (uint32_t k = np_rows[r]; k < pos && k < np_len; k += np_step(k)) col += np_adv((uint8_t)np_text[k], col);
    return col;
}
static uint32_t np_pos_at_col(uint32_t r, uint32_t want)
{
    uint32_t col = 0, k = np_rows[r], e = np_row_end(r);
    while (k < e) { uint32_t a = np_adv((uint8_t)np_text[k], col); if (col + a > want) break; col += a; k += np_step(k); }
    if (k == e && np_row_soft(r) && e > np_rows[r]) k = utf8_prev(np_text, e);
    return k;
}

static int np_max_scroll(const struct np_geo *g)
{
    int total = (int)np_nrows * NP_LINE_H + 2 * NP_PAD_Y;
    return total > g->ed_h ? total - g->ed_h : 0;
}
static void np_clamp_scroll(const struct np_geo *g)
{
    int m = np_max_scroll(g);
    if (np_scroll > m) np_scroll = m;
    if (np_scroll < 0) np_scroll = 0;
}

/* Del puntero al texto. *caret = posicion de cursor mas cercana; *chr = caracter que hay debajo (o fin de fila). */
static void np_hit(const struct np_geo *g, int32_t mx, int32_t my, uint32_t *caret, uint32_t *chr)
{
    int32_t ry = my - (g->ed_y + NP_PAD_Y) + np_scroll;
    uint32_t r = ry <= 0 ? 0u : (uint32_t)(ry / NP_LINE_H);
    if (r >= np_nrows) { *caret = np_len; *chr = np_len; return; }
    int32_t rel = mx - g->tx_x, cx = 0;
    uint32_t i = np_rows[r], e = np_row_end(r), col = 0;
    while (i < e) {
        uint32_t st = np_step(i), a = np_adv((uint8_t)np_text[i], col);
        int32_t w = (int32_t)a * NP_CELL_W;
        if (rel < cx + w) { *chr = i; *caret = (rel < cx + w / 2) ? i : i + st; goto done; }
        cx += w; col += a; i += st;
    }
    *chr = e; *caret = e;
done:
    if (*caret == e && np_row_soft(r) && e > np_rows[r]) *caret = utf8_prev(np_text, e);   /* fila partida: el cursor se queda en ella */
}

/* clases de caracter para seleccionar por palabras: 0 espacio, 1 palabra, 2 puntuacion */
static int np_cls_at(uint32_t i)
{
    uint8_t c = (uint8_t)np_text[i];
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r') return 0;
    if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_') return 1;
    if (c < 0x80) return 2;
    /* signos de apertura y comillas latinas (U+00A1, U+00BF, U+00AB, U+00BB, U+00B7) cuentan como puntuacion */
    uint8_t lead = c, tail = 0;
    if ((c & 0xC0) == 0x80) { if (i == 0) return 1; lead = (uint8_t)np_text[i - 1]; tail = c; }
    else if (i + 1 < np_len) tail = (uint8_t)np_text[i + 1];
    if (lead == 0xC2 && (tail == 0xA1 || tail == 0xBF || tail == 0xAB || tail == 0xBB || tail == 0xB7)) return 2;
    return 1;
}
static void np_word_at(uint32_t p, uint32_t *ws, uint32_t *we)
{
    if (p > np_len) p = np_len;
    if (p >= np_len || np_text[p] == '\n') {
        if (p > 0 && np_text[p - 1] != '\n') p = utf8_prev(np_text, p);
        else { *ws = *we = p; return; }
    }
    int k = np_cls_at(p);
    uint32_t a = p, b = p;
    while (a > 0 && np_text[a - 1] != '\n' && np_cls_at(a - 1) == k) a--;
    while (b < np_len && np_text[b] != '\n' && np_cls_at(b) == k) b++;
    *ws = a; *we = b;
}
static void np_line_at(uint32_t p, uint32_t *ls, uint32_t *le)
{
    if (p > np_len) p = np_len;
    *ls = np_line_start(p);
    uint32_t e = np_line_end(p);
    if (e < np_len) e++;                 /* incluye el salto de linea */
    *le = e;
}

/* Extiende la seleccion hasta el puntero respetando el modo (letras, palabras o lineas) */
static void np_drag_to(const struct np_geo *g, int32_t mx, int32_t my)
{
    uint32_t caret, chr;
    np_hit(g, mx, my, &caret, &chr);
    if (np_sel_mode == 0) {
        np_sel = (int)np_anchor_lo;
        np_cursor = caret;
    } else {
        uint32_t a, b;
        if (np_sel_mode == 1) np_word_at(chr, &a, &b); else np_line_at(chr, &a, &b);
        if (a < np_anchor_lo) { np_sel = (int)np_anchor_hi; np_cursor = a; }
        else { np_sel = (int)np_anchor_lo; np_cursor = b > np_anchor_hi ? b : np_anchor_hi; }
    }
    np_goal_col = -1;
    np_caret_t = timer_get_uptime_ms();
}

/* barra de desplazamiento: devuelve el recorrido util y deja en ty y th el tirador */
static int np_sb_thumb(const struct np_geo *g, int32_t *ty, int32_t *th)
{
    int track = g->ed_h - 8, m = np_max_scroll(g);
    int total = (int)np_nrows * NP_LINE_H + 2 * NP_PAD_Y;
    if (track < 24) track = 24;
    int h = m > 0 ? (int)(((int64_t)track * g->ed_h) / total) : track;
    if (h < 28) h = 28;
    if (h > track) h = track;
    *th = h;
    *ty = g->ed_y + 4 + (m > 0 ? (int)(((int64_t)(track - h) * np_scroll) / m) : 0);
    return track - h;
}
static void np_sb_to(const struct np_geo *g, int32_t my)
{
    int32_t ty, th; int span = np_sb_thumb(g, &ty, &th), m = np_max_scroll(g);
    if (span <= 0 || m <= 0) return;
    int pos = my - np_sb_grab - (g->ed_y + 4);
    if (pos < 0) pos = 0;
    if (pos > span) pos = span;
    np_scroll = (int)(((int64_t)m * pos) / span);
    np_follow = 0;
}

/* -------------------------------------------------------------------------
 * Renderizado de Glifos Acentuados y Caracteres en Español
 * ------------------------------------------------------------------------- */
static void draw_editor_glyph(uint32_t x, uint32_t y, const uint8_t *s, uint32_t len,
                              uint32_t text_y, uint32_t text_h, uint32_t fg, uint32_t bg) {
    if (y + 16 < text_y || y >= text_y + text_h) return;

    char base = '?';
    enum { DIA_NONE = 0, DIA_ACUTE, DIA_TILDE, DIA_UMLAUT, DIA_INV_EXCL, DIA_INV_QUES } dia = DIA_NONE;

    if (len == 1) {
        uint8_t c = s[0];
        if (c >= 32 && c <= 126) {
            base = (char)c;
        } else {
            /* Mapeo Latin-1 y CP437 sin duplicados numéricos */
            switch (c) {
            case 0xE1: case 160: base = 'a'; dia = DIA_ACUTE; break; /* á */
            case 0xE9: case 130: base = 'e'; dia = DIA_ACUTE; break; /* é */
            case 0xED:           base = 'i'; dia = DIA_ACUTE; break; /* í */
            case 0xF3: case 162: base = 'o'; dia = DIA_ACUTE; break; /* ó */
            case 0xFA: case 163: base = 'u'; dia = DIA_ACUTE; break; /* ú */
            case 0xC1: case 181: base = 'A'; dia = DIA_ACUTE; break; /* Á */
            case 0xC9: case 144: base = 'E'; dia = DIA_ACUTE; break; /* É */
            case 0xCD: case 214: base = 'I'; dia = DIA_ACUTE; break; /* Í */
            case 0xD3: case 224: base = 'O'; dia = DIA_ACUTE; break; /* Ó */
            case 0xDA:           base = 'U'; dia = DIA_ACUTE; break; /* Ú */
            case 0xF1: case 164: base = 'n'; dia = DIA_TILDE; break; /* ñ */
            case 0xD1: case 165: base = 'N'; dia = DIA_TILDE; break; /* Ñ */
            case 0xFC: case 129: base = 'u'; dia = DIA_UMLAUT; break;/* ü */
            case 0xDC: case 154: base = 'U'; dia = DIA_UMLAUT; break;/* Ü */
            case 0xBF: case 168: dia = DIA_INV_QUES; break;          /* ¿ */
            case 0xA1: case 173: dia = DIA_INV_EXCL; break;          /* ¡ */
            default:   base = ' '; break;
            }
        }
    } else if (len == 2) {
        uint32_t cp = ((uint32_t)(s[0] & 0x1F) << 6) | (s[1] & 0x3F);
        switch (cp) {
        case 0xE1: base = 'a'; dia = DIA_ACUTE; break; /* á */
        case 0xE9: base = 'e'; dia = DIA_ACUTE; break; /* é */
        case 0xED: base = 'i'; dia = DIA_ACUTE; break; /* í */
        case 0xF3: base = 'o'; dia = DIA_ACUTE; break; /* ó */
        case 0xFA: base = 'u'; dia = DIA_ACUTE; break; /* ú */
        case 0xC1: base = 'A'; dia = DIA_ACUTE; break; /* Á */
        case 0xC9: base = 'E'; dia = DIA_ACUTE; break; /* É */
        case 0xCD: base = 'I'; dia = DIA_ACUTE; break; /* Í */
        case 0xD3: base = 'O'; dia = DIA_ACUTE; break; /* Ó */
        case 0xDA: base = 'U'; dia = DIA_ACUTE; break; /* Ú */
        case 0xF1: base = 'n'; dia = DIA_TILDE; break; /* ñ */
        case 0xD1: base = 'N'; dia = DIA_TILDE; break; /* Ñ */
        case 0xFC: base = 'u'; dia = DIA_UMLAUT; break; /* ü */
        case 0xDC: base = 'U'; dia = DIA_UMLAUT; break; /* Ü */
        case 0xBF: dia = DIA_INV_QUES; break;          /* ¿ */
        case 0xA1: dia = DIA_INV_EXCL; break;          /* ¡ */
        default:   base = '?'; break;
        }
    }

    if (dia == DIA_INV_QUES) {
        font_draw_string(x, y, "?", fg, 1);
        return;
    }
    if (dia == DIA_INV_EXCL) {
        font_draw_string(x, y, "!", fg, 1);
        return;
    }

    char ch_s[2] = { base, '\0' };
    font_draw_string(x, y, ch_s, fg, 1);

    if (dia == DIA_ACUTE) {
        if (base == 'i') {
            fb_fill_rect(x + 2, y + 2, 4, 3, bg);
            fb_draw_line(x + 3, y + 2, x + 5, y, fg);
            fb_draw_line(x + 4, y + 2, x + 6, y, fg);
        } else if (base >= 'a' && base <= 'z') {
            fb_draw_line(x + 3, y + 2, x + 5, y, fg);
            fb_draw_line(x + 4, y + 2, x + 6, y, fg);
        } else {
            fb_draw_line(x + 3, y, x + 5, y - 2, fg);
            fb_draw_line(x + 4, y, x + 6, y - 2, fg);
        }
    } else if (dia == DIA_TILDE) {
        uint32_t ty = (base == 'n') ? (y + 1) : (y - 1);
        fb_draw_line(x + 1, ty + 1, x + 3, ty, fg);
        fb_draw_line(x + 3, ty, x + 5, ty + 1, fg);
        fb_draw_line(x + 5, ty + 1, x + 7, ty, fg);
    } else if (dia == DIA_UMLAUT) {
        uint32_t uy = (base == 'u') ? (y + 1) : (y - 1);
        fb_fill_rect(x + 2, uy, 2, 2, fg);
        fb_fill_rect(x + 5, uy, 2, 2, fg);
    }
}

/* -------------------------------------------------------------------------
 * Renderizado de Diálogos y Menús
 * ------------------------------------------------------------------------- */
static void render_file_dialog(uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h) {
    fb_fill_rect_alpha((int32_t)win_x, (int32_t)win_y, (int32_t)win_w, (int32_t)win_h, 0xB4060910);   /* SOMA_PARCHE_028_UI: velo translucido */

    uint32_t dw = 560, dh = 360;
    uint32_t dx = win_x + (win_w > dw ? (win_w - dw) / 2 : 10);
    uint32_t dy = win_y + (win_h > dh ? (win_h - dh) / 2 : 10);
    int32_t mx = np_mx, my = np_my;

    /* SOMA_255: mismo aspecto que el resto (iconos vectoriales, texto suavizado); las zonas de clic no cambian */
    fb_draw_shadow((int32_t)dx, (int32_t)dy, (int32_t)dw, (int32_t)dh, 8, 22, 8, 0xB0000000u);
    fb_fill_rounded_rect(dx, dy, dw, dh, 10, 0x00131722);
    fb_stroke_rrect_aa((int32_t)dx, (int32_t)dy, (int32_t)dw, (int32_t)dh, 10, 0xFF334155u);

    fb_fill_rounded_rect(dx, dy, dw, 34, 10, 0x001A2030);
    fb_fill_rect(dx + 1, dy + 26, dw - 2, 8, 0x001A2030);
    fb_fill_rect(dx, dy + 34, dw, 1, 0x002D3748);
    si_icon(dlg_mode == NP_DLG_OPEN ? SI_FOLDER : SI_DISK, (int32_t)dx + 22, (int32_t)dy + 17, 16, 0x0038BDF8);
    si_text((int32_t)dx + 38, (int32_t)dy, 34, dlg_mode == NP_DLG_OPEN ? "Abrir archivo" : "Guardar archivo como", 13, SI_TXT, 1);
    int xhot = mx >= (int32_t)(dx + dw - 30) && mx <= (int32_t)(dx + dw - 10) && my >= (int32_t)(dy + 4) && my <= (int32_t)(dy + 26);
    if (xhot) fb_fill_rounded_rect(dx + dw - 30, dy + 6, 22, 22, 6, 0x00B91C1C);
    si_icon(SI_CLOSE, (int32_t)dx + (int32_t)dw - 19, (int32_t)dy + 17, 12, xhot ? 0x00FFFFFF : 0x0094A3B8);

    /* Lugares */
    uint32_t pw = 128;
    fb_fill_rect(dx + 2, dy + 35, pw, dh - 37 - 52, 0x000F121C);
    fb_fill_rect(dx + pw + 2, dy + 35, 1, dh - 35 - 52, 0x00262E3D);
    si_text((int32_t)dx + 14, (int32_t)dy + 38, 22, "LUGARES", 10, SI_FAINT, 1);
    static const char *const pl_name[4] = { "Documentos", "Descargas", "Mi unidad", "USB" };          /* SOMA_363_ACCESO */
    static const char *const pl_path[4] = { "/usuario/Documentos", "/usuario/Descargas", "/usuario", "/usb" };
    for (int k = 0; k < 4; k++) {
        int32_t py = (int32_t)dy + 62 + 28 * k;
        int cur = str_eq(dlg_folder, pl_path[k]);
        int hov = mx >= (int32_t)(dx + 6) && mx <= (int32_t)(dx + pw) && my >= py && my <= py + 24;
        if (cur) { fb_fill_rounded_rect(dx + 6, (uint32_t)py, pw - 8, 24, 5, 0x001D2D44); fb_fill_rrect_aa((int32_t)dx + 6, py + 5, 3, 14, 1, 0xFF38BDF8u); }
        else if (hov) fb_fill_rounded_rect(dx + 6, (uint32_t)py, pw - 8, 24, 5, NC_HOVER);
        si_icon(k == 3 ? SI_DISK : SI_FOLDER, (int32_t)dx + 22, py + 12, 14, cur ? 0x0038BDF8 : 0x0094A3B8);
        si_text((int32_t)dx + 36, py, 24, pl_name[k], 12, cur ? 0x0038BDF8 : 0x00CBD5E1, 0);
    }

    /* Lista */
    uint32_t fx = dx + pw + 10;
    uint32_t fw = dw - pw - 20;
    fb_fill_rounded_rect(fx, dy + 42, fw, 26, 6, 0x000B0E16);
    fb_stroke_rrect_aa((int32_t)fx, (int32_t)dy + 42, (int32_t)fw, 26, 6, 0xFF242E40u);
    si_icon(SI_FOLDER, (int32_t)fx + 17, (int32_t)dy + 55, 14, 0x0064748B);
    si_text_fit((int32_t)fx + 32, (int32_t)dy + 42, 26, dlg_folder, (int32_t)fw - 44, 12, 0x00F8FAFC, 0);

    uint32_t list_y = dy + 74;
    uint32_t list_h = 176;
    fb_fill_rect(fx, list_y, fw, list_h, 0x000A0D15);
    fb_stroke_rrect_aa((int32_t)fx, (int32_t)list_y, (int32_t)fw, (int32_t)list_h, 3, 0xFF1E2738u);

    uint32_t vis_rows = list_h / 22;
    if (dlg_item_count == 0) si_text_c((int32_t)fx, (int32_t)list_y, (int32_t)fw, (int32_t)list_h, "Esta carpeta está vacía", 12, SI_FAINT, 0);
    for (uint32_t r = 0; r < vis_rows; ++r) {
        int idx = dlg_scroll + (int)r;
        if (idx >= dlg_item_count) break;
        uint32_t ry = list_y + r * 22;
        int is_sel = (idx == dlg_sel_idx);
        int hov = mx >= (int32_t)fx && mx < (int32_t)(fx + fw - 16) && my >= (int32_t)ry && my < (int32_t)ry + 22;
        if (is_sel) fb_fill_rect(fx + 1, ry, fw - 16, 22, 0x001D4ED8);
        else if (hov) fb_fill_rect(fx + 1, ry, fw - 16, 22, 0x00172033);
        si_icon(dlg_items[idx].is_dir ? SI_FOLDER : SI_FILE, (int32_t)fx + 18, (int32_t)ry + 11, 14, dlg_items[idx].is_dir ? 0x00FBBF24 : 0x0038BDF8);
        si_text_fit((int32_t)fx + 34, (int32_t)ry, 22, dlg_items[idx].name, (int32_t)fw - 140, 12, is_sel ? 0x00FFFFFF : 0x00E2E8F0, 0);
        if (!dlg_items[idx].is_dir) {
            char sz[24], nb[12];
            sz[0] = '\0';
            if (dlg_items[idx].size >= 1024) { u32_to_str(dlg_items[idx].size / 1024, nb); ap(sz, sizeof sz, nb); ap(sz, sizeof sz, " KB"); }
            else { u32_to_str(dlg_items[idx].size, nb); ap(sz, sizeof sz, nb); ap(sz, sizeof sz, " B"); }
            si_text_r((int32_t)(fx + fw - 24), (int32_t)ry, 22, sz, 11, is_sel ? 0x00D6E9FF : 0x00677489, 0);
        }
    }

    uint32_t sb_x = fx + fw - 11;
    uint32_t sb_y = list_y + 3;
    uint32_t sb_w = 6;
    uint32_t sb_h = list_h - 6;
    fb_fill_rounded_rect(sb_x, sb_y, sb_w, sb_h, 3, 0x000F131C);
    if (dlg_item_count > (int)vis_rows) {
        uint32_t thumb_h = (vis_rows * sb_h) / (uint32_t)dlg_item_count;
        if (thumb_h < 18) thumb_h = 18;
        if (thumb_h > sb_h) thumb_h = sb_h;
        uint32_t max_s = (uint32_t)(dlg_item_count - (int)vis_rows);
        uint32_t thumb_y = sb_y + ((uint32_t)dlg_scroll * (sb_h - thumb_h)) / max_s;
        fb_fill_rounded_rect(sb_x, thumb_y, sb_w, thumb_h, 3, 0x0038BDF8);
    } else {
        fb_fill_rounded_rect(sb_x, sb_y, sb_w, sb_h, 3, 0x00242E40);
    }

    /* Pie */
    uint32_t by = dy + dh - 52;
    fb_fill_rect(dx + 1, by - 4, dw - 2, 1, 0x00232B3A);
    si_text((int32_t)dx + 16, (int32_t)by + 8, 26, "Archivo", 12, 0x0094A3B8, 0);
    uint32_t in_box_x = dx + 84, in_box_y = by + 8, in_box_w = 230, in_box_h = 26;
    fb_fill_rounded_rect(in_box_x, in_box_y, in_box_w, in_box_h, 6, 0x00090C14);
    fb_stroke_rrect_aa((int32_t)in_box_x, (int32_t)in_box_y, (int32_t)in_box_w, (int32_t)in_box_h, 6, 0xFF38BDF8u);
    si_text_fit((int32_t)in_box_x + 9, (int32_t)in_box_y, (int32_t)in_box_h, dlg_filename, (int32_t)in_box_w - 36, 12, 0x00FFFFFF, 0);
    int32_t caret_x = (int32_t)in_box_x + 9 + si_text_w(dlg_filename, 12, 0);
    if (caret_x < (int32_t)(in_box_x + in_box_w - 26) && ((timer_get_uptime_ms() / 400) & 1) == 0)
        fb_fill_rect((uint32_t)caret_x, in_box_y + 5, 2, 16, 0x0038BDF8);
    si_icon(SI_CLOSE, (int32_t)(in_box_x + in_box_w - 13), (int32_t)in_box_y + 13, 10, 0x0064748B);

    uint32_t btn_main_x = dx + dw - 225;
    int hm = mx >= (int32_t)btn_main_x && mx <= (int32_t)(btn_main_x + 105) && my >= (int32_t)(by + 8) && my <= (int32_t)(by + 34);
    si_button((int32_t)btn_main_x, (int32_t)by + 8, 105, 26, dlg_mode == NP_DLG_OPEN ? SI_FOLDER : SI_SAVE, dlg_mode == NP_DLG_OPEN ? "Abrir" : "Guardar",
              SIB_ACCENT, hm ? 0x0060A5FA : 0x003B82F6, 0);
    uint32_t btn_can_x = dx + dw - 110;
    int hc = mx >= (int32_t)btn_can_x && mx <= (int32_t)(btn_can_x + 95) && my >= (int32_t)(by + 8) && my <= (int32_t)(by + 34);
    si_button((int32_t)btn_can_x, (int32_t)by + 8, 95, 26, SI_NONE, "Cancelar", hc ? SIB_NEUTRAL : SIB_GHOST, NC_ACCENT, 0);
}

/* -------------------------------------------------------------------------
 * SOMA_PARCHE_028_UI: texto de la interfaz (proporcional y suavizado; si no hay fuente, rejilla de 8 px)
 * ------------------------------------------------------------------------- */
static int np_wf = -1;
static int np_has_wf(void) { if (np_wf < 0) np_wf = wf_init() ? 1 : 0; return np_wf; }
static int np_tw(const char *s, int px)
{
    uint32_t n = str_len(s);
    if (np_has_wf()) return wf_width(s, n, px, 0);
    int cells = 0;
    for (uint32_t i = 0; i < n; ++i) if (((uint8_t)s[i] & 0xC0) != 0x80) cells++;
    return cells * 8;
}
/* texto centrado en vertical dentro de la franja [top, top+h) */
static void np_tx(int32_t x, int32_t top, int32_t h, const char *s, int px, uint32_t col, int bold)
{
    uint32_t n = str_len(s);
    if (!n) return;
    if (np_has_wf()) { wf_draw(x, top + (h + (px * 72) / 100) / 2, s, n, px, col, bold ? WF_BOLD : 0, 255); return; }
    font_draw_string((uint32_t)x, (uint32_t)(top + (h - 10) / 2), s, col, 1);
}
/* un caracter del editor (monoespaciado) */
static void np_draw_cp(int32_t x, int32_t y, const uint8_t *s, uint32_t len, uint32_t fg, uint32_t bg, const struct np_geo *g)
{
    if (font_vec_available()) {
        uint32_t cp = s[0];
        if (len == 2) cp = ((uint32_t)(s[0] & 0x1F) << 6) | (s[1] & 0x3Fu);
        else if (len == 3) cp = ((uint32_t)(s[0] & 0x0F) << 12) | ((uint32_t)(s[1] & 0x3Fu) << 6) | (s[2] & 0x3Fu);
        else if (len == 4) cp = '?';
        if (cp > 32 && cp != 127) { int ff = settings_editor_face(); font_vec_draw_face(ff, x, y, cp, fg, font_vec_em(ff, NP_EM), NP_CELL_W, NP_BASE); }   /* SOMA_184: fuente del editor (Ajustes > Fuentes) */
        return;
    }
    draw_editor_glyph((uint32_t)x, (uint32_t)(y + 3), s, len, (uint32_t)g->ed_y, (uint32_t)g->ed_h, fg, bg);
}

/* -------------------------------------------------------------------------
 * Barra de herramientas (una sola tabla para dibujar y para pulsar)
 * ------------------------------------------------------------------------- */
enum { NB_NEW = 0, NB_OPEN, NB_SAVE, NB_SAVEAS, NB_UNDO, NB_REDO, NB_CUT, NB_COPY, NB_PASTE, NB_FIND, NB_BROWSER, NB_SPEAK, NB_COUNT };
static const char *const np_btn_label[NB_COUNT] = { "Nuevo", "Abrir", "Guardar", "Guardar como", "Deshacer", "Rehacer", "Cortar", "Copiar", "Pegar", "Buscar", "Ver en navegador", "Leer en voz alta" };
static const uint8_t np_btn_icon[NB_COUNT] = { SI_NEW, SI_FOLDER, SI_SAVE, SI_DISK, SI_UNDO, SI_REDO, SI_CUT, SI_COPY, SI_PASTE, SI_SEARCH, SI_SCREEN, SI_SPEAKER };
static const char *const np_btn_hint[NB_COUNT] = {
    "Empezar un documento nuevo", "Abrir un archivo (Ctrl+O)", "Guardar los cambios (Ctrl+S)", "Guardar con otro nombre (Ctrl+Mayús+S)",
    "Deshacer el último cambio (Ctrl+Z)", "Rehacer (Ctrl+Mayús+Z)", "Cortar la selección o la línea (Ctrl+X)", "Copiar la selección o todo (Ctrl+C)",
    "Pegar del portapapeles (Ctrl+V)", "Buscar en el texto (Ctrl+F)", "Guardar y abrir en el navegador (Ctrl+B)", "Leer el texto en voz alta" };
/* SOMA_247_HABLA: lectura en voz alta (texto a voz con una voz de Piper; solo x86_64) */
#if defined(__x86_64__)
#include "voz_sys.h"
static int np_speaking(void) { return voz_speak_state(); }
#else
static int np_speaking(void) { return 0; }
#endif
__attribute__((unused)) static const char *np_label(int i) { return (i == NB_SPEAK && np_speaking()) ? "Parar lectura" : np_btn_label[i]; }
static int np_btn_enabled(int i)
{
    switch (i) {
    case NB_UNDO: return np_uh_n > 0;
    case NB_REDO: return np_uh_n < np_uh_tot;
    case NB_PASTE: { uint32_t n = 0; const char *t = clip_text(&n); return t && n > 0; }
    default: return 1;
    }
}
#define NP_LABELS(g) ((g)->w >= 700)       /* ancho suficiente: Nuevo/Abrir/Guardar llevan texto; si no, solo icono */
static int np_btn_sep(int i) { return i == NB_UNDO || i == NB_CUT || i == NB_FIND || i == NB_BROWSER; }
struct np_geo;
struct np_rect;
static void np_speak_rect(const struct np_geo *g, struct np_rect *r);
struct np_rect { int32_t x, y, w, h; };

static void np_btn_rects(const struct np_geo *g, struct np_rect *r)
{
    int32_t x = g->x + 10, y = g->y + 6, h = NP_TOOLBAR_H - 12, right = g->x + g->w - 8;
    for (int i = 0; i < NB_COUNT; ++i) {
        if (i == NB_SPEAK) { r[i].x = r[i].w = 0; r[i].y = y; r[i].h = h; continue; }   /* va en la tira de la ruta (siempre cabe) */
        if (np_btn_sep(i)) x += 11;                                  /* separador de grupo */
        int32_t w = (NP_LABELS(g) && i <= NB_SAVE) ? np_tw(np_btn_label[i], 12) + 46 : 34;
        r[i].y = y; r[i].h = h;
        if (x + w > right) { r[i].x = 0; r[i].w = 0; x = right + 1; continue; }   /* no cabe: se oculta (sigue en el menu) */
        r[i].x = x; r[i].w = w;
        x += w + 4;
    }
}
__attribute__((unused)) static void np_speak_rect(const struct np_geo *g, struct np_rect *r)   /* SOMA_247_HABLA: a la derecha de la ruta */
{
    int32_t w = np_tw("Leer en voz alta", 11) + 46;
    r->h = NP_CRUMB_H - 6; r->y = g->crumb_y + 3; r->w = w; r->x = g->x + g->w - w - 8;
}
static int np_btn_hit(const struct np_geo *g, int32_t mx, int32_t my)
{
    struct np_rect r[NB_COUNT];
    if (my < g->y || my >= g->y + NP_TOOLBAR_H) return -1;
    np_btn_rects(g, r);
    for (int i = 0; i < NB_COUNT; ++i)
        if (r[i].w > 0 && mx >= r[i].x && mx < r[i].x + r[i].w && my >= r[i].y && my < r[i].y + r[i].h) return i;
    return -1;
}

/* -------------------------------------------------------------------------
 * Menu contextual
 * ------------------------------------------------------------------------- */
static int np_ctx_height(void)
{
    int h = 2 * CTX_PAD;
    for (int i = 0; i < CTX_N; ++i) h += np_menu[i].id < 0 ? CTX_SEP_H : CTX_ITEM_H;
    return h;
}
static int np_menu_enabled(int id)
{
    switch (id) {
    case MI_CUT: case MI_COPY: case MI_DEL: return np_has_sel();
    case MI_PASTE: { uint32_t n = 0; const char *t = clip_text(&n); return t && n > 0; }
    case MI_ALL: case MI_LINE: return np_len > 0;
    case MI_UNDO: return np_uh_n > 0;
    case MI_REDO: return np_uh_n < np_uh_tot;
    default: return 1;
    }
}
/* indice del elemento bajo el puntero (-1 = ninguno o separador) */
static int np_menu_hit(int32_t mx, int32_t my)
{
    if (!np_ctx_open || mx < np_ctx_x || mx >= np_ctx_x + CTX_W) return -1;
    int32_t y = np_ctx_y + CTX_PAD;
    for (int i = 0; i < CTX_N; ++i) {
        int h = np_menu[i].id < 0 ? CTX_SEP_H : CTX_ITEM_H;
        if (my >= y && my < y + h) return np_menu[i].id < 0 ? -1 : i;
        y += h;
    }
    return -1;
}
static int np_menu_inside(int32_t mx, int32_t my)
{
    return np_ctx_open && mx >= np_ctx_x && mx < np_ctx_x + CTX_W && my >= np_ctx_y && my < np_ctx_y + np_ctx_height();
}

static int np_menu_icon(int id)
{
    switch (id) {
    case MI_CUT: return SI_CUT; case MI_COPY: return SI_COPY; case MI_PASTE: return SI_PASTE; case MI_DEL: return SI_TRASH;
    case MI_ALL: case MI_LINE: return SI_LIST; case MI_OPEN: return SI_FOLDER; case MI_SAVE: return SI_SAVE;
    case MI_BROWSER: return SI_SCREEN; case MI_SPEAK: return SI_SPEAKER; case MI_UNDO: return SI_UNDO; case MI_REDO: return SI_REDO;
    case MI_FIND: return SI_SEARCH; default: return SI_NONE;
    }
}
static void render_context_menu(void)
{
    if (!np_ctx_open) return;
    int32_t mx = np_ctx_x, my = np_ctx_y, mw = CTX_W, mh = np_ctx_height();
    fb_draw_shadow(mx, my, mw, mh, 9, 18, 6, 0xB0000000u);
    fb_fill_rounded_rect(mx, my, mw, mh, 9, 0x001A2030);
    fb_stroke_rrect_aa(mx, my, mw, mh, 9, 0xFF3A465Cu);

    int32_t y = my + CTX_PAD;
    for (int i = 0; i < CTX_N; ++i) {
        const struct np_mi *it = &np_menu[i];
        if (it->id < 0) {
            fb_fill_rect((uint32_t)(mx + 10), (uint32_t)(y + CTX_SEP_H / 2), (uint32_t)(mw - 20), 1, 0x002E3A4E);
            y += CTX_SEP_H;
            continue;
        }
        int en = np_menu_enabled(it->id), hot = (i == np_ctx_hover) && en;
        if (hot) fb_fill_rounded_rect(mx + 5, y, mw - 10, CTX_ITEM_H, 6, 0x000B6BCB);
        uint32_t col = !en ? 0x0056627A : (hot ? 0x00FFFFFF : 0x00E2E8F0);
        uint32_t kcol = !en ? 0x00434E63 : (hot ? 0x00D6E9FF : 0x007B8AA3);
        si_icon(np_menu_icon(it->id), mx + 23, y + CTX_ITEM_H / 2, 15, !en ? 0x0056627A : (hot ? 0x00FFFFFF : 0x0094A3B8));
        np_tx(mx + 40, y, CTX_ITEM_H, it->label, 13, col, 0);
        if (it->key) np_tx(mx + mw - 16 - np_tw(it->key, 12), y, CTX_ITEM_H, it->key, 12, kcol, 0);
        y += CTX_ITEM_H;
    }
}

/* -------------------------------------------------------------------------
 * Ventana principal
 * ------------------------------------------------------------------------- */
/* SOMA_255: barra de busqueda */
struct np_frects { int32_t fx, fy, fw, fh, cnt_x, prev_x, next_x, close_x, by, bw, bh; };
static void np_find_rects(const struct np_geo *g, struct np_frects *f)
{
    f->fy = g->find_y + 6; f->fh = 24; f->fx = g->x + 14;
    f->fw = g->w >= 560 ? 240 : (g->w - 190 > 90 ? g->w - 190 : 90);
    f->bw = 28; f->bh = 24; f->by = f->fy;
    f->close_x = g->x + g->w - 8 - f->bw; f->next_x = f->close_x - 30; f->prev_x = f->next_x - 30;
    f->cnt_x = f->fx + f->fw + 14;
}
static int np_find_hit(const struct np_geo *g, int32_t mx, int32_t my)       /* 1 campo, 2 anterior, 3 siguiente, 4 cerrar */
{
    struct np_frects f; np_find_rects(g, &f);
    if (my < f.by || my >= f.by + f.bh) return 0;
    if (mx >= f.fx && mx < f.fx + f.fw) return 1;
    if (mx >= f.prev_x && mx < f.prev_x + f.bw) return 2;
    if (mx >= f.next_x && mx < f.next_x + f.bw) return 3;
    if (mx >= f.close_x && mx < f.close_x + f.bw) return 4;
    return 0;
}
static void np_render_find(const struct np_geo *g)
{
    if (!np_find_open) return;
    struct np_frects f; np_find_rects(g, &f);
    fb_fill_rect(g->x, g->find_y, g->w, NP_FIND_H, NC_BAR2);
    fb_fill_rect(g->x, g->find_y + NP_FIND_H - 1, g->w, 1, NC_LINE);
    tf_render(&np_fq_tf, f.fx, f.fy, f.fw, f.fh, np_find_focus && dlg_mode == NP_DLG_NONE, "Buscar en el documento", NC_TXT);
    int tot, idx; char cnt[40], nb[12];
    np_find_count(&tot, &idx);
    cnt[0] = '\0';
    uint32_t col = NC_DIM;
    if (str_len(np_fq) == 0) { /* nada */ }
    else if (tot == 0) { str_copy(cnt, "Sin resultados", sizeof cnt); col = 0x00F87171; }
    else { if (idx) { u32_to_str((uint32_t)idx, nb); ap(cnt, sizeof cnt, nb); ap(cnt, sizeof cnt, " de "); } u32_to_str((uint32_t)tot, nb); ap(cnt, sizeof cnt, nb); if (!idx) ap(cnt, sizeof cnt, tot == 1 ? " coincidencia" : " coincidencias"); }
    if (f.cnt_x + np_tw(cnt, 12) < f.prev_x - 6) np_tx(f.cnt_x, g->find_y, NP_FIND_H, cnt, 12, col, 0);
    int on = !np_ctx_open && dlg_mode == NP_DLG_NONE;
    int hv = on ? np_find_hit(g, np_mx, np_my) : 0;
    si_button(f.prev_x, f.by, f.bw, f.bh, SI_PREV, "", hv == 2 ? SIB_NEUTRAL : SIB_GHOST, NC_ACCENT, 0);
    si_button(f.next_x, f.by, f.bw, f.bh, SI_NEXT, "", hv == 3 ? SIB_NEUTRAL : SIB_GHOST, NC_ACCENT, 0);
    si_button(f.close_x, f.by, f.bw, f.bh, SI_CLOSE, "", hv == 4 ? SIB_DANGER : SIB_GHOST, NC_ACCENT, 0);
}

static void np_chevron(int32_t x, int32_t cy, uint32_t argb)
{
    fb_line_aa(x * 16, (cy - 4) * 16, (x + 4) * 16, cy * 16, 20, argb);
    fb_line_aa((x + 4) * 16, cy * 16, x * 16, (cy + 4) * 16, 20, argb);
}

void notepad_render_window(uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h, int show_cursor) {
    struct np_geo g;
    np_geo_of(&g, win_x, win_y, win_w, win_h);
    np_layout(g.cols);
    uint64_t now = timer_get_uptime_ms();

    /* Arrastre: si el boton ya no esta pulsado se da por terminado; fuera del editor, desplazamiento automatico */
    if ((np_dragging || np_sb_drag) && !mouse_left_held()) {
        np_dragging = 0; np_sb_drag = 0;
        if (np_sel == (int)np_cursor) np_sel = -1;
    }
    if (np_dragging && np_my >= 0 && dlg_mode == NP_DLG_NONE) {
        int step = 0;
        if (np_my < g.ed_y) step = -(1 + (g.ed_y - np_my) / 24);
        else if (np_my >= g.ed_y + g.ed_h) step = 1 + (np_my - (g.ed_y + g.ed_h)) / 24;
        if (step) {
            if (step > 6) step = 6;
            if (step < -6) step = -6;
            np_scroll += step * NP_LINE_H;
            np_clamp_scroll(&g);
            np_drag_to(&g, np_mx, np_my);
            np_follow = 0;
        }
    }

    /* El cursor de texto siempre a la vista mientras se escribe */
    uint32_t cur = np_cursor > np_len ? np_len : np_cursor;
    uint32_t cur_row = np_row_of(cur);
    if (np_follow) {
        int cy = (int)cur_row * NP_LINE_H, view_h = g.ed_h - 2 * NP_PAD_Y;
        if (view_h < NP_LINE_H) view_h = NP_LINE_H;
        if (cy < np_scroll) np_scroll = cy;
        else if (cy + NP_LINE_H > np_scroll + view_h) np_scroll = cy + NP_LINE_H - view_h;
    }
    np_clamp_scroll(&g);

    /* 1. Barra de herramientas */
    fb_fill_rect(win_x, win_y, win_w, NP_TOOLBAR_H, NC_BAR);
    {
        struct np_rect r[NB_COUNT];
        np_btn_rects(&g, r);
        for (int i = 0; i < NB_COUNT; ++i) {
            if (r[i].w <= 0) continue;
            if (np_btn_sep(i)) fb_fill_rect((uint32_t)(r[i].x - 8), (uint32_t)(r[i].y + 6), 1, (uint32_t)(r[i].h - 12), 0x002B3547);
            int en = np_btn_enabled(i);
            int hot = en && (i == np_hover_btn) && !np_ctx_open && dlg_mode == NP_DLG_NONE;
            int kind = SIB_GHOST;
            uint32_t acc = NC_ACCENT;
            if (i == NB_SAVE && np_dirty) { kind = SIB_ACCENT; acc = hot ? 0x0060A5FA : 0x003B82F6; }
            else if (i == NB_FIND && np_find_open) kind = SIB_ON;
            else if (hot) kind = SIB_NEUTRAL;
            si_button(r[i].x, r[i].y, r[i].w, r[i].h, np_btn_icon[i], (NP_LABELS(&g) && i <= NB_SAVE) ? np_btn_label[i] : "", kind, acc, !en);
        }
    }

    /* 2. Ruta del archivo */
    fb_fill_rect(win_x, (uint32_t)g.crumb_y, win_w, NP_CRUMB_H, NC_BAR2);
    fb_fill_rect(win_x, (uint32_t)g.crumb_y, win_w, 1, NC_LINE);
    fb_fill_rect(win_x, (uint32_t)(g.crumb_y + NP_CRUMB_H - 1), win_w, 1, NC_LINE);
    {
        fb_set_clip(g.x, g.crumb_y, g.w, NP_CRUMB_H);
        int32_t cx = g.x + 34, cy = g.crumb_y + NP_CRUMB_H / 2;
        si_icon(SI_FILE, g.x + 21, cy, 15, np_dirty ? 0x00FBBF24 : 0x0073819A);
        const char *p = np_path;
        char seg[64];
        while (*p) {
            while (*p == '/') p++;
            if (!*p) break;
            uint32_t k = 0;
            while (*p && *p != '/') { if (k + 1 < sizeof(seg)) seg[k++] = *p; p++; }
            seg[k] = '\0';
            int last = (*p == '\0');
            np_tx(cx, g.crumb_y, NP_CRUMB_H, seg, 12, last ? 0x00E2E8F0 : 0x0073819A, 0);
            cx += np_tw(seg, 12) + 8;
            if (!last) { np_chevron(cx, cy, 0xFF4B5873u); cx += 12; }
            else if (np_dirty) { fb_fill_rrect_aa(cx, cy - 4, 8, 8, 4, 0xFFF59E0Bu); cx += 14; np_tx(cx, g.crumb_y, NP_CRUMB_H, "sin guardar", 11, 0x00A8823E, 0); }
        }
        fb_reset_clip();
#if defined(__x86_64__)
        {   /* SOMA_247_HABLA: "Leer en voz alta" / "Parar lectura", a la derecha de la ruta */
            struct np_rect b; np_speak_rect(&g, &b);
            int on = np_speaking(), hot = np_mx >= b.x && np_mx < b.x + b.w && np_my >= b.y && np_my < b.y + b.h;
            fb_fill_rounded_rect(b.x, b.y, b.w, b.h, 9, on ? (hot ? 0x00B91C1C : 0x007F1D1D) : (hot ? NC_HOVER : 0x00182133));
            si_icon(on ? SI_STOP : SI_SPEAKER, b.x + 15, b.y + b.h / 2, 13, on ? 0x00FFFFFF : 0x007DD3FC);
            np_tx(b.x + 29, b.y, b.h, np_label(NB_SPEAK), 11, on ? 0x00FFFFFF : 0x00BAE6FD, 0);
        }
#endif
    }

    np_render_find(&g);

    /* 3. Editor */
    fb_fill_rect((uint32_t)g.ed_x, (uint32_t)g.ed_y, (uint32_t)g.ed_w, (uint32_t)g.ed_h, NC_BG);
    fb_fill_rect((uint32_t)g.ed_x, (uint32_t)g.ed_y, NP_GUTTER_W, (uint32_t)g.ed_h, NC_GUTTER);
    fb_fill_rect((uint32_t)(g.ed_x + NP_GUTTER_W), (uint32_t)g.ed_y, 1, (uint32_t)g.ed_h, 0x00161C28);

    uint32_t sel_lo, sel_hi;
    np_sel_range(&sel_lo, &sel_hi);
    int has_sel = sel_hi > sel_lo;
    int32_t top = g.ed_y + NP_PAD_Y - np_scroll;
    uint32_t first = np_scroll > NP_PAD_Y ? (uint32_t)((np_scroll - NP_PAD_Y) / NP_LINE_H) : 0;
    uint32_t line_no = 1;
    for (uint32_t k = 0; k < np_rows[first] && k < np_len; ++k) if (np_text[k] == '\n') line_no++;
    uint32_t cur_line_start = np_line_start(cur);

    uint32_t fql = np_find_open ? str_len(np_fq) : 0;
    fb_set_clip(g.ed_x, g.ed_y, g.ed_w - NP_SB_W, g.ed_h);
    for (uint32_t r = first; r < np_nrows; ++r) {
        int32_t y = top + (int32_t)r * NP_LINE_H;
        if (y >= g.ed_y + g.ed_h) break;
        uint32_t rs = np_rows[r], re = np_row_end(r);
        int line_first = (r == 0) || np_text[rs - 1] == '\n';
        int in_cur_line = (rs >= cur_line_start && rs <= np_line_end(cur));

        /* linea activa (solo sin seleccion, como en los editores habituales) */
        if (in_cur_line && !has_sel && show_cursor)
            fb_fill_rect((uint32_t)(g.ed_x + NP_GUTTER_W + 1), (uint32_t)y, (uint32_t)(g.ed_w - NP_GUTTER_W - 1), NP_LINE_H, NC_CURLINE);

        /* numero de linea */
        if (line_first) {
            char nb[12]; u32_to_str(line_no, nb);
            uint32_t nl = str_len(nb);
            uint32_t ncol = in_cur_line ? 0x00C8D3E5 : NC_GUT_TXT;
            int32_t nx = g.ed_x + NP_GUTTER_W - 10 - (int32_t)nl * 7;
            for (uint32_t k = 0; k < nl; ++k) {
                if (font_vec_available()) font_vec_draw(nx + (int32_t)k * 7, y, (uint32_t)nb[k], ncol, 12, 7, NP_BASE);
                else { char one[2] = { nb[k], 0 }; font_draw_string((uint32_t)(nx + (int32_t)k * 7), (uint32_t)(y + 4), one, ncol, 1); }
            }
        }
        if (r + 1 < np_nrows && np_rows[r + 1] > 0 && np_text[np_rows[r + 1] - 1] == '\n') line_no++;

        /* seleccion: un tramo continuo por fila */
        {
            uint32_t rnext = (r + 1 < np_nrows) ? np_rows[r + 1] : np_len;
            if (has_sel && sel_lo < rnext && sel_hi > rs) {
                uint32_t a = sel_lo > rs ? sel_lo : rs, b = sel_hi < re ? sel_hi : re;
                int32_t x0 = g.tx_x + (int32_t)np_col_of(r, a) * NP_CELL_W;
                int32_t x1 = g.tx_x + (int32_t)np_col_of(r, b) * NP_CELL_W;
                if (sel_hi > re && rnext > re) x1 += NP_CELL_W - 2;      /* el salto de linea tambien esta seleccionado */
                if (x1 > x0) fb_fill_rounded_rect(x0, y, x1 - x0, NP_LINE_H, 2, NC_SEL);
            }
        }

        /* texto */
        uint32_t col = 0, mend = 0;
        if (fql) for (uint32_t j = rs >= fql ? rs - (fql - 1) : 0; j < rs; j++) if (np_match_at(j, np_fq, fql)) mend = j + fql;   /* SOMA_255 */
        for (uint32_t i = rs; i < re; ) {
            uint32_t st = np_step(i), a = np_adv((uint8_t)np_text[i], col);
            int is_sel = (i >= sel_lo && i < sel_hi);
            if (fql && i >= mend && np_match_at(i, np_fq, fql)) mend = i + fql;
            int is_m = i < mend && !is_sel;
            if (is_m) fb_fill_rect((uint32_t)(g.tx_x + (int32_t)col * NP_CELL_W), (uint32_t)(y + 1), a * NP_CELL_W, NP_LINE_H - 2, NC_MATCH);
            np_draw_cp(g.tx_x + (int32_t)col * NP_CELL_W, y, (const uint8_t *)&np_text[i], st,
                       is_sel ? 0x00FFFFFF : NC_TXT, is_sel ? NC_SEL : (is_m ? NC_MATCH : NC_BG), &g);
            col += a; i += st;
        }

        /* cursor de texto */
        if (r == cur_row && show_cursor && !np_ctx_open && dlg_mode == NP_DLG_NONE && (((now - np_caret_t) / 530u) & 1u) == 0u) {
            int32_t cx = g.tx_x + (int32_t)np_col_of(r, cur) * NP_CELL_W;
            fb_fill_rect((uint32_t)(cx - 1), (uint32_t)(y + 1), 2, NP_LINE_H - 2, NC_ACCENT);
        }
    }
    if (np_len == 0) np_tx(g.tx_x + 14, g.ed_y + NP_PAD_Y, NP_LINE_H, "Empieza a escribir, o abre un archivo con Ctrl+O", 12, 0x00475569, 0);   /* SOMA_255 */
    fb_reset_clip();

    /* barra de desplazamiento */
    {
        int32_t ty, th;
        np_sb_thumb(&g, &ty, &th);
        if (np_max_scroll(&g) > 0)
            fb_fill_rrect_aa(g.sb_x + 3, ty, NP_SB_W - 6, th, 3, np_sb_drag ? 0xFF38BDF8u : 0xFF3A465Cu);
    }

    /* 4. Barra de estado */
    fb_fill_rect(win_x, (uint32_t)g.st_y, win_w, NP_STATUS_H, NC_BAR);
    fb_fill_rect(win_x, (uint32_t)g.st_y, win_w, 1, NC_LINE);
    {
        uint32_t led = np_dirty ? 0xFFF59E0Bu : 0xFF10B981u;
        if (np_live || np_hover_btn >= 0) led = 0xFF38BDF8u;
        fb_fill_rrect_aa(g.x + 14, g.st_y + NP_STATUS_H / 2 - 4, 8, 8, 4, led);

        /* derecha: linea, columna y tamano */
        char info[96]; char nb[12];
        uint32_t ln = 1, colc = 1;
        for (uint32_t k = 0; k < cur; ++k) if (np_text[k] == '\n') ln++;
        for (uint32_t k = cur_line_start; k < cur; k += np_step(k)) colc++;
        info[0] = '\0';
        if (has_sel) {
            uint32_t chars = 0;
            for (uint32_t k = sel_lo; k < sel_hi; k += np_step(k)) chars++;
            u32_to_str(chars, nb); ap(info, sizeof(info), nb); ap(info, sizeof(info), chars == 1 ? " seleccionado   " : " seleccionados   ");
        }
        ap(info, sizeof(info), "L\xC3\xADn "); u32_to_str(ln, nb); ap(info, sizeof(info), nb);
        ap(info, sizeof(info), ", Col "); u32_to_str(colc, nb); ap(info, sizeof(info), nb);
        ap(info, sizeof(info), "   "); u32_to_str(np_len, nb); ap(info, sizeof(info), nb); ap(info, sizeof(info), " B   UTF-8");
        int iw = np_tw(info, 12);
        int32_t ix = g.x + g.w - 14 - iw;
        if (ix > g.x + 120) np_tx(ix, g.st_y, NP_STATUS_H, info, 12, NC_DIM, 0);
        else ix = g.x + g.w;

        char full_status[80];
        str_copy(full_status, np_status, sizeof(full_status));
        if (np_dead_key == 1) str_copy(full_status, "Acento activo (pulsa vocal)", sizeof(full_status));
        if (np_hover_btn >= 0 && np_hover_btn < NB_COUNT) str_copy(full_status, np_btn_hint[np_hover_btn], sizeof(full_status));   /* SOMA_255: ayuda del boton */
        fb_set_clip(g.x, g.st_y, ix - 12 - g.x, NP_STATUS_H);
        np_tx(g.x + 30, g.st_y, NP_STATUS_H, full_status, 12, NC_DIM, 0);
        fb_reset_clip();
    }

    /* 5. Menu contextual y dialogos modales */
    render_context_menu();
    if (dlg_mode != NP_DLG_NONE) {
        render_file_dialog(win_x, win_y, win_w, win_h);
    }
}

/* -------------------------------------------------------------------------
 * Control de Eventos de Ratón
 * ------------------------------------------------------------------------- */
static void np_select_all(void) { np_sel = 0; np_cursor = np_len; np_goal_col = -1; }

/* SOMA_247_HABLA: Leer en voz alta / Parar lectura. Lee la seleccion si la hay; si no, todo el documento. */
static void np_speak_toggle(void)
{
#if defined(__x86_64__)
    if (voz_speak_state()) { voz_speak_stop(); clip_toast("Lectura detenida"); return; }
    uint32_t lo = 0, hi = np_len;
    if (np_has_sel()) np_sel_range(&lo, &hi);
    uint32_t k = lo; while (k < hi && (np_text[k] == ' ' || np_text[k] == '\n' || np_text[k] == '\t' || np_text[k] == '\r')) k++;
    if (k >= hi) { clip_toast("No hay texto que leer"); return; }
    int r = voz_speak_start(np_text + lo, hi - lo);
    clip_toast(r == 0 ? (np_has_sel() ? "Leyendo la seleccion en voz alta..." : "Leyendo en voz alta...") : "No se pudo empezar a leer");
#endif
}

static void np_btn_exec(int b)
{
    switch (b) {
    case NB_NEW:    np_new_doc(); break;
    case NB_UNDO:   np_undo(); break;
    case NB_REDO:   np_redo(); break;
    case NB_FIND:   if (np_find_open) np_find_close(); else np_find_open_bar(); break;
    case NB_OPEN:   dlg_mode = NP_DLG_OPEN; dlg_open_documents_folder(); break;
    case NB_SAVE:   notepad_save(); break;
    case NB_SAVEAS: np_saveas_dialog(); break;
    case NB_CUT:    notepad_clip_op(CLIP_OP_CUT); break;
    case NB_COPY:   notepad_clip_op(CLIP_OP_COPY); break;
    case NB_PASTE:  notepad_clip_op(CLIP_OP_PASTE); break;
    case NB_BROWSER: notepad_open_in_browser(np_path); break;
    case NB_SPEAK:  np_speak_toggle(); break;
    default: break;
    }
}

static void np_menu_exec(int id)
{
    switch (id) {
    case MI_CUT:   notepad_clip_op(CLIP_OP_CUT); break;
    case MI_COPY:  notepad_clip_op(CLIP_OP_COPY); break;
    case MI_PASTE: notepad_clip_op(CLIP_OP_PASTE); break;
    case MI_DEL:   if (np_has_sel()) { uint32_t lo, hi; np_sel_range(&lo, &hi); np_delete_range(lo, hi); np_follow = 1; } break;
    case MI_ALL:   np_select_all(); break;
    case MI_LINE:  { uint32_t a, b; np_line_at(np_cursor, &a, &b); np_sel = (int)a; np_cursor = b; np_follow = 1; } break;
    case MI_OPEN:  dlg_mode = NP_DLG_OPEN; dlg_open_documents_folder(); break;
    case MI_SAVE:  notepad_save(); break;
    case MI_BROWSER: notepad_open_in_browser(np_path); break;
    case MI_SPEAK: np_speak_toggle(); break;
    case MI_UNDO:  np_undo(); break;
    case MI_REDO:  np_redo(); break;
    case MI_FIND:  np_find_open_bar(); break;
    default: break;
    }
}

int notepad_handle_click(int32_t mx, int32_t my, uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h) {
    ++np_ver;                                                     /* SOMA_550_NOTAS_QUIETAS */

    uint64_t now = timer_get_uptime_ms();
    np_mx = mx; np_my = my;
    np_caret_t = now;

    if (np_swallow_click) { np_swallow_click = 0; return 1; }

    if (np_ctx_open) {
        int item = np_menu_hit(mx, my);
        int inside = np_menu_inside(mx, my);
        if (inside && (item < 0 || !np_menu_enabled(np_menu[item].id))) return 1;      /* separador o elemento apagado */
        np_ctx_open = 0; np_ctx_hover = -1;
        if (item >= 0) np_menu_exec(np_menu[item].id);
        return 1;
    }

    if (dlg_mode != NP_DLG_NONE) {
        uint32_t dw = 560, dh = 360;
        uint32_t dx = win_x + (win_w > dw ? (win_w - dw) / 2 : 10);
        uint32_t dy = win_y + (win_h > dh ? (win_h - dh) / 2 : 10);

        /* Botón cerrar [X] o Cancelar */
        if ((mx >= (int32_t)(dx + dw - 30) && mx <= (int32_t)(dx + dw - 10) && my >= (int32_t)(dy + 4) && my <= (int32_t)(dy + 26)) ||
            (mx >= (int32_t)(dx + dw - 110) && mx <= (int32_t)(dx + dw - 15) && my >= (int32_t)(dy + dh - 44) && my <= (int32_t)(dy + dh - 18))) {
            dlg_mode = NP_DLG_NONE;
            return 1;
        }

        /* Panel Lugares: Documentos, Workspace, Mis Archivos, Raíz */
        uint32_t pw = 128;
        if (mx >= (int32_t)(dx + 6) && mx <= (int32_t)(dx + pw)) {
            if (my >= (int32_t)(dy + 62) && my <= (int32_t)(dy + 86)) { char d[64]; acceso_carpeta(ACC_DOCUMENTOS, d, sizeof d); dlg_open_folder(d); return 1; }   /* SOMA_363 */
            if (my >= (int32_t)(dy + 90) && my <= (int32_t)(dy + 114)) { char d[64]; acceso_carpeta(ACC_DESCARGAS, d, sizeof d); dlg_open_folder(d); return 1; }
            if (my >= (int32_t)(dy + 118) && my <= (int32_t)(dy + 142)) { dlg_open_folder(acceso_usuario() ? "/usuario" : "/tmp"); return 1; }
            if (my >= (int32_t)(dy + 146) && my <= (int32_t)(dy + 170)) { dlg_open_folder("/usb"); return 1; }
        }

        /* Subir nivel al hacer clic en la barra de ruta */
        uint32_t fx = dx + pw + 10;
        uint32_t fw = dw - pw - 20;
        if (mx >= (int32_t)fx && mx <= (int32_t)(fx + fw) && my >= (int32_t)(dy + 42) && my <= (int32_t)(dy + 68)) {
            dlg_go_up();
            return 1;
        }

        uint32_t list_y = dy + 74;
        uint32_t list_h = 176;

        /* Clic en Scrollbar del modal */
        uint32_t sb_x = fx + fw - 16;
        if (mx >= (int32_t)sb_x && mx <= (int32_t)(fx + fw) && my >= (int32_t)list_y && my <= (int32_t)(list_y + list_h)) {
            uint32_t vis_rows = list_h / 22;
            if (dlg_item_count > (int)vis_rows) {
                int max_s = dlg_item_count - (int)vis_rows;
                int32_t rel = my - (int32_t)list_y;
                if (rel < 0) rel = 0;
                dlg_scroll = (rel * max_s) / (int32_t)list_h;
                if (dlg_scroll > max_s) dlg_scroll = max_s;
            }
            return 1;
        }

        /* Clic en lista de archivos */
        if (mx >= (int32_t)fx && mx < (int32_t)sb_x && my >= (int32_t)list_y && my <= (int32_t)(list_y + list_h)) {
            int row = (my - (int32_t)list_y) / 22;
            int idx = dlg_scroll + row;
            if (idx >= 0 && idx < dlg_item_count) {
                uint64_t now = timer_get_uptime_ms();
                int is_dbl = (dlg_sel_idx == idx && (now - dlg_last_click < 400));
                dlg_last_click = now;
                dlg_sel_idx = idx;

                if (dlg_items[idx].is_dir) {
                    if (is_dbl) {
                        if (str_eq(dlg_items[idx].name, "..")) dlg_go_up();
                        else {
                            char sub[128];
                            path_join(dlg_folder, dlg_items[idx].name, sub, sizeof(sub));
                            dlg_open_folder(sub);
                        }
                    }
                } else {
                    str_copy(dlg_filename, dlg_items[idx].name, sizeof(dlg_filename));
                    dlg_filename_len = str_len(dlg_filename);
                    if (is_dbl) {
                        char target[128];
                        path_join(dlg_folder, dlg_filename, target, sizeof(target));
                        if (dlg_mode == NP_DLG_OPEN) notepad_load_file(target);
                        else { np_named = 1, str_copy(np_path, target, sizeof(np_path)); notepad_save(); }
                        dlg_mode = NP_DLG_NONE;
                    }
                }
            }
            return 1;
        }

        /* Clic dentro de la caja de texto del nombre de archivo (o botón [x] de borrado) */
        uint32_t in_box_x = dx + 84;
        uint32_t in_box_y = dy + dh - 52 + 8;
        uint32_t in_box_w = 230;
        uint32_t in_box_h = 26;

        if (mx >= (int32_t)in_box_x && mx <= (int32_t)(in_box_x + in_box_w) &&
            my >= (int32_t)in_box_y && my <= (int32_t)(in_box_y + in_box_h)) {
            /* Si pulsa sobre la [x] en el borde derecho, vacía el nombre */
            if (mx >= (int32_t)(in_box_x + in_box_w - 22)) {
                dlg_filename[0] = '\0';
                dlg_filename_len = 0;
            }
            return 1;
        }

        /* Botón de acción (Abrir / Guardar) */
        uint32_t btn_main_x = dx + dw - 225;
        if (mx >= (int32_t)btn_main_x && mx <= (int32_t)(btn_main_x + 105) &&
            my >= (int32_t)(dy + dh - 44) && my <= (int32_t)(dy + dh - 18)) {
            char target[128];
            char final_name[64];
            str_copy(final_name, dlg_filename, sizeof(final_name));

            /* Añadir extensión .txt automáticamente si no se ha introducido ninguna */
            if (dlg_mode == NP_DLG_SAVE_AS && dlg_filename_len > 0) {
                int has_dot = 0;
                for (uint32_t k = 0; k < dlg_filename_len; ++k) {
                    if (dlg_filename[k] == '.') { has_dot = 1; break; }
                }
                if (!has_dot) ap(final_name, sizeof(final_name), ".txt");
            }

            path_join(dlg_folder, final_name, target, sizeof(target));
            if (dlg_mode == NP_DLG_OPEN) notepad_load_file(target);
            else { np_named = 1, str_copy(np_path, target, sizeof(np_path)); notepad_save(); }
            dlg_mode = NP_DLG_NONE;
            return 1;
        }
        return 1;
    }

    struct np_geo g;
    np_geo_of(&g, win_x, win_y, win_w, win_h);
    np_layout(g.cols);
    np_clamp_scroll(&g);

#if defined(__x86_64__)
    {   /* SOMA_247_HABLA: boton de la tira de la ruta */
        struct np_rect b; np_speak_rect(&g, &b);
        if (mx >= b.x && mx < b.x + b.w && my >= b.y && my < b.y + b.h) { np_speak_toggle(); return 1; }
    }
#endif
    /* Barra de herramientas */
    {
        int b = np_btn_hit(&g, mx, my);
        if (b >= 0) { if (np_btn_enabled(b)) np_btn_exec(b); return 1; }
    }
    if (np_find_open && my >= g.find_y && my < g.find_y + NP_FIND_H && mx >= g.x && mx < g.x + g.w) {   /* SOMA_255: barra de busqueda */
        int h = np_find_hit(&g, mx, my);
        if (h == 1) { np_find_focus = 1; tf_press(&np_fq_tf, mx, my, keyboard_shift_held()); }
        else if (h == 2) np_find_next(-1, 0);
        else if (h == 3) np_find_next(1, 0);
        else if (h == 4) np_find_close();
        return 1;
    }
    if (my < g.ed_y || my >= g.ed_y + g.ed_h || mx < g.ed_x || mx >= g.ed_x + g.ed_w) return 0;
    np_find_focus = 0;                                  /* el foco vuelve al texto */

    /* Barra de desplazamiento: arrastrar el tirador o saltar una pagina */
    if (mx >= g.sb_x - 2) {
        int32_t ty, th;
        np_sb_thumb(&g, &ty, &th);
        if (np_max_scroll(&g) > 0) {
            if (my >= ty && my < ty + th) { np_sb_drag = 1; np_sb_grab = my - ty; }
            else {
                int page = g.ed_h - 2 * NP_LINE_H;
                np_scroll += (my < ty) ? -page : page;
                np_clamp_scroll(&g);
            }
            np_follow = 0;
        }
        return 1;
    }

    /* Texto: un clic situa el cursor, dos seleccionan la palabra, tres la linea; arrastrar extiende la seleccion */
    uint32_t caret, chr;
    np_hit(&g, mx, my, &caret, &chr);
    int32_t ddx = mx - np_last_click_x, ddy = my - np_last_click_y;
    if (now - np_last_click_time < 450 && ddx > -5 && ddx < 5 && ddy > -5 && ddy < 5) np_click_count = (np_click_count % 3) + 1;
    else np_click_count = 1;
    np_last_click_time = now; np_last_click_x = mx; np_last_click_y = my;
    np_goal_col = -1;
    np_follow = 1;

    if (mx < g.ed_x + NP_GUTTER_W) {                    /* margen de numeros: linea entera */
        uint32_t a, b; np_line_at(chr, &a, &b);
        np_sel = (int)a; np_cursor = b; np_anchor_lo = a; np_anchor_hi = b; np_sel_mode = 2; np_dragging = 1;
        return 1;
    }
    if (keyboard_shift_held() && np_click_count == 1) {  /* Mayus + clic: extiende desde el ancla actual */
        if (np_sel < 0) np_sel = (int)np_cursor;
        np_cursor = caret;
        np_anchor_lo = np_anchor_hi = (uint32_t)np_sel; np_sel_mode = 0; np_dragging = 1;
        return 1;
    }
    if (np_click_count == 2) {
        uint32_t a, b; np_word_at(chr, &a, &b);
        np_sel = (int)a; np_cursor = b; np_anchor_lo = a; np_anchor_hi = b; np_sel_mode = 1;
    } else if (np_click_count == 3) {
        uint32_t a, b; np_line_at(chr, &a, &b);
        np_sel = (int)a; np_cursor = b; np_anchor_lo = a; np_anchor_hi = b; np_sel_mode = 2;
    } else {
        np_cursor = caret; np_sel = -1; np_anchor_lo = np_anchor_hi = caret; np_sel_mode = 0;
    }
    np_dragging = 1;
    return 1;
}

/* Abre el menu de edicion justo bajo el puntero (se voltea si no cabe y nunca sale de la ventana) */
int notepad_handle_right_click(int32_t mx, int32_t my, uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h) {
    ++np_ver;                                                     /* SOMA_550_NOTAS_QUIETAS */

    if (dlg_mode != NP_DLG_NONE) return 1;
    struct np_geo g;
    np_geo_of(&g, win_x, win_y, win_w, win_h);
    np_layout(g.cols);
    np_dragging = 0; np_sb_drag = 0;

    /* clic derecho sobre el texto y fuera de la seleccion: el cursor va al punto pulsado (como en cualquier editor) */
    if (mx >= g.ed_x + NP_GUTTER_W && mx < g.sb_x && my >= g.ed_y && my < g.ed_y + g.ed_h) {
        uint32_t caret, chr, lo, hi;
        np_hit(&g, mx, my, &caret, &chr);
        np_sel_range(&lo, &hi);
        if (!(hi > lo && chr >= lo && chr < hi)) { np_cursor = caret; np_sel = -1; np_goal_col = -1; }
    }

    int32_t mh = np_ctx_height();
    int32_t x = mx + 1, y = my + 1;
    int32_t x_min = (int32_t)win_x + 4, x_max = (int32_t)(win_x + win_w) - CTX_W - 4;
    int32_t y_min = (int32_t)win_y + 4, y_max = (int32_t)(win_y + win_h) - mh - 12;
    if (x > x_max) x = mx - CTX_W;                       /* no cabe a la derecha: se abre hacia la izquierda */
    if (y > y_max) y = my - mh;                          /* no cabe hacia abajo: se abre hacia arriba */
    if (x > x_max) x = x_max;
    if (x < x_min) x = x_min;
    if (y > y_max) y = y_max;
    if (y < y_min) y = y_min;
    np_ctx_x = x; np_ctx_y = y;
    np_ctx_open = 1;
    np_ctx_hover = np_menu_hit(mx, my);
    np_caret_t = timer_get_uptime_ms();
    return 1;
}

/* SOMA_PARCHE_028_UI: movimiento, arrastre, rueda y boton derecho. Lo llama la GUI con cada evento del raton y con
 * las coordenadas reales del puntero. Devuelve 1 si hay que repintar la ventana. */
int notepad_mouse(int32_t mx, int32_t my, uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h,
                  int wheel, int left_held, int right_click) {
    ++np_ver;                                                     /* SOMA_550_NOTAS_QUIETAS */
    struct np_geo g;
    np_geo_of(&g, win_x, win_y, win_w, win_h);
    np_layout(g.cols);
    int redraw = 0;
    int moved = (mx != np_mx || my != np_my);
    int press = left_held && !np_prev_left, release = !left_held && np_prev_left;
    int inside = (mx >= g.x && mx < g.x + g.w && my >= g.y && my < g.y + g.h);
    np_mx = mx; np_my = my; np_prev_left = left_held;
    if (!left_held) np_swallow_click = 0;

    if (dlg_mode != NP_DLG_NONE) {
        np_dragging = 0; np_sb_drag = 0;
        if (wheel && inside) {
            int vis = 176 / 22, max_s = dlg_item_count - vis;
            dlg_scroll -= wheel;
            if (dlg_scroll > max_s) dlg_scroll = max_s;
            if (dlg_scroll < 0) dlg_scroll = 0;
            redraw = 1;
        }
        return redraw;
    }

    if (np_ctx_open) {
        int h = np_menu_hit(mx, my);
        if (h != np_ctx_hover) { np_ctx_hover = h; redraw = 1; }
        if (press && !np_menu_inside(mx, my)) {            /* clic fuera del menu: se cierra y ese clic no hace nada mas */
            np_ctx_open = 0; np_ctx_hover = -1; redraw = 1;
            if (inside) np_swallow_click = 1;
        }
        if (!right_click) return redraw;
    }
    if (right_click) {
        if (!inside) { if (np_ctx_open) { np_ctx_open = 0; return 1; } return redraw; }
        notepad_handle_right_click(mx, my, win_x, win_y, win_w, win_h);
        return 1;
    }

    if (np_find_open && np_find_focus && tf_drag(&np_fq_tf, mx, my, left_held)) redraw = 1;     /* SOMA_255 */
    if (release) {
        if (np_dragging || np_sb_drag) redraw = 1;
        np_dragging = 0; np_sb_drag = 0;
        if (np_sel == (int)np_cursor) np_sel = -1;
    }
    if (left_held && np_sb_drag) { np_sb_to(&g, my); np_clamp_scroll(&g); return 1; }
    if (left_held && np_dragging && moved) { np_clamp_scroll(&g); np_drag_to(&g, mx, my); redraw = 1; }

    if (wheel && inside) {
        np_scroll -= wheel * 3 * NP_LINE_H;
        np_clamp_scroll(&g);
        np_follow = 0;
        if (left_held && np_dragging) np_drag_to(&g, mx, my);
        redraw = 1;
    }

    int hb = (inside && !left_held) ? np_btn_hit(&g, mx, my) : -1;
    if (hb != np_hover_btn) { np_hover_btn = hb; redraw = 1; }
    return redraw;
}

/* Esc: cierra el menu o el dialogo abiertos. Devuelve 1 si lo ha usado (la GUI no debe salir entonces). */
int notepad_escape(void) {
    ++np_ver;                                                     /* SOMA_550_NOTAS_QUIETAS */

    if (np_ctx_open) { np_ctx_open = 0; np_ctx_hover = -1; return 1; }
    if (dlg_mode != NP_DLG_NONE) { dlg_mode = NP_DLG_NONE; return 1; }
    if (np_find_open) { np_find_close(); return 1; }        /* SOMA_255 */
    return 0;
}

/* -------------------------------------------------------------------------
 * Control de Teclado con Acentos en Español (á, é, í, ó, ú, ñ)
 * ------------------------------------------------------------------------- */
void notepad_handle_key(char c) {
    ++np_ver;                                                     /* SOMA_550_NOTAS_QUIETAS */

    /* Edición de texto activa dentro del Diálogo de Archivos */
    if (dlg_mode != NP_DLG_NONE) {
        if (c == 27) { dlg_mode = NP_DLG_NONE; return; }
        if (c == '\r' || c == '\n') {
            char target[128];
            char final_name[64];
            str_copy(final_name, dlg_filename, sizeof(final_name));

            if (dlg_mode == NP_DLG_SAVE_AS && dlg_filename_len > 0) {
                int has_dot = 0;
                for (uint32_t k = 0; k < dlg_filename_len; ++k) {
                    if (dlg_filename[k] == '.') { has_dot = 1; break; }
                }
                if (!has_dot) ap(final_name, sizeof(final_name), ".txt");
            }

            path_join(dlg_folder, final_name, target, sizeof(target));
            if (dlg_mode == NP_DLG_OPEN) notepad_load_file(target);
            else { np_named = 1, str_copy(np_path, target, sizeof(np_path)); notepad_save(); }
            dlg_mode = NP_DLG_NONE;
            return;
        }

        /* Borrar caracteres (Backspace, DEL y Supr) */
        if (c == '\b' || (uint8_t)c == 127 || c == 4) {
            if (dlg_filename_len > 0) {                 /* SOMA_255: quita un caracter UTF-8 entero */
                uint32_t pv = utf8_prev(dlg_filename, dlg_filename_len);
                dlg_filename_len = pv; dlg_filename[pv] = '\0';
            }
            return;
        }

        /* Ctrl+A dentro del modal: vaciar para escribir de nuevo */
        if (c == 1) {
            dlg_filename[0] = '\0';
            dlg_filename_len = 0;
            return;
        }

        /* Escritura de caracteres en el nombre de archivo */
        if ((((uint8_t)c >= 32 && (uint8_t)c <= 126) || (uint8_t)c >= 0x80) && c != '/' && c != '\\' && dlg_filename_len < sizeof(dlg_filename) - 5) {
            dlg_filename[dlg_filename_len++] = c;
            dlg_filename[dlg_filename_len] = '\0';
            return;
        }
        return;
    }

    int shift = keyboard_shift_held();
    int ctrl = keyboard_ctrl_held();
    np_follow = 1;
    np_caret_t = timer_get_uptime_ms();
    if (np_ctx_open) { np_ctx_open = 0; np_ctx_hover = -1; if (c == 27) return; }   /* SOMA_PARCHE_028_UI */
    if (np_find_open && np_find_focus) {                          /* SOMA_255: teclas para la barra de busqueda */
        int keep = ctrl && (c == 's' || c == 'S' || c == 19 || c == 'o' || c == 'O' || c == 15 || c == 'b' || c == 'B' || c == 'z' || c == 'Z' || c == 'y' || c == 'Y');
        if (!keep) {
            int md = keyboard_last_mods(), fshift = shift || (md & 2), fctrl = ctrl || (md & 1);
            if (c == 27) { np_find_close(); return; }
            if (fctrl && (c == 'f' || c == 'F' || c == 6)) { tf_select_all(&np_fq_tf); return; }
            int r = tf_key(&np_fq_tf, c, fctrl, fshift);
            if (r == TF_ENTER) np_find_next(fshift ? -1 : 1, 0);
            else if (r == TF_EDIT) np_find_next(1, 1);
            else if (r == TF_ESC) np_find_close();
            else if (r == TF_TAB) np_find_focus = 0;
            return;
        }
    }
    if (c != 16 && c != 14) np_goal_col = -1;

    if (np_cursor > np_len) np_cursor = np_len;

    /* Atajos universales con Ctrl */
    if (ctrl) {
        np_dead_key = 0;
        np_utf8_lead = 0;
        if (c == 's' || c == 'S' || c == 19) { if (shift) np_saveas_dialog(); else notepad_save(); return; }
        if (c == 'z' || c == 'Z' || c == 26) { if (shift) np_redo(); else np_undo(); return; }      /* SOMA_255 */
        if (c == 'y' || c == 'Y' || c == 25) { np_redo(); return; }
        if (c == 'f' || c == 'F' || c == 6) { np_find_open_bar(); return; }     /* Ctrl+F llega como el codigo 6 (el mismo de la flecha derecha) */
        if (c == 'o' || c == 'O' || c == 15) { dlg_mode = NP_DLG_OPEN; dlg_open_documents_folder(); return; }
        if (c == 'b' || c == 'B') { notepad_open_in_browser(np_path); return; }
        if (c == 'c' || c == 'C' || c == 3)  { notepad_clip_op(CLIP_OP_COPY); return; }
        if (c == 'x' || c == 'X' || c == 24) { notepad_clip_op(CLIP_OP_CUT); return; }
        if (c == 'v' || c == 'V' || c == 22) { notepad_clip_op(CLIP_OP_PASTE); return; }
        if (c == 'a' || c == 'A' || c == 1)  { np_sel = 0; np_cursor = np_len; np_follow = 0; return; }
    }

    /* Ensamblador de secuencias multibyte UTF-8 nativas */
    if (np_utf8_lead != 0) {
        if (((uint8_t)c & 0xC0) == 0x80) {
            char u2[3] = { (char)np_utf8_lead, c, '\0' };
            np_utf8_lead = 0;
            np_insert_bytes(u2, 2);
            return;
        }
        np_utf8_lead = 0;
    }
    if ((uint8_t)c >= 0xC0 && (uint8_t)c <= 0xF7) {
        np_utf8_lead = (uint8_t)c;
        return;
    }

    /* Conversión de bytes Latin-1 directos */
    if ((uint8_t)c == 0xE1) { np_insert_bytes("\xC3\xA1", 2); return; } /* á */
    if ((uint8_t)c == 0xE9) { np_insert_bytes("\xC3\xA9", 2); return; } /* é */
    if ((uint8_t)c == 0xED) { np_insert_bytes("\xC3\xAD", 2); return; } /* í */
    if ((uint8_t)c == 0xF3) { np_insert_bytes("\xC3\xB3", 2); return; } /* ó */
    if ((uint8_t)c == 0xFA) { np_insert_bytes("\xC3\xBA", 2); return; } /* ú */
    if ((uint8_t)c == 0xC1) { np_insert_bytes("\xC3\x81", 2); return; } /* Á */
    if ((uint8_t)c == 0xC9) { np_insert_bytes("\xC3\x89", 2); return; } /* É */
    if ((uint8_t)c == 0xCD) { np_insert_bytes("\xC3\x8D", 2); return; } /* Í */
    if ((uint8_t)c == 0xD3) { np_insert_bytes("\xC3\x93", 2); return; } /* Ó */
    if ((uint8_t)c == 0xDA) { np_insert_bytes("\xC3\x9A", 2); return; } /* Ú */
    if ((uint8_t)c == 0xFC) { np_insert_bytes("\xC3\xBC", 2); return; } /* ü */
    if ((uint8_t)c == 0xDC) { np_insert_bytes("\xC3\x9C", 2); return; } /* Ü */

    /* MÁQUINA DE ESTADOS: TECLAS MUERTAS PARA ACENTOS EN ESPAÑOL */
    if (np_dead_key == 1) {
        np_dead_key = 0;
        if (c == 'a') { np_insert_bytes("\xC3\xA1", 2); return; }
        if (c == 'e') { np_insert_bytes("\xC3\xA9", 2); return; }
        if (c == 'i') { np_insert_bytes("\xC3\xAD", 2); return; }
        if (c == 'o') { np_insert_bytes("\xC3\xB3", 2); return; }
        if (c == 'u') { np_insert_bytes("\xC3\xBA", 2); return; }
        if (c == 'A') { np_insert_bytes("\xC3\x81", 2); return; }
        if (c == 'E') { np_insert_bytes("\xC3\x89", 2); return; }
        if (c == 'I') { np_insert_bytes("\xC3\x8D", 2); return; }
        if (c == 'O') { np_insert_bytes("\xC3\x93", 2); return; }
        if (c == 'U') { np_insert_bytes("\xC3\x9A", 2); return; }
        if (c == ' ') { np_insert_bytes("'", 1); return; }
        if (c == 0x27 || (uint8_t)c == 0xB4) { np_insert_bytes("''", 2); return; }
        np_insert_bytes("'", 1);
    } else if (np_dead_key == 2) {
        np_dead_key = 0;
        if (c == 'n') { np_insert_bytes("\xC3\xB1", 2); return; }
        if (c == 'N') { np_insert_bytes("\xC3\x91", 2); return; }
        if (c == ' ') { np_insert_bytes("~", 1); return; }
        np_insert_bytes("~", 1);
    } else if (np_dead_key == 3) {
        np_dead_key = 0;
        if (c == 'u') { np_insert_bytes("\xC3\xBC", 2); return; }
        if (c == 'U') { np_insert_bytes("\xC3\x9C", 2); return; }
        if (c == ' ') { np_insert_bytes("\"", 1); return; }
        np_insert_bytes("\"", 1);
    }

    /* Tecla de acento agudo */
    if ((uint8_t)c == 0xB4 || c == 0x27 || c == 0x60) {
        np_dead_key = 1;
        str_copy(np_status, "Acento activo (pulsa vocal)", sizeof(np_status));
        return;
    }
    if ((uint8_t)c == 0xA8 || c == '"') {
        np_dead_key = 3;
        return;
    }
    if (c == '~') {
        np_dead_key = 2;
        return;
    }

    /* Caracteres en español nativos */
    if ((uint8_t)c == 0xF1 || (uint8_t)c == 164) { np_insert_bytes("\xC3\xB1", 2); return; } /* ñ */
    if ((uint8_t)c == 0xD1 || (uint8_t)c == 165) { np_insert_bytes("\xC3\x91", 2); return; } /* Ñ */
    if ((uint8_t)c == 0xBF || (uint8_t)c == 168) { np_insert_bytes("\xC2\xBF", 2); return; } /* ¿ */
    if ((uint8_t)c == 0xA1 || (uint8_t)c == 173) { np_insert_bytes("\xC2\xA1", 2); return; } /* ¡ */

    /* Teclas de Navegación */
    if (c == 2) {
        uint32_t lo, hi; np_sel_range(&lo, &hi);
        if (!shift && hi > lo) np_move(lo, 0);
        else np_move(utf8_prev(np_text, np_cursor), shift);
    } else if (c == 6) {
        uint32_t lo, hi; np_sel_range(&lo, &hi);
        if (!shift && hi > lo) np_move(hi, 0);
        else np_move(utf8_next(np_text, np_cursor, np_len), shift);
    } else if (c == 16 || c == 14) {
        /* SOMA_PARCHE_028_UI: arriba / abajo por filas visuales (las que se ven), conservando la columna */
        np_layout(np_cols_last ? np_cols_last : 80u);
        uint32_t r = np_row_of(np_cursor);
        int keep = np_goal_col >= 0 ? np_goal_col : (int)np_col_of(r, np_cursor);
        if (c == 16) np_move(r > 0 ? np_pos_at_col(r - 1, (uint32_t)keep) : 0, shift);
        else np_move(r + 1 < np_nrows ? np_pos_at_col(r + 1, (uint32_t)keep) : np_len, shift);
        np_goal_col = keep;
    } else if (c == 1) {
        np_move(np_line_start(np_cursor), shift);
    } else if (c == 5) {
        np_move(np_line_end(np_cursor), shift);
    } else if (c == 4) {
        if (np_has_sel()) {
            uint32_t lo, hi; np_sel_range(&lo, &hi);
            np_delete_range(lo, hi);
        } else if (np_cursor < np_len) {
            uint32_t next = utf8_next(np_text, np_cursor, np_len);
            np_delete_range(np_cursor, next);
        }
    } else if (c == '\b' || c == 127) {
        if (np_has_sel()) {
            uint32_t lo, hi; np_sel_range(&lo, &hi);
            np_delete_range(lo, hi);
        } else if (np_cursor > 0) {
            uint32_t prev = utf8_prev(np_text, np_cursor);
            np_delete_range(prev, np_cursor);
        }
    } else if (c == '\t') {
        np_insert_bytes("    ", 4);
    } else if (c == '\r' || c == '\n') {
        uint32_t ls = np_line_start(np_cursor);
        uint32_t sp = 0;
        while (ls + sp < np_cursor && np_text[ls + sp] == ' ' && sp < 32) sp++;
        char indent[34]; indent[0] = '\n';
        for (uint32_t k = 0; k < sp; ++k) indent[1 + k] = ' ';
        indent[1 + sp] = '\0';
        np_insert_bytes(indent, 1 + sp);
    } else if ((uint8_t)c >= 32 && (uint8_t)c <= 126) {
        np_insert_bytes(&c, 1);
    }
}

/* -------------------------------------------------------------------------
 * Portapapeles
 * ------------------------------------------------------------------------- */
int notepad_clip_op(int op) {
    ++np_ver;                                                     /* SOMA_550_NOTAS_QUIETAS */

    char msg[64];
    if (np_find_open && np_find_focus) { tf_clip(&np_fq_tf, op); if (op == CLIP_OP_PASTE) np_find_next(1, 1); return 1; }   /* SOMA_255 */
    if (op == CLIP_OP_PASTE) {
        uint32_t n = 0;
        const char *t = clip_text(&n);
        if (!t || n == 0) { clip_toast("Portapapeles vacio"); return 1; }
        uint32_t room = NP_MAX_SIZE - 2 - np_len;
        if (np_has_sel()) { uint32_t lo, hi; np_sel_range(&lo, &hi); room += hi - lo; }
        static char tmp[NP_MAX_SIZE]; uint32_t k = 0;

        for (uint32_t i = 0; i < n && k < room && k < sizeof(tmp) - 1; ++i) {
            char ch = t[i];
            if (ch == '\r') continue;
            if (ch == '\t') ch = ' ';
            if ((uint8_t)ch < 32 && ch != '\n') continue;
            tmp[k++] = ch;
        }
        np_insert_bytes(tmp, k);
        np_follow = 1;
        clip_status_text(msg, sizeof msg, "Pegado: ", k);
        str_copy(np_status, msg, sizeof(np_status));
        clip_toast(msg);
        return 1;
    }

    uint32_t lo, hi;
    if (np_has_sel()) np_sel_range(&lo, &hi);
    else if (op == CLIP_OP_COPY) { lo = 0; hi = np_len; }
    else { lo = np_line_start(np_cursor); hi = np_line_end(np_cursor); if (hi < np_len) hi++; }

    if (hi <= lo) { clip_toast("Nada que copiar"); return 1; }
    clip_set_text(np_text + lo, hi - lo);
    if (op == CLIP_OP_CUT) { np_delete_range(lo, hi); np_follow = 1; }
    clip_status_text(msg, sizeof msg, op == CLIP_OP_CUT ? "Cortado: " : "Copiado: ", hi - lo);
    str_copy(np_status, msg, sizeof(np_status));
    clip_toast(msg);
    return 1;
}

/* -------------------------------------------------------------------------
 * Live Hook (IA SOMA)
 * ------------------------------------------------------------------------- */
void notepad_live_begin(const char *path, const char *data, uint32_t len) {
    ++np_ver;                                                     /* SOMA_550_NOTAS_QUIETAS */

    static char np_def[96];                                               /* SOMA_363_ACCESO */
    if (!path) { np_ruta_nueva(np_def, sizeof np_def); path = np_def; }
    if (!data) { data = ""; len = 0; }
    if (len > NP_MAX_SIZE - 2) len = NP_MAX_SIZE - 2;

    np_named = 1, str_copy(np_path, path, sizeof(np_path));
    np_len = 0;
    np_text[0] = '\0';
    np_cursor = 0;
    np_live_src = data;
    np_live_len = len;
    np_live_pos = 0;
    np_live = 1;
    np_follow = 1;
    np_dirty = 0;
    np_uh_n = np_uh_tot = np_uh_pool = 0; np_uh_link_next = 0;
    str_copy(np_status, "SOMA escribiendo en vivo...", sizeof(np_status));
}

uint32_t notepad_live_step(uint32_t chunk) {
    ++np_ver;                                                     /* SOMA_550_NOTAS_QUIETAS */

    if (!np_live || !np_live_src) return 0;
    if (chunk == 0) chunk = 1;

    while (chunk > 0 && np_live_pos < np_live_len && np_len < NP_MAX_SIZE - 2) {
        char ch = np_live_src[np_live_pos++];
        chunk--;
        if (ch == '\r') continue;
        np_text[np_len++] = ch;
    }
    np_text[np_len] = '\0';
    np_cursor = np_len;
    np_follow = 1;

    if (np_len >= NP_MAX_SIZE - 2) np_live_pos = np_live_len;
    return np_live_len - np_live_pos;
}

void notepad_live_end(void) {
    ++np_ver;                                                     /* SOMA_550_NOTAS_QUIETAS */

    np_live = 0;
    np_live_src = 0;
    np_cursor = np_len;
    np_dirty = 0;
    np_uh_n = np_uh_tot = np_uh_pool = 0; np_uh_link_next = 0;
    str_copy(np_status, "Archivo generado por SOMA", sizeof(np_status));
}



#undef np_text
#undef np_len
#undef np_cursor
#undef np_path
#undef np_scroll
#undef np_status
#undef np_dirty
#undef np_sel
#undef np_dragging
#undef np_sel_mode
#undef np_anchor_lo
#undef np_anchor_hi
#undef np_click_count
#undef np_last_click_time
#undef np_last_click_x
#undef np_last_click_y
#undef np_swallow_click
#undef np_sb_drag
#undef np_sb_grab
#undef np_caret_t
#undef np_goal_col
#undef np_dead_key
#undef np_utf8_lead
#undef np_follow
#undef np_live
#undef np_live_src
#undef np_live_len
#undef np_live_pos
#undef np_ctx_open
#undef np_ctx_x
#undef np_ctx_y
#undef np_ctx_hover
#undef dlg_mode
#undef dlg_folder
#undef dlg_filename
#undef dlg_filename_len
#undef dlg_items
#undef dlg_item_count
#undef dlg_sel_idx
#undef dlg_scroll
#undef dlg_last_click
#undef np_cols_last
#undef np_named
#undef np_uh
#undef np_uh_n
#undef np_uh_tot
#undef np_uh_pool
#undef np_uh_link_next
#undef np_uh_data
#undef np_find_open
#undef np_find_focus
#undef np_fq
#undef np_fq_tf
/* SOMA_211_NOTAS: instancias */
static void np_inst_defaults(struct np_inst *p)
{
    memset(p, 0, sizeof *p);
    np_ruta_nueva(p->np_path, sizeof p->np_path);                                     /* SOMA_363_ACCESO */
    str_copy(p->np_status, "Nuevo documento", sizeof p->np_status);
    p->np_sel = -1; p->np_goal_col = -1; p->np_ctx_hover = -1;
    p->dlg_mode = NP_DLG_NONE;
    str_copy(p->dlg_folder, "/usuario/Documentos", sizeof p->dlg_folder);
    str_copy(p->dlg_filename, "notas.txt", sizeof p->dlg_filename);
    p->dlg_filename_len = 9; p->dlg_sel_idx = -1;
}
static int np_inst_used[NP_INST_MAX + 1];
int notepad_inst_new(void)
{
    ++np_ver;                                                     /* SOMA_550_NOTAS_QUIETAS */
    for (int k = 1; k <= NP_INST_MAX; ++k) {
        if (np_inst_used[k]) continue;
        if (!np_insts[k]) {
            np_insts[k] = (struct np_inst *)kmalloc(sizeof(struct np_inst));
            if (!np_insts[k]) return 0;
        }
        np_inst_defaults(np_insts[k]);
        np_inst_used[k] = 1;
        NP = np_insts[k];
        return k;
    }
    return 0;
}
void notepad_select(int slot)
{
    if (slot >= 1 && slot <= NP_INST_MAX && np_insts[slot] && NP != np_insts[slot]) { NP = np_insts[slot]; ++np_ver; }   /* SOMA_550_NOTAS_QUIETAS: ++np_ver si cambia */
}
void notepad_inst_drop(int slot)
{
    ++np_ver;                                                     /* SOMA_550_NOTAS_QUIETAS */
    if (slot < 1 || slot > NP_INST_MAX || !np_inst_used[slot]) return;
    np_inst_used[slot] = 0;
    if (NP == np_insts[slot]) NP = &np_inst1;
    if (slot != 1 && np_insts[slot]) { kfree(np_insts[slot]); np_insts[slot] = 0; }
}
int notepad_inst_find(const char *path)
{
    for (int k = 1; k <= NP_INST_MAX; ++k) {
        if (!np_inst_used[k] || !np_insts[k] || !path || !np_insts[k]->np_named) continue;
        const char *a = np_insts[k]->np_path, *b = path;
        while (*a && *a == *b) { a++; b++; }
        if (!*a && !*b) return k;
    }
    return 0;
}
const char *notepad_inst_name(int slot)
{
    if (slot < 1 || slot > NP_INST_MAX || !np_insts[slot] || !np_insts[slot]->np_named) return "";
    const char *p = np_insts[slot]->np_path, *n = p;
    for (; *p; ++p) if (*p == '/') n = p + 1;
    return n;
}
int notepad_inst_dirty(int slot) { return slot >= 1 && slot <= NP_INST_MAX && np_insts[slot] ? np_insts[slot]->np_dirty : 0; }

/* SOMA_550_NOTAS_QUIETAS */
uint32_t notepad_version(void)
{
    uint64_t now = timer_get_uptime_ms();
    uint32_t v = np_ver * 4u;
    if (NP) {
        v += (uint32_t)(((now - NP->np_caret_t) / 530u) & 1u);
        if (NP->dlg_mode != NP_DLG_NONE) v += (uint32_t)(((now / 400u) & 1u) << 1);
    }
    return v;
}
