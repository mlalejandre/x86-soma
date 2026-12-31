/* SOMA_1414_NEOGEO_MUSICA: lo que hacen los editores del sonido (incluido en neo_est.c, tras neo_est_son.inc) */
static int z_de(int a, int v);
static int g_ivoz = -1;                                                   /* la voz a la que se le cambia el WAV; -1: una nueva */
static void can_canal_quita(int i)
{
    struct can *c = &g_ca; if (c->nc < 2 || i >= c->nc) { avisa_("Una canci\303\263n tiene por lo menos un canal.", "", 1); return; }
    for (int q = 0; q < c->np; q++) { struct pat *p = &c->p[q]; int k = 0; for (int y = 0; y < p->filas; y++) for (int x = 0; x < c->nc; x++) if (x != i) p->c[k++] = p->c[y * c->nc + x]; }
    for (int x = i; x + 1 < c->nc; x++) c->k[x] = c->k[x + 1];
    c->nc--; g_can_mudos = 0; can_escribe(0);
}
static void can_canal_mas(int cl, int ins)
{
    struct can *c = &g_ca; static const int8_t N_[3] = { 4, 3, 6 }; int u = 0; for (int i = 0; i < c->nc; i++) u += c->k[i].cl == cl; if (c->nc >= 13 || u >= N_[cl]) { avisa_(cl == 0 ? "Ya hay cuatro canales FM: no hay m\303\241s." : cl == 1 ? "Ya hay tres sencillos: no hay m\303\241s." : "Ya hay seis de voces: no hay m\303\241s.", "", 1); return; }
    for (int q = 0; q < c->np; q++) { struct pat *p = &c->p[q]; struct cel *z = (struct cel *)kmalloc((uint32_t)(p->filas * (c->nc + 1)) * (uint32_t)sizeof *z); if (!z) return; memset(z, 0, (uint32_t)(p->filas * (c->nc + 1)) * (uint32_t)sizeof *z); for (int y = 0; y < p->filas; y++) for (int x = 0; x < c->nc; x++) z[y * (c->nc + 1) + x] = p->c[y * c->nc + x]; kfree(p->c); p->c = z; }
    c->k[c->nc].cl = cl; c->k[c->nc].ins = ins; c->k[c->nc].vol = 12; c->k[c->nc].lados = 3; g_ccol = c->nc++; can_escribe(0);
}
static void can_filas(int n)
{
    struct pat *p = can_pat(); if (!p) return; if (n < 1) n = 1; if (n > 256) n = 256;
    struct cel *z = (struct cel *)kmalloc((uint32_t)(n * g_ca.nc) * (uint32_t)sizeof *z); if (!z) return; memset(z, 0, (uint32_t)(n * g_ca.nc) * (uint32_t)sizeof *z); for (int y = 0; y < n && y < p->filas; y++) for (int x = 0; x < g_ca.nc; x++) z[y * g_ca.nc + x] = p->c[y * g_ca.nc + x]; kfree(p->c); p->c = z; p->filas = n; can_escribe(0);
}
static void can_patron(int op)
{
    struct can *c = &g_ca; if (!can_pat()) return; int o = g_cord;
    if (op == 1) { if (c->no < 2) return; for (int i = o; i + 1 < c->no; i++) c->o[i] = c->o[i + 1]; c->no--; if (c->vuelve >= c->no) c->vuelve = 0; if (g_cord >= c->no) g_cord = c->no - 1; can_escribe(0); return; }
    if (op == 4) { char t[12]; t[0] = 0; num(t, sizeof t, can_pat()->filas); dlg_abre(D_FILAS, "Lo largo del patr\303\263n", "Cu\303\241ntas filas, de 1 a 256. Lo normal son 32 o 64.", "Cambiarlo", t, 0); return; }
    if (c->no >= 250) return;
    int q = c->o[o]; if (op >= 2) {
        if (c->np >= 64) { avisa_("Caben 64 patrones.", "", 1); return; }
        struct pat *p = &c->p[c->np]; memset(p, 0, sizeof *p); p->filas = c->p[q].filas; for (int k = 0; k < 26 * 27; k++) { char n[4] = { 0, 0, 0, 0 }; if (k < 26) n[0] = (char)('A' + k); else { n[0] = (char)('A' + k / 26 - 1); n[1] = (char)('A' + k % 26); } int hay = 0; for (int i = 0; i < c->np; i++) hay |= igual(c->p[i].n, n); if (!hay) { cpy(p->n, n, sizeof p->n); break; } }
        uint32_t b = (uint32_t)(p->filas * c->nc) * (uint32_t)sizeof *p->c; p->c = (struct cel *)kmalloc(b); if (!p->c) return; if (op == 3) memcpy(p->c, c->p[q].c, b); else memset(p->c, 0, b); q = c->np++;
    }
    for (int i = c->no; i > o + 1; i--) c->o[i] = c->o[i - 1];
    c->o[o + 1] = (uint8_t)q; c->no++; g_cord = o + 1; g_cfil = 0; can_escribe(0);
}
static void can_bloque(int op)                                            /* 0 copiar, 1 pegar, 2 borrar, 3 un semitono arriba, 4 abajo, 5 mas volumen, 6 menos */
{
    struct pat *p = can_pat(); if (!p) return; int a, b, nc = g_ca.nc, x = g_ccol; sel_zona(&a, &b);
    if (op == 0) { if (g_cporta) kfree(g_cporta); g_cph = b - a + 1; g_cporta = (struct cel *)kmalloc((uint32_t)g_cph * (uint32_t)sizeof *g_cporta); if (!g_cporta) return; g_cpw = g_ca.k[x].cl; for (int y = a; y <= b; y++) g_cporta[y - a] = p->c[y * nc + x]; avisa("Copiado."); return; }
    if (op == 1) { if (!g_cporta || (g_cpw == 2) != (g_ca.k[x].cl == 2)) return; for (int y = 0; y < g_cph && g_cfil + y < p->filas; y++) { p->c[(g_cfil + y) * nc + x] = g_cporta[y]; if (g_cpw != g_ca.k[x].cl) p->c[(g_cfil + y) * nc + x].ins = 0; } }
    else for (int y = a; y <= b; y++) { struct cel *e = &p->c[y * nc + x]; if (op == 2) { memset(e, 0, sizeof *e); continue; } if (!e->que || e->que == 97) continue; if (op <= 4) { int q = e->que + (op == 3 ? 1 : -1); int max = g_ca.k[x].cl == 2 ? 96 : 96; if (g_ca.k[x].cl == 2 && ins_k(2, q - 1) < 0) continue; if (q >= 1 && q <= max) e->que = (uint8_t)q; } else { int v = (e->vol ? e->vol - 1 : g_ca.k[x].vol) + (op == 5 ? 1 : -1); if (v < 0) v = 0; if (v > 15) v = 15; e->vol = (uint8_t)(v + 1); } }
    can_escribe(op >= 3 ? 0xCA0u + (uint32_t)op : 0);
}

