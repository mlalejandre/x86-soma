/* SOMA_1603_VIRTIO_GPU: transporte virtio moderno (1.x) por PCI.
 *
 * El dispositivo dice en sus capacidades PCI (las del fabricante, 0x09) en que BAR y a que altura estan sus registros comunes y los de
 * aviso. Se negocia solo VIRTIO_F_VERSION_1, las colas son de anillo partido y no se usan interrupciones: quien envia espera a que el
 * dispositivo devuelva lo enviado (son ordenes cortas a un dispositivo de la maquina virtual). Al dispositivo se le dan direcciones
 * fisicas: valen las de los punteros para la imagen del nucleo y para la memoria de pmm (proyectadas en su sitio), no para kmalloc. */
#include "virtio_pci.h"
#include "pci.h"
#include "acpi_sys.h"
#include "pmm.h"
#include "idt.h"

enum { C_DF_SEL = 0x00, C_DF = 0x04, C_GF_SEL = 0x08, C_GF = 0x0C, C_NQ = 0x12, C_ESTADO = 0x14, C_Q_SEL = 0x16, C_Q_N = 0x18, C_Q_MSIX = 0x1A,
       C_Q_ON = 0x1C, C_Q_AVISO = 0x1E, C_Q_DESC = 0x20, C_Q_DISP = 0x28, C_Q_USADO = 0x30 };
static uint8_t  r8(volatile uint8_t *b, uint32_t o) { return b[o]; }
static uint16_t r16(volatile uint8_t *b, uint32_t o) { return *(volatile uint16_t *)(b + o); }
static uint32_t r32(volatile uint8_t *b, uint32_t o) { return *(volatile uint32_t *)(b + o); }
static void w8(volatile uint8_t *b, uint32_t o, uint8_t v) { b[o] = v; }
static void w16(volatile uint8_t *b, uint32_t o, uint16_t v) { *(volatile uint16_t *)(b + o) = v; }
static void w32(volatile uint8_t *b, uint32_t o, uint32_t v) { *(volatile uint32_t *)(b + o) = v; }
static void w64(volatile uint8_t *b, uint32_t o, uint64_t v) { w32(b, o, (uint32_t)v); w32(b, o + 4, (uint32_t)(v >> 32)); }
static uint8_t cfg8(const struct vp_disp *d, uint32_t o) { return (uint8_t)(pci_config_read32(d->b, d->s, d->f, (uint8_t)(o & ~3u)) >> ((o & 3u) * 8u)); }

static volatile uint8_t *bar_en(const struct vp_disp *d, uint32_t bar, uint32_t despl, uint32_t largo)
{
    if (bar > 5) return 0;
    uint32_t lo = pci_config_read32(d->b, d->s, d->f, (uint8_t)(0x10 + 4 * bar));
    if (lo & 1u) return 0;                                            /* de E/S: no es el transporte moderno que se usa aqui */
    uint64_t base = lo & ~0xFull;
    if (((lo >> 1) & 3u) == 2u && bar < 5) base |= (uint64_t)pci_config_read32(d->b, d->s, d->f, (uint8_t)(0x14 + 4 * bar)) << 32;
    if (!base) return 0;
    return (volatile uint8_t *)acpi_sys_map_mmio(base + despl, largo ? largo : 4096u);
}

int vp_busca(uint16_t id, struct vp_disp *d)
{
    d->comun = d->aviso = 0; d->aviso_mult = 0; d->por_que = "no hay dispositivo";
    for (int bus = 0; bus < 8; bus++) for (int sl = 0; sl < 32; sl++) for (int fn = 0; fn < 8; fn++) {
        uint16_t v = pci_vendor_id((uint8_t)bus, (uint8_t)sl, (uint8_t)fn);
        if (v == 0xFFFF) { if (fn == 0) break; continue; }
        if (v != 0x1AF4 || pci_device_id((uint8_t)bus, (uint8_t)sl, (uint8_t)fn) != id) continue;
        d->b = (uint8_t)bus; d->s = (uint8_t)sl; d->f = (uint8_t)fn;
        if (!((pci_config_read32(d->b, d->s, d->f, 0x04) >> 16) & 0x10u)) { d->por_que = "sin lista de capacidades"; return -1; }
        pci_config_write32(d->b, d->s, d->f, 0x04, (pci_config_read32(d->b, d->s, d->f, 0x04) & 0xFFFFu) | 0x406u);   /* memoria, DMA, sin INTx */
        uint8_t p = cfg8(d, 0x34) & 0xFCu;
        for (int k = 0; p && k < 48; k++, p = cfg8(d, p + 1u) & 0xFCu) {
            if (cfg8(d, p) != 0x09) continue;
            const uint8_t tipo = cfg8(d, p + 3u), bar = cfg8(d, p + 4u);
            const uint32_t despl = pci_config_read32(d->b, d->s, d->f, (uint8_t)(p + 8u)), largo = pci_config_read32(d->b, d->s, d->f, (uint8_t)(p + 12u));
            if (tipo == 1 && !d->comun) d->comun = bar_en(d, bar, despl, largo);
            if (tipo == 2 && !d->aviso) { d->aviso = bar_en(d, bar, despl, largo); d->aviso_mult = pci_config_read32(d->b, d->s, d->f, (uint8_t)(p + 16u)); }
        }
        if (!d->comun || !d->aviso) { d->por_que = "sin registros modernos a mano"; return -1; }
        d->por_que = 0;
        return 0;
    }
    return 1;                                                         /* no hay tal dispositivo */
}

