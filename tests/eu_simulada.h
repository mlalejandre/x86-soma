/* SOMA_1623_INTEL_CALCULO: un interprete de los nucleos de la grafica Intel de generacion 9 ("EU"), para probar en el PC los programas de
 * src/arch/x86_64/pc_intel_programas.h sin la grafica. Lee las instrucciones de 128 bits como dice el manual (volumen 7, "EU Overview" y "EU ISA";
 * formato nativo, sin comprimir) y solo las que usan esos programas: con cualquier otra, o con un campo que no conoce, para y lo dice.
 * La memoria la da quien prueba: eu_mem(superficie, byte, escribe) devuelve la palabra, o 0 si esta fuera. Nada de tiempos ni de carreras:
 * un hilo detras de otro. */
#ifndef SOMA_EU_SIMULADA_H
#define SOMA_EU_SIMULADA_H
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
struct eu { uint8_t g[128 * 32 + 64]; uint32_t a0[4]; uint32_t flag[2]; const char *mal; uint32_t ip; uint64_t pasos; uint32_t *(*mem)(void *c, uint32_t sup, uint32_t byte, int escribe); void *ctx; uint32_t envios; };

static inline uint64_t eu_b(const uint32_t *i, int alto, int bajo)
{
    uint64_t v = 0; for (int b = alto; b >= bajo; b--) v = v << 1 | (i[b >> 5] >> (b & 31) & 1u); return v;
}
static inline int eu_t_bytes(uint32_t t) { static const int8_t B[16] = { 4, 4, 2, 2, 1, 1, 8, 4, 8, 8, 2, 0, 0, 0, 0, 0 }; return B[t & 15]; }
union eu_v { int64_t i; double f; };
struct eu_op { uint32_t arch, tipo, sub, reg, vs, an, hs, neg, abs_, ind; int32_t iimm; int imm; uint64_t val; };
static inline union eu_v eu_convierte(uint64_t bruto, uint32_t t)
{
    union eu_v r; r.i = 0;
    switch (t) { case 0: r.i = (uint32_t)bruto; break; case 1: r.i = (int32_t)bruto; break; case 2: r.i = (uint16_t)bruto; break; case 3: r.i = (int16_t)bruto; break; case 4: r.i = (uint8_t)bruto; break; case 5: r.i = (int8_t)bruto; break;
    case 7: { float f; uint32_t b = (uint32_t)bruto; memcpy(&f, &b, 4); r.f = f; break; } case 8: case 9: r.i = (int64_t)bruto; break; default: break; }
    return r;
}
static inline void eu_fuente(const uint32_t *i, int cual, struct eu_op *o)
{
    const int b = cual ? 96 : 64;
    memset(o, 0, sizeof *o);
    o->arch = (uint32_t)(cual ? eu_b(i, 90, 89) : eu_b(i, 42, 41)); o->tipo = (uint32_t)(cual ? eu_b(i, 94, 91) : eu_b(i, 46, 43));
    if (o->arch == 3) { o->imm = 1; o->val = i[3]; if (!cual && eu_t_bytes(o->tipo) == 8) o->val |= (uint64_t)i[2] << 32; return; }
    o->abs_ = (uint32_t)eu_b(i, b + 13, b + 13); o->neg = (uint32_t)eu_b(i, b + 14, b + 14); o->ind = (uint32_t)eu_b(i, b + 15, b + 15);
    o->hs = (uint32_t)eu_b(i, b + 17, b + 16); o->an = (uint32_t)eu_b(i, b + 20, b + 18); o->vs = (uint32_t)eu_b(i, b + 24, b + 21);
    if (o->ind) { o->sub = (uint32_t)eu_b(i, b + 12, b + 9); o->iimm = (int32_t)(eu_b(i, b + 8, b) | eu_b(i, cual ? 121 : 95, cual ? 121 : 95) << 9); if (o->iimm & 0x200) o->iimm -= 0x400; }
    else { o->sub = (uint32_t)eu_b(i, b + 4, b); o->reg = (uint32_t)eu_b(i, b + 12, b + 5); }
}
static inline union eu_v eu_lee(struct eu *e, const struct eu_op *o, int canal, int es_logica)
{
    union eu_v r; r.i = 0;
    if (o->imm) {
        if (o->tipo == 6) { int n = (int)(o->val >> (4 * (canal & 7)) & 15u); r.i = n & 8 ? n - 16 : n; return r; }   /* ocho numeros de cuatro bits */
        if (o->tipo == 4) { r.i = (int64_t)(o->val >> (4 * (canal & 7)) & 15u); return r; }
        if (o->tipo == 5) { e->mal = "inmediato de ocho decimales"; return r; }
        return eu_convierte(o->val, o->tipo);
    }
    const int t = eu_t_bytes(o->tipo); if (!t) { e->mal = "tipo de fuente"; return r; }
    const int an = 1 << o->an, hs = o->hs ? 1 << (o->hs - 1) : 0, vs = o->vs ? 1 << (o->vs - 1) : 0;
    if (o->vs == 15) { e->mal = "salto vertical raro"; return r; }
    const int elem = canal / an * vs + canal % an * hs;
    uint64_t bruto = 0;
    if (o->arch == 0) {
        if (o->ind) { e->mal = "registro especial indirecto"; return r; }
        if ((o->reg >> 4) == 1u) { const uint32_t a = (o->sub + (uint32_t)(elem * t)) / 2u; bruto = a < 8 ? e->a0[a / 2] >> (a & 1u ? 16 : 0) : 0; }   /* a0 */
        else if (o->reg == 0x40u) bruto = 0xFFFFu;                    /* mask0 / ce: los canales con trabajo: todos */
        else if ((o->reg >> 4) == 3u) bruto = e->flag[o->reg & 1u] >> (8 * o->sub);
        else { e->mal = "registro especial"; return r; }
        if (t == 2) bruto &= 0xFFFFu;
    } else if (o->arch == 1) {
        int64_t dir = o->ind ? (int64_t)((e->a0[o->sub / 2] >> (o->sub & 1u ? 16 : 0)) & 0xFFFFu) + o->iimm : (int64_t)o->reg * 32 + o->sub;
        dir += elem * t;
        if (dir < 0 || dir + t > 128 * 32) { e->mal = "lee fuera de los registros"; return r; }
        memcpy(&bruto, e->g + dir, (size_t)t);
    } else { e->mal = "archivo de registros"; return r; }
    r = eu_convierte(bruto, o->tipo);
    if (o->tipo == 7) { if (o->abs_) r.f = fabs(r.f); if (o->neg) r.f = -r.f; }
    else { if (o->abs_ && r.i < 0) r.i = -r.i; if (o->neg) r.i = es_logica ? ~r.i : -r.i; }
    return r;
}
static inline void eu_escribe(struct eu *e, const uint32_t *i, int canal, union eu_v v, int de_coma)
{
    const uint32_t arch = (uint32_t)eu_b(i, 36, 35), tipo = (uint32_t)eu_b(i, 40, 37), hs = (uint32_t)eu_b(i, 62, 61), sub = (uint32_t)eu_b(i, 52, 48), reg = (uint32_t)eu_b(i, 60, 53);
    const int t = eu_t_bytes(tipo), sat = (int)eu_b(i, 31, 31);
    if (!t || !hs || eu_b(i, 63, 63)) { e->mal = "destino"; return; }
    uint64_t b;
    if (tipo == 7) { float f = (float)(de_coma ? v.f : (double)v.i); if (sat) f = f < 0 ? 0 : f > 1 ? 1 : f; uint32_t u; memcpy(&u, &f, 4); b = u; }
    else {
        int64_t n = de_coma ? (v.f >= 4294967295.0 ? 4294967295ll : v.f <= -2147483648.0 ? -2147483648ll : (int64_t)v.f) : v.i;
        if (sat || de_coma) { const int64_t lo[6] = { 0, -2147483648ll, 0, -32768, 0, -128 }, hi[6] = { 4294967295ll, 2147483647ll, 65535, 32767, 255, 127 }; if (tipo < 6) n = n < lo[tipo] ? lo[tipo] : n > hi[tipo] ? hi[tipo] : n; }
        b = (uint64_t)n;
    }
    const int d = canal * (1 << (hs - 1)) * t;
    if (arch == 0) { if (reg == 0) return; if ((reg >> 4) == 1u && t == 4) { e->a0[(sub + (uint32_t)d) / 4u & 3u] = (uint32_t)b; return; } e->mal = "destino especial"; return; }
    const int dir = (int)reg * 32 + (int)sub + d;
    if (arch != 1 || dir + t > 128 * 32) { e->mal = "escribe fuera de los registros"; return; }
    memcpy(e->g + dir, &b, (size_t)t);
}
static inline void eu_mensaje(struct eu *e, uint32_t sfid, uint32_t desc, uint32_t r_dir, uint32_t r_dat, uint32_t r_dst, int canales, uint32_t activos)
{
    const uint32_t sup = desc & 0xFFu, tipo = desc >> 14 & 0x1Fu, ctl = desc >> 8 & 0x3Fu; e->envios++;
    if (sfid == 12u && (tipo == 1u || tipo == 9u)) {                  /* datos 1: leer o escribir palabras sueltas, hasta cuatro canales de color */
        const uint32_t simd = ctl >> 4, falta = ctl & 15u; int k = 0;
        if (simd != 1u || canales != 16 || (desc >> 25 & 15u) != 2u || ((desc >> 20 & 31u) != (tipo == 1u ? 2u * (uint32_t)__builtin_popcount(~falta & 15u) : 0u))) { e->mal = "forma del mensaje"; return; }
        for (int c = 0; c < 4; c++) {
            if (falta >> c & 1u) continue;
            for (int n = 0; n < 16; n++) {
                if (!(activos >> n & 1u)) continue;
                uint32_t a; memcpy(&a, e->g + r_dir * 32 + n * 4, 4); a += (uint32_t)c * 4u;
                if (a & 3u) { e->mal = "direccion sin alinear"; return; }
                uint32_t *p = e->mem(e->ctx, sup, a, tipo == 9u);
                uint8_t *reg = e->g + (tipo == 1u ? r_dst : r_dat) * 32 + k * 64 + n * 4;
                if (tipo == 1u) { const uint32_t v = p ? *p : 0; memcpy(reg, &v, 4); } else if (p) memcpy(p, reg, 4);
            }
            k++;
        }
        return;
    }
    if (sfid == 10u && (tipo == 0u || tipo == 1u)) {                   /* datos 0: un bloque de 16 o 32 bytes seguidos */
        const uint32_t n = (ctl & 7u) == 0u || (ctl & 7u) == 1u ? 4u : (ctl & 7u) == 2u ? 8u : 0u; uint32_t a; memcpy(&a, e->g + r_dir * 32 + 8, 4);
        if (!n || (tipo == 1u && (a & 3u)) || (tipo == 0u && (a & 15u))) { e->mal = "bloque"; return; }
        for (uint32_t j = 0; j < n; j++) { uint32_t *p = e->mem(e->ctx, sup, a + 4u * j, 0); const uint32_t v = p ? *p : 0; memcpy(e->g + r_dst * 32 + ((ctl & 7u) == 1u ? 16u : 0u) + 4u * j, &v, 4); }
        return;
    }
    e->mal = "mensaje desconocido";
}
/* un hilo, desde la primera instruccion hasta su mensaje de despedida. Devuelve 0 si ha acabado bien */
static inline int eu_hilo(struct eu *e, const uint32_t *prog, uint32_t bytes, uint32_t mascara)
{
    uint32_t vivo = mascara, pila_v[8], pila_hecho[8]; int np = 0;     /* vivo: los canales que ejecutan; por cada si: los de fuera y los que ya no */
    e->mal = 0; e->ip = 0;
    for (uint32_t ip = 0; !e->mal;) {
        if (ip >= bytes || (ip & 15u)) { e->mal = "se sale del programa"; break; }
        const uint32_t *i = prog + ip / 4u; const uint32_t op = i[0] & 0x7Fu; const int n = 1 << eu_b(i, 23, 21), todos = (int)eu_b(i, 34, 34); e->ip = ip; e->pasos++;
        if (e->pasos > 50000000ull) { e->mal = "no acaba"; break; }
        if (eu_b(i, 29, 29) || (eu_b(i, 8, 8) && op != 126u)) { e->mal = "instruccion comprimida o de otro modo"; break; }
        const uint32_t pred = (uint32_t)eu_b(i, 19, 16), pinv = (uint32_t)eu_b(i, 20, 20), cm = (uint32_t)eu_b(i, 27, 24), fl = (uint32_t)eu_b(i, 33, 32), desde = 4u * (uint32_t)eu_b(i, 13, 12) * 2u;
        if (pred > 1u || fl > 1u) { e->mal = "predicado"; break; }
        const uint32_t F = e->flag[0] >> (16 * fl) & 0xFFFFu; uint32_t hace = todos ? ~0u : vivo >> desde;
        const uint32_t cond = pred ? (pinv ? ~F : F) >> desde : ~0u;
        if (op == 126u) { ip += 16; continue; }
        if (op == 34u) {                                              /* si */
            if (np >= 8) { e->mal = "demasiados si"; break; }
            pila_v[np] = vivo; pila_hecho[np] = vivo & cond; np++; vivo &= cond; if (vivo) { ip += 16u; continue; }
            ip += i[3]; if (ip >= 16u && ip < bytes && (prog[ip / 4u - 4u] & 0x7Fu) == 36u) { vivo = pila_v[np - 1] & ~pila_hecho[np - 1]; pila_hecho[np - 1] = pila_v[np - 1]; }   /* todos fuera: se salta a lo que va detras del "si no" */
            continue; }
        if (op == 36u) { if (!np) { e->mal = "si no, suelto"; break; } vivo = pila_v[np - 1] & ~pila_hecho[np - 1]; pila_hecho[np - 1] = pila_v[np - 1]; ip += 16; continue; }
        if (op == 37u) { if (!np) { e->mal = "fin de si, suelto"; break; } vivo = pila_v[--np]; ip += 16; continue; }
        if (op == 49u || op == 51u) {
            const uint32_t sfid = (uint32_t)eu_b(i, 27, 24), desc = i[3] & 0x7FFFFFFFu, r0 = (uint32_t)eu_b(i, 76, 69), rd = (uint32_t)eu_b(i, 60, 53), r1 = op == 51u ? (uint32_t)eu_b(i, 51, 44) : r0 + 2u;
            if (i[3] >> 31) { if (sfid != 7u || (desc & 0x0F000000u) != 0x02000000u || np) e->mal = "despedida"; e->ip = ip; return e->mal ? -1 : 0; }
            if (op == 49u && eu_b(i, 90, 89) != 3u) { e->mal = "mensaje indirecto"; break; }
            eu_mensaje(e, sfid, desc, r0, r1, rd, n, hace & cond); ip += 16; continue;
        }
        struct eu_op a, b; eu_fuente(i, 0, &a); eu_fuente(i, 1, &b);
        const int una = op == 1u || op == 4u || op == 76u, logica = op >= 4u && op <= 7u; const int coma = a.tipo == 7u && !(a.imm && a.tipo != 7u);
        union eu_v R[32]; uint32_t nf = 0;
        if (!una && !b.imm && b.arch == 1 && (b.tipo == 7u) != coma) { e->mal = "mezcla de enteros y decimales"; break; }
        for (int c = 0; c < n && !e->mal; c++) {
            const union eu_v x = eu_lee(e, &a, c, logica); union eu_v y; y.i = 0; if (!una) y = eu_lee(e, &b, c, logica);
            union eu_v r; r.i = 0; const int fc = (int)((F >> desde) >> c & 1u);
            switch (op) {
            case 1: r = x; break; case 4: r.i = ~x.i; break; case 5: r.i = x.i & y.i; break; case 6: r.i = x.i | y.i; break; case 7: r.i = x.i ^ y.i; break;
            case 8: r.i = (int64_t)((uint64_t)(x.i & (eu_t_bytes(a.tipo) == 4 ? 0xFFFFFFFFll : 0xFFFFll)) >> (y.i & 31)); break;
            case 9: r.i = (int64_t)((uint64_t)x.i << (y.i & 31)); break; case 12: r.i = x.i >> (y.i & 31); break;
            case 64: if (coma) r.f = (float)(x.f + y.f); else r.i = x.i + y.i; break;
            case 65: if (coma) r.f = (float)(x.f * y.f); else r.i = x.i * y.i; break;
            case 76: r.i = (uint32_t)x.i ? __builtin_ctz((uint32_t)x.i) : 0xFFFFFFFFll; break;
            case 2: { int cual; if (cm == 0) cual = (int)(pinv ? !fc : fc); else if (cm == 4) cual = coma ? x.f >= y.f : x.i >= y.i; else if (cm == 5) cual = coma ? x.f < y.f : x.i < y.i; else { e->mal = "elegir"; cual = 0; } r = cual ? x : y; break; }
            case 16: { int s; if (coma) s = cm == 1 ? x.f == y.f : cm == 2 ? x.f != y.f : cm == 3 ? x.f > y.f : cm == 4 ? x.f >= y.f : cm == 5 ? x.f < y.f : x.f <= y.f;
                       else s = cm == 1 ? x.i == y.i : cm == 2 ? x.i != y.i : cm == 3 ? x.i > y.i : cm == 4 ? x.i >= y.i : cm == 5 ? x.i < y.i : x.i <= y.i;
                       if (!cm || cm > 6) e->mal = "comparacion";
                       r.i = s ? 0xFFFFFFFFll : 0; nf |= (uint32_t)s << c; break; }
            default: e->mal = "instruccion que este interprete no conoce"; break;
            }
            R[c] = r;
        }
        if (e->mal) break;
        const int coma_r = coma && op != 16u && !logica && op != 76u; const uint32_t toca = op == 2u && !cm ? hace : hace & cond;
        for (int c = 0; c < n; c++) if (toca >> c & 1u) {
            if (cm && op != 2u && op != 16u) {                        /* la condicion se mira en el resultado, ya con el tamano del destino */
                const uint32_t td = (uint32_t)eu_b(i, 40, 37); if (coma_r || (td != 0u && td != 1u)) { e->mal = "condicion sobre el resultado"; break; }
                const int64_t v = td ? (int64_t)(int32_t)R[c].i : (int64_t)(uint32_t)R[c].i; const int s = cm == 1 ? v == 0 : cm == 2 ? v != 0 : cm == 3 ? v > 0 : cm == 4 ? v >= 0 : cm == 5 ? v < 0 : v <= 0; nf |= (uint32_t)s << c;
            }
            eu_escribe(e, i, c, R[c], coma_r); if (e->mal) break;
        }
        if (cm && op != 2u) { const uint32_t ms = (n == 32 ? ~0u : (1u << n) - 1u) & toca, s = desde + 16u * fl; e->flag[0] = (e->flag[0] & ~(ms << s)) | ((nf & ms) << s); }
        ip += 16;
    }
    return -1;
}
#endif
