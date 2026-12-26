; SOMA_1206_PC_VGA: escenas para comparar la VGA de SOMA PC con la de QEMU (tools/pc_prueba_vga.py). El byte 3 dice cual. nasm -f bin
        cpu 8086
        org 0x7C00
        jmp short ini
        nop
escena  db 0
ini:    xor ax, ax
        mov ds, ax
        mov es, ax
        mov ss, ax
        mov sp, 0x7C00
        cld
        mov ax, 0x0207
        mov bx, 0x7E00
        mov cx, 2
        xor dh, dh
        int 0x13
        jmp cuerpo
        times 510 - ($ - $$) db 0
        dw 0xAA55
cuerpo: mov bl, [escena]
        xor bh, bh
        shl bx, 1
        call [tabla + bx]
fin:    mov ah, 1                       ; sin cursor
        mov cx, 0x2000
        int 0x10
        mov dx, 0x3D4
        mov ax, 0x200A
        out dx, ax
.h:     hlt
        jmp .h
tabla   dw e0, e1, e2, e3, e4, e5, e6, e7, e8, e9, e10, e11, e12, e13, e14, e15
modo:   xor ah, ah
        int 0x10
        ret
; un texto con la BIOS, de todos los colores
letras: mov si, txt
        mov bl, 1
.o:     lodsb
        test al, al
        jz .f
        mov ah, 0x0E
        xor bh, bh
        int 0x10
        inc bl
        and bl, 15
        jnz .o
        inc bl
        jmp .o
.f:     ret
txt     db 'SOMA PC: abcdefghijklmnopqrstuvwxyz 0123456789 (ABCDEFGHIJKLMNOPQRSTUVWXYZ)', 13, 10, 'segunda linea', 13, 10, 0
; puntos con la BIOS: una diagonal y un arco iris
puntos: xor si, si
.o:     mov ah, 0x0C
        mov al, 5
        mov cx, si
        mov dx, si
        add dx, 40
        xor bh, bh
        int 0x10
        mov ah, 0x0C
        mov cx, si
        mov ax, si
        mov cl, 3
        shr ax, cl
        mov ah, 0x0C
        mov cx, si
        mov dx, 180
        int 0x10
        inc si
        cmp si, 130
        jb .o
        ret
e0:     mov ax, 0x13                    ; 13h: la paleta de fabrica entera
        call modo
        mov ax, 0xA000
        mov es, ax
        xor di, di
.o:     mov ax, di
        xor dx, dx
        mov cx, 320
        div cx                          ; AX = y, DX = x
        mov cl, 3
        shr ax, cl
        and ax, 15
        mov cl, 4
        shl ax, cl
        mov bx, ax
        mov ax, dx
        mov cl, 4
        shr ax, cl
        and ax, 15
        or ax, bx
        stosb
        cmp di, 64000
        jb .o
        call letras
        ret
e1:     mov ax, 0x0D
        call modo
        call letras
        call puntos
        jmp escri
e2:     mov ax, 0x0E
        call modo
        call letras
        call puntos
        jmp escri
e3:     mov ax, 0x10
        call modo
        call letras
        call puntos
        jmp escri
e4:     mov ax, 0x12
        call modo
        call letras
        call puntos
        jmp escri
e5:     mov ax, 0x04
        call modo
        call letras
        call puntos
        mov ax, 0xB800
        mov es, ax
        mov di, 100
        mov al, 0x1B
        mov cx, 700
        rep stosb
        mov di, 0x2000 + 400
        mov cx, 700
        rep stosb
        ret
e6:     mov ax, 0x06
        call modo
        call letras
        call puntos
        ret
; los cuatro modos de escritura, las cuatro operaciones, la mascara y la rotacion
gc:     push dx
        mov dx, 0x3CE
        out dx, ax
        pop dx
        ret
map:    push dx
        mov ah, al
        mov al, 2
        mov dx, 0x3C4
        out dx, ax
        pop dx
        ret
escri:  mov ax, 0xA000
        mov es, ax
        mov di, 80 * 60
        mov ax, 0x0205                  ; modo 2: cada byte, un color
        call gc
        mov cx, 1600
.a:     mov al, [es:di]
        mov ax, di
        stosb
        loop .a
        mov ax, 0x0005                  ; modo 0 con set/reset en dos planos y mascara
        call gc
        mov ax, 0x0500
        call gc
        mov ax, 0x0501
        call gc
        mov ax, 0x3C08
        call gc
        mov di, 80 * 70
        mov cx, 800
