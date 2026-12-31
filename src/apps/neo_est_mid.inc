/* SOMA_1431_NEOGEO_MIDI: traer una cancion de un archivo MIDI (incluido en neo_est_vis.inc, tras neo_est_sac.inc). Un MIDI puede tener dieciseis canales y las notas
 * a la vez que quiera; la consola, cuatro voces FM, tres sencillas y seis de muestras. Se busca la rejilla en la que caen las notas, se reparte cada nota al
 * canal que mejor le va (siguiendo en el que ya sonaba su instrumento) y, si no caben todas, se quedan la melodia y el bajo. El archivo es de fuera: todo
 * lo que se lee de el se mira antes */
struct mnota { uint32_t t, d; uint8_t ch, n, v, pr, pan, orden; };
struct mmidi { struct mnota *q; int n, div, num, den, tempos, bateria; uint32_t us, fin; char tit[64]; };
#define MID_NOTAS 60000
static uint32_t mid_be(const uint8_t *b, int n) { uint32_t v = 0; while (n--) v = v << 8 | *b++; return v; }
static int mid_var(const uint8_t *b, uint32_t fin, uint32_t *p, uint32_t *v) { uint32_t r = 0; for (int i = 0; i < 4; i++) { if (*p >= fin) return 0; uint8_t c = b[(*p)++]; r = r << 7 | (c & 127u); if (!(c & 128)) { *v = r; return 1; } } return 0; }
struct mtempo { uint32_t t, us; };
/* 0 bien; si no, el motivo */
static const char *mid_lee(const uint8_t *b, uint32_t n, struct mmidi *m)
{
    memset(m, 0, sizeof *m); m->num = m->den = 4; if (n >= 20 && !memcmp(b, "RIFF", 4) && !memcmp(b + 8, "RMID", 4)) { b += 20; n -= 20; }
    if (n < 14 || memcmp(b, "MThd", 4) || mid_be(b + 4, 4) < 6) return "Ese archivo no es un MIDI.";
    uint32_t pistas = mid_be(b + 10, 2), dv = mid_be(b + 12, 2), p = 8 + mid_be(b + 4, 4); if (mid_be(b + 8, 2) > 1) return "Es un MIDI con varias canciones sueltas (tipo 2): gu\303\241rdalas por separado."; if (dv & 0x8000 || !dv) return "Ese MIDI va por fotogramas y no por pulsos: no s\303\251 leerlo."; m->div = (int)dv;
    m->q = (struct mnota *)kmalloc(MID_NOTAS * (uint32_t)sizeof *m->q); struct mtempo *te = (struct mtempo *)kmalloc(1024 * (uint32_t)sizeof *te); int32_t *abre = (int32_t *)kmalloc(16 * 128 * 4); if (!m->q || !te || !abre) { if (te) kfree(te); if (abre) kfree(abre); return "No hay memoria bastante."; }
    int nte = 0; for (uint32_t k = 0; k < pistas && p + 8 <= n; k++) {
        uint32_t L = mid_be(b + p + 4, 4), es = !memcmp(b + p, "MTrk", 4); p += 8; if (L > n - p) L = n - p; uint32_t fin = p + L; if (!es) { p = fin; k--; continue; }
        uint32_t t = 0; uint8_t st = 0, pr[16], vo[16], ex[16], pa[16]; memset(pr, 0, 16); memset(vo, 100, 16); memset(ex, 127, 16); memset(pa, 64, 16); for (int i = 0; i < 16 * 128; i++) abre[i] = -1;
        while (p < fin) {
            uint32_t v; if (!mid_var(b, fin, &p, &v) || p >= fin) break;
            if (t > 0x7FFFFFFFu - v) break;
            t += v; uint8_t c = b[p]; if (c & 0x80) { st = c; p++; } else if (!(st & 0x80) || st >= 0xF0) break;
            if (st == 0xFF) {
                if (p >= fin) break;
                uint8_t ty = b[p++]; if (!mid_var(b, fin, &p, &v) || v > fin - p) break;
                if (ty == 0x51 && v == 3 && nte < 1024) { te[nte].t = t; te[nte].us = mid_be(b + p, 3); if (te[nte].us) nte++; }
                else if (ty == 0x58 && v >= 2 && !t && b[p] && b[p] <= 32 && b[p + 1] <= 4) { m->num = b[p]; m->den = 1 << b[p + 1]; }
                else if (ty == 3 && !m->tit[0] && v) { uint32_t o = 0; int u8 = 0; for (uint32_t i = 0; i + 1 < v; i++) u8 |= (b[p + i] & 0xE0) == 0xC0 && (b[p + i + 1] & 0xC0) == 0x80; for (uint32_t i = 0; i < v && o + 3 < sizeof m->tit; i++) { uint8_t z = b[p + i]; if (z < 32 || z == 127) continue; if (z < 128 || u8) m->tit[o++] = (char)z; else { m->tit[o++] = (char)(0xC0 | z >> 6); m->tit[o++] = (char)(0x80 | (z & 63)); } } while (o && (m->tit[o - 1] & 0xC0) == 0xC0) o--; m->tit[o] = 0; }
                p += v; if (ty == 0x2F) break;
                st = 0; continue;
            }
            if (st == 0xF0 || st == 0xF7) { if (!mid_var(b, fin, &p, &v) || v > fin - p) break; p += v; st = 0; continue; }
            if (st >= 0xF0) break;
            int h = st >> 4, ch = st & 15, na = h == 12 || h == 13 ? 1 : 2; if (fin - p < (uint32_t)na) break;
            int x = b[p] & 127, y = na == 2 ? b[p + 1] & 127 : 0; p += (uint32_t)na;
            if (h == 12) pr[ch] = (uint8_t)x; else if (h == 11) { if (x == 7) vo[ch] = (uint8_t)y; else if (x == 11) ex[ch] = (uint8_t)y; else if (x == 10) pa[ch] = (uint8_t)y; }
            else if (h == 8 || h == 9) {
                int32_t *a = &abre[ch * 128 + x]; if (*a >= 0) { struct mnota *q = &m->q[*a]; q->d = t > q->t ? t - q->t : 1; *a = -1; if (t > m->fin) m->fin = t; }
                if (h == 9 && y && m->n < MID_NOTAS) { struct mnota *q = &m->q[m->n]; q->t = t; q->d = (uint32_t)m->div / 4 + 1; q->ch = (uint8_t)ch; q->n = (uint8_t)x; q->v = (uint8_t)(y * vo[ch] / 100 * ex[ch] / 127 > 127 ? 127 : y * vo[ch] / 100 * ex[ch] / 127); q->pr = pr[ch]; q->pan = pa[ch]; q->orden = (uint8_t)k; *a = m->n++; if (t + q->d > m->fin) m->fin = t + q->d; if (ch == 9) m->bateria++; }
            }
        }
        for (int i = 0; i < 16 * 128; i++) if (abre[i] >= 0) { struct mnota *q = &m->q[abre[i]]; if (t > q->t) q->d = t - q->t; if (t > m->fin) m->fin = t; }
        p = fin;
    }
    /* el tempo medio, contando lo que dura cada uno */
    for (int i = 1; i < nte; i++) { struct mtempo z = te[i]; int j = i; for (; j && te[j - 1].t > z.t; j--) te[j] = te[j - 1]; te[j] = z; }
    uint64_t su = 0; uint32_t us = 500000, de = 0, mi = 0, ma = 0; for (int i = 0; i <= nte; i++) { uint32_t a = i < nte && te[i].t < m->fin ? te[i].t : m->fin; if (a > de) { su += (uint64_t)(a - de) * us; if (!mi || us < mi) mi = us; if (us > ma) ma = us; de = a; } if (i < nte) us = te[i].us; }
    m->us = m->fin ? (uint32_t)(su / m->fin) : us; if (m->us < 100000) m->us = 100000; if (m->us > 4000000) m->us = 4000000; m->tempos = mi && ma - mi > ma / 25;
    kfree(te); kfree(abre); return m->n ? 0 : "Ese MIDI no tiene ninguna nota.";
}
static int mid_antes(const struct mnota *a, const struct mnota *b) { return a->t != b->t ? a->t < b->t : a->n != b->n ? a->n > b->n : a->ch < b->ch; }
static void mid_ordena(struct mnota *q, int n) { for (int s = n / 2; s > 0; s = s == 2 ? 1 : s * 5 / 11) for (int i = s; i < n; i++) { struct mnota z = q[i]; int j = i; for (; j >= s && mid_antes(&z, &q[j - s]); j -= s) q[j] = q[j - s]; q[j] = z; } }
/* cuantas filas por negra: las menos con las que las notas caen en su sitio (de media, a menos de 6 ms) */
static int mid_rejilla(const struct mmidi *m)
{
    static const uint8_t R[] = { 4, 3, 6, 8, 12, 16, 24 }; int mejor = 4; uint64_t me = ~0ull;
    for (int i = 0; i < 7; i++) {
        uint32_t f = R[i]; if ((uint64_t)m->us * 60 / f < 1000000) break;                                                    /* menos de un paso por fila */
        uint64_t e = 0; for (int k = 0; k < m->n; k++) { uint64_t a = (uint64_t)m->q[k].t * f * 256 / (uint32_t)m->div; uint32_t r = (uint32_t)(a & 255); e += r > 128 ? 256 - r : r; }
        e = e * m->us / f / 256 / (uint32_t)m->n; if (e < 6000) return (int)f;
        if (e < me * 8 / 10) { me = e; mejor = (int)f; }
    }
    return mejor;
}
/* los instrumentos General MIDI, con los del proyecto: uno FM y uno sencillo, y cual de las dos clases le va mejor */
static int mid_inst(int cl, const char *a, const char *b) { int i = ins_de(a, cl); if (i < 0 && b) i = ins_de(b, cl); if (i < 0) i = ins_k(cl, 0); return i; }
static void mid_suena(int pr, int *fm, int *ssg, int *mejor)
{
    static const struct { uint8_t hasta; const char *f, *s; int m; } G[] = { { 8, "piano", "pulso", 0 }, { 16, "campana", "pulso", 0 }, { 24, "organo", "largo", 0 }, { 29, "piano", "pulso", 0 }, { 32, "metal", "largo", 0 }, { 40, "bajo", "largo", 0 }, { 45, "cuerda", "largo", 0 }, { 47, "campana", "pulso", 1 }, { 56, "cuerda", "largo", 0 }, { 64, "metal", "largo", 0 }, { 80, "silbato", "largo", 0 }, { 88, "silbato", "pulso", 1 }, { 96, "cuerda", "largo", 0 }, { 104, "campana", "temblor", 0 }, { 112, "piano", "pulso", 0 }, { 120, "campana", "golpe", 1 }, { 128, "metal", "soplido", 1 } };
    int i = 0; while (i < 16 && pr >= G[i].hasta) i++; *fm = mid_inst(0, G[i].f, "piano"); *ssg = mid_inst(1, G[i].s, "pulso"); *mejor = G[i].m;
}
static int mid_voz(int n)                                                 /* la bateria: que muestra */
{
    static const char *const V[][4] = { { "bombo", "kick", "caja", 0 }, { "caja", "snare", "bombo", 0 }, { "plato", "hat", "charles", 0 }, { "estallido", "crash", "plato", 0 } };
    int q = n <= 36 || n == 41 || n == 43 || n == 45 || n == 64 ? 0 : n == 49 || n == 52 || n == 55 || n == 57 ? 3 : n == 42 || n == 44 || n == 46 || n == 51 || n == 53 || n == 54 || n == 56 || n == 59 || (n >= 69 && n <= 82) ? 2 : 1;
    for (int i = 0; V[q][i]; i++) { int k = ins_de(V[q][i], 2); if (k >= 0) return k; } return ins_k(2, 0);
}
struct mcan { int cl, usado, ch, inst; uint32_t fin, ult; int prio, notas, pan; uint32_t vol[16]; uint16_t ins[96]; int empieza, uv; };
/* la pone en g_ca y la escribe. m queda ordenado. Lo que haya que decir, en dice */
static int mid_a_cancion(struct mmidi *m, const char *nom, char *dice, uint32_t cap)
{
    dice[0] = 0; mid_ordena(m->q, m->n); int f = mid_rejilla(m); uint32_t t0 = m->q[0].t, comp = (uint32_t)(m->div * 4 * m->num / m->den); if (!comp) comp = (uint32_t)m->div * 4;
    t0 = t0 / comp * comp;                                                /* los compases en blanco del principio, fuera */
    int fc = f * 4 * m->num / m->den; if (fc < 1 || fc > 256 || f * 4 * m->num % m->den) fc = 64;
    uint32_t filas = 0; for (int i = 0; i < m->n; i++) { uint32_t a = (uint32_t)(((uint64_t)(m->q[i].t - t0) * (uint32_t)f + (uint32_t)m->div / 2) / (uint32_t)m->div), z = (uint32_t)(((uint64_t)(m->q[i].t - t0 + m->q[i].d) * (uint32_t)f + (uint32_t)m->div / 2) / (uint32_t)m->div); if (z <= a) z = a + 1; m->q[i].t = a; m->q[i].d = z - a; if (z > filas) filas = z; }
    filas = (filas + (uint32_t)fc - 1) / (uint32_t)fc * (uint32_t)fc; uint32_t corta = 0; if (filas > 16384) { corta = filas; filas = 16384 / (uint32_t)fc * (uint32_t)fc; }
    struct cel *g = (struct cel *)kmalloc(filas * 13 * (uint32_t)sizeof *g); struct mcan *k = (struct mcan *)kmalloc(13 * (uint32_t)sizeof *k); if (!g || !k) { if (g) kfree(g); if (k) kfree(k); return 0; }
    memset(g, 0, filas * 13 * sizeof *g); memset(k, 0, 13 * sizeof *k); int nv = ins_k(2, 0) >= 0 ? 3 : 0; for (int c = 0; c < 13; c++) { k[c].cl = c < 4 ? 0 : c < 7 ? 1 : 2; k[c].ch = -1; }
    int fuera = 0, bfuera = 0, hay_fm = ins_k(0, 0) >= 0, hay_ssg = ins_k(1, 0) >= 0; uint32_t bytes = 0, tope = filas;
    for (int i = 0; i < m->n; ) {
        uint32_t r = m->q[i].t; int j = i; while (j < m->n && m->q[j].t == r) j++;
        if (r >= filas || bytes > 15600) { tope = r < filas ? r : filas; if (r < filas) corta = 1; break; }
        for (int c = 0; c < 7; c++) if (k[c].usado && k[c].fin && k[c].fin <= r) { if (k[c].fin < filas) { struct cel *e = &g[k[c].fin * 13 + (uint32_t)c]; if (!e->que) { e->que = 97; bytes += 3; } } k[c].fin = 0; }
        int baja = 128, alta = -1; for (int z = i; z < j; z++) if (m->q[z].ch != 9) { if (m->q[z].n < baja) baja = m->q[z].n; if (m->q[z].n > alta) alta = m->q[z].n; }
        int vz = 7; for (int pasa = 0; pasa < 3; pasa++) for (int z = i; z < j; z++) {           /* primero la melodia y el bajo; luego lo demas */
            struct mnota *q = &m->q[z]; int que = q->ch == 9 ? 0 : q->n == alta || q->n == baja || (q->pr >= 32 && q->pr < 40) ? 1 : 2; if (que != pasa) continue;
            int vol = 3 + q->v * 12 / 127; if (vol > 15) vol = 15;
            if (!que) { int v = mid_voz(q->n), rep = 0; for (int c = 7; c < vz; c++) if (g[r * 13 + (uint32_t)c].que == ins_num(v >= 0 ? v : 0) + 1) rep = 1; if (rep) continue; if (v < 0 || vz >= 7 + nv) { bfuera++; continue; } int c = vz++; g[r * 13 + (uint32_t)c].que = (uint8_t)(ins_num(v) + 1); g[r * 13 + (uint32_t)c].vol = (uint8_t)(vol + 1); k[c].usado = 1; k[c].notas++; k[c].vol[vol]++; bytes += k[c].uv != vol + 1 ? 5u : 3u; k[c].uv = vol + 1; continue; }
            int fm, ssg, me; mid_suena(q->pr, &fm, &ssg, &me); int n = q->n - 12; while (n > 95) n -= 12; while (n < 0) n += 12;
            int prio = (que == 1 ? 256 : 0) + q->v, el = -1; int64_t val = -1;
            for (int c = 0; c < 7; c++) {
                int cl = k[c].cl; if (cl == 0 ? !hay_fm : !hay_ssg || n < 24) continue;
                int64_t v; if (g[r * 13 + (uint32_t)c].que && g[r * 13 + (uint32_t)c].que != 97) continue;                         /* esta fila ya esta dada */
                if (!k[c].fin) v = 1000000 + (cl == me ? 400000 : 0) + (k[c].usado ? k[c].ch == q->ch ? 300000 : 0 : 200000) + (int64_t)(r - k[c].ult > 50000 ? 50000 : r - k[c].ult);
                else if (k[c].prio < prio && !(k[c].empieza == (int)r)) v = 1000 - k[c].prio; else continue;       /* le quita el sitio a otra menos importante */
                if (v > val) { val = v; el = c; }
            }
            if (el < 0) { fuera++; continue; }
            struct mcan *c = &k[el]; int in = c->cl ? ssg : fm; c->usado = 1; c->ch = q->ch; c->fin = r + q->d; c->ult = r + q->d; c->prio = prio; c->notas++; c->pan += q->pan; c->vol[vol]++; c->empieza = (int)r; if (in >= 0 && in < 96) c->ins[in]++;
            struct cel *e = &g[r * 13 + (uint32_t)el]; e->que = (uint8_t)(n + 1); e->vol = (uint8_t)(vol + 1); e->ins = (uint8_t)(in + 1); bytes += 3u + (c->uv != vol + 1 ? c->cl ? 2u : 4u : 0) + (c->inst != in + 1 ? 2u : 0); c->inst = in + 1; c->uv = vol + 1;   /* lo que ocupara: caben 16 KB */
        }
        i = j;
    }
    if (tope < filas) { filas = tope / (uint32_t)fc * (uint32_t)fc; if (!filas) filas = (uint32_t)fc; }
    for (int c = 0; c < 7; c++) if (k[c].usado && k[c].fin && k[c].fin < filas) { struct cel *e = &g[k[c].fin * 13 + (uint32_t)c]; if (!e->que) e->que = 97; }
    /* los patrones: los compases que quepan en 64 filas, y los que salen iguales, una vez */
    static uint16_t pri[256]; int np = 0, no = 0, pf = fc; if (fc < 64) pf = 64 / fc * fc;
    for (;; pf = pf * 2 <= 256 ? pf * 2 : pf) {
        np = no = 0; static uint32_t de[64]; for (uint32_t a = 0; a < filas && no < 256; a += (uint32_t)pf) { uint32_t L = filas - a < (uint32_t)pf ? filas - a : (uint32_t)pf; int h = 0; for (; h < np; h++) { uint32_t L2 = filas - de[h] < (uint32_t)pf ? filas - de[h] : (uint32_t)pf; if (L == L2 && !memcmp(&g[a * 13], &g[de[h] * 13], L * 13 * sizeof *g)) break; } if (h == np) { if (np >= 64) { np = 65; break; } de[np++] = a; } pri[no++] = (uint16_t)h; }
        if (np <= 64) break;
        if (pf * 2 > 256) { corta = 1; filas -= (uint32_t)pf; if (filas < (uint32_t)pf) break; }
    }
    int co[13], nc = 0; for (int c = 0; c < 13; c++) if (k[c].usado) co[nc++] = c;
    can_suelta(); struct can *o = &g_ca; cpy(o->n, nom, sizeof o->n); cpy(o->tit, m->tit[0] ? m->tit : nom, sizeof o->tit); o->nc = nc; uint64_t te = (uint64_t)m->us * 60 * 100 / (uint32_t)f; o->tempo = (int)((te + 500000) / 1000000); if (o->tempo < 100) o->tempo = 100; if (o->tempo > 6000) o->tempo = 6000;
    for (int x = 0; x < nc; x++) { struct mcan *c = &k[co[x]]; int v = 12; uint32_t mv = 0; for (int i = 0; i < 16; i++) if (c->vol[i] > mv) { mv = c->vol[i]; v = i; } int in = -1; uint32_t mi = 0; for (int i = 0; i < 96; i++) if (c->ins[i] > mi) { mi = c->ins[i]; in = i; } o->k[x].cl = c->cl; o->k[x].vol = v; o->k[x].ins = c->cl < 2 ? in : -1; int pa = c->notas ? c->pan / c->notas : 64; o->k[x].lados = c->cl == 0 && pa < 40 ? 2 : c->cl == 0 && pa > 88 ? 1 : 3; }
    int bien = 1; for (int h = 0; h < np && bien; h++) {
        uint32_t a = 0; for (int i = 0; i < no; i++) if (pri[i] == h) { a = (uint32_t)i * (uint32_t)pf; break; }
        struct pat *p = &o->p[h]; p->n[0] = 0; if (h < 26) { p->n[0] = (char)('A' + h); p->n[1] = 0; } else { p->n[0] = (char)('A' + h - 26); p->n[1] = '2'; if (h >= 52) { p->n[0] = (char)('A' + h - 52); p->n[1] = '3'; } p->n[2] = 0; }
        p->filas = (int)(filas - a < (uint32_t)pf ? filas - a : (uint32_t)pf); uint32_t by = (uint32_t)(p->filas * nc) * (uint32_t)sizeof *p->c; p->c = (struct cel *)kmalloc(by); if (!p->c) { bien = 0; break; } o->np = h + 1;
        for (int y = 0; y < p->filas; y++) for (int x = 0; x < nc; x++) { struct cel e = g[(a + (uint32_t)y) * 13 + (uint32_t)co[x]]; if (e.vol && e.vol - 1 == o->k[x].vol) e.vol = 0; if (e.ins && e.ins - 1 == o->k[x].ins) e.ins = 0; p->c[y * nc + x] = e; }
    }
    for (int i = 0; i < no && i < 256; i++) o->o[o->no++] = (uint8_t)pri[i];
    kfree(g); kfree(k); if (!bien || !nc || !np) { can_suelta(); return 0; }
    can_escribe(0);
    num(dice, cap, m->n - fuera - bfuera); cat(dice, " notas en ", cap); num(dice, cap, nc); cat(dice, " canales", cap); if (fuera + bfuera) { cat(dice, "; ", cap); num(dice, cap, fuera + bfuera); cat(dice, " no cab\303\255an", cap); } if (m->tempos) cat(dice, "; el ritmo cambia y se ha puesto el medio", cap); if (corta) cat(dice, "; es muy larga y se ha cortado", cap); cat(dice, ".", cap); return 1;
}
static void mid_trae(const char *ruta)
{
    uint32_t n = 0; uint8_t *b = (uint8_t *)vfs_read_alloc(ruta, &n); if (!b) { avisa_("No se puede leer ese archivo.", "", 1); return; }
    static struct mmidi m; const char *e = n > 16u << 20 ? "Ese archivo es demasiado grande para ser un MIDI." : mid_lee(b, n, &m); kfree(b); ins_lee();
    if (!e && ins_k(0, 0) < 0 && ins_k(1, 0) < 0) e = "Este juego no tiene instrumentos (sonido/instrumentos.txt).";
    if (e) { if (m.q) kfree(m.q); m.q = 0; avisa_(e, "", 1); return; }
    const char *z = ruta; for (const char *p = ruta; *p; p++) if (*p == '/') z = p + 1; char no[96], nom[40], r[96]; cpy(no, z, sizeof no); for (uint32_t i = sl(no); i; i--) if (no[i - 1] == '.') { no[i - 1] = 0; break; } if (!limpio(no, nom, sizeof nom)) cpy(nom, "cancion", sizeof nom);
    int k = g_lca.k; anade(N_CANCION, nom, 0); if (g_lca.k == k) { kfree(m.q); m.q = 0; return; } cpy(nom, g_lca.n[g_lca.k - 1], sizeof nom);
    ruta_de(r, sizeof r, "sonido", nom); char t[300] = "# Traida de un MIDI: "; for (char *p = no; *p; p++) if ((uint8_t)*p < 32) *p = ' '; cat(t, no, sizeof t); cat(t, "\n", sizeof t); struct fich *f = fi(r); uint32_t L = sl(t); if (f) { uint8_t *d = (uint8_t *)kmalloc(L + f->n + 1); if (d) { memcpy(d, t, L); memcpy(d + L, f->d, f->n); d[L + f->n] = 0; fi_pon(r, d, L + f->n, 0); } }
    char dice[200]; int ok = mid_a_cancion(&m, nom, dice, sizeof dice); kfree(m.q); m.q = 0; if (!ok) { avisa_("No hay memoria bastante para traerla.", "", 1); return; }
    g_cord = g_cfil = g_ccol = 0; g_csel = -1; avisa(dice);
}
