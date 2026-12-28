/* SOMA_1201_PC_CPU: el procesador x86 de SOMA PC (docs/SOMA_PC.md). Un solo nucleo para todos los perfiles: el nivel (8086, 186,
 * 286, 386, 486, Pentium) dice que instrucciones hay y como se portan las que cambiaron. Pensado desde el principio para 32 bits:
 * registros de 32, prefijos de operando y de direccion, segmentos con base y limite guardados (como la cache de descriptores del
 * procesador de verdad), excepciones que devuelven la instruccion al principio y una TLB por la que pasa toda la memoria.
 *
 * Puro: ni memoria dinamica, ni coma flotante, ni nada del sistema. La maquina (pc_maq.c) le da la memoria por paginas y los
 * puertos. Se comprueba contra lo que hizo un 386 de verdad (tools/pc_prueba_cpu.py) y en tests/test_pc_cpu_1201.c. */
#ifndef SOMA_PC_CPU_H
#define SOMA_PC_CPU_H
#include <stdint.h>
#include "../core/salto.h"
#include "pc_fpu.h"

enum { PCN_86 = 0, PCN_186, PCN_286, PCN_386, PCN_486, PCN_586, PCN_586M };      /* 586M: el Pentium MMX */
enum { PC_AX, PC_CX, PC_DX, PC_BX, PC_SP, PC_BP, PC_SI, PC_DI };
enum { PC_ES, PC_CS, PC_SS, PC_DS, PC_FS, PC_GS };
enum { PF_C = 1, PF_P = 4, PF_A = 16, PF_Z = 64, PF_S = 128, PF_T = 0x100, PF_I = 0x200, PF_D = 0x400, PF_O = 0x800,
       PF_IOPL = 0x3000, PF_NT = 0x4000, PF_RF = 0x10000, PF_VM = 0x20000, PF_AC = 0x40000, PF_ID = 0x200000 };
/* excepciones */
enum { PCX_DE = 0, PCX_DB = 1, PCX_BP = 3, PCX_OF = 4, PCX_BR = 5, PCX_UD = 6, PCX_NM = 7, PCX_DF = 8, PCX_TS = 10, PCX_NP = 11,
       PCX_SS = 12, PCX_GP = 13, PCX_PF = 14, PCX_MF = 16 };

union pcc_reg { uint32_t d; uint16_t w; uint8_t b[4]; };              /* los dos anfitriones son little-endian */
struct pcc_seg { union { struct { uint16_t sel, attr; uint32_t base; }; uint64_t cab; }; uint32_t lim, nada; uint64_t nr, nw; };   /* attr: P DPL S tipo, y arriba G D; nr, nw: bytes que se pueden leer y escribir
                                                                       * desde el principio sin mirar mas (SOMA_1208_PC_PROTEGIDO) */
/* SOMA_1212_PC_X87: el coprocesador: los registros por su sitio fisico, top aparte y hay, un bit por cada uno ocupado */
struct pcc_fpu { struct f80 r[8]; uint32_t ip, dp; uint16_t cw, sw, cs, ds, op; uint8_t top, hay; };
#define PCC_TLB 512u
struct pcc_tlb { uint32_t r, w; uintptr_t d; };                       /* r, w: pagina lineal que se puede leer o escribir (~0, ninguna);
                                                                       * d: lo que hay que sumar a la direccion lineal */