.b:     mov al, [es:di]
        mov al, 0xF0
        stosb
        loop .b
        mov ax, 0x0001
        call gc
        mov ax, 0xFF08
        call gc
        mov bx, 0x0A03                  ; O, con rotacion de 2; luego Y y XOR
        mov di, 80 * 80
.c:     mov ax, bx
        xchg al, ah
        mov al, 3
        push ax
        mov ah, bh
        call gc
        pop ax
        mov cx, 400
.d:     mov al, [es:di]
        mov al, 0x1D
        stosb
        loop .d
        add bh, 8
        cmp bh, 0x22
        jb .c
        mov ax, 0x0003
        call gc
        mov ax, 0x0305                  ; modo 3
        call gc
        mov ax, 0x0C00
        call gc
        mov di, 80 * 100
        mov cx, 600
.e:     mov al, [es:di]
        mov ax, di
        and al, 0x7E
        stosb
        loop .e
        mov ax, 0x0105                  ; modo 1: copiar los cuatro planos
        call gc
        mov al, 0x0D
        call map
        push ds
        push es
        pop ds
        mov si, 80 * 60
        mov di, 80 * 120 + 3
        mov cx, 2000
        rep movsb
        pop ds
        mov al, 15
        call map
        mov ax, 0x0805                  ; lectura 1: donde hay color 5
        call gc
        mov ax, 0x0502
        call gc
        mov ax, 0x0F07
        call gc
        mov si, 80 * 60
        mov bx, 0x9000
        mov cx, 80
.f:     mov al, [es:si]
        mov [bx], al
        inc si
        inc bx
        loop .f
        mov ax, 0x0005
        call gc
        mov si, 0x9000
        mov di, 80 * 150
        mov cx, 80
        rep movsb
        ret
; Mode X, 320x240: lo que usan Doom y tantos otros
modox:  mov ax, 0x13
        call modo
        mov dx, 0x3C4
        mov ax, 0x0604
        out dx, ax
        mov ax, 0x0100
        out dx, ax
        mov dx, 0x3C2
        mov al, 0xE3
        out dx, al
        mov dx, 0x3C4
        mov ax, 0x0300
        out dx, ax
        mov dx, 0x3D4
        mov al, 0x11
        out dx, al
        inc dx
        in al, dx
        and al, 0x7F
        out dx, al
        dec dx
        mov si, crx
        mov cx, 10
.o:     lodsw
        out dx, ax
        loop .o
        mov al, 15
        call map
        mov ax, 0xA000
        mov es, ax
        xor di, di
        xor ax, ax
        mov cx, 0x8000
        rep stosw
        ret
crx     dw 0x0D06, 0x3E07, 0x4109, 0xEA10, 0xAC11, 0xDF12, 0x0014, 0xE715, 0x0616, 0xE317
cuadro: xor di, di                      ; cada plano, un dibujo
        mov cx, 240
        mov bl, 0
.y:     push cx
        mov cx, 80
.x:     mov ah, 1
.p:     mov al, ah
        call map2
        mov al, cl
        add al, bl
        add al, ah
        mov [es:di], al
        shl ah, 1
        cmp ah, 16
        jb .p
        inc di
        loop .x
        inc bl
        pop cx
        loop .y
        ret
map2:   push ax
        push dx
        mov ah, al
        mov al, 2
        mov dx, 0x3C4
        out dx, ax
        pop dx
        pop ax
        ret
e7:     call modox
        jmp cuadro
e8:     call modox                      ; otra pagina, pantalla partida y panoramica
        call cuadro
        mov dx, 0x3D4
        mov ax, 0x1F0C
        out dx, ax
        mov ax, 0x400D
        out dx, ax
        mov ax, 0x2D18                  ; division en la linea 301 (impar: QEMU no reinicia la linea doble)
        out dx, ax
        mov ax, 0x0109                  ; el bit 9 de la division, a 0; dos lineas por punto
        out dx, ax
        ret
e9:     mov ax, 0x0D                    ; EGA con pagina 1 (la panoramica por puntos no la hace QEMU 8: va en la prueba)
        call modo
        call escri
        mov ax, 0x0501
        int 0x10
        mov dx, 0x3D4
        mov ax, 0x100C
        out dx, ax
        mov ax, 0x050D
        out dx, ax
        ret
e10:    mov ax, 0x13                    ; paleta propia y mascara
        call modo
        mov dx, 0x3C8
        xor al, al
        out dx, al
        inc dx
        xor cx, cx
