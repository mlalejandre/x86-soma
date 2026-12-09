/* SOMA_650_CI_MAC: como Apple clang en AArch64, sin __builtin_setjmp/__builtin_longjmp (ver src/core/salto.h): lo que los use
 * no enlaza, igual que en el Mac no compila */
#define __builtin_setjmp(b) soma_clang_aarch64_no_tiene_builtin_setjmp(b)
#define __builtin_longjmp(b, v) soma_clang_aarch64_no_tiene_builtin_longjmp(b, v)
