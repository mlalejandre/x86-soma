; SOMA_1214_PC_SVGA: modos VESA pintados punto a punto por la ventana de 64 KB, para comparar la SVGA de SOMA PC con la de QEMU (tools/pc_prueba_vga.py
; svga) y para tests/test_pc_svga_1214.c. Arranca solo, sin DOS; el byte 3 dice cual. nasm -f bin
        cpu 386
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
nada    equ 0x9000                      ; los bloques de VBE
bm      equ 0x9400
cuerpo: movzx bx, byte [escena]
        imul bx, 8
        add bx, tabla
        mov ax, [bx]
        mov [ancho], ax
        mov ax, [bx+2]
        mov [alto], ax
        mov ax, [bx+4]
        mov [prof], al
        mov ax, [bx+6]
        mov [que], ax
        ; ---- la lista de modos
        mov di, nada
        mov dword [di], 'VBE2'
        mov ax, 0x4F00
        int 0x10
        cmp ax, 0x004F
        jne falla
        cmp dword [nada], 'VESA'
        jne falla
        lfs si, [nada+14]
.m:     mov cx, [fs:si]
        add si, 2
        cmp cx, 0xFFFF
        je falla
        mov di, bm
        mov ax, 0x4F01
        push cx
        int 0x10
        pop cx
        cmp ax, 0x004F
        jne .m
        test byte [bm], 1
        jz .m
        mov ax, [ancho]
        cmp ax, [bm+18]
        jne .m
        mov ax, [alto]
        cmp ax, [bm+20]
        jne .m
        mov al, [prof]
        cmp al, [bm+25]
        jne .m
        mov [modo], cx
        mov bx, cx
        mov ax, 0x4F02
        int 0x10
        cmp ax, 0x004F
        jne falla
        mov ax, [bm+16]
        mov [paso], ax
        test byte [que], 1              ; linea mas ancha y otro principio
        jz .q
        mov ax, 0x4F06
        xor bl, bl
        mov cx, 1024
        int 0x10
        cmp ax, 0x004F
        jne falla
        mov [paso], bx
        mov word [ancho], 1024
        mov ax, 0x4F07
        xor bx, bx
        mov cx, 104
        mov dx, 50
        int 0x10
        cmp ax, 0x004F
        jne falla
.q:     test byte [que], 2              ; paleta propia
        jz .p
        test byte [que], 8              ; con 8 bits por color
        jz .s
        mov ax, 0x4F08
        mov bx, 0x0800
        int 0x10
        cmp ax, 0x004F
        jne falla
.s:        mov di, 0xA000
        xor cx, cx
.c:     mov al, cl
        stosb
        not al
        stosb
        add al, 77
        stosb
        xor al, al
        stosb
        inc cl
        jnz .c
        test byte [que], 8              ; QEMU no tiene 4F08h ni 4F09h: por los puertos
        jnz .t
        mov dx, 0x3C8
        xor al, al
        out dx, al
        inc dx
        mov si, 0xA000
        mov cx, 256
.u:     mov al, [si+2]
        shr al, 2
        out dx, al
        mov al, [si+1]
        shr al, 2
        out dx, al
        lodsb
        shr al, 2
        out dx, al
        add si, 3
        loop .u
        jmp .p
.t:     mov ax, 0x4F09
        xor bx, bx
        mov cx, 256
        xor dx, dx
        mov di, 0xA000
        int 0x10
        cmp ax, 0x004F
        jne falla
.p:     mov ax, 0xA000
        mov es, ax
        mov word [banco], 0xFFFF
        cmp byte [prof], 4
        je planos
        xor ebp, ebp                    ; y
.y:     xor esi, esi                    ; x
.x:     mov eax, ebp                    ; el color: segun los bits
        cmp byte [prof], 8
        jne .b
        shr eax, 2
        add eax, esi
        xor eax, ebp
        mov ecx, 1
        jmp .w
.b:     mov ebx, esi                    ; r = x, g = y, b = x + y (8 bits cada uno)
        mov ecx, ebp
        lea edx, [esi+ebp]
        cmp byte [prof], 16
        ja .v
        and ebx, 0xF8
        and edx, 0xF8
        shr edx, 3
        cmp byte [prof], 16
        je .k
        and ecx, 0xF8
        shl ebx, 7
        shl ecx, 2
        jmp .l
.k:     and ecx, 0xFC
        shl ebx, 8
        shl ecx, 3
.l:     mov eax, ebx
        or eax, ecx
        or eax, edx
        mov ecx, 2
        jmp .w
.v:     mov ah, bl
        mov al, cl
        shl eax, 8
        mov al, dl
        and eax, 0xFFFFFF
        movzx ecx, byte [prof]
        shr ecx, 3
.w:     push eax
        movzx eax, word [paso]
        mul ebp
        mov ebx, eax
        mov eax, esi
        mul ecx
        add ebx, eax
        pop eax
.z:     mov edx, ebx                    ; byte a byte, cambiando de ventana cuando toca
        shr edx, 16
        cmp dx, [banco]
        je .i
        mov [banco], dx
        pushad
        mov ax, 0x4F05
        xor bx, bx
        test byte [que], 4              ; por la llamada lejana
        jz .j
        call far [bm+12]
        jmp .g
.j:     int 0x10
.g:     popad
.i:     mov [es:bx], al
        shr eax, 8
        inc ebx
        loop .z
        inc esi
        cmp si, [ancho]
        jne .x
        inc ebp
        cmp bp, [alto]
        jne .y
        jmp fin
planos: xor ebp, ebp
.y:     xor esi, esi
.x:     movzx eax, word [paso]
        mul ebp
        add eax, esi
        mov ebx, eax
        shr eax, 16
        cmp ax, [banco]
        je .i
        mov [banco], ax
        mov dx, ax
        push bx
        mov ax, 0x4F05
        xor bx, bx
        int 0x10
        pop bx
.i:     mov cl, 0
.l:     mov ah, 1
        shl ah, cl
        mov al, 2
        mov dx, 0x3C4
        out dx, ax
        mov ax, si
        mov ah, 17
        mul ah
        add ax, bp
        rol al, cl
        mov [es:bx], al
        inc cl
        cmp cl, 4
        jne .l
        inc si
        mov ax, si
        shl ax, 3
        cmp ax, [ancho]
        jne .x
        inc bp
        cmp bp, [alto]
        jne .y
fin:    hlt
        jmp fin
falla:  mov ax, 3
        int 0x10
        mov ax, 0x0E46
        int 0x10
        jmp fin
;       ancho, alto, bits, que (1: linea de 1024 y principio en 104,50; 2: paleta propia; 8: de 8 bits por color; 4: ventana por llamada lejana)
tabla:  dw 640, 480, 8, 0,   800, 600, 8, 0,    1024, 768, 8, 0,   1280, 1024, 8, 4,  800, 600, 4, 0,   1024, 768, 4, 0
        dw 320, 200, 15, 0,  320, 200, 16, 0,   640, 480, 15, 0,   640, 480, 16, 4,   640, 480, 24, 0,  800, 600, 16, 0
        dw 1024, 768, 16, 0, 640, 480, 32, 0,   640, 400, 8, 0,    640, 480, 8, 3,    800, 600, 16, 1,   640, 480, 8, 11
ancho:  dw 0
alto:   dw 0
paso:   dw 0
que:    dw 0
modo:   dw 0
banco:  dw 0
prof:   db 0
        times 2560 - ($ - $$) db 0
