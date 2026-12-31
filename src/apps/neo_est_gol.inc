/* SOMA_1437_NEOGEO_GOLPES: los golpes de un luchador (incluido en neo_est.c). En su ficha, uno por linea: "movimiento NOMBRE: boton=A dibujos=8*4,9*4 dano=6 ...".
 * El elegido es la animacion 8 de su struct persj: se ve, se le cambian los dibujos y se le mueven las cajas como a cualquier otra (neo_est_ani.inc) */
#define GOL_MAX 16
#define GOL_PASOS 24
static struct { char n[24], v[420]; } g_go[GOL_MAX];
/* el valor de un campo ("dano") en lo que va detras de los dos puntos. 0: no esta */
static int gol_val(const char *v, const char *k, char *o, uint32_t cap)
{
    uint32_t L = sl(k); if (cap) o[0] = 0;
    for (const char *p = salta(v); *p && *p != '\n' && *p != '\r'; p = salta(p)) { if (empieza(p, k) && p[L] == '=') { p += L + 1; uint32_t i = 0; while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r' && i + 1 < cap) o[i++] = *p++; o[i] = 0; return 1; } while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r') p++; }
    return 0;
}
/* ese campo, con otro valor (o sin el, con 0) */
static void gol_con(const char *v, const char *k, const char *nuevo, char *o, uint32_t cap)
{
    uint32_t L = sl(k), n = 0; int ya = 0; o[0] = 0;
    for (const char *p = salta(v); *p; p = salta(p)) {
        const char *e = p; while (*e && *e != ' ' && *e != '\t') e++; int es = empieza(p, k) && p[L] == '=';
        if (es && (!nuevo || !nuevo[0] || ya)) { p = e; continue; }
        if (n && n + 1 < cap) o[n++] = ' ';
        if (es) { ya = 1; o[n] = 0; cat(o, k, cap); cat(o, "=", cap); for (const char *z = nuevo; *z; z++) if (*z != ' ' && *z != '\t') { char c[2] = { *z, 0 }; cat(o, c, cap); } n = sl(o); } else while (p < e && n + 1 < cap) o[n++] = *p++;
        o[n] = 0; p = e;
    }
    if (!ya && nuevo && nuevo[0]) { if (n) cat(o, " ", cap); cat(o, k, cap); cat(o, "=", cap); for (const char *z = nuevo; *z; z++) if (*z != ' ' && *z != '\t') { char c[2] = { *z, 0 }; cat(o, c, cap); } }
}
/* "@NOMBRE.campo": como si cada campo de un golpe fuera una clave de su ficha. Lo usan dt() y dt_pon(), y con eso, todos los campos y las barras del inspector */
static int gol_clave(const char *c, char *linea, uint32_t cap, const char **campo) { if (c[0] != '@') return 0; const char *p = c + 1; while (*p && *p != '.') p++; if (!*p) return 0; *campo = p + 1; cpy(linea, "movimiento ", cap); uint32_t n = sl(linea); for (const char *z = c + 1; z < p && n + 1 < cap; z++) linea[n++] = *z; linea[n] = 0; return 1; }
static int gol_dt(const char *t, const char *clave, char *o, uint32_t cap) { char l[48]; const char *k, *v; if (cap) o[0] = 0; return gol_clave(clave, l, sizeof l, &k) && t && dt_linea(t, l, sl(l), &v) ? gol_val(v, k, o, cap) : 0; }
static void gol_pon(const char *ruta, const char *clave, const char *valor)
{
    char l[48], v[420], n[480]; const char *k; if (!gol_clave(clave, l, sizeof l, &k) || !dt(ruta, l, v, sizeof v)) return;
    gol_con(v, k, valor, n, sizeof n); if (sl(n) >= sizeof v) { avisa_("Ese golpe ya no admite m\303\241s cosas en su l\303\255nea.", "", 1); return; } dt_pon(ruta, l, n);
}
static const char *gk(const char *campo) { static char t[40]; t[0] = 0; if (g_gsel < 0 || g_gsel >= g_ngo) return "@."; cat(t, "@", sizeof t); cat(t, g_go[g_gsel].n, sizeof t); cat(t, ".", sizeof t); cat(t, campo, sizeof t); return t; }
/* la lista de sus golpes; y el elegido, en la animacion 8 */
static void gol_lee(struct persj *p, const char *t)
{
    static char de[32]; if (g_sel.tipo != N_PERS || !igual(g_pj_n, g_sel.n)) return;                /* los de otro, al pintar la lista, no */
    if (!igual(de, g_pj_n)) { cpy(de, g_pj_n, sizeof de); g_gsel = 0; }
    g_ngo = 0;
    for (const char *l = t; *l; ) { const char *s = salta(l); if (empieza(s, "movimiento ") && g_ngo < GOL_MAX) { s = salta(s + 11); uint32_t k = 0; char *n = g_go[g_ngo].n; while (*s && *s != ':' && *s != ' ' && *s != '\n' && k < 23) n[k++] = *s++; n[k] = 0; s = salta(s); if (k && *s == ':') { s = salta(s + 1); char *v = g_go[g_ngo].v; k = 0; while (*s && *s != '\n' && *s != '\r' && k + 1 < sizeof g_go[0].v) v[k++] = *s++; v[k] = 0; g_ngo++; } } while (*l && *l != '\n') l++; if (*l) l++; }
    if (g_gsel >= g_ngo) g_gsel = g_ngo - 1;
    if (g_gsel < 0) g_gsel = 0;
    p->np[8] = 0; p->una[8] = 1; if (!g_ngo) return;
    char d[260]; if (!gol_val(g_go[g_gsel].v, "dibujos", d, sizeof d)) return;
    const char *q = d; int a, u; while (p->np[8] < GOL_PASOS && entero(&q, &a)) { u = 6; if (*q == '*') { q++; if (!entero(&q, &u)) u = 6; } p->p[8][p->np[8]].d = (uint8_t)a; p->p[8][p->np[8]++].t = (uint8_t)(u < 1 ? 1 : u > 255 ? 255 : u); if (*q == ',') q++; }
}
static void gol_escribe(const char *ruta, const struct persj *p) { char v[260]; v[0] = 0; for (int i = 0; i < p->np[8]; i++) { if (i) cat(v, ",", sizeof v); num(v, sizeof v, p->p[8][i].d); cat(v, "*", sizeof v); num(v, sizeof v, p->p[8][i].t); } dt_pon(ruta, gk("dibujos"), v); }
static int gol_num(const char *campo, int def) { char t[24]; int v; const char *q = t; if (g_gsel >= g_ngo || !gol_val(g_go[g_gsel].v, campo, t, sizeof t)) return def; if (t[0] == 's') return 1; return entero(&q, &v) ? v : def; }
static int gol_lanza(void) { char q[32]; return g_gsel < g_ngo && gol_val(g_go[g_gsel].v, "lanza", q, sizeof q) && !igual(q, "nada"); }
/* rehace la ficha: el golpe viejo pasa a llamarse nuevo (0: se quita), y se cambia tambien en los "sigue" de los demas; pon: una linea mas, detras de la del que se llama tras */
static void gol_rehace(const char *ruta, const char *viejo, const char *nuevo, const char *pon, const char *tras)
{
    struct fich *f = fi(ruta); if (!f) return;
    uint32_t cap = f->n + 2048; char *o = (char *)kmalloc(cap); if (!o) return;
    uint32_t n = 0; int puesto = 0; o[0] = 0;
    for (const char *l = (const char *)f->d; *l; ) {
        const char *e = l; while (*e && *e != '\n') e++; const char *s = salta(l); char nom[24]; uint32_t k = 0; nom[0] = 0; int mv = empieza(s, "movimiento ");
        if (mv) { s = salta(s + 11); while (*s && *s != ':' && *s != ' ' && s < e && k < 23) nom[k++] = *s++; nom[k] = 0; s = salta(s); if (*s == ':') s = salta(s + 1); }
        if (mv && viejo && !(igual(nom, viejo) && !nuevo)) {
            char v[440], sg[200], q[220]; k = 0; while (s < e && *s != '\r' && k + 1 < sizeof v) v[k++] = *s++; v[k] = 0; q[0] = 0;
            if (gol_val(v, "sigue", sg, sizeof sg)) { for (const char *z = sg; *z; ) { char u[24]; k = 0; while (*z && *z != ',') { if (k < 23) u[k++] = *z; z++; } u[k] = 0; if (*z) z++; const char *w = igual(u, viejo) ? nuevo : u; if (!w) continue; if (q[0]) cat(q, ",", sizeof q); cat(q, w, sizeof q); } char v2[480]; gol_con(v, "sigue", q[0] ? q : 0, v2, sizeof v2); cpy(v, v2, sizeof v); }
            cat(o, "movimiento ", cap); cat(o, igual(nom, viejo) ? nuevo : nom, cap); cat(o, ": ", cap); cat(o, v, cap); cat(o, "\n", cap); n = sl(o);
        } else if (!(mv && viejo && igual(nom, viejo))) { if (n + (uint32_t)(e - l) + 2 < cap) { memcpy(o + n, l, (uint32_t)(e - l)); n += (uint32_t)(e - l); if (*e || pon) o[n++] = '\n'; } o[n] = 0; }
        if (mv && pon && !puesto && tras && igual(nom, tras)) { cat(o, pon, cap); cat(o, "\n", cap); n = sl(o); puesto = 1; }
        l = *e ? e + 1 : e;
    }
    if (pon && !puesto) { cat(o, pon, cap); cat(o, "\n", cap); n = sl(o); }
    texto_pon(ruta, o, n, 0); kfree(o);
}
static int gol_busca(const char *n) { for (int i = 0; i < g_ngo; i++) if (igual(g_go[i].n, n)) return i; return -1; }
/* el nombre, sin nada raro, y que no este ya */
static int gol_limpio(const char *t, char *o) { char q[48]; if (!limpio(t, q, sizeof q)) return 0; q[20] = 0; cpy(o, q, 21); for (int k = 2; gol_busca(o) >= 0 && k < 100; k++) { cpy(o, q, 18); num(o, 24, k); } return o[0] != 0; }
static void gol_nombre(const char *arg, const char *t)                    /* del cuadro de texto: uno nuevo (arg vacio) u otro nombre */
{
    char n[24], r[96]; cpy(r, g_sel.ruta, sizeof r); struct persj *p = pers_lee(g_sel.n); if (!p) return;
    if (arg[0]) { if (igual(arg, t)) return; if (gol_limpio(t, n)) gol_rehace(r, arg, n, 0, 0); return; }
    if (g_ngo >= GOL_MAX) { avisa_("Un luchador lleva 16 golpes como mucho.", "", 1); return; } if (!gol_limpio(t, n)) return;
    char l[200] = "movimiento "; cat(l, n, sizeof l); cat(l, ": boton=A donde=suelo dibujos=", sizeof l); num(l, sizeof l, p->np[0] ? p->p[0][0].d : 0); cat(l, "*6 dano=5 empuja=3 aturde=14", sizeof l);
    char tras[24]; cpy(tras, g_ngo ? g_go[g_ngo - 1].n : "", sizeof tras); int k = g_ngo; gol_rehace(r, 0, 0, l, tras[0] ? tras : 0); g_gsel = k; g_paso = 0; g_apara = 1;
}
/* lo que va detras de cada campo que se elige de una lista: "valor|lo que quiere decir" */
static void gol_pop(int que)
{
    static const char *const BO[] = { "A", "B", "C", "D", "A+B", "C+D", "A+C", "B+D", 0 }, *const DO[] = { "suelo|de pie", "agachado|con abajo", "aire|saltando", 0 }, *const PA[] = { "igual|de pie o agachado", "agachado|solo con abajo y atr\303\241s", "de_pie|solo sin agacharse", "nada|no se puede cubrir", 0 };
    static const char *const AN[] = { "nada|solo el bot\303\263n", "adelante|hacia el otro", "atras|al rev\303\251s", "arriba|", "abajo,adelante|media vuelta", "abajo,atras|media vuelta al rev\303\251s", "adelante,abajo,adelante|en zeta", "atras,adelante|atr\303\241s y adelante", "abajo,arriba|abajo y arriba", "adelante,adelante|dos veces", "abajo,abajo|dos veces", 0 };
    const char *const *L = que == Q_GBOTON ? BO : que == Q_GDONDE ? DO : que == Q_GPARA ? PA : que == Q_GANTES ? AN : 0;
    if (L) { for (int i = 0; L[i]; i++) pop_mas(L[i]); if (g_pop.w < 330 && que != Q_GBOTON) g_pop.w = 330; return; }
    if (que == Q_GLANZA) { pop_mas("nada"); for (int i = 0; i < g_lpe.k; i++) { struct persj *p = pers_lee(g_lpe.n[i]); if (p && p->modo != 23) pop_mas(g_lpe.n[i]); } (void)pers_lee(g_sel.n); return; }
    char sg[200]; (void)dt(g_pop.ruta, g_pop.clave, sg, sizeof sg); pop_mas("nada|se queda en uno");
    for (int i = 0; i < g_ngo; i++) { int si = 0; for (const char *z = sg; *z; ) { uint32_t k = 0; while (z[k] && z[k] != ',') k++; if (k == sl(g_go[i].n) && empieza(z, g_go[i].n)) si = 1; z += k; if (*z) z++; } char t[48]; cpy(t, g_go[i].n, sizeof t); cat(t, si ? "|s\303\255. Pulsa para quitarlo" : "|no", sizeof t); pop_mas(t); }
}
static void gol_elige(int que, const char *t)
{
    if (que != Q_GSIGUE) { dt_pon(g_pop.ruta, g_pop.clave, que != Q_GPARA && igual(t, "nada") ? 0 : t); return; }
    if (igual(t, "nada")) { dt_pon(g_pop.ruta, g_pop.clave, 0); return; }
    char sg[200], q[220]; (void)dt(g_pop.ruta, g_pop.clave, sg, sizeof sg); q[0] = 0; int si = 0; for (const char *z = sg; *z; ) { char u[24]; uint32_t k = 0; while (*z && *z != ',') { if (k < 23) u[k++] = *z; z++; } u[k] = 0; if (*z) z++; if (igual(u, t)) { si = 1; continue; } if (q[0]) cat(q, ",", sizeof q); cat(q, u, sizeof q); }
    if (!si) { if (q[0]) cat(q, ",", sizeof q); cat(q, t, sizeof q); }
    dt_pon(g_pop.ruta, g_pop.clave, q[0] ? q : 0);
}
/* los cuadros: cuando pega, cuanto dura la caja, lo que tarda en recogerse, y quien queda libre antes */
static void gol_cuentas(const struct persj *p, int *sale, int *pega, int *resto, int *lanza)
{
    int t = 0, a = -1, b = 0; *lanza = gol_lanza(); int ps = gol_num("sale", 1);
    for (int i = 0; i < p->np[8]; i++) { int d = p->p[8][i].d; if (*lanza ? i == ps : (p->hcj[d] & 2 && p->cj[d][6])) { if (a < 0) a = t; b = t + p->p[8][i].t; } t += p->p[8][i].t; }
    *sale = a < 0 ? -1 : a + 1; *pega = b - (a < 0 ? 0 : a); *resto = t - b;
}
static int pinta_gol_cab(struct persj *p, int x, int y, int w)            /* los golpes, y lo que se hace con ellos. Devuelve lo alto */
{
    int xx = x, yy = y; g_csolo = 1; g_cver = -1; (void)p;
    for (int i = 0; i < g_ngo; i++) {
        char b[24], a[60]; (void)gol_val(g_go[i].v, "boton", b, sizeof b); int di = gol_val(g_go[i].v, "antes", a, sizeof a) && a[0] && !igual(a, "nada"); for (char *z = b; *z; z++) if (*z >= 'a' && *z <= 'z') *z = (char)(*z - 32);
        int q = tw(g_go[i].n, 13, WF_BOLD), qb = tw(b, 11, WF_BOLD) + 12, an = q + qb + 26 + (di ? 12 : 0), on = g_gsel == i; if (xx + an > x + w) { xx = x; yy += 32; }
        rr(xx, yy, an, 28, 14, on ? K_ACC : bajo(A_GOL, i) ? K_CAJA2 : K_CAJA); tx(xx + 11, yy, 28, g_go[i].n, 13, on ? 0x00141414u : K_TXT, on ? WF_BOLD : 0); int px = xx + 11 + q + 6; if (di) { tx(px, yy, 28, "+", 13, on ? 0x00141414u : K_DIM, 0); px += 12; }
        uint32_t cb = b[0] == 'A' ? 0x00C8323Cu : b[0] == 'B' ? 0x00B98A10u : b[0] == 'C' ? 0x002E8B4Au : 0x002F66C8u; rr(px, yy + 6, qb, 16, 8, cb); txcen(px, yy + 6, qb, 16, b, 11, 0x00FFFFFFu, WF_BOLD); zona(xx, yy, an, 28, A_GOL, i); if (bajo(A_GOL, i) && di) g_ayuda = "El + es que antes del bot\303\263n lleva direcciones"; xx += an + 6;
    }
    if (xx + 40 > x + w) { xx = x; yy += 32; }
    xx += boton(xx, yy, g_ngo ? 28 : 0, 28, I_MAS, g_ngo ? 0 : "A\303\261adir un golpe", 0, A_GOLE, 0, "Otro golpe") + 4;
    int bw = tw("Entrenar", 13, WF_BOLD) + 50, tot = bw + 3 * 32 + 6; if (xx + tot > x + w) { xx = x; yy += 32; }
    if (g_ngo) { xx += boton(xx, yy, 28, 28, I_COPIA, 0, 0, A_GOLE, 1, "Hacer otro igual") + 4; xx += boton(xx, yy, 28, 28, I_LAPIZ, 0, 0, A_GOLE, 2, "Cambiarle el nombre") + 4; (void)boton(xx, yy, 28, 28, I_BORRA, 0, 0, A_GOLE, 3, "Quitar este golpe"); (void)boton(x + w - bw, yy, bw, 28, I_PLAY, "Entrenar", 2, A_GOLE, 4, "Jugar con este luchador contra uno que no se defiende. Lo que cambies aqu\303\255 se ve all\303\255"); }
    return yy + 36 - y;
}
static void pinta_gol_cuentas(const struct persj *p, int x, int y, int w) /* encima del dibujo */
{
    int s, e, r, lz; gol_cuentas(p, &s, &e, &r, &lz); if (!p->np[8] || w < 260) return; char t[160]; t[0] = 0;
    if (s < 0) { tx(x, y, 18, "No pega: elige un dibujo de la l\303\255nea de tiempo y ponle el golpe", 12, K_AVI, 0); return; }
    cat(t, lz ? "Lanza en el cuadro " : "Pega en el cuadro ", sizeof t); num(t, sizeof t, s); if (!lz) { cat(t, ", durante ", sizeof t); num(t, sizeof t, e); } cat(t, "  \302\267  Se recoge en ", sizeof t); num(t, sizeof t, r); txc(x, y, w, 18, t, 12, K_TXT, 0); { char d[16]; if (lz || (gol_val(g_go[g_gsel].v, "donde", d, sizeof d) && igual(d, "aire"))) return; }   /* en el aire, segun lo alto que vaya */
    int at = gol_num("aturde", 14), v = at - (r + e), c = at - at / 4 - (r + e); t[0] = 0; if (gol_num("tumba", 0)) cat(t, "Si da, lo tumba", sizeof t); else { cat(t, "Si da, ", sizeof t); cat(t, v >= 0 ? "+" : "", sizeof t); num(t, sizeof t, v); } cat(t, "  \302\267  Si se cubre, ", sizeof t); cat(t, c >= 0 ? "+" : "", sizeof t); num(t, sizeof t, c); int a = tw(t, 12, 0); txc(x, y + 18, w, 18, t, 12, c > 0 ? K_AVI : K_DIM, 0);
    if (g_mx >= x && g_mx < x + a && g_my >= y && g_my < y + 36) g_ayuda = c > 0 ? "Aunque se cubra, puedes volver a pegarle antes de que haga nada: s\303\272bele lo que tarda en recogerse, o b\303\241jale Aturde" : "Cuadros de ventaja: con +, te mueves antes que \303\251l; con menos, \303\251l antes que t\303\272";
}
static void gol_entrena(void)
{
    struct fich *f = fi("codigo/principal.ns"); int si = 0; if (f) for (const char *q = (const char *)f->d; *q && !si; q++) si = empieza(q, "duelo("); if (!si) { avisa_("Para jugar una lucha, el programa tiene que llamar a duelo(\"T\303\255tulo\"): m\303\255ralo en la plantilla Lucha.", "", 1); return; }
    g_prueba_n[0] = g_prueba_e[0] = g_prueba_g[0] = 0; g_prueba_x = -1; cpy(g_prueba_l, g_sel.n, sizeof g_prueba_l); empieza_a_jugar(M_NIVEL);
}
static int gol_accion(int a, int v)
{
    if (g_pest != PE_GOL || (a != A_GOL && a != A_GOLE)) return 0;
    if (a == A_GOL) { g_gsel = v; g_paso = -1; g_apara = 0; g_t0 = ahora(); g_ldesp = 0; g_ins_desp = 0; (void)pers_lee(g_sel.n); return 1; }
    char r[96], n[24]; cpy(r, g_sel.ruta, sizeof r); if (v && v != 4 && g_gsel >= g_ngo) return 1;
    switch (v) {
    case 0: if (g_ngo >= GOL_MAX) { avisa_("Un luchador lleva 16 golpes como mucho.", "", 1); break; } dlg_abre(D_GOLN, "Un golpe nuevo", "Ponle un nombre corto. Luego eliges sus dibujos, su bot\303\263n y lo que quita.", "A\303\261adir", "golpe", ""); break;
    case 1: if (g_ngo >= GOL_MAX) { avisa_("Un luchador lleva 16 golpes como mucho.", "", 1); break; } if (gol_limpio(g_go[g_gsel].n, n)) { char l[480] = "movimiento "; cat(l, n, sizeof l); cat(l, ": ", sizeof l); cat(l, g_go[g_gsel].v, sizeof l); char q[24]; cpy(q, g_go[g_gsel].n, sizeof q); int k = g_gsel; gol_rehace(r, 0, 0, l, q); g_gsel = k + 1; } break;
    case 2: dlg_abre(D_GOLN, "Cambiar el nombre", "Tambi\303\251n se cambia en los golpes con los que se encadena.", "Cambiarlo", g_go[g_gsel].n, g_go[g_gsel].n); break;
    case 3: cpy(n, g_go[g_gsel].n, sizeof n); gol_rehace(r, n, 0, 0, 0); if (g_gsel) g_gsel--; g_paso = -1; break;
    case 4: gol_entrena(); break;
    default: break;
    }
    return 1;
}
