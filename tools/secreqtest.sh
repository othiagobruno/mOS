#!/bin/bash
# mOS — linguagem de requisitos de assinatura (userland/libsystem/secreq_core.inc) e conferência do CMS
# (userland/libsystem/sectrust_cms.inc) contra o csreq e o codesign do macOS.
# Uso: bash tools/secreqtest.sh [pasta-de-saída]. Imprime "secreq ...: N ok, 0 falha(s)" por caso.
# macOS (Darwin): (1) compila cada requisito da lista com o csreq (-b) e descompila (-t), e confere os mesmos bytes e
# o mesmo texto no mOS; (2) para binários do sistema (assinatura da Apple), um ad hoc e os apps de /Applications com
# Developer ID ou da Mac App Store que existirem, avalia uma lista de requisitos e compara com o `codesign -v -R=`,
# confere o requisito designado com o `codesign -d -r-` e adultera o CodeDirectory e a assinatura do CMS.
# Fora do macOS: só compila o teste.
set -eu
FALHOU=0
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$(mktemp -d)}
mkdir -p "$OUT"
CC=${CC:-cc}
FW=
[ "$(uname -s)" = Darwin ] && FW="-framework CoreFoundation"
"$CC" -O2 -Wall -Wno-unused-function -DMOS_HOST_TEST -I"$ROOT/tools" -I"$ROOT/kernel/include" \
    "$ROOT/tools/secreqtest.c" "$ROOT/kernel/net/x509.c" "$ROOT/kernel/net/pk.c" "$ROOT/kernel/net/crypto.c" \
    $FW -o "$OUT/secreqtest"
"$CC" -O2 -Wall -Wno-unused-function -DMOS_HOST_TEST -I"$ROOT/tools" -I"$ROOT/kernel/include" \
    "$ROOT/tools/secreqtrust.c" "$ROOT/kernel/net/pk.c" "$ROOT/kernel/net/crypto.c" -o "$OUT/secreqtrust"
if [ "$(uname -s)" != Darwin ]; then echo "secreq: sem csreq/codesign no host, só o teste foi compilado"; exit 0; fi