/* ---------------------------------------------------------------- instrumentos: nombre, quitar, traer */
static int ins_usado(int i, char *por, uint32_t cap)                      /* quien lo usa */
{
    int n = 0; por[0] = 0; efe_lee(); for (int k = 0; k < g_nef; k++) if (g_ef[k].cl == g_in[i].cl && g_ef[k].ins == i) { if (n++) cat(por, ", ", cap); cat(por, g_ef[k].n, cap); }
    for (int k = 0; k < g_lca.k; k++) { struct can *c = can_lee(g_lca.n[k]); if (!c) continue; int u = 0; for (int x = 0; x < c->nc; x++) u |= c->k[x].cl < 2 && c->k[x].ins == i; int nv = ins_num(i) + 1; for (int q = 0; q < c->np && !u; q++) for (int y = 0; y < c->p[q].filas * c->nc; y++) { struct cel *e = &c->p[q].c[y]; if (e->ins == i + 1 || (g_in[i].cl == 2 && c->k[y % c->nc].cl == 2 && e->que == nv)) { u = 1; break; } } if (u) { if (n++) cat(por, ", ", cap); cat(por, g_lca.n[k], cap); } }
    return n;
}
static void ins_nombre(int i, const char *nom)                            /* tambien en las canciones y en los efectos */
{
    char n[40], v[32]; if (!limpio(nom, n, sizeof n)) { avisa_("Ese nombre no vale.", "", 1); return; } if (igual(n, g_in[i].n)) return; if (ins_de(n, g_in[i].cl) >= 0) { avisa_("Ya hay otro que se llama as\303\255: ", n, 1); return; }
    cpy(v, g_in[i].n, sizeof v); static uint8_t ef[96]; int ne = 0; efe_lee(); for (int k = 0; k < g_nef; k++) if (g_ef[k].cl == g_in[i].cl && g_ef[k].ins == i) ef[ne++] = (uint8_t)k;
    for (int k = 0; k < g_lca.k; k++) { if (!can_lee(g_lca.n[k])) continue; char antes[32]; cpy(antes, g_in[i].n, 32); cpy(g_in[i].n, n, 32); can_escribe(0); cpy(g_in[i].n, antes, 32); }
    struct inst_e q = g_in[i]; cpy(q.n, n, sizeof q.n); ins_pon(i, &q, 0); for (int k = 0; k < ne; k++) { efe_lee(); struct efe e = g_ef[ef[k]]; e.ins = i; efe_pon(ef[k], &e); } g_ca.ver = 0;
}
static void ins_nuevo(int cl)
{
    if (cl == 2) { g_ivoz = -1; selector_abre(&g_selc, SEL_ABRIR, "Traer un WAV", 0, 0, "wav"); g_selq = SQ_WAV; return; }
    int d = -1; for (int i = 0; i < g_nin && d < 0; i++) if (g_in[i].cl == cl) d = i; struct inst_e q; if (d >= 0) q = g_in[d]; else { memset(&q, 0, sizeof q); q.cl = cl; q.nv = 8; q.rep = -1; for (int i = 0; i < 8; i++) q.v[i] = 15 - i * 2; for (int i = 0; i < 4; i++) { q.op[i][0] = 1; q.op[i][2] = i == 3 ? 4 : 40; q.op[i][3] = 31; q.op[i][4] = 8; q.op[i][7] = 7; } }
    char n[32]; for (int k = 1; k < 100; k++) { cpy(n, cl ? "sencillo" : "fm", sizeof n); num(n, sizeof n, k); if (ins_de(n, cl) < 0) break; } cpy(q.n, n, sizeof q.n); ins_pon(-1, &q, 0); g_isel = ins_de(n, cl);
}
static void wav_trae(const char *ruta)
{
    uint32_t n = 0; char *t = vfs_read_alloc(ruta, &n); if (!t || n < 44 || !empieza(t, "RIFF")) { if (t) kfree(t); avisa_("Ese archivo no es un WAV.", "", 1); return; }
    const char *b = ruta; for (const char *p = ruta; *p; p++) if (*p == '/') b = p + 1; char m[96], nom[40]; cpy(m, b, sizeof m); for (uint32_t i = sl(m); i; i--) if (m[i - 1] == '.') { m[i - 1] = 0; break; } if (!limpio(m, nom, sizeof nom)) cpy(nom, "voz", sizeof nom);
    char r[96] = "sonido/"; if (g_ivoz >= 0 && g_ivoz < g_nin) cpy(nom, g_in[g_ivoz].n, sizeof nom); else for (int k = 2; ins_de(nom, 2) >= 0 && k < 100; k++) { char z[40]; cpy(z, nom, 28); cpy(nom, z, sizeof nom); num(nom, sizeof nom, k); }
    cat(r, nom, sizeof r); cat(r, ".wav", sizeof r); texto_pon(r, t, n, 0); kfree(t); struct inst_e q; if (g_ivoz >= 0 && g_ivoz < g_nin) q = g_in[g_ivoz]; else { memset(&q, 0, sizeof q); q.cl = 2; cpy(q.n, nom, sizeof q.n); } cpy(q.wav, r, sizeof q.wav); ins_pon(g_ivoz >= 0 && g_ivoz < g_nin ? g_ivoz : -1, &q, 0); g_isel = ins_de(nom, 2); avisa("Tra\303\255do.");
}
static void ins_toca(int nota) { if (g_isel >= g_nin) return;
    struct inst_e *q = &g_in[g_isel]; son_nota(q->cl, ins_num(g_isel), nota, 15, 40); }

