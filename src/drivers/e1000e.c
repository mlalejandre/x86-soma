/* SOMA_170_T480S: Ethernet Intel de la familia e1000/e1000e por sondeo, como interfaz "eth0" de netif.
 *
 *   - ThinkPad T480s: Intel I219-LM / I219-V (MAC del chipset, PHY externo por MDIO). Referencia: Linux
 *     drivers/net/ethernet/intel/e1000e/ (ich8lan.c, netdev.c). Particularidades que se tratan:
 *       * modo de ultra bajo consumo (ULP) que dejan Windows/Linux al apagar sin cable: con el firmware de gestion (ME) se
 *         le pide que lo quite (H2ME/FWSM); sin ME, como e1000_disable_ulp_lpt_lp de Linux (LANPHYPC, SMBus, ULP_CONFIG1);
 *       * semaforo software/firmware (EXTCNF_CTRL.SWFLAG) para el PHY: el ME tambien lo usa;
 *       * ajustes de Sunrise Point en la transmision (IOSFPC, TARC0) como Linux.
 *   - QEMU: 82574L (-device e1000e) y 82540EM (-device e1000) con los mismos descriptores clasicos (legacy).
 * Anillos de 32 descriptores de 16 bytes con buffers de 2 KiB. Sin interrupciones: la pila sondea (netif_poll).
 * Interruptor: soma.ethernet=off. */
#include <stdint.h>
#include "e1000e.h"
#include "netif.h"
#include "pci.h"
#include "pmm.h"
#include "vmm.h"
#include "mmio_alto.h"
#include "console.h"
#include "idt.h"
#include "bootfb.h"

static int msi_on;                                                       /* SOMA_575_RED_AVISA */

#define R_CTRL     0x00000
#define R_STATUS   0x00008
#define R_EECD     0x00010
#define R_CTRL_EXT 0x00018
#define R_MDIC     0x00020
#define R_FEXTNVM3 0x0003C
#define R_ICR      0x000C0
#define R_IMC      0x000D8
#define R_RCTL     0x00100
#define R_TCTL     0x00400
#define R_TIPG     0x00410
#define R_FEXTNVM7 0x000E4
#define R_EXTCNF   0x00F00
#define R_IOSFPC   0x00F28
#define R_RDBAL    0x02800
#define R_RDBAH    0x02804
#define R_RDLEN    0x02808
#define R_RDH      0x02810
#define R_RDT      0x02818
#define R_TDBAL    0x03800
#define R_TDBAH    0x03804
#define R_TDLEN    0x03808
#define R_TDH      0x03810
#define R_TDT      0x03818
#define R_TARC0    0x03840
#define R_MTA      0x05200
#define R_RAL0     0x05400
#define R_RAH0     0x05404
#define R_H2ME     0x05B50
#define R_FWSM     0x05B54
/* SOMA_442_I219_TX: lo que Linux toca en los PCH para que la transmision arranque (ich8lan.c, netdev.c) */
#define R_RXDCTL0  0x02828
#define R_TXDCTL0  0x03828
#define R_TXDCTL1  0x03928
#define R_TARC1    0x03940
#define R_RFCTL    0x05008
#define R_PBECCSTS 0x0100C
#define R_FEXTNVM11 0x05BBC
#define PCI_DESC_RING 0xE4                    /* PCICFG_DESC_RING_STATUS: bit 8 = hay que vaciar los anillos */
/* SOMA_443_I219_RESCATE: lo que faltaba de Linux (e1000_reset_hw_ich8lan, e1000_init_hw_ich8lan, e1000e_reset,
 * e1000_platform_pm_pch_lpt) y lo que se mira si la transmision no arranca */
#define R_LTRV     0x000F8
#define R_PBA      0x01000
#define R_KABGTXD  0x03004
#define R_TDFH     0x03410
#define R_TDFT     0x03418
#define R_TDFHS    0x03420
#define R_TDFTS    0x03428
#define R_GCR      0x05B00
#define PCI_LTR_MAX 0xA8                      /* E1000_PCI_LTR_CAP_LPT: latencia maxima que admite la plataforma */
#define CTRL_PHY_RST (1u << 31)

#define CTRL_SLU   (1u << 6)
#define CTRL_ASDE  (1u << 5)
#define CTRL_FRCSPD (1u << 11)
#define CTRL_FRCDPX (1u << 12)
#define CTRL_ILOS  (1u << 7)
#define CTRL_RST   (1u << 26)
#define CTRL_LANPHYPC_OVR (1u << 16)
#define CTRL_LANPHYPC_VAL (1u << 17)
#define NRX 32
#define NTX 32
#define BUFSZ 2048

struct rxd { uint64_t addr; uint16_t len, csum; uint8_t status, errors; uint16_t special; } __attribute__((packed));
struct txd { uint64_t addr; uint16_t len; uint8_t cso, cmd, status, css; uint16_t special; } __attribute__((packed));

static volatile uint8_t *mm;
static int ok, pch;
static uint16_t dev_id;
static uint8_t mac[6], phy_addr = 1;
static volatile struct rxd *rx; static volatile struct txd *tx;
static uint8_t *rxbuf, *txbuf;
static uint32_t rx_next, tx_next;
static uint32_t st_tx, st_rx, st_txerr, st_rxerr; static uint64_t st_txb, st_rxb;
static const char *why = "no iniciada";
static uint32_t ulp_how;                     /* 0 nada, 1 ME, 2 sin ME, 3 sin ME y fallo */
static uint8_t pb, ps, pf_;                  /* SOMA_442_I219_TX: donde esta en el bus PCI */
static int vaciado, tx_atasco_dicho; static uint32_t estado_anillo;   /* si hubo que vaciar los anillos; el aviso de atasco, una vez */
static volatile int tx_lock;
/* SOMA_443_I219_RESCATE: los valores de fabrica tras el reinicio (Linux los conserva y solo cambia sus campos), la transmision en
 * vuelo (el descriptor mas antiguo sin terminar y cuando se mando cada uno), los rescates hechos y la latencia (LTR) pedida */
