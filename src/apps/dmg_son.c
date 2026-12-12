/* SOMA_710_GBA: el sonido de la Game Boy, compartido con la Advance (ver dmg_son.h) */
#include "dmg_son.h"

#define NR(x) s->r[(x) - 0x10]
static void cero(void *d, uint32_t n) { uint8_t *a = (uint8_t *)d; while (n--) *a++ = 0; }
static const uint8_t DUTY[4][8] = { { 0, 0, 0, 0, 0, 0, 0, 1 }, { 1, 0, 0, 0, 0, 0, 0, 1 }, { 1, 0, 0, 0, 0, 1, 1, 1 }, { 0, 1, 1, 1, 1, 1, 1, 0 } };

void dmg_son_reinicia(struct dmg_son *s, int gba)
{
    cero(s, sizeof *s);
    s->gba = (uint8_t)gba;
    NR(0x26) = 0x80; NR(0x25) = 0xF3; NR(0x24) = 0x77;
    s->ch[0].dac = 1; NR(0x12) = 0xF3; s->ch[0].vol = 0xF; s->ch[0].env_per = 3; NR(0x11) = 0x80; s->ch[0].duty = 2;
    for (int i = 0; i < 4; i++) s->ch[i].lfsr = 0x7FFF;
}
static int32_t periodo(const struct dmg_son *s, int i)
{
    const struct dmg_canal *c = &s->ch[i];
    if (i < 2) return (2048 - c->freq) * 4;
    if (i == 2) return (2048 - c->freq) * 2;
    uint8_t nr43 = NR(0x22); int dv = nr43 & 7;
    return (dv ? dv * 16 : 8) << (nr43 >> 4);
}
static int barrido_calc(struct dmg_son *s)
{
    struct dmg_canal *c = &s->ch[0];
    int d = c->bar_sombra >> c->bar_desp;
    if (c->bar_neg) c->bar_usado = 1;
    int f = c->bar_neg ? c->bar_sombra - d : c->bar_sombra + d;
    if (f > 2047) c->on = 0;
    return f;
}
static void dispara(struct dmg_son *s, int i)
{
    struct dmg_canal *c = &s->ch[i];
    c->on = c->dac;
    if (!c->largo) c->largo = i == 2 ? 256 : 64;
    c->cnt = periodo(s, i);
    c->env_vol = c->vol; c->env_cnt = c->env_per;
    if (i == 2) c->paso = 0;
    if (i == 3) c->lfsr = 0x7FFF;
    if (i == 0) {
        c->bar_sombra = c->freq; c->bar_cnt = c->bar_per ? c->bar_per : 8; c->bar_usado = 0;
        c->bar_on = c->bar_per || c->bar_desp;
        if (c->bar_desp) barrido_calc(s);
    }
}
void dmg_son_secuencia(struct dmg_son *s)
{
    uint8_t q = s->secuencia = (uint8_t)((s->secuencia + 1) & 7);
    if (!(q & 1)) for (int i = 0; i < 4; i++) { struct dmg_canal *c = &s->ch[i]; if (c->largo_on && c->largo && !--c->largo) c->on = 0; }
    if (q == 2 || q == 6) {
        struct dmg_canal *c = &s->ch[0];
        if (c->bar_cnt && !--c->bar_cnt) {
            c->bar_cnt = c->bar_per ? c->bar_per : 8;
            if (c->bar_on && c->bar_per) {
                int f = barrido_calc(s);
                if (f <= 2047 && c->bar_desp) { c->bar_sombra = (uint16_t)f; c->freq = (uint16_t)f; NR(0x13) = (uint8_t)f; NR(0x14) = (uint8_t)((NR(0x14) & 0xF8) | (f >> 8)); barrido_calc(s); }
            }
        }
    }
    if (q == 7) for (int i = 0; i < 4; i++) {
        if (i == 2) continue;
        struct dmg_canal *c = &s->ch[i];
        if (c->env_per && c->env_cnt && !--c->env_cnt) {
            c->env_cnt = c->env_per;
            if (c->env_sube && c->env_vol < 15) c->env_vol++;
            else if (!c->env_sube && c->env_vol > 0) c->env_vol--;
        }
    }
}
static int banco_que_suena(const struct dmg_son *s) { return s->gba ? (NR(0x1A) >> 6) & 1 : 0; }
void dmg_son_esc(struct dmg_son *s, uint8_t r, uint8_t v)
{
    if (r >= 0x30 && r < 0x40) { s->onda[s->gba ? !banco_que_suena(s) : 0][r - 0x30] = v; return; }
    if (r < 0x10 || r > 0x26) return;
    if (r != 0x26 && !(NR(0x26) & 0x80)) return;                         /* apagado: solo NR52 */
    NR(r) = v;
    int i = r < 0x15 ? 0 : r < 0x1A ? 1 : r < 0x1F ? 2 : r < 0x24 ? 3 : 4;
    struct dmg_canal *c = i < 4 ? &s->ch[i] : 0;
    switch (r) {
    case 0x10:
        if (c->bar_neg && !(v & 8) && c->bar_usado) c->on = 0;            /* quitar la resta despues de usarla apaga el canal */
        c->bar_per = (v >> 4) & 7; c->bar_neg = (v >> 3) & 1; c->bar_desp = v & 7; break;
    case 0x11: case 0x16: c->duty = v >> 6; c->largo = (uint16_t)(64 - (v & 63)); break;
    case 0x1B: c->largo = (uint16_t)(256 - v); break;
    case 0x20: c->largo = (uint16_t)(64 - (v & 63)); break;
    case 0x12: case 0x17: case 0x21:
        c->dac = (v & 0xF8) != 0; if (!c->dac) c->on = 0;
        c->vol = v >> 4; c->env_sube = (v >> 3) & 1; c->env_per = v & 7; break;
    case 0x1A: c->dac = (v & 0x80) != 0; if (!c->dac) c->on = 0; break;
    case 0x13: case 0x18: case 0x1D: c->freq = (uint16_t)((c->freq & 0x700) | v); break;
    case 0x14: case 0x19: case 0x1E: case 0x23:
        if (i < 3) c->freq = (uint16_t)((c->freq & 0xFF) | (v & 7) << 8);
        {   /* en la primera mitad del periodo de la longitud (la secuencia acaba de contarla), activarla cuenta una vez mas */
            int primera = !(s->secuencia & 1), antes = c->largo_on;
            c->largo_on = (v >> 6) & 1;
            if (primera && !antes && c->largo_on && c->largo && !--c->largo && !(v & 0x80)) c->on = 0;
            if (v & 0x80) { int vacio = !c->largo; dispara(s, i); if (vacio && primera && c->largo_on) c->largo--; }
        }
        break;
    case 0x26:
        if (!(v & 0x80)) { for (int k = 0x10; k < 0x26; k++) NR(k) = 0; cero(s->ch, sizeof s->ch); }
        NR(0x26) = v & 0x80;
        break;
    default: break;
    }
}
uint8_t dmg_son_lee(const struct dmg_son *s, uint8_t r)
{
    static const uint8_t O[23] = { 0x80, 0x3F, 0x00, 0xFF, 0xBF, 0xFF, 0x3F, 0x00, 0xFF, 0xBF, 0x7F, 0xFF, 0x9F, 0xFF, 0xBF, 0xFF, 0xFF, 0x00, 0x00, 0xBF, 0x00, 0x00, 0x70 };
    if (r >= 0x30 && r < 0x40) return s->onda[s->gba ? !banco_que_suena(s) : 0][r - 0x30];
    if (r == 0x26) { uint8_t v = (uint8_t)((NR(0x26) & 0x80) | 0x70); for (int i = 0; i < 4; i++) if (s->ch[i].on) v |= (uint8_t)(1 << i); return v; }
    if (r >= 0x10 && r < 0x10 + 23) return (uint8_t)(NR(r) | O[r - 0x10]);
    return 0xFF;
}
static int salida_canal(const struct dmg_son *s, int i)
{
    const struct dmg_canal *c = &s->ch[i];
    if (!c->dac) return 0;
    int d = 0;
    if (c->on) {
        if (i < 2) d = DUTY[c->duty][c->paso] ? c->env_vol : 0;
        else if (i == 2) {
            int banco = banco_que_suena(s), pos = c->paso;
            if (s->gba && (NR(0x1A) & 0x20)) { banco ^= pos >> 5; pos &= 31; }   /* la Advance: 64 muestras en los dos bancos */
            pos &= 31;
            uint8_t b = s->onda[banco][pos >> 1]; int m = (pos & 1) ? b & 15 : b >> 4;
            int cv = (NR(0x1C) >> 5) & 3; d = cv ? m >> (cv - 1) : 0;
            if (s->gba && (NR(0x1C) & 0x80)) d = m * 3 / 4;                  /* la Advance: el 75 % */
        }
        else d = (~c->lfsr & 1) ? c->env_vol : 0;
    }
    return d * 2 - 15;
}
void dmg_son_mezcla(const struct dmg_son *s, int *l, int *r)
{
    int a = 0, b = 0; uint8_t pan = NR(0x25);
    if (NR(0x26) & 0x80) for (int i = 0; i < 4; i++) { int x = salida_canal(s, i); if (pan >> (4 + i) & 1) a += x; if (pan >> i & 1) b += x; }
    *l = a * (((NR(0x24) >> 4) & 7) + 1); *r = b * ((NR(0x24) & 7) + 1);
}
void dmg_son_avanza(struct dmg_son *s, int t)
{
    for (int i = 0; i < 4; i++) {
        struct dmg_canal *c = &s->ch[i];
        if (!c->on) continue;
        c->cnt -= t;
        while (c->cnt <= 0) {
            int32_t p = periodo(s, i); c->cnt += p > 0 ? p : 8;
            if (i < 2) c->paso = (uint8_t)((c->paso + 1) & 7);
            else if (i == 2) c->paso = (uint8_t)((c->paso + 1) & ((s->gba && (NR(0x1A) & 0x20)) ? 63 : 31));
            else { uint16_t x = (uint16_t)((c->lfsr ^ (c->lfsr >> 1)) & 1); c->lfsr = (uint16_t)((c->lfsr >> 1) | x << 14); if (NR(0x22) & 8) c->lfsr = (uint16_t)((c->lfsr & ~0x40u) | x << 6); }
        }
    }
}
void dmg_son_sanea(struct dmg_son *s)
{
    s->secuencia &= 7; s->gba &= 1;
    for (int i = 0; i < 4; i++) {
        struct dmg_canal *c = &s->ch[i];
        c->duty &= 3; c->paso &= 63; if (i < 2) c->paso &= 7; c->freq &= 0x7FF; c->env_vol &= 15; c->bar_desp &= 7; c->bar_sombra &= 0x7FF;
        if (c->cnt < 0 || c->cnt > 8192 * 128) c->cnt = 8;
    }
}
