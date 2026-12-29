/* SOMA_926_SELECTOR: el cuadro de abrir y guardar de todas las aplicaciones (ver selector.h; la logica, en selector_logica.h).
 * Lee las carpetas como Archivos: Mi unidad y los USB exFAT con unid_listar, los USB FAT (solo lectura) con medios_fat_listar. No
 * sale de lo de la persona: lo mas alto es «Mi unidad» y cada USB. */
#include "selector.h"
#include "rueda.h"   /* SOMA_1304_RUEDA */
#include "fb.h"
#include "sysicon.h"
#include "fs.h"
#include "unidades.h"
#include "medios.h"
#include "agent_policy.h"
#include "mem.h"
#include "idt.h"

#define SEL_CAP_MAX 4096

/* colores (los del panel y la vista previa de la barra) */
#define C_FONDO   0xFF0E1626u
#define C_CAJA    0xFF141D31u
#define C_SOBRE   0xFF1F2C4Du
#define C_BORDE   0xFF2F4670u
#define C_ACENTO  0xFF7FB2FFu
#define T_BLANCO  0x00FFFFFFu
#define T_NORMAL  0x00C9D4E8u
#define T_TENUE   0x007F8DAAu
#define T_MALO    0x00FCA5A5u
#define T_AVISO   0x00FBBF24u

static int dentro(struct sel_r r, int32_t x, int32_t y) { return r.w > 0 && x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }
static int empieza(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }
static int es_usuario(const char *r) { return empieza(r, "/usuario") && (r[8] == 0 || r[8] == '/'); }
static int es_raiz(const char *r) { return r[0] == '/' && r[1] == 0; }
/* SOMA_932_RECIENTES: lo ultimo abierto o guardado con el cuadro (en cualquier aplicacion), en /etc/recientes.conf */
static struct sel_rec g_rec; static int g_rec_leido;
static int es_recientes(const char *r) { return sel_igual_ci(r, SEL_RECIENTES); }
static void rec_lee(void)
{
    if (g_rec_leido) return;
    g_rec_leido = 1;
    static char b[SEL_REC_MAX * (SEL_RUTA_MAX + 1) + 1];
    int n = vfs_read("/etc/recientes.conf", b, sizeof b - 1);
    if (n > 0) sel_rec_lee(&g_rec, b, (uint32_t)n);
}
static void rec_guarda(void)
{
    static char b[SEL_REC_MAX * (SEL_RUTA_MAX + 1) + 1];
    uint32_t n = sel_rec_escribe(&g_rec, b, sizeof b);
    (void)vfs_write("/etc/recientes.conf", b, n);
}
static void pon_aviso(struct selector *s, const char *t, int malo) { sel_cpy(s->aviso, t, sizeof s->aviso); s->aviso_malo = malo; }

/* ---------------------------------------------------------------- leer una carpeta */
static int reserva(struct selector *s, int n)
{
    if (n > SEL_CAP_MAX) n = SEL_CAP_MAX;
    if (n < 16) n = 16;
    if (s->it && s->cap >= n) return 1;
    if (s->it) kfree(s->it);
    s->it = (struct sel_item *)kmalloc((size_t)n * sizeof *s->it);
    s->cap = s->it ? n : 0;
    return s->it != 0;
}
static void anade(struct selector *s, const char *nombre, int carpeta, uint64_t tam, uint32_t fecha, const char *destino)
{
    if (s->n >= s->cap || !nombre || !nombre[0]) return;
    if (sel_len(nombre) >= SEL_NOMBRE_MAX) return;            /* nunca un nombre cortado (como Archivos) */
    struct sel_item *it = &s->it[s->n];
    sel_cpy(it->nombre, nombre, sizeof it->nombre);
    it->carpeta = (uint8_t)(carpeta != 0); it->tam = tam; it->fecha = fecha;
    sel_cpy(it->destino, destino ? destino : "", sizeof it->destino);
    it->rec = 0;
    if (s->modo == SEL_CARPETA && !carpeta) return;           /* eligiendo carpeta: solo carpetas */
    it->vale = (uint8_t)(carpeta || s->todos || sel_ext_vale(nombre, s->ext, s->next));
    if (!carpeta && !it->vale) return;                        /* los que la aplicacion no sabe abrir no se ensenan */
    s->n++;
}
static int es_raiz_usuario_papelera(struct selector *s, const char *nombre);
static int oculto(const char *n, int attr_oculto) { return attr_oculto || n[0] == '.'; }
static void carga(struct selector *s)
{
    s->n = 0; s->sel = -1; s->desde = 0; s->busca[0] = 0;
    s->total = 0;
    if (es_recientes(s->carpeta)) {                           /* SOMA_932: los que siguen existiendo y la aplicacion sabe abrir */
        rec_lee();
        if (!reserva(s, SEL_REC_MAX + 4)) return;
        for (int k = 0; k < g_rec.n; ++k) {
            const char *r = g_rec.r[k];
            if (!es_usuario(r) && !vfs_es_usb(r)) continue;   /* solo lo tuyo (el archivo se puede tocar a mano) */
            int t = vfs_size(r); if (t < 0) continue;          /* borrado, o el USB no esta */
            int antes = s->n;
            anade(s, sel_rec_nombre(r), 0, (uint64_t)t, 0, 0);
            if (s->n > antes) s->it[antes].rec = (uint8_t)(k + 1);
        }
        return;
    }
    if (es_raiz(s->carpeta)) {                                /* lo mas alto: Mi unidad y los USB */
        if (!reserva(s, 16)) return;
        anade(s, "Mi unidad", 1, 0, 0, "/usuario");
        for (int i = 0; i < medios_n(); ++i) {
            struct medio_info mi; if (medios_info(i, &mi) || mi.tipo == MEDIO_OTRO) continue;
            anade(s, mi.etiqueta[0] ? mi.etiqueta : mi.ruta, 1, 0, 0, mi.ruta);
        }
        return;
    }
    if (medios_es_raiz(s->carpeta)) { sel_cpy(s->carpeta, "/", sizeof s->carpeta); carga(s); return; }
    if (vfs_es_usb(s->carpeta) && unid_ruta(s->carpeta, 0) < 0) {   /* USB FAT: solo lectura */
        int total = 0;
        if (medios_fat_listar(s->carpeta, 0, 0, &total) < 0) { pon_aviso(s, "Ese USB ya no est\303\241", 1); return; }
        if (!reserva(s, total + 4)) { pon_aviso(s, "Memoria insuficiente", 1); return; }
        struct fat_dirent *d = (struct fat_dirent *)kmalloc((size_t)s->cap * sizeof *d);
        if (!d) { pon_aviso(s, "Memoria insuficiente", 1); return; }
        int n = medios_fat_listar(s->carpeta, d, s->cap, &total);
        for (int i = 0; i < n; ++i) {
            if (oculto(d[i].name, (d[i].attr & 0x02) != 0)) continue;
            anade(s, d[i].name, d[i].is_dir, d[i].size, ((uint32_t)d[i].date << 16) | d[i].time, 0);
        }
        s->total = total;
        kfree(d);
    } else if (es_usuario(s->carpeta) || vfs_es_usb(s->carpeta)) {
        int total = 0;
        if (unid_listar(s->carpeta, 0, 0, &total) < 0) {
            pon_aviso(s, vfs_es_usb(s->carpeta) ? "Ese USB ya no est\303\241" : "Esa carpeta no existe", 1);
            return;
        }
        if (!reserva(s, total + 4)) { pon_aviso(s, "Memoria insuficiente", 1); return; }
        int cap = s->cap;
        struct exfat_dirent *d = (struct exfat_dirent *)kmalloc((size_t)cap * sizeof *d);
        while (!d && cap > 32) { cap /= 2; d = (struct exfat_dirent *)kmalloc((size_t)cap * sizeof *d); }
        if (!d) { pon_aviso(s, "Memoria insuficiente", 1); return; }
        int n = unid_listar(s->carpeta, d, cap, &total);
        for (int i = 0; i < n; ++i) {
            if (oculto(d[i].name, (d[i].attr & 0x02) != 0)) continue;
            if (es_raiz_usuario_papelera(s, d[i].name)) continue;
            anade(s, d[i].name, d[i].is_dir, d[i].size, d[i].mtime, 0);
        }
        s->total = total;
        kfree(d);
    } else {
        pon_aviso(s, "Aqu\303\255 no hay nada tuyo: ve a Mi unidad o a un USB", 0);
    }
    sel_ordena(s->it, s->n);
    if (s->total > s->n && s->n >= s->cap) pon_aviso(s, "Hay m\303\241s de los que caben en la lista", 0);
}

