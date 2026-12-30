; El programa del sonido, para el Z80. El 68000 le manda ordenes: 1 y 3 son de la BIOS; de $20 en adelante, las del juego.
        seccion ramz
orden:  ds.b    1

        seccion m
        di
        jp      inicio

        org     $38                     ; el aviso del chip de sonido: aqui no se usa
        ei
        reti

        org     $66                     ; ha llegado una orden
        push    af
        in      a,(0)
        ld      (orden),a
        out     ($0C),a                 ; se contesta con la misma
        pop     af
        retn

inicio: ld      sp,$FFFC
        im      1
        xor     a
        ld      (orden),a
        ld      hl,callar
        call    manda
        out     ($08),a                 ; que se pueda avisar de las ordenes
espera: ld      a,(orden)
        or      a
        jr      z,espera
        ld      c,a
        xor     a
        ld      (orden),a
        ld      a,c
        cp      3                       ; 3: empezar de cero
        jr      z,inicio
        ld      hl,callar
        cp      1                       ; 1: callarse
        jr      z,suena
        ld      hl,salto
        cp      $20
        jr      z,suena
        ld      hl,empezar
        cp      $21
        jr      nz,espera
suena:  call    manda
        jr      espera

; manda al chip una lista de registro y valor, acabada en $FF
manda:  ld      a,(hl)
        cp      $FF
        ret     z
        out     ($04),a
        inc     hl
        ex      (sp),hl                 ; el chip necesita un respiro entre una cosa y otra
        ex      (sp),hl
        ld      a,(hl)
        out     ($05),a
        inc     hl
        ld      b,8
.pausa: djnz    .pausa
        jr      manda

; El canal A de los tres sencillos: 0 y 1, la nota (mas pequeno, mas agudo); 7, que canales suenan; 8 = $10, que se apague solo; 11 y 12,
; cuanto tarda; 13, empezar
callar:  db     7,$3F, 8,0, 9,0, 10,0, $FF
salto:   db     0,$C0, 1,0, 7,$3E, 8,$10, 11,0, 12,$06, 13,0, $FF
empezar: db     0,$60, 1,0, 7,$3E, 8,$10, 11,0, 12,$18, 13,0, $FF
