/* shell_sistema.c: informacion del sistema y del hardware: somafetch, status, hw, apic, ahci, nvme, gpio, wifi, tls, placa, cpus, dhcp, red, netif.
 * SOMA_233_SHELL_PARTIDO: NO se compila por separado. Lo incluye src/agent/shell.c en su sitio (una sola unidad de
 * compilacion: usa las funciones auxiliares y la tabla de ordenes de shell.c, y el nucleo compilado sale identico). */
static int cmd_somafetch(const char *args, char *out_buf, uint32_t max_out)
{
    (void)args;
    show_somafetch(out_buf, max_out);
    return 1;
}

static int cmd_creador(const char *args, char *out_buf, uint32_t max_out)
{
    (void)args;
    kprint("SOMA (Sistema Operativo Multi-Agente) - Creado por Marcos\n");
    uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "SOMA - Creado por Marcos");
    return 1;
}

/* PARCHE_FEEDBACK_V1: status con datos al agente */
static int cmd_status(const char *args, char *out_buf, uint32_t max_out)
{
    (void)args;
    kprint("ARCH: "); kprint(MYOS_ARCH_NAME);
    kprint(" (HAL v1) | IP: "); kprint_ip(net_ip);
    kprint(" | GW: "); kprint_ip(net_gateway);
    kprint(" | MAC: "); kprint_mac(net_mac);
    kprint("\n");
    uint32_t p = 0;
    soma_str_put(out_buf, max_out, &p, "ARCH: ");
    soma_str_put(out_buf, max_out, &p, MYOS_ARCH_NAME);
    soma_str_put(out_buf, max_out, &p, " | Red: "); soma_str_put(out_buf, max_out, &p, net_describe()); soma_str_put(out_buf, max_out, &p, " | Disco: "); soma_str_put(out_buf, max_out, &p, sysdisk_describe());
    return 1;
}

/* PARCHE_FEEDBACK_V1: uptime real al agente */
/* PARCHE 032: "hw" describe el hardware (ACPI en x86, PCI en ambos). Solo lectura. */
/* SOMA_156_T480S: el acceso a memoria fisica (antes hw_map_identity, solo el primer GiB) esta en hwscan.c: hw_map_phys */

__attribute__((unused)) static const char *hw_pci_class(uint8_t c, uint8_t sc)
{
    switch (c) {
    case 0x01: return sc == 0x06 ? "SATA" : sc == 0x08 ? "NVMe" : sc == 0x00 ? "SCSI/virtio-blk" : "almacenamiento";
    case 0x02: return "red";
    case 0x03: return "video";
    case 0x04: return sc == 0x03 ? "audio HDA" : "multimedia";
    case 0x06: return sc == 0x00 ? "host bridge" : sc == 0x01 ? "ISA bridge" : "bridge";
    case 0x0C: return sc == 0x03 ? "USB" : "bus serie";
    default:   return "otro";
    }
}

#if defined(__aarch64__)
extern uint64_t soma_dtb_addr;                 /* boot.s: x0 al arrancar */
static int hw_dtb_ok(const uint8_t *c)
{
    if (!(c[0] == 0xD0 && c[1] == 0x0D && c[2] == 0xFE && c[3] == 0xED)) return 0;
    uint32_t ts = (uint32_t)c[4] << 24 | (uint32_t)c[5] << 16 | (uint32_t)c[6] << 8 | c[7];
    uint32_t ver = (uint32_t)c[20] << 24 | (uint32_t)c[21] << 16 | (uint32_t)c[22] << 8 | c[23];
    return ts >= 64 && ts <= 0x100000 && ver >= 16 && ver <= 17;
}

/* x0 del cargador; si QEMU no lo entrega al arrancar un ELF, el DTB queda en la RAM (normalmente en su base):
 * se busca a 4 KiB de paso en los primeros 192 MiB (RAM de QEMU virt, accesible con la MMU apagada). */
static const uint8_t *hw_dtb(void)
{
    const uint8_t *c = (const uint8_t *)(uintptr_t)soma_dtb_addr;
    if (soma_dtb_addr >= 0x40000000ULL && soma_dtb_addr < 0x40000000ULL + (192ULL << 20) && hw_dtb_ok(c)) return c;
    for (uint64_t a = 0x40000000ULL; a < 0x40000000ULL + (192ULL << 20); a += 4096) {
        c = (const uint8_t *)(uintptr_t)a;
        if (hw_dtb_ok(c)) return c;
    }
    return 0;
}
#endif

/* Capacidades PCI: PM, MSI, MSI-X, PCIe (lista enlazada en el espacio de configuracion; recorrido acotado). */
__attribute__((unused)) static void hw_pci_caps(char *b, uint32_t max, uint32_t *p, uint8_t bus, uint8_t slot, uint8_t fn)
{
    if (!(pci_config_read32(bus, slot, fn, 0x04) & 0x00100000u)) return;      /* estado bit 4: hay lista de capacidades */
    uint8_t ptr = (uint8_t)(pci_config_read32(bus, slot, fn, 0x34) & 0xFC);
    soma_str_put(b, max, p, "       caps:");
    for (int i = 0; i < 24 && ptr >= 0x40; i++) {
        uint32_t h = pci_config_read32(bus, slot, fn, ptr);
        uint8_t id = (uint8_t)h;
        const char *n = id == 0x01 ? "PM" : id == 0x05 ? "MSI" : id == 0x09 ? "vendor" : id == 0x10 ? "PCIe" : id == 0x11 ? "MSI-X" : 0;
        soma_str_putc(b, max, p, ' ');
        if (n) soma_str_put(b, max, p, n); else { soma_str_put(b, max, p, "0x"); soma_str_put_hex(b, max, p, id, 4, 1); }
        ptr = (uint8_t)((h >> 8) & 0xFC);
    }
    soma_str_putc(b, max, p, '\n');
    if (pci_vendor_id(bus, slot, fn) == 0x1AF4) {                           /* PARCHE 034: estructuras virtio-pci */
        uint8_t cfg[256];
        for (int i = 0; i < 64; i++) { uint32_t w = pci_config_read32(bus, slot, fn, (uint8_t)(i * 4)); cfg[i * 4] = (uint8_t)w; cfg[i * 4 + 1] = (uint8_t)(w >> 8); cfg[i * 4 + 2] = (uint8_t)(w >> 16); cfg[i * 4 + 3] = (uint8_t)(w >> 24); }
        struct hw_virtio_cap vc[8]; int nv = hw_virtio_caps(cfg, vc, 8);
        static const char *const vn[] = { "?", "common", "notify", "isr", "device", "pcicfg" };
        for (int i = 0; i < nv; i++) {
            soma_str_put(b, max, p, "       virtio "); soma_str_put(b, max, p, vn[vc[i].type]); soma_str_put(b, max, p, ": BAR"); soma_str_put_dec(b, max, p, vc[i].bar);
            soma_str_put(b, max, p, " +0x"); soma_str_put_hex(b, max, p, vc[i].offset, 8, 1); soma_str_put(b, max, p, " len "); soma_str_put_dec(b, max, p, vc[i].length);
            if (vc[i].type == HW_VIRTIO_NOTIFY) { soma_str_put(b, max, p, " mult "); soma_str_put_dec(b, max, p, vc[i].notify_mult); }
            soma_str_putc(b, max, p, '\n');
        }
    }
}

static int cmd_hw(const char *args, char *out_buf, uint32_t max_out)
{
    while (args && *args == ' ') args++;
    int verbose = args && args[0] == '-' && args[1] == 'v';
    (void)verbose;
    static char b[6144];
    uint32_t p = 0;
#if defined(__x86_64__)
    /* SOMA_156_T480S: secciones para fotografiar en el portatil: hw cpu | mem [-v] | smbios | acpi | pci [-v] | todo.
     * Sin argumentos: resumen (equipo, CPU, RAM, pantalla) + ACPI + PCI, como antes. */
    int only_acpi = args && args[0] == 'a' && args[1] == 'c';
    int only_pci = args && args[0] == 'p' && args[1] == 'c';
    if (only_pci && args[2] == 'i' && args[3] == ' ' && args[4] == '-' && args[5] == 'v') verbose = 1;
    if (args && *args && !only_acpi && !only_pci && !verbose) {
        static char sb[8192];
        int todo = args[0] == 't' && args[1] == 'o' && args[2] == 'd';
        if (todo) {
            uint32_t q = 0; const char *secs[] = { "smbios", "cpu", "mem" };
            for (int i = 0; i < 3; i++) { hw_section_text(secs[i], sb + q, sizeof sb - q); while (sb[q]) q++; }
        } else if (!hw_section_text(args, sb, sizeof sb)) {
            kprint("Uso: hw [cpu | mem [-v] | smbios | acpi | pci [-v] | todo]\n");
            return 1;
        }
        kprint(sb);
        if (!todo) { if (out_buf && max_out) out_buf[0] = 0; return 1; }
        only_acpi = 0; only_pci = 0;
    } else if (!only_acpi && !only_pci) {
        static char sb[2048];
        hw_section_text("resumen", sb, sizeof sb);
        soma_str_put(b, sizeof b, &p, sb);
    }
    uint64_t rsdp = hw_find_rsdp();    /* SOMA_156_T480S: tablas por encima de 1 GiB accesibles (UEFI) */
    static struct hw_acpi a;
    if (only_pci) { /* nada */ } else
    if (rsdp && hw_acpi_parse(rsdp, hw_map_phys, 0, &a) == 0) {
        soma_str_put(b, sizeof b, &p, "ACPI: rev "); soma_str_put_dec(b, sizeof b, &p, a.revision);
        soma_str_put(b, sizeof b, &p, ", OEM "); soma_str_put(b, sizeof b, &p, a.oem);
        soma_str_put(b, sizeof b, &p, ", tablas:");
        for (int i = 0; i < a.ntables && i < 32; i++) { soma_str_putc(b, sizeof b, &p, ' '); soma_str_put(b, sizeof b, &p, a.sig[i]); }
        soma_str_put(b, sizeof b, &p, "\nCPU: "); soma_str_put_dec(b, sizeof b, &p, (uint64_t)a.ncpu);
        soma_str_put(b, sizeof b, &p, " | LAPIC 0x"); soma_str_put_hex(b, sizeof b, &p, a.lapic_addr, 8, 1);
        for (int i = 0; i < a.nioapic; i++) { soma_str_put(b, sizeof b, &p, " | IOAPIC 0x"); soma_str_put_hex(b, sizeof b, &p, a.ioapic_addr[i], 8, 1); }
        for (int i = 0; i < a.nmcfg; i++) {
            soma_str_put(b, sizeof b, &p, "\nPCIe ECAM 0x"); soma_str_put_hex(b, sizeof b, &p, (uint32_t)(a.mcfg[i].base >> 32), 8, 1);
            soma_str_put_hex(b, sizeof b, &p, (uint32_t)a.mcfg[i].base, 8, 1);
            soma_str_put(b, sizeof b, &p, " buses "); soma_str_put_dec(b, sizeof b, &p, a.mcfg[i].bus0); soma_str_putc(b, sizeof b, &p, '-'); soma_str_put_dec(b, sizeof b, &p, a.mcfg[i].bus1);
        }
        for (int i = 0; i < a.nirq_ovr; i++) {
            soma_str_put(b, sizeof b, &p, "\nIRQ "); soma_str_put_dec(b, sizeof b, &p, a.irq_ovr[i].src); soma_str_put(b, sizeof b, &p, " -> GSI "); soma_str_put_dec(b, sizeof b, &p, a.irq_ovr[i].gsi);
        }
        soma_str_put(b, sizeof b, &p, a.has_hpet ? "\nHPET: si\n" : "\nHPET: no\n");
    } else {
        soma_str_put(b, sizeof b, &p, "ACPI: no disponible (arranque sin tablas ACPI)\n");
    }
    if (only_acpi) goto hw_done;
#else
    {
        const uint8_t *dtb = hw_dtb();
        static struct hw_fdt f;
        if (dtb && hw_fdt_parse(dtb, 0x100000, &f) == 0) {
            soma_str_put(b, sizeof b, &p, "FDT: "); soma_str_put(b, sizeof b, &p, f.model[0] ? f.model : "(sin modelo)");
            soma_str_put(b, sizeof b, &p, " [");  soma_str_put(b, sizeof b, &p, f.compat); soma_str_put(b, sizeof b, &p, "]\nCPU: ");
            soma_str_put_dec(b, sizeof b, &p, (uint64_t)f.ncpu); soma_str_put(b, sizeof b, &p, " | nodos: "); soma_str_put_dec(b, sizeof b, &p, (uint64_t)f.nnodes);
            for (int i = 0; i < f.nmem; i++) {
                soma_str_put(b, sizeof b, &p, "\nRAM 0x"); soma_str_put_hex(b, sizeof b, &p, (uint32_t)(f.mem_base[i] >> 32), 8, 1); soma_str_put_hex(b, sizeof b, &p, (uint32_t)f.mem_base[i], 8, 1);
                soma_str_put(b, sizeof b, &p, " + "); soma_str_put_dec(b, sizeof b, &p, f.mem_size[i] >> 20); soma_str_put(b, sizeof b, &p, " MiB");
            }
            static const char *const dev[][2] = { { "arm,pl011", "UART PL011" }, { "arm,pl031", "RTC PL031" }, { "arm,cortex-a15-gic", "GICv2" }, { "arm,gic-400", "GICv2" }, { "arm,gic-v3", "GICv3" }, { "virtio,mmio", "virtio-mmio" }, { "pci-host-ecam-generic", "PCIe ECAM" } };
            for (unsigned i = 0; i < sizeof dev / sizeof dev[0]; i++) {
                uint64_t base, size;
                if (hw_fdt_find_reg(dtb, 0x100000, dev[i][0], &base, &size) == 0) {
                    soma_str_putc(b, sizeof b, &p, '\n'); soma_str_put(b, sizeof b, &p, dev[i][1]); soma_str_put(b, sizeof b, &p, " 0x");
                    soma_str_put_hex(b, sizeof b, &p, (uint32_t)(base >> 32), 8, 1); soma_str_put_hex(b, sizeof b, &p, (uint32_t)base, 8, 1);
                }
            }
            soma_str_putc(b, sizeof b, &p, '\n');
        } else {
            soma_str_put(b, sizeof b, &p, "FDT: no se encontro un arbol de dispositivos valido (x0 = 0x"); soma_str_put_hex(b, sizeof b, &p, (uint32_t)(soma_dtb_addr >> 32), 8, 1); soma_str_put_hex(b, sizeof b, &p, (uint32_t)soma_dtb_addr, 8, 1); soma_str_put(b, sizeof b, &p, ")\n");
        }
    }
#endif
#if defined(__x86_64__)
    soma_str_put(b, sizeof b, &p, "PCI:\n");
    int n = 0;
    for (int bus = 0; bus < 256 && n < 40; bus++)
        for (int slot = 0; slot < 32 && n < 40; slot++) {
            uint16_t v0 = pci_vendor_id((uint8_t)bus, (uint8_t)slot, 0);
            if (v0 == 0xFFFF) continue;
            int multi = (int)((pci_config_read32((uint8_t)bus, (uint8_t)slot, 0, 0x0C) >> 16) & 0x80);
            for (int fn = 0; fn < (multi ? 8 : 1) && n < 40; fn++) {
                uint16_t v = pci_vendor_id((uint8_t)bus, (uint8_t)slot, (uint8_t)fn);
                if (v == 0xFFFF) continue;
                uint32_t cc = pci_config_read32((uint8_t)bus, (uint8_t)slot, (uint8_t)fn, 0x08);
                soma_str_put(b, sizeof b, &p, "  "); soma_str_put_dec(b, sizeof b, &p, (uint64_t)bus); soma_str_putc(b, sizeof b, &p, ':');
                soma_str_put_dec(b, sizeof b, &p, (uint64_t)slot); soma_str_putc(b, sizeof b, &p, '.'); soma_str_put_dec(b, sizeof b, &p, (uint64_t)fn);
                soma_str_putc(b, sizeof b, &p, ' '); soma_str_put_hex(b, sizeof b, &p, v, 4, 1); soma_str_putc(b, sizeof b, &p, ':');
                soma_str_put_hex(b, sizeof b, &p, pci_device_id((uint8_t)bus, (uint8_t)slot, (uint8_t)fn), 4, 1);
                soma_str_putc(b, sizeof b, &p, ' '); soma_str_put(b, sizeof b, &p, hw_pci_class((uint8_t)(cc >> 24), (uint8_t)(cc >> 16)));
                {   /* SOMA_156_T480S: fabricante y nombre de lo que lleva el portatil */
                    uint16_t dv = pci_device_id((uint8_t)bus, (uint8_t)slot, (uint8_t)fn);
                    const char *vn = hw_vendor_name(v), *dn = hw_pci_name(v, dv);
                    if (vn || dn) { soma_str_put(b, sizeof b, &p, " - "); if (vn) soma_str_put(b, sizeof b, &p, vn); if (dn) { if (vn) soma_str_putc(b, sizeof b, &p, ' '); soma_str_put(b, sizeof b, &p, dn); } }
                }
                soma_str_putc(b, sizeof b, &p, '\n'); n++;
                if (verbose) hw_pci_caps(b, sizeof b, &p, (uint8_t)bus, (uint8_t)slot, (uint8_t)fn);
            }
        }
    if (n == 0) soma_str_put(b, sizeof b, &p, "  (ningun dispositivo)\n");
hw_done:
#else
    soma_str_put(b, sizeof b, &p, "PCI: no usado en aarch64 (los dispositivos son virtio-mmio)\n");     /* su ECAM no esta mapeada en QEMU virt */
#endif
    kprint(b);
    uint32_t q = 0;
    if (out_buf && max_out) { out_buf[0] = 0; soma_str_put(out_buf, max_out, &q, b); }
    return 1;
}

