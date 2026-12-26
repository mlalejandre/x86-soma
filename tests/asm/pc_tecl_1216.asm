; SOMA_1216_PC_TECLADO: lo que hacen con el teclado los instaladores y los controladores de los 90: preguntar que teclado hay con poca paciencia, cambiar el byte
; de ordenes del 8042, encender las luces, y mirar las teclas por la INT 15h (AH = 4Fh) y por una INT 9 propia. Despues, las teclas tienen que seguir
; llegando. nasm -f bin tests/asm/pc_tecl_1216.asm -o tests/pc_tecl_1216.dat
        cpu 286
        org 100h
        ; ---- que teclado hay: F2h; la respuesta, sondeando como mucho unos 5 ms por byte
        cli
        mov al, 0ADh
        call orden
        mov al, 0F2h
        out 60h, al
        call lee
        cmp al, 0FAh
        jne mal1
        call lee
        cmp al, 0ABh
        jne mal1
        call lee
        cmp al, 41h
        jne mal1
        ; ---- el byte de ordenes: leerlo y volver a ponerlo igual
        mov al, 20h
        call orden
        call lee
        mov bl, al
        and al, 51h                     ; IRQ 1 puesta, teclado encendido, traduccion
        cmp al, 41h
        jne mal2
        mov al, 60h
        call orden
        mov al, bl
        out 60h, al
        mov al, 0AAh
        call orden
        call lee
        cmp al, 55h
        jne mal2
        ; ---- luces, con la IRQ 1: la BIOS apunta que ha contestado (0040:0097, bit 4)
        push 40h
        pop es
        and byte [es:97h], 0EFh
        sti
        mov al, 0EDh
        out 60h, al
        call ack
        and byte [es:97h], 0EFh
        mov al, 0
        out 60h, al
        call ack
        ; ---- INT 15h, 4Fh y una INT 9 que lee el puerto y sigue con la de antes
        push 0
        pop es
        cli
        mov ax, [es:15h*4]
        mov [v15], ax
        mov ax, [es:15h*4+2]
        mov [v15+2], ax
        mov word [es:15h*4], mira15
        mov [es:15h*4+2], cs
        mov ax, [es:9*4]
        mov [v9], ax
        mov ax, [es:9*4+2]
        mov [v9+2], ax
        mov word [es:9*4], mira9
        mov [es:9*4+2], cs
        sti
        mov dx, listo
        call dice
        ; ---- cuatro teclas: a (se cambia por b), c (se la queda la INT 15h), Intro y F3
        call tecla
        cmp ax, 3062h
        jne mal3
        call tecla
        cmp ax, 1C0Dh
        jne mal3
        call tecla
        cmp ax, 3D00h
        jne mal3
        cmp byte [n15], 7               ; tres apretadas y soltadas, y F3 aun apretada
        jne mal3
        cmp byte [n9], 7
        jne mal3
        mov dx, bien
        call dice
fin:    hlt
        jmp fin
mal1:   mov dx, m1
        jmp mal
mal2:   mov dx, m2
        jmp mal
mal3:   mov dx, m3
mal:    sti
        call dice
        jmp fin
tecla:  mov ah, 11h
        int 16h
        jz tecla
        mov ah, 10h
        int 16h
        ret
orden:  push ax
.a:     in al, 64h
        test al, 2
        jnz .a
        pop ax
        out 64h, al
        ret
lee:    mov cx, 5000
.a:     in al, 64h
        test al, 1
        jnz .b
        loop .a
        mov al, 0
        ret
.b:     in al, 60h
        ret
ack:    mov cx, 20000
.a:     test byte [es:97h], 10h
        jnz .b
        in al, 61h
        loop .a
        pop ax
        jmp mal2
.b:     ret
mira15: cmp ah, 4Fh
        jne .no
        inc byte [cs:n15]
        cmp al, 1Eh                     ; a: pasa como b
        jne .c
        mov al, 30h
.c:     cmp al, 9Eh
        jne .d
        mov al, 0B0h
.d:     cmp al, 2Eh                     ; c: no pasa
        je .q
.si:    push bp
        mov bp, sp
        or byte [bp+6], 1
        pop bp
        iret
.q:     push bp
        mov bp, sp
        and byte [bp+6], 0FEh
        pop bp
        iret
.no:    jmp far [cs:v15]
mira9:  push ax
        in al, 60h
        inc byte [cs:n9]
        pop ax
        jmp far [cs:v9]
dice:   mov ah, 9
        int 21h
        ret
v15:    dd 0
v9:     dd 0
n15:    db 0
n9:     db 0
listo:  db 'Listo', 13, 10, '$'
bien:   db 'Teclado: bien', 13, 10, '$'
m1:     db 'MAL: no contesta que teclado es', 13, 10, '$'
m2:     db 'MAL: el 8042 o las luces', 13, 10, '$'
m3:     db 'MAL: las teclas', 13, 10, '$'