.o:     mov al, cl
        shr al, 1
        shr al, 1
        out dx, al
        mov al, cl
        and al, 63
        out dx, al
        mov al, 63
        sub al, cl
        and al, 63
        out dx, al
        inc cl
        jnz .o
        mov ax, 0xA000
        mov es, ax
        xor di, di
.b:     mov ax, di
        stosb
        cmp di, 64000
        jb .b
        ret                             ; la mascara 3C6h tampoco la hace QEMU
e11:    mov ax, 0x12                    ; 640x480 con registros de paleta cambiados y desplazamiento de texto
        call modo
        call letras
        call escri
        mov ax, 0x1000
        mov bx, 0x2A05
        int 0x10
        mov ax, 0x0602
        mov bh, 3
        mov cx, 0x0000
        mov dx, 0x0A1E
        int 0x10
        ret
e12:    mov ax, 0x03                    ; texto de 50 lineas
        call modo
        mov ax, 0x1112
        xor bl, bl
        int 0x10
        mov ax, 0xB800
        mov es, ax
        mov di, 3200
        xor ax, ax
.o:     stosw
        add ax, 0x1100
        inc al
        cmp di, 7000
        jb .o
        ret
e13:    mov ax, 0x01                    ; 40 columnas
        call modo
        mov ax, 0xB800
        mov es, ax
        xor di, di
        mov ax, 0x1E41
.o:     stosw
        inc al
        add ah, 3
        cmp di, 1900
        jb .o
        ret
; el raton (solo para la prueba de la maquina): espera a INT 33h, pone su rutina y va dejando en 0600h lo que ve
e14:    mov ax, 0x13
        call modo
        mov word [0x84], fin            ; INT 21h: como si hubiera un DOS
        mov word [0x86], cs
        push cs
        pop ax
        or ax, ax
        jnz .s
        mov word [0x86], 0x0001
        mov word [0x84], fin - 16
.s:     sti
.e:     hlt
        mov ax, [0xCE]
        or ax, [0xCC]
        jz .e
        cmp word [0xCE], 0xF000
        jne .e
        cmp word [0xCC], 0xE330
        jne .e
        xor ax, ax
        int 0x33
        mov [0x600], ax
        mov [0x602], bx
        mov ax, 1
        int 0x33
        mov ax, 7                       ; de 100 a 500
        mov cx, 500
        mov dx, 100
        int 0x33
        push ds
        pop es
        mov ax, 0x0C
        mov cx, 0x1F
        mov dx, rutina
        int 0x33
        mov word [0x620], 0x5A5A        ; listo
.o:     mov ax, 3
        int 0x33
        mov [0x604], bx
        mov [0x606], cx
        mov [0x608], dx
        jmp .o
rutina: push ds                         ; llamada lejana, con DS del controlador
        push bp
        xor bp, bp
        mov ds, bp
        or [0x610], ax
        mov [0x612], bx
        mov [0x614], cx
        mov [0x616], dx
        inc word [0x618]
        pop bp
        pop ds
        retf
; las letras del programa: la A con la BIOS y la B escrita en el plano 2, como hacen los que no se fian
e15:    mov ax, 0x03
        call modo
        push ds
        pop es
        mov ax, 0x1100
        mov bx, 0x1000
        mov cx, 1
        mov dx, 'A'
        mov bp, dibujo
        int 0x10
        cli
        mov dx, 0x3C4
        mov si, abre
        mov cx, 2
.r:     lodsw
        out dx, ax
        loop .r
        mov dx, 0x3CE
        mov cx, 3
.g:     lodsw
        out dx, ax
        loop .g
        mov ax, 0xA000
        mov es, ax
        mov di, 'B' * 32
        mov si, dibujo + 3
        mov cx, 16
        rep movsb
        mov dx, 0x3C4
        mov si, cierra
        mov cx, 2
.h:     lodsw
        out dx, ax
        loop .h
        mov dx, 0x3CE
        mov cx, 3
.i:     lodsw
        out dx, ax
        loop .i
        sti
        mov ax, 0xB800
        mov es, ax
        xor di, di
        mov cx, 300
.t:     mov ax, 0x1E41
        stosw
        mov ax, 0x2042
        stosw
        loop .t
        ret
abre    dw 0x0402, 0x0704, 0x0204, 0x0005, 0x0006
cierra  dw 0x0302, 0x0304, 0x0004, 0x1005, 0x0E06
dibujo  db 0x81, 0x42, 0x24, 0x18, 0xFF, 0x18, 0x3C, 0x7E, 0xC3, 0xA5, 0x99, 0x81, 0x0F, 0xF0, 0xAA, 0x55, 0x33, 0xCC, 0x11
        times 4096 - ($ - $$) db 0
