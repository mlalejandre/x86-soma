/* SOMA_PARCHE_ARCHIVOS: explorador de archivos profesional con Biblioteca por categorias.
 *
 *  - Biblioteca virtual: Imagenes, Video, Audio, Documentos, Textos, Programas, Web, Comprimidos y Otros. Reune los archivos
 *    de RamFS y del almacen grande BIGFS por extension, sin moverlos de sitio.
 *  - "Organizar": mueve de verdad los archivos sueltos de la carpeta actual a subcarpetas por categoria (con deshacer).
 *  - Navegacion por RamFS y por BIGFS, ruta navegable (migas de pan), busqueda, columnas ordenables, iconos por tipo,
 *    vista previa (texto, BMP, WAV, AVI), apertura segun el tipo y portapapeles (SOMA_PARCHE_PORTAPAPELES, incluido aqui).
 */
#include "fm.h"
#include "raton_quieto.h"
#include "rueda.h"   /* SOMA_1304_RUEDA */
#include "llavero.h"          /* SOMA_585_CAJA_FUERTE */
#include "fb.h"
#include "gui_font.h"
#include "mouse.h"
#include "console.h"
#include "fs.h"
#include "unidades.h"      /* SOMA_268_ACCESO: /usuario */
#include "agent_policy.h"   /* SOMA_268_ACCESO: usuario_ruta_escribible */
#include "medios.h"         /* SOMA_363_ACCESO: /usb */
#include "mem.h"
#include "arch.h"
#include "rtc.h"
#include "sysinfo.h"
#include "idt.h"
#include "shell.h"
#include "arc.h"            /* SOMA_460_COMPRESOR */
#include "bigfs_glue.h"
#include "media.h"
#include "gui.h"
#include "web_font.h"     /* SOMA_PARCHE_028_UI: texto suavizado */
#include "web_img.h"      /* SOMA_PARCHE_028_UI: miniaturas PNG/JPEG/GIF/BMP */
#include "fm_edit.h"      /* SOMA_273_ARCHIVOS: edicion de texto de los dialogos */
#include "fm_sel.h"       /* SOMA_763_SELECCION_MULTIPLE */
#include "fm_fecha.h"     /* SOMA_766_FECHAS */
#include "hora.h"         /* SOMA_766_FECHAS: hora_local, para "Hoy" y "Ayer" */
#include "gui_arrastre.h"  /* SOMA_764_ARRASTRAR */
int keyboard_last_mods(void);      /* SOMA_763: Ctrl 1, Mayus 2, tecla especial 4 (console.c) */
#include "papelera.h"     /* SOMA_603_PAPELERA */
#include "clipboard.h"    /* keyboard_shift_held */

uint64_t timer_get_uptime_ms(void);
void fm_refresh(void);
int  fm_clip_op(int op);

#define MAX_FM_FILES 2048                                              /* SOMA_740_ARCHIVOS_ROMS: antes 256 (una carpeta de ROM tiene cientos) */
#define FM_ROW_H     24
#define LIB_MAX      512
#define UNDO_MAX     128
#define FM_PATH      512          /* SOMA_766_FECHAS: antes 160 (las rutas largas se cortaban y apuntaban a otro sitio) */

/* ---- categorias ---- */
enum { FC_IMG = 0, FC_VID, FC_AUD, FC_DOC, FC_TXT, FC_PRG, FC_WEB, FC_ZIP, FC_OTR, FM_NCAT };

static const char *const cat_name[FM_NCAT] = {
    "Imagenes", "Video", "Audio", "Documentos", "Textos", "Programas", "Web", "Comprimidos", "Otros"
};
/* SOMA_952_TILDES: como se ven (cat_name es ademas el nombre de la carpeta al organizar: no se toca) */
static const char *const cat_ver[FM_NCAT] = {
    "Im\303\241genes", "V\303\255deo", "Audio", "Documentos", "Textos", "Programas", "Web", "Comprimidos", "Otros"
};
static const char *const cat_kind[FM_NCAT] = {
    "Imagen", "V\303\255deo", "Audio", "Documento", "Texto", "Programa", "Web", "Comprimido", "Archivo"
};
static const uint32_t cat_col[FM_NCAT] = {
    0x00F59E0B, 0x00EF4444, 0x00A78BFA, 0x0038BDF8, 0x00818CF8, 0x00EC4899, 0x0010B981, 0x0094A3B8, 0x0064748B
};

static const struct { const char *e; uint8_t c; } ext_tab[] = {
    {"bmp", FC_IMG}, {"png", FC_IMG}, {"jpg", FC_IMG}, {"jpeg", FC_IMG}, {"gif", FC_IMG}, {"ico", FC_IMG},
    {"webp", FC_IMG}, {"tga", FC_IMG}, {"svg", FC_IMG},
    {"avi", FC_VID}, {"mp4", FC_VID}, {"mkv", FC_VID}, {"mov", FC_VID}, {"webm", FC_VID}, {"mpg", FC_VID}, {"mpeg", FC_VID},
    {"spt", FC_AUD}, {"abc", FC_AUD}, {"mxl", FC_AUD},   /* SOMA_483_HZ_DATOS: partituras (las abre Partituras) */
    {"s3d", FC_DOC}, {"obj", FC_DOC}, {"stl", FC_DOC},   /* SOMA_813_MODELADO_3D: modelos 3D (los abre Modelado 3D) */
    {"wav", FC_AUD}, {"mp3", FC_AUD}, {"ogg", FC_AUD}, {"flac", FC_AUD}, {"mid", FC_AUD}, {"aac", FC_AUD}, {"m4a", FC_AUD},
    {"pdf", FC_DOC}, {"doc", FC_DOC}, {"docx", FC_DOC}, {"odt", FC_DOC}, {"rtf", FC_DOC}, {"xls", FC_DOC},
    {"xlsx", FC_DOC}, {"ods", FC_DOC}, {"ppt", FC_DOC}, {"pptx", FC_DOC}, {"csv", FC_DOC},
    {"txt", FC_TXT}, {"md", FC_TXT}, {"log", FC_TXT}, {"ini", FC_TXT}, {"cfg", FC_TXT}, {"conf", FC_TXT},
    {"json", FC_TXT}, {"xml", FC_TXT}, {"c", FC_TXT}, {"h", FC_TXT}, {"sh", FC_TXT}, {"py", FC_TXT},
    {"cmd", FC_TXT}, {"tex", FC_DOC}, {"latex", FC_DOC}, {"yaml", FC_TXT}, {"yml", FC_TXT}, {"asm", FC_TXT},
    {"soma", FC_PRG}, {"elf", FC_PRG}, {"exe", FC_PRG}, {"app", FC_PRG},
    {"html", FC_WEB}, {"htm", FC_WEB}, {"css", FC_WEB}, {"js", FC_WEB},
    {"zip", FC_ZIP}, {"tar", FC_ZIP}, {"gz", FC_ZIP}, {"tgz", FC_ZIP}, {"7z", FC_ZIP}, {"rar", FC_ZIP},
    {"xz", FC_ZIP}, {"bz2", FC_ZIP},
    {"zst", FC_ZIP}, {"lzma", FC_ZIP}, {"txz", FC_ZIP}, {"tbz", FC_ZIP}, {"tbz2", FC_ZIP}, {"tzst", FC_ZIP}, {"tlz", FC_ZIP}   /* SOMA_461_FORMATOS */
};

/* ---- tipos ---- */
enum fm_view_kind { FV_RAM = 0, FV_BIG = 1, FV_LIB = 2, FV_CAT = 3, FV_BUSCA = 4 };   /* SOMA_767_BUSCAR: resultados de buscar en subcarpetas */
enum { ST_RAM = 0, ST_BIG = 1, ST_VIRT = 2 };

enum fm_modal_mode {
    FM_MODAL_NONE = 0,
    FM_MODAL_NEW_FILE,
    FM_MODAL_ABRIR_CON,      /* SOMA_768_ARCHIVOS_AUDITORIA */
    FM_MODAL_LOTE,           /* SOMA_769_RENOMBRAR_LOTE */
    FM_MODAL_NEW_FOLDER,
    FM_MODAL_RENAME,
    FM_MODAL_DELETE_CONFIRM,
    FM_MODAL_ORGANIZE
};

enum fm_sort_mode {
    FM_SORT_NAME_ASC = 0, FM_SORT_NAME_DESC,
    FM_SORT_SIZE_ASC,     FM_SORT_SIZE_DESC,
    FM_SORT_TYPE_ASC,     FM_SORT_TYPE_DESC,
    FM_SORT_DATE_ASC,     FM_SORT_DATE_DESC        /* SOMA_766_FECHAS */
};

struct fm_item {
    char     name[256];  /* SOMA_766_FECHAS: antes 64 (los nombres largos se cortaban) */
    char     full_path[FM_PATH];
    uint64_t size;
    uint8_t  is_dir;
    uint8_t  store;      /* ST_RAM, ST_BIG o ST_VIRT (carpeta de categoria de la Biblioteca) */
    uint8_t  cat;
    uint8_t  marca;      /* SOMA_763_SELECCION_MULTIPLE: bit 0 = seleccionado; bit 1 = lo estaba al empezar el rectangulo */
    uint16_t sub_count;
    uint32_t fecha;      /* SOMA_766_FECHAS: ultima modificacion, formato DOS (fecha << 16 | hora); 0 = no se sabe */
};

struct lib_ent {
    char     path[144];
    uint64_t size;
    uint8_t  store, cat;
};

struct fm_undo { char from[FM_PATH]; char to[FM_PATH]; uint8_t store; };

/* SOMA_214_ARCHIVOS: varias ventanas del explorador. Carpeta, lista, seleccion, orden, vista, filtro, historial, menus y
 * dialogos viven en una instancia por ventana; la Biblioteca, el deshacer y la cache de miniaturas se comparten. */
struct fm_hist { uint8_t view, cat; char path[FM_PATH]; };
#include "fm_pestanas.h"     /* SOMA_770_PESTANAS */
struct fm_tab;
struct fm_crumb { int32_t x, w; uint8_t view, cat; const char *label; uint8_t llen; uint16_t plen; };
struct fm_inst {
    struct fm_item *file_list; int file_cap;                      /* SOMA_740: crece al listar (256, 512... hasta MAX_FM_FILES) */
    int file_count, selected_idx, scroll_offset;
    enum fm_sort_mode sort_mode;
    char current_folder[FM_PATH];
    int fm_view, fm_cat;
    char preview_text[256], preview_extra[64];
    uint64_t last_click_time;
    enum fm_modal_mode modal_mode;
    char modal_input[256]; uint32_t modal_input_len; char modal_target[FM_PATH];
    uint32_t modal_caret, modal_s0, modal_s1; char modal_err[72];     /* SOMA_273_ARCHIVOS */
    char fm_filter[24]; uint32_t fm_filter_len; int fm_search_active;
    char fm_msg[112]; uint64_t fm_msg_until; char st_info[160];
    int g_vis_rows;
    int fm_mode, fm_reveal, fm_hover, fm_hover_ui, fm_hover_side, fm_sb_drag, fm_sb_grab;
    int fm_ctx_open, fm_ctx_kind, fm_ctx_hover; int32_t fm_ctx_x, fm_ctx_y;
    int g_vis_cols;
    struct fm_hist fm_histv[16]; int fm_hn, fm_hpos;
    struct fm_crumb crumbs[24]; int ncr, cr_first;
    uint32_t visto_cambio;     /* SOMA_460_COMPRESOR: el ultimo aviso de cambio atendido */
    uint32_t visto_trabajo;    /* SOMA_762_MOTOR_ARCHIVOS: el ultimo pegado ya seleccionado en esta ventana */
    /* SOMA_763_SELECCION_MULTIPLE: el ancla de Mayus, el rectangulo de seleccion (en coordenadas del contenido: x desde main_x,
     * y desde el primer elemento), el clic que deja uno solo al soltar y lo tecleado para saltar */
    int ancla, banda, banda_ctrl, colapsa;
    int32_t bx0, by0, bx1, by1; uint64_t banda_t;
    char lote_otro[128]; uint8_t lote_modo, lote_campo; int lote_n;   /* SOMA_769_RENOMBRAR_LOTE: el campo que no se edita */
    char salta[24]; int salta_n; uint64_t salta_t;
    /* SOMA_764_ARRASTRAR: donde se pulso (para empezar a arrastrar al moverse) y, como destino, la carpeta resaltada */
    int pulsa; int32_t pulsa_x, pulsa_y;
    int arr_sobre, arr_lado, arr_aqui;
    /* SOMA_767_BUSCAR: la busqueda que se ve (su numero), cuantos resultados se han puesto ya, si ya se ordeno, de que vista venia */
    uint32_t busca_gen; int busca_visto, busca_orden, busca_vista, busca_mira;
    int fino, fino_de;         /* SOMA_1304_RUEDA: puntos que la primera fila asoma por encima, y con que scroll_offset: si algo lo cambia, ya no valen */
    int side_scroll;           /* SOMA_768: la barra lateral se desplaza con la rueda (favoritos y USB no siempre caben) */
    /* SOMA_770_PESTANAS: las pestanas (se piden al abrir la segunda), la que se ve, la del raton (x2, +1 en su x) y la de soltar */
    struct fm_tab *tabs; int ntabs, tab_act, tab_hover, arr_tab;
};
#define FM_INST_MAX 8
static void fm_inst_defaults(struct fm_inst *p)
{
    char *b = (char *)p; for (size_t i = 0; i < sizeof *p; ++i) b[i] = 0;
    p->selected_idx = -1; p->sort_mode = FM_SORT_NAME_ASC; p->ancla = -1; p->colapsa = -1; p->pulsa = -1; p->arr_sobre = -1; p->arr_lado = -1;
    p->tab_hover = -1; p->arr_tab = -1;                           /* SOMA_770_PESTANAS */
    const char *w = "/usuario"; int k = 0; while (w[k]) { p->current_folder[k] = w[k]; k++; } p->current_folder[k] = 0;
    p->fm_view = FV_RAM; p->modal_mode = FM_MODAL_NONE; p->g_vis_rows = 10;
    p->fm_hover = -1; p->fm_hover_ui = -1; p->fm_hover_side = -1; p->fm_ctx_hover = -1; p->g_vis_cols = 1; p->fm_hpos = -1;
}
static struct fm_inst fm_inst1;
static struct fm_inst *fm_insts[FM_INST_MAX + 1] = { 0, &fm_inst1 };
static int fm_iused[FM_INST_MAX + 1], fm_iready;
static struct fm_inst *FMI = &fm_inst1;
static void fm_iboot(void) { if (!fm_iready) { fm_iready = 1; fm_inst_defaults(&fm_inst1); } }
#define file_list (FMI->file_list)
/* SOMA_740_ARCHIVOS_ROMS: sitio para una entrada mas en la lista; crece al doble (una carpeta de ROM tiene cientos) */
static int fm_sitio(void)
{
    if (FMI->file_count < FMI->file_cap) return 1;
    if (FMI->file_cap >= MAX_FM_FILES) return 0;
    int c = FMI->file_cap ? FMI->file_cap * 2 : 256; if (c > MAX_FM_FILES) c = MAX_FM_FILES;
    struct fm_item *n = (struct fm_item *)kmalloc((size_t)c * sizeof *n);
    if (!n) return 0;
    for (int i = 0; i < FMI->file_count; ++i) n[i] = file_list[i];
    if (file_list) kfree(file_list);
    file_list = n; FMI->file_cap = c;
    return 1;
}
#define file_count (FMI->file_count)
#define selected_idx (FMI->selected_idx)
#define scroll_offset (FMI->scroll_offset)
#define sort_mode (FMI->sort_mode)
#define current_folder (FMI->current_folder)
#define fm_view (FMI->fm_view)
#define fm_cat (FMI->fm_cat)
#define preview_text (FMI->preview_text)
#define preview_extra (FMI->preview_extra)
#define last_click_time (FMI->last_click_time)
#define modal_mode (FMI->modal_mode)
#define modal_input (FMI->modal_input)
#define modal_input_len (FMI->modal_input_len)
#define modal_target (FMI->modal_target)
#define modal_caret (FMI->modal_caret)
#define modal_s0 (FMI->modal_s0)
#define modal_s1 (FMI->modal_s1)
#define modal_err (FMI->modal_err)
#define fm_filter (FMI->fm_filter)
#define fm_filter_len (FMI->fm_filter_len)
#define fm_search_active (FMI->fm_search_active)
#define fm_msg (FMI->fm_msg)
#define fm_msg_until (FMI->fm_msg_until)
#define st_info (FMI->st_info)
#define g_vis_rows (FMI->g_vis_rows)
#define fm_mode (FMI->fm_mode)
#define fm_reveal (FMI->fm_reveal)
#define fm_hover (FMI->fm_hover)
#define fm_hover_ui (FMI->fm_hover_ui)
#define fm_hover_side (FMI->fm_hover_side)
#define fm_sb_drag (FMI->fm_sb_drag)
#define fm_sb_grab (FMI->fm_sb_grab)
#define fm_ctx_open (FMI->fm_ctx_open)
#define fm_ctx_kind (FMI->fm_ctx_kind)
#define fm_ctx_hover (FMI->fm_ctx_hover)
#define fm_ctx_x (FMI->fm_ctx_x)
#define fm_ctx_y (FMI->fm_ctx_y)
#define g_vis_cols (FMI->g_vis_cols)
#define fm_histv (FMI->fm_histv)
#define fm_hn (FMI->fm_hn)
#define fm_hpos (FMI->fm_hpos)
#define crumbs (FMI->crumbs)
#define ncr (FMI->ncr)
#define cr_first (FMI->cr_first)
static int fm_big_state = 0;       /* 0 sin probar, 1 montado, 2 sin formatear, 3 error */
static int fm_big_err = 0;

static struct lib_ent lib[LIB_MAX];
static int lib_n = 0;
static int lib_cnt[FM_NCAT];
static uint64_t lib_bytes[FM_NCAT];
static int lib_dirty = 1;
/* SOMA_551_ARCHIVOS_QUIETOS: version de lo que se ve (copia de la ventana y latido del escritorio, SOMA_545). Sube con cada llamada
 * que puede cambiar el dibujo (abrir una carpeta y recargar, antes y despues: leer un disco puede ceder la CPU, SOMA_549). Ademas
 * fm_version() cambia en cada consulta mientras el ultimo dibujo haya decodificado una miniatura de la cuadricula (una por
 * fotograma), con cada aviso de cambio de otra aplicacion (fm_avisa_cambio, se atiende al dibujar) y cuando aparece o caduca el
 * aviso de cualquier ventana. */
static volatile uint32_t fm_ver = 1; static int fm_pend;
static int lib_built = 0;
static int lib_truncated = 0;

static struct fm_undo undo_log[UNDO_MAX];
static int undo_n = 0;

