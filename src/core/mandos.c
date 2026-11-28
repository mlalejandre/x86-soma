/* SOMA_382_MANDOS: ver mandos.h */
#include "mandos.h"

static struct mando g_m[MANDOS_MAX];
static struct mando_perfil g_p[MANDOS_PERFILES]; static int g_np;
static volatile uint32_t g_cambios;
static int g_swap;

static void cero(void *p, uint32_t n) { uint8_t *d = (uint8_t *)p; while (n--) *d++ = 0; }
static void cpy(char *d, const char *s, int cap) { int i = 0; while (s && s[i] && i + 1 < cap) { d[i] = s[i]; i++; } if (cap > 0) d[i] = 0; }
static void cat(char *d, const char *s, int cap) { int i = 0; while (d[i]) i++; int j = 0; while (s && s[j] && i + 1 < cap) d[i++] = s[j++]; if (cap > 0) d[i < cap ? i : cap - 1] = 0; }

/* ================================================================ descriptor de informe HID */
static uint32_t uval(const uint8_t *p, int n) { return n == 1 ? p[0] : n == 2 ? (uint32_t)(p[0] | (p[1] << 8)) : n == 4 ? (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24) : 0; }
static int32_t sval(const uint8_t *p, int n) { return n == 1 ? (int8_t)p[0] : n == 2 ? (int16_t)(p[0] | (p[1] << 8)) : n == 4 ? (int32_t)uval(p, 4) : 0; }

struct glob { uint16_t pagina; int32_t lmin, lmax; uint32_t lmax_u; uint32_t tam, cuenta; uint8_t id; };

