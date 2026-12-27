/* SOMA_953_A_SALVO: el trabajo sin guardar de todas las aplicaciones (incluido en gui.c). Antes solo avisaban al cerrar Notas, Paint y el
 * Programador, y al apagar no se miraba nada: lo que no estuviera guardado se perdia.
 *  - Cerrar una ventana (la × o Alt+F4) avisa en todas (her_inst_dirty, gui_minimizar.c).
 *  - El menu de apagar dice que hay sin guardar y ofrece «Guardar todo y apagar».
 *  - El boton de encendido y la orden de apagar no pueden preguntar: dejan una copia de cada cosa en Documentos/Sin guardar y no tocan
 *    el archivo original (gui_salvo_copias).
 * Lo que aun no tiene nombre se guarda en esa carpeta con el suyo y un numero si hace falta: nunca se pisa otro archivo. */
#define SALVO_MAX 24
#define SALVO_DIR "/usuario/Documentos/Sin guardar"
struct salvo { enum app_mode app; int slot; char nom[56]; };

static int salvo_existe(const char *r) { uint64_t t = 0; int d = 0; return unid_ruta(r, 0) >= 0 ? unid_tam(r, &t, &d) == 0 : vfs_size(r) >= 0; }
static const char *salvo_base(const char *r) { const char *b = r; for (; *r; ++r) if (*r == '/') b = r + 1; return b; }

