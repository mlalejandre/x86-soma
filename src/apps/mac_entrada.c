/* SOMA_1222_MAC: lo que entra en SOMA MAC por el registro de desplazamiento del VIA: el teclado del Plus (M0110A), el ADB del SE y del Classic, y el reloj. */
#include "mac_maq.h"
#define A (&m->adb)
#define SALE(m) ((m)->v.acr & 0x10)                             /* el registro va hacia fuera */

/* el teclado del Plus (M0110A) manda el codigo de ADB por dos y uno mas; las flechas y el bloque numerico, con 79h delante, y + * / =, ademas, con 71h */
static void cola(struct mac_maq *m, uint8_t v) { if (m->kb_n < sizeof m->kb_cola) m->kb_cola[(m->kb_i + m->kb_n++) % sizeof m->kb_cola] = v; }
void mac_tecla(struct mac_maq *m, uint8_t c, int suelta)
{
    static const uint8_t E[9][2] = { { 0x3B, 0x0D }, { 0x3C, 0x05 }, { 0x3D, 0x11 }, { 0x3E, 0x1B }, { 0x47, 0x0F }, { 0x43, 0x85 }, { 0x45, 0x8D }, { 0x4B, 0x9B }, { 0x51, 0x91 } }; uint8_t s = suelta ? 0x80 : 0;
    if (m->p->adb) { cola(m, (uint8_t)((c & 0x7F) | s)); return; }
    for (int i = 0; i < 9; i++) if (E[i][0] == c) { if (E[i][1] & 0x80) cola(m, 0x71 | s); cola(m, 0x79); cola(m, (uint8_t)((E[i][1] & 0x7F) | s)); return; }
    if (c == 0x36 || c > 0x5C) return;                           /* no tiene Control ni teclas de funcion */
    if (c >= 0x40) cola(m, 0x79);
    cola(m, (uint8_t)(((c & 0x3F) << 1 | 1) | s));
}
/* el Mac manda una orden de un byte y el teclado contesta otro: 10h, que hay (espera hasta un cuarto de segundo); 14h, que hay ya; 16h, que modelo eres; 36h, prueba */
static void plus_manda(struct mac_maq *m) { m->kb_cmd = m->v.sr; m->kb_fase = 1; m->kb_t = m->t + mac_us(2900); }
static void plus_pasa(struct mac_maq *m)
{
    if (!m->kb_fase || m->t < m->kb_t) return;
    if (m->kb_fase == 1) { m->kb_fase = 2; m->kb_t = m->t + mac_us(m->kb_cmd == 0x10 ? 1500 : 1000); mac_via_pide(m, 4); m->kb_lim = m->t + mac_us(250000); return; }
    if (SALE(m)) { m->kb_t = m->t + mac_us(500); return; }       /* aun no ha dado la vuelta al registro */
    uint8_t r; if (m->kb_cmd == 0x16) r = 0x0B; else if (m->kb_cmd == 0x36) r = 0x7D; else if (m->kb_n) { r = m->kb_cola[m->kb_i]; m->kb_i = (uint8_t)((m->kb_i + 1) % sizeof m->kb_cola); m->kb_n--; } else if (m->kb_cmd == 0x10 && m->t < m->kb_lim) { m->kb_t = m->t + mac_us(4000); return; } else r = 0x7B;
    m->kb_fase = 0; m->v.sr = r; mac_via_pide(m, 4);
}

