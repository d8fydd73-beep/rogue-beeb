/* syscalls.c - connects newlib (the C library) to the BBC Micro's OS.
 * stdin/stdout/stderr go to the Beeb keyboard and screen;
 * other files go to the Beeb's filing system (MMFS/DFS) via OS_Find/BGet/BPut.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/times.h>
#include "beeb_os.h"
#include "lzss.h"

/* ---------- start-up ---------- */

/* Called from crt0 before anything else. Files left open by an earlier run
 * (for example after BREAK) stay open on the Beeb and cause an "Open" error
 * next time, so close everything first (like *CLOSE). */
void beeb_rt_init(void)
{
    os_close(0);
}

extern int main(int argc, char **argv, char **envp);

/* Programs can supply their own beeb_start() (Rogue does, for its start-up menu) */
__attribute__((weak)) void beeb_start(void)
{
    static char *argv[] = { "rogue", 0 };
    static char *envp[] = { 0 };
    exit(main(1, argv, envp));
}

/* ---------- memory ---------- */

extern char end;           /* from beeb.ld: end of program */
extern char __heap_limit;  /* from beeb.ld */

void *_sbrk(int incr)
{
    static char *brk = 0;
    if (brk == 0)
        brk = &end;
    if (brk + incr > &__heap_limit) {
        errno = ENOMEM;
        return (void *)-1;
    }
    char *prev = brk;
    brk += incr;
    return prev;
}

/* ---------- file table ---------- */

/* When set, print a '.' for every 1K read from or written to a file, so long
 * loads and saves on the Beeb show they are still going. */
int beeb_file_progress = 0;
static unsigned int progress_bytes = 0;

static void progress(int n)
{
    if (!beeb_file_progress) return;
    progress_bytes += n;
    while (progress_bytes >= 1024) {
        progress_bytes -= 1024;
        os_writec('.');
    }
}

#define MAXFILES 16
static int handle_of[MAXFILES];   /* Beeb file handle for each fd; 0 = unused */

/* Files opened for reading ("r") are loaded whole with OS_File (like *LOAD),
 * which is far quicker than fetching each byte over the Tube with OSBGET.
 * Files opened for writing from scratch ("w") are built up in memory and
 * written to disc in one go with OS_File (like *SAVE) when closed. The
 * filing system then knows the full size before it picks where to put the
 * file, so a file can never grow over the top of another one. (Writing a
 * byte at a time with OSBPUT let the score file overwrite the start of ROGUE.) */
#define MEMFILE (-1)
typedef struct {
    char  *buf;
    int    len, cap, pos;
    int    writing;               /* 1 = save on close, 0 = loaded for reading */
    char   name[32];
} memfile_t;
static memfile_t memfile[MAXFILES];

static int fd_to_handle(int fd)
{
    if (fd < 3 || fd >= MAXFILES || handle_of[fd] == 0) {
        errno = EBADF;
        return 0;
    }
    return handle_of[fd];
}

static int free_fd(void)
{
    for (int fd = 3; fd < MAXFILES; fd++)
        if (handle_of[fd] == 0)
            return fd;
    return -1;
}

