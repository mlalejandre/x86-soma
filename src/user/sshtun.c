/* SOMA_370_SSH: el cliente SSH aislado (ring 3). Una conexion por proceso: nombre, TCP y SSH completo (src/net/ssh_proto.c).
 * El nucleo (src/apps/ssh_tun.c) le pasa lo tecleado y recibe lo que sale por dos anillos (src/core/ssh_abi.h).
 * Capacidades: red, dormir y la hora; nada mas (ni archivos ni pantalla). El azar y la clave de SOMA los manda el nucleo. */
#include "sbxrt.h"
#include "../core/ssh_abi.h"
#include "../net/ssh_proto.h"
#include "../core/tlscrypto.h"
#include "../arch/x86_64/usermode.h"

#define TCP_EOF (-1)
#define TCP_ERR (-2)
#define BAR() __asm__ volatile ("" ::: "memory")
uint64_t timer_get_uptime_ms(void);
int dns_resolve(const char *name, uint8_t *ip_out, uint32_t timeout_ms);
int tcp_connect(const uint8_t *dst_ip, uint16_t dst_port, uint32_t timeout_ms);
int tcp_send(int h, const void *data, uint32_t len);
int tcp_recv(int h, void *buf, uint16_t max, uint32_t timeout_ms);
int tcp_close(int h);
static inline void duerme(long ms) { long a = ms, r; __asm__ volatile ("syscall" : "=a"(r), "+D"(a) : "0"((long)SYS_SLEEP) : "rcx", "r11", "rsi", "rdx", "r8", "r9", "r10", "memory"); (void)r; }

