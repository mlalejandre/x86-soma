; El programa del sonido, para el Z80. Toca una cancion (hasta 4 canales FM, 3 sencillos y 6 de voces) y encima, hasta 4 efectos a la vez.
; Ordenes: 1 callar todo y 3 empezar de cero (las dos son de la BIOS); 4 parar la musica; 5 una nota suelta; de $20 a $7F, un efecto; de $80 en adelante, una cancion.
; Aparte, una grabacion larga (SOMA_1441_NEOGEO_GRABA), por el canal que tiene el chip para eso: la lleva una cancion o la pide un efecto. Solo una a la vez.
; Los datos los hace SOMA en salida/sonido.asm. Cada voz es una lista de bytes:
;   0-95 una nota (dura lo que diga la ultima duracion)   96 callar   97 n duracion   98 n instrumento   99 n volumen (0-15)
;   100 n lados (1 derecha, 2 izquierda, 3 los dos)   101 dir seguir en otro sitio   102 fin   103 n deslizar   104 seguir igual
Z_VOCES = 17                            ; 13 de la musica y 4 de los efectos
V_DIR   = 0                             ; por donde va
V_RESTA = 2                             ; cuanto le queda a lo que suena
V_DURA  = 3
V_INST  = 4
V_VOL   = 5
V_CANAL = 6                             ; 0-3 FM, 4-6 sencillos, 7-12 voces
V_SI    = 7                             ; 1: en marcha
V_FREC  = 8                             ; la frecuencia puesta
V_DESL  = 10                            ; lo que cambia en cada paso
V_ENV   = 11                            ; por donde va el volumen (en los sencillos)
V_LADOS = 13
V_BANCO = 14
V_SUENA = 15                            ; 1: hay una nota puesta

        seccion ramz
; SOMA_1414_NEOGEO_MUSICA: la cola y la nota suelta
z_cola:  ds.b 16                        ; las ordenes que han llegado y aun no se han hecho. Va lo primero, para que empiece en $xx00
z_llega: ds.b 2                         ; donde va la siguiente
z_toca_: ds.b 2                         ; cual es la que toca
z_falta: ds.b 1                         ; cuantos datos faltan de la orden 5
z_datos: ds.b 5
z_nota_: ds.b 8                         ; la nota de prueba, como una voz
z_tic:   ds.b 1
z_voces: ds.b Z_VOCES*16
z_robado: ds.b 13                       ; por canal: 1, lo tiene un efecto
z_mezcla: ds.b 1                        ; que sencillos suenan
z_efecto: ds.b 1                        ; a que voz de efecto le toca
z_graba_de: ds.b 1                      ; de quien es la grabacion que suena: 0 de nadie, 1 de la musica, 2 de un efecto
z_graba_q: ds.b 1                       ; la que lleva la cancion que suena, mas uno

        seccion m
        di
        jp      z_inicio

        org     $38                     ; el temporizador: 60 veces por segundo
        push    af
        ld      a,1
        ld      (z_tic),a
        pop     af
        reti                            ; sin ei: el aviso lo quita el bucle, que es quien habla con el chip

        org     $66                     ; ha llegado una orden
        push    af
        push    hl
        in      a,($00)
        ld      hl,(z_llega)
        ld      (hl),a
        inc     l
        res     4,l
        ld      (z_llega),hl
        out     ($0C),a
        pop     hl
        pop     af
        retn

z_inicio:
        ld      sp,$FFFC
        im      1
        ld      hl,z_cola               ; la memoria, a cero
        ld      de,z_cola+1
        ld      bc,$07E0
        ld      (hl),0
        ldir
        ld      hl,z_cola
        ld      (z_llega),hl
        ld      (z_toca_),hl
z_empieza:
        call    z_calla
        ld      d,$26                   ; el temporizador B: 116 pasos de 144 millonesimas
        ld      e,140
        call    z_a
        ld      d,$27
        ld      e,$2A
        call    z_a
        out     ($08),a                 ; ya se pueden recibir ordenes
        ei
        jr      z_bucle
; SOMA_1436_NEOGEO_ENCOGE: la orden 3, empezar de cero. Tarda mas de un cuadro, y mientras pueden llegar otras (la musica del titulo): la cola no se toca
z_de_cero:
        ld      sp,$FFFC
        ld      hl,z_falta
        ld      de,z_falta+1
        ld      bc,$07C0
        ld      (hl),0
        ldir
        jr      z_empieza
