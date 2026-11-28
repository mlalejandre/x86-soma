/* sustitutos de libgcc para el 68000 (la de m68k-linux usa BSR.L, del 68020) */
unsigned long __mulsi3(unsigned long a, unsigned long b) { unsigned long r = 0; while (b) { if (b & 1) r += a; a <<= 1; b >>= 1; } return r; }
unsigned long __udivsi3(unsigned long n, unsigned long d) { unsigned long q = 0, r = 0; for (int i = 31; i >= 0; i--) { r = r << 1 | ((n >> i) & 1); if (r >= d) { r -= d; q |= 1ul << i; } } return q; }
unsigned long __umodsi3(unsigned long n, unsigned long d) { unsigned long r = 0; for (int i = 31; i >= 0; i--) { r = r << 1 | ((n >> i) & 1); if (r >= d) r -= d; } return r; }
long __divsi3(long a, long b) { int neg = (a < 0) != (b < 0); unsigned long q = __udivsi3(a < 0 ? -a : a, b < 0 ? -b : b); return neg ? -(long)q : (long)q; }
long __modsi3(long a, long b) { unsigned long r = __umodsi3(a < 0 ? -a : a, b < 0 ? -b : b); return a < 0 ? -(long)r : (long)r; }
