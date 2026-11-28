#ifndef STUB_ACCESO_H
#define STUB_ACCESO_H
#include <stdint.h>
enum { ACC_DOCUMENTOS = 0, ACC_HOJAS = 9 };
int acceso_carpeta(int tipo, char *out, uint32_t cap);
#endif