z_bucle:
        ld      hl,(z_toca_)
        ld      a,(z_llega)
        cp      l
        jr      z,.nada
        ld      a,(hl)
        inc     l
        res     4,l
        ld      (z_toca_),hl
        call    z_ordena
        jr      z_bucle
.nada:
        ld      a,(z_tic)
        or      a
        jr      z,z_bucle
        xor     a
        ld      (z_tic),a
        ld      d,$27                   ; que vuelva a contar
        ld      e,$2A
        call    z_a
        ei
        call    z_paso
        call    z_graba_mira
        jr      z_bucle

; ---------------------------------------------------------------- las ordenes
z_ordena:
        ld      c,a
        ld      a,(z_falta)             ; es un dato de la orden 5?
        or      a
        jr      nz,z_dato
        ld      a,c
        cp      3
        jp      z,z_de_cero
        cp      1
        jp      z,z_calla
        cp      4
        jp      z,z_para
        cp      5
        jr      z,.cinco
        cp      $20
        ret     c
        cp      $80
        jp      c,z_ef
        jr      z_cancion
.cinco: ld      (z_falta),a
        ret

z_dato: dec     a                       ; canal, instrumento, volumen, lo que dura y la nota: una nota suelta, para oirla en el estudio
        ld      (z_falta),a
        ld      e,a
        ld      d,0
        ld      hl,z_datos
        add     hl,de
        ld      (hl),c
        or      a
        ret     nz
        ld      hl,z_nota_
        ld      (hl),98
        inc     hl
        ld      a,(z_datos+3)
        ld      (hl),a
        inc     hl
        ld      (hl),99
        inc     hl
        ld      a,(z_datos+2)
        ld      (hl),a
        inc     hl
        ld      (hl),97
        inc     hl
        ld      a,(z_datos+1)
        ld      (hl),a
        inc     hl
        ld      a,(z_datos)
        ld      (hl),a
        inc     hl
        ld      (hl),102
        ld      a,(z_datos+4)
        ld      b,a
        ld      c,0
        ld      de,z_nota_
        jp      z_ef_pon

z_cancion:                              ; una cancion
        sub     $80
        cp      Z_CANCIONES
        ret     nc
        push    af
        call    z_para
        pop     af
        ld      l,a                     ; de cada una: el banco y donde estan sus 13 voces
        ld      h,0
        add     hl,hl
        add     hl,hl
        ld      de,z_canciones
        add     hl,de
        ld      c,(hl)                  ; banco
        inc     hl
        ld      a,(hl)                  ; y su grabacion, si la lleva
        ld      (z_graba_q),a
        inc     hl
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        call    z_banco
        ld      ix,z_voces
        ld      b,0
.una:   ld      a,(de)
        ld      l,a
        inc     de
        ld      a,(de)
        ld      h,a
        inc     de
        or      l
        jr      z,.no
        call    z_pon_voz
.no:    push    de
        ld      de,16
        add     ix,de
        pop     de
        inc     b
        ld      a,b
        cp      13
        jr      nz,.una
        ld      a,(z_graba_q)
        or      a
        ret     z
        dec     a
        ld      c,1
; SOMA_1441_NEOGEO_GRABA: a, cual; c, de quien. Cada una: principio y final (en paginas de 256), velocidad, volumen y banderas ($80 y $40 los lados, $10 que se repita)
z_graba:
        ld      l,a
        ld      a,c
        ld      (z_graba_de),a
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      de,z_grabas
        add     hl,de
        ld      d,$10                   ; primero se para
        ld      e,1
        call    z_a
        ld      d,$1C                   ; y se borra lo de que ha llegado al final
        ld      e,$80
        call    z_a
        ld      e,0
        call    z_a
        ld      b,7
        ld      ix,.reg
.r:     ld      d,(ix+0)
        inc     ix
        ld      e,(hl)
        inc     hl
        call    z_a
        djnz    .r
        ld      a,(hl)
        and     $C0
        ld      e,a
        ld      d,$11
        call    z_a
        ld      a,(hl)
        and     $10
        or      $80
        ld      e,a
        ld      d,$10
        jp      z_a
.reg:   db      $12,$13,$14,$15,$19,$1A,$1B
; si un efecto habia quitado la musica grabada y ya ha acabado, vuelve desde el principio (si es de las que se repiten)
z_graba_mira:
        ld      a,(z_graba_de)
        cp      2
        ret     nz
        in      a,($06)                 ; el chip dice que ha llegado al final
        rlca
        ret     nc
        xor     a
        ld      (z_graba_de),a
        ld      a,(z_graba_q)
        or      a
        ret     z
        dec     a
        ld      l,a
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      de,z_grabas+7
        add     hl,de
        bit     4,(hl)
        ret     z
        ld      c,1
        jp      z_graba

