/* ---------------------------------------------------------------- SOMA_589_BLUETOOTH: adaptador Bluetooth por USB -------------------------------
 * El Intel 8265 del T480s (8087:0a2b) y cualquier adaptador estandar (clase E0/01/01). Solo transporte: las ordenes HCI van por el
 * extremo de control (peticion de clase 0x20/0), los eventos llegan por el de interrupcion y los datos ACL por el par bulk. Con el
 * Intel en modo cargador, las ordenes Secure Send (0xFC09) van por bulk y sus respuestas vuelven por bulk COMO EVENTOS, sin cabecera
 * ACL (btusb_recv_bulk_intel de Linux). SOMA_592: antes se esperaban dentro de un ACL con el manejador 0xFC1E y en el T480s de
 * verdad no se entendian: bt_usb_cargador(1) lo dice mientras dura la carga. Todo lo demas (cargar el firmware, la pila)
 * lo hace el proceso aislado btsvc a traves de src/core/bt.c.
 * Cada TRB de entrada es de un paquete (wMaxPacketSize): eventos y ACL se recomponen aqui con su cabecera, porque un dispositivo no
 * tiene por que mandar un paquete corto al final de uno que mida justo un multiplo del tamano de paquete. */
#include "bt_usb.h"
#define XBT_NI    8                                        /* TRB en cola en cada extremo de entrada */
#define XBT_PAGES 8                                        /* anillos (3), control, entradas de interrupcion, entradas bulk, salida */
#define XBT_Q     32
static struct {
    volatile int ready, busy;
    int dev; uint8_t slot, iface, int_dci, in_dci, out_dci, int_addr, in_addr, out_addr; uint16_t int_mps, blk_mps, vid, pid;
    struct xhci_ring rint, rin, rout;
    uint8_t *mem, *ctl, *ib, *bb, *ob;                     /* ib: XBT_NI x int_mps; bb: XBT_NI x blk_mps (cada uno en su pagina) */
    int inext, bnext;
    struct xhci_trb q[XBT_Q]; volatile int qn;             /* finalizaciones de sus extremos (las aparta ev_pump) */
    uint8_t ev[260]; uint32_t evn;                         /* evento a medio recomponer */
    uint8_t acl[BT_USB_PKT]; uint32_t acln;                /* ACL a medio recomponer */
    uint8_t bev[260]; uint32_t bevn; volatile int cargador; /* SOMA_592: eventos por bulk (Intel en modo cargador) */
    uint8_t outq[8][BT_USB_PKT]; uint16_t outl[8]; uint8_t outt[8]; int oh, on;   /* paquetes ya recompuestos, por entregar */
    volatile uint32_t gen;
    uint32_t tx, rx, err, stalls;
    /* SOMA_593_BLUETOOTH_DIAG: lo que se ve en el USB, para bluetooth diag */
    uint8_t speed, int_iv; int8_t out_cc; uint32_t out_res, out_n, int_trb, blk_trb, int_bytes, blk_bytes, int_mal, blk_mal;
    uint8_t ult[6][20]; uint8_t ult_n[6], ult_src[6]; int ult_i;
    volatile int quieto; int int_caido, blk_caido; uint8_t puerto; uint32_t route, psc0, psc1;   /* SOMA_596: silencio mientras el adaptador rearranca */
    uint8_t int_cc[4], blk_cc[4]; uint32_t int_cct[4], blk_cct[4];   /* SOMA_595: codigos xHCI de los ultimos fallos y cuando (ms) */
    const char *why;
} xb = { .why = "no hay ningun adaptador Bluetooth USB" };
static inline uint64_t xb_phys(const void *p) { return XHCI_BUS((const uint8_t *)p); }

