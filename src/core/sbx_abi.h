#ifndef SOMA_SBX_ABI_H
#define SOMA_SBX_ABI_H
/* PARCHE 138: ABI de los SERVICIOS AISLADOS (kernel <-> programa de ring 3). La comparten src/arch/x86_64/sandbox.c y los
 * programas de src/user/ que hacen de servicio (imgdec, ...).
 *
 * Un servicio aislado es un proceso de ring 3 que:
 *   - solo puede llamar a SYS_EXIT (cualquier otra syscall lo mata: USER_EXIT_DENIED);
 *   - recibe su entrada en SBX_IN_VA (solo lectura, no ejecutable): cabecera struct sbx_in + datos;
 *   - tiene un monton propio en SBX_HEAP_VA (lectura/escritura, no ejecutable) que se reserva BAJO DEMANDA, pagina a pagina, hasta
 *     sbx_in.heap_bytes; pasar de ahi es un fallo de pagina fuera de region (muere);
 *   - deja su respuesta en SBX_OUT_VA (una pagina): struct sbx_out + hasta SBX_OUT_INLINE bytes; los resultados grandes se dejan en
 *     su monton y se indican con (data_va, data_len): el kernel los VALIDA (dentro del monton, ya reservados) antes de copiarlos.
 * Las tres regiones estan FUERA de USER_WINDOW: aunque una syscall estuviese permitida, ningun puntero a ellas se aceptaria.
 * Nada de lo que escribe el proceso se cree sin validar: magic, tamanos y punteros se comprueban en el kernel. */
#include <stdint.h>

#define SBX_OUT_VA   0x8003000000ULL        /* USER_BASE + 48 MiB: 1 pagina de respuesta */
#define SBX_IN_VA    0x8004000000ULL        /* USER_BASE + 64 MiB: entrada, hasta SBX_IN_MAX */
#define SBX_HEAP_VA  0x8010000000ULL        /* USER_BASE + 256 MiB: monton bajo demanda, hasta SBX_HEAP_MAX */
#define SBX_IN_MAX   (48u * 1024u * 1024u)
#define SBX_HEAP_MAX (192u * 1024u * 1024u)
#define SBX_HEAP_TOPE (384u * 1024u * 1024u)   /* SOMA_1403_NEOGEO_MONTON: hasta aqui, solo quien lo pida al lanzar (sbx_lanza_ex): las consolas */
#define SBX_IN_MAGIC  0x4E495853u           /* "SXIN" */
#define SBX_OUT_MAGIC 0x54554F53u           /* "SOUT" */
#define SBX_OUT_INLINE (4096u - 64u)

struct sbx_in {                             /* al principio de SBX_IN_VA; los datos empiezan en SBX_IN_VA + 64 */
    uint32_t magic;
    uint32_t op;                            /* operacion (la define cada servicio) */
    uint32_t len;                           /* bytes de datos */
    uint32_t heap_bytes;                    /* tamano del monton bajo demanda */
    int32_t  arg[8];                        /* argumentos de la operacion */
    uint8_t  pad[64 - 48];
};
_Static_assert(sizeof(struct sbx_in) == 64, "sbx_in debe ocupar 64 bytes");

struct sbx_out {                            /* al principio de SBX_OUT_VA */
    uint32_t magic;
    int32_t  status;                        /* 0 = OK; <0 error del servicio */
    uint64_t data_va;                       /* resultado grande dentro del monton (0 = ninguno) */
    uint64_t data_len;
    int32_t  val[8];                        /* resultados pequenos */
    uint32_t inline_len;                    /* bytes validos en inline_data */
    uint8_t  pad[64 - 60];
    uint8_t  inline_data[SBX_OUT_INLINE];
};
_Static_assert(sizeof(struct sbx_out) == 4096, "sbx_out debe ocupar una pagina");

/* ---- servicio imgdec: decodificadores de imagen (PNG, GIF, JPEG base/progresivo/CMYK, BMP) ---- */
#define SBX_IMG_DECODE   1                  /* wi_decode:          arg = {} */
#define SBX_IMG_FIT      2                  /* wi_decode_fit:      arg = {maxw, maxh} */
#define SBX_IMG_BMPRAW   3                  /* BMP con su alfa tal cual (image_decode) */
#define SBX_IMG_JPEGRAW  4                  /* PARCHE 139: jpeg_decode del reproductor (MJPEG): arg = {stride, max_alto}; val = {codigo jpeg,
                                               ancho, alto, ncomp, hmax, vmax, restart}; data = stride*alto pixeles 0x00RRGGBB (solo si OK) */

