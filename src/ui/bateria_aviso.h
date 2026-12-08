/* SOMA_615_BATERIA: cuando avisar de la bateria (puro, sin estado global: lo prueba tests/test_bateria_615.c).
 * Descargando: al bajar del 20 % (baja), del 10 % (muy baja) y del 5 % (casi agotada), una vez cada uno; si vuelve a subir unos
 * puntos (3 por encima) o se enchufa el cargador, se rearma. Con el cargador: «cargada» una vez al llegar al 100 %. */
#ifndef SOMA_BATERIA_AVISO_H
#define SOMA_BATERIA_AVISO_H
enum { BAT_AV_NADA = 0, BAT_AV_BAJA, BAT_AV_MUY_BAJA, BAT_AV_AGOTADA, BAT_AV_CARGADA };
struct bat_av { unsigned dados; };                    /* bit 0 baja, 1 muy baja, 2 agotada, 3 cargada */
/* pct 0..100 (o <0 si no se sabe); carga: 0 descargando, 1 cargando, 2 enchufado sin cargar */
static inline int bat_aviso(struct bat_av *s, int pct, int carga)
{
    if (pct < 0) return BAT_AV_NADA;
    if (carga) {
        s->dados &= ~7u;
        if (pct >= 100 && !(s->dados & 8u)) { s->dados |= 8u; return BAT_AV_CARGADA; }
        return BAT_AV_NADA;
    }
    if (pct < 95) s->dados &= ~8u;
    if (pct > 23) s->dados &= ~1u;
    if (pct > 13) s->dados &= ~2u;
    if (pct > 8)  s->dados &= ~4u;
    int n = pct <= 5 ? BAT_AV_AGOTADA : pct <= 10 ? BAT_AV_MUY_BAJA : pct <= 20 ? BAT_AV_BAJA : BAT_AV_NADA;
    if (!n || (s->dados & (1u << (n - 1)))) return BAT_AV_NADA;
    s->dados |= (1u << n) - 1u;                       /* el 5 % ya no avisa luego del 10 % ni del 20 % */
    return n;
}
/* color del nivel en la barra: 2 rojo, 1 ambar, 0 normal */
static inline int bat_nivel_color(int pct, int carga) { return carga ? 0 : pct <= 10 ? 2 : pct <= 20 ? 1 : 0; }
#endif