/* la Papelera de Mi unidad no se ensena (no es sitio para abrir ni guardar) */
static int es_raiz_usuario_papelera(struct selector *s, const char *nombre)
{
    return sel_igual_ci(s->carpeta, "/usuario") && sel_igual_ci(nombre, "Papelera");
}

/* ---------------------------------------------------------------- los sitios de la izquierda */
static int icono_de_carpeta(const char *n)
{
    if (sel_igual_ci(n, "Documentos")) return SI_FILE;
    if (sel_igual_ci(n, "Descargas")) return SI_GOTO;
    if (sel_igual_ci(n, "Imagenes") || sel_igual_ci(n, "Im\303\241genes") || sel_igual_ci(n, "Fotos")) return SI_IMAGE;
    if (sel_igual_ci(n, "Musica") || sel_igual_ci(n, "M\303\272sica")) return SI_MUSIC;
    if (sel_igual_ci(n, "Videos") || sel_igual_ci(n, "V\303\255deos")) return SI_FILM;
    if (sel_igual_ci(n, "Escritorio")) return SI_SCREEN;
    return SI_FOLDER;
}
static void lugar(struct selector *s, const char *nombre, const char *ruta, int icono)
{
    if (s->nlug >= SEL_LUGARES || sel_len(ruta) >= sizeof s->lug[0].ruta) return;
    sel_cpy(s->lug[s->nlug].nombre, nombre, sizeof s->lug[0].nombre);
    sel_cpy(s->lug[s->nlug].ruta, ruta, sizeof s->lug[0].ruta);
    s->lug[s->nlug].icono = icono; s->nlug++;
}
static void lugares(struct selector *s)
{
    s->nlug = 0;
    if (s->modo != SEL_CARPETA) lugar(s, "Recientes", SEL_RECIENTES, SI_TIMER);   /* SOMA_932_RECIENTES */
    lugar(s, "Mi unidad", "/usuario", SI_DISK);
    static struct exfat_dirent d[32]; int total = 0;
    int n = unid_listar("/usuario", d, 32, &total);
    /* primero las de siempre, en este orden; luego las demas carpetas de Mi unidad, hasta llenar */
    static const char *const orden[] = { "Escritorio", "Documentos", "Descargas", "Imagenes", "Im\303\241genes", "Fotos", "Musica", "M\303\272sica", "Videos", "V\303\255deos" };
    for (unsigned k = 0; k < sizeof orden / sizeof orden[0]; ++k)
        for (int i = 0; i < n; ++i) if (d[i].is_dir && sel_igual_ci(d[i].name, orden[k])) {
            char r[64]; if (sel_une("/usuario", d[i].name, r, sizeof r)) lugar(s, d[i].name, r, icono_de_carpeta(d[i].name));
        }
    int usb0 = 0;
    for (int i = 0; i < medios_n(); ++i) {
        struct medio_info mi; if (medios_info(i, &mi) || mi.tipo == MEDIO_OTRO) continue;
        if (s->nlug >= SEL_LUGARES) break;
        lugar(s, mi.etiqueta[0] ? mi.etiqueta : mi.ruta, mi.ruta, SI_DISK); usb0 = 1;
    }
    (void)usb0;
}

/* ---------------------------------------------------------------- abrir y cerrar */
/* SOMA_930_GRABADORA: sube con cada cambio de cualquier cuadro (abrir, cerrar, clic, tecla, rueda, arrastre). Las aplicaciones que
 * solo se repintan cuando cambia su version (gui_fotograma) la mezclan en ella; sin esto, abrir el cuadro no se veia. */
