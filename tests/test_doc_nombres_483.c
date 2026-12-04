/* SOMA_483_HZ_DATOS: un documento nuevo nunca pisa otro. Antes, dos documentos nuevos se guardaban los dos en
 * /usuario/Documentos/Documento.docx y el segundo borraba el primero sin avisar (visto usando SOMA como una persona normal). */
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
#define CK(c, m) do { ++n; if (!(c)) { ++fallos; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static void escribe(int i, const char *txt) { struct dc_doc *d = doc_doc(i); struct dc_pos p = dc_fin(d); dc_inserta(d, p, txt, (uint32_t)strlen(txt), 0); }
static char m[400];
int main(void)
{
    /* 1. dos documentos nuevos, a la vez: rutas distintas */
    int a = doc_nuevo(0), b = doc_nuevo(0);
    CK(a >= 0 && b >= 0 && strcmp(doc_ruta(a), doc_ruta(b)), "dos documentos nuevos abiertos a la vez no comparten nombre");
    CK(!strcmp(doc_ruta(a), "/usuario/Documentos/Documento.docx") && !strcmp(doc_ruta(b), "/usuario/Documentos/Documento 2.docx"), "Documento y Documento 2");
    /* 2. al guardar por primera vez, el nombre sale de la primera linea */
    escribe(a, "Estimados se\303\261ores:");
    CK(doc_bautiza(a) == 1 && !strcmp(doc_ruta(a), "/usuario/Documentos/Estimados se\303\261ores.docx"), doc_ruta(a));
    CK(doc_guarda(a, 0, m, sizeof m) == 0 && vfs_size("/usuario/Documentos/Estimados se\303\261ores.docx") > 100, m);
    CK(doc_bautiza(a) == 0, "ya tiene nombre: no se renombra otra vez");
    /* 3. otro con la misma primera linea: no pisa el primero */
    escribe(b, "Estimados se\303\261ores:");
    int ta = vfs_size("/usuario/Documentos/Estimados se\303\261ores.docx");
    CK(doc_bautiza(b) == 1 && !strcmp(doc_ruta(b), "/usuario/Documentos/Estimados se\303\261ores 2.docx"), doc_ruta(b));
    CK(doc_guarda(b, 0, m, sizeof m) == 0 && vfs_size("/usuario/Documentos/Estimados se\303\261ores.docx") == ta, "el primero sigue intacto");
    /* 4. un documento nuevo despues de guardar uno llamado Documento.docx */
    int c = doc_nuevo(0); CK(doc_guarda(c, 0, m, sizeof m) == 0, m);              /* vacio: se queda con su nombre */
    int d = doc_nuevo(0);
    CK(strcmp(doc_ruta(c), doc_ruta(d)) != 0 && vfs_size(doc_ruta(d)) < 0, "el nuevo no apunta a un archivo que ya existe");
    /* 5. primera linea larga, con signos prohibidos y una letra de varios bytes en el corte */
    int e = doc_nuevo(0);
    escribe(e, "Informe: ventas/compras del \303\272ltimo trimestre de 2026 para la junta de accionistas");
    CK(doc_bautiza(e) == 1, "bautiza");
    const char *r = doc_ruta(e), *nm = strrchr(r, '/') + 1;
    CK(!strchr(nm, ':') && strchr(nm, '/') == 0 && strlen(nm) <= 54 && strstr(nm, ".docx"), r);
    { int ok = 1; for (const unsigned char *z = (const unsigned char *)nm; *z; ) { int l = *z < 0x80 ? 1 : *z >= 0xF0 ? 4 : *z >= 0xE0 ? 3 : 2; for (int k = 1; k < l; k++) if ((z[k] & 0xC0) != 0x80) ok = 0; z += l; } CK(ok, "UTF-8 entero"); }
    /* 6. abierto con nombre: no se renombra */
    int f = doc_nuevo("carta");
    escribe(f, "Hola"); CK(doc_bautiza(f) == 0 && strstr(doc_ruta(f), "/carta.docx"), "con nombre propio no se toca");
    printf("%s: %d comprobaciones, %d fallos\n", fallos ? "FALLO" : "OK", n, fallos);
    return fallos ? 1 : 0;
}