/* PARCHE 037: "apic" muestra el estado del LAPIC/IOAPIC (solo lectura; no habilita ni enruta nada). */
static int cmd_apic(const char *args, char *out_buf, uint32_t max_out)
{
    int do_test = args && args[0] == 't' && args[1] == 'e' && args[2] == 's' && args[3] == 't';
    int do_route = 0, route_test = 0, route_off = 0;                  /* PARCHE 039 */
    (void)do_test; (void)do_route; (void)route_test; (void)route_off;      /* en aarch64 no hay APIC */
    if (args && args[0] == 'r' && args[1] == 'o' && args[2] == 'u' && args[3] == 't' && args[4] == 'e') {
        const char *w = args + 5; while (*w == ' ') w++;
        do_route = 1; route_test = (w[0] == 't'); route_off = (w[0] == 'o' && w[1] == 'f');
    }
    static char b[3072];
    uint32_t p = 0;
#if defined(__x86_64__)
    uint64_t rsdp = hw_find_rsdp();    /* SOMA_156_T480S (antes solo el primer GiB) */
    static struct hw_acpi a; static struct apic_info ai;
    if (!rsdp || hw_acpi_parse(rsdp, hw_map_phys, 0, &a) != 0 || !a.has_madt) {
        soma_str_put(b, sizeof b, &p, "APIC: sin tabla MADT\n");
    } else if (apic_probe(a.lapic_addr, a.nioapic ? a.ioapic_addr[0] : 0, &ai) != 0) {
        soma_str_put(b, sizeof b, &p, "APIC: no se pudo leer el LAPIC\n");
    } else {
        soma_str_put(b, sizeof b, &p, "IA32_APIC_BASE 0x"); soma_str_put_hex(b, sizeof b, &p, (uint32_t)(ai.msr_base >> 32), 8, 1); soma_str_put_hex(b, sizeof b, &p, (uint32_t)ai.msr_base, 8, 1);
        soma_str_put(b, sizeof b, &p, (ai.msr_base & 0x800) ? " (habilitado)" : " (DESHABILITADO)"); soma_str_put(b, sizeof b, &p, (ai.msr_base & 0x100) ? " BSP\n" : "\n");
        soma_str_put(b, sizeof b, &p, "LAPIC id "); soma_str_put_dec(b, sizeof b, &p, ai.lapic_id); soma_str_put(b, sizeof b, &p, " ver 0x"); soma_str_put_hex(b, sizeof b, &p, (uint16_t)ai.lapic_ver, 4, 1);
        soma_str_put(b, sizeof b, &p, " SVR 0x"); soma_str_put_hex(b, sizeof b, &p, (uint16_t)ai.lapic_svr, 4, 1); soma_str_put(b, sizeof b, &p, (ai.lapic_svr & 0x100) ? " (software: ON)" : " (software: OFF)");
        soma_str_put(b, sizeof b, &p, " TPR "); soma_str_put_dec(b, sizeof b, &p, ai.lapic_tpr & 0xFF); soma_str_putc(b, sizeof b, &p, '\n');
        if (ai.ioapic_ok) {
            soma_str_put(b, sizeof b, &p, "IOAPIC id "); soma_str_put_dec(b, sizeof b, &p, ai.io_id); soma_str_put(b, sizeof b, &p, " ver 0x"); soma_str_put_hex(b, sizeof b, &p, (uint16_t)ai.io_ver, 4, 1);
            soma_str_put(b, sizeof b, &p, ", "); soma_str_put_dec(b, sizeof b, &p, (uint64_t)ai.nredir); soma_str_put(b, sizeof b, &p, " entradas\n");
            for (int i = 0; i < ai.nredir; i++) {
                uint32_t lo = (uint32_t)ai.redir[i];
                soma_str_put(b, sizeof b, &p, "  GSI "); soma_str_put_dec(b, sizeof b, &p, (uint64_t)i); soma_str_put(b, sizeof b, &p, ": vec 0x"); soma_str_put_hex(b, sizeof b, &p, (uint16_t)(lo & 0xFF), 4, 1);
                soma_str_put(b, sizeof b, &p, (lo & 0x10000) ? " enmascarada\n" : " ACTIVA\n");
            }
        } else soma_str_put(b, sizeof b, &p, "IOAPIC: no leido\n");
        if (do_test) {
            static struct apic_test at;
            int r = apic_timer_selftest(&at);
            soma_str_put(b, sizeof b, &p, "Autotest temporizador LAPIC: ");
            soma_str_put(b, sizeof b, &p, r == 0 ? "OK" : r == -2 ? "FALLO (interrupciones desactivadas)" : r == -3 ? "FALLO (el PIT no avanza)" : r == -4 ? "FALLO (calibracion inverosimil)" : r == -5 ? "FALLO (la interrupcion no llego)" : "FALLO");
            soma_str_put(b, sizeof b, &p, " | ticks/ms (div 16): "); soma_str_put_dec(b, sizeof b, &p, at.ticks_per_ms);
            soma_str_put(b, sizeof b, &p, " | espera: "); soma_str_put_dec(b, sizeof b, &p, at.irq_wait_ms); soma_str_put(b, sizeof b, &p, " ms | IRQ: "); soma_str_put_dec(b, sizeof b, &p, at.irqs); soma_str_putc(b, sizeof b, &p, '\n');
        } else if (do_route) {
            static struct apic_route_cfg rc;
            rc.lapic_id = (int)ai.lapic_id;
            for (int i = 0; i < 2; i++) {
                rc.gsi[i] = i; rc.low[i] = 0; rc.level[i] = 0;                 /* ISA por defecto: GSI = IRQ, flanco, activo alto */
                for (int k = 0; k < a.nirq_ovr; k++)
                    if (a.irq_ovr[k].src == i) { rc.gsi[i] = (int)a.irq_ovr[k].gsi; rc.low[i] = (a.irq_ovr[k].flags & 3) == 3; rc.level[i] = ((a.irq_ovr[k].flags >> 2) & 3) == 3; }
                if (rc.gsi[i] >= ai.nredir) rc.gsi[i] = -1;
            }
            if (rc.gsi[0] < 0 || rc.gsi[1] < 0) soma_str_put(b, sizeof b, &p, "route: GSI fuera de la tabla del IOAPIC\n");
            else if (route_off) { apic_route_off(); soma_str_put(b, sizeof b, &p, "route: desactivado (IRQ0/IRQ1 vuelven al PIC)\n"); }
            else {
                int r = apic_route_on(&rc);
                if (r == -2) soma_str_put(b, sizeof b, &p, "route: ya estaba activo (usa 'apic route off')\n");
                else if (r != 0) soma_str_put(b, sizeof b, &p, "route: fallo al activar\n");
                else if (route_test) {
                    uint64_t t0 = timer_get_uptime_ms(); unsigned long guard = 400000000UL;
                    while (timer_get_uptime_ms() - t0 < 50 && --guard) __asm__ volatile ("pause");
                    uint32_t eoi = apic_eoi_count(); uint64_t adv = timer_get_uptime_ms() - t0;
                    apic_route_off();
                    soma_str_put(b, sizeof b, &p, "Autotest enrutado IOAPIC (PIT por GSI "); soma_str_put_dec(b, sizeof b, &p, (uint64_t)rc.gsi[0]); soma_str_put(b, sizeof b, &p, "): ");
                    soma_str_put(b, sizeof b, &p, (eoi >= 30 && adv >= 30) ? "OK" : "FALLO"); soma_str_put(b, sizeof b, &p, " | ticks en 50 ms de espera: "); soma_str_put_dec(b, sizeof b, &p, adv);
                    soma_str_put(b, sizeof b, &p, " | IRQ entregadas por el LAPIC: "); soma_str_put_dec(b, sizeof b, &p, eoi); soma_str_put(b, sizeof b, &p, " | revertido al PIC\n");
                } else soma_str_put(b, sizeof b, &p, "route: ACTIVO (PIT y teclado por IOAPIC). 'apic route off' lo revierte\n");
            }
        } else soma_str_put(b, sizeof b, &p, "(usa 'apic test' | 'apic route test|on|off')\n");
    }
#else
    soma_str_put(b, sizeof b, &p, "apic: solo disponible en x86_64 (aarch64 usa GIC)\n");
#endif
    kprint(b);
    uint32_t q = 0;
    if (out_buf && max_out) { out_buf[0] = 0; soma_str_put(out_buf, max_out, &q, b); }
    return 1;
}

