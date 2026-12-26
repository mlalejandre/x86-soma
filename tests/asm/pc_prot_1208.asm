; SOMA_1208_PC_PROTEGIDO: el modo protegido, por dentro: segmentos, paginas, anillo 3, puerta de llamada, permisos de los puertos, modo virtual
; 8086, tareas y vuelta al modo real. Va dejando en el puerto E9h una letra por paso y, por cada falta, F, vector, codigo de error (2) y, si es
; de pagina, CR2 (4). Se carga en 1000:0000. nasm -f bin
        cpu 386
        org 0
CO      equ 0x08                        ; codigo de 32, base 10000h
DA      equ 0x10                        ; datos, la misma base
PL      equ 0x18                        ; todo, 4 GB
RO      equ 0x20                        ; solo lectura
NP      equ 0x28                        ; no presente
AB      equ 0x30                        ; crece hacia abajo, limite FFFh
C3      equ 0x38 | 3
D3      equ 0x40 | 3
P3      equ 0x48 | 3
T1      equ 0x50
T2      equ 0x58
PU      equ 0x60 | 3                    ; puerta de llamada, un parametro
C16     equ 0x68
%macro  letra 1
        mov al, %1
        out 0xE9, al
%endmacro
bits 16
        cli
        mov ax, cs
        mov ds, ax
        lgdt [gdtr]
        lidt [idtr]
        mov eax, cr0
        or al, 1
        mov cr0, eax
        jmp dword CO:pm
bits 32
pm:     mov ax, DA
        mov ds, ax
        mov es, ax
        mov ss, ax
        mov esp, pila0
        mov ax, PL
        mov fs, ax
        mov ax, T1
        ltr ax
        letra 'A'
        mov dword [adonde], s1          ; escribir donde solo se lee
        mov ax, RO
        mov gs, ax
        mov bl, [gs:0]
        mov [gs:0], bl
s1:     mov dword [adonde], s2          ; pasarse del limite
        mov eax, [0xFFFD]
s2:     mov dword [adonde], s3          ; un segmento que no esta
        mov ax, NP
        mov gs, ax
s3:     mov dword [adonde], s4          ; un selector fuera de la tabla
        mov ax, 0x1000
        mov gs, ax
s4:     mov ax, AB                      ; el que crece hacia abajo: por encima del limite, si; por debajo, no
        mov gs, ax
        mov eax, [gs:0x1000]
        letra 'B'
        mov dword [adonde], s5
        mov eax, [gs:0xFFD]
s5:     mov edi, 0x20000                ; las paginas: el primer mega, tal cual, para todos
        mov dword [fs:edi], 0x21007
        mov ecx, 1023
        xor eax, eax
.a:     add edi, 4
        mov [fs:edi], eax
        loop .a
        mov edi, 0x21000
        mov eax, 7
        mov ecx, 256
.b:     mov [fs:edi], eax
        add edi, 4
        add eax, 0x1000
        loop .b
        mov dword [fs:0x21000 + 0x50 * 4], 0            ; 50000h no esta
        mov dword [fs:0x21000 + 0x51 * 4], 0x51005      ; 51000h, solo lectura
        mov dword [fs:0x21000 + 0x52 * 4], 0x52003      ; 52000h, del sistema
        mov dword [fs:0x21000 + 0x53 * 4], 0x54007      ; 53000h es 54000h
        mov eax, 0x20000
        mov cr3, eax
        mov eax, cr0
        or eax, 0x80000000
        mov cr0, eax
        mov dword [fs:0x53010], 0x12345678
        mov eax, cr0
        and eax, 0x7FFFFFFF
        mov cr0, eax
        cmp dword [fs:0x54010], 0x12345678
        jne mal
        mov eax, cr0
        or eax, 0x80000000
        mov cr0, eax
        letra 'C'
        mov dword [fs:0x51000], 1       ; el sistema escribe donde quiera (386)
        test byte [fs:0x21000 + 0x51 * 4], 0x40
        jz mal
        mov dword [adonde], s6
        mov [fs:0x50123], al
s6:     mov dword [adonde], s7          ; el anillo 3
        push dword D3
        push dword pila3
        push dword 2
        push dword C3
        push dword r3a
        iretd
r3a:    letra 'D'                       ; el mapa de la TSS le deja este puerto
        mov ax, P3
        mov gs, ax
        int 0x30
        mov ax, cs
        and al, 3
        add al, '0'
        out 0xE9, al
        push dword 'P'
        call PU:0
        cmp esp, pila3
        jne mal
        mov eax, [gs:0x52000]           ; esa pagina no
s7:     mov dword [adonde], s8
        push dword D3
        push dword pila3
        push dword 2
        push dword C3
        push dword r3b
        iretd
r3b:    in al, 0x60                     ; ni ese puerto
s8:     mov dword [adonde], s9
        push dword D3
        push dword pila3
        push dword 2
        push dword C3
        push dword r3c
        iretd
