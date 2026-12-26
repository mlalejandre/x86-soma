/* SOMA_1136_WEBGL: lo poco de texto que usa el dibujo en 3D. El proceso del navegador no lleva biblioteca de C. */
#ifndef GL_CAD_H
#define GL_CAD_H
#include <stddef.h>
void *memcpy(void *, const void *, size_t); void *memset(void *, int, size_t); void *memmove(void *, const void *, size_t); int memcmp(const void *, const void *, size_t);
static inline size_t gl_largo(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
static inline int gl_comp(const char *a, const char *b, size_t n) { size_t i = 0; while (i < n && a[i] && a[i] == b[i]) i++; return i == n ? 0 : (int)(unsigned char)a[i] - (int)(unsigned char)b[i]; }
static inline const char *gl_busca(const char *a, const char *b) { const size_t n = gl_largo(b); for (; *a; a++) if (!gl_comp(a, b, n)) return a; return n ? 0 : a; }
static inline void gl_anade(char *d, size_t cabe, const char *s) { size_t n = gl_largo(d); while (*s && n + 1 < cabe) d[n++] = *s++; d[n] = 0; }
#undef strlen
#undef strcmp
#undef strncmp
#undef strstr
#define strlen(s) gl_largo(s)
#define strcmp(a, b) gl_comp(a, b, (size_t)-1)
#define strncmp(a, b, n) gl_comp(a, b, n)
#define strstr(a, b) gl_busca(a, b)
#endif
