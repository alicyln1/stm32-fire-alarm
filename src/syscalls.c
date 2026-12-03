/**
 * @file    syscalls.c
 * @brief   Minimal newlib system call stubs.
 *
 * The firmware only uses snprintf() (no stdio streams, no file system).
 * newlib-nano still references these symbols through its re-entrancy
 * layer, so they are provided here and simply report "not supported".
 */
#include <errno.h>
#include <sys/stat.h>

int _close(int fd);
int _fstat(int fd, struct stat *st);
int _isatty(int fd);
int _lseek(int fd, int ptr, int dir);
int _read(int fd, char *ptr, int len);
int _write(int fd, const char *ptr, int len);

int _close(int fd)
{
    (void)fd;
    errno = EBADF;
    return -1;
}

int _fstat(int fd, struct stat *st)
{
    (void)fd;
    st->st_mode = S_IFCHR;
    return 0;
}

int _isatty(int fd)
{
    (void)fd;
    return 1;
}

int _lseek(int fd, int ptr, int dir)
{
    (void)fd;
    (void)ptr;
    (void)dir;
    return 0;
}

int _read(int fd, char *ptr, int len)
{
    (void)fd;
    (void)ptr;
    (void)len;
    errno = ENOSYS;
    return -1;
}

int _write(int fd, const char *ptr, int len)
{
    (void)fd;
    (void)ptr;
    errno = ENOSYS;
    return len;
}
