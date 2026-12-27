; casos al azar en modo protegido de 16 bits, anillos 1 a 3, puertas del 286 y del 386. ROM de 64 KB en F0000. Cada caso, una linea por el puerto E9.
        cpu 486
        bits 16
        org 0
%ifndef CASOS
%define CASOS 20000
%endif
%ifndef SEMILLA
%define SEMILLA 1
%endif
P       equ 0x10000
S0      equ 0x20000
AD      equ 0x30000
AC      equ 0x40000
AS      equ 0x50000
; selectores fijos (GDT)
C0S     equ 0x08
D0S     equ 0x10
S0S     equ 0x18
FLAT    equ 0x20
LDTS    equ 0x28
TSSS    equ 0x30
S1S     equ 0x39
S2S     equ 0x42
inicio:
        cli
        xor ax,ax
        mov ss,ax
        mov sp,0x7000
        mov al,2
        out 0x92,al
        mov ax,0x1000
        mov es,ax
        push cs
        pop ds
        xor si,si
        xor di,di
        mov cx,0x8000
        cld
        rep movsw
        jmp 0x1000:real
real:   mov ax,cs
        mov ds,ax
        lgdt [gdtr]
        lidt [idtr]
        smsw ax
        or al,1
        lmsw ax
        fninit
        jmp C0S:prot
prot:   mov ax,D0S
        mov ds,ax
        mov ax,S0S
        mov ss,ax
        mov sp,0xFF00
        mov ax,FLAT
        mov fs,ax
        mov gs,ax
        mov es,ax
        mov ax,TSSS
        ltr ax
        mov ax,LDTS
        lldt ax
        jmp caso

; numero al azar en AX (y EAX); estropea EDX
rnd:    mov eax,[seed]
        mov edx,1103515245
        mul edx
        add eax,12345
        mov [seed],eax
        shr eax,13
        xor eax,[seed]
        shr eax,3
        ret
; AX al azar menor que BX
rndn:   push cx
        call rnd
        xor edx,edx
        movzx eax,ax
        movzx ecx,bx
        div ecx
        mov ax,dx
        pop cx
        ret
; selector interesante en AX: del LDT (casi siempre), del GDT o nulo; con cualquier RPL
sel:    push bx
        call rnd
        test al,0x1F
        jnz .no0
        mov ax,ax
        and ax,0x300
        shr ax,8
        pop bx
        ret
.no0:   push ax
        mov bx,18
        call rndn
        shl ax,3
        pop bx
        test bh,7
        jz .gdt
        or al,4
.gdt:   mov bl,bh
        shr bl,3
        and bx,3
        push ax
        mov ax,[cpl]
        test bl,2
        pop ax
        jz .rpl
        or al,[cpl]
        pop bx
        ret
.rpl:   push ax
        call rnd
        mov bl,al
        and bx,3
        pop ax
        or al,bl
        pop bx
        ret
; desplazamiento interesante en AX
des:    push bx
        call rnd
        mov bl,ah
        and bx,7
        cmp bl,3
        jb .fin
        cmp bl,5
        jb .peq
        push ax
        call rnd
        and ax,15
        mov bx,ax
        pop ax
        and ax,0x300
        cmp ah,1
        mov ax,0xFFF7
        je .s
        mov ax,0x0FF7
        jb .s
        mov ax,0x01F7
.s:     add ax,bx
        pop bx
        ret
.peq:   and ax,0x1FF
.fin:   pop bx
        ret
val:    push bx
        call rnd
        test ah,1
        pop bx
        jz sel
        jmp des

; un descriptor al azar en [di]
desc:   push bx
        call rnd
        mov bx,ax
        and bx,7
        shl bx,1
        mov ax,[lims+bx]
        cmp ax,1
        jne .l
        call rnd
        and ax,0x3FF
.l:     mov [di],ax
        call rnd
        and ax,0xFE
        mov [di+2],ax
        mov byte [di+6],0
        mov byte [di+7],0
        call rnd
        mov bl,ah
        and bl,31                       ; tipo con S
        cmp bl,16
        jae .t
        test al,3
        jz .t                           ; de sistema, uno de cada cuatro de los que salgan
        or bl,16
.t:     test al,0x10
        jz .dpl
        ; mas a menudo DPL 3
        or bl,0x60
        jmp .d
