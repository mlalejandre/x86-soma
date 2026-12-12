; SOMA_709_WONDERSWAN: programa de prueba del V30MZ (nasm, 16 bits); tests/test_ws_709.c lleva sus bytes y comprueba los resultados.
;   nasm -f bin ws_cpu_709.asm -o p.bin
bits 16
org 0
; 1: aritmetica y banderas
 mov ax, 0x1234
 add ax, 0xEDCC          ; 0 con acarreo: ZF CF
 pushf
 pop bx                  ; BX = banderas
 mov [0x424], bx
 mov cx, 0x7FFF
 inc cx                  ; OF
 pushf
 pop dx
 mov [0x426], dx
 ; 2: MUL, DIV, IMUL de tres operandos, AAM
 mov ax, 300
 mov si, 200
 mul si                  ; DX:AX = 60000
 mov [0x400], ax
 mov [0x402], dx
 mov ax, 1000
 cwd
 mov si, 7
 div si                  ; 142 resto 6
 mov [0x404], ax
 mov [0x406], dx
 mov si, -5
 imul di, si, 300        ; -1500
 mov [0x408], di
 mov al, 57
 aam                     ; AH 5, AL 7
 mov [0x40A], ax
 ; 3: DAA
 mov al, 0x19
 add al, 0x28
 daa
 mov [0x40C], al
 ; 4: cadenas: REP MOVSB y REPNE SCASB
 xor ax, ax
 mov es, ax
 mov ds, ax
 mov si, 0x200
 mov byte [si], 'S'
 mov byte [si+1], 'O'
 mov byte [si+2], 'M'
 mov byte [si+3], 'A'
 mov di, 0x300
 mov cx, 4
 cld
 rep movsb
 mov di, 0x300
 mov al, 'M'
 mov cx, 4
 repne scasb             ; DI = 0x303, CX = 1
 mov [0x40E], di
 mov [0x410], cx
 ; 5: PUSHA, POPA, ENTER, LEAVE
 mov sp, 0x1000
 mov bp, 0x1234
 pusha
 mov ax, sp
 mov [0x412], ax         ; 0x1000 - 16
 popa
 enter 8, 0
 mov [0x414], sp         ; 0x1000 - 2 - 8
 leave
 mov [0x416], sp         ; 0x1000
 ; 6: desplazamientos por inmediato, RCL y SAR
 mov ax, 0x8001
 shl ax, 4               ; 0x0010
 mov [0x418], ax
 mov ax, 0x8000
 sar ax, 3               ; 0xF000
 mov [0x41A], ax
 stc
 mov al, 0x80
 rcl al, 1               ; 0x01, CF = 1
 mov [0x41C], al
 ; 7: llamada e INT (vector 0x40 a mi rutina)
 mov word [0x40*4], rutina
 mov word [0x40*4+2], cs
 mov byte [0x41E], 0
 int 0x40
 call sub1
 ; 8: XLAT y LOOP
 mov bx, 0x200
 mov al, 2
 xlat                    ; 'M'
 mov [0x420], al
 mov cx, 5
 xor dx, dx
lp: add dx, cx
 loop lp                 ; 15
 mov [0x422], dx
 hlt
rutina: mov byte [0x41E], 0x77
 iret
sub1: inc byte [0x41E]
 ret
