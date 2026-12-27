; SOMA_1256_ADELANTO: sector de arranque que mide el disco duro (80h) con INT 13h: 8000 sectores seguidos de uno en uno y 2000 salteados. Escribe la suma de lo
; leido cada vez, que tiene que ser la de la imagen. El tiempo lo mide la prueba desde fuera: el reloj del PC no corre mientras espera al disco. nasm -f bin
org 0x7C00
  cli
  xor ax,ax
  mov ds,ax
  mov es,ax
  mov ss,ax
  mov sp,0x7C00
  sti
  mov si,ini
  call pon
  mov dword [lba],64
  mov cx,8000
  mov dword [paso],1
  call mide
  mov dword [lba],9000
  mov cx,2000
  mov dword [paso],5
  call mide
  mov si,fin
  call pon
q: jmp q
mide:
  mov dword [suma],0
v: push cx
  mov si,paq
  mov dl,0x80
  mov ah,0x42
  int 0x13
  jc mal
  mov eax,[0x8000]
  add eax,[0x81FC]
  add [suma],eax
  mov eax,[paso]
  add [lba],eax
  pop cx
  loop v
  mov ax,[suma+2]
  call hex4
  mov ax,[suma]
  call hex
  ret
mal: mov si,err
  call pon
  jmp q
hex: call hex4
  mov al,' '
  jmp letra
hex4: mov cx,4
h: rol ax,4
  push ax
  and al,15
  add al,'0'
  cmp al,'9'
  jbe d
  add al,7
d: call letra
  pop ax
  loop h
  ret
letra: push bx
  mov ah,0x0E
  mov bx,7
  int 0x10
  pop bx
  ret
pon: lodsb
  or al,al
  jz r
  call letra
  jmp pon
r: ret
ini: db 'EMPIEZA ',0
fin: db 'HECHO',0
err: db 'ERROR',0
align 4
paq: db 16,0
  dw 1
  dw 0x8000,0
lba: dd 0,0
paso: dd 0
suma: dd 0
times 510-($-$$) db 0
dw 0xAA55
