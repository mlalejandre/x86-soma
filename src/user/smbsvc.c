/* SOMA_613_SMB: cliente de carpetas compartidas (SMB2) aislado: un proceso por operacion (ver src/core/smb_abi.h). Todo lo que manda
 * el servidor se analiza aqui (src/net/smb2_proto.c). Capacidades: red, dormir y la hora; ni archivos ni pantalla. */
#include "sbxrt.h"
#include "../core/smb_abi.h"
#include "../net/smb2_proto.h"
#include "../core/tlscrypto.h"
#include "../arch/x86_64/usermode.h"

#define TCP_EOF (-1)
#define TCP_ERR (-2)
uint64_t timer_get_uptime_ms(void);
int dns_resolve(const char *name, uint8_t *ip_out, uint32_t timeout_ms);
int tcp_connect(const uint8_t *dst_ip, uint16_t dst_port, uint32_t timeout_ms);
int tcp_send(int h, const void *data, uint32_t len);
int tcp_recv(int h, void *buf, uint16_t max, uint32_t timeout_ms);
int tcp_close(int h);

static int s_h = -1;
static uint8_t s_sem[32]; static uint64_t s_ctr;
static void azar(uint8_t *o, uint32_t n) { uint8_t b[40], h[32]; while (n) { memcpy(b, s_sem, 32); memcpy(b + 32, &s_ctr, 8); s_ctr++; sha256(b, 40, h); uint32_t c = n < 32 ? n : 32; memcpy(o, h, c); o += c; n -= c; } }
void rng_bytes(void *out, size_t n) { azar((uint8_t *)out, (uint32_t)n); }
static int tx(void *c, const uint8_t *d, uint32_t n) { (void)c; while (n) { uint32_t k = n > 8192 ? 8192 : n; if (tcp_send(s_h, d, k) < 0) return -1; d += k; n -= k; } return 0; }
static int rx(void *c, uint8_t *d, uint32_t max, uint32_t ms) { (void)c; int r = tcp_recv(s_h, d, (uint16_t)(max > 16384 ? 16384 : max), ms); return r == TCP_EOF || r == TCP_ERR ? -1 : r; }
static struct smb2 S;
static void error(struct sbx_out *out, const char *m)
{
    uint32_t p = 0; while (m && m[p] && p + 2 < SBX_OUT_INLINE) { out->inline_data[p] = (uint8_t)m[p]; p++; }
    out->inline_data[p++] = 0; out->inline_len = p; out->status = -1;
}
static void pon(char *o, uint32_t cap, uint32_t *p, const char *s) { while (*s && *p + 1 < cap) o[(*p)++] = *s++; }
static void num(char *o, uint32_t cap, uint32_t *p, uint64_t v) { char t[24]; int i = 23; t[i] = 0; if (!v) t[--i] = '0'; while (v) { t[--i] = (char)('0' + v % 10); v /= 10; } pon(o, cap, p, t + i); }

