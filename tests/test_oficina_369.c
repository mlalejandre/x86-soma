/* SOMA_369_OFICINA: el procesador de textos y la hoja de calculo al servicio de SOMA.
 *  - las rutas (ar_oficina) y que esas misiones no se contesten directamente sin herramientas (ar_direct_ok)
 *  - las piezas puras de oficina.c (titulo, nombre de archivo, extension, filas de tabla)
 *  - de punta a punta con el modelo simulado: carta -> DOCX guardado y abierto; tabla -> XLSX con formulas que calculan;
 *    corregir el documento abierto (y deshacerlo); resumir sin tocarlo; el contexto que recibe el agente. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "agent_ruta.h"
#include "oficina.h"
#include "doc.h"
#include "hoja.h"
#include "hoja_core.h"
#include "hoja_fmt.h"
#include "rtc.h"

static int fallos = 0, n = 0;
#define CK(c, m) do { ++n; if (!(c)) { ++fallos; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)

/* ---- entorno simulado */
void *kmalloc(size_t k) { return malloc(k ? k : 1); }
void kfree(void *p) { free(p); }
uint64_t web_now_ms(void) { return 0; }
void web_yield(void) { }
int64_t agenda_ahora(void) { return (int64_t)20784 * 1440 + 600; }
#define NF 32
static struct { char nom[200]; char *d; uint32_t n; } F[NF]; static int nf;
static int busca_f(const char *s) { for (int i = 0; i < nf; i++) if (!strcmp(F[i].nom, s)) return i; return -1; }
int vfs_write(const char *name, const char *data, uint32_t len) { int i = busca_f(name); if (i < 0) { if (nf == NF) return -1; i = nf++; snprintf(F[i].nom, sizeof F[i].nom, "%s", name); } else free(F[i].d); F[i].d = malloc(len + 1); memcpy(F[i].d, data, len); F[i].d[len] = 0; F[i].n = len; return (int)len; }
char *vfs_read_alloc(const char *name, uint32_t *len) { int i = busca_f(name); if (i < 0) return 0; char *b = malloc(F[i].n + 1); memcpy(b, F[i].d, F[i].n + 1); *len = F[i].n; return b; }
int vfs_size(const char *name) { int i = busca_f(name); return i < 0 ? -1 : (int)F[i].n; }
struct bigfs; struct bigfs_stat;
struct bigfs *bigfs_sys(int *e) { *e = -1; return 0; }
int bigfs_lookup(struct bigfs *fs, const char *r, uint32_t *ino) { (void)fs; (void)r; (void)ino; return -1; }
int bigfs_stat(struct bigfs *fs, uint32_t ino, struct bigfs_stat *st) { (void)fs; (void)ino; (void)st; return -1; }
int64_t bigfs_read(struct bigfs *fs, uint32_t ino, uint64_t off, void *b, uint32_t k) { (void)fs; (void)ino; (void)off; (void)b; (void)k; return -1; }
int acceso_carpeta(int tipo, char *out, uint32_t cap) { snprintf(out, cap, tipo == 9 ? "/usuario/Documentos/Hojas de calculo" : "/usuario/Documentos"); return 0; }
uint8_t *doc_gui_pdf(const struct dc_doc *d, const char *t, uint32_t *k, int *pags) { (void)d; (void)t; *k = 0; if (pags) *pags = 0; return 0; }
int gui_turn_begin(void) { return 1; }
void gui_turn_end(int t) { (void)t; }
static int g_abre_doc, g_abre_hoja, g_gui = 1;
int gui_is_running(void) { return g_gui; }
void gui_open_documento(const char *r) { (void)r; g_abre_doc++; }
void gui_open_hoja(const char *r) { (void)r; g_abre_hoja++; }
void hora_local(struct rtc_time *t) { memset(t, 0, sizeof *t); t->day = 28; t->month = 11; t->year = 2026; }
char llm_last_error[200];
static const char *g_resp; static char g_sys[4000], g_pr[100000]; static int g_llamadas;
int llm_chat_ex(const char *sys, const char *pr, const void *img, int ni, int mt, char *out, uint32_t cap, uint32_t to)
{ (void)img; (void)ni; (void)mt; (void)to; g_llamadas++; snprintf(g_sys, sizeof g_sys, "%s", sys); snprintf(g_pr, sizeof g_pr, "%s", pr); if (!g_resp) { snprintf(llm_last_error, sizeof llm_last_error, "sin modelo"); return 0; } snprintf(out, cap, "%s", g_resp); return 1; }
void llm_trace_tag(const char *t) { (void)t; }
uint32_t it_sin_razonamiento(char *r) { return (uint32_t)strlen(r); }
/* SOMA_565_IA_SIN_RAZONAR: llm_chat_texto, sobre el llm_chat_ex de arriba */
int llm_chat_texto(const char *sys, const char *pr, int mt, char *out, uint32_t cap, uint32_t to) { int ok = llm_chat_ex(sys, pr, 0, 0, mt, out, cap, to); return ok == 1 && it_sin_razonamiento(out) > 0; }
void hoja_contexto(const char *m, char *d, uint32_t mx, uint32_t *p) { (void)m; (void)d; (void)mx; (void)p; }

