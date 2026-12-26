/* SOMA_1136_WEBGL: el lenguaje de sombreado de WebGL (GLSL ES 1.00 y 3.00). sl.c lo analiza y lo pasa a una lista de operaciones sobre
 * escalares; vm.inc las ejecuta por tandas de SL_N carriles (pixeles o vertices a la vez), con SSE2 o con AVX2. */
#ifndef SOMA_GL_SL_H
#define SOMA_GL_SL_H
#include <stdint.h>
#include <stddef.h>
#define SL_N 64
#define SL_NOM 260                      /* lo que cabe de un nombre */
#define SL_MAXVAR 64                     /* escalares interpolados entre los dos sombreadores (16 vec4) */
enum { SB_VOID, SB_FLOAT, SB_INT, SB_UINT, SB_BOOL, SB_STRUCT, SB_SAM };   /* SB_SAM + k: muestreadores */
enum { SS_2D, SS_CUBE, SS_3D, SS_2DA, SS_2DS, SS_CUBES, SS_2DAS, SS_I2D, SS_ICUBE, SS_I3D, SS_I2DA, SS_U2D, SS_UCUBE, SS_U3D, SS_U2DA, SS_NUM };
struct sl_ty { uint8_t b, c, r, prec; int16_t s; int32_t n; };             /* base, columnas, filas; s: estructura; n: 0 = no es una lista */

enum { /* a, b, c: registros; d: destino */
    OP_NOP, OP_MOV, OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MAD, OP_NEG, OP_MIN, OP_MAX, OP_FLOOR, OP_CEIL, OP_TRUNC, OP_ROUND, OP_FRACT, OP_ABS, OP_SIGN, OP_SQRT, OP_RSQ,
    OP_EXP2, OP_LOG2, OP_EXP, OP_LOG, OP_POW, OP_SIN, OP_COS, OP_TAN, OP_ASIN, OP_ACOS, OP_ATAN, OP_ATAN2, OP_SINH, OP_COSH, OP_TANH, OP_ASINH, OP_ACOSH, OP_ATANH,
    OP_FLT, OP_FLE, OP_FEQ, OP_FNE, OP_SEL /* a ? b : c */, OP_ISNAN, OP_ISINF,
    OP_IADD, OP_ISUB, OP_IMUL, OP_IDIV, OP_IMOD, OP_UDIV, OP_UMOD, OP_INEG, OP_IMIN, OP_IMAX, OP_UMIN, OP_UMAX, OP_IABS, OP_ISIGN,
    OP_ILT, OP_ILE, OP_ULT, OP_ULE, OP_IEQ, OP_INE, OP_AND, OP_OR, OP_XOR, OP_ANDN /* a & ~b */, OP_NOT, OP_SHL, OP_SHR, OP_USHR,
    OP_F2I, OP_F2U, OP_I2F, OP_U2F, OP_B2F, OP_B2I, OP_PURAS,
    OP_DFDX = OP_PURAS, OP_DFDY, OP_LDU /* d = uniforme[a + imm] (como mucho b) */, OP_LDX /* d = R[aux[imm + a]], c = cuantos */, OP_TEX /* imm: aux */, OP_TEXTAM, OP_F2H, OP_H2F,
    OP_SALTA /* si a es todo 0, a imm */, OP_FINSALTO, OP_BUCLE, OP_FINBUCLE /* si a no es todo 0, a imm */
};
struct sl_in { uint16_t op, d, a, b, c, x; uint32_t imm; };
/* OP_TEX, en aux: [0] ranura del uniforme, [1] TX_*, [2..5] destinos, [6..8] coordenadas, [9] referencia o capa, [10] sesgo o nivel, [11..16] derivadas, [17..19] desplazamiento entero */
enum { TX_BIAS = 1, TX_LOD = 2, TX_GRAD = 4, TX_FETCH = 8, TX_SOMBRA = 16, TX_DESP = 32, TX_VERT = 64 };
#define TX_AUX 20

struct sl_var { char nom[SL_NOM]; struct sl_ty t; int slot, tam, usado, loc, plano, bloque; };  /* slot: primer escalar; tam: escalares. En los de salida, loc es layout(location) */
struct sl_miembro { char nom[SL_NOM]; struct sl_ty t; int slot, off, paso, mpaso, fila; };     /* de un bloque de uniformes: donde esta en std140 */
struct sl_bloque { char nom[64], inst[64]; int n, tam, m0, nm, usado, bind; };
struct sl_st { char nom[64]; int nc; struct { char nom[SL_NOM]; struct sl_ty t; int off; } *c; int tam; };

enum { SI_FRAGX, SI_FRAGY, SI_FRAGZ, SI_FRAGW, SI_FRENTE, SI_PUNTOX, SI_PUNTOY, SI_VERT, SI_INST, SI_NUM };
struct sl_prog {
    int refs, frag, version, err; char log[2048]; uint32_t nlog;
    struct sl_var *uni, *ent, *sal; int nuni, nent, nsal, tuni, tent, tsal;                 /* uniformes; attribute o varying de entrada; varying u out de salida */
    struct sl_st *st; int nst; struct sl_miembro *mb; int nmb; struct sl_bloque *bl; int nbl;
    /* codigo */
    struct sl_in *pre, *cod; uint32_t npre, ncod; uint32_t *aux; uint32_t naux; uint32_t nreg;
    struct { uint16_t reg; uint32_t v; } *cte; uint32_t ncte; struct { uint16_t reg; uint16_t slot; } *ru; uint32_t nru; struct { uint16_t reg, slot; } *re; uint32_t nre;   /* constantes, uniformes y entradas que se cargan */
    uint16_t *rs; int32_t esp[SI_NUM];                                                    /* registro de cada escalar de salida (0xFFFF: no se escribe); entradas propias (-1 no se usa) */
    int32_t rpos[4], rtam, rcolor[8][4], rprof, rmata; int ncolor, usa_deriv, usa_data;     /* gl_Position, gl_PointSize, gl_FragColor/gl_FragData/out, gl_FragDepth, discard */
    uint8_t tcolor[8];                                                                    /* SB_* de cada color */
    int ptam, temprano, hay_tex, reparte;                                              /* reparte: gl_FragColor va a todos los destinos */
};
struct sl_prog *sl_compila(const char *src, uint32_t n, int frag, int gl2, uint32_t ext);
void sl_libera(struct sl_prog *p);
int sl_tam(const struct sl_prog *p, struct sl_ty t);                                       /* escalares que ocupa */
const char *sl_nombre(const struct sl_prog *p, struct sl_ty t);
enum { SLX_DERIV = 1, SLX_FDEPTH = 2, SLX_DBUF = 4, SLX_LOD = 8 };                          /* extensiones encendidas (WebGL 1) */

/* ---- ejecutar ---- */
struct sl_ej { uint32_t *r; const uint32_t *uni; void *tex; void (*texf)(struct sl_ej *e, const uint32_t *aux, int n); void (*tamf)(struct sl_ej *e, const uint32_t *aux, int n); uint32_t cap; };
void sl_corre4(const struct sl_prog *p, struct sl_ej *e, const struct sl_in *c, uint32_t nc, int n);
void sl_corre8(const struct sl_prog *p, struct sl_ej *e, const struct sl_in *c, uint32_t nc, int n);
extern void (*sl_corre)(const struct sl_prog *p, struct sl_ej *e, const struct sl_in *c, uint32_t nc, int n);
#endif