static uint32_t g_sel_gen;
uint32_t selector_gen(void) { return g_sel_gen; }
void selector_abre(struct selector *s, int modo, const char *titulo, const char *carpeta, const char *nombre, const char *exts)
{
    struct sel_item *it = s->it; int cap = s->cap;
    ++g_sel_gen;
    for (uint32_t i = 0; i < sizeof *s; ++i) ((uint8_t *)s)[i] = 0;
    s->it = it; s->cap = cap;                                  /* la lista se reutiliza */
    s->activo = 1; s->modo = modo;
    sel_cpy(s->titulo, titulo && titulo[0] ? titulo : (modo == SEL_GUARDAR ? "Guardar como" : modo == SEL_CARPETA ? "Elegir una carpeta" : "Abrir"), sizeof s->titulo);
    s->next = sel_exts(exts, s->ext, SEL_EXTS_MAX);
    const char *c = carpeta && carpeta[0] ? carpeta : "/usuario/Documentos";
    sel_cpy(s->carpeta, c, sizeof s->carpeta);
    if (!es_usuario(s->carpeta) && !vfs_es_usb(s->carpeta)) sel_cpy(s->carpeta, "/usuario/Documentos", sizeof s->carpeta);
    if (modo == SEL_GUARDAR && nombre) { sel_cpy(s->nombre, nombre, sizeof s->nombre); s->nlen = sel_len(s->nombre); }
    s->foco_nombre = modo == SEL_GUARDAR;
    s->ult_i = -1;
    lugares(s);
    carga(s);
    if (!s->n && s->aviso_malo && es_usuario(s->carpeta) && !sel_igual_ci(s->carpeta, "/usuario")) {   /* la de partida no esta: Mi unidad */
        sel_cpy(s->carpeta, "/usuario", sizeof s->carpeta); s->aviso[0] = 0; s->aviso_malo = 0; carga(s);
    }
}
int selector_activo(const struct selector *s) { return s && s->activo; }
const char *selector_ruta(const struct selector *s) { return s->ruta; }
void selector_cierra(struct selector *s)
{
    s->activo = 0; ++g_sel_gen;
    if (s->it) { kfree(s->it); s->it = 0; s->cap = 0; }
    s->n = 0;
}
static void ve_a(struct selector *s, const char *ruta)
{
    if (!ruta || !ruta[0]) return;
    sel_cpy(s->carpeta, ruta, sizeof s->carpeta);
    s->aviso[0] = 0; s->aviso_malo = 0; s->carpeta_nueva = 0; s->confirma = 0;
    carga(s);
}
static void sube(struct selector *s)
{
    if (es_raiz(s->carpeta)) return;
    if (es_recientes(s->carpeta)) { ve_a(s, "/usuario"); return; }   /* SOMA_932 */
    char r[SEL_RUTA_MAX]; sel_cpy(r, s->carpeta, sizeof r);
    if (sel_igual_ci(r, "/usuario") || medios_es_raiz(r)) { ve_a(s, "/"); return; }
    for (int i = 0; i < medios_n(); ++i) {                    /* la raiz de un USB: arriba, lo mas alto */
        struct medio_info mi; if (!medios_info(i, &mi) && sel_igual_ci(mi.ruta, r)) { ve_a(s, "/"); return; }
    }
    sel_sube(r);
    if (sel_igual_ci(r, "/usb")) sel_cpy(r, "/", sizeof r);
    ve_a(s, r);
}

/* ---------------------------------------------------------------- aceptar */
static int puede_guardar_en(const char *carpeta)
{
    if (es_raiz(carpeta) || medios_es_raiz(carpeta)) return 0;
    if (vfs_es_usb(carpeta) && unid_ruta(carpeta, 0) < 0) return 0;      /* USB FAT: solo lectura */
    return usuario_ruta_escribible(carpeta);
}
static int existe(const char *ruta) { return vfs_size(ruta) >= 0; }
static int termina(struct selector *s, const char *ruta)
{
    if (s->modo != SEL_CARPETA) { rec_lee(); sel_rec_usa(&g_rec, ruta); rec_guarda(); }   /* SOMA_932_RECIENTES */
    sel_cpy(s->ruta, ruta, sizeof s->ruta);
    selector_cierra(s);
    return SEL_LISTO;
}
static void abre_carpeta(struct selector *s, int i)
{
    char r[SEL_RUTA_MAX];
    if (s->it[i].destino[0]) { ve_a(s, s->it[i].destino); return; }
    if (sel_une(s->carpeta, s->it[i].nombre, r, sizeof r)) ve_a(s, r);
    else pon_aviso(s, "La ruta es demasiado larga", 1);
}
static int crea_carpeta(struct selector *s)
{
    char nom[SEL_NOMBRE_MAX], r[SEL_RUTA_MAX];
    int e = sel_nombre_final(s->nombre, s->ext, 0, nom, sizeof nom);
    if (e != SEL_NOM_BIEN) { pon_aviso(s, sel_nombre_error(e), 1); return SEL_SIGUE; }
    if (!puede_guardar_en(s->carpeta)) { pon_aviso(s, "Aqu\303\255 no se pueden crear carpetas: elige Mi unidad o un USB", 1); return SEL_SIGUE; }
    if (!sel_une(s->carpeta, nom, r, sizeof r)) { pon_aviso(s, "La ruta es demasiado larga", 1); return SEL_SIGUE; }
    if (vfs_unid_mkdir(r) < 0) { pon_aviso(s, "No se pudo crear la carpeta", 1); return SEL_SIGUE; }
    s->carpeta_nueva = 0;
    sel_cpy(s->nombre, s->nombre_guardado, sizeof s->nombre); s->nlen = sel_len(s->nombre);
    ve_a(s, r);
    pon_aviso(s, "Carpeta creada", 0);
    return SEL_SIGUE;
}
/* SOMA_932: al guardar, uno de Recientes lleva a su carpeta con su nombre puesto (y elegido en la lista) */
static void rec_a_su_carpeta(struct selector *s, int i)
{
    int k = s->it[i].rec - 1; if (k < 0 || k >= g_rec.n) return;
    char car[SEL_RUTA_MAX], nom[SEL_NOMBRE_MAX];
    sel_rec_carpeta(g_rec.r[k], car, sizeof car); sel_cpy(nom, sel_rec_nombre(g_rec.r[k]), sizeof nom);
    ve_a(s, car);
    sel_cpy(s->nombre, nom, sizeof s->nombre); s->nlen = sel_len(s->nombre);
    for (int j = 0; j < s->n; ++j) if (sel_igual_ci(s->it[j].nombre, nom)) { s->sel = j; s->desde = sel_desde_para(j, s->desde, s->caben, s->n); break; }
}
static int acepta(struct selector *s)
{
    if (s->carpeta_nueva) return crea_carpeta(s);
    if (s->modo == SEL_CARPETA) {                             /* la carpeta en la que se esta (con una elegida en la lista, esa) */
        char r[SEL_RUTA_MAX];
        if (s->sel >= 0 && s->sel < s->n && !s->it[s->sel].destino[0] && sel_une(s->carpeta, s->it[s->sel].nombre, r, sizeof r)) return termina(s, r);
        if (s->sel >= 0 && s->sel < s->n && s->it[s->sel].destino[0]) { ve_a(s, s->it[s->sel].destino); return SEL_SIGUE; }
        if (es_raiz(s->carpeta)) { pon_aviso(s, "Entra en Mi unidad o en un USB", 0); return SEL_SIGUE; }
        return termina(s, s->carpeta);
    }
    if (s->modo == SEL_ABRIR) {
        if (s->sel < 0 || s->sel >= s->n) { pon_aviso(s, "Elige un archivo", 0); return SEL_SIGUE; }
        if (s->it[s->sel].carpeta) { abre_carpeta(s, s->sel); return SEL_SIGUE; }
        if (s->it[s->sel].rec && s->it[s->sel].rec <= g_rec.n) return termina(s, g_rec.r[s->it[s->sel].rec - 1]);   /* SOMA_932 */
        char r[SEL_RUTA_MAX];
        if (!sel_une(s->carpeta, s->it[s->sel].nombre, r, sizeof r)) { pon_aviso(s, "La ruta es demasiado larga", 1); return SEL_SIGUE; }
        return termina(s, r);
    }
    if (es_recientes(s->carpeta)) {                           /* SOMA_932: guardar aqui no: a la carpeta del elegido, con su nombre */
        if (s->sel >= 0 && s->sel < s->n && s->it[s->sel].rec) { rec_a_su_carpeta(s, s->sel); return SEL_SIGUE; }
        pon_aviso(s, "Elige uno de la lista o una carpeta de Mi unidad", 0); return SEL_SIGUE;
    }
    /* guardar: con la lista en una carpeta elegida y el nombre vacio, Intro entra en ella */
    if (!s->foco_nombre && s->sel >= 0 && s->sel < s->n && s->it[s->sel].carpeta) { abre_carpeta(s, s->sel); return SEL_SIGUE; }
    char nom[SEL_NOMBRE_MAX], r[SEL_RUTA_MAX];
    int e = sel_nombre_final(s->nombre, s->ext, s->next, nom, sizeof nom);
    if (e != SEL_NOM_BIEN) { pon_aviso(s, sel_nombre_error(e), 1); s->foco_nombre = 1; return SEL_SIGUE; }
    if (!puede_guardar_en(s->carpeta)) { pon_aviso(s, "Aqu\303\255 no se puede guardar: elige Mi unidad o un USB", 1); return SEL_SIGUE; }
    if (!sel_une(s->carpeta, nom, r, sizeof r)) { pon_aviso(s, "La ruta es demasiado larga", 1); return SEL_SIGUE; }
    for (int i = 0; i < s->n; ++i) if (s->it[i].carpeta && sel_igual_ci(s->it[i].nombre, nom)) { pon_aviso(s, "Ya hay una carpeta con ese nombre", 1); return SEL_SIGUE; }
    if (!s->confirma && existe(r)) { s->confirma = 1; sel_cpy(s->ruta, r, sizeof s->ruta); return SEL_SIGUE; }
    return termina(s, r);
}