/* recorre el descriptor; con d == 0 solo dice si hay una coleccion de mando */
static int recorre(const uint8_t *s, uint32_t n, struct mando_disp *d)
{
    struct glob g, pila[4]; int np = 0;
    cero(&g, sizeof g);
    uint32_t us[16]; int nu = 0; uint32_t umin = 0, umax = 0; int hay_min = 0, hay_max = 0;
    int prof = 0, prof_mando = -1, es = 0;
    uint8_t ids[16]; uint16_t offs[16]; int nids = 0; uint16_t off0 = 0;
    if (d) cero(d, sizeof *d);
    uint32_t i = 0;
    while (i < n) {
        uint8_t b = s[i];
        if (b == 0xFE) { if (i + 2 >= n) break; i += 3u + s[i + 1]; continue; }   /* item largo */
        int tam = b & 3; if (tam == 3) tam = 4;
        if (i + 1 + (uint32_t)tam > n) break;
        const uint8_t *v = s + i + 1;
        int tipo = (b >> 2) & 3, tag = b >> 4;
        uint32_t uv = uval(v, tam); int32_t sv = sval(v, tam);
        if (tipo == 1) {                                                   /* global */
            switch (tag) {
            case 0: g.pagina = (uint16_t)uv; break;
            case 1: g.lmin = sv; break;
            case 2: g.lmax = sv; g.lmax_u = uv; break;
            case 7: g.tam = uv; break;
            case 8: g.id = (uint8_t)uv; if (d) d->con_id = 1; break;
            case 9: g.cuenta = uv; break;
            case 10: if (np < 4) pila[np++] = g; break;
            case 11: if (np > 0) g = pila[--np]; break;
            }
        } else if (tipo == 2) {                                            /* local */
            uint32_t u = tam == 4 ? uv : ((uint32_t)g.pagina << 16) | uv;
            if (tag == 0 && nu < 16) us[nu++] = u;
            else if (tag == 1) { umin = u; hay_min = 1; }
            else if (tag == 2) { umax = u; hay_max = 1; }
        } else if (tipo == 0) {                                            /* principal */
            if (tag == 0xA) {                                              /* coleccion */
                uint32_t u = nu ? us[0] : 0;
                if (uv == 1 && prof_mando < 0 && (u == 0x00010004u || u == 0x00010005u || u == 0x00010008u)) { prof_mando = prof; es = 1; }
                prof++;
            } else if (tag == 0xC) {                                       /* fin de coleccion */
                if (prof > 0) prof--;
                if (prof_mando >= 0 && prof <= prof_mando) prof_mando = -1;
            } else if (tag == 8 && d) {                                    /* entrada */
                int k; for (k = 0; k < nids; k++) if (ids[k] == g.id) break;
                if (k == nids && nids < 16) { ids[nids] = g.id; offs[nids] = g.id ? 8 : 0; nids++; }
                uint16_t *off = k < 16 ? &offs[k] : &off0;
                uint32_t bits = g.tam * g.cuenta;
                if (prof_mando >= 0 && !(uv & 1) && g.tam && g.tam <= 32) {
                    int con_signo = g.lmin < 0;
                    int32_t lmax = (!con_signo && g.lmax < g.lmin) ? (int32_t)g.lmax_u : g.lmax;
                    for (uint32_t c = 0; c < g.cuenta && c < 64; c++) {
                        uint32_t u;
                        if (!(uv & 2)) {                                    /* matriz: solo la de botones */
                            if (((hay_min ? umin : nu ? us[0] : 0) >> 16) != 9 || d->n >= MANDOS_CAMPOS) break;
                            struct mando_campo *f = &d->c[d->n++];
                            f->bit = (uint16_t)(*off + c * g.tam); f->tam = (uint16_t)g.tam; f->lmin = g.lmin; f->lmax = lmax; f->tipo = 5;
                            f->indice = (uint8_t)((hay_min ? umin : us[0]) & 0xFF); f->id = g.id; f->con_signo = 0;
                            continue;
                        }
                        if (nu) u = us[c < (uint32_t)nu ? c : (uint32_t)nu - 1];
                        else if (hay_min) { u = umin + c; if (hay_max && u > umax) u = umax; }
                        else continue;
                        uint16_t pg = (uint16_t)(u >> 16), us16 = (uint16_t)u;
                        int t = 0, ind = 0;
                        if (pg == 9 && us16 >= 1 && us16 <= 32) { t = 1; ind = us16; }
                        else if (pg == 1 && us16 >= 0x30 && us16 <= 0x37) { t = 2; ind = us16 - 0x30; }
                        else if (pg == 1 && us16 == 0x39) { t = 3; }
                        else if (pg == 1 && us16 >= 0x90 && us16 <= 0x93) { t = 4; ind = us16 - 0x90; }   /* cruceta como botones */
                        else if (pg == 2 && (us16 == 0xC4 || us16 == 0xC5)) { t = 2; ind = us16 == 0xC5 ? 6 : 7; }   /* acelerador y freno */
                        if (!t || d->n >= MANDOS_CAMPOS) continue;
                        struct mando_campo *f = &d->c[d->n++];
                        f->bit = (uint16_t)(*off + c * g.tam); f->tam = (uint16_t)g.tam; f->lmin = g.lmin; f->lmax = lmax;
                        f->tipo = (uint8_t)t; f->indice = (uint8_t)ind; f->id = g.id; f->con_signo = (uint8_t)con_signo;
                        if (t == 1) d->botones = ind > d->botones ? ind : d->botones;
                        if (t == 2) d->ejes |= 1 << ind;
                        if (t == 3 || t == 4) d->hat = 1;
                    }
                }
                *off = (uint16_t)(*off + bits);
            }
            nu = 0; hay_min = hay_max = 0;
        }
        i += 1u + (uint32_t)tam;
    }
    return es;
}
int mandos_es_mando(const uint8_t *desc, uint32_t n) { return desc && n ? recorre(desc, n, 0) : 0; }
int mandos_parsea(const uint8_t *desc, uint32_t n, struct mando_disp *d)
{
    if (!desc || !d) return -1;
    if (!recorre(desc, n, d)) return -1;
    return d->botones || d->ejes ? 0 : -1;
}

