/* SOMA_983_DIALOGOS: alert, confirm y prompt (incluido en web_page.c). El script se para de verdad hasta que el usuario contesta, como en los demas
 * navegadores: host_dialogo da vueltas en wp_dlg_gira (websvc.c: espera una orden, se la da al cuadro y pinta). El cuadro lo dibuja este archivo encima
 * de la pagina. Donde no hay quien gire (el motor dentro del nucleo), confirm contesta que no, como antes. */
#include "fb.h"
#define DLG_LIN 14
static struct { char *t; const char *l[DLG_LIN]; uint16_t n[DLG_LIN]; int nl, w, h, tam; } s_dl;   /* el mensaje partido en lineas para el ancho w */
static int dlg_an(const char *s, uint32_t n, int px, int neg) { return (int)((wf_width64(s, n, px, (neg ? WF_BOLD : 0) | WF_WEB) + 63) >> 6); }
static void dlg_parte(struct wpage *p)
{
    struct wdlg *d = &p->dlg; int w = p->vw > 500 ? 440 : p->vw - 40; if (w < 200) w = 200;
    if (s_dl.t == d->msg && s_dl.w == w) return;
    s_dl.t = d->msg; s_dl.w = w; s_dl.nl = 0; int max = w - 48; const char *s = d->msg ? d->msg : "";
    while (*s && s_dl.nl < DLG_LIN) {
        uint32_t n = 0, corte = 0; while (s[n] && s[n] != '\n') { uint32_t k = n + 1; while (((uint8_t)s[k] & 0xC0) == 0x80) k++; if (dlg_an(s, k, 15, 0) > max) break; if (s[n] == ' ') corte = n; n = k; }
        uint32_t fin = !s[n] || s[n] == '\n' ? n : corte ? corte : n ? n : 1; s_dl.l[s_dl.nl] = s; s_dl.n[s_dl.nl++] = (uint16_t)fin; s += fin; if (*s == '\n' || *s == ' ') s++;
    }
    s_dl.h = 24 + 20 + 10 + s_dl.nl * 21 + (d->que == 2 ? 46 : 0) + 18 + 34 + 18;
}
static void dlg_caja(struct wpage *p, int *x, int *y) { dlg_parte(p); *x = (p->vw - s_dl.w) / 2; *y = (p->vh - s_dl.h) / 3; if (*y < 8) *y = 8; }
static int dlg_boton(struct wpage *p, int i, int *x, int *y, int *w)     /* 0 Aceptar, 1 Cancelar */
{
    int cx, cy; dlg_caja(p, &cx, &cy); if (i && !p->dlg.que) return 0;
    *w = 104; *y = cy + s_dl.h - 18 - 34; *x = cx + s_dl.w - 24 - 104 - (i ? 114 : 0); return 1;
}
static void dlg_campo(struct wpage *p, int *x, int *y, int *w) { int cx, cy; dlg_caja(p, &cx, &cy); *x = cx + 24; *w = s_dl.w - 48; *y = cy + 24 + 20 + 10 + s_dl.nl * 21 + 6; }
uint32_t wp_dlg_huella(const struct wpage *p) { const struct wdlg *d = &p->dlg; return d->on ? (uint32_t)(d->on + d->foco * 3 + d->cur * 64 + d->len * 9001 + d->todo * 7 + (int)((web_now_ms() / 500) & 1) * (d->que == 2 ? 1 << 20 : 0)) | 1u << 31 : 0; }
void wp_dlg_pinta(struct wpage *p)                                       /* sobre un fotograma del tamano de la vista */
{
    struct wdlg *d = &p->dlg; if (!d->on) return;
    int x, y, bx, by, bw; dlg_caja(p, &x, &y); fb_fill_rect_alpha(0, 0, p->vw, p->vh, 0x59000000u);
    fb_draw_shadow(x, y, s_dl.w, s_dl.h, 14, 30, 10, 0x70000000u); fb_fill_rounded_rect(x, y, s_dl.w, s_dl.h, 14, 0xFFFFFF);
    char t[200], h[140]; uint32_t k; if (web_url_host(p->url, h, sizeof h) && h[0]) { k = wu_copy(t, h, 140); wu_copy(t + k, " dice", 10); } else wu_copy(t, "Esta p\303\241gina dice", sizeof t);
    k = wu_strlen(t); while (k > 3 && dlg_an(t, k, 14, 1) > s_dl.w - 48) k--;
    wf_draw(x + 24, y + 24 + 13, t, k, 14, 0x5F6B7A, WF_BOLD | WF_WEB, 255);
    for (int i = 0; i < s_dl.nl; i++) wf_draw(x + 24, y + 54 + 15 + i * 21, s_dl.l[i], s_dl.n[i], 15, 0x1B2430, WF_WEB, 255);
    if (d->que == 2) {
        int fx, fy, fw; dlg_campo(p, &fx, &fy, &fw); fb_fill_rounded_rect(fx, fy, fw, 32, 7, 0xF6F8FA); fb_stroke_rrect_aa(fx, fy, fw, 32, 7, 0xFF1F9D63u);
        fb_set_clip(fx + 8, fy + 2, fw - 16, 28); int cx = dlg_an(d->txt, (uint32_t)d->cur, 15, 0), des = cx > fw - 24 ? cx - (fw - 24) : 0;
        if (d->todo && d->len) fb_fill_rect_alpha(fx + 8 - des, fy + 6, dlg_an(d->txt, (uint32_t)d->len, 15, 0), 20, 0x551F9D63u);
        wf_draw(fx + 8 - des, fy + 21, d->txt, (uint32_t)d->len, 15, 0x1B2430, WF_WEB, 255);
        if (!d->todo && !((web_now_ms() / 500) & 1)) fb_fill_rect((uint32_t)(fx + 8 - des + cx), (uint32_t)(fy + 7), 1, 18, 0x1B2430);
        fb_reset_clip();
    }
    for (int i = 0; i < 2; i++) if (dlg_boton(p, i, &bx, &by, &bw)) {
        const char *s = i ? "Cancelar" : "Aceptar"; int en = d->foco == i + 1; uint32_t n = wu_strlen(s);
        fb_fill_rounded_rect(bx, by, bw, 34, 8, i ? (en ? 0xDDE3EA : 0xEBEFF3) : (en ? 0x178A55 : 0x1F9D63)); wf_draw(bx + (bw - dlg_an(s, n, 14, 1)) / 2, by + 22, s, n, 14, i ? 0x2B3645 : 0xFFFFFF, WF_BOLD | WF_WEB, 255);
    }
}
static void dlg_fin(struct wpage *p, int si) { p->dlg.si = si; p->dlg.on = 0; }
void wp_dlg_raton(struct wpage *p, int clic, int mx, int my)
{
    int x, y, w, en = 0; for (int i = 0; i < 2; i++) if (dlg_boton(p, i, &x, &y, &w) && mx >= x && mx < x + w && my >= y && my < y + 34) en = i + 1;
    p->dlg.foco = en; if (!clic) return;
    if (en) { dlg_fin(p, en == 1); return; }
    if (p->dlg.que != 2) return;
    dlg_campo(p, &x, &y, &w); if (mx < x || mx >= x + w || my < y || my >= y + 32) return;
    struct wdlg *d = &p->dlg; int cx = dlg_an(d->txt, (uint32_t)d->cur, 15, 0), des = cx > w - 24 ? cx - (w - 24) : 0, k = 0; d->todo = 0;
    while (k < d->len) { int n = k + 1; while (((uint8_t)d->txt[n] & 0xC0) == 0x80) n++; if (x + 8 - des + (dlg_an(d->txt, (uint32_t)k, 15, 0) + dlg_an(d->txt, (uint32_t)n, 15, 0)) / 2 > mx) break; k = n; }
    d->cur = k;
}
static void dlg_mete(struct wdlg *d, const char *s)
{
    if (d->todo) { d->len = d->cur = 0; d->todo = 0; }
    for (; *s; ) { int n = 1; while (((uint8_t)s[n] & 0xC0) == 0x80) n++; if ((uint8_t)*s >= 32 && d->len + n < (int)sizeof d->txt) { memmove(d->txt + d->cur + n, d->txt + d->cur, (size_t)(d->len - d->cur)); memcpy(d->txt + d->cur, s, (size_t)n); d->len += n; d->cur += n; } s += n; }
    d->txt[d->len] = 0;
}
void wp_dlg_tecla(struct wpage *p, int k, const char *t, int mods)
{
    struct wdlg *d = &p->dlg; char n[24]; int kc; key_info(k, t, n, sizeof n, &kc);
    if (k == 13 || k == 10) { dlg_fin(p, d->foco != 2); return; }
    if (k == 27) { dlg_fin(p, 0); return; }
    if (k == 9) { d->foco = d->foco == 1 && d->que ? 2 : 1; return; }
    if (d->que != 2) { if (k == ' ') dlg_fin(p, d->foco != 2); return; }
#define ATRAS(c) do { (c)--; } while ((c) > 0 && ((uint8_t)d->txt[c] & 0xC0) == 0x80)
#define ADEL(c) do { (c)++; } while (((uint8_t)d->txt[c] & 0xC0) == 0x80)
    if (k == WPK_PEGAR) { dlg_mete(d, t ? t : ""); return; }
    if ((mods & 2) && (k == 'a' || k == 'A')) { d->todo = d->len > 0; return; }
    if (wu_streq(n, "Backspace") || wu_streq(n, "Delete")) {
        if (d->todo) { d->len = d->cur = 0; d->todo = 0; } else if (n[0] == 'B' ? d->cur > 0 : d->cur < d->len) { int a = d->cur, b = d->cur; if (n[0] == 'B') ATRAS(a); else ADEL(b); memmove(d->txt + a, d->txt + b, (size_t)(d->len - b)); d->len -= b - a; d->cur = a; }
        d->txt[d->len] = 0; return;
    }
    if (wu_streq(n, "ArrowLeft")) { if (d->todo) d->cur = 0; else if (d->cur > 0) ATRAS(d->cur); d->todo = 0; return; }
    if (wu_streq(n, "ArrowRight")) { if (d->todo) d->cur = d->len; else if (d->cur < d->len) ADEL(d->cur); d->todo = 0; return; }
    if (wu_streq(n, "Home")) { d->cur = 0; d->todo = 0; return; }
    if (wu_streq(n, "End")) { d->cur = d->len; d->todo = 0; return; }
#undef ATRAS
#undef ADEL
    if (t && (uint8_t)t[0] >= 32 && k != 127 && !(mods & 2)) dlg_mete(d, t);
}
void (*wp_dlg_gira)(struct wpage *p);                                    /* una vuelta: espera algo del usuario (o unos ms) y pinta */
/* que: 0 alert, 1 confirm, 2 prompt. 1 = Aceptar; *out (kmalloc): lo escrito */
static struct wpage *marco_raiz(struct wpage *p);
static int host_dialogo(void *ud, int que, const char *msg, const char *def, char **out)
{
    struct wpage *p = marco_raiz((struct wpage *)ud); struct wdlg *d = &p->dlg; if (out) *out = 0;   /* SOMA_991: el de un marco sale en la pagina de fuera */
    if (!wp_dlg_gira || d->on || p->dead) { if (!d->on) { wu_copy(p->alert_msg, msg, sizeof p->alert_msg); p->alert_pending = 1; } return 0; }
    memset(d, 0, sizeof *d); d->que = que; d->msg = sdup(msg ? msg : ""); if (que == 2) { d->len = (int)wu_copy(d->txt, def ? def : "", sizeof d->txt); d->cur = d->len; d->todo = d->len > 0; }
    s_dl.t = 0; d->on = 1; while (d->on && !p->stop && !p->dead) wp_dlg_gira(p);
    int si = !d->on && d->si; d->on = 0; if (d->msg) kfree(d->msg);
    d->msg = 0; s_dl.t = 0; if (si && out) *out = sdup(d->txt);
    return si;
}