.dpl:   mov bh,al
        and bh,0x60
        or bl,bh
.d:     call rnd
        test al,15
        jz .np
        or bl,0x80
.np:    mov [di+5],bl
        ; la base: codigo a AC; datos a AD o AS
        mov bh,AD>>16
        test bl,16
        jz .sis
        test bl,8
        jz .dat
        mov bh,AC>>16
.dat:   mov [di+4],bh
        call rnd
        test al,7
        jnz .fin
        and ah,0x40
        mov bl,[di+5]
        and bl,0x1C
        cmp bl,0x14
        je .fin                         ; no hacia abajo con B
        mov [di+6],ah
        jmp .fin
.sis:   ; puertas de llamada (4 y 12): destino y palabras. Las de tarea, fuera
        mov bh,bl
        and bh,15
        cmp bh,5
        jne .no5
        and bl,0xFE
        mov [di+5],bl
.no5:   and bh,7
        cmp bh,4
        je .pu
        mov byte [di+4],AD>>16
        jmp .fin
.pu:    push ax
        call des
        mov [di],ax
        call sel
        mov [di+2],ax
        call rnd
        and al,7
        mov [di+4],al
        pop ax
        mov word [di+6],0
.fin:   pop bx
        ret
lims:   dw 0xFFFF,0xFFFF,0xFFFF,0x0FFF,1,1,0x7FFF,0xFFFE

caso:   mov ax,D0S
        mov ds,ax
        mov ax,S0S
        mov ss,ax
        mov sp,0xFF00
        push word 2
        popf
        cld
        mov ax,FLAT
        mov es,ax
        mov eax,[num]
        inc eax
        mov [num],eax
        cmp eax,CASOS
        ja fin
        imul eax,eax,1664525
        add eax,SEMILLA*7919
        mov [seed],eax
        ; las zonas
        mov edi,S0
        mov ecx,0x4000
        xor eax,eax
        a32 rep stosd
        mov edi,AD
        mov ecx,0x4000
        mov eax,0x5B2F0A13
        a32 rep stosd
        mov edi,AC
        mov ecx,0x4000
        mov eax,0xCCCCCCCC
        a32 rep stosd
        mov edi,AS
        mov ecx,0x4000
        mov eax,0x00340071
        a32 rep stosd
        ; el anillo
        call rnd
        and ax,7
        cmp al,3
        jb .an
        mov al,3
.an:    test al,al
        jnz .an1
        inc ax
.an1:   mov [cpl],ax
        ; LDT
        mov di,ldt
        mov cx,18
.ld:    call desc
        add di,8
        loop .ld
        mov bl,[cpl]
        shl bl,5
        ; 1: codigo del cliente
        mov dword [ldt+8],0x0000FFFF
        mov al,0x9A
        or al,bl
        mov byte [ldt+12],AC>>16
        mov [ldt+13],al
        mov word [ldt+14],0
        ; 2: su pila
        mov dword [ldt+16],0x0000FFFF
        mov al,0x92
        or al,bl
        mov byte [ldt+20],AS>>16
        mov [ldt+21],al
        mov word [ldt+22],0
        call rnd
        test al,7
        jnz .p1
        mov word [ldt+16],0x0FFF
        test ah,1
        jz .p1
        or byte [ldt+21],4
.p1:    test ah,0x0E
        jnz .p2
        test byte [ldt+21],4
        jnz .p2
        mov byte [ldt+22],0x40
.p2:    ; 3, 4 y 5: datos de los que se pueden cargar
        mov di,ldt+24
        mov cx,3
.dt:    mov al,[di+5]
        and al,0x07
        or al,0xF0
        mov [di+5],al
        mov byte [di+4],AD>>16
        and byte [di+6],0x40
        test al,4
        jz .dt1
        mov byte [di+6],0
.dt1:   mov byte [di+7],0
        and word [di+2],0xFE
        add di,8
        loop .dt
        ; registros
        mov di,regs
        mov cx,7
.rg:    call val
        movzx eax,ax
        mov [di],eax
        call rnd
        test al,3
        jnz .rg1
        mov [di+2],ax
