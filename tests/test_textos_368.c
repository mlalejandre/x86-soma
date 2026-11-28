/* SOMA_368_DOCUMENTOS: la orden `textos` (doc.c) en el host: crear, escribir en Markdown, estilos, insertar, cambiar, borrar,
 * buscar, reemplazar, deshacer, guardar en todos los formatos y volver a abrir; rutas que no se aceptan. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doc.h"
#include "fs.h"
#include "mem.h"
#include "bigfs.h"
#include "bigfs_glue.h"
#include "acceso.h"

void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
uint64_t web_now_ms(void) { return 0; }
void web_yield(void) { }
/* sistema de archivos en memoria */
#define NF 32
static struct { char nom[200]; char *d; uint32_t n; } F[NF]; static int nf;
static int busca(const char *n) { for (int i = 0; i < nf; i++) if (!strcmp(F[i].nom, n)) return i; return -1; }
int vfs_write(const char *name, const char *data, uint32_t len) { if (!strncmp(name, "/etc/", 5)) return -1; int i = busca(name); if (i < 0) { if (nf == NF) return -1; i = nf++; snprintf(F[i].nom, sizeof F[i].nom, "%s", name); } else free(F[i].d); F[i].d = malloc(len + 1); memcpy(F[i].d, data, len); F[i].d[len] = 0; F[i].n = len; return (int)len; }
char *vfs_read_alloc(const char *name, uint32_t *len) { int i = busca(name); if (i < 0) return 0; char *b = malloc(F[i].n + 1); memcpy(b, F[i].d, F[i].n + 1); *len = F[i].n; return b; }
int vfs_size(const char *name) { int i = busca(name); return i < 0 ? -1 : (int)F[i].n; }
struct bigfs *bigfs_sys(int *e) { *e = -1; return 0; }
int bigfs_lookup(struct bigfs *fs, const char *r, uint32_t *ino) { (void)fs; (void)r; (void)ino; return -1; }
int bigfs_stat(struct bigfs *fs, uint32_t ino, struct bigfs_stat *st) { (void)fs; (void)ino; (void)st; return -1; }
int64_t bigfs_read(struct bigfs *fs, uint32_t ino, uint64_t off, void *b, uint32_t n) { (void)fs; (void)ino; (void)off; (void)b; (void)n; return -1; }
int acceso_carpeta(int tipo, char *out, uint32_t cap) { (void)tipo; snprintf(out, cap, "/usuario/Documentos"); return 0; }
uint8_t *doc_gui_pdf(const struct dc_doc *d, const char *t, uint32_t *n, int *pags) { (void)t; char *b = malloc(32); memcpy(b, "%PDF-1.4 falso", 15); *n = 14; if (pags) *pags = (int)(d->np / 10 + 1); return (uint8_t *)b; }

static int fallos = 0, n = 0;
#define CK(c, m) do { ++n; if (!(c)) { ++fallos; printf("FALLO %d: %s\n   salida: %s\n", __LINE__, m, o); } } while (0)
static char o[1 << 16];
static const char *T(const char *a) { doc_cmd(a, o, sizeof o); return o; }

