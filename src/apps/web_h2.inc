/* SOMA_1000_HTTP2 (incluido en web_net.c, solo en el proceso del navegador): HTTP/2 (RFC 9113) con cabeceras HPACK (RFC 7541).
 * Con HTTP/1.1 cada conexion lleva una peticion cada vez, y el sistema tiene 8 para el navegador: una web de 300 trozos los pedia de cinco en cinco. Aqui
 * todas las peticiones a un servidor van a la vez por una sola conexion.
 * No hay hilos: cada peticion es una corrutina. La que encuentra la conexion libre lee de la red y reparte lo que llega a todas; las demas ceden el turno
 * hasta que lo suyo esta. La respuesta se deja como si fuera de HTTP/1.1 (linea de estado, cabeceras y cuerpo), y lo demas del navegador no se entera. */
#include "web_hpack.h"
#define H2_CON 16 /* SOMA_1101: eran 4 */                      /* conexiones a la vez */
#define H2_PET 64                      /* peticiones en marcha por conexion */
#define H2_VENTANA (6 << 20)           /* lo que se deja llegar sin acuse, por peticion */
#define H2_TROZO 16384
struct hp_ent { char *n; uint32_t nl, vl; };                             /* nombre y valor seguidos, cada uno con su 0 */
struct hp_tab { struct hp_ent e[256]; uint32_t ini, num, oct, max; };    /* cola circular; la primera es la mas nueva */
struct h2pet { uint32_t id; struct wb *out; struct wn_curso *C; uint32_t tope; int hl, fin, err, repite, sin_cuerpo, visto; int64_t env; uint32_t deuda; uint64_t t; };   /* env: lo que nos dejan enviar; deuda: recibido sin acusar */
struct h2con { int uso, muerta, adios, leyendo, escribe; uint8_t ip[4]; uint16_t port; char sni[96]; int h; struct tls13 *tls; struct tioctx ctx; uint64_t t, t_llega; uint32_t gen;
    uint32_t sig, max_pet; int64_t env, env_ini; uint32_t max_trozo, deuda; struct h2pet *p[H2_PET]; int np;
    struct hp_tab ent, sal; struct wb buf, cab; uint32_t cab_id; uint8_t cab_fin, avisa; };        /* avisa: el servidor ha cambiado el tope de la tabla y hay que decirle cual se usa */
static struct h2con s_h2[H2_CON];
static struct { char sni[96]; uint8_t si; uint64_t conectando; } s_h2_sabe[64]; static uint32_t s_h2_rr;      /* que servidores lo hablan: 1 si, 2 no, 0 no se sabe */
static int16_t s_hf[2][520]; static int s_hf_n;                          /* arbol de Huffman: hijo, o -(signo + 1) */

