; SOMA_1245_PC_CIRRUS: el motor de copias de la Cirrus: pinta un fondo por las ventanas de A0000h y hace NB operaciones al azar, siempre las mismas, por los puertos o por los registros en
; memoria; al final, el puntero. Para comparar la de SOMA PC con la de QEMU (tools/pc_prueba_cirrus.py). Arranca solo, sin DOS. El byte 3 dice cual: los bits 0 y 1, 8, 16 o 24 bits por
; punto; los demas, la semilla. nasm -f bin
        cpu 386
        org 0x7C00
%ifndef NB
NB      equ 400
%endif
        jmp short ini
        nop
escena  db 0
ini:    xor ax, ax
        mov ds, ax
        mov es, ax
        mov ss, ax
        mov sp, 0x7C00
        cld
        mov ax, 0x0208
        mov bx, 0x7E00
        mov cx, 2
        xor dh, dh
        int 0x13
        jmp cuerpo
        times 510 - ($ - $$) db 0
        dw 0xAA55
sem     dd 0
bpp     dw 1
paso    dw 640
enm     db 0                            ; 1: los registros, por B8000h
azar:   mov eax, [sem]                  ; el siguiente, en eax (los 16 de arriba son los buenos)
        imul eax, eax, 1103515245
        add eax, 12345
        mov [sem], eax
        shr eax, 16
        ret
entre:  push edx                        ; ax = azar entre 0 y cx - 1
        push ecx
        call azar
        xor edx, edx
        movzx ecx, cx
        div ecx
        mov eax, edx
        pop ecx
        pop edx
        ret
; registro GR al, valor ah
gr:     push dx
        push bx
        cmp byte [enm], 0
        jne .m
.p:     mov dx, 0x3CE
        out dx, ax
        jmp .f
.m:     movzx bx, al
        mov bl, [lugar + bx]
        cmp bl, 0xFF
        je .p
        xor bh, bh
        push es
        push 0xB800
        pop es
        mov [es:bx], ah
        pop es
.f:     pop bx
        pop dx
        ret
; tres GR seguidos desde bl con eax (24 bits), dos con ax
gr3:    push eax
        push bx
        mov ah, al
        mov al, bl
        call gr
        pop bx
        pop eax
        push eax
        push bx
        inc bl
        mov al, bl
        call gr
        pop bx
        pop eax
        push bx
        add bl, 2
        shr eax, 8
        mov al, bl
        call gr
        pop bx
        ret
gr2:    push ax
        push bx
        mov ah, al
        mov al, bl
        call gr
        pop bx
        pop ax
        push bx
        inc bl
        mov al, bl
        call gr
        pop bx
        ret
sr:     mov dx, 0x3C4
        out dx, ax
        ret
cuerpo: movzx eax, byte [escena]
        mov cx, ax
        imul eax, eax, 7919
        mov [sem], eax
        and cx, 3
        mov ax, 0x005F
        jcxz .m
        mov word [bpp], 2
        mov word [paso], 1280
        mov al, 0x64
        dec cx
        jz .m
        mov word [bpp], 3
        mov word [paso], 1920
        mov al, 0x71
.m:     int 0x10
        mov ax, 0x1206
        call sr
        ; la paleta, en grises con algo de color
        mov dx, 0x3C8
        xor al, al
        out dx, al
        inc dx
        xor cx, cx
.pal:   mov al, cl
        and al, 63
        out dx, al
        mov al, cl
        shr al, 2
        out dx, al
        mov al, cl
        xor al, 0x2A
        and al, 63
        out dx, al
        inc cl
        jnz .pal
        ; el fondo, de 4 en 4 KB
        mov ax, 0x000B
        mov dx, 0x3CE
        out dx, ax
        push 0xA000
        pop es
        movzx eax, word [paso]
        imul eax, 480
        shr eax, 12
        inc eax
        mov cx, ax
        xor bx, bx
.ban:   mov al, 9
        mov ah, bl
        mov dx, 0x3CE
        out dx, ax
        push cx
        mov cx, 1024
        xor di, di
.pag:   call azar
        and eax, 0x3F3F
        mov dx, di
        shr dx, 4
        add al, dl
        mov dx, ax
        shl eax, 16
        mov ax, dx
        stosd
        loop .pag
        pop cx
        inc bx
        loop .ban
        mov ax, 0x0009
        mov dx, 0x3CE
        out dx, ax
        mov ax, 0x2417                  ; los registros, tambien en B8000h
        call sr
        mov cx, NB
