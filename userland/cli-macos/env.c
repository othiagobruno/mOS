/*
 * mOS — /usr/bin/env (Mach-O): mostra o ambiente ou roda um comando com ele alterado, como o env(1) do macOS.
 *   env [-i] [-u nome]... [-P caminho] [-0] [nome=valor]... [comando [arg...]]
 * Sem comando imprime o ambiente resultante (uma variável por linha; -0 separa com NUL). Os scripts "#!/usr/bin/env x"
 * e os apps que leem o ambiente do shell de login ("$SHELL -ilc env") passam por aqui. Código original.
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern char **environ;

static void uso(void) {
    fputs("uso: env [-0i] [-u nome] [-P caminho] [nome=valor ...] [comando [arg ...]]\n", stderr);
    exit(1);
}

int main(int argc, char **argv) {
    int i = 1, nul = 0;
    const char *busca = NULL;
    for (; i < argc && argv[i][0] == '-'; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "--")) { i++; break; }
        if (!strcmp(a, "-")) { environ = calloc(1, sizeof(char *)); continue; }   /* forma antiga de -i */
        for (const char *o = a + 1; *o; o++) {
            if (*o == 'i') { static char *vazio[1]; environ = vazio; }
            else if (*o == '0') nul = 1;
            else if (*o == 'u' || *o == 'P') {
                const char *v = o[1] ? o + 1 : (i + 1 < argc ? argv[++i] : NULL);
                if (!v) uso();
                if (*o == 'u') unsetenv(v); else busca = v;
                break;
            } else if (*o == 'v' || *o == 'S') {
                /* -v (detalhado) não muda o resultado; -S (dividir uma string) não é suportado */
                if (*o == 'S') { fputs("env: -S não é suportado no mOS\n", stderr); return 1; }
            } else uso();
        }
    }
    for (; i < argc && strchr(argv[i], '='); i++) {
        char *eq = strchr(argv[i], '=');
        *eq = 0;
        setenv(argv[i], eq + 1, 1);
        *eq = '=';
    }
    if (i >= argc) {
        for (char **e = environ; e && *e; e++) { fputs(*e, stdout); fputc(nul ? 0 : '\n', stdout); }
        return ferror(stdout) ? 1 : 0;
    }
    if (busca && !strchr(argv[i], '/')) {
        /* -P: procura o comando nas pastas dadas em vez do PATH */
        char cand[1024];
        const char *s = busca;
        for (;;) {
            const char *e = strchr(s, ':');
            size_t n = e ? (size_t)(e - s) : strlen(s);
            snprintf(cand, sizeof cand, "%.*s/%s", (int)n, s, argv[i]);
            if (access(cand, X_OK) == 0) { execv(cand, argv + i); break; }
            if (!e) break;
            s = e + 1;
        }
    } else execvp(argv[i], argv + i);
    int er = errno;
    fprintf(stderr, "env: %s: %s\n", argv[i], strerror(er));
    return er == ENOENT ? 127 : 126;
}
