#!/bin/bash
# Linux: o mesmo que tools/build-frameworks-objc.ps1. Cada userland/frameworks/<Nome> (*.m, *.c) vira
# /System/Library/Frameworks/<Nome>.framework/Versions/A/<Nome> (ou o caminho do arquivo install-path)
# dentro de <destino>, a mesma árvore que o machocheck --disco e o machotest leem.
# Overlays *.swift (CoreData, CryptoKit) usam o swift-frontend 6.4.2 (SWIFTC ou .tools/swift-6.4.2) e o
# runtime de tools/build-libswift-real.sh (Swift.swiftmodule, overlays e objc/tmp/resdir); sem eles o
# framework sai só com a parte ObjC/C, e o aviso diz isso.
#   tools/build-frameworks-objc.sh [destino] [Nome,...]     destino padrão: build/swift/objc/dylib
# MOS_ARCH=arm64: a fatia arm64 (processo arm64 do tradutor, docs/runtime-arm64-plano.md) em build/swift/objc-arm64/dylib,
# com o runtime Swift arm64 de build/swift/objc-arm64; o tools/build.sh junta as duas árvores com o lipo-mos.py --arvore.
set -uo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
ARCH=${MOS_ARCH:-x86_64}
case "$ARCH" in
    x86_64) ZT=x86_64-macos; SWT=x86_64-apple-macos26; OBJC="${MOS_SWIFT_BUILD:-$ROOT/build/swift}/objc" ;;
    arm64) ZT=aarch64-macos; SWT=arm64-apple-macos26; OBJC="${MOS_SWIFT_BUILD:-$ROOT/build/swift}/objc-arm64" ;;
    *) echo "MOS_ARCH=$ARCH: use x86_64 ou arm64" >&2; exit 1 ;;
