; SOMA_1204_PC_DISCO: los dos sectores de arranque de un disco duro nuevo de SOMA PC. nasm -f bin; tests/asm/pc_arranque_1204.py deja
; sus bytes en src/apps/pc_fat_arranque.h
        cpu 8086
; ---- el de particiones: se muda a 0000:0600, busca la particion activa y salta a su primer sector
        org 0x600
mbr:    cli
        xor ax, ax
        mov ss, ax
        mov sp, 0x7C00
        mov ds, ax
        mov es, ax
        sti
        cld
        mov si, 0x7C00
        mov di, 0x600
        mov cx, 256
        rep movsw
        jmp 0:aqui
aqui:   mov si, 0x7BE
        mov cx, 4
otra:   test byte [si], 0x80
        jnz activa
        add si, 16
        loop otra
        mov si, t_no
        jmp dice
activa: mov bp, 5                       ; cinco intentos
lee:    mov dx, [si]
        mov cx, [si + 2]
        mov bx, 0x7C00
        mov ax, 0x0201
        int 0x13
        jnc leida
        xor ah, ah
        int 0x13
        dec bp
        jnz lee
        mov si, t_mal
        jmp dice
leida:  cmp word [0x7DFE], 0xAA55
        mov di, si
        mov si, t_no
        jne dice
        mov si, di
        mov dx, [si]
        jmp 0:0x7C00
dice:   lodsb
        test al, al
        jz fin
        mov ah, 0x0E
        mov bx, 7
        int 0x10
        jmp dice
fin:    hlt
        jmp fin
t_no:   db 'No hay ninguna partici', 0xA2, 'n de arranque.', 0
t_mal:  db 'Error al leer el disco duro.', 0
        times 446 - ($ - $$) db 0
        times 66 db 0
; ---- el de la particion, mientras no haya un sistema: lo dice y vuelve a intentarlo (sus direcciones, desde 7C00)
%define D(x) ((x) - vbr + 0x7C00)
vbr:    jmp short v_ini
        nop
        times 0x3E - ($ - vbr) db 0
v_ini:  xor ax, ax
        mov ds, ax
        mov ss, ax
        mov sp, 0x7C00
        cld
        mov si, D(v_txt)
v_o:    lodsb
        test al, al
        jz v_k
        mov ah, 0x0E
        mov bx, 7
        int 0x10
        jmp v_o
v_k:    xor ah, ah
        int 0x16
        int 0x19
v_txt:  db 'El disco C: a', 0xA3, 'n no tiene sistema operativo.', 13, 10
        db 'Pon en A: el primer disquete del sistema, o un CD de arranque, y pulsa una tecla.', 13, 10, 0
        times 510 - ($ - vbr) db 0
        dw 0xAA55
