#include <stdint.h>
struct bigfs;
struct bigfs_stat { uint64_t size; };
#define BIGFS_T_FILE 1
int bigfs_lookup(struct bigfs *fs, const char *ruta, uint32_t *ino);
int bigfs_stat(struct bigfs *fs, uint32_t ino, struct bigfs_stat *st);
int64_t bigfs_read(struct bigfs *fs, uint32_t ino, uint64_t off, void *b, uint32_t n);
