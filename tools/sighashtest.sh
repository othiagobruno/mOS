#!/bin/bash
# mOS — SecCertificateGetSignatureHashAlgorithm (sc_sig_hash_alg de seccert_core.inc) contra certificados que o
# openssl assina com cada hash. Uso: bash tools/sighashtest.sh [pasta-de-saída]. Imprime "sighash: N/N ok".
# Depois roda o tools/secnormtest.sh (nome normalizado).
# Linux e macOS (Darwin): o cc do host e o openssl do sistema; o teste só lê DER, não depende de arquitetura.
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$(mktemp -d)}
mkdir -p "$OUT"
CC=${CC:-cc}
OSSL=${OPENSSL:-openssl}
command -v "$OSSL" >/dev/null || { echo "sighash: sem openssl, pulado"; exit 0; }
"$CC" -O1 -w -DMOS_HOST_TEST -I"$ROOT/tools" -I"$ROOT/kernel/include" "$ROOT/tools/sighashtest.c" "$ROOT/kernel/net/crypto.c" \
    -o "$OUT/sighashtest" 2>"$OUT/cc.err" || { cat "$OUT/cc.err"; exit 1; }
ok=0; tot=0
caso() {   # NOME ESPERADO ARGS-DE-CHAVE... -- ARGS-DE-ASSINATURA...
    local nome=$1 esp=$2; shift 2
    local kargs=() sargs=()
    while [ $# -gt 0 ] && [ "$1" != -- ]; do kargs+=("$1"); shift; done
    [ $# -gt 0 ] && shift
    sargs=("$@")
    tot=$((tot + 1))
    if ! "$OSSL" genpkey "${kargs[@]}" -out "$OUT/$nome.key" 2>/dev/null ||
       ! "$OSSL" req -new -x509 -key "$OUT/$nome.key" -subj "/CN=$nome" -days 2 "${sargs[@]}" -outform DER \
            -out "$OUT/$nome.der" 2>"$OUT/$nome.err"; then
        echo "  $nome: o openssl não gerou (pulado)"; tot=$((tot - 1)); return
    fi
    local r
    r=$("$OUT/sighashtest" "$OUT/$nome.der")
    if [ "$r" = "$esp" ]; then ok=$((ok + 1)); else echo "  FALHA $nome: $r (esperado $esp)"; fi
}
RSA=(-algorithm RSA -pkeyopt rsa_keygen_bits:2048)
caso rsa-sha1 4 "${RSA[@]}" -- -sha1
caso rsa-sha224 5 "${RSA[@]}" -- -sha224
caso rsa-sha256 6 "${RSA[@]}" -- -sha256
caso rsa-sha384 7 "${RSA[@]}" -- -sha384
caso rsa-sha512 8 "${RSA[@]}" -- -sha512
caso rsa-md5 3 "${RSA[@]}" -- -md5
caso pss-sha256 6 "${RSA[@]}" -- -sha256 -sigopt rsa_padding_mode:pss -sigopt rsa_pss_saltlen:32
caso pss-sha512 8 "${RSA[@]}" -- -sha512 -sigopt rsa_padding_mode:pss -sigopt rsa_pss_saltlen:64
caso ec-sha1 4 -algorithm EC -pkeyopt ec_paramgen_curve:P-256 -- -sha1
caso ec-sha256 6 -algorithm EC -pkeyopt ec_paramgen_curve:P-256 -- -sha256
caso ec-sha384 7 -algorithm EC -pkeyopt ec_paramgen_curve:P-384 -- -sha384
caso ec-sha512 8 -algorithm EC -pkeyopt ec_paramgen_curve:P-521 -- -sha512
caso ed25519 0 -algorithm ED25519 --
# DER que não é certificado
printf '\x30\x03\x02\x01\x00' > "$OUT/lixo.der"
tot=$((tot + 1)); [ "$("$OUT/sighashtest" "$OUT/lixo.der")" = 0 ] && ok=$((ok + 1)) || echo "  FALHA lixo"
echo "sighash: $ok/$tot ok"
[ "$ok" = "$tot" ] || exit 1
# o nome normalizado do certificado contra o Security.framework (só compila fora do macOS)
bash "$ROOT/tools/secnormtest.sh" "$OUT/secnorm"