static void salvo_pon(struct salvo *L, int *n, int max, enum app_mode app, int slot, const char *nom)
{
    if (*n >= max) return;
    for (int i = 0; i < *n; ++i) if (L[i].app == app && L[i].slot == slot) return;
    L[*n].app = app; L[*n].slot = slot; uint32_t p = 0; L[*n].nom[0] = 0;
    soma_str_put(L[*n].nom, sizeof L[*n].nom, &p, nom && *nom ? nom : gui_app_title((int)app)); ++*n;
}
static int salvo_lista(struct salvo *L, int max)
{
    int n = 0;
    for (int v = 0; v < her_num_windows + her_min_count; ++v) {    /* las que tienen un documento por ventana */
        const struct her_win_node *w = v < her_num_windows ? &her_windows[v] : &her_minimized[v - her_num_windows];
        if ((w->app == APP_NOTEPAD || w->app == APP_PAINT || w->app == APP_CODER_APP) && her_inst_dirty(w->app, w->term_slot)) salvo_pon(L, &n, max, w->app, w->term_slot, her_inst_name(w->app, w->term_slot));
    }
    /* las demas guardan lo suyo en memoria, con la ventana abierta o no */
    for (int k = 0; k < DOC_ABIERTOS; ++k) if (doc_doc(k) && doc_cambiado(k)) salvo_pon(L, &n, max, APP_DOCUMENTO, k, doc_titulo(k));
    for (int k = 0; k < HOJA_LIBROS; ++k) if (hoja_libro(k) && hoja_cambiado(k)) salvo_pon(L, &n, max, APP_HOJA, k, salvo_base(hoja_ruta(k)));
    if (pres_cambiada()) salvo_pon(L, &n, max, APP_PRESENTA, 0, salvo_base(pres_ruta()));
    if (partitura_gui_cambiada()) salvo_pon(L, &n, max, APP_PARTITURA, 0, salvo_base(partitura_gui_ruta()));
    if (m3d_gui_cambiada()) salvo_pon(L, &n, max, APP_MODELADO, 0, salvo_base(m3d_gui_ruta()));
    return n;
}
/* una ruta libre en Sin guardar: el nombre que tenga (o el de la aplicacion) y, si ya esta, " 2", " 3"... */
static void salvo_ruta(const struct salvo *s, const char *actual, const char *ext, char *r, uint32_t cap)
{
    char b[96]; const char *base = actual && *actual ? salvo_base(actual) : ""; uint32_t n = 0, punto = 0;
    if (!*base) base = s->nom;
    for (uint32_t k = 1; base[k]; ++k) if (base[k] == '.') punto = k;                       /* la extension, aunque el nombre sea largo */
    for (; base[n] && (!punto || n < punto) && n + 1 < sizeof b; ++n) b[n] = base[n];
    while (n && ((uint8_t)base[n] & 0xC0u) == 0x80u) --n;                                   /* no dejar media letra si se corto */
    b[n] = 0;
    if (punto) ext = base + punto;
    (void)unid_mkdir("/usuario/Documentos", 0); (void)unid_mkdir(SALVO_DIR, 0);
    for (int k = 1; k < 200; ++k) {
        uint32_t p = 0; r[0] = 0;
        soma_str_put(r, cap, &p, SALVO_DIR "/"); soma_str_put(r, cap, &p, b);
        if (k > 1) { soma_str_put(r, cap, &p, " "); soma_str_put_dec(r, cap, &p, (uint32_t)k); }
        soma_str_put(r, cap, &p, ext);
        if (!salvo_existe(r)) return;
    }
}
/* 0 = guardado. copia = 1: siempre aparte, sin tocar el archivo original */
static int salvo_uno(const struct salvo *s, int copia)
{
    char r[256], m[256];
    switch (s->app) {
    case APP_NOTEPAD: case APP_PAINT: case APP_CODER_APP: {
        int np = s->app == APP_NOTEPAD, pt = s->app == APP_PAINT;
        const char *act = np ? notepad_inst_ruta(s->slot) : pt ? paint_inst_ruta(s->slot) : ce_inst_path(s->slot);
        int suya = np ? notepad_inst_name(s->slot)[0] != 0 : pt ? paint_inst_name(s->slot)[0] != 0 : 1;
        const char *va = 0;                                          /* a la suya si es suya o si ahi no hay nada */
        if (copia || (!suya && salvo_existe(act))) { salvo_ruta(s, act, np ? ".txt" : pt ? ".png" : ".soma", r, sizeof r); va = r; }
        return np ? notepad_inst_salva(s->slot, va) : pt ? paint_inst_salva(s->slot, va) : ce_inst_salva(s->slot, va);
    }
    case APP_DOCUMENTO:
        if (copia) { (void)doc_bautiza(s->slot); salvo_ruta(s, doc_titulo(s->slot), ".docx", r, sizeof r); return doc_guarda(s->slot, r, m, sizeof m); }
        (void)doc_bautiza(s->slot); return doc_guarda(s->slot, 0, m, sizeof m);
    case APP_HOJA:
        if (copia) { salvo_ruta(s, hoja_ruta(s->slot), ".xlsx", r, sizeof r); return hoja_guarda(s->slot, r, m, sizeof m); }
        return hoja_guarda(s->slot, 0, m, sizeof m);
    case APP_PRESENTA:
        if (!copia) return pres_guarda(pres_ruta()[0] ? pres_ruta() : 0, m, sizeof m);
        salvo_ruta(s, pres_ruta(), ".pres", r, sizeof r); return pres_guarda(r, m, sizeof m);
    case APP_PARTITURA:
        if (!copia && partitura_gui_ruta()[0]) return partitura_gui_salva(partitura_gui_ruta());
        salvo_ruta(s, partitura_gui_ruta(), ".spt", r, sizeof r); return partitura_gui_salva(r);
    case APP_MODELADO:
        if (!copia && m3d_gui_ruta()[0]) return m3d_gui_salva(m3d_gui_ruta());
        salvo_ruta(s, m3d_gui_ruta(), ".s3d", r, sizeof r); return m3d_gui_salva(r);
    default: return -1;
    }
}
/* guarda todo; cuantos no se han podido (el nombre del primero en *mal) */
static int salvo_todo(int copia, char *mal, uint32_t cap)
{
    static struct salvo L[SALVO_MAX]; int n = salvo_lista(L, SALVO_MAX), f = 0;
    if (cap) mal[0] = 0;
    (void)montaje_gui_salva();
    for (int i = 0; i < n; ++i) {
        if (salvo_uno(&L[i], copia) == 0) continue;
        if (!f && cap) { uint32_t p = 0; soma_str_put(mal, cap, &p, L[i].nom); }
        ++f;
    }
    if (n) { kprint("[SALVO] guardados "); kprint_dec((uint32_t)(n - f)); kprint(" de "); kprint_dec((uint32_t)n); kprint(copia ? " (copias en Sin guardar)\n" : "\n"); }
    her_win_focus(current_app, her_num_windows > 0 ? her_windows[her_num_windows - 1].term_slot : 0);   /* la de delante, otra vez la elegida */
    return f;
}
/* «informe.docx, Libro1.xlsx y 2 mas» */
static int salvo_frase(char *o, uint32_t cap)
{
    static struct salvo L[SALVO_MAX]; int n = salvo_lista(L, SALVO_MAX); uint32_t p = 0; o[0] = 0;
    for (int i = 0; i < n && i < 2; ++i) { if (i) soma_str_put(o, cap, &p, n == 2 ? " y " : ", "); soma_str_put(o, cap, &p, L[i].nom); }
    if (n > 2) { soma_str_put(o, cap, &p, " y "); soma_str_put_dec(o, cap, &p, (uint32_t)(n - 2)); soma_str_put(o, cap, &p, " m\303\241s"); }
    return n;
}
/* al apagar sin poder preguntar (el boton de encendido, la orden, el agente): copias aparte */
void gui_salvo_copias(void)
{
    if (!g_gui_loop_on) return;
    int tok = gui_turn_begin();
    (void)salvo_todo(1, 0, 0);
    gui_turn_end(tok);
    pc_app_fin(); mac_app_fin();                                     /* SOMA_1253_DISQUETES: los discos de las maquinas, acabados de escribir */
}
