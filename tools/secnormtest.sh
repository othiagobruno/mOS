#!/bin/bash
# mOS — nome normalizado do certificado (sc_name_normalize, seccert.c/seccert_spi.c) contra o Security.framework.
# Uso: bash tools/secnormtest.sh [pasta-de-saída]. Imprime "secnorm: N ok, 0 falha(s)".
# macOS (Darwin): gera certificados com PrintableString em minúsculas, espaços nas pontas e repetidos, UTF8String,
# IA5String e RDN de vários valores, junta as raízes do sistema (SystemRootCertificates.keychain) e compara, para cada
# um, SecCertificateCopyNormalizedIssuerSequence/SubjectSequence, Copy/GetNormalized*Content e
# SecCertificateCopyIssuerSHA1/SHA256Digest com o do mOS. Fora do macOS: só compila.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$(mktemp -d)}
mkdir -p "$OUT"
CC=${CC:-cc}
"$CC" -O2 -Wall -Wno-unused-function -DMOS_HOST_TEST -I"$ROOT/tools" -I"$ROOT/kernel/include" \
    "$ROOT/tools/secnormtest.c" "$ROOT/kernel/net/x509.c" "$ROOT/kernel/net/pk.c" "$ROOT/kernel/net/crypto.c" \
    -o "$OUT/secnormtest"
if [ "$(uname -s)" != Darwin ]; then echo "secnorm: sem Security.framework no host, só o teste foi compilado"; exit 0; fi
cat > "$OUT/oraculo.c" <<'C'
#include <Security/Security.h>
#include <dlfcn.h>
#include <stdio.h>
static void px(const char *t, CFDataRef d) {
    printf("%s ", t);
    if (!d) { printf("NULL\n"); return; }
    const UInt8 *p = CFDataGetBytePtr(d);
    for (CFIndex i = 0; i < CFDataGetLength(d); i++) printf("%02x", p[i]);
    printf("\n");
}
typedef CFDataRef (*f1)(SecCertificateRef);
typedef CFDataRef (*f2)(SecCertificateRef, CFErrorRef *);
int main(int c, char **v) {
    (void)c;
    FILE *f = fopen(v[1], "rb");
    static UInt8 b[1 << 20];
    size_t n = fread(b, 1, sizeof b, f);
    CFDataRef d = CFDataCreate(0, b, (CFIndex)n);
    SecCertificateRef ce = SecCertificateCreateWithData(0, d);
    if (!ce) { printf("ruim\n"); return 1; }
    px("nis", SecCertificateCopyNormalizedIssuerSequence(ce));
    px("gnic", ((f1)dlsym(RTLD_DEFAULT, "SecCertificateGetNormalizedIssuerContent"))(ce));
    px("nss", SecCertificateCopyNormalizedSubjectSequence(ce));
    px("gnsc", ((f1)dlsym(RTLD_DEFAULT, "SecCertificateGetNormalizedSubjectContent"))(ce));
    px("is1", ((f1)dlsym(RTLD_DEFAULT, "SecCertificateCopyIssuerSHA1Digest"))(ce));
    px("is256", ((f1)dlsym(RTLD_DEFAULT, "SecCertificateCopyIssuerSHA256Digest"))(ce));
    /* CopyNormalized*Content (API pública) tem de dar o mesmo que a sequência */
    CFDataRef a = SecCertificateCopyNormalizedIssuerContent(ce, 0), s = SecCertificateCopyNormalizedIssuerSequence(ce);
    CFDataRef a2 = SecCertificateCopyNormalizedSubjectContent(ce, 0), s2 = SecCertificateCopyNormalizedSubjectSequence(ce);
    if (!a || !s || !CFEqual(a, s) || !a2 || !s2 || !CFEqual(a2, s2)) printf("conteudo-difere\n");
    return 0;
}
C
clang -Wno-deprecated-declarations -o "$OUT/oraculo" "$OUT/oraculo.c" -framework Security -framework CoreFoundation
C="$OUT/certs"
rm -rf "$C"; mkdir -p "$C"
cat > "$C/a.cnf" <<'CNF'
[req]
distinguished_name=dn
string_mask=nombstr
prompt=no
[dn]
C=br
O=  Minha   Empresa
OU=ab cd
CN=teste.exemplo.com
CNF
openssl req -x509 -newkey rsa:1024 -nodes -keyout "$C/k.pem" -out "$C/p1.pem" -days 2 -config "$C/a.cnf" 2>/dev/null
openssl req -x509 -newkey rsa:1024 -nodes -keyout "$C/k.pem" -out "$C/p2.pem" -days 2 -config "$C/a.cnf" \
    -subj "/C=br/O=\ \ Minha\ \ \ x\ \ /CN=a/serialNumber=  12 ab/DC=Ex  aMple" 2>/dev/null
openssl req -x509 -newkey rsa:1024 -nodes -keyout "$C/k.pem" -out "$C/p3.pem" -days 2 -utf8 \
    -subj "/C=br/ST=São  Paulo/O=  Minha   Empresa  /CN=Teste.Exemplo.COM/emailAddress=Fulano@Exemplo.COM" 2>/dev/null
openssl req -x509 -newkey rsa:1024 -nodes -keyout "$C/k.pem" -out "$C/p4.pem" -days 2 -config "$C/a.cnf" \
    -multivalue-rdn -subj "/CN=um dois+O=tres   quatro/C=pt" 2>/dev/null
security find-certificate -a -p /System/Library/Keychains/SystemRootCertificates.keychain > "$C/raizes.pem" 2>/dev/null || true
awk -v d="$C" '/BEGIN CERT/{n++; f=sprintf("%s/r%03d.pem", d, n)} f{print > f} /END CERT/{close(f); f=""}' "$C/raizes.pem"
ok=0; falhas=0
for p in "$C"/p*.pem "$C"/r*.pem; do
    [ -f "$p" ] || continue
    der="${p%.pem}.der"
    openssl x509 -in "$p" -outform DER -out "$der" 2>/dev/null || continue
    esp=$("$OUT/oraculo" "$der" | sort)
    meu=$("$OUT/secnormtest" "$der" | sort)
    if [ "$esp" = "$meu" ]; then ok=$((ok + 1)); else
        falhas=$((falhas + 1))
        echo "FALHA: $(openssl x509 -in "$der" -inform DER -noout -subject 2>/dev/null)"
        diff <(echo "$esp") <(echo "$meu") | head -6
    fi
done
echo "secnorm ($((ok + falhas)) certificados): $ok ok, $falhas falha(s)"
[ "$falhas" = 0 ]