/* ---------------------------------------------------------------- las barras de efectos e instrumentos */
static void son_valor(int k, int v)
{
    uint32_t e = g_junta ? 0xEE0u + (uint32_t)k : 0; if (k < 10) { if (g_esel >= g_nef) return;
    struct efe q = g_ef[g_esel]; if (k == 0) q.vol = v; else q.desl = v; efe_pon(g_esel, &q); (void)e; return; }
    if (g_isel >= g_nin) return;
    struct inst_e q = g_in[g_isel]; if (k == 10) q.cab[0] = v; else if (k == 11) q.cab[1] = v; else if (k == 12) q.rui = v; else if (k >= 20 && k < 29) q.op[g_iop][k - 20] = k == 22 ? 127 - v : v; else return; ins_pon(g_isel, &q, e);
}
static void son_barra(int k, int mx) { int v = g_ed[k].min + ((mx - g_ed[k].x) * (g_ed[k].max - g_ed[k].min) + (mx > g_ed[k].x ? g_ed[k].w / 2 : 0)) / (g_ed[k].w ? g_ed[k].w : 1); if (v < g_ed[k].min) v = g_ed[k].min; if (v > g_ed[k].max) v = g_ed[k].max; g_junta = 1; son_valor(k, v); g_junta = 0; }
static void can_vol(int i, int mx) { if (i >= g_ca.nc) return; int v = ((mx - g_cvx[i]) * 15 + g_cvw / 2) / (g_cvw ? g_cvw : 1); if (v < 0) v = 0; if (v > 15) v = 15; if (g_ca.k[i].vol != v) { g_ca.k[i].vol = v; can_escribe(0xC40u + (uint32_t)i); } }

