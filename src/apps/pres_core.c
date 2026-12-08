/* SOMA_632_PRES_NUCLEO: el nucleo de Presentaciones (ver pres_core.h). Puro: sin memoria dinamica, sin estado global, sin libc. */
#include "pres_core.h"

/* ------------------------------------------------------------------ utilidades */
static uint32_t slen(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static void scpy(char *d, uint32_t cap, const char *s)         /* corta sin partir una letra UTF-8 */
{
    uint32_t i = 0; if (!cap) return;
    for (; s && s[i] && i + 1 < cap; i++) d[i] = s[i];
    if (s && s[i]) while (i > 0 && ((unsigned char)s[i] & 0xC0) == 0x80) i--;
    d[i] = 0;
}
static void zero(void *p, uint32_t n) { uint8_t *b = (uint8_t *)p; for (uint32_t i = 0; i < n; i++) b[i] = 0; }
static void intercambia(void *x, void *y, uint32_t n) { uint32_t *a = (uint32_t *)x, *b = (uint32_t *)y; uint32_t i = 0; for (; i < n / 4; i++) { uint32_t t = a[i]; a[i] = b[i]; b[i] = t; } for (i *= 4; i < n; i++) { uint8_t t = ((uint8_t *)x)[i]; ((uint8_t *)x)[i] = ((uint8_t *)y)[i]; ((uint8_t *)y)[i] = t; } }
static int mn(int a, int b) { return a < b ? a : b; }
static int mx(int a, int b) { return a > b ? a : b; }
static int64_t mn64(int64_t a, int64_t b) { return a < b ? a : b; }
static int64_t mx64(int64_t a, int64_t b) { return a > b ? a : b; }
static uint32_t isqrt64(uint64_t v) { uint64_t r = 0, b = 1ull << 62; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return (uint32_t)r; }

/* ------------------------------------------------------------------ temas */
static const struct pr_tema TEMAS[PR_TEMAS] = {
    { "SOMA",        { 0x0F1624, 0x1B2333, 0xE5E7EB, 0xFFFFFF, 0xF472B6, 0x60A5FA, 0xFBBF24, 0x94A3B8 }, PR_FAM_SANS,  PR_FAM_SANS,  4 },
    { "Claro",       { 0xFFFFFF, 0xF3F4F6, 0x374151, 0x111827, 0x2563EB, 0x10B981, 0xF59E0B, 0x9CA3AF }, PR_FAM_SANS,  PR_FAM_SANS,  1 },
    { "Oc\xc3\xa9" "ano", { 0x0B3954, 0x087E8B, 0xE0F2F1, 0xFFFFFF, 0xBFD7EA, 0xFF5A5F, 0xC9E4CA, 0x9FC5D0 }, PR_FAM_SANS, PR_FAM_SANS, 3 },
    { "Bosque",      { 0xF1F5EE, 0xE3EBDD, 0x2F3E2E, 0x1F3A2B, 0x4F7942, 0xC08552, 0x8A9A5B, 0x7D8F7A }, PR_FAM_SERIF, PR_FAM_SANS,  2 },
    { "Atardecer",   { 0x2D1B4E, 0x7A2E5E, 0xFCE7F3, 0xFFFFFF, 0xFB923C, 0xFDE68A, 0xF472B6, 0xD8B4FE }, PR_FAM_SANS,  PR_FAM_SANS,  3 },
    { "Minimal",     { 0xFAFAF9, 0xFAFAF9, 0x44403C, 0x0C0A09, 0x0C0A09, 0xA8A29E, 0xDC2626, 0xA8A29E }, PR_FAM_SERIF, PR_FAM_SERIF, 0 },
    { "Corporativo", { 0xFFFFFF, 0xFFFFFF, 0x1F2937, 0x0B3B8C, 0x0B3B8C, 0x00A3E0, 0xF2A900, 0x6B7280 }, PR_FAM_SANS,  PR_FAM_SANS,  2 },
    { "Pizarra",     { 0x1E293B, 0x0F172A, 0xCBD5E1, 0xF8FAFC, 0x22D3EE, 0xA3E635, 0xF472B6, 0x64748B }, PR_FAM_SANS,  PR_FAM_SANS,  5 },
};
const struct pr_tema *pr_tema(int i) { return &TEMAS[i >= 0 && i < PR_TEMAS ? i : 0]; }
static const char *const DIS_N[PR_D_N] = { "portada", "titulo-texto", "dos-columnas", "seccion", "imagen-texto", "solo-titulo", "cita", "blanco" };
static const char *const DIS_T[PR_D_N] = { "Portada", "T\xc3\xadtulo y texto", "Dos columnas", "Secci\xc3\xb3n", "Imagen y texto", "Solo t\xc3\xadtulo", "Cita", "En blanco" };
static const char *const TRANS_N[PR_T_N] = { "corte", "fundido", "empuja", "barrido", "zoom" };
static const char *const ANIM_N[PR_AN_N] = { "nada", "aparece", "fundido", "sube", "zoom" };
static const char *const GRAF_N[PR_G_N] = { "columnas", "barras", "lineas", "tarta", "anillo" };
static const char *const GRAF_T[PR_G_N] = { "Columnas", "Barras", "L\xc3\xadneas", "Tarta", "Anillo" };
static const char *const FORMA_N[PR_F_N] = { "rectangulo", "redondeado", "elipse", "linea", "flecha", "triangulo", "estrella" };
const char *pr_nombre_diseno(int d) { return DIS_N[d >= 0 && d < PR_D_N ? d : 0]; }
const char *pr_titulo_diseno(int d) { return DIS_T[d >= 0 && d < PR_D_N ? d : 0]; }
const char *pr_nombre_trans(int t) { return TRANS_N[t >= 0 && t < PR_T_N ? t : 0]; }
const char *pr_nombre_anim(int a) { return ANIM_N[a >= 0 && a < PR_AN_N ? a : 0]; }
const char *pr_nombre_forma(int f) { return FORMA_N[f >= 0 && f < PR_F_N ? f : 0]; }
int pr_ancho(const struct pr_pres *p) { return p->ancho43 ? 1440 : 1920; }
uint32_t pr_color(const struct pr_pres *p, uint32_t c)
{
    if (c == PR_NADA) return PR_NADA;
    if ((c & 0xFF000000u) == 0x01000000u) return pr_tema(p->tema)->c[(c & 0xFFu) < PR_CT_N ? (c & 0xFFu) : 0];
    return c & 0x00FFFFFFu;
}

/* ------------------------------------------------------------------ elementos y disenos */
static void elem_base(struct pr_elem *e, int tipo)
{
    zero(e, sizeof *e);
    e->tipo = (uint8_t)tipo; e->opacidad = 100; e->tam = 40; e->color = PR_C(PR_CT_TEXTO); e->relleno = PR_NADA; e->borde = PR_NADA; e->grosor = 4;
    if (tipo == PR_E_FORMA) { e->relleno = PR_C(PR_CT_ACENTO); e->color = 0xFFFFFF; e->alin = PR_A_CENTRO; e->valin = PR_V_MEDIO; e->tam = 36; }
    if (tipo == PR_E_TABLA) { e->forma = PR_TB_CABECERA | PR_TB_BANDAS; e->tam = 28; e->relleno = PR_C(PR_CT_ACENTO); }   /* SOMA_639_PRES_PRO */
    if (tipo == PR_E_GRAFICO) { e->forma = PR_G_COLUMNAS; e->tam = 24; }
}
struct huecos { struct pr_elem *e; int n, max; };
static void hueco(struct huecos *dp, int papel, int x, int y, int w, int h, int tam, int alin, int valin, uint32_t flags, uint32_t color)
{
    if (dp->n >= dp->max) return;
    struct pr_elem *e = &dp->e[dp->n++];
    elem_base(e, papel == PR_P_IMAGEN ? PR_E_IMAGEN : PR_E_TEXTO);
    e->papel = (uint8_t)papel; e->x = (int16_t)x; e->y = (int16_t)y; e->w = (int16_t)w; e->h = (int16_t)h;
    e->tam = (uint16_t)tam; e->alin = (uint8_t)alin; e->valin = (uint8_t)valin; e->flags = (uint8_t)flags; e->color = color;
}
static void huecos_de(struct huecos *dp, int dis, int W)
{
    const uint32_t TT = PR_C(PR_CT_TITULO), TX = PR_C(PR_CT_TEXTO), SU = PR_C(PR_CT_SUAVE);
    int m = W >= 1900 ? 120 : 96, cw = (W - 2 * m - 60) / 2;
    switch (dis) {
    case PR_D_PORTADA:
        hueco(dp, PR_P_TITULO, 160, 300, W - 320, 260, 96, PR_A_CENTRO, PR_V_ABAJO, PR_NEGRITA, TT);
        hueco(dp, PR_P_SUBTITULO, 160, 590, W - 320, 140, 44, PR_A_CENTRO, PR_V_ARRIBA, 0, SU); break;
    case PR_D_TITULO_TEXTO:
        hueco(dp, PR_P_TITULO, m, 70, W - 2 * m, 150, 64, PR_A_IZQ, PR_V_MEDIO, PR_NEGRITA, TT);
        hueco(dp, PR_P_CUERPO, m, 260, W - 2 * m, 730, 40, PR_A_IZQ, PR_V_ARRIBA, PR_VINETAS, TX); break;
    case PR_D_DOS_COLUMNAS:
        hueco(dp, PR_P_TITULO, m, 70, W - 2 * m, 150, 64, PR_A_IZQ, PR_V_MEDIO, PR_NEGRITA, TT);
        hueco(dp, PR_P_CUERPO, m, 260, cw, 730, 36, PR_A_IZQ, PR_V_ARRIBA, PR_VINETAS, TX);
        hueco(dp, PR_P_CUERPO2, m + cw + 60, 260, cw, 730, 36, PR_A_IZQ, PR_V_ARRIBA, PR_VINETAS, TX); break;
    case PR_D_SECCION:
        hueco(dp, PR_P_TITULO, 160, 330, W - 320, 240, 88, PR_A_IZQ, PR_V_ABAJO, PR_NEGRITA, TT);
        hueco(dp, PR_P_SUBTITULO, 160, 600, W - 320, 120, 40, PR_A_IZQ, PR_V_ARRIBA, 0, SU); break;
    case PR_D_IMAGEN_TEXTO:
        hueco(dp, PR_P_TITULO, m, 70, W - 2 * m, 150, 60, PR_A_IZQ, PR_V_MEDIO, PR_NEGRITA, TT);
        hueco(dp, PR_P_IMAGEN, m, 260, cw, 730, 32, PR_A_CENTRO, PR_V_MEDIO, 0, TX);
        hueco(dp, PR_P_CUERPO, m + cw + 60, 260, cw, 730, 36, PR_A_IZQ, PR_V_MEDIO, PR_VINETAS, TX); break;
    case PR_D_SOLO_TITULO:
        hueco(dp, PR_P_TITULO, m, 70, W - 2 * m, 150, 64, PR_A_IZQ, PR_V_MEDIO, PR_NEGRITA, TT); break;
    case PR_D_CITA:
        hueco(dp, PR_P_CUERPO, 220, 260, W - 440, 420, 56, PR_A_CENTRO, PR_V_MEDIO, PR_CURSIVA, TT);
        hueco(dp, PR_P_SUBTITULO, 220, 720, W - 440, 90, 34, PR_A_DER, PR_V_ARRIBA, 0, SU);
        if (dp->n) dp->e[0].familia = PR_FAM_SERIF;
        break;
    default: break;
    }
}
static void diapo_nueva(struct pr_diapo *dp, int dis, int W)
{
    zero(dp, sizeof *dp);
    dp->fondo = PR_NADA; dp->trans = PR_T_FUNDIDO; dp->trans_ms = 500; dp->diseno = (uint8_t)dis;
    struct huecos h = { dp->e, 0, PR_ELEM }; huecos_de(&h, dis, W); dp->nelem = (uint8_t)h.n;
}
void pr_nueva(struct pr_pres *p, const char *nombre, int tema, int ancho43)
{
    zero(p, sizeof *p);
    scpy(p->nombre, sizeof p->nombre, nombre && *nombre ? nombre : "Presentaci\xc3\xb3n");
    p->tema = (uint8_t)(tema >= 0 && tema < PR_TEMAS ? tema : 0); p->ancho43 = ancho43 ? 1 : 0;
    p->n = 1; diapo_nueva(&p->d[0], PR_D_PORTADA, pr_ancho(p));
}
int pr_diapo_anade(struct pr_pres *p, int detras, int diseno)
{
    if (p->n >= PR_MAX || diseno < 0 || diseno >= PR_D_N || detras < -1 || detras >= (int)p->n) return -1;
    int i = detras + 1;
    for (int k = (int)p->n; k > i; k--) p->d[k] = p->d[k - 1];
    p->n++; diapo_nueva(&p->d[i], diseno, pr_ancho(p));
    if (i > 0) { p->d[i].trans = p->d[i - 1].trans; p->d[i].trans_ms = p->d[i - 1].trans_ms; }
    return i;
}
int pr_diapo_quita(struct pr_pres *p, int i)
{
    if (i < 0 || i >= (int)p->n || p->n <= 1) return -1;
    for (int k = i; k + 1 < (int)p->n; k++) p->d[k] = p->d[k + 1];
    p->n--; return 0;
}
int pr_diapo_mueve(struct pr_pres *p, int de, int a)
{
    if (de < 0 || de >= (int)p->n || a < 0 || a >= (int)p->n) return -1;
    while (de != a) { int b = de < a ? de + 1 : de - 1; intercambia(&p->d[de], &p->d[b], sizeof p->d[de]); de = b; }   /* sin copia en la pila (18 KB) */
    return 0;
}
int pr_diapo_duplica(struct pr_pres *p, int i)
{
    if (i < 0 || i >= (int)p->n || p->n >= PR_MAX) return -1;
    for (int k = (int)p->n; k > i + 1; k--) p->d[k] = p->d[k - 1];
    p->d[i + 1] = p->d[i]; p->n++; return i + 1;
}
int pr_hueco(const struct pr_diapo *dp, int papel) { for (int k = 0; k < dp->nelem; k++) if (dp->e[k].papel == papel && papel != PR_P_LIBRE) return k; return -1; }
int pr_diapo_diseno(struct pr_pres *p, int i, int diseno)
{
    if (i < 0 || i >= (int)p->n || diseno < 0 || diseno >= PR_D_N) return -1;
    struct pr_diapo *dp = &p->d[i];
    struct pr_elem nu[4]; struct huecos h = { nu, 0, 4 }; huecos_de(&h, diseno, pr_ancho(p));
    int tiene[PR_P_N] = { 0 }; for (int k = 0; k < h.n; k++) tiene[nu[k].papel] = 1;
    /* sin segunda columna, su texto se junta al cuerpo (si lo hay) */
    int c2 = pr_hueco(dp, PR_P_CUERPO2), c1 = pr_hueco(dp, PR_P_CUERPO);
    if (c2 >= 0 && !tiene[PR_P_CUERPO2] && tiene[PR_P_CUERPO] && c1 >= 0) {
        uint32_t n = slen(dp->e[c1].texto);
        if (dp->e[c2].texto[0] && n + 2 < PR_TEXTO) { if (n) dp->e[c1].texto[n++] = '\n'; scpy(dp->e[c1].texto + n, PR_TEXTO - n, dp->e[c2].texto); }
        for (int k = c2; k + 1 < dp->nelem; k++) dp->e[k] = dp->e[k + 1];
        dp->nelem--;
    }
    /* los huecos que siguen toman la forma nueva y guardan lo suyo; los que no, si tienen algo, pasan a libres; si no, fuera */
    for (int k = 0; k < dp->nelem; ) {
        struct pr_elem *e = &dp->e[k];
        if (e->papel == PR_P_LIBRE) { k++; continue; }
        int j = -1; for (int q = 0; q < h.n; q++) if (nu[q].papel == e->papel) j = q;
        if (j >= 0) { struct pr_elem v = *e; *e = nu[j]; scpy(e->texto, PR_TEXTO, v.texto); scpy(e->ruta, PR_RUTA, v.ruta); nu[j].papel = 0xFF; k++; }
        else if (e->texto[0] || e->ruta[0]) { e->papel = PR_P_LIBRE; k++; }
        else { for (int q = k; q + 1 < dp->nelem; q++) dp->e[q] = dp->e[q + 1]; dp->nelem--; }
    }
    for (int q = 0; q < h.n; q++) if (nu[q].papel != 0xFF && dp->nelem < PR_ELEM) dp->e[dp->nelem++] = nu[q];   /* los huecos nuevos */
    dp->diseno = (uint8_t)diseno;
    return 0;
}
int pr_elem_anade(struct pr_pres *p, int d, int tipo)
{
    if (d < 0 || d >= (int)p->n || tipo < PR_E_TEXTO || tipo >= PR_E_N) return -1;
    struct pr_diapo *dp = &p->d[d];
    if (dp->nelem >= PR_ELEM) return -1;
    struct pr_elem *e = &dp->e[dp->nelem];
    elem_base(e, tipo);
    int W = pr_ancho(p), w = tipo == PR_E_TEXTO ? 800 : 480, h = tipo == PR_E_TEXTO ? 160 : 360;
    if (tipo == PR_E_TABLA) { w = W >= 1900 ? 1300 : 1100; h = 420; scpy(e->texto, PR_TEXTO, "Concepto\tValor\tNota\nPrimero\t10\tBien\nSegundo\t20\tMejor\nTercero\t30\tGenial"); }
    if (tipo == PR_E_GRAFICO) { w = W >= 1900 ? 1200 : 1040; h = 640; scpy(e->texto, PR_TEXTO, "\tVentas\tCostes\nEne\t12\t8\nFeb\t18\t11\nMar\t15\t9\nAbr\t22\t13"); }
    e->x = (int16_t)((W - w) / 2); e->y = (int16_t)((PR_ALTO - h) / 2); e->w = (int16_t)w; e->h = (int16_t)h;
    return dp->nelem++;
}
int pr_elem_quita(struct pr_pres *p, int d, int e)
{
    if (d < 0 || d >= (int)p->n || e < 0 || e >= p->d[d].nelem) return -1;
    struct pr_diapo *dp = &p->d[d];
    for (int k = e; k + 1 < dp->nelem; k++) dp->e[k] = dp->e[k + 1];
    dp->nelem--; return 0;
}
int pr_elem_orden(struct pr_pres *p, int d, int e, int al_frente)
{
    if (d < 0 || d >= (int)p->n || e < 0 || e >= p->d[d].nelem) return -1;
    struct pr_diapo *dp = &p->d[d]; struct pr_elem t = dp->e[e];
    if (al_frente) { for (int k = e; k + 1 < dp->nelem; k++) dp->e[k] = dp->e[k + 1]; dp->e[dp->nelem - 1] = t; return dp->nelem - 1; }
    for (int k = e; k > 0; k--) dp->e[k] = dp->e[k - 1];
    dp->e[0] = t; return 0;
}
int pr_texto(struct pr_pres *p, int d, int e, const char *t)
{
    if (d < 0 || d >= (int)p->n || e < 0 || e >= p->d[d].nelem || !t) return -1;
    scpy(p->d[d].e[e].texto, PR_TEXTO, t); return 0;
}
int pr_pon_tema(struct pr_pres *p, int t) { if (t < 0 || t >= PR_TEMAS) return -1; p->tema = (uint8_t)t; return 0; }
int pr_pon_formato(struct pr_pres *p, int ancho43)
{
    ancho43 = ancho43 ? 1 : 0;
    if (ancho43 == p->ancho43) return 0;
    int W0 = pr_ancho(p); p->ancho43 = (uint8_t)ancho43; int W1 = pr_ancho(p);
    for (uint32_t i = 0; i < p->n; i++) for (int k = 0; k < p->d[i].nelem; k++) {
        struct pr_elem *e = &p->d[i].e[k];
        e->x = (int16_t)(e->x * W1 / W0); e->w = (int16_t)mx(8, e->w * W1 / W0);
    }
    return 0;
}

/* ------------------------------------------------------------------ archivo */
struct sal { char *o; uint32_t cap, n; int lleno; };
static void ps(struct sal *s, const char *t) { while (*t) { if (s->n + 1 >= s->cap) { s->lleno = 1; return; } s->o[s->n++] = *t++; } }
static void pc(struct sal *s, char c) { char t[2] = { c, 0 }; ps(s, t); }
static void pd(struct sal *s, int64_t v) { char t[24]; int k = 0; if (v < 0) { pc(s, '-'); v = -v; } do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v); while (k) pc(s, t[--k]); }
static void pesc(struct sal *s, const char *t)               /* el texto en una linea: \n y \\ escapados */
{
    for (; *t; t++) { if (*t == '\n') ps(s, "\\n"); else if (*t == '\\') ps(s, "\\\\"); else if (*t == '\t') ps(s, "\\t"); else if (*t == '\r') {} else pc(s, *t); }
}
static void pcol(struct sal *s, uint32_t c)
{
    if (c == PR_NADA) { ps(s, "-"); return; }
    if ((c & 0xFF000000u) == 0x01000000u) { pc(s, 't'); pd(s, c & 0xFF); return; }
    static const char H[] = "0123456789abcdef";
    for (int k = 20; k >= 0; k -= 4) pc(s, H[(c >> k) & 15]);
}
int pr_guarda(const struct pr_pres *p, char *out, uint32_t cap)
{
    struct sal s = { out, cap, 0, 0 };
    ps(&s, "SOMA-PRES 1\nnombre "); pesc(&s, p->nombre); ps(&s, "\ntema "); pd(&s, p->tema);
    ps(&s, p->ancho43 ? "\nformato 4:3\n" : "\nformato 16:9\n");
    if (p->pie[0]) { ps(&s, "pie "); pesc(&s, p->pie); pc(&s, '\n'); }          /* SOMA_639_PRES_PRO: el patron */
    if (p->pie_num) ps(&s, "pienum 1\n");
    if (p->logo[0]) { ps(&s, "logo "); pesc(&s, p->logo); pc(&s, '\n'); }
    for (uint32_t i = 0; i < p->n; i++) {
        const struct pr_diapo *dp = &p->d[i];
        ps(&s, "diapo "); ps(&s, pr_nombre_diseno(dp->diseno)); pc(&s, ' '); ps(&s, pr_nombre_trans(dp->trans)); pc(&s, ' ');
        pd(&s, dp->trans_ms); pc(&s, ' '); pcol(&s, dp->fondo); pc(&s, ' '); pd(&s, dp->oculta); pc(&s, '\n');
        if (dp->notas[0]) { ps(&s, "notas "); pesc(&s, dp->notas); pc(&s, '\n'); }
        for (int k = 0; k < dp->nelem; k++) {
            const struct pr_elem *e = &dp->e[k];
            static const char *const TN[PR_E_N] = { "", "texto", "imagen", "forma", "tabla", "grafico" };
            ps(&s, "elem "); ps(&s, TN[e->tipo < PR_E_N ? e->tipo : 0]); pc(&s, ' '); pd(&s, e->papel); pc(&s, ' ');
            pd(&s, e->x); pc(&s, ' '); pd(&s, e->y); pc(&s, ' '); pd(&s, e->w); pc(&s, ' '); pd(&s, e->h); pc(&s, ' ');
            if (e->tipo == PR_E_TABLA) { pc(&s, 'e'); pd(&s, e->forma & 7); } else if (e->tipo == PR_E_GRAFICO) ps(&s, pr_nombre_grafico(e->forma)); else ps(&s, pr_nombre_forma(e->forma));
            pc(&s, ' '); pd(&s, e->alin); pc(&s, ' '); pd(&s, e->valin); pc(&s, ' '); pd(&s, e->flags); pc(&s, ' ');
            pd(&s, e->familia); pc(&s, ' '); pd(&s, e->tam); pc(&s, ' '); pcol(&s, e->color); pc(&s, ' '); pcol(&s, e->relleno); pc(&s, ' ');
            pcol(&s, e->borde); pc(&s, ' '); pd(&s, e->grosor); pc(&s, ' '); pd(&s, e->opacidad); pc(&s, ' '); ps(&s, pr_nombre_anim(e->anim)); pc(&s, ' ');
            pd(&s, e->anim_orden); pc(&s, ' '); pd(&s, e->recorte); pc(&s, '\n');
            if (e->texto[0]) { ps(&s, "texto "); pesc(&s, e->texto); pc(&s, '\n'); }
            if (e->ruta[0]) { ps(&s, "ruta "); pesc(&s, e->ruta); pc(&s, '\n'); }
        }
    }
    if (s.lleno) return -1;
    out[s.n] = 0;
    return (int)s.n;
}
/* lectura */
struct ent { const char *s; uint32_t n, i; };
static int es(const char *a, uint32_t an, const char *b) { uint32_t bn = slen(b); if (an != bn) return 0; for (uint32_t i = 0; i < an; i++) if (a[i] != b[i]) return 0; return 1; }
static int pal(struct ent *e, const char **w, uint32_t *wn)        /* siguiente palabra de la linea */
{
    while (e->i < e->n && e->s[e->i] == ' ') e->i++;
    if (e->i >= e->n || e->s[e->i] == '\n') return 0;
    *w = e->s + e->i; uint32_t k = 0;
    while (e->i < e->n && e->s[e->i] != ' ' && e->s[e->i] != '\n') { e->i++; k++; }
    *wn = k; return 1;
}
static int num(struct ent *e, int64_t lo, int64_t hi, int64_t *v)
{
    const char *w; uint32_t n; if (!pal(e, &w, &n) || n > 12) return 0;
    int neg = 0; uint32_t i = 0; if (w[0] == '-') { neg = 1; i = 1; } if (i >= n) return 0;
    int64_t r = 0; for (; i < n; i++) { if (w[i] < '0' || w[i] > '9') return 0; r = r * 10 + (w[i] - '0'); }
    if (neg) r = -r;
    if (r < lo || r > hi) return 0;
    *v = r; return 1;
}
static int col(struct ent *e, uint32_t *c)
{
    const char *w; uint32_t n; if (!pal(e, &w, &n)) return 0;
    if (n == 1 && w[0] == '-') { *c = PR_NADA; return 1; }
    if (w[0] == 't' && n >= 2 && n <= 3) { uint32_t v = 0; for (uint32_t i = 1; i < n; i++) { if (w[i] < '0' || w[i] > '9') return 0; v = v * 10 + (uint32_t)(w[i] - '0'); } if (v >= PR_CT_N) return 0; *c = PR_C(v); return 1; }
    if (n != 6) return 0;
    uint32_t v = 0;
    for (uint32_t i = 0; i < 6; i++) { char h = w[i]; int d = h >= '0' && h <= '9' ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 : h >= 'A' && h <= 'F' ? h - 'A' + 10 : -1; if (d < 0) return 0; v = v << 4 | (uint32_t)d; }
    *c = v; return 1;
}
static int nombre_de(struct ent *e, const char *const *tabla, int n)
{
    const char *w; uint32_t wn; if (!pal(e, &w, &wn)) return -1;
    for (int k = 0; k < n; k++) if (es(w, wn, tabla[k])) return k;
    return -1;
}
static int resto(struct ent *e, char *d, uint32_t cap)              /* el resto de la linea, desescapado */
{
    if (e->i < e->n && e->s[e->i] == ' ') e->i++;
    uint32_t k = 0;
    while (e->i < e->n && e->s[e->i] != '\n') {
        char c = e->s[e->i++];
        if (c == '\\' && e->i < e->n && e->s[e->i] != '\n') { char x = e->s[e->i++]; c = x == 'n' ? '\n' : x == 't' ? '\t' : x == '\\' ? '\\' : 0; if (!c) return 0; }
        if (k + 1 >= cap) return 0;
        d[k++] = c;
    }
    d[k] = 0; return 1;
}
static int fin_linea(struct ent *e) { while (e->i < e->n && e->s[e->i] == ' ') e->i++; if (e->i < e->n && e->s[e->i] != '\n') return 0; if (e->i < e->n) e->i++; return 1; }
static int utf8_ok(const char *s)
{
    const uint8_t *u = (const uint8_t *)s;
    while (*u) {
        uint32_t n = *u < 0x80 ? 0 : (*u & 0xE0) == 0xC0 ? 1 : (*u & 0xF0) == 0xE0 ? 2 : (*u & 0xF8) == 0xF0 ? 3 : 9;
        if (n == 9 || (*u < 0x20 && *u != '\n' && *u != '\t')) return 0;
        for (uint32_t k = 1; k <= n; k++) if ((u[k] & 0xC0) != 0x80) return 0;
        u += n + 1;
    }
    return 1;
}
#define NUM(lo, hi, dst, T) do { if (!num(&e, (lo), (hi), &v)) return -1; dst = (T)v; } while (0)
int pr_lee(struct pr_pres *p, const char *txt, uint32_t n)
{
    struct ent e = { txt, n, 0 };
    const char *w; uint32_t wn;
    if (!pal(&e, &w, &wn) || !es(w, wn, "SOMA-PRES") || !pal(&e, &w, &wn) || !es(w, wn, "1") || !fin_linea(&e)) return -1;
    pr_nueva(p, "", 0, 0); p->n = 0;
    struct pr_diapo *dp = 0; struct pr_elem *el = 0;
    static const char *const TN[PR_E_N - 1] = { "texto", "imagen", "forma", "tabla", "grafico" };
    while (e.i < e.n) {
        if (e.s[e.i] == '\n') { e.i++; continue; }
        if (!pal(&e, &w, &wn)) return -1;
        int64_t v;
        if (es(w, wn, "nombre")) { if (!resto(&e, p->nombre, sizeof p->nombre)) return -1; }
        else if (es(w, wn, "tema")) { NUM(0, PR_TEMAS - 1, p->tema, uint8_t); }
        else if (es(w, wn, "pie")) { if (!resto(&e, p->pie, sizeof p->pie) || !utf8_ok(p->pie)) return -1; }     /* SOMA_639_PRES_PRO */
        else if (es(w, wn, "pienum")) { NUM(0, 1, p->pie_num, uint8_t); }
        else if (es(w, wn, "logo")) { if (!resto(&e, p->logo, sizeof p->logo) || !utf8_ok(p->logo)) return -1; }
        else if (es(w, wn, "formato")) { if (!pal(&e, &w, &wn)) return -1; if (es(w, wn, "4:3")) p->ancho43 = 1; else if (es(w, wn, "16:9")) p->ancho43 = 0; else return -1; }
        else if (es(w, wn, "diapo")) {
            if (p->n >= PR_MAX) return -1;
            dp = &p->d[p->n++]; zero(dp, sizeof *dp); el = 0;
            int d = nombre_de(&e, DIS_N, PR_D_N), t = nombre_de(&e, TRANS_N, PR_T_N);
            if (d < 0 || t < 0) return -1;
            dp->diseno = (uint8_t)d; dp->trans = (uint8_t)t;
            NUM(0, 5000, dp->trans_ms, uint16_t);
            if (!col(&e, &dp->fondo)) return -1;
            NUM(0, 1, dp->oculta, uint8_t);
        }
        else if (es(w, wn, "notas")) { if (!dp || !resto(&e, dp->notas, sizeof dp->notas)) return -1; }
        else if (es(w, wn, "elem")) {
            if (!dp || dp->nelem >= PR_ELEM) return -1;
            el = &dp->e[dp->nelem++]; zero(el, sizeof *el);
            int t = nombre_de(&e, TN, PR_E_N - 1); if (t < 0) return -1; el->tipo = (uint8_t)(t + 1);
            int64_t a[4];
            NUM(0, PR_P_N - 1, el->papel, uint8_t);
            if (!num(&e, -4000, 6000, &a[0]) || !num(&e, -4000, 6000, &a[1]) || !num(&e, 1, 8000, &a[2]) || !num(&e, 0, 8000, &a[3])) return -1;
            el->x = (int16_t)a[0]; el->y = (int16_t)a[1]; el->w = (int16_t)a[2]; el->h = (int16_t)a[3];
            int f;
            if (el->tipo == PR_E_TABLA) { const char *fw; uint32_t fn; if (!pal(&e, &fw, &fn) || fn != 2 || fw[0] != 'e' || fw[1] < '0' || fw[1] > '7') return -1; f = fw[1] - '0'; }
            else { f = el->tipo == PR_E_GRAFICO ? nombre_de(&e, GRAF_N, PR_G_N) : nombre_de(&e, FORMA_N, PR_F_N); }
            if (f < 0) return -1;
            el->forma = (uint8_t)f;
            NUM(0, 2, el->alin, uint8_t);
            NUM(0, 2, el->valin, uint8_t);
            NUM(0, 31, el->flags, uint8_t);
            NUM(0, PR_FAM_N - 1, el->familia, uint8_t);
            NUM(6, 400, el->tam, uint16_t);
            if (!col(&e, &el->color) || !col(&e, &el->relleno) || !col(&e, &el->borde)) return -1;
            NUM(0, 64, el->grosor, uint8_t);
            NUM(0, 100, el->opacidad, uint8_t);
            int an = nombre_de(&e, ANIM_N, PR_AN_N); if (an < 0) return -1; el->anim = (uint8_t)an;
            NUM(0, 99, el->anim_orden, uint8_t);
            NUM(0, 1, el->recorte, uint8_t);
        }
        else if (es(w, wn, "texto")) { if (!el || !resto(&e, el->texto, PR_TEXTO) || !utf8_ok(el->texto)) return -1; }
        else if (es(w, wn, "ruta")) { if (!el || !resto(&e, el->ruta, PR_RUTA) || !utf8_ok(el->ruta)) return -1; }
        else return -1;
        if (!fin_linea(&e)) return -1;
    }
    if (!p->n || !utf8_ok(p->nombre)) return -1;
    return 0;
}