.rg1:   add di,4
        loop .rg
        ; SP
        call rnd
        mov bl,al
        and ax,0xFFFE
        test bl,0x1C
        jnz .sp1
        and ax,0x1F
        test bl,0x20
        jz .sp1
        inc ax
.sp1:   mov [psp],ax
        ; lo que hay en la pila
        movzx edi,word [psp]
        add edi,AS
        mov cx,14
.st:    call val
        a32 mov [es:edi],ax
        add edi,2
        loop .st
        call rnd
        test al,1
        jz .sinr
        ; a menudo, una vuelta que valga: IP, CS del cliente, banderas, SP, SS
        movzx edi,word [psp]
        add edi,AS
        and ax,0x7FF0
        a32 mov [es:edi],ax
        mov ax,0x0C
        or al,[cpl]
        a32 mov [es:edi+2],ax
        call rnd
        and ax,0xBCFF           ; sin TF ni IF ni NT casi nunca
        test dl,7
        jz .fl
        and ax,0x3CFF
.fl:    a32 mov [es:edi+4],ax
        a32 mov word [es:edi+6],0x4000
        mov ax,0x14
        or al,[cpl]
        a32 mov [es:edi+8],ax
.sinr:  ; la instruccion
        call pon_ins
        ; segmentos de datos
        mov si,3
        mov di,rds
        mov cx,4
.sg:    push cx
        call rnd
        mov bx,3
        test al,7
        jz .nul
        call rndn
        add ax,3
        shl ax,3
        or al,4
        or al,3
        jmp .sg1
.nul:   xor ax,ax
.sg1:   mov [di],ax
        add di,2
        pop cx
        loop .sg
        ; banderas de entrada: IOPL al azar
        call rnd
        and ax,0x3CD5
        or ax,2
        mov [rfl],ax
        ; la pila del 0, a su sitio
        mov word [marca],0
        ; entrar
        mov bx,[rds]
        push word 0x14
        mov al,[cpl]
        mov bp,sp
        or [bp],al
        push word [psp]
        push word [rfl]
        push word 0x0C
        mov bp,sp
        or [bp],al
        push word [rip]
        mov eax,[regs]
        mov ecx,[regs+4]
        mov edx,[regs+8]
        mov ebx,[regs+12]
        mov ebp,[regs+16]
        mov esi,[regs+20]
        mov edi,[regs+24]
        mov es,[rds+2]
        mov fs,[rds+4]
        mov gs,[rds+6]
        mov ds,[rds]
        iret

; escribe la instruccion en AC+rip
%macro B 1
        mov al,%1
        call pb
%endmacro
pb:     a32 mov [es:edi],al
        inc edi
        ret
pw:     a32 mov [es:edi],ax
        add edi,2
        ret
pon_ins: call rnd
        and ax,0x3FFE
        add ax,0x1000
        mov [rip],ax
        movzx edi,ax
        add edi,AC
        call rnd
        test ah,7
        jnz .n66
        B 0x66
.n66:   call rnd
        and ax,0x0F
        cmp al,6
        jae .nsg
        mov bx,ax
        mov al,[pseg+bx]
        call pb
.nsg:   mov bx,(tfin-tabla)/4
        call rndn
        shl ax,2
        add ax,tabla
        mov si,ax
        sub ax,tabla
        shr ax,2
        mov [ins],ax
        mov ax,[si]                     ; opcode, y si hay, el 0F delante
        test byte [si+3],1
        jz .n0f
        push ax
        B 0x0F
        pop ax
.n0f:   mov bl,[si+3]
        test bl,2                       ; con REP a veces
        jz .nrep
        push ax
        call rnd
        and ax,3
        cmp al,2
        jae .nr2
        add al,0xF2
        call pb
.nr2:   and byte [regs+4],0x3F
        mov byte [regs+5],0
        mov word [regs+6],0
        pop ax
.nrep:  mov al,[si]
        call pb
        mov bl,[si+3]
        test bl,4                       ; ModRM: el campo reg fijo, o al azar (FF)
        jz .nmod
        call rnd
        mov ah,[si+1]
        cmp ah,0xFF
        je .regaz
        and al,0xC7
        shl ah,3
        or al,ah
.regaz: mov bh,al
        and bh,0xC0
        cmp bh,0xC0
        je .mreg
        and al,0x3F                     ; mod 0
