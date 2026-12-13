/* SOMA_768_ARCHIVOS_AUDITORIA: lo que faltaba en Archivos segun la auditoria (incluido en fm.c):
 *  - "Abrir con..." (un archivo con cualquiera de las aplicaciones que lo pueden abrir; las que le van mejor, primero);
 *  - favoritos (carpetas fijadas en la barra lateral; se guardan en /usuario/.archivos/favoritos.txt);
 *  - ver los archivos ocultos (los que empiezan por punto o tienen el atributo oculto; Ctrl+H);
 *  - expulsar un USB (el boton junto a su nombre en la barra lateral, o el menu dentro de el). */

/* ------------------------------------------------------------------ ocultos */
/* fm_ocultos (declarada en fm.c): 1 = se ensenan */
static int fm_es_oculto(const char *nombre, int attr_oculto) { return !fm_ocultos && ((nombre && nombre[0] == '.') || attr_oculto); }
static void fm_ocultos_cambia(void)
{
    fm_ocultos = !fm_ocultos;
    fm_say(fm_ocultos ? "Se ven los archivos ocultos (Ctrl+H los vuelve a ocultar)" : "Los archivos ocultos ya no se ven");
    fm_avisa_cambio("");
}

/* ------------------------------------------------------------------ favoritos */
#define FM_FAV_ARCHIVO "/usuario/.archivos/favoritos.txt"     /* fm_fav, fm_fav_n... en fm.c (la barra lateral los usa antes) */
static void fm_fav_carga(void)
{
    if (fm_fav_cargado) return;
    fm_fav_cargado = 1; fm_fav_n = 0;
    uint32_t n = 0; char *b = vfs_read_alloc(FM_FAV_ARCHIVO, &n);
    if (!b) return;
    for (uint32_t i = 0; i < n && fm_fav_n < FM_FAV_MAX; ) {
        uint32_t j = i;
        while (j < n && b[j] != '\n' && b[j] != '\r') j++;
        if (j > i && j - i < FM_PATH && b[i] == '/') { for (uint32_t k = i; k < j; ++k) fm_fav[fm_fav_n][k - i] = b[k]; fm_fav[fm_fav_n][j - i] = 0; fm_fav_n++; }
        i = j + 1;
    }
    kfree(b);
}
static void fm_fav_guarda(void)
{
    char *b = (char *)kmalloc(FM_FAV_MAX * (FM_PATH + 1) + 1);
    if (!b) return;
    uint32_t p = 0;
    for (int i = 0; i < fm_fav_n; ++i) { for (const char *s = fm_fav[i]; *s; ++s) b[p++] = *s; b[p++] = '\n'; }
    vfs_unid_mkdir("/usuario/.archivos");
    if (vfs_write(FM_FAV_ARCHIVO, b, p) < 0) fm_say("No se pudieron guardar los favoritos");
    kfree(b);
}
static int fm_es_fav(const char *ruta)
{
    fm_fav_carga();
    for (int i = 0; i < fm_fav_n; ++i) if (str_eq(fm_fav[i], ruta)) return i;
    return -1;
}
static void fm_fav_cambia(const char *ruta)
{
    int i = fm_es_fav(ruta);
    if (i >= 0) {
        for (int k = i + 1; k < fm_fav_n; ++k) str_copy(fm_fav[k - 1], fm_fav[k], FM_PATH);
        fm_fav_n--;
        fm_say("Quitado de favoritos");
    } else {
        if (fm_fav_n >= FM_FAV_MAX) { fm_say("Como mucho 12 favoritos: quita alguno antes"); return; }
        str_copy(fm_fav[fm_fav_n++], ruta, FM_PATH);
        fm_say("A\303\261adido a favoritos (en la barra lateral)");
    }
    fm_fav_ver++;
    fm_fav_guarda();
    ++fm_ver;
}

/* ------------------------------------------------------------------ expulsar */
static void fm_expulsa(const char *ruta)
{
    char r[FM_PATH]; str_copy(r, ruta, sizeof r);
    uint32_t l = 5; while (r[l] && r[l] != '/') l++;              /* /usb/NOMBRE */
    r[l] = 0;
    if (fmj_activo()) { fm_say("Espera a que termine la copia antes de expulsar"); return; }
    if (medios_expulsa(r) != 0) { fm_say("No se pudo expulsar (ya no estaba)"); return; }
    struct fm_inst *antes = FMI;
    for (int k = 1; k <= FM_INST_MAX; ++k) {                      /* las ventanas que estaban dentro, a Mi unidad */
        if (!fm_iused[k] || !fm_insts[k]) continue;
        FMI = fm_insts[k];
        if (fop_dentro(current_folder, r)) fm_goto(FV_RAM, "/usuario", 0);
    }
    FMI = antes;
    if (fop_dentro(current_folder, r)) fm_goto(FV_RAM, "/usuario", 0);
    char m[96]; m[0] = 0; ap(m, sizeof m, fop_base(r)); ap(m, sizeof m, ": ya se puede quitar");
    fmc_toast(m);
    side_med_ver = 0;                                             /* que la barra lateral lo quite */
    fm_avisa_cambio("");
}

/* ------------------------------------------------------------------ abrir con */
enum { AC_NOTAS, AC_CODIGO, AC_IMAGEN, AC_PAINT, AC_PDF, AC_MEDIA, AC_WEB, AC_DOC, AC_HOJA, AC_ZIP, AC_PARTI, AC_N };
static const char *const AC_NOMBRE[AC_N] = { "Bloc de notas", "Editor de c\303\263digo", "Visor de im\303\241genes", "SOMA Paint", "Lector de PDF",
                                             "Reproductor", "Navegador", "Procesador de textos", "Hoja de c\303\241lculo", "Compresor", "Partituras" };
