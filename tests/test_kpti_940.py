#!/usr/bin/env python3
"""SOMA_940_KPTI: comprobaciones de las fuentes de KPTI (aislamiento de las tablas de paginas del nucleo, contra Meltdown).

El comportamiento se prueba en QEMU (sbx-check, sbx-check-np, fault-check y soak-check arrancan con una CPU Intel y exigen la
linea "KPTI: activa") y el par de PML4 en tests/test_kpti_940.c. Aqui se vigila lo que una edicion descuidada romperia sin que
una prueba corta lo viera: todo lo que se ejecuta con el CR3 de un proceso esta en .kpti_texto, ningun camino vuelve a ring 3
sin pasar por kpti_iret o por el sysretq que cambia de PML4, los vectores IST del ensamblador son los de la IDT, la PML4 del
nucleo esta en una frontera de 8 KiB y kpti_iniciar va antes del primer proceso y de los demas nucleos."""
import re
import sys
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
fallos = 0
comprobaciones = 0


def comprueba(cond, que):
    global fallos, comprobaciones
    comprobaciones += 1
    if not cond:
        fallos += 1
        print("  FALLO: " + que)


def lee(r):
    return (RAIZ / r).read_text(encoding="utf-8", errors="replace")


boot = lee("src/arch/x86_64/boot.s")
idt = lee("src/arch/x86_64/idt.c")
usr = lee("src/arch/x86_64/usermode.c")
smp = lee("src/arch/x86_64/smp.c")
vmm = lee("src/arch/x86_64/vmm.c")
kpti = lee("src/arch/x86_64/kpti.c")
kh = lee("src/arch/x86_64/kpti.h")
ld = lee("linker_x86_64.ld")
kern = lee("src/core/kernel.c")
mk = lee("Makefile")

# --- enlazador: las dos secciones, en paginas propias y dentro de .text / .data
comprueba(re.search(r"\.text ALIGN\(4096\)[^}]*KEEP\(\*\(\.multiboot\)\)\s*/\*[^*]*\*/\s*\. = ALIGN\(4096\);\s*__kpti_texto_start = \.;\s*KEEP\(\*\(\.kpti_texto\)\)\s*\. = ALIGN\(4096\);\s*__kpti_texto_end = \.;", ld, re.S) is not None,
          "linker: .kpti_texto en paginas propias dentro de .text, tras la cabecera multiboot")
comprueba(re.search(r"__kpti_datos_start = \.;\s*KEEP\(\*\(\.kpti_datos\)\)\s*\. = ALIGN\(4096\);\s*__kpti_datos_end = \.;\s*\*\(\.data\*\)", ld) is not None,
          "linker: .kpti_datos en su pagina, antes del resto de .data")
comprueba('section(".kpti_datos"), aligned(4096))) volatile uint8_t kpti_on' in kpti, "kpti_on vive en .kpti_datos")

# --- boot.s: stubs en .kpti_texto, PML4 alineada a 8 KiB, vectores IST
i_sec = boot.find('.section .kpti_texto, "ax", @progbits')
i_stub0 = boot.find("ISR_NOERR 0\n")
i_rodata = boot.find(".section .rodata", i_sec)
comprueba(0 <= i_sec < i_stub0 < i_rodata, "boot.s: los stubs de interrupcion van en .kpti_texto")
cuerpo = boot[i_sec:i_rodata]
comprueba(".section" not in cuerpo[len('.section .kpti_texto, "ax", @progbits'):], "boot.s: nada cambia de seccion entre los stubs y kpti_iret")
for s in ("isr_common_stub:", "kpti_iret:", "isr_vuelta_iretq:", "KPTI_IPI kpti_smp_wake, smp_wake_stub", "KPTI_IPI kpti_smp_kick, smp_kick_stub", "KPTI_IPI kpti_smp_tlb, smp_tlb_stub"):
    comprueba(s in cuerpo, "boot.s: " + s + " en .kpti_texto")