# ---- (1) linguagem
L="$OUT/lang.txt"
cat > "$L" <<'REQ'
anchor apple
anchor apple generic
identifier "com.foo" and anchor apple generic
identifier com.foo.bar
identifier abc9
identifier "9a"
identifier "apple"
identifier = "a"
identifier ""
certificate leaf[subject.OU] = ABCDE12345
certificate leaf[subject.OU] = "A.B"
certificate leaf[subject.CN] = "Apple Development: x (Y)"
certificate leaf[subject.CN] = "*a*"
certificate leaf[subject.FOO] = x
certificate leaf[subject.C] exists
certificate leaf[subject.CN]
certificate 1[field.1.2.840.113635.100.6.2.6] exists
certificate leaf[field.1.2.840.113635.100.6.1.9]
certificate 1[field.1.2] = "x"
certificate leaf[policy.1.2.3] exists
certificate leaf[timestamp.1.2] exists
certificate root[subject.CN] = x
anchor[subject.CN] = x
anchor = H"0102030405060708090a0b0c0d0e0f1011121314"
anchor H"0102030405060708090a0b0c0d0e0f1011121314"
certificate -2 = H"0102030405060708090a0b0c0d0e0f1011121314"
certificate 1 = H"0102030405060708090a0b0c0d0e0f1011121314"
cert leaf = H"0102030405060708090a0b0c0d0e0f1011121314"
certificate leaf H"0102030405060708090a0b0c0d0e0f1011121314"
certificate 2 trusted
certificate leaf trusted
certificate root trusted
certificate 99 trusted
anchor trusted
info[CFBundleVersion] >= "1.2"
info[x] exists
info[x] absent
info[x] < "a"
info[x] > a
info[x] <= a
info[x] = a.b
info[x] = "apple"
info[x] = "and"
info[x] = not
info[x] = "a b"
info[x] = "a\"b"
info[x] = "12"
info[x] = 0x41
info[x] = "é"
info[x] ~ "y"
info[x] = a*
info[x] = *a
info[x] = "a"*
info[x] = *"a b"*
info[x]
info [x] = a
info["a.b"] = c
info["a b"] = c
entitlement["com.apple.x"] exists
entitlement["a b"] = c
entitlement[x] = "a.b"
entitlement[a] = b
cdhash H"0102030405060708090a0b0c0d0e0f1011121314"
cdhash H"0102030405060708090A0B0C0D0E0F1011121314"
!(anchor trusted) or certificate root = H"0102030405060708090a0b0c0d0e0f1011121314"
(anchor apple or anchor apple generic) and identifier x
anchor apple and (identifier a or identifier b)
!(anchor apple and identifier a)
! ! anchor apple
!identifier a
! (identifier a or identifier b)
identifier x and anchor apple or identifier y
anchor apple or anchor apple generic or identifier x
identifier a and identifier b and identifier c
(identifier a or identifier b) or identifier c
identifier a or (identifier b or identifier c)
anchor apple generic and certificate leaf[field.1.2.840.113635.100.6.1.9] exists or anchor apple generic and certificate 1[field.1.2.840.113635.100.6.2.6] exists
platform = 1
platform 3
notarized
legacy
true
false
always
never
identifier "a" /* c */ and anchor apple
identifier "a" # c
designated => anchor apple
designated => anchor apple host => identifier "x"
library => anchor apple guest => identifier a plugin => identifier b designated => identifier c host => identifier d
info[x] = a_b-c
info[x] = 1abc
info[x] = 12
certificate leaf[issuer.CN] = x
certificate leaf[email] = x
certificate leaf[subject.O] contains "x"
cdhash H"0102"
anchor apple; garbage
identifier x and
designated =>
platform = -1
certificate anchor trusted
info[x] = H"0102"
REQ
D="$OUT/lang"
rm -rf "$D"; mkdir -p "$D"
i=0
while IFS= read -r r; do
    if csreq -r="$r" -b "$D/$i.bin" 2>/dev/null; then csreq -r "$D/$i.bin" -t > "$D/$i.txt" 2>/dev/null || rm -f "$D/$i.txt"
    else rm -f "$D/$i.bin"; fi
    i=$((i + 1))
done < "$L"
"$OUT/secreqtest" lang "$L" "$D" || FALHOU=1

