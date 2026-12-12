; SOMA_709_WONDERSWAN: cartucho de prueba de la WonderSwan (nasm, 16 bits). 64 KB: el codigo en F000:0000 y la cabecera al final.
; Pinta el plano 1 (la casilla 1: mitad izquierda del color 1) y un sprite de 8x8 del color 3 en (100,60), cuenta los retrazados
; y las vueltas del temporizador de linea (cada 10 lineas), lee las dos cruces y los botones y suena un la de 440 Hz en el canal 1.
; En la Color usa sus paletas (fondo blanco y rojo, sprite verde).
;   nasm -f bin ws_709.asm -o ws.ws
        bits 16
        org 0
inicio: cli
        xor ax, ax
        mov ds, ax
        mov es, ax
        mov ss, ax
        mov sp, 0x2000
        in al, 0xA0
        mov [0x1802], al
        ; los grises: 0 blanco, 1 negro, 2 y 3 medios
        mov al, 0xF0
        out 0x1C, al
        mov al, 0x48
        out 0x1D, al
        mov al, 0x10
        out 0x20, al
        out 0x30, al
        mov al, 0x32
        out 0x21, al
        out 0x31, al
        ; la casilla 1 (mitad izquierda del color 1) y la 2 (todo del color 3)
        mov di, 0x2010
        mov cx, 8
.c1:    mov word [di], 0x00F0
        add di, 2
        loop .c1
        mov di, 0x2020
        mov cx, 8
.c2:    mov word [di], 0xFFFF
        add di, 2
        loop .c2
        ; el mapa del plano 1 en 1000: todo la casilla 1
        mov di, 0x1000
        mov cx, 1024
        mov ax, 1
        rep stosw
        ; el sprite 0 en la tabla de 1C00: casilla 2, prioridad alta, en (100,60)
        mov word [0x1C00], 0x2002
        mov byte [0x1C02], 60
        mov byte [0x1C03], 100
        mov al, 0x02
        out 0x07, al
        mov al, 0x0E
        out 0x04, al
        xor al, al
        out 0x05, al
        mov al, 1
        out 0x06, al
        ; en la Color: sus paletas
        test byte [0x1802], 2
        jz .mono
        mov al, 0x80
        out 0x60, al
        mov word [0xFE00], 0x0FFF
        mov word [0xFE02], 0x0F00
        mov word [0xFE00 + 8 * 32 + 6], 0x00F0
.mono:  mov al, 0x05
        out 0x00, al
        mov al, 1
        out 0x14, al
        ; las interrupciones en los vectores 8-15
        mov word [14 * 4], vbl
        mov word [14 * 4 + 2], 0xF000
        mov word [15 * 4], hbl
        mov word [15 * 4 + 2], 0xF000
        mov al, 0x08
        out 0xB0, al
        mov al, 10
        out 0xA4, al
        xor al, al
        out 0xA5, al
        mov al, 0x03
        out 0xA2, al
        mov word [0x1800], 0
        mov word [0x1806], 0
        ; el canal 1: una onda cuadrada en 380, 2048 - 3072000 / (440 * 32) = 0x726
        mov di, 0x380
        mov cx, 8
        mov al, 0xFF
        rep stosb
        mov cx, 8
        xor al, al
        rep stosb
        mov al, 0x0E
        out 0x8F, al
        mov al, 0x26
        out 0x80, al
        mov al, 0x07
        out 0x81, al
        mov al, 0xFF
        out 0x88, al
        mov al, 0x01
        out 0x90, al
        mov al, 0x09
        out 0x91, al
        mov al, 0xC0
        out 0xB2, al
        sti
bucle:  hlt
        mov al, 0x20
        out 0xB5, al
        in al, 0xB5
        mov [0x1804], al
        mov al, 0x10
        out 0xB5, al
        in al, 0xB5
        mov [0x1808], al
        mov al, 0x40
        out 0xB5, al
        in al, 0xB5
        mov [0x1805], al
        jmp bucle
vbl:    push ax
        inc word [0x1800]
        mov al, 0x40
        out 0xB6, al
        pop ax
        iret
hbl:    push ax
        inc word [0x1806]
        mov al, 0x80
        out 0xB6, al
        pop ax
        iret

        times 0xFFF0 - ($ - $$) db 0xFF
        jmp 0xF000:inicio               ; FFFF0: el arranque
        db 0                            ; mantenimiento
        db 0x42                         ; desarrollador
        db 0x01                         ; para la Color tambien
        db 0x01                         ; numero de juego
        db 0x00                         ; version
        db 0x00                         ; ROM
        db 0x00                         ; sin partidas
        db 0x04                         ; horizontal, bus de 16 bits
        db 0x00                         ; sin reloj
        dw 0x0000                       ; suma
