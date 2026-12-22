/* SOMA_605_COPIAS: copias de seguridad de Mi unidad (/usuario) a una memoria USB, incrementales y cifradas.
 *
 * En el destino (/usb/<medio>/SOMA-copias):
 *   sal           16 bytes al azar (en claro): la clave sale de la contrasena con PBKDF2-SHA256 (200 000 vueltas)
 *   verifica      "SOMA-COPIAS-1" cifrado: dice si la contrasena es la buena sin tocar nada
 *   ultima        el nombre del ultimo conjunto (en claro)
 *   <conjunto>/   uno por copia, con la fecha: AAAA-MM-DD_HHMMSS
 *       indice    cifrado: una linea por archivo de Mi unidad: ruta TAB tamano TAB sha256 TAB conjunto TAB objeto
 *       N.dat     cifrado: el contenido de cada archivo nuevo o cambiado en esta copia
 * Incremental: un archivo con el mismo sha256 que en la copia anterior no se vuelve a guardar: su linea apunta al objeto de la copia
 * donde esta. Cada indice es completo: cualquier copia se restaura sola (sin las de en medio, mientras existan los objetos).
 * Cifrado: el del llavero (llv_cifra: AES-GCM con un nonce al azar por archivo), con la clave de la contrasena. Sin ella, el USB no
 * dice ni los nombres de los archivos. La Papelera no se copia. */
#include "copias.h"
#include "fs.h"
#include "mem.h"
#include "unidades.h"
#include "exfat.h"
#include "llavero.h"
#include "sesion.h"
#include "tlscrypto.h"
#include "rng.h"
#include "rtc.h"
#include "thread.h"
#include "soma_str.h"
#include "console.h"

#define VUELTAS 200000u
#define MAXARCH (256u << 20)
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cpy(char *d, uint32_t cap, const char *s) { uint32_t i = 0; if (!cap) return; while (s && s[i] && i + 1 < cap) { d[i] = s[i]; i++; } d[i] = 0; }
static void cat(char *d, uint32_t cap, const char *s) { uint32_t n = sl(d); while (s && *s && n + 1 < cap) d[n++] = *s++; if (cap) d[n < cap ? n : cap - 1] = 0; }
static void catn(char *d, uint32_t cap, uint64_t v) { char t[24]; uint32_t p = 0; soma_str_put_dec(t, sizeof t, &p, v); cat(d, cap, t); }
static int empieza(const char *a, const char *b) { while (*b) if (*a++ != *b++) return 0; return 1; }
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

struct cp_ctx { char base[200]; uint8_t mk[16]; char conj[32], prev[32]; char *ant; uint32_t ant_n; char *idx; uint32_t idx_n, idx_cap; uint32_t obj, nuevos, iguales, err; uint64_t bytes; };

/* ---------------------------------------------------------------- cifrado */
static int escribe_cif(const struct cp_ctx *c, const char *ruta, const uint8_t *d, uint32_t n)
{
    uint8_t *o = (uint8_t *)kmalloc(n + LLV_EXTRA); if (!o) return -1;
    uint8_t nonce[12]; rng_bytes(nonce, sizeof nonce);
    uint32_t m = llv_cifra(c->mk, nonce, d, n, o);
    int r = vfs_write(ruta, (const char *)o, m) < 0 ? -1 : 0;
    kfree(o); return r;
}
static uint8_t *lee_cif(const struct cp_ctx *c, const char *ruta, uint32_t *n)
{
    uint32_t k = 0; uint8_t *in = (uint8_t *)vfs_read_alloc(ruta, &k);
    if (!in) return 0;
    uint8_t *o = (uint8_t *)kmalloc(k + 1); if (!o) { kfree(in); return 0; }
    int m = llv_descifra(c->mk, in, k, o); kfree(in);
    if (m < 0) { kfree(o); return 0; }
    o[m] = 0; *n = (uint32_t)m; return o;
}
/* la clave de la contrasena; crea la sal y la verificacion la primera vez. 0 bien, -1 contrasena mala, -2 no se puede escribir */
static int abre(struct cp_ctx *c, const char *destino, const char *clave, int crear, char *msg, uint32_t cap)
{
    cpy(c->base, sizeof c->base, destino); { uint32_t k = sl(c->base); while (k > 1 && c->base[k - 1] == '/') c->base[--k] = 0; }
    cat(c->base, sizeof c->base, "/SOMA-copias");
    char r[240]; uint8_t sal[16]; uint32_t n = 0;
    cpy(r, sizeof r, c->base); cat(r, sizeof r, "/sal");
    char *s = vfs_read_alloc(r, &n);
    if (!s) {
        if (!crear) { cpy(msg, cap, "En ese destino no hay copias de SOMA."); return -3; }
        (void)vfs_unid_mkdir(c->base);
        rng_bytes(sal, sizeof sal);
        if (vfs_write(r, (const char *)sal, sizeof sal) < 0) { cpy(msg, cap, "No se puede escribir en el destino."); return -2; }
    } else { if (n != 16) { kfree(s); cpy(msg, cap, "Las copias de ese destino estan estropeadas (sal)."); return -2; } for (int i = 0; i < 16; i++) sal[i] = (uint8_t)s[i]; kfree(s); }
    uint8_t k32[32]; sesion_pbkdf2_sha256(clave, sl(clave), sal, sizeof sal, VUELTAS, k32);
    for (int i = 0; i < 16; i++) c->mk[i] = k32[i];
    cpy(r, sizeof r, c->base); cat(r, sizeof r, "/verifica");
    uint32_t vn = 0; uint8_t *v = lee_cif(c, r, &vn);
    if (v) { int ok = vn == 13 && empieza((const char *)v, "SOMA-COPIAS-1"); kfree(v); if (!ok) { cpy(msg, cap, "Contrasena incorrecta."); return -1; } return 0; }
    if (vfs_size(r) >= 0) { cpy(msg, cap, "Contrasena incorrecta."); return -1; }
    if (!crear) { cpy(msg, cap, "En ese destino no hay copias de SOMA."); return -3; }
    return escribe_cif(c, r, (const uint8_t *)"SOMA-COPIAS-1", 13) == 0 ? 0 : -2;
}