.mreg:  mov bh,al
        call pb
        and bh,0xC7
        cmp bh,6
        jne .nmod
        call des
        call pw
.nmod:  mov cl,[si+2]                   ; bytes detras: 1 imm8 al azar, 2 imm16, 3 off:sel, 4 imm8 fijo en [si+1], 5 iw ib
        cmp cl,1
        jne .n1
        call rnd
        and al,0x1F
        call pb
.n1:    cmp cl,2
        jne .n2
        call des
        call pw
.n2:    cmp cl,3
        jne .n3
        call des
        call pw
        test byte [ins66],1
        call sel
        call pw
.n3:    cmp cl,4
        jne .n4
        mov al,[si+1]
        call pb
.n4:    cmp cl,5
        jne .n5
        call rnd
        and ax,0x7F
        call pw
        call rnd
        and al,3
        call pb
.n5:    ret
ins66:  db 0
pseg:   db 0x26,0x2E,0x36,0x3E,0x64,0x65

; opcode, reg fijo (FF azar) o imm8, clase de inmediato, 1: 0F  2: REP  4: ModRM
tabla:
%ifdef MEMORIA
        db 0x00,255,0,4
        db 0x01,255,0,4
        db 0x02,255,0,4
        db 0x03,255,0,4
        db 0x08,255,0,4
        db 0x09,255,0,4
        db 0x0A,255,0,4
        db 0x0B,255,0,4
        db 0x10,255,0,4
        db 0x11,255,0,4
        db 0x12,255,0,4
        db 0x13,255,0,4
        db 0x18,255,0,4
        db 0x19,255,0,4
        db 0x1A,255,0,4
        db 0x1B,255,0,4
        db 0x20,255,0,4
        db 0x21,255,0,4
        db 0x22,255,0,4
        db 0x23,255,0,4
        db 0x28,255,0,4
        db 0x29,255,0,4
        db 0x2A,255,0,4
        db 0x2B,255,0,4
        db 0x30,255,0,4
        db 0x31,255,0,4
        db 0x32,255,0,4
        db 0x33,255,0,4
        db 0x38,255,0,4
        db 0x39,255,0,4
        db 0x3A,255,0,4
        db 0x3B,255,0,4
        db 0x80,0,1,4
        db 0x83,0,1,4
        db 0x81,0,2,4
        db 0xF6,0,1,4
        db 0xF7,0,2,4
        db 0xD0,0,0,4
        db 0xD1,0,0,4
        db 0xC0,0,1,4
        db 0xC1,0,1,4
        db 0x80,1,1,4
        db 0x83,1,1,4
        db 0x81,1,2,4
        db 0xF6,1,1,4
        db 0xF7,1,2,4
        db 0xD0,1,0,4
        db 0xD1,1,0,4
        db 0xC0,1,1,4
        db 0xC1,1,1,4
        db 0x80,2,1,4
        db 0x83,2,1,4
        db 0x81,2,2,4
        db 0xF6,2,0,4
        db 0xF7,2,0,4
        db 0xD0,2,0,4
        db 0xD1,2,0,4
        db 0xC0,2,1,4
        db 0xC1,2,1,4
        db 0x80,3,1,4
        db 0x83,3,1,4
        db 0x81,3,2,4
        db 0xF6,3,0,4
        db 0xF7,3,0,4
        db 0xD0,3,0,4
        db 0xD1,3,0,4
        db 0xC0,3,1,4
        db 0xC1,3,1,4
        db 0x80,4,1,4
        db 0x83,4,1,4
        db 0x81,4,2,4
        db 0xF6,4,0,4
        db 0xF7,4,0,4
        db 0xD0,4,0,4
        db 0xD1,4,0,4
        db 0xC0,4,1,4
        db 0xC1,4,1,4
        db 0x80,5,1,4
        db 0x83,5,1,4
        db 0x81,5,2,4
        db 0xF6,5,0,4
        db 0xF7,5,0,4
        db 0xD0,5,0,4
        db 0xD1,5,0,4
        db 0xC0,5,1,4
        db 0xC1,5,1,4
        db 0x80,6,1,4
        db 0x83,6,1,4
        db 0x81,6,2,4
        db 0xF6,6,0,4
        db 0xD0,6,0,4
        db 0xD1,6,0,4
        db 0xC0,6,1,4
        db 0xC1,6,1,4
        db 0x80,7,1,4
        db 0x83,7,1,4
        db 0x81,7,2,4
        db 0xF6,7,0,4
        db 0xD0,7,0,4
        db 0xD1,7,0,4
        db 0xC0,7,1,4
        db 0xC1,7,1,4
        db 0xFE,0,0,4
        db 0xFF,0,0,4
        db 0xFE,1,0,4
        db 0xFF,1,0,4
        db 0x84,255,0,4
        db 0x85,255,0,4
        db 0x86,255,0,4
        db 0x87,255,0,4
        db 0x88,255,0,4
        db 0x89,255,0,4
        db 0x8A,255,0,4
        db 0x8B,255,0,4
        db 0x8D,255,0,4
        db 0xC6,0,1,4
        db 0xC7,0,2,4
        db 0x69,255,2,4
        db 0x6B,255,1,4
        db 0x62,255,0,4
        db 0x8F,0,0,4
        db 0xFF,6,0,4
        db 0xA3,255,0,5
        db 0xAB,255,0,5
        db 0xB3,255,0,5
        db 0xBB,255,0,5
        db 0xA5,255,0,5
        db 0xAD,255,0,5
        db 0xAF,255,0,5
        db 0xB6,255,0,5
        db 0xB7,255,0,5
        db 0xBE,255,0,5
        db 0xBF,255,0,5
        db 0xBC,255,0,5
        db 0xBD,255,0,5
        db 0xB0,255,0,5
        db 0xB1,255,0,5
        db 0xC0,255,0,5
        db 0xC1,255,0,5
        db 0x95,255,0,5
        db 0x9C,255,0,5
        db 0xBA,4,1,5
        db 0xBA,5,1,5
        db 0xBA,6,1,5
        db 0xBA,7,1,5
        db 0xA0,0,2,0
        db 0xA1,0,2,0
        db 0xA2,0,2,0
        db 0xA3,0,2,0
        db 0xD8,255,0,4
        db 0xD8,255,0,4
        db 0xD8,255,0,4
        db 0xD9,255,0,4
        db 0xD9,255,0,4
        db 0xD9,255,0,4
        db 0xDA,255,0,4
        db 0xDA,255,0,4
        db 0xDA,255,0,4
        db 0xDB,255,0,4
        db 0xDB,255,0,4
        db 0xDB,255,0,4
        db 0xDC,255,0,4
        db 0xDC,255,0,4
        db 0xDC,255,0,4
        db 0xDD,255,0,4
        db 0xDD,255,0,4
        db 0xDD,255,0,4
        db 0xDE,255,0,4
        db 0xDE,255,0,4
        db 0xDE,255,0,4
        db 0xDF,255,0,4
        db 0xDF,255,0,4
        db 0xDF,255,0,4
