// dirent.h - the SDK has no directory listing through libc: opendir() finds nothing.
#pragma once
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
#define DT_UNKNOWN 0
#define DT_REG 8
#define DT_DIR 4
struct dirent { unsigned long d_ino; unsigned char d_type; char d_name[256]; };
typedef struct pin_dir DIR;
static inline DIR *opendir(const char *p) { (void)p; return 0; }
static inline struct dirent *readdir(DIR *d) { (void)d; return 0; }
static inline int closedir(DIR *d) { (void)d; return 0; }
#ifdef __cplusplus
}
#endif