int _open(const char *name, int flags, int mode)
{
    (void)mode;
    if ((flags & O_ACCMODE) == O_WRONLY && (flags & O_TRUNC) && !(flags & O_APPEND)) {
        int fd = free_fd();
        if (fd < 0) { errno = EMFILE; return -1; }
        memfile_t *m = &memfile[fd];
        m->buf = NULL;
        m->len = m->cap = m->pos = 0;
        m->writing = 1;
        strncpy(m->name, name, sizeof m->name - 1);
        m->name[sizeof m->name - 1] = 0;
        handle_of[fd] = MEMFILE;
        return fd;
    }
    if ((flags & O_ACCMODE) == O_RDONLY) {
        int h = os_find(OPEN_IN, name);       /* does it exist, and how long is it? */
        if (h == 0) { errno = ENOENT; return -1; }
        int len = os_args(2, h, 0);
        os_close(h);
        int fd = free_fd();
        if (fd < 0) { errno = EMFILE; return -1; }
        memfile_t *m = &memfile[fd];
        m->buf = malloc(len > 0 ? len : 1);
        if (!m->buf) { errno = ENOMEM; return -1; }
        if (len > 0)
            os_file_load(name, m->buf);
        if (lzss_is_packed((unsigned char *)m->buf, len)) {      /* a compressed file */
            unsigned char *plain = NULL;
            int plen = lzss_unpack((unsigned char *)m->buf, len, &plain);
            if (plen < 0) { free(m->buf); errno = EIO; return -1; }
            free(m->buf);
            m->buf = (char *)plain;
            len = plen;
        }
        m->len = m->cap = len;
        m->pos = 0;
        m->writing = 0;
        strncpy(m->name, name, sizeof m->name - 1);
        m->name[sizeof m->name - 1] = 0;
        handle_of[fd] = MEMFILE;
        return fd;
    }
    int op;
    switch (flags & O_ACCMODE) {
    case O_RDONLY: op = OPEN_IN; break;
    case O_WRONLY: op = (flags & O_APPEND) ? OPEN_UP : OPEN_OUT; break;
    default:       op = OPEN_UP; break;
    }
    if (op == OPEN_UP && (flags & O_TRUNC))
        op = OPEN_OUT;

    int h = os_find(op, name);
    if (h == 0 && op == OPEN_UP && (flags & O_CREAT))
        h = os_find(OPEN_OUT, name);          /* file didn't exist: create it */
    if (h == 0) {
        errno = ENOENT;
        return -1;
    }
    if (flags & O_APPEND)
        os_args(1, h, os_args(2, h, 0));      /* pointer = extent */

    int fd = free_fd();
    if (fd >= 0) {
        handle_of[fd] = h;
        return fd;
    }
    os_close(h);
    errno = EMFILE;
    return -1;
}

int _close(int fd)
{
    if (fd < 3) return 0;
    int h = fd_to_handle(fd);
    if (!h) return -1;
    if (h == MEMFILE) {
        memfile_t *m = &memfile[fd];
        if (m->writing) {
            /* compress (Rogue's 38K save files become about 9K) unless that doesn't help */
            static char empty;
            unsigned char *packed = NULL;
            int plen = m->len > 0 ? lzss_pack((unsigned char *)m->buf, m->len, &packed) : -1;
            if (plen > 0 && plen < m->len) {
                os_file_save(m->name, 0, 0, packed, packed + plen);
            } else {
                char *start = m->buf ? m->buf : &empty;
                os_file_save(m->name, 0, 0, start, start + m->len);
            }
            free(packed);
        }
        free(m->buf);
        m->buf = NULL;
        handle_of[fd] = 0;
        return 0;
    }
    os_close(h);
    handle_of[fd] = 0;
    return 0;
}

int _write(int fd, const char *buf, int len)
{
    if (fd == 1 || fd == 2) {
        for (int i = 0; i < len; i++) {
            if (buf[i] == '\n')
                os_writec('\r');               /* Beeb needs CR as well as LF */
            os_writec((unsigned char)buf[i]);
        }
        return len;
    }
    int h = fd_to_handle(fd);
    if (!h) return -1;
    if (h == MEMFILE) {
        memfile_t *m = &memfile[fd];
        if (!m->writing) { errno = EBADF; return -1; }   /* opened for reading */
        if (m->pos + len > m->cap) {
            int cap = m->cap ? m->cap : 4096;
            while (cap < m->pos + len) cap *= 2;
            char *nb = realloc(m->buf, cap);
            if (!nb) { errno = ENOSPC; return -1; }
            m->buf = nb;
            m->cap = cap;
        }
        memcpy(m->buf + m->pos, buf, len);
        m->pos += len;
        if (m->pos > m->len) m->len = m->pos;
        progress(len);
        return len;
    }
    for (int i = 0; i < len; i++)
        os_bput((unsigned char)buf[i], h);
    progress(len);
    return len;
}

