/* SOMA_744_COMMODORE64: el SID (6581), por muestras (ver c64.h). Solo enteros: en AArch64 va en el nucleo, sin coma flotante.
 * Cada muestra avanza los ciclos de CPU que le tocan (unos 20 a 48 kHz): los osciladores de 24 bits, el ruido (que se mueve
 * cuando sube el bit 19), la sincro y el anillo, la envolvente ADSR (con sus tiempos y la caida exponencial) y un filtro de
 * variable de estado (paso bajo, banda y alto) con la resonancia. Las formas combinadas, como el AND de las dos. */
#include "c64.h"

static const uint16_t PERIODO[16] = { 9, 32, 63, 95, 149, 220, 267, 313, 392, 977, 1954, 3126, 3907, 11720, 19532, 31251 };

void c64_sid_reinicia(struct c64_sid *s)
{
    uint8_t *z = (uint8_t *)s; for (uint32_t i = 0; i < sizeof *s; i++) z[i] = 0;
    for (int i = 0; i < 3; i++) { s->v[i].ruido = 0x7FFFF8; s->v[i].est = 2; }
}
void c64_sid_esc(struct c64_sid *s, uint8_t r, uint8_t v)
{
    r &= 0x1F;
    if (r > 0x18) return;
    s->reg[r] = v;
    if (r < 21) {
        struct c64_voz *z = &s->v[r / 7];
        switch (r % 7) {
        case 0: z->frec = (uint16_t)((z->frec & 0xFF00) | v); break;
        case 1: z->frec = (uint16_t)((z->frec & 0x00FF) | v << 8); break;
        case 2: z->pw = (uint16_t)((z->pw & 0x0F00) | v); break;
        case 3: z->pw = (uint16_t)((z->pw & 0x00FF) | (v & 15) << 8); break;
        case 4:
            if ((v & 1) && !(z->ctrl & 1)) { z->est = 0; z->env_cnt = 0; }    /* GATE sube: ataque */
            if (!(v & 1) && (z->ctrl & 1)) { z->est = 2; z->env_cnt = 0; }    /* baja: relajacion */
            if (v & 8) { z->acc = 0; z->ruido = 0x7FFFF8; }                   /* TEST */
            z->ctrl = v; break;
        case 5: z->ad = v; break;
        default: z->sr = v; break;
        }
    }
}
static uint16_t onda(const struct c64_sid *s, int n)
{
    const struct c64_voz *z = &s->v[n];
    uint8_t c = z->ctrl;
    uint16_t sal = 0xFFF; int hay = 0;
    if (c & 0x10) {                                                      /* triangulo (con el anillo: el MSB de la anterior) */
        uint32_t msb = z->acc & 0x800000;
        if (c & 4) msb ^= s->v[(n + 2) % 3].acc & 0x800000;
        uint16_t t = (uint16_t)(((msb ? ~z->acc : z->acc) >> 11) & 0xFFF);
        sal &= t; hay = 1;
    }
    if (c & 0x20) { sal &= (uint16_t)(z->acc >> 12); hay = 1; }           /* sierra */
    if (c & 0x40) { sal &= ((c & 8) || (z->acc >> 12) >= z->pw) ? 0xFFF : 0; hay = 1; }   /* pulso */
    if (c & 0x80) {                                                      /* ruido */
        uint32_t r = z->ruido;
        uint16_t t = (uint16_t)(((r >> 9) & 0x800) | ((r >> 8) & 0x400) | ((r >> 5) & 0x200) | ((r >> 3) & 0x100) |
                                ((r >> 2) & 0x080) | ((r << 1) & 0x040) | ((r << 3) & 0x020) | ((r << 4) & 0x010));
        sal &= t; hay = 1;
    }
    return hay ? sal : 0;
}
uint8_t c64_sid_lee(struct c64_sid *s, uint8_t r)
{
    r &= 0x1F;
    if (r == 0x1B) return (uint8_t)(onda(s, 2) >> 4);                    /* OSC3: los juegos lo usan para numeros al azar */
    if (r == 0x1C) return s->v[2].env;                                   /* ENV3 */
    if (r == 0x19 || r == 0x1A) return 0xFF;                             /* los potenciometros (sin raton ni paddles) */
    return 0;                                                            /* el resto no se lee */
}
static void envolvente(struct c64_voz *z, uint32_t ciclos)
{
    z->env_cnt += ciclos;
    for (int vueltas = 0; vueltas < 64; vueltas++) {
        uint32_t per;
        if (z->est == 0) per = PERIODO[z->ad >> 4];
        else {
            uint32_t base = PERIODO[z->est == 1 ? (z->ad & 15) : (z->sr & 15)];
            uint8_t e = z->env;
            per = base * (e >= 93 ? 1u : e >= 54 ? 2u : e >= 26 ? 4u : e >= 14 ? 8u : e >= 6 ? 16u : 30u);
        }
        if (z->env_cnt < per) return;
        z->env_cnt -= per;
        if (z->est == 0) { if (z->env < 255) z->env++; if (z->env == 255) z->est = 1; }
        else if (z->est == 1) { uint8_t sus = (uint8_t)((z->sr >> 4) * 17); if (z->env > sus) z->env--; else { z->env_cnt = 0; return; } }
        else { if (z->env > 0) z->env--; else { z->env_cnt = 0; return; } }
    }
}
int16_t c64_sid_muestra(struct c64_sid *s, uint32_t ciclos)
{
    /* los osciladores (primero todos; luego la sincro con los que dieron la vuelta) */
    int vuelta[3];
    for (int n = 0; n < 3; n++) {
        struct c64_voz *z = &s->v[n];
        if (z->ctrl & 8) { vuelta[n] = 0; continue; }
        uint64_t a = (uint64_t)z->acc + (uint64_t)z->frec * ciclos;
        uint32_t viejo = z->acc;
        vuelta[n] = (a >> 24) != 0;
        /* el ruido se mueve cada vez que sube el bit 19 */
        uint64_t sub = ((a + 0x80000) >> 20) - (((uint64_t)viejo + 0x80000) >> 20);
        for (uint64_t k = 0; k < sub && k < 64; k++) { uint32_t r = z->ruido; z->ruido = ((r << 1) | (((r >> 22) ^ (r >> 17)) & 1)) & 0x7FFFFF; }
        z->acc = (uint32_t)a & 0xFFFFFF;
    }
    for (int n = 0; n < 3; n++) if ((s->v[n].ctrl & 2) && vuelta[(n + 2) % 3]) s->v[n].acc = 0;   /* SYNC con la anterior */
    for (int n = 0; n < 3; n++) envolvente(&s->v[n], ciclos);
    /* la mezcla y el filtro */
    int32_t filtro_en = 0, directo = 0;
    uint8_t rut = s->reg[0x17], modo = s->reg[0x18];
    for (int n = 0; n < 3; n++) {
        int32_t v = ((int32_t)onda(s, n) - 2048) * s->v[n].env;          /* +-2^19 */
        if ((rut >> n) & 1) filtro_en += v;
        else if (!(n == 2 && (modo & 0x80))) directo += v;               /* la voz 3 se puede apagar (si no va al filtro) */
    }
    if (modo & 0x70) {
        uint32_t fc = (uint32_t)(s->reg[0x15] & 7) | (uint32_t)s->reg[0x16] << 3;   /* 0..2047 */
        int32_t w = (int32_t)(1200 + fc * 38);                           /* Q16: unos 30 Hz a 12 kHz a 48 kHz (2 pi f / fs) */
        if (w > 72000) w = 72000;
        int32_t d = 92682 - (int32_t)((rut >> 4) * 4900);                /* Q16: 1,41 (sin resonancia) a 0,29 */
        int32_t in = filtro_en >> 4;
        int32_t hp = in - s->lp - (int32_t)(((int64_t)d * s->bp) >> 16);
        s->bp += (int32_t)(((int64_t)w * hp) >> 16);
        s->lp += (int32_t)(((int64_t)w * s->bp) >> 16);
        if (s->bp > (1 << 22)) s->bp = 1 << 22;
        if (s->bp < -(1 << 22)) s->bp = -(1 << 22);
        if (s->lp > (1 << 22)) s->lp = 1 << 22;
        if (s->lp < -(1 << 22)) s->lp = -(1 << 22);
        int32_t f = 0;
        if (modo & 0x10) f += s->lp;
        if (modo & 0x20) f += s->bp;
        if (modo & 0x40) f += hp;
        directo += f * 16;
    } else directo += filtro_en;
    int32_t vol = modo & 15;
    int64_t mezcla = ((int64_t)directo + (1 << 18)) * vol / 15;          /* el desnivel del 6581: cambiar el volumen suena (digis) */
    int32_t o = (int32_t)(mezcla >> 6);
    if (o > 32767) o = 32767;
    if (o < -32768) o = -32768;
    return (int16_t)o;
}