/* PARCHE 040: "ahci" detecta el controlador SATA, identifica el primer disco y lee su sector 0 (solo lectura, opt-in). */
static int cmd_ahci(const char *args, char *out_buf, uint32_t max_out)
{
    static char b[3072];
    int do_test = args && args[0] == 't' && args[1] == 'e' && args[2] == 's' && args[3] == 't';
    (void)do_test;
    int do_read = args && args[0] == 'r' && args[1] == 'e' && args[2] == 'a' && args[3] == 'd';
    uint64_t rd_lba = 0;
    if (do_read) { const char *w = args + 4; while (*w == ' ') w++; while (*w >= '0' && *w <= '9') rd_lba = rd_lba * 10 + (uint64_t)(*w++ - '0'); }
    uint32_t p = 0;
#if defined(__x86_64__)
    static struct ahci_info ai;
    int r = ahci_probe(&ai);
    if (ai.found) {
        soma_str_put(b, sizeof b, &p, "AHCI en PCI "); soma_str_put_dec(b, sizeof b, &p, ai.bus); soma_str_putc(b, sizeof b, &p, ':'); soma_str_put_dec(b, sizeof b, &p, ai.slot); soma_str_putc(b, sizeof b, &p, '.'); soma_str_put_dec(b, sizeof b, &p, ai.fn);
        soma_str_put(b, sizeof b, &p, " ABAR 0x"); soma_str_put_hex(b, sizeof b, &p, ai.abar, 8, 1); soma_str_put(b, sizeof b, &p, " version 0x"); soma_str_put_hex(b, sizeof b, &p, ai.vs, 8, 1);
        soma_str_put(b, sizeof b, &p, " puertos implementados: "); soma_str_put_dec(b, sizeof b, &p, (uint64_t)ai.nports_impl); soma_str_put(b, sizeof b, &p, " | CAP: ranuras "); soma_str_put_dec(b, sizeof b, &p, ((ai.cap >> 8) & 0x1F) + 1);
        soma_str_put(b, sizeof b, &p, (ai.cap >> 31) ? ", 64 bits\n" : ", 32 bits\n");
        for (int n = 0; n < 32; n++)
            if (ai.pi & (1u << n)) { soma_str_put(b, sizeof b, &p, "  puerto "); soma_str_put_dec(b, sizeof b, &p, (uint64_t)n); soma_str_put(b, sizeof b, &p, ": "); soma_str_put(b, sizeof b, &p, ai.port_state[n] == 1 ? "disco ATA" : ai.port_state[n] == 2 ? "ATAPI (optico)" : ai.port_state[n] == 3 ? "otro" : "sin dispositivo"); soma_str_putc(b, sizeof b, &p, '\n'); }
    }
    if (r == 0) {
        soma_str_put(b, sizeof b, &p, "Disco (puerto "); soma_str_put_dec(b, sizeof b, &p, (uint64_t)ai.port); soma_str_put(b, sizeof b, &p, "): "); soma_str_put(b, sizeof b, &p, ai.model);
        soma_str_put(b, sizeof b, &p, " | "); soma_str_put_dec(b, sizeof b, &p, ai.sectors / 2048); soma_str_put(b, sizeof b, &p, " MiB"); soma_str_put(b, sizeof b, &p, ai.lba48 ? " | LBA48" : " | LBA28");
        soma_str_put(b, sizeof b, &p, "\nSector 0 leido por DMA: ");
        for (int i = 0; i < 16; i++) soma_str_putc(b, sizeof b, &p, (ai.sector0[i] >= 32 && ai.sector0[i] < 127) ? (char)ai.sector0[i] : '.');
        soma_str_put(b, sizeof b, &p, "\nAHCI: OK\n");
        if (do_test) {
            static struct ahci_selftest st;
            int tr = ahci_selftest(&st);
            soma_str_put(b, sizeof b, &p, "Autotest E/S: ");
            if (!st.allowed) soma_str_put(b, sizeof b, &p, "OMITIDO (solo se escribe en el disco de prueba QEMU con firma SOMASATA)\n");
            else {
                soma_str_put(b, sizeof b, &p, tr == 0 ? "OK" : "FALLO");
                soma_str_put(b, sizeof b, &p, " | escritura "); soma_str_put(b, sizeof b, &p, st.wrote_ok ? "ok" : "NO");
                soma_str_put(b, sizeof b, &p, ", verificacion "); soma_str_put(b, sizeof b, &p, st.verify_ok ? "ok" : "NO");
                soma_str_put(b, sizeof b, &p, ", restauracion "); soma_str_put(b, sizeof b, &p, st.restore_ok ? "ok" : "NO");
                soma_str_put(b, sizeof b, &p, ", sector 0 intacto "); soma_str_put(b, sizeof b, &p, st.sector0_ok ? "si" : "NO");
                soma_str_put(b, sizeof b, &p, "\nLectura secuencial: "); soma_str_put_dec(b, sizeof b, &p, st.read_kib); soma_str_put(b, sizeof b, &p, " KiB en "); soma_str_put_dec(b, sizeof b, &p, st.read_ms); soma_str_put(b, sizeof b, &p, " ms");
                if (tr != 0) { soma_str_put(b, sizeof b, &p, " | "); soma_str_put(b, sizeof b, &p, ahci_err_str(st.err)); }
                soma_str_putc(b, sizeof b, &p, '\n');
            }
        } else if (do_read) {
            static uint8_t sec[512];
            int rr = ahci_read(rd_lba, 1, sec);
            if (rr != 0) { soma_str_put(b, sizeof b, &p, "read: "); soma_str_put(b, sizeof b, &p, ahci_err_str(rr)); soma_str_putc(b, sizeof b, &p, '\n'); }
            else {
                const char hx[] = "0123456789ABCDEF";
                for (int row = 0; row < 4; row++) {
                    soma_str_put(b, sizeof b, &p, "  LBA "); soma_str_put_dec(b, sizeof b, &p, rd_lba); soma_str_putc(b, sizeof b, &p, '+'); soma_str_put_dec(b, sizeof b, &p, (uint64_t)row * 16); soma_str_put(b, sizeof b, &p, ": ");
                    for (int i = 0; i < 16; i++) { uint8_t v = sec[row * 16 + i]; soma_str_putc(b, sizeof b, &p, hx[v >> 4]); soma_str_putc(b, sizeof b, &p, hx[v & 15]); soma_str_putc(b, sizeof b, &p, ' '); }
                    for (int i = 0; i < 16; i++) { uint8_t v = sec[row * 16 + i]; soma_str_putc(b, sizeof b, &p, (v >= 32 && v < 127) ? (char)v : '.'); }
                    soma_str_putc(b, sizeof b, &p, '\n');
                }
            }
        } else soma_str_put(b, sizeof b, &p, "(usa 'ahci test' | 'ahci read <lba>')\n");
    } else {
        soma_str_put(b, sizeof b, &p, "AHCI: FALLO - "); soma_str_put(b, sizeof b, &p, ahci_err_str(r)); soma_str_putc(b, sizeof b, &p, '\n');
    }
#else
    soma_str_put(b, sizeof b, &p, "ahci: solo disponible en x86_64\n");
#endif
    kprint(b);
    uint32_t q = 0;
    if (out_buf && max_out) { out_buf[0] = 0; soma_str_put(out_buf, max_out, &q, b); }
    return 1;
}

/* PARCHE 043: "nvme" inicializa el controlador NVMe, identifica el disco y lee su sector 0; nvme test | nvme read <lba>. */
static int cmd_nvme(const char *args, char *out_buf, uint32_t max_out)
{
    static char b[3072];
    uint32_t p = 0;
#if defined(__x86_64__)
    int do_test = args && args[0] == 't' && args[1] == 'e' && args[2] == 's' && args[3] == 't';
    int do_read = args && args[0] == 'r' && args[1] == 'e' && args[2] == 'a' && args[3] == 'd';
    uint64_t rd_lba = 0;
    if (do_read) { const char *w = args + 4; while (*w == ' ') w++; while (*w >= '0' && *w <= '9') rd_lba = rd_lba * 10 + (uint64_t)(*w++ - '0'); }
    static struct nvme_info ni;
    int r = nvme_probe(&ni);
    if (ni.found) {
        soma_str_put(b, sizeof b, &p, "NVMe en PCI "); soma_str_put_dec(b, sizeof b, &p, ni.bus); soma_str_putc(b, sizeof b, &p, ':'); soma_str_put_dec(b, sizeof b, &p, ni.slot); soma_str_putc(b, sizeof b, &p, '.'); soma_str_put_dec(b, sizeof b, &p, ni.fn);
        soma_str_put(b, sizeof b, &p, " BAR0 0x"); soma_str_put_hex(b, sizeof b, &p, (uint32_t)(ni.bar >> 32), 8, 1); soma_str_put_hex(b, sizeof b, &p, (uint32_t)ni.bar, 8, 1);
        soma_str_put(b, sizeof b, &p, " version 0x"); soma_str_put_hex(b, sizeof b, &p, ni.vs, 8, 1); soma_str_put(b, sizeof b, &p, " | colas hasta "); soma_str_put_dec(b, sizeof b, &p, ni.mqes); soma_str_putc(b, sizeof b, &p, '\n');
    }
    if (r == 0) {
        soma_str_put(b, sizeof b, &p, "Disco: "); soma_str_put(b, sizeof b, &p, ni.model); soma_str_put(b, sizeof b, &p, " (serie "); soma_str_put(b, sizeof b, &p, ni.serial); soma_str_put(b, sizeof b, &p, ") | ");
        soma_str_put_dec(b, sizeof b, &p, ni.sectors / 2048); soma_str_put(b, sizeof b, &p, " MiB | sector de "); soma_str_put_dec(b, sizeof b, &p, ni.lba_size);
        soma_str_put(b, sizeof b, &p, "\nSector 0 leido por DMA: ");
        for (int i = 0; i < 16; i++) soma_str_putc(b, sizeof b, &p, (ni.sector0[i] >= 32 && ni.sector0[i] < 127) ? (char)ni.sector0[i] : '.');
        soma_str_put(b, sizeof b, &p, "\nNVMe: OK\n");
        if (do_test) {
            static struct nvme_selftest st;
            int tr = nvme_selftest(&st);
            soma_str_put(b, sizeof b, &p, "Autotest E/S: ");
            if (!st.allowed) soma_str_put(b, sizeof b, &p, "OMITIDO (solo se escribe en el disco de prueba QEMU con firma SOMANVME)\n");
            else {
                soma_str_put(b, sizeof b, &p, tr == 0 ? "OK" : "FALLO");
                soma_str_put(b, sizeof b, &p, " | escritura "); soma_str_put(b, sizeof b, &p, st.wrote_ok ? "ok" : "NO");
                soma_str_put(b, sizeof b, &p, ", verificacion "); soma_str_put(b, sizeof b, &p, st.verify_ok ? "ok" : "NO");
                soma_str_put(b, sizeof b, &p, ", restauracion "); soma_str_put(b, sizeof b, &p, st.restore_ok ? "ok" : "NO");
                soma_str_put(b, sizeof b, &p, ", sector 0 intacto "); soma_str_put(b, sizeof b, &p, st.sector0_ok ? "si" : "NO");
                soma_str_put(b, sizeof b, &p, "\nLectura secuencial: "); soma_str_put_dec(b, sizeof b, &p, st.read_kib); soma_str_put(b, sizeof b, &p, " KiB en "); soma_str_put_dec(b, sizeof b, &p, st.read_ms); soma_str_put(b, sizeof b, &p, " ms");
                if (tr != 0) { soma_str_put(b, sizeof b, &p, " | "); soma_str_put(b, sizeof b, &p, nvme_err_str(st.err)); }
                soma_str_putc(b, sizeof b, &p, '\n');
            }
        } else if (do_read) {
            static uint8_t sec[512];
            int rr = nvme_read(rd_lba, 1, sec);
            if (rr != 0) { soma_str_put(b, sizeof b, &p, "read: "); soma_str_put(b, sizeof b, &p, nvme_err_str(rr)); soma_str_putc(b, sizeof b, &p, '\n'); }
            else {
                const char hx[] = "0123456789ABCDEF";
                for (int row = 0; row < 4; row++) {
                    soma_str_put(b, sizeof b, &p, "  LBA "); soma_str_put_dec(b, sizeof b, &p, rd_lba); soma_str_putc(b, sizeof b, &p, '+'); soma_str_put_dec(b, sizeof b, &p, (uint64_t)row * 16); soma_str_put(b, sizeof b, &p, ": ");
                    for (int i = 0; i < 16; i++) { uint8_t v = sec[row * 16 + i]; soma_str_putc(b, sizeof b, &p, hx[v >> 4]); soma_str_putc(b, sizeof b, &p, hx[v & 15]); soma_str_putc(b, sizeof b, &p, ' '); }
                    for (int i = 0; i < 16; i++) { uint8_t v = sec[row * 16 + i]; soma_str_putc(b, sizeof b, &p, (v >= 32 && v < 127) ? (char)v : '.'); }
                    soma_str_putc(b, sizeof b, &p, '\n');
                }
            }
        } else soma_str_put(b, sizeof b, &p, "(usa 'nvme test' | 'nvme read <lba>')\n");
    } else {
        soma_str_put(b, sizeof b, &p, "NVMe: FALLO - "); soma_str_put(b, sizeof b, &p, nvme_err_str(r)); soma_str_putc(b, sizeof b, &p, '\n');
    }
#else
    (void)args;
    soma_str_put(b, sizeof b, &p, "nvme: solo disponible en x86_64\n");
#endif
    kprint(b);
    uint32_t q = 0;
    if (out_buf && max_out) { out_buf[0] = 0; soma_str_put(out_buf, max_out, &q, b); }
    return 1;
}

