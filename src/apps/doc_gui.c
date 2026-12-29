/* SOMA_368_DOCUMENTOS: ver doc_gui.h. Las zonas pulsables se anotan al pintar (g_hit) y el clic las lee (la ultima gana).
 * Maquetacion: cada parrafo se parte en lineas con su fuente (la del estilo, con negrita/cursiva por caracter) y las lineas se
 * reparten en paginas (SOMA_440_PAGINA: del tamano y con los margenes del documento, con su encabezado y su pie). Los cortes de
 * cada parrafo se guardan con un resumen de su contenido: al escribir solo se rehace el parrafo tocado. El PDF se pinta con la
 * misma maquetacion a 192 ppp. */
#include <stdint.h>
#include <stddef.h>
#include "doc_gui.h"
#include "rueda.h"   /* SOMA_1304_RUEDA */
#include "doc.h"
#include "doc_core.h"
#include "doc_ia.h"
#include "fb.h"
#include "web_font.h"
#include "gui_font.h"
#include "textfield.h"
#include "clipboard.h"
#include "mem.h"
#include "idt.h"
#include "fs.h"
#include "medios.h"
#include "pdfw.h"
#include "web_img.h"                                                /* SOMA_445_IMAGENES: los decodificadores (aislados en x86_64) */
#include "acceso.h"
#ifdef WEB_HOST_TEST
#include "rtc.h"
#else
#include "hora.h"                                                   /* SOMA_934_COMENTARIOS: la fecha de cada uno */
#endif
#include "ortografia_sis.h"                                        /* SOMA_454_ORTOGRAFIA */
#include "layout.h"                                                 /* SOMA_457_MAQUETA: el Maquetador, dentro */
#include "imprime.h"                                                /* SOMA_600_IMPRESION */
#include "selector.h"                                               /* SOMA_926_SELECTOR: abrir, guardar e insertar imagen */
#include "doc_fmt.h"                                                /* SOMA_926: dc_formato_nombre (las extensiones que se guardan) */
#pragma weak imp_elegida   /* SOMA_602: debiles: las pruebas de anfitrion del procesador enlazan sin el modulo de impresion */
#pragma weak imp_busca
#pragma weak imp_imprime_pdf

extern int keyboard_ctrl_held(void);
extern int keyboard_shift_held(void);

#define K_WIN   0x000C111Bu
#define K_BAR   0x00131A27u
#define K_LINE  0x00212B3Bu
#define K_TXT   0x00E5EAF2u
#define K_DIM   0x008592A8u
#define K_FAINT 0x00566379u
#define K_ACC   0x003B82F6u          /* el color del icono */
#define K_ACC2  0x0038BDF8u
#define K_RED   0x00EF4444u
#define K_DESK  0x001B2230u          /* alrededor de las paginas */
#define P_TXT   0x00161616u
#define P_SEL   0x00B4D5FEu
#define P_DIM   0x00666C75u

#define TB_H  46
#define ST_H  24
#define BAR_H 48
#define GAP   22
#define PANEL_W 390
/* SOMA_440_PAGINA: la pagina sale del documento (a 100 %: 96 ppp, 15 twips por punto de pantalla); ver struct geo */

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cat(char *d, const char *s, int max) { int i = (int)sl(d), j = 0; while (s && s[j] && i + 1 < max) d[i++] = s[j++]; if (max > 0) d[i] = 0; }
static void cpy(char *d, const char *s, int max) { if (max <= 0) return; d[0] = 0; cat(d, s, max); }
static void num(char *d, int max, int64_t v) { char t[24]; int n = 0; uint64_t u = v < 0 ? (uint64_t)(-v) : (uint64_t)v; if (v < 0) cat(d, "-", max); do { t[n++] = (char)('0' + u % 10); u /= 10; } while (u && n < 22); char r[24]; for (int i = 0; i < n; i++) r[i] = t[n - 1 - i]; r[n] = 0; cat(d, r, max); }
static char baja(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
static int termina(const char *s, const char *suf) { int a = (int)sl(s), b = (int)sl(suf); if (b > a) return 0; for (int i = 0; i < b; ++i) if (baja(s[a - b + i]) != suf[i]) return 0; return 1; }
static int g_wf = -1;
static int has_wf(void) { if (g_wf < 0) g_wf = wf_init() ? 1 : 0; return g_wf; }
static int tw(const char *s, int px, int fl) { int n = (int)sl(s); return has_wf() ? wf_width(s, (uint32_t)n, px, fl) : n * 8; }
static void tx(int x, int top, int h, const char *s, int px, uint32_t col, int fl)
{
    int n = (int)sl(s); if (!n) return;
    if (has_wf()) { int p = wf_ui_px(px); wf_draw(x, top + (h + (p * 72) / 100) / 2, s, (uint32_t)n, px, col, fl, 255); return; }
    font_draw_string((uint32_t)(x < 0 ? 0 : x), (uint32_t)(top + (h - 10) / 2 < 0 ? 0 : top + (h - 10) / 2), s, col, 1);
}
static void txc(int x, int y, int w, int h, const char *s, int px, uint32_t col, int fl) { if (w <= 0 || h <= 0) return; fb_set_clip(x, y, w, h); tx(x, y, h, s, px, col, fl); fb_reset_clip(); }
static void rect(int x, int y, int w, int h, uint32_t c) { if (w > 0 && h > 0) { if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; } if (w > 0 && h > 0) fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, c); } }

/* ---------------------------------------------------------------- zonas pulsables */
enum { H_NADA, H_BOTON, H_MENU_IT, H_PAG, H_BARRA, H_BARRA2, H_BARRA_OK, H_BARRA_ALT, H_SUG, H_CHIP, H_IA_BTN, H_IA_TXT, H_VBAR,
       H_REGLA, H_REGLA_M, H_REGLA_TIPO,                                /* SOMA_439_PARRAFO: la regla */
       H_ZONA_BTN,                                                      /* SOMA_440_PAGINA: los botones de la pestana del encabezado o pie */
       H_TB_COL,                                                        /* SOMA_444_TABLAS: el borde derecho de una columna (se arrastra) */
       H_IMG_ASA,                                                       /* SOMA_445_IMAGENES: la esquina de la imagen elegida (se arrastra) */
       H_NOTA,                                                          /* SOMA_459_NOTAS: una nota en el pie de su pagina */
       H_COM, H_COM_BTN };                                              /* SOMA_934_COMENTARIOS: un globo y sus botones */
struct hit { int x, y, w, h, tipo, val; };
#define MAXH 900                                                  /* SOMA_444_TABLAS: 300 + los bordes de las columnas */
static struct hit g_hit[MAXH]; static int g_nh;
static void hit(int x, int y, int w, int h, int tipo, int val) { if (g_nh < MAXH) { struct hit *t = &g_hit[g_nh++]; t->x = x; t->y = y; t->w = w; t->h = h; t->tipo = tipo; t->val = val; } }
enum { B_ARCHIVO = 1, B_DESHACER, B_REHACER, B_ESTILO, B_NEGRITA, B_CURSIVA, B_SUBRAYADO, B_TACHADO, B_IZQ, B_CENTRO, B_DER, B_JUST, B_VINETAS, B_NUMERADA,
       B_BUSCAR, B_IA, B_ZMENOS, B_ZMAS, B_PDF,
       B_FUENTE, B_TAM, B_CRECE, B_MENGUA, B_SUP, B_SUB, B_COLOR, B_COLOR_M, B_FONDO, B_FONDO_M, B_LIMPIA, B_BROCHA,   /* SOMA_431_FORMATO */
       B_SANG_MENOS, B_SANG_MAS, B_INTER, B_PARRAFO,                                                           /* SOMA_439_PARRAFO */
       B_PAGINA,                                                                                                /* SOMA_440_PAGINA */
       B_TABLA,                                                                                                 /* SOMA_444_TABLAS */
       B_IMAGEN,                                                                                                /* SOMA_445_IMAGENES */
       B_VINCULO,                                                                                               /* SOMA_455_VINCULOS */
       B_INDICE,                                                                                                /* SOMA_456_INDICE */
       B_MAQUETA, B_MQ_DOC, B_MQ_SRC, B_MQ_ZM, B_MQ_ZP, B_MQ_RECARGA, B_MQ_EDITA, B_MQ_COPIA, B_MQ_PDF, B_MQ_HTML, B_MQ_REVISA, B_MQ_CREA, B_MQ_VUELVE,   /* SOMA_457_MAQUETA */
       B_MQ_EDITABLE, B_MQ_DESDE,
       B_NOTA, B_COMENT,
       B_CAMBIOS, B_CAM_MARCA, B_CAM_ANT, B_CAM_SIG, B_CAM_SI, B_CAM_NO, B_CAM_SIT, B_CAM_NOT };   /* SOMA_1060_CAMBIOS: el control de cambios */   /* SOMA_934_COMENTARIOS: B_COMENT */                                                                                                /* SOMA_459_NOTAS */                                                                                         /* SOMA_458_CONVIERTE */
enum { M_NADA, M_ARCHIVO, M_ESTILO, M_CTX, M_FUENTE, M_TAM, M_COLOR, M_FONDO, M_INTER, M_PARRAFO, M_PAGINA, M_TABLA };
enum { A_NUEVO = 1, A_ABRIR, A_GUARDAR, A_GUARDAR_COMO, A_PDF, A_EXP_DOCX, A_EXP_ODT, A_EXP_MD, A_EXP_TXT, A_CERRAR, A_DOC0 = 20,
       A_ESTILO0 = 40, A_CORTAR = 60, A_COPIAR, A_PEGAR, A_TODO, A_IA_CORRIGE, A_QUITA_FMT, A_BROCHA,
       A_FUENTE0 = 80, A_TAM_ESTILO = 89, A_TAM0 = 90, A_COLOR_AUTO = 120, A_FONDO_NADA, A_COLOR_OTRO, A_FONDO_OTRO, A_COLOR0 = 130, A_FONDO0 = 160,
       /* SOMA_439_PARRAFO: interlineado y el panel de parrafo (A_PF0..A_PF_FIN: el panel sigue abierto) */
       A_INT0 = 180, A_ESP_ANTES = 190, A_ESP_DESPUES, A_PARRAFO, A_SALTO_PAG,
       A_PF0 = 200, A_PF_IZQ_M = A_PF0, A_PF_IZQ_P, A_PF_DER_M, A_PF_DER_P, A_PF_ESP0, A_PF_ESP1, A_PF_ESP2, A_PF_PRI_M, A_PF_PRI_P,
       A_PF_ANT_M, A_PF_ANT_P, A_PF_DES_M, A_PF_DES_P, A_PF_INT0, A_PF_INT1, A_PF_INT2, A_PF_INT3, A_PF_MOD0, A_PF_MOD1, A_PF_MOD2, A_PF_VAL_M, A_PF_VAL_P,
       A_PF_SALTO, A_PF_JUNTO, A_PF_ENTERO, A_PF_TABS, A_PF_QUITA, A_PF_FIN,
       /* SOMA_440_PAGINA: el panel de pagina (A_PG0..A_PG_FIN: sigue abierto) y los campos */
       A_PAGINA = 240, A_CAMPO_PAG, A_CAMPO_NPAG, A_ZONA_CAB, A_ZONA_PIE, A_ZONA_SAL,
       A_PG0 = 260, A_PG_TAM0 = A_PG0, A_PG_TAM1, A_PG_TAM2, A_PG_TAM3, A_PG_VERT, A_PG_HORIZ, A_PG_MAR0, A_PG_MAR1, A_PG_MAR2, A_PG_MAR3,
       A_PG_SUP_M, A_PG_SUP_P, A_PG_INF_M, A_PG_INF_P, A_PG_IZQ_M, A_PG_IZQ_P, A_PG_DER_M, A_PG_DER_P, A_PG_CAB_M, A_PG_CAB_P, A_PG_PIE_M, A_PG_PIE_P,
       A_PG_INI_M, A_PG_INI_P, A_PG_PRIMERA, A_PG_NUM0, A_PG_NUM1, A_PG_NUM2, A_PG_NUM3, A_PG_QUITA_CAB, A_PG_QUITA_PIE, A_PG_FIN };
enum { ZB_PAG = 1, ZB_NPAG, ZB_CERRAR };
/* SOMA_444_TABLAS: el panel de tabla (A_TB_REJ0..: insertar f x c; de A_TB_FILA_ARR en adelante el panel sigue abierto, salvo al
 * quitar la tabla) */
enum { A_TABLA = 300, A_TB_REJ0 = 310, A_TB_FILA_ARR = 400, A_TB_FILA_ABA, A_TB_COL_IZQ, A_TB_COL_DER, A_TB_QUITA_FILA, A_TB_QUITA_COL, A_TB_QUITA,
       A_TB_BORDE0, A_TB_BORDE1, A_TB_BORDE2, A_TB_CAB, A_TB_FONDO0, A_TB_FIN = A_TB_FONDO0 + 11 };
/* SOMA_445_IMAGENES: insertar una imagen; su ancho (en % del texto, o su tamano a 96 ppp) */
enum { A_IMAGEN = 430, A_IMG_25, A_IMG_50, A_IMG_100, A_IMG_ORIG };
/* SOMA_454_ORTOGRAFIA: las sugerencias de la palabra mal escrita, anadirla, omitirla, revisar si/no, la siguiente */
enum { A_ORT_SUG0 = 450, A_ORT_ANADE = 460, A_ORT_OMITE, A_ORT_ONOFF, A_ORT_SIG };
/* SOMA_455_VINCULOS: insertar o editar, abrir, copiar la direccion, quitar */
enum { A_VINCULO = 470, A_VIN_ABRE, A_VIN_COPIA, A_VIN_QUITA };
enum { A_INDICE = 480, A_IND_ACT };
enum { A_FUENTEX0 = 500 };                                         /* SOMA_517_FUENTES: 500..519, las familias anadidas */
enum { A_MAQV = 490, A_MQ_SALE, A_MQ_PDF, A_MQ_HTML, A_MQ_CREA, A_MQ_EDITABLE, A_EXP_HTML, A_EXP_TEX, A_IMPRIMIR };   /* SOMA_600: A_IMPRIMIR */
enum { A_NOTA = 500, A_NOTA_SAL, A_NOTA_IR };
enum { A_COM = 520, A_COM_HECHO, A_COM_QUITA, A_CAM_SI, A_CAM_NO, A_COMPARA };                   /* SOMA_934_COMENTARIOS */                       /* SOMA_459_NOTAS */   /* SOMA_458_CONVIERTE: los tres ultimos */       /* SOMA_457_MAQUETA */                                  /* SOMA_456_INDICE: insertar el indice, actualizarlo */
#define TB_REJ_F 8
static int g_tb_rej = -1;                                          /* la casilla de la rejilla bajo el raton */
#define TB_REJ_C 10
static const uint32_t TB_FONDOS[10] = { 0xD9E2F3, 0xDEEAF6, 0xE2EFD9, 0xFFF2CC, 0xFBE4D5, 0xF2F2F2, 0xD9D9D9, 0x1F4E79, 0x548235, 0xC00000 };
enum { BA_NADA, BA_ABRIR, BA_GUARDAR, BA_BUSCAR, BA_IA, BA_COLOR, BA_IMAGEN, BA_VINCULO, BA_CREA, BA_COMENT, BA_CAMBIOS, BA_COMPARA };   /* SOMA_934_COMENTARIOS: BA_COMENT */   /* SOMA_457_MAQUETA: crear un documento maquetado con IA */   /* SOMA_445_IMAGENES: insertar una imagen; SOMA_455_VINCULOS: un vinculo */
/* SOMA_431_FORMATO: las paletas (los resaltados son los de Word, que asi van y vuelven igual en DOCX) */
static const uint32_t COLORES[20] = { 0x000000, 0x595959, 0x7F7F7F, 0xBFBFBF, 0xFFFFFF, 0xC00000, 0xFF0000, 0xFFC000, 0xFFFF00, 0x92D050,
                                      0x00B050, 0x00B0F0, 0x0070C0, 0x002060, 0x7030A0, 0x1F4E79, 0x833C0B, 0x375623, 0x7F6000, 0xC55A11 };
static const uint32_t FONDOS[15] = { 0xFFFF00, 0x00FF00, 0x00FFFF, 0xFF00FF, 0x0000FF, 0xFF0000, 0x000080, 0x008080, 0x008000, 0x800080,
                                     0x800000, 0x808000, 0x808080, 0xC0C0C0, 0x000000 };
enum { IA_INSERTA = 1, IA_REEMPLAZA, IA_COPIA, IA_CIERRA, IA_REPITE, IA_REVISA };   /* SOMA_1061: IA_REVISA */
enum { F_NADA, F_BARRA, F_BARRA2 };

/* ---------------------------------------------------------------- estado */
static int g_init, g_doc = -1;
static uint32_t g_ver = 1, g_ver_doc, g_ia_ver_vista;
static char g_msg[240]; static uint64_t g_msg_t; static int g_msg_err;
static struct dc_pos g_cur, g_anc;                     /* cursor y ancla de la seleccion */
static int g_xdeseado = -1;                            /* para subir y bajar */
static struct dc_atr g_fmt; static int g_fmt_ok;        /* formato para lo que se escriba (tras pulsar B sin seleccion) */
/* SOMA_431_FORMATO: ultimos colores usados (los botones los ponen de un toque), la brocha y el color a medida */
static uint32_t g_ult_color = 0xC00000, g_ult_fondo = 0xFFFF00;
static struct dc_atr g_brocha; static int g_brocha_on;
static int g_color_campo;                                         /* DCC_COLOR o DCC_FONDO: para que es la barra del color */
/* SOMA_439_PARRAFO: la regla (que marca se arrastra, el tipo de tabulador que pone un clic) */
static int g_regla_m, g_tab_tipo, g_regla_x0, g_regla_y, g_regla_fuera;
#define RG_H 26
static struct { struct dc_pos cur, anc; int scroll; } g_vista[DOC_ABIERTOS];
static int g_scroll, g_seguir, g_zoom = 100, g_z = 100;
static int g_menu, g_menu_x, g_menu_y;
struct mitem { char t[72]; int id; int on; int fl; };
static struct mitem g_mi[48]; static int g_nmi;
static int g_barra, g_foco;
static struct tfield g_tbarra, g_tbarra2;
static char g_bbarra[DC_URL_MAX + 100], g_bbarra2[400];
/* SOMA_934_COMENTARIOS: el que se edita en la barra (-1: uno nuevo sobre [g_com_a, g_com_b)), el del cursor (numero + 1) y, de cada
 * uno a la vista, donde empieza (lo apunta pinta_linea; con eso se ponen los globos a su altura) */
static int g_com_edita = -1, g_com_act; static struct dc_pos g_com_a, g_com_b;
#define COM_VIS 96
static int g_com_k[COM_VIS], g_com_y[COM_VIS], g_ncom_vis;
static void com_ancla(int k, int y) { for (int i = 0; i < g_ncom_vis; i++) if (g_com_k[i] == k) { if (y < g_com_y[i]) g_com_y[i] = y; return; } if (g_ncom_vis < COM_VIS) { g_com_k[g_ncom_vis] = k; g_com_y[g_ncom_vis++] = y; } }          /* SOMA_455_VINCULOS: cabe una direccion larga */
static char g_sug[10][160]; static int g_nsug;
static int g_cerrar_armado;
static int g_racha = 1;                                 /* deshacer: cada palabra que se escribe es un paso */
static uint8_t g_u8[4]; static int g_u8n, g_u8need;
static uint64_t g_ult_clic; static int g_nclics; static int g_ult_x, g_ult_y;
static int g_arrastra, g_held_ant;
static int g_ia_panel, g_ia_scroll; static int g_ia_sel; static struct dc_pos g_ia_a, g_ia_b; static uint32_t g_ia_docver; static int g_ia_doc = -1;
static char g_ia_orden[400];
/* copiar con formato dentro de SOMA: vale mientras el portapapeles no cambie */
static struct dc_doc g_clip_doc; static int g_clip_hay; static uint32_t g_clip_seq;
/* geometria del ultimo pintado */
static int g_wx, g_wy, g_ww, g_wh, g_ax, g_ay, g_aw, g_ah, g_px0;    /* g_px0: x de las paginas */

/* SOMA_440_PAGINA: el encabezado o pie que se esta editando (-1: el cuerpo), en que pagina, y el cursor del cuerpo mientras */
static int g_zona = -1, g_zona_pag; static struct dc_pos g_cur_c, g_anc_c;
/* SOMA_454_ORTOGRAFIA: el corrector. Cada palabra que se pinta se mira en una cache (lo que se comprueba no se repite en cada
 * fotograma); se vacia si cambia el diccionario personal. La palabra que se esta escribiendo no se marca hasta salir de ella. */
static int g_ort_on = 1, g_ort_teclea;
/* SOMA_457_MAQUETA: el documento maquetado (HTML o LaTeX, el del antiguo Maquetador) se ve en esta misma ventana: g_maqv */
static int g_maqv; static uint32_t g_maqv_ver; static int g_mq_x, g_mq_y, g_mq_w, g_mq_h;
static int formato_guardar_gui(const char *e) { char t[16] = "x."; uint32_t k = 2; while (*e && k < 14) t[k++] = *e++; t[k] = 0; return dc_formato_nombre(t) != DCF_DESCONOCIDO || termina(t, ".pdf"); }   /* SOMA_926 */
static int es_maquetado(const char *r) { return termina(r, ".tex") || termina(r, ".html") || termina(r, ".htm"); }
/* SOMA_455_VINCULOS: la direccion que hay que abrir (la abre gui.c con doc_gui_url_pendiente), el vinculo que se edita en la barra
 * y, al hacer el PDF, donde estan los vinculos de la pagina (pixeles de la pagina) */
static char g_url_pend[DC_URL_MAX + 1]; static int g_url_hay;
static struct dc_pos g_vin_a, g_vin_b; static int g_vin_edita, g_vin_rango;
static struct pdfw_enl g_pdf_enl[PDFW_ENL]; static int g_npdf_enl;
#define ORTC 8192
static struct { uint32_t h; uint16_t n; uint8_t usado, mal; } g_ortc[ORTC]; static uint32_t g_ortc_gen;
static char g_omit[64][48]; static int g_nomit;
static struct dc_pos g_ort_a, g_ort_b; static char g_ort_sug[6][OR_SUGW]; static int g_ort_nsug;
static uint32_t g_ort_cuenta, g_ort_cuenta_ver = 0xFFFFFFFFu, g_ort_cuenta_gen, g_ort_mira; static uint64_t g_ort_cuenta_ms; static int g_ort_pend;
static void avisa_t(const char *m, int err) { cpy(g_msg, m, sizeof g_msg); for (char *z = g_msg; *z; ++z) if (*z == '\n') *z = ' '; g_msg_t = timer_get_uptime_ms(); g_msg_err = err; ++g_ver; }
static void avisa(const char *m) { avisa_t(m, 0); }
static void error(const char *m) { avisa_t(m, 1); }
static struct dc_doc *DM(void) { return doc_doc(g_doc); }          /* SOMA_440_PAGINA: el documento entero */
static struct dc_doc *D(void)                                      /* lo que se edita: el cuerpo o el encabezado o pie */
{
    struct dc_doc *d = doc_doc(g_doc);
    if (d && g_zona >= DCZ_N) { uint32_t k = (uint32_t)(g_zona - DCZ_N); if (k < d->nnota && d->nota[k]) return d->nota[k]; g_zona = -1; return d; }   /* SOMA_459_NOTAS: una nota */
    if (d && g_zona >= 0) { struct dc_doc *z = dc_zona(d, g_zona, 1); if (z) return z; g_zona = -1; }
    return d;
}

/* ---------------------------------------------------------------- estilos y medidas */
struct est { int px, antes, despues, izq, der, fl; };
static const struct est EST[DCE_N] = {
    { 15, 0, 9, 0, 0, 0 }, { 28, 16, 10, 0, 0, WF_BOLD }, { 22, 14, 8, 0, 0, WF_BOLD }, { 18, 12, 6, 0, 0, WF_BOLD },
    { 15, 0, 4, 34, 0, 0 }, { 15, 0, 4, 34, 0, 0 }, { 15, 6, 12, 40, 40, WF_ITALIC },
    { 15, 0, 4, 0, 0, 0 }, { 15, 0, 3, 0, 0, 0 }, { 15, 0, 3, 0, 0, 0 } };   /* SOMA_456_INDICE: las lineas del indice */
static int zs(int v, int z) { return (v * z + 50) / 100; }
/* SOMA_431_FORMATO: la letra de cada tramo sale de su atributo (fuente, tamano, sup/sub) y, si no lo dice, del estilo */
static int fl_de(const struct dc_doc *d, uint16_t f, int estilo)
{
    const struct dc_atr *a = dc_atr_de(d, f);
    int fl = WF_RAW | WF_LIB | EST[estilo].fl;
    if (a->fl & DCF_B) fl |= WF_BOLD;
    if (a->fl & DCF_I) fl ^= WF_ITALIC;
    if (a->fuente == DCL_SERIF) fl |= WF_SERIF;                    /* con WF_LIB: Liberation Serif */
    else if (a->fuente == DCL_MONO) fl |= WF_MONO;
    else if (DCL_ES_X(a->fuente)) fl |= WF_XFAM(a->fuente - DCL_X0);   /* SOMA_517_FUENTES */
    return fl;
}
/* tamano en px a zoom z: el del atributo (medios puntos: px = mp * 2/3 a 96 ppp) o el del estilo; lleno = sin reducir por sup/sub */
static int px_lleno(const struct dc_doc *d, uint16_t f, int estilo, int z)
{
    const struct dc_atr *a = dc_atr_de(d, f);
    int px = a->tam ? ((int)a->tam * 2 * z + 150) / 300 : zs(EST[estilo].px, z);
    return px < 1 ? 1 : px;
}
static int px_de(const struct dc_doc *d, uint16_t f, int estilo, int z)
{
    int px = px_lleno(d, f, estilo, z);
    if (dc_atr_de(d, f)->fl & (DCF_SUP | DCF_SUB)) px = (px * 65 + 50) / 100;
    return px < 1 ? 1 : px;
}
/* SOMA_440_PAGINA: los campos se pintan con su valor: el de la pagina que se pinta (o se maqueta) */
static int g_campo_pag = 1, g_campo_tot = 1;
static void campo_txt(int k, char *t) { int v = k == DCK_PAG ? g_campo_pag : g_campo_tot; char r[12]; int n = 0; if (v < 0) v = 0; do { r[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < 10); for (int i = 0; i < n; i++) t[i] = r[n - 1 - i]; t[n] = 0; }
/* SOMA_459_NOTAS: el numero de cada nota (por orden en el texto) del documento que se maqueta; la llamada se pinta como ese numero,
 * en pequeno y arriba */
static uint16_t g_nnum[DC_NOTA_MAX]; static const struct dc_doc *g_nnum_d; static uint32_t g_nnum_n;
static void numera_notas(const struct dc_doc *d)
{
    g_nnum_d = d; g_nnum_n = 0;
    for (uint32_t k = 0; k < d->nnota && k < DC_NOTA_MAX; k++) g_nnum[k] = 0;
    for (uint32_t i = 0; i < d->np && d->nnota; i++) for (uint32_t q = 0; q + 3 <= d->p[i].n; q++) {
        int x = dc_nota_en(&d->p[i], q); if (!x) continue;
        q += 2; if ((uint32_t)x <= d->nnota && x <= DC_NOTA_MAX && !g_nnum[x - 1]) g_nnum[x - 1] = (uint16_t)++g_nnum_n;
    }
}
static int nota_num(const struct dc_doc *d, int k) { if (g_nnum_d != d) numera_notas(d); return k >= 0 && (uint32_t)k < d->nnota && k < DC_NOTA_MAX ? g_nnum[k] : 0; }
static void nota_txt(const struct dc_doc *d, int k, char *t) { int v = nota_num(d, k); char r[8]; int n = 0; do { r[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < 6); for (int i = 0; i < n; i++) t[i] = r[n - 1 - i]; t[n] = 0; }
static int nota_px(const struct dc_doc *d, uint16_t f, int estilo, int z) { int v = (px_lleno(d, f, estilo, z) * 62 + 50) / 100; return v < 1 ? 1 : v; }
/* SOMA_445_IMAGENES: lo que mide una imagen en la pantalla (o en el PDF) */
static int img_w(const struct dc_img *m, int z) { int v = (int)(((int64_t)m->ancho * z + 750) / 1500); return v < 1 ? 1 : v; }
static int img_h(const struct dc_img *m, int z) { int v = (int)(((int64_t)m->alto * z + 750) / 1500); return v < 1 ? 1 : v; }
/* ancho de [a, b) en 1/64 px (tabulador = hasta 4 espacios de ancho fijo) */
static int32_t mide(const struct dc_doc *d, const struct dc_par *p, uint32_t a, uint32_t b, int z)
{
    int32_t w = 0;
    while (a < b) {
        if (p->t[a] == '\t') { w += zs(EST[p->estilo].px, z) * 64 * 2; a++; continue; }
        int k = dc_campo(p, a);
        if (k) { char t[12]; campo_txt(k, t); uint16_t ff = p->f[a]; w += has_wf() ? wf_width64(t, sl(t), px_de(d, ff, p->estilo, z), fl_de(d, ff, p->estilo)) : (int32_t)sl(t) * 8 * 64; a += 3; continue; }
        int im = dc_img_en(p, a);                                        /* SOMA_445_IMAGENES: lo que mide la imagen */
        if (im) { if ((uint32_t)im <= d->nimg) w += img_w(&d->img[im - 1], z) * 64; a += 3; continue; }
        int nk = dc_nota_en(p, a);                                       /* SOMA_459_NOTAS: el numero de la nota, pequeno */
        if (nk) { char t[8]; nota_txt(d, nk - 1, t); uint16_t ff = p->f[a]; w += (has_wf() ? wf_width64(t, sl(t), nota_px(d, ff, p->estilo, z), fl_de(d, ff, p->estilo) & ~WF_ITALIC) : (int32_t)sl(t) * 6 * 64) + 64; a += 3; continue; }
        uint16_t f = p->f[a]; uint32_t e = a; while (e < b && p->f[e] == f && p->t[e] != '\t' && !dc_campo(p, e) && !dc_img_en(p, e) && !dc_nota_en(p, e)) e++;
        w += has_wf() ? wf_width64(p->t + a, e - a, px_de(d, f, p->estilo, z), fl_de(d, f, p->estilo)) : (int32_t)(e - a) * 8 * 64;
        a = e;
    }
    return w;
}

/* SOMA_439_PARRAFO: medidas del parrafo (twips) a px y a 1/64 px con el zoom; los tabuladores */
static int tw_px(int32_t tw, int z) { return (int)(((int64_t)tw * z + (tw >= 0 ? 750 : -750)) / 1500); }
static int32_t tw_64(int32_t tw, int z) { return (int32_t)((int64_t)tw * z * 64 / 1500); }
/* ancho del tabulador en i, que empieza en x64 (desde el margen izquierdo del texto); lim: hasta donde mirar lo que le sigue */
static int32_t tab_w(const struct dc_doc *d, const struct dc_par *p, const struct dc_pfmt *pf, uint32_t i, int32_t x64, uint32_t lim, int z, int *relleno)
{
    int32_t eps = 64, s64 = 0; int tipo = DCT_IZQ, hay = 0;
    if (relleno) *relleno = DCR_NADA;
    for (uint32_t k = 0; k < pf->ntab; k++) { int32_t v = tw_64(pf->tab[k].pos, z); if (v > x64 + eps) { s64 = v; tipo = pf->tab[k].tipo; if (relleno) *relleno = pf->tab[k].relleno; hay = 1; break; } }
    if (pf->pri < 0) { int32_t v = tw_64(pf->izq, z); if (v > x64 + eps && (!hay || v < s64)) { s64 = v; tipo = DCT_IZQ; if (relleno) *relleno = DCR_NADA; hay = 1; } }   /* la sangria francesa es un tope */
    if (!hay) { int32_t paso = tw_64(DC_TAB_DEF, z); if (paso < 64) paso = 64; s64 = ((x64 + eps) / paso + 1) * paso; }
    if (tipo == DCT_IZQ) return s64 - x64;
    uint32_t e = i + 1; while (e < lim && p->t[e] != '\t') e++;
    uint32_t hasta = e;
    if (tipo == DCT_DECIMAL) { hasta = i + 1; while (hasta < e && p->t[hasta] != ',' && p->t[hasta] != '.') hasta++; }
    int32_t seg = mide(d, p, i + 1, hasta, z);
    int32_t w = s64 - x64 - (tipo == DCT_CENTRO ? seg / 2 : seg);
    return w < 0 ? 0 : w;
}
/* ancho de [a, b) con los tabuladores en su sitio: x64 es donde empieza a (desde el margen del texto) */
static int32_t mide_l(const struct dc_doc *d, const struct dc_par *p, const struct dc_pfmt *pf, uint32_t a, uint32_t b, int32_t x64, uint32_t lim, int z)
{
    int32_t w = 0;
    while (a < b) {
        if (p->t[a] == '\t') { w += tab_w(d, p, pf, a, x64 + w, lim, z, 0); a++; continue; }
        uint32_t e = a; while (e < b && p->t[e] != '\t') e++;
        w += mide(d, p, a, e, z); a = e;
    }
    return w;
}

/* ---------------------------------------------------------------- maquetacion */
struct lin { uint32_t p, o0, o1; int32_t y, pag, x0, ancho, w; int16_t h, asc, px, z; uint8_t ultima, corte; };
#define CL 6                                                    /* SOMA_431_FORMATO: por linea, ademas, el tamano mayor; SOMA_445: y la imagen mas alta */
struct pcache { uint64_t h; uint32_t nl; uint32_t *c; };         /* c: nl x (o0, o1, w, corte, px mayor, alto de imagen) */
/* SOMA_444_TABLAS: cada celda pintada (px desde la esquina del texto de su pagina) y cada fila de encabezado repetida */
struct celpx { int32_t pag, x, y, w, h; uint32_t fondo, p0; uint8_t bordes, col, ultima_col; };   /* bordes: 1 izq 2 der 4 arr 8 aba 16 rejilla */
struct repcab { int32_t pag, dy; uint32_t l0, l1; };              /* las lineas [l0, l1) se pintan tambien en pag, dy mas abajo */
#define CELDA_PAD 108                                              /* el margen de las celdas a cada lado (0,19 cm, el de Word) */
/* SOMA_459_NOTAS: cada nota en el pie de su pagina: su numero en d->nota, la pagina, donde empieza (px desde arriba del texto de la
 * pagina) y lo que mide; y donde va la raya de encima de las notas de cada pagina */
struct notpx { int32_t pag, y, h; uint32_t k; };
struct maq {
    struct notpx *nt; uint32_t nnt, capnt;                       /* SOMA_459_NOTAS */
    struct celpx *cel; uint32_t ncel, capcel; struct repcab *rep; uint32_t nrep, caprep;   /* SOMA_444_TABLAS */
    int z, cw, ch, ch1, alto; uint32_t ver; int doc;               /* SOMA_440_PAGINA: ch la primera pagina, ch1 las demas; alto: lo que ocupa (zonas) */
    struct lin *l; uint32_t nl, capl;
    struct pcache *pc; uint32_t npc, cappc;
    uint32_t *l0; uint32_t *numero; uint32_t capp;              /* primera linea de cada parrafo; numero de la lista numerada */
    int npag;
};
static struct maq g_maq;
static uint64_t mezcla_atr(uint64_t h, const struct dc_atr *a)   /* SOMA_431_FORMATO: lo que vale el atributo, no su numero */
{
    h ^= a->fl | (uint64_t)a->fuente << 8 | (uint64_t)a->tam << 16; h *= 1099511628211ull;
    h ^= a->color | (uint64_t)a->fondo << 32; return h * 1099511628211ull;
}
static uint64_t g_resumen_extra;                               /* SOMA_440_PAGINA: en las zonas, el valor de los campos */
static uint64_t resumen(const struct dc_doc *d, const struct dc_par *p, const struct dc_pfmt *pf, int cw, int z)
{
    uint64_t h = 1469598103934665603ull ^ g_resumen_extra;
    { const uint8_t *b = (const uint8_t *)pf; for (uint32_t k = 0; k < sizeof *pf; k++) { h ^= b[k]; h *= 1099511628211ull; } }   /* SOMA_439_PARRAFO */
    for (uint32_t i = 0; i < p->n; i++) { h ^= (uint8_t)p->t[i]; h *= 1099511628211ull; if (!i || p->f[i] != p->f[i - 1]) h = mezcla_atr(h, dc_atr_de(d, p->f[i])); h ^= i;
        int im = dc_img_en(p, i); if (im && (uint32_t)im <= d->nimg) { h ^= (uint64_t)(uint32_t)d->img[im - 1].ancho << 20 ^ (uint64_t)(uint32_t)d->img[im - 1].alto << 40; h *= 1099511628211ull; }   /* SOMA_445_IMAGENES: su tamano */
        int nk = dc_nota_en(p, i); if (nk) { h ^= (uint64_t)(uint32_t)nota_num(d, nk - 1) << 24; h *= 1099511628211ull; } }   /* SOMA_459_NOTAS: su numero */
    if (!p->n) h = mezcla_atr(h, dc_atr_de(d, p->fm));
    h ^= (uint64_t)p->estilo << 40 ^ (uint64_t)(uint32_t)cw << 8 ^ (uint64_t)(uint32_t)z << 48 ^ p->n;
    return h * 1099511628211ull;
}
static void pc_libera(struct pcache *c) { if (c->c) kfree(c->c); c->c = 0; c->nl = 0; }
/* corta el parrafo en lineas: la primera de ancho W0 que empieza en x0 (px desde el margen del texto), las demas W y x1 */
static int corta(const struct dc_doc *d, const struct dc_par *p, const struct dc_pfmt *pf, int W0, int W1, int x0, int x1, int z, struct pcache *out)
{
    uint32_t cap = 8, nl = 0; uint32_t *c = (uint32_t *)kmalloc(cap * CL * sizeof(uint32_t)); if (!c) return -1;
    uint32_t o = 0;
    for (;;) {
        int32_t W64 = (nl ? W1 : W0) * 64, org = (nl ? x1 : x0) * 64;
        uint32_t ini = o, i = o; int32_t x = 0; int corte = 0;
        while (i < p->n) {
            uint32_t j = i; while (j < p->n && p->t[j] != ' ' && p->t[j] != '\t') j = dc_sig(p, j);
            int32_t ww = mide(d, p, i, j, z);
            if (x + ww > W64 && x > 0) break;
            if (ww > W64 && x == 0) {                                /* palabra mas larga que la linea: por caracteres */
                uint32_t k = i; int32_t acc = 0;
                while (k < j) { uint32_t kn = dc_sig(p, k); int32_t cwk = mide(d, p, k, kn, z); if (acc + cwk > W64 && k > i) break; acc += cwk; k = kn; }
                i = k; corte = 1; break;
            }
            x += ww; i = j;
            while (i < p->n && (p->t[i] == ' ' || p->t[i] == '\t')) { x += p->t[i] == '\t' ? tab_w(d, p, pf, i, org + x, p->n, z, 0) : mide(d, p, i, i + 1, z); i++; }
        }
        uint32_t fin = i, e = fin; while (e > ini && p->t[e - 1] == ' ') e--;
        if (nl == cap) { uint32_t *nc = (uint32_t *)kmalloc(cap * 2 * CL * sizeof(uint32_t)); if (!nc) { kfree(c); return -1; } memcpy(nc, c, cap * CL * sizeof(uint32_t)); kfree(c); c = nc; cap *= 2; }
        int mayor = 0;                                               /* la letra mas grande de la linea (sup/sub a tamano entero) */
        for (uint32_t q = ini; q < fin; q++) if (q == ini || p->f[q] != p->f[q - 1]) { int v = px_lleno(d, p->f[q], p->estilo, z); if (v > mayor) mayor = v; }
        if (!mayor) mayor = px_lleno(d, p->n ? p->f[p->n - 1] : p->fm, p->estilo, z);
        int ih = 0;                                                  /* SOMA_445_IMAGENES: la imagen mas alta de la linea */
        for (uint32_t q = ini; q + 3 <= fin; q++) { int im = dc_img_en(p, q); if (!im) continue; if ((uint32_t)im <= d->nimg) { int v = img_h(&d->img[im - 1], z); if (v > ih) ih = v; } q += 2; }
        c[nl * CL + 5] = (uint32_t)ih;
        c[nl * CL] = ini; c[nl * CL + 1] = fin; c[nl * CL + 2] = (uint32_t)((mide_l(d, p, pf, ini, e, org, fin, z) + 63) / 64); c[nl * CL + 3] = (uint32_t)corte; c[nl * CL + 4] = (uint32_t)mayor; nl++;
        if (fin >= p->n || fin == ini) break;
        o = fin;
    }
    out->c = c; out->nl = nl;
    return 0;
}
static int maq_hueco(struct maq *m, uint32_t nl, uint32_t np)
{
    if (nl > m->capl) { uint32_t c = m->capl ? m->capl : 256; while (c < nl) c *= 2; struct lin *x = (struct lin *)kmalloc(c * sizeof *x); if (!x) return -1; if (m->l) kfree(m->l); m->l = x; m->capl = c; }
    if (np + 1 > m->capp) { uint32_t c = m->capp ? m->capp : 256; while (c < np + 1) c *= 2; uint32_t *a = (uint32_t *)kmalloc(c * 4), *b = (uint32_t *)kmalloc(c * 4); if (!a || !b) { if (a) kfree(a); if (b) kfree(b); return -1; } if (m->l0) kfree(m->l0); if (m->numero) kfree(m->numero); m->l0 = a; m->numero = b; m->capp = c; }
    return 0;
}
static void maq_libera(struct maq *m)
{
    if (m->nt) kfree(m->nt);                                          /* SOMA_459_NOTAS */
    if (m->cel) kfree(m->cel);
    if (m->rep) kfree(m->rep);
    for (uint32_t i = 0; i < m->npc; i++) pc_libera(&m->pc[i]);
    if (m->pc) kfree(m->pc);
    if (m->l) kfree(m->l);
    if (m->l0) kfree(m->l0);
    if (m->numero) kfree(m->numero);
    memset(m, 0, sizeof *m);
}
static const struct dc_doc *g_md;                               /* SOMA_431_FORMATO: el documento que se mide (pantalla o PDF) */
/* SOMA_439_PARRAFO: donde empieza y cuanto mide la primera linea y las demas (en las listas, el texto empieza en la sangria) */
static void geom(const struct dc_par *p, const struct dc_pfmt *pf, int cw, int z, int *x0, int *x1, int *W0, int *W1)
{
    int izq = tw_px(pf->izq, z), der = tw_px(pf->der, z), pri = tw_px(pf->pri, z);
    int lista = p->estilo == DCE_VINETA || p->estilo == DCE_NUMERADA;
    *x1 = izq; *x0 = lista ? izq : izq + pri;
    *W0 = cw - *x0 - der; *W1 = cw - izq - der;
    int minw = cw < 40 ? (cw < 8 ? 8 : cw) : 40;                     /* SOMA_444_TABLAS: una celda estrecha no se sale */
    if (*W0 < minw) *W0 = minw;
    if (*W1 < minw) *W1 = minw;
}
/* alto de una linea con su letra mayor */
static int alto_linea(const struct dc_pfmt *pf, int mayor, int z)
{
    int sencillo = mayor * 122 / 100; if (sencillo < mayor + 2) sencillo = mayor + 2;
    if (pf->inter_modo == DCI_EXACTO) { int v = tw_px(pf->inter, z); return v < 2 ? 2 : v; }
    if (pf->inter_modo == DCI_MINIMO) { int v = tw_px(pf->inter, z); return v > sencillo ? v : sencillo; }
    int v = (int)((int64_t)mayor * 122 * pf->inter / 10000); return v < mayor + 2 ? mayor + 2 : v;   /* 115 % (el de siempre) = 1,4 */
}
/* SOMA_445_IMAGENES: alto de la linea (y donde va la base de la letra) con su letra mayor y su imagen mas alta, que apoya en la base */
static void mide_linea(const struct dc_pfmt *pf, const uint32_t *c, int px, int z, int *lh, int *asc, int *mayor_)
{
    int mayor = (int)c[4]; if (mayor < 1) mayor = px;
    int h = alto_linea(pf, mayor, z), a = (has_wf() ? wf_ascent(mayor) : mayor) + (h - mayor) / 2, ih = (int)c[5];
    if (ih + 1 > a) { h += ih + 1 - a; a = ih + 1; }
    *lh = h; *asc = a; if (mayor_) *mayor_ = mayor;
}
static int alto_lin(const struct dc_pfmt *pf, const uint32_t *c, int px, int z) { int h, a; mide_linea(pf, c, px, z, &h, &a, 0); return h; }
/* SOMA_444_TABLAS: el ancho para cortar las lineas de un parrafo: el del texto o, en una celda, el de la celda sin sus margenes */
static int ancho_par(const struct dc_doc *d, uint32_t i, int cw, int z)
{
    const struct dc_tbl *t = d->p[i].tabla ? dc_tabla_de(d, i) : 0;
    if (!t || d->p[i].col >= t->ncol) return cw;
    int w = tw_px((int32_t)t->ancho[d->p[i].col] - 2 * CELDA_PAD, z);
    return w < 8 ? 8 : w;
}
static int maq_cel(struct maq *m, const struct celpx *c)
{
    if (m->ncel == m->capcel) { uint32_t nc = m->capcel ? m->capcel * 2 : 64; struct celpx *x = (struct celpx *)kmalloc(nc * sizeof *x); if (!x) return -1;
        if (m->cel) { memcpy(x, m->cel, m->ncel * sizeof *x); kfree(m->cel); } m->cel = x; m->capcel = nc; }
    m->cel[m->ncel++] = *c; return 0;
}
static int maq_rep(struct maq *m, const struct repcab *r)
{
    if (m->nrep == m->caprep) { uint32_t nc = m->caprep ? m->caprep * 2 : 8; struct repcab *x = (struct repcab *)kmalloc(nc * sizeof *x); if (!x) return -1;
        if (m->rep) { memcpy(x, m->rep, m->nrep * sizeof *x); kfree(m->rep); } m->rep = x; m->caprep = nc; }
    m->rep[m->nrep++] = *r; return 0;
}
/* la tabla que empieza en el parrafo a: cada fila del alto de su celda mas alta; una fila no se parte entre paginas; si la tabla lo
 * pide, la primera fila se repite arriba de cada pagina nueva. Deja *ii en su ultimo parrafo */
static int maq_tabla(struct maq *m, const struct dc_doc *d, struct pcache *nc, uint32_t a, int z, int32_t *py, int32_t *ppag, int *pch, int ch1, uint32_t *pL, uint32_t *pn, uint32_t *ii)
{
    const struct dc_tbl *t = dc_tabla_de(d, a);
    uint32_t zf = a; while (zf + 1 < d->np && d->p[zf + 1].tabla == d->p[a].tabla) zf++;
    int colx[DC_MAXCOL + 1]; int32_t acum = 0; colx[0] = 0;
    for (uint32_t c = 0; c < t->ncol; c++) { acum += t->ancho[c]; colx[c + 1] = tw_px(acum, z); }
    int pad = tw_px(CELDA_PAD, z), vpad = zs(2, z), modo = t->marcas & 3;
    uint32_t filas = (uint32_t)d->p[zf].fila + 1;
    int32_t y = *py, pag = *ppag; int ch = *pch; uint32_t L = *pL, n = *pn;
    int32_t cab_h = 0, cab_y = 0; uint32_t cab_l0 = 0, cab_l1 = 0, cab_c0 = 0, cab_c1 = 0;
    for (uint32_t k = a; k <= zf; ) {
        uint32_t r = d->p[k].fila, ff = k; while (ff + 1 <= zf && d->p[ff + 1].fila == r) ff++;
        /* el alto de la fila */
        int32_t rh = 0, cel = 0;
        for (uint32_t q = k; q <= ff; q++) {
            const struct dc_par *p = &d->p[q]; struct dc_pfmt pf; dc_pfmt_efectivo(p, &pf);
            int primero = q == k || d->p[q - 1].col != p->col, px = zs(EST[p->estilo < DCE_N ? p->estilo : 0].px, z);
            if (primero) cel = 2 * vpad; else cel += tw_px(pf.antes, z);
            for (uint32_t l = 0; l < nc[q].nl; l++) cel += alto_lin(&pf, nc[q].c + l * CL, px, z);
            cel += tw_px(pf.despues, z);
            if (q == ff || d->p[q + 1].col != p->col) { if (cel > rh) rh = cel; }
        }
        if (rh < zs(8, z)) rh = zs(8, z);
        if (y + rh > ch && y > 0) {                                     /* a la pagina siguiente (con el encabezado, si se repite) */
            pag++; y = 0; ch = ch1;
            if ((t->marcas & DCT_CAB) && r > 0 && cab_h && cab_h < ch1 / 2) {
                struct repcab rc; rc.pag = pag; rc.dy = -cab_y; rc.l0 = cab_l0; rc.l1 = cab_l1; if (maq_rep(m, &rc)) return -1;
                for (uint32_t c = cab_c0; c < cab_c1; c++) { struct celpx cc = m->cel[c]; cc.pag = pag; cc.y -= cab_y; if (maq_cel(m, &cc)) return -1; }
                y = cab_h;
            }
        }
        if (r == 0) { cab_h = rh; cab_y = y; cab_l0 = L; cab_c0 = m->ncel; }
        /* las lineas de cada celda */
        int32_t cy = 0;
        for (uint32_t q = k; q <= ff; q++) {
            const struct dc_par *p = &d->p[q]; struct dc_pfmt pf; dc_pfmt_efectivo(p, &pf);
            int primero = q == k || d->p[q - 1].col != p->col, c = p->col < t->ncol ? p->col : t->ncol - 1;
            int px = zs(EST[p->estilo < DCE_N ? p->estilo : 0].px, z);
            int x0, x1, W0, W1; geom(p, &pf, ancho_par(d, q, 0, z), z, &x0, &x1, &W0, &W1);
            n = p->estilo == DCE_NUMERADA ? n + 1 : 0; m->numero[q] = n;
            if (primero) {
                cy = y + vpad;
                struct celpx cc; cc.pag = pag; cc.x = colx[c]; cc.y = y; cc.w = colx[c + 1] - colx[c]; cc.h = rh; cc.fondo = p->fondo; cc.p0 = a; cc.col = (uint8_t)c; cc.ultima_col = (uint8_t)(c + 1 == t->ncol);
                cc.bordes = modo == DCB_TODOS ? 15 : modo == DCB_FUERA ? (uint8_t)((c == 0 ? 1 : 0) | (c + 1 == t->ncol ? 2 : 0) | (r == 0 ? 4 : 0) | (r + 1 == filas ? 8 : 0)) : 16;
                if (maq_cel(m, &cc)) return -1;
            } else cy += tw_px(pf.antes, z);
            m->l0[q] = L;
            for (uint32_t k2 = 0; k2 < nc[q].nl; k2++) {
                int lh, asc; mide_linea(&pf, nc[q].c + k2 * CL, px, z, &lh, &asc, 0);
                struct lin *l = &m->l[L++];
                l->p = q; l->o0 = nc[q].c[k2 * CL]; l->o1 = nc[q].c[k2 * CL + 1]; l->w = (int32_t)nc[q].c[k2 * CL + 2]; l->corte = (uint8_t)nc[q].c[k2 * CL + 3];
                l->y = cy; l->pag = pag; l->h = (int16_t)lh; l->asc = (int16_t)asc; l->px = (int16_t)px; l->z = (int16_t)z;
                l->x0 = colx[c] + pad + (k2 ? x1 : x0); l->ancho = k2 ? W1 : W0; l->ultima = k2 + 1 == nc[q].nl;
                cy += lh;
            }
            cy += tw_px(pf.despues, z);
        }
        if (r == 0) { cab_l1 = L; cab_c1 = m->ncel; }
        y += rh;
        k = ff + 1;
    }
    *py = y; *ppag = pag; *pch = ch; *pL = L; *pn = n; *ii = zf;
    return 0;
}
/* cw: ancho del texto; ch0 / ch1: alto del texto en la primera pagina y en las demas; zona: un encabezado o pie (sin paginas) */
/* SOMA_459_NOTAS: las notas, con su sangria (el numero va delante) y la raya de encima */
#define NOTA_SANG 22
#define NOTA_SEP 14
#define NOTA_GAP 3
static struct maq g_mnota;                                       /* para medir y pintar las notas */
static int nota_cw(int cw, int z) { int w = cw - zs(NOTA_SANG, z); return w < 40 ? 40 : w; }
static int nota_z(int z) { int v = z * 82 / 100; return v < 10 ? 10 : v; }   /* las notas, mas pequenas (como el texto de nota de Word) */
static int maqueta(struct maq *m, const struct dc_doc *d, int z, int cw, int ch0, int ch1, int zona);
static int32_t *notas_altos(const struct dc_doc *d, int z, int cw)  /* lo que mide cada nota (kmalloc; 0 si no hay o sin memoria) */
{
    if (!d->nnota) return 0;
    int32_t *a = (int32_t *)kmalloc(d->nnota * 4u); if (!a) return 0;
    uint64_t ex = g_resumen_extra;
    for (uint32_t k = 0; k < d->nnota; k++) { a[k] = zs(16, z); if (d->nota[k] && nota_num(d, (int)k) && !maqueta(&g_mnota, d->nota[k], nota_z(z), nota_cw(cw, z), 0, 0, 1)) a[k] = g_mnota.alto; }
    g_md = d; g_resumen_extra = ex;
    return a;
}
static int nota_px_pon(struct maq *m, int32_t pag, uint32_t k, int32_t h)
{
    if (m->nnt == m->capnt) { uint32_t nc = m->capnt ? m->capnt * 2 : 16; struct notpx *x = (struct notpx *)kmalloc(nc * sizeof *x); if (!x) return -1;
        if (m->nt) { memcpy(x, m->nt, m->nnt * sizeof *x); kfree(m->nt); } m->nt = x; m->capnt = nc; }
    struct notpx *q = &m->nt[m->nnt++]; q->pag = pag; q->k = k; q->h = h; q->y = 0; return 0;
}
/* lo que piden en el pie las notas de [o0, o1) del parrafo p (la raya, si es la primera de la pagina) */
static int32_t notas_de(const struct dc_par *p, uint32_t o0, uint32_t o1, const int32_t *alto, uint32_t nnota, int primera, int z)
{
    int32_t h = 0;
    for (uint32_t q = o0; q + 3 <= o1; q++) { int x = dc_nota_en(p, q); if (!x) continue; q += 2; if ((uint32_t)x > nnota || !alto) continue; if (!h && primera) h += zs(NOTA_SEP, z); h += alto[x - 1] + zs(NOTA_GAP, z); }
    return h;
}
static void notas_apunta(struct maq *m, const struct dc_par *p, uint32_t o0, uint32_t o1, const int32_t *alto, uint32_t nnota, int32_t pag)
{
    for (uint32_t q = o0; q + 3 <= o1; q++) { int x = dc_nota_en(p, q); if (!x) continue; q += 2; if ((uint32_t)x > nnota || !alto) continue; if (nota_px_pon(m, pag, (uint32_t)x - 1, alto[x - 1])) return; }
}
/* donde va cada nota: abajo del todo de su pagina, una detras de otra */
static void notas_coloca(struct maq *m, int ch0, int ch1, int z)
{
    for (uint32_t a = 0; a < m->nnt; ) {
        uint32_t b = a; int32_t tot = 0; while (b < m->nnt && m->nt[b].pag == m->nt[a].pag) { tot += m->nt[b].h + zs(NOTA_GAP, z); b++; }
        int32_t y = (m->nt[a].pag ? ch1 : ch0) - tot;
        for (uint32_t k = a; k < b; k++) { m->nt[k].y = y; y += m->nt[k].h + zs(NOTA_GAP, z); }
        a = b;
    }
}
static int maqueta(struct maq *m, const struct dc_doc *d, int z, int cw, int ch0, int ch1, int zona)
{
    int32_t *nalto = 0; m->nnt = 0;                                   /* SOMA_459_NOTAS: lo que mide cada nota (antes de nada: usa g_md) */
    if (!zona && d->nnota) { numera_notas(d); nalto = notas_altos(d, z, cw); }
    g_md = d;
    if (zona) { ch0 = ch1 = 1 << 28; g_resumen_extra = (uint64_t)(uint32_t)g_campo_pag << 32 ^ (uint32_t)g_campo_tot; } else g_resumen_extra = 0;
    int ch = ch0;
    /* cortes: se reaprovechan los de los parrafos que no han cambiado (aunque se hayan movido uno o dos sitios) */
    struct pcache *nc = (struct pcache *)kmalloc((d->np ? d->np : 1) * sizeof *nc); if (!nc) { if (nalto) kfree(nalto); return -1; }
    memset(nc, 0, (d->np ? d->np : 1) * sizeof *nc);
    uint32_t j = 0, total = 0;
    for (uint32_t i = 0; i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        struct dc_pfmt pf; dc_pfmt_efectivo(p, &pf);                     /* SOMA_439_PARRAFO: sangrias y tabuladores */
        int x0, x1, W0, W1; geom(p, &pf, ancho_par(d, i, cw, z), z, &x0, &x1, &W0, &W1);   /* SOMA_444_TABLAS: en una celda, su ancho */
        uint64_t h = resumen(d, p, &pf, W0 ^ (W1 << 12) ^ (x0 << 24), z);
        int hecho = 0;
        for (uint32_t k = j; k < m->npc && k < j + 3; k++) if (m->pc[k].c && m->pc[k].h == h) { nc[i] = m->pc[k]; m->pc[k].c = 0; j = k + 1; hecho = 1; break; }
        if (!hecho) { if (corta(d, p, &pf, W0, W1, x0, x1, z, &nc[i])) { for (uint32_t k = 0; k < i; k++) pc_libera(&nc[k]); kfree(nc); if (nalto) kfree(nalto); return -1; } nc[i].h = h; }
        total += nc[i].nl;
    }
    for (uint32_t k = 0; k < m->npc; k++) pc_libera(&m->pc[k]);
    if (m->pc) kfree(m->pc);
    m->pc = nc; m->npc = d->np; m->cappc = d->np;
    if (maq_hueco(m, total, d->np)) { if (nalto) kfree(nalto); return -1; }
    m->ncel = 0; m->nrep = 0;
    /* lineas y paginas */
    int32_t y = 0, pag = 0; uint32_t L = 0, n = 0;
    int32_t res = 0, res_pag = 0;                                     /* SOMA_459_NOTAS: lo que ocupan las notas en el pie de la pagina res_pag */
    for (uint32_t i = 0; i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        if (p->tabla && dc_tabla_de(d, i)) {                             /* SOMA_444_TABLAS: la tabla entera, fila a fila */
            uint32_t L0 = L;
            if (maq_tabla(m, d, nc, i, z, &y, &pag, &ch, ch1, &L, &n, &i)) { if (nalto) kfree(nalto); return -1; }
            for (uint32_t k = L0; nalto && k < L; k++) {                 /* SOMA_459_NOTAS: las de las celdas, en el pie de la pagina de su fila */
                const struct lin *l = &m->l[k]; int32_t h = notas_de(&d->p[l->p], l->o0, l->o1, nalto, d->nnota, res_pag != l->pag || !res, z);
                if (!h) continue;
                if (res_pag != l->pag) { res_pag = l->pag; res = 0; }
                res += h; notas_apunta(m, &d->p[l->p], l->o0, l->o1, nalto, d->nnota, l->pag);
            }
            continue;
        }
        const struct est *e = &EST[p->estilo < DCE_N ? p->estilo : 0];
        struct dc_pfmt pf; dc_pfmt_efectivo(p, &pf);
        int px = zs(e->px, z);
        int x0, x1, W0, W1; geom(p, &pf, cw, z, &x0, &x1, &W0, &W1);
        n = p->estilo == DCE_NUMERADA ? n + 1 : 0; m->numero[i] = n;
        /* SOMA_439_PARRAFO: salto de pagina antes; conservar las lineas juntas o con el siguiente parrafo */
        if (zona) pf.marcas = 0;                                          /* SOMA_440_PAGINA: un encabezado no tiene paginas */
        if ((pf.marcas & DCM_SALTO) && y > 0) { pag++; y = 0; ch = ch1; }
        if (y > 0 && (pf.marcas & (DCM_ENTERO | DCM_JUNTO))) {
            int32_t alto = tw_px(pf.antes, z);
            for (uint32_t k = 0; k < nc[i].nl; k++) alto += alto_lin(&pf, nc[i].c + k * CL, px, z);
            if ((pf.marcas & DCM_JUNTO) && i + 1 < d->np && nc[i + 1].nl) {
                struct dc_pfmt sg; dc_pfmt_efectivo(&d->p[i + 1], &sg);
                alto += tw_px(pf.despues, z) + tw_px(sg.antes, z) + alto_lin(&sg, nc[i + 1].c, px, z);
            }
            if (y + alto > ch && alto <= ch1) { pag++; y = 0; ch = ch1; }
        }
        if (y > 0) y += tw_px(pf.antes, z);
        m->l0[i] = L;
        for (uint32_t k = 0; k < nc[i].nl; k++) {
            int lh, asc; mide_linea(&pf, nc[i].c + k * CL, px, z, &lh, &asc, 0);   /* SOMA_431_FORMATO: la linea mide lo que su letra mayor (SOMA_445: o su imagen) */
            int32_t nh = nalto ? notas_de(p, nc[i].c[k * CL], nc[i].c[k * CL + 1], nalto, d->nnota, res_pag != pag || !res, z) : 0;   /* SOMA_459_NOTAS */
            if (res_pag != pag) { res_pag = pag; res = 0; }
            if (y + lh + res + nh > ch && y > 0) { pag++; y = 0; ch = ch1; res_pag = pag; res = 0; nh = notas_de(p, nc[i].c[k * CL], nc[i].c[k * CL + 1], nalto, d->nnota, 1, z); }
            if (nh) { res += nh; notas_apunta(m, p, nc[i].c[k * CL], nc[i].c[k * CL + 1], nalto, d->nnota, pag); }
            struct lin *l = &m->l[L++];
            l->p = i; l->o0 = nc[i].c[k * CL]; l->o1 = nc[i].c[k * CL + 1]; l->w = (int32_t)nc[i].c[k * CL + 2]; l->corte = (uint8_t)nc[i].c[k * CL + 3];
            l->y = y; l->pag = pag; l->h = (int16_t)lh; l->asc = (int16_t)asc; l->px = (int16_t)px; l->z = (int16_t)z;
            l->x0 = k ? x1 : x0; l->ancho = k ? W1 : W0; l->ultima = k + 1 == nc[i].nl;
            y += lh;
        }
        y += tw_px(pf.despues, z);
    }
    m->l0[d->np] = L;
    m->nl = L; m->npag = pag + 1; m->z = z; m->cw = cw; m->ch = ch0; m->ch1 = ch1; m->alto = y;
    g_resumen_extra = 0;
    if (nalto) { notas_coloca(m, ch0, ch1, z); kfree(nalto); }        /* SOMA_459_NOTAS */
    return 0;
}
/* SOMA_440_PAGINA: la geometria de la pagina a un zoom (px): tamano, margenes, sitio del encabezado y del pie y, por eso, donde
 * empieza y acaba el texto en la primera pagina [0] y en las demas [1] (un encabezado mas alto que su hueco empuja el texto) */
struct geo { int z, W, H, izq, der, cw, cab, pie, top[2], bot[2], hcab[2], hpie[2]; struct dc_pag g; };
static struct geo g_geo;
static int zona_de(const struct dc_pag *g, int pag, int pie) { return (g->marcas & DCG_PRIMERA) && pag == 0 ? (pie ? DCZ_PIE1 : DCZ_CAB1) : (pie ? DCZ_PIE : DCZ_CAB); }
static struct maq g_mtmp;                                         /* para medir y pintar los encabezados y pies */
static int g_en_pdf;                                               /* pintando el PDF: lo que se edita no cuenta */
static int alto_zona(const struct dc_doc *d, int zi, int z, int cw)
{
    const struct dc_doc *x = d->zona[zi]; if (dc_zona_vacia(x) && !(g_zona == zi && d == doc_doc(g_doc) && !g_en_pdf)) return 0;
    if (!x) return 0;
    if (maqueta(&g_mtmp, x, z, cw, 0, 0, 1)) return 0;
    return g_mtmp.alto;
}
static void geo_de(const struct dc_doc *d, int z, struct geo *G)
{
    memset(G, 0, sizeof *G); dc_pag_de(d, &G->g); const struct dc_pag *g = &G->g;
    G->z = z; G->W = tw_px(g->ancho, z); G->H = tw_px(g->alto, z); G->izq = tw_px(g->izq, z); G->der = tw_px(g->der, z);
    G->cw = G->W - G->izq - G->der; if (G->cw < 20) G->cw = 20;
    G->cab = tw_px(g->cab, z); G->pie = tw_px(g->pie, z);
    int cp = g_campo_pag, ct = g_campo_tot; g_campo_pag = g_campo_tot = 1;
    for (int k = 0; k < 2; k++) {
        G->hcab[k] = alto_zona(d, zona_de(g, k ? 1 : 0, 0), z, G->cw); G->hpie[k] = alto_zona(d, zona_de(g, k ? 1 : 0, 1), z, G->cw);
        int t = tw_px(g->sup, z), b = G->H - tw_px(g->inf, z);
        if (G->hcab[k] && G->cab + G->hcab[k] > t) t = G->cab + G->hcab[k];
        if (G->hpie[k] && G->H - G->pie - G->hpie[k] < b) b = G->H - G->pie - G->hpie[k];
        if (b - t < zs(40, z)) b = t + zs(40, z);
        G->top[k] = t; G->bot[k] = b;
    }
    g_campo_pag = cp; g_campo_tot = ct;
}
static int maq_cuerpo(struct maq *m, const struct dc_doc *d, int z, struct geo *G)
{
    geo_de(d, z, G);
    return maqueta(m, d, z, G->cw, G->bot[0] - G->top[0], G->bot[1] - G->top[1], 0);
}
/* x (px, desde el borde izquierdo del texto) de la posicion o en la linea l; extra: lo que se reparte por espacio al justificar */
static int lin_x0(const struct dc_par *p, const struct lin *l, int *extra64, int *nesp)
{
    int libre = l->ancho - l->w; if (libre < 0) libre = 0;
    *extra64 = 0; if (nesp) *nesp = 0;
    switch (p->alin) {
    case DCA_CENTRO: return l->x0 + libre / 2;
    case DCA_DER: return l->x0 + libre;
    case DCA_JUST:
        if (!l->ultima && !l->corte) {
            uint32_t e = l->o1; while (e > l->o0 && p->t[e - 1] == ' ') e--;
            int k = 0; for (uint32_t i = l->o0; i < e; i++) if (p->t[i] == ' ') k++;
            if (k) { *extra64 = libre * 64 / k; if (nesp) *nesp = k; }
        }
        return l->x0;
    default: return l->x0;
    }
}
static int pos_x(const struct dc_par *p, const struct lin *l, uint32_t o)
{
    int ex; int x = lin_x0(p, l, &ex, 0);
    if (o > l->o1) o = l->o1;
    int esp = 0; if (ex) { uint32_t e = l->o1; while (e > l->o0 && p->t[e - 1] == ' ') e--; for (uint32_t i = l->o0; i < o && i < e; i++) if (p->t[i] == ' ') esp++; }
    struct dc_pfmt pf; dc_pfmt_efectivo(p, &pf);                     /* SOMA_439_PARRAFO: con los tabuladores en su sitio */
    return x + (int)((mide_l(g_md, p, &pf, l->o0, o, l->x0 * 64, l->o1, l->z) + (int32_t)esp * ex) / 64);
}
static uint32_t pos_de_x(const struct dc_par *p, const struct lin *l, int x)
{
    uint32_t o = l->o0, mejor = l->o0; int dmejor = 1 << 30;
    uint32_t fin = l->o1; if (!l->ultima && fin > l->o0) { uint32_t a = dc_ant(p, fin); if (p->t[a] == ' ') fin = a; else if (l->corte) fin = l->o1; }
    for (;;) {
        int d = pos_x(p, l, o) - x; if (d < 0) d = -d;
        if (d < dmejor) { dmejor = d; mejor = o; }
        if (o >= fin) break;
        o = dc_sig(p, o);
    }
    return mejor;
}
/* linea donde cae la posicion */
static uint32_t lin_de(const struct maq *m, struct dc_pos x)
{
    if (!m->nl) return 0;
    if (x.p >= m->npc) return m->nl - 1;
    uint32_t a = m->l0[x.p], b = m->l0[x.p + 1];
    uint32_t r = a;
    for (uint32_t k = a; k < b; k++) if (m->l[k].o0 <= x.o) r = k;
    return r;
}
/* pagina y altura en pantalla */
static int pag_y(int pag) { return GAP + pag * (g_geo.H + GAP); }

/* ---------------------------------------------------------------- pintar el documento */
static int sel(struct dc_pos *a, struct dc_pos *b)
{
    *a = g_cur; *b = g_anc;
    if (dc_pos_cmp(*a, *b) > 0) { struct dc_pos t = *a; *a = *b; *b = t; }
    return dc_pos_cmp(*a, *b) != 0;
}
static int img_sel(int *k, struct dc_pos *a_)                       /* SOMA_445_IMAGENES: lo elegido es una imagen sola */
{
    struct dc_pos a, b; struct dc_doc *d = D();
    if (!d || !sel(&a, &b) || a.p != b.p || b.o != a.o + 3 || a.p >= d->np) return 0;
    int im = dc_img_en(&d->p[a.p], a.o);
    if (!im || (uint32_t)im > d->nimg) return 0;
    if (k) *k = im - 1;
    if (a_) *a_ = a;
    return 1;
}
/* una linea con su origen en (ox, oy) = esquina del texto de la pagina */
/* ---- SOMA_445_IMAGENES: las imagenes, decodificadas (en el proceso aislado) y a su tamano en pantalla, en una cache pequena */
#define NIMGC 16
#define IMGC_PIX (24u << 20)                                       /* pixeles de todas juntas */
struct imgc { const struct dc_imgdat *dat; uint32_t n, firma; int w, h, mal; uint32_t *px, uso; };
static struct imgc g_imgc[NIMGC]; static uint32_t g_imgc_t;
static uint32_t firma_de(const struct dc_imgdat *x) { uint32_t h = 2166136261u; for (uint32_t i = 0; i < x->n && i < 256; i++) { h ^= x->b[i]; h *= 16777619u; } for (uint32_t i = x->n > 64 ? x->n - 64 : 0; i < x->n; i++) { h ^= x->b[i]; h *= 16777619u; } return h; }
/* a dw x dh, cada pixel la media de los suyos (al reducir) o el mas cercano (al ampliar) */
static void escala(const uint32_t *s, int sw, int sh, uint32_t *o, int dw, int dh)
{
    for (int y = 0; y < dh; y++) {
        int y0 = (int)((int64_t)y * sh / dh), y1 = (int)((int64_t)(y + 1) * sh / dh); if (y1 <= y0) y1 = y0 + 1; if (y1 > sh) y1 = sh;
        for (int x = 0; x < dw; x++) {
            int x0 = (int)((int64_t)x * sw / dw), x1 = (int)((int64_t)(x + 1) * sw / dw); if (x1 <= x0) x1 = x0 + 1; if (x1 > sw) x1 = sw;
            uint32_t a = 0, r = 0, g = 0, b = 0, n = 0;
            for (int yy = y0; yy < y1; yy++) for (int xx = x0; xx < x1; xx++) { uint32_t c = s[yy * sw + xx], al = c >> 24; a += al; r += ((c >> 16) & 255) * al; g += ((c >> 8) & 255) * al; b += (c & 255) * al; n++; }
            o[y * dw + x] = !a ? 0 : (a / n) << 24 | (r / a) << 16 | (g / a) << 8 | b / a;
        }
    }
}
static const uint32_t *img_px(const struct dc_img *m, int w, int h)
{
    uint32_t fi = firma_de(m->dat), total = 0; int libre = -1, viejo = 0;
    for (int i = 0; i < NIMGC; i++) {
        struct imgc *c = &g_imgc[i];
        if (c->dat == m->dat && c->n == m->dat->n && c->firma == fi && c->w == w && c->h == h) { c->uso = ++g_imgc_t; return c->mal ? 0 : c->px; }
        if (!c->dat) { if (libre < 0) libre = i; } else { total += (uint32_t)(c->w * c->h); if (g_imgc[viejo].dat && c->uso < g_imgc[viejo].uso) viejo = i; }
    }
    if ((uint64_t)w * (uint64_t)h > IMGC_PIX) return 0;
    while (total + (uint32_t)(w * h) > IMGC_PIX || libre < 0) {       /* fuera las que hace mas que no se pintan */
        int v = -1; for (int i = 0; i < NIMGC; i++) if (g_imgc[i].dat && (v < 0 || g_imgc[i].uso < g_imgc[v].uso)) v = i;
        if (v < 0) break;
        total -= (uint32_t)(g_imgc[v].w * g_imgc[v].h); if (g_imgc[v].px) kfree(g_imgc[v].px); memset(&g_imgc[v], 0, sizeof g_imgc[v]); libre = v;
    }
    (void)viejo;
    if (libre < 0) return 0;
    struct imgc *c = &g_imgc[libre]; c->dat = m->dat; c->n = m->dat->n; c->firma = fi; c->w = w; c->h = h; c->uso = ++g_imgc_t; c->mal = 1; c->px = 0;
    struct wimg im; memset(&im, 0, sizeof im);
    if (wi_decode_fit(m->dat->b, m->dat->n, &im, w, h) == 0 && im.px && im.w > 0 && im.h > 0) {
        c->px = (uint32_t *)kmalloc((size_t)w * (size_t)h * 4u);
        if (c->px) { escala(im.px, im.w, im.h, c->px, w, h); c->mal = 0; }
    }
    wi_free(&im);
    return c->mal ? 0 : c->px;
}
static void img_olvida(void) { for (int i = 0; i < NIMGC; i++) { if (g_imgc[i].px) kfree(g_imgc[i].px); memset(&g_imgc[i], 0, sizeof g_imgc[i]); } }
static int img_sel(int *k, struct dc_pos *a_);                      /* la imagen elegida sola (su numero) */
struct imgpos { int x, y, w, h; uint32_t p, o; };                   /* donde se ha pintado cada imagen del documento que se edita */
#define NIMGPOS 64
static struct imgpos g_imgpos[NIMGPOS]; static int g_nimgpos;
/* la imagen k de d con su esquina de arriba a la izquierda en (x, y); elegida: con un borde y la esquina para cambiar el tamano */
static void pinta_img(const struct dc_doc *d, int k, int x, int y, int z, int elegida, int en_sel)
{
    const struct dc_img *m = &d->img[k]; int w = img_w(m, z), h = img_h(m, z);
    const uint32_t *px = img_px(m, w, h);
    if (px) fb_blit_alpha(x, y, px, w, h, w);
    else { rect(x, y, w, h, 0x00E5E7EBu); rect(x, y, w, 1, 0x009CA3AFu); rect(x, y + h - 1, w, 1, 0x009CA3AFu); rect(x, y, 1, h, 0x009CA3AFu); rect(x + w - 1, y, 1, h, 0x009CA3AFu);
           if (has_wf() && w > 70 && h > 20) wf_draw(x + 6, y + h / 2 + 5, "imagen", 6, 12, 0x006B7280u, WF_RAW | WF_LIB, 255); }
    if (g_en_pdf) return;
    if (en_sel && !elegida) fb_fill_rect_alpha(x, y, w, h, 0x60000000u | P_SEL);
    if (elegida) {
        rect(x - 1, y - 1, w + 2, 2, K_ACC); rect(x - 1, y + h - 1, w + 2, 2, K_ACC); rect(x - 1, y - 1, 2, h + 2, K_ACC); rect(x + w - 1, y - 1, 2, h + 2, K_ACC);
        rect(x + w - 5, y + h - 5, 10, 10, 0x00FFFFFFu); rect(x + w - 4, y + h - 4, 8, 8, K_ACC);
        hit(x + w - 7, y + h - 7, 14, 14, H_IMG_ASA, k);
    }
}
/* ---- SOMA_454_ORTOGRAFIA ---- */
static int ort_mal(const char *w, uint32_t n)                       /* 1 = mal escrita (sin diccionario o apagado: nunca) */
{
    if (!g_ort_on || !n || n > 4 * OR_MAXW) return 0;
    struct or_dic *dic = ort_sistema(); if (!dic) return 0;
    if (g_ortc_gen != ort_generacion()) { memset(g_ortc, 0, sizeof g_ortc); g_ortc_gen = ort_generacion(); }
    uint32_t h = 2166136261u; for (uint32_t i = 0; i < n; i++) { h ^= (uint8_t)w[i]; h *= 16777619u; }
    uint32_t k = h & (ORTC - 1);
    if (g_ortc[k].usado && g_ortc[k].h == h && g_ortc[k].n == n) return g_ortc[k].mal;
    int mal = !or_bien(dic, w, n);
    if (mal) for (int i = 0; i < g_nomit; i++) { uint32_t j = 0; if (sl(g_omit[i]) != n) continue; while (j < n && g_omit[i][j] == w[j]) j++; if (j == n) { mal = 0; break; } }
    g_ortc[k].usado = 1; g_ortc[k].h = h; g_ortc[k].n = (uint16_t)n; g_ortc[k].mal = (uint8_t)mal;
    return mal;
}
/* la siguiente palabra de p desde o (hasta lim): [*a, *b). Lo que lleva cifras, @, /, \ o un punto entre letras (correos,
 * enlaces, rutas: www.algo.com) no es
 * una palabra que revisar; tampoco lo escrito en letra de maquina (codigo). 0 si no hay mas */
static int ort_palabra(const struct dc_doc *d, const struct dc_par *p, uint32_t o, uint32_t lim, uint32_t *a, uint32_t *b)
{
    while (o < lim) {
        uint32_t i = o, c = or_utf8(p->t, p->n, &i);
        if (!or_es_letra(c)) { o = i; continue; }
        uint32_t ini = o, fin = o, j = o; int raro = 0;
        while (j < p->n) { uint32_t k = j, c2 = or_utf8(p->t, p->n, &k); if (!or_es_letra(c2)) break; j = k; fin = j; }
        if (d->nrev) {                                                 /* SOMA_1060_CAMBIOS: "peor" detras de un "mejor" borrado es otra palabra; con algo borrado por medio, no se revisa */
            uint32_t todo = fin; while (ini < fin && dc_borrado(d, p, ini)) ini = dc_sig(p, ini);
            while (fin > ini && dc_borrado(d, p, dc_ant(p, fin))) fin = dc_ant(p, fin);
            if (ini >= fin) { o = todo; continue; }
            for (uint32_t q = ini; q < fin; q++) if (dc_borrado(d, p, q)) raro = 1;
        }
        /* el "token" entero (hasta los espacios): si es un correo, un enlace o lleva cifras, fuera */
        uint32_t t0 = ini; while (t0 > 0 && p->t[t0 - 1] != ' ' && p->t[t0 - 1] != '\t') t0--;
        uint32_t t1 = fin; while (t1 < p->n && p->t[t1] != ' ' && p->t[t1] != '\t') t1++;
        for (uint32_t q = t0; q < t1; q++) { char c3 = p->t[q]; if (c3 == '@' || c3 == '/' || c3 == '\\' || (c3 >= '0' && c3 <= '9') || c3 == '_' || (c3 == '.' && q + 1 < t1 && ((uint8_t)p->t[q + 1] >= 0x80 || ((p->t[q + 1] | 32) >= 'a' && (p->t[q + 1] | 32) <= 'z')))) { raro = 1; break; } }
        if (!raro && dc_atr_de(d, p->f[ini])->fuente == DCL_MONO) raro = 1;
        if (!raro) { *a = ini; *b = fin; return 1; }
        o = t1 > fin ? t1 : fin;
    }
    return 0;
}
static void ort_subraya(int x0, int x1, int y)                      /* la linea ondulada roja */
{
    for (int x = x0; x < x1; x += 2) { int up = ((x - x0) / 2) & 1; rect(x, y + (up ? 0 : 1), x + 2 <= x1 ? 2 : x1 - x, 1, 0x00E0202Au); }
}
/* SOMA_1060_CAMBIOS: el color de quien hizo el cambio (el tuyo, rojo, como en Word) */
static uint32_t cam_color(const struct dc_doc *d, uint16_t r)
{
    static const uint32_t C[6] = { 0x001F7A4Du, 0x006A3FB5u, 0x00B3560Au, 0x000F6E8Cu, 0x00A0286Eu, 0x005B6B12u };
    const char *a = r && r <= d->nrev ? d->rev[r - 1].autor : ""; if (!a[0]) return 0x00C62828u;
    uint32_t h = 2166136261u; for (; *a; a++) h = (h ^ (uint8_t)*a) * 16777619u;
    return C[h % 6];
}
static void pinta_linea(const struct dc_doc *d, const struct maq *m, const struct lin *l, int ox, int oy, int con_sel)
{
    g_md = d;                                                        /* SOMA_440_PAGINA: el cuerpo o un encabezado */
    const struct dc_par *p = &d->p[l->p];
    int by = oy + l->y + l->asc;
    int hay_fondo = 0;
    {   /* SOMA_431_FORMATO: el resaltado, debajo de todo, del alto de su letra (los espacios entre palabras resaltadas, tambien) */
        uint32_t fin = l->o1; while (fin > l->o0 && p->t[fin - 1] == ' ') fin--;
        for (uint32_t a = l->o0; a < fin; ) {
            uint16_t f = p->f[a]; uint32_t e = a; while (e < fin && p->f[e] == f) e++;
            const struct dc_atr *at = dc_atr_de(d, f);
            if (at->com && at->com <= d->ncom && !g_en_pdf && d == DM()) {   /* SOMA_934_COMENTARIOS: lo comentado, en amarillo (el del cursor, mas) */
                int act = at->com == g_com_act;
                if (!d->com[at->com - 1].hecho || act) {
                    int x0 = ox + pos_x(p, l, a), x1 = ox + pos_x(p, l, e);
                    rect(x0, oy + l->y, x1 - x0, l->h, act ? 0x00FFD966u : 0x00FFF0B3u); hay_fondo = 1;
                }
                com_ancla(at->com - 1, oy + l->y);
            }
            if (at->fondo) {
                int x0 = ox + pos_x(p, l, a), x1 = ox + pos_x(p, l, e), px = px_lleno(d, f, p->estilo, m->z);
                int asc = has_wf() ? wf_ascent(px) : px, des = has_wf() ? wf_descent(px) : px / 4;
                int y0 = by - asc - 1, y1 = by + des + 1; if (y0 < oy + l->y) y0 = oy + l->y; if (y1 > oy + l->y + l->h) y1 = oy + l->y + l->h;
                rect(x0, y0, x1 - x0, y1 - y0, at->fondo & 0xFFFFFFu); hay_fondo = 1;
            }
            a = e;
        }
    }
    if (con_sel) {
        struct dc_pos a, b;
        if (sel(&a, &b)) {
            struct dc_pos la = { l->p, l->o0 }, lb = { l->p, l->o1 };
            if (dc_pos_cmp(b, la) > 0 && dc_pos_cmp(a, lb) <= 0) {
                uint32_t s0 = dc_pos_cmp(a, la) > 0 ? a.o : l->o0, s1 = dc_pos_cmp(b, lb) < 0 ? b.o : l->o1;
                int x0 = ox + pos_x(p, l, s0), x1 = ox + pos_x(p, l, s1);
                if (l->ultima && dc_pos_cmp(b, lb) > 0) x1 += zs(6, m->z);         /* el salto de parrafo seleccionado */
                if (hay_fondo) fb_fill_rect_alpha(x0, oy + l->y, x1 - x0, l->h, 0x90000000u | P_SEL);   /* que se vea el resaltado debajo */
                else rect(x0, oy + l->y, x1 - x0, l->h, P_SEL);
            }
        }
    }
    struct dc_pfmt pf; dc_pfmt_efectivo(p, &pf);                     /* SOMA_439_PARRAFO */
    if (l->o0 == 0) {                                                /* viñeta o numero, y la raya de las citas */
        int fr = pf.pri < 0 ? tw_px(pf.izq + pf.pri, m->z) : -1;     /* con sangria francesa, la vineta o el numero van en ella */
        if (p->estilo == DCE_VINETA) { int r = zs(3, m->z); if (r < 2) r = 2; fb_fill_rrect_aa(ox + (fr >= 0 ? fr : l->x0 - zs(18, m->z)), by - l->px / 3 - r, 2 * r, 2 * r, r, 0xFF000000u | P_TXT); }
        else if (p->estilo == DCE_NUMERADA) { char n[16]; n[0] = 0; num(n, sizeof n, m->numero[l->p]); cat(n, ".", sizeof n); int w = has_wf() ? wf_width(n, sl(n), l->px, WF_RAW | WF_LIB) : 16; if (has_wf()) wf_draw(ox + (fr >= 0 ? fr : l->x0 - zs(8, m->z) - w), by, n, sl(n), l->px, P_TXT, WF_RAW | WF_LIB, 255); }
    }
    for (uint32_t a = l->o0; a < l->o1; a++) {                        /* el relleno de los tabuladores (puntos, guiones, raya) */
        if (p->t[a] != '\t') continue;
        int rel = 0, x0 = ox + pos_x(p, l, a); (void)tab_w(d, p, &pf, a, (x0 - ox) * 64, l->o1, m->z, &rel);
        if (!rel) continue;
        int x1 = ox + pos_x(p, l, a + 1) - zs(3, m->z), g = l->px / 14 < 1 ? 1 : l->px / 14;
        if (rel == DCR_RAYA) { rect(x0 + zs(2, m->z), by + g, x1 - x0 - zs(2, m->z), g, P_TXT); continue; }
        int paso = rel == DCR_PUNTOS ? zs(5, m->z) : zs(7, m->z); if (paso < 3) paso = 3;
        for (int xx = x0 + zs(3, m->z); xx + (rel == DCR_PUNTOS ? g : paso / 2) <= x1; xx += paso) rect(xx, by - g, rel == DCR_PUNTOS ? g + (g < 2) : paso / 2, g + (rel == DCR_PUNTOS && g < 2), P_TXT);
    }
    if (p->estilo == DCE_CITA) rect(ox + zs(14, m->z), oy + l->y, zs(3, m->z) < 2 ? 2 : zs(3, m->z), l->h, 0x00C4CAD3u);
    uint32_t col = p->estilo == DCE_CITA ? 0x00444A53u : P_TXT;
    for (uint32_t a = l->o0; a < l->o1; ) {
        if (p->t[a] == ' ' || p->t[a] == '\t') { a++; continue; }
        int k = dc_campo(p, a);
        if (k) {                                                         /* SOMA_440_PAGINA: el numero de pagina (o de paginas) */
            uint16_t ff = p->f[a]; const struct dc_atr *at = dc_atr_de(d, ff); char t[12]; campo_txt(k, t);
            int x = ox + pos_x(p, l, a), px = px_de(d, ff, p->estilo, m->z), lleno = px_lleno(d, ff, p->estilo, m->z);
            int bl = by - ((at->fl & DCF_SUP) ? lleno * 35 / 100 : 0) + ((at->fl & DCF_SUB) ? lleno * 15 / 100 : 0);
            uint32_t c = at->color ? (at->color & 0xFFFFFFu) : col;
            if (has_wf()) wf_draw(x, bl, t, sl(t), px, c, fl_de(d, ff, p->estilo), 255);
            if (at->fl & DCF_U) { int g = px / 14 < 1 ? 1 : px / 14; rect(x, bl + g + 1, ox + pos_x(p, l, a + 3) - x, g, c); }
            a += 3; continue;
        }
        int nk = dc_nota_en(p, a);                                       /* SOMA_459_NOTAS: la llamada, su numero arriba */
        if (nk) {
            uint16_t ff = p->f[a]; const struct dc_atr *at = dc_atr_de(d, ff); char t[8]; nota_txt(d, nk - 1, t);
            int x = ox + pos_x(p, l, a), lleno = px_lleno(d, ff, p->estilo, m->z), spx = nota_px(d, ff, p->estilo, m->z);
            uint32_t c = at->color ? (at->color & 0xFFFFFFu) : col;
            if (has_wf()) wf_draw(x, by - lleno * 38 / 100, t, sl(t), spx, c, fl_de(d, ff, p->estilo) & ~WF_ITALIC, 255);
            a += 3; continue;
        }
        int im = dc_img_en(p, a);                                        /* SOMA_445_IMAGENES: apoyada en la base de la linea */
        if (im) {
            if ((uint32_t)im <= d->nimg) {
                int ks = -1; struct dc_pos sa, sb; int elegida = con_sel && img_sel(&ks, 0) && g_cur.p == l->p && (g_cur.o == a || g_anc.o == a) && ks == im - 1;
                int dentro = con_sel && sel(&sa, &sb) && dc_pos_cmp(sa, (struct dc_pos){ l->p, a }) <= 0 && dc_pos_cmp(sb, (struct dc_pos){ l->p, a + 3 }) >= 0;
                int ix = ox + pos_x(p, l, a), iy = by - img_h(&d->img[im - 1], m->z);
                pinta_img(d, im - 1, ix, iy, m->z, elegida, dentro);
                if (con_sel && !g_en_pdf && g_nimgpos < NIMGPOS) { struct imgpos *q = &g_imgpos[g_nimgpos++]; q->x = ix; q->y = iy; q->w = img_w(&d->img[im - 1], m->z); q->h = img_h(&d->img[im - 1], m->z); q->p = l->p; q->o = a; }
            }
            a += 3; continue;
        }
        uint16_t f = p->f[a]; uint32_t e = a; while (e < l->o1 && p->f[e] == f && p->t[e] != ' ' && p->t[e] != '\t' && !dc_campo(p, e) && !dc_img_en(p, e) && !dc_nota_en(p, e)) e = dc_sig(p, e);
        const struct dc_atr *at = dc_atr_de(d, f);
        int x = ox + pos_x(p, l, a);
        int px = px_de(d, f, p->estilo, m->z), lleno = px_lleno(d, f, p->estilo, m->z);
        int bl = by - ((at->fl & DCF_SUP) ? lleno * 35 / 100 : 0) + ((at->fl & DCF_SUB) ? lleno * 15 / 100 : 0);   /* SOMA_431_FORMATO: sup/sub */
        int azul = at->enl && !DCE_ES_INDICE(p->estilo);              /* SOMA_456_INDICE: las lineas del indice, en negro (como Word) */
        uint32_t c = at->color ? (at->color & 0xFFFFFFu) : azul ? 0x000563C1u : col;   /* SOMA_455_VINCULOS: azul y subrayado */
        int cam = (at->ins || at->del) && !g_en_pdf; if (cam) c = cam_color(d, at->del ? at->del : at->ins);   /* SOMA_1060_CAMBIOS */
        if (has_wf()) wf_draw(x, bl, p->t + a, e - a, px, c, fl_de(d, f, p->estilo), 255);
        else font_draw_string((uint32_t)(x < 0 ? 0 : x), (uint32_t)(bl - 10 < 0 ? 0 : bl - 10), p->t + a, c, 1);
        if (at->enl && g_en_pdf && g_npdf_enl < PDFW_ENL && dc_url_segura(dc_url(at->enl))) {   /* en el PDF, una zona que se pulsa */
            uint32_t e2 = e; while (e2 < l->o1 && p->t[e2] == ' ' && e2 + 1 < l->o1 && p->f[e2 + 1] == f) e2++;
            struct pdfw_enl *q = &g_pdf_enl[g_npdf_enl];
            if (g_npdf_enl && g_pdf_enl[g_npdf_enl - 1].url == dc_url(at->enl) && g_pdf_enl[g_npdf_enl - 1].y0 == bl - px && g_pdf_enl[g_npdf_enl - 1].x1 >= x - px) q = &g_pdf_enl[g_npdf_enl - 1];   /* sigue el de antes */
            else { q->x0 = x; q->y0 = bl - px; q->y1 = bl + px / 4 + 1; q->url = dc_url(at->enl); g_npdf_enl++; }
            q->x1 = ox + pos_x(p, l, e2);
        }
        if ((at->fl & (DCF_U | DCF_S)) || azul) {
            uint32_t e2 = e; while (e2 < l->o1 && p->t[e2] == ' ' && e2 + 1 < l->o1 && p->f[e2] == f && p->f[e2 + 1] == f && p->t[e2 + 1] != ' ') e2++;   /* la raya sigue por el espacio entre palabras con el mismo formato */
            int x1 = ox + pos_x(p, l, e2), g = px / 14 < 1 ? 1 : px / 14;
            if ((at->fl & DCF_U) || azul) rect(x, bl + g + 1, x1 - x, g, c);
            if (at->fl & DCF_S) rect(x, bl - px * 3 / 10, x1 - x, g, c);
        }
        a = e;
    }
    if (d->nrev && !g_en_pdf) {                                          /* SOMA_1060_CAMBIOS: lo insertado, subrayado; lo borrado, tachado; el fin de parrafo, su signo; y una raya en el margen */
        int hay = 0, g = l->px / 14 < 1 ? 1 : l->px / 14;
        for (uint32_t a = l->o0; a < l->o1; ) {
            uint16_t f = p->f[a]; uint32_t e = a; while (e < l->o1 && p->f[e] == f) e++;
            const struct dc_atr *at = dc_atr_de(d, f);
            if (at->ins || at->del) {
                int x0 = ox + pos_x(p, l, a), x1 = ox + pos_x(p, l, e); hay = 1;
                if (at->ins) rect(x0, by + g + 2, x1 - x0, g, cam_color(d, at->ins));
                if (at->del) rect(x0, by - l->px * 3 / 10, x1 - x0, g, cam_color(d, at->del));
            }
            a = e;
        }
        if (l->ultima && (p->mins || p->mdel)) {
            int x0 = ox + pos_x(p, l, l->o1) + zs(2, m->z), w = has_wf() ? wf_width("\302\266", 2, l->px, WF_RAW | WF_LIB) : 8; uint32_t c = cam_color(d, p->mdel ? p->mdel : p->mins); hay = 1;
            if (has_wf()) wf_draw(x0, by, "\302\266", 2, l->px, c, WF_RAW | WF_LIB, 255);
            if (p->mdel) rect(x0, by - l->px * 3 / 10, w, g, c); else rect(x0, by + g + 2, w, g, c);
        }
        if (hay) rect(ox - zs(14, m->z), oy + l->y, g < 2 ? 2 : g, l->h, 0x00C62828u);
    }
    if (!g_en_pdf && g_ort_on && ort_sistema()) {                      /* SOMA_454_ORTOGRAFIA: las palabras mal escritas, subrayadas */
        struct dc_pos sa, sb; int haysel = sel(&sa, &sb);
        for (uint32_t o = l->o0, a, b; ort_palabra(d, p, o, l->o1, &a, &b); o = b) {
            if (g_ort_teclea && !haysel && d == D() && g_cur.p == l->p && g_cur.o == b) continue;   /* la que se esta escribiendo */
            if (!ort_mal(p->t + a, b - a)) continue;
            uint32_t bb = b < l->o1 ? b : l->o1;
            int px = px_de(d, p->f[a], p->estilo, m->z), g = px / 7 < 2 ? 2 : px / 7;
            ort_subraya(ox + pos_x(p, l, a), ox + pos_x(p, l, bb), by + g);
        }
    }
}
/* SOMA_444_TABLAS: el sombreado de las celdas (debajo) o sus bordes (encima); sin bordes, en la pantalla, una rejilla de puntos */
static void pinta_celdas(const struct maq *m, int pag, int ox, int oy, int bordes, int hy0, int hy1)   /* hy0..hy1: donde se pueden arrastrar las columnas */
{
    int g = m->z >= 150 ? 2 : 1;
    for (uint32_t k = 0; k < m->ncel; k++) {
        const struct celpx *c = &m->cel[k]; if (c->pag != pag) continue;
        int x = ox + c->x, y = oy + c->y;
        if (!bordes) { if (c->fondo) rect(x, y, c->w, c->h, c->fondo & 0xFFFFFFu); continue; }
        if (hy1 > hy0) {                                              /* el borde derecho de la celda: se arrastra para cambiar el ancho */
            int a = y < hy0 ? hy0 : y, b = y + c->h > hy1 ? hy1 : y + c->h;
            if (b > a && g_nh < MAXH - 300) hit(x + c->w - 3, a, 7, b - a, H_TB_COL, (int)(c->p0 * 64u + c->col));
        }
        if (c->bordes & 16) {
            if (g_en_pdf) continue;
            for (int xx = x; xx < x + c->w; xx += 4) { rect(xx, y, 1, 1, 0x00B8C4D6u); rect(xx, y + c->h - 1, 1, 1, 0x00B8C4D6u); }
            for (int yy = y; yy < y + c->h; yy += 4) { rect(x, yy, 1, 1, 0x00B8C4D6u); rect(x + c->w - 1, yy, 1, 1, 0x00B8C4D6u); }
            continue;
        }
        if (c->bordes & 1) rect(x, y, g, c->h + g, P_TXT);
        if (c->bordes & 2) rect(x + c->w, y, g, c->h + g, P_TXT);
        if (c->bordes & 4) rect(x, y, c->w + g, g, P_TXT);
        if (c->bordes & 8) rect(x, y + c->h, c->w + g, g, P_TXT);
    }
}
/* SOMA_459_NOTAS: las notas del pie de la pagina pag (la raya, el numero y su texto); la que se edita, con su seleccion */
static struct maq g_mz; static int g_mz_ok;
static void pinta_notas(const struct dc_doc *d, const struct maq *m, int pag, int ox, int oy, int clipy0, int clipy1)
{
    uint32_t a = 0; while (a < m->nnt && m->nt[a].pag < pag) a++;
    if (a >= m->nnt || m->nt[a].pag != pag) return;
    int z = m->z, nz = nota_z(z), pantalla = !g_en_pdf && d == DM();
    int g = z >= 150 ? 2 : 1, sy = oy + m->nt[a].y - zs(NOTA_SEP, z) / 2 - 1;
    if (sy >= clipy0 && sy <= clipy1) rect(ox, sy, m->cw / 3, g, P_TXT);
    for (uint32_t k = a; k < m->nnt && m->nt[k].pag == pag; k++) {
        const struct notpx *q = &m->nt[k];
        if (q->k >= d->nnota || !d->nota[q->k]) continue;
        const struct dc_doc *x = d->nota[q->k];
        int ny = oy + q->y; if (ny > clipy1 || ny + q->h < clipy0) continue;
        int activa = pantalla && g_zona == DCZ_N + (int)q->k;
        const struct maq *mm = &g_mz;
        if (!activa || !g_mz_ok) { if (maqueta(&g_mtmp, x, nz, nota_cw(m->cw, z), 0, 0, 1)) continue; mm = &g_mtmp; }
        char t[8]; nota_txt(d, (int)q->k, t);
        int npx = zs(10, z) < 6 ? 6 : zs(10, z), base = ny + (mm->nl ? mm->l[0].asc : npx);
        if (has_wf()) wf_draw(ox + zs(4, z), base - npx * 35 / 100, t, sl(t), npx, P_TXT, WF_RAW | WF_LIB, 255);
        for (uint32_t i = 0; i < mm->nl; i++) pinta_linea(x, mm, &mm->l[i], ox + zs(NOTA_SANG, z), ny, activa);
        if (activa) { int yy = ny - 2; for (int xx = ox - zs(6, z); xx < ox + m->cw + zs(6, z); xx += 6) { rect(xx, yy, 3, 1, K_ACC); rect(xx, yy + q->h + 4, 3, 1, K_ACC); } }
        if (pantalla) { int hy0 = ny < clipy0 ? clipy0 : ny, hy1 = ny + q->h > clipy1 ? clipy1 : ny + q->h; if (hy1 > hy0) hit(ox, hy0, m->cw, hy1 - hy0, H_NOTA, (int)q->k); }
        g_md = d;
    }
}
static void pinta_pagina(const struct dc_doc *d, const struct maq *m, const struct geo *G, int pag, int px, int py, int clipy0, int clipy1, int con_sel)
{
    int ox = px + G->izq, oy = py + G->top[pag ? 1 : 0];             /* SOMA_440_PAGINA */
    g_campo_pag = pag + G->g.inicio; g_campo_tot = m->npag;
    pinta_celdas(m, pag, ox, oy, 0, 0, 0);                            /* SOMA_444_TABLAS */
    for (uint32_t r = 0; r < m->nrep; r++) if (m->rep[r].pag == pag)   /* la fila de encabezado, otra vez */
        for (uint32_t k = m->rep[r].l0; k < m->rep[r].l1 && k < m->nl; k++) pinta_linea(d, m, &m->l[k], ox, oy + m->rep[r].dy, 0);
    /* las lineas de esa pagina (estan en orden) */
    uint32_t lo = 0, hi = m->nl;
    while (lo < hi) { uint32_t mid = (lo + hi) / 2; if (m->l[mid].pag < pag) lo = mid + 1; else hi = mid; }
    for (uint32_t k = lo; k < m->nl && m->l[k].pag == pag; k++) {
        const struct lin *l = &m->l[k];
        if (oy + l->y + l->h < clipy0 || oy + l->y > clipy1) continue;
        pinta_linea(d, m, l, ox, oy, con_sel);
    }
    pinta_celdas(m, pag, ox, oy, 1, clipy0, con_sel && !g_en_pdf ? clipy1 : clipy0);
    if (m->nnt) pinta_notas(d, m, pag, ox, oy, clipy0, clipy1);       /* SOMA_459_NOTAS */
}
/* SOMA_440_PAGINA: el encabezado o pie que se edita, maquetado para su pagina (con sus campos), y donde queda en la pantalla */
static struct maq *MQ(void) { return g_zona >= 0 ? &g_mz : &g_maq; }
static int zona_activa(int z)                                       /* la maquetacion de la zona que se edita, al dia */
{
    if (g_zona < 0) return 0;
    if (g_mz_ok && g_mz.z == (g_zona >= DCZ_N ? nota_z(z) : z) && g_mz.ver == doc_version() && g_mz.doc == g_doc) return 0;   /* SOMA_459_NOTAS: (las notas, a su tamano) */
    struct dc_doc *x = D();
    g_campo_pag = g_zona_pag + g_geo.g.inicio; g_campo_tot = g_maq.npag;
    if (g_zona >= DCZ_N) { if (maqueta(&g_mz, x, nota_z(z), nota_cw(g_geo.cw, z), 0, 0, 1)) { g_mz_ok = 0; return -1; } }   /* SOMA_459_NOTAS */
    else if (maqueta(&g_mz, x, z, g_geo.cw, 0, 0, 1)) { g_mz_ok = 0; return -1; }
    g_mz.ver = doc_version(); g_mz.doc = g_doc; g_mz_ok = 1;
    return 0;
}
static int pagina_x0(void) { return g_px0; }
static int nota_origen(int *ox, int *oy)                            /* SOMA_459_NOTAS: esquina del texto de la nota que se edita (0 si no se ve) */
{
    uint32_t k = (uint32_t)(g_zona - DCZ_N);
    for (uint32_t i = 0; i < g_maq.nnt; i++) if (g_maq.nt[i].k == k) {
        int pg = g_maq.nt[i].pag; g_zona_pag = pg;
        *ox = g_px0 + g_geo.izq + zs(NOTA_SANG, g_z); *oy = g_ay - g_scroll + pag_y(pg) + g_geo.top[pg ? 1 : 0] + g_maq.nt[i].y;
        return 1;
    }
    *ox = g_px0 + g_geo.izq; *oy = g_ay - g_scroll; return 0;
}
static void zona_origen(int pg, int pie, int alto, int *ox, int *oy)  /* esquina del texto del encabezado (o pie) de la pagina pg */
{
    if (g_zona >= DCZ_N) { (void)nota_origen(ox, oy); return; }     /* SOMA_459_NOTAS */
    int py = g_ay - g_scroll + pag_y(pg);
    *ox = pagina_x0() + g_geo.izq;
    *oy = pie ? py + g_geo.H - g_geo.pie - alto : py + g_geo.cab;
}
/* y en pantalla de una linea del cuerpo */
static int lin_y(const struct lin *l) { return g_ay - g_scroll + pag_y(l->pag) + g_geo.top[l->pag ? 1 : 0] + l->y; }
static void cursor_xy(const struct dc_doc *d, int *cx, int *cy, int *chh)
{
    struct maq *m = MQ(); *cx = *cy = *chh = 0;
    if (!m->nl) return;
    g_md = d;
    struct dc_pos c = dc_ajusta(d, g_cur);
    const struct lin *l = &m->l[lin_de(m, c)];
    if (g_zona >= 0) {                                               /* SOMA_440_PAGINA */
        int ox, oy; zona_origen(g_zona_pag, g_zona & 1, m->alto, &ox, &oy);
        *cx = ox + pos_x(&d->p[l->p], l, c.o); *cy = oy + l->y; *chh = l->h;
    } else {
        *cx = g_px0 + g_geo.izq + pos_x(&d->p[l->p], l, c.o);
        *cy = lin_y(l);
        *chh = l->h;
    }
    int t = l->px * 14 / 10;                                         /* SOMA_445_IMAGENES: en una linea alta por una imagen, del alto de la letra */
    if (l->h > t + 4 && l->asc > l->px) { *cy += l->asc - l->px; *chh = t; }
}
/* los encabezados y pies de la pagina pg (atenuados si se edita el cuerpo; la pestana del que se edita) */
static void pinta_zonas(const struct dc_doc *d, const struct geo *G, int npag, int pg, int px, int py, int clip0, int clip1, int pantalla)
{
    for (int pie = 0; pie < 2; pie++) {
        int zi = zona_de(&G->g, pg, pie), activa = pantalla && g_zona == zi;
        const struct dc_doc *x = d->zona[zi];
        if (!x || (dc_zona_vacia(x) && !activa)) continue;
        g_campo_pag = pg + G->g.inicio; g_campo_tot = npag;
        if (maqueta(&g_mtmp, x, G->z, G->cw, 0, 0, 1)) continue;
        int ox = px + G->izq, oy = pie ? py + G->H - G->pie - g_mtmp.alto : py + G->cab;
        pinta_celdas(&g_mtmp, 0, ox, oy, 0, 0, 0);                    /* SOMA_445: las tablas de los encabezados (de Word) */
        for (uint32_t k = 0; k < g_mtmp.nl; k++) { const struct lin *l = &g_mtmp.l[k]; if (oy + l->y + l->h < clip0 || oy + l->y > clip1) continue; pinta_linea(x, &g_mtmp, l, ox, oy, activa && pg == g_zona_pag); }
        pinta_celdas(&g_mtmp, 0, ox, oy, 1, 0, 0);
        if (pantalla && g_zona < 0) fb_fill_rect_alpha(px, oy, G->W, g_mtmp.alto, 0x80FFFFFFu);   /* como en Word: el encabezado, en gris */
    }
}
/* la pestana del encabezado o pie que se edita: una raya de puntos, su nombre y los campos y cerrar */
static void pinta_pestana(int pg, int px, int py)
{
    int pie = g_zona & 1, alto = g_zona_pag == pg ? g_mz.alto : 0;
    if (zona_de(&g_geo.g, pg, pie) != g_zona) return;
    if (g_zona_pag != pg) { const struct dc_doc *x = DM()->zona[g_zona]; g_campo_pag = pg + g_geo.g.inicio; g_campo_tot = g_maq.npag; if (x && !maqueta(&g_mtmp, x, g_z, g_geo.cw, 0, 0, 1)) alto = g_mtmp.alto; }
    int ly = pie ? py + g_geo.H - g_geo.pie - alto - zs(4, g_z) : py + g_geo.cab + alto + zs(4, g_z);
    for (int xx = px; xx < px + g_geo.W; xx += 8) rect(xx, ly, 4, 1, K_ACC);
    const char *nom = g_zona == DCZ_CAB ? "Encabezado" : g_zona == DCZ_PIE ? "Pie de p\303\241gina" : g_zona == DCZ_CAB1 ? "Encabezado de la primera p\303\241gina" : "Pie de la primera p\303\241gina";
    int tw0 = tw(nom, 11, 0) + 16, ty = pie ? ly - 22 : ly + 1;
    fb_fill_rrect_aa(px + 6, ty, tw0, 21, 4, 0xFF000000u | K_ACC); tx(px + 14, ty, 21, nom, 11, 0x00FFFFFFu, 0);
    static const char *const B[3] = { "N.\302\272 de p\303\241gina", "N.\302\272 de p\303\241ginas", "Cerrar" };
    int bx = px + g_geo.W - 6;
    for (int k = 2; k >= 0; k--) {
        int w0 = tw(B[k], 11, 0) + 16; bx -= w0;
        fb_fill_rrect_aa(bx, ty, w0, 21, 4, k == 2 ? 0xFF000000u | K_ACC : 0xFFE8EEF7u); tx(bx + 8, ty, 21, B[k], 11, k == 2 ? 0x00FFFFFFu : 0x00334155u, 0);
        hit(bx, ty, w0, 21, H_ZONA_BTN, ZB_PAG + k); bx -= 4;
    }
}
/* SOMA_440_PAGINA: la maquetacion del cuerpo (con la geometria de su pagina) y la de la zona que se edita, al dia */
static int prepara(int z)
{
    struct dc_doc *d = DM(); if (!d) return -1;
    if (z != g_maq.z || g_maq.ver != doc_version() || g_maq.doc != g_doc || !g_maq.l) {
        if (maq_cuerpo(&g_maq, d, z, &g_geo)) return -1;
        g_maq.ver = doc_version(); g_maq.doc = g_doc; g_mz_ok = 0;
    }
    return zona_activa(z);
}
/* SOMA_934_COMENTARIOS: la columna de los globos, a la derecha de las paginas (si caben; si no, solo el del cursor, encima) */
#define COM_W 250
static int com_hay(void) { struct dc_doc *d = DM(); int t[1]; return d && d->ncom && dc_com_lista(d, t, 0) > 0; }
static int px0_de(int x, int w, int PW)
{
    if (com_hay() && w >= PW + COM_W + 16 + 2 * GAP) return x + (w - PW - COM_W - 16) / 2;
    return x + (w - PW) / 2;
}
static void com_fecha(char *o)                                        /* "2026-12-21T10:30:00Z" */
{
#ifdef WEB_HOST_TEST
    struct rtc_time t = { 2026, 12, 21, 10, 30, 0 };                 /* (las pruebas del anfitrion: una fecha fija) */
#else
    struct rtc_time t; hora_utc(&t);
#endif
    uint32_t v[6] = { t.year, t.month, t.day, t.hour, t.min, t.sec }; int an[6] = { 4, 2, 2, 2, 2, 2 }; const char sep[6] = { '-', '-', 'T', ':', ':', 'Z' };
    int k = 0; for (int i = 0; i < 6; i++) { for (int q = an[i] - 1; q >= 0; q--) { uint32_t d = v[i]; for (int z = 0; z < q; z++) d /= 10; o[k++] = (char)('0' + d % 10); } o[k++] = sep[i]; }
    o[k] = 0;
}
/* el texto de un globo, en lineas de w (como mucho maxl; la ultima, con "..." si no cabe); devuelve cuantas. y < 0: solo cuenta */
static int com_lineas(int x, int y, int w, const char *t, uint32_t n, int px, uint32_t col, int maxl)
{
    char ln[260]; int nl = 0; uint32_t i = 0;
    while (i < n && nl < maxl) {
        uint32_t k = 0, ult_esp = 0, j = i; int hay_esp = 0;
        while (j < n && t[j] != '\n' && k + 4 < sizeof ln) {
            ln[k] = t[j] == '\t' ? ' ' : t[j]; ln[k + 1] = 0;
            if (k && tw(ln, px, 0) > w) break;
            if (t[j] == ' ') { ult_esp = k; hay_esp = 1; }
            k++; j++;
        }
        if (j < n && t[j] != '\n' && hay_esp && ult_esp) { j = i + ult_esp + 1; k = ult_esp; }   /* se parte por el ultimo espacio */
        while (k && ((uint8_t)ln[k - 1] & 0xC0) == 0xC0) k--;           /* sin dejar media letra */
        ln[k] = 0;
        int mas = j < n && nl + 1 == maxl;
        if (mas) { while (k && tw(ln, px, 0) + tw("\342\200\246", px, 0) > w) { k--; while (k && ((uint8_t)ln[k] & 0xC0) == 0x80) k--; ln[k] = 0; } cat(ln, "\342\200\246", sizeof ln); }
        if (y >= 0) tx(x, y + nl * (px + 5), px + 5, ln, px, col, 0);
        nl++;
        i = j; if (i < n && t[i] == '\n') i++;
    }
    return nl ? nl : 1;
}
static int com_globo(const struct dc_doc *d, int k, int bx, int by, int bw, int dibuja)   /* su alto */
{
    const struct dc_com *c = &d->com[k]; int act = k + 1 == g_com_act;
    int pad = 10, h;
    if (c->hecho && !act) h = 30;
    else h = pad + 18 + com_lineas(0, -1, bw - 2 * pad, c->t, c->n, 12, 0, act ? 12 : 4) * 17 + pad + (act ? 30 : 0);
    if (!dibuja) return h;
    fb_fill_rrect_aa(bx, by, bw, h, 8, act ? 0xFF2F6FDEu : 0xFFD5DAE1u);
    fb_fill_rrect_aa(bx + 1 + act, by + 1 + act, bw - 2 - 2 * act, h - 2 - 2 * act, 7, c->hecho ? 0xFFF4F5F7u : 0xFFFFFFFFu);
    hit(bx, by, bw, h, H_COM, k);
    const char *au = c->autor[0] ? c->autor : "T\303\272";
    if (c->hecho && !act) {
        char r[96]; cpy(r, "\342\234\223 Resuelto \302\267 ", sizeof r); cat(r, au, sizeof r);
        txc(bx + pad, by, bw - 2 * pad, h, r, 12, 0x00707A88u, 0);
        return h;
    }
    txc(bx + pad, by + pad, bw - 2 * pad - 70, 16, au, 12, 0x00202630u, WF_BOLD);
    if (c->fecha[0] >= '0' && c->fecha[0] <= '9' && sl(c->fecha) >= 10) {   /* "dd/mm/aaaa" */
        char f[12] = { c->fecha[8], c->fecha[9], '/', c->fecha[5], c->fecha[6], '/', c->fecha[0], c->fecha[1], c->fecha[2], c->fecha[3], 0, 0 };
        tx(bx + bw - pad - tw(f, 11, 0), by + pad, 16, f, 11, 0x00808894u, 0);
    }
    fb_set_clip(bx + pad, by + pad + 18, bw - 2 * pad, h - 2 * pad - 18);
    com_lineas(bx + pad, by + pad + 18, bw - 2 * pad, c->t, c->n, 12, c->hecho ? 0x00707A88u : 0x00303640u, act ? 12 : 4);
    fb_reset_clip();
    if (act) {                                                         /* Editar, Resolver (o Reabrir) y Borrar */
        static const char *const B[3] = { "Editar", "Resolver", "Borrar" };
        int x0 = bx + pad, yb = by + h - pad - 24;
        for (int b = 0; b < 3; b++) {
            const char *t = b == 1 && c->hecho ? "Reabrir" : B[b]; int wb = tw(t, 12, 0) + 18;
            fb_fill_rrect_aa(x0, yb, wb, 24, 6, b == 2 ? 0xFFFCE8E8u : 0xFFEAF1FCu);
            tx(x0 + 9, yb, 24, t, 12, b == 2 ? 0x00B42318u : 0x001F4FAAu, 0);
            hit(x0, yb, wb, 24, H_COM_BTN, k * 4 + b);
            x0 += wb + 6;
        }
    }
    return h;
}
static void com_panel(int x, int y, int w, int h, int PW)
{
    struct dc_doc *d = DM(); if (!d || !g_ncom_vis) return;
    int bx = g_px0 + PW + 16, bw = x + w - 12 - bx; if (bw > COM_W) bw = COM_W;
    int solo_act = bw < 170;
    if (solo_act) { bw = COM_W < w - 24 ? COM_W : w - 24; bx = x + w - bw - 16; }
    for (int i = 1; i < g_ncom_vis; i++) for (int j = i; j > 0 && g_com_y[j] < g_com_y[j - 1]; j--) { int t = g_com_y[j]; g_com_y[j] = g_com_y[j - 1]; g_com_y[j - 1] = t; t = g_com_k[j]; g_com_k[j] = g_com_k[j - 1]; g_com_k[j - 1] = t; }
    int ult = y + 6;
    for (int i = 0; i < g_ncom_vis; i++) {
        int k = g_com_k[i]; if (k < 0 || (uint32_t)k >= d->ncom) continue;
        int act = k + 1 == g_com_act;
        if (solo_act && !act) continue;
        int gh = com_globo(d, k, bx, 0, bw, 0), gy = g_com_y[i] - 4 < ult ? ult : g_com_y[i] - 4;
        if (gy > y + h) break;
        if (act && !solo_act) rect(g_px0 + PW, g_com_y[i] + 9, bx - g_px0 - PW, 1, 0x002F6FDEu);   /* del texto a su globo */
        com_globo(d, k, bx, gy, bw, 1);
        ult = gy + gh + 8;
    }
}
static void pinta_documento(int x, int y, int w, int h, int focused)
{
    struct dc_doc *d = DM();
    rect(x, y, w, h, K_DESK);
    g_ax = x; g_ay = y; g_aw = w; g_ah = h;
    struct dc_pag pg0; dc_pag_de(d, &pg0);
    int z = g_zoom; while (z > 30 && tw_px(pg0.ancho, z) + 2 * GAP > w) z -= 5;   /* SOMA_440_PAGINA: la pagina, entera a lo ancho */
    g_z = z;
    if (prepara(z)) { tx(x + 20, y + 20, 30, "Sin memoria para maquetar el documento.", 14, K_RED, 0); return; }
    int PH = g_geo.H, PW = g_geo.W;
    int total = pag_y(g_maq.npag);
    /* el cursor a la vista */
    if (g_seguir) {
        g_seguir = 0;
        int cx, cy, chh; g_px0 = px0_de(x, w, PW); int sy = g_scroll;   /* SOMA_934: con sitio para los globos */ g_scroll = 0; cursor_xy(D(), &cx, &cy, &chh); g_scroll = sy;
        int top = cy - y;
        if (top - 40 < g_scroll) g_scroll = top - 40;
        if (top + chh + 40 > g_scroll + h) g_scroll = top + chh + 40 - h;
    }
    if (g_scroll > total - h) g_scroll = total - h;
    if (g_scroll < 0) g_scroll = 0;
    g_px0 = px0_de(x, w, PW);                                         /* SOMA_934_COMENTARIOS */
    g_ncom_vis = 0; g_com_act = g_zona < 0 && com_hay() ? dc_com_en(DM(), g_cur) : 0;
    { struct dc_pos sa, sb; if (g_com_act && sel(&sa, &sb) && dc_com_en(DM(), sa) != g_com_act) g_com_act = 0; }
    fb_set_clip(x, y, w, h);
    for (int pg = 0; pg < g_maq.npag; pg++) {
        int py = y - g_scroll + pag_y(pg);
        if (py > y + h) break;
        if (py + PH < y) continue;
        fb_draw_shadow(g_px0, py, PW, PH, 2, 10, 3, 0x55000000u);
        rect(g_px0, py, PW, PH, 0x00FFFFFFu);
        { int hy0 = py < y ? y : py, hy1 = py + PH > y + h ? y + h : py + PH; if (hy1 > hy0) hit(g_px0, hy0, PW, hy1 - hy0, H_PAG, pg); }   /* SOMA_439_PARRAFO: solo lo que se ve (una pagina subida no tapa la barra) */
        pinta_zonas(d, &g_geo, g_maq.npag, pg, g_px0, py, y, y + h, 1);  /* SOMA_440_PAGINA */
        pinta_pagina(d, &g_maq, &g_geo, pg, g_px0, py, y, y + h, g_zona < 0);
        if (g_zona >= 0 && g_zona < DCZ_N) {                           /* editando el encabezado: el cuerpo, en gris (SOMA_459_NOTAS: una nota, no) */
            int k = pg ? 1 : 0; fb_fill_rect_alpha(g_px0, py + g_geo.top[k], PW, g_geo.bot[k] - g_geo.top[k], 0x80FFFFFFu);
            pinta_pestana(pg, g_px0, py);
        }
    }
    com_panel(x, y, w, h, PW);                                       /* SOMA_934_COMENTARIOS: los globos */
    /* cursor (sin foco, gris) */
    { int cx, cy, chh; cursor_xy(D(), &cx, &cy, &chh); if (chh) rect(cx, cy + 1, g_z >= 150 ? 2 : 1 + (g_z >= 100), chh - 2, focused ? 0x00101010u : 0x00A0A0A0u); }
    /* barra de desplazamiento */
    if (total > h) {
        int bh = h * h / total; if (bh < 30) bh = 30;
        int by = y + (int)((int64_t)(h - bh) * g_scroll / (total - h));
        fb_fill_rrect_aa(x + w - 9, by, 6, bh, 3, 0x66FFFFFFu);
        hit(x + w - 14, y, 14, h, H_VBAR, 0);
    }
    fb_reset_clip();
}

/* ---------------------------------------------------------------- PDF */
static uint8_t *doc_gui_pdf_(const struct dc_doc *d, const char *titulo, uint32_t *n, int *paginas);
/* SOMA_456_INDICE: las paginas de las lineas de los indices de d, como salen en el PDF (la maquetacion a 192 ppp); dos vueltas por si
 * un numero mas largo mueve algo. Devuelve cuantas cambio */
static int indice_numeros(struct dc_doc *d)
{
    int hay = 0; for (uint32_t p = 0; p < d->np; p++) if (DCE_ES_INDICE(d->p[p].estilo)) { hay = 1; break; }
    if (!hay) return 0;
    const struct dc_doc *md0 = g_md; int cp = g_campo_pag, ct = g_campo_tot, enp = g_en_pdf, cambios = 0;
    for (int vuelta = 0; vuelta < 2; vuelta++) {
        struct maq m; memset(&m, 0, sizeof m); struct geo G; g_en_pdf = 1;
        if (maq_cuerpo(&m, d, 200, &G)) { maq_libera(&m); break; }
        uint32_t *pag = (uint32_t *)kmalloc((d->np + 1) * 4u);
        if (!pag) { maq_libera(&m); break; }
        for (uint32_t p = 0; p < d->np; p++) pag[p] = (m.l0[p] < m.nl ? (uint32_t)m.l[m.l0[p]].pag : 0) + G.g.inicio;
        maq_libera(&m);
        int c = 0;
        for (uint32_t p = 0; p < d->np; p++) {
            if (!DCE_ES_INDICE(d->p[p].estilo) || (p && DCE_ES_INDICE(d->p[p - 1].estilo))) continue;
            c += dc_indice_paginas(d, p, pag);
        }
        kfree(pag); cambios += c;
        if (!c) break;
    }
    g_md = md0; g_campo_pag = cp; g_campo_tot = ct; g_en_pdf = enp; g_mz_ok = 0;
    return cambios;
}
uint8_t *doc_gui_pdf(const struct dc_doc *d, const char *titulo, uint32_t *n, int *paginas)
{
    *n = 0; if (paginas) *paginas = 0;
    if (dc_cam_hay(d)) { struct dc_doc c; if (!dc_final(&c, d)) { uint8_t *r = doc_gui_pdf(&c, titulo, n, paginas); dc_libera(&c); return r; } }   /* SOMA_1060_CAMBIOS: como queda al aceptarlos */
    {   /* SOMA_456_INDICE: con un indice, se imprime una copia con sus paginas al dia (el documento no se toca) */
        int hay = 0; for (uint32_t p = 0; p < d->np; p++) if (DCE_ES_INDICE(d->p[p].estilo)) { hay = 1; break; }
        if (hay) {
            struct dc_doc c;
            if (!dc_copia(&c, d)) { indice_numeros(&c); uint8_t *r = doc_gui_pdf_(&c, titulo, n, paginas); dc_libera(&c); return r; }
        }
    }
    return doc_gui_pdf_(d, titulo, n, paginas);
}
static uint8_t *doc_gui_pdf_(const struct dc_doc *d, const char *titulo, uint32_t *n, int *paginas)
{
    *n = 0; if (paginas) *paginas = 0;
    const struct dc_doc *md0 = g_md;                                 /* SOMA_431_FORMATO: se mide este; luego, el de la pantalla */
    int cp = g_campo_pag, ct = g_campo_tot;
    struct maq m; memset(&m, 0, sizeof m); struct geo G;
    int z = 200;                                                      /* 192 ppp */
    g_en_pdf = 1;
    if (maq_cuerpo(&m, d, z, &G)) { maq_libera(&m); g_md = md0; g_en_pdf = 0; return 0; }
    int W = G.W, H = G.H;
    uint32_t *px = (uint32_t *)kmalloc((size_t)W * (size_t)H * 4u);
    struct pdfw *pdf = pdfw_new(titulo, "SOMA Documentos");
    int ok = px && pdf;
    for (int pg = 0; ok && pg < m.npag; pg++) {
        fb_target_begin(px, (uint32_t)W, (uint32_t)H);
        fb_fill_rect(0, 0, (uint32_t)W, (uint32_t)H, 0x00FFFFFFu);
        g_npdf_enl = 0;                                                   /* SOMA_455_VINCULOS: los vinculos de esta pagina */
        pinta_zonas(d, &G, m.npag, pg, 0, 0, 0, H, 0);                  /* SOMA_440_PAGINA: el encabezado y el pie, con sus campos */
        pinta_pagina(d, &m, &G, pg, 0, 0, 0, H, 0);
        fb_target_end();
        for (int i = 0; i < W * H; i++) px[i] |= 0xFF000000u;
        if (pdfw_page_enl(pdf, px, W, H, (G.g.ancho + 10) / 20, (G.g.alto + 10) / 20, g_pdf_enl, g_npdf_enl) != 0) ok = 0;   /* en puntos */
    }
    if (paginas) *paginas = m.npag;
    maq_libera(&m); g_md = md0; g_campo_pag = cp; g_campo_tot = ct; g_mz_ok = 0; g_en_pdf = 0;
    if (px) kfree(px);
    if (!ok) { if (pdf) pdfw_free(pdf); return 0; }
    return pdfw_finish(pdf, n);
}

/* ---------------------------------------------------------------- documento actual */
static void guarda_vista(void) { if (g_doc >= 0 && g_doc < DOC_ABIERTOS) { g_vista[g_doc].cur = g_cur; g_vista[g_doc].anc = g_anc; g_vista[g_doc].scroll = g_scroll; } }
static void sale_zona(void);
static void pon_doc(int i)
{
    if (i == g_doc) return;
    sale_zona();                                                    /* SOMA_440_PAGINA */
    guarda_vista(); g_doc = i;
    if (i >= 0 && i < DOC_ABIERTOS) { g_cur = g_vista[i].cur; g_anc = g_vista[i].anc; g_scroll = g_vista[i].scroll; }
    g_fmt_ok = 0; g_xdeseado = -1; ++g_ver;
}
static int asegura_doc(void)
{
    int a = doc_actual();
    if (a < 0) { a = doc_nuevo(0); if (a < 0) return -1; memset(&g_vista[a], 0, sizeof g_vista[a]); }
    if (a != g_doc) pon_doc(a);
    struct dc_doc *d = D(); if (!d) return -1;
    g_md = d;                                                       /* SOMA_431_FORMATO */
    g_cur = dc_ajusta(d, g_cur); g_anc = dc_ajusta(d, g_anc);
    /* la orden `documento` (o el agente) puede haber cambiado el documento desde el ultimo pintado: la maquetacion, al dia */
    if (g_maq.l && prepara(g_z)) { maq_libera(&g_maq); g_mz_ok = 0; }
    g_md = d;
    return 0;
}
void doc_gui_init(void)
{
    if (g_init) return;
    g_init = 1; memset(g_vista, 0, sizeof g_vista);
    tf_init(&g_tbarra, g_bbarra, sizeof g_bbarra, 0); tf_init(&g_tbarra2, g_bbarra2, sizeof g_bbarra2, 0);
}
static uint32_t sel_ver930(void);   /* SOMA_930_GRABADORA: el cuadro de abrir/guardar cuenta en la version */
uint32_t doc_gui_version(void) { return sel_ver930() + g_ver + doc_version() * 7u + doc_ia_version() * 13u + (g_maqv ? layout_version() * 17u : 0); }   /* SOMA_457_MAQUETA */
int doc_gui_tick(void)
{
    int r = 0;
    if (g_msg[0] && timer_get_uptime_ms() - g_msg_t > (g_msg_err ? 12000u : 6000u)) { g_msg[0] = 0; r = 1; }
    if (doc_version() != g_ver_doc) { g_ver_doc = doc_version(); r = 1; }
    if (doc_ia_version() != g_ia_ver_vista) { g_ia_ver_vista = doc_ia_version(); r = 1; }
    if (g_ort_pend && timer_get_uptime_ms() - g_ort_cuenta_ms >= 700) r = 1;
    if (g_maqv && layout_version() != g_maqv_ver) r = 1;              /* SOMA_457_MAQUETA: el motor o el agente han dicho algo */   /* SOMA_454_ORTOGRAFIA: toca contar las faltas */
    if (r) ++g_ver;
    return r;
}

/* ---------------------------------------------------------------- editar */
static int g_tipo_paso;
static void cambio(void) { doc_toca(g_doc); g_seguir = 1; g_xdeseado = -1; ++g_ver; }
static void paso(int tipo) { doc_paso(g_doc, tipo); g_tipo_paso = tipo; }
static void mueve_a(struct dc_pos x, int extiende) { g_ort_teclea = 0; g_cur = dc_ajusta(D(), x); if (!extiende) g_anc = g_cur; g_fmt_ok = 0; g_seguir = 1; ++g_ver; }
static int borra_sel(void)
{
    struct dc_pos a, b; if (!sel(&a, &b)) return 0;
    g_cur = g_anc = dc_borra(D(), a, b);
    return 1;
}
/* SOMA_455_VINCULOS: la direccion o el correo que acaba en (p, fin) se convierte en vinculo (como Word): "www.algo.es", "http://...",
 * "https://...", "nombre@dominio.es"; sin los signos del final ni lo que ya es un vinculo ni la letra de maquina. Es un paso aparte: Ctrl+Z
 * deja el texto como se escribio */
static void auto_vinculo(uint32_t pi, uint32_t fin)
{
    struct dc_doc *d = D(); if (pi >= d->np) return;
    const struct dc_par *p = &d->p[pi]; if (fin > p->n) return;
    uint32_t a = fin; while (a > 0 && p->t[a - 1] != ' ' && p->t[a - 1] != '\t' && fin - a < DC_URL_MAX) a--;
    uint32_t b = fin; while (b > a && (p->t[b - 1] == '.' || p->t[b - 1] == ',' || p->t[b - 1] == ';' || p->t[b - 1] == ':' || p->t[b - 1] == ')' || p->t[b - 1] == '!' || p->t[b - 1] == '?' || p->t[b - 1] == '"' || p->t[b - 1] == '\'')) b--;
    while (a < b && (p->t[a] == '(' || p->t[a] == '"' || p->t[a] == '\'' || (uint8_t)p->t[a] == 0xC2)) { if ((uint8_t)p->t[a] == 0xC2) a++; a++; }   /* ( " ' y las comillas latinas */
    if (b <= a || b - a < 5) return;
    const char *t = p->t + a; uint32_t n = b - a;
    int web = (n > 7 && (t[0] | 32) == 'h' && ((t[1] | 32) == 't') && ((t[2] | 32) == 't') && ((t[3] | 32) == 'p') && (t[4] == ':' || ((t[4] | 32) == 's' && t[5] == ':')))
              || (n > 4 && (t[0] | 32) == 'w' && (t[1] | 32) == 'w' && (t[2] | 32) == 'w' && t[3] == '.');
    int arroba = 0, punto_tras = 0; for (uint32_t i = 0; i < n; i++) { if (t[i] == '@') arroba++; else if (t[i] == '.' && arroba == 1 && i + 1 < n) punto_tras = 1; }
    int correo = !web && arroba == 1 && punto_tras && t[0] != '@';
    if (!web && !correo) return;
    for (uint32_t i = a; i < b; i++) { const struct dc_atr *x = dc_atr_de(d, p->f[i]); if (x->enl || x->fuente == DCL_MONO) return; if (dc_campo(p, i) || dc_img_en(p, i)) return; }
    char u[DC_URL_MAX + 1]; if (!dc_url_normal(t, n, u, sizeof u)) return;
    uint16_t id = dc_url_id(u, sl(u)); if (!id) return;
    paso(0);
    struct dc_pos x0 = { pi, a }, x1 = { pi, b };
    dc_pon(d, x0, x1, DCC_ENL, id);
    g_fmt_ok = 0;
}
static void escribe(const char *s, uint32_t n)
{
    struct dc_doc *d = D(); struct dc_pos a, b;
    int haysel = sel(&a, &b);
    int espacio = n == 1 && (s[0] == ' ' || s[0] == '\t');
    paso(haysel ? 0 : 100 + g_racha);
    if (espacio) g_racha++;                                           /* la palabra siguiente es otro paso */
    uint16_t f = g_fmt_ok ? dc_atr_id(d, &g_fmt) : dc_formato_en(d, haysel ? a : g_cur);
    if (dc_atr_de(d, f)->enl) {                                       /* SOMA_455_VINCULOS: escribir detras de un vinculo no lo alarga (dentro, si) */
        struct dc_pos x = haysel ? a : g_cur; const struct dc_par *q = &d->p[x.p];
        if (x.o >= q->n || dc_atr_de(d, q->f[x.o])->enl != dc_atr_de(d, f)->enl || haysel) { struct dc_atr z = *dc_atr_de(d, f); z.enl = 0; f = dc_atr_id(d, &z); }
    }
    if (haysel) borra_sel();
    g_cur = g_anc = dc_inserta(d, g_cur, s, n, f);
    { uint32_t i = 0, c = 0; while (i < n) c = or_utf8(s, n, &i); g_ort_teclea = or_es_letra(c); }   /* SOMA_454_ORTOGRAFIA */
    if (espacio && !haysel) auto_vinculo(g_cur.p, g_cur.o - 1);      /* SOMA_455_VINCULOS: www... o un correo, al pasar de palabra */
    cambio();
}
static void intro(void)
{
    struct dc_doc *d = D();
    { struct dc_pos a, b; if (!sel(&a, &b)) auto_vinculo(g_cur.p, g_cur.o); }   /* SOMA_455_VINCULOS */
    paso(0); g_racha++;
    borra_sel();
    g_cur = g_anc = dc_parte(d, g_cur);
    if (g_fmt_ok && !d->p[g_cur.p].n) d->p[g_cur.p].fm = dc_atr_id(d, &g_fmt);   /* SOMA_431_FORMATO: lo pendiente sigue en la linea nueva */
    cambio();
}
static void borra(int adelante)
{
    struct dc_doc *d = D();
    struct dc_pos a, b;
    if (sel(&a, &b)) { paso(0); borra_sel(); g_racha++; cambio(); return; }
    struct dc_pos c = g_cur;
    if (d->marcar) {                                                    /* SOMA_1060_CAMBIOS: lo que ya esta borrado se pasa de largo */
        if (!adelante) { while (c.o && dc_borrado(d, &d->p[c.p], dc_ant(&d->p[c.p], c.o))) c.o = dc_ant(&d->p[c.p], c.o); }
        else while (dc_borrado(d, &d->p[c.p], c.o)) c.o = dc_sig(&d->p[c.p], c.o);
        g_cur = g_anc = c;
    }
    if (!adelante) {
        if (c.o == 0) {
            if (d->p[c.p].estilo != DCE_NORMAL && (d->p[c.p].estilo == DCE_VINETA || d->p[c.p].estilo == DCE_NUMERADA || d->p[c.p].estilo == DCE_CITA)) { paso(0); d->p[c.p].estilo = DCE_NORMAL; cambio(); return; }   /* Retroceso al principio de un elemento: deja de serlo */
            if (c.p == 0) return;
            struct dc_pos x = { c.p - 1, d->p[c.p - 1].n };
            if (d->marcar && d->p[x.p].mdel) { mueve_a(x, 0); return; }   /* SOMA_1060: ya estaba borrado */
            paso(0); g_cur = g_anc = dc_borra(d, x, c); cambio(); return;
        }
        struct dc_pos x = { c.p, dc_ant(&d->p[c.p], c.o) };
        paso(1); g_cur = g_anc = dc_borra(d, x, c); cambio(); return;
    }
    struct dc_pos x;
    if (c.o >= d->p[c.p].n) { if (c.p + 1 >= d->np) return; x.p = c.p + 1; x.o = 0; if (d->marcar && d->p[c.p].mdel) { mueve_a(x, 0); return; } paso(0); }
    else { x.p = c.p; x.o = dc_sig(&d->p[c.p], c.o); paso(2); }
    { uint32_t n0 = d->p[c.p].n, np0 = d->np; g_cur = g_anc = dc_borra(d, c, x); if (d->marcar && d->np == np0 && d->p[c.p].n == n0) g_cur = g_anc = x; }   /* SOMA_1060: marcado, el cursor pasa detras */
    cambio();
}
static void palabra_en(struct dc_pos x, struct dc_pos *a, struct dc_pos *b);
/* SOMA_431_FORMATO: sin seleccion, lo pendiente para lo que se escriba (en un parrafo vacio, su marca: se queda aunque se salga) */
static struct dc_atr fmt_actual(void) { return g_fmt_ok ? g_fmt : *dc_atr_de(D(), dc_formato_en(D(), g_cur)); }
static void pendiente(const struct dc_atr *x)
{
    struct dc_doc *d = D(); struct dc_par *p = &d->p[g_cur.p];
    if (!p->n) { paso(0); dc_aplica(d, g_cur, g_cur, x); g_fmt_ok = 0; cambio(); return; }
    g_fmt = *x; dc_atr_norma(&g_fmt); g_fmt_ok = 1; ++g_ver;
}
static void formato(uint8_t mask)
{
    struct dc_doc *d = D(); struct dc_pos a, b;
    if (!sel(&a, &b)) {                                               /* sin seleccion: vale para lo que se escriba */
        struct dc_atr x = fmt_actual();
        if (x.fl & mask) x.fl &= (uint8_t)~mask; else { x.fl |= mask; if (mask & DCF_SUP) x.fl &= (uint8_t)~DCF_SUB; if (mask & DCF_SUB) x.fl &= (uint8_t)~DCF_SUP; }
        pendiente(&x); return;
    }
    int on = !dc_tiene(d, a, b, mask);
    paso(0);
    if (dc_formato(d, a, b, mask, on)) cambio();
}
static void pon_campo(int campo, uint32_t v)                       /* fuente, tamano, color, resaltado */
{
    struct dc_doc *d = D(); struct dc_pos a, b;
    if (campo == DCC_COLOR && v) g_ult_color = v & 0xFFFFFFu;
    if (campo == DCC_FONDO && v) g_ult_fondo = v & 0xFFFFFFu;
    if (!sel(&a, &b)) { struct dc_atr x = fmt_actual(); dc_atr_campo(&x, campo, v); pendiente(&x); return; }
    paso(0);
    if (dc_pon(d, a, b, campo, v)) cambio();
}
static const uint16_t TAMS[] = { 16, 18, 20, 21, 22, 24, 28, 32, 36, 40, 44, 48, 52, 56, 72, 96, 144 };   /* medios puntos: 8 9 10 10,5 11 12 14 ... 72 */
#define NTAMS ((int)(sizeof TAMS / sizeof TAMS[0]))
static int tam_estilo(int estilo) { return EST[estilo < DCE_N ? estilo : 0].px * 3 / 2; }   /* el del estilo, en medios puntos */
static void crece(int dir)                                         /* A+ / A-: al siguiente tamano de la lista */
{
    struct dc_doc *d = D(); struct dc_pos a, b; int hs = sel(&a, &b);
    struct dc_atr x; if (hs) dc_atr_rango(d, a, b, &x); else x = fmt_actual();
    int t = x.tam ? x.tam : tam_estilo(d->p[(hs ? a : g_cur).p].estilo), n = t;
    if (dir > 0) { n = t + 2; for (int k = 0; k < NTAMS; ++k) if (TAMS[k] > t) { n = TAMS[k]; break; } }
    else { n = t - 2; for (int k = NTAMS - 1; k >= 0; --k) if (TAMS[k] < t) { n = TAMS[k]; break; } }
    if (n < (int)DC_TAM_MIN) n = DC_TAM_MIN;
    if (n > (int)DC_TAM_MAX) n = DC_TAM_MAX;
    pon_campo(DCC_TAM, (uint32_t)n);
}
static void quita_formato(void)
{
    struct dc_doc *d = D(); struct dc_pos a, b; struct dc_atr cero; memset(&cero, 0, sizeof cero);
    if (!sel(&a, &b)) { pendiente(&cero); return; }
    paso(0);
    if (dc_aplica(d, a, b, &cero)) cambio();
}
static void brocha(void)                                           /* copia el formato; se pega al elegir texto (Esc lo deja) */
{
    if (g_brocha_on) { g_brocha_on = 0; ++g_ver; return; }
    struct dc_doc *d = D(); struct dc_pos a, b;
    if (sel(&a, &b)) dc_atr_rango(d, a, b, &g_brocha); else g_brocha = fmt_actual();
    g_brocha_on = 1; avisa("Brocha: elige el texto que quieres con este formato (Esc para dejarlo).");
}
/* ---------------------------------------------------------------- SOMA_439_PARRAFO: formato de parrafo */
static void pars(uint32_t *pa, uint32_t *pb) { struct dc_pos a, b; sel(&a, &b); *pa = a.p; *pb = b.p; }
static struct dc_pfmt pf_actual(void) { struct dc_pfmt f; dc_pfmt_efectivo(&D()->p[g_cur.p], &f); return f; }
static void pf_pon(int campo, int32_t v) { uint32_t a, b; pars(&a, &b); paso(0); if (dc_pfmt_pon(D(), a, b, campo, v)) cambio(); }
static void pf_inter(int modo, int32_t v) { uint32_t a, b; pars(&a, &b); paso(0); if (dc_pfmt_inter(D(), a, b, modo, v)) cambio(); }
static void pf_marca(uint8_t m) { uint32_t a, b; pars(&a, &b); int on = !(pf_actual().marcas & m); paso(0); if (dc_pfmt_marca(D(), a, b, m, on)) cambio(); }
static void sangria(int dir)                                       /* a la tabulacion por defecto siguiente o anterior (1,25 cm) */
{
    struct dc_doc *d = D(); uint32_t a, b; pars(&a, &b); paso(0); int r = 0;
    for (uint32_t i = a; i <= b && i < d->np; i++) {
        struct dc_pfmt f; dc_pfmt_efectivo(&d->p[i], &f);
        int32_t v = dir > 0 ? (f.izq / DC_TAB_DEF + 1) * DC_TAB_DEF : ((f.izq + DC_TAB_DEF - 1) / DC_TAB_DEF - 1) * DC_TAB_DEF;
        if (v < 0) v = 0;
        r |= dc_pfmt_pon(d, i, i, DCP_IZQ, v);
    }
    if (r) cambio();
}
static void salto_pagina(void)                                     /* Ctrl+Intro: lo que sigue, en una pagina nueva */
{
    if (g_zona >= 0) { avisa(g_zona >= DCZ_N ? "En una nota no hay saltos de p\303\241gina." : "En el encabezado y en el pie no hay saltos de p\303\241gina."); return; }   /* SOMA_440_PAGINA, SOMA_459_NOTAS */
    struct dc_doc *d = D(); paso(0); g_racha++;
    borra_sel();
    g_cur = g_anc = dc_parte(d, g_cur);
    dc_pfmt_marca(d, g_cur.p, g_cur.p, DCM_SALTO, 1);
    cambio(); avisa("Salto de p\303\241gina.");
}
static int cm100(int32_t tw) { return (int)((tw * 100 + (tw >= 0 ? 283 : -283)) / 567); }   /* twips -> centesimas de cm */
static int32_t de_cm100(int v) { return (int32_t)((v * 567 + (v >= 0 ? 50 : -50)) / 100); }
static void cm_txt(char *t, int max, int32_t tw)                   /* "1,25 cm" */
{
    int v = cm100(tw); t[0] = 0; if (v < 0) { cat(t, "\342\210\222", max); v = -v; }
    num(t, max, v / 100); cat(t, ",", max); char c[3] = { (char)('0' + v / 10 % 10), (char)('0' + v % 10), 0 }; cat(t, c, max); cat(t, " cm", max);
}
static void pt_txt(char *t, int max, int32_t tw) { t[0] = 0; num(t, max, tw / 20); if (tw % 20 >= 10) cat(t, ",5", max); cat(t, " pt", max); }
/* una accion del panel de parrafo */
static void pf_accion(int a)
{
    struct dc_pfmt f = pf_actual();
    switch (a) {
    case A_PF_IZQ_M: case A_PF_IZQ_P: { int v = cm100(f.izq) + (a == A_PF_IZQ_P ? 25 : -25); pf_pon(DCP_IZQ, de_cm100(v)); return; }
    case A_PF_DER_M: case A_PF_DER_P: { int v = cm100(f.der) + (a == A_PF_DER_P ? 25 : -25); pf_pon(DCP_DER, de_cm100(v)); return; }
    case A_PF_ESP0: pf_pon(DCP_PRI, 0); return;
    case A_PF_ESP1: pf_pon(DCP_PRI, f.pri > 0 ? f.pri : f.pri < 0 ? -f.pri : 709); return;
    case A_PF_ESP2: pf_pon(DCP_PRI, f.pri < 0 ? f.pri : f.pri > 0 ? -f.pri : -709); return;
    case A_PF_PRI_M: case A_PF_PRI_P: {
        int sig = f.pri < 0 ? -1 : 1; int v = cm100(f.pri < 0 ? -f.pri : f.pri) + (a == A_PF_PRI_P ? 25 : -25); if (v < 0) v = 0;
        pf_pon(DCP_PRI, sig * de_cm100(v)); return; }
    case A_PF_ANT_M: case A_PF_ANT_P: { int32_t v = (int32_t)f.antes + (a == A_PF_ANT_P ? 120 : -120); pf_pon(DCP_ANTES, v < 0 ? 0 : v / 120 * 120 + (v % 120 && a == A_PF_ANT_M ? 120 : 0)); return; }
    case A_PF_DES_M: case A_PF_DES_P: { int32_t v = (int32_t)f.despues + (a == A_PF_DES_P ? 120 : -120); pf_pon(DCP_DESPUES, v < 0 ? 0 : v / 120 * 120 + (v % 120 && a == A_PF_DES_M ? 120 : 0)); return; }
    case A_PF_INT0: pf_inter(DCI_MULT, 100); return;
    case A_PF_INT1: pf_inter(DCI_MULT, 115); return;
    case A_PF_INT2: pf_inter(DCI_MULT, 150); return;
    case A_PF_INT3: pf_inter(DCI_MULT, 200); return;
    case A_PF_MOD0: pf_inter(DCI_MULT, f.inter_modo == DCI_MULT ? f.inter : 115); return;
    case A_PF_MOD1: case A_PF_MOD2: pf_inter(a == A_PF_MOD1 ? DCI_MINIMO : DCI_EXACTO, f.inter_modo == DCI_MULT ? 240 + (f.inter > 115 ? 120 : 0) : f.inter); return;
    case A_PF_VAL_M: case A_PF_VAL_P: {
        int s = a == A_PF_VAL_P ? 1 : -1;
        if (f.inter_modo == DCI_MULT) pf_inter(DCI_MULT, (int32_t)f.inter + s * 5); else pf_inter(f.inter_modo, (int32_t)f.inter + s * 20);
        return; }
    case A_PF_SALTO: pf_marca(DCM_SALTO); return;
    case A_PF_JUNTO: pf_marca(DCM_JUNTO); return;
    case A_PF_ENTERO: pf_marca(DCM_ENTERO); return;
    case A_PF_TABS: { uint32_t x, y; pars(&x, &y); paso(0); int r = 0; for (int k = 0; k < (int)f.ntab; ++k) r |= dc_pfmt_quita_tab(D(), x, y, f.tab[k].pos); if (r) cambio(); return; }
    case A_PF_QUITA: { uint32_t x, y; pars(&x, &y); paso(0); if (dc_pfmt_quita(D(), x, y)) cambio(); return; }
    }
}
/* ---------------------------------------------------------------- SOMA_440_PAGINA: la pagina, el encabezado y el pie */
static void entra_zona(int zi, int pg)                             /* editar el encabezado o pie zi, visto en la pagina pg */
{
    struct dc_doc *d = DM(); if (!d) return;
    struct dc_doc *x = dc_zona(d, zi, 1); if (!x) { error("Sin memoria."); return; }
    if (g_zona < 0) { g_cur_c = g_cur; g_anc_c = g_anc; }
    g_zona = zi; g_zona_pag = pg < 0 ? 0 : pg; g_mz_ok = 0; g_maq.ver = 0;   /* uno vacio ya ocupa su linea */
    g_cur = g_anc = dc_fin(x); g_fmt_ok = 0; g_xdeseado = -1; g_brocha_on = 0; g_seguir = 1; ++g_ver;
    avisa(zi & 1 ? "Pie de p\303\241gina: escribe aqu\303\255. Esc o un clic en el texto para volver." : "Encabezado: escribe aqu\303\255. Esc o un clic en el texto para volver.");
}
static void sale_zona(void)
{
    if (g_zona < 0) return;
    struct dc_doc *d = DM(); int zi = g_zona; g_zona = -1; g_mz_ok = 0; g_maq.ver = 0;
    if (d) { if (zi < DCZ_N && dc_zona_vacia(d->zona[zi])) dc_zona_quita(d, zi); g_cur = dc_ajusta(d, g_cur_c); g_anc = dc_ajusta(d, g_anc_c); }   /* SOMA_459_NOTAS: de una nota, detras de su llamada */
    g_fmt_ok = 0; g_xdeseado = -1; g_seguir = 1; ++g_ver;
}
/* SOMA_459_NOTAS: editar la nota k (el cursor del cuerpo, detras de su llamada); insertar una nota en el cursor */
static int nota_llamada(const struct dc_doc *d, uint32_t k, struct dc_pos *x)
{
    for (uint32_t i = 0; i < d->np; i++) for (uint32_t q = 0; q + 3 <= d->p[i].n; q++) { int n = dc_nota_en(&d->p[i], q); if (!n) continue; if ((uint32_t)n - 1 == k) { x->p = i; x->o = q + 3; return 1; } q += 2; }
    return 0;
}
static void entra_nota(uint32_t k, int al_final)
{
    struct dc_doc *d = DM(); if (!d || k >= d->nnota || !d->nota[k]) return;
    struct dc_pos tras; if (!nota_llamada(d, k, &tras)) return;
    if (g_zona >= 0) sale_zona();
    g_cur_c = g_anc_c = tras;
    g_zona = DCZ_N + (int)k; g_mz_ok = 0; g_maq.ver = 0;
    struct dc_pos z0 = { 0, 0 }; g_cur = g_anc = al_final ? dc_fin(d->nota[k]) : z0; g_fmt_ok = 0; g_xdeseado = -1; g_brocha_on = 0; g_seguir = 1; ++g_ver;
    char t[120]; cpy(t, "Nota ", sizeof t); { char n[12] = ""; num(n, sizeof n, (uint32_t)dc_nota_orden(d, (int)k)); cat(t, n, sizeof t); } cat(t, ": escribe aqu\303\255. Esc o un clic en el texto para volver.", sizeof t);
    avisa(t);
}
static void inserta_nota(void)
{
    if (g_zona >= DCZ_N) { avisa("Una nota no puede llevar otra nota."); return; }
    if (g_zona >= 0) { avisa("Las notas van en el texto, no en el encabezado ni en el pie."); return; }
    struct dc_doc *d = DM(); if (!d) return;
    if (d->nnota >= DC_NOTA_MAX) { error("No caben m\303\241s notas en este documento."); return; }
    paso(0);
    struct dc_pos a, b; if (sel(&a, &b)) g_cur = b;                    /* (como Word: detras de lo elegido, sin borrarlo) */
    g_anc = g_cur;
    struct dc_atr f = *dc_atr_de(d, dc_formato_en(d, g_cur)); f.fl &= (uint8_t)~(DCF_SUP | DCF_SUB); f.enl = 0;
    int k = dc_nota_nueva(d); if (k < 0) { error("Sin memoria."); return; }
    g_cur = g_anc = dc_inserta_nota(d, g_cur, k, dc_atr_id(d, &f));
    cambio(); prepara(g_z);
    entra_nota((uint32_t)k, 1);
}
static int pag_cursor(void) { return g_zona >= 0 ? g_zona_pag : g_maq.nl ? g_maq.l[lin_de(&g_maq, g_cur)].pag : 0; }
static void edita_zona(int pie) { int pg = pag_cursor(); entra_zona(zona_de(&g_geo.g, pg, pie), pg); }
static void pon_numero(int donde)                                  /* el pie (o el encabezado) con el numero de pagina */
{
    struct dc_doc *d = DM(); int zi = donde == 2 ? DCZ_CAB : DCZ_PIE;
    if (g_zona == zi) sale_zona();
    paso(0); dc_zona_quita(d, zi);
    struct dc_doc *x = dc_zona(d, zi, 1); if (!x) { error("Sin memoria."); return; }
    static const char T1[] = DC_CAMPO_PAG, T2[] = "P\303\241gina " DC_CAMPO_PAG " de " DC_CAMPO_NPAG;
    const char *t = donde == 3 ? T2 : T1; struct dc_pos o = { 0, 0 };
    dc_inserta(x, o, t, sl(t), 0); dc_alin(x, 0, 0, donde == 0 || donde == 3 ? DCA_CENTRO : DCA_DER);
    cambio(); avisa(donde == 2 ? "N\303\272mero de p\303\241gina arriba, a la derecha." : "N\303\272mero de p\303\241gina en el pie.");
}
static const uint16_t TAM_PAG[4][2] = { { 11906, 16838 }, { 8391, 11906 }, { 12240, 15840 }, { 12240, 20160 } };   /* A4, A5, Carta, Oficio */
static const uint16_t MAR_PAG[4][2] = { { 1417, 1701 }, { 720, 720 }, { 1440, 1083 }, { 1440, 2880 } };              /* arriba y abajo, a los lados */
static uint16_t cm_paso(uint16_t v, int dir) { int c = cm100(v) + dir * 25; c = (c + (dir < 0 ? 24 : 0)) / 25 * 25; if (c < 0) c = 0; return (uint16_t)de_cm100(c); }
static void pg_pon(const struct dc_pag *g) { paso(0); if (dc_pag_pon(DM(), g)) cambio(); }
static void pg_accion(int a)
{
    struct dc_pag g; dc_pag_de(DM(), &g); int horiz = g.ancho > g.alto;
    if (a >= A_PG_TAM0 && a <= A_PG_TAM3) { int k = a - A_PG_TAM0; g.ancho = TAM_PAG[k][horiz]; g.alto = TAM_PAG[k][!horiz]; pg_pon(&g); return; }
    if (a >= A_PG_MAR0 && a <= A_PG_MAR3) { int k = a - A_PG_MAR0; g.sup = g.inf = MAR_PAG[k][0]; g.izq = g.der = MAR_PAG[k][1]; pg_pon(&g); return; }
    if (a >= A_PG_NUM0 && a <= A_PG_NUM3) { pon_numero(a - A_PG_NUM0); return; }
    switch (a) {
    case A_PG_VERT: case A_PG_HORIZ: if ((a == A_PG_HORIZ) == horiz) return; { uint16_t t = g.ancho; g.ancho = g.alto; g.alto = t; } break;
    case A_PG_SUP_M: case A_PG_SUP_P: g.sup = cm_paso(g.sup, a == A_PG_SUP_P ? 1 : -1); break;
    case A_PG_INF_M: case A_PG_INF_P: g.inf = cm_paso(g.inf, a == A_PG_INF_P ? 1 : -1); break;
    case A_PG_IZQ_M: case A_PG_IZQ_P: g.izq = cm_paso(g.izq, a == A_PG_IZQ_P ? 1 : -1); break;
    case A_PG_DER_M: case A_PG_DER_P: g.der = cm_paso(g.der, a == A_PG_DER_P ? 1 : -1); break;
    case A_PG_CAB_M: case A_PG_CAB_P: g.cab = cm_paso(g.cab, a == A_PG_CAB_P ? 1 : -1); break;
    case A_PG_PIE_M: case A_PG_PIE_P: g.pie = cm_paso(g.pie, a == A_PG_PIE_P ? 1 : -1); break;
    case A_PG_INI_M: if (g.inicio) g.inicio--; break;
    case A_PG_INI_P: g.inicio++; break;
    case A_PG_PRIMERA: g.marcas ^= DCG_PRIMERA; if (!(g.marcas & DCG_PRIMERA) && g_zona >= DCZ_CAB1) sale_zona(); break;
    case A_PG_QUITA_CAB: case A_PG_QUITA_PIE: {
        int z0 = a == A_PG_QUITA_CAB ? DCZ_CAB : DCZ_PIE;
        if (g_zona == z0 || g_zona == z0 + 2) sale_zona();
        paso(0); dc_zona_quita(DM(), z0); dc_zona_quita(DM(), z0 + 2); cambio(); return; }
    default: return;
    }
    pg_pon(&g);
}
static void brocha_aplica(void)
{
    struct dc_doc *d = D(); struct dc_pos a, b;
    if (!sel(&a, &b)) { struct dc_pos x = g_cur; palabra_en(x, &a, &b); if (!dc_pos_cmp(a, b)) return; }
    g_brocha_on = 0; paso(0);
    if (dc_aplica(d, a, b, &g_brocha)) cambio();
    avisa("Formato copiado.");
}
static void estilo(int e)
{
    struct dc_doc *d = D(); struct dc_pos a, b; sel(&a, &b);
    paso(0);
    int todos = 1; for (uint32_t i = a.p; i <= b.p; i++) if (d->p[i].estilo != e) todos = 0;
    dc_estilo(d, a.p, b.p, todos && (e == DCE_VINETA || e == DCE_NUMERADA || e == DCE_CITA) ? DCE_NORMAL : e);   /* el boton de lista, otra vez, la quita */
    cambio();
}
static void alinea(int al) { struct dc_pos a, b; sel(&a, &b); paso(0); dc_alin(D(), a.p, b.p, al); cambio(); }
static void deshace(int rehacer)
{
    int r = rehacer ? doc_rehace(g_doc) : doc_deshace(g_doc);
    if (!r) { avisa(rehacer ? "No hay nada que rehacer." : "No hay nada que deshacer."); return; }
    g_racha++; g_cur = dc_ajusta(D(), g_cur); g_anc = g_cur; g_seguir = 1; ++g_ver;
}
/* el tramo [a, b) como documento aparte (con formato y estilos) */
static int sub_doc(const struct dc_doc *d, struct dc_pos a, struct dc_pos b, struct dc_doc *x)
{
    if (dc_nuevo(x)) return -1;
    struct dc_pos w = { 0, 0 };
    uint16_t de = 0, nueva = 0, f0 = 0;                                /* SOMA_444_TABLAS: la tabla de d que se esta copiando y la de x */
    for (uint32_t i = a.p; i <= b.p && i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        if (i > a.p && !(d->p[i - 1].mdel && d->p[i - 1].tabla == p->tabla)) w = dc_inserta(x, w, "\n", 1, 0);   /* SOMA_1060: ni lo borrado ni su fin de parrafo */
        x->p[w.p].estilo = p->estilo; x->p[w.p].alin = p->alin;
        uint32_t o0 = i == a.p ? a.o : 0, o1 = i == b.p ? b.o : p->n;
        x->p[w.p].fm = dc_atr_id(x, dc_atr_de(d, p->fm));            /* SOMA_431_FORMATO: los atributos, traducidos a los de x */
        for (uint32_t o = o0; o < o1; ) {
            if (dc_borrado(d, p, o)) { o = dc_sig(p, o); continue; }
            int im = dc_img_en(p, o);                                    /* SOMA_445_IMAGENES: la imagen, copiada a x (los mismos bytes) */
            if (im) { int k = dc_img_copia(x, d, im - 1); if (k >= 0) w = dc_inserta_img(x, w, k, dc_atr_id(x, dc_atr_de(d, p->f[o]))); o += 3; continue; }
            uint16_t f = p->f[o]; uint32_t e = o; while (e < o1 && p->f[e] == f && !dc_img_en(p, e)) e++;
            w = dc_inserta(x, w, p->t + o, e - o, dc_atr_id(x, dc_atr_de(d, f))); o = e;
        }
        /* SOMA_444_TABLAS: las celdas, con su tabla copiada (filas desde 0); si lo elegido no son filas enteras, solo el texto */
        x->p[w.p].tabla = 0; x->p[w.p].fila = 0; x->p[w.p].col = 0; x->p[w.p].fondo = 0;
        const struct dc_tbl *t = p->tabla ? dc_tabla_de(d, i) : 0;
        if (t) {
            if (i == a.p || d->p[i - 1].tabla != p->tabla) { de = p->tabla; f0 = p->fila; nueva = (uint16_t)dc_tabla_def(x, t); }
            if (nueva && de == p->tabla) { x->p[w.p].tabla = nueva; x->p[w.p].fila = (uint16_t)(p->fila - f0); x->p[w.p].col = p->col; x->p[w.p].fondo = p->fondo; }
        }
    }
    if (x->ntb && !dc_tablas_ok(x)) { for (uint32_t i = 0; i < x->np; i++) { x->p[i].tabla = 0; x->p[i].fila = 0; x->p[i].col = 0; x->p[i].fondo = 0; } x->ntb = 0; }
    return 0;
}
static void copia(int cortar)
{
    struct dc_doc *d = D(); struct dc_pos a, b;
    if (!sel(&a, &b)) { avisa("Elige el texto que quieres copiar."); return; }
    uint32_t cap = dc_serializa_tam(d) + 64; char *t = (char *)kmalloc(cap);
    if (!t) { error("Sin memoria."); return; }
    uint32_t n = dc_texto(d, a, b, t, cap);
    clip_set_text(t, n); kfree(t);
    if (g_clip_hay) { dc_libera(&g_clip_doc); g_clip_hay = 0; }
    if (!sub_doc(d, a, b, &g_clip_doc)) { g_clip_hay = 1; g_clip_seq = clip_seq(); }
    if (cortar) { paso(0); borra_sel(); cambio(); }
}
static void pega_doc(const struct dc_doc *x)
{
    struct dc_doc *d = D(); paso(0); g_racha++;
    borra_sel();
    struct dc_pos fin;
    if (dc_inserta_doc(d, g_cur, x, &fin) == 0) { g_cur = g_anc = fin; }
    cambio();
}
static void pega(void)
{
    if (g_clip_hay && g_clip_seq == clip_seq()) { pega_doc(&g_clip_doc); return; }
    uint32_t n = 0; const char *t = clip_text(&n);
    if (!t || !n) { avisa("El portapapeles est\303\241 vac\303\255o."); return; }
    if (clip_kind() != CLIP_TEXT) { avisa("En el portapapeles no hay texto."); return; }
    struct dc_doc *d = D(); paso(0); g_racha++;
    borra_sel();
    uint16_t f = g_fmt_ok ? dc_atr_id(d, &g_fmt) : dc_formato_en(d, g_cur);
    g_cur = g_anc = dc_inserta(d, g_cur, t, n, f);
    cambio();
}
int doc_gui_clip_op(int op)
{
    doc_gui_init(); if (asegura_doc() < 0) return 1;
    if (g_foco == F_BARRA) { tf_clip(&g_tbarra, op); ++g_ver; return 1; }
    if (g_foco == F_BARRA2) { tf_clip(&g_tbarra2, op); ++g_ver; return 1; }
    if (g_maqv) { if (op == CLIP_OP_COPY) layout_copiar(); ++g_ver; return 1; }   /* SOMA_457_MAQUETA: la fuente */
    if (op == CLIP_OP_COPY) copia(0); else if (op == CLIP_OP_CUT) copia(1); else pega();
    ++g_ver; return 1;
}

/* ---------------------------------------------------------------- moverse */
static void sube_baja(int dir, int extiende)
{
    struct dc_doc *d = D(); struct maq *m = MQ(); if (!m->nl) return;
    g_md = d;
    uint32_t k = lin_de(m, g_cur);
    const struct lin *l = &m->l[k];
    if (g_xdeseado < 0) g_xdeseado = pos_x(&d->p[l->p], l, g_cur.o);
    int xd = g_xdeseado;
    /* SOMA_444_TABLAS: la linea de arriba o de abajo en la pantalla (en una tabla, la de la misma columna), no la anterior o la
     * siguiente del documento */
    int64_t ky = (int64_t)l->pag << 32 | (uint32_t)l->y, mejor = 0; int hay = 0, dentro = 0; uint32_t bk = 0;
    for (uint32_t j = 0; j < m->nl; j++) {
        const struct lin *c = &m->l[j]; int64_t kj = (int64_t)c->pag << 32 | (uint32_t)c->y;
        if (dir > 0 ? kj <= ky : kj >= ky) continue;
        int in = xd >= c->x0 - 2 && xd <= c->x0 + c->ancho + 2;
        if (!hay || (in && !dentro) || (in == dentro && (dir > 0 ? kj < mejor : kj > mejor))) { hay = 1; dentro = in; mejor = kj; bk = j; }
    }
    if (!hay) { struct dc_pos z = { 0, 0 }; mueve_a(dir < 0 ? z : dc_fin(d), extiende); g_xdeseado = xd; return; }
    const struct lin *t = &m->l[bk];
    struct dc_pos x = { t->p, pos_de_x(&d->p[t->p], t, xd) };
    mueve_a(x, extiende); g_xdeseado = xd;
}
static void pagina_arriba_abajo(int dir, int extiende)
{
    int lineas = g_ah / (zs(21, g_z) ? zs(21, g_z) : 21); if (lineas < 3) lineas = 3;
    int xd = g_xdeseado;
    for (int i = 0; i < lineas; i++) { sube_baja(dir, extiende); }
    g_xdeseado = xd;
    g_scroll += dir * (g_ah - 60);
}
static void inicio_fin(int fin, int extiende)
{
    struct dc_doc *d = D(); struct maq *m = MQ(); if (!m->nl) return;
    g_md = d;
    const struct lin *l = &m->l[lin_de(m, g_cur)];
    struct dc_pos x = { l->p, fin ? l->o1 : l->o0 };
    if (fin && !l->ultima && x.o > l->o0) { uint32_t a = dc_ant(&d->p[l->p], x.o); if (d->p[l->p].t[a] == ' ') x.o = a; }
    mueve_a(x, extiende);
}
static int es_letra(unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c >= 0x80 || c == '_'; }
static void palabra_en(struct dc_pos x, struct dc_pos *a, struct dc_pos *b)
{
    const struct dc_par *p = &D()->p[x.p];
    uint32_t i = x.o, j = x.o;
    while (i > 0 && es_letra((unsigned char)p->t[dc_ant(p, i)])) i = dc_ant(p, i);
    while (j < p->n && es_letra((unsigned char)p->t[j])) j = dc_sig(p, j);
    if (i == j && j < p->n) j = dc_sig(p, j);
    a->p = b->p = x.p; a->o = i; b->o = j;
}

/* ---------------------------------------------------------------- barra de abajo */
static void inserta_imagen(const char *ruta);                       /* SOMA_445_IMAGENES */
static int32_t ancho_texto_tw(void);
static int es_imagen(const char *r) { return termina(r, ".png") || termina(r, ".jpg") || termina(r, ".jpeg") || termina(r, ".gif"); }   /* SOMA_445_IMAGENES */
static void lista_archivos(int imagenes)
{
    g_nsug = 0;
    static char lista[8192];
    static char D_[10][64]; int nd = 0;
    if (imagenes) { char c[64]; acceso_carpeta(ACC_IMAGENES, c, sizeof c); if (c[0]) cpy(D_[nd++], c, 64); }   /* SOMA_445_IMAGENES: primero, Imagenes */
    { const char *c = doc_carpeta(); uint32_t k = 0; while (c[k] && k < 63) { D_[nd][k] = c[k]; k++; } if (k && D_[nd][k - 1] == '/') k--; D_[nd][k] = 0; nd++; }
    cpy(D_[nd++], "/usuario", 64); cpy(D_[nd++], "/usuario/Descargas", 64);
    for (int i = 0; i < medios_n() && nd < 8; ++i) { struct medio_info mi; if (!medios_info(i, &mi) && mi.tipo != MEDIO_OTRO) cpy(D_[nd++], mi.ruta, 64); }
    cpy(D_[nd++], "/tmp", 64);
    for (int k = 0; k < nd && g_nsug < 10; ++k) {
        lista[0] = 0; (void)vfs_format_list_ext(0, D_[k], lista, sizeof lista);
        const char *s = lista; if (s[0] == 'A') { while (*s && *s != ' ') ++s; if (*s) ++s; }
        while (*s && g_nsug < 10) {
            const char *e = s; while (*e && !(e[0] == ',' && e[1] == ' ')) ++e;
            int L2 = (int)(e - s); if (L2 > 159) L2 = 159;
            char r[160]; for (int i = 0; i < L2; ++i) r[i] = s[i]; r[L2] = 0;
            if (r[0] == '/' && (imagenes ? es_imagen(r) : (termina(r, ".docx") || termina(r, ".odt") || termina(r, ".sdoc") || termina(r, ".md") || es_maquetado(r)))) { int rep = 0; for (int q = 0; q < g_nsug; ++q) { const char *a = g_sug[q], *b = r; while (*a && *a == *b) { ++a; ++b; } if (!*a && !*b) rep = 1; } if (!rep) cpy(g_sug[g_nsug++], r, 160); }
            s = *e ? e + 2 : e;
        }
    }
}
/* SOMA_926_SELECTOR: Abrir, Guardar como e Insertar imagen van con el cuadro comun (antes, una barra donde escribir la ruta) */
static struct selector g_sel; static int g_sel_para, g_sel_mx, g_sel_my;
static uint32_t sel_ver930(void) { return selector_activo(&g_sel) ? selector_gen() * 31u + 1u : 0u; }   /* SOMA_930 */
static void abre(const char *r);
static void guarda(const char *ruta);
static void inserta_imagen(const char *ruta);
static void sel_abre_doc(int tipo)
{
    char carpeta[SEL_RUTA_MAX]; const char *nom = 0; char nb[SEL_NOMBRE_MAX];
    g_menu = M_NADA; g_sel_para = tipo;
    if (tipo == BA_IMAGEN) { acceso_carpeta(ACC_IMAGENES, carpeta, sizeof carpeta); selector_abre(&g_sel, SEL_ABRIR, "Insertar una imagen", carpeta, 0, "png,jpg,jpeg,gif"); return; }
    if (tipo == BA_GUARDAR) {
        cpy(carpeta, doc_ruta(g_doc), sizeof carpeta); cpy(nb, carpeta, sizeof nb);
        const char *b = nb; for (const char *q = nb; *q; ++q) if (*q == '/') b = q + 1;
        nom = b; sel_sube(carpeta);
        /* la primera extension es la que se anade si no se escribe ninguna: la del documento (o .docx) */
        const char *e = sel_ext_de(b); char ex[80]; cpy(ex, e[0] && formato_guardar_gui(e) ? e : "docx", sizeof ex); cat(ex, ",docx,odt,pdf,md,txt,html,tex,sdoc", sizeof ex);
        selector_abre(&g_sel, SEL_GUARDAR, "Guardar documento como", carpeta, nom, ex);
        return;
    }
    cpy(carpeta, doc_carpeta(), sizeof carpeta);
    { uint32_t n = sl(carpeta); while (n > 1 && carpeta[n - 1] == '/') carpeta[--n] = 0; }
    if (tipo == BA_COMPARA) { selector_abre(&g_sel, SEL_ABRIR, "Comparar con otra versi\303\263n (la de despu\303\251s)", carpeta, 0, "docx,docm,dotx,odt,ott,md,markdown,txt,text,sdoc"); return; }   /* SOMA_1061 */
    selector_abre(&g_sel, SEL_ABRIR, "Abrir un documento", carpeta, 0, "docx,docm,dotx,odt,ott,md,markdown,txt,text,sdoc,html,htm,tex");
}
static void compara_con(const char *ruta);
static int sel_fin_doc(int r)
{
    if (r == SEL_SIGUE || r == SEL_NADA) return 1;
    if (r != SEL_LISTO) return 1;
    char ruta[SEL_RUTA_MAX]; cpy(ruta, selector_ruta(&g_sel), sizeof ruta);
    if (g_sel_para == BA_IMAGEN) inserta_imagen(ruta);
    else if (g_sel_para == BA_GUARDAR) guarda(ruta);
    else if (g_sel_para == BA_COMPARA) compara_con(ruta);             /* SOMA_1061 */
    else abre(ruta);
    ++g_ver;
    return 1;
}
static void abre_barra(int tipo)
{
    if (tipo == BA_ABRIR || tipo == BA_GUARDAR || tipo == BA_IMAGEN) { sel_abre_doc(tipo); ++g_ver; return; }   /* SOMA_926_SELECTOR */
    g_barra = tipo; g_foco = F_BARRA; g_nsug = 0; g_menu = M_NADA;
    tf_init(&g_tbarra, g_bbarra, sizeof g_bbarra, 0); tf_init(&g_tbarra2, g_bbarra2, sizeof g_bbarra2, 0);
    if (tipo == BA_ABRIR) { tf_set(&g_tbarra, doc_carpeta()); lista_archivos(0); }
    else if (tipo == BA_IMAGEN) { char c[64]; acceso_carpeta(ACC_IMAGENES, c, sizeof c - 1); uint32_t n = sl(c); if (n && c[n - 1] != '/') { c[n] = '/'; c[n + 1] = 0; } tf_set(&g_tbarra, c[0] ? c : "/usuario/"); lista_archivos(1); }   /* SOMA_445_IMAGENES */
    else if (tipo == BA_GUARDAR) { tf_set(&g_tbarra, doc_ruta(g_doc)); }
    else if (tipo == BA_BUSCAR) {
        sale_zona();                                                    /* SOMA_440_PAGINA: se busca en el cuerpo */
        struct dc_pos a, b; char t[200]; t[0] = 0;
        if (sel(&a, &b) && a.p == b.p && b.o - a.o < 190) dc_texto(D(), a, b, t, sizeof t);
        tf_set(&g_tbarra, t); tf_select_all(&g_tbarra);
    }
    else if (tipo == BA_IA) tf_set(&g_tbarra, "");
    else if (tipo == BA_CREA) tf_set(&g_tbarra, "");                   /* SOMA_457_MAQUETA */
    else if (tipo == BA_VINCULO) {                                      /* SOMA_455_VINCULOS: el del cursor (para editarlo) o lo elegido */
        struct dc_doc *d = D(); struct dc_pos a, b; char t[400]; t[0] = 0; g_vin_edita = 0; g_vin_rango = 0;
        int haysel = sel(&a, &b);
        uint16_t e = haysel ? 0 : dc_enlace_rango(d, g_cur, &a, &b);
        if (haysel && a.p == b.p) { struct dc_pos x, y; uint16_t e2 = dc_enlace_rango(d, a, &x, &y); if (e2 && dc_enlace_rango(d, (struct dc_pos){ b.p, b.o ? b.o - 1 : 0 }, 0, 0) == e2) { e = e2; a = x; b = y; } }
        if (e || (haysel && a.p == b.p)) { g_vin_a = a; g_vin_b = b; g_vin_rango = 1; g_vin_edita = e != 0; if (b.o - a.o < 390) dc_texto(d, a, b, t, sizeof t); }
        tf_set(&g_tbarra2, t);
        if (e) tf_set(&g_tbarra, dc_url(e));
        else if (t[0] && dc_url_normal(t, sl(t), g_bbarra, sizeof g_bbarra) && (t[0] == 'w' || t[0] == 'h' || dc_url_normal(t, sl(t), g_bbarra, sizeof g_bbarra) > 7)) { char u[DC_URL_MAX + 1]; cpy(u, g_bbarra, sizeof u); int sp = 0; for (const char *z = t; *z; z++) if (*z == ' ') sp = 1; tf_set(&g_tbarra, sp ? "" : u); }
        else tf_set(&g_tbarra, "");
        tf_select_all(&g_tbarra);
    }
    ++g_ver;
}
static void cierra_barra(void) { g_barra = BA_NADA; g_foco = F_NADA; g_nsug = 0; ++g_ver; }
static void guarda(const char *ruta)
{
    char m[300];
    if (g_zona >= DCZ_N) sale_zona();                                 /* SOMA_459_NOTAS: al guardar, las notas se ordenan */
    if (!ruta || !ruta[0]) (void)doc_bautiza(g_doc);                  /* SOMA_483_HZ_DATOS: primera vez: el nombre de su primera linea */
    if (doc_guarda(g_doc, ruta, m, sizeof m) == 0) {
        const char *r = doc_ruta(g_doc);                              /* SOMA_483_HZ_DATOS: en /tmp no dura: que el usuario lo sepa */
        if (r && r[0] == '/' && r[1] == 't' && r[2] == 'm' && r[3] == 'p' && r[4] == '/')
            avisa("Guardado en una carpeta temporal: se borrar\303\241 al apagar. Arranca desde el pendrive de SOMA para guardar en tu unidad.");
        else avisa(m);
        if (g_barra == BA_GUARDAR) cierra_barra();
    }
    else error(m);
}
static void exporta(const char *ext)
{
    char r[200]; cpy(r, doc_ruta(g_doc), sizeof r);
    int n = (int)sl(r); for (int i = n - 1; i > 0 && r[i] != '/'; --i) if (r[i] == '.') { r[i] = 0; break; }
    cat(r, ext, sizeof r);
    guarda(r);
}
void doc_gui_maquetado(const char *ruta);
/* SOMA_458_CONVIERTE: de editable a maquetado (se exporta junto al documento y se abre en la vista de maquetacion) y al reves */
static void a_maquetado(const char *ext)
{
    if (!D()) return;
    if (g_zona >= DCZ_N) sale_zona();                                 /* SOMA_459_NOTAS */
    char r[200]; cpy(r, doc_ruta(g_doc), sizeof r);
    int n = (int)sl(r); for (int i = n - 1; i > 0 && r[i] != '/'; --i) if (r[i] == '.') { r[i] = 0; break; }
    cat(r, ext, sizeof r);
    char m[300];
    if (doc_guarda(g_doc, r, m, sizeof m) != 0) { error(m); return; }
    doc_gui_maquetado(r);
    avisa(m);
}
static void a_editable(void)
{
    uint32_t n = 0; const char *src = layout_hay() ? layout_fuente(&n) : 0;
    if (!src || !n) { error("No hay ning\303\272n documento maquetado."); return; }
    char m[300]; int k = doc_convierte((const uint8_t *)src, n, layout_ruta(), m, sizeof m);
    if (k < 0) { error(m); return; }
    g_maqv = 0; cierra_barra(); g_menu = M_NADA;
    memset(&g_vista[k], 0, sizeof g_vista[k]); pon_doc(k); { struct dc_pos z = { 0, 0 }; g_cur = g_anc = z; } g_scroll = 0;
    avisa(m);
}
static void abre(const char *r)
{
    if (es_maquetado(r)) { cierra_barra(); doc_gui_maquetado(r); return; }   /* SOMA_457_MAQUETA: LaTeX o HTML, en la vista de maquetacion */
    char m[220]; int k = doc_abre(r, m, sizeof m);
    if (k < 0) { error(m); return; }
    pon_doc(k); g_cur = g_anc = dc_ajusta(D(), g_cur); cierra_barra();
    char t[240]; cpy(t, "Abierto ", sizeof t); cat(t, r, sizeof t); avisa(t);
}
static void busca(int desde_principio)
{
    if (!g_bbarra[0]) return;
    struct dc_doc *d = D(); struct dc_pos a, b, desde = g_cur;
    { struct dc_pos sa, sb; if (sel(&sa, &sb)) desde = sb; }
    if (desde_principio) { desde.p = 0; desde.o = 0; }
    if (dc_busca(d, desde, g_bbarra, &a, &b)) { g_anc = a; g_cur = b; g_seguir = 1; g_fmt_ok = 0; ++g_ver; }
    else avisa("No est\303\241.");
}
static void reemplaza(int todos)
{
    struct dc_doc *d = D();
    if (!g_bbarra[0]) return;
    if (todos) { paso(0); int n = dc_reemplaza_todo(d, g_bbarra, g_bbarra2); if (n) cambio(); char t[80]; t[0] = 0; cat(t, "Cambiados ", sizeof t); num(t, sizeof t, n); cat(t, n == 1 ? " sitio." : " sitios.", sizeof t); avisa(t); return; }
    struct dc_pos a, b;
    if (sel(&a, &b)) {
        char t[400]; dc_texto(d, a, b, t, sizeof t);
        struct dc_pos x, y;
        if (dc_busca(d, a, g_bbarra, &x, &y) && !dc_pos_cmp(x, a) && !dc_pos_cmp(y, b)) {
            paso(0); uint16_t f = d->p[a.p].f[a.o < d->p[a.p].n ? a.o : 0];
            borra_sel(); g_cur = g_anc = dc_inserta(d, g_cur, g_bbarra2, sl(g_bbarra2), f); cambio();
        }
    }
    busca(0);
}
/* la IA: lo elegido (o el documento entero) y la orden */
static void ia_pide(const char *orden)
{
    if (!orden || !orden[0]) return;
    { struct dc_pos a, b; if (g_zona >= 0 && !sel(&a, &b)) sale_zona(); }   /* SOMA_440_PAGINA: sin elegir nada, es el documento */
    struct dc_doc *d = D(); struct dc_pos a, b;
    int haysel = sel(&a, &b);
    struct dc_doc x; char *t = 0; uint32_t n = 0;
    if (haysel) { if (!sub_doc(d, a, b, &x)) { uint32_t c = dc_serializa_tam(&x) * 2 + 64; t = (char *)kmalloc(c); if (t) n = dc_a_markdown(&x, t, c); dc_libera(&x); } }
    else { t = doc_markdown(g_doc, &n); }
    if (!t) { error("Sin memoria."); return; }
    t[n] = 0;
    char ctx[1600]; ctx[0] = 0;
    if (haysel) { char *m = doc_markdown(g_doc, &n); if (m) { uint32_t k = n < 1500 ? n : 1500; while (k && k < n && ((uint8_t)m[k] & 0xC0) == 0x80) --k; m[k] = 0; cpy(ctx, m, sizeof ctx); kfree(m); } }
    int r = doc_ia_pide(orden, t, haysel, ctx);
    kfree(t);
    if (r) { error("La IA est\303\241 ocupada con otra petici\303\263n."); return; }
    cpy(g_ia_orden, orden, sizeof g_ia_orden);
    g_ia_panel = 1; g_ia_scroll = 0; g_ia_sel = haysel; g_ia_a = a; g_ia_b = b; g_ia_docver = doc_version(); g_ia_doc = g_doc;
    if (g_barra == BA_IA) cierra_barra();
    ++g_ver;
}
static const char *const CHIPS[][2] = {
    { "Corregir", "Corrige la ortograf\303\255a, las tildes, la puntuaci\303\263n y la gram\303\241tica. Conserva el formato." },
    { "Mejorar", "Mejora la redacci\303\263n: m\303\241s clara y fluida, sin cambiar el sentido." },
    { "Resumir", "Haz un resumen breve con lo esencial." },
    { "M\303\241s formal", "Reescr\303\255belo con un tono m\303\241s formal y profesional." },
    { "Continuar", "Contin\303\272a el texto con dos o tres p\303\241rrafos m\303\241s en el mismo estilo." },
    { "Esquema", "Convi\303\251rtelo en un esquema con t\303\255tulos y vi\303\261etas." },
    { "Ingl\303\251s", "Trad\303\272celo al ingl\303\251s." },
};
#define NCHIPS 7
/* SOMA_457_MAQUETA: los tipos de documento maquetado (lo que se pone delante de la descripcion) */
static const char *const TIPOS_MQ[][2] = {
    { "Informe", "Un informe sobre " }, { "Art\303\255culo", "Un art\303\255culo cient\303\255fico en LaTeX sobre " }, { "Presentaci\303\263n", "Una presentaci\303\263n de diapositivas 16:9 sobre " },
    { "Revista", "Una revista a dos columnas sobre " }, { "Carta", "Una carta formal para " }, { "Curr\303\255culum", "Un curr\303\255culum de " }, { "Correo", "Un correo electr\303\263nico para " } };
#define NTIPOS_MQ 7
static void ia_aplica(int reemplazar)
{
    const char *t = doc_ia_texto(); if (!t[0] || g_ia_doc != g_doc) return;
    struct dc_doc x; if (dc_de_markdown(&x, t, sl(t))) { error("Sin memoria."); return; }
    struct dc_doc *d = D();
    if (reemplazar && g_ia_sel && g_ia_docver == doc_version()) { g_anc = g_ia_a; g_cur = g_ia_b; }
    else if (reemplazar && !g_ia_sel && g_ia_docver == doc_version()) { struct dc_pos z = { 0, 0 }; g_anc = z; g_cur = dc_fin(d); }   /* era el documento entero */
    else if (!reemplazar) { struct dc_pos a, b; if (sel(&a, &b)) { g_cur = g_anc = b; } }
    pega_doc(&x);
    dc_libera(&x);
    g_ia_panel = 0; doc_ia_olvida();
    avisa(reemplazar ? "Hecho (Ctrl+Z lo deshace)." : "Insertado (Ctrl+Z lo deshace).");
}
/* SOMA_1061_COMPARA: lo que ha contestado la IA, como cambios marcados suyos: solo las palabras que cambian, para aceptarlos o rechazarlos uno a uno */
static void cam_ensena(void);
static void ia_revisa(void)
{
    const char *t = doc_ia_texto(); if (!t[0] || g_ia_doc != g_doc || g_ia_docver != doc_version()) { error("El documento ha cambiado desde que se le pidi\303\263: vuelve a ped\303\255rselo."); return; }
    if (g_zona >= 0) { error("En el encabezado, el pie y las notas no se marcan los cambios: usa Reemplazar."); return; }
    struct dc_doc *d = DM(), x; struct dc_pos a = { 0, 0 }, b = dc_fin(d); if (g_ia_sel) { a = g_ia_a; b = g_ia_b; }
    if (dc_cam_hay(d)) { error("Ya hay cambios marcados: ac\303\251ptalos o rech\303\241zalos antes."); return; }
    if (dc_de_markdown(&x, t, sl(t))) { error("Sin memoria."); return; }
    (void)dc_reemplaza_todo(&x, "[imagen]", ""); char fe[24]; doc_fecha(fe); paso(0);
    int k = dc_rev_nueva(d, "IA", fe); if (k >= 0) d->rastreo = (uint16_t)(k + 1);
    int r = k < 0 ? -1 : dc_compara(d, a, b, &x, 1); d->rastreo = 0; dc_libera(&x); cambio();
    g_ia_panel = 0; doc_ia_olvida(); if (r) { deshace(0); error("Sin memoria."); return; }
    uint32_t n = dc_cam_cuantos(d); if (!n) { avisa("La IA no propone ning\303\272n cambio."); return; }
    cam_ensena(); char m[120]; m[0] = 0; num(m, sizeof m, n); cat(m, n == 1 ? " cambio propuesto por la IA: ac\303\251ptalo o rech\303\241zalo abajo." : " cambios propuestos por la IA: ac\303\251ptalos o rech\303\241zalos abajo.", sizeof m); avisa(m);
}
/* SOMA_455_VINCULOS: la barra Vinculo: "Texto" (g_tbarra2) y "Direccion" (g_tbarra). alt = 1: quitar el vinculo */
static int vin_rango_ok(void) { struct dc_doc *d = D(); return g_vin_rango && g_vin_a.p == g_vin_b.p && g_vin_a.p < d->np && g_vin_b.o <= d->p[g_vin_a.p].n && g_vin_a.o <= g_vin_b.o; }
static void vinculo_ok(int alt)
{
    struct dc_doc *d = D();
    if (alt == 1) {
        if (vin_rango_ok() && g_vin_edita) { paso(0); dc_pon(d, g_vin_a, g_vin_b, DCC_ENL, 0); cierra_barra(); cambio(); avisa("V\303\255nculo quitado."); }
        else cierra_barra();
        return;
    }
    char u[DC_URL_MAX + 1];
    if (!dc_url_normal(g_bbarra, sl(g_bbarra), u, sizeof u)) { error("Escribe la direcci\303\263n as\303\255: https://www.ejemplo.es, www.ejemplo.es o nombre@correo.es"); return; }
    uint16_t id = dc_url_id(u, sl(u)); if (!id) { error("No caben m\303\241s v\303\255nculos."); return; }
    const char *t = g_bbarra2; uint32_t tn = sl(t);
    char tt[DC_URL_MAX + 1];
    if (!tn) {                                                          /* sin texto: la direccion como se escribio (sin "mailto:") */
        const char *v = g_bbarra; while (*v == ' ') v++; cpy(tt, v, sizeof tt); uint32_t k = sl(tt); while (k && tt[k - 1] == ' ') tt[--k] = 0;
        if (k > 7 && tt[0] == 'm' && tt[6] == ':') { cpy(tt, v + 7, sizeof tt); k = sl(tt); }
        t = tt; tn = k;
    }
    for (uint32_t i = 0; i < tn; i++) if (t[i] == '\n' || t[i] == '\r') { error("El texto del v\303\255nculo va en una l\303\255nea."); return; }
    paso(0);
    if (vin_rango_ok()) {
        char ahora[400]; ahora[0] = 0; if (g_vin_b.o - g_vin_a.o < 390) dc_texto(d, g_vin_a, g_vin_b, ahora, sizeof ahora);
        uint32_t k = 0; while (k < tn && ahora[k] == t[k]) k++;
        if (k == tn && !ahora[k] && g_vin_b.o > g_vin_a.o) {           /* el mismo texto: solo la direccion (con su formato) */
            dc_pon(d, g_vin_a, g_vin_b, DCC_ENL, id); g_anc = g_vin_a; g_cur = g_vin_b;
        } else {
            uint16_t f0 = g_vin_b.o > g_vin_a.o ? d->p[g_vin_a.p].f[g_vin_a.o] : dc_formato_en(d, g_vin_a);
            struct dc_atr z = *dc_atr_de(d, f0); z.enl = id;
            struct dc_pos x = dc_borra(d, g_vin_a, g_vin_b);
            g_cur = dc_inserta(d, x, t, tn, dc_atr_id(d, &z)); g_anc = g_cur;
        }
    } else {
        struct dc_atr z = g_fmt_ok ? g_fmt : *dc_atr_de(d, dc_formato_en(d, g_cur)); z.enl = id;
        borra_sel();
        g_cur = g_anc = dc_inserta(d, g_cur, t, tn, dc_atr_id(d, &z));
    }
    g_fmt_ok = 0; cierra_barra(); cambio();
    avisa(g_vin_edita ? "V\303\255nculo cambiado (Ctrl+clic lo abre)." : "V\303\255nculo insertado (Ctrl+clic lo abre).");
}
/* SOMA_456_INDICE: insertar el indice en el cursor (o, dentro de uno, rehacerlo) y ponerle las paginas. Devuelve cuantos titulos */
static int indice_pon(uint32_t en)
{
    sale_zona();
    struct dc_doc *d = DM(); if (!d) return -1;
    struct dc_pag g; dc_pag_de(d, &g);
    paso(0);
    uint32_t ini = 0; int n = dc_indice_pon(d, en, (int32_t)g.ancho - g.izq - g.der, &ini);
    if (n < 0) { error("Sin memoria para el \303\255ndice."); return -1; }
    indice_numeros(d);
    struct dc_pos x = { ini, 0 }; g_cur = g_anc = dc_ajusta(d, x); g_fmt_ok = 0;
    cambio();
    char t[80]; t[0] = 0;
    if (!n) cpy(t, "No hay t\303\255tulos: pon el estilo T\303\255tulo 1, 2 o 3 a los t\303\255tulos.", sizeof t);
    else { cpy(t, "\303\215ndice con ", sizeof t); num(t, sizeof t, (uint32_t)n); cat(t, n == 1 ? " t\303\255tulo (Ctrl+clic en una l\303\255nea: ir)." : " t\303\255tulos (Ctrl+clic en una l\303\255nea: ir).", sizeof t); }
    avisa(t);
    return n;
}
static void indice_aqui(void)                                         /* el boton Indice: actualiza el del cursor o pone uno */
{
    sale_zona();
    struct dc_doc *d = DM(); uint32_t a, b;
    if (dc_indice_rango(d, g_cur.p, &a, &b)) { indice_pon(a); return; }
    uint32_t en = g_cur.p;
    if (d->p[en].n && g_cur.o > 0) {                                  /* en medio de un parrafo: detras de el */
        if (g_cur.o >= d->p[en].n) en++;
        else { paso(0); g_cur = g_anc = dc_parte(d, g_cur); en = g_cur.p; }
    }
    indice_pon(en);
}
int doc_gui_indice(int en_parrafo, char *msg, uint32_t cap)          /* la orden `textos indice [n]`: actualiza el que hay o pone uno */
{
    doc_gui_init(); if (asegura_doc() < 0) { cpy(msg, "No hay documento.", cap); return -1; }
    if (g_doc != doc_actual()) pon_doc(doc_actual());
    struct dc_doc *d = DM(); uint32_t en = d->np;
    for (uint32_t p = 0; p < d->np; p++) if (DCE_ES_INDICE(d->p[p].estilo)) { en = p; break; }
    int habia = en < d->np;
    if (!habia) en = en_parrafo > 0 && (uint32_t)en_parrafo <= d->np ? (uint32_t)en_parrafo - 1 : 0;
    int n = indice_pon(en);
    if (n < 0) { cpy(msg, "Sin memoria.", cap); return -1; }
    cpy(msg, habia ? "\303\215ndice actualizado: " : "\303\215ndice insertado: ", cap); num(msg, cap, (uint32_t)n); cat(msg, n == 1 ? " t\303\255tulo." : " t\303\255tulos.", cap);
    return n;
}
static void vinculo_abre(uint16_t e)                                   /* lo pide abrir: el navegador o el correo (lo hace gui.c) */
{
    const char *u = dc_url(e);
    if (!u[0]) return;
    if (u[0] == '#') {                                                /* SOMA_456_INDICE: a un titulo del documento */
        sale_zona();
        int p = dc_ancla_busca(DM(), u);
        if (p < 0) { error("No encuentro ese t\303\255tulo (\302\277ha cambiado? Actualiza el \303\255ndice)."); return; }
        struct dc_pos x = { (uint32_t)p, 0 }; g_cur = g_anc = x; g_seguir = 1; g_xdeseado = -1; g_fmt_ok = 0; ++g_ver;
        return;
    }
    if (!dc_url_segura(u)) { error("Solo se abren los v\303\255nculos http, https y mailto."); return; }
    cpy(g_url_pend, u, sizeof g_url_pend); g_url_hay = 1;
    avisa(u[0] == 'm' || u[0] == 'M' ? "Abriendo el correo\342\200\246" : "Abriendo el navegador\342\200\246");
}
const char *doc_gui_url_pendiente(void) { if (!g_url_hay) return 0; g_url_hay = 0; return g_url_pend; }
static uint16_t vin_cursor(struct dc_pos *a, struct dc_pos *b) { struct dc_pos x, y; if (sel(&x, &y)) return 0; return dc_enlace_rango(D(), g_cur, a, b); }
/* SOMA_934_COMENTARIOS: nuevo (sobre lo elegido o, sin nada elegido, la palabra del cursor), editar, resolver y borrar */
static int com_letra(uint8_t c) { return c >= 0x80 || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '-'; }
static void com_abre(void)
{
    if (g_zona >= 0) { avisa("Los comentarios van en el texto, no en el encabezado, el pie ni las notas."); return; }
    struct dc_doc *d = D(); struct dc_pos a, b; int haysel = sel(&a, &b);
    int k = haysel ? 0 : dc_com_en(d, g_cur);
    if (k && (uint32_t)k <= d->ncom) {
        abre_barra(BA_COMENT); g_com_edita = k - 1;
        char t[sizeof g_bbarra]; uint32_t n = d->com[k - 1].n < sizeof t - 1 ? d->com[k - 1].n : (uint32_t)sizeof t - 1;
        for (uint32_t i = 0; i < n; i++) t[i] = d->com[k - 1].t[i] == '\n' ? ' ' : d->com[k - 1].t[i];
        t[n] = 0; tf_set(&g_tbarra, t); ++g_ver; return;
    }
    if (!haysel) {                                                    /* la palabra del cursor */
        const struct dc_par *p = &d->p[g_cur.p]; uint32_t i = g_cur.o, j = g_cur.o;
        while (i > 0 && com_letra((uint8_t)p->t[i - 1])) i--;
        while (j < p->n && com_letra((uint8_t)p->t[j])) j++;
        a.p = b.p = g_cur.p; a.o = i; b.o = j;
        if (i == j) { error("Elige el texto que quieres comentar."); return; }
    }
    g_com_a = a; g_com_b = b;
    abre_barra(BA_COMENT); g_com_edita = -1; tf_set(&g_tbarra, "");   /* vacia (no lo de la vez anterior) */
}
static void com_ok(void)
{
    struct dc_doc *d = D(); uint32_t n = sl(g_bbarra);
    while (n && g_bbarra[n - 1] == ' ') n--;
    if (!n) { error(g_com_edita >= 0 ? "Escribe el comentario (o b\303\263rralo con el bot\303\263n derecho)." : "Escribe el comentario."); return; }
    if (g_com_edita >= 0) {
        if ((uint32_t)g_com_edita < d->ncom) { paso(0); dc_com_texto(d, g_com_edita, g_bbarra, n); cambio(); }
        cierra_barra(); g_com_edita = -1; return;
    }
    char fe[24]; com_fecha(fe);
    paso(0);
    int k = dc_com_nuevo(d, g_bbarra, n, "", fe);
    if (k < 0) { error("No caben m\303\241s comentarios en este documento."); return; }
    g_com_a = dc_ajusta(d, g_com_a); g_com_b = dc_ajusta(d, g_com_b);
    dc_com_pon(d, g_com_a, g_com_b, k);
    g_cur = g_anc = g_com_a;                                          /* el cursor, en lo comentado: su globo sale activo */
    cierra_barra(); cambio();
}
static void com_hecho(int k)
{
    struct dc_doc *d = D(); if (g_zona >= 0 || k < 0 || (uint32_t)k >= d->ncom) return;
    paso(0); d->com[k].hecho = !d->com[k].hecho; cambio();
    avisa(d->com[k].hecho ? "Comentario resuelto." : "Comentario abierto otra vez.");
}
static void com_quita(int k)
{
    struct dc_doc *d = D(); if (g_zona >= 0 || k < 0 || (uint32_t)k >= d->ncom) return;
    paso(0); if (dc_com_quita(d, k)) { cambio(); avisa("Comentario borrado (Ctrl+Z lo recupera)."); }
}
static void barra_ok(int alt)
{
    if (g_barra == BA_ABRIR) { if (g_bbarra[0]) abre(g_bbarra); return; }
    if (g_barra == BA_IMAGEN) { if (g_bbarra[0]) inserta_imagen(g_bbarra); return; }   /* SOMA_445_IMAGENES */
    if (g_barra == BA_VINCULO) { vinculo_ok(alt); return; }            /* SOMA_455_VINCULOS */
    if (g_barra == BA_COMENT) { com_ok(); return; }                   /* SOMA_934_COMENTARIOS */
    if (g_barra == BA_CREA) { if (layout_generar(g_bbarra) == 0) { cierra_barra(); avisa("El documento se est\303\241 creando (el progreso, en el panel de SOMA); se abrir\303\241 aqu\303\255."); } else { int ok; error(layout_estado(&ok)); } return; }   /* SOMA_457_MAQUETA */
    if (g_barra == BA_GUARDAR) {
        if (alt) { static const char *const X[] = { ".docx", ".odt", ".pdf", ".md", ".txt" }; char r[400]; cpy(r, g_bbarra, sizeof r); int n = (int)sl(r); for (int i = n - 1; i > 0 && r[i] != '/'; --i) if (r[i] == '.') { r[i] = 0; break; } cat(r, X[alt - 1], sizeof r); tf_set(&g_tbarra, r); ++g_ver; return; }
        guarda(g_bbarra); return;
    }
    if (g_barra == BA_BUSCAR) { if (alt == 1) reemplaza(0); else if (alt == 2) reemplaza(1); else busca(0); return; }
    if (g_barra == BA_IA) { ia_pide(g_bbarra); return; }
    if (g_barra == BA_COLOR) {                                     /* SOMA_431_FORMATO: "#RRGGBB", "RRGGBB" o "#RGB" */
        const char *v = g_bbarra; while (*v == ' ' || *v == '#') v++;
        uint32_t c = 0; int n = 0;
        for (; v[n]; n++) { char h = v[n]; int k = h >= '0' && h <= '9' ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 : h >= 'A' && h <= 'F' ? h - 'A' + 10 : -1; if (k < 0 || n >= 6) { n = -1; break; } c = c << 4 | (uint32_t)k; }
        if (n == 3) c = ((c >> 8) & 15) * 0x110000u + ((c >> 4) & 15) * 0x1100u + (c & 15) * 0x11u;
        else if (n != 6) { error("Escribe el color as\303\255: #1F4E79"); return; }
        int campo = g_color_campo == DCC_FONDO ? DCC_FONDO : DCC_COLOR;
        cierra_barra(); pon_campo(campo, c | 0x01000000u);
        return;
    }
}

/* ---------------------------------------------------------------- menus */
/* ---------------------------------------------------------------- SOMA_1060_CAMBIOS: el control de cambios */
/* el cambio en el que se esta: el del cursor (o el elegido); c->a a c->b */
static int cam_aqui(struct dc_cam *c) { struct dc_pos a, b; if (g_zona >= 0) return 0; return dc_cam_en(DM(), sel(&a, &b) ? dc_ajusta(DM(), a) : g_cur, c); }
static void cam_elige(const struct dc_cam *c) { g_anc = c->a; g_cur = c->b; g_fmt_ok = 0; g_seguir = 1; ++g_ver; }
static void cam_va(int dir)
{
    if (g_zona >= 0) sale_zona();
    struct dc_doc *d = DM(); struct dc_cam c; struct dc_pos a, b; int hs = sel(&a, &b);
    struct dc_pos z = { 0, 0 }, x = dir > 0 ? (hs ? b : g_cur) : (hs ? a : g_cur);
    int hay = dir > 0 ? dc_cam_sig(d, x, &c) && (dc_pos_cmp(c.a, x) >= 0 || !hs) : dc_cam_ant(d, x, &c);
    if (!hay) hay = dir > 0 ? dc_cam_sig(d, z, &c) : dc_cam_ant(d, dc_fin(d), &c);   /* da la vuelta */
    if (hay) cam_elige(&c); else avisa("No hay cambios marcados.");
}
static void cam_resuelve(int acepta, int todos)
{
    if (g_zona >= 0) sale_zona();
    struct dc_doc *d = DM(); struct dc_pos a, b; struct dc_cam c;
    if (!dc_cam_hay(d)) { avisa("No hay cambios marcados."); return; }
    if (todos) {
        uint32_t n = dc_cam_cuantos(d); struct dc_pos z = { 0, 0 }; paso(0); (void)dc_cam_resuelve(d, z, dc_fin(d), acepta);
        g_cur = g_anc = dc_ajusta(d, g_cur); cambio(); char t[96]; t[0] = 0; cat(t, acepta ? "Aceptados " : "Rechazados ", sizeof t); num(t, sizeof t, n); cat(t, n == 1 ? " cambio (Ctrl+Z lo deshace)." : " cambios (Ctrl+Z lo deshace).", sizeof t); avisa(t); return;
    }
    int hs = sel(&a, &b), uno = cam_aqui(&c);
    if (!uno && !hs) { cam_va(1); return; }                            /* fuera de un cambio: primero se ensena */
    if (hs && !(uno && !dc_pos_cmp(a, c.a) && !dc_pos_cmp(b, c.b))) { } else { a = c.a; b = c.b; }   /* lo elegido (puede llevar varios) o el del cursor, entero */
    paso(0); int r = dc_cam_resuelve(d, a, b, acepta); g_cur = g_anc = dc_ajusta(d, a); cambio();
    if (!r) { avisa("Ah\303\255 no hay cambios."); return; }
    if (dc_cam_hay(d)) cam_va(1); else avisa("No quedan cambios.");
}
/* SOMA_1061_COMPARA: a la vista, en el primer cambio y con su barra */
static void cam_ensena(void) { cierra_barra(); g_barra = BA_CAMBIOS; struct dc_pos z = { 0, 0 }; g_cur = g_anc = z; struct dc_cam c; if (dc_cam_sig(DM(), z, &c)) cam_elige(&c); }
static void compara_con(const char *ruta)
{
    if (g_zona >= 0) sale_zona();
    char m[300]; int n = doc_compara(g_doc, ruta, m, sizeof m); if (n < 0) { error(m); return; }
    g_cur = g_anc = dc_ajusta(DM(), g_cur); cambio(); if (n) cam_ensena(); avisa(m);
}
static void cam_marca(void)
{
    if (g_zona >= 0) sale_zona();
    int on = !DM()->marcar; doc_marca(g_doc, on); g_racha++; ++g_ver;
    avisa(on ? "Marcando los cambios: lo que escribas y borres queda se\303\261alado." : "Ya no se marcan los cambios. Lo marcado sigue ah\303\255 hasta que lo aceptes o lo rechaces.");
}
/* "Insertado por Ana, 20/12/2026 09:00" */
static void cam_texto(const struct dc_doc *d, const struct dc_cam *c, char *t, int cap)
{
    const struct dc_rev *v = &d->rev[(c->del ? c->del : c->ins) - 1]; const char *f = v->fecha; t[0] = 0;
    cat(t, c->del ? "Borrado por " : "Insertado por ", cap); cat(t, v->autor[0] ? v->autor : "ti", cap);
    if (sl(f) >= 16) { char q[20] = { ',', ' ', f[8], f[9], '/', f[5], f[6], '/', f[0], f[1], f[2], f[3], ' ', f[11], f[12], ':', f[14], f[15], 0 }; cat(t, q, cap); }
}
static void menu_add(const char *t, int id, int on) { if (g_nmi < 48) { cpy(g_mi[g_nmi].t, t, sizeof g_mi[0].t); g_mi[g_nmi].id = id; g_mi[g_nmi].on = on; g_mi[g_nmi].fl = 0; ++g_nmi; } }
static void tam_txt(char *t, int max, int mp) { t[0] = 0; num(t, max, mp / 2); if (mp & 1) cat(t, ",5", max); }   /* medios puntos -> "10,5" */
static int fl_fuente(int f) { return f == DCL_SERIF ? WF_RAW | WF_LIB | WF_SERIF : f == DCL_MONO ? WF_RAW | WF_MONO : DCL_ES_X(f) ? WF_RAW | WF_LIB | WF_XFAM(f - DCL_X0) : WF_RAW | WF_LIB; }
static void abre_menu(int m, int x, int y);
/* SOMA_454_ORTOGRAFIA: la palabra del cursor (o la elegida, si es una palabra) mal escrita: su menu de sugerencias. 1 si lo puso */
static int ort_en_cursor(struct dc_pos *pa, struct dc_pos *pb)
{
    if (!g_ort_on || !ort_sistema()) return 0;
    struct dc_doc *d = D(); struct dc_pos a, b; int haysel = sel(&a, &b);
    if (haysel && a.p != b.p) return 0;
    struct dc_pos x = haysel ? a : g_cur; const struct dc_par *p = &d->p[x.p];
    uint32_t i = x.o; while (i > 0) { uint32_t k = dc_ant(p, i), q = k; uint32_t c = or_utf8(p->t, p->n, &q); if (!or_es_letra(c)) break; i = k; }
    uint32_t wa, wb;
    if (!ort_palabra(d, p, i, p->n, &wa, &wb) || wa > x.o || wb < x.o) return 0;
    if (haysel && (a.o != wa || b.o != wb)) return 0;
    if (!ort_mal(p->t + wa, wb - wa)) return 0;
    pa->p = pb->p = x.p; pa->o = wa; pb->o = wb;
    return 1;
}
static int ort_menu(void)
{
    struct dc_pos a, b;
    if (!ort_en_cursor(&a, &b)) return 0;
    g_ort_a = a; g_ort_b = b;
    const struct dc_par *p = &D()->p[a.p];
    g_ort_nsug = or_sugiere(ort_sistema(), p->t + a.o, b.o - a.o, g_ort_sug, 6);
    for (int i = 0; i < g_ort_nsug; i++) { menu_add(g_ort_sug[i], A_ORT_SUG0 + i, 0); g_mi[g_nmi - 1].fl = WF_BOLD; }
    if (!g_ort_nsug) menu_add("(sin sugerencias)", 0, 0);
    char t[72] = "A\303\261adir \302\253"; uint32_t n = b.o - a.o; if (n > 40) n = 40; { char w[48]; for (uint32_t i = 0; i < n; i++) w[i] = p->t[a.o + i]; w[n] = 0; cat(t, w, sizeof t); } cat(t, "\302\273 al diccionario", sizeof t);
    menu_add(t, A_ORT_ANADE, 0); menu_add("Omitir todo", A_ORT_OMITE, 0);
    menu_add("Cortar   (Ctrl+X)", A_CORTAR, 0); menu_add("Copiar   (Ctrl+C)", A_COPIAR, 0); menu_add("Pegar   (Ctrl+V)", A_PEGAR, 0);
    menu_add("P\303\241rrafo\342\200\246", A_PARRAFO, 0); menu_add("IA: corregir esto", A_IA_CORRIGE, 0);
    return 1;
}
static void ort_cambia(int i)                                       /* pone la sugerencia i en lugar de la palabra (con su formato) */
{
    if (i < 0 || i >= g_ort_nsug) return;
    struct dc_doc *d = D(); if (g_ort_a.p >= d->np || g_ort_b.o > d->p[g_ort_a.p].n || g_ort_a.o >= g_ort_b.o) return;
    uint16_t f = d->p[g_ort_a.p].f[g_ort_a.o];
    paso(0);
    struct dc_pos x = dc_borra(d, g_ort_a, g_ort_b);
    g_cur = g_anc = dc_inserta(d, x, g_ort_sug[i], sl(g_ort_sug[i]), f);
    g_ort_teclea = 0; cambio();
}
static void ort_siguiente(void)                                      /* la siguiente falta (vuelve al principio): la elige y abre su menu */
{
    if (!ort_sistema()) { error("No hay diccionario de espa\303\261ol."); return; }
    g_ort_on = 1; g_ort_teclea = 0;
    struct dc_doc *d = D(); struct dc_pos a, b; sel(&a, &b);
    struct dc_pos desde = b;
    for (uint32_t vuelta = 0; vuelta <= d->np; vuelta++) {
        uint32_t pi = (desde.p + vuelta) % d->np; const struct dc_par *p = &d->p[pi];
        uint32_t o = vuelta == 0 ? desde.o : 0, lim = vuelta == d->np ? (desde.o < p->n ? desde.o : p->n) : p->n, wa, wb;
        for (; ort_palabra(d, p, o, lim, &wa, &wb); o = wb) {
            if (!ort_mal(p->t + wa, wb - wa)) continue;
            struct dc_pos x0 = { pi, wa }, x1 = { pi, wb };
            g_anc = x0; g_cur = x1; g_seguir = 1; g_xdeseado = -1; ++g_ver;
            int cx, cy, chh; prepara(g_z); cursor_xy(d, &cx, &cy, &chh);
            abre_menu(M_CTX, cx, cy + chh + 4);
            return;
        }
    }
    avisa("No hay faltas de ortograf\303\255a.");
}
static uint32_t ort_cuenta(void)                                     /* cuantas hay en el cuerpo (se cuenta al cambiar el documento) */
{
    if (!g_ort_on || !ort_sistema()) return 0;
    struct dc_doc *d = DM(); if (!d) return 0;
    uint32_t v = doc_version();
    if (v == g_ort_cuenta_ver && g_ort_cuenta_gen == ort_generacion()) return g_ort_cuenta;
    /* en un documento largo no se cuenta en cada tecla: como mucho cada 0,7 s (doc_gui_tick pide el repintado) */
    uint64_t ahora = timer_get_uptime_ms();
    if (g_ort_mira > 3000 && g_ort_cuenta_ver != 0xFFFFFFFFu && ahora - g_ort_cuenta_ms < 700) { g_ort_pend = 1; return g_ort_cuenta; }
    g_ort_pend = 0; g_ort_cuenta_ms = ahora;
    uint32_t n = 0, mira = 0;
    for (uint32_t pi = 0; pi < d->np && mira < 200000; pi++) {
        const struct dc_par *p = &d->p[pi];
        for (uint32_t o = 0, a, b; ort_palabra(d, p, o, p->n, &a, &b); o = b) { mira++; if (ort_mal(p->t + a, b - a)) n++; }
    }
    g_ort_cuenta = n; g_ort_cuenta_ver = v; g_ort_cuenta_gen = ort_generacion(); g_ort_mira = mira;
    return n;
}
static void abre_menu(int m, int x, int y)
{
    if (g_menu == m && m != M_CTX) { g_menu = M_NADA; ++g_ver; return; }
    g_menu = m; g_menu_x = x; g_menu_y = y; g_nmi = 0;
    struct dc_doc *d = D();
    switch (m) {
    case M_ARCHIVO:
        if (g_maqv) {                                                  /* SOMA_457_MAQUETA: con un documento maquetado */
            menu_add("Documento nuevo   (Ctrl+N)", A_NUEVO, 0); menu_add("Abrir\342\200\246   (Ctrl+O)", A_ABRIR, 0);
            menu_add("Crear un documento maquetado con IA\342\200\246", A_MQ_CREA, 0);
            menu_add("Exportar a PDF   (Ctrl+P)", A_MQ_PDF, 0); menu_add("Exportar a HTML", A_MQ_HTML, 0);
            if (layout_hay()) menu_add("Convertir en documento editable", A_MQ_EDITABLE, 0);   /* SOMA_458_CONVIERTE */
            for (int i = 0; i < DOC_ABIERTOS; ++i) if (doc_doc(i)) { char t[72]; cpy(t, "   ", sizeof t); cat(t, doc_titulo(i), sizeof t); if (doc_cambiado(i)) cat(t, " *", sizeof t); menu_add(t, A_DOC0 + i, 0); }
            break;
        }
        menu_add("Documento nuevo   (Ctrl+N)", A_NUEVO, 0); menu_add("Abrir\342\200\246   (Ctrl+O)", A_ABRIR, 0); menu_add("Guardar   (Ctrl+S)", A_GUARDAR, 0); menu_add("Guardar como\342\200\246", A_GUARDAR_COMO, 0);
        menu_add("Configurar p\303\241gina\342\200\246", A_PAGINA, 0);   /* SOMA_440_PAGINA */
        menu_add("Insertar una imagen\342\200\246", A_IMAGEN, 0);       /* SOMA_445_IMAGENES */
        menu_add("Imprimir\342\200\246", A_IMPRIMIR, 0);                       /* SOMA_600_IMPRESION */
        menu_add("Exportar a PDF   (Ctrl+P)", A_PDF, 0); menu_add("Exportar a Word (.docx)", A_EXP_DOCX, 0); menu_add("Exportar a LibreOffice (.odt)", A_EXP_ODT, 0);
        menu_add("Exportar a Markdown (.md)", A_EXP_MD, 0); menu_add("Exportar a texto (.txt)", A_EXP_TXT, 0);
        menu_add("Maquetar en HTML (.html)", A_EXP_HTML, 0); menu_add("Maquetar en LaTeX (.tex)", A_EXP_TEX, 0);   /* SOMA_458_CONVIERTE */
        menu_add("Comparar con otra versi\303\263n\342\200\246", A_COMPARA, 0);   /* SOMA_1061_COMPARA */
        menu_add("Revisar la ortograf\303\255a al escribir", A_ORT_ONOFF, g_ort_on);   /* SOMA_454_ORTOGRAFIA */
        if (g_ort_on) menu_add("Siguiente falta de ortograf\303\255a", A_ORT_SIG, 0);
        menu_add(g_cerrar_armado ? "Cerrar SIN GUARDAR (pulsa otra vez)" : "Cerrar el documento", A_CERRAR, g_cerrar_armado);
        { int otros = 0; for (int i = 0; i < DOC_ABIERTOS; ++i) if (doc_doc(i)) ++otros;
          if (otros > 1) for (int i = 0; i < DOC_ABIERTOS; ++i) if (doc_doc(i)) { char t[72]; cpy(t, i == g_doc ? "\342\200\242 " : "   ", sizeof t); cat(t, doc_titulo(i), sizeof t); if (doc_cambiado(i)) cat(t, " *", sizeof t); menu_add(t, A_DOC0 + i, i == g_doc); } }
        menu_add("Crear un documento maquetado con IA\342\200\246", A_MQ_CREA, 0);   /* SOMA_457_MAQUETA */
        if (layout_hay()) { const char *r = layout_ruta(), *b = r; for (const char *z = r; *z; z++) if (*z == '/') b = z + 1; char t[72]; cpy(t, "   Maquetado: ", sizeof t); cat(t, b, sizeof t); menu_add(t, A_MAQV, 0); }
        break;
    case M_ESTILO: for (int e = 0; e < DCE_N; ++e) if (!DCE_ES_INDICE(e)) menu_add(dc_nombre_estilo(e), A_ESTILO0 + e, d && d->p[g_cur.p].estilo == e); break;   /* SOMA_456_INDICE: los del indice los pone el indice */
    case M_CTX:
        if (vin_cursor(0, 0)) {                                         /* SOMA_455_VINCULOS: sobre un vinculo */
            menu_add("Abrir el v\303\255nculo   (Ctrl+clic)", A_VIN_ABRE, 0); g_mi[g_nmi - 1].fl = WF_BOLD;
            menu_add("Editar el v\303\255nculo\342\200\246   (Ctrl+K)", A_VINCULO, 0); menu_add("Copiar la direcci\303\263n", A_VIN_COPIA, 0); menu_add("Quitar el v\303\255nculo", A_VIN_QUITA, 0);
        }
        if (ort_menu()) break;                                         /* SOMA_454_ORTOGRAFIA: sobre una palabra mal escrita */
        menu_add("Cortar   (Ctrl+X)", A_CORTAR, 0); menu_add("Copiar   (Ctrl+C)", A_COPIAR, 0); menu_add("Pegar   (Ctrl+V)", A_PEGAR, 0); menu_add("Seleccionar todo   (Ctrl+A)", A_TODO, 0);
        menu_add("Quitar el formato   (Ctrl+Espacio)", A_QUITA_FMT, 0); menu_add("Copiar el formato (brocha)", A_BROCHA, 0);
        menu_add("P\303\241rrafo\342\200\246", A_PARRAFO, 0);   /* SOMA_439_PARRAFO */
        if (!vin_cursor(0, 0)) menu_add("Insertar un v\303\255nculo\342\200\246   (Ctrl+K)", A_VINCULO, 0);   /* SOMA_455_VINCULOS */
        if (g_zona < 0 && d) { if (DCE_ES_INDICE(d->p[g_cur.p].estilo)) { menu_add("Actualizar el \303\255ndice", A_IND_ACT, 0); g_mi[g_nmi - 1].fl = WF_BOLD; } else menu_add("Insertar un \303\255ndice", A_INDICE, 0); }   /* SOMA_456_INDICE */
        if (g_zona >= DCZ_N) menu_add("Volver al texto   (Esc)", A_NOTA_SAL, 0);   /* SOMA_459_NOTAS */
        else if (g_zona < 0) { struct dc_pos x = g_cur; const struct dc_par *q = d ? &d->p[x.p] : 0; int nk = q && x.o >= 3 ? dc_nota_en(q, x.o - 3) : 0; if (!nk && q) nk = dc_nota_en(q, x.o);
            if (nk) menu_add("Ir a la nota", A_NOTA_IR, 0);
            menu_add("Insertar una nota al pie", A_NOTA, 0);
            int ck = d ? dc_com_en(d, g_cur) : 0;                          /* SOMA_934_COMENTARIOS */
            if (ck && (uint32_t)ck <= d->ncom) { menu_add("Editar el comentario", A_COM, 0); menu_add(d->com[ck - 1].hecho ? "Volver a abrir el comentario" : "Resolver el comentario", A_COM_HECHO, 0); menu_add("Borrar el comentario", A_COM_QUITA, 0); }
            else menu_add("Nuevo comentario", A_COM, 0);
            struct dc_cam cc; if (cam_aqui(&cc)) { menu_add("Aceptar el cambio", A_CAM_SI, 0); menu_add("Rechazar el cambio", A_CAM_NO, 0); } }   /* SOMA_1060_CAMBIOS */
        if (g_zona >= DCZ_N) {}
        else if (g_zona >= 0) {                                             /* SOMA_440_PAGINA */
            menu_add("Insertar el n\303\272mero de p\303\241gina", A_CAMPO_PAG, 0); menu_add("Insertar el n\303\272mero de p\303\241ginas", A_CAMPO_NPAG, 0);
            menu_add("Cerrar el encabezado y el pie   (Esc)", A_ZONA_SAL, 0);
        } else { menu_add("Salto de p\303\241gina   (Ctrl+Intro)", A_SALTO_PAG, 0); menu_add("Encabezado", A_ZONA_CAB, 0); menu_add("Pie de p\303\241gina", A_ZONA_PIE, 0); }
        menu_add("Configurar p\303\241gina\342\200\246", A_PAGINA, 0);
        if (img_sel(0, 0)) {                                             /* SOMA_445_IMAGENES */
            menu_add("Imagen: un cuarto del ancho", A_IMG_25, 0); menu_add("Imagen: la mitad del ancho", A_IMG_50, 0);
            menu_add("Imagen: todo el ancho", A_IMG_100, 0); menu_add("Imagen: su tama\303\261o", A_IMG_ORIG, 0);
        } else menu_add("Insertar una imagen\342\200\246", A_IMAGEN, 0);
        if (d && d->p[g_cur.p].tabla) {                                 /* SOMA_444_TABLAS */
            menu_add("Insertar una fila debajo", A_TB_FILA_ABA, 0); menu_add("Insertar una columna a la derecha", A_TB_COL_DER, 0);
            menu_add("Eliminar la fila", A_TB_QUITA_FILA, 0); menu_add("Eliminar la columna", A_TB_QUITA_COL, 0); menu_add("Eliminar la tabla", A_TB_QUITA, 0);
            menu_add("Tabla\342\200\246", A_TABLA, 0);
        } else menu_add("Insertar una tabla\342\200\246", A_TABLA, 0);
        menu_add("IA: corregir esto", A_IA_CORRIGE, 0);
        break;
    case M_FUENTE: {                                               /* SOMA_431_FORMATO: cada fuente, escrita con ella */
        struct dc_atr x = fmt_actual(); struct dc_pos a, b; if (sel(&a, &b)) dc_atr_rango(d, a, b, &x);
        for (int f = 0; f < DCL_X0; ++f) { menu_add(f ? dc_nombre_fuente(f) : "Liberation Sans (la del estilo)", A_FUENTE0 + f, x.fuente == f); g_mi[g_nmi - 1].fl = fl_fuente(f); }
        for (int k = 0; k < FX_NFAM; ++k) if (!DCL_X_REPITE(k)) { menu_add(fx_nombre(k), A_FUENTEX0 + k, x.fuente == DCL_X0 + k); g_mi[g_nmi - 1].fl = fl_fuente(DCL_X0 + k); }   /* SOMA_517_FUENTES */
        break; }
    case M_TAM: {
        struct dc_atr x = fmt_actual(); struct dc_pos a, b; if (sel(&a, &b)) dc_atr_rango(d, a, b, &x);
        char t[40]; cpy(t, "El del estilo (", sizeof t); { char n[12]; tam_txt(n, sizeof n, tam_estilo(d->p[g_cur.p].estilo)); cat(t, n, sizeof t); } cat(t, ")", sizeof t);
        menu_add(t, A_TAM_ESTILO, !x.tam);
        for (int k = 0; k < NTAMS; ++k) { tam_txt(t, sizeof t, TAMS[k]); menu_add(t, A_TAM0 + k, x.tam == TAMS[k]); }
        break; }
    case M_COLOR: case M_FONDO: case M_PARRAFO: case M_PAGINA: case M_TABLA: break;   /* paletas y paneles: los pinta pinta_menu */
    case M_INTER: {                                                 /* SOMA_439_PARRAFO */
        static const char *const T[6] = { "1,0", "1,15", "1,5", "2,0", "2,5", "3,0" }; static const int V[6] = { 100, 115, 150, 200, 250, 300 };
        struct dc_pfmt f = pf_actual();
        for (int k = 0; k < 6; ++k) menu_add(T[k], A_INT0 + k, f.inter_modo == DCI_MULT && f.inter == V[k]);
        menu_add(f.antes ? "Quitar el espacio antes del p\303\241rrafo" : "A\303\261adir espacio antes del p\303\241rrafo", A_ESP_ANTES, 0);
        menu_add(f.despues ? "Quitar el espacio despu\303\251s del p\303\241rrafo" : "A\303\261adir espacio despu\303\251s del p\303\241rrafo", A_ESP_DESPUES, 0);
        menu_add("Opciones de p\303\241rrafo\342\200\246", A_PARRAFO, 0);
        break; }
    }
    ++g_ver;
}
/* ---- SOMA_444_TABLAS: las tablas ---- */
static int g_tb_p0, g_tb_col, g_tb_x0; static int32_t g_tb_w0;     /* la columna que se arrastra */
static int g_img_k = -1, g_img_x0; static int32_t g_img_w0, g_img_h0;   /* SOMA_445_IMAGENES: la imagen que cambia de tamano */
static void ve_a(uint32_t p) { struct dc_doc *d = D(); if (p >= d->np) p = d->np - 1; struct dc_pos x = { p, 0 }; mueve_a(x, 0); g_xdeseado = -1; }
/* una tabla de filas x columnas en el cursor (como Word: en un parrafo vacio, delante de el; al final de uno, detras; en medio, lo
 * parte; en una tabla, detras de ella), del ancho del texto y con todas las columnas iguales */
static void tb_inserta(int filas, int cols)
{
    if (g_zona >= 0) { avisa(g_zona >= DCZ_N ? "Las tablas van en el cuerpo del documento, no en una nota." : "Las tablas van en el cuerpo del documento, no en el encabezado ni en el pie."); return; }
    struct dc_doc *d = D(); paso(0); borra_sel();
    struct dc_pag g; dc_pag_de(DM(), &g);
    uint32_t en;
    if (d->p[g_cur.p].tabla) { uint32_t a, b; dc_tabla_rango(d, g_cur.p, &a, &b); en = b + 1; }
    else if (!d->p[g_cur.p].n || !g_cur.o) en = g_cur.p;
    else if (g_cur.o >= d->p[g_cur.p].n) en = g_cur.p + 1;
    else { struct dc_pos x = dc_parte(d, g_cur); en = x.p; }
    int r = dc_tabla_nueva(d, en, filas, cols, (int32_t)g.ancho - g.izq - g.der);
    if (r < 0) { avisa_t("No cabe otra tabla.", 1); return; }
    cambio(); ve_a((uint32_t)r);
}
/* Tab: a la celda siguiente (con su texto elegido); en la ultima, una fila nueva. Mayus+Tab: a la anterior */
static void tb_tab(int atras)
{
    struct dc_doc *d = D(); uint32_t p = g_cur.p, a, b, ta, tb;
    dc_celda_rango(d, p, &a, &b); dc_tabla_rango(d, p, &ta, &tb);
    if (atras) { if (a == ta) return; dc_celda_rango(d, a - 1, &a, &b); }
    else if (b == tb) { paso(0); int r = dc_tabla_fila(d, p, 1); if (r < 0) return; cambio(); ve_a((uint32_t)r); return; }
    else dc_celda_rango(d, b + 1, &a, &b);
    struct dc_pos x0 = { a, 0 }, x1 = { b, d->p[b].n };
    mueve_a(x0, 0); mueve_a(x1, 1); g_xdeseado = -1;
}
static void tb_accion(int a)
{
    if (a >= A_TB_REJ0 && a < A_TB_REJ0 + TB_REJ_F * TB_REJ_C) { int k = a - A_TB_REJ0; tb_inserta(k / TB_REJ_C + 1, k % TB_REJ_C + 1); return; }
    struct dc_doc *d = D(); uint32_t p = g_cur.p;
    const struct dc_tbl *t = dc_tabla_de(d, p); if (!t) return;
    uint32_t ta, tb, fila = d->p[p].fila, col = d->p[p].col; dc_tabla_rango(d, p, &ta, &tb);
    struct dc_pos sa, sb; int hay = sel(&sa, &sb);
    int r = -1, cambia = 1;
    paso(0);
    switch (a) {
    case A_TB_FILA_ARR: case A_TB_FILA_ABA: r = dc_tabla_fila(d, p, a == A_TB_FILA_ABA); if (r >= 0) { cambio(); ve_a((uint32_t)r); } else avisa_t("No caben m\303\241s filas.", 1); return;
    case A_TB_COL_IZQ: case A_TB_COL_DER: r = dc_tabla_col(d, p, a == A_TB_COL_DER); if (r >= 0) { cambio(); ve_a((uint32_t)r); } else avisa_t("No caben m\303\241s columnas (32 como mucho, de 0,5 cm o m\303\241s).", 1); return;
    case A_TB_QUITA_FILA: case A_TB_QUITA_COL: case A_TB_QUITA: {
        uint32_t nf = dc_tabla_filas(d, p), nc = t->ncol;
        int toda = a == A_TB_QUITA || (a == A_TB_QUITA_FILA && nf <= 1) || (a == A_TB_QUITA_COL && nc <= 1);
        r = a == A_TB_QUITA ? dc_tabla_quita(d, p) : a == A_TB_QUITA_FILA ? dc_tabla_quita_fila(d, p) : dc_tabla_quita_col(d, p);
        if (r) return;
        cambio();
        if (toda || !d->p[ta].tabla) { ve_a(ta); return; }
        if (a == A_TB_QUITA_FILA) { if (fila >= nf - 1) fila = nf - 2; } else if (col >= nc - 1) col = nc - 2;   /* la de al lado */
        uint32_t q = dc_celda_busca(d, ta, fila, col);
        ve_a(q == 0xFFFFFFFFu ? ta : q); return; }
    case A_TB_BORDE0: case A_TB_BORDE1: case A_TB_BORDE2:
        cambia = dc_tabla_bordes(d, p, a == A_TB_BORDE0 ? DCB_TODOS : a == A_TB_BORDE1 ? DCB_FUERA : DCB_NADA); break;
    case A_TB_CAB: cambia = dc_tabla_cab(d, p, !(t->marcas & DCT_CAB)); break;
    default:
        if (a >= A_TB_FONDO0 && a < A_TB_FONDO0 + 11) {
            uint32_t pa = hay ? sa.p : p, pb = hay ? sb.p : p;
            cambia = dc_celda_fondo(d, pa, pb, a == A_TB_FONDO0 ? 0 : DC_RGB(TB_FONDOS[a - A_TB_FONDO0 - 1]));
        } else return;
    }
    if (cambia) cambio();
}
/* ---- SOMA_445_IMAGENES: insertar una imagen (de un archivo) y su tamano */
static int32_t ancho_util_tw(void) { int32_t w = ancho_texto_tw(); return w < DC_IMG_MIN ? DC_IMG_MIN : w; }
static void inserta_imagen(const char *ruta)
{
    char m[160]; uint32_t n = 0;
    uint8_t *b = doc_lee_imagen(ruta, &n, m, sizeof m);
    if (!b) { avisa_t(m, 1); return; }
    struct dc_doc *d = D(); int w, h;
    if (!dc_img_medidas(b, n, &w, &h)) { kfree(b); avisa_t("Eso no es una imagen PNG, JPEG o GIF.", 1); return; }
    int32_t an = w * 15, al = h * 15, max = ancho_util_tw();             /* a 96 ppp, sin pasar del ancho del texto */
    if (an > max) { al = (int32_t)((int64_t)al * max / an); an = max; }
    paso(0); borra_sel();
    int k = dc_img_nueva(d, b, n, an, al); kfree(b);
    if (k < 0) { avisa_t("No caben m\303\241s im\303\241genes en este documento.", 1); return; }
    uint16_t f = g_fmt_ok ? dc_atr_id(d, &g_fmt) : dc_formato_en(d, g_cur);
    g_cur = g_anc = dc_inserta_img(d, g_cur, k, f);                    /* el cursor, detras (lo que se escriba no la sustituye) */
    cierra_barra(); cambio();
    avisa("Imagen insertada: un clic en ella y arrastra su esquina para cambiar el tama\303\261o.");
}
static void img_tam_rel(int pct)                                      /* el ancho, en % del texto (0: su tamano a 96 ppp) */
{
    int k; if (!img_sel(&k, 0)) { avisa("Elige una imagen (un clic en ella)."); return; }
    struct dc_doc *d = D(); const struct dc_img *m = &d->img[k];
    int32_t an = pct ? (int32_t)((int64_t)ancho_util_tw() * pct / 100) : m->pw * 15;
    int32_t al = (int32_t)((int64_t)an * m->alto / (m->ancho ? m->ancho : 1));
    if (!pct) al = m->ph * 15;
    paso(0); if (dc_img_tam(d, k, an, al)) cambio();
}
static void accion(int a)
{
    if (a != A_CERRAR) g_cerrar_armado = 0;
    if (a >= A_DOC0 && a < A_DOC0 + DOC_ABIERTOS) { g_maqv = 0; doc_pon_actual(a - A_DOC0); pon_doc(a - A_DOC0); return; }
    if (a >= A_ESTILO0 && a < A_ESTILO0 + DCE_N) { estilo(a - A_ESTILO0); return; }
    if (a >= A_ORT_SUG0 && a < A_ORT_SUG0 + 6) { ort_cambia(a - A_ORT_SUG0); return; }   /* SOMA_454_ORTOGRAFIA */
    switch (a) {
    case A_VINCULO: abre_barra(BA_VINCULO); return;                    /* SOMA_455_VINCULOS */
    case A_INDICE: case A_IND_ACT: indice_aqui(); return;              /* SOMA_456_INDICE */
    case A_VIN_ABRE: { uint16_t e = vin_cursor(0, 0); if (e) vinculo_abre(e); return; }
    case A_VIN_COPIA: { uint16_t e = vin_cursor(0, 0); if (e) { const char *u = dc_url(e); if (u[0] == 'm' && u[6] == ':') u += 7; clip_set_text(u, sl(u)); avisa("Direcci\303\263n copiada."); } return; }
    case A_VIN_QUITA: { struct dc_pos va, vb; if (vin_cursor(&va, &vb)) { paso(0); dc_pon(D(), va, vb, DCC_ENL, 0); cambio(); avisa("V\303\255nculo quitado."); } return; }
    case A_ORT_ANADE: {
        uint32_t n = g_ort_b.o - g_ort_a.o; const struct dc_par *p = &D()->p[g_ort_a.p];
        if (g_ort_a.p < D()->np && g_ort_b.o <= p->n && n) { if (ort_anade_personal(p->t + g_ort_a.o, n)) avisa("A\303\261adida al diccionario personal."); else error("No se pudo a\303\261adir."); }
        return; }
    case A_ORT_OMITE: {
        uint32_t n = g_ort_b.o - g_ort_a.o; const struct dc_par *p = &D()->p[g_ort_a.p];
        if (g_ort_a.p < D()->np && g_ort_b.o <= p->n && n && n < 48) {
            if (g_nomit == 64) { for (int i = 1; i < 64; i++) cpy(g_omit[i - 1], g_omit[i], 48); g_nomit--; }
            for (uint32_t i = 0; i < n; i++) g_omit[g_nomit][i] = p->t[g_ort_a.o + i];
            g_omit[g_nomit][n] = 0; g_nomit++;
            memset(g_ortc, 0, sizeof g_ortc); g_ort_cuenta_ver = 0xFFFFFFFFu;
        }
        return; }
    case A_ORT_ONOFF: g_ort_on = !g_ort_on; g_ort_cuenta_ver = 0xFFFFFFFFu; avisa(g_ort_on ? "Se revisa la ortograf\303\255a al escribir." : "Sin revisar la ortograf\303\255a."); return;
    case A_ORT_SIG: ort_siguiente(); return;
    case A_MAQV: doc_gui_maquetado(0); return;                         /* SOMA_457_MAQUETA */
    case A_MQ_SALE: g_maqv = 0; cierra_barra(); return;
    case A_MQ_PDF: case A_MQ_HTML: if (layout_exportar(a == A_MQ_PDF ? "pdf" : "html") == 0) avisa("Exportando\342\200\246"); return;
    case A_MQ_CREA: g_maqv = 1; abre_barra(BA_CREA); return;
    case A_MQ_EDITABLE: a_editable(); return;                         /* SOMA_458_CONVIERTE */
    case A_NOTA: inserta_nota(); return;                              /* SOMA_459_NOTAS */
    case A_COMPARA: if (dc_cam_hay(DM())) { error("Este documento ya tiene cambios marcados: ac\303\251ptalos o rech\303\241zalos antes de comparar."); return; } sel_abre_doc(BA_COMPARA); return;   /* SOMA_1061 */
    case A_CAM_SI: cam_resuelve(1, 0); return;                        /* SOMA_1060_CAMBIOS */
    case A_CAM_NO: cam_resuelve(0, 0); return;
    case A_COM: com_abre(); return;                                   /* SOMA_934_COMENTARIOS */
    case A_COM_HECHO: com_hecho(dc_com_en(D(), g_cur) - 1); return;
    case A_COM_QUITA: com_quita(dc_com_en(D(), g_cur) - 1); return;
    case A_NOTA_SAL: sale_zona(); return;
    case A_NOTA_IR: { struct dc_doc *d = D(); const struct dc_par *q = &d->p[g_cur.p]; int nk = g_cur.o >= 3 ? dc_nota_en(q, g_cur.o - 3) : 0; if (!nk) nk = dc_nota_en(q, g_cur.o); if (nk) entra_nota((uint32_t)nk - 1, 1); return; }
    case A_EXP_HTML: a_maquetado(".html"); return;
    case A_IMPRIMIR: {                                                  /* SOMA_600_IMPRESION: el PDF de siempre, a la impresora elegida */
        if (!D() || !imp_elegida || !imp_imprime_pdf) return;
        if (!imp_elegida()[0]) { avisa_t("No hay impresora elegida: en el Terminal, imprimir buscar (o imprimir usar <ip>).", 1); if (imp_busca) (void)imp_busca(); return; }
        uint32_t n = 0; int pags = 0; uint8_t *b = doc_gui_pdf(D(), doc_titulo(g_doc), &n, &pags);
        if (!b) { avisa_t("Sin memoria para preparar la impresi\303\263n.", 1); return; }
        struct imp_opciones o = { 1, 0, 0 };
        int r = imp_imprime_pdf(b, n, doc_titulo(g_doc), &o);
        avisa_t(r == 0 ? "Imprimiendo en segundo plano (en el Terminal: imprimir estado)." : r == -1 ? "Ya hay un trabajo en marcha." : "No se ha podido imprimir.", r != 0);
        return;
    }
    case A_EXP_TEX: a_maquetado(".tex"); return;
    case A_NUEVO: { g_maqv = 0; int k = doc_nuevo(0); if (k < 0) { error("Hay 8 documentos abiertos: cierra alguno."); return; } pon_doc(k); struct dc_pos z = { 0, 0 }; g_cur = g_anc = z; g_scroll = 0; avisa("Documento nuevo."); return; }
    case A_ABRIR: abre_barra(BA_ABRIR); return;
    case A_GUARDAR: guarda(0); return;
    case A_GUARDAR_COMO: abre_barra(BA_GUARDAR); return;
    case A_PDF: exporta(".pdf"); return;
    case A_EXP_DOCX: exporta(".docx"); return;
    case A_EXP_ODT: exporta(".odt"); return;
    case A_EXP_MD: exporta(".md"); return;
    case A_EXP_TXT: exporta(".txt"); return;
    case A_CERRAR:
        if (doc_cambiado(g_doc) && !g_cerrar_armado) { g_cerrar_armado = 1; abre_menu(M_ARCHIVO, g_menu_x, g_menu_y); return; }
        g_cerrar_armado = 0; { int k = g_doc; g_doc = -1; doc_cierra(k); img_olvida(); if (k >= 0) memset(&g_vista[k], 0, sizeof g_vista[k]); } asegura_doc(); avisa("Documento cerrado."); return;
    case A_CORTAR: copia(1); return;
    case A_COPIAR: copia(0); return;
    case A_PEGAR: pega(); return;
    case A_TODO: { struct dc_pos z = { 0, 0 }; g_anc = z; g_cur = dc_fin(D()); ++g_ver; return; }
    case A_IA_CORRIGE: ia_pide(CHIPS[0][1]); return;
    case A_QUITA_FMT: quita_formato(); return;
    case A_ESP_ANTES: { struct dc_pfmt f = pf_actual(); pf_pon(DCP_ANTES, f.antes ? 0 : 240); return; }   /* SOMA_439_PARRAFO */
    case A_ESP_DESPUES: { struct dc_pfmt f = pf_actual(); pf_pon(DCP_DESPUES, f.despues ? 0 : 240); return; }
    case A_PARRAFO: abre_menu(M_PARRAFO, g_menu_x, g_menu_y); return;
    case A_SALTO_PAG: salto_pagina(); return;
    case A_PAGINA: abre_menu(M_PAGINA, g_menu_x, g_menu_y); return;      /* SOMA_440_PAGINA */
    case A_CAMPO_PAG: escribe(DC_CAMPO_PAG, 3); return;
    case A_CAMPO_NPAG: escribe(DC_CAMPO_NPAG, 3); return;
    case A_ZONA_CAB: edita_zona(0); return;
    case A_ZONA_PIE: edita_zona(1); return;
    case A_ZONA_SAL: sale_zona(); return;
    case A_BROCHA: brocha(); return;
    case A_TAM_ESTILO: pon_campo(DCC_TAM, 0); return;
    case A_COLOR_AUTO: pon_campo(DCC_COLOR, 0); return;
    case A_FONDO_NADA: pon_campo(DCC_FONDO, 0); return;
    case A_COLOR_OTRO: case A_FONDO_OTRO: abre_barra(BA_COLOR); g_color_campo = a == A_COLOR_OTRO ? DCC_COLOR : DCC_FONDO; tf_set(&g_tbarra, "#"); return;
    }
    if (a >= A_FUENTE0 && a < A_FUENTE0 + DCL_X0) { pon_campo(DCC_FUENTE, (uint32_t)(a - A_FUENTE0)); return; }
    if (a >= A_FUENTEX0 && a < A_FUENTEX0 + FX_NFAM) { pon_campo(DCC_FUENTE, (uint32_t)(DCL_X0 + a - A_FUENTEX0)); return; }   /* SOMA_517_FUENTES */
    if (a >= A_INT0 && a < A_INT0 + 6) { static const int V[6] = { 100, 115, 150, 200, 250, 300 }; pf_inter(DCI_MULT, V[a - A_INT0]); return; }
    if (a >= A_PF0 && a < A_PF_FIN) { pf_accion(a); return; }
    if (a >= A_PG0 && a < A_PG_FIN) { pg_accion(a); return; }            /* SOMA_440_PAGINA */
    if (a == A_TABLA) { g_tb_rej = -1; abre_menu(M_TABLA, g_menu_x, g_menu_y); return; }   /* SOMA_444_TABLAS */
    if (a == A_IMAGEN) { abre_barra(BA_IMAGEN); return; }              /* SOMA_445_IMAGENES */
    if (a >= A_IMG_25 && a <= A_IMG_ORIG) { img_tam_rel(a == A_IMG_25 ? 25 : a == A_IMG_50 ? 50 : a == A_IMG_100 ? 100 : 0); return; }
    if (a >= A_TB_REJ0 && a < A_TB_FIN) { tb_accion(a); return; }
    if (a >= A_TAM0 && a < A_TAM0 + NTAMS) { pon_campo(DCC_TAM, TAMS[a - A_TAM0]); return; }
    if (a >= A_COLOR0 && a < A_COLOR0 + 20) { pon_campo(DCC_COLOR, COLORES[a - A_COLOR0] | 0x01000000u); return; }
    if (a >= A_FONDO0 && a < A_FONDO0 + 15) { pon_campo(DCC_FONDO, FONDOS[a - A_FONDO0] | 0x01000000u); return; }
}
static void boton_accion(int b, int x, int y)
{
    switch (b) {
    case B_ARCHIVO: abre_menu(M_ARCHIVO, x, y); return;
    case B_ESTILO: abre_menu(M_ESTILO, x, y); return;
    case B_DESHACER: deshace(0); return;
    case B_REHACER: deshace(1); return;
    case B_NEGRITA: formato(DCF_B); return;
    case B_CURSIVA: formato(DCF_I); return;
    case B_SUBRAYADO: formato(DCF_U); return;
    case B_TACHADO: formato(DCF_S); return;
    case B_IZQ: alinea(DCA_IZQ); return;
    case B_CENTRO: alinea(DCA_CENTRO); return;
    case B_DER: alinea(DCA_DER); return;
    case B_JUST: alinea(DCA_JUST); return;
    case B_VINETAS: estilo(DCE_VINETA); return;
    case B_NUMERADA: estilo(DCE_NUMERADA); return;
    case B_BUSCAR: if (g_barra == BA_BUSCAR) cierra_barra(); else abre_barra(BA_BUSCAR); return;
    case B_IA: if (g_barra == BA_IA) cierra_barra(); else abre_barra(BA_IA); return;
    case B_ZMENOS: g_zoom = g_zoom - 10 < 50 ? 50 : g_zoom - 10; g_seguir = 1; ++g_ver; return;
    case B_ZMAS: g_zoom = g_zoom + 10 > 250 ? 250 : g_zoom + 10; g_seguir = 1; ++g_ver; return;
    case B_PDF: exporta(".pdf"); return;
    /* SOMA_431_FORMATO */
    case B_FUENTE: abre_menu(M_FUENTE, x, y); return;
    case B_TAM: abre_menu(M_TAM, x, y); return;
    case B_CRECE: crece(1); return;
    case B_MENGUA: crece(-1); return;
    case B_SUP: formato(DCF_SUP); return;
    case B_SUB: formato(DCF_SUB); return;
    case B_COLOR: pon_campo(DCC_COLOR, g_ult_color | 0x01000000u); return;
    case B_FONDO: pon_campo(DCC_FONDO, g_ult_fondo | 0x01000000u); return;
    case B_COLOR_M: abre_menu(M_COLOR, x - 30, y); return;
    case B_FONDO_M: abre_menu(M_FONDO, x - 30, y); return;
    case B_LIMPIA: quita_formato(); return;
    case B_BROCHA: brocha(); return;
    case B_SANG_MENOS: sangria(-1); return;                         /* SOMA_439_PARRAFO */
    case B_SANG_MAS: sangria(1); return;
    case B_INTER: abre_menu(M_INTER, x, y); return;
    case B_PARRAFO: abre_menu(M_PARRAFO, x - 200, y); return;
    case B_PAGINA: abre_menu(M_PAGINA, x - 400, y); return;            /* SOMA_440_PAGINA */
    case B_TABLA: g_tb_rej = -1; abre_menu(M_TABLA, x - 120, y); return;   /* SOMA_444_TABLAS */
    case B_IMAGEN: if (img_sel(0, 0)) abre_menu(M_CTX, x, y); else abre_barra(BA_IMAGEN); return;   /* SOMA_445_IMAGENES: elegida, su tamano */
    case B_VINCULO: if (g_barra == BA_VINCULO) cierra_barra(); else abre_barra(BA_VINCULO); return;   /* SOMA_455_VINCULOS */
    case B_INDICE: indice_aqui(); return;                              /* SOMA_456_INDICE */
    case B_MAQUETA: doc_gui_maquetado(0); return;                      /* SOMA_457_MAQUETA */
    case B_MQ_EDITABLE: a_editable(); return;                         /* SOMA_458_CONVIERTE */
    case B_NOTA: inserta_nota(); return;                              /* SOMA_459_NOTAS */
    case B_CAMBIOS: if (g_barra == BA_CAMBIOS) cierra_barra(); else { cierra_barra(); g_menu = M_NADA; g_barra = BA_CAMBIOS; if (!DM()->marcar && !dc_cam_hay(DM())) cam_marca(); } return;   /* SOMA_1060_CAMBIOS */
    case B_CAM_MARCA: cam_marca(); return;
    case B_CAM_ANT: cam_va(-1); return;
    case B_CAM_SIG: cam_va(1); return;
    case B_CAM_SI: cam_resuelve(1, 0); return;
    case B_CAM_NO: cam_resuelve(0, 0); return;
    case B_CAM_SIT: cam_resuelve(1, 1); return;
    case B_CAM_NOT: cam_resuelve(0, 1); return;
    case B_COMENT: if (g_barra == BA_COMENT) cierra_barra(); else com_abre(); return;   /* SOMA_934_COMENTARIOS */
    case B_MQ_DESDE: a_maquetado(".html"); return;
    case B_MQ_DOC: layout_ver(0); return;
    case B_MQ_SRC: layout_ver(1); return;
    case B_MQ_ZM: layout_zoom(-1); return;
    case B_MQ_ZP: layout_zoom(1); return;
    case B_MQ_RECARGA: layout_recargar(); return;
    case B_MQ_EDITA: layout_editar(); return;
    case B_MQ_COPIA: layout_copiar(); return;
    case B_MQ_PDF: (void)layout_exportar("pdf"); return;
    case B_MQ_HTML: (void)layout_exportar("html"); return;
    case B_MQ_REVISA: if (layout_revisar(g_barra == BA_CREA ? g_bbarra : "") == 0) { if (g_barra == BA_CREA) cierra_barra(); } return;
    case B_MQ_CREA: if (g_barra == BA_CREA) cierra_barra(); else abre_barra(BA_CREA); return;
    case B_MQ_VUELVE: g_maqv = 0; cierra_barra(); return;
    }
}

/* ---------------------------------------------------------------- pintar la ventana */
static int boton(int x, int y, int w, const char *t, int on, int val, int fl, uint32_t col)
{
    fb_fill_rrect_aa(x, y, w, 30, 7, on ? 0xFF1A3558u : 0xFF151E2Eu);
    if (t) tx(x + (w - tw(t, 13, fl)) / 2, y, 30, t, 13, col ? col : on ? K_ACC2 : K_TXT, fl);
    hit(x, y, w, 30, H_BOTON, val);
    return w;
}
static void tri(int x, int y, uint32_t c) { for (int k = 0; k < 4; ++k) rect(x + k, y + k, 7 - 2 * k, 1, c); }
static int boton_menu(int x, int y, const char *t, int on, int val, int minw)
{
    int w = tw(t, 13, 0) + 30; if (w < minw) w = minw;
    fb_fill_rrect_aa(x, y, w, 30, 7, on ? 0xFF1A3558u : 0xFF151E2Eu);
    tx(x + 10, y, 30, t, 13, on ? K_ACC2 : K_TXT, 0); tri(x + w - 15, y + 13, on ? K_ACC2 : K_DIM);
    hit(x, y, w, 30, H_BOTON, val);
    return w;
}
static void ali_icono(int x, int y, int tipo, uint32_t c)            /* 4 rayas: izquierda, centro, derecha, justificado */
{
    static const int L[4][4][2] = { { { 0, 14 }, { 0, 9 }, { 0, 14 }, { 0, 7 } }, { { 0, 14 }, { 3, 11 }, { 1, 13 }, { 4, 10 } }, { { 0, 14 }, { 5, 14 }, { 0, 14 }, { 7, 14 } }, { { 0, 14 }, { 0, 14 }, { 0, 14 }, { 0, 8 } } };
    for (int k = 0; k < 4; ++k) rect(x + 8 + L[tipo][k][0], y + 8 + k * 4, L[tipo][k][1] - L[tipo][k][0], 2, c);
}
static void lista_icono(int x, int y, int numerada, uint32_t c)
{
    for (int k = 0; k < 3; ++k) {
        int yy = y + 8 + k * 6;
        if (numerada) { char n[2] = { (char)('1' + k), 0 }; if (has_wf()) wf_draw(x + 6, yy + 5, n, 1, 9, c, 0, 255); }
        else fb_fill_rrect_aa(x + 7, yy, 4, 4, 2, 0xFF000000u | c);
        rect(x + 14, yy + 1, 12, 2, c);
    }
}
static void sep(int x, int y) { rect(x, y + 6, 1, 18, K_LINE); }
static void ico_flecha(int x, int y, int der, uint32_t c)        /* deshacer/rehacer: la flecha curva de la hoja */
{
    int s = der ? -1 : 1, cx = x + 11;
    fb_line_aa((cx - 6 * s) * 16, (y + 9) * 16, (cx + 4 * s) * 16, (y + 9) * 16, 26, 0xFF000000u | c);
    fb_line_aa((cx + 4 * s) * 16, (y + 9) * 16, (cx + 7 * s) * 16, (y + 13) * 16, 26, 0xFF000000u | c);
    fb_line_aa((cx + 7 * s) * 16, (y + 13) * 16, (cx + 4 * s) * 16, (y + 17) * 16, 26, 0xFF000000u | c);
    fb_line_aa((cx - 6 * s) * 16, (y + 9) * 16, (cx - 2 * s) * 16, (y + 5) * 16, 26, 0xFF000000u | c);
    fb_line_aa((cx - 6 * s) * 16, (y + 9) * 16, (cx - 2 * s) * 16, (y + 13) * 16, 26, 0xFF000000u | c);
}
/* SOMA_431_FORMATO: la barra va por grupos; si no caben en una fila, siguen en otra (g_tb_h: su alto) */
static int g_tb_h = TB_H;
enum { G_ARCHIVO, G_DESHACER, G_ESTILO, G_LETRA, G_MARCAS, G_COLORES, G_ALIN, G_LISTAS, G_PARRAFO, G_HERR, G_N };
static void ico_x(int x, int y, int sub, uint32_t c)              /* x² / x₂ */
{
    tx(x + 8, y, 30, "x", 14, c, 0);
    if (has_wf()) wf_draw(x + 17, sub ? y + 24 : y + 14, "2", 1, 9, c, 0, 255);
}
static void ico_sangria(int x, int y, int mas, uint32_t c)        /* SOMA_439_PARRAFO: rayas con una flecha */
{
    rect(x + 8, y + 8, 15, 2, c); rect(x + 15, y + 12, 8, 2, c); rect(x + 15, y + 16, 8, 2, c); rect(x + 8, y + 20, 15, 2, c);
    for (int k = 0; k < 4; ++k) { int ww = mas ? 4 - k : k + 1; rect(x + 8 + (mas ? 0 : 4 - ww), y + 11 + k, ww, 1, c); rect(x + 8 + (mas ? 0 : 4 - ww), y + 18 - k, ww, 1, c); }
}
static void ico_inter(int x, int y, uint32_t c)
{
    rect(x + 13, y + 8, 12, 2, c); rect(x + 13, y + 14, 12, 2, c); rect(x + 13, y + 20, 12, 2, c);
    rect(x + 8, y + 9, 1, 12, c); for (int k = 0; k < 3; ++k) { rect(x + 8 - k, y + 9 + k, 2 * k + 1, 1, c); rect(x + 8 - k, y + 20 - k, 2 * k + 1, 1, c); }
}
static void ico_brocha(int x, int y, uint32_t c)
{
    fb_fill_rrect_aa(x + 8, y + 6, 15, 8, 2, 0xFF000000u | c);
    rect(x + 22, y + 9, 3, 2, c); rect(x + 24, y + 9, 1, 7, c); rect(x + 15, y + 15, 10, 1, c);
    rect(x + 15, y + 15, 2, 10, c);
}
static void pinta_barra_herr(int x, int y, int w)
{
    struct dc_doc *d = D();
    struct dc_pos a, b; int hs = sel(&a, &b);
    struct dc_atr ac; uint32_t mez = 0;
    if (hs) mez = dc_atr_rango(d, a, b, &ac); else ac = fmt_actual();
    uint8_t f = hs ? (uint8_t)((dc_tiene(d, a, b, DCF_B) ? DCF_B : 0) | (dc_tiene(d, a, b, DCF_I) ? DCF_I : 0) | (dc_tiene(d, a, b, DCF_U) ? DCF_U : 0) | (dc_tiene(d, a, b, DCF_S) ? DCF_S : 0)
                       | (dc_tiene(d, a, b, DCF_SUP) ? DCF_SUP : 0) | (dc_tiene(d, a, b, DCF_SUB) ? DCF_SUB : 0)) : ac.fl;
    const struct dc_par *p = &d->p[(hs ? a : g_cur).p];
    /* anchos de los grupos y su sitio */
    int gw[G_N];
    gw[G_ARCHIVO] = tw("Archivo", 13, 0) + 30; gw[G_DESHACER] = 73;
    { int e = tw(dc_nombre_estilo(d->p[g_cur.p].estilo), 13, 0) + 30; gw[G_ESTILO] = e < 120 ? 120 : e; }
    gw[G_LETRA] = 150 + 4 + 58 + 3 + 30 + 3 + 30; gw[G_MARCAS] = 6 * 33 - 3; gw[G_COLORES] = 44 + 3 + 44 + 3 + 30 + 3 + 30;
    gw[G_ALIN] = 4 * 33 - 3; gw[G_LISTAS] = 67; gw[G_PARRAFO] = 33 + 33 + 47 + 30; gw[G_HERR] = tw("P\303\241gina", 13, 0) + 22 + 4 + tw("Tabla", 13, 0) + 22 + 4 + tw("Imagen", 13, 0) + 22 + 4 + tw("Buscar", 13, 0) + 22 + 4 + 40 + 4 + tw("PDF", 13, 0) + 20;
    int gx[G_N], gy[G_N], fila = 0, cx = x + 10, zw = 10 + 30 + 54 + 30;
    for (int k = 0; k < G_N; ++k) {
        int lim = fila == 0 ? x + w - 10 - zw - 6 : x + w - 10;
        if (k && cx + 13 + gw[k] > lim) { fila++; cx = x + 10; }
        else if (k) cx += 13;
        gx[k] = cx; gy[k] = y + 8 + fila * 38; cx += gw[k];
    }
    g_tb_h = 8 + (fila + 1) * 38;
    rect(x, y, w, g_tb_h, K_BAR); rect(x, y + g_tb_h - 1, w, 1, K_LINE);
    for (int k = 0; k < G_N; ++k) {
        int bx = gx[k], by = gy[k];
        if (k && bx > x + 10) sep(bx - 7, by);
        switch (k) {
        case G_ARCHIVO: boton_menu(bx, by, "Archivo", g_menu == M_ARCHIVO, B_ARCHIVO, 0); break;
        case G_DESHACER:
            boton(bx, by, 32, 0, 0, B_DESHACER, 0, 0); ico_flecha(bx + 5, by + 3, 0, doc_puede(g_doc, 0) ? K_TXT : K_FAINT); bx += 35;
            boton(bx, by, 32, 0, 0, B_REHACER, 0, 0); ico_flecha(bx + 5, by + 3, 1, doc_puede(g_doc, 1) ? K_TXT : K_FAINT);
            break;
        case G_ESTILO: boton_menu(bx, by, dc_nombre_estilo(d->p[g_cur.p].estilo), g_menu == M_ESTILO, B_ESTILO, 120); break;
        case G_LETRA: {
            const char *fn = (mez & DCC_FUENTE) ? "" : ac.fuente ? dc_nombre_fuente(ac.fuente) : "Liberation Sans";
            fb_fill_rrect_aa(bx, by, 150, 30, 7, g_menu == M_FUENTE ? 0xFF1A3558u : 0xFF151E2Eu);
            txc(bx + 10, by, 122, 30, fn, 13, ac.fuente && !(mez & DCC_FUENTE) ? K_TXT : K_DIM, 0); tri(bx + 135, by + 13, K_DIM);
            hit(bx, by, 150, 30, H_BOTON, B_FUENTE); bx += 154;
            char t[16]; t[0] = 0; if (!(mez & DCC_TAM)) tam_txt(t, sizeof t, ac.tam ? ac.tam : tam_estilo(p->estilo));
            fb_fill_rrect_aa(bx, by, 58, 30, 7, g_menu == M_TAM ? 0xFF1A3558u : 0xFF151E2Eu);
            tx(bx + 9, by, 30, t, 13, ac.tam ? K_TXT : K_DIM, 0); tri(bx + 43, by + 13, K_DIM);
            hit(bx, by, 58, 30, H_BOTON, B_TAM); bx += 61;
            boton(bx, by, 30, 0, 0, B_CRECE, 0, 0); tx(bx + 7, by, 30, "A", 15, K_TXT, 0); tx(bx + 18, by - 5, 30, "+", 10, K_TXT, 0); bx += 33;
            boton(bx, by, 30, 0, 0, B_MENGUA, 0, 0); tx(bx + 9, by, 30, "A", 11, K_TXT, 0); tx(bx + 18, by - 5, 30, "\342\210\222", 10, K_TXT, 0);
            break; }
        case G_MARCAS:
            bx += boton(bx, by, 30, "B", f & DCF_B, B_NEGRITA, WF_BOLD, 0) + 3;
            bx += boton(bx, by, 30, "I", (f & DCF_I) != 0, B_CURSIVA, WF_ITALIC, 0) + 3;
            { int w0 = boton(bx, by, 30, "U", (f & DCF_U) != 0, B_SUBRAYADO, 0, 0); rect(bx + 10, by + 22, 10, 1, (f & DCF_U) ? K_ACC2 : K_TXT); bx += w0 + 3; }
            { int w0 = boton(bx, by, 30, "S", (f & DCF_S) != 0, B_TACHADO, 0, 0); rect(bx + 9, by + 15, 12, 1, (f & DCF_S) ? K_ACC2 : K_TXT); bx += w0 + 3; }
            boton(bx, by, 30, 0, (f & DCF_SUP) != 0, B_SUP, 0, 0); ico_x(bx, by, 0, (f & DCF_SUP) ? K_ACC2 : K_TXT); bx += 33;
            boton(bx, by, 30, 0, (f & DCF_SUB) != 0, B_SUB, 0, 0); ico_x(bx, by, 1, (f & DCF_SUB) ? K_ACC2 : K_TXT);
            break;
        case G_COLORES:
            /* color de letra: el boton pone el ultimo; la flecha abre la paleta */
            fb_fill_rrect_aa(bx, by, 44, 30, 7, g_menu == M_COLOR ? 0xFF1A3558u : 0xFF151E2Eu);
            tx(bx + 9, by - 3, 30, "A", 15, K_TXT, WF_BOLD); rect(bx + 6, by + 22, 18, 4, g_ult_color);
            hit(bx, by, 30, 30, H_BOTON, B_COLOR); tri(bx + 32, by + 13, K_DIM); hit(bx + 30, by, 14, 30, H_BOTON, B_COLOR_M); bx += 47;
            fb_fill_rrect_aa(bx, by, 44, 30, 7, g_menu == M_FONDO ? 0xFF1A3558u : 0xFF151E2Eu);
            rect(bx + 5, by + 7, 21, 16, g_ult_fondo); tx(bx + 8, by + 1, 28, "ab", 12, (g_ult_fondo & 0xFF) + ((g_ult_fondo >> 8) & 0xFF) * 2 + (g_ult_fondo >> 16) > 380 ? 0x00111111u : 0x00FFFFFFu, 0);
            hit(bx, by, 30, 30, H_BOTON, B_FONDO); tri(bx + 32, by + 13, K_DIM); hit(bx + 30, by, 14, 30, H_BOTON, B_FONDO_M); bx += 47;
            boton(bx, by, 30, 0, 0, B_LIMPIA, 0, 0); tx(bx + 7, by - 2, 30, "A", 14, K_TXT, 0); tx(bx + 17, by + 5, 30, "\303\227", 12, K_RED, WF_BOLD); bx += 33;
            boton(bx, by, 30, 0, g_brocha_on, B_BROCHA, 0, 0); ico_brocha(bx, by, g_brocha_on ? K_ACC2 : K_TXT);
            break;
        case G_ALIN: for (int q = 0; q < 4; ++q) { int on = p->alin == q; boton(bx, by, 30, 0, on, B_IZQ + q, 0, 0); ali_icono(bx, by, q, on ? K_ACC2 : K_TXT); bx += 33; } break;
        case G_LISTAS:
            { int on = p->estilo == DCE_VINETA; boton(bx, by, 32, 0, on, B_VINETAS, 0, 0); lista_icono(bx, by, 0, on ? K_ACC2 : K_TXT); bx += 35; }
            { int on = p->estilo == DCE_NUMERADA; boton(bx, by, 32, 0, on, B_NUMERADA, 0, 0); lista_icono(bx, by, 1, on ? K_ACC2 : K_TXT); }
            break;
        case G_PARRAFO:                                               /* SOMA_439_PARRAFO */
            boton(bx, by, 30, 0, 0, B_SANG_MENOS, 0, 0); ico_sangria(bx, by, 0, K_TXT); bx += 33;
            boton(bx, by, 30, 0, 0, B_SANG_MAS, 0, 0); ico_sangria(bx, by, 1, K_TXT); bx += 33;
            fb_fill_rrect_aa(bx, by, 44, 30, 7, g_menu == M_INTER ? 0xFF1A3558u : 0xFF151E2Eu); ico_inter(bx, by, K_TXT); tri(bx + 32, by + 13, K_DIM); hit(bx, by, 44, 30, H_BOTON, B_INTER); bx += 47;
            boton(bx, by, 30, "\302\266", g_menu == M_PARRAFO, B_PARRAFO, WF_BOLD, 0);
            break;
        case G_HERR:
            bx += boton(bx, by, tw("P\303\241gina", 13, 0) + 22, "P\303\241gina", g_menu == M_PAGINA || (g_zona >= 0 && g_zona < DCZ_N), B_PAGINA, 0, 0) + 4;   /* SOMA_440_PAGINA */
            bx += boton(bx, by, tw("Tabla", 13, 0) + 22, "Tabla", g_menu == M_TABLA || (D() && D()->p[g_cur.p].tabla), B_TABLA, 0, 0) + 4;   /* SOMA_444_TABLAS */
            bx += boton(bx, by, tw("Imagen", 13, 0) + 22, "Imagen", g_barra == BA_IMAGEN || img_sel(0, 0), B_IMAGEN, 0, 0) + 4;   /* SOMA_445_IMAGENES */
            bx += boton(bx, by, tw("V\303\255nculo", 13, 0) + 22, "V\303\255nculo", g_barra == BA_VINCULO || vin_cursor(0, 0), B_VINCULO, 0, 0) + 4;   /* SOMA_455_VINCULOS */
            bx += boton(bx, by, tw("Maquetaci\303\263n", 13, 0) + 22, "Maquetaci\303\263n", 0, B_MAQUETA, 0, 0) + 4;   /* SOMA_457_MAQUETA */
            bx += boton(bx, by, tw("\303\215ndice", 13, 0) + 22, "\303\215ndice", g_zona < 0 && d && DCE_ES_INDICE(d->p[g_cur.p].estilo), B_INDICE, 0, 0) + 4;   /* SOMA_456_INDICE */
            bx += boton(bx, by, tw("Nota al pie", 13, 0) + 22, "Nota al pie", g_zona >= DCZ_N, B_NOTA, 0, 0) + 4;   /* SOMA_459_NOTAS */
            bx += boton(bx, by, tw("Comentario", 13, 0) + 22, "Comentario", g_barra == BA_COMENT || g_com_act, B_COMENT, 0, 0) + 4;   /* SOMA_934_COMENTARIOS */
            bx += boton(bx, by, tw("Cambios", 13, 0) + 22, "Cambios", g_barra == BA_CAMBIOS || DM()->marcar, B_CAMBIOS, 0, 0) + 4;   /* SOMA_1060_CAMBIOS */
            bx += boton(bx, by, tw("Buscar", 13, 0) + 22, "Buscar", g_barra == BA_BUSCAR, B_BUSCAR, 0, 0) + 4;
            bx += boton(bx, by, 40, "IA", g_barra == BA_IA || g_ia_panel, B_IA, WF_BOLD, g_barra == BA_IA || g_ia_panel ? 0 : 0x00A78BFAu) + 4;
            boton(bx, by, tw("PDF", 13, 0) + 20, "PDF", 0, B_PDF, 0, 0);
            break;
        }
    }
    /* zoom, a la derecha de la primera fila */
    int zx = x + w - 10 - 30 - 54 - 30, by = y + 8;
    if (zx > x + 10) {
        boton(zx, by, 30, "\342\210\222", 0, B_ZMENOS, 0, 0);
        char z[12]; z[0] = 0; num(z, sizeof z, g_z); cat(z, " %", sizeof z); tx(zx + 30 + (54 - tw(z, 12, 0)) / 2, by, 30, z, 12, K_DIM, 0);
        boton(zx + 84, by, 30, "+", 0, B_ZMAS, 0, 0);
    }
}
/* SOMA_439_PARRAFO: la regla: los margenes, las sangrias del parrafo del cursor (primera linea, francesa, izquierda, derecha) y
 * sus tabulaciones. Se arrastran; un clic en la regla pone una tabulacion del tipo del cuadro de la izquierda (clic: cambia). */
static void glifo_tab(int x, int y, int tipo, uint32_t c)          /* x = la posicion; y = la linea de abajo */
{
    if (tipo == DCT_IZQ) { rect(x, y - 7, 2, 8, c); rect(x, y - 1, 7, 2, c); }
    else if (tipo == DCT_DER) { rect(x - 1, y - 7, 2, 8, c); rect(x - 6, y - 1, 7, 2, c); }
    else { rect(x - 1, y - 7, 2, 8, c); rect(x - 5, y - 1, 11, 2, c); if (tipo == DCT_DECIMAL) rect(x + 3, y - 5, 2, 2, c); }
}
static void tri_abajo(int x, int y, uint32_t c) { for (int k = 0; k < 5; ++k) rect(x - 4 + k, y + k, 9 - 2 * k, 1, c); }   /* punta abajo en y + 4 */
static void tri_arriba(int x, int y, uint32_t c) { for (int k = 0; k < 5; ++k) rect(x - k, y + k, 2 * k + 1, 1, c); }    /* punta arriba en y */
/* SOMA_444_TABLAS: en una celda, la regla es la de la celda (desde su margen y de su ancho) */
static int celda_tw(int32_t *x0, int32_t *w)
{
    struct dc_doc *d = D(); const struct dc_tbl *t = d ? dc_tabla_de(d, g_cur.p) : 0;
    if (!t) return 0;
    uint32_t c = d->p[g_cur.p].col < t->ncol ? d->p[g_cur.p].col : 0; int32_t a = 0;
    for (uint32_t k = 0; k < c; k++) a += t->ancho[k];
    *x0 = a + CELDA_PAD; *w = (int32_t)t->ancho[c] - 2 * CELDA_PAD; return 1;
}
static int regla_x0(void) { int32_t x, w; return g_px0 + g_geo.izq + (celda_tw(&x, &w) ? tw_px(x, g_z) : 0); }   /* el margen izquierdo del texto en la pantalla */
static int32_t ancho_texto_tw(void) { int32_t x, w; if (celda_tw(&x, &w)) return w; return (int32_t)g_geo.g.ancho - g_geo.g.izq - g_geo.g.der; }   /* SOMA_440_PAGINA */
static void pinta_regla(int x, int y, int w)
{
    rect(x, y, w, RG_H, K_BAR); rect(x, y + RG_H - 1, w, 1, K_LINE);
    struct dc_doc *d = D(); if (!d || !g_maq.nl) return;
    int PW = g_geo.W, x0 = regla_x0(), x1 = x0 + tw_px(ancho_texto_tw(), g_z);   /* SOMA_444_TABLAS: o la celda */
    g_regla_x0 = x0; g_regla_y = y;
    fb_set_clip(x, y, w, RG_H);
    rect(g_px0, y + 4, PW, RG_H - 8, 0x00B9C0CAu); rect(x0, y + 4, x1 - x0, RG_H - 8, 0x00F4F6F9u);
    hit(g_px0, y, PW, RG_H, H_REGLA, 0);
    for (int k = -12; k < 200; ++k) {                                 /* cada 0,5 cm; el numero, cada cm */
        int xx = x0 + (int)((int64_t)k * 567 * g_z / 3000); if (xx < g_px0) continue; if (xx > g_px0 + PW) break;
        if (k % 2) rect(xx, y + 11, 1, 4, 0x00808890u);
        else if (k) { char t[8]; t[0] = 0; num(t, sizeof t, (k < 0 ? -k : k) / 2); if (has_wf()) wf_draw(xx - wf_width(t, sl(t), 9, WF_RAW | WF_LIB) / 2, y + 17, t, sl(t), 9, 0x00505862u, WF_RAW | WF_LIB, 255); }
    }
    struct dc_pfmt f = pf_actual();
    int xi = x0 + tw_px(f.izq, g_z), xp = x0 + tw_px(f.izq + f.pri, g_z), xd = x1 - tw_px(f.der, g_z);
    uint32_t cm = 0x00334155u;
    tri_abajo(xp, y + 1, cm); hit(xp - 5, y, 11, 8, H_REGLA_M, 1);
    tri_arriba(xi, y + RG_H - 12, cm); hit(xi - 5, y + RG_H - 12, 11, 6, H_REGLA_M, 2);
    rect(xi - 4, y + RG_H - 6, 9, 4, cm); hit(xi - 5, y + RG_H - 6, 11, 6, H_REGLA_M, 3);
    tri_arriba(xd, y + RG_H - 12, cm); hit(xd - 5, y + RG_H - 12, 11, 12, H_REGLA_M, 4);
    for (uint32_t k = 0; k < f.ntab; ++k) { int xt = x0 + tw_px(f.tab[k].pos, g_z); glifo_tab(xt, y + RG_H - 6, f.tab[k].tipo, 0x00111111u); hit(xt - 5, y + RG_H - 14, 11, 12, H_REGLA_M, 10 + (int)k); }
    fb_reset_clip();
    /* el tipo de tabulacion que pone un clic */
    int bx = g_px0 - 30; if (bx > x + 2) { fb_fill_rrect_aa(bx, y + 3, 20, 20, 4, 0xFFF4F6F9u); glifo_tab(bx + (g_tab_tipo == DCT_DER ? 13 : g_tab_tipo == DCT_IZQ ? 7 : 10), y + 18, g_tab_tipo, 0x00111111u); hit(bx, y + 3, 20, 20, H_REGLA_TIPO, 0); }
}
/* de una x de la pantalla a twips desde el margen (a la decima de cm) */
static int32_t regla_tw(int mx) { int32_t tw = (int32_t)((int64_t)(mx - g_regla_x0) * 1500 / (g_z ? g_z : 100)); int32_t q = (tw * 10 + (tw >= 0 ? 283 : -283)) / 567; return q * 567 / 10; }
static void regla_mueve(int mx, int my)                            /* arrastrando una marca: el cambio, en vivo */
{
    struct dc_doc *d = D(); uint32_t a, b; pars(&a, &b);
    struct dc_pfmt f = pf_actual(); int32_t tw = regla_tw(mx), ancho = ancho_texto_tw();
    int r = 0;
    if (g_regla_m == 1) r = dc_pfmt_pon(d, a, b, DCP_PRI, tw - f.izq);
    else if (g_regla_m == 2) { int32_t pri = f.izq + f.pri - tw; r = dc_pfmt_pon(d, a, b, DCP_IZQ, tw) | dc_pfmt_pon(d, a, b, DCP_PRI, pri); }
    else if (g_regla_m == 3) r = dc_pfmt_pon(d, a, b, DCP_IZQ, tw);
    else if (g_regla_m == 4) r = dc_pfmt_pon(d, a, b, DCP_DER, ancho - tw);
    else if (g_regla_m >= 10 && g_regla_m - 10 < (int)f.ntab) {
        struct dc_tab t = f.tab[g_regla_m - 10];
        g_regla_fuera = my > g_regla_y + RG_H + 24 || my < g_regla_y - 24;
        if (tw < 0) tw = 0;
        if (tw != t.pos && !g_regla_fuera) {
            r = dc_pfmt_quita_tab(d, a, b, t.pos) | dc_pfmt_tab(d, a, b, tw, t.tipo, t.relleno);
            struct dc_pfmt g = pf_actual(); for (uint32_t k = 0; k < g.ntab; ++k) if (g.tab[k].pos == tw) g_regla_m = 10 + (int)k;   /* sigue siendo la misma */
        }
    }
    if (r) cambio();
}
static int alto_barra(void) { if (!g_barra) return 0; return BAR_H + (((g_barra == BA_ABRIR || g_barra == BA_IMAGEN) && g_nsug) || g_barra == BA_IA || g_barra == BA_CREA ? 40 : 0); }
static void pinta_barra(int x, int y, int w)
{
    int h = alto_barra(); rect(x, y, w, h, K_BAR); rect(x, y, w, 1, K_LINE);
    int fy = y + h - BAR_H + 9;
    if (g_barra == BA_CAMBIOS) {                                       /* SOMA_1060_CAMBIOS: marcar o no, ir de uno a otro, aceptar y rechazar; y de quien es el del cursor */
        const struct dc_doc *d = DM(); struct dc_cam c; int hay = dc_cam_hay(d), bx = x + 12;
        static const struct { const char *t; int v; } B[] = { { "Marcar", B_CAM_MARCA }, { "Anterior", B_CAM_ANT }, { "Siguiente", B_CAM_SIG }, { "Aceptar", B_CAM_SI }, { "Rechazar", B_CAM_NO }, { "Aceptar todos", B_CAM_SIT }, { "Rechazar todos", B_CAM_NOT } };
        for (int i = 0; i < 7; i++) {
            int bw = tw(B[i].t, 13, 0) + 22; if (!i) bw += 18;
            if (bx + bw > x + w - 12) break;
            boton(bx, fy, bw, i ? B[i].t : 0, !i && d->marcar, B[i].v, 0, i && !hay ? K_FAINT : 0);
            if (!i) { fb_fill_rrect_aa(bx + 9, fy + 9, 12, 12, 6, d->marcar ? 0xFFE05252u : 0xFF3A4658u); tx(bx + 28, fy, 30, B[0].t, 13, d->marcar ? K_ACC2 : K_TXT, 0); }
            bx += bw + (i == 0 || i == 2 || i == 4 ? 14 : 5);
        }
        char t[220]; t[0] = 0;
        if (hay && cam_aqui(&c)) {
            uint32_t n = 0, k = 0; struct dc_pos q = { 0, 0 }; struct dc_cam z; while (dc_cam_sig(d, q, &z)) { n++; if (dc_pos_cmp(z.a, c.a) <= 0) k = n; if (dc_pos_cmp(z.b, q) <= 0) break; q = z.b; if (q.p + 1 == d->np && q.o == d->p[q.p].n) break; }
            num(t, sizeof t, k); cat(t, " de ", sizeof t); num(t, sizeof t, n); cat(t, "   \302\267   ", sizeof t); char u[160]; cam_texto(d, &c, u, sizeof u); cat(t, u, sizeof t);
        } else if (hay) { uint32_t n = dc_cam_cuantos(d); num(t, sizeof t, n); cat(t, n == 1 ? " cambio" : " cambios", sizeof t); }
        else cat(t, d->marcar ? "Todav\303\255a no hay cambios" : "Sin cambios", sizeof t);
        if (bx + 40 < x + w) txc(bx + 6, fy, x + w - 14 - bx - 6, 30, t, 12, K_DIM, 0);
        return;
    }
    if ((g_barra == BA_ABRIR || g_barra == BA_IMAGEN) && g_nsug) {     /* SOMA_445_IMAGENES: tambien las imagenes que hay */
        int sx = x + 12;
        for (int i = 0; i < g_nsug; ++i) {
            const char *b = g_sug[i]; for (const char *z = g_sug[i]; *z; ++z) if (*z == '/') b = z + 1;
            int cw = tw(b, 12, 0) + 22; if (cw > 240) cw = 240;
            if (sx + cw > x + w - 12) break;
            fb_fill_rrect_aa(sx, y + 8, cw, 26, 13, 0xFF1A2333u); txc(sx + 11, y + 8, cw - 22, 26, b, 12, K_TXT, 0); hit(sx, y + 8, cw, 26, H_SUG, i);
            sx += cw + 6;
        }
    }
    if (g_barra == BA_CREA) {                                          /* SOMA_457_MAQUETA: el tipo de documento */
        int sx = x + 12;
        for (int i = 0; i < NTIPOS_MQ; ++i) {
            int cw = tw(TIPOS_MQ[i][0], 12, 0) + 24;
            if (sx + cw > x + w - 12) break;
            fb_fill_rrect_aa(sx, y + 8, cw, 26, 13, 0xFF15304Au); tx(sx + 12, y + 8, 26, TIPOS_MQ[i][0], 12, 0x00BAE6FDu, 0); hit(sx, y + 8, cw, 26, H_CHIP, 100 + i);
            sx += cw + 6;
        }
    }
    if (g_barra == BA_IA) {
        int sx = x + 12;
        for (int i = 0; i < NCHIPS; ++i) {
            int cw = tw(CHIPS[i][0], 12, 0) + 24;
            if (sx + cw > x + w - 12) break;
            fb_fill_rrect_aa(sx, y + 8, cw, 26, 13, 0xFF2A2250u); tx(sx + 12, y + 8, 26, CHIPS[i][0], 12, 0x00DDD6FEu, 0); hit(sx, y + 8, cw, 26, H_CHIP, i);
            sx += cw + 6;
        }
    }
    const char *lab = g_barra == BA_CREA ? "Crear con IA:" : g_barra == BA_VINCULO ? "Texto:" : g_barra == BA_COMENT ? (g_com_edita >= 0 ? "Comentario:" : "Nuevo comentario:") : g_barra == BA_IMAGEN ? "Imagen (PNG, JPEG o GIF):" : g_barra == BA_ABRIR ? "Abrir:" : g_barra == BA_GUARDAR ? "Guardar como:" : g_barra == BA_BUSCAR ? "Buscar:" : g_barra == BA_COLOR ? (g_color_campo == DCC_FONDO ? "Resaltado (#RRGGBB):" : "Color de letra (#RRGGBB):") : "Pide a la IA:";
    int lw = tw(lab, 13, 0); tx(x + 14, fy, 30, lab, 13, K_DIM, 0);
    int fx = x + 24 + lw, bw = 0;
    if (g_barra == BA_VINCULO) {                                       /* SOMA_455_VINCULOS: el texto y la direccion */
        int qw = g_vin_edita ? 132 : 0, fw2 = (w - (fx - x) - 120 - qw - 130) * 2 / 5; if (fw2 < 100) fw2 = 100;
        tf_render(&g_tbarra2, fx, fy, fw2, 30, g_foco == F_BARRA2, "(la direcci\303\263n)", K_TXT); hit(fx, fy, fw2, 30, H_BARRA2, 0);
        int rx = fx + fw2 + 12; tx(rx, fy, 30, "Direcci\303\263n:", 13, K_DIM, 0); rx += tw("Direcci\303\263n:", 13, 0) + 10;
        int fw = w - (rx - x) - 110 - qw - 20; if (fw < 120) fw = 120;
        tf_render(&g_tbarra, rx, fy, fw, 30, g_foco == F_BARRA, "https://www.ejemplo.es  o  nombre@correo.es", K_TXT); hit(rx, fy, fw, 30, H_BARRA, 0);
        int bx2 = rx + fw + 10;
        bx2 += boton(bx2, fy, 100, g_vin_edita ? "Cambiar" : "Insertar", 1, 0, 0, 0) + 4; g_hit[g_nh - 1].tipo = H_BARRA_OK;
        if (g_vin_edita) { boton(bx2, fy, qw - 4, "Quitar v\303\255nculo", 0, 0, 0, 0); g_hit[g_nh - 1].tipo = H_BARRA_ALT; g_hit[g_nh - 1].val = 1; }
        return;
    }
    if (g_barra == BA_BUSCAR) {
        int fw = (w - (fx - x) - 360) / 2; if (fw < 120) fw = 120;
        tf_render(&g_tbarra, fx, fy, fw, 30, g_foco == F_BARRA, "texto", K_TXT); hit(fx, fy, fw, 30, H_BARRA, 0);
        int rx = fx + fw + 10; tx(rx, fy, 30, "por", 13, K_DIM, 0); rx += tw("por", 13, 0) + 10;
        tf_render(&g_tbarra2, rx, fy, fw, 30, g_foco == F_BARRA2, "otro texto", K_TXT); hit(rx, fy, fw, 30, H_BARRA2, 0);
        int bx2 = rx + fw + 10;
        bx2 += boton(bx2, fy, 88, "Siguiente", 1, 0, 0, 0) + 4; g_hit[g_nh - 1].tipo = H_BARRA_OK;
        bx2 += boton(bx2, fy, 96, "Reemplazar", 0, 0, 0, 0) + 4; g_hit[g_nh - 1].tipo = H_BARRA_ALT; g_hit[g_nh - 1].val = 1;
        boton(bx2, fy, 70, "Todos", 0, 0, 0, 0); g_hit[g_nh - 1].tipo = H_BARRA_ALT; g_hit[g_nh - 1].val = 2;
        return;
    }
    if (g_barra == BA_GUARDAR) bw = 5 * 52 + 8;
    int okw = 96, fw = w - (fx - x) - okw - bw - 30; if (fw < 120) fw = 120;
    tf_render(&g_tbarra, fx, fy, fw, 30, g_foco == F_BARRA, g_barra == BA_CREA ? "p. ej. \302\253un informe de 4 p\303\241ginas sobre la energ\303\255a solar, para el ayuntamiento\302\273" : g_barra == BA_IA ? "p. ej. \302\253escribe una carta para pedir un presupuesto\302\273" : g_barra == BA_COLOR ? "#1F4E79" : g_barra == BA_IMAGEN ? "/usuario/Im\303\241genes/foto.jpg" : g_barra == BA_COMENT ? "Escribe el comentario e Intro" : "/usuario/Documentos/...", K_TXT);   /* SOMA_934: el del comentario */
    hit(fx, fy, fw, 30, H_BARRA, 0);
    int bx = fx + fw + 8;
    if (g_barra == BA_GUARDAR) { static const char *const X[] = { ".docx", ".odt", ".pdf", ".md", ".txt" }; for (int i = 0; i < 5; ++i) { int on = termina(g_bbarra, X[i]); fb_fill_rrect_aa(bx, fy, 48, 30, 8, on ? 0xFF1A3558u : 0xFF151E2Eu); tx(bx + (48 - tw(X[i], 12, 0)) / 2, fy, 30, X[i], 12, on ? K_ACC2 : K_TXT, 0); hit(bx, fy, 48, 30, H_BARRA_ALT, i + 1); bx += 52; } bx += 4; }
    boton(bx, fy, okw, g_barra == BA_CREA ? "Crear" : g_barra == BA_IMAGEN ? "Insertar" : g_barra == BA_ABRIR ? "Abrir" : g_barra == BA_GUARDAR ? "Guardar" : g_barra == BA_COLOR ? "Aplicar" : g_barra == BA_COMENT ? (g_com_edita >= 0 ? "Guardar" : "Comentar") : "Pedir", 1, 0, 0, 0); g_hit[g_nh - 1].tipo = H_BARRA_OK;
}
/* texto con ajuste de linea en el panel de la IA; devuelve la altura */
static int texto_ajustado(int x, int y, int w, int y0, int y1, const char *s, int px, uint32_t col)
{
    int lh = px + 7, yy = y;
    const char *p = s;
    while (*p) {
        const char *fin = p; while (*fin && *fin != '\n') fin++;
        const char *a = p;
        if (a == fin) { yy += lh / 2; }
        while (a < fin) {
            const char *b = a, *ult = 0;
            while (b < fin) { const char *c = b; while (c < fin && *c != ' ') c++; char t[600]; int n = (int)(c - a); if (n > 599) n = 599; for (int i = 0; i < n; i++) t[i] = a[i]; t[n] = 0; if (tw(t, px, 0) > w && ult) break; ult = c; b = c < fin ? c + 1 : c; if (tw(t, px, 0) > w) break; }
            const char *e = ult ? ult : fin; if (e == a) e = fin;
            if (yy + lh > y0 && yy < y1) { char t[600]; int n = (int)(e - a); if (n > 599) n = 599; for (int i = 0; i < n; i++) t[i] = a[i]; t[n] = 0; tx(x, yy, lh, t, px, col, 0); }
            yy += lh;
            a = e; while (a < fin && *a == ' ') a++;
        }
        p = *fin ? fin + 1 : fin;
    }
    return yy - y;
}
static void pinta_ia(int x, int y, int w, int h)
{
    rect(x, y, w, h, 0x00111827u); rect(x, y, 1, h, K_LINE);
    tx(x + 16, y + 8, 30, "Asistente de escritura (IA)", 14, 0x00C4B5FDu, WF_BOLD);
    boton(x + w - 40, y + 8, 30, "\303\227", 0, 0, 0, 0); g_hit[g_nh - 1].tipo = H_IA_BTN; g_hit[g_nh - 1].val = IA_CIERRA;
    int yy = y + 46;
    txc(x + 16, yy, w - 32, 20, g_ia_orden, 12, K_DIM, WF_ITALIC); yy += 26;
    int st = doc_ia_estado();
    int botones = st == DIA_LISTA ? 44 : st == DIA_ERROR ? 44 : 0;
    int y0 = yy, y1 = y + h - botones - 10;
    hit(x, y0, w, y1 - y0, H_IA_TXT, 0);
    if (st == DIA_PENSANDO) {
        static const char *const P[] = { "Pensando", "Pensando.", "Pensando..", "Pensando..." };
        tx(x + 16, yy, 24, P[(timer_get_uptime_ms() / 400) % 4], 13, K_TXT, 0);
        txc(x + 16, yy + 26, w - 32, 20, g_ia_sel ? "Con el texto elegido." : "Con todo el documento.", 12, K_FAINT, 0);
        return;
    }
    if (st == DIA_NADA) { txc(x + 16, yy, w - 32, 24, "Elige texto y p\303\255dele algo a la IA.", 13, K_DIM, 0); return; }
    /* vista previa sin las marcas de Markdown (lo que se inserta lleva el formato) */
    static char vista[16384]; { const char *s = doc_ia_texto(); uint32_t k = 0; int ini = 1;
      while (*s && k + 8 < sizeof vista) {
          if (ini) { while (*s == '#') s++; if (s[0] == ' ' && s[-1] == '#') s++; if (s[0] == '>' && s[1] == ' ') s += 2; if ((s[0] == '-' || s[0] == '*') && s[1] == ' ') { vista[k++] = (char)0xE2; vista[k++] = (char)0x80; vista[k++] = (char)0xA2; vista[k++] = ' '; s += 2; } }
          ini = 0;
          if ((s[0] == '*' && s[1] == '*') || (s[0] == '~' && s[1] == '~')) { s += 2; continue; }
          if (s[0] == '<' && (s[1] == 'u' || (s[1] == '/' && s[2] == 'u'))) { while (*s && *s != '>') s++; if (*s) s++; continue; }
          if (*s == '\n') ini = 1;
          vista[k++] = *s++;
      }
      vista[k] = 0; }
    fb_set_clip(x + 1, y0, w - 2, y1 - y0);
    int hh = texto_ajustado(x + 16, y0 - g_ia_scroll, w - 32, y0, y1, vista, 13, st == DIA_ERROR ? 0x00FCA5A5u : K_TXT);
    fb_reset_clip();
    if (g_ia_scroll > hh - (y1 - y0) + 20) g_ia_scroll = hh - (y1 - y0) + 20 > 0 ? hh - (y1 - y0) + 20 : 0;
    int by = y + h - 44, bx = x + 12;
    if (st == DIA_LISTA) {
        if (!doc_ia_es_respuesta() && g_ia_doc == g_doc) {
            if (g_zona < 0) { bx += boton(bx, by, tw("Revisar", 13, 0) + 24, "Revisar", 1, 0, 0, 0) + 6; g_hit[g_nh - 1].tipo = H_IA_BTN; g_hit[g_nh - 1].val = IA_REVISA; }   /* SOMA_1061 */
            const char *rt = g_ia_sel ? "Reemplazar" : "Sustituir todo";
            bx += boton(bx, by, tw(rt, 13, 0) + 20, rt, 0, 0, 0, 0) + 6; g_hit[g_nh - 1].tipo = H_IA_BTN; g_hit[g_nh - 1].val = IA_REEMPLAZA;
        }
        bx += boton(bx, by, tw("Insertar", 13, 0) + 24, "Insertar", 0, 0, 0, 0) + 6; g_hit[g_nh - 1].tipo = H_IA_BTN; g_hit[g_nh - 1].val = IA_INSERTA;
        bx += boton(bx, by, tw("Copiar", 13, 0) + 24, "Copiar", 0, 0, 0, 0) + 6; g_hit[g_nh - 1].tipo = H_IA_BTN; g_hit[g_nh - 1].val = IA_COPIA;
    } else {
        bx += boton(bx, by, tw("Reintentar", 13, 0) + 24, "Reintentar", 1, 0, 0, 0) + 6; g_hit[g_nh - 1].tipo = H_IA_BTN; g_hit[g_nh - 1].val = IA_REPITE;
    }
}
static void pinta_paleta(void)                                     /* SOMA_431_FORMATO: color de letra o resaltado */
{
    int fondo = g_menu == M_FONDO, cols = fondo ? 5 : 10, n = fondo ? 15 : 20, filas = (n + cols - 1) / cols;
    int w = 12 + cols * 28 + 8, h = 6 + 30 + 6 + filas * 28 + 6 + 30 + 6;
    if (w < 200) w = 200;
    int x = g_menu_x, y = g_menu_y;
    if (x + w > g_wx + g_ww) x = g_wx + g_ww - w - 4;
    if (y + h > g_wy + g_wh) y = g_wy + g_wh - h - 4;
    fb_draw_shadow(x, y, w, h, 10, 12, 4, 0x66000000u); fb_fill_rrect_aa(x, y, w, h, 10, 0xFF1A2333u);
    int iy = y + 6;
    tx(x + 18, iy, 30, fondo ? "Sin resaltado" : "Autom\303\241tico", 13, K_TXT, 0); hit(x + 6, iy, w - 12, 30, H_MENU_IT, fondo ? A_FONDO_NADA : A_COLOR_AUTO);
    iy += 36;
    for (int i = 0; i < n; ++i) {
        int cx = x + 12 + (i % cols) * 28, cy = iy + (i / cols) * 28;
        uint32_t c = fondo ? FONDOS[i] : COLORES[i];
        int on = (fondo ? g_ult_fondo : g_ult_color) == c;
        if (on) fb_fill_rrect_aa(cx - 2, cy - 2, 26, 26, 5, 0xFF000000u | K_ACC2);
        rect(cx, cy, 22, 22, c); if (c == 0xFFFFFF || c == 0) { rect(cx, cy, 22, 1, K_LINE); rect(cx, cy + 21, 22, 1, K_LINE); rect(cx, cy, 1, 22, K_LINE); rect(cx + 21, cy, 1, 22, K_LINE); }
        hit(cx, cy, 22, 22, H_MENU_IT, (fondo ? A_FONDO0 : A_COLOR0) + i);
    }
    iy += filas * 28 + 6;
    tx(x + 18, iy, 30, "Otro color\342\200\246", 13, K_TXT, 0); hit(x + 6, iy, w - 12, 30, H_MENU_IT, fondo ? A_FONDO_OTRO : A_COLOR_OTRO);
}
/* SOMA_439_PARRAFO: el panel de parrafo (se queda abierto mientras se cambian cosas) */
static int g_pf_h;
static void pf_paso(int x, int y, const char *val, int am, int ap)    /* [-] valor [+] */
{
    boton(x, y, 26, "\342\210\222", 0, 0, 0, 0); g_hit[g_nh - 1].tipo = H_MENU_IT; g_hit[g_nh - 1].val = am;
    fb_fill_rrect_aa(x + 30, y, 84, 30, 6, 0xFF0F1622u); tx(x + 30 + (84 - tw(val, 13, 0)) / 2, y, 30, val, 13, K_TXT, 0);
    boton(x + 118, y, 26, "+", 0, 0, 0, 0); g_hit[g_nh - 1].tipo = H_MENU_IT; g_hit[g_nh - 1].val = ap;
}
static int pf_chip(int x, int y, const char *t, int on, int act)
{
    int w = tw(t, 12, 0) + 18;
    fb_fill_rrect_aa(x, y + 3, w, 24, 12, on ? 0xFF1A3558u : 0xFF151E2Eu); tx(x + 9, y + 3, 24, t, 12, on ? K_ACC2 : K_TXT, 0);
    hit(x, y + 3, w, 24, H_MENU_IT, act); return w + 6;
}
static void pf_casilla(int x, int y, int w, const char *t, int on, int act)
{
    fb_fill_rrect_aa(x, y + 7, 16, 16, 4, on ? 0xFF000000u | K_ACC : 0xFF0F1622u);
    if (on) { rect(x + 4, y + 15, 3, 2, 0x00FFFFFFu); rect(x + 6, y + 16, 2, 2, 0x00FFFFFFu); for (int k = 0; k < 6; ++k) rect(x + 7 + k, y + 15 - k, 2, 2, 0x00FFFFFFu); }
    tx(x + 26, y, 30, t, 13, K_TXT, 0); hit(x, y, w, 30, H_MENU_IT, act);
}
static void pinta_panel_pf(void)
{
    struct dc_pfmt f = pf_actual(); char t[40];
    int w = 470, h = g_pf_h ? g_pf_h : 480, x = g_menu_x, y = g_menu_y;
    if (x + w > g_wx + g_ww) x = g_wx + g_ww - w - 4;
    if (x < g_wx) x = g_wx + 4;
    if (y + h > g_wy + g_wh) y = g_wy + g_wh - h - 4;
    fb_draw_shadow(x, y, w, h, 10, 12, 4, 0x66000000u); fb_fill_rrect_aa(x, y, w, h, 10, 0xFF1A2333u);
    hit(x, y, w, h, H_MENU_IT, 0);                                   /* lo que no es un control no cierra el panel */
    int lx = x + 16, cx = x + 200, yy = y + 10;
    tx(lx, yy, 26, "P\303\241rrafo", 14, K_ACC2, WF_BOLD); yy += 32;
    tx(lx, yy, 30, "Sangr\303\255a izquierda", 13, K_DIM, 0); cm_txt(t, sizeof t, f.izq); pf_paso(cx, yy, t, A_PF_IZQ_M, A_PF_IZQ_P); yy += 36;
    tx(lx, yy, 30, "Sangr\303\255a derecha", 13, K_DIM, 0); cm_txt(t, sizeof t, f.der); pf_paso(cx, yy, t, A_PF_DER_M, A_PF_DER_P); yy += 36;
    tx(lx, yy, 30, "Primera l\303\255nea", 13, K_DIM, 0);
    { int bx = cx; bx += pf_chip(bx, yy, "Ninguna", f.pri == 0, A_PF_ESP0); bx += pf_chip(bx, yy, "Sangr\303\255a", f.pri > 0, A_PF_ESP1); pf_chip(bx, yy, "Francesa", f.pri < 0, A_PF_ESP2); }
    yy += 34;
    if (f.pri) { cm_txt(t, sizeof t, f.pri < 0 ? -f.pri : f.pri); pf_paso(cx, yy, t, A_PF_PRI_M, A_PF_PRI_P); yy += 36; }
    rect(lx, yy + 2, w - 32, 1, K_LINE); yy += 8;
    tx(lx, yy, 30, "Espacio antes", 13, K_DIM, 0); pt_txt(t, sizeof t, f.antes); pf_paso(cx, yy, t, A_PF_ANT_M, A_PF_ANT_P); yy += 36;
    tx(lx, yy, 30, "Espacio despu\303\251s", 13, K_DIM, 0); pt_txt(t, sizeof t, f.despues); pf_paso(cx, yy, t, A_PF_DES_M, A_PF_DES_P); yy += 36;
    tx(lx, yy, 30, "Interlineado", 13, K_DIM, 0);
    { int m = f.inter_modo == DCI_MULT, bx = cx;
      bx += pf_chip(bx, yy, "Sencillo", m && f.inter == 100, A_PF_INT0); bx += pf_chip(bx, yy, "1,15", m && f.inter == 115, A_PF_INT1);
      bx += pf_chip(bx, yy, "1,5", m && f.inter == 150, A_PF_INT2); pf_chip(bx, yy, "Doble", m && f.inter == 200, A_PF_INT3); }
    yy += 34;
    { int bx = cx; bx += pf_chip(bx, yy, "M\303\272ltiple", f.inter_modo == DCI_MULT, A_PF_MOD0); bx += pf_chip(bx, yy, "M\303\255nimo", f.inter_modo == DCI_MINIMO, A_PF_MOD1); pf_chip(bx, yy, "Exacto", f.inter_modo == DCI_EXACTO, A_PF_MOD2); }
    yy += 34;
    if (f.inter_modo == DCI_MULT) { t[0] = 0; num(t, sizeof t, f.inter / 100); cat(t, ",", sizeof t); char c[3] = { (char)('0' + f.inter / 10 % 10), (char)('0' + f.inter % 10), 0 }; cat(t, c, sizeof t); }
    else pt_txt(t, sizeof t, f.inter);
    pf_paso(cx, yy, t, A_PF_VAL_M, A_PF_VAL_P); yy += 38;
    rect(lx, yy + 2, w - 32, 1, K_LINE); yy += 8;
    pf_casilla(lx, yy, w - 32, "Salto de p\303\241gina antes", (f.marcas & DCM_SALTO) != 0, A_PF_SALTO); yy += 30;
    pf_casilla(lx, yy, w - 32, "Conservar con el siguiente", (f.marcas & DCM_JUNTO) != 0, A_PF_JUNTO); yy += 30;
    pf_casilla(lx, yy, w - 32, "Conservar las l\303\255neas juntas", (f.marcas & DCM_ENTERO) != 0, A_PF_ENTERO); yy += 34;
    { int bx = lx;
      if (f.ntab) { t[0] = 0; cat(t, "Quitar las tabulaciones (", sizeof t); num(t, sizeof t, f.ntab); cat(t, ")", sizeof t); bx += pf_chip(bx, yy, t, 0, A_PF_TABS); }
      pf_chip(bx, yy, "Volver al formato del estilo", 0, A_PF_QUITA); }
    yy += 38;
    g_pf_h = yy - y;
}
/* SOMA_440_PAGINA: el panel de pagina: a la izquierda el papel y los margenes; a la derecha el encabezado y el pie */
static int g_pg_h;
static void pinta_panel_pg(void)
{
    struct dc_pag g; dc_pag_de(DM(), &g); char t[40];
    int w = 770, h = g_pg_h ? g_pg_h : 400, x = g_menu_x, y = g_menu_y;
    if (x + w > g_wx + g_ww) x = g_wx + g_ww - w - 4;
    if (x < g_wx) x = g_wx + 4;
    if (y + h > g_wy + g_wh) y = g_wy + g_wh - h - 4;
    if (y < g_wy) y = g_wy;
    fb_draw_shadow(x, y, w, h, 10, 12, 4, 0x66000000u); fb_fill_rrect_aa(x, y, w, h, 10, 0xFF1A2333u);
    hit(x, y, w, h, H_MENU_IT, 0);                                   /* lo que no es un control no cierra el panel */
    int lx = x + 16, vx = x + 112, yy = y + 10;
    tx(lx, yy, 26, "P\303\241gina", 14, K_ACC2, WF_BOLD); yy += 34;
    int horiz = g.ancho > g.alto, y1 = yy;
    static const char *const TN[4] = { "A4", "A5", "Carta", "Oficio" };
    tx(lx, y1, 30, "Tama\303\261o", 13, K_DIM, 0);
    { int bx = vx; for (int k = 0; k < 4; ++k) bx += pf_chip(bx, y1, TN[k], g.ancho == TAM_PAG[k][horiz] && g.alto == TAM_PAG[k][!horiz], A_PG_TAM0 + k); }
    y1 += 34; tx(lx, y1, 30, "Orientaci\303\263n", 13, K_DIM, 0);
    { int bx = vx; bx += pf_chip(bx, y1, "Vertical", !horiz, A_PG_VERT); pf_chip(bx, y1, "Horizontal", horiz, A_PG_HORIZ); }
    y1 += 34; tx(lx, y1, 30, "M\303\241rgenes", 13, K_DIM, 0);
    { static const char *const MN[4] = { "Normal", "Estrecho", "Moderado", "Ancho" }; int bx = vx;
      for (int k = 0; k < 4; ++k) bx += pf_chip(bx, y1, MN[k], g.sup == MAR_PAG[k][0] && g.inf == MAR_PAG[k][0] && g.izq == MAR_PAG[k][1] && g.der == MAR_PAG[k][1], A_PG_MAR0 + k); }
    y1 += 38;
    static const char *const ML[4] = { "Superior", "Inferior", "Izquierdo", "Derecho" };
    const uint16_t MV[4] = { g.sup, g.inf, g.izq, g.der };
    for (int k = 0; k < 4; ++k) { tx(lx, y1, 30, ML[k], 13, K_DIM, 0); cm_txt(t, sizeof t, MV[k]); pf_paso(vx, y1, t, A_PG_SUP_M + 2 * k, A_PG_SUP_P + 2 * k); y1 += 36; }
    /* a la derecha */
    int cx = x + 450, cv = x + 606, y2 = yy;
    rect(cx - 16, yy, 1, 300, K_LINE);
    tx(cx, y2, 30, "Encabezado y pie", 13, K_DIM, 0);
    { int bx = cx + 130; bx += pf_chip(bx, y2, "Encabezado", 0, A_ZONA_CAB); pf_chip(bx, y2, "Pie", 0, A_ZONA_PIE); }
    y2 += 34; tx(cx, y2, 30, "N\303\272mero de p\303\241gina", 13, K_DIM, 0);
    y2 += 30; { int bx = cx; bx += pf_chip(bx, y2, "Abajo, centro", 0, A_PG_NUM0); bx += pf_chip(bx, y2, "Abajo, derecha", 0, A_PG_NUM1); }
    y2 += 30; { int bx = cx; bx += pf_chip(bx, y2, "Arriba, derecha", 0, A_PG_NUM2); pf_chip(bx, y2, "P\303\241gina X de Y", 0, A_PG_NUM3); }
    y2 += 36; pf_casilla(cx, y2, 290, "Primera p\303\241gina diferente", (g.marcas & DCG_PRIMERA) != 0, A_PG_PRIMERA); y2 += 36;
    tx(cx, y2, 30, "Encabezado a", 13, K_DIM, 0); cm_txt(t, sizeof t, g.cab); pf_paso(cv, y2, t, A_PG_CAB_M, A_PG_CAB_P); y2 += 36;
    tx(cx, y2, 30, "Pie a", 13, K_DIM, 0); cm_txt(t, sizeof t, g.pie); pf_paso(cv, y2, t, A_PG_PIE_M, A_PG_PIE_P); y2 += 36;
    tx(cx, y2, 30, "Empezar en", 13, K_DIM, 0); t[0] = 0; num(t, sizeof t, g.inicio); pf_paso(cv, y2, t, A_PG_INI_M, A_PG_INI_P); y2 += 38;
    { const struct dc_doc *d = DM(); int bx = cx;
      if (!dc_zona_vacia(d->zona[DCZ_CAB]) || !dc_zona_vacia(d->zona[DCZ_CAB1])) bx += pf_chip(bx, y2, "Quitar el encabezado", 0, A_PG_QUITA_CAB);
      if (!dc_zona_vacia(d->zona[DCZ_PIE]) || !dc_zona_vacia(d->zona[DCZ_PIE1])) pf_chip(bx, y2, "Quitar el pie", 0, A_PG_QUITA_PIE); }
    y2 += 36;
    g_pg_h = (y1 > y2 ? y1 : y2) + 6 - y;
}
/* SOMA_444_TABLAS: el panel de tabla: la rejilla para insertar y, en una tabla, lo de la tabla (se queda abierto) */
#define TB_PANEL_H0 (10 + 32 + TB_REJ_F * 24 + 10 + 6)               /* la rejilla */
#define TB_PANEL_H1 (10 + 32 + 32 + 36 + 34 + 36 + 38 + 34)          /* y lo de la tabla */
static void pinta_panel_tb(void)
{
    struct dc_doc *d = D(); const struct dc_tbl *t = d ? dc_tabla_de(d, g_cur.p) : 0;
    int w = 440, h = TB_PANEL_H0 + (t ? TB_PANEL_H1 : 0), x = g_menu_x, y = g_menu_y;
    if (x + w > g_wx + g_ww) x = g_wx + g_ww - w - 4;
    if (x < g_wx) x = g_wx + 4;
    if (y + h > g_wy + g_wh) y = g_wy + g_wh - h - 4;
    if (y < g_wy) y = g_wy;
    fb_draw_shadow(x, y, w, h, 10, 12, 4, 0x66000000u); fb_fill_rrect_aa(x, y, w, h, 10, 0xFF1A2333u);
    hit(x, y, w, h, H_MENU_IT, 0);
    int lx = x + 16, yy = y + 10; char e[40];
    tx(lx, yy, 26, "Insertar una tabla", 14, K_ACC2, WF_BOLD);
    int rf = g_tb_rej >= 0 ? g_tb_rej / TB_REJ_C : -1, rc = g_tb_rej >= 0 ? g_tb_rej % TB_REJ_C : -1;
    e[0] = 0; if (g_tb_rej >= 0) { num(e, sizeof e, rc + 1); cat(e, " \303\227 ", sizeof e); num(e, sizeof e, rf + 1); }
    tx(x + 250, yy, 26, e[0] ? e : "columnas \303\227 filas", 13, K_DIM, 0);
    yy += 32;
    for (int f = 0; f < TB_REJ_F; ++f) for (int c = 0; c < TB_REJ_C; ++c) {
        int cx = lx + c * 24, cy = yy + f * 24, on = f <= rf && c <= rc;
        rect(cx, cy, 20, 20, on ? 0x00F59E0Bu : 0x00F4F6F9u); if (!on) { rect(cx, cy, 20, 1, 0x009AA4B2u); rect(cx, cy + 19, 20, 1, 0x009AA4B2u); rect(cx, cy, 1, 20, 0x009AA4B2u); rect(cx + 19, cy, 1, 20, 0x009AA4B2u); }
        hit(cx, cy, 22, 22, H_MENU_IT, A_TB_REJ0 + f * TB_REJ_C + c);
    }
    yy += TB_REJ_F * 24 + 10;
    if (t) {
        rect(lx, yy, w - 32, 1, K_LINE); yy += 10;
        tx(lx, yy, 26, "Esta tabla", 14, K_ACC2, WF_BOLD); yy += 32;
        { int bx = lx; bx += pf_chip(bx, yy, "Fila arriba", 0, A_TB_FILA_ARR); bx += pf_chip(bx, yy, "Fila abajo", 0, A_TB_FILA_ABA); pf_chip(bx, yy, "Quitar la fila", 0, A_TB_QUITA_FILA); } yy += 32;
        { int bx = lx; bx += pf_chip(bx, yy, "Columna a la izquierda", 0, A_TB_COL_IZQ); bx += pf_chip(bx, yy, "A la derecha", 0, A_TB_COL_DER); pf_chip(bx, yy, "Quitar", 0, A_TB_QUITA_COL); } yy += 36;
        int modo = t->marcas & 3;
        tx(lx, yy, 30, "Bordes", 13, K_DIM, 0);
        { int bx = lx + 90; bx += pf_chip(bx, yy, "Todos", modo == DCB_TODOS, A_TB_BORDE0); bx += pf_chip(bx, yy, "Exterior", modo == DCB_FUERA, A_TB_BORDE1); pf_chip(bx, yy, "Ninguno", modo == DCB_NADA, A_TB_BORDE2); }
        yy += 34; pf_casilla(lx, yy, w - 32, "Repetir la primera fila en cada p\303\241gina", (t->marcas & DCT_CAB) != 0, A_TB_CAB); yy += 36;
        tx(lx, yy, 30, "Sombreado", 13, K_DIM, 0);
        { uint32_t fo = d->p[g_cur.p].fondo; int bx = lx + 90;
          bx += pf_chip(bx, yy, "Sin", !fo, A_TB_FONDO0);
          for (int k = 0; k < 10; ++k) { int cx = bx + k * 26, on = fo == DC_RGB(TB_FONDOS[k]);
              if (on) fb_fill_rrect_aa(cx - 2, yy + 3, 24, 24, 5, 0xFF000000u | K_ACC2);
              rect(cx, yy + 5, 20, 20, TB_FONDOS[k]); hit(cx, yy + 5, 20, 20, H_MENU_IT, A_TB_FONDO0 + 1 + k); } }
        yy += 38;
        pf_chip(lx, yy, "Quitar la tabla", 0, A_TB_QUITA); yy += 34;
    }
    (void)yy;
}
static void pinta_menu(void)
{
    if (!g_menu) return;
    if (g_menu == M_TABLA) { pinta_panel_tb(); return; }             /* SOMA_444_TABLAS */
    if (g_menu == M_COLOR || g_menu == M_FONDO) { pinta_paleta(); return; }
    if (g_menu == M_PARRAFO) { pinta_panel_pf(); return; }
    if (g_menu == M_PAGINA) { pinta_panel_pg(); return; }              /* SOMA_440_PAGINA */
    int x = g_menu_x, y = g_menu_y;
    int w = 0; for (int i = 0; i < g_nmi; ++i) { int t = tw(g_mi[i].t, 13, g_mi[i].fl) + 40; if (t > w) w = t; }
    if (w < 180) w = 180;
    /* SOMA_517_FUENTES: un menu largo (las fuentes) baja a filas de 24 px y, si aun no cabe, va en dos columnas */
    int rh = 30, cols = 1, filas = g_nmi;
    if (filas * rh + 12 > g_wh - 8) rh = 24;
    if (filas * rh + 12 > g_wh - 8) { cols = 2; filas = (g_nmi + 1) / 2; }
    int cw = w; w = cw * cols;
    int h = filas * rh + 12;
    if (x + w > g_wx + g_ww) x = g_wx + g_ww - w - 4;
    if (y + h > g_wy + g_wh) y = g_wy + g_wh - h - 4;
    if (y < g_wy) y = g_wy;
    fb_draw_shadow(x, y, w, h, 10, 12, 4, 0x66000000u); fb_fill_rrect_aa(x, y, w, h, 10, 0xFF1A2333u);
    for (int i = 0; i < g_nmi; ++i) {
        int c = i / filas, iy = y + 6 + (i % filas) * rh, ix = x + c * cw;
        if (g_mi[i].on) fb_fill_rrect_aa(ix + 6, iy, cw - 12, rh, 6, 0xFF1A3558u);
        tx(ix + 18, iy, rh, g_mi[i].t, 13, g_mi[i].on ? K_ACC2 : K_TXT, g_mi[i].fl);
        hit(ix + 6, iy, cw - 12, rh, H_MENU_IT, g_mi[i].id);
    }
}
static void pinta_pie(int x, int y, int w)
{
    struct dc_doc *d = D();
    rect(x, y, w, ST_H, g_msg[0] && g_msg_err ? 0x003B1111u : K_BAR); rect(x, y, w, 1, K_LINE);
    if (g_msg[0]) { txc(x + 14, y, w - 28, ST_H, g_msg, 12, g_msg_err ? 0x00FCA5A5u : K_ACC2, 0); return; }
    char t[300]; t[0] = 0;
    uint32_t pw, pc; dc_cuenta(DM(), &pw, &pc);
    int pag = pag_cursor() + 1;                                     /* SOMA_440_PAGINA */
    if (g_zona >= DCZ_N) { cat(t, "Nota ", sizeof t); char n[12] = ""; num(n, sizeof n, (uint32_t)dc_nota_orden(DM(), g_zona - DCZ_N)); cat(t, n, sizeof t); cat(t, "   \302\267   ", sizeof t); }   /* SOMA_459_NOTAS */
    else if (g_zona >= 0) cat(t, g_zona & 1 ? "Pie de p\303\241gina   \302\267   " : "Encabezado   \302\267   ", sizeof t);
    cat(t, "P\303\241gina ", sizeof t); num(t, sizeof t, pag); cat(t, " de ", sizeof t); num(t, sizeof t, g_maq.npag ? g_maq.npag : 1);
    cat(t, "   \302\267   ", sizeof t); num(t, sizeof t, pw); cat(t, pw == 1 ? " palabra" : " palabras", sizeof t);
    {   /* SOMA_454_ORTOGRAFIA: las faltas (un clic: la siguiente) */
        uint32_t nf = ort_cuenta();
        if (nf) { int x0 = x + 14 + tw(t, 12, 0); cat(t, "   \302\267   ", sizeof t); num(t, sizeof t, nf); cat(t, nf == 1 ? " falta de ortograf\303\255a" : " faltas de ortograf\303\255a", sizeof t); hit(x0, y, x + 14 + tw(t, 12, 0) - x0, ST_H, H_MENU_IT, A_ORT_SIG); }
    }
    { struct dc_pos a, b; if (sel(&a, &b)) { struct dc_doc x; if (!sub_doc(d, a, b, &x)) { uint32_t sw, sc; dc_cuenta(&x, &sw, &sc); cat(t, " (", sizeof t); num(t, sizeof t, sw); cat(t, " elegidas)", sizeof t); dc_libera(&x); } } }
    {   /* SOMA_455_VINCULOS: el vinculo del cursor (un clic: abrirlo) */
        uint16_t e = vin_cursor(0, 0);
        if (e) { int x0 = x + 14 + tw(t, 12, 0); char u[90]; cpy(u, dc_url(e), sizeof u); if (sl(dc_url(e)) > 80) { u[77] = '.'; u[78] = '.'; u[79] = '.'; u[80] = 0; }
                 cat(t, "   \302\267   V\303\255nculo: ", sizeof t); cat(t, u, sizeof t); cat(t, " (Ctrl+clic)", sizeof t); hit(x0, y, x + 14 + tw(t, 12, 0) - x0, ST_H, H_MENU_IT, A_VIN_ABRE); }
    }
    if (DM()->marcar) cat(t, "   \302\267   Marcando cambios", sizeof t);    /* SOMA_1060 */
    cat(t, "   \302\267   ", sizeof t); cat(t, doc_titulo(g_doc), sizeof t); if (doc_cambiado(g_doc)) cat(t, " (sin guardar)", sizeof t);
    txc(x + 14, y, w - 28, ST_H, t, 12, K_DIM, 0);
}
/* SOMA_457_MAQUETA: la ventana con un documento maquetado (HTML o LaTeX): su barra, sus paginas (o su fuente), la barra de crear con
 * IA y el pie con el estado del motor */
void doc_gui_maquetado(const char *ruta)
{
    doc_gui_init();
    if (ruta && ruta[0]) layout_abre_fuente_ruta(ruta);
    g_maqv = 1; g_menu = M_NADA; if (g_barra && g_barra != BA_CREA) cierra_barra();
    g_maqv_ver = 0; ++g_ver;
}
void doc_gui_maquetado_fuente(const char *src, uint32_t n, const char *ruta)
{
    doc_gui_init();
    layout_abre_fuente(src, n, ruta);
    g_maqv = 1; g_menu = M_NADA; ++g_ver;
}
int doc_gui_en_maquetado(void) { return g_maqv; }
static void pinta_maquetado(int x, int y, int w, int h)
{
    int by = y + 8, bx = x + 10, vf = layout_viendo_fuente(), hay = layout_hay();
    rect(x, y, w, 8 + 2 * 38, K_BAR); rect(x, y + 8 + 2 * 38 - 1, w, 1, K_LINE);
    bx += boton_menu(bx, by, "Archivo", g_menu == M_ARCHIVO, B_ARCHIVO, 0) + 12;
    bx += boton(bx, by, tw("Documento", 13, 0) + 22, "Documento", !vf, B_MQ_DOC, 0, 0) + 2;
    bx += boton(bx, by, tw("Fuente", 13, 0) + 22, "Fuente", vf, B_MQ_SRC, 0, 0) + 12;
    bx += boton(bx, by, 30, "\342\210\222", 0, B_MQ_ZM, 0, 0) + 2;
    { char z[16]; layout_zoom_txt(z, sizeof z); tx(bx + (60 - tw(z, 12, 0)) / 2, by, 30, z, 12, K_DIM, 0); bx += 62; }
    bx += boton(bx, by, 30, "+", 0, B_MQ_ZP, 0, 0) + 12;
    if (hay) {
        bx += boton(bx, by, tw("Recargar", 13, 0) + 22, "Recargar", 0, B_MQ_RECARGA, 0, 0) + 4;
        bx += boton(bx, by, tw("Editar la fuente", 13, 0) + 22, "Editar la fuente", 0, B_MQ_EDITA, 0, 0) + 4;
        bx += boton(bx, by, tw("Copiar la fuente", 13, 0) + 22, "Copiar la fuente", 0, B_MQ_COPIA, 0, 0) + 4;
    }
    by += 38; bx = x + 10;
    if (hay) {
        int oc = layout_ocupado();
        bx += boton(bx, by, 60, "PDF", 0, B_MQ_PDF, 0, oc ? K_DIM : 0) + 4;
        bx += boton(bx, by, 64, "HTML", 0, B_MQ_HTML, 0, oc ? K_DIM : 0) + 12;
        bx += boton(bx, by, tw("Revisar con IA", 13, 0) + 22, "Revisar con IA", 0, B_MQ_REVISA, 0, 0x00A78BFAu) + 4;
        bx += boton(bx, by, tw("Convertir en editable", 13, 0) + 22, "Convertir en editable", 0, B_MQ_EDITABLE, 0, 0) + 4;   /* SOMA_458_CONVIERTE */
    }
    bx += boton(bx, by, tw("Crear con IA", 13, WF_BOLD) + 22, "Crear con IA", g_barra == BA_CREA, B_MQ_CREA, WF_BOLD, g_barra == BA_CREA ? 0 : 0x00A78BFAu) + 4;
    if (D()) bx += boton(bx, by, tw("Maquetar el editable", 13, 0) + 22, "Maquetar el editable", 0, B_MQ_DESDE, 0, 0) + 12;   /* SOMA_458_CONVIERTE */
    {   const char *t = "Volver al documento editable"; int bw = tw(t, 13, 0) + 22;
        boton(x + w - bw - 10 > bx ? x + w - bw - 10 : bx, by, bw, t, 0, B_MQ_VUELVE, 0, 0); }
    int tb = 8 + 2 * 38, hb = alto_barra();
    g_mq_x = x; g_mq_y = y + tb; g_mq_w = w; g_mq_h = h - tb - hb - ST_H;
    if (g_mq_h > 40) layout_area(g_mq_x, g_mq_y, g_mq_w, g_mq_h);
    if (g_barra) pinta_barra(x, y + h - hb - ST_H, w);
    {   /* el pie: el aviso del motor (o el de la ventana) y lo que es el documento */
        int py = y + h - ST_H; rect(x, py, w, ST_H, g_msg[0] && g_msg_err ? 0x003B1111u : K_BAR); rect(x, py, w, 1, K_LINE);
        int ok = 1; const char *e = layout_estado(&ok); char info[96]; layout_info(info, sizeof info);
        int iw = info[0] ? tw(info, 12, 0) : 0;
        if (info[0]) tx(x + w - 14 - iw, py, ST_H, info, 12, K_DIM, 0);
        const char *m = g_msg[0] ? g_msg : e;
        fb_fill_rrect_aa(x + 12, py + ST_H / 2 - 4, 8, 8, 4, (g_msg[0] ? !g_msg_err : ok) ? 0xFF34D399u : 0xFFF87171u);
        txc(x + 26, py, w - 60 - iw, ST_H, m && m[0] ? m : "Maquetaci\303\263n: HTML y LaTeX, en p\303\241ginas.", 12, g_msg[0] && g_msg_err ? 0x00FCA5A5u : K_TXT, 0);
    }
    pinta_menu();
}
void doc_gui_render(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int focused)
{
    doc_gui_init(); g_nh = 0; g_nimgpos = 0;
    int x = (int)wx, y = (int)wy, w = (int)ww, h = (int)wh;
    g_wx = x; g_wy = y; g_ww = w; g_wh = h;
    fb_fill_rect(wx, wy, ww, wh, K_WIN);
    if (asegura_doc() < 0) { tx(x + 20, y + 20, 30, "No se pudo crear el documento (sin memoria).", 14, K_RED, 0); return; }
    g_ver_doc = doc_version();
    if (g_maqv) { g_maqv_ver = layout_version(); pinta_maquetado(x, y, w, h); if (selector_activo(&g_sel)) selector_dibuja(&g_sel, x, y, w, h, g_sel_mx, g_sel_my); return; }   /* SOMA_457_MAQUETA */
    pinta_barra_herr(x, y, w);
    int hb = alto_barra();
    int pw = g_ia_panel && w > 900 ? PANEL_W : 0;
    int ay = y + g_tb_h, ah = h - g_tb_h - hb - ST_H;
    if (ah > 40 + RG_H) { pinta_documento(x, ay + RG_H, w - pw, ah - RG_H, focused); pinta_regla(x, ay, w - pw); }   /* SOMA_439_PARRAFO: la regla encima */
    else if (ah > 40) pinta_documento(x, ay, w - pw, ah, focused);
    if (pw) pinta_ia(x + w - pw, ay, pw, ah);
    if (g_barra) pinta_barra(x, y + h - hb - ST_H, w);
    pinta_pie(x, y + h - ST_H, w);
    pinta_menu();
    if (selector_activo(&g_sel)) selector_dibuja(&g_sel, x, y, w, h, g_sel_mx, g_sel_my);   /* SOMA_926_SELECTOR: encima de todo */
}

/* ---------------------------------------------------------------- raton */
static int pos_en(int mx, int my, struct dc_pos *out)              /* punto de la pantalla -> posicion en el documento */
{
    struct dc_doc *d = D(); struct maq *m = MQ(); if (!m->nl) return 0;
    g_md = d;
    if (g_zona >= 0) {                                               /* SOMA_440_PAGINA: en el encabezado o pie que se edita */
        int ox, oy; zona_origen(g_zona_pag, g_zona & 1, m->alto, &ox, &oy);
        int yy = my - oy, xx = mx - ox; uint32_t best = 0;
        for (uint32_t k = 0; k < m->nl; k++) { best = k; if (yy < m->l[k].y + m->l[k].h) break; }
        const struct lin *l = &m->l[best];
        out->p = l->p; out->o = pos_de_x(&d->p[l->p], l, xx);
        return 1;
    }
    int PH = g_geo.H;
    int ry = my - g_ay + g_scroll - GAP; int pag = ry / (PH + GAP); if (ry < 0) pag = 0;
    if (pag >= m->npag) pag = m->npag - 1;
    int yy = ry - pag * (PH + GAP) - g_geo.top[pag ? 1 : 0];
    int xx = mx - g_px0 - g_geo.izq;
    uint32_t lo = 0, hi = m->nl; while (lo < hi) { uint32_t mid = (lo + hi) / 2; if (m->l[mid].pag < pag) lo = mid + 1; else hi = mid; }
    if (lo >= m->nl) lo = m->nl - 1;
    uint32_t best = lo;
    {   /* SOMA_444_TABLAS: la linea bajo el punto (en una tabla hay varias a la misma altura: la de esa columna) */
        int64_t mejor = -1;
        for (uint32_t k = lo; k < m->nl && m->l[k].pag == pag; k++) {
            const struct lin *c = &m->l[k];
            int dy = yy < c->y ? c->y - yy : yy >= c->y + c->h ? yy - (c->y + c->h) + 1 : 0;
            int dx = xx < c->x0 ? c->x0 - xx : xx > c->x0 + c->ancho ? xx - (c->x0 + c->ancho) : 0;
            int64_t v = (int64_t)dy * 4096 + dx;
            if (mejor < 0 || v < mejor) { mejor = v; best = k; }
        }
    }
    const struct lin *l = &m->l[best];
    out->p = l->p; out->o = pos_de_x(&d->p[l->p], l, xx);
    return 1;
}
static int doc_gui_click_(int32_t mx, int32_t my)
{
    ++g_ver;
    doc_gui_init(); if (asegura_doc() < 0) return 0;
    int shift = keyboard_shift_held();
    for (int i = g_nh - 1; i >= 0; i--) {
        struct hit *t = &g_hit[i]; if (mx < t->x || mx >= t->x + t->w || my < t->y || my >= t->y + t->h) continue;
        if (g_menu && t->tipo != H_MENU_IT) { g_menu = M_NADA; if (t->tipo != H_BOTON) return 0; }
        if (t->tipo != H_BOTON && t->tipo != H_MENU_IT) g_cerrar_armado = 0;
        switch (t->tipo) {
        case H_BOTON: boton_accion(t->val, t->x, t->y + t->h + 4); return 0;
        case H_MENU_IT: {
            int mm = g_menu, x0 = g_menu_x, y0 = g_menu_y;
            if (mm == M_PARRAFO && (!t->val || (t->val >= A_PF0 && t->val < A_PF_FIN))) { if (t->val) accion(t->val); g_menu = M_PARRAFO; g_menu_x = x0; g_menu_y = y0; return 0; }   /* SOMA_439_PARRAFO: el panel sigue abierto */
            if (mm == M_PAGINA && (!t->val || (t->val >= A_PG0 && t->val < A_PG_FIN && t->val != A_PG_QUITA_CAB && t->val != A_PG_QUITA_PIE))) { if (t->val) accion(t->val); g_menu = M_PAGINA; g_menu_x = x0; g_menu_y = y0; return 0; }   /* SOMA_440_PAGINA */
            if (mm == M_TABLA && (!t->val || (t->val >= A_TB_FILA_ARR && t->val < A_TB_FIN && t->val != A_TB_QUITA))) {
                if (t->val) accion(t->val);
                g_menu = M_TABLA; g_menu_x = x0; g_menu_y = y0; return 0; }   /* SOMA_444_TABLAS */
            g_menu = M_NADA; accion(t->val); return 0; }
        case H_BARRA: g_foco = F_BARRA; tf_press(&g_tbarra, mx, my, shift); return 0;
        case H_BARRA2: g_foco = F_BARRA2; tf_press(&g_tbarra2, mx, my, shift); return 0;
        case H_BARRA_OK: barra_ok(0); return 0;
        case H_BARRA_ALT: barra_ok(t->val); return 0;
        case H_SUG: if (t->val < g_nsug) { if (g_barra == BA_IMAGEN) inserta_imagen(g_sug[t->val]); else abre(g_sug[t->val]); } return 0;
        case H_CHIP:
            if (t->val >= 100 && t->val < 100 + NTIPOS_MQ) { char q[400]; cpy(q, TIPOS_MQ[t->val - 100][1], sizeof q); cat(q, g_bbarra, sizeof q); tf_set(&g_tbarra, q); g_foco = F_BARRA; return 0; }   /* SOMA_457_MAQUETA */
            if (t->val >= 0 && t->val < NCHIPS) ia_pide(CHIPS[t->val][1]);
            return 0;
        case H_IA_BTN:
            if (t->val == IA_CIERRA) { g_ia_panel = 0; if (doc_ia_estado() != DIA_PENSANDO) doc_ia_olvida(); }
            else if (t->val == IA_INSERTA) ia_aplica(0);
            else if (t->val == IA_REEMPLAZA) ia_aplica(1);
            else if (t->val == IA_REVISA) ia_revisa();
            else if (t->val == IA_COPIA) { const char *s = doc_ia_texto(); clip_set_text(s, sl(s)); avisa("Copiado."); }
            else if (t->val == IA_REPITE) { char o[400]; cpy(o, g_ia_orden, sizeof o); if (g_ia_sel && g_ia_docver == doc_version()) { g_anc = g_ia_a; g_cur = g_ia_b; } doc_ia_olvida(); ia_pide(o); }
            return 0;
        case H_IA_TXT: return 0;
        case H_IMG_ASA: {                                              /* SOMA_445_IMAGENES: el tamano, arrastrando la esquina */
            struct dc_doc *dd = D(); if (t->val < 0 || (uint32_t)t->val >= dd->nimg) return 0;
            paso(0); g_img_k = t->val; g_img_x0 = mx; g_img_w0 = dd->img[t->val].ancho; g_img_h0 = dd->img[t->val].alto; g_arrastra = 6; return 0; }
        case H_TB_COL: {                                               /* SOMA_444_TABLAS: el ancho de una columna, arrastrando su borde */
            const struct dc_tbl *tt = dc_tabla_de(D(), (uint32_t)(t->val / 64));
            if (!tt || t->val % 64 >= tt->ncol) return 0;
            paso(0); g_tb_p0 = t->val / 64; g_tb_col = t->val % 64; g_tb_x0 = mx; g_tb_w0 = tt->ancho[g_tb_col]; g_arrastra = 5; return 0; }
        case H_REGLA_TIPO: g_tab_tipo = (g_tab_tipo + 1) % DCT_N; return 0;   /* SOMA_439_PARRAFO: la regla */
        case H_REGLA_M: paso(0); g_regla_m = t->val; g_regla_fuera = 0; g_arrastra = 3; return 0;
        case H_REGLA: {
            int32_t tw = regla_tw(mx); uint32_t a, b; pars(&a, &b);
            if (tw > 0 && tw < ancho_texto_tw()) { paso(0); if (dc_pfmt_tab(D(), a, b, tw, g_tab_tipo, 0)) cambio(); }
            return 0; }
        case H_VBAR: { int total = pag_y(g_maq.npag); g_scroll = (int)((int64_t)(my - g_ay) * total / (g_ah ? g_ah : 1)) - g_ah / 2; g_arrastra = 2; return 0; }
        case H_NOTA: {                                                 /* SOMA_459_NOTAS: un clic en una nota la edita, donde se pulsa */
            if (g_foco) g_foco = F_NADA;
            if (g_zona != DCZ_N + t->val) { entra_nota((uint32_t)t->val, 1); prepara(g_z); }
            struct dc_pos x; if (pos_en(mx, my, &x)) { g_cur = x; if (!shift) g_anc = x; g_fmt_ok = 0; g_xdeseado = -1; g_arrastra = 1; ++g_ver; }
            return 0; }
        case H_COM: case H_COM_BTN: {                                  /* SOMA_934_COMENTARIOS: un globo: el cursor a lo comentado */
            int k = t->tipo == H_COM ? t->val : t->val / 4, b = t->tipo == H_COM ? -1 : t->val % 4;
            if (g_zona >= 0) sale_zona();
            struct dc_pos a2, b2; if (!dc_com_rango(D(), k, &a2, &b2)) return 0;
            if (g_foco == F_BARRA && g_barra == BA_COMENT && b < 0) return 0;
            g_cur = g_anc = a2; g_fmt_ok = 0; g_xdeseado = -1; g_foco = F_NADA; ++g_ver;
            if (b == 0) com_abre(); else if (b == 1) com_hecho(k); else if (b == 2) com_quita(k);
            return 0; }
        case H_ZONA_BTN:                                               /* SOMA_440_PAGINA */
            if (t->val == ZB_PAG) escribe(DC_CAMPO_PAG, 3); else if (t->val == ZB_NPAG) escribe(DC_CAMPO_NPAG, 3); else sale_zona();
            return 0;
        case H_PAG: {
            if (g_foco) { g_foco = F_NADA; }
            uint64_t now = timer_get_uptime_ms();
            int dx = mx - g_ult_x, dy = my - g_ult_y;
            if (now - g_ult_clic < 450 && dx * dx + dy * dy < 36) g_nclics++; else g_nclics = 1;
            g_ult_clic = now; g_ult_x = mx; g_ult_y = my;
            {   /* SOMA_440_PAGINA: por encima del texto, el encabezado; por debajo, el pie (uno vacio se abre con doble clic) */
                int pg = t->val, ry = my - (g_ay - g_scroll + pag_y(pg)), k = pg ? 1 : 0, pie = ry > g_geo.bot[k];
                int zi = ry < g_geo.top[k] || pie ? zona_de(&g_geo.g, pg, pie) : -1;
                if (zi >= 0 && (g_zona == zi || !dc_zona_vacia(DM()->zona[zi]) || g_nclics >= 2)) {
                    if (g_zona != zi || g_zona_pag != pg) { entra_zona(zi, pg); prepara(g_z); if (g_nclics >= 2) { g_nclics = 0; return 0; } }
                } else if (g_zona >= 0) { sale_zona(); prepara(g_z); }
            }
            for (int q = g_nimgpos - 1; q >= 0; q--) {                   /* SOMA_445_IMAGENES: un clic en una imagen la elige */
                const struct imgpos *ip = &g_imgpos[q];
                if (mx < ip->x || mx >= ip->x + ip->w || my < ip->y || my >= ip->y + ip->h) continue;
                struct dc_pos a = { ip->p, ip->o }, b = { ip->p, ip->o + 3 }; g_anc = a; g_cur = b; g_fmt_ok = 0; g_xdeseado = -1; g_nclics = 0; ++g_ver;
                return 0;
            }
            struct dc_pos x; if (!pos_en(mx, my, &x)) return 0;
            if ((keyboard_ctrl_held() || g_nclics == 2) && !shift && g_zona < 0) {   /* SOMA_459_NOTAS: Ctrl+clic (o doble clic) en una llamada: a su nota */
                const struct dc_par *q = &D()->p[x.p]; int nk = dc_nota_en(q, x.o); if (!nk && x.o >= 3) nk = dc_nota_en(q, x.o - 3);
                if (nk) { g_nclics = 0; entra_nota((uint32_t)nk - 1, 1); return 0; }
            }
            if (keyboard_ctrl_held() && !shift) {                         /* SOMA_455_VINCULOS: Ctrl+clic en un vinculo lo abre */
                const struct dc_par *q = &D()->p[x.p]; uint16_t e = 0;
                if (x.o < q->n) e = dc_atr_de(D(), q->f[x.o])->enl;
                if (!e && x.o > 0) e = dc_atr_de(D(), q->f[dc_ant(q, x.o)])->enl;
                if (e) { g_cur = g_anc = x; g_nclics = 0; ++g_ver; vinculo_abre(e); return 0; }
            }
            if (g_nclics == 2) { struct dc_pos a, b; palabra_en(x, &a, &b); g_anc = a; g_cur = b; g_fmt_ok = 0; g_xdeseado = -1; ++g_ver; if (g_brocha_on) brocha_aplica(); return 0; }
            if (g_nclics >= 3) { struct dc_pos a = { x.p, 0 }, b = { x.p, D()->p[x.p].n }; g_anc = a; g_cur = b; g_nclics = 0; ++g_ver; if (g_brocha_on) brocha_aplica(); return 0; }
            g_cur = x; if (!shift) g_anc = x; g_fmt_ok = 0; g_xdeseado = -1; g_arrastra = 1; ++g_ver;
            return 0; }
        }
        return 0;
    }
    g_menu = M_NADA;
    if (g_maqv) { g_foco = F_NADA; (void)layout_area_raton(mx, my, g_mq_x, g_mq_y, g_mq_w, g_mq_h, 0, 1, 1); }   /* SOMA_457_MAQUETA: la barra de desplazamiento */
    return 0;
}
int doc_gui_click(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh)
{
    (void)wx; (void)wy; (void)ww; (void)wh;
    if (selector_activo(&g_sel)) { ++g_ver; (void)sel_fin_doc(selector_clic(&g_sel, mx, my)); return 0; }   /* SOMA_926_SELECTOR: 0 = nada mas */
    return doc_gui_click_(mx, my);
}
int doc_gui_mouse(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int wheel, int held, int rclick)
{
    int r = 0; doc_gui_init(); if (asegura_doc() < 0) return 0;
    int dentro = mx >= (int32_t)wx && my >= (int32_t)wy && mx < (int32_t)(wx + ww) && my < (int32_t)(wy + wh);
    if (selector_activo(&g_sel)) {                                    /* SOMA_926_SELECTOR: la rueda mueve su lista; el raton resalta */
        int mov = mx != g_sel_mx || my != g_sel_my; g_sel_mx = mx; g_sel_my = my; (void)rclick;
        if (selector_arrastra(&g_sel, mx, my, held)) mov = 1;          /* SOMA_930: se mueve arrastrando la cabecera */
        if (wheel && dentro) { selector_rueda(&g_sel, -wheel); mov = 1; }
        if (mov) ++g_ver;
        return mov;
    }
    g_sel_mx = mx; g_sel_my = my;
    if (g_maqv) {                                                     /* SOMA_457_MAQUETA: la rueda y el arrastre de la barra */
        if (held && g_foco == F_BARRA && g_tbarra.dragging) return tf_drag(&g_tbarra, mx, my, held);
        return layout_area_raton(mx, my, g_mq_x, g_mq_y, g_mq_w, g_mq_h, wheel, held, 0);
    }
    if (held) {
        if (g_foco == F_BARRA && g_tbarra.dragging) { if (tf_drag(&g_tbarra, mx, my, held)) r = 1; }
        else if (g_foco == F_BARRA2 && g_tbarra2.dragging) { if (tf_drag(&g_tbarra2, mx, my, held)) r = 1; }
        else if (g_arrastra == 1) {
            struct dc_pos x;
            if (my > g_ay + g_ah - 10) { g_scroll += 24; r = 1; }
            if (my < g_ay + 10) { g_scroll -= 24; r = 1; }
            if (pos_en(mx, my, &x) && dc_pos_cmp(x, g_cur)) { g_cur = x; r = 1; }
        } else if (g_arrastra == 3) { regla_mueve(mx, my); r = 1;     /* SOMA_439_PARRAFO */
        } else if (g_arrastra == 6) {                                 /* SOMA_445_IMAGENES: en vivo, con su proporcion, hasta el ancho del texto */
            struct dc_doc *dd = D();
            if (g_img_k >= 0 && (uint32_t)g_img_k < dd->nimg) {
                int32_t an = g_img_w0 + (int32_t)((int64_t)(mx - g_img_x0) * 1500 / (g_z ? g_z : 100)), mx_ = ancho_util_tw();
                if (an > mx_) an = mx_;
                if (an < DC_IMG_MIN) an = DC_IMG_MIN;
                int32_t al = (int32_t)((int64_t)an * g_img_h0 / (g_img_w0 ? g_img_w0 : 1));
                if (dc_img_tam(dd, g_img_k, an, al)) { cambio(); r = 1; }
            }
        } else if (g_arrastra == 5) {                                 /* SOMA_444_TABLAS: en vivo, de 0,5 en 0,5 mm */
            int32_t tw = g_tb_w0 + (int32_t)((int64_t)(mx - g_tb_x0) * 1500 / (g_z ? g_z : 100)); tw = (tw + 14) / 28 * 28;
            const struct dc_tbl *tt = dc_tabla_de(D(), (uint32_t)g_tb_p0);
            if (tt && g_tb_col < tt->ncol && tt->ancho[g_tb_col] != tw && dc_tabla_ancho(D(), (uint32_t)g_tb_p0, g_tb_col, tw)) { cambio(); r = 1; }
        } else if (g_arrastra == 2) { int total = pag_y(g_maq.npag); int s = (int)((int64_t)(my - g_ay) * total / (g_ah ? g_ah : 1)) - g_ah / 2; if (s != g_scroll) { g_scroll = s; r = 1; } }
    } else if (g_held_ant) { if (g_arrastra == 1 && g_brocha_on) { brocha_aplica(); r = 1; }
        if (g_arrastra == 3 && g_regla_m >= 10 && g_regla_fuera) {     /* SOMA_439_PARRAFO: la tabulacion arrastrada fuera de la regla se quita */
            struct dc_pfmt f = pf_actual(); uint32_t a, b; pars(&a, &b);
            if (g_regla_m - 10 < (int)f.ntab && dc_pfmt_quita_tab(D(), a, b, f.tab[g_regla_m - 10].pos)) cambio();
            r = 1;
        } g_arrastra = 0; if (g_foco == F_BARRA) tf_drag(&g_tbarra, mx, my, 0); if (g_foco == F_BARRA2) tf_drag(&g_tbarra2, mx, my, 0); }
    g_held_ant = held;
    if (g_menu == M_TABLA) {                                          /* SOMA_444_TABLAS: la rejilla sigue al raton */
        int k = -1;
        for (int i = g_nh - 1; i >= 0; i--) { struct hit *t = &g_hit[i];
            if (mx < t->x || mx >= t->x + t->w || my < t->y || my >= t->y + t->h) continue;
            if (t->tipo == H_MENU_IT && t->val >= A_TB_REJ0 && t->val < A_TB_REJ0 + TB_REJ_F * TB_REJ_C) k = t->val - A_TB_REJ0;
            break; }
        if (k != g_tb_rej) { g_tb_rej = k; r = 1; }
    }
    if (rclick && dentro && mx >= g_ax && my >= g_ay && mx < g_ax + g_aw && my < g_ay + g_ah) {
        struct dc_pos a, b, x; int en_img = 0;
        for (int q = g_nimgpos - 1; q >= 0 && !en_img; q--) {          /* SOMA_445_IMAGENES: sobre una imagen, la elige (y su menu) */
            const struct imgpos *ip = &g_imgpos[q];
            if (mx >= ip->x && mx < ip->x + ip->w && my >= ip->y && my < ip->y + ip->h) { struct dc_pos i0 = { ip->p, ip->o }, i1 = { ip->p, ip->o + 3 }; g_anc = i0; g_cur = i1; en_img = 1; }
        }
        if (!en_img && !sel(&a, &b) && pos_en(mx, my, &x)) { g_cur = g_anc = x; }
        abre_menu(M_CTX, mx, my); r = 1;
    }
    if (wheel && dentro && !g_menu) {
        if (g_ia_panel && mx > g_ax + g_aw) { g_ia_scroll -= rueda_px(wheel, 40); if (g_ia_scroll < 0) g_ia_scroll = 0; }
        else if (keyboard_ctrl_held()) { g_zoom += wheel > 0 ? 10 : -10; if (g_zoom < 50) g_zoom = 50; if (g_zoom > 250) g_zoom = 250; }
        else g_scroll -= rueda_px(wheel, 60);
        r = 1;
    }
    if (r) ++g_ver;
    return r;
}

/* ---------------------------------------------------------------- teclado */
int doc_gui_key(char ch)
{
    int c = (uint8_t)ch, ctrl = keyboard_ctrl_held(), shift = keyboard_shift_held(); ++g_ver;
    doc_gui_init(); if (asegura_doc() < 0) return c != 27;
    if (selector_activo(&g_sel)) return sel_fin_doc(selector_tecla(&g_sel, ch));   /* SOMA_926_SELECTOR */
    struct dc_doc *d = D();
    if (g_menu) { if (c == 27) { g_menu = M_NADA; return 1; } g_menu = M_NADA; }
    if (g_foco == F_BARRA || g_foco == F_BARRA2) {
        if (c == 27) { cierra_barra(); return 1; }
        if (c == 9 && (g_barra == BA_BUSCAR || g_barra == BA_VINCULO)) { g_foco = g_foco == F_BARRA ? F_BARRA2 : F_BARRA; return 1; }   /* SOMA_455_VINCULOS */
        int r = tf_key(g_foco == F_BARRA ? &g_tbarra : &g_tbarra2, ch, ctrl, shift);
        if (r == TF_ENTER) barra_ok(0);
        return 1;
    }
    if (g_maqv) {                                                     /* SOMA_457_MAQUETA */
        if (c == 27) { if (g_barra) { cierra_barra(); return 1; } return 0; }
        if (ctrl && c == 15) { abre_barra(BA_ABRIR); return 1; }
        if (ctrl && c == 14) { accion(A_NUEVO); return 1; }
        if (ctrl && c == 16) { (void)layout_exportar("pdf"); return 1; }
        (void)layout_area_tecla((char)c, ctrl);
        return 1;
    }
    if (c == 27) {
        if (g_brocha_on) { g_brocha_on = 0; avisa("Brocha dejada."); return 1; }   /* SOMA_431_FORMATO */
        if (g_barra) { cierra_barra(); return 1; }
        if (g_ia_panel) { g_ia_panel = 0; if (doc_ia_estado() != DIA_PENSANDO) doc_ia_olvida(); return 1; }
        struct dc_pos a, b; if (sel(&a, &b)) { g_anc = g_cur; return 1; }
        if (g_zona >= 0) { sale_zona(); return 1; }                    /* SOMA_440_PAGINA */
        return 0;
    }
    /* UTF-8 por bytes */
    if (c >= 0x80 && !ctrl) {
        if (c >= 0xC0) { g_u8[0] = (uint8_t)c; g_u8n = 1; g_u8need = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2; return 1; }
        if (g_u8n && g_u8n < 4) { g_u8[g_u8n++] = (uint8_t)c; if (g_u8n == g_u8need) { escribe((const char *)g_u8, (uint32_t)g_u8n); g_u8n = 0; } }
        return 1;
    }
    g_u8n = 0;
    if (ctrl) {
        switch (c) {
        case 2: formato(shift ? DCF_SUB : DCF_B); return 1;          /* SOMA_431_FORMATO: Ctrl+Mayus+B subindice, Ctrl+Mayus+P superindice (como LibreOffice) */
        case ' ': quita_formato(); return 1;                          /* Ctrl+Espacio: sin formato */
        case '>': crece(1); return 1;                                 /* Ctrl+Mayus+. / , : letra mas grande / pequena */
        case '<': crece(-1); return 1;
        case 9: formato(DCF_I); return 1;
        case 21: formato(DCF_U); return 1;
        case 26: deshace(shift); return 1;
        case 25: deshace(1); return 1;
        case 19: guarda(0); return 1;
        case 15: abre_barra(BA_ABRIR); return 1;
        case 6: case 8: abre_barra(BA_BUSCAR); return 1;
        case 14: accion(A_NUEVO); return 1;
        case 11: abre_barra(BA_VINCULO); return 1;                     /* SOMA_455_VINCULOS: Ctrl+K, como en Word */
        case 16: if (shift) formato(DCF_SUP); else exporta(".pdf"); return 1;
        case 1: accion(A_TODO); return 1;
        case 12: alinea(DCA_IZQ); return 1;
        case 5: if (shift) cam_marca(); else alinea(DCA_CENTRO); return 1;   /* SOMA_1060_CAMBIOS: Ctrl+Mayus+E, como en Word */
        case 18: alinea(DCA_DER); return 1;
        case 31: g_zoom = g_zoom + 10 > 250 ? 250 : g_zoom + 10; g_seguir = 1; return 1;
        case 30: g_zoom = g_zoom - 10 < 50 ? 50 : g_zoom - 10; g_seguir = 1; return 1;
        case 13: case 10: salto_pagina(); return 1;                    /* SOMA_439_PARRAFO: Ctrl+Intro, salto de pagina */
        case '1': pf_inter(DCI_MULT, 100); return 1;                    /* Ctrl+1, Ctrl+5, Ctrl+2: interlineado */
        case '5': pf_inter(DCI_MULT, 150); return 1;
        case '2': pf_inter(DCI_MULT, 200); return 1;
        default: return 1;
        }
    }
    switch (c) {
    case 2: { struct dc_pos a, b; if (!shift && sel(&a, &b)) { mueve_a(a, 0); return 1; } struct dc_pos x = g_cur; if (x.o) x.o = dc_ant(&d->p[x.p], x.o); else if (x.p) { x.p--; x.o = d->p[x.p].n; } mueve_a(x, shift); g_xdeseado = -1; return 1; }
    case 6: { struct dc_pos a, b; if (!shift && sel(&a, &b)) { mueve_a(b, 0); return 1; } struct dc_pos x = g_cur; if (x.o < d->p[x.p].n) x.o = dc_sig(&d->p[x.p], x.o); else if (x.p + 1 < d->np) { x.p++; x.o = 0; } mueve_a(x, shift); g_xdeseado = -1; return 1; }
    case 16: sube_baja(-1, shift); return 1;
    case 14: sube_baja(1, shift); return 1;
    case 1: inicio_fin(0, shift); g_xdeseado = -1; return 1;
    case 5: inicio_fin(1, shift); g_xdeseado = -1; return 1;
    case 28: pagina_arriba_abajo(-1, shift); return 1;
    case 29: pagina_arriba_abajo(1, shift); return 1;
    case 13: case 10: intro(); return 1;
    case 8: case 127: borra(0); return 1;
    case 4: borra(1); return 1;
    case 9: if (d->p[g_cur.p].tabla && dc_tabla_de(d, g_cur.p)) { tb_tab(shift); return 1; } escribe("\t", 1); return 1;   /* SOMA_444_TABLAS */
    default: break;
    }
    if (c >= 32) { char s[1] = { (char)c }; escribe(s, 1); return 1; }
    return 1;
}
