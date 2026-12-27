; SOMA_1217_PC_286_MMX: un 286: como se le reconoce, su memoria extendida por LOADALL (lo que hacia HIMEM.SYS), modo protegido de 16 bits y vuelta
; reiniciando el procesador (CMOS 0Fh = 0Ah). nasm -f bin tests/asm/pc_286_1217.asm -o tests/pc_286_1217.dat
        cpu 286
        org 100h
%macro falla 1                        ; salto largo con condicion, que en un 286 no hay
        j%1 %%s
        jmp short %%c
%%s:    jmp mal
%%c:
%endmacro
        pushf                           ; en un 286, los cuatro de arriba siempre a cero
        pop ax
        or ax, 0F000h
        push ax
        popf
        pushf
        pop ax
        test ax, 0F000h
        falla nz
        push sp                         ; y PUSH SP guarda el de antes (no es un 8086)
        pop ax
        cmp ax, sp
        falla ne
        smsw ax
        cmp ax, 0FFF0h
        falla ne
        push 0                          ; las del 386 no existen: INT 6
        pop es
        mov word [es:6*4], ilegal
        mov [es:6*4+2], cs
        db 66h, 90h
        cmp byte [n6], 1
        falla ne
        mov ah, 88h
        int 15h
        falla c
        cmp ax, 1024
        falla ne
        mov dx, t1
        call dice
        ; ---- LOADALL: ES con base en 1 MB, en modo real
        mov ax, 2401h
        int 15h
        cli
        cld
        push es
        pop ax
        xor ax, ax
        mov es, ax
        mov di, 800h
        mov cx, 33h
        rep stosw
        smsw ax
        mov [es:806h], ax
        pushf
        pop word [es:818h]
        mov word [es:81Ah], sigue
        mov [es:81Eh], ds
        mov [es:820h], ss
        mov [es:822h], cs
        mov word [es:824h], 1234h
        mov [es:82Ch], sp
        mov word [es:834h], 0BEBEh
        mov ax, cs                      ; las bases de CS, SS y DS
        mov di, 83Ch
        call base
        mov ax, ss
        mov di, 842h
        call base
        mov ax, ds
        mov di, 848h
        call base
        mov word [es:836h], 0           ; ES: 100000h
        mov word [es:838h], 9310h
        mov word [es:83Ah], 0FFFFh
        mov word [es:85Eh], 3FFh        ; la IDT, donde siempre
        db 0Fh, 05h
sigue:  cmp ax, 0BEBEh
        falla ne
        mov word [es:10h], 0CAFEh
        cmp word [es:10h], 0CAFEh
        falla ne
        push 0
        pop es                          ; al cargarlo, vuelve a ser de los de siempre
        cmp word [es:10h], 0CAFEh
        falla e
        sti
        mov dx, t2
        call dice
        ; ---- modo protegido: leer lo de antes con un descriptor, y volver por el reinicio
        cli
        mov ax, cs
        mov cx, ax
        shl ax, 4
        shr cx, 12
        mov [gcod+2], ax
        mov [gcod+4], cl
        mov [gdat+2], ax
        mov [gdat+4], cl
        add ax, gdt
        adc cx, 0
        mov [pg+2], ax
        mov [pg+4], cx
        push 40h
        pop es
        mov word [es:67h], vuelta
        mov [es:69h], cs
        mov al, 0Fh
        out 70h, al
        mov al, 0Ah
        out 71h, al
        mov [psp], sp
        lgdt [pg]
        smsw ax
        or al, 1
        lmsw ax
        jmp 8:prot
prot:   mov ax, 18h
        mov es, ax
        mov ax, [es:10h]                ; lo escrito con LOADALL
        mov bx, 10h
        mov ds, bx
        mov [leido], ax
        mov al, 0FEh                    ; reiniciar: el 286 no sabe volver de otra manera
        out 64h, al
.q:     hlt
        jmp .q
vuelta: cli
        mov ax, cs
        mov ds, ax
        mov ss, ax
        mov sp, [psp]
        sti
        cmp word [leido], 0CAFEh
        falla ne
        mov dx, t3
        call dice
fin:    hlt
        jmp fin
mal:    sti
        mov dx, tm
        call dice
        jmp fin
base:   mov bx, ax
        shl ax, 4
        shr bx, 12
        mov [es:di], ax
        mov bh, 93h
        mov [es:di+2], bx
        mov word [es:di+4], 0FFFFh
        ret
ilegal: push bp
        mov bp, sp
        inc word [bp+2]
        pop bp
        inc byte [cs:n6]
        iret
dice:   mov ah, 9
        int 21h
        ret
n6:     db 0
leido:  dw 0
psp:    dw 0
pg:     dw 1Fh
        dd 0
        align 8
gdt:    dq 0
gcod:   dw 0FFFFh, 0, 9A00h, 0
gdat:   dw 0FFFFh, 0, 9200h, 0
        dw 0FFFFh, 0, 9210h, 0
t1:     db '286: bien', 13, 10, '$'
t2:     db 'LOADALL: bien', 13, 10, '$'
t3:     db 'Protegido: bien', 13, 10, '$'
tm:     db 'MAL', 13, 10, '$'