static uint32_t ini_tctl, ini_txdctl, ini_tarc0, ini_gcr, ini_pba;
static uint32_t tx_sucio, t_tx[NTX], rescates, t_enlace; static int fase_rescate, sin_salida_dicho, ltr_enlace = -1; static uint32_t ltr_valor;
static volatile int reiniciando;

static inline uint32_t rd(uint32_t r) { return *(volatile uint32_t *)(mm + r); }
static inline void wr(uint32_t r, uint32_t v) { *(volatile uint32_t *)(mm + r) = v; }
static void wait_ms(uint32_t ms) { uint64_t t = timer_get_uptime_ms() + ms + 1; while (timer_get_uptime_ms() < t) __asm__ volatile ("pause"); }
/* SOMA_443_I219_RESCATE: lo escrito por la CPU, a la memoria (por si la tarjeta lee sin pasar por la cache: GCR "no snoop") */
static void a_memoria(const volatile void *p, uint32_t n)
{
#if defined(__x86_64__) || defined(__i386__)
    uintptr_t a = (uintptr_t)p & ~(uintptr_t)63, e = (uintptr_t)p + n;
    for (; a < e; a += 64) __asm__ volatile ("clflush (%0)" :: "r"(a) : "memory");
    __asm__ volatile ("mfence" ::: "memory");
#else
    (void)p; (void)n; __sync_synchronize();
#endif
}

/* Identificadores PCI de la familia que se aceptan */
static int known(uint16_t id, int *is_pch)
{
    static const uint16_t pchs[] = {      /* I217, I218, I219 (LPT, SPT/KBP, CNP...) */
        0x153A, 0x153B, 0x155A, 0x1559, 0x15A0, 0x15A1, 0x15A2, 0x15A3, 0x156F, 0x1570, 0x15B7, 0x15B8, 0x15B9,
        0x15BB, 0x15BC, 0x15BD, 0x15BE, 0x15D6, 0x15D7, 0x15D8, 0x15E3, 0x15DF, 0x15E0, 0x15E1, 0x15E2, 0x0D4E, 0x0D4F, 0x0D4C, 0x0D4D,
        /* SOMA_441_I219: las siguientes generaciones, que Linux lleva con el mismo codigo que la de Cannon Lake (e1000_pch_cnp y
         * posteriores): Comet Lake (I219 12), Tiger Lake (13-15; p. ej. el Dell OptiPlex 5090, 15F9), Alder Lake (16, 17, 19),
         * Raptor Lake (22, 23), Meteor Lake (18) y Lunar Lake (20, 21) */
        0x0D53, 0x0D55, 0x15FB, 0x15FC, 0x15F9, 0x15FA, 0x15F4, 0x15F5, 0x1A1E, 0x1A1F, 0x1A1C, 0x1A1D, 0x550C, 0x550D,
        0x0DC7, 0x0DC8, 0x0DC5, 0x0DC6, 0x550A, 0x550B, 0x550E, 0x550F, 0x5510, 0x5511 };
    static const uint16_t classic[] = { 0x100E, 0x100F, 0x10D3, 0x10F6, 0x150C, 0x10D4, 0x10EA, 0x10EB, 0x10EF, 0x10F0 };
    for (unsigned i = 0; i < sizeof pchs / sizeof pchs[0]; i++) if (pchs[i] == id) { *is_pch = 1; return 1; }
    for (unsigned i = 0; i < sizeof classic / sizeof classic[0]; i++) if (classic[i] == id) { *is_pch = 0; return 1; }
    return 0;
}

int e1000e_pci_known(uint16_t id) { int p; return known(id, &p); }   /* SOMA_228_ARRANQUE: para el informe de hardware */

/* ---- PHY por MDIO ---- */
static int swflag_get(void)                  /* PCH: semaforo con el firmware para tocar el PHY */
{
    if (!pch) return 0;
    uint64_t t = timer_get_uptime_ms() + 1000;
    while (rd(R_EXTCNF) & (1u << 5)) { if (timer_get_uptime_ms() > t) return -1; wait_ms(1); }
    wr(R_EXTCNF, rd(R_EXTCNF) | (1u << 5));
    t = timer_get_uptime_ms() + 1000;
    while (!(rd(R_EXTCNF) & (1u << 5))) { if (timer_get_uptime_ms() > t) { wr(R_EXTCNF, rd(R_EXTCNF) & ~(1u << 5)); return -2; } wait_ms(1); }
    return 0;
}
static void swflag_put(void) { if (pch) wr(R_EXTCNF, rd(R_EXTCNF) & ~(1u << 5)); }
static int mdic(int write, uint8_t addr, uint8_t reg, uint16_t *val)
{
    uint32_t c = (uint32_t)(write ? *val : 0) | ((uint32_t)(reg & 0x1F) << 16) | ((uint32_t)(addr & 0x1F) << 21) | (write ? (1u << 26) : (2u << 26));
    wr(R_MDIC, c);
    for (int i = 0; i < 2000; i++) {
        uint32_t v = rd(R_MDIC);
        if (v & (1u << 28)) { if (v & (1u << 30)) return -2; if (!write) *val = (uint16_t)v; return 0; }
        for (volatile int k = 0; k < 200; k++) __asm__ volatile ("pause");
    }
    return -1;
}
/* registros con pagina del PHY de los PCH (PHY_REG(pagina, registro)): paginas >= 768 en la direccion 1 */
static int phy_hv(int write, uint16_t page, uint8_t reg, uint16_t *val)
{
    uint8_t a = page >= 768 ? 1 : 2;
    if (reg > 15) { uint16_t p = (uint16_t)(page << 5); if (mdic(1, a, 0x1F, &p)) return -1; }
    return mdic(write, a, reg, val);
}
static int phy_read(uint8_t reg, uint16_t *v)
{
    if (swflag_get()) return -3;
    int r = mdic(0, phy_addr, reg, v);
    swflag_put();
    return r;
}

/* ---- ULP (I217/I218/I219) ---- */
static void disable_ulp(void)
{
    if (rd(R_FWSM) & (1u << 15)) {                                          /* firmware de gestion (ME) presente */
        ulp_how = 1;
        uint32_t h = rd(R_H2ME);
        wr(R_H2ME, (h & ~0x800u) | 0x1000u);                                /* quitar ULP, imponer el ajuste */
        for (int i = 0; i < 250 && (rd(R_FWSM) & 0x400u); i++) wait_ms(10);   /* ULP_CFG_DONE */
        wr(R_H2ME, rd(R_H2ME) & ~0x1000u);
        return;
    }
    ulp_how = 2;
    if (swflag_get()) { ulp_how = 3; return; }
    /* LANPHYPC: reinicia la alimentacion del PHY (contador de configuracion a 50 ms) */
    wr(R_FEXTNVM3, (rd(R_FEXTNVM3) & ~0x0C000000u) | 0x04000000u);
    uint32_t c = rd(R_CTRL);
    wr(R_CTRL, (c | CTRL_LANPHYPC_OVR) & ~CTRL_LANPHYPC_VAL); (void)rd(R_STATUS);
    wait_ms(1);
    wr(R_CTRL, rd(R_CTRL) & ~CTRL_LANPHYPC_OVR); (void)rd(R_STATUS);
    for (int i = 0; i < 20 && !(rd(R_CTRL_EXT) & 4u); i++) wait_ms(6);      /* LPCD */
    wait_ms(30);
    uint16_t v;
    if (phy_hv(0, 769, 23, &v)) {                                           /* CV_SMB_CTRL: si no responde, forzar SMBus en el MAC */
        wr(R_CTRL_EXT, rd(R_CTRL_EXT) | 0x800u); wait_ms(50);
        if (phy_hv(0, 769, 23, &v)) { ulp_how = 3; swflag_put(); return; }
    }
    v &= (uint16_t)~1u; phy_hv(1, 769, 23, &v);                             /* sin SMBus forzado en el PHY */
    wr(R_CTRL_EXT, rd(R_CTRL_EXT) & ~0x800u);                               /* ni en el MAC */
    if (!phy_hv(0, 770, 17, &v)) { v |= 0x4000; phy_hv(1, 770, 17, &v); }    /* K1 de nuevo */
    if (!phy_hv(0, 779, 16, &v)) {                                          /* I218_ULP_CONFIG1: sin ULP, y aplicar */
        v &= (uint16_t)~(0x0004 | 0x0010 | 0x0100 | 0x0040 | 0x0020 | 0x0400 | 0x0800 | 0x1000);
        phy_hv(1, 779, 16, &v);
        v |= 1; phy_hv(1, 779, 16, &v);
    }
    wr(R_FEXTNVM7, rd(R_FEXTNVM7) & ~0x20u);
    swflag_put();
}

/* ---- SOMA_442_I219_TX: los bits de arranque de los PCH (e1000_initialize_hw_bits_ich8lan y e1000_init_hw_ich8lan) ---- */
static void bits_pch(void)
{
    wr(R_CTRL_EXT, rd(R_CTRL_EXT) | (1u << 22) | 0x00100000u);           /* bit 22 obligatorio; PHYPDEN */
    wr(R_TXDCTL0, rd(R_TXDCTL0) | (1u << 22));                              /* bit 22 obligatorio en las dos colas */
    wr(R_TXDCTL1, rd(R_TXDCTL1) | (1u << 22));
    wr(R_TARC0, rd(R_TARC0) | (1u << 23) | (1u << 24) | (1u << 26) | (1u << 27));
    uint32_t t1 = rd(R_TARC1);
    if (rd(R_TCTL) & (1u << 28)) t1 &= ~(1u << 28); else t1 |= 1u << 28;   /* segun TCTL.MULR */
    wr(R_TARC1, t1 | (1u << 24) | (1u << 26) | (1u << 30));
    wr(R_RFCTL, rd(R_RFCTL) | (1u << 6) | (1u << 7));                      /* sin el filtro NFS (corrompe descriptores) */
    wr(R_PBECCSTS, rd(R_PBECCSTS) | (1u << 16));                           /* ECC del buffer de paquetes (Lynx Point y despues) */
    wr(R_CTRL, rd(R_CTRL) | (1u << 19));                                    /* MEHE */
    uint32_t td = rd(R_TXDCTL0);                                            /* escribir los descriptores de uno en uno; prefetch 31 */
    td = (td & ~0x003F0000u) | 0x01010000u; td = (td & ~0x3Fu) | 0x1Fu;
    wr(R_TXDCTL0, td);
}
/* Si el firmware (el arranque por red de la UEFI, por ejemplo) dejo la DMA a medias, la transmision no arranca nunca: el
 * hardware lo dice en PCICFG_DESC_RING_STATUS. Se vacia como e1000_flush_desc_rings de Linux, con anillos propios. */
