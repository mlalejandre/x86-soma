; SOMA_1213_PC_PENTIUM: que procesador es, como lo miraban los programas, y lo suyo: CPUID, RDTSC, CMPXCHG8B, la excepcion 16, la memoria que dice la
; BIOS y el reloj CMOS. nasm -f bin tests/asm/pc_586_1213.asm -o tests/pc_586_1213.dat
        cpu 586
        org 100h
        ; ---- 386: no se puede cambiar AC; 486: si; con CPUID, tambien ID
        pushfd
        pop eax
        mov ecx, eax
        xor eax, 40000h
        push eax
        popfd
        pushfd
        pop eax
        push ecx
        popfd
        xor eax, ecx
        mov dx, t386
        test eax, 40000h
        jz near .di
        mov eax, ecx
        xor eax, 200000h
        push eax
        popfd
        pushfd
        pop eax
        push ecx
        popfd
        xor eax, ecx
        test eax, 200000h
        jz near mal
        xor eax, eax
        cpuid
        mov [marca], ebx
        mov [marca+4], edx
        mov [marca+8], ecx
        mov dx, tm
        call dice
        mov eax, 1
        cpuid
        mov [rasgos], edx
        mov dx, t486
        shr eax, 8
        and al, 15
        cmp al, 5
        jne .di
        mov dx, t586
        inc byte [es5]
.di:    call dice
        ; ---- la memoria, por E801 y E820
        mov ax, 0E801h
        int 15h
        jc near mal
        movzx eax, ax
        movzx ebx, bx
        shl ebx, 6
        add eax, ebx
        add eax, 1024
        call num
        xor ebx, ebx
        mov dword [suma], 0
        push ds
        pop es
.e:     mov eax, 0E820h
        mov edx, 534D4150h
        mov ecx, 20
        mov di, mapa
        int 15h
        jc near mal
        cmp dword [mapa+16], 1
        jne .s
        mov eax, [mapa+8]
        add [suma], eax
.s:     test ebx, ebx
        jnz .e
        mov eax, [suma]
        shr eax, 10
        call num
        ; ---- el reloj CMOS: 1024 golpes por segundo contra el reloj de siempre
        xor ax, ax
        mov es, ax
        cli
        mov eax, [es:70h*4]
        mov [viejo], eax
        mov word [es:70h*4], golpe
        mov [es:70h*4+2], cs
        in al, 0A1h
        and al, 0FEh
        out 0A1h, al
        mov al, 0Bh
        out 70h, al
        in al, 71h
        or al, 40h
        mov ah, al
        mov al, 0Bh
        out 70h, al
        mov al, ah
        out 71h, al
        mov al, 0Ch
        out 70h, al
        in al, 71h
        sti
        mov dx, 18
        call tics
        mov al, 0Bh
        out 70h, al
        mov al, 2
        out 71h, al
        cli
        mov eax, [viejo]
        mov [es:70h*4], eax
        sti
        mov ax, [golpes]
        cmp ax, 990
        jb mal
        cmp ax, 1030
        ja mal
        mov dx, tr
        call dice
        ; ---- INT 15h, 83h: avisa a los 100 ms
        push ds
        pop es
        mov byte [aviso], 0
        mov bx, aviso
        mov cx, 1
        mov dx, 86A0h
        mov ax, 8300h
        int 15h
        jc mal
        mov dx, 1
        call tics
        test byte [aviso], 80h
        jnz mal
        mov dx, 3
        call tics
        test byte [aviso], 80h
        jz mal
        mov dx, ta
        call dice
        cmp dword [marca], 0
        je near fin
        ; ---- 486: con CR0.NE, un error del coprocesador es la excepcion 16
        xor ax, ax
        mov es, ax
        mov eax, [es:16*4]              ; es la misma que la INT 10h: se devuelve al acabar
        mov [viejo], eax
        mov word [es:16*4], ex16
        mov [es:16*4+2], cs
        mov eax, cr0
        or al, 20h
        mov cr0, eax
        fninit
        fldcw [sinz]
        fld1
        fldz
        fdivp st1, st0
        fwait
        mov eax, cr0
        and al, 0DFh
        mov cr0, eax
        mov eax, [viejo]
        mov [es:16*4], eax
        cmp byte [hubo], 1
        jne mal
        mov dx, tx
        call dice
        cmp byte [es5], 0
        je near fin
        ; ---- Pentium: CMPXCHG8B y RDTSC contra el reloj
        test dword [rasgos], 110h
        jz mal
        mov eax, 1
        mov edx, 2
        mov ebx, 3
        mov ecx, 4
        cmpxchg8b [ocho]
        jnz mal
        cmp dword [ocho+4], 4
        jne mal
        mov dx, 1
        call tics
        rdtsc
        mov [suma], eax
        mov dx, 18
        call tics
        rdtsc
        sub eax, [suma]
        mov ebx, 988646                  ; 18 tics del reloj, en microsegundos
        xor edx, edx
        div ebx
        call num
fin:    mov dx, tb
        call dice
        cli
        hlt
mal:    mov dx, tmal
        call dice
        cli
        hlt
tics:   push es                         ; espera DX tics
        push ax
        push 40h
        pop es
.t:     mov al, [es:6Ch]
.u:     hlt
        cmp al, [es:6Ch]
        je .u
        dec dx
        jnz .t
        pop ax
        pop es
        ret
golpe:  push ax
        inc word [cs:golpes]
        mov al, 0Ch
        out 70h, al
        in al, 71h
        mov al, 20h
        out 0A0h, al
        out 20h, al
        pop ax
        iret
ex16:   fninit
        inc byte [cs:hubo]
        iret
num:    mov cx, 0
        mov ebx, 10
.a:     xor edx, edx
        div ebx
        push dx
        inc cx
        test eax, eax
        jnz .a
.b:     pop dx
        add dl, '0'
        mov ah, 2
        push cx
        int 21h
        pop cx
        loop .b
        mov dx, sep
dice:   push cx
        mov ah, 9
        int 21h
        pop cx
        ret
marca:  dd 0, 0, 0
        db ' $'
rasgos: dd 0
suma:   dd 0
viejo:  dd 0
golpes: dw 0
aviso:  db 0
hubo:   db 0
es5:    db 0
sinz:   dw 037Bh
        align 8
ocho:   dd 1, 2
tm      equ marca
t386:   db '386', 13, 10, '$'
t486:   db '486', 13, 10, '$'
t586:   db 'Pentium', 13, 10, '$'
tr:     db 'Reloj: bien', 13, 10, '$'
ta:     db 'Aviso: bien', 13, 10, '$'
tx:     db 'Excepcion 16: bien', 13, 10, '$'
tb:     db 'Todo bien', 13, 10, '$'
tmal:   db 'MAL', 13, 10, '$'
sep:    db 13, 10, '$'
mapa:
