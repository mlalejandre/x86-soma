/* SOMA_613_SMB: carpetas compartidas de la red (SMB2: Windows, Samba, un NAS). La orden `smb` lista una carpeta y baja o sube
 * archivos; la conexion y todo lo que manda el servidor van en el proceso aislado smbsvc (uno por operacion). Las credenciales se
 * pueden guardar en /etc/secreto/smb.conf (los agentes no lo leen y no se exporta). */
#include <stdint.h>
#include "smb.h"
#include "smb_abi.h"
#include "mem.h"
#include "fs.h"
#include "console.h"
#include "unidades.h"
#include "rng.h"
#include "thread.h"
#if defined(__x86_64__)
#include "sandbox.h"
extern const uint8_t _binary_smbsvc_elf_start[], _binary_smbsvc_elf_end[];
#endif
#define CONF "/etc/secreto/smb.conf"
#if !defined(__x86_64__)
#pragma GCC diagnostic ignored "-Wunused-function"
#endif

static void cpy(char *d, const char *s, uint32_t cap) { uint32_t i = 0; while (s && s[i] && i + 1 < cap) { d[i] = s[i]; i++; } if (cap) d[i] = 0; }
static void put(char *o, uint32_t cap, uint32_t *p, const char *s) { if (!cap) return; uint32_t q = *p; if (q >= cap) { o[cap - 1] = 0; return; } while (s && *s && q + 1 < cap) o[q++] = *s++; o[q] = 0; *p = q; }   /* SOMA_642_GCC15 */
static void putn(char *o, uint32_t cap, uint32_t *p, uint64_t v) { char t[24]; int i = 23; t[i] = 0; if (!v) t[--i] = '0'; while (v) { t[--i] = (char)('0' + v % 10); v /= 10; } put(o, cap, p, t + i); }
static void tam(char *o, uint32_t cap, uint32_t *p, uint64_t b)
{
    if (b < 1024) { putn(o, cap, p, b); put(o, cap, p, " B"); }
    else if (b < (1u << 20)) { putn(o, cap, p, b >> 10); put(o, cap, p, " KiB"); }
    else if (b < (1ull << 30)) { putn(o, cap, p, b >> 20); put(o, cap, p, " MiB"); }
    else { putn(o, cap, p, b >> 30); put(o, cap, p, " GiB"); }
}
/* "//servidor[:puerto]/recurso[/ruta]" (o con '\') -> partes. 0 = bien */
static int unc(const char *u, struct smb_req *q)
{
    while (*u == ' ') u++;
    if (!((u[0] == '/' && u[1] == '/') || (u[0] == '\\' && u[1] == '\\'))) return -1;
    u += 2;
    uint32_t k = 0; while (*u && *u != '/' && *u != '\\' && *u != ':' && *u != ' ' && k + 1 < sizeof q->servidor) q->servidor[k++] = *u++;
    q->servidor[k] = 0; q->puerto = 445;
    if (*u == ':') { u++; uint32_t p = 0; while (*u >= '0' && *u <= '9') p = p * 10 + (uint32_t)(*u++ - '0'); if (p && p < 65536) q->puerto = p; }
    if (*u != '/' && *u != '\\') return -1;
    u++;
    k = 0; while (*u && *u != '/' && *u != '\\' && *u != ' ' && k + 1 < sizeof q->recurso) q->recurso[k++] = *u++;
    q->recurso[k] = 0;
    if (*u == '/' || *u == '\\') u++;
    k = 0; while (*u && *u != ' ' && k + 1 < sizeof q->ruta) q->ruta[k++] = *u++;
    q->ruta[k] = 0;
    return q->servidor[0] && q->recurso[0] ? 0 : -1;
}
/* las credenciales guardadas para ese servidor */
static void credenciales(struct smb_req *q)
{
    if (q->usuario[0]) return;
    uint32_t n = 0; char *b = vfs_read_alloc(CONF, &n);
    if (!b) return;
    for (uint32_t i = 0; i < n;) {
        uint32_t e = i; while (e < n && b[e] != '\n') e++;
        char srv[128], usr[64], cla[128]; uint32_t k = 0, j = i;
        while (j < e && b[j] != ' ' && k + 1 < sizeof srv) srv[k++] = b[j++];
        srv[k] = 0; if (j < e) j++;
        k = 0; while (j < e && b[j] != ' ' && k + 1 < sizeof usr) usr[k++] = b[j++];
        usr[k] = 0; if (j < e) j++;
        k = 0; while (j < e && k + 1 < sizeof cla) cla[k++] = b[j++];
        cla[k] = 0;
        int ig = 1; for (uint32_t z = 0; ; z++) { if (srv[z] != q->servidor[z]) { ig = 0; break; } if (!srv[z]) break; }
        if (ig) { cpy(q->usuario, usr, sizeof q->usuario); cpy(q->clave, cla, sizeof q->clave); }
        for (uint32_t z = 0; z < sizeof cla; z++) ((volatile char *)cla)[z] = 0;
        i = e + 1;
    }
    for (uint32_t z = 0; z < n; z++) ((volatile char *)b)[z] = 0;
    kfree(b);
}
#if defined(__x86_64__)
/* una operacion en el proceso aislado. datos de salida en *o (kmalloc) */
static int corre(struct smb_req *q, const uint8_t *sube, uint32_t sn, uint8_t **o, uint32_t *on, int32_t val[2], char *err, uint32_t cap)
{
    *o = 0; *on = 0;
    uint32_t len = (uint32_t)sizeof *q + sn;
    uint8_t *b = (uint8_t *)kmalloc(len);
    if (!b) { cpy(err, "sin memoria", cap); return -1; }
    rng_bytes(q->azar, sizeof q->azar);
    for (uint32_t i = 0; i < sizeof *q; i++) b[i] = ((const uint8_t *)q)[i];
    for (uint32_t i = 0; i < sn; i++) b[sizeof *q + i] = sube[i];
    struct sbx_call *c = (struct sbx_call *)kmalloc(sizeof *c);
    if (!c) { kfree(b); cpy(err, "sin memoria", cap); return -1; }
    sbx_prepare(c, 0, b, len, SMB_HEAP);
    int r = sbx_run_caps(c, _binary_smbsvc_elf_start, (size_t)(_binary_smbsvc_elf_end - _binary_smbsvc_elf_start), 120000u,
                         USER_SYS_NET_MASK | (1u << SYS_SLEEP) | (1u << SYS_UPTIME_MS));
    for (uint32_t i = 0; i < len; i++) ((volatile uint8_t *)b)[i] = 0;   /* llevaba la contrasena */
    kfree(b);
    int res = -1;
    if (r != 0) cpy(err, "el cliente aislado de carpetas compartidas fallo", cap);
    else if (c->out.status < 0) {
        uint32_t L = c->out.inline_len < cap ? c->out.inline_len : cap - 1; for (uint32_t i = 0; i < L; i++) { char ch = (char)c->out.inline_data[i]; err[i] = (uint8_t)ch < 32 && ch ? ' ' : ch; }
        err[L] = 0; if (!err[0]) cpy(err, "error del servidor", cap);
    } else {
        val[0] = c->out.val[0]; val[1] = c->out.val[1];
        if (c->out.data_len) {
            if (c->out.data_len > SMB_TROZO + 4096u) cpy(err, "respuesta demasiado grande", cap);
            else if (!(*o = (uint8_t *)kmalloc((size_t)c->out.data_len + 1u))) cpy(err, "sin memoria", cap);
            else if (sbx_copy_data(c, *o, c->out.data_len)) { kfree(*o); *o = 0; cpy(err, "respuesta no valida", cap); }
            else { (*o)[c->out.data_len] = 0; *on = (uint32_t)c->out.data_len; res = 0; }
        } else res = 0;
    }
    sbx_release(c); kfree(c);
    return res;
}
#endif

