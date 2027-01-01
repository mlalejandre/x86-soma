/* SOMA_1602_CAMBIO_BUFER: lo que un controlador de pantalla puede ofrecer a fb.c ademas de una memoria en la que copiar.
 *
 * SOMA compone por CPU en su bufer de dibujo y fb.c copia lo que cambia a la memoria de la pantalla: eso lo tienen todos los equipos y
 * no cambia. Un controlador (la tarjeta de QEMU hoy; la grafica Intel despues: docs/GRAFICA_PLAN.md) puede ANADIR capacidades, cada una
 * como un grupo de funciones que fb.c usa si estan y, si no, sigue como siempre. Asi fb.c no sabe de marcas, y lo que lo compila sin
 * pantalla (el proceso del navegador, las pruebas del anfitrion) no nota nada.
 *
 * La primera capacidad es el cambio de bufer: dos memorias iguales y la orden de ensenar una u otra. Las demas del plan (puntero,
 * aviso de retrazado, planos, escala de salida, ahorro, componer) tienen ya su nombre aqui para que `pantalla controlador` diga lo que
 * hay y lo que falta; sus funciones llegaran con el parche que las use. */
#ifndef SOMA_PANTALLA_CTL_H
#define SOMA_PANTALLA_CTL_H
#include <stdint.h>

#define PC_VOLCAR     (1u << 0)     /* copiar zonas por CPU a una memoria lineal: la unica obligatoria */
#define PC_RETRAZADO  (1u << 1)     /* esperar a que el barrido salga de unas lineas (885: fb_barrido_espera) */
#define PC_CAMBIO     (1u << 2)     /* cambio de bufer */
#define PC_PUNTERO    (1u << 3)     /* puntero por hardware */
#define PC_AVISO      (1u << 4)     /* interrupcion de retrazado */
#define PC_PLANOS     (1u << 5)     /* planos con escala */
#define PC_ESCALA     (1u << 6)     /* escala de salida */
#define PC_AHORRO     (1u << 7)     /* ahorro con la pantalla quieta */
#define PC_COMPONER   (1u << 8)     /* componer superficies (motor 3D) */
#define PC_ENVIO      (1u << 9)     /* la memoria la pone el controlador y hay que enviarle lo que cambia (virtio-gpu) */
#define PC_N          10

/* Cambio de bufer. Las dos memorias tienen el ancho, el alto y el paso de la pantalla; la primera es la que se esta viendo. */
struct pantalla_cambio {
    const char *nombre;
    int  (*prepara)(uint32_t ancho, uint32_t alto, volatile uint32_t **a, volatile uint32_t **b);   /* 0 = se puede; si no, por que no (negativo) */
    void (*ensena)(int cual);       /* pide ensenar la 0 o la 1 (puede no verse hasta el retrazado siguiente) */
    int  (*listo)(void);            /* 1 = lo ultimo pedido ya se ve: se puede escribir en la otra. 0 = aun no. Sin funcion: siempre */
    void (*deja)(void);             /* vuelve a ensenar la primera */
    /* SOMA_1614_INTEL_CAMBIO: opcionales, para las graficas que cambian en el retrazado. Con `tercera` y `visible` se usan tres memorias y
     * no se espera nunca: siempre hay una que ni se ve ni esta pedida */
    volatile uint32_t *(*tercera)(void);   /* tras prepara: la tercera memoria, o 0 */
    int  (*visible)(void);          /* cual ensena el panel ahora mismo (-1 = no se sabe) */
    int  (*prueba)(void);           /* tras prepara, con la misma imagen en todas: las ensena una a una y comprueba que el panel obedece. 0 = bien */
};

/* SOMA_1603_VIRTIO_GPU: salida propia. El controlador pone el modo y la memoria de la pantalla (no la del firmware ni la de la tarjeta
 * Bochs) y, como esa memoria no es la que se ve, hay que decirle que zonas han cambiado despues de copiarlas. */
struct pc_zona { int32_t x0, y0, x1, y1; };
struct pantalla_salida {
    const char *nombre;
    int  (*modo)(uint32_t ancho, uint32_t alto, volatile uint32_t **mem, uint32_t *paso);   /* 0 = puesto; la memoria es de ancho x alto a 32 bits */
    void (*envia)(const struct pc_zona *z, int n);   /* esas zonas de la memoria ya estan al dia: que se vean. n = 0: toda la pantalla */
};

/* SOMA_1604_PUNTERO: puntero por hardware. El controlador pinta el puntero por su cuenta, encima de la imagen: moverlo no toca la
 * memoria de la pantalla ni espera al escritorio. La forma es la de SOMA (0xAARRGGBB, alfa sin premultiplicar) y (x, y) la esquina de
 * arriba a la izquierda de la forma, en puntos de pantalla. Si alguna de las dos dice que no puede (forma grande, sitio que no admite),
 * fb.c pinta ese cuadro el puntero como siempre. */
struct pantalla_puntero {
    const char *nombre;
    int (*forma)(const uint32_t *argb, int32_t ancho, int32_t alto, int32_t punta_x, int32_t punta_y);   /* 0 = puesta */
    int (*mueve)(int32_t x, int32_t y, int visible);                                                       /* 0 = hecho */
};

/* SOMA_1617_INTEL_PLANO: un plano que el controlador ensena encima de la pantalla y debajo del puntero, estirado por la grafica. Para el
 * video y los juegos a pantalla completa: se copia la imagen pequena y la estira ella. px: w x h puntos de 32 bits, paso en puntos. Lo de
 * debajo no cambia: al quitarlo se vuelve a ver. Si dice que no puede, lo pinta SOMA como siempre. */
struct pantalla_plano {
    const char *nombre;
    int  (*imagen)(const uint32_t *px, int32_t w, int32_t h, int32_t paso, int32_t x, int32_t y, int32_t dw, int32_t dh);   /* 0 = pedida (se ve en el retrazado) */
    void (*quita)(void);
    /* SOMA_1624_FILTRO_GRAFICA: la imagen pequena, con un modo de imagen de Consolas (EF_* de emu_filtro.h) hecho por la grafica al tamano en que
     * se ve. 0 = pedida; otra cosa = no puede: la hace SOMA. Sin funcion: nunca */
    int  (*filtro)(int modo, const uint32_t *px, int32_t w, int32_t h, int32_t paso, int32_t x, int32_t y, int32_t dw, int32_t dh);
    /* SOMA_1625_VIDEO_GRAFICA: un fotograma de video en YUV 4:2:0 (la Y, la U y la V seguidas, sin relleno): los colores los pone la grafica */
    int  (*video)(const uint8_t *yuv, int32_t w, int32_t h, int32_t x, int32_t y, int32_t dw, int32_t dh);
};
#endif