%else
%rep 5
        db 0x8E,0xFF,0,4
%endrep
        db 0x8C,0xFF,0,4
%rep 3
        db 0xC4,0xFF,0,4, 0xC5,0xFF,0,4, 0xB2,0xFF,0,5, 0xB4,0xFF,0,5, 0xB5,0xFF,0,5
        db 0x02,0xFF,0,5, 0x03,0xFF,0,5, 0x00,4,0,5, 0x00,5,0,5, 0x63,0xFF,0,4
        db 0xFF,3,0,4, 0xFF,5,0,4, 0x9A,0,3,0, 0xEA,0,3,0, 0xCA,0,1,0
%endrep
        db 0x00,0,0,5, 0x00,1,0,5, 0x00,2,0,5, 0x00,3,0,5, 0x01,4,0,5, 0x01,6,0,5
        db 0xFF,2,0,4, 0xFF,4,0,4, 0xFF,6,0,4, 0x8F,0,0,4
%rep 6
        db 0xCB,0,0,0, 0xCF,0,0,0
%endrep
        db 0xCD,0x31,4,0, 0xCD,0x32,4,0, 0xCD,0x33,4,0, 0xCD,0x34,4,0, 0xCD,0x35,4,0, 0xCD,0x36,4,0, 0xCD,0x37,4,0, 0xCD,0x38,4,0, 0xCD,0x39,4,0, 0xCD,0x0D,4,0, 0xCD,0xFF,4,0
        db 0xCE,0,0,0, 0x9C,0,0,0, 0x9D,0,0,0, 0x9D,0,0,0, 0xFA,0,0,0, 0xFB,0,0,0, 0xF4,0,0,0
        db 0x06,0,0,0, 0x0E,0,0,0, 0x16,0,0,0, 0x1E,0,0,0, 0xA0,0,0,1, 0xA8,0,0,1
        db 0x07,0,0,0, 0x17,0,0,0, 0x1F,0,0,0, 0xA1,0,0,1, 0xA9,0,0,1, 0x07,0,0,0, 0x17,0,0,0, 0x1F,0,0,0
        db 0x60,0,0,0, 0x61,0,0,0, 0xC8,0,5,0, 0xC9,0,0,0
        db 0xA4,0,0,2, 0xA5,0,0,2, 0xA6,0,0,2, 0xA7,0,0,2, 0xAA,0,0,2, 0xAB,0,0,2, 0xAC,0,0,2, 0xAD,0,0,2, 0xAE,0,0,2, 0xAF,0,0,2, 0xA5,0,0,2, 0xAB,0,0,2
        db 0xE6,0x80,4,0, 0xE7,0x80,4,0, 0x6E,0,0,0
        db 0x89,0xFF,0,4, 0x8B,0xFF,0,4, 0x88,0xFF,0,4, 0x8A,0xFF,0,4, 0x01,0xFF,0,4, 0x87,0xFF,0,4, 0x39,0xFF,0,4, 0xF7,2,0,4, 0x62,0xFF,0,4, 0xD7,0,0,0
        db 0xB6,0xFF,0,5, 0xBF,0xFF,0,5, 0x20,0xFF,0,5, 0x22,0xFF,0,5, 0x06,0,0,1, 0x09,0,0,1, 0x50,0,0,0, 0x54,0,0,0, 0x5C,0,0,0, 0x58,0,0,0
        db 0x31,0xFF,0,4, 0xB1,0xFF,0,5, 0xC1,0xFF,0,5, 0xAB,0xFF,0,5