static const char *pal(const char *a, char *w, uint32_t cap) { while (*a == ' ') a++; uint32_t k = 0; while (*a && *a != ' ' && k + 1 < cap) w[k++] = *a++; w[k] = 0; while (*a && *a != ' ') a++; return a; }
static int empieza(const char *s, const char *w) { while (*w && *s == *w) { s++; w++; } return !*w && (*s == 0 || *s == ' '); }

int smb_cmd(const char *a, char *o, uint32_t cap, int agente)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    while (a && *a == ' ') a++;
    if (!a || !*a) {
        put(o, cap, &p, "uso: smb lista //equipo[:puerto]/recurso[/carpeta] [usuario clave]\n"
                        "     smb baja //equipo/recurso/archivo /usuario/destino [usuario clave]\n"
                        "     smb sube /usuario/origen //equipo/recurso/destino [usuario clave]\n"
                        "     smb guarda //equipo usuario clave   (las recuerda para ese equipo)\n");
        return 1;
    }
#if !defined(__x86_64__)
    (void)agente; put(o, cap, &p, "smb: solo en x86_64\n"); return 1;
#else
    static struct smb_req q; for (uint32_t i = 0; i < sizeof q; i++) ((uint8_t *)&q)[i] = 0;
    char err[160]; err[0] = 0;
    char w1[420], w2[420];
    if (empieza(a, "guarda")) {
        if (agente) { put(o, cap, &p, "smb: las credenciales solo las guarda la persona\n"); return 1; }
        a = pal(a + 6, w1, sizeof w1);
        char srv[128]; struct smb_req t; for (uint32_t i = 0; i < sizeof t; i++) ((uint8_t *)&t)[i] = 0;
        char tmp[140]; uint32_t k = 0; const char *z = w1; while (*z && k + 4 < sizeof tmp) tmp[k++] = *z++;
        tmp[k++] = '/'; tmp[k++] = 'x'; tmp[k] = 0;
        if (unc(tmp, &t)) { put(o, cap, &p, "uso: smb guarda //equipo usuario clave\n"); return 1; }
        cpy(srv, t.servidor, sizeof srv);
        a = pal(a, t.usuario, sizeof t.usuario); while (*a == ' ') a++; cpy(t.clave, a, sizeof t.clave);
        if (!t.usuario[0]) { put(o, cap, &p, "uso: smb guarda //equipo usuario clave\n"); return 1; }
        uint32_t n = 0; char *b = vfs_read_alloc(CONF, &n);
        static char nb[4096]; uint32_t q2 = 0;
        for (uint32_t i = 0; b && i < n;) {                    /* las de otros equipos se quedan */
            uint32_t e = i; while (e < n && b[e] != '\n') e++;
            uint32_t s = 0; while (srv[s] && i + s < e && b[i + s] == srv[s]) s++;
            if (!(srv[s] == 0 && i + s < e && b[i + s] == ' ')) for (uint32_t z2 = i; z2 <= e && z2 < n && q2 + 1 < sizeof nb; z2++) nb[q2++] = b[z2];
            i = e + 1;
        }
        if (b) { for (uint32_t z2 = 0; z2 < n; z2++) ((volatile char *)b)[z2] = 0; kfree(b); }
        put(nb, sizeof nb, &q2, srv); put(nb, sizeof nb, &q2, " "); put(nb, sizeof nb, &q2, t.usuario); put(nb, sizeof nb, &q2, " "); put(nb, sizeof nb, &q2, t.clave); put(nb, sizeof nb, &q2, "\n");
        (void)vfs_write(CONF, nb, q2);
        for (uint32_t z2 = 0; z2 < sizeof nb; z2++) ((volatile char *)nb)[z2] = 0;
        put(o, cap, &p, "smb: credenciales guardadas para "); put(o, cap, &p, srv); put(o, cap, &p, "\n");
        return 1;
    }
    int op = empieza(a, "lista") ? SMB_LISTA : empieza(a, "baja") ? SMB_BAJA : empieza(a, "sube") ? SMB_SUBE : 0;
    if (!op) return smb_cmd("", o, cap, agente);
    a += op == SMB_LISTA ? 5 : 4;
    const char *dest = 0, *orig = 0;
    if (op == SMB_SUBE) { a = pal(a, w2, sizeof w2); orig = w2; }
    a = pal(a, w1, sizeof w1);
    if (unc(w1, &q)) { put(o, cap, &p, "smb: escribe la carpeta como //equipo/recurso/... (por ejemplo //192.168.1.10/Publico)\n"); return 1; }
    if (op == SMB_BAJA) { a = pal(a, w2, sizeof w2); dest = w2; }
    { char u[64]; a = pal(a, u, sizeof u); if (u[0]) { cpy(q.usuario, u, sizeof q.usuario); while (*a == ' ') a++; cpy(q.clave, a, sizeof q.clave); } }
    credenciales(&q);
    if (op != SMB_LISTA && agente) { put(o, cap, &p, "smb: bajar o subir archivos de la red solo lo hace la persona\n"); return 1; }
    uint8_t *d; uint32_t dn; int32_t v[2] = { 0, 0 };
    if (op == SMB_LISTA) {
        q.op = SMB_LISTA;
        if (corre(&q, 0, 0, &d, &dn, v, err, sizeof err)) { put(o, cap, &p, "smb: "); put(o, cap, &p, err); put(o, cap, &p, "\n"); return 1; }
        put(o, cap, &p, "//"); put(o, cap, &p, q.servidor); put(o, cap, &p, "/"); put(o, cap, &p, q.recurso); if (q.ruta[0]) { put(o, cap, &p, "/"); put(o, cap, &p, q.ruta); } put(o, cap, &p, ":\n");
        uint32_t nent = 0;
        for (uint32_t i = 0; d && i < dn;) {
            uint32_t e = i; while (e < dn && d[e] != '\n') e++;
            if (e - i > 3) {
                const char *l = (const char *)d + i; uint32_t t2 = 2; uint64_t sz = 0; while (i + t2 < e && l[t2] >= '0' && l[t2] <= '9') sz = sz * 10 + (uint64_t)(l[t2++] - '0');
                if (i + t2 < e) t2++;
                put(o, cap, &p, l[0] == 'D' ? "  [carpeta] " : "  ");
                char nm[260]; uint32_t k = 0; while (i + t2 + k < e && k + 1 < sizeof nm) { char c = l[t2 + k]; nm[k++] = (uint8_t)c < 32 ? ' ' : c; }
                nm[k] = 0; put(o, cap, &p, nm);
                if (l[0] != 'D') { put(o, cap, &p, "  ("); tam(o, cap, &p, sz); put(o, cap, &p, ")"); }
                put(o, cap, &p, "\n"); nent++;
            }
            i = e + 1;
        }
        if (!nent) put(o, cap, &p, "  (vacia)\n");
        if (d) kfree(d);
        return 1;
    }
    if (op == SMB_BAJA) {
        if (!dest || !dest[0]) { put(o, cap, &p, "uso: smb baja //equipo/recurso/archivo /usuario/destino\n"); return 1; }
        const char *resto; if (unid_ruta(dest, &resto) < 0) { put(o, cap, &p, "smb: el destino tiene que estar en Mi unidad (/usuario/...) o en un USB\n"); return 1; }
        uint64_t off = 0, total = 0;
        for (;;) {
            q.op = SMB_BAJA; q.desde = off; q.cuanto = SMB_TROZO;
            if (corre(&q, 0, 0, &d, &dn, v, err, sizeof err)) { put(o, cap, &p, "smb: "); put(o, cap, &p, err); put(o, cap, &p, "\n"); return 1; }
            total = (uint64_t)(uint32_t)v[0] | (uint64_t)(uint32_t)v[1] << 32;
            int r = off == 0 ? unid_escribir(dest, d, dn, 0) : unid_anadir(dest, d, dn, 0);
            if (d) kfree(d);
            if (r < 0) { put(o, cap, &p, "smb: no se pudo escribir en "); put(o, cap, &p, dest); put(o, cap, &p, "\n"); return 1; }
            off += dn;
            if (!dn || off >= total) break;
        }
        put(o, cap, &p, "smb: bajado "); put(o, cap, &p, dest); put(o, cap, &p, " ("); tam(o, cap, &p, off); put(o, cap, &p, ")\n");
        return 1;
    }
    /* SUBE */
    for (const char *z = orig; *z; z++) if (z[0] == '/' && z[1] == 'e' && z[2] == 't' && z[3] == 'c' && (z[4] == '/' || !z[4]) && z == orig) { put(o, cap, &p, "smb: lo del sistema (/etc) no se sube\n"); return 1; }
    { uint32_t l = 0; while (orig[l]) l++; if (l > 5 && orig[l - 5] == '.' && orig[l - 4] == 'c' && orig[l - 3] == 'o' && orig[l - 2] == 'n' && orig[l - 1] == 'f') { put(o, cap, &p, "smb: los .conf no se suben (pueden llevar claves)\n"); return 1; } }
    uint64_t tot = 0; int dir = 0;
    if (unid_tam(orig, &tot, &dir) != 0) { int s = vfs_size(orig); if (s < 0) { put(o, cap, &p, "smb: no encuentro "); put(o, cap, &p, orig); put(o, cap, &p, "\n"); return 1; } tot = (uint64_t)s; }
    if (dir) { put(o, cap, &p, "smb: es una carpeta (sube los archivos de uno en uno)\n"); return 1; }
    uint8_t *buf = (uint8_t *)kmalloc(tot < SMB_TROZO ? (tot ? tot : 1) : SMB_TROZO);
    if (!buf) { put(o, cap, &p, "smb: sin memoria\n"); return 1; }
    uint64_t off = 0;
    do {
        uint32_t k = tot - off > SMB_TROZO ? SMB_TROZO : (uint32_t)(tot - off);
        int r = k ? vfs_read_at(orig, off, buf, k) : 0;
        if (r < 0) { put(o, cap, &p, "smb: no se pudo leer "); put(o, cap, &p, orig); put(o, cap, &p, "\n"); kfree(buf); return 1; }
        q.op = SMB_SUBE; q.desde = off; q.crear = off == 0;
        if (corre(&q, buf, (uint32_t)r, &d, &dn, v, err, sizeof err)) { put(o, cap, &p, "smb: "); put(o, cap, &p, err); put(o, cap, &p, "\n"); kfree(buf); return 1; }
        if (d) kfree(d);
        if ((uint32_t)v[0] != (uint32_t)r) { put(o, cap, &p, "smb: el servidor no lo acepto entero\n"); kfree(buf); return 1; }
        off += (uint32_t)r;
    } while (off < tot);
    kfree(buf);
    put(o, cap, &p, "smb: subido a //"); put(o, cap, &p, q.servidor); put(o, cap, &p, "/"); put(o, cap, &p, q.recurso); put(o, cap, &p, "/"); put(o, cap, &p, q.ruta);
    put(o, cap, &p, " ("); tam(o, cap, &p, off); put(o, cap, &p, ")\n");
    return 1;
#endif
}
