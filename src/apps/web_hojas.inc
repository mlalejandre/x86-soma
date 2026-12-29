/* SOMA_986_AMBITOS (incluido en web_page.c): que hojas de estilo estan puestas ahora. Cada hoja distinta (su texto, o la direccion de un <link>) se lee una
 * sola vez y tiene un numero; en cada pasada se apunta que arbol (el documento o uno sombra) la tiene y en que orden. Asi una hoja quitada, cambiada o
 * desactivada deja de valer al momento: antes lo que se leia una vez valia para siempre, y un <style> cambiado despues no se volvia a leer. */
#define HOJAS_N 1024
/* SOMA_1302_PARONES: la huella del texto de una hoja, de ocho en ocho letras. En cada pasada se vuelve a sumar cada <style>, tambien los de los componentes: en Correos, con la de letra
 * en letra, una sexta parte de lo que se paraba la pagina */
static uint32_t hoja_huella(const char *s, uint32_t n)
{
    uint64_t h = 0x9E3779B97F4A7C15ull ^ n, v; uint32_t i = 0;
    for (; i + 8 <= n; i += 8) { __builtin_memcpy(&v, s + i, 8); h = (h ^ v) * 0xFF51AFD7ED558CCDull; h ^= h >> 32; }
    v = 0; for (uint32_t k = 0; i < n; i++, k += 8) v |= (uint64_t)(uint8_t)s[i] << k;
    h = (h ^ v) * 0xC4CEB9FE1A85EC53ull; return (uint32_t)(h ^ h >> 32);
}
static int hoja_busca(const struct wpage *p, uint32_t h, uint32_t len) { for (int i = 1; i < p->nhoja; i++) if (p->hoja[i].h == h && p->hoja[i].len == len) return i; return 0; }
/* numero para una hoja nueva (y las reglas que se anadan ahora son suyas). antes: la hoja de la que esta es la continuacion */
static int hoja_nueva(struct wpage *p, uint32_t h, uint32_t len, int antes)
{
    int i = p->nhoja ? p->nhoja : 1;
    if (i >= HOJAS_N) { for (i = 1; i < HOJAS_N && p->hoja[i].len; i++) ; if (i >= HOJAS_N) { wc_amb_act(p->css, HOJAS_N - 1); return HOJAS_N - 1; } }
    else p->nhoja = i + 1;
    p->hoja[i].h = h; p->hoja[i].len = len ? len : 1; p->hoja[i].antes = (uint16_t)antes; wc_amb_act(p->css, (uint32_t)i); return i;
}
static struct wnode *arbol_de(struct wpage *p, struct wnode *n) { for (struct wnode *a = n; a; a = a->parent) if (wd_is_shadow_root(a)) return a; return p->doc->root; }
static void hoja_pon(struct wpage *p, struct wnode *n, int id, int tarde)
{
    int c[64], k = 0; struct wnode *r = arbol_de(p, n);
    for (; id > 0 && k < 64; id = p->hoja[id].antes) c[k++] = id;
    while (k) wc_amb_pon(p->css, r, (uint32_t)c[--k], tarde);
}
/* de vez en cuando, fuera las reglas de hojas que ya no estan (con lo apuntado en la pasada anterior) */
static void hojas_empieza(struct wpage *p)
{
    if (p->nhoja > 1) {
        int m = wc_amb_muertas(p->css, 0);
        if (m > 4000 || p->nhoja > HOJAS_N - 100) { (void)wc_amb_muertas(p->css, 1); for (int i = 1; i < p->nhoja; i++) if (!wc_amb_viva(p->css, (uint32_t)i)) p->hoja[i].h = p->hoja[i].len = 0; }
    }
    wc_amb_vacia(p->css);
}
static void hoja_adoptada(struct wpage *p, struct wnode *raiz, const char *css)
{
    int id = raiz->sel_anc;                                              /* se borra al cambiarla (g_adoptcss) */
    if (id <= 0 || id >= p->nhoja || !p->hoja[id].len) {
        uint32_t len = wu_strlen(css), h = hoja_huella(css, len) ^ 0x5a5au; id = hoja_busca(p, h, len);
        if (!id) { id = hoja_nueva(p, h, len, 0); add_sheet_text(p, css, len, 0, 0); }
        raiz->sel_anc = id;
    }
    hoja_pon(p, raiz, id, 1);
}
static void hoja_style(struct wpage *p, struct wnode *n)
{
    const char *ty = wd_attr(n, "type"), *med = wd_attr(n, "media"); n->sel = 7;
    if ((ty && *ty && !wu_findi(ty, "css")) || wd_attr(n, "disabled")) return;
    struct wb t = {0}; const char *s = 0; uint32_t len = 0;
    int puesta = 0; if (n->f2 & F2_HOJA) { puesta = p->js && wjs_hoja(p->js, n, &t); if (puesta) { s = t.p; len = t.len; } else n->f2 &= (uint16_t)~F2_HOJA; }   /* SOMA_1003 */
    struct wnode *f = n->first; if (puesta) { } else if (f && !f->next && f->type == WN_TEXT) { s = f->name; len = f->tlen; } else if (f) { wd_text_content(n, &t); s = t.p; len = t.len; }
    if (s && len) {
        uint32_t x = med ? wu_hash(med, wu_strlen(med)) * 2654435761u : 0, h = hoja_huella(s, len) ^ x; int id = hoja_busca(p, h, len), v = n->sel_anc;
        if (!id) {
            uint32_t l = v > 0 && v < p->nhoja ? p->hoja[v].len : 0;      /* solo se ha anadido al final (insertRule, un trozo mas): se lee lo nuevo */
            int prof = 0; for (int k = v; l && k && prof < 40; k = p->hoja[k].antes) prof++;
            if (l && l < len && prof < 40 && (s[l - 1] == '}' || s[l - 1] == '\n') && (hoja_huella(s, l) ^ x) == p->hoja[v].h) { id = hoja_nueva(p, h, len, v); add_sheet_text(p, s + l, len - l, med, 0); }
            else { id = hoja_nueva(p, h, len, 0); add_sheet_text(p, s, len, med, 0); }
        }
        n->sel_anc = id; hoja_pon(p, n, id, 0);
    }
    wb_free(&t);
}