/* ---- PARCHE 139: servicio zdec: inflate (deflate crudo, zlib, gzip) ---- */
#define SBX_ARC_VDEC     5                  /* SOMA_461_FORMATOS: LZMA/LZMA2/bzip2/zstd por trozos (arc_vdec.c): datos = struct arc_vest + historia + entrada;
                                               arg = {historia, entrada, sitio total, fin}; val = {codigo, usados, producidos}; data = estado nuevo + lo producido */
#define SBX_ARC_INFLA    4                  /* SOMA_460_COMPRESOR: deflate por trozos (arc_inflate.c): datos = struct ainf_est + entrada; arg = {sitio en la salida,
                                               fin de la entrada}; val = {codigo, bytes usados, bytes producidos}; data = estado nuevo + salida */
#define SBX_LZMA_DECODE  3                  /* SOMA_453_SRCFS_LZMA: un bloque LZMA de las fuentes: arg = {tamano, props}; val = {tamano o error}; data = lo descomprimido */
#define SBX_ZSTD_DECODE  2                  /* SOMA_438_WIKIPEDIA: zstd (clusters de las ZIM): arg = {max_out}; val = {bytes o error}; data = lo descomprimido */
#define SBX_ZLIB_INFLATE 1                  /* arg = {fmt (0 crudo,1 zlib,2 gzip,3 auto), max_out}; val = {codigo wz_inflate}; data = lo
                                               decodificado (aunque haya error: el PNG y el PDF aprovechan lo parcial) */
/* respuesta: status 0 OK / -1 imagen no valida / -2 sin memoria; val = {w, h, nw, nh, oom}; data = w*h pixeles ARGB */
#define SBX_IMG_ANIM     5                  /* SOMA_180: wi_decode_anim: arg = {max_pixeles}; val = {w, h, nw, nh, oom, fotogramas}; datos = fotogramas*w*h*4;
                                             * inline_data = duracion de cada fotograma (uint16, ms) */
#define SBX_IMG_SVG      6                  /* SOMA_180: wi_decode_svg: arg = {ancho, alto, color}; val y datos como SBX_IMG_FIT */
#define SBX_IMG_MAX_PIXELS (6u * 1024u * 1024u)

/* ---- PARCHE 141: servicio pdfsvc: analizador PDF (pdf.c). Sin estado entre peticiones: cada una trae el PDF entero. ---- */
#define SBX_PDF_OPEN    1     /* -> status 0/-1; val = {paginas}; inline = titulo UTF-8 (o el error si status -1); data = int32 [ancho_pt, alto_pt] x paginas */
#define SBX_PDF_RENDER  2     /* arg = {pagina, escala256} -> data = lista de dibujo serializada (abajo) */
#define SBX_PDF_MAX_PAGES 65536
#define SBX_PDFL_MAGIC 0x4C464450u   /* "PDFL" */
struct sbx_pdf_hdr { uint32_t magic; int32_t w, h, unknown, nops; uint32_t blob_len; };
struct sbx_pdf_op {           /* 52 bytes; los punteros de struct pdf_op pasan a ser (off, n) dentro del blob */
    uint8_t  kind, flags, flip_x, flip_y, font, pad0[3];
    int16_t  size; uint16_t pad1;
    int32_t  x, y, w, h;
    uint32_t color, fill;
    uint32_t off, n;          /* TEXT: bytes; PATH: puntos (pares x,y de int32); IMAGE: off a iw*ih pixeles */
    int32_t  iw, ih;
};
_Static_assert(sizeof(struct sbx_pdf_op) == 52, "sbx_pdf_op debe ocupar 52 bytes");
/* disposicion: hdr | ops[nops] | blob[blob_len]   (off relativos al blob, alineados a 4) */

