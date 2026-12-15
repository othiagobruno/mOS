#!/bin/bash
# mOS — swift-frontend para o Linux: o mesmo binário com -Xcc -nostdlibinc no fim de cada -frontend.
#   tools/swift-fe-linux.sh <swift-frontend real> <pasta>     imprime o caminho do wrapper (<pasta>/usr/bin/swift-frontend)
# O alvo do build Swift é sempre Mach-O da Apple (x86_64/arm64-apple-macos) com o SDK do mOS. No macOS não há
# /usr/include, então o "#include_next <tgmath.h>" do resource-dir do clang não acha nada e usa o dele; no Linux ele
# achava o /usr/include/tgmath.h da glibc e o módulo Darwin não compilava ("bits/libc-header-start.h" not found).
# -nostdlibinc tira /usr/include e /usr/local/include do clang importer, mantendo o resource-dir.
# Os scripts acham ../lib/swift e o llvm-nm ao lado do frontend: a pasta espelha o usr/ do toolchain por links.
set -euo pipefail
real=${1:?uso: tools/swift-fe-linux.sh <swift-frontend> <pasta>}
dir=${2:?uso: tools/swift-fe-linux.sh <swift-frontend> <pasta>}
real=$(readlink -f "$real")
usr=$(dirname "$(dirname "$real")")
mkdir -p "$dir/usr/bin"
for e in "$usr"/*; do
    [ "$(basename "$e")" = bin ] && continue
    ln -sfn "$e" "$dir/usr/$(basename "$e")"
done
for b in "$usr"/bin/*; do
    [ "$(basename "$b")" = swift-frontend ] && continue
    ln -sfn "$b" "$dir/usr/bin/$(basename "$b")"
done
w=$dir/usr/bin/swift-frontend
cat > "$w.novo" <<EOF
#!/bin/bash
# gerado por tools/swift-fe-linux.sh
if [ "\${1:-}" = -frontend ]; then exec "$real" "\$@" -Xcc -nostdlibinc; fi
exec "$real" "\$@"
EOF
chmod +x "$w.novo"
mv "$w.novo" "$w"
echo "$w"
