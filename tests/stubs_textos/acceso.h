#ifndef STUB_ACCESO_H
#define STUB_ACCESO_H
#include <stdint.h>
enum { ACC_DOCUMENTOS = 0, ACC_IMAGENES = 1, ACC_PROYECTOS = 5, ACC_HOJAS = 9 };   /* SOMA_445_IMAGENES: Imagenes */
int acceso_usuario(void);   /* SOMA_1411: la usa el editor de codigo */
int acceso_carpeta(int tipo, char *out, uint32_t cap);
#endif
