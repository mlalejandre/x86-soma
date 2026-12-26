; SOMA_1202_PC_MAQUINA: disquete de prueba de SOMA PC (dos sectores). El primero carga el segundo; este usa la BIOS como lo hace DOS y
; escribe lo que ve. nasm -f bin -o p.bin tests/asm/pc_prog_1202.asm; tests/pc_prog_1202.h son sus bytes (python3 tests/asm/pc_prog_1202.py)
        cpu 8086
        org 0x7C00
        xor ax, ax
        mov ds, ax
        mov es, ax
        mov ss, ax
        mov sp, 0x7C00
        cld
        mov [disco], dl
        mov ax, 0x0201                  ; el sector 2, detras de este
        mov bx, 0x7E00
        mov cx, 2
        xor dh, dh
        int 0x13
        jnc sigue
        mov si, mal
        call dice
        hlt
sigue:  jmp dos
dice:   lodsb
        test al, al
        jz .fin
        mov ah, 0x0E
        mov bx, 7
        int 0x10
        jmp dice
.fin:   ret
hex:    push ax                         ; AX en hexadecimal
        mov cx, 4
.o:     push cx
        mov cl, 4
        rol ax, cl
        push ax
        and al, 15
        add al, '0'
        cmp al, '9'
        jbe .d
        add al, 7
.d:     mov ah, 0x0E
        mov bx, 7
        int 0x10
        pop ax
        pop cx
        loop .o
        mov al, ' '
        mov ah, 0x0E
        int 0x10
        pop ax
        ret
mal     db 'MAL', 0
disco   db 0
        times 510 - ($ - $$) db 0
        dw 0xAA55
dos:    mov si, t1
        call dice
        int 0x12                        ; memoria
        call hex
        int 0x11                        ; equipo
        call hex
        mov ah, 8                       ; geometria de A:
        mov dl, [disco]
        int 0x13
        mov ax, cx
        call hex
        mov ax, dx
        call hex
        xor ax, ax
        mov es, ax
        mov ah, 0                       ; dos lecturas del reloj con un HLT en medio: avanza 1
        int 0x1A
        mov si, dx
        sti
        hlt
.r:     mov ah, 0
        int 0x1A
        cmp dx, si
        je .r
        mov ax, dx
        sub ax, si
        call hex
        mov si, t2
        call dice
.k:     mov ah, 0                       ; teclas hasta Intro, con su eco
        int 0x16
        cmp al, 13
        je .e
        call hex
        jmp .k
.e:     mov ax, 0x0301                  ; escribe el sector 2 en el 3 y lo vuelve a leer
        mov bx, 0x7E00
        mov cx, 3
        xor dh, dh
        mov dl, [disco]
        int 0x13
        mov al, ah
        mov ah, 0
        adc ah, 0
        call hex
        mov ax, 0x0201
        mov bx, 0x9000
        mov cx, 3
        xor dh, dh
        mov dl, [disco]
        int 0x13
        mov si, 0x7E00
        mov di, 0x9000
        mov cx, 256
        repe cmpsw
        mov si, t3
        je .b
        mov si, mal
.b:     call dice
        mov ax, 0x0201                  ; un sector que no existe: error 4
        mov cx, 0x5001
        mov dl, [disco]
        int 0x13
        mov al, ah
        mov ah, 0
        adc ah, 0
        call hex
        mov ax, 0x0201                  ; y un disco duro que no hay
        mov cx, 1
        mov dx, 0x0080
        int 0x13
        mov al, ah
        mov ah, 0
        adc ah, 0
        call hex
.p:     hlt
        jmp .p
t1      db 'HOLA ', 0
t2      db 13, 10, 'TECLAS ', 0
t3      db 'IGUAL ', 0
        times 1024 - ($ - $$) db 0