z_pon_voz:                              ; ix la voz, hl sus datos, b el canal, c el banco
        ld      (ix+V_DIR),l
        ld      (ix+V_DIR+1),h
        ld      (ix+V_RESTA),1
        ld      (ix+V_DURA),6
        ld      (ix+V_INST),0
        ld      (ix+V_VOL),15
        ld      (ix+V_CANAL),b
        ld      (ix+V_DESL),0
        ld      (ix+V_LADOS),$C0
        ld      (ix+V_BANCO),c
        ld      (ix+V_SUENA),0
        ld      (ix+V_SI),1
        ret

z_ef:   sub     $20                     ; un efecto
        cp      Z_EFECTOS
        ret     nc
        ld      l,a
        ld      h,0
        add     hl,hl
        add     hl,hl
        ld      de,z_efectos
        add     hl,de
        ld      c,(hl)                  ; banco
        inc     hl
        ld      b,(hl)                  ; canal
        inc     hl
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        ld      a,b
        cp      13                      ; no es una voz: es una grabacion
        jr      nz,z_ef_pon
        ld      a,e
        ld      c,2
        jp      z_graba
z_ef_pon:                               ; c el banco, b el canal, de los datos
        push    de
        ld      ix,z_voces+13*16        ; si otro efecto usa ese canal, se queda con su sitio
        ld      e,4
.busca: ld      a,(ix+V_SI)
        or      a
        jr      z,.otro
        ld      a,(ix+V_CANAL)
        cp      b
        jr      z,.pon
.otro:  push    de
        ld      de,16
        add     ix,de
        pop     de
        dec     e
        jr      nz,.busca
        ld      a,(z_efecto)            ; y si no, por turno
        inc     a
        and     3
        ld      (z_efecto),a
        ld      ix,z_voces+13*16
        jr      z,.libre
        ld      de,16
.t:     add     ix,de
        dec     a
        jr      nz,.t
.libre: ld      a,(ix+V_SI)             ; el que estaba, fuera
        or      a
        jr      z,.pon
        push    bc
        call    z_acaba
        pop     bc
.pon:   pop     hl
        call    z_pon_voz
        ld      e,b
        ld      d,0
        ld      hl,z_robado
        add     hl,de
        ld      (hl),1
        ret

z_para: xor     a                       ; la musica, fuera
        ld      (z_graba_q),a
        ld      ix,z_voces
        ld      b,13
.v:     push    bc
        ld      a,(ix+V_SI)
        or      a
        call    nz,z_corta
        ld      (ix+V_SI),0
        ld      de,16
        add     ix,de
        pop     bc
        djnz    .v
        ld      a,(z_graba_de)          ; y su grabacion; la de un efecto sigue
        dec     a
        ret     nz
        ld      (z_graba_de),a
        ld      d,$10
        ld      e,1
        jp      z_a

z_calla:                                ; todo, fuera
        xor     a
        ld      (z_graba_de),a
        ld      (z_graba_q),a
        ld      hl,z_voces
        ld      de,z_voces+1
        ld      bc,Z_VOCES*16+12
        ld      (hl),0
        ldir
        ld      a,$3F
        ld      (z_mezcla),a
        ld      hl,.lista
.l:     ld      a,(hl)
        cp      $FF
        jr      z,.v
        ld      d,a
        inc     hl
        ld      e,(hl)
        inc     hl
        call    z_a
        jr      .l
.v:     ld      d,$00                   ; las voces
        ld      e,$BF
        call    z_b
        ld      d,$01                   ; y su volumen general
        ld      e,$3F
        jp      z_b
.lista: db      $10,1,$07,$3F,$08,0,$09,0,$0A,0,$28,1,$28,2,$28,5,$28,6,$FF

; ---------------------------------------------------------------- un paso de todas las voces
z_paso: ld      ix,z_voces
        ld      b,Z_VOCES
.v:     push    bc
        ld      a,(ix+V_SI)
        or      a
        call    nz,z_voz
        ld      de,16
        add     ix,de
        pop     bc
        djnz    .v
        ret

