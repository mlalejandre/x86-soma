ARCH ?= x86_64
# SOMA_328_COMPILA_RAPIDO: "make" a secas (o all, t480s-usb) usa todos los procesadores si no se ha dado -j. Las pruebas (test, ci,
# fuzz...) siguen en serie salvo que se pida -j: algunas abren puertos y no deben correr a la vez. Con -j1 se desactiva.
SOMA_NPROC := $(shell nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 2)
ifeq ($(filter -j%,$(MAKEFLAGS)),)
ifeq ($(filter-out all t480s t480s-usb docker-make,$(or $(MAKECMDGOALS),all)),)
MAKEFLAGS += -j$(SOMA_NPROC)
endif
endif
# SOMA_197: el nucleo hace lo que cualquier nucleo (reinterpreta bufferes de red y de disco como estructuras, hace aritmetica que
# da la vuelta, toca direcciones bajas). Sin estas opciones el optimizador puede dar por imposible ese codigo y eliminarlo o
# reordenarlo: fallos que solo aparecen al cambiar de compilador o de nivel de optimizacion. Son las mismas que usa Linux.
SAFE_CFLAGS = -fno-strict-aliasing -fno-delete-null-pointer-checks -fwrapv

ifeq ($(ARCH),x86_64)
	CC = gcc
	LD = ld
	PLATFORM ?= qemu_virt
CFLAGS = -DPLATFORM_$(PLATFORM) -m64 -march=x86-64 -ffreestanding -O2 -Wall -Wextra $(if $(WERROR),-Werror) -fno-stack-protector -fno-pie -fno-pic -mno-red-zone -mgeneral-regs-only -fno-omit-frame-pointer $(SAFE_CFLAGS)
else
	CC = aarch64-linux-gnu-gcc
	LD = aarch64-linux-gnu-ld
	OBJCOPY_A64 = aarch64-linux-gnu-objcopy
	PLATFORM ?= qemu_virt
CFLAGS = -DPLATFORM_$(PLATFORM) -march=armv8-a -ffreestanding -O2 -Wall -Wextra $(if $(WERROR),-Werror) -fno-stack-protector -fno-pie -fno-pic -mgeneral-regs-only -mstrict-align -mno-outline-atomics -fno-omit-frame-pointer $(SAFE_CFLAGS)
endif

# SOMA_152: compilar en macOS. El "gcc" de macOS es Apple clang para el propio Mac (en Apple Silicon, arm64): no acepta
# -march=x86-64 ni genera ELF freestanding ("clang: error: unsupported argument 'x86-64' to option '-march='").
#   a) toolchain cruzado de Homebrew:  brew install x86_64-elf-gcc x86_64-elf-binutils x86_64-elf-grub xorriso
#      -> se detecta solo (x86_64-elf-gcc / x86_64-elf-ld / x86_64-elf-grub-mkrescue).
#   b) sin instalar nada mas que Docker:  make docker-make ARCH=x86_64 PLATFORM=qemu_virt EXTRA_CFLAGS='...'
GRUB_MKRESCUE ?= grub-mkrescue
GRUB_FILE ?= grub-file
SOMA_HOST_OS := $(shell uname -s 2>/dev/null)
ifeq ($(SOMA_HOST_OS),Darwin)
# SOMA_650_CI_MAC: el SDK de macOS marca obsoletas funciones de C que en Linux no avisan (sprintf, vsprintf, vfork...) y, con
# -Werror, la CI del Mac fallaba donde la de Linux pasaba. Red de seguridad: en macOS, clang no las da por error en ninguna
# prueba (CCC_OVERRIDE_OPTIONS lo lee el propio clang, tambien cuando compila un script de Python; "#" = sin mensajes).
# Lo de verdad lo vigila tools/audit.py --strict en la CI de Linux, que va antes.
export CCC_OVERRIDE_OPTIONS ?= \# +-Wno-deprecated-declarations
ifeq ($(origin CC),file)
ifeq ($(ARCH),x86_64)
ifneq ($(shell command -v x86_64-elf-gcc 2>/dev/null),)
CC = x86_64-elf-gcc
LD = x86_64-elf-ld
else
SOMA_MAC_NO_TOOLCHAIN = 1
endif
endif
endif
ifneq ($(shell command -v x86_64-elf-grub-mkrescue 2>/dev/null),)
GRUB_MKRESCUE = x86_64-elf-grub-mkrescue
GRUB_FILE = x86_64-elf-grub-file
else ifneq ($(shell command -v i686-elf-grub-mkrescue 2>/dev/null),)
GRUB_MKRESCUE = i686-elf-grub-mkrescue
GRUB_FILE = i686-elf-grub-file
endif
endif
ifdef SOMA_MAC_NO_TOOLCHAIN
# SOMA_958_CI_MAKE: + test-rapido y ci-rapido (lo que pasa GitHub desde el 939: en el Mac paraba aqui sin pasar ni una prueba)
# SOMA_263_ARREGLO: + pruebas-lcm (pruebas del anfitrion: no necesitan el compilador cruzado; make test la llama). SOMA_265_CC: + pruebas-cc
ifneq ($(filter-out clean test test-rapido ci ci-rapido audit fuzz fuzz-% docker-make docker-image web152-test browser-boundary-test pruebas-lcm pruebas-lang pruebas-cc pruebas-js pruebas-memoria pruebas-chat pruebas-discos run-t480s-uefi run-t480s-bios size-check,$(or $(MAKECMDGOALS),all)),)
$(error macOS: el compilador del sistema (Apple clang) no puede generar el nucleo x86_64. Opcion 1: brew install x86_64-elf-gcc x86_64-elf-binutils x86_64-elf-grub xorriso  (y repetir make). Opcion 2 (solo Docker): make docker-make ARCH=$(ARCH) PLATFORM=$(PLATFORM) EXTRA_CFLAGS='$(EXTRA_CFLAGS)')
endif
endif
DOCKER_IMAGE ?= soma-toolchain
docker-image:
	@if docker image inspect $(DOCKER_IMAGE) >/dev/null 2>&1 && docker run --rm --platform linux/amd64 $(DOCKER_IMAGE) test -d /usr/lib/grub/x86_64-efi; then :; \
	 else echo "Construyendo $(DOCKER_IMAGE) (con GRUB para UEFI)"; docker build --platform linux/amd64 -t $(DOCKER_IMAGE) .; fi
docker-make: docker-image
	docker run --rm --platform linux/amd64 -u $$(id -u):$$(id -g) -v "$(CURDIR)":/soma -w /soma $(DOCKER_IMAGE) make ARCH=$(ARCH) PLATFORM=$(PLATFORM) EXTRA_CFLAGS='$(EXTRA_CFLAGS)' $(DOCKER_TARGET)
.PHONY: docker-image docker-make

# SOMA_143A_BROWSER_NET: prueba opt-in del transporte aislado (NO aisla HTML/CSS/JS).
BROWSER_NET_RING3 ?= 0
ifneq ($(filter $(BROWSER_NET_RING3),0 1),$(BROWSER_NET_RING3))
$(error BROWSER_NET_RING3 debe ser 0 o 1)
endif
ifneq ($(ARCH),x86_64)
ifeq ($(BROWSER_NET_RING3),1)
$(error BROWSER_NET_RING3=1 requiere x86_64)
endif
endif
CFLAGS += -DSOMA_BROWSER_NET_RING3=$(BROWSER_NET_RING3)

BUILD = build/$(ARCH)
CFLAGS += $(EXTRA_CFLAGS)
CFLAGS += -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/$(ARCH)

OBJS_ARCH = \
	$(BUILD)/boot.o \
	$(BUILD)/switch.o \
	$(BUILD)/idt.o \
	$(BUILD)/pci.o \
	$(BUILD)/rtc.o \
	$(BUILD)/sysinfo.o \
	$(BUILD)/pmm.o \
	$(BUILD)/vmm.o \
	$(BUILD)/usermode.o \
	$(BUILD)/hda.o \
	$(BUILD)/smp.o \
	$(BUILD)/hwmon.o

ifeq ($(ARCH),aarch64)
OBJS_ARCH += $(BUILD)/rpi_fb.o $(BUILD)/mmu.o $(BUILD)/gic.o $(BUILD)/sdhci.o $(BUILD)/blk_glue.o $(BUILD)/pcie.o $(BUILD)/rp1.o $(BUILD)/rp1_gpio.o $(BUILD)/gem.o $(BUILD)/xhci.o $(BUILD)/xhci2.o $(BUILD)/wifi.o      # PARCHE 060 / 061 / 062 / 077 / 079
endif
ifeq ($(ARCH),x86_64)
OBJS_ARCH += $(BUILD)/ssp_init.o $(BUILD)/usermode_tests.o $(BUILD)/apic.o $(BUILD)/ahci.o $(BUILD)/nvme.o $(BUILD)/blk_glue.o $(BUILD)/xhci.o      # PARCHE 037 / 040 / 043 / 045 / 046
OBJS_ARCH += $(BUILD)/bootfb.o      # SOMA_154_T480S: Multiboot 2, pantalla del firmware, consola de texto
OBJS_ARCH += $(BUILD)/i8042.o       # SOMA_155_T480S: teclado y trackpad PS/2 (controlador i8042, Synaptics)
OBJS_ARCH += $(BUILD)/hwscan.o      # SOMA_156_T480S: inventario del hardware (orden hw), tablas del firmware sobre 1 GiB
OBJS_ARCH += $(BUILD)/bootdiag.o    # SOMA_228_ARRANQUE: etapas del arranque, arranque anterior fallido e informe de hardware
OBJS_ARCH += $(BUILD)/usbdisk.o     # SOMA_162_T480S: disco del sistema en la particion SOMADATA del pendrive
OBJS_ARCH += $(BUILD)/cpupower.o    # SOMA_166_T480S: energia, temperatura, HWP y reposo MWAIT
OBJS_ARCH += $(BUILD)/syn_gest.o    # SOMA_167_T480S: gestos del trackpad Synaptics (modo absoluto)
OBJS_ARCH += $(BUILD)/backlight.o   # SOMA_168_T480S: brillo del panel (PWM del chipset) y teclas del ThinkPad
OBJS_ARCH += $(BUILD)/barrido.o     # SOMA_885_SIN_DESGARRO: la linea que barre la pantalla (grafica Intel)
OBJS_ARCH += $(BUILD)/gpu_sonda.o   # SOMA_1600_GPU_SONDA: sonda de la grafica Intel, solo lectura (pantalla grafica)
OBJS_ARCH += $(BUILD)/pc_bochs.o    # SOMA_1602_CAMBIO_BUFER: controlador de la tarjeta de QEMU (cambio de bufer)
OBJS_ARCH += $(BUILD)/pc_intel.o    # SOMA_1614_INTEL_CAMBIO: cambio de bufer en las graficas Intel de generacion 9
OBJS_ARCH += $(BUILD)/pc_intel_panel.o   # SOMA_1627_INTEL_PANEL: preguntar al panel que sabe hacer
OBJS_ARCH += $(BUILD)/pc_intel_calculo.o   # SOMA_1623_INTEL_CALCULO: programas en los nucleos de la grafica Intel
OBJS_ARCH += $(BUILD)/pc_intel_motor.o   # SOMA_1620_INTEL_MOTOR: primer contacto con los motores de la grafica Intel
OBJS_ARCH += $(BUILD)/virtio_pci.o $(BUILD)/virtio_gpu.o   # SOMA_1603_VIRTIO_GPU: transporte virtio moderno y controlador de pantalla virtio-gpu
OBJS_ARCH += $(BUILD)/e1000e.o $(BUILD)/netmgr.o   # SOMA_170_T480S: Ethernet Intel (I219) y gestor de red (DHCP automatico)
OBJS_ARCH += $(BUILD)/iwl.o $(BUILD)/iwl_fw.o      # SOMA_175A_T480S: WiFi Intel 8265 (firmware como modulo de GRUB)
OBJS_ARCH += $(BUILD)/wifi_ht.o      # SOMA_447_WIFI_HT: 802.11n/ac (Block Ack, reordenacion, A-MSDU)
OBJS_ARCH += $(BUILD)/wifi_cola.o    # SOMA_1110_COLA_WIFI: el orden en que salen las tramas por la WiFi
OBJS_ARCH += $(BUILD)/memprot.o     # SOMA_192: W^X en todo el espacio del nucleo y pagina 0 protegida
OBJS_ARCH += $(BUILD)/fb_simd.o     # SOMA_1635_DIBUJO_SIMD: las mezclas del escritorio con SSE2 o AVX2
OBJS_ARCH += $(BUILD)/ahorro.o      # SOMA_1642_AHORRO_A_PRUEBA: lo que solo se puede juzgar en el T480s, apagado, y la orden que lo mide
OBJS_ARCH += $(BUILD)/cifra_simd.o  # SOMA_1639_CIFRADO_AGIL: ChaCha20 de la VPN con SSE2 o AVX2
OBJS_ARCH += $(BUILD)/mem_grande.o  # SOMA_1637_BLOQUES_GRANDES: los bloques de 1 MiB o mas del monton, aparte y con paginas de 2 MiB
OBJS_ARCH += $(BUILD)/panico_qr.o $(BUILD)/qr.o   # SOMA_1634_QR_PANICO: el codigo QR de la pantalla de panico
OBJS_ARCH += $(BUILD)/caja.o        # SOMA_1632_CAJA_NEGRA: el registro del nucleo, donde sobreviva a un reinicio
OBJS_ARCH += $(BUILD)/perezosa.o    # SOMA_1628_BSS_PEREZOSO: los arrays grandes de las aplicaciones, con memoria solo cuando se usan
OBJS_ARCH += $(BUILD)/kpti.o        # SOMA_940_KPTI: la vista de usuario de las tablas de paginas (contra Meltdown)
OBJS_ARCH += $(BUILD)/actualiza.o    # SOMA_586_ACTUALIZA_SEGURA: la version nueva a prueba y la vuelta a la anterior
# SOMA_164_T480S: interprete ACPI (uACPI, third_party/uacpi, MIT) y su capa de adaptacion (acpi_sys.c)
UACPI_DEFS = -Ithird_party/uacpi/include -DUACPI_USE_BUILTIN_STRING -DUACPI_NATIVE_ALLOC_ZEROED -DUACPI_SIZED_FREES
UACPI_OBJS = $(patsubst third_party/uacpi/source/%.c,$(BUILD)/uacpi_%.o,$(wildcard third_party/uacpi/source/*.c))
OBJS_ARCH += $(BUILD)/acpi_sys.o $(UACPI_OBJS)
endif

# SOMA_577_EMULADORES_FUERA: en x86_64 los emuladores van en un proceso de ring 3 (emusvc.elf, mas abajo); en aarch64 (sin ring 3)
# siguen en el nucleo, como antes
# SOMA_703_SG1000: los emuladores nuevos, en una sola lista (el proceso de las consolas, AArch64, pruebas y fuzzer)
EMU_NUEVOS = src/apps/sg.c src/apps/tms9918.c src/apps/sn76489.c src/apps/coleco.c src/apps/msx.c src/apps/ay8910.c src/apps/cpc.c src/apps/cpc_fdc.c src/apps/c64.c src/apps/c64_vic.c src/apps/c64_sid.c src/apps/huc6280.c src/apps/pce.c src/apps/gb.c src/apps/a78.c src/apps/v30mz.c src/apps/ws.c src/apps/dmg_son.c src/apps/arm7.c src/apps/gba.c src/apps/gba_ppu.c src/apps/gba_bios.c src/apps/sh2.c src/apps/s32x.c src/apps/w65c02.c src/apps/lynx.c src/apps/lynx_suzy.c src/apps/tlcs900.c src/apps/ngp.c src/apps/disco.c src/apps/ngcd.c src/apps/mcd.c src/apps/mdpy.c src/apps/mdpy_ref.c
EMU_TODOS = src/apps/emu_sis.c $(EMU_NUEVOS) src/apps/a26.c src/apps/ng.c src/apps/ng_son.c src/apps/ng_zip.c src/apps/arc_inflate.c src/apps/cpu6502.c src/apps/nes.c src/apps/cpu65816.c src/apps/spc700.c src/apps/snes.c src/apps/snes_ppu.c src/apps/snes_apu.c src/apps/sms.c src/apps/md_z80.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_vdp.c src/apps/md_son.c
# SOMA_1222_MAC: la maquina de SOMA MAC (el 68000 es el de la Mega Drive)
MAC_SRCS = src/apps/lisa_maq.c src/apps/ap_maq.c src/apps/cpu6502.c src/apps/mac_ii.c src/apps/mac_lc.c src/apps/mac_040.c src/apps/mac_egret.c src/apps/mac_cpu.c src/apps/pc_fpu.c src/apps/mac_motor.c src/apps/mac_rom.c src/apps/mac_maq.c src/apps/mac_disco.c src/apps/mac_entrada.c src/apps/md_m68k.c
# SOMA_1224_MAC_VENTANA: como SOMA PC: en x86_64 la maquina va en su proceso de ring 3 (macsvc.elf); en aarch64, en el nucleo (md_m68k.o ya esta: es el de la Mega Drive)
MAC_KOBJS = $(BUILD)/mac_app.o $(BUILD)/mac_aspecto.o $(BUILD)/mac_comparte.o $(BUILD)/mac_hfs.o $(BUILD)/mac_rom.o
ifneq ($(ARCH),x86_64)
MAC_KOBJS += $(BUILD)/lisa_maq.o $(BUILD)/ap_maq.o $(BUILD)/mac_motor.o $(BUILD)/mac_ii.o $(BUILD)/mac_lc.o $(BUILD)/mac_040.o $(BUILD)/mac_egret.o $(BUILD)/mac_cpu.o $(BUILD)/mac_maq.o $(BUILD)/mac_disco.o $(BUILD)/mac_entrada.o
endif
# SOMA_1203_PC_VENTANA: SOMA PC. En x86_64 la maquina va en su proceso de ring 3 (pcsvc.elf); en aarch64, en el nucleo
PC_SRCS = src/apps/pc_cpu.c src/apps/pc_fpu.c src/apps/pc_maq.c src/apps/pc_bios.c src/apps/pc_motor.c src/apps/pc_red.c src/apps/pc_vga.c src/apps/pc_svga.c src/apps/pc_cirrus.c src/apps/pc_cd.c src/apps/pc_ide.c src/apps/pc_vudu.c src/apps/pc_raton.c src/apps/pc_son.c src/apps/pc_opl.c
ifeq ($(ARCH),x86_64)
PC_KOBJS = $(BUILD)/maq_ficha.o $(BUILD)/maq_foto.o $(BUILD)/pc_app.o $(BUILD)/pc_aspecto.o $(BUILD)/pc_suelta.o $(BUILD)/pc_cdimg.o $(BUILD)/pc_unidad.o $(BUILD)/pc_juegos.o $(BUILD)/pc_fat.o $(BUILD)/pc_comparte.o
else
PC_KOBJS = $(BUILD)/maq_ficha.o $(BUILD)/maq_foto.o $(BUILD)/pc_app.o $(BUILD)/pc_aspecto.o $(BUILD)/pc_suelta.o $(BUILD)/pc_cdimg.o $(BUILD)/pc_unidad.o $(BUILD)/pc_juegos.o $(BUILD)/pc_fat.o $(BUILD)/pc_comparte.o $(BUILD)/pc_red.o $(BUILD)/pc_vga.o $(BUILD)/pc_svga.o $(BUILD)/pc_cirrus.o $(BUILD)/pc_cd.o $(BUILD)/pc_ide.o $(BUILD)/pc_vudu.o $(BUILD)/pc_raton.o $(BUILD)/pc_son.o $(BUILD)/pc_opl.o $(BUILD)/pc_cpu.o $(BUILD)/pc_fpu.o $(BUILD)/pc_maq.o $(BUILD)/pc_bios.o $(BUILD)/pc_motor.o
endif
ifeq ($(ARCH),x86_64)
EMU_KOBJS = $(BUILD)/emu_ficha.o $(BUILD)/ng_zip_ficha.o $(BUILD)/emu_filtro.o $(BUILD)/emu_medida.o $(BUILD)/juegoteca.o $(BUILD)/jt_caratula.o $(BUILD)/jt_consolas_img.o $(BUILD)/emu_bios_libres.o $(BUILD)/disco.o $(BUILD)/mdpy_ref.o   # SOMA_723: la referencia del Python de la Mega Drive (para el Programador); SOMA_694: reconocer los .zip de Neo Geo por el nombre del primer chip
else
EMU_KOBJS = $(BUILD)/emu_medida.o $(BUILD)/deco.o $(BUILD)/deco_lr.o $(BUILD)/deco_png.o $(BUILD)/deco_gb.o $(BUILD)/deco_md.o $(BUILD)/deco_68k.o $(BUILD)/deco_nes.o $(BUILD)/deco_6502.o $(BUILD)/deco_sms.o $(BUILD)/deco_z80.o $(BUILD)/deco_snes.o $(BUILD)/deco_65816.o $(BUILD)/deco_pce.o $(BUILD)/deco_huc.o $(BUILD)/deco_gba.o $(BUILD)/deco_arm.o $(BUILD)/deco_a26.o $(BUILD)/deco_sg.o $(BUILD)/deco_msx.o $(BUILD)/deco_cv.o $(BUILD)/deco_a78.o $(BUILD)/deco_ng.o $(BUILD)/deco_ws.o $(BUILD)/deco_v30.o $(BUILD)/deco_lynx.o $(BUILD)/deco_32x.o $(BUILD)/deco_sh2.o $(BUILD)/deco_c64.o $(BUILD)/deco_cpc.o $(BUILD)/deco_ngp.o $(BUILD)/deco_t900.o $(BUILD)/neo_ens.o $(BUILD)/neo_ns.o $(BUILD)/neo_dat.o $(BUILD)/neo_son.o $(BUILD)/neo_proy.o $(BUILD)/neo_des.o $(BUILD)/neo_prue.o $(BUILD)/md_m68k.o $(BUILD)/md_z80.o $(BUILD)/md_vdp.o $(BUILD)/md_son.o $(BUILD)/md_core.o $(BUILD)/sms.o $(BUILD)/cpu6502.o $(BUILD)/nes.o $(BUILD)/cpu65816.o $(BUILD)/spc700.o $(BUILD)/snes.o $(BUILD)/snes_ppu.o $(BUILD)/snes_apu.o $(BUILD)/a26.o $(BUILD)/ng.o $(BUILD)/ng_son.o $(BUILD)/ng_zip.o $(BUILD)/emu_filtro.o $(BUILD)/juegoteca.o $(BUILD)/jt_caratula.o $(BUILD)/jt_consolas_img.o $(BUILD)/emu_bios_libres.o $(patsubst src/apps/%.c,$(BUILD)/%.o,$(EMU_NUEVOS)) $(BUILD)/emu_sis.o
endif
OBJS_CORE = \
	$(BUILD)/reposo.o \
	$(BUILD)/thread.o \
	$(BUILD)/mutex.o \
	$(BUILD)/panic.o \
	$(BUILD)/kernel.o \
	$(BUILD)/mem.o \
	$(BUILD)/ramstat.o \
	$(BUILD)/console.o \
	$(BUILD)/virtio_net.o \
	$(BUILD)/net.o \
	$(BUILD)/netif.o \
	$(BUILD)/usbnet_proto.o \
	$(BUILD)/dhcp.o \
	$(BUILD)/dhcp_proto.o \
	$(BUILD)/ip.o \
	$(BUILD)/udp.o \
	$(BUILD)/dns.o \
	$(BUILD)/tcp.o $(BUILD)/cortafuegos.o \
	$(BUILD)/http.o \
	$(BUILD)/llm.o \
	$(BUILD)/fs.o \
	$(BUILD)/virtio_blk.o \
	$(BUILD)/srcfs.o \
	$(BUILD)/bigfs.o \
	$(BUILD)/bigfs_glue.o \
	$(BUILD)/boot_gate.o \
	$(BUILD)/nano.o \
	$(BUILD)/agent.o \
	$(BUILD)/agent_net.o \
	$(BUILD)/llm_proto.o $(BUILD)/llm_vivo.o \
	$(BUILD)/docagent.o $(BUILD)/docgen.o $(BUILD)/pdfw.o \
	$(BUILD)/agent_ruta.o $(BUILD)/arch_lista.o $(BUILD)/orquesta.o $(BUILD)/jugador.o $(BUILD)/terminal_core.o $(BUILD)/ayuda_core.o $(BUILD)/deshaz_core.o $(BUILD)/ayuda.o $(BUILD)/matematico.o $(BUILD)/busca_web.o $(BUILD)/inv_tema.o $(BUILD)/web_lee.o $(BUILD)/web_aislado.o $(BUILD)/prog_voz.o \
	$(BUILD)/memoria.o $(BUILD)/memoria_core.o \
	$(BUILD)/shell.o \
	$(BUILD)/httpd.o \
	$(BUILD)/fb.o \
	$(BUILD)/gui_font.o $(BUILD)/soma_fonts.o $(BUILD)/accesib.o $(BUILD)/permisos.o $(BUILD)/avisos.o \
	$(BUILD)/mouse.o \
	$(BUILD)/gui.o \
	$(BUILD)/browser.o $(BUILD)/nav_agente.o $(BUILD)/web_visor.o $(BUILD)/web_hist.o $(BUILD)/web_marc.o $(BUILD)/web_claves.o \
	$(BUILD)/image.o \
	$(BUILD)/imgview.o \
	$(BUILD)/fm.o $(BUILD)/fop.o $(BUILD)/fop_soma.o $(BUILD)/escritorio.o \
	$(PC_KOBJS) $(MAC_KOBJS) \
	$(BUILD)/obs_nucleo.o $(BUILD)/obs_pos.o $(BUILD)/obs_radar.o $(BUILD)/obs_srv.o $(BUILD)/obs_gui.o $(BUILD)/neo_est.o \
	$(BUILD)/notepad.o \
	$(BUILD)/memview.o \
	$(BUILD)/chat.o $(BUILD)/chat_core.o $(BUILD)/chat_md.o \
	$(BUILD)/correo.o $(BUILD)/correo_core.o $(BUILD)/correo_red.o $(BUILD)/correo_sbx.o $(BUILD)/tun_tls.o \
	$(BUILD)/layout.o $(BUILD)/tex.o $(BUILD)/settings.o $(BUILD)/savedlg.o $(BUILD)/selector.o $(BUILD)/codeedit.o $(BUILD)/textfield.o $(BUILD)/coder_core.o $(BUILD)/coder_estructura.o $(BUILD)/coder_visual.o $(BUILD)/coder_demo.o $(BUILD)/pdf_sbx.o $(BUILD)/pdfview.o $(BUILD)/sysmon.o $(BUILD)/zona.o $(BUILD)/hora.o $(BUILD)/hora_red.o $(BUILD)/registro.o $(BUILD)/buscador.o $(BUILD)/noticias_rss.o $(BUILD)/noticias.o $(BUILD)/noticias_gui.o $(BUILD)/agentes_reg.o $(BUILD)/cola.o $(BUILD)/agentes_gui.o $(BUILD)/discos_core.o $(BUILD)/discos.o $(BUILD)/discos_gui.o $(BUILD)/agenda_core.o $(BUILD)/agenda_ia.o $(BUILD)/agenda.o $(BUILD)/agenda_gui.o $(BUILD)/hoja_core.o $(BUILD)/hoja_graf.o $(BUILD)/hoja_zip.o $(BUILD)/hoja_xlsx.o $(BUILD)/hoja_ods.o $(BUILD)/hoja.o $(BUILD)/hoja_gui.o $(BUILD)/hoja_integra.o $(BUILD)/hoja_ia.o $(BUILD)/doc_core.o $(BUILD)/doc_fmt.o $(BUILD)/doc.o $(BUILD)/doc_gui.o $(BUILD)/doc_ia.o $(BUILD)/ortografia.o $(BUILD)/ortografia_sis.o $(BUILD)/oficina.o $(BUILD)/vt_core.o $(BUILD)/ssh_tun.o $(BUILD)/ssh_app.o $(BUILD)/ssh_proto.o $(BUILD)/ed25519.o $(BUILD)/wgcrypto.o $(BUILD)/wg_core.o $(BUILD)/vpn.o $(BUILD)/vpn_app.o $(BUILD)/mandos.o $(EMU_KOBJS) $(BUILD)/md_app.o $(BUILD)/mate_num.o $(BUILD)/mate_expr.o $(BUILD)/mate_alg.o $(BUILD)/mate_cal.o $(BUILD)/mate.o $(BUILD)/mate_tex.o $(BUILD)/problema.o $(BUILD)/magnitudes.o $(BUILD)/calc_app.o $(BUILD)/gestor_desc.o $(BUILD)/gestor_app.o $(BUILD)/m3d.o $(BUILD)/m3d_vista.o $(BUILD)/m3d_ia.o $(BUILD)/m3d_gui.o $(BUILD)/arc_core.o $(BUILD)/arc_ops.o $(BUILD)/arc_deflate.o $(BUILD)/arc.o $(BUILD)/arc_gui.o $(BUILD)/contactos_core.o $(BUILD)/contactos.o $(BUILD)/contactos_gui.o $(BUILD)/recorder.o $(BUILD)/camapp.o $(BUILD)/capapp.o $(BUILD)/pres_core.o $(BUILD)/pres.o $(BUILD)/pres_gui.o $(BUILD)/pres_completa.o $(BUILD)/pres_pptx.o $(BUILD)/pres_ia_core.o $(BUILD)/pres_ia.o $(BUILD)/montaje.o $(BUILD)/montaje_core.o $(BUILD)/montaje_gui.o $(BUILD)/montaje_sonido.o $(BUILD)/montaje_ia.o $(BUILD)/montaje_ia_core.o $(BUILD)/sysicon.o $(BUILD)/red_proto.o $(BUILD)/red.o $(BUILD)/red_gui.o $(BUILD)/ipp.o $(BUILD)/pwg.o $(BUILD)/imprime.o $(BUILD)/papelera.o $(BUILD)/copias.o $(BUILD)/smb.o $(BUILD)/wiki.o $(BUILD)/wiki_gui.o $(BUILD)/wiki_md.o $(BUILD)/zim.o $(BUILD)/swk.o $(BUILD)/swk_conv.o $(BUILD)/zstd_dec.o $(BUILD)/partitura.o $(BUILD)/partitura_abc.o $(BUILD)/partitura_ia.o $(BUILD)/partitura_glifos.o $(BUILD)/sinte.o $(BUILD)/partitura_gui.o \
	$(BUILD)/paint.o $(BUILD)/paint_svg.o \
	$(BUILD)/coder_app.o $(BUILD)/coder_run.o \
	$(BUILD)/vm.o \
	$(BUILD)/lexer.o \
	$(BUILD)/lang.o

.DEFAULT_GOAL := all

# SOMA_PARCHE_016_EXEC: programas de usuario (src/user/*.c) -> ELF -> objeto enlazado en el kernel (solo x86_64)
ifeq ($(ARCH),x86_64)
USER_PROGS = hello fault ticker sumfile wavplay ssetest fbtest sysfuzz      # se enlazan en el kernel y se copian a /bin/ (caben en el VFS de 16 KiB)
USER_PROGS_BIG = bigprog vidplay                    # SOMA_PARCHE_019_FILES: demasiado grandes para el VFS; se construyen aparte y viven en el almacen BIGFS
# SOMA_328_COMPILA_RAPIDO: los programas de ring 3 se compilan en paralelo y solo lo que cambio (tools/lote_cc.py)
# HEADERS va aqui arriba: las listas de requisitos se expanden al leer cada regla, y websvc.elf (mas abajo) la usaba antes de
# definirla, asi que le llegaba vacia y el navegador aislado no se recompilaba al cambiar una cabecera (lo tapaba el borrado de
# build/ que hacia ejecutar.py en cada ciclo). Los programas de ring 3 que compila tools/lote_cc.py vuelven a enlazarse si cambia
# cualquier cabecera; el lote ya sabe cuales de sus archivos la incluyen.
HEADERS = $(wildcard src/*.h) $(wildcard src/*/*.h) $(wildcard src/cursors/*.h) $(wildcard src/fonts/*.h) $(wildcard src/icons/*.h) $(wildcard src/arch/$(ARCH)/*.h)
HEADERS_R3 = $(HEADERS) $(wildcard src/*/*/*.h) $(wildcard src/*/*.inc) $(wildcard src/*/*/*.inc)
LOTE = python3 tools/lote_cc.py
# SOMA_576_DIRECCIONES_AZAR: los programas de usuario se enlazan como PIE estatico (src/user/user_pie.ld): el nucleo los carga en un
# sitio al azar y aplica sus reubicaciones. user.ld (direccion fija) queda para lo que compila el propio SOMA (cc).
USER_PIE_LD = -static-pie -Wl,-T,src/user/user_pie.ld -Wl,-z,norelro -Wl,--no-dynamic-linker
USER_CFLAGS = -m64 -march=x86-64 -ffreestanding -O2 -Wall -Wextra $(SAFE_CFLAGS) -fno-stack-protector -fPIE -mno-red-zone -mgeneral-regs-only -nostdlib -static -Isrc/user -Isrc/core
OBJS_ARCH += $(BUILD)/userprogs.o

# SOMA_PARCHE_021_FPU: ssetest usa SSE2/x87: sin -mgeneral-regs-only (el resto de programas sigue sin SSE)
$(BUILD)/user/ssetest.elf: USER_CFLAGS := $(filter-out -mgeneral-regs-only,$(USER_CFLAGS)) -msse2 -mfpmath=sse -fno-tree-vectorize

$(BUILD)/user/%.elf: src/user/%.c src/user/ulib.h src/user/user.ld src/user/user_pie.ld $(wildcard src/core/wav.*) $(wildcard src/core/jpeg.*) $(wildcard src/core/avi.*) | $(BUILD)
	mkdir -p $(BUILD)/user
	$(CC) $(USER_CFLAGS) $(USER_PIE_LD) -Wl,-z,max-page-size=4096 -Wl,--build-id=none $< -o $@

all: $(foreach p,$(USER_PROGS_BIG),$(BUILD)/user/$(p).elf)

$(BUILD)/userprogs.o: $(foreach p,$(USER_PROGS),$(BUILD)/user/$(p).elf)
	cd $(BUILD)/user && $(LD) -z noexecstack -r -b binary -o ../userprogs.o $(foreach p,$(USER_PROGS),$(p).elf)
# PARCHE 138: servicios aislados (solo SYS_EXIT; ver src/core/sbx_abi.h). Se enlazan en el kernel, no se instalan en /bin.
OBJS_ARCH += $(BUILD)/sandbox.o $(BUILD)/sandbox_test.o $(BUILD)/fwcfg.o $(BUILD)/sbxprogs.o
OBJS_ARCH += $(BUILD)/bt.o   # SOMA_589_BLUETOOTH: el Bluetooth (con su proceso btsvc)
# SOMA_314_PROGZ: los programas grandes de ring 3 van comprimidos en la imagen (tools/progz.py) y se descomprimen al lanzarlos
OBJS_ARCH += $(BUILD)/progz.o $(BUILD)/progmod.o   # SOMA_643_PROGRAMAS_MODULO: los .elf.z van en programas.mod, no en la imagen
# SOMA_643_PROGRAMAS_MODULO: programas.mod (modulo de arranque que carga GRUB) con los programas grandes de ring 3 comprimidos y el
# modelo del traductor de ordenes; el nucleo lleva la lista y la huella SHA-256 de cada entrada (programas_huellas.h).
PROGMOD_PROGS = ia vplay websvc voz jsrun cc python
PROGMOD_PROGS += decosvc pcsvc macsvc emusvc    # SOMA_1630_MAQUINAS_MODULO: se lanzan al abrir su aplicacion; iban sin comprimir dentro del nucleo (4,4 MiB)
CFLAGS += -DSOMA_PROGMOD=1
$(BUILD)/gen/programas.listo: $(foreach p,$(PROGMOD_PROGS),$(BUILD)/user/$(p).elf.z) src/agent/lcm_ordenes_pesos.inc tools/programas_mod.py
	@mkdir -p $(BUILD)/gen
	python3 tools/programas_mod.py $(BUILD)/programas.mod $(BUILD)/gen/programas_huellas.h $(foreach p,$(PROGMOD_PROGS),$(p)=$(BUILD)/user/$(p).elf.z) lcm=src/agent/lcm_ordenes_pesos.inc
	@touch $@
$(BUILD)/programas.mod $(BUILD)/gen/programas_huellas.h: $(BUILD)/gen/programas.listo
	@test -f $@
$(BUILD)/progmod.o: src/arch/x86_64/progmod.c $(BUILD)/gen/programas.listo $(KDEPS) | $(BUILD)
	$(CC) $(CFLAGS) -I$(BUILD)/gen -c $< -o $@
$(BUILD)/user/%.elf.z: $(BUILD)/user/%.elf tools/progz.py
	python3 tools/progz.py $< $@
.SECONDARY: $(BUILD)/user/decosvc.elf.z $(BUILD)/user/pcsvc.elf.z $(BUILD)/user/macsvc.elf.z $(BUILD)/user/emusvc.elf.z $(BUILD)/user/websvc.elf.z $(BUILD)/user/vplay.elf.z $(BUILD)/user/python.elf.z $(BUILD)/user/jsrun.elf.z $(BUILD)/user/cc.elf.z $(BUILD)/user/voz.elf.z $(BUILD)/user/ia.elf.z
# SOMA_1638_FOTOS_SIMD: los decodificadores de fotos, con SSE2 (que tiene cualquier x86_64) en los tres programas que los llevan. -mstackrealign: a _start se llega con
# la pila como la deja el nucleo, no como tras una llamada
FOTOS_SIMD = $(filter-out -mgeneral-regs-only,$(USER_CFLAGS)) -msse2 -mstackrealign -fno-tree-vectorize
FOTOS_SRCS = src/apps/web_img.c src/apps/web_jpeg.c src/core/jpeg.c
IMGDEC_SRCS = src/user/imgdec.c src/apps/web_img.c src/apps/web_jpeg.c src/apps/web_inflate.c src/core/jpeg.c src/apps/bmp_dec.c
$(BUILD)/user/imgdec.elf: $(IMGDEC_SRCS) src/apps/simplewebp.h src/apps/web_svg.inc src/user/sbxrt.h src/core/sbx_abi.h src/user/user.ld src/user/user_pie.ld $(wildcard src/apps/web_*.h) src/apps/image.h src/core/jpeg.h src/core/jpeg_simd.h | $(BUILD)
	mkdir -p $(BUILD)/user/imgdec
	+@$(LOTE) $(BUILD)/user/imgdec imgdec_srcs - base $(CC) $(USER_CFLAGS) -Isrc/apps ::: $(filter-out $(FOTOS_SRCS),$(IMGDEC_SRCS))
	+@$(LOTE) $(BUILD)/user/imgdec fotos - base $(CC) $(FOTOS_SIMD) -Isrc/apps ::: $(FOTOS_SRCS)
	$(CC) $(USER_CFLAGS) $(USER_PIE_LD) -Wl,-z,max-page-size=4096 -Wl,--build-id=none $(BUILD)/user/imgdec/*.o -o $@
$(BUILD)/user/sbxevil.elf: src/user/sbxrt.h src/core/sbx_abi.h
ZDEC_SRCS = src/user/zdec.c src/apps/web_inflate.c src/apps/zstd_dec.c src/apps/lzma_dec.c src/apps/arc_inflate.c src/apps/arc_lzma.c src/apps/arc_bz2.c src/apps/arc_vdec.c src/apps/arc_rardec.c src/apps/arc_ppmd.c       # SOMA_462_RAR: + RAR y PPMd; PARCHE 139; SOMA_438_WIKIPEDIA: + zstd; SOMA_453_SRCFS_LZMA: + LZMA; SOMA_460_COMPRESOR: + deflate por trozos
$(BUILD)/user/zdec.elf: $(ZDEC_SRCS) src/user/sbxrt.h src/core/sbx_abi.h src/user/user.ld src/user/user_pie.ld src/apps/web_inflate.h src/apps/web_util.h src/apps/zstd_dec.h src/apps/lzma_dec.h src/apps/arc_inflate.h src/apps/arc_lzma.h src/apps/arc_bz2.h src/apps/arc_vdec.h src/apps/arc_rardec.h src/apps/arc_ppmd.h | $(BUILD)
	mkdir -p $(BUILD)/user/zdec
	+@$(LOTE) $(BUILD)/user/zdec zdec_srcs - base $(CC) $(USER_CFLAGS) -Isrc/apps ::: $(ZDEC_SRCS)
	$(CC) $(USER_CFLAGS) $(USER_PIE_LD) -Wl,-z,max-page-size=4096 -Wl,--build-id=none $(BUILD)/user/zdec/*.o -o $@
PDFSVC_SRCS = src/user/pdfsvc.c src/apps/pdf.c src/apps/web_img.c src/apps/web_jpeg.c src/apps/web_inflate.c src/core/jpeg.c src/apps/bmp_dec.c   # PARCHE 141
$(BUILD)/user/pdfsvc.elf: $(PDFSVC_SRCS) src/user/sbxrt.h src/core/sbx_abi.h src/user/user.ld src/user/user_pie.ld src/apps/pdf.h $(wildcard src/apps/web_*.h) src/core/jpeg_simd.h | $(BUILD)
	mkdir -p $(BUILD)/user/pdfsvc
	+@$(LOTE) $(BUILD)/user/pdfsvc pdfsvc_srcs - base $(CC) $(USER_CFLAGS) -DWI_NO_WEB_FORMATS -Isrc/apps ::: $(filter-out $(FOTOS_SRCS),$(PDFSVC_SRCS))
	+@$(LOTE) $(BUILD)/user/pdfsvc fotos - base $(CC) $(FOTOS_SIMD) -DWI_NO_WEB_FORMATS -Isrc/apps ::: $(FOTOS_SRCS)
	$(CC) $(USER_CFLAGS) $(USER_PIE_LD) -Wl,-z,max-page-size=4096 -Wl,--build-id=none $(BUILD)/user/pdfsvc/*.o -o $@
NETSVC_SRCS = src/user/netsvc.c src/user/unet.c src/apps/web_net.c src/apps/web_inflate.c   # PARCHE 142
NETSVC_SRCS += src/core/tls13.c src/core/tlscrypto.c src/core/crypto.c src/core/x509.c src/core/tls_roots.c   # SOMA_316_RED_AISLADA: TLS fuera del nucleo
$(BUILD)/user/netsvc.elf: $(NETSVC_SRCS) src/user/sbxrt.h src/core/sbx_abi.h src/user/user.ld src/user/user_pie.ld src/apps/web_net.h src/arch/x86_64/usermode.h src/core/tls13.h src/core/x509.h src/core/tlscrypto.h src/core/tls_roots.h | $(BUILD)
	mkdir -p $(BUILD)/user/netsvc
	+@$(LOTE) $(BUILD)/user/netsvc netsvc_srcs - base $(CC) $(USER_CFLAGS) -DSOMA_NETSVC=1 -Isrc/apps -Isrc/net -Isrc/arch/x86_64 ::: $(NETSVC_SRCS)
	$(CC) $(USER_CFLAGS) $(USER_PIE_LD) -Wl,-z,max-page-size=4096 -Wl,--build-id=none $(BUILD)/user/netsvc/*.o -o $@
# SOMA_205: el proceso de ring 3 no tiene hilos del nucleo: la descarga asincrona de imagenes/scripts (SOMA_WEB_ASYNC_IMAGES=1, la que usa ejecutar.py)
# se fuerza a 0 aqui; en el proceso las descargas son sincronas. El motor que sigue en el nucleo conserva la bandera.
# SOMA_202: el NAVEGADOR AISLADO: el motor web entero como proceso de ring 3 (src/user/websvc.c, src/core/web_r3_abi.h).
WEBSVC_SRCS = src/user/websvc.c src/user/web_letras.c src/user/web_dl.c src/user/unet.c src/apps/web_page.c src/apps/web_html.c src/apps/web_css.c src/apps/web_layout.c $(wildcard src/apps/web_js_*.c) \
	src/apps/web_regex.c src/apps/web_font.c src/apps/web_net.c src/apps/web_inflate.c src/apps/web_img.c src/apps/web_jpeg.c src/core/jpeg.c \
	src/apps/bmp_dec.c src/drivers/fb.c src/ui/gui_font.c src/ui/soma_fonts.c src/core/tls13.c src/core/tlscrypto.c src/core/crypto.c src/core/x509.c src/core/tls_roots.c \
	src/apps/web_wfont.c src/apps/web_hcache.c
WEBSVC_INC = -Isrc/apps -Isrc/net -Isrc/arch/x86_64 -Isrc/drivers -Isrc/ui -Isrc/fs -Isrc/fonts -Isrc/icons -Isrc/lang -Isrc/agent -Isrc -Ithird_party/brotli/include
# SOMA_348_FUENTES_WEB: decodificador Brotli de Google (licencia MIT, third_party/brotli/LICENSE) para WOFF2, solo en el navegador de ring 3
BROTLI_SRCS = $(wildcard third_party/brotli/common/*.c) $(wildcard third_party/brotli/dec/*.c)
BROTLI_INC = -Ithird_party/brotli/soma -Ithird_party/brotli/include
# SOMA_1136_WEBGL: WebGL dentro del navegador aislado (src/user/gl). Cuenta con SSE2, y con AVX2 si la CPU lo tiene (vm8.c, que se elige al
# arrancar). -DSOMA_GL solo va en websvc: jsrun usa el mismo motor de JavaScript y no lleva dibujo.
GL_SRCS = $(filter-out src/user/gl/vm8.c,$(wildcard src/user/gl/*.c))
GL_CC = $(CC) $(filter-out -mgeneral-regs-only,$(USER_CFLAGS)) -msse2 -mfpmath=sse $(EXTRA_CFLAGS) -w -DSOMA_WEBSVC=1 -DSOMA_HILOS=1 -DSOMA_GL=1 $(WEBSVC_INC)
$(BUILD)/user/websvc.elf: $(GL_SRCS) src/user/gl/vm8.c src/arch/x86_64/fb_simd.c src/arch/x86_64/fb_simd.inc $(wildcard src/user/gl/*.h) $(wildcard src/user/gl/*.inc) $(WEBSVC_SRCS) src/apps/web_f64.c src/user/web_aes.c $(BROTLI_SRCS) $(HEADERS) src/user/user.ld src/user/user_pie.ld $(wildcard src/apps/*.ttf) $(wildcard src/apps/*.inc) | $(BUILD)
	mkdir -p $(BUILD)/user/websvc
	+@$(LOTE) $(BUILD)/user/websvc websvc_srcs - base $(CC) $(USER_CFLAGS) $(EXTRA_CFLAGS) -w -USOMA_WEB_ASYNC_IMAGES -DSOMA_WEB_ASYNC_IMAGES=0 -DSOMA_WEBSVC=1 -DSOMA_HILOS=1 -DSOMA_GL=1 $(WEBSVC_INC) ::: $(filter-out src/apps/web_js_run.c $(FOTOS_SRCS),$(WEBSVC_SRCS))
	+@$(LOTE) $(BUILD)/user/websvc fotos - base $(CC) $(FOTOS_SIMD) $(EXTRA_CFLAGS) -w -USOMA_WEB_ASYNC_IMAGES -DSOMA_WEB_ASYNC_IMAGES=0 -DSOMA_WEBSVC=1 -DSOMA_HILOS=1 -DSOMA_GL=1 $(WEBSVC_INC) ::: $(FOTOS_SRCS)   # SOMA_1638_FOTOS_SIMD
	+@$(LOTE) $(BUILD)/user/websvc jshw - base $(CC) $(filter-out -mgeneral-regs-only,$(USER_CFLAGS)) -msse2 -mfpmath=sse -fno-tree-vectorize -DSOMA_F64_HW=1 $(EXTRA_CFLAGS) -w -USOMA_WEB_ASYNC_IMAGES -DSOMA_WEB_ASYNC_IMAGES=0 -DSOMA_WEBSVC=1 -DSOMA_HILOS=1 -DSOMA_GL=1 $(WEBSVC_INC) ::: src/apps/web_js_run.c   # SOMA_1038: las cuentas del interprete, en el sitio
	+@$(LOTE) $(BUILD)/user/websvc br br_ base $(CC) $(USER_CFLAGS) -w $(BROTLI_INC) ::: $(BROTLI_SRCS)
	+@$(LOTE) $(BUILD)/user/websvc f64hw hw_ base $(CC) $(filter-out -mgeneral-regs-only,$(USER_CFLAGS)) -msse2 -mfpmath=sse -fno-tree-vectorize -DSOMA_F64_HW=1 $(EXTRA_CFLAGS) -w -DSOMA_WEBSVC=1 $(WEBSVC_INC) ::: src/apps/web_f64.c   # SOMA_845_F64_HW: los numeros de JS por SSE2
	+@$(LOTE) $(BUILD)/user/websvc aeshw aes_ base $(CC) $(filter-out -mgeneral-regs-only,$(USER_CFLAGS)) -msse2 $(EXTRA_CFLAGS) -w ::: src/user/web_aes.c   # SOMA_1002_CIFRADO: AES-NI
	+@$(LOTE) $(BUILD)/user/websvc fbsimd fbs_ base $(CC) $(filter-out -mgeneral-regs-only,$(USER_CFLAGS)) -msse2 -mstackrealign -fno-tree-vectorize $(EXTRA_CFLAGS) ::: src/arch/x86_64/fb_simd.c   # SOMA_1635_DIBUJO_SIMD
	+@$(LOTE) $(BUILD)/user/websvc gl gl_ base $(GL_CC) ::: $(GL_SRCS)
	+@$(LOTE) $(BUILD)/user/websvc gl8 gl_ base $(GL_CC) -mavx2 ::: src/user/gl/vm8.c
	$(CC) $(USER_CFLAGS) $(USER_PIE_LD) -Wl,-z,max-page-size=4096 -Wl,--build-id=none -Wl,--no-relax $(BUILD)/user/websvc/*.o -o $@
OBJS_ARCH += $(BUILD)/web_r3.o
# SOMA_311_CORREO_AISLADO: mimesvc, el lector de correo aislado (el mismo correo_core.c que el nucleo usa para IMAP y SMTP)
MIMESVC_SRCS = src/user/mimesvc.c src/apps/correo_core.c src/apps/contactos_core.c   # SOMA_357_CONTACTOS: + el lector de vCard
# SOMA_358_HOJA: + los lectores de hojas de calculo (XLSX, ODS, CSV)
MIMESVC_SRCS += src/apps/hoja_core.c src/apps/hoja_graf.c src/apps/hoja_zip.c src/apps/hoja_zip_lee.c src/apps/hoja_xlsx.c src/apps/hoja_xlsx_lee.c src/apps/hoja_ods.c src/apps/hoja_ods_lee.c src/apps/web_f64.c src/apps/web_inflate.c src/core/png_enc.c
MIMESVC_SRCS += src/apps/doc_core.c src/apps/doc_fmt.c src/apps/doc_fmt_lee.c   # SOMA_368_DOCUMENTOS: + los lectores de documentos (DOCX, ODT)
MIMESVC_SRCS += src/apps/pres_core.c src/apps/pres_pptx_lee.c   # SOMA_635_PRES_PPTX: + el lector de PowerPoint
$(BUILD)/user/mimesvc.elf: $(MIMESVC_SRCS) src/user/sbxrt.h src/core/sbx_abi.h src/user/user.ld src/user/user_pie.ld src/apps/correo_core.h src/apps/contactos_core.h src/apps/hoja_core.h src/apps/hoja_fmt.h src/apps/hoja_util.h src/apps/hoja_formula.inc src/apps/hoja_ops.inc src/apps/doc_core.h src/apps/doc_fmt.h src/apps/pres_core.h src/apps/pres_pptx.h src/apps/pres_datos.inc src/apps/pres_pptx_lee_pro.inc | $(BUILD)
	mkdir -p $(BUILD)/user/mimesvc
	+@$(LOTE) $(BUILD)/user/mimesvc mimesvc_srcs - base $(CC) $(USER_CFLAGS) -Isrc/apps ::: $(MIMESVC_SRCS)
	$(CC) $(USER_CFLAGS) $(USER_PIE_LD) -Wl,-z,max-page-size=4096 -Wl,--build-id=none $(BUILD)/user/mimesvc/*.o -o $@
# SOMA_312_WEB_AISLADA: leesvc, el lector aislado de lo que el agente trae de Internet
LEESVC_SRCS = src/user/leesvc.c src/agent/web_lee.c src/agent/busca_web.c src/apps/noticias_rss.c src/apps/wiki_md.c   # SOMA_337_NOTICIAS: + canales RSS; SOMA_438_WIKIPEDIA: + articulos de las ZIM
$(BUILD)/user/leesvc.elf: $(LEESVC_SRCS) src/user/sbxrt.h src/core/sbx_abi.h src/user/user.ld src/user/user_pie.ld src/agent/web_lee.h src/agent/busca_web.h src/apps/yt_inner.h src/apps/yt_proto.h src/apps/noticias_rss.h src/apps/wiki_md.h | $(BUILD)
	mkdir -p $(BUILD)/user/leesvc
	+@$(LOTE) $(BUILD)/user/leesvc leesvc_srcs - base $(CC) $(USER_CFLAGS) -Isrc/agent ::: $(LEESVC_SRCS)
	$(CC) $(USER_CFLAGS) $(USER_PIE_LD) -Wl,-z,max-page-size=4096 -Wl,--build-id=none $(BUILD)/user/leesvc/*.o -o $@
# SOMA_326_TUNEL_TLS: tlstun, el tunel TLS de ring 3 (una conexion por proceso) para el correo y YouTube nativo
# SOMA_1639_CIFRADO_AGIL: AES por instrucciones (web_aes.c, el del navegador), tambien en los tuneles TLS y SSH
AES_HW = $(filter-out -mgeneral-regs-only,$(USER_CFLAGS)) -msse2 $(EXTRA_CFLAGS) -w
TLSTUN_SRCS = src/user/tlstun.c src/user/unet.c src/core/tls13.c src/core/tlscrypto.c src/core/crypto.c src/core/x509.c src/core/tls_roots.c
$(BUILD)/user/tlstun.elf: $(TLSTUN_SRCS) src/user/web_aes.c src/user/sbxrt.h src/core/sbx_abi.h src/core/tun_abi.h src/user/user.ld src/user/user_pie.ld src/arch/x86_64/usermode.h src/core/tls13.h src/core/x509.h src/core/tlscrypto.h src/core/tls_roots.h | $(BUILD)
	mkdir -p $(BUILD)/user/tlstun
	+@$(LOTE) $(BUILD)/user/tlstun tlstun_srcs - base $(CC) $(USER_CFLAGS) -DSOMA_NETSVC=1 -Isrc/net -Isrc/arch/x86_64 ::: $(TLSTUN_SRCS)
	+@$(LOTE) $(BUILD)/user/tlstun aeshw aes_ base $(CC) $(AES_HW) ::: src/user/web_aes.c   # SOMA_1639_CIFRADO_AGIL
	$(CC) $(USER_CFLAGS) $(USER_PIE_LD) -Wl,-z,max-page-size=4096 -Wl,--build-id=none $(BUILD)/user/tlstun/*.o -o $@
$(BUILD)/user/imgdec.elf $(BUILD)/user/zdec.elf $(BUILD)/user/pdfsvc.elf $(BUILD)/user/netsvc.elf $(BUILD)/user/mimesvc.elf: $(HEADERS_R3)
$(BUILD)/user/leesvc.elf $(BUILD)/user/tlstun.elf $(BUILD)/user/sshtun.elf $(BUILD)/user/jsrun.elf $(BUILD)/user/smbsvc.elf: $(HEADERS_R3)
# SOMA_613_SMB: smbsvc, el cliente de carpetas compartidas de ring 3 (una operacion por proceso)
SMBSVC_SRCS = src/user/smbsvc.c src/user/unet.c src/net/smb2_proto.c src/net/smb_md.c src/core/tlscrypto.c src/core/crypto.c
$(BUILD)/user/smbsvc.elf: $(SMBSVC_SRCS) src/user/sbxrt.h src/core/sbx_abi.h src/core/smb_abi.h src/net/smb2_proto.h src/net/smb_md.h src/user/user.ld src/user/user_pie.ld src/arch/x86_64/usermode.h | $(BUILD)
	mkdir -p $(BUILD)/user/smbsvc
	+@$(LOTE) $(BUILD)/user/smbsvc smbsvc_srcs - base $(CC) $(USER_CFLAGS) -DSOMA_NETSVC=1 -Isrc/net -Isrc/core -Isrc/arch/x86_64 ::: $(SMBSVC_SRCS)
	$(CC) $(USER_CFLAGS) $(USER_PIE_LD) -Wl,-z,max-page-size=4096 -Wl,--build-id=none $(BUILD)/user/smbsvc/*.o -o $@
# SOMA_370_SSH: sshtun, el cliente SSH de ring 3 (una conexion por proceso)
SSHTUN_SRCS = src/user/sshtun.c src/user/unet.c src/net/ssh_proto.c src/core/ed25519.c src/core/tlscrypto.c src/core/crypto.c src/core/x509.c
$(BUILD)/user/sshtun.elf: $(SSHTUN_SRCS) src/user/web_aes.c src/user/sbxrt.h src/core/sbx_abi.h src/core/ssh_abi.h src/user/user.ld src/user/user_pie.ld src/arch/x86_64/usermode.h src/net/ssh_proto.h src/core/ed25519.h src/core/x509.h src/core/tlscrypto.h | $(BUILD)
	mkdir -p $(BUILD)/user/sshtun
	+@$(LOTE) $(BUILD)/user/sshtun sshtun_srcs - base $(CC) $(USER_CFLAGS) -DSOMA_NETSVC=1 -Isrc/net -Isrc/core -Isrc/arch/x86_64 ::: $(SSHTUN_SRCS)
	+@$(LOTE) $(BUILD)/user/sshtun aeshw aes_ base $(CC) $(AES_HW) ::: src/user/web_aes.c   # SOMA_1639_CIFRADO_AGIL
	$(CC) $(USER_CFLAGS) $(USER_PIE_LD) -Wl,-z,max-page-size=4096 -Wl,--build-id=none $(BUILD)/user/sshtun/*.o -o $@
# SOMA_589_BLUETOOTH: btsvc, la pila Bluetooth de ring 3 (un proceso mientras esta encendido)
$(BUILD)/user/btsvc.elf: src/user/btsvc.c src/user/bt_clasico.inc src/core/sbc_enc.c src/core/sbc_enc.h src/core/sbc_tablas.inc src/core/bt_le.c src/core/bt_le.h src/core/hid_proto.c src/core/crypto.c src/core/x509.c src/core/tlscrypto.c src/user/sbxrt.h src/core/sbx_abi.h src/core/bt_abi.h src/core/obs_meta.h src/user/user.ld src/user/user_pie.ld src/arch/x86_64/usermode.h | $(BUILD)
	mkdir -p $(BUILD)/user/btsvc
	$(CC) $(USER_CFLAGS) -c src/user/btsvc.c -o $(BUILD)/user/btsvc/btsvc.o
	$(CC) $(USER_CFLAGS) -c src/core/bt_le.c -o $(BUILD)/user/btsvc/bt_le.o
	$(CC) $(USER_CFLAGS) -c src/core/sbc_enc.c -o $(BUILD)/user/btsvc/sbc_enc.o   # SOMA_608_BLUETOOTH_AUDIO
	$(CC) $(USER_CFLAGS) -c src/core/hid_proto.c -o $(BUILD)/user/btsvc/hid_proto.o
	$(CC) $(USER_CFLAGS) -c src/core/crypto.c -o $(BUILD)/user/btsvc/crypto.o
	$(CC) $(USER_CFLAGS) -c src/core/x509.c -o $(BUILD)/user/btsvc/x509.o
	$(CC) $(USER_CFLAGS) -c src/core/tlscrypto.c -o $(BUILD)/user/btsvc/tlscrypto.o
	$(CC) $(USER_CFLAGS) $(USER_PIE_LD) -Wl,-z,max-page-size=4096 -Wl,--build-id=none $(BUILD)/user/btsvc/*.o -o $@
# SOMA_588_COMPRESOR_AISLADO: arcsvc, el Compresor de ring 3 (un proceso por operacion): reconoce, lista, descomprime y descifra
ARCSVC_SRCS = src/user/arcsvc.c src/apps/arc_motor.c src/apps/arc_core.c src/apps/arc_ops.c src/apps/arc_flujos.c src/apps/arc_util.c src/apps/arc_7z.c \
	src/apps/arc_rar.c src/apps/arc_inflate.c src/apps/arc_deflate.c src/apps/arc_lzma.c src/apps/arc_bz2.c src/apps/arc_vdec.c src/apps/arc_rardec.c \
	src/apps/arc_ppmd.c src/apps/zstd_dec.c src/core/crypto.c src/core/tlscrypto.c
$(BUILD)/user/arcsvc.elf: $(ARCSVC_SRCS) $(wildcard src/apps/arc_*.h) src/user/sbxrt.h src/core/sbx_abi.h src/core/arc_abi.h src/user/user.ld src/user/user_pie.ld src/arch/x86_64/usermode.h | $(BUILD)
	mkdir -p $(BUILD)/user/arcsvc
	+@$(LOTE) $(BUILD)/user/arcsvc arcsvc_srcs - base $(CC) $(USER_CFLAGS) -Isrc/apps -Isrc/core -Isrc/arch/x86_64 ::: $(ARCSVC_SRCS)
	$(CC) $(USER_CFLAGS) $(USER_PIE_LD) -Wl,-z,max-page-size=4096 -Wl,--build-id=none $(BUILD)/user/arcsvc/*.o -o $@
# SOMA_577_EMULADORES_FUERA: emusvc, las consolas de ring 3 (un proceso por partida). Los emuladores salen del nucleo x86_64: alli
# solo queda la ficha de cada consola (emu_sis.c con EMU_FICHA) para reconocer las ROM.
EMUSVC_SRCS = src/user/emusvc.c src/apps/emu_sis.c $(EMU_NUEVOS) src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/md_core.c src/apps/sms.c \
	src/apps/cpu6502.c src/apps/nes.c src/apps/cpu65816.c src/apps/spc700.c src/apps/snes.c src/apps/snes_ppu.c src/apps/snes_apu.c src/apps/a26.c src/apps/ng.c src/apps/ng_son.c src/apps/ng_zip.c src/apps/arc_inflate.c src/apps/emu_filtro.c
$(BUILD)/user/emusvc.elf: $(EMUSVC_SRCS) $(HEADERS_R3) src/user/sbxrt.h src/core/sbx_abi.h src/core/emu_abi.h src/user/user.ld src/user/user_pie.ld src/arch/x86_64/usermode.h | $(BUILD)
	mkdir -p $(BUILD)/user/emusvc
	+@$(LOTE) $(BUILD)/user/emusvc emusvc_srcs - base $(CC) $(USER_CFLAGS) -Isrc/apps -Isrc/arch/x86_64 ::: $(EMUSVC_SRCS)
	$(CC) $(USER_CFLAGS) $(USER_PIE_LD) -Wl,-z,max-page-size=4096 -Wl,--build-id=none $(BUILD)/user/emusvc/*.o -o $@
# SOMA_1224_MAC_VENTANA: macsvc, SOMA MAC en ring 3
MACSVC_SRCS = src/user/macsvc.c $(MAC_SRCS)
$(BUILD)/user/macsvc.elf: $(MACSVC_SRCS) $(HEADERS_R3) src/user/sbxrt.h src/core/sbx_abi.h src/core/mac_abi.h src/apps/mac_maq.h src/apps/ap_maq.h src/apps/lisa_maq.h src/apps/cpu6502.h src/apps/mac_motor.h src/apps/mac_sony.h src/apps/mac_cpu.h src/apps/mac_cpu_mmu.inc src/apps/mac_cpu_040.inc src/apps/mac_cpu_fpu.inc src/apps/mac_ii_rom.h src/apps/md_m68k.h src/user/user.ld src/user/user_pie.ld src/arch/x86_64/usermode.h | $(BUILD)
	mkdir -p $(BUILD)/user/macsvc
	+@$(LOTE) $(BUILD)/user/macsvc macsvc_srcs - base $(CC) $(USER_CFLAGS) -fwrapv -Isrc/apps -Isrc/arch/x86_64 ::: $(MACSVC_SRCS)
	$(CC) $(USER_CFLAGS) $(USER_PIE_LD) -Wl,-z,max-page-size=4096 -Wl,--build-id=none $(BUILD)/user/macsvc/*.o -o $@
# SOMA_1203_PC_VENTANA: pcsvc, SOMA PC en ring 3 (un proceso por maquina encendida)
PCSVC_SRCS = src/user/pcsvc.c $(PC_SRCS)
$(BUILD)/user/pcsvc.elf: $(PCSVC_SRCS) src/apps/pc_cpu_op.inc src/apps/pc_cpu_fpu.inc src/apps/pc_cpu_mmx.inc $(HEADERS_R3) src/user/sbxrt.h src/core/sbx_abi.h src/core/pc_abi.h src/core/pc_red_abi.h src/user/user.ld src/user/user_pie.ld src/arch/x86_64/usermode.h | $(BUILD)
	mkdir -p $(BUILD)/user/pcsvc
	+@$(LOTE) $(BUILD)/user/pcsvc pcsvc_srcs - base $(CC) $(USER_CFLAGS) -fwrapv -Isrc/apps -Isrc/arch/x86_64 ::: $(PCSVC_SRCS)
	$(CC) $(USER_CFLAGS) $(USER_PIE_LD) -Wl,-z,max-page-size=4096 -Wl,--build-id=none $(BUILD)/user/pcsvc/*.o -o $@
$(BUILD)/pc_cpu.o: src/apps/pc_cpu_op.inc src/apps/pc_cpu_fpu.inc src/apps/pc_cpu_mmx.inc
$(BUILD)/emu_ficha.o: src/apps/emu_sis.c $(KDEPS) | $(BUILD)
	$(CC) $(CFLAGS) -DEMU_FICHA -c $< -o $@
$(BUILD)/ng_zip_ficha.o: src/apps/ng_zip.c $(KDEPS) | $(BUILD)
	$(CC) $(CFLAGS) -DNGZ_FICHA -c $< -o $@
# SOMA_731_DECONSTRUCTOR: decosvc, el Deconstructor de Consolas (un proceso por operacion): deshace una ROM en su carpeta o la vuelve a
# montar, con el emulador de la consola; los archivos se los da y se los guarda el nucleo
# SOMA_1411_NEOGEO_ESTUDIO: lo que llevan las pruebas de la ventana del estudio (tests/ng_est_1411.h)
NEOEST_FL = -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -DWEB_HOST_TEST -Itests/stubs_textos -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons
NEOEST_SRCS = tests/stubs_fb_nada.c tests/stubs_selector.c src/ui/textfield.c src/apps/codeedit.c tests/layhost/fbhost.c src/apps/web_font.c src/ui/soma_fonts.c src/apps/ng_zip.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c
DECO_SRCS = src/apps/deco.c src/apps/deco_lr.c src/apps/deco_png.c src/apps/deco_gb.c src/apps/deco_md.c src/apps/deco_68k.c src/apps/deco_nes.c src/apps/deco_6502.c src/apps/deco_sms.c src/apps/deco_z80.c src/apps/deco_snes.c src/apps/deco_65816.c src/apps/deco_pce.c src/apps/deco_huc.c src/apps/deco_gba.c src/apps/deco_arm.c src/apps/deco_a26.c src/apps/deco_sg.c src/apps/deco_msx.c src/apps/deco_cv.c src/apps/deco_a78.c src/apps/deco_ng.c src/apps/deco_ws.c src/apps/deco_v30.c src/apps/deco_lynx.c src/apps/deco_32x.c src/apps/deco_sh2.c src/apps/deco_c64.c src/apps/deco_cpc.c src/apps/deco_ngp.c src/apps/deco_t900.c src/apps/neo_ens.c src/apps/neo_ns.c src/apps/neo_dat.c src/apps/neo_son.c src/apps/neo_proy.c src/apps/neo_des.c src/apps/neo_prue.c   # SOMA_734: la Mega Drive; SOMA_777: la NES; SOMA_778: Master System y Game Gear; SOMA_779: Super Nintendo; SOMA_780: PC Engine; SOMA_781: Game Boy Advance; SOMA_782: Atari 2600; SOMA_783: SG-1000; SOMA_784: MSX; SOMA_785: ColecoVision; SOMA_786: Atari 7800; SOMA_787: Neo Geo; SOMA_788: WonderSwan; SOMA_789: Lynx; SOMA_790: 32X; SOMA_791: Commodore 64; SOMA_792: Amstrad CPC; SOMA_793: Neo Geo Pocket
DECO_NES_EMU = src/apps/nes.c src/apps/cpu6502.c src/apps/sms.c src/apps/snes.c src/apps/snes_ppu.c src/apps/snes_apu.c src/apps/spc700.c src/apps/cpu65816.c src/apps/pce.c src/apps/huc6280.c src/apps/gba.c src/apps/gba_ppu.c src/apps/gba_bios.c src/apps/arm7.c src/apps/a26.c src/apps/sg.c src/apps/tms9918.c src/apps/sn76489.c src/apps/msx.c src/apps/ay8910.c src/apps/coleco.c src/apps/a78.c src/apps/ng.c src/apps/ng_son.c src/apps/ws.c src/apps/v30mz.c src/apps/lynx.c src/apps/lynx_suzy.c src/apps/w65c02.c src/apps/s32x.c src/apps/sh2.c src/apps/c64.c src/apps/c64_vic.c src/apps/c64_sid.c src/apps/cpc.c src/apps/cpc_fdc.c src/apps/ngp.c src/apps/tlcs900.c   # SOMA_777: la NES (y SOMA_778: la Master System; SOMA_779: la Super Nintendo; SOMA_780: la PC Engine; SOMA_781: la GBA; SOMA_782: la Atari 2600; SOMA_783: la SG-1000; SOMA_784: el MSX; SOMA_785: la ColecoVision; SOMA_786: el 7800; SOMA_787: la Neo Geo; SOMA_788: la WonderSwan; SOMA_789: el Lynx; SOMA_790: el 32X; SOMA_791: el C64; SOMA_792: el CPC; SOMA_793: la Neo Geo Pocket) que juega el Deconstructor (las pruebas que no la traen ya)
DECOSVC_SRCS = src/user/decosvc.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/emu_bios_libres.c src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c
$(BUILD)/user/decosvc.elf: $(DECOSVC_SRCS) src/apps/deco.h src/apps/deco_int.h src/apps/neo_ens.h src/apps/neo_ns.h src/apps/neo_dat.h src/apps/neo_tex.inc src/apps/neo_textos.h src/apps/neo_prue.h src/apps/neo_son.h src/apps/neo_ns_tipos.inc src/apps/neo_ns_gen.inc src/apps/neo_des.h src/apps/neo_proy.h src/apps/neo_plantilla.h src/apps/ng_bios.h src/apps/ng_medida.h src/apps/ng_chip.inc src/apps/pc_letra8.h src/apps/gb.h src/apps/dmg_son.h src/apps/nes.h src/apps/cpu6502.h src/apps/sms.h src/apps/md_z80.h src/apps/snes.h src/apps/cpu65816.h src/apps/spc700.h src/apps/pce.h src/apps/huc6280.h src/apps/gba.h src/apps/arm7.h src/apps/a26.h src/apps/sg.h src/apps/tms9918.h src/apps/sn76489.h src/apps/msx.h src/apps/ay8910.h src/apps/coleco.h src/apps/a78.h src/apps/ng.h src/apps/ws.h src/apps/v30mz.h src/apps/lynx.h src/apps/w65c02.h src/apps/s32x.h src/apps/sh2.h src/apps/c64.h src/apps/cpc.h src/apps/ngp.h src/apps/tlcs900.h src/apps/ng_son.h src/apps/emu_bios_libres.h third_party/cbios/cbios_main_msx1.rom third_party/cbios/cbios_logo_msx1.rom src/user/sbxrt.h src/core/sbx_abi.h src/core/deco_abi.h src/user/user.ld src/user/user_pie.ld src/arch/x86_64/usermode.h | $(BUILD)
	mkdir -p $(BUILD)/user/decosvc
	+@$(LOTE) $(BUILD)/user/decosvc decosvc_srcs - base $(CC) $(USER_CFLAGS) -Isrc/apps -Isrc/core -Isrc/arch/x86_64 ::: $(DECOSVC_SRCS)
	$(CC) $(USER_CFLAGS) $(USER_PIE_LD) -Wl,-z,max-page-size=4096 -Wl,--build-id=none $(BUILD)/user/decosvc/*.o -o $@

$(BUILD)/sbxprogs.o: $(BUILD)/user/imgdec.elf $(BUILD)/user/sbxevil.elf $(BUILD)/user/zdec.elf $(BUILD)/user/pdfsvc.elf $(BUILD)/user/netsvc.elf $(BUILD)/user/mimesvc.elf $(BUILD)/user/leesvc.elf $(BUILD)/user/tlstun.elf $(BUILD)/user/sshtun.elf $(BUILD)/user/arcsvc.elf $(BUILD)/user/btsvc.elf $(BUILD)/user/smbsvc.elf
	cd $(BUILD)/user && $(LD) -z noexecstack -r -b binary -o ../sbxprogs.o imgdec.elf sbxevil.elf zdec.elf pdfsvc.elf netsvc.elf mimesvc.elf leesvc.elf tlstun.elf sshtun.elf arcsvc.elf btsvc.elf smbsvc.elf
$(BUILD)/sandbox_test.o: src/arch/x86_64/sbx_testimg.h
# SOMA_237_PYTHON: interprete de Python (MicroPython, third_party/micropython, MIT) como programa de ring 3 con SSE (como ssetest).
# Va dentro del nucleo (orden "python"), no en /bin. Sin -Isrc/core: ulib.h debe ver el errno.h de la biblioteca del sistema.
PY_DIR = third_party/micropython
PY_SRCS = $(wildcard $(PY_DIR)/py/*.c) $(wildcard $(PY_DIR)/extmod/*.c) $(PY_DIR)/shared/runtime/gchelper_generic.c $(PY_DIR)/libc/string0.c
PY_LIBM = $(wildcard $(PY_DIR)/libm_dbl/*.c)
PY_CFLAGS = $(filter-out -mgeneral-regs-only -Isrc/core,$(USER_CFLAGS)) -msse2 -mfpmath=sse -fno-tree-vectorize -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 \
	-DNDEBUG -Isrc/user -isystem src/user/python -isystem $(PY_DIR)
$(BUILD)/user/python.elf: $(PY_SRCS) $(PY_LIBM) src/user/python.c src/user/python/mpconfigport.h src/user/ulib.h src/user/user.ld src/user/user_pie.ld \
		$(wildcard $(PY_DIR)/py/*.h) $(wildcard $(PY_DIR)/genhdr/*.h) $(wildcard $(PY_DIR)/lib/re1.5/*) $(wildcard $(PY_DIR)/libm_dbl/*.h) $(wildcard $(PY_DIR)/libm_dbl/include/*.h) | $(BUILD)
	mkdir -p $(BUILD)/user/python
	+@$(LOTE) $(BUILD)/user/python py_srcs - base $(CC) $(PY_CFLAGS) -w ::: $(PY_SRCS)
	+@$(LOTE) $(BUILD)/user/python m m_ base $(CC) $(PY_CFLAGS) -w -I$(PY_DIR)/libm_dbl/include ::: $(PY_LIBM)
	$(CC) $(PY_CFLAGS) -c src/user/python.c -o $(BUILD)/user/python/soma_python.o
	$(CC) $(PY_CFLAGS) $(USER_PIE_LD) -Wl,-z,max-page-size=4096 -Wl,--build-id=none -Wl,--no-relax $(BUILD)/user/python/*.o -lgcc -o $@
# SOMA_252_VIDEO_NATIVO: reproductor de video nativo (MP4: H.264 + AAC) como proceso de ring 3. Decodificadores de terceros con
# licencia Apache 2.0: third_party/libavc (H.264, el de Android) y third_party/libxaac (AAC). Va dentro del nucleo (vplay_sys.c).
VP_AVC = third_party/libavc
VP_XAAC = third_party/libxaac
VP_HEVC = third_party/libhevc
VP_HEVC_SRCS = $(wildcard $(VP_HEVC)/common/*.c) $(wildcard $(VP_HEVC)/decoder/*.c)   # SOMA_582_MEDIA_HEVC
VP_HEVC_INC = -I$(VP_HEVC)/common -I$(VP_HEVC)/decoder -DX86 -DENABLE_MAIN_REXT_PROFILE -DDISABLE_AVX2 -DDISABLE_SEI
# SOMA_863_VIDEO_SIMD: las rutinas SSE4.2 de las dos bibliotecas (x86/; las AVX2 de libavc no dan la imagen exacta y no se copian). Cada archivo se compila SOLO con su juego de
# instrucciones (las "ssse3" con -msse4.2, como en Android: usan SSE4.1; el resto del reproductor sigue en SSE2 y corre en
# cualquier x86_64) y se eligen al abrir el video segun la CPU (src/user/vplay/vp_simd.h). Los selectores y las tablas, sin banderas: solo rellenan punteros y datos.
VP_X86_SEL = $(wildcard $(VP_AVC)/x86/*function_selector*.c $(VP_HEVC)/x86/*function_selector*.c)
VP_AVC_X86_SSSE3 = $(filter-out $(VP_X86_SEL),$(wildcard $(VP_AVC)/x86/*ssse3*.c))
VP_AVC_X86_SSE42 = $(filter-out $(VP_X86_SEL),$(wildcard $(VP_AVC)/x86/*sse42*.c))
VP_AVC_X86_BASE = $(filter-out $(VP_AVC_X86_SSSE3) $(VP_AVC_X86_SSE42),$(wildcard $(VP_AVC)/x86/*.c))
VP_HEVC_X86_SSSE3 = $(filter-out $(VP_X86_SEL),$(wildcard $(VP_HEVC)/x86/*ssse3*.c))
VP_HEVC_X86_SSE42 = $(filter-out $(VP_X86_SEL),$(wildcard $(VP_HEVC)/x86/*sse42*.c))
VP_HEVC_X86_BASE = $(filter-out $(VP_HEVC_X86_SSSE3) $(VP_HEVC_X86_SSE42),$(wildcard $(VP_HEVC)/x86/*.c))
VP_X86_SRCS = $(wildcard $(VP_AVC)/x86/*.c $(VP_HEVC)/x86/*.c)
VP_VPX = third_party/libvpx
# SOMA_583_MEDIA_WEBM: solo el decodificador VP9. SOMA_866_VP9_SIMD: con la configuracion x86_64 (config/x86_64: intrinsecos SSE2, SSSE3 y
# AVX2 elegidos al arrancar segun la CPU, sin ensamblador); config/vpx_config.c es la generica (el banco en un anfitrion que no es x86)
VP_VPX_SRCS = $(filter-out $(VP_VPX)/config/vpx_config.c,$(shell find $(VP_VPX) -name '*.c'))
VP_VPX_SSSE3 = $(filter %_ssse3.c,$(VP_VPX_SRCS))
VP_VPX_AVX2 = $(filter %_avx2.c,$(VP_VPX_SRCS))
VP_VPX_BASE = $(filter-out $(VP_VPX_SSSE3) $(VP_VPX_AVX2),$(VP_VPX_SRCS))
VP_VPX_INC = -I$(VP_VPX) -I$(VP_VPX)/config/x86_64 -Isrc/user/vplay/pthread   # SOMA_865_VP9_HILOS: el <pthread.h> de ring 3 (src/user/vplay/pthread)
VP_OPUS = third_party/opus
VP_OPUS_SRCS = $(shell find $(VP_OPUS) -name '*.c')
VP_OPUS_INC = -I$(VP_OPUS)/include -I$(VP_OPUS)/celt -I$(VP_OPUS)/silk -I$(VP_OPUS)/silk/float -I$(VP_OPUS)/src -DOPUS_BUILD -DUSE_ALLOCA
VP_AVC_SRCS = $(wildcard $(VP_AVC)/common/*.c) $(wildcard $(VP_AVC)/decoder/*.c)
VP_XAAC_SRCS = $(wildcard $(VP_XAAC)/common/*.c) $(wildcard $(VP_XAAC)/decoder/*.c) $(wildcard $(VP_XAAC)/decoder/drc_src/*.c) $(wildcard $(VP_XAAC)/decoder/generic/*.c)
VP_CFLAGS = $(filter-out -mgeneral-regs-only -Isrc/core -Wall -Wextra,$(USER_CFLAGS)) -msse2 -mfpmath=sse -fno-math-errno -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 -DNDEBUG
VP_AVC_INC = -I$(VP_AVC)/common -I$(VP_AVC)/decoder -DX86
VP_XAAC_INC = -I$(VP_XAAC)/common -I$(VP_XAAC)/decoder -I$(VP_XAAC)/decoder/drc_src
$(BUILD)/user/vplay.elf: $(VP_AVC_SRCS) $(VP_XAAC_SRCS) $(VP_HEVC_SRCS) $(VP_X86_SRCS) $(VP_VPX_SRCS) $(VP_OPUS_SRCS) $(shell find $(VP_VPX) $(VP_OPUS) -name '*.h') $(wildcard $(VP_HEVC)/*/*.h) $(wildcard $(VP_AVC)/*/*.h) $(wildcard $(VP_XAAC)/*/*.h) $(wildcard $(VP_XAAC)/decoder/*/*.h) $(wildcard src/user/vplay/*) $(wildcard third_party/audio/*) src/core/h264_enc.c src/core/h264_enc.h src/core/aac_enc.c src/core/aac_enc.h \
		src/user/ulib.h src/user/user.ld $(PY_LIBM) | $(BUILD)
	mkdir -p $(BUILD)/user/vplay
	+@$(LOTE) $(BUILD)/user/vplay avc avc_ base $(CC) $(VP_CFLAGS) $(VP_AVC_INC) -w ::: $(VP_AVC_SRCS)
	+@$(LOTE) $(BUILD)/user/vplay xa xa_ base $(CC) $(VP_CFLAGS) $(VP_XAAC_INC) -w -Wno-incompatible-pointer-types ::: $(VP_XAAC_SRCS)   # SOMA_300_CI: libxaac mezcla WORD16/WORD32 en punteros a funcion; gcc 14 lo da como error aunque haya -w
	+@$(LOTE) $(BUILD)/user/vplay hevc hevc_ base $(CC) $(VP_CFLAGS) $(VP_HEVC_INC) -w ::: $(VP_HEVC_SRCS)   # SOMA_582_MEDIA_HEVC
	+@$(LOTE) $(BUILD)/user/vplay avcx avcx_ base $(CC) $(VP_CFLAGS) $(VP_AVC_INC) -w ::: $(VP_AVC_X86_BASE)   # SOMA_863_VIDEO_SIMD
	+@$(LOTE) $(BUILD)/user/vplay avcx3 avcx_ base $(CC) $(VP_CFLAGS) -msse4.2 $(VP_AVC_INC) -w ::: $(VP_AVC_X86_SSSE3)
	+@$(LOTE) $(BUILD)/user/vplay avcx4 avcx_ base $(CC) $(VP_CFLAGS) -msse4.2 $(VP_AVC_INC) -w ::: $(VP_AVC_X86_SSE42)
	+@$(LOTE) $(BUILD)/user/vplay hevcx hevcx_ base $(CC) $(VP_CFLAGS) $(VP_HEVC_INC) -w ::: $(VP_HEVC_X86_BASE)
	+@$(LOTE) $(BUILD)/user/vplay hevcx3 hevcx_ base $(CC) $(VP_CFLAGS) -msse4.2 $(VP_HEVC_INC) -w ::: $(VP_HEVC_X86_SSSE3)
	+@$(LOTE) $(BUILD)/user/vplay hevcx4 hevcx_ base $(CC) $(VP_CFLAGS) -msse4.2 $(VP_HEVC_INC) -w ::: $(VP_HEVC_X86_SSE42)
	+@$(LOTE) $(BUILD)/user/vplay vpx vpx_ base $(CC) $(VP_CFLAGS) $(VP_VPX_INC) -w ::: $(VP_VPX_BASE)   # SOMA_583_MEDIA_WEBM
	+@$(LOTE) $(BUILD)/user/vplay vpx3 vpx_ base $(CC) $(VP_CFLAGS) -mssse3 $(VP_VPX_INC) -w ::: $(VP_VPX_SSSE3)   # SOMA_866_VP9_SIMD
	+@$(LOTE) $(BUILD)/user/vplay vpx4 vpx_ base $(CC) $(VP_CFLAGS) -mavx2 $(VP_VPX_INC) -w ::: $(VP_VPX_AVX2)
	+@$(LOTE) $(BUILD)/user/vplay opus opus_ base $(CC) $(VP_CFLAGS) $(VP_OPUS_INC) -w ::: $(VP_OPUS_SRCS)
	+@$(LOTE) $(BUILD)/user/vplay m m_ base $(CC) $(VP_CFLAGS) -w -I$(PY_DIR)/libm_dbl/include ::: $(PY_LIBM)
	$(CC) $(VP_CFLAGS) -Wall -Wextra $(VP_AVC_INC) -c src/user/vplay/vp_vdec.c -o $(BUILD)/user/vplay/vp_vdec.o
	$(CC) $(VP_CFLAGS) -Wall -Wextra $(VP_HEVC_INC) -c src/user/vplay/vp_hdec.c -o $(BUILD)/user/vplay/vp_hdec.o
	$(CC) $(VP_CFLAGS) -Wall -Wextra $(VP_VPX_INC) -c src/user/vplay/vp_vp9.c -o $(BUILD)/user/vplay/vp_vp9.o
	$(CC) $(VP_CFLAGS) -Wall -Wextra $(VP_OPUS_INC) -c src/user/vplay/vp_opus.c -o $(BUILD)/user/vplay/vp_opus.o
	$(CC) $(VP_CFLAGS) -Wall -Wextra $(VP_XAAC_INC) -c src/user/vplay/vp_adec.c -o $(BUILD)/user/vplay/vp_adec.o
	$(CC) $(VP_CFLAGS) -w -Ithird_party/audio -I$(PY_DIR)/libm_dbl/include -c src/user/vplay/vp_aud.c -o $(BUILD)/user/vplay/vp_aud.o   # SOMA_581_MEDIA_AUDIO: MP3, FLAC y Ogg Vorbis
	$(CC) $(VP_CFLAGS) -w -Ithird_party/audio -I$(PY_DIR)/libm_dbl/include -c src/user/vplay/vp_ogg.c -o $(BUILD)/user/vplay/vp_ogg.o
	$(CC) $(VP_CFLAGS) -Wall -Wextra -Werror -c src/user/vplay/vp_core.c -o $(BUILD)/user/vplay/vp_core.o
	$(CC) $(VP_CFLAGS) -Wall -Wextra -Werror -Isrc/core -c src/user/vplay/vp_cod.c -o $(BUILD)/user/vplay/vp_cod.o   # SOMA_631_MONTAJE_RING3: exportar en ring 3
	$(CC) $(VP_CFLAGS) -Wall -Wextra -Isrc/core -c src/core/h264_enc.c -o $(BUILD)/user/vplay/enc_h264.o
	$(CC) $(VP_CFLAGS) -Wall -Wextra -Isrc/core -c src/core/aac_enc.c -o $(BUILD)/user/vplay/enc_aac.o
	$(CC) $(VP_CFLAGS) -Wall -Wextra -Werror -fno-builtin -c src/user/vplay/vp_libc.c -o $(BUILD)/user/vplay/vp_libc.o
	$(CC) $(VP_CFLAGS) $(USER_PIE_LD) -Wl,-z,max-page-size=4096 -Wl,--build-id=none -Wl,--no-relax $(BUILD)/user/vplay/*.o -lgcc -o $@
OBJS_ARCH += $(BUILD)/vplay_sys.o
# SOMA_274_JS: JavaScript para aplicaciones: el motor del navegador (src/apps/web_js_*.c) sin pagina, como programa de ring 3 (orden "js").
# Sin red ni maquetacion: solo el interprete, el DOM minimo (document vacio), console, fs, win, temporizadores y promesas.
JSRUN_SRCS = src/user/jsrun.c src/apps/jsrun_core.c src/apps/web_html.c src/apps/web_css.c $(wildcard src/apps/web_js_*.c) src/apps/web_f64.c src/apps/web_regex.c
$(BUILD)/user/jsrun.elf: $(JSRUN_SRCS) src/apps/jsrun_core.h src/apps/web_js.h src/apps/web_js_i.h src/user/ulib.h src/user/user.ld src/user/user_pie.ld $(wildcard src/apps/*.h) | $(BUILD)
	mkdir -p $(BUILD)/user/jsrun
	+@$(LOTE) $(BUILD)/user/jsrun jsrun_srcs - base $(CC) $(USER_CFLAGS) $(EXTRA_CFLAGS) -w -USOMA_WEB_ASYNC_IMAGES -DSOMA_WEB_ASYNC_IMAGES=0 -DSOMA_WEBSVC=1 $(WEBSVC_INC) -Isrc/user ::: $(JSRUN_SRCS)
	$(CC) $(USER_CFLAGS) $(USER_PIE_LD) -Wl,-z,max-page-size=4096 -Wl,--build-id=none -Wl,--no-relax $(BUILD)/user/jsrun/*.o -o $@
# SOMA_265_CC: compilador de C (TinyCC, third_party/tinycc, LGPL 2.1) con la biblioteca de C de SOMA (src/user/cc) como programa
# de ring 3 (orden "cc"), como Python. Lleva dentro sus cabeceras y la biblioteca, que compila con cada programa (cc_fs.inc).
TCC_DIR = third_party/tinycc
CCC_DIR = src/user/cc
CCC_CFLAGS = $(filter-out -mgeneral-regs-only -Isrc/core,$(USER_CFLAGS)) -msse2 -mfpmath=sse -fno-tree-vectorize -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 \
	-isystem $(CCC_DIR)/include -I$(CCC_DIR) -I$(TCC_DIR) -I$(BUILD)/user/cc
TCC_DEFS = -DONE_SOURCE=1 -DTCC_TARGET_X86_64 -DCONFIG_TCC_NO_NATIVE -DCONFIG_TCC_STATIC -DCONFIG_TCC_BACKTRACE=0 -DCONFIG_TCC_BCHECK=0 \
	-DCONFIG_TCC_SEMLOCK=0 -DCONFIG_TCC_PREDEFS=1
$(BUILD)/user/cc.elf: $(wildcard $(TCC_DIR)/*.c $(TCC_DIR)/*.h $(TCC_DIR)/*.def $(TCC_DIR)/include/*.h $(TCC_DIR)/lib/*) \
		$(wildcard $(CCC_DIR)/*.c $(CCC_DIR)/*.h $(CCC_DIR)/*.py $(CCC_DIR)/include/*.h $(CCC_DIR)/include/sys/*.h) src/user/user.ld | $(BUILD)
	mkdir -p $(BUILD)/user/cc
	python3 $(CCC_DIR)/cc_fs.py . $(BUILD)/user/cc/cc_fs.inc
	$(CC) $(CCC_CFLAGS) $(TCC_DEFS) -w -c $(TCC_DIR)/libtcc.c -o $(BUILD)/user/cc/libtcc.o
	$(CC) $(CCC_CFLAGS) "-DSOMA_HEAP_SIZE=(10u << 20)" -c $(CCC_DIR)/libc.c -o $(BUILD)/user/cc/libc.o
	$(CC) $(CCC_CFLAGS) -c $(CCC_DIR)/cc.c -o $(BUILD)/user/cc/cc.o
	$(CC) $(CCC_CFLAGS) $(USER_PIE_LD) -Wl,-z,max-page-size=4096 -Wl,--build-id=none -Wl,--no-relax $(BUILD)/user/cc/*.o -lgcc -o $@
# SOMA_241_VOZ: voz a texto con whisper.cpp (third_party/whisper, MIT) como programa de ring 3 con AVX2 (orden "voz").
# C++17 sin excepciones ni RTTI, con las cabeceras de libstdc++ y una libc propia (src/user/voz/voz_libc.c). De libstdc++.a solo
# se enlazan los arboles de std::map y la politica de las tablas hash (src/user/voz/cxxinc desactiva las extern template).
VOZ_W = third_party/whisper
VOZ_SRCS = $(shell find $(VOZ_W) -name '*.c' -o -name '*.cpp' | grep -v aneforge | sort)
VOZ_BASE = -m64 -O2 $(SAFE_CFLAGS) -fno-stack-protector -fPIE -mno-red-zone -nostdlib -static -fno-asynchronous-unwind-tables -fno-unwind-tables \
	-fno-math-errno -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 -DNDEBUG -msse4.2 -mf16c -mfma -mbmi2 -mavx -mavx2
VOZ_DEFS = -D_GNU_SOURCE -DGGML_SOMA -DGGML_USE_CPU -DGGML_USE_CPU_REPACK -DGGML_SCHED_MAX_COPIES=4 -DGGML_AVX -DGGML_AVX2 -DGGML_BMI2 \
	-DGGML_F16C -DGGML_FMA -DGGML_SSE42 '-DWHISPER_VERSION="1.9.6-dev"'
VOZ_INC = -Isrc/user/voz/cxxinc -Isrc/user/voz -I$(VOZ_W)/include -I$(VOZ_W)/ggml/include -I$(VOZ_W)/ggml/src -I$(VOZ_W)/ggml/src/ggml-cpu -I$(VOZ_W)/src
VOZ_CXXF = $(VOZ_BASE) $(VOZ_DEFS) $(VOZ_INC) -std=gnu++17 -fno-exceptions -fno-rtti -fno-threadsafe-statics
VOZ_CF = $(VOZ_BASE) $(VOZ_DEFS) $(VOZ_INC) -std=gnu11
VOZ_LIBSTDCXX = $(shell $(CXX) -print-file-name=libstdc++.a)
ifeq ($(shell command -v $(CXX) 2>/dev/null),)
$(error Falta el compilador de C++ ($(CXX)), necesario desde el parche 241 (voz a texto). Con Docker: borra la imagen vieja con "docker rmi soma-toolchain" y vuelve a ejecutar ejecutar.py (la reconstruye con g++). En Debian/Ubuntu: sudo apt install g++)
endif
$(BUILD)/user/voz.elf: $(VOZ_SRCS) $(shell find $(VOZ_W) -name '*.h') $(wildcard src/user/voz/*) src/user/voz/cxxinc/bits/c++config.h $(PY_LIBM) | $(BUILD)
	mkdir -p $(BUILD)/user/voz
	+@$(LOTE) $(BUILD)/user/voz voz_cpp - ruta $(CXX) $(VOZ_CXXF) -w ::: $(filter %.cpp,$(VOZ_SRCS))
	+@$(LOTE) $(BUILD)/user/voz voz_c - ruta $(CC) $(VOZ_CF) -w ::: $(filter-out %.cpp,$(VOZ_SRCS))
	+@$(LOTE) $(BUILD)/user/voz m m_ base $(CC) $(VOZ_BASE) -w -I$(PY_DIR)/libm_dbl/include ::: $(PY_LIBM)
	$(CXX) $(VOZ_CXXF) -Wall -Wextra -c src/user/voz/voz.cpp -o $(BUILD)/user/voz/voz.o
	$(CXX) $(VOZ_CXXF) -Wall -Wextra -c src/user/voz/voz_cxx.cpp -o $(BUILD)/user/voz/voz_cxx.o
	$(CXX) $(VOZ_CXXF) -O3 -Wall -Wextra -c src/user/voz/habla.cpp -o $(BUILD)/user/voz/habla.o
	$(CC) $(VOZ_BASE) -std=gnu11 -fno-builtin -Wall -Wextra -Werror -c src/user/voz/voz_libc.c -o $(BUILD)/user/voz/voz_libc.o
	$(CXX) $(VOZ_BASE) -Wl,-T,src/user/voz/voz.ld -Wl,-z,max-page-size=4096 -Wl,--build-id=none -Wl,--no-relax $(BUILD)/user/voz/*.o \
		-Wl,--start-group $(VOZ_LIBSTDCXX) -lgcc -Wl,--end-group -o $@
# Variante para el anfitrion Linux (mismo codigo; las llamadas al sistema de SOMA se traducen a Linux): sirve para probar el
# reconocimiento y su velocidad sin QEMU (que emula AVX2 muy despacio). Rutas del almacen bajo ./voz_raiz:
#   make voz-host ARCH=x86_64 && mkdir -p voz_raiz/modelos && cp ggml-base-q5_1.bin voz_raiz/modelos/ && build/x86_64/voz_host -H 1400 /x.wav
voz-host: $(BUILD)/user/voz.elf
	$(CC) $(VOZ_BASE) -std=gnu11 -fno-builtin -DVOZ_HOST -Wall -Wextra -Werror -c src/user/voz/voz_libc.c -o $(BUILD)/voz_libc_host.o
	$(CXX) $(VOZ_BASE) -Wl,-T,src/user/voz/voz.ld -Wl,-z,max-page-size=4096 -Wl,--build-id=none -Wl,--no-relax \
		$(filter-out %/voz_libc.o,$(wildcard $(BUILD)/user/voz/*.o)) $(BUILD)/voz_libc_host.o \
		-Wl,--start-group $(VOZ_LIBSTDCXX) -lgcc -Wl,--end-group -o $(BUILD)/voz_host
.PHONY: voz-host
OBJS_ARCH += $(BUILD)/voz_sys.o
# SOMA_329_IA_LOCAL: motor de IA local (llama.cpp + ggml, third_party/llama, MIT) como proceso de ring 3 con AVX2: embeddings para la
# memoria y chat con modelos pequenos sin servidor externo. La misma libc que la voz (voz_libc.c) mas src/user/ia/ia_libc2.c, y con
# EXCEPCIONES de C++ (llama.cpp avisa asi de los errores al cargar un modelo): libsupc++ y el desenrollador de libgcc_eh.
IA_L = third_party/llama
IA_SRCS_CPP = $(shell find $(IA_L) -name '*.cpp' | sort)
IA_SRCS_C = $(shell find $(IA_L) -name '*.c' | sort)
IA_BASE = $(filter-out -fno-asynchronous-unwind-tables -fno-unwind-tables,$(VOZ_BASE))
IA_DEFS = -D_GNU_SOURCE -DGGML_SOMA -DGGML_USE_CPU -DGGML_USE_LLAMAFILE -DGGML_SCHED_MAX_COPIES=4 -DGGML_AVX -DGGML_AVX2 -DGGML_BMI2 \
	-DGGML_F16C -DGGML_FMA -DGGML_SSE42
IA_INC = -Isrc/user/voz/cxxinc -I$(IA_L)/include -I$(IA_L)/ggml/include -I$(IA_L)/ggml/src -I$(IA_L)/ggml/src/ggml-cpu -I$(IA_L)/src
IA_CXXF = $(IA_BASE) $(IA_DEFS) $(IA_INC) -std=gnu++17 -fno-threadsafe-statics
IA_CF = $(VOZ_BASE) $(IA_DEFS) $(IA_INC) -std=gnu11
IA_LIBGCC_EH = $(shell $(CC) -print-file-name=libgcc_eh.a)
IA_LIBGCC = $(shell $(CC) -print-file-name=libgcc.a)
IA_PROPIOS = src/user/ia/ia.cpp src/user/ia/ia_rt.cpp src/user/ia/ia_extra.c src/user/ia/ia_libc2.c src/user/ia/ia.ld src/core/ia_abi.h src/user/voz/voz_libc.c
$(BUILD)/user/ia.elf: $(IA_SRCS_CPP) $(IA_SRCS_C) $(shell find $(IA_L) -name '*.h') $(IA_PROPIOS) $(PY_LIBM) | $(BUILD)
	mkdir -p $(BUILD)/user/ia
	+@$(LOTE) $(BUILD)/user/ia ia_cpp - ruta $(CXX) $(IA_CXXF) -w ::: $(IA_SRCS_CPP)
	+@$(LOTE) $(BUILD)/user/ia ia_c - ruta $(CC) $(IA_CF) -w ::: $(IA_SRCS_C)
	+@$(LOTE) $(BUILD)/user/ia m m_ base $(CC) $(VOZ_BASE) -w -I$(PY_DIR)/libm_dbl/include ::: $(PY_LIBM)
	$(CC) $(VOZ_BASE) -std=gnu11 -fno-builtin -DIA_EXC -Wall -Wextra -Werror -c src/user/voz/voz_libc.c -o $(BUILD)/user/ia/voz_libc.o
	$(CC) $(VOZ_BASE) -std=gnu11 -Wall -Wextra -Werror -c src/user/ia/ia_extra.c -o $(BUILD)/user/ia/ia_extra.o
	$(CC) $(VOZ_BASE) -std=gnu11 -fno-builtin -Wall -Wextra -Werror -c src/user/ia/ia_libc2.c -o $(BUILD)/user/ia/ia_libc2.o
	$(CXX) $(IA_CXXF) -Wall -Wextra -Werror -Wno-deprecated-declarations -c src/user/ia/ia.cpp -o $(BUILD)/user/ia/ia.o
	$(CXX) $(IA_CXXF) -Wall -Wextra -Werror -c src/user/ia/ia_rt.cpp -o $(BUILD)/user/ia/ia_rt.o
	$(CXX) $(IA_BASE) -Wl,-T,src/user/ia/ia.ld -Wl,-z,max-page-size=4096 -Wl,--build-id=none -Wl,--no-relax -Wl,--gc-sections \
		$(BUILD)/user/ia/*.o -Wl,--start-group $(VOZ_LIBSTDCXX) $(IA_LIBGCC) $(IA_LIBGCC_EH) -Wl,--end-group -o $@
# Variante para el anfitrion Linux (pruebas sin QEMU): ia_host -m /modelos/x.gguf (-e texto | -c json | -k texto | -E/-C/-K archivo);
# las rutas del almacen se buscan bajo ./voz_raiz (como voz-host)
ia-host: $(BUILD)/user/ia.elf
	$(CC) $(VOZ_BASE) -std=gnu11 -fno-builtin -DIA_EXC -DVOZ_HOST -Wall -Wextra -Werror -c src/user/voz/voz_libc.c -o $(BUILD)/ia_h_libc.o
	$(CC) $(VOZ_BASE) -std=gnu11 -DIA_HOST -Wall -Wextra -Werror -c src/user/ia/ia_extra.c -o $(BUILD)/ia_h_extra.o
	$(CXX) $(IA_CXXF) -DIA_HOST -Wall -Wextra -Werror -Wno-deprecated-declarations -c src/user/ia/ia.cpp -o $(BUILD)/ia_h_ia.o
	$(CXX) $(IA_CXXF) -DIA_HOST -Wall -Wextra -Werror -c src/user/ia/ia_rt.cpp -o $(BUILD)/ia_h_rt.o
	$(CXX) $(IA_BASE) -Wl,-T,src/user/ia/ia.ld -Wl,-z,max-page-size=4096 -Wl,--build-id=none -Wl,--no-relax -Wl,--gc-sections \
		$(filter-out %/voz_libc.o %/ia_extra.o %/ia.o %/ia_rt.o,$(wildcard $(BUILD)/user/ia/*.o)) $(BUILD)/ia_h_libc.o $(BUILD)/ia_h_extra.o \
		$(BUILD)/ia_h_ia.o $(BUILD)/ia_h_rt.o -Wl,--start-group $(VOZ_LIBSTDCXX) $(IA_LIBGCC) $(IA_LIBGCC_EH) -Wl,--end-group -o $(BUILD)/ia_host
.PHONY: ia-host
OBJS_ARCH += $(BUILD)/ia_sys.o
endif

OBJS_CORE += $(BUILD)/elf.o $(BUILD)/audio.o $(BUILD)/wav.o $(BUILD)/audio_sys.o $(BUILD)/micrec.o $(BUILD)/uvc.o $(BUILD)/avi_wr.o $(BUILD)/camera.o $(BUILD)/jpeg_enc.o $(BUILD)/scrcap_dsp.o $(BUILD)/scrcap.o $(BUILD)/h264_enc.o $(BUILD)/mp4_wr.o $(BUILD)/aac_enc.o $(BUILD)/tactil.o $(BUILD)/huella.o $(BUILD)/emoji.o
# SOMA_PARCHE_023_MEDIA: reproductor multimedia de la GUI
OBJS_CORE += $(BUILD)/avi.o $(BUILD)/media.o      # PARCHE 139: jpeg.o solo en aarch64 (en x86_64 vive en imgdec.elf)
OBJS_CORE += $(BUILD)/yt_https.o   # SOMA_252_VIDEO_NATIVO: cliente HTTPS que lee el video segun llega
OBJS_CORE += $(BUILD)/youtube.o                   # SOMA_250_YOUTUBE: aplicacion YouTube (el video lo convierte tools/yt_service.py)
OBJS_CORE += $(BUILD)/yt_aislado.o                # SOMA_315_YOUTUBE_AISLADO: lo que responde YouTube se lee en leesvc (ring 3)
# SOMA_PARCHE_024_TERM: emulador de terminal de la GUI
OBJS_CORE += $(BUILD)/term_core.o $(BUILD)/term_ui.o
# SOMA_PARCHE_PORTAPAPELES: portapapeles global del sistema
OBJS_CORE += $(BUILD)/clipboard.o
OBJS_CORE += $(BUILD)/ntfs.o   # SOMA_408_NTFS: lector de NTFS (solo lectura) para El Minero
OBJS_CORE += $(BUILD)/ext4.o   # SOMA_409_EXT4: lector de ext2/ext3/ext4 (solo lectura, repasa el diario en memoria)
OBJS_CORE += $(BUILD)/ia_ssh.o $(BUILD)/ia_prepara.o   # SOMA_412_IA_SSH: preparar el servidor de IA desde SOMA por SSH
$(BUILD)/ia_prepara.o: tools/soma_lanzador.py   # SOMA_412_IA_SSH: lo lleva dentro (.incbin)
OBJS_CORE += $(BUILD)/minero_core.o   # SOMA_413_MINERO: NTFS, ext4, FAT y exFAT de una sola forma, y la copia que rescata
OBJS_CORE += $(BUILD)/minero.o   # SOMA_414_MINERO: los discos internos, los destinos, la copia en su hilo y la orden minero
OBJS_CORE += $(BUILD)/minero_gui.o   # SOMA_415_MINERO: la ventana (explorar, copiar y pegar) y su icono
OBJS_CORE += $(BUILD)/minero_img.o   # SOMA_416_MINERO: imagen de disco con mapa (como ddrescue) y SHA-256
OBJS_CORE += $(BUILD)/minero_rec.o   # SOMA_417_MINERO: recuperar archivos borrados (NTFS, FAT, exFAT)
OBJS_CORE += $(BUILD)/minero_firmas.o   # SOMA_418_MINERO: buscar archivos por su firma (fotos, documentos, videos)
OBJS_CORE += $(BUILD)/ext4w.o   # SOMA_420_EXT4W: escribir en ext4 con cuidado (para copiar a otro disco interno)
OBJS_CORE += $(BUILD)/minero_libre.o   # SOMA_425_MINERO: lo libre de un volumen, para buscar por firmas solo ahi
OBJS_CORE += $(BUILD)/ntfsw.o   # SOMA_428_NTFSW: escribir en NTFS con cuidado (para copiar a un disco de Windows)
# SOMA_PARCHE_NAVEGADOR: motor web (HTML5/CSS3/JavaScript) para el navegador
# SOMA_275_HTML: comprobador/empaquetador de webs (orden html y Programador)
OBJS_CORE += $(BUILD)/htmlproj.o $(BUILD)/web_regex.o $(BUILD)/web_js_regex.o $(BUILD)/web_js_run.o $(BUILD)/web_js_co.o $(BUILD)/web_js_u16.o $(BUILD)/web_js_bin.o $(BUILD)/web_js_proxy.o $(BUILD)/web_js_big.o $(BUILD)/web_js_wasm.o $(BUILD)/web_js_cripto.o $(BUILD)/web_js_worker.o $(BUILD)/web_js_zona.o $(BUILD)/web_js_atomics.o $(BUILD)/web_js_gc.o $(BUILD)/web_js_module.o $(BUILD)/web_js_lib.o $(BUILD)/web_js_lib2.o $(BUILD)/web_js_lib3.o $(BUILD)/web_js_lib4.o $(BUILD)/web_js_parse.o $(BUILD)/web_js_api.o $(BUILD)/web_js_dom.o $(BUILD)/web_js_canvas.o $(BUILD)/web_f64.o $(BUILD)/web_net.o $(BUILD)/web_html.o $(BUILD)/web_css.o $(BUILD)/web_layout.o $(BUILD)/web_font.o $(BUILD)/web_img_sbx.o $(BUILD)/web_inflate_sbx.o $(BUILD)/web_net_sbx.o $(BUILD)/web_page.o
$(BUILD)/web_css.o: src/apps/web_color.inc
# PARCHE 138: en x86_64 los decodificadores de imagen (web_img, web_jpeg, bmp_dec) NO se enlazan en el kernel: viven en el servicio
# aislado imgdec.elf (ring 3). En aarch64 (sin EL0 todavia) se enlazan y web_img_sbx.c los llama directamente.
ifneq ($(ARCH),x86_64)
OBJS_CORE += $(BUILD)/web_img.o $(BUILD)/web_jpeg.o $(BUILD)/bmp_dec.o $(BUILD)/web_inflate.o $(BUILD)/jpeg.o   # PARCHE 139
OBJS_CORE += $(BUILD)/lzma_dec.o   # SOMA_453_SRCFS_LZMA: en x86_64 el LZMA vive en zdec.elf
OBJS_CORE += $(BUILD)/arc_inflate.o   # SOMA_460_COMPRESOR: en x86_64 el deflate por trozos vive en zdec.elf
OBJS_CORE += $(BUILD)/arc_lzma.o $(BUILD)/arc_bz2.o $(BUILD)/arc_vdec.o $(BUILD)/arc_rardec.o $(BUILD)/arc_ppmd.o   # SOMA_461_FORMATOS: en x86_64 viven en zdec.elf (SOMA_462_RAR: y RAR)
OBJS_CORE += $(BUILD)/pdf.o   # PARCHE 141: en x86_64 el analizador PDF vive en pdfsvc.elf
OBJS_CORE += $(BUILD)/hoja_zip_lee.o $(BUILD)/hoja_xlsx_lee.o $(BUILD)/hoja_ods_lee.o   # SOMA_358_HOJA: en x86_64 los lectores viven en mimesvc.elf
OBJS_CORE += $(BUILD)/doc_fmt_lee.o   # SOMA_368_DOCUMENTOS: en x86_64 el lector de DOCX/ODT vive en mimesvc.elf
OBJS_CORE += $(BUILD)/pres_pptx_lee.o   # SOMA_635_PRES_PPTX: en x86_64 el lector de PowerPoint vive en mimesvc.elf
OBJS_CORE += $(BUILD)/arc_motor.o $(BUILD)/arc_flujos.o $(BUILD)/arc_util.o $(BUILD)/arc_7z.o $(BUILD)/arc_rar.o   # SOMA_588_COMPRESOR_AISLADO: en x86_64 viven en arcsvc.elf
endif
$(BUILD)/web_font.o: src/apps/web_dejavu_mat.ttf src/apps/web_libsans.ttf src/apps/web_libsansb.ttf src/apps/web_libserif.ttf src/apps/web_libserifb.ttf src/fonts/vfont.h

# PARCHE 030: protector de pila opcional (make SSP=1). Detecta desbordamientos que pisan la direccion de retorno y
# detiene el sistema con un mensaje en lugar de seguir con la pila corrupta.
# (activado por defecto en x86_64; make SSP=0 lo desactiva. En aarch64 sigue desactivado hasta poder probarlo.)
ifeq ($(ARCH),x86_64)
SSP ?= 1
else
SSP ?= 0
endif
# SOMA_199: en x86_64 cada funcion y cada dato van a su propia seccion y el enlazador descarta lo que nadie referencia (unas 680
# secciones: los modulos *_proto de la Raspberry Pi, partes de uACPI sin usar, funciones de diagnostico sin llamar...). No se pierde
# nada que se use: solo sale del binario lo inalcanzable. make GC=0 lo desactiva.
ifeq ($(ARCH),x86_64)
GC ?= 1
else
GC ?= 0
endif
ifeq ($(GC),1)
CFLAGS += -ffunction-sections -fdata-sections
LDEXTRA += --gc-sections -z nostart-stop-gc
endif
ifeq ($(SSP),1)
CFLAGS += -fstack-protector-strong -mstack-protector-guard=global
OBJS_CORE += $(BUILD)/ssp.o
endif
# SOMA_306_PILAS: cada hilo del nucleo tiene 60 KiB de pila y UNA pagina de guarda de 4 KiB debajo. Una funcion con un marco
# mayor de 4 KiB (hay mas de 50) bajaba el puntero de pila de golpe y podia saltarse la guarda: escribia en la pila del hilo
# vecino sin que nada fallara. Con -fstack-clash-protection el compilador toca cada pagina al reservar el marco, asi que un
# desbordamiento cae siempre en la guarda (#PF con su traza) en vez de corromper otro hilo. Coste: una escritura por cada
# 4 KiB en las funciones grandes. make CLASH=0 lo quita. En aarch64 sigue desactivado hasta poder probarlo en la Pi.
ifeq ($(ARCH),x86_64)
CLASH ?= 1
else
CLASH ?= 0
endif
ifeq ($(CLASH),1)
CFLAGS += -fstack-clash-protection
endif
# SOMA_306_PILAS: ninguna funcion del nucleo puede reservar mas de KFRAME_MAX bytes de pila de una vez (con WERROR=1, como en
# la CI, es un error). Las mayores de hoy fuera del navegador: 9,4 KiB en x86_64 y 14 KiB en aarch64 (jpeg.c). El motor web se salta el limite: corre en pilas
# propias de 256-512 KiB (web_call_on_stack) y sus marcos llegan a 84 KiB (URL de 8 KiB).
KFRAME_MAX ?= 16384
KFRAME_FLAG = -Wframe-larger-than=$(KFRAME_MAX)
CFLAGS += $(KFRAME_FLAG)
$(BUILD)/web_net.o $(BUILD)/web_page.o $(BUILD)/web_layout.o $(BUILD)/web_js_dom.o: KFRAME_FLAG =

OBJS_CORE += $(BUILD)/rng.o         # SOMA_192: generador aleatorio unico del nucleo (ChaCha20)
OBJS_CORE += $(BUILD)/sesion.o      # SOMA_394_BLOQUEO: contrasena de la sesion (PBKDF2-HMAC-SHA256)
OBJS_CORE += $(BUILD)/llavero.o     # SOMA_395_LLAVERO: claves de la IA, del correo y /etc/secreto cifradas con la sesion
OBJS_CORE += $(BUILD)/medidas.o     # SOMA_396_RENDIMIENTO: fluidez del escritorio (orden rendimiento)
OBJS_CORE += $(BUILD)/banco_esc.o   # SOMA_1601_BANCO: banco del escritorio (escritorio banco)
OBJS_CORE += $(BUILD)/x509.o $(BUILD)/tls_roots.o $(BUILD)/tls_trust.o   # SOMA_194: validacion de certificados del TLS propio

# PARCHE 032: descripcion del hardware (ACPI / FDT)
OBJS_CORE += $(BUILD)/hwinfo.o $(BUILD)/nvme_proto.o $(BUILD)/blk.o $(BUILD)/xhci_proto.o $(BUILD)/hid_proto.o $(BUILD)/acpi_s5.o $(BUILD)/msc_proto.o $(BUILD)/fat.o $(BUILD)/crypto.o $(BUILD)/tlscrypto.o $(BUILD)/tls13.o $(BUILD)/wpa.o $(BUILD)/ccmp.o $(BUILD)/png_enc.o $(BUILD)/conc_test.o
# SOMA_308_EFICIENCIA: los protocolos de la Raspberry Pi 5 (tarjeta SD, PCIe, mailbox, RP1, Ethernet GEM, GPIO, Wi-Fi SDIO/Broadcom
# y su reserva de DMA) solo se compilan en aarch64. En x86_64 se compilaban y el enlazador los tiraba enteros: nada los usa.
# Sus pruebas del anfitrion (make test) no cambian.
ifeq ($(ARCH),aarch64)
OBJS_CORE += $(BUILD)/sd_proto.o $(BUILD)/pcie_proto.o $(BUILD)/mbox_proto.o $(BUILD)/rp1_proto.o $(BUILD)/gem_proto.o $(BUILD)/dma_pool.o $(BUILD)/gpio_proto.o $(BUILD)/sdio_proto.o $(BUILD)/brcm_proto.o
endif

# SOMA_267_DISCOS: exFAT (MODELOS y USUARIO del pendrive) y las unidades /usuario y /modelos
OBJS_CORE += $(BUILD)/exfat.o $(BUILD)/unidades.o $(BUILD)/medios.o $(BUILD)/acceso.o
HOST_MACHINE := $(shell uname -m)
# SOMA_861_CI_GITHUB: buscar fugas de memoria (LeakSanitizer) solo donde existe. En macOS no hay LeakSanitizer y
# ASAN_OPTIONS=detect_leaks=1 aborta el programa nada mas empezar ("detect_leaks is not supported on this platform"): la CI
# del Mac se paraba en fuzz-archivos. Las pruebas usan $(ASAN_FUGAS) (en Python, la misma regla con sys.platform); audit.py
# --strict rechaza un detect_leaks=1 escrito a mano.
ifeq ($(SOMA_HOST_OS),Darwin)
ASAN_FUGAS := detect_leaks=0
else
ASAN_FUGAS := detect_leaks=1
endif
HOST_SO := $(shell uname -s)
# Las pruebas del anfitrion se exigen en Linux x86_64 (el equipo de referencia). En otro (macOS, ARM) las que no COMPILAN alli
# (ensamblador x86, directivas ELF) se omiten diciendolo; las que compilan se ejecutan y tienen que pasar igual.
HOST_REF := $(if $(filter Linux,$(HOST_SO)),$(filter x86_64 amd64,$(HOST_MACHINE)),)
FS_UNIDADES = src/core/unidades.c src/core/exfat.c      # fs.c las usa: toda prueba que compile fs.c las enlaza tambien
$(BUILD)/exfat.o: src/core/exfat_upcase.inc

OBJS = $(OBJS_ARCH) $(OBJS_CORE)

all: $(BUILD)/soma.iso

# SOMA_328_COMPILA_RAPIDO: cada objeto del nucleo depende de las cabeceras que de verdad incluye (gcc -MMD, archivos .d), no de
# TODAS: antes tocar un .h recompilaba el nucleo entero. Y de $(BUILD)/.cflags, que solo cambia si cambian el compilador o las
# opciones (EXTRA_CFLAGS, PLATFORM, WERROR...): asi cambiar de opciones recompila lo necesario sin tener que borrar build/.
CFLAGS += -MMD -MP
KDEPS = $(BUILD)/.cflags
# SOMA_1628_BSS_PEREZOSO: en x86_64, los arrays de mas de 16 KiB de las aplicaciones, la interfaz, el agente y la red van a la
# seccion .perezoso (linker_x86_64.ld): sin memoria hasta que se tocan (src/arch/x86_64/perezosa.h). Los drivers, el nucleo
# (src/core, src/arch, src/drivers, src/fs) y la consola no: los usan las interrupciones, el DMA o el propio arranque.
ifeq ($(ARCH),x86_64)
GRANDES ?= -mcmodel=medium -mlarge-data-threshold=16384
endif
SOMA_KFLAGS := $(CC) $(CFLAGS) $(GRANDES) $(UACPI_DEFS)
# SOMA_933_COPIAS_QUIETAS: solo se apuntan si lo pedido puede compilar el nucleo. `make test`, `make test-rapido` y `make ci`
# (las pruebas del anfitrion, con sus propias opciones en build/tests/) las reescribian sin WERROR=1 y el `make WERROR=1` siguiente
# recompilaba el nucleo entero (unos 2 min) sin que hubiera cambiado nada. `make test` llama a otros make (pruebas-lcm,
# pruebas-discos, fuzz-archivos...) que tampoco tocan el nucleo: heredan SOMA_SOLO_ANFITRION por el entorno.
SOMA_SIN_NUCLEO := test test-rapido comprueba ci
ifeq ($(MAKELEVEL),0)
ifneq ($(MAKECMDGOALS),)
ifeq ($(filter-out $(SOMA_SIN_NUCLEO),$(MAKECMDGOALS)),)
export SOMA_SOLO_ANFITRION := 1
endif
endif
endif
ifeq ($(SOMA_SOLO_ANFITRION),)
ifneq ($(strip $(SOMA_KFLAGS)),$(strip $(file < $(BUILD)/.cflags)))
$(shell mkdir -p $(BUILD))
$(file > $(BUILD)/.cflags,$(SOMA_KFLAGS))
endif
endif
$(BUILD)/.cflags: | $(BUILD)
	@touch $@
-include $(wildcard $(BUILD)/*.d)
$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/boot.o: src/arch/$(ARCH)/boot.s | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/switch.o: src/arch/$(ARCH)/switch.s | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

# SOMA_1635_DIBUJO_SIMD: los unicos archivos del nucleo que usan SIMD (fb_simd.h explica por que pueden). SOMA_1639: + cifra_simd.c
$(BUILD)/cifra_simd.o: src/arch/x86_64/cifra_simd.c $(KDEPS) | $(BUILD)
	$(CC) $(filter-out -mgeneral-regs-only,$(CFLAGS)) -msse2 -mstackrealign -fno-tree-vectorize -c $< -o $@
$(BUILD)/fb_simd.o: src/arch/x86_64/fb_simd.c src/arch/x86_64/fb_simd.inc $(KDEPS) | $(BUILD)
	$(CC) $(filter-out -mgeneral-regs-only,$(CFLAGS)) -msse2 -mstackrealign -fno-tree-vectorize -c $< -o $@

$(BUILD)/%.o: src/arch/$(ARCH)/%.c $(KDEPS) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

# SOMA_164_T480S: uACPI (codigo de terceros: sin -Werror) y la capa de adaptacion
$(BUILD)/uacpi_%.o: third_party/uacpi/source/%.c | $(BUILD)
	$(CC) $(filter-out -Werror,$(CFLAGS)) $(UACPI_DEFS) -c $< -o $@
$(BUILD)/acpi_sys.o: src/arch/x86_64/acpi_sys.c src/arch/x86_64/acpi_sys.h $(KDEPS) | $(BUILD)
	$(CC) $(CFLAGS) $(UACPI_DEFS) -c $< -o $@

# PARCHE 062: el controlador xHCI es el mismo en x86_64 y aarch64 (vive en src/arch/x86_64; lo propio de cada arquitectura va en xhci_arch.h)
ifeq ($(ARCH),aarch64)
$(BUILD)/xhci.o: src/arch/x86_64/xhci.c $(KDEPS) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
endif

$(BUILD)/%.o: src/core/%.c $(KDEPS) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: src/drivers/%.c $(KDEPS) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: src/fs/%.c $(KDEPS) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: src/net/%.c $(KDEPS) | $(BUILD)
	$(CC) $(CFLAGS) $(GRANDES) -c $< -o $@

$(BUILD)/%.o: src/ui/%.c $(KDEPS) | $(BUILD)
	$(CC) $(CFLAGS) $(if $(filter %/console.c,$<),,$(GRANDES)) -c $< -o $@

$(BUILD)/%.o: src/apps/%.c $(KDEPS) | $(BUILD)
	$(CC) $(CFLAGS) $(GRANDES) -c $< -o $@

# SOMA_1077_OBS_CIERRE: el Observatorio se compila igual en las dos arquitecturas (hasta el 1076, en aarch64 iba recortado porque la
# imagen del nucleo no tenia sitio). La ventana lleva dentro estos fragmentos:
$(BUILD)/obs_gui.o: src/apps/obs_casa.inc src/apps/obs_hab.h src/apps/obs_act.h src/apps/obs_mira.h src/apps/obs_graba.h

$(BUILD)/%.o: src/lang/%.c $(KDEPS) | $(BUILD)
	$(CC) $(CFLAGS) $(GRANDES) -c $< -o $@

$(BUILD)/youtube.o: src/apps/youtube_ia.c src/apps/youtube_nativo.c src/apps/yt_proto.h src/apps/yt_inner.h src/apps/yt_aislado.h src/user/vplay/vp_abi.h   # youtube.c incluye la parte de IA (251) y la nativa (253)
$(BUILD)/gui.o: src/ui/gui_banco.c src/ui/gui_capa.c src/ui/horizonte_catalogo.h src/ui/gui_horizonte.c src/ui/horizonte_mru.h src/ui/horizonte_geom.h src/ui/gui_orbe_min.c src/ui/horizonte_orbe.h src/ui/gui_estado.c src/ui/gui_iconos.c src/ui/gui_ventanas.c src/ui/gui_agente.c src/ui/gui_medidas.c src/ui/gui_fotograma.c src/ui/gui_minimizar.c src/ui/gui_lang.c src/ui/gui_abrir.c src/ui/gui_prueba.c src/ui/gui_prompter.c src/ui/gui_voz.c src/ui/gui_ayuda.c src/ui/gui_borde.c src/ui/gui_panel.c src/ui/gui_pantalla.c src/ui/gui_fondo.c   # SOMA_501_FONDO (+ gui_fondo.c); SOMA_497_PANTALLA (+ gui_pantalla.c); SOMA_484_HZ_PANEL (+ gui_panel.c); SOMA_452_BORDE_VIVO (+ gui_borde.c); SOMA_294_AYUDA (+ gui_voz.c, gui_ayuda.c); SOMA_234_GUI_PARTIDO: gui.c los incluye (SOMA_259_ORBE: + gui_prompter.c)
$(BUILD)/neo_est.o: $(wildcard src/apps/neo_est_*.inc) src/apps/neo_juego.h    # SOMA_1411_NEOGEO_ESTUDIO
$(BUILD)/md_app.o: src/apps/md_atras.inc src/apps/md_estudio.inc src/apps/neo_juego.h    # SOMA_1411_NEOGEO_ESTUDIO
$(BUILD)/partitura_gui.o: src/apps/partitura_dibujo.inc    # SOMA_451_PARTITURAS: partitura_gui.c incluye el grabado
$(BUILD)/jt_consolas_img.o: $(wildcard third_party/retroarch_assets/consolas/*.png)    # SOMA_739_RAPIDO: las imagenes de las consolas van con .incbin
$(BUILD)/maq_ficha.o: src/apps/maq_fichas.txt    # SOMA_1227_FICHAS: el texto de la enciclopedia va con .incbin
$(BUILD)/mac_rom.o: src/apps/ap1_monitor.inc    # SOMA_1250_AP1_MONITOR
$(BUILD)/emu_bios_libres.o: third_party/cbios/cbios_main_msx1.rom third_party/cbios/cbios_logo_msx1.rom    # SOMA_741_CBIOS: con .incbin
$(BUILD)/ortografia_sis.o: third_party/ortografia_es/es.aff third_party/ortografia_es/es.dic    # SOMA_454_ORTOGRAFIA: el diccionario va con .incbin
$(BUILD)/bootfb.o: src/arch/x86_64/splash_logo.spl    # SOMA_923_SPLASH: el logo va con .incbin
$(BUILD)/shell.o: $(wildcard src/agent/shell_*.c)    # SOMA_233_SHELL_PARTIDO: shell.c incluye sus ordenes por temas
$(BUILD)/agent.o: $(wildcard src/agent/lcm_*.inc)    # SOMA_257_LCM: agent.c incluye el LCM (modelo y pegamento en .inc)
$(BUILD)/agenda_core.o: src/apps/agenda_nl.inc src/apps/agenda_ics.inc    # SOMA_272_AGENDA
$(BUILD)/hoja_core.o: src/apps/hoja_formula.inc src/apps/hoja_ops.inc    # SOMA_358_HOJA
$(BUILD)/shell.o: src/agent/lcm_ordenes_shell.inc    # SOMA_258_LCM: shell.c incluye cerrar y contiene
$(BUILD)/shell.o: src/agent/llm_limites_shell.inc    # SOMA_260_LLM_TAM
$(BUILD)/llm.o: src/agent/llm_limites.inc            # SOMA_260_LLM_TAM
$(BUILD)/%.o: src/agent/%.c $(KDEPS) | $(BUILD)
	$(CC) $(CFLAGS) $(GRANDES) -c $< -o $@

$(BUILD)/%.o: src/%.c $(KDEPS) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

ifeq ($(ARCH)-$(PLATFORM),aarch64-rpi5)
LDEXTRA = --defsym=SOMA_BASE=0x80000 --defsym=SOMA_LIMITE=0x10000000 --build-id=none   # SOMA_374: tope de la imagen
endif
$(BUILD)/soma.elf: $(OBJS) linker_$(ARCH).ld
	$(LD) $(LDEXTRA) -T linker_$(ARCH).ld -o $@ $(OBJS)
ifeq ($(ARCH)-$(PLATFORM),aarch64-rpi5)
	$(OBJCOPY_A64) -O binary $@ $(BUILD)/kernel_2712.img          # PARCHE 058: imagen para la tarjeta SD de la Pi 5 (se carga en 0x80000)
endif

# SOMA_607_FUENTES: las fuentes como modulo de arranque (sin el limite de 4 MiB de la region del disco). La herramienta solo
# reescribe el archivo si cambia, asi que la ISO no se rehace sin motivo.
$(BUILD)/fuentes.srcfs: FORCE_FUENTES
	@python3 tools/srcfs_modulo.py $@ --arch $(ARCH)
.PHONY: FORCE_FUENTES
FORCE_FUENTES:

ifeq ($(ARCH),x86_64)
SOMA_MODS = $(BUILD)/programas.mod   # SOMA_643_PROGRAMAS_MODULO
endif
$(BUILD)/soma.iso: $(BUILD)/soma.elf grub/grub.cfg grub/soma_splash.tga $(BUILD)/fuentes.srcfs $(SOMA_MODS)   # SOMA_492_ARRANQUE: tambien si cambia el menu de arranque
ifeq ($(ARCH),x86_64)
	mkdir -p $(BUILD)/isodir/boot/grub
	cp $(BUILD)/soma.elf $(BUILD)/isodir/boot/soma.elf
	cp $(BUILD)/fuentes.srcfs $(BUILD)/isodir/boot/fuentes.srcfs
	cp $(BUILD)/programas.mod $(BUILD)/isodir/boot/programas.mod   # SOMA_643_PROGRAMAS_MODULO
	cp grub/grub.cfg $(BUILD)/isodir/boot/grub/grub.cfg
	cp grub/soma_splash.tga $(BUILD)/isodir/boot/grub/soma_splash.tga   # SOMA_923_SPLASH
	$(GRUB_MKRESCUE) -o $@ $(BUILD)/isodir
	$(GRUB_FILE) --is-x86-multiboot $(BUILD)/soma.elf
	cp $@ build/soma.iso
	cp $(BUILD)/soma.elf build/soma.elf
else
	@echo "ISO not applicable for aarch64. Target is bare ELF."
	touch $@
	cp $(BUILD)/soma.elf build/soma.elf
endif

# SOMA_154_T480S: imagen para el Lenovo ThinkPad T480s (memoria USB). Arranca en UEFI y en BIOS heredada (CSM).
# Necesita grub-efi-amd64-bin ademas de grub-pc-bin (incluidos en el Dockerfile). Escribir en la memoria USB:
#   macOS:  diskutil list; diskutil unmountDisk /dev/diskN; sudo dd if=build/soma-t480s.iso of=/dev/rdiskN bs=4m
t480s: $(BUILD)/soma.elf $(BUILD)/fuentes.srcfs $(BUILD)/programas.mod
	mkdir -p $(BUILD)/isodir-t480s/boot/grub
	cp $(BUILD)/soma.elf $(BUILD)/isodir-t480s/boot/soma.elf
	cp $(BUILD)/fuentes.srcfs $(BUILD)/isodir-t480s/boot/fuentes.srcfs   # SOMA_607_FUENTES
	cp $(BUILD)/programas.mod $(BUILD)/isodir-t480s/boot/programas.mod   # SOMA_643_PROGRAMAS_MODULO
	cp grub/grub-t480s.cfg $(BUILD)/isodir-t480s/boot/grub/grub.cfg
	cp grub/soma_splash.tga $(BUILD)/isodir-t480s/boot/grub/soma_splash.tga   # SOMA_923_SPLASH
	@# SOMA_175A_T480S: firmware de la WiFi (lo descarga el parche 175A en firmware/); GRUB lo carga como modulo
	@rm -rf $(BUILD)/isodir-t480s/boot/firmware; if [ -f firmware/iwlwifi-8265-36.ucode ]; then mkdir -p $(BUILD)/isodir-t480s/boot/firmware && cp firmware/iwlwifi-8265-36.ucode $(BUILD)/isodir-t480s/boot/firmware/ && echo "soma-t480s.iso: con el firmware WiFi iwlwifi-8265-36.ucode"; else echo "AVISO: sin firmware/iwlwifi-8265-36.ucode: la imagen no tendra WiFi (aplica el parche 175A o ejecuta: python3 tools/firmware_wifi.py)"; fi
	@if [ -f firmware/ibt-12-16.sfi ]; then mkdir -p $(BUILD)/isodir-t480s/boot/firmware && cp firmware/ibt-12-16.sfi firmware/ibt-12-16.ddc $(BUILD)/isodir-t480s/boot/firmware/ && echo "soma-t480s.iso: con el firmware Bluetooth ibt-12-16"; fi   # SOMA_589_BLUETOOTH
	$(GRUB_MKRESCUE) -o build/soma-t480s.iso $(BUILD)/isodir-t480s
	@if [ -d /usr/lib/grub/x86_64-efi ] || [ -d /opt/homebrew/lib/grub/x86_64-efi ] || [ -d /usr/local/lib/grub/x86_64-efi ]; then echo "soma-t480s.iso: arranque UEFI + BIOS"; else echo "AVISO: sin grub x86_64-efi la imagen solo arranca en BIOS heredada (activa CSM en el T480s)"; fi
# Pruebas en QEMU lo mas parecidas al portatil: q35 (chipset moderno), sin puerto serie para la pantalla, firmware real.
OVMF_CODE ?= $(firstword $(wildcard /usr/share/OVMF/OVMF_CODE_4M.fd /usr/share/OVMF/OVMF_CODE.fd /usr/share/qemu/OVMF.fd /opt/homebrew/share/qemu/edk2-x86_64-code.fd /usr/local/share/qemu/edk2-x86_64-code.fd))
run-t480s-uefi:
	qemu-system-x86_64 -machine q35 -m 1024M -drive if=pflash,format=raw,readonly=on,file=$(OVMF_CODE) -cdrom build/soma-t480s.iso -serial stdio -vga std
run-t480s-bios:
	qemu-system-x86_64 -machine q35 -m 1024M -cdrom build/soma-t480s.iso -serial stdio -vga std
# SOMA_155_T480S: memoria USB en FAT32 (lo mas compatible con el firmware de Lenovo). Un unico archivo EFI/BOOT/BOOTX64.EFI
# con GRUB, el menu y el nucleo dentro. Copia build/usb/EFI en la raiz de un pendrive formateado en FAT32 (ver docs).
GRUB_MKSTANDALONE ?= $(firstword $(shell command -v grub-mkstandalone x86_64-elf-grub-mkstandalone 2>/dev/null) grub-mkstandalone)
# SOMA_1643_BIOS_ANTIGUA
GRUB_PC_DIR ?= $(firstword $(wildcard /usr/lib/grub/i386-pc /opt/homebrew/opt/i686-elf-grub/lib/i686-elf/grub/i386-pc /usr/local/opt/i686-elf-grub/lib/i686-elf/grub/i386-pc))
GRUB_MKIMAGE ?= $(firstword $(shell command -v grub-mkimage i686-elf-grub-mkimage 2>/dev/null) grub-mkimage)
GRUB_PC_MODULOS = biosdisk part_msdos fat multiboot2 all_video vbe gfxterm normal configfile test search search_fs_file loadenv chain echo sleep gfxterm_background tga
t480s-usb: $(BUILD)/soma.elf $(BUILD)/fuentes.srcfs $(BUILD)/programas.mod
	mkdir -p build/usb/EFI/BOOT
	@# SOMA_175B: el firmware de la WiFi tambien va dentro del BOOTX64.EFI (antes solo iba en la ISO y el pendrive no lo tenia)
	$(GRUB_MKSTANDALONE) -O x86_64-efi -o build/usb/EFI/BOOT/BOOTX64.EFI \
	  --modules="part_gpt part_msdos fat multiboot2 all_video gfxterm efi_gop normal test search search_fs_file loadenv chain echo sleep gfxterm_background tga" \
	  "boot/grub/grub.cfg=grub/grub-t480s.cfg" "boot/grub/soma_splash.tga=grub/soma_splash.tga" "boot/soma.elf=$(BUILD)/soma.elf" "boot/fuentes.srcfs=$(BUILD)/fuentes.srcfs" \
	  "boot/programas.mod=$(BUILD)/programas.mod" \
	  $$(if [ -f firmware/iwlwifi-8265-36.ucode ]; then echo "boot/firmware/iwlwifi-8265-36.ucode=firmware/iwlwifi-8265-36.ucode"; fi) \
	  $$(if [ -f firmware/ibt-12-16.sfi ]; then echo "boot/firmware/ibt-12-16.sfi=firmware/ibt-12-16.sfi boot/firmware/ibt-12-16.ddc=firmware/ibt-12-16.ddc"; fi)
	@if [ -f firmware/iwlwifi-8265-36.ucode ]; then echo "BOOTX64.EFI: con el firmware WiFi iwlwifi-8265-36.ucode"; else echo "AVISO: sin firmware/iwlwifi-8265-36.ucode: el pendrive no tendra WiFi (python3 tools/firmware_wifi.py)"; fi
	@# SOMA_1643_BIOS_ANTIGUA: aparte, lo que hace falta para arrancar el mismo pendrive en equipos sin UEFI (tools/soma_disco.py lo coloca). El BOOTX64.EFI no cambia
	@rm -rf build/usb/BIOS; if [ -n "$(GRUB_PC_DIR)" ]; then mkdir -p build/usb/BIOS/boot/grub && \
	  $(GRUB_MKIMAGE) -O i386-pc -d $(GRUB_PC_DIR) -p '(,msdos1)/boot/grub' -o build/usb/BIOS/core.img $(GRUB_PC_MODULOS) && cp $(GRUB_PC_DIR)/boot.img build/usb/BIOS/ && \
	  cp grub/grub-t480s.cfg build/usb/BIOS/boot/grub/grub.cfg && cp grub/soma_splash.tga build/usb/BIOS/boot/grub/ && cp $(BUILD)/soma.elf $(BUILD)/fuentes.srcfs $(BUILD)/programas.mod build/usb/BIOS/boot/ && \
	  for f in iwlwifi-8265-36.ucode ibt-12-16.sfi ibt-12-16.ddc; do if [ -f firmware/$$f ]; then mkdir -p build/usb/BIOS/boot/firmware && cp firmware/$$f build/usb/BIOS/boot/firmware/; fi; done && \
	  echo "build/usb/BIOS listo: el pendrive arrancara tambien en equipos sin UEFI"; \
	else echo "AVISO: sin grub i386-pc (grub-pc-bin): el pendrive solo arrancara por UEFI"; fi
	@echo "build/usb/EFI/BOOT/BOOTX64.EFI listo: copia la carpeta build/usb/EFI a la raiz de un pendrive FAT32"
.PHONY: t480s t480s-usb run-t480s-uefi run-t480s-bios comprueba-mac comprueba-arm

clean:
	rm -rf build

# SOMA_PARCHE_002_HOST_TESTS: pruebas en host (no afectan a la build del kernel)
HOST_CC ?= cc
# SOMA_750_GITHUB: las pruebas del navegador enlazan sin resolver todo (ignore-all). Con clang en Linux, en un ejecutable PIE eso deja
# relocaciones PLT de tipo 0 y el cargador no arranca la prueba ("unexpected PLT reloc type 0x00"): con clang van sin PIE. Con gcc,
# como siempre; en el Mac el enlazador no conoce la opcion y la prueba se omite, como antes.
SIN_RESOLVER = -Wl,--unresolved-symbols=ignore-all
ifneq ($(findstring clang,$(HOST_CC)),)
SIN_RESOLVER += -fno-pie -no-pie
endif
HOST_CXX ?= c++
TEST_INC = -Itests -Itests/host_inc -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64
TEST_WARN = -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Wno-address -Wno-unused-function -Wno-unused-variable
TEST_CFLAGS = -std=gnu11 $(TEST_WARN) -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer $(TEST_INC) $(TEST_EXTRA)
ifeq ($(STRICT),1)
TEST_CFLAGS += -Werror
endif

# PARCHE 032: pruebas y fuzzing (ASAN+UBSAN) de los analizadores ACPI/FDT
fuzz-nvme:
	@mkdir -p build/fuzz
	$(HOST_CC) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/test_nvme.c src/core/nvme_proto.c -o build/fuzz/test_nvme
	ASAN_OPTIONS=detect_leaks=0 ./build/fuzz/test_nvme

fuzz-xhci:
	@mkdir -p build/fuzz
	$(HOST_CC) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/test_xhci.c src/core/xhci_proto.c -o build/fuzz/test_xhci
	ASAN_OPTIONS=detect_leaks=0 ./build/fuzz/test_xhci

fuzz-hid:
	@mkdir -p build/fuzz
	$(HOST_CC) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/test_hid.c src/core/hid_proto.c src/core/xhci_proto.c -o build/fuzz/test_hid
	ASAN_OPTIONS=detect_leaks=0 ./build/fuzz/test_hid

fuzz-msc:
	@mkdir -p build/fuzz
	$(HOST_CC) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/test_msc.c src/core/msc_proto.c -o build/fuzz/test_msc
	ASAN_OPTIONS=detect_leaks=0 ./build/fuzz/test_msc

fuzz-fat:
	@mkdir -p build/fuzz/fat
	python3 tools/mkfat.py build/fuzz/fat
	$(HOST_CC) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/test_fat.c src/core/fat.c -o build/fuzz/test_fat
	ASAN_OPTIONS=detect_leaks=0 ./build/fuzz/test_fat build/fuzz/fat 6000

# SOMA_571_FUZZ_ARCHIVOS: lo que llega de fuera y se lee en ring 0: exFAT, NTFS y ext4 (pendrives y discos ajenos), el Compresor (ZIP,
# TAR, GZ, XZ, BZ2, 7z, RAR 4 y 5), ROM y partidas de las Consolas (NES, Master System, Super Nintendo, Mega Drive) y partituras ABC.
# Iteraciones por formato: FUZZ_DISCOS (100000 = la pasada larga del informe), FUZZ_COMPRIMIDOS (por muestra), FUZZ_CONSOLAS; FUZZ_SEED.
FUZZ_DISCOS ?= 100000
FUZZ_COMPRIMIDOS ?= 2000
FUZZ_CONSOLAS ?= 20000
.PHONY: fuzz-archivos
FUZZ_CONSOLAS_SRCS = src/apps/nes.c src/apps/cpu6502.c src/apps/emu_sis.c $(EMU_NUEVOS) src/apps/cpu65816.c src/apps/spc700.c src/apps/snes.c src/apps/snes_ppu.c src/apps/snes_apu.c src/apps/a26.c src/apps/ng.c src/apps/ng_son.c src/apps/ng_zip.c src/apps/arc_inflate.c src/apps/sms.c src/apps/md_z80.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_vdp.c src/apps/md_son.c src/apps/partitura.c src/apps/partitura_abc.c -lm   # SOMA_917_PARTIDAS_SEGURAS: lo que enlaza fuzz_consolas_571 (y fuzz-partidas)
fuzz-archivos:
	@mkdir -p build/fuzz build/tests
	python3 -c "import base64,gzip;[open('build/fuzz/%s.img'%n,'wb').write(gzip.decompress(base64.b64decode(open('tests/%s.img.gz.b64'%n).read()))) for n in ('ntfs_408','ext4_409')]"
	$(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Itests/host_inc -Isrc -Isrc/core tests/fuzz_discos_571.c src/core/exfat.c src/core/ntfs.c src/core/ext4.c -o build/fuzz/fuzz_discos_571
	ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_discos_571 exfat - $(FUZZ_DISCOS) $(or $(FUZZ_SEED),1)
	ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_discos_571 ntfs build/fuzz/ntfs_408.img $(FUZZ_DISCOS) $(or $(FUZZ_SEED),1)
	ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_discos_571 ext4 build/fuzz/ext4_409.img $(FUZZ_DISCOS) $(or $(FUZZ_SEED),1)
	HOST_CC="$(HOST_CC)" python3 tests/fuzz_archivos_571.py $(FUZZ_COMPRIMIDOS) $(or $(FUZZ_SEED),1)
	python3 tests/nes_rom_379.py build/tests/nes_prueba_379.nes >/dev/null && python3 tests/sms_rom_378.py build/tests/sms_prueba_378.sms >/dev/null && python3 tests/snes_rom_380.py build/tests/snes_prueba_380.sfc >/dev/null && python3 tests/a26_rom_690.py build/tests/a26_prueba_690.a26 && python3 tests/ng_rom_692.py build/tests/ng_prueba_692.neo build/tests/ng_bios_692.rom
	$(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Itests -Isrc/apps -Isrc/core -Isrc -Isrc/agent tests/fuzz_consolas_571.c $(FUZZ_CONSOLAS_SRCS) -o build/fuzz/fuzz_consolas_571
	ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_consolas_571 abc $(FUZZ_CONSOLAS) $(or $(FUZZ_SEED),1)
	ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_consolas_571 md $(FUZZ_CONSOLAS) $(or $(FUZZ_SEED),1)
	ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_consolas_571 nes $(FUZZ_CONSOLAS) $(or $(FUZZ_SEED),1) build/tests/nes_prueba_379.nes
	ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_consolas_571 sms $(FUZZ_CONSOLAS) $(or $(FUZZ_SEED),1) build/tests/sms_prueba_378.sms
	ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_consolas_571 snes $(FUZZ_CONSOLAS) $(or $(FUZZ_SEED),1) build/tests/snes_prueba_380.sfc
	ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_consolas_571 a26 $(FUZZ_CONSOLAS) $(or $(FUZZ_SEED),1) build/tests/a26_prueba_690.a26   # SOMA_690_ATARI2600
	python3 tests/sg_rom_703.py build/tests/sg_prueba_703.sg && ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_consolas_571 sg $(FUZZ_CONSOLAS) $(or $(FUZZ_SEED),1) build/tests/sg_prueba_703.sg   # SOMA_703_SG1000
	python3 tests/cv_rom_704.py build/tests/cv_prueba_704.col && python3 tests/cv_bios_704.py build/tests/cv_bios_704.rom && ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_consolas_571 cv $(FUZZ_CONSOLAS) $(or $(FUZZ_SEED),1) build/tests/cv_prueba_704.col build/tests/cv_bios_704.rom   # SOMA_704_COLECOVISION
	python3 tests/msx_rom_705.py build/tests/msx_prueba_705.rom && python3 tests/msx_bios_705.py build/tests/msx_bios_705.rom && ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_consolas_571 msx $(FUZZ_CONSOLAS) $(or $(FUZZ_SEED),1) build/tests/msx_prueba_705.rom build/tests/msx_bios_705.rom   # SOMA_705_MSX
	python3 tests/pce_rom_706.py build/tests/pce_prueba_706.pce && ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_consolas_571 pce $(FUZZ_CONSOLAS) $(or $(FUZZ_SEED),1) build/tests/pce_prueba_706.pce   # SOMA_706_PCENGINE
	python3 tests/gb_rom_707.py build/tests/gb_prueba_707.gb && ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_consolas_571 gb $(FUZZ_CONSOLAS) $(or $(FUZZ_SEED),1) build/tests/gb_prueba_707.gb   # SOMA_707_GAMEBOY
	python3 tests/a78_rom_708.py build/tests/a78_prueba_708.a78 && ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_consolas_571 a78 $(FUZZ_CONSOLAS) $(or $(FUZZ_SEED),1) build/tests/a78_prueba_708.a78   # SOMA_708_ATARI7800
	python3 tests/ws_rom_709.py build/tests/ws_prueba_709.ws && ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_consolas_571 ws $(FUZZ_CONSOLAS) $(or $(FUZZ_SEED),1) build/tests/ws_prueba_709.ws   # SOMA_709_WONDERSWAN
	python3 tests/gba_rom_710.py build/tests/gba_prueba_710.gba && ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_consolas_571 gba $(FUZZ_CONSOLAS) $(or $(FUZZ_SEED),1) build/tests/gba_prueba_710.gba   # SOMA_710_GBA
	python3 tests/s32x_rom_711.py build/tests/s32x_prueba_711.32x && ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_consolas_571 32x $(FUZZ_CONSOLAS) $(or $(FUZZ_SEED),1) build/tests/s32x_prueba_711.32x   # SOMA_711_32X
	python3 tests/lynx_rom_712.py build/tests/lynx_prueba_712.lnx && ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_consolas_571 lynx $(FUZZ_CONSOLAS) $(or $(FUZZ_SEED),1) build/tests/lynx_prueba_712.lnx   # SOMA_712_LYNX
	python3 tests/ngp_rom_713.py build/tests/ngp_prueba_713.ngc && ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_consolas_571 ngp $(FUZZ_CONSOLAS) $(or $(FUZZ_SEED),1) build/tests/ngp_prueba_713.ngc   # SOMA_713_NGP
	python3 tests/ngcd_disco_715.py build/tests/ngcd_715 && ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_consolas_571 ngcd $(or $(FUZZ_CONSOLAS_CD),300) $(or $(FUZZ_SEED),1) build/tests/ngcd_715/prueba_715.scd   # SOMA_715_NEOGEO_CD (menos vueltas: 8 MB de consola cada una)
	python3 tests/mcd_disco_716.py build/tests/mcd_716 && ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_consolas_571 mcd $(or $(FUZZ_CONSOLAS_CD),300) $(or $(FUZZ_SEED),1) build/tests/mcd_716/prueba_716.scd   # SOMA_716_MEGACD
	ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_consolas_571 ng $$(( $(FUZZ_CONSOLAS) / 10 + 1 )) $(or $(FUZZ_SEED),1) build/tests/ng_prueba_692.neo build/tests/ng_bios_692.rom   # SOMA_692_NEOGEO (cada cuadro cuesta mas)
	python3 tests/cpc_prueba_736.py build/tests/cpc_736 && ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_consolas_571 cpc $(FUZZ_CONSOLAS) $(or $(FUZZ_SEED),1) build/tests/cpc_736/prueba_736.sna build/tests/cpc_736/sistema_736.rom   # SOMA_917_PARTIDAS_SEGURAS
	python3 tests/c64_prueba_744.py build/tests/c64_744 && ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_consolas_571 c64 $(FUZZ_CONSOLAS) $(or $(FUZZ_SEED),1) build/tests/c64_744/prueba_744.prg build/tests/c64_744/kernal_744.rom   # SOMA_917
	@echo "FUZZ ARCHIVOS OK"
	@if command -v ffmpeg >/dev/null; then \
	  ffmpeg -y -loglevel error -f lavfi -i testsrc2=size=320x180:rate=25 -f lavfi -i sine -t 4 -c:v libvpx-vp9 -deadline realtime -cpu-used 8 -c:a libopus build/fuzz/semilla_583.webm && \
	  $(HOST_CC) -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/user/vplay tests/fuzz_mkv_583.c -o build/fuzz/fuzz_mkv_583 && \
	  ASAN_OPTIONS=$(ASAN_FUGAS) ./build/fuzz/fuzz_mkv_583 build/fuzz/semilla_583.webm $(or $(FUZZ_MKV),3000); \
	else echo "== fuzz_mkv_583: sin ffmpeg no hay semilla: SE OMITE"; fi   # SOMA_583_MEDIA_WEBM: el analizador de Matroska

# SOMA_917_PARTIDAS_SEGURAS: barrido de las partidas guardadas de todas las consolas (tools/fuzz_partidas.py): en cada 4 bytes, valores
# extremos; se carga y se juegan 2 cuadros, con ASan y UBSan y -fwrapv como en emusvc. Largo (una o dos horas con 2 nucleos);
# FUZZ_PARTIDAS="gb nes" para unas pocas. No va en make test ni en la CI.
fuzz-partidas:
	@mkdir -p build/fuzz build/tests
	python3 tools/fuzz_partidas.py --prepara
	$(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize=signed-integer-overflow -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Itests -Isrc/apps -Isrc/core -Isrc -Isrc/agent tests/fuzz_consolas_571.c $(FUZZ_CONSOLAS_SRCS) -o build/fuzz/fuzz_partidas_917
	python3 tools/fuzz_partidas.py $(FUZZ_PARTIDAS)

fuzz-hw:
	@mkdir -p build/fuzz
	$(HOST_CC) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/test_hwinfo.c src/core/hwinfo.c -o build/fuzz/test_hwinfo
	./build/fuzz/test_hwinfo 50000

# SOMA_374_PRUEBAS_RAPIDAS: la misma bateria que `make test`, en paralelo y con cache de compilacion de las pruebas del anfitrion
# (tools/pruebas_rapidas.py; -j N hilos, --filtro texto, --sin-cache). Solo cuenta como fallo lo que vuelve a fallar a solas.
.PHONY: test-rapido test-aarch64
test-rapido:
	python3 tools/pruebas_rapidas.py $(RAPIDO)

# SOMA_946_COMPRUEBA_CAMBIOS: para cada vuelta mientras se hace un parche: el nucleo x86_64 (con avisos como errores), la auditoria y
# solo las pruebas que lo cambiado puede romper. DESDE=origin/main mira todo lo que falta por publicar. Antes de entregar,
# tools/github_check.py como siempre.
DESDE ?= HEAD
.PHONY: comprueba
comprueba:
	env -u SOMA_SOLO_ANFITRION $(MAKE) ARCH=x86_64 WERROR=1
	python3 tools/pruebas_rapidas.py --cambios $(DESDE)
	python3 tools/audit.py --strict

# SOMA_374_PRUEBAS_RAPIDAS: compila la imagen aarch64 (QEMU virt), la arranca y le escribe ordenes por la consola serie
test-aarch64:
	python3 tools/prueba_aarch64.py

test:
	$(MAKE) browser-boundary-test
	$(MAKE) pruebas-lcm   # SOMA_262_PUBLICAR
	$(MAKE) pruebas-cc    # SOMA_265_CC
	$(MAKE) pruebas-js    # SOMA_274_JS
	$(MAKE) pruebas-memoria   # SOMA_277_MEMORIA
	$(MAKE) pruebas-chat      # SOMA_285_CHAT
	$(MAKE) pruebas-discos   # SOMA_267_DISCOS
	@mkdir -p build/tests
	$(HOST_CC) $(TEST_CFLAGS) tests/test_lexer.c src/lang/lexer.c -o build/tests/test_lexer
	$(HOST_CC) $(TEST_CFLAGS) tests/test_sbuf.c -o build/tests/test_sbuf
	$(HOST_CC) $(TEST_CFLAGS) -Isrc/core tests/test_zona_332.c src/core/zona.c -o build/tests/test_zona_332 && ./build/tests/test_zona_332   # SOMA_332_HORA
	$(HOST_CC) $(TEST_CFLAGS) -Isrc/core tests/test_smp_reparto_862.c -o build/tests/test_smp_reparto_862 && ./build/tests/test_smp_reparto_862   # SOMA_862_NUCLEOS: que nucleos reciben los trozos de smp_parallel
	$(HOST_CC) $(TEST_CFLAGS) -DCRUN_SOLO_FORMATO tests/test_coder_run_333.c src/apps/coder_run.c -o build/tests/test_coder_run_333 && ./build/tests/test_coder_run_333   # SOMA_333_SALIDA
	$(HOST_CC) $(TEST_CFLAGS) tests/test_lang.c tests/stubs_common.c tests/stubs_lang.c src/lang/lang.c src/lang/vm.c src/lang/lexer.c -o build/tests/test_lang
	$(HOST_CC) $(TEST_CFLAGS) tests/test_lang_264.c tests/stubs_common.c tests/stubs_lang.c src/lang/lang.c src/lang/vm.c src/lang/lexer.c -o build/tests/test_lang_264   # SOMA_264_LANG
	$(HOST_CC) $(TEST_CFLAGS) tests/test_lang_566.c tests/stubs_common.c tests/stubs_lang.c src/lang/lang.c src/lang/vm.c src/lang/lexer.c -o build/tests/test_lang_566   # SOMA_566_PROGRAMADOR_PEQUENOS
	$(HOST_CC) $(TEST_CFLAGS) tests/test_coder_sim.c src/apps/coder_core.c src/apps/mdpy_ref.c src/apps/coder_estructura.c tests/stubs_common.c tests/stubs_lang.c src/lang/lang.c src/lang/vm.c src/lang/lexer.c -o build/tests/test_coder_sim
	$(HOST_CC) $(TEST_CFLAGS) tests/test_coder_estructura_516.c src/apps/coder_estructura.c tests/stubs_common.c tests/stubs_lang.c src/lang/lang.c src/lang/vm.c src/lang/lexer.c -o build/tests/test_coder_estructura_516   # SOMA_516_PROGRAMADOR
	$(HOST_CC) $(TEST_CFLAGS) tests/test_coder_235.c src/apps/coder_core.c src/apps/mdpy_ref.c src/apps/coder_estructura.c tests/stubs_common.c tests/stubs_lang.c src/lang/lang.c src/lang/vm.c src/lang/lexer.c -o build/tests/test_coder_235
	$(HOST_CC) $(TEST_CFLAGS) tests/test_coder_py_239.c src/apps/coder_core.c src/apps/mdpy_ref.c src/apps/coder_estructura.c tests/stubs_common.c tests/stubs_lang.c src/lang/lang.c src/lang/vm.c src/lang/lexer.c -o build/tests/test_coder_py_239
	$(HOST_CC) $(TEST_CFLAGS) tests/test_fs.c tests/stubs_common.c tests/stubs_fs.c src/fs/fs.c $(FS_UNIDADES) -o build/tests/test_fs -pthread
	$(HOST_CC) $(TEST_CFLAGS) -include tests/host_heap_cfg.h tests/test_heap.c tests/stubs_common.c tests/stubs_heap.c tests/stubs_vmm.c src/core/mem.c -o build/tests/test_heap
	$(HOST_CC) $(TEST_CFLAGS) -include tests/host_sched_cfg.h tests/test_sched.c src/core/thread.c src/core/panic.c src/core/mutex.c tests/stubs_common.c tests/stubs_vmm.c tests/stubs_sched.c -o build/tests/test_sched
	$(HOST_CC) $(TEST_CFLAGS) -DSOMA_HOST_PANIC=1 tests/test_panic.c src/core/panic.c tests/stubs_common.c tests/stubs_vmm.c -o build/tests/test_panic
	$(HOST_CC) $(TEST_CFLAGS) -include tests/host_sched_cfg.h tests/test_mutex.c src/core/mutex.c src/core/thread.c src/core/panic.c tests/stubs_common.c tests/stubs_vmm.c tests/stubs_sched.c -o build/tests/test_mutex
	$(HOST_CC) $(TEST_CFLAGS) -DSRCFS_LZMA_DIRECTO tests/test_srcfs.c src/fs/srcfs.c src/apps/web_inflate.c src/apps/lzma_dec.c tests/stubs_common.c tests/stubs_fs.c -o build/tests/test_srcfs
	$(HOST_CC) $(TEST_CFLAGS) tests/test_elf.c src/core/elf.c -o build/tests/test_elf
	$(HOST_CC) $(TEST_CFLAGS) -Isrc/arch/x86_64 tests/test_uaccess.c -o build/tests/test_uaccess
	$(HOST_CC) $(TEST_CFLAGS) -Isrc/arch/x86_64 tests/test_pic_irq.c -o build/tests/test_pic_irq
	$(HOST_CC) $(TEST_CFLAGS) tests/test_agent_policy.c -o build/tests/test_agent_policy
	$(HOST_CC) $(TEST_CFLAGS) tests/test_acceso_363.c src/core/unidades.c src/core/exfat.c src/core/acceso.c -o build/tests/test_acceso_363   # SOMA_363_ACCESO
	$(HOST_CC) $(TEST_CFLAGS) tests/test_user_path.c -o build/tests/test_user_path
	$(HOST_CC) $(TEST_CFLAGS) tests/test_pmm_scan.c -o build/tests/test_pmm_scan
	$(HOST_CC) $(TEST_CFLAGS) tests/test_perezosa_1628.c -o build/tests/test_perezosa_1628      # SOMA_1628_BSS_PEREZOSO
	$(HOST_CC) $(TEST_CFLAGS) tests/test_pila_canario_306.c -o build/tests/test_pila_canario_306      # SOMA_306_PILAS
	$(HOST_CC) $(TEST_CFLAGS) tests/test_agent_protegidos_307.c -o build/tests/test_agent_protegidos_307      # SOMA_307_SEGURIDAD
	$(HOST_CC) $(TEST_CFLAGS) tests/test_agent_lectura_387.c -o build/tests/test_agent_lectura_387      # SOMA_387_LECTURA
	$(HOST_CC) $(TEST_CFLAGS) tests/test_wifi_politica_388.c -o build/tests/test_wifi_politica_388      # SOMA_388_WIFI_REBAJA
	$(HOST_CC) $(TEST_CFLAGS) tests/test_sesion_394.c src/core/sesion.c src/core/tlscrypto.c src/core/crypto.c -o build/tests/test_sesion_394      # SOMA_394_BLOQUEO
	$(HOST_CC) $(TEST_CFLAGS) -DLLV_HOST_TEST -D_GNU_SOURCE tests/test_llavero_395.c src/core/llavero.c src/core/sesion.c src/core/tlscrypto.c src/core/crypto.c -o build/tests/test_llavero_395      # SOMA_395_LLAVERO
	$(HOST_CC) $(TEST_CFLAGS) -DMED_HOST_TEST tests/test_medidas_396.c src/core/medidas.c -o build/tests/test_medidas_396      # SOMA_396_RENDIMIENTO
	$(HOST_CC) $(TEST_CFLAGS) -DLLV_HOST_TEST -D_GNU_SOURCE tests/test_claves_red_397.c src/core/llavero.c src/core/sesion.c src/core/tlscrypto.c src/core/crypto.c -o build/tests/test_claves_red_397      # SOMA_397_CLAVES_RED
	$(HOST_CC) $(TEST_CFLAGS) tests/test_ordenes_agente_398.c -o build/tests/test_ordenes_agente_398      # SOMA_398_ORDENES_AGENTE
	$(HOST_CC) $(TEST_CFLAGS) tests/test_primeros_400.c -o build/tests/test_primeros_400      # SOMA_400_PRIMEROS_PASOS
	$(HOST_CC) $(TEST_CFLAGS) tests/test_primeros_401.c -o build/tests/test_primeros_401      # SOMA_401_PRIMEROS_RED
	$(HOST_CC) $(TEST_CFLAGS) tests/test_primeros_402.c -o build/tests/test_primeros_402      # SOMA_402_PRIMEROS_IA
	$(HOST_CC) $(TEST_CFLAGS) tests/test_primeros_403.c -o build/tests/test_primeros_403      # SOMA_403_PRIMEROS_MEMORIA
	$(HOST_CC) -std=gnu11 -O2 $(TEST_WARN) -g -fsanitize=address,undefined -fno-sanitize-recover=undefined $(if $(filter 1,$(STRICT)),-Werror) tests/test_memfn_gen_308.c -o build/tests/test_memfn_gen_308      # SOMA_308_EFICIENCIA
	$(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined $(TEST_INC) tests/test_tcp_reap.c tests/stubs_netif.c src/net/net.c src/net/ip.c src/net/udp.c src/net/tcp.c -o build/tests/test_tcp_reap
	$(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined $(TEST_INC) tests/test_tcp_send.c tests/stubs_netif.c src/net/net.c src/net/ip.c src/net/udp.c src/net/tcp.c -o build/tests/test_tcp_send
	$(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined $(TEST_INC) tests/test_tcp_rx.c tests/stubs_netif.c src/net/net.c src/net/ip.c src/net/udp.c src/net/tcp.c -o build/tests/test_tcp_rx
	$(HOST_CC) $(TEST_CFLAGS) -O2 tests/test_tcp_446.c tests/stubs_netif.c src/net/net.c src/net/ip.c src/net/udp.c src/net/tcp.c -o build/tests/test_tcp_446      # SOMA_446_RED_RAPIDA
	$(HOST_CC) $(TEST_CFLAGS) tests/test_tcp_anillos_1629.c -o build/tests/test_tcp_anillos_1629      # SOMA_1629_ANILLOS
	$(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined $(TEST_INC) tests/test_red_1101.c tests/stubs_netif.c src/net/net.c src/net/ip.c src/net/udp.c src/net/tcp.c src/net/dns.c -o build/tests/test_red_1101      # SOMA_1101_RED_SIN_ESPERAS
	$(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_aire_1110.c tests/stubs_netif.c src/net/net.c src/net/ip.c src/net/udp.c src/net/tcp.c src/net/dns.c src/drivers/wifi_cola.c -o build/tests/test_aire_1110      # SOMA_1110_COLA_WIFI
	$(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_wifi_ht_447.c src/drivers/wifi_ht.c -o build/tests/test_wifi_ht_447      # SOMA_447_WIFI_HT
	$(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DARP_CHAL_MS=30 $(TEST_INC) tests/test_arp_191.c src/net/net.c src/net/ip.c src/net/udp.c src/net/tcp.c -o build/tests/test_arp_191
	$(HOST_CC) $(TEST_CFLAGS) tests/test_rng_192.c src/core/rng.c src/core/tlscrypto.c src/core/crypto.c -o build/tests/test_rng_192
	$(HOST_CC) $(TEST_CFLAGS) tests/test_agent_net_193.c src/agent/agent_net.c -o build/tests/test_agent_net_193
	$(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_x509_194.c src/core/x509.c src/core/tls_roots.c src/core/tlscrypto.c src/core/crypto.c -o build/tests/test_x509_194
	$(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_llm_proto_195.c src/agent/llm_proto.c -o build/tests/test_llm_proto_195
	$(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_llm_vision_248.c src/agent/llm_proto.c -o build/tests/test_llm_vision_248   # SOMA_248_DOC
	@if [ "$(HOST_MACHINE)" = x86_64 ] || [ "$(HOST_MACHINE)" = amd64 ]; then echo "$(HOST_CC) -O2 -g -Wall -Wextra -fsanitize=address,undefined tests/test_memfn_199.c -o build/tests/test_memfn_199"; $(HOST_CC) -O2 -g -Wall -Wextra -fsanitize=address,undefined tests/test_memfn_199.c -o build/tests/test_memfn_199; else echo "test_memfn_199: memfn.h es ensamblador x86 y este equipo es $(HOST_MACHINE): se omite (se prueba en Linux x86_64 y en QEMU)"; fi   # SOMA_267_DISCOS
	$(HOST_CC) -O1 -g -w -fsanitize=address,undefined -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_f64_200.c src/apps/web_f64.c -o build/tests/test_f64_200
	$(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -fwrapv -fno-sanitize=signed-integer-overflow,shift,nonnull-attribute -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Itests tests/fuzz_http_201.c src/apps/web_net.c src/apps/web_inflate.c -o build/tests/fuzz_http_201
	$(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -fwrapv -fno-sanitize=signed-integer-overflow,shift,nonnull-attribute -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Itests tests/fuzz_h2_1000.c src/apps/web_inflate.c -o build/tests/fuzz_h2_1000
	$(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -fwrapv -fno-sanitize=signed-integer-overflow,shift,nonnull-attribute -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Itests tests/test_web_origen_390.c src/apps/web_net.c src/apps/web_inflate.c -o build/tests/test_web_origen_390      # SOMA_390_NAVEGADOR_ORIGEN
	$(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -fwrapv -fno-sanitize=signed-integer-overflow,shift,nonnull-attribute -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Itests tests/test_web_galletas_961.c src/apps/web_net.c src/apps/web_inflate.c -o build/tests/test_web_galletas_961      # SOMA_961_GALLETAS
	$(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -fwrapv -fno-sanitize=signed-integer-overflow,shift,nonnull-attribute -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Itests tests/test_hora_red_587.c src/apps/web_net.c src/apps/web_inflate.c -o build/tests/test_hora_red_587      # SOMA_587_HORA_RED
	$(HOST_CC) $(TEST_CFLAGS) -Isrc/core tests/test_bt_590.c src/core/bt_le.c src/core/hid_proto.c src/core/crypto.c src/core/x509.c src/core/tlscrypto.c -o build/tests/test_bt_590      # SOMA_590_BLUETOOTH_LE
	$(HOST_CC) -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 tests/test_sbx_ref.c src/apps/web_img.c src/apps/bmp_dec.c src/apps/web_jpeg.c src/apps/web_inflate.c src/core/jpeg.c src/apps/pdf.c -o build/tests/test_sbx_ref
	$(HOST_CC) $(TEST_CFLAGS) tests/test_disk_layout.c -o build/tests/test_disk_layout
	$(HOST_CC) $(TEST_CFLAGS) tests/test_httpd_policy.c -o build/tests/test_httpd_policy
	$(HOST_CC) $(TEST_CFLAGS) tests/test_errno.c -o build/tests/test_errno
	$(HOST_CC) $(TEST_CFLAGS) tests/test_slotio.c -o build/tests/test_slotio
	$(HOST_CC) $(TEST_CFLAGS) tests/test_ckptio.c -o build/tests/test_ckptio
	$(HOST_CC) $(TEST_CFLAGS) tests/test_spillio.c src/fs/bigfs.c -o build/tests/test_spillio
	$(HOST_CC) $(TEST_CFLAGS) -DVMM_HOST_TEST tests/test_vmm.c tests/stubs_common.c src/arch/x86_64/vmm.c -o build/tests/test_vmm
	$(HOST_CC) $(TEST_CFLAGS) tests/test_bigfs.c src/fs/bigfs.c -o build/tests/test_bigfs
	$(HOST_CC) $(TEST_CFLAGS) tests/test_audio.c src/core/audio.c -o build/tests/test_audio
	$(HOST_CC) $(TEST_CFLAGS) tests/test_wav.c src/core/wav.c -o build/tests/test_wav
	$(HOST_CC) $(TEST_CFLAGS) tests/test_jpeg.c src/core/jpeg.c -o build/tests/test_jpeg
	$(HOST_CC) $(TEST_CFLAGS) tests/test_avi.c src/core/avi.c -o build/tests/test_avi
	$(HOST_CC) $(TEST_CFLAGS) tests/test_termcore.c src/apps/term_core.c -o build/tests/test_termcore
	$(HOST_CC) $(TEST_CFLAGS) tests/test_youtube_250.c -o build/tests/test_youtube_250   # SOMA_250_YOUTUBE
	$(HOST_CC) $(TEST_CFLAGS) tests/test_youtube_ia_251.c -o build/tests/test_youtube_ia_251   # SOMA_251_YOUTUBE_IA
	$(HOST_CC) $(TEST_CFLAGS) tests/test_yt_busquedas_335.c -o build/tests/test_yt_busquedas_335   # SOMA_335_YT_BUSQUEDAS
	$(HOST_CC) $(TEST_CFLAGS) -Isrc/agent tests/test_inv_tema_336.c src/agent/inv_tema.c -o build/tests/test_inv_tema_336   # SOMA_336_INVESTIGA_TEMAS
	$(HOST_CC) $(TEST_CFLAGS) -Isrc/apps tests/test_noticias_337.c src/apps/noticias_rss.c -o build/tests/test_noticias_337   # SOMA_337_NOTICIAS
	$(HOST_CC) $(TEST_CFLAGS) -DAGR_SOLO_PURO -Isrc/agent tests/test_agentes_338.c src/agent/agentes_reg.c -o build/tests/test_agentes_338   # SOMA_338_AGENTES
	$(HOST_CC) $(TEST_CFLAGS) -Isrc/net tests/test_red_hostil_340.c src/net/dhcp_proto.c -o build/tests/test_red_hostil_340 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_red_hostil_340   # SOMA_340_RED_HOSTIL: DNS, DHCP y panel web con datos hostiles
	$(HOST_CC) $(TEST_CFLAGS) -Isrc/core tests/test_uvc_hostil_340.c src/core/uvc.c -o build/tests/test_uvc_hostil_340 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_uvc_hostil_340   # SOMA_340_RED_HOSTIL: camara USB falsa
	$(HOST_CC) $(TEST_CFLAGS) -Isrc/core tests/test_usbnet_171.c src/core/usbnet_proto.c -o build/tests/test_usbnet_171 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_usbnet_171   # SOMA_340_RED_HOSTIL: existia y no se ejecutaba
	$(HOST_CC) $(TEST_CFLAGS) -Isrc/core tests/test_usb_908.c src/core/usbnet_proto.c -o build/tests/test_usb_908 && ./build/tests/test_usb_908   # SOMA_908_ISSUES: los avisos de enlace de RNDIS (issue #6)
	$(HOST_CC) $(TEST_CFLAGS) -Isrc/arch/x86_64 tests/test_usbdisk_162.c -o build/tests/test_usbdisk_162 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_usbdisk_162   # SOMA_340_RED_HOSTIL: existia y no se ejecutaba
	$(HOST_CC) $(TEST_CFLAGS) -Wno-misleading-indentation tests/fuzz_net.c tests/stubs_netif.c src/net/net.c src/net/ip.c src/net/udp.c src/net/tcp.c -o build/tests/fuzz_net && ASAN_OPTIONS=detect_leaks=0 ./build/tests/fuzz_net 3000 1   # SOMA_340_RED_HOSTIL: la pila TCP/IP en cada make test (make fuzz-net para pasadas largas)
	@$(MAKE) --no-print-directory fuzz-archivos FUZZ_DISCOS=1500 FUZZ_COMPRIMIDOS=40 FUZZ_CONSOLAS=400   # SOMA_571_FUZZ_ARCHIVOS: una pasada corta en cada make test (make fuzz-archivos para las largas)
	$(HOST_CC) $(TEST_CFLAGS) -Isrc/core tests/test_navegador_memoria_341.c -o build/tests/test_navegador_memoria_341 && ./build/tests/test_navegador_memoria_341   # SOMA_341_NAVEGADOR_MEMORIA (en QEMU: python3 tests/prueba_navegador_341.py)
	$(HOST_CC) $(TEST_CFLAGS) -DWEB_HOST_TEST -Isrc/apps tests/test_jpeg_reducido_342.c src/apps/web_jpeg.c src/core/jpeg_enc.c src/core/uvc.c -o build/tests/test_jpeg_reducido_342 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_jpeg_reducido_342   # SOMA_342_NAVEGADOR_AGIL
	python3 tests/test_pasarela_342.py   # SOMA_342_NAVEGADOR_AGIL: la pasarela reutiliza conexiones (sin Internet)
	@if [ "$$(uname -s)" = Linux ] && [ "$$(uname -m)" = x86_64 ]; then $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -Werror -Isrc/apps tests/test_web_dl_343.c src/user/web_dl.c -o build/tests/test_web_dl_343 && ./build/tests/test_web_dl_343; else echo "== test_web_dl_343: solo en Linux x86_64 (cambio de pila del navegador): SE OMITE"; fi   # SOMA_343_DESCARGAS
	$(HOST_CC) $(TEST_CFLAGS) tests/test_mp4_252.c -o build/tests/test_mp4_252   # SOMA_252_VIDEO_NATIVO
	$(HOST_CC) $(TEST_CFLAGS) -DYT_HTTPS_PURE_ONLY tests/test_yt_inner_252.c src/apps/yt_https.c -o build/tests/test_yt_inner_252
	./build/tests/test_lexer
	./build/tests/test_sbuf
	./build/tests/test_lang
	./build/tests/test_lang_264
	./build/tests/test_lang_566
	./build/tests/test_coder_sim
	./build/tests/test_coder_estructura_516
	./build/tests/test_coder_235
	./build/tests/test_coder_py_239
	./build/tests/test_fs
	./build/tests/test_fs persist-write build/tests/disk.img
	./build/tests/test_fs persist-check build/tests/disk.img
	./build/tests/test_fs disco-tarde build/tests/disk.img   # SOMA_888_DISCO_TARDE: un archivo pedido antes de tener el disco no lo pisa
	./build/tests/test_fs disco-medio build/tests/disk.img   # SOMA_1079_CARGA_DISCO: nadie ve el disco a medio cargar
	./build/tests/test_heap
	$(HOST_CC) $(TEST_CFLAGS) tests/test_hwinfo.c src/core/hwinfo.c -o build/tests/test_hwinfo
	./build/tests/test_hwinfo 2000
	$(HOST_CC) $(TEST_CFLAGS) tests/test_nvme.c src/core/nvme_proto.c -o build/tests/test_nvme
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_nvme
	$(HOST_CC) $(TEST_CFLAGS) tests/test_blk.c src/core/blk.c -o build/tests/test_blk
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_blk
	$(HOST_CC) $(TEST_CFLAGS) tests/test_xhci.c src/core/xhci_proto.c -o build/tests/test_xhci
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_xhci
	$(HOST_CC) $(TEST_CFLAGS) tests/test_hid.c src/core/hid_proto.c src/core/xhci_proto.c -o build/tests/test_hid
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_hid
	$(HOST_CC) $(TEST_CFLAGS) tests/test_msc.c src/core/msc_proto.c -o build/tests/test_msc
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_msc
	$(HOST_CC) $(TEST_CFLAGS) tests/test_sd.c src/core/sd_proto.c -o build/tests/test_sd
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_sd
	$(HOST_CC) $(TEST_CFLAGS) tests/test_pcie.c src/core/pcie_proto.c -o build/tests/test_pcie
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_pcie
	$(HOST_CC) $(TEST_CFLAGS) tests/test_mbox.c src/core/mbox_proto.c -o build/tests/test_mbox
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_mbox
	$(HOST_CC) $(TEST_CFLAGS) tests/test_rp1.c src/core/rp1_proto.c -o build/tests/test_rp1
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_rp1
	$(HOST_CC) $(TEST_CFLAGS) tests/test_gem.c src/core/gem_proto.c -o build/tests/test_gem
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_gem
	$(HOST_CC) $(TEST_CFLAGS) tests/test_gpio.c src/core/gpio_proto.c -o build/tests/test_gpio
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_gpio
	$(HOST_CC) $(TEST_CFLAGS) tests/test_sdio.c src/core/sdio_proto.c -o build/tests/test_sdio
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_sdio
	$(HOST_CC) $(TEST_CFLAGS) tests/test_wpa.c src/core/crypto.c src/core/wpa.c src/net/netif.c -o build/tests/test_wpa
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_wpa
	$(HOST_CC) $(TEST_CFLAGS) tests/test_ccmp_175.c src/core/ccmp.c src/core/crypto.c -o build/tests/test_ccmp_175
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ccmp_175
	$(HOST_CC) $(TEST_CFLAGS) tests/test_tls_176.c src/core/tlscrypto.c src/core/crypto.c -o build/tests/test_tls_176
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_tls_176
	@if [ "$(HOST_MACHINE)" = x86_64 ] || [ "$(HOST_MACHINE)" = amd64 ]; then $(HOST_CC) -O2 -Wall -Wextra -Isrc/core -Isrc -Isrc/arch/x86_64 tests/test_gcm_hw_1002.c src/user/web_aes.c src/core/tlscrypto.c src/core/crypto.c -o build/tests/test_gcm_hw_1002 && ./build/tests/test_gcm_hw_1002; fi
	@if [ "$(HOST_MACHINE)" = x86_64 ] || [ "$(HOST_MACHINE)" = amd64 ]; then set -ex; $(HOST_CC) $(TEST_CFLAGS) -DHDA_HOST_TEST tests/test_mic_177.c -o build/tests/test_mic_177; ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_mic_177; else echo "test_mic_177: hda.c usa ensamblador x86 (rdtsc) y este equipo es $(HOST_MACHINE): se omite"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_micrec_177"; if $(HOST_CC) $(TEST_CFLAGS) tests/test_micrec_177.c -lm -o build/tests/test_micrec_177; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_micrec_177; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_micrec_177: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_micrec_1650"; if $(HOST_CC) $(TEST_CFLAGS) tests/test_micrec_1650.c -lm -o build/tests/test_micrec_1650; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_micrec_1650; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_micrec_1650: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_1650_MICRO_SIN_HUECOS
	@echo "[prueba] test_uvc_178"; if $(HOST_CC) $(TEST_CFLAGS) tests/test_uvc_178.c src/core/uvc.c -o build/tests/test_uvc_178; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_uvc_178; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_uvc_178: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_avi_wr_178"; if $(HOST_CC) $(TEST_CFLAGS) tests/test_avi_wr_178.c src/core/avi_wr.c src/core/avi.c -o build/tests/test_avi_wr_178; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_avi_wr_178; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_avi_wr_178: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_jpeg_enc_179"; if $(HOST_CC) $(TEST_CFLAGS) tests/test_jpeg_enc_179.c src/core/jpeg_enc.c src/core/uvc.c src/core/jpeg.c -lm -o build/tests/test_jpeg_enc_179; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_jpeg_enc_179; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_jpeg_enc_179: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_scrcap_179"; if $(HOST_CC) $(TEST_CFLAGS) tests/test_scrcap_179.c src/core/scrcap_dsp.c -lm -o build/tests/test_scrcap_179; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_scrcap_179; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_scrcap_179: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_web_img_180"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Itests tests/test_web_img_180.c src/apps/web_img.c src/apps/bmp_dec.c src/apps/web_jpeg.c src/apps/web_inflate.c src/core/jpeg.c -o build/tests/test_web_img_180; then ./build/tests/test_web_img_180; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_img_180: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_paint_ia_292"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/agent -Itests tests/test_paint_ia_292.c src/apps/paint_svg.c src/agent/agent_ruta.c src/apps/web_img.c src/apps/bmp_dec.c src/apps/web_jpeg.c src/apps/web_inflate.c src/core/jpeg.c -o build/tests/test_paint_ia_292; then ./build/tests/test_paint_ia_292; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_paint_ia_292: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_292_PAINT_IA
	@echo "[prueba] test_paint_ia_maquina_292"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Itests -Itests/host_inc -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 tests/test_paint_ia_maquina_292.c src/apps/paint_svg.c src/apps/web_img.c src/apps/bmp_dec.c src/apps/web_jpeg.c src/apps/web_inflate.c src/core/jpeg.c -o build/tests/test_paint_ia_maquina_292; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_paint_ia_maquina_292; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_paint_ia_maquina_292: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_292_PAINT_IA
	@echo "[prueba] test_web_layout_181"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_layout_181.c tests/layhost/fbhost.c tests/layhost/fbtarget.c src/apps/web_layout.c src/apps/web_css.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_font.c src/ui/soma_fonts.c -o build/tests/test_web_layout_181; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_web_layout_181; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_layout_181: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_web_css_530"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_css_530.c tests/layhost/fbhost.c tests/layhost/fbtarget.c src/apps/web_layout.c src/apps/web_css.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_font.c src/ui/soma_fonts.c -o build/tests/test_web_css_530; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_web_css_530; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_css_530: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_530_CSS
	@echo "[prueba] test_web_cols_534"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_cols_534.c tests/layhost/fbhost.c tests/layhost/fbtarget.c src/apps/web_layout.c src/apps/web_css.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_font.c src/ui/soma_fonts.c -o build/tests/test_web_cols_534; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_web_cols_534; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_cols_534: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_534_COLUMNAS
	@echo "[prueba] test_web_sel_818"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_sel_818.c tests/layhost/fbhost.c tests/layhost/fbtarget.c src/apps/web_layout.c src/apps/web_css.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_font.c src/ui/soma_fonts.c -o build/tests/test_web_sel_818; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_web_sel_818; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_sel_818: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_818_SELECCION
	@echo "[prueba] test_web_campos_819"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_campos_819.c tests/layhost/fbhost.c tests/layhost/fbtarget.c src/apps/web_layout.c src/apps/web_css.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_font.c src/ui/soma_fonts.c -o build/tests/test_web_campos_819; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_web_campos_819; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_campos_819: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_819_CAMPOS
	@echo "[prueba] test_web_buscar_830"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_buscar_830.c tests/layhost/fbhost.c tests/layhost/fbtarget.c src/apps/web_layout.c src/apps/web_css.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_font.c src/ui/soma_fonts.c -o build/tests/test_web_buscar_830; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_web_buscar_830; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_buscar_830: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_830_BUSCAR
	@echo "[prueba] test_web_rem_346"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_rem_346.c tests/layhost/fbhost.c tests/layhost/fbtarget.c src/apps/web_layout.c src/apps/web_css.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_font.c src/ui/soma_fonts.c -o build/tests/test_web_rem_346; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_web_rem_346; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_rem_346: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_346_NAVEGADOR_RENDER
	@echo "[prueba] test_web_paint_346"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_paint_346.c tests/layhost/fbhost.c tests/layhost/fbtarget.c src/apps/web_layout.c src/apps/web_css.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_font.c src/ui/soma_fonts.c -o build/tests/test_web_paint_346; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_web_paint_346; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_paint_346: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_346_NAVEGADOR_RENDER
	@echo "[prueba] test_web_bgimg_347"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_bgimg_347.c tests/layhost/fbhost.c tests/layhost/fbtarget.c src/apps/web_layout.c src/apps/web_css.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_font.c src/ui/soma_fonts.c -o build/tests/test_web_bgimg_347; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_web_bgimg_347; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_bgimg_347: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_347_NAVEGADOR_ICONOS
	@echo "[prueba] test_web_serif_347"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_serif_347.c tests/layhost/fbhost.c tests/layhost/fbtarget.c src/apps/web_layout.c src/apps/web_css.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_font.c src/ui/soma_fonts.c -o build/tests/test_web_serif_347; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_web_serif_347; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_serif_347: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_347_NAVEGADOR_SERIF
	@echo "[prueba] test_web_estilos_351"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_estilos_351.c tests/layhost/fbhost.c tests/layhost/fbtarget.c src/apps/web_layout.c src/apps/web_css.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_font.c src/ui/soma_fonts.c -o build/tests/test_web_estilos_351; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_web_estilos_351; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_estilos_351: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_351_ESTILOS_RAPIDOS
	@echo "[prueba] test_web_clic_354"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_clic_354.c tests/layhost/fbhost.c tests/layhost/fbtarget.c src/apps/web_layout.c src/apps/web_css.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_font.c src/ui/soma_fonts.c -o build/tests/test_web_clic_354; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_web_clic_354; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_clic_354: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_354_CLIC_MODAL
	@echo "[prueba] test_web_fuentes_348"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests -Ithird_party/brotli/include tests/test_web_fuentes_348.c tests/layhost/fbhost.c tests/layhost/fbtarget.c src/apps/web_layout.c src/apps/web_css.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_font.c src/ui/soma_fonts.c src/apps/web_wfont.c src/apps/web_inflate.c $(BROTLI_SRCS) -o build/tests/test_web_fuentes_348; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_web_fuentes_348; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_fuentes_348: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_348_FUENTES_WEB
	@echo "[prueba] test_web_font_182"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_font_182.c tests/layhost/fbhost.c src/apps/web_font.c src/ui/soma_fonts.c src/apps/web_css.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c -o build/tests/test_web_font_182; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_web_font_182; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_font_182: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_web_js_183"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_js_183.c src/apps/web_js_*.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_css.c src/apps/web_net.c $(SIN_RESOLVER) -o build/tests/test_web_js_183; then ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0 ./build/tests/test_web_js_183 2>/dev/null; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_js_183: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_web_js_185"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_js_185.c src/apps/web_js_*.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_css.c src/apps/web_net.c $(SIN_RESOLVER) -o build/tests/test_web_js_185; then ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0 ./build/tests/test_web_js_185 2>/dev/null; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_js_185: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_web_js_186"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_js_186.c src/apps/web_js_*.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_css.c src/apps/web_net.c $(SIN_RESOLVER) -o build/tests/test_web_js_186; then ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0 ./build/tests/test_web_js_186 2>/dev/null; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_js_186: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_web_wasm_833"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_wasm_833.c src/apps/web_js_*.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_css.c src/apps/web_net.c $(SIN_RESOLVER) -o build/tests/test_web_wasm_833; then ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0 ./build/tests/test_web_wasm_833 2>/dev/null; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_wasm_833: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_833_WASM: WebAssembly (diferencial con V8 y fuzz)
	@echo "[prueba] test_web_wasm_838"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_wasm_838.c src/apps/web_js_*.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_css.c src/apps/web_net.c $(SIN_RESOLVER) -o build/tests/test_web_wasm_838; then ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0 ./build/tests/test_web_wasm_838 2>/dev/null; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_wasm_838: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_838_WASM_EXCEPCIONES: excepciones de WebAssembly (contra V8 y fuzz)
	@echo "[prueba] test_web_wasm_839"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_wasm_839.c src/apps/web_js_*.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_css.c src/apps/web_net.c $(SIN_RESOLVER) -o build/tests/test_web_wasm_839; then ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0 ./build/tests/test_web_wasm_839 2>/dev/null; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_wasm_839: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_839_WASM_SIMD: SIMD de WebAssembly (las 236 ordenes contra V8 y fuzz)
	@echo "[prueba] test_web_worker_840"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_worker_840.c src/apps/web_js_*.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_css.c src/apps/web_net.c $(SIN_RESOLVER) -o build/tests/test_web_worker_840; then ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0 ./build/tests/test_web_worker_840 2>/dev/null; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_worker_840: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_840_WEB_WORKERS: Web Workers y clonado estructurado
	@echo "[prueba] test_web_hilos_841"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_hilos_841.c src/apps/web_js_*.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_css.c src/apps/web_net.c $(SIN_RESOLVER) -o build/tests/test_web_hilos_841; then ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0 ./build/tests/test_web_hilos_841 2>/dev/null; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_hilos_841: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_841_HILOS: SharedArrayBuffer, Atomics y atomicas de wasm (contra V8)
	@echo "[prueba] test_regex_843"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_regex_843.c src/apps/web_js_*.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_css.c src/apps/web_net.c $(SIN_RESOLVER) -o build/tests/test_regex_843; then ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0 ./build/tests/test_regex_843 2>/dev/null; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_regex_843: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_843_REGEX_RAPIDO: 4000 regex al azar iguales que V8
	@echo "[prueba] test_regex_843_pila"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -DWRE_SOLO_PILA -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_regex_843.c src/apps/web_js_*.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_css.c src/apps/web_net.c $(SIN_RESOLVER) -o build/tests/test_regex_843_pila; then ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0 ./build/tests/test_regex_843_pila 2>/dev/null; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_regex_843: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_843_REGEX_RAPIDO: 4000 regex al azar iguales que V8
	@echo "[prueba] test_jpeg_rapido_844"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Itests tests/test_jpeg_rapido_844.c src/apps/web_img.c src/apps/bmp_dec.c src/apps/web_jpeg.c src/apps/web_inflate.c src/core/jpeg.c -o build/tests/test_jpeg_rapido_844; then ./build/tests/test_jpeg_rapido_844; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_jpeg_rapido_844: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_844_IMAGENES_RAPIDAS: JPEG y PNG mas rapidos con los mismos pixeles que antes
	@echo "[prueba] test_f64_hw_845"; if $(HOST_CC) -std=gnu11 -O2 -g -w -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Itests tests/test_f64_hw_845.c src/apps/web_f64.c -o build/tests/test_f64_hw_845; then ./build/tests/test_f64_hw_845; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_f64_hw_845: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_845_F64_HW: SSE2 y software dan los mismos bits
	@echo "[prueba] test_lexer_846"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_lexer_846.c src/apps/web_js_*.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_css.c src/apps/web_net.c $(SIN_RESOLVER) -o build/tests/test_lexer_846; then ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0 ./build/tests/test_lexer_846 2>/dev/null; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_lexer_846: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_846_LEXER_RAPIDO: el mismo arbol que el analizador de antes
	@echo "[prueba] test_enteros_847"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_enteros_847.c src/apps/web_js_*.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_css.c src/apps/web_net.c $(SIN_RESOLVER) -o build/tests/test_enteros_847; then ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0 ./build/tests/test_enteros_847 2>/dev/null; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_enteros_847: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_847_ENTEROS_53: operaciones con enteros hasta 2^53 iguales que V8
	@echo "[prueba] test_numero_848"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Itests tests/test_numero_848.c src/apps/web_f64.c -o build/tests/test_numero_848; then ./build/tests/test_numero_848; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_numero_848: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_848_NUMERO_A_TEXTO: numero a texto y texto a numero iguales que V8
	@echo "[prueba] test_red_actual_849"; if $(HOST_CC) -std=gnu11 -O1 -g -w -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_red_actual_849.c src/apps/web_net.c $(SIN_RESOLVER) -o build/tests/test_red_actual_849; then ./build/tests/test_red_actual_849; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_red_actual_849: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_849_RED_ACTUAL: https directo en redes reales
	@echo "[prueba] test_scripts_enormes_850"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_scripts_enormes_850.c src/apps/web_js_*.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_css.c src/apps/web_net.c $(SIN_RESOLVER) -o build/tests/test_scripts_enormes_850; then ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0 ./build/tests/test_scripts_enormes_850 2>/dev/null; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_scripts_enormes_850: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_850_SCRIPTS_ENORMES: 70 000 variables en una funcion sin coste cuadratico
	@echo "[prueba] test_duplicados_853"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_duplicados_853.c src/apps/juegoteca.c -o build/tests/test_duplicados_853 && ./build/tests/test_duplicados_853   # SOMA_853_DUPLICADOS: que ROM se queda
	@echo "[prueba] test_exporta_854"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_exporta_854.c src/apps/juegoteca.c -o build/tests/test_exporta_854 && ./build/tests/test_exporta_854   # SOMA_854_JUEGOTECA_EXPORTA: importar junta, no borra
	@echo "[prueba] test_web_mutation_147"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_mutation_147.c src/apps/web_js_*.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_css.c src/apps/web_net.c $(SIN_RESOLVER) -o build/tests/test_web_mutation_147; then ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0 ./build/tests/test_web_mutation_147 2>/dev/null; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_mutation_147: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_345_NAVEGADOR_REAL
	@echo "[prueba] test_web_maquetar_352"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_maquetar_352.c src/apps/web_js_*.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_css.c src/apps/web_net.c $(SIN_RESOLVER) -o build/tests/test_web_maquetar_352; then ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0 ./build/tests/test_web_maquetar_352 2>/dev/null; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_maquetar_352: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_352_MENOS_MAQUETAR
	@echo "[prueba] test_web_cache_353"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_cache_353.c src/apps/web_hcache.c src/apps/web_net.c $(SIN_RESOLVER) -o build/tests/test_web_cache_353; then ./build/tests/test_web_cache_353; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_cache_353: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_353_CACHE_HTTP
	@echo "[prueba] test_contactos_357"; $(HOST_CC) $(TEST_CFLAGS) -Isrc/apps tests/test_contactos_357.c src/apps/contactos_core.c -o build/tests/test_contactos_357 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_contactos_357   # SOMA_357_CONTACTOS
	python3 tests/test_contactos_manifiesto_357.py   # SOMA_357_CONTACTOS: manifiesto del LCM y contactos.c con agenda.c
	@echo "[prueba] test_hoja_358"; $(HOST_CC) $(TEST_CFLAGS) -Isrc/apps -Isrc/core tests/test_hoja_358.c src/apps/hoja_core.c src/apps/web_f64.c -o build/tests/test_hoja_358 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_hoja_358   # SOMA_358_HOJA
	HOST_CC="$(HOST_CC)" python3 tests/test_hoja_fmt_358.py   # SOMA_358_HOJA: XLSX/ODS/CSV, ida y vuelta con LibreOffice y openpyxl
	@echo "[prueba] test_hoja_359"; $(HOST_CC) $(TEST_CFLAGS) -Isrc/apps -Isrc/core tests/test_hoja_359.c src/apps/hoja_core.c src/apps/web_f64.c -o build/tests/test_hoja_359 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_hoja_359   # SOMA_359_HOJA_VENTANA: deshacer
	@echo "[prueba] test_hoja_360"; $(HOST_CC) $(TEST_CFLAGS) -Isrc/apps -Isrc/core tests/test_hoja_360.c src/apps/hoja_core.c src/apps/hoja_graf.c src/apps/web_f64.c -o build/tests/test_hoja_360 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_hoja_360   # SOMA_360_HOJA_GRAFICOS
	@echo "[prueba] test_hoja_ia_360"; $(HOST_CC) $(TEST_CFLAGS) -Wno-unused-const-variable -DWEB_HOST_TEST -Isrc/apps tests/test_hoja_ia_360.c src/apps/hoja_ia.c -o build/tests/test_hoja_ia_360 && ./build/tests/test_hoja_ia_360
	@echo "[prueba] test_correo_adj_360"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/apps -Isrc/agent tests/test_correo_adj_360.c src/apps/correo_core.c src/agent/agent_ruta.c -o build/tests/test_correo_adj_360 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_correo_adj_360
	HOST_CC="$(HOST_CC)" python3 tests/test_hoja_graf_360.py   # SOMA_360_HOJA_GRAFICOS: graficos en XLSX (openpyxl y LibreOffice si estan)
	@echo "[prueba] test_noticias_432"; $(HOST_CC) $(TEST_CFLAGS) -Isrc/apps tests/test_noticias_432.c src/apps/noticias_rss.c -o build/tests/test_noticias_432 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_noticias_432   # SOMA_432_NOTICIAS_ENLACE
	@echo "[prueba] test_noticias_433"; $(HOST_CC) $(TEST_CFLAGS) -Isrc/apps -Isrc/agent tests/test_noticias_433.c src/apps/noticias_rss.c src/agent/agent_ruta.c -o build/tests/test_noticias_433 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_noticias_433   # SOMA_433_NOTICIAS_IA
	python3 -m tools.lcm_ordenes.manifiestos validar   # SOMA_433_NOTICIAS_IA: lcm/manifiestos/noticias.json
	@echo "[prueba] test_apagado_434"; $(HOST_CC) $(TEST_CFLAGS) -Isrc/core tests/test_apagado_434.c src/core/acpi_s5.c src/core/hid_proto.c -o build/tests/test_apagado_434 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_apagado_434   # SOMA_434: apagado S5 y rueda USB
	@echo "[prueba] test_ipp_600"; $(HOST_CC) $(TEST_CFLAGS) -O1 -D_GNU_SOURCE -Isrc/net -Isrc/apps tests/test_ipp_600.c src/net/ipp.c src/apps/pwg.c -o build/tests/test_ipp_600 && ./build/tests/test_ipp_600   # SOMA_600_IMPRESION
	@echo "[prueba] test_obs_nucleo"; $(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_obs_nucleo.c src/apps/obs_nucleo.c -lm -o build/tests/test_obs_nucleo && ./build/tests/test_obs_nucleo   # SOMA_1062_OBS_NUCLEO: el nucleo de calculo del Observatorio
	@echo "[prueba] test_obs_meta"; $(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_obs_meta.c -o build/tests/test_obs_meta && ./build/tests/test_obs_meta   # SOMA_1068_OBS_METADATOS: lo que un emisor dice de si mismo
	@echo "[prueba] test_obs_pos"; $(HOST_CC) $(TEST_CFLAGS) -O2 tests/test_obs_pos.c src/apps/obs_pos.c src/apps/obs_nucleo.c -lm -o build/tests/test_obs_pos && ./build/tests/test_obs_pos   # SOMA_1069_OBS_POSICION: donde esta el equipo: casas simuladas y si el margen dicho se cumple
	@echo "[prueba] test_obs_hab"; $(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_obs_hab.c -lm -o build/tests/test_obs_hab && ./build/tests/test_obs_hab   # SOMA_1071_OBS_PLANO: el plano de habitaciones: areas, dentro y fuera, guardar y leer
	@echo "[prueba] test_obs_act"; $(HOST_CC) $(TEST_CFLAGS) -O2 tests/test_obs_act.c -lm -o build/tests/test_obs_act && ./build/tests/test_obs_act   # SOMA_1072_OBS_MOVIMIENTO: por donde se mueve algo con el equipo quieto: casas simuladas, avisos en falso y aciertos
	@echo "[prueba] test_obs_mira"; $(HOST_CC) $(TEST_CFLAGS) -O2 tests/test_obs_mira.c -lm -o build/tests/test_obs_mira && ./build/tests/test_obs_mira   # SOMA_1073_OBS_MEDIR: medir una habitacion con la camara y unos pasos: salas dibujadas, la camara como brujula y a cuanto quedan las esquinas
	@echo "[prueba] test_obs_graba"; $(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_obs_graba.c -lm -o build/tests/test_obs_graba && ./build/tests/test_obs_graba   # SOMA_1076_OBS_GRABADORA: la grabacion de lo que se oye: cada linea ida y vuelta, y reproducirla da lo mismo
	@echo "[prueba] test_obs_gui"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -DWEB_HOST_TEST -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_obs_gui.c src/apps/obs_nucleo.c src/apps/obs_pos.c src/apps/obs_radar.c src/net/red_proto.c src/core/wpa.c src/core/crypto.c src/core/png_enc.c src/ui/textfield.c tests/layhost/fbhost.c src/apps/web_font.c src/ui/soma_fonts.c -lm -o build/tests/test_obs_gui; then ASAN_OPTIONS=$(ASAN_FUGAS) ./build/tests/test_obs_gui; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_obs_gui: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)): SE OMITE"; fi   # SOMA_1065_OBS_APP: el servicio y la ventana del Observatorio, con radios de mentira
	@echo "[prueba] test_red_437"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/net tests/test_red_437.c src/net/red_proto.c -o build/tests/test_red_437 && ./build/tests/test_red_437   # SOMA_437_RED
	@echo "[prueba] test_red_450"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Wno-unused-parameter -Isrc/net tests/test_red_450.c src/apps/red.c src/net/red_proto.c -o build/tests/test_red_450 && ./build/tests/test_red_450   # SOMA_450_RED_SIN_FRENAR: el cerrojo de los clientes de red, solo lo justo
	@echo "[prueba] test_lzma_453"; python3 tests/lzma_vectores_453.py build/tests/lzma_453.bin && $(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_lzma_453.c src/apps/lzma_dec.c -o build/tests/test_lzma_453 && ./build/tests/test_lzma_453 build/tests/lzma_453.bin   # SOMA_453_SRCFS_LZMA: el descompresor LZMA frente al de xz, y con datos rotos
	@echo "[prueba] test_partitura_451"; $(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_partitura_451.c src/apps/partitura.c -o build/tests/test_partitura_451 && ./build/tests/test_partitura_451   # SOMA_451_PARTITURAS: el modelo (escribir, compases, repeticiones, MIDI, MusicXML, grabar)
	@echo "[prueba] test_partitura_abc_463"; $(HOST_CC) $(TEST_CFLAGS) -O1 -DWEB_HOST_TEST tests/test_partitura_abc_463.c src/apps/partitura.c src/apps/partitura_abc.c src/apps/partitura_ia.c src/agent/agent_ruta.c -o build/tests/test_partitura_abc_463 && ./build/tests/test_partitura_abc_463   # SOMA_463_PARTITURA_IA: ABC (leer lo que escribe un modelo, escribirla), la IA que compone y la ruta del orbe
	@echo "[prueba] test_sinte_451"; $(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_sinte_451.c src/apps/sinte.c -o build/tests/test_sinte_451 && ./build/tests/test_sinte_451   # SOMA_451_PARTITURAS: el sintetizador (afinacion, envolventes, bateria, mezcla)
	@echo "[prueba] test_partitura_gui_451"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -DWEB_HOST_TEST -Itests/stubs_textos -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_partitura_gui_451.c tests/stubs_selector.c tests/stubs_fb_nada.c src/apps/partitura.c src/apps/partitura_abc.c src/apps/partitura_ia.c src/apps/partitura_glifos.c src/apps/sinte.c src/core/png_enc.c src/ui/textfield.c tests/layhost/fbhost.c src/apps/web_font.c src/ui/soma_fonts.c -lm -lpthread -o build/tests/test_partitura_gui_451; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_partitura_gui_451; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_partitura_gui_451: no compila en este equipo: SE OMITE"; fi   # SOMA_451_PARTITURAS: la ventana pintada, el teclado, el raton, archivos, reproducir y grabar
	@echo "[prueba] test_wiki_438"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/apps tests/test_wiki_438.c src/apps/zim.c src/apps/zstd_dec.c src/apps/wiki_md.c -o build/tests/test_wiki_438 && ./build/tests/test_wiki_438   # SOMA_438_WIKIPEDIA
	@echo "[prueba] test_web_js_187"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_js_187.c src/apps/web_js_*.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_css.c src/apps/web_net.c $(SIN_RESOLVER) -o build/tests/test_web_js_187; then ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=1 ./build/tests/test_web_js_187 2>/dev/null; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_js_187: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_web_js_187a"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_js_187a.c src/apps/web_js_*.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_css.c src/apps/web_net.c $(SIN_RESOLVER) -o build/tests/test_web_js_187a; then ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=1 ./build/tests/test_web_js_187a 2>/dev/null; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_js_187a: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_web_js_188"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_web_js_188.c src/apps/web_js_*.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_css.c src/apps/web_net.c $(SIN_RESOLVER) -o build/tests/test_web_js_188; then JSCO_OFF=1 ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=1 ./build/tests/test_web_js_188 2>/dev/null; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_web_js_188: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_font_184"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -DSOMA_FONT_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_font_184.c tests/stubs_fb_nada.c src/ui/gui_font.c src/apps/web_font.c src/ui/soma_fonts.c -o build/tests/test_font_184; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_font_184; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_font_184: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_fuentes_517"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -DSOMA_FONT_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_fuentes_517.c tests/stubs_fb_nada.c src/ui/gui_font.c src/apps/web_font.c src/ui/soma_fonts.c -o build/tests/test_fuentes_517; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_fuentes_517; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_fuentes_517: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_517_FUENTES
	@echo "[prueba] test_letra_520"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -DSOMA_FONT_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_letra_520.c tests/stubs_fb_nada.c src/ui/gui_font.c src/apps/web_font.c src/ui/soma_fonts.c -o build/tests/test_letra_520; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_letra_520; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_letra_520: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_520_LETRA
	@echo "[prueba] test_doc_fuentes_517"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_doc_fuentes_517.c src/apps/doc_core.c src/apps/doc_fmt.c src/apps/doc_fmt_lee.c src/apps/hoja_zip.c src/apps/hoja_zip_lee.c src/apps/web_f64.c src/apps/web_inflate.c src/core/png_enc.c -o build/tests/test_doc_fuentes_517; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_doc_fuentes_517; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_doc_fuentes_517: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_517_FUENTES
	@echo "[prueba] test_comentarios_934"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_comentarios_934.c src/apps/doc_core.c src/apps/doc_fmt.c src/apps/doc_fmt_lee.c src/apps/hoja_zip.c src/apps/hoja_zip_lee.c src/apps/web_f64.c src/apps/web_inflate.c src/core/png_enc.c -o build/tests/test_comentarios_934; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_comentarios_934; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_comentarios_934: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_934_COMENTARIOS: comentarios del Procesador de textos (modelo, SOMA-DOC 9 y Word)
	@echo "[prueba] test_odt_comentarios_935"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_odt_comentarios_935.c src/apps/doc_core.c src/apps/doc_fmt.c src/apps/doc_fmt_lee.c src/apps/hoja_zip.c src/apps/hoja_zip_lee.c src/apps/web_f64.c src/apps/web_inflate.c src/core/png_enc.c -o build/tests/test_odt_comentarios_935; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_odt_comentarios_935; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_odt_comentarios_935: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_935_ODT_COMENTARIOS: los comentarios en ODT (LibreOffice)
	@echo "[prueba] test_cambios_1060"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_cambios_1060.c src/apps/doc_core.c -o build/tests/test_cambios_1060; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_cambios_1060; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_cambios_1060: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_1060_CAMBIOS: el control de cambios en el nucleo
	@echo "[prueba] test_doc_fmt_1060"; HOST_CC="$(HOST_CC)" python3 tests/test_doc_fmt_1060.py   # SOMA_1060_CAMBIOS: los cambios marcados en DOCX y ODT, y con LibreOffice
	@echo "[prueba] test_docgui_1060"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -D_GNU_SOURCE -DWEB_HOST_TEST -Itests/stubs_textos -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_docgui_1060.c tests/stubs_selector.c tests/stubs_fb_nada.c src/apps/doc.c src/apps/doc_core.c src/apps/doc_fmt.c src/apps/doc_fmt_lee.c src/apps/hoja_zip.c src/apps/hoja_zip_lee.c src/apps/web_f64.c src/apps/web_inflate.c src/core/png_enc.c src/core/pdfw.c src/ui/textfield.c tests/layhost/fbhost.c tests/stubs_textos/wimg_host.c src/apps/web_font.c src/ui/soma_fonts.c src/apps/ortografia.c tests/stubs_textos/ort_host.c tests/stubs_textos/layout_host.c -lm -o build/tests/test_docgui_1060; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_docgui_1060; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_docgui_1060: no compila en este equipo: SE OMITE"; fi   # SOMA_1060_CAMBIOS: y en la ventana
	@echo "[prueba] test_compara_1061"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_compara_1061.c src/apps/doc_core.c -o build/tests/test_compara_1061; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_compara_1061; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_compara_1061: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_1061_COMPARA: de una version a otra, cambiando solo lo que cambia
	@echo "[prueba] test_docgui_1061"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -D_GNU_SOURCE -DWEB_HOST_TEST -Itests/stubs_textos -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_docgui_1061.c tests/stubs_selector.c tests/stubs_fb_nada.c src/apps/doc.c src/apps/doc_core.c src/apps/doc_fmt.c src/apps/doc_fmt_lee.c src/apps/hoja_zip.c src/apps/hoja_zip_lee.c src/apps/web_f64.c src/apps/web_inflate.c src/core/png_enc.c src/core/pdfw.c src/ui/textfield.c tests/layhost/fbhost.c tests/stubs_textos/wimg_host.c src/apps/web_font.c src/ui/soma_fonts.c src/apps/ortografia.c tests/stubs_textos/ort_host.c tests/stubs_textos/layout_host.c -lm -o build/tests/test_docgui_1061; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_docgui_1061; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_docgui_1061: no compila en este equipo: SE OMITE"; fi   # SOMA_1061_COMPARA: comparar y revisar lo de la IA en la ventana
	@echo "[prueba] test_cc_atomica_936"; HOST_CC="$(HOST_CC)" python3 tests/test_cc_atomica_936.py   # SOMA_936_CACHE_ATOMICA: la cache de compilacion no guarda ni sirve un ejecutable vacio
	@echo "[prueba] test_ci_rapida_939"; python3 tests/test_ci_rapida_939.py   # SOMA_939_CI_RAPIDA: GitHub pasa las pruebas en paralelo y dice que falla
	@echo "[prueba] test_kpti_940"; $(HOST_CC) $(TEST_CFLAGS) -DVMM_HOST_TEST tests/test_kpti_940.c tests/stubs_common.c src/arch/x86_64/vmm.c -o build/tests/test_kpti_940 && ./build/tests/test_kpti_940 && python3 tests/test_kpti_940.py   # SOMA_940_KPTI: el par de PML4 de cada proceso y los caminos de entrada y salida del nucleo
	python3 tests/test_picos_barra_944.py   # SOMA_944_PICOS_BARRA: las curvas de fuera de la barra tambien con la barra guardada
	@echo "[prueba] test_docks_suaves_945"; $(HOST_CC) $(TEST_CFLAGS) tests/test_docks_suaves_945.c -o build/tests/test_docks_suaves_945 && ./build/tests/test_docks_suaves_945 && python3 tests/test_docks_suaves_945.py   # SOMA_945_DOCKS_SUAVES: la barra y el dock salen sin saltos y cuando se les llama
	@echo "[prueba] test_montaje_agil_949"; HOST_CC="$(HOST_CC)" python3 tests/test_montaje_agil_949.py || exit 1
	@echo "[prueba] test_montaje_arrastra_950"; $(HOST_CC) $(TEST_CFLAGS) -DSOMA_HOST_TEST tests/test_montaje_arrastra_950.c src/apps/montaje_core.c -o build/tests/test_montaje_arrastra_950 -lm && ./build/tests/test_montaje_arrastra_950 && HOST_CC="$(HOST_CC)" python3 tests/test_montaje_arrastra_950.py
	@echo "[prueba] test_uso_diario_951"; HOST_CC="$(HOST_CC)" python3 tests/test_uso_diario_951.py
	python3 tests/test_tildes_952.py   # SOMA_952_TILDES: lo que se dibuja en las ventanas, con sus tildes
	@echo "[prueba] test_salvo_953"; $(HOST_CC) $(TEST_CFLAGS) tests/test_salvo_953.c -o build/tests/test_salvo_953 && ./build/tests/test_salvo_953   # SOMA_953_A_SALVO: el trabajo sin guardar, sin pisar nada
	@echo "[prueba] test_llave_954"; HOST_CC="$(HOST_CC)" python3 tests/test_llave_954.py
	python3 tests/test_soma_viva_955.py   # SOMA_955_SOMA_VIVA: usar SOMA desde fuera (raton, teclas, fotos)
	HOST_CC="$(HOST_CC)" VECES=10 python3 tests/test_cifrado_1104.py   # SOMA_1104_CIFRADO_RAPIDO: X25519, RSA y curvas contra OpenSSL
	HOST_CC="$(HOST_CC)" python3 tests/test_tls12_1018.py   # SOMA_1018_TLS12: TLS 1.2 contra openssl s_server y un intermediario que toca el saludo
	HOST_CC="$(HOST_CC)" python3 tests/test_regex_1342.py   # SOMA_1342_DETRAS: expresiones regulares que miran hacia atras: al azar, contra Node si lo hay
	python3 tests/test_motor_web_959.py   # SOMA_959_BANCO: el motor web entero abre las paginas de tests/web, que se comprueban solas
	python3 tests/test_comprueba_cambios_946.py   # SOMA_946_COMPRUEBA_CAMBIOS: make comprueba elige las pruebas que un cambio puede romper
	@# SOMA_947_VENTANA_RECORTADA: lo que pinta una aplicacion no sale de su ventana. SOMA_957_MAC_947: compila fb.c de verdad, que en ARM (el Mac) toma la rama de la Raspberry: alli se omite
	@if [ "$(HOST_MACHINE)" = x86_64 ] || [ "$(HOST_MACHINE)" = amd64 ]; then echo "[prueba] test_ventana_recortada_947"; $(HOST_CC) $(TEST_CFLAGS) -DSOMA_WEBSVC tests/test_ventana_recortada_947.c -o build/tests/test_ventana_recortada_947 && ./build/tests/test_ventana_recortada_947; else echo "test_ventana_recortada_947: SE OMITE (fb.c de verdad: solo en x86_64)"; fi
	@if [ "$(HOST_MACHINE)" = x86_64 ] || [ "$(HOST_MACHINE)" = amd64 ]; then echo "[prueba] test_fb_simd_1635"; $(HOST_CC) $(TEST_CFLAGS) -DSOMA_WEBSVC tests/test_fb_simd_1635.c src/arch/x86_64/fb_simd.c -o build/tests/test_fb_simd_1635 && ./build/tests/test_fb_simd_1635; else echo "test_fb_simd_1635: SE OMITE (fb.c de verdad: solo en x86_64)"; fi   # SOMA_1635_DIBUJO_SIMD
	@if [ "$(HOST_MACHINE)" = x86_64 ] || [ "$(HOST_MACHINE)" = amd64 ]; then echo "[prueba] test_capas_1636"; $(HOST_CC) $(TEST_CFLAGS) -DSOMA_WEBSVC tests/test_capas_1636.c src/arch/x86_64/fb_simd.c -o build/tests/test_capas_1636 && ./build/tests/test_capas_1636; else echo "test_capas_1636: SE OMITE (fb.c de verdad: solo en x86_64)"; fi   # SOMA_1636_CAPAS_JUSTAS
	@if [ "$(HOST_MACHINE)" = x86_64 ] && [ "$(SOMA_HOST_OS)" = Linux ]; then echo "[prueba] test_bloques_grandes_1637"; $(HOST_CC) $(TEST_CFLAGS) tests/test_bloques_grandes_1637.c src/arch/x86_64/mem_grande.c -o build/tests/test_bloques_grandes_1637 && ./build/tests/test_bloques_grandes_1637; else echo "test_bloques_grandes_1637: SE OMITE (memfd y direcciones altas: solo en Linux x86_64)"; fi   # SOMA_1637_BLOQUES_GRANDES
	@echo "[prueba] test_fotos_simd_1638"; F="-std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 tests/test_fotos_simd_1638.c src/apps/web_img.c src/apps/bmp_dec.c src/apps/web_jpeg.c src/apps/web_inflate.c src/core/jpeg.c"; $(HOST_CC) $$F -lm -o build/tests/test_fotos_simd_1638 && $(HOST_CC) $$F -DWJ_SIN_SIMD -DWZ_SIN_RAPIDO -lm -o build/tests/test_fotos_lento_1638 && python3 tests/test_fotos_simd_1638.py build/tests/test_fotos_simd_1638 build/tests/test_fotos_lento_1638   # SOMA_1638_FOTOS_SIMD
	@echo "[prueba] test_ahorro_pci_1642"; $(HOST_CC) $(TEST_CFLAGS) -DPCI_PRUEBA tests/test_ahorro_pci_1642.c src/arch/x86_64/pci.c -o build/tests/test_ahorro_pci_1642 && ./build/tests/test_ahorro_pci_1642   # SOMA_1642_AHORRO_A_PRUEBA
	@if [ "$(HOST_MACHINE)" = x86_64 ] || [ "$(HOST_MACHINE)" = amd64 ]; then echo "[prueba] test_cifra_simd_1639"; $(HOST_CC) $(TEST_CFLAGS) tests/test_cifra_simd_1639.c src/core/wgcrypto.c src/core/ext4.c src/arch/x86_64/cifra_simd.c -o build/tests/test_cifra_simd_1639 && ./build/tests/test_cifra_simd_1639; else echo "test_cifra_simd_1639: SE OMITE (solo en x86_64)"; fi   # SOMA_1639_CIFRADO_AGIL
	@echo "[prueba] test_irq_espera_1640"; $(HOST_CC) $(TEST_CFLAGS) tests/test_irq_espera_1640.c -o build/tests/test_irq_espera_1640 && ./build/tests/test_irq_espera_1640   # SOMA_1640_USB_AVISA
	@echo "[prueba] test_pixeles_1300"; $(HOST_CC) $(TEST_CFLAGS) tests/test_pixeles_1300.c -o build/tests/test_pixeles_1300 && ./build/tests/test_pixeles_1300   # SOMA_1300_PIXELES
	@echo "[prueba] test_parones_1302"; $(HOST_CC) $(TEST_CFLAGS) tests/test_parones_1302.c -o build/tests/test_parones_1302 && ./build/tests/test_parones_1302   # SOMA_1302_PARONES
	@if [ "$(HOST_MACHINE)" = x86_64 ] || [ "$(HOST_MACHINE)" = amd64 ]; then echo "[prueba] test_mezcla_1114"; $(HOST_CC) $(TEST_CFLAGS) -DSOMA_WEBSVC tests/test_mezcla_1114.c -o build/tests/test_mezcla_1114 && ./build/tests/test_mezcla_1114; else echo "test_mezcla_1114: SE OMITE (fb.c de verdad: solo en x86_64)"; fi
	@if [ "$(HOST_MACHINE)" = x86_64 ] || [ "$(HOST_MACHINE)" = amd64 ]; then echo "[prueba] test_escala_1254"; $(HOST_CC) $(TEST_CFLAGS) -DSOMA_WEBSVC tests/test_escala_1254.c -o build/tests/test_escala_1254 && ./build/tests/test_escala_1254; else echo "test_escala_1254: SE OMITE (fb.c de verdad: solo en x86_64)"; fi
	@echo "[prueba] test_github_verde_937"; python3 tests/test_github_verde_937.py   # SOMA_937_GITHUB_VERDE: gcc 15 en las pruebas (pruebas_sintaxis), 7z con clave ASCII, 916 dice por que falla
	@echo "[prueba] test_brcm"; if $(HOST_CC) $(TEST_CFLAGS) tests/test_brcm.c src/core/brcm_proto.c src/net/dhcp_proto.c -o build/tests/test_brcm; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_brcm; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_brcm: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_png"; if $(HOST_CC) $(TEST_CFLAGS) tests/test_png.c src/core/png_enc.c -o build/tests/test_png; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_png; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_png: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	python3 tests/check_png.py build/tests
	@echo "[prueba] test_tex"; if $(HOST_CC) $(TEST_CFLAGS) tests/test_tex.c src/apps/tex.c -o build/tests/test_tex; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_tex; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_tex: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_tex_458"; $(HOST_CC) $(TEST_CFLAGS) -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_tex_458.c src/apps/tex.c src/apps/doc_core.c src/apps/doc_fmt.c src/apps/hoja_zip.c src/apps/web_f64.c src/core/png_enc.c -o build/tests/test_tex_458 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_tex_458   # SOMA_458_CONVIERTE: el LaTeX del procesador, entero en el motor del maquetador (\sout, [HTML], caracteres especiales)
	@echo "[prueba] test_docgen_248"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/agent -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_docgen_248.c tests/layhost/fbhost.c src/apps/docgen.c src/agent/docagent.c src/core/pdfw.c src/core/png_enc.c src/apps/tex.c src/apps/web_layout.c src/apps/web_css.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_font.c src/ui/soma_fonts.c src/apps/web_img.c src/apps/bmp_dec.c src/apps/web_jpeg.c src/apps/web_inflate.c src/core/jpeg.c -lm -o build/tests/test_docgen_248; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_docgen_248; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_docgen_248: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	$(HOST_CC) -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 tests/test_pdf.c src/apps/pdf.c src/apps/web_inflate.c src/apps/web_img.c src/apps/bmp_dec.c src/apps/web_jpeg.c src/core/jpeg.c -o build/tests/test_pdf
	python3 tests/pdf_seeds.py build/tests/pdf
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_pdf --check build/tests/pdf/clasico.pdf build/tests/pdf/xrefstm.pdf
	@echo "[prueba] test_dma_pool"; if $(HOST_CC) $(TEST_CFLAGS) tests/test_dma_pool.c src/core/dma_pool.c -o build/tests/test_dma_pool; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_dma_pool; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_dma_pool: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@mkdir -p build/tests/fat
	python3 tools/mkfat.py build/tests/fat
	@echo "[prueba] test_fat"; if $(HOST_CC) $(TEST_CFLAGS) tests/test_fat.c src/core/fat.c -o build/tests/test_fat; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_fat build/tests/fat 800; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_fat: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	python3 tests/mk_informe_228.py build/tests/informe_228.img
	@echo "[prueba] test_arranque_228"; if $(HOST_CC) $(TEST_CFLAGS) tests/test_arranque_228.c src/core/fat.c -o build/tests/test_arranque_228; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_arranque_228 build/tests/informe_228.img; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_arranque_228: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_guardado_238"; if $(HOST_CC) $(TEST_CFLAGS) tests/test_guardado_238.c src/core/fat.c -o build/tests/test_guardado_238; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_guardado_238 build/tests/informe_228.img; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_guardado_238: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_texto_229"; if $(HOST_CC) $(TEST_CFLAGS) tests/test_texto_229.c -o build/tests/test_texto_229; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_texto_229 200000; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_texto_229: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_iconos_240"; if $(HOST_CC) $(TEST_CFLAGS) tests/test_iconos_240.c tests/stubs_fb_nada.c src/ui/sysicon.c -o build/tests/test_iconos_240; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_iconos_240; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_iconos_240: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_voz_241"; if $(HOST_CXX) -std=gnu++17 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ithird_party/whisper/src tests/test_voz_241.cpp -o build/tests/test_voz_241; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_voz_241; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_voz_241: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_voz_245"; if $(HOST_CXX) -std=gnu++17 -Wall -Wextra -Werror -g -fsanitize=address,undefined tests/test_voz_245.cpp -o build/tests/test_voz_245; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_voz_245; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_voz_245: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_banco_dictado_1644"; python3 tests/test_banco_dictado_1644.py   # SOMA_1644_BANCO_DICTADO
	@echo "[prueba] test_voz_q51_1645"; if [ "$(HOST_MACHINE)" = x86_64 ] || [ "$(HOST_MACHINE)" = amd64 ]; then $(HOST_CC) -std=gnu11 -O2 -w -mavx2 -mfma -mf16c -mbmi2 -D_GNU_SOURCE -DGGML_USE_CPU -DGGML_AVX -DGGML_AVX2 -DGGML_F16C -DGGML_FMA -Ithird_party/whisper/ggml/include -Ithird_party/whisper/ggml/src -Ithird_party/whisper/ggml/src/ggml-cpu tests/test_voz_q51_1645.c third_party/whisper/ggml/src/ggml-cpu/arch/x86/quants.c -o build/tests/test_voz_q51_1645 -lm && ./build/tests/test_voz_q51_1645; else echo "== test_voz_q51_1645 ($(HOST_MACHINE)): SE OMITE"; fi   # SOMA_1645_RECONOCER_AGIL
	@echo "[prueba] test_voz_1646"; if $(HOST_CXX) -std=gnu++17 -O1 -Wall -Wextra -Werror -g -fsanitize=address,undefined tests/test_voz_1646.cpp -o build/tests/test_voz_1646; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_voz_1646; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_voz_1646: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_1646_DICTADO_FIEL
	@echo "[prueba] test_voz_vivo_1647"; if $(HOST_CXX) -std=gnu++17 -O2 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Wno-missing-field-initializers -Ithird_party/whisper/include -Ithird_party/whisper/ggml/include -Isrc/user/voz tests/test_voz_vivo_1647.cpp -o build/tests/test_voz_vivo_1647; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_voz_vivo_1647; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_voz_vivo_1647: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_1647_DICTADO_ADELANTADO
	@echo "[prueba] test_tts_250"; if $(HOST_CC) -std=gnu11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Isrc/core tests/test_tts_250.c -o build/tests/test_tts_250; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_tts_250; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_tts_250: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_habla_247"; if $(HOST_CXX) -std=gnu++17 -Wall -Wextra -Werror -g -fsanitize=address,undefined tests/test_habla_247.cpp -o build/tests/test_habla_247; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_habla_247; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_habla_247: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	./build/tests/test_sched
	./build/tests/test_panic
	./build/tests/test_mutex
	./build/tests/test_uaccess
	./build/tests/test_pic_irq
	./build/tests/test_agent_policy
	./build/tests/test_acceso_363
	$(HOST_CC) $(TEST_CFLAGS) -Isrc/agent tests/test_llm_vivo_364.c src/agent/llm_vivo.c -o build/tests/test_llm_vivo_364   # SOMA_364_CHAT_VIVO
	./build/tests/test_llm_vivo_364
	$(HOST_CC) $(TEST_CFLAGS) -Isrc/apps tests/test_coder_visual_365.c src/apps/coder_visual.c -o build/tests/test_coder_visual_365   # SOMA_365_CODER_VISUAL
	./build/tests/test_coder_visual_365
	$(HOST_CC) $(TEST_CFLAGS) -Isrc/apps tests/test_agenda_ia_366.c src/apps/agenda_ia.c src/apps/contactos_core.c src/apps/agenda_core.c -o build/tests/test_agenda_ia_366   # SOMA_366_AGENDA_IA
	./build/tests/test_agenda_ia_366
	$(HOST_CC) $(TEST_CFLAGS) -Isrc/apps tests/test_noticias_orbe_367.c src/apps/noticias_rss.c -o build/tests/test_noticias_orbe_367   # SOMA_367_NOTICIAS_ORBE
	./build/tests/test_noticias_orbe_367
	@echo "[prueba] test_doc_368"; $(HOST_CC) $(TEST_CFLAGS) -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_doc_368.c src/apps/doc_core.c src/apps/doc_ia.c -o build/tests/test_doc_368 && ./build/tests/test_doc_368   # SOMA_368_DOCUMENTOS: nucleo del procesador de textos
	HOST_CC="$(HOST_CC)" python3 tests/test_doc_fmt_368.py   # SOMA_368_DOCUMENTOS: DOCX/ODT/Markdown, ida y vuelta con LibreOffice y python-docx, fuzz
	@echo "[prueba] test_textos_368"; $(HOST_CC) -Itests/stubs_textos $(TEST_CFLAGS) -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_textos_368.c src/apps/doc.c src/apps/doc_core.c src/apps/doc_fmt.c src/apps/doc_fmt_lee.c src/apps/hoja_zip.c src/apps/hoja_zip_lee.c src/apps/web_f64.c src/apps/web_inflate.c src/core/png_enc.c -o build/tests/test_textos_368 && ./build/tests/test_textos_368   # SOMA_368_DOCUMENTOS: la orden `textos`
	@echo "[prueba] test_doc_nombres_483"; $(HOST_CC) -Itests/stubs_textos $(TEST_CFLAGS) -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_doc_nombres_483.c src/apps/doc.c src/apps/doc_core.c src/apps/doc_fmt.c src/apps/doc_fmt_lee.c src/apps/hoja_zip.c src/apps/hoja_zip_lee.c src/apps/web_f64.c src/apps/web_inflate.c src/core/png_enc.c -o build/tests/test_doc_nombres_483 && ./build/tests/test_doc_nombres_483   # SOMA_483_HZ_DATOS: un documento nuevo nunca pisa otro
	@echo "[prueba] test_doc_431"; $(HOST_CC) $(TEST_CFLAGS) -DWEB_HOST_TEST -DDC_MAXATR=100u -Isrc/apps -Isrc/core tests/test_doc_431.c src/apps/doc_core.c -o build/tests/test_doc_431 && ./build/tests/test_doc_431   # SOMA_431_FORMATO: tabla de atributos, campos en tramos mezclados, marca de parrafo, SOMA-DOC 2, compactacion
	@echo "[prueba] test_doc_fmt_431"; HOST_CC="$(HOST_CC)" python3 tests/test_doc_fmt_431.py   # SOMA_431_FORMATO: fuente, tamano, color, resaltado y sup/sub en ODT y DOCX (LibreOffice, python-docx), fuzz
	@echo "[prueba] test_doc_439"; $(HOST_CC) $(TEST_CFLAGS) -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_doc_439.c src/apps/doc_core.c -o build/tests/test_doc_439 && ./build/tests/test_doc_439   # SOMA_439_PARRAFO: formato de parrafo en el nucleo, SOMA-DOC 3
	@echo "[prueba] test_doc_fmt_439"; HOST_CC="$(HOST_CC)" python3 tests/test_doc_fmt_439.py   # SOMA_439_PARRAFO: sangrias, espaciado, interlineado, saltos y tabulaciones en ODT y DOCX (LibreOffice, python-docx), fuzz
	@echo "[prueba] test_doc_440"; $(HOST_CC) $(TEST_CFLAGS) -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_doc_440.c src/apps/doc_core.c -o build/tests/test_doc_440 && ./build/tests/test_doc_440   # SOMA_440_PAGINA: la pagina, el encabezado y el pie en el nucleo, SOMA-DOC 4
	@echo "[prueba] test_doc_fmt_440"; HOST_CC="$(HOST_CC)" python3 tests/test_doc_fmt_440.py   # SOMA_440_PAGINA: tamano, margenes, encabezados, pies y campos en ODT y DOCX (LibreOffice, python-docx, el PDF de LibreOffice), fuzz
	@echo "[prueba] test_doc_444"; $(HOST_CC) $(TEST_CFLAGS) -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_doc_444.c src/apps/doc_core.c -o build/tests/test_doc_444 && ./build/tests/test_doc_444   # SOMA_444_TABLAS: las tablas en el nucleo (insertar, filas, columnas, anchos, bordes, sombreado, borrar sin juntar celdas, pegar, SOMA-DOC 5, Markdown)
	@echo "[prueba] test_doc_fmt_444"; HOST_CC="$(HOST_CC)" python3 tests/test_doc_fmt_444.py   # SOMA_444_TABLAS: las tablas en ODT, DOCX y Markdown (LibreOffice, python-docx, Word con celdas combinadas y anidadas), fuzz
	@echo "[prueba] test_doc_445"; $(HOST_CC) $(TEST_CFLAGS) -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_doc_445.c src/apps/doc_core.c -o build/tests/test_doc_445 && ./build/tests/test_doc_445   # SOMA_445_IMAGENES: las imagenes en el nucleo (cabeceras, insertar, tamano, copiar, pegar, limpiar, SOMA-DOC 6, Markdown), fuzz
	@echo "[prueba] test_doc_fmt_445"; HOST_CC="$(HOST_CC)" python3 tests/test_doc_fmt_445.py   # SOMA_445_IMAGENES: las imagenes en ODT, DOCX y Markdown (LibreOffice y su PDF, python-docx, Word con wp:anchor, VML y mc:AlternateContent), fuzz
	@echo "[prueba] test_doc_455"; $(HOST_CC) $(TEST_CFLAGS) -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_doc_455.c src/apps/doc_core.c -o build/tests/test_doc_455 && ./build/tests/test_doc_455   # SOMA_455_VINCULOS: los vinculos en el nucleo (direcciones, poner y quitar, copiar, SOMA-DOC 7, Markdown, fuzz)
	@echo "[prueba] test_doc_fmt_455"; HOST_CC="$(HOST_CC)" python3 tests/test_doc_fmt_455.py   # SOMA_455_VINCULOS: los vinculos en ODT, DOCX y Markdown (LibreOffice, python-docx, los campos HYPERLINK de Word), fuzz
	@echo "[prueba] test_doc_456"; $(HOST_CC) $(TEST_CFLAGS) -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_doc_456.c src/apps/doc_core.c -o build/tests/test_doc_456 && ./build/tests/test_doc_456   # SOMA_456_INDICE: el indice en el nucleo (marcas de los titulos, poner, rehacer, paginas, marcas de los archivos)
	@echo "[prueba] test_doc_459"; $(HOST_CC) $(TEST_CFLAGS) -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_doc_459.c src/apps/doc_core.c -o build/tests/test_doc_459 && ./build/tests/test_doc_459   # SOMA_459_NOTAS: las notas al pie en el nucleo (insertar, numerar, limpiar, copiar, pegar, SOMA-DOC 8, Markdown, basura)
	@echo "[prueba] test_doc_fmt_456"; HOST_CC="$(HOST_CC)" python3 tests/test_doc_fmt_456.py   # SOMA_456_INDICE: el indice en DOCX (campo TOC, estilos, marcas), ODT, Markdown, el de Word, LibreOffice
	@echo "[prueba] test_doc_fmt_458"; HOST_CC="$(HOST_CC)" python3 tests/test_doc_fmt_458.py   # SOMA_458_CONVIERTE: HTML y LaTeX (escribir y leer, ida y vuelta, pdflatex, un LaTeX y un HTML de verdad, trozos y basura)
	@echo "[prueba] test_doc_fmt_459"; HOST_CC="$(HOST_CC)" python3 tests/test_doc_fmt_459.py   # SOMA_459_NOTAS: las notas en DOCX, ODT, Markdown, HTML y LaTeX (ida y vuelta, el XML, LibreOffice, pandoc, pdflatex)
	@echo "[prueba] test_arc_460"; $(HOST_CC) $(TEST_CFLAGS) -Isrc/apps -Isrc/core tests/test_arc_460.c src/apps/arc_core.c src/apps/arc_inflate.c src/apps/arc_deflate.c src/core/crypto.c -o build/tests/test_arc_460 && ./build/tests/test_arc_460   # SOMA_460_COMPRESOR: deflate y su descompresor por trozos (ida y vuelta, estado estropeado, cortes), AES, CRC y fechas
	@echo "[prueba] test_arc_460.py"; HOST_CC="$(HOST_CC)" python3 tests/test_arc_460.py   # SOMA_460_COMPRESOR: ZIP/TAR/GZ/TAR.GZ de zip, tar, zipfile, tarfile, gzip y pyzipper (AES) y al reves; rutas peligrosas; datos danados con ASan
	@echo "[prueba] test_arc_461.py"; HOST_CC="$(HOST_CC)" python3 tests/test_arc_461.py   # SOMA_461_FORMATOS: 7z, xz, lzma, bzip2 y zstd (y sus TAR); los descompresores por trozos con el estado estropeado; datos danados con ASan
	@echo "[prueba] test_arc_462.py"; HOST_CC="$(HOST_CC)" python3 tests/test_arc_462.py   # SOMA_462_RAR: RAR 5 y RAR 2.9-4.x (LZ, PPMd, filtros, AES, BLAKE2sp, solidos) de muestras de rar 5.50 (y del rar del equipo si esta); estado estropeado; datos danados con ASan
	@echo "[prueba] test_e1000e_441"; if [ "$(HOST_MACHINE)" = x86_64 ] || [ "$(HOST_MACHINE)" = amd64 ]; then $(HOST_CC) $(TEST_CFLAGS) -Wno-unused-function -DPLATFORM_X86 -Isrc -Isrc/core -Isrc/drivers -Isrc/net -Isrc/arch/x86_64 -Isrc/ui -Isrc/fs tests/test_e1000e_441.c -o build/tests/test_e1000e_441 && ./build/tests/test_e1000e_441; else echo "== test_e1000e_441: solo en x86_64 (incluye el driver con su ensamblador): SE OMITE"; fi   # SOMA_441_I219: las I219 nuevas (Dell OptiPlex 5090: 8086:15F9) y un Ethernet Intel desconocido, con su numero (SOMA_467_GITHUB: en el Mac ARM de la CI no compila)
	@echo "[prueba] test_e1000e_442"; if [ "$(HOST_MACHINE)" = x86_64 ] || [ "$(HOST_MACHINE)" = amd64 ]; then $(HOST_CC) $(TEST_CFLAGS) -Wno-unused-function -DPLATFORM_X86 -Isrc -Isrc/core -Isrc/drivers -Isrc/net -Isrc/arch/x86_64 -Isrc/ui -Isrc/fs tests/test_e1000e_442.c -o build/tests/test_e1000e_442 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_e1000e_442; else echo "== test_e1000e_442: solo en x86_64 (incluye el driver con su ensamblador): SE OMITE"; fi   # SOMA_442_I219_TX: la transmision de las I219 arranca como en Linux (bits, errata, vaciar los anillos) (SOMA_467_GITHUB: en el Mac ARM de la CI no compila)
	@echo "[prueba] test_e1000e_443"; if [ "$(HOST_MACHINE)" = x86_64 ] || [ "$(HOST_MACHINE)" = amd64 ]; then $(HOST_CC) $(TEST_CFLAGS) -Wno-unused-function -DPLATFORM_X86 -Isrc -Isrc/core -Isrc/drivers -Isrc/net -Isrc/arch/x86_64 -Isrc/ui -Isrc/fs tests/test_e1000e_443.c -o build/tests/test_e1000e_443 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_e1000e_443; else echo "== test_e1000e_443: solo en x86_64 (incluye el driver con su ensamblador): SE OMITE"; fi   # SOMA_443_I219_RESCATE: lo que faltaba de Linux para transmitir y los dos rescates si no avanza (SOMA_467_GITHUB: en el Mac ARM de la CI no compila)
	@echo "[prueba] test_acpi_mapa_443"; $(HOST_CC) $(TEST_CFLAGS) tests/test_acpi_mapa_443.c -o build/tests/test_acpi_mapa_443 && ./build/tests/test_acpi_mapa_443   # SOMA_443_I219_RESCATE: el DSDT del Dell (MMIO a 256 GiB)
	@echo "[prueba] test_acpi_aparte_817"; $(HOST_CC) $(TEST_CFLAGS) tests/test_acpi_aparte_817.c -o build/tests/test_acpi_aparte_817 && ./build/tests/test_acpi_aparte_817   # SOMA_817_ACPI_APARTE: lo que no cabe en su sitio, aparte
	@echo "[prueba] test_web_hist_820"; $(HOST_CC) $(TEST_CFLAGS) tests/test_web_hist_820.c src/apps/web_hist.c -o build/tests/test_web_hist_820 && ./build/tests/test_web_hist_820   # SOMA_820_HISTORIAL: el historial del navegador
	@echo "[prueba] test_web_marc_821"; $(HOST_CC) $(TEST_CFLAGS) tests/test_web_marc_821.c src/apps/web_marc.c src/apps/web_hist.c -o build/tests/test_web_marc_821 && ./build/tests/test_web_marc_821   # SOMA_821_MARCADORES: los marcadores del navegador
	@echo "[prueba] test_web_claves_824"; $(HOST_CC) $(TEST_CFLAGS) tests/test_web_claves_824.c src/apps/web_claves.c -o build/tests/test_web_claves_824 && ./build/tests/test_web_claves_824   # SOMA_824_CLAVES: contrasenas del navegador
	@echo "[prueba] test_vt_370"; $(HOST_CC) $(TEST_CFLAGS) -Isrc/apps tests/test_vt_370.c src/apps/vt_core.c -o build/tests/test_vt_370 && ./build/tests/test_vt_370   # SOMA_370_SSH: el emulador de terminal
	HOST_CC="$(HOST_CC)" python3 tests/test_ssh_370.py   # SOMA_370_SSH: el cliente SSH contra OpenSSH de verdad (si hay sshd y se es root), Ed25519 contra OpenSSL y servidor falso
	@echo "[prueba] test_sshapp_370"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -DWEB_HOST_TEST -Itests/stubs_textos -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_sshapp_370.c tests/stubs_fb_nada.c src/apps/vt_core.c src/net/ssh_proto.c src/core/ed25519.c src/core/x509.c src/core/tlscrypto.c src/core/crypto.c src/core/png_enc.c src/ui/textfield.c tests/layhost/fbhost.c src/apps/web_font.c src/ui/soma_fonts.c -lm -o build/tests/test_sshapp_370; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_sshapp_370; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_sshapp_370: no compila en este equipo: SE OMITE"; fi   # SOMA_370_SSH: la aplicacion pintada de verdad
	HOST_CC="$(HOST_CC)" python3 tests/test_vpn_371.py   # SOMA_371_VPN: ChaCha20-Poly1305/BLAKE2s contra OpenSSL y hashlib, el .conf, la ruta, el transporte y contra wireguard-go de verdad (si hay y se es root)
	@echo "[prueba] test_vpnapp_371"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -DWEB_HOST_TEST -Itests/stubs_textos -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_vpnapp_371.c tests/stubs_selector.c tests/stubs_fb_nada.c src/net/wg_core.c src/core/wgcrypto.c src/core/tlscrypto.c src/core/crypto.c src/core/png_enc.c src/ui/textfield.c tests/layhost/fbhost.c src/apps/web_font.c src/ui/soma_fonts.c -lm -o build/tests/test_vpnapp_371; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_vpnapp_371; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_vpnapp_371: no compila en este equipo: SE OMITE"; fi   # SOMA_371_VPN: la aplicacion pintada de verdad
	@echo "[prueba] test_md_372"; $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -Itests -Isrc/apps -Isrc/core tests/test_md_372.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_md_372 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_md_372   # SOMA_372_MEGADRIVE: la consola: imagen igual a Genesis Plus GX, sonido, mandos, partidas, ROM al azar
	@echo "[prueba] test_md_718"; python3 tests/md_rom_718.py build/tests/md_prueba_718.md && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_md_718.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c -lm -o build/tests/test_md_718 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_md_718 build/tests/md_prueba_718.md   # SOMA_718_MD_FLUIDEZ: con mucho en pantalla, la 68000 libre, lo que cuesta la DMA y la imagen de 80 sprites
	HOST_CC="$(HOST_CC)" python3 tests/test_cpu_372.py   # SOMA_372_MEGADRIVE: 68000 y Z80 contra SingleStepTests (muestra incluida; SST_DIR=... para todas)
	@echo "[prueba] test_mdapp_372"; python3 tests/sms_rom_378.py build/tests/sms_prueba_378.sms; python3 tests/sg_rom_703.py build/tests/sg_prueba_703.sg; python3 tests/cv_rom_704.py build/tests/cv_prueba_704.col; python3 tests/cv_bios_704.py build/tests/cv_bios_704.rom; python3 tests/msx_rom_705.py build/tests/msx_prueba_705.rom; python3 tests/msx_bios_705.py build/tests/msx_bios_705.rom; python3 tests/pce_rom_706.py build/tests/pce_prueba_706.pce; python3 tests/gb_rom_707.py build/tests/gb_prueba_707.gb; python3 tests/a78_rom_708.py build/tests/a78_prueba_708.a78; python3 tests/ws_rom_709.py build/tests/ws_prueba_709.ws; python3 tests/gba_rom_710.py build/tests/gba_prueba_710.gba; python3 tests/s32x_rom_711.py build/tests/s32x_prueba_711.32x; python3 tests/lynx_rom_712.py build/tests/lynx_prueba_712.lnx; python3 tests/ngp_rom_713.py build/tests/ngp_prueba_713.ngc; python3 tests/ngcd_disco_715.py build/tests/ngcd_715; python3 tests/mcd_disco_716.py build/tests/mcd_716; python3 tests/cpc_prueba_736.py build/tests/cpc_736; python3 tests/nes_rom_379.py build/tests/nes_prueba_379.nes; python3 tests/snes_rom_380.py build/tests/snes_prueba_380.sfc; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -DWEB_HOST_TEST -Itests/stubs_textos -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons -DMED_HOST_TEST tests/test_mdapp_372.c tests/stubs_fb_nada.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/sms.c src/apps/cpu6502.c src/apps/nes.c src/apps/cpu65816.c src/apps/spc700.c src/apps/snes.c src/apps/snes_ppu.c src/apps/snes_apu.c src/apps/a26.c src/apps/ng.c src/apps/ng_son.c src/apps/ng_zip.c src/apps/arc_inflate.c src/apps/emu_sis.c $(EMU_NUEVOS) src/agent/jugador.c $(DECO_SRCS) src/apps/emu_filtro.c src/apps/emu_medida.c src/core/medidas.c src/apps/juegoteca.c src/apps/jt_caratula.c src/apps/jt_consolas_img.c src/apps/emu_bios_libres.c src/core/tlscrypto.c src/core/crypto.c src/core/mandos.c src/core/png_enc.c src/ui/textfield.c tests/layhost/fbhost.c tests/layhost/fbtarget.c src/apps/web_font.c src/ui/soma_fonts.c -lm -o build/tests/test_mdapp_372; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_mdapp_372; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_mdapp_372: no compila en este equipo: SE OMITE"; fi   # SOMA_372_MEGADRIVE: la aplicacion pintada de verdad
	@echo "[prueba] test_sms_378"; python3 tests/sms_rom_378.py build/tests/sms_prueba_378.sms && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_sms_378.c src/apps/sms.c src/apps/md_z80.c -o build/tests/test_sms_378 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_sms_378 build/tests/sms_prueba_378.sms   # SOMA_378_MASTER_SYSTEM: VDP, mapeadores, PSG, mandos, pausa, Game Gear y estados
	@echo "[prueba] test_nes_379"; python3 tests/nes_rom_379.py build/tests/nes_prueba_379.nes && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_nes_379.c src/apps/nes.c src/apps/cpu6502.c src/apps/emu_sis.c $(EMU_NUEVOS) src/apps/cpu65816.c src/apps/spc700.c src/apps/snes.c src/apps/snes_ppu.c src/apps/snes_apu.c src/apps/a26.c src/apps/ng.c src/apps/ng_son.c src/apps/ng_zip.c src/apps/arc_inflate.c src/apps/sms.c src/apps/md_z80.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_vdp.c src/apps/md_son.c -lm -o build/tests/test_nes_379 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_nes_379 build/tests/nes_prueba_379.nes $(NES_PRUEBAS)   # SOMA_379_NES: 6502, PPU, APU, mapeadores, mandos, estados y Consolas (NES_PRUEBAS=carpeta de nes-test-roms para las publicas)
	@echo "[prueba] test_snes_380"; python3 tests/snes_rom_380.py build/tests/snes_prueba_380.sfc && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_snes_380.c src/apps/cpu65816.c src/apps/spc700.c src/apps/snes.c src/apps/snes_ppu.c src/apps/snes_apu.c src/apps/a26.c src/apps/ng.c src/apps/ng_son.c src/apps/ng_zip.c src/apps/arc_inflate.c src/apps/emu_sis.c $(EMU_NUEVOS) src/apps/nes.c src/apps/cpu6502.c src/apps/sms.c src/apps/md_z80.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_vdp.c src/apps/md_son.c -lm -o build/tests/test_snes_380 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_snes_380 build/tests/snes_prueba_380.sfc $(SNES_PRUEBAS)   # SOMA_380_SNES: 65816, SPC700, PPU, DMA/HDMA, DSP, mandos, estados y Consolas (SNES_PRUEBAS="--sst65 dir --sstspc dir": SingleStepTests convertidas con tools/sst_convierte.py)
	@echo "[prueba] test_a26_690"; python3 tests/a26_rom_690.py build/tests/a26_prueba_690.a26 && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_a26_690.c src/apps/a26.c src/apps/ng.c src/apps/ng_son.c src/apps/ng_zip.c src/apps/arc_inflate.c src/apps/cpu6502.c src/apps/emu_sis.c $(EMU_NUEVOS) src/apps/nes.c src/apps/cpu65816.c src/apps/spc700.c src/apps/snes.c src/apps/snes_ppu.c src/apps/snes_apu.c src/apps/sms.c src/apps/md_z80.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_vdp.c src/apps/md_son.c -lm -o build/tests/test_a26_690 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_a26_690 build/tests/a26_prueba_690.a26   # SOMA_690_ATARI2600: TIA, RIOT, cartuchos, mandos, estados y Consolas
	@echo "[prueba] test_sg_703"; python3 tests/sg_rom_703.py build/tests/sg_prueba_703.sg && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_sg_703.c $(EMU_TODOS) -lm -o build/tests/test_sg_703 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_sg_703 build/tests/sg_prueba_703.sg   # SOMA_703_SG1000: TMS9918A, SN76489AN y la consola con su ROM de prueba
	@echo "[prueba] test_coleco_704"; python3 tests/cv_rom_704.py build/tests/cv_prueba_704.col && python3 tests/cv_bios_704.py build/tests/cv_bios_704.rom && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_coleco_704.c $(EMU_TODOS) -lm -o build/tests/test_coleco_704 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_coleco_704 build/tests/cv_prueba_704.col build/tests/cv_bios_704.rom   # SOMA_704_COLECOVISION: BIOS, NMI de video, mandos y teclado, MegaCart
	@echo "[prueba] test_msx_705"; python3 tests/msx_rom_705.py build/tests/msx_prueba_705.rom && python3 tests/msx_bios_705.py build/tests/msx_bios_705.rom && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_msx_705.c $(EMU_TODOS) -lm -o build/tests/test_msx_705 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_msx_705 build/tests/msx_prueba_705.rom build/tests/msx_bios_705.rom   # SOMA_705_MSX: AY-3-8910, slots, teclado, joystick, MegaROM y SCC
	@echo "[prueba] test_cpc_736"; python3 tests/cpc_prueba_736.py build/tests/cpc_736 && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_cpc_736.c $(EMU_TODOS) -lm -o build/tests/test_cpc_736 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_cpc_736 build/tests/cpc_736   # SOMA_736_AMSTRAD_CPC: imagen, interrupcion, teclado, AY, partidas, uPD765, .dsk y .sna
	@echo "[prueba] test_c64_744"; python3 tests/c64_prueba_744.py build/tests/c64_744 && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc tests/test_c64_744.c src/apps/c64.c src/apps/c64_vic.c src/apps/c64_sid.c src/apps/cpu6502.c -o build/tests/test_c64_744 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_c64_744 build/tests/c64_744   # SOMA_744_COMMODORE64: VIC-II, SID, CIA, cartuchos, .prg y .d64
	@echo "[prueba] test_pce_706"; python3 tests/pce_rom_706.py build/tests/pce_prueba_706.pce && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_pce_706.c $(EMU_TODOS) -lm -o build/tests/test_pce_706 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_pce_706 build/tests/pce_prueba_706.pce   # SOMA_706_PCENGINE: HuC6280, VDC, VCE, sonido y la consola con su HuCard de prueba
	@echo "[prueba] test_gb_707"; python3 tests/gb_rom_707.py build/tests/gb_prueba_707.gb && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_gb_707.c $(EMU_TODOS) -lm -o build/tests/test_gb_707 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_gb_707 build/tests/gb_prueba_707.gb $(GB_PRUEBAS)   # SOMA_707_GAMEBOY: SM83, mapeadores, imagen, sonido, Color y su cartucho de prueba (GB_PRUEBAS=carpeta de gb-test-roms de Blargg)
	@echo "[prueba] test_a78_708"; python3 tests/a78_rom_708.py build/tests/a78_prueba_708.a78 && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_a78_708.c $(EMU_TODOS) -lm -o build/tests/test_a78_708 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_a78_708 build/tests/a78_prueba_708.a78   # SOMA_708_ATARI7800: MARIA, RIOT, SuperGame y su cartucho de prueba
	@echo "[prueba] test_pc_cpu_1201"; $(HOST_CC) -DPCC_PRISA -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/test_pc_cpu_1201.c src/apps/pc_cpu.c src/apps/pc_fpu.c -o build/tests/test_pc_cpu_1201 && ./build/tests/test_pc_cpu_1201 tests/pc_cpu_386_1201.dat   # SOMA_1201_PC_CPU: el procesador de SOMA PC contra un 386 de verdad
	@echo "[prueba] test_pc_maq_1202"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/test_pc_maq_1202.c src/apps/pc_cpu.c src/apps/pc_fpu.c src/apps/pc_maq.c src/apps/pc_bios.c src/apps/pc_vga.c src/apps/pc_svga.c src/apps/pc_cirrus.c src/apps/pc_cd.c src/apps/pc_ide.c src/apps/pc_vudu.c src/apps/pc_raton.c src/apps/pc_son.c src/apps/pc_opl.c -o build/tests/test_pc_maq_1202 && ./build/tests/test_pc_maq_1202   # SOMA_1202_PC_MAQUINA: SOMA PC arranca de un disquete con su propia BIOS
	@echo "[prueba] test_pc_app_1203"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -DWEB_HOST_TEST -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_pc_app_1203.c tests/stubs_selector.c src/apps/pc_app.c src/apps/maq_ficha.c src/apps/maq_foto.c src/apps/mac_aspecto.c src/apps/pc_aspecto.c src/apps/pc_cdimg.c src/apps/disco.c src/apps/pc_juegos.c src/apps/pc_fat.c $(PC_SRCS) tests/layhost/fbhost.c src/apps/web_font.c src/ui/soma_fonts.c -lm -o build/tests/test_pc_app_1203; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_pc_app_1203; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_pc_app_1203: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)): SE OMITE"; fi   # SOMA_1203_PC_VENTANA: la ventana de SOMA PC, con la maquina de verdad debajo
	@echo "[prueba] test_pc_juegos_1211"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/test_pc_juegos_1211.c src/apps/pc_juegos.c src/apps/pc_fat.c -o build/tests/test_pc_juegos_1211 && ./build/tests/test_pc_juegos_1211   # SOMA_1211_PC_JUEGOS: la lista de juegos de DOS
	@echo "[prueba] test_pc_fat_1204"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/test_pc_fat_1204.c src/apps/pc_fat.c src/apps/pc_cpu.c src/apps/pc_fpu.c src/apps/pc_maq.c src/apps/pc_bios.c src/apps/pc_vga.c src/apps/pc_svga.c src/apps/pc_cirrus.c src/apps/pc_cd.c src/apps/pc_ide.c src/apps/pc_vudu.c src/apps/pc_raton.c src/apps/pc_son.c src/apps/pc_opl.c -o build/tests/test_pc_fat_1204 && ./build/tests/test_pc_fat_1204   # SOMA_1204_PC_DISCO: el disco de SOMA PC por dentro (FAT, nombres largos, cortes, imagenes estropeadas)
	@echo "[prueba] test_pc_unidad_1204"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 tests/test_pc_unidad_1204.c src/apps/pc_unidad.c src/apps/pc_juegos.c src/apps/pc_fat.c $(FS_UNIDADES) -o build/tests/test_pc_unidad_1204 && ./build/tests/test_pc_unidad_1204   # SOMA_1204_PC_DISCO: C: como carpeta de SOMA, sobre exFAT de verdad
	@echo "[prueba] test_pc_red_1205"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 tests/test_pc_red_1205.c src/apps/pc_comparte.c src/apps/pc_fat.c $(PC_SRCS) $(FS_UNIDADES) -o build/tests/test_pc_red_1205 && ./build/tests/test_pc_red_1205   # SOMA_1205_PC_COMPARTIDA: la unidad S:, sobre exFAT de verdad
	@echo "[prueba] test_pc_vga_1206"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/test_pc_vga_1206.c src/apps/pc_cpu.c src/apps/pc_fpu.c src/apps/pc_maq.c src/apps/pc_bios.c src/apps/pc_vga.c src/apps/pc_svga.c src/apps/pc_cirrus.c src/apps/pc_cd.c src/apps/pc_ide.c src/apps/pc_vudu.c src/apps/pc_raton.c src/apps/pc_son.c src/apps/pc_opl.c -o build/tests/test_pc_vga_1206 && ./build/tests/test_pc_vga_1206   # SOMA_1206_PC_VGA: CGA, EGA, VGA, Mode X y el raton, comparados con la VGA de QEMU
	@echo "[prueba] test_pc_son_1207"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/test_pc_son_1207.c src/apps/pc_cpu.c src/apps/pc_fpu.c src/apps/pc_maq.c src/apps/pc_bios.c src/apps/pc_vga.c src/apps/pc_svga.c src/apps/pc_cirrus.c src/apps/pc_cd.c src/apps/pc_ide.c src/apps/pc_vudu.c src/apps/pc_raton.c src/apps/pc_son.c src/apps/pc_opl.c -o build/tests/test_pc_son_1207 && ./build/tests/test_pc_son_1207   # SOMA_1207_PC_SONIDO: el altavoz, la AdLib, la Sound Blaster y la DMA, con sus tiempos
	@echo "[prueba] test_pc_prot_1208"; $(HOST_CC) -DPCC_PRISA -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/test_pc_prot_1208.c src/apps/pc_cpu.c src/apps/pc_fpu.c -o build/tests/test_pc_prot_1208 && ./build/tests/test_pc_prot_1208   # SOMA_1208_PC_PROTEGIDO: segmentos, paginas, anillos, puertas, V86 y tareas
	@echo "[prueba] test_pc_pm16_1234"; $(HOST_CC) -DPCC_PRISA -std=gnu11 -O2 -g -Wall -Wextra -fwrapv tests/test_pc_pm16_1234.c src/apps/pc_cpu.c src/apps/pc_fpu.c -o build/tests/test_pc_pm16_1234 && ./build/tests/test_pc_pm16_1234   # SOMA_1234_PC_WINDOWS: el modo protegido de 16 bits, contra Bochs
	@echo "[prueba] test_pc_386_1209"; $(HOST_CC) -DPCC_PRISA -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/test_pc_386_1209.c src/apps/pc_cpu.c src/apps/pc_fpu.c src/apps/pc_maq.c src/apps/pc_bios.c src/apps/pc_vga.c src/apps/pc_svga.c src/apps/pc_cirrus.c src/apps/pc_cd.c src/apps/pc_ide.c src/apps/pc_vudu.c src/apps/pc_raton.c src/apps/pc_son.c src/apps/pc_opl.c -o build/tests/test_pc_386_1209 && ./build/tests/test_pc_386_1209   # SOMA_1209_PC_386: el 386 de 4 MB, con un extensor de DOS en pequeno
	@echo "[prueba] test_pc_x87_1212"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/test_pc_x87_1212.c src/apps/pc_cpu.c src/apps/pc_fpu.c src/apps/pc_maq.c src/apps/pc_bios.c src/apps/pc_vga.c src/apps/pc_svga.c src/apps/pc_cirrus.c src/apps/pc_cd.c src/apps/pc_ide.c src/apps/pc_vudu.c src/apps/pc_raton.c src/apps/pc_son.c src/apps/pc_opl.c -o build/tests/test_pc_x87_1212 && ./build/tests/test_pc_x87_1212   # SOMA_1209_PC_386: el 386 de 4 MB, con un extensor de DOS en pequeno
	@echo "[prueba] test_pc_586_1213"; $(HOST_CC) -DPCC_PRISA -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/test_pc_586_1213.c src/apps/pc_cpu.c src/apps/pc_fpu.c src/apps/pc_maq.c src/apps/pc_bios.c src/apps/pc_vga.c src/apps/pc_svga.c src/apps/pc_cirrus.c src/apps/pc_cd.c src/apps/pc_ide.c src/apps/pc_vudu.c src/apps/pc_raton.c src/apps/pc_son.c src/apps/pc_opl.c -o build/tests/test_pc_586_1213 && ./build/tests/test_pc_586_1213   # SOMA_1209_PC_386: el 386 de 4 MB, con un extensor de DOS en pequeno
	@echo "[prueba] test_pc_svga_1214"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/test_pc_svga_1214.c src/apps/pc_cpu.c src/apps/pc_fpu.c src/apps/pc_maq.c src/apps/pc_bios.c src/apps/pc_vga.c src/apps/pc_svga.c src/apps/pc_cirrus.c src/apps/pc_cd.c src/apps/pc_ide.c src/apps/pc_vudu.c src/apps/pc_raton.c src/apps/pc_son.c src/apps/pc_opl.c -o build/tests/test_pc_svga_1214 && ./build/tests/test_pc_svga_1214   # SOMA_1209_PC_386: el 386 de 4 MB, con un extensor de DOS en pequeno
	@echo "[prueba] test_pc_cirrus_1245"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/test_pc_cirrus_1245.c src/apps/pc_cpu.c src/apps/pc_fpu.c src/apps/pc_maq.c src/apps/pc_bios.c src/apps/pc_vga.c src/apps/pc_svga.c src/apps/pc_cirrus.c src/apps/pc_cd.c src/apps/pc_ide.c src/apps/pc_vudu.c src/apps/pc_raton.c src/apps/pc_son.c src/apps/pc_opl.c -o build/tests/test_pc_cirrus_1245 && ./build/tests/test_pc_cirrus_1245   # SOMA_1245_PC_CIRRUS: la grafica Cirrus, la VGA de 16 colores, la TLB y lo nuevo de la Sound Blaster 16
	@echo "[prueba] test_pc_tecl_1246"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/test_pc_tecl_1246.c src/apps/pc_cpu.c src/apps/pc_fpu.c src/apps/pc_maq.c src/apps/pc_bios.c src/apps/pc_vga.c src/apps/pc_svga.c src/apps/pc_cirrus.c src/apps/pc_cd.c src/apps/pc_ide.c src/apps/pc_vudu.c src/apps/pc_raton.c src/apps/pc_son.c src/apps/pc_opl.c -o build/tests/test_pc_tecl_1246 && ./build/tests/test_pc_tecl_1246   # SOMA_1246_PC_TECLADO: lo que se teclea llega en los seis ordenadores, pase lo que pase con el raton
	@echo "[prueba] test_pc_sb16_1215"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/test_pc_sb16_1215.c src/apps/pc_cpu.c src/apps/pc_fpu.c src/apps/pc_maq.c src/apps/pc_bios.c src/apps/pc_vga.c src/apps/pc_svga.c src/apps/pc_cirrus.c src/apps/pc_cd.c src/apps/pc_ide.c src/apps/pc_vudu.c src/apps/pc_raton.c src/apps/pc_son.c src/apps/pc_opl.c -o build/tests/test_pc_sb16_1215 && ./build/tests/test_pc_sb16_1215   # SOMA_1209_PC_386: el 386 de 4 MB, con un extensor de DOS en pequeno
	@echo "[prueba] test_pc_tecl_1216"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/test_pc_tecl_1216.c src/apps/pc_cpu.c src/apps/pc_fpu.c src/apps/pc_maq.c src/apps/pc_bios.c src/apps/pc_vga.c src/apps/pc_svga.c src/apps/pc_cirrus.c src/apps/pc_cd.c src/apps/pc_ide.c src/apps/pc_vudu.c src/apps/pc_raton.c src/apps/pc_son.c src/apps/pc_opl.c -o build/tests/test_pc_tecl_1216 && ./build/tests/test_pc_tecl_1216   # SOMA_1209_PC_386: el 386 de 4 MB, con un extensor de DOS en pequeno
	@echo "[prueba] test_pc_mmx_1217"; $(HOST_CC) -DPCC_PRISA -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/test_pc_mmx_1217.c src/apps/pc_cpu.c src/apps/pc_fpu.c src/apps/pc_maq.c src/apps/pc_bios.c src/apps/pc_vga.c src/apps/pc_svga.c src/apps/pc_cirrus.c src/apps/pc_cd.c src/apps/pc_ide.c src/apps/pc_vudu.c src/apps/pc_raton.c src/apps/pc_son.c src/apps/pc_opl.c -o build/tests/test_pc_mmx_1217 && ./build/tests/test_pc_mmx_1217   # SOMA_1209_PC_386: el 386 de 4 MB, con un extensor de DOS en pequeno
	@echo "[prueba] test_pc_cd_1219"; python3 tests/pc_cd_1219.py build/tests/cd_1219 && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/fs -Isrc/core -Isrc/arch/x86_64 tests/test_pc_cd_1219.c src/apps/pc_cdimg.c src/apps/disco.c $(PC_SRCS) -o build/tests/test_pc_cd_1219 && ./build/tests/test_pc_cd_1219 build/tests/cd_1219   # SOMA_1219_PC_CD: el lector de CD-ROM
	@echo "[prueba] test_pc_ide_1220"; test -f build/tests/cd_1219/cd.iso || python3 tests/pc_cd_1219.py build/tests/cd_1219; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_pc_ide_1220.c $(PC_SRCS) -o build/tests/test_pc_ide_1220 && ./build/tests/test_pc_ide_1220 tests/pc_ide_1220.dat   # SOMA_1220_PC_IDE: los puertos de los discos, como los de QEMU
	@echo "[prueba] test_azar_pc_1258"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_azar_pc_1258.c $(PC_SRCS) -o build/tests/test_azar_pc_1258 && ASAN_OPTIONS=detect_stack_use_after_return=0 ./build/tests/test_azar_pc_1258   # SOMA_1258_AZAR
	@echo "[prueba] test_pc_emm_1263"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_pc_emm_1263.c $(PC_SRCS) -o build/tests/test_pc_emm_1263 && ASAN_OPTIONS=detect_stack_use_after_return=0 ./build/tests/test_pc_emm_1263   # SOMA_1258_AZAR
	@echo "[prueba] test_pc_siesta_1264"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_pc_siesta_1264.c $(PC_SRCS) -o build/tests/test_pc_siesta_1264 && ASAN_OPTIONS=detect_stack_use_after_return=0 ./build/tests/test_pc_siesta_1264   # SOMA_1258_AZAR
	@echo "[prueba] test_pc_bios_1265"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_pc_bios_1265.c $(PC_SRCS) -o build/tests/test_pc_bios_1265 && ASAN_OPTIONS=detect_stack_use_after_return=0 ./build/tests/test_pc_bios_1265   # SOMA_1258_AZAR
	@echo "[prueba] test_pc_torito_1266"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_pc_torito_1266.c $(PC_SRCS) src/apps/pc_fat.c -o build/tests/test_pc_torito_1266 && ASAN_OPTIONS=detect_stack_use_after_return=0 ./build/tests/test_pc_torito_1266   # SOMA_1258_AZAR
	@echo "[prueba] test_pc_puntero_1267"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_pc_puntero_1267.c $(PC_SRCS) src/apps/pc_fat.c -o build/tests/test_pc_puntero_1267 && ASAN_OPTIONS=detect_stack_use_after_return=0 ./build/tests/test_pc_puntero_1267   # SOMA_1258_AZAR
	@echo "[prueba] test_pc_midi_1268"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_pc_midi_1268.c -o build/tests/test_pc_midi_1268 -lm && build/tests/test_pc_midi_1268
	@echo "[prueba] test_pc_deprisa_1269"; $(HOST_CC) -DPCC_PRISA -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-sanitize=shift,alignment -Isrc -Isrc/core -Isrc/apps tests/test_pc_deprisa_1269.c src/apps/pc_cpu.c src/apps/pc_fpu.c -o build/tests/test_pc_deprisa_1269 -lm && build/tests/test_pc_deprisa_1269 15000
	@echo "[prueba] test_pc_apm_1270"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_pc_apm_1270.c $(PC_SRCS) src/apps/pc_fat.c -o build/tests/test_pc_apm_1270 && ASAN_OPTIONS=detect_stack_use_after_return=0 ./build/tests/test_pc_apm_1270   # SOMA_1258_AZAR
	@echo "[prueba] test_pc_vuelta_1284"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_pc_vuelta_1284.c $(PC_SRCS) src/apps/pc_fat.c -o build/tests/test_pc_vuelta_1284 && ASAN_OPTIONS=detect_stack_use_after_return=0 ./build/tests/test_pc_vuelta_1284   # SOMA_1284_VUELTA
	@echo "[prueba] test_pc_lar_1285"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_pc_lar_1285.c $(PC_SRCS) src/apps/pc_fat.c -o build/tests/test_pc_lar_1285 && ASAN_OPTIONS=detect_stack_use_after_return=0 ./build/tests/test_pc_lar_1285   # SOMA_1285_LAR
	@echo "[prueba] test_pc_que_teclado_1286"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_pc_que_teclado_1286.c $(PC_SRCS) src/apps/pc_fat.c -o build/tests/test_pc_que_teclado_1286 && ASAN_OPTIONS=detect_stack_use_after_return=0 ./build/tests/test_pc_que_teclado_1286   # SOMA_1286_QUE_TECLADO
	@echo "[prueba] test_pc_banderas_1287"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_pc_banderas_1287.c $(PC_SRCS) src/apps/pc_fat.c -o build/tests/test_pc_banderas_1287 && ASAN_OPTIONS=detect_stack_use_after_return=0 ./build/tests/test_pc_banderas_1287   # SOMA_1287_BANDERAS
	@echo "[prueba] test_pc_raton_win_1288"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_pc_raton_win_1288.c $(PC_SRCS) src/apps/pc_fat.c -o build/tests/test_pc_raton_win_1288 && ASAN_OPTIONS=detect_stack_use_after_return=0 ./build/tests/test_pc_raton_win_1288   # SOMA_1288_RATON_WINDOWS
	@echo "[prueba] test_pc_disco_win_1289"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_pc_disco_win_1289.c $(PC_SRCS) src/apps/pc_fat.c -o build/tests/test_pc_disco_win_1289 && ASAN_OPTIONS=detect_stack_use_after_return=0 ./build/tests/test_pc_disco_win_1289   # SOMA_1289_DISCO_WINDOWS
	@echo "[prueba] test_pc_ventana_1290"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_pc_ventana_1290.c $(PC_SRCS) src/apps/pc_fat.c -o build/tests/test_pc_ventana_1290 && ASAN_OPTIONS=detect_stack_use_after_return=0 ./build/tests/test_pc_ventana_1290   # SOMA_1289_DISCO_WINDOWS
	@echo "[prueba] test_pc_colores_win_1291"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_pc_colores_win_1291.c $(PC_SRCS) src/apps/pc_fat.c -o build/tests/test_pc_colores_win_1291 && ASAN_OPTIONS=detect_stack_use_after_return=0 ./build/tests/test_pc_colores_win_1291   # SOMA_1289_DISCO_WINDOWS
	@echo "[prueba] test_pc_raton_dos_1272"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_pc_raton_dos_1272.c $(PC_SRCS) src/apps/pc_fat.c -o build/tests/test_pc_raton_dos_1272 && ASAN_OPTIONS=detect_stack_use_after_return=0 ./build/tests/test_pc_raton_dos_1272   # SOMA_1258_AZAR
	@echo "[prueba] test_pc_reinicio_1273"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_pc_reinicio_1273.c $(PC_SRCS) src/apps/pc_fat.c -o build/tests/test_pc_reinicio_1273 && ASAN_OPTIONS=detect_stack_use_after_return=0 ./build/tests/test_pc_reinicio_1273   # SOMA_1258_AZAR
	@echo "[prueba] test_pc_como_ibm_1274"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_pc_como_ibm_1274.c $(PC_SRCS) src/apps/pc_fat.c -o build/tests/test_pc_como_ibm_1274 && ASAN_OPTIONS=detect_stack_use_after_return=0 ./build/tests/test_pc_como_ibm_1274   # SOMA_1258_AZAR
	@echo "[prueba] test_pc_otro_arranque_1275"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_pc_otro_arranque_1275.c $(PC_SRCS) src/apps/pc_fat.c -o build/tests/test_pc_otro_arranque_1275 && ASAN_OPTIONS=detect_stack_use_after_return=0 ./build/tests/test_pc_otro_arranque_1275   # SOMA_1258_AZAR
	@echo "[prueba] test_pc_ventanas_1278"; $(HOST_CC) -DPCC_PRISA -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-sanitize=shift,alignment -Isrc -Isrc/core -Isrc/apps tests/test_pc_ventanas_1278.c src/apps/pc_cpu.c src/apps/pc_fpu.c -o build/tests/test_pc_ventanas_1278 -lm && build/tests/test_pc_ventanas_1278 12000
	@echo "[prueba] test_adelanto_1256"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_adelanto_1256.c $(PC_SRCS) -o build/tests/test_adelanto_1256 && ./build/tests/test_adelanto_1256   # SOMA_1256_ADELANTO: sectores por adelantado, y el bufer que comparten el disco, el CD y S:
	@echo "[prueba] test_pc_vudu_1221"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_pc_vudu_1221.c $(PC_SRCS) -lm -o build/tests/test_pc_vudu_1221 && ./build/tests/test_pc_vudu_1221   # SOMA_1221_PC_VOODOO: la aceleradora 3D
	@echo "[prueba] test_mac_1222"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_mac_1222.c $(MAC_SRCS) -o build/tests/test_mac_1222 && ./build/tests/test_mac_1222   # SOMA_1222_MAC: Mac Plus, SE y Classic con una ROM de prueba propia
	@echo "[prueba] test_mac_memoria_1235"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_mac_memoria_1235.c $(MAC_SRCS) -o build/tests/test_mac_memoria_1235 && ./build/tests/test_mac_memoria_1235   # SOMA_1235_MAC_MEMORIA: la prueba de memoria de la ROM, con el raton encima
	@echo "[prueba] test_mac_discos_1247"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_mac_discos_1247.c $(MAC_SRCS) -o build/tests/test_mac_discos_1247 && ./build/tests/test_mac_discos_1247   # SOMA_1247_MAC_DISCOS: los discos puestos al encender se anuncian hasta que el Mac los monta
	@echo "[prueba] test_mac_quadra_1249"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_mac_quadra_1249.c $(MAC_SRCS) -o build/tests/test_mac_quadra_1249 && ./build/tests/test_mac_quadra_1249   # SOMA_1249_MAC_QUADRA: los Mac del 68040, con una ROM de prueba
	@echo "[prueba] test_mac_libre_1271"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_mac_libre_1271.c $(MAC_SRCS) -o build/tests/test_mac_libre_1271 && ./build/tests/test_mac_libre_1271   # SOMA_1271_MAC_LIBRE: lo que enseno NetBSD
	@echo "[prueba] test_azar_mac_1258"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_azar_mac_1258.c $(MAC_SRCS) -o build/tests/test_azar_mac_1258 && ASAN_OPTIONS=detect_stack_use_after_return=0 ./build/tests/test_azar_mac_1258   # SOMA_1258_AZAR
	@echo "[prueba] test_mac_hfs_1223"; mkdir -p build/tests/hfs_1223 && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/apps tests/test_mac_hfs_1223.c src/apps/mac_hfs.c -o build/tests/test_mac_hfs_1223 && ./build/tests/test_mac_hfs_1223 build/tests/hfs_1223   # SOMA_1223_MAC_HFS: los discos de los Mac (con hfsutils, si estan)
	@echo "[prueba] fuzz_maquinas_1233"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/fs tests/fuzz_maquinas_1233.c src/apps/pc_fat.c src/apps/mac_hfs.c src/apps/pc_cdimg.c src/apps/disco.c -o build/tests/fuzz_maquinas_1233 && ./build/tests/fuzz_maquinas_1233 $(or $(FUZZ_MAQUINAS),1500) $(or $(FUZZ_SEED),1)   # SOMA_1233_MAQ_DISCOS: discos de DOS y de Mac y CD estropeados
	@echo "[prueba] test_mac_comparte_1224"; mkdir -p build/tests/com_1224 && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-format-truncation -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/apps tests/test_mac_comparte_1224.c src/apps/mac_comparte.c src/apps/mac_hfs.c -o build/tests/test_mac_comparte_1224 && ./build/tests/test_mac_comparte_1224 build/tests/com_1224   # SOMA_1224_MAC_VENTANA: la carpeta compartida (con hfsutils de Mac, si estan)
	@echo "[prueba] test_mac_app_1224"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -DWEB_HOST_TEST -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_mac_app_1224.c tests/stubs_selector.c src/apps/mac_app.c src/apps/maq_ficha.c src/apps/maq_foto.c src/apps/pc_aspecto.c src/apps/mac_aspecto.c src/apps/mac_comparte.c src/apps/mac_hfs.c $(MAC_SRCS) tests/layhost/fbhost.c src/apps/web_font.c src/ui/soma_fonts.c -lm -o build/tests/test_mac_app_1224; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_mac_app_1224; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_mac_app_1224: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)): SE OMITE"; fi   # SOMA_1224_MAC_VENTANA: la ventana de SOMA MAC, con la maquina de verdad debajo
	@echo "[prueba] test_mac_cpu_1225"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_mac_cpu_1225.c src/apps/mac_cpu.c src/apps/pc_fpu.c -o build/tests/test_mac_cpu_1225 && ./build/tests/test_mac_cpu_1225   # SOMA_1225_MAC_030: el 68030 y el 68882, con lo que contesto qemu-m68k
	@echo "[prueba] test_mac_cpu_1248"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_mac_cpu_1225.c src/apps/mac_cpu.c src/apps/pc_fpu.c -DMODELO=40 -o build/tests/test_mac_cpu_1248 && ./build/tests/test_mac_cpu_1248   # SOMA_1248_MAC_040: el 68040, su MMU y el 68LC040
	@echo "[prueba] test_apple_1243"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_apple_1243.c src/apps/ap_maq.c src/apps/cpu6502.c -o build/tests/test_apple_1243 && ./build/tests/test_apple_1243   # SOMA_1243_APPLE_1_Y_II: el Apple 1 y el Apple II, con ROM propias
	@echo "[prueba] test_ap1_monitor_1250"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_ap1_monitor_1250.c src/apps/ap_maq.c src/apps/cpu6502.c src/apps/mac_rom.c -o build/tests/test_ap1_monitor_1250 && ./build/tests/test_ap1_monitor_1250   # SOMA_1250_AP1_MONITOR
	@echo "[prueba] test_lisa_1251"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_lisa_1251.c src/apps/lisa_maq.c src/apps/md_m68k.c -o build/tests/test_lisa_1251 && ./build/tests/test_lisa_1251   # SOMA_1251_LISA
	@echo "[prueba] test_mac_ii_1226"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_mac_ii_1226.c $(MAC_SRCS) -o build/tests/test_mac_ii_1226 && ./build/tests/test_mac_ii_1226   # SOMA_1226_MAC_IICX: el Macintosh IIcx con una ROM de prueba propia
	@echo "[prueba] test_mac_lc_1244"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/core -Isrc/apps tests/test_mac_lc_1244.c $(MAC_SRCS) -o build/tests/test_mac_lc_1244 && ./build/tests/test_mac_lc_1244   # SOMA_1244_MAC_LC: la familia LC y el IIvx, con una ROM de prueba propia
	@echo "[prueba] test_fichas_1227"; if $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter -fwrapv -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -DWEB_HOST_TEST -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_fichas_1227.c src/apps/maq_ficha.c src/apps/maq_foto.c src/apps/pc_aspecto.c src/apps/mac_aspecto.c tests/layhost/fbhost.c src/apps/web_font.c src/ui/soma_fonts.c -lm -o build/tests/test_fichas_1227; then ./build/tests/test_fichas_1227; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_fichas_1227: no compila en este equipo: SE OMITE"; fi   # SOMA_1227_FICHAS: la enciclopedia de los ordenadores
	@echo "[prueba] test_ws_709"; python3 tests/ws_rom_709.py build/tests/ws_prueba_709.ws && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_ws_709.c $(EMU_TODOS) -lm -o build/tests/test_ws_709 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ws_709 build/tests/ws_prueba_709.ws   # SOMA_709_WONDERSWAN: V30MZ, imagen, Color, sonido, EEPROM y su cartucho de prueba
	@echo "[prueba] test_gba_710"; python3 tests/gba_rom_710.py build/tests/gba_prueba_710.gba && python3 tests/gba_cpu_710.py build/tests/gba_cpu_710_arm.bin build/tests/gba_cpu_710_thumb.bin && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_gba_710.c tests/gba_cpu_710_prog.c $(EMU_TODOS) -lm -o build/tests/test_gba_710 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_gba_710 build/tests/gba_prueba_710.gba build/tests/gba_cpu_710_arm.bin build/tests/gba_cpu_710_thumb.bin $(GBA_PRUEBAS)   # SOMA_710_GBA: ARM7TDMI contra el anfitrion, imagen, DMA, partidas, BIOS y su cartucho de prueba (GBA_PRUEBAS=carpeta de gba-tests de jsmolka)
	@echo "[prueba] test_32x_711"; python3 tests/s32x_rom_711.py build/tests/s32x_prueba_711.32x && python3 tests/s32x_cpu_711.py build/tests/s32x_cpu_711.bin && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_32x_711.c tests/gba_cpu_710_prog.c $(EMU_TODOS) -lm -o build/tests/test_32x_711 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_32x_711 build/tests/s32x_prueba_711.32x build/tests/s32x_cpu_711.bin   # SOMA_711_32X: SH-2 contra el anfitrion, instrucciones, DIVU, DMA, FRT, WDT, SCI y el 32X con su cartucho de prueba
	@echo "[prueba] test_32x_906"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_32x_906.c $(EMU_TODOS) -lm -o build/tests/test_32x_906 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_32x_906   # SOMA_906_32X_JUEGOS: reconocer, el condensador del PWM, la DMA con TCR a 0 y emulacion.txt
	@echo "[prueba] test_32x_922"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_32x_922.c $(EMU_TODOS) -lm -o build/tests/test_32x_922 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_32x_922   # SOMA_922_Z80_VENTANA: el Z80 ve el cartucho y los registros del 32X por su ventana
	@echo "[prueba] test_lynx_712"; python3 tests/lynx_rom_712.py build/tests/lynx_prueba_712.lnx && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_lynx_712.c src/apps/w65c02.c src/apps/lynx.c src/apps/lynx_suzy.c -o build/tests/test_lynx_712 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_lynx_712 build/tests/lynx_prueba_712.lnx $(LYNX_PRUEBAS)   # SOMA_712_LYNX: 65SC02, el cifrado, Suzy y su cartucho de prueba (LYNX_PRUEBAS=6502_functional_test.bin de Klaus Dormann)
	@echo "[prueba] test_ngp_713"; python3 tests/ngp_rom_713.py build/tests/ngp_prueba_713.ngc && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_ngp_713.c src/apps/tlcs900.c src/apps/ngp.c src/apps/md_z80.c -o build/tests/test_ngp_713 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ngp_713 build/tests/ngp_prueba_713.ngc   # SOMA_713_NGP: TLCS-900/H, K2GE, BIOS propia, Z80 y T6W28 con su cartucho de prueba
	@echo "[prueba] test_ngcd_715"; python3 tests/ngcd_disco_715.py build/tests/ngcd_715 && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_ngcd_715.c src/apps/disco.c src/apps/ngcd.c src/apps/ng.c src/apps/ng_son.c src/apps/md_son.c src/apps/md_m68k.c src/apps/md_z80.c -lm -o build/tests/test_ngcd_715 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ngcd_715 build/tests/ngcd_715   # SOMA_715_NEOGEO_CD: discos (.cue, .iso), la BIOS de SOMA, CD de audio y estados con su disco de prueba
	@echo "[prueba] test_mcd_716"; python3 tests/mcd_disco_716.py build/tests/mcd_716 && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_mcd_716.c src/apps/disco.c src/apps/mcd.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c -lm -o build/tests/test_mcd_716 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_mcd_716 build/tests/mcd_716   # SOMA_716_MEGACD: la BIOS de SOMA en las dos CPU, CDC, CD de audio, PCM, Word RAM, graficos y estados con su disco de prueba
	@echo "[prueba] test_ng_692"; python3 tests/ng_rom_692.py build/tests/ng_prueba_692.neo build/tests/ng_bios_692.rom && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_ng_692.c src/apps/ng.c src/apps/ng_son.c src/apps/ng_zip.c src/apps/arc_inflate.c src/apps/a26.c src/apps/cpu6502.c src/apps/emu_sis.c $(EMU_NUEVOS) src/apps/nes.c src/apps/cpu65816.c src/apps/spc700.c src/apps/snes.c src/apps/snes_ppu.c src/apps/snes_apu.c src/apps/sms.c src/apps/md_z80.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_vdp.c src/apps/md_son.c -lm -o build/tests/test_ng_692 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_692 build/tests/ng_prueba_692.neo build/tests/ng_bios_692.rom   # SOMA_692_NEOGEO: LSPC, mapa de memoria, Z80, YM2610 (temporizadores), BIOS, estados y Consolas
	@echo "[prueba] test_ng_1400"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_ng_1400.c src/apps/ng.c src/apps/ng_son.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_son.c -lm -o build/tests/test_ng_1400 && ./build/tests/test_ng_1400   # SOMA_1400_NEOGEO_VIDEO: contraccion con la tabla de la placa, 33 casillas, sombra y 128 MiB de sprites
	@echo "[prueba] test_ng_1401"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -DMED_HOST_TEST -Isrc/apps -Isrc/core tests/test_ng_1401.c src/apps/ng.c src/apps/ng_son.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_son.c src/apps/emu_medida.c src/core/medidas.c -lm -o build/tests/test_ng_1401 && ./build/tests/test_ng_1401   # SOMA_1401_NEOGEO_INSPECTOR: tiempo libre del 68000, sprites por linea, paletas, perro guardian y el informe
	@echo "[prueba] test_ng_1402"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Itests tests/test_ng_1402.c src/apps/ng.c src/apps/ng_son.c src/apps/ng_zip.c src/apps/arc_inflate.c src/apps/a26.c src/apps/cpu6502.c src/apps/emu_sis.c $(EMU_NUEVOS) src/apps/nes.c src/apps/cpu65816.c src/apps/spc700.c src/apps/snes.c src/apps/snes_ppu.c src/apps/snes_apu.c src/apps/sms.c src/apps/md_z80.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_vdp.c src/apps/md_son.c -lm -o build/tests/test_ng_1402 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1402   # SOMA_1402_NEOGEO_BIOS: la BIOS de SOMA: peticiones, mandos, creditos, mensajes, tarjeta, errores
	@echo "[prueba] test_ng_1405"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Itests tests/test_ng_1405.c src/apps/ng.c src/apps/ng_son.c src/apps/ng_zip.c src/apps/arc_inflate.c src/apps/a26.c src/apps/cpu6502.c src/apps/emu_sis.c $(EMU_NUEVOS) src/apps/nes.c src/apps/cpu65816.c src/apps/spc700.c src/apps/snes.c src/apps/snes_ppu.c src/apps/snes_apu.c src/apps/sms.c src/apps/md_z80.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_vdp.c src/apps/md_son.c -lm -o build/tests/test_ng_1405 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1405   # SOMA_1405_NEOGEO_ZIP: donde va cada chip de un .zip
	@echo "[prueba] test_ng_1406"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Itests tests/test_ng_1406.c src/apps/ng.c src/apps/ng_son.c src/apps/ng_zip.c src/apps/arc_inflate.c src/apps/a26.c src/apps/cpu6502.c src/apps/emu_sis.c $(EMU_NUEVOS) src/apps/nes.c src/apps/cpu65816.c src/apps/spc700.c src/apps/snes.c src/apps/snes_ppu.c src/apps/snes_apu.c src/apps/sms.c src/apps/md_z80.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_vdp.c src/apps/md_son.c -lm -o build/tests/test_ng_1406 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1406   # SOMA_1406_NEOGEO_CHIPS: los chips propios de los cartuchos y la capa fija de 512 KB
	@echo "[prueba] test_ngson_693"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_ngson_693.c src/apps/ng_son.c src/apps/md_son.c -lm -o build/tests/test_ngson_693 && ./build/tests/test_ngson_693   # SOMA_693_NEOGEO_SONIDO: FM, SSG, ADPCM-A y B del YM2610
	@echo "[prueba] test_ngzip_694"; python3 tests/ng_rom_692.py build/tests/ng_prueba_692.neo build/tests/ng_bios_692.rom && python3 tests/ng_zip_694.py build/tests/ng_prueba_692.neo build/tests/ng_bios_692.rom build/tests/ng_prueba_694.zip build/tests/neogeo_694.zip && python3 tests/ng_zip_884.py build/tests/ng_prueba_694.zip build/tests/ng_variante_884.zip build/tests/msx_884.zip && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_ngzip_694.c src/apps/ng.c src/apps/ng_son.c src/apps/ng_zip.c src/apps/arc_inflate.c src/apps/a26.c src/apps/cpu6502.c src/apps/emu_sis.c $(EMU_NUEVOS) src/apps/nes.c src/apps/cpu65816.c src/apps/spc700.c src/apps/snes.c src/apps/snes_ppu.c src/apps/snes_apu.c src/apps/sms.c src/apps/md_z80.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_vdp.c src/apps/md_son.c -lm -o build/tests/test_ngzip_694 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ngzip_694 build/tests/ng_prueba_692.neo build/tests/ng_bios_692.rom build/tests/ng_prueba_694.zip build/tests/neogeo_694.zip build/tests/ng_variante_884.zip build/tests/msx_884.zip   # SOMA_694_NEOGEO_ZIP: los .zip de MAME y neogeo.zip
	@echo "[prueba] test_barrido_885"; if [ "$$(uname -m)" = x86_64 ]; then $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -DBARRIDO_PRUEBA -Isrc/arch/x86_64 -Isrc/core -Isrc -Isrc/ui -Itests -Itests/host_inc -Isrc/drivers tests/test_barrido_885.c src/arch/x86_64/barrido.c -o build/tests/test_barrido_885 && ./build/tests/test_barrido_885; else echo "== test_barrido_885: solo en x86_64 (calibra con el TSC): SE OMITE"; fi   # SOMA_885_SIN_DESGARRO
	@echo "[prueba] test_medida_903"; if [ "$$(uname -m)" = x86_64 ]; then $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -DBARRIDO_PRUEBA -DMED_HOST_TEST -Isrc/arch/x86_64 -Isrc/core -Isrc -Isrc/ui -Itests -Itests/host_inc -Isrc/drivers -Isrc/apps tests/test_medida_903.c src/arch/x86_64/barrido.c src/apps/emu_medida.c src/core/medidas.c -o build/tests/test_medida_903 && ./build/tests/test_medida_903; else echo "== test_medida_903: solo en x86_64 (barrido.c): SE OMITE"; fi   # SOMA_903_MEDIR_VOLCADO
	@echo "[prueba] test_barrido_904"; if [ "$$(uname -m)" = x86_64 ]; then $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -DBARRIDO_PRUEBA -Isrc/arch/x86_64 -Isrc/core -Isrc -Isrc/ui -Itests -Itests/host_inc -Isrc/drivers tests/test_barrido_904.c src/arch/x86_64/barrido.c -o build/tests/test_barrido_904 && ./build/tests/test_barrido_904; else echo "== test_barrido_904: solo en x86_64 (barrido.c): SE OMITE"; fi   # SOMA_904_LEER_BARRIDO
	@echo "[prueba] test_atar_905"; if [ "$$(uname -m)" = x86_64 ]; then $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -DBARRIDO_PRUEBA -Isrc/arch/x86_64 -Isrc/core -Isrc -Isrc/ui -Itests -Itests/host_inc -Isrc/drivers -Isrc/apps tests/test_atar_905.c src/arch/x86_64/barrido.c -o build/tests/test_atar_905 && ./build/tests/test_atar_905; else echo "== test_atar_905: solo en x86_64 (barrido.c): SE OMITE"; fi   # SOMA_905_ATAR_RETRAZADO
	@echo "[prueba] test_gpu_sonda_1600"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -DGPU_SONDA_PRUEBA -Isrc/arch/x86_64 tests/test_gpu_sonda_1600.c src/arch/x86_64/gpu_sonda.c -o build/tests/test_gpu_sonda_1600 && ./build/tests/test_gpu_sonda_1600   # SOMA_1600_GPU_SONDA
	@echo "[prueba] test_banco_1601"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/core tests/test_banco_1601.c -o build/tests/test_banco_1601 && ./build/tests/test_banco_1601   # SOMA_1601_BANCO
	@echo "[prueba] test_cambio_1602"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/drivers -Isrc/arch/x86_64 tests/test_cambio_1602.c -o build/tests/test_cambio_1602 && ./build/tests/test_cambio_1602   # SOMA_1602_CAMBIO_BUFER
	@echo "[prueba] test_virtio_gpu_1603"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/drivers -Isrc/arch/x86_64 tests/test_virtio_gpu_1603.c -o build/tests/test_virtio_gpu_1603 && ./build/tests/test_virtio_gpu_1603   # SOMA_1603_VIRTIO_GPU
	@echo "[prueba] test_puntero_1604"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/drivers -Isrc/arch/x86_64 tests/test_puntero_1604.c -o build/tests/test_puntero_1604 && ./build/tests/test_puntero_1604   # SOMA_1604_PUNTERO
	@echo "[prueba] test_orbe_1605"; python3 tests/test_orbe_1605.py   # SOMA_1605_LATIDO_TRANSLUCIDO: con transparencia, el latido del orbe recompone su boton
	@echo "[prueba] test_capa_1606"; python3 tests/test_capa_1606.py   # SOMA_1606_CAPA_ARRASTRE: arrastrar una ventana no repinta lo de detras
	@echo "[prueba] test_ritmo_1607"; python3 tests/test_ritmo_1607.py   # SOMA_1607_RITMO: el ritmo del latido y la barra por franjas
	@echo "[prueba] test_bios_1643"; python3 tests/test_bios_1643.py   # SOMA_1643_BIOS_ANTIGUA: el arranque sin UEFI, y que con UEFI no cambia nada
	@echo "[prueba] test_informes_1608"; python3 tests/test_informes_1608.py   # SOMA_1608_INFORMES: los informes tienen su hueco en la imagen del pendrive
	@echo "[prueba] test_qr_1634"; $(HOST_CC) $(TEST_CFLAGS) tests/test_qr_1634.c src/core/qr.c -o build/tests/test_qr_1634 && ./build/tests/test_qr_1634 && python3 tests/test_qr_1634.py ./build/tests/test_qr_1634   # SOMA_1634_QR_PANICO
	@echo "[prueba] test_diag_1633"; $(HOST_CC) $(TEST_CFLAGS) tests/test_diag_1633.c -o build/tests/test_diag_1633 && ./build/tests/test_diag_1633 && python3 tests/test_diag_1633.py ./build/tests/test_diag_1633   # SOMA_1633_DIAGNOSTICO
	@echo "[prueba] test_caja_1632"; $(HOST_CC) $(TEST_CFLAGS) tests/test_caja_1632.c -o build/tests/test_caja_1632 && ./build/tests/test_caja_1632   # SOMA_1632_CAJA_NEGRA
	@echo "[prueba] test_informe_1631"; $(HOST_CC) $(TEST_CFLAGS) tests/test_informe_1631.c -o build/tests/test_informe_1631 && ./build/tests/test_informe_1631   # SOMA_1631_INFORME
	@echo "[prueba] test_sin_cable_1609"; if [ "$(HOST_MACHINE)" = x86_64 ] || [ "$(HOST_MACHINE)" = amd64 ]; then $(HOST_CC) $(TEST_CFLAGS) -Wno-unused-function -DPLATFORM_X86 -Isrc -Isrc/core -Isrc/drivers -Isrc/net -Isrc/arch/x86_64 -Isrc/ui -Isrc/fs -Itests tests/test_sin_cable_1609.c -o build/tests/test_sin_cable_1609 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_sin_cable_1609; else echo "== test_sin_cable_1609: solo en x86_64: SE OMITE"; fi   # SOMA_1609_SIN_CABLE: sin enlace y con la cola llena, enviar falla en el acto
	@echo "[prueba] test_liso_1610"; $(HOST_CC) $(TEST_CFLAGS) -Isrc/drivers tests/test_liso_1610.c -o build/tests/test_liso_1610 && ./build/tests/test_liso_1610   # SOMA_1610_ARRASTRE_LISO: la copia no se cruza con el barrido
	@echo "[prueba] test_raton_quieto_1613"; python3 tests/test_raton_quieto_1613.py   # SOMA_1613_RATON_QUIETO: pasear el puntero no repinta la ventana
	@echo "[prueba] test_intel_cambio_1614"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/arch/x86_64 -Isrc/drivers -Itests tests/test_intel_cambio_1614.c -o build/tests/test_intel_cambio_1614 && ./build/tests/test_intel_cambio_1614   # SOMA_1614_INTEL_CAMBIO: el controlador de la Intel con una grafica simulada
	@echo "[prueba] test_intel_puntero_1616"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/arch/x86_64 -Isrc/drivers -Itests tests/test_intel_puntero_1616.c -o build/tests/test_intel_puntero_1616 && ./build/tests/test_intel_puntero_1616   # SOMA_1616_INTEL_PUNTERO: el puntero de la Intel con la grafica simulada
	@echo "[prueba] test_intel_plano_1617"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/arch/x86_64 -Isrc/drivers -Itests tests/test_intel_plano_1617.c -o build/tests/test_intel_plano_1617 && ./build/tests/test_intel_plano_1617   # SOMA_1617_INTEL_PLANO: el plano escalado de la Intel con la grafica simulada
	@echo "[prueba] test_intel_motor_1620"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/arch/x86_64 -Isrc/drivers -Itests tests/test_intel_motor_1620.c -o build/tests/test_intel_motor_1620 && ./build/tests/test_intel_motor_1620   # SOMA_1620_INTEL_MOTOR: los motores de la Intel con una grafica que interpreta las ordenes
	@echo "[prueba] test_intel_calculo_1623"; $(HOST_CC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/arch/x86_64 -Isrc/drivers -Isrc/apps -Itests tests/test_intel_calculo_1623.c src/apps/emu_filtro.c -o build/tests/test_intel_calculo_1623 -lm && ./build/tests/test_intel_calculo_1623   # SOMA_1623_INTEL_CALCULO: los programas de la grafica Intel en un interprete de sus nucleos
	@echo "[prueba] test_video_grafica_1625"; HOST_CC="$(HOST_CC)" python3 tests/test_video_grafica_1625.py   # SOMA_1625_VIDEO_GRAFICA: los colores del video, en el programa de la grafica
	@echo "[prueba] test_intel_panel_1627"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/arch/x86_64 -Isrc/drivers -Isrc/lang -Itests tests/test_intel_panel_1627.c -o build/tests/test_intel_panel_1627 && ./build/tests/test_intel_panel_1627   # SOMA_1627_INTEL_PANEL: la conversacion con el panel, con uno simulado
	@echo "[prueba] test_tres_memorias_1621"; python3 tests/test_tres_memorias_1621.py   # SOMA_1621_TRES_MEMORIAS: el volcado con tres memorias copia solo lo que cambia y no se queda parado
	$(HOST_CC) $(TEST_CFLAGS) -DMED_HOST_TEST tests/test_emu_medida_759.c src/apps/emu_medida.c src/core/medidas.c -o build/tests/test_emu_medida_759 && ./build/tests/test_emu_medida_759   # SOMA_759_BANCO_SNES: megadrive medir
	@echo "[prueba] test_emu_ritmo_795"; $(HOST_CC) $(TEST_CFLAGS) tests/test_emu_ritmo_795.c -o build/tests/test_emu_ritmo_795 && ./build/tests/test_emu_ritmo_795   # SOMA_795_RITMO: el ritmo con sonido
	@echo "[prueba] test_esc_medida_800"; $(HOST_CC) $(TEST_CFLAGS) -DMED_HOST_TEST -Isrc/ui -Isrc/core tests/test_esc_medida_800.c src/ui/esc_medida.c src/core/medidas.c -o build/tests/test_esc_medida_800 && ./build/tests/test_esc_medida_800   # SOMA_800_ESCRITORIO_MEDIR: escritorio medir
	python3 tests/snes_banco_759.py build/tests/snes_banco_759.sfc && $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/apps tests/banco_emu_759.c $(BANCO_SRCS) -o build/tests/banco_emu_759_prueba && ASAN_OPTIONS=detect_leaks=0 ./build/tests/banco_emu_759_prueba comprueba build/tests/snes_banco_759.sfc   # SOMA_759_BANCO_SNES: la ROM pesada del banco hace lo que debe
	$(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/apps -Isrc/core tests/banco_caratulas_760.c src/apps/jt_caratula.c src/apps/juegoteca.c src/core/exfat.c -o build/tests/banco_caratulas_760 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/banco_caratulas_760 --comprueba 300   # SOMA_760_CARATULAS_YA: al desplazar, las caratulas no esperan al disco
	$(HOST_CC) $(TEST_CFLAGS) tests/test_fop_762.c src/apps/fop.c -o build/tests/test_fop_762 && ./build/tests/test_fop_762   # SOMA_762_MOTOR_ARCHIVOS: copiar y mover (conflictos, cancelar, sin espacio); SOMA_941_REEMPLAZO_SEGURO: reemplazar nunca pierde el original
	$(HOST_CC) $(TEST_CFLAGS) tests/test_fop_soma_762.c src/apps/fop.c src/apps/fop_soma.c src/core/unidades.c src/core/exfat.c -o build/tests/test_fop_soma_762 && ./build/tests/test_fop_soma_762   # SOMA_762_MOTOR_ARCHIVOS: sobre exFAT de verdad
	$(HOST_CC) $(TEST_CFLAGS) tests/test_fm_sel_763.c -o build/tests/test_fm_sel_763 && ./build/tests/test_fm_sel_763   # SOMA_763_SELECCION_MULTIPLE: Ctrl, Mayus, todo y teclear para saltar
	$(HOST_CC) $(TEST_CFLAGS) tests/test_fm_fecha_766.c -o build/tests/test_fm_fecha_766 && ./build/tests/test_fm_fecha_766   # SOMA_766_FECHAS: Hoy, Ayer, este ano, otro ano
	$(HOST_CC) $(TEST_CFLAGS) tests/test_fm_lote_769.c -o build/tests/test_fm_lote_769 && ./build/tests/test_fm_lote_769   # SOMA_769_RENOMBRAR_LOTE: numerar y reemplazar
	$(HOST_CC) $(TEST_CFLAGS) tests/test_fm_pestanas_770.c -o build/tests/test_fm_pestanas_770 && ./build/tests/test_fm_pestanas_770   # SOMA_770_PESTANAS: anchos, cerrar y cambiar
	$(HOST_CC) $(TEST_CFLAGS) tests/test_esc_orden_771.c -o build/tests/test_esc_orden_771 && ./build/tests/test_esc_orden_771   # SOMA_771_ESCRITORIO: a que carpeta va cada tipo
	$(HOST_CC) $(TEST_CFLAGS) tests/test_dock_772.c -o build/tests/test_dock_772 && ./build/tests/test_dock_772   # SOMA_772_DOCK: donde va, que hay bajo el raton, anadir y quitar
	$(HOST_CC) $(TEST_CFLAGS) tests/test_dock_794.c -o build/tests/test_dock_794 && ./build/tests/test_dock_794   # SOMA_794_DOCK_SOLAPA: la solapa a la derecha y pegada a los bordes, la pestana, cuando la llama el raton
	@echo "[prueba] test_filtro_695"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_filtro_695.c src/apps/emu_filtro.c -o build/tests/test_filtro_695 && ./build/tests/test_filtro_695   # SOMA_695_FILTROS: nitida, suave, lineas, CRT, LCD y pixel art
	@echo "[prueba] test_juegoteca_696"; python3 tools/juegoteca_gen.py --comprobar && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_juegoteca_696.c src/apps/juegoteca.c -o build/tests/test_juegoteca_696 && ./build/tests/test_juegoteca_696   # SOMA_696_JUEGOTECA: catalogo, reconocer ROM, coleccion
	@echo "[prueba] test_deco_731"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_731.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_731 && ./build/tests/test_deco_731   # SOMA_731_DECONSTRUCTOR: ida y vuelta de las instrucciones, PNG, un cartucho deconstruido, reconstruido identico y con cambios
	@echo "[prueba] test_deco_774"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_774.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_774 && ./build/tests/test_deco_774   # SOMA_774_DECO_COMPLETO: explorar por ramas, seguir el codigo sin ejecutarlo (bancos, tablas, despachadores) y cobertura.txt
	@echo "[prueba] test_deco_776"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_776.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_776 && ./build/tests/test_deco_776   # SOMA_776_DECO_MD_COMPLETO: la Mega Drive explorada por ramas, sus tablas de saltos, sus graficos que no se vieron y cobertura.txt
	@echo "[prueba] test_deco_887"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_887.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_887 && ./build/tests/test_deco_887   # SOMA_887_DECO_MUSICA: la prueba de sonido de la Mega Drive (el buzon del controlador, todas sus canciones y efectos)
	@echo "[prueba] test_deco_889"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_889.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_889 && ./build/tests/test_deco_889   # SOMA_889_DECO_MD_COMPRIMIDOS: los graficos de la Mega Drive con Nemesis y Kosinski (descomprimidos, editables y vueltos a comprimir)
	@echo "[prueba] test_deco_896"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_896.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_896 && ./build/tests/test_deco_896   # SOMA_896_DECO_ORIGEN: el rastreo de origen (DMA, por la RAM y una compresion desconocida)
	@echo "[prueba] test_deco_907"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_907.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_907 && ./build/tests/test_deco_907   # SOMA_907_DECO_RECORRIDO: el Deconstructor juega tambien desde tus partidas
	@echo "[prueba] test_deco_898"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_898.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_898 && ./build/tests/test_deco_898   # SOMA_898_DECO_TABLAS: la compresion del juego leida con su codigo y los trozos que dicen las tablas
	@echo "[prueba] test_deco_899"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_899.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_899 && ./build/tests/test_deco_899   # SOMA_899_DECO_SLZ: SLZ reconocido por la rutina del juego y un dibujo cambiado comprimido de nuevo
	@echo "[prueba] test_deco_900"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_900.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_900 && ./build/tests/test_deco_900   # SOMA_900_DECO_PERSONAJES: una hoja por personaje con sus cuadros, editable
	@echo "[prueba] test_deco_901"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_901.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_901 && ./build/tests/test_deco_901   # SOMA_901_DECO_IPS: el parche IPS del mod
	@echo "[prueba] test_deco_902"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_902.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_902 && ./build/tests/test_deco_902   # SOMA_902_DECO_SONIDO_RUTINA: canciones pedidas con su direccion a la rutina del juego
	@echo "[prueba] test_medida_es_890"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/core tests/test_medida_es_890.c -o build/tests/test_medida_es_890 && ./build/tests/test_medida_es_890   # SOMA_890_MEDIR_LECTURA: las cuentas de planificador lectura (media, muestra, lo que costaria todo, ms)
	@echo "[prueba] test_deco_777"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_777.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_777 && ./build/tests/test_deco_777   # SOMA_777_DECO_NES: el 6502 de ida y vuelta, un cartucho de NES deconstruido entero (ramas, tablas de rts, jmp (zp) y despachadores, parece_, cobertura) y reconstruido
	@echo "[prueba] test_deco_778"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_778.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_778 && ./build/tests/test_deco_778   # SOMA_778_DECO_SMS: el Z80 de ida y vuelta, un cartucho de Master System deconstruido entero (ramas, tablas de jp, de punteros y despachadores, parece_, la suma) y reconstruido
	@echo "[prueba] test_deco_779"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_779.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_779 && ./build/tests/test_deco_779   # SOMA_779_DECO_SNES: el 65C816 de ida y vuelta (con M y X), un cartucho LoROM deconstruido entero (el boton L explorando, tablas de jmp (tabla,x), del truco de rts y de punteros, el vector COP con rep/sep, parece_, paletas, la suma) y reconstruido
	@echo "[prueba] test_deco_780"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_780.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_780 && ./build/tests/test_deco_780   # SOMA_780_DECO_PCE: el HuC6280 de ida y vuelta, una tarjeta de PC Engine deconstruida entera (Select explorando, tablas de jmp (tabla,x), del truco de rts partida y de punteros, el vector del temporizador, sprites de 16x16, parece_, paletas, un volcado con los bits al reves) y reconstruida
	@echo "[prueba] test_deco_781"; python3 tests/gba_rom_781.py build/tests/gba_prueba_781.gba && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_781.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_781 && ./build/tests/test_deco_781 build/tests/gba_prueba_781.gba   # SOMA_781_DECO_GBA: el ARM7TDMI (ARM y Thumb) de ida y vuelta, un cartucho de GBA deconstruido entero (bx a Thumb por un literal, el switch de gcc, una tabla de punteros a funciones, la tabla de ldr pc, el boton L explorando, parece_, paletas, la comprobacion de la cabecera) y reconstruido
	@echo "[prueba] test_deco_782"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_782.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_782 && ./build/tests/test_deco_782   # SOMA_782_DECO_A26: un cartucho de 4 KB con un cuadro de verdad deconstruido entero (Select explorando, la tabla partida de jmp (zp), el vector de BRK, el jugador 0 en un PNG de 1 bit) y reconstruido, con un pixel y un byte cambiados
	@echo "[prueba] test_deco_783"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_783.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_783 && ./build/tests/test_deco_783   # SOMA_783_DECO_SG: un cartucho de SG-1000 deconstruido entero (la pausa explorando, tablas de jp, de punteros y despachadores, rst $08, parece_ de un bit, el fondo y un sprite de 16x16 del TMS9918) y reconstruido, con un byte y dos pixeles cambiados
	@echo "[prueba] test_deco_784"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_784.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_784 && ./build/tests/test_deco_784   # SOMA_784_DECO_MSX: un MegaROM de Konami deconstruido entero con C-BIOS (bancos de 8 KB en su ventana, una llamada a otro banco, la tecla M explorando, tablas, despachador, la cabecera AB, parece_, el fondo y un sprite) y reconstruido, con un byte y dos pixeles cambiados
	@echo "[prueba] test_deco_785"; python3 tests/cv_bios_704.py build/tests/cv_bios_785.rom && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_785.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_785 && ./build/tests/test_deco_785 build/tests/cv_bios_785.rom   # SOMA_785_DECO_CV: un cartucho de ColecoVision deconstruido entero con la BIOS de prueba (la cabecera con los rst y la NMI, la tecla 2 explorando, tablas, despachador, parece_, el fondo y un sprite; sin BIOS, el error) y reconstruido, con un byte y dos pixeles cambiados
	@echo "[prueba] test_deco_786"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_786.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_786 && ./build/tests/test_deco_786   # SOMA_786_DECO_A78: un SuperGame del 7800 con su cabecera deconstruido entero (las paginas de MARIA en una hoja, una llamada a otro banco, Select explorando, la tabla partida de jmp (zp), la IRQ) y reconstruido, con un pixel y un byte cambiados
	@echo "[prueba] test_deco_787"; python3 tests/ng_rom_692.py build/tests/ng_juego_787.neo build/tests/ng_bios_787.rom && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_787.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_787 && ./build/tests/test_deco_787 build/tests/ng_juego_787.neo build/tests/ng_bios_787.rom   # SOMA_787_DECO_NG: un .neo deconstruido entero con la BIOS de prueba (P del 68000 con sus tablas, el trap, la entrada USER y el boton D explorando; M del Z80; S y C en PNG; V1 en muestras/; sin BIOS, el error) y reconstruido, con un pixel de sprite y un byte cambiados
	@echo "[prueba] test_ng_1407"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_ng_1407.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_ng_1407 && ./build/tests/test_ng_1407   # SOMA_1407_NEOGEO_ENSAMBLADOR: el ensamblador de los proyectos de Neo Geo
	@echo "[prueba] test_ng_1408"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_ng_1408.c src/apps/ng_zip.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_ng_1408 && ./build/tests/test_ng_1408   # SOMA_1408_NEOGEO_PROYECTO: la plantilla, el montaje y el juego que sale, jugado
	@echo "[prueba] test_ng_1409"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_ng_1409.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_ng_1409 && ./build/tests/test_ng_1409   # SOMA_1409_NEOSCRIPT: programas, errores, lo que cuesta y fuentes estropeados
	@python3 tools/neo_plantilla_hace.py --comprueba && echo "[prueba] test_ng_1410"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_ng_1410.c src/apps/ng_zip.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_ng_1410 && ./build/tests/test_ng_1410   # SOMA_1410_NEOGEO_MOTOR: las plantillas, jugadas; los personajes, los niveles y el sonido, con sus errores
	@echo "[prueba] test_ng_1411"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1411.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1411; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1411; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1411: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_1411_NEOGEO_ESTUDIO: la ventana del estudio, pintada y manejada, con el montador y la consola de verdad
	@echo "[prueba] test_ng_1412"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1412.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1412; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1412; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1412: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_1412_NEOGEO_NIVELES: el editor de niveles, con el raton, el teclado y el mando
	@echo "[prueba] test_ng_1413"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1413.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1413; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1413; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1413: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_1413_NEOGEO_DIBUJO: los editores de dibujos y de animaciones
	@echo "[prueba] test_ng_1414"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1414.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1414; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1414; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1414: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_1414: canciones, efectos e instrumentos en el estudio
	@echo "[prueba] test_ng_1415"; $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_ng_1415.c src/apps/ng_zip.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_ng_1415 && ./build/tests/test_ng_1415   # SOMA_1415_NEOGEO_PARTIDA: dos jugadores, menus, escenas, idiomas, tarjeta
	@echo "[prueba] test_ng_1416"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1416.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1416; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1416; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1416: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_1416: escenas, textos, idiomas y creditos en el estudio
	@echo "[prueba] test_ng_1417"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1417.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1417; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1417; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1417: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_1417: el explorador, las partidas grabadas y las demostraciones
	@echo "[prueba] test_ng_1418"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1418.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1418; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1418; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1418: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_1418: el ayudante del estudio, con un modelo de mentira
	@echo "[prueba] test_ng_1419"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1419.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1419; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1419; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1419: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # el juego por dentro: lo que tarda, las variables y pararse en una linea
	@echo "[prueba] test_ng_1420"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1420.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1420; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1420; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1420: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # El faro dormido: un juego entero, y la lista del cartucho
	@echo "[prueba] test_ng_1421"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1421.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1421; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1421; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1421: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # la ROM de calibracion, y desmontar un juego entero
	@echo "[prueba] test_ng_1422"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1422.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1422; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1422; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1422: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # el cielo y las ondas linea a linea, las copias y el paso a paso
	@echo "[prueba] test_ng_1423"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1423.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1423; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1423; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1423: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # el puzle y la lucha, jugados por la prueba
	@echo "[prueba] test_ng_1424"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1424.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1424; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1424; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1424: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # lo que gasta el motor, con un tope por nivel
	@echo "[prueba] test_ng_1425"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1425.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1425; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1425; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1425: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # Neo Geo: las cajas de cada dibujo y los personajes de mas de 15 colores
	@echo "[prueba] test_ng_1426"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1426.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1426; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1426; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1426: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # Neo Geo: ir paso a paso, vigilar una variable y el video por dentro
	@echo "[prueba] test_ng_1427"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1427.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1427; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1427; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1427: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # Neo Geo: zonas del nivel en las que, al entrar, pasa algo
	@echo "[prueba] test_ng_1428"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1428.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1428; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1428; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1428: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # Neo Geo: los luchadores del juego de lucha son personajes, con sus cajas en el editor
	@echo "[prueba] test_ng_1429"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1429.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1429; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1429; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1429: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # Neo Geo: el depurador del estudio, con ordenes de la Terminal
	@echo "[prueba] test_ng_1430"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1430.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1430; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1430; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1430: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # Neo Geo: comparar dos versiones de un juego con las mismas partidas
	@echo "[prueba] test_ng_1431"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1431.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1431; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1431; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1431: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # Neo Geo: traer musica de un MIDI y el ritmo con decimales
	@echo "[prueba] test_ng_1432"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1432.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1432; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1432; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1432: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # Neo Geo: el suelo en perspectiva, cada linea a su velocidad
	@echo "[prueba] test_ng_1434"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1434.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1434; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1434; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1434: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # Neo Geo: un juego desmontado, en el estudio
	@echo "[prueba] test_ng_1435"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1435.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1435; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1435; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1435: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # Neo Geo: las teclas de funcion del estudio
	@echo "[prueba] test_ng_1436"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1436.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1436; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1436; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1436: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # Neo Geo: encoger los sprites
	@echo "[prueba] test_ng_1437"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1437.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1437; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1437; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1437: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # Neo Geo: el editor de golpes de la lucha y su motor
	@echo "[prueba] test_ng_1438"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1438.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1438; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1438; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1438: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # Neo Geo: rampas y capa de delante en los niveles
	@echo "[prueba] test_ng_1439"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1439.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1439; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1439; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1439: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # Neo Geo: buscar, ir y cambiar nombres en todo el proyecto
	@echo "[prueba] test_ng_1440"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1440.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1440; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1440; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1440: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # Neo Geo: sugerencias y ayuda al escribir codigo
	@echo "[prueba] test_ng_1441"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1441.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1441; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1441; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1441: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # musicas y voces largas desde un WAV (ADPCM-B)
	@echo "[prueba] test_ng_1442"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1442.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1442; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1442; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1442: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # sonidos en los cuadros de las animaciones
	@echo "[prueba] test_ng_1443"; if $(HOST_CC) -std=gnu11 -O1 -g -w $(NEOEST_FL) tests/test_ng_1443.c $(NEOEST_SRCS) -lm -o build/tests/test_ng_1443; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ng_1443; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ng_1443: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # el editor del marcador
	@echo "[prueba] test_deco_788"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_788.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_788 && ./build/tests/test_deco_788   # SOMA_788_DECO_WS: un cartucho de WonderSwan de 4 bancos hecho con el ensamblador del V30MZ, deconstruido entero (la llamada lejos al banco 1, su tabla de saltos con dos pasos sin ejecutar, el salto que nunca se da, la cruz Y explorando, las casillas del banco 0 en PNG, la cabecera y su suma) y reconstruido, con un pixel y un byte cambiados (la suma se rehace)
	@echo "[prueba] test_deco_789"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_789.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_789 && ./build/tests/test_deco_789   # SOMA_789_DECO_LYNX: un .lnx con el cargador de cc65 y un programa hecho con el ensamblador del 65SC02, deconstruido entero (los trozos que se copian a la RAM, el que se lee a mano a $3000, la tabla de jmp ($1234,x) con un paso sin ejecutar, Opcion 2 explorando, el sprite empaquetado en PNG con sus bytes de verdad, el cargador descifrado) y reconstruido, con un pixel del sprite (se vuelve a empaquetar) y un byte cambiados
	@echo "[prueba] test_deco_790"; python3 tests/s32x_rom_711.py build/tests/s32x_790.32x && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_790.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_790 && ./build/tests/test_deco_790 build/tests/s32x_790.32x   # SOMA_790_DECO_32X: el cartucho de prueba del 32X deconstruido entero (la 68000 en $000400 y $880000, los SH-2 en la SDRAM con sus cargas relativas a pc y las rutinas que se llaman con jsr @rn) y reconstruido, con un cambio en cada procesador y la suma rehecha
	@echo "[prueba] test_deco_791"; python3 tests/c64_prueba_744.py build/tests/c64_791 && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_791.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_791 && ./build/tests/test_deco_791 build/tests/c64_791/kernal_744.rom   # SOMA_791_DECO_C64: un .crt hecho con el ensamblador del 6502, con el KERNAL de prueba, deconstruido entero (el codigo del cartucho, el sprite y los caracteres que copia a la RAM en PNG, izquierda y disparo explorando, el salto que nunca se da) y reconstruido, con un pixel del sprite y un byte cambiados; sin KERNAL, el error
	@echo "[prueba] test_deco_792"; python3 tests/cpc_prueba_736.py build/tests/cpc_792 && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_792.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_792 && ./build/tests/test_deco_792 build/tests/cpc_792/prueba_736.sna build/tests/cpc_792/sistema_736.rom   # SOMA_792_DECO_CPC: la instantanea de prueba del CPC deconstruida (el Z80 en $4000) y reconstruida, con un byte cambiado; sin la ROM del sistema, el error
	@echo "[prueba] test_deco_793"; python3 tests/ngp_rom_713.py build/tests/ngp_793.ngc && $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_793.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_793 && ./build/tests/test_deco_793 build/tests/ngp_793.ngc   # SOMA_793_DECO_NGP: el TLCS-900/H con 300.000 instrucciones al azar (vuelven a sus bytes) y el cartucho de prueba de la Neo Geo Pocket deconstruido (el codigo en $200040, las etiquetas de los saltos) y reconstruido, con un byte cambiado
	@echo "[prueba] test_deco_734"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_734.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_734 && ./build/tests/test_deco_734   # SOMA_734_DECONSTRUCTOR_MD: el 68000 de ida y vuelta, un cartucho de Mega Drive deconstruido, reconstruido identico y con cambios
	@echo "[prueba] test_deco_1433"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Isrc/core -Itests tests/test_deco_1433.c $(DECO_SRCS) $(DECO_NES_EMU) src/apps/gb.c src/apps/dmg_son.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c src/apps/arc_inflate.c src/core/png_enc.c src/core/tlscrypto.c src/core/crypto.c -lm -o build/tests/test_deco_1433 && ./build/tests/test_deco_1433   # SOMA_1433_DECO_CORTOS: las direcciones cortas del 68000 en la ROM, con su etiqueta y de ida y vuelta
	@echo "[prueba] test_gestor_733"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps -Itests tests/test_gestor_733.c src/apps/gestor_desc.c -o build/tests/test_gestor_733 && ./build/tests/test_gestor_733   # SOMA_733_GESTOR_DESCARGAS: el motor (trozos, pausa, apagar y seguir, sin trozos, errores, nombres)
	@echo "[prueba] test_gestor_app_733"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -DWEB_HOST_TEST -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_gestor_app_733.c src/apps/gestor_desc.c src/core/png_enc.c src/ui/textfield.c tests/layhost/fbhost.c src/apps/web_font.c src/ui/soma_fonts.c -lm -o build/tests/test_gestor_app_733; then ./build/tests/test_gestor_app_733; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_gestor_app_733: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)): SE OMITE"; fi   # SOMA_733: la ventana del Gestor de descargas; SOMA_756_CI_MAC_GESTOR: en el Mac se omite (fuentes con secciones ELF)
	@echo "[prueba] test_m3d_813"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -DWEB_HOST_TEST -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_m3d_813.c tests/stubs_selector.c src/apps/m3d.c src/apps/m3d_vista.c src/apps/m3d_ia.c src/core/png_enc.c src/ui/textfield.c tests/layhost/fbhost.c src/apps/web_font.c src/ui/soma_fonts.c -lm -o build/tests/test_m3d_813; then ./build/tests/test_m3d_813; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_m3d_813: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)): SE OMITE"; fi   # SOMA_813_MODELADO_3D: el modelo, la vista, la IA (modelo de mentira) y la ventana pintada
	@echo "[prueba] juegoteca_auditoria_730"; python3 tools/juegoteca_auditoria.py --comprobar   # SOMA_730_SINOPSIS: ninguna sinopsis incompleta y ninguna consola por debajo de las que tiene
	@echo "[prueba] test_jugador_726"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/agent -Isrc/apps -Itests tests/test_jugador_726.c src/agent/jugador.c src/apps/juegoteca.c -o build/tests/test_jugador_726 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_jugador_726   # SOMA_726_JUGADOR: el agente que lanza videojuegos (lo que se pide y el titulo)
	@echo "[prueba] test_mdpy_723"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_mdpy_723.c src/apps/mdpy.c src/apps/mdpy_ref.c src/apps/md_core.c src/apps/md_m68k.c src/apps/md_z80.c src/apps/md_vdp.c src/apps/md_son.c -lm -o build/tests/test_mdpy_723 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_mdpy_723   # SOMA_723_CREADOR_MD: el Python de la Mega Drive
	$(HOST_CC) $(TEST_CFLAGS) tests/test_coder_md_723.c src/apps/coder_core.c src/apps/mdpy_ref.c src/apps/mdpy.c src/apps/coder_estructura.c tests/stubs_common.c tests/stubs_lang.c src/lang/lang.c src/lang/vm.c src/lang/lexer.c -o build/tests/test_coder_md_723 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_coder_md_723   # SOMA_723: el Programador escribe juegos de Mega Drive
	@echo "[prueba] test_caratula_698"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/apps tests/test_caratula_698.c src/apps/jt_caratula.c src/apps/juegoteca.c -o build/tests/test_caratula_698 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_caratula_698   # SOMA_698_CARATULAS: indice, cache que no bloquea, reduccion y descargas de libretro
	@echo "[prueba] test_mandos_382"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/core tests/test_mandos_382.c src/core/mandos.c -o build/tests/test_mandos_382 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_mandos_382   # SOMA_382_MANDOS: descriptores HID, Xbox 360 y One, perfiles, captura y guardado
	@echo "[prueba] test_mate_373"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/mate_cli_373.c src/apps/mate.c src/apps/mate_num.c src/apps/mate_expr.c src/apps/mate_alg.c src/apps/mate_cal.c src/apps/hoja_core.c src/apps/web_f64.c -lpthread -o build/tests/mate_cli && python3 tests/test_mate_373.py build/tests/mate_cli && python3 tests/fuzz_mate_373.py build/tests/mate_cli 40   # SOMA_373_MATEMATICO: el motor contra sympy (casos escogidos y aleatorios)
	@echo "[prueba] test_mate_hoja_373"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_mate_hoja_373.c src/apps/mate.c src/apps/mate_num.c src/apps/mate_expr.c src/apps/mate_alg.c src/apps/mate_cal.c src/apps/hoja_core.c src/apps/web_f64.c -o build/tests/test_mate_hoja_373 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_mate_hoja_373   # SOMA_373_MATEMATICO: MATE() en la hoja y las funciones de la hoja en el motor
	@echo "[prueba] test_matematico_373"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc/apps -Isrc/core -Isrc/agent tests/test_matematico_373.c src/agent/matematico.c src/apps/mate.c src/apps/mate_num.c src/apps/mate_expr.c src/apps/mate_alg.c src/apps/mate_cal.c src/apps/hoja_core.c src/apps/web_f64.c -o build/tests/test_matematico_373 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_matematico_373   # SOMA_373_MATEMATICO: el agente (calculo directo y el modelo guionizado pidiendo cada cuenta al motor)
	@echo "[prueba] test_problema_464"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_problema_464.c src/apps/problema.c src/apps/magnitudes.c src/apps/mate_tex.c src/apps/mate.c src/apps/mate_num.c src/apps/mate_expr.c src/apps/mate_alg.c src/apps/mate_cal.c src/apps/hoja_core.c src/apps/web_f64.c -o build/tests/test_problema_464 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_problema_464   # SOMA_464_PROBLEMAS: el resolutor por fases (la IA dirige, la calculadora calcula) y las formulas en LaTeX
	@echo "[prueba] test_problema_465"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_problema_465.c src/apps/problema.c src/apps/magnitudes.c src/apps/mate_tex.c src/apps/tex.c src/apps/mate.c src/apps/mate_num.c src/apps/mate_expr.c src/apps/mate_alg.c src/apps/mate_cal.c src/apps/hoja_core.c src/apps/web_f64.c -o build/tests/test_problema_465 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_problema_465   # SOMA_465_PROBLEMAS_MAQUETA: graficas y figuras del problema y el documento LaTeX (lo maqueta tex.c sin errores)
	@echo "[prueba] test_unidades_466"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_unidades_466.c src/apps/problema.c src/apps/magnitudes.c src/apps/mate_tex.c src/apps/mate.c src/apps/mate_num.c src/apps/mate_expr.c src/apps/mate_alg.c src/apps/mate_cal.c src/apps/hoja_core.c src/apps/web_f64.c -o build/tests/test_unidades_466 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_unidades_466   # SOMA_466_UNIDADES: analisis dimensional (unidades como las escriben los modelos, la de cada formula) y el resolutor devolviendo el paso que no cuadra
	@echo "[prueba] test_wiki_exfat_535"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Itests/host_inc -Isrc -Isrc/core tests/test_exfat_cadena_535.c src/core/exfat.c -o build/tests/test_exfat_cadena_535 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_exfat_cadena_535   # SOMA_535_WIKI_PC: lecturas al azar en archivos con cadena en la FAT
	@echo "[prueba] test_exfat_bloques_892"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Itests/host_inc -Isrc -Isrc/core tests/test_exfat_bloques_892.c src/core/exfat.c -o build/tests/test_exfat_bloques_892 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_exfat_bloques_892   # SOMA_892_EXFAT_BLOQUES: carpetas y FAT a bloques, sin perder la coherencia
	@echo "[prueba] test_exfat_indice_893"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Itests/host_inc -Isrc -Isrc/core tests/test_exfat_indice_893.c src/core/exfat.c -o build/tests/test_exfat_indice_893 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_exfat_indice_893   # SOMA_893_EXFAT_INDICE: el indice de nombres de las carpetas, al dia
	@echo "[prueba] test_exfat_aldia_1232"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Itests/host_inc -Isrc -Isrc/core tests/test_exfat_aldia_1232.c src/core/exfat.c -o build/tests/test_exfat_aldia_1232 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_exfat_aldia_1232   # SOMA_1232_EXFAT_AL_DIA: el indice se pone al dia al crear y borrar, y un error de escritura no hace desaparecer archivos
	@echo "[prueba] test_calc_problema_464"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -DWEB_HOST_TEST -Itests/stubs_textos -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_calc_problema_464.c tests/stubs_fb_nada.c src/apps/problema.c src/apps/magnitudes.c src/apps/mate_tex.c src/apps/chat_md.c src/apps/tex.c src/apps/mate.c src/apps/mate_num.c src/apps/mate_expr.c src/apps/mate_alg.c src/apps/mate_cal.c src/apps/hoja_core.c src/apps/web_f64.c src/core/png_enc.c src/ui/textfield.c tests/layhost/fbhost.c src/apps/web_font.c src/ui/soma_fonts.c -lm -o build/tests/test_calc_problema_464; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_calc_problema_464; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_calc_problema_464: no compila en este equipo: SE OMITE"; fi   # SOMA_464_PROBLEMAS: el modo Problemas pintado (fases, cuaderno con formulas, en directo)
	@echo "[prueba] test_calc_373"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -DWEB_HOST_TEST -Itests/stubs_textos -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_calc_373.c tests/stubs_fb_nada.c src/apps/mate.c src/apps/problema.c src/apps/magnitudes.c src/apps/mate_tex.c src/apps/chat_md.c src/apps/tex.c src/apps/mate_num.c src/apps/mate_expr.c src/apps/mate_alg.c src/apps/mate_cal.c src/apps/hoja_core.c src/apps/web_f64.c src/core/png_enc.c src/ui/textfield.c tests/layhost/fbhost.c src/apps/web_font.c src/ui/soma_fonts.c -lm -o build/tests/test_calc_373; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_calc_373; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_calc_373: no compila en este equipo: SE OMITE"; fi   # SOMA_373_MATEMATICO: la calculadora pintada de verdad
	@echo "[prueba] test_mate_tiempo_374"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_mate_tiempo_374.c src/apps/mate.c src/apps/mate_num.c src/apps/mate_expr.c src/apps/mate_alg.c src/apps/mate_cal.c src/apps/hoja_core.c src/apps/web_f64.c -o build/tests/test_mate_tiempo_374 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_mate_tiempo_374   # SOMA_374_PRUEBAS_RAPIDAS: limite de tiempo del motor y enteros enormes
	@echo "[prueba] test_graf_agente_376"; $(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc/apps -Isrc/core -Isrc/agent tests/test_graf_agente_376.c src/agent/matematico.c src/apps/mate.c src/apps/mate_num.c src/apps/mate_expr.c src/apps/mate_alg.c src/apps/mate_cal.c src/apps/hoja_core.c src/apps/web_f64.c -o build/tests/test_graf_agente_376 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_graf_agente_376   # SOMA_376_GRAFICAS: el analisis del motor y "dibuja x^2 - 4" desde el orbe
	@echo "[prueba] test_graf_376"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -DWEB_HOST_TEST -Itests/stubs_textos -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_graf_376.c tests/stubs_fb_nada.c src/apps/mate.c src/apps/problema.c src/apps/magnitudes.c src/apps/mate_tex.c src/apps/chat_md.c src/apps/tex.c src/apps/mate_num.c src/apps/mate_expr.c src/apps/mate_alg.c src/apps/mate_cal.c src/apps/hoja_core.c src/apps/web_f64.c src/core/png_enc.c src/ui/textfield.c tests/layhost/fbhost.c src/apps/web_font.c src/ui/soma_fonts.c -lm -o build/tests/test_graf_376; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_graf_376; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_graf_376: no compila en este equipo: SE OMITE"; fi   # SOMA_376_GRAFICAS: las graficas de la calculadora (historial, modo Grafica, zoom, arrastrar)
	@echo "[prueba] test_ntfs_408"; HOST_CC="$(HOST_CC)" HOST_REF="$(HOST_REF)" python3 tests/test_ntfs_408.py   # SOMA_408_NTFS: el lector de NTFS contra volumenes de mkntfs/ntfs-3g o la imagen guardada
	@echo "[prueba] test_ext4_409"; HOST_CC="$(HOST_CC)" HOST_REF="$(HOST_REF)" python3 tests/test_ext4_409.py   # SOMA_409_EXT4: el lector de ext2/3/4 contra volumenes de mke2fs/debugfs/e2fsck o la imagen guardada
	@echo "[prueba] test_ia_equipo_410"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_ia_equipo_410.c src/agent/llm_proto.c -o build/tests/test_ia_equipo_410 && ./build/tests/test_ia_equipo_410 && python3 tests/test_ia_equipo_410.py   # SOMA_410_IA_EQUIPO: IA.TXT, diagnostico y el lanzador preparado por SSH
	@echo "[prueba] test_dns_ip_411"; $(HOST_CC) -std=gnu11 -O1 $(TEST_WARN) -g -fsanitize=address,undefined -fno-sanitize-recover=undefined $(if $(filter 1,$(STRICT)),-Werror) -Itests/stubs_dns_411 -Isrc/net tests/test_dns_ip_411.c src/net/dns.c -o build/tests/test_dns_ip_411 && ./build/tests/test_dns_ip_411   # SOMA_411_DNS_IP: una IP escrita no se pregunta al DNS
	@echo "[prueba] test_ia_ssh_412"; HOST_CC="$(HOST_CC)" HOST_REF="$(HOST_REF)" python3 tests/test_ia_ssh_412.py   # SOMA_412_IA_SSH: la orden que sube e instala el lanzador, ejecutada de verdad con sh
	@echo "[prueba] test_ia_seppia_537"; python3 tests/test_seppia_537.py   # SOMA_536_SEPPIA, SOMA_537_SEPPIA_1M: Seppia (Qwen4-35B-A3B, 1M de contexto) por defecto, en el lanzador y en ejecutar.py
	@echo "[prueba] test_minero_413"; HOST_CC="$(HOST_CC)" HOST_REF="$(HOST_REF)" python3 tests/test_minero_413.py   # SOMA_413_MINERO: leer los cuatro sistemas de archivos y copiar con sectores malos, sin sitio, cancelando
	@echo "[prueba] test_minero_416"; HOST_CC="$(HOST_CC)" HOST_REF="$(HOST_REF)" python3 tests/test_minero_416.py   # SOMA_416_MINERO: imagen de disco con sectores malos, cortada y seguida, mapas rotos; exfat_pwrite
	@echo "[prueba] test_minero_417"; HOST_CC="$(HOST_CC)" HOST_REF="$(HOST_REF)" python3 tests/test_minero_417.py   # SOMA_417_MINERO: borrados de NTFS, FAT y exFAT, recuperados iguales; imagenes estropeadas
	@echo "[prueba] test_minero_418"; HOST_CC="$(HOST_CC)" HOST_REF="$(HOST_REF)" python3 tests/test_minero_418.py   # SOMA_418_MINERO: fotos, documentos y videos encontrados por su firma, enteros
	@echo "[prueba] test_minero_419"; HOST_CC="$(HOST_CC)" HOST_REF="$(HOST_REF)" python3 tests/test_minero_419.py   # SOMA_419_MINERO: lo copiado conserva la fecha del original
	@echo "[prueba] test_ext4w_420"; HOST_CC="$(HOST_CC)" HOST_REF="$(HOST_REF)" python3 tests/test_ext4w_420.py   # SOMA_420_EXT4W: escribir en ext4, comprobado con e2fsck -fn y debugfs
	@echo "[prueba] test_ext4w_422"; HOST_CC="$(HOST_CC)" HOST_REF="$(HOST_REF)" python3 tests/test_ext4w_422.py   # SOMA_422_EXT4W: borrar cualquier cosa de un ext4 de Linux, con e2fsck -fn
	@echo "[prueba] test_minero_424"; HOST_CC="$(HOST_CC)" HOST_REF="$(HOST_REF)" python3 tests/test_minero_424.py   # SOMA_424_MINERO: mas tipos al buscar por firmas
	@echo "[prueba] test_minero_425"; HOST_CC="$(HOST_CC)" HOST_REF="$(HOST_REF)" python3 tests/test_minero_425.py   # SOMA_425_MINERO: por firmas solo en lo libre (ext4, NTFS, FAT, exFAT)
	@echo "[prueba] test_ntfsw_428"; HOST_CC="$(HOST_CC)" HOST_REF="$(HOST_REF)" python3 tests/test_ntfsw_428.py   # SOMA_428_NTFSW: escribir en NTFS, comprobado con ntfs-3g (ntfsfix, ntfsresize, ntfscat) y tests/ntfs_revisa.py
	@echo "[prueba] test_docgui_368"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -DWEB_HOST_TEST -Itests/stubs_textos -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_docgui_368.c tests/stubs_selector.c tests/stubs_fb_nada.c src/apps/doc.c src/apps/doc_core.c src/apps/doc_fmt.c src/apps/doc_fmt_lee.c src/apps/hoja_zip.c src/apps/hoja_zip_lee.c src/apps/web_f64.c src/apps/web_inflate.c src/core/png_enc.c src/core/pdfw.c src/ui/textfield.c tests/layhost/fbhost.c tests/stubs_textos/wimg_host.c src/apps/web_font.c src/ui/soma_fonts.c src/apps/ortografia.c tests/stubs_textos/ort_host.c tests/stubs_textos/layout_host.c -lm -o build/tests/test_docgui_368; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_docgui_368; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_docgui_368: no compila en este equipo: SE OMITE"; fi   # SOMA_368_DOCUMENTOS: la ventana pintada de verdad
	@echo "[prueba] test_docgui_431"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -DWEB_HOST_TEST -Itests/stubs_textos -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_docgui_431.c tests/stubs_selector.c tests/stubs_fb_nada.c src/apps/doc.c src/apps/doc_core.c src/apps/doc_fmt.c src/apps/doc_fmt_lee.c src/apps/hoja_zip.c src/apps/hoja_zip_lee.c src/apps/web_f64.c src/apps/web_inflate.c src/core/png_enc.c src/core/pdfw.c src/ui/textfield.c tests/layhost/fbhost.c tests/stubs_textos/wimg_host.c src/apps/web_font.c src/ui/soma_fonts.c src/apps/ortografia.c tests/stubs_textos/ort_host.c tests/stubs_textos/layout_host.c -lm -o build/tests/test_docgui_431; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_docgui_431; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_docgui_431: no compila en este equipo: SE OMITE"; fi   # SOMA_431_FORMATO: el formato de caracter en la ventana
	@echo "[prueba] test_docgui_439"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -DWEB_HOST_TEST -Itests/stubs_textos -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_docgui_439.c tests/stubs_selector.c tests/stubs_fb_nada.c src/apps/doc.c src/apps/doc_core.c src/apps/doc_fmt.c src/apps/doc_fmt_lee.c src/apps/hoja_zip.c src/apps/hoja_zip_lee.c src/apps/web_f64.c src/apps/web_inflate.c src/core/png_enc.c src/core/pdfw.c src/ui/textfield.c tests/layhost/fbhost.c tests/stubs_textos/wimg_host.c src/apps/web_font.c src/ui/soma_fonts.c src/apps/ortografia.c tests/stubs_textos/ort_host.c tests/stubs_textos/layout_host.c -lm -o build/tests/test_docgui_439; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_docgui_439; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_docgui_439: no compila en este equipo: SE OMITE"; fi   # SOMA_439_PARRAFO: el formato de parrafo y la regla en la ventana
	@echo "[prueba] test_docgui_440"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -D_GNU_SOURCE -DWEB_HOST_TEST -Itests/stubs_textos -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_docgui_440.c tests/stubs_selector.c tests/stubs_fb_nada.c src/apps/doc.c src/apps/doc_core.c src/apps/doc_fmt.c src/apps/doc_fmt_lee.c src/apps/hoja_zip.c src/apps/hoja_zip_lee.c src/apps/web_f64.c src/apps/web_inflate.c src/core/png_enc.c src/core/pdfw.c src/ui/textfield.c tests/layhost/fbhost.c tests/stubs_textos/wimg_host.c src/apps/web_font.c src/ui/soma_fonts.c src/apps/ortografia.c tests/stubs_textos/ort_host.c tests/stubs_textos/layout_host.c -lm -o build/tests/test_docgui_440; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_docgui_440; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_docgui_440: no compila en este equipo: SE OMITE"; fi   # SOMA_440_PAGINA: el panel de pagina, el encabezado y el pie en su sitio, los campos, el PDF y la orden textos pagina
	@echo "[prueba] test_docgui_444"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -D_GNU_SOURCE -DWEB_HOST_TEST -Itests/stubs_textos -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_docgui_444.c tests/stubs_selector.c tests/stubs_fb_nada.c src/apps/doc.c src/apps/doc_core.c src/apps/doc_fmt.c src/apps/doc_fmt_lee.c src/apps/hoja_zip.c src/apps/hoja_zip_lee.c src/apps/web_f64.c src/apps/web_inflate.c src/core/png_enc.c src/core/pdfw.c src/ui/textfield.c tests/layhost/fbhost.c tests/stubs_textos/wimg_host.c src/apps/web_font.c src/ui/soma_fonts.c src/apps/ortografia.c tests/stubs_textos/ort_host.c tests/stubs_textos/layout_host.c -lm -o build/tests/test_docgui_444; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_docgui_444; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_docgui_444: no compila en este equipo: SE OMITE"; fi   # SOMA_444_TABLAS: el boton Tabla y su rejilla, Tab entre celdas, flechas por columnas, el panel, arrastrar columnas, el encabezado repetido, copiar y pegar, ODT y DOCX
	@echo "[prueba] test_docgui_445"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -D_GNU_SOURCE -DWEB_HOST_TEST -Itests/stubs_textos -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_docgui_445.c tests/stubs_selector.c tests/stubs_fb_nada.c src/apps/doc.c src/apps/doc_core.c src/apps/doc_fmt.c src/apps/doc_fmt_lee.c src/apps/hoja_zip.c src/apps/hoja_zip_lee.c src/apps/web_f64.c src/apps/web_inflate.c src/core/png_enc.c src/core/pdfw.c src/ui/textfield.c tests/layhost/fbhost.c tests/stubs_textos/wimg_host.c src/apps/web_font.c src/ui/soma_fonts.c src/apps/ortografia.c tests/stubs_textos/ort_host.c tests/stubs_textos/layout_host.c -lm -o build/tests/test_docgui_445; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_docgui_445; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_docgui_445: no compila en este equipo: SE OMITE"; fi   # SOMA_445_IMAGENES: insertar imagenes (la barra), elegir, la esquina, los tamanos, copiar y pegar, el PDF, ODT y DOCX
	@echo "[prueba] test_docgui_454"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -D_GNU_SOURCE -DWEB_HOST_TEST -Itests/stubs_textos -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_docgui_454.c tests/stubs_selector.c tests/stubs_fb_nada.c src/apps/doc.c src/apps/doc_core.c src/apps/doc_fmt.c src/apps/doc_fmt_lee.c src/apps/hoja_zip.c src/apps/hoja_zip_lee.c src/apps/web_f64.c src/apps/web_inflate.c src/core/png_enc.c src/core/pdfw.c src/ui/textfield.c tests/layhost/fbhost.c tests/stubs_textos/wimg_host.c src/apps/web_font.c src/ui/soma_fonts.c src/apps/ortografia.c tests/stubs_textos/ort_host.c tests/stubs_textos/layout_host.c -lm -o build/tests/test_docgui_454; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_docgui_454; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_docgui_454: no compila en este equipo: SE OMITE"; fi   # SOMA_454_ORTOGRAFIA: el subrayado rojo, las sugerencias, anadir, omitir, la siguiente, lo que no se revisa y lo que tarda
	@echo "[prueba] test_docgui_455"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -D_GNU_SOURCE -DWEB_HOST_TEST -Itests/stubs_textos -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_docgui_455.c tests/stubs_selector.c tests/stubs_fb_nada.c src/apps/doc.c src/apps/doc_core.c src/apps/doc_fmt.c src/apps/doc_fmt_lee.c src/apps/hoja_zip.c src/apps/hoja_zip_lee.c src/apps/web_f64.c src/apps/web_inflate.c src/core/png_enc.c src/core/pdfw.c src/ui/textfield.c tests/layhost/fbhost.c tests/stubs_textos/wimg_host.c src/apps/web_font.c src/ui/soma_fonts.c src/apps/ortografia.c tests/stubs_textos/ort_host.c tests/stubs_textos/layout_host.c -lm -o build/tests/test_docgui_455; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_docgui_455; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_docgui_455: no compila en este equipo: SE OMITE"; fi   # SOMA_455_VINCULOS: Ctrl+K, editar, quitar, al escribir, Ctrl+clic, el menu, el pie y el PDF
	@echo "[prueba] test_docgui_456"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -D_GNU_SOURCE -DWEB_HOST_TEST -Itests/stubs_textos -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_docgui_456.c tests/stubs_selector.c tests/stubs_fb_nada.c src/apps/doc.c src/apps/doc_core.c src/apps/doc_fmt.c src/apps/doc_fmt_lee.c src/apps/hoja_zip.c src/apps/hoja_zip_lee.c src/apps/web_f64.c src/apps/web_inflate.c src/core/png_enc.c src/core/pdfw.c src/ui/textfield.c tests/layhost/fbhost.c tests/stubs_textos/wimg_host.c src/apps/web_font.c src/ui/soma_fonts.c src/apps/ortografia.c tests/stubs_textos/ort_host.c tests/stubs_textos/layout_host.c -lm -o build/tests/test_docgui_456; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_docgui_456; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_docgui_456: no compila en este equipo: SE OMITE"; fi   # SOMA_456_INDICE: el boton Indice, Ctrl+clic, actualizar, el PDF al dia, la orden
	@echo "[prueba] test_docgui_457"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -D_GNU_SOURCE -DWEB_HOST_TEST -Itests/stubs_textos -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_docgui_457.c tests/stubs_selector.c tests/stubs_fb_nada.c src/apps/doc.c src/apps/doc_core.c src/apps/doc_fmt.c src/apps/doc_fmt_lee.c src/apps/hoja_zip.c src/apps/hoja_zip_lee.c src/apps/web_f64.c src/apps/web_inflate.c src/core/png_enc.c src/core/pdfw.c src/ui/textfield.c tests/layhost/fbhost.c tests/stubs_textos/wimg_host.c src/apps/web_font.c src/ui/soma_fonts.c src/apps/ortografia.c tests/stubs_textos/ort_host.c tests/stubs_textos/layout_host.c -lm -o build/tests/test_docgui_457; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_docgui_457; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_docgui_457: no compila en este equipo: SE OMITE"; fi   # SOMA_457_MAQUETA: el Maquetador dentro del procesador (la vista, crear con IA, sus botones, abrir .tex y .html, el menu)
	@echo "[prueba] test_docgui_458"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -D_GNU_SOURCE -DWEB_HOST_TEST -Itests/stubs_textos -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_docgui_458.c tests/stubs_selector.c tests/stubs_fb_nada.c src/apps/doc.c src/apps/doc_core.c src/apps/doc_fmt.c src/apps/doc_fmt_lee.c src/apps/hoja_zip.c src/apps/hoja_zip_lee.c src/apps/web_f64.c src/apps/web_inflate.c src/core/png_enc.c src/core/pdfw.c src/ui/textfield.c tests/layhost/fbhost.c tests/stubs_textos/wimg_host.c src/apps/web_font.c src/ui/soma_fonts.c src/apps/ortografia.c tests/stubs_textos/ort_host.c tests/stubs_textos/layout_host.c -lm -o build/tests/test_docgui_458; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_docgui_458; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_docgui_458: no compila en este equipo: SE OMITE"; fi   # SOMA_458_CONVIERTE: convertir en la ventana (maquetar en HTML y LaTeX, convertir en editable con sus imagenes, los nombres, abrir un .html)
	@echo "[prueba] test_docgui_459"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -D_GNU_SOURCE -DWEB_HOST_TEST -Itests/stubs_textos -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_docgui_459.c tests/stubs_selector.c tests/stubs_fb_nada.c src/apps/doc.c src/apps/doc_core.c src/apps/doc_fmt.c src/apps/doc_fmt_lee.c src/apps/hoja_zip.c src/apps/hoja_zip_lee.c src/apps/web_f64.c src/apps/web_inflate.c src/core/png_enc.c src/core/pdfw.c src/ui/textfield.c tests/layhost/fbhost.c tests/stubs_textos/wimg_host.c src/apps/web_font.c src/ui/soma_fonts.c src/apps/ortografia.c tests/stubs_textos/ort_host.c tests/stubs_textos/layout_host.c -lm -o build/tests/test_docgui_459; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_docgui_459; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_docgui_459: no compila en este equipo: SE OMITE"; fi   # SOMA_459_NOTAS: las notas en la ventana (insertar, escribir, el pie de la pagina, clics, deshacer, guardar, PDF, textos nota)
	@echo "[prueba] test_arc_gui_460"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -DWEB_HOST_TEST -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_arc_gui_460.c tests/stubs_selector.c tests/stubs_fb_nada.c src/apps/arc.c src/apps/arc_motor.c src/apps/arc_core.c src/apps/arc_ops.c src/apps/arc_inflate.c src/apps/arc_deflate.c src/apps/arc_flujos.c src/apps/arc_util.c src/apps/arc_7z.c src/apps/arc_rar.c src/apps/arc_rardec.c src/apps/arc_ppmd.c src/apps/arc_vdec.c src/apps/arc_lzma.c src/apps/arc_bz2.c src/apps/zstd_dec.c src/core/tlscrypto.c src/core/crypto.c src/core/png_enc.c src/ui/textfield.c tests/layhost/fbhost.c src/apps/web_font.c src/ui/soma_fonts.c -lm -lpthread -o build/tests/test_arc_gui_460; then ASAN_OPTIONS=$(ASAN_FUGAS) ./build/tests/test_arc_gui_460; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_arc_gui_460: no compila en este equipo: SE OMITE"; fi   # SOMA_460_COMPRESOR: la ventana y la capa del sistema sobre una unidad falsa (crear con contrasena, abrir, navegar, extraer, probar, cancelar)
	@echo "[prueba] test_ortografia_454"; $(HOST_CC) $(TEST_CFLAGS) -O2 -Isrc/apps tests/test_ortografia_454.c src/apps/ortografia.c -o build/tests/test_ortografia_454 && ./build/tests/test_ortografia_454   # SOMA_454_ORTOGRAFIA: el corrector (formato Hunspell) con el diccionario es_ES de LibreOffice
	@echo "[prueba] test_oficina_369"; $(HOST_CC) -Itests/stubs_oficina -Itests/stubs_textos $(TEST_CFLAGS) -DWEB_HOST_TEST -include tests/stubs_textos/acceso.h -Isrc/apps -Isrc/agent -Isrc/core tests/test_oficina_369.c src/apps/oficina.c src/agent/agent_ruta.c src/apps/doc.c src/apps/doc_core.c src/apps/doc_fmt.c src/apps/doc_fmt_lee.c src/apps/doc_ia.c src/apps/hoja.c src/apps/hoja_core.c src/apps/hoja_graf.c src/apps/hoja_xlsx.c src/apps/hoja_ods.c src/apps/hoja_xlsx_lee.c src/apps/hoja_ods_lee.c src/apps/hoja_zip.c src/apps/hoja_zip_lee.c src/apps/web_f64.c src/apps/web_inflate.c src/core/png_enc.c -o build/tests/test_oficina_369 && ./build/tests/test_oficina_369   # SOMA_369_OFICINA: la hoja y el procesador al servicio de SOMA
	./build/tests/test_user_path
	./build/tests/test_pmm_scan
	./build/tests/test_perezosa_1628
	python3 tests/test_perezosa_1628.py
	./build/tests/test_pila_canario_306
	./build/tests/test_agent_protegidos_307
	./build/tests/test_agent_lectura_387
	./build/tests/test_wifi_politica_388
	./build/tests/test_sesion_394
	./build/tests/test_llavero_395
	./build/tests/test_medidas_396
	./build/tests/test_claves_red_397
	./build/tests/test_ordenes_agente_398
	./build/tests/test_primeros_400
	./build/tests/test_primeros_401
	./build/tests/test_primeros_402
	./build/tests/test_primeros_403
	./build/tests/test_memfn_gen_308
	./build/tests/test_tcp_reap
	./build/tests/test_tcp_send
	./build/tests/test_tcp_rx
	./build/tests/test_tcp_446
	./build/tests/test_tcp_anillos_1629
	./build/tests/test_red_1101
	./build/tests/test_aire_1110
	./build/tests/test_wifi_ht_447
	@if [ "$$(uname -m)" = x86_64 ]; then $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize=alignment -fno-sanitize-recover=undefined $(TEST_INC) tests/test_iwl_rx_447.c src/drivers/wifi_ht.c src/drivers/wifi_cola.c src/core/ccmp.c src/core/crypto.c src/core/wpa.c src/core/iwl_fw.c src/net/dhcp_proto.c -o build/tests/test_iwl_rx_447 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_iwl_rx_447; else echo "== test_iwl_rx_447: solo en x86_64 (incluye el driver con su ensamblador): SE OMITE"; fi   # SOMA_447_WIFI_HT
	@if [ "$$(uname -m)" = x86_64 ]; then $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize=alignment -fno-sanitize-recover=undefined $(TEST_INC) tests/test_iwl_avisa_1642.c src/drivers/wifi_ht.c src/drivers/wifi_cola.c src/core/ccmp.c src/core/crypto.c src/core/wpa.c src/core/iwl_fw.c src/net/dhcp_proto.c -o build/tests/test_iwl_avisa_1642 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_iwl_avisa_1642; else echo "== test_iwl_avisa_1642: solo en x86_64 (incluye el driver con su ensamblador): SE OMITE"; fi   # SOMA_1642_AHORRO_A_PRUEBA
	./build/tests/test_arp_191
	./build/tests/test_rng_192
	./build/tests/test_agent_net_193
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_x509_194
	./build/tests/test_llm_proto_195
	./build/tests/test_llm_vision_248
	@echo "[prueba] test_terminal_647"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_terminal_647.c src/agent/terminal_core.c -o build/tests/test_terminal_647 && ./build/tests/test_terminal_647   # SOMA_647_TERMINAL: carpeta actual, rutas, erratas y Tab
	@echo "[prueba] test_ayuda_648"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_ayuda_648.c src/agent/ayuda_core.c -o build/tests/test_ayuda_648 && ./build/tests/test_ayuda_648   # SOMA_648_AYUDA: la ayuda interactiva de la Terminal
	@echo "[prueba] test_terminal_649"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_terminal_649.c src/agent/terminal_core.c -o build/tests/test_terminal_649 && ./build/tests/test_terminal_649   # SOMA_649_TERMINAL_VIVA: la linea de estado de la Terminal
	@echo "[prueba] test_salto_650"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/core tests/test_salto_650.c -o build/tests/test_salto_650 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_salto_650   # SOMA_650_CI_MAC: salto.h (setjmp de la libc en AArch64)
	@echo "[prueba] test_terminal_651"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_terminal_651.c src/agent/terminal_core.c -o build/tests/test_terminal_651 && ./build/tests/test_terminal_651   # SOMA_651_HISTORIAL: sugerencia del historial, Ctrl+R, claves fuera del disco
	@echo "[prueba] test_deshaz_653"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_deshaz_653.c src/agent/deshaz_core.c -o build/tests/test_deshaz_653 && ./build/tests/test_deshaz_653   # SOMA_653_DESHAZ: deshacer mover, renombrar y Papelera
	@echo "[prueba] test_terminal_654"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_terminal_654.c src/agent/terminal_core.c -o build/tests/test_terminal_654 && ./build/tests/test_terminal_654   # SOMA_654_COLOR: la linea en color y el uso de la orden
	@echo "[prueba] test_ayuda_655"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_ayuda_655.c src/agent/ayuda_core.c src/agent/terminal_core.c -o build/tests/test_ayuda_655 && ./build/tests/test_ayuda_655   # SOMA_655_ERRORES: reconocer errores, ? y nombres mal escritos
	@echo "[prueba] test_terminal_657"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_terminal_657.c src/agent/terminal_core.c -o build/tests/test_terminal_657 && ./build/tests/test_terminal_657   # SOMA_657_ALIAS: alias y carpetas visitadas
	@echo "[prueba] test_terminal_658"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_terminal_658.c src/agent/terminal_core.c -o build/tests/test_terminal_658 && ./build/tests/test_terminal_658   # SOMA_658_MENU: el menu de Tab
	@echo "[prueba] test_terminal_664"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_terminal_664.c src/agent/terminal_core.c -o build/tests/test_terminal_664 && ./build/tests/test_terminal_664   # SOMA_664_VISTA: csv como tabla y markdown con formato
	@echo "[prueba] test_terminal_668"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_terminal_668.c src/agent/terminal_core.c -o build/tests/test_terminal_668 && ./build/tests/test_terminal_668   # SOMA_668_SINONIMOS: dir, borrar, salir, sudo...
	@echo "[prueba] test_terminal_669"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_terminal_669.c src/agent/terminal_core.c -o build/tests/test_terminal_669 && ./build/tests/test_terminal_669   # SOMA_669_UNIX: find -name, grep -r, du -sh, && y ;
	@echo "[prueba] test_terminal_672"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_terminal_672.c src/agent/terminal_core.c -o build/tests/test_terminal_672 && ./build/tests/test_terminal_672   # SOMA_672_DICTADO: lo dictado, como orden de la Terminal
	@echo "[prueba] test_terminal_674"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_terminal_674.c src/agent/terminal_core.c -o build/tests/test_terminal_674 && ./build/tests/test_terminal_674   # SOMA_674_VARIABLES: variables, for y lo que no hay de bash
	@echo "[prueba] test_terminal_675"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_terminal_675.c src/agent/terminal_core.c -o build/tests/test_terminal_675 && ./build/tests/test_terminal_675   # SOMA_675_PRINCIPIANTE: copia/mueve X a Y, carpetas con barra
	@echo "[prueba] test_terminal_676"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_terminal_676.c src/agent/terminal_core.c -o build/tests/test_terminal_676 && ./build/tests/test_terminal_676   # SOMA_676_INTERMEDIO: > y >> en la carpeta actual, grep X *.txt
	@echo "[prueba] test_terminal_677"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_terminal_677.c src/agent/terminal_core.c -o build/tests/test_terminal_677 && ./build/tests/test_terminal_677   # SOMA_677_EXPERTO: cut, sed, awk, tr, seq
	@echo "[prueba] test_terminal_683"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_terminal_683.c src/agent/terminal_core.c -o build/tests/test_terminal_683 && ./build/tests/test_terminal_683   # SOMA_683_EDICION: editar la linea como en bash, sin romper la n ni los acentos
	@echo "[prueba] test_terminal_684"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_terminal_684.c src/agent/terminal_core.c -o build/tests/test_terminal_684 && ./build/tests/test_terminal_684   # SOMA_684_PARECIDO: la ruta mas parecida tras un error
	@echo "[prueba] test_terminal_685"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_terminal_685.c src/agent/terminal_core.c -o build/tests/test_terminal_685 && ./build/tests/test_terminal_685   # SOMA_685_COLORES: ls con colores
	@echo "[prueba] test_terminal_686"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_terminal_686.c src/agent/terminal_core.c -o build/tests/test_terminal_686 && ./build/tests/test_terminal_686   # SOMA_686_SUBORDENES: Tab con las subordenes
	@echo "[prueba] test_terminal_687"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_terminal_687.c src/agent/terminal_core.c -o build/tests/test_terminal_687 && ./build/tests/test_terminal_687   # SOMA_687_UNIX2: date +FORMATO
	@echo "[prueba] test_terminal_688"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_terminal_688.c src/agent/terminal_core.c -o build/tests/test_terminal_688 && ./build/tests/test_terminal_688   # SOMA_688_SORT: sort -u -f -k -t
	@echo "[prueba] test_arch_lista_646"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_arch_lista_646.c src/agent/arch_lista.c src/agent/agent_ruta.c -o build/tests/test_arch_lista_646 && ./build/tests/test_arch_lista_646   # SOMA_646_ORQUESTA: archivos con filtros, acciones con archivos y frases en la Terminal
	@echo "[prueba] test_rutas_251"; if $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_rutas_251.c src/agent/agent_ruta.c -o build/tests/test_rutas_251; then ./build/tests/test_rutas_251; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_rutas_251: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_busca_251"; if $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_busca_251.c src/agent/busca_web.c -o build/tests/test_busca_251; then ./build/tests/test_busca_251; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_busca_251: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_investiga_288"; if $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent -Isrc/core tests/test_investiga_288.c src/agent/web_lee.c src/agent/agent_ruta.c -o build/tests/test_investiga_288; then ./build/tests/test_investiga_288; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_investiga_288: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_288_INVESTIGA
	$(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_web_lee_313.c src/agent/web_lee.c -o build/tests/test_web_lee_313 && ./build/tests/test_web_lee_313      # SOMA_313_LECTOR_WEB
	$(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/core tests/test_progz_314.c -o build/tests/test_progz_314 && ./build/tests/test_progz_314      # SOMA_314_PROGZ
	python3 tools/progz.py --prueba      # SOMA_314_PROGZ
	$(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/apps -Isrc/agent tests/test_correo_proto_319.c src/apps/correo_core.c src/agent/agent_ruta.c -o build/tests/test_correo_proto_319 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_correo_proto_319 100000      # SOMA_319_CORREO_PROTO
	$(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_wpa_hostil_320.c src/core/crypto.c src/core/wpa.c -o build/tests/test_wpa_hostil_320 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_wpa_hostil_320      # SOMA_320_ENTRADAS_HOSTILES
	$(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_llm_hostil_320.c src/agent/llm_proto.c -o build/tests/test_llm_hostil_320 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_llm_hostil_320      # SOMA_320_ENTRADAS_HOSTILES
	$(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/apps tests/test_chat_md_hostil_321.c src/apps/chat_md.c src/apps/tex.c -o build/tests/test_chat_md_hostil_321 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_chat_md_hostil_321 20000      # SOMA_321_CHAT_MD_HOSTIL
	$(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_tex_hostil_322.c src/apps/tex.c -o build/tests/test_tex_hostil_322 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_tex_hostil_322 20000      # SOMA_322_TEX_HOSTIL
	$(HOST_CC) $(TEST_CFLAGS) -O1 -DWEB_HOST_TEST -Isrc/apps tests/test_yt_aislado_315.c src/apps/yt_aislado.c -o build/tests/test_yt_aislado_315 && ./build/tests/test_yt_aislado_315      # SOMA_315_YOUTUBE_AISLADO
	@echo "[prueba] test_prog_voz_290"; if $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_prog_voz_290.c src/agent/prog_voz.c -o build/tests/test_prog_voz_290; then ./build/tests/test_prog_voz_290; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_prog_voz_290: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_290_VOZ_CODIGO
	@echo "[prueba] test_ayuda_294"; if $(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_ayuda_294.c -o build/tests/test_ayuda_294; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ayuda_294; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ayuda_294: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_294_AYUDA
	@echo "[prueba] test_ayuda_maquina_294"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_ayuda_maquina_294.c tests/stubs_fb_nada.c tests/layhost/fbhost.c src/apps/web_font.c src/ui/soma_fonts.c -o build/tests/test_ayuda_maquina_294; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_ayuda_maquina_294; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_ayuda_maquina_294: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_294_AYUDA
	@echo "[prueba] test_correo_295"; if $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/apps -Isrc/agent tests/test_correo_295.c src/apps/correo_core.c src/agent/agent_ruta.c -o build/tests/test_correo_295; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_correo_295; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_correo_295: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_295_CORREO
	$(HOST_CC) $(TEST_CFLAGS) -O1 -DWEB_HOST_TEST -Isrc/apps tests/test_correo_sbx_311.c src/apps/correo_core.c src/apps/correo_sbx.c -o build/tests/test_correo_sbx_311 && ./build/tests/test_correo_sbx_311      # SOMA_311_CORREO_AISLADO
	$(HOST_CC) $(TEST_CFLAGS) -O1 -DWEB_HOST_TEST -Isrc/agent tests/test_web_aislado_312.c src/agent/web_aislado.c src/agent/web_lee.c src/agent/busca_web.c -o build/tests/test_web_aislado_312 && ./build/tests/test_web_aislado_312      # SOMA_312_WEB_AISLADA
	@echo "[prueba] test_correo_red_295 (IMAP/SMTP con TLS 1.3 y la app entera)"; if command -v openssl >/dev/null 2>&1 && python3 -c "import ssl, sys; sys.exit(0 if ssl.HAS_TLSv1_3 else 1)" >/dev/null 2>&1 && $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -DWEB_HOST_TEST -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_correo_red_295.c src/apps/correo_red.c src/apps/correo_sbx.c src/apps/correo_core.c src/core/tls13.c src/core/tlscrypto.c src/core/crypto.c src/core/x509.c -o build/tests/test_correo_red_295 && $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -DWEB_HOST_TEST -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_correoapp_295.c tests/stubs_fb_nada.c src/apps/correo_core.c src/apps/correo_red.c src/apps/correo_sbx.c src/apps/agenda_core.c src/ui/textfield.c tests/layhost/fbhost.c src/apps/web_font.c src/ui/soma_fonts.c src/core/png_enc.c src/core/tls13.c src/core/tlscrypto.c src/core/crypto.c src/core/x509.c -lm -o build/tests/test_correoapp_295; then ASAN_OPTIONS=detect_leaks=0 python3 tests/test_correo_red_295.py build/tests/test_correo_red_295 build/tests/test_correoapp_295; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_correo_red_295: no compila, o falta openssl o un python3 con TLS 1.3, en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_295_CORREO
	@echo "[prueba] test_visor_289"; if $(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_visor_289.c -o build/tests/test_visor_289; then ./build/tests/test_visor_289; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_visor_289: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_289_VISOR
	@echo "[prueba] test_visor_maquina_289"; if $(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_visor_maquina_289.c src/apps/tex.c src/apps/gestor_desc.c -o build/tests/test_visor_maquina_289; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_visor_maquina_289; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_visor_maquina_289: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_289_VISOR
	@if [ "$(HOST_MACHINE)" = x86_64 ] || [ "$(HOST_MACHINE)" = amd64 ]; then ./build/tests/test_memfn_199; fi
	./build/tests/test_f64_200
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/fuzz_http_201 3000 1
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/fuzz_h2_1000 6000 1
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_web_origen_390
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_web_galletas_961
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_hora_red_587
	./build/tests/test_bt_590
	$(HOST_CC) $(TEST_CFLAGS) tests/test_buscador_612.c -o build/tests/test_buscador_612 && ./build/tests/test_buscador_612   # SOMA_612_BUSQUEDA
	$(HOST_CC) $(TEST_CFLAGS) tests/test_cortafuegos_611.c -o build/tests/test_cortafuegos_611 && ./build/tests/test_cortafuegos_611   # SOMA_611_CORTAFUEGOS
	python3 tests/test_sbc_608.py "$(HOST_CC)"   # SOMA_608_BLUETOOTH_AUDIO: el codificador SBC contra ffmpeg (y libsbc si esta)
	python3 tests/test_smb_613.py "$(HOST_CC)"   # SOMA_613_SMB: el cliente SMB2 contra un servidor de verdad (impacket; sin el, se omite)
	python3 tests/test_h264_616.py "$(HOST_CC)"
	python3 tests/test_aac_625.py "$(HOST_CC)"   # SOMA_625_AAC: el codificador AAC y la pista de audio del MP4 contra ffmpeg (sin ffmpeg, se omite)   # SOMA_616_GRABACION_HD: el codificador H.264 y el MP4 contra ffmpeg (sin ffmpeg, se omite)
	@echo "[prueba] test_montaje_629"; $(HOST_CC) $(TEST_CFLAGS) -DSOMA_HOST_TEST tests/test_montaje_629.c src/apps/montaje_ia_core.c src/apps/montaje_core.c -o build/tests/test_montaje_629 -lm && ./build/tests/test_montaje_629   # SOMA_629_MONTAJE_IA: entender, mirar, pulso, elegir, montar
	@echo "[prueba] test_pres_639"; $(HOST_CC) $(TEST_CFLAGS) -DWEB_HOST_TEST tests/test_pres_639.c src/apps/pres_core.c src/apps/pres_ia_core.c -o build/tests/test_pres_639 && ./build/tests/test_pres_639   # SOMA_639_PRES_PRO: tablas, graficos, patron, alinear
	@echo "[prueba] test_pres_639_pptx"; $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_pres_639_pptx.c src/apps/pres_core.c src/apps/pres_pptx.c src/apps/pres_pptx_lee.c src/apps/hoja_zip.c src/apps/hoja_zip_lee.c src/apps/web_f64.c src/apps/web_inflate.c src/core/png_enc.c -o build/tests/test_pres_639_pptx && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_pres_639_pptx   # SOMA_639_PRES_PRO: PowerPoint con tablas, graficos, patron y animaciones
	@echo "[prueba] test_pres_636"; $(HOST_CC) $(TEST_CFLAGS) -DWEB_HOST_TEST tests/test_pres_636.c src/apps/pres_ia_core.c src/apps/pres_core.c -o build/tests/test_pres_636 && ./build/tests/test_pres_636   # SOMA_636_PRES_IA: presentaciones a partir de una frase
	@echo "[prueba] test_pres_635"; $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/test_pres_635.c src/apps/pres_core.c src/apps/pres_pptx.c src/apps/pres_pptx_lee.c src/apps/hoja_zip.c src/apps/hoja_zip_lee.c src/apps/web_f64.c src/apps/web_inflate.c src/core/png_enc.c -o build/tests/test_pres_635 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_pres_635   # SOMA_635_PRES_PPTX: escribir y leer PowerPoint
	@echo "[prueba] test_pres_632"; $(HOST_CC) $(TEST_CFLAGS) -DSOMA_HOST_TEST tests/test_pres_632.c src/apps/pres_core.c -o build/tests/test_pres_632 && ./build/tests/test_pres_632   # SOMA_632_PRES_NUCLEO: Presentaciones, el nucleo
	@echo "[prueba] test_montaje_630"; $(HOST_CC) $(TEST_CFLAGS) -DSOMA_HOST_TEST tests/test_montaje_630.c src/apps/montaje_core.c -o build/tests/test_montaje_630 -lm && ./build/tests/test_montaje_630   # SOMA_630_MONTAJE_ACABADO: titulos, voz en off, normalizar
	@echo "[prueba] test_montaje_628"; $(HOST_CC) $(TEST_CFLAGS) -DSOMA_HOST_TEST tests/test_montaje_628.c src/apps/montaje_core.c -o build/tests/test_montaje_628 && ./build/tests/test_montaje_628   # SOMA_628_MONTAJE_PRO: formatos, encaje, marcadores, iman
	@echo "[prueba] test_montaje_627"; $(HOST_CC) $(TEST_CFLAGS) -DSOMA_HOST_TEST tests/test_montaje_627.c src/apps/montaje_core.c -o build/tests/test_montaje_627 -lm && ./build/tests/test_montaje_627   # SOMA_627_MONTAJE_FILTROS: color y velocidad
	@echo "[prueba] test_montaje_870"; $(HOST_CC) $(TEST_CFLAGS) -DSOMA_HOST_TEST tests/test_montaje_870.c src/apps/montaje_core.c -o build/tests/test_montaje_870 -lm && ./build/tests/test_montaje_870   # SOMA_870_MONTAJE_NUCLEOS: componer por franjas = de una vez
	@echo "[prueba] test_montaje_626"; $(HOST_CC) $(TEST_CFLAGS) -DSOMA_HOST_TEST tests/test_montaje_626.c src/apps/montaje_core.c -o build/tests/test_montaje_626 && ./build/tests/test_montaje_626   # SOMA_626_MONTAJE_SONIDO: la mezcla
	@echo "[prueba] test_montaje_623"; $(HOST_CC) $(TEST_CFLAGS) -DSOMA_HOST_TEST tests/test_montaje_623.c src/apps/montaje_core.c -o build/tests/test_montaje_623 && ./build/tests/test_montaje_623   # SOMA_623_MONTAJE_PROYECTO: proyecto, archivo y composicion
	@echo "[prueba] test_emoji_620"; $(HOST_CC) $(TEST_CFLAGS) -DSOMA_HOST_TEST tests/test_emoji_620.c src/core/emoji.c -o build/tests/test_emoji_620 && ./build/tests/test_emoji_620   # SOMA_620_EMOJI: datos, escala y UTF-8
	@echo "[prueba] test_huella_619"; $(HOST_CC) $(TEST_CFLAGS) -DSOMA_HOST_TEST tests/test_huella_619.c src/core/huella.c -o build/tests/test_huella_619 && ./build/tests/test_huella_619   # SOMA_619_HUELLA: modelos y politica
	@echo "[prueba] test_tactil_617"; $(HOST_CC) $(TEST_CFLAGS) tests/test_tactil_617.c src/core/tactil.c -o build/tests/test_tactil_617 && ./build/tests/test_tactil_617   # SOMA_617_TACTIL: descriptores, informes y gestos
	@echo "[prueba] test_tactil_637"; $(HOST_CC) $(TEST_CFLAGS) tests/test_tactil_637.c src/core/tactil.c -o build/tests/test_tactil_637 && ./build/tests/test_tactil_637   # SOMA_637_TACTIL_REAL: Melfas (Contact ID constante) y modo raton
	@echo "[prueba] test_tactil_910"; $(HOST_CC) $(TEST_CFLAGS) tests/test_tactil_910.c src/core/tactil.c -o build/tests/test_tactil_910 && ./build/tests/test_tactil_910   # SOMA_910_TACTIL_DESLIZA: desplazar con un dedo, inercia, mantener y arrastrar
	@echo "[prueba] test_bateria_615"; $(HOST_CC) $(TEST_CFLAGS) tests/test_bateria_615.c -o build/tests/test_bateria_615 && ./build/tests/test_bateria_615   # SOMA_615_BATERIA: cuando avisa la bateria
	./build/tests/test_sbx_ref
	./build/tests/test_disk_layout
	./build/tests/test_httpd_policy
	./build/tests/test_errno
	./build/tests/test_slotio
	./build/tests/test_ckptio
	./build/tests/test_spillio
	./build/tests/test_vmm
	./build/tests/test_elf $(wildcard build/x86_64/user/*.elf)
	./build/tests/test_bigfs
	python3 tests/test_bigfs_xcheck.py build/tests/test_bigfs
	./build/tests/test_audio
	./build/tests/test_wav
	python3 tests/test_video.py
	./build/tests/test_termcore
	./build/tests/test_youtube_250
	$(HOST_CC) -O2 -Wall -Wextra -Isrc/core tests/avicheck_250.c src/core/avi.c src/core/jpeg.c -o build/tests/avicheck_250
	python3 tests/test_yt_service_250.py build/tests/avicheck_250
	./build/tests/test_youtube_ia_251
	./build/tests/test_yt_busquedas_335
	./build/tests/test_inv_tema_336
	./build/tests/test_noticias_337
	./build/tests/test_agentes_338
	python3 tests/test_yt_service_251.py
	./build/tests/test_mp4_252
	./build/tests/test_yt_inner_252
	@echo "[prueba] test_cc_objetos_919"; python3 tests/test_cc_objetos_919.py   # SOMA_919_OBJETOS: la cache de las pruebas rapidas, un objeto por fuente
	@echo "[prueba] test_stubs_fb_916"; python3 tests/test_stubs_fb_916.py   # SOMA_916_STUBS_FB: las funciones de fb que no pintan, una vez (tests/stubs_fb_nada.c)
	@echo "[prueba] test_pruebas_quietas_912"; python3 tests/test_pruebas_quietas_912.py   # SOMA_912_PRUEBAS_QUIETAS: fault_check repite lo de reloj; vplay una pasada cada vez
	@echo "[prueba] test_vplay_252"; if HOST_CC="$(HOST_CC)" python3 tests/test_vplay_252.py; then :; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_vplay_252: libavc (intrinsecas SSE) no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_267_DISCOS
	@echo "[prueba] test_video_simd_863"; HOST_CC="$(HOST_CC)" python3 tests/test_video_simd_863.py   # SOMA_863_VIDEO_SIMD: SSE4.2/AVX2 dan la misma imagen que C, y cuanto mas rapido (fuera de x86_64 se omite)
	@echo "[prueba] test_video_hilos_864"; HOST_CC="$(HOST_CC)" python3 tests/test_video_hilos_864.py   # SOMA_864_VIDEO_HILOS: H.265 en varios nucleos, misma imagen (fuera de x86_64 se omite)
	@echo "[prueba] test_vp9_simd_866"; HOST_CC="$(HOST_CC)" python3 tests/test_vp9_simd_866.py   # SOMA_866_VP9_SIMD: VP9 con SSE2/SSSE3/AVX2, misma imagen que C, y cuanto mas rapido (fuera de x86_64 se omite)
	python3 tests/test_wavcheck.py
	python3 tests/test_fpcheck.py
	python3 tests/test_srcfs_pack.py
	python3 tests/test_parches_ia_392.py   # SOMA_392_PARCHES_IA
	python3 tests/test_soak_393.py   # SOMA_393_PRUEBA_LARGA (la decision; la prueba en QEMU es make soak-check)
	python3 tests/test_size_check_310.py      # SOMA_310_PRESUPUESTO
	python3 tests/test_programas_mod_643.py   # SOMA_643_PROGRAMAS_MODULO
	python3 tests/test_github_ci_645.py   # SOMA_645_GITHUB_ESTABLE
	python3 tests/test_audit_mac_756.py   # SOMA_756_CI_MAC_GESTOR: audit avisa de pruebas con secciones ELF sin SE OMITE
	python3 tests/test_mac_check_757.py   # SOMA_757_CI_MAC_ENLAZA: mac_check compila y enlaza las pruebas como en el Mac de GitHub
	python3 tests/test_roms_editables_761.py   # SOMA_761_ROMS_EDITABLES: la carpeta de ROM se edita como Mi unidad
	python3 tests/test_fm_trabajo_762.py   # SOMA_762_MOTOR_ARCHIVOS: Archivos copia y mueve en segundo plano (SOMA_763: faltaba en make test)
	python3 tests/test_fm_seleccion_763.py   # SOMA_763_SELECCION_MULTIPLE: Archivos con varios a la vez
	python3 tests/test_arrastre_764.py   # SOMA_764_ARRASTRAR: arrastrar y soltar
	python3 tests/test_rastro_852.py   # SOMA_852_RASTRO_RATON: sin rastro negro del puntero mientras se carga
	python3 tests/test_memoria_851.py   # SOMA_851_MEMORIA_GRANDE: el monton del navegador en la reserva alta, hasta 3 GiB
	python3 tests/test_scripts_grandes_842.py   # SOMA_842_SCRIPTS_GRANDES: scripts de mas de 2 MiB enteros
	python3 tests/test_hilos_841.py   # SOMA_841_HILOS: hilos en el navegador
	python3 tests/test_worker_840.py   # SOMA_840_WEB_WORKERS: Web Workers en el navegador
	python3 tests/test_wasm_839.py   # SOMA_839_WASM_SIMD: SIMD de WebAssembly en el navegador
	python3 tests/test_wasm_838.py   # SOMA_838_WASM_EXCEPCIONES: excepciones de WebAssembly en el navegador
	python3 tests/test_trackpad_rescate_837.py   # SOMA_837_TRACKPAD_RESCATE: el trackpad PS/2 con el escritorio ocupado
	python3 tests/test_fisico_835.py   # SOMA_835_FISICO: tu coleccion en fisico
	python3 tests/test_caratulas_todas_834.py   # SOMA_834_CARATULAS_TODAS: la busqueda de caratulas sigue hasta el final
	python3 tests/test_wasm_833.py   # SOMA_833_WASM: WebAssembly en el navegador
	python3 tests/test_video_832.py   # SOMA_832_VIDEO_EN_PAGINA: el video dentro de la pagina
	@echo "[prueba] test_conversa_1035"; $(HOST_CC) $(TEST_CFLAGS) tests/test_conversa_1035.c -o build/tests/test_conversa_1035 && ./build/tests/test_conversa_1035   # SOMA_1035_CONVERSA: la respuesta del modelo en el panel del navegador
	@echo "[prueba] test_anillo_1033"; $(HOST_CC) $(TEST_CFLAGS) tests/test_anillo_1033.c -o build/tests/test_anillo_1033 && ./build/tests/test_anillo_1033   # SOMA_1033_COMPOSITOR: el anillo de filas del navegador
	python3 tests/test_privado_831.py   # SOMA_831_PRIVADO: modo privado del navegador; SOMA_943_PRIVADO_SEGURO: sin guardar lo normal no se entra
	@echo "[prueba] test_privado_cerradas_942"; $(HOST_CC) $(TEST_CFLAGS) tests/test_privado_cerradas_942.c -o build/tests/test_privado_cerradas_942 && ./build/tests/test_privado_cerradas_942   # SOMA_942_PRIVADO_CERRADAS: las cerradas en privado, en su propia lista
	python3 tests/test_buscar_830.py   # SOMA_830_BUSCAR: buscar en la pagina
	python3 tests/test_lectura_829.py   # SOMA_829_LECTURA: modo lectura
	@echo "[prueba] test_nav_agente_1024"; $(HOST_CC) $(TEST_CFLAGS) tests/test_nav_agente_1024.c src/apps/nav_agente.c -o build/tests/test_nav_agente_1024 && ./build/tests/test_nav_agente_1024   # SOMA_1024_AGENTE: el navegador manejado por el modelo: respuesta, riesgo y permiso
	python3 tests/test_panel_1026.py   # SOMA_1026_PANEL: el boton de SOMA en el navegador y el campo de su panel
	python3 tests/test_modos_1025.py   # SOMA_1025_MODOS: los modos asistido y autonomo del navegador
	python3 tests/test_ia_828.py   # SOMA_828_IA: preguntar a SOMA sobre la pagina
	python3 tests/test_consola_827.py   # SOMA_827_CONSOLA: la consola de la pagina
	python3 tests/test_pdf_826.py   # SOMA_826_PDF: guardar como PDF
	python3 tests/test_descargas_825.py   # SOMA_825_DESCARGAS: boton y panel de descargas
	python3 tests/test_claves_824.py   # SOMA_824_CLAVES: contrasenas del navegador
	python3 tests/test_subir_823.py   # SOMA_823_SUBIR: subir archivos desde el navegador
	python3 tests/test_pestanas_822.py   # SOMA_822_PESTANAS: pestanas como en Chrome
	python3 tests/test_marcadores_821.py   # SOMA_821_MARCADORES: marcadores del navegador
	python3 tests/test_historial_820.py   # SOMA_820_HISTORIAL: historial y barra que sugiere
	python3 tests/test_campos_819.py   # SOMA_819_CAMPOS: seleccionar, copiar, cortar y pegar en los campos del navegador
	python3 tests/test_seleccion_818.py   # SOMA_818_SELECCION: seleccionar y copiar texto en el navegador
	python3 tests/test_raton_primero_816.py   # SOMA_816_RATON_PRIMERO: el puntero no espera al escritorio
	python3 tests/test_resto_desde_815.py   # SOMA_815_RESTO_DESDE: que tecla o clic causo un paron
	python3 tests/test_ventana_limpia_814.py   # SOMA_814_VENTANA_LIMPIA: una ventana nueva no hereda la marca de cajon
	python3 tests/test_modelado_813.py   # SOMA_813_MODELADO_3D: la aplicacion enganchada en el escritorio, el orbe y los archivos
	python3 tests/test_ceder_812.py   # SOMA_812_CEDER_QUIEN: quien usa la CPU cuando el escritorio la cede
	python3 tests/test_resto_811.py   # SOMA_811_RESTO_DONDE: que hay dentro de "el resto" de la vuelta mas lenta
	python3 tests/test_turno_corto_810.py   # SOMA_810_TURNO_CORTO: el agente no retiene la pantalla mas de lo necesario
	python3 tests/test_turno_809.py   # SOMA_809_TURNO_QUIEN: el turno de pantalla mas largo y quien lo tuvo
	python3 tests/test_mezcla_808.py   # SOMA_808_MEZCLA_JUSTA: lo recien pintado de la translucida se mezcla siempre
	python3 tests/test_zona_807.py   # SOMA_807_RECOMPONER_ZONA: recomponer solo la zona de las ventanas que cambiaron
	python3 tests/test_vuelta_806.py   # SOMA_806_VUELTA_LENTA: en que se fue la vuelta mas larga del escritorio
	python3 tests/test_ventanas_805.py   # SOMA_805_VENTANAS_DE_SOBRA: 24 ventanas y 32 apartadas, se dice cuando no cabe, presupuesto de copias
	python3 tests/test_cuerpo_804.py   # SOMA_804_CUERPO_AL_DIA: al recomponer, la ventana de arriba al dia no se vuelve a pintar
	python3 tests/test_latido_803.py   # SOMA_803_LATIDO_TRANSPARENTE: con transparencia, el latido tambien se ahorra la recomposicion
	python3 tests/test_soltar_765.py   # SOMA_765_SOLTAR: soltar archivos en Terminal, chat, Correo, Bloc, codigo, imagenes y PDF
	python3 tests/test_fm_largos_766.py   # SOMA_766_FECHAS: fechas, nombres y rutas largas en Archivos
	python3 tests/test_buscar_767.py   # SOMA_767_BUSCAR: buscar en las subcarpetas
	python3 tests/test_archivos_768.py   # SOMA_768_ARCHIVOS_AUDITORIA: abrir con, favoritos, ocultos y expulsar
	python3 tests/test_renombrar_lote_769.py   # SOMA_769_RENOMBRAR_LOTE: el dialogo de Archivos
	python3 tests/test_pestanas_770.py   # SOMA_770_PESTANAS: pestanas en Archivos
	python3 tests/test_escritorio_771.py   # SOMA_771_ESCRITORIO: archivos en el escritorio y ordenarlos
	python3 tests/test_dock_772.py   # SOMA_772_DOCK: el dock de la esquina
	python3 tests/test_iret_773.py   # SOMA_773_IRET: una vuelta a ring 3 que falla termina el proceso, no el sistema
	@echo "[prueba] test_publicar_751"; python3 tests/test_publicar_751.py   # SOMA_751_PUBLICAR: aplicarparches (un commit por parche) y publicar.py
	@echo "[prueba] test_aplicar_911"; python3 tests/test_aplicar_911.py   # SOMA_911_APLICAR_CONTENIDO: aplicarparches decide por el contenido (patch-id) y no borra
	python3 tests/test_srcfs_pack.py --emit build/tests/srcfs.img build/tests/srcfs.manifest
	./build/tests/test_srcfs build/tests/srcfs.img build/tests/srcfs.manifest
	./build/tests/test_srcfs build/tests/srcfs.img build/tests/srcfs.manifest --roto   # SOMA_453_SRCFS_LZMA: disco estropeado
	python3 tools/srcfs_modulo.py build/tests/fuentes.srcfs && ./build/tests/test_srcfs build/tests/fuentes.srcfs --modulo   # SOMA_607_FUENTES
	@echo "[prueba] test_hz_inventario_468"; python3 tests/test_hz_inventario_468.py   # SOMA_468_HZ_RED: el inventario de aplicaciones del escritorio
	@echo "[prueba] test_hz_orbe_469"; $(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_hz_orbe_469.c -o build/tests/test_hz_orbe_469 && ./build/tests/test_hz_orbe_469   # SOMA_469_HZ_ORBE: geometria del orbe minimo
	@echo "[prueba] test_hz_mru_470"; $(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_hz_mru_470.c -o build/tests/test_hz_mru_470 && ./build/tests/test_hz_mru_470   # SOMA_470_HZ_IDENT: registro de uso reciente de las ventanas
	@echo "[prueba] test_hz_geom_471"; $(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_hz_geom_471.c -o build/tests/test_hz_geom_471 && ./build/tests/test_hz_geom_471   # SOMA_471_HZ_BARRA: geometria de la barra y del area util
	@echo "[prueba] test_hz_barra_921"; $(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_hz_barra_921.c -o build/tests/test_hz_barra_921 && ./build/tests/test_hz_barra_921   # SOMA_921_BARRA_FLOTANTE: solapas de la barra y reparto del dock
	@echo "[prueba] test_barra_escondida_938"; $(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_barra_escondida_938.c -o build/tests/test_barra_escondida_938 && ./build/tests/test_barra_escondida_938   # SOMA_938_BARRA_ESCONDIDA: la barra que se esconde como el dock (area util, pestanas, raton, dedo)
	@echo "[prueba] test_selector_926"; $(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_selector_926.c -o build/tests/test_selector_926 && ./build/tests/test_selector_926   # SOMA_926_SELECTOR: la logica del cuadro de abrir y guardar
	@echo "[prueba] test_tema_barra_927"; python3 tests/test_tema_barra_927.py   # SOMA_927_TEMA_BARRA: la barra y los iconos con el tema claro
	@echo "[prueba] test_rueda_928"; python3 tests/test_rueda_928.py   # SOMA_928_RUEDA_UNICA: la rueda y el dedo como en el navegador
	@echo "[prueba] test_rueda_1304"; $(HOST_CC) $(TEST_CFLAGS) -Isrc/ui tests/test_rueda_1304.c -o build/tests/test_rueda_1304 && ./build/tests/test_rueda_1304   # SOMA_1304_RUEDA: el movimiento del desplazamiento
	@echo "[prueba] test_transicion_929"; python3 tests/test_transicion_929.py   # SOMA_929_TRANSICION: del logo al escritorio, fundido
	@echo "[prueba] test_grabadora_930"; python3 tests/test_grabadora_930.py   # SOMA_930_GRABADORA: la Grabadora con el cuadro comun, y el cuadro se mueve
	@echo "[prueba] test_consolas_931"; python3 tests/test_consolas_931.py   # SOMA_931_CONSOLAS_COMPLETA: el juego a pantalla completa
	@echo "[prueba] test_selector_932"; $(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_selector_932.c -o build/tests/test_selector_932 && ./build/tests/test_selector_932   # SOMA_932_RECIENTES: la lista de Recientes del cuadro
	@echo "[prueba] test_copias_933"; python3 tests/test_copias_933.py   # SOMA_933_COPIAS_QUIETAS: github_check, las copias por contenido
	@echo "[prueba] test_hz_catalogo_472"; $(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_hz_catalogo_472.c -o build/tests/test_hz_catalogo_472 && ./build/tests/test_hz_catalogo_472 && python3 tests/test_hz_catalogo_472.py   # SOMA_472_HZ_CAMPO: busqueda del campo y catalogo frente al escritorio y la shell
	@echo "[prueba] test_hz_frases_485"; $(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_hz_frases_485.c -o build/tests/test_hz_frases_485 && ./build/tests/test_hz_frases_485   # SOMA_485_HZ_FRASES: frases que nombran una aplicacion
	@echo "[prueba] test_hz_columnas_476"; $(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_hz_columnas_476.c -o build/tests/test_hz_columnas_476 && ./build/tests/test_hz_columnas_476   # SOMA_476_HZ_COLUMNAS: geometria de las columnas
	@echo "[prueba] test_noticias_493"; $(HOST_CC) $(TEST_CFLAGS) -Isrc/apps -Isrc/agent tests/test_noticias_493.c src/apps/noticias_rss.c src/agent/busca_web.c src/agent/agent_ruta.c -o build/tests/test_noticias_493 && ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_noticias_493   # SOMA_493_NOTICIAS_DDG: DuckDuckGo primero, titulares enlazados y frases de noticias
	@echo "[prueba] test_wiki_494"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/apps tests/test_wiki_494.c src/apps/zim.c src/apps/zstd_dec.c -o build/tests/test_wiki_494 && ./build/tests/test_wiki_494   # SOMA_494_WIKI_PENDRIVE: ZIM 6.3, ._ de macOS y partes
	@echo "[prueba] test_wiki_528"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/apps tests/test_wiki_528.c src/apps/zim.c src/apps/zstd_dec.c src/apps/arc_deflate.c src/apps/arc_inflate.c src/apps/swk.c src/apps/swk_conv.c -o build/tests/test_wiki_528 && ./build/tests/test_wiki_528   # SOMA_528_WIKI_SWK: la Wikipedia convertida (swk) se lee igual que la ZIM
	@echo "[prueba] test_cola_496"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_cola_496.c src/agent/cola.c -o build/tests/test_cola_496 && ./build/tests/test_cola_496   # SOMA_496_COLA
	@echo "[prueba] test_navega_1027"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_navega_1027.c src/agent/agent_ruta.c -o build/tests/test_navega_1027 && ./build/tests/test_navega_1027   # SOMA_1027_PESTANAS: lo que SOMA manda al navegador
	@echo "[prueba] test_latido_1029"; HOST_CC="$(HOST_CC)" python3 tests/test_latido_1029.py   # SOMA_1029_JUEGO_FLUIDO: el navegador de detras no repinta el escritorio mientras se juega
	@echo "[prueba] test_pantalla_497"; $(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/agent tests/test_pantalla_497.c src/agent/agent_ruta.c -o build/tests/test_pantalla_497 && ./build/tests/test_pantalla_497   # SOMA_497_PANTALLA
	@echo "[prueba] test_arranque_492"; $(HOST_CC) $(TEST_CFLAGS) -O1 tests/test_arranque_492.c -o build/tests/test_arranque_492 && ./build/tests/test_arranque_492 && python3 tests/test_grub_492.py   # SOMA_492_ARRANQUE: escritorio, terminal o a prueba de fallos (menu de GRUB)
	@echo "[prueba] test_splash_923"; python3 tests/test_splash_923.py   # SOMA_923_SPLASH: el logo de arranque (GRUB y nucleo) y la tecla m
	@echo "[prueba] test_perfil_539"; python3 tests/test_perfil_539.py   # SOMA_539_MEDIDA_BASE: el analisis de tools/perfil_reposo.py (la medida en QEMU es make perf-check)
	@echo "[prueba] test_pixeles_544"; python3 tests/test_pixeles_544.py   # SOMA_544_PIXELES_IGUALES: la comparacion de tools/pixeles_iguales.py (las capturas en QEMU son make pixeles-ref / pixeles-check)
	@echo "[prueba] fuzz_web_541"; if make --no-print-directory HOST_CC="$(HOST_CC)" fuzz-web FUZZ_ITERS=400 FUZZ_SEED=541; then :; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== fuzz_web_541: no compila o no pasa en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_541_FUZZ_WEB_ENLAZA: el fuzzer de HTML/CSS/maquetacion no enlazaba desde el 526 y nadie lo vio
	@echo "[prueba] fuzz_js_541"; if make --no-print-directory HOST_CC="$(HOST_CC)" fuzz-js FUZZ_ITERS=400 FUZZ_SEED=541; then :; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== fuzz_js_541: no compila o no pasa en este equipo ($(HOST_SO) $(HOST_MACHINE)); solo se exige en Linux x86_64: SE OMITE"; fi   # SOMA_541_FUZZ_WEB_ENLAZA
	@echo "TESTS OK"

audit:
	python3 tools/audit.py

# PARCHE 031: fuzzing de la pila de red (ARP/IP/ICMP/UDP/TCP) con ASAN+UBSAN
# SOMA_200: fuzzing del motor del navegador (HTML/CSS/maquetacion/pintado y JavaScript/DOM) con ASan y UBSan.
#   make fuzz-web FUZZ_ITERS=20000 FUZZ_SEED=7     make fuzz-js FUZZ_ITERS=20000 FUZZ_SEED=7
# Si un caso falla queda en /tmp/fuzz_web_ultimo.html o /tmp/fuzz_js_ultimo.js; se reproduce con el archivo como tercer argumento.
# SOMA_541_FUZZ_WEB_ENLAZA: tests/layhost/fbtarget.c (fb_target_begin/end/on, que la maquetacion usa desde el 526)
fuzz-web:
	@mkdir -p build/fuzz
	$(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -fwrapv -fno-sanitize=signed-integer-overflow,shift,nonnull-attribute -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/fuzz_web_200.c tests/layhost/fbhost.c tests/layhost/fbtarget.c src/apps/web_layout.c src/apps/web_css.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_font.c src/ui/soma_fonts.c -o build/fuzz/fuzz_web_200
	ASAN_OPTIONS=detect_leaks=0 ./build/fuzz/fuzz_web_200 $(or $(FUZZ_ITERS),3000) $(or $(FUZZ_SEED),1)

fuzz-js:
	@mkdir -p build/fuzz
	$(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -fwrapv -fno-sanitize=signed-integer-overflow,shift,nonnull-attribute -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/fuzz_js_200.c src/apps/web_js_*.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_css.c src/apps/web_net.c $(SIN_RESOLVER) -o build/fuzz/fuzz_js_200
	ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0 ./build/fuzz/fuzz_js_200 $(or $(FUZZ_ITERS),3000) $(or $(FUZZ_SEED),1)

# SOMA_201: fuzzing del cliente HTTP del navegador (con un servidor hostil simulado) y de la maquina de estados del TLS 1.3.
fuzz-http:
	@mkdir -p build/fuzz
	$(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -fwrapv -fno-sanitize=signed-integer-overflow,shift,nonnull-attribute -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Itests tests/fuzz_http_201.c src/apps/web_net.c src/apps/web_inflate.c -o build/fuzz/fuzz_http_201
	ASAN_OPTIONS=detect_leaks=0 ./build/fuzz/fuzz_http_201 $(or $(FUZZ_ITERS),20000) $(or $(FUZZ_SEED),1)
	$(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -fwrapv -fno-sanitize=signed-integer-overflow,shift,nonnull-attribute -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Itests tests/fuzz_h2_1000.c src/apps/web_inflate.c -o build/fuzz/fuzz_h2_1000
	ASAN_OPTIONS=detect_leaks=0 ./build/fuzz/fuzz_h2_1000 $(or $(FUZZ_ITERS),20000) $(or $(FUZZ_SEED),1)

fuzz-tls:
	@mkdir -p build/fuzz
	$(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -fwrapv -fno-sanitize=signed-integer-overflow,shift,nonnull-attribute -Isrc -Isrc/core -Isrc/net -Isrc/arch/x86_64 tests/fuzz_tls_201.c src/core/tls13.c -o build/fuzz/fuzz_tls_201
	ASAN_OPTIONS=detect_leaks=0 ./build/fuzz/fuzz_tls_201 $(or $(FUZZ_ITERS),20000) $(or $(FUZZ_SEED),1)

fuzz-net:
	@mkdir -p build/fuzz
	$(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined $(TEST_INC) tests/fuzz_net.c tests/stubs_netif.c src/net/net.c src/net/ip.c src/net/udp.c src/net/tcp.c -o build/fuzz/fuzz_net
	./build/fuzz/fuzz_net $(or $(FUZZ_ITERS),20000) $(or $(FUZZ_SEED),1)
	@echo "FUZZ-NET OK"

# PARCHE 088: fuzzing del lector de PDF
fuzz-pdf:
	@mkdir -p build/fuzz
	python3 tests/pdf_seeds.py build/fuzz/pdf
	$(HOST_CC) -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 tests/test_pdf.c src/apps/pdf.c src/apps/web_inflate.c src/apps/web_img.c src/apps/bmp_dec.c src/apps/web_jpeg.c src/core/jpeg.c -o build/fuzz/test_pdf
	ASAN_OPTIONS=detect_leaks=0 ./build/fuzz/test_pdf --fuzz $(or $(FUZZ_ITERS),3000) $(or $(FUZZ_SEED),1) build/fuzz/pdf/*.pdf

# PARCHE 029: fuzzing de decodificadores con ASAN+UBSAN (necesita Pillow para crear las semillas)
fuzz:
	@mkdir -p build/fuzz
	python3 tests/fuzz_seeds.py build/fuzz/seeds
	$(HOST_CC) -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang tests/fuzz_decoders.c src/apps/web_img.c src/apps/bmp_dec.c src/apps/web_jpeg.c src/apps/web_inflate.c src/core/jpeg.c -o build/fuzz/fuzz_decoders
	./build/fuzz/fuzz_decoders $(or $(FUZZ_ITERS),2000) $(or $(FUZZ_SEED),1) build/fuzz/seeds/*
	@echo "FUZZ OK"

# SOMA_PARCHE_004_CI: lo que ejecuta la integracion continua
ci:
	$(MAKE) test STRICT=1
	python3 tools/audit.py --strict

# SOMA_939_CI_RAPIDA: lo mismo que make ci (las mismas ordenes de make test con STRICT=1 y la auditoria), en paralelo y con la cache de
# compilacion: lo que pasa GitHub. Lo que falla en paralelo se repite solo; de lo que falla de verdad sale su registro y, en GitHub,
# una anotacion con la prueba. Si la herramienta no puede ir (salida 3), make ci en serie.
ci-rapido:
	@python3 tools/pruebas_rapidas.py STRICT=1 $(RAPIDO); r=$$?; \
	if [ $$r -ge 3 ]; then echo "ci-rapido: la herramienta de pruebas rapidas no ha podido ir: make ci en serie"; $(MAKE) ci; exit $$?; fi; \
	if [ $$r -ne 0 ]; then exit $$r; fi
	python3 tools/audit.py --strict
.PHONY: ci-rapido

# SOMA_689_CI: lo mismo que el trabajo «Compilar y arrancar (x86_64)» de GitHub (.github/workflows/ci.yml), con una orden.
# make test no arranca el sistema: lo que solo se ve en QEMU (como fault-check, que usa la Terminal de verdad) se comprueba aqui.
.PHONY: ci-nucleo
# SOMA_933_COPIAS_QUIETAS: todos los pasos con WERROR=1 (sin el, size-check y boot-smoke recompilaban el nucleo sin -Werror y el
# siguiente make WERROR=1 otra vez)
ci-nucleo:
	$(MAKE) ARCH=x86_64 WERROR=1
	$(MAKE) ARCH=x86_64 WERROR=1 size-check SIZE_FALLAR=90
	$(MAKE) ARCH=x86_64 WERROR=1 boot-smoke BOOT_MAX_S=30
	$(MAKE) ARCH=x86_64 WERROR=1 cpu-matrix
	$(MAKE) ARCH=x86_64 WERROR=1 sbx-check
	$(MAKE) ARCH=x86_64 WERROR=1 idle-check
	$(MAKE) ARCH=x86_64 WERROR=1 fault-check
	$(MAKE) ARCH=x86_64 WERROR=1 soak-check

# SOMA_759_BANCO_SNES: cuanto cuesta un cuadro de la Super Nintendo y cada modo de imagen, con el codigo compilado como en el proceso
# de la partida (emusvc: -O2 -mgeneral-regs-only, sin SSE). make banco-emu [BANCO_ROM=juego.sfc] [BANCO_N=600]. No cuenta como
# prueba: da numeros para comparar antes y despues de un cambio (docs/PARCHE_759_BANCO_SNES.md). Con valgrind, el reparto por
# funcion: valgrind --tool=callgrind build/banco/banco_emu_759 perfil ROM 120 && callgrind_annotate callgrind.out.*
BANCO_SRCS = src/apps/cpu65816.c src/apps/spc700.c src/apps/snes.c src/apps/snes_ppu.c src/apps/snes_apu.c src/apps/emu_filtro.c
BANCO_ROM ?= build/tests/snes_banco_759.sfc
BANCO_CFLAGS = -std=gnu11 -O2 -fno-stack-protector -g -Isrc/apps -Isrc/core $(if $(filter x86_64 amd64,$(HOST_MACHINE)),-march=x86-64 -mgeneral-regs-only,)
# SOMA_800_ESCRITORIO_MEDIR: un uso del escritorio siempre igual en QEMU (ventanas, raton y rueda) medido con escritorio medir.
# make banco-escritorio [BANCO_ARGS='--guarda antes.txt']
.PHONY: banco-escritorio
# SOMA_809_TURNO_QUIEN: de que funcion es una direccion que da 'escritorio latencia' (con el soma.elf de esa misma compilacion)
donde:
	@if [ -z "$(DIR)" ]; then echo "uso: make donde DIR=0x... (la direccion de 'escritorio latencia')"; exit 2; fi
	@ELF=build/x86_64/soma.elf; T=$$(command -v addr2line || command -v llvm-addr2line || command -v x86_64-linux-gnu-addr2line); \
	if [ -z "$$T" ]; then echo "falta addr2line (binutils o llvm)"; exit 2; fi; $$T -f -e $$ELF $(DIR) | head -1
.PHONY: donde

banco-escritorio: all
	python3 tools/escritorio_banco.py $(BANCO_ARGS)

.PHONY: banco-emu banco-pagina
# SOMA_843: banco de velocidad del motor JS (bibliotecas reales y tareas tipicas) en el anfitrion, -O2. Necesita las bibliotecas:
# sh tools/banco_web/prepara.sh. make banco-js [BANCO_JS_ARGS="--guarda antes.txt" | "--compara antes.txt"]. No cuenta como prueba.
banco-js:
	@mkdir -p build/banco
	$(HOST_CC) -std=gnu11 -O2 -g -w -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/banco_js_843.c src/apps/web_js_*.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_css.c src/apps/web_net.c $(SIN_RESOLVER) -o build/banco/banco_js_843
	./build/banco/banco_js_843 $(BANCO_JS_ARGS)

# SOMA_844: banco de lo que no es JS en el navegador (HTML, cascada CSS, maquetar, pintar) con huella de cajas y pixeles, y tiempos
# de decodificar imagenes. make banco-pagina [BANCO_PAG_ARGS="--guarda antes.txt" | "--compara antes.txt"]. No cuenta como prueba.
banco-pagina:
	@mkdir -p build/banco
	$(HOST_CC) -std=gnu11 -O2 -g -w -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/banco_pagina_844.c tests/layhost/fbhost.c tests/layhost/fbtarget.c src/apps/web_layout.c src/apps/web_css.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_font.c src/ui/soma_fonts.c $(SIN_RESOLVER) -o build/banco/banco_pagina_844
	./build/banco/banco_pagina_844 $(BANCO_PAG_ARGS)
	$(HOST_CC) -std=gnu11 -O2 -g -w -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Itests tests/test_jpeg_rapido_844.c src/apps/web_img.c src/apps/bmp_dec.c src/apps/web_jpeg.c src/apps/web_inflate.c src/core/jpeg.c -o build/banco/jpeg_rapido_844
	./build/banco/jpeg_rapido_844 --tiempo $(wildcard tools/banco_web/www/img/*)

banco-emu:
	@mkdir -p build/banco build/tests
	python3 tests/snes_banco_759.py build/tests/snes_banco_759.sfc
	for f in $(BANCO_SRCS); do $(HOST_CC) $(BANCO_CFLAGS) -c $$f -o build/banco/$$(basename $$f .c).o || exit 1; done
	$(HOST_CC) -std=gnu11 -O2 -g -Isrc/apps -Isrc/core tests/banco_emu_759.c $(patsubst src/apps/%.c,build/banco/%.o,$(BANCO_SRCS)) -o build/banco/banco_emu_759
	./build/banco/banco_emu_759 snes $(BANCO_ROM) $(or $(BANCO_N),600)
	./build/banco/banco_emu_759 filtros $(BANCO_ROM) 30

# SOMA_760_CARATULAS_YA: cuanto disco hay que esperar al desplazarse por la Juegoteca (exFAT de verdad, disco en memoria que cuenta
# las lecturas). make banco-caratulas [BANCO_N=2000]. Con ANTES=1, contra el jt_caratula.c del 759 (git show), para comparar.
.PHONY: banco-caratulas
banco-caratulas:
	@mkdir -p build/banco
	$(HOST_CC) -std=gnu11 -O2 -g -Isrc/apps -Isrc/core tests/banco_caratulas_760.c src/apps/jt_caratula.c src/apps/juegoteca.c src/core/exfat.c -o build/banco/banco_caratulas_760
	./build/banco/banco_caratulas_760 $(or $(BANCO_N),600)

# SOMA_650_CI_MAC: comprobar desde Linux lo que fallaria en la CI de macOS (Apple Silicon), sin un Mac.
#   make comprueba-mac   compila cada prueba ademas contra las cabeceras de macOS (zig cc; pip install ziglang)
#   make comprueba-arm   compila las pruebas para AArch64 y las ejecuta con qemu-aarch64 (char con signo, como en el Mac)
# Ver docs/PARCHE_650_CI_MAC.md. No forman parte de make ci (tardan; la CI del Mac es la que manda).
# SOMA_757_CI_MAC_ENLAZA: make mac-check = python3 tools/mac_check.py: compila Y ENLAZA para macOS las ordenes del compilador de
# make test, sin ejecutar las pruebas y solo lo que ha cambiado (va dentro de tools/github_check.py, en cada parche).
.PHONY: mac-check
mac-check:
	python3 tools/mac_check.py
comprueba-mac:
	@python3 -c "import ziglang" 2>/dev/null || { echo "falta zig: pip install ziglang"; exit 1; }
	@rm -f build/ci_mac.txt; mkdir -p build
	-PATH="$(CURDIR)/tools/ci_mac/mac:$$PATH" SOMA_CI_MAC_LOG="$(CURDIR)/build/ci_mac.txt" $(MAKE) -k test STRICT=1
	@python3 tools/ci_mac/resumen.py build/ci_mac.txt
comprueba-arm:
	@command -v qemu-aarch64 >/dev/null && command -v aarch64-linux-gnu-gcc >/dev/null || { echo "faltan qemu-user y gcc-aarch64-linux-gnu"; exit 1; }
	rm -rf build/tests
	PATH="$(CURDIR)/tools/ci_mac/arm:$$PATH" PYTHONPATH="$(CURDIR)/tools/ci_mac/arm" $(MAKE) -k test STRICT=1

# SOMA_152: navegador fluido (anillo, desplazamiento suave, :hover selectivo, Bloom de clases, arena estable)
web152-test:
	@mkdir -p build/tests
	$(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -Werror -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 tests/test_web_fluido_152.c src/apps/web_css.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c -o build/tests/test_web_fluido_152
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_web_fluido_152

# Requiere la imagen compilada (make ARCH=...) y QEMU instalado
# SOMA_300_CI: limite de tiempo del arranque de prueba (en x86_64). En tu equipo, 6 s; la CI de GitHub (QEMU sin KVM y
# maquinas compartidas) usa BOOT_MAX_S=30.
BOOT_MAX_S ?= 6
boot-smoke:
	python3 tools/boot_smoke.py --arch $(ARCH) $(if $(filter x86_64,$(ARCH)),--max-seconds $(BOOT_MAX_S))

# PARCHE 138: servicios aislados en ring 3 (ataques al aislamiento, imagenes vs referencia, fuzzing, concurrencia) + pruebas de ring 3, en QEMU
sbx-check:
	python3 tools/sbx_check.py --web --srcfs

# SOMA_880_CI_NUCLEOS: los servicios aislados con 4 nucleos: el hilo principal en un nucleo propio (871) y la TLB (878)
sbx-check-np:
	python3 tools/sbx_check.py --smp 4 --tests sbx

# Arranca en QEMU con varias CPU (qemu64 sin RDRAND, Nehalem, max) y comprueba que no hay panico y que HTTP responde (x86_64)
cpu-matrix:
	python3 tools/cpu_matrix.py

# SOMA_310_PRESUPUESTO: cuanto ocupa el nucleo frente a su limite de 46 MiB (linker_x86_64.ld) y que es lo que mas ocupa.
# Avisa desde el 85 %; la CI falla desde el 90 % (SIZE_FALLAR=90), antes de que el enlazador corte de golpe al 100 %.
SIZE_FALLAR ?= 100
BSS_MAX ?= 10   # SOMA_1628_BSS_PEREZOSO: MiB de .bss que se admiten (hoy 8,0; antes del 1628 eran 46,5)
size-check:
	python3 tools/size_check.py build/x86_64/soma.elf --fallar-en $(SIZE_FALLAR) --max-bss $(BSS_MAX)

# Falla si el SO vuelve a consumir CPU en reposo (solo Linux + QEMU, x86_64)
idle-check:
	python3 tools/idle_check.py

# SOMA_577_EMULADORES_FUERA: las cinco consolas en su proceso de ring 3 (jugar, guardar, cargar, parar, un emulador que se rompe)
.PHONY: consolas-check
consolas-check: all
	python3 tests/prueba_consolas_577.py

# SOMA_733_GESTOR_DESCARGAS: bajar a trozos de un servidor del anfitrion, pausar, reanudar, y un .gb desde el navegador
.PHONY: descargas-check
descargas-check: all
	python3 tests/prueba_descargas_733.py

# SOMA_393_PRUEBA_LARGA: uso prolongado en QEMU (ventanas, Python, JS, C, hoja, archivos) buscando fugas y corrupcion del monticulo.
# Requiere la imagen x86_64 compilada. SOAK_RONDAS=20 para una pasada mas larga (cada ronda tarda unos segundos).
soak-check:
	python3 tools/soak_check.py --rondas $(or $(SOAK_RONDAS),20)   # SOMA_641: 20 (eran 12)

# Provoca un panic y un cuelgue en QEMU y comprueba backtrace + vigilante (x86_64)
fault-check:
	python3 tools/fault_check.py

# SOMA_468_HZ_RED: recorrido del escritorio en QEMU (serie Horizonte): ventanas, rendimiento y lo que anada cada fase (x86_64)
hz-check:
	python3 tools/hz_recorrido.py $(if $(HZ_CAPTURAS),--capturas $(HZ_CAPTURAS))
.PHONY: hz-check

# SOMA_539_MEDIDA_BASE: cuanto descansa la CPU (HLT), despertares por segundo y memoria de cada aplicacion, en QEMU (x86_64, Linux).
# PERF_ESCENARIOS=vacio,dibujar,... o PERF_TODAS=1. Los limites se van ajustando con los parches que bajan el consumo.
# SOMA_574_RENDIMIENTO: umbrales tras las fases 1 y 2 (medidos en QEMU TCG el 7-12-2026: escritorio vacio ~3 % de CPU activa y ~90
# despertares por segundo; Dibujar o la Terminal quietas, 5-7 %). Antes: 10, 45 y 1500 (vacio 10-17 %, ventanas 36-37 %, ~2.000).
PERF_MAX_VACIO ?= 8
PERF_MAX_VENTANA ?= 25
PERF_MAX_DESPERTARES ?= 250
perf-check:
	python3 tools/perfil_reposo.py $(if $(PERF_ESCENARIOS),--escenarios $(PERF_ESCENARIOS)) $(if $(PERF_TODAS),--todas) \
		--max-activo-vacio $(PERF_MAX_VACIO) --max-activo-ventana $(PERF_MAX_VENTANA) --max-despertares $(PERF_MAX_DESPERTARES)
.PHONY: perf-check

# SOMA_544_PIXELES_IGUALES: que un cambio no altere ni un pixel. Antes del cambio: make pixeles-ref; despues (con make hecho):
# make pixeles-check. PIX_TODAS=1 captura las 33 aplicaciones; las pantallas distintas quedan en build/pixeles_dif.
PIX_REF ?= build/pixeles_ref
pixeles-ref:
	python3 tools/pixeles_iguales.py --guarda $(PIX_REF) $(if $(PIX_TODAS),--todas)
pixeles-check:
	python3 tools/pixeles_iguales.py --compara $(PIX_REF) --diferencias build/pixeles_dif
.PHONY: pixeles-ref pixeles-check

.PHONY: web152-test all clean test fuzz fuzz-web fuzz-js fuzz-http fuzz-tls fuzz-net fuzz-hw fuzz-nvme fuzz-xhci fuzz-hid fuzz-msc fuzz-fat audit ci boot-smoke cpu-matrix sbx-check idle-check fault-check

# SOMA_143A_BROWSER_NET: 2 modos, sin sockets ni QEMU, fail-closed.
.PHONY: browser-boundary-test
# SOMA_267_DISCOS: -D_FORTIFY_SOURCE=0: en macOS, con -O1, el SDK convierte memcpy/memmove/memset en macros y src/core/mem.h no compilaba
BB_FORTIFY = -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0
browser-boundary-test:
	@mkdir -p build/tests
	$(HOST_CC) -std=gnu11 -O1 $(BB_FORTIFY) -Wall -Wextra -Werror -DSOMA_BROWSER_NET_TEST=1 -DSOMA_BROWSER_NET_RING3=0 -Isrc -Isrc/core -Isrc/apps tests/test_browser_boundary.c -o build/tests/test_browser_boundary_0
	./build/tests/test_browser_boundary_0
	$(HOST_CC) -std=gnu11 -O1 $(BB_FORTIFY) -Wall -Wextra -Werror -DSOMA_BROWSER_NET_TEST=1 -DSOMA_BROWSER_NET_RING3=1 -Isrc -Isrc/core -Isrc/apps tests/test_browser_boundary.c -o build/tests/test_browser_boundary_1
	./build/tests/test_browser_boundary_1

# SOMA_262_PUBLICAR: pruebas en el anfitrion del LCM (253-258), el orbe (259) y los tamanos del LLM (260). Unos segundos y sin
# Docker; las pasa subir_github.py antes de subir y forman parte de make test (y de la CI).
LCM_TEST_CFLAGS = -std=gnu11 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined $(if $(filter 1,$(STRICT)),-Werror)
pruebas-lcm:
	@mkdir -p build/tests
	python3 tests/test_lcm_ajuste_276.py   # SOMA_276_LCM
	$(HOST_CC) $(LCM_TEST_CFLAGS) -O2 -Isrc/agent tests/test_lcm_ordenes_253.c -o build/tests/test_lcm_ordenes_253
	$(HOST_CC) $(LCM_TEST_CFLAGS) -O1 -Isrc/agent tests/test_lcm_257.c -o build/tests/test_lcm_257
	$(HOST_CC) $(LCM_TEST_CFLAGS) -O1 -Isrc/agent tests/test_lcm_258_ordenes.c -o build/tests/test_lcm_258_ordenes
	$(HOST_CC) $(LCM_TEST_CFLAGS) -O1 -Isrc/ui tests/test_orbe_259.c -o build/tests/test_orbe_259
	$(HOST_CC) $(LCM_TEST_CFLAGS) -O1 -Isrc/agent tests/test_llm_tam_260.c -o build/tests/test_llm_tam_260
	$(HOST_CC) $(LCM_TEST_CFLAGS) -O1 -Isrc/agent tests/test_aviso_266.c -o build/tests/test_aviso_266   # SOMA_266_AVISO
	$(HOST_CC) $(LCM_TEST_CFLAGS) -O1 -Isrc/ui tests/test_orbe_266.c -o build/tests/test_orbe_266
	$(HOST_CC) $(LCM_TEST_CFLAGS) -O1 -Isrc/agent tests/test_lcm_286.c -o build/tests/test_lcm_286   # SOMA_286_YOUTUBE
	$(HOST_CC) $(LCM_TEST_CFLAGS) -O1 -Isrc/agent tests/test_lcm_375.c -o build/tests/test_lcm_375   # SOMA_375_ORBE_APPS
	$(HOST_CC) -ffreestanding -mgeneral-regs-only -O2 -Wall -Wextra -Werror -Wno-unused-function -Isrc/agent -c tests/test_lcm_257_nucleo.c -o build/tests/lcm_nucleo_257.o
	$(HOST_CC) -ffreestanding -mgeneral-regs-only -O2 -Wall -Wextra -Werror -Wno-unused-function -Isrc/ui -Isrc/apps -c tests/test_orbe_259_nucleo.c -o build/tests/orbe_nucleo_259.o
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_lcm_ordenes_253
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_lcm_257
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_lcm_258_ordenes
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_orbe_259
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_llm_tam_260
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_aviso_266
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_orbe_266
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_lcm_286
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_lcm_375

# SOMA_265_CC: el compilador de C en el anfitrion (solo Linux x86_64: ejecuta los .elf de SOMA con tests/somaemu_265.c; en macOS
# avisa y no hace nada) y el programador en modo C. En QEMU: python3 tests/prueba_cc_265.py
pruebas-cc:
	@mkdir -p build/tests
	$(HOST_CC) $(TEST_CFLAGS) tests/test_coder_c_265.c src/apps/coder_core.c src/apps/mdpy_ref.c src/apps/coder_estructura.c tests/stubs_common.c tests/stubs_lang.c src/lang/lang.c src/lang/vm.c src/lang/lexer.c -o build/tests/test_coder_c_265
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_coder_c_265
	HOST_CC="$(HOST_CC)" python3 tests/test_cc_265.py $(if $(filter 1,$(RAPIDO)),--rapido)

# SOMA_274_JS: la orden js. El nucleo de js (consola, input, fs, ventana, temporizadores) con ASan/UBSan y el programa de ring 3 real
# (src/user/jsrun.c) ejecutado en el anfitrion Linux x86_64 con el motor compilado como en SOMA. Sin Docker ni compilador cruzado.
pruebas-js:
	@mkdir -p build/tests
	@echo "[prueba] test_jsrun_274"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_jsrun_274.c src/apps/jsrun_core.c src/apps/web_js_*.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_css.c src/apps/web_net.c $(SIN_RESOLVER) -o build/tests/test_jsrun_274 2>/dev/null; then ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0 ./build/tests/test_jsrun_274; else echo "== test_jsrun_274: no compila en este equipo: SE OMITE"; fi
	CC="$(HOST_CC)" sh tests/jsrun_host_274/run.sh
	python3 tests/test_js_manifiesto_274.py
	python3 tests/test_html_manifiesto_275.py
	@echo "[prueba] test_html_275"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Itests tests/test_html_275.c src/apps/htmlproj.c src/apps/web_js_*.c src/apps/web_f64.c src/apps/web_regex.c src/apps/web_html.c src/apps/web_css.c src/apps/web_net.c $(SIN_RESOLVER) -o build/tests/test_html_275 2>/dev/null; then ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0 ./build/tests/test_html_275; else echo "== test_html_275: no compila en este equipo: SE OMITE"; fi
	$(HOST_CC) $(TEST_CFLAGS) tests/test_coder_js_275.c src/apps/coder_core.c src/apps/mdpy_ref.c src/apps/coder_estructura.c tests/stubs_common.c tests/stubs_lang.c src/lang/lang.c src/lang/vm.c src/lang/lexer.c -o build/tests/test_coder_js_275
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_coder_js_275
	$(HOST_CC) $(TEST_CFLAGS) tests/test_web_html_290.c src/apps/coder_core.c src/apps/mdpy_ref.c src/apps/coder_estructura.c tests/stubs_common.c tests/stubs_lang.c src/lang/lang.c src/lang/vm.c src/lang/lexer.c -o build/tests/test_web_html_290   # SOMA_290_VOZ_CODIGO
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_web_html_290

# SOMA_277_MEMORIA: el nucleo de la memoria (memorIA portada a C) con ASan/UBSan: fechas, vectores int8, busqueda, sustitucion temporal,
# canal lexical, lectura de las respuestas del LLM, contexto del prompt y guardado por fragmentos con CRC (corrupcion y truncado). Sin Docker.
# SOMA_281_ARREGLOS: LeakSanitizer no existe en macOS (ASAN_OPTIONS=$(ASAN_FUGAS) aborta alli); como el resto de pruebas, detect_leaks=0
# SOMA_285_CHAT: la aplicacion de chat (historial, conversacion de varios turnos con el modelo, Markdown + LaTeX, y la aplicacion entera
# dibujada en el anfitrion). Capturas: ./build/tests/test_chatapp_285 CARPETA
pruebas-chat:
	@mkdir -p build/tests
	$(HOST_CC) $(TEST_CFLAGS) -O1 -Isrc/apps -Isrc/agent tests/test_chat_285.c src/apps/chat_core.c src/apps/chat_md.c src/apps/tex.c src/agent/llm_proto.c -o build/tests/test_chat_285
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_chat_285
	@echo "[prueba] test_chatapp_285"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -DWEB_HOST_TEST -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_chatapp_285.c tests/stubs_fb_nada.c src/apps/chat_core.c src/apps/chat_md.c src/apps/tex.c src/ui/textfield.c tests/layhost/fbhost.c src/apps/web_font.c src/ui/soma_fonts.c src/agent/llm_proto.c src/core/png_enc.c -lm -o build/tests/test_chatapp_285; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_chatapp_285; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_chatapp_285: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)): SE OMITE"; fi

pruebas-memoria:
	@mkdir -p build/tests
	$(HOST_CC) $(TEST_CFLAGS) -Isrc/agent tests/test_memoria_277.c src/agent/memoria_core.c -o build/tests/test_memoria_277
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_memoria_277
	$(HOST_CC) $(TEST_CFLAGS) -Isrc/agent tests/test_llm_proto_278.c src/agent/llm_proto.c -o build/tests/test_llm_proto_278   # SOMA_278_EMBEDDINGS
	./build/tests/test_llm_proto_278
	python3 tests/test_lanzador_emb_278.py
	python3 tests/test_strata_355.py   # SOMA_355_STRATA (en QEMU, a mano: python3 tests/prueba_strata_qemu_355.py)
	$(HOST_CC) $(TEST_CFLAGS) -DPLATFORM_X86 -Isrc/agent tests/test_memoria_279.c src/agent/memoria_core.c -lm -o build/tests/test_memoria_279   # SOMA_279_SUENO
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_memoria_279
	python3 tests/test_exporta_280.py build/tests/f280   # SOMA_280_IMPORTAR
	$(HOST_CC) $(TEST_CFLAGS) -DPLATFORM_X86 -Isrc/agent tests/test_memoria_280.c src/agent/memoria_core.c -lm -o build/tests/test_memoria_280
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_memoria_280 build/tests/f280
	$(HOST_CC) $(TEST_CFLAGS) -DPLATFORM_X86 -Isrc/agent tests/test_memoria_283.c src/agent/memoria_core.c -lm -o build/tests/test_memoria_283   # SOMA_283_MEMORIA_APP
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_memoria_283
	@echo "[prueba] test_memview_283"; if $(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DPLATFORM_X86 -DWEB_HOST_TEST -Itests -Isrc -Isrc/core -Isrc/drivers -Isrc/fs -Isrc/net -Isrc/ui -Isrc/apps -Isrc/agent -Isrc/lang -Isrc/arch/x86_64 -Isrc/fonts -Isrc/icons tests/test_memview_283.c tests/stubs_fb_nada.c src/ui/textfield.c tests/layhost/fbhost.c src/apps/web_font.c src/ui/soma_fonts.c src/agent/memoria_core.c src/agent/llm_proto.c src/apps/agenda_core.c src/core/png_enc.c -lm -o build/tests/test_memview_283; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_memview_283; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_memview_283: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)): SE OMITE"; fi
	@echo "[prueba] test_memoria_glue_279"; if $(HOST_CC) $(TEST_CFLAGS) -DPLATFORM_X86 tests/test_memoria_glue_279.c src/agent/memoria_core.c src/agent/llm_proto.c src/apps/agenda_core.c -o build/tests/test_memoria_glue_279; then ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_memoria_glue_279 build/tests/f280; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "== test_memoria_glue_279: no compila en este equipo ($(HOST_SO) $(HOST_MACHINE)): SE OMITE"; fi

# SOMA_267_DISCOS: el pendrive en cuatro particiones. El exFAT del nucleo frente a mkfs.exfat/fsck.exfat (exfatprogs) y a una segunda
# implementacion (EXREF=), las herramientas de tools/ (soma_disco.py, somafs.py, datos.py) frente al codigo C real del nucleo, la
# migracion de pendrives antiguos y el agrandado del primer arranque con cortes de luz. Sin Docker; RAPIDO=1 para la tanda corta.
# Lo que necesita herramientas que no estan (fsck.exfat, fsck.fat, pyfatfs) se dice y se salta.
pruebas-discos:
	@mkdir -p build/tests
	$(HOST_CC) -std=gnu11 -ffreestanding -mgeneral-regs-only -O2 -Wall -Wextra -Werror -Isrc/core -c src/core/exfat.c -o build/tests/exfat_nucleo.o
	$(HOST_CC) -std=gnu11 -ffreestanding -mgeneral-regs-only -O2 -Wall -Wextra -Werror -Isrc/core -c src/core/unidades.c -o build/tests/unidades_nucleo.o
	$(HOST_CC) -std=gnu11 -ffreestanding -mgeneral-regs-only -O2 -Wall -Wextra -Werror -Isrc/core -c src/core/discos_core.c -o build/tests/discos_nucleo.o   # SOMA_331_DISCOS
	$(HOST_CC) $(TEST_CFLAGS) -Isrc/core tests/test_discos_331.c src/core/discos_core.c -o build/tests/test_discos_331 && ./build/tests/test_discos_331
	CC="$(HOST_CC)" python3 tests/test_exfat_267.py $(if $(filter 1,$(RAPIDO)),--rapido)
	CC="$(HOST_CC)" python3 tests/test_datos_267.py $(if $(filter 1,$(RAPIDO)),--rapido)
	CC="$(HOST_CC)" python3 tests/test_unidades_267.py $(if $(filter 1,$(RAPIDO)),--rapido)
	python3 tests/test_soma_disco_267.py $(if $(filter 1,$(RAPIDO)),--rapido)

# SOMA_264_LANG: las pruebas de SOMA-LANG y del programador sueltas (las usa el parche 264 al comprobar; make test ya las pasa)
pruebas-lang:
	@mkdir -p build/tests
	$(HOST_CC) $(TEST_CFLAGS) tests/test_lang.c tests/stubs_common.c tests/stubs_lang.c src/lang/lang.c src/lang/vm.c src/lang/lexer.c -o build/tests/test_lang
	$(HOST_CC) $(TEST_CFLAGS) tests/test_lang_264.c tests/stubs_common.c tests/stubs_lang.c src/lang/lang.c src/lang/vm.c src/lang/lexer.c -o build/tests/test_lang_264
	$(HOST_CC) $(TEST_CFLAGS) tests/test_coder_sim.c src/apps/coder_core.c src/apps/mdpy_ref.c src/apps/coder_estructura.c tests/stubs_common.c tests/stubs_lang.c src/lang/lang.c src/lang/vm.c src/lang/lexer.c -o build/tests/test_coder_sim
	$(HOST_CC) $(TEST_CFLAGS) tests/test_coder_estructura_516.c src/apps/coder_estructura.c tests/stubs_common.c tests/stubs_lang.c src/lang/lang.c src/lang/vm.c src/lang/lexer.c -o build/tests/test_coder_estructura_516   # SOMA_516_PROGRAMADOR
	$(HOST_CC) $(TEST_CFLAGS) tests/test_coder_235.c src/apps/coder_core.c src/apps/mdpy_ref.c src/apps/coder_estructura.c tests/stubs_common.c tests/stubs_lang.c src/lang/lang.c src/lang/vm.c src/lang/lexer.c -o build/tests/test_coder_235
	$(HOST_CC) $(TEST_CFLAGS) tests/test_coder_py_239.c src/apps/coder_core.c src/apps/mdpy_ref.c src/apps/coder_estructura.c tests/stubs_common.c tests/stubs_lang.c src/lang/lang.c src/lang/vm.c src/lang/lexer.c -o build/tests/test_coder_py_239
	$(HOST_CC) $(TEST_CFLAGS) tests/test_coder_grande_599.c src/apps/coder_core.c src/apps/mdpy_ref.c src/apps/coder_estructura.c tests/stubs_common.c tests/stubs_lang.c src/lang/lang.c src/lang/vm.c src/lang/lexer.c -o build/tests/test_coder_grande_599   # SOMA_599_PROGRAMADOR_GRANDE
	$(HOST_CC) $(TEST_CFLAGS) -O1 -DCE_PRUEBAS tests/test_codeedit_599.c src/apps/codeedit.c tests/stubs_common.c -o build/tests/test_codeedit_599   # SOMA_599
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_lang
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_lang_264
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_coder_sim
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_coder_estructura_516
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_coder_235
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_coder_py_239
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_coder_grande_599
	ASAN_OPTIONS=detect_leaks=0 ./build/tests/test_codeedit_599

# SOMA_639_PRES_PRO: las partes incluidas (.inc) tambien obligan a recompilar
$(BUILD)/pres_core.o: src/apps/pres_datos.inc
$(BUILD)/pres_pptx.o: src/apps/pres_pptx_pro.inc
$(BUILD)/pres_pptx_lee.o: src/apps/pres_pptx_lee_pro.inc
