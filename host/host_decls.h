/* Forced include for the host build: SDK libc extensions the engine calls. */
#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
int ramfs_add(const char *name, void *data, size_t size);
#ifdef __cplusplus
}
#endif