struct pcc {
    union pcc_reg r[8];
    struct pcc_seg s[6];
    uint32_t fl;                       /* lo que no es aritmetico: TF IF DF IOPL NT RF VM AC */
    uint32_t rz, rs, rp, aux;          /* banderas aplazadas: ZF = !rz; SF = bit 31 de rs; PF = paridad de rp (8 bits);
                                        * aux: bit 31 CF, bit 30 el acarreo que entro en el bit de signo (OF = 31 ^ 30), bit 3 AF */
    /* la ventana de codigo: fp avanza por la pagina del anfitrion; EIP = fp - fbias */
    uintptr_t fp, fe, fw, fbias;
    uint32_t eip0;                     /* donde empezo la instruccion */
    uint8_t o32, a32, rep;             /* prefijos de la instruccion en curso (rep: 0, F2, F3) */
    int8_t  sov;                       /* segmento puesto con un prefijo, o -1 */
    uint8_t eas;                       /* segmento de la direccion que calculo ea() */
    uint8_t nivel;                     /* PCN_* */
    /* SOMA_1269_MAS_DEPRISA: lo que corta el paso de una instruccion a la siguiente, junto: se mira de una vez (raros) */
    union { struct {
    uint8_t parado;                    /* HLT: hasta la siguiente interrupcion */
    uint8_t sombra;                    /* MOV SS, STI: la siguiente instruccion va antes que cualquier interrupcion */
    uint8_t muerto;                    /* la CPU se ha apagado (falta sobre falta): hay que reiniciar */
    uint8_t pide_salir;                /* la maquina quiere el mando ya */
    volatile uint8_t intr;             /* la linea INTR (la del PIC) */
    }; uint64_t raros; };
    uint8_t excep;                     /* faltas encadenadas al entregar una */
    uint32_t cr0, cr2, cr3, cr4, dr[8]; uint64_t tsc_mas;      /* SOMA_1213_PC_PENTIUM: lo que hay que sumar al contador de ciclos (WRMSR) */
    struct { uint32_t base; uint16_t lim; } gdt, idt;
    struct pcc_seg ldt, tr;            /* SOMA_1208_PC_PROTEGIDO */
    uint8_t cpl, ext, ex_ant;          /* anillo (3 en modo virtual 8086); la falta es de algo de fuera; la falta anterior */
    struct pcc_fpu fpu; uint8_t x87, ferr;   /* x87: lo hay (desde el 386); ferr: error sin atender, para la IRQ 13 (lo quita la maquina) */
    int32_t quedan;                    /* instrucciones que faltan de este tramo */
    uint64_t hechas;                   /* instrucciones desde el arranque (es el reloj de la maquina) */
    uint32_t a20;                      /* mascara de direcciones fisicas */
    uint32_t ex_vec, ex_err;
    uint8_t cbuf[4];                   /* codigo que no esta en memoria directa: de un byte en un byte */
    uint16_t tu[256], tn; uint8_t grande;       /* SOMA_1245_PC_CIRRUS: que huecos de la TLB se han llenado (para vaciar solo esos) y si hay paginas de 4 MB */
    /* SOMA_1278_VENTANAS: los ultimos descriptores cargados sin faltas: que selector y para que (clave), los ocho bytes que tenia y el segmento que sale */
    struct { uint64_t crudo; uint32_t clave; struct pcc_seg s; } dc[64];
    struct pcc_tlb tlb[2][PCC_TLB], *t;  /* la del sistema y la del anillo 3; t, la de ahora */
    soma_salto_t salto;
    void *ctx;
    /* la pagina fisica de 4 KB que contiene fis, para leer (0) o escribir (1); 0 si hay que ir byte a byte (video, vacio, ROM) */
    uint8_t *(*pagina)(void *ctx, uint32_t fis, int escribe);
    uint8_t (*lee)(void *ctx, uint32_t fis);
    void (*esc)(void *ctx, uint32_t fis, uint8_t v);
    /* SOMA_1221_PC_VOODOO: un aparato con registros en memoria, en ancho_n bytes desde ancho_ini (0: no hay): lo de 2 o 4 bytes le llega entero. Lo que no
     * es memoria directa se traduce muchas veces seguidas: mm guarda las ultimas paginas (por anillo y por escritura) */
    uint32_t lin_ini, lin_n;                  /* SOMA_1245_PC_CIRRUS: otra zona cuya traduccion se guarda aunque no sea memoria directa */
    uint32_t ancho_ini, ancho_n; uint32_t (*lee_n)(void *ctx, uint32_t fis, int bytes); void (*esc_n)(void *ctx, uint32_t fis, uint32_t v, int bytes);
    struct { uint32_t pag, fis; } mm[4][8];
    uint32_t (*ent)(void *ctx, uint16_t puerto, int bytes);
    void (*sal)(void *ctx, uint16_t puerto, uint32_t v, int bytes);
    uint64_t (*ciclos)(void *ctx);     /* el contador del Pentium (RDTSC); 0: las instrucciones hechas */
    int (*acepta)(void *ctx);          /* el PIC da el vector (-1: al final no habia) */
    /* 0F 3F n en la ROM de la BIOS (F000): un servicio. 0 hecho; 1 aun no (se repite la instruccion tras la proxima interrupcion);
     * 2 aun no y devuelve el mando ya (falta algo de fuera: un sector) */
    int (*servicio)(void *ctx, uint8_t n);
    void (*suelta)(void *ctx);         /* SOMA_1290_VENTANA_DOS: si no es 0, se llama (una vez) antes de entregar una falta: el servicio que estaba a medias deja las cosas como estaban */
    /* SOMA_1259_WINDOWS_95: para el informe: los ultimos INT de los programas y, si se ha saltado a la tabla de vectores (un puntero vacio), la primera vez, desde donde */
    struct { uint64_t h; uint32_t ip, err, cr2, veces; uint16_t cs; uint8_t n; uint8_t cod[6]; uint16_t dx, ax, p[6], hilo; } uf[24];      /* SOMA_1292_QUE_ESPERA: con la instruccion, DX, AX y la pila */
         /* SOMA_1282_WINDOWS_APM: los ultimos fallos distintos (no los de la maquina virtual), para el informe; SOMA_1285_LAR: con los de pagina del anillo 3 y cuantas veces */
    /* SOMA_1284_VUELTA: a que llamo por ultima vez cada hilo al entrar en el nucleo (los distingue su pila del anillo 0), y las ultimas llamadas distintas */
    struct pcc_llama { uint64_t h; uint32_t sp0, ip, ax, p[12]; uint16_t cs, ss; uint8_t n; } hilo[32], ll[24]; uint32_t lln;
    struct { uint16_t cs, ip, ax; uint8_t n; } ui[64]; uint32_t uin; struct { uint16_t cs, ip, a_cs, a_ip, ax; int16_t n; uint8_t hay; uint32_t uin; } perd;
    uint32_t raton, raton_ex;                             /* SOMA_1272_RATON_DOS: donde esta la INT 33h de la BIOS (0, no se vigila) y donde estaba cuando arranco el programa */
};

