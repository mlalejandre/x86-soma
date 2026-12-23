/* SOMA_1033_COMPOSITOR: la pagina pintada es un anillo de filas. La fila y del documento esta en (y - base) mod cap: al desplazarse solo se pinta y se copia la
 * tira nueva, que cae en filas que ya no se ven, y no hay que mover nada. Lo usan el proceso que pinta (websvc.c) y el nucleo que lo ensena (web_r3.c) */
#ifndef WEB_ANILLO_H
#define WEB_ANILLO_H
static inline int an_fila(int base, int cap, int y) { int r = (y - base) % cap; return r < 0 ? r + cap : r; }
/* el tramo seguido que empieza en la fila y, hasta `fin` o hasta donde da la vuelta */
static inline int an_tramo(int base, int cap, int y, int fin) { int n = cap - an_fila(base, cap, y); return n < fin - y ? n : fin - y; }
/* que tira falta: la vista es [sy, sy + vh) de un documento de doc_h, hay pintado [lo, lo + n) y caben cap. dir: hacia donde se mueve (1, -1, 0). Devuelve 2 = hace
 * falta ya (la vista no esta entera), 1 = es margen, para cuando haya un rato, 0 = nada; en *y0, *y1 la tira, siempre pegada a lo que hay. -1 = no toca lo que hay: de nuevo */
static inline int an_plan(int sy, int vh, int doc_h, int lo, int n, int cap, int dir, int tira, int *y0, int *y1)
{
    int hi = lo + n, fin = sy + vh; if (doc_h < fin) doc_h = fin;
    if (n <= 0 || sy >= hi || fin <= lo) return -1;
    int libre = cap - vh, ab = dir > 0 ? libre - libre / 4 : dir < 0 ? libre / 4 : libre / 2, ar = libre - ab;      /* cuanto margen se quiere abajo y arriba */
    if (ab > doc_h - fin) ab = doc_h - fin;
    if (ar > sy) ar = sy;
    if (fin > hi) { int e = fin + (ab < tira ? ab : tira); *y0 = hi; *y1 = e; return 2; }
    if (sy < lo) { int e = sy - (ar < tira ? ar : tira); *y0 = e; *y1 = lo; return 2; }
    int fa = fin + ab - hi, fr = lo - (sy - ar), min = tira / 3;       /* lo que falta por cada lado; menos de un tercio de tira no merece la pena, salvo que sea lo ultimo */
    int va = fa >= min || (fa > 0 && fin + ab == doc_h), vr = fr >= min || (fr > 0 && sy - ar == 0);
    if (va && (dir >= 0 || !vr)) { *y0 = hi; *y1 = hi + (fa < tira ? fa : tira); return 1; }
    if (vr) { *y1 = lo; *y0 = lo - (fr < tira ? fr : tira); return 1; }
    return 0;
}
/* pone la tira en lo que hay: lo que sobra se cae por el otro lado */
static inline void an_pon(int y0, int y1, int cap, int *lo, int *n)
{
    int l = *lo, h = l + *n; if (y1 > h) { h = y1; if (h - l > cap) l = h - cap; } else { l = y0; if (h - l > cap) h = l + cap; }
    *lo = l; *n = h - l;
}
#endif