int main(void)
{
    T(""); CK(strstr(o, "No hay ning"), "sin documentos");
    T("ver"); CK(strstr(o, "No hay ning"), "ver sin documento");
    T("escribe # Carta de prueba\\nQuerida **Ana**: te escribo desde *SOMA*.\\n- uno\\n- dos");
    CK(strstr(o, "Documento nuevo: /usuario/Documentos/Documento.docx") && strstr(o, "A\303\261adidos 4 p\303\241rrafos"), "escribe sin documento: crea uno");
    struct dc_doc *d = doc_doc(doc_actual());
    CK(d && d->np == 4 && d->p[0].estilo == DCE_T1 && d->p[2].estilo == DCE_VINETA && !strcmp(d->p[1].t, "Querida Ana: te escribo desde SOMA."), "el Markdown entra con estilos");
    CK(d->p[1].f[8] == DCF_B && d->p[1].f[30] == DCF_I, "negrita y cursiva");
    T("ver"); CK(strstr(o, "1 # Carta de prueba") && strstr(o, "2 Querida **Ana**") && strstr(o, "3 - uno"), "ver en Markdown numerado");
    T("estilo 3-4 numerada"); CK(d->p[2].estilo == DCE_NUMERADA && d->p[3].estilo == DCE_NUMERADA, "estilo a un tramo");
    T("alinea 1 centro"); CK(d->p[0].alin == DCA_CENTRO, "alinear");
    T("ver 1"); CK(strstr(o, "1 [centro] # Carta"), "ver dice la alineacion");
    T("inserta 2 Hola, esto va antes."); CK(d->np == 5 && !strcmp(d->p[1].t, "Hola, esto va antes.") && d->p[1].estilo == DCE_NORMAL && d->p[0].estilo == DCE_T1, "insertar delante");
    T("inserta 6 Al final."); CK(d->np == 6 && !strcmp(d->p[5].t, "Al final."), "insertar al final");
    T("cambia 2 ## Saludo"); CK(d->np == 6 && d->p[1].estilo == DCE_T2 && !strcmp(d->p[1].t, "Saludo"), "cambiar un parrafo");
    T("borra 6"); CK(d->np == 5 && !strcmp(d->p[4].t, "dos"), "borrar el ultimo");
    T("borra 9"); CK(strstr(o, "Uso:"), "borrar fuera de rango");
    T("buscar ana"); CK(strstr(o, "p\303\241rrafo 3") && strstr(o, "Ana"), "buscar sin mayusculas");
    T("reemplazar Ana por Beatriz"); CK(strstr(o, "Cambiados 1 sitio") && strstr(d->p[2].t, "Beatriz"), "reemplazar");
    T("cuenta"); CK(strstr(o, " palabras, ") && strstr(o, "5 p\303\241rrafos"), "contar");
    T("deshacer"); CK(strstr(d->p[2].t, "Ana") && !strstr(d->p[2].t, "Beatriz"), "deshacer");
    d = doc_doc(doc_actual());
    T("rehacer"); d = doc_doc(doc_actual()); CK(strstr(d->p[2].t, "Beatriz"), "rehacer");
    /* guardar y abrir */
    T("guardar"); CK(strstr(o, "Guardado en /usuario/Documentos/Documento.docx") && vfs_size("/usuario/Documentos/Documento.docx") > 500, "guardar DOCX");
    CK(!doc_cambiado(doc_actual()), "guardado: sin cambios");
    T("guardar carta.odt"); CK(strstr(o, "/usuario/Documentos/carta.odt") && vfs_size("/usuario/Documentos/carta.odt") > 500, "guardar ODT con ruta corta");
    T("guardar /tmp/carta.md"); CK(vfs_size("/tmp/carta.md") > 10, "Markdown");
    T("guardar /tmp/carta.txt"); CK(vfs_size("/tmp/carta.txt") > 10, "texto");
    T("guardar /tmp/carta.pdf"); CK(strstr(o, "PDF exportado a /tmp/carta.pdf"), "PDF");
    CK(!strcmp(doc_ruta(doc_actual()), "/tmp/carta.txt"), "el PDF no cambia la ruta del documento");
    T("guardar /etc/claves.docx"); CK(strstr(o, "Solo se guarda"), "no se escribe fuera de las carpetas de la persona");
    T("guardar /tmp/x.conf"); CK(strstr(o, "Pon la extensi"), "solo extensiones de documento");
    T("guardar /tmp/../etc/x.docx"); CK(strstr(o, "Solo se guarda"), "sin /..");
    T("cerrar"); CK(strstr(o, "Cerrado /tmp/carta.txt") && doc_actual() < 0, "cerrar");
    T("abrir carta.odt"); CK(strstr(o, "Abierto /usuario/Documentos/carta.odt: 5 p\303\241rrafos"), "abrir el ODT");
    d = doc_doc(doc_actual());
    CK(d && d->p[0].estilo == DCE_T1 && d->p[0].alin == DCA_CENTRO && d->p[1].estilo == DCE_T2 && d->p[3].estilo == DCE_NUMERADA && strstr(d->p[2].t, "Beatriz") && d->p[2].f[8] == DCF_B, "el ODT vuelve igual");
    T("abrir /usuario/Documentos/Documento.docx"); CK(strstr(o, "Abierto") && doc_actual() == 1, "abrir el DOCX (segundo documento)");
    T(""); CK(strstr(o, "  1. /usuario/Documentos/carta.odt") && strstr(o, "* 2. /usuario/Documentos/Documento.docx"), "lista de abiertos");
    T("doc 1"); CK(doc_actual() == 0, "cambiar de documento");
    T("abrir /etc/passwd"); CK(strstr(o, "Solo abro documentos"), "no abre lo que no es un documento");
    T("abrir /tmp/noesta.docx"); CK(strstr(o, "No encuentro"), "no existe");
    vfs_write("/tmp/falso.docx", "hola", 4);
    T("abrir /tmp/falso.docx"); CK(strstr(o, "no es un DOCX/ODT de verdad"), "un .docx que no es ZIP");
    T("abrir /tmp/carta.md"); CK(strstr(o, "Abierto"), "abrir Markdown");
    T("nuevo informe"); CK(strstr(o, "/usuario/Documentos/informe.docx"), "nuevo con nombre");
    T("escribe Primera linea"); d = doc_doc(doc_actual()); CK(d->np == 1 && !strcmp(d->p[0].t, "Primera linea"), "escribir en un documento vacio no deja un parrafo vacio delante");
    T("estilo 1 rarisimo"); CK(strstr(o, "Uso:"), "estilo desconocido");
    T("ayuda"); CK(strstr(o, "textos escribe"), "ayuda");
    T("loquesea"); CK(strstr(o, "No lo he entendido"), "orden desconocida");
    for (int i = 0; i < DOC_ABIERTOS; i++) doc_cierra(i);
    for (int i = 0; i < nf; i++) free(F[i].d);
    printf("%s: %d comprobaciones, %d fallos\n", fallos ? "MAL" : "OK", n, fallos);
    return fallos != 0;
}
