#ifndef SOMA_PAPELERA_H
#define SOMA_PAPELERA_H
/* SOMA_603_PAPELERA: papelera de Mi unidad (ver papelera.c). Orden: papelera. */
#include <stdint.h>
#define PAP_DIR  "/usuario/Papelera"
#define PAP_RUTA 256
int pap_es(const char *ruta);                              /* esta dentro de la Papelera */
int pap_admite(const char *ruta);                          /* se puede mandar a la Papelera (Mi unidad, fuera de ella) */
int pap_mueve(const char *ruta, char *msg, uint32_t cap);  /* 0 bien */
int pap_recupera(const char *ruta_o_nombre, char *msg, uint32_t cap);   /* vuelve a donde estaba */
int pap_vacia(char *msg, uint32_t cap);                    /* borra todo para siempre; cuantos */
int pap_cuenta(void);
int pap_cmd(const char *args, char *out, uint32_t max);
#endif