esac
DST=${1:-$OBJC/dylib}
ONLY=${2:-}
ZIG=${MOS_ZIG:-$(command -v zig || true)}
if [ -z "$ZIG" ] || [ ! -x "$ZIG" ]; then echo "build-frameworks-objc: falta zig (MOS_ZIG ou PATH)" >&2; exit 1; fi
TARGET=${MOS_ZIG_TARGET:-$ZT}
FE=${SWIFTC:-$ROOT/.tools/swift-6.4.2/usr/bin/swift-frontend}
RES="$OBJC/tmp/resdir"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
fails=0
. "$ROOT/tools/zig-link.sh"   # zig_link: no macOS, refaz com o clang do Xcode quando o linker do zig cai
# runtime Swift real em dois níveis para o código Swift de um framework: libswiftCore, libswift_Concurrency e o
# libswift<X>.dylib de cada módulo X que o overlay importa (Foundation, Dispatch, Observation...). Em busca plana os
# swift_* iam para os do libSystem (openbot_swift.c: swift_task_switch não retoma a tarefa e o await salta para lixo)
swift_rt() {
    local d="$OBJC/dylib/usr/lib/swift" m f
    for m in Core _Concurrency $(sed -n -E 's/^(@_exported )?import ([A-Za-z_]+).*/\2/p' "$1"*.swift 2>/dev/null | sort -u); do
        f="$d/libswift$m.dylib"
        [ -f "$f" ] && ! grep -a -q 'STUB mOS libswift' "$f" && echo "$f"
    done
    return 0
}
for fw in "$ROOT"/userland/frameworks/*/; do
    name=$(basename "$fw")
    # no Linux o libcompression entra no libSystem.mos (tools/build.sh, com os -I do lz4/lzfse/xz)
    [ "$name" = libcompression ] && continue
    # o JavaScriptCore compila com o motor kernel/web/js_*.c (tools/build.sh, "==> JavaScriptCore.framework")
    [ "$name" = JavaScriptCore ] && continue
    if [ -n "$ONLY" ] && ! printf ',%s,' "$ONLY" | grep -q ",$name,"; then continue; fi
    # so-por-nome: o framework só sai quando é pedido pelo nome (2º argumento), depois do Foundation Swift do mesmo
    # build. Na passada geral ele seria compilado contra o SDK e o Foundation.swiftmodule de um build anterior
    # (DeveloperToolsSupport: Bundle ainda não existia lá)
    if [ -z "$ONLY" ] && [ -f "$fw/so-por-nome" ]; then continue; fi
    objs=()
    swobjs=()
    bad=0
    # swift-overlay-path: o overlay Swift vai numa dylib à parte (ex.: /usr/lib/swift/libswiftNaturalLanguage.dylib,
    # como no macOS), não dentro do framework
    swdylib=
    [ -f "$fw/swift-overlay-path" ] && swdylib=$(grep -m1 '^/' "$fw/swift-overlay-path" | tr -d '\r')
    for f in "$fw"*.m "$fw"*.c; do
        [ -f "$f" ] || continue
        base=$(basename "$f")
        o="$TMP/${name}_${base%.*}.o"
        lang=()
        [ "${f##*.}" = m ] && lang=(-x objective-c)
        if ! "$ZIG" cc -target "$TARGET" -O2 -c "${lang[@]}" -I"$ROOT/userland/sdk/include" -Wno-objc-root-class "$f" -o "$o" 2>"$o.err"; then
            grep -m8 error "$o.err" | sed 's/^/  /' >&2
            bad=1
        else
            objs+=("$o")
        fi
    done
    # swift-needs: módulos Swift que o overlay importa e que saem de outro passo do build (ex.: o Foundation de
    # build-swift-foundation-objc.sh, que roda depois deste). Sem eles o framework sai só com a parte ObjC/C;
    # tools/build.sh chama este script de novo, só com esses frameworks, depois do Foundation.
    missing=
    if [ -f "$fw/swift-needs" ]; then
        for m in $(grep -v '^#' "$fw/swift-needs" | tr -d '\r'); do
            [ -e "$OBJC/overlays/$m.swiftmodule" ] || missing="$missing $m"
        done
    fi
    # swiftui-needs: o overlay importa o SwiftUI, que no mOS é o OpenSwiftUI compilado com o ABI "SwiftUI"
    # (tools/build-swiftui-objc.py). Compila com as opções do próprio OpenSwiftUI.rsp (filtradas como no
    # tools/test-swiftui.sh), e liga ao SwiftUI.framework. O fonte importa OpenSwiftUI (ABI name "SwiftUI"): com
    # -module-alias SwiftUI=OpenSwiftUI o mangling dos tipos do módulo OpenSwiftUI sairia 11OpenSwiftUI. Sai na passada que o
    # tools/build.sh faz depois do SwiftUI
    suirsp=
    if [ -f "$fw/swiftui-needs" ]; then
        rsp="$OBJC/swiftui/OpenSwiftUI/OpenSwiftUI.rsp"
        suibin="$OBJC/dylib/System/Library/Frameworks/SwiftUI.framework/Versions/A/SwiftUI"
        if [ -f "$rsp" ] && [ -f "$OBJC/swiftui/OpenSwiftUI/OpenSwiftUI.swiftmodule" ] && [ -f "$suibin" ]; then
            suirsp="$TMP/$name-swiftui.rsp"
            python3 - "$rsp" "$suirsp" <<'PY'
import sys
src, dst = sys.argv[1:3]
drop_arg = {'-emit-module-path', '-o', '-module-name', '-module-abi-name', '-package-name', '-module-cache-path'}
drop = {'-c', '-parse-as-library', '-enable-library-evolution', '-experimental-spi-only-imports', '-typecheck'}
out, skip = [], False
for line in open(src).read().split('\n'):
    x = line.strip()
    if skip:
        skip = False
        continue
    if not x or x in drop or x.strip('"').endswith('.swift'):
        continue
    if x in drop_arg:
        skip = True
        continue
    out.append(x)
open(dst, 'w').write('\n'.join(out) + '\n')
PY
        else
            missing="$missing SwiftUI"
        fi
    fi
    if ls "$fw"*.swift >/dev/null 2>&1 && [ -n "$missing" ]; then
        echo "$name: aviso: overlay Swift adiado (falta o módulo$missing); só a parte ObjC/C por enquanto" >&2
        # só Swift (ex.: CryptoKit): nada a ligar agora; sai inteiro na segunda passada
        [ ${#objs[@]} -eq 0 ] && [ "$bad" = 0 ] && continue
    elif ls "$fw"*.swift >/dev/null 2>&1; then
        if [ -x "$FE" ] && [ -d "$OBJC/Swift.swiftmodule" ] && [ -d "$RES" ] && [ "$bad" = 0 ]; then
            so="$TMP/${name}_swift.o"
            # iface/X.swift: só a interface de um módulo X que o overlay importa e que não existe aqui (ex.: o View do
            # SwiftUI para o ExtensionKit); vira um .swiftmodule temporário e não é ligado
            inc=(-I "$fw/include")
            for d in "$ROOT"/userland/frameworks/*/include; do [ "$d" = "$fw/include" ] || inc+=(-I "$d"); done
            if ls "$fw"iface/*.swift >/dev/null 2>&1; then
                mkdir -p "$TMP/iface-$name"
                for i in "$fw"iface/*.swift; do
                    "$FE" -frontend -emit-module -target $SWT -resource-dir "$RES" -parse-as-library -O \
                        -module-name "$(basename "$i" .swift)" -enable-library-evolution -I "$OBJC" -I "$OBJC/overlays" \
                        -I "$ROOT/.tools/swift-src/stdlib/public/SwiftShims/swift/shims" -module-cache-path "$OBJC/modcache" -o "$TMP/iface-$name/$(basename "$i" .swift).swiftmodule" "$i" 2>>"$so.err"
                done
                inc+=(-I "$TMP/iface-$name")
            fi
            # swift-flags: opções a mais do frontend para este framework, uma por linha (ex.: -Xcc e -D__CLANG_TGMATH_H
            # para quem importa o simd pelo RealityFoundation)
            xf=()
            [ -f "$fw/swift-flags" ] && mapfile -t xf < <(grep -v '^#' "$fw/swift-flags" | tr -d '\r' | grep -v '^$')
            if [ -n "$suirsp" ]; then
                "$FE" -frontend @"$suirsp" -c -parse-as-library -enable-library-evolution -module-name "$name" \
                    -import-underlying-module -I "$fw/include" -I "$OBJC/swiftui/OpenSwiftUI" "${xf[@]}" \
                    -module-cache-path "$OBJC/swiftui/modcache-fw" \
                    -emit-module-path "$TMP/$name.swiftmodule" -o "$so" "$fw"*.swift 2>"$so.err"
            else
                "$FE" -frontend -c -target $SWT -resource-dir "$RES" -module-name "$name" -parse-as-library -O \
                    -enable-library-evolution -import-underlying-module "${inc[@]}" -I "$OBJC" -I "$OBJC/overlays" \
                    -I "$ROOT/.tools/swift-src/stdlib/public/SwiftShims/swift/shims" -module-cache-path "$OBJC/modcache" \
                    -Xcc "-isystem$OBJC/sdk/include" -Xcc -Wno-nullability-completeness -Xcc -DMOS_SWIFT_OBJC=1 "${xf[@]}" \
                    -emit-module-path "$TMP/$name.swiftmodule" -o "$so" "$fw"*.swift 2>"$so.err"
            fi
            if [ $? -eq 0 ]; then
                if [ -n "$swdylib" ]; then swobjs+=("$so"); else objs+=("$so"); fi
                # o módulo fica visível para os frameworks seguintes (o ExtensionKit importa o ExtensionFoundation)
                cp -f "$TMP/$name.swiftmodule" "$OBJC/overlays/$name.swiftmodule" 2>/dev/null || true
            else
                grep -m8 -E ':[0-9]+:[0-9]+: error: |<unknown>:0: error: ' "$so.err" | sed 's/^/  /' >&2
                bad=1
            fi
        else
            echo "$name: aviso: overlay Swift não compilado (falta swift-frontend ou o runtime real); só a parte ObjC/C" >&2
        fi
    fi
    # overlay-only: a pasta é só o overlay Swift (ex.: AppKit, servido pelo libSystem.mos); os .c/.m vão para a dylib do
    # overlay, e o framework não é ligado (um AppKit.framework aqui sombrearia o do libSystem, kernel/compat/macho.c)
    only=0
    if [ -f "$fw/overlay-only" ] && [ -n "$swdylib" ]; then
        only=1
        [ ${#objs[@]} -gt 0 ] && swobjs+=("${objs[@]}")
        objs=()
        if ls "$fw"*.swift >/dev/null 2>&1 && [ -n "$missing" ]; then echo "$name: overlay adiado" >&2; continue; fi
        if [ "$bad" = 1 ] || [ ${#swobjs[@]} -eq 0 ]; then echo "$name: FALHOU" >&2; fails=$((fails + 1)); continue; fi
    fi
    if [ "$only" = 0 ]; then
    if [ "$bad" = 1 ] || [ ${#objs[@]} -eq 0 ]; then echo "$name: FALHOU" >&2; fails=$((fails + 1)); continue; fi
    case "$name" in
        lib*) install="/usr/lib/$name.dylib" ;;
        *) install="/System/Library/Frameworks/$name.framework/Versions/A/$name" ;;
    esac
    alias=()
    if [ -f "$fw/install-path" ]; then
        mapfile -t ip < <(grep '^/' "$fw/install-path" | tr -d '\r')
        install=${ip[0]}
        alias=("${ip[@]:1}")
    fi
    out="$DST$install"
    mkdir -p "$(dirname "$out")"
    swrt=()
    [ -f "$TMP/${name}_swift.o" ] && [ -z "$swdylib" ] && mapfile -t swrt < <(swift_rt "$fw")
    # o zig não aceita o binário do framework sem extensão: liga o SwiftUI por um link .dylib
    if [ -n "$suirsp" ]; then ln -sf "$suibin" "$TMP/SwiftUI.dylib"; swrt+=("$TMP/SwiftUI.dylib"); fi
    # o SwiftUI reexporta frameworks (CoreTransferable): o zig procura cada um como lib<Nome>.dylib nas pastas do link
    if [ -n "$suirsp" ]; then
        python3 -c '
import struct, sys
d = open(sys.argv[1], "rb").read(); n = struct.unpack_from("<I", d, 16)[0]; o = 32
for _ in range(n):
    c, z = struct.unpack_from("<II", d, o)
    if c == 0x8000001F:
        p = d[o + struct.unpack_from("<I", d, o + 8)[0]:o + z].split(b"\0")[0].decode()
        if ".framework/" in p: print(p)
    o += z' "$suibin" | while IFS= read -r rx; do
            [ -f "$DST$rx" ] && ln -sf "$DST$rx" "$TMP/lib$(basename "$rx").dylib"
        done
    fi
    if ! zig_link "$ZIG" cc -target "$TARGET" -shared -o "$out" "-Wl,-install_name,$install" -Wl,-undefined,dynamic_lookup "${objs[@]}" \
            "${swrt[@]}" 2>"$TMP/$name.link"; then
        head -8 "$TMP/$name.link" | sed 's/^/  /' >&2
        echo "$name: link FALHOU" >&2
        fails=$((fails + 1))
        continue
    fi
    fi
    if [ ${#swobjs[@]} -gt 0 ]; then
        mkdir -p "$(dirname "$DST$swdylib")"
        # o runtime Swift real em dois níveis, quando existe (swift_rt acima)
        swcore=()
        mapfile -t swcore < <(swift_rt "$fw" | grep -v -x -F "$DST$swdylib")   # import AppKit no overlay: não a própria saída
        if ! zig_link "$ZIG" cc -target "$TARGET" -shared -o "$DST$swdylib" "-Wl,-install_name,$swdylib" -Wl,-undefined,dynamic_lookup \
                "${swobjs[@]}" "${swcore[@]}" 2>"$TMP/$name.swlink"; then
            head -8 "$TMP/$name.swlink" | sed 's/^/  /' >&2
            echo "$name: link do overlay Swift FALHOU" >&2
            fails=$((fails + 1))
        else
            echo "$name: overlay Swift -> $swdylib"
        fi
    fi
    [ "$only" = 1 ] && continue
    for a in "${alias[@]}"; do
        mkdir -p "$(dirname "$DST$a")"
        cp -f "$out" "$DST$a"
    done
    echo "$name: ok ($(( $(stat -c %s "$out") / 1024 )) KB) -> $install"
done
exit $fails
