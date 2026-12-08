/* SOMA_610_REGISTRO: el registro del sistema, persistente. Lo que escribe el nucleo (dmesg) se guarda en /etc/registro.log cada
 * minuto si ha cambiado y al apagar o reiniciar; al arrancar, el del arranque anterior pasa a /etc/registro.anterior.log. Si aquel
 * arranque no se cerro bien (no dejo la marca de apagado: un fallo del nucleo, un corte de luz o se colgo), se avisa. Se lee con la orden `registro` y en el Monitor del sistema. */
#ifndef SOMA_REGISTRO_H
#define SOMA_REGISTRO_H
#include <stdint.h>

#define REGISTRO_ACTUAL   "/etc/registro.log"
#define REGISTRO_ANTERIOR "/etc/registro.anterior.log"
enum { REG_INFO = 0, REG_AVISO = 1, REG_ERROR = 2 };

void     registro_inicia(void);                     /* al arrancar, con el VFS listo */
void     registro_guarda(void);                     /* apagar, reiniciar */
int      registro_nivel(const char *l, uint32_t n); /* REG_* de una linea */
int      registro_fallo_anterior(void);             /* 1 si el arranque anterior no se cerro bien */
/* el texto del arranque actual (anterior = 0) o del anterior, en memoria nueva (kfree); 0 si no hay */
char    *registro_texto(int anterior, uint32_t *n);
int      registro_cmd(const char *args, char *out, uint32_t cap);   /* orden "registro" */
#endif
