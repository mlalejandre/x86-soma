; SOMA_1205_PC_COMPARTIDA: S.COM, el residente de la unidad S: de SOMA PC. Pasa INT 2Fh/11h a la BIOS de SOMA PC (F000:F800); todo lo demas esta en
; src/apps/pc_red.c. nasm -f bin; tests/asm/pc_s_1205.py deja sus bytes en src/apps/pc_red_scom.h
        cpu 8086
        org 0x100
inicio: jmp instala
viejo:  dd 0
nuevo:  cmp ah, 0x11
        je va
        cmp ah, 0x15                    ; SOMA_1219_PC_CD: y lo que contestaria MSCDEX
        jne sigue
va:
        call 0xF000:0xF800
        jnz sigue
        sti
        retf 2
sigue:  jmp far [cs:viejo]
; SOMA_1219_PC_CD: el controlador del lector, para los programas que lo llaman directamente (INT 2Fh, 1501h)
cab:    dd -1
        dw 0xC800, estra, inter
        db 'SOMACD01'
        dw 0
cabl:   db 0, 1
pet:    dd 0
estra:  mov [cs:pet], bx
        mov [cs:pet + 2], es
        retf
inter:  push ax
        push bx
        push cx
        push es
        pushf
        les bx, [cs:pet]
        mov cl, [cs:cabl]
        dec cl
        xor ch, ch
        mov ax, 0x1510
        call 0xF000:0xF800
        popf
        pop es
        pop cx
        pop bx
        pop ax
        retf
residente:
instala:
        mov si, t_marca                 ; esto es SOMA PC?
        mov ax, 0xF000
        mov es, ax
        mov di, 0xDF00
        mov cx, 7
        cld
        repe cmpsb
        mov dx, t_no
        jne adios
        call 0xF000:0xF820
        mov [haycd], bl
        mov dx, t_ya
        je adios                        ; ya estaba
        jnc concarp
        mov byte [haycarp], 0
        test bl, bl
        mov dx, t_nocarp
        jz adios
concarp:
          mov ah, 0x30
        int 0x21
        mov dx, t_ver
        cmp al, 4
        jb adios
        mov ah, 0x52
        int 0x21
        mov al, [es:bx + 0x21]          ; LASTDRIVE
        xor ah, ah
        mov cx, ax
        les bx, [es:bx + 0x16]          ; la tabla de unidades (CDS), de 58h bytes
        cmp byte [haycd], 0             ; el lector, en la primera libre desde D:
        je sincd
        mov dl, 3
cdotra: cmp dl, cl
        jae sincd
        call mira
        je cdhay
        inc dl
        jmp cdotra
cdhay:  mov [ucd], dl
        call pon
        mov al, dl
        add al, 'A'
        mov [t_cdl], al
        inc dl
        mov [cabl], dl
sincd:  mov dl, 0xFF
        cmp byte [haycarp], 0
        je listo
        mov dl, 18                      ; S:, si llega
        cmp cx, 19
        jb ultima
        call mira
        je hay
ultima: mov dl, cl
otra:   dec dl
        cmp dl, 3
        jb ninguna
        call mira
        jne otra
hay:    call pon
        mov al, dl
        add al, 'A'
        mov [t_letra], al
listo:  mov dh, [ucd]
        push dx
        push ds
        mov ax, 0x5D06                  ; el area de datos de DOS, en DS:SI
        int 0x21
        pop ax
        pop dx
        push ax
        mov es, ax
        mov bx, cab
        call 0xF000:0xF810
        pop ds
        mov ax, 0x352F
        int 0x21
        mov [viejo], bx
        mov [viejo + 2], es
        mov dx, nuevo
        mov ax, 0x252F
        int 0x21
        mov ah, 9
        cmp byte [haycarp], 0
        je .c
        mov dx, t_bien
        int 0x21
.c:     cmp byte [ucd], 0xFF
        je .n
        mov dx, t_cd
        int 0x21
.n:     mov es, [0x2C]                  ; el entorno no hace falta
        mov ah, 0x49
        int 0x21
        mov dx, (residente - inicio + 0x100 + 15) / 16
        mov ax, 0x3100
        int 0x21
ninguna:
        cmp byte [ucd], 0xFF            ; sin letra para S:, pero con lector: se queda
        mov byte [haycarp], 0
        mov dl, 0xFF
        jne listo
        mov dx, t_letras
adios:  mov ah, 9
        int 0x21
        mov ax, 0x4C01
        int 0x21
; la unidad DL (entrada en ES:DI), de red
pon:    mov word [es:di + 0x43], 0xC000
        mov al, dl
        add al, 'A'
        mov [es:di], al
        mov word [es:di + 1], ':\'
        mov byte [es:di + 3], 0
        mov word [es:di + 0x4F], 2
        ret
haycd:  db 0
haycarp: db 1
ucd:    db 0xFF
; ES:DI, la entrada de la unidad DL; Z si esta libre
mira:   mov al, 0x58
        mul dl
        mov di, ax
        add di, bx
        test word [es:di + 0x43], 0xC000
        ret
t_marca db 'SOMA PC'
t_no    db 'Esto solo funciona en SOMA PC.', 13, 10, '$'
t_nocarp db 'No hay carpeta compartida: enciende SOMA PC con Mi unidad conectada.', 13, 10, '$'
t_ver   db 'Hace falta DOS 4 o posterior.', 13, 10, '$'
t_letras db 'No queda ninguna letra libre: pon LASTDRIVE=Z en CONFIG.SYS.', 13, 10, '$'
t_cd    db 'Lector de CD-ROM: unidad '
t_cdl   db 'D:', 13, 10, '$'
t_ya    db '$'                          ; SOMA_1281_INSTALAR: lo normal, desde que la BIOS pone S: sola: no hace falta decirlo
t_bien  db 'Carpeta compartida con SOMA: unidad '
t_letra db 'S:', 13, 10, '$'