/* ---------------------------------------------------------------- dibujo */
static int icono_de(const struct sel_item *it)
{
    if (it->carpeta) return it->destino[0] ? SI_DISK : icono_de_carpeta(it->nombre);
    const char *e = sel_ext_de(it->nombre);
    static const char *const img[] = { "png", "jpg", "jpeg", "gif", "bmp", "webp", "svg", "ico", 0 };
    static const char *const son[] = { "mp3", "wav", "ogg", "flac", "m4a", "opus", "mid", "midi", "abc", 0 };
    static const char *const vid[] = { "mp4", "mkv", "webm", "avi", "mov", "m4v", 0 };
    static const char *const cod[] = { "c", "h", "py", "js", "s", "asm", "sh", "json", "html", "css", "tex", "soma", 0 };
    static const char *const txt[] = { "txt", "md", "csv", "log", "conf", "ini", 0 };
    for (int i = 0; img[i]; ++i) if (sel_igual_ci(e, img[i])) return SI_IMAGE;
    for (int i = 0; son[i]; ++i) if (sel_igual_ci(e, son[i])) return SI_MUSIC;
    for (int i = 0; vid[i]; ++i) if (sel_igual_ci(e, vid[i])) return SI_FILM;
    for (int i = 0; cod[i]; ++i) if (sel_igual_ci(e, cod[i])) return SI_FILE_CODE;
    (void)txt;                                                 /* el texto, con el icono de archivo (SI_TXT es un color) */
    return SI_FILE;
}
static void tam_texto(uint64_t b, char *o)
{
    static const char *const u[] = { "B", "KB", "MB", "GB", "TB" };
    int k = 0; uint64_t d = 1;
    while (k < 4 && b >= d * 1024u) { d *= 1024u; ++k; }
    uint64_t ent = b / d, dec = k ? (b % d) * 10u / d : 0;
    char t[24]; int n = 0;
    do { t[n++] = (char)('0' + ent % 10); ent /= 10; } while (ent);
    int p = 0; while (n) o[p++] = t[--n];
    if (k && p < 3) { o[p++] = ','; o[p++] = (char)('0' + dec); }
    o[p++] = ' '; for (const char *x = u[k]; *x; ++x) o[p++] = *x; o[p] = 0;
}
static void boton(struct sel_r r, const char *t, int principal, int32_t mx, int32_t my)
{
    int hov = dentro(r, mx, my);
    fb_fill_rrect_aa(r.x, r.y, r.w, r.h, 8, principal ? (hov ? 0xFF3B82F6u : 0xFF2563EBu) : (hov ? C_SOBRE : C_CAJA));
    if (!principal) fb_stroke_rrect_aa(r.x, r.y, r.w, r.h, 8, C_BORDE);
    si_text_c(r.x, r.y, r.w, r.h, t, 13, T_BLANCO, principal);
}
void selector_dibuja(struct selector *s, int32_t x, int32_t y, int32_t w, int32_t h, int32_t mx, int32_t my)
{
    if (!s->activo) return;
    fb_fill_rrect_aa(x, y, w, h, 0, 0x99000000u);             /* lo de debajo, oscurecido */
    int32_t cw = w - 32 < 820 ? w - 32 : 820, ch = h - 32 < 560 ? h - 32 : 560;
    if (cw < 360) cw = w;
    if (ch < 300) ch = h;
    struct sel_r c = { x + (w - cw) / 2 + s->off_x, y + (h - ch) / 2 + s->off_y, cw, ch };
    if (c.x + c.w > x + w) c.x = x + w - c.w;                 /* SOMA_930: movido, pero siempre dentro de la ventana */
    if (c.y + c.h > y + h) c.y = y + h - c.h;
    if (c.x < x) c.x = x;
    if (c.y < y) c.y = y;
    s->off_x = c.x - (x + (w - cw) / 2); s->off_y = c.y - (y + (h - ch) / 2);
    s->caja = c;
    { struct sel_r cab = { c.x, c.y, c.w - 48, 44 }; s->cabecera = cab; }
    fb_fill_rrect_aa(c.x, c.y, c.w, c.h, 12, C_FONDO);
    fb_stroke_rrect_aa(c.x, c.y, c.w, c.h, 12, C_BORDE);
    /* cabecera */
    si_icon(s->modo == SEL_GUARDAR ? SI_SAVE : SI_FOLDER, c.x + 26, c.y + 24, 18, 0x0094C8FFu);
    si_text_fit(c.x + 44, c.y + 6, 36, s->titulo, c.w - 100, 16, T_BLANCO, 1);
    struct sel_r x_ = { c.x + c.w - 42, c.y + 8, 32, 32 }; s->cerrar = x_;
    if (dentro(x_, mx, my)) fb_fill_rrect_aa(x_.x, x_.y, x_.w, x_.h, 8, C_SOBRE);
    si_icon(SI_CLOSE, x_.x + 16, x_.y + 16, 13, 0x00AFC2E0u);
    /* barra: subir, migas, carpeta nueva */
    int32_t by = c.y + 48, bh = 34;
    struct sel_r up = { c.x + 14, by, 34, bh }; s->subir = up;
    int arriba = !es_raiz(s->carpeta);
    fb_fill_rrect_aa(up.x, up.y, up.w, up.h, 8, arriba && dentro(up, mx, my) ? C_SOBRE : C_CAJA);
    fb_stroke_rrect_aa(up.x, up.y, up.w, up.h, 8, C_BORDE);
    si_icon(SI_PREV, up.x + 17, up.y + 17, 13, arriba ? T_NORMAL : T_TENUE);
    s->nueva.w = 0;
    int32_t mig_fin = c.x + c.w - 14;
    if ((s->modo == SEL_GUARDAR || s->modo == SEL_CARPETA) && puede_guardar_en(s->carpeta)) {
        struct sel_r nv = { c.x + c.w - 14 - 132, by, 132, bh }; s->nueva = nv; mig_fin = nv.x - 8;
        fb_fill_rrect_aa(nv.x, nv.y, nv.w, nv.h, 8, dentro(nv, mx, my) || s->carpeta_nueva ? C_SOBRE : C_CAJA);
        fb_stroke_rrect_aa(nv.x, nv.y, nv.w, nv.h, 8, C_BORDE);
        si_icon(SI_PLUS, nv.x + 16, nv.y + 17, 12, 0x0094C8FFu);
        si_text(nv.x + 30, nv.y, nv.h, "Nueva carpeta", 12, T_NORMAL, 0);
    }
    struct sel_r mg = { up.x + up.w + 8, by, mig_fin - (up.x + up.w + 8), bh };
    fb_fill_rrect_aa(mg.x, mg.y, mg.w, mg.h, 8, 0xFF0A1020u);
    fb_stroke_rrect_aa(mg.x, mg.y, mg.w, mg.h, 8, C_BORDE);
    if (es_recientes(s->carpeta)) { s->nmigas = 0; si_text_fit(mg.x + 13, mg.y, mg.h, "Recientes", mg.w - 20, 13, T_BLANCO, 1); }   /* SOMA_932 */
    else {   /* las migas: «Equipo › Mi unidad › Documentos»; si no caben, las primeras se cambian por «…» */
        uint32_t ini[10], fin[10]; int m = sel_migas(s->carpeta, 10, ini, fin);
        const char *nom[10]; char buf[10][SEL_NOMBRE_MAX]; int32_t ancho[10], total = 0;
        for (int i = 0; i < m; ++i) {
            if (i == 0) nom[i] = "Equipo";
            else if (i == 1 && sel_igual_ci(s->carpeta + ini[1], "usuario") == 0 && fin[1] - ini[1] == 7 && empieza(s->carpeta + ini[1], "usuario")) nom[i] = "Mi unidad";
            else { uint32_t L = fin[i] - ini[i]; if (L >= SEL_NOMBRE_MAX) L = SEL_NOMBRE_MAX - 1; for (uint32_t k = 0; k < L; ++k) buf[i][k] = s->carpeta[ini[i] + k]; buf[i][L] = 0; nom[i] = buf[i]; }
            if (i == 1 && empieza(s->carpeta, "/usb")) nom[i] = 0;                  /* "/usb" no es un sitio: se salta */
            ancho[i] = nom[i] ? si_text_w(nom[i], 13, i == m - 1) + 14 : 0;
            int32_t t = ancho[i] > 200 ? 200 : ancho[i]; ancho[i] = t; total += t + (nom[i] ? 14 : 0);
        }
        int primera = 0;
        while (primera < m - 1 && total > mg.w - 40) { total -= ancho[primera] + (nom[primera] ? 14 : 0); ++primera; }
        int32_t px = mg.x + 6; s->nmigas = 0;
        if (primera) { si_text(px, mg.y, mg.h, "\342\200\246", 13, T_TENUE, 0); px += 16; }
        for (int i = primera; i < m && s->nmigas < 10; ++i) {
            if (!nom[i]) continue;
            struct sel_r r = { px, mg.y + 4, ancho[i], mg.h - 8 };
            int ult = i == m - 1, hov = !ult && dentro(r, mx, my);
            if (hov) fb_fill_rrect_aa(r.x, r.y, r.w, r.h, 6, C_SOBRE);
            si_text_fit(r.x + 7, mg.y, mg.h, nom[i], r.w - 10, 13, ult ? T_BLANCO : T_NORMAL, ult);
            s->miga[s->nmigas] = r;
            uint32_t L = fin[i]; if (L >= SEL_RUTA_MAX) L = SEL_RUTA_MAX - 1;
            for (uint32_t k = 0; k < L; ++k) s->miga_ruta[s->nmigas][k] = s->carpeta[k];
            s->miga_ruta[s->nmigas][L] = 0;
            s->nmigas++;
            px += r.w;
            if (!ult) { si_text(px + 2, mg.y, mg.h, "\342\200\272", 13, T_TENUE, 0); px += 14; }
        }
    }
    /* los sitios */
    int32_t cuerpo_y = by + bh + 12, pie_h = s->modo == SEL_GUARDAR || s->carpeta_nueva ? 104 : 64;
    int32_t cuerpo_h = c.y + c.h - pie_h - cuerpo_y;
    int32_t lw = c.w >= 700 ? 178 : c.w >= 540 ? 146 : 0;     /* los sitios, si hay anchura */
    struct sel_r lg = { c.x + 14, cuerpo_y, lw, cuerpo_h }; s->lugares = lg;
    if (lw) {
        for (int i = 0; i < s->nlug; ++i) {
            struct sel_r r = { lg.x, lg.y + i * 34, lg.w, 32 };
            if (r.y + r.h > lg.y + lg.h) break;
            int act = sel_igual_ci(s->carpeta, s->lug[i].ruta), hov = dentro(r, mx, my);
            if (act || hov) fb_fill_rrect_aa(r.x, r.y, r.w, r.h, 8, act ? C_SOBRE : 0xFF172238u);
            si_icon(s->lug[i].icono, r.x + 18, r.y + 16, 14, act ? 0x0094C8FFu : 0x007F9BC8u);
            si_text_fit(r.x + 36, r.y, r.h, s->lug[i].nombre, r.w - 42, 13, act ? T_BLANCO : T_NORMAL, act);
        }
    }
    /* la lista */
    struct sel_r ls = { lg.x + lw + (lw ? 12 : 0), cuerpo_y, c.x + c.w - 14 - (lg.x + lw + (lw ? 12 : 0)), cuerpo_h };
    s->lista = ls;
    fb_fill_rrect_aa(ls.x, ls.y, ls.w, ls.h, 8, 0xFF0A1020u);
    fb_stroke_rrect_aa(ls.x, ls.y, ls.w, ls.h, 8, !s->foco_nombre ? 0xFF3B5A8Cu : C_BORDE);
    s->fila_h = 30; s->caben = (ls.h - 8) / s->fila_h; if (s->caben < 1) s->caben = 1;
    if (s->desde > s->n - s->caben) s->desde = s->n - s->caben;
    if (s->desde < 0) s->desde = 0;
    fb_set_clip(ls.x + 1, ls.y + 1, ls.w - 2, ls.h - 2);
    if (!s->n && es_recientes(s->carpeta)) si_text_c(ls.x, ls.y, ls.w, ls.h, "A\303\272n no has abierto ni guardado nada de este tipo", 13, T_TENUE, 0);   /* SOMA_932 */
    else if (!s->n) si_text_c(ls.x, ls.y, ls.w, ls.h, s->next && !s->todos && !es_raiz(s->carpeta) ? "Aqu\303\255 no hay carpetas ni archivos de este tipo" : "Carpeta vac\303\255a", 13, T_TENUE, 0);
    for (int k = 0; k < s->caben + 1; ++k) {
        int i = s->desde + k; if (i >= s->n) break;
        const struct sel_item *it = &s->it[i];
        struct sel_r r = { ls.x + 4, ls.y + 4 + k * s->fila_h, ls.w - 8 - (s->n > s->caben ? 8 : 0), s->fila_h - 2 };
        int hov = dentro(r, mx, my);
        if (i == s->sel) fb_fill_rrect_aa(r.x, r.y, r.w, r.h, 6, 0xFF24406Eu);
        else if (hov) fb_fill_rrect_aa(r.x, r.y, r.w, r.h, 6, 0xFF151F35u);
        si_icon(icono_de(it), r.x + 16, r.y + r.h / 2, 14, it->carpeta ? 0x00F5C451u : 0x0094C8FFu);
        int32_t tw = r.w - 40 - (it->carpeta ? 0 : 90);
        si_text_fit(r.x + 34, r.y, r.h, it->nombre, tw, 13, i == s->sel ? T_BLANCO : T_NORMAL, 0);
        if (!it->carpeta) { char t[24]; tam_texto(it->tam, t); si_text_r(r.x + r.w - 10, r.y, r.h, t, 12, T_TENUE, 0); }
    }
    if (s->n > s->caben) {                                    /* la barra de desplazamiento */
        int32_t th = (ls.h - 8) * s->caben / s->n; if (th < 24) th = 24;
        int32_t ty = ls.y + 4 + (int32_t)((int64_t)(ls.h - 8 - th) * s->desde / (s->n - s->caben));
        fb_fill_rrect_aa(ls.x + ls.w - 9, ty, 5, th, 2, 0xFF3B5A8Cu);
    }
    fb_reset_clip();
    /* el pie */
    int32_t py = c.y + c.h - pie_h;
    s->campo.w = 0; s->todos_r.w = 0;
    if (s->modo == SEL_GUARDAR || s->carpeta_nueva) {
        const char *lab = s->carpeta_nueva ? "Nombre de la carpeta nueva" : "Nombre";
        si_text(c.x + 16, py + 4, 20, lab, 12, T_TENUE, 0);
        struct sel_r f = { c.x + 14, py + 26, c.w - 28, 34 }; s->campo = f;
        fb_fill_rrect_aa(f.x, f.y, f.w, f.h, 8, 0xFF070C18u);
        fb_stroke_rrect_aa(f.x, f.y, f.w, f.h, 8, s->foco_nombre ? C_ACENTO : C_BORDE);
        si_text_fit(f.x + 12, f.y, f.h, s->nombre, f.w - 24, 14, T_BLANCO, 0);
        if (s->foco_nombre && ((timer_get_uptime_ms() / 500u) & 1u) == 0) {
            int32_t tw = si_text_w(s->nombre, 14, 0); if (tw > f.w - 26) tw = f.w - 26;
            fb_fill_rect((uint32_t)(f.x + 13 + tw), (uint32_t)(f.y + 8), 2, (uint32_t)(f.h - 16), 0x007FB2FFu);
        }
        py += 62;
    }
    int32_t okw = s->modo == SEL_CARPETA ? 150 : 120;
    struct sel_r ok = { c.x + c.w - 14 - okw, py + 10, okw, 36 }, ca = { ok.x - 8 - 110, py + 10, 110, 36 };
    s->ok = ok; s->cancelar = ca;
    const char *t_ok = s->carpeta_nueva ? "Crear" : s->modo == SEL_CARPETA ? "Elegir carpeta" : s->modo == SEL_GUARDAR ? "Guardar" : (s->sel >= 0 && s->sel < s->n && s->it[s->sel].carpeta ? "Abrir carpeta" : "Abrir");
    boton(ca, "Cancelar", 0, mx, my);
    boton(ok, t_ok, 1, mx, my);
    int32_t ax = c.x + 16, aw = ca.x - 12 - ax;
    if (s->next && !s->carpeta_nueva) {                       /* «Todos los archivos» */
        struct sel_r tr = { ax, py + 16, 24 + si_text_w("Todos los archivos", 12, 0) + 8, 24 }; s->todos_r = tr;
        fb_fill_rrect_aa(tr.x, tr.y + 4, 16, 16, 4, s->todos ? 0xFF2563EBu : 0xFF0A1020u);
        fb_stroke_rrect_aa(tr.x, tr.y + 4, 16, 16, 4, s->todos ? 0xFF2563EBu : C_BORDE);
        if (s->todos) si_icon(SI_CHECK, tr.x + 8, tr.y + 12, 10, T_BLANCO);
        si_text(tr.x + 24, tr.y, tr.h, "Todos los archivos", 12, T_NORMAL, 0);
        ax += tr.w + 12; aw = ca.x - 12 - ax;
    }
    if (s->aviso[0]) si_text_fit(ax, py + 10, 36, s->aviso, aw, 12, s->aviso_malo ? T_MALO : T_AVISO, 0);
    /* pisar un archivo: preguntar */
    s->si.w = s->no.w = 0;
    if (s->confirma) {
        fb_fill_rrect_aa(c.x, c.y, c.w, c.h, 12, 0xB0000000u);
        int32_t qw = c.w - 80 < 460 ? c.w - 80 : 460, qh = 150;
        struct sel_r q = { c.x + (c.w - qw) / 2, c.y + (c.h - qh) / 2, qw, qh };
        fb_fill_rrect_aa(q.x, q.y, q.w, q.h, 12, C_CAJA);
        fb_stroke_rrect_aa(q.x, q.y, q.w, q.h, 12, 0xFF3B5A8Cu);
        const char *nom = s->ruta; for (const char *p = s->ruta; *p; ++p) if (*p == '/') nom = p + 1;
        si_text_fit(q.x + 18, q.y + 14, 26, "Ya existe un archivo con ese nombre", q.w - 36, 15, T_BLANCO, 1);
        si_text_fit(q.x + 18, q.y + 42, 22, nom, q.w - 36, 13, T_NORMAL, 0);
        si_text_fit(q.x + 18, q.y + 64, 22, "\302\277Quieres reemplazarlo?", q.w - 36, 13, T_TENUE, 0);
        struct sel_r si = { q.x + q.w - 18 - 120, q.y + q.h - 50, 120, 34 }, no = { si.x - 8 - 110, si.y, 110, 34 };
        s->si = si; s->no = no;
        boton(no, "Cancelar", 0, mx, my);
        fb_fill_rrect_aa(si.x, si.y, si.w, si.h, 8, dentro(si, mx, my) ? 0xFFEF4444u : 0xFFDC2626u);
        si_text_c(si.x, si.y, si.w, si.h, "Reemplazar", 13, T_BLANCO, 1);
    }
    fb_damage(x, y, w, h);
}

