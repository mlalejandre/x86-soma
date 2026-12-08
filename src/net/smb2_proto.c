/* SOMA_613_SMB: cliente SMB2 con NTLMv2 (ver smb2_proto.h). Todo lo que llega del servidor se comprueba antes de usarlo: tamanos,
 * desplazamientos y estructuras dentro del mensaje. */
#include "smb2_proto.h"
#include "smb_md.h"
#include "../core/tlscrypto.h"

#define C_NEGOTIATE 0
#define C_SESSION   1
#define C_LOGOFF    2
#define C_TREE      3
#define C_TREE_DIS  4
#define C_CREATE    5
#define C_CLOSE     6
#define C_READ      8
#define C_WRITE     9
#define C_QUERYDIR  0x0E
#define ST_OK       0x00000000u
#define ST_MAS      0xC0000016u   /* STATUS_MORE_PROCESSING_REQUIRED */
#define ST_PENDIENTE 0x00000103u
#define ST_NO_MAS   0x80000006u   /* STATUS_NO_MORE_FILES */
#define ST_FIN      0xC0000011u   /* STATUS_END_OF_FILE */
#define H 64u                      /* cabecera SMB2 */

static void cp(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; for (uint32_t i = 0; i < n; i++) a[i] = b[i]; }
static void ceros(void *d, uint32_t n) { uint8_t *a = (uint8_t *)d; for (uint32_t i = 0; i < n; i++) a[i] = 0; }
static uint16_t r16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint64_t r64(const uint8_t *p) { return (uint64_t)r32(p) | (uint64_t)r32(p + 4) << 32; }
static void w16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void w32(uint8_t *p, uint32_t v) { w16(p, v); w16(p + 2, v >> 16); }
static void w64(uint8_t *p, uint64_t v) { w32(p, (uint32_t)v); w32(p + 4, (uint32_t)(v >> 32)); }
static void err(struct smb2 *s, const char *m) { uint32_t i = 0; while (m[i] && i + 1 < sizeof s->err) { s->err[i] = m[i]; i++; } s->err[i] = 0; }
static void err_st(struct smb2 *s, const char *m, uint32_t st)
{
    static const char HX[] = "0123456789ABCDEF";
    err(s, m); uint32_t i = 0; while (s->err[i]) i++;
    const char *t = " (estado 0x"; while (*t && i + 1 < sizeof s->err) s->err[i++] = *t++;
    for (int k = 7; k >= 0 && i + 1 < sizeof s->err; k--) s->err[i++] = HX[(st >> (4 * k)) & 15];
    if (i + 1 < sizeof s->err) s->err[i++] = ')';
    s->err[i] = 0;
}
/* texto -> UTF-16LE (solo el plano basico: lo de los nombres de archivo de siempre). bytes escritos */
static uint32_t a16(uint8_t *o, uint32_t cap, const char *t, int mayus, int barra)
{
    uint32_t k = 0;
    for (const uint8_t *p = (const uint8_t *)t; *p && k + 2 <= cap;) {
        uint32_t c = *p++;
        if (c >= 0xC0 && (*p & 0xC0) == 0x80) {
            if (c < 0xE0) { c = (c & 0x1F) << 6 | (*p++ & 0x3F); }
            else if (c < 0xF0 && (p[1] & 0xC0) == 0x80) { c = (c & 0x0F) << 12 | (uint32_t)(p[0] & 0x3F) << 6 | (p[1] & 0x3F); p += 2; }
            else { c = '?'; while ((*p & 0xC0) == 0x80) p++; }
        }
        if (barra && c == '/') c = '\\';
        if (mayus && c >= 'a' && c <= 'z') c -= 32;
        if (mayus && c >= 0xE0 && c <= 0xFE && c != 0xF7) c -= 32;
        w16(o + k, c); k += 2;
    }
    return k;
}
/* UTF-16LE -> UTF-8 (lo que no se sabe, '?'; sin caracteres de control) */
static void de16(char *o, uint32_t cap, const uint8_t *p, uint32_t n)
{
    uint32_t k = 0;
    for (uint32_t i = 0; i + 1 < n + 1 && i + 1 < n + 1 && i + 2 <= n && k + 4 < cap; i += 2) {
        uint32_t c = r16(p + i);
        if (c >= 0xD800 && c <= 0xDFFF) c = '?';
        if (c < 32) c = '?';
        if (c < 0x80) o[k++] = (char)c;
        else if (c < 0x800) { o[k++] = (char)(0xC0 | c >> 6); o[k++] = (char)(0x80 | (c & 0x3F)); }
        else { o[k++] = (char)(0xE0 | c >> 12); o[k++] = (char)(0x80 | ((c >> 6) & 0x3F)); o[k++] = (char)(0x80 | (c & 0x3F)); }
    }
    o[k] = 0;
}

