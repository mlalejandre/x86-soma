; SOMA_1261_UNIDADES: lo mismo que S.COM (pc_s_1205.asm), pero en la BIOS de SOMA PC (F000:DA00): D: y S: se ponen solas con cualquier DOS, sin nada en AUTOEXEC.BAT.
; La BIOS engancha INT 2Fh e INT 28h cuando ya hay un interprete de ordenes (pcn_vigila, src/apps/pc_red.c) y escribe aqui a quien habia antes: la ROM no se puede escribir
; desde dentro. Se instala la primera vez que COMMAND.COM pregunta por una orden (INT 2Fh, AE00h) o espera una tecla (INT 28h): entonces se puede llamar a DOS.
; nasm -f bin; tests/asm/pc_s_rom_1261.py deja sus bytes en src/apps/pc_red_rom.h
        cpu 8086
        org 0xDA00
v2f:    dd 0
v28:    dd 0
cab:    dd -1                           ; el controlador del lector, como en S.COM
        dw 0xC800, estra, inter
        db 'SOMACD01'
        dw 0
cabl:   db 0, 1
        align 16
n2f:    cmp ah, 0x11
        je va
        cmp ah, 0x15
        je va
        cmp ax, 0xAE00
        jne sigue
        call instala
sigue:  jmp far [cs:v2f]
va:     call 0xF000:0xF800
        jnz sigue
        sti
        retf 2
n28:    call instala
        jmp far [cs:v28]
estra:  call 0xF000:0xF830              ; ES:BX, la peticion
        retf
inter:  pushf
        push ax
        push bx
        push cx
        push es
        call 0xF000:0xF840              ; la peticion en ES:BX, y la letra en CX
        mov ax, 0x1510
        call 0xF000:0xF800
        pop es
        pop cx
        pop bx
        pop ax
        popf
        retf
; ---- una sola vez
instala:
        pushf
        call 0xF000:0xF850              ; Z: ya esta. BL: 1, hay lector; BH: 1, hay carpeta
        jnz toca
        popf
        ret
toca:   push ax
        push bx
        push cx
        mov ax, 0x1600                  ; SOMA_1263_EMM386: dentro de Windows no se toca nada
        int 0x2F
        test al, 0x7F
        pop cx
        pop bx
        jz toca2
        pop ax
        popf
        ret
toca2:
        push bx
        push cx
        push dx
        push si
        push di
        push bp
        push ds
        push es
        call 0xF000:0xF850
        mov bp, bx
        mov ah, 0x30
        int 0x21
        cmp al, 4
        jb fin
        mov ah, 0x52
        int 0x21
        mov al, [es:bx + 0x21]          ; LASTDRIVE
        xor ah, ah
        mov cx, ax
        les bx, [es:bx + 0x16]          ; la tabla de unidades (CDS), de 58h bytes
        mov si, -1                      ; SI: las letras, como las quiere F810h (bajo, la carpeta; alto, el lector)
        test bp, 1
        jz sincd
        mov dl, 3
cdotra: cmp dl, cl
        jae sincd
        call mira
        je cdhay
        inc dl
        jmp cdotra
cdhay:  call pon
        mov ax, si
        mov ah, dl
        mov si, ax
sincd:  test bp, 0x100
        jz listo
        mov dl, 18                      ; S:, si llega
        cmp cx, 19
        jb ultima
        call mira
        je hay
ultima: mov dl, cl
otra:   dec dl
        cmp dl, 3
        jb listo
        call mira
        jne otra
hay:    call pon
        mov ax, si
        mov al, dl
        mov si, ax
listo:  push si
        mov ax, 0x5D06                  ; el area de datos de DOS, en DS:SI
        int 0x21
        pop dx
        mov ax, cs
        mov es, ax
        mov bx, cab
        call 0xF000:0xF810
fin:    pop es
        pop ds
        pop bp
        pop di
        pop si
        pop dx
        pop cx
        pop bx
        pop ax
        popf
        ret
pon:    mov word [es:di + 0x43], 0xC000
        mov al, dl
        add al, 'A'
        mov [es:di], al
        mov word [es:di + 1], ':\'
        mov byte [es:di + 3], 0
        mov word [es:di + 0x4F], 2
        ret
mira:   mov al, 0x58
        mul dl
        mov di, ax
        add di, bx
        test word [es:di + 0x43], 0xC000
        ret