/* ---- utilidades de cadena (Ring 0, sin libc) ---- */
static void str_copy(char *dst, const char *src, uint32_t max) {
    uint32_t i = 0;
    while (src && src[i] && i + 1 < max) { dst[i] = src[i]; i++; }
    if (max > 0) dst[i] = '\0';
}
static int str_eq(const char *a, const char *b) {
    while (*a && *b) { if (*a != *b) return 0; a++; b++; }
    return (*a == *b);
}
static uint32_t str_len(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static int str_starts_with(const char *s, const char *prefix) {
    if (!s || !prefix) return 0;
    while (*prefix) { if (*s++ != *prefix++) return 0; }
    return 1;
}
static char fm_lower(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
static int str_cmp_ci(const char *a, const char *b) {
    while (*a && *b) {
        char ca = fm_lower(*a), cb = fm_lower(*b);
        if (ca != cb) return (int)(unsigned char)ca - (int)(unsigned char)cb;
        a++; b++;
    }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}
static int str_contains_ci(const char *hay, const char *needle) {
    if (!needle || !*needle) return 1;
    for (; *hay; ++hay) {
        const char *h = hay, *n = needle;
        while (*h && *n && fm_lower(*h) == fm_lower(*n)) { h++; n++; }
        if (!*n) return 1;
    }
    return 0;
}
static void ap(char *buf, uint32_t max, const char *s) {
    uint32_t l = str_len(buf);
    while (s && *s && l + 1 < max) buf[l++] = *s++;
    buf[l] = '\0';
}
static void ap_u(char *buf, uint32_t max, uint64_t v) {
    char t[24]; int n = 0;
    if (v == 0) t[n++] = '0';
    while (v) { t[n++] = (char)('0' + (int)(v % 10)); v /= 10; }
    char o[24]; int k = 0;
    while (n) o[k++] = t[--n];
    o[k] = '\0';
    ap(buf, max, o);
}
static void ap_size(char *buf, uint32_t max, uint64_t v) {
    const uint64_t KI = 1024ull, MI = 1024ull * 1024ull, GI = 1024ull * 1024ull * 1024ull;
    if (v >= GI)      { ap_u(buf, max, v / GI); ap(buf, max, "."); ap_u(buf, max, ((v % GI) * 10) / GI); ap(buf, max, " GiB"); }
    else if (v >= MI) { ap_u(buf, max, v / MI); ap(buf, max, "."); ap_u(buf, max, ((v % MI) * 10) / MI); ap(buf, max, " MiB"); }
    else if (v >= KI) { ap_u(buf, max, v / KI); ap(buf, max, "."); ap_u(buf, max, ((v % KI) * 10) / KI); ap(buf, max, " KiB"); }
    else              { ap_u(buf, max, v); ap(buf, max, " B"); }
}
static uint32_t rd16(const char *p) { return (uint32_t)(uint8_t)p[0] | ((uint32_t)(uint8_t)p[1] << 8); }
static uint32_t rd32(const char *p) { return rd16(p) | (rd16(p + 2) << 16); }

static void fm_build_path(const char *dir, const char *item, char *out, uint32_t max) {
    uint32_t p = 0;
    while (dir && dir[p] && p + 1 < max) { out[p] = dir[p]; p++; }
    if (p > 0 && out[p - 1] != '/' && p + 1 < max) out[p++] = '/';
    uint32_t ip = 0;
    while (item && item[ip] && p + 1 < max) out[p++] = item[ip++];
    out[p] = '\0';
}
static void fm_get_parent_folder(const char *dir, char *parent, uint32_t max) {
    if (!dir || str_eq(dir, "/") || dir[0] == '\0') { str_copy(parent, "/", max); return; }
    uint32_t len = str_len(dir);
    while (len > 1 && dir[len - 1] == '/') len--;
    int last_slash = -1;
    for (int i = (int)len - 1; i >= 0; --i) if (dir[i] == '/') { last_slash = i; break; }
    if (last_slash <= 0) str_copy(parent, "/", max);
    else {
        uint32_t cp = (uint32_t)last_slash < max - 1 ? (uint32_t)last_slash : max - 1;
        for (uint32_t i = 0; i < cp; ++i) parent[i] = dir[i];
        parent[cp] = '\0';
    }
}
static const char *fm_base(const char *p) { const char *b = p; for (; *p; p++) if (*p == '/') b = p + 1; return b; }

static int fm_cat_of(const char *name) {
    const char *dot = 0;
    for (const char *s = name; *s; ++s) if (*s == '.') dot = s;
    if (!dot || dot == name || !dot[1]) return FC_OTR;
    char ext[8]; uint32_t n = 0;
    for (const char *s = dot + 1; *s; ++s) { if (n >= 7) return FC_OTR; ext[n++] = fm_lower(*s); }
    ext[n] = '\0';
    for (uint32_t i = 0; i < sizeof(ext_tab) / sizeof(ext_tab[0]); ++i)
        if (str_eq(ext_tab[i].e, ext)) return ext_tab[i].c;
    return FC_OTR;
}
static int fm_has_ext(const char *name, const char *ext) {
    const char *dot = 0;
    for (const char *s = name; *s; ++s) if (*s == '.') dot = s;
    if (!dot) return 0;
    const char *e = dot + 1;
    while (*e && *ext && fm_lower(*e) == *ext) { e++; ext++; }
    return !*e && !*ext;
}

/* SOMA_483_HZ_DATOS: el tipo en palabras de la persona (una partitura no es un «Audio» ni un «Archivo») y donde vive de verdad */
static const char *fm_kind(const struct fm_item *it);
static const char *fm_almacen(const struct fm_item *it);
static void fm_say(const char *m) {
    str_copy(fm_msg, m, sizeof(fm_msg));
    fm_msg_until = timer_get_uptime_ms() + 5000;
}

static int fm_is_sysdir(const char *p) {
    static const char *const sys[] = { "/etc", "/proc", "/dev", "/sys", "/tmp", "/bin", 0 };
    for (int i = 0; sys[i]; ++i) {
        uint32_t l = str_len(sys[i]);
        if (str_starts_with(p, sys[i]) && (p[l] == '\0' || p[l] == '/')) return 1;
    }
    return 0;
}
static int fm_is_protected(const char *name) {
    static const char *const prot[] = { "logo_soma.bmp", "chip_soma.bmp", "notas.txt", "dibujo.bmp", "autoexec.cmd", 0 };
    for (int i = 0; prot[i]; ++i) if (str_eq(name, prot[i])) return 1;
    return name[0] == '.';
}

/* ====================================================================
 * ACCESO A ALMACENES (RamFS / BIGFS)
 * ==================================================================== */
static struct bigfs *fm_big(void) {
    int err = 0;
    struct bigfs *fs = bigfs_sys(&err);
    if (fs) { fm_big_state = 1; fm_big_err = 0; }
    else { fm_big_err = err; fm_big_state = (err == BIGFS_E_NOTFMT) ? 2 : 3; }
    return fs;
}

static char ram_buf[4096];

/* SOMA_268_ACCESO: "Mi unidad" (/usuario) es donde trabaja el gestor; el resto del sistema se puede ver pero no cambiar (solo /tmp, temporal) */
static int fm_es_unid(const char *p) { return p && ((str_starts_with(p, "/usuario") && (p[8] == '/' || p[8] == '\0')) || vfs_es_usb(p) || fm_ed_es_roms(p)); }   /* SOMA_363: y /usb */   /* SOMA_740_ARCHIVOS_ROMS: y /modelos/roms */
/* SOMA_761_ROMS_EDITABLES: donde se puede cambiar algo desde aqui: Mi unidad, /tmp, los USB exFAT y la carpeta de ROM de las Consolas
 * (/modelos/roms; la unidad MODELOS deja escribir ahi desde el 732). Antes mover, borrar y pegar solo miraban usuario_ruta_escribible
 * (protegida: no conoce /modelos/roms), asi que en la carpeta de ROM renombrar y borrar no hacian nada y pegar decia que no */
static int fm_escribible(const char *p) { return usuario_ruta_escribible(p) || (fm_ed_es_roms(p) && fm_ed_ruta_ok(p)); }   /* sin ".." */
static int fm_puede(const char *p) {
    if (vfs_es_usb(p) && unid_ruta(p, 0) < 0) { fm_say(medios_es_raiz(p) || str_eq(p, "/usb") ? "En /usb solo estan los medios: entra en uno" : "Este medio USB es de solo lectura (FAT)"); return 0; }   /* SOMA_363 */
    if (fm_escribible(p)) return 1;                       /* SOMA_740_ARCHIVOS_ROMS: tus ROM, tambien */
    fm_say("Solo puedes cambiar archivos en Mi unidad (/usuario), un USB o la carpeta de ROM");
    return 0;
}

static const char *fm_ram_list_begin(void) {
    int len = vfs_format_list_ext(1, 0, ram_buf, sizeof(ram_buf) - 1);
    if (len <= 0) return 0;
    ram_buf[len] = '\0';
    const char *p = ram_buf;
    if (p[0] == 'A' && p[1] == 'r') { while (*p && *p != ':') p++; if (*p == ':') p++; }
    return p;
}
static int fm_ram_next(const char **pp, char *out, uint32_t max) {
    const char *p = *pp;
    while (*p == ' ' || *p == ',') p++;
    if (!*p) { *pp = p; return 0; }
    uint32_t k = 0;
    while (*p && *p != ',') { if (k + 1 < max) out[k++] = *p; p++; }
    out[k] = '\0'; *pp = p;
    return 1;
}

static int fm_exists(int store, const char *path) {
    if (store == ST_BIG) {
        struct bigfs *fs = fm_big(); uint32_t ino;
        return fs && bigfs_lookup(fs, path, &ino) >= 0;
    }
    return vfs_size(path) >= 0;                          /* PARCHE 087 */
}

/* SOMA_763: sigue ahi (archivo o carpeta) */
static int fm_sigue(const struct fm_item *e) {
    if (e->store == ST_BIG) return fm_exists(ST_BIG, e->full_path);
    if (fm_es_unid(e->full_path)) { uint64_t t = 0; int d = 0; return unid_tam(e->full_path, &t, &d) == 0; }
    return e->is_dir ? 0 : vfs_size(e->full_path) >= 0;
}
static int64_t fm_read_head(int store, const char *path, char *buf, uint32_t n) {
    if (store == ST_BIG) {
        struct bigfs *fs = fm_big(); uint32_t ino;
        if (!fs || bigfs_lookup(fs, path, &ino) != (int)BIGFS_T_FILE) return -1;
        return bigfs_read(fs, ino, 0, buf, n);
    }
    uint32_t l = 0; char *a = vfs_read_alloc(path, &l);   /* PARCHE 087: vfs_read deja un byte para el '\0'; aqui se piden n exactos */
    if (!a) return -1;
    if (l > n) l = n;
    memcpy(buf, a, l); kfree(a);
    return (int64_t)l;
}

static int fm_move_ram(const char *from, const char *to) {
    if (!fm_escribible(from) || !fm_escribible(to)) return -5;      /* SOMA_268_ACCESO */
    if (fm_es_unid(to) && fm_es_unid(from) && llv_en_caja(to) == llv_en_caja(from)) return fm_exists(ST_RAM, to) ? -2 : vfs_unid_rename(from, to);   /* SOMA_585: a la caja o desde ella, copiando (se cifra o se descifra) */
    if (str_len(to) >= (fm_es_unid(to) ? FM_PATH : FS_NAME_MAX)) return -3;
    if (fm_exists(ST_RAM, to)) return -2;
    uint32_t r = 0; char *tmp = vfs_read_alloc(from, &r);   /* PARCHE 087: archivos de cualquier tamano */
    if (!tmp) return -4;
    int rc = -1;
    if (vfs_write(to, tmp, r) >= 0) { vfs_delete(from); rc = 0; }
    kfree(tmp);
    return rc;
}
static int fm_move(int store, const char *from, const char *to) {
    if (store == ST_BIG) {
        struct bigfs *fs = fm_big();
        if (!fs) return -1;
        return bigfs_rename(fs, from, to);
    }
    return fm_move_ram(from, to);
}

static void fm_delete_big_rec(struct bigfs *fs, const char *path, int depth) {
    uint32_t ino; int t = bigfs_lookup(fs, path, &ino);
    if (t < 0) return;
    if (t == (int)BIGFS_T_FILE) { bigfs_unlink(fs, path); return; }
    if (depth < 12) {
        uint32_t cur = 0; struct bigfs_stat st;
        while (bigfs_readdir(fs, ino, &cur, &st) == 1) {
            char child[FM_PATH];
            fm_build_path(path, st.name, child, sizeof(child));
            fm_delete_big_rec(fs, child, depth + 1);
        }
    }
    bigfs_rmdir(fs, path);
}
static void fm_delete_item(int store, const char *path, int is_dir) {
    if (store == ST_BIG) {
        struct bigfs *fs = fm_big();
        if (!fs) return;
        if (is_dir) fm_delete_big_rec(fs, path, 0); else bigfs_unlink(fs, path);
        return;
    }
    if (!fm_escribible(path)) return;                                       /* SOMA_268_ACCESO */
    if (fm_es_unid(path)) { vfs_unid_borrar_rec(path); return; }
    if (!is_dir) { vfs_delete(path); return; }
    uint32_t tl = str_len(path);
    const char *p = fm_ram_list_begin();
    char fn[80];
    while (p && fm_ram_next(&p, fn, sizeof(fn)))
        if (str_starts_with(fn, path) && (fn[tl] == '/' || fn[tl] == '\0')) vfs_delete(fn);
    char marker[96];
    fm_build_path(path, ".dir", marker, sizeof(marker));
    vfs_delete(marker);
}

/* renombrar una carpeta de RamFS = mover todo lo que cuelga de ella */
static int fm_rename_ram_dir(const char *from, const char *to) {
    uint32_t fl = str_len(from);
    const char *p = fm_ram_list_begin();
    char fn[80], nn[96]; int n = 0, bad = 0;
    static char names[4096];
    uint32_t np = 0;
    while (p && fm_ram_next(&p, fn, sizeof(fn)))
        if (str_starts_with(fn, from) && fn[fl] == '/') {
            uint32_t l = str_len(fn);
            if (np + l + 2 < sizeof(names)) { for (uint32_t i = 0; i <= l; ++i) names[np++] = fn[i]; }
        }
    for (uint32_t o = 0; o < np; ) {
        const char *src = names + o;
        o += str_len(src) + 1;
        str_copy(nn, to, sizeof(nn));
        ap(nn, sizeof(nn), src + fl);
        if (fm_move_ram(src, nn) == 0) n++; else bad++;
    }
    return bad ? -1 : (n >= 0 ? 0 : -1);
}

/* ====================================================================
 * BIBLIOTECA (indice virtual por categorias)
 * ==================================================================== */
static void lib_add(const char *path, uint64_t size, int store) {
    if (lib_n >= LIB_MAX) { lib_truncated = 1; return; }
    if (str_len(path) >= sizeof(lib[0].path)) return;
    str_copy(lib[lib_n].path, path, sizeof(lib[0].path));
    lib[lib_n].size = size;
    lib[lib_n].store = (uint8_t)store;
    lib[lib_n].cat = (uint8_t)fm_cat_of(fm_base(path));
    lib_cnt[lib[lib_n].cat]++;
    lib_bytes[lib[lib_n].cat] += size;
    lib_n++;
}

static void lib_walk_big(struct bigfs *fs, uint32_t dir, char *path, uint32_t plen, int depth) {
    uint32_t cur = 0; struct bigfs_stat st;
    while (lib_n < LIB_MAX && bigfs_readdir(fs, dir, &cur, &st) == 1) {
        if (st.name[0] == '.') continue;
        uint32_t nl = str_len(st.name);
        if (plen + 1 + nl >= 143) continue;
        path[plen] = '/';
        for (uint32_t i = 0; i < nl; ++i) path[plen + 1 + i] = st.name[i];
        path[plen + 1 + nl] = '\0';
        if (st.type == BIGFS_T_DIR) { if (depth < 8) lib_walk_big(fs, st.ino, path, plen + 1 + nl, depth + 1); }
        else lib_add(path, st.size, ST_BIG);
        path[plen] = '\0';
    }
}

static void lib_build(void) {
    lib_n = 0; lib_truncated = 0;
    for (int i = 0; i < FM_NCAT; ++i) { lib_cnt[i] = 0; lib_bytes[i] = 0; }
    const char *p = fm_ram_list_begin();
    char fn[80];
    while (p && lib_n < LIB_MAX && fm_ram_next(&p, fn, sizeof(fn))) {
        if (fn[0] != '/' || vfs_is_hidden(fn) || fm_is_sysdir(fn)) continue;
        int sz = vfs_size(fn);
        lib_add(fn, sz >= 0 ? (uint64_t)sz : 0, ST_RAM);
    }
    struct bigfs *fs = fm_big();
    if (fs) {
        uint32_t root;
        if (bigfs_lookup(fs, "/", &root) >= 0) {
            char path[144]; path[0] = '\0';
            lib_walk_big(fs, root, path, 0, 0);
        }
    }
    lib_dirty = 0; lib_built = 1;
}

/* ====================================================================
 * LISTADO / ORDENACION
 * ==================================================================== */
static int fm_cmp(const struct fm_item *a, const struct fm_item *b) {
    if (a->is_dir != b->is_dir) return a->is_dir ? -1 : 1;
    int r = 0;
    switch (sort_mode) {
    case FM_SORT_NAME_DESC: return str_cmp_ci(b->name, a->name);
    case FM_SORT_SIZE_ASC:  if (a->size != b->size) r = a->size > b->size ? 1 : -1; break;
    case FM_SORT_SIZE_DESC: if (a->size != b->size) r = a->size < b->size ? 1 : -1; break;
    case FM_SORT_TYPE_ASC:  if (a->cat != b->cat) r = (int)a->cat - (int)b->cat; break;
    case FM_SORT_TYPE_DESC: if (a->cat != b->cat) r = (int)b->cat - (int)a->cat; break;
    case FM_SORT_DATE_ASC:  if (a->fecha != b->fecha) r = a->fecha > b->fecha ? 1 : -1; break;   /* SOMA_766 */
    case FM_SORT_DATE_DESC: if (a->fecha != b->fecha) r = a->fecha < b->fecha ? 1 : -1; break;
    default: break;
    }
    return r ? r : str_cmp_ci(a->name, b->name);
}
/* SOMA_740_ARCHIVOS_ROMS: con miles de archivos (una carpeta de ROM) se ordena por mezcla; la insercion movia millones de filas */
static void fm_mezcla(struct fm_item *a, struct fm_item *t, int n)
{
    if (n < 2) return;
    int m = n / 2; fm_mezcla(a, t, m); fm_mezcla(a + m, t, n - m);
    if (fm_cmp(&a[m - 1], &a[m]) <= 0) return;                            /* ya en orden */
    int i = 0, j = m, k = 0;
    while (i < m && j < n) t[k++] = fm_cmp(&a[i], &a[j]) <= 0 ? a[i++] : a[j++];
    while (i < m) t[k++] = a[i++];
    while (j < n) t[k++] = a[j++];
    for (k = 0; k < n; k++) a[k] = t[k];
}
static void fm_sort_list(void) {
    if (file_count <= 1) return;
    if (fm_view == FV_LIB && !fm_filter_len) return;
    if (file_count > 64) {
        struct fm_item *t = (struct fm_item *)kmalloc((size_t)file_count * sizeof *t);
        if (t) { fm_mezcla(file_list, t, file_count); kfree(t); return; }
    }
    for (int i = 1; i < file_count; ++i) {
        struct fm_item tmp = file_list[i];
        int j = i - 1;
        while (j >= 0 && fm_cmp(&file_list[j], &tmp) > 0) { file_list[j + 1] = file_list[j]; j--; }
        file_list[j + 1] = tmp;
    }
}
static int fm_find_item_index(const char *name) {
    for (int i = 0; i < file_count; ++i) if (str_eq(file_list[i].name, name)) return i;
    return -1;
}
static struct fm_item *fm_sel_item(void) {
    return (selected_idx >= 0 && selected_idx < file_count) ? &file_list[selected_idx] : 0;
}

static void fm_item_clear(struct fm_item *it) {
    it->name[0] = '\0'; it->full_path[0] = '\0'; it->size = 0;
    it->is_dir = 0; it->store = ST_RAM; it->cat = FC_OTR; it->marca = 0; it->sub_count = 0; it->fecha = 0;
}

static void fm_update_status(void) {
    st_info[0] = '\0';
    uint32_t f = 0, b = 0, d = 0;
    vfs_get_stats(&f, &b, &d);
    (void)b; (void)d;
    ap(st_info, sizeof(st_info), "RamFS ");
    ap_u(st_info, sizeof(st_info), f); ap(st_info, sizeof(st_info), "/"); ap_u(st_info, sizeof(st_info), FS_MAX_FILES);
    ap(st_info, sizeof(st_info), "  |  BIGFS ");
    if (fm_big_state == 1) {
        struct bigfs *fs = fm_big();
        if (fs) {
            struct bigfs_info bi; bigfs_info(fs, &bi);
            uint64_t cb = bi.cluster_bytes ? bi.cluster_bytes : BIGFS_CLUSTER;
            ap_size(st_info, sizeof(st_info), bi.free_clusters * cb);
            ap(st_info, sizeof(st_info), " libres");
        } else ap(st_info, sizeof(st_info), "no disponible");
    } else if (fm_big_state == 2) ap(st_info, sizeof(st_info), "sin formatear");
    else if (fm_big_state == 3) ap(st_info, sizeof(st_info), "no disponible");
    else ap(st_info, sizeof(st_info), "(sin consultar)");
}

static int fm_match(const char *name) { return !fm_filter_len || str_contains_ci(name, fm_filter); }

/* SOMA_268_ACCESO: el contenido de una carpeta de /usuario (exFAT): se lee directamente de la unidad, con tamanos y carpetas reales */
/* SOMA_363_ACCESO: /usb (los medios) y los medios FAT (solo lectura) */
/* SOMA_768_ARCHIVOS_AUDITORIA (fm_extra.inc) */
static int  fm_es_oculto(const char *nombre, int attr_oculto);
static void fm_ocultos_cambia(void);
static int  fm_es_fav(const char *ruta);
static void fm_fav_cambia(const char *ruta);
static void fm_fav_carga(void);
static void fm_expulsa(const char *ruta);
static void fm_ask_abrir_con(void);
static void fm_abrir_con_hazlo(void);
static int  fm_ac_fila(uint32_t my0, int32_t my);
static void fm_ac_dibuja(uint32_t mx, uint32_t my, uint32_t mw);
static int fm_ac_n, fm_ac_sel, fm_ocultos;
static void fm_lote_dibuja(uint32_t mx, uint32_t my, uint32_t mw, uint64_t now);   /* SOMA_769_RENOMBRAR_LOTE (fm_lote.inc) */
#define FM_FAV_MAX 12
static char fm_fav[FM_FAV_MAX][FM_PATH];
static int fm_fav_n, fm_fav_cargado;
static uint32_t fm_fav_ver = 1;
/* SOMA_766_FECHAS: un nombre que no cabe (o cuya ruta no cabe) no se ensena: una ruta cortada apuntaria a otro archivo */
static int fm_largo(const char *nombre) { return str_len(nombre) >= 256 || str_len(current_folder) + 1 + str_len(nombre) >= FM_PATH; }
static void fm_di_largos(int n) {
    if (!n) return;
    char m[96]; m[0] = 0; ap_u(m, sizeof m, (uint64_t)n);
    ap(m, sizeof m, n == 1 ? " elemento con un nombre o una ruta demasiado larga no se muestra" : " elementos con nombres o rutas demasiado largas no se muestran");
    fm_say(m);
}
static void fm_reload_usb(void) {
    if (medios_es_raiz(current_folder) || str_eq(current_folder, "/usb")) {
        for (int i = 0; i < medios_n() && fm_sitio(); ++i) {
            struct medio_info mi; if (medios_info(i, &mi) || mi.tipo == MEDIO_OTRO || !fm_match(mi.etiqueta)) continue;
            struct fm_item *it = &file_list[file_count++];
            fm_item_clear(it);
            str_copy(it->name, mi.etiqueta, sizeof(it->name)); str_copy(it->full_path, mi.ruta, sizeof(it->full_path));
            it->is_dir = 1;
        }
        if (!file_count) fm_say("No hay pendrives ni discos USB externos (el del sistema no se muestra)");
        return;
    }
    int cap = 128, total = 0;
    if (medios_fat_listar(current_folder, 0, 0, &total) >= 0 && total > cap) cap = total + 8 < MAX_FM_FILES ? total + 8 : MAX_FM_FILES;   /* SOMA_740 */
    struct fat_dirent *d = (struct fat_dirent *)kmalloc((size_t)cap * sizeof *d);
    if (!d) { fm_say("Memoria insuficiente"); return; }
    int n = medios_fat_listar(current_folder, d, cap, &total);
    if (n < 0) { fm_say("Ese medio USB ya no esta"); kfree(d); return; }
    int largos = 0;
    for (int i = 0; i < n && fm_sitio(); ++i) {
        if (fm_es_oculto(d[i].name, (d[i].attr & 0x02) != 0) || !fm_match(d[i].name)) continue;   /* SOMA_768: ocultos */
        if (d[i].name[0] == '.' && (!d[i].name[1] || (d[i].name[1] == '.' && !d[i].name[2]))) continue;
        if (fm_largo(d[i].name)) { largos++; continue; }          /* SOMA_766_FECHAS: nunca una ruta cortada */
        struct fm_item *it = &file_list[file_count++];
        fm_item_clear(it);
        str_copy(it->name, d[i].name, sizeof(it->name));
        fm_build_path(current_folder, d[i].name, it->full_path, sizeof(it->full_path));
        it->is_dir = d[i].is_dir ? 1 : 0;
        it->fecha = ((uint32_t)d[i].date << 16) | d[i].time;      /* SOMA_766_FECHAS */
        if (!it->is_dir) { it->size = d[i].size; it->cat = (uint8_t)fm_cat_of(d[i].name); }
    }
    fm_di_largos(largos);
    if (total > n) fm_say("Hay m\303\241s elementos de los que caben en la vista");
    kfree(d);
}
/* SOMA_951_USO_DIARIO: la carpeta no se pudo leer (el pendrive no esta): no es lo mismo que una carpeta vacia */
static int fm_sin_medio;
static void fm_reload_unid(void) {
    fm_sin_medio = 0;
    if (vfs_es_usb(current_folder) && unid_ruta(current_folder, 0) < 0) { fm_reload_usb(); return; }   /* SOMA_363_ACCESO */
    int cap = MAX_FM_FILES, total = 0, n;                       /* un nombre exFAT ocupa hasta 768 bytes */
    if (unid_listar(current_folder, 0, 0, &total) >= 0 && total + 8 < cap) cap = total + 8;   /* SOMA_740: solo lo que hay */
    struct exfat_dirent *d = (struct exfat_dirent *)kmalloc((size_t)cap * sizeof *d);
    if (!d) { cap = 64; d = (struct exfat_dirent *)kmalloc((size_t)cap * sizeof *d); }
    if (!d) { fm_say("Memoria insuficiente"); return; }
    n = unid_listar(current_folder, d, cap, &total);
    if (n < 0) { fm_say(vfs_es_usb(current_folder) ? "Ese medio USB ya no est\303\241" : "Mi unidad no est\303\241 disponible en este pendrive"); fm_sin_medio = 1; kfree(d); return; }   /* SOMA_951_USO_DIARIO */
    int largos = 0;
    for (int i = 0; i < n && fm_sitio(); ++i) {
        if (!fm_match(d[i].name) || fm_es_oculto(d[i].name, (d[i].attr & 0x02) != 0)) continue;   /* SOMA_768: ocultos */
        if (fm_largo(d[i].name)) { largos++; continue; }          /* SOMA_766_FECHAS: nunca una ruta cortada */
        struct fm_item *it = &file_list[file_count++];
        fm_item_clear(it);
        str_copy(it->name, d[i].name, sizeof(it->name));
        fm_build_path(current_folder, d[i].name, it->full_path, sizeof(it->full_path));
        it->is_dir = d[i].is_dir ? 1 : 0;
        it->fecha = d[i].mtime;                                   /* SOMA_766_FECHAS */
        if (!it->is_dir) { it->size = d[i].size; it->cat = (uint8_t)fm_cat_of(d[i].name); }
        else {                                                    /* SOMA_483_HZ_DATOS: cuantos hay dentro (antes salia siempre 0) */
            static struct exfat_dirent uno; int tot = 0;
            if (unid_listar(it->full_path, &uno, 1, &tot) >= 0) it->sub_count = (uint16_t)(tot > 65535 ? 65535 : tot);
        }
    }
    if (total > n) fm_say("Hay m\303\241s elementos de los que caben en la vista");
    fm_di_largos(largos);
    kfree(d);
}

static void fm_reload_ram(void) {
    if (fm_es_unid(current_folder)) { fm_reload_unid(); return; }                       /* SOMA_268_ACCESO */
    uint32_t cur_len = str_len(current_folder);
    int is_root = str_eq(current_folder, "/");
    const char *p = fm_ram_list_begin();
    char fname[80];
    while (p && fm_sitio() && fm_ram_next(&p, fname, sizeof(fname))) {
        const char *rel = 0;
        if (is_root) { if (fname[0] == '/') rel = fname + 1; }
        else if (str_starts_with(fname, current_folder) && fname[cur_len] == '/') rel = fname + cur_len + 1;
        if (!rel || !*rel) continue;
        const char *slash = 0;
        for (const char *s = rel; *s; ++s) if (*s == '/') { slash = s; break; }
        if (slash) {
            char dirname[64];
            uint32_t dlen = (uint32_t)(slash - rel);
            if (dlen >= sizeof(dirname)) dlen = sizeof(dirname) - 1;
            for (uint32_t k = 0; k < dlen; ++k) dirname[k] = rel[k];
            dirname[dlen] = '\0';
            int ex = fm_find_item_index(dirname);
            if (ex >= 0) {
                if (!str_eq(slash + 1, ".dir")) file_list[ex].sub_count++;
            } else if (fm_match(dirname) && !fm_es_oculto(dirname, 0)) {   /* SOMA_768: ocultos */
                struct fm_item *it = &file_list[file_count++];
                fm_item_clear(it);
                str_copy(it->name, dirname, sizeof(it->name));
                fm_build_path(current_folder, dirname, it->full_path, sizeof(it->full_path));
                it->is_dir = 1; it->sub_count = str_eq(slash + 1, ".dir") ? 0 : 1;
            }
        } else if (!str_eq(rel, ".dir") && fm_match(rel) && !fm_es_oculto(rel, 0)) {
            struct fm_item *it = &file_list[file_count++];
            fm_item_clear(it);
            str_copy(it->name, rel, sizeof(it->name));
            str_copy(it->full_path, fname, sizeof(it->full_path));
            int sz = vfs_size(fname);
            it->size = sz >= 0 ? (uint64_t)sz : 0;
            it->cat = (uint8_t)fm_cat_of(rel);
        }
    }
}

static void fm_reload_big(void) {
    struct bigfs *fs = fm_big();
    if (!fs) return;
    uint32_t dir;
    int t = bigfs_lookup(fs, current_folder, &dir);
    if (t != (int)BIGFS_T_DIR) { fm_say("Carpeta no encontrada en BIGFS"); return; }
    uint32_t cur = 0; struct bigfs_stat st;
    while (fm_sitio() && bigfs_readdir(fs, dir, &cur, &st) == 1) {
        if (st.name[0] == '.' && st.name[1] == '\0') continue;
        if (fm_es_oculto(st.name, 0)) continue;                    /* SOMA_768_ARCHIVOS_AUDITORIA */
        if (!fm_match(st.name)) continue;
        struct fm_item *it = &file_list[file_count++];
        fm_item_clear(it);
        str_copy(it->name, st.name, sizeof(it->name));
        fm_build_path(current_folder, st.name, it->full_path, sizeof(it->full_path));
        it->store = ST_BIG;
        it->is_dir = (st.type == BIGFS_T_DIR);
        it->size = it->is_dir ? 0 : st.size;
        it->cat = it->is_dir ? FC_OTR : (uint8_t)fm_cat_of(st.name);
    }
}

static void fm_reload_lib(void) {
    if (lib_dirty || !lib_built) lib_build();
    if (fm_view == FV_LIB && !fm_filter_len) {
        for (int c = 0; c < FM_NCAT; ++c) {
            struct fm_item *it = &file_list[file_count++];
            fm_item_clear(it);
            str_copy(it->name, cat_name[c], sizeof(it->name));
            str_copy(it->full_path, "@Biblioteca/", sizeof(it->full_path));
            ap(it->full_path, sizeof(it->full_path), cat_name[c]);
            it->is_dir = 1; it->store = ST_VIRT; it->cat = (uint8_t)c;
            it->size = lib_bytes[c];
            it->sub_count = (uint16_t)(lib_cnt[c] > 65535 ? 65535 : lib_cnt[c]);
        }
        return;
    }
    for (int i = 0; i < lib_n && fm_sitio(); ++i) {
        if (fm_view == FV_CAT && lib[i].cat != fm_cat) continue;
        const char *nm = fm_base(lib[i].path);
        if (!fm_match(nm)) continue;
        struct fm_item *it = &file_list[file_count++];
        fm_item_clear(it);
        str_copy(it->name, nm, sizeof(it->name));
        str_copy(it->full_path, lib[i].path, sizeof(it->full_path));
        it->store = lib[i].store; it->cat = lib[i].cat; it->size = lib[i].size;
    }
}

static void fm_update_preview(int idx);
static void fm_side_rebuild(void);
static void fm_side_medios(void);

static void fm_reload_busca(void);                                /* SOMA_767_BUSCAR (fm_trabajo.inc) */
/* SOMA_767_BUSCAR: buscar en subcarpetas (fm_trabajo.inc) */
static void fm_busca_lanza(void);
static void fm_busca_sal(void);
static void fm_busca_actualiza(void);
static int  fm_busca_ocupada(void);
static void fm_busca_estado(char *out, uint32_t max);
static void fm_reload(void) {
    file_count = 0; selected_idx = -1;
    preview_text[0] = '\0'; preview_extra[0] = '\0';
    if (fm_view == FV_BUSCA) { fm_reload_busca(); fm_update_status(); return; }
    if (fm_view == FV_RAM) fm_reload_ram();
    else if (fm_view == FV_BIG) fm_reload_big();
    else fm_reload_lib();
    fm_sort_list();
    if (fm_view == FV_RAM && str_eq(current_folder, "/usuario")) fm_side_rebuild();      /* SOMA_273_ARCHIVOS */
    fm_side_medios();                                                                   /* SOMA_363_ACCESO */
    if (scroll_offset > file_count - 1) scroll_offset = 0;
    if (scroll_offset < 0) scroll_offset = 0;
    fm_update_status();
}

void fm_refresh(void) { ++fm_ver; lib_dirty = 1; fm_reload(); ++fm_ver; }   /* SOMA_551_ARCHIVOS_QUIETOS: ++fm_ver antes y despues */

/* SOMA_273_ARCHIVOS: el explorador solo trabaja dentro de Mi unidad (/usuario). Cualquier otro destino (Biblioteca, BIGFS, "/", "..") vuelve a la raiz de la unidad. */
static int fm_ruta_ok(const char *p) { return fm_ed_ruta_ok(p); }
static void fm_goto(int view, const char *path, int cat) {
    if (view != FV_RAM || !fm_ruta_ok(path)) { view = FV_RAM; path = "/usuario"; cat = 0; }
    fm_view = view; fm_cat = cat;
    if (view == FV_LIB) str_copy(current_folder, "@Biblioteca", sizeof(current_folder));
    else if (view == FV_CAT) { str_copy(current_folder, "@Biblioteca/", sizeof(current_folder)); ap(current_folder, sizeof(current_folder), cat_name[cat]); }
    else {
        str_copy(current_folder, (path && *path) ? path : "/", sizeof(current_folder));
        uint32_t l = str_len(current_folder);
        while (l > 1 && current_folder[l - 1] == '/') current_folder[--l] = '\0';
        if (current_folder[0] != '/') { char t[FM_PATH]; str_copy(t, current_folder, sizeof(t)); current_folder[0] = '/'; str_copy(current_folder + 1, t, sizeof(current_folder) - 1); }
    }
    scroll_offset = 0; selected_idx = -1;
    fm_filter[0] = '\0'; fm_filter_len = 0; fm_search_active = 0;
    fm_reload();
}

void fm_init(void) {
    ++fm_ver;                                                     /* SOMA_551_ARCHIVOS_QUIETOS */

    fm_iboot();
    modal_mode = FM_MODAL_NONE;
    fm_msg[0] = '\0';
    fm_goto(FV_RAM, "/usuario", 0);
}

static void fm_abre_carpeta(const char *folder) {          /* SOMA_551_ARCHIVOS_QUIETOS: antes fm_open_folder (abajo, con la version) */
    fm_iboot();
    modal_mode = FM_MODAL_NONE;
    if (!folder || !*folder) { fm_goto(FV_RAM, current_folder, 0); return; }
    if (folder[0] == '@') {
        for (int c = 0; c < FM_NCAT; ++c) {
            char t[FM_PATH]; str_copy(t, "@Biblioteca/", sizeof(t)); ap(t, sizeof(t), cat_name[c]);
            if (str_eq(folder, t)) { fm_goto(FV_CAT, 0, c); return; }
        }
        fm_goto(FV_LIB, 0, 0);
        return;
    }
    if (str_eq(folder, "/big") || str_starts_with(folder, "/big/")) {
        fm_goto(FV_BIG, folder[4] ? folder + 4 : "/", 0);
        return;
    }
    fm_goto(FV_RAM, folder, 0);
}
void fm_open_folder(const char *folder) { ++fm_ver; fm_abre_carpeta(folder); ++fm_ver; }   /* SOMA_551_ARCHIVOS_QUIETOS */

static void fm_go_up(void) {
    if (fm_view == FV_BUSCA) { fm_busca_sal(); return; }          /* SOMA_767_BUSCAR */
    if (fm_view == FV_CAT) { fm_goto(FV_LIB, 0, 0); return; }
    if (fm_view == FV_LIB) return;
    if (str_eq(current_folder, "/") || str_eq(current_folder, "/usuario") || str_eq(current_folder, "/usb") || str_eq(current_folder, "/modelos/roms")) return;   /* SOMA_740 */      /* SOMA_273_ARCHIVOS: no se sube de Mi unidad (SOMA_363: ni de /usb) */
    char parent[FM_PATH];
    fm_get_parent_folder(current_folder, parent, sizeof(parent));
    fm_goto(fm_view, parent, 0);
}

/* ====================================================================
 * VISTA PREVIA
 * ==================================================================== */
static void fm_update_preview(int idx) {
    preview_text[0] = '\0'; preview_extra[0] = '\0';
    if (idx < 0 || idx >= file_count) return;
    struct fm_item *it = &file_list[idx];
    if (it->is_dir) {
        if (it->store == ST_VIRT) {
            ap_u(preview_text, sizeof(preview_text), it->sub_count);
            ap(preview_text, sizeof(preview_text), " archivos en esta categor\303\255a (");
            ap_size(preview_text, sizeof(preview_text), it->size); ap(preview_text, sizeof(preview_text), ")");
            str_copy(preview_extra, "Categor\303\255a", sizeof(preview_extra));
        } else {
            if (fm_es_unid(it->full_path)) {                          /* SOMA_483_HZ_DATOS: una carpeta tuya, no «del sistema» */
                ap_u(preview_text, sizeof(preview_text), it->sub_count);
                ap(preview_text, sizeof(preview_text), it->sub_count == 1 ? " elemento dentro" : " elementos dentro");
            } else
            str_copy(preview_text, it->store == ST_BIG ? "Carpeta del almac\303\251n BIGFS" : "Carpeta de archivos del sistema", sizeof(preview_text));
            str_copy(preview_extra, "Carpeta", sizeof(preview_extra));
        }
        return;
    }
    static char raw[260];
    int64_t r = fm_read_head(it->store, it->full_path, raw, 256);
    if (r < 0) r = 0;
    raw[r] = '\0';
    str_copy(preview_extra, fm_kind(it), sizeof(preview_extra));
    if (r == 0) { str_copy(preview_text, "(Archivo vac\303\255o)", sizeof(preview_text)); return; }
    if (str_starts_with(raw, "SOMA-PARTITURA")) {                      /* SOMA_483_HZ_DATOS: el titulo y el autor, no el formato interno */
        const char *t = 0, *a = 0;
        for (int64_t k = 0; k + 7 < r; ++k) if (raw[k] == '\n') { if (!t && str_starts_with(raw + k + 1, "t\303\255tulo ")) t = raw + k + 8; if (!a && str_starts_with(raw + k + 1, "autor ")) a = raw + k + 7; }
        ap(preview_text, sizeof(preview_text), "Partitura");
        if (t) { ap(preview_text, sizeof(preview_text), " \xC2\xAB"); uint32_t q = str_len(preview_text); for (const char *z = t; *z && *z != '\n' && q + 4 < sizeof(preview_text); ++z) preview_text[q++] = *z; preview_text[q] = 0; ap(preview_text, sizeof(preview_text), "\xC2\xBB"); }
        if (a) { ap(preview_text, sizeof(preview_text), " de "); uint32_t q = str_len(preview_text); for (const char *z = a; *z && *z != '\n' && q + 2 < sizeof(preview_text); ++z) preview_text[q++] = *z; preview_text[q] = 0; }
        ap(preview_text, sizeof(preview_text), ". Doble clic: abrirla en Partituras.");
        return;
    }

    if (it->cat == FC_IMG && r >= 30 && raw[0] == 'B' && raw[1] == 'M') {
        ap(preview_text, sizeof(preview_text), "Imagen BMP ");
        ap_u(preview_text, sizeof(preview_text), rd32(raw + 18)); ap(preview_text, sizeof(preview_text), "x");
        ap_u(preview_text, sizeof(preview_text), rd32(raw + 22)); ap(preview_text, sizeof(preview_text), " (");
        ap_u(preview_text, sizeof(preview_text), rd16(raw + 28)); ap(preview_text, sizeof(preview_text), " bit)");
        return;
    }
    if (it->cat == FC_AUD && r >= 36 && str_starts_with(raw, "RIFF") && raw[8] == 'W' && raw[9] == 'A') {
        uint32_t rate = rd32(raw + 24), ch = rd16(raw + 22), bits = rd16(raw + 34), brate = rd32(raw + 28);
        ap(preview_text, sizeof(preview_text), "Audio WAV ");
        ap_u(preview_text, sizeof(preview_text), rate); ap(preview_text, sizeof(preview_text), " Hz, ");
        ap_u(preview_text, sizeof(preview_text), ch); ap(preview_text, sizeof(preview_text), ch == 1 ? " canal, " : " canales, ");
        ap_u(preview_text, sizeof(preview_text), bits); ap(preview_text, sizeof(preview_text), " bit");
        if (brate) { uint64_t s = it->size / brate; ap(preview_text, sizeof(preview_text), ", "); ap_u(preview_text, sizeof(preview_text), s / 60); ap(preview_text, sizeof(preview_text), ":"); if (s % 60 < 10) ap(preview_text, sizeof(preview_text), "0"); ap_u(preview_text, sizeof(preview_text), s % 60); ap(preview_text, sizeof(preview_text), " min"); }
        return;
    }
    if (it->cat == FC_VID && r >= 72 && str_starts_with(raw, "RIFF") && raw[8] == 'A' && raw[9] == 'V' && raw[24] == 'a') {
        uint32_t us = rd32(raw + 32), fr = rd32(raw + 48), w = rd32(raw + 64), h = rd32(raw + 68);
        ap(preview_text, sizeof(preview_text), "V\303\255deo AVI ");
        ap_u(preview_text, sizeof(preview_text), w); ap(preview_text, sizeof(preview_text), "x"); ap_u(preview_text, sizeof(preview_text), h);
        uint64_t s = ((uint64_t)fr * us) / 1000000ull;
        ap(preview_text, sizeof(preview_text), ", "); ap_u(preview_text, sizeof(preview_text), s / 60); ap(preview_text, sizeof(preview_text), ":");
        if (s % 60 < 10) ap(preview_text, sizeof(preview_text), "0");
        ap_u(preview_text, sizeof(preview_text), s % 60); ap(preview_text, sizeof(preview_text), " min");
        return;
    }
    int binary = 0;
    for (int64_t k = 0; k < r; ++k) if ((uint8_t)raw[k] < 9) { binary = 1; break; }
    if (binary) {                                                     /* SOMA_483_HZ_DATOS: que es y con que se abre, no «contenido binario» */
        const char *q = 0;
        if (fm_has_ext(it->name, "docx") || fm_has_ext(it->name, "odt") || fm_has_ext(it->name, "doc") || fm_has_ext(it->name, "rtf"))
            q = "Documento de texto. Doble clic: abrirlo en el Procesador de textos.";
        else if (fm_has_ext(it->name, "pdf")) q = "Documento PDF. Doble clic: abrirlo.";
        else if (fm_has_ext(it->name, "xlsx") || fm_has_ext(it->name, "ods") || fm_has_ext(it->name, "csv")) q = "Hoja de c\303\241lculo. Doble clic: abrirla.";
        else if (fm_has_ext(it->name, "zip")) q = "Archivo comprimido.";
        if (q) { str_copy(preview_text, q, sizeof(preview_text)); return; }
        str_copy(preview_text, "Archivo de ", sizeof(preview_text));
        ap_size(preview_text, sizeof(preview_text), it->size); ap(preview_text, sizeof(preview_text), ". Doble clic: abrirlo con su aplicaci\303\263n.");
        return;
    }
    for (int64_t k = 0; k < r; ++k) if (raw[k] == '\r' || raw[k] == '\n' || raw[k] == '\t') raw[k] = ' ';
    str_copy(preview_text, raw, sizeof(preview_text));
}

static const char *fm_kind(const struct fm_item *it)
{
    if (!it->is_dir && (fm_has_ext(it->name, "spt") || fm_has_ext(it->name, "abc") || fm_has_ext(it->name, "mxl"))) return "Partitura";
    if (!it->is_dir && (fm_has_ext(it->name, "s3d") || fm_has_ext(it->name, "obj") || fm_has_ext(it->name, "stl"))) return "Modelo 3D";   /* SOMA_813_MODELADO_3D */
    return cat_kind[it->cat];
}
static const char *fm_almacen(const struct fm_item *it)
{
    if (it->store == ST_BIG) return "Disco de SOMA (DATOS)";
    if (it->store == ST_VIRT) return "\303\215ndice";
    if (str_starts_with(it->full_path, "/usuario")) return "Tu unidad USUARIO";
    if (str_starts_with(it->full_path, "/usb")) return "Memoria USB";
    if (str_starts_with(it->full_path, "/modelos")) return "Unidad MODELOS";
    if (str_starts_with(it->full_path, "/tmp/") || str_starts_with(it->full_path, "/sys/") || str_eq(it->full_path, "/tmp")) return "Temporal (se borra al apagar)";
    return "Disco de SOMA (DATOS)";
}

/* ====================================================================
 * SOMA_PARCHE_028_UI: INTERFAZ RENOVADA DEL EXPLORADOR
 *  - barra de herramientas con historial (atras/adelante/subir), ruta navegable, busqueda y vista lista/iconos
 *  - barra lateral con lugares, biblioteca y uso del almacenamiento
 *  - panel de detalles con miniatura de las imagenes y vista previa del texto
 *  - menu contextual bajo el puntero, resalte al pasar el raton, rueda y barra de desplazamiento arrastrable
 * Toda la logica de archivos (RamFS, BIGFS, Biblioteca, organizar, deshacer, portapapeles) es la de antes.
 * ==================================================================== */
static int32_t fm_mx = -1, fm_my = -1;
static int  fm_prev_left = 0, fm_swallow = 0;

/* SOMA_763_SELECCION_MULTIPLE: la seleccion son las marcas de los elementos (fm_sel.h); selected_idx es el foco */
static struct fms fm_fms(void) { struct fms s = { file_list ? &file_list[0].marca : 0, sizeof(struct fm_item), file_list ? file_count : 0 }; return s; }
static int fm_n_sel(void) { struct fms s = fm_fms(); return s.m ? fms_cuenta(&s) : 0; }
static void fm_foco(int idx) {
    selected_idx = idx;
    if (idx >= 0) fm_reveal = 1;
    fm_update_preview(idx);
}
static void fm_set_sel(int idx) {                                 /* uno solo (o ninguno con -1) */
    struct fms s = fm_fms();
    if (s.m) { fms_nada(&s); fms_pon(&s, idx, 1); }
    FMI->ancla = idx;
    fm_foco(idx);
}

/* ---- historial de navegacion ---- */
static int fm_hist_same(const struct fm_hist *h) {
    if (h->view != fm_view) return 0;
    if (fm_view == FV_CAT) return h->cat == fm_cat;
    if (fm_view == FV_LIB) return 1;
    return str_eq(h->path, current_folder);
}
static void fm_hist_sync(void) {
    if (fm_view == FV_BUSCA) return;                              /* SOMA_767: los resultados no van al historial */
    if (fm_hpos >= 0 && fm_hist_same(&fm_histv[fm_hpos])) return;
    if (fm_hpos + 1 >= 16) { for (int i = 1; i < 16; ++i) fm_histv[i - 1] = fm_histv[i]; fm_hpos--; }
    fm_hpos++; fm_hn = fm_hpos + 1;
    struct fm_hist *h = &fm_histv[fm_hpos];
    h->view = (uint8_t)fm_view; h->cat = (uint8_t)fm_cat; str_copy(h->path, current_folder, sizeof(h->path));
}
static void fm_hist_go(int d) {
    int np = fm_hpos + d;
    if (np < 0 || np >= fm_hn) return;
    fm_hpos = np;
    struct fm_hist *h = &fm_histv[np];
    if (h->view == FV_RAM || h->view == FV_BIG) fm_goto(h->view, h->path, 0); else fm_goto(h->view, 0, h->cat);
}

/* ---- texto de la interfaz (proporcional y suavizado) ---- */
static int fm_wf = -1;
static int fm_has_wf(void) { if (fm_wf < 0) fm_wf = wf_init() ? 1 : 0; return fm_wf; }
static int ftw(const char *s, int px) {
    uint32_t n = str_len(s);
    if (fm_has_wf()) return wf_width(s, n, px, 0);
    int c = 0; for (uint32_t i = 0; i < n; ++i) if (((uint8_t)s[i] & 0xC0) != 0x80) c++;
    return c * 8;
}
static void ftxn(int32_t x, int32_t top, int32_t h, const char *s, uint32_t n, int px, uint32_t col, int bold) {
    if (!n) return;
    if (fm_has_wf()) { wf_draw(x, top + (h + (px * 72) / 100) / 2, s, n, px, col, bold ? WF_BOLD : 0, 255); return; }
    char b[160]; uint32_t k = n < 159 ? n : 159; for (uint32_t i = 0; i < k; ++i) b[i] = s[i]; b[k] = '\0';
    font_draw_string((uint32_t)x, (uint32_t)(top + (h - 10) / 2), b, col, 1);
}
static void ftx(int32_t x, int32_t top, int32_t h, const char *s, int px, uint32_t col, int bold) { ftxn(x, top, h, s, str_len(s), px, col, bold); }
/* texto recortado con "..." si no cabe en maxw; devuelve el ancho dibujado */
static int ftx_fit(int32_t x, int32_t top, int32_t h, const char *s, int px, uint32_t col, int bold, int maxw) {
    uint32_t n = str_len(s);
    int w = fm_has_wf() ? wf_width(s, n, px, bold ? WF_BOLD : 0) : ftw(s, px);
    if (w <= maxw) { ftxn(x, top, h, s, n, px, col, bold); return w; }
    int dots = ftw("...", px);
    while (n > 0) {
        n--; while (n > 0 && ((uint8_t)s[n] & 0xC0) == 0x80) n--;
        int ww = fm_has_wf() ? wf_width(s, n, px, bold ? WF_BOLD : 0) : (int)n * 8;
        if (ww + dots <= maxw) {
            char b[200]; if (n > 190) n = 190; for (uint32_t i = 0; i < n; ++i) b[i] = s[i];
            b[n] = '.'; b[n + 1] = '.'; b[n + 2] = '.'; b[n + 3] = '\0';
            ftxn(x, top, h, b, n + 3, px, col, bold); return ww + dots;
        }
    }
    return 0;
}

/* ---- paleta ---- */
#define KC_WIN     0x000C111B
#define KC_BAR     0x00131A27
#define KC_SIDE    0x000F1520
#define KC_LINE    0x00212B3B
#define KC_FIELD   0x00090D15
#define KC_TXT     0x00E5EAF2
#define KC_DIM     0x008592A8
#define KC_FAINT   0x00566379
#define KC_ACC     0x0038BDF8
#define KC_HOVER   0x00182133
#define KC_SELBG   0x001A3558
#define KC_PRIMARY 0x000B6BCB

/* ---- iconos vectoriales de archivo y carpeta (tamano s px) ---- */
static void fm_ext_upper(const char *name, char *out, uint32_t max) {
    const char *dot = 0; for (const char *p = name; *p; ++p) if (*p == '.') dot = p;
    out[0] = '\0'; if (!dot || dot == name || !dot[1]) return;
    uint32_t k = 0; for (const char *p = dot + 1; *p && k + 1 < max && k < 4; ++p) out[k++] = (*p >= 'a' && *p <= 'z') ? (char)(*p - 32) : *p;
    out[k] = '\0';
}
static uint32_t fm_mix(uint32_t a, uint32_t b, uint32_t t) {   /* t 0..256 hacia b */
    uint32_t rb = ((((a & 0xFF00FFu) * (256 - t)) + ((b & 0xFF00FFu) * t)) >> 8) & 0xFF00FFu;
    uint32_t g = ((((a & 0x00FF00u) * (256 - t)) + ((b & 0x00FF00u) * t)) >> 8) & 0x00FF00u;
    return rb | g;
}
static void fm_glyph(int cat, int32_t cx, int32_t cy, int32_t s, uint32_t col) {
    uint32_t c = 0xFF000000u | col; int32_t X = cx * 16, Y = cy * 16, u = s * 16 / 10, w = s >= 30 ? 28 : 20;
    switch (cat) {
    case FC_IMG:
        fb_line_aa(X - 2 * u, Y + u, X - u / 2, Y - u / 2, w, c); fb_line_aa(X - u / 2, Y - u / 2, X + u / 2, Y + u / 2, w, c);
        fb_line_aa(X + u / 2, Y + u / 2, X + u, Y, w, c); fb_line_aa(X + u, Y, X + 2 * u, Y + u, w, c);
        fb_line_aa(X + u, Y - u, X + u, Y - u, w * 2, c); break;
    case FC_VID:
        fb_line_aa(X - u, Y - u, X - u, Y + u, w, c); fb_line_aa(X - u, Y - u, X + u + u / 3, Y, w, c); fb_line_aa(X - u, Y + u, X + u + u / 3, Y, w, c); break;
    case FC_AUD:
        fb_line_aa(X + u / 2, Y - u - u / 2, X + u / 2, Y + u / 2, w, c); fb_line_aa(X + u / 2, Y - u - u / 2, X + u + u / 2, Y - u, w, c);
        fb_line_aa(X - u / 3, Y + u / 2, X - u / 3, Y + u / 2, w * 3, c); break;
    case FC_PRG:
        fb_line_aa(X - u - u / 2, Y - u / 2, X - u / 3, Y + u / 3, w, c); fb_line_aa(X - u / 3, Y + u / 3, X - u - u / 2, Y + u + u / 6, w, c);
        fb_line_aa(X + u / 6, Y + u + u / 6, X + u + u / 2, Y + u + u / 6, w, c); break;
    case FC_WEB:
        fb_stroke_rrect_aa(cx - s / 8, cy - s / 8, s / 4 + 1, s / 4 + 1, s / 8, c);
        fb_line_aa(X - u * 3 / 2, Y, X + u * 3 / 2, Y, w - 4, c); fb_line_aa(X, Y - u * 3 / 2, X, Y + u * 3 / 2, w - 4, c); break;
    case FC_ZIP:
        for (int i = -2; i <= 2; ++i) { fb_line_aa(X + (i & 1 ? u / 2 : -u / 2), Y + i * u * 2 / 3, X + (i & 1 ? u / 2 : -u / 2), Y + i * u * 2 / 3, w * 2, c); }
        break;
    default:
        for (int i = -1; i <= 1; ++i) { fb_line_aa(X - u * 3 / 2, Y + i * u, X + (i == 1 ? u / 2 : u * 3 / 2), Y + i * u, w - 4, c); }
        break;
    }
}
static void fm_icon2(int32_t x, int32_t y, int32_t s, int cat, int is_dir, int virt, const char *name) {
    if (is_dir) {
        uint32_t base = virt ? cat_col[cat] : 0x00E9B949;
        uint32_t back = fm_mix(base, 0x00000000, 70), front = fm_mix(base, 0x00FFFFFF, 30);
        int32_t r = s >= 32 ? s / 9 : 2;
        fb_fill_rrect_aa(x, y + s / 8, s * 9 / 20, s / 4, r, 0xFF000000u | back);
        fb_fill_rrect_aa(x, y + s / 5, s, s * 7 / 10, r, 0xFF000000u | back);
        fb_fill_rrect_aa(x, y + s * 3 / 10, s, s * 6 / 10, r, 0xFF000000u | front);
        if (virt && s >= 28) fm_glyph(cat, x + s / 2, y + s * 3 / 5, s / 3, fm_mix(base, 0x00000000, 120));
        return;
    }
    uint32_t col = cat_col[cat];
    int32_t pw = s * 3 / 4, px0 = x + (s - pw) / 2, r = s >= 32 ? s / 12 : 2, fold = s / 4;
    fb_fill_rrect_aa(px0, y, pw, s, r, 0xFFDDE3ECu);
    fb_fill_rrect_aa(px0 + pw - fold, y, fold, fold, r, 0xFFAFB9C8u);          /* esquina doblada */
    if (s >= 32) {
        int32_t bh = s / 4;
        fb_fill_rrect_aa(px0, y + s - bh - s / 10, pw, bh, 0, 0xFF000000u | col);
        char ext[8]; fm_ext_upper(name ? name : "", ext, sizeof(ext));
        if (ext[0] && fm_has_wf()) {
            int fpx = s >= 60 ? 13 : 10, tw = wf_width(ext, str_len(ext), fpx, WF_BOLD);
            if (tw < pw - 4) wf_draw(px0 + (pw - tw) / 2, y + s - s / 10 - (bh - fpx * 7 / 10) / 2, ext, str_len(ext), fpx, 0x00FFFFFF, WF_BOLD, 255);
        }
        fm_glyph(cat, px0 + pw / 2, y + s * 2 / 5, s / 2, col);
    } else {
        fb_fill_rrect_aa(px0, y + s - s / 3, pw, s / 4, 0, 0xFF000000u | col);
    }
}

/* ---- miniatura de la imagen seleccionada (PNG, JPEG, GIF, BMP) ---- */
#define FM_TH_W 232
#define FM_TH_H 150
static uint32_t *fm_th_px;          /* SOMA_PARCHE_028_UI: dinamica (la .bss del kernel esta casi llena) */
static int fm_th_w = 0, fm_th_h = 0, fm_th_state = 0;     /* 0 nada, 1 lista, 2 no se pudo */
static char fm_th_key[FM_PATH + 4];
static void fm_thumb_for(struct fm_item *it) {
    char key[FM_PATH + 4]; key[0] = (char)('0' + it->store); key[1] = '\0'; ap(key, sizeof(key), it->full_path);
    if (str_eq(key, fm_th_key)) return;
    str_copy(fm_th_key, key, sizeof(fm_th_key));
    fm_th_state = 2; fm_th_w = fm_th_h = 0;
    if (it->is_dir || it->cat != FC_IMG || it->size < 8 || it->size > (6u << 20)) return;
    if (!fm_th_px) { fm_th_px = (uint32_t *)kmalloc(FM_TH_W * FM_TH_H * 4); if (!fm_th_px) return; }
    char *buf = (char *)kmalloc((uint32_t)it->size + 16);
    if (!buf) return;
    int64_t r = fm_read_head(it->store, it->full_path, buf, (uint32_t)it->size);
    struct wimg im; im.px = 0; im.w = im.h = 0;
    if (r > 8 && wi_decode((const uint8_t *)buf, (uint32_t)r, &im) == 0 && im.px && im.w > 0 && im.h > 0) {
        int tw = FM_TH_W, th = (int)((int64_t)im.h * FM_TH_W / im.w);
        if (th > FM_TH_H) { th = FM_TH_H; tw = (int)((int64_t)im.w * FM_TH_H / im.h); }
        if (tw > im.w && th > im.h) { tw = im.w; th = im.h; }
        if (tw < 1) tw = 1;
        if (th < 1) th = 1;
        for (int y = 0; y < th; ++y) for (int x = 0; x < tw; ++x) {
            int sx0 = (int)((int64_t)x * im.w / tw), sx1 = (int)((int64_t)(x + 1) * im.w / tw), sy0 = (int)((int64_t)y * im.h / th), sy1 = (int)((int64_t)(y + 1) * im.h / th);
            if (sx1 <= sx0) sx1 = sx0 + 1;
            if (sy1 <= sy0) sy1 = sy0 + 1;
            if (sx1 - sx0 > 4) sx1 = sx0 + 4;           /* promedio de hasta 4x4 muestras */
            if (sy1 - sy0 > 4) sy1 = sy0 + 4;
            uint32_t a = 0, rr = 0, g = 0, b = 0, n = 0;
            for (int yy = sy0; yy < sy1; ++yy) for (int xx = sx0; xx < sx1; ++xx) { uint32_t c = im.px[(size_t)yy * im.w + xx]; uint32_t al = c >> 24; a += al; rr += ((c >> 16) & 255) * al; g += ((c >> 8) & 255) * al; b += (c & 255) * al; n++; }
            uint32_t al = a / n, bgc = ((x / 8 + y / 8) & 1) ? 0x2A : 0x22;             /* fondo a cuadros para la transparencia */
            uint32_t R = a ? rr / a : 0, G = a ? g / a : 0, B = a ? b / a : 0;
            R = (R * al + bgc * (255 - al)) / 255; G = (G * al + bgc * (255 - al)) / 255; B = (B * al + (bgc + 8) * (255 - al)) / 255;
            fm_th_px[y * FM_TH_W + x] = (R << 16) | (G << 8) | B;
        }
        fm_th_w = tw; fm_th_h = th; fm_th_state = 1;
    }
    wi_free(&im);
    kfree(buf);
}

/* ---- miniaturas de la vista de iconos: cache pequena (48x48 px por imagen); se decodifica como mucho una por
 *      fotograma para que abrir una carpeta con muchas fotos no congele la interfaz ---- */
#define FM_GT 48
#define FM_GT_N 24
struct fm_gthumb { char key[FM_PATH + 4]; uint32_t px[FM_GT * FM_GT]; int w, h, state; uint32_t use; };   /* state 1 lista, 2 fallo */
static struct fm_gthumb *fm_gt; static uint32_t fm_gt_clock; static int fm_gt_budget;
static const struct fm_gthumb *fm_grid_thumb(struct fm_item *it) {
    if (it->is_dir || it->cat != FC_IMG || it->size < 8 || it->size > (4u << 20)) return 0;
    if (!fm_gt) { fm_gt = (struct fm_gthumb *)kmalloc(sizeof(struct fm_gthumb) * FM_GT_N); if (!fm_gt) return 0; memset(fm_gt, 0, sizeof(struct fm_gthumb) * FM_GT_N); }
    char key[FM_PATH + 4]; key[0] = (char)('0' + it->store); key[1] = '\0'; ap(key, sizeof(key), it->full_path);
    struct fm_gthumb *slot = &fm_gt[0];
    for (int i = 0; i < FM_GT_N; ++i) {
        if (fm_gt[i].state && str_eq(fm_gt[i].key, key)) { fm_gt[i].use = ++fm_gt_clock; return fm_gt[i].state == 1 ? &fm_gt[i] : 0; }
        if (!fm_gt[i].state || fm_gt[i].use < slot->use) slot = &fm_gt[i];
    }
    if (fm_gt_budget <= 0) return 0;                      /* ya se decodifico una en este fotograma */
    fm_gt_budget--;
    fm_pend = 1;                                          /* SOMA_551_ARCHIVOS_QUIETOS: puede quedar alguna mas */
    str_copy(slot->key, key, sizeof(slot->key)); slot->state = 2; slot->use = ++fm_gt_clock; slot->w = slot->h = 0;
    char *buf = (char *)kmalloc((uint32_t)it->size + 16);
    if (!buf) return 0;
    int64_t r = fm_read_head(it->store, it->full_path, buf, (uint32_t)it->size);
    struct wimg im; im.px = 0; im.w = im.h = 0;
    if (r > 8 && wi_decode((const uint8_t *)buf, (uint32_t)r, &im) == 0 && im.px && im.w > 0 && im.h > 0) {
        /* recorte central cuadrado, como las miniaturas de los exploradores actuales */
        int side = im.w < im.h ? im.w : im.h, ox = (im.w - side) / 2, oy = (im.h - side) / 2, n = side < FM_GT ? side : FM_GT;
        for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) {
            int sx0 = ox + x * side / n, sx1 = ox + (x + 1) * side / n, sy0 = oy + y * side / n, sy1 = oy + (y + 1) * side / n;
            if (sx1 <= sx0) sx1 = sx0 + 1;
            if (sy1 <= sy0) sy1 = sy0 + 1;
            if (sx1 - sx0 > 4) sx1 = sx0 + 4;
            if (sy1 - sy0 > 4) sy1 = sy0 + 4;
            uint32_t rr = 0, g = 0, b = 0, a = 0, k = 0;
            for (int yy = sy0; yy < sy1; ++yy) for (int xx = sx0; xx < sx1; ++xx) { uint32_t c = im.px[(size_t)yy * im.w + xx], al = c >> 24; a += al; rr += ((c >> 16) & 255) * al; g += ((c >> 8) & 255) * al; b += (c & 255) * al; k++; }
            uint32_t al = a / k, R = a ? rr / a : 0, G = a ? g / a : 0, B = a ? b / a : 0, bg = 0x26;
            R = (R * al + bg * (255 - al)) / 255; G = (G * al + bg * (255 - al)) / 255; B = (B * al + (bg + 10) * (255 - al)) / 255;
            slot->px[y * FM_GT + x] = (R << 16) | (G << 8) | B;
        }
        slot->w = slot->h = n; slot->state = 1;
    }
    wi_free(&im);
    kfree(buf);
    return slot->state == 1 ? slot : 0;
}

/* ---- geometria (la misma tabla para dibujar y para el raton) ---- */
enum { FB_BACK = 0, FB_FWD, FB_UP, FB_LIST, FB_GRID, FB_NFOL, FB_NFIL, FB_ORG, FB_REF, FB_N,
       FB_OPEN = 20, FB_REN, FB_DEL, FB_UNDO, FB_SRCH, FB_CRUMB };
static const char *const fb_tip[FB_N] = {
    "Atr\xC3\xA1s", "Adelante", "Subir a la carpeta superior", "Vista de lista", "Vista de iconos",
    "Nueva carpeta (Ctrl+N)", "Nuevo archivo (Ctrl+May\xC3\xBAs+N)", "Organizar por categor\xC3\xAD" "as", "Actualizar" };   /* SOMA_763: con su tecla */
#define FM_TB_H   48
#define FM_BTN    32
#define FM_ROW    30
#define FM_HDR    30
#define FM_ST_H   26
#define FM_TILE_W 108
#define FM_TILE_H 104
struct fl {
    int32_t x, y, w, h;
    int32_t bx[FB_N], by;                       /* botones de la barra */
    int32_t crumb_x, crumb_w, srch_x, srch_w;
    int32_t side_w, body_y, body_h;
    int32_t main_x, main_w, det_x, det_w;
    int32_t hdr_y, items_y, items_h, sb_x;
    int32_t col_type, col_size, has_type;
    int32_t col_fecha, has_fecha;                                 /* SOMA_766_FECHAS: la columna Modificado */
    int32_t cols, vis, rows_vis;                /* en iconos: columnas, elementos visibles y filas visibles */
    int32_t st_y;
};
static void fl_make(struct fl *L, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh) {
    L->x = (int32_t)wx; L->y = (int32_t)wy; L->w = (int32_t)ww; L->h = (int32_t)wh;
    L->by = L->y + (FM_TB_H - FM_BTN) / 2;
    int32_t x = L->x + 10;
    L->bx[FB_BACK] = x; x += FM_BTN + 2; L->bx[FB_FWD] = x; x += FM_BTN + 2; L->bx[FB_UP] = x; x += FM_BTN + 8;
    int32_t r = L->x + L->w - 10;
    r -= FM_BTN; L->bx[FB_REF] = r; r -= FM_BTN + 2; L->bx[FB_ORG] = r; r -= FM_BTN + 2; L->bx[FB_NFIL] = r; r -= FM_BTN + 2; L->bx[FB_NFOL] = r;
    r -= 10 + FM_BTN; L->bx[FB_GRID] = r; r -= FM_BTN; L->bx[FB_LIST] = r; r -= 10;
    int32_t room = r - x;
    L->srch_w = room > 520 ? 220 : (room > 300 ? room * 2 / 5 : (room > 160 ? 110 : 0));
    L->srch_x = r - L->srch_w;
    L->crumb_x = x; L->crumb_w = L->srch_x - (L->srch_w ? 8 : 0) - x; if (L->crumb_w < 40) L->crumb_w = 40;
    L->side_w = L->w < 620 ? 150 : 196;
    L->body_y = L->y + FM_TB_H + (FMI->ntabs >= 2 ? FMP_ALTO : 0);   /* SOMA_770_PESTANAS: la tira */
    L->st_y = L->y + L->h - FM_ST_H; L->body_h = L->st_y - L->body_y; if (L->body_h < 40) L->body_h = 40;
    L->main_x = L->x + L->side_w; L->main_w = L->w - L->side_w;
    L->det_w = L->main_w >= 660 ? 280 : 0;
    L->det_x = L->x + L->w - L->det_w;
    L->main_w -= L->det_w;
    L->hdr_y = L->body_y;
    int grid = (fm_mode == 1);
    L->items_y = grid ? L->body_y + 8 : L->body_y + FM_HDR;
    L->items_h = L->body_y + L->body_h - L->items_y; if (L->items_h < FM_ROW) L->items_h = FM_ROW;
    L->sb_x = L->main_x + L->main_w - 12;
    L->col_size = L->main_x + L->main_w - 22 - 90;
    L->has_fecha = L->main_w >= 620 && fm_view != FV_BUSCA;      /* SOMA_766_FECHAS (SOMA_767: los resultados no la tienen; mas sitio a Ubicacion) */
    L->col_fecha = L->has_fecha ? L->col_size - 140 : L->col_size;
    L->has_type = L->main_w >= 400;
    L->col_type = L->has_type ? L->col_fecha - (L->main_w >= 560 ? (L->has_fecha ? 130 : 170) : 120) : L->col_fecha;
    if (grid) {
        L->cols = (L->main_w - 24) / FM_TILE_W; if (L->cols < 1) L->cols = 1;
        L->rows_vis = L->items_h / FM_TILE_H; if (L->rows_vis < 1) L->rows_vis = 1;
        L->vis = L->cols * L->rows_vis;
    } else {
        L->cols = 1; L->rows_vis = L->items_h / FM_ROW; if (L->rows_vis < 1) L->rows_vis = 1; L->vis = L->rows_vis;
    }
}
/* filas de la barra lateral (SOMA_273_ARCHIVOS: solo Mi unidad y sus carpetas, que se rellenan al listar la raiz) */
struct side_row { uint8_t kind; /* 0 titulo, 1 carpeta */ const char *label; const char *path; int cat; uint8_t extra; /* SOMA_768: 1 favorito, 2 USB */ };
#define SIDE_MAX 48
static char side_lab[SIDE_MAX][64], side_pat[SIDE_MAX][FM_PATH];
static struct side_row side_rows[SIDE_MAX] = { {0, "MI UNIDAD", 0, 0, 0}, {1, "Mi unidad", "/usuario", 0, 0} };
static int side_n = 2, side_n_carpetas = 2;                      /* SOMA_363: detras de las carpetas, los medios USB */
static uint32_t side_med_ver, side_fav_ver;
#define SIDE_N side_n
#define SIDE_HEAD_H 28
#define SIDE_ITEM_H 26
static void fm_side_rebuild(void) {
    if (fm_filter_len) return;
    side_n = 2; side_n_carpetas = 2; side_med_ver = 0; int dirs = 0;
    for (int i = 0; i < file_count; ++i) if (file_list[i].is_dir) dirs++;
    if (!dirs) return;
    side_rows[side_n].kind = 0; side_rows[side_n].label = "CARPETAS"; side_rows[side_n].path = 0; side_rows[side_n].cat = 0; side_n++;
    for (int i = 0; i < file_count && side_n < SIDE_MAX; ++i) {
        if (!file_list[i].is_dir) continue;
        int k = side_n;
        str_copy(side_lab[k], file_list[i].name, sizeof(side_lab[k])); str_copy(side_pat[k], file_list[i].full_path, sizeof(side_pat[k]));
        side_rows[k].kind = 1; side_rows[k].label = side_lab[k]; side_rows[k].path = side_pat[k]; side_rows[k].cat = 0; side_n++;
    }
    side_n_carpetas = side_n;
}
/* SOMA_363_ACCESO: "USB" en la barra lateral, con cada pendrive o disco externo (se rehace al enchufar o quitar) */
static void fm_side_medios(void) {
    uint32_t v = medios_version();
    fm_fav_carga();
    if (v == side_med_ver && side_fav_ver == fm_fav_ver && side_n >= side_n_carpetas) return;
    side_med_ver = v; side_fav_ver = fm_fav_ver; side_n = side_n_carpetas;
    for (int k = 0; k < SIDE_MAX; ++k) if (k >= side_n_carpetas) side_rows[k].extra = 0;
    if (fm_fav_n && side_n + 2 <= SIDE_MAX) {                     /* SOMA_768_ARCHIVOS_AUDITORIA: los favoritos */
        side_rows[side_n].kind = 0; side_rows[side_n].label = "FAVORITOS"; side_rows[side_n].path = 0; side_rows[side_n].cat = 0; side_n++;
        for (int i = 0; i < fm_fav_n && side_n < SIDE_MAX - 4; ++i) {
            int k = side_n;
            str_copy(side_lab[k], fm_base(fm_fav[i]), sizeof(side_lab[k])); str_copy(side_pat[k], fm_fav[i], sizeof(side_pat[k]));
            side_rows[k].kind = 1; side_rows[k].label = side_lab[k]; side_rows[k].path = side_pat[k]; side_rows[k].cat = 0; side_rows[k].extra = 1; side_n++;
        }
    }
    int rt = 0; if (side_n + 2 <= SIDE_MAX && unid_listar("/modelos/roms", 0, 0, &rt) >= 0) {   /* SOMA_740_ARCHIVOS_ROMS: la carpeta de ROM de Consolas */
        side_rows[side_n].kind = 0; side_rows[side_n].label = "CONSOLAS"; side_rows[side_n].path = 0; side_rows[side_n].cat = 0; side_n++;
        side_rows[side_n].kind = 1; side_rows[side_n].label = "ROM y BIOS"; side_rows[side_n].path = "/modelos/roms"; side_rows[side_n].cat = 0; side_n++;
    }
    int hay = 0;
    for (int i = 0; i < medios_n(); ++i) { struct medio_info mi; if (!medios_info(i, &mi) && mi.tipo != MEDIO_OTRO) hay = 1; }
    if (!hay || side_n + 2 > SIDE_MAX) return;
    side_rows[side_n].kind = 0; side_rows[side_n].label = "USB"; side_rows[side_n].path = 0; side_rows[side_n].cat = 0; side_n++;
    for (int i = 0; i < medios_n() && side_n < SIDE_MAX; ++i) {
        struct medio_info mi; if (medios_info(i, &mi) || mi.tipo == MEDIO_OTRO) continue;
        int k = side_n;
        str_copy(side_lab[k], mi.etiqueta, sizeof(side_lab[k]));          /* (los de solo lectura lo dicen al intentar cambiar algo) */
        str_copy(side_pat[k], mi.ruta, sizeof(side_pat[k]));
        side_rows[k].kind = 1; side_rows[k].label = side_lab[k]; side_rows[k].path = side_pat[k]; side_rows[k].cat = 0; side_rows[k].extra = str_eq(mi.dispositivo, "SOMA PC") ? 0 : 2; side_n++;   /* SOMA_768: con su boton de expulsar (SOMA_1204_PC_DISCO: el disco de SOMA PC no lo lleva) */
    }
}
static int side_y(const struct fl *L, int i) {
    int y = L->body_y + 4 - FMI->side_scroll;                     /* SOMA_768 */
    for (int k = 0; k < i; ++k) y += side_rows[k].kind == 0 ? SIDE_HEAD_H : SIDE_ITEM_H;
    return y;
}
static int side_is_cur(const struct side_row *s) {
    switch (s->kind) {
    case 1: {
        if (fm_view != FV_RAM) return 0;
        if (str_eq(s->path, "/usuario")) return str_eq(current_folder, s->path);
        return str_starts_with(current_folder, s->path) && (current_folder[str_len(s->path)] == '/' || current_folder[str_len(s->path)] == '\0');
    }
    default: return 0;
    }
}
static int side_hit(const struct fl *L, int32_t mx, int32_t my) {
    if (mx < L->x || mx >= L->x + L->side_w || my < L->body_y || my >= L->body_y + L->body_h) return -1;
    for (int i = 0; i < SIDE_N; ++i) {
        if (side_rows[i].kind == 0) continue;
        int y = side_y(L, i);
        if (y < L->body_y) continue;                              /* SOMA_768: desplazada hacia arriba */
        if (y + SIDE_ITEM_H > L->body_y + L->body_h) break;
        if (my >= y && my < y + SIDE_ITEM_H) return i;
    }
    return -1;
}

/* migas de pan */
static void fm_build_crumbs(const struct fl *L) {
    ncr = 0;
    struct fm_crumb *c;
    #define CR_ADD(v, ct, lab, ll, pl) do { if (ncr < 24) { c = &crumbs[ncr++]; c->view = (v); c->cat = (uint8_t)(ct); c->label = (lab); c->llen = (uint8_t)(ll); c->plen = (uint16_t)(pl); c->x = 0; c->w = 0; } } while (0)
    if (fm_view == FV_LIB || fm_view == FV_CAT) {
        CR_ADD(FV_LIB, 0, "Biblioteca", 10, 0);
        if (fm_view == FV_CAT) CR_ADD(FV_CAT, fm_cat, cat_ver[fm_cat], str_len(cat_ver[fm_cat]), 0);
    } else {
        int vw = fm_view == FV_BUSCA ? (FMI->busca_vista == FV_BIG ? FV_BIG : FV_RAM) : fm_view;   /* SOMA_767: los resultados, en su carpeta */
        int usb = vw == FV_RAM && vfs_es_usb(current_folder);                     /* SOMA_363_ACCESO */
        if (usb) CR_ADD(FV_RAM, 0, "USB", 3, 4);
        else if (vw == FV_RAM) CR_ADD(FV_RAM, 0, "Mi unidad", 9, 8);
        else CR_ADD(FV_BIG, 0, "BIGFS", 5, 1);
        const char *p = current_folder;
        uint32_t pos = usb ? 4 : (vw == FV_RAM && fm_es_unid(current_folder)) ? 8 : 0;
        while (p[pos]) {
            while (p[pos] == '/') pos++;
            if (!p[pos]) break;
            uint32_t st = pos;
            while (p[pos] && p[pos] != '/') pos++;
            CR_ADD(vw, 0, p + st, pos - st, pos);
        }
    }
    #undef CR_ADD
    int32_t total = 0;
    for (int i = 0; i < ncr; ++i) {
        char t[72]; uint32_t n = crumbs[i].llen < 70 ? crumbs[i].llen : 70; for (uint32_t k = 0; k < n; ++k) t[k] = crumbs[i].label[k];
        t[n] = '\0';
        crumbs[i].w = ftw(t, 13) + 24; total += crumbs[i].w;
    }
    cr_first = 0;
    while (cr_first < ncr - 1 && total > L->crumb_w - 44) { total -= crumbs[cr_first].w; cr_first++; }
    int32_t x = L->crumb_x + 30 + (cr_first > 0 ? 22 : 0);
    for (int i = cr_first; i < ncr; ++i) { crumbs[i].x = x; x += crumbs[i].w; }
}
static void fm_crumb_go(int i) {
    struct fm_crumb *c = &crumbs[i];
    if (c->view == FV_LIB) { fm_goto(FV_LIB, 0, 0); return; }
    if (c->view == FV_CAT) { fm_goto(FV_CAT, 0, c->cat); return; }
    char path[FM_PATH]; uint32_t n = c->plen;
    if (n == 0 || n >= sizeof(path)) { path[0] = '/'; path[1] = '\0'; }
    else { for (uint32_t k = 0; k < n; ++k) path[k] = current_folder[k]; path[n] = '\0'; }
    fm_goto(c->view, path, 0);
}

/* ---- desplazamiento ---- */
static int fm_total_rows(const struct fl *L) { return (file_count + L->cols - 1) / L->cols; }
static int fm_first_row(const struct fl *L) { return scroll_offset / L->cols; }
static int fm_rh(void) { return fm_mode == 1 ? FM_TILE_H : FM_ROW; }
static int fm_fino(void) { return FMI->fino_de == scroll_offset && FMI->fino > 0 && FMI->fino < fm_rh() ? FMI->fino : 0; }
static void fm_clamp_scroll(const struct fl *L) {
    int rows = fm_total_rows(L), first = fm_first_row(L), mx = rows - L->rows_vis;
    if (mx < 0) mx = 0;
    if (fm_reveal && selected_idx >= 0 && selected_idx < file_count) {
        int r = selected_idx / L->cols;
        if (r < first) first = r;
        if (r >= first + L->rows_vis) first = r - L->rows_vis + 1;
    }
    fm_reveal = 0;
    if (first > mx) first = mx;
    if (first < 0) first = 0;
    scroll_offset = first * L->cols;
    g_vis_rows = L->vis; g_vis_cols = L->cols;
}
static int fm_sb_thumb(const struct fl *L, int32_t *ty, int32_t *th) {
    int rows = fm_total_rows(L), mx = rows - L->rows_vis, track = L->items_h - 8;
    if (mx <= 0 || track < 20) return 0;
    int h = track * L->rows_vis / rows; if (h < 28) h = 28;
    if (h > track) h = track;
    *th = h; *ty = L->items_y + 4 + (int32_t)((int64_t)(track - h) * (fm_first_row(L) * fm_rh() + fm_fino()) / ((int64_t)mx * fm_rh()));
    return track - h;
}
static void fm_sb_to(const struct fl *L, int32_t my) {
    int32_t ty, th; int span = fm_sb_thumb(L, &ty, &th);
    int mx = fm_total_rows(L) - L->rows_vis;
    if (span <= 0 || mx <= 0) return;
    int pos = my - fm_sb_grab - (L->items_y + 4);
    if (pos < 0) pos = 0;
    if (pos > span) pos = span;
    scroll_offset = ((pos * mx + span / 2) / span) * L->cols;
}
/* elemento bajo el puntero (-1 = ninguno) */
static int fm_item_at(const struct fl *L, int32_t mx, int32_t my) {
    if (mx < L->main_x || mx >= L->sb_x || my < L->items_y || my >= L->items_y + L->items_h) return -1;
    int idx;
    if (fm_mode == 1) {
        int c = (mx - (L->main_x + 12)) / FM_TILE_W, r = (my - L->items_y + fm_fino()) / FM_TILE_H;
        if (c < 0 || c >= L->cols) return -1;
        idx = scroll_offset + r * L->cols + c;
    } else idx = scroll_offset + (my - L->items_y + fm_fino()) / FM_ROW;
    return (idx >= 0 && idx < file_count) ? idx : -1;
}

static int fm_del_siempre;                                       /* SOMA_603: 1 = borrar para siempre (Mayus+Supr o ya en la Papelera) */
static int fm_a_papelera(const struct fm_item *it) { return it && it->store == ST_RAM && pap_admite(it->full_path) && !fm_del_siempre; }
/* ---- menu contextual ---- */
enum { FMI_OPEN = 1, FMI_CUT, FMI_COPY, FMI_PASTE, FMI_REN, FMI_DEL, FMI_NFOL, FMI_NFIL, FMI_ORG, FMI_REF, FMI_VIEW, FMI_PATH, FMI_CODE, FMI_NOTE,
       FMI_ARC_AQUI, FMI_ARC_CARPETA, FMI_ARC_ZIP, FMI_ARC_DLG,   /* SOMA_460_COMPRESOR */
       FMI_RECUPERA, FMI_VACIA,                                    /* SOMA_603_PAPELERA */
       FMI_UBICA,                                                  /* SOMA_767_BUSCAR: abrir la carpeta que lo contiene */
       FMI_ACON, FMI_FAV, FMI_OCULTOS, FMI_EXPULSA,                /* SOMA_768_ARCHIVOS_AUDITORIA */
       FMI_PESTANA };                                              /* SOMA_770_PESTANAS */
struct fm_mi { const char *label; const char *key; int id; };
static const struct fm_mi fm_menu_item[] = {
    { "Abrir", "Intro", FMI_OPEN }, { "Abrir con...", 0, FMI_ACON }, { 0, 0, 0 },
    { "Cortar", "Ctrl+X", FMI_CUT }, { "Copiar", "Ctrl+C", FMI_COPY }, { "Pegar", "Ctrl+V", FMI_PASTE }, { 0, 0, 0 },
    { "Renombrar", "Ctrl+R", FMI_REN }, { "Eliminar", "Supr", FMI_DEL }, { 0, 0, 0 },
    { "Copiar ruta", 0, FMI_PATH }, { "A\303\261adir a favoritos", 0, FMI_FAV }, { "Comprimir en ZIP", 0, FMI_ARC_ZIP }, { "Comprimir...", 0, FMI_ARC_DLG }, { 0, 0, 0 },
    { "Nueva carpeta", "Ctrl+N", FMI_NFOL }, { "Nuevo archivo", "Ctrl+May\303\272s+N", FMI_NFIL },
};
/* SOMA_767_BUSCAR: en los resultados de una busqueda */
static const struct fm_mi fm_menu_busca[] = {
    { "Abrir", "Intro", FMI_OPEN }, { "Abrir con...", 0, FMI_ACON }, { "Abrir la carpeta que lo contiene", 0, FMI_UBICA }, { 0, 0, 0 },
    { "Cortar", "Ctrl+X", FMI_CUT }, { "Copiar", "Ctrl+C", FMI_COPY }, { 0, 0, 0 },
    { "Renombrar", "Ctrl+R", FMI_REN }, { "Eliminar", "Supr", FMI_DEL }, { 0, 0, 0 },
    { "Copiar ruta", 0, FMI_PATH },
};
/* SOMA_460_COMPRESOR: los comprimidos se abren con el Compresor y se extraen desde aqui */
static const struct fm_mi fm_menu_arc[] = {
    { "Abrir con el Compresor", "Intro", FMI_OPEN }, { "Abrir con...", 0, FMI_ACON }, { "Extraer aqu\303\255", 0, FMI_ARC_AQUI }, { "Extraer en una carpeta", 0, FMI_ARC_CARPETA }, { 0, 0, 0 },
    { "Cortar", "Ctrl+X", FMI_CUT }, { "Copiar", "Ctrl+C", FMI_COPY }, { "Pegar", "Ctrl+V", FMI_PASTE }, { 0, 0, 0 },
    { "Renombrar", "Ctrl+R", FMI_REN }, { "Eliminar", "Supr", FMI_DEL }, { 0, 0, 0 },
    { "Copiar ruta", 0, FMI_PATH }, { 0, 0, 0 },
    { "Nueva carpeta", "Ctrl+N", FMI_NFOL }, { "Nuevo archivo", "Ctrl+May\303\272s+N", FMI_NFIL },
};
/* SOMA_436_EJECUTAR: Python, C y JavaScript se ejecutan (Intro o doble clic); el editor de codigo y el Bloc de notas, aqui */
static const struct fm_mi fm_menu_prog[] = {
    { "Ejecutar", "Intro", FMI_OPEN }, { "Abrir con el editor de c\303\263digo", 0, FMI_CODE }, { "Abrir con el Bloc de notas", 0, FMI_NOTE }, { 0, 0, 0 },
    { "Cortar", "Ctrl+X", FMI_CUT }, { "Copiar", "Ctrl+C", FMI_COPY }, { "Pegar", "Ctrl+V", FMI_PASTE }, { 0, 0, 0 },
    { "Renombrar", "Ctrl+R", FMI_REN }, { "Eliminar", "Supr", FMI_DEL }, { 0, 0, 0 },
    { "Copiar ruta", 0, FMI_PATH }, { 0, 0, 0 },
    { "Nueva carpeta", "Ctrl+N", FMI_NFOL }, { "Nuevo archivo", "Ctrl+May\303\272s+N", FMI_NFIL },
};
static int fm_es_prog(const struct fm_item *it);
/* SOMA_603_PAPELERA: dentro de la Papelera */
static const struct fm_mi fm_menu_pap[] = {
    { "Recuperar (vuelve a su sitio)", 0, FMI_RECUPERA }, { 0, 0, 0 },
    { "Eliminar para siempre", "Supr", FMI_DEL }, { 0, 0, 0 },
    { "Vaciar la Papelera", 0, FMI_VACIA },
};
static const struct fm_mi fm_menu_pap_bg[] = { { "Vaciar la Papelera", 0, FMI_VACIA }, { "Actualizar", 0, FMI_REF } };
static const struct fm_mi fm_menu_bg[] = {                       /* SOMA_768: sin las letras de antes del 763 */
    { "Nueva carpeta", "Ctrl+N", FMI_NFOL }, { "Nuevo archivo", "Ctrl+May\303\272s+N", FMI_NFIL }, { 0, 0, 0 },
    { "Pegar", "Ctrl+V", FMI_PASTE }, { 0, 0, 0 },
    { "Organizar por categor\xC3\xAD" "as", 0, FMI_ORG }, { "Actualizar", 0, FMI_REF }, { 0, 0, 0 },
    { "Ver como iconos", 0, FMI_VIEW }, { "Mostrar archivos ocultos", "Ctrl+H", FMI_OCULTOS },
    { "A\303\261adir a favoritos", 0, FMI_FAV }, { "Expulsar este USB", 0, FMI_EXPULSA }, { 0, 0, 0 },
    { "Nueva pesta\303\261a", "Ctrl+T", FMI_PESTANA },               /* SOMA_770_PESTANAS */
};
#define FM_CTX_W 240
#define FM_CTX_IH 26
#define FM_CTX_SH 9
static const struct fm_mi *fm_menu(int *n) {
    if (fm_view == FV_RAM && pap_es(current_folder)) {                                 /* SOMA_603_PAPELERA */
        if (fm_ctx_kind == 0) { *n = (int)(sizeof(fm_menu_pap) / sizeof(fm_menu_pap[0])); return fm_menu_pap; }
        *n = (int)(sizeof(fm_menu_pap_bg) / sizeof(fm_menu_pap_bg[0])); return fm_menu_pap_bg;
    }
    if (fm_ctx_kind == 0 && fm_view == FV_BUSCA) { *n = (int)(sizeof(fm_menu_busca) / sizeof(fm_menu_busca[0])); return fm_menu_busca; }   /* SOMA_767 */
    if (fm_ctx_kind == 0 && fm_es_prog(fm_sel_item())) { *n = (int)(sizeof(fm_menu_prog) / sizeof(fm_menu_prog[0])); return fm_menu_prog; }   /* SOMA_436_EJECUTAR */
    if (fm_ctx_kind == 0 && fm_sel_item() && !fm_sel_item()->is_dir && arc_es_comprimido(fm_sel_item()->name)) { *n = (int)(sizeof(fm_menu_arc) / sizeof(fm_menu_arc[0])); return fm_menu_arc; }   /* SOMA_460_COMPRESOR */
    if (fm_ctx_kind == 0) { *n = (int)(sizeof(fm_menu_item) / sizeof(fm_menu_item[0])); return fm_menu_item; }
    *n = (int)(sizeof(fm_menu_bg) / sizeof(fm_menu_bg[0])); return fm_menu_bg;
}
static int fm_ctx_h(void) { int n; const struct fm_mi *m = fm_menu(&n); int h = 12; for (int i = 0; i < n; ++i) h += m[i].id ? FM_CTX_IH : FM_CTX_SH; return h; }
static int fm_real(void) { return fm_view == FV_RAM || fm_view == FV_BIG; }
extern int clip_kind(void) __attribute__((weak));
extern int clip_set_text(const char *s, uint32_t n) __attribute__((weak));
static int fm_menu_enabled(int id) {
    struct fm_item *it = fm_sel_item();
    switch (id) {
    case FMI_OPEN: case FMI_PATH: case FMI_CODE: case FMI_NOTE: case FMI_RECUPERA: case FMI_UBICA: return it != 0;
    case FMI_VACIA: return pap_cuenta() > 0;                                          /* SOMA_603 */
    case FMI_REN: return (it && it->store != ST_VIRT) || fm_n_sel() > 1;                   /* SOMA_769: tambien varios a la vez */
    case FMI_CUT: case FMI_COPY: case FMI_DEL: return (it && it->store != ST_VIRT) || fm_n_sel() > 1;
    case FMI_PASTE: return fm_real() && clip_kind && clip_kind() != 0;
    case FMI_NFOL: case FMI_NFIL: case FMI_ORG: return fm_real();
    case FMI_ACON: return it && it->store != ST_VIRT && (!it->is_dir || (it->store == ST_RAM && fm_n_sel() <= 1));   /* SOMA_768 (770: en una carpeta, abrirla en una pestana) */
    case FMI_PESTANA: return (fm_view == FV_RAM || fm_view == FV_BUSCA) && FMI->ntabs < FMP_MAX;   /* SOMA_770_PESTANAS */
    case FMI_FAV: { const char *r = fm_ctx_kind ? current_folder : (it && it->is_dir && it->store == ST_RAM ? it->full_path : 0);
                    return r && fm_view == FV_RAM && fm_es_unid(r) && !str_eq(r, "/usuario"); }
    case FMI_EXPULSA: return fm_view == FV_RAM && vfs_es_usb(current_folder) && !medios_es_raiz(current_folder);
    case FMI_ARC_AQUI: case FMI_ARC_CARPETA: case FMI_ARC_ZIP: case FMI_ARC_DLG: return it && it->store == ST_RAM;   /* SOMA_460_COMPRESOR */
    default: return 1;
    }
}
static int fm_menu_hit(int32_t mx, int32_t my) {
    if (!fm_ctx_open || mx < fm_ctx_x || mx >= fm_ctx_x + FM_CTX_W) return -1;
    int n; const struct fm_mi *m = fm_menu(&n);
    int32_t y = fm_ctx_y + 6;
    for (int i = 0; i < n; ++i) {
        int h = m[i].id ? FM_CTX_IH : FM_CTX_SH;
        if (my >= y && my < y + h) return m[i].id ? i : -1;
        y += h;
    }
    return -1;
}
static int fm_menu_inside(int32_t mx, int32_t my) { return fm_ctx_open && mx >= fm_ctx_x && mx < fm_ctx_x + FM_CTX_W && my >= fm_ctx_y && my < fm_ctx_y + fm_ctx_h(); }
static void fm_draw_menu(void) {
    if (!fm_ctx_open) return;
    int n; const struct fm_mi *m = fm_menu(&n);
    int32_t x = fm_ctx_x, y = fm_ctx_y, h = fm_ctx_h();
    fb_draw_shadow(x, y, FM_CTX_W, h, 9, 18, 6, 0xB0000000u);
    fb_fill_rounded_rect(x, y, FM_CTX_W, h, 9, 0x001A2030);
    fb_stroke_rrect_aa(x, y, FM_CTX_W, h, 9, 0xFF3A465Cu);
    y += 6;
    for (int i = 0; i < n; ++i) {
        if (!m[i].id) { fb_fill_rect((uint32_t)(x + 10), (uint32_t)(y + FM_CTX_SH / 2), FM_CTX_W - 20, 1, 0x002E3A4E); y += FM_CTX_SH; continue; }
        int en = fm_menu_enabled(m[i].id), hot = en && i == fm_ctx_hover;
        const char *lab = m[i].label;
        if (m[i].id == FMI_VIEW) lab = fm_mode == 1 ? "Ver como lista" : "Ver como iconos";
        if (m[i].id == FMI_REN && fm_n_sel() > 1) lab = "Renombrar en lote...";            /* SOMA_769 */
        if (m[i].id == FMI_ACON) { struct fm_item *ai = fm_sel_item(); if (ai && ai->is_dir) lab = "Abrir en una pesta\303\261a nueva"; }   /* SOMA_770 */
        if (m[i].id == FMI_OCULTOS) lab = fm_ocultos ? "Ocultar archivos ocultos" : "Mostrar archivos ocultos";   /* SOMA_768 */
        if (m[i].id == FMI_FAV) { struct fm_item *fi = fm_sel_item(); const char *r = fm_ctx_kind ? current_folder : (fi ? fi->full_path : "");
            lab = fm_es_fav(r) >= 0 ? "Quitar de favoritos" : "A\303\261adir a favoritos"; }
        uint32_t col = !en ? 0x0056627A : (m[i].id == FMI_DEL ? (hot ? 0x00FFFFFF : 0x00F87171) : (hot ? 0x00FFFFFF : 0x00E2E8F0));
        if (hot) fb_fill_rounded_rect(x + 5, y, FM_CTX_W - 10, FM_CTX_IH, 6, m[i].id == FMI_DEL ? 0x00B42332 : KC_PRIMARY);
        ftx(x + 16, y, FM_CTX_IH, lab, 13, col, 0);
        if (m[i].key) ftx(x + FM_CTX_W - 16 - ftw(m[i].key, 12), y, FM_CTX_IH, m[i].key, 12, !en ? 0x00434E63 : (hot ? 0x00D6E9FF : 0x007B8AA3), 0);
        y += FM_CTX_IH;
    }
}

/* ---- iconos de la barra ---- */
#define LN(a, b, c, d) fb_line_aa((a), (b), (c), (d), 26, col)
static void fm_tb_icon(int id, int32_t cx, int32_t cy, uint32_t col) {
    int32_t X = cx * 16, Y = cy * 16;
    switch (id) {
    case FB_BACK: LN(X + 80, Y, X - 72, Y); LN(X - 72, Y, X - 8, Y - 72); LN(X - 72, Y, X - 8, Y + 72); break;
    case FB_FWD:  LN(X - 80, Y, X + 72, Y); LN(X + 72, Y, X + 8, Y - 72); LN(X + 72, Y, X + 8, Y + 72); break;
    case FB_UP:   LN(X, Y + 80, X, Y - 72); LN(X, Y - 72, X - 72, Y - 8); LN(X, Y - 72, X + 72, Y - 8); break;
    case FB_LIST: for (int i = -1; i <= 1; ++i) { LN(X - 88, Y + i * 72, X - 72, Y + i * 72); LN(X - 32, Y + i * 72, X + 96, Y + i * 72); } break;
    case FB_GRID: for (int i = 0; i < 4; ++i) fb_fill_rrect_aa(cx - 7 + (i & 1) * 8, cy - 7 + (i >> 1) * 8, 6, 6, 1, col); break;
    case FB_NFOL:
        fb_stroke_rrect_aa(cx - 9, cy - 6, 18, 13, 2, col); LN(X - 136, Y - 96, X - 40, Y - 96);
        LN(X + 64, Y + 8, X + 64, Y + 8); LN(X, Y + 8, X + 0, Y + 8); LN(X - 40, Y + 16, X + 40, Y + 16); LN(X, Y - 24, X, Y + 56); break;
    case FB_NFIL:
        fb_stroke_rrect_aa(cx - 7, cy - 9, 14, 18, 2, col); LN(X - 48, Y + 16, X + 48, Y + 16); LN(X, Y - 32, X, Y + 64); break;
    case FB_ORG:
        for (int i = 0; i < 4; ++i) { fb_stroke_rrect_aa(cx - 8 + (i & 1) * 9, cy - 8 + (i >> 1) * 9, 7, 7, 2, col); }
        break;
    case FB_REF: {
        static const signed char cs[12][2] = { {50,-87}, {87,-50}, {100,0}, {87,50}, {50,87}, {0,100}, {-50,87}, {-87,50}, {-100,0}, {-87,-50}, {-50,-87}, {0,-100} };
        int r = 104; for (int i = 1; i + 1 < 12; ++i) LN(X + cs[i][0] * r / 100, Y + cs[i][1] * r / 100, X + cs[i + 1][0] * r / 100, Y + cs[i + 1][1] * r / 100);
        LN(X + 56, Y - r, X - 8, Y - r - 58); LN(X + 56, Y - r, X - 8, Y - r + 58); break; }
    default: break;
    }
}
static void fm_search_icon(int32_t cx, int32_t cy, uint32_t col) {
    fb_stroke_rrect_aa(cx - 6, cy - 6, 10, 10, 5, col);
    fb_line_aa((cx + 2) * 16, (cy + 2) * 16, (cx + 6) * 16, (cy + 6) * 16, 26, col);
}
#undef LN

/* ---- barra de uso (lateral) ---- */
static void fm_usage(int32_t x, int32_t y, int32_t w, const char *label, const char *val, uint32_t used, uint32_t total, uint32_t col) {
    ftx(x, y, 16, label, 12, KC_DIM, 0);
    ftx(x + w - ftw(val, 11), y, 16, val, 11, KC_FAINT, 0);
    fb_fill_rrect_aa(x, y + 20, w, 5, 2, 0xFF1E2838u);
    if (total) { int32_t f = (int32_t)((uint64_t)w * (used > total ? total : used) / total); if (f > 0) fb_fill_rrect_aa(x, y + 20, f < 5 ? 5 : f, 5, 2, 0xFF000000u | col); }
}

/* ---- dialogos ---- */
static void fm_modal_rect(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, uint32_t *mx, uint32_t *my, uint32_t *mw, uint32_t *mh) {
    *mw = 440; *mh = (modal_mode == FM_MODAL_ORGANIZE) ? 196 : (modal_mode == FM_MODAL_DELETE_CONFIRM ? 158 : 184);
    if (modal_mode == FM_MODAL_ABRIR_CON) *mh = (uint32_t)(52 + 34 * fm_ac_n + 64);    /* SOMA_768 */
    if (modal_mode == FM_MODAL_LOTE) { *mw = 480; *mh = 330; }                        /* SOMA_769 */
    *mx = wx + (ww > *mw ? (ww - *mw) / 2 : 10);
    *my = wy + (wh > *mh ? (wh - *mh) / 2 : 10);
}
static uint32_t fm_dg_n = 0, fm_dg_c = 0;       /* SOMA_273_ARCHIVOS: teclas que llegan al dialogo (diagnostico) */
static int fm_pw(const char *s, uint32_t n) { char t[260]; uint32_t i = 0; for (; i < n && i < sizeof(t) - 1 && s[i]; ++i) t[i] = s[i]; t[i] = '\0'; return ftw(t, 14); }
static void fm_draw_modal(uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h, uint64_t now) {
    uint32_t mx, my, mw, mh; fm_modal_rect(win_x, win_y, win_w, win_h, &mx, &my, &mw, &mh);
    fb_fill_rect_alpha((int32_t)win_x, (int32_t)win_y, (int32_t)win_w, (int32_t)win_h, 0x90060910u);
    fb_draw_shadow((int32_t)mx, (int32_t)my, (int32_t)mw, (int32_t)mh, 12, 24, 10, 0xB0000000u);
    fb_fill_rounded_rect((int32_t)mx, (int32_t)my, (int32_t)mw, (int32_t)mh, 12, 0x00171E2C);
    fb_stroke_rrect_aa((int32_t)mx, (int32_t)my, (int32_t)mw, (int32_t)mh, 12, 0xFF334055u);
    if (modal_mode == FM_MODAL_ABRIR_CON) {                       /* SOMA_768_ARCHIVOS_AUDITORIA: la lista de aplicaciones */
        fm_ac_dibuja(mx, my, mw);
        uint32_t okx = mx + mw - 210, oby = my + mh - 50;
        fb_fill_rounded_rect((int32_t)okx, (int32_t)oby, 96, 32, 8, KC_PRIMARY);
        ftx((int32_t)okx + (96 - ftw("Abrir", 13)) / 2, (int32_t)oby, 32, "Abrir", 13, 0x00FFFFFF, 1);
        fb_fill_rounded_rect((int32_t)(mx + mw - 106), (int32_t)oby, 86, 32, 8, 0x00252E40);
        ftx((int32_t)(mx + mw - 106) + (86 - ftw("Cancelar", 13)) / 2, (int32_t)oby, 32, "Cancelar", 13, KC_TXT, 0);
        return;
    }
    if (modal_mode == FM_MODAL_LOTE) fm_lote_dibuja(mx, my, mw, now);                 /* SOMA_769_RENOMBRAR_LOTE */
    else {
    const char *t = "Acci\303\263n";
    if (modal_mode == FM_MODAL_NEW_FILE)            t = "Nuevo archivo";
    else if (modal_mode == FM_MODAL_NEW_FOLDER)     t = "Nueva carpeta";
    else if (modal_mode == FM_MODAL_RENAME)         t = "Renombrar";
    else if (modal_mode == FM_MODAL_DELETE_CONFIRM) t = "Eliminar";
    else if (modal_mode == FM_MODAL_ORGANIZE)       t = "Organizar por categor\303\255as";
    ftx((int32_t)mx + 22, (int32_t)my + 14, 24, t, 16, 0x00F8FAFC, 1);
    int32_t y = (int32_t)my + 50;
    if (modal_mode == FM_MODAL_DELETE_CONFIRM) {
        { struct fm_item *si = fm_sel_item();                                        /* SOMA_603_PAPELERA */
          int varios = fm_n_sel() > 1;                                                 /* SOMA_763 */
          ftx((int32_t)mx + 22, y, 20, varios ? (fm_del_siempre ? "Se eliminaran de forma permanente:" : "Se moveran a la Papelera (se pueden recuperar):")
                                     : (fm_a_papelera(si) ? "Se movera a la Papelera (se puede recuperar):" : "Se eliminara de forma permanente:"), 13, KC_DIM, 0); }
        ftx_fit((int32_t)mx + 22, y + 24, 20, modal_target, 13, 0x00FCA5A5, 1, (int)mw - 44);
    } else if (modal_mode == FM_MODAL_ORGANIZE) {
        ftx((int32_t)mx + 22, y, 18, "Los archivos sueltos se moveran a subcarpetas:", 13, KC_DIM, 0);
        ftx((int32_t)mx + 22, y + 20, 18, "Imagenes, Video, Audio, Documentos, Textos,", 13, KC_TXT, 0);
        ftx((int32_t)mx + 22, y + 38, 18, "Programas, Web, Comprimidos y Otros.", 13, KC_TXT, 0);
        ftx_fit((int32_t)mx + 22, y + 60, 18, modal_target, 12, KC_ACC, 0, (int)mw - 44);
        ftx((int32_t)mx + 22, y + 80, 18, "Los archivos del sistema no se tocan. Se puede deshacer.", 12, 0x00FBBF24, 0);
    } else {
        const char *pr = modal_mode == FM_MODAL_RENAME ? "Nuevo nombre" : "Nombre";
        ftx((int32_t)mx + 22, y, 18, pr, 12, KC_DIM, 0);
        int32_t fx = (int32_t)mx + 22, fy = y + 22, fw = (int32_t)mw - 44;
        fb_fill_rounded_rect(fx, fy, fw, 34, 8, KC_FIELD);
        fb_stroke_rrect_aa(fx, fy, fw, 34, 8, modal_err[0] ? 0xFFEF4444u : (0xFF000000u | KC_ACC));
        int32_t tx0 = fx + 12;
        { int32_t cx = fm_pw(modal_input, modal_caret);           /* SOMA_766_FECHAS: un nombre largo se desplaza para que se vea el cursor */
          if (cx > fw - 36) tx0 -= cx - (fw - 36); }
        fb_set_clip(fx + 6, fy, fw - 12, 34);
        if (modal_s1 > modal_s0) {                                          /* SOMA_273_ARCHIVOS: tramo seleccionado */
            int32_t x0 = tx0 + fm_pw(modal_input, modal_s0), x1 = tx0 + fm_pw(modal_input, modal_s1);
            fb_fill_rounded_rect(x0 - 1, fy + 6, x1 - x0 + 2, 22, 4, 0x00265E9A);
        }
        ftx(tx0, fy, 34, modal_input, 14, 0x00FFFFFF, 0);
        if (((now / 530) & 1) == 0) fb_fill_rect((uint32_t)(tx0 + fm_pw(modal_input, modal_caret) + 1), (uint32_t)(fy + 8), 2, 18, KC_ACC);
        fb_reset_clip();
        if (modal_err[0]) ftx(fx, fy + 38, 16, modal_err, 12, 0x00FCA5A5, 0);
        else ftx(fx, fy + 38, 16, "Intro: aceptar    Esc: cancelar    Ctrl+A: seleccionar todo", 11, KC_FAINT, 0);
        /* SOMA_766_FECHAS: fuera el diagnostico temporal del 273 (contaba las teclas del dialogo) */
    }
    }
    int del = (modal_mode == FM_MODAL_DELETE_CONFIRM);
    uint32_t ok_x = mx + mw - 210, by = my + mh - 50;
    fb_fill_rounded_rect((int32_t)ok_x, (int32_t)by, 96, 32, 8, del ? 0x00C2283A : KC_PRIMARY);
    const char *okl = del ? "Eliminar" : (modal_mode == FM_MODAL_ORGANIZE ? "Organizar" : (modal_mode == FM_MODAL_LOTE ? "Renombrar" : "Aceptar"));
    ftx((int32_t)ok_x + (96 - ftw(okl, 13)) / 2, (int32_t)by, 32, okl, 13, 0x00FFFFFF, 1);
    uint32_t can_x = mx + mw - 106;
    fb_fill_rounded_rect((int32_t)can_x, (int32_t)by, 86, 32, 8, 0x00252E40);
    ftx((int32_t)can_x + (86 - ftw("Cancelar", 13)) / 2, (int32_t)by, 32, "Cancelar", 13, KC_TXT, 0);
}

/* ---- panel de detalles ---- */
static void fm_det_buttons(const struct fl *L, int32_t *y, int32_t *bw) { *bw = (L->det_w - 28 - 12) / 3; *y = L->st_y - 48; }
static void fm_draw_details(const struct fl *L) {
    int32_t x = L->det_x, y = L->body_y, w = L->det_w, h = L->body_h;
    fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, KC_SIDE);
    fb_fill_rect((uint32_t)x, (uint32_t)y, 1, (uint32_t)h, KC_LINE);
    struct fm_item *it = fm_sel_item();
    int32_t px = x + 14, pw = w - 28;
    fb_set_clip(x + 1, y, w - 1, h);
    int nsel = fm_n_sel();
    if (nsel > 1) {                                               /* SOMA_763_SELECCION_MULTIPLE: el resumen de lo seleccionado */
        int nd = 0; uint64_t tot = 0;
        for (int i = 0; i < file_count; ++i) if (file_list[i].marca & 1) { if (file_list[i].is_dir) nd++; else tot += file_list[i].size; }
        int32_t box_h = FM_TH_H + 16, cy = y + 14 + (box_h - 80) / 2;
        fb_fill_rounded_rect(px, y + 14, pw, box_h, 10, 0x00090D15);
        fm_icon2(px + (pw - 80) / 2 + 12, cy - 8, 68, FC_OTR, nd > 0, 0, 0);
        fm_icon2(px + (pw - 80) / 2, cy + 6, 68, FC_OTR, nd > 0, 0, 0);
        int32_t ty = y + 14 + box_h + 14;
        char v[96]; v[0] = 0;
        ap_u(v, sizeof v, (uint64_t)nsel); ap(v, sizeof v, " elementos seleccionados");
        ftx_fit(px, ty, 22, v, 15, KC_TXT, 1, pw); ty += 30;
        v[0] = 0;
        if (nd) { ap_u(v, sizeof v, (uint64_t)nd); ap(v, sizeof v, nd == 1 ? " carpeta" : " carpetas"); }
        if (nsel - nd) { if (v[0]) ap(v, sizeof v, ", "); ap_u(v, sizeof v, (uint64_t)(nsel - nd)); ap(v, sizeof v, nsel - nd == 1 ? " archivo" : " archivos"); }
        ftx(px, ty, 18, "Contiene", 12, KC_FAINT, 0); ftx_fit(px + 80, ty, 18, v, 12, KC_TXT, 0, pw - 80); ty += 22;
        if (nsel - nd) { v[0] = 0; ap_size(v, sizeof v, tot); if (nd) ap(v, sizeof v, " (sin las carpetas)");
            ftx(px, ty, 18, "Tama\xC3\xB1o", 12, KC_FAINT, 0); ftx_fit(px + 80, ty, 18, v, 12, KC_TXT, 0, pw - 80); ty += 22; }
        ftx(px, ty + 6, 16, "Ctrl+C copia, Ctrl+X corta y Supr", 11, KC_FAINT, 0);
        ftx(px, ty + 22, 16, "elimina todos. Esc: quitar la selecci\xC3\xB3n", 11, KC_FAINT, 0);
        int32_t by, bw; fm_det_buttons(L, &by, &bw); (void)bw;
        char e[40]; e[0] = 0; ap(e, sizeof e, "Eliminar "); ap_u(e, sizeof e, (uint64_t)nsel);
        fb_fill_rounded_rect(px, by, pw, 32, 8, fm_hover_ui == FB_DEL ? 0x00B42332 : 0x003A1E26);
        ftx(px + (pw - ftw(e, 12)) / 2, by, 32, e, 12, fm_hover_ui == FB_DEL ? 0x00FFFFFF : 0x00FCA5A5, 0);
        fb_reset_clip();
        return;
    }
    if (!it) {
        int32_t cy = y + h / 2 - 60;
        fm_icon2(x + w / 2 - 28, cy, 56, FC_OTR, 1, 0, 0);
        const char *a = "Selecciona un elemento";
        ftx(x + (w - ftw(a, 14)) / 2, cy + 70, 20, a, 14, KC_TXT, 1);
        const char *b = "para ver sus detalles";
        ftx(x + (w - ftw(b, 12)) / 2, cy + 92, 18, b, 12, KC_DIM, 0);
        const char *c2 = "Doble clic abre - Clic derecho: menu";
        ftx(x + (w - ftw(c2, 11)) / 2, cy + 120, 16, c2, 11, KC_FAINT, 0);
        fb_reset_clip();
        return;
    }
    /* vista previa */
    int32_t box_h = FM_TH_H + 16;
    fb_fill_rounded_rect(px, y + 14, pw, box_h, 10, 0x00090D15);
    if (!it->is_dir && it->cat == FC_IMG) fm_thumb_for(it);
    if (!it->is_dir && it->cat == FC_IMG && fm_th_state == 1) {
        int32_t tx0 = px + (pw - fm_th_w) / 2, ty0 = y + 14 + (box_h - fm_th_h) / 2;
        fb_blit(tx0, ty0, fm_th_px, fm_th_w, fm_th_h, FM_TH_W);
    } else {
        fm_icon2(px + (pw - 80) / 2, y + 14 + (box_h - 80) / 2, 80, it->cat, it->is_dir, it->store == ST_VIRT, it->name);
    }
    int32_t ty = y + 14 + box_h + 14;
    ftx_fit(px, ty, 22, it->name, 15, KC_TXT, 1, pw);
    ty += 26;
    /* etiqueta del tipo */
    const char *kind = it->is_dir ? (it->store == ST_VIRT ? "Categor\303\255a" : "Carpeta") : fm_kind(it);   /* SOMA_483_HZ_DATOS */
    uint32_t kc = it->is_dir && it->store != ST_VIRT ? 0x00E9B949 : cat_col[it->cat];
    int kw = ftw(kind, 11) + 16;
    fb_fill_rounded_rect(px, ty + 2, kw, 20, 10, fm_mix(kc, 0x00000000, 175));
    ftx(px + 8, ty + 2, 20, kind, 11, kc, 1);
    ty += 32;
    /* propiedades */
    char v[FM_PATH + 16];
    v[0] = '\0';
    if (it->is_dir) { if (it->store == ST_BIG) ap(v, sizeof(v), "--"); else { ap_u(v, sizeof(v), it->sub_count); ap(v, sizeof(v), it->sub_count == 1 ? " elemento" : " elementos"); } }
    else ap_size(v, sizeof(v), it->size);
    ftx(px, ty, 18, "Tama\xC3\xB1o", 12, KC_FAINT, 0); ftx_fit(px + 80, ty, 18, v, 12, KC_TXT, 0, pw - 80); ty += 22;
    v[0] = '\0';
    if (it->store == ST_VIRT) ap(v, sizeof(v), "Biblioteca");
    else { fm_get_parent_folder(it->full_path, v, sizeof(v)); }
    ftx(px, ty, 18, "Ubicaci\xC3\xB3n", 12, KC_FAINT, 0); ftx_fit(px + 80, ty, 18, v, 12, KC_TXT, 0, pw - 80); ty += 22;
    ftx(px, ty, 18, "Almac\xC3\xA9n", 12, KC_FAINT, 0); ftx(px + 80, ty, 18, fm_almacen(it), 12, KC_TXT, 0);   /* SOMA_483_HZ_DATOS */ ty += 22;
    if (it->fecha) { char fb[32]; fmf_completa(it->fecha, fb, sizeof fb);       /* SOMA_766_FECHAS */
        ftx(px, ty, 18, "Modificado", 12, KC_FAINT, 0); ftx(px + 80, ty, 18, fb, 12, KC_TXT, 0); ty += 22; }
    ty += 6;
    /* contenido */
    int32_t by, bw; fm_det_buttons(L, &by, &bw);
    if (preview_text[0] && ty + 40 < by && !(it->cat == FC_IMG && fm_th_state == 1)) {
        fb_fill_rect((uint32_t)px, (uint32_t)(ty - 8), (uint32_t)pw, 1, KC_LINE);
        const char *s = preview_text; int lines = 0, maxl = (by - 12 - ty) / 17;
        while (*s && lines < maxl && lines < 8) {
            uint32_t n = 0, last_sp = 0;
            while (s[n]) { if (s[n] == ' ') last_sp = n; char t[200]; uint32_t k = n + 1 < 199 ? n + 1 : 199; for (uint32_t i = 0; i < k; ++i) t[i] = s[i]; t[k] = '\0'; if (ftw(t, 12) > pw) break; n++; }
            if (s[n] && last_sp > 0) n = last_sp + 1;
            if (!n) n = 1;
            ftxn(px, ty, 17, s, n, 12, 0x00A5B1C4, 0);
            s += n; lines++; ty += 17;
        }
    }
    /* acciones */
    int virt = it->store == ST_VIRT;
    const char *ol = it->is_dir ? "Abrir" : (it->cat == FC_PRG ? "Ejecutar" : ((it->cat == FC_AUD || it->cat == FC_VID) ? "Reproducir" : "Abrir"));
    int32_t bx = px;
    fb_fill_rounded_rect(bx, by, bw, 32, 8, fm_hover_ui == FB_OPEN ? 0x000E7FD6 : KC_PRIMARY);
    ftx(bx + (bw - ftw(ol, 12)) / 2, by, 32, ol, 12, 0x00FFFFFF, 1); bx += bw + 6;
    fb_fill_rounded_rect(bx, by, bw, 32, 8, virt ? 0x001A2130 : (fm_hover_ui == FB_REN ? 0x002E3950 : 0x00232C3F));
    ftx(bx + (bw - ftw("Renombrar", 12)) / 2, by, 32, "Renombrar", 12, virt ? KC_FAINT : KC_TXT, 0); bx += bw + 6;
    fb_fill_rounded_rect(bx, by, bw, 32, 8, virt ? 0x001A2130 : (fm_hover_ui == FB_DEL ? 0x00B42332 : 0x003A1E26));
    ftx(bx + (bw - ftw("Eliminar", 12)) / 2, by, 32, "Eliminar", 12, virt ? KC_FAINT : (fm_hover_ui == FB_DEL ? 0x00FFFFFF : 0x00FCA5A5), 0);
    fb_reset_clip();
}
static int fm_det_hit(const struct fl *L, int32_t mx, int32_t my) {
    if (!L->det_w || (!fm_sel_item() && fm_n_sel() < 2)) return -1;
    int32_t by, bw; fm_det_buttons(L, &by, &bw);
    if (my < by || my >= by + 32) return -1;
    if (fm_n_sel() > 1) return mx >= L->det_x + 14 && mx < L->det_x + L->det_w - 14 ? FB_DEL : -1;   /* SOMA_763: solo Eliminar */
    int32_t bx = L->det_x + 14;
    if (mx >= bx && mx < bx + bw) return FB_OPEN;
    bx += bw + 6; if (mx >= bx && mx < bx + bw) return FB_REN;
    bx += bw + 6; if (mx >= bx && mx < bx + bw) return FB_DEL;
    return -1;
}
static int fm_tb_hit(const struct fl *L, int32_t mx, int32_t my) {
    if (my < L->by || my >= L->by + FM_BTN) return -1;
    for (int i = 0; i < FB_N; ++i) if (mx >= L->bx[i] && mx < L->bx[i] + FM_BTN) return i;
    if (L->srch_w && mx >= L->srch_x && mx < L->srch_x + L->srch_w) return FB_SRCH;
    if (mx >= L->crumb_x && mx < L->crumb_x + L->crumb_w) return FB_CRUMB;
    return -1;
}
static int fm_btn_enabled(int i) {
    switch (i) {
    case FB_BACK: return fm_hpos > 0 || fm_view == FV_BUSCA;
    case FB_FWD: return fm_hpos + 1 < fm_hn;
    case FB_UP: return !(fm_view == FV_LIB || ((fm_view == FV_RAM || fm_view == FV_BIG) && str_eq(current_folder, "/")));
    case FB_NFOL: case FB_NFIL: case FB_ORG: return fm_real();
    default: return 1;
    }
}
static int fm_undo_x(const struct fl *L) { return L->x + L->w - 10 - 92; }

