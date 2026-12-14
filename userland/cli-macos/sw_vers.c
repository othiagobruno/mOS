/* mOS — sw_vers(1): versão do sistema, como no macOS.
 *   sw_vers                 ProductName/ProductVersion/BuildVersion, uma por linha, com tabulação
 *   sw_vers -productName | -productVersion | -productVersionExtra | -buildVersion
 * Os valores vêm do mesmo lugar que o _CFCopySystemVersionDictionary do libSystem (cf_sysversion.c):
 * sysctl kern.osproductversion e kern.osversion. ProductVersionExtra (resposta rápida de segurança) não existe
 * no mOS: a opção não imprime nada, como num macOS sem RSR. Opção desconhecida: uso e código 1. */
#include <stdio.h>
#include <string.h>
#include <sys/sysctl.h>

static void ler(const char *nome, char *out, size_t cap) {
    size_t n = cap - 1;
    out[0] = 0;
    if (sysctlbyname(nome, out, &n, 0, 0) == 0 && n < cap) out[n] = 0;
    else out[0] = 0;
    n = strlen(out);
    while (n && (out[n - 1] == '\n' || out[n - 1] == 0)) out[--n] = 0;
}

int main(int argc, char **argv) {
    char ver[64], build[64];
    ler("kern.osproductversion", ver, sizeof ver);
    ler("kern.osversion", build, sizeof build);
    if (argc == 1) {
        printf("ProductName:\t\tmacOS\nProductVersion:\t\t%s\nBuildVersion:\t\t%s\n", ver, build);
        return 0;
    }
    if (argc == 2) {
        if (!strcmp(argv[1], "-productName")) { puts("macOS"); return 0; }
        if (!strcmp(argv[1], "-productVersion")) { puts(ver); return 0; }
        if (!strcmp(argv[1], "-buildVersion")) { puts(build); return 0; }
        if (!strcmp(argv[1], "-productVersionExtra")) return 0;
    }
    fprintf(stderr, "Usage: sw_vers [-productName|-productVersion|-productVersionExtra|-buildVersion]\n");
    return 1;
}
