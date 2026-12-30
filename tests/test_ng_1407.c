/* SOMA_1407_NEOGEO_ENSAMBLADOR: el ensamblador de los proyectos de Neo Geo (neo_ens.c). Los archivos, en memoria. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "neo_ens.h"
#include "ng_ens_1407.h"

void *deco_alloc(uint32_t n) { return malloc(n ? n : 1); }
void deco_free(void *p) { free(p); }
void rng_bytes(void *p, size_t n); void rng_bytes(void *p, size_t n) { memset(p, 0, n); }
static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static struct { const char *r; uint8_t *d; int n; int mio; } F[16]; static int NF;
static void pon(const char *r, const void *d, int n) { for (int i = 0; i < NF; i++) if (!strcmp(F[i].r, r)) { if (F[i].mio) free(F[i].d); F[i].d = malloc((size_t)n + 1); memcpy(F[i].d, d, (size_t)n); F[i].n = n; F[i].mio = 1; return; }
    F[NF].r = r; F[NF].d = malloc((size_t)n + 1); memcpy(F[NF].d, d, (size_t)n); F[NF].n = n; F[NF++].mio = 1; }
static int lee(void *c, const char *r, uint8_t **d) { (void)c; for (int i = 0; i < NF; i++) if (!strcmp(F[i].r, r)) { *d = malloc((size_t)F[i].n + 1); memcpy(*d, F[i].d, (size_t)F[i].n); return F[i].n; } return -1; }
static const struct deco_es ES = { 0, 0, lee, 0, 0, 0 };
static struct nens_res r; static int x;
static void monta(const char *t) { static const struct nens_def D[] = { { "PROYECTO_NGH", 0x1407 } }; nens_libera(&r); pon("a.asm", t, (int)strlen(t)); x = nens_monta(&ES, "a.asm", D, 1, &r); }
/* los bytes de P desde off, en hexadecimal */
static const uint8_t *P(uint32_t o) { return r.neo + 4096 + o; }
static const char *hx(const uint8_t *b, int n) { static char h[400]; for (int i = 0; i < n; i++) snprintf(h + i * 2, 3, "%02x", b[i]); return h; }
static void da_(int l, const char *t, const char *h) { monta(t); int n = (int)strlen(h) / 2; total++; if (x || strcmp(hx(P(0), n), h)) { fallos++; printf("FALLO linea %d: %s -> %s, y no %s\n", l, t, x ? r.err.d : hx(P(0), n), h); } }
#define DA(t, h) da_(__LINE__, t, h)
static void mal_(int l, const char *t, const char *q) { monta(t); total++; if (x != DECO_E_ENSAMBLA || !r.err.d || !strstr(r.err.d, q)) { fallos++; printf("FALLO linea %d: %s -> %d %s (se esperaba: %s)\n", l, t, x, r.err.d ? r.err.d : "", q); } }
#define MAL(t, q) mal_(__LINE__, t, q)

