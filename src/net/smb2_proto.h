/* SOMA_613_SMB: cliente SMB2 (dialectos 2.0.2 y 2.1) con NTLMv2: listar una carpeta compartida, bajar y subir archivos.
 * Puro (sin red ni memoria del sistema): el transporte y la memoria los da quien lo usa. En SOMA corre en el proceso aislado
 * smbsvc (todo lo que llega del servidor se analiza alli); se prueba en el anfitrion contra un servidor SMB de verdad (impacket).
 * Firma los mensajes (HMAC-SHA256) cuando el servidor lo exige y comprueba la firma de sus respuestas. */
#ifndef SOMA_SMB2_PROTO_H
#define SOMA_SMB2_PROTO_H
#include <stdint.h>

struct smb2_io {
    void *ctx;
    int (*tx)(void *ctx, const uint8_t *d, uint32_t n);                 /* 0 = bien */
    int (*rx)(void *ctx, uint8_t *d, uint32_t max, uint32_t ms);       /* bytes (>0), 0 = nada en ms, <0 = cerrada */
    void (*azar)(uint8_t *o, uint32_t n);
    uint64_t (*ahora_ft)(void);                                        /* hora en FILETIME (100 ns desde 1601); 0 si no se sabe */
};
#define SMB2_BUF (70u * 1024u)
struct smb2 {
    struct smb2_io io;
    uint64_t msg_id, sesion; uint32_t arbol;
    uint16_t dialecto; int firmar; uint8_t clave[16];
    uint32_t max_lee, max_escribe;
    char err[120];
    uint8_t b[SMB2_BUF];              /* lo que se manda y lo que llega (de uno en uno) */
    uint32_t bn;
};
struct smb2_ent { char nombre[256]; uint64_t tam; uint32_t atrib; uint64_t mtime_ft; };   /* atrib & 0x10 = carpeta */
struct smb2_fid { uint8_t id[16]; uint64_t tam; };

/* conectar: negociar y autenticarse (usuario vacio = invitado). 0 = bien; si no, el porque en s->err */
int  smb2_sesion(struct smb2 *s, const char *usuario, const char *clave, const char *dominio);
int  smb2_arbol(struct smb2 *s, const char *servidor, const char *recurso);   /* \\servidor\recurso */
/* abrir: carpeta (para listar) o archivo (escribir: 1 = crear o sobrescribir; 2 = abrir para seguir escribiendo, sin vaciarlo). ruta relativa al recurso, con '/' o '\' */
int  smb2_abre(struct smb2 *s, const char *ruta, int carpeta, int escribir, struct smb2_fid *f);
/* la siguiente tanda de entradas de una carpeta abierta: cuantas (0 = no hay mas, <0 error). primera = 1 la primera vez */
int  smb2_lista(struct smb2 *s, const struct smb2_fid *f, int primera, struct smb2_ent *e, int max);
int  smb2_lee(struct smb2 *s, const struct smb2_fid *f, uint64_t off, uint8_t *d, uint32_t n);    /* bytes leidos (0 = fin) o <0 */
int  smb2_escribe(struct smb2 *s, const struct smb2_fid *f, uint64_t off, const uint8_t *d, uint32_t n);   /* bytes o <0 */
int  smb2_cierra(struct smb2 *s, const struct smb2_fid *f);
void smb2_adios(struct smb2 *s);                                     /* soltar el recurso y cerrar la sesion */
/* para las pruebas: la respuesta NTLMv2 (NTProofStr) para estos datos fijos */
void smb2_ntlmv2_hash(const char *usuario, const char *clave, const char *dominio, uint8_t out[16]);
#endif
