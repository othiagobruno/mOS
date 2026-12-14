#!/bin/bash
# mOS — overlays Swift dos frameworks da Apple sem fonte aberto, escritos para o mOS em userland/sdk/swift-objc/<Fw>/
# (Swift sobre a API C/ObjC que o libSystem já exporta), com o -module-name do framework e library evolution, para os
# nomes mangled saírem iguais aos que os apps importam (docs/swift-objc-runtime.md). Cada pasta tem o fonte Swift e,
# em include/, o module.modulemap e o cabeçalho do módulo clang subjacente (-import-underlying-module).
#   tools/build-swift-overlays-sdk.sh [Módulo ...]        MOS_ARCH=x86_64 (padrão) ou arm64
# Precisa ter rodado: tools/build-libswift-real.sh (runtime e overlays base) e tools/build-swift-foundation-objc.sh
# (o Foundation; só os módulos que o importam esperam por ele).
# Saída, como no SDK da Apple (o dono do símbolo no .tbd):
#   /usr/lib/swift/libswift{CoreAudio,CoreMIDI,CoreLocation,Intents,AVFoundation,Network,Accelerate,Spatial,ARKit,AppleArchive}.dylib
#   /System/Library/Frameworks/{CoreMedia,CoreVideo,ImageIO,Network,VideoToolbox,ScreenCaptureKit,StoreKit,HealthKit,FinanceKit,WeatherKit,MusicKit,RealityFoundation,RealityKit,Vision,GroupActivities,ActivityKit,CoreHID,ManagedSettings,MetricKit,Speech,SoundAnalysis,TabularData,CreateML,CreateMLComponents,CoreTelephony,TelephonyMessagingKit,DeviceActivity,ImmersiveMediaSupport,SensitiveContentAnalysis,ManagedAppDistribution,CoreML,AVFAudio,MusicUnderstanding,USDKit,WorkoutKit,WiFiAware,GameController,SensorKit,CoreSpotlight,DataDetection,NetworkExtension,DockKit,Cinematic,MatterSupport,PermissionKit,BackgroundAssets,ColorSync,VideoSubscriberAccount,_USDKit_RealityKit,CarKey,IdentityDocumentServices,BrowserEngineKit,CompositorServices,MediaIntelligence}.framework/Versions/A/<Fw>
# Um binário de framework no disco só entra na árvore se o carregador (kernel/compat/macho.c,
# framework_has_libsystem_fallback) completa com o libSystem os símbolos C/ObjC que ele não tem; sem isso o app
# perderia toda a API C do framework, então o script avisa e deixa o framework para o libSystem.
set -uo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
only=" $* "
want() { [ "$only" = "  " ] || [[ "$only" == *" $1 "* ]]; }

zig=${MOS_ZIG:-}
if [ -z "$zig" ]; then for z in "$root"/.tools/zig-*/zig; do [ -x "$z" ] && { zig=$z; break; }; done; fi
[ -z "$zig" ] && zig=$(command -v zig || true)
fe=${SWIFTC:-}
if [ -z "$fe" ]; then
    for c in "$root"/.tools/swift-6.4.2/usr/bin/swift-frontend "$root"/.tools/swift/*/usr/bin/swift-frontend; do
        [ -x "$c" ] && { fe=$c; break; }
    done
fi
src=${SWIFT_SRC:-$root/.tools/swift-src}
if [ ! -x "${zig:-/}" ] || [ ! -x "${fe:-/}" ]; then
    echo "build-swift-overlays-sdk: falta zig ou swift-frontend 6.4.2 (zig=${zig:-ausente} swift-frontend=${fe:-ausente})" >&2
    exit 1
fi
case "${MOS_ARCH:-x86_64}" in
    x86_64) zt=x86_64-macos; st=x86_64-apple-macos26; objc="${MOS_SWIFT_BUILD:-$root/build/swift}/objc" ;;
    arm64) zt=aarch64-macos; st=arm64-apple-macos26; objc="${MOS_SWIFT_BUILD:-$root/build/swift}/objc-arm64" ;;   # docs/runtime-arm64-plano.md
    *) echo "MOS_ARCH=$MOS_ARCH: use x86_64 ou arm64" >&2; exit 1 ;;
esac
out="$objc/overlays"
inc="$objc/sdk/include"
shims="$src/stdlib/public/SwiftShims/swift/shims"
dest="$objc/dylib/usr/lib/swift"
fwdest="$objc/dylib/System/Library/Frameworks"
ovsrc="$root/userland/sdk/swift-objc"
if [ ! -f "$dest/libswiftCore.dylib" ] || { [ ! -d "$out/Darwin.swiftmodule" ] && [ ! -f "$out/Darwin.swiftmodule" ]; }; then
    echo "build-swift-overlays-sdk: faltam o runtime e os overlays base (tools/build-libswift-real.sh)" >&2
    exit 1
fi
# o mesmo resource dir de tools/build-libswift-real.sh: o do toolchain sem shims/module.modulemap
res=/tmp/mos-swift-resdir
if [ ! -d "$res/shims" ]; then
    tc=$(cd "$(dirname "$fe")/../lib/swift" && pwd)
    mkdir -p "$res/shims"
    [ -d "$tc/clang" ] && ln -sfn "$tc/clang" "$res/clang"
    find "$tc/shims" -maxdepth 1 -type f ! -name 'module.modulemap' -exec cp {} "$res/shims/" \;
fi
# cache de módulos próprio e limpo: dois .pcm do mesmo módulo com flags diferentes dão "module X is defined in both"
rm -rf "$objc/modcache-overlays-sdk"
# as pastas include/ de todos os overlays daqui: o AVFoundation_mos.h inclui o CoreMedia_mos.h
incs=()
for d in "$ovsrc"/*/include; do [ -f "$d/module.modulemap" ] && incs+=(-I "$d"); done
fails=0