comprueba(len(re.findall(r"^\s*iretq\s*$", cuerpo, re.M)) == 1 and "isr_vuelta_iretq:\n    iretq" in cuerpo, "boot.s: un solo iretq (el de kpti_iret, SOMA_773 lo reconoce)")
comprueba(re.search(r"\.align 8192\s+pml4_table:", boot) is not None, "boot.s: la PML4 del nucleo en una frontera de 8 KiB")
ist_asm = sorted(int(x) for x in re.findall(r"cmpq \$(\d+), \\reg", boot))
ist_idt = sorted(int(x) for x in re.findall(r"idt_set_gate_ist\((\d+),", idt))
comprueba(ist_asm == ist_idt and ist_idt == [2, 8, 14, 18], f"vectores IST del ensamblador {ist_asm} = los de la IDT {ist_idt}")
# desplazamientos: entrada con vector+codigo (7 palabras) y rax/rbx; IPI sin ellos (5 palabras)
comprueba("movq 72(%rsp), %rbx\n    subq $72, %rbx" in boot and "movq 64(%rsp), %rax\n    movq %rax, 64(%rbx)" in boot,
          "isr_common_stub: copia 9 palabras desde T - 72 (rbx rax vector codigo rip cs rflags rsp ss)")
comprueba("movq %rax, 64(%rsp)" in boot and "6:  movq 64(%rsp), %rax" in boot, "IST: ranura del CR3 justo encima del marco")
# SOMA_1642_AHORRO_A_PRUEBA (PCID): apagado, la etiqueta no se pone; encendido, todo cambio de tablas vacia la de usuario, y quien entra al nucleo siempre se la quita
comprueba("kpti_pcid_tss;" in kpti and re.search(r"cmpq kpti_pcid_tss\(%rip\), %rcx[^\n]*\n    jne 5f\n    orq \$1, %rax", boot) is not None and "cmpq $0, kpti_pcid_tss(%rip)\\n\"" in usr, "PCID: solo con kpti_pcid_tss, y solo el nucleo 0")
comprueba(len(re.findall(r"btrq \$12, %rax\n    jnc \d+f[^\n]*\n    KPTI_SIN_VACIAR %rax\n    movq %rax, %cr3", boot)) == len(re.findall(r"btrq \$12, %rax", boot)) >= 3, "PCID: cada entrada al nucleo quita la etiqueta 1")
comprueba(all("kpti_vacia = 1;" in x.split("}")[0] for x in re.findall(r"static inline void invlpg(?:_local)?\(uint64_t va\)\s*\{[^}]*\}", vmm) if "VMM_HOST" not in x and "invlpg (%0)" in x)
          and len(re.findall(r"kpti_vacia = 1;\s*__asm__ volatile \(\"mov %0, %%cr3\"", vmm)) == len(re.findall(r"mov %0, %%cr3", vmm)), "PCID: todo cambio de tablas obliga a vaciar la vista de usuario")
comprueba("movq 56(%rsp), %rbx\n    subq $56, %rbx" in boot, "KPTI_IPI: copia 7 palabras desde T - 56")
comprueba("subq $64, %rbx" in boot and "movq 4(%rcx), %rbx" in boot and re.search(r"orq \$0x1000, %rax\n(?:(?!\n(?:iretq|popq)).)*?\n5:  movq %rax, %cr3", boot, re.S) is not None,
          "kpti_iret: marco al trampolin (TSS.rsp0) y PML4 de usuario")
i_ir = boot.find("kpti_iret:")
comprueba(boot.find("cli", i_ir) < boot.find("movq %rax, %cr3", i_ir), "kpti_iret: sin interrupciones antes de cambiar de PML4")

# --- 16 bytes encima de cada IST (la ranura del CR3)
comprueba(idt.count("- 16;") >= 3 and "sizeof(ist1_emergency_stack)] - 16" in idt, "idt.c: IST1-3 con 16 bytes libres encima")
comprueba(smp.count("& ~15ULL) - 16;") == 3, "smp.c: las IST de cada nucleo con 16 bytes libres encima")