void pcc_reinicia(struct pcc *c, int nivel);          /* CS:IP = FFFF:0000 (F000:FFF0 desde el 286) */
/* corre como mucho n instrucciones; las que hizo. Vuelve antes si la CPU se para (HLT), se apaga o alguien pone pide_salir */
int  pcc_corre(struct pcc *c, int n);
void pcc_tlb_vacia(struct pcc *c);                    /* tras cambiar el mapa de memoria o la linea A20 */
uint32_t pcc_eip(const struct pcc *c);
int pcc_vedado(struct pcc *c, uint32_t puerto);       /* SOMA_1289_DISCO_WINDOWS: en modo virtual 8086 y con ese puerto vigilado por el sistema */
void pcc_salta_a(struct pcc *c, uint16_t cs, uint32_t eip);   /* modo real */
uint32_t pcc_flags(const struct pcc *c);
void pcc_flags_pon(struct pcc *c, uint32_t f);
/* memoria por su direccion lineal, para los servicios de la BIOS */
uint8_t  pcc_l8(struct pcc *c, uint32_t lin);
uint16_t pcc_l16(struct pcc *c, uint32_t lin);
void pcc_e8(struct pcc *c, uint32_t lin, uint8_t v);
void pcc_e16(struct pcc *c, uint32_t lin, uint16_t v);
#endif