static void hf_haz(void)
{
    if (s_hf_n) return;
    s_hf_n = 1;
    for (int s = 0; s < 257; s++) { int n = 0; for (int b = HP_LAR[s] - 1; b >= 0; b--) { int k = HP_COD[s] >> b & 1; if (!b) { s_hf[k][n] = (int16_t)-(s + 1); break; } if (!s_hf[k][n]) s_hf[k][n] = (int16_t)s_hf_n++; n = s_hf[k][n]; } }
}
static int hf_lee(const uint8_t *d, uint32_t n, struct wb *o)
{
    hf_haz(); int q = 0, suelto = 0, unos = 1;
    for (uint32_t i = 0; i < n; i++) for (int b = 7; b >= 0; b--) {
        int k = d[i] >> b & 1; q = s_hf[k][q]; suelto++; if (!k) unos = 0;
        if (q < 0) { int s = -q - 1; if (s == 256) return -1; wb_addc(o, (char)s); q = 0; suelto = 0; unos = 1; } else if (!q) return -1;
    }
    return suelto > 7 || !unos ? -1 : 0;                                 /* el relleno son unos, menos de un octeto */
}
static int hp_num(const uint8_t *d, uint32_t n, uint32_t *i, int bits, uint32_t *v)
{
    if (*i >= n) return -1;
    uint32_t m = (1u << bits) - 1, x = d[(*i)++] & m; if (x < m) { *v = x; return 0; }
    for (int s = 0; s <= 21; s += 7) { if (*i >= n) return -1; uint32_t b = d[(*i)++]; x += (b & 127) << s; if (!(b & 128)) { *v = x; return 0; } }
    return -1;
}
static void hp_pon_num(struct wb *o, uint32_t v, int bits, int arr)
{
    uint32_t m = (1u << bits) - 1; if (v < m) { wb_addc(o, (char)(arr | (int)v)); return; }
    wb_addc(o, (char)(arr | (int)m)); v -= m; while (v >= 128) { wb_addc(o, (char)((v & 127) | 128)); v >>= 7; } wb_addc(o, (char)v);
}
static struct hp_ent *hp_de(struct hp_tab *t, uint32_t i) { return i < t->num ? &t->e[(t->ini + i) & 255] : 0; }
static void hp_echa(struct hp_tab *t) { struct hp_ent *e = hp_de(t, t->num - 1); t->oct -= e->nl + e->vl + 32; kfree(e->n); e->n = 0; t->num--; }
static void hp_mete(struct hp_tab *t, const char *n, uint32_t nl, const char *v, uint32_t vl)
{
    uint32_t z = nl + vl + 32; while (t->num && (t->oct + z > t->max || t->num >= 255)) hp_echa(t);
    if (z > t->max) return;
    char *q = (char *)kmalloc(nl + vl + 2); if (!q) { while (t->num) hp_echa(t); return; }      /* sin memoria: lo que se apunte despues sigue siendo lo mas nuevo en las dos puntas, y lo que falte da error al buscarlo */
    memcpy(q, n, nl); q[nl] = 0; memcpy(q + nl + 1, v, vl); q[nl + 1 + vl] = 0;
    t->ini = (t->ini + 255) & 255; t->e[t->ini].n = q; t->e[t->ini].nl = nl; t->e[t->ini].vl = vl; t->num++; t->oct += z;
}
static void hp_vacia(struct hp_tab *t) { while (t->num) hp_echa(t); }
static int hp_texto(const uint8_t *d, uint32_t n, uint32_t *i, struct wb *o)
{
    if (*i >= n) return -1;
    int h = d[*i] & 128; uint32_t l; if (hp_num(d, n, i, 7, &l) || l > n - *i) return -1;
    int r = 0; if (h) r = hf_lee(d + *i, l, o); else wb_addn(o, (const char *)d + *i, l);
    *i += l; return r || o->err ? -1 : 0;
}
/* un bloque de cabeceras entero -> texto de HTTP/1.1 en o (sin la linea en blanco); estado: :status */
static int hp_lee(struct hp_tab *t, const uint8_t *d, uint32_t n, struct wb *o, int *estado)
{
    struct wb N = {0}, V = {0}; int r = -1; uint32_t i = 0; *estado = 0;
    while (i < n) {
        uint8_t c = d[i]; uint32_t x; N.len = V.len = 0; int guarda = 0;
        if ((c & 0xE0) == 0x20) { if (hp_num(d, n, &i, 5, &x) || x > 4096) goto fin; t->max = x; while (t->num && t->oct > t->max) hp_echa(t); continue; }
        int todo = c & 128; if (hp_num(d, n, &i, todo ? 7 : c & 64 ? 6 : 4, &x)) goto fin;
        guarda = !todo && (c & 64); if (todo && !x) goto fin;
        if (x) {
            const char *en, *ev; if (x <= 61) { en = HP_FIJA[x - 1][0]; ev = HP_FIJA[x - 1][1]; } else { struct hp_ent *e = hp_de(t, x - 62); if (!e) goto fin; en = e->n; ev = e->n + e->nl + 1; }
            wb_add(&N, en); if (todo) wb_add(&V, ev);
        } else if (hp_texto(d, n, &i, &N)) goto fin;
        if (!todo && hp_texto(d, n, &i, &V)) goto fin;
        const char *nn = N.p ? N.p : "", *vv = V.p ? V.p : "";
        if (guarda) hp_mete(t, nn, N.len, vv, V.len);
        for (uint32_t k = 0; k < V.len; k++) if (V.p[k] == '\r' || V.p[k] == '\n' || !V.p[k]) V.p[k] = ' ';      /* no puede partir la cabecera en dos */
        if (N.len == 7 && !memcmp(nn, ":status", 7)) *estado = V.len ? wu_atoi(vv) : 0;
        else if (N.len && nn[0] != ':' && !wu_strnieq(nn, "transfer-encoding", 17) && !wu_strnieq(nn, "connection", 10)) { int mal = 0; for (uint32_t k = 0; k < N.len; k++) if ((uint8_t)N.p[k] <= ' ' || N.p[k] == ':') mal = 1; if (!mal) { wb_addn(o, N.p, N.len); wb_add(o, ": "); wb_addn(o, vv, V.len); wb_add(o, "\r\n"); } }
        if (o->len > (256u << 10)) goto fin;
    }
    r = N.err || V.err || o->err ? -1 : 0;
fin: wb_free(&N); wb_free(&V); return r;
}
static void hp_pon(struct hp_tab *t, struct wb *o, const char *n, uint32_t nl, const char *v, uint32_t vl, int guarda)
{
    uint32_t ix = 0;
    for (uint32_t i = 0; i < 61; i++) if (wu_strlen(HP_FIJA[i][0]) == nl && !memcmp(HP_FIJA[i][0], n, nl)) { if (wu_strlen(HP_FIJA[i][1]) == vl && vl && !memcmp(HP_FIJA[i][1], v, vl)) { hp_pon_num(o, i + 1, 7, 128); return; } if (!ix) ix = i + 1; }
    for (uint32_t i = 0; i < t->num; i++) { struct hp_ent *e = hp_de(t, i); if (e->nl == nl && !memcmp(e->n, n, nl)) { if (e->vl == vl && !memcmp(e->n + nl + 1, v, vl)) { hp_pon_num(o, i + 62, 7, 128); return; } if (!ix) ix = i + 62; } }
    if (guarda && nl + vl + 32 > t->max) guarda = 0;
    hp_pon_num(o, ix, guarda ? 6 : 4, guarda ? 64 : 0); if (!ix) { hp_pon_num(o, nl, 7, 0); wb_addn(o, n, nl); }
    hp_pon_num(o, vl, 7, 0); wb_addn(o, v, vl); if (guarda) hp_mete(t, n, nl, v, vl);
}
/* ---------------- tramas */
static int h2_manda(struct h2con *c, const void *d, uint32_t n)           /* entero, sin que otra corrutina se cuele en medio */
{
    while (c->escribe && !c->muerta) unet_idle();
    if (c->muerta) return -1;
    c->escribe = 1; int r = tls13_send(c->tls, d, n); c->escribe = 0; if (r < 0) c->muerta = 1;
    return r < 0 ? -1 : 0;
}
static void h2_cab(struct wb *o, uint32_t n, int tipo, int marcas, uint32_t id) { char h[9] = { (char)(n >> 16), (char)(n >> 8), (char)n, (char)tipo, (char)marcas, (char)(id >> 24), (char)(id >> 16), (char)(id >> 8), (char)id }; wb_addn(o, h, 9); }
static void h2_u32(struct wb *o, uint32_t v) { char h[4] = { (char)(v >> 24), (char)(v >> 16), (char)(v >> 8), (char)v }; wb_addn(o, h, 4); }
static void h2_trama4(struct h2con *c, int tipo, uint32_t id, uint32_t v) { struct wb o = {0}; h2_cab(&o, 4, tipo, 0, id); h2_u32(&o, v); if (!o.err) (void)h2_manda(c, o.p, o.len); wb_free(&o); }
static uint32_t rd32(const uint8_t *d) { return (uint32_t)d[0] << 24 | (uint32_t)d[1] << 16 | (uint32_t)d[2] << 8 | d[3]; }
static struct h2pet *h2_de(struct h2con *c, uint32_t id) { for (int i = 0; i < H2_PET; i++) if (c->p[i] && c->p[i]->id == id) return c->p[i]; return 0; }
static void cab_viva(struct wn_curso *C, const char *hp, int hl, int trozos);
static int h2_cabeceras(struct h2con *c)                                  /* el bloque de c->cab esta entero */
{
    struct h2pet *p = h2_de(c, c->cab_id); struct wb t = {0}; int st, r = hp_lee(&c->ent, (const uint8_t *)c->cab.p, c->cab.len, &t, &st);
    c->cab.len = 0; c->cab_id = 0; if (r) { wb_free(&t); return -1; }      /* las tablas ya no coinciden: la conexion no vale */
    if (p && p->hl < 0 && st >= 200) {
        char l[40]; uint32_t k = wu_copy(l, "HTTP/1.1 ", sizeof l); k += (uint32_t)wu_itoa(st, l + k); l[k] = 0; wu_copy(l + k, " \r\n", sizeof l - k);
        wb_add(p->out, l); if (t.p) wb_addn(p->out, t.p, t.len); wb_add(p->out, "\r\n"); p->hl = (int)p->out->len; if (p->out->err) p->err = -3; else cab_viva(p->C, p->out->p, p->hl, 0);
    }
    if (p) { p->visto = 1; p->t = web_now_ms(); if (c->cab_fin) p->fin = 1; }
    wb_free(&t); return 0;
}
static int h2_trama(struct h2con *c, int tipo, int mar, uint32_t id, const uint8_t *d, uint32_t n)       /* -1: la conexion no vale */
{
    struct h2pet *p = id ? h2_de(c, id) : 0; if (c->cab_id && (tipo != 9 || id != c->cab_id)) return -1;
    switch (tipo) {
    case 0: {                                                            /* DATA */
        uint32_t tot = n; if (!id) return -1;
        if (mar & 8) { if (!n || d[0] >= n) return -1; n -= 1u + d[0]; d++; }
        c->deuda += tot; if (c->deuda >= 1u << 20) { h2_trama4(c, 8, 0, c->deuda); c->deuda = 0; }
        if (!p) return 0;
        p->t = web_now_ms(); if (p->hl < 0) return -1;
        if (!p->sin_cuerpo && !p->err && n) { if (p->out->len + n > p->tope) { p->C->corte = WN_CORTE_TAMANO; p->fin = 1; h2_trama4(c, 3, id, 8); return 0; } wb_addn(p->out, (const char *)d, n); if (p->out->err) p->err = -3; else curso_entrega(p->C, p->out->p, p->out->len); }
        if (mar & 1) p->fin = 1; else { p->deuda += tot; if (p->deuda >= H2_VENTANA / 4) { h2_trama4(c, 8, id, p->deuda); p->deuda = 0; } }
        return 0; }
    case 1:                                                              /* HEADERS */
        if (!id) return -1;
        if (mar & 8) { if (!n || d[0] >= n) return -1; n -= 1u + d[0]; d++; }
        if (mar & 32) { if (n < 5) return -1; d += 5; n -= 5; }
        c->cab_id = id; c->cab_fin = mar & 1; c->cab.len = 0; wb_addn(&c->cab, (const char *)d, n); return c->cab.err ? -1 : mar & 4 ? h2_cabeceras(c) : 0;
    case 9: if (!c->cab_id || c->cab.len + n > (512u << 10)) return -1;   /* CONTINUATION */
        wb_addn(&c->cab, (const char *)d, n); return c->cab.err ? -1 : mar & 4 ? h2_cabeceras(c) : 0;
    case 3: if (n != 4) return -1;                                        /* RST_STREAM: 7 = no la ha mirado, se puede repetir */
        if (p && !p->fin) { uint32_t e = rd32(d); if (e == 0) p->fin = 1; else { p->err = -5; p->repite = e == 7; } }
        return 0;
    case 4:                                                              /* SETTINGS */
        if (id || (mar & 1 ? n : n % 6)) return -1;
        if (mar & 1) return 0;
        for (; n; n -= 6, d += 6) {
            uint32_t k = (uint32_t)d[0] << 8 | d[1], v = rd32(d + 2);
            if (k == 1) { uint32_t m = v < 4096 ? v : 4096; if (m != c->sal.max) c->avisa = 1; c->sal.max = m; while (c->sal.num && c->sal.oct > m) hp_echa(&c->sal); }
            else if (k == 3) c->max_pet = v; else if (k == 4) { if (v > 0x7fffffff) return -1; int64_t q = (int64_t)v - c->env_ini; c->env_ini = v; for (int i = 0; i < H2_PET; i++) if (c->p[i]) c->p[i]->env += q; } else if (k == 5 && v >= 16384 && v <= 0xffffff) c->max_trozo = v;
        }
        { struct wb o = {0}; h2_cab(&o, 0, 4, 1, 0); int r = o.err ? -1 : h2_manda(c, o.p, o.len); wb_free(&o); return r; }
    case 5: return -1;                                                   /* PUSH_PROMISE: se le ha dicho que no */
    case 6: if (n != 8 || id) return -1;                                  /* PING */
        if (!(mar & 1)) { struct wb o = {0}; h2_cab(&o, 8, 6, 1, 0); wb_addn(&o, (const char *)d, 8); int r = o.err ? -1 : h2_manda(c, o.p, o.len); wb_free(&o); return r; }
        return 0;
    case 7: { if (n < 8) return -1;                                       /* GOAWAY: las de despues de esa no las ha mirado */
        uint32_t u = rd32(d) & 0x7fffffff; c->adios = 1; for (int i = 0; i < H2_PET; i++) if (c->p[i] && c->p[i]->id > u && !c->p[i]->fin) { c->p[i]->err = -5; c->p[i]->repite = 1; } return 0; }
    case 8: { if (n != 4) return -1; int64_t v = rd32(d) & 0x7fffffff; if (id) { if (p) p->env += v; } else c->env += v; return 0; }
    default: return 0;
    }
}
/* lee lo que haya (hasta ms) y lo reparte */
static void h2_lee(struct h2con *c, uint32_t ms)
{
    if (c->leyendo || c->muerta) return;
    c->leyendo = 1; char *t = (char *)kmalloc(16384); int n = t ? tls13_recv(c->tls, t, 16384, ms) : TLS_IO_ERR;
    if (n > 0) {
        c->t_llega = web_now_ms(); wb_addn(&c->buf, t, (uint32_t)n); if (c->buf.err) c->muerta = 1;
        uint32_t i = 0; const uint8_t *b = (const uint8_t *)c->buf.p;
        while (!c->muerta && c->buf.len - i >= 9) {
            uint32_t l = (uint32_t)b[i] << 16 | (uint32_t)b[i + 1] << 8 | b[i + 2]; if (l > H2_TROZO) { c->muerta = 1; break; }
            if (c->buf.len - i < 9 + l) break;
            if (h2_trama(c, b[i + 3], b[i + 4], rd32(b + i + 5) & 0x7fffffff, b + i + 9, l)) c->muerta = 1;
            i += 9 + l;
        }
        if (i && c->buf.len >= i) { memmove(c->buf.p, c->buf.p + i, c->buf.len - i); c->buf.len -= i; }
        wu_tick();
    } else if (n == TLS_IO_EOF || n == TLS_IO_ERR) c->muerta = 1;
    if (t) kfree(t);
    c->leyendo = 0;
}
static void h2_cierra(struct h2con *c)                                    /* sin peticiones en marcha y sin nadie leyendo o escribiendo */
{
    if (!c->uso) return;
    c->tls->io.ctx = &c->ctx; if (!c->muerta) tls13_close(c->tls);
    kfree(c->tls); tcp_close(c->h); hp_vacia(&c->ent); hp_vacia(&c->sal); wb_free(&c->buf); wb_free(&c->cab); memset(c, 0, sizeof *c);
}
static int h2_quieta(const struct h2con *c) { return c->uso && !c->np && !c->leyendo && !c->escribe; }
static int h2_sabe(const char *sni) { for (int i = 0; i < 64; i++) if (wu_streq(s_h2_sabe[i].sni, sni)) return i; return -1; }
static void h2_apunta(const char *sni, int si, int conectando)
{
    if (wu_strlen(sni) >= sizeof s_h2_sabe[0].sni) return;
    int i = h2_sabe(sni); if (i < 0) { i = (int)(s_h2_rr++ & 63); wu_copy(s_h2_sabe[i].sni, sni, sizeof s_h2_sabe[i].sni); s_h2_sabe[i].si = 0; }
    if (si) s_h2_sabe[i].si = (uint8_t)si;
    s_h2_sabe[i].conectando = conectando ? web_now_ms() : 0;
}
/* la conexion abierta con ese servidor que admita otra peticion; 0 = no hay */
static struct h2con *h2_busca(const uint8_t *ip, uint16_t port, const char *sni)
{
    for (int i = 0; i < H2_CON; i++) {
        struct h2con *c = &s_h2[i]; if (!c->uso) continue;
        if ((c->muerta || c->adios || c->gen != ka_gen()) && h2_quieta(c)) { h2_cierra(c); continue; }
        if (c->muerta || c->adios || c->gen != ka_gen() || c->port != port || !wu_streq(c->sni, sni) || c->sig > 0x3fffffff) continue;
        (void)ip; if (h2_quieta(c) && web_now_ms() - c->t > 3000) { h2_lee(c, 0); if (c->muerta || c->adios) { if (h2_quieta(c)) h2_cierra(c); continue; } }      /* llevaba parada: a ver si sigue ahi */
        return c;
    }
    return 0;
}
static int h2_suelta_vieja(void) { struct h2con *v = 0; for (int i = 0; i < H2_CON; i++) if (h2_quieta(&s_h2[i]) && (!v || s_h2[i].t < v->t)) v = &s_h2[i]; if (!v) return 0; h2_cierra(v); return 1; }
static void h2_poda(void) { for (int i = 0; i < H2_CON; i++) { struct h2con *c = &s_h2[i]; if (!h2_quieta(c)) continue; if (web_now_ms() - c->t > 60000 || c->muerta || c->adios) h2_cierra(c); } }
static struct h2con *h2_nueva(const uint8_t *ip, uint16_t port, const char *sni, int h, struct tls13 *tls)       /* se queda con h y con tls */
{
    struct h2con *c = 0; for (int v = 0; v < 2 && !c; v++) { for (int i = 0; i < H2_CON; i++) if (!s_h2[i].uso) { c = &s_h2[i]; break; } if (!c && !h2_suelta_vieja()) break; }
    if (!c || wu_strlen(sni) >= sizeof c->sni) return 0;
    memset(c, 0, sizeof *c); c->uso = 1; memcpy(c->ip, ip, 4); c->port = port; wu_copy(c->sni, sni, sizeof c->sni); c->h = h; c->tls = tls; c->ctx.h = h; tls->io.ctx = &c->ctx; c->gen = ka_gen(); c->t = web_now_ms();
    c->sig = 1; c->max_pet = 100; c->env = c->env_ini = 65535; c->max_trozo = 16384; c->ent.max = c->sal.max = 4096;
    struct wb o = {0}; wb_add(&o, "PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n"); h2_cab(&o, 12, 4, 0, 0); { static const uint8_t s[12] = { 0, 2, 0, 0, 0, 0, 0, 4, H2_VENTANA >> 24, H2_VENTANA >> 16 & 255, H2_VENTANA >> 8 & 255, H2_VENTANA & 255 }; wb_addn(&o, (const char *)s, 12); }
    h2_cab(&o, 4, 8, 0, 0); h2_u32(&o, 15u << 20); if (o.err || h2_manda(c, o.p, o.len)) c->muerta = 1;
    wb_free(&o); return c;
}
/* la peticion (en texto de HTTP/1.1) por la conexion c. Como http_exchange; -100: no ha llegado a atenderse y se puede repetir por otra */
static int h2_pide(struct h2con *c, const char *req, uint32_t rn, const char *body, uint32_t bn, struct wb *out, uint32_t tope, uint32_t tmo, int *hl, struct wn_curso *C)
{
    uint64_t fin = web_now_ms() + tmo; struct h2pet P; memset(&P, 0, sizeof P); P.out = out; P.C = C; P.tope = tope; P.hl = -1; P.t = web_now_ms(); C->h2 = 1; int hueco = -1;
    c->np++;                                                             /* desde ya: que no la cierren */
    for (;;) {                                                           /* sitio para una mas */
        if (c->muerta || c->adios) { c->np--; return -100; }
        int k = 0; hueco = -1; for (int i = 0; i < H2_PET; i++) if (c->p[i]) k++; else if (hueco < 0) hueco = i;
        if (hueco >= 0 && (uint32_t)k < c->max_pet && !c->escribe) break;
        if (C->aborta && *C->aborta) { c->np--; return -13; }
        if (web_now_ms() > fin) { c->np--; C->corte = WN_CORTE_TIEMPO; return -4; }
        if (c->leyendo) unet_idle(); else h2_lee(c, 20);
    }
    /* linea de peticion y cabeceras. El numero de peticion, la tabla y el envio, sin ceder el turno entre medias: las dos puntas tienen que ir a la par */
    struct wb b = {0}, o = {0}; const char *p = req, *e = req + rn, *m = p; while (p < e && *p != ' ') p++;
    uint32_t ml = (uint32_t)(p - m); const char *ru = ++p; while (p < e && *p != ' ') p++;
    uint32_t rl = (uint32_t)(p - ru); while (p < e && *p != '\n') p++;
    p++; const char *l0 = p, *host = c->sni; uint32_t hlen = wu_strlen(c->sni);
    for (const char *l = l0; l < e; ) { const char *z = l; while (z < e && *z != '\r') z++; if (wu_startsi(l, "host: ")) { host = l + 6; hlen = (uint32_t)(z - host); } l = z + 2; }
    if (c->avisa) { c->avisa = 0; hp_pon_num(&b, c->sal.max, 5, 0x20); }
    hp_pon(&c->sal, &b, ":method", 7, m, ml, 1); hp_pon(&c->sal, &b, ":scheme", 7, "https", 5, 1); hp_pon(&c->sal, &b, ":authority", 10, host, hlen, 1); hp_pon(&c->sal, &b, ":path", 5, ru, rl, 0);
    for (const char *l = l0; l < e; ) {
        const char *z = l; while (z < e && *z != '\r') z++;
        const char *q = l; while (q < z && *q != ':') q++;
        char n[80]; uint32_t nl = (uint32_t)(q - l);
        if (q < z && nl && nl < sizeof n) {
            for (uint32_t i = 0; i < nl; i++) n[i] = (char)wu_lower(l[i]);
            n[nl] = 0; const char *v = q + 1; while (v < z && *v == ' ') v++;
            if (!wu_streq(n, "host") && !wu_streq(n, "connection") && !wu_streq(n, "keep-alive") && !wu_streq(n, "transfer-encoding") && !wu_streq(n, "upgrade")) hp_pon(&c->sal, &b, n, nl, v, (uint32_t)(z - v), !wu_streq(n, "content-length") && !wu_streq(n, "referer") && !wu_streq(n, "authorization"));
        }
        l = z + 2;
    }
    P.sin_cuerpo = ml == 4 && !memcmp(m, "HEAD", 4); P.id = c->sig; c->sig += 2; P.env = c->env_ini; c->p[hueco] = &P;
    for (uint32_t i = 0, k = 0; !k || i < b.len; k++) { uint32_t n = b.len - i > c->max_trozo ? c->max_trozo : b.len - i; h2_cab(&o, n, k ? 9 : 1, (i + n >= b.len ? 4 : 0) | (!k && !bn ? 1 : 0), P.id); wb_addn(&o, b.p + i, n); i += n; }
    if (o.err || b.err || h2_manda(c, o.p, o.len)) { c->muerta = 1; if (!P.err) { P.err = -5; P.repite = 1; } }
    wb_free(&b); wb_free(&o);
    uint32_t en = 0; int rc = 0;
    for (;;) {
        if (P.err) { rc = P.err; break; }
        if (P.fin) break;
        curso_ojea(C, out->p, out->len, P.hl);                           /* SOMA_1030 */
        if (c->muerta) { rc = -5; break; }
        if (C->aborta && *C->aborta) { rc = -13; break; }
        if (C->inactividad && P.visto && P.t + tmo > fin) fin = P.t + tmo;
        if (C->tope) { if (c->t_llega + tmo > fin) fin = c->t_llega + tmo; if (fin > C->tope) fin = C->tope; }      /* SOMA_1117: la conexion trae otras cosas: su turno llegara */
        if (web_now_ms() > fin) { C->corte = WN_CORTE_TIEMPO; rc = out->len ? 0 : -4; if (!rc) h2_trama4(c, 3, P.id, 8); break; }
        if (en < bn && P.env > 0 && c->env > 0 && !c->escribe) {          /* el cuerpo, segun dejen */
            int64_t n = bn - en; if (n > P.env) n = P.env; if (n > c->env) n = c->env; if (n > c->max_trozo) n = c->max_trozo; if (n > 16384 - 9) n = 16384 - 9;
            struct wb q = {0}; h2_cab(&q, (uint32_t)n, 0, en + (uint32_t)n >= bn ? 1 : 0, P.id); wb_addn(&q, body + en, (uint32_t)n); P.env -= n; c->env -= n; en += (uint32_t)n; if (q.err || h2_manda(c, q.p, q.len)) c->muerta = 1;
            wb_free(&q); if (en < bn) continue;
        }
        if (c->leyendo) unet_idle(); else h2_lee(c, 50);
    }
    if ((rc == -13 || rc == -4) && !c->muerta) h2_trama4(c, 3, P.id, 8);  /* cancelada: que no siga mandando */
    c->p[hueco] = 0; c->np--; c->t = web_now_ms();
    int nada = !out->len; if (rc == -5 && nada && (P.repite || (!bn && !P.visto && ml == 3))) rc = -100;
    if (rc == -5 && !nada) { rc = 0; C->corte = WN_CORTE_RED; }
    if (c->muerta && h2_quieta(c)) h2_cierra(c);
    *hl = P.hl; if (rc == 0 && P.hl < 0) rc = -6;
    return rc;
}
/* 1 = con ese servidor las peticiones van todas por una conexion: no hay que racionarlas */
int wn_h2_de(const char *url) { struct wn_url *u = (struct wn_url *)kmalloc(sizeof *u); int r = 0; if (!u) return 0; if (!wn_url_parse(url, u) && u->has_host) { int i = h2_sabe(u->host); r = i >= 0 && s_h2_sabe[i].si == 1; } kfree(u); return r; }
