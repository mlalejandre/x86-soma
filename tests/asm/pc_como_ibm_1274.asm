; SOMA_1274_COMO_IBM: sector de arranque sin firma, de los primeros anos. nasm -f bin; los bytes estan en tests/test_pc_como_ibm_1274.c
        org 7C00h
        cli                             ; FAh, como el de CP/M-86: ni EBh ni E9h
        xor ax, ax
        mov ds, ax
        mov ss, ax
        mov sp, 7C00h
        mov word [1Ch*4], reloj
        mov [1Ch*4+2], ax
        mov word [15h*4], quince
        mov [15h*4+2], ax
        sti
otra:   mov ax, 1234h
        mov bx, 2345h
        mov cx, 3456h
        mov dx, 4567h
        mov si, 5678h
        mov di, 6789h
        mov bp, 0FFFFh
gira:   dec bp                          ; el reloj entra por aqui
        jnz gira
        call mira
        int 9                           ; y la del teclado, a mano: la INT 15h, 4Fh, se queda la tecla
        call mira
        inc word [0602h]                ; vueltas
        jmp otra
mira:   cmp ax, 1234h
        jne mal
        cmp bx, 2345h
        jne mal
        cmp cx, 3456h
        jne mal
        cmp dx, 4567h
        jne mal
        cmp si, 5678h
        jne mal
        cmp di, 6789h
        jne mal
        push ax
        mov ax, ds
        or ax, ax
        pop ax
        jnz mal
        ret
mal:    mov word [cs:0600h], 1
        cli
        hlt
reloj:  mov [cs:0604h], ds              ; 0040h, como en IBM
        mov ax, 7777h
        mov dx, ax
        mov ds, ax
        inc word [cs:0606h]
        iret
quince: mov ax, 7777h
        mov bx, ax
        mov cx, ax
        mov dx, ax
        mov si, ax
        mov di, ax
        mov ds, ax
        mov es, ax
        clc
        retf 2
        times 508-($-$$) db 0
        dw 0F6E5h, 0F6E5h               ; aqui iria la firma
