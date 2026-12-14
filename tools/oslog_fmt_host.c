/* mOS — teste de host das tags de valor do os_log (userland/libsystem/oslog_fmt.inc).
 *
 *   cc -O2 -Wall -o oslog_fmt_host tools/oslog_fmt_host.c && ./oslog_fmt_host
 */
#include <stdio.h>
#include <string.h>

#include "../userland/libsystem/oslog_fmt.inc"

static int falhas;
static void ve(const char *obtido, const char *esperado, const char *caso) {
    if (strcmp(obtido, esperado)) { printf("FALHA %s: \"%s\" (esperado \"%s\")\n", caso, obtido, esperado); falhas++; }
    else printf("ok %s: %s\n", caso, obtido);
}
static const char *int_tag(const char *annot, long long v, int sg) {
    static char out[128];
    char tb[32];
    if (oslog_fmt_int_tag(out, sizeof out, oslog_tag_of(annot, tb, sizeof tb), v, sg) < 0) strcpy(out, "(sem tag)");
    return out;
}
static const char *ptr_tag(const char *annot, const void *p, unsigned n) {
    static char out[256];
    char tb[32];
    oslog_fmt_ptr_tag(out, sizeof out, oslog_tag_of(annot, tb, sizeof tb), p, n);
    return out;
}

int main(void) {
    char tb[32];
    ve(oslog_tag_of("public,uuid_t", tb, sizeof tb), "uuid_t", "tag depois da privacidade");
    ve(oslog_tag_of("private,mask.hash,bytes", tb, sizeof tb), "bytes", "tag depois da máscara");
    ve(oslog_tag_of("public", tb, sizeof tb), "", "só privacidade");

    ve(int_tag("bool", 1, 1), "true", "bool");
    ve(int_tag("public,BOOL", 0, 1), "NO", "BOOL com privacidade");
    ve(int_tag("darwin.errno", 2, 1), "[2: No such file or directory]", "darwin.errno");
    ve(int_tag("darwin.signal", 2, 1), "[SIGINT]", "darwin.signal");
    ve(int_tag("darwin.mode", 040755, 1), "drwxr-xr-x", "darwin.mode");
    ve(int_tag("bytes", 999, 1), "999 bytes", "bytes pequeno");
    ve(int_tag("bytes", 4096, 1), "4.1 KB", "bytes");
    ve(int_tag("iec-bytes", 4096, 1), "4 KiB", "iec-bytes");
    ve(int_tag("iec-bytes", 1536, 1), "1.5 KiB", "iec-bytes fração");
    ve(int_tag("bytes", 3000000000LL, 1), "3 GB", "bytes giga");
    ve(int_tag("bitrate", 1500000, 1), "1.5 Mbps", "bitrate");
    ve(int_tag("time_t", 0, 1), "1970-01-01 00:00:00 UTC", "time_t zero");
    ve(int_tag("time_t", 1797120000LL, 1), "2026-12-13 00:00:00 UTC", "time_t");
    ve(int_tag("time_t", -1, 1), "1969-12-31 23:59:59 UTC", "time_t negativo");
    unsigned char ip[4] = { 192, 168, 0, 7 };
    unsigned ipw;
    memcpy(&ipw, ip, 4);
    ve(int_tag("network:in_addr", ipw, 0), "192.168.0.7", "in_addr");
    ve(int_tag("xyz", 5, 1), "(sem tag)", "tag desconhecida");

    unsigned char u[16] = { 0xef, 0xcd, 0xab, 0x89, 0x67, 0x45, 0x23, 0x01, 0x10, 0x32, 0x54, 0x76, 0x98, 0xba, 0xdc, 0xfe };
    ve(ptr_tag("public,uuid_t", u, 16), "EFCDAB89-6745-2301-1032-547698BADCFE", "uuid_t");
    unsigned char a6[16] = { 0x20, 0x01, 0x0d, 0xb8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 };
    ve(ptr_tag("network:in6_addr", a6, 16), "2001:db8:0:0:0:0:0:1", "in6_addr");
    long long tv[2] = { 5, 250000 };
    ve(ptr_tag("timeval", tv, 16), "5.250000", "timeval");
    ve(ptr_tag("", ip, 4), "<c0a80007>", "bytes sem tag");
    ve(ptr_tag("uuid_t", 0, 16), "<null>", "ponteiro nulo");

    printf("oslog_fmt: %s\n", falhas ? "FALHOU" : "APROVADO");
    return falhas != 0;
}