/* ====================================================================
 * RENDERIZADO
 * ==================================================================== */
/* SOMA_460_COMPRESOR: otra aplicacion (el Compresor) ha creado archivos: las ventanas que ven esa carpeta (o todas) se releen */
static volatile uint32_t fm_cambio_n; static char fm_cambio_dir[FM_PATH];
void fm_avisa_cambio(const char *carpeta) { ++fm_ver; str_copy(fm_cambio_dir, carpeta ? carpeta : "", sizeof(fm_cambio_dir)); fm_cambio_n++; }
static int fm_slot_de(const struct fm_inst *p);                    /* SOMA_764_ARRASTRAR (mas abajo) */
static int fm_hoy_a = 2026, fm_hoy_m = 1, fm_hoy_d = 1;          /* SOMA_766_FECHAS: el dia de hoy (hora local), para "Hoy" y "Ayer" */
/* SOMA_762_MOTOR_ARCHIVOS: el trabajo de copiar y mover (fm_trabajo.inc, mas abajo) */
static int fmj_activo(void);
static int fmj_pregunta_abierta(void);
static void fmj_recoge(void);
static void fmj_dibuja_tarjeta(const struct fl *L);
static void fmj_dibuja_pregunta(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh);
static int fmj_click(const struct fl *L, int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh);
static int fmj_mouse(const struct fl *L, int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh);
static int fmj_tecla(char c);
static void fmj_selecciona(void);