static uint32_t bits(const uint8_t *r, uint32_t len, uint32_t bit, uint32_t tam, int *ok)
{
    if (bit + tam > len * 8u) { *ok = 0; return 0; }
    uint32_t v = 0;
    for (uint32_t k = 0; k < tam; k++) { uint32_t b = bit + k; v |= (uint32_t)((r[b >> 3] >> (b & 7)) & 1u) << k; }
    *ok = 1; return v;
}
static int16_t normaliza(int32_t v, int32_t lmin, int32_t lmax)
{
    if (lmax <= lmin) return 0;
    if (v < lmin) v = lmin;
    if (v > lmax) v = lmax;
    int64_t x = ((int64_t)(v - lmin) * 65535) / (int64_t)(lmax - lmin) - 32768;
    return (int16_t)(x > 32767 ? 32767 : x < -32768 ? -32768 : x);
}
void mandos_decodifica(const struct mando_disp *d, const uint8_t *rep, uint32_t len, struct mando_estado *e)
{
    if (!d || !rep || !len) return;
    uint8_t id = 0;
    if (d->con_id) { id = rep[0]; }
    int cruz[4] = { -1, -1, -1, -1 };
    for (int k = 0; k < d->n; k++) {
        const struct mando_campo *f = &d->c[k];
        if (d->con_id && f->id != id) continue;
        int ok; uint32_t u = bits(rep, len, f->bit, f->tam, &ok);
        if (!ok) continue;
        int32_t v = (int32_t)u;
        if (f->con_signo && f->tam < 32 && (u >> (f->tam - 1)) & 1u) v = (int32_t)(u | (~0u << f->tam));
        switch (f->tipo) {
        case 1: if (v) e->botones |= 1u << (f->indice - 1); else e->botones &= ~(1u << (f->indice - 1)); break;
        case 2: e->ejes[f->indice & 7] = normaliza(v, f->lmin, f->lmax); break;
        case 3: {
            int r = f->lmax - f->lmin;
            if (v < f->lmin || v > f->lmax || r <= 0) e->hat = -1;
            else { int dd = v - f->lmin; e->hat = (int8_t)(r == 3 ? dd * 2 : r == 7 ? dd : dd * 8 / (r + 1)); }
            break; }
        case 4: cruz[f->indice] = v != 0; break;
        case 5:                                                            /* matriz de botones: cada hueco trae un numero */
            if (k == 0 || d->c[k - 1].tipo != 5 || d->c[k - 1].bit + d->c[k - 1].tam != f->bit) e->botones = 0;   /* la primera casilla de la matriz limpia */
            if (v >= f->lmin && v <= f->lmax && v != 0) { int bn = f->indice + (v - f->lmin); if (bn >= 1 && bn <= 32) e->botones |= 1u << (bn - 1); }
            break;
        }
    }
    if (cruz[0] >= 0 || cruz[1] >= 0 || cruz[2] >= 0 || cruz[3] >= 0) {
        int up = cruz[0] > 0, dn = cruz[1] > 0, rt = cruz[2] > 0, lf = cruz[3] > 0;
        static const int8_t H[3][3] = { { 7, 0, 1 }, { 6, -1, 2 }, { 5, 4, 3 } };   /* [fila: arriba/nada/abajo][columna: izq/nada/dcha] */
        int fila = up && !dn ? 0 : dn && !up ? 2 : 1, col = lf && !rt ? 0 : rt && !lf ? 2 : 1;
        e->hat = H[fila][col];
    }
}

/* ================================================================ Xbox */
static int16_t le16(const uint8_t *p) { return (int16_t)(p[0] | (p[1] << 8)); }
static int16_t neg(int16_t v) { return v == -32768 ? 32767 : (int16_t)-v; }
static int8_t hat_de(int up, int dn, int lf, int rt)
{
    static const int8_t H[3][3] = { { 7, 0, 1 }, { 6, -1, 2 }, { 5, 4, 3 } };
    int fila = up && !dn ? 0 : dn && !up ? 2 : 1, col = lf && !rt ? 0 : rt && !lf ? 2 : 1;
    return H[fila][col];
}
/* botones comunes de los Xbox: 1 A, 2 B, 3 X, 4 Y, 5 LB, 6 RB, 7 Back/View, 8 Start/Menu, 9 LS, 10 RS, 11 Xbox; ejes 0/1 stick izq.
 * (abajo positivo, como en HID), 2 LT, 3/4 stick der., 5 RT */
