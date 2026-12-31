/* SOMA_1414_NEOGEO_MUSICA: los editores del sonido (incluido en neo_est.c): canciones por filas y canales, efectos dibujados e instrumentos. Para oirlos se
 * abre el propio juego en su sala de sonido (motor/juego.ns): suena el programa del Z80 y el chip de verdad, no una imitacion */
struct inst_e { char n[32]; int cl, a, b; int cab[2], op[4][9]; int tipo, rui, v[64], nv, rep; char wav[96]; };   /* cl: 0 fm, 1 ssg, 2 voz; a, b: sus bytes en el archivo; rep: -2 se queda, -1 nada, o desde donde se repite */
static struct inst_e g_in[96]; static int g_nin; static uint32_t g_in_ver;
static const char *const CLASES[] = { "fm", "ssg", "voz", "grabacion" }; static const char *const CLASES_N[] = { "FM", "Sencillo", "Voz", "Larga" };   /* la 3, SOMA_1441_NEOGEO_GRABA */
static const uint32_t CLASES_K[] = { 0x00F5B83Du, 0x0034D399u, 0x00F472B6u, 0x0060A5FAu };
static const char *const OPS[] = { "Multiplica", "Desafina", "Volumen", "Ataque", "Ca\303\255da", "Ca\303\255da 2", "Sostiene", "Suelta", "R\303\241pido arriba" };
static const uint8_t OPM[] = { 15, 7, 127, 31, 31, 31, 15, 15, 3 };
static int palabra_(const char **ps, char *o, uint32_t cap) { const char *p = salta(*ps); uint32_t k = 0; while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r') { if (k + 1 < cap) o[k++] = *p; p++; } o[k] = 0; *ps = p; return k > 0; }
static void ins_lee(void)
{
    struct fich *f = fi("sonido/instrumentos.txt"); if (!f) { g_nin = 0; g_in_ver = 0; return; } if (f->ver == g_in_ver) return;
    g_in_ver = f->ver; g_nin = 0; struct inst_e *q = 0; int falta = 0; const char *t = (const char *)f->d;
    for (const char *p = t; *p; ) {
        const char *s = salta(p), *e = p; while (*e && *e != '\n') e++;
        const char *sig = *e ? e + 1 : e; if (*s == '#' || s >= e) { p = sig; continue; }
        if (falta && q) { const char *z = s; for (int i = 0; i < 9; i++) { int v; if (!entero(&z, &v)) break; q->op[4 - falta][i] = v < 0 ? 0 : v > OPM[i] ? OPM[i] : v; } falta--; q->b = (int)(sig - t); p = sig; continue; }
        char c[8], nom[32]; const char *z = s; palabra_(&z, c, sizeof c); int cl = igual(c, "fm") ? 0 : igual(c, "ssg") ? 1 : igual(c, "voz") ? 2 : -1; if (cl < 0 || g_nin >= 96) { p = sig; continue; }
        z = salta(z); uint32_t k = 0; while (*z && *z != ':' && *z != ' ' && *z != '\n') { if (k < 31) nom[k++] = *z; z++; } nom[k] = 0; z = salta(z); int resto = *z != ':'; if (!resto) z = salta(z + 1);
        q = &g_in[g_nin++]; memset(q, 0, sizeof *q); cpy(q->n, nom, sizeof q->n); q->cl = cl; q->a = (int)(p - t); q->b = (int)(sig - t); q->rep = -1;
        if (cl == 0) { char w[12]; while (z < e && palabra_(&z, w, sizeof w)) { int v; if (!entero(&z, &v)) break; if (igual(w, "alg")) q->cab[0] = v & 7; else if (igual(w, "fb")) q->cab[1] = v & 7; } falta = 4; }
        else if (cl == 1) { if (resto) { char w[12]; palabra_(&z, w, sizeof w); q->tipo = igual(w, "ruido") ? 1 : 2; if (!entero(&z, &q->rui)) q->rui = 8; z = salta(z); if (*z == ':') z++; } while (z < e && q->nv < 64) { z = salta(z); if (*z == '*') { q->rep = -2; break; } if (*z == '(') { q->rep = q->nv; z++; continue; } if (*z == ')') break; int v; if (!entero(&z, &v)) break; q->v[q->nv++] = v < 0 ? 0 : v > 15 ? 15 : v; } }
        else { k = 0; while (z < e && *z != ' ' && k + 1 < sizeof q->wav) q->wav[k++] = *z++; q->wav[k] = 0; }
        p = sig;
    }
}
static int ins_de(const char *n, int cl) { ins_lee(); for (int i = 0; i < g_nin; i++) if (g_in[i].cl == cl && igual(g_in[i].n, n)) return i; return -1; }
static int ins_num(int i) { int k = 0; for (int j = 0; j < i; j++) k += g_in[j].cl == g_in[i].cl; return k; }   /* su numero para el Z80: dentro de los de su clase */
static int ins_k(int cl, int k) { ins_lee(); for (int i = 0; i < g_nin; i++) if (g_in[i].cl == cl && !k--) return i; return -1; }
static void ins_texto(const struct inst_e *q, char *o, uint32_t cap)
{
    o[0] = 0; cat(o, CLASES[q->cl], cap); cat(o, " ", cap); cat(o, q->n, cap);
    if (q->cl == 0) { cat(o, ": alg ", cap); num(o, cap, q->cab[0]); cat(o, " fb ", cap); num(o, cap, q->cab[1]); cat(o, "\n", cap); for (int i = 0; i < 4; i++) { cat(o, " ", cap); for (int k = 0; k < 9; k++) { cat(o, " ", cap); num(o, cap, q->op[i][k]); } cat(o, "\n", cap); } }
    else if (q->cl == 1) { if (q->tipo) { cat(o, q->tipo == 1 ? " ruido " : " mezcla ", cap); num(o, cap, q->rui); } cat(o, ":", cap); for (int i = 0; i < q->nv; i++) { cat(o, q->rep == i ? " (" : " ", cap); num(o, cap, q->v[i]); } cat(o, q->rep == -2 ? " *\n" : q->rep >= 0 && q->rep < q->nv ? ")\n" : "\n", cap); }
    else { cat(o, ": ", cap); cat(o, q->wav, cap); cat(o, "\n", cap); }
}
static void ins_pon(int i, const struct inst_e *q, uint32_t etq)          /* i: a cual sustituye; -1: detras de todos; q = 0: se quita */
{
    ins_lee(); struct fich *f = fi("sonido/instrumentos.txt"); if (!f || i >= g_nin) return;
    char t[900]; t[0] = 0; if (q) ins_texto(q, t, sizeof t); uint32_t n = f->n, a = i >= 0 ? (uint32_t)g_in[i].a : n, b = i >= 0 ? (uint32_t)g_in[i].b : n, L = sl(t); uint8_t *d = (uint8_t *)kmalloc(n - (b - a) + L + 3); if (!d) return;
    uint32_t k = a; memcpy(d, f->d, a); if (i < 0 && k && d[k - 1] != '\n') d[k++] = '\n'; memcpy(d + k, t, L); k += L; memcpy(d + k, f->d + b, n - b); k += n - b; d[k] = 0; fi_pon("sonido/instrumentos.txt", d, k, etq); ins_lee();
}

/* ---------------------------------------------------------------- hacerlo sonar */
static int g_can_i;                                                       /* g_sala: el juego en marcha es la sala; g_toca: suena una cancion (neo_est.c) */
static uint8_t g_sp[48]; static int g_nsp, g_sp_espera, g_can_pend; static uint32_t g_can_c0, g_sp_c;
static struct { int x, w, min, max; } g_ed[64];                           /* las barras de efectos e instrumentos */
static void son_mete(const uint8_t *o, int n) { if (g_nsp + n > (int)sizeof g_sp) g_nsp = 0; for (int i = 0; i < n; i++) g_sp[g_nsp++] = o[i]; }
static int sala_lista(void) { if (!g_sala || !g_j.puesto || !g_j.jugando || !g_dir_sala) return 0; if (!g_ram) g_ram = (uint8_t *)kmalloc(65536); return g_ram && nj_ram(g_ram) && g_ram[g_dir_sala & 0xFFFF] == 0xA5; }
static void sala_abre(void) { if (g_j.puesto && g_j.jugando && g_sala) { if (g_j.pausa) nj_orden(NJ_SIGUE, 0); return; } g_sala = 1; g_prueba_n[0] = g_prueba_l[0] = g_prueba_e[0] = g_prueba_g[0] = 0; g_prueba_x = -1; g_foco_juego = 0; monta(M_SONIDO); }
static void son_nota(int cl, int inst, int nota, int vol, int dura)       /* una nota suelta; en las voces, inst dice cual */
{
    uint8_t o[6] = { 5, (uint8_t)(cl == 0 ? 3 : cl == 1 ? 6 : 12), (uint8_t)(cl == 2 ? 0 : inst), (uint8_t)vol, (uint8_t)dura, (uint8_t)(cl == 2 ? inst : nota) }; g_nsp = 0; son_mete(o, 6); sala_abre();
}
static void son_para(void) { g_toca = 0; uint8_t o = 1; g_nsp = 0; if (g_sala && g_j.jugando) son_mete(&o, 1); }
static void cancion_toca(const char *n, int desde)
{
    cpy(g_can_n, n, sizeof g_can_n); g_can_de = desde; g_toca = 1; g_can_i = en_lista(&g_lca, n); g_nsp = 0; g_tocar_al_montar = 1; if (g_sala && g_j.jugando) { if (g_j.pausa) nj_orden(NJ_SIGUE, 0); monta(M_VIVO); } else { g_sala = 1; g_prueba_n[0] = g_prueba_l[0] = g_prueba_e[0] = g_prueba_g[0] = 0; g_foco_juego = 0; monta(M_SONIDO); }
}
static void efecto_toca(int i) { uint8_t o = (uint8_t)(0x20 + i); g_nsp = 0; son_mete(&o, 1); sala_abre(); }
static int can_donde(int *ord, int *fila);
static void son_antes_de_montar(void) { int o, f; if (g_toca && !g_tocar_al_montar && can_donde(&o, &f)) g_can_de = o; }   /* si algo cambia mientras suena, sigue por el patron en el que iba */
static void son_montado(void) { if (g_sala && (g_toca || g_tocar_al_montar) && g_can_i >= 0) { uint8_t o = (uint8_t)(0x80 + g_can_i); son_mete(&o, 1); g_can_c0 = 0; g_can_pend = 1; } g_tocar_al_montar = 0; }
static void son_tick(void)
{
    if (!g_sala || !g_nsp) return;
    if (g_sp_espera > 0) { if (g_j.cuadro != g_sp_c) { g_sp_c = g_j.cuadro; g_sp_espera--; } return; }
    if (g_monta || g_cambio || g_j.cargando || !sala_lista()) return;       /* lo que se acaba de cambiar, primero al cartucho */
    int n = g_nsp < 8 ? g_nsp : 8; for (int i = 0; i < n; i += 4) { uint32_t v = 0; for (int k = 0; k < 4; k++) v = v << 8 | (i + k < n ? g_sp[i + k] : 0); nj_ram_pon(g_dir_pide + (uint32_t)i, v, 4); } nj_ram_pon(g_dir_npide, (uint32_t)n, 1);
    for (int i = n; i < g_nsp; i++) g_sp[i - n] = g_sp[i];
    g_nsp -= n; g_sp_espera = 4; g_sp_c = g_j.cuadro; if (!g_nsp && g_can_pend) { g_can_pend = 0; g_can_c0 = g_j.cuadro ? g_j.cuadro : 1; }
}

/* ---------------------------------------------------------------- una cancion */
struct cel { uint8_t que, vol, ins; };                                     /* que: 0 nada, 1-96 la nota mas uno (o la voz mas uno), 97 callar; vol e ins, mas uno (ins: de g_in) */
struct pat { char n[8]; int filas; struct cel *c; };
struct can { char n[32], tit[64]; uint32_t ver; int tempo, vuelve, nc, np, no; struct { int cl, ins, vol, lados; } k[13]; struct pat p[64]; uint8_t o[256]; };
static struct can g_ca; static int g_cfil, g_ccol, g_cord, g_cdesp, g_coct = 4, g_csel = -1, g_cval; static struct cel *g_cporta; static int g_cpw, g_cph;
static void can_suelta(void) { for (int i = 0; i < g_ca.np; i++) if (g_ca.p[i].c) kfree(g_ca.p[i].c); memset(&g_ca, 0, sizeof g_ca); }
static int nota_lee(const char **ps) { const char *p = *ps; static const int8_t S[7] = { 9, 11, 0, 2, 4, 5, 7 }; int c = *p | 32; if (c < 'a' || c > 'g') return -1; int n = S[c - 'a']; p++; if (*p == '#' || *p == '+') { n++; p++; } else if (*p == '-') p++; if (!cifra(*p) || *p > '7') return -1; n += (*p++ - '0') * 12; if (n > 95) return -1; *ps = p; return n; }
static void nota_txt(char *o, uint32_t cap, int n) { static const char *const N_[] = { "c-", "c#", "d-", "d#", "e-", "f-", "f#", "g-", "g#", "a-", "a#", "b-" }; cat(o, N_[n % 12], cap); num(o, cap, n / 12); }
static struct can *can_lee(const char *nom)
{
    char r[96]; ruta_de(r, sizeof r, "sonido", nom); struct fich *f = fi(r); if (!f) return 0; ins_lee();
    if (g_ca.ver == f->ver && igual(g_ca.n, nom)) return g_ca.nc ? &g_ca : 0;
    can_suelta(); struct can *c = &g_ca; cpy(c->n, nom, sizeof c->n); c->ver = f->ver; c->tempo = 600; int fila = 0; struct pat *p = 0; char ord[1200]; ord[0] = 0; dt_de((const char *)f->d, "titulo", c->tit, sizeof c->tit);
    for (const char *t = (const char *)f->d; *t; ) {
        char b[700]; uint32_t k = 0; while (*t && *t != '\n') { if (*t != '\r' && k + 1 < sizeof b) b[k++] = *t; t++; } if (*t) t++; b[k] = 0; const char *z = salta(b); char q[64]; if (!*z || *z == '#') continue;
        if (p && fila < p->filas) {
            for (int i = 0; i < c->nc; i++) { if (!palabra_(&z, q, sizeof q)) break; struct cel *e = &p->c[fila * c->nc + i]; const char *y = q; if (*y == '.' || *y == '-') continue; if (*y == '=') { e->que = 97; continue; }
                if (c->k[i].cl == 2) { char w[40]; uint32_t j = 0; while (*y && *y != '/' && j + 1 < sizeof w) w[j++] = *y++; w[j] = 0; int v = ins_de(w, 2); if (v < 0) continue; e->que = (uint8_t)(ins_num(v) + 1); } else { int n = nota_lee(&y); if (n < 0) continue; e->que = (uint8_t)(n + 1); }
                while (*y) { if (*y == '/') { y++; int v; if (!entero(&y, &v)) break; e->vol = (uint8_t)((v < 0 ? 0 : v > 15 ? 15 : v) + 1); } else if (*y == '@') { int v = ins_de(y + 1, c->k[i].cl); if (v >= 0) e->ins = (uint8_t)(v + 1); break; } else break; } }
            fila++; continue;
        }
        palabra_(&z, q, sizeof q); uint32_t L = sl(q); if (L && q[L - 1] == ':') q[L - 1] = 0; z = salta(z); if (*z == ':') z = salta(z + 1);
        if (igual(q, "tempo")) { if (!centesimas(z, &c->tempo)) c->tempo = 600; if (c->tempo < 100) c->tempo = 100; if (c->tempo > 6000) c->tempo = 6000; } else if (igual(q, "orden")) cpy(ord, z, sizeof ord); else if (igual(q, "vuelve")) { if (*z == 'n') c->vuelve = -1; else { (void)entero(&z, &c->vuelve); if (c->vuelve > 0) c->vuelve--; } }
        else if (igual(q, "canal") && c->nc < 13 && !c->np) { char w[40]; palabra_(&z, w, sizeof w); int cl = igual(w, "fm") ? 0 : igual(w, "ssg") ? 1 : 2; c->k[c->nc].cl = cl; c->k[c->nc].vol = 12; c->k[c->nc].lados = 3; c->k[c->nc].ins = -1; if (cl < 2) { palabra_(&z, w, sizeof w); c->k[c->nc].ins = ins_de(w, cl); } while (palabra_(&z, w, sizeof w)) { if (igual(w, "vol")) (void)entero(&z, &c->k[c->nc].vol); else if (igual(w, "izquierda")) c->k[c->nc].lados = 2; else if (igual(w, "derecha")) c->k[c->nc].lados = 1; } if (c->k[c->nc].vol < 0) c->k[c->nc].vol = 0; if (c->k[c->nc].vol > 15) c->k[c->nc].vol = 15; c->nc++; }
        else if (igual(q, "patron") && c->nc && c->np < 64) { p = &c->p[c->np]; char w[40]; palabra_(&z, w, sizeof w); w[7] = 0; cpy(p->n, w, sizeof p->n); p->filas = 32; int v; if (entero(&z, &v) && v >= 1 && v <= 256) p->filas = v; p->c = (struct cel *)kmalloc((uint32_t)(p->filas * c->nc) * (uint32_t)sizeof *p->c); if (!p->c) { p = 0; break; } memset(p->c, 0, (uint32_t)(p->filas * c->nc) * (uint32_t)sizeof *p->c); c->np++; fila = 0; }
    }
    const char *z = ord; char q[16]; while (c->no < 256 && palabra_(&z, q, sizeof q)) for (int i = 0; i < c->np; i++) if (igual(c->p[i].n, q)) { c->o[c->no++] = (uint8_t)i; break; }
    if (!c->no) for (int i = 0; i < c->np; i++) c->o[c->no++] = (uint8_t)i;
    if (!c->np) { can_suelta(); return 0; }
    return c->nc ? c : 0;
}
static void can_tempo(char *o, uint32_t cap, int c, const char *coma) { o[0] = 0; num(o, cap, c / 100); if (c % 100) { cat(o, coma, cap); num(o, cap, c / 10 % 10); if (c % 10) num(o, cap, c % 10); } }   /* SOMA_1431_NEOGEO_MIDI: lo que dura una fila, con decimales */
static void can_escribe(uint32_t etq)
{
    struct can *c = &g_ca; char r[96]; ruta_de(r, sizeof r, "sonido", c->n); struct fich *f = fi(r); if (!f || !c->nc) return;
    uint32_t cap = 4096 + (uint32_t)c->no * 9; for (int i = 0; i < c->np; i++) cap += 40u + (uint32_t)(c->p[i].filas * c->nc) * 40u; char *o = (char *)kmalloc(cap); if (!o) return; uint32_t k = 0;
    #define S(t) t_mas(o, &k, cap, t, sl(t))
    for (const char *p = (const char *)f->d; *p == '#'; ) { const char *e = p; while (*e && *e != '\n') e++; if (*e) e++; t_mas(o, &k, cap, p, (uint32_t)(e - p)); p = e; }   /* lo que haya escrito arriba del todo */
    if (c->tit[0]) { S("titulo: "); S(c->tit); S("\n"); } { static const char *const G[] = { "grabacion", "hz", "volumen" }; char v[96]; for (int i = 0; i < 3; i++) if (dt(r, G[i], v, sizeof v) && v[0]) { S(G[i]); S(": "); S(v); S("\n"); } }   /* SOMA_1441_NEOGEO_GRABA */ S("tempo: "); { char te[16]; can_tempo(te, sizeof te, c->tempo, "."); S(te); } S("\norden:"); for (int i = 0; i < c->no; i++) { S(" "); S(c->p[c->o[i]].n); } S("\n"); if (c->vuelve < 0) S("vuelve: no\n"); else if (c->vuelve) { S("vuelve: "); t_num(o, &k, cap, c->vuelve + 1); S("\n"); } S("\n");
    int an[13]; for (int i = 0; i < c->nc; i++) { an[i] = 5; S("canal "); S(CLASES[c->k[i].cl]); if (c->k[i].cl < 2) { S(" "); S(c->k[i].ins >= 0 && c->k[i].ins < g_nin ? g_in[c->k[i].ins].n : "falta"); } S(" vol "); t_num(o, &k, cap, c->k[i].vol); if (c->k[i].lados != 3) S(c->k[i].lados == 2 ? " izquierda" : " derecha"); S("\n"); }
    for (int q = 0; q < c->np; q++) {
        S("\npatron "); S(c->p[q].n); S(" "); t_num(o, &k, cap, c->p[q].filas); S("\n");
        for (int pasa = 0; pasa < 2; pasa++) for (int y = 0; y < c->p[q].filas; y++) { for (int i = 0; i < c->nc; i++) {
            struct cel *e = &c->p[q].c[y * c->nc + i]; char w[90]; w[0] = 0; if (!e->que) cat(w, "...", sizeof w); else if (e->que == 97) cat(w, "===", sizeof w); else { if (c->k[i].cl == 2) { int v = ins_k(2, e->que - 1); cat(w, v >= 0 ? g_in[v].n : "...", sizeof w); } else nota_txt(w, sizeof w, e->que - 1); if (e->vol) { cat(w, "/", sizeof w); num(w, sizeof w, e->vol - 1); } if (e->ins && e->ins <= g_nin && c->k[i].cl < 2) { cat(w, "@", sizeof w); cat(w, g_in[e->ins - 1].n, sizeof w); } }
            if (!pasa) { if ((int)sl(w) > an[i]) an[i] = (int)sl(w); continue; } S(w); if (i + 1 < c->nc) for (int s = (int)sl(w); s < an[i] + 1; s++) S(" "); } if (pasa) S("\n"); }
    }
    #undef S
    o[k] = 0; fi_pon(r, (uint8_t *)o, k, etq); f = fi(r); if (f) c->ver = f->ver;
}
static struct pat *can_pat(void) { if (g_cord >= g_ca.no) g_cord = g_ca.no - 1; if (g_cord < 0) g_cord = 0; return g_ca.no ? &g_ca.p[g_ca.o[g_cord]] : 0; }
/* por donde va lo que suena: el sitio del orden y la fila */
static int can_donde(int *ord, int *fila)
{
    if (!g_toca || !g_sala || !g_can_c0 || !igual(g_ca.n, g_can_n) || !g_ca.no) return 0;
    int f = (int)((g_j.cuadro - g_can_c0) * 100u / (uint32_t)g_ca.tempo), o = g_can_de < g_ca.no ? g_can_de : 0; for (int v = 0; v < 4000; v++) { int n = g_ca.p[g_ca.o[o]].filas; if (f < n) { *ord = o; *fila = f; return 1; } f -= n; if (++o >= g_ca.no) { if (g_ca.vuelve < 0) return 0; o = g_ca.vuelve < g_ca.no ? g_ca.vuelve : 0; } } return 0;
}
static void can_mete(int que)                                             /* una nota en el cursor, y a la fila siguiente */
{
    struct pat *p = can_pat(); if (!p || g_ccol >= g_ca.nc) return;
    struct cel *e = &p->c[g_cfil * g_ca.nc + g_ccol]; e->que = (uint8_t)que; if (!que) { e->vol = e->ins = 0; } can_escribe(0); int cl = g_ca.k[g_ccol].cl; if (que && que < 97) son_nota(cl, cl == 2 ? que - 1 : g_ca.k[g_ccol].ins >= 0 ? ins_num(g_ca.k[g_ccol].ins) : 0, que - 1, g_ca.k[g_ccol].vol, 20);
    if (g_cfil + 1 < p->filas) g_cfil++;
}
/* las teclas, como un piano: la fila de abajo es una octava y la de arriba, la siguiente */
static int piano(int c) { static const char A[] = "zsxdcvgbhnjm", B[] = "q2w3er5t6y7u"; c |= c >= 'A' && c <= 'Z' ? 32 : 0; for (int i = 0; i < 12; i++) { if (c == A[i]) return i; if (c == B[i]) return i + 12; } return -1; }
static struct rc g_rgrid, g_rpiano; static int g_cfh = 20, g_cvis; static int g_cw_[13], g_cvx[13], g_cvw;
static void sel_zona(int *a, int *b) { *a = g_csel < 0 ? g_cfil : g_csel < g_cfil ? g_csel : g_cfil; *b = g_csel < 0 ? g_cfil : g_csel < g_cfil ? g_cfil : g_csel; }

static void pinta_piano(int x, int y, int w, int h, int cl)
{
    g_rpiano.x = x; g_rpiano.y = y; g_rpiano.w = w; g_rpiano.h = h;
    if (cl == 2) { int xx = x, yy = y; for (int i = 0, k = 0; i < g_nin; i++) if (g_in[i].cl == 2) { int q = tw(g_in[i].n, 13, 0) + 26; if (xx + q > x + w) { xx = x; yy += 36; if (yy + 30 > y + h) break; } (void)boton(xx, yy, q, 30, 0, g_in[i].n, 0, A_TECLA, k, "Ponerla en el cursor y o\303\255rla"); xx += q + 6; k++; } return; }
    int oct = 3, nb = oct * 7, bw = w / nb; if (bw > 34) bw = 34; static const uint8_t BL[] = { 0, 2, 4, 5, 7, 9, 11 }; for (int i = 0; i < nb; i++) { int n = (g_coct - 1 + i / 7) * 12 + BL[i % 7]; if (n > 95) break; rr(x + i * bw, y, bw - 2, h, 4, bajo(A_TECLA, n) ? K_ACC : 0x00D9DEE8u); if (i % 7 == 0) { char t[6] = "do "; if (bw < 28) t[0] = 0; num(t, sizeof t, n / 12); txcen(x + i * bw, y + h - 20, bw - 2, 18, t, 10, 0x00505A6Cu, 0); } zona(x + i * bw, y, bw - 2, h, A_TECLA, n); }
    for (int i = 0; i < nb; i++) { int k = i % 7; if (k == 2 || k == 6) continue; int n = (g_coct - 1 + i / 7) * 12 + BL[k] + 1; if (n > 95) break; rr(x + (i + 1) * bw - bw / 3, y, bw * 2 / 3, h * 6 / 10, 3, bajo(A_TECLA, n) ? K_ACC : 0x00202634u); zona(x + (i + 1) * bw - bw / 3, y, bw * 2 / 3, h * 6 / 10, A_TECLA, n); }
}
static void transporte(int *x, int y, int suena) { *x += boton(*x, y, 0, 32, suena ? I_CIERRA : I_PLAY, suena ? "Parar" : "Tocar", suena ? 1 : 2, A_SONID, suena ? 1 : 0, suena ? "Parar (Espacio)" : "Tocarla desde el principio (Espacio)") + 6; }
static int gra_de(const char *cancion, char *o, uint32_t cap); static void pinta_graba(int x, int y, int w, int h, const char *ruta); static void pinta_forma(int x, int y, int w, int h, const char *ruta, int hz); static void gra_ocupa(char *o, uint32_t cap, int hz);
static void pinta_cancion(int x, int y, int w, int h)
{
    struct can *c = can_lee(g_sel.n); char gr[96]; if (!c && gra_de(g_sel.n, gr, sizeof gr)) { pinta_graba(x, y, w, h, gr); return; }
    if (!c) { txcen(x, y, w, h, "Esta canci\303\263n no tiene canales o patrones: m\303\255rala en Texto", 15, K_ERR, 0); return; }
    struct pat *p = can_pat(); int xx = x, by = y, po = -1, pf = -1, su = can_donde(&po, &pf); if (su && !g_cval) { g_cord = po; p = can_pat(); g_cfil = pf < p->filas ? pf : 0; }
    if (g_cfil >= p->filas) g_cfil = p->filas - 1;
    if (g_ccol >= c->nc) g_ccol = c->nc - 1;
    transporte(&xx, by, g_toca && igual(g_can_n, c->n)); xx += boton(xx, by, 0, 32, 0, "Desde aqu\303\255", 0, A_SONID, 2, "Tocarla empezando por el patr\303\263n que se ve") + 6; xx += boton(xx, by, 32, 32, I_OJO, 0, !g_cval, A_SONID, 3, "Seguir con la vista lo que suena") + 10;
    { char t[24] = "Ritmo ", te[16]; can_tempo(te, sizeof te, c->tempo, ","); cat(t, te, sizeof t); xx += boton(xx, by, 28, 32, 0, "-", 0, A_CTEMPO, 1, "M\303\241s deprisa: cada fila dura menos") + 2; int q = tw(t, 13, 0) + 12; tx(xx + 6, by, 32, t, 13, K_TXT, 0); xx += q; xx += boton(xx, by, 28, 32, 0, "+", 0, A_CTEMPO, -1, "M\303\241s despacio: cada fila dura m\303\241s") + 10; }
    { char t[24] = "Octava "; num(t, sizeof t, g_coct); xx += boton(xx, by, 28, 32, 0, "-", 0, A_COCT, -1, "Una octava menos") + 2; int q = tw(t, 13, 0) + 12; tx(xx + 6, by, 32, t, 13, K_TXT, 0); xx += q; xx += boton(xx, by, 28, 32, 0, "+", 0, A_COCT, 1, "Una octava m\303\241s") + 10; }
    if (xx + 238 < x + w) (void)boton(x + w - 246, by, 70, 32, I_MAS, "WAV", 0, A_SONID, 5, "Una m\303\272sica ya grabada, de un archivo WAV. Se a\303\261ade a las que hay");
    if (xx + 162 < x + w) (void)boton(x + w - 170, by, 74, 32, I_MAS, "MIDI", 0, A_SONID, 4, "Traer una canci\303\263n de un archivo MIDI. Se a\303\261ade a las que hay");
    if (xx + 82 < x + w) (void)boton(x + w - 90, by, 90, 32, I_MAS, "Canal", c->nc < 13 ? 0 : -1, A_CCANAL, 100, "A\303\261adir un canal");
    /* el orden */
    int oy = y + 40; xx = x; tx(xx, oy, 28, "Orden", 12, K_DIM, 0); xx += 48; int ini = g_cord > 14 ? g_cord - 14 : 0; for (int i = ini; i < c->no && xx < x + w - 260; i++) { int q = tw(c->p[c->o[i]].n, 13, WF_BOLD) + 20, on = i == g_cord; rr(xx, oy, q, 28, 6, on ? K_ACC : su && i == po ? 0x001D4E63u : bajo(A_CORD, i) ? K_CAJA2 : K_CAJA); txcen(xx, oy, q, 28, c->p[c->o[i]].n, 13, on ? 0x00141414u : K_TXT, on ? WF_BOLD : 0); if (i == c->vuelve && c->vuelve > 0) rect(xx, oy + 28, q, 2, K_AZUL); zona(xx, oy, q, 28, A_CORD, i); xx += q + 4; }
    xx = x + w - 266; xx += boton(xx, oy, 28, 28, I_MAS, 0, 0, A_CPAT, 0, "Otra vez este patr\303\263n, detr\303\241s") + 4; xx += boton(xx, oy, 28, 28, I_BORRA, 0, c->no > 1 ? 0 : -1, A_CPAT, 1, "Quitar este sitio del orden") + 4; xx += boton(xx, oy, 0, 28, 0, "Nuevo", 0, A_CPAT, 2, "Un patr\303\263n en blanco, detr\303\241s de este") + 4; xx += boton(xx, oy, 0, 28, 0, "Copia", 0, A_CPAT, 3, "Un patr\303\263n igual, para cambiarle algo") + 4; { char t[24]; t[0] = 0; num(t, sizeof t, p->filas); cat(t, " filas", sizeof t); (void)boton(xx, oy, x + w - xx, 28, 0, t, 0, A_CPAT, 4, "Lo largo que es este patr\303\263n"); }
    /* las cabeceras de los canales */
    int gy = oy + 36, num_w = 34, ph = h > 460 ? 74 : 0, gh = h - (gy - y) - 66 - (ph ? ph + 8 : 0), cw = (w - num_w - 10) / c->nc; if (cw > 150) cw = 150;
    if (cw < 54) cw = 54;
    for (int i = 0; i < c->nc; i++) {
        int cx = x + num_w + i * cw, mu = g_can_mudos >> i & 1, on = i == g_ccol; if (cx + 30 > x + w) break; rr(cx + 1, gy, cw - 2, 62, 6, on ? K_CAJA2 : K_CAJA); rect(cx + 1, gy, cw - 2, 3, CLASES_K[c->k[i].cl]); const char *no = c->k[i].cl == 2 ? "Voces" : c->k[i].ins >= 0 && c->k[i].ins < g_nin ? g_in[c->k[i].ins].n : "falta"; txc(cx + 7, gy + 4, cw - 26, 20, no, 12, mu ? K_DIM : K_TXT, WF_BOLD); if (c->k[i].cl < 2) { zona(cx, gy, cw - 20, 24, A_CINS, i); if (bajo(A_CINS, i)) g_ayuda = "Cambiar de instrumento"; }
        ico(cx + cw - 20, gy + 7, 13, I_ABAJO, K_DIM); zona(cx + cw - 22, gy, 22, 24, A_CCANAL, i); if (bajo(A_CCANAL, i)) g_ayuda = "Lados, quitarlo...";
        int bw = cw - 14 - 26, q = c->k[i].vol * bw / 15; rr(cx + 7, gy + 34, bw, 5, 2, 0x00101826u); rr(cx + 7, gy + 34, q < 3 ? 3 : q, 5, 2, CLASES_K[c->k[i].cl]); rr(cx + 7 + q - 5, gy + 31, 11, 11, 5, CLASES_K[c->k[i].cl]); zona(cx + 3, gy + 26, bw + 8, 20, A_CVOL, i); if (bajo(A_CVOL, i)) g_ayuda = "El volumen de este canal"; g_cvx[i] = cx + 7; g_cvw = bw;
        rr(cx + cw - 25, gy + 28, 20, 18, 4, mu ? K_ERR : 0x00101826u); txcen(cx + cw - 25, gy + 28, 20, 18, "M", 11, mu ? 0x00FFFFFFu : K_DIM, WF_BOLD); zona(cx + cw - 25, gy + 26, 22, 22, A_CMUDO, i); if (bajo(A_CMUDO, i)) g_ayuda = "Callar este canal al probar (en el juego suena)";
        txc(cx + 7, gy + 44, cw - 12, 16, c->k[i].lados == 3 ? CLASES_N[c->k[i].cl] : c->k[i].lados == 2 ? "izquierda" : "derecha", 10, K_DIM, 0); g_cw_[i] = cw;
    }
    gy += 66; g_rgrid.x = x; g_rgrid.y = gy; g_rgrid.w = num_w + cw * c->nc; if (g_rgrid.w > w) g_rgrid.w = w;
    g_rgrid.h = gh; g_cvis = gh / g_cfh; rr(x, gy, w, gh, 6, 0x000B101Au); if (g_cfil < g_cdesp + 3) g_cdesp = g_cfil - 3;
    if (g_cfil > g_cdesp + g_cvis - 4) g_cdesp = g_cfil - g_cvis + 4;
    if (g_cdesp > p->filas - g_cvis) g_cdesp = p->filas - g_cvis;
    if (g_cdesp < 0) g_cdesp = 0;
    int sa, sb; sel_zona(&sa, &sb); corta(x, gy, w, gh);
    for (int f = g_cdesp; f < p->filas && f <= g_cdesp + g_cvis; f++) {
        int fy = gy + (f - g_cdesp) * g_cfh; if (!(f & 3)) rect(x, fy, g_rgrid.w, g_cfh, f & 15 ? 0x00111827u : 0x0018213Au); if (su && g_cord == po && f == pf) rect(x, fy, g_rgrid.w, g_cfh, 0x001D4E63u); if (g_csel >= 0 && f >= sa && f <= sb) rect(x + num_w + g_ccol * cw, fy, cw - 2, g_cfh, 0x003A3420u); if (f == g_cfil) { fb_fill_rect_alpha(x, fy, g_rgrid.w, g_cfh, 0x18FFFFFFu); borde(x + num_w + g_ccol * cw, fy, cw - 2, g_cfh, 3, K_ACC); }
        char t[60]; t[0] = 0; num(t, sizeof t, f + 1); tx(x + 28 - tw(t, 11, 0), fy, g_cfh, t, 11, su && f == pf ? K_TXT : f & 3 ? 0x00606E88u : K_DIM, 0);
        for (int i = 0; i < c->nc; i++) { struct cel *e = &p->c[f * c->nc + i]; int cx = x + num_w + i * cw + 7; if (cx > x + w) break; uint32_t k = g_can_mudos >> i & 1 ? 0x00465268u : CLASES_K[c->k[i].cl]; if (!e->que) { tx(cx, fy, g_cfh, "\302\267 \302\267 \302\267", 11, 0x002C374Bu, 0); continue; } if (e->que == 97) { rect(cx, fy + g_cfh / 2 - 1, 26, 2, K_DIM); continue; } t[0] = 0; if (c->k[i].cl == 2) { int v = ins_k(2, e->que - 1); cat(t, v >= 0 ? g_in[v].n : "?", sizeof t); } else { nota_txt(t, sizeof t, e->que - 1); if (t[0] >= 'a') t[0] = (char)(t[0] - 32); } int a = tw(t, 12, WF_BOLD); if (a > cw - 12) a = cw - 12; txc(cx, fy, cw - 10, g_cfh, t, 12, k, WF_BOLD); if (e->vol && a + 24 < cw) { t[0] = 0; num(t, sizeof t, e->vol - 1); tx(cx + a + 6, fy, g_cfh, t, 10, K_DIM, 0); } if (e->ins && e->ins <= g_nin && a + 60 < cw) txc(cx + a + 24, fy, cw - a - 34, g_cfh, g_in[e->ins - 1].n, 10, K_AZUL, 0); }
    }
    corta_no(); if (ph) { pinta_piano(x, y + h - ph, w - 210, ph, c->k[g_ccol].cl); (void)parrafo(x + w - 200, y + h - ph, 200, 17, c->k[g_ccol].cl == 2 ? "Pulsa una voz para ponerla en el cursor. Supr borra." : "Las letras tocan: Z S X D C... una octava, Q 2 W 3 E... la siguiente. 1 calla, Supr borra, + y - el volumen.", 11, K_DIM, 4); }
}

/* ---------------------------------------------------------------- los efectos */
struct efe { char n[32]; char wav[64]; int hz; /* si es una grabacion */ int cl, ins, vol, desl, canal, a, b, nn; struct { int nota, dura; } p[40]; };   /* nota: -1, silencio */
static struct efe g_ef[96]; static int g_nef, g_esel, g_enota = -1, g_edesp; static uint32_t g_ef_ver; static struct rc g_rroll; static int g_eesc = 100, g_etraz, g_ex0, g_ev0, g_lmin = 24;
static void efe_lee(void)
{
    struct fich *f = fi("sonido/efectos.txt"); ins_lee(); if (!f) { g_nef = 0; g_ef_ver = 0; return; } uint32_t v0 = f->ver * 31u + g_in_ver; if (v0 == g_ef_ver) return; g_ef_ver = v0; g_nef = 0; const char *t = (const char *)f->d;
    for (const char *p = t; *p; ) {
        const char *s = salta(p), *e = p; while (*e && *e != '\n') e++;
        const char *sig = *e ? e + 1 : e; if (*s == '#' || s >= e || g_nef >= 96) { p = sig; continue; }
        struct efe *q = &g_ef[g_nef]; memset(q, 0, sizeof *q); const char *z = s; uint32_t k = 0; while (*z && *z != ':' && *z != ' ' && z < e) { if (k < 31) q->n[k++] = *z; z++; } q->n[k] = 0; z = salta(z); if (*z != ':') { p = sig; continue; } z++; q->a = (int)(p - t); q->b = (int)(sig - t); q->vol = 15; q->canal = 0; char w[40]; palabra_(&z, w, sizeof w); q->cl = igual(w, "fm") ? 0 : igual(w, "ssg") ? 1 : igual(w, "grabacion") ? 3 : 2; if (q->cl == 3) { palabra_(&z, q->wav, sizeof q->wav); q->hz = 22050; q->ins = -1; } else { palabra_(&z, w, sizeof w); q->ins = ins_de(w, q->cl); }
        while (z < e && palabra_(&z, w, sizeof w)) { if (igual(w, "vol")) (void)entero(&z, &q->vol); else if (igual(w, "hz")) (void)entero(&z, &q->hz); else if (igual(w, "canal")) (void)entero(&z, &q->canal); else if (igual(w, "desliza")) (void)entero(&z, &q->desl); else { const char *y = w; int n = -1, u = 8; if (w[0] == 'r' && (w[1] == '*' || !w[1])) y = w + 1; else { n = nota_lee(&y); if (n < 0) continue; } if (*y == '*') { y++; (void)entero(&y, &u); } if (q->nn < 40) { q->p[q->nn].nota = n; q->p[q->nn++].dura = u < 1 ? 1 : u > 2000 ? 2000 : u; } } }
        if (q->vol < 0) q->vol = 0;
        if (q->vol > 15) q->vol = 15;
        if (q->desl < -127) q->desl = -127;
        if (q->desl > 127) q->desl = 127;
        g_nef++; p = sig;
    }
}
static void efe_pon(int i, const struct efe *q)
{
    efe_lee(); struct fich *f = fi("sonido/efectos.txt"); if (!f || i >= g_nef) return;
    char t[700]; t[0] = 0; if (q) { cat(t, q->n, sizeof t); cat(t, ": ", sizeof t); cat(t, CLASES[q->cl], sizeof t); cat(t, " ", sizeof t); cat(t, q->cl == 3 ? q->wav : q->ins >= 0 && q->ins < g_nin ? g_in[q->ins].n : "falta", sizeof t); if (q->cl == 3) { cat(t, " hz ", sizeof t); num(t, sizeof t, q->hz); } cat(t, " vol ", sizeof t); num(t, sizeof t, q->vol); if (q->canal) { cat(t, " canal ", sizeof t); num(t, sizeof t, q->canal); } if (q->desl && q->cl < 2) { cat(t, " desliza ", sizeof t); num(t, sizeof t, q->desl); } for (int k = 0; k < q->nn && q->cl < 2; k++) { cat(t, " ", sizeof t); if (q->p[k].nota < 0) cat(t, "r", sizeof t); else { char w[8]; w[0] = 0; nota_txt(w, sizeof w, q->p[k].nota); char z[8]; uint32_t j = 0; for (const char *y = w; *y; y++) if (*y != '-') z[j++] = *y; z[j] = 0; cat(t, z, sizeof t); } cat(t, "*", sizeof t); num(t, sizeof t, q->p[k].dura); } cat(t, "\n", sizeof t); }
    uint32_t n = f->n, a = i >= 0 ? (uint32_t)g_ef[i].a : n, b = i >= 0 ? (uint32_t)g_ef[i].b : n, L = sl(t); uint8_t *d = (uint8_t *)kmalloc(n - (b - a) + L + 3); if (!d) return; uint32_t k = a; memcpy(d, f->d, a); if (i < 0 && k && d[k - 1] != '\n') d[k++] = '\n'; memcpy(d + k, t, L); k += L; memcpy(d + k, f->d + b, n - b); k += n - b; d[k] = 0; fi_pon("sonido/efectos.txt", d, k, g_junta ? 0xEF0u : 0); efe_lee(); lee_efectos();
}
static uint32_t g_dado = 1; static int dado(int n) { g_dado = g_dado * 1103515245u + 12345u + (uint32_t)ahora(); return (int)((g_dado >> 9) % (uint32_t)n); }
static int ins_alguno(int cl, const char *n) { int i = ins_de(n, cl); if (i >= 0) return i; for (i = 0; i < g_nin; i++) if (g_in[i].cl == cl) return i; return -1; }
static void efe_sorpresa(int que)                                         /* uno al azar de cada clase */
{
    if (g_esel >= g_nef) return;
    struct efe q = g_ef[g_esel]; q.nn = 0; q.desl = 0; q.canal = 0; q.vol = 13 + dado(3); q.cl = 1; int b;
#define NO(a, d_) do { if (q.nn < 40) { q.p[q.nn].nota = (a) > 95 ? 95 : (a) < 24 ? 24 : (a); q.p[q.nn++].dura = d_; } } while (0)
    switch (que) {
    case 0: q.ins = ins_alguno(1, "largo"); q.desl = 4 + dado(8); NO(40 + dado(16), 8 + dado(8)); break;                         /* salto */
    case 1: q.cl = dado(2); q.ins = ins_alguno(q.cl, q.cl ? "pulso" : "campana"); b = 60 + dado(16); NO(b, 3 + dado(3)); NO(b + (dado(2) ? 5 : 7), 12 + dado(8)); break;   /* moneda */
    case 2: q.ins = ins_alguno(1, dado(2) ? "soplido" : "golpe"); q.desl = -(4 + dado(16)); NO(50 + dado(24), 8 + dado(8)); break;   /* disparo */
    case 3: q.ins = ins_alguno(1, "golpe"); q.desl = -(2 + dado(6)); NO(28 + dado(10), 14 + dado(10)); NO(26, 20 + dado(16)); break;       /* explosion */
    case 4: q.ins = ins_alguno(1, "temblor"); q.desl = -(6 + dado(10)); NO(52 + dado(12), 10 + dado(14)); break;                    /* herido */
    default: q.cl = 0; q.ins = ins_alguno(0, dado(2) ? "campana" : "metal"); b = 48 + dado(12); { static const uint8_t A_[3][4] = { { 0, 4, 7, 12 }, { 0, 3, 7, 12 }, { 0, 5, 9, 12 } }; const uint8_t *a = A_[dado(3)]; for (int i = 0; i < 4; i++) NO(b + a[i], i == 3 ? 24 : 4 + dado(3)); } break;   /* premio */
    }
#undef NO
    if (q.ins < 0) return;
    efe_pon(g_esel, &q); efecto_toca(g_esel);
}
static void deslizador(int x, int y, int w, const char *n, int v, int min, int max, int k, const char *ay)
{
    int s = bajo(A_EVAL, k); rr(x, y, w, 44, 8, s ? K_CAJA2 : K_CAJA); txc(x + 10, y + 2, w - 50, 20, n, 11, K_DIM, 0); char t[12]; t[0] = 0; num(t, sizeof t, v); tx(x + w - 10 - tw(t, 12, WF_BOLD), y + 2, 20, t, 12, K_TXT, WF_BOLD); int bw = w - 20, q = (v - min) * bw / (max - min); rr(x + 10, y + 29, bw, 5, 2, 0x00101826u); rr(x + 10, y + 29, q < 4 ? 4 : q, 5, 2, K_ACC); rr(x + 10 + q - 6, y + 25, 12, 12, 6, K_ACC); zona(x, y, w, 44, A_EVAL, k); if (s) g_ayuda = ay; if (k < 64) { g_ed[k].x = x + 10; g_ed[k].w = bw; g_ed[k].min = min; g_ed[k].max = max; }
}
static void pinta_efectos(int x, int y, int w, int h)
{
    efe_lee(); if (g_esel >= g_nef) g_esel = g_nef - 1;
    if (g_esel < 0) g_esel = 0;
    int lw = 190; rr(x, y, lw, h, 10, K_PANEL); (void)boton(x + 8, y + 8, lw - 16, 30, I_MAS, "Efecto nuevo", 0, A_EOP, 0, "A\303\261adir un efecto"); int ly = y + 46, lh = h - 54; corta(x, ly, lw, lh); if (g_edesp > g_nef * 32 - lh) g_edesp = g_nef * 32 - lh;
    if (g_edesp < 0) g_edesp = 0;
    for (int i = 0; i < g_nef; i++) { int b = ly + i * 32 - g_edesp; if (b < ly - 32 || b > ly + lh) continue; if (i == g_esel || bajo(A_ESEL, i)) rr(x + 6, b, lw - 12, 30, 7, i == g_esel ? K_CAJA2 : K_CAJA); rr(x + 14, b + 10, 10, 10, 3, CLASES_K[g_ef[i].cl]); txc(x + 32, b, lw - 70, 30, g_ef[i].n, 13, i == g_esel ? K_TXT : 0x00C3CBDAu, i == g_esel ? WF_BOLD : 0); zona(x + 6, b, lw - 44, 30, A_ESEL, i); ico(x + lw - 32, b + 6, 18, I_PLAY, bajo(A_ETOCA, i) ? K_ACC : K_DIM); zona(x + lw - 38, b, 30, 30, A_ETOCA, i); if (bajo(A_ETOCA, i)) g_ayuda = "O\303\255rlo"; } corta_no();
    if (!g_nef) return;
    struct efe *q = &g_ef[g_esel]; int rx = x + lw + 14, rw = w - lw - 14, xx = rx; txc(rx, y, rw - 330, 32, q->n, 17, K_TXT, WF_BOLD); xx = rx + rw - 320; xx += boton(xx, y, 0, 32, I_PLAY, "O\303\255rlo", 2, A_ETOCA, g_esel, "Espacio") + 6; xx += boton(xx, y, 0, 32, 0, "Cambiar nombre", 0, A_EOP, 1, 0) + 6; xx += boton(xx, y, 32, 32, I_COPIA, 0, 0, A_EOP, 2, "Otro igual") + 6; (void)boton(xx, y, 32, 32, I_BORRA, 0, 0, A_EOP, 3, "Quitarlo");
    int yy = y + 44; xx = rx; tx(xx, yy, 28, "Suena con", 12, K_DIM, 0); xx += 76; for (int i = 0; i < 4; i++) xx += boton(xx, yy, 0, 28, 0, CLASES_N[i], q->cl == i, A_ECLASE, i, i == 0 ? "Un instrumento FM: campanas, metales, bajos" : i == 1 ? "El sonido sencillo, con o sin ruido" : i == 2 ? "Una de las voces cortas de Instrumentos: varias a la vez" : "Un WAV de lo que quieras: alguien que habla, una fanfarria. Solo una a la vez") + 5; xx += 8;
    { char tz[24]; tz[0] = 0; if (q->cl == 3) { num(tz, sizeof tz, q->hz); cat(tz, " Hz", sizeof tz); } (void)boton(xx, yy, q->cl == 3 ? 110 : 170, 28, I_ABAJO, q->cl == 3 ? tz : q->ins >= 0 && q->ins < g_nin ? g_in[q->ins].n : "falta", 0, A_EINS, 0, q->cl == 3 ? "La calidad: con m\303\241s, ocupa m\303\241s" : "Cu\303\241l"); if (q->cl == 3) (void)boton(xx + 116, yy, 0, 28, I_MAS, "Otro WAV", 0, A_SONID, 7, "Cambiar la grabaci\303\263n por otra"); }
    yy += 38;
    int cw = (rw - 16) / 3; if (cw > 240) cw = 240; deslizador(rx, yy, cw, "Volumen", q->vol, 0, 15, 0, "Lo fuerte que suena"); if (q->cl < 2) deslizador(rx + cw + 8, yy, cw, "Desliza la nota", q->desl, -60, 60, 1, "Sube (o baja, si es negativo) mientras suena"); yy += 54;
    if (q->cl == 3) { int fh = y + h - yy - 60; if (fh > 220) fh = 220; if (fh > 50) { pinta_forma(rx, yy, rw, fh, q->wav, q->hz); char t[200]; t[0] = 0; gra_ocupa(t, sizeof t, q->hz); (void)parrafo(rx, yy + fh + 10, rw, 20, t, 13, K_DIM, 2); } return; }
    if (q->cl == 2) { (void)parrafo(rx, yy, rw, 20, "Una voz suena entera, tal como est\303\241 grabada. Las voces se traen en Instrumentos.", 13, K_DIM, 2); return; }
    tx(rx, yy, 26, "Sorpr\303\251ndeme:", 12, K_DIM, 0); xx = rx + 98; static const char *const SO[] = { "Salto", "Moneda", "Disparo", "Explosi\303\263n", "Golpe", "Premio" }; for (int i = 0; i < 6 && xx + 60 < rx + rw; i++) xx += boton(xx, yy, 0, 26, 0, SO[i], 0, A_ESOR, i, "Hace uno al azar. Pulsa hasta que salga el que buscas") + 5; yy += 34;
    /* las notas: a lo ancho, lo que duran; a lo alto, la nota */
    int rh = y + h - yy - 34, tot = 0, mi = 95, ma = 0; if (rh < 60) return; for (int i = 0; i < q->nn; i++) { tot += q->p[i].dura; if (q->p[i].nota >= 0) { if (q->p[i].nota < mi) mi = q->p[i].nota; if (q->p[i].nota > ma) ma = q->p[i].nota; } } if (ma < mi) { mi = 48; ma = 60; }
    if (!g_etraz) { g_lmin = (mi + ma) / 2 - 12; if (g_lmin < 24) g_lmin = 24; if (g_lmin > 71) g_lmin = 71; g_eesc = tot > 0 ? (rw - 80) * 100 / (tot < 30 ? 30 : tot) : 800; if (g_eesc > 1400) g_eesc = 1400; }
    int fh = rh / 25; if (fh < 4) fh = 4; g_rroll.x = rx + 34; g_rroll.y = yy; g_rroll.w = rw - 34; g_rroll.h = fh * 25; rr(rx, yy, rw, g_rroll.h, 6, 0x000B101Au); corta(rx, yy, rw, g_rroll.h); for (int i = 0; i < 25; i++) { int n = g_lmin + 24 - i, k = n % 12; if (k == 1 || k == 3 || k == 6 || k == 8 || k == 10) rect(rx, yy + i * fh, rw, fh, 0x00080C15u); if (!k) { rect(rx, yy + (i + 1) * fh, rw, 1, K_LINE); char t[8] = "do "; num(t, sizeof t, n / 12); tx(rx + 4, yy + i * fh + (fh - 14) / 2, 14, t, 10, K_DIM, 0); } }
    int px = g_rroll.x; for (int i = 0; i < q->nn; i++) { int pw = q->p[i].dura * g_eesc / 100, n = q->p[i].nota; if (n >= 0) { int b = yy + (g_lmin + 24 - n) * fh; rr(px + 1, b, pw - 2 < 3 ? 3 : pw - 2, fh, fh > 8 ? 4 : 2, i == g_enota ? K_ACC : CLASES_K[q->cl]); } else rect(px + 2, yy + g_rroll.h / 2, pw - 4, 2, K_LINE); if (i == g_enota) { fb_fill_rect_alpha(px, yy, pw, g_rroll.h, 0x18F5B83Du); rect(px + pw - 2, yy, 2, g_rroll.h, K_ACC); } px += pw; } corta_no();
    xx = rx; int fy = yy + g_rroll.h + 6; xx += boton(xx, fy, 0, 26, I_MAS, "Nota", q->nn < 40 ? 0 : -1, A_EOP, 4, "Otra nota al final") + 5; xx += boton(xx, fy, 0, 26, 0, "Silencio", q->nn < 40 ? 0 : -1, A_EOP, 5, "Un silencio al final") + 5; xx += boton(xx, fy, 0, 26, I_BORRA, "Quitar", g_enota >= 0 && q->nn > 1 ? 0 : -1, A_EOP, 6, "Quita la nota elegida (Supr)") + 10; txc(xx, fy, rx + rw - xx, 26, "Arrastra una nota para subirla o bajarla, y su borde derecho para que dure m\303\241s", 11, K_DIM, 0);
}

/* ---------------------------------------------------------------- los instrumentos */
static int g_isel, g_iop, g_idesp; static struct rc g_renv;
static int env_y(int v, int h) { return h - 2 - (127 - v) * (h - 4) / 127; }
static void curva(int x, int y, int w, int h, const int *o, uint32_t col)   /* la forma del volumen de un operador: ataque, caida, caida 2 y suelta */
{
    rr(x, y, w, h, 5, 0x000B101Au); int tl = o[2], a = 31 - o[3], d = 31 - o[4], s = 31 - o[5], sl_ = o[6] * 127 / 15, r = 15 - o[7]; int x0 = x + 4, x1 = x0 + a * w / 160 + 2, x2 = x1 + d * w / 150 + 2, x3 = x + w * 3 / 4, x4 = x3 + r * w / 70 + 3; if (x2 > x3 - 4) x2 = x3 - 4; if (x4 > x + w - 4) x4 = x + w - 4;
    int v0 = tl, v1 = tl + sl_ > 127 ? 127 : tl + sl_, v2 = v1 + (o[5] ? (31 - s) * 3 : 0); if (v2 > 127) v2 = 127; int yb = y + env_y(127, h) - 0; (void)yb; int Y0 = y + h - 3, Y1 = y + 3 + v0 * (h - 6) / 127, Y2 = y + 3 + v1 * (h - 6) / 127, Y3 = y + 3 + v2 * (h - 6) / 127; lin(x0 * 16, Y0 * 16, x1 * 16, Y1 * 16, 30, col); lin(x1 * 16, Y1 * 16, x2 * 16, Y2 * 16, 30, col); lin(x2 * 16, Y2 * 16, x3 * 16, Y3 * 16, 30, col); lin(x3 * 16, Y3 * 16, x4 * 16, Y0 * 16, 30, col);
}
/* como se unen los cuatro operadores en cada algoritmo: los que se oyen, abajo */
static const uint8_t ALG_OYE[8] = { 8, 8, 8, 8, 10, 14, 14, 15 };          /* un bit por operador, en el orden 1 2 3 4 */
static const int8_t ALG_XY[8][4][2] = { { { 0, 0 }, { 1, 0 }, { 2, 0 }, { 3, 0 } }, { { 0, 0 }, { 0, 1 }, { 1, 0 }, { 2, 0 } }, { { 1, 1 }, { 0, 0 }, { 1, 0 }, { 2, 0 } }, { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 2, 0 } }, { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 } }, { { 0, 1 }, { 1, 0 }, { 1, 1 }, { 1, 2 } }, { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 1, 2 } }, { { 0, 0 }, { 0, 1 }, { 0, 2 }, { 0, 3 } } };
static const uint8_t ALG_U[8][5] = { { 0x12, 0x23, 0x34, 0, 0 }, { 0x13, 0x23, 0x34, 0, 0 }, { 0x14, 0x23, 0x34, 0, 0 }, { 0x12, 0x24, 0x34, 0, 0 }, { 0x12, 0x34, 0, 0, 0 }, { 0x12, 0x13, 0x14, 0, 0 }, { 0x12, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 } };
static void algoritmo(int x, int y, int w, int h, int a, int sel)
{
    int b = 20, dx = (w - b - 12) / 3, dy = (h - b - 8) / 3; if (dx > 34) dx = 34; if (dy > 24) dy = 24; int X_[4], Y_[4]; for (int i = 0; i < 4; i++) { X_[i] = x + 6 + ALG_XY[a][i][0] * dx; Y_[i] = y + 4 + ALG_XY[a][i][1] * dy; }
    for (int i = 0; i < 5 && ALG_U[a][i]; i++) { int p = (ALG_U[a][i] >> 4) - 1, q = (ALG_U[a][i] & 15) - 1; lin((X_[p] + b) * 16, (Y_[p] + b / 2) * 16, X_[q] * 16, (Y_[q] + b / 2) * 16, 24, 0x0064748Bu); }
    for (int i = 0; i < 4; i++) { int oye = ALG_OYE[a] >> i & 1; rr(X_[i], Y_[i], b, b, 4, i == sel ? K_ACC : oye ? 0x00256B52u : K_CAJA2); char t[2] = { (char)('1' + i), 0 }; txcen(X_[i], Y_[i], b, b, t, 11, i == sel ? 0x00141414u : K_TXT, WF_BOLD); }
}
static void pinta_onda(int x, int y, int w, int h, const char *ruta)       /* la forma de un WAV */
{
    rr(x, y, w, h, 8, 0x000B101Au); struct fich *f = fi(ruta); if (!f || f->n < 44) { txcen(x, y, w, h, "No encuentro ese WAV", 13, K_ERR, 0); return; }
    const uint8_t *d = f->d; uint32_t n = f->n, p = 12, ini = 0, tam = 0; int bits = 16, can = 1, hz = 0; while (p + 8 <= n) { uint32_t L = (uint32_t)d[p + 4] | (uint32_t)d[p + 5] << 8 | (uint32_t)d[p + 6] << 16 | (uint32_t)d[p + 7] << 24; if (d[p] == 'f' && d[p + 1] == 'm' && p + 24 <= n) { can = d[p + 10]; hz = (int)(d[p + 12] | d[p + 13] << 8 | d[p + 14] << 16); bits = d[p + 22]; } if (d[p] == 'd' && d[p + 1] == 'a') { ini = p + 8; tam = L; break; } if (L > n) break; p += 8 + L + (L & 1); }
    if (!ini) { txcen(x, y, w, h, "No es un WAV que sepa leer", 13, K_ERR, 0); return; } if (tam > n - ini) tam = n - ini; int by = bits / 8 * (can ? can : 1); if (by < 1) by = 1; uint32_t m = tam / (uint32_t)by; if (!m) return;
    for (int i = 0; i < w - 8; i++) { uint32_t a = (uint32_t)((uint64_t)i * m / (uint32_t)(w - 8)), b = (uint32_t)((uint64_t)(i + 1) * m / (uint32_t)(w - 8)); int mx = 0; if (b <= a) b = a + 1; for (uint32_t k = a; k < b && k < m; k += (b - a) / 40 + 1) { const uint8_t *s = d + ini + k * (uint32_t)by; int v = bits == 8 ? ((int)s[0] - 128) * 256 : (int16_t)(s[0] | s[1] << 8); if (v < 0) v = -v; if (v > mx) mx = v; } int q = mx * (h - 12) / 65536; rect(x + 4 + i, y + h / 2 - q, 1, q * 2 + 1, CLASES_K[2]); }
    char t[60]; t[0] = 0; if (hz) { pon_cent(t, sizeof t, (int)((uint64_t)m * 100 / (uint32_t)hz)); cat(t, " s, a ", sizeof t); num(t, sizeof t, hz); cat(t, " Hz. En la consola suena a 18500", sizeof t); } tx(x + 10, y + 4, 18, t, 11, K_DIM, 0);
}
static void pinta_instrumentos(int x, int y, int w, int h)
{
    ins_lee(); if (g_isel >= g_nin) g_isel = g_nin - 1;
    if (g_isel < 0) g_isel = 0;
    int lw = 180; rr(x, y, lw, h, 10, K_PANEL); (void)boton(x + 8, y + 8, lw - 16, 30, I_MAS, "Nuevo", 0, A_IOP, 0, "Un instrumento o una voz"); int ly = y + 46, lh = h - 54, k = -1, b = ly - g_idesp; corta(x, ly, lw, lh); for (int c = 0; c < 3; c++) { tx(x + 14, b + 4, 20, c == 0 ? "FM" : c == 1 ? "SENCILLOS" : "VOCES", 10, K_DIM, WF_BOLD); b += 26; for (int i = 0; i < g_nin; i++) if (g_in[i].cl == c) { k++; if (i == g_isel || bajo(A_ISEL, i)) rr(x + 6, b, lw - 12, 28, 7, i == g_isel ? K_CAJA2 : K_CAJA); rr(x + 14, b + 9, 10, 10, 3, CLASES_K[c]); txc(x + 32, b, lw - 44, 28, g_in[i].n, 13, i == g_isel ? K_TXT : 0x00C3CBDAu, i == g_isel ? WF_BOLD : 0); zona(x + 6, b, lw - 12, 28, A_ISEL, i); b += 30; } b += 6; } corta_no(); { int tot = b + g_idesp - ly; if (g_idesp > tot - lh) g_idesp = tot - lh; if (g_idesp < 0) g_idesp = 0; }
    if (!g_nin) return;
    struct inst_e *q = &g_in[g_isel]; int rx = x + lw + 14, rw = w - lw - 14, xx = rx + rw - 230, ph = h > 420 ? 70 : 0; txc(rx, y, rw - 240, 32, q->n, 17, K_TXT, WF_BOLD); xx += boton(xx, y, 0, 32, 0, "Cambiar nombre", 0, A_IOP, 1, 0) + 6; xx += boton(xx, y, 32, 32, I_COPIA, 0, 0, A_IOP, 2, "Otro igual") + 6; (void)boton(xx, y, 32, 32, I_BORRA, 0, 0, A_IOP, 3, "Quitarlo"); int yy = y + 42, hh = h - 42 - (ph ? ph + 10 : 0);
    if (ph) { if (q->cl < 2) { int oc = g_coct; pinta_piano(rx, y + h - ph, rw - 90, ph, 0); (void)oc; (void)boton(rx + rw - 80, y + h - ph, 80, 30, 0, "Octava -", 0, A_COCT, -1, 0); (void)boton(rx + rw - 80, y + h - ph + 36, 80, 30, 0, "Octava +", 0, A_COCT, 1, 0); } else (void)boton(rx, y + h - ph, 120, 34, I_PLAY, "O\303\255rla", 2, A_TECLA, 60, "Espacio"); }
    if (q->cl == 0) {
        int aw = 150; rr(rx, yy, aw, 96, 8, K_CAJA); algoritmo(rx + 6, yy + 4, aw - 12, 88, q->cab[0], g_iop); int cw = (rw - aw - 24) / 2; if (cw > 260) cw = 260; deslizador(rx + aw + 12, yy, cw, "Algoritmo", q->cab[0], 0, 7, 10, "C\303\263mo se unen los cuatro operadores. Los verdes son los que se oyen; los dem\303\241s cambian su timbre"); deslizador(rx + aw + 20 + cw, yy, cw, "Se realimenta", q->cab[1], 0, 7, 11, "El operador 1, sobre s\303\255 mismo: m\303\241s \303\241spero"); (void)parrafo(rx + aw + 12, yy + 54, rw - aw - 20, 18, "Cuatro osciladores que se modulan unos a otros. Elige uno y mueve sus barras mientras tocas el piano.", 12, K_DIM, 2); yy += 106; hh -= 106;
        int ow = (rw - 24) / 4; for (int i = 0; i < 4; i++) { int ox = rx + i * (ow + 8), on = i == g_iop, oye = ALG_OYE[q->cab[0]] >> i & 1; rr(ox, yy, ow, 74, 8, on ? K_CAJA2 : K_CAJA); if (on) borde(ox, yy, ow, 74, 8, K_ACC); char t[24] = "Operador "; num(t, sizeof t, i + 1); txc(ox + 8, yy + 2, ow - 16, 18, t, 11, on ? K_TXT : K_DIM, 0); if (oye && ow > 110) tx(ox + ow - 8 - tw("se oye", 10, 0), yy + 2, 18, "se oye", 10, K_OK, 0); curva(ox + 6, yy + 22, ow - 12, 46, q->op[i], oye ? K_OK : K_AZUL); zona(ox, yy, ow, 74, A_IOPER, i); } yy += 82; hh -= 82;
        int nc = rw / 170, cw2; if (nc < 2) nc = 2; if (nc > 5) nc = 5; cw2 = (rw - (nc - 1) * 8) / nc; static const char *const OQ[] = { "Cu\303\241ntas veces vibra por cada una de la nota: 1 igual, 2 una octava m\303\241s", "Un poco por encima o por debajo: engorda el sonido", "127 es lo m\303\241s fuerte; 0, callado. En los que no se oyen, cu\303\241nto cambian el timbre", "31, de golpe; menos, va entrando", "Lo deprisa que baja al principio", "Lo deprisa que sigue bajando mientras dura la nota", "Hasta d\303\263nde baja la primera ca\303\255da: 0 no baja, 15 del todo", "Lo deprisa que se apaga al soltar la nota", "Las notas agudas, m\303\241s cortas" };
        for (int i = 0; i < 9; i++) { int cy2 = yy + i / nc * 50; if (cy2 + 44 > y + h - (ph ? ph + 6 : 0)) break; deslizador(rx + i % nc * (cw2 + 8), cy2, cw2, OPS[i], i == 2 ? 127 - q->op[g_iop][i] : q->op[g_iop][i], 0, OPM[i], 20 + i, OQ[i]); }
    } else if (q->cl == 1) {
        xx = rx; static const char *const TI_[] = { "Tono", "Ruido", "Los dos" }; for (int i = 0; i < 3; i++) xx += boton(xx, yy, 0, 30, 0, TI_[i], q->tipo == i, A_IOP, 10 + i, i == 1 ? "Para golpes, viento y explosiones" : 0) + 5; if (q->tipo) deslizador(xx + 10, yy - 6, 220, "Grave del ruido", q->rui, 0, 31, 12, "0 agudo, 31 grave"); yy += 46; hh -= 46; tx(rx, yy, 20, "El volumen, paso a paso (60 por segundo). Dibuja con el rat\303\263n.", 12, K_DIM, 0); yy += 24; hh -= 24;
        int eh = hh - 46; if (eh > 240) eh = 240; if (eh < 60) eh = 60; int n = q->nv < 40 ? 40 : q->nv < 60 ? q->nv + 4 : 64, bw = rw / n; g_renv.x = rx; g_renv.y = yy; g_renv.w = bw * n; g_renv.h = eh; rr(rx, yy, g_renv.w, eh, 6, 0x000B101Au); for (int i = 0; i < q->nv; i++) { int v = q->v[i] * (eh - 6) / 15; rect(rx + i * bw + 1, yy + eh - 3 - (v < 2 ? 2 : v), bw - 2, v < 2 ? 2 : v, q->rep >= 0 && i >= q->rep ? K_AZUL : CLASES_K[1]); } yy += eh + 8;
        xx = rx; tx(xx, yy, 28, "Al acabar:", 12, K_DIM, 0); xx += 80; xx += boton(xx, yy, 0, 28, 0, "se apaga", q->rep == -1, A_IOP, 20, 0) + 5; xx += boton(xx, yy, 0, 28, 0, "se queda", q->rep == -2, A_IOP, 21, 0) + 5; xx += boton(xx, yy, 0, 28, 0, "repite lo \303\272ltimo", q->rep >= 0, A_IOP, 22, "Lo azul se repite: pulsa otra vez para que sea m\303\241s largo") + 5; xx += boton(xx, yy, 28, 28, 0, "-", q->nv > 1 ? 0 : -1, A_IOP, 23, "Un paso menos") + 4; (void)boton(xx, yy, 28, 28, 0, "+", q->nv < 60 ? 0 : -1, A_IOP, 24, "Un paso m\303\241s");
    } else { int oh = hh - 50; if (oh > 200) oh = 200; if (oh > 40) pinta_onda(rx, yy, rw, oh, q->wav); xx = rx; xx += boton(xx, yy + oh + 10, 0, 32, 0, "Traer un WAV...", 0, A_IOP, 30, "De tus carpetas: PCM de 8 o 16 bits") + 10; txc(xx, yy + oh + 10, rx + rw - xx, 32, q->wav, 12, K_DIM, 0); }
}