/* ---------------------------------------------------------------- mandar y recibir un mensaje */
static void cabecera(struct smb2 *s, uint16_t cmd)
{
    uint8_t *h = s->b + 4;
    ceros(h, H);
    h[0] = 0xFE; h[1] = 'S'; h[2] = 'M'; h[3] = 'B';
    w16(h + 4, H); w16(h + 6, 1);                           /* CreditCharge */
    w16(h + 12, cmd); w16(h + 14, 31);                      /* CreditRequest */
    w64(h + 24, s->msg_id);
    w32(h + 36, s->arbol); w64(h + 40, s->sesion);
}
static int recibe_todo(struct smb2 *s, uint8_t *d, uint32_t n)
{
    uint32_t k = 0;
    while (k < n) { int r = s->io.rx(s->io.ctx, d + k, n - k, 30000); if (r <= 0) return -1; k += (uint32_t)r; }
    return 0;
}
/* manda los `n` bytes de cuerpo que hay tras la cabecera y espera la respuesta de ese mensaje. Devuelve el estado (o 0xFFFFFFFF) */
static uint32_t pide(struct smb2 *s, uint32_t n)
{
    uint8_t *h = s->b + 4;
    uint32_t tot = H + n;
    s->b[0] = 0; s->b[1] = (uint8_t)(tot >> 16); s->b[2] = (uint8_t)(tot >> 8); s->b[3] = (uint8_t)tot;
    uint16_t cmd = r16(h + 12);
    if (s->firmar && cmd != C_NEGOTIATE && cmd != C_SESSION) {
        w32(h + 16, r32(h + 16) | 0x8u);                    /* SMB2_FLAGS_SIGNED */
        ceros(h + 48, 16);
        uint8_t m[32]; hmac_sha256(s->clave, 16, h, tot, m); cp(h + 48, m, 16);
    }
    uint64_t id = s->msg_id++;
    if (s->io.tx(s->io.ctx, s->b, 4 + tot)) { err(s, "no se pudo mandar al servidor"); return 0xFFFFFFFFu; }
    for (int vuelta = 0; vuelta < 64; vuelta++) {
        uint8_t nb[4];
        if (recibe_todo(s, nb, 4)) { err(s, "el servidor no contesta"); return 0xFFFFFFFFu; }
        uint32_t len = (uint32_t)nb[1] << 16 | (uint32_t)nb[2] << 8 | nb[3];
        if (nb[0] != 0 || len < H || len > SMB2_BUF - 4) { err(s, "respuesta del servidor no valida"); return 0xFFFFFFFFu; }
        if (recibe_todo(s, h, len)) { err(s, "el servidor corto la conexion"); return 0xFFFFFFFFu; }
        s->bn = len;
        if (h[0] != 0xFE || h[1] != 'S' || h[2] != 'M' || h[3] != 'B' || r16(h + 4) != H) { err(s, "no es SMB2"); return 0xFFFFFFFFu; }
        uint32_t st = r32(h + 8), fl = r32(h + 16);
        if (r64(h + 24) != id) continue;                       /* otra cosa (no deberia pasar) */
        if (st == ST_PENDIENTE && (fl & 0x2)) continue;         /* respuesta provisional: la buena llega despues */
        if (s->firmar && cmd != C_SESSION && cmd != C_NEGOTIATE && st != ST_PENDIENTE) {
            if (!(fl & 0x8)) { err(s, "respuesta sin firmar"); return 0xFFFFFFFFu; }
            uint8_t f[16], m[32]; cp(f, h + 48, 16); ceros(h + 48, 16);
            hmac_sha256(s->clave, 16, h, len, m);
            uint8_t dif = 0; for (int i = 0; i < 16; i++) dif |= (uint8_t)(m[i] ^ f[i]);
            if (dif) { err(s, "la firma del servidor no cuadra"); return 0xFFFFFFFFu; }
        }
        if (cmd == C_SESSION && r64(h + 40)) s->sesion = r64(h + 40);
        if (cmd == C_TREE && st == ST_OK) s->arbol = r32(h + 36);
        return st;
    }
    err(s, "demasiadas respuestas provisionales"); return 0xFFFFFFFFu;
}
static const uint8_t *cuerpo(struct smb2 *s) { return s->b + 4 + H; }
static uint32_t cuerpo_n(struct smb2 *s) { return s->bn - H; }
/* un trozo [off, off+n) relativo al principio de la cabecera, comprobado */
static const uint8_t *trozo(struct smb2 *s, uint32_t off, uint32_t n) { return off >= H && n <= s->bn && off <= s->bn - n ? s->b + 4 + off : 0; }