#include "fm_pestanas.inc"    /* SOMA_770_PESTANAS: pestanas en Archivos */

void fm_render_window(uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h, int show_cursor) {
    fm_gt_budget = 1;
    fmj_recoge();                                                 /* SOMA_762_MOTOR_ARCHIVOS: si acabo, el aviso y recargar */
    { struct rtc_time hoy; hora_local(&hoy); if (hoy.year >= 2000) { fm_hoy_a = hoy.year; fm_hoy_m = hoy.month; fm_hoy_d = hoy.day; } }   /* SOMA_766 */
    fm_pend = 0;                                                  /* SOMA_551_ARCHIVOS_QUIETOS: fm_grid_thumb lo pone si decodifica */
    if (FMI->visto_cambio != fm_cambio_n) {
        FMI->visto_cambio = fm_cambio_n;
        if (fm_view == FV_RAM && (!fm_cambio_dir[0] || str_eq(current_folder, fm_cambio_dir))) fm_refresh();
    }
    fmj_selecciona();                                             /* SOMA_762_MOTOR_ARCHIVOS: lo pegado, seleccionado */
    fm_busca_actualiza();                                         /* SOMA_767_BUSCAR: los resultados nuevos */
    fm_side_medios();                                             /* SOMA_768: favoritos o USB cambiados desde otra ventana */
    (void)show_cursor;
    struct fl L; fl_make(&L, win_x, win_y, win_w, win_h);
    int arr_aqui = arr_activo() && arr_destino_es(ARR_APP_ARCHIVOS, fm_slot_de(FMI));   /* SOMA_764: lo arrastrado esta sobre esta ventana */
    fm_hist_sync();
    fm_clamp_scroll(&L);
    uint64_t now = timer_get_uptime_ms();
    fb_fill_rect(win_x, win_y, win_w, win_h, KC_WIN);

    /* 1. barra de herramientas */
    fb_fill_rect(win_x, win_y, win_w, FM_TB_H, KC_BAR);
    fb_fill_rect(win_x, win_y + FM_TB_H - 1, win_w, 1, KC_LINE);
    for (int i = 0; i < FB_N; ++i) {
        int en = fm_btn_enabled(i), on = (i == FB_LIST && fm_mode == 0) || (i == FB_GRID && fm_mode == 1);
        int32_t bx = L.bx[i];
        if (i == FB_LIST) fb_fill_rounded_rect(bx - 2, L.by - 2, FM_BTN * 2 + 4, FM_BTN + 4, 9, 0x000C1119);
        if (on) fb_fill_rounded_rect(bx, L.by, FM_BTN, FM_BTN, 8, 0x00283449);
        else if (en && fm_hover_ui == i) fb_fill_rounded_rect(bx, L.by, FM_BTN, FM_BTN, 8, 0x00222B3D);
        uint32_t col = !en ? 0xFF404B5Eu : (on || fm_hover_ui == i ? 0xFFFFFFFFu : 0xFFC4CDDAu);
        if (i == FB_ORG && en) col = fm_hover_ui == i ? 0xFFFFFFFFu : 0xFFA5B4FCu;
        fm_tb_icon(i, bx + FM_BTN / 2, L.by + FM_BTN / 2, col);
    }
    /* ruta */
    fb_fill_rounded_rect(L.crumb_x, L.by, L.crumb_w, FM_BTN, FM_BTN / 2, KC_FIELD);
    fb_stroke_rrect_aa(L.crumb_x, L.by, L.crumb_w, FM_BTN, FM_BTN / 2, fm_hover_ui == FB_CRUMB ? 0xFF3A4760u : 0xFF263142u);
    fm_build_crumbs(&L);
    fm_icon2(L.crumb_x + 10, L.by + 8, 16, fm_view == FV_CAT ? fm_cat : FC_OTR, 1, fm_view == FV_CAT || fm_view == FV_LIB, 0);
    fb_set_clip(L.crumb_x + 4, L.by, L.crumb_w - 12, FM_BTN);
    if (cr_first > 0) ftx(L.crumb_x + 30, L.by, FM_BTN, "...", 13, KC_FAINT, 0);
    for (int i = cr_first; i < ncr; ++i) {
        int last = (i == ncr - 1);
        ftxn(crumbs[i].x, L.by, FM_BTN, crumbs[i].label, crumbs[i].llen, 13, last ? KC_TXT : KC_DIM, last);
        if (!last) { int32_t cx = crumbs[i].x + crumbs[i].w - 13, cy = L.by + FM_BTN / 2; fb_line_aa(cx * 16, (cy - 4) * 16, (cx + 4) * 16, cy * 16, 20, 0xFF4B5873u); fb_line_aa((cx + 4) * 16, cy * 16, cx * 16, (cy + 4) * 16, 20, 0xFF4B5873u); }
    }
    fb_reset_clip();
    /* busqueda */
    if (L.srch_w) {
        fb_fill_rounded_rect(L.srch_x, L.by, L.srch_w, FM_BTN, FM_BTN / 2, KC_FIELD);
        fb_stroke_rrect_aa(L.srch_x, L.by, L.srch_w, FM_BTN, FM_BTN / 2, fm_search_active ? (0xFF000000u | KC_ACC) : (fm_hover_ui == FB_SRCH ? 0xFF3A4760u : 0xFF263142u));
        fm_search_icon(L.srch_x + 16, L.by + FM_BTN / 2 - 1, fm_search_active ? (0xFF000000u | KC_ACC) : 0xFF6B7890u);
        fb_set_clip(L.srch_x + 30, L.by, L.srch_w - 52, FM_BTN);
        if (fm_filter_len || fm_search_active) {
            ftx(L.srch_x + 32, L.by, FM_BTN, fm_filter, 13, 0x00FFFFFF, 0);
            if (fm_search_active && ((now / 530) & 1) == 0) fb_fill_rect((uint32_t)(L.srch_x + 33 + ftw(fm_filter, 13)), (uint32_t)(L.by + 8), 2, 16, KC_ACC);
        } else ftx(L.srch_x + 32, L.by, FM_BTN, ftw("Buscar en esta carpeta", 13) <= L.srch_w - 40 ? "Buscar en esta carpeta" : "Buscar", 13, KC_FAINT, 0);   /* SOMA_951_USO_DIARIO: entero o corto, no cortado */
        fb_reset_clip();
        if (fm_filter_len) { int32_t cx = L.srch_x + L.srch_w - 16, cy = L.by + FM_BTN / 2; fb_line_aa((cx - 4) * 16, (cy - 4) * 16, (cx + 4) * 16, (cy + 4) * 16, 22, 0xFF8A97ADu); fb_line_aa((cx - 4) * 16, (cy + 4) * 16, (cx + 4) * 16, (cy - 4) * 16, 22, 0xFF8A97ADu); }
    }

    fm_tab_dibuja(&L, arr_aqui);                                  /* SOMA_770_PESTANAS: la tira, con dos o mas */

    /* 2. barra lateral */
    fb_fill_rect((uint32_t)L.x, (uint32_t)L.body_y, (uint32_t)L.side_w, (uint32_t)L.body_h, KC_SIDE);
    fb_fill_rect((uint32_t)(L.x + L.side_w - 1), (uint32_t)L.body_y, 1, (uint32_t)L.body_h, KC_LINE);
    int32_t usage_h = 0;      /* SOMA_273_ARCHIVOS: sin medidores de RamFS/BIGFS; el explorador solo muestra Mi unidad */
    fb_set_clip(L.x, L.body_y, L.side_w - 1, L.body_h - usage_h);
    for (int i = 0; i < SIDE_N; ++i) {
        const struct side_row *s = &side_rows[i];
        int y = side_y(&L, i);
        if (s->kind == 0) { ftx(L.x + 16, y + 6, SIDE_HEAD_H - 6, s->label, 11, KC_FAINT, 1); continue; }
        int cur = side_is_cur(s), hov = (fm_hover_side == i);
        if (arr_aqui && FMI->arr_lado == i) fb_stroke_rrect_aa(L.x + 8, y + 1, L.side_w - 16, SIDE_ITEM_H - 2, 7, 0xFF38BDF8u);   /* SOMA_764 */
        if (cur) fb_fill_rounded_rect(L.x + 8, y + 1, L.side_w - 16, SIDE_ITEM_H - 2, 7, KC_SELBG);
        else if (hov) fb_fill_rounded_rect(L.x + 8, y + 1, L.side_w - 16, SIDE_ITEM_H - 2, 7, KC_HOVER);
        uint32_t tc = cur ? 0x00FFFFFF : 0x00C9D2DF;
        if (s->kind == 4) {
            fb_fill_rrect_aa(L.x + 20, y + SIDE_ITEM_H / 2 - 4, 8, 8, 4, 0xFF000000u | cat_col[s->cat]);
            ftx(L.x + 36, y, SIDE_ITEM_H, cat_ver[s->cat], 13, tc, 0);
            if (lib_built) { char cb[12]; cb[0] = '\0'; ap_u(cb, sizeof(cb), (uint64_t)lib_cnt[s->cat]); ftx(L.x + L.side_w - 18 - ftw(cb, 11), y, SIDE_ITEM_H, cb, 11, KC_FAINT, 0); }
        } else {
            int ic = s->kind == 3 ? FC_DOC : FC_OTR;
            if (s->kind == 2) { fb_fill_rrect_aa(L.x + 17, y + 7, 15, 12, 3, 0xFF6366F1u); fb_fill_rect((uint32_t)(L.x + 20), (uint32_t)(y + 14), 9, 2, 0x00C7D2FE); }
            else fm_icon2(L.x + 17, y + 5, 15, ic, 1, s->kind == 3, 0);
            ftx_fit(L.x + 40, y, SIDE_ITEM_H, s->label, 13, tc, cur, L.side_w - 40 - (s->extra ? 30 : 10));
            if (s->extra == 2) {                                  /* SOMA_768_ARCHIVOS_AUDITORIA: expulsar (un triangulo sobre una raya) */
                int32_t ex = L.x + L.side_w - 24, ey = y + SIDE_ITEM_H / 2;
                uint32_t ec = hov ? 0xFFFFFFFFu : 0xFF8B98ADu;
                fb_line_aa((ex - 5) * 16, (ey + 1) * 16, ex * 16, (ey - 5) * 16, 22, ec); fb_line_aa(ex * 16, (ey - 5) * 16, (ex + 5) * 16, (ey + 1) * 16, 22, ec);
                fb_line_aa((ex - 5) * 16, (ey + 1) * 16, (ex + 5) * 16, (ey + 1) * 16, 22, ec);
                fb_fill_rect((uint32_t)(ex - 5), (uint32_t)(ey + 4), 11, 2, ec & 0xFFFFFF);
            } else if (s->extra == 1 && hov) {                    /* quitar de favoritos */
                int32_t ex = L.x + L.side_w - 24, ey = y + SIDE_ITEM_H / 2;
                fb_line_aa((ex - 4) * 16, (ey - 4) * 16, (ex + 4) * 16, (ey + 4) * 16, 22, 0xFFCBD5E1u); fb_line_aa((ex - 4) * 16, (ey + 4) * 16, (ex + 4) * 16, (ey - 4) * 16, 22, 0xFFCBD5E1u);
            }
        }
    }
    fb_reset_clip();
    if (L.body_h > 300 && (!SIDE_N || side_y(&L, SIDE_N - 1) + SIDE_ITEM_H + 8 <= L.body_y + L.body_h - 56)) {   /* SOMA_273_ARCHIVOS: ayuda discreta; SOMA_762: solo si cabe bajo la lista */
        ftx(L.x + 16, L.body_y + L.body_h - 52, 16, "Clic derecho para", 11, KC_FAINT, 0);
        ftx(L.x + 16, L.body_y + L.body_h - 36, 16, "crear, renombrar,", 11, KC_FAINT, 0);
        ftx(L.x + 16, L.body_y + L.body_h - 20, 16, "copiar o eliminar", 11, KC_FAINT, 0);
    }
    if (usage_h) {
        int32_t ux = L.x + 16, uw = L.side_w - 32, uy = L.body_y + L.body_h - usage_h + 6;
        uint32_t f = 0, b = 0, d = 0; vfs_get_stats(&f, &b, &d); (void)b; (void)d;
        char v[48]; v[0] = '\0'; ap_u(v, sizeof(v), f); ap(v, sizeof(v), " / "); ap_u(v, sizeof(v), FS_MAX_FILES);
        fm_usage(ux, uy, uw, "RamFS", v, f, FS_MAX_FILES, f * 10 > FS_MAX_FILES * 8 ? 0x00F59E0B : KC_ACC);
        v[0] = '\0';
        uint64_t tot = 0, fre = 0;
        if (fm_big_state == 1) { struct bigfs *fs = fm_big(); if (fs) { struct bigfs_info bi; bigfs_info(fs, &bi); uint64_t cb = bi.cluster_bytes ? bi.cluster_bytes : BIGFS_CLUSTER; tot = bi.total_clusters * cb; fre = bi.free_clusters * cb; ap_size(v, sizeof(v), fre); ap(v, sizeof(v), " libres"); } }
        else ap(v, sizeof(v), fm_big_state == 2 ? "sin formatear" : (fm_big_state == 3 ? "no disponible" : "--"));
        fm_usage(ux, uy + 34, uw, "BIGFS", v, tot ? (uint32_t)((tot - fre) >> 10) : 0, (uint32_t)(tot >> 10), 0x008B5CF6);
    }

    /* 3. lista / iconos */
    int32_t mx0 = L.main_x, mw = L.main_w;
    fb_fill_rect((uint32_t)mx0, (uint32_t)L.body_y, (uint32_t)mw, (uint32_t)L.body_h, KC_WIN);
    int bib = (fm_view == FV_CAT || (fm_view == FV_LIB && fm_filter_len) || fm_view == FV_BUSCA);   /* SOMA_767: la columna Ubicacion */
    if (fm_mode == 0) {
        fb_fill_rect((uint32_t)mx0, (uint32_t)L.hdr_y, (uint32_t)mw, FM_HDR, KC_WIN);
        fb_fill_rect((uint32_t)(mx0 + 10), (uint32_t)(L.hdr_y + FM_HDR - 1), (uint32_t)(mw - 20), 1, KC_LINE);
        int sn = (sort_mode <= FM_SORT_NAME_DESC), sz = (sort_mode == FM_SORT_SIZE_ASC || sort_mode == FM_SORT_SIZE_DESC);
        int stp = (sort_mode == FM_SORT_TYPE_ASC || sort_mode == FM_SORT_TYPE_DESC), sfe = (sort_mode == FM_SORT_DATE_ASC || sort_mode == FM_SORT_DATE_DESC);
        int asc = (sort_mode == FM_SORT_NAME_ASC || sort_mode == FM_SORT_SIZE_ASC || sort_mode == FM_SORT_TYPE_ASC || sort_mode == FM_SORT_DATE_ASC);
        const char *hn[4] = { "Nombre", bib ? "Ubicaci\xC3\xB3n" : "Tipo", "Modificado", "Tama\xC3\xB1o" };   /* SOMA_766_FECHAS */
        int32_t hx[4] = { mx0 + 44, L.col_type, L.col_fecha, L.col_size };
        int act[4] = { sn, stp && !bib, sfe, sz };
        for (int k = 0; k < 4; ++k) {
            if (k == 1 && !L.has_type) continue;
            if (k == 2 && !L.has_fecha) continue;
            ftx(hx[k], L.hdr_y, FM_HDR, hn[k], 12, act[k] ? KC_ACC : KC_DIM, act[k]);
            if (act[k]) { int32_t ax = hx[k] + ftw(hn[k], 12) + 12, ay = L.hdr_y + FM_HDR / 2; uint32_t c = 0xFF000000u | KC_ACC;
                if (asc) { fb_line_aa((ax - 4) * 16, (ay + 2) * 16, ax * 16, (ay - 2) * 16, 20, c); fb_line_aa(ax * 16, (ay - 2) * 16, (ax + 4) * 16, (ay + 2) * 16, 20, c); }
                else { fb_line_aa((ax - 4) * 16, (ay - 2) * 16, ax * 16, (ay + 2) * 16, 20, c); fb_line_aa(ax * 16, (ay + 2) * 16, (ax + 4) * 16, (ay - 2) * 16, 20, c); } }
        }
    }
    fb_set_clip(mx0, L.items_y, mw - 12, L.items_h);
    if (file_count == 0) {
        int32_t cy = L.items_y + L.items_h / 2 - 70;
        fm_icon2(mx0 + mw / 2 - 32, cy, 64, FC_OTR, 1, 0, 0);
        const char *a = "Esta carpeta est\xC3\xA1 vac\xC3\xAD" "a", *b = "Clic derecho para crear una carpeta o un archivo";
        if (fm_view == FV_BUSCA) { int busy = fm_busca_ocupada(); a = busy ? "Buscando..." : "No hay nada que se llame as\xC3\xAD"; b = busy ? "Los resultados aparecen seg\xC3\xBAn se encuentran" : "Prueba con otra palabra o busca desde una carpeta m\xC3\xA1s arriba"; }   /* SOMA_767 */
        if (fm_view == FV_BIG && fm_big_state == 2) { a = "El almac\303\251n BIGFS no est\303\241 formateado"; b = "En el terminal ejecuta:  big format yes"; }
        else if (fm_view == FV_BIG && fm_big_state == 3) { a = "BIGFS no disponible"; b = bigfs_strerror(fm_big_err); }
        else if (fm_filter_len) { a = "Sin resultados"; b = "Prueba con otro texto de b\303\272squeda"; }
        else if (!fm_real()) b = "No hay archivos de este tipo";
        else if (fm_sin_medio && unid_ruta(current_folder, 0) >= 0) { a = "Esta unidad no est\303\241 conectada"; b = "Conecta el pendrive y pulsa Recargar"; }   /* SOMA_951_USO_DIARIO */
        ftx(mx0 + (mw - ftw(a, 15)) / 2, cy + 78, 22, a, 15, KC_TXT, 1);
        ftx(mx0 + (mw - ftw(b, 12)) / 2, cy + 102, 18, b, 12, KC_DIM, 0);
    } else if (fm_mode == 0) {
        for (int r = 0; r < L.rows_vis + 2; ++r) {
            int idx = scroll_offset + r;
            if (idx >= file_count) break;
            int32_t ry = L.items_y + r * FM_ROW - fm_fino(); if (ry >= L.items_y + L.items_h) break;
            struct fm_item *it = &file_list[idx];
            int sel = (it->marca & 1) != 0, hov = (idx == fm_hover);   /* SOMA_763: todos los marcados */
            if (arr_aqui && FMI->arr_sobre == idx) { fb_fill_rounded_rect(mx0 + 8, ry + 1, mw - 28, FM_ROW - 2, 7, 0x00173A5E); fb_stroke_rrect_aa(mx0 + 8, ry + 1, mw - 28, FM_ROW - 2, 7, 0xFF38BDF8u); }   /* SOMA_764 */
            else if (sel) fb_fill_rounded_rect(mx0 + 8, ry + 1, mw - 28, FM_ROW - 2, 7, KC_SELBG);
            else if (hov) fb_fill_rounded_rect(mx0 + 8, ry + 1, mw - 28, FM_ROW - 2, 7, KC_HOVER);
            fm_icon2(mx0 + 16, ry + 5, 20, it->cat, it->is_dir, it->store == ST_VIRT, it->name);
            int32_t name_w = (L.has_type ? L.col_type : L.col_size) - (mx0 + 44) - 12;
            ftx_fit(mx0 + 44, ry, FM_ROW, it->name, 13, sel ? 0x00FFFFFF : KC_TXT, 0, name_w);
            if (L.has_type) {
                char tb[FM_PATH + 8]; tb[0] = '\0';
                if (bib) { if (it->store == ST_BIG) ap(tb, sizeof(tb), "BIGFS:"); char dir[FM_PATH]; fm_get_parent_folder(it->full_path, dir, sizeof(dir)); ap(tb, sizeof(tb), dir); }
                else if (it->is_dir) ap(tb, sizeof(tb), it->store == ST_VIRT ? "Categor\303\255a" : "Carpeta");
                else ap(tb, sizeof(tb), fm_kind(it));               /* SOMA_483_HZ_DATOS */
                ftx_fit(L.col_type, ry, FM_ROW, tb, 12, sel ? 0x00C8D7EA : KC_DIM, 0, L.col_fecha - L.col_type - 12);
            }
            if (L.has_fecha && it->fecha) {                       /* SOMA_766_FECHAS */
                char fb[32]; fmf_txt(it->fecha, fm_hoy_a, fm_hoy_m, fm_hoy_d, fb, sizeof fb);
                ftx_fit(L.col_fecha, ry, FM_ROW, fb, 12, sel ? 0x00C8D7EA : KC_DIM, 0, L.col_size - L.col_fecha - 12);
            }
            char sb[32]; sb[0] = '\0';
            if (it->is_dir) { if (it->store == ST_BIG) ap(sb, sizeof(sb), "--"); else { ap_u(sb, sizeof(sb), it->sub_count); ap(sb, sizeof(sb), it->sub_count == 1 ? " elemento" : " elementos"); } }
            else ap_size(sb, sizeof(sb), it->size);
            ftx(L.col_size, ry, FM_ROW, sb, 12, sel ? 0x00C8D7EA : KC_DIM, 0);
        }
    } else {
        for (int r = 0; r < L.rows_vis + 2; ++r) for (int c = 0; c < L.cols; ++c) {
            int idx = scroll_offset + r * L.cols + c;
            if (idx >= file_count) break;
            struct fm_item *it = &file_list[idx];
            int32_t tx0 = mx0 + 12 + c * FM_TILE_W, ty0 = L.items_y + r * FM_TILE_H - fm_fino(); if (ty0 >= L.items_y + L.items_h) break;
            int sel = (it->marca & 1) != 0, hov = (idx == fm_hover);   /* SOMA_763: todos los marcados */
            if (arr_aqui && FMI->arr_sobre == idx) { fb_fill_rounded_rect(tx0 + 3, ty0 + 2, FM_TILE_W - 6, FM_TILE_H - 4, 10, 0x00173A5E); fb_stroke_rrect_aa(tx0 + 3, ty0 + 2, FM_TILE_W - 6, FM_TILE_H - 4, 10, 0xFF38BDF8u); }   /* SOMA_764 */
            else if (sel) { fb_fill_rounded_rect(tx0 + 3, ty0 + 2, FM_TILE_W - 6, FM_TILE_H - 4, 10, KC_SELBG); fb_stroke_rrect_aa(tx0 + 3, ty0 + 2, FM_TILE_W - 6, FM_TILE_H - 4, 10, 0xFF2F6FB0u); }
            else if (hov) fb_fill_rounded_rect(tx0 + 3, ty0 + 2, FM_TILE_W - 6, FM_TILE_H - 4, 10, KC_HOVER);
            {
                const struct fm_gthumb *gt = fm_grid_thumb(it);
                if (gt) {                                  /* miniatura real con esquinas redondeadas */
                    int32_t ix = tx0 + (FM_TILE_W - gt->w) / 2, iy = ty0 + 10 + (48 - gt->h) / 2;
                    uint32_t cs[4 * 6 * 6]; int ok = fb_corners_save(ix, iy, gt->w, gt->h, 6, cs);
                    fb_blit(ix, iy, gt->px, gt->w, gt->h, FM_GT);
                    if (ok) fb_corners_restore(ix, iy, gt->w, gt->h, 6, cs);
                    fb_stroke_rrect_aa(ix, iy, gt->w, gt->h, 6, 0x40FFFFFFu);
                } else fm_icon2(tx0 + (FM_TILE_W - 48) / 2, ty0 + 10, 48, it->cat, it->is_dir, it->store == ST_VIRT, it->name);
            }
            int nw = ftw(it->name, 12), maxw = FM_TILE_W - 14;
            if (nw > maxw) ftx_fit(tx0 + 7, ty0 + 64, 20, it->name, 12, sel ? 0x00FFFFFF : KC_TXT, 0, maxw);
            else ftx(tx0 + (FM_TILE_W - nw) / 2, ty0 + 64, 20, it->name, 12, sel ? 0x00FFFFFF : KC_TXT, 0);
            char sb[32]; sb[0] = '\0';
            if (it->is_dir) { if (it->store != ST_BIG) { ap_u(sb, sizeof(sb), it->sub_count); ap(sb, sizeof(sb), " elem."); } }
            else ap_size(sb, sizeof(sb), it->size);
            if (sb[0]) ftx(tx0 + (FM_TILE_W - ftw(sb, 10)) / 2, ty0 + 82, 16, sb, 10, KC_FAINT, 0);
        }
    }
    if (arr_aqui && FMI->arr_aqui)                                /* SOMA_764_ARRASTRAR: caeria en la carpeta que se ve */
        fb_stroke_rrect_aa(L.main_x + 3, L.items_y + 1, L.sb_x - L.main_x - 4, L.items_h - 3, 8, 0xFF38BDF8u);
    if (FMI->banda) {                                             /* SOMA_763_SELECCION_MULTIPLE: el rectangulo */
        int32_t off = fm_first_row(&L) * (fm_mode == 1 ? FM_TILE_H : FM_ROW) + fm_fino();
        int32_t x0 = L.main_x + (FMI->bx0 < FMI->bx1 ? FMI->bx0 : FMI->bx1), x1 = L.main_x + (FMI->bx0 < FMI->bx1 ? FMI->bx1 : FMI->bx0);
        int32_t y0 = L.items_y - off + (FMI->by0 < FMI->by1 ? FMI->by0 : FMI->by1), y1 = L.items_y - off + (FMI->by0 < FMI->by1 ? FMI->by1 : FMI->by0);
        if (y0 < L.items_y) y0 = L.items_y;
        if (y1 > L.items_y + L.items_h) y1 = L.items_y + L.items_h;
        if (x1 - x0 >= 2 && y1 - y0 >= 2) {
            fb_fill_rect_alpha(x0, y0, x1 - x0, y1 - y0, 0x3038BDF8u);
            fb_stroke_rrect_aa(x0, y0, x1 - x0, y1 - y0, 2, 0xFF38BDF8u);
        }
    }
    fb_reset_clip();
    /* barra de desplazamiento */
    { int32_t ty, th; if (fm_sb_thumb(&L, &ty, &th)) fb_fill_rrect_aa(L.sb_x + 3, ty, 6, th, 3, fm_sb_drag ? 0xFF38BDF8u : 0xFF3A465Cu); }

    /* 4. detalles */
    if (L.det_w) fm_draw_details(&L);

    /* 5. barra de estado */
    fb_fill_rect(win_x, (uint32_t)L.st_y, win_w, FM_ST_H, KC_BAR);
    fb_fill_rect(win_x, (uint32_t)L.st_y, win_w, 1, KC_LINE);
    int32_t right = L.x + L.w - 10;
    if (undo_n > 0) {
        int32_t ux = fm_undo_x(&L);
        fb_fill_rounded_rect(ux, L.st_y + 3, 92, FM_ST_H - 6, 10, fm_hover_ui == FB_UNDO ? 0x00B45309 : 0x00402A10);
        ftx(ux + (92 - ftw("Deshacer", 12)) / 2, L.st_y + 3, FM_ST_H - 6, "Deshacer", 12, 0x00FDE68A, 1);
        right = ux - 10;
    }
    fb_set_clip(L.x, L.st_y, right - L.x, FM_ST_H);
    {
        char sb[200]; sb[0] = '\0'; uint32_t col = KC_DIM;
        if (fm_msg[0] && now < fm_msg_until) { str_copy(sb, fm_msg, sizeof(sb)); col = 0x00FDE68A; }
        else if (fm_view == FV_BUSCA && !fm_n_sel()) { fm_busca_estado(sb, sizeof(sb)); col = fm_busca_ocupada() ? 0x0067E8F9 : KC_TXT; }   /* SOMA_767 */
        else if (fm_search_active && fm_filter_len && fm_view == FV_RAM) { str_copy(sb, "Intro: buscar tambi\xC3\xA9n en las subcarpetas", sizeof(sb)); col = 0x0067E8F9; }
        else if (fm_hover_ui >= 0 && fm_hover_ui < FB_N) { str_copy(sb, fb_tip[fm_hover_ui], sizeof(sb)); col = KC_TXT; }
        else {
            ap_u(sb, sizeof(sb), (uint64_t)file_count); ap(sb, sizeof(sb), file_count == 1 ? " elemento" : " elementos");
            struct fm_item *it = fm_sel_item();
            int nsel = fm_n_sel();
            if (nsel > 1) {                                       /* SOMA_763_SELECCION_MULTIPLE */
                uint64_t tot = 0; for (int i = 0; i < file_count; ++i) if ((file_list[i].marca & 1) && !file_list[i].is_dir) tot += file_list[i].size;
                ap(sb, sizeof(sb), "   -   "); ap_u(sb, sizeof(sb), (uint64_t)nsel); ap(sb, sizeof(sb), " seleccionados");
                if (tot) { ap(sb, sizeof(sb), " ("); ap_size(sb, sizeof(sb), tot); ap(sb, sizeof(sb), ")"); }
                it = 0;
            }
            if (it) { ap(sb, sizeof(sb), "   -   "); ap(sb, sizeof(sb), it->name); if (!it->is_dir) { ap(sb, sizeof(sb), " ("); ap_size(sb, sizeof(sb), it->size); ap(sb, sizeof(sb), ")"); } }
            if (lib_truncated && (fm_view == FV_LIB || fm_view == FV_CAT)) ap(sb, sizeof(sb), "   (\303\255ndice limitado)");
        }
        ftx_fit(L.x + 14, L.st_y, FM_ST_H, sb, 12, col, 0, right - L.x - 20);
    }
    fb_reset_clip();

    /* 6. menu y dialogo */
    fmj_dibuja_tarjeta(&L);                                       /* SOMA_762_MOTOR_ARCHIVOS: progreso y pregunta */
    fm_draw_menu();
    if (modal_mode != FM_MODAL_NONE) fm_draw_modal(win_x, win_y, win_w, win_h, now);
    fmj_dibuja_pregunta(win_x, win_y, win_w, win_h);
}

