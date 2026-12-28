/* SOMA_1278_VENTANAS: lo que hace un programa de ventanas (segmentos, llamadas lejanas, punteros, prefijos), por el camino rapido y por el de siempre, a la vez: codigo al azar hecho
 * de trozos con sentido, en modo real, protegido de 16 y de 32 bits, con y sin paginas, en los anillos 0 y 3, con tabla local, y cambiando los descriptores entre un trozo y el siguiente. */
#define main main_1269
#include "test_pc_deprisa_1269.c"
#undef main
static uint32_t P; static void b(uint32_t v) { MI[P] = (uint8_t)v; if (P < 0x13FF0) P++; } static void w(uint32_t v) { b(v); b(v >> 8); }
static int g_t32, g_a3;                                      /* codigo de 32 bits; anillo 3 */
static uint32_t selector(void) { static const uint8_t S[] = { 1, 2, 3, 4, 5, 6, 7, 3, 4, 3, 6, 11, 12, 13 }; uint32_t s = S[az() % sizeof S]; s = s > 8 ? (s - 8) << 3 | 4 : s << 3; if (g_a3 || az() % 12 == 0) s |= 3; return az() % 40 ? s : az() % 5 ? az() & 0xFF : 0; }
static uint32_t dato(void) { return az() & 0x3FF; }
static void inm(uint32_t v) { w(v); if (g_t32) w(0); }
static void prefijos(void) { static const uint8_t X[] = { 0x26, 0x2E, 0x36, 0x3E, 0x64, 0x65, 0x66 }; int n = (int)(az() % 4); if (n > 2) n = 0; while (n--) b(X[az() % sizeof X]); }
static void mem(uint32_t reg) { if (g_t32) { b(reg << 3 | 5); w(dato()); w(0); } else { b(reg << 3 | 6); w(dato()); } }
static void trozo(void)
{
    static const uint8_t G2[] = { 0xF7, 0xF6, 0xFF, 0xFE, 0xD3, 0xD1, 0xD0, 0xD2, 0x8C, 0x86, 0x87, 0x89, 0x8B, 0x88, 0x8A, 0x01, 0x2B, 0x39, 0x3A, 0x85, 0x03, 0x31 }, S1[] = { 0xA4, 0xA5, 0xAA, 0xAB, 0xAC, 0xAD, 0xF8, 0xF9, 0xFC, 0xFD, 0x9C, 0x98, 0x99, 0x40, 0x4B, 0x50, 0x5B, 0xEC, 0xEE, 0xFA, 0xFB, 0x90, 0x06, 0x0E, 0x1E, 0x16 };
    uint32_t s = selector(), k;
    switch (az() % 16) {
    case 0: k = az() % 5; b(0x68); inm(s); if (k == 0) b(0x07); else if (k == 1) b(0x1F); else if (k == 2) b(0x17); else { b(0x0F); b(k == 3 ? 0xA1 : 0xA9); } break;                   /* push sel; pop ES, DS, SS, FS o GS */
    case 1: b(0xB8); inm(s); b(0x8E); b(0xC0 | (az() % 4 ? (az() & 1 ? 0 : 3) : az() % 6) << 3); break;
    case 2: k = az() % 5; if (az() % 3 == 0) b(0x66); if (k < 2) b(0xC4 + k); else { b(0x0F); b(k == 2 ? 0xB2 : k == 3 ? 0xB4 : 0xB5); } mem(az() & 7); break;
    case 3: b(0x9A); { uint32_t a = P + (g_t32 ? 6 : 4) + (az() & 15); inm(a & 0xFFFF); w(az() % 6 ? (g_t32 ? 0x08 : 0x10) | (g_a3 ? 3 : 0) : s); } break;                  /* llamada lejana, casi siempre a si mismo */
    case 4: b(0x0E); b(0xE8); inm(1); b(0x90); b(0x90); b(az() & 1 ? 0x90 : 0xCB); break;
    case 5: b(0x68); inm(az() % 6 ? (g_t32 ? 0x08 : 0x10) | (g_a3 ? 3 : 0) : s); b(0x68); inm((P + 3 + (g_t32 ? 2 : 0)) & 0xFFFF); b(0xCB); break;                          /* push CS; push IP; retf */
    case 6: b(0xEA); inm((P + (g_t32 ? 6 : 4)) & 0xFFFF); w(az() % 6 ? (g_t32 ? 0x08 : 0x10) | (g_a3 ? 3 : 0) : s); break;
    case 7: case 8: case 9: prefijos(); b(G2[az() % sizeof G2]); if (az() % 3) mem(az() & 7); else b(0xC0 | (az() & 63)); break;
    case 10: prefijos(); b(S1[az() % sizeof S1]); break;
    case 11: prefijos(); k = az() % 4; b(0xA0 + k); inm(dato()); break;
    case 12: b(0xB9); inm(1 + az() % 3); b(0x90); b(0xE0 + az() % 3); b(0xFD); break;
    case 13: k = az() & 3; b(k == 0 ? 0xC0 : k == 1 ? 0x69 : k == 2 ? 0x6B : 0xC8); if (k == 3) { w(az() & 15); b(az() & 3); break; } b(0xC0 | (az() & 63)); if (k == 1) inm(az()); else b(az()); break;
    case 14: prefijos(); b(0x0F); k = az() % 4; b(k == 0 ? 0xA0 : k == 1 ? 0xA8 : k == 2 ? 0xB6 : 0xB7); if (k > 1) mem(az() & 7); break;
    default: b(0x8E); mem(az() & 1 ? 0 : 3); break;
    }
}
int main(int ac_, char **av)
{
    int vueltas = ac_ > 1 ? atoi(av[1]) : 40000, desde = ac_ > 2 ? atoi(av[2]) : 0; veces[0] = veces[1] = 0; uint64_t cambios = 0;
    for (int k = 0; k < vueltas; k++) {
        x = 88172645u ^ (uint32_t)k * 2654435761u; if (!x) x = 1; for (int i = 0; i < 8; i++) az();
        int modo = k & 7; if (!(modo & 3) && modo) modo = 0;
        g_t32 = modo & 1; g_a3 = 0; if (modo) g_a3 = az() % 3 == 0;
        for (uint32_t i = 0; i < MEM; i += 4) { uint32_t v = az(); memcpy(MI + i, &v, 4); }
        for (uint32_t i = 0; i < 256; i++) w32(i * 4, 0x00700000u);
        MI[0x700] = 0xF4;
        for (uint32_t i = 0; i < 0x400; i += 2) for (int j = 0; j < 4; j++) if (az() & 1) { uint32_t v = selector(); static const uint32_t B[4] = { 0x20000, 0x28000, 0x30000, 0x18000 }; memcpy(MI + B[j] + i, &v, 2); }
        if (modo) {
            memset(MI + 0x800, 0, 0x280); uint32_t dp = 0;
            desc(1, 0x10000, 0xFFFF, 0x409B | dp); desc(2, 0x10000, 0xFFFF, 0x9B | dp); desc(3, 0x20000, 0xFFFFF, (modo & 1 ? 0x4093 : 0x93) | dp); desc(4, 0x28000, 0xFFFF, (modo & 1 ? 0x4093 : 0x93) | dp); desc(5, 0x30000, az() & 0xFFFF, 0x4091 | dp); desc(6, 0x18000, 0x7FFF, 0x4097 | dp); desc(7, 0, 0xFFFF, 0x409B);
            for (uint32_t i = 1; i < 6; i++) memcpy(MI + 0xA00 + i * 8, MI + 0x800 + (1 + az() % 6) * 8, 8);              /* la tabla local */
            for (uint32_t i = 0; i < 32; i++) { w32(0x900 + i * 8, 0x00380000u | 0x700); w32(0x904 + i * 8, 0x8E00); }
            for (uint32_t i = 0; i < 64; i++) w32(0x2000 + i * 4, i << 12 | (az() % 60 ? 7 : i >= 24 ? az() & 6 : 7));
            w32(0x1000, 0x2007);
        }
        uint32_t r[16]; for (int i = 0; i < 16; i++) r[i] = az(); for (int i = 0; i < 8; i++) if (az() % 5) r[i] &= 0x7FF; r[PC_SP] = 0x4000 + (r[PC_SP] & 0x3FFE); r[8] = az() % 3 ? az() & 0x1FFF : (az() & 0x1000) + 0xFE0 + (az() & 31);
        P = 0x10000 + r[8]; for (int i = 0; i < 160; i++) trozo();
        if (k < desde) continue;
        memcpy(MA, MI, MEM); memcpy(MB, MI, MEM); monta(&A, MA, 0, modo, r); monta(&B, MB, 1, modo, r);
        if (modo && A.nivel >= PCN_386) for (int q = 0; q < 2; q++) { struct pcc *c = q ? &B : &A; c->ldt.sel = 0x48; c->ldt.base = 0xA00; c->ldt.lim = 0x3F; if (g_a3) { pon_cpl(c, 3); for (int i = 0; i < 6; i++) { c->s[i].sel |= 3; c->s[i].attr |= 0x60; } } }
        if (g_a3) for (uint32_t i = 1; i < 7; i++) { MA[0x805 + i * 8] = MB[0x805 + i * 8] |= 0x60; if (i < 6) MA[0xA05 + i * 8] = MB[0xA05 + i * 8] |= 0x60; }      /* el anillo 3: los descriptores, tambien */
        int n = 0; for (int t = 0; t < 30; t++) {
            int q = 1 + (int)(az() % 12), a = pcc_corre(&A, q), g = g_corre(&B, q); n += a; veces[modo != 0] += (uint64_t)a;
            if (a != g || !igual(k, n)) { if (a != g) printf("test_pc_ventanas_1278: FALLO caso %d: %d y %d instrucciones\n", k, a, g); return 1; }
            if (A.parado || A.muerto) break;
            if (modo && az() % 4 == 0) { uint32_t p = (az() & 1 ? 0x808 : 0xA08) + az() % 48; uint8_t v = (p & 7) == 5 ? (uint8_t)(MA[p] ^ 1u << az() % 8) : (p & 7) == 1 ? (uint8_t)(az() & 31) : (p & 7) < 3 ? (uint8_t)az() : MA[p]; MA[p] = MB[p] = v; cambios++; }
            if (modo && az() % 6 == 0) { uint32_t p = 0x809 + (az() & 1) * 8; MA[p] = MB[p] = (uint8_t)(az() & 31); }      /* el de codigo, mas corto: los saltos lejanos se salen */
            if (modo && A.nivel >= PCN_386 && az() % 12 == 0) { pon_cpl(&A, A.cpl ^ 3); pon_cpl(&B, B.cpl ^ 3); }      /* otro anillo, con los mismos selectores */
        }
    }
    {   /* un segmento de codigo corto: dos llamadas que caben (la segunda ya va por el camino corto) y una que no */
        static const uint8_t L[] = { 0x9A, 0x10, 0, 0x08, 0, 0x9A, 0x10, 0, 0x08, 0, 0x9A, 0x30, 0, 0x08, 0, 0x90 }; memset(MI, 0, MEM); memcpy(MI + 0x10000, L, sizeof L); MI[0x20010] = 0xCB; MI[0x20030] = 0xCB; MI[0x700] = 0xF4;
        desc(1, 0x20000, 0x20, 0x9A); desc(2, 0x10000, 0xFFFF, 0x9B); desc(3, 0x20000, 0xFFFF, 0x93); desc(4, 0x28000, 0xFFFF, 0x93); desc(5, 0x30000, 0xFFFF, 0x91); desc(6, 0x18000, 0x7FFF, 0x97); desc(7, 0, 0xFFFF, 0x409B); for (uint32_t i = 0; i < 32; i++) { w32(0x900 + i * 8, 0x00380000u | 0x700); w32(0x904 + i * 8, 0x8E00); }
        uint32_t r[16] = { 0 }; r[PC_SP] = 0x4000; memcpy(MA, MI, MEM); memcpy(MB, MI, MEM); monta(&A, MA, 0, 2, r); monta(&B, MB, 1, 2, r);
        for (int i = 0; i < 6; i++) { int a = pcc_corre(&A, 1), g = g_corre(&B, 1); if (a != g || !igual(-1, i)) return 1; } if (!A.parado) { puts("test_pc_ventanas_1278: FALLO: el segmento corto no falta"); return 1; }
    }
    printf("test_pc_ventanas_1278: OK (%llu instrucciones en modo real y %llu en protegido, con %llu cambios de descriptor)\n", (unsigned long long)veces[0], (unsigned long long)veces[1], (unsigned long long)cambios); return 0;
}