/* ---------------------------------------------------------------- raton */
int selector_clic(struct selector *s, int32_t mx, int32_t my)
{
    ++g_sel_gen;
    if (!s->activo) return SEL_NADA;
    if (s->confirma) {
        if (dentro(s->si, mx, my)) { char r[SEL_RUTA_MAX]; sel_cpy(r, s->ruta, sizeof r); s->confirma = 0; return termina(s, r); }
        if (dentro(s->no, mx, my)) { s->confirma = 0; s->ruta[0] = 0; }
        return SEL_SIGUE;
    }
    if (dentro(s->cerrar, mx, my) || dentro(s->cancelar, mx, my)) {
        if (s->carpeta_nueva && dentro(s->cancelar, mx, my)) { s->carpeta_nueva = 0; sel_cpy(s->nombre, s->nombre_guardado, sizeof s->nombre); s->nlen = sel_len(s->nombre); s->aviso[0] = 0; return SEL_SIGUE; }
        s->ruta[0] = 0; selector_cierra(s); return SEL_CANCELADO;
    }
    if (!dentro(s->caja, mx, my)) return SEL_SIGUE;           /* fuera del cuadro: nada (es modal) */
    if (dentro(s->cabecera, mx, my)) {                        /* SOMA_930: agarrar la cabecera para moverlo */
        s->arr = 1; s->arr_mx = mx; s->arr_my = my; s->arr_ox = s->off_x; s->arr_oy = s->off_y;
        return SEL_SIGUE;
    }
    s->aviso[0] = 0;
    if (dentro(s->ok, mx, my)) return acepta(s);
    if (dentro(s->subir, mx, my)) { sube(s); return SEL_SIGUE; }
    if (dentro(s->nueva, mx, my)) {
        if (!s->carpeta_nueva) { sel_cpy(s->nombre_guardado, s->nombre, sizeof s->nombre_guardado); s->carpeta_nueva = 1; s->nombre[0] = 0; s->nlen = 0; s->foco_nombre = 1; }
        return SEL_SIGUE;
    }
    if (dentro(s->todos_r, mx, my)) { s->todos = !s->todos; carga(s); return SEL_SIGUE; }
    if (dentro(s->campo, mx, my)) { s->foco_nombre = 1; return SEL_SIGUE; }
    for (int i = 0; i < s->nmigas; ++i) if (dentro(s->miga[i], mx, my)) {
        const char *r = s->miga_ruta[i];
        if (!sel_igual_ci(r, s->carpeta)) ve_a(s, r[0] ? r : "/");
        return SEL_SIGUE;
    }
    if (dentro(s->lugares, mx, my)) {
        int i = (my - s->lugares.y) / 34;
        if (i >= 0 && i < s->nlug && my - s->lugares.y - i * 34 < 32) ve_a(s, s->lug[i].ruta);
        return SEL_SIGUE;
    }
    if (dentro(s->lista, mx, my)) {
        if (s->modo == SEL_GUARDAR) s->foco_nombre = 0;
        int i = sel_fila_en(my, s->lista.y + 4, s->fila_h, s->desde, s->n, s->lista.h - 8);
        if (i < 0) { s->sel = -1; return SEL_SIGUE; }
        uint64_t now = timer_get_uptime_ms();
        int doble = i == s->ult_i && now - s->ult_clic < 450u;
        s->ult_i = i; s->ult_clic = now; s->sel = i;
        if (s->modo == SEL_GUARDAR && s->it[i].rec && !s->carpeta_nueva) { rec_a_su_carpeta(s, i); return SEL_SIGUE; }   /* SOMA_932 */
        if (s->modo == SEL_GUARDAR && !s->it[i].carpeta && !s->carpeta_nueva) {   /* un archivo: su nombre, para pisarlo */
            sel_cpy(s->nombre, s->it[i].nombre, sizeof s->nombre); s->nlen = sel_len(s->nombre);
        }
        if (doble) {
            s->ult_i = -1;
            if (s->it[i].carpeta) { abre_carpeta(s, i); return SEL_SIGUE; }
            if (s->modo == SEL_GUARDAR) s->foco_nombre = 1;
            return acepta(s);
        }
        return SEL_SIGUE;
    }
    return SEL_SIGUE;
}
int selector_arrastra(struct selector *s, int32_t mx, int32_t my, int held)
{
    if (!s->activo || !s->arr) return 0;
    if (!held) { s->arr = 0; return 0; }
    int32_t ox = s->arr_ox + (mx - s->arr_mx), oy = s->arr_oy + (my - s->arr_my);
    if (ox == s->off_x && oy == s->off_y) return 0;
    s->off_x = ox; s->off_y = oy; ++g_sel_gen;                            /* selector_dibuja lo deja dentro de la ventana */
    return 1;
}
int selector_rueda(struct selector *s, int pasos)
{
    ++g_sel_gen;
    if (!s->activo) return SEL_NADA;
    s->desde -= rueda_filas(-pasos, 3);
    if (s->desde > s->n - s->caben) s->desde = s->n - s->caben;
    if (s->desde < 0) s->desde = 0;
    return SEL_SIGUE;
}