static void vacia_anillos(uintptr_t rp, uintptr_t tp, uintptr_t tb)
{
    wr(R_FEXTNVM11, rd(R_FEXTNVM11) | 0x00002000u);                        /* DISABLE_MULR_FIX */
    estado_anillo = pci_config_read32(pb, ps, pf_, PCI_DESC_RING) & 0xFFFFu;
    if (!(estado_anillo & 0x100u)) return;
    vaciado = 1;
    volatile struct txd *t = (volatile struct txd *)tp;
    for (int i = 0; i < NTX; i++) { t[i].addr = 0; t[i].len = 0; t[i].cmd = 0; t[i].status = 0; t[i].cso = 0; t[i].css = 0; t[i].special = 0; }
    wr(R_TDBAL, (uint32_t)tp); wr(R_TDBAH, (uint32_t)((uint64_t)tp >> 32)); wr(R_TDLEN, NTX * 16); wr(R_TDH, 0); wr(R_TDT, 0);
    wr(R_TCTL, rd(R_TCTL) | (1u << 1));
    t[0].addr = (uint64_t)tb; t[0].len = 512; t[0].cmd = 1u << 1;          /* una trama de relleno (IFCS) */
    __asm__ volatile ("mfence" ::: "memory");
    wr(R_TDT, 1); wait_ms(1);
    if (!(pci_config_read32(pb, ps, pf_, PCI_DESC_RING) & 0x100u)) return;
    vaciado = 2;                                                            /* el que se atasco era el de recepcion */
    wr(R_RDBAL, (uint32_t)rp); wr(R_RDBAH, (uint32_t)((uint64_t)rp >> 32)); wr(R_RDLEN, NRX * 16); wr(R_RDH, 0); wr(R_RDT, 0);
    uint32_t rc = rd(R_RCTL);
    wr(R_RCTL, rc & ~(1u << 1)); (void)rd(R_STATUS); wait_ms(1);
    uint32_t rxd = rd(R_RXDCTL0); rxd &= 0xFFFFC000u; rxd |= 0x1Fu | (1u << 8) | (1u << 24);
    wr(R_RXDCTL0, rxd);
    wr(R_RCTL, rc | (1u << 1)); (void)rd(R_STATUS); wait_ms(1);
    wr(R_RCTL, rc & ~(1u << 1));
}

/* ---- arranque ---- */
static uint16_t otro_id;                     /* SOMA_441_I219: un Ethernet Intel que no esta en la lista (para decirlo) */
static int find(uint8_t *b, uint8_t *s, uint8_t *f)
{
    otro_id = 0;
    for (int bus = 0; bus < 8; bus++)
        for (int sl = 0; sl < 32; sl++)
            for (int fn = 0; fn < 8; fn++) {
                uint16_t v = pci_vendor_id((uint8_t)bus, (uint8_t)sl, (uint8_t)fn);
                if (v == 0xFFFF) { if (fn == 0) break; continue; }
                if (v != 0x8086) continue;
                int p = 0; uint16_t id = pci_device_id((uint8_t)bus, (uint8_t)sl, (uint8_t)fn);
                if (!known(id, &p)) {
                    if (!otro_id && (pci_config_read32((uint8_t)bus, (uint8_t)sl, (uint8_t)fn, 8) >> 16) == 0x0200) otro_id = id;
                    continue;
                }
                *b = (uint8_t)bus; *s = (uint8_t)sl; *f = (uint8_t)fn; return 1;
            }
    return 0;
}

/* SOMA_443_I219_RESCATE: el reinicio, como e1000_reset_hw_ich8lan. Con con_phy (y si el firmware no lo bloquea: FWSM.RSPCIPHY)
 * tambien el PHY, a la vez: "asi se reinicia el interfaz entre el MAC y el PHY". Despues, el bit de Kumeran que Linux pone
 * siempre (KABGTXD.BGSQLBIAS) y los valores de fabrica que se conservan */