/* ---------------------------------------------------------------- hacer una copia */
static void idx_pon(struct cp_ctx *c, const char *l)
{
    uint32_t n = sl(l);
    if (c->idx_n + n + 2 > c->idx_cap) {
        uint32_t nc = c->idx_cap ? c->idx_cap * 2 : 65536; while (nc < c->idx_n + n + 2) nc *= 2;
        char *nb = (char *)kmalloc(nc); if (!nb) { c->err++; return; }
        for (uint32_t i = 0; i < c->idx_n; i++) nb[i] = c->idx[i];
        if (c->idx) kfree(c->idx);
        c->idx = nb; c->idx_cap = nc;
    }
    for (uint32_t i = 0; i < n; i++) c->idx[c->idx_n++] = l[i];
    c->idx[c->idx_n++] = '\n';
}
/* en el indice anterior, la linea de una ruta: hash, conjunto y objeto */
static int busca_ant(const struct cp_ctx *c, const char *ruta, char *hash, char *conj, char *obj)
{
    if (!c->ant) return 0;
    uint32_t rl = sl(ruta);
    for (const char *l = c->ant; *l; ) {
        const char *e = l; while (*e && *e != '\n') e++;
        if ((uint32_t)(e - l) > rl && l[rl] == '\t') {
            uint32_t k = 0; while (k < rl && l[k] == ruta[k]) k++;
            if (k == rl) {
                const char *f[5]; int nf = 0; const char *p = l;
                while (p < e && nf < 5) { f[nf++] = p; while (p < e && *p != '\t') p++; if (p < e) p++; }
                if (nf == 5) {
                    for (int i = 0; i < 64 && f[2][i] != '\t'; i++) { hash[i] = f[2][i]; hash[i + 1] = 0; }
                    uint32_t q = 0; for (const char *z = f[3]; z < e && *z != '\t' && q < 31; z++) conj[q++] = *z; conj[q] = 0;
                    q = 0; for (const char *z = f[4]; z < e && *z != '\t' && q < 15; z++) obj[q++] = *z; obj[q] = 0;
                    return 1;
                }
            }
        }
        l = *e ? e + 1 : e;
    }
    return 0;
}
static void hex(const uint8_t *h, char *o) { static const char H[] = "0123456789abcdef"; for (int i = 0; i < 32; i++) { o[2 * i] = H[h[i] >> 4]; o[2 * i + 1] = H[h[i] & 15]; } o[64] = 0; }
static void copia_archivo(struct cp_ctx *c, const char *ruta, uint64_t tam)
{
    if (tam > MAXARCH) { kprint("[copias] demasiado grande, no se copia: "); kprint(ruta); kprint("\n"); c->err++; return; }
    uint32_t n = 0; char *d = vfs_read_alloc(ruta, &n);
    if (!d && tam) { c->err++; return; }
    uint8_t h[32]; sha256(d ? d : "", n, h); char hx[65]; hex(h, hx);
    char ph[65] = "", pc[32] = "", po[16] = "";
    char l[700]; cpy(l, sizeof l, ruta); cat(l, sizeof l, "\t"); catn(l, sizeof l, n); cat(l, sizeof l, "\t"); cat(l, sizeof l, hx); cat(l, sizeof l, "\t");
    if (busca_ant(c, ruta, ph, pc, po) && igual(ph, hx)) {               /* igual que en la copia anterior: se apunta alli */
        cat(l, sizeof l, pc); cat(l, sizeof l, "\t"); cat(l, sizeof l, po); c->iguales++;
    } else {
        char o[16]; o[0] = 0; catn(o, sizeof o, ++c->obj);
        char r[240]; cpy(r, sizeof r, c->base); cat(r, sizeof r, "/"); cat(r, sizeof r, c->conj); cat(r, sizeof r, "/"); cat(r, sizeof r, o); cat(r, sizeof r, ".dat");
        if (escribe_cif(c, r, (const uint8_t *)(d ? d : ""), n) != 0) { c->err++; if (d) kfree(d); return; }
        cat(l, sizeof l, c->conj); cat(l, sizeof l, "\t"); cat(l, sizeof l, o); c->nuevos++; c->bytes += n;
    }
    if (d) kfree(d);
    idx_pon(c, l);
    thread_yield();
}
static void recorre(struct cp_ctx *c, const char *dir, int prof)
{
    if (prof > 24) return;
    int total = 0, max = 512;
    struct exfat_dirent *e = (struct exfat_dirent *)kmalloc((size_t)max * sizeof *e);
    if (!e) { c->err++; return; }
    int n = unid_listar(dir, e, max, &total);
    for (int i = 0; i < n; i++) {
        char r[600]; cpy(r, sizeof r, dir); if (r[sl(r) - 1] != '/') cat(r, sizeof r, "/"); cat(r, sizeof r, e[i].name);
        if (igual(r, "/usuario/Papelera")) continue;                 /* SOMA_603: la Papelera no */
        if (e[i].is_dir) recorre(c, r, prof + 1); else copia_archivo(c, r, e[i].size);
    }
    if (total > n) { kprint("[copias] carpeta con mas de 512 elementos, solo los primeros: "); kprint(dir); kprint("\n"); c->err++; }
    kfree(e);
}
static void nombre_conj(char *o, uint32_t cap)
{
    struct rtc_time t; rtc_get_datetime(&t);
    char b[32]; uint32_t p = 0;
#define D2(v) do { if ((v) < 10) soma_str_putc(b, sizeof b, &p, '0'); soma_str_put_dec(b, sizeof b, &p, (v)); } while (0)
    soma_str_put_dec(b, sizeof b, &p, t.year); soma_str_putc(b, sizeof b, &p, '-'); D2(t.month); soma_str_putc(b, sizeof b, &p, '-'); D2(t.day);
    soma_str_putc(b, sizeof b, &p, '_'); D2(t.hour); D2(t.min); D2(t.sec);
#undef D2
    cpy(o, cap, b);
}
int copia_hacer(const char *destino, const char *clave, char *msg, uint32_t cap)
{
    if (cap) msg[0] = 0;
    if (!destino || !empieza(destino, "/usb/")) { cpy(msg, cap, "El destino tiene que ser una memoria USB: /usb/<nombre>."); return -1; }
    if (!clave || sl(clave) < 6) { cpy(msg, cap, "Hace falta una contrase\303\261a de al menos 6 caracteres (sin ella no se puede recuperar nada)."); return -1; }
    if (unid_ruta("/usuario", 0) < 0) { cpy(msg, cap, "No hay Mi unidad que copiar."); return -1; }
    struct cp_ctx *c = (struct cp_ctx *)kmalloc(sizeof *c);
    if (!c) { cpy(msg, cap, "Sin memoria."); return -1; }
    uint8_t *z = (uint8_t *)c; for (uint32_t i = 0; i < sizeof *c; i++) z[i] = 0;
    int r = abre(c, destino, clave, 1, msg, cap);
    if (r) { kfree(c); return r; }
    char p[240]; cpy(p, sizeof p, c->base); cat(p, sizeof p, "/ultima");
    uint32_t n = 0; char *u = vfs_read_alloc(p, &n);
    if (u) { uint32_t k = 0; while (k < n && k < 31 && u[k] != '\n') { c->prev[k] = u[k]; k++; } c->prev[k] = 0; kfree(u); }
    if (c->prev[0]) { char ri[240]; cpy(ri, sizeof ri, c->base); cat(ri, sizeof ri, "/"); cat(ri, sizeof ri, c->prev); cat(ri, sizeof ri, "/indice"); c->ant = (char *)lee_cif(c, ri, &c->ant_n); }
    nombre_conj(c->conj, sizeof c->conj);
    if (igual(c->conj, c->prev)) cat(c->conj, sizeof c->conj, "b");   /* dos en el mismo segundo */
    char dc[240]; cpy(dc, sizeof dc, c->base); cat(dc, sizeof dc, "/"); cat(dc, sizeof dc, c->conj);
    if (vfs_unid_mkdir(dc) != 0) { cpy(msg, cap, "No se pudo crear la carpeta de la copia en el destino."); if (c->ant) kfree(c->ant); kfree(c); return -2; }
    kprint("[copias] copiando Mi unidad en "); kprint(dc); kprint("\n");
    recorre(c, "/usuario", 0);
    char ri[240]; cpy(ri, sizeof ri, dc); cat(ri, sizeof ri, "/indice");
    int ok = escribe_cif(c, ri, (const uint8_t *)(c->idx ? c->idx : ""), c->idx_n) == 0;
    if (ok) ok = vfs_write(p, c->conj, sl(c->conj)) >= 0;
    if (!ok) cpy(msg, cap, "No se pudo terminar la copia (sin sitio en el USB?).");
    else {
        cpy(msg, cap, "Copia "); cat(msg, cap, c->conj); cat(msg, cap, ": "); catn(msg, cap, c->nuevos); cat(msg, cap, " archivos guardados (");
        catn(msg, cap, (c->bytes + 1023) / 1024); cat(msg, cap, " KB), "); catn(msg, cap, c->iguales); cat(msg, cap, " sin cambios");
        if (c->err) { cat(msg, cap, ", "); catn(msg, cap, c->err); cat(msg, cap, " con problemas"); }
        cat(msg, cap, ". Cifrada.");
    }
    if (c->ant) kfree(c->ant);
    if (c->idx) kfree(c->idx);
    for (int i = 0; i < 16; i++) c->mk[i] = 0;
    kfree(c);
    return ok ? 0 : -2;
}

