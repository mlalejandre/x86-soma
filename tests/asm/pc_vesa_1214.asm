; SOMA_1214_PC_SVGA: VESA.COM: dibuja en 800x600 de 65.536 colores (modo 114h) y escribe encima con la BIOS. nasm -f bin
        cpu 386
        org 0x100
        mov ax, 0x4F02
        mov bx, 0x114
        int 0x10
        cmp ax, 0x004F
        jne fin
        mov ax, 0xA000
        mov es, ax
        xor ebx, ebx
        xor dx, dx
        xor bp, bp
.y:     xor si, si
.x:     mov ax, si                      ; rojo hacia la derecha, verde hacia abajo, azul en diagonal
        shr ax, 5
        shl ax, 11
        mov cx, bp
        shr cx, 4
        shl cx, 5
        or ax, cx
        mov cx, si
        add cx, bp
        shr cx, 6
        or ax, cx
        mov [es:bx], ax
        add bx, 2
        jnz .z
        inc dx
        pusha
        mov ax, 0x4F05
        xor bx, bx
        int 0x10
        popa
.z:     inc si
        cmp si, 800
        jne .x
        inc bp
        cmp bp, 600
        jne .y
        mov si, txt
.t:     lodsb
        test al, al
        jz .k
        mov ah, 0x0E
        mov bx, 15
        int 0x10
        jmp .t
.k:     xor ah, ah
        int 0x16
        mov ax, 3
        int 0x10
fin:    ret
txt:    db 13, 10, '  SOMA PC SVGA: 800x600, 65536 colores', 13, 10, 0
