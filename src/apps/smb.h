/* SOMA_613_SMB: carpetas compartidas de la red (ver smb.c) */
#ifndef SOMA_SMB_H
#define SOMA_SMB_H
#include <stdint.h>
int smb_cmd(const char *args, char *out, uint32_t cap, int agente);   /* orden "smb" */
#endif