int mandos_xbox360(const uint8_t *r, uint32_t len, struct mando_estado *e)
{
    if (len < 14 || r[0] != 0x00 || r[1] < 0x0E) return 0;
    uint8_t b0 = r[2], b1 = r[3]; uint32_t bt = 0;
    if (b1 & 0x10) bt |= 1u << 0;
    if (b1 & 0x20) bt |= 1u << 1;
    if (b1 & 0x40) bt |= 1u << 2;
    if (b1 & 0x80) bt |= 1u << 3;
    if (b1 & 0x01) bt |= 1u << 4;
    if (b1 & 0x02) bt |= 1u << 5;
    if (b0 & 0x20) bt |= 1u << 6;
    if (b0 & 0x10) bt |= 1u << 7;
    if (b0 & 0x40) bt |= 1u << 8;
    if (b0 & 0x80) bt |= 1u << 9;
    if (b1 & 0x04) bt |= 1u << 10;
    e->botones = bt;
    e->hat = hat_de(b0 & 1, b0 & 2, b0 & 4, b0 & 8);
    e->ejes[2] = (int16_t)(r[4] * 257 - 32768); e->ejes[5] = (int16_t)(r[5] * 257 - 32768);
    e->ejes[0] = le16(r + 6); e->ejes[1] = neg(le16(r + 8)); e->ejes[3] = le16(r + 10); e->ejes[4] = neg(le16(r + 12));
    return 1;
}
int mandos_xboxone(const uint8_t *r, uint32_t len, struct mando_estado *e)
{
    if (len >= 5 && r[0] == 0x07) { if (r[4] & 1) e->botones |= 1u << 10; else e->botones &= ~(1u << 10); return 1; }   /* boton Xbox */
    if (len < 18 || r[0] != 0x20) return 0;
    uint8_t b0 = r[4], b1 = r[5]; uint32_t bt = e->botones & (1u << 10);
    if (b0 & 0x10) bt |= 1u << 0;
    if (b0 & 0x20) bt |= 1u << 1;
    if (b0 & 0x40) bt |= 1u << 2;
    if (b0 & 0x80) bt |= 1u << 3;
    if (b1 & 0x10) bt |= 1u << 4;
    if (b1 & 0x20) bt |= 1u << 5;
    if (b0 & 0x08) bt |= 1u << 6;
    if (b0 & 0x04) bt |= 1u << 7;
    if (b1 & 0x40) bt |= 1u << 8;
    if (b1 & 0x80) bt |= 1u << 9;
    e->botones = bt;
    e->hat = hat_de(b1 & 1, b1 & 2, b1 & 4, b1 & 8);
    int lt = r[6] | ((r[7] & 3) << 8), rt = r[8] | ((r[9] & 3) << 8);       /* 10 bits */
    e->ejes[2] = (int16_t)(lt * 65535 / 1023 - 32768); e->ejes[5] = (int16_t)(rt * 65535 / 1023 - 32768);
    e->ejes[0] = le16(r + 10); e->ejes[1] = neg(le16(r + 12)); e->ejes[3] = le16(r + 14); e->ejes[4] = neg(le16(r + 16));
    return 1;
}

