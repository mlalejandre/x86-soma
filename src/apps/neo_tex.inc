/* SOMA_1415_NEOGEO_PARTIDA: los textos en varios idiomas, las escenas, los creditos y lo que dice proyecto.txt de la partida (incluido en neo_dat.c) */
#define MAX_TEX 600
#define MAX_CUA 32
struct textos { char cl[MAX_TEX][40]; uint32_t v[MAX_TEX][MAX_IDI]; uint8_t an[MAX_TEX]; int n, nid, id[MAX_IDI]; struct tx b; };   /* v: donde empieza en b, mas uno; 0, no esta. an: en cuantas letras se parte */
static int tex_busca(const struct textos *T, const char *c) { for (int i = 0; i < T->n; i++) if (dig(T->cl[i], c)) return i; return -1; }
static int tex_nuevo(struct textos *T, const char *c) { int i = tex_busca(T, c); if (i >= 0) return i; if (T->n >= MAX_TEX) return -1; dcp(T->cl[T->n], c, 40); for (int k = 0; k < MAX_IDI; k++) T->v[T->n][k] = 0; T->an[T->n] = 0; return T->n++; }
static void tex_pon(struct textos *T, int i, int k, const char *v) { if (i < 0) return; T->v[i][k] = T->b.n + 1; tx_pon(&T->b, v); tx_c(&T->b, 0); }
static int tex_idi(const struct textos *T, const char *q) { for (int k = 0; k < T->nid; k++) if (dig(IDI[T->id[k]], q)) return k; return -1; }
/* "es: hola": que idioma es, o -1; *v, el texto. Los que el juego no lleva se pasan por alto (-2) */
static int linea_idi(const struct textos *T, const char *s, const char **v) { if (!s[0] || !s[1] || *sal(s + 2) != ':') return -1; char q[3] = { s[0], s[1], 0 }; if (cual(IDI, q) < 0) return -1; *v = sal(sal(s + 2) + 1); int k = tex_idi(T, q); return k < 0 ? -2 : k; }

