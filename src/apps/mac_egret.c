/* SOMA_1244_MAC_LC: Egret y Cuda, el chip que en la familia LC se ocupa del teclado y el raton (ADB), del reloj, de la memoria de ajustes y de apagar. Es un procesador con su
 * programa, de Apple; aqui se imita lo que hace visto desde fuera. Habla con el Mac por el registro de desplazamiento del VIA y tres hilos: PB3, lo pide el (a cero); PB4, el
 * Mac ha dejado o ha recogido un byte; PB5, el Mac tiene la palabra. En Egret PB4 y PB5 valen a uno, y PB4 da un pulso por byte; en Cuda valen a cero, y cada cambio de PB4 es uno.
 * Un mensaje: que clase es (0, ADB; 1, el propio chip; 2, error; 3, ha pasado un segundo), un estado, la orden y sus datos. Antes de los suyos el chip manda un byte de aviso,
 * que no vale. El orden de los hilos y las ordenes, de los controladores libres de Linux y de NetBSD, que lo sacaron de los aparatos de verdad. */
#include "mac_maq.h"
#define E (&m->mcu)
#define A (&m->adb)
#define SALE (m->v.acr & 0x10)                                   /* el registro va hacia fuera: habla el Mac */
#define CUDA (m->p->lc == LC_SPICE)
enum { QUIETO, OYE, AVISA, MANDA };
#define EN(us) (E->t = m->t + mac_us(us))

