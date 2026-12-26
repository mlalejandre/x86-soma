; SOMA_1202_PC_MAQUINA: sector de arranque FAT12/FAT16 para las pruebas de SOMA PC. Busca KERNEL.SYS en la carpeta raiz y lo carga
; entero en 0060:0000 (tiene que estar en clusters seguidos). nasm -f bin -o arranque.bin pc_arranque_1202.asm
        cpu 8086
        org 0x7C00
        jmp short inicio
        nop
        times 0x3E - ($ - $$) db 0      ; el BPB lo pone quien da formato
%define SPC    byte [bp + 0x0D]
%define RSV    word [bp + 0x0E]
%define FATS   byte [bp + 0x10]
%define RAIZ   word [bp + 0x11]
%define SPF    word [bp + 0x16]
%define SPT    word [bp + 0x18]
%define CAB    word [bp + 0x1A]
%define OCUL   word [bp + 0x1C]
inicio: cli
        xor ax, ax
        mov ds, ax
        mov ax, 0x1FE0                  ; el nucleo pisa 0000:7C00: antes, nos mudamos a 1FE0:7C00
        mov es, ax
        mov si, 0x7C00
        mov di, si
        mov cx, 256
        cld
        rep movsw
        jmp 0x1FE0:mudado
mudado: mov ds, ax
        mov ss, ax
        mov sp, 0x7C00
        mov bp, 0x7C00
        sti
        mov [unidad], dl
        mov al, FATS
        cbw
        mul SPF
        add ax, RSV
        add ax, OCUL
        mov si, ax                      ; primer sector de la raiz
        mov ax, RAIZ
        mov cl, 4
        shr ax, cl
        mov di, ax                      ; cuantos ocupa
        add ax, si
        mov [datos], ax
busca:  mov ax, si
        mov bx, 0x7E00
        call lee
        push si
        push di
        mov dx, 16
        mov di, 0x7E00
otra:   mov si, nombre
        mov cx, 11
        push di
        repe cmpsb
        pop di
        je hallado
        add di, 32
        dec dx
        jnz otra
        pop di
        pop si
        inc si
        dec di
        jnz busca
mal:    mov si, texto
dice:   lodsb
        test al, al
        jz para
        mov ah, 0x0E
        int 0x10
        jmp dice
para:   hlt
        jmp para
hallado:
        mov ax, [di + 26]
        dec ax
        dec ax
        mov cl, SPC
        xor ch, ch
        mul cx
        add ax, [datos]
        mov si, ax
        mov ax, [di + 28]
        mov dx, [di + 30]
        add ax, 511
        adc dx, 0
        mov cx, 512
        div cx
        mov di, ax                      ; sectores del archivo
        mov ax, 0x60
        mov es, ax
carga:  mov ax, si
        xor bx, bx
        call lee
        mov ax, es
        add ax, 32
        mov es, ax
        inc si
        dec di
        jnz carga
        mov bl, [unidad]
        mov dl, bl
        jmp 0x60:0
; el sector AX en ES:BX
lee:    push ax
        push cx
        push dx
        xor dx, dx
        div SPT
        inc dl
        mov cl, dl
        xor dx, dx
        div CAB
        mov ch, al
        ror ah, 1
        ror ah, 1
        or cl, ah
        mov dh, dl
        mov dl, [unidad]
        mov ax, 0x0201
        int 0x13
        jc reint
        pop dx
        pop cx
        pop ax
        ret
reint:  pop dx
        pop cx
        pop ax
        jmp lee
nombre  db 'KERNEL  SYS'
texto   db 'Falta KERNEL.SYS', 0
unidad  db 0
datos   dw 0
        times 510 - ($ - $$) db 0
        dw 0xAA55
