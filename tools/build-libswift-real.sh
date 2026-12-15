#!/bin/bash
# Compila o runtime Swift real (Mach-O x86_64) para build/swift/objc/dylib/usr/lib/swift.
# MOS_ARCH=arm64: a fatia arm64 (processo arm64 do tradutor, docs/runtime-arm64-plano.md) em
# build/swift/objc-arm64/dylib/usr/lib/swift, com módulos, modcache, overlays e sdk/include próprios (um .pcm do x86
# no mesmo cache dá "module defined in both"). O tools/build.sh junta as duas árvores com o lipo-mos.py --arvore.
# Não é o stub de tools/gen-libswift-stubs.c. tools/build.sh e o CI chamam este arquivo.
#
# Precisa de:
#   zig 0.17.1 ELF (MOS_ZIG ou .tools/zig-*/zig)
#   swift-frontend 6.4.2 (SWIFTC, ou .tools/swift-6.4.2/usr/bin/swift-frontend)
#   fonte swift-6.4.2-RELEASE (SWIFT_SRC ou .tools/swift-src)
# MOS_SWIFT_BUILD=DIR: a árvore vai para DIR/objc (ou DIR/objc-arm64) em vez de build/swift, como no
# build-frameworks-objc.sh; uma sessão pode refazer as overlays sem mexer no build/swift das outras.
# Se o dylib real e os módulos pequenos (lista "pequenos" abaixo) já existem, para. MOS_SWIFT_REBUILD=1 refaz.
# Sem toolchain: avisa e sai 0 (o stage completa com stub). Com toolchain e erro de compilação: sai 1, e o trap ERR
# diz a etapa, a linha, o comando e o código de saída (antes o set -e saía calado: o log acabava nos warnings).
set -eEu
etapa=início
_err_dito=
trap 'rc=$?; if [ -z "$_err_dito" ]; then _err_dito=1
    echo "build-libswift-real: ERRO na etapa \"$etapa\" (linha $LINENO, código $rc): $BASH_COMMAND" >&2
    if [ "$rc" -ge 128 ]; then echo "build-libswift-real: morto pelo sinal $((rc - 128)) (9 = SIGKILL: falta de memória?)" >&2; fi
fi' ERR
root=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
. "$root/tools/zig-link.sh"   # zig_link: no macOS, refaz com o clang do Xcode quando o linker do zig cai
case "${MOS_ARCH:-x86_64}" in
    x86_64) zt=x86_64-macos; st=x86_64-apple-macos26; objc="${MOS_SWIFT_BUILD:-$root/build/swift}/objc" ;;
    arm64) zt=aarch64-macos; st=arm64-apple-macos26; objc="${MOS_SWIFT_BUILD:-$root/build/swift}/objc-arm64" ;;
    *) echo "MOS_ARCH=$MOS_ARCH: use x86_64 ou arm64" >&2; exit 1 ;;
esac
smod=${st%26}   # nome do módulo no .swiftmodule: x86_64-apple-macos / arm64-apple-macos
dest="$objc/dylib/usr/lib/swift"
core="$dest/libswiftCore.dylib"
# overlays dos módulos C que o SDK do macOS 15+ separou do Darwin: cada um só exporta o __swift_FORCE_LOAD_$_swift<X>
# (libswift_errno.tbd...). O _Builtin_float é o float.swift.gyb do fonte (FLT_*, DBL_*, LDBL_* com ABI Darwin).
pequenos="_Builtin_float _errno _math _signal _stdio _time sys_time unistd"
falta_pequeno=
for m in $pequenos; do
    if [ ! -f "$dest/libswift$m.dylib" ] || grep -a -q 'STUB mOS libswift' "$dest/libswift$m.dylib"; then
        falta_pequeno=$m
    fi
done
zig=${MOS_ZIG:-}
if [ -z "$zig" ]; then
    for z in "$root"/.tools/zig-*/zig; do
        if [ -x "$z" ]; then zig=$z; break; fi
    done
fi
fe=${SWIFTC:-}
if [ -z "$fe" ]; then
    for c in "$root"/.tools/swift-6.4.2/usr/bin/swift-frontend \
             "$root"/.tools/swift/*/usr/bin/swift-frontend \
             /tmp/swift642/swift-*-ubuntu*/usr/bin/swift-frontend; do
        if [ -x "$c" ]; then fe=$c; break; fi
    done
fi
src=${SWIFT_SRC:-$root/.tools/swift-src}
if [ -z "$zig" ] || [ ! -x "$zig" ] || [ -z "$fe" ] || [ ! -x "$fe" ] || [ ! -f "$src/stdlib/public/core/CMakeLists.txt" ]; then
    echo "aviso: sem zig, swift-frontend 6.4.2 ou fonte swift-6.4.2. As libswift* que faltarem continuam stub." >&2
    echo "aviso: zig=${zig:-ausente} swift-frontend=${fe:-ausente} src=$src" >&2
    exit 0
fi

# Um .swiftmodule binário pode ficar ilegível até entre versões de correção do Xcode.
# Verifique com o próprio frontend antes de aceitar a árvore local ou pular a stdlib.
if [ -f "$objc/swiftCore.o" ] || [ -f "$core" ]; then
    if [ ! -d "$objc/tmp/resdir/shims" ] || [ ! -f "$objc/Swift.swiftmodule/$smod.swiftmodule" ] ||
       ! "$fe" -frontend -typecheck -target "$st" -resource-dir "$objc/tmp/resdir" -I "$objc" \
           -I "$src/stdlib/public/SwiftShims/swift/shims" -module-cache-path "$objc/modcache" \
           -disable-implicit-string-processing-module-import -disable-implicit-concurrency-module-import \
           - <<< 'import Swift' >/dev/null 2>&1; then
        echo "libswift real: módulo Swift ausente ou incompatível com $fe, recompilando"
        unset MOS_SWIFT_SKIP_CORE
    elif [ -z "${MOS_SWIFT_REBUILD:-}" ] && [ -f "$core" ] && ! grep -a -q 'STUB mOS libswift' "$core"; then
        if [ -z "$falta_pequeno" ]; then
            echo "libswift real já está em $dest (MOS_SWIFT_REBUILD=1 para refazer)"
            exit 0
        fi
        # só faltam os módulos pequenos (árvore de antes deles): reaproveita a stdlib e o runtime já compilados
        if [ -f "$objc/swiftCore.o" ]; then MOS_SWIFT_SKIP_CORE=1; fi
        echo "libswift real em $dest sem libswift$falta_pequeno.dylib: refaz o resto"
    fi
fi