/* ---------------------------------------------------------------- NTLMv2 */
void smb2_ntlmv2_hash(const char *usuario, const char *clave, const char *dominio, uint8_t out[16])
{
    uint8_t u16[512], nt[16]; uint32_t k = a16(u16, sizeof u16, clave ? clave : "", 0, 0);
    md4(u16, k, nt);
    k = a16(u16, 256, usuario ? usuario : "", 1, 0);
    k += a16(u16 + k, sizeof u16 - k, dominio ? dominio : "", 0, 0);
    hmac_md5(nt, 16, u16, k, out);
}
#define NTLM_FLAGS 0xE2088235u     /* UNICODE, REQUEST_TARGET, SIGN, NTLM, ALWAYS_SIGN, EXTENDED_SESSIONSECURITY, TARGET_INFO, 128, 56, VERSION? no */
static uint32_t ntlm_negocia(uint8_t *o)
{
    const char *sig = "NTLMSSP"; cp(o, sig, 8);
    w32(o + 8, 1); w32(o + 12, NTLM_FLAGS & ~0x40000000u & ~0x02000000u);   /* sin KEY_EXCH ni VERSION */
    ceros(o + 16, 16);
    return 32;
}
int smb2_sesion(struct smb2 *s, const char *usuario, const char *clave, const char *dominio)
{
    s->msg_id = 0; s->sesion = 0; s->arbol = 0; s->firmar = 0; s->err[0] = 0;
    /* NEGOTIATE: 2.0.2 y 2.1 */
    cabecera(s, C_NEGOTIATE);
    uint8_t *q = s->b + 4 + H;
    ceros(q, 40);
    w16(q, 36); w16(q + 2, 2); w16(q + 4, 1);               /* firmar permitido */
    s->io.azar(q + 12, 16);                                  /* ClientGuid */
    w16(q + 36, 0x0202); w16(q + 38, 0x0210);
    uint32_t st = pide(s, 40);
    if (st != ST_OK) { if (st != 0xFFFFFFFFu) err_st(s, "el servidor no habla SMB2", st); return -1; }
    const uint8_t *r = cuerpo(s);
    if (cuerpo_n(s) < 64 || r16(r) != 65) { err(s, "negociacion no valida"); return -1; }
    uint16_t modo = r16(r + 2); s->dialecto = r16(r + 4);
    if (s->dialecto != 0x0202 && s->dialecto != 0x0210) { err(s, "dialecto SMB no admitido"); return -1; }
    s->max_lee = r32(r + 32); s->max_escribe = r32(r + 36);
    if (s->max_lee > 65536u || !s->max_lee) s->max_lee = 65536u;
    if (s->max_escribe > 65536u || !s->max_escribe) s->max_escribe = 65536u;
    int exige_firma = (modo & 0x2) != 0;
    /* SESSION_SETUP 1: NTLMSSP NEGOTIATE */
    cabecera(s, C_SESSION);
    q = s->b + 4 + H; ceros(q, 24);
    w16(q, 25); q[3] = 1; w16(q + 12, H + 24);
    uint32_t tn = ntlm_negocia(q + 24); w16(q + 14, tn);
    st = pide(s, 24 + tn);
    if (st != ST_MAS) { err_st(s, "el servidor no acepto la autenticacion", st); return -1; }
    r = cuerpo(s);
    if (cuerpo_n(s) < 8 || r16(r) != 9) { err(s, "respuesta de sesion no valida"); return -1; }
    const uint8_t *ch = trozo(s, r16(r + 4), r16(r + 6)); uint32_t chn = r16(r + 6);
    if (!ch || chn < 48 || ch[0] != 'N' || ch[1] != 'T' || r32(ch + 8) != 2) { err(s, "reto NTLM no valido"); return -1; }
    uint8_t reto[8]; cp(reto, ch + 24, 8);
    uint32_t flags = r32(ch + 20);
    uint32_t tl = r16(ch + 40), toff = r32(ch + 44);
    if (toff > chn || tl > chn - toff || tl > 1024) { err(s, "reto NTLM no valido"); return -1; }
    uint8_t info[1024]; cp(info, ch + toff, tl);
    uint64_t marca = 0;                                       /* MsvAvTimestamp del servidor, si lo manda */
    for (uint32_t o = 0; o + 4 <= tl;) { uint16_t id = r16(info + o), l = r16(info + o + 2); if (id == 0 || o + 4u + l > tl) break; if (id == 7 && l == 8) marca = r64(info + o + 4); o += 4u + l; }
    if (!marca && s->io.ahora_ft) marca = s->io.ahora_ft();
    /* NTLMv2 */
    uint8_t v2[16]; smb2_ntlmv2_hash(usuario, clave, dominio, v2);
    static uint8_t blob[1100]; uint32_t bn = 0;
    blob[0] = 1; blob[1] = 1; ceros(blob + 2, 6); w64(blob + 8, marca); s->io.azar(blob + 16, 8); ceros(blob + 24, 4);
    bn = 28; cp(blob + bn, info, tl); bn += tl; ceros(blob + bn, 4); bn += 4;
    static uint8_t m2[1200]; cp(m2, reto, 8); cp(m2 + 8, blob, bn);
    uint8_t prueba[16]; hmac_md5(v2, 16, m2, 8 + bn, prueba);
    hmac_md5(v2, 16, prueba, 16, s->clave);                   /* clave de sesion (sin KEY_EXCH: la base) */
    /* SESSION_SETUP 2: NTLMSSP AUTHENTICATE */
    cabecera(s, C_SESSION);
    q = s->b + 4 + H; ceros(q, 24);
    w16(q, 25); q[3] = 1; w16(q + 12, H + 24);
    uint8_t *a = q + 24; uint32_t an = 64;
    cp(a, "NTLMSSP", 8); w32(a + 8, 3); ceros(a + 12, 52);
    uint8_t u16[600];
    /* LM: 24 ceros (con NTLMv2 no hace falta) */
    w16(a + 12, 24); w16(a + 14, 24); w32(a + 16, an); ceros(a + an, 24); an += 24;
    w16(a + 20, (uint16_t)(16 + bn)); w16(a + 22, (uint16_t)(16 + bn)); w32(a + 24, an); cp(a + an, prueba, 16); cp(a + an + 16, blob, bn); an += 16 + bn;
    uint32_t k = a16(u16, sizeof u16, dominio ? dominio : "", 0, 0); w16(a + 28, k); w16(a + 30, k); w32(a + 32, an); cp(a + an, u16, k); an += k;
    k = a16(u16, sizeof u16, usuario ? usuario : "", 0, 0); w16(a + 36, k); w16(a + 38, k); w32(a + 40, an); cp(a + an, u16, k); an += k;
    k = a16(u16, sizeof u16, "SOMA", 0, 0); w16(a + 44, k); w16(a + 46, k); w32(a + 48, an); cp(a + an, u16, k); an += k;
    w32(a + 56, an);                                          /* sin clave de sesion cifrada */
    w32(a + 60, flags & NTLM_FLAGS & ~0x40000000u & ~0x02000000u);
    w16(q + 14, an);
    st = pide(s, 24 + an);
    ceros(v2, 16); ceros(prueba, 16);
    if (st != ST_OK) { err_st(s, st == 0xC000006Du ? "usuario o contrasena incorrectos" : "el servidor no acepto la autenticacion", st); return -1; }
    r = cuerpo(s);
    uint16_t sflags = cuerpo_n(s) >= 4 ? r16(r + 2) : 0;
    int invitado = (sflags & 0x3) != 0 || !usuario || !usuario[0];
    s->firmar = exige_firma && !invitado;
    if (exige_firma && invitado) { err(s, "el servidor exige firmar y no se puede como invitado"); return -1; }
    return 0;
}
int smb2_arbol(struct smb2 *s, const char *servidor, const char *recurso)
{
    char ruta[300]; uint32_t k = 0;
    ruta[k++] = '\\'; ruta[k++] = '\\';
    for (const char *p = servidor; *p && k < 150; p++) ruta[k++] = *p;
    ruta[k++] = '\\';
    for (const char *p = recurso; *p && k + 1 < sizeof ruta; p++) ruta[k++] = *p;
    ruta[k] = 0;
    s->arbol = 0;
    cabecera(s, C_TREE);
    uint8_t *q = s->b + 4 + H; ceros(q, 8);
    w16(q, 9); w16(q + 4, H + 8);
    uint32_t n = a16(q + 8, 600, ruta, 0, 0); w16(q + 6, n);
    uint32_t st = pide(s, 8 + n);
    if (st != ST_OK) { err_st(s, st == 0xC00000CCu ? "esa carpeta compartida no existe" : st == 0xC0000022u ? "sin permiso para esa carpeta compartida" : "no se pudo abrir la carpeta compartida", st); return -1; }
    return 0;
}
int smb2_abre(struct smb2 *s, const char *ruta, int carpeta, int escribir, struct smb2_fid *f)
{
    while (*ruta == '/' || *ruta == '\\') ruta++;
    cabecera(s, C_CREATE);
    uint8_t *q = s->b + 4 + H; ceros(q, 56);
    w16(q, 57); w32(q + 4, 2);                                /* impersonacion */
    w32(q + 24, carpeta ? 0x00100081u : escribir ? 0x40120116u : 0x00120089u);   /* acceso */
    w32(q + 32, 7);                                           /* compartir: leer, escribir, borrar */
    w32(q + 36, escribir == 1 ? 5u : escribir == 2 ? 3u : 1u);   /* FILE_OVERWRITE_IF / FILE_OPEN_IF (seguir escribiendo) / FILE_OPEN */
    w32(q + 40, carpeta ? 0x1u : 0x40u);                      /* carpeta / no carpeta */
    w16(q + 44, H + 56);
    uint32_t n = a16(q + 56, 1000, ruta, 0, 1); w16(q + 46, n);
    if (!n) { q[56] = 0; }
    uint32_t st = pide(s, 56 + (n ? n : 1));
    if (st != ST_OK) { err_st(s, st == 0xC0000034u || st == 0xC000003Au ? "no existe" : st == 0xC0000022u ? "sin permiso" : st == 0xC00000BAu ? "es una carpeta" : st == 0xC0000103u ? "no es una carpeta" : "no se pudo abrir", st); return -1; }
    const uint8_t *r = cuerpo(s);
    if (cuerpo_n(s) < 88 || r16(r) != 89) { err(s, "respuesta CREATE no valida"); return -1; }
    f->tam = r64(r + 48); cp(f->id, r + 64, 16);
    return 0;
}
int smb2_lista(struct smb2 *s, const struct smb2_fid *f, int primera, struct smb2_ent *e, int max)
{
    cabecera(s, C_QUERYDIR);
    uint8_t *q = s->b + 4 + H; ceros(q, 32);
    w16(q, 33); q[2] = 0x01; q[3] = primera ? 0x01 : 0;     /* FileDirectoryInformation; RESTART_SCANS */
    cp(q + 8, f->id, 16); w16(q + 24, H + 32); w16(q + 26, 2); w32(q + 28, 60000);
    w16(q + 32, '*');
    uint32_t st = pide(s, 34);
    if (st == ST_NO_MAS) return 0;
    if (st != ST_OK) { err_st(s, "no se pudo leer la carpeta", st); return -1; }
    const uint8_t *r = cuerpo(s);
    if (cuerpo_n(s) < 8 || r16(r) != 9) { err(s, "respuesta de carpeta no valida"); return -1; }
    uint32_t off = r16(r + 2), len = r32(r + 4);
    const uint8_t *d = trozo(s, off, len);
    if (!d) { err(s, "respuesta de carpeta no valida"); return -1; }
    int n = 0;
    for (uint32_t o = 0; o + 64 <= len && n < max;) {
        uint32_t sig = r32(d + o), ln = r32(d + o + 60);
        if (ln > len - o - 64) break;
        struct smb2_ent *x = &e[n];
        de16(x->nombre, sizeof x->nombre, d + o + 64, ln);
        x->tam = r64(d + o + 40); x->atrib = r32(d + o + 56); x->mtime_ft = r64(d + o + 24);
        if (!((x->nombre[0] == '.' && x->nombre[1] == 0) || (x->nombre[0] == '.' && x->nombre[1] == '.' && x->nombre[2] == 0))) n++;
        if (!sig || sig > len - o) break;
        o += sig;
    }
    return n ? n : (len ? -2 : 0);                             /* -2: solo "." y ".." (hay que seguir pidiendo) */
}
int smb2_lee(struct smb2 *s, const struct smb2_fid *f, uint64_t off, uint8_t *d, uint32_t n)
{
    if (n > s->max_lee) n = s->max_lee;
    cabecera(s, C_READ);
    uint8_t *q = s->b + 4 + H; ceros(q, 49);
    w16(q, 49); q[2] = 0x50; w32(q + 4, n); w64(q + 8, off); cp(q + 16, f->id, 16);
    uint32_t st = pide(s, 49);
    if (st == ST_FIN) return 0;
    if (st != ST_OK) { err_st(s, "no se pudo leer", st); return -1; }
    const uint8_t *r = cuerpo(s);
    if (cuerpo_n(s) < 16 || r16(r) != 17) { err(s, "respuesta de lectura no valida"); return -1; }
    uint32_t doff = r[2], dl = r32(r + 4);
    const uint8_t *x = trozo(s, doff, dl);
    if (!x || dl > n) { err(s, "respuesta de lectura no valida"); return -1; }
    cp(d, x, dl);
    return (int)dl;
}
int smb2_escribe(struct smb2 *s, const struct smb2_fid *f, uint64_t off, const uint8_t *d, uint32_t n)
{
    if (n > s->max_escribe) n = s->max_escribe;
    if (n > SMB2_BUF - 4 - H - 48) n = SMB2_BUF - 4 - H - 48;
    cabecera(s, C_WRITE);
    uint8_t *q = s->b + 4 + H; ceros(q, 48);
    w16(q, 49); w16(q + 2, H + 48); w32(q + 4, n); w64(q + 8, off); cp(q + 16, f->id, 16);
    cp(q + 48, d, n);
    uint32_t st = pide(s, 48 + n);
    if (st != ST_OK) { err_st(s, st == 0xC000007Fu ? "no queda sitio en el servidor" : "no se pudo escribir", st); return -1; }
    const uint8_t *r = cuerpo(s);
    if (cuerpo_n(s) < 16 || r16(r) != 17) { err(s, "respuesta de escritura no valida"); return -1; }
    uint32_t c = r32(r + 4);
    return c > n ? -1 : (int)c;
}
int smb2_cierra(struct smb2 *s, const struct smb2_fid *f)
{
    cabecera(s, C_CLOSE);
    uint8_t *q = s->b + 4 + H; ceros(q, 24);
    w16(q, 24); cp(q + 8, f->id, 16);
    return pide(s, 24) == ST_OK ? 0 : -1;
}
void smb2_adios(struct smb2 *s)
{
    if (s->arbol) { cabecera(s, C_TREE_DIS); uint8_t *q = s->b + 4 + H; ceros(q, 4); w16(q, 4); (void)pide(s, 4); s->arbol = 0; }
    if (s->sesion) { cabecera(s, C_LOGOFF); uint8_t *q = s->b + 4 + H; ceros(q, 4); w16(q, 4); (void)pide(s, 4); s->sesion = 0; }
    ceros(s->clave, 16);
}
