; Los nombres de la consola. Aqui no se gasta ni un byte: son solo numeros con nombre.

; --- el video: la memoria de video se escribe poniendo antes la direccion
VRAM_DIR    = $3C0000       ; en que palabra se escribe
VRAM_DATO   = $3C0002       ; lo que se escribe; luego la direccion avanza sola...
VRAM_PASO   = $3C0004       ; ...tanto como diga esto
IRQ_VISTA   = $3C000C       ; avisar de que una interrupcion ya se ha atendido
PALETAS     = $400000       ; 256 paletas de 16 colores
COLOR_FONDO = $401FFE       ; el color que hay detras de todo

; --- en la memoria de video
FIJA        = $7000         ; la capa fija: 40 columnas de 32 casillas, de arriba abajo
SPR_CASILLA = $0000         ; de cada sprite, 64 palabras: sus casillas (numero y atributos)
SPR_TAMANO  = $8000         ; de cada sprite, cuanto encoge ($0FFF: nada)
SPR_Y       = $8200         ; de cada sprite, donde esta, si va pegado al anterior y cuantas casillas tiene de alto
SPR_X       = $8400         ; de cada sprite, su columna
PEGADO      = $40           ; en SPR_Y: pegado a la derecha del anterior

; --- otras
PERRO       = $300001       ; el perro guardian: hay que tocarlo en cada cuadro o la consola se reinicia
SONIDO      = $320000       ; una orden para el Z80
LETRAS_JUEGO = $3A001B      ; escribir aqui: usar las letras del cartucho, y no las de la consola
VECTORES_JUEGO = $3A0013    ; y las interrupciones del cartucho
PILA        = $10F300

; --- la BIOS: lo que deja en la memoria...
BIOS_MODO     = $10FD80     ; el bit 7: 1 si manda el juego
BIOS_ES_MVS   = $10FD82     ; $80 en la recreativa, 0 en la consola
BIOS_P1       = $10FD96     ; el mando 1: lo que esta pulsado
BIOS_P1_NUEVO = $10FD97     ; lo que se acaba de pulsar
BIOS_PETICION = $10FDAE     ; que quiere: 0 prepararse, 1 presentacion, 2 demostracion, 3 titulo
BIOS_JUEGO    = $10FDAF     ; se le dice: 1 titulo o demostracion, 2 jugando
BIOS_START    = $10FDB4     ; quien ha pulsado Start
BIOS_JUG1     = $10FDB6     ; se le dice: 1 el jugador 1 esta jugando, 3 ha acabado
; ...y sus rutinas
BIOS_INT1     = $C00438     ; su fin de cuadro
BIOS_VUELVE   = $C00444     ; devolverle el mando
BIOS_MANDOS   = $C0044A     ; leer los mandos, Start y las monedas

; --- los bits del mando
ARRIBA = 0
ABAJO  = 1
IZQ    = 2
DCHA   = 3
BOT_A  = 4
BOT_B  = 5
BOT_C  = 6
BOT_D  = 7