# cache compartilhado entre as frentes (build/frentes/*): a árvore do runtime só depende das entradas abaixo, então
# uma frente nova copia (cp -c, clone do APFS: instantâneo e sem ocupar espaço) a árvore de quem já compilou, em vez de
# recompilar a stdlib (vários minutos por arquitetura). MOS_SWIFT_CACHE=0 desliga; MOS_SWIFT_REBUILD=1 também ignora.
cache_raiz=${MOS_SWIFT_CACHE:-$root/build/cache/swift-rt}
chave=
if [ "$cache_raiz" != 0 ] && [ -z "${MOS_SWIFT_REBUILD:-}" ] && command -v git >/dev/null && git -C "$root" rev-parse >/dev/null 2>&1; then
    sw=userland/sdk/swift-objc
    entradas=(tools/build-libswift-real.sh tools/zig-link.sh userland/sdk/objc/include userland/sdk/include/CoreGraphics
        userland/sdk/include/Metal userland/sdk/openswiftui/darwin userland/sdk/openswiftui/importer/CoreFoundation
        $sw/Concurrency $sw/CoreFoundation $sw/CoreGraphics $sw/Darwin $sw/Dispatch $sw/Metal $sw/ObjectiveC $sw/XPC
        $sw/_DarwinFoundation $sw/os $sw/sdk $sw/simd)
    chave=$( {
        echo "${MOS_ARCH:-x86_64}"
        git -C "$root" ls-files -s -- "${entradas[@]}"
        git -C "$root" diff HEAD -- "${entradas[@]}"
        git -C "$root" ls-files -o --exclude-standard -z -- "${entradas[@]}" | (cd "$root" && xargs -0 cat 2>/dev/null)
        ls -ln "$fe" "$zig"; "$fe" -version; "$zig" version 2>/dev/null
        ls -lnd "$src" "$src/stdlib/public/core" "$root"/.tools/swift-overlays-525 2>/dev/null
    } | shasum -a 256 | cut -c1-16)
    cache="$cache_raiz/${MOS_ARCH:-x86_64}-$chave"
    if [ -f "$cache/ok" ]; then
        rm -rf "$objc"; mkdir -p "$(dirname "$objc")"
        if [ "$(uname -s)" = Darwin ]; then /bin/cp -c -R "$cache/objc" "$objc"; else cp -a --reflink=auto "$cache/objc" "$objc"; fi
        rm -rf "$objc/modcache"; mkdir -p "$objc/modcache"   # os .pcm guardam caminhos absolutos: o clang refaz
        echo "libswift real: do cache $cache (chave das entradas; MOS_SWIFT_CACHE=0 para compilar)"
        exit 0
    fi
fi