/* ------------------------------------------------------------------ maquetar texto */
static uint32_t u8_sig(const char *s, uint32_t i, uint32_t n) { i++; while (i < n && ((unsigned char)s[i] & 0xC0) == 0x80) i++; return i; }
int pr_maqueta(const char *t, int w, int px, int fl, int vinetas, pr_ancho_fn f, void *u, struct pr_linea *L, int max)
{
    uint32_t n = slen(t), i = 0; int nl = 0; uint16_t cuenta[5] = { 0, 0, 0, 0, 0 };
    if (w < 1) w = 1;
    while (i <= n && nl < max) {
        uint32_t pe = i; while (pe < n && t[pe] != '\n') pe++;   /* el parrafo [i, pe) */
        uint32_t a = i; int nivel = 0; while (a < pe && t[a] == '\t' && nivel < 4) { a++; nivel++; }
        if (a < pe) { cuenta[nivel]++; for (int k = nivel + 1; k < 5; k++) cuenta[k] = 0; }
        int sangra = (vinetas ? (nivel + 1) : nivel) * px * 11 / 10, ww = mx(px, w - sangra);
        int primera = 1;
        if (a == pe) { L[nl].ini = (uint16_t)a; L[nl].len = 0; L[nl].nivel = (uint8_t)nivel; L[nl].primera = 1; L[nl].num = 0; nl++; }
        while (a < pe && nl < max) {
            uint32_t ult_esp = 0, k = a, fin = a;
            while (k < pe) {                                    /* lo que cabe */
                uint32_t sg = u8_sig(t, k, pe);
                if (f(u, t + a, sg - a, px, fl) > ww) break;
                if (t[k] == ' ') ult_esp = k;
                k = sg; fin = k;
            }
            uint32_t corte = fin;
            if (fin < pe) {
                if (ult_esp > a) corte = ult_esp;               /* en el ultimo espacio */
                else if (fin == a) corte = u8_sig(t, a, pe);    /* ni una letra cabe: una, al menos */
            }
            uint32_t len = corte - a; while (len && t[a + len - 1] == ' ') len--;
            L[nl].ini = (uint16_t)a; L[nl].len = (uint16_t)len; L[nl].nivel = (uint8_t)nivel; L[nl].primera = (uint8_t)primera; L[nl].num = cuenta[nivel]; nl++;
            primera = 0;
            a = corte; while (a < pe && t[a] == ' ') a++;
        }
        i = pe + 1;
        if (pe >= n) break;
    }
    return nl;
}
int pr_alto_texto(int nl, const struct pr_linea *L, int px, int vinetas)
{
    int h = 0, lh = px * 12 / 10, gap = vinetas ? px * 35 / 100 : px * 12 / 100;
    for (int k = 0; k < nl; k++) h += lh + (k && L[k].primera ? gap : 0);
    return h;
}
int pr_autoajuste(const char *t, int w, int h, int px, int fl, int vinetas, pr_ancho_fn f, void *u)
{
    struct pr_linea L[PR_LINEAS]; int min = mx(6, px / 2);
    for (;;) {
        int nl = pr_maqueta(t, w, px, fl, vinetas, f, u, L, PR_LINEAS);
        if ((pr_alto_texto(nl, L, px, vinetas) <= h && nl < PR_LINEAS) || px <= min) return px;
        px = mx(min, px * 93 / 100);
    }
}