static void reinicia(int con_phy)
{
    wr(R_RCTL, 0); wr(R_TCTL, 1u << 3); (void)rd(R_STATUS); wait_ms(10);
    int sw = pch ? swflag_get() : 0;
    uint32_t c = rd(R_CTRL) | CTRL_RST;
    if (pch && con_phy && (rd(R_FWSM) & 0x40u)) c |= CTRL_PHY_RST;
    wr(R_CTRL, c);
    wait_ms(20);
    for (int i = 0; i < 100 && (rd(R_CTRL) & CTRL_RST); i++) wait_ms(1);
    if (pch && sw == 0) swflag_put();
    wr(R_IMC, 0xFFFFFFFFu); (void)rd(R_ICR);
    for (int i = 0; i < 100 && !(rd(R_EECD) & (1u << 9)); i++) wait_ms(1);   /* lectura automatica de la NVM */
    if (pch) for (int i = 0; i < 150 && !(rd(R_STATUS) & (1u << 9)); i++) wait_ms(1);   /* LAN_INIT_DONE */
    if (pch) {
        uint32_t st = rd(R_STATUS) & ~(1u << 9);
        wr(R_STATUS, st & ~(1u << 10));                                     /* y PHYRA (el PHY se reinicio), como get_cfg_done */
        if (c & CTRL_PHY_RST) wait_ms(10);
        wr(R_KABGTXD, rd(R_KABGTXD) | 0x00050000u);
    }
    ini_tctl = rd(R_TCTL); ini_txdctl = rd(R_TXDCTL0); ini_tarc0 = rd(R_TARC0); ini_gcr = rd(R_GCR); ini_pba = rd(R_PBA);
}
/* los anillos vacios: recepcion con todos los buffers para la tarjeta; transmision con todos los descriptores libres */
static void anillo_tx(void)
{
    for (int i = 0; i < NTX; i++) { tx[i].addr = (uint64_t)((uintptr_t)txbuf + (uintptr_t)i * BUFSZ); tx[i].status = 1; tx[i].cmd = 0; tx[i].len = 0;
                                    tx[i].cso = 0; tx[i].css = 0; tx[i].special = 0; }
    a_memoria(tx, NTX * 16);
    wr(R_TDBAL, (uint32_t)(uintptr_t)tx); wr(R_TDBAH, (uint32_t)((uint64_t)(uintptr_t)tx >> 32)); wr(R_TDLEN, NTX * 16);
    wr(R_TDH, 0); wr(R_TDT, 0); tx_next = 0; tx_sucio = 0;
}
static uint32_t tctl_valor(void)
{
    /* SOMA_443_I219_RESCATE: sobre el valor de fabrica (MULR, RRTHRESH y los reservados se quedan), como e1000e_configure_tx */
    uint32_t t = ini_tctl & ~(0x0FF0u | 0x003FF000u);
    return t | (1u << 1) | (1u << 3) | (1u << 24) | (0x0Fu << 4) | (0x3Fu << 12);   /* EN, PSP, RTLC, umbral, distancia */
}
static void programa(void)
{
    /* enlace: el PHY negocia solo */
    uint32_t c = rd(R_CTRL);
    c |= CTRL_SLU | CTRL_ASDE; c &= ~(CTRL_ILOS | CTRL_FRCSPD | CTRL_FRCDPX | CTRL_LANPHYPC_OVR | CTRL_LANPHYPC_VAL | CTRL_PHY_RST);
    wr(R_CTRL, c);
    for (int i = 0; i < 128; i++) wr(R_MTA + 4u * (uint32_t)i, 0);
    if (pch) {
        bits_pch();                                                         /* SOMA_442_I219_TX */
        wr(R_TXDCTL1, rd(R_TXDCTL0));                                       /* SOMA_443: las dos colas igual (Linux) */
        wr(R_GCR, (rd(R_GCR) & ~0x3Fu) | 0xFFFFFFC0u);                      /* con snoop (e1000e_set_pcie_no_snoop, como Linux) */
        wr(R_PBA, 26);                                                      /* 26 KiB para recibir, el resto para enviar */
    }
    for (int i = 0; i < NRX; i++) { rx[i].addr = (uint64_t)((uintptr_t)rxbuf + (uintptr_t)i * BUFSZ); rx[i].status = 0; rx[i].len = 0; rx[i].errors = 0; }
    a_memoria(rx, NRX * 16);
    wr(R_RDBAL, (uint32_t)(uintptr_t)rx); wr(R_RDBAH, (uint32_t)((uint64_t)(uintptr_t)rx >> 32)); wr(R_RDLEN, NRX * 16);
    wr(R_RDH, 0); wr(R_RDT, NRX - 1); rx_next = 0;
    anillo_tx();
    if (pch) {                                                              /* Sunrise Point y posteriores (como Linux) */
        wr(R_IOSFPC, rd(R_IOSFPC) | 0x00010000u);
        /* SOMA_442_I219_TX: la errata de SPT/KBL: 2 peticiones pendientes, no 3 (antes se ponian 3: al reves que Linux) */
        wr(R_TARC0, (rd(R_TARC0) & ~0x30000000u) | 0x20000000u);
        wr(R_CTRL_EXT, rd(R_CTRL_EXT) | (1u << 28));                        /* DRV_LOAD: el driver manda (el ME lo deja) */
    }
    wr(R_TIPG, 0x00602008u);
    wr(R_TCTL, pch ? tctl_valor() : (1u << 1) | (1u << 3) | (0x0Fu << 4) | (0x3Fu << 12));   /* SOMA_443: en los PCH, sin borrar lo de fabrica */
    wr(R_RCTL, (1u << 1) | (1u << 15) | (1u << 26));                        /* EN, difusion (BAM), quitar el CRC; buffers de 2 KiB */
    ltr_enlace = -1;
    if (msi_on) wr(0x000D0u, (1u << 7) | (1u << 4) | (1u << 6) | (1u << 2));   /* SOMA_575_RED_AVISA: tras un reinicio, otra vez */
}