%endif
tfin:

; ---- llegadas: vector en la pila
%assign v 0
%rep 64
ent%+v:
%if v = 8 || (v >= 10 && v <= 14) || v = 17
%else
        push word 0xEEEE
%endif
        push word v
        jmp llega
%assign v v+1
%endrep
ent32a:                                  ; por una puerta del 386: IP, CS, FL (y SP, SS) de 32 bits
        push word 0x3232
        push word 0x33
        jmp llega
llega:  pushad
        push ds
        push es
        push fs
        push gs
        mov ax,D0S
        mov ds,ax
        mov ax,FLAT
        mov es,ax
        mov bp,sp
        cld
        ; caso, instruccion, anillo
        mov eax,[num]
        call h32
        mov ax,[ins]
        call h16
        mov ax,[cpl]
        call h16
        mov al,'|'
        out 0xE9,al
        ; vector, codigo de error, IP CS FL SP SS (y tres palabras mas por si es de 32)
        lea si,[bp+8+32]
        mov cx,2
.a:     mov ax,[ss:si]
        call h16
        add si,2
        loop .a
        mov al,'|'
        out 0xE9,al
        mov cx,10
.b:     mov ax,[ss:si]
        call h16
        add si,2
        loop .b
        mov al,'|'
        out 0xE9,al
        ; GS FS ES DS
        lea si,[bp]
        mov cx,4
.c:     mov ax,[ss:si]
        call h16
        add si,2
        loop .c
        mov al,'|'
        out 0xE9,al
        mov cx,8
.d:     mov eax,[ss:si]
        call h32
        add si,4
        loop .d
        mov al,'|'
        out 0xE9,al
        ; las zonas
        mov esi,S0+0xF000
        mov cx,0x3C0
        call suma
        mov esi,AD
        mov cx,0x4000
        call suma
        mov esi,AC
        mov cx,0x4000
        call suma
        mov esi,AS
        mov cx,0x4000
        call suma
        mov esi,P+ldt
        mov cx,36
        call suma
        mov al,10
        out 0xE9,al
        ; una falta dentro de quien atiende seria un bucle: se nota en el numero
        jmp caso