tc=$(CDPATH= cd -- "$(dirname "$fe")/../lib/swift" && pwd)
out="$objc/overlays"
inc="$objc/sdk/include"
sdk="$root/userland/sdk/swift-objc"
shims="$src/stdlib/public/SwiftShims/swift/shims"
# arquivos de trabalho dentro da árvore do alvo, não em /tmp: dois checkouts (ou x86_64 e arm64) rodando ao mesmo
# tempo apagavam o resource-dir e trocavam a lista de fontes um do outro no meio do swift-frontend
wrk="$objc/tmp"
res="$wrk/resdir"
dalvo=${st##*macos}   # versão do -target (26): teto do StdlibDeploymentTarget, como o CMake faz
# plugins de macro do toolchain (libSwiftMacros: os @_SwiftifyImport... da stdlib). O driver passa -plugin-path; aqui
# o frontend é chamado direto e, sem isso, avisa "plugin for module 'SwiftMacros' not found"
plug=()
if [ -d "$tc/host/plugins" ]; then plug=(-plugin-path "$tc/host/plugins"); fi
mkdir -p "$wrk" "$objc/Swift.swiftmodule" "$out" "$objc/modcache" "$objc/overlays-src" "$objc/concurrency-src" "$objc/runtime" "$dest" "$src/gen/stubs" "$src/include/swift/Runtime"

echo "build-libswift-real: $fe"
rm -rf "$res"
mkdir -p "$res/shims"
if [ -d "$tc/clang" ]; then ln -s "$tc/clang" "$res/clang"; fi
# o toolchain do Linux traz lib/swift/shims; o do Xcode não: aí vão os mesmos cabeçalhos do fonte (SwiftShims)
if [ -d "$tc/shims" ]; then shd="$tc/shims"; else shd="$shims"; fi
find "$shd" -maxdepth 1 -type f ! -name 'module.modulemap' -exec cp {} "$res/shims/" \;

# --- gyb da stdlib ---
for g in "$src"/stdlib/public/core/*.gyb; do
    base=$(basename "$g" .gyb)
    extra=
    case "$base" in
        IntegerTypes.swift|FloatingPointTypes.swift|SIMD*) extra="-D CMAKE_SIZEOF_VOID_P=8" ;;
    esac
    # shellcheck disable=SC2086
    python3 "$src/utils/gyb.py" $extra -o "$src/gen/$base" "$g"
done
python3 "$src/utils/gyb.py" -o "$src/gen/stubs/SwiftNativeNSXXXBase.mm" \
    "$src/stdlib/public/stubs/SwiftNativeNSXXXBase.mm.gyb"

cat > "$src/include/swift/Runtime/CMakeConfig.h" << 'EOF'
#ifndef SWIFT_RUNTIME_CMAKECONFIG_H
#define SWIFT_RUNTIME_CMAKECONFIG_H
#define SWIFT_VERSION_MAJOR "6"
#define SWIFT_VERSION_MINOR "4"
#endif
EOF

etapa="lista de fontes da stdlib"
python3 - "$src" "$wrk" "$dalvo" "$root" << 'PY'
import pathlib, re, sys
src = pathlib.Path(sys.argv[1])
wrk = pathlib.Path(sys.argv[2])
alvo = tuple(int(x) for x in sys.argv[3].split("."))
core = src / "stdlib/public/core"
files = []
for raw in (core / "CMakeLists.txt").read_text(errors="replace").splitlines():
    m = re.match(r"^(EMBEDDED|NORMAL)\s+(\S+)", raw.strip())
    if not m:
        continue
    f = m.group(2)
    if "${" in f or "linker-support" in f:
        continue
    files.append(str(src / "gen" / f[:-4]) if f.endswith(".gyb") else str(core / f))
files.append(str(core / "SIMDVector.swift"))
# mOS: pré-especializações exportadas e acessores que o libswiftCore do macOS tem e o fonte aberto não traz
files.append(str(pathlib.Path(sys.argv[4]) / "userland/sdk/swift-objc/Swift/Prespecializations.swift"))
seen, out = set(), []
for f in files:
    if f not in seen:
        seen.add(f)
        out.append(f)
missing = [f for f in out if not pathlib.Path(f).is_file()]
if missing:
    sys.stderr.write("fontes da stdlib ausentes: %s\n" % missing[:8])
    sys.exit(1)
(wrk / "swift-files.txt").write_text("\n".join(out) + "\n")
# Macros de availability-macros.def. Para cada SwiftStdlib x.y o CMake (AddSwiftStdlib.cmake e
# Runtimes/Core/cmake/modules/AvailabilityMacros.cmake) define também StdlibDeploymentTarget x.y, com a versão
# limitada à do -target (9999 fica 9999). Sem ele o frontend avisa "unrecognized platform name
# 'StdlibDeploymentTarget'" e ignora o @available inteiro.
# Stdlib: tudo em macOS 10.15 (como antes), e o StdlibDeploymentTarget igual. _Concurrency: as versões reais.
defs = [l.strip() for l in (src / "utils/availability-macros.def").read_text().splitlines()
        if l.strip() and not l.strip().startswith("#")]
def implantacao(d):
    nome, plats = d.split(":", 1)
    if not nome.startswith("SwiftStdlib "):
        return None
    sdt = "StdlibDeploymentTarget " + nome.split(" ", 1)[1]
    m = re.search(r"(?:macOS|anyAppleOS)\s+([0-9]+(?:\.[0-9]+)*)", plats)
    if m:
        v = tuple(int(x) for x in m.group(1).split("."))
        if v[0] != 9999 and v > alvo:
            return sdt + ":macOS " + ".".join(map(str, alvo))
    return sdt + ":" + plats
stdlib, conc = [], []
for d in defs:
    curto = d.split(":", 1)[0] + ":macOS 10.15"
    stdlib += ["-define-availability", curto]
    conc += ["-define-availability", d]
    i = implantacao(d)
    if i:
        stdlib += ["-define-availability", implantacao(curto)]
        conc += ["-define-availability", i]
(wrk / "swift-avail.txt").write_text("\n".join(stdlib) + "\n")
(wrk / "conc-avail.txt").write_text("\n".join(conc) + "\n")
print("stdlib: %d fontes" % len(out))
PY

mapfile -t FILES < "$wrk/swift-files.txt"
mapfile -t AVAIL < "$wrk/swift-avail.txt"
feat="Macros FreestandingMacros Extern BitwiseCopyable ValueGenerics AddressableParameters AddressableTypes AllowUnsafeAttribute SuppressedAssociatedTypesWithDefaults Reparenting Lifetimes BorrowAndMutateAccessors BorrowInout LifetimeDependence"
fargs=()
for x in $feat; do fargs+=(-enable-experimental-feature "$x"); done

etapa=stdlib
echo "==> stdlib"
if [ -n "${MOS_SWIFT_SKIP_CORE:-}" ] && [ -f "$objc/swiftCore.o" ]; then
    echo "stdlib: reusa $objc/swiftCore.o"
else
"$fe" -frontend -c -target "$st" -module-name Swift -parse-stdlib -parse-as-library \
    -nostdimport -swift-version 5 -O -enforce-exclusivity=unchecked \
    -I "$shims" -disable-objc-attr-requires-foundation-module \
    -Xcc "-I$root/userland/sdk/objc/include" \
    -strict-memory-safety -Xcc -Wno-nullability-completeness -Xcc -DSWIFT_OBJC_INTEROP=1 \
    -D SWIFT_ENABLE_REFLECTION -D SWIFT_RUNTIME_OS_VERSIONING -D SWIFT_STDLIB_ENABLE_VECTOR_TYPES \
    -D SWIFT_STDLIB_HAS_COMMANDLINE -D SWIFT_STDLIB_HAS_STDIN \
    -enable-library-evolution "${fargs[@]}" "${AVAIL[@]}" "${plug[@]}" \
    -emit-module-path "$objc/Swift.swiftmodule/$smod.swiftmodule" \
    -o "$objc/swiftCore.o" "${FILES[@]}"
fi

etapa="runtime C++"
echo "==> runtime C++"
if [ -n "${MOS_SWIFT_SKIP_CORE:-}" ] && ls "$objc/runtime/"*.o >/dev/null 2>&1; then
    echo "runtime: reusa objetos"
else
python3 - "$root" "$zig" "$src" "$objc" "$zt" << 'PY'
import subprocess, sys, pathlib
root, zig, src, objc = map(pathlib.Path, sys.argv[1:5])
zt = sys.argv[5]
rt = src / "stdlib/public/runtime"
out = objc / "runtime"
skip = {"ImageInspectionELF","ImageInspectionCOFF","ImageInspectionStatic","ImageInspectionWasm","WindowsUnicode","CrashHandlerLinux","CrashHandlerWindows","SwiftRT-COFF","SwiftRT-ELF-WASM","Leaks"}
files = [p for p in sorted(rt.glob("*.cpp")) if p.stem not in skip]
files += [p for p in sorted(rt.glob("*.mm")) if p.stem != "Leaks"]
files.append(src / "stdlib/public/CompatibilityOverride/CompatibilityOverride.cpp")
# _swift_stdlib_overrideUnsafeArgvArgc (CommandLine.arguments)
files.append(src / "stdlib/public/CommandLineSupport/CommandLine.cpp")
files += sorted((src / "lib/Demangling").glob("*.cpp"))
files += sorted((src / "stdlib/public/LLVMSupport").glob("*.cpp"))
files += [p for p in sorted((src / "lib/Threading").glob("*.cpp")) if p.stem in ("Pthreads", "ThreadSanitizer")]
for p in sorted((src / "stdlib/public/stubs").glob("*.cpp")):
    if any(s in p.stem for s in ("OptionalParsing", "Android", "Windows")):
        continue
    files.append(p)
files += sorted((src / "stdlib/public/stubs").glob("*.mm"))
# swift_stdlib_NSStringHashValue*: compilado com ARC, como na Apple
files += sorted((src / "stdlib/public/stubs").glob("*.m"))
gen = src / "gen/stubs/SwiftNativeNSXXXBase.mm"
if gen.is_file():
    files.append(gen)
files += sorted((src / "stdlib/public/stubs/Unicode").glob("*.cpp"))
# mOS: o que o libswiftCore do macOS exporta e o fonte aberto não traz (userland/sdk/swift-objc/Swift)
files.append(root / "userland/sdk/swift-objc/Swift/mos_runtime_stubs.c")
defs = ["-DswiftCore_EXPORTS","-DSWIFT_RUNTIME","-DSWIFT_OBJC_INTEROP=1","-DSWIFT_THREADING_PTHREADS","-DSWIFT_LIBRARY_EVOLUTION=1","-DSWIFT_TARGET_LIBRARY_NAME=swiftRuntimeCore","-DSWIFT_STDLIB_HAS_TYPE_PRINTING=1","-DSWIFT_ENABLE_REFLECTION=1","-DLLVM_DISABLE_ABI_BREAKING_CHECKS_ENFORCING=1","-DSWIFT_RUNTIME_ENABLE_LEAK_CHECKER=0","-DSWIFT_STDLIB_HAS_DLADDR","-DSWIFT_STDLIB_OVERRIDABLE_RETAIN_RELEASE=1","-DSWIFT_STDLIB_HAS_STDIN","-DSWIFT_STDLIB_HAS_ENVIRON","-DSWIFT_STDLIB_HAS_LOCALE","-DSWIFT_STDLIB_ENABLE_UNICODE_DATA=1","-DSWIFT_INLINE_NAMESPACE=__runtime","-DSWIFT_RUNTIME_OS_VERSIONING=0","-DNDEBUG","-DSWIFT_STDLIB_ENABLE_VECTOR_TYPES=1"]
inc = ["-I"+str(src/"include"),"-I"+str(src/"stdlib/include"),"-I"+str(src/"stdlib/public/SwiftShims"),"-I"+str(src/"stdlib/public"),"-I"+str(rt),"-I"+str(root/"userland/sdk/objc/include")]
fl = ["-target",zt,"-std=c++20","-O2","-fno-exceptions","-fno-rtti","-ffunction-sections","-fno-sanitize=all","-w","-c"]
bad = 0
for f in files:
    o = out / (f.parent.name + "_" + f.stem + ".o")
    lang = ["-x","objective-c++","-fobjc-runtime=macosx-14.0"] if f.suffix == ".mm" else []
    if f.suffix == ".c":
        cmd = [str(zig),"cc","-target",zt,"-O2","-w","-c",str(f),"-o",str(o)]
    elif f.suffix == ".m":
        cmd = [str(zig),"cc","-x","objective-c","-fobjc-arc","-fobjc-runtime=macosx-14.0","-target",zt,"-O2","-w","-c",*defs,*inc,str(f),"-o",str(o)]
    else:
        cmd = [str(zig),"c++",*lang,*fl,*defs,*inc,str(f),"-o",str(o)]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        bad += 1
        err = [ln for ln in ((r.stderr or "") + (r.stdout or "")).splitlines() if "error:" in ln][:2]
        print(f.name + ": " + (err[0][:200] if err else "falhou"))
print("runtime: %d arquivos, %d erros" % (len(files), bad))
sys.exit(1 if bad else 0)
PY
fi

link_one() {
    name=$1
    shift
    # as overlays ligam o libswiftCore em dois níveis: em busca plana os swift_* delas iam para os do libSystem (o
    # runtime do caminho sem ObjC), que não sabem lidar com objetos do runtime real
    dep_core=()
    [ "$name" != libswiftCore ] && dep_core=("$dest/libswiftCore.dylib")
    zig_link "$zig" c++ -target "$zt" -shared -o "$dest/$name.dylib" \
        -Wl,-install_name,/usr/lib/swift/$name.dylib -Wl,-undefined,dynamic_lookup "$@" "${dep_core[@]}"
    if grep -a -q 'STUB mOS libswift' "$dest/$name.dylib"; then
        echo "$name ainda tem a marca de stub" >&2
        exit 1
    fi
    echo "$name: $(wc -c < "$dest/$name.dylib") bytes"
}

etapa="link do libswiftCore"
echo "==> libswiftCore"
# lista em array: o caminho do repo pode ter espaço ("Área de trabalho")
mapfile -t RTOBJS < <(find "$objc/runtime" -name '*.o' | sort)
link_one libswiftCore "$objc/swiftCore.o" "${RTOBJS[@]}"
if ! grep -a -q '_swift_allocObject' "$dest/libswiftCore.dylib"; then
    echo "libswiftCore sem _swift_allocObject" >&2
    exit 1
fi

echo "==> cabeçalhos do overlay"
rm -rf "$inc"
mkdir -p "$(dirname "$inc")"
cp -a "$root/.tools/zig-x86_64-linux-0.17.1/lib/libc/include/any-darwin-any" "$inc" 2>/dev/null || \
    cp -a "$(dirname "$(readlink -f "$zig")")/lib/libc/include/any-darwin-any" "$inc"   # o zig do PATH pode ser um link
chmod -R u+w "$inc"   # o zig do Homebrew guarda a lib somente leitura e o cp -a preserva: o python abaixo reescreve
python3 - "$inc" << 'PY'
import os, sys
root = sys.argv[1]
for dp, dns, fns in os.walk(root):
    for fn in fns:
        p = os.path.join(dp, fn)
        try:
            b = open(p, encoding="utf-8", errors="surrogateescape").read()
        except Exception:
            continue
        if "__has_feature(modules)" in b:
            open(p, "w", encoding="utf-8", errors="surrogateescape").write(b.replace("__has_feature(modules)", "0"))
PY
cp -a "$root/userland/sdk/openswiftui/darwin/." "$inc/" || true
cp "$sdk/sdk/module.modulemap" "$inc/module.modulemap"
cp -a "$sdk/sdk/_DarwinFoundation" "$inc/"
cp "$sdk/sdk/mach/mach_vm.h" "$inc/mach/mach_vm.h"
mkdir -p "$inc/os" "$inc/Metal"
cp "$sdk/sdk/os/log.h" "$inc/os/log.h"
cp -a "$sdk/sdk/Foundation" "$inc/"
cp -a "$sdk/sdk/UniformTypeIdentifiers" "$inc/"
cp -a "$root/userland/sdk/openswiftui/importer/CoreFoundation" "$inc/"
cp -a "$root/userland/sdk/include/CoreGraphics" "$inc/"
cp -a "$root/userland/sdk/include/Metal/." "$inc/Metal/"
python3 - "$inc/dispatch/workloop.h" << 'PY'
import pathlib, sys
p = pathlib.Path(sys.argv[1])
t = p.read_text()
if "mOS: workgroup" in t:
    sys.exit(0)
decl = "dispatch_workloop_set_os_workgroup(dispatch_workloop_t workloop,"
i = t.find(decl)
s = t.rfind("API_AVAILABLE", 0, i)
e = t.find(";", i) + 1
if i < 0 or s < 0 or e <= 0:
    sys.exit(0)
p.write_text(t[:s] + "#if defined(__OS_WORKGROUP_OBJECT__) /* mOS: workgroup */\n" + t[s:e] + "\n#endif" + t[e:])
PY
python3 - "$root" "$objc" << 'PY'
from pathlib import Path
import sys
root, objc = Path(sys.argv[1]), Path(sys.argv[2])
md = (root / "userland/sdk/openswiftui/swift/MOSDarwin/MOSDarwin.swift").read_text()
# Como no SDK do macOS 15+, o que é do _DarwinFoundation1/2/3 (userland/sdk/swift-objc/_DarwinFoundation) sai do
# Darwin: errno, POSIXErrorCode, o tgmath (modf/frexp/remquo e as sobrecargas Float) e os SIG_*. Os TIOC* vêm do
# TiocConstants.swift do fonte. Cada "// MARK: -" do MOSDarwin.swift é uma seção.
import re
fora = ("errno", "POSIXErrorCode", "math com mais", "sobrecargas Float")
partes = re.split(r"(?m)^(?=// MARK: - )", md)
md = "".join(p for p in partes if not any(p.startswith("// MARK: - " + f) for f in fora))
md = "\n".join(l for l in md.splitlines()
               if not re.match(r"\s*public var (SIG_(DFL|IGN|ERR)|TIOC[GS]WINSZ)\b", l)) + "\n"
(objc / "overlays-src/Darwin.swift").write_text(
    md.replace("@_exported import MOSDarwin",
               "@_exported import Darwin\n@_exported import _DarwinFoundation1\n@_exported import _DarwinFoundation2\n"
               "@_exported import _DarwinFoundation3").replace("MOSDarwin.", "Darwin."))
cg = (root / "userland/sdk/openswiftui/swift/CoreGraphics/CGFloat.swift").read_text()
(objc / "overlays-src/CGFloat.swift").write_text(
    cg.replace("@_exported import MOSLibm", "@_exported import CoreGraphics\nimport Darwin"))
PY

ov() {
    name=$1
    shift
    echo "==> overlay $name"
    # shellcheck disable=SC2068
    "$fe" -frontend -c -target "$st" -resource-dir "$res" \
        -module-name "$name" -parse-as-library -swift-version 5 -O \
        -enable-library-evolution -I "$objc" -I "$out" -module-cache-path "$objc/modcache" \
        -I "$shims" -disable-implicit-concurrency-module-import -disable-implicit-string-processing-module-import \
        -Xcc "-isystem$inc" -Xcc -Wno-nullability-completeness -Xcc -DMOS_SWIFT_OBJC=1 \
        -emit-module-path "$out/$name.swiftmodule" -o "$out/$name.o" \
        -module-link-name "swift$name" -autolink-force-load "$@"
}

# --- _DarwinFoundation1/2/3: o overlay Darwin do SDK do macOS 15+ é quatro módulos Swift, todos com -module-abi-name
# Darwin (os nomes saem $s6Darwin..., os do .tbd do SDK); o Darwin reexporta os três. No SDK eles também são módulos
# clang (_errno, _math, _stdio...); aqui cada um tem um módulo clang de base de mesmo nome (sdk/_DarwinFoundation),
# que só inclui cabeçalhos do guarda-chuva Darwin: eles não importam o Darwin Swift, que os reexporta.
# 1: errno e POSIXErrorCode (mOS), o tgmath e as M_* do fonte (Platform/tgmath.swift.gyb e Math.swift).
# 2: stdin/stdout/stderr, dprintf, snprintf, timeval/timespec <-> Duration. 3: SIG_*, fork, vfork.
etapa="_DarwinFoundation1/2/3"
rm -f "$out/Darwin.swiftmodule" "$out/Darwin.o"
pf="$src/stdlib/public/Platform"
python3 "$src/utils/gyb.py" -o "$objc/overlays-src/tgmath.swift" "$pf/tgmath.swift.gyb"
sed 's/^@_exported import _math$//' "$pf/Math.swift" > "$objc/overlays-src/Math.swift"
dfo() {
    name=$1
    shift
    echo "==> overlay $name"
    "$fe" -frontend -c -target "$st" -resource-dir "$res" \
        -module-name "$name" -module-abi-name Darwin -import-underlying-module -parse-as-library -swift-version 5 -O \
        -enable-library-evolution -I "$objc" -I "$out" -module-cache-path "$objc/modcache" -I "$shims" \
        -disable-implicit-concurrency-module-import -disable-implicit-string-processing-module-import \
        -Xcc "-isystem$inc" -Xcc -Wno-nullability-completeness -Xcc -DMOS_SWIFT_OBJC=1 "${plug[@]}" \
        -emit-module-path "$out/$name.swiftmodule" -o "$out/$name.o" \
        -module-link-name "swift$name" -autolink-force-load "$@"
}
dfo _DarwinFoundation1 "$sdk/_DarwinFoundation/DarwinFoundation1.swift" "$objc/overlays-src/tgmath.swift" \
    "$objc/overlays-src/Math.swift"
dfo _DarwinFoundation2 "$sdk/_DarwinFoundation/DarwinFoundation2.swift"
dfo _DarwinFoundation3 "$sdk/_DarwinFoundation/DarwinFoundation3.swift"

# Darwin: o MOSDarwin.swift (recortado acima) e, do fonte 5.2.5 (tools/fetch-swift-toolchain.sh), o MachErrorCode
# (Platform/MachError.swift) e os TIOC* com os valores do Darwin (Platform/TiocConstants.swift; o do 6.4.2 só tem
# FreeBSD e Haiku)
p525="$root/.tools/swift-overlays-525/stdlib/public/Platform"
ov Darwin -import-underlying-module "$objc/overlays-src/Darwin.swift" "$sdk"/Darwin/*.swift \
    "$p525/TiocConstants.swift" "$p525/MachError.swift"
ov ObjectiveC -import-underlying-module "$sdk"/ObjectiveC/*.swift
ov CoreFoundation -import-underlying-module "$sdk"/CoreFoundation/*.swift
ov CoreGraphics -import-underlying-module "$objc/overlays-src/CGFloat.swift" "$sdk"/CoreGraphics/*.swift
# o OSLogMessage/OSLogInterpolation/OSLogArguments @frozen do SDK: protótipo do projeto Swift (third_party/swift-oslog)
ov os -import-underlying-module "$sdk"/os/*.swift "$root"/userland/third_party/swift-oslog/*.swift
"$zig" cc -target "$zt" -O2 -c "$sdk/Metal/mos_mtl_modify.c" -o "$out/mos_mtl_modify.o"
ov Metal -import-underlying-module "$sdk/Metal/MTLBuffer.swift"
for m in _Builtin_float QuartzCore IOKit OSLog Spatial CoreAudio CoreImage CoreMIDI QuickLookUI; do
    printf '%s\n' "// módulo vazio: só o _swift_FORCE_LOAD" > "$objc/overlays-src/$m.swift"
    ov "$m" "$objc/overlays-src/$m.swift"
done

# --- simd: o overlay aberto do Swift 5.2.5 (simd.swift.gyb, Quaternion.swift.gyb; tools/fetch-swift-toolchain.sh)
# mais a matemática por elemento do mOS (userland/sdk/swift-objc/simd). O _descriptionAsArray dos SIMD2/3/4 é
# @usableFromInline no SDK (o .tbd exporta o getter). -D__CLANG_TGMATH_H: o <simd/math.h> inclui o <tgmath.h>, e o
# do clang (resource-dir) redefiniria os __tg_* do da Apple, que vem pelo submódulo Darwin.C.tgmath.
ov525="$root/.tools/swift-overlays-525/stdlib/public/Darwin"
etapa="overlay simd"
simd_ok=
if [ -f "$ov525/simd/simd.swift.gyb" ]; then
    for g in "$ov525/simd/simd.swift.gyb" "$ov525/simd/Quaternion.swift.gyb" "$sdk/simd/SIMDMath.swift.gyb"; do
        python3 "$src/utils/gyb.py" -o "$objc/overlays-src/$(basename "$g" .gyb)" "$g"
    done
    sed -i 's/^internal extension SIMD\([234]\) {/extension SIMD\1 {\n  @usableFromInline/' "$objc/overlays-src/simd.swift"
    if ov simd -import-underlying-module -Xcc -D__CLANG_TGMATH_H "$objc/overlays-src/simd.swift" \
        "$objc/overlays-src/Quaternion.swift" "$objc/overlays-src/SIMDMath.swift"; then
        simd_ok=1
    fi
fi
if [ -z "$simd_ok" ]; then
    echo "aviso: overlay simd do fonte 5.2.5 não compilou (ou falta .tools/swift-overlays-525); fica o módulo vazio" >&2
    printf '%s\n' "// módulo vazio: só o _swift_FORCE_LOAD" > "$objc/overlays-src/simd.swift"
    ov simd "$objc/overlays-src/simd.swift"
fi

# --- _Builtin_float e os módulos C pequenos (lista "pequenos" no topo) ---
# _Builtin_float: o stdlib/public/ClangOverlays/float.swift.gyb do fonte, com -module-abi-name Darwin como o
# ClangOverlays/CMakeLists.txt faz no Darwin (os FLT_*/DBL_*/LDBL_* saem $s6Darwin..., os nomes do .tbd do SDK). Ele
# substitui o módulo vazio do laço acima em $out; se não compilar, o vazio fica (o FORCE_LOAD continua). O
# linker-support/magic-symbols-for-install-name.c (só $ld$previous para o ld64) não entra: não muda nada em runtime.
# _errno, _math, _signal, _stdio, _time, sys_time, unistd: no SDK cada libswift<X>.tbd só exporta o
# __swift_FORCE_LOAD_$_swift<X>; aqui é o mesmo módulo Swift sem API. O .swiftmodule deles não vai para $out (nem
# para pasta nenhuma de -I): um módulo Swift vazio com o nome do módulo clang esconderia o <errno.h>, o <stdio.h>...
# dos overlays seguintes. Falha aqui só avisa: não pode derrubar o _Concurrency e as dylibs que vêm depois.
etapa="_Builtin_float e módulos C pequenos"
echo "==> _Builtin_float e módulos C pequenos"
peq="$objc/pequenos"
rm -rf "$peq"
mkdir -p "$peq"
if python3 "$src/utils/gyb.py" -o "$peq/float.swift" "$src/stdlib/public/ClangOverlays/float.swift.gyb" &&
   "$fe" -frontend -c -target "$st" -resource-dir "$res" \
       -module-name _Builtin_float -module-abi-name Darwin -parse-as-library -swift-version 5 -O \
       -enable-library-evolution -I "$objc" -I "$shims" -module-cache-path "$objc/modcache" \
       -disable-implicit-concurrency-module-import -disable-implicit-string-processing-module-import \
       -Xcc "-isystem$inc" -Xcc -Wno-nullability-completeness \
       -emit-module-path "$peq/_Builtin_float.swiftmodule" -o "$peq/_Builtin_float.o" \
       -module-link-name swift_Builtin_float -autolink-force-load "$peq/float.swift"; then
    cp "$peq/_Builtin_float.o" "$out/_Builtin_float.o"
    cp "$peq/_Builtin_float.swiftmodule" "$out/_Builtin_float.swiftmodule"
    echo "_Builtin_float: float.swift.gyb do fonte"