/* ---------------------------------------------------------------- ADB. Un chip hace de intermediario: el Mac le dice por dos hilos (ST1 y ST0) en que parte de la conversacion esta: 0, una orden; 1 y 2, bytes alternos; 3, nada */
int mae_tiene(const struct mac_maq *m, int d) { return d ? A->boton != A->boton_d || A->dx || A->dy : m->kb_n != 0; }
void mae_lee(struct mac_maq *m, int d)
{
    A->n = 0; if (!mae_tiene(m, d)) return;
    if (d) { A->buf[0] = (uint8_t)((A->boton ? 0 : 0x80) | (A->dy & 0x7F)); A->buf[1] = (uint8_t)(0x80 | (A->dx & 0x7F)); A->dx = A->dy = 0; A->boton_d = A->boton; A->n = 2; return; }
    for (int i = 0; i < 2; i++) { A->buf[i] = 0xFF; if (m->kb_n) { A->buf[i] = m->kb_cola[m->kb_i]; m->kb_i = (uint8_t)((m->kb_i + 1) % sizeof m->kb_cola); m->kb_n--; } }
    A->n = 2;
}
void mae_orden(struct mac_maq *m, uint8_t c)                    /* la orden ya ha llegado entera */
{
    A->cmd = c; int dir = c >> 4, d = dir == A->dir[0] ? 0 : dir == A->dir[1] ? 1 : -1; A->n = A->i = 0; A->oye = 0; A->irq = 0;
    if (!(c & 15)) { A->dir[0] = 2; A->dir[1] = 3; A->man[0] = 2; A->man[1] = 1; A->leds = 0xFF; return; }        /* reiniciar el bus */
    if ((c & 15) == 1) { if (d == 0) m->kb_n = 0; return; }                                                        /* vaciar */
    if ((c >> 2 & 3) == 2) { A->oye = 1; return; }
    if ((c >> 2 & 3) != 3) return;
    if ((c & 3) == 0) A->ult = c;
    if (d < 0) return;
    switch (c & 3) { case 0: mae_lee(m, d); break; case 2: if (!d) { A->buf[0] = 0xFF; A->buf[1] = A->leds; A->n = 2; } break; case 3: A->buf[0] = (uint8_t)(0x60 | A->dir[d]); A->buf[1] = A->man[d]; A->n = 2; break; default: break; }
}
void mae_oido(struct mac_maq *m)                             /* ha acabado de mandar datos */
{
    uint8_t c = A->cmd; int dir = c >> 4, d = dir == A->dir[0] ? 0 : dir == A->dir[1] ? 1 : -1; A->oye = 0; if (d < 0 || A->n < 2) return;
    if ((c & 3) == 2 && !d) A->leds = A->buf[1];
    if ((c & 3) == 3) { uint8_t h = A->buf[1], n = A->buf[0] & 15; if (h == 0 || h == 0xFE) A->dir[d] = n; else if (h != 0xFD && h != 0xFF && ((d == 0 && h >= 1 && h <= 3) || (d == 1 && (h == 1 || h == 2)))) A->man[d] = h; }
}
static int otro(const struct mac_maq *m) { int d = (A->ult >> 4) == A->dir[0] ? 0 : (A->ult >> 4) == A->dir[1] ? 1 : -1; return (d != 0 && mae_tiene(m, 0)) || (d != 1 && mae_tiene(m, 1)); }      /* alguien mas pide hablar */
static void adb_pasa(struct mac_maq *m)
{
    if (!A->t || m->t < A->t) return;
    A->t = 0;
    if (A->est == 0) { mae_orden(m, m->v.sr); mac_via_pide(m, 4); return; }
    if (A->est == 3) {                                          /* sin nada que hacer, el chip pregunta el solo, cada 11 ms, al ultimo que hablo */
        if (SALE(m) && !A->hacia) { A->hacia = 1; A->t = m->t + mac_us(11000); return; }      /* puede que vaya a mandar algo; si no, el chip mueve el registro igual, y lo que habia vuelve a su sitio */
        int d = (A->ult >> 4) == A->dir[0] ? 0 : (A->ult >> 4) == A->dir[1] ? 1 : -1, o = otro(m), ya = A->n && !A->i && A->cmd == A->ult;      /* ya: contesto a la orden y nadie lo ha recogido */
        if (!ya && !(d >= 0 && mae_tiene(m, d)) && !o) { A->t = m->t + mac_us(11000); return; }
        if (!ya) { A->n = A->i = 0; if (d >= 0) mae_lee(m, d); }
        A->hacia = 0; A->cmd = A->ult; if (!SALE(m)) m->v.sr = A->ult; A->irq = 1; mac_via_pide(m, 4); return;
    }
    if (A->oye) { if (A->n < sizeof A->buf) A->buf[A->n++] = m->v.sr; A->irq = 0; mac_via_pide(m, 4); return; }
    if (A->i < A->n) { m->v.sr = A->buf[A->i++]; A->irq = (uint8_t)(A->i == 2 && otro(m)); }
    else { m->v.sr = A->n ? 0 : 0xFF; A->irq = (uint8_t)(A->n || !A->i || otro(m)); if (!A->n) A->i = 1; }        /* se acabo, o no ha contestado nadie */
    mac_via_pide(m, 4);
}

