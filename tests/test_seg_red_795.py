#!/usr/bin/env python3
# SOMA_795_SEGURIDAD_RED: las comprobaciones del parche siguen en el codigo. No sustituyen a las pruebas de verdad (compilar, QEMU,
# un MITM de prueba), pero impiden que un refactor futuro quite una condicion de seguridad sin que nadie se entere.
import os, sys
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
lee = lambda p: open(os.path.join(R, p), encoding="utf-8", errors="replace").read()
FALLOS = 0; N = 0
def ck(c, m):
    global FALLOS, N
    N += 1
    if not c:
        FALLOS += 1; print("  FALLO: " + m)

# 1. Una respuesta HTTP con Content-Length o chunked solo vale si llego entera (corte de red si no).
wn = lee("src/apps/web_net.c")
ck("if (rc == 0 && !g_corte && hl > 0 && !fin_ok && (clen >= 0 || chunked)) g_corte = WN_CORTE_RED;" in wn,
   "web_net.c: no se marca el corte cuando la respuesta queda a medias")

# 2. La copia de los campos de la respuesta de netsvc se acota con lo que queda por delante.
sbx = lee("src/apps/web_net_sbx.c")
for campo, i in (("ctype", 0), ("charset", 1), ("final_url", 2), ("err", 3)):
    ck("cpy(rs->%s, sizeof rs->%s, fld[%d], avail - (uint32_t)(fld[%d] - s));" % (campo, campo, i, i) in sbx,
       "web_net_sbx.c: la copia de '%s' no se acota al bufer del servicio" % campo)

# 3. El panel escapa el HTML y la pizarra solo se sirve donde ya se servia /api/blackboard.
http = lee("src/net/httpd.c")
ck("static void put_html(" in http, "httpd.c: falta el escape de HTML del panel")
ck("put_html(resp_body, max_len, body_pos, bb_txt);" in http, "httpd.c: la pizarra se escribe sin escapar")
ck('int r = httpd_default_mode() ? vfs_read("/agent/blackboard.txt"' in http,
   "httpd.c: la pizarra se sirve fuera de la maquina virtual")

# 4. Un archivo con el CRC malo no se carga (no vale solo avisar).
fs = lee("src/fs/fs.c")
ck("no coincide con su CRC (dato danado): no se carga" in fs and "drop_data(i);" in fs,
   "fs.c: un archivo con CRC malo se sigue cargando")

# 5. x509: keyCertSign, pathLenConstraint, serverAuth y fallo cerrado sin hora.
x = lee("src/core/x509.c")
xh = lee("src/core/x509.h")
ck("OID_KEYUSAGE" in x and "key_cert_sign" in x, "x509.c: no se mira keyUsage/keyCertSign")
ck("has_pathlen" in x and "pathlen" in x, "x509.c: no se mira pathLenConstraint")
ck("OID_EKU" in x and "eku_server" in x, "x509.c: no se mira extendedKeyUsage (serverAuth)")
ck("if (!now) return X509_E_NOHORA;" in x, "x509.c: sin fecha del equipo no se falla cerrado")
ck("X509_E_NOHORA" in xh and "X509_E_EKU" in xh, "x509.h: faltan los errores nuevos")

# 6. DHCP: las opciones se acotan y el fin de opciones va en el ultimo byte.
d = lee("src/net/dhcp_proto.c")
ck("DHCP_END" in d and "o[DHCP_END] = 255;" in d, "dhcp_proto.c: el fin de opciones puede salirse del mensaje")
ck("p + 6 <= DHCP_END" in d and "p + 2 + n <= DHCP_END" in d, "dhcp_proto.c: las opciones no comprueban el hueco")

print("test_seg_red_795: %d comprobaciones, %d fallos" % (N, FALLOS))
sys.exit(1 if FALLOS else 0)