else
    echo "aviso: _Builtin_float do fonte não compilou; fica o módulo vazio (só o FORCE_LOAD)" >&2
fi
for m in $pequenos; do
    [ "$m" = _Builtin_float ] && continue
    printf '%s\n' "// overlay sem API: só o __swift_FORCE_LOAD_\$_swift$m, como no libswift$m.tbd do SDK" > "$peq/$m.swift"
    if ! "$fe" -frontend -c -target "$st" -resource-dir "$res" \
        -module-name "$m" -parse-as-library -swift-version 5 -O \
        -enable-library-evolution -I "$objc" -I "$shims" -module-cache-path "$objc/modcache" \
        -disable-implicit-concurrency-module-import -disable-implicit-string-processing-module-import \
        -module-link-name "swift$m" -autolink-force-load -o "$peq/$m.o" "$peq/$m.swift"; then
        echo "aviso: módulo $m não compilou; libswift$m.dylib fica de fora" >&2
        rm -f "$peq/$m.o"
    fi
done

etapa=_Concurrency
echo "==> _Concurrency"
ccdir="$src/stdlib/public/Concurrency"
okc=0
for f in ../CompatibilityOverride/CompatibilityOverride.cpp Actor.cpp AsyncLet.cpp Clock.cpp ConcurrencyHooks.cpp \
    GlobalExecutor.cpp EmbeddedSupport.cpp Error.cpp ExecutorBridge.cpp ExecutorChecks.cpp Task.cpp TaskAlloc.cpp \
    TaskStatus.cpp TaskGroup.cpp TaskLocal.cpp ThreadingError.cpp TracingSignpost.cpp AsyncStream.cpp ExecutorImpl.cpp \
    DispatchGlobalExecutor.cpp CFExecutor.cpp; do
    base=$(basename "$f" .cpp)
    dir=$out
    if [ "$base" = ThreadingError ]; then dir=$out/dylib-only; mkdir -p "$dir"; fi
    "$zig" c++ -target "$zt" -std=c++20 -O2 -fno-exceptions -fno-rtti -ffunction-sections -fno-sanitize=all \
        -fswift-async-fp=always -w -c \
        -Dswift_Concurrency_EXPORTS -DSWIFT_RUNTIME -DSWIFT_OBJC_INTEROP=1 -DSWIFT_THREADING_PTHREADS \
        -DSWIFT_LIBRARY_EVOLUTION=1 -DSWIFT_TARGET_LIBRARY_NAME=swift_Concurrency -DSWIFT_STDLIB_HAS_TYPE_PRINTING=1 \
        -DSWIFT_ENABLE_REFLECTION=1 -DLLVM_DISABLE_ABI_BREAKING_CHECKS_ENFORCING=1 -DSWIFT_STDLIB_HAS_DLADDR \
        -DSWIFT_STDLIB_HAS_STDIN -DSWIFT_STDLIB_HAS_ENVIRON -DSWIFT_STDLIB_HAS_LOCALE \
        -DSWIFT_INLINE_NAMESPACE=__runtime -DSWIFT_RUNTIME_OS_VERSIONING=0 -DSWIFT_CONCURRENCY_USES_DISPATCH=1 \
        -D__STDC_WANT_LIB_EXT1__=1 -DNDEBUG \
        -I"$src/include" -I"$src/stdlib/include" -I"$src/stdlib/public/SwiftShims" -I"$src/stdlib/public" -I"$ccdir" \
        -I"$root/userland/sdk/objc/include" \
        "$ccdir/$f" -o "$dir/_Concurrency_$base.o"
    okc=$((okc + 1))
