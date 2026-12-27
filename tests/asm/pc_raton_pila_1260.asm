; SOMA_1260_RATON_PILA: sector de arranque con un raton PS/2 por la BIOS y una rutina lenta. Envuelve la INT 74h, como los STACKS de DOS, y cuenta cuantas hay a la vez, una dentro
; de otra. 0600h: ahora; 0602h: la mas honda; 0604h: cuantas. nasm -f bin
org 0x7C00
  cli
  xor ax,ax
  mov ds,ax
  mov es,ax
  mov ss,ax
  mov sp,0x7C00
  mov word [0x600],0
  mov word [0x602],0
  mov word [0x604],0
  mov eax,[0x74*4]
  mov [viejo],eax
  mov word [0x74*4],nuevo
  mov [0x74*4+2],ax
  mov word [0x74*4+2],0
  sti
  mov ax,0xC205
  mov bh,3
  int 0x15
  mov ax,0xC207
  mov bx,rut
  int 0x15
  mov ax,0xC200
  mov bh,1
  int 0x15
q: hlt
  jmp q
rut: push cx
  mov cx,20000
g: loop g
  pop cx
  retf
nuevo: push ax
  inc word [cs:0x604]
  inc word [cs:0x600]
  mov ax,[cs:0x600]
  cmp ax,[cs:0x602]
  jbe n
  mov [cs:0x602],ax
n: pushf
  call far [cs:viejo]
  push cx
  mov cx,3000
h: loop h
  pop cx
  dec word [cs:0x600]
  pop ax
  iret
viejo: dd 0
times 510-($-$$) db 0
dw 0xAA55