/* ================================================================ perfiles */
static int sony(uint16_t vid) { return vid == 0x054C; }
static int snes_clon(uint16_t vid, uint16_t pid)
{
    return (vid == 0x0810 && pid == 0xE501) || (vid == 0x0079 && pid == 0x0011) || (vid == 0x12BD && pid == 0xD015) || (vid == 0x081F && pid == 0xE401);
}
void mandos_perfil_defecto(int tipo, uint16_t vid, uint16_t pid, int tiene_hat, struct mando_perfil *p)
{
    cero(p, sizeof *p); p->vid = vid; p->pid = pid;
    if (tipo == MT_XBOX360 || tipo == MT_XBOXONE || tiene_hat) {
        p->c[MF_ARRIBA][0] = MC_HAT(0); p->c[MF_DCHA][0] = MC_HAT(1); p->c[MF_ABAJO][0] = MC_HAT(2); p->c[MF_IZQ][0] = MC_HAT(3);
        p->c[MF_ARRIBA][1] = MC_EJE(1, 0); p->c[MF_ABAJO][1] = MC_EJE(1, 1); p->c[MF_IZQ][1] = MC_EJE(0, 0); p->c[MF_DCHA][1] = MC_EJE(0, 1);
    } else {
        p->c[MF_ARRIBA][0] = MC_EJE(1, 0); p->c[MF_ABAJO][0] = MC_EJE(1, 1); p->c[MF_IZQ][0] = MC_EJE(0, 0); p->c[MF_DCHA][0] = MC_EJE(0, 1);
    }
    static const uint8_t XB[] = { 1, 2, 3, 4, 5, 6, 8, 7, 11 }, DI[] = { 2, 3, 1, 4, 5, 6, 10, 9, 13 }, SN[] = { 3, 2, 4, 1, 5, 6, 10, 9, 0 };
    const uint8_t *t = (tipo == MT_XBOX360 || tipo == MT_XBOXONE) ? XB : snes_clon(vid, pid) ? SN : DI;
    static const int F[] = { MF_SUR, MF_ESTE, MF_OESTE, MF_NORTE, MF_L, MF_R, MF_START, MF_SELECT, MF_PAUSA };
    for (int k = 0; k < 9; k++) if (t[k]) p->c[F[k]][0] = MC_BOTON(t[k]);
}
static struct mando_perfil *busca_perfil(uint16_t vid, uint16_t pid)
{
    for (int i = 0; i < g_np; i++) if (g_p[i].vid == vid && g_p[i].pid == pid) return &g_p[i];
    return 0;
}
static struct mando_perfil *nuevo_perfil(uint16_t vid, uint16_t pid)
{
    struct mando_perfil *p = busca_perfil(vid, pid);
    if (p) return p;
    if (g_np < MANDOS_PERFILES) return &g_p[g_np++];
    for (int i = 0; i + 1 < MANDOS_PERFILES; i++) g_p[i] = g_p[i + 1];       /* lleno: se olvida el mas antiguo */
    return &g_p[MANDOS_PERFILES - 1];
}
struct mando_perfil *mandos_perfil(int r)
{
    if (r < 0 || r >= MANDOS_MAX || !g_m[r].usado) return 0;
    struct mando *m = &g_m[r];
    struct mando_perfil *p = busca_perfil(m->vid, m->pid);
    if (!p) { p = nuevo_perfil(m->vid, m->pid); mandos_perfil_defecto(m->tipo, m->vid, m->pid, m->d.hat, p); }
    return p;
}
void mandos_perfil_restablece(int r)
{
    struct mando_perfil *p = mandos_perfil(r);
    if (p) { mandos_perfil_defecto(g_m[r].tipo, g_m[r].vid, g_m[r].pid, g_m[r].d.hat, p); g_cambios++; }
}
void mandos_perfil_pon(int r, int f, int alt, uint16_t c)
{
    struct mando_perfil *p = mandos_perfil(r);
    if (!p || f < 0 || f >= MF_N) return;
    alt = alt ? 1 : 0;
    /* un control hace una sola funcion: se quita de donde estuviera */
    if (c) for (int k = 0; k < MF_N; k++) for (int a = 0; a < 2; a++) if (p->c[k][a] == c) p->c[k][a] = 0;
    p->c[f][alt] = c;
    g_cambios++;
}
static void hex4(char *o, uint16_t v) { static const char H[] = "0123456789ABCDEF"; for (int i = 0; i < 4; i++) o[i] = H[(v >> (12 - 4 * i)) & 15]; o[4] = 0; }
int mandos_perfiles_texto(char *b, int cap)
{
    if (cap <= 0) return 0;
    b[0] = 0;
    cat(b, "# SOMA: botones de los mandos (perfil VID:PID y, por funcion, control/alternativo)\n", cap);
    for (int i = 0; i < g_np; i++) {
        char h[8]; cat(b, "perfil ", cap); hex4(h, g_p[i].vid); cat(b, h, cap); cat(b, ":", cap); hex4(h, g_p[i].pid); cat(b, h, cap);
        for (int f = 0; f < MF_N; f++) { cat(b, " ", cap); hex4(h, g_p[i].c[f][0]); cat(b, h, cap); cat(b, "/", cap); hex4(h, g_p[i].c[f][1]); cat(b, h, cap); }
        cat(b, "\n", cap);
    }
    if (g_swap) cat(b, "intercambiados\n", cap);
    int n = 0; while (b[n]) n++;
    return n;
}
static int hexv(const char *s, int n, uint16_t *v)
{
    uint32_t x = 0;
    for (int i = 0; i < n; i++) {
        char c = s[i]; int d = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (d < 0) return 0;
        x = (x << 4) | (uint32_t)d;
    }
    *v = (uint16_t)x; return 1;
}
static int valido(uint16_t c)
{
    int t = c >> 8, a = c & 0xFF;
    return !c || (t == 1 && a >= 1 && a <= 32) || (t == 2 && a < 16) || (t == 3 && a < 4);
}
int mandos_perfiles_lee(const char *t, int n)
{
    int leidos = 0, i = 0;
    while (i < n) {
        int j = i; while (j < n && t[j] != '\n') j++;
        const char *l = t + i; int ln = j - i;
        if (ln >= 12 && l[0] == 'p' && l[1] == 'e' && l[2] == 'r' && l[3] == 'f' && l[4] == 'i' && l[5] == 'l' && l[6] == ' ') {
            uint16_t vid, pid; struct mando_perfil p;
            if (hexv(l + 7, 4, &vid) && l[11] == ':' && hexv(l + 12, 4, &pid) && ln >= 16 + MF_N * 10) {
                cero(&p, sizeof p); p.vid = vid; p.pid = pid; int ok = 1;
                for (int f = 0; f < MF_N && ok; f++) {
                    const char *q = l + 16 + f * 10;
                    if (q[0] != ' ' || q[5] != '/' || !hexv(q + 1, 4, &p.c[f][0]) || !hexv(q + 6, 4, &p.c[f][1]) || !valido(p.c[f][0]) || !valido(p.c[f][1])) ok = 0;
                }
                if (ok) { *nuevo_perfil(vid, pid) = p; leidos++; }
            }
        } else if (ln >= 14 && l[0] == 'i' && l[1] == 'n' && l[2] == 't') g_swap = 1;
        i = j + 1;
    }
    if (leidos) g_cambios++;
    return leidos;
}