static const char *const AC_EXT[AC_N] = {
    "txt md csv tsv json log conf ini xml srt tex yaml yml toml",
    "c h cpp hpp py js ts sh sl lua rs go java html htm css json xml md",
    "png jpg jpeg gif bmp webp svg ico",
    "png jpg jpeg bmp gif",
    "pdf",
    "mp3 wav ogg flac aac m4a mp4 mkv webm avi mov",
    "html htm svg",
    "docx odt rtf doc txt md",
    "xlsx ods csv tsv",
    "zip 7z rar tar gz tgz bz2 xz",
    "spt mid midi musicxml abc",
};
static int fm_ac_opc[AC_N], fm_ac_rec;                          /* fm_ac_n y fm_ac_sel, en fm.c */
static int fm_ext_en(const char *nombre, const char *lista)
{
    const char *dot = 0;
    for (const char *s = nombre; *s; ++s) if (*s == '.') dot = s;
    if (!dot || dot == nombre) return 0;
    char e[12]; uint32_t k = 0;
    for (const char *s = dot + 1; *s && k + 1 < sizeof e; ++s) e[k++] = fm_lower(*s);
    e[k] = 0;
    for (const char *l = lista; *l; ) {
        uint32_t j = 0; while (l[j] && l[j] != ' ') j++;
        if (j == k) { uint32_t q = 0; while (q < k && l[q] == e[q]) q++; if (q == k) return 1; }
        l += j; while (*l == ' ') l++;
    }
    return 0;
}
static void fm_ask_abrir_con(void)
{
    struct fm_item *it = fm_sel_item();
    if (!it || it->is_dir || it->store == ST_VIRT) return;
    fm_ac_n = 0; fm_ac_rec = 0; fm_ac_sel = 0;
    for (int a = 0; a < AC_N; ++a) if (fm_ext_en(it->name, AC_EXT[a])) fm_ac_opc[fm_ac_n++] = a;   /* las que le van, primero */
    fm_ac_rec = fm_ac_n;
    for (int a = 0; a < AC_N; ++a) if (!fm_ext_en(it->name, AC_EXT[a]) && (a == AC_NOTAS || a == AC_CODIGO)) fm_ac_opc[fm_ac_n++] = a;   /* y como texto */
    str_copy(modal_target, it->name, sizeof(modal_target));
    modal_mode = FM_MODAL_ABRIR_CON;
}
static void fm_abrir_con_hazlo(void)
{
    struct fm_item *it = fm_sel_item();
    if (!it || fm_ac_sel < 0 || fm_ac_sel >= fm_ac_n) return;
    char p[FM_PATH];
    if (fm_stage(it, p, sizeof(p)) < 0) return;
    switch (fm_ac_opc[fm_ac_sel]) {
    case AC_NOTAS:  gui_open_notepad(p); break;
    case AC_CODIGO: gui_open_coder_file(p); break;
    case AC_IMAGEN: gui_open_imgview(p); break;
    case AC_PAINT:  gui_open_paint(p); break;
    case AC_PDF:    gui_open_pdf(p); break;
    case AC_MEDIA:  gui_open_media(p); break;
    case AC_WEB:    gui_open_browser(p); break;
    case AC_DOC:    gui_open_documento(p); break;
    case AC_HOJA:   gui_open_hoja(p); break;
    case AC_ZIP:    gui_open_compresor(p); break;
    case AC_PARTI:  gui_open_partitura(p); break;
    default: break;
    }
}
/* el cuadro: filas de 34 px desde y + 52 */
static int fm_ac_fila(uint32_t my0, int32_t my) { int i = (my - (int32_t)my0 - 52) / 34; return my >= (int32_t)my0 + 52 && i >= 0 && i < fm_ac_n ? i : -1; }
static void fm_ac_dibuja(uint32_t mx, uint32_t my, uint32_t mw)
{
    char t[300]; t[0] = 0; ap(t, sizeof t, "Abrir \302\253"); ap(t, sizeof t, modal_target); ap(t, sizeof t, "\302\273 con");
    ftx_fit((int32_t)mx + 22, (int32_t)my + 14, 24, t, 16, 0x00F8FAFC, 1, (int)mw - 44);
    for (int i = 0; i < fm_ac_n; ++i) {
        int32_t y = (int32_t)my + 52 + i * 34;
        int sel = i == fm_ac_sel;
        if (sel) fb_fill_rounded_rect((int32_t)mx + 14, y + 1, (int32_t)mw - 28, 32, 8, KC_SELBG);
        ftx((int32_t)mx + 26, y, 34, AC_NOMBRE[fm_ac_opc[i]], 13, sel ? 0x00FFFFFF : KC_TXT, sel);
        if (i < fm_ac_rec) { const char *r = i == 0 ? "La mejor" : "Le va bien"; ftx((int32_t)(mx + mw) - 26 - ftw(r, 11), y, 34, r, 11, i == 0 ? KC_ACC : KC_FAINT, 0); }
        else if (i == fm_ac_rec) { const char *r = "Como texto"; ftx((int32_t)(mx + mw) - 26 - ftw(r, 11), y, 34, r, 11, KC_FAINT, 0); }
    }
}