/* PARCHE 046: "usb" inicializa el controlador xHCI (USB 3), reinicia los puertos con dispositivo y lee sus descriptores. */
#if defined(__x86_64__) || defined(__aarch64__)
static void usb_hid_print(char *b, uint32_t m, uint32_t *p, const struct xhci_hid_status *h)
{
    soma_str_put(b, m, p, "USB HID: "); soma_str_put(b, m, p, h->active ? "ACTIVO" : "inactivo");
    soma_str_put(b, m, p, " | teclados "); soma_str_put_dec(b, m, p, h->nkbd); soma_str_put(b, m, p, " | ratones "); soma_str_put_dec(b, m, p, h->nmouse); soma_str_put(b, m, p, " | mandos "); soma_str_put_dec(b, m, p, h->npad);   /* SOMA_382_MANDOS */
    soma_str_put(b, m, p, " | tactiles "); soma_str_put_dec(b, m, p, h->ntactil);   /* SOMA_617_TACTIL */
    soma_str_put(b, m, p, " | informes "); soma_str_put_dec(b, m, p, h->reports); soma_str_put(b, m, p, " | scancodes "); soma_str_put_dec(b, m, p, h->keys);
    soma_str_put(b, m, p, " | movimientos de raton "); soma_str_put_dec(b, m, p, h->mouse_ev); soma_str_put(b, m, p, " | errores "); soma_str_put_dec(b, m, p, h->errors); soma_str_put(b, m, p, " | recuperados "); soma_str_put_dec(b, m, p, h->recovered);
    soma_str_putc(b, m, p, '\n');
}
#endif

/* PARCHE 071: "gpio" - pines del RP1 (Pi 5) */
static int cmd_gpio(const char *args, char *out_buf, uint32_t max_out)
{
#if defined(PLATFORM_rpi5)
    (void)rp1_gpio_run(args, out_buf, max_out);
    kprint(out_buf);
#else
    (void)args; (void)max_out;
    if (out_buf) { out_buf[0] = 0; }
    kprint("gpio: solo en la Pi 5 (RP1)\n");
#endif
    return 1;
}

/* PARCHE 079: "wifi" (Wi-Fi de la Pi 5, fase 1: bus SDIO y firmware) y "placa" */
static int cmd_wifi(const char *args, char *out_buf, uint32_t max_out)
{
    if (out_buf) out_buf[0] = 0;
    if (agent_dispatch_mode) {                    /* SOMA_193: un agente consulta la WiFi, pero no cambia de red (podria llevar el equipo al punto de acceso de un atacante) */
        const char *a = args ? args : ""; while (*a == ' ') a++;
        if (*a && !shell_starts_with(a, "buscar") && !shell_starts_with(a, "guardadas") && !shell_starts_with(a, "registro") && !shell_starts_with(a, "log") && !shell_starts_with(a, "firmware")) {
            kprint("[SEGURIDAD AGENTE] wifi: los agentes solo pueden consultar (wifi, wifi buscar, wifi guardadas, wifi registro).\n");
            if (out_buf && max_out) { uint32_t pp = 0; soma_str_put(out_buf, max_out, &pp, "AGENT_DENIED: los agentes no pueden cambiar la conexion WiFi"); }
            return 1;
        }
    }
#ifdef __aarch64__
    wifi_command(args ? args : "");
#else
    { extern void iwl_command(const char *args); iwl_command(args ? args : ""); }   /* SOMA_175A_T480S: Intel 8265 */
#endif
    return 1;
}
/* SOMA_176A: "tls <url>": prueba el HTTPS directo (TLS 1.3 propio) sin navegador */
static int cmd_tls(const char *args, char *out_buf, uint32_t max_out)
{
    if (agent_net_denied("tls", args, out_buf, max_out)) return 1;   /* SOMA_193 */
    (void)max_out; if (out_buf) out_buf[0] = 0;
    while (args && *args == ' ') args++;
    if (!args || !*args || shell_starts_with(args, "estado")) {           /* SOMA_194 */
        struct tls_trust_info ti; tls_trust_get_info(&ti);
        kprint("TLS 1.3 del nucleo: verificacion de certificados "); kprint(ti.verify ? "ACTIVA" : "DESACTIVADA (soma.tlsverificar=off): cifrado sin comprobar con quien se habla");
        kprint("\n  autoridades de confianza: "); kprint_dec(ti.roots); kprint(" de fabrica (Mozilla) + "); kprint_dec((uint32_t)ti.user); kprint(" del usuario (/etc/tls_confianza.pem)");
        kprint("\n  reloj: "); if (ti.now) { kprint("correcto (se comprueban las fechas de los certificados)"); } else kprint("SIN PONER: no se comprueban las fechas de los certificados");
        kprint("\nuso: tls <url>   (ej. tls https://example.com/)   HTTPS directo; dice por que falla un certificado\n");
        return 1;
    }
    static struct wn_req rq; static struct wn_resp rs;
    memset(&rq, 0, sizeof rq); memset(&rs, 0, sizeof rs);
    rq.url = args; rq.timeout_ms = 20000; rq.max_body = 300000;
    kprint("tls: pidiendo "); kprint(args); kprint(wn_https_unverified() ? " (HTTPS directo, certificado SIN verificar: soma.tlsverificar=off)\n" : " (HTTPS directo con certificado verificado, o por la pasarela del anfitrion en QEMU)\n");
    int r = wn_fetch_isolated(&rq, &rs);           /* SOMA_317_DESCARGAS_AISLADAS: el mismo TLS que el agente y "descargar" (netsvc, ring 3) */
    if (r != 0) {
        kprint("tls: fallo: "); kprint(rs.err);
#ifndef __x86_64__
        { const char *e = wn_tls_last_error(); if (e[0]) { kprint(" | "); kprint(e); } }      /* aarch64: el cliente del nucleo */
#endif
        kprint("\n"); wn_free_isolated(&rs); return 1;
    }
    kprint("tls: HTTP "); kprint_dec((uint32_t)rs.status); kprint(" | "); kprint(rs.ctype); kprint(" | "); kprint_dec(rs.len); kprint(" bytes | redirecciones "); kprint_dec((uint32_t)rs.redirects); kprint(rs.via_gateway ? " | por la pasarela\n" : " | directo\n");
    char t[161]; uint32_t k = 0; for (uint32_t i = 0; i < rs.len && k < 160; i++) { char c = rs.body[i]; t[k++] = (c >= 32 && c < 127) ? c : ' '; } t[k] = 0;
    kprint("tls: "); kprint(t); kprint("\n");
    wn_free_isolated(&rs);
    return 1;
}
static int cmd_placa(const char *args, char *out_buf, uint32_t max_out)
{
    (void)args; (void)max_out;
    if (out_buf) out_buf[0] = 0;
#ifdef __aarch64__
    board_print();
#else
    kprint("placa: PC x86_64 (sin firmware de Raspberry Pi)\n");
#endif
    return 1;
}

/* PARCHE 082: "cpus" - nucleos del procesador y prueba de calculo en paralelo */
#define CPUS_BUF (256 * 1024)
static uint8_t *cpus_buf;            /* SOMA_175C: en el montón al usarse (256 KiB menos en la imagen del kernel, que no puede pasar de 14 MiB) */
struct cpus_job { uint32_t rounds; uint8_t out[16][20]; };   /* SOMA_159_T480S: 16 (antes 4, el maximo de la Pi 5: con 8 nucleos se desbordaba) */
static void cpus_part(int idx, int n, void *arg)
{
    struct cpus_job *j = (struct cpus_job *)arg;
    /* trabajo total fijo (rounds pasadas de SHA-1 sobre el buffer), repartido por trozos del buffer */
    uint32_t a = (uint32_t)((uint64_t)CPUS_BUF * (uint32_t)idx / (uint32_t)n), b = (uint32_t)((uint64_t)CPUS_BUF * (uint32_t)(idx + 1) / (uint32_t)n);
    uint8_t h[20] = { 0 };
    for (uint32_t r = 0; r < j->rounds; r++) { struct sha1_ctx c; sha1_init(&c); sha1_update(&c, h, 20); sha1_update(&c, cpus_buf + a, b - a); sha1_final(&c, h); }
    for (int i = 0; i < 20; i++) j->out[idx][i] = h[i];
}
#include "fb_simd.h"
extern uint64_t fb_parallel_rects(void);
static int cmd_cpus(const char *args, char *out_buf, uint32_t max_out)
{
    (void)max_out;
    if (out_buf) out_buf[0] = 0;
    while (args && *args == ' ') args++;
    if (args && args[0] == '1' && !args[1]) { smp_set_enabled(0); kprint("cpus: solo el nucleo 0 (vuelve con 'cpus todos')\n"); return 1; }
    if (args && args[0] == 't') { smp_set_enabled(1); kprint("cpus: todos los nucleos disponibles\n"); }
    if (args && args[0] == 'p') {
        if (!cpus_buf) cpus_buf = (uint8_t *)kmalloc(CPUS_BUF);
        if (!cpus_buf) { kprint("cpus: sin memoria para la prueba\n"); return 1; }
        for (uint32_t i = 0; i < CPUS_BUF; i++) cpus_buf[i] = (uint8_t)(i * 2654435761u >> 24);
        struct cpus_job j; j.rounds = 24;
        uint32_t t1 = 0, tn = 0;
        for (int pass = 0; pass < 2; pass++) {
            int n = pass ? smp_cpus() : 1;
            if (pass && n == 1) break;
            uint64_t t0 = timer_ticks;
            int used = smp_parallel_n(cpus_part, &j, n);
            uint32_t t = (uint32_t)(timer_ticks - t0);
            if (pass) tn = t; else t1 = t;
            kprint("  "); kprint_dec((uint32_t)used); kprint(used == 1 ? " nucleo:  " : " nucleos: "); kprint_dec(t); kprint(" ms  (SHA-1 de ");
            kprint_dec(CPUS_BUF / 1024 * j.rounds / 1024); kprint(" MiB)\n");
        }
        if (smp_cpus() > 1 && tn) { uint32_t x10 = t1 * 10 / tn; kprint("  aceleracion: x"); kprint_dec(x10 / 10); kprint(","); kprint_dec(x10 % 10); kprint("\n"); }
        else if (smp_cpus() == 1) kprint("  (solo hay un nucleo disponible)\n");
        return 1;
    }
    kprint("Nucleos: "); kprint_dec((uint32_t)smp_cpus()); kprint(" en uso | "); kprint(smp_method()); kprint(smp_enabled() ? "\n" : " | reparto apagado ('cpus todos')\n");
#ifdef __x86_64__
    /* SOMA_159_T480S: hasta 16 nucleos; el identificador es el del LAPIC (en el T480s: 0..7, dos hilos por nucleo fisico) */
    kprint("  el firmware declara "); kprint_dec((uint32_t)smp_found()); kprint(" procesadores");
    if (smp_cpus() > 1) { kprint(" | trampolin 0x"); kprint_hex32(smp_tramp_addr()); }
    else { kprint(" | "); kprint(smp_why()); }
    kprint("\n");
    for (int i = 0; i < 16; i++) {
        struct smp_core_info c;
        if (smp_core_info(i, &c) != 0) break;
        if (i > 0 && !c.online) continue;
        kprint("  nucleo "); if (i < 10) kprint(" "); kprint_dec((uint32_t)i); kprint(i == 0 ? "  sistema + calculo" : "  calculo          ");
        kprint("  APIC "); kprint_dec(c.mpidr); kprint("  trabajos "); kprint_dec((uint32_t)c.jobs); kprint("  ocupado "); kprint_dec((uint32_t)c.busy_ticks); kprint(" ms");
        if (i > 0) { kprint("  despertares "); kprint_dec((uint32_t)smp_core_wakes(i)); kprint("  arranque "); kprint_dec(smp_core_boot_ms(i)); kprint(" ms"); }
        kprint("\n");
    }
    { uint32_t pf = smp_user_pf_servidos();                         /* SOMA_867_HILOS_MEMORIA */
      if (pf) { kprint("  peticiones de paginas nuevas servidas a hilos de calculo (hasta 16 paginas cada una): "); kprint_dec(pf); kprint("\n"); } }
    { int np = smp_np_cuantos();                                     /* SOMA_871_NUCLEO_PROPIO */
      if (np) { kprint("  procesos con nucleo propio (navegador, video, IA, voz, js, python): "); kprint_dec((uint32_t)np); kprint("\n"); } }
#else
    for (int i = 0; i < 4; i++) {
        struct smp_core_info c;
        if (smp_core_info(i, &c) != 0) break;
        if (i > 0 && !c.online) continue;
        kprint("  nucleo "); kprint_dec((uint32_t)i); kprint(i == 0 ? "  sistema + calculo" : "  calculo          ");
        kprint("  MPIDR 0x"); kprint_hex32(c.mpidr); kprint("  trabajos "); kprint_dec((uint32_t)c.jobs); kprint("  ocupado "); kprint_dec((uint32_t)c.busy_ticks); kprint(" ms\n");
    }
#endif
    kprint("  volcados de pantalla repartidos: "); kprint_dec((uint32_t)fb_parallel_rects()); kprint("\n");
    kprint("  mezclas del escritorio: "); kprint(fb_simd ? fb_simd->nombre : "punto a punto"); kprint("\n");   /* SOMA_1635_DIBUJO_SIMD */
    kprint("uso: cpus | cpus prueba | cpus 1 | cpus todos\n");
    return 1;
}

