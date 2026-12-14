#!/bin/bash
# mOS — leitor de assinatura de código (userland/libsystem/seccode_core.inc) contra o codesign do macOS.
# Uso: bash tools/seccodetest.sh [pasta-de-saída]. Imprime uma linha "seccode <binário>: N ok, 0 falha(s)" por caso.
# Roda antes o tools/secrestest.sh (recursos selados).
# macOS (Darwin): assina um binário universal ad hoc com entitlements e confere o cdhash, o identificador, as páginas,
# os slots internos e um byte adulterado; depois lê binários do sistema (assinatura CMS da Apple, várias fatias) e
# confere o cdhash da fatia x86_64 e o número de certificados que o codesign mostra. Fora do macOS: só o parser contra
# entradas ruins (sem codesign para comparar).
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$(mktemp -d)}
mkdir -p "$OUT"
CC=${CC:-gcc}
"$CC" -O2 -Wall -Wno-unused-function -DMOS_HOST_TEST -I"$ROOT/tools" -I"$ROOT/kernel/include" \
    "$ROOT/tools/seccodetest.c" "$ROOT/kernel/net/crypto.c" -o "$OUT/seccodetest"
# os recursos selados do bundle (CodeResources) contra o SecStaticCodeCheckValidity do macOS
bash "$ROOT/tools/secrestest.sh" "$OUT/secres"
if [ "$(uname -s)" != Darwin ]; then
    printf '\xcf\xfa\xed\xfe' > "$OUT/vazio"; head -c 60 /dev/zero >> "$OUT/vazio"
    "$OUT/seccodetest" "$OUT/vazio" - - - 2>/dev/null | tail -1 || true
    echo "seccode: sem codesign no host, só o parser foi compilado"
    exit 0
fi
cdhash() { codesign -dvvv --arch x86_64 "$1" 2>&1 | sed -n 's/^CDHash=//p'; }
printf 'int main(void){return 0;}\n' > "$OUT/a.c"
clang -arch x86_64 -arch arm64 -o "$OUT/a" "$OUT/a.c"
cat > "$OUT/e.plist" <<'PL'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>com.apple.security.app-sandbox</key><true/></dict></plist>
PL
codesign -f -s - -i mos.teste.adhoc --entitlements "$OUT/e.plist" "$OUT/a" 2>/dev/null
"$OUT/seccodetest" "$OUT/a" "$(cdhash "$OUT/a")" mos.teste.adhoc 0 adulterado
# um Mach-O só de x86_64, assinado sem entitlements e com página de 4 KiB
clang -arch x86_64 -o "$OUT/b" "$OUT/a.c"
codesign -f -s - -i mos.teste.x86 --pagesize 4096 "$OUT/b" 2>/dev/null
"$OUT/seccodetest" "$OUT/b" "$(cdhash "$OUT/b")" mos.teste.x86 0 adulterado
for b in /bin/ls /usr/bin/true /usr/bin/xattr; do
    [ -f "$b" ] || continue
    id=$(codesign -dvvv "$b" 2>&1 | sed -n 's/^Identifier=//p')
    na=$(codesign -dvvv "$b" 2>&1 | grep -c '^Authority=' || true)
    "$OUT/seccodetest" "$b" "$(cdhash "$b")" "$id" "$na"
done
