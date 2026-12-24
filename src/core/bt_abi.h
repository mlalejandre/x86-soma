/* SOMA_589_BLUETOOTH: la pila Bluetooth va en un proceso de ring 3 (src/user/btsvc.c). El nucleo solo mueve paquetes HCI entre
 * el adaptador USB (src/arch/x86_64/xhci_bt.inc) y el proceso, y le pasa el firmware; todo lo que llega por radio (eventos,
 * anuncios, nombres) se analiza en el proceso. Lo que el proceso devuelve (la lista de dispositivos, el estado) se comprueba y se
 * limpia en el nucleo (src/core/bt.c) antes de ensenarlo.
 *
 * Entrada del proceso (datos de sbx_in): struct bt_req (fw_len y ddc_len a 0: el firmware del Intel lo carga el nucleo antes).
 * Region compartida en BT_SH_VA (lectura y escritura para los dos):
 *   pagina 0        struct bt_ctl: ordenes del nucleo, estado, lista de dispositivos y vinculados (SOMA_590)
 *   BT_RX_OFF       anillo nucleo -> proceso: lo que manda el adaptador
 *   BT_TX_OFF       anillo proceso -> nucleo: lo que hay que mandar al adaptador
 *   BT_IN_OFF       SOMA_590_BLUETOOTH_LE: anillo proceso -> nucleo de pulsaciones y movimientos (struct bt_in_ev)
 * Cada anillo lleva registros [tipo u8][longitud u16 LE][datos]; cabeza y cola en bytes (cuentan siempre hacia arriba; posicion =
 * valor % BT_RING). Solo escribe la cabeza quien produce y la cola quien consume. */
#ifndef SOMA_BT_ABI_H
#define SOMA_BT_ABI_H
#include <stdint.h>

#define BT_SH_VA      0x8020000000ULL
#define BT_MAGIC      0x5342544Du          /* "MTBS" */
#define BT_VERSION    1u
#define BT_RING       (64u * 1024u)
#define BT_RX_OFF     4096u
#define BT_TX_OFF     (BT_RX_OFF + BT_RING)
#define BT_IN_OFF     (BT_TX_OFF + BT_RING)
#define BT_IN_N       256u                 /* eventos en el anillo de entrada */
/* SOMA_608_BLUETOOTH_AUDIO: anillo nucleo -> proceso del sonido que va a los auriculares (PCM de 16 bits estereo a au_frec Hz;
 * au_cab y au_cola en bytes, como los otros). El proceso lo codifica en SBC y lo manda por A2DP. */
#define BT_AU_OFF     (BT_IN_OFF + BT_IN_N * 16u)
#define BT_AU_RING    (64u * 1024u)
/* SOMA_1064_OBS_BLUETOOTH: anillo proceso -> nucleo de anuncios oidos para el Observatorio (ob_cab y ob_cola, en registros) */
#define BT_OB_OFF     (BT_AU_OFF + BT_AU_RING)
#define BT_OB_N       256u
#define BT_SH_PAGES   ((BT_OB_OFF + BT_OB_N * 64u) / 4096u)
#define BT_HEAP       (4u << 20)
#define BT_PKT_MAX    1100u                /* el paquete mas grande que se mueve (ACL de 1021 + cabecera, con margen) */
#define BT_FW_MAX     (2u << 20)

/* tipos de paquete (los de H4) */
#define BT_T_CMD      1                    /* orden HCI: por el extremo de control */
#define BT_T_ACL      2
#define BT_T_EVT      4
#define BT_T_CMD_BULK 0x81                 /* orden HCI por el extremo bulk (Intel en modo cargador: Secure Send) */