static int e_init(void)
{
    if (ok) return 1;
    if (bootinfo_disabled("ethernet")) { why = "desactivada (soma.ethernet=off o modo seguro)"; return 0; }
    uint8_t b, s, f;
    if (!find(&b, &s, &f)) {
        static char w[96];                                                   /* SOMA_441_I219: "hay una 8086:XXXX que no conoce" */
        if (!otro_id) { why = "no hay tarjeta Intel e1000/e1000e"; return 0; }
        static const char H[] = "0123456789ABCDEF", T[] = "hay un Ethernet Intel 8086:";
        int k = 0; for (; T[k]; k++) w[k] = T[k];
        for (int sh = 12; sh >= 0; sh -= 4) w[k++] = H[(otro_id >> sh) & 15];
        static const char T2[] = " que este driver aun no conoce (mandalo en el informe)";
        for (int j = 0; T2[j]; j++) w[k++] = T2[j];
        w[k] = 0; why = w; return 0;
    }
    dev_id = pci_device_id(b, s, f);
    known(dev_id, &pch);
    pb = b; ps = s; pf_ = f;
    uint32_t lo = pci_config_read32(b, s, f, 0x10);
    if (lo & 1) { why = "BAR0 no es de memoria"; return 0; }
    uint64_t bar = lo & ~0xFULL;
    if (((lo >> 1) & 3) == 2) bar |= (uint64_t)pci_config_read32(b, s, f, 0x14) << 32;
    pci_config_write32(b, s, f, 0x04, pci_config_read32(b, s, f, 0x04) | 0x6);   /* memoria + bus master */
    uint64_t va = mmio_pon(bar, 0x20000);                                       /* SOMA_1640: fuera de la zona de los programas (su interrupcion lee registros) */
    if (!va) { why = "no se pudo proyectar el MMIO"; return 0; }
    mm = (volatile uint8_t *)(uintptr_t)va;
    if (rd(R_STATUS) == 0xFFFFFFFFu) { why = "la tarjeta no responde (registros a FF)"; return 0; }
    phy_addr = pch ? 2 : 1;
    wr(R_IMC, 0xFFFFFFFFu);
    if (pch) disable_ulp();
    /* memoria de los anillos (antes del reinicio: si el firmware dejo la DMA a medias, se vacia con ellos) */
    uintptr_t rp = pmm_alloc_frame(), tp = pmm_alloc_frame();
    uintptr_t rb = pmm_alloc_contig(NRX * BUFSZ / 4096), tb = pmm_alloc_contig(NTX * BUFSZ / 4096);
    if (!rp || !tp || !rb || !tb) { why = "sin memoria para los anillos"; return 0; }
    rx = (volatile struct rxd *)rp; tx = (volatile struct txd *)tp; rxbuf = (uint8_t *)rb; txbuf = (uint8_t *)tb;
    if (pch) vacia_anillos(rp, tp, tb);
    reinicia(0);
    /* MAC de la NVM (la deja el hardware en RAL0/RAH0) */
    uint32_t ral = rd(R_RAL0), rah = rd(R_RAH0);
    for (int i = 0; i < 4; i++) mac[i] = (uint8_t)(ral >> (8 * i));
    mac[4] = (uint8_t)rah; mac[5] = (uint8_t)(rah >> 8);
    if (!(rah & (1u << 31)) || (!ral && !(rah & 0xFFFF))) { why = "sin direccion MAC en la NVM"; return 0; }
    programa();
    ok = 1; why = "operativa";
    return 1;
}

/* SOMA_443_I219_RESCATE: la latencia que se pide a la plataforma (LTR), como e1000_platform_pm_pch_lpt: con enlace, lo que tarda
 * en llenarse el buffer de recepcion a esa velocidad (sin pasar del maximo de la plataforma); sin enlace, nada */
static uint32_t ltr_de(uint32_t mbit)
{
    uint64_t rxa = rd(R_PBA) & 0xFFFFu; if (!rxa) rxa = 26;
    uint64_t ns = rxa * 1024u > 2u * 1522u ? (rxa * 1024u - 2u * 1522u) * 8u * 1000u / (mbit ? mbit : 1000u) : 0;
    uint32_t esc = 0; while (ns > 0x3FFu && esc < 5) { ns = (ns + 31) / 32; esc++; }
    if (ns > 0x3FFu) ns = 0x3FFu;
    uint32_t enc = esc << 10 | (uint32_t)ns;
    uint32_t mx = pci_config_read32(pb, ps, pf_, PCI_LTR_MAX), m1 = mx & 0x1FFFu, m2 = (mx >> 16) & 0x1FFFu, me = m1 > m2 ? m1 : m2;
    uint64_t d = (uint64_t)(enc & 0x3FFu) << (5 * ((enc >> 10) & 7)), dm = (uint64_t)(me & 0x3FFu) << (5 * ((me >> 10) & 7));
    if (d > dm) enc = me;
    return enc;
}
static void pon_ltr(int enlace)
{
    uint32_t v = 1u << 30;                                                  /* SEND */
    if (enlace) { uint32_t sp = (rd(R_STATUS) >> 6) & 3, enc = ltr_de(sp == 0 ? 10 : sp == 1 ? 100 : 1000);
                  v |= (1u << 31) | (1u << 15) | enc | (enc << 16); }   /* snoop y no snoop, con la misma latencia */
    wr(R_LTRV, v); ltr_valor = v;
}

static int e_link(void)
{
    if (!ok) return 0;
    int l = (rd(R_STATUS) & 2u) ? 1 : 0;
    if (pch && l != ltr_enlace) { ltr_enlace = l; pon_ltr(l); }           /* SOMA_443_I219_RESCATE */
    return l;
}
static const uint8_t *e_mac(void) { return mac; }

/* ---- SOMA_443_I219_RESCATE: la transmision que no avanza ---- */
static void dice_tx(const char *que)
{
    kprint("e1000e: "); kprint(que); kprint(": TDH "); kprint_dec(rd(R_TDH)); kprint(" TDT "); kprint_dec(rd(R_TDT));
    kprint(" TCTL "); kprint_hex32(rd(R_TCTL)); kprint(" TXDCTL "); kprint_hex32(rd(R_TXDCTL0)); kprint(" TARC0 "); kprint_hex32(rd(R_TARC0));
    kprint(" STATUS "); kprint_hex32(rd(R_STATUS)); kprint(" GCR "); kprint_hex32(rd(R_GCR)); kprint(" PBA "); kprint_hex32(rd(R_PBA));
    kprint(" FIFO "); kprint_hex32(rd(R_TDFH)); kprint("/"); kprint_hex32(rd(R_TDFT)); kprint(" "); kprint_hex32(rd(R_TDFHS)); kprint("/"); kprint_hex32(rd(R_TDFTS));
    kprint(" desc "); kprint_hex32((uint32_t)tx[tx_sucio].addr); kprint(" "); kprint_dec(tx[tx_sucio].len); kprint(" "); kprint_hex16((uint16_t)(tx[tx_sucio].cmd << 8 | tx[tx_sucio].status));
    kprint("\n");
}
/* los descriptores ya enviados (DD) dejan de estar en vuelo; 1 si el mas antiguo lleva mas de 200 ms sin salir con el enlace arriba
 * (sin enlace la tarjeta puede guardarlos: eso no es un atasco) */
