#define _GNU_SOURCE
/*
 * mOS — teste de host de userland/libsystem/libc_corpus3.c (prefixo mos_).
 * readpassphrase lendo de um pipe.
 * Rodar: tools/libc_corpus3_hosttest.sh   (a entrada vem por pipe no .sh)
 */
#include <stdio.h>
#include <string.h>
#include <wchar.h>

/* open() do mOS: forçamos falha em /dev/tty para o readpassphrase cair na entrada padrão (fd 0, o pipe) */
int open(const char *path, int flags, ...) { (void)path; (void)flags; return -1; }

char *mos_readpassphrase(const char *, char *, size_t, int);

static int fails = 0, total = 0;
#define CK(cond, msg) do { total++; if (!(cond)) { fails++; printf("FALHA: %s\n", msg); } } while (0)

int main(void) {
    /* swprintf/fwprintf (libc_wprintf.c) e fputws (libc_wstdio.c) têm teste próprio contra a libc do macOS */
    /* ---- readpassphrase: lê do pipe (fd 0), sem eco ---- */
    { char buf[64]; char *p = mos_readpassphrase("Senha: ", buf, sizeof buf, 0);
      CK(p == buf && strcmp(buf, "s3cr3t") == 0, "readpassphrase lê a linha sem o \\n"); }

    printf("%d/%d ok\n", total - fails, total);
    return fails ? 1 : 0;
}