otra:   push cx
        call azar
        and al, 1
        mov [enm], al
        call una
        pop cx
        loop otra
        mov byte [enm], 0
        ; ocho puntos por byte (modos de escritura 4 y 5)
        cmp word [bpp], 3
        je .cur
        mov ax, 0x050B
        cmp word [bpp], 1
        je .w1
        mov ax, 0x150B
.w1:    mov dx, 0x3CE
        out dx, ax
        mov ax, 0x0009
        out dx, ax
        mov ax, 0x000A
        out dx, ax
        mov ax, 0x4405
        out dx, ax
        mov di, 0
        mov cx, 300
.w4:    call azar
        mov di, ax
        and di, 0x07F8
        call azar
        stosb
        loop .w4
        mov ax, 0x4505
        mov dx, 0x3CE
        out dx, ax
        mov cx, 200
.w5:    call azar
        mov di, ax
        and di, 0x07F8
        add di, 0x0800
        call azar
        stosb
        loop .w5
        mov ax, 0x4005
        mov dx, 0x3CE
        out dx, ax
        mov ax, 0x000B
        out dx, ax
        ; el puntero
.cur:   mov ax, 0x200B
        mov dx, 0x3CE
        out dx, ax
        mov ax, 0xFF09                  ; los ultimos 16 KB de 4 MB
        out dx, ax
        xor di, di
        mov cx, 1024
.pu:    call azar
        and al, 0x3C
        stosb
        loop .pu
        mov ax, 0x0009
        mov dx, 0x3CE
        out dx, ax
        mov ax, 0x0212                  ; sus colores
        call sr
        mov dx, 0x3C8
        xor al, al
        out dx, al
        inc dx
        mov al, 63
        out dx, al
        xor al, al
        out dx, al
        out dx, al
        dec dx
        mov al, 15
        out dx, al
        inc dx
        xor al, al
        out dx, al
        mov al, 63
        out dx, al
        out dx, al
        mov ax, 0x2570                  ; X = 25h * 8 + 3
        call sr
        mov ax, 0x1A51
        call sr
        mov ax, 0x0113
        test byte [escena], 4
        jz .c32
        mov ax, 0x0013
        call sr
        mov ax, 0x0512
        jmp .cf
.c32:   call sr
        mov ax, 0x0112
.cf:    call sr
fin:    hlt
        jmp fin
; ---------------------------------------------------------------- una operacion
tipo    db 0
modo    db 0
an      dw 0                            ; en puntos
al_     dw 0
db_     dd 0
sb_     dd 0
una:    mov cx, 200
        call entre
        add ax, 10
        mov [an], ax
        mov cx, 90
        call entre
        inc ax
        mov [al_], ax
        call sitio
        mov [db_], eax
        call sitio
        mov [sb_], eax
        ; colores, y el que no se pinta
        mov bl, 0
        call azar
        mov ah, al
        mov al, 0
        call gr
        call azar
        mov ah, al
        mov al, 1
        call gr
        mov bl, 0x10
        call azar
        call gr2
        call azar
        mov bl, 0x12
        call gr2
        mov bl, 0x34
        call azar
        and ax, 0x3F3F
        call gr2
        mov al, 0x33
        mov ah, 0
        call gr
        ; la operacion
        mov cx, 16
        call entre
        mov bx, ax
        call azar
        test al, 3
        jnz .cop
        mov bx, 5                       ; una de cada cuatro, copiar
.cop:   mov ah, [ops + bx]
        mov al, 0x32
        call gr
        mov al, 0x2F
        mov ah, 0
        call gr
        ; medidas
        mov ax, [an]
        mul word [bpp]
        dec ax
        mov bl, 0x20
        call gr2
        mov ax, [al_]
        dec ax
        mov bl, 0x22
        call gr2
        mov ax, [paso]
        mov bl, 0x24
        call gr2
        mov ax, [paso]
        mov bl, 0x26
        call gr2
        mov cx, 10
        call entre
        mov [tipo], al
        mov bx, ax
        mov ax, [bpp]
        dec ax
        shl al, 4
        or al, [modos + bx]
        cmp word [bpp], 3
        jne .m1
        cmp bl, 2                       ; de 24 bits no hay copia transparente, ni dibujos en color desde el procesador
        je .no24
        cmp bl, 3
        je .no24
        cmp bl, 8
        jne .m1
.no24:  mov al, 0x20
        mov byte [tipo], 0
        xor bx, bx
.m1:    mov [modo], al
        test bl, 1                      ; las transparentes, a veces al reves
        jz .noinv
        test byte [modo], 0x88
        jz .noinv
        jpo .noinv
        call azar
        and al, 2
        mov ah, al
        mov al, 0x33
        call gr
