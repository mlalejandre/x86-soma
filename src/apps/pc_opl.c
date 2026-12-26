/* SOMA_1207_PC_SONIDO: el YM3812 (ver pc_opl.h). Escrito a partir de como funciona el chip: el sonido se calcula en logaritmos (seno y volumen se
 * suman) y se pasa a lineal al final; las envolventes avanzan a pasos que marca un contador comun. */
#include "pc_opl.h"
#include "pc_opl_tab.h"

static const uint8_t MULT[16] = { 1, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 20, 24, 24, 30, 30 };      /* por dos: el 0 es un medio */
static const uint8_t KSL[16] = { 0, 32, 40, 45, 48, 51, 53, 55, 56, 58, 59, 60, 61, 62, 63, 64 }, KSL_D[4] = { 8, 1, 2, 0 };

void opl_reinicia(struct opl *p)
{
    uint8_t t = p->tres; __builtin_memset(p, 0, sizeof *p); p->tres = t;
    for (int i = 0; i < 36; i++) { p->o[i].env = 511; p->o[i].est = 3; }
    p->azar = 1;
}
static int op_de(uint32_t r) { int a = r & 31; return a > 0x15 || (a & 7) > 5 ? -1 : (a >> 3) * 6 + (a & 7) + (r & 0x100 ? 18 : 0); }
/* el canal c (0 a 8) del banco b es la segunda mitad de uno de cuatro operadores (2), la primera (1) o ninguna de las dos (0) */
static int cuatro(const struct opl *p, int b, int c) { return !(p->reg[0x105] & 1) || c > 5 || !(p->reg[0x104] >> (b * 3 + c % 3) & 1) ? 0 : c < 3 ? 1 : 2; }
/* las teclas: la del canal o la de la percusion */
static void teclas(struct opl *p)
{
    static const uint8_t PER[6] = { 0x10, 0x01, 0x04, 0x10, 0x08, 0x02 };      /* operadores 12 a 17: bombo, charles, tom, bombo, caja, plato */
    for (int n = 0; n < (p->tres ? 36 : 18); n++) {
        int i = n % 18, b = n / 18, c = i / 6 * 3 + i % 3, t; if (cuatro(p, b, c) == 2) c -= 3;
        t = p->reg[b * 256 + 0xB0 + c] >> 5 & 1;
        if (!b && i >= 12 && (p->reg[0xBD] & 0x20) && (p->reg[0xBD] & PER[i - 12])) t = 1;
        p->o[n].tecla = (uint8_t)t; if (t) p->suena = 1;
    }
}
void opl_escribe(struct opl *p, uint16_t r, uint8_t v)
{
    int i; if (r > 0xFF && !p->tres) return;
    r &= 0x1FF; p->reg[r] = v; if (r == 0x104 || r == 0x105) teclas(p);
    switch (r >> 4 & 15) {
    case 2: case 3: if ((i = op_de(r)) >= 0) { struct opl_op *o = &p->o[i]; o->am = v >> 7; o->vib = v >> 6 & 1; o->sost = v >> 5 & 1; o->ksr = v >> 4 & 1; o->mult = MULT[v & 15]; } break;
    case 4: case 5: if ((i = op_de(r)) >= 0) { p->o[i].ksl = v >> 6; p->o[i].tl = v & 63; } break;
    case 6: case 7: if ((i = op_de(r)) >= 0) { p->o[i].ar = v >> 4; p->o[i].dr = v & 15; } break;
    case 8: case 9: if ((i = op_de(r)) >= 0) { p->o[i].sl = v >> 4 == 15 ? 31 : v >> 4; p->o[i].rr = v & 15; } break;
    case 11: teclas(p); break;
    case 14: case 15: if ((i = op_de(r)) >= 0) p->o[i].onda = v & 7; break;
    default: break;
    }
}
/* cuanto se mueve la envolvente en esta muestra: 0 nada; si no, 1 + el exponente del paso. rapidez, de 0 a 63 */
static int paso(const struct opl *p, uint32_t rapidez)
{
    static const uint8_t EXTRA[4] = { 0x0, 0x1, 0x5, 0x7 };      /* de cada cuatro pasos, cuales van al doble */
    uint32_t alta = rapidez >> 2, baja = rapidez & 3;
    if (alta >= 12) { int s = (int)(alta & 3) + (EXTRA[baja] >> (p->env_v & 3) & 1); return s > 3 ? 3 : s ? s : p->env_par; }
    if (!p->env_par) return 0;
    /* las lentas: un paso cada vez que el contador acaba en tantos ceros; los intermedios salen de los bits de abajo */
    uint32_t ceros = p->env_v & 0x1FFF ? (uint32_t)__builtin_ctz(p->env_v & 0x1FFF) + 1 : 0, s = alta + ceros;
    return s == 12 ? 1 : s == 13 ? (int)(baja >> 1) : s == 14 ? (int)(baja & 1) : 0;
}
static int16_t onda(uint32_t fase, uint32_t at, int forma)
{
    uint32_t f = fase & 0x3FF, k = f & 0x100 ? ~f & 0xFF : f & 0xFF, s = OPL_SENO[k]; int neg = 0;
    switch (forma) {
    case 0: neg = f >> 9 & 1; break;
    case 1: if (f & 0x200) s = 0x1000; break;
    case 2: break;
    case 3: if (f & 0x100) s = 0x1000; break;
    case 4: case 5: s = f & 0x200 ? 0x1000u : OPL_SENO[(f & 0x80 ? ~f : f) << 1 & 0xFF]; neg = forma == 4 && (f & 0x300) == 0x100; break;      /* las del OPL3 */
    case 6: s = 0; neg = f >> 9 & 1; break;
    default: neg = f >> 9 & 1; s = (neg ? ~f & 0x1FF : f & 0x1FF) << 3; break;
    }
    uint32_t l = s + (at << 3); if (l > 0x1FFF) l = 0x1FFF;
    int32_t v = (int32_t)(((OPL_EXP[l & 0xFF] | 0x400u) << 1) >> (l >> 8));
    return (int16_t)(neg ? ~v : v);
}
int32_t opl_muestra(struct opl *p) { int32_t v[2]; opl_par(p, v); return v[0]; }
void opl_par(struct opl *p, int32_t suma[2])
{
    int nuevo = p->tres && (p->reg[0x105] & 1), ondas = nuevo ? 7 : p->tres || (p->reg[1] & 0x20) ? 3 : 0, bancos = p->tres ? 2 : 1; suma[0] = suma[1] = 0; uint32_t trem = p->trem;
    if (p->suena) {
        int vivos = 0; uint32_t chf = 0, plf = 0;            /* las fases del charles y del plato, que se mezclan entre si */
        for (int n = 0; n < 18 * bancos; n++) {
            struct opl_op *o = &p->o[n]; int i = n % 18, ban = n / 18, c = i / 6 * 3 + i % 3, port = i % 6 >= 3, k4 = cuatro(p, ban, c), cf = k4 == 2 ? c - 3 : c, ritmo = !ban && (p->reg[0xBD] & 0x20); const uint8_t *G = p->reg + ban * 256;
            uint32_t fn = G[0xA0 + cf] | (G[0xB0 + cf] & 3u) << 8, bl = G[0xB0 + cf] >> 2 & 7; uint8_t c0 = G[0xC0 + c];
            int per = ritmo && i >= 12, sola = per && i != 12 && i != 15;     /* charles, tom, caja y plato: un operador cada uno */
            int32_t mod = 0;
            /* de cuatro operadores: c0 bit 0 de la primera mitad y de la segunda dicen como se encadenan */
            if (k4 == 2 && !port) mod = !(G[0xC0 + cf] & 1) && (c0 & 1) ? 0 : p->o[n - 3].sal;
            else if (k4 == 2) mod = (G[0xC0 + cf] & c0 & 1) ? 0 : p->o[n - 3].sal;
            else if (!port && !sola) { int fb = c0 >> 1 & 7; if (fb) mod = (o->ant + o->sal) >> (9 - fb); }
            else if (port && !sola && !(c0 & 1)) mod = p->o[n - 3].sal;
            o->ant = o->sal;
            /* la envolvente */
            int32_t ksl = (int32_t)(KSL[fn >> 6] << 2) - (int32_t)((8 - bl) << 5); if (ksl < 0) ksl = 0;
            uint32_t at = o->env + ((uint32_t)o->tl << 2) + ((uint32_t)ksl >> KSL_D[o->ksl]) + (o->am ? trem : 0); if (at > 511) at = 511;
            int nueva = o->tecla && o->est == 3; uint32_t rr = nueva || o->est == 0 ? o->ar : o->est == 1 ? o->dr : o->est == 2 && o->sost ? 0 : o->rr;
            uint32_t ks = bl << 1 | (fn >> (p->reg[8] & 0x40 ? 8 : 9) & 1), rap = (rr << 2) + (o->ksr ? ks : ks >> 2); if (rap > 63) rap = 60 | (rap & 3);
            int s = rr ? paso(p, rap) : 0, callado = (o->env & 0x1F8) == 0x1F8; uint32_t e = o->env, mas = 0;
            if (nueva) { if (rap >= 60) e = 0; }
            else if (o->est && callado) e = 511;
            if (o->est == 0) { if (!o->env) o->est = 1; else if (o->tecla && s && rap < 60) mas = (uint32_t)(~(int32_t)o->env >> (4 - s)); }
            else {
                if (o->est == 1 && (uint32_t)(o->env >> 4) == o->sl) o->est = 2;
                else if (!callado && !nueva && s) mas = 1u << (s - 1);
            }
            o->env = (uint16_t)((e + mas) & 511);
            if (nueva) o->est = 0;
            if (!o->tecla) o->est = 3;
            /* la fase, con el vibrato */
            uint32_t f = o->fase >> 9 & 0x3FF, fv = fn;
            if (o->vib) { int32_t d = (int32_t)(fn >> 7 & 7); if (!(p->vib_n & 3)) d = 0; else if (p->vib_n & 1) d >>= 1; if (!(p->reg[0xBD] & 0x40)) d >>= 1; fv = (uint32_t)((int32_t)fn + (p->vib_n & 4 ? -d : d)) & 0xFFFF; }
            if (nueva) o->fase = 0;
            o->fase = (o->fase + ((((fv << bl) >> 1) * o->mult) >> 1)) & 0x7FFFF;
            if (i == 13) chf = f;
            if (i == 17) plf = f;
            if (ritmo && (i == 13 || i == 16 || i == 17)) {
                uint32_t x = ((chf >> 2 ^ chf >> 7) | (chf >> 3 ^ plf >> 5) | (plf >> 3 ^ plf >> 5)) & 1, a = p->azar & 1;
                f = i == 13 ? x << 9 | (x ^ a ? 0xD0u : 0x34u) : i == 16 ? (chf >> 8 & 1) << 9 | ((chf >> 8 & 1) ^ a) << 8 : x << 9 | 0x80;
            }
            o->sal = onda(f + (uint32_t)mod, at, o->onda & ondas);
            if (o->est != 3 || o->env < 511) vivos = 1;
            int32_t v = 0;
            if (per) { if (i != 12) v = o->sal * 2; }
            else if (k4) { int a = G[0xC0 + cf] & 1, d = G[0xC3 + cf] & 1; if (k4 == 1 ? port ? !a && d : a : port || (a && d)) v = o->sal; }
            else if (port || (c0 & 1)) v = o->sal;
            if (k4 == 1) c0 = G[0xC3 + cf];                   /* a que lado suenan los cuatro lo dice la segunda mitad */
            if (!nuevo || (c0 & 0x10)) suma[0] += v;
            if (!nuevo || (c0 & 0x20)) suma[1] += v;
        }
        if (!vivos) p->suena = 0;
    }
    /* los contadores comunes */
    p->azar = p->azar >> 1 | ((p->azar >> 14 ^ p->azar) & 1) << 22;
    if ((p->n & 0x3F) == 0x3F) p->trem_n = (uint8_t)((p->trem_n + 1) % 210);
    p->trem = (uint8_t)((p->trem_n < 105 ? p->trem_n : 210 - p->trem_n) >> (p->reg[0xBD] & 0x80 ? 2 : 4));
    if ((p->n & 0x3FF) == 0x3FF) p->vib_n = (p->vib_n + 1) & 7;
    p->n++;
    if (p->env_par) p->env_v = p->env_n++;          /* las envolventes ven el contador de antes */
    p->env_par ^= 1;
}
