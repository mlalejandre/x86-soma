/* SOMA_1635_DIBUJO_SIMD: el cuerpo de las seis mezclas, incluido dos veces por fb_simd.c (SSE2 y AVX2). Las cuentas van en 16 bits por
 * canal: todas las sumas caben (como mucho 255 * 256 = 65280). En AVX2 desempaquetar y empaquetar van por mitades, pero en las dos
 * direcciones igual, asi que cada punto vuelve a su sitio. */
#define BAJO(x)  UNPLO(x, CERO)
#define ALTO(x)  UNPHI(x, CERO)
#define SINALFA(x) AND(x, TODOS32(0x00FFFFFF))

/* tr_mix: (arriba * a + debajo * (255 - a) + 128) >> 8 */
TGT static inline V N(mix255)(V t, V u, V a, V ia)
{
    const V r = TODOS16(128);
    V l = SRL16(ADD16(ADD16(MUL16(BAJO(t), a), MUL16(BAJO(u), ia)), r), 8), h = SRL16(ADD16(ADD16(MUL16(ALTO(t), a), MUL16(ALTO(u), ia)), r), 8);
    return SINALFA(PACK(l, h));
}
TGT static void N(translucida)(uint32_t *bb, uint32_t *ul, const uint32_t *de, int32_t n, uint32_t a, int todo)
{
    const V va = TODOS16((short)a), vi = TODOS16((short)(255 - a)); int32_t i = 0;
    for (; i + ANCHO <= n; i += ANCHO) {
        V c = LEE(bb + i), m;
        if (todo) m = N(mix255)(c, LEE(de + i), va, vi);
        else {
            V ig = IGUAL32(c, LEE(ul + i));
            if (TODOIGUAL(ig)) continue;
            m = OR(AND(ig, c), ANDNOT(ig, N(mix255)(c, LEE(de + i), va, vi)));
        }
        PON(bb + i, m); PON(ul + i, m);
    }
    for (; i < n; i++) { uint32_t c = bb[i]; if (!todo && c == ul[i]) continue; bb[i] = ul[i] = e_mix255(c, de[i], a); }
    FIN();
}
TGT static void N(mezcla)(uint32_t *d, const uint32_t *t, const uint32_t *u, int32_t n, uint32_t a)
{
    const V va = TODOS16((short)a), vi = TODOS16((short)(255 - a)); int32_t i = 0;
    for (; i + ANCHO <= n; i += ANCHO) PON(d + i, N(mix255)(LEE(t + i), LEE(u + i), va, vi));
    for (; i < n; i++) d[i] = e_mix255(t[i], u[i], a);
    FIN();
}
/* ui_mix: (color * a + d * (256 - a)) >> 8 */
TGT static void N(tramo)(uint32_t *d, uint32_t rgb, int32_t n, uint32_t a)
{
    const V vi = TODOS16((short)(256 - a)), ca = MUL16(BAJO(TODOS32((int)(rgb & 0xFFFFFF))), TODOS16((short)a)); int32_t i = 0;
    for (; i + ANCHO <= n; i += ANCHO) {
        V v = LEE(d + i), l = SRL16(ADD16(ca, MUL16(BAJO(v), vi)), 8), h = SRL16(ADD16(ca, MUL16(ALTO(v), vi)), 8);
        PON(d + i, SINALFA(PACK(l, h)));
    }
    for (; i < n; i++) d[i] = e_mix256(d[i], rgb, a);
    FIN();
}
/* fb_blend_color: v = color * a + d * (255 - a) + 1; (v + (v >> 8)) >> 8 */
TGT static void N(velo)(uint32_t *d, uint32_t argb, int32_t n)
{
    const uint32_t a = argb >> 24; const V vi = TODOS16((short)(255 - a)), op = TODOS32((int)0xFF000000); int32_t i = 0;
    const V ca = ADD16(MUL16(BAJO(TODOS32((int)(argb & 0xFFFFFF))), TODOS16((short)a)), TODOS16(1));
    for (; i + ANCHO <= n; i += ANCHO) {
        V v = LEE(d + i), l = ADD16(ca, MUL16(BAJO(v), vi)), h = ADD16(ca, MUL16(ALTO(v), vi));
        l = SRL16(ADD16(l, SRL16(l, 8)), 8); h = SRL16(ADD16(h, SRL16(h, 8)), 8);
        PON(d + i, OR(PACK(l, h), op));
    }
    for (; i < n; i++) d[i] = e_blend(d[i], argb);
    FIN();
}
TGT static void N(imagen)(uint32_t *d, const uint32_t *s, int32_t n)
{
    const V uno = TODOS16(1), c255 = TODOS16(255), op = TODOS32((int)0xFF000000); int32_t i = 0;
    for (; i + ANCHO <= n; i += ANCHO) {
        V f = LEE(s + i), al = SRL32(f, 24), nada = IGUAL32(al, CERO);
        if (TODOIGUAL(nada)) continue;
        V v = LEE(d + i); al = OR(al, SLL32(al, 16));                       /* el alfa, en los dos 16 bits de cada punto */
        V al_l = UNPLO32(al, al), al_h = UNPHI32(al, al);
        V l = ADD16(ADD16(MUL16(BAJO(f), al_l), MUL16(BAJO(v), SUB16(c255, al_l))), uno), h = ADD16(ADD16(MUL16(ALTO(f), al_h), MUL16(ALTO(v), SUB16(c255, al_h))), uno);
        l = SRL16(ADD16(l, SRL16(l, 8)), 8); h = SRL16(ADD16(h, SRL16(h, 8)), 8);
        V m = OR(PACK(l, h), op);
        PON(d + i, OR(AND(nada, v), ANDNOT(nada, m)));
    }
    for (; i < n; i++) d[i] = e_blend(d[i], s[i]);
    FIN();
}
/* fb_draw_mask8: (color * m + d * (255 - m) + 127) / 255; con x < 65535, x / 255 = (x + 1 + (x >> 8)) >> 8 */
TGT static void N(mascara)(uint32_t *d, const uint8_t *mk, uint32_t rgb, int32_t n)
{
    const V c = BAJO(TODOS32((int)(rgb & 0xFFFFFF))), c255 = TODOS16(255), r = TODOS16(128); int32_t i = 0;
    for (; i + ANCHO <= n; i += ANCHO) {
        if (!HAYMASCARA(mk + i)) continue;
        V al = LEEMASCARA(mk + i), nada = IGUAL32(al, CERO), v = LEE(d + i); al = OR(al, SLL32(al, 16));
        V al_l = UNPLO32(al, al), al_h = UNPHI32(al, al);
        V l = ADD16(MUL16(c, al_l), MUL16(BAJO(v), SUB16(c255, al_l))), h = ADD16(MUL16(c, al_h), MUL16(ALTO(v), SUB16(c255, al_h)));
        /* x = l + 127: (x + 1 + (x >> 8)) >> 8 */
        l = SRL16(ADD16(ADD16(l, r), SRL16(ADD16(l, TODOS16(127)), 8)), 8); h = SRL16(ADD16(ADD16(h, r), SRL16(ADD16(h, TODOS16(127)), 8)), 8);
        V m = SINALFA(PACK(l, h));
        PON(d + i, OR(AND(nada, v), ANDNOT(nada, m)));
    }
    for (; i < n; i++) if (mk[i]) d[i] = e_mascara(d[i], rgb, mk[i]);
    FIN();
}
#undef BAJO
#undef ALTO
#undef SINALFA