/* PARCHE 081: "dhcp" - pide direccion al router (Wi-Fi o Ethernet de una red real) */
static int cmd_dhcp(const char *args, char *out_buf, uint32_t max_out)
{
    (void)args; (void)max_out;
    if (out_buf) out_buf[0] = 0;
    if (!net_init()) { kprint("dhcp: sin red\n"); return 1; }
    dhcp_run(1);
    return 1;
}

/* SOMA_170_T480S: "red": estado de la conexion (cable, movil por USB), direccion y tarjetas */
#ifdef __x86_64__
#include "e1000e.h"
#include "netmgr.h"
#endif
#include "tcp.h"   /* SOMA_446_RED_RAPIDA */
#include "imprime.h"                                     /* SOMA_600_IMPRESION */
#include "copias.h"                                      /* SOMA_605_COPIAS */
static int cmd_copia(const char *args, char *out_buf, uint32_t max_out) { int r = copia_cmd(args, out_buf, max_out); kprint(out_buf); kprint("\n"); return r; }
#include "permisos.h"                                    /* SOMA_604_PERMISOS */
static int cmd_permisos(const char *args, char *out_buf, uint32_t max_out)
{
    struct tcb *t = thread_current();                             /* el agente no se da permisos a si mismo */
    if (t && t->agent_mode && args && *args && !(args[0] == 'e')) { uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "Los permisos solo los cambia la persona (Ajustes > Privacidad)."); kprint(out_buf); kprint("\n"); return 1; }
    int r = perm_cmd(args, out_buf, max_out); kprint(out_buf); return r;
}
#include "registro.h"                                    /* SOMA_610_REGISTRO */
#include "buscador.h"                                    /* SOMA_612_BUSQUEDA */
#include "smb.h"                                         /* SOMA_613_SMB */
#include "mouse.h"                                       /* SOMA_617_TACTIL */
#include "huella.h"                                      /* SOMA_619_HUELLA */
#include "emoji.h"                                       /* SOMA_620_EMOJI */
static int cmd_emoji(const char *args, char *out_buf, uint32_t max_out)
{
    (void)args; (void)out_buf; (void)max_out;
    emoji_selector_pedido = 1; gui_despierta();
    kprint("emoji: selector abierto ("); kprint_dec((uint32_t)emoji_n()); kprint(" emoji; tambien con Control+.)\n");
    return 1;
}
static int cmd_huella(const char *args, char *out_buf, uint32_t max_out) { return huella_cmd(args, out_buf, max_out); }
static int cmd_tactil(const char *args, char *out_buf, uint32_t max_out)
{
    (void)out_buf; (void)max_out;
    while (args && *args == ' ') args++;
    {   /* SOMA_910_TACTIL_DESLIZA: «tactil deslizar on|off» (se guarda en /etc/escritorio.conf) */
        extern void gui_tactil_desliza_pide(int on); extern int gui_tactil_desliza_on(void);
        const char *q = args; const char *w = "deslizar"; int k = 0;
        while (q && w[k] && q[k] == w[k]) k++;
        if (q && !w[k] && (q[k] == 0 || q[k] == ' ')) {
            q += k; while (*q == ' ') q++;
            if (q[0] == 'o' && q[1] == 'n') gui_tactil_desliza_pide(1);
            else if (q[0] == 'o' && q[1] == 'f') gui_tactil_desliza_pide(0);
            int on = (q[0] == 'o' && q[1] == 'n') ? 1 : (q[0] == 'o' && q[1] == 'f') ? 0 : gui_tactil_desliza_on();
            kprint(on ? "tactil: arrastrar un dedo desplaza el contenido (como en un iPad; tactil deslizar off para volver al arrastre)\n"
                      : "tactil: arrastrar un dedo arrastra con el boton izquierdo (tactil deslizar on para desplazar)\n");
            return 1;
        }
    }
    if (args && args[0] == 'd' && args[1] == 'e' && args[2] == 'd') {     /* SOMA_1334_PINZA: «tactil dedo X0 Y0 X1 Y1 [pasos]»: un dedo que se arrastra (para probar) */
        extern void mouse_tactil_prueba_dedo(int x0, int y0, int x1, int y1, int pasos);
        int v[5] = { 0, 0, 0, 0, 20 }, n = 0; const char *q = args; while (*q && *q != ' ') q++;
        while (n < 5) { while (*q == ' ') q++; if (*q < '0' || *q > '9') break; int k = 0; while (*q >= '0' && *q <= '9') k = k * 10 + (*q++ - '0'); v[n++] = k; }
        if (n < 4) { kprint("uso: tactil dedo X0 Y0 X1 Y1 [pasos]\n"); return 1; }
        mouse_tactil_prueba_dedo(v[0], v[1], v[2], v[3], v[4]); kprint("tactil: dedo hecho\n"); return 1;
    }
    if (args && args[0] == 'p' && args[1] == 'i') {                       /* SOMA_1334_PINZA: «tactil pinza X Y DE A [pasos [dx dy]]»: el gesto, sin pantalla tactil (para probarlo) */
        extern void mouse_tactil_prueba_pinza(int x, int y, int sep0, int sep1, int pasos, int dx, int dy); extern uint32_t mouse_tactil_pinzas(void); extern int browser_pinza_actual(void);
        int v[7] = { 0, 0, 100, 300, 20, 0, 0 }, n = 0; const char *q = args; while (*q && *q != ' ') q++;
        while (n < 7) { while (*q == ' ') q++; if (!*q) break; int neg = *q == '-', k = 0; if (neg) q++; if (*q < '0' || *q > '9') break; while (*q >= '0' && *q <= '9') k = k * 10 + (*q++ - '0'); v[n++] = neg ? -k : k; }
        if (n < 4) { kprint("uso: tactil pinza X Y DE A [pasos [dx dy]]   dos dedos alrededor de (X, Y) que pasan de DE px a A px de separacion\n"); return 1; }
        mouse_tactil_prueba_pinza(v[0], v[1], v[2], v[3], v[4], v[5], v[6]);
        kprint("tactil: pinza hecha; van "); kprint_dec(mouse_tactil_pinzas()); kprint("; el navegador queda al "); kprint_dec((uint32_t)browser_pinza_actual()); kprint(" %\n");
        return 1;
    }
    if (args && args[0] == 'o' && args[1] == 'n') { mouse_tactil_on = 1; kprint("tactil: activada\n"); return 1; }
    if (args && args[0] == 'o' && args[1] == 'f') { mouse_tactil_on = 0; kprint("tactil: desactivada (no se hace caso a la pantalla tactil)\n"); return 1; }
    uint32_t m, t, a, d, r; mouse_tactil_estad(&m, &t, &a, &d, &r);
    /* SOMA_637_TACTIL_REAL: «activada» era solo el interruptor; ahora se dice tambien si hay pantalla y si manda algo */
    int des = args && args[0] == 'd';                                   /* tactil descriptor */
    kprint("Atencion a la pantalla tactil: "); kprint(mouse_tactil_on ? "si (tactil off para no hacerle caso)" : "NO (tactil on para volver a hacerle caso)"); kprint("\n");
#if defined(__x86_64__) || defined(__aarch64__)
    { extern int xhci_tactil_diag(char *o, uint32_t cap, int con_descriptor); static char dg[8192]; xhci_tactil_diag(dg, sizeof dg, des); kprint(dg); }
#endif
    kprint("Fotogramas "); kprint_dec(m); kprint(" | toques "); kprint_dec(t); kprint(" | arrastres "); kprint_dec(a);
    kprint(" | clics derechos "); kprint_dec(d); kprint(" | muescas de rueda "); kprint_dec(r);
    kprint(" | deslizamientos "); kprint_dec(mouse_tactil_deslizes()); kprint("\n");   /* SOMA_910_TACTIL_DESLIZA */
    if (!des) kprint("Si algo no va: toca la pantalla, escribe «tactil descriptor» y manda lo que sale.\n");
    kprint("Gestos: tocar = clic; tocar y arrastrar = arrastrar; mantener 0,6 s o tocar con dos dedos = clic derecho; dos dedos arriba/abajo = desplazar;\n        separar o juntar dos dedos = ampliar o reducir (en el navegador).\n");
    {   extern int gui_tactil_desliza_on(void);                          /* SOMA_910_TACTIL_DESLIZA */
        if (gui_tactil_desliza_on())
            kprint("Dentro de Archivos, el navegador, Consolas y demas listas: arrastrar un dedo desplaza (tambien a los lados) y sigue solo al soltar;\n"
                   "mantener 0,6 s y soltar = clic derecho; mantener 0,6 s y arrastrar = seleccionar o llevar. tactil deslizar off lo quita.\n");
        else kprint("Desplazar con un dedo: apagado (tactil deslizar on).\n");
    }
    return 1;
}
static int cmd_smb(const char *args, char *out_buf, uint32_t max_out) { struct tcb *t = thread_current(); int r = smb_cmd(args, out_buf, max_out, t && t->agent_mode); kprint(out_buf); return r; }
static int cmd_buscar(const char *args, char *out_buf, uint32_t max_out) { int r = bus_cmd(args, out_buf, max_out); kprint(out_buf); return r; }
#include "cortafuegos.h"                                 /* SOMA_611_CORTAFUEGOS */
static int cmd_cortafuegos(const char *args, char *out_buf, uint32_t max_out)
{
    struct tcb *t = thread_current();                             /* el agente lo puede mirar, no cambiar */
    while (args && *args == ' ') args++;
    if (t && t->agent_mode && args && *args && args[0] != 'e' && args[0] != 'c') { uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "El cortafuegos solo lo cambia la persona (Red local > Conexiones)."); kprint(out_buf); kprint("\n"); return 1; }
    if (t && t->agent_mode && args && args[0] == 'c' && args[1] == 'i') { uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "El cortafuegos solo lo cambia la persona."); kprint(out_buf); kprint("\n"); return 1; }
    int r = cf_cmd(args, out_buf, max_out); kprint(out_buf); return r;
}
static int cmd_registro(const char *args, char *out_buf, uint32_t max_out) { int r = registro_cmd(args, out_buf, max_out); kprint(out_buf); return r; }
#include "avisos.h"                                      /* SOMA_609_AVISOS */
static int cmd_avisos(const char *args, char *out_buf, uint32_t max_out)
{
    struct tcb *t = thread_current();                             /* el agente puede leerlos, no apagarlos ni borrarlos */
    if (t && t->agent_mode && args && *args && args[0] != 'l' && !(args[0] == 'n' && args[1] == 'u')) { uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "Los avisos solo los borra o silencia la persona."); kprint(out_buf); kprint("\n"); return 1; }
    int r = avisos_cmd(args, out_buf, max_out); kprint(out_buf); return r;
}
#include "papelera.h"                                    /* SOMA_603_PAPELERA */
static int cmd_papelera(const char *args, char *out_buf, uint32_t max_out)
{
    int r = pap_cmd(args, out_buf, max_out);
    {   /* SOMA_653_DESHAZ: lo que se manda a la Papelera se puede deshacer */
        const char *a = args; while (*a == ' ') a++;
        const char *nm = dz_nombre_papelera(out_buf);
        if (nm && a[0] == 'm' && a[1] == 'u' && a[2] == 'e' && a[3] == 'v' && a[4] == 'e' && a[5] == ' ') {
            a += 6; while (*a == ' ') a++;
            deshaz_anota(DZ_PAPELERA, a, nm);
            uint32_t p = 0; while (out_buf[p]) p++;
            soma_str_put(out_buf, max_out, &p, "   (deshaz la devuelve)");
        }
    }
    kprint(out_buf); kprint("\n"); return r;
}
#include "accesib.h"                                     /* SOMA_601_ACCESIBILIDAD */
/* SOMA_602_PLANIFICADOR: "planificador": prioridades de los hilos y una prueba de latencia (un hilo interactivo que duerme 3 ms una y
 * otra vez mientras un programa de Python acapara la CPU en ring 3), con el planificador nuevo y con el de antes */