/* ================================================================ los conectados */
int mandos_conecta(int dueno, int tipo, uint16_t vid, uint16_t pid, const char *nombre, const uint8_t *desc, uint32_t n)
{
    struct mando_disp d;
    if (tipo == MT_HID) { if (mandos_parsea(desc, n, &d) != 0) return -1; }
    else if (tipo != MT_XBOX360 && tipo != MT_XBOXONE) return -1;
    else { cero(&d, sizeof d); d.botones = 11; d.ejes = 0x3F; d.hat = 1; }
    for (int r = 0; r < MANDOS_MAX; r++) {
        if (g_m[r].usado) continue;
        struct mando *m = &g_m[r];
        cero(m, sizeof *m);
        m->tipo = tipo; m->dueno = dueno; m->vid = vid; m->pid = pid; m->d = d;
        cpy(m->nombre, nombre && *nombre ? nombre : mandos_nombre_tipo(tipo), sizeof m->nombre);
        m->e.hat = -1; m->reposo.hat = -1;
        if (tipo != MT_HID) { m->e.ejes[2] = m->e.ejes[5] = -32768; m->reposo = m->e; m->con_reposo = 1; }   /* los gatillos de los Xbox descansan abajo */
        m->usado = 1;
        mandos_perfil(r);
        g_cambios++;
        return r;
    }
    return -1;
}
void mandos_desconecta_dueno(int dueno)
{
    for (int r = 0; r < MANDOS_MAX; r++) if (g_m[r].usado && g_m[r].dueno == dueno) { g_m[r].usado = 0; g_cambios++; }
}
void mandos_informe(int r, const uint8_t *rep, uint32_t len)
{
    if (r < 0 || r >= MANDOS_MAX || !g_m[r].usado) return;
    struct mando *m = &g_m[r];
    struct mando_estado e = m->e;
    int ok = 1;
    if (m->tipo == MT_HID) mandos_decodifica(&m->d, rep, len, &e);
    else if (m->tipo == MT_XBOX360) ok = mandos_xbox360(rep, len, &e);
    else ok = mandos_xboxone(rep, len, &e);
    if (!ok) return;
    m->e = e; m->informes++;
    if (!m->con_reposo) { m->reposo = e; m->con_reposo = 1; }
}
const struct mando *mandos_get(int r) { return r >= 0 && r < MANDOS_MAX && g_m[r].usado ? &g_m[r] : 0; }
int mandos_cuantos(void) { int n = 0; for (int r = 0; r < MANDOS_MAX; r++) n += g_m[r].usado != 0; return n; }
uint32_t mandos_cambios(void) { return g_cambios; }