int main(void)
{
    /* rutas */
    struct { const char *m; int r; } R[] = {
        { "escribe una carta a la comunidad de vecinos en Word para quejarme del ascensor", AR_OF_TEXTO },
        { "redacta un documento sobre la historia de Cacabelos", AR_OF_TEXTO },
        { "Escr\303\255beme un informe en el procesador de textos sobre ventas", AR_OF_TEXTO },
        { "hazme una carta de presentaci\303\263n en LibreOffice Writer", AR_OF_TEXTO },
        { "hazme una hoja de c\303\241lculo con los gastos del mes", AR_OF_HOJA },
        { "crea un excel con las notas de mis alumnos", AR_OF_HOJA },
        { "hazme un presupuesto de la reforma en una hoja", AR_OF_HOJA },
        { "corrige el documento", AR_OF_EDITA },
        { "traduce mi documento al ingl\303\251s", AR_OF_EDITA },
        { "resume el documento abierto", AR_OF_EDITA },
        { "escribe una carta a mi t\303\255a", 0 },
        { "redacta un documento profesional en pdf", 0 },
        { "\302\277c\303\263mo se hace una hoja de c\303\241lculo?", 0 },
        { "programa una calculadora", 0 },
        { "escribe un correo a Ana en un documento", 0 },
        { "qu\303\251 tiempo hace", 0 },
    };
    for (unsigned i = 0; i < sizeof R / sizeof R[0]; i++) { char m[200]; snprintf(m, sizeof m, "ruta: %s", R[i].m); CK(ar_oficina(R[i].m) == R[i].r, m); }
    CK(!ar_direct_ok("a\303\261ade un p\303\241rrafo al documento sobre el presupuesto"), "lo del documento abierto va con herramientas");
    CK(!ar_direct_ok("cu\303\241nto suma la columna B de la hoja"), "lo de la hoja va con herramientas");
    CK(ar_direct_ok("escribe un poema sobre el mar"), "un poema sigue siendo respuesta directa");
    /* piezas */
    char t[100];
    of_titulo("Aqui\n\n# Carta a la **comunidad**: queja\n\nTexto", t, sizeof t); CK(!strcmp(t, "Carta a la comunidad: queja"), "titulo");
    of_titulo("Sin titulo pero con primera linea.\nY otra", t, sizeof t); CK(!strcmp(t, "Sin titulo pero con primera linea"), "primera linea");
    of_nombre("Carta a la comunidad: queja / ascensor", t, sizeof t); CK(!strcmp(t, "Carta a la comunidad queja ascensor"), "nombre de archivo seguro");
    of_nombre("...", t, sizeof t); CK(!strcmp(t, "Documento"), "nombre vacio");
    CK(!strcmp(of_ext_texto("hazme un documento en LibreOffice"), ".odt") && !strcmp(of_ext_texto("en Word"), ".docx"), "extension del documento");
    CK(!strcmp(of_ext_hoja("en calc"), ".ods") && !strcmp(of_ext_hoja("un excel"), ".xlsx"), "extension de la hoja");
    { char c[OF_COLS][OF_CELDA]; int k = of_fila("| Concepto | **Importe** |", 26, c, OF_COLS); CK(k == 2 && !strcmp(c[0], "Concepto") && !strcmp(c[1], "Importe"), "fila Markdown");
      CK(of_fila("|---|:---:|", 11, c, OF_COLS) == 0, "fila separadora fuera");
      k = of_fila("Luz\t45,30\t=B2*2", 15, c, OF_COLS); CK(k == 3 && !strcmp(c[2], "=B2*2"), "fila con tabuladores");
      CK(of_fila("una frase cualquiera", 20, c, OF_COLS) == 0, "texto suelto no es fila"); }
    CK(of_resumir("resume el documento") && !of_resumir("corrige el documento"), "resumir o cambiar");
    /* carta de punta a punta */
    char out[8000];
    g_resp = "Claro, aqu\303\255 tienes la carta:\n\n```markdown\n# Queja por el ascensor\n\nCacabelos, 28 de noviembre de 2026\n\nEstimada comunidad:\n\nOs escribo porque el **ascensor** lleva [n\303\272mero] d\303\255as parado.\n\n- Primero\n- Segundo\n\nUn saludo,\n\n[Tu nombre]\n```";
    CK(oficina_texto("escribe una carta a la comunidad en Word por el ascensor", out, sizeof out) == 0, "carta hecha");
    CK(strstr(g_pr, "28 de noviembre de 2026") && strstr(g_pr, "ascensor") && strstr(g_sys, "Markdown"), "el modelo recibe la fecha y la peticion");
    CK(strstr(out, "\302\253Queja por el ascensor\302\273") && strstr(out, "/usuario/Documentos/Queja por el ascensor.docx") && strstr(out, "[entre corchetes]"), "lo que se le dice a la persona");
    CK(vfs_size("/usuario/Documentos/Queja por el ascensor.docx") > 800 && g_abre_doc == 1, "DOCX guardado y ventana abierta");
    struct dc_doc *d = doc_doc(doc_actual());
    CK(d && d->p[0].estilo == DCE_T1 && d->p[4].estilo == DCE_VINETA && !doc_cambiado(doc_actual()), "el documento tiene sus estilos");
    CK(oficina_texto("otra vez la carta en Word", out, sizeof out) == 0 && strstr(out, "Queja por el ascensor 2.docx"), "no pisa un archivo que ya existe");
    /* editar el documento abierto */
    g_resp = "# Queja por el ascensor\n\nTexto corregido.";
    CK(oficina_edita("corrige el documento", out, sizeof out) == 0 && strstr(out, "Hecho en"), "corregir");
    d = doc_doc(doc_actual());
    CK(d->np == 2 && !strcmp(d->p[1].t, "Texto corregido.") && doc_cambiado(doc_actual()), "el documento cambia (sin guardar)");
    CK(strstr(g_pr, "El documento:\n# Queja por el ascensor") && strstr(g_sys, "Devuelve SOLO el documento"), "el modelo recibe el documento entero");
    CK(doc_deshace(doc_actual()) && doc_doc(doc_actual())->np > 2, "y se deshace");
    g_resp = "Es una queja por el ascensor parado.\n- pide arreglarlo";
    int np0 = (int)doc_doc(doc_actual())->np;
    CK(oficina_edita("resume el documento", out, sizeof out) == 0 && strstr(out, "Resumen de") && strstr(out, "ascensor parado") && (int)doc_doc(doc_actual())->np == np0, "resumir no cambia el documento");
    g_resp = 0;
    CK(oficina_edita("corrige el documento", out, sizeof out) != 0 && strstr(out, "sin modelo"), "sin modelo: lo dice");
    /* contexto para el agente */
    { static char ctx[20000]; uint32_t p = 0; ctx[0] = 0; oficina_contexto("a\303\261ade un p\303\241rrafo al documento", ctx, sizeof ctx, &p);
      CK(strstr(ctx, "[PROCESADOR DE TEXTOS abierto: /usuario/Documentos/Queja por el ascensor 2.docx") && strstr(ctx, "textos escribe") && strstr(ctx, "1 # Queja por el ascensor"), "contexto del documento");
      p = 0; ctx[0] = 0; oficina_contexto("que tiempo hace", ctx, sizeof ctx, &p); CK(!ctx[0], "sin hablar de documentos, nada"); }
    /* hoja de punta a punta */
    g_resp = "TITULO: Gastos de noviembre\nConcepto\tImporte\tFecha\nLuz\t45,30\t03/11/2026\nAgua\t21,10\t05/11/2026\nTotal\t=SUMA(B2:B3)\t\n";
    CK(oficina_hoja("hazme una hoja de calculo con los gastos del mes", out, sizeof out) == 0, "hoja hecha");
    CK(strstr(out, "\302\253Gastos de noviembre\302\273") && strstr(out, "3 filas de datos y 3 columnas, con 1 f\303\263rmula") && strstr(out, "Hojas de calculo/Gastos de noviembre.xlsx"), "lo que se dice de la hoja");
    CK(vfs_size("/usuario/Documentos/Hojas de calculo/Gastos de noviembre.xlsx") > 1000 && g_abre_hoja == 1, "XLSX guardado y ventana abierta");
    { struct hj_libro *l = hoja_libro(hoja_actual()); char b[64];
      (void)hj_recalcula(l); hj_texto_ver(l, 0, 3, 1, b, sizeof b); CK(!strcmp(b, "66,4") || !strcmp(b, "66,40"), "la formula calcula");
      hj_texto_ver(l, 0, 0, 0, b, sizeof b); CK(!strcmp(b, "Concepto") && hj_estilo_de(l, hj_celda_c(l, 0, 0, 0)->estilo)->negrita, "titulos en negrita");
      CK(!strcmp(l->h[0].nombre, "Gastos de noviembre") && l->h[0].inmov_f == 1, "nombre de la hoja y fila inmovilizada"); }
    g_resp = "| Alumno | Nota |\n|---|---|\n| Ana | 8,5 |\n| Luis | 6 |\n| Media | =PROMEDIO(B2:B3) |";
    CK(oficina_hoja("crea un excel con las notas", out, sizeof out) == 0 && strstr(out, "3 filas de datos y 2 columnas"), "tabla en Markdown tambien vale");
    g_resp = "Lo siento, no puedo.";
    CK(oficina_hoja("hazme una hoja", out, sizeof out) != 0 && strstr(out, "no ha devuelto una tabla"), "sin tabla: lo dice");
    for (int i = 0; i < DOC_ABIERTOS; i++) doc_cierra(i);
    for (int i = 0; i < HOJA_LIBROS; i++) hoja_cierra(i);
    for (int i = 0; i < nf; i++) free(F[i].d);
    printf("%s: %d comprobaciones, %d fallos\n", fallos ? "MAL" : "OK", n, fallos);
    return fallos != 0;
}