/* ---------------------------------------------------------------- el reloj: orden y dato, de 8 en 8 bits, el mas alto primero */
static uint8_t rtc_l(struct mac_maq *m, uint8_t c)
{
    c &= 0x7F; if (c == 0x01 || c == 0x05 || c == 0x09 || c == 0x0D || c == 0x11 || c == 0x15 || c == 0x19 || c == 0x1D) return (uint8_t)(m->segundos >> (8 * (c >> 2 & 3)));
    if ((c & 0x73) == 0x21) return m->rtc.pram[8 + (c >> 2 & 3)];
    if ((c & 0x43) == 0x41) return m->rtc.pram[16 + (c >> 2 & 15)];
    return 0;
}
static void rtc_e(struct mac_maq *m, uint8_t c, uint8_t v)
{
    struct mac_rtc *r = &m->rtc; if (c == 0x35) { r->prot = v >> 7; return; }
    if (r->prot) return;
    if (c == 0x01 || c == 0x05 || c == 0x09 || c == 0x0D) { uint32_t s = 8 * (c >> 2 & 3); m->segundos = (m->segundos & ~(255u << s)) | (uint32_t)v << s; }
    else if ((c & 0x73) == 0x21) r->pram[8 + (c >> 2 & 3)] = v;
    else if ((c & 0x43) == 0x41) r->pram[16 + (c >> 2 & 15)] = v;
}
void mae_rtc(struct mac_maq *m)
{
    struct mac_rtc *r = &m->rtc; const struct mac_via *v = &m->v; uint8_t b = v->orb & v->ddrb; int clk = b >> 1 & 1, sube = clk && !r->clk; r->clk = (uint8_t)clk;
    if ((b & 4) || !(v->ddrb & 4)) { r->fase = r->n = 0; r->sal = 1; return; }       /* no le hablan */
    if (!sube) return;
    if (r->fase == 3) { r->sal = r->dato >> 7; r->dato = (uint8_t)(r->dato << 1); if (++r->n == 8) { r->n = 0; r->fase = 4; } return; }
    if (r->fase == 4) return;
    r->dato = (uint8_t)(r->dato << 1 | (b & 1)); if (++r->n < 8) return;
    r->n = 0; uint8_t d = r->dato;
    if (r->fase == 0) { r->cmd = d; int larga = (d & 0x78) == 0x38; if (larga) { r->fase = 1; return; } if (d & 0x80) { r->dato = rtc_l(m, d); r->fase = 3; } else r->fase = 2; return; }
    if (r->fase == 1) { r->sub = (uint8_t)((r->cmd & 7) << 5 | (d >> 2 & 31)); if (r->cmd & 0x80) { r->dato = r->pram[r->sub]; r->fase = 3; } else r->fase = 5; return; }
    if (r->fase == 2) rtc_e(m, r->cmd, d); else if (r->fase == 5 && !r->prot) r->pram[r->sub] = d;
    r->fase = 4;
}

/* ---------------------------------------------------------------- lo que pide el VIA */
void mae_via(struct mac_maq *m)
{
    if (MAC_MCU(m->p)) { mcu_via(m); return; }                        /* SOMA_1244_MAC_LC: lo lleva todo otro chip */
    mae_rtc(m); if (!m->p->adb) return;
    uint8_t e = (uint8_t)((m->v.orb | ~m->v.ddrb) >> 4 & 3); if (e == A->est) return;
    if (A->oye && e == 3) mae_oido(m);
    A->est = e; A->hacia = 0; if (e == 3) { A->irq = 0; A->t = m->t + mac_us(11000); } else A->t = m->t + mac_us(e ? 1000 : 900);
}
void mae_sr(struct mac_maq *m)
{
    if (MAC_MCU(m->p) || !SALE(m)) return;
    if (!m->p->adb) { if ((m->v.acr & 0x0C) == 0x0C) plus_manda(m); }
    else if (A->est == 0 && !A->t) A->t = m->t + mac_us(900);      /* SOMA_1271_MAC_LIBRE: otra orden detras de la anterior, sin tocar los hilos */
}
void mae_acr(struct mac_maq *m) { (void)m; }
void mae_pasa(struct mac_maq *m) { if (MAC_MCU(m->p)) { mcu_pasa(m); return; } if (m->p->adb) adb_pasa(m); else plus_pasa(m); }
uint64_t mae_proximo(const struct mac_maq *m) { return MAC_MCU(m->p) ? mcu_proximo(m) : m->p->adb ? A->t : m->kb_fase ? m->kb_t : 0; }
void mae_reinicia(struct mac_maq *m)
{
    uint8_t b = A->boton; if (MAC_MCU(m->p)) mcu_via(m);
    __builtin_memset(A, 0, sizeof *A); A->boton = A->boton_d = b; A->est = 3; A->dir[0] = 2; A->dir[1] = 3; A->man[0] = 2; A->man[1] = 1; A->leds = 0xFF; A->ult = 0x3C; A->t = m->t + mac_us(11000);
    m->kb_n = m->kb_i = m->kb_fase = 0; m->rtc.fase = m->rtc.n = m->rtc.clk = 0; m->rtc.sal = 1;
}