suma:   xor eax,eax
.s:     a32 add eax,[es:esi]
        rol eax,3
        add esi,4
        dec cx
        jnz .s
h32:    push eax
        shr eax,16
        call h16
        pop eax
h16:    push ax
        mov al,ah
        call h8
        pop ax
h8:     push ax
        shr al,4
        call h4
        pop ax
h4:     and al,15
        add al,'0'
        cmp al,'9'
        jbe .p
        add al,7
.p:     out 0xE9,al
        ret
fin:    mov si,adios
.f:     lodsb
        test al,al
        jz .g
        out 0xE9,al
        mov dx,0x8900
        out dx,al
        jmp .f
.g:     cli
        hlt
        jmp .g
adios:  db 'Shutdown',10,0

        align 8
gdt:    dq 0
        dw 0xFFFF,0x0000,0x9A01,0x0000      ; codigo 0
        dw 0xFFFF,0x0000,0x9201,0x0000      ; datos 0
        dw 0xFFFF,0x0000,0x9202,0x0000      ; pila 0
        dw 0xFFFF,0x0000,0x9200,0x00CF      ; todo
        dw 18*8-1,ldt,0x8201,0x0000         ; LDT
        dw 43,tss,0x8101,0x0000             ; TSS del 286
        dw 0xFFFF,0x0000,0xB202,0x0000      ; pila 1
        dw 0xFFFF,0x0000,0xD202,0x0000      ; pila 2
        dw 0xFFFF,0x0000,0xFA04,0x0000      ; codigo 3
        dw 0xFFFF,0x0000,0xF203,0x0000      ; datos 3
        dw 0xFFFF,0x0000,0x9E04,0x0000      ; codigo 0 conforme
        dw 0x1234,0x0C,0xE403,0x0000        ; puerta 286 a codigo del cliente, 3 palabras
        dw 0x2234,0x58,0xEC02,0x0000        ; puerta 386 a conforme
        dw 0x3234,0x68+8,0xE400,0x0000
        dw 0xFFFF,0x0000,0x9A04,0x0000      ; codigo 0 en la zona del cliente (78)
        dw 0x3330,0x78,0xE405,0x0000        ; puerta 286 a anillo 0, 5 palabras (80)
        dw 0x3340,0x78,0xEC03,0x0000        ; puerta 386 a anillo 0, 3 dobles (88)
gdtf:
gdtr:   dw gdtf-gdt-1
        dd P+gdt
        align 8
idt:
%assign v 0
%rep 49
  %if v = 3 || v = 4 || v = 5
        dw ent%+v,C0S,0xE600,0
  %else
        dw ent%+v,C0S,0x8600,0
  %endif
%assign v v+1
%endrep
        dw ent49,C0S,0xE600,0               ; 31h interrupcion 286
        dw ent50,C0S,0xE700,0               ; 32h trampa 286
        dw ent32a,C0S,0xEE00,0              ; 33h interrupcion 386
        dw ent52,C0S,0x6600,0               ; 34h ausente
        dw 0x4000,0x0F,0xE600,0             ; 35h al codigo del cliente
        dw 0x4000,0x58,0xE700,0             ; 36h a conforme
        dw ent55,C0S,0xA600,0               ; 37h DPL 1
        dw ent56,D0S,0xE600,0               ; 38h a datos: falta
        dw 0x4000,0x4B,0xEE00,0             ; 39h a codigo 3, 386
%assign v 58
%rep 6
        dw ent%+v,C0S,0x8600,0
%assign v v+1
%endrep
idtf:
idtr:   dw idtf-idt-1
        dd P+idt
        align 8
tss:    dw 0, 0xF800,S0S, 0xE000,S1S, 0xD000,S2S, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,LDTS
        align 8
ldt:    times 18*4 dw 0
%ifndef INICIO
%define INICIO 0
%endif
num:    dd INICIO
seed:   dd 0
cpl:    dw 0
ins:    dw 0
regs:   times 8 dd 0
psp:    dw 0
rip:    dw 0
rfl:    dw 0
rds:    times 4 dw 0
marca:  dw 0
        times 0xFFF0-($-$$) db 0xFF
        jmp 0xF000:inicio
        times 0x10000-($-$$) db 0xFF
