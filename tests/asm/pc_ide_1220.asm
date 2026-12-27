; SOMA_1220_PC_IDE: hace una lista de cosas con los puertos de los discos y dice por el puerto E9h lo que ha visto (tools/pc_prueba_ide.py, en QEMU).
; Disquete de arranque: este sector carga los 35 siguientes: el resto del programa y, desde 0A00h, la lista (6 bytes por orden).
        cpu 386
        org 0x7C00
        cli
        xor ax, ax
        mov ds, ax
        mov es, ax
        mov ss, ax
        mov sp, 0x7C00
        sti
        mov ax, 0x0211
        mov bx, 0x7E00
        mov cx, 0x0002
        xor dh, dh
        int 0x13
        mov ax, 0x0212
        mov bx, 0xA000
        mov cx, 0x0001
        mov dh, 1
        int 0x13
        jmp cont
        times 510 - ($ - $$) db 0
        dw 0xAA55
cont:   cli
        mov word [0x0E * 4], i6
        mov word [0x0E * 4 + 2], ax
        mov [0x0E * 4 + 2], ds
        mov word [0x76 * 4], i14
        mov [0x76 * 4 + 2], ds
        mov word [0x77 * 4], i15
        mov [0x77 * 4 + 2], ds
        mov al, 0xBB                    ; solo la 2 y la 6
        out 0x21, al
        mov al, 0x3F
        out 0xA1, al
        cld
        mov si, 0x7C00 + 0x0A00
otra:   lodsb
        mov ah, al
        lodsw
        mov dx, ax
        mov al, 0
        push ax
        mov al, [si - 3]
        mov ch, al                      ; la orden
        pop ax
        lodsb
        mov cl, al                      ; a
        lodsw
        mov bx, ax                      ; b
        mov al, ch
        or al, al
        jz fin
        cmp al, 1
        je sale
        cmp al, 2
        je entra
        cmp al, 3
        je lee
        cmp al, 4
        je escribe
        cmp al, 5
        je espera
        cmp al, 6
        je irq
        cmp al, 7
        je dma
        cmp al, 8
        je memo
        cmp al, 9
        je para
        cmp al, 10
        je palabra
        jmp otra
fin:    mov al, 0x5A
        out 0xE9, al
.x:     hlt
        jmp .x
sale:   mov al, cl
        out dx, al
        jmp otra
entra:  in al, dx
        out 0xE9, al
        jmp otra
lee:    push si                         ; bx palabras: dice las ocho primeras y la suma
        mov di, buf
        mov cx, bx
        push es
        pop es
        rep insw
        mov si, buf
        mov cx, bx
        shl cx, 1
        call resumen
        pop si
        jmp otra
resumen:                                ; cx bytes en ds:si
        push cx
        push si
        cmp cx, 16
        jbe .p
        mov cx, 16
.p:     jcxz .q
.r:     lodsb
        out 0xE9, al
        loop .r
.q:     pop si
        pop cx
        xor bx, bx
        jcxz .f
.s:     lodsb
        xor ah, ah
        rol bx, 1
        add bx, ax
        loop .s
.f:     mov al, bl
        out 0xE9, al
        mov al, bh
        out 0xE9, al
        ret
escribe: mov al, cl                     ; bx palabras: a, a+3, a+6...
        mov cx, bx
.o:     mov ah, al
        add ah, 3
        out dx, ax
        add al, 6
        loop .o
        jmp otra
palabra: mov ax, bx
        out dx, ax
        jmp otra
espera: mov di, 0x100                   ; hasta que (puerto & a) == b: unos dos segundos
.v:     xor bp, bp
.w:     in al, dx
        mov ah, al
        and ah, cl
        cmp ah, bl
        je .ya
        dec bp
        jnz .w
        dec di
        jnz .v
.ya:    out 0xE9, al
        jmp otra
irq:    sti
        mov di, 0x100
        mov bp, 0
.w:     cmp byte [veces + bx], 0
        jne .ya
        in al, 0x80
        dec bp
        jnz .w
        dec di
        jnz .w
.ya:    cli
        mov al, [veces + bx]
        out 0xE9, al
        mov byte [veces + bx], 0
        jmp otra
dma:    mov al, 6                       ; canal 2, a 1000:0000, bx bytes, modo a
        out 0x0A, al
        out 0x0C, al
        mov al, cl
        out 0x0B, al
        xor al, al
        out 4, al
        out 4, al
        mov al, 1
        out 0x81, al
        dec bx
        mov al, bl
        out 5, al
        mov al, bh
        out 5, al
        push es
        mov ax, 0x1000
        mov es, ax
        xor di, di
        mov cx, 0x4800
        mov al, dl
.o:     stosb
        add al, 3
        loop .o
        pop es
        mov al, 2
        out 0x0A, al
        jmp otra
memo:   push si
        push ds
        mov ax, 0x1000
        mov ds, ax
        xor si, si
        mov cx, bx
        call resumen
        pop ds
        pop si
        jmp otra
para:   mov cx, bx                      ; bx milisegundos, a 1 microsegundo por acceso al 80h
.o:     push cx
        mov cx, 1000
.i:     in al, 0x80
        loop .i
        pop cx
        loop .o
        jmp otra
i6:     push ax
        inc byte [cs:veces + 6]
        jmp eoi
i14:    push ax
        inc byte [cs:veces + 14]
        mov al, 0x20
        out 0xA0, al
        jmp eoi
i15:    push ax
        inc byte [cs:veces + 15]
        mov al, 0x20
        out 0xA0, al
eoi:    mov al, 0x20
        out 0x20, al
        pop ax
        iret
veces:  times 16 db 0
        times 0x0A00 - ($ - $$) db 0
buf     equ 0xC400
