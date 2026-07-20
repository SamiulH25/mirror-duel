#ifndef MIRROR_DUEL_FSUTIL_H
#define MIRROR_DUEL_FSUTIL_H

#include <sys/stat.h>

/* Windows mkdir takes one argument; POSIX takes mode. */
#ifdef _WIN32
static inline int md_mkdir(const char *path)
{
    return mkdir(path);
}
#else
static inline int md_mkdir(const char *path)
{
    return mkdir(path, 0755);
}
#endif

#endif /* MIRROR_DUEL_FSUTIL_H */