# ---- (2) avaliação
E="$OUT/eval.txt"
cat > "$E" <<'REQ'
anchor apple
anchor apple generic
anchor trusted
certificate root trusted
certificate leaf trusted
certificate 1 trusted
certificate leaf[subject.CN] = "macOS Software Signing"
certificate leaf[subject.CN] = "Apple Mac OS Application Signing"
certificate leaf[subject.CN] ~ Signing
certificate leaf[subject.CN] = "*Signing"
certificate leaf[subject.CN] < "z"
certificate leaf[subject.CN] > "z"
certificate leaf[subject.O] = "Apple Inc."
certificate leaf[subject.C] exists
certificate leaf[subject.OU] exists
certificate leaf[subject.OU] absent
certificate 1[subject.CN] = "Apple Code Signing Certification Authority"
certificate root = H"611e5b662c593a08ff58d14ae22452d198df6c60"
certificate 2 = H"611e5b662c593a08ff58d14ae22452d198df6c60"
certificate 3 = H"611e5b662c593a08ff58d14ae22452d198df6c60"
certificate -2 = H"51934565bdadc92b6d3c9eea06a6b9a607b41634"
certificate leaf[field.1.2.840.113635.100.6.1.9] exists
certificate leaf[field.1.2.840.113635.100.6.1.9] absent
certificate leaf[field.1.2.840.113635.100.6.1.13] exists
certificate leaf[field.1.2.840.113635.100.6.1.13] absent
certificate 1[field.1.2.840.113635.100.6.2.6] exists
certificate 1[field.1.2.840.113635.100.6.2.1] exists
certificate leaf[policy.1.2.840.113635.100.5.1] exists
certificate leaf[policy.1.2.3.4] exists
platform = 0
legacy
always
never
! anchor apple
anchor apple generic and ! anchor apple
info[CFBundleIdentifier] exists
info[NaoExiste] absent
info[CFBundleIdentifier] absent
info[CFBundleVersion] >= "1"
info[CFBundleVersion] < "10000"
info[CFBundleShortVersionString] > "2.25"
info[CFBundleShortVersionString] < "2.25"
entitlement["com.apple.security.app-sandbox"] exists
entitlement["com.apple.security.app-sandbox"] = "1"
entitlement["com.apple.security.app-sandbox"] absent
entitlement["x.y"] absent
REQ
avalia() {   # binário bundle-ou-traço
    local bin=$1 bun=$2 alvo=$1 esp="$OUT/esp.$$" lista="$OUT/lista.$$"
    [ "$bun" != - ] && alvo=$bun
    cp "$E" "$lista"
    local id; id=$(codesign -dvvv "$alvo" 2>&1 | sed -n 's/^Identifier=//p')
    local pl; pl=$(codesign -dvvv "$alvo" 2>&1 | sed -n 's/^Platform identifier=//p')
    local cd; cd=$(codesign -dvvv --arch x86_64 "$alvo" 2>&1 | sed -n 's/^CDHash=//p')
    local ou; ou=$(codesign -dvvv "$alvo" 2>&1 | sed -n 's/^TeamIdentifier=//p')
    { echo "identifier \"$id\""; echo "identifier \"$id.x\""; echo "cdhash H\"$cd\""; [ -n "$pl" ] && echo "platform = $pl"
      [ -n "$ou" ] && [ "$ou" != "not set" ] && echo "certificate leaf[subject.OU] = \"$ou\""; } >> "$lista"
    : > "$esp"
    while IFS= read -r r; do
        if codesign -v --arch x86_64 -R="$r" "$alvo" >/dev/null 2>&1; then echo SIM; else echo NAO; fi >> "$esp"
    done < "$lista"
    local dr; dr=$(codesign -d -r- --arch x86_64 "$alvo" 2>/dev/null | grep 'designated =>' | head -1)
    "$OUT/secreqtest" eval "$bin" "$bun" "$lista" "$esp" "${dr:--}" || FALHOU=1
    rm -f "$esp" "$lista"
    # SecTrust da cadeia (sectrust.c) contra o `security verify-cert -p basic`
    if codesign -dvvv "$alvo" 2>&1 | grep -q '^Authority='; then
        local d="$OUT/cadeia"; rm -rf "$d"; mkdir -p "$d"
        "$OUT/secreqtrust" "$bin" "$d" || FALHOU=1
        local a=() f; for f in $(ls "$d" | sort -n); do a+=(-c "$d/$f"); done
        local w=0; security verify-cert "${a[@]}" -p basic -L -q >/dev/null 2>&1 || w=1
        "$OUT/secreqtrust" "$bin" "$d" "$w" || FALHOU=1
    fi
}
printf 'int main(void){return 0;}\n' > "$OUT/a.c"
clang -arch x86_64 -o "$OUT/adhoc" "$OUT/a.c"
codesign -f -s - -i mos.teste.adhoc "$OUT/adhoc" 2>/dev/null
for b in /bin/ls /usr/bin/true /usr/bin/xattr "$OUT/adhoc"; do [ -f "$b" ] && avalia "$b" -; done
for app in /Applications/*.app; do
    [ -d "$app" ] || continue
    ex=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleExecutable' "$app/Contents/Info.plist" 2>/dev/null) || continue
    [ -f "$app/Contents/MacOS/$ex" ] || continue
    codesign -dvvv "$app" 2>&1 | grep -q '^Authority=Apple Root CA' || continue
    lipo -archs "$app/Contents/MacOS/$ex" 2>/dev/null | grep -q x86_64 || continue
    avalia "$app/Contents/MacOS/$ex" "$app"
    n=$((${n:-0} + 1)); [ "$n" -ge 4 ] && break
done
exit $FALHOU