int _read(int fd, char *buf, int len)
{
    if (len <= 0) return 0;
    if (fd == 0) {
        int c = os_readc();
        buf[0] = (c == '\r') ? '\n' : (char)c;
        return 1;
    }
    int h = fd_to_handle(fd);
    if (!h) return -1;
    if (h == MEMFILE) {
        memfile_t *m = &memfile[fd];
        if (m->writing) { errno = EBADF; return -1; }    /* opened for writing */
        int n = m->len - m->pos;
        if (n > len) n = len;
        if (n < 0) n = 0;
        memcpy(buf, m->buf + m->pos, n);
        m->pos += n;
        return n;
    }
    int n = 0;
    while (n < len) {
        int eof;
        int c = os_bget(h, &eof);
        if (eof) break;
        buf[n++] = (char)c;
    }
    progress(n);
    return n;
}

int _lseek(int fd, int offset, int whence)
{
    int h = fd_to_handle(fd);
    if (!h) return -1;
    if (h == MEMFILE) {
        memfile_t *m = &memfile[fd];
        int pos = (whence == SEEK_SET) ? offset :
                  (whence == SEEK_CUR) ? m->pos + offset : m->len + offset;
        if (pos < 0) { errno = EINVAL; return -1; }
        m->pos = pos;
        return pos;
    }
    int pos;
    switch (whence) {
    case SEEK_SET: pos = offset; break;
    case SEEK_CUR: pos = os_args(0, h, 0) + offset; break;
    case SEEK_END: pos = os_args(2, h, 0) + offset; break;
    default: errno = EINVAL; return -1;
    }
    os_args(1, h, pos);
    return pos;
}

int _fstat(int fd, struct stat *st)
{
    memset(st, 0, sizeof(*st));
    st->st_mode = (fd < 3) ? S_IFCHR : S_IFREG;
    st->st_nlink = 1;
    return 0;
}

int _stat(const char *name, struct stat *st)
{
    int h = os_find(OPEN_IN, name);
    if (h == 0) { errno = ENOENT; return -1; }
    memset(st, 0, sizeof(*st));
    st->st_mode = S_IFREG;
    st->st_nlink = 1;
    st->st_size = os_args(2, h, 0);
    os_close(h);
    return 0;
}

int lstat(const char *name, struct stat *st)    /* no links on DFS */
{
    return _stat(name, st);
}

int _isatty(int fd)
{
    return fd < 3;
}

int _unlink(const char *name)
{
    int h = os_find(OPEN_IN, name);        /* *DELETE of a missing file is an OS error */
    if (h == 0) { errno = ENOENT; return -1; }
    os_close(h);
    char cmd[64];
    snprintf(cmd, sizeof cmd, "DELETE %s", name);
    os_cli(cmd);
    return 0;
}

int _link(const char *old, const char *new)
{
    (void)old; (void)new;
    errno = EMLINK;
    return -1;
}

/* ---------- time ---------- */

/* OS_Word 1 reads the Beeb's centisecond clock (5 bytes) */
static unsigned int centiseconds(void)
{
    unsigned char block[8] = {0};
    os_word(1, block);
    return block[0] | (block[1] << 8) | (block[2] << 16) | ((unsigned int)block[3] << 24);
}

int _gettimeofday(struct timeval *tv, void *tz)
{
    (void)tz;
    unsigned int cs = centiseconds();
    tv->tv_sec  = cs / 100;
    tv->tv_usec = (cs % 100) * 10000;
    return 0;
}

clock_t _times(struct tms *t)
{
    clock_t c = (clock_t)centiseconds();
    if (t) {
        t->tms_utime = c;
        t->tms_stime = 0;
        t->tms_cutime = 0;
        t->tms_cstime = 0;
    }
    return c;
}

/* ---------- process ---------- */

void _exit(int status)
{
    (void)status;
    os_close(0);                       /* close every file we opened (*CLOSE) */
    os_exit();
    for (;;) ;
}

int _getpid(void)
{
    return 1;
}

int _kill(int pid, int sig)
{
    (void)pid; (void)sig;
    errno = EINVAL;
    return -1;
}