/* ====================================================================
 * ACCIONES: ABRIR, CREAR, BORRAR, RENOMBRAR, ORGANIZAR
 * ==================================================================== */
static int fm_stage(const struct fm_item *it, char *out, uint32_t max) {
    if (it->store == ST_RAM) { str_copy(out, it->full_path, max); return 0; }
    if (it->size > 16u * 1024u * 1024u) { fm_say("Archivo demasiado grande para abrirlo (max 16 MiB)"); return -1; }   /* PARCHE 087 */
    char *buf = (char *)kmalloc((size_t)it->size + 1);
    if (!buf) { fm_say("Memoria insuficiente"); return -1; }
    int64_t r = fm_read_head(it->store, it->full_path, buf, (uint32_t)it->size);
    if (r < 0) { kfree(buf); fm_say("No se pudo leer el archivo"); return -1; }
    char dst[48]; str_copy(dst, "/tmp/fm_vista", sizeof(dst));
    const char *dot = 0;
    for (const char *s = it->name; *s; ++s) if (*s == '.') dot = s;
    if (dot && str_len(dot) <= 8) ap(dst, sizeof(dst), dot);
    int w = vfs_write(dst, buf, (uint32_t)r);
    kfree(buf);
    if (w < 0) { fm_say("No se pudo preparar la copia temporal"); return -1; }
    str_copy(out, dst, max);
    fm_say("Abierta una copia temporal (los cambios no vuelven a BIGFS)");
    return 0;
}