static int tx_atascada(void)
{
    while (tx_sucio != tx_next) {
        a_memoria(&tx[tx_sucio], 16);
        if (!(tx[tx_sucio].status & 1)) break;
        tx_sucio = (tx_sucio + 1) % NTX;
    }
    uint32_t ahora = (uint32_t)timer_get_uptime_ms();
    if (!(rd(R_STATUS) & 2u)) { t_enlace = ahora; return 0; }
    if (tx_sucio == tx_next) return 0;
    uint32_t desde = t_tx[tx_sucio];
    if ((int32_t)(t_enlace - desde) > 0) desde = t_enlace;
    return ahora - desde > 200;
}
/* primero se vuelve a montar la transmision (anillo, colas, TCTL); si tampoco, el reinicio completo de MAC y PHY a la vez (el enlace
 * se negocia otra vez: unos segundos). Lo que se ve, en dmesg; despues de eso solo se cuenta */
static void rescata(void)
{
    if (fase_rescate >= 2) { if (!sin_salida_dicho) { sin_salida_dicho = 1; dice_tx("la transmision sigue sin avanzar tras los dos rescates"); } return; }
    fase_rescate++; rescates++;
    if (fase_rescate == 1) {
        if (!tx_atasco_dicho) { tx_atasco_dicho = 1; dice_tx("la transmision no avanza"); }
        wr(R_TCTL, rd(R_TCTL) & ~(1u << 1)); (void)rd(R_STATUS); wait_ms(2);
        anillo_tx();
        if (pch) { bits_pch(); wr(R_TXDCTL1, rd(R_TXDCTL0)); wr(R_TARC0, (rd(R_TARC0) & ~0x30000000u) | 0x20000000u); }
        wr(R_TCTL, pch ? tctl_valor() : (1u << 1) | (1u << 3) | (0x0Fu << 4) | (0x3Fu << 12));
        kprint("e1000e: rescate 1: la transmision montada de nuevo\n");
        return;
    }
    dice_tx("rescate 1 sin efecto");
    reiniciando = 1;
    reinicia(1); programa();
    reiniciando = 0;
    kprint("e1000e: rescate 2: reinicio completo del MAC y el PHY (el enlace vuelve en unos segundos)\n");
}
static int e_send(const void *frame, uint16_t len)
{
    if (!ok || len > BUFSZ) return -1;
    while (__sync_lock_test_and_set(&tx_lock, 1)) __asm__ volatile ("pause");
    uint64_t t = timer_get_uptime_ms() + 50;
    for (;;) {
        int atasco = tx_atascada();
        if (atasco) { rescata(); if (fase_rescate < 2 || !sin_salida_dicho) continue; }
        if ((tx_next + 1) % NTX != tx_sucio) break;                         /* queda un hueco (uno siempre libre: TDT nunca alcanza a TDH) */
        /* SOMA_1609_SIN_CABLE: llena y sin enlace no se va a vaciar: esperar aqui era dar vueltas 50 ms sin soltar el procesador en cada
         * trama (en el T480s sin cable, el escritorio y los juegos parados 50-60 ms varias veces por segundo mientras algo pedia red) */
        if (!(rd(R_STATUS) & 2u)) { st_txerr++; __sync_lock_release(&tx_lock); return -1; }
        if (timer_get_uptime_ms() > t) { st_txerr++; __sync_lock_release(&tx_lock); return -1; }
        __asm__ volatile ("pause");
    }
    uint32_t i = tx_next;
    uint8_t *d = txbuf + (uintptr_t)i * BUFSZ; const uint8_t *s = (const uint8_t *)frame;
    for (uint16_t k = 0; k < len; k++) d[k] = s[k];
    uint16_t n = len;
    while (n < 60) d[n++] = 0;                                              /* trama minima */
    tx[i].len = n; tx[i].cso = 0; tx[i].css = 0; tx[i].special = 0; tx[i].status = 0;
    tx[i].cmd = (1u << 0) | (1u << 1) | (1u << 3);                          /* EOP, IFCS (CRC), RS (avisar al terminar) */
    a_memoria(d, n); a_memoria(&tx[i], 16);                                 /* SOMA_443_I219_RESCATE */
    t_tx[i] = (uint32_t)timer_get_uptime_ms();
    tx_next = (i + 1) % NTX;
    wr(R_TDT, tx_next);
    st_tx++; st_txb += n;
    __sync_lock_release(&tx_lock);
    return 0;
}
static int e_poll(void *out, uint16_t max, uint16_t *len_out)
{
    if (!ok || reiniciando) return 0;                                       /* SOMA_443_I219_RESCATE */
    for (int guard = 0; guard < NRX; guard++) {
        uint32_t i = rx_next;
        if (!(rx[i].status & 1)) return 0;                                  /* DD: nada nuevo */
        __asm__ volatile ("lfence" ::: "memory");
        uint16_t l = rx[i].len; uint8_t stv = rx[i].status, er = rx[i].errors;
        int good = (stv & 2) && !er && l >= 14;                             /* EOP y sin errores */
        if (good) {
            if (l > max) l = max;
            const uint8_t *s = rxbuf + (uintptr_t)i * BUFSZ; uint8_t *d = (uint8_t *)out;
            for (uint16_t k = 0; k < l; k++) d[k] = s[k];
            *len_out = l; st_rx++; st_rxb += l;
        } else st_rxerr++;
        rx[i].status = 0;
        __asm__ volatile ("mfence" ::: "memory");
        wr(R_RDT, i);                                                       /* el descriptor vuelve al hardware */
        rx_next = (i + 1) % NRX;
        if (good) return 1;
    }
    return 0;
}
static void e_stats(uint32_t *t, uint32_t *r, uint64_t *tb, uint64_t *rb) { if (t) *t = st_tx; if (r) *r = st_rx; if (tb) *tb = st_txb; if (rb) *rb = st_rxb; }