/* SOMA_590_BLUETOOTH_LE: un dispositivo vinculado (emparejado): su clave para volver a cifrar al reconectar */
#define BT_MAX_VINC 8
#define BT_DIR_CLASICO 2                   /* SOMA_608_BLUETOOTH_AUDIO: tipo_dir de un clasico (BR/EDR); su clave de enlace va en ltk */
#define BT_HID_AUDIO   4                   /* SOMA_608: hid de unos auriculares o un altavoz (A2DP) */
struct bt_vinc {
    uint8_t  addr[6], tipo_dir;            /* 0 publica, 1 aleatoria, 2 clasico (SOMA_608) */
    uint8_t  hid;                          /* 1 teclado, 2 raton, 3 los dos (lo que se vio al conectar); 4 audio (SOMA_608) */
    uint8_t  ltk[16], rand[8]; uint16_t ediv;
    uint8_t  tam_clave, pad;
    char     nombre[64];
};
struct bt_req { uint32_t fw_len, ddc_len; uint16_t vid, pid; uint32_t flags; uint8_t semilla[32]; uint32_t nvinc; struct bt_vinc vinc[BT_MAX_VINC]; };
/* una pulsacion o un movimiento (16 bytes) */
struct bt_in_ev { uint8_t tipo, disp, botones; int8_t rueda; int16_t dx, dy; uint8_t kb[8]; };   /* tipo 1 teclado (kb = informe boot), 2 raton */

/* SOMA_1064_OBS_BLUETOOTH: un emisor oido (media de sus anuncios del ultimo medio segundo); 64 bytes */
#define BT_OB_BALIZA     1                 /* iBeacon o Eddystone: hecha para ser localizada */
#define BT_OB_LOCALIZA   2                 /* un localizador de objetos (red "Buscar" de Apple) */
#define BT_OB_CONECTABLE 4
struct bt_obs_ev {
    uint8_t  addr[6], aleatoria; int8_t rssi, tx; uint8_t marcas;   /* addr en el orden del aire; tx: 127 = no lo dice */
    uint16_t apar, fab, n;                 /* apariencia (0 = no la dice), empresa (0xFFFF = no la dice), anuncios de esta media */
    char     nombre[40]; uint8_t pad[8];
};
_Static_assert(sizeof(struct bt_obs_ev) == 64, "bt_obs_ev: 64 bytes");
/* SOMA_1068_OBS_METADATOS: en el mismo anillo, y con el mismo tamano, van tambien registros con lo demas que el aparato dice de si mismo
 * (ver obs_meta.h): llevan BT_OB_META en marcas y solo se mandan cuando cambia algo */
#define BT_OB_META       0x80
struct bt_obs_meta {
    uint8_t  addr[6], aleatoria, banderas, cat, marcas;
    uint8_t  s_hay, s_de; int16_t temp_c; uint16_t hum_c, pres_dpa, mv, luz;
    uint8_t  bat, estados, n_serv, baliza;
    uint16_t ritmo_ms; uint32_t fastpair; uint16_t serv[4];
    union { struct { uint8_t uuid[16]; uint16_t mayor, menor; } ib; char url[24]; } u;
};
_Static_assert(sizeof(struct bt_obs_meta) == 64 && __builtin_offsetof(struct bt_obs_meta, marcas) == __builtin_offsetof(struct bt_obs_ev, marcas), "bt_obs_meta: como bt_obs_ev");

enum { BT_E_ARRANCANDO = 0, BT_E_FIRMWARE, BT_E_INICIANDO, BT_E_LISTO, BT_E_BUSCANDO, BT_E_ERROR = -1, BT_E_FIN = -2 };
enum { BT_C_NADA = 0, BT_C_BUSCA, BT_C_PARA, BT_C_FIN, BT_C_EMPAREJA, BT_C_OLVIDA, BT_C_CONECTA, BT_C_OBSERVA, BT_C_PREGUNTA };   /* PREGUNTA (SOMA_1067_OBS_PREGUNTA): a ob_q_addr */   /* EMPAREJA: arg = indice en disp; OLVIDA y CONECTA (SOMA_608): indice en vinc */
/* SOMA_608_BLUETOOTH_AUDIO: estado del audio (a2dp) */
enum { BT_A_NADA = 0, BT_A_CONECTANDO, BT_A_LISTO, BT_A_SONANDO };