/* ================================================================ controles */
int mandos_activo(const struct mando *m, uint16_t c)
{
    if (!m || !c) return 0;
    int t = c >> 8, a = c & 0xFF;
    if (t == 1) return a >= 1 && a <= 32 && ((m->e.botones >> (a - 1)) & 1u);
    if (t == 2) {
        int e = (a >> 1) & 7, pos = a & 1;
        int32_t dv = (int32_t)m->e.ejes[e] - (m->con_reposo ? m->reposo.ejes[e] : 0);
        return pos ? dv > 16384 : dv < -16384;
    }
    if (t == 3) {
        int h = m->e.hat;
        if (h < 0) return 0;
        switch (a) { case 0: return h == 7 || h <= 1; case 1: return h >= 1 && h <= 3; case 2: return h >= 3 && h <= 5; case 3: return h >= 5; }
    }
    return 0;
}
uint32_t mandos_funciones(const struct mando *m, const struct mando_perfil *p)
{
    if (!m || !p) return 0;
    uint32_t f = 0;
    for (int k = 0; k < MF_N; k++) if (mandos_activo(m, p->c[k][0]) || mandos_activo(m, p->c[k][1])) f |= 1u << k;
    return f;
}
/* base[0]: botones; base[1]: bits 0-15 ejes (2 por eje), 16-19 cruceta */
static void foto(const struct mando *m, uint32_t base[2])
{
    base[0] = m->e.botones; base[1] = 0;
    for (int e = 0; e < 8; e++) for (int s = 0; s < 2; s++) if (mandos_activo(m, MC_EJE(e, s))) base[1] |= 1u << (e * 2 + s);
    for (int d = 0; d < 4; d++) if (mandos_activo(m, MC_HAT(d))) base[1] |= 1u << (16 + d);
}
void mandos_base(const struct mando *m, uint32_t base[2]) { if (m) foto(m, base); else base[0] = base[1] = 0; }
uint16_t mandos_captura(const struct mando *m, uint32_t base[2])
{
    if (!m) return 0;
    uint32_t a[2]; foto(m, a);
    base[0] &= a[0]; base[1] &= a[1];                                     /* lo que se solto ya cuenta como nuevo */
    uint32_t nb = a[0] & ~base[0], nx = a[1] & ~base[1];
    for (int b = 0; b < 32; b++) if (nb >> b & 1u) return MC_BOTON(b + 1);
    for (int d = 0; d < 4; d++) if (nx >> (16 + d) & 1u) return MC_HAT(d);
    for (int k = 0; k < 16; k++) if (nx >> k & 1u) return MC_EJE(k >> 1, k & 1);
    return 0;
}

static const char *const XN[] = { "A", "B", "X", "Y", "LB", "RB", "Back / View", "Start / Menu", "Stick izq. (pulsar)", "Stick der. (pulsar)", "Bot\303\263n Xbox" };
static const char *const PS[] = { "Cuadrado", "Cruz", "C\303\255rculo", "Tri\303\241ngulo", "L1", "R1", "L2", "R2", "Share / Create", "Options", "L3", "R3", "PS", "Panel t\303\241ctil", "Micr\303\263fono" };
static const char *const EJ[] = { "Eje X", "Eje Y", "Eje Z", "Eje Rx", "Eje Ry", "Eje Rz", "Deslizador", "Rueda" };
static const char *const DIR[] = { "arriba", "derecha", "abajo", "izquierda" };
const char *mandos_nombre_control(uint16_t c, int tipo, uint16_t vid, char *b, int cap)
{
    if (cap <= 0) return b;
    b[0] = 0;
    int t = c >> 8, a = c & 0xFF, xbox = tipo == MT_XBOX360 || tipo == MT_XBOXONE;
    if (!c) { cpy(b, "\342\200\224", cap); return b; }
    if (t == 1) {
        if (xbox && a >= 1 && a <= 11) cpy(b, XN[a - 1], cap);
        else if (sony(vid) && a >= 1 && a <= 15) cpy(b, PS[a - 1], cap);
        else { char n[4]; n[0] = (char)(a >= 10 ? '0' + a / 10 : '0' + a); n[1] = a >= 10 ? (char)('0' + a % 10) : 0; n[2] = 0; cpy(b, "Bot\303\263n ", cap); cat(b, n, cap); }
        return b;
    }
    if (t == 2) {
        int e = (a >> 1) & 7, pos = a & 1;
        if (xbox && (e == 2 || e == 5)) { cpy(b, e == 2 ? "LT" : "RT", cap); return b; }
        if (sony(vid) && (e == 3 || e == 4)) { cpy(b, e == 3 ? "L2" : "R2", cap); return b; }
        int izq = e == 0 || e == 1, der = xbox ? (e == 3 || e == 4) : sony(vid) ? (e == 2 || e == 5) : 0;
        int vert = e == 1 || (xbox ? e == 4 : e == 5);
        if (izq || der) {
            cpy(b, izq ? "Stick izq. " : "Stick der. ", cap);
            cat(b, vert ? (pos ? "abajo" : "arriba") : (pos ? "derecha" : "izquierda"), cap);
            return b;
        }
        cpy(b, EJ[e], cap); cat(b, pos ? " +" : " \342\210\222", cap);
        return b;
    }
    if (t == 3 && a < 4) { cpy(b, "Cruceta ", cap); cat(b, DIR[a], cap); return b; }
    cpy(b, "?", cap); return b;
}
const char *mandos_nombre_tipo(int tipo)
{
    return tipo == MT_XBOX360 ? "Mando Xbox 360" : tipo == MT_XBOXONE ? "Mando Xbox One / Series" : tipo == MT_HID ? "Mando USB" : "Mando";
}