r3c:    mov byte [gs:0x51000], 1        ; una pagina de solo lectura, desde el anillo 3
s9:     mov dword [adonde], s10
        push dword D3
        push dword pila3
        push dword 2
        push dword C3
        push dword r3d
        iretd
r3d:    cli
s10:    mov dword [adonde], s11         ; modo virtual 8086
        push dword 0x1111
        push dword 0x2222
        push dword 0x1000
        push dword 0x3333
        push dword 0x1000
        push dword pila3
        push dword 0x20002
        push dword 0x1000
        push dword v86
        iretd
bits 16
v86:    mov al, 'V'
        out 0xE9, al
        mov byte [cs:marca], 'M'        ; aqui CS si se escribe, como en un 8086
        mov al, [marca]
        out 0xE9, al
        int 0x21
bits 32
s11:    mov ax, DA                      ; la puerta deja nulos los segmentos
        mov ds, ax
        mov es, ax
        mov ax, PL
        mov fs, ax
        call T2:0                       ; otra tarea, y vuelta
        letra 'U'
        mov eax, cr0
        test al, 8
        jz mal
        clts
        mov ax, DA                      ; a casa
        mov ss, ax
        mov eax, cr0
        and eax, 0x7FFFFFFF
        mov cr0, eax
        jmp C16:c16
tarea2: letra 'T'
        pushfd
        pop eax
        test ah, 0x40                   ; NT: es una tarea anidada
        jz mal
        iretd
        jmp mal
puerta: mov al, [esp + 8]               ; el parametro, copiado a esta pila
        out 0xE9, al
        mov ax, cs
        and al, 3
        add al, '0'
        out 0xE9, al
        retf 4
bits 16
c16:    mov ax, DA
        mov ds, ax
        mov es, ax
        mov fs, ax
        mov gs, ax
        mov ss, ax
        mov eax, cr0
        and al, 0xFE
        mov cr0, eax
        jmp 0x1000:real
real:   mov ax, cs
        mov ds, ax
        mov ss, ax
        mov al, 'R'
        out 0xE9, al
        hlt
bits 32
mal:    letra '!'
        hlt
        jmp mal
; ---- las faltas: se apuntan y se sigue por donde diga adonde, en el anillo 0
%macro  sin 1
f%1:    push dword 0
        push dword %1
        jmp falta
%endmacro
%macro  con 1
f%1:    push dword %1
        jmp falta
%endmacro
        sin 0
        sin 6
        con 8
        con 10
        con 11
        con 12
        con 13
        con 14
falta:  mov ax, DA
        mov ds, ax
        letra 'F'
        pop eax
        out 0xE9, al
        mov bl, al
        pop eax
        out 0xE9, al
        mov al, ah
        out 0xE9, al
        cmp bl, 14
        jne .n
        mov eax, cr2
        mov ecx, 4
.o:     out 0xE9, al
        shr eax, 8
        loop .o
.n:     mov esp, pila0
        mov ax, PL
        mov fs, ax
        jmp [adonde]
serv:   letra 'S'
        iretd
        align 8
gdt:    dq 0
        dq 0x00409A010000FFFF, 0x004092010000FFFF, 0x00CF92000000FFFF, 0x00409001000000FF, 0x004012010000FFFF, 0x0040960100000FFF
        dq 0x0040FA010000FFFF, 0x0040F2010000FFFF, 0x00CFF2000000FFFF
        dw 0x0FFF, tss1, 0x8901, 0
        dw 0x67, tss2, 0x8901, 0
        dw puerta, CO, 0xEC01, 0
        dq 0x00009A010000FFFF
gdtr:   dw gdtr - gdt - 1
        dd 0x10000 + gdt
%macro  ent 2
        dw %1, CO, %2, 0
%endmacro
idt:    ent f0, 0x8E00
        times 5 dq 0
        ent f6, 0x8E00
        dq 0
        ent f8, 0x8E00
        dq 0
        ent f10, 0x8E00
        ent f11, 0x8E00
        ent f12, 0x8E00
        ent f13, 0x8E00
        ent f14, 0x8E00
        times 0x30 - 15 dq 0
        ent serv, 0xEE00
idtr:   dw idtr - idt - 1
        dd 0x10000 + idt
adonde  dd mal
marca   db 0
        align 16
tss1:   dd 0, pila0, DA
        times 0x1C - 12 db 0
        dd 0x20000                      ; CR3: al volver de otra tarea se carga de aqui
        times 0x60 - 0x20 db 0
        dd 0, (tss1.m - tss1) << 16
.m:     times 0xE9 / 8 db 0xFF
        db 0xFD                          ; solo el puerto E9h
        times 8 db 0xFF
tss2:   dd 0, pila0, DA, 0, 0, 0, 0, 0x20000, tarea2, 2, 0, 0, 0, 0, pila2, 0, 0, 0, DA, CO, DA, DA, 0, 0, 0, 0x670000
        times 256 db 0
pila2:
        times 512 db 0
pila3:
        times 512 db 0
pila0:
