; SOMA_1214_PC_SVGA: las tres rutinas de 32 bits que VBE 2.0 da a los programas de modo protegido (INT 10h, 4F0Ah). Los bytes van en src/apps/pc_svga.c.
; nasm -f bin tests/asm/pc_vbe_pm_1214.asm -o /tmp/pm.bin && xxd -i /tmp/pm.bin
        bits 32
        dw ventana, inicio, paleta, 0
ventana:                                ; BX = 0, DX = ventana de 64 KB
        test bh, bh
        jnz .n
        push edx
        push edx
        mov ax, 5
        mov dx, 1CEh
        out dx, ax
        inc edx
        pop eax
        out dx, ax
        pop edx
.n:     mov ax, 4Fh
        ret
inicio:                                 ; BL = 0 u 80h, DX:CX = principio de la pantalla, en grupos de 4 bytes
        push edx
        push edx
        mov ax, 10h
        mov dx, 1CEh
        out dx, ax
        inc edx
        mov eax, ecx
        out dx, ax
        dec edx
        mov ax, 11h
        out dx, ax
        inc edx
        pop eax
        out dx, ax
        test bl, 80h
        jz .n
        mov dx, 3DAh
.a:     in al, dx
        test al, 8
        jnz .a
.b:     in al, dx
        test al, 8
        jz .b
.n:     pop edx
        mov ax, 4Fh
        ret
paleta:                                 ; CX colores desde DX, en ES:EDI (azul, verde, rojo, nada)
        push ecx
        push edx
        push edi
        movzx ecx, cx
        jecxz .n
        mov al, dl
        mov dx, 3C8h
        out dx, al
        inc edx
.c:     mov al, [es:edi + 2]
        out dx, al
        mov al, [es:edi + 1]
        out dx, al
        mov al, [es:edi]
        out dx, al
        add edi, 4
        dec ecx
        jnz .c
.n:     pop edi
        pop edx
        pop ecx
        mov ax, 4Fh
        ret