/* ------------------------------------------------------------------ rasterizar (formas con antialias: 4 sub-lineas por fila y x en 1/16 px) */
static void mezcla(uint32_t *d, uint32_t c, uint32_t a)               /* a = 0..255 */
{
    if (!a) return;
    if (a >= 255) { *d = c & 0x00FFFFFFu; return; }
    uint32_t o = *d, r = (((c >> 16) & 255) * a + ((o >> 16) & 255) * (255 - a)) / 255, g = (((c >> 8) & 255) * a + ((o >> 8) & 255) * (255 - a)) / 255, b = ((c & 255) * a + (o & 255) * (255 - a)) / 255;
    *d = r << 16 | g << 8 | b;
}
/* figura por intervalos: para cada sub-linea yy (1/16 px), los cortes x (1/16 px) por parejas [x0, x1), [x2, x3)...; devuelve cuantos */
#define CORTES 16
typedef int (*interv_fn)(const void *s, int32_t yy, int32_t *xs);
static void rellena(uint32_t *buf, int W, int H, int32_t y0, int32_t y1, int32_t x0, int32_t x1, interv_fn fi, const void *st, uint32_t argb)
{
    uint32_t A = argb >> 24; if (!A) return;
    int py0 = mx(0, (int)(y0 >> 4)), py1 = mn(H, (int)((y1 + 15) >> 4)), px0 = mx(0, (int)(x0 >> 4)), px1 = mn(W, (int)((x1 + 15) >> 4));
    if (py0 >= py1 || px0 >= px1) return;
    uint16_t cov[1024];                                             /* en la pila: se puede dibujar desde varios hilos a la vez */
    for (int q0 = px0; q0 < px1; q0 += 1024) {
    int pxa = q0, pxb = mn(px1, q0 + 1024);
    for (int y = py0; y < py1; y++) {
        int usado = 0, c0 = pxb, c1 = pxa;
        for (int s = 0; s < 4; s++) {
            int32_t yy = (int32_t)y * 16 + s * 4 + 2, xs[CORTES];
            int nc = fi(st, yy, xs);
            for (int c = 0; c + 1 < nc; c += 2) {
            int32_t xa = (int32_t)mx64(xs[c], (int64_t)pxa * 16), xb = (int32_t)mn64(xs[c + 1], (int64_t)pxb * 16);
            if (xa >= xb) continue;
            if (!usado) { for (int x = pxa; x < pxb; x++) cov[x - pxa] = 0; usado = 1; }
            int ia = xa >> 4, ib = (xb - 1) >> 4;
            if (ia < c0) c0 = ia;
            if (ib + 1 > c1) c1 = ib + 1;
            if (ia == ib) cov[ia - pxa] += (uint16_t)(xb - xa);
            else { cov[ia - pxa] += (uint16_t)(16 - (xa & 15)); for (int x = ia + 1; x < ib; x++) cov[x - pxa] += 16; cov[ib - pxa] += (uint16_t)(xb - (ib << 4)); }
            }
        }
        if (!usado) continue;
        uint32_t *fila = buf + (uint64_t)y * W;
        for (int x = c0; x < c1; x++) { uint32_t c = cov[x - pxa]; if (c) mezcla(&fila[x], argb, c >= 64 ? A : A * c / 64); }
    }
    }
}
struct poli { int n; int32_t x[72], y[72]; };   /* SOMA_639: hasta 72 vertices (los sectores de los graficos) */
static int poli_iv(const void *s, int32_t yy, int32_t *xs)            /* poligono simple cualquiera (par-impar): cortes ordenados */
{
    const struct poli *p = (const struct poli *)s; int nc = 0;
    for (int k = 0; k < p->n && nc < CORTES; k++) {
        int32_t ax = p->x[k], ay = p->y[k], bx = p->x[(k + 1) % p->n], by = p->y[(k + 1) % p->n];
        if (ay == by) continue;
        if (ay > by) { int32_t t = ax; ax = bx; bx = t; t = ay; ay = by; by = t; }
        if (yy < ay || yy >= by) continue;
        int32_t x = (int32_t)(ax + (int64_t)(bx - ax) * (yy - ay) / (by - ay));
        int j = nc++; while (j > 0 && xs[j - 1] > x) { xs[j] = xs[j - 1]; j--; } xs[j] = x;
    }
    return nc & ~1;
}
static void poligono(uint32_t *buf, int W, int H, const struct poli *p, uint32_t argb)
{
    int32_t x0 = INT32_MAX, x1 = INT32_MIN, y0 = INT32_MAX, y1 = INT32_MIN;
    for (int k = 0; k < p->n; k++) { x0 = mn(x0, p->x[k]); x1 = mx(x1, p->x[k]); y0 = mn(y0, p->y[k]); y1 = mx(y1, p->y[k]); }
    rellena(buf, W, H, y0, y1, x0, x1, poli_iv, p, argb);
}
struct elip { int64_t cx, cy, a, b, r; int64_t x0, x1, y0, y1; int redondo; };
static int elip_iv(const void *s, int32_t yy, int32_t *xs)
{
    int32_t *xa = &xs[0], *xb = &xs[1];
    const struct elip *e = (const struct elip *)s;
    if (!e->redondo) {
        int64_t dy = yy - e->cy; if (dy <= -e->b || dy >= e->b) return 0;
        int64_t dx = (int64_t)e->a * isqrt64((uint64_t)(e->b * e->b - dy * dy) << 8) / (e->b << 4);
        *xa = (int32_t)(e->cx - dx); *xb = (int32_t)(e->cx + dx); return dx > 0 ? 2 : 0;
    }
    if (yy < e->y0 || yy >= e->y1) return 0;                            /* rectangulo redondeado de radio r */
    int64_t r = e->r, d = 0;
    if (yy < e->y0 + r) d = e->y0 + r - yy; else if (yy >= e->y1 - r) d = yy - (e->y1 - r) + 1;
    int64_t in = d ? r - (int64_t)isqrt64((uint64_t)(r * r - mn64(d * d, r * r))) : 0;
    *xa = (int32_t)(e->x0 + in); *xb = (int32_t)(e->x1 - in); return *xb > *xa ? 2 : 0;
}
void pr_rellena_forma(uint32_t *buf, int W, int H, int forma, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t argb)
{
    if (w <= 0 || h <= 0) return;
    if (forma == PR_F_ELIPSE) { struct elip e = { x + w / 2, y + h / 2, w / 2, h / 2, 0, 0, 0, 0, 0, 0 }; if (e.b < 1) return; rellena(buf, W, H, y, y + h, x, x + w, elip_iv, &e, argb); return; }
    if (forma == PR_F_REDONDO || forma == PR_F_RECT) {
        int64_t r = forma == PR_F_REDONDO ? mn64(mn64(w, h) / 2, mx64(16, mn64(w, h) / 6)) : 0;
        struct elip e = { 0, 0, 0, 0, r, x, x + w, y, y + h, 1 }; rellena(buf, W, H, y, y + h, x, x + w, elip_iv, &e, argb); return;
    }
    if (forma == PR_F_TRIANGULO) { struct poli p = { 3, { x + w / 2, x + w, x }, { y, y + h, y + h } }; poligono(buf, W, H, &p, argb); return; }
    if (forma == PR_F_FLECHA) {
        int32_t cab = mn(w / 2, h), t = h * 2 / 5;
        struct poli a = { 7, { x, x + w - cab, x + w - cab, x + w, x + w - cab, x + w - cab, x },               /* una sola figura: sin costuras */
                             { y + (h - t) / 2, y + (h - t) / 2, y, y + h / 2, y + h, y + (h + t) / 2, y + (h + t) / 2 } };
        poligono(buf, W, H, &a, argb); return;
    }
    if (forma == PR_F_ESTRELLA) {                                       /* diez vertices, una sola figura */
        static const int16_t CO[10][2] = { { 0, -1000 }, { 225, -309 }, { 951, -309 }, { 363, 118 }, { 588, 809 }, { 0, 382 }, { -588, 809 }, { -363, 118 }, { -951, -309 }, { -225, -309 } };
        int32_t cx = x + w / 2, cy = y + h * 11 / 20, rx = w / 2, ry = h * 11 / 20;
        int32_t px[10], py[10]; for (int k = 0; k < 10; k++) { px[k] = cx + rx * CO[k][0] / 1000; py[k] = cy + ry * CO[k][1] / 1000; }
        struct poli c; c.n = 10; for (int k = 0; k < 10; k++) { c.x[k] = px[k]; c.y[k] = py[k]; }
        poligono(buf, W, H, &c, argb);
        return;
    }
}
void pr_raya(uint32_t *buf, int W, int H, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t g, uint32_t argb)
{
    int64_t dx = x1 - x0, dy = y1 - y0; uint32_t l = isqrt64((uint64_t)(dx * dx + dy * dy)); if (!l) return;
    if (g < 8) g = 8;
    int32_t nx = (int32_t)(-dy * g / 2 / (int64_t)l), ny = (int32_t)(dx * g / 2 / (int64_t)l);
    struct poli p = { 4, { x0 + nx, x1 + nx, x1 - nx, x0 - nx }, { y0 + ny, y1 + ny, y1 - ny, y0 - ny } };
    poligono(buf, W, H, &p, argb);
}
/* contorno: la forma de fuera menos la de dentro no se puede restar en un solo pase; se pinta el borde como rayas (rect, linea) o
 * como dos figuras (fuera con el color del borde y dentro con el relleno), que es lo que hace el que llama */