static void gra_pide(int que); static void pop_hz(void);
static void efe_refs_todas(const char *v, const char *n);
static int son_pop(int a, const char *t)                                  /* lo elegido en un menu del sonido; 1 si era suyo */
{
    int v = g_pop.quiere;
    if (a == A_CINS) { int i = ins_de(t, g_ca.k[v].cl); if (i >= 0) { g_ca.k[v].ins = i; can_escribe(0); } return 1; }
    if (a == A_EINS) { if (g_esel < g_nef) { struct efe q = g_ef[g_esel]; if (q.cl == 3) { const char *z = t; if (entero(&z, &q.hz)) { efe_pon(g_esel, &q); efecto_toca(g_esel); } return 1; } int i = ins_de(t, q.cl); if (i >= 0) { q.ins = i; efe_pon(g_esel, &q); efecto_toca(g_esel); } } return 1; }
    if (a == A_IOP) { ins_nuevo(igual(t, "FM") ? 0 : igual(t, "Sencillo") ? 1 : 2); return 1; }
    if (a == A_CCANAL) {
        if (v == 100) { if (igual(t, "Voces")) can_canal_mas(2, -1); else { char c[8]; const char *z = t; palabra_(&z, c, sizeof c); z = salta(z); int cl = igual(c, "fm") ? 0 : 1; can_canal_mas(cl, ins_de(z, cl)); } return 1; }
        if (empieza(t, "Por la")) { g_ca.k[v].lados = empieza(t, "Por la izq") ? 2 : 1; can_escribe(0); } else if (empieza(t, "Por los")) { g_ca.k[v].lados = 3; can_escribe(0); } else if (empieza(t, "Quitar")) can_canal_quita(v); else if (empieza(t, "O\303\255r solo")) { uint32_t s = ((1u << g_ca.nc) - 1u) & ~(1u << v); g_can_mudos = g_can_mudos == s ? 0 : s; if (g_toca) { int o, f; int d = can_donde(&o, &f) ? o : 0; cancion_toca(g_ca.n, d); } } return 1;
    }
    return 0;
}
static int son_accion(int a, int v, int mx, int my)
{
    (void)my; int z; switch (a) {
    case A_SONID: if (v == 0) { if (g_sel.tipo == N_CANCION) { g_can_c0 = 0; cancion_toca(g_sel.n, 0); g_cfil = 0; g_cord = 0; } } else if (v == 1) son_para(); else if (v == 2) { g_can_c0 = 0; cancion_toca(g_sel.n, g_cord); } else if (v >= 5 && v <= 7) gra_pide(v - 5); /* SOMA_1441_NEOGEO_GRABA */ else if (v == 4) { selector_abre(&g_selc, SEL_ABRIR, "Traer un MIDI", 0, 0, "mid,midi,rmi"); g_selq = SQ_MIDI; } else g_cval = !g_cval; return 1;
    case A_CTEMPO: { int t = g_ca.tempo - v * 100; /* en centesimas de paso (1431) */ if (t < 100) t = 100; if (t > 6000) t = 6000; if (g_ca.nc && t != g_ca.tempo) { g_ca.tempo = t; can_escribe(0xC30u); } return 1; }
    case A_COCT: g_coct += v; if (g_coct < 1) g_coct = 1; if (g_coct > 6) g_coct = 6; return 1;
    case A_CORD: g_cord = v; g_cfil = 0; g_csel = -1; g_cval = g_toca ? 1 : g_cval; return 1;
    case A_CPAT: can_patron(v); return 1;
    case A_CMUDO: g_can_mudos ^= 1u << v; if (g_toca) { int o, f; int d = can_donde(&o, &f) ? o : 0; cancion_toca(g_ca.n, d); } return 1;
    case A_CVOL: g_arrastra = 200 + v; g_ccol = v; can_vol(v, mx); return 1;
    case A_CINS: z = z_de(a, v); if (z < 0) return 1; pop_abre(g_z[z].x, g_z[z].y + g_z[z].h, 190, A_CINS, 0, 0); g_pop.quiere = v; g_ccol = v; for (int i = 0; i < g_nin; i++) if (g_in[i].cl == g_ca.k[v].cl) pop_mas(g_in[i].n); return 1;
    case A_CCANAL: z = z_de(a, v); if (z < 0) return 1; pop_abre(g_z[z].x, g_z[z].y + g_z[z].h, 220, A_CCANAL, 0, 0); g_pop.quiere = v; if (v == 100) { pop_mas("Voces"); for (int c = 0; c < 2; c++) for (int i = 0; i < g_nin; i++) if (g_in[i].cl == c) { char t[48]; cpy(t, CLASES[c], sizeof t); cat(t, " ", sizeof t); cat(t, g_in[i].n, sizeof t); pop_mas(t); } } else { if (g_ca.k[v].cl != 1) { pop_mas("Por los dos lados"); pop_mas("Por la izquierda"); pop_mas("Por la derecha"); } pop_mas("O\303\255r solo este"); pop_mas("Quitar el canal"); } return 1;
    case A_TECLA: if (g_sel.tipo == N_CANCION) can_mete(v + 1); else if (g_sel.tipo == N_INSTR) ins_toca(v); return 1;
    case A_ESEL: g_esel = v; g_enota = -1; return 1;
    case A_ETOCA: g_esel = v; efecto_toca(v); return 1;
    case A_ECLASE: { if (g_esel >= g_nef) return 1;
    struct efe q = g_ef[g_esel]; if (q.cl == v) return 1; if (v == 3) { gra_pide(2); return 1; }
    int i = ins_k(v, 0); if (i < 0) { avisa_("No hay ning\303\272n instrumento de esa clase.", "", 1); return 1; } q.cl = v; q.ins = i; q.canal = 0; if (v < 2 && !q.nn) { q.p[0].nota = 48; q.p[0].dura = 12; q.nn = 1; } efe_pon(g_esel, &q); efecto_toca(g_esel); return 1; }
    case A_EINS: z = z_de(a, v); if (z < 0 || g_esel >= g_nef) return 1; pop_abre(g_z[z].x, g_z[z].y + g_z[z].h + 2, g_ef[g_esel].cl == 3 ? 260 : 190, A_EINS, 0, 0); if (g_ef[g_esel].cl == 3) { pop_hz(); return 1; }
        for (int i = 0; i < g_nin; i++) if (g_in[i].cl == g_ef[g_esel].cl) pop_mas(g_in[i].n);
        return 1;
    case A_ESOR: efe_sorpresa(v); g_enota = -1; return 1;
    case A_EVAL: g_arrastra = 100 + v; son_barra(v, mx); return 1;
    case A_EOP: {
        if (v == 0) { if (g_nef >= 96) return 1; struct efe q; memset(&q, 0, sizeof q); q.cl = 1; q.ins = ins_k(1, 0); if (q.ins < 0) { q.cl = 0; q.ins = ins_k(0, 0); } q.vol = 14; q.nn = 1; q.p[0].nota = 60; q.p[0].dura = 12; for (int k = 1; k < 100; k++) { cpy(q.n, "efecto", sizeof q.n); num(q.n, sizeof q.n, k); if (en_lista(&g_lef, q.n) < 0) break; } efe_pon(-1, &q); g_esel = g_nef - 1; return 1; }
        if (g_esel >= g_nef) return 1;
    struct efe q = g_ef[g_esel];
        if (v == 1) dlg_abre(D_EFN, "Cambiar el nombre", "Tambi\303\251n se cambia en los personajes que lo usan.", "Cambiarlo", q.n, q.n);
        else if (v == 2) { char n[32]; cpy(n, q.n, 28); for (int k = 2; k < 100; k++) { cpy(q.n, n, 28); num(q.n, sizeof q.n, k); if (en_lista(&g_lef, q.n) < 0) break; } efe_pon(-1, &q); g_esel = g_nef - 1; }
        else if (v == 3) { for (int i = 0; i < g_lpe.k; i++) { static const char *const SU[] = { "suena salta", "suena ataca", "suena herido", "suena muere" }; char r[96], t[48]; ruta_de(r, sizeof r, "personajes", g_lpe.n[i]); for (int k = 0; k < 4; k++) if (dt(r, SU[k], t, sizeof t) && igual(t, q.n)) dt_pon(r, SU[k], 0); } efe_refs_todas(q.n, 0); efe_pon(g_esel, 0); g_enota = -1; }
        else if ((v == 4 || v == 5) && q.nn < 40) { int u = q.nn - 1; q.p[q.nn].nota = v == 5 ? -1 : u >= 0 && q.p[u].nota >= 0 ? q.p[u].nota : 60; q.p[q.nn].dura = u >= 0 ? q.p[u].dura : 8; g_enota = q.nn++; efe_pon(g_esel, &q); if (v == 4) efecto_toca(g_esel); }
        else if (v == 6 && g_enota >= 0 && g_enota < q.nn && q.nn > 1) { for (int i = g_enota; i + 1 < q.nn; i++) q.p[i] = q.p[i + 1]; q.nn--; g_enota = -1; efe_pon(g_esel, &q); }
        return 1; }
    case A_ISEL: g_isel = v; return 1;
    case A_IOPER: g_iop = v; return 1;
    case A_IOP: {
        if (v == 0) { z = z_de(a, 0); if (z >= 0) { pop_abre(g_z[z].x, g_z[z].y + g_z[z].h + 2, 230, A_IOP, 0, 0); pop_mas("FM|campanas, metales, bajos"); pop_mas("Sencillo|pitidos y ruido"); pop_mas("Voz|una grabaci\303\263n, de un WAV"); } return 1; }
        if (g_isel >= g_nin) return 1;
    struct inst_e q = g_in[g_isel];
        if (v == 1) dlg_abre(D_INN, "Cambiar el nombre", "Tambi\303\251n se cambia en las canciones y en los efectos.", "Cambiarlo", q.n, 0);
        else if (v == 2) { char n[32]; cpy(n, q.n, 28); for (int k = 2; k < 100; k++) { cpy(q.n, n, 28); num(q.n, sizeof q.n, k); if (ins_de(q.n, q.cl) < 0) break; } int cl = q.cl; char m[32]; cpy(m, q.n, 32); ins_pon(-1, &q, 0); g_isel = ins_de(m, cl); }
        else if (v == 3) { char por[200]; if (ins_usado(g_isel, por, sizeof por)) avisa_("No se puede quitar: lo usan ", por, 1); else { ins_pon(g_isel, 0, 0); if (g_isel) g_isel--; } }
        else if (v >= 10 && v <= 12) { q.tipo = v - 10; if (q.tipo && !q.rui) q.rui = 10; ins_pon(g_isel, &q, 0); }
        else if (v == 20) { q.rep = -1; ins_pon(g_isel, &q, 0); } else if (v == 21) { q.rep = -2; ins_pon(g_isel, &q, 0); } else if (v == 22) { q.rep = q.rep >= 0 ? (q.rep ? q.rep - 1 : q.nv - 1) : q.nv > 4 ? q.nv - 4 : 0; ins_pon(g_isel, &q, 0); }
        else if (v == 23 && q.nv > 1) { q.nv--; if (q.rep >= q.nv) q.rep = q.nv - 1; ins_pon(g_isel, &q, 0); } else if (v == 24 && q.nv < 60) { q.v[q.nv] = q.v[q.nv - 1]; q.nv++; ins_pon(g_isel, &q, 0); }
        else if (v == 30) { g_ivoz = g_isel; selector_abre(&g_selc, SEL_ABRIR, "Traer un WAV", 0, 0, "wav"); g_selq = SQ_WAV; }
        return 1; }
    default: return 0;
    }
}
/* SOMA_1442_NEOGEO_PISADAS: un efecto con otro nombre (o que ya no esta, si n es 0), en las animaciones ("4*6+paso"), en los golpes ("suena paso") y en las zonas ("sonido paso") */
static int id_c(char c);
static void efe_refs(const char *ruta, const char *v, const char *n)
{
    static const char *const P[] = { "+", "suena ", "sonido " }; struct fich *f = fi(ruta); if (!f) return; const char *t = (const char *)f->d; uint32_t L = sl(v), N = n ? sl(n) : 0, k = 0, ca = f->n * (1 + (N > L ? N - L : 0) / 2) + 200; uint8_t *d = (uint8_t *)kmalloc(ca); if (!d) return; int hay = 0;
    const char *li = t; for (const char *p = t; *p && k + N + 10 < ca; ) {
        if (p == t || p[-1] == '\n') li = p;
        const char *s = salta(li); int q = empieza(s, "anim ") ? 0 : empieza(s, "movimiento ") ? 1 : empieza(s, "zona ") ? 2 : -1; uint32_t c = q >= 0 ? sl(P[q]) : 0;
        if (q >= 0 && (n || q < 2) && (q == 0 || (p > t && !id_c(p[-1]))) && empieza(p, P[q]) && empieza(p + c, v) && !id_c(p[c + L])) { hay = 1; if (n) { memcpy(d + k, P[q], c); k += c; memcpy(d + k, n, N); k += N; } p += c + L; continue; }
        d[k++] = (uint8_t)*p++;
    }
    d[k] = 0; if (hay) texto_pon(ruta, (const char *)d, k, 0); kfree(d);
}
static void efe_refs_todas(const char *v, const char *n) { char r[96]; for (int i = 0; i < g_lpe.k; i++) { ruta_de(r, sizeof r, "personajes", g_lpe.n[i]); efe_refs(r, v, n); } for (int i = 0; i < g_lni.k; i++) { ruta_de(r, sizeof r, "niveles", g_lni.n[i]); efe_refs(r, v, n); } }
static void efe_nombre(const char *v, const char *nom)
{
    char n[40]; if (!limpio(nom, n, sizeof n)) { avisa_("Ese nombre no vale.", "", 1); return; } if (igual(n, v)) return; if (en_lista(&g_lef, n) >= 0) { avisa_("Ya hay otro que se llama as\303\255: ", n, 1); return; } if (g_esel >= g_nef) return;
    struct efe q = g_ef[g_esel]; cpy(q.n, n, sizeof q.n); efe_pon(g_esel, &q); for (int i = 0; i < g_lpe.k; i++) { char r[96]; ruta_de(r, sizeof r, "personajes", g_lpe.n[i]); cambia_palabra(r, "suena salta", v, n); cambia_palabra(r, "suena ataca", v, n); cambia_palabra(r, "suena herido", v, n); cambia_palabra(r, "suena muere", v, n); }
    efe_refs_todas(v, n);
}