/* SOMA_575_RED_AVISA: la tarjeta avisa con MSI al recibir (RXT0, RXDMT0, RXO) y al cambiar el enlace (LSC). Con MSI hay que leer
 * ICR en cada interrupcion (la lectura borra las causas): si no, no vuelve a avisar. */
static void e_irq_confirma(void) { if (mm) (void)rd(R_ICR); }
static int e_irq_on(uint8_t vector)
{
    if (!ok) return 0;
    if (pci_msi_pon(pb, ps, pf_, vector, 1) != 1) return 0;
    netif_irq_confirma_pon(e_irq_confirma); msi_on = 1;
    (void)rd(R_ICR);
    wr(0x000D0u, (1u << 7) | (1u << 4) | (1u << 6) | (1u << 2));        /* IMS */
    kprint("e1000e: avisa por interrupcion (MSI)\n");
    return 1;
}
const struct netif_ops netif_e1000e = { "eth0", "Ethernet Intel (cable)", e_init, e_send, e_poll, e_mac, e_link, e_stats, e_irq_on };

void e1000e_info(void)
{
    kprint("eth0 (Ethernet Intel): ");
    if (!ok) { kprint(why); kprint("\n"); return; }
    uint32_t stv = rd(R_STATUS);
    kprint(pch ? "I217/I218/I219 del chipset" : "e1000/82574"); kprint(" (8086:"); kprint_hex16(dev_id); kprint(")");
    kprint(" | enlace ");
    if (stv & 2) {
        uint32_t sp = (stv >> 6) & 3;
        kprint(sp == 0 ? "10" : sp == 1 ? "100" : "1000"); kprint(" Mbit/s "); kprint(stv & 1 ? "duplex" : "semiduplex");
    } else kprint("ABAJO (sin cable o sin negociar)");
    kprint("\n  enviadas "); kprint_dec(st_tx); kprint(" (errores "); kprint_dec(st_txerr); kprint("), recibidas "); kprint_dec(st_rx);
    kprint(" (descartadas "); kprint_dec(st_rxerr); kprint(")");
    if (pch) { kprint(" | ULP: "); kprint(ulp_how == 1 ? "lo quito el ME" : ulp_how == 2 ? "quitado sin ME" : ulp_how == 3 ? "FALLO al quitarlo" : "no"); }
    uint16_t bmcr = 0, bmsr = 0, id1 = 0, id2 = 0;
    int r = phy_read(0, &bmcr) | phy_read(1, &bmsr) | phy_read(2, &id1) | phy_read(3, &id2);
    kprint("\n  PHY: ");
    if (r) kprint("no responde");
    else { kprint("id "); kprint_hex16(id1); kprint(":"); kprint_hex16(id2); kprint(" BMCR "); kprint_hex16(bmcr); kprint(" BMSR "); kprint_hex16(bmsr);
           kprint(bmsr & 0x20 ? " (negociacion hecha)" : " (negociando o sin cable)"); }
    kprint("\n  CTRL "); kprint_hex32(rd(R_CTRL)); kprint(" STATUS "); kprint_hex32(stv); kprint(" FWSM "); kprint_hex32(rd(R_FWSM)); kprint("\n");
    /* SOMA_442_I219_TX: la transmision por dentro (si no avanza, TDH se queda quieto) */
    kprint("  TX: TDH "); kprint_dec(rd(R_TDH)); kprint(" TDT "); kprint_dec(rd(R_TDT)); kprint(" TCTL "); kprint_hex32(rd(R_TCTL));
    if (pch) { kprint(" TXDCTL "); kprint_hex32(rd(R_TXDCTL0)); kprint(" TARC0 "); kprint_hex32(rd(R_TARC0)); kprint(" CTRL_EXT "); kprint_hex32(rd(R_CTRL_EXT));
               kprint(" | anillos "); kprint(vaciado == 2 ? "vaciados (transmision y recepcion)" : vaciado ? "vaciados (transmision)" : "bien"); }
    kprint("\n");
    if (pch) {                                                              /* SOMA_443_I219_RESCATE */
        kprint("  TX2: GCR "); kprint_hex32(rd(R_GCR)); kprint(" PBA "); kprint_hex32(rd(R_PBA)); kprint(" LTR "); kprint_hex32(ltr_valor);
        kprint(" FIFO "); kprint_hex32(rd(R_TDFH)); kprint("/"); kprint_hex32(rd(R_TDFT)); kprint(" | de fabrica TCTL "); kprint_hex32(ini_tctl);
        kprint(" TXDCTL "); kprint_hex32(ini_txdctl); kprint(" TARC0 "); kprint_hex32(ini_tarc0); kprint(" GCR "); kprint_hex32(ini_gcr); kprint(" PBA "); kprint_hex32(ini_pba);
        kprint("\n  rescates de la transmision: "); kprint_dec(rescates);
        kprint(fase_rescate == 0 ? " (no han hecho falta)" : sin_salida_dicho ? " (ninguno funciono)" : tx_sucio == tx_next ? " (funciono)" : " (probando)");
        kprint(" | en vuelo "); kprint_dec((tx_next + NTX - tx_sucio) % NTX); kprint("\n");
    }
}