static int bt_event(const struct xhci_trb *t)
{
    if (!xb.ready || (int)(t->d3 >> 24) != xb.slot) return 0;
    int dci = (int)((t->d3 >> 16) & 0x1F);
    if (dci != xb.int_dci && dci != xb.in_dci && dci != xb.out_dci) return 0;
    if (xb.qn < XBT_Q) xb.q[xb.qn++] = *t; else xb.err++;
    return 1;
}
static int xb_toma(uint8_t dci, struct xhci_trb *ev)
{
    ev_pump();
    unsigned long fl = irq_save();
    for (int i = 0; i < xb.qn; i++) {
        if ((int)((xb.q[i].d3 >> 16) & 0x1F) != dci) continue;
        *ev = xb.q[i];
        for (int j = i + 1; j < xb.qn; j++) xb.q[j - 1] = xb.q[j];
        xb.qn--;
        irq_restore(fl);
        return 1;
    }
    irq_restore(fl);
    return 0;
}
static int xb_ctrl(uint8_t rt, uint8_t req, uint16_t val, uint16_t idx, uint16_t len)   /* datos en xb.ctl */
{
    uint64_t last = 0; struct xhci_trb ev; struct xhci_ring *r = &ep0r[xb.dev]; uint64_t base = pgp(PG_DEV0 + 2 * xb.dev + 1);
    if (rt & 0x80) xhci_ctrl_in(r, base, rt, req, val, idx, len, xb_phys(xb.ctl), &last);
    else if (!len) xhci_ctrl_nodata(r, base, rt, req, val, idx, &last);
    else {
        uint32_t d0 = (uint32_t)rt | ((uint32_t)req << 8) | ((uint32_t)val << 16), d1 = (uint32_t)idx | ((uint32_t)len << 16);
        xhci_ring_push(r, base, d0, d1, 8, TRB_TYPE(TRB_SETUP) | (1u << 6) | (2u << 16));
        xhci_ring_push(r, base, (uint32_t)xb_phys(xb.ctl), (uint32_t)(xb_phys(xb.ctl) >> 32), len, TRB_TYPE(TRB_DATA));
        last = xhci_ring_push(r, base, 0, 0, 0, TRB_TYPE(TRB_STATUS) | (1u << 5) | (1u << 16));
    }
    XHCI_MB();
    wr32(db, 4u * xb.slot, 1);
    if (wait_event(TRB_EV_TRANSFER, last, xb.slot, 1, &ev, 1500) != 0) return E_TIMEOUT;
    uint8_t cc = (uint8_t)(ev.d2 >> 24);
    if (cc == 1 || cc == 13) return 0;
    xb.stalls++;
    command(0, 0, TRB_TYPE(TRB_RESET_EP) | (1u << 16) | ((uint32_t)xb.slot << 24), &ev);
    uint64_t deq = base + (uint64_t)r->enq * 16u + (r->cycle ? 1u : 0u);
    command((uint32_t)deq, (uint32_t)(deq >> 32), TRB_TYPE(TRB_SET_TR_DEQ) | (1u << 16) | ((uint32_t)xb.slot << 24), &ev);
    return E_XFER;
}
static void cfg_anade_ep(uint8_t *ctx, uint8_t dci, uint8_t tipo, uint16_t mps, uint8_t interval, uint64_t ring_phys)
{
    uint32_t cs = csz == 64 ? 64u : 32u;
    uint32_t *icc = (uint32_t *)ctx, *slot = (uint32_t *)(ctx + cs);
    icc[1] |= 1u << dci;
    if (((slot[0] >> 27) & 0x1Fu) < dci) slot[0] = (slot[0] & 0x07FFFFFFu) | ((uint32_t)dci << 27);
    uint32_t *ep = (uint32_t *)(ctx + (uint32_t)(dci + 1) * cs);
    ep[0] = (uint32_t)interval << 16;
    ep[1] = (3u << 1) | ((uint32_t)tipo << 3) | ((uint32_t)mps << 16);
    ep[2] = (uint32_t)ring_phys | 1u; ep[3] = (uint32_t)(ring_phys >> 32);
    ep[4] = (uint32_t)mps | ((uint32_t)(tipo == 7 ? mps : 0) << 16);
}
static void xb_cola_int(int i) { xhci_ring_push(&xb.rint, xb_phys(xb.mem), (uint32_t)xb_phys(xb.ib + i * xb.int_mps), (uint32_t)(xb_phys(xb.ib + i * xb.int_mps) >> 32), xb.int_mps, TRB_TYPE(TRB_NORMAL) | (1u << 2) | (1u << 5)); }
static void xb_cola_blk(int i) { xhci_ring_push(&xb.rin, xb_phys(xb.mem + 4096), (uint32_t)xb_phys(xb.bb + i * xb.blk_mps), (uint32_t)(xb_phys(xb.bb + i * xb.blk_mps) >> 32), xb.blk_mps, TRB_TYPE(TRB_NORMAL) | (1u << 2) | (1u << 5)); }

