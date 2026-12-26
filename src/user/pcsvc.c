/* SOMA_1203_PC_VENTANA: SOMA PC en ring 3: un proceso por maquina encendida (src/core/pc_abi.h). Capacidades: dormir y esperar un
 * aviso del nucleo. Ni archivos, ni red, ni pantalla, ni sonido. */
#include "sbxrt.h"
#include "../core/pc_abi.h"
#include "../apps/pc_motor.h"
#include "../arch/x86_64/usermode.h"

#define BAR() __asm__ volatile ("" ::: "memory")
static struct pc_ctl *const C = (struct pc_ctl *)(uintptr_t)PC_SH_VA;
static uint8_t *const SH = (uint8_t *)(uintptr_t)PC_SH_VA;

static void espera(long ms)
{
    long r; register long rsi __asm__("rsi") = 0; long a = ms;
    __asm__ volatile ("syscall" : "=a"(r), "+D"(a), "+r"(rsi) : "0"((long)SYS_SOMA_ESPERA) : "rcx", "r11", "rdx", "r8", "r9", "r10", "memory");
    (void)r;
}
int sbx_main(const struct sbx_in *in, const uint8_t *data, struct sbx_out *out)
{
    (void)out;
    C->version = PC_VERSION; C->magic = PC_MAGIC;
    const struct pc_req *q = (const struct pc_req *)(const void *)data;
    uint32_t rn = in->len >= sizeof *q ? pcmo_ram(q->perfil) : 0;
    struct pc_motor *o = (struct pc_motor *)kmalloc(sizeof *o);
    uint8_t *ram = rn ? (uint8_t *)kmalloc(rn + 4096u) : 0;
    if (ram) ram = (uint8_t *)(((uintptr_t)ram + 4095u) & ~(uintptr_t)4095);
    int e = o && ram ? pcmo_enciende(o, C, SH + PC_IMG_OFF, SH + PC_BUF_OFF, ram, rn, q) : -1;
    BAR();
    C->estado = e ? PC_E_ERROR : PC_E_LISTO;
    if (e) return 0;
    for (;;) {
        BAR();
        uint32_t seq = C->seq;
        if (seq == C->hecho) { espera(10000); continue; }
        uint32_t cmd = C->cmd;
        BAR();
        if (cmd != PC_C_FIN) pcmo_orden(o, cmd);
        BAR();
        C->hecho = seq;
        if (cmd == PC_C_FIN) return 0;
    }
}
