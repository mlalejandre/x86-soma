; SOMA_1205_PC_COMPARTIDA: S.COM, el residente de la unidad S: de SOMA PC. Pasa INT 2Fh/11h a la BIOS de SOMA PC (F000:F800); todo lo demas esta en
; src/apps/pc_red.c. nasm -f bin; tests/asm/pc_s_1205.py deja sus bytes en src/apps/pc_red_scom.h
        cpu 8086
        org 0x100
inicio: jmp instala
viejo:  dd 0
nuevo:  cmp ah, 0x11
        jne sigue
        call 0xF000:0xF800
        jnz sigue
        sti
        retf 2
sigue:  jmp far [cs:viejo]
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
        mov dx, t_nocarp
        jc adios
        jnz libre
        add al, 'A'                     ; ya estaba
        mov [t_letra], al
        mov dx, t_ya
        jmp adios
libre:  mov ah, 0x30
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
hay:    mov ax, 0xC000
        mov [es:di + 0x43], ax          ; de red
        mov al, dl
        add al, 'A'
        mov [t_letra], al
        mov [es:di], al
        mov word [es:di + 1], ':\'
        mov byte [es:di + 3], 0
        mov word [es:di + 0x4F], 2
        push dx
        push ds
        mov ax, 0x5D06                  ; el area de datos de DOS, en DS:SI
        int 0x21
        pop ax
        pop dx
        push ax
        call 0xF000:0xF810
        pop ds
        mov ax, 0x352F
        int 0x21
        mov [viejo], bx
        mov [viejo + 2], es
        mov dx, nuevo
        mov ax, 0x252F
        int 0x21
        mov dx, t_bien
        mov ah, 9
        int 0x21
        mov es, [0x2C]                  ; el entorno no hace falta
        mov ah, 0x49
        int 0x21
        mov dx, (residente - inicio + 0x100 + 15) / 16
        mov ax, 0x3100
        int 0x21
ninguna:
        mov dx, t_letras
adios:  mov ah, 9
        int 0x21
        mov ax, 0x4C01
        int 0x21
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
t_ya:
t_bien  db 'Carpeta compartida con SOMA: unidad '
t_letra db 'S:', 13, 10, '$'