/* ---- PARCHE 142: servicio netsvc: cliente HTTP (web_net.c) con la capacidad de red. ---- */
#define SBX_NET_FETCH 1
struct sbx_net_req {          /* al principio de los datos; detras: url, metodo, tipo de contenido, cuerpo, accept, anclas y cabeceras (sin NUL) */
    uint32_t url_len, method_len, ctype_len, body_len;
    uint32_t timeout_ms, max_body;
    uint32_t flags;           /* bit 0 want_binary, bit 1 no_redirect, bit 2 via_gateway; SOMA_316_RED_AISLADA: bit 3 direct (TLS
                               * propio aunque haya pasarela), bit 4 la red es real (https directo), bit 5 verificar certificados */
    uint32_t accept_len;      /* SOMA_316_RED_AISLADA: cabecera Accept (<= SBX_NET_ACCEPT_MAX) */
    uint32_t anclas_len;      /* SOMA_316_RED_AISLADA: autoridades del usuario (/etc/tls_confianza.pem, <= SBX_NET_ANCLAS_MAX) */
    uint32_t hdr_len;         /* SOMA_325_LLM_AISLADO: cabeceras propias ("Nombre: valor\r\n...", <= SBX_NET_HDR_MAX), al final */
    uint64_t unix_time;       /* SOMA_316_RED_AISLADA: la hora, para las fechas de los certificados (0 = no se comprueban) */
    uint8_t  semilla[32];     /* SOMA_316_RED_AISLADA: azar del nucleo para TLS (claves efimeras); nueva en cada peticion */
};
#define SBX_NET_F_DIRECT   (1u << 3)
#define SBX_NET_F_REAL     (1u << 4)
#define SBX_NET_F_VERIFICA (1u << 5)
#define SBX_NET_F_STREAM   (1u << 6)   /* SOMA_364_CHAT_VIVO: respuesta en streaming: sin compresion y publicando lo recibido */
/* SOMA_364_CHAT_VIVO: progreso que un servicio publica en out->val mientras trabaja (lo lee sbx_progreso). SEQ impar = a medias */
#define SBX_PROG_SEQ 4
#define SBX_PROG_LEN 5
#define SBX_PROG_VA  6                   /* 6 y 7: direccion (baja, alta) dentro del monton */
#define SBX_NET_ACCEPT_MAX 256u
#define SBX_NET_ANCLAS_MAX (256u * 1024u)
#define SBX_NET_HDR_MAX    4096u
/* respuesta: status 0 = hubo respuesta HTTP (val[0] = codigo, val[1] = redirecciones, val[2] = via_gateway), -1 = error de red;
 * inline = ctype NUL charset NUL final_url NUL err NUL; data = cuerpo */

/* ---- SOMA_311_CORREO_AISLADO: servicio mimesvc: lee el correo (correo_core.c). Sin estado entre peticiones. ---- */
#define SBX_MIME_LEE    1     /* datos = mensaje entero; arg = {cap_texto} -> val = {1 si lo entiende}; data = struct co_mime + texto (texto_n bytes) */
#define SBX_MIME_ADJ    2     /* datos = struct co_adj + mensaje; arg = {cap} -> val = {bytes}; data = el adjunto decodificado (<= cap) */
#define SBX_MIME_FICHA  3     /* datos = cabeceras (arg0 bytes) + principio del cuerpo (arg1 bytes); arg2 = hay cuerpo -> inline = struct co_msg */
#define SBX_MIME_HOJA   5     /* SOMA_358_HOJA: datos = XLSX/ODS/CSV; arg = {tipo HJF_*, 0 adivinar} -> val = {0 bien, <0 error}; data = el libro en "SOMA-HOJA 1"; inline = por que no */
#define SBX_MIME_DOC    6     /* SOMA_368_DOCUMENTOS: datos = DOCX/ODT/MD/TXT; arg = {tipo DCF_*, 0 adivinar} -> val = {0 bien, <0 error}; data = el documento en "SOMA-DOC 1"; inline = por que no */
#define SBX_MIME_PRES   7     /* SOMA_635_PRES_PPTX: datos = .pptx -> val = {0 bien / <0 error, imagenes, avisos}; data = "SOMA-PRES 1" + 0 + por imagen: u32 bytes, ext[8], bytes; inline = por que no */
#define SBX_MIME_VCARD  4     /* SOMA_357_CONTACTOS: datos = .vcf; arg = {max fichas, cap fotos, max por foto} -> val = {fichas (-1 no es vCard), bytes de fotos}; data = struct ct_contacto[n] + fotos */

/* ---- SOMA_312_WEB_AISLADA: servicio leesvc: lee lo que el agente trae de Internet (web_lee.c, busca_web.c) ---- */
#define SBX_LEE_TEXTO   1     /* datos = HTML; arg = {cap, cap_titulo} -> val = {bytes}; data = texto; inline = titulo */
#define SBX_LEE_WIKI    2     /* datos = idioma (16 bytes, con NUL) + JSON de Wikipedia; arg = {cap, max} -> val = {resultados}; data = texto */
#define SBX_LEE_DDG     3     /* datos = HTML de DuckDuckGo ligero; arg = {cap, max} -> val = {resultados}; data = texto */
#define SBX_LEE_YT_BUSCA 4    /* SOMA_315: datos = JSON de la busqueda de YouTube; arg = {cap, max} -> val = {n, estimatedResults}; data = struct yt_item[n] */
#define SBX_LEE_YT_FICHA 5    /* SOMA_315: datos = JSON del reproductor; arg = {cap, dmax, any_host} -> val = {1 si es de YouTube}; data = struct yti_player + descripcion */
#define SBX_LEE_RSS     6     /* SOMA_337_NOTICIAS: datos = fuente por defecto (64 bytes, con NUL) + XML RSS/Atom; arg = {cap, max} -> val = {n}; data = struct nt_item[n] */
#define SBX_LEE_GN_FIRMA 7    /* SOMA_432_NOTICIAS_ENLACE: datos = pagina del articulo de Google Noticias; arg = {cap} -> val = {1 si la trae}; inline = firma NUL hora NUL */
#define SBX_LEE_GN_URL  8     /* SOMA_432_NOTICIAS_ENLACE: datos = respuesta de batchexecute; arg = {cap} -> val = {1 si la trae}; inline = direccion del medio NUL */
#define SBX_LEE_ZIMMD   9     /* SOMA_438_WIKIPEDIA: datos = HTML de un articulo (ZIM); arg = {cap, max_img} -> val = {bytes, nimg}; data = Markdown,
                                 NUL y nimg rutas de imagen de WMD_IMG_RUTA bytes; inline = titulo */