/* ---------------------------------------------------------------- restaurar */
static int crea_carpetas(const char *ruta)
{
    char t[600]; cpy(t, sizeof t, ruta);
    for (uint32_t i = 10; t[i]; i++) if (t[i] == '/') { t[i] = 0; uint64_t tm; int dir; if (unid_tam(t, &tm, &dir) != 0) (void)vfs_unid_mkdir(t); t[i] = '/'; }
    return 0;
}
int copia_restaura(const char *destino, const char *conjunto, const char *que, int en_su_sitio, const char *clave, char *msg, uint32_t cap)
{
    if (cap) msg[0] = 0;
    struct cp_ctx *c = (struct cp_ctx *)kmalloc(sizeof *c);
    if (!c) { cpy(msg, cap, "Sin memoria."); return -1; }
    uint8_t *z = (uint8_t *)c; for (uint32_t i = 0; i < sizeof *c; i++) z[i] = 0;
    int r = abre(c, destino, clave ? clave : "", 0, msg, cap);
    if (r) { kfree(c); return r; }
    char conj[32];
    if (conjunto && conjunto[0]) cpy(conj, sizeof conj, conjunto);
    else { char p[240]; cpy(p, sizeof p, c->base); cat(p, sizeof p, "/ultima"); uint32_t n = 0; char *u = vfs_read_alloc(p, &n); conj[0] = 0; if (u) { uint32_t k = 0; while (k < n && k < 31 && u[k] != '\n') { conj[k] = u[k]; k++; } conj[k] = 0; kfree(u); } }
    char ri[240]; cpy(ri, sizeof ri, c->base); cat(ri, sizeof ri, "/"); cat(ri, sizeof ri, conj); cat(ri, sizeof ri, "/indice");
    uint32_t in = 0; char *idx = (char *)lee_cif(c, ri, &in);
    if (!idx) { cpy(msg, cap, "No encuentro esa copia."); kfree(c); return -3; }
    int todo = !que || !que[0] || igual(que, "todo");
    uint32_t hechos = 0, mal = 0;
    for (char *l = idx; *l; ) {
        char *e = l; while (*e && *e != '\n') e++;
        char ce = *e; *e = 0;
        char *f[5]; int nf = 0; char *p = l;
        while (*p && nf < 5) { f[nf++] = p; while (*p && *p != '\t') p++; if (*p) *p++ = 0; }
        if (nf == 5 && (todo || igual(f[0], que) || (empieza(f[0], que) && f[0][sl(que)] == '/'))) {
            char ro[240]; cpy(ro, sizeof ro, c->base); cat(ro, sizeof ro, "/"); cat(ro, sizeof ro, f[3]); cat(ro, sizeof ro, "/"); cat(ro, sizeof ro, f[4]); cat(ro, sizeof ro, ".dat");
            uint32_t dn = 0; uint8_t *d = lee_cif(c, ro, &dn);
            char dst[640];
            if (en_su_sitio) cpy(dst, sizeof dst, f[0]);
            else { cpy(dst, sizeof dst, "/usuario/Restaurado "); cat(dst, sizeof dst, conj); cat(dst, sizeof dst, f[0] + 8); }
            if (d) { crea_carpetas(dst); if (vfs_write(dst, (const char *)d, dn) >= 0) hechos++; else mal++; kfree(d); } else mal++;
            thread_yield();
        }
        *e = ce; l = *e ? e + 1 : e;
    }
    kfree(idx);
    for (int i = 0; i < 16; i++) c->mk[i] = 0;
    kfree(c);
    if (!hechos && !mal) { cpy(msg, cap, "Eso no est\303\241 en la copia "); cat(msg, cap, conj); cat(msg, cap, "."); return -4; }
    cpy(msg, cap, "Restaurados "); catn(msg, cap, hechos); cat(msg, cap, " archivos de la copia "); cat(msg, cap, conj);
    cat(msg, cap, en_su_sitio ? " en su sitio" : " en /usuario/Restaurado "); if (!en_su_sitio) cat(msg, cap, conj);
    if (mal) { cat(msg, cap, " ("); catn(msg, cap, mal); cat(msg, cap, " no se pudieron)"); }
    cat(msg, cap, ".");
    return mal ? -5 : 0;
}
int copia_lista(const char *destino, char *out, uint32_t cap)
{
    if (cap) out[0] = 0;
    char b[220]; cpy(b, sizeof b, destino); cat(b, sizeof b, "/SOMA-copias");
    int total = 0; struct exfat_dirent *e = (struct exfat_dirent *)kmalloc(256 * sizeof *e);
    if (!e) return -1;
    int n = unid_listar(b, e, 256, &total);
    if (n < 0) { cpy(out, cap, "En ese destino no hay copias de SOMA."); kfree(e); return -1; }
    cpy(out, cap, "Copias en "); cat(out, cap, b); cat(out, cap, ":\n");
    int k = 0;
    for (int i = 0; i < n; i++) if (e[i].is_dir) { cat(out, cap, "  "); cat(out, cap, e[i].name); cat(out, cap, "\n"); k++; }
    if (!k) cat(out, cap, "  (ninguna)\n");
    kfree(e);
    return k;
}

