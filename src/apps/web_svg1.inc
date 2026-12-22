/* SOMA_979_SVG: nodos y textos del arbol de un SVG. Incluido en web_svg.inc, antes del analizador. */
/* las entidades de un texto, en su sitio. Devuelve lo que ocupa */
static int sv_entidades(char *t, int n)
{
    static const struct { const char *k; char c; } E[] = { { "amp;", '&' }, { "lt;", '<' }, { "gt;", '>' }, { "quot;", '"' }, { "apos;", '\'' } }; int o = 0;
    for (int i = 0; i < n;) {
        if (t[i] != '&') { t[o++] = t[i++]; continue; }
        int k = 0; for (; k < 5; k++) { int l = sv_strlen(E[k].k); if (i + 1 + l <= n && !memcmp(t + i + 1, E[k].k, (size_t)l)) { t[o++] = E[k].c; i += 1 + l; break; } }
        if (k < 5) continue;
        if (i + 2 < n && t[i + 1] == '#') {
            int j = i + 2, hx = t[j] == 'x' || t[j] == 'X'; uint32_t v = 0; if (hx) j++;
            for (; j < n && t[j] != ';' && v < 0x110000; j++) { int d = t[j] >= '0' && t[j] <= '9' ? t[j] - '0' : hx && (t[j] | 32) >= 'a' && (t[j] | 32) <= 'f' ? (t[j] | 32) - 87 : -1; if (d < 0) break; v = v * (hx ? 16u : 10u) + (uint32_t)d; }
            if (j < n && t[j] == ';' && v && v < 0x110000) {
                if (v < 0x80) t[o++] = (char)v;
                else if (v < 0x800) { t[o++] = (char)(0xC0 | v >> 6); t[o++] = (char)(0x80 | (v & 63)); }
                else if (v < 0x10000) { t[o++] = (char)(0xE0 | v >> 12); t[o++] = (char)(0x80 | (v >> 6 & 63)); t[o++] = (char)(0x80 | (v & 63)); }
                else { t[o++] = (char)(0xF0 | v >> 18); t[o++] = (char)(0x80 | (v >> 12 & 63)); t[o++] = (char)(0x80 | (v >> 6 & 63)); t[o++] = (char)(0x80 | (v & 63)); }
                i = j + 1; continue;
            }
        }
        t[o++] = t[i++];
    }
    return o;
}
static int sv_nodo(struct svg *S, int pa, const char *nombre, const void *dom)
{
    if (S->nn >= S->ncap) return -1;
    int id = S->nn++; struct snode *N = &S->nd[id]; memset(N, 0, sizeof *N);
    N->name = (char *)(uintptr_t)nombre; N->dom = dom; N->at = S->na; N->parent = pa; N->first = N->last = N->next = -1;
    if (pa >= 0) { if (S->nd[pa].last >= 0) S->nd[S->nd[pa].last].next = id; else S->nd[pa].first = id; S->nd[pa].last = id; }
    return id;
}
static void sv_hijo_texto(struct svg *S, int pa, const char *t, int n, const void *dom) { int id = n > 0 ? sv_nodo(S, pa, "#text", dom) : -1; if (id >= 0) { S->nd[id].txt = t; S->nd[id].tl = n; } }