static struct ssht_ctl *const C = (struct ssht_ctl *)(uintptr_t)SSHT_SH_VA;
static uint8_t *const TX = (uint8_t *)(uintptr_t)(SSHT_SH_VA + SSHT_TX_OFF);
static uint8_t *const RX = (uint8_t *)(uintptr_t)(SSHT_SH_VA + SSHT_RX_OFF);
static int s_h = -1;
static uint8_t s_semilla[32]; static uint64_t s_ctr;
static void azar(uint8_t *o, size_t n)
{
    uint8_t b[40], h[32];
    while (n) { memcpy(b, s_semilla, 32); memcpy(b + 32, &s_ctr, 8); s_ctr++; sha256(b, 40, h); size_t c = n < 32 ? n : 32; memcpy(o, h, c); o += c; n -= c; }
}
void rng_bytes(void *out, size_t n) { azar((uint8_t *)out, n); }   /* lo pide tlscrypto (tls_random); aqui no se usa */
static int tx(void *c, const uint8_t *d, uint32_t n) { (void)c; while (n) { uint32_t k = n > 4096 ? 4096 : n; if (tcp_send(s_h, d, k) < 0) return -1; d += k; n -= k; } return 0; }
static int rx(void *c, uint8_t *d, uint32_t max, uint32_t ms) { (void)c; int r = tcp_recv(s_h, d, (uint16_t)(max > 16384 ? 16384 : max), ms); return r == TCP_EOF ? -1 : r == TCP_ERR ? -2 : r; }
static uint64_t ahora(void) { return timer_get_uptime_ms(); }
static void pon(char *d, uint32_t cap, const char *a, const char *b)
{
    uint32_t k = 0;
    for (; a && *a && k + 1 < cap; ) d[k++] = *a++;
    for (; b && *b && k + 1 < cap; ) { char c = *b++; d[k++] = (uint8_t)c < 32 && c != '\n' ? ' ' : c; }
    d[k] = 0;
}
static int iguales(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static void fallo(const char *a, const char *b) { pon(C->err, sizeof C->err, a, b); BAR(); C->estado = SSHT_E_ERROR; }
/* espera una orden del nucleo (devuelve cual); CIERRA o si el plazo pasa: 0 */
static uint32_t espera_orden(uint32_t ms)
{
    uint64_t t0 = timer_get_uptime_ms();
    for (;;) {
        BAR();
        uint32_t seq = C->cmd_seq;
        if (seq != C->cmd_hecho) { uint32_t c = C->cmd; BAR(); C->cmd_hecho = seq; return c == SSHT_CMD_CIERRA ? 0 : c; }
        if (timer_get_uptime_ms() - t0 > ms) return 0;
        duerme(5);
    }
}
static struct ssh S;

int web_aes_pon(void);
int sbx_main(const struct sbx_in *in, const uint8_t *data, struct sbx_out *out)
{
    out->status = 0; (void)web_aes_pon();                                  /* SOMA_1639_CIFRADO_AGIL: AES-GCM con las instrucciones, si las hay */
    if (in->len < sizeof(struct ssht_req)) return 1;
    static struct ssht_req q; memcpy(&q, data, sizeof q);
    q.host[sizeof q.host - 1] = 0; q.usuario[sizeof q.usuario - 1] = 0; q.clave[sizeof q.clave - 1] = 0;
    q.huella_conocida[sizeof q.huella_conocida - 1] = 0; q.term[sizeof q.term - 1] = 0; q.exec[sizeof q.exec - 1] = 0;
    for (int i = 0; i < 2000 && C->magic != SSHT_MAGIC; ++i) duerme(1);
    if (C->magic != SSHT_MAGIC || C->version != SSHT_VERSION) return 1;
    memcpy(s_semilla, q.azar, 32); s_ctr = 0;
    C->salida = -1;
    uint32_t ms = q.ms ? (q.ms > 20000 ? 20000 : q.ms) : 15000;
    uint8_t ip[4];
    if (!dns_resolve(q.host, ip, ms)) { fallo("no encuentro el equipo ", q.host); return 0; }
    s_h = tcp_connect(ip, q.port ? q.port : 22, ms);
    if (s_h < 0) { fallo("no se pudo conectar (\302\277est\303\241 encendido y con SSH activado?)", 0); return 0; }
    struct ssh_io io = { 0, tx, rx, ahora, azar };
    if (ssh_conecta(&S, &io, ms)) { fallo(S.err, 0); tcp_close(s_h); return 0; }
    pon(C->huella, sizeof C->huella, S.huella, 0); pon(C->tipo, sizeof C->tipo, S.hk_tipo, 0); pon(C->version_srv, sizeof C->version_srv, S.v_s, 0);
    /* la huella: si ya se conoce tiene que ser la misma; si no, la persona decide */
    if (q.huella_conocida[0]) {
        if (!iguales(q.huella_conocida, S.huella)) { fallo("\302\241LA CLAVE DEL EQUIPO HA CAMBIADO! Puede ser una reinstalaci\303\263n o alguien suplant\303\241ndolo. Ahora: ", S.huella); ssh_cierra(&S); tcp_close(s_h); return 0; }
    } else {
        BAR(); C->estado = SSHT_E_HUELLA;
        uint32_t o = espera_orden(10u * 60u * 1000u);
        if (o != SSHT_CMD_ACEPTA) { pon(C->err, sizeof C->err, "conexi\303\263n cancelada", 0); ssh_cierra(&S); tcp_close(s_h); BAR(); C->estado = SSHT_E_CERRADO; return 0; }
    }
    BAR(); C->estado = SSHT_E_ENTRANDO;
    char clave[128]; memcpy(clave, q.clave, sizeof clave); memset(q.clave, 0, sizeof q.clave);
    int r = ssh_entra(&S, q.usuario, q.hay_semilla ? q.semilla : 0, clave, ms);
    memset(q.semilla, 0, sizeof q.semilla);
    for (int intento = 0; r != SSH_AUTH_OK && intento < 3; intento++) {
        if (r == SSH_AUTH_FALLO && !clave[0]) { fallo(S.err, 0); ssh_cierra(&S); tcp_close(s_h); return 0; }
        if (r == SSH_AUTH_FALLO && S.err[0] && !(S.err[0] == 'u' && S.err[1] == 's')) { fallo(S.err, 0); ssh_cierra(&S); tcp_close(s_h); return 0; }   /* no es "usuario o contrasena": no se repite */
        pon(C->err, sizeof C->err, r == SSH_AUTH_FALLO ? "contrase\303\261a incorrecta" : "", 0);
        C->intentos = intento;
        BAR(); C->estado = SSHT_E_CLAVE;
        uint32_t o = espera_orden(10u * 60u * 1000u);
        if (o != SSHT_CMD_CLAVE) { pon(C->err, sizeof C->err, "conexi\303\263n cancelada", 0); ssh_cierra(&S); tcp_close(s_h); BAR(); C->estado = SSHT_E_CERRADO; return 0; }
        uint32_t k = 0; while (k + 1 < sizeof clave && C->clave[k]) { clave[k] = C->clave[k]; k++; } clave[k] = 0;
        memset(C->clave, 0, sizeof C->clave);
        BAR(); C->estado = SSHT_E_ENTRANDO; C->err[0] = 0;
        r = ssh_entra(&S, q.usuario, 0, clave, ms);
    }
    memset(clave, 0, sizeof clave);
    if (r != SSH_AUTH_OK) { fallo(S.err[0] ? S.err : "no se pudo entrar", 0); ssh_cierra(&S); tcp_close(s_h); return 0; }
    if (S.banner) pon(C->banner, sizeof C->banner, S.banner, 0);
    if (ssh_sesion(&S, q.term[0] ? q.term : "xterm-256color", q.cols, q.filas, q.exec[0] ? q.exec : 0, ms)) { fallo(S.err, 0); ssh_cierra(&S); tcp_close(s_h); return 0; }
    C->err[0] = 0;
    BAR(); C->estado = SSHT_E_LISTO;
    uint8_t *buf = (uint8_t *)kmalloc(16384);
    if (!buf) { fallo("sin memoria", 0); return 0; }
    for (;;) {
        BAR();
        uint32_t seq = C->cmd_seq;
        if (seq != C->cmd_hecho) {
            uint32_t c = C->cmd;
            if (c == SSHT_CMD_CIERRA) { ssh_cierra(&S); tcp_close(s_h); BAR(); C->cmd_hecho = seq; C->estado = SSHT_E_CERRADO; return 0; }
            if (c == SSHT_CMD_TAMANO) (void)ssh_tamano(&S, C->cols, C->filas);
            BAR(); C->cmd_hecho = seq;
        }
        int hizo = 0;
        uint32_t w = C->tx_w, r0 = C->tx_r, n = w - r0;
        if (n > SSHT_RING) { fallo("anillo de salida incoherente", 0); return 0; }
        if (n) {
            uint32_t off = r0 % SSHT_RING, c = SSHT_RING - off;
            if (c > n) c = n;
            if (c > 16384) c = 16384;
            memcpy(buf, TX + off, c);
            int e = ssh_envia(&S, buf, c, 0);
            if (e < 0) { fallo(S.err[0] ? S.err : "no se pudo enviar", 0); return 0; }
            if (e > 0) { BAR(); C->tx_r = r0 + (uint32_t)e; hizo = 1; }
        }
        uint32_t libre = SSHT_RING - (C->rx_w - C->rx_r);
        if (libre >= 1024) {
            int g = ssh_lee(&S, buf, libre < 16384 ? libre : 16384, hizo ? 0 : 3);
            if (g > 0) {
                uint32_t wr = C->rx_w, off = wr % SSHT_RING, c = SSHT_RING - off;
                if (c > (uint32_t)g) c = (uint32_t)g;
                memcpy(RX + off, buf, c);
                if ((uint32_t)g > c) memcpy(RX, buf + c, (uint32_t)g - c);
                BAR(); C->rx_w = wr + (uint32_t)g; hizo = 1;
            } else if (g == -1) { C->salida = S.salida; ssh_cierra(&S); tcp_close(s_h); BAR(); C->estado = SSHT_E_CERRADO; return 0; }
            else if (g == -2) { fallo(S.err, 0); tcp_close(s_h); return 0; }
        }
        if (!hizo) duerme(1);
    }
}