/* ---------------------------------------------------------------- raton y teclado */
static int g_straz;
static void env_pinta(int mx, int my)
{
    if (g_isel >= g_nin || !g_renv.w) return;
    struct inst_e q = g_in[g_isel]; int n = q.nv < 40 ? 40 : q.nv < 60 ? q.nv + 4 : 64, bw = g_renv.w / n, i = (mx - g_renv.x) / (bw ? bw : 1), v = 15 - (my - g_renv.y) * 16 / (g_renv.h ? g_renv.h : 1); if (i < 0 || i >= 60) return; if (v < 0) v = 0; if (v > 15) v = 15; if (i < q.nv && q.v[i] == v) return;
    while (q.nv <= i) { q.v[q.nv] = v; q.nv++; } q.v[i] = v; ins_pon(g_isel, &q, 0xE77u);
}
static int son_clic(int mx, int my)
{
    if (g_sel.tipo == N_CANCION && en(&g_rgrid, mx, my) && g_ca.nc) { g_foco_juego = 0; int f = g_cdesp + (my - g_rgrid.y) / g_cfh, c = (mx - g_rgrid.x - 34) / (g_cw_[0] ? g_cw_[0] : 1); struct pat *p = can_pat(); if (p && f < p->filas) { g_cfil = f; if (c >= 0 && c < g_ca.nc) g_ccol = c; g_csel = -1; g_straz = 1; g_cval = g_toca ? 1 : g_cval; } return 1; }
    if (g_sel.tipo == N_EFECTOS && en(&g_rroll, mx, my) && g_esel < g_nef) { struct efe *q = &g_ef[g_esel]; int x = g_rroll.x; g_enota = -1; for (int i = 0; i < q->nn; i++) { int pw = q->p[i].dura * g_eesc / 100; if (mx >= x && mx < x + pw + 5) { g_enota = i; g_etraz = mx > x + pw - 7 ? 2 : 1; g_ex0 = mx; g_ev0 = q->p[i].dura; g_arrastra = -3; break; } x += pw; } return 1; }
    if (g_sel.tipo == N_INSTR && en(&g_renv, mx, my) && g_isel < g_nin && g_in[g_isel].cl == 1) { g_straz = 2; g_arrastra = -3; env_pinta(mx, my); return 1; }
    return 0;
}
static void son_raton(int mx, int my, int held)
{
    if (!held) { if (g_etraz && g_sel.tipo == N_EFECTOS) { g_etraz = 0; efecto_toca(g_esel); } if (g_straz || g_etraz) { g_straz = g_etraz = 0; } if (g_arrastra == -3) g_arrastra = -1; return; }
    if (g_straz == 1 && g_sel.tipo == N_CANCION) { struct pat *p = can_pat(); int f = g_cdesp + (my - g_rgrid.y) / g_cfh; if (p && f >= 0 && f < p->filas && f != g_cfil) { if (g_csel < 0) g_csel = g_cfil; g_cfil = f; g_ver++; } }
    else if (g_straz == 2) env_pinta(mx, my);
    else if (g_etraz && g_esel < g_nef && g_enota >= 0 && g_enota < g_ef[g_esel].nn) { struct efe q = g_ef[g_esel]; int v0 = q.p[g_enota].nota, d0 = q.p[g_enota].dura; if (g_etraz == 1 && v0 >= 0) { int fh = g_rroll.h / 25, n = g_lmin + 24 - (my - g_rroll.y) / (fh ? fh : 1); if (my < g_rroll.y) n = g_lmin + 24; if (n < g_lmin) n = g_lmin; if (n > 95) n = 95; q.p[g_enota].nota = n; } else if (g_etraz == 2) { int d = g_ev0 + (mx - g_ex0) * 100 / (g_eesc ? g_eesc : 100); if (d < 1) d = 1; if (d > 600) d = 600; q.p[g_enota].dura = d; } if (q.p[g_enota].nota != v0 || q.p[g_enota].dura != d0) { g_junta = 1; efe_pon(g_esel, &q); g_junta = 0; } }
}
static int son_tecla(int c, int ctrl, int shift)
{
    if (g_foco_z >= 0) return 0;
    if (g_sel.tipo == N_EFECTOS) { if (ctrl || g_esel >= g_nef) return 0; if (c == ' ') { efecto_toca(g_esel); return 1; } if (c == 16 || c == 14) { g_esel += c == 14 ? 1 : -1; if (g_esel < 0) g_esel = 0; if (g_esel >= g_nef) g_esel = g_nef - 1; g_enota = -1; return 1; } if (c == 4 || c == 127) { (void)son_accion(A_EOP, 6, 0, 0); return 1; } return 0; }
    if (g_sel.tipo == N_INSTR) { if (ctrl) return 0; int p = piano(c); if (p >= 0) { ins_toca((g_coct * 12) + p > 95 ? 95 : g_coct * 12 + p); return 1; } if (c == ' ') { ins_toca(60); return 1; } if (c == 16 || c == 14) { g_isel += c == 14 ? 1 : -1; if (g_isel < 0) g_isel = 0; if (g_isel >= g_nin) g_isel = g_nin - 1; return 1; } return 0; }
    if (g_sel.tipo != N_CANCION || !can_lee(g_sel.n)) return 0;
    struct pat *p = can_pat(); if (!p) return 0; if (ctrl) return 0;
    if (c == ' ') { (void)son_accion(A_SONID, g_toca ? 1 : 0, 0, 0); return 1; }
    if (c == 16 || c == 14 || c == 28 || c == 29) { int d = c == 16 ? -1 : c == 14 ? 1 : c == 28 ? -16 : 16; if (shift && g_csel < 0) g_csel = g_cfil; if (!shift) g_csel = -1; g_cfil += d; if (g_cfil < 0) { if (d == -1 && g_cord > 0 && !shift) { g_cord--; g_cfil = can_pat()->filas - 1; } else g_cfil = 0; } else if (g_cfil >= p->filas) { if (d == 1 && g_cord + 1 < g_ca.no && !shift) { g_cord++; g_cfil = 0; } else g_cfil = p->filas - 1; } return 1; }
    if (c == 2 || c == 6) { g_ccol += c == 6 ? 1 : -1; if (g_ccol < 0) g_ccol = 0; if (g_ccol >= g_ca.nc) g_ccol = g_ca.nc - 1; g_csel = -1; return 1; }
    if (c == 4 || c == 127 || c == '.') { can_bloque(2); if (g_csel < 0 && g_cfil + 1 < p->filas) g_cfil++; return 1; }
    if (c == 8) { if (g_cfil > 0) g_cfil--; can_bloque(2); return 1; }
    if (c == '1' || c == '=') { can_mete(97); return 1; }
    if (c == '+' || c == '-') { can_bloque(c == '+' ? 5 : 6); return 1; }
    if (c == '>' || c == '<') { can_bloque(c == '>' ? 3 : 4); return 1; }
    if (c == 27 && g_csel >= 0) { g_csel = -1; return 1; }
    if (c == 27 && g_toca) { son_para(); return 1; }
    { int q = piano(c); if (q >= 0) { if (g_ca.k[g_ccol].cl == 2) { if (ins_k(2, q) >= 0) can_mete(q + 1); } else { int n = g_coct * 12 + q; if (n <= 95) can_mete(n + 1); } return 1; } }
    return 0;
}
static int son_rueda(int wheel, int mx, int my)
{
    (void)my; if (g_sel.tipo == N_CANCION) { struct pat *p = g_ca.nc ? can_pat() : 0; if (p) { g_cval = g_toca ? 1 : g_cval; g_cfil -= rueda_pasos(wheel) * 4; if (g_cfil < 0) g_cfil = 0; if (g_cfil >= p->filas) g_cfil = p->filas - 1; } }
    else if (g_sel.tipo == N_EFECTOS && mx < g_rcen.x + 210) g_edesp -= rueda_px(wheel, 40); else if (g_sel.tipo == N_INSTR && mx < g_rcen.x + 200) g_idesp -= rueda_px(wheel, 40);
    return 1;
}
static void ed_cambia_son(void) { g_cfil = g_ccol = g_cord = g_cdesp = 0; g_csel = -1; g_enota = -1; g_etraz = g_straz = 0; g_cval = 0; g_can_mudos = 0; if (g_toca && !igual(g_can_n, g_sel.n)) son_para(); }