static volatile int g_lat_fin; static uint32_t g_lat_max, g_lat_sum, g_lat_n;
static void lat_hilo(void *a)
{
    (void)a;
    g_lat_max = g_lat_sum = g_lat_n = 0;
    uint64_t desde = timer_get_uptime_ms() + 400;                 /* sin contar el arranque del programa (cargarlo es trabajo del nucleo) */
    while (!g_lat_fin) {
        uint64_t t0 = timer_get_uptime_ms();
        thread_sleep(3);
        uint64_t d = timer_get_uptime_ms() - t0; uint32_t l = d > 3 ? (uint32_t)(d - 3) : 0;
        if (t0 < desde) continue;
        g_lat_sum += l; g_lat_n++; if (l > g_lat_max) g_lat_max = l;
    }
    g_lat_fin = 2;
}
static void lat_mide(int nuevo, uint32_t *media10, uint32_t *maxima)
{
    sched_prioridades = nuevo;
    g_lat_fin = 0;
    struct tcb *t = thread_create("lat_prueba", lat_hilo, 0);
    if (!t) { *media10 = *maxima = 0; return; }
    thread_set_prio(t, PRIO_INTERACTIVA);
#if defined(__x86_64__)
    static char o[256];
    static const char HOG[] = "i = 0\nwhile i < 4000000:\n    i += 1\n";
    (void)shell_python_source(0, HOG, sizeof HOG - 1, "", o, sizeof o, 6000);
#endif
    g_lat_fin = 1; while (g_lat_fin != 2) thread_sleep(5);
    *media10 = g_lat_n ? g_lat_sum * 10u / g_lat_n : 0; *maxima = g_lat_max;
    sched_prioridades = 1;
}
/* SOMA_868_USB_FLUIDO: "planificador usb [MiB]": la misma medida mientras un hilo normal escribe un archivo grande en Mi unidad
 * (el pendrive del que arranca SOMA en el portatil). Antes del 868, cada transferencia USB se esperaba dando vueltas sin ceder el
 * nucleo 0 y el escritorio se paraba mientras se grababa algo grande. */
#include "unidades.h"
static volatile int g_usb_fin; static int g_usb_err; static uint32_t g_usb_ms;
static uint32_t g_usb_mib = 32;
static int g_usb_disco;                                         /* SOMA_882_DISCO_FLUIDO: 1 = el disco del sistema (vfs), no Mi unidad */
static void usb_escritor(void *a)
{
    (void)a;
    if (g_usb_disco) {                                             /* SOMA_882_DISCO_FLUIDO: un archivo grande de una vez */
        static const char RD[] = "/.prueba_disco_882.bin";
        uint32_t n = g_usb_mib << 20; uint8_t *bd = (uint8_t *)kmalloc(n);
        g_usb_err = 0; g_usb_ms = 0;
        if (!bd) { g_usb_err = -12; g_usb_fin = 1; return; }
        for (uint32_t i = 0; i < n; i++) { bd[i] = (uint8_t)(i * 7u + (i >> 12)); if (!(i & 0xFFFF)) thread_preempt_point(); }   /* (preparar no cuenta) */
        uint64_t t0 = timer_get_uptime_ms();
        int r = vfs_write(RD, (const char *)bd, n);
        if (r < 0) g_usb_err = r;
        g_usb_ms = (uint32_t)(timer_get_uptime_ms() - t0);
        (void)vfs_delete(RD);
        kfree(bd);
        g_usb_fin = 1;
        return;
    }
    static const char RUTA[] = "/usuario/.prueba_usb_868.bin";
    uint8_t *b = (uint8_t *)kmalloc(1u << 20);
    g_usb_err = 0; g_usb_ms = 0;
    if (!b) { g_usb_err = -12; g_usb_fin = 1; return; }
    for (uint32_t i = 0; i < (1u << 20); i++) b[i] = (uint8_t)(i * 7u + (i >> 12));
    (void)unid_borrar(RUTA, 1);
    uint64_t t0 = timer_get_uptime_ms();
    for (uint32_t m = 0; m < g_usb_mib; m++) {
        b[0] = (uint8_t)m;
        int r = m == 0 ? unid_escribir(RUTA, b, 1u << 20, 1) : unid_anadir(RUTA, b, 1u << 20, 1);
        if (r < 0) { g_usb_err = r; break; }
    }
    g_usb_ms = (uint32_t)(timer_get_uptime_ms() - t0);
    (void)unid_borrar(RUTA, 1);
    kfree(b);
    g_usb_fin = 1;
}
static void usb_mide(char *out_buf, uint32_t max_out, uint32_t *p)
{
    if (!g_usb_disco && !unid_activa(0)) { soma_str_put(out_buf, max_out, p, "Mi unidad no esta disponible (hace falta el pendrive de SOMA)\n"); return; }
    g_lat_fin = 0; g_usb_fin = 0;
    uint32_t c0 = sched_preempt_count;
    struct tcb *t = thread_create("lat_prueba", lat_hilo, 0);
    if (!t) { soma_str_put(out_buf, max_out, p, "sin hilos\n"); return; }
    thread_set_prio(t, PRIO_INTERACTIVA);
    thread_sleep(450);                                              /* que empiece a medir (descarta sus primeros 400 ms) */
    if (!thread_create("usb_escribe", usb_escritor, 0)) g_usb_fin = 1;
    while (!g_usb_fin) thread_sleep(20);
    g_lat_fin = 1; while (g_lat_fin != 2) thread_sleep(5);
    uint32_t media10 = g_lat_n ? g_lat_sum * 10u / g_lat_n : 0;
    soma_str_put(out_buf, max_out, p, "Escribir "); soma_str_put_dec(out_buf, max_out, p, g_usb_mib);
    soma_str_put(out_buf, max_out, p, g_usb_disco ? " MiB en el disco del sistema: " : " MiB en Mi unidad (USB): ");
    if (g_usb_err) { soma_str_put(out_buf, max_out, p, "error "); soma_str_put_dec(out_buf, max_out, p, (uint32_t)-g_usb_err); soma_str_put(out_buf, max_out, p, "\n"); }
    else {
        soma_str_put_dec(out_buf, max_out, p, g_usb_ms); soma_str_put(out_buf, max_out, p, " ms (");
        uint32_t kbs = g_usb_ms ? (uint32_t)((uint64_t)g_usb_mib * 1024u * 1000u / g_usb_ms) : 0;
        soma_str_put_dec(out_buf, max_out, p, kbs); soma_str_put(out_buf, max_out, p, " KiB/s)\n");
    }
    soma_str_put(out_buf, max_out, p, "  retraso al despertar de un hilo interactivo mientras tanto: media ");
    soma_str_put_dec(out_buf, max_out, p, media10 / 10); soma_str_put(out_buf, max_out, p, "."); soma_str_put_dec(out_buf, max_out, p, media10 % 10);
    soma_str_put(out_buf, max_out, p, " ms, maxima "); soma_str_put_dec(out_buf, max_out, p, g_lat_max);
    soma_str_put(out_buf, max_out, p, " ms (despertares: "); soma_str_put_dec(out_buf, max_out, p, g_lat_n);
    soma_str_put(out_buf, max_out, p, ", rodajas cedidas: "); soma_str_put_dec(out_buf, max_out, p, sched_preempt_count - c0); soma_str_put(out_buf, max_out, p, ")\n");
}
/* SOMA_890_MEDIR_LECTURA: "planificador lectura [carpeta] [archivos]": lo que cuesta LEER del pendrive una carpeta grande (la de las
 * ROM) haciendo lo mismo que "Buscar ROM" de la Juegoteca, y lo que lo nota el resto del sistema. Un hilo de fondo lista la carpeta
 * (dos veces, como lib_lista_unid: contar y leer) y, de una muestra de archivos repartida por toda la lista, mira el tamano, lee la
 * cabecera y busca las 5 caratulas que podria tener al lado (jtc_lado_de). Mientras tanto: el hilo interactivo de siempre (duerme
 * 3 ms y mide cuanto llega tarde) y otro interactivo que cada 100 ms toca Mi unidad (como el escritorio al pintar una caratula) y
 * mide cuanto tarda. Al final, las cuentas del USB y de los cerrojos (xhci.h, usbdisk.h), que se ponen a cero al empezar.
 * "planificador usb cuentas [cero]": esas cuentas desde el arranque (o desde el cero), para medir cualquier cosa, como Buscar ROM. */