done
"$zig" c++ -target "$zt" -std=c++20 -O2 -fno-exceptions -fno-rtti -ffunction-sections -fno-sanitize=all \
    -fswift-async-fp=always -w -c \
    -Dswift_Concurrency_EXPORTS -DSWIFT_RUNTIME -DSWIFT_OBJC_INTEROP=1 -DSWIFT_THREADING_PTHREADS \
    -DSWIFT_LIBRARY_EVOLUTION=1 -DSWIFT_TARGET_LIBRARY_NAME=swift_Concurrency -DNDEBUG \
    -DSWIFT_CONCURRENCY_USES_DISPATCH=1 \
    -I"$src/include" -I"$src/stdlib/include" -I"$src/stdlib/public/SwiftShims" -I"$src/stdlib/public" -I"$ccdir" \
    -I"$root/userland/sdk/objc/include" \
    "$sdk/Concurrency/mos_executor.cpp" -o "$out/_Concurrency_mos_executor.o"
for g in Task+init.swift.gyb TaskGroup+addTask.swift.gyb Task+immediate.swift.gyb; do
    python3 "$src/utils/gyb.py" -o "$objc/concurrency-src/${g%.gyb}" "$ccdir/$g"
done
python3 - "$ccdir" "$objc/concurrency-src" "$wrk" << 'PY'
import re, pathlib, sys
cc, gen, wrk = map(pathlib.Path, sys.argv[1:4])
m = re.search(r"set\(SWIFT_RUNTIME_CONCURRENCY_SWIFT_SOURCES(.*?)\)", (cc / "CMakeLists.txt").read_text(), re.S)
files = [str(cc / t) for t in m.group(1).split() if t.endswith(".swift")]
for extra in ("DispatchExecutor.swift", "CFExecutor.swift", "ExecutorImpl.swift"):
    files.append(str(cc / extra))