/* ================================================================ jugadores */
void mandos_intercambia(void) { g_swap = !g_swap; g_cambios++; }
int mandos_intercambiados(void) { return g_swap; }
int mandos_jugador(int j)
{
    int lista[MANDOS_MAX], n = 0;
    for (int r = 0; r < MANDOS_MAX; r++) if (g_m[r].usado) lista[n++] = r;
    int k = g_swap ? 1 - j : j;
    return j >= 0 && j < 2 && k >= 0 && k < n ? lista[k] : -1;
}
int mandos_jugador_de(int r) { return mandos_jugador(0) == r && r >= 0 ? 0 : mandos_jugador(1) == r && r >= 0 ? 1 : -1; }
/* DualShock 4 (informe 0x05) y DualSense (informe 0x02, por USB): barra de luz azul para el jugador 1, roja para el 2 y blanca
 * tenue sin jugador; en el DualSense, ademas, los LED de jugador (uno en el centro, o dos) */
int mandos_informe_luz(uint16_t vid, uint16_t pid, int j, uint8_t *o, int cap)
{
    if (vid != 0x054C || cap < 63) return 0;
    static const uint8_t COL[3][3] = { { 0, 0, 255 }, { 255, 0, 0 }, { 40, 40, 40 } };
    const uint8_t *c = COL[j == 0 ? 0 : j == 1 ? 1 : 2];
    for (int i = 0; i < 63; i++) o[i] = 0;
    if (pid == 0x0CE6 || pid == 0x0DF2) {                                 /* DualSense (y Edge) */
        o[0] = 0x02;
        o[2] = 0x04 | 0x10;                                               /* barra de luz y LED de jugador */
        o[39] = 0x02;                                                     /* ajuste de la barra: */
        o[42] = 0x02;                                                     /* apagar la animacion del arranque */
        o[44] = (uint8_t)(j == 0 ? 0x04 : j == 1 ? 0x0A : 0x00);
        o[45] = c[0]; o[46] = c[1]; o[47] = c[2];
        return 48;
    }
    if (pid == 0x05C4 || pid == 0x09CC || pid == 0x0BA0) {                 /* DualShock 4 */
        o[0] = 0x05; o[1] = 0x02;                                         /* solo la barra de luz */
        o[6] = c[0]; o[7] = c[1]; o[8] = c[2];
        return 32;
    }
    return 0;
}
uint32_t mandos_funciones_jugador(int j)
{
    int r = mandos_jugador(j);
    if (r < 0) return 0;
    const struct mando *m = &g_m[r];
    const struct mando_perfil *p = busca_perfil(m->vid, m->pid);
    return p ? mandos_funciones(m, p) : 0;
}
void mandos_reinicia(void) { cero(g_m, sizeof g_m); cero(g_p, sizeof g_p); g_np = 0; g_swap = 0; g_cambios++; }