static void xb_stop(void) { xb.quieto = 0; xb.cargador = 0; xb.bevn = 0; xb.ready = 0; while (xb.busy) thread_sleep(1); xb.qn = 0; xb.on = 0; xb.evn = xb.acln = 0; xb.gen++; }
static int xb_start(const struct xhci_info *o)
{
    xb.ready = 0; xb.why = "no hay ningun adaptador Bluetooth USB"; xb.qn = 0; xb.on = 0; xb.oh = 0; xb.evn = xb.acln = 0;
    if (bootinfo_disabled("bluetooth")) { xb.why = "desactivado (soma.bluetooth=off o modo seguro)"; return -1; }
    int found = -1; const struct usb_if_info *fi = 0;
    for (int d = 0; d < o->ndev && found < 0; d++) {
        const struct usb_dev_info *dv = &o->dev[d];
        if (dv->err || dv->is_hub || !dv->slot) continue;
        for (int k = 0; k < dv->n_if && k < USB_MAX_IFS; k++) {
            const struct usb_if_info *f = &dv->ifs[k];
            if (f->alt || !((f->cls == 0xE0 && f->sub == 1 && f->proto == 1) || (dv->vid == 0x8087 && f->num == 0))) continue;
            const struct usb_ep_info *ei = 0, *bi = 0, *bo = 0;
            for (int j = 0; j < f->n_ep; j++) {
                const struct usb_ep_info *e = &f->ep[j];
                if ((e->attr & 3) == 3 && (e->addr & 0x80) && !ei) ei = e;
                else if ((e->attr & 3) == 2 && (e->addr & 0x80) && !bi) bi = e;
                else if ((e->attr & 3) == 2 && !(e->addr & 0x80) && !bo) bo = e;
            }
            if (!ei || !bi || !bo) continue;
            uint16_t im = ei->mps & 0x7FF, bm = bi->mps & 0x7FF;
            if (im < 8 || im > 512 || bm < 8 || bm > 512 || (bo->mps & 0x7FF) < 8) continue;
            found = d; fi = f; xb.puerto = dv->root_port ? dv->root_port : dv->port; xb.route = dv->route; xb.speed = dv->speed; xb.int_iv = ei->interval;
            xb.int_addr = ei->addr; xb.in_addr = bi->addr; xb.out_addr = bo->addr; xb.int_mps = im; xb.blk_mps = bm;
            xb.int_dci = (uint8_t)((ei->addr & 0xF) * 2 + 1); xb.in_dci = (uint8_t)((bi->addr & 0xF) * 2 + 1); xb.out_dci = (uint8_t)((bo->addr & 0xF) * 2);
            xb.iface = f->num;
            break;
        }
    }
    if (found < 0) return -1;
    const struct usb_dev_info *dv = &o->dev[found];
    if (!xb.mem) {
        uintptr_t x = XHCI_DMA_ALLOC(XBT_PAGES); if (!x) { xb.why = "sin memoria DMA"; return E_MEM; }
        xb.mem = (uint8_t *)x;
    }
    for (uint32_t i = 0; i < XBT_PAGES * 4096u; i++) ((volatile uint8_t *)xb.mem)[i] = 0;
    xb.ctl = xb.mem + 3 * 4096; xb.ib = xb.mem + 4 * 4096; xb.bb = xb.mem + 5 * 4096; xb.ob = xb.mem + 6 * 4096;
    if ((uint32_t)xb.int_mps * XBT_NI > 4096u || (uint32_t)xb.blk_mps * XBT_NI > 4096u) { xb.why = "tamano de paquete no admitido"; return -1; }
    xb.dev = found; xb.slot = dv->slot; xb.vid = dv->vid; xb.pid = dv->pid;
    xb.why = "fallo al configurar el adaptador";
    xhci_ring_init(&xb.rint, (struct xhci_trb *)xb.mem, EP_TRBS, xb_phys(xb.mem));
    xhci_ring_init(&xb.rin, (struct xhci_trb *)(xb.mem + 4096), EP_TRBS, xb_phys(xb.mem + 4096));
    xhci_ring_init(&xb.rout, (struct xhci_trb *)(xb.mem + 2 * 4096), EP_TRBS, xb_phys(xb.mem + 2 * 4096));
    zero_ctx(pg(PG_INCTX), 4096);
    xhci_build_cfg_bulk_input(pg(PG_INCTX), csz == 64, pg(PG_DEV0 + 2 * found), xb.in_dci, xb.out_dci, xb.blk_mps, xb_phys(xb.mem + 4096), xb_phys(xb.mem + 2 * 4096));
    {   const struct usb_ep_info *ei = 0; for (int j = 0; j < fi->n_ep; j++) if (fi->ep[j].addr == xb.int_addr) ei = &fi->ep[j];
        cfg_anade_ep(pg(PG_INCTX), xb.int_dci, 7, xb.int_mps, xhci_ep_interval(dv->speed, ei ? ei->interval : 1), xb_phys(xb.mem)); }
    struct xhci_trb ev;
    if (command((uint32_t)pgp(PG_INCTX), (uint32_t)(pgp(PG_INCTX) >> 32), TRB_TYPE(TRB_CONFIG_EP) | ((uint32_t)xb.slot << 24), &ev) != 0) { xb.why = "el controlador no acepto los extremos"; return E_CMD; }
    if (xb_ctrl(0x00, 9, dv->cfg_value ? dv->cfg_value : 1, 0, 0) != 0) { xb.why = "SET_CONFIGURATION fallo"; return E_XFER; }
    for (int i = 0; i < XBT_NI; i++) { xb_cola_int(i); xb_cola_blk(i); }
    xb.inext = xb.bnext = 0;
    XHCI_MB();
    wr32(db, 4u * xb.slot, xb.int_dci); wr32(db, 4u * xb.slot, xb.in_dci);
    xb.why = "listo"; xb.gen++; xb.ready = 1;
    kprint("USB: adaptador Bluetooth "); kprint_hex16(xb.vid); kprint(":"); kprint_hex16(xb.pid); kprint(" (interfaz "); kprint_dec(xb.iface); kprint(")\n");
    return 0;
}
static void xb_reinicia_in(uint8_t dci, uint8_t addr, struct xhci_ring *r, uint64_t base, int bulk)
{
    struct xhci_trb ev;
    xb.stalls++;
    command(0, 0, TRB_TYPE(TRB_RESET_EP) | ((uint32_t)dci << 16) | ((uint32_t)xb.slot << 24), &ev);
    uint64_t deq = base + (uint64_t)r->enq * 16u + (r->cycle ? 1u : 0u);
    command((uint32_t)deq, (uint32_t)(deq >> 32), TRB_TYPE(TRB_SET_TR_DEQ) | ((uint32_t)dci << 16) | ((uint32_t)xb.slot << 24), &ev);
    xb_ctrl(0x02, 1, 0, addr, 0);                          /* SOMA_596: con xb_ctrl, que deja EP0 util si falla (antes se quedaba parado) */
    struct xhci_trb x; while (xb_toma(dci, &x)) { }
    for (int i = 0; i < XBT_NI; i++) { if (bulk) xb_cola_blk(i); else xb_cola_int(i); }
    if (bulk) { xb.bnext = 0; xb.acln = 0; xb.bevn = 0; } else { xb.inext = 0; xb.evn = 0; }
    XHCI_MB(); wr32(db, 4u * xb.slot, dci);
}
static void xb_mete(uint8_t tipo, const uint8_t *p, uint32_t n)
{
    if (n > BT_USB_PKT) { xb.err++; return; }
    if (xb.on == 8) { xb.oh = (xb.oh + 1) % 8; xb.on--; xb.err++; }
    int k = (xb.oh + xb.on) % 8;
    for (uint32_t i = 0; i < n; i++) xb.outq[k][i] = p[i];
    xb.outl[k] = (uint16_t)n; xb.outt[k] = tipo; xb.on++;
}
/* un paquete de entrada (lo que llego en un TRB): se va recomponiendo */
static void xb_trozo_evt(const uint8_t *p, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        if (xb.evn < sizeof xb.ev) xb.ev[xb.evn++] = p[i];
        if (xb.evn >= 2 && xb.evn == 2u + xb.ev[1]) { xb_mete(BT_T_EVT, xb.ev, xb.evn); xb.evn = 0; }
    }
}
static void xb_trozo_acl(const uint8_t *p, uint32_t n)
{
    if (xb.cargador) {                                     /* SOMA_592: eventos sueltos, como por el de interrupcion */
        for (uint32_t i = 0; i < n; i++) {
            if (xb.bevn < sizeof xb.bev) xb.bev[xb.bevn++] = p[i];
            if (xb.bevn >= 2 && xb.bevn == 2u + xb.bev[1]) { xb_mete(BT_T_EVT, xb.bev, xb.bevn); xb.bevn = 0; }
        }
        return;
    }
    for (uint32_t i = 0; i < n; i++) {
        if (xb.acln < sizeof xb.acl) xb.acl[xb.acln++] = p[i]; else { xb.err++; xb.acln = 0; return; }
        if (xb.acln >= 4) {
            uint32_t l = 4u + (uint32_t)(xb.acl[2] | xb.acl[3] << 8);
            if (l > sizeof xb.acl) { xb.err++; xb.acln = 0; continue; }
            if (xb.acln == l) {
                uint16_t h = (uint16_t)(xb.acl[0] | xb.acl[1] << 8);
                xb_mete(BT_T_ACL, xb.acl, l); (void)h;
                xb.acln = 0;
            }
        }
    }
}
static void xb_apunta(uint8_t src, const uint8_t *p, uint32_t n)   /* SOMA_593: los ultimos trozos que llegaron */
{
    int i = xb.ult_i; xb.ult_i = (i + 1) % 6;
    uint32_t k = n > 20 ? 20 : n;
    for (uint32_t j = 0; j < k; j++) xb.ult[i][j] = p[j];
    xb.ult_n[i] = (uint8_t)n; xb.ult_src[i] = src;
}
static void xb_recoge(void)
{
    struct xhci_trb ev;
    for (int k = 0; k < XBT_NI && xb.ready && xb_toma(xb.int_dci, &ev); k++) {
        uint8_t cc = (uint8_t)(ev.d2 >> 24); int i = xb.inext;
        if (cc != 1 && cc != 13) { xb.int_cc[xb.int_mal & 3] = cc; xb.int_cct[xb.int_mal & 3] = (uint32_t)timer_ticks; xb.err++; xb.int_mal++; if (xb.quieto) xb.int_caido = 1; else xb_reinicia_in(xb.int_dci, xb.int_addr, &xb.rint, xb_phys(xb.mem), 0); break; }
        uint32_t got = xb.int_mps - (ev.d2 & 0xFFFFFFu); if (got > xb.int_mps) got = 0;
        xb.int_trb++; xb.int_bytes += got; xb_apunta('I', xb.ib + i * xb.int_mps, got);
        xb_trozo_evt(xb.ib + i * xb.int_mps, got);
        xb_cola_int(i); xb.inext = (i + 1) % XBT_NI;
        XHCI_MB(); wr32(db, 4u * xb.slot, xb.int_dci);
    }
    for (int k = 0; k < XBT_NI && xb.ready && xb_toma(xb.in_dci, &ev); k++) {
        uint8_t cc = (uint8_t)(ev.d2 >> 24); int i = xb.bnext;
        if (cc != 1 && cc != 13) { xb.blk_cc[xb.blk_mal & 3] = cc; xb.blk_cct[xb.blk_mal & 3] = (uint32_t)timer_ticks; xb.err++; xb.blk_mal++; if (xb.quieto) xb.blk_caido = 1; else xb_reinicia_in(xb.in_dci, xb.in_addr, &xb.rin, xb_phys(xb.mem + 4096), 1); break; }
        uint32_t got = xb.blk_mps - (ev.d2 & 0xFFFFFFu); if (got > xb.blk_mps) got = 0;
        xb.blk_trb++; xb.blk_bytes += got; xb_apunta('B', xb.bb + i * xb.blk_mps, got);
        xb_trozo_acl(xb.bb + i * xb.blk_mps, got);
        xb_cola_blk(i); xb.bnext = (i + 1) % XBT_NI;
        XHCI_MB(); wr32(db, 4u * xb.slot, xb.in_dci);
    }
}