int sbx_main(const struct sbx_in *in, const uint8_t *data, struct sbx_out *out)
{
    if (in->len < sizeof(struct smb_req)) { error(out, "peticion no valida"); return 0; }
    struct smb_req q; memcpy(&q, data, sizeof q);
    const uint8_t *extra = data + sizeof q; uint32_t extra_n = (uint32_t)(in->len - sizeof q);
    q.servidor[sizeof q.servidor - 1] = 0; q.recurso[sizeof q.recurso - 1] = 0; q.ruta[sizeof q.ruta - 1] = 0;
    q.usuario[sizeof q.usuario - 1] = 0; q.clave[sizeof q.clave - 1] = 0; q.dominio[sizeof q.dominio - 1] = 0;
    memcpy(s_sem, q.azar, 32);
    uint8_t ip[4];
    int lit = 1; { uint32_t v = 0, nd = 0, np = 0; for (const char *c = q.servidor; *c; c++) { if (*c >= '0' && *c <= '9') { v = v * 10 + (uint32_t)(*c - '0'); nd++; if (v > 255 || nd > 3) lit = 0; } else if (*c == '.' && nd && np < 3) { ip[np++] = (uint8_t)v; v = 0; nd = 0; } else lit = 0; }
                   if (lit && np == 3 && nd) ip[3] = (uint8_t)v; else lit = 0; }   /* una IP escrita tal cual */
    if (!lit && dns_resolve(q.servidor, ip, 5000) != 0) { error(out, "no encuentro ese equipo en la red"); return 0; }
    s_h = tcp_connect(ip, (uint16_t)(q.puerto ? q.puerto : 445), 8000);
    if (s_h < 0) { error(out, "el equipo no contesta (esta encendido y comparte carpetas?)"); return 0; }
    S.io.tx = tx; S.io.rx = rx; S.io.azar = azar; S.io.ahora_ft = 0;
    char srv[64]; uint32_t k = 0; for (int i = 0; i < 4; i++) { num(srv, sizeof srv, &k, ip[i]); if (i < 3) srv[k++] = '.'; } srv[k] = 0;
    if (smb2_sesion(&S, q.usuario, q.clave, q.dominio)) { error(out, S.err); tcp_close(s_h); return 0; }
    memset(q.clave, 0, sizeof q.clave);
    if (smb2_arbol(&S, srv, q.recurso)) { error(out, S.err); smb2_adios(&S); tcp_close(s_h); return 0; }
    struct smb2_fid f;
    if (q.op == SMB_LISTA) {
        if (smb2_abre(&S, q.ruta, 1, 0, &f)) { error(out, S.err); smb2_adios(&S); tcp_close(s_h); return 0; }
        uint32_t cap = 4u << 20, p = 0; char *o = (char *)kmalloc(cap);
        static struct smb2_ent e[128];
        int prim = 1, n;
        while (o && (n = smb2_lista(&S, &f, prim, e, 128)) != 0) {
            prim = 0;
            if (n == -2) continue;
            if (n < 0) { error(out, S.err); break; }
            for (int i = 0; i < n && p + 300 < cap; i++) {
                pon(o, cap, &p, e[i].atrib & 0x10 ? "D\t" : "F\t"); num(o, cap, &p, e[i].tam); o[p++] = '\t';
                for (char *c = e[i].nombre; *c; c++) if (*c == '\t' || *c == '\n') *c = ' ';
                pon(o, cap, &p, e[i].nombre); o[p++] = '\n';
            }
        }
        smb2_cierra(&S, &f);
        if (o && out->status == 0) { out->data_va = (uint64_t)(uintptr_t)o; out->data_len = p; }
    } else if (q.op == SMB_BAJA) {
        if (smb2_abre(&S, q.ruta, 0, 0, &f)) { error(out, S.err); smb2_adios(&S); tcp_close(s_h); return 0; }
        uint32_t quiero = q.cuanto > SMB_TROZO ? SMB_TROZO : q.cuanto;
        if (q.desde >= f.tam) quiero = 0; else if (f.tam - q.desde < quiero) quiero = (uint32_t)(f.tam - q.desde);
        uint8_t *o = (uint8_t *)kmalloc(quiero ? quiero : 1); uint32_t p = 0;
        while (o && p < quiero) { int r = smb2_lee(&S, &f, q.desde + p, o + p, quiero - p); if (r < 0) { error(out, S.err); break; } if (!r) break; p += (uint32_t)r; }
        smb2_cierra(&S, &f);
        if (o && out->status == 0) { out->data_va = (uint64_t)(uintptr_t)o; out->data_len = p; out->val[0] = (int32_t)(uint32_t)f.tam; out->val[1] = (int32_t)(uint32_t)(f.tam >> 32); }
    } else if (q.op == SMB_SUBE) {
        if (smb2_abre(&S, q.ruta, 0, q.crear ? 1 : 2, &f)) { error(out, S.err); smb2_adios(&S); tcp_close(s_h); return 0; }
        uint32_t p = 0;
        while (p < extra_n) { int r = smb2_escribe(&S, &f, q.desde + p, extra + p, extra_n - p); if (r <= 0) { error(out, S.err); break; } p += (uint32_t)r; }
        smb2_cierra(&S, &f);
        out->val[0] = (int32_t)p;
    } else error(out, "operacion no valida");
    smb2_adios(&S);
    tcp_close(s_h);
    return 0;
}