# --- ningun iretq/sysretq fuera de los caminos con KPTI
comprueba(re.search(r'"\s*iretq\\n"', usr) is None, "usermode.c: sin iretq propio (usermode_enter salta a kpti_iret)")
comprueba(re.search(r'"\s*iretq\\n"', smp) is None, "smp.c: sin iretq propio (los stubs y smp_user_enter saltan a kpti_iret)")
comprueba(usr.count("jmp kpti_iret") == 1 and smp.count("jmp kpti_iret") == 4, "usermode.c 1 y smp.c 4 saltos a kpti_iret")
m = re.search(r'"\.pushsection \.kpti_texto, \\"ax\\", @progbits\\n"\s*"\.global usermode_syscall_entry\\n"(.*?)"\.popsection\\n"', usr, re.S)
comprueba(m is not None, "usermode.c: la entrada de syscall en .kpti_texto")
if m:
    c = m.group(1)
    comprueba(c.find("btrq $12, %r10") < c.find("movq usermode_cur(%rip), %r10"), "syscall: PML4 del nucleo antes de tocar usermode_cur")
    sr = c.find('"    sysretq\\n"')
    comprueba(c.count('"    sysretq\\n"') == 1 and c.find("orq $0x1000, %rdi") < sr and c.find("popq %r10") < c.find("orq $0x1000, %rdi"),
              "syscall: la pila del usuario a r10 antes de la PML4 de usuario y sysretq despues")
    comprueba("xorl %edi, %edi" in c, "syscall: no devuelve el CR3 al proceso")
comprueba("idt_set_vector(WAKE_VECTOR, kpti_smp_wake)" in smp and "idt_set_vector(KICK_VECTOR, kpti_smp_kick)" in smp and "idt_set_vector(TLB_VECTOR, kpti_smp_tlb)" in smp,
          "smp.c: las IPI entran por las puertas de boot.s")
comprueba("kpti_pon_rsp0(&g_slot[idx].pc->tss.rsp0" in smp and "pc->tss.rsp0 = t;" in smp, "smp.c: trampolin por nucleo y la pila del hilo encima")
comprueba("kpti_pon_rsp0(&kernel_tss.rsp0, rsp0)" in idt, "idt.c: tss_set_rsp0 pasa por kpti_pon_rsp0")

# --- vmm.c: par de PML4
comprueba("pmm_alloc_contig(3)" in vmm and "usr[0] = vmm_kpti_sombra | VMM_FLAG_PRESENT | VMM_FLAG_WRITABLE;" in vmm, "vmm.c: par alineado y sombra sin USER")
comprueba("if (vmm_kpti_sombra) pmm_free_frame((uintptr_t)as + 0x1000);" in vmm, "vmm.c: se libera tambien la PML4 de usuario")

# --- arranque y opciones
i_guarda = kern.find("kpilas_guarda(); }")
i_kpti = kern.find("kpti_iniciar(); }")
i_smp = kern.find("smp_init();")
i_proc = kern.find("usermode_fpu_init();")
comprueba(0 <= i_guarda < i_kpti < i_smp, "kernel.c: kpti_iniciar tras kpilas_guarda y antes de smp_init")
comprueba(i_kpti < i_proc, "kernel.c: kpti_iniciar antes de cualquier proceso")
for s in ('"soma.kpti=off"', '"soma.kpti=on"', "RDCL_NO", "AuthenticAMD", "comprueba(t)", "vmm_kernel_as() & 0x1000"):
    comprueba(s in kpti, "kpti.c: " + s)
comprueba("$(BUILD)/kpti.o" in mk, "Makefile: kpti.o en el nucleo x86_64")
comprueba("test_kpti_940" in mk, "Makefile: las pruebas del parche en make test")
comprueba('default="qemu64,vendor=GenuineIntel"' in lee("tools/sbx_check.py") and '"KPTI: activa" not in text' in lee("tools/sbx_check.py"),
          "sbx_check: CPU Intel por defecto y exige KPTI activa")
comprueba(lee("tools/fault_check.py").count("vendor=GenuineIntel") == 5 and "KPTI no se encendio" in lee("tools/fault_check.py"), "fault_check: SMEP/SMAP + KPTI")
comprueba("vendor=GenuineIntel" in lee("tools/soak_check.py"), "soak_check: con KPTI")
comprueba("idt_kpti" in kh and "kpti_iret" in kh, "kpti.h declara lo que comparten idt.c y boot.s")

print(f"[kpti_940] {comprobaciones} comprobaciones, {fallos} fallos")
sys.exit(1 if fallos else 0)