.noinv: mov bl, [tipo]
        cmp bl, 9
        jne .nolleno
        mov ax, 0x0433
        call gr
.nolleno:
        test byte [modo], 0xC0          ; cuantos puntos se saltan por la izquierda
        jz .nosalta
        cmp byte [tipo], 9
        je .nosalta
        call azar
        and al, 7
        cmp word [bpp], 3
        jne .s3
        test byte [modo], 0x80          ; en los dibujos de color de 24 bits, la de QEMU saca el primer punto de fuera del dibujo
        jz .nosalta
        test byte [modo], 8
        jz .s3
.s2:    mov ah, al
        add al, al
        add al, ah                      ; en bytes
.s3:    mov ah, al
        mov al, 0x2F
        call gr
.nosalta:
        mov al, 0x30
        mov ah, [modo]
        call gr
        ; hacia atras: desde el ultimo byte
        test byte [modo], 1
        jz .dir
        mov ax, [al_]
        dec ax
        mul word [paso]
        push dx
        push ax
        pop eax
        push eax
        mov ax, [an]
        mul word [bpp]
        movzx eax, ax
        dec eax
        pop edx
        add eax, edx
        add [db_], eax
        add [sb_], eax
.dir:   mov eax, [db_]
        mov bl, 0x28
        call gr3
        mov eax, [sb_]
        test byte [modo], 0x80
        jz .par
        call azar
        and eax, 0xFFFF
.par:   test byte [modo], 0x40         ; los dibujos, enteros: la de QEMU no hace caso de la fila por la que se empieza
        jz .par2
        mov al, 0
.par2:  mov bl, 0x2C
        call gr3
        mov ax, 0x0231                  ; ya
        call gr
        test byte [modo], 4
        jnz datos
.esp:   mov dx, 0x3CE
        mov al, 0x31
        out dx, al
        inc dx
        in al, dx
        test al, 1
        jnz .esp
        ret
; lo que espera el motor: bytes por linea por lineas
datos:  mov ax, [an]
        test byte [modo], 0x40
        jz .lin
        mov ecx, 8
        test byte [modo], 0x80
        jnz .van
        mov cx, [bpp]
        shl cx, 6
        jmp .van
.lin:   test byte [modo], 0x80
        jz .col
        add ax, 7
        shr ax, 3
        jmp .por
.col:   mul word [bpp]
        add ax, 3
        and ax, 0xFFFC
.por:   mul word [al_]
        push dx
        push ax
        pop ecx
.van:   xor di, di
.b:     call azar
        stosb
        and di, 0x3FFF
        dec ecx
        jnz .b
        ret
; un sitio en la pantalla donde quepan an x al_ puntos: en eax, su direccion, multiplo de 4 puntos... salvo en 8 bits, donde vale cualquiera
sitio:  mov cx, 640
        sub cx, [an]
        call entre
        mul word [bpp]
        push ax
        mov cx, 480
        sub cx, [al_]
        call entre
        mul word [paso]
        push dx
        push ax
        pop eax
        xor edx, edx
        pop dx
        add eax, edx
        ret
; 0, copiar; 1, hacia atras; 2, copiar sin un color; 3, eso y hacia atras; 4, letras; 5, letras sin fondo; 6, dibujo; 7, dibujo de un bit; 8, copiar desde el procesador; 9, relleno
modos   db 0x00, 0x01, 0x08, 0x09, 0x84, 0x8C, 0x40, 0xC0, 0x44, 0xC0
ops     db 0x00, 0x05, 0x06, 0x09, 0x0B, 0x0D, 0x0E, 0x50, 0x59, 0x6D, 0x90, 0x95, 0xAD, 0xD0, 0xD6, 0xDA
; donde va cada GR en la pagina de registros
lugar:
%assign i 0
%rep 64
  %if i == 0
        db 0
  %elif i == 1
        db 4
  %elif i == 0x10
        db 1
  %elif i == 0x11
        db 5
  %elif i == 0x12
        db 2
  %elif i == 0x13
        db 6
  %elif i >= 0x20 && i <= 0x2A
        db i - 0x18
  %elif i >= 0x2C && i <= 0x30
        db i - 0x18
  %elif i == 0x31
        db 0x40
  %elif i == 0x32 || i == 0x33
        db i - 0x18
  %elif i == 0x34 || i == 0x35
        db i - 0x18
  %else
        db 0xFF
  %endif
  %assign i i+1
%endrep
