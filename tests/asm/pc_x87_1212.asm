; SOMA_1212_PC_X87: un programa de DOS que usa el coprocesador como los de entonces: lo busca, hace cuentas, atiende sus errores por la INT 2 y guarda y
; recupera su estado. Se ensambla con: nasm -f bin tests/asm/pc_x87_1212.asm -o tests/pc_x87_1212.dat
        cpu 386
        org 100h
        ; ---- lo hay? como lo miraban los programas: por la BIOS y con FNINIT
        int 11h
        test al, 2
        jnz hay                         ; hasta aqui, solo 8086
        jmp no
hay:    fninit
        mov word [w], 5A5Ah
        fnstsw [w]
        cmp byte [w], 0
        jne no
        fnstcw [w]
        mov ax, [w]
        and ax, 103Fh
        cmp ax, 3Fh
        jne no
        ; un 387 distingue los infinitos (el 287 no)
        fld1
        fldz
        fdivp st1, st0
        fld st0
        fchs
        fcompp
        fstsw ax
        sahf
        je no
        mov dx, si387
        call dice
        ; ---- pi con 17 decimales, por FBSTP
        fninit
        fldpi
        fmul qword [diez17]
        fbstp [bcd]
        fwait
        mov dx, tpi
        call dice
        mov si, bcd+8
        mov cx, 9
.p:     mov al, [si]
        dec si
        mov ah, al
        shr al, 4
        call cifra
        mov al, ah
        and al, 15
        call cifra
        loop .p
        ; ---- raiz(2)^2 - 2, seno^2 + coseno^2, 2^(log2 10)
        fninit
        fld1
        fadd st0, st0
        fsqrt
        fmul st0, st0
        fsub dword [dos]
        fabs
        fcomp qword [poco]
        fstsw ax
        sahf
        ja mal
        fld qword [ang]
        fsincos
        fmul st0, st0
        fxch
        fmul st0, st0
        faddp st1, st0
        fld1
        fsubp st1, st0
        fabs
        fcomp qword [poco]
        fstsw ax
        sahf
        ja mal
        fldl2t
        fld st0
        frndint
        fsub st1, st0
        fxch
        f2xm1
        fld1
        faddp st1, st0
        fscale
        fstp st1
        fistp word [w]
        cmp word [w], 10
        jne mal
        mov dx, cuentas
        call dice
        ; ---- guardar y recuperar, con la pila a medias
        fninit
        fldpi
        fldl2e
        fld1
        fnsave [est]
        fwait
        mov ax, [est+2]                 ; estado: TOP = 5
        and ah, 38h
        cmp ah, 28h
        jne mal
        cmp word [est+4], 23FFh         ; etiquetas: el 7 y el 6, con algo; el 5, un 1; los demas, vacios
        je .bien
        cmp word [est+4], 03FFh
        jne mal
.bien:
        frstor [est]
        fld1
        fcompp
        fstsw ax
        sahf
        jne mal
        fldl2e
        fcompp
        fstsw ax
        sahf
        jne mal
        fldpi
        fcompp
        fstsw ax
        sahf
        jne mal
        mov dx, guarda
        call dice
        ; ---- un error sin tapar: IRQ 13, y la BIOS lo pasa a la INT 2
        xor ax, ax
        mov es, ax
        mov word [es:2*4], falla
        mov [es:2*4+2], cs
        fninit
        fldcw [sinz]
        fld1
        fldz
        fdivp st1, st0
        nop
        fwait
        cmp word [avisos], 1
        jne mal
        test byte [w], 4                ; division entre cero
        jz mal
        mov dx, irq
        call dice
        ; ---- TS: la primera instruccion tras cambiar de tarea da INT 7
        mov word [es:7*4], tarea
        mov [es:7*4+2], cs
        mov eax, cr0
        or al, 8
        mov cr0, eax
        fninit
        cmp word [avisos], 2
        jne mal
        mov dx, ts
        call dice
acaba:    cli
        hlt
no:     mov dx, tno
        call dice
        jmp acaba
mal:    mov dx, tmal
        call dice
        jmp acaba
dice:     mov ah, 9
        int 21h
        ret
cifra:  push ax
        push si
        push cx
        add al, '0'
        mov dl, al
        mov ah, 2
        int 21h
        pop cx
        pop si
        pop ax
        ret
falla:  push ax
        fnstsw [cs:w]
        fnclex
        fninit
        inc word [cs:avisos]
        pop ax
        iret
tarea:  clts
        inc word [cs:avisos]
        iret
w:      dw 0
avisos: dw 0
sinz:   dw 037Bh
bcd:    times 10 db 0
diez17: dq 1.0e17
dos:    dd 2.0
poco:   dq 1.0e-15
ang:    dq 0.7
si387:  db 'Coprocesador: 387', 13, 10, '$'
tpi:    db 'Pi: $'
cuentas: db 13, 10, 'Cuentas: bien', 13, 10, '$'
guarda: db 'Estado: bien', 13, 10, '$'
irq:    db 'Errores: bien', 13, 10, '$'
ts:     db 'Tareas: bien', 13, 10, '$'
tno:    db 'Sin coprocesador', 13, 10, '$'
tmal:   db 'MAL', 13, 10, '$'
est:
