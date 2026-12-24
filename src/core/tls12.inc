/* SOMA_1018_TLS12: cliente TLS 1.2 (RFC 5246) para las webs que aun no hablan 1.3. Lo incluye tls13.c; solo se ofrece con
 * tls13_connect_web (el navegador). Solo lo que sigue siendo seguro: claves efimeras (ECDHE con X25519 o P-256) y AES-128-GCM con SHA-256, con el certificado
 * comprobado igual que en 1.3 y la firma de las claves efimeras. No hay intercambio RSA, CBC, SHA-1, compresion, reanudacion ni
 * renegociacion: un servidor que solo ofrezca eso no conecta. El orden de los mensajes es fijo: cualquier otro cierra la conexion. */
static void prf12(const uint8_t *sec, uint32_t secn, const char *lab, const uint8_t *seed, uint32_t sn, uint8_t *out, uint32_t on)
{
    uint8_t a[32], m[32 + 24 + 64], h[32]; uint32_t ln = 0; while (lab[ln]) ln++;
    mcp(m + 32, lab, ln); mcp(m + 32 + ln, seed, sn);
    hmac_sha256(sec, secn, m + 32, ln + sn, a);
    while (on) {
        mcp(m, a, 32); hmac_sha256(sec, secn, m, 32 + ln + sn, h);
        uint32_t k = on < 32 ? on : 32; mcp(out, h, k); out += k; on -= k;
        hmac_sha256(sec, secn, a, 32, h); mcp(a, h, 32);
    }
}
static void nonce12(const uint8_t sal[4], const uint8_t ex[8], uint8_t n[12]) { mcp(n, sal, 4); mcp(n + 4, ex, 8); }
static void aad12(uint64_t seq, int ty, uint32_t n, uint8_t a[13])
{
    for (int i = 0; i < 8; i++) a[i] = (uint8_t)(seq >> (56 - 8 * i));
    a[8] = (uint8_t)ty; a[9] = 3; a[10] = 3; a[11] = (uint8_t)(n >> 8); a[12] = (uint8_t)n;
}
/* descifra el registro actual; devuelve su tipo y deja el texto en t->plain; <0 error */
static int open12(struct tls13 *t, uint32_t *plen)
{
    uint32_t cl = (uint32_t)(t->rec[3] << 8 | t->rec[4]); if (cl < 8 + 16) return -TLS_E_DECRYPT;
    uint32_t n = cl - 24; if (n > 16384) return -TLS_E_SIZE;
    uint8_t no[12], ad[13]; nonce12(t->siv, t->rec + 5, no); aad12(t->sseq, t->rec[0], n, ad);
    if (t->rec[1] != 3 || t->rec[2] != 3 || gcm128_open(t->sk, no, ad, 13, t->rec + 13, n, t->rec + 13 + n, t->plain)) return -TLS_E_DECRYPT;
    t->sseq++; *plen = n; return t->rec[0];
}
static int send12(struct tls13 *t, int ty, const uint8_t *d, uint32_t n)
{
    if (n > 16384) return -TLS_E_SIZE;
    uint8_t *o = t->out, no[12], ad[13]; uint32_t cl = n + 24;
    o[0] = (uint8_t)ty; o[1] = 3; o[2] = 3; o[3] = (uint8_t)(cl >> 8); o[4] = (uint8_t)cl;
    aad12(t->cseq, ty, n, ad); mcp(o + 5, ad, 8); nonce12(t->civ, o + 5, no);          /* la parte explicita es el contador: no se repite */
    mcp(o + 13, d, n); gcm128_seal(t->ck, no, ad, 13, o + 13, n, o + 13, o + 13 + n);
    t->cseq++;
    return t->io.send(t->io.ctx, o, 5 + cl) ? -TLS_E_IO : 0;
}

/* ---- saludo: los mensajes llegan sin cifrar, varios por registro o partidos entre varios */
struct s12 { struct tls13 *t; struct sha256_ctx th; uint32_t off, len; uint64_t fin; };    /* th: huella del saludo; off/len: lo leido del registro actual */
static int reg12(struct s12 *s, int tipo)                                       /* trae el registro siguiente, que ha de ser de ese tipo; 0 bien */
{
    struct tls13 *t = s->t;
    for (;;) {
        uint64_t now = t->io.now_ms(); if (now >= s->fin) return TLS_E_TIMEOUT;
        int r = read_record(t, (uint32_t)(s->fin - now)); if (r == 1) continue;
        if (r < 0) return r == -100 ? TLS_E_IO : -r;
        s->off = 0; s->len = (uint32_t)(t->rec[3] << 8 | t->rec[4]);
        if (t->rec[0] == 21) { t->alert = s->len >= 2 ? t->rec[6] : 0; return TLS_E_ALERT; }
        return t->rec[0] == tipo && s->len ? 0 : TLS_E_PROTO;
    }
}
static int lee12(struct s12 *s, uint8_t *d, uint32_t n)                         /* n bytes del saludo (d = 0: se saltan); entran en la huella */
{
    while (n) {
        if (s->off == s->len) { rec_done(s->t); int e = reg12(s, 22); if (e) return e; }
        uint32_t k = s->len - s->off; if (k > n) k = n;
        sha256_update(&s->th, s->t->rec + 5 + s->off, k);
        if (d) { mcp(d, s->t->rec + 5 + s->off, k); d += k; }
        s->off += k; n -= k;
    }
    return 0;
}
static int cab12(struct s12 *s, int tipo, uint32_t *n)                          /* cabecera de un mensaje, que ha de ser ese */
{
    uint8_t h[4]; int e = lee12(s, h, 4); if (e) return e;
    *n = (uint32_t)h[1] << 16 | (uint32_t)h[2] << 8 | h[3];
    return h[0] == tipo ? 0 : h[0] == 13 ? TLS_E_CERTREQ : TLS_E_PROTO;
}
/* El ServerHello (s, con mlen de cuerpo) ya esta en el registro actual y dice 1.2. th: huella hasta el, incluido. 0 = conectado */
static int conecta12(struct tls13 *t, const uint8_t *s, uint32_t mlen, const struct sha256_ctx *th, const uint8_t cr[32], const uint8_t sid[32],
                     uint8_t priv[32], const uint8_t pub[32], const char *sni, uint64_t fin, int alpn)
{
    struct s12 S; S.t = t; S.th = *th; S.fin = fin; S.off = mlen + 4; S.len = (uint32_t)(t->rec[3] << 8 | t->rec[4]);
    uint8_t sr[32]; mcp(sr, s + 6, 32); uint32_t end = mlen + 4, p = 38, sidl = s[p]; int e, ems = 0;
    /* RFC 8446 4.1.3: un servidor que sabe 1.3 lo dice en su numero aleatorio aunque elija 1.2. Si esta la marca, alguien por el camino ha
     * quitado el 1.3 de nuestro saludo: no se sigue */
    static const uint8_t baja[7] = { 'D', 'O', 'W', 'N', 'G', 'R', 'D' }; int marca = sr[31] <= 1; for (int i = 0; i < 7; i++) if (sr[24 + i] != baja[i]) marca = 0;
    if (marca) return TLS_E_VERSION;
    if (s[4] != 3 || s[5] != 3) return TLS_E_VERSION;                            /* 1.0 y 1.1, no */
    if (sidl > 32 || p + 1 + sidl + 3 > end) return TLS_E_HELLO;
    if (sidl == 32) { int igual = 1; for (int i = 0; i < 32; i++) if (s[p + 1 + i] != sid[i]) igual = 0; if (igual) return TLS_E_HELLO; }    /* dice reanudar una sesion que no existe */
    p += 1 + sidl;
    int ec = s[p] == 0xC0 && s[p + 1] == 0x2B; if ((!ec && !(s[p] == 0xC0 && s[p + 1] == 0x2F)) || s[p + 2]) return TLS_E_HELLO;
    p += 3;
    if (p < end) {
        if (p + 2 > end) return TLS_E_HELLO;
        uint32_t xl = (uint32_t)(s[p] << 8 | s[p + 1]); p += 2; if (p + xl != end) return TLS_E_HELLO;
        while (p < end) {
            if (p + 4 > end) return TLS_E_HELLO;
            uint32_t ty = (uint32_t)(s[p] << 8 | s[p + 1]), l = (uint32_t)(s[p + 2] << 8 | s[p + 3]); p += 4; if (l > end - p) return TLS_E_HELLO;
            if (ty == 23) { if (l) return TLS_E_HELLO; ems = 1; }
            else if (ty == 0xFF01) { if (l != 1 || s[p]) return TLS_E_HELLO; }
            else if (ty == 16 && alpn) { if (l == 5 && s[p + 3] == 'h' && s[p + 4] == '2' && s[p + 2] == 2) t->h2 = 1; }
            else if (ty != 0 && ty != 11) return TLS_E_HELLO;                    /* algo que no se ha pedido */
            p += l;
        }
    }
    /* ---- Certificate: se guarda como el de 1.3 (contexto vacio y extensiones vacias), que es lo que entiende x509.c */
    uint32_t n, ln; uint8_t b[3];
    if ((e = cab12(&S, 11, &n)) != 0) return e;
    if (n < 3) return TLS_E_PROTO;
    if ((e = lee12(&S, b, 3)) != 0) return e;
    ln = (uint32_t)b[0] << 16 | (uint32_t)b[1] << 8 | b[2]; if (ln != n - 3) return TLS_E_PROTO;
    uint8_t *cm = t->certmsg; uint32_t cn = 4;
    while (ln) {
        if (ln < 3) return TLS_E_PROTO;
        if (cn + 3 > TLS_CERT_MAX) return TLS_E_CERT + X509_E_TOOLONG;
        if ((e = lee12(&S, cm + cn, 3)) != 0) return e;
        uint32_t l = (uint32_t)cm[cn] << 16 | (uint32_t)cm[cn + 1] << 8 | cm[cn + 2]; ln -= 3; cn += 3; if (l > ln) return TLS_E_PROTO;
        if (l > TLS_CERT_MAX || cn + l + 2 > TLS_CERT_MAX) return TLS_E_CERT + X509_E_TOOLONG;
        if ((e = lee12(&S, cm + cn, l)) != 0) return e;
        cn += l; ln -= l; cm[cn++] = 0; cm[cn++] = 0;
    }
    cm[0] = 0; cm[1] = (uint8_t)((cn - 4) >> 16); cm[2] = (uint8_t)((cn - 4) >> 8); cm[3] = (uint8_t)(cn - 4); t->certmsg_n = cn;
    /* ---- ServerKeyExchange: curva, punto y firma con la clave del certificado de (aleatorio nuestro, suyo, curva y punto) */
    uint8_t *k = t->cvmsg;
    if ((e = cab12(&S, 12, &n)) != 0) return e;
    if (n < 4 + 32 + 4 || n > TLS_CV_MAX) return TLS_E_PROTO;
    if ((e = lee12(&S, k, n)) != 0) return e;
    t->cvmsg_n = n;
    int p256 = k[2] == 0x17; uint32_t pl = p256 ? 65 : 32;
    if (k[0] != 3 || k[1] || (!p256 && k[2] != 0x1d) || k[3] != pl || n < 4 + pl + 4 || (p256 && k[4] != 4)) return TLS_E_PROTO;
    int verificado = 0;
    if (tls13_verify) {
        struct x509_key hoja; uint8_t m[64 + 4 + 65]; mcp(m, cr, 32); mcp(m + 32, sr, 32); mcp(m + 64, k, 4 + pl);
        int xr = x509_verify_tls_chain(cm, cn, sni, tls13_unix_time ? tls13_unix_time() : 0, &hoja);
        if (xr == X509_OK) xr = (hoja.type != X509_K_RSA) != ec ? X509_E_CV : x509_verify_tls12_ske(&hoja, k + 4 + pl, n - 4 - pl, m, 64 + 4 + pl);
        if (xr != X509_OK) return TLS_E_CERT + xr;
        verificado = 1;
    }
    /* ---- ServerHelloDone, y nada mas pegado detras */
    int pide = 0; e = cab12(&S, 14, &n);
    if (e == TLS_E_CERTREQ) {                                                    /* SOMA_1040: CertificateRequest: pregunta si tenemos certificado. Lo que admite no importa: se contesta que no */
        if (n > (1u << 17)) return TLS_E_SIZE;
        if ((e = lee12(&S, 0, n)) != 0) return e;
        pide = 1; e = cab12(&S, 14, &n); if (e == TLS_E_CERTREQ) return TLS_E_PROTO;
    }
    if (e) return e;
    if (n || S.off != S.len) return TLS_E_PROTO;
    rec_done(t);
    /* ---- secreto comun, ClientKeyExchange y claves */
    uint8_t z[64], ck[4 + 1 + 65], ms[48], sem[64], kb[40], hh[32]; uint32_t cl;
    if (p256) {
        for (int i = 0; ; i++) { ck[5] = 4; if (x509_p256_mul(priv, 0, ck + 6)) break; if (i > 8) return TLS_E_PROTO; tls_random(priv, 32); }
        if (!x509_p256_mul(priv, k + 5, z)) return TLS_E_PROTO;                  /* el punto no esta en la curva */
    } else {
        uint8_t d = 0; x25519(z, priv, k + 4); for (int i = 0; i < 32; i++) d |= z[i]; if (!d) return TLS_E_PROTO;     /* RFC 8422 5.11 */
        mcp(ck + 5, pub, 32);
    }
    for (int i = 0; i < 32; i++) priv[i] = 0;
    static const uint8_t nada[7] = { 11, 0, 0, 3, 0, 0, 0 }; if (pide) sha256_update(&S.th, nada, 7);       /* Certificate vacio (RFC 5246 7.4.6), antes de la clave */
    ck[0] = 16; ck[1] = 0; ck[2] = 0; ck[3] = (uint8_t)(pl + 1); ck[4] = (uint8_t)pl; cl = 5 + pl; sha256_update(&S.th, ck, cl);
    { struct sha256_ctx c = S.th; sha256_final(&c, hh); }
    if (ems) prf12(z, 32, "extended master secret", hh, 32, ms, 48);             /* RFC 7627 */
    else { mcp(sem, cr, 32); mcp(sem + 32, sr, 32); prf12(z, 32, "master secret", sem, 64, ms, 48); }
    mcp(sem, sr, 32); mcp(sem + 32, cr, 32); prf12(ms, 48, "key expansion", sem, 64, kb, 40);
    mcp(t->ck, kb, 16); mcp(t->sk, kb + 16, 16); mcp(t->civ, kb + 32, 4); mcp(t->siv, kb + 36, 4); t->cseq = t->sseq = 0;
    for (int i = 0; i < 64; i++) z[i] = 0;
    {
        uint8_t *o = t->out; uint32_t q = pide ? 7 : 0; static const uint8_t ccs[6] = { 20, 3, 3, 0, 1, 1 };
        o[0] = 22; o[1] = 3; o[2] = 3; o[3] = 0; o[4] = (uint8_t)(q + cl); mcp(o + 5, nada, q); mcp(o + 5 + q, ck, cl); mcp(o + 5 + q + cl, ccs, 6);
        if (t->io.send(t->io.ctx, o, 5 + q + cl + 6)) return TLS_E_IO;
        uint8_t f[16] = { 20, 0, 0, 12 }; prf12(ms, 48, "client finished", hh, 32, f + 4, 12); sha256_update(&S.th, f, 16);
        if (send12(t, 22, f, 16)) return TLS_E_IO;
    }
    /* ---- ChangeCipherSpec y Finished del servidor */
    if ((e = reg12(&S, 20)) != 0) return pide && e == TLS_E_ALERT ? TLS_E_CERTREQ : e;
    if (S.len != 1 || t->rec[5] != 1) return TLS_E_PROTO;
    rec_done(t);
    if ((e = reg12(&S, 22)) != 0) return e;
    {
        uint8_t v[12], d = 0; uint32_t m = 0; int ty = open12(t, &m); if (ty < 0) return -ty;
        sha256_final(&S.th, hh); prf12(ms, 48, "server finished", hh, 32, v, 12);
        if (m != 16 || t->plain[0] != 20 || t->plain[1] || t->plain[2] || t->plain[3] != 12) return TLS_E_FINISHED;
        for (int i = 0; i < 12; i++) d |= (uint8_t)(v[i] ^ t->plain[4 + i]);
        if (d) return TLS_E_FINISHED;
    }
    rec_done(t);
    for (int i = 0; i < 48; i++) ms[i] = 0;
    for (int i = 0; i < 40; i++) kb[i] = 0;
    t->v12 = 1; t->state = 1; t->cert_verified = verificado; return 0;
}
/* un registro con datos en t->rec; 1 = hay texto en t->plain, 0 = nada que dar, <0 = TLS_IO_* */
static int recibe12(struct tls13 *t)
{
    uint32_t n = 0; int ty = open12(t, &n); rec_done(t);
    if (ty < 0) { t->state = -1; t->err = -ty; return TLS_IO_ERR; }
    if (ty == 23) { if (!n) return 0; t->plain_n = n; t->plain_off = 0; return 1; }
    if (ty == 21) { t->alert = n >= 2 ? t->plain[1] : 0; if (n >= 2 && !t->plain[1]) { t->state = 2; return TLS_IO_EOF; } t->state = -1; t->err = TLS_E_ALERT; return TLS_IO_ERR; }
    if (ty == 22 && n == 4 && !t->plain[0] && !t->plain[1] && !t->plain[2] && !t->plain[3]) {     /* HelloRequest: no se renegocia; se le dice y se sigue */
        static const uint8_t no[2] = { 1, 100 }; if (!send12(t, 21, no, 2)) return 0;
        t->state = -1; t->err = TLS_E_IO; return TLS_IO_ERR;
    }
    t->state = -1; t->err = TLS_E_PROTO; return TLS_IO_ERR;
}