/* gui_open_imgview lo anade este parche a gui.c; si falta (otra version de gui.c) se usa el camino antiguo (codigo 2) */
extern void gui_open_imgview(const char *path) __attribute__((weak));
#define FM_ACT_EXT 5     /* la GUI ya ha abierto otra ventana: que repinte todo en vez de dibujar el explorador encima */

/* ---- SOMA_436_EJECUTAR: los programas en Python, C y JavaScript se ejecutan con doble clic (o Intro): se abren en el editor de
 * codigo y corren alli, con su salida en el panel Salida (y lo que pidan por teclado, tambien alli). Con el boton derecho: abrirlos
 * en el editor de codigo o en el Bloc de notas sin ejecutarlos. */
int coder_app_run_path(const char *path);
void gui_open_coder_file(const char *path);
void gui_open_compresor(const char *ruta);                                              /* SOMA_460_COMPRESOR */
void gui_compresor_extrae(const char *ruta, const char *dest);
void gui_compresor_comprime(const char *const *fuentes, int n, const char *salida, int directo);
static int fm_es_prog(const struct fm_item *it)
{
    return it && !it->is_dir && it->store != ST_VIRT && (fm_has_ext(it->name, "py") || fm_has_ext(it->name, "c") || fm_has_ext(it->name, "js"));
}
static int fm_stage(const struct fm_item *it, char *out, uint32_t max);
static int fm_abre_con(struct fm_item *it, int codigo)
{
    char p[FM_PATH];
    if (it->is_dir || fm_stage(it, p, sizeof(p)) < 0) return 0;
    if (codigo) gui_open_coder_file(p); else gui_open_notepad(p);
    return FM_ACT_EXT;
}
static int fm_ejecuta(struct fm_item *it)
{
    char p[FM_PATH];
    if (fm_stage(it, p, sizeof(p)) < 0) return 0;
    gui_open_coder_file(p);
    int r = coder_app_run_path(p);
    if (r == -1) fm_say("Ya hay un programa en marcha: p\303\241ralo en el editor de c\303\263digo (Esc o Parar) y vuelve a probar");
    else if (r < 0) fm_say("No se puede ejecutar ahora: el Terminal tiene una orden en marcha");
    return FM_ACT_EXT;
}
/* SOMA_460_COMPRESOR: Extraer aqui / en una carpeta / Comprimir: el trabajo lo hace la ventana del Compresor (con su progreso) */
static int fm_compresor(struct fm_item *it, int id)
{
    if (it->store != ST_RAM) { fm_say("El Compresor trabaja con Mi unidad, los USB y los archivos del sistema"); return 0; }
    if (id == FMI_ARC_AQUI || id == FMI_ARC_CARPETA) {
        char d[FM_PATH]; d[0] = '\0';
        if (id == FMI_ARC_AQUI) {
            str_copy(d, it->full_path, sizeof(d));
            uint32_t n = str_len(d); while (n && d[n - 1] != '/') n--;
            if (n > 1) d[n - 1] = '\0'; else d[0] = '\0';
            if (!d[0] || !arc_puede_escribir(d)) { fm_say("Aqu\303\255 no se puede escribir: usa Extraer en una carpeta (se crea en Mi unidad)"); return 0; }
        } else d[0] = '\0';                                      /* la decide el Compresor: <nombre> al lado (o en Mi unidad) */
        gui_compresor_extrae(it->full_path, d[0] ? d : 0);
        return FM_ACT_EXT;
    }
    const char *f[1] = { it->full_path };
    if (id == FMI_ARC_DLG) { gui_compresor_comprime(f, 1, 0, 0); return FM_ACT_EXT; }
    char s[FM_PATH + 8], t[FM_PATH + 8];
    str_copy(t, it->full_path, sizeof(t));
    { uint32_t n = str_len(t); while (n > 1 && t[n - 1] == '/') t[--n] = '\0'; }
    if (!arc_puede_escribir(t)) { str_copy(t, "/usuario/", sizeof(t)); ap(t, sizeof(t), it->name); }
    ap(t, sizeof(t), ".zip");
    arc_libre(t, s, sizeof(s));
    gui_compresor_comprime(f, 1, s, 1);
    return FM_ACT_EXT;
}
static int fm_open_item(struct fm_item *it, char *out_path, uint32_t max_out) {
    if (fm_es_prog(it)) return fm_ejecuta(it);                       /* SOMA_436_EJECUTAR */
    if (it->is_dir) {
        if (it->store == ST_VIRT) fm_goto(FV_CAT, 0, it->cat);
        else fm_goto(it->store == ST_BIG ? FV_BIG : FV_RAM, it->full_path, 0);
        return 0;
    }
    if (fm_has_ext(it->name, "spt") || fm_has_ext(it->name, "mid") || fm_has_ext(it->name, "midi") || fm_has_ext(it->name, "musicxml") || fm_has_ext(it->name, "abc")) {   /* SOMA_451_PARTITURAS: partituras y MIDI (SOMA_463: y ABC) */
        extern void gui_open_partitura(const char *ruta); gui_open_partitura(it->full_path); return FM_ACT_EXT;
    }
    if (fm_has_ext(it->name, "s3d") || fm_has_ext(it->name, "obj") || fm_has_ext(it->name, "stl")) {   /* SOMA_813_MODELADO_3D */
        extern void gui_open_modelado(const char *ruta); gui_open_modelado(it->full_path); return FM_ACT_EXT;
    }
    {   /* SOMA_372_MEGADRIVE: ROM de Mega Drive (.md .gen .smd; .bin solo con la cabecera SEGA) */
        int rom = 0;                                            /* .md tambien es Markdown: manda la cabecera */
        if ((fm_has_ext(it->name, "md") || fm_has_ext(it->name, "gen") || fm_has_ext(it->name, "smd") || fm_has_ext(it->name, "bin")) && it->size >= 0x200 && it->size <= (8u << 20)) {
            extern int md_cabecera_ok(const uint8_t *cab, uint32_t n, uint32_t tam);
            char cab[0x110]; int64_t r = fm_read_head(it->store, it->full_path, cab, sizeof cab);
            rom = (r >= 0x105 && md_cabecera_ok((const uint8_t *)cab, (uint32_t)r, (uint32_t)it->size)) || fm_has_ext(it->name, "gen");   /* SOMA_734: .gen siempre es de Mega Drive */
        }
        if (!rom && (fm_has_ext(it->name, "sms") || fm_has_ext(it->name, "gg") || fm_has_ext(it->name, "nes")) && it->size >= 0x2000 && it->size <= (4u << 20) + 528) rom = 1;   /* SOMA_378: Master System y Game Gear (SOMA_379: y NES) */
        if (!rom && (fm_has_ext(it->name, "sfc") || fm_has_ext(it->name, "smc")) && it->size >= 0x8000 && it->size <= (8u << 20)) rom = 1;   /* SOMA_380: Super Nintendo */
        if (!rom && fm_has_ext(it->name, "a26") && it->size >= 1024 && it->size <= (512u << 10)) rom = 1;   /* SOMA_694: Atari 2600 (690) */
        if (!rom && fm_has_ext(it->name, "neo") && it->size > 4096 && it->size <= (174u << 20)) rom = 1;      /* y Neo Geo (692); SOMA_1400: NG_ROM_MAX */
        if (rom) { extern void gui_open_megadrive(const char *rom); gui_open_megadrive(it->full_path); return FM_ACT_EXT; }
    }
    if (fm_has_ext(it->name, "conf") && it->size > 40 && it->size < 8192) {          /* SOMA_371_VPN: un .conf de WireGuard abre la VPN */
        char cab[8192]; int64_t r = fm_read_head(it->store, it->full_path, cab, (uint32_t)it->size);
        int wg = 0;
        if (r > 0) { cab[r] = 0; int i = 0, p = 0; for (const char *s = cab; *s; s++) { if (!i && s[0] == '[' && (s[1] == 'I' || s[1] == 'i') && (s[2] == 'n' || s[2] == 'N')) i = 1; if (!p && s[0] == '[' && (s[1] == 'P' || s[1] == 'p') && (s[2] == 'e' || s[2] == 'E')) p = 1; } wg = i && p; }
        for (int k = 0; k < (int)sizeof cab; k++) ((volatile char *)cab)[k] = 0;
        if (wg) {
            extern void gui_open_vpn_importa(const char *ruta, const char *nombre);
            char p[FM_PATH];
            if (fm_stage(it, p, sizeof(p)) < 0) return 0;
            gui_open_vpn_importa(p, it->name); return FM_ACT_EXT;
        }
    }
    switch (it->cat) {
    case FC_AUD:
    case FC_VID:
        /* SOMA_435_MEDIA: tambien desde /usuario (Videos, Descargas...) y desde los archivos del sistema, no solo del almacen BIGFS */
        if (!fm_has_ext(it->name, "avi") && !fm_has_ext(it->name, "wav")) { fm_say("SOMA Media reproduce v\303\255deo AVI (MJPEG + PCM) y audio WAV: este formato todav\303\255a no"); return 0; }
        gui_open_media(it->full_path);
        return FM_ACT_EXT;
    case FC_PRG: {
        char cmd[FM_PATH + 16], dummy[96]; dummy[0] = '\0';
        if (fm_has_ext(it->name, "soma")) {
            char p[48];
            if (fm_stage(it, p, sizeof(p)) < 0) return 0;
            str_copy(cmd, "app ", sizeof(cmd)); ap(cmd, sizeof(cmd), p);
            dispatch_command(cmd, dummy, sizeof(dummy));
            return 0;
        }
        if (it->store == ST_BIG) {
            str_copy(cmd, "exec /big", sizeof(cmd)); ap(cmd, sizeof(cmd), it->full_path);
            dispatch_command(cmd, dummy, sizeof(dummy));
            fm_say(dummy[0] ? dummy : "Programa ejecutado");
        } else fm_say("Solo se pueden ejecutar desde aqu\303\255 los .soma y los ELF de BIGFS");
        return 0;
    }
    case FC_ZIP:                                                    /* SOMA_460_COMPRESOR: con el Compresor */
        if (it->store != ST_RAM) { fm_say("El Compresor abre los comprimidos de Mi unidad, de los USB y del sistema"); return 0; }
        gui_open_compresor(it->full_path);
        return FM_ACT_EXT;
    default:
        break;
    }
    if (fm_has_ext(it->name, "docx") || fm_has_ext(it->name, "odt") || fm_has_ext(it->name, "sdoc") || fm_has_ext(it->name, "dotx") || fm_has_ext(it->name, "ott")) {
        gui_open_documento(it->full_path); return FM_ACT_EXT;                                                       /* SOMA_368_DOCUMENTOS */
    }
    if (fm_has_ext(it->name, "xlsx") || fm_has_ext(it->name, "xlsm") || fm_has_ext(it->name, "ods") || fm_has_ext(it->name, "csv") || fm_has_ext(it->name, "tsv") || fm_has_ext(it->name, "hoja")) {
        gui_open_hoja(it->full_path); return FM_ACT_EXT;                                                             /* SOMA_359_HOJA_VENTANA */
    }
    char p[FM_PATH];
    if (fm_stage(it, p, sizeof(p)) < 0) return 0;
    if (it->cat == FC_IMG) {
        if (gui_open_imgview) { gui_open_imgview(p); return FM_ACT_EXT; }
        str_copy(out_path, p, max_out);
        return 2;
    }
    if (it->cat == FC_WEB && (fm_has_ext(it->name, "html") || fm_has_ext(it->name, "htm"))) { gui_open_browser(p); return FM_ACT_EXT; }
    if (fm_has_ext(it->name, "tex") || fm_has_ext(it->name, "latex")) { gui_open_layout_file(p); return FM_ACT_EXT; }   /* PARCHE 084 */
    if (fm_has_ext(it->name, "pdf")) { gui_open_pdf(p); return FM_ACT_EXT; }                                          /* PARCHE 088 */
    gui_open_notepad(p);
    return FM_ACT_EXT;
}

/* SOMA_771_ESCRITORIO: abrir un archivo como con doble clic en Archivos (desde el escritorio). 2 = la imagen va en out */
int fm_abre_ruta(const char *ruta, char *out, uint32_t max)
{
    static struct fm_item it;
    fm_iboot();
    uint8_t *z = (uint8_t *)&it; for (uint32_t i = 0; i < sizeof it; ++i) z[i] = 0;
    str_copy(it.full_path, ruta, sizeof it.full_path);
    str_copy(it.name, fm_base(ruta), sizeof it.name);
    uint64_t t = 0; int d = 0;
    int64_t v = vfs_size(ruta);
    if (v >= 0) t = (uint64_t)v; else if (unid_tam(ruta, &t, &d)) return 0;
    if (d) return 0;
    it.size = t; it.store = ST_RAM; it.cat = (uint8_t)fm_cat_of(it.name);
    if (out && max) out[0] = 0;
    return fm_open_item(&it, out, max);
}

static void fm_select_name(const char *name) {
    int i = fm_find_item_index(name);
    if (i >= 0) fm_set_sel(i); else fm_update_preview(-1);
}

/* SOMA_273_ARCHIVOS: nombre sugerido y unico ("Nueva carpeta", "Nueva carpeta 2"...), seleccionado para sustituirlo al teclear */
static void fm_ed_load(struct fm_ed *e) { e->t = modal_input; e->cap = sizeof(modal_input); e->len = modal_input_len; e->caret = modal_caret; e->s0 = modal_s0; e->s1 = modal_s1; }
static void fm_ed_store(const struct fm_ed *e) { modal_input_len = e->len; modal_caret = e->caret; modal_s0 = e->s0; modal_s1 = e->s1; }
static void fm_default_name(int folder) {
    char nm[64];
    for (int n = 1; n < 100; ++n) {
        nm[0] = '\0';
        ap(nm, sizeof(nm), folder ? "Nueva carpeta" : "Nuevo archivo");
        if (n > 1) { ap(nm, sizeof(nm), " "); ap_u(nm, sizeof(nm), (uint64_t)n); }
        if (!folder) ap(nm, sizeof(nm), ".txt");
        if (fm_find_item_index(nm) < 0) break;
    }
    struct fm_ed e; fm_ed_set(&e, modal_input, sizeof(modal_input), nm); fm_ed_select_base(&e, folder); fm_ed_store(&e);
    modal_err[0] = '\0';
}
static void fm_new_item(int folder) {
    if (!(fm_view == FV_RAM || fm_view == FV_BIG)) { fm_say("Abre una carpeta real (p. ej. Workspace) para crear elementos"); return; }
    modal_mode = folder ? FM_MODAL_NEW_FOLDER : FM_MODAL_NEW_FILE;
    fm_default_name(folder);
}

static void fm_ask_delete(void) {
    struct fm_item *it = fm_sel_item();
    int nsel = fm_n_sel();
    if (nsel > 1) {                                               /* SOMA_763_SELECCION_MULTIPLE: todos los seleccionados */
        int virt = 0, fuera = 0;
        modal_target[0] = 0;
        ap_u(modal_target, sizeof(modal_target), (uint64_t)nsel); ap(modal_target, sizeof(modal_target), " elementos: ");
        for (int i = 0, k = 0; i < file_count; ++i) if (file_list[i].marca & 1) {
            if (file_list[i].store == ST_VIRT) virt = 1;
            if (file_list[i].store != ST_RAM || !pap_admite(file_list[i].full_path)) fuera = 1;
            if (k++ < 4) { if (k > 1) ap(modal_target, sizeof(modal_target), ", "); ap(modal_target, sizeof(modal_target), file_list[i].name); }
            else if (k == 5) ap(modal_target, sizeof(modal_target), "...");
        }
        if (virt) { fm_say("Las categor\303\255as de la Biblioteca no se pueden borrar"); return; }
        fm_del_siempre = (keyboard_last_mods() & 2) || keyboard_shift_held() || fuera;
        modal_mode = FM_MODAL_DELETE_CONFIRM;
        return;
    }
    if (!it) return;
    fm_del_siempre = (keyboard_last_mods() & 2) || keyboard_shift_held() || !pap_admite(it->full_path);
    if (it->store == ST_VIRT) { fm_say("Las categor\303\255as de la Biblioteca no se pueden borrar"); return; }
    modal_mode = FM_MODAL_DELETE_CONFIRM;
    if (it->store == ST_BIG) { str_copy(modal_target, "BIGFS:", sizeof(modal_target)); ap(modal_target, sizeof(modal_target), it->full_path); }
    else str_copy(modal_target, it->full_path, sizeof(modal_target));
}
static void fm_ask_lote(void);
static int fm_renombra_ruta(int store, int es_dir, const char *de, const char *a);
static void fm_ask_rename(void) {
    if (fm_n_sel() > 1) { fm_ask_lote(); return; }                  /* SOMA_769_RENOMBRAR_LOTE: varios a la vez */
    struct fm_item *it = fm_sel_item();
    if (!it) return;
    if (it->store == ST_VIRT) { fm_say("Las categor\303\255as de la Biblioteca no se pueden renombrar"); return; }
    modal_mode = FM_MODAL_RENAME;
    { struct fm_ed e; fm_ed_set(&e, modal_input, sizeof(modal_input), it->name); fm_ed_select_base(&e, it->is_dir); fm_ed_store(&e); modal_err[0] = '\0'; }
    str_copy(modal_target, it->full_path, sizeof(modal_target));
}
static void fm_ask_organize(void) {
    if (!(fm_view == FV_RAM || fm_view == FV_BIG)) { fm_say("Abre una carpeta real (p. ej. Workspace) y pulsa Organizar"); return; }
    if (fm_view == FV_RAM && fm_is_sysdir(current_folder)) { fm_say("Es una carpeta del sistema: no se organiza"); return; }
    modal_mode = FM_MODAL_ORGANIZE;
    modal_target[0] = '\0';
    if (fm_view == FV_BIG) ap(modal_target, sizeof(modal_target), "BIGFS:");
    ap(modal_target, sizeof(modal_target), current_folder);
}