#if defined(__x86_64__)
#include "xhci.h"
#include "usbdisk.h"
#include "medida_us.h"
#include "medida_es.h"
#include "exfat.h"
#define LR_TOPE_MS 120000u                                       /* la muestra se corta a los 2 minutos (en el portatil, cada archivo puede costar segundos) */
static struct {
    char dir[200]; uint32_t muestra;
    volatile int fin; int err;
    uint32_t total, archivos, carpetas, paso, hechos, cortado;
    uint64_t c_listar; struct xhci_msc_cuentas u_listar, u_arch;
    struct me_acum arch, rom, car;                               /* ciclos por archivo: todo, la ROM (tamano y cabecera), las caratulas */
    struct me_acum toque;                                        /* ciclos que tarda el hilo interactivo en tocar Mi unidad */
    uint64_t c_arch;
} g_lr;
static void lr_ruta(char *o, uint32_t cap, const char *dir, const char *nom, const char *ext)
{
    uint32_t p = 0;
    soma_str_put(o, cap, &p, dir); if (p && o[p - 1] != '/') soma_str_put(o, cap, &p, "/"); soma_str_put(o, cap, &p, nom);
    if (ext) {                                                   /* nombre sin su extension + ext */
        uint32_t k = p; while (k && o[k - 1] != '.' && o[k - 1] != '/') k--;
        if (k && o[k - 1] == '.') { p = k - 1; o[p] = 0; }
        soma_str_put(o, cap, &p, ext);
    }
}
static void lr_resta(struct xhci_msc_cuentas *d, const struct xhci_msc_cuentas *a, const struct xhci_msc_cuentas *b)
{
    d->lecturas = b->lecturas - a->lecturas; d->sect_leidos = b->sect_leidos - a->sect_leidos;
    d->escrituras = b->escrituras - a->escrituras; d->sect_escritos = b->sect_escritos - a->sect_escritos;
    d->ciclos_orden = b->ciclos_orden - a->ciclos_orden;
}
static void lr_hilo(void *x)
{
    (void)x;
    struct xhci_msc_cuentas c0, c1, c2;
    xhci_msc_cuentas(&c0);
    uint64_t t0 = mus_ciclos();
    int tot = 0, n = 0;
    struct exfat_dirent *d = 0;
    if (unid_listar(g_lr.dir, 0, 0, &tot) < 0) g_lr.err = 1;
    else if (tot > 0) {
        int cap = tot + 16 < 20000 ? tot + 16 : 20000;
        d = (struct exfat_dirent *)kmalloc((size_t)cap * sizeof *d);
        if (!d) g_lr.err = 2; else if ((n = unid_listar(g_lr.dir, d, cap, &tot)) < 0) { g_lr.err = 1; n = 0; }
    }
    g_lr.c_listar = mus_ciclos() - t0;
    xhci_msc_cuentas(&c1); lr_resta(&g_lr.u_listar, &c0, &c1);
    g_lr.total = (uint32_t)tot;
    for (int i = 0; i < n; i++) { if (d[i].is_dir) g_lr.carpetas++; else if (d[i].name[0] != '.') g_lr.archivos++; }
    g_lr.paso = me_paso(g_lr.archivos, g_lr.muestra);
    static const char *const X[] = { ".png", ".jpg", ".jpeg", ".webp", ".gif" };   /* los de jtc_lado_de */
    uint64_t ta = mus_ciclos(), tope = tsc_ticks_per_ms > 1000u ? tsc_ticks_per_ms * LR_TOPE_MS : 2000000ull * LR_TOPE_MS;
    uint32_t k = 0;
    for (int i = 0; i < n && !g_lr.err; i++) {
        if (d[i].is_dir || d[i].name[0] == '.') continue;
        if (k++ % g_lr.paso) continue;
        if (mus_ciclos() - ta > tope) { g_lr.cortado = 1; break; }
        static char r[300]; static uint8_t cab[512];
        lr_ruta(r, sizeof r, g_lr.dir, d[i].name, 0);
        uint64_t a = mus_ciclos(), t = 0; int dd = 0;
        (void)unid_tam(r, &t, &dd);
        (void)unid_leer(r, 0, cab, sizeof cab);
        uint64_t b = mus_ciclos();
        for (unsigned j = 0; j < sizeof X / sizeof X[0]; j++) { lr_ruta(r, sizeof r, g_lr.dir, d[i].name, X[j]); if (unid_tam(r, &t, &dd) == 0) break; }
        uint64_t c = mus_ciclos();
        me_pon(&g_lr.arch, c - a); me_pon(&g_lr.rom, b - a); me_pon(&g_lr.car, c - b);
        g_lr.hechos++;
        thread_sleep(2);                                         /* como lib_anade_en tras una ROM nueva (no cuenta en lo de arriba) */
    }
    g_lr.c_arch = mus_ciclos() - ta;
    xhci_msc_cuentas(&c2); lr_resta(&g_lr.u_arch, &c1, &c2);
    if (d) kfree(d);
    g_lr.fin = 1;
}
static volatile int g_lr_toca;
static void lr_toque(void *x)
{
    (void)x;
    while (g_lr_toca == 1) {
        uint64_t a = mus_ciclos(), t = 0; int dd = 0;
        (void)unid_tam("/usuario", &t, &dd);                     /* la raiz: no busca en ninguna carpeta, solo espera su turno */
        me_pon(&g_lr.toque, mus_ciclos() - a);
        thread_sleep(100);
    }
    g_lr_toca = 3;
}
static void lr_ms(char *o, uint32_t cap, uint32_t *p, uint64_t ciclos) { me_fmt_ms(o, cap, p, mus_us(ciclos)); }
static void lr_cerrojo(char *o, uint32_t cap, uint32_t *p, const char *que, const struct usbdisk_cerrojo *c)
{
    soma_str_put(o, cap, p, "  cerrojo "); soma_str_put(o, cap, p, que); soma_str_put(o, cap, p, ": tomado ");
    soma_str_put_dec(o, cap, p, c->tomas); soma_str_put(o, cap, p, " veces, tenido en total "); lr_ms(o, cap, p, c->ciclos_tenido);
    soma_str_put(o, cap, p, " y como mucho "); lr_ms(o, cap, p, c->ciclos_tenido_max);
    if (c->quien_tenido[0]) { soma_str_put(o, cap, p, " ("); soma_str_put(o, cap, p, c->quien_tenido); soma_str_put(o, cap, p, ")"); }
    soma_str_put(o, cap, p, "; esperas: "); soma_str_put_dec(o, cap, p, c->esperas);
    soma_str_put(o, cap, p, ", la mas larga "); lr_ms(o, cap, p, c->ciclos_espera_max);
    soma_str_put(o, cap, p, "; de hilos interactivos: "); soma_str_put_dec(o, cap, p, c->esperas_inter);
    soma_str_put(o, cap, p, " ("); lr_ms(o, cap, p, c->ciclos_espera_inter); soma_str_put(o, cap, p, "), la mas larga ");
    lr_ms(o, cap, p, c->ciclos_espera_inter_max);
    if (c->quien_espera_inter[0]) { soma_str_put(o, cap, p, " ("); soma_str_put(o, cap, p, c->quien_espera_inter); soma_str_put(o, cap, p, ")"); }
    soma_str_put(o, cap, p, "\n");
}
static void lr_usb(char *o, uint32_t cap, uint32_t *p)
{
    struct xhci_msc_cuentas u; xhci_msc_cuentas(&u);
    uint64_t ord = u.lecturas + u.escrituras + u.vaciados;
    soma_str_put(o, cap, p, "  ordenes USB: "); soma_str_put_dec(o, cap, p, u.lecturas); soma_str_put(o, cap, p, " lecturas (");
    soma_str_put_dec(o, cap, p, u.sect_leidos); soma_str_put(o, cap, p, " sectores), "); soma_str_put_dec(o, cap, p, u.escrituras);
    soma_str_put(o, cap, p, " escrituras ("); soma_str_put_dec(o, cap, p, u.sect_escritos); soma_str_put(o, cap, p, " sectores), ");
    soma_str_put_dec(o, cap, p, u.vaciados); soma_str_put(o, cap, p, " vaciados\n  esperando al pendrive: "); lr_ms(o, cap, p, u.ciclos_orden);
    soma_str_put(o, cap, p, " (media por orden "); lr_ms(o, cap, p, ord ? u.ciclos_orden / ord : 0);
    soma_str_put(o, cap, p, ", la mas larga "); lr_ms(o, cap, p, u.ciclos_orden_max);
    soma_str_put(o, cap, p, "); el pendrive ocupado por otro hilo: "); soma_str_put_dec(o, cap, p, u.esperas_cerrojo);
    soma_str_put(o, cap, p, " veces, la mas larga "); lr_ms(o, cap, p, u.ciclos_cerrojo_max); soma_str_put(o, cap, p, "\n");
    struct usbdisk_cerrojo cu, cg; usbdisk_cerrojos(&cu, &cg);
    lr_cerrojo(o, cap, p, "de las unidades", &cu);
    lr_cerrojo(o, cap, p, "del pendrive", &cg);
    {   uint32_t ti = 0, t = kmutex_traspasos(&ti);           /* SOMA_891_CERROJO_TURNO (desde el arranque) */
        soma_str_put(o, cap, p, "  cerrojos que pasaron al que esperaba (desde el arranque, todos): "); soma_str_put_dec(o, cap, p, t);
        soma_str_put(o, cap, p, ", a hilos interactivos "); soma_str_put_dec(o, cap, p, ti); soma_str_put(o, cap, p, "\n"); }
    for (int u = 0; u < 2; u++) {                                  /* SOMA_892_EXFAT_BLOQUES (desde que se monto) */
        int un = u ? UNID_MODELOS : UNID_USUARIO; uint32_t ac = 0, le = 0, bl = 0; unid_bloques(un, &ac, &le, &bl);
        if (!bl) continue;
        soma_str_put(o, cap, p, u ? "  carpetas y FAT de /modelos en memoria: " : "  carpetas y FAT de Mi unidad en memoria: ");
        soma_str_put_dec(o, cap, p, ac); soma_str_put(o, cap, p, " sectores servidos desde memoria, "); soma_str_put_dec(o, cap, p, le);
        soma_str_put(o, cap, p, " bloques de 32 KiB leidos (caben "); soma_str_put_dec(o, cap, p, bl); soma_str_put(o, cap, p, ")");
        uint32_t ih = 0, ir = 0; unid_indices(un, &ih, &ir);      /* SOMA_893_EXFAT_INDICE */
        soma_str_put(o, cap, p, "; nombres buscados por indice: "); soma_str_put_dec(o, cap, p, ir);
        soma_str_put(o, cap, p, " (indices de carpeta hechos: "); soma_str_put_dec(o, cap, p, ih); soma_str_put(o, cap, p, ")\n");
    }
}
static void lr_cero(void) { xhci_msc_cuentas_cero(); usbdisk_cerrojos_cero(); }
static void lr_mide(const char *args, char *o, uint32_t cap, uint32_t *p)
{
    const char *a = args; while (*a && *a != ' ') a++; while (*a == ' ') a++;
    g_lr.dir[0] = 0; g_lr.muestra = 200;
    if (*a == '/') { uint32_t k = 0; while (*a && *a != ' ' && k + 1 < sizeof g_lr.dir) g_lr.dir[k++] = *a++; g_lr.dir[k] = 0; while (*a == ' ') a++; }
    if (*a >= '0' && *a <= '9') { uint32_t v = 0; while (*a >= '0' && *a <= '9' && v < 100000u) v = v * 10u + (uint32_t)(*a++ - '0'); g_lr.muestra = v ? (v > 20000u ? 20000u : v) : 200; }
    uint64_t tt = 0; int dd = 0;
    if (!g_lr.dir[0]) {
        static const char *const D[] = { "/modelos/roms", "/usuario/roms" };
        for (unsigned i = 0; i < 2 && !g_lr.dir[0]; i++) if (unid_tam(D[i], &tt, &dd) == 0 && dd) { uint32_t k = 0; soma_str_put(g_lr.dir, sizeof g_lr.dir, &k, D[i]); }
        if (!g_lr.dir[0]) { soma_str_put(o, cap, p, "No encuentro /modelos/roms ni /usuario/roms: planificador lectura <carpeta del pendrive> [archivos]\n"); return; }
    } else if (unid_ruta(g_lr.dir, 0) < 0 || unid_tam(g_lr.dir, &tt, &dd) != 0 || !dd) {
        soma_str_put(o, cap, p, "Esa carpeta no esta en el pendrive de SOMA (Mi unidad o /modelos): "); soma_str_put(o, cap, p, g_lr.dir); soma_str_put(o, cap, p, "\n"); return;
    }
    char dir[200]; { uint32_t k = 0; soma_str_put(dir, sizeof dir, &k, g_lr.dir); }
    uint32_t muestra = g_lr.muestra;
    memset(&g_lr, 0, sizeof g_lr);
    { uint32_t k = 0; soma_str_put(g_lr.dir, sizeof g_lr.dir, &k, dir); } g_lr.muestra = muestra;
    lr_cero();
    g_lat_fin = 0; g_lr_toca = 1;
    uint32_t c0 = sched_preempt_count;
    struct tcb *t = thread_create("lat_prueba", lat_hilo, 0);
    if (!t) { soma_str_put(o, cap, p, "sin hilos\n"); return; }
    thread_set_prio(t, PRIO_INTERACTIVA);
    struct tcb *tq = thread_create("lat_unidad", lr_toque, 0);
    if (tq) thread_set_prio(tq, PRIO_INTERACTIVA); else g_lr_toca = 3;
    thread_sleep(450);                                              /* que empiece a medir (lat_hilo descarta sus primeros 400 ms) */
    struct tcb *tl = thread_create("lee_prueba", lr_hilo, 0);
    if (tl) thread_set_prio(tl, PRIO_FONDO); else g_lr.fin = 1;      /* como el hilo "roms" de la Juegoteca */
    while (!g_lr.fin) thread_sleep(20);
    if (g_lr_toca == 1) { g_lr_toca = 2; while (g_lr_toca != 3) thread_sleep(5); }
    g_lat_fin = 1; while (g_lat_fin != 2) thread_sleep(5);
    uint32_t media10 = g_lat_n ? g_lat_sum * 10u / g_lat_n : 0;
    soma_str_put(o, cap, p, "Leer del pendrive la carpeta "); soma_str_put(o, cap, p, g_lr.dir);
    if (g_lr.err) { soma_str_put(o, cap, p, g_lr.err == 2 ? ": sin memoria para la lista\n" : ": no se pudo listar\n"); return; }
    soma_str_put(o, cap, p, " (archivos: "); soma_str_put_dec(o, cap, p, g_lr.archivos);
    soma_str_put(o, cap, p, ", carpetas: "); soma_str_put_dec(o, cap, p, g_lr.carpetas); soma_str_put(o, cap, p, ")\n");
    soma_str_put(o, cap, p, "  listarla (contar y leer, como la Juegoteca): "); lr_ms(o, cap, p, g_lr.c_listar);
    soma_str_put(o, cap, p, ", "); soma_str_put_dec(o, cap, p, g_lr.u_listar.lecturas); soma_str_put(o, cap, p, " lecturas USB (");
    soma_str_put_dec(o, cap, p, g_lr.u_listar.sect_leidos); soma_str_put(o, cap, p, " sectores)\n");
    soma_str_put(o, cap, p, "  por archivo, como Buscar ROM (tamano, cabecera y 5 caratulas a su lado): ");
    soma_str_put_dec(o, cap, p, g_lr.hechos); soma_str_put(o, cap, p, " de "); soma_str_put_dec(o, cap, p, g_lr.archivos);
    soma_str_put(o, cap, p, " (1 de cada "); soma_str_put_dec(o, cap, p, g_lr.paso); soma_str_put(o, cap, p, g_lr.cortado ? "; cortado a los 2 minutos)\n" : ")\n");
    if (g_lr.hechos) {
        uint32_t h = g_lr.hechos;
        soma_str_put(o, cap, p, "    media "); lr_ms(o, cap, p, me_media(&g_lr.arch));
        soma_str_put(o, cap, p, " (la ROM "); lr_ms(o, cap, p, me_media(&g_lr.rom)); soma_str_put(o, cap, p, ", las caratulas "); lr_ms(o, cap, p, me_media(&g_lr.car));
        soma_str_put(o, cap, p, "), maxima "); lr_ms(o, cap, p, g_lr.arch.max);
        soma_str_put(o, cap, p, "; por archivo "); soma_str_put_dec(o, cap, p, g_lr.u_arch.lecturas / h);
        soma_str_put(o, cap, p, " lecturas USB y "); soma_str_put_dec(o, cap, p, g_lr.u_arch.sect_leidos / h); soma_str_put(o, cap, p, " sectores\n");
        uint64_t todo_s = mus_us(me_extrapola(g_lr.arch.suma, h, g_lr.archivos)) / 1000000u;
        soma_str_put(o, cap, p, "    los "); soma_str_put_dec(o, cap, p, g_lr.archivos); soma_str_put(o, cap, p, " archivos, como ROM nuevas: unos ");
        soma_str_put_dec(o, cap, p, todo_s); soma_str_put(o, cap, p, " s; como ya conocidas (solo las caratulas): unos ");
        soma_str_put_dec(o, cap, p, mus_us(me_extrapola(g_lr.car.suma, h, g_lr.archivos)) / 1000000u); soma_str_put(o, cap, p, " s\n");
    }
    soma_str_put(o, cap, p, "  un hilo interactivo que toca Mi unidad cada 100 ms: media "); lr_ms(o, cap, p, me_media(&g_lr.toque));
    soma_str_put(o, cap, p, ", maxima "); lr_ms(o, cap, p, g_lr.toque.max); soma_str_put(o, cap, p, " ("); soma_str_put_dec(o, cap, p, g_lr.toque.n); soma_str_put(o, cap, p, " veces)\n");
    soma_str_put(o, cap, p, "  retraso al despertar de un hilo interactivo mientras tanto: media ");
    soma_str_put_dec(o, cap, p, media10 / 10); soma_str_put(o, cap, p, "."); soma_str_put_dec(o, cap, p, media10 % 10);
    soma_str_put(o, cap, p, " ms, maxima "); soma_str_put_dec(o, cap, p, g_lat_max);
    soma_str_put(o, cap, p, " ms (despertares: "); soma_str_put_dec(o, cap, p, g_lat_n);
    soma_str_put(o, cap, p, ", rodajas cedidas: "); soma_str_put_dec(o, cap, p, sched_preempt_count - c0); soma_str_put(o, cap, p, ")\n");
    lr_usb(o, cap, p);
}
#endif
static int cmd_planificador(const char *args, char *out_buf, uint32_t max_out)
{
    uint32_t p = 0; while (args && *args == ' ') args++;
    if (args && args[0] == 'l' && args[1] == 'e' && args[2] == 'c') {                     /* SOMA_890_MEDIR_LECTURA */
#if defined(__x86_64__)
        if (!unid_activa(0)) soma_str_put(out_buf, max_out, &p, "Mi unidad no esta disponible (hace falta el pendrive de SOMA)\n");
        else lr_mide(args, out_buf, max_out, &p);
#else
        soma_str_put(out_buf, max_out, &p, "planificador lectura: solo en x86_64 (el pendrive por xHCI)\n");
#endif
        kprint(out_buf); return 1;
    }
    if (args && args[0] == 'u' && args[1] == 's' && args[2] == 'b' && args[3] == ' ') {     /* SOMA_890_MEDIR_LECTURA: usb cuentas [cero] */
        const char *v = args + 4; while (*v == ' ') v++;
        if (v[0] == 'c' && v[1] == 'u') {
#if defined(__x86_64__)
            while (*v && *v != ' ') v++;
            while (*v == ' ') v++;
            if (v[0] == 'c' && v[1] == 'e') { lr_cero(); soma_str_put(out_buf, max_out, &p, "Cuentas del pendrive a cero.\n"); }
            else { soma_str_put(out_buf, max_out, &p, "El pendrive desde el arranque (o desde planificador usb cuentas cero):\n"); lr_usb(out_buf, max_out, &p); }
#else
            soma_str_put(out_buf, max_out, &p, "planificador usb cuentas: solo en x86_64\n");
#endif
            kprint(out_buf); return 1;
        }
    }
    if (args && ((args[0] == 'u' && args[1] == 's' && args[2] == 'b') || (args[0] == 'd' && args[1] == 'i' && args[2] == 's' && args[3] == 'c' && args[4] == 'o'))) {   /* SOMA_868_USB_FLUIDO; SOMA_882: disco */
        g_usb_disco = args[0] == 'd';
        const char *v = args + (g_usb_disco ? 5 : 3); while (*v == ' ') v++;
        uint32_t n = 0; while (*v >= '0' && *v <= '9') n = n * 10u + (uint32_t)(*v++ - '0');
        g_usb_mib = n ? (n > (g_usb_disco ? 64u : 1024u) ? (g_usb_disco ? 64u : 1024u) : n) : (g_usb_disco ? 16u : 32u);
        usb_mide(out_buf, max_out, &p);
        kprint(out_buf); return 1;
    }
    if (args && args[0] == 'p') {
        uint32_t m0, x0, m1, x1;
        lat_mide(0, &m0, &x0);
        lat_mide(1, &m1, &x1);
        soma_str_put(out_buf, max_out, &p, "Retraso al despertar de un hilo interactivo con un programa acaparando la CPU:\n  antes (en turno): media ");
        soma_str_put_dec(out_buf, max_out, &p, m0 / 10); soma_str_put(out_buf, max_out, &p, "."); soma_str_put_dec(out_buf, max_out, &p, m0 % 10);
        soma_str_put(out_buf, max_out, &p, " ms, maxima "); soma_str_put_dec(out_buf, max_out, &p, x0);
        soma_str_put(out_buf, max_out, &p, " ms\n  ahora (prioridades): media "); soma_str_put_dec(out_buf, max_out, &p, m1 / 10); soma_str_put(out_buf, max_out, &p, ".");
        soma_str_put_dec(out_buf, max_out, &p, m1 % 10); soma_str_put(out_buf, max_out, &p, " ms, maxima "); soma_str_put_dec(out_buf, max_out, &p, x1); soma_str_put(out_buf, max_out, &p, " ms\n");
        kprint(out_buf); return 1;
    }
    if (args && args[0] == 'c') { const char *v = args; while (*v && *v != ' ') v++; while (*v == ' ') v++; sched_prioridades = (v[0] == 'o' && v[1] == 'f') ? 1 : 0; }
    uint64_t pp = 0, el = thread_sched_stats(&pp);
    soma_str_put(out_buf, max_out, &p, sched_prioridades ? "Planificador con prioridades (tiempo real, interactiva, normal, fondo) y apropiacion de los procesos.\n"
                                                       : "Planificador clasico (en turno), solo para comparar: planificador clasico off lo quita.\n");
    soma_str_put(out_buf, max_out, &p, "  elecciones: "); soma_str_put_dec(out_buf, max_out, &p, el);
    soma_str_put(out_buf, max_out, &p, ", la prioridad cambio el turno en "); soma_str_put_dec(out_buf, max_out, &p, pp);
    soma_str_put(out_buf, max_out, &p, "\n  la prioridad de cada hilo: orden hilos (columna PRIO). Pruebas: planificador prueba | planificador usb [MiB] | planificador lectura [carpeta] [archivos] | planificador usb cuentas [cero]\n");   /* SOMA_890 */
    kprint(out_buf);
    return 1;
}
static int cmd_accesibilidad(const char *args, char *out_buf, uint32_t max_out)
{
    int r = acc_cmd(args, out_buf, max_out);
    kprint(out_buf); kprint("\n");
    return r;
}
static int cmd_imprimir(const char *args, char *out_buf, uint32_t max_out)
{
    int r = imp_cmd(args, out_buf, max_out);
    kprint(out_buf); kprint("\n");
    return r;
}
static int cmd_red(const char *args, char *out_buf, uint32_t max_out)
{
    {   /* SOMA_437_RED: los equipos de la red local (red escanea | red equipos | red mapa | red nombre <n> <nombre>) */
        extern int red_cmd(const char *a, char *o, uint32_t cap);
        const char *a = args; while (a && *a == ' ') a++;
        if (a && shell_starts_with(a, "observatorio")) {   /* SOMA_1065_OBS_APP: abre el Observatorio ("red observatorio demo": con la casa inventada) */
            extern void gui_open_observatorio(void); extern void obs_srv_demo(int on); extern int gui_is_running(void);
            if (out_buf) out_buf[0] = 0;
            a += 12; while (*a == ' ') a++;
            if (shell_starts_with(a, "posicion")) {                  /* SOMA_1069_OBS_POSICION: los calculos de donde esta el equipo, en texto */
                extern void obs_srv_posicion_texto(char *o, uint32_t cap); char *t = (char *)kmalloc(3600);   /* SOMA_1075_OBS_HILOS: del monton, no fijo en la imagen */
                if (!t) return 1;
                obs_srv_posicion_texto(t, 3600); kprint(t[0] ? t : "red observatorio posicion: el Observatorio no esta abierto\n"); kfree(t); return 1;
            }
            if (shell_starts_with(a, "comprueba")) {                 /* SOMA_1076_OBS_GRABADORA: la comprobacion del equipo, desde la consola */
                extern void obs_srv_comprueba(void); extern int obs_srv_on(void);
                if (!obs_srv_on()) { kprint("red observatorio comprueba: abre antes el Observatorio y dejalo escuchando\n"); return 1; }
                obs_srv_comprueba(); kprint("red observatorio comprueba: en marcha; en un minuto, red observatorio informe\n"); return 1;
            }
            if (shell_starts_with(a, "informe")) {                   /* SOMA_1076_OBS_GRABADORA: el ultimo informe de la comprobacion del equipo */
                extern uint32_t obs_srv_informe(char *o, uint32_t cap); char *t = (char *)kmalloc(9000);
                if (!t) return 1;
                kprint(obs_srv_informe(t, 9000) ? t : "red observatorio informe: aun no se ha hecho la comprobacion (Opciones, Comprobar este equipo)\n"); kfree(t); return 1;
            }
            if (shell_starts_with(a, "carga")) {                     /* SOMA_1075_OBS_HILOS: lo que gasta el servicio */
                extern void obs_srv_carga_texto(char *o, uint32_t cap); char *t = (char *)kmalloc(700);
                if (!t) return 1;
                obs_srv_carga_texto(t, 700); kprint(t[0] ? t : "red observatorio carga: el Observatorio no esta abierto\n"); kfree(t); return 1;
            }
            if (!gui_is_running()) { kprint("red observatorio: hace falta el escritorio (vsoma)\n"); return 1; }
            gui_open_observatorio();
            if (shell_starts_with(a, "demo")) obs_srv_demo(1);
            return 1;
        }
        if (a && (shell_starts_with(a, "escanea") || shell_starts_with(a, "equipos") || shell_starts_with(a, "lista") ||
                  shell_starts_with(a, "mapa") || shell_starts_with(a, "nombre"))) {
            if (a[0] == 'm') return red_cmd("", out_buf, max_out);
            if (a[0] == 'e' && a[1] == 'q') return red_cmd("lista", out_buf, max_out);
            return red_cmd(a, out_buf, max_out);
        }
    }
    (void)args; (void)max_out;
    if (out_buf) out_buf[0] = 0;
    const struct netif_ops *act = netif_active();
#ifdef __x86_64__
    kprint("Red: "); kprint(netmgr_state());
#else
    kprint("Red:");
#endif
    kprint(" | interfaz "); kprint(act ? act->name : "ninguna");
    kprint(" | IP "); kprint_ip(net_ip); kprint(" puerta "); kprint_ip(net_gateway); kprint(" DNS "); kprint_ip(net_dns); kprint("\n");
    {   /* SOMA_446_RED_RAPIDA: la recepcion TCP rapida */
        uint32_t oo, du, fr, cn, ws, sk; tcp_get_stats2(&oo, &du, &fr, &cn, &ws, &sk);
        kprint("  TCP: "); kprint_dec(cn); kprint(" conexiones, "); kprint_dec(ws); kprint(" con ventana de 1 MiB, "); kprint_dec(sk); kprint(" con SACK");
        kprint(" | segmentos fuera de orden "); kprint_dec(oo); kprint(", repetidos "); kprint_dec(du); kprint(", reenvios rapidos "); kprint_dec(fr); kprint("\n");
        {   /* SOMA_1629_ANILLOS */
            uint32_t dv, cog = tcp_anillos(&dv);
            kprint("  TCP: anillos de las conexiones, "); kprint_dec(cog >> 10); kprint(" KiB ahora; "); kprint_dec(dv); kprint(" devueltos desde el arranque\n");
        }
    }
#ifdef __x86_64__
    { uint32_t sw, ok, fl; netmgr_counts(&sw, &ok, &fl); kprint("  cambios de interfaz "); kprint_dec(sw); kprint(", DHCP bien "); kprint_dec(ok); kprint(", fallidos "); kprint_dec(fl); kprint("\n"); }
    e1000e_info();
    { extern void usbnet_info(void) __attribute__((weak)); if (usbnet_info) usbnet_info(); }
#endif
    kprint("uso: red | red escanea (equipos de la red local) | red equipos | red mapa | netif (interfaces) | netif usar <nombre> | dhcp | ping <ip>\n");
    return 1;
}