/* ------------------------------------------------------------------ dibujar una diapositiva */
static void imagen(uint32_t *buf, int W, int H, int x, int y, int w, int h, const uint32_t *src, uint32_t sw, uint32_t sh, int encajar, int alfa);
static uint32_t argb_de(uint32_t c, int alfa);
#include "pres_datos.inc"                                                /* SOMA_639_PRES_PRO */
static uint32_t argb_de(uint32_t c, int alfa) { return (uint32_t)(alfa > 255 ? 255 : alfa < 0 ? 0 : alfa) << 24 | (c & 0x00FFFFFFu); }
static void fondo(const struct pr_pres *p, const struct pr_diapo *dp, uint32_t *buf, int W, int H)
{
    const struct pr_tema *t = pr_tema(p->tema);
    uint32_t a = dp->fondo != PR_NADA ? pr_color(p, dp->fondo) : t->c[PR_CT_FONDO], b = dp->fondo != PR_NADA ? a : t->c[PR_CT_FONDO2];
    for (int y = 0; y < H; y++) {
        uint32_t k = H > 1 ? (uint32_t)y * 255u / (uint32_t)(H - 1) : 0, c = a;
        if (a != b) { c = 0; for (int s = 16; s >= 0; s -= 8) c |= ((((a >> s) & 255) * (255 - k) + ((b >> s) & 255) * k) / 255) << s; }
        uint32_t *f = buf + (uint64_t)y * W; for (int x = 0; x < W; x++) f[x] = c;
    }
}
static void adorno(const struct pr_pres *p, const struct pr_diapo *dp, uint32_t *buf, int W, int H)
{
    const struct pr_tema *t = pr_tema(p->tema); int CW = pr_ancho(p);
    int64_t s16 = (int64_t)W * 16 / CW;                                   /* lienzo -> 1/16 px */
    #define X(v) ((int32_t)((int64_t)(v) * s16))
    uint32_t ac = t->c[PR_CT_ACENTO], ac2 = t->c[PR_CT_ACENTO2];
    int portada = dp->diseno == PR_D_PORTADA || dp->diseno == PR_D_SECCION;
    switch (t->deco) {
    case 1: pr_rellena_forma(buf, W, H, PR_F_RECT, 0, 0, X(portada ? 36 : 18), H * 16, argb_de(ac, 255)); break;
    case 2: pr_rellena_forma(buf, W, H, PR_F_RECT, 0, X(PR_ALTO - (portada ? 60 : 24)), W * 16, X(portada ? 60 : 24), argb_de(ac, 255));
            pr_rellena_forma(buf, W, H, PR_F_RECT, 0, X(PR_ALTO - (portada ? 72 : 30)), W * 16, X(portada ? 12 : 6), argb_de(ac2, 255)); break;
    case 3: pr_rellena_forma(buf, W, H, PR_F_ELIPSE, X(CW - 420), X(-260), X(760), X(760), argb_de(ac, portada ? 40 : 26));
            pr_rellena_forma(buf, W, H, PR_F_ELIPSE, X(-220), X(PR_ALTO - 300), X(520), X(520), argb_de(ac2, portada ? 34 : 20)); break;
    case 4: if (portada) { pr_rellena_forma(buf, W, H, PR_F_ELIPSE, X(CW - 520), X(-200), X(820), X(820), argb_de(ac, 22)); pr_rellena_forma(buf, W, H, PR_F_ELIPSE, X(CW - 330), X(120), X(420), X(420), argb_de(ac2, 18)); }
            break;
    case 5: { int m = 28, g = 3; uint32_t c = argb_de(t->c[PR_CT_SUAVE], 120);
              pr_rellena_forma(buf, W, H, PR_F_RECT, X(m), X(m), X(CW - 2 * m), X(g), c); pr_rellena_forma(buf, W, H, PR_F_RECT, X(m), X(PR_ALTO - m - g), X(CW - 2 * m), X(g), c);
              pr_rellena_forma(buf, W, H, PR_F_RECT, X(m), X(m), X(g), X(PR_ALTO - 2 * m), c); pr_rellena_forma(buf, W, H, PR_F_RECT, X(CW - m - g), X(m), X(g), X(PR_ALTO - 2 * m), c); } break;
    default: break;
    }
    #undef X
}
static int fam(const struct pr_pres *p, const struct pr_elem *e)
{
    if (e->familia != PR_FAM_TEMA) return e->familia;
    const struct pr_tema *t = pr_tema(p->tema);
    return e->papel == PR_P_TITULO ? t->fam_titulo : t->fam_texto;
}
static const char *pista(const struct pr_elem *e)
{
    switch (e->papel) {
    case PR_P_TITULO: return "Haz clic para a\xc3\xb1" "adir un t\xc3\xadtulo";
    case PR_P_SUBTITULO: return "Haz clic para a\xc3\xb1" "adir un subt\xc3\xadtulo";
    case PR_P_IMAGEN: return "Imagen";
    default: return "Haz clic para a\xc3\xb1" "adir texto";
    }
}
static void imagen(uint32_t *buf, int W, int H, int x, int y, int w, int h, const uint32_t *src, uint32_t sw, uint32_t sh, int encajar, int alfa)
{
    if (w <= 0 || h <= 0 || !sw || !sh) return;
    /* parte de la fuente que se ve (llenar: recorta lo que sobra; encajar: entera, centrada) */
    int64_t fx = 0, fy = 0, fw = sw, fh = sh, dx = x, dy = y, dw = w, dh = h;
    if (!encajar) { if ((int64_t)sw * h > (int64_t)sh * w) { fw = (int64_t)sh * w / h; fx = (sw - fw) / 2; } else { fh = (int64_t)sw * h / w; fy = (sh - fh) / 2; } }
    else { if ((int64_t)sw * h > (int64_t)sh * w) { dh = (int64_t)w * sh / sw; dy = y + (h - dh) / 2; } else { dw = (int64_t)h * sw / sh; dx = x + (w - dw) / 2; } }
    if (fw < 1) fw = 1;
    if (fh < 1) fh = 1;
    int64_t y0 = mx64(0, dy), y1 = mn64(H, dy + dh), x0 = mx64(0, dx), x1 = mn64(W, dx + dw);
    for (int64_t yy = y0; yy < y1; yy++) {
        int64_t sy256 = ((yy - dy) * 256 + 128) * fh / dh - 128 + fy * 256; if (sy256 < 0) sy256 = 0;
        int64_t sy = sy256 >> 8, ty = sy256 & 255; if (sy >= sh - 1) { sy = sh - 1; ty = 0; }
        const uint32_t *r0 = src + sy * sw, *r1 = src + (sy + 1 < (int64_t)sh ? sy + 1 : sy) * sw;
        uint32_t *f = buf + yy * W;
        for (int64_t xx = x0; xx < x1; xx++) {
            int64_t sx256 = ((xx - dx) * 256 + 128) * fw / dw - 128 + fx * 256; if (sx256 < 0) sx256 = 0;
            int64_t sx = sx256 >> 8, tx = sx256 & 255; if (sx >= sw - 1) { sx = sw - 1; tx = 0; }
            int64_t sx1 = sx + 1 < (int64_t)sw ? sx + 1 : sx;
            uint32_t a = r0[sx], b = r0[sx1], c = r1[sx], d = r1[sx1], o = 0;
            for (int s = 0; s <= 16; s += 8) {
                uint32_t v = (uint32_t)((((a >> s) & 255) * (256 - tx) + ((b >> s) & 255) * tx) * (256 - ty) + (((c >> s) & 255) * (256 - tx) + ((d >> s) & 255) * tx) * ty) >> 16;
                o |= v << s;
            }
            mezcla(&f[xx], o, (uint32_t)alfa);
        }
    }
}
/* la maquetacion de un texto en la caja (ox, oy, ow, oh en 1/16 px) */
static void maq(const struct pr_pres *p, const struct pr_elem *e, const struct pr_lienzo *L, int64_t s16, int32_t ox, int32_t oy, int32_t ow, int32_t oh, int px_esc, const char *t, struct pr_maq *m)
{
    m->t = t; m->vacio = !e->texto[0];
    m->vin = !m->vacio && (e->flags & (PR_VINETAS | PR_NUMERADA)) ? 1 : 0;
    m->fl = (e->flags & (PR_NEGRITA | PR_CURSIVA)) | fam(p, e) << 8;
    int pad = e->tipo == PR_E_FORMA ? (int)(mn(ow, oh) / 16 / 10) : 0;
    m->x = ox / 16 + pad; m->y = oy / 16 + pad; m->w = ow / 16 - 2 * pad; m->h = oh / 16 - 2 * pad;
    int px = (int)((int64_t)e->tam * s16 / 16) * px_esc / 1000; if (px < 4) px = 4;
    px = pr_autoajuste(t, m->w, m->h, px, m->fl, m->vin, L->ancho, L->u);
    m->px = px; m->nl = pr_maqueta(t, m->w, px, m->fl, m->vin, L->ancho, L->u, m->L, PR_LINEAS);
    int alto = pr_alto_texto(m->nl, m->L, px, m->vin); m->lh = px * 12 / 10; m->gap = m->vin ? px * 35 / 100 : px * 12 / 100;
    int yy = e->valin == PR_V_MEDIO ? m->y + (m->h - alto) / 2 : e->valin == PR_V_ABAJO ? m->y + m->h - alto : m->y;
    if (m->nl == 0) { m->L[0].ini = 0; m->L[0].len = 0; m->L[0].nivel = 0; m->L[0].primera = 1; m->L[0].num = 0; m->nl = 1; }
    for (int k = 0; k < m->nl; k++) {
        if (k && m->L[k].primera) yy += m->gap;
        int sangra = (m->vin ? m->L[k].nivel + 1 : m->L[k].nivel) * px * 11 / 10;
        int lw = L->ancho(L->u, t + m->L[k].ini, m->L[k].len, px, m->fl);
        m->lx[k] = e->alin == PR_A_CENTRO ? m->x + sangra + (m->w - sangra - lw) / 2 : e->alin == PR_A_DER ? m->x + m->w - lw : m->x + sangra;
        m->ly[k] = yy; yy += m->lh;
    }
}
void pr_maquetar_elem(const struct pr_pres *p, const struct pr_elem *e, int W, const struct pr_lienzo *L, struct pr_maq *m)
{
    int64_t s16 = (int64_t)W * 16 / pr_ancho(p);
    maq(p, e, L, s16, (int32_t)(e->x * s16), (int32_t)(e->y * s16), (int32_t)(e->w * s16), (int32_t)(e->h * s16), 1000, e->texto, m);
}
int pr_linea_de(const struct pr_maq *m, uint32_t off)
{
    int k = 0;
    for (int i = 0; i < m->nl; i++) if (m->L[i].ini <= off) k = i;       /* la ultima que empieza antes (o en) el cursor */
    return k;
}
void pr_cursor_xy(const struct pr_maq *m, const struct pr_lienzo *L, uint32_t off, int *x, int *y, int *h)
{
    int k = pr_linea_de(m, off);
    uint32_t ini = m->L[k].ini, fin = ini + m->L[k].len, o = off < ini ? ini : off > fin ? fin : off;
    *x = m->lx[k] + (o > ini ? L->ancho(L->u, m->t + ini, o - ini, m->px, m->fl) : 0);
    *y = m->ly[k] + (m->lh - m->px * 12 / 10) / 2; *h = m->px * 12 / 10;
}
uint32_t pr_cursor_en(const struct pr_maq *m, const struct pr_lienzo *L, int x, int y)
{
    int k = 0;
    for (int i = 0; i < m->nl; i++) if (y >= m->ly[i] - m->gap / 2) k = i;
    uint32_t ini = m->L[k].ini, fin = ini + m->L[k].len, mejor = ini; int dmin = x - m->lx[k]; if (dmin < 0) dmin = -dmin;
    for (uint32_t o = ini; o < fin; ) {
        o = u8_sig(m->t, o, fin);
        int cx = m->lx[k] + L->ancho(L->u, m->t + ini, o - ini, m->px, m->fl), d = cx - x; if (d < 0) d = -d;
        if (d < dmin) { dmin = d; mejor = o; }
    }
    return mejor;
}
static void texto(const struct pr_pres *p, const struct pr_elem *e, uint32_t *buf, int W, int H, const struct pr_lienzo *L, int64_t s16, int32_t ox, int32_t oy, int32_t ow, int32_t oh, int alfa, int px_esc, uint32_t modo)
{
    const char *t = e->texto; uint32_t col = pr_color(p, e->color);
    if (!t[0]) { if (!(modo & PR_MODO_EDITAR) || e->papel == PR_P_LIBRE) return; t = pista(e); col = pr_color(p, PR_C(PR_CT_SUAVE)); alfa = alfa * 7 / 10; }
    struct pr_maq m; maq(p, e, L, s16, ox, oy, ow, oh, px_esc, t, &m);
    int px = m.px, asc = L->asc ? L->asc(L->u, px) : px * 8 / 10;
    uint32_t acento = pr_color(p, PR_C(PR_CT_ACENTO));
    if (e->tipo == PR_E_FORMA) acento = col;
    for (int k = 0; k < m.nl; k++) {
        const struct pr_linea *ln = &m.L[k];
        int base = m.ly[k] + (m.lh - px) / 2 + asc;
        if (m.vin && ln->primera && ln->len) {
            char v[12]; uint32_t vn = 0;
            if (e->flags & PR_NUMERADA) { uint32_t q = ln->num, d = 1; while (d * 10 <= q) d *= 10; while (d) { v[vn++] = (char)('0' + q / d % 10); d /= 10; } v[vn++] = '.'; }
            else if (ln->nivel) { v[0] = (char)0xE2; v[1] = (char)0x80; v[2] = (char)0x93; vn = 3; }           /* raya */
            else { v[0] = (char)0xE2; v[1] = (char)0x80; v[2] = (char)0xA2; vn = 3; }                              /* punto */
            int vw = L->ancho(L->u, v, vn, px, m.fl);
            L->texto(L->u, buf, W, H, m.lx[k] - vw - px * 4 / 10, base, v, vn, px, acento, m.fl & ~PR_CURSIVA, alfa);
        }
        if (ln->len) L->texto(L->u, buf, W, H, m.lx[k], base, t + ln->ini, ln->len, px, col, m.fl, alfa);
    }
}
int pr_pasos(const struct pr_diapo *dp) { int m = 0; for (int k = 0; k < dp->nelem; k++) if (dp->e[k].anim && dp->e[k].anim_orden > m) m = dp->e[k].anim_orden; return m; }
void pr_pinta(const struct pr_pres *p, int d, uint32_t *buf, int W, int H, const struct pr_lienzo *L, uint32_t modo, const struct pr_anim *an)
{
    if (d < 0 || d >= (int)p->n || W < 8 || H < 8) return;
    const struct pr_diapo *dp = &p->d[d];
    fondo(p, dp, buf, W, H);
    adorno(p, dp, buf, W, H);
    int CW = pr_ancho(p); int64_t s16 = (int64_t)W * 16 / CW;
    const struct pr_tema *tm = pr_tema(p->tema);
    for (int k = 0; k < dp->nelem; k++) {
        const struct pr_elem *e = &dp->e[k];
        int alfa = e->opacidad * 255 / 100, esc = 1000; int32_t desp = 0;
        if (an && e->anim != PR_AN_NADA && e->anim_orden) {                 /* animacion de entrada */
            if (e->anim_orden > an->paso) continue;
            if (e->anim_orden == an->paso) {
                int f = an->fase < 0 ? 0 : an->fase > 1000 ? 1000 : an->fase;
                int suave = (int)(1000 - (int64_t)(1000 - f) * (1000 - f) / 1000);        /* sale deprisa y frena */
                if (e->anim == PR_AN_APARECE) { if (!f) continue; }
                else if (e->anim == PR_AN_FUNDIDO) alfa = alfa * suave / 1000;
                else if (e->anim == PR_AN_SUBE) { alfa = alfa * suave / 1000; desp = (int32_t)((1000 - suave) * 80 / 1000); }
                else if (e->anim == PR_AN_ZOOM) { alfa = alfa * suave / 1000; esc = 700 + 300 * suave / 1000; }
            }
        }
        int32_t ex = (int32_t)(e->x * s16), ey = (int32_t)((e->y + desp) * s16), ew = (int32_t)(e->w * s16), eh = (int32_t)(e->h * s16);
        if (esc != 1000) { int32_t nw = (int32_t)((int64_t)ew * esc / 1000), nh = (int32_t)((int64_t)eh * esc / 1000); ex += (ew - nw) / 2; ey += (eh - nh) / 2; ew = nw; eh = nh; }
        uint32_t rell = pr_color(p, e->relleno), bord = pr_color(p, e->borde);
        int32_t g = (int32_t)(e->grosor * s16); if (g < 16) g = 16;
        if (e->tipo == PR_E_TABLA) { tabla(p, e, buf, W, H, L, s16, ex, ey, ew, eh, alfa); continue; }       /* SOMA_639_PRES_PRO */
        if (e->tipo == PR_E_GRAFICO) { grafico(p, dp, e, buf, W, H, L, s16, ex, ey, ew, eh, alfa); continue; }
        int forma = e->tipo == PR_E_FORMA ? e->forma : PR_F_RECT;
        if ((e->flags & PR_SOMBRA) && (rell != PR_NADA || e->tipo == PR_E_IMAGEN) && forma != PR_F_LINEA) {
            for (int s = 3; s >= 1; s--) { int32_t o = (int32_t)(s * 5 * s16); pr_rellena_forma(buf, W, H, forma == PR_F_RECT && e->tipo == PR_E_IMAGEN ? PR_F_RECT : forma, ex + o / 2, ey + o, ew, eh, argb_de(0, alfa * 22 / 255)); }
        }
        if (e->tipo == PR_E_FORMA && forma == PR_F_LINEA) {
            pr_raya(buf, W, H, ex, ey, ex + ew, ey + eh, g, argb_de(bord != PR_NADA ? bord : rell != PR_NADA ? rell : tm->c[PR_CT_ACENTO], alfa));
            continue;
        }
        if (bord != PR_NADA && (e->tipo != PR_E_IMAGEN)) {                  /* borde: la figura un poco mayor por debajo del relleno */
            pr_rellena_forma(buf, W, H, forma, ex - g / 2, ey - g / 2, ew + g, eh + g, argb_de(bord, alfa));
            if (rell == PR_NADA) {                                            /* sin relleno: el hueco del borde se rellena con el fondo */
                const struct pr_diapo *dd = dp; uint32_t fc = dd->fondo != PR_NADA ? pr_color(p, dd->fondo) : tm->c[PR_CT_FONDO];
                pr_rellena_forma(buf, W, H, forma, ex + g / 2, ey + g / 2, ew - g, eh - g, argb_de(fc, alfa));
            }
        }
        if (rell != PR_NADA) pr_rellena_forma(buf, W, H, forma, ex, ey, ew, eh, argb_de(rell, alfa));
        if (e->tipo == PR_E_IMAGEN) {
            uint32_t iw = 0, ih = 0; const uint32_t *px = e->ruta[0] && L->imagen ? L->imagen(L->u, e->ruta, &iw, &ih) : 0;
            if (px) imagen(buf, W, H, ex / 16, ey / 16, ew / 16, eh / 16, px, iw, ih, e->recorte, alfa);
            else if (modo & PR_MODO_EDITAR) {                                  /* hueco de imagen: un marco suave */
                pr_rellena_forma(buf, W, H, PR_F_REDONDO, ex, ey, ew, eh, argb_de(tm->c[PR_CT_SUAVE], 40));
                struct pr_elem t = *e; t.texto[0] = 0; t.valin = PR_V_MEDIO; t.alin = PR_A_CENTRO; t.tam = 32;
                texto(p, &t, buf, W, H, L, s16, ex, ey, ew, eh, alfa, 1000, modo);
            }
            if (bord != PR_NADA) { pr_raya(buf, W, H, ex, ey, ex + ew, ey, g, argb_de(bord, alfa)); pr_raya(buf, W, H, ex, ey + eh, ex + ew, ey + eh, g, argb_de(bord, alfa));
                                   pr_raya(buf, W, H, ex, ey, ex, ey + eh, g, argb_de(bord, alfa)); pr_raya(buf, W, H, ex + ew, ey, ex + ew, ey + eh, g, argb_de(bord, alfa)); }
            continue;
        }
        if (dp->diseno == PR_D_CITA && e->papel == PR_P_CUERPO && e->texto[0]) {      /* las comillas grandes de la cita */
            int qpx = (int)((int64_t)e->tam * 3 * s16 / 16); static const char Q[] = "\xe2\x80\x9c";
            L->texto(L->u, buf, W, H, ex / 16 - qpx / 3, ey / 16 + qpx * 7 / 10, Q, 3, qpx, tm->c[PR_CT_ACENTO], PR_FAM_SERIF << 8, alfa * 200 / 255);
        }
        texto(p, e, buf, W, H, L, s16, ex, ey, ew, eh, alfa, esc, modo);
        if (e->papel == PR_P_TITULO && tm->deco == 4 && e->texto[0] && dp->diseno != PR_D_PORTADA && dp->diseno != PR_D_SECCION)   /* SOMA: raya de acento bajo el titulo */
            pr_rellena_forma(buf, W, H, PR_F_REDONDO, ex, ey + eh - (int32_t)(6 * s16), (int32_t)(120 * s16), (int32_t)(8 * s16), argb_de(tm->c[PR_CT_ACENTO], alfa));
    }
    patron(p, d, buf, W, H, L, s16);                                     /* SOMA_639_PRES_PRO: logo, pie y numero */
}