static void fm_undo_push(int store, const char *from, const char *to) {
    if (undo_n >= UNDO_MAX) return;
    str_copy(undo_log[undo_n].from, from, FM_PATH);
    str_copy(undo_log[undo_n].to, to, FM_PATH);
    undo_log[undo_n].store = (uint8_t)store;
    undo_n++;
}

static void fm_organize(void) {
    int store = (fm_view == FV_BIG) ? ST_BIG : ST_RAM;
    int moved = 0, skipped = 0, failed = 0, limit = 0;
    undo_n = 0;
    if (store == ST_RAM) {
        uint32_t cl = str_len(current_folder);
        int root = str_eq(current_folder, "/");
        const char *p = fm_ram_list_begin();
        char fn[80];
        static char names[4096]; uint32_t np = 0;
        while (p && fm_ram_next(&p, fn, sizeof(fn))) {
            const char *rel = 0;
            if (root) { if (fn[0] == '/') rel = fn + 1; }
            else if (str_starts_with(fn, current_folder) && fn[cl] == '/') rel = fn + cl + 1;
            if (!rel || !*rel) continue;
            int deep = 0; for (const char *s = rel; *s; ++s) if (*s == '/') { deep = 1; break; }
            if (deep) continue;
            uint32_t l = str_len(fn);
            if (np + l + 2 < sizeof(names)) { for (uint32_t i = 0; i <= l; ++i) names[np++] = fn[i]; }
        }
        for (uint32_t o = 0; o < np; ) {
            const char *src = names + o;
            o += str_len(src) + 1;
            const char *nm = fm_base(src);
            if (fm_is_protected(nm)) { skipped++; continue; }
            int cat = fm_cat_of(nm);
            if (str_eq(fm_base(current_folder), cat_name[cat])) continue;
            char dir[FM_PATH], dst[FM_PATH];
            fm_build_path(current_folder, cat_name[cat], dir, sizeof(dir));
            fm_build_path(dir, nm, dst, sizeof(dst));
            if (undo_n >= UNDO_MAX) { limit = 1; break; }
            if (fm_move_ram(src, dst) == 0) { fm_undo_push(ST_RAM, src, dst); moved++; } else failed++;
        }
    } else {
        struct bigfs *fs = fm_big();
        uint32_t dir;
        if (fs && bigfs_lookup(fs, current_folder, &dir) == (int)BIGFS_T_DIR) {
            static char names[4096]; uint32_t np = 0;
            uint32_t cur = 0; struct bigfs_stat st;
            while (bigfs_readdir(fs, dir, &cur, &st) == 1) {
                if (st.type != BIGFS_T_FILE) continue;
                uint32_t l = str_len(st.name);
                if (np + l + 2 < sizeof(names)) { for (uint32_t i = 0; i <= l; ++i) names[np++] = st.name[i]; }
            }
            for (uint32_t o = 0; o < np; ) {
                const char *nm = names + o;
                o += str_len(nm) + 1;
                if (fm_is_protected(nm)) { skipped++; continue; }
                int cat = fm_cat_of(nm);
                if (str_eq(fm_base(current_folder), cat_name[cat])) continue;
                char cdir[FM_PATH], src[FM_PATH], dst[FM_PATH];
                fm_build_path(current_folder, cat_name[cat], cdir, sizeof(cdir));
                fm_build_path(current_folder, nm, src, sizeof(src));
                fm_build_path(cdir, nm, dst, sizeof(dst));
                if (undo_n >= UNDO_MAX) { limit = 1; break; }
                int mr = bigfs_mkdir(fs, cdir);
                if (mr != 0 && mr != BIGFS_E_EXIST) { failed++; continue; }
                if (bigfs_rename(fs, src, dst) == 0) { fm_undo_push(ST_BIG, src, dst); moved++; } else failed++;
            }
        } else failed++;
    }
    lib_dirty = 1;
    fm_reload();
    char m[112]; m[0] = '\0';
    ap(m, sizeof(m), "Organizado: "); ap_u(m, sizeof(m), (uint64_t)moved); ap(m, sizeof(m), " movidos");
    if (skipped) { ap(m, sizeof(m), ", "); ap_u(m, sizeof(m), (uint64_t)skipped); ap(m, sizeof(m), " protegidos"); }
    if (failed)  { ap(m, sizeof(m), ", "); ap_u(m, sizeof(m), (uint64_t)failed); ap(m, sizeof(m), " con error"); }
    if (limit)   ap(m, sizeof(m), " (pulsa Organizar otra vez para seguir)");
    fm_say(m);
}

static void fm_undo(void) {
    int ok = 0, bad = 0;
    for (int i = undo_n - 1; i >= 0; --i) {
        int st769 = undo_log[i].store & 0x7F, dir769 = (undo_log[i].store & 0x80) != 0;   /* SOMA_769: 0x80 = una carpeta renombrada */
        if ((dir769 ? fm_renombra_ruta(st769, 1, undo_log[i].to, undo_log[i].from) : fm_move(st769, undo_log[i].to, undo_log[i].from)) == 0) ok++; else bad++;
        if (undo_log[i].store == ST_BIG) {      /* quitar la carpeta de categoria si ha quedado vacia */
            char dir[FM_PATH]; fm_get_parent_folder(undo_log[i].to, dir, sizeof(dir));
            for (int c = 0; c < FM_NCAT; ++c)
                if (str_eq(fm_base(dir), cat_name[c])) { struct bigfs *fs = fm_big(); if (fs) bigfs_rmdir(fs, dir); break; }
        }
    }
    undo_n = 0;
    lib_dirty = 1;
    fm_reload();
    char m[96]; m[0] = '\0';
    ap(m, sizeof(m), "Deshecho: "); ap_u(m, sizeof(m), (uint64_t)ok); ap(m, sizeof(m), " archivos devueltos");
    if (bad) { ap(m, sizeof(m), ", "); ap_u(m, sizeof(m), (uint64_t)bad); ap(m, sizeof(m), " con error"); }
    fm_say(m);
}

static int fm_valid_name(const char *n) { return fm_ed_name_ok(n); }      /* SOMA_273_ARCHIVOS: tambien sin : * ? " < > | \\ ni punto o espacio al final */

#include "fm_lote.inc"        /* SOMA_769_RENOMBRAR_LOTE: renombrar varios a la vez */

static void fm_modal_confirm(void) {
    enum fm_modal_mode mode = modal_mode;
    modal_mode = FM_MODAL_NONE;
    if (mode == FM_MODAL_ORGANIZE) { fm_organize(); return; }
    if (mode == FM_MODAL_ABRIR_CON) { fm_abrir_con_hazlo(); return; }   /* SOMA_768_ARCHIVOS_AUDITORIA */
    if (mode == FM_MODAL_LOTE) { fm_lote_hazlo(); return; }            /* SOMA_769_RENOMBRAR_LOTE */

    if (mode == FM_MODAL_NEW_FILE || mode == FM_MODAL_NEW_FOLDER) {
        if (!fm_valid_name(modal_input)) { modal_mode = mode; str_copy(modal_err, "Nombre no v\xC3\xA1lido: no puede estar vac\xC3\xADo ni llevar / \\ : * ? \" < > |", sizeof(modal_err)); return; }
        if (fm_find_item_index(modal_input) >= 0) { modal_mode = mode; str_copy(modal_err, "Ya existe algo con ese nombre en esta carpeta", sizeof(modal_err)); return; }
        char full[FM_PATH];
        fm_build_path(current_folder, modal_input, full, sizeof(full));
        int ok = 0;
        if (fm_view == FV_BIG) {
            struct bigfs *fs = fm_big();
            if (fs) {
                if (mode == FM_MODAL_NEW_FILE) { uint32_t ino; ok = (bigfs_create(fs, full, &ino) == 0); }
                else ok = (bigfs_mkdir(fs, full) == 0);
            }
        } else if (!fm_puede(full)) {                                                     /* SOMA_268_ACCESO */
            return;
        } else if (fm_es_unid(full)) {
            ok = (mode == FM_MODAL_NEW_FILE) ? (vfs_write(full, "", 0) >= 0) : (vfs_unid_mkdir(full) == 0);
        } else {
            if (str_len(full) >= FS_NAME_MAX - 5) { fm_say("Ruta demasiado larga para RamFS"); return; }
            if (mode == FM_MODAL_NEW_FILE) ok = (vfs_write(full, "", 0) >= 0);
            else { char marker[FM_PATH]; fm_build_path(full, ".dir", marker, sizeof(marker)); ok = (vfs_write(marker, "", 0) >= 0); }
        }
        if (!ok) fm_say("No se pudo crear (sin espacio o sin permisos)");
        else fm_say(mode == FM_MODAL_NEW_FOLDER ? "Carpeta creada" : "Archivo creado");
        lib_dirty = 1; fm_reload();
        fm_select_name(modal_input);
        return;
    }

    if (mode == FM_MODAL_RENAME) {
        struct fm_item *it = fm_sel_item();
        if (!it) return;
        if (str_eq(modal_input, it->name)) return;                                         /* SOMA_273_ARCHIVOS: sin cambios */
        if (!fm_valid_name(modal_input)) { modal_mode = mode; str_copy(modal_err, "Nombre no v\xC3\xA1lido: no puede estar vac\xC3\xADo ni llevar / \\ : * ? \" < > |", sizeof(modal_err)); return; }
        if (fm_find_item_index(modal_input) >= 0) { modal_mode = mode; str_copy(modal_err, "Ya existe algo con ese nombre en esta carpeta", sizeof(modal_err)); return; }
        char parent[FM_PATH], nf[FM_PATH];
        fm_get_parent_folder(it->full_path, parent, sizeof(parent));
        fm_build_path(parent, modal_input, nf, sizeof(nf));
        int rc = fm_renombra_item(it, nf);                             /* SOMA_769: el mismo camino que en lote */
        if (rc == -5) return;                                           /* SOMA_268_ACCESO: ya lo ha dicho */
        if (rc != 0) fm_say("No se pudo renombrar (el nombre ya existe o es demasiado largo)");
        else fm_say("Renombrado");
        lib_dirty = 1; fm_reload();
        fm_select_name(modal_input);
        return;
    }

    if (mode == FM_MODAL_DELETE_CONFIRM && fm_n_sel() > 1) {       /* SOMA_763_SELECCION_MULTIPLE: todos */
        int ok = 0, mal = 0, pap = 0;
        for (int i = 0; i < file_count; ++i) {
            struct fm_item *e = &file_list[i];
            if (!(e->marca & 1) || e->store == ST_VIRT) continue;
            if (fm_a_papelera(e)) { char m[200]; if (pap_mueve(e->full_path, m, sizeof m) == 0) { ok++; pap++; } else mal++; continue; }
            fm_delete_item(e->store, e->full_path, e->is_dir);
            if (fm_sigue(e)) mal++; else ok++;
        }
        lib_dirty = 1; fm_reload();
        char m[120]; m[0] = 0;
        ap_u(m, sizeof m, (uint64_t)ok); ap(m, sizeof m, pap == ok && ok ? (ok == 1 ? " elemento movido a la Papelera" : " elementos movidos a la Papelera")
                                                                     : (ok == 1 ? " elemento eliminado" : " elementos eliminados"));
        if (mal) { ap(m, sizeof m, "; "); ap_u(m, sizeof m, (uint64_t)mal); ap(m, sizeof m, " no se pudieron eliminar"); }
        fm_say(m);
        return;
    }
    if (mode == FM_MODAL_DELETE_CONFIRM) {
        struct fm_item *it = fm_sel_item();
        if (it) {
            if (fm_a_papelera(it)) {                                                   /* SOMA_603_PAPELERA */
                char m[200]; int r = pap_mueve(it->full_path, m, sizeof m);
                lib_dirty = 1; fm_reload(); fm_say(r == 0 ? "Movido a la Papelera (se puede recuperar)" : m);
                return;
            }
            fm_delete_item(it->store, it->full_path, it->is_dir);
            lib_dirty = 1; fm_reload();
            fm_say("Eliminado para siempre");
        }
    }
}

/* ====================================================================
 * RATON Y TECLADO
 * ==================================================================== */
static void fm_sort_click(int col) {
    if (col == 0) sort_mode = (sort_mode == FM_SORT_NAME_ASC) ? FM_SORT_NAME_DESC : FM_SORT_NAME_ASC;
    else if (col == 1) sort_mode = (sort_mode == FM_SORT_TYPE_ASC) ? FM_SORT_TYPE_DESC : FM_SORT_TYPE_ASC;
    else if (col == 3) sort_mode = (sort_mode == FM_SORT_DATE_DESC) ? FM_SORT_DATE_ASC : FM_SORT_DATE_DESC;   /* SOMA_766: lo nuevo primero */
    else sort_mode = (sort_mode == FM_SORT_SIZE_ASC) ? FM_SORT_SIZE_DESC : FM_SORT_SIZE_ASC;
    fm_sort_list();
    selected_idx = -1; preview_text[0] = '\0'; preview_extra[0] = '\0';
}
static void fm_toggle_view(void) { fm_mode = !fm_mode; fm_reveal = 1; }

static int fm_menu_exec(int id, char *out_path, uint32_t max_out) {
    struct fm_item *it = fm_sel_item();
    switch (id) {
    case FMI_OPEN: if (it) return fm_open_item(it, out_path, max_out); break;
    case FMI_CODE: case FMI_NOTE: if (it) return fm_abre_con(it, id == FMI_CODE); break;   /* SOMA_436_EJECUTAR */
    case FMI_ARC_AQUI: case FMI_ARC_CARPETA: case FMI_ARC_ZIP: case FMI_ARC_DLG: if (it) return fm_compresor(it, id); break;   /* SOMA_460_COMPRESOR */
    case FMI_CUT: fm_clip_op(1); break;
    case FMI_COPY: fm_clip_op(0); break;
    case FMI_PASTE: fm_clip_op(2); break;
    case FMI_REN: fm_ask_rename(); break;
    case FMI_DEL: fm_ask_delete(); break;
    case FMI_RECUPERA: { struct fm_item *it = fm_sel_item(); if (it) { char m[200]; pap_recupera(it->full_path, m, sizeof m); lib_dirty = 1; fm_reload(); fm_say(m); } break; }   /* SOMA_603 */
    case FMI_VACIA: { char m[200]; pap_vacia(m, sizeof m); lib_dirty = 1; fm_reload(); fm_say(m); break; }                                                                     /* SOMA_603 */
    case FMI_NFOL: fm_new_item(1); break;
    case FMI_NFIL: fm_new_item(0); break;
    case FMI_ORG: fm_ask_organize(); break;
    case FMI_REF: fm_refresh(); break;
    case FMI_VIEW: fm_toggle_view(); break;
    case FMI_ACON: if (it && it->is_dir) fm_tab_nueva(it->full_path); else fm_ask_abrir_con(); break;   /* SOMA_768 (770: una carpeta, en una pestana) */
    case FMI_PESTANA: fm_tab_nueva(current_folder); break;        /* SOMA_770_PESTANAS */
    case FMI_OCULTOS: fm_ocultos_cambia(); break;
    case FMI_EXPULSA: fm_expulsa(current_folder); break;
    case FMI_FAV: { char r[FM_PATH]; str_copy(r, fm_ctx_kind ? current_folder : (it ? it->full_path : ""), sizeof r); if (r[0]) fm_fav_cambia(r); } break;
    case FMI_UBICA:                                                /* SOMA_767_BUSCAR */
        if (it) {
            char p[FM_PATH + 8], nom[256]; p[0] = 0;
            if (it->store == ST_BIG) ap(p, sizeof(p), "/big");
            char d[FM_PATH]; fm_get_parent_folder(it->full_path, d, sizeof(d)); ap(p, sizeof(p), d);
            str_copy(nom, it->name, sizeof(nom));
            fm_abre_carpeta(p);
            fm_select_name(nom);
        }
        break;
    case FMI_PATH:
        if (it && clip_set_text) {
            char p[FM_PATH + 8]; p[0] = '\0';
            if (it->store == ST_BIG) ap(p, sizeof(p), "/big");
            ap(p, sizeof(p), it->full_path);
            clip_set_text(p, str_len(p)); fm_say("Ruta copiada al portapapeles");
        }
        break;
    default: break;
    }
    return 0;
}

int fm_handle_click(int32_t mx, int32_t my, uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h, char *out_path, uint32_t max_out) {
    ++fm_ver;                                                     /* SOMA_551_ARCHIVOS_QUIETOS */
    struct fl L; fl_make(&L, win_x, win_y, win_w, win_h);
    fm_hist_sync();
    fm_clamp_scroll(&L);
    fm_mx = mx; fm_my = my;
    if (fm_swallow) { fm_swallow = 0; return 0; }
    if (fmj_click(&L, mx, my, win_x, win_y, win_w, win_h)) return 0;   /* SOMA_762_MOTOR_ARCHIVOS */

    if (modal_mode != FM_MODAL_NONE) {
        uint32_t bx, by, mw, mh; fm_modal_rect(win_x, win_y, win_w, win_h, &bx, &by, &mw, &mh);
        if (modal_mode == FM_MODAL_LOTE && fm_lote_click(bx, by, mw, mx, my)) return 0;        /* SOMA_769_RENOMBRAR_LOTE */
        if (modal_mode == FM_MODAL_ABRIR_CON && mx >= (int32_t)bx && mx < (int32_t)(bx + mw)) {   /* SOMA_768: una fila; doble clic abre */
            int f = fm_ac_fila(by, my);
            if (f >= 0) {
                uint64_t t768 = timer_get_uptime_ms(); int doble = f == fm_ac_sel && t768 - last_click_time < 450;
                fm_ac_sel = f; last_click_time = t768;
                if (doble) fm_modal_confirm();
                return 0;
            }
        }
        if (point_in_rect(mx, my, bx + mw - 210, by + mh - 50, 96, 32)) { fm_modal_confirm(); return 0; }
        if (point_in_rect(mx, my, bx + mw - 106, by + mh - 50, 86, 32)) { modal_mode = FM_MODAL_NONE; return 0; }
        return 0;
    }
    if (fm_ctx_open) {
        int i = fm_menu_hit(mx, my), inside = fm_menu_inside(mx, my);
        int n; const struct fm_mi *m = fm_menu(&n);
        if (inside && (i < 0 || !fm_menu_enabled(m[i].id))) return 0;
        fm_ctx_open = 0; fm_ctx_hover = -1;
        if (i >= 0) return fm_menu_exec(m[i].id, out_path, max_out);
        return 0;
    }
    if (fm_tab_click(&L, mx, my)) return 0;                       /* SOMA_770_PESTANAS */

    int tb = fm_tb_hit(&L, mx, my);
    if (tb != FB_SRCH && my >= L.y && my < L.y + FM_TB_H) fm_search_active = 0;
    if (tb >= 0 && tb < FB_N) {
        if (!fm_btn_enabled(tb)) return 0;
        switch (tb) {
        case FB_BACK: if (fm_view == FV_BUSCA) fm_busca_sal(); else fm_hist_go(-1); break;
        case FB_FWD: fm_hist_go(1); break;
        case FB_UP: if (fm_view == FV_BUSCA) fm_busca_sal(); else fm_go_up(); break;
        case FB_LIST: fm_mode = 0; fm_reveal = 1; break;
        case FB_GRID: fm_mode = 1; fm_reveal = 1; break;
        case FB_NFOL: fm_new_item(1); break;
        case FB_NFIL: fm_new_item(0); break;
        case FB_ORG: fm_ask_organize(); break;
        case FB_REF: fm_refresh(); break;
        default: break;
        }
        return 0;
    }
    if (tb == FB_SRCH) {
        if (fm_filter_len && mx >= L.srch_x + L.srch_w - 26) { fm_filter[0] = '\0'; fm_filter_len = 0; fm_search_active = 0; fm_reload(); }
        else fm_search_active = 1;
        return 0;
    }
    if (tb == FB_CRUMB) {
        fm_build_crumbs(&L);
        for (int i = cr_first; i < ncr; ++i) if (mx >= crumbs[i].x && mx < crumbs[i].x + crumbs[i].w) { fm_crumb_go(i); return 0; }
        return 0;
    }
    if (my < L.body_y) return 0;
    fm_search_active = 0;

    int sh = side_hit(&L, mx, my);
    if (sh >= 0 && side_rows[sh].extra && mx >= L.x + L.side_w - 34) {   /* SOMA_768: expulsar o quitar de favoritos */
        char r[FM_PATH]; str_copy(r, side_rows[sh].path, sizeof r);
        if (side_rows[sh].extra == 2) fm_expulsa(r); else fm_fav_cambia(r);
        return 0;
    }
    if (sh >= 0) {
        const struct side_row *s = &side_rows[sh];
        if (s->kind == 1) fm_goto(FV_RAM, s->path, 0);
        return 0;
    }
    if (mx < L.x + L.side_w) return 0;

    int dh = fm_det_hit(&L, mx, my);
    if (dh >= 0) {
        struct fm_item *sel = fm_sel_item();
        if (dh == FB_OPEN && sel) return fm_open_item(sel, out_path, max_out);
        if (dh == FB_REN) fm_ask_rename();
        if (dh == FB_DEL) fm_ask_delete();
        return 0;
    }
    if (undo_n > 0 && my >= L.st_y && mx >= fm_undo_x(&L) && mx < fm_undo_x(&L) + 92) { fm_undo(); return 0; }
    if (L.det_w && mx >= L.det_x) return 0;

    /* cabecera de columnas */
    if (fm_mode == 0 && my >= L.hdr_y && my < L.hdr_y + FM_HDR && mx >= L.main_x && mx < L.sb_x) {
        if (mx >= L.col_size) fm_sort_click(2);
        else if (L.has_fecha && mx >= L.col_fecha) fm_sort_click(3);                   /* SOMA_766_FECHAS */
        else if (L.has_type && mx >= L.col_type) fm_sort_click(1);
        else fm_sort_click(0);
        return 0;
    }
    /* barra de desplazamiento */
    if (mx >= L.sb_x - 2 && mx < L.main_x + L.main_w && my >= L.items_y && my < L.items_y + L.items_h) {
        int32_t ty, th;
        if (fm_sb_thumb(&L, &ty, &th)) {
            if (my >= ty && my < ty + th) { fm_sb_drag = 1; fm_sb_grab = my - ty; }
            else { int r = fm_first_row(&L) + (my < ty ? -L.rows_vis : L.rows_vis); scroll_offset = (r < 0 ? 0 : r) * L.cols; }
        }
        return 0;
    }
    /* elementos (SOMA_763_SELECCION_MULTIPLE: Ctrl y Mayus; en un hueco empieza el rectangulo de seleccion) */
    if (my >= L.items_y && my < L.items_y + L.items_h && mx >= L.main_x && mx < L.sb_x) {
        int idx = fm_item_at(&L, mx, my), ctrl = keyboard_ctrl_held(), shift = keyboard_shift_held();
        FMI->colapsa = -1;
        FMI->pulsa = idx >= 0 && file_list[idx].store != ST_VIRT ? idx : -1;      /* SOMA_764: si se mueve con el boton pulsado, se arrastra */
        FMI->pulsa_x = mx; FMI->pulsa_y = my;
        if (idx < 0) {
            struct fms s = fm_fms();
            if (!ctrl && !shift && s.m) { fms_nada(&s); fm_foco(-1); }
            for (int i = 0; i < file_count; ++i) file_list[i].marca = (uint8_t)((file_list[i].marca & 1) ? 3 : 0);
            int rh = fm_mode == 1 ? FM_TILE_H : FM_ROW;
            FMI->banda = 1; FMI->banda_ctrl = ctrl || shift; FMI->banda_t = 0;
            FMI->bx0 = FMI->bx1 = mx - L.main_x;
            FMI->by0 = FMI->by1 = my - L.items_y + fm_first_row(&L) * rh + fm_fino();
            return 0;
        }
        uint64_t now = timer_get_uptime_ms();
        if (!ctrl && !shift && selected_idx == idx && (now - last_click_time) < 450) { last_click_time = 0; return fm_open_item(&file_list[idx], out_path, max_out); }
        last_click_time = now;
        if (ctrl || shift) {
            struct fms s = fm_fms(); int foco = selected_idx;
            fms_clic(&s, idx, ctrl, shift, &foco, &FMI->ancla);
            fm_foco(foco);
            last_click_time = 0;
        } else if ((file_list[idx].marca & 1) && fm_n_sel() > 1) {
            fm_foco(idx); FMI->colapsa = idx;                     /* el grupo se queda (para arrastrarlo); al soltar sin mover, solo este */
        } else fm_set_sel(idx);
    }
    return 0;
}

/* SOMA_PARCHE_028_UI: movimiento, rueda, arrastre de la barra y boton derecho con la posicion real del puntero.
 * Devuelve 1 si hay que repintar. */
static void fm_arr_empieza(int idx);                              /* SOMA_764_ARRASTRAR (al final, con el trabajo de archivos) */

/* SOMA_763_SELECCION_MULTIPLE: el rectangulo sigue al raton; marca lo que toca (con Ctrl o Mayus, ademas de lo que habia) y, en
 * los bordes, desplaza la lista */
static void fm_banda_mueve(const struct fl *L, int32_t mx, int32_t my) {
    int rh = fm_mode == 1 ? FM_TILE_H : FM_ROW;
    uint64_t now = timer_get_uptime_ms();
    if ((my < L->items_y || my >= L->items_y + L->items_h) && now - FMI->banda_t >= 60) {
        FMI->banda_t = now;
        int r = fm_first_row(L) + (my < L->items_y ? -1 : 1), mxr = fm_total_rows(L) - L->rows_vis;
        if (r > mxr) r = mxr;
        if (r < 0) r = 0;
        scroll_offset = r * L->cols;
    }
    int32_t cw = L->sb_x - L->main_x, ch = fm_total_rows(L) * rh;
    int32_t cx = mx - L->main_x, cy = my - L->items_y + fm_first_row(L) * rh + fm_fino();
    if (cx < 0) cx = 0;
    if (cx > cw) cx = cw;
    if (cy < 0) cy = 0;
    if (cy > ch + rh) cy = ch + rh;
    FMI->bx1 = cx; FMI->by1 = cy;
    int32_t x0 = FMI->bx0 < cx ? FMI->bx0 : cx, x1 = FMI->bx0 < cx ? cx : FMI->bx0;
    int32_t y0 = FMI->by0 < cy ? FMI->by0 : cy, y1 = FMI->by0 < cy ? cy : FMI->by0;
    int ultimo = -1;
    for (int i = 0; i < file_count; ++i) {
        int r = i / L->cols, c = i % L->cols;
        int32_t ix0, ix1, iy0, iy1;
        if (fm_mode == 1) { ix0 = 12 + c * FM_TILE_W + 3; ix1 = ix0 + FM_TILE_W - 6; iy0 = r * FM_TILE_H + 2; iy1 = iy0 + FM_TILE_H - 4; }
        else { ix0 = 8; ix1 = cw - 20; iy0 = r * FM_ROW + 1; iy1 = iy0 + FM_ROW - 2; }
        int dentro = x0 < ix1 && x1 > ix0 && y0 < iy1 && y1 > iy0;
        int sel = dentro || (FMI->banda_ctrl && (file_list[i].marca & 2));
        file_list[i].marca = (uint8_t)((file_list[i].marca & 2) | (sel ? 1 : 0));
        if (dentro) ultimo = i;
    }
    if (ultimo >= 0) selected_idx = ultimo;                      /* el foco, sin vista previa hasta soltar (leerla cuesta) */
}

static int fm_mouse_de(int32_t mx, int32_t my, uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h, int wheel, int left_held, int right_click)
{
    struct fl L; fl_make(&L, win_x, win_y, win_w, win_h);
    fm_clamp_scroll(&L);
    int redraw = 0, press = left_held && !fm_prev_left;
    int inside = mx >= L.x && mx < L.x + L.w && my >= L.y && my < L.y + L.h;
    fm_mx = mx; fm_my = my; fm_prev_left = left_held;
    { int c770, h770 = fm_tab_hit(&L, mx, my, &c770); h770 = h770 * 2 + c770;   /* SOMA_770_PESTANAS: la del raton y su x */
      if (h770 != FMI->tab_hover) { FMI->tab_hover = h770; redraw = 1; } }
    if (!left_held) { if (fm_sb_drag) redraw = 1; fm_sb_drag = 0; fm_swallow = 0; }
    if (fmj_activo()) {                                           /* SOMA_762_MOTOR_ARCHIVOS */
        redraw |= fmj_mouse(&L, mx, my, win_x, win_y, win_w, win_h);
        if (fmj_pregunta_abierta()) return redraw;
    }
    if (modal_mode != FM_MODAL_NONE) return redraw;
    if (fm_ctx_open) {
        int h = fm_menu_hit(mx, my);
        if (h != fm_ctx_hover) { fm_ctx_hover = h; redraw = 1; }
        if (press && !fm_menu_inside(mx, my)) { fm_ctx_open = 0; fm_ctx_hover = -1; if (inside) fm_swallow = 1; return 1; }
        if (!right_click) return redraw;
    }
    if (right_click && inside) {
        int idx = fm_item_at(&L, mx, my);
        if (idx >= 0) { if (file_list[idx].marca & 1) fm_foco(idx); else fm_set_sel(idx); fm_ctx_kind = 0; }   /* SOMA_763: el grupo se queda */
        else if (mx >= L.main_x && mx < L.main_x + L.main_w && my >= L.body_y && my < L.st_y) { fm_ctx_kind = 1; fm_set_sel(-1); }
        else return redraw;
        fm_reveal = 0;
        int32_t h = fm_ctx_h(), x = mx + 1, y = my + 1;
        if (x + FM_CTX_W > L.x + L.w - 4) x = mx - FM_CTX_W;
        if (y + h > L.y + L.h - 4) y = my - h;
        if (x < L.x + 4) x = L.x + 4;
        if (y < L.y + 4) y = L.y + 4;
        fm_ctx_x = x; fm_ctx_y = y; fm_ctx_open = 1; fm_ctx_hover = fm_menu_hit(mx, my);
        return 1;
    }
    if (!left_held) FMI->pulsa = -1;
    else if (FMI->pulsa >= 0 && FMI->pulsa < file_count && !FMI->banda && !fm_sb_drag) {   /* SOMA_764_ARRASTRAR: empieza el arrastre */
        int32_t dx = mx - FMI->pulsa_x, dy = my - FMI->pulsa_y;
        if (dx * dx + dy * dy > 36) { int i = FMI->pulsa; FMI->pulsa = -1; FMI->colapsa = -1; fm_arr_empieza(i); return 1; }
    }
    if (!left_held && FMI->colapsa >= 0) {                        /* SOMA_763: clic sin arrastrar sobre el grupo: solo ese */
        if (FMI->colapsa < file_count) fm_set_sel(FMI->colapsa);
        FMI->colapsa = -1; redraw = 1;
    }
    if (FMI->banda) {                                             /* SOMA_763: el rectangulo de seleccion */
        if (!left_held) { FMI->banda = 0; for (int i = 0; i < file_count; ++i) file_list[i].marca &= 1; fm_update_preview(selected_idx); return 1; }
        fm_banda_mueve(&L, mx, my);
        return 1;
    }
    if (left_held && fm_sb_drag) { fm_sb_to(&L, my); return 1; }
    if (wheel && inside && mx >= L.x && mx < L.x + L.side_w && my >= L.body_y) {   /* SOMA_768: la barra lateral */
        int total = side_y(&L, SIDE_N - 1) + SIDE_ITEM_H + 8 + FMI->side_scroll - L.body_y, max = total - L.body_h;
        FMI->side_scroll -= rueda_px(wheel, SIDE_ITEM_H * 2);
        if (FMI->side_scroll > max) FMI->side_scroll = max;
        if (FMI->side_scroll < 0) FMI->side_scroll = 0;
        redraw = 1;
    }
    if (wheel && inside && mx >= L.main_x && mx < L.main_x + L.main_w) {
        const int rh = fm_rh(), mxr = fm_total_rows(&L) - L.rows_vis; int px = fm_first_row(&L) * rh + fm_fino() - rueda_px(wheel, rh * (fm_mode == 1 ? 1 : 3));      /* SOMA_1304_RUEDA: de punto en punto */
        if (px > mxr * rh) px = mxr * rh;
        if (px < 0) px = 0;
        scroll_offset = px / rh * L.cols; fm_clamp_scroll(&L);
        FMI->fino = px % rh; FMI->fino_de = scroll_offset;
        redraw = 1;
    }
    int hi = inside && !left_held ? fm_item_at(&L, mx, my) : -1;
    if (hi != fm_hover) { fm_hover = hi; redraw = 1; }
    int hu = -1;
    if (inside && !left_held) {
        int t = fm_tb_hit(&L, mx, my);
        if (t >= 0 && (t >= FB_N || fm_btn_enabled(t))) hu = t;
        else if (fm_det_hit(&L, mx, my) >= 0) hu = fm_det_hit(&L, mx, my);
        else if (undo_n > 0 && my >= L.st_y && mx >= fm_undo_x(&L) && mx < fm_undo_x(&L) + 92) hu = FB_UNDO;
    }
    if (hu != fm_hover_ui) { fm_hover_ui = hu; redraw = 1; }
    int hs = inside && !left_held ? side_hit(&L, mx, my) : -1;
    if (hs != fm_hover_side) { fm_hover_side = hs; redraw = 1; }
    return redraw;
}
int fm_mouse(int32_t mx, int32_t my, uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h, int wheel, int left_held, int right_click)
{   /* SOMA_1613_RATON_QUIETO: un paseo del puntero que no cambia nada no sube la version */
    static int antes; const int r = fm_mouse_de(mx, my, win_x, win_y, win_w, win_h, wheel, left_held, right_click);
    if (raton_cambia(r, left_held, wheel || right_click, &antes)) ++fm_ver; /* SOMA_551_ARCHIVOS_QUIETOS */
    return r;
}

