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
#define PC_N          9

/* Cambio de bufer. Las dos memorias tienen el ancho, el alto y el paso de la pantalla; la primera es la que se esta viendo. */
struct pantalla_cambio {
    const char *nombre;
    int  (*prepara)(uint32_t ancho, uint32_t alto, volatile uint32_t **a, volatile uint32_t **b);   /* 0 = se puede; si no, por que no (negativo) */
    void (*ensena)(int cual);       /* pide ensenar la 0 o la 1 (puede no verse hasta el retrazado siguiente) */
    int  (*listo)(void);            /* 1 = lo ultimo pedido ya se ve: se puede escribir en la otra. 0 = aun no. Sin funcion: siempre */
    void (*deja)(void);             /* vuelve a ensenar la primera */
};
#endif
