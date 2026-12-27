/* SOMA_1224_MAC_VENTANA: SOMA MAC en ring 3: un proceso por maquina encendida (src/core/mac_abi.h). Capacidades: dormir y esperar un aviso del nucleo. Ni archivos,
 * ni red, ni pantalla, ni sonido. */
#include "sbxrt.h"
#include "../core/mac_abi.h"
#include "../apps/mac_motor.h"
#include "../arch/x86_64/usermode.h"
#define BAR() __asm__ volatile ("" ::: "memory")
static struct maq_ctl *const C = (struct maq_ctl *)(uintptr_t)MAQ_SH_VA;
static uint8_t *const SH = (uint8_t *)(uintptr_t)MAQ_SH_VA;
static void espera(long ms)
{
    long r; register long rsi __asm__("rsi") = 0; long a = ms;
    __asm__ volatile ("syscall" : "=a"(r), "+D"(a), "+r"(rsi) : "0"((long)SYS_SOMA_ESPERA) : "rcx", "r11", "rdx", "r8", "r9", "r10", "memory");
    (void)r;
}
int sbx_main(const struct sbx_in *in, const uint8_t *data, struct sbx_out *out)
{
    (void)out; C->version = MAQ_VERSION; C->magic = MAQ_MAGIC;
    const struct mac_req *q = (const struct mac_req *)(const void *)data; uint32_t rn = in->len >= sizeof *q && in->len - sizeof *q >= q->rom_n ? mamo_ram(q->modelo) : 0;
    struct mac_motor *o = (struct mac_motor *)kmalloc(sizeof *o); uint8_t *ram = rn ? (uint8_t *)kmalloc(rn) : 0;
    int e = o && ram ? mamo_enciende(o, C, SH + MAQ_IMG_OFF, SH + MAQ_BUF_OFF, SH + MAQ_SON_OFF, ram, q, data + sizeof *q) : -1;
    BAR(); C->estado = e ? MAQ_E_ERROR : MAQ_E_LISTO; if (e) return 0;
    for (;;) {
        BAR(); uint32_t seq = C->seq; if (seq == C->hecho) { espera(10000); continue; }
        uint32_t cmd = C->cmd; BAR(); if (cmd != MAQ_C_FIN) mamo_orden(o, cmd);
        BAR(); C->hecho = seq; if (cmd == MAQ_C_FIN) return 0;
    }
}
