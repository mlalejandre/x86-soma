; SOMA_1207_PC_SONIDO: SUENA.COM: busca la AdLib (como dice su manual) y la Sound Blaster (como el de Creative), y toca un segundo por cada
; via: el altavoz a 440 Hz, la AdLib a 440 Hz y la Sound Blaster por DMA e IRQ, una onda de 1000 Hz a 8000 muestras por segundo. nasm -f bin
        cpu 8086
        org 0x100
        cld
        ; ---- la AdLib: el temporizador 1 tiene que saltar
        mov ax, 0x6004
        call fm
        mov ax, 0x8004
        call fm
        mov dx, 0x388
        in al, dx
        mov bl, al
        mov ax, 0xFF02
        call fm
        mov ax, 0x2104
        call fm
        mov cx, 200
        mov dx, 0x388
.e:     in al, dx
        loop .e
        mov bh, al
        mov ax, 0x6004
        call fm
        mov ax, 0x8004
        call fm
        and bx, 0xE0E0
        cmp bx, 0xC000
        mov dx, nofm
        jne .di
        mov dx, sifm
.di:    call dice
        ; ---- la Sound Blaster: reiniciar, esperar AAh y preguntar la version
        mov dx, 0x226
        mov al, 1
        out dx, al
        mov cx, 10
.r:     in al, dx
        loop .r
        xor al, al
        out dx, al
        call lee
        cmp al, 0xAA
        mov dx, nosb
        jne sinsb
        mov al, 0xE1
        call dsp
        call lee
        add al, '0'
        mov [ver], al
        call lee
        add al, '0'
        mov [ver + 3], al
        mov dx, sisb
        cmp al, al                      ; hay
sinsb:  pushf
        call dice
        ; ---- el altavoz: 1193182 / 440 = 2712
        mov al, 0xB6
        out 0x43, al
        mov ax, 2712
        out 0x42, al
        mov al, ah
        out 0x42, al
        in al, 0x61
        or al, 3
        out 0x61, al
        call segundo
        in al, 0x61
        and al, 0xFC
        out 0x61, al
        call pausa
        ; ---- la AdLib: canal 0, 440 Hz (fnum 580, octava 4)
        mov si, nota
.n:     lodsw
        test ax, ax
        jz .nf
        call fm
        jmp .n
.nf:    call segundo
        mov ax, 0x12B0
        call fm
        call pausa
        popf
        jne fin
        ; ---- la Sound Blaster: 8 bytes por vuelta, dos bloques de 4000
        mov di, onda
        mov cx, 1000
        push ds
        pop es
.o:     mov si, forma
        push cx
        mov cx, 8
        rep movsb
        pop cx
        loop .o
        mov ax, 0x350D
        int 0x21
        mov [vieja], bx
        mov [vieja + 2], es
        mov ax, 0x250D
        mov dx, irq
        int 0x21
        in al, 0x21
        and al, 0xDF
        out 0x21, al
        mov al, 0xD1
        call dsp
        mov al, 0x40
        call dsp
        mov al, 131                     ; 256 - 1000000 / 8000
        call dsp
        mov ax, ds                      ; la DMA 1: direccion fisica y pagina
        mov cl, 4
        rol ax, cl
        mov bl, al
        and bl, 15
        and al, 0xF0
        add ax, onda
        adc bl, 0
        push ax
        mov al, 5
        out 0x0A, al
        out 0x0C, al
        mov al, 0x49
        out 0x0B, al
        pop ax
        out 2, al
        mov al, ah
        out 2, al
        mov al, bl
        out 0x83, al
        mov ax, 7999
        out 3, al
        mov al, ah
        out 3, al
        mov al, 1
        out 0x0A, al
        mov cx, 2
.b:     push cx
        mov al, 0x14                    ; dos veces 4000 muestras
        call dsp
        mov al, (3999 & 255)
        call dsp
        mov al, (3999 >> 8)
        call dsp
        pop cx
        mov al, [n]
.w:     hlt
        cmp al, [n]
        je .w
        loop .b
        mov al, 0xD3
        call dsp
        push ds
        lds dx, [vieja]
        mov ax, 0x250D
        int 0x21
        pop ds
        mov dx, bien
        call dice
fin:    mov ax, 0x4C00
        int 0x21
irq:    push ax
        push dx
        mov dx, 0x22E
        in al, dx
        inc byte [cs:n]
        mov al, 0x20
        out 0x20, al
        pop dx
        pop ax
        iret
fm:     push ax                         ; AL registro, AH valor, con las esperas del manual
        push cx
        push dx
        mov dx, 0x388
        out dx, al
        mov cx, 6
.a:     in al, dx
        loop .a
        inc dx
        mov al, ah
        out dx, al
        dec dx
        mov cx, 35
.b:     in al, dx
        loop .b
        pop dx
        pop cx
        pop ax
        ret
dsp:    push ax
        push dx
        mov dx, 0x22C
        mov ah, al
.a:     in al, dx
        test al, 0x80
        jnz .a
        mov al, ah
        out dx, al
        pop dx
        pop ax
        ret
lee:    push cx
        push dx
        mov cx, 1000
        mov dx, 0x22E
.a:     in al, dx
        test al, 0x80
        jnz .b
        loop .a
        mov al, 0
        jmp .c
.b:     mov dx, 0x22A
        in al, dx
.c:     pop dx
        pop cx
        ret
dice:   mov ah, 9
        int 0x21
        ret
segundo: mov cx, 18
        jmp espera
pausa:  mov cx, 5
espera:  push es
        push ax
        push bx
        xor ax, ax
        mov es, ax
.a:     mov bx, [es:0x46C]
.b:     hlt
        cmp bx, [es:0x46C]
        je .b
        loop .a
        pop bx
        pop ax
        pop es
        ret
nota    db 0x01, 0x20, 0x20, 0x21, 0x23, 0x21, 0x40, 0x3F, 0x43, 0x00, 0x60, 0xF0, 0x63, 0xF0, 0x80, 0x07, 0x83, 0x07, 0xC0, 0x00, 0xA0, 0x44, 0xB0, 0x32, 0, 0
forma   db 128, 199, 228, 199, 128, 57, 28, 57
n       db 0
vieja   dw 0, 0
nofm    db 'AdLib: no', 13, 10, '$'
sifm    db 'AdLib: si', 13, 10, '$'
nosb    db 'Sound Blaster: no', 13, 10, '$'
sisb    db 'Sound Blaster: si, DSP '
ver     db '?.0?', 13, 10, '$'
bien    db 'IRQ y DMA: bien', 13, 10, '$'
onda:
