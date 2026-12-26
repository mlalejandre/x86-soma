; SOMA_1209_PC_386: MEMORIA.COM: lo que hace un extensor de DOS, en pequeno: pregunta cuanta memoria extendida hay (INT 15h), pasa a modo
; protegido de 32 bits, llena y comprueba esa memoria, cuenta tres tics del reloj con su propia IDT, vuelve al modo real, mueve un bloque con la
; BIOS (INT 15h, 87h) y vuelve de modo protegido reiniciando el procesador, como en un 286 (CMOS 0Fh = 0Ah). nasm -f bin
        cpu 386
        org 0x100
        mov ah, 0x88
        int 0x15
        mov dx, sinm
        jc malo
        mov [kb], ax
        test ax, ax
        jz malo
        movzx eax, ax
        call num
        mov dx, txkb
        call di_
        mov ax, 0x2401                  ; la linea A20
        int 0x15
        xor eax, eax
        mov ax, cs
        shl eax, 4
        mov [base], eax
        mov [g_cs + 2], ax
        mov [g_ds + 2], ax
        mov [g_16 + 2], ax
        shr eax, 16
        mov [g_cs + 4], al
        mov [g_ds + 4], al
        mov [g_16 + 4], al
        mov eax, [base]
        add eax, gdt
        mov [gdtr + 2], eax
        mov eax, [base]
        add eax, idt
        mov [idtr + 2], eax
        mov [sale.cs], cs
        ; ---- a modo protegido
        cli
        in al, 0x21
        mov [imr], al
        mov al, 0xFE                    ; solo el reloj
        out 0x21, al
        call entra
        mov ax, 0x18                    ; todo
        mov es, ax
        jmp 0x08:p32
bits 32
p32:    movzx ecx, word [kb]
        shl ecx, 8                      ; dobles palabras
        mov edi, 0x100000
        mov eax, 0x9E3779B9
        mov edx, ecx
        cld
.a:     mov [es:edi], eax
        lea eax, [eax + edi * 2 + 1]
        add edi, 4
        dec ecx
        jnz .a
        mov ecx, edx
        mov edi, 0x100000
        mov eax, 0x9E3779B9
.b:     cmp [es:edi], eax
        jne .mal
        lea eax, [eax + edi * 2 + 1]
        add edi, 4
        dec ecx
        jnz .b
        mov byte [bien], 1
.mal:   sti
.t:     hlt
        cmp byte [tics], 3
        jb .t
        cli
        jmp 0x20:p16
tic:    inc byte [tics]
        push eax
        mov al, 0x20
        out 0x20, al
        pop eax
        iretd
bits 16
p16:    call sale
        mov al, [imr]
        out 0x21, al
        sti
        mov dx, txme
        call di_
        mov al, [bien]
        call sino
        mov dx, txti
        call di_
        mov al, [tics]
        cmp al, 3
        sete al
        call sino
        ; ---- mover con la BIOS: de aqui a 200000h y vuelta
        mov eax, [base]
        add eax, frase
        mov [m_o + 2], ax
        shr eax, 16
        mov [m_o + 4], al
        mov byte [m_d + 4], 0x20
        mov cx, 8
        mov si, mueve
        push cs
        pop es
        mov ah, 0x87
        int 0x15
        jc .no
        mov eax, [m_o]
        xchg eax, [m_d]
        mov [m_o], eax
        mov al, [m_o + 4]
        xchg al, [m_d + 4]
        mov [m_o + 4], al
        add word [m_d + 2], sitio - frase
        adc byte [m_d + 4], 0
        mov cx, 8
        mov si, mueve
        mov ah, 0x87
        int 0x15
.no:    mov dx, txmu
        call di_
        mov si, frase
        mov di, sitio
        mov cx, 16
        push cs
        pop es
        repe cmpsb
        sete al
        call sino
        ; ---- volver reiniciando el procesador
        push es
        xor ax, ax
        mov es, ax
        mov word [es:0x467], vuelta
        mov [es:0x469], cs
        pop es
        mov [pila], sp
        cli
        mov al, 0x0F
        out 0x70, al
        mov al, 0x0A
        out 0x71, al
        call entra
        mov al, 0xFE
        out 0x64, al
.q:     jmp .q
vuelta: mov ax, cs
        mov ds, ax
        mov es, ax
        mov ss, ax
        mov sp, [pila]
        sti
        mov dx, txre
        call di_
        mov eax, cr0
        and al, 1
        xor al, 1
        call sino
        mov ax, 0x4C00
        int 0x21
malo:   call di_
        mov ax, 0x4C01
        int 0x21
entra:  lgdt [gdtr]
        lidt [idtr]
        mov eax, cr0
        or al, 1
        mov cr0, eax
        jmp 0x20:.x
.x:     mov ax, 0x10
        mov ds, ax
        mov ss, ax
        ret
sale:   mov ax, 0x10
        mov es, ax
        mov eax, cr0
        and al, 0xFE
        mov cr0, eax
        db 0xEA                         ; salto lejano a nuestro CS de verdad
        dw .r
.cs:    dw 0
.r:     mov ax, cs
        mov ds, ax
        mov es, ax
        mov ss, ax
        lidt [real]
        ret
sino:   mov dx, txsi
        test al, al
        jnz di_
        mov dx, txno
di_:    mov ah, 9
        int 0x21
        ret
num:    mov ebx, 10
        xor cx, cx
.a:     xor edx, edx
        div ebx
        push dx
        inc cx
        test eax, eax
        jnz .a
.b:     pop dx
        add dl, '0'
        mov ah, 2
        int 0x21
        loop .b
        ret
sinm    db 'No hay memoria extendida', 13, 10, '$'
txkb    db ' KB de memoria extendida', 13, 10, '$'
txme    db 'Modo protegido y memoria: $'
txti    db 'Interrupciones: $'
txmu    db 'INT 15h, mover: $'
txre    db 'Vuelta con reinicio: $'
txsi    db 'bien', 13, 10, '$'
txno    db 'MAL', 13, 10, '$'
frase   db 'dieciseis bytes!'
sitio   times 16 db 0
kb      dw 0
base    dd 0
pila    dw 0
imr     db 0
tics    db 0
bien    db 0
        align 8
gdt:    dq 0
g_cs    dq 0x00409A000000FFFF
g_ds    dq 0x000092000000FFFF
        dq 0x00CF92000000FFFF
g_16    dq 0x00009A000000FFFF
gdtr    dw $ - gdt - 1
        dd 0
mueve:  dq 0, 0
m_o     dq 0x000093000000FFFF
m_d     dq 0x000093000000FFFF
        dq 0, 0
idt:    times 8 dq 0
        dw tic, 0x08, 0x8E00, 0
idtr    dw $ - idt - 1
        dd 0
real    dw 0x3FF
        dd 0