int vp_arranca(struct vp_disp *d)
{
    w8(d->comun, C_ESTADO, 0);
    for (int i = 0; i < 1000 && r8(d->comun, C_ESTADO); i++) __asm__ volatile ("pause");
    w8(d->comun, C_ESTADO, 1); w8(d->comun, C_ESTADO, 1 | 2);          /* visto, y hay controlador */
    w32(d->comun, C_DF_SEL, 1);
    if (!(r32(d->comun, C_DF) & 1u)) { d->por_que = "no es virtio 1.x"; w8(d->comun, C_ESTADO, 0x80); return -1; }
    w32(d->comun, C_GF_SEL, 0); w32(d->comun, C_GF, 0);
    w32(d->comun, C_GF_SEL, 1); w32(d->comun, C_GF, 1);                /* solo VIRTIO_F_VERSION_1 (bit 32) */
    w8(d->comun, C_ESTADO, 1 | 2 | 8);
    if (!(r8(d->comun, C_ESTADO) & 8u)) { d->por_que = "no acepta lo negociado"; w8(d->comun, C_ESTADO, 0x80); return -1; }
    return 0;
}

int vp_cola_pon(struct vp_disp *d, uint16_t indice, struct vp_cola *q)
{
    if (indice >= r16(d->comun, C_NQ)) { d->por_que = "no tiene esa cola"; return -1; }
    w16(d->comun, C_Q_SEL, indice);
    uint16_t n = r16(d->comun, C_Q_N);
    if (n > 64) n = 64;
    if (n < 4 || (n & (n - 1))) { d->por_que = "tamano de cola raro"; return -1; }
    w16(d->comun, C_Q_N, n);
    /* una pagina fisica (las de pmm estan proyectadas en su sitio; el monton del nucleo no): 16n de descriptores, el anillo de
     * disponibles a continuacion y el de usados en la segunda mitad. Con n <= 64 cabe de sobra */
    uint8_t *m = (uint8_t *)pmm_alloc_frame();
    if (!m) { d->por_que = "sin memoria"; return -1; }
    for (uint32_t i = 0; i < 4096u; i++) m[i] = 0;
    q->desc = (volatile struct vp_desc *)m;
    q->disp = (volatile uint16_t *)(m + 16u * n);
    q->usado = (volatile uint16_t *)(m + 2048u);
    q->n = n; q->indice = indice; q->puestos = 0; q->ncab = 0;
    q->disp[0] = 1;                                                   /* sin interrupciones */
    w16(d->comun, C_Q_MSIX, 0xFFFF);
    w64(d->comun, C_Q_DESC, (uint64_t)(uintptr_t)q->desc); w64(d->comun, C_Q_DISP, (uint64_t)(uintptr_t)q->disp); w64(d->comun, C_Q_USADO, (uint64_t)(uintptr_t)q->usado);
    q->aviso = (volatile uint16_t *)(d->aviso + (uint32_t)r16(d->comun, C_Q_AVISO) * d->aviso_mult);
    w16(d->comun, C_Q_ON, 1);
    return 0;
}
void vp_listo(struct vp_disp *d) { w8(d->comun, C_ESTADO, 1 | 2 | 4 | 8); }

void vp_lote(struct vp_cola *q) { q->puestos = 0; q->ncab = 0; }
int vp_pon(struct vp_cola *q, const struct vp_trozo *t, int lee, int escribe)
{
    const int k = lee + escribe;
    if (k <= 0 || q->puestos + k > q->n || q->ncab >= 64u) return -1;
    q->cab[q->ncab++] = q->puestos;
    for (int i = 0; i < k; i++) {
        volatile struct vp_desc *e = &q->desc[q->puestos];
        e->dir = (uint64_t)(uintptr_t)t[i].p; e->largo = t[i].n; e->flags = (uint16_t)((i >= lee ? 2u : 0u) | (i + 1 < k ? 1u : 0u)); e->sig = (uint16_t)(q->puestos + 1u);
        q->puestos++;
    }
    return 0;
}
int vp_envia(struct vp_cola *q, uint32_t espera_ms)
{
    if (!q->ncab) return 0;
    const uint16_t antes = q->disp[1], quiero = (uint16_t)(q->usado[1] + q->ncab);
    for (uint32_t i = 0; i < q->ncab; i++) q->disp[2u + ((antes + i) & (q->n - 1u))] = q->cab[i];
    __atomic_store_n(&q->disp[1], (uint16_t)(antes + q->ncab), __ATOMIC_SEQ_CST);
    *q->aviso = q->indice;
    const uint64_t t0 = timer_get_uptime_ms();
    for (uint32_t i = 0; __atomic_load_n(&q->usado[1], __ATOMIC_SEQ_CST) != quiero; i++) {
        __asm__ volatile ("pause");
        if (((i & 1023u) == 1023u && timer_get_uptime_ms() - t0 > espera_ms) || i > 400000000u) return -2;   /* el tope de vueltas, por si el reloj no corre */
    }
    q->ncab = 0; q->puestos = 0;
    return 0;
}