files += [str(p) for p in gen.glob("*.swift")]
# as macros de disponibilidade (com o StdlibDeploymentTarget) saem do passo da stdlib, em $wrk/conc-avail.txt
(wrk / "conc-files.txt").write_text("\n".join(files) + "\n")
print("concurrency: %d fontes" % len(files))
PY
mapfile -t CFILES < "$wrk/conc-files.txt"
mapfile -t CAVAIL < "$wrk/conc-avail.txt"
cfargs=()
for x in IsolatedAny AllowUnsafeAttribute Extern Macros FreestandingMacros BitwiseCopyable Lifetimes LifetimeDependence \
    SuppressedAssociatedTypesWithDefaults AddressableParameters AddressableTypes ValueGenerics; do
    cfargs+=(-enable-experimental-feature "$x")
done
"$fe" -frontend -c -target "$st" -resource-dir "$res" -module-name _Concurrency \
    -D SWIFT_CONCURRENCY_USES_DISPATCH -parse-stdlib -parse-as-library -swift-version 5 -O \
    -enable-library-evolution -strict-memory-safety -enforce-exclusivity=unchecked -swift-async-frame-pointer=always \
    -disable-implicit-concurrency-module-import -disable-implicit-string-processing-module-import \
    -I "$objc" -I "$out" -I "$shims" -I "$ccdir/InternalShims" -module-cache-path "$objc/modcache" \
    -Xcc "-isystem$inc" -Xcc -DMOS_SWIFT_OBJC=1 -Xcc -Wno-nullability-completeness \
    -module-link-name swift_Concurrency -autolink-force-load "${cfargs[@]}" "${CAVAIL[@]}" "${plug[@]}" \
    -emit-module-path "$out/_Concurrency.swiftmodule" -o "$out/_Concurrency.o" "${CFILES[@]}"
