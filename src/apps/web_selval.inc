/* SOMA_1124: un selector que el navegador no entiende estropea la regla entera, con los demas de su lista: ".foto, _:-ms-lang(x) .foto { height: 350px }" es para
 * Internet Explorer y aqui no vale (mapa.gob.es salia con las fotos cortadas). Los nombres son los que acepta Chrome. Se incluye en web_css.c */
static const char SV_CL[] = "active active-view-transition any-link autofill buffering checked current default defined disabled empty enabled first-child first-line first-letter first-of-type focus focus-visible focus-within fullscreen future host hover in-range indeterminate interest-source interest-target invalid last-child last-of-type link modal muted only-child only-of-type open optional out-of-range past paused picture-in-picture placeholder-shown playing popover-open read-only read-write required root scope seeking stalled target target-current target-before target-after user-invalid user-valid valid visited volume-locked xr-overlay before after window-inactive horizontal vertical decrement increment start end double-button single-button no-button corner-present -webkit-any-link -webkit-autofill -webkit-drag -webkit-full-page-media -webkit-full-screen -webkit-full-screen-ancestor";
static const char SV_CLF[] = "is where not has -webkit-any nth-child nth-last-child nth-of-type nth-last-of-type lang dir host host-context state active-view-transition-type";
static const char SV_EL[] = "first-line first-letter target-text before after selection placeholder marker backdrop cue file-selector-button grammar-error spelling-error details-content scroll-marker scroll-marker-group picker-icon checkmark column search-text view-transition interest-button";
static const char SV_ELF[] = "slotted part highlight picker cue view-transition-group view-transition-image-pair view-transition-old view-transition-new scroll-button";
static int sv_lista(const char *p, const char *e, int prof);
static int sv_nth(const char *p, const char *e, int de)
{
    while (p < e && wu_isspace(*p)) p++;
    while (e > p && wu_isspace(e[-1])) e--;
    for (const char *q = p; de && q + 4 <= e; q++) if (wu_isspace(q[0]) && wu_strnieq(q + 1, "of", 2) && wu_isspace(q[3])) { e = q; break; }
    if (p == e) return 0;
    if (k_en("odd even", p, (uint32_t)(e - p)) >= 0) return 1;
    if (!wu_isdigit(e[-1]) && e[-1] != 'n' && e[-1] != 'N') return 0;                 /* SOMA_1324: 2n+ */
    int n = 0, dig = 0; for (; p < e; p++) { char c = *p; if (c == 'n' || c == 'N') { if (n++) return 0; } else if (wu_isdigit(c)) dig = 1; else if (c != '+' && c != '-' && !wu_isspace(c)) return 0; }
    return n || dig;
}
/* SOMA_1324: pasa una letra o un escape entero (\\31 y el espacio que lo cierra) */
static const char *sv_pasa(const char *p, const char *e)
{
    if (*p != '\\') return p + 1;
    int n = 0; for (p++; p < e && n < 6 && (wu_isdigit(*p) || (wu_lower(*p) >= 'a' && wu_lower(*p) <= 'f')); n++) p++;
    if (!n) return p + 1;
    return p < e && wu_isspace(*p) ? p + 1 : p;
}
/* SOMA_1324: el principio de un nombre sin comillas: ni una cifra ni un guion con una cifra detras */
static int sv_nom(const char *p, const char *e)
{
    if (p >= e) return 0;
    if (*p == '-') return p + 1 < e && (p[1] == '-' || p[1] == '\\' || (is_ident_ch(p[1]) && !wu_isdigit(p[1])));
    return is_ident_ch(*p) && !wu_isdigit(*p);
}
/* lo de entre corchetes: nombre, y si acaso operador, valor (entre comillas o un nombre) y la letra i o s */
static int sv_atr(const char *p, const char *e)
{
#define BL while (p < e && wu_isspace(*p)) p++
    BL; if (p + 1 < e && *p == '*' && p[1] == '|') p += 2; else if (p < e && *p == '|') p++;
    if (!sv_nom(p, e)) return 0;
    while (p < e && is_ident_ch(*p)) p = sv_pasa(p, e);
    if (p + 1 < e && *p == '|' && p[1] != '=') { p++; if (!sv_nom(p, e)) return 0; while (p < e && is_ident_ch(*p)) p = sv_pasa(p, e); }
    BL; if (p >= e) return 1;
    if (*p != '=') { if (*p != '~' && *p != '|' && *p != '^' && *p != '$' && *p != '*') return 0; p++; if (p >= e || *p != '=') return 0; }
    p++; BL; if (p >= e) return 0;
    if (*p == '"' || *p == '\'') { const char k = *p++; while (p < e && *p != k) p = sv_pasa(p, e); p++; }
    else { if (!sv_nom(p, e)) return 0; while (p < e && is_ident_ch(*p)) p = sv_pasa(p, e); }
    BL; if (p >= e) return 1;
    if (wu_lower(*p) != 'i' && wu_lower(*p) != 's') return 0;
    p++; BL; return p >= e;
#undef BL
}
/* 1 = vale. Lo que aqui no se conoce pero no lleva dos puntos se da por bueno: solo importa lo que un navegador rechaza seguro */
static int sv_uno(const char *p, const char *e, int prof)
{
    int algo = 0, comb = 0, elem = 0; if (prof > 8) return 1;
    while (p < e && wu_isspace(*p)) p++;
    while (e > p && wu_isspace(e[-1]) && !(e - p > 1 && e[-2] == '\\')) e--;
    if (prof && p < e && (*p == '>' || *p == '+' || *p == '~')) p++;         /* :has(> a) y lo de dentro de otra regla */
    while (p < e) {
        char c = *p;
        if (c == '\\') { p = sv_pasa(p, e); algo = 1; comb = 0; continue; }
        if (wu_isspace(c)) { p++; elem = 0; continue; }
        if (c == '>' || c == '+' || c == '~') { if (!algo || comb) return 0; comb = 1; elem = 0; p++; continue; }
        if (c == '[') { const char *q = p + 1; char k = 0; while (q < e && (k || *q != ']')) { if (*q == '\\') q++; else if (k) { if (*q == k) k = 0; } else if (*q == '"' || *q == '\'') k = *q; q++; } if (!sv_atr(p + 1, q > e ? e : q)) return 0; p = q >= e ? e : q + 1; algo = 1; comb = 0; continue; }
        if (c == ':') {
            int dos = p + 1 < e && p[1] == ':'; const char *a = p + 1 + dos, *b = a; while (b < e && is_ident_ch(*b)) b++;
            uint32_t n = (uint32_t)(b - a); if (!n) return 0;
            const char *x = 0, *y = 0; if (b < e && *b == '(') { int d = 0; char k = 0; x = b + 1; for (y = b; y < e; y++) { if (*y == '\\') { y++; continue; } if (k) { if (*y == k) k = 0; continue; } if (*y == '"' || *y == '\'') k = *y; else if (*y == '(') d++; else if (*y == ')' && !--d) break; } if (y >= e) return 0; b = y + 1; }
            if (dos) { if (!wu_strnieq(a, "-webkit-", 8) && !wu_strnieq(a, "-soma-", 6) && k_en(x ? SV_ELF : SV_EL, a, n) < 0) return 0; if (elem && !wu_strnieq(a, "-webkit-", 8) && k_en("marker before after", a, n) < 0) return 0; elem = 2 + (k_en("slotted part -webkit", a, n) >= 0 || wu_strnieq(a, "-webkit-", 8)); }
            else {
                if (k_en(x ? SV_CLF : SV_CL, a, n) < 0) return 0;
                if (elem == 2 && k_en("hover focus active", a, n) >= 0) return 0;
                if (x && (k_en("not has -webkit-any", a, n) >= 0) && !sv_lista(x, y, prof + 1)) return 0;
                if (x && n > 4 && wu_strnieq(a, "nth-", 4) && !sv_nth(x, y, a[n - 1] == 'd')) return 0;
                if (x && k_en("lang dir", a, n) >= 0) { while (x < y && wu_isspace(*x)) x++; if (x == y) return 0; }
            }
            p = b; algo = 1; comb = 0; continue;
        }
        if (c == '.' || c == '#') { p++; if (!sv_nom(p, e)) return 0; algo = 1; comb = 0; while (p < e && (is_ident_ch(*p) || *p == '\\')) p = sv_pasa(p, e); continue; }
        if (wu_isdigit(c) && (comb || !algo || wu_isspace(p[-1]))) { const char *q = p; while (q < e && *q != '%') q++; if (q == e) return 0; }      /* SOMA_1324 */
        if (is_ident_ch(c) || c == '*' || c == '&' || c == '|' || c == '%') { p++; algo = 1; comb = 0; continue; }
        return 0;
    }
    return algo && !comb;
}
static int sv_lista(const char *p, const char *e, int prof)
{
    for (;;) {
        const char *q = p; int d = 0; char k = 0;
        for (; q < e; q++) { if (*q == '\\') { q++; continue; } if (k) { if (*q == k) k = 0; continue; } if (*q == '"' || *q == '\'') k = *q; else if (*q == '(' || *q == '[') d++; else if (*q == ')' || *q == ']') d--; else if (*q == ',' && !d) break; }
        if (!sv_uno(p, q > e ? e : q, prof)) return 0;
        if (q >= e) return 1;
        p = q + 1;
    }
}
