/*
 * mOS — teste de host de userland/libsystem/getopt_bsd.c contra a libc do macOS: getopt, getopt_long e
 * getopt_long_only nos mesmos vetores (opções curtas agrupadas, argumento colado/separado/opcional, "--", "-",
 * permutação, '+'/'-'/':' no optstring, abreviação de nome longo, ambiguidade, "-W nome", optreset). Compara o valor
 * de retorno, optarg, optind, optopt, longindex, o vetor no fim (a permutação) e a mensagem do stderr.
 * Só no macOS; o fonte do mOS entra com os nomes trocados para mos_* (tools/getopt_hosttest.sh).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>
#include <unistd.h>

extern char *mos_optarg;
extern int mos_optind, mos_opterr, mos_optopt, mos_optreset;
int mos_getopt(int, char *const[], const char *);
int mos_getopt_long(int, char *const *, const char *, const struct option *, int *);
int mos_getopt_long_only(int, char *const *, const char *, const struct option *, int *);

static int flagv;
static const struct option LO[] = {
    {"help", no_argument, 0, 'h'}, {"verbose", no_argument, &flagv, 7}, {"output", required_argument, 0, 'o'},
    {"color", optional_argument, 0, 'c'}, {"colour", optional_argument, 0, 'c'}, {"col", no_argument, 0, 'C'},
    {"version", no_argument, 0, 'V'}, {"verify", no_argument, 0, 'Y'}, {"x", no_argument, 0, 'X'}, {0, 0, 0, 0},
};

static int falhas, total;

/* roda uma sequência completa e escreve um registro textual */
static void roda(int modo, int sistema, const char *opts, char **args, char *out, size_t cap) {
    char *v[32]; int n = 0;
    for (; args[n]; n++) v[n] = strdup(args[n]);
    v[n] = 0;
    char *errbuf = 0; size_t errlen = 0;
    FILE *mem = open_memstream(&errbuf, &errlen);
    FILE *old = stderr;
    stderr = mem;
    size_t o = 0;
    o += snprintf(out + o, cap - o, "[");
    if (sistema) { optind = 1; optreset = 1; opterr = 1; optarg = 0; optopt = 0; }
    else { mos_optind = 1; mos_optreset = 1; mos_opterr = 1; mos_optarg = 0; mos_optopt = 0; }
    for (int guard = 0; guard < 40; guard++) {
        int idx = -1, r; flagv = 0;
        if (sistema) r = modo == 0 ? getopt(n, v, opts) : modo == 1 ? getopt_long(n, v, opts, LO, &idx) : getopt_long_only(n, v, opts, LO, &idx);
        else r = modo == 0 ? mos_getopt(n, v, opts) : modo == 1 ? mos_getopt_long(n, v, opts, LO, &idx) : mos_getopt_long_only(n, v, opts, LO, &idx);
        char *oa = sistema ? optarg : mos_optarg;
        int oi = sistema ? optind : mos_optind, oo = sistema ? optopt : mos_optopt;
        fflush(mem);
        o += snprintf(out + o, cap - o, " r=%d a=%s i=%d", r, oa ? oa : "-", oi);
        if (r == '?' || r == ':') o += snprintf(out + o, cap - o, " oo=%d", oo);
        if (modo && r != -1 && r != '?' && r != ':') o += snprintf(out + o, cap - o, " x=%d f=%d", idx, flagv);
        if (r == -1) break;
    }
    fflush(mem);
    stderr = old;
    fclose(mem);
    o += snprintf(out + o, cap - o, " ] v=");
    for (int i = 0; i < n; i++) { o += snprintf(out + o, cap - o, "%s ", v[i]); free(v[i]); }
    /* troca o nome do programa do teste pelo mesmo nos dois */
    o += snprintf(out + o, cap - o, "| err=%s", errbuf ? errbuf : "");
    free(errbuf);
}

static void caso(int modo, const char *opts, char **args) {
    static char a[8192], b[8192];
    roda(modo, 1, opts, args, a, sizeof a);
    roda(modo, 0, opts, args, b, sizeof b);
    total++;
    if (strcmp(a, b)) {
        falhas++;
        printf("FALHA modo=%d opts=\"%s\" args:", modo, opts);
        for (int i = 0; args[i]; i++) printf(" %s", args[i]);
        printf("\n  macOS: %s\n  mOS:   %s\n", a, b);
    }
}

#define A(...) ((char *[]){"prog", __VA_ARGS__, 0})
int main(void) {
    unsetenv("POSIXLY_CORRECT");
    const char *optsets[] = {"ab:c::hvo:W;", "+ab:c::o:", "-ab:c::o:", ":ab:c::o:", "ab:", "abx:-", "hvVo:c::"};
    char **vetores[] = {
        ((char *[]){"/caminho/de/prog", "-z", "--nada", 0}),
        A("-a"), A("-ab", "val"), A("-abval"), A("-b"), A("-c"), A("-cfoo"), A("-c", "foo"), A("-z"), A("-az"),
        A("arq1", "-a", "arq2", "-b", "x", "arq3"), A("-a", "--", "-b"), A("-", "-a"), A("-a", "-", "-b", "y"),
        A("--help"), A("--he"), A("--verbose"), A("--output=f"), A("--output", "f"), A("--output"), A("--col"),
        A("--colo"), A("--color"), A("--color=red"), A("--colour", "x"), A("--ver"), A("--vers"), A("--help=1"),
        A("--nada"), A("--"), A("-W", "help"), A("-Whelp"), A("-W"), A("-help"), A("-verbose"), A("-x"), A("-o", "f", "a1", "-h"),
        A("a1", "a2", "--", "a3"), A("-a", "a1", "-b"), A("-vh", "--output=z", "q", "-c3"), A("-o"), A("--x"),
    };
    for (int m = 0; m < 3; m++)
        for (unsigned s = 0; s < sizeof optsets / sizeof *optsets; s++) {
            if (m == 0 && strchr(optsets[s], ';')) continue;   /* W; é do getopt_long */
            for (unsigned k = 0; k < sizeof vetores / sizeof *vetores; k++) caso(m, optsets[s], vetores[k]);
        }
    setenv("POSIXLY_CORRECT", "1", 1);                     /* sem permutação e com as mensagens POSIX */
    for (int m = 1; m < 3; m++)
        for (unsigned k = 0; k < sizeof vetores / sizeof *vetores; k++) caso(m, optsets[0], vetores[k]);
    unsetenv("POSIXLY_CORRECT");
    printf("getopt_hosttest: %d/%d ok\n", total - falhas, total);
    return falhas != 0;
}