static void apunta(struct mac_maq *m, const uint8_t *b, uint32_t n, int sale) { struct mac_mcu_dice *d = &E->dice[E->i_dice++ & 15]; d->n = (uint8_t)(n > 255 ? 255 : n); d->sale = (uint8_t)sale; d->va = 1; for (uint32_t i = 0; i < 8; i++) d->b[i] = i < n ? b[i] : 0; }
static uint8_t mem_l(const struct mac_maq *m, uint32_t a) { return a >> 8 == 1 ? m->rtc.pram[a & 255] : 0; }      /* en su memoria, los ajustes estan en 100h */
/* ---------------------------------------------------------------- las ordenes */
static void contesta(struct mac_maq *m, uint8_t clase, uint8_t est, uint8_t cmd) { E->sal[0] = clase; E->sal[1] = est; E->sal[2] = cmd; E->n_sal = 3; }
static void hora(struct mac_maq *m) { for (int i = 0; i < 4; i++) E->sal[E->n_sal++] = (uint8_t)(m->segundos >> (24 - 8 * i)); }
static void propia(struct mac_maq *m, const uint8_t *p, uint32_t n)      /* p[0]: la orden */
{
    uint32_t a = n > 2 ? (uint32_t)p[1] << 8 | p[2] : 0; contesta(m, 1, 0, p[0]);
    switch (p[0]) {
    case 0x01: E->mira = n > 1 && p[1]; break;                   /* que pregunte el solo al teclado y al raton */
    case 0x02: E->dir = a; E->sigue = 1; break;                  /* leer su memoria, hasta que el Mac corte */
    case 0x03: hora(m); break;
    case 0x07: E->dir = 0x100 | (a & 255); E->sigue = 1; break;
    case 0x08: for (uint32_t i = 3; i < n; i++) if ((a + i - 3) >> 8 == 1) m->rtc.pram[(a + i - 3) & 255] = p[i]; break;
    case 0x09: if (n > 4) m->segundos = (uint32_t)p[1] << 24 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 8 | p[4]; break;
    case 0x0A: m->ii.apagado = 1; break;
    case 0x0C: for (uint32_t i = 3; i < n; i++) m->rtc.pram[(a + i - 3) & 255] = p[i]; break;
    case 0x0E: if (n > 1) E->volumen = p[n - 1] >> 5; break;     /* al chip que mueve el altavoz */
    case 0x11: E->reinicia = 1; break;
    case 0x1B: E->segundo = n > 1 ? p[1] : 0; break;             /* que avise cada segundo: 1 y 2, con la hora (el 2, solo la primera vez); 3, con un byte */
    default: break;                                              /* las demas (ritmo, lista de aparatos, interruptor de programador...) se dan por hechas */
    }
}
static void hazla(struct mac_maq *m)
{
    uint32_t n = E->n_ent; const uint8_t *p = E->ent; E->n_ent = 0; E->sigue = 0; if (E->n_sal) { __builtin_memcpy(E->otro, E->sal, sizeof E->sal); E->n_otro = E->n_sal; E->n_sal = 0; }
    apunta(m, p, n, 0);
    if (n < 2 || p[0] > 1) { contesta(m, 2, 1, p[0]); return; }
    if (p[0] == 1) { propia(m, p + 1, n - 1); return; }
    uint8_t c = p[1]; int habla = (c & 0x0C) == 0x0C; A->n = 0; A->oye = 0; mae_orden(m, c);
    if (A->oye) { A->n = 0; for (uint32_t i = 2; i < n && A->n < sizeof A->buf; i++) A->buf[A->n++] = p[i]; mae_oido(m); A->n = 0; }
    contesta(m, 0, habla && !A->n ? 2 : 0, c); if (habla) for (uint32_t i = 0; i < A->n; i++) E->sal[E->n_sal++] = A->buf[i];      /* 2: no ha contestado nadie */
}
static void solo(struct mac_maq *m)                              /* sin que se lo pidan: el segundo, y lo que se teclea o se mueve */
{
    if (E->toca_seg) { E->toca_seg = 0; if (E->segundo == 3) { E->sal[0] = 3; E->n_sal = 1; return; } contesta(m, 1, 0, 3); hora(m); if (E->segundo == 2) E->segundo = 3; return; }
    if (E->mira) for (int d = 0; d < 2; d++) if (mae_tiene(m, d)) { mae_lee(m, d); if (!A->n) continue; contesta(m, 0, 0x40, (uint8_t)(A->dir[d] << 4 | 0x0C)); for (uint32_t i = 0; i < A->n; i++) E->sal[E->n_sal++] = A->buf[i]; return; }
}
/* ---------------------------------------------------------------- los hilos */
static void corta(struct mac_maq *m) { E->pide = 0; E->n_sal = E->i_sal = 0; E->sigue = 0; E->est = QUIETO; EN(400); }
static void hilos_egret(struct mac_maq *m, int ses, int va, int llena, int lva)      /* va, lva: como estaban */
{
    if (ses && !va) {
        if (E->est == AVISA && !SALE) { E->est = MANDA; E->i_sal = 0; E->falta = 1; if (llena) E->t = 0; else EN(150); return; }
        E->pide = 0; E->est = OYE; E->n_ent = 0; E->t = 0;      /* habla el Mac; lo que hubiera por decir se dice despues */
    } else if (!ses && va) {
        if (E->est == OYE) { if (E->t) { E->t = 0; if (E->n_ent < sizeof E->ent) E->ent[E->n_ent++] = m->v.sr; } E->est = QUIETO; E->obra = E->n_ent != 0; EN(E->obra ? E->ent[0] ? 600 : 2500 : 300); }
        else if (E->est == MANDA) corta(m);
        return;
    }
    if (!ses || llena == lva) return;
    if (E->est == MANDA && llena && SALE && !E->i_sal) { E->pide = 0; E->est = OYE; E->n_ent = 0; }      /* los dos a la vez: primero el Mac */
    if (E->est == OYE) { if (llena && SALE) EN(100); }
    else if (E->est == MANDA) { if (llena) E->t = 0; else if (E->falta) EN(150); }
}
static void hilos_cuda(struct mac_maq *m, int ses, int va, int llena, int lva)
{
    if (ses && !va) {
        if (E->est == AVISA && !SALE) { E->est = MANDA; E->i_sal = 0; E->falta = 1; EN(100); return; }
        E->pide = 0; E->est = OYE; E->n_ent = 0; if (SALE) EN(100); return;
    }
    if (!ses && va) {
        if (E->est == OYE) { if (E->t) { E->t = 0; if (E->n_ent < sizeof E->ent) E->ent[E->n_ent++] = m->v.sr; } E->est = QUIETO; E->obra = E->n_ent != 0; if (!E->obra) E->suena = 1; EN(E->obra ? E->ent[0] ? 600 : 2500 : 100); }
        else if (E->est == MANDA) { corta(m); E->suena = 1; EN(100); }      /* Cuda avisa tambien al acabar */
        return;
    }
    if (llena == lva) return;
    if (!ses) { if (E->est == QUIETO && !E->obra) { E->pide = (uint8_t)llena; E->suena = 1; EN(100); } return; }      /* ponerse de acuerdo al arrancar: PB3 sigue a PB4 */
    if (E->est == OYE) { if (SALE) EN(100); } else if (E->est == MANDA && E->falta) EN(100);
}
void mcu_via(struct mac_maq *m)
{
    uint8_t b = CUDA ? (uint8_t)~(m->v.orb | ~m->v.ddrb) : (uint8_t)(m->v.orb & m->v.ddrb); int ses = b >> 5 & 1, llena = b >> 4 & 1, va = E->ses, lva = E->llena; if (ses == va && llena == lva) return;
    E->ses = (uint8_t)ses; E->llena = (uint8_t)llena; if (CUDA) hilos_cuda(m, ses, va, llena, lva); else hilos_egret(m, ses, va, llena, lva);
}
void mcu_pasa(struct mac_maq *m)
{
    if (E->t && m->t >= E->t) {
        E->t = 0;
        if (E->suena) { E->suena = 0; mac_via_pide(m, 4); EN(400); return; }
        if (E->est == OYE) { if (E->n_ent < sizeof E->ent) E->ent[E->n_ent++] = m->v.sr; mac_via_pide(m, 4); return; }
        if (E->est == MANDA) {
            uint8_t v; if (E->i_sal < E->n_sal) v = E->sal[E->i_sal++]; else v = mem_l(m, E->dir++);
            E->falta = E->i_sal < E->n_sal || E->sigue; if (!E->falta) E->pide = 0;      /* al soltar PB3 dice que este es el ultimo */
            m->v.sr = v; mac_via_pide(m, 4); return;
        }
        if (E->est == AVISA) return;
        if (E->obra) { E->obra = 0; hazla(m); }
        if (E->n_sal && !E->ses) { if (SALE) { EN(200); return; } apunta(m, E->sal, E->n_sal, 1); E->pide = 1; E->est = AVISA; m->v.sr = 0xAA; mac_via_pide(m, 4); return; }
    }
    if (m->t < E->t_mira) return;
    E->t_mira = m->t + mac_us(11000); if (E->est != QUIETO || E->t || E->ses || E->n_sal || E->pide || SALE) return;
    if (E->n_otro) { __builtin_memcpy(E->sal, E->otro, sizeof E->sal); E->n_sal = E->n_otro; E->n_otro = 0; } else solo(m);
    if (E->n_sal) EN(1);
}
uint64_t mcu_proximo(const struct mac_maq *m) { uint64_t a = m->mcu.t, b = m->mcu.t_mira; return a && a < b ? a : b; }
void mcu_segundo(struct mac_maq *m)                             /* ha pasado uno */
{
    if (E->segundo) { E->toca_seg = 1; return; }
    if (mac_vive(m)) mac_e32(m, 0x20C, m->segundos);             /* nadie le ha pedido que avise: la hora se pone donde la mira el sistema */
}
void mcu_enciende(struct mac_maq *m) { __builtin_memset(E, 0, sizeof *E); E->volumen = 7; E->t_mira = m->t + mac_us(11000); mcu_via(m); }
