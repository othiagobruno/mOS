/* mOS — teste de host da versão do macOS que o libSystem informa (userland/libsystem/mos_versao_os.h).
 * gcc -O1 -Wall tools/versao_os_host.c -o /tmp/versao_os_host && /tmp/versao_os_host
 * Confere a comparação que o #available e o -[NSProcessInfo isOperatingSystemAtLeastVersion:] usam (maior, menor e
 * correção) e que as cadeias batem com os números. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../userland/libsystem/mos_versao_os.h"

static int falhas, total;
#define CHECK(c, m) do { total++; if (!(c)) { falhas++; printf("FALHA: %s\n", m); } } while (0)

int main(void) {
    long M = MOS_OS_MAIOR, m = MOS_OS_MENOR, c = MOS_OS_CORRECAO;
    CHECK(mos_os_pelo_menos(M, m, c), "a própria versão");
    CHECK(mos_os_pelo_menos(M - 1, 99, 99), "um maior abaixo, com menor e correção altos");
    if (M > 14) CHECK(mos_os_pelo_menos(14, 0, 0) && mos_os_pelo_menos(14, 5, 0), "o 14.0 e o 14.5 (o bug antigo dava false no 14.x)");
    CHECK(mos_os_pelo_menos(M, 0, 0), "o maior com menor e correção zero");
    CHECK(mos_os_pelo_menos(10, 15, 7), "o 10.15.7");
    CHECK(!mos_os_pelo_menos(M + 1, 0, 0), "o maior seguinte");
    CHECK(!mos_os_pelo_menos(M, m + 1, 0), "o menor seguinte");
    CHECK(!mos_os_pelo_menos(M, m, c + 1), "a correção seguinte");
    if (m > 0) CHECK(mos_os_pelo_menos(M, m - 1, 99), "o menor anterior, com correção alta");
    char produto[16], darwin[16];
    snprintf(produto, sizeof produto, "%ld.%ld", M, m);
    snprintf(darwin, sizeof darwin, "%ld.%ld.%ld", M, m, c);
    CHECK(!strcmp(produto, MOS_OS_PRODUTO), "MOS_OS_PRODUTO bate com maior.menor");
    if (M >= 26) {   /* do macOS 26 em diante o Darwin e o iOSSupport têm o mesmo número do macOS */
        CHECK(!strcmp(darwin, MOS_DARWIN_RELEASE), "o Darwin acompanha o número do macOS");
        CHECK(!strcmp(MOS_IOSSUPPORT, MOS_OS_PRODUTO), "o iOSSupport acompanha o macOS");
    }
    printf("versao_os_host: %d/%d ok (macOS %s, build %s, Darwin %s)\n", total - falhas, total, MOS_OS_PRODUTO, MOS_OS_BUILD,
           MOS_DARWIN_RELEASE);
    return falhas ? 1 : 0;
}