; ix: una voz. Devuelve carry si otro tiene su canal (la musica, cuando suena un efecto)
z_mia:  push    ix
        pop     hl
        ld      de,z_voces+13*16
        or      a
        sbc     hl,de
        ret     nc                      ; un efecto: siempre
        ld      e,(ix+V_CANAL)
        ld      d,0
        ld      hl,z_robado
        add     hl,de
        ld      a,(hl)
        or      a
        ret     z
        scf
        ret

z_banco:                                ; c: que banco se ve en $8000
        ld      b,c
        ld      a,c
        push    bc
        ld      c,$0B
        in      a,(c)
        pop     bc
        ld      b,0
        ret

z_voz:  dec     (ix+V_RESTA)
        jp      nz,z_sigue
        ld      b,(ix+V_BANCO)
        ld      c,$0B
        in      a,(c)
        ld      l,(ix+V_DIR)
        ld      h,(ix+V_DIR+1)
.lee:   ld      a,(hl)
        inc     hl
        cp      96
        jr      c,.nota
        jr      z,.calla
        cp      104
        jr      z,.dura
        cp      102
        jr      z,.fin
        ld      e,(hl)
        inc     hl
        cp      101
        jr      z,.salta
        cp      97
        jr      z,.o97
        cp      98
        jr      z,.o98
        cp      99
        jr      z,.o99
        cp      100
        jr      z,.o100
        ld      (ix+V_DESL),e
        jr      .lee
.o97:   ld      (ix+V_DURA),e
        jr      .lee
.o98:   ld      (ix+V_INST),e
        ld      (ix+V_SUENA),0
        jr      .lee
.o99:   ld      (ix+V_VOL),e
        jr      .lee
.o100:  ld      a,e
        rrca
        rrca
        ld      (ix+V_LADOS),a
        jr      .lee
.salta: ld      d,(hl)
        ex      de,hl
        jr      .lee
.fin:   jp      z_acaba
.calla: push    hl
        call    z_corta
        pop     hl
        jr      .dura
.nota:  push    hl
        call    z_toca
        pop     hl
.dura:  ld      (ix+V_DIR),l
        ld      (ix+V_DIR+1),h
        ld      a,(ix+V_DURA)
        ld      (ix+V_RESTA),a
        ret

z_acaba:                                ; esta voz ha terminado
        call    z_corta
        ld      (ix+V_SI),0
        push    ix
        pop     hl
        ld      de,z_voces+13*16
        or      a
        sbc     hl,de
        ret     c                       ; era de la musica
        ld      e,(ix+V_CANAL)          ; un efecto: el canal vuelve a la musica
        ld      d,0
        ld      hl,z_robado
        add     hl,de
        ld      (hl),0
        ld      l,(ix+V_CANAL)          ; que tendra que volver a poner su instrumento
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      de,z_voces+V_SUENA
        add     hl,de
        ld      (hl),0
        ret

z_corta:                                ; que deje de sonar
        call    z_mia
        ret     c
        ld      a,(ix+V_CANAL)
        cp      4
        jr      c,.fm
        cp      7
        jr      c,.ssg
        sub     7
        call    z_bit
        or      $80
        ld      e,a
        ld      d,0
        jp      z_b
.fm:    call    z_tecla
        ld      e,a
        ld      d,$28
        jp      z_a
.ssg:   add     a,4                     ; $08 a $0A: su volumen
        ld      d,a
        ld      e,0
        ld      (ix+V_ENV+1),0
        ld      (ix+V_ENV),0
        jp      z_a

z_bit:  ld      b,a                     ; a -> 1 << a
        ld      a,1
        inc     b
        jr      .q
.d:     add     a,a
.q:     djnz    .d
        ret

z_tecla:                                ; el canal FM -> como se llama al tocarlo: 1, 2, 5, 6
        push    hl
        push    de
        ld      e,a
        ld      d,0
        ld      hl,.t
        add     hl,de
        ld      a,(hl)
        pop     de
        pop     hl
        ret
.t:     db      1,2,5,6

; a: la nota
z_toca: ld      c,a
        call    z_mia
        ret     c
        ld      a,(ix+V_CANAL)
        cp      4
        jp      c,z_fm
        cp      7
        jp      c,z_ssg