/* ---------------------------------------------------------------- orden "copia" (y en segundo plano) */
static volatile int g_ocupado; static char g_msg[256]; static char g_dest[200], g_clave[128], g_conj[32], g_que[400]; static int g_op, g_sitio;
static void hilo(void *a)
{
    (void)a;
    if (g_op == 0) copia_hacer(g_dest, g_clave, g_msg, sizeof g_msg);
    else copia_restaura(g_dest, g_conj, g_que, g_sitio, g_clave, g_msg, sizeof g_msg);
    for (uint32_t i = 0; i < sizeof g_clave; i++) g_clave[i] = 0;
    kprint("[copias] "); kprint(g_msg); kprint("\n");
    g_ocupado = 0;
}
static int pal(const char *a, const char *w) { while (*w && *a == *w) { a++; w++; } return !*w && (*a == 0 || *a == ' '); }
static const char *tok(const char *a, char *o, uint32_t cap) { while (*a == ' ') a++; uint32_t k = 0; while (*a && *a != ' ' && k + 1 < cap) o[k++] = *a++; o[k] = 0; while (*a && *a != ' ') a++; return a; }
int copia_cmd(const char *a, char *out, uint32_t max)
{
    uint32_t p = 0; if (max) out[0] = 0;
    while (a && *a == ' ') a++;
    if (!a || !*a || pal(a, "ayuda")) {
        soma_str_put(out, max, &p, "Copias de seguridad de Mi unidad, cifradas e incrementales, en una memoria USB:\n"
            "  copia hacer /usb/<medio> clave <contrasena>\n"
            "  copia lista /usb/<medio>\n"
            "  copia restaura /usb/<medio> [copia AAAA-MM-DD_HHMMSS] [<ruta de /usuario>|todo] [en-su-sitio] clave <contrasena>\n"
            "  copia estado\n  (sin en-su-sitio, lo restaurado va a /usuario/Restaurado <copia>)");
        return 1;
    }
    if (pal(a, "estado")) { soma_str_put(out, max, &p, g_ocupado ? "Trabajando: " : ""); soma_str_put(out, max, &p, g_msg[0] ? g_msg : "No se ha hecho ninguna copia todav\303\255a."); return 1; }
    if (pal(a, "lista")) { char d[200]; tok(a + 5, d, sizeof d); copia_lista(d, out, max); return 1; }
    int hacer = pal(a, "hacer"), rest = pal(a, "restaura");
    if (!hacer && !rest) { soma_str_put(out, max, &p, "Uso: copia hacer | lista | restaura | estado (copia ayuda)"); return 1; }
    if (__atomic_exchange_n(&g_ocupado, 1, __ATOMIC_ACQ_REL)) { soma_str_put(out, max, &p, "Ya hay una copia en marcha (copia estado)."); return 1; }
    a = tok(a, g_dest, sizeof g_dest);                               /* la palabra de la orden */
    a = tok(a, g_dest, sizeof g_dest);
    g_clave[0] = g_conj[0] = g_que[0] = 0; g_sitio = 0; g_op = hacer ? 0 : 1;
    while (*a) {
        while (*a == ' ') a++;
        if (pal(a, "clave")) { a = tok(a + 5, g_clave, sizeof g_clave); continue; }
        if (pal(a, "copia")) { a = tok(a + 5, g_conj, sizeof g_conj); continue; }
        if (pal(a, "en-su-sitio")) { g_sitio = 1; a += 11; continue; }
        if (*a) a = tok(a, g_que, sizeof g_que);
    }
    g_msg[0] = 0; cpy(g_msg, sizeof g_msg, hacer ? "Haciendo la copia..." : "Restaurando...");
    if (!thread_create("copias", hilo, 0)) { g_ocupado = 0; soma_str_put(out, max, &p, "No se pudo empezar."); return 1; }
    soma_str_put(out, max, &p, hacer ? "Haciendo la copia en segundo plano (copia estado)." : "Restaurando en segundo plano (copia estado).");
    return 1;
}