/* PARCHE 080: "netif" (interfaces de red) y "wpa" (criptografia de WPA2) */
static int cmd_netif(const char *args, char *out_buf, uint32_t max_out)
{
    (void)max_out;
    if (out_buf) out_buf[0] = 0;
    while (args && *args == ' ') args++;
    if (args && args[0] == 'u' && args[1] == 's' && args[2] == 'a' && args[3] == 'r') {
        const char *n = args + 4; while (*n == ' ') n++;
        if (netif_use(n)) { memcpy(net_mac, netif_mac(), 6); kprint("netif: ahora se usa "); kprint(n); kprint(" (la IP no cambia; 'dhcp' si hace falta)\n"); }
        else { kprint("netif: "); kprint(n); kprint(" no existe o no arranca\n"); }
        return 1;
    }
    const struct netif_ops *act = netif_active();
    for (int i = 0; i < netif_count(); i++) {
        const struct netif_ops *o = netif_get(i);
        kprint(o == act ? " * " : "   "); kprint(o->name); kprint("  "); kprint(o->desc);
        kprint(netif_is_up(i) ? "  [operativa" : "  [sin arrancar");
        if (netif_is_up(i) && o->link) kprint(o->link() ? ", enlace arriba]" : ", sin enlace]"); else kprint("]");
        if (netif_is_up(i) && o->mac) { kprint("  MAC "); kprint_mac(o->mac()); }
        kprint("\n");
    }
    if (!netif_count()) kprint("netif: ninguna interfaz registrada (la red no se ha iniciado)\n");
    kprint("uso: netif | netif usar <nombre>\n");
    return 1;
}

