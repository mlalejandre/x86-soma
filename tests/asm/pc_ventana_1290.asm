; SOMA_1290_VENTANA_DOS: la INT 10h de la BIOS de SOMA PC (F000:8600). Si los puertos de la grafica estan vigilados (una ventana de MS-DOS en Windows), deja con acarreo una lista de lo que hay que
; escribir en ellos, y aqui se manda con OUT, uno a uno. nasm -f bin; tests/asm/pc_ventana_1290.py deja sus bytes en src/apps/pc_ventana_rom.h
        cpu 286
        org 0x8600
        db 0x0F, 0x3F, 0x10
        jc lista
        iret
lista:  push ax
        push bx
        push dx
        db 0x0F, 0x3F, 0x8D             ; BX, cual de las listas
otro:   db 0x0F, 0x3F, 0x8E             ; DX, el puerto; AH: 0, escribir AL; 1, leer. Con acarreo, no hay mas
        jc fin
        or ah, ah
        jnz lee
        out dx, al
        jmp short otro
lee:    in al, dx
        jmp short otro
fin:    pop dx
        pop bx
        pop ax
        iret