/* un texto, entre comillas y en renglones de ancho letras como mucho (0: sin partir). | es otro renglon */
static void cadena(struct tx *t, const char *s, int ancho)
{
    uint8_t b[1200]; int n = parte437(s, ancho, b, (int)sizeof b);
    static const char H[] = "0123456789ABCDEF"; tx_c(t, '"'); for (int i = 0; i < n; i++) if (b[i] < 32 || b[i] >= 127 || b[i] == '"' || b[i] == '\\') { tx_pon(t, "\\x"); tx_c(t, H[b[i] >> 4]); tx_c(t, H[b[i] & 15]); } else tx_c(t, (char)b[i]); tx_c(t, '"');
}
static void idiomas(struct dat *d, struct textos *T, const uint8_t *pt, uint32_t pn)
{
    char v[96], q[32]; T->nid = 0; if (texto_valor(pt, pn, "idiomas", v, sizeof v)) { const char *p = v; while (pal(&p, q, sizeof q)) { int k = cual(IDI, q), ya = 0; if (k < 0) { opciones(d, "idiomas: no conozco ", q, IDI); continue; } for (int i = 0; i < T->nid; i++) ya |= T->id[i] == k; if (!ya) T->id[T->nid++] = k; } }
    if (!T->nid) T->id[T->nid++] = 0;
    for (int i = 0; i < N_DEF; i++) { int j = tex_nuevo(T, TEX_DEF[i][0]); for (int k = 0; k < T->nid; k++) tex_pon(T, j, k, TEX_DEF[i][1 + T->id[k]]); }
}
static const char *renglon_de(const char *l, char *b, uint32_t cap) { uint32_t k = 0; while (*l && *l != '\n') { if (*l != '\r' && k + 1 < cap) b[k++] = *l; l++; } b[k] = 0; return *l ? l + 1 : l; }
static char *opcional(struct dat *d, const char *r) { uint8_t *b = 0; int n = d->es->lee(d->es->ctx, r, &b); d->lin = 0; d->arch = r; if (n < 0) return 0; char *t = (char *)deco_alloc((uint32_t)n + 1); if (t) { dmov(t, b, (uint32_t)n); t[n] = 0; } else d->memoria = 1; deco_free(b); return t; }
static void lee_textos(struct dat *d, struct textos *T)                   /* textos.txt: una clave y, debajo, una linea por idioma */
{
    char *t = opcional(d, "textos.txt"), b[1000]; int i = -1; if (!t) return;
    for (const char *l = t; *l; ) {
        l = renglon_de(l, b, sizeof b); d->lin++; const char *s = sal(b), *v; if (!*s || *s == '#') continue;
        int k = linea_idi(T, s, &v); if (k == -2) continue;
        if (k >= 0) { if (i < 0) mal(d, "antes va la clave del texto, en su l\303\255nea", 0, 0); else tex_pon(T, i, k, v); continue; }
        int bien = letra(s[0]), n = 0; for (const char *z = s; *z && *z != ' '; z++, n++) if (!letra(*z) && !cifra(*z)) bien = 0;
        if (!bien || n > 31 || *sal(s + n)) { mal(d, "una clave son letras sin tilde, cifras y _; y un texto empieza por el idioma y dos puntos (es: Hola): ", s, 0); i = -1; continue; }
        i = tex_nuevo(T, s); if (i < 0) { mal(d, "demasiados textos: caben 600", 0, 0); break; }
    }
    deco_free(t);
}
struct cuadros { char r[MAX_CUA][96]; int n; };
static int cuadro_de(struct dat *d, struct cuadros *C, const char *r) { for (int i = 0; i < C->n; i++) if (dig(C->r[i], r)) return i; if (C->n >= MAX_CUA) { mal(d, "demasiadas im\303\241genes distintas en las escenas: caben 32", 0, 0); return 255; } dcp(C->r[C->n], r, 96); return C->n++; }
static void hace_cuadros(struct dat *d, struct cuadros *C)
{
    struct tx *o = &d->t, def; dzero(&def, sizeof def);
    for (int i = 0; i < C->n; i++) {
        uint32_t w, h, *px; struct ndat_casillas f; char a[32] = "salida/datos/e_", n[4] = { (char)('0' + i / 10), (char)('0' + i % 10), 0, 0 }; d->lin = 0; d->arch = C->r[i]; px = imagen(d, C->r[i], &w, &h); if (!px) continue;
        int e = w < 320 || h < 224 ? -99 : ndat_casillas(px, w, h, 1, &f); deco_free(px); if (e) { if (e == DECO_E_MEMORIA) d->memoria = 1; else mal(d, e == -99 ? "una imagen de escena mide por lo menos 320x224 puntos" : "tiene demasiadas casillas distintas (caben 4095)", 0, 0); continue; }
        if (f.reducidos) { struct tx *q = &d->r->inf; tx_pon(q, "  - "); tx_pon(q, C->r[i]); tx_pon(q, ": se han juntado colores parecidos en "); tx_num(q, f.reducidos); tx_pon(q, " casillas (caben 15 por casilla y 16 paletas).\n"); d->r->avisos++; }
        if (!guarda(d, a, n, f.tejas, f.n * 128)) {
            tx_pon(o, "_ec_"); tx_pon(o, n); tx_pon(o, " = imagen(\"salida/datos/e_"); tx_pon(o, n); tx_pon(o, ".bin\")\n_em_"); tx_pon(o, n); tx_pon(o, ": const u16[] = "); lista_w(o, f.mapa, f.w * f.h); tx_pon(o, "\n_ep_"); tx_pon(o, n); tx_pon(o, ": const u16[] = "); lista_w(o, f.pal[0], (uint32_t)f.npal * 16); tx_c(o, '\n');
            tx_pon(&def, "    Cuadro(mapa=_em_"); tx_pon(&def, n); tx_pon(&def, ", ancho="); tx_num(&def, f.w); tx_pon(&def, ", alto="); tx_num(&def, f.h); tx_pon(&def, ", casillas=_ec_"); tx_pon(&def, n); tx_pon(&def, ", paletas=_ep_"); tx_pon(&def, n); tx_pon(&def, ", npaletas="); tx_num(&def, f.npal); tx_pon(&def, "),\n");
        }
        ndat_suelta(&f);
    }
    if (!C->n) tx_pon(&def, "    Cuadro(ancho=0),\n");
    tx_pon(o, "CUADROS: const Cuadro[] = [\n"); if (def.d) tx_pon(o, def.d); tx_pon(o, "]\n"); if (def.err) d->memoria = 1; tx_libera(&def);
}
/* escenas/NOMBRE.txt: musica, y paginas con su imagen, quien habla y el texto en cada idioma */
static void escena(struct dat *d, struct textos *T, struct cuadros *C, const char *nom, const char *t, const struct cosa *pe, int npe, const struct cosa *mu, int nmu, struct tx *def)
{
    char b[1000], cl[48], q[40]; int n = 0, tx_ = -1, img = 255, quien = 255, musica = -1; struct tx p; dzero(&p, sizeof p); d->lin = 0;
#define CIERRA() do { if (tx_ >= 0) { T->an[tx_] = (uint8_t)ANCHO_ESCENA(quien != 255); tx_pon(&p, "    ["); tx_num(&p, tx_); tx_c(&p, ','); tx_num(&p, img); tx_c(&p, ','); tx_num(&p, quien); tx_pon(&p, "],\n"); n++; } } while (0)
    for (const char *l = t; *l; ) {
        l = renglon_de(l, b, sizeof b); d->lin++; const char *s = sal(b), *v; if (!*s || *s == '#') continue;
        if (es(s, "musica", &v)) { if (v[0] && !dig(v, "no") && (musica = busca(mu, nmu, v)) < 0) mal(d, "no hay ninguna canci\303\263n que se llame ", v, 0); }
        else if (es(s, "pagina", &v)) {
            CIERRA(); quien = 255; if (n >= 60) { mal(d, "demasiadas p\303\241ginas: caben 60 por escena", 0, 0); tx_ = -1; break; }
            if (!v[0] || dig(v, "igual")) img = n ? 254 : 255; else if (dig(v, "no")) img = 255; else img = cuadro_de(d, C, v);
            dcp(cl, "E_", sizeof cl); dcp(cl + 2, nom, sizeof cl - 2); uint32_t k = dl(cl); cl[k++] = '_'; cl[k++] = (char)('0' + n / 10); cl[k++] = (char)('0' + n % 10); cl[k] = 0; tx_ = tex_nuevo(T, cl); if (tx_ < 0) { mal(d, "demasiados textos: caben 600", 0, 0); break; }
        } else if (tx_ < 0) mal(d, "primero va una l\303\255nea con pagina: y la imagen (o no)", 0, 0);
        else if (es(s, "habla", &v)) { pal(&v, q, sizeof q); quien = busca(pe, npe, q); if (quien < 0) { mal(d, "no hay ning\303\272n personaje que se llame ", q, 0); quien = 255; } }
        else { int k = linea_idi(T, s, &v); if (k >= 0) tex_pon(T, tx_, k, v); else if (k == -1) mal(d, "no entiendo esta l\303\255nea: ", s, 0); }
    }
    CIERRA();
#undef CIERRA
    if (!n) mal(d, "la escena no tiene ninguna p\303\241gina", 0, 0);
    struct tx *o = &d->t; tx_pon(o, "_eg_"); tx_pon(o, nom); tx_pon(o, ": const Pagina[] = [\n"); if (p.d) tx_pon(o, p.d); tx_pon(o, "]\n"); if (p.err) d->memoria = 1;
    tx_libera(&p); tx_pon(def, "    Escena(paginas=_eg_"); tx_pon(def, nom); tx_pon(def, ", n="); tx_num(def, n); tx_pon(def, ", musica="); if (musica >= 0) { tx_pon(def, "M_"); nombre_c(mu[musica].n, def); } else tx_c(def, '0'); tx_pon(def, "),\n");
}
static void hace_textos(struct dat *d, struct textos *T)
{
    struct tx *o = &d->t; tx_pon(o, "enum:\n"); for (int i = 0; i < T->n; i++) { tx_pon(o, "    TX_"); nombre_c(T->cl[i], o); tx_c(o, '\n'); }
    tx_pon(o, "const TX_CUANTOS = "); tx_num(o, T->n); tx_pon(o, "\nconst IDIOMAS = "); tx_num(o, T->nid); tx_pon(o, "\nIDIOMA_DE: const ptr[u8][] = ["); for (int k = 0; k < T->nid; k++) { if (k) tx_c(o, ','); cadena(o, IDI_N[T->id[k]], 0); }
    tx_pon(o, "]\nTEXTOS: const ptr[u8][] = [\n"); int faltan = 0; const char *cu = 0;
    for (int k = 0; k < T->nid; k++) for (int i = 0; i < T->n; i++) { uint32_t v = T->v[i][k]; if (!v) { for (int j = 0; j < T->nid && !v; j++) v = T->v[i][j]; if (v) { faltan++; cu = T->cl[i]; } } tx_pon(o, "    "); cadena(o, v ? T->b.d + v - 1 : "", T->an[i]); tx_pon(o, ",\n"); }
    tx_pon(o, "]\n"); if (faltan) { struct tx *q = &d->r->inf; tx_pon(q, "  - Faltan "); tx_num(q, faltan); tx_pon(q, " textos en alg\303\272n idioma (por ejemplo, "); tx_pon(q, cu); tx_pon(q, "). Salen en el primero que lo tenga.\n"); d->r->avisos++; }
}
static void creditos(struct dat *d)
{
    char *t = opcional(d, "creditos.txt"), b[200]; struct tx *o = &d->t; tx_pon(o, "CREDITOS: const ptr[u8][] = ["); int n = 0;
    if (t) for (const char *l = t; *l; ) { l = renglon_de(l, b, sizeof b); const char *s = sal(b); if (*s == '#') continue; if (!*s && (!n || !*sal(l))) continue; if (n) tx_c(o, ','); cadena(o, s, 0); if (++n >= 400) break; }
    if (t) deco_free(t);
    if (!n) tx_pon(o, "\"\"");
    tx_pon(o, "]\n");
}
static void num_de(struct dat *d, const uint8_t *pt, uint32_t pn, const char *cl, const char *con, int def, int min, int max)   /* un numero de proyecto.txt, a una constante */
{
    char v[96]; int n = def; d->arch = "proyecto.txt"; d->lin = 0; if (texto_valor(pt, pn, cl, v, sizeof v)) { const char *z = v; if (*z == 's' && min == 0 && max == 1) n = 1; else if (*z == 'n') n = 0; else if (!num(&z, &n) || n < min || n > max) { struct tx q; dzero(&q, sizeof q); tx_pon(&q, ": va de "); tx_num(&q, min); tx_pon(&q, " a "); tx_num(&q, max); mal(d, cl, q.d ? q.d : "", 0); tx_libera(&q); n = def; } }
    tx_pon(&d->t, "const "); tx_pon(&d->t, con); tx_pon(&d->t, " = "); tx_num(&d->t, n); tx_c(&d->t, '\n');
}
static void una_de(struct dat *d, const uint8_t *pt, uint32_t pn, const char *cl, const char *con, const char *pre, const struct cosa *c, int n, const char *no)   /* un nombre de una lista */
{
    char v[96]; struct tx *t = &d->t; d->arch = "proyecto.txt"; d->lin = 0; tx_pon(t, "const "); tx_pon(t, con); tx_pon(t, " = ");
    if (texto_valor(pt, pn, cl, v, sizeof v) && v[0] && !dig(v, "no")) { if (busca(c, n, v) < 0) { mal(d, cl, ": no encuentro ", v); tx_pon(t, no); } else { tx_pon(t, pre); nombre_c(v, t); } } else tx_pon(t, no);
    tx_c(t, '\n');
}