; una voz: la nota dice cual
        ld      l,c
        ld      h,0
        add     hl,hl
        add     hl,hl
        ld      de,z_muestras
        add     hl,de
        push    hl
        ld      a,(ix+V_CANAL)
        sub     7
        ld      c,a
        call    z_bit
        or      $80                     ; primero se para
        ld      e,a
        ld      d,0
        call    z_b
        ld      a,(ix+V_VOL)            ; el volumen y los lados
        add     a,a
        or      (ix+V_LADOS)
        inc     a
        ld      e,a
        ld      a,c
        add     a,$08
        ld      d,a
        call    z_b
        pop     hl
        ld      b,4                     ; de donde a donde
        ld      a,c
        add     a,$10
        ld      d,a
.p:     ld      e,(hl)
        inc     hl
        call    z_b
        ld      a,d
        add     a,8
        ld      d,a
        djnz    .p
        ld      a,c
        call    z_bit
        ld      e,a
        ld      d,0
        jp      z_b

; ---------------------------------------------------------------- los canales FM
z_fm:   ld      a,(ix+V_SUENA)          ; el instrumento, si ha cambiado
        or      a
        push    bc
        call    z,z_pon_fm
        pop     bc
        ld      a,(ix+V_CANAL)
        call    z_tecla
        ld      e,a
        ld      d,$28
        call    z_a
        ld      a,c                     ; la octava y la nota
        ld      b,0
.o:     cp      12
        jr      c,.n
        sub     12
        inc     b
        jr      .o
.n:     ld      l,a
        ld      h,0
        add     hl,hl
        ld      de,z_notas_fm
        add     hl,de
        ld      a,(hl)
        ld      (ix+V_FREC),a
        inc     hl
        ld      a,b
        add     a,a
        add     a,a
        add     a,a
        or      (hl)
        ld      (ix+V_FREC+1),a
        call    z_frec_fm
        ld      a,(ix+V_CANAL)
        call    z_tecla
        or      $F0
        ld      e,a
        ld      d,$28
        jp      z_a
z_frec_fm:
        ld      a,(ix+V_CANAL)
        and     1
        add     a,$A5                   ; $A5 o $A6: la parte alta, primero
        ld      d,a
        ld      e,(ix+V_FREC+1)
        call    z_ab
        ld      a,d
        sub     4
        ld      d,a
        ld      e,(ix+V_FREC)
        jp      z_ab

z_pon_fm:                               ; 28 registros de los operadores, el algoritmo y los lados
        ld      (ix+V_SUENA),1
        ld      l,(ix+V_INST)
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl                   ; 32 bytes cada uno
        ld      de,z_inst_fm
        add     hl,de
        ld      a,(ix+V_CANAL)
        and     1
        add     a,$31
        ld      d,a
        ld      b,28
.r:     ld      e,(hl)
        inc     hl
        ld      a,d
        and     $F0
        cp      $40
        call    z,z_volumen
        call    z_ab
        ld      a,d
        add     a,4
        ld      d,a
        djnz    .r
        ld      e,(hl)                  ; $B1 o $B2
        inc     hl
        inc     hl
        ld      a,(ix+V_CANAL)
        and     1
        add     a,$B1
        ld      d,a
        call    z_ab
        ld      a,d
        add     a,4
        ld      d,a
        ld      e,(ix+V_LADOS)
        jp      z_ab
z_volumen:                              ; a los operadores que se oyen se les baja segun el volumen
        push    hl
        push    de
        ld      l,(ix+V_INST)
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      de,z_inst_fm+29         ; que operadores se oyen: un bit cada uno
        add     hl,de
        pop     de
        ld      a,d
        rrca
        rrca
        and     3
        push    bc
        ld      b,a
        inc     b
        ld      a,(hl)
        jr      .q
.s:     rrca
.q:     djnz    .s
        pop     bc
        pop     hl
        rrca
        ret     nc
        ld      a,15
        sub     (ix+V_VOL)
        add     a,a
        add     a,a
        add     a,e
        jp      p,.b
        ld      a,127
.b:     ld      e,a
        ret

; ---------------------------------------------------------------- los canales sencillos
z_ssg:  ld      a,c                     ; la tabla es de la octava 2: en cada una mas, la mitad
        sub     24
        jr      nc,.o
        xor     a
.o:     ld      b,0
.o2:    cp      12
        jr      c,.n
        sub     12
        inc     b
        jr      .o2
.n:     ld      l,a
        ld      h,0
        add     hl,hl
        ld      de,z_notas_ssg
        add     hl,de
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        inc     b
        jr      .q
.m:     srl     d
        rr      e
