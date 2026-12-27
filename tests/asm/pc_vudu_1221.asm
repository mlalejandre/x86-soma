; SOMA_1221_PC_VOODOO: VUDU.COM, la demostracion de la Voodoo de SOMA PC. Esta parte, de 16 bits: busca la tarjeta por la BIOS del bus PCI, pasa a modo
; protegido, llama a la de 32 bits (tests/asm/pc_vudu_1221.c, desde 0400h) y vuelve a DOS. La junta tests/asm/pc_vudu_1221.py
        cpu 586
        org 0x100
        mov ax, 0xB101
        int 0x1A
        jc no
        cmp edx, 0x20494350
        jne no
        mov ax, 0xB102
        mov cx, 1
        mov dx, 0x121A
        xor si, si
        int 0x1A
        jc no
        mov [aparato], bl
        mov ax, 0xB10A
        mov di, 0x10
        int 0x1A
        and cx, 0xFFF0
        mov [placa], ecx
        smsw ax
        test al, 1
        mov dx, t_v86
        jnz dice
        xor eax, eax
        mov ax, cs
        shl eax, 4
        mov [base], eax
        mov [g_cod + 2], ax
        mov [g_dat + 2], ax
        shr eax, 16
        mov [g_cod + 4], al
        mov [g_dat + 4], al
        mov ax, [g_cod + 2]
        mov [g_c16 + 2], ax
        mov [g_d16 + 2], ax
        mov al, [g_cod + 4]
        mov [g_c16 + 4], al
        mov [g_d16 + 4], al
        mov [seg_], cs
        mov eax, [base]
        add eax, gdt
        mov [gdtr + 2], eax
        in al, 0x61                     ; la linea A20 ya la abre la BIOS; por si acaso
        in al, 0x92
        or al, 2
        out 0x92, al
        cli
        mov [pila], sp
        lgdt [gdtr]
        mov eax, cr0
        or al, 1
        mov cr0, eax
        jmp 8:alli
        bits 32
alli:   mov ax, 16
        mov ds, ax
        mov es, ax
        mov ss, ax
        movzx esp, sp
        fninit
        push dword [aparato]
        push dword [base]
        push dword [placa]
        call 0x400
        add esp, 12
        mov [cuadros], eax
        jmp 24:vuelta
        bits 16
vuelta: mov ax, 32
        mov ds, ax
        mov es, ax
        mov ss, ax
        mov eax, cr0
        and al, 0xFE
        mov cr0, eax
        db 0xEA
        dw aqui
seg_:   dw 0
aqui:   mov ax, cs
        mov ds, ax
        mov es, ax
        mov ss, ax
        mov sp, [pila]
        sti
        mov ax, [cuadros]               ; cuadros por segundo, por 10
        xor dx, dx
        mov cx, 10
        div cx
        push dx
        mov di, t_num + 3
.o:     xor dx, dx
        div cx
        add dl, '0'
        dec di
        mov [di], dl
        or ax, ax
        jnz .o
        pop dx
        add dl, '0'
        mov [t_num + 4], dl
        mov dx, t_fin
dice:   mov ah, 9
        int 0x21
        mov ax, 0x4C00
        int 0x21
no:     mov dx, t_no
        jmp dice
        align 8
gdt:    dq 0
g_cod:  dw 0xFFFF, 0, 0x9A00, 0x00CF
g_dat:  dw 0xFFFF, 0, 0x9200, 0x00CF
g_c16:  dw 0xFFFF, 0, 0x9A00, 0x0000
g_d16:  dw 0xFFFF, 0, 0x9200, 0x0000
gdtr:   dw 39
        dd 0
pila:   dw 0
base:   dd 0
placa:  dd 0
aparato: dd 0
cuadros: dd 0
t_no:   db 'Este ordenador no lleva una Voodoo: elige el Pentium o el Pentium MMX.', 13, 10, '$'
t_v86:  db 'Arranca sin EMM386: VUDU necesita el procesador para el solo.', 13, 10, '$'
t_fin:  db 'Voodoo Graphics: '
t_num:  db '   ,0 cuadros por segundo.', 13, 10, '$'
        times 0x300 - ($ - $$) db 0