# build_mod NOME -- extras... -- fontes...   (o build_mod de tools/build-swift-foundation-objc.sh, com -swift-version 5
# e library evolution; o .swiftmodule vai para overlays/, ao lado dos outros)
build_mod() {
    local name=$1
    shift
    local extra=() files=()
    [ "$1" = -- ] && shift
    while [ $# -gt 0 ] && [ "$1" != -- ]; do extra+=("$1"); shift; done
    [ "${1:-}" = -- ] && shift
    files=("$@")
    local a=(-enable-library-evolution -c -target "$st" -resource-dir "$res" -module-name "$name" -parse-as-library
             -swift-version 5 -O -I "$objc" -I "$out" -I "$shims" "${incs[@]}" -module-cache-path "$objc/modcache-overlays-sdk"
             -Xcc "-isystem$inc" -Xcc -nostdlibinc -Xcc -DMOS_SWIFT_OBJC=1 -Xcc -Wno-nullability-completeness
             -module-link-name "swift$name" -autolink-force-load
             -emit-module-path "$out/$name.swiftmodule" -o "$out/$name.o")
    a+=("${extra[@]}" "${files[@]}")
    local x
    for x in "${a[@]}"; do
        if [[ "$x" == *[[:space:]\"]* ]]; then x=${x//\\/\\\\}; printf '"%s"\n' "${x//\"/\\\"}"; else printf '%s\n' "$x"; fi
    done > "$out/$name.rsp"
    "$fe" -frontend "@$out/$name.rsp" > "$out/$name.log" 2>&1
    local rc=$?
    local nerr
    nerr=$(grep -cE ':[0-9]+:[0-9]+: error: |<unknown>:0: error: ' "$out/$name.log")
    if [ $rc -ne 0 ] || [ "$nerr" -gt 0 ]; then
        grep -E ':[0-9]+:[0-9]+: error: |<unknown>:0: error: ' "$out/$name.log" | head -20 | sed 's/^/  /'
        echo "$name: FALHOU ($nerr erros, saída $rc)"
        fails=$((fails + 1))
        return 1
    fi
    echo "$name: ok ($(( $(wc -c < "$out/$name.o") / 1024 )) KB, ${#files[@]} fontes)"
}

# as mesmas dylibs base de tools/build-swift-foundation-objc.sh: os swift_* e os $s... delas viram ligação em dois
# níveis; o -undefined dynamic_lookup fica para o libSystem (nw_*, CMTime*, as classes ObjC) e o libobjc
base_dylibs=()
for b in libswiftCore libswift_Concurrency libswiftDarwin libswiftObjectiveC libswiftCoreFoundation libswiftCoreGraphics \
         libswiftDispatch libswiftos; do
    [ -f "$dest/$b.dylib" ] && base_dylibs+=("$dest/$b.dylib")
done
. "$root/tools/zig-link.sh"   # zig_link: no macOS, refaz com o clang do Xcode quando o linker do zig cai

# link_lib NOME objs...: /usr/lib/swift/NOME.dylib
link_lib() {
    local name=$1
    shift
    mkdir -p "$dest"
    if zig_link "$zig" c++ -target "$zt" -shared -o "$dest/$name.dylib" \
        -Wl,-install_name,/usr/lib/swift/$name.dylib -Wl,-undefined,dynamic_lookup "$@" "${base_dylibs[@]}"; then
        echo "$name: $(wc -c < "$dest/$name.dylib") bytes"
    else
        echo "$name: FALHOU no link"
        fails=$((fails + 1))
    fi
}

# o framework está na lista do carregador que completa com o libSystem o que o binário do disco não exporta?
fallback_ok() {
    awk '/^static bool framework_has_libsystem_fallback/{f=1} f&&/return false;/{exit} f' "$root/kernel/compat/macho.c" |
        grep -qF "\"/System/Library/Frameworks/$1.framework/\""
}

# link_fw NOME objs...: liga o binário do framework em overlays/sdkfw (os overlays seguintes ligam nele pelo
# install name) e, se o carregador completa com o libSystem, instala em System/Library/Frameworks com os links
# Versions/Current e <Fw> do macOS
link_fw() {
    local name=$1
    shift
    local install="/System/Library/Frameworks/$name.framework/Versions/A/$name"
    mkdir -p "$out/sdkfw"
    if ! zig_link "$zig" c++ -target "$zt" -shared -o "$out/sdkfw/$name" \
        "-Wl,-install_name,$install" -Wl,-undefined,dynamic_lookup "$@" "${base_dylibs[@]}"; then
        echo "$name.framework: FALHOU no link"
        fails=$((fails + 1))
        return 1
    fi
    # o zig reconhece a dylib pelo sufixo; o LC_LOAD_DYLIB sai com o install name do framework
    ln -sfn "$out/sdkfw/$name" "$out/$name.dylib"
    if fallback_ok "$name"; then
        local fw="$fwdest/$name.framework"
        mkdir -p "$fw/Versions/A"
        cp -f "$out/sdkfw/$name" "$fw/Versions/A/$name"
        ln -sfn A "$fw/Versions/Current"
        ln -sfn "Versions/Current/$name" "$fw/$name"
        echo "$name.framework: $(wc -c < "$fw/Versions/A/$name") bytes"
    else
        echo "aviso: $name.framework não entra na árvore: falta \"/System/Library/Frameworks/$name.framework/\" em" \
             "framework_has_libsystem_fallback (kernel/compat/macho.c); os apps continuam no libSystem" >&2
    fi
}

swift_of() { find "$ovsrc/$1" -maxdepth 1 -name '*.swift' | sort; }
tem_foundation() { [ -f "$out/Foundation.swiftmodule" ] || [ -d "$out/Foundation.swiftmodule" ]; }
vazio="$out/sdk-overlay-vazio.swift"
: > "$vazio"

# ---- Accelerate: o overlay aberto do Swift 5.2.5 (vDSP, vForce, quadratura e o núcleo do vImage, Apache 2.0, em
# .tools/swift-overlays-525 como o do simd; tools/fetch-swift-toolchain.sh) mais o do mOS (DFT, extensões novas).
# libswiftAccelerate no /usr/lib/swift; sem as fontes 5.2.5, só o do mOS
if want Accelerate; then
    a525="$root/.tools/swift-overlays-525/stdlib/public/Darwin/Accelerate"
    mapfile -t f < <({ [ -d "$a525" ] && ls "$a525"/{Accelerate,AccelerateBuffer,Quadrature,vForce_Operations,vImage_Error,vImage_Options}.swift "$a525"/vDSP_*.swift; swift_of Accelerate; })
    # -D__CLANG_TGMATH_H: o vImage moderno importa o simd, e sem ele os __tg_* do tgmath são redefinidos
    build_mod Accelerate -- -import-underlying-module -Xcc -D__CLANG_TGMATH_H -- "${f[@]}" && link_lib libswiftAccelerate "$out/Accelerate.o"
fi

# ---- Spatial: Point3D, Rotation3D, Pose3D, transformações afim/projetiva (Double e Float) sobre o simd. Substitui
# o módulo vazio do build-libswift-real.sh, como o CoreAudio
if want Spatial; then
    mapfile -t f < <(swift_of Spatial)
    build_mod Spatial -- -import-underlying-module -Xcc -D__CLANG_TGMATH_H -- "${f[@]}" && link_lib libswiftSpatial "$out/Spatial.o"
fi

# ImageIO: o enum AuxiliaryType do .swiftinterface sobre a API C do ImageIO do libSystem (imageio*.c); o resto
# dos nomes C continua vindo do libSystem pelo framework_has_libsystem_fallback
if want ImageIO; then
    mapfile -t f < <(swift_of ImageIO)
    build_mod ImageIO -- -import-underlying-module -- "${f[@]}" && link_fw ImageIO "$out/ImageIO.o"
fi
# ---- VideoToolbox: por enquanto só o módulo (o __swift_FORCE_LOAD_$_swiftX que os apps importam); a API C/ObjC dele
# é do libSystem. O CoreLocation saiu daqui: tem overlay de verdade, na seção do Foundation abaixo
if want VideoToolbox; then
    build_mod VideoToolbox -- -- "$vazio" && link_fw VideoToolbox "$out/VideoToolbox.o"
fi

# ---- os que importam o Foundation Swift
if tem_foundation && [ -f "$dest/libswiftFoundation.dylib" ]; then
    # CoreAudio: AudioBufferList/UnsafeMutableAudioBufferListPointer, AudioObject e as classes de objeto, layouts de
    # canal e o CATapDescription. Substitui o módulo vazio que o build-libswift-real.sh faz (o .swiftmodule e a dylib
    # com o mesmo nome); importa o Foundation, por isso mora aqui, antes dos que ligam no libswiftCoreAudio
    if want CoreAudio; then
        mapfile -t f < <(swift_of CoreAudio)
        build_mod CoreAudio -- -import-underlying-module -- "${f[@]}" &&
            link_lib libswiftCoreAudio "$out/CoreAudio.o" "$dest/libswiftFoundation.dylib"
    fi
    # CoreMIDI: MIDIEventList/MIDIPacketList em Swift, UMP e os construtores de pacote (o C é coremidi*.c); substitui o
    # módulo vazio do build-libswift-real.sh, como o CoreAudio acima
    if want CoreMIDI; then
        mapfile -t f < <(swift_of CoreMIDI)
        build_mod CoreMIDI -- -import-underlying-module -- "${f[@]}" &&
            link_lib libswiftCoreMIDI "$out/CoreMIDI.o" "$dest/libswiftFoundation.dylib"
    fi
    # CoreLocation: CLMonitor, CLServiceSession, CLLocationUpdate.liveUpdates, CLBackgroundActivitySession e as pontes;
    # antes do Intents, que liga nele
    if want CoreLocation; then
        mapfile -t f < <(swift_of CoreLocation)
        build_mod CoreLocation -- -import-underlying-module -- "${f[@]}" &&
            link_lib libswiftCoreLocation "$out/CoreLocation.o" "$dest/libswiftFoundation.dylib"
    fi
    # Intents: os inits e propriedades NS_REFINED_FOR_SWIFT com opcionais Swift, INParameter por KeyPath, INShortcut e
    # INMediaDestination
    if want Intents; then
        mapfile -t f < <(swift_of Intents)
        build_mod Intents -- -import-underlying-module -- "${f[@]}" &&
            link_lib libswiftIntents "$out/Intents.o" "$dest/libswiftCoreLocation.dylib" "$dest/libswiftFoundation.dylib"
    fi
    # CoreVideo: CVReadOnlyPixelBuffer/CVMutablePixelBuffer, o pool, anexos tipados, atributos e descrições de formato
    # sobre o C do libSystem (corevideo.c, cv_onda7.c); antes do CoreMedia e do Vision, que ligam nele
    if want CoreVideo; then
        mapfile -t f < <(swift_of CoreVideo)
        build_mod CoreVideo -- -import-underlying-module -enable-experimental-feature Lifetimes -- "${f[@]}" &&
            link_fw CoreVideo "$out/CoreVideo.o" "$dest/libswiftFoundation.dylib"
    fi
    # CoreMedia: CMTime/CMTimeRange, descrições de formato, amostras, anexos, erros, relógios e timebases com os timers
    # (o overlay mora no binário do framework); importa Foundation, CoreVideo e CoreAudio, por isso mora aqui, antes
    # de todos os que ligam no CoreMedia.dylib
    if want CoreMedia; then
        mapfile -t f < <(swift_of CoreMedia)
        cmv=("$dest/libswiftFoundation.dylib")
        [ -e "$out/CoreVideo.dylib" ] && cmv+=("$out/CoreVideo.dylib")
        [ -e "$dest/libswiftCoreAudio.dylib" ] && cmv+=("$dest/libswiftCoreAudio.dylib")
        build_mod CoreMedia -- -import-underlying-module -enable-experimental-feature Lifetimes -- "${f[@]}" &&
            link_fw CoreMedia "$out/CoreMedia.o" "${cmv[@]}"
    fi
    # AppleArchive: ArchiveHeader, ArchiveByteStream/ArchiveStream e a compressão em blocos sobre o AAR do libSystem
    # (applearchive_onda11.c); a interface importa o CryptoKit, daí o -I do include dele
    if want AppleArchive; then
        mapfile -t f < <(swift_of AppleArchive)
        build_mod AppleArchive -- -import-underlying-module -I "$root/userland/frameworks/CryptoKit/include" -- "${f[@]}" &&
            link_lib libswiftAppleArchive "$out/AppleArchive.o" "$dest/libswiftFoundation.dylib" "$dest/libswiftSystem.dylib" \
                "$dest/libswiftCompression.dylib"
    fi
    # ScreenCaptureKit: SCContentSharingPickerConfiguration e a extensão de SCContentSharingPicker
    if want ScreenCaptureKit; then
        mapfile -t f < <(swift_of ScreenCaptureKit)
        build_mod ScreenCaptureKit -- -import-underlying-module -- "${f[@]}" &&
            link_fw ScreenCaptureKit "$out/ScreenCaptureKit.o" "$dest/libswiftFoundation.dylib"
    fi
    # HealthKit: descritores de consulta async, HKSamplePredicate, zonas de treino e anexos sobre as classes ObjC
    # do libSystem (healthkit_*.c). Usa UTType: liga também o libswiftUniformTypeIdentifiers do Foundation Swift
    if want HealthKit; then
        mapfile -t f < <(swift_of HealthKit)
        build_mod HealthKit -- -import-underlying-module -- "${f[@]}" &&
            link_fw HealthKit "$out/HealthKit.o" "$dest/libswiftFoundation.dylib" "$dest/libswiftUniformTypeIdentifiers.dylib"
    fi
    # hvf: o módulo Swift da libhvf (escritores, HVGLPartLoader, PartRenderer, árvore de parâmetros) em Swift puro;
    # o C (HVF_*) é do libSystem (hvf_onda12.c). O carregador mapeia /usr/lib/libhvf.dylib para esta dylib
    if want hvf; then
        mapfile -t f < <(swift_of hvf)
        build_mod hvf -- -- "${f[@]}" && link_lib libswifthvf "$out/hvf.o" "$dest/libswiftFoundation.dylib"
    fi
    # CoreSpotlight: SearchableItemAttribute e as consultas assíncronas (results, responses, suggestions) sobre o ObjC
    if want CoreSpotlight; then
        mapfile -t f < <(swift_of CoreSpotlight)
        build_mod CoreSpotlight -- -import-underlying-module -- "${f[@]}" &&
            link_fw CoreSpotlight "$out/CoreSpotlight.o" "$dest/libswiftFoundation.dylib"
    fi
    # GameController: coleções de elementos físicos, nomes tipados e o GCControllerHomeButtonSettingsManager
    if want GameController; then
        mapfile -t f < <(swift_of GameController)
        build_mod GameController -- -import-underlying-module -- "${f[@]}" &&
            link_fw GameController "$out/GameController.o" "$dest/libswiftFoundation.dylib"
    fi
    # SensorKit: SRReader, os sensores e as respostas como num aparelho sem autorização
    if want SensorKit; then
        mapfile -t f < <(swift_of SensorKit)
        sk_libs=("$dest/libswiftFoundation.dylib")
        [ -f "$dest/libswiftObservation.dylib" ] && sk_libs+=("$dest/libswiftObservation.dylib")
        build_mod SensorKit -- -import-underlying-module -- "${f[@]}" &&
            link_fw SensorKit "$out/SensorKit.o" "${sk_libs[@]}"
    fi
    # ManagedAppDistribution: bibliotecas de apps e pacotes gerenciados, como num Mac sem MDM (Swift puro)
    if want ManagedAppDistribution; then
        mapfile -t f < <(swift_of ManagedAppDistribution)
        build_mod ManagedAppDistribution -- -- "${f[@]}" &&
            link_fw ManagedAppDistribution "$out/ManagedAppDistribution.o" "$dest/libswiftFoundation.dylib"
    fi
    # SensitiveContentAnalysis: VideoAnalysisHandler e as análises sobre as classes SC* do libSystem
    # (sensitivecontentanalysis_onda8.c), com os erros de um app sem o entitlement
    if want SensitiveContentAnalysis; then
        mapfile -t f < <(swift_of SensitiveContentAnalysis)
        build_mod SensitiveContentAnalysis -- -import-underlying-module -- "${f[@]}" &&
            link_fw SensitiveContentAnalysis "$out/SensitiveContentAnalysis.o" "$dest/libswiftFoundation.dylib"
    fi
    # ARKit: ARKitSession, âncoras e os provedores, todos isSupported == false (o macOS não tem sessão de ARKit);
    # o binário é a /usr/lib/swift/libswiftARKit.dylib
    if want ARKit; then
        mapfile -t f < <(swift_of ARKit)
        build_mod ARKit -- -import-underlying-module -Xcc -D__CLANG_TGMATH_H -- "${f[@]}" &&
            link_lib libswiftARKit "$out/ARKit.o" "$dest/libswiftFoundation.dylib" "$dest/libswiftMetal.dylib" "$dest/libswiftsimd.dylib"
    fi
    # CompositorServices: LayerRenderer, configuração, capacidades e propriedades (cp_* em compositor_onda14.c); sem
    # Vision Pro pareado o renderer fica invalidado
    if want CompositorServices; then
        mapfile -t f < <(swift_of CompositorServices)
        build_mod CompositorServices -- -import-underlying-module -Xcc -D__CLANG_TGMATH_H -- "${f[@]}" &&
            link_fw CompositorServices "$out/CompositorServices.o" "$dest/libswiftFoundation.dylib" "$dest/libswiftMetal.dylib" \
                "$dest/libswiftsimd.dylib" "$dest/libswiftARKit.dylib"
    fi
    # TelephonyMessagingKit: tipos de valor, sessão e serviços SMS/MMS/RCS, como num Mac sem o serviço da operadora
    if want TelephonyMessagingKit; then
        mapfile -t f < <(swift_of TelephonyMessagingKit)
        build_mod TelephonyMessagingKit -- -import-underlying-module -- "${f[@]}" &&
            link_fw TelephonyMessagingKit "$out/TelephonyMessagingKit.o" "$dest/libswiftFoundation.dylib" "$dest/libswiftUniformTypeIdentifiers.dylib"
    fi
    # CoreTelephony: o CTSlicingManager em Swift; sem rede celular, as operações lançam POSIXError.ENOTSUP (o resto
    # da API C/ObjC é do libSystem)
    if want CoreTelephony; then
        mapfile -t f < <(swift_of CoreTelephony)
        build_mod CoreTelephony -- -- "${f[@]}" &&
            link_fw CoreTelephony "$out/CoreTelephony.o" "$dest/libswiftFoundation.dylib"
    fi
    # CoreML: MLTensor com as operações na CPU, MLShapedArray, MLComputePlan/MLComputeDevice e o MLModel async sobre
    # as classes do libSystem (coreml*.c)
    if want CoreML; then
        mapfile -t f < <(swift_of CoreML)
        build_mod CoreML -- -import-underlying-module -- "${f[@]}" &&
            link_fw CoreML "$out/CoreML.o" "$dest/libswiftFoundation.dylib"
    fi
    # DataDetection: DataDetector, MatchType, Options, Match e SemanticDetails, com a detecção em Swift sobre o texto
    if want DataDetection; then
        mapfile -t f < <(swift_of DataDetection)
        build_mod DataDetection -- -- "${f[@]}" &&
            link_fw DataDetection "$out/DataDetection.o" "$dest/libswiftFoundation.dylib"
    fi
    # TabularData: DataFrame, colunas, agrupamento, joins, CSV e JSON (leitura e escrita); Combine pelo
    # TopLevelDecoder/TopLevelEncoder
    if want TabularData; then
        mapfile -t f < <(swift_of TabularData)
        td_libs=("$dest/libswiftFoundation.dylib")
        [ -e "$out/Combine.dylib" ] && td_libs+=("$out/Combine.dylib")
        build_mod TabularData -- -- "${f[@]}" &&
            link_fw TabularData "$out/TabularData.o" "${td_libs[@]}"
    fi
    # CreateML: os modelos tabulares treinados na CPU (linear, logística, SVM linear, árvore, floresta, reforço de
    # gradiente) sobre o TabularData; depois dele
    if want CreateML && [ -e "$out/TabularData.dylib" ]; then
        mapfile -t f < <(swift_of CreateML)
        cr=("$out/TabularData.dylib")
        [ -e "$out/CoreML.dylib" ] && cr+=("$out/CoreML.dylib")
        [ -e "$out/Combine.dylib" ] && cr+=("$out/Combine.dylib")
        build_mod CreateML -- -import-underlying-module -- "${f[@]}" &&
            link_fw CreateML "$out/CreateML.o" "${cr[@]}" "$dest/libswiftFoundation.dylib" "$dest/libswiftCoreGraphics.dylib"
    fi
    # CreateMLComponents: transformadores, estimadores e pipelines (escaladores, codificadores, imputadores, árvores
    # reforçadas, aumento de dados, poses e métricas de detecção) na CPU sobre o TabularData
    if want CreateMLComponents && [ -e "$out/TabularData.dylib" ] && [ -e "$out/CoreML.dylib" ]; then
        mapfile -t f < <(swift_of CreateMLComponents)
        build_mod CreateMLComponents -- -- "${f[@]}" &&
            link_fw CreateMLComponents "$out/CreateMLComponents.o" "$out/TabularData.dylib" "$out/CoreML.dylib" "$dest/libswiftFoundation.dylib" \
                "$dest/libswiftUniformTypeIdentifiers.dylib" "$dest/libswiftCoreGraphics.dylib"
    fi
    # SoundAnalysis: SNTimeDurationConstraint
    if want SoundAnalysis; then
        mapfile -t f < <(swift_of SoundAnalysis)
        build_mod SoundAnalysis -- -import-underlying-module -- "${f[@]}" &&
            link_fw SoundAnalysis "$out/SoundAnalysis.o" "$dest/libswiftFoundation.dylib"
    fi
    # Speech: a API Swift do macOS 26 (SpeechAnalyzer, transcribers, AssetInventory) sobre as classes SF*/AV* do
    # libSystem; sem modelos de fala no mOS, o estado indisponível que o macOS dá sem os recursos instalados
    if want Speech; then
        mapfile -t f < <(swift_of Speech)
        sp_libs=()
        [ -e "$out/CoreMedia.dylib" ] && sp_libs+=("$out/CoreMedia.dylib")
        build_mod Speech -- -import-underlying-module -- "${f[@]}" &&
            link_fw Speech "$out/Speech.o" "${sp_libs[@]}" "$dest/libswiftFoundation.dylib"
    fi
    # MetricKit: MetricManager (sequências sem relatórios: o mOS não agrega métricas) e os relatórios Codable; as
    # classes MX* ficam no libSystem
    if want MetricKit; then
        mapfile -t f < <(swift_of MetricKit)
        build_mod MetricKit -- -import-underlying-module -- "${f[@]}" &&
            link_fw MetricKit "$out/MetricKit.o" "$dest/libswiftFoundation.dylib"
    fi
    # ManagedSettings: lojas e grupos em defaults (com.apple.ManagedSettings), nada imposto sem o Tempo de Uso;
    # Combine para o ObservableObject/@Published
    if want ManagedSettings; then
        mapfile -t f < <(swift_of ManagedSettings)
        ms_libs=("$dest/libswiftFoundation.dylib")
        [ -e "$out/Combine.dylib" ] && ms_libs+=("$out/Combine.dylib")
        build_mod ManagedSettings -- -import-underlying-module -- "${f[@]}" &&
            link_fw ManagedSettings "$out/ManagedSettings.o" "${ms_libs[@]}"
    fi
    # DeviceActivity: centro, agendas, eventos e dados de uso; sem a autorização do Tempo de Uso, .unauthorized como
    # no macOS. Importa o ManagedSettings (tokens): depois dele
    if want DeviceActivity && [ -e "$out/ManagedSettings.dylib" ]; then
        mapfile -t f < <(swift_of DeviceActivity)
        build_mod DeviceActivity -- -- "${f[@]}" &&
            link_fw DeviceActivity "$out/DeviceActivity.o" "$out/ManagedSettings.dylib" "$dest/libswiftFoundation.dylib"
    fi
    # CoreHID: HIDDeviceManager/HIDDeviceClient/HIDVirtualDevice/HIDElement sobre o IOHID* do libSystem (iokit_hid.c)
    if want CoreHID; then
        mapfile -t f < <(swift_of CoreHID)
        build_mod CoreHID -- -import-underlying-module -- "${f[@]}" &&
            link_fw CoreHID "$out/CoreHID.o" "$dest/libswiftFoundation.dylib"
    fi
    # ActivityKit: só Swift; Activity.request lança ActivityAuthorizationError.unsupported, areActivitiesEnabled é false
    if want ActivityKit; then
        mapfile -t f < <(swift_of ActivityKit)
        build_mod ActivityKit -- -- "${f[@]}" &&
            link_fw ActivityKit "$out/ActivityKit.o" "$dest/libswiftFoundation.dylib"
    fi
    # GroupActivities: GroupActivity, metadados (Codable; a prévia em PNG pelo ImageIO do libSystem), GroupSession,
    # messenger, journal e GroupStateObserver, como num Mac sem FaceTime: sessions() não entrega nada e activate()
    # devolve false. Usa o Combine (ObservableObject/@Published) e o CoreGraphics (CGImage)
    if want GroupActivities; then
        mapfile -t f < <(swift_of GroupActivities)
        # o SpatialTemplate importa o Spatial (e o simd: -D__CLANG_TGMATH_H, como o Vision abaixo)
        ga_libs=("$dest/libswiftFoundation.dylib" "$dest/libswiftSpatial.dylib" "$dest/libswiftsimd.dylib")
        [ -e "$out/Combine.dylib" ] && ga_libs+=("$out/Combine.dylib")
        [ -f "$dest/libswiftObservation.dylib" ] && ga_libs+=("$dest/libswiftObservation.dylib")
        build_mod GroupActivities -- -import-underlying-module -Xcc -D__CLANG_TGMATH_H -- "${f[@]}" &&
            link_fw GroupActivities "$out/GroupActivities.o" "${ga_libs[@]}"
    fi
    # -D__CLANG_TGMATH_H (Vision, RealityFoundation): quem importa o simd traria o <tgmath.h> do clang (resource-dir)
    # junto do da Apple (Darwin.C.tgmath) e os __tg_* seriam redefinidos; o tools/build-libswift-real.sh faz o mesmo
    # Vision: as structs Swift do macOS 15+ (pedidos, observações, executores) sobre as classes VN* do libSystem
    if want Vision; then
        mapfile -t f < <(swift_of Vision)
        vi_libs=()
        [ -e "$out/CoreMedia.dylib" ] && vi_libs+=("$out/CoreMedia.dylib")
        [ -e "$out/CoreVideo.dylib" ] && vi_libs+=("$out/CoreVideo.dylib")
        # o CoreMLRequest e o detectedData importam o CoreML e o DataDetection (os dois blocos vêm antes)
        [ -e "$out/CoreML.dylib" ] && vi_libs+=("$out/CoreML.dylib")
        [ -e "$out/DataDetection.dylib" ] && vi_libs+=("$out/DataDetection.dylib")
        build_mod Vision -- -import-underlying-module -Xcc -D__CLANG_TGMATH_H -- "${f[@]}" &&
            link_fw Vision "$out/Vision.o" "${vi_libs[@]}" "$dest/libswiftFoundation.dylib"
    fi
    # MediaIntelligence: FaceGroupAnalyzer (rostos pelo Vision, índice na pasta de trabalho) e VideoAnalyzer (quadro-chave
    # e destaques pelo AVAssetReader); Swift puro, sem módulo clang por baixo
    if want MediaIntelligence; then
        mapfile -t f < <(swift_of MediaIntelligence)
        mi_libs=("$out/Vision.dylib")
        [ -e "$out/CoreMedia.dylib" ] && mi_libs+=("$out/CoreMedia.dylib")
        [ -e "$out/CoreVideo.dylib" ] && mi_libs+=("$out/CoreVideo.dylib")
        build_mod MediaIntelligence -- -Xcc -D__CLANG_TGMATH_H -- "${f[@]}" &&
            link_fw MediaIntelligence "$out/MediaIntelligence.o" "${mi_libs[@]}" "$dest/libswiftFoundation.dylib"
    fi
    # RealityFoundation (base do RealityKit): cena em memória, malhas, materiais, colisão e física, sem GPU nem motor
    if want RealityFoundation; then
        mapfile -t f < <(swift_of RealityFoundation)
        rf_libs=("$dest/libswiftFoundation.dylib")
        [ -e "$out/Combine.dylib" ] && rf_libs+=("$out/Combine.dylib")
        [ -f "$dest/libswiftObservation.dylib" ] && rf_libs+=("$dest/libswiftObservation.dylib")
        build_mod RealityFoundation -- -Xcc -D__CLANG_TGMATH_H -- "${f[@]}" &&
            link_fw RealityFoundation "$out/RealityFoundation.o" "${rf_libs[@]}"
    fi
    # RealityKit: reexporta o RealityFoundation e põe as variantes com NSColor/NSImage (luzes, materiais, partículas);
    # depois do RealityFoundation, que ele importa e liga
    if want RealityKit; then
        mapfile -t f < <(swift_of RealityKit)
        rk_libs=("$out/RealityFoundation.dylib" "$dest/libswiftFoundation.dylib")
        [ -e "$out/Combine.dylib" ] && rk_libs+=("$out/Combine.dylib")
        build_mod RealityKit -- -import-underlying-module -Xcc -D__CLANG_TGMATH_H -- "${f[@]}" &&
            link_fw RealityKit "$out/RealityKit.o" "${rk_libs[@]}"
    fi
    # MusicKit: itens do catálogo, pedidos, biblioteca e players; sem conta nem serviço, a autorização vai a .denied e
    # os pedidos lançam MusicTokenRequestError. Combine (objectWillChange) e Observation entram no link
    if want MusicKit; then
        mapfile -t f < <(swift_of MusicKit)
        mk_libs=("$dest/libswiftFoundation.dylib")
        [ -e "$out/Combine.dylib" ] && mk_libs+=("$out/Combine.dylib")
        [ -f "$dest/libswiftObservation.dylib" ] && mk_libs+=("$dest/libswiftObservation.dylib")
        build_mod MusicKit -- -import-underlying-module -- "${f[@]}" &&
            link_fw MusicKit "$out/MusicKit.o" "${mk_libs[@]}"
    fi
    # WeatherKit: tipos de valor, previsões e WeatherService; sem o serviço nem o token, as consultas lançam
    # WeatherError.permissionDenied, como num app sem o entitlement
    if want WeatherKit; then
        mapfile -t f < <(swift_of WeatherKit)
        build_mod WeatherKit -- -import-underlying-module -- "${f[@]}" &&
            link_fw WeatherKit "$out/WeatherKit.o" "$dest/libswiftFoundation.dylib"
    fi
    # FinanceKit: só Swift (tipos de valor, FinanceStore, consultas, FinanceError), como num Mac sem dados financeiros
    if want FinanceKit; then
        mapfile -t f < <(swift_of FinanceKit)
        build_mod FinanceKit -- -- "${f[@]}" &&
            link_fw FinanceKit "$out/FinanceKit.o" "$dest/libswiftFoundation.dylib"
    fi
    # Network: NWConnection, NWListener, NWEndpoint, NWParameters, NWPathMonitor... sobre a API C nw_* do libSystem
    # (nwnet.c), no binário do framework. Os apps feitos com SDK antigo importam os mesmos símbolos de
    # /usr/lib/swift/libswiftNetwork.dylib: ela sai vazia, só com o LC_LOAD_DYLIB do framework, e o carregador acha
    # os símbolos no framework pela busca plana (o zig não liga com -reexport_library)
    if want Network; then
        mapfile -t f < <(swift_of Network)
        if build_mod Network -- -import-underlying-module -- "${f[@]}" &&
            link_fw Network "$out/Network.o" "$dest/libswiftFoundation.dylib"; then
            : > "$out/swiftNetwork-vazio.c"
            if "$zig" cc -target "$zt" -c "$out/swiftNetwork-vazio.c" -o "$out/swiftNetwork-vazio.o"; then
                link_lib libswiftNetwork "$out/swiftNetwork-vazio.o" "$out/Network.dylib"
            else
                echo "libswiftNetwork: FALHOU (objeto vazio)"
                fails=$((fails + 1))
            fi
        fi
    fi
    # WorkoutKit: modelos de treino, metas, alertas, WorkoutPlan (dados próprios do mOS) e o WorkoutScheduler como num
    # Mac sem relógio pareado, sobre o HealthKit
    if want WorkoutKit; then
        mapfile -t f < <(swift_of WorkoutKit)
        build_mod WorkoutKit -- -import-underlying-module -- "${f[@]}" &&
            link_fw WorkoutKit "$out/WorkoutKit.o" "$dest/libswiftFoundation.dylib" "$out/HealthKit.dylib"
    fi
    # WiFiAware: serviços, dispositivos, erros e a ponte com o Network, sem rádio NAN (Swift puro, depois do Network)
    if want WiFiAware; then
        mapfile -t f < <(swift_of WiFiAware)
        build_mod WiFiAware -- -- "${f[@]}" &&
            link_fw WiFiAware "$out/WiFiAware.o" "$dest/libswiftFoundation.dylib" "$out/Network.dylib"
    fi
    # NetworkExtension: filtro de URL, hotspot e as extensões Swift das classes NE* (as preferências de VPN são do
    # libSystem, networkextension_onda13.c); os protocolos AppExtension vêm do ExtensionFoundation
    # MatterSupport, PermissionKit e BackgroundAssets: como num Mac sem HomeKit, sem Conta Apple e sem o daemon de
    # pacotes (os erros medidos no Mac); o BackgroundAssets usa FilePath/FileDescriptor do System e os protocolos do
    # ExtensionFoundation
    # ColorSync: a curva de ganho (HAGC) com o fluxo de bits medido no Mac; VideoSubscriberAccount: as contas no
    # NSUserDefaults (classes ObjC em videosubscriberaccount_onda14.c)
    if want ColorSync; then
        mapfile -t f < <(swift_of ColorSync)
        build_mod ColorSync -- -import-underlying-module -- "${f[@]}" &&
            link_fw ColorSync "$out/ColorSync.o" "$dest/libswiftFoundation.dylib"
    fi
    if want VideoSubscriberAccount; then
        mapfile -t f < <(swift_of VideoSubscriberAccount)
        build_mod VideoSubscriberAccount -- -import-underlying-module -- "${f[@]}" &&
            link_fw VideoSubscriberAccount "$out/VideoSubscriberAccount.o" "$dest/libswiftFoundation.dylib"
    fi
    # CarKey e IdentityDocumentServices: como num Mac sem chave de carro e sem carteira de documentos (os erros medidos
    # no Mac; o validador do pedido mdoc usa o Security e o CommonCrypto do libSystem); BrowserEngineKit: processos,
    # capacidades, MediaEnvironment e BEDownloadMonitor (as classes ObjC são as do overlay, como no binário da Apple)
    if want CarKey; then
        mapfile -t f < <(swift_of CarKey)
        build_mod CarKey -- -- "${f[@]}" && link_fw CarKey "$out/CarKey.o" "$dest/libswiftFoundation.dylib"
    fi
    if want IdentityDocumentServices; then
        mapfile -t f < <(swift_of IdentityDocumentServices)
        build_mod IdentityDocumentServices -- -import-underlying-module -- "${f[@]}" &&
            link_fw IdentityDocumentServices "$out/IdentityDocumentServices.o" "$dest/libswiftFoundation.dylib"
    fi
    if want BrowserEngineKit; then
        mapfile -t f < <(swift_of BrowserEngineKit)
        build_mod BrowserEngineKit -- -import-underlying-module -I "$root/userland/frameworks/ExtensionFoundation/include" -- "${f[@]}" &&
            link_fw BrowserEngineKit "$out/BrowserEngineKit.o" "$dest/libswiftFoundation.dylib"
    fi
    if want MatterSupport; then
        mapfile -t f < <(swift_of MatterSupport)
        build_mod MatterSupport -- -import-underlying-module -- "${f[@]}" &&
            link_fw MatterSupport "$out/MatterSupport.o" "$dest/libswiftFoundation.dylib"
    fi
    if want PermissionKit; then
        mapfile -t f < <(swift_of PermissionKit)
        build_mod PermissionKit -- -import-underlying-module -- "${f[@]}" &&
            link_fw PermissionKit "$out/PermissionKit.o" "$dest/libswiftFoundation.dylib"
    fi
    if want BackgroundAssets; then
        mapfile -t f < <(swift_of BackgroundAssets)
        build_mod BackgroundAssets -- -import-underlying-module -I "$root/userland/frameworks/ExtensionFoundation/include" -- "${f[@]}" &&
            link_fw BackgroundAssets "$out/BackgroundAssets.o" "$dest/libswiftFoundation.dylib" "$dest/libswiftSystem.dylib"
    fi
    if want NetworkExtension; then
        mapfile -t f < <(swift_of NetworkExtension)
        build_mod NetworkExtension -- -import-underlying-module -I "$root/userland/frameworks/ExtensionFoundation/include" -- "${f[@]}" &&
            link_fw NetworkExtension "$out/NetworkExtension.o" "$dest/libswiftFoundation.dylib" "$out/Network.dylib"
    fi
    # StoreKit: a parte Swift (StoreKit 2: VerificationResult, AppTransaction, StoreKitError) e a ObjC
    # (userland/frameworks/StoreKit/StoreKit.m) no mesmo binário do framework, como no macOS. O tools/build.sh usa este
    # binário como a fatia da arquitetura quando ele existe, em vez de ligar só o StoreKit.m
    if want StoreKit; then
        mapfile -t f < <(swift_of StoreKit)
        if "$zig" cc -target "$zt" -O2 -c -fPIC -x objective-c -I"$root/userland/sdk/include" \
                -Wno-objc-root-class -Wno-objc-method-access "$root/userland/frameworks/StoreKit/StoreKit.m" \
                -o "$out/StoreKit_objc.o"; then
            build_mod StoreKit -- -- "${f[@]}" &&
                link_fw StoreKit "$out/StoreKit.o" "$out/StoreKit_objc.o" "$dest/libswiftFoundation.dylib"
        else
            echo "StoreKit.framework: o StoreKit.m não compilou"
            fails=$((fails + 1))
        fi
    fi
    # AVFoundation: AVAsyncProperty e load/status(of:) sobre a KVL do libSystem; liga no CoreMedia de cima
    if want AVFoundation; then
        mapfile -t f < <(swift_of AVFoundation)
        cm=()
        [ -e "$out/CoreMedia.dylib" ] && cm=("$out/CoreMedia.dylib")
        [ -e "$out/CoreVideo.dylib" ] && cm+=("$out/CoreVideo.dylib")
        build_mod AVFoundation -- -import-underlying-module -- "${f[@]}" &&
            link_lib libswiftAVFoundation "$out/AVFoundation.o" "${cm[@]}" "$dest/libswiftFoundation.dylib"
    fi
    # Cinematic: CNScript com as regras de decisão, detecções e trilhas, CNAssetInfo, a sessão de render (desfoque na
    # CPU pela disparidade) e o CNObjectTracker sem modelo; depois do AVFoundation, do CoreMedia e do CoreVideo
    if want Cinematic; then
        mapfile -t f < <(swift_of Cinematic)
        cn=("$dest/libswiftFoundation.dylib" "$dest/libswiftAVFoundation.dylib")
        [ -e "$dest/libswiftMetal.dylib" ] && cn+=("$dest/libswiftMetal.dylib")
        [ -e "$out/CoreMedia.dylib" ] && cn+=("$out/CoreMedia.dylib")
        [ -e "$out/CoreVideo.dylib" ] && cn+=("$out/CoreVideo.dylib")
        build_mod Cinematic -- -import-underlying-module -Xcc -D__CLANG_TGMATH_H -- "${f[@]}" &&
            link_fw Cinematic "$out/Cinematic.o" "${cn[@]}"
    fi
    # DockKit: DockAccessoryManager e DockAccessory como num Mac sem acessório (depois do AVFoundation e do Spatial)
    if want DockKit; then
        mapfile -t f < <(swift_of DockKit)
        dk=("$dest/libswiftFoundation.dylib" "$dest/libswiftAVFoundation.dylib" "$dest/libswiftSpatial.dylib" "$dest/libswiftsimd.dylib")
        [ -e "$out/CoreVideo.dylib" ] && dk+=("$out/CoreVideo.dylib")
        build_mod DockKit -- -import-underlying-module -Xcc -D__CLANG_TGMATH_H -- "${f[@]}" &&
            link_fw DockKit "$out/DockKit.o" "${dk[@]}"
    fi
    # USDKit: stage USD em memória (camadas, prims, atributos, relações, composição, tempo, variantes, xform), .usda
    # lido e escrito aqui e .usdz como zip sem compressão; .usdc não. Importa Spatial e simd: depois do Spatial
    if want USDKit; then
        mapfile -t f < <(swift_of USDKit)
        build_mod USDKit -- -Xcc -D__CLANG_TGMATH_H -- "${f[@]}" &&
            link_fw USDKit "$out/USDKit.o" "$dest/libswiftFoundation.dylib" "$dest/libswiftSystem.dylib" \
                "$dest/libswiftUniformTypeIdentifiers.dylib" "$dest/libswiftSpatial.dylib" "$dest/libswiftsimd.dylib"
    fi
    # _USDKit_RealityKit: USDPlayer (malhas, materiais, texturas e skinning do palco do USDKit prontos para o
    # LowLevelMesh/LowLevelTexture) e USDStageComponent; depois do USDKit, do RealityKit e do ImageIO
    if want _USDKit_RealityKit; then
        mapfile -t f < <(swift_of _USDKit_RealityKit)
        build_mod _USDKit_RealityKit -- -import-underlying-module -Xcc -D__CLANG_TGMATH_H -- "${f[@]}" &&
            link_fw _USDKit_RealityKit "$out/_USDKit_RealityKit.o" "$out/RealityFoundation.dylib" "$out/RealityKit.dylib" \
                "$out/USDKit.dylib" "$out/ImageIO.dylib" "$dest/libswiftFoundation.dylib" \
                "$dest/libswiftSpatial.dylib" "$dest/libswiftsimd.dylib"
    fi
    # AVFAudio: AVReadOnlyAudioPCMBuffer, os ChannelData com Span e as extensões Swift de arquivo, tap e nós
    if want AVFAudio; then
        mapfile -t f < <(swift_of AVFAudio)
        build_mod AVFAudio -- -import-underlying-module -enable-experimental-feature Lifetimes -- "${f[@]}" &&
            link_fw AVFAudio "$out/AVFAudio.o" "$dest/libswiftFoundation.dylib" "$dest/libswiftCoreAudio.dylib"
    fi
    # MusicUnderstanding: loudness (BS.1770-4), ritmo, tonalidade, andamento e estrutura na CPU, sem modelo
    if want MusicUnderstanding && [ -e "$out/AVFAudio.dylib" ]; then
        mapfile -t f < <(swift_of MusicUnderstanding)
        mu=("$out/AVFAudio.dylib")
        [ -e "$out/CoreML.dylib" ] && mu+=("$out/CoreML.dylib")
        [ -e "$out/CoreMedia.dylib" ] && mu+=("$out/CoreMedia.dylib")
        build_mod MusicUnderstanding -- -import-underlying-module -enable-experimental-feature Lifetimes -- "${f[@]}" &&
            link_fw MusicUnderstanding "$out/MusicUnderstanding.o" "${mu[@]}" "$dest/libswiftAVFoundation.dylib" \
                "$dest/libswiftFoundation.dylib"
    fi
    # ImmersiveMediaSupport: modelo de apresentação imersiva, leitor de descritores, validação de AIVU e a prévia
    # remota sobre o Network; depois do AVFoundation, do Network, do CoreMedia e do Spatial
    if want ImmersiveMediaSupport; then
        mapfile -t f < <(swift_of ImmersiveMediaSupport)
        im=("$dest/libswiftFoundation.dylib" "$dest/libswiftSpatial.dylib" "$dest/libswiftMetal.dylib" "$dest/libswiftObservation.dylib"
            "$dest/libswiftAVFoundation.dylib" "$dest/libswiftCoreAudio.dylib" "$dest/libswiftsimd.dylib")
        [ -e "$out/CoreMedia.dylib" ] && im+=("$out/CoreMedia.dylib")
        [ -e "$out/Network.dylib" ] && im+=("$out/Network.dylib")
        build_mod ImmersiveMediaSupport -- -import-underlying-module -Xcc -D__CLANG_TGMATH_H -- "${f[@]}" &&
            link_fw ImmersiveMediaSupport "$out/ImmersiveMediaSupport.o" "${im[@]}"
    fi
else
    echo "aviso: sem o Foundation Swift (tools/build-swift-foundation-objc.sh): Network, ScreenCaptureKit, StoreKit e AVFoundation ficam de fora" >&2
fi
exit $fails