#define BT_MAX_DISP 32
struct bt_disp {
    uint8_t  addr[6];
    uint8_t  le;                           /* 0 = BR/EDR (clasico), 1 = LE publica, 2 = LE aleatoria */
    int8_t   rssi;                         /* dBm (127 = no se sabe) */
    uint32_t clase;                        /* BR/EDR: clase del dispositivo; LE: apariencia (0 = no se sabe) */
    char     nombre[64];                   /* UTF-8 tal como llega (el nucleo lo limpia) */
};

struct bt_ctl {
    uint32_t magic, version;
    volatile int32_t  estado;
    volatile uint32_t cmd, seq, hecho, arg;   /* orden del nucleo: seq sube; el proceso responde con hecho = seq */
    volatile uint32_t rx_head, rx_tail, tx_head, tx_tail;
    /* lo que se sabe del adaptador */
    uint8_t  bdaddr[6]; uint8_t hci_ver, lmp_ver; uint16_t fabricante, hci_rev;
    uint8_t  fw_variant, hw_variant; uint16_t fw_build;   /* Intel: lo que dice Read Version al final */
    volatile uint32_t ndisp;               /* dispositivos en la lista (los de la ultima busqueda) */
    struct bt_disp disp[BT_MAX_DISP];
    char err[128];
    char paso[96];                         /* lo que esta haciendo (para el diagnostico) */
    /* SOMA_590_BLUETOOTH_LE */
    volatile uint32_t nvinc, vinc_seq;     /* vinc_seq sube cuando cambia la lista (el nucleo la guarda) */
    struct bt_vinc vinc[BT_MAX_VINC];
    uint8_t  conectado[BT_MAX_VINC];       /* 0 no, 1 conectando/cifrando, 2 listo */
    uint32_t informes[BT_MAX_VINC];
    volatile int32_t resultado;            /* de la ultima orden EMPAREJA u OLVIDA: 0 bien, <0 mal (el porque en err) */
    volatile uint32_t in_head, in_tail;    /* anillo de entrada, en eventos */
    volatile uint32_t clave, clave_seq;    /* SOMA_591: el codigo de 6 cifras que hay que teclear en el dispositivo (clave_seq sube) */
    /* SOMA_608_BLUETOOTH_AUDIO */
    volatile uint32_t au_cab, au_cola;     /* anillo de sonido (BT_AU_OFF): bytes; el nucleo escribe au_cab, el proceso au_cola */
    volatile uint32_t au_frec, au_on;      /* el nucleo: Hz del PCM que manda y si esta sonando algo */
    volatile int32_t  a2dp;                /* el proceso: BT_A_* */
    volatile int32_t  a2dp_vinc;           /* indice en vinc de los auriculares (-1 = ninguno) */
    volatile uint32_t a2dp_frec, a2dp_bitpool, a2dp_mtu;
    volatile uint32_t a2dp_paquetes, a2dp_tramas, a2dp_perdidas;   /* enviados, tramas SBC, PCM que no se pudo mandar (bytes) */
    /* SOMA_1067_OBS_PREGUNTA: preguntar a un aparato LE quien es. El nucleo pone la direccion (orden del aire) y su tipo; el proceso
     * conecta, lee su nombre, fabricante y modelo (lo que cualquiera puede leer sin emparejar), desconecta y deja aqui el resultado:
     * 0 bien, -2 no se pudo conectar, -3 no contesto, -4 es un vinculado, -5 no dijo nada */
    uint8_t  ob_q_addr[6], ob_q_tipo, ob_q_pad; volatile int32_t ob_q_res; char ob_q_nombre[40], ob_q_fab[32], ob_q_modelo[32];
    volatile uint32_t ob_cab, ob_cola, ob_on, ob_anuncios, ob_perdidas;   /* SOMA_1064_OBS_BLUETOOTH: ob_on: 0 no se escucha, 1 si, 2 preguntando ademas los nombres */
};
_Static_assert(sizeof(struct bt_ctl) <= 4096, "bt_ctl debe caber en una pagina (el nucleo la ve entera desde su marco)");
#endif
