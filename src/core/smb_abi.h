/* SOMA_613_SMB: el proceso aislado smbsvc (src/user/smbsvc.c): una operacion por proceso. Entrada: struct smb_req (+ los datos que
 * se suben). Salida: SMB_LISTA -> texto "D|F<tab>tamano<tab>nombre\n" por entrada; SMB_BAJA -> los bytes (val[0..1] = tamano total
 * del archivo, partes baja y alta); SMB_SUBE -> val[0] = bytes escritos. status < 0: error, el porque en inline_data. */
#ifndef SOMA_SMB_ABI_H
#define SOMA_SMB_ABI_H
#include <stdint.h>
enum { SMB_LISTA = 1, SMB_BAJA = 2, SMB_SUBE = 3 };
#define SMB_TROZO (16u << 20)      /* lo que se baja o se sube en cada proceso */
#define SMB_HEAP  (64u << 20)
struct smb_req {
    uint32_t op, puerto; uint64_t desde; uint32_t cuanto, crear;   /* SUBE: crear = 1 en el primer trozo (sobrescribe) */
    char servidor[128], recurso[80], ruta[400], usuario[64], clave[128], dominio[64];
    uint8_t azar[32];
};
#endif
