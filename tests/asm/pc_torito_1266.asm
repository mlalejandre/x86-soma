; SOMA_1266_ARRANQUE_CD: los tres programas de tests/test_pc_torito_1266.c (cada uno, por separado, con nasm -f bin -D DISQ, -D SUELTO o -D DURO)
%ifdef DISQ
; sector de arranque del disquete que trae el CD: lee el sector 37 (cilindro 1, cabeza 0, sector 2) y lo apunta en 0:500; intenta escribir (AH en 504) y pide el estado (4B01h, en 0:510)
 org 0x7C00
 mov [0x508], dl
 mov ax,0x0201
 mov bx,0x500
 mov es,bx
 xor bx,bx
 mov cx,0x0102
 mov dh,0
 int 0x13
 mov ax,[es:0]
 mov [0x500],ax
 mov ax,0x0301
 mov cx,2
 int 0x13
 mov [0x504],ah
 mov ax,0x4B01
 mov si,0x510
 int 0x13
 mov ah,8
 int 0x13
 mov [0x506],cx
 mov byte [0x50A],0xAC
 sti
x: hlt
 jmp x
 times 510-($-$$) db 0
 dw 0xAA55
%elifdef SUELTO
; programa suelto del CD (sin emulacion): 4 sectores de 512; lee con 42h los sectores 30 y 31 del CD en 5000:0
 org 0x7C00
 mov [0x508], dl
 mov si,p
 mov ah,0x42
 int 0x13
 sbb al,al
 mov [0x504],al
 mov bx,0x5000
 mov es,bx
 mov ax,[es:0x800]
 mov [0x500],ax
 mov ax,[fin]
 mov [0x502],ax
 mov ah,0x41
 mov bx,0x55AA
 int 0x13
 mov [0x506],bx
 mov byte [0x50A],0xAD
 sti
x: hlt
 jmp x
p: db 16,0
 dw 2,0,0x5000
 dd 30,0
 times 2046-($-$$) db 0
fin: dw 0x7E57
%else
; el sistema de C:
 org 0x7C00
 mov [0x508], dl
 mov byte [0x50A],0xC0
 sti
x: hlt
 jmp x
 times 510-($-$$) db 0
 dw 0xAA55
%endif
