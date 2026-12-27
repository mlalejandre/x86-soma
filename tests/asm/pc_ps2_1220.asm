; SOMA_1220_PC_IDE: el raton PS/2 por la BIOS (INT 15h, AH = C2h), como lo usan Windows 3.1 y los controladores de DOS. Sector de arranque: deja en 0500h
; lo que contesta cada funcion y en 0600h, uno detras de otro, los paquetes que le llegan (estado, x, y, z), con la cuenta en 05F0h.
        cpu 286
        org 0x7C00
        xor ax, ax
        mov ds, ax
        mov es, ax
        mov ss, ax
        mov sp, 0x7C00
        mov di, 0x500
        cld
        int 0x11
        stosw
        mov bh, 1                       ; sin rutina puesta, error
        mov ax, 0xC200
        call pide
        mov bh, 3
        mov ax, 0xC205
        call pide
        mov ax, 0xC201
        call pide
        mov bh, 3
        mov ax, 0xC203
        call pide
        mov bh, 2
        mov ax, 0xC202
        call pide
        mov bx, raton
        mov ax, 0xC207
        call pide
        mov bh, 1
        mov ax, 0xC200
        call pide
        xor bh, bh
        mov ax, 0xC206
        call pide
        mov ax, 0xC209                  ; no existe
        call pide
        mov word [0x5F2], 0x1220
.x:     sti
        hlt
        jmp .x
pide:   mov cx, 0x9999
        mov dx, 0x9999
        int 0x15
        pushf
        xchg al, ah
        stosb                           ; AH
        pop ax
        and al, 1
        stosb                           ; acarreo
        mov ax, bx
        stosw
        mov al, cl
        stosb
        mov al, dl
        stosb
        ret
raton:  push bp
        mov bp, sp
        pusha
        push ds
        push es
        xor ax, ax
        mov ds, ax
        mov es, ax
        mov di, [0x5F0]
        shl di, 3
        and di, 0x3FF
        add di, 0x600
        inc word [0x5F0]
        cld
        mov ax, [bp + 12]
        stosw
        mov ax, [bp + 10]
        stosw
        mov ax, [bp + 8]
        stosw
        mov ax, [bp + 6]
        stosw
        pop es
        pop ds
        popa
        pop bp
        retf
        times 510 - ($ - $$) db 0
        dw 0xAA55