int main(void)
{
    setvbuf(stdout, 0, _IONBF, 0);
    /* lo que saca GNU as de dos programas al azar */
    monta(FTE_68K); CK(!x && r.u_p == sizeof BIN_68K && !memcmp(P(0), BIN_68K, sizeof BIN_68K), "68000: como GNU as (%s)", r.err.d ? r.err.d : "bytes distintos");
    monta(FTE_Z80); CK(!x && r.u_m == sizeof BIN_Z80 && !memcmp(P(r.p + r.s), BIN_Z80, sizeof BIN_Z80), "Z80: como GNU as (%s)", r.err.d ? r.err.d : "bytes distintos");
    /* expresiones */
    DA(" dc.w 1+2*3,(1+2)*3,-7/2,7%4,1<<4|1,$ff&~$f,3>2,2>=3,1==1&&0,5^1", "00070009fffd0003001100f00001000000000004");
    DA(" dc.l $12_34,0x10,%1010,0b11,'AB','ABCD',1_000", "00001234000000100000000a0000000300004142" "41424344000003e8");
    DA(" dc.b \"Hola\\n\",0,-1,255", "486f6c610a00ffff"); DA("A = 5\nB equ A*2\n dc.w B,C\nC = B+1", "000a000b");
    DA("x set 1\n dc.b x\nx set x+1\n dc.b x\n", "0102"); DA(" dc.w alto($12345678),bajo($12345678),color(31,0,1),color(0,31,30)", "123456785f00" "20ff");
    DA(" dc.w *,*\n dc.l PROYECTO_NGH,P_TAM", "00000002" "0000140700080000"); DA("a: dc.b definido(a),definido(b),definido(c)\nb: even", "01000000");
    /* etiquetas y tamanos */
    DA("uno: nop\n.b: bra .b\ndos: nop\n.b: bra .b", "4e7160fe4e7160fe"); DA(" bra f\nf: nop", "600000024e71"); DA(" bra f\n nop\nf: nop", "60024e714e71"); DA(" bra.w f\n nop\nf: nop", "600000044e714e71");
    DA("v = $100000\n move v,d0\n move.w v+2,v.l\n clr.b $10.w\n jmp l\nl: rts", "303900100000" "33f9001000020010" "0000" "42380010" "4ef80018" "4e75");
    DA(" lea t(pc),a0\n move.w (4,a0,d1),d2\n move.b (a0,d1.l),d3\n move.w (t,pc,d0),d1\nt: dc.w 9", "41fa000e34301004163018003" "23b00020009");
    /* lo que se deja decir como se quiera */
    DA(" move.l d0,a0\n add.w #1,a1\n cmp.b #1,(a0)\n cmp.w (a0)+,(a1)+\n eor #3,d1\n and #$fe,ccr\n lsl d0\n move #5,d0\n bhs *-2\n", "2040d2fc00010c100001b3480a410003023c00fee348303c0005" "64fc");
    DA(" exg.l d0,a0\n btst #3,d1\n bset #3,(a0)\n swap.w d1\n movep.w (a0),d1\n moveq.l #-1,d7", "c188080100030" "8d000034841030800007eff");
    /* secciones: lo que vale una etiqueta en cada una */
    monta("seccion c\n ds.b 128*3\nheroe: ds.b 10\nmalo: dc.b 1\nseccion s\n ds.b 64\nletra: dc.b 5\nseccion v1\n ds.b 1\nvoz: dc.b 7\nseccion ram\nvidas: ds.w 1\nmapa: ds.b 3\n even\nfin: ds.l 2\nseccion ramz\nzz: ds.b 2\nzy: ds.b 1\n"
          "seccion p\n dc.l heroe,malo,letra,voz,vidas,mapa,fin,zy\n seccion banco 2\nlejos: dc.w banco(lejos)\n seccion p\n dc.l lejos\n dc.w banco(lejos)\n seccion m\n ld a,(zz)\n");
    CK(!x && !strcmp(hx(P(0), 38), "00000003" "00000004" "00000002" "00000001" "00100000" "00100002" "00100006" "0000f802" "00200000" "0002"), "secciones: %s", x ? r.err.d : hx(P(0), 38));
    CK(!x && r.p == 5u << 20 && r.bancos == 3 && !strcmp(hx(P(3u << 20), 2), "0002") && r.u_ram == 14 && r.u_ramz == 3 && P(r.p + r.s)[0] == 0x3A && P(r.p + r.s)[2] == 0xF8 && P(r.p + r.s + r.m)[256] == 7 && P(0)[100] == 0xFF, "bancos y tamanos: P %x", r.p);
    CK(!x && strstr(r.sim.d, "00200000 b2 lejos\n") && strstr(r.sim.d, "00100000 ram vidas\n") && strstr(r.sim.d, "00000003 c  heroe\n") && r.simbolos == 13, "la lista de simbolos: %s", r.sim.d ? r.sim.d : "");
    monta("seccion c\n ds.b 17*1024*1024\n seccion v1\n ds.b 5*1024*1024\nseccion s\n ds.b $20001\n seccion m\n ds.b $20001"); CK(!x && r.c == 32u << 20 && r.v1 == 8u << 20 && r.s == 0x80000 && r.m == 0x40000 && r.p == 0x80000, "tamanos redondeados a chips: C %x V %x S %x M %x", r.c, r.v1, r.s, r.m);
    monta("seccion c\n ds.b 128*1024*1024\n seccion banco 7\n ds.b $100000"); CK(!x && r.c == 128u << 20 && r.p == 9u << 20, "el cartucho mas grande: %s", r.err.d ? r.err.d : "");
    /* macros, repeticiones, condiciones */
    DA("macro suma a, b\n move.w \\a,d0\n add.w \\b,d0\nendm\n suma #1,(a0)\n suma d1, 2(a0,d1.w)", "303c0001d0503001d0701002"); DA("pon macro\n dc.b \\1,\\2\n endm\n pon 1,2\n pon \"a,b\",(3)", "0102612c6203");
    DA("macro espera n\n move.w #\\n,d7\n.l\\@: dbra d7,.l\\@\nendm\nz: espera 3\n espera 4", "3e3c000351cffffe" "3e3c000451cffffe"); DA("i set 0\n rept 4\n dc.b i*i\ni set i+1\n endr\n rept 2\n rept 2\n dc.b 9\n endr\n endr", "0001040909090909");
    DA("A = 2\n if A==1\n dc.b 1\n elseif A==2\n dc.b 2\n if 0\n dc.b 9\n else\n dc.b 3\n endif\n else\n dc.b 4\n endif\n ifdef A\n dc.b 5\n endif\n ifndef A\n esto no se mira\n endif", "020305");
    DA("macro fila n\n if \\n\n dc.b \\n\n fila \\n-1\n endif\nendm\n fila 3\n dc.b 0", "03020100"); DA("rsreset\nx rs.b 1\ny rs.w 1\nz rs.l 2\nT rs.b 0\n dc.b x,y,z,T", "0002040c");
    DA("* comentario\n dc.b 1 ; otro \"\n dc.b ';',\"; no\" ; si", "013b3b206e6f"); DA(" dc.b 1\n even\n dc.b 2\n align 8\n dc.b 3\n org $10\n dc.b 4", "01000200000000000" "3ffffffffffffff04");
    pon("cod/b.asm", "Bb: dc.w 7\n", 11); DA(" include \"cod/b.asm\"\n dc.w Bb", "00070000"); pon("d.bin", "0123456789", 10); DA(" incbin \"d.bin\"\n incbin \"d.bin\",8\n incbin \"d.bin\",2,3\n dc.b tamano(\"d.bin\"),existe(\"d.bin\"),existe(\"e.bin\")", "3031323334353637383938393233340a0100");
    /* graficos */
    {   static uint32_t px[32 * 32]; for (int i = 0; i < 32 * 32; i++) { int cx = i % 32 / 16, cy = i / 32 / 16; px[i] = i % 32 % 16 == 0 ? 0xFFFF00FFu : 0xFF000000u | (uint32_t)(cx * 0x800000 + cy * 0x8000 + 0x10); }
        uint32_t n; uint8_t *d = deco_png_hace(px, 32, 32, &n); pon("g.png", d, (int)n); deco_free(d);
        monta(" incpal \"g.png\"\n dc.w casillas(\"g.png\"),ancho(\"g.png\"),altura(\"g.png\")\nseccion c\nf: incpng \"g.png\"\nc: incpng \"g.png\", columnas\n seccion s\n incpng \"g.png\", filas\n seccion p\n dc.w c");
        CK(!x && !strcmp(hx(P(0), 40), "8000" "0001" "0801" "0081" "0881" "0000000000000000000000000000000000000000" "0000" "0004" "0020" "0020" "0004"), "paleta: %s", x ? r.err.d : hx(P(0), 40));
        if (!x) { const uint8_t *c = P(r.p + r.s + r.m + r.v1); uint8_t ix[256]; int v[8]; for (int i = 0; i < 8; i++) { teja_lee(TEJA_NEOSPR, c + i * 128, ix); v[i] = ix[1] * 10 + ix[0]; }
                  CK(v[0] == 10 && v[1] == 20 && v[2] == 30 && v[3] == 40 && v[4] == 10 && v[5] == 30 && v[6] == 20 && v[7] == 40, "casillas por filas y por columnas: %d %d %d %d, %d %d %d %d", v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]); CK(r.u_c == 1024 && r.u_s == 512, "lo que ocupan"); }
        px[5] = 0xFF123456; d = deco_png_hace(px, 32, 32, &n); pon("h.png", d, (int)n); deco_free(d);
        MAL("seccion c\n incpng \"h.png\", paleta \"g.png\"", "tiene un color que no est"); monta("seccion c\n incpng \"g.png\", paleta \"h.png\""); CK(!x, "con la paleta de otro que los tiene todos");
        for (int i = 0; i < 40; i++) px[i] = 0xFF000000u | (uint32_t)(i * 0x050505 + 1);
        d = deco_png_hace(px, 32, 32, &n); pon("h.png", d, (int)n); deco_free(d); MAL("seccion c\n incpng \"h.png\"", "colores y en una paleta caben 15"); MAL(" incpng \"g.png\"", "va en la secci");
        d = deco_png_hace(px, 24, 16, &n); pon("h.png", d, (int)n); deco_free(d); MAL("seccion c\n incpng \"h.png\"", "ltiplos de 16"); }
    CK(nens_color(0xFFFFFF) == 0x7FFF && nens_color(0) == 0 && nens_color(0x080000) == 0x4000 && nens_color(0x00FF00) == 0x20F0, "colores");
    /* los errores dicen donde y que hacer */
    MAL("\n\n move.w d0", "a.asm, l\303\255nea 3: move no admite"); MAL(" mvoe d0,d1", "no conozco \"mvoe\""); MAL("bucle\n nop", "si es una etiqueta, lleva :"); MAL(" bra nada", "no existe nada"); MAL(" dc.b 1\n nop", "pon \"even\"");
    MAL("a: nop\na: nop", "la etiqueta a ya existe"); MAL(" addq #9,d0", "de 1 a 8"); MAL(" move.b #300,d0", "no cabe en un byte"); MAL(" dc.b 256", "no cabe en un byte: 256"); MAL(" clr.w #3", "no admite"); MAL(" jmp (a0)+", "no admite"); MAL(" lea d0,a0", "no admite"); MAL(" move.w d0,4(pc)", "no admite");
    MAL(" bra.s l\n ds.b 200\nl: nop", "salto .s"); MAL(" bra l\n ds.b 40000\nl: nop", "salta con jmp"); MAL("d0: nop", "es un registro"); MAL("banco = 3", "es una funci"); MAL(" include \"no.asm\"", "no encuentro el archivo no.asm"); MAL(" include \"../x\"", "dentro de la carpeta"); MAL(" include \"/x\"", "dentro de la carpeta");
    MAL(" include \"a.asm\"", "incluye a s"); MAL("macro m\n m\n endm\n m", "sin parar"); MAL("macro m a\n move.w \\a,\n endm\n\n m 3", "(macro m, llamada en a.asm, l\303\255nea 5)"); MAL("macro m\n nop", "le falta el endm"); MAL(" if 1\n nop", "falta un endif"); MAL(" endif", "no est\303\241 abierto"); MAL(" rept 3\n", "falta el endr");
    MAL(" if z\n nop\n endif\nz = 1", "ya conocido"); MAL(" ds.b z\nz = 1", "ya conocido"); MAL(" dc.w 1/0", "entre cero"); MAL(" dc.w 5 5", "sobra esto"); MAL(" dc.w (3", "no entiendo este valor"); { char pr[1100]; memset(pr, '(', 1000); memcpy(pr, " dc.w ", 6); pr[1000] = 0; MAL(pr, "no entiendo este valor"); memset(pr + 6, '-', 994); MAL(pr, "no entiendo este valor"); } MAL("seccion ram\n dc.w 1", "solo se puede reservar"); MAL("seccion ram\n ds.b $f301", "la memoria de trabajo est"); MAL("seccion banco 8", "del 0 al 7");
    MAL(" ds.b $100001", "pasa datos o c"); MAL("seccion banco 1\n ds.b $100001", "el banco 1 est"); MAL("seccion c\n ds.b 128*1024*1024+1", "128 MB"); MAL("seccion m\n ld a,(hl),3", "no tiene esta"); MAL("seccion m\n jr l\n ds.b 200\nl: nop", "a.asm"); MAL("seccion m\nhl: nop", "registro o una condici"); MAL("seccion x", "las secciones son");
    MAL(" org $10\n org 4", "no se puede volver"); MAL(" assert 1==2, \"no cuadra\"", "no cuadra"); MAL(" error \"para\"", "para"); MAL(" dc.w banco(a)\na: nop", "no est\303\241 en ning"); MAL(" move.w 1(a0,d0.w),2(a0)+", "no entiendo este operando"); MAL("x = y\ny = x+1", "no "); MAL(" dc.b \"abc", "no se cierra");
    MAL(" tata\n tete\n titi", "l\303\255nea 3"); CK(r.nerr == 3, "los cuenta todos (%d)", r.nerr);
    monta("a: ds.b b\nb = 5"); CK(x && r.pasadas < 40, "y no se queda dando vueltas");
    /* la linea de cada instruccion */
    monta("macro m\n nop\n nop\nendm\n\n rts\n m\n"); CK(!x && !strcmp(r.lin.d, "p 000000 a.asm:6\np 000002 a.asm:7\np 000004 a.asm:7\n") && r.instrucciones == 3, "de que linea sale: %s", r.lin.d ? r.lin.d : "");
    /* fuentes estropeados: nunca se rompe ni se cuelga */
    {   static const char *const BASE = "macro m a, b\n move.w \\a,\\b\n.l\\@: dbra d0,.l\\@\nendm\nx = 3*(4+$10)\nseccion ram\nv: ds.w 4\nseccion p\nini: lea t(pc,d0.w),a0\n m #x,v+2\n if x>2&&definido(v)\n rept 3\n dc.b \"ab;c\",'x',x\n endr\n else\n nop\n endif\n even\n"
            " bra .fin\n movem.l d0-d3/a2,-(sp)\n.fin: rts\nt: dc.l ini,banco(q)\nseccion banco 1\nq: incbin \"d.bin\",1,3\nseccion c\n incpng \"g.png\", columnas, paleta \"g.png\"\nseccion m\nzz: ld (ix+3),a\n jr zz\n include \"cod/b.asm\"\n";
        size_t L = strlen(BASE); char *b = malloc(L * 2 + 1); srand(getenv("SEMILLA") ? (unsigned)atoi(getenv("SEMILLA")) : 1407); int bien = 0, veces = getenv("VECES") ? atoi(getenv("VECES")) : 4000; monta(BASE); CK(!x, "el de partida: %s", r.err.d ? r.err.d : "");
        static const char TROZOS[] = "()\\\"';,.:$%*#-+/<>=&|~ \n\t0f9zam";
        for (int k = 0; k < veces; k++) {
            memcpy(b, BASE, L + 1); size_t l = L;
            for (int j = 1 + rand() % 4; j--; ) { size_t p = (size_t)rand() % l; switch (rand() % 4) { case 0: b[p] = TROZOS[(size_t)rand() % (sizeof TROZOS - 1)]; break; case 1: memmove(b + p, b + p + 1, l - p); l--; break;
                case 2: { size_t q = (size_t)rand() % l, n = (size_t)rand() % 30; if (q + n > l) n = l - q; if (p + n > l) n = l - p; memmove(b + p, b + q, n); break; } default: memmove(b + p + 1, b + p, l - p + 1); b[p] = TROZOS[(size_t)rand() % (sizeof TROZOS - 1)]; l++; } }
            for (size_t i = 0; i < l; i++) if (!b[i]) b[i] = ' ';
            b[l] = 0; monta(b); if (!x) bien++; else if (!r.nerr) { CK(0, "falla sin decir por que (%d)", x); break; }
        }
        CK(bien > 50, "algunos siguen valiendo (%d)", bien); free(b); }
    nens_libera(&r); for (int i = 0; i < NF; i++) free(F[i].d);
    printf("%s Neo Geo, el ensamblador (1407): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", total, fallos);
    return fallos ? 1 : 0;
}
