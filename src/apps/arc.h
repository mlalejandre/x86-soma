#ifndef SOMA_ARC_H
#define SOMA_ARC_H
/* SOMA_460_COMPRESOR: comprimir y descomprimir en el sistema (archivos de /usuario, de los USB y de RamFS). Lo usan la app
 * Compresor (arc_gui.c), el gestor de archivos y las ordenes comprimir / extraer / comprimido.
 * Lee ZIP (guardado y deflate; ZipCrypto y AES de WinZip), TAR (ustar, GNU, pax), GZ y TAR.GZ; escribe ZIP (con AES-256 si se
 * pone contrasena), TAR, TAR.GZ y GZ. SOMA_588_COMPRESOR_AISLADO: en x86_64 todo lo que analiza un archivo que llega de fuera
 * (reconocerlo, sus cabeceras, descomprimir, descifrar) corre en el proceso aislado arcsvc (arc_motor.c); el nucleo solo le da los
 * bytes y escribe lo que sale donde el decide. Solo se escribe en /usuario y en los USB con exFAT. */
#include <stdint.h>
#include "arc_core.h"

#define ARC_RUTA 1024

struct arc_prog {                    /* progreso de una operacion larga (lo lee otro hilo) */
    volatile uint64_t hecho, total;  /* bytes */
    volatile int cancelar;
    volatile uint32_t ok, mal, saltados;
    char actual[256];                /* lo que se esta haciendo */
    char aviso[320];                 /* el primer problema */
};

struct arc_abierto {
    char ruta[ARC_RUTA];
    int formato;                     /* ARC_* */
    uint64_t tam;
    struct arc_lista l;
};

/* abre y lista. 0 bien, <0 ARC_E_*; err: el porque */
int  arc_abre(const char *ruta, struct arc_abierto *a, struct arc_prog *p, char *err, uint32_t cap);
int  arc_abre_clave(const char *ruta, struct arc_abierto *a, const char *clave, struct arc_prog *p, char *err, uint32_t cap);   /* SOMA_461: 7z con los nombres cifrados */
void arc_cierra(struct arc_abierto *a);

#define ARC_X_RENOMBRA   0           /* si ya existe: "nombre (2).ext" */
#define ARC_X_SOBRESCRIBE 1
#define ARC_X_SALTA      2
/* saca las entradas marcadas en sel (sel[i] != 0; 0 = todas) en la carpeta dest (se crea). quita: prefijo de las rutas de dentro
 * que no se reproduce (la carpeta que se esta viendo en la app), o 0. clave: contrasena o 0. ARC_E_CLAVE: hace falta (otra) */
int  arc_extrae(const struct arc_abierto *a, const uint8_t *sel, const char *quita, const char *dest, const char *clave, int modo,
                struct arc_prog *p, char *err, uint32_t cap);
/* comprime fuentes (archivos o carpetas, rutas enteras) en salida; el formato sale de la extension (.zip .tar .tgz .tar.gz .gz).
 * nivel 0..9; clave: solo ZIP (AES-256). Si salida ya existe: error. */
int  arc_crea(const char *salida, const char *const *fuentes, int nf, int nivel, const char *clave, struct arc_prog *p, char *err, uint32_t cap);
int  arc_crea_con(const char *salida, const char *const *fuentes, const char *const *dentro, int nf, int nivel, const char *clave, struct arc_prog *p, char *err, uint32_t cap);   /* SOMA_854: con el nombre de dentro */

/* utilidades */
int  arc_puede_escribir(const char *ruta);                     /* 1 si la ruta es de /usuario o de un USB exFAT */
int  arc_existe(const char *ruta, int *es_carpeta);
void arc_libre(const char *ruta, char *out, uint32_t cap);     /* ruta, o "ruta (2)"... la primera que no exista (respeta la extension) */
void arc_carpeta_para(const char *archivo, char *out, uint32_t cap);   /* /a/b/fotos.tar.gz -> /a/b/fotos (libre) */
void arc_destino_para(const struct arc_abierto *a, char *out, uint32_t cap);   /* donde extraer si no se dice (un .gz: al lado) */
int  arc_es_comprimido(const char *nombre);                    /* por la extension: lo que sabe abrir el Compresor */
void arc_tam_txt(uint64_t b, char *out, uint32_t cap);         /* "1,5 MB" */

int  arc_cmd_comprimir(const char *args, char *out, uint32_t cap);
int  arc_cmd_extraer(const char *args, char *out, uint32_t cap);
int  arc_cmd_comprimido(const char *args, char *out, uint32_t cap);
#endif
