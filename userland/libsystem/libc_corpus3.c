/*
 * mOS libSystem — mais símbolos do corpus (docs/lacunas/leonardo.md):
 *   - getpass / readpassphrase (leitura de senha sem eco) — basictex, comfy, keka, proxyman
 * Entra no libSystem.mos pelo glob de tools/build.sh. Teste: tools/libc_corpus3_hosttest.sh
 */
#include "sys.h"
#include <stdarg.h>

typedef int wchar_t_;
typedef void FILE;

/* do resto do libSystem (no host, da libc do host) */

/* ---------------------------------------------------------------- readpassphrase / getpass */
int open(const char *path, int flags, ...);
long read(int fd, void *b, unsigned long n);
long write(int fd, const void *b, unsigned long n);
int close(int fd);
size_t strlen(const char *s);
typedef unsigned long tcflag_t_;
typedef struct { tcflag_t_ iflag, oflag, cflag, lflag; unsigned char cc[20]; tcflag_t_ ispeed, ospeed; } cx_termios;
int tcgetattr(int fd, cx_termios *t);
int tcsetattr(int fd, int act, const cx_termios *t);

#define RPP_ECHO_ON    0x01
#define RPP_REQUIRE_TTY 0x02
#define RPP_FORCELOWER 0x04
#define RPP_FORCEUPPER 0x08
#define RPP_SEVENBIT   0x10
#define TC_ECHO        0x8
#define TCSAFLUSH      2

char *readpassphrase(const char *prompt, char *buf, size_t bufsiz, int flags) {
    if (!buf || bufsiz == 0) return 0;
    int close_fd = 1;
    int fd = open("/dev/tty", 0x0002 /* O_RDWR */);
    if (fd < 0) {
        if (flags & RPP_REQUIRE_TTY) return 0;
        fd = 0; close_fd = 0;                       /* sem tty: cai para a entrada padrão */
    }
    if (prompt) write(fd, prompt, strlen(prompt));
    cx_termios old, raw; int restored = 0;
    if (!(flags & RPP_ECHO_ON) && tcgetattr(fd, &old) == 0) {
        raw = old; raw.lflag &= ~(tcflag_t_)TC_ECHO;
        tcsetattr(fd, TCSAFLUSH, &raw); restored = 1;
    }
    size_t i = 0; char c;
    while (i < bufsiz - 1) {
        long r = read(fd, &c, 1);
        if (r <= 0) break;
        if (c == '\n' || c == '\r') break;
        if (flags & RPP_SEVENBIT) c &= 0x7f;
        if ((flags & RPP_FORCELOWER) && c >= 'A' && c <= 'Z') c += 32;
        if ((flags & RPP_FORCEUPPER) && c >= 'a' && c <= 'z') c -= 32;
        buf[i++] = c;
    }
    buf[i] = 0;
    if (restored) { tcsetattr(fd, TCSAFLUSH, &old); write(fd, "\n", 1); }
    if (close_fd) close(fd);
    return buf;
}
char *getpass(const char *prompt) {
    static char b[128];
    return readpassphrase(prompt, b, sizeof b, 0);   /* RPP_ECHO_OFF = 0 */
}

/* fputws: libc_wstdio.c. swprintf/fwprintf/wprintf: libc_wprintf.c. */