#define SBX_LEE_KIWIX   10    /* SOMA_438_WIKIPEDIA: datos = listado de download.kiwix.org/zim/wikipedia/; arg = {cap} -> val = {n}; data = struct wmd_var[3] */

/* ---- servicio sbxevil (solo pruebas): ataques al propio mecanismo ---- */
#define SBX_EVIL_SYSCALL    1   /* intenta write/open/fb: debe morir DENIED */
#define SBX_EVIL_LOOP       2   /* bucle infinito: plazo */
#define SBX_EVIL_KREAD      3   /* lee memoria del kernel: #PF */
#define SBX_EVIL_WRITE_IN   4   /* escribe en la entrada (solo lectura): #PF */
#define SBX_EVIL_HEAP_PAST  5   /* escribe mas alla del monton: #PF */
#define SBX_EVIL_HEAP_ALL   6   /* toca todo el monton: limite propio -> NOMEM si el sistema va justo, si no OK */
#define SBX_EVIL_BAD_PTR    7   /* responde con data_va fuera del monton */
#define SBX_EVIL_BAD_LEN    8   /* responde con data_len enorme */
#define SBX_EVIL_UNTOUCHED  9   /* responde con datos en paginas del monton nunca tocadas */
#define SBX_EVIL_BAD_MAGIC 10   /* respuesta sin magic */
#define SBX_EVIL_EXEC_HEAP 11   /* salta a codigo escrito en el monton (NX): #PF */
#define SBX_EVIL_ECHO      12   /* devuelve la entrada invertida (prueba de datos) */
#define SBX_EVIL_PLANT     13   /* PARCHE 139: deja un "secreto" por todo lo que usa del monton (1 MiB) */
#define SBX_EVIL_SNOOP     14   /* PARCHE 139: busca restos de la peticion anterior en su monton: val[0] = bytes no nulos encontrados */
#define SBX_EVIL_STATIC    15   /* PARCHE 139: cuenta peticiones atendidas por este proceso (variable global): val[0] */
#define SBX_EVIL_NET_NOCAP 16   /* PARCHE 142: sin capacidad de red intenta abrir un socket: debe morir DENIED */
#define SBX_EVIL_NET_STEAL 17   /* PARCHE 142: arg0 = descriptor de OTRO; prueba send/recv/poll/close en todos: val[0] = respuestas que no fueron EBADF */
#define SBX_EVIL_NET_FLOOD 18   /* PARCHE 142: arg0 = ip, arg1 = puerto; abre 6: val[0] = abiertos, val[1] = codigo del 5o */
#define SBX_EVIL_NET_DNS   19   /* PARCHE 142: nombres maliciosos: val[0] = cuantos NO fueron rechazados con EINVAL */
/* SOMA_867_HILOS_MEMORIA (con hilos de calculo; monton de 32 MiB): */
#define SBX_EVIL_HILOS_MEM 20   /* hasta 3 hilos llenan 4 MiB nuevos cada uno (pila tambien nueva): val[0] = hilos, val[1] = errores, val[2] = suma de estados */
#define SBX_EVIL_HILO_FUERA 21  /* un hilo escribe tras el final del monton: val[0] = estado del hilo (-1014), val[1] = hilos lanzados */
#define SBX_EVIL_DUERME    24   /* SOMA_883: 50 veces sleep(2 ms): val[0] = ms que pasan (SYS_UPTIME_MS, dos llamadas), val[1] = veces */
#define SBX_EVIL_HORA      25   /* SOMA_883: pide la hora (SYS_UPTIME_MS); sin esa capacidad debe morir DENIED */
#define SBX_EVIL_TLB_VIEJA 23   /* SOMA_878: un hilo lee una pagina que el nucleo quita: val[0] = lecturas del marco viejo, val[1] = lecturas de la pagina nueva, val[2] = hilos */
#define SBX_EVIL_XMM_RESTOS 22  /* SOMA_875: un hilo deja un patron en xmm0-15; otro (mismo nucleo) lee los suyos: val[0] = registros con el patron, val[1] = hilos */

#endif