/* ---- lo que usa src/core/bt.c */
/* SOMA_596_BLUETOOTH_REARRANQUE: el adaptador rearranca con el firmware nuevo (unos 13 ms sin contestar al USB). Mientras, silencio:
 * los extremos que fallen se dejan como esten y no se le manda nada. Despues, bt_usb_reanima: mira el puerto; si sigue activo,
 * deja EP0 y los extremos listos otra vez (0); si el puerto se ha desactivado o el adaptador se ha ido, hay que reexplorar (1). */
static uint32_t xb_portsc(void) { return (xb.puerto && !xb.route && op) ? rd32(op, 0x400 + 0x10u * (xb.puerto - 1u)) : 0x3u; }
static int xb_ep_parado(uint8_t dci) { uint32_t cs = csz == 64 ? 64u : 32u; return (*(volatile uint32_t *)(pg(PG_DEV0 + 2 * xb.dev) + dci * cs) & 7u) == 2u; }
void bt_usb_silencio(void) { xb.int_caido = xb.blk_caido = 0; xb.psc0 = xb_portsc(); xb.quieto = 1; }
int bt_usb_reanima(void)
{
    if (!xb.ready) { xb.quieto = 0; return 1; }
    for (int w = 0; w < 200 && __sync_lock_test_and_set(&xb.busy, 1); w++) thread_sleep(1);
    xb_recoge();                                           /* que conste lo que haya fallado */
    xb.psc1 = xb_portsc();
    if ((xb.psc1 & 3u) != 3u) { xb.quieto = 0; __sync_lock_release(&xb.busy); return 1; }   /* sin conexion o puerto desactivado */
    if (xb_ep_parado(1)) {                                 /* EP0 */
        struct xhci_trb ev; struct xhci_ring *r = &ep0r[xb.dev]; uint64_t base = pgp(PG_DEV0 + 2 * xb.dev + 1);
        command(0, 0, TRB_TYPE(TRB_RESET_EP) | (1u << 16) | ((uint32_t)xb.slot << 24), &ev);
        uint64_t deq = base + (uint64_t)r->enq * 16u + (r->cycle ? 1u : 0u);
        command((uint32_t)deq, (uint32_t)(deq >> 32), TRB_TYPE(TRB_SET_TR_DEQ) | (1u << 16) | ((uint32_t)xb.slot << 24), &ev);
        xb.stalls++;
    }
    xb.quieto = 0;
    if (xb.int_caido || xb_ep_parado(xb.int_dci)) xb_reinicia_in(xb.int_dci, xb.int_addr, &xb.rint, xb_phys(xb.mem), 0);
    if (xb.blk_caido || xb_ep_parado(xb.in_dci)) xb_reinicia_in(xb.in_dci, xb.in_addr, &xb.rin, xb_phys(xb.mem + 4096), 1);
    xb.int_caido = xb.blk_caido = 0;
    __sync_lock_release(&xb.busy);
    return 0;
}
void bt_usb_cargador(int si) { xb.cargador = si ? 1 : 0; xb.bevn = 0; xb.acln = 0; }   /* SOMA_592 */
int bt_usb_presente(uint16_t *vid, uint16_t *pid) { if (!xb.ready) return 0; if (vid) *vid = xb.vid; if (pid) *pid = xb.pid; return 1; }
uint32_t bt_usb_generacion(void) { return xb.gen; }
const char *bt_usb_porque(void) { return xb.why; }
void bt_usb_cuentas(uint32_t *tx, uint32_t *rx, uint32_t *err, uint32_t *stalls) { *tx = xb.tx; *rx = xb.rx; *err = xb.err; *stalls = xb.stalls; }
int bt_usb_recibe(uint8_t *tipo, uint8_t *p, uint32_t cap)
{
    if (!xb.ready || rescan_busy) return xb.ready ? 0 : -1;
    if (!xb.on) {
        if (__sync_lock_test_and_set(&xb.busy, 1)) return 0;
        if (xb.ready) xb_recoge();
        __sync_lock_release(&xb.busy);
    }
    if (!xb.on) return 0;
    uint32_t n = xb.outl[xb.oh];
    if (n > cap) n = cap;
    for (uint32_t i = 0; i < n; i++) p[i] = xb.outq[xb.oh][i];
    *tipo = xb.outt[xb.oh];
    xb.oh = (xb.oh + 1) % 8; xb.on--; xb.rx++;
    return (int)n;
}
int bt_usb_envia(uint8_t tipo, const uint8_t *p, uint32_t n)
{
    if (!xb.ready || rescan_busy || n > BT_USB_PKT || n < 3) return -1;
    for (int w = 0; w < 200 && __sync_lock_test_and_set(&xb.busy, 1); w++) thread_sleep(1);
    if (!xb.ready) { __sync_lock_release(&xb.busy); return -1; }
    int r = -1;
    if (tipo == BT_T_CMD) {
        if (n <= 4096) { for (uint32_t i = 0; i < n; i++) xb.ctl[i] = p[i]; r = xb_ctrl(0x20, 0, 0, 0, (uint16_t)n) == 0 ? 0 : -1; }
    } else if (tipo == BT_T_ACL || tipo == BT_T_CMD_BULK) {
        for (uint32_t i = 0; i < n; i++) xb.ob[i] = p[i];
        xhci_ring_push(&xb.rout, xb_phys(xb.mem + 2 * 4096), (uint32_t)xb_phys(xb.ob), (uint32_t)(xb_phys(xb.ob) >> 32), n, TRB_TYPE(TRB_NORMAL) | (1u << 5));
        XHCI_MB(); wr32(db, 4u * xb.slot, xb.out_dci);
        struct xhci_trb ev; uint64_t t0 = timer_ticks; int ok = 0;
        while (timer_ticks - t0 < 1000) { if (xb_toma(xb.out_dci, &ev)) { ok = 1; break; } xb_recoge(); thread_yield(); }
        xb.out_cc = ok ? (int8_t)(ev.d2 >> 24) : -1; xb.out_res = ok ? (ev.d2 & 0xFFFFFFu) : 0; xb.out_n = n;   /* SOMA_593 */
        if (ok && ((ev.d2 >> 24) == 1 || (ev.d2 >> 24) == 13)) r = 0;
        else {
            command(0, 0, TRB_TYPE(TRB_RESET_EP) | ((uint32_t)xb.out_dci << 16) | ((uint32_t)xb.slot << 24), &ev);
            uint64_t deq = xb_phys(xb.mem + 2 * 4096) + (uint64_t)xb.rout.enq * 16u + (xb.rout.cycle ? 1u : 0u);
            command((uint32_t)deq, (uint32_t)(deq >> 32), TRB_TYPE(TRB_SET_TR_DEQ) | ((uint32_t)xb.out_dci << 16) | ((uint32_t)xb.slot << 24), &ev);
            ctrl_nodata(xb.dev, xb.slot, 0x02, 1, 0, xb.out_addr);
        }
    }
    if (r == 0) xb.tx++; else xb.err++;
    __sync_lock_release(&xb.busy);
    return r;
}
static int xb_busy_flag(void) { return xb.busy; }
/* SOMA_593_BLUETOOTH_DIAG: el estado del transporte, en texto */
void bt_usb_diag(char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    static const char H[] = "0123456789ABCDEF";
#define DP(s) do { const char *_s = (s); while (*_s && p + 1 < cap) o[p++] = *_s++; o[p] = 0; } while (0)
#define DN(v) do { char _b[12]; int _n = 0; uint32_t _v = (uint32_t)(v); do { _b[_n++] = (char)('0' + _v % 10); _v /= 10; } while (_v); while (_n && p + 1 < cap) o[p++] = _b[--_n]; o[p] = 0; } while (0)
#define DX(v) do { if (p + 3 < cap) { o[p++] = H[((v) >> 4) & 15]; o[p++] = H[(v) & 15]; o[p] = 0; } } while (0)
    DP("usb: velocidad "); DN(xb.speed); DP(", interfaz "); DN(xb.iface);
    DP("\n  interrupcion 0x"); DX(xb.int_addr); DP(" mps "); DN(xb.int_mps); DP(" bInterval "); DN(xb.int_iv); DP(" dci "); DN(xb.int_dci);
    DP("\n  bulk entrada 0x"); DX(xb.in_addr); DP(" mps "); DN(xb.blk_mps); DP(" dci "); DN(xb.in_dci); DP(", salida 0x"); DX(xb.out_addr); DP(" dci "); DN(xb.out_dci);
    DP("\n  recibido: interrupcion "); DN(xb.int_trb); DP(" trozos/"); DN(xb.int_bytes); DP(" B (fallos "); DN(xb.int_mal);
    DP("), bulk "); DN(xb.blk_trb); DP(" trozos/"); DN(xb.blk_bytes); DP(" B (fallos "); DN(xb.blk_mal); DP(")");
    DP("\n  fallos (codigo xHCI @ms):");
    for (uint32_t k = 0; k < xb.int_mal && k < 4; k++) { DP(" I"); DN(xb.int_cc[k]); DP("@"); DN(xb.int_cct[k]); }
    for (uint32_t k = 0; k < xb.blk_mal && k < 4; k++) { DP(" B"); DN(xb.blk_cc[k]); DP("@"); DN(xb.blk_cct[k]); }
    DP("\n  puerto "); DN(xb.puerto); DP(": PORTSC antes del rearranque 0x"); DX(xb.psc0 >> 24); DX(xb.psc0 >> 16); DX(xb.psc0 >> 8); DX(xb.psc0);
    DP(", despues 0x"); DX(xb.psc1 >> 24); DX(xb.psc1 >> 16); DX(xb.psc1 >> 8); DX(xb.psc1);
    DP("\n  ultimo envio bulk: "); DN(xb.out_n); DP(" B, codigo xHCI "); if (xb.out_cc < 0) DP("ninguno (no termino)"); else DN((uint32_t)xb.out_cc);
    DP(", sin enviar "); DN(xb.out_res);
    DP("\n  enviados "); DN(xb.tx); DP(", recibidos "); DN(xb.rx); DP(", errores "); DN(xb.err); DP(", reinicios "); DN(xb.stalls);
    DP(", modo cargador "); DN(xb.cargador);
    DP("\n  ultimos trozos recibidos:");
    for (int k = 0; k < 6; k++) {
        int i = (xb.ult_i + k) % 6;
        if (!xb.ult_src[i]) continue;
        DP("\n    "); { char c[2] = { (char)xb.ult_src[i], 0 }; DP(c); } DP(" "); DN(xb.ult_n[i]); DP(" B:");
        for (int j = 0; j < xb.ult_n[i] && j < 20; j++) { DP(" "); DX(xb.ult[i][j]); }
    }
#undef DP
#undef DN
#undef DX
}
