#ifndef D2_D2FS_H
#define D2_D2FS_H

#include <stddef.h>

/* The caller owns the read-only buffer until unmount succeeds. */
int d2_mount(const char *path, const void *data, size_t size);
/* Read a host resource in chunks under a guest-only name. */
int d2_mount_resource(const char *path, unsigned id);
int d2_unmount(const char *path);

#endif