/* ---------------------------------------------------------------- teclado: 16/14 arriba y abajo, 28/29 paginas, 1/5 inicio y fin,
 * 8 y 127 borrar, \r Intro, 27 Esc, \t cambiar entre la lista y el nombre */
static void mueve(struct selector *s, int d)
{
    if (!s->n) return;
    int i = s->sel < 0 ? (d > 0 ? 0 : s->n - 1) : s->sel + d;
    if (i < 0) i = 0;
    if (i >= s->n) i = s->n - 1;
    s->sel = i;
    s->desde = sel_desde_para(i, s->desde, s->caben, s->n);
    if (s->modo == SEL_GUARDAR && !s->it[i].carpeta && !s->carpeta_nueva) { sel_cpy(s->nombre, s->it[i].nombre, sizeof s->nombre); s->nlen = sel_len(s->nombre); }
}
int selector_tecla(struct selector *s, char c)
{
    ++g_sel_gen;
    if (!s->activo) return SEL_NADA;
    uint8_t u = (uint8_t)c;
    if (s->confirma) {
        if (c == 27) { s->confirma = 0; s->ruta[0] = 0; return SEL_SIGUE; }
        if (c == '\r' || c == '\n') { char r[SEL_RUTA_MAX]; sel_cpy(r, s->ruta, sizeof r); s->confirma = 0; return termina(s, r); }
        return SEL_SIGUE;
    }
    if (c == 27) {
        if (s->carpeta_nueva) { s->carpeta_nueva = 0; sel_cpy(s->nombre, s->nombre_guardado, sizeof s->nombre); s->nlen = sel_len(s->nombre); s->aviso[0] = 0; return SEL_SIGUE; }
        s->ruta[0] = 0; selector_cierra(s); return SEL_CANCELADO;
    }
    if ((c == '\r' || c == '\n') && s->modo == SEL_CARPETA && !s->carpeta_nueva && s->sel >= 0 && s->sel < s->n) { abre_carpeta(s, s->sel); return SEL_SIGUE; }   /* Intro entra; el boton elige */
    if (c == '\r' || c == '\n') { s->aviso[0] = 0; return acepta(s); }
    if (c == '\t') { if (s->modo == SEL_GUARDAR || s->carpeta_nueva) s->foco_nombre = !s->foco_nombre; return SEL_SIGUE; }
    if (c == 16) { s->foco_nombre = s->carpeta_nueva; mueve(s, -1); return SEL_SIGUE; }
    if (c == 14) { s->foco_nombre = s->carpeta_nueva; mueve(s, 1); return SEL_SIGUE; }
    if (c == 28) { mueve(s, -(s->caben - 1 > 0 ? s->caben - 1 : 1)); return SEL_SIGUE; }
    if (c == 29) { mueve(s, s->caben - 1 > 0 ? s->caben - 1 : 1); return SEL_SIGUE; }
    int escribe = s->foco_nombre && (s->modo == SEL_GUARDAR || s->carpeta_nueva);
    if (c == 8 || u == 127) {
        if (escribe) {
            if (s->nlen) { uint32_t n = s->nlen - 1; while (n > 0 && ((uint8_t)s->nombre[n] & 0xC0) == 0x80) --n; s->nlen = n; s->nombre[n] = 0; }
        } else sube(s);
        return SEL_SIGUE;
    }
    if (!escribe && (c == 1 || c == 5)) { if (s->n) mueve(s, c == 1 ? -s->n : s->n); return SEL_SIGUE; }
    if (escribe && c == 1) { s->nombre[0] = 0; s->nlen = 0; return SEL_SIGUE; }      /* Ctrl+A: vaciar */
    if (u >= 32 && u != 127) {
        if (escribe) {
            if (c == '/' || c == '\\') { pon_aviso(s, "El nombre no puede llevar / ni \\", 1); return SEL_SIGUE; }
            if (s->nlen + 1 < sizeof s->nombre) { s->nombre[s->nlen++] = c; s->nombre[s->nlen] = 0; }
            s->aviso[0] = 0;
            return SEL_SIGUE;
        }
        /* buscar escribiendo: lo tecleado en el ultimo segundo */
        uint64_t now = timer_get_uptime_ms();
        uint32_t L = now - s->busca_t > 1000u ? 0 : sel_len(s->busca);
        if (L + 1 < sizeof s->busca) { s->busca[L] = c; s->busca[L + 1] = 0; }
        s->busca_t = now;
        int i = sel_busca(s->it, s->n, L ? (s->sel < 0 ? 0 : s->sel) : (s->sel < 0 ? 0 : s->sel + 1), s->busca);
        if (i >= 0) { s->sel = i; s->desde = sel_desde_para(i, s->desde, s->caben, s->n); }
        return SEL_SIGUE;
    }
    return SEL_SIGUE;
}
