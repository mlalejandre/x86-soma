; SOMA_1206_PC_VGA: DIBUJA.COM: 640x480 de 16 colores y el raton de INT 33h: con el izquierdo se pinta, con el derecho se sale. nasm -f bin
        cpu 8086
        org 0x100
        xor ax, ax
        int 0x33
        test ax, ax
        jnz .hay
        mov dx, sin
        mov ah, 9
        int 0x21
        ret
.hay:   mov ax, 0x12
        int 0x10
        mov ax, 8
        xor cx, cx
        mov dx, 479
        int 0x33
        mov ax, 1
        int 0x33
.o:     mov ax, 3
        int 0x33
        test bl, 2
        jnz .f
        test bl, 1
        jz .o
        mov ax, 0x0C0A
        xor bh, bh
        mov si, 4                       ; un cuadro de 4x4
.y:     mov di, 4
.x:     mov ax, 0x0C0A
        int 0x10
        inc cx
        dec di
        jnz .x
        sub cx, 4
        inc dx
        dec si
        jnz .y
        jmp .o
.f:     mov ax, 2
        int 0x33
        mov ax, 3
        int 0x10
        mov dx, fin
        mov ah, 9
        int 0x21
        ret
sin     db 'No hay raton', 13, 10, '$'
fin     db 'Hasta luego', 13, 10, '$'
