; SOMA_1289_DISCO_WINDOWS: la INT 13h del disco duro por los puertos del disco (F000:8400), para cuando hay un sistema que los vigila. Windows 95 pide un sector a la BIOS y mira si toca los
; puertos de su controlador; si no, da la unidad por ajena y se queda en el «modo de compatibilidad con MS-DOS». Sin nadie que vigile, lo de siempre, que es mucho mas rapido.
; nasm -f bin; tests/asm/pc_hd_1289.py deja sus bytes en src/apps/pc_hd_rom.h
        cpu 286
        org 0x8400
        db 0x0F, 0x3F, 0x8A             ; la hace la BIOS de siempre, o con acarreo si toca por los puertos
        jc puertos
        iret
puertos:
        push ax
        push bx
        push cx
        push dx
        push si
        push di
        push bp
        push es
        push ds
        db 0x0F, 0x3F, 0x8B             ; SI: la orden y la unidad; BL, cuantos; BH, el sector; CX, el cilindro; ES:DI, donde; BP: 1 lee, 2 escribe, 0 sin datos
        cld
        mov dx, 0x3F6                   ; sin avisos: se pregunta
        mov al, 0x0A
        out dx, al
        call libre
        jc fin
        mov dx, 0x1F6
        mov ax, si
        mov al, ah
        out dx, al
        call libre
        jc fin
        mov dx, 0x1F2
        mov al, bl
        out dx, al
        inc dx
        mov al, bh
        out dx, al
        inc dx
        mov al, cl
        out dx, al
        inc dx
        mov al, ch
        out dx, al
        mov dx, 0x1F7
        mov ax, si
        or al, al
        jz acaba
        out dx, al
        or bp, bp
        jz acaba
sector: mov ah, 0x29                    ; un sector, o un error
        call espera
        jc fin
        test al, 0x21
        jnz fallo
        mov dx, 0x1F0
        mov cx, 256
        cmp bp, 1
        jne graba
        rep insw
        jmp short otro
graba:  push ds
        push es
        pop ds
        mov si, di
        rep outsw
        mov di, si
        pop ds
otro:   dec bl
        jnz sector
acaba:  call libre
        jc fin
        test al, 0x21
        jz bien
fallo:  mov dx, 0x1F1
        in al, dx
        mov ah, al
        mov al, 1
        jmp short fin2
fin:    mov ax, 0x8001                  ; no contesta
        jmp short fin2
bien:   xor ax, ax
fin2:   push ax
        mov dx, 0x3F6
        mov al, 8
        out dx, al
        pop ax
        db 0x0F, 0x3F, 0x8C             ; AL: 0, bien; 1, mal, con el motivo en AH
        pop ds
        pop es
        pop bp
        pop di
        pop si
        pop dx
        pop cx
        pop bx
        pop ax
        iret
; espera a que no este ocupado y, con AH, a que salga alguno de esos bits: el estado, en AL; con acarreo, no contesta
libre:  mov ah, 0
espera: push cx
        push dx
        push bx
        mov dx, 0x1F7
        mov bx, 16
        xor cx, cx
vuelta: in al, dx
        test al, 0x80
        jnz aun
        or ah, ah
        jz ya
        test al, ah
        jnz ya
aun:    loop vuelta
        dec bx
        jnz vuelta
        stc
ya:     pop bx
        pop dx
        pop cx
        ret