# o Dispatch importa o _Concurrency (DispatchSerialQueue como SerialExecutor): vem depois dele
# + o Private.swift do overlay da Apple (fonte 5.2.5): as funções C antigas (dispatch_async, dispatch_after...)
# redeclaradas como indisponíveis, que o libswiftDispatch do SDK exporta
ov Dispatch -import-underlying-module "$sdk"/Dispatch/*.swift "$ov525/Dispatch/Private.swift"
# XPC: XPC_TYPE_*, XPC_ERROR_*, XPC_BOOL_* do overlay do projeto Swift e a API de sessões (XPCSession, XPCListener,
# mensagens Codable), sobre o xpc.c do libSystem (sem módulo C do XPC no include: endereços por dlsym, funções por
# @_silgen_name). Importa o Dispatch (DispatchQueue nas assinaturas): vem depois dele
ov XPC "$sdk"/XPC/*.swift

# --- módulos da stdlib fora do libswiftCore, do mesmo fonte 6.4.2: _Volatile, SwiftOnoneSupport (as especializações
# que o código -Onone chama), Distributed (Swift + DistributedActor.cpp), _Differentiation e Runtime. Flags dos CMakeLists.txt
# de cada um.
etapa="módulos extras da stdlib"
echo "==> _Volatile, SwiftOnoneSupport, Distributed, _Differentiation"
sp="$src/stdlib/public"
ext() {
    name=$1
    shift
    "$fe" -frontend -c -target "$st" -resource-dir "$res" -module-name "$name" -parse-as-library -swift-version 5 -O \
        -enable-library-evolution -strict-memory-safety -enable-experimental-feature AllowUnsafeAttribute \
        -I "$objc" -I "$out" -I "$shims" -module-cache-path "$objc/modcache" \
        -disable-implicit-string-processing-module-import -Xcc "-isystem$inc" -Xcc -Wno-nullability-completeness \
        -Xcc -DMOS_SWIFT_OBJC=1 "${plug[@]}" "${CAVAIL[@]}" -module-link-name "swift$name" -autolink-force-load \
        -emit-module-path "$out/$name.swiftmodule" -o "$out/$name.o" "$@"
}
ext _Volatile -parse-stdlib -disable-implicit-concurrency-module-import "$sp/Volatile/Volatile.swift"
ext SwiftOnoneSupport -parse-stdlib -disable-implicit-concurrency-module-import -Xllvm -sil-inline-generics=false \
    -disable-access-control "$sp/SwiftOnoneSupport/SwiftOnoneSupport.swift"
ext Distributed -parse-stdlib -enable-experimental-feature Macros "$sp"/Distributed/*.swift
# _Differentiation: os .gyb do fonte gerados aqui; o TgmathDerivatives importa o Darwin.C.tgmath (o Darwin Swift
# reexporta o tgmath do _DarwinFoundation1)
for g in FloatingPointDifferentiation TgmathDerivatives SIMDDifferentiation; do
    python3 "$src/utils/gyb.py" -o "$objc/overlays-src/$g.swift" "$sp/Differentiation/$g.swift.gyb"
done
ext _Differentiation -parse-stdlib "$sp"/Differentiation/*.swift "$objc/overlays-src/FloatingPointDifferentiation.swift" \
    "$objc/overlays-src/TgmathDerivatives.swift" "$objc/overlays-src/SIMDDifferentiation.swift"
# Runtime (o módulo Swift de backtrace e simbolização): os fontes de backtracing_sources do CMakeLists.txt, com o
# interop C++ e o módulo clang BacktracingImpl de RuntimeModule/modules; o get-cpu-context.S em assembly. O
# <mach/mach_vm.h> que ele inclui é o do mOS (userland/sdk/swift-objc/sdk/mach).
rtm="$sp/RuntimeModule"
mapfile -t RTMSRC < <(sed -n '/set(backtracing_sources/,/^)/p' "$rtm/CMakeLists.txt" | grep '\.swift' | sed "s#^ *#$rtm/#")
ext Runtime -cxx-interoperability-mode=default -experimental-spi-only-imports -Xcc "-I$src/include" \
    -Xcc "-I$rtm/modules" -disable-upcoming-feature MemberImportVisibility -enable-experimental-feature Reparenting \
    -DSWIFT_ASM_AVAILABLE -define-availability "BacktracingDT 6.2:macOS 26.0" "$rtm/Mangling.swift" "${RTMSRC[@]}"
"$zig" cc -target "$zt" -c "$rtm/get-cpu-context.S" -o "$out/Runtime_get-cpu-context.o"
"$zig" c++ -target "$zt" -std=c++20 -O2 -fno-exceptions -fno-rtti -ffunction-sections -fno-sanitize=all -w -c \
    -DswiftDistributed_EXPORTS -DSWIFT_RUNTIME -DSWIFT_OBJC_INTEROP=1 -DSWIFT_THREADING_PTHREADS \
    -DSWIFT_LIBRARY_EVOLUTION=1 -DSWIFT_INLINE_NAMESPACE=__runtime -DNDEBUG \
    -I"$src/include" -I"$src/stdlib/include" -I"$sp/SwiftShims" -I"$sp" -I"$root/userland/sdk/objc/include" \
    "$sp/Distributed/DistributedActor.cpp" -o "$out/Distributed_DistributedActor.o"

etapa="link das dylibs"
echo "==> dylibs"
# _DarwinFoundation1/2/3 em dylibs próprias (os apps ligados contra o SDK carregam cada uma pelo autolink) e
# reexportadas pelo libswiftDarwin, como no libswiftDarwin.tbd do SDK
for m in _DarwinFoundation1 _DarwinFoundation2 _DarwinFoundation3; do
    link_one "libswift$m" "$out/$m.o"
done
# o linker do zig não aceita -reexport_library (no macOS o zig_link caía no clang do Xcode; no Linux falhava): liga
# as três como dependência comum e o tools/macho-reexport.py troca o LC_LOAD_DYLIB por LC_REEXPORT_DYLIB
link_one libswiftDarwin "$out/Darwin.o" "$out/_Builtin_float.o" \
    "$dest/libswift_DarwinFoundation1.dylib" "$dest/libswift_DarwinFoundation2.dylib" \
    "$dest/libswift_DarwinFoundation3.dylib"
for m in 1 2 3; do
    python3 "$root/tools/macho-reexport.py" "$dest/libswiftDarwin.dylib" "/usr/lib/swift/libswift_DarwinFoundation$m.dylib"
done
link_one libswiftObjectiveC "$out/ObjectiveC.o"
link_one libswiftCoreGraphics "$out/CoreGraphics.o"
# no SDK o CGFloat ($s12CoreGraphics7CGFloatV...) é do libswiftCoreFoundation; aqui ele sai do overlay CoreGraphics.
# O libswiftCoreFoundation depende do libswiftCoreGraphics para o carregador trazê-lo junto (busca plana acha o CGFloat)
link_one libswiftCoreFoundation "$out/CoreFoundation.o" "$dest/libswiftCoreGraphics.dylib"
# o overlay os (os_log, OSLogType.fault...) era compilado e nunca ligado: os apps caíam no stub do libSystem
# a parte em C do libswiftos: os _swift_os_log* do os_log com va_list e as entradas fc do OSLog.init (os/mos_os_compat.c)
"$zig" cc -target "$zt" -O2 -c "$sdk/os/mos_os_compat.c" -o "$out/mos_os_compat.o"
link_one libswiftos "$out/os.o" "$out/mos_os_compat.o"
link_one libswiftMetal "$out/Metal.o" "$out/mos_mtl_modify.o"
if ! grep -a -q '_\$sSo9MTLBufferP5MetalE14didModifyRangeyySnySiGF' "$dest/libswiftMetal.dylib"; then
    echo "libswiftMetal sem MTLBuffer.didModifyRange" >&2
    exit 1
fi
# shellcheck disable=SC2046
mapfile -t CCOBJS < <(find "$out" -name '_Concurrency_*.o' | sort)
link_one libswift_Concurrency "$out/_Concurrency.o" "${CCOBJS[@]}"
# + as entradas fc dos init de conveniência e o makeExclavesNotificationSource, que o .tbd do SDK lista e o swiftc 6
# não gera do overlay (Dispatch/mos_dispatch_compat.c)
"$zig" cc -target "$zt" -O2 -c "$sdk/Dispatch/mos_dispatch_compat.c" -o "$out/mos_dispatch_compat.o"
link_one libswiftDispatch "$out/Dispatch.o" "$out/mos_dispatch_compat.o" "$dest/libswift_Concurrency.dylib"
# o XPC usa o DispatchQueue (metadados e o objeto por baixo): liga no libswiftDispatch
link_one libswiftXPC "$out/XPC.o" "$dest/libswiftDispatch.dylib"
for m in QuartzCore IOKit OSLog Spatial CoreAudio CoreImage CoreMIDI QuickLookUI simd; do
    link_one "libswift$m" "$out/$m.o"
done
link_one libswift_Volatile "$out/_Volatile.o"
link_one libswift_Differentiation "$out/_Differentiation.o"
link_one libswiftRuntime "$out/Runtime.o" "$out/Runtime_get-cpu-context.o" "$dest/libswift_Concurrency.dylib"
link_one libswiftSwiftOnoneSupport "$out/SwiftOnoneSupport.o"
link_one libswiftDistributed "$out/Distributed.o" "$out/Distributed_DistributedActor.o" "$dest/libswift_Concurrency.dylib"
# os pequenos: o _Builtin_float ligado sozinho também (no SDK é dylib própria; o libswiftDarwin acima continua com
# ele, como o $ld$previous do .tbd manda para quem foi ligado contra o SDK antigo)
etapa="link dos módulos pequenos"
for m in $pequenos; do
    o="$peq/$m.o"
    [ "$m" = _Builtin_float ] && o="$out/_Builtin_float.o"
    [ -f "$o" ] || continue
    link_one "libswift$m" "$o"
    if ! grep -a -q "_swift_FORCE_LOAD_\$_swift$m" "$dest/libswift$m.dylib"; then
        echo "aviso: libswift$m.dylib sem __swift_FORCE_LOAD_\$_swift$m" >&2
    fi
done
# --- libswiftRemoteMirror (a API swift_reflection_* dos depuradores e do Instruments) e libswiftDemangle (a do
# swift-demangle e das ferramentas), do fonte 6.4.2, em C++ e sem dependência do runtime, como no SDK.
# RemoteMirror: SwiftRemoteMirror.cpp + RemoteInspection + Demangling + LLVMSupport, no namespace __runtime do
# libswiftCore (os nomes do .tbd são swift::Demangle::__runtime:: e __swift::__runtime::llvm::).
# Demangle: SwiftDemangle.cpp + MangleHack.cpp + Demangling + LLVMSupport sem namespace interno: o SDK exporta com o
# llvm:: plano da biblioteca do compilador. Por isso uma cópia dos cabeçalhos llvm da stdlib sem os dois namespaces
# inline. O swift/Basic/Assertions.h do compilador (puxa o LLVM inteiro) é trocado por um vazio
# (userland/sdk/swift-objc/Swift/demangle-shim): os dois .cpp só o incluem.
etapa="libswiftRemoteMirror e libswiftDemangle"
echo "==> libswiftRemoteMirror, libswiftDemangle"
python3 - "$root" "$zig" "$src" "$objc" "$zt" << 'PY'
import concurrent.futures as cf, os, pathlib, re, subprocess, sys
root, zig, src, objc = map(pathlib.Path, sys.argv[1:5])
zt = sys.argv[5]
out = objc / "remote"
base = ["-DSWIFT_RUNTIME", "-DSWIFT_OBJC_INTEROP=1", "-DSWIFT_THREADING_PTHREADS", "-DSWIFT_LIBRARY_EVOLUTION=1",
        "-DSWIFT_STDLIB_HAS_TYPE_PRINTING=1", "-DSWIFT_ENABLE_REFLECTION=1",
        "-DLLVM_DISABLE_ABI_BREAKING_CHECKS_ENFORCING=1", "-DSWIFT_STDLIB_HAS_DLADDR", "-DNDEBUG",
        "-DSWIFT_SUPPORT_OLD_MANGLING=1", "-DSWIFT_STDLIB_HAS_TYPE_PRINTING"]
inc = ["-I" + str(src / d) for d in ("include", "stdlib/include", "stdlib/public/SwiftShims", "stdlib/public")]
fl = ["-target", zt, "-std=c++20", "-O2", "-fno-exceptions", "-fno-rtti", "-ffunction-sections", "-fno-sanitize=all",
      "-w", "-c"]
dem = sorted((src / "lib/Demangling").glob("*.cpp"))
llvm = sorted((src / "stdlib/public/LLVMSupport").glob("*.cpp"))
pl = out / "llvm-plano"
def plano(t):
    t = t.replace("inline namespace __swift { inline namespace __runtime {", "")
    t = re.sub(r"(?m)^\}\} //.*swift::runtime.*$", "", t)
    return t.replace("__swift::__runtime::llvm", "llvm")
for f in (src / "stdlib/include/llvm").rglob("*.h"):
    d = pl / "include" / f.relative_to(src / "stdlib/include")
    d.parent.mkdir(parents=True, exist_ok=True)
    d.write_text(plano(f.read_text()))
for f in llvm:
    d = pl / "LLVMSupport" / f.name
    d.parent.mkdir(parents=True, exist_ok=True)
    d.write_text(plano(f.read_text()))
jobs = []
rmd = base + ["-DswiftRemoteMirror_EXPORTS", "-DSWIFT_INLINE_NAMESPACE=__runtime"]
rmi = ["-I" + str(src / "include/swift/RemoteInspection/RuntimeHeaders")] + inc
for f in [src / "stdlib/public/SwiftRemoteMirror/SwiftRemoteMirror.cpp"] + \
        sorted((src / "stdlib/public/RemoteInspection").glob("*.cpp")) + dem + llvm:
    jobs.append(("RemoteMirror", f, rmd, rmi))
dmi = ["-I" + str(root / "userland/sdk/swift-objc/Swift/demangle-shim"), "-I" + str(pl / "include")] + inc
for f in sorted((src / "lib/SwiftDemangle").glob("*.cpp")) + dem + sorted((pl / "LLVMSupport").glob("*.cpp")):
    jobs.append(("Demangle", f, base, dmi))
def run(j):
    k, f, d, i = j
    o = out / k / (f.parent.name + "_" + f.stem + ".o")
    o.parent.mkdir(parents=True, exist_ok=True)
    r = subprocess.run([str(zig), "c++", *fl, *d, *i, str(f), "-o", str(o)], capture_output=True, text=True)
    err = [l for l in (r.stderr + r.stdout).splitlines() if "error:" in l][:1]
    return k, f.name, r.returncode, err
bad = 0
with cf.ThreadPoolExecutor(os.cpu_count() or 4) as ex:
    for k, n, rc, err in ex.map(run, jobs):
        if rc:
            bad += 1
            print("%s/%s: %s" % (k, n, err[0][:200] if err else "falhou"))
print("remote: %d arquivos, %d erros" % (len(jobs), bad))
sys.exit(1 if bad else 0)
PY
for m in RemoteMirror Demangle; do
    zig_link "$zig" c++ -target "$zt" -shared -o "$dest/libswift$m.dylib" \
        -Wl,-install_name,/usr/lib/swift/libswift$m.dylib "$objc/remote/$m"/*.o
    echo "libswift$m: $(wc -c < "$dest/libswift$m.dylib") bytes"
done

echo "libswift real em $dest"
if ! grep -a -q '_objc_addLoadImageFunc' "$dest/libswiftCore.dylib"; then
    echo "libswiftCore não importa _objc_addLoadImageFunc" >&2
    exit 1
fi

# guarda a árvore no cache. Builds em paralelo: só quem cria a trava (mkdir é atômico) grava; a cópia vai para uma
# pasta temporária com o "ok" dentro e o mv publica tudo de uma vez. Quem lê só usa uma entrada que tem "ok", então
# nunca vê uma árvore pela metade. Uma trava de mais de 30 min (build morto) é descartada.
if [ -n "$chave" ] && [ ! -f "$cache/ok" ]; then
    mkdir -p "$cache_raiz"
    trava="$cache.trava"
    find "$trava" -maxdepth 0 -mmin +30 -exec rm -rf {} + 2>/dev/null || true
    if mkdir "$trava" 2>/dev/null; then
        if [ ! -e "$cache" ]; then
            tmpc="$cache.tmp.$$"
            rm -rf "$tmpc"; mkdir -p "$tmpc"
            if { [ "$(uname -s)" = Darwin ] && /bin/cp -c -R "$objc" "$tmpc/objc"; } || cp -a --reflink=auto "$objc" "$tmpc/objc"; then
                touch "$tmpc/ok"
                mv "$tmpc" "$cache" && echo "libswift real: guardada no cache $cache" || rm -rf "$tmpc"
            else rm -rf "$tmpc"; fi
        fi
        rmdir "$trava" 2>/dev/null || true
    fi
fi