.q:     djnz    .m
        ld      (ix+V_FREC),e
        ld      (ix+V_FREC+1),d
        call    z_frec_ssg
        ld      l,(ix+V_INST)           ; el instrumento: su lista de volumenes
        ld      h,0
        add     hl,hl
        ld      de,z_inst_ssg
        add     hl,de
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        ld      a,(de)                  ; lo primero: 0 tono, 1 ruido, 2 los dos; y como de grave es el ruido
        inc     de
        ld      c,a
        ld      a,(de)
        inc     de
        ld      (ix+V_ENV),e
        ld      (ix+V_ENV+1),d
        push    af
        ld      a,(ix+V_CANAL)
        sub     4
        ld      b,a
        call    z_bit
        ld      d,a                     ; d: su bit de tono; e: el de ruido
        add     a,a
        add     a,a
        add     a,a
        ld      e,a
        ld      a,(z_mezcla)
        or      d
        or      e
        ld      l,a
        ld      a,c
        cp      1
        jr      z,.sin_tono
        ld      a,l
        xor     d
        ld      l,a
.sin_tono:
        ld      a,c
        or      a
        jr      z,.sin_ruido
        ld      a,l
        xor     e
        ld      l,a
.sin_ruido:
        ld      a,l
        ld      (z_mezcla),a
        ld      e,a
        ld      d,$07
        call    z_a
        pop     af
        ld      e,a
        ld      a,c
        or      a
        ld      d,$06
        call    nz,z_a
        jr      z_env
z_frec_ssg:
        ld      a,(ix+V_CANAL)
        sub     4
        add     a,a
        ld      d,a
        ld      e,(ix+V_FREC)
        call    z_a
        inc     d
        ld      e,(ix+V_FREC+1)
        jp      z_a
z_env:  ld      l,(ix+V_ENV)            ; el volumen de este paso: 0-15; 16 n: volver n pasos atras; 17: quedarse
        ld      h,(ix+V_ENV+1)
        ld      a,h
        or      a
        ret     z
        ld      a,(hl)
        cp      16
        jr      c,.v
        ret     nz
        inc     hl
        ld      e,(hl)
        ld      d,0
        or      a
        sbc     hl,de
        ld      a,(hl)
.v:     inc     hl
        ld      (ix+V_ENV),l
        ld      (ix+V_ENV+1),h
        ld      b,(ix+V_VOL)            ; con el volumen de la voz
        add     a,b
        sub     15
        jr      nc,.b
        xor     a
.b:     ld      e,a
        ld      a,(ix+V_CANAL)
        add     a,4
        ld      d,a
        jp      z_a

; entre nota y nota: los volumenes de los sencillos y los deslizamientos
z_sigue:
        call    z_mia
        ret     c
        ld      a,(ix+V_CANAL)
        cp      7
        ret     nc
        ld      a,(ix+V_DESL)
        or      a
        jr      z,.sin
        ld      e,a
        rlca
        sbc     a,a
        ld      d,a
        ld      l,(ix+V_FREC)
        ld      h,(ix+V_FREC+1)
        ld      a,(ix+V_CANAL)
        cp      4
        jr      nc,.resta
        add     hl,de
        jr      .pon
.resta: or      a
        sbc     hl,de
        bit     7,h
        jr      z,.pon
        ld      hl,1
.pon:   ld      (ix+V_FREC),l
        ld      (ix+V_FREC+1),h
        ld      a,(ix+V_CANAL)
        cp      4
        jp      c,z_frec_fm
        call    z_frec_ssg
.sin:   ld      a,(ix+V_CANAL)
        cp      4
        jp      nc,z_env
        ret

; ---------------------------------------------------------------- escribir en el chip: d el registro, e el valor
z_ab:   ld      a,(ix+V_CANAL)          ; los canales 2 y 3 van por el otro lado
        cp      2
        jr      nc,z_b
z_a:    in      a,($04)
        rlca
        jr      c,z_a
        ld      a,d
        out     ($04),a
        ex      (sp),hl
        ex      (sp),hl
        ld      a,e
        out     ($05),a
        ret
z_b:    in      a,($04)
        rlca
        jr      c,z_b
        ld      a,d
        out     ($06),a
        ex      (sp),hl
        ex      (sp),hl
        ld      a,e
        out     ($07),a
        ret

z_notas_fm:  dw 617,654,693,734,778,824,873,925,980,1038,1100,1165
z_notas_ssg: dw 1911,1804,1703,1607,1517,1432,1351,1276,1204,1136,1073,1012
        include "salida/sonido.asm"
