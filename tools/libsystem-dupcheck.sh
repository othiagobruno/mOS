#!/bin/bash
# Antes de commitar um .c novo do libSystem: compila cada arquivo dado (x86_64, flags do libSystem) e lista cada
# símbolo global que ele define e que aparece também em outro .c/.inc de userland/libsystem. Alerta que é só
# comentário ou declaração extern pode ser ignorado; definição dupla quebra o link do libSystem.mos.
# uso: tools/libsystem-dupcheck.sh userland/libsystem/x.c [...]
set -u
R=$(cd "$(dirname "$0")/.." && pwd); L=$R/userland/libsystem
Z=${MOS_ZIG:-$(command -v zig || ls "$R"/build/zig-mac/zig 2>/dev/null)}
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
rc=0
for f in "$@"; do
    b=$(basename "$f" .c)
    if ! "$Z" cc -target x86_64-freestanding-none -O0 -g0 -ffreestanding -fno-stack-protector -fno-builtin -nostdlib \
        -fpie -mno-red-zone -w -I"$L/kshim" -I"$L/fsinc" -I"$R/kernel/include" -c "$f" -o "$T/$b.o" 2> "$T/$b.err"; then
        echo "não compila: $f"; head -5 "$T/$b.err"; rc=1; continue
    fi
    nm -g --defined-only "$T/$b.o" | awk '{print $NF}' | sed 's/^_//' | sort -u | while read -r s; do
        g=$(grep -lw -- "$s" "$L"/*.c "$L"/*.inc 2>/dev/null | grep -v "/$b\.c$" | tr '\n' ' ')
        [ -n "$g" ] && echo "$b: $s também em: $g"
    done
done
exit $rc