/* Esc: cierra el menu, el dialogo o la busqueda. 1 = tecla usada (la GUI no debe salir). */
int fm_escape(void) {
    ++fm_ver;                                                     /* SOMA_551_ARCHIVOS_QUIETOS */

    if (fmj_tecla(27)) return 1;                                  /* SOMA_762_MOTOR_ARCHIVOS: cancelar en la pregunta */
    if (fm_ctx_open) { fm_ctx_open = 0; fm_ctx_hover = -1; return 1; }
    if (modal_mode != FM_MODAL_NONE) { modal_mode = FM_MODAL_NONE; return 1; }
    if (fm_view == FV_BUSCA) { if (fm_busca_ocupada()) fm_busca_estado(0, 0); else fm_busca_sal(); return 1; }   /* SOMA_767: para; otra vez, vuelve */
    if (fm_search_active || fm_filter_len) { fm_filter[0] = '\0'; fm_filter_len = 0; fm_search_active = 0; scroll_offset = 0; fm_reload(); return 1; }
    if (fm_n_sel() > 1) { int f = selected_idx; fm_set_sel(f); return 1; }   /* SOMA_763: Esc deja solo el foco */
    return 0;
}

static void fm_filter_changed(void) { scroll_offset = 0; fm_reload(); }
static const char *fm_nombre_de(void *ctx, int i) { (void)ctx; return file_list[i].name; }

void fm_handle_key(char c) {
    ++fm_ver;                                                     /* SOMA_551_ARCHIVOS_QUIETOS */
    if (fmj_tecla(c)) return;                                     /* SOMA_762_MOTOR_ARCHIVOS */

    if (fm_ctx_open) { fm_ctx_open = 0; fm_ctx_hover = -1; if (c == 27) return; }
    if (modal_mode != FM_MODAL_NONE) {
        fm_dg_n++; fm_dg_c = (uint8_t)c;
        if (c == 27) { modal_mode = FM_MODAL_NONE; return; }
        if (c == '\r' || c == '\n') { fm_modal_confirm(); return; }
        if (modal_mode == FM_MODAL_ABRIR_CON) {                   /* SOMA_768: flechas */
            if (c == 16 && fm_ac_sel > 0) fm_ac_sel--;
            else if (c == 14 && fm_ac_sel + 1 < fm_ac_n) fm_ac_sel++;
            return;
        }
        if (modal_mode == FM_MODAL_ORGANIZE || modal_mode == FM_MODAL_DELETE_CONFIRM) return;       /* solo Intro/Esc */
        if (modal_mode == FM_MODAL_LOTE && c == 9) { fm_lote_campo(!FMI->lote_campo); return; }   /* SOMA_769: Tab, el otro campo */
        struct fm_ed e; fm_ed_load(&e);
        modal_err[0] = '\0';
        if (c == '\b' || (uint8_t)c == 127) fm_ed_back(&e);
        else if (c == 4) fm_ed_supr(&e);                      /* Ctrl+D / Supr */
        else if (c == 2) fm_ed_left(&e);                      /* flecha izquierda */
        else if (c == 6) fm_ed_right(&e);                     /* flecha derecha */
        else if (c == 16) fm_ed_home(&e);                     /* flecha arriba = inicio */
        else if (c == 14 || c == 5) fm_ed_end(&e);            /* flecha abajo / Ctrl+E = fin */
        else if (c == 1) fm_ed_select_all(&e);                /* Ctrl+A */
        else if (fm_ed_char_ok(c) || (uint8_t)c >= 128) fm_ed_insert(&e, c);       /* los bytes UTF-8 (tildes, enes) pasan tal cual */
        fm_ed_store(&e);
        if (modal_mode == FM_MODAL_LOTE) fm_lote_revisa();                 /* SOMA_769: lo que se ve se actualiza al escribir */
        return;
    }
    /* SOMA_763_SELECCION_MULTIPLE: las teclas de siempre. Las flechas, Inicio, Fin, RePag y AvPag mueven el foco (con Mayus marcan
     * un tramo; con Ctrl solo el foco); Supr elimina lo seleccionado (Mayus+Supr, para siempre); Ctrl+A todo; Ctrl+N carpeta nueva
     * (con Mayus, archivo); Ctrl+R renombrar; Ctrl+Z deshacer; Intro abre; Retroceso sube; / busca. Las letras saltan al nombre. */
    int mods = keyboard_last_mods(), ext = (mods & 4) != 0, ctl = (mods & 1) != 0, shf = (mods & 2) != 0;
    int cols = g_vis_cols > 0 ? g_vis_cols : 1;
    int vr = g_vis_rows > 0 ? g_vis_rows : 10;
    if (fm_tab_tecla(c, ctl, shf)) return;                        /* SOMA_770_PESTANAS: Ctrl+T, Ctrl+W, Ctrl+Tab... */
    if (fm_search_active) {
        if (c == 27) { fm_filter[0] = '\0'; fm_filter_len = 0; fm_search_active = 0; fm_filter_changed(); }
        else if (c == '\r' || c == '\n') { fm_search_active = 0; if (fm_filter_len && (fm_view == FV_RAM || fm_view == FV_BIG)) fm_busca_lanza(); }   /* SOMA_767 */
        else if (c == '\b' || (uint8_t)c == 127) {
            if (fm_filter_len > 0) { fm_filter[--fm_filter_len] = '\0'; fm_filter_changed(); }
            else fm_search_active = 0;
        } else if ((uint8_t)c >= 32 && (uint8_t)c < 127 && fm_filter_len < sizeof(fm_filter) - 1) {
            fm_filter[fm_filter_len++] = c; fm_filter[fm_filter_len] = '\0'; fm_filter_changed();
        }
        return;
    }
    int mueve = -2;                                                /* -2: no es una tecla de mover */
    if (ext || !ctl) {
        int f = selected_idx;
        if (c == 16) mueve = f < 0 ? 0 : (f - cols >= 0 ? f - cols : f);
        else if (c == 14) mueve = f < 0 ? 0 : (f + cols < file_count ? f + cols : file_count - 1);
        else if (c == 28) mueve = f - vr > 0 ? f - vr : 0;
        else if (c == 29) mueve = f + vr < file_count ? f + vr : file_count - 1;
        else if (c == 1 && ext) mueve = 0;
        else if (c == 5 && ext) mueve = file_count - 1;
        else if ((c == 2 || c == 6) && fm_mode == 1) { mueve = f < 0 ? 0 : f + (c == 2 ? -1 : 1); if (mueve < 0) mueve = 0; if (mueve >= file_count) mueve = file_count - 1; }
    }
    if (mueve != -2) {
        if (file_count > 0) {
            struct fms s = fm_fms(); int foco = selected_idx;
            fms_mueve(&s, mueve, ctl && !shf, shf, &foco, &FMI->ancla);
            fm_foco(foco);
        }
        return;
    }
    struct fm_item *it = fm_sel_item();
    if (c == 4 && ext) { if (it || fm_n_sel()) fm_ask_delete(); return; }          /* Supr (Mayus+Supr: para siempre) */
    if (ctl && !ext) {
        if (c == 1) { struct fms s = fm_fms(); if (s.m) fms_todo(&s); if (selected_idx < 0 && file_count) fm_foco(0); return; }   /* Ctrl+A */
        if (c == 14) { fm_new_item(shf ? 0 : 1); return; }                               /* Ctrl+N carpeta, Ctrl+Mayus+N archivo */
        if (c == 18) { if (it || fm_n_sel() > 1) fm_ask_rename(); return; }               /* Ctrl+R (SOMA_769: tambien varios) */
        if (c == 26) { if (undo_n > 0) fm_undo(); return; }                               /* Ctrl+Z */
        if (c == 6) { fm_search_active = 1; return; }                                     /* Ctrl+F: buscar */
        if (c == 8) { fm_ocultos_cambia(); return; }                                      /* SOMA_768: Ctrl+H, ver los ocultos */
        return;
    }
    if (c == '/') { fm_search_active = 1; return; }
    if (c == '\r' || c == '\n') { if (it) { char path[FM_PATH]; path[0] = '\0'; fm_open_item(it, path, sizeof(path)); } return; }
    if (c == '\b' || c == 27 || (c == 2 && fm_mode == 0)) { if (fm_filter_len && c == 27) { fm_filter[0] = '\0'; fm_filter_len = 0; fm_filter_changed(); } else fm_go_up(); return; }
    if (c == 6 && fm_mode == 0) { if (it && it->is_dir) { char path[FM_PATH]; path[0] = '\0'; fm_open_item(it, path, sizeof(path)); } return; }
    if ((uint8_t)c > ' ' && (uint8_t)c != 127) {                   /* teclear para saltar (1 s entre letras) */
        uint64_t now = timer_get_uptime_ms();
        if (now - FMI->salta_t > 1000) FMI->salta_n = 0;
        FMI->salta_t = now;
        if (FMI->salta_n < (int)sizeof(FMI->salta) - 1) FMI->salta[FMI->salta_n++] = c;
        if ((uint8_t)c >= 0xC0) return;                            /* el primer byte de una letra con tilde: falta el segundo */
        int i = fms_salta(fm_nombre_de, 0, file_count, selected_idx, FMI->salta, FMI->salta_n);
        if (i >= 0) fm_set_sel(i);
    }
}

/* ====================================================================
 * SOMA_PARCHE_PORTAPAPELES: adaptador del portapapeles del gestor de archivos
 * (funciona con o sin el parche del portapapeles aplicado: las funciones clip_* son opcionales)
 * ==================================================================== */
extern int clip_kind(void) __attribute__((weak));
extern const char *clip_text(uint32_t *n) __attribute__((weak));
extern int clip_set_file(const char *path, int is_cut) __attribute__((weak));
extern int clip_file_is_cut(void) __attribute__((weak));
extern void clip_file_done(void) __attribute__((weak));
extern int clip_image_to_bmp(uint8_t *out, uint32_t max) __attribute__((weak));
extern void clip_toast(const char *msg) __attribute__((weak));

#define FMC_OP_COPY  0
#define FMC_OP_CUT   1
#define FMC_KIND_TEXT  1
#define FMC_KIND_IMAGE 2
#define FMC_KIND_FILE  3
#define FMC_MAX (160u * 1024u)
#define FMC_CHUNK (64u * 1024u)

static void fmc_toast(const char *m) { if (clip_toast) clip_toast(m); fm_say(m); }
#include "fm_trabajo.inc"      /* SOMA_762_MOTOR_ARCHIVOS: copiar y mover en segundo plano */
#include "fm_extra.inc"        /* SOMA_768_ARCHIVOS_AUDITORIA: abrir con, favoritos, ocultos y expulsar */

static void fmc_dest(char *out, uint32_t max, int store, const char *name) {
    char stem[48], ext[16]; uint32_t sn = 0, en = 0, nl = str_len(name);
    int dot = -1; for (uint32_t i = 0; i < nl; i++) if (name[i] == '.') dot = (int)i;
    uint32_t stem_end = dot > 0 ? (uint32_t)dot : nl;
    for (uint32_t i = 0; i < stem_end && sn < sizeof(stem) - 1; i++) stem[sn++] = name[i];
    stem[sn] = 0;
    if (dot > 0) for (uint32_t i = (uint32_t)dot; i < nl && en < sizeof(ext) - 1; i++) ext[en++] = name[i];
    ext[en] = 0;
    for (int tries = 0; tries < 50; tries++) {
        char nm[64]; nm[0] = '\0';
        ap(nm, sizeof(nm), stem);
        if (tries > 0) { ap(nm, sizeof(nm), "_copia"); if (tries > 1) ap_u(nm, sizeof(nm), (uint64_t)tries); }
        ap(nm, sizeof(nm), ext);
        fm_build_path(current_folder, nm, out, max);
        if (!fm_exists(store, out)) return;
    }
}

/* copia un archivo entre almacenes; devuelve 0 si fue bien */
int fm_clip_op(int op) {
    ++fm_ver;                                                     /* SOMA_551_ARCHIVOS_QUIETOS */

    if ((op == FMC_OP_COPY || op == FMC_OP_CUT) && fm_n_sel() > 1) {   /* SOMA_763_SELECCION_MULTIPLE: todas las rutas, una por linea */
        if (!clip_set_file) return 1;
        uint32_t cap = 0; int n = 0;
        for (int i = 0; i < file_count; ++i) if ((file_list[i].marca & 1) && file_list[i].store != ST_VIRT) { cap += str_len(file_list[i].full_path) + 6; n++; }
        if (!n) { fmc_toast("Las categor\303\255as de la Biblioteca no se copian"); return 1; }
        char *b = (char *)kmalloc(cap + 1);
        if (!b) { fmc_toast("Memoria insuficiente"); return 1; }
        b[0] = 0;
        for (int i = 0; i < file_count; ++i) if ((file_list[i].marca & 1) && file_list[i].store != ST_VIRT) {
            if (b[0]) ap(b, cap + 1, "\n");
            if (file_list[i].store == ST_BIG) ap(b, cap + 1, "/big");
            ap(b, cap + 1, file_list[i].full_path);
        }
        int r = clip_set_file(b, op == FMC_OP_CUT);
        kfree(b);
        char m[96]; m[0] = '\0';
        if (r) ap(m, sizeof(m), "No caben tantos en el portapapeles");
        else { ap(m, sizeof(m), op == FMC_OP_CUT ? "Cortados " : "Copiados "); ap_u(m, sizeof(m), (uint64_t)n); ap(m, sizeof(m), " elementos"); }
        fmc_toast(m);
        return 1;
    }
    if (op == FMC_OP_COPY || op == FMC_OP_CUT) {
        struct fm_item *it = fm_sel_item();
        if (!it) { fmc_toast("Selecciona un archivo primero"); return 1; }
        if (it->store == ST_VIRT) { fmc_toast("Las categor\303\255as de la Biblioteca no se copian"); return 1; }   /* SOMA_762: las carpetas, si */
        if (!clip_set_file) return 1;
        char cp[FM_PATH + 8]; cp[0] = '\0';
        if (it->store == ST_BIG) ap(cp, sizeof(cp), "/big");
        ap(cp, sizeof(cp), it->full_path);
        clip_set_file(cp, op == FMC_OP_CUT);
        char m[96]; m[0] = '\0';
        ap(m, sizeof(m), op == FMC_OP_CUT ? "Cortado: " : "Copiado: "); ap(m, sizeof(m), it->name);
        fmc_toast(m);
        return 1;
    }
    if (!clip_kind) return 1;
    if (!(fm_view == FV_RAM || fm_view == FV_BIG)) { fmc_toast("Abre una carpeta real para pegar"); return 1; }
    int dstore = (fm_view == FV_BIG) ? ST_BIG : ST_RAM;
    int kind = clip_kind();
    char dest[FM_PATH]; dest[0] = 0;
    if (kind == FMC_KIND_FILE) {                                  /* SOMA_762_MOTOR_ARCHIVOS: archivos y carpetas, en segundo plano */
        uint32_t n = 0; const char *clip = clip_text ? clip_text(&n) : 0;
        if (!clip || !n) { fmc_toast("El portapapeles est\303\241 vac\303\255o"); return 1; }
        char dst[FM_PATH + 8]; dst[0] = 0;
        if (dstore == ST_BIG) ap(dst, sizeof(dst), "/big");
        ap(dst, sizeof(dst), current_folder);
        fm_trabajo_pega(clip, n, dst, clip_file_is_cut ? clip_file_is_cut() : 0);
        return 1;
    } else if (kind == FMC_KIND_IMAGE) {
        uint8_t *bmp = (uint8_t *)kmalloc(FMC_MAX);
        if (!bmp) { fmc_toast("Memoria insuficiente"); return 1; }
        int bn = clip_image_to_bmp ? clip_image_to_bmp(bmp, FMC_MAX) : -1;
        if (bn < 0) { kfree(bmp); fmc_toast("Imagen demasiado grande para guardarla aqu\303\255"); return 1; }
        fmc_dest(dest, sizeof(dest), dstore, "portapapeles.bmp");
        int ok = 0;
        if (dstore == ST_RAM) ok = (fm_escribible(dest) && str_len(dest) < (fm_es_unid(dest) ? FM_PATH : FS_NAME_MAX) && vfs_write(dest, (const char *)bmp, (uint32_t)bn) >= 0);   /* SOMA_268_ACCESO */
        else { struct bigfs *fs = fm_big(); uint32_t ino; ok = (fs && bigfs_create(fs, dest, &ino) == 0 && bigfs_write(fs, ino, 0, bmp, (uint64_t)bn) == (int64_t)bn); }
        kfree(bmp);
        if (!ok) { fmc_toast("No se pudo guardar la imagen"); return 1; }
        fmc_toast("Imagen guardada como BMP");
    } else if (kind == FMC_KIND_TEXT) {
        uint32_t n = 0; const char *t = clip_text ? clip_text(&n) : 0;
        fmc_dest(dest, sizeof(dest), dstore, "portapapeles.txt");
        int ok = 0;
        if (t) {
            if (dstore == ST_RAM) ok = (fm_escribible(dest) && str_len(dest) < (fm_es_unid(dest) ? FM_PATH : FS_NAME_MAX) && vfs_write(dest, t, n) >= 0);   /* SOMA_268_ACCESO */
            else { struct bigfs *fs = fm_big(); uint32_t ino; ok = (fs && bigfs_create(fs, dest, &ino) == 0 && (n == 0 || bigfs_write(fs, ino, 0, t, n) == (int64_t)n)); }
        }
        if (!ok) { fmc_toast("No se pudo guardar el texto"); return 1; }
        fmc_toast("Texto guardado en un archivo");
    } else { fmc_toast("El portapapeles est\303\241 vac\303\255o"); return 1; }
    lib_dirty = 1;
    fm_reload();
    return 1;
}


/* SOMA_764_ARRASTRAR: arrastrar lo seleccionado (o solo lo pulsado, si no estaba seleccionado): sus rutas, una por linea */
static void fm_arr_empieza(int idx) {
    if (idx < 0 || idx >= file_count) return;
    if (!(file_list[idx].marca & 1)) fm_set_sel(idx);
    uint32_t cap = 0; int n = 0, k = -1;
    for (int i = 0; i < file_count; ++i) if ((file_list[i].marca & 1) && file_list[i].store != ST_VIRT) { cap += str_len(file_list[i].full_path) + 6; n++; k = i; }
    if (!n) return;
    char *b = (char *)kmalloc(cap + 1);
    if (!b) return;
    b[0] = 0;
    for (int i = 0; i < file_count; ++i) if ((file_list[i].marca & 1) && file_list[i].store != ST_VIRT) {
        if (b[0]) ap(b, cap + 1, "\n");
        if (file_list[i].store == ST_BIG) ap(b, cap + 1, "/big");
        ap(b, cap + 1, file_list[i].full_path);
    }
    char et[96]; et[0] = 0;
    if (n == 1) str_copy(et, file_list[k].name, sizeof et);
    else { ap_u(et, sizeof et, (uint64_t)n); ap(et, sizeof et, " elementos"); }
    arr_empieza(ARR_RUTAS, b, str_len(b), et, n, n == 1 ? file_list[k].is_dir : 0);
    kfree(b);
}
static int fm_slot_de(const struct fm_inst *p) { for (int k = 1; k <= FM_INST_MAX; ++k) if (fm_insts[k] == p && fm_iused[k]) return k; return p == &fm_inst1 ? 1 : 0; }
/* una de las rutas de lo arrastrado es `r` o la contiene (no se suelta una carpeta dentro de si misma) */
static int fm_arr_contiene(const char *rutas, uint32_t n, const char *r) {
    char u[FOP_RUTA]; uint32_t i = 0;
    while (i < n) {
        uint32_t k = 0;
        while (i < n && rutas[i] != '\n') { if (k + 1 < sizeof u) u[k++] = rutas[i]; i++; }
        u[k] = 0; i++;
        if (k && fop_dentro(r, u)) return 1;
    }
    return 0;
}
/* todas las rutas estan ya en la carpeta `d` */
static int fm_arr_todas_en(const char *rutas, uint32_t n, const char *d) {
    char u[FOP_RUTA], pd[FOP_RUTA]; uint32_t i = 0;
    while (i < n) {
        uint32_t k = 0;
        while (i < n && rutas[i] != '\n') { if (k + 1 < sizeof u) u[k++] = rutas[i]; i++; }
        u[k] = 0; i++;
        if (!k) continue;
        fmj_padre(u, pd, sizeof pd);
        if (!fmj_misma_carpeta(pd, d)) return 0;
    }
    return 1;
}
int fm_arr_destino(int slot, int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, const char *rutas, uint32_t n, int ctrl,
                   char *dest, uint32_t max) {
    fm_iboot();
    if (slot < 1 || slot > FM_INST_MAX || !fm_insts[slot]) return 0;
    struct fm_inst *antes = FMI; FMI = fm_insts[slot];
    int ok = 0; dest[0] = 0;
    FMI->arr_sobre = -1; FMI->arr_lado = -1; FMI->arr_aqui = 0; FMI->arr_tab = -1;
    struct fl L; fl_make(&L, wx, wy, ww, wh);
    char d[FOP_RUTA]; d[0] = 0;
    int idx = fm_item_at(&L, mx, my), sh = side_hit(&L, mx, my), c770, tk = fm_tab_hit(&L, mx, my, &c770);
    if (modal_mode != FM_MODAL_NONE) { FMI = antes; return 0; }
    if (tk >= 0) {                                                                         /* SOMA_770_PESTANAS: sobre una pestana */
        str_copy(d, tk == FMI->tab_act ? current_folder : FMI->tabs[tk].path, sizeof d);
        if (tk == FMI->tab_act && fm_view != FV_RAM) d[0] = 0;
        FMI->arr_tab = tk;
    } else if (idx >= 0 && file_list[idx].is_dir && file_list[idx].store != ST_VIRT) {          /* sobre una carpeta: dentro de ella */
        if (file_list[idx].store == ST_BIG) ap(d, sizeof d, "/big");
        ap(d, sizeof d, file_list[idx].full_path);
        FMI->arr_sobre = idx;
    } else if (sh >= 0 && side_rows[sh].kind == 1) {                                    /* sobre una carpeta de la barra lateral */
        str_copy(d, side_rows[sh].path, sizeof d);
        FMI->arr_lado = sh;
    } else if ((fm_view == FV_RAM || fm_view == FV_BIG) && mx >= L.main_x && my >= L.body_y && my < L.st_y) {   /* la carpeta que se ve */
        if (fm_view == FV_BIG) ap(d, sizeof d, "/big");
        ap(d, sizeof d, current_folder);
        FMI->arr_aqui = 1;
    }
    if (d[0] && fop_soma_escribible(d) && !fm_arr_contiene(rutas, n, d) && (ctrl || !fm_arr_todas_en(rutas, n, d))) { str_copy(dest, d, max); ok = 1; }
    if (!ok) { FMI->arr_sobre = -1; FMI->arr_lado = -1; FMI->arr_aqui = 0; FMI->arr_tab = -1; }
    ++fm_ver;
    FMI = antes;
    return ok;
}
void fm_arr_suelta(int slot, const char *dest, const char *rutas, uint32_t n, int copia) {
    fm_select(slot);
    FMI->arr_sobre = -1; FMI->arr_lado = -1; FMI->arr_aqui = 0; FMI->arr_tab = -1;
    ++fm_ver;
    const char *fu[64]; const char **lista = fu; int k = 0, cap = 64;
    char *copia_r = (char *)kmalloc(n + 1);
    if (!copia_r) { fm_say("Memoria insuficiente"); return; }
    for (uint32_t i = 0; i < n; ++i) copia_r[i] = rutas[i] == '\n' ? 0 : rutas[i];
    copia_r[n] = 0;
    for (uint32_t i = 0; i < n; ) {
        if (!copia_r[i]) { i++; continue; }
        if (k == cap) {
            const char **nl = (const char **)kmalloc((size_t)cap * 4 * sizeof *nl);
            if (!nl) break;
            for (int j = 0; j < k; ++j) nl[j] = lista[j];
            if (lista != fu) kfree((void *)lista);
            lista = nl; cap *= 4;
        }
        lista[k++] = copia_r + i;
        i += str_len(copia_r + i);
    }
    if (k) fm_trabajo_lanza(copia ? FOP_COPIAR : FOP_MOVER, lista, k, dest, 0);
    if (lista != fu) kfree((void *)lista);
    kfree(copia_r);
}

/* SOMA_910_TACTIL_DESLIZA: los pixeles que mueve una muesca de rueda en (mx, my): asi el contenido va pegado al dedo */
int fm_tactil_px(int32_t mx, int32_t my, uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h)
{
    struct fl L; fl_make(&L, win_x, win_y, win_w, win_h);
    if (mx >= L.x && mx < L.x + L.side_w && my >= L.body_y) return SIDE_ITEM_H * 2;
    int fila = L.rows_vis > 0 ? L.items_h / L.rows_vis : 24;
    if (fila < 8) fila = 8;
    return fila * (fm_mode == 1 ? 1 : 3);
}
#undef file_list
#undef file_count
#undef selected_idx
#undef scroll_offset
#undef sort_mode
#undef current_folder
#undef fm_view
#undef fm_cat
#undef preview_text
#undef preview_extra
#undef last_click_time
#undef modal_mode
#undef modal_input
#undef modal_input_len
#undef modal_target
#undef modal_caret
#undef modal_s0
#undef modal_s1
#undef modal_err
#undef fm_filter
#undef fm_filter_len
#undef fm_search_active
#undef fm_msg
#undef fm_msg_until
#undef st_info
#undef g_vis_rows
#undef fm_mode
#undef fm_reveal
#undef fm_hover
#undef fm_hover_ui
#undef fm_hover_side
#undef fm_sb_drag
#undef fm_sb_grab
#undef fm_ctx_open
#undef fm_ctx_kind
#undef fm_ctx_hover
#undef fm_ctx_x
#undef fm_ctx_y
#undef g_vis_cols
#undef fm_histv
#undef fm_hn
#undef fm_hpos
#undef crumbs
#undef ncr
#undef cr_first

/* SOMA_214_ARCHIVOS: instancias */
int fm_inst_new(void)
{
    ++fm_ver;                                                     /* SOMA_551_ARCHIVOS_QUIETOS */
    fm_iboot();
    for (int k = 1; k <= FM_INST_MAX; ++k) {
        if (fm_iused[k]) continue;
        if (!fm_insts[k]) { fm_insts[k] = (struct fm_inst *)kmalloc(sizeof(struct fm_inst)); if (!fm_insts[k]) return 0; }
        fm_inst_defaults(fm_insts[k]);
        fm_iused[k] = 1;
        FMI = fm_insts[k];
        fm_goto(FV_RAM, "/usuario", 0);                  /* SOMA_273_ARCHIVOS: la ventana nueva empieza en Mi unidad, ya con su lista */
        return k;
    }
    return 0;
}
void fm_select(int slot) { fm_iboot(); if (slot >= 1 && slot <= FM_INST_MAX && fm_insts[slot] && FMI != fm_insts[slot]) { FMI = fm_insts[slot]; ++fm_ver; } }   /* SOMA_551_ARCHIVOS_QUIETOS: ++fm_ver si cambia */
void fm_inst_drop(int slot)
{
    ++fm_ver;                                                     /* SOMA_551_ARCHIVOS_QUIETOS */
    if (slot < 1 || slot > FM_INST_MAX || !fm_iused[slot]) return;
    fm_iused[slot] = 0;
    if (FMI == fm_insts[slot]) FMI = &fm_inst1;
    if (fm_insts[slot]) fm_tab_libera(fm_insts[slot]);                   /* SOMA_770_PESTANAS */
    if (slot != 1 && fm_insts[slot]) { if (fm_insts[slot]->file_list) kfree(fm_insts[slot]->file_list); kfree(fm_insts[slot]); fm_insts[slot] = 0; }   /* SOMA_740: y su lista */
}
int fm_inst_find(const char *path)
{
    for (int k = 1; k <= FM_INST_MAX; ++k) {
        if (!fm_iused[k] || !fm_insts[k] || !path) continue;
        const char *a = fm_insts[k]->current_folder, *b = path;
        while (*a && *a == *b) { a++; b++; }
        if (!*a && !*b && fm_insts[k]->fm_view == FV_RAM) return k;
    }
    return 0;
}
const char *fm_inst_name(int slot)
{
    if (slot < 1 || slot > FM_INST_MAX || !fm_insts[slot]) return "";
    struct fm_inst *p = fm_insts[slot];
    if (p->fm_view == FV_RAM && p->current_folder[0] == '/' && p->current_folder[1] == 'u' && p->current_folder[8] == '\0') return "Mi unidad";   /* SOMA_273_ARCHIVOS */
    if (p->fm_view == FV_LIB || p->fm_view == FV_CAT) return "Biblioteca";
    const char *s = p->current_folder, *n = s;
    for (; *s; ++s) if (*s == '/' && s[1]) n = s + 1;
    if (p->fm_view == FV_BIG && (!n[0] || (n[0] == '/' && !n[1]))) return "Almac\303\251n";
    return n[0] == '/' && !n[1] ? "/" : n;
}

/* SOMA_551_ARCHIVOS_QUIETOS */
uint32_t fm_version(void)
{
    if (fm_pend) return ++fm_ver;
    uint64_t now = timer_get_uptime_ms();
    if (fmj && fmj->estado && now - fmj->ult >= 100) { fmj->ult = now; ++fm_ver; }   /* SOMA_762_MOTOR_ARCHIVOS: el progreso se mueve */
    { static uint64_t ult767; if (fm_busca_ocupada() && now - ult767 >= 200) { ult767 = now; ++fm_ver; } }   /* SOMA_767: los resultados llegan */
    uint32_t avisos = 0;
    for (int k = 1; k <= FM_INST_MAX; ++k)
        if (fm_iused[k] && fm_insts[k] && fm_insts[k]->fm_msg[0] && now < fm_insts[k]->fm_msg_until) avisos |= 1u << k;
    return fm_ver * 2654435761u ^ fm_cambio_n * 40503u ^ avisos * 0x9E3779B9u;
}
