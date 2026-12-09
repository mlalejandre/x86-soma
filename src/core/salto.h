/* SOMA_650_CI_MAC: salto no local (setjmp/longjmp) portable.
 * El nucleo usa __builtin_setjmp/__builtin_longjmp (sin libc). Clang no los admite en AArch64 ("not supported for the
 * current target"): en un Mac con Apple Silicon las pruebas del anfitrion no compilaban. En AArch64 con libc (las pruebas)
 * se usan setjmp/longjmp de <setjmp.h>; en el resto, los builtins de siempre. Mismo uso: SALTO_PON(b) == 0 la primera vez,
 * SALTO_VE(b) vuelve a SALTO_PON con 1. */
#ifndef SOMA_SALTO_H
#define SOMA_SALTO_H
#if defined(__aarch64__) && __STDC_HOSTED__
#include <setjmp.h>
typedef jmp_buf soma_salto_t;
#define SALTO_PON(b) setjmp(b)
#define SALTO_VE(b)  longjmp((b), 1)
#else
typedef void *soma_salto_t[5];
#define SALTO_PON(b) __builtin_setjmp(b)
#define SALTO_VE(b)  __builtin_longjmp((b), 1)
#endif
#endif
